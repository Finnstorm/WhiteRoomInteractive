import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyAudit'
root='/Game/Blueprints/Agents/EnemyINProgress/'
paths=[root+'BP_ProgressEnemy',root+'BP_ProgressEnemySpawner',root+'BlueprintOnly/BP_Enemy',root+'BlueprintOnly/BP_EnemySpawner',root+'BlueprintOnly/AC_EnemyHealth_BP','/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth','/Game/Blueprints/CombatSystem/Combat/AC_EnemyCombat']
for rig in ['Male','Guard']:
 paths += [root+'ActionAnimations/'+rig+'/BP_Enemy_'+rig,root+'ActionAnimations/'+rig+'/BP_ProgressEnemy_'+rig]
props=['bEnableLightMelee','bEnableHeavyMelee','bEnableTaser','bEnableBlock','BaseHealth','HealthPerLevel','DamageIncreasePerLevel','BaseBlockHits','BlockHitsPerLevel','SpeedIncreasePerLevel','MaximumSpeed','LightDamage','HeavyDamage','TaserDamage','SightRadius','SightHalfAngle','ProximityRadius','ProximityNoticeSeconds','PatrolSpeed','ChaseSpeed','TaserStunSeconds','CorpseLifetime','EnemyClass','MaximumAlive','MinimumPerRoom','MaximumPerRoom','Seed','bSkipPlayerSpawnRoom','Tags','EnableLight','EnableHeavy','EnableTaser','EnableBlock','HealthLevel','DamageLevel','MovementLevel','BlockLevel','LightMontages','HeavyMontages','DeathMontage','TaserReloadMontage','BlockAnimation','LightMeleeMontages','HeavyMeleeMontages']
rows={}
for p in paths:
 bp=unreal.load_asset(p)
 if not isinstance(bp,unreal.Blueprint):continue
 (out/(p.rsplit('/',1)[1]+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(p),encoding='utf8')
 cdo=unreal.get_default_object(bp.generated_class());row={}
 for prop in props:
  try:
   v=cdo.get_editor_property(prop)
   row[prop]=v if isinstance(v,(str,float,int,bool)) else str(v)
  except Exception:pass
 rows[p]=row
for cls,props in [('/Script/ProgressEnemy.ProgressEnemySettings',['bAutoCreateDungeonSpawner']),('/Script/DungeonGuidance.EnemySkillScalingSettings',['bEnabled','MaximumLevel'])]:
 cdo=unreal.get_default_object(unreal.load_class(None,cls));row={}
 for prop in props:
  try:row[prop]=cdo.get_editor_property(prop)
  except Exception:pass
 rows[cls]=row
(out/'CurrentDefaults.json').write_text(json.dumps(rows,indent=2),encoding='utf8')
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Maps/ProceduralDungeon')
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
placed=[{'name':a.get_actor_label(),'class':a.get_class().get_path_name()} for a in actors if any(t in a.get_class().get_name().lower() for t in ['enemy','spawner','generator'])]
(out/'ProceduralDungeonPlacedActors.json').write_text(json.dumps(placed,indent=2),encoding='utf8')
unreal.log('ENEMY_AUDIT_INSPECTION_PASS')
