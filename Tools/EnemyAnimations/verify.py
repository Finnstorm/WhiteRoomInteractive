import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyAnimations'
for name,check in [('AnimationTests',unreal.ProgressEnemyEditorLibrary.verify_enemy_action_animations),('BlueprintGameplay',unreal.ProgressEnemyEditorLibrary.verify_blueprint_only),('NativeGameplay',unreal.ProgressEnemyEditorLibrary.run_integration_checks),('HealthCompatibility',unreal.ProgressEnemyEditorLibrary.run_health_merge_checks)]:
    report=check();(out/(name+'.txt')).write_text(report,encoding='utf-8');unreal.log(name+'\n'+report)
    assert 'RESULT failures=0' in report,name
root='/Game/Blueprints/Agents/EnemyINProgress/'
checks=[]
for profile,mesh in [('Nurse','/Game/Blueprints/Agents/Enemy-Agent/Models/Model_Nurse/Ch11_nonPBR'),('Male','/Game/Blueprints/Agents/Enemy-Agent/Models/Male_Nurse/MaleNurse'),('Guard','/Game/Blueprints/Agents/Enemy-Agent/Models/Guard/GuardV2')]:
    folder=root+'ActionAnimations/'+profile+'/'
    animation=unreal.load_asset(folder+'ABP_EnemyActions').generated_class()
    for native in [False,True]:
        path=(root+'BP_ProgressEnemy' if native else root+'BlueprintOnly/BP_Enemy') if profile=='Nurse' else folder+('BP_ProgressEnemy_' if native else 'BP_Enemy_')+profile
        cdo=unreal.get_default_object(unreal.load_asset(path).generated_class())
        assert cdo.mesh.skeletal_mesh_asset==unreal.load_asset(mesh),path
        assert cdo.mesh.anim_class==animation,path
        assert len(cdo.get_editor_property('light_melee_montages' if native else 'LightMontages'))==2,path
        assert len(cdo.get_editor_property('heavy_melee_montages' if native else 'HeavyMontages'))==2,path
        checks.append('PASS '+path+' uses matching mesh, animation Blueprint and action arrays')
world=unreal.EditorLoadingAndSavingUtils.load_map(root+'ActionAnimations/L_AnimationReview')
assert world
gallery=[a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if isinstance(a,unreal.SkeletalMeshActor)]
assert len(gallery)==18,len(gallery)
for actor in gallery:
    data=actor.skeletal_mesh_component.get_editor_property('animation_data')
    assert data.get_editor_property('anim_to_play') is not None,actor.get_actor_label()
    assert data.get_editor_property('saved_position')>0,actor.get_actor_label()
checks.append('PASS Gallery reopens with 18 persisted animation references and pose times')
(out/'AssetWiringTests.txt').write_text('\n'.join(checks)+'\nRESULT failures=0\n',encoding='utf-8')
unreal.log('ENEMY_ACTION_VERIFICATION_PASS')
