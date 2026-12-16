"""Evaluate saved review poses in the editor and frame the complete gallery."""
import unreal
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for actor in actors.get_all_level_actors():
    if isinstance(actor,(unreal.SkeletalMeshActor,unreal.TextRenderActor)):
        if isinstance(actor,unreal.SkeletalMeshActor):actor.skeletal_mesh_component.set_update_animation_in_editor(True)
        actor.set_is_temporarily_hidden_in_editor(False)
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(1400,2400,1200),unreal.Rotator(pitch=-28,yaw=-123,roll=0))
unreal.log('FULL_ANIMATION_GALLERY_READY')
