import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/CombatEffects';backup=out/'BeforeEffects';backup.mkdir(parents=True,exist_ok=True)
paths=['ShaderMats/ImpactParticleManager','Blueprints/CombatSystem/Health/AC_EnemyHealth','Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy','Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/BP_Enemy_Base','Blueprints/Agents/Player-Agent/Animations/ABP_test','Blueprints/ProceduralMap/Rooms/C_Hallway_alt_1','Blueprints/ProceduralMap/Rooms/Rooms_Old/Spawn_Room','Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerPunch','Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerpatroll','Blueprints/Objects/Enemies/EnemySpawner/EnemySpawnerBASE','Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/AI/Decorators/BTD_IsWeildingSword']
for p in paths:
 target=backup/(p.rsplit('/',1)[1]+'.uasset')
 if not target.exists():shutil.copy2(root/'Content'/(p+'.uasset'),target)
for name,fn in [('SwordRepair',unreal.ProgressEnemyEditorLibrary.repair_legacy_compilation),('EffectsInstall',unreal.ProgressEnemyEditorLibrary.install_combat_effects)]:
 report=fn();(out/(name+'.txt')).write_text(report,encoding='utf8');unreal.log(report);assert 'FAIL' not in report,name
unreal.log('COMBAT_EFFECT_INSTALL_PASS')


