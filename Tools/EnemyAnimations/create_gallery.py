"""Create a standalone gallery map with every rig; intended for editor pose review."""
import unreal
root='/Game/Blueprints/Agents/EnemyINProgress/ActionAnimations/'
world=unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
models={'Nurse':'/Game/Blueprints/Agents/Enemy-Agent/Models/Model_Nurse/Ch11_nonPBR','Male':'/Game/Blueprints/Agents/Enemy-Agent/Models/Male_Nurse/MaleNurse','Guard':'/Game/Blueprints/Agents/Enemy-Agent/Models/Guard/GuardV2'}
actions=[('Idle',.3),('BlockHold',.5),('TaserFire',.48),('TaserReload',.9),('HeavyUppercut',.65),('Death',.65)]
for col,(profile,meshpath) in enumerate(models.items()):
    for row,(action,time) in enumerate(actions):
        x,y=col*300,row*280
        actor=actors.spawn_actor_from_class(unreal.SkeletalMeshActor,unreal.Vector(x,y,0),unreal.Rotator())
        actor.set_actor_label(profile+' - '+action)
        component=actor.skeletal_mesh_component
        component.set_skeletal_mesh_asset(unreal.load_asset(meshpath))
        component.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        component.override_animation_data(unreal.load_asset(root+profile+'/AS_'+action),False,False,time,0)
        component.set_animation(unreal.load_asset(root+profile+'/AS_'+action))
        component.set_position(time,False)
        component.set_update_animation_in_editor(True)
        component.set_play_rate(0)
        label=actors.spawn_actor_from_class(unreal.TextRenderActor,unreal.Vector(x+70,y,190),unreal.Rotator(pitch=0,yaw=90,roll=0))
        label.text_render.set_text(profile+' '+action)
        label.text_render.set_world_size(12)
        label.text_render.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
floor=actors.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(300,700,-5))
floor.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
floor.set_actor_scale3d(unreal.Vector(12,18,.1))
light=actors.spawn_actor_from_class(unreal.DirectionalLight,unreal.Vector(0,0,500),unreal.Rotator(pitch=-45,yaw=-60,roll=0));light.light_component.set_editor_property('intensity',5)
fill=actors.spawn_actor_from_class(unreal.SkyLight,unreal.Vector(300,700,600));fill.light_component.set_editor_property('intensity',1)
post=actors.spawn_actor_from_class(unreal.PostProcessVolume,unreal.Vector(0,0,0))
post.set_editor_property('unbound',True)
settings=post.get_editor_property('settings')
settings.set_editor_property('override_auto_exposure_method',True)
settings.set_editor_property('auto_exposure_method',unreal.AutoExposureMethod.AEM_MANUAL)
settings.set_editor_property('override_auto_exposure_bias',True)
settings.set_editor_property('auto_exposure_bias',8)
post.set_editor_property('settings',settings)
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(1400,2400,1200),unreal.Rotator(pitch=-28,yaw=-130,roll=0))
assert unreal.EditorLoadingAndSavingUtils.save_map(world,root+'L_AnimationReview')
unreal.log('ANIMATION_GALLERY_READY')



