"""Repair animation assets in place; keep enemy roles, AI and Blueprint graphs intact."""
import unreal,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());out=root/'Saved/EnemyLegs';out.mkdir(parents=True,exist_ok=True)
content=root/'Content/Blueprints/Agents/EnemyINProgress/ActionAnimations'
for rig in ['Nurse','Male','Guard']:
 for f in (content/rig).glob('*.uasset'):
  if f.stem.startswith(('AS_','AM_')):
   target=out/'Backups'/rig/f.name
   if not target.exists():target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(f,target)
r=unreal.ProgressEnemyEditorLibrary.repair_enemy_action_legs();unreal.log(r);(out/'Repair.txt').write_text(r,encoding='utf8');assert r.startswith('PASS'),r
r=unreal.ProgressEnemyEditorLibrary.verify_enemy_action_legs();unreal.log(r);(out/'LegTests.txt').write_text(r,encoding='utf8');assert 'RESULT failures=0' in r,r
unreal.log('ENEMY_LEG_REPAIR_PASS')
