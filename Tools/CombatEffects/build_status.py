import unreal,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/StatusParticles';out.mkdir(parents=True,exist_ok=True)
for p in ['Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter','Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_PlayerBridge','ShaderMats/ImpactParticleManager']:
 dest=out/(p.rsplit('/',1)[1]+'.BeforeStatus.uasset')
 if not dest.exists():shutil.copy2(root/'Content'/(p+'.uasset'),dest)
r=unreal.ProgressEnemyEditorLibrary.build_status_particles();(out/'Authoring.txt').write_text(r,encoding='utf8');unreal.log(r);assert 'FAIL' not in r
unreal.log('STATUS_PARTICLE_AUTHORING_PASS')
