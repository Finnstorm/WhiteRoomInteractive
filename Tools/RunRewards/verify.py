import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'RunRewards'
report=unreal.RunRewardLibrary.run_reward_checks()
(out/'Tests.txt').write_text(report,encoding='utf8');unreal.log(report)
assert 'RESULT failures=0' in report
for asset in ['Ability-Tree/DT_SkillTreeNodes','ProgressionSystem/DT_StatOverview']:
 dt=unreal.load_asset('/Game/Blueprints/'+asset)
 (out/(asset.rsplit('/',1)[1]+'.json')).write_text(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt),encoding='utf8')
unreal.log('RUN_REWARD_TEST_PASS')

# Verify saved graph hooks and that repricing preserved all other table data.
checks=[]
for path,title in [('/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth','Reward Enemy Death'),('/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy','Reward Enemy Death'),('/Game/Blueprints/Objects/InstantUseItem/BP_Key','Reward Key Pickup'),('/Game/Blueprints/ProceduralMap/Rooms/ExitDoor','Finish Run at Exit')]:
 dump=unreal.ProgressEnemyEditorLibrary.inspect_blueprint(path)
 assert title.lower() in dump.lower(),path
 checks.append('PASS persisted reward hook: '+path)
dump=unreal.ProgressEnemyEditorLibrary.inspect_blueprint('/Game/Blueprints/Ability-Tree/WBP_SkillTree')
assert 'Reset Ability Tree for Testing' not in dump
checks.append('PASS tree exit saves instead of invoking the debug reset')
current=json.loads((out/'DT_SkillTreeNodes.json').read_text(encoding='utf8'))
before=json.loads((out.parent/'EnemyProgression/DT_SkillTreeNodes.json').read_text(encoding='utf8'))
old={r['Name']:r for r in before}
assert len(current)==len(old)==52
for row in current:
 assert {k:v for k,v in row.items() if k!='Cost'}=={k:v for k,v in old[row['Name']].items() if k!='Cost'},row['Name']
checks.append('PASS all 52 rows preserve requirements, effects, descriptions, icons and identifiers')
rows=json.loads((out/'DT_StatOverview.json').read_text(encoding='utf8'))
assert next(r for r in rows if r['Name']=='Jumps')['Rewardnterval']==0
checks.append('PASS jumping tracks stats without awarding currency')
(out/'AssetTests.txt').write_text('\n'.join(checks)+'\nRESULT failures=0\n',encoding='utf8')
unreal.log('RUN_REWARD_ASSET_PASS')
