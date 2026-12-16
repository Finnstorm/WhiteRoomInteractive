import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyProgression'
report=unreal.EnemySkillScalingLibrary.run_skill_scaling_checks()
(out/'SkillScalingTests.txt').write_text(report,encoding='utf-8')
unreal.log(report)
assert 'RESULT failures=0' in report
settings=unreal.get_default_object(unreal.load_class(None,'/Script/DungeonGuidance.EnemySkillScalingSettings'))
rows={str(k):{name:v.get_editor_property(name) for name in ['Damage','Block','Health','MovementSpeed']} for k,v in settings.get_editor_property('NodeContributions').items()}
(out/'EffectiveNodeMapping.json').write_text(json.dumps(rows,indent=2),encoding='utf-8')
unreal.log('ENEMY_SKILL_SCALING_PASS')
