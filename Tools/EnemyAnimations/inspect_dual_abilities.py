import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'DualAbilities';out.mkdir(parents=True,exist_ok=True)
for name in ['DT_SkillTreeNodes','DT_BountyHunterUpgrades','DT_EntertainerUpgrades']:
 table=unreal.load_asset('/Game/Blueprints/Ability-Tree/'+name)
 (out/(name+'.json')).write_text(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table),encoding='utf8')
for name,path in [('GI','/Game/Blueprints/ProgressionSystem/GI_Core'),('Tree','/Game/Blueprints/Ability-Tree/WBP_SkillTree')]:
 (out/(name+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(path),encoding='utf8')
unreal.log('DUAL_ABILITY_INSPECTION_COMPLETE')
