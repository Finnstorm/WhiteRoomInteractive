import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyCombatFixes'
r=unreal.EntertainerCombatEvents.run_enemy_combat_checks();(out/'CombatTests.txt').write_text(r,encoding='utf8');unreal.log(r);assert 'RESULT failures=0' in r,r
unreal.log('ENEMY_COMBAT_CHECKS_PASS')
