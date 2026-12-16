"""Focused finisher repair; preserve unrelated enemy graphs and progression."""
import unreal,runpy,json,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/EnemyFinishers';out.mkdir(parents=True,exist_ok=True)
paths=['Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy.uasset']
paths += ['Blueprints/Agents/EnemyINProgress/ActionAnimations/'+r+'/'+p+'_Finisher.uasset' for r in ['Nurse','Male','Guard'] for p in ['AS','AM']]
for rel in paths:
 src=root/'Content'/rel;dest=out/'Backups'/rel
 if not dest.exists():dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dest)
ns=runpy.run_path(str(root/'Content/Blueprints/Agents/EnemyINProgress/BlueprintOnly/Authoring/generate_blueprints.py'))
enemy=next(a for a in ns['assets'] if a['path'].endswith('/BP_Enemy'))
names={'UpdatePresentation','BeginFinisher','AlignFinisher','AdvanceFinisher'}
patch={'path':enemy['path'],'patch':True,'variables':[v for v in enemy['variables'] if v['name']=='FinishPromptVisible'],'graphs':[g for g in enemy['graphs'] if g['name'] in names]}
assert len(patch['graphs'])==len(names)
spec=out/'FinisherPatch.json';spec.write_text(json.dumps({'assets':[patch]},indent=2),encoding='utf8')
r=unreal.ProgressEnemyEditorLibrary.build_blueprint_only(str(spec));(out/'BlueprintPatch.txt').write_text(r,encoding='utf8');unreal.log(r);assert r.startswith('PASS'),r
r=unreal.ProgressEnemyEditorLibrary.repair_enemy_finishers();(out/'AnimationRepair.txt').write_text(r,encoding='utf8');unreal.log(r);assert r.startswith('PASS'),r
unreal.log('FINISHER_REPAIR_COMPLETE')
