import unreal,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir())
out=root/'Saved/EnemyProgression'
original=root/'Content/Blueprints/ProgressionSystem/GI_Core.uasset'
backup=out/'GI_Core.BeforeSkillScaling.uasset'
if not backup.exists():shutil.copy2(original,backup)
report=unreal.ProgressEnemyEditorLibrary.install_skill_scaling_hooks()
(out/'Install.txt').write_text(report,encoding='utf-8')
unreal.log(report);assert report.startswith('PASS'),report
