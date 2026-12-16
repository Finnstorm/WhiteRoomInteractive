import unreal,runpy,json
from pathlib import Path
r=Path(unreal.Paths.project_dir());ns=runpy.run_path(str(r/'Content/Blueprints/Agents/EnemyINProgress/BlueprintOnly/Authoring/generate_blueprints.py'))
a=next(a for a in ns['assets'] if a['path'].endswith('/BP_EnemySpawner'))
f=r/'Saved/EnemyFixes/PopulationPatch.json';f.write_text(json.dumps({'assets':[{'path':a['path'],'patch':True,'graphs':[g for g in a['graphs'] if g['name']=='SpawnPending']}]}))
report=unreal.ProgressEnemyEditorLibrary.build_blueprint_only(str(f));unreal.log(report);assert report.startswith('PASS')
