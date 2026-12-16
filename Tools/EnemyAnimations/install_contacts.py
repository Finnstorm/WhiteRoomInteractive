import unreal,runpy,json,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/EnemyAnimationPlaytest';out.mkdir(parents=True,exist_ok=True)
for name in ['BP_Enemy']:
 f=root/'Content/Blueprints/Agents/EnemyINProgress/BlueprintOnly'/(name+'.uasset');b=out/'Backups'/f.name;b.parent.mkdir(exist_ok=True)
 if not b.exists():shutil.copy2(f,b)
ns=runpy.run_path(str(root/'Content/Blueprints/Agents/EnemyINProgress/BlueprintOnly/Authoring/generate_blueprints.py'))
a=next(a for a in ns['assets'] if a['path'].endswith('/BP_Enemy'))
patch={'path':a['path'],'patch':True,'variables':[v for v in a['variables'] if v['name']=='ContactUsesNotify'],'graphs':[g for g in a['graphs'] if g['name'] in ['TryAttack','UpdateBrain']]}
spec=out/'ContactPatch.json';spec.write_text(json.dumps({'assets':[patch]},indent=2))
r=unreal.ProgressEnemyEditorLibrary.build_blueprint_only(str(spec));unreal.log(r);assert r.startswith('PASS'),r
r=unreal.ProgressEnemyEditorLibrary.install_enemy_melee_contact_times();(out/'ContactInstall.txt').write_text(r,encoding='utf8');unreal.log(r);assert r.startswith('PASS'),r
unreal.log('MELEE_CONTACT_INSTALL_PASS')
