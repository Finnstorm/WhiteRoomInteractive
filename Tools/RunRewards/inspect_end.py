import unreal,os
reg=unreal.AssetRegistryHelpers.get_asset_registry()
refs=reg.get_referencers('/Game/Blueprints/Ability-Tree/WBP_SkillTree',unreal.AssetRegistryDependencyOptions(True,True,False,False,False))
for p in list(refs)+['/Game/Blueprints/ProceduralMap/Rooms/Master_Room','/Game/Blueprints/ProceduralMap/Rooms/Real_Spawn_Room']:
 o=unreal.load_asset(str(p))
 if isinstance(o,unreal.Blueprint):
  open(os.path.join(unreal.Paths.project_saved_dir(),'RunRewards',str(p).rsplit('/',1)[1]+'.txt'),'w',encoding='utf8').write(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(str(p)))
unreal.log(str(refs))
