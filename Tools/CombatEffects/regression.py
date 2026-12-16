import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'CombatEffects'
checks=[('SkillScaling',unreal.EnemySkillScalingLibrary.run_skill_scaling_checks),('AnimationPoses',unreal.ProgressEnemyEditorLibrary.verify_enemy_action_animations),('BlueprintGameplay',unreal.ProgressEnemyEditorLibrary.verify_blueprint_only),('NativeGameplay',unreal.ProgressEnemyEditorLibrary.run_integration_checks),('HealthCompatibility',unreal.ProgressEnemyEditorLibrary.run_health_merge_checks),('RunRewards',unreal.RunRewardLibrary.run_reward_checks)]
for name,fn in checks:
 r=fn();(out/(name+'.txt')).write_text(r,encoding='utf8');unreal.log(r);assert 'RESULT failures=0' in r,name
unreal.log('COMBAT_EFFECT_REGRESSION_PASS')
