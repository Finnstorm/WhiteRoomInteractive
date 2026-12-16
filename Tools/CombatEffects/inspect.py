import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'CombatEffects'
paths=['/Game/ShaderMats/ImpactParticleManager','/Game/ShaderMats/M_Shaders/ImpactManager','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/BP_Enemy_Base','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/AI/Tasks/BTT_Wield_Sword','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/AI/Tasks/BTT_SeathSword','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemies/AI/Decorators/BTD_IsWeildingSword','/Game/Blueprints/Agents/Player-Agent/Animations/ABP_test']
for p in paths:
 (out/(p.rsplit('/',1)[1]+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(p),encoding='utf8')
reg=unreal.AssetRegistryHelpers.get_asset_registry()
reg.search_all_assets(True)
rows=[]
for a in reg.get_all_assets():
 p=str(a.package_name);c=str(a.asset_class_path.asset_name)
 if p.startswith('/Game/') and c in ['NiagaraSystem','ParticleSystem','StaticMesh'] and (c!='StaticMesh' or any(n in p.lower() for n in ['sword','knife','weapon'])):
  rows.append({'path':p,'class':c})
(out/'Effects.json').write_text(json.dumps(rows,indent=2),encoding='utf8')
unreal.log('EFFECT_INSPECTION_PASS')
