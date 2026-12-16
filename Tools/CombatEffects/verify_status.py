import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'StatusParticles';out.mkdir(parents=True,exist_ok=True)
r=unreal.CombatEffectLibrary.run_status_effect_checks();(out/'Tests.txt').write_text(r,encoding='utf8');unreal.log(r);assert 'RESULT failures=0' in r
unreal.log('STATUS_PARTICLE_TEST_PASS')
