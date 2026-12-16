import unreal,runpy
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/EnemyAnimationPlaytest'
runpy.run_path(str(root/'Tools/CombatEffects/regression.py'))
for name,fn in [('EnemyFixes',unreal.EnemySkillScalingLibrary.run_enemy_fix_checks),('LegPoses',unreal.ProgressEnemyEditorLibrary.verify_enemy_action_legs)]:
 r=fn();(out/(name+'.txt')).write_text(r,encoding='utf8');unreal.log(r);assert 'RESULT failures=0' in r,name
unreal.log('ANIMATION_PLAYTEST_REGRESSION_PASS')
