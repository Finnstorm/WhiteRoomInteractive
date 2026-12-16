"""Reopen the saved merged asset in a fresh Unreal process, then repeat focused checks."""
from pathlib import Path
import unreal
out=Path(unreal.Paths.project_saved_dir())/'HealthMerge'
report=unreal.ProgressEnemyEditorLibrary.run_health_merge_checks()
(out/'ReopenTests.txt').write_text(report,encoding='utf-8')
unreal.log(report)
assert 'RESULT failures=0' in report
unreal.log('HEALTH_MERGE_REOPEN_PASS')
