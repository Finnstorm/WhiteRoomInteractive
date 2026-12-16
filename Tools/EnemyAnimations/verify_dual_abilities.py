import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'DualAbilities';out.mkdir(parents=True,exist_ok=True)
report=unreal.SignatureAbilityLibrary.run_dual_signature_checks()
(out/'Tests.txt').write_text(report,encoding='utf8');unreal.log(report)
assert 'RESULT failures=0' in report,report
unreal.log('DUAL_SIGNATURE_CHECKS_PASS')
