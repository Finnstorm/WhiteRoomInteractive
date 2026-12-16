import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyProgression'
paths=['/Game/Blueprints/ProgressionSystem/GI_Core','/Game/Blueprints/ProgressionSystem/BP_OurSaveGame','/Game/Blueprints/Ability-Tree/WBP_SkillTree','/Game/Blueprints/Ability-Tree/WBP_SkillNode','/Game/Blueprints/ProgressionSystem/WBP_StatRow','/Game/Blueprints/ProgressionSystem/WBP_StatScreen','/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_PlayerBridge','/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter']
for path in paths:
    report=unreal.ProgressEnemyEditorLibrary.inspect_blueprint(path)
    (out/(path.rsplit('/',1)[1]+'.txt')).write_text(report,encoding='utf-8')
for path in ['/Game/Blueprints/ProgressionSystem/DT_StatOverview','/Game/Blueprints/Ability-Tree/DT_SkillTreeNodes']:
    asset=unreal.load_asset(path)
    (out/(path.rsplit('/',1)[1]+'.json')).write_text(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset),encoding='utf-8')
unreal.log('ENEMY_PROGRESSION_INSPECTION_READY')
