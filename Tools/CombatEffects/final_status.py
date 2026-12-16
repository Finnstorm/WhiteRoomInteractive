import unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/StatusParticles'
r=unreal.ProgressEnemyEditorLibrary.build_status_particles();(out/'Authoring.txt').write_text(r,encoding='utf8');unreal.log(r);assert 'FAIL' not in r
r=unreal.CombatEffectLibrary.run_status_effect_checks();(out/'Tests.txt').write_text(r,encoding='utf8');unreal.log(r);assert 'RESULT failures=0' in r
unreal.log('STATUS_PARTICLE_FINAL_PASS')
