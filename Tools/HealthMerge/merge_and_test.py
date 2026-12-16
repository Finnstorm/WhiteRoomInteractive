"""Run in UnrealEditor-Cmd with -run=pythonscript -script=<this file>."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
out = root / 'Saved/HealthMerge'
assert unreal.ProgressEnemyEditorLibrary.install_health_compatibility(), 'Merged Blueprint compilation/save failed'
path = '/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth'
(out/'Merged.txt').write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(path), encoding='utf-8')
for filename, check in [
    ('FocusedTests.txt', unreal.ProgressEnemyEditorLibrary.run_health_merge_checks),
    ('NativeIntegration.txt', unreal.ProgressEnemyEditorLibrary.run_integration_checks),
]:
    report = check()
    (out/filename).write_text(report, encoding='utf-8')
    unreal.log(filename+'\n'+report)
    assert 'RESULT failures=0' in report, filename
unreal.log('HEALTH_MERGE_PASS')
