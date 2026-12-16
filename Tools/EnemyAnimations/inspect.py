import json
from pathlib import Path
import unreal
out=Path(unreal.Paths.project_saved_dir())/'EnemyAnimations'
reg=unreal.AssetRegistryHelpers.get_asset_registry()
reg.search_all_assets(True)
records=[]
for data in reg.get_assets_by_path('/Game',recursive=True):
    kind=str(data.asset_class_path.asset_name)
    if kind not in ['AnimSequence','AnimMontage','BlendSpace','BlendSpace1D','AnimBlueprint','Skeleton','SkeletalMesh']:continue
    path=str(data.package_name)
    if kind in ['Skeleton','SkeletalMesh'] and not any(x in path for x in ['/Agents/','/Characters/']):continue
    row={'path':path,'type':kind}
    obj=data.get_asset()
    if not obj:continue
    for prop in ['skeleton','target_skeleton','sequence_length','rate_scale','enable_root_motion','blend_parameters','sample_data']:
        try:row[prop]=str(obj.get_editor_property(prop))
        except:pass
    if kind in ['AnimSequence','AnimMontage']:
        row['length']=obj.get_play_length()
    records.append(row)
(out/'Inventory.json').write_text(json.dumps(records,indent=2),encoding='utf-8')
paths=['/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/BP_Enemy','/Game/Blueprints/Agents/EnemyINProgress/BlueprintOnly/ABP_Enemy','/Game/Blueprints/Agents/EnemyINProgress/BP_ProgressEnemy','/Game/Blueprints/Agents/EnemyINProgress/ABP_ProgressEnemy','/Game/Blueprints/Agents/Player-Agent/BP_FirstPersonCharacter','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/BP_Enemy_punch','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/BP_Enemy_punch_Male','/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/BP_Enemy_punch_Guard']
for path in paths:
    report=unreal.ProgressEnemyEditorLibrary.inspect_blueprint(path)
    (out/(path.rsplit('/',1)[1]+'.txt')).write_text(report,encoding='utf-8')
unreal.log('ANIMATION_INVENTORY_READY '+str(len(records)))
