from pathlib import Path
import re
root=Path(__file__).resolve().parents[2]
out=root/'Saved/HealthMerge'
def parse(text):
    props=[x for x in text.splitlines() if x.startswith('PROPERTY ')]
    nodes={}
    for block in re.split(r'^GRAPH ',text,flags=re.M)[1:]:
        graph,body=block.split('\n',1)
        for n in re.finditer(r'^ NODE (\S+) (.*?)(?=^ NODE |\Z)',body,re.M|re.S):
            lines=n.group(2).splitlines()
            pins={}
            for line in lines[1:]:
                if not line.startswith('  PIN '):continue
                lhs,*links=line[6:].split(' -> ')
                pin,value=lhs.split(' = ',1)
                pins[pin]=(value,set(links))
            nodes[(graph,n.group(1))]=(lines[0],pins)
    return props,nodes
mp,mn=parse((out/'Marcel.txt').read_text(encoding='utf-8'))
cp,cn=parse((out/'Merged.txt').read_text(encoding='utf-8'))
assert mp==cp,'Marcel defaults changed'
removed=[]
for key,(title,pins) in mn.items():
    assert key in cn,('Node removed',key)
    newtitle,newpins=cn[key]
    assert title==newtitle,('Node function changed',key,title,newtitle)
    for pin,(value,links) in pins.items():
        assert pin in newpins,('Pin removed',key,pin)
        newvalue,newlinks=newpins[pin]
        assert value==newvalue,('Pin default changed',key,pin,value,newvalue)
        for edge in links-newlinks:
            removed.append((key,pin,edge))
# Eight outgoing event links and their eight reciprocal incoming links are intentionally replaced.
assert len(removed)==16,removed
for key,pin,edge in removed:
    if pin=='then':
        assert mn[key][0].endswith('Custom Event') or mn[key][0].startswith('Event '),('Non-event output disconnected',key,pin,edge)
    else:
        assert pin=='execute',('Data connection removed',key,pin,edge)
report=f'PASS All {len(mn)} Marcel nodes retained with identical titles and pin defaults\nPASS All {len(mp)} reflected defaults retained\nPASS Exactly eight event execution links replaced; all other original connections retained\nPASS {len(cn)-len(mn)} compatibility nodes added\nRESULT failures=0\n'
(out/'GraphPreservation.txt').write_text(report,encoding='utf-8')
print(report)

