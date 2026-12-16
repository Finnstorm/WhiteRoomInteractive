import unreal,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/HealthAmmo';out.mkdir(parents=True,exist_ok=True)
for rel in ['Blueprints/CombatSystem/Health/AC_PlayerHealth.uasset','Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter.uasset','Blueprints/CombatSystem/Combat/AC_CombatSystem.uasset','MenuUI/IngameHUD.uasset']:
 src=root/'Content'/rel;dest=out/'Backups'/rel
 if not dest.exists():dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dest)
r=unreal.ProgressEnemyEditorLibrary.install_player_health_refresh();(out/'HealthPatch.txt').write_text(r,encoding='utf8');unreal.log(r);assert r.startswith('PASS'),r
unreal.log('HEALTH_PRESENTATION_PATCH_COMPLETE')
