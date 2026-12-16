import unreal, runpy
from pathlib import Path
root = Path(unreal.Paths.project_dir())
for script in ['Tools/Balancing/verify.py', 'Tools/EnemyAnimations/final_health_ammo_checks.py', 'Tools/EnemyAnimations/verify_dual_abilities.py']:
    runpy.run_path(str(root / script))
unreal.log('BALANCING_AND_GAMEPLAY_REGRESSION_PASS')
