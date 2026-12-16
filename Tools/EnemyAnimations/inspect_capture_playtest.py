import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'DualAbilities';out.mkdir(parents=True,exist_ok=True)
for name in ['BP_FlattenCaptureRig','BP_FlattenCapturePool','BP_ProjectionTargetPool','BP_FlattenedProjection']:
 (out/(name+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint('/Game/ShaderMats/3Dto2D/'+name),encoding='utf8')
unreal.log('CAPTURE_PLAYTEST_INSPECTION_COMPLETE')
