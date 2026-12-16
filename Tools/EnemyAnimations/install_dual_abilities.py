import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/DualAbilities';out.mkdir(parents=True,exist_ok=True)
path='/Game/Blueprints/Ability-Tree/DT_SkillTreeNodes'
source=root/'Content/Blueprints/Ability-Tree/DT_SkillTreeNodes.uasset';backup=out/'DT_SkillTreeNodes.Before.uasset'
if not backup.exists():shutil.copy2(source,backup)
table=unreal.load_asset(path)
before=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
text='Buying both this node and the end node of the other tree allows you to use the signature abilities of both trees at the same time.'
targets={'Entertainer_Special','BountyHunter_Special'}
rows=json.loads(json.dumps(before));found=set()
for row in rows:
 if row['Name'] in targets:row['Description']=text;found.add(row['Name'])
assert found==targets
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table,json.dumps(rows))
assert unreal.EditorAssetLibrary.save_loaded_asset(table)
after=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
for old,new in zip(before,after):
 assert old['Name']==new['Name']
 for key in old:
  if key=='Description' and old['Name'] in targets:assert text in new[key]
  else:assert old[key]==new[key],(old['Name'],key)
(out/'NodesAfter.json').write_text(json.dumps(after,indent=2),encoding='utf8')
unreal.log('DUAL_ABILITY_DESCRIPTIONS_PASS: only the two mastery descriptions changed')
