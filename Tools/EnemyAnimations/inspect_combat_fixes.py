import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyCombatFixes';out.mkdir(parents=True,exist_ok=True)
for name,path in [('Sanity','/Game/ShaderMats/Sanity'),('PlayerCombat','/Game/Blueprints/CombatSystem/Combat/AC_CombatSystem'),('Player','/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter'),('EnemyHealth','/Game/Blueprints/CombatSystem/Health/AC_EnemyHealth')]:
 (out/(name+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(path),encoding='utf8')
unreal.log('COMBAT_FIX_INSPECTION_PASS')
