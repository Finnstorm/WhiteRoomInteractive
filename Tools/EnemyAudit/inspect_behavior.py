import unreal
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'EnemyAudit'
base='/Game/Blueprints/Agents/Enemy-Agent/EnemyAI/Enemy_punch/Behaviour/'
for p in [base+'AIC_Enemy_Base',base+'Tasks/BTT_MoveToIdealRange',base+'Tasks/BTT_MoveAlongRoute',base+'Tasks/BTT_DefaultAttack']:
 (out/(p.rsplit('/',1)[1]+'.txt')).write_text(unreal.ProgressEnemyEditorLibrary.inspect_blueprint(p),encoding='utf8')
lines=[]
def prop(o,n):
 try:return o.get_editor_property(n)
 except Exception:return None
def visit(n,depth=0,seen=None):
 if not n:return
 if seen is None:seen=set()
 p=n.get_path_name()
 if p in seen:return
 seen.add(p)
 lines.append('  '*depth+str(n.get_class().get_name())+' '+str(prop(n,'NodeName')))
 for name in ['QueryTemplate','BehaviorAsset','DefaultBehaviorAsset','InjectTag','BlackboardKey','WaitTime']:
  v=prop(n,name)
  if v is not None:lines.append('  '*(depth+1)+name+'='+str(v))
 for child in prop(n,'Children') or []:
  for d in prop(child,'Decorators') or []:visit(d,depth+1,seen)
  visit(prop(child,'ChildComposite'),depth+1,seen);visit(prop(child,'ChildTask'),depth+1,seen)
for name in ['BT_Enemy_Base','SubTree/BT_SubTree_Passive','SubTree/BT_SubTree_Seeking','SubTree/BT_SubTree_Investigating','SubTree/BT_SubTree_Frozen']:
 t=unreal.load_asset(base+'Tree/'+name);lines.append('\nTREE '+name);visit(prop(t,'RootNode'))
(out/'LegacyBehaviorTrees.txt').write_text('\n'.join(lines),encoding='utf8')
unreal.log('LEGACY_BEHAVIOR_AUDIT_PASS')
