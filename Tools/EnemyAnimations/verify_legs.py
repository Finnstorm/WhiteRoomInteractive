import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyLegs'
r=unreal.ProgressEnemyEditorLibrary.verify_enemy_action_legs();(out/'LegTests.txt').write_text(r,encoding='utf8');unreal.log(r);assert 'RESULT failures=0' in r,r
unreal.log('ENEMY_LEG_VERIFICATION_PASS')
