"""Compile CT_MovieSource_Fam_V3 and the referenced animation assets."""
import csv,struct,re
from cooked import ROOT,WORK,Read,attrs,index,Package
idx=index()

def animation(row):
 p=Package(idx['DA_FamAnim_'+row])
 files=[x.split('/')[-1] for x in p.refs if x.split('/')[-1].startswith('T_FAM_')]
 if files:
  assert len(files)==1
  data=Package(idx[files[0]])
  raw=next(x for _,b in data.ex for x in re.findall(rb'/([^/]+\.mp4)',b))
  src=raw.decode('ascii')[:-4]
  assert src in (ROOT/'packaging/movie-names.txt').read_text('utf8').splitlines(),src
  return src
 for tag,value in [('FAM_PUKE_A_01','fall'),('FAM_PUKE_A_02','recover'),('FAM_STANDBY_A_TYPEC_02','idle')]+[
   ('FAM_RESULT_A_TYPE'+letter+'_01','judge'+letter) for letter in 'ABC']:
  if ('PF_'+tag+'_BACK' in p.names or 'FP_'+tag+'_BACK'in p.names):
   assert 'PF_'+tag+'_FRONT' in p.names or 'FP_'+tag+'_FRONT'in p.names
   return 'pair:'+value
 raise ValueError(row)
def rows():
 p=Package(idx['CT_MovieSource_Fam_V3'])
 for key,b in p.ex:
  if key=='CT_MovieSource_Fam_V3':continue
  d=Read(b);assert attrs(d)==[0,2,3];d.read(4)
  results=[]
  for i in range(d.num()):
   typ=d.num('i');sz=d.num()
   assert (typ,sz)==(-130,6) and attrs(d)==[0]
   results.append(p.ref(d.num('i')).removeprefix('DA_FamAnim_'))
  n=len(results)
  columns={};tenth=[];phases=[-1]*n
  for i in range(d.num()):
   typ=d.num('i');raw=d.read(d.num());col=Read(raw)
   if typ==-136:
    # Each nonzero field of an unversioned float range is serialised.
    # An empty lower/upper flag overrides its corresponding stored value.
    name=p.names[raw[20]];col.seek(48);assert col.num()==n
    values=[]
    for j in range(n):
     vals={ix:col.num('f' if ix<2 else 'B')for ix in attrs(col)}
     values.append((0 if vals.get(2)else int(vals.get(0,0)),2147483647 if vals.get(3)else int(vals.get(1,0))))
    columns[name]=values
   elif typ==-131:
    col.seek(31);assert col.num()==n
    for _ in range(n):
     test=p.names[col.tup('2I')[0]].split('::Match')[1]
     tenth.append({'Any':-1,'True':1,'False':0}[test])
   elif typ==-140:
    col.seek(32);assert col.num()==n
    phases=[int(col.num('d'))for _ in range(n)]
   elif typ==-137:
    assert key=='Idle'
    col.seek(22);assert col.num()==n
    tags=[p.names[col.tup('3I')[1]]for _ in range(n)]
   else:raise ValueError((key,typ))
   assert col.tell()==len(raw)
  assert len(b)-d.tell()==4 and len(tenth)==n
  for i,row in enumerate(results):
   # The final 16 idle rows are explicit dialogue expressions.
   if key=='Idle' and not tags[i].endswith('.Idle'):continue
   lo,hi=columns['AlcoholCurrent'][i]
   a,b=columns['CurrentGameLevel'][i]
   assert a==b
   yield (key,a,tenth[i],lo,hi,phases[i],row,animation(row))

def generate():
 data=list(rows())
 assert len(data)==94
 labels=list(dict.fromkeys(r[0] for r in data))
 def key(s):return s.replace('.','')
 for name in labels:
  for lv in range(1,6):
   for tenth in range(2):
    for score in range(0,200):
     assert sum(a==name and level==lv and mod in (-1,tenth) and low<=score<=high for a,level,mod,low,high,*_ in data)==1
 output=['#pragma once','// From the 94 default rows of CT_MovieSource_Fam_V3. See tools/reactions.py.',
  'namespace pg {',
  'enum class FamMotion : unsigned char {'+', '.join(map(key,labels))+'};',
  'struct FamChoice {FamMotion action;int level,tenth,low,high,phase;const char* clip;};',
  'inline constexpr FamChoice famChoices[]={']
 for typ,lv,tenth,low,high,phase,source,clip in data:
  output.append(' {FamMotion::%s,%d,%d,%d,%d,%d,"%s"}, // %s'%(key(typ),lv,tenth,low,high,phase,clip,source))
 output+=['};','inline const FamChoice& famPick(FamMotion action,int level,int round,int alcohol){',
   ' for(const auto& r:famChoices)if(r.action==action&&r.level==level&&(r.tenth<0||r.tenth==int(round%10==0))&&',
   '    r.low<=alcohol&&r.high>=alcohol)return r;',
   ' return famChoices[0];','}','}']
 (ROOT/'src/reactions.inc').write_text('\n'.join(output)+'\n',encoding='utf-8')
 with (WORK/'reactions.csv').open('w',encoding='utf-8-sig',newline='')as f:
  w=csv.writer(f);w.writerow(['action','level','round multiple of 10','min','max','phase','PC source','Vita track'])
  w.writerows(data)
 print(len(data),'selection rows for',len(labels),'actions;',len(set(r[-1] for r in data)),'different tracks.')
if __name__=='__main__':generate()

