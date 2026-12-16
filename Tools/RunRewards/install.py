import unreal, shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir())
out=root/'Saved/RunRewards';backup=out/'BeforeRewards';backup.mkdir(parents=True,exist_ok=True)
paths=['Blueprints/CombatSystem/Health/AC_EnemyHealth','Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy','Blueprints/Objects/InstantUseItem/BP_Key','Blueprints/ProceduralMap/Rooms/ExitDoor','Blueprints/Ability-Tree/WBP_SkillTree','Blueprints/Ability-Tree/DT_SkillTreeNodes','Blueprints/ProgressionSystem/DT_StatOverview']
for p in paths:
 target=backup/(p.rsplit('/',1)[1]+'.uasset')
 if not target.exists():shutil.copy2(root/'Content'/(p+'.uasset'),target)
report=unreal.ProgressEnemyEditorLibrary.install_run_rewards()
(out/'Install.txt').write_text(report,encoding='utf8');unreal.log(report)
assert 'FAIL' not in report
unreal.log('RUN_REWARD_INSTALL_PASS')
