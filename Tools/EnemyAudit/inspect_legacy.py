import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyAudit'
paths=['/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/BP_EnemySpawner','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/BP_EnemySpawnerMale','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/BP_EnemySpawnerGuard','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/BP_Enemy_punch','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/BP_Enemy_punch_Male','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/BP_Enemy_punch_Guard','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/BP_Enemy_Base']
for p in paths:
 (out/(p.rsplit('/',1)[1]+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(p),encoding='utf8')
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/ProceduralDungeon')
rows=[]
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
 if 'spawner' in a.get_class().get_name().lower():
  row={'actor':a.get_actor_label(),'class':a.get_class().get_path_name()}
  for n in ['EnemyClass','bAutoSpawn','AutoSpawn','EnemiesPerRoom','MaxEnemies','SpawnCount','EnableSpawn','PrimaryActorTick','Tags']:
   try:row[n]=str(a.get_editor_property(n))
   except Exception:pass
  rows.append(row)
(out/'PlacedSpawnerOverrides.json').write_text(json.dumps(rows,indent=2),encoding='utf8')
unreal.log('LEGACY_ENEMY_AUDIT_PASS')
