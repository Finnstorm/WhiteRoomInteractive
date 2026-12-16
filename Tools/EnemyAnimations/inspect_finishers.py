import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyFinishers';out.mkdir(parents=True,exist_ok=True)
for name,path in [('Prompt','/Game/Blueprints/CombatSystem/Combat/Finisher/WBP_Finish'),('Health','/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth'),('Player','/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter')]:
 (out/(name+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(path),encoding='utf8')
paths=['/Game/Blueprints/CombatSystem/Animations/EnemyFinisherStruggleSuperrMontageGayMan','/Game/Blueprints/Agents/EnemyINProgress/Animations/Progress_EnemyFinisherStruggleSuperrMontageGayMan','/Game/Blueprints/CombatSystem/Animations/Superhuman_Choke_Lift_Montage']
paths += ['/Game/Blueprints/Agents/EnemyINProgress/ActionAnimations/'+r+'/'+p+'_Finisher' for r in ['Nurse','Male','Guard'] for p in ['AS','AM']]
paths += ['/Game/Blueprints/Agents/Player-Agent/Animations/Combat/HitReactions/EnemyFinisherStruggle']
data=[]
for path in paths:
 a=unreal.load_asset(path);d={'path':path,'class':a.get_class().get_name(),'length':a.get_play_length(),'skeleton':str(a.get_editor_property('skeleton'))}
 for prop in ['enable_root_motion','force_root_lock','root_motion_root_lock','rate_scale','slot_anim_tracks','blend_in','blend_out','blend_out_trigger_time']:
  try:d[prop]=str(a.get_editor_property(prop))
  except Exception:pass
 data.append(d)
(out/'Assets.json').write_text(json.dumps(data,indent=2),encoding='utf8')
unreal.log('FINISHER_INSPECTION_COMPLETE')
