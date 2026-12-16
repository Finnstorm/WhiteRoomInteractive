import unreal,json,uuid
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyFixes'
path='/Game/_EnemyFixVerification/GI_Isolated';assert not unreal.EditorAssetLibrary.does_asset_exist(path)
f=unreal.BlueprintFactory();f.set_editor_property('parent_class',unreal.load_class(None,'/Game/Blueprints/ProgressionSystem/GI_Core.GI_Core_C'))
b=unreal.AssetToolsHelpers.get_asset_tools().create_asset('GI_Isolated','/Game/_EnemyFixVerification',unreal.Blueprint,f)
slot='Codex_EnemyFixSmoke_'+uuid.uuid4().hex
unreal.get_default_object(b.generated_class()).set_editor_property('Slot Name',slot)
unreal.BlueprintEditorLibrary.compile_blueprint(b);assert unreal.EditorAssetLibrary.save_loaded_asset(b)
(out/'SmokeSetup.json').write_text(json.dumps({'asset':path,'slot':slot}))
unreal.log('ISOLATED_SMOKE_PREPARED')
