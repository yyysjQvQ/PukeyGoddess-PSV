"""Generate the paired lines and progression filters for a shared drink."""
from chobi import script,lists
from cooked import *
from collections import Counter
import csv
from bank import tag

def read_cases(p):
 order=list(script(p))
 for ref,br,op,thing,key in order:
  if op!='Case':continue
  name,b=p.ex[ref-1];conditions=[]
  for keyref in lists(b).get(0,[]):
   test,data=p.ex[keyref-1];kind=test.split('_')[2]
   if kind in ('TipAcquired','EverAcquiredKey'):
    fields=attrs(Read(data))
    kind=p.names[struct.unpack_from('<I',data,2)[0]]
    if 1 in fields and data[-5]:kind='!'+kind
   conditions.append(kind)
  pref=br+str(ref)+'.1/'
  lines=[key for _,branch,op,_,key in order if key and branch.startswith(pref)]
  yield conditions,lines

def main():
 idx=index()
 def pkg(n):return Package(idx['CS_Search_BarDrink'+n])
 ranges=[0];pairs=[];gates={};table={}
 # Intersect the actual random branches. A line found in both positive
 # and negative branches is available irrespective of that discovery.
 cases=list(read_cases(pkg('Talk')))
 for group in ('PHASE000','PHASE010','PHASE020','PHASE030','CHALLENGE'):
  prefix='BAR_TALK_'+group+'_'
  branches=[(terms,keys) for terms,keys in cases if keys and keys[0].startswith(prefix)]
  allkeys=sorted(set(k for terms,keys in branches for k in keys))
  assert len(allkeys)%2==0
  for a,b in zip(allkeys[::2],allkeys[1::2]):
   assert a.endswith('_000') and b==a[:-3]+'010'
   assert all((a in keys)==(b in keys)for terms,keys in branches)
   needs=set.intersection(*(set(terms)for terms,keys in branches if a in keys))
   gates[a]=needs&{'Memo010','KEY_SILVER','LustSoul'}
   pairs.append((a,b))
  ranges.append(len(pairs))
 assert ranges==[0,26,45,60,73,100]
 assert Counter(v for group in gates.values()for v in group)==Counter(['Memo010','KEY_SILVER','LustSoul'])
 lines=['// Generated from CS_Search_BarDrinkTalk and the two voice scripts.',
        'struct TalkPair{const char*first;const char*next;int requirement;};',
        'static constexpr int talkRanges[]={'+','.join(map(str,ranges))+'};',
        'static constexpr TalkPair talkPairs[]={']
 labels=['','Memo010','KEY_SILVER','LustSoul']
 with (WORK/'talks.csv').open('w',encoding='utf-8-sig',newline='')as f:
  w=csv.writer(f);w.writerow(['pair','key 1','key 2','requires'])
  for n,(a,b) in enumerate(pairs):
   gate=next(iter(gates[a]),'')
   w.writerow([n,a,b,gate])
   lines.append(' {"%s","%s",%d},'%(a,b,labels.index(gate)))
 lines.append('};')
 for mode,name in (('CheersVoice','barCheers'),('DrinkVoice','barDrink')):
  groups=list(read_cases(pkg('_'+mode)))
  assert len(groups)==3 and groups[0][1]==groups[1][1]
  assert len(groups[1][1])==2 and len(groups[2][1])in(2,3)
  for post,keys in [('',groups[2][1]),('Late',groups[1][1])]:
   lines.append('static constexpr const char* '+name+post+'[]={'+','.join('"'+k+'"'for k in keys)+'};')
 (ROOT/'src/talks.inc').write_text('\n'.join(lines)+'\n',encoding='utf8')
 print(len(pairs),'pairs of dialogue,',sum(bool(v)for v in gates.values()),'progress gates, 4 voice groups')
if __name__=='__main__':main()

