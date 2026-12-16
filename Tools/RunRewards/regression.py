import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'RunRewards'
for name,fn in [('SkillScaling',unreal.EnemySkillScalingLibrary.run_skill_scaling_checks),('AnimationPoses',unreal.ProgressEnemyEditorLibrary.verify_enemy_action_animations),('BlueprintGameplay',unreal.ProgressEnemyEditorLibrary.verify_blueprint_only),('NativeGameplay',unreal.ProgressEnemyEditorLibrary.run_integration_checks),('HealthCompatibility',unreal.ProgressEnemyEditorLibrary.run_health_merge_checks)]:
 report=fn();(out/(name+'.txt')).write_text(report,encoding='utf8');unreal.log(report)
 assert 'RESULT failures=0' in report,name
unreal.log('RUN_REWARD_REGRESSION_PASS')
