"""Read-only inventory of every Game Balance source and its exposed values."""
import unreal
from pathlib import Path

out = Path(unreal.Paths.project_saved_dir()) / 'Balancing'
out.mkdir(parents=True, exist_ok=True)
report = unreal.GameBalanceEditorLibrary.audit_balance_sources()
(out / 'Sources.txt').write_text(report, encoding='utf-8')
unreal.log(report)
assert report.endswith('RESULT failures=0\n'), 'Balance source audit failed'
unreal.log('BALANCE_SOURCE_AUDIT_PASS')
