import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'RunRewards'
paths=['/Game/Blueprints/ProgressionSystem/GI_Core','/Game/Blueprints/ProgressionSystem/BP_OurSaveGame','/Game/Blueprints/ProgressionSystem/BP_RewardManager','/Game/Blueprints/Objects/InstantUseItem/BP_Key','/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth','/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy','/Game/Blueprints/Ability-Tree/WBP_SkillTree','/Game/Blueprints/MainMenu/GM_MainMenu','/Game/MenuUI/MainMenu']
assets=unreal.EditorAssetLibrary.list_assets('/Game/Blueprints',recursive=True,include_folder=False)
paths += [p for p in assets if any(x in p.lower() for x in ['exit','exitdoor','door_end','enddoor','finish','win','gameover'])]
for p in dict.fromkeys(paths):
    obj=unreal.load_asset(p)
    if isinstance(obj,unreal.Blueprint):
        (out/(p.rsplit('/',1)[1].split('.')[0]+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(p),encoding='utf-8')
unreal.log('REWARD_INSPECTION_READY')
