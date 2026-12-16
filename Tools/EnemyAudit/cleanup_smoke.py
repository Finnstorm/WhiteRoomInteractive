import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir());data=json.loads((root/'Saved/EnemyFixes/SmokeSetup.json').read_text())
assert data['asset']=='/Game/_EnemyFixVerification/GI_Isolated';assert data['slot'].startswith('Codex_EnemyFixSmoke_')
if unreal.EditorAssetLibrary.does_asset_exist(data['asset']):assert unreal.EditorAssetLibrary.delete_asset(data['asset'])
f=root/'Saved/SaveGames'/(data['slot']+'.sav')
if f.exists():f.unlink()
unreal.log('ISOLATED_SMOKE_CLEANED')
