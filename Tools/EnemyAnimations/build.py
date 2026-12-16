"""Patch action functions, create full-body animation sets and wire all three rigs."""
import json,runpy,shutil
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir())
out=root/'Saved/EnemyAnimations'
for rel in [
 'Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy.uasset',
 'Blueprints/Agents/EnemyINProgress/BP_ProgressEnemy.uasset',
 *['Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/'+n+'.uasset' for n in ['BP_Enemy_punch','BP_Enemy_punch_Male','BP_Enemy_punch_Guard']],
]:
    dest=out/'Backups'/rel
    if not dest.exists():
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(root/'Content'/rel,dest)
author=root/'Content/Blueprints/Agents/EnemyINProgress/BlueprintOnly/Authoring'
namespace=runpy.run_path(str(author/'generate_blueprints.py'))
enemy=next(a for a in namespace['assets'] if a['path'].endswith('/BP_Enemy'))
names={'SetState','TryBlock','TryAttack','UpdateBrain','Die','BeginRagdoll','ReceiveCombatDamage'}
variables={'ActiveMeleeMontage','TaserMontage','TaserReloadMontage','BlockHitMontage','DeathMontage','LightMontages','HeavyMontages','ReloadingVisual','DeathFromFinisher'}
patch={'path':enemy['path'],'patch':True,'variables':[v for v in enemy['variables'] if v['name'] in variables],'graphs':[g for g in enemy['graphs'] if g['name'] in names]}
spec=out/'ActionPatch.json';spec.write_text(json.dumps({'assets':[patch]},indent=2),encoding='utf-8')
assert len(patch['graphs'])==len(names)
report=unreal.ProgressEnemyEditorLibrary.build_blueprint_only(str(spec))
(out/'BlueprintPatch.txt').write_text(report,encoding='utf-8')
unreal.log(report);assert report.startswith('PASS'),report
report=unreal.ProgressEnemyEditorLibrary.build_enemy_action_animations()
(out/'Build.txt').write_text(report,encoding='utf-8')
unreal.log(report);assert report.startswith('PASS\n'),report
unreal.log('ENEMY_ACTION_BUILD_PASS')
