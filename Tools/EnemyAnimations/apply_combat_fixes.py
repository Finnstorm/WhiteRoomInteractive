"""Apply enemy combat balance and death bookkeeping without regenerating unrelated graphs."""
import unreal,runpy,json,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/EnemyCombatFixes';out.mkdir(parents=True,exist_ok=True)
base='/Game/Blueprints/Agents/EnemyINProgress'
paths=[base+'/BP_ProgressEnemy',base+'/BlueprintOnly/BP_Enemy','/Game/Blueprints/CombatSystem/HitReact/AC_HitStop']
for rig in ['Male','Guard']:
 paths.extend(base+'/ActionAnimations/'+rig+'/'+prefix+'_'+rig for prefix in ['BP_ProgressEnemy','BP_Enemy'])
paths.extend(base+'/Archetypes/'+prefix+'_'+role for prefix in ['BP_ProgressEnemy','BP_Enemy'] for role in ['Brawler','Bruiser','Guard'])
for path in paths:
 f=root/'Content'/(path.removeprefix('/Game/')+'.uasset');dest=out/'Backups'/f.relative_to(root/'Content')
 if not dest.exists():dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(f,dest)
ns=runpy.run_path(str(root/'Content/Blueprints/Agents/EnemyINProgress/BlueprintOnly/Authoring/generate_blueprints.py'))
a=next(a for a in ns['assets'] if a['path'].endswith('/BP_Enemy'))
patch={'path':a['path'],'patch':True,'graphs':[g for g in a['graphs'] if g['name'] in ['Die','ReceiveCombatDamage','ResolveAttack']]}
spec=out/'CombatPatch.json';spec.write_text(json.dumps({'assets':[patch]},indent=2))
r=unreal.ProgressEnemyEditorLibrary.build_blueprint_only(str(spec));(out/'BlueprintPatch.txt').write_text(r,encoding='utf8');unreal.log(r);assert r.startswith('PASS'),r
r=unreal.ProgressEnemyEditorLibrary.install_enemy_attack_protection();(out/'HitStopPatch.txt').write_text(r,encoding='utf8');unreal.log(r);assert r.startswith('PASS'),r
for path in paths:
 if path.endswith('/AC_HitStop'):continue
 bp=unreal.load_asset(path);cdo=unreal.get_default_object(bp.generated_class())
 cdo.set_editor_property('TaserDamage',0.0);cdo.set_editor_property('TaserStunSeconds',.5)
 unreal.BlueprintEditorLibrary.compile_blueprint(bp);assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
blueprints=sorted(str(a.package_name)+'.'+str(a.asset_name) for a in reg.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine','Blueprint'),True) if str(a.package_name).startswith('/Game/'))
(root/'Saved/CombatEffects/ProjectBlueprints.txt').write_text('\n'.join(blueprints)+'\n')
unreal.log('ENEMY_COMBAT_FIX_ASSETS_PASS')
