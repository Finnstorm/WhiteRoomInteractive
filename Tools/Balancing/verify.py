"""Validate settings through production scaling / reward paths with an isolated save."""
import unreal, runpy
from pathlib import Path
root = Path(unreal.Paths.project_dir())
runpy.run_path(str(root / 'Tools/Balancing/audit.py'))
report = unreal.RunBalanceLibrary.run_balance_checks()
(root / 'Saved/Balancing/Tests.txt').write_text(report, encoding='utf-8')
unreal.log(report)
assert 'RESULT failures=0' in report, report
unreal.log('BALANCE_RUNTIME_CHECKS_PASS')
