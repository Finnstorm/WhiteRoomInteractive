import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'CombatEffects'
for p in ['/Game/Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerPunch','/Game/Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerpatroll','/Game/Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerBASE']:
 (out/(p.rsplit('/',1)[1]+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(p),encoding='utf8')
reg=unreal.AssetRegistryHelpers.get_asset_registry()
refs=reg.get_referencers('/Game/ShaderMats/ImpactParticleManager',unreal.AssetRegistryDependencyOptions(True,True,False,False,False))
(out/'ManagerReferences.json').write_text(json.dumps([str(p) for p in refs],indent=2),encoding='utf8')
