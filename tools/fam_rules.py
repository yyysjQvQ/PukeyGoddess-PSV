"""Read the actual proposals, allowed combinations, weights and rejection prices."""
from cooked import *

def read_level(pkg):
 b=pkg.content
 d=Read(b); fs=attrs(d)
 if 0 in fs:d.num()
 for i in range(d.num()):
  for f in attrs(d):d.num('i')
 base=d.num() if 3 in fs else 10
 # The single-rule list starts with an array count and a weighted soft reference.
 start=b.index(b'\x80\x09\x04')-4
 d=Read(b[start:]); k=d.num()
 def id(d):
  h=d.num();d.read(16)
  name=pkg.names[h].split('/')[-1]
  assert name.startswith('DA_FamSkillItem_') or name=='None',name
  return int(name[-4:]) if name!='None' else 0
 rules=[]
 for i in range(k):
  values={j:id(d) if j==0 else d.num('f') if j==1 else d.num('B') if j==2 else d.num() for j in attrs(d)}
  rules.append((values[0],0,values.get(1,1),values.get(2,0),values[3]))
 weight=0
 if 16 in fs and 18 in fs:
  weight=d.num('f')
  for i in range(d.num()):
   val={j:id(d) if j in (1,2) else d.num('f') if j==3 else d.num('B') if j in (0,4) else d.num() for j in attrs(d)}
   rules.append((val[1],val[2],val[3],val.get(0,0),val.get(5,0)))
 assert d.read(8)==b'\0\0\0\0\xc1\x83\x2a\x9e'
 return base,round(weight*100),rules

def validate_cutins(pkg,items):
 # Validate the association of the numeric category, asset and sound using
 # the same script and drawing table that the PC build references.
 from poses import paths,lists
 from chobi import script
 import struct
 assert len(items)==20 and set(items)=={0,1,2,3}
 assert [i for i,v in enumerate(items)if not v]==[0,5,10,18]
 q=pkg('DA_FamTrickCutIn')
 buf=q.ex[0][1]
 assert len(buf)==266 and struct.unpack_from('<II',buf,2)==(0,9)
 types=[]
 for n in range(9):
  kind,zero,path,pad,label,sub,extra=struct.unpack_from('<7I',buf,10+28*n)
  assert not any([zero,pad,sub,extra])
  prefix,category=q.names[kind].split('::')
  sheet=q.names[path].rsplit('/',1)[1]
  assert prefix=='EBCS_FamTrickCutIn' and sheet==q.names[label]
  assert sheet=='PF_FAM_TRICK_TYPE-'+re.sub(r'([a-z])([A-Z])',r'\1-\2',category).upper()
  types.append(category)
 assert types==['Bottle','Rule','Card','BottleBottle','BottleRule','BottleCard','RuleRule','RuleCard','CardCard']
 graph=pkg('CS_Battle_FamRule_CutIn')
 def read(i):return graph.ex[i-1][1]
 def children(i):return lists(read(i))
 def asset(i):
  names,=paths(graph,read(i))
  return names
 def condition(i):
  name,b=graph.ex[i-1]
  assert name.startswith('BCS_ChobiCondition_FamTrickCutIn')
  d=Read(b);fields=attrs(d)
  return d.num('B')if 1 in fields else 0
 arms=[i for i,_,op,_,_ in script(graph)if op=='If']
 entry=children(arms[0])
 assert condition(entry[0][0])==0 and asset(entry[1][0])=='T_FAM_RULE_CUTIN'
 switch,standard=entry[2]
 assert asset(standard)=='DA_FamTrickCutIn'
 branches=children(switch)[0]
 assert len(branches)==4
 for n,branch in enumerate(branches[:3],1):
  case=children(branch)
  assert condition(case[0][0])==n and asset(case[1][0])=='FemmeTrick_'+types[n-1]
 combo=children(children(branches[-1])[1][0])
 assert asset(combo[1][0])=='FemmeTrick_Combo2' and asset(combo[2][0])=='FemmeTrick_Combo1'
 name,b=graph.ex[combo[0][0]-1]
 d=Read(b)
 assert 'FamTableLevel' in name and attrs(d)==[0,1] and d.num('B')==5 and d.num()==4
 print('Validated nine rule canvases, movie fallback, three single effects and both combo branches.')

def build():
 idx=index()
 def pkg(n):return Package(idx[n])
 lines=['// Generated from DA_GameLevel, DA_FamSkillItem and DA_Drink by tools/fam_rules.py.',
        'struct Proposal {u8 first,second,weight,condition;u16 cost;};',
        'struct ProposalSet {int start,singles,count,combo,reroll;};',
        'constexpr Proposal offersByTier[]={']
 groups=[];off=0
 for n in range(1,6):
  base,weight,options=read_level(pkg('DA_GameLevel_%02d'%n))
  assert len(options)==[5,13,20,29,14][n-1]
  singles=sum(int(not b and a!=0) for a,b,*_ in options)
  groups.append((off,singles,len(options),weight,base));off+=len(options)
  lines.append(' // DA_GameLevel_%02d'%n)
  for a,b,w,c,price in options:
   assert w*2==int(w*2) and (a or (not price and c)) and price>=0
   lines.append(' {%d,%d,%d,%d,%d},'%(a,b,int(w*2),c,price))
 lines+=['};','constexpr ProposalSet tiers[]={']
 lines+=[' {%d,%d,%d,%d,%d},'%row for row in groups]
 lines+=['};']
 special=[int(3 in attrs(Read(pkg('DA_Drink_%04d'%(n*10)).content)))for n in range(1,13)]
 assert special==[0]*4+[1]*8
 lines.append('constexpr u8 specialDrink[]={0,'+','.join(map(str,special))+'};')
 items=[0]
 for i in range(1,20):
  if i==10:items.append(0);continue
  p=pkg('DA_FamSkillItem_%04d'%i);d=Read(p.content)
  fs=attrs(d)
  if 0 in fs:d.num()
  if 1 in fs:d.read(d.num()*20)
  if 2 in fs:
   rate=d.num()
   assert i==6 and rate==50
   lines.append('constexpr int astaRate=%d;'%rate)
  items.append(d.num('B') if 3 in fs else 0)
  assert d.num()==i
 validate_cutins(pkg,items)
 lines.append('constexpr u8 famSkillType[]={'+','.join(map(str,items))+'};')
 for name,label in [('TrickTax','trickTax'),('BrainFog','fogCost')]:
  data=pkg('GA_FamSkillEffect_'+name).ex[-1][1]
  rd=Read(data);assert attrs(rd)==[0] and len(data)==12
  rd.read(2);amount=rd.num()
  assert amount in (100,20)
  lines.append('constexpr int %s=%d;'%(label,amount))
 output=ROOT/'src/offers.inc'
 output.write_text('\n'.join(lines)+'\n',encoding='utf8')
 print('Rule rows',off,'level sets',groups,items)
if __name__=='__main__':build()
