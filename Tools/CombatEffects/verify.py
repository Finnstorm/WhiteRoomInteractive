import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'CombatEffects'
r=unreal.CombatEffectLibrary.run_effect_checks();(out/'EffectTests.txt').write_text(r,encoding='utf8');unreal.log(r);assert 'RESULT failures=0' in r
unreal.log('COMBAT_EFFECT_TEST_PASS')
reg=unreal.AssetRegistryHelpers.get_asset_registry()
reg.search_all_assets(True)
blueprints=reg.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine','Blueprint'),True)
paths=sorted(str(a.package_name)+'.'+str(a.asset_name) for a in blueprints if str(a.package_name).startswith('/Game/'))
(out/'ProjectBlueprints.txt').write_text('\n'.join(paths)+'\n',encoding='utf8')
unreal.log('PROJECT_BLUEPRINT_COUNT '+str(len(paths)))
