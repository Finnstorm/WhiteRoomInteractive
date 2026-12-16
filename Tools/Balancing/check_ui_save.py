"""Check the temporary health edit made using Game Balance's Save / Compile button."""
import unreal
from pathlib import Path
report = unreal.GameBalanceEditorLibrary.audit_balance_sources()
assert 'AC_PlayerHealth_GEN_VARIABLE.MaxHealth = 111.000000' in report
out = Path(unreal.Paths.project_saved_dir()) / 'Balancing'
(out / 'UISave.txt').write_text('PASS UI edit compiled, saved and reloaded the attached player health template as 111.\n', encoding='utf-8')
unreal.log('BALANCE_UI_SAVE_RELOAD_PASS')
