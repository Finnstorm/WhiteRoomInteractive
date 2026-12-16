import unreal,runpy
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/HealthAmmo'
runpy.run_path(str(root/'Tools/EnemyAnimations/final_checks.py'))
runpy.run_path(str(root/'Tools/EnemyAnimations/verify_combat_fixes.py'))
reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
paths=sorted(str(a.package_name)+'.'+str(a.asset_name) for a in reg.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine','Blueprint'),True) if str(a.package_name).startswith('/Game/') and not str(a.package_name).startswith('/Game/_EnemyFixVerification/'))
(out/'ProjectBlueprints.txt').write_text('\n'.join(paths)+'\n',encoding='utf8')
unreal.log('HEALTH_AMMO_REGRESSION_PASS blueprint_count='+str(len(paths)))
