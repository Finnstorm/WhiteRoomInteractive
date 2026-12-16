"""Check actual standalone-game samples against the authored animation contact frames."""
import csv,math,json
from pathlib import Path
r=Path(__file__).resolve().parents[2]/'Saved/EnemyAnimationPlaytest'
rows=list(csv.DictReader((r/'Samples.csv').open()));events=list(csv.DictReader((r/'Events.csv').open()))
markers={(x['Rig'],x['Action']):float(x['ContactSeconds']) for x in csv.DictReader((r/'ContactTimes.csv').open())}
report=[];timings=[]
def check(ok,label):
 report.append(('PASS ' if ok else 'FAIL ')+label)
for rig in ['Nurse','Male','Guard']:
 for phase in ['1','2']:
  hits=[x for x in events if x['Rig']==rig and x['Phase']==phase]
  check(len(hits)==1,f'{rig} phase {phase}: exactly one damage event')
  if len(hits)!=1:continue
  action=('HeavyUppercut' if phase=='1' else 'HeavyElbow') if rig=='Male' else ('LightLeft' if phase=='1' else 'LightRight')
  rate=.75 if rig=='Male' else 1.35
  clip=float(hits[0]['MontageTime']);expected=markers[rig,action]
  samples=[x for x in rows if x['Rig']==rig and x['Phase']==phase]
  index=min(range(len(samples)),key=lambda i:abs(float(samples[i]['Time'])-float(hits[0]['Time'])))
  dt=float(samples[index]['Time'])-float(samples[max(0,index-1)]['Time'])
  error=(clip-expected)/rate
  check(-.002<=error<=dt+.003,f'{rig} {action}: damage occurs on first rendered frame reaching contact ({error*1000:.1f} ms, frame {dt*1000:.1f} ms)')
  check(abs(error)<.04,f'{rig} {action}: contact-to-damage delay stays below 40 ms')
  timings.append({'rig':rig,'action':action,'contact_seconds':expected,'damage_clip_time':clip,'delay_ms':round(error*1000,3),'frame_ms':round(dt*1000,3)})
 check(not any(x['Rig']==rig and x['Phase']=='7' for x in events),f'{rig}: missed swing deals no damage')
 check(sum(x['Rig']==rig and x['Phase']=='8' for x in events)==1,f'{rig}: taking a nonlethal hit preserves the committed punch and one contact')
 for phase in ['1','2','3']:
  samples=[x for x in rows if x['Rig']==rig and x['Phase']==phase]
  check(bool(samples) and all(math.isfinite(float(x[k])) and float(x['RootZ'])-float(x[k])>25 for x in samples for k in ['LeftFootZ','RightFootZ']),f'{rig} phase {phase}: actual in-game feet stay below pelvis without inverted legs')
check(not any(x['Rig']=='Guard' and x['Phase']=='6' for x in events),'Guard taser applies no health damage')
fails=sum(x.startswith('FAIL') for x in report)
report.append(f'RESULT failures={fails}')
(r/'TimingVerification.txt').write_text('\n'.join(report)+'\n')
(r/'TimingResults.json').write_text(json.dumps(timings,indent=2))
print('\n'.join(report));assert fails==0
