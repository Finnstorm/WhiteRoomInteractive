"""Apply reviewed enemy fixes without regenerating unrelated Blueprint functions."""
import unreal,json,runpy,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/EnemyFixes';out.mkdir(parents=True,exist_ok=True)
base='/Game/Blueprints/Agents/EnemyINProgress'
for rel in ['Maps/ProceduralDungeon.umap','Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy.uasset','Blueprints/Agents/EnemyINProgress/BlueprintOnly/AC_EnemyHealth_BP.uasset','Blueprints/Agents/EnemyINProgress/BP_ProgressEnemySpawner.uasset']:
 dest=out/'Backups'/rel
 if not dest.exists():
  dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(root/'Content'/rel,dest)
external=root/'Content/__ExternalActors__/Maps/ProceduralDungeon'
external_backup=out/'Backups/__ExternalActors__/Maps/ProceduralDungeon'
if not external_backup.exists():shutil.copytree(external,external_backup)
ns=runpy.run_path(str(root/'Content/Blueprints/Agents/EnemyINProgress/BlueprintOnly/Authoring/generate_blueprints.py'))
patch=[]
for name,functions in [('AC_EnemyHealth_BP',{'ProcessDamage'}),('BP_Enemy',{'SetState','TryAttack','ResolveAttack','AdvanceFinisher'}),('BP_EnemySpawner',{'SpawnPending'})]:
 a=next(a for a in ns['assets'] if a['path'].endswith('/'+name))
 patch.append({'path':a['path'],'patch':True,'graphs':[g for g in a['graphs'] if g['name'] in functions]})
spec=out/'CompatibilityPatch.json';spec.write_text(json.dumps({'assets':patch},indent=2),encoding='utf8')
r=unreal.ProgressEnemyEditorLibrary.build_blueprint_only(str(spec));(out/'BlueprintPatch.txt').write_text(r,encoding='utf8');unreal.log(r);assert r.startswith('PASS'),r
roles=[('Brawler','Nurse',100,390,True,False,False,False,12,25,3,50),('Bruiser','Male',150,300,False,True,False,False,12,30,3,30),('Guard','Guard',120,320,True,False,True,True,10,25,4,20)]
choices=[];assets=unreal.AssetToolsHelpers.get_asset_tools()
for role,rig,hp,speed,light,heavy,taser,block,ld,hd,charges,weight in roles:
 for native in [True,False]:
  prefix='BP_ProgressEnemy' if native else 'BP_Enemy'
  parent=base+'/'+prefix if rig=='Nurse' and native else base+'/BlueprintOnly/'+prefix if rig=='Nurse' else base+'/ActionAnimations/'+rig+'/'+prefix+'_'+rig
  name=prefix+'_'+role;path=base+'/Archetypes/'+name
  bp=unreal.load_asset(path)
  if not bp:
   factory=unreal.BlueprintFactory();factory.set_editor_property('parent_class',unreal.load_asset(parent).generated_class())
   bp=assets.create_asset(name,base+'/Archetypes',unreal.Blueprint,factory)
  assert bp
  cdo=unreal.get_default_object(bp.generated_class())
  props={'BaseHealth':hp,'ChaseSpeed':speed,'LightDamage':ld,'HeavyDamage':hd,'BaseBlockHits':charges}
  for n,b in [('LightMelee' if native else 'Light',light),('HeavyMelee' if native else 'Heavy',heavy),('Taser',taser),('Block',block)]:props[('bEnable' if native else 'Enable')+n]=b
  for k,v in props.items():cdo.set_editor_property(k,v)
  unreal.BlueprintEditorLibrary.compile_blueprint(bp);assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
  if native:
   choice=unreal.ProgressEnemySpawnChoice();choice.set_editor_property('enemy_class',bp.generated_class());choice.set_editor_property('weight',weight);choices.append(choice)
sp=unreal.load_asset(base+'/BP_ProgressEnemySpawner');cdo=unreal.get_default_object(sp.generated_class());cdo.set_editor_property('bUseSpawnMix',True);cdo.set_editor_property('SpawnMix',choices)
unreal.BlueprintEditorLibrary.compile_blueprint(sp);assert unreal.EditorAssetLibrary.save_loaded_asset(sp)
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/ProceduralDungeon');actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
legacy={('/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/'+n+'.'+n+'_C') for n in ['BP_EnemySpawner','BP_EnemySpawnerMale','BP_EnemySpawnerGuard']}
removed=[]
for a in actors.get_all_level_actors():
 if a.get_class().get_path_name() in legacy:removed.append(a.get_actor_label());assert actors.destroy_actor(a)
existing=[a for a in actors.get_all_level_actors() if isinstance(a,unreal.ProgressEnemySpawner)]
if not existing:
 placed=actors.spawn_actor_from_class(sp.generated_class(),unreal.Vector(0,0,0));placed.set_actor_label('Enemy Population')
else:assert len(existing)==1
assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Maps/ProceduralDungeon')
(out/'MapMigration.json').write_text(json.dumps({'removed':removed,'new_spawners':1,'roles':[r[0] for r in roles]},indent=2))
reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
paths=sorted(str(a.package_name)+'.'+str(a.asset_name) for a in reg.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine','Blueprint'),True) if str(a.package_name).startswith('/Game/'))
(root/'Saved/CombatEffects/ProjectBlueprints.txt').write_text('\n'.join(paths)+'\n')
unreal.log('ENEMY_FIX_ASSET_BUILD_PASS')
