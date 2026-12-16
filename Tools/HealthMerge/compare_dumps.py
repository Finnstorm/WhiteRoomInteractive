from pathlib import Path
import difflib,re,json
root=Path(__file__).resolve().parents[2]
out=root/'Saved/HealthMerge'
f=(out/'Finn.txt').read_text(encoding='utf-8')
m=(out/'Marcel.txt').read_text(encoding='utf-8')
(out/'Finn_vs_Marcel.diff').write_text(''.join(difflib.unified_diff(f.splitlines(True),m.splitlines(True),fromfile='Finn',tofile='Marcel')),encoding='utf-8')
def graphs(text):
    result={}
    for block in re.split(r'^GRAPH ',text,flags=re.M)[1:]:
        name,body=block.split('\n',1)
        result[name]={x.group(1):x.group(0) for x in re.finditer(r'^ NODE (\S+).*?(?=^ NODE |\Z)',body,re.M|re.S)}
    return result
fg,mg=graphs(f),graphs(m)
summary={}
for graph in fg.keys()|mg.keys():
    fn,mn=fg.get(graph,{}),mg.get(graph,{})
    summary[graph]={'finn_nodes':len(fn),'marcel_nodes':len(mn),'finn_only':[v.splitlines()[0] for k,v in fn.items() if k not in mn], 'marcel_only':[v.splitlines()[0] for k,v in mn.items() if k not in fn], 'changed':[fn[k].splitlines()[0] for k in fn.keys()&mn.keys() if fn[k]!=mn[k]]}
(out/'NodeChanges.json').write_text(json.dumps(summary,indent=2),encoding='utf-8')
print(json.dumps(summary,indent=2))
