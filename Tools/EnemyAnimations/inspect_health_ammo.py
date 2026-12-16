import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'HealthAmmo';out.mkdir(parents=True,exist_ok=True)
for name,path in [('PlayerHealth','/Game/Blueprints/CombatSystem/Health/AC_PlayerHealth'),('HUD','/Game/MenuUI/IngameHUD'),('Healthbar','/Game/Blueprints/CombatSystem/Health/WBP_Healthbar')]:
 (out/(name+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(path),encoding='utf8')
reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
for a in reg.get_all_assets():
 if 'medkit' in str(a.package_name).lower() and str(a.asset_class_path.asset_name)=='Blueprint':
  (out/(str(a.asset_name)+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(str(a.package_name)),encoding='utf8')
unreal.log('HEALTH_AMMO_INSPECTION_COMPLETE')
