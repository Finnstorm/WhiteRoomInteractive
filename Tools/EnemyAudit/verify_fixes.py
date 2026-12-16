import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyFixes'
r=unreal.EnemySkillScalingLibrary.run_enemy_fix_checks();(out/'IntegrationTests.txt').write_text(r,encoding='utf8');unreal.log(r);assert 'RESULT failures=0' in r,r
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/ProceduralDungeon')
sp=[a for a in actors.get_all_level_actors() if isinstance(a,unreal.ProgressEnemySpawner)]
assert len(sp)==1
assert not [a for a in actors.get_all_level_actors() if a.get_class().get_path_name().startswith('/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/BP_EnemySpawner')]
s=sp[0];assert s.get_editor_property('bUseSpawnMix');assert len(s.get_editor_property('SpawnMix'))==3
unreal.log('ENEMY_FIX_INTEGRATION_PASS')
