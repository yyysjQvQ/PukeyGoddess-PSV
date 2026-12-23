"""Resolve branch-local dialogue poses from the supplied Chobi event scripts."""
from cooked import *
from bank import tag
from collections import defaultdict, Counter

def paths(p,b):
 for m in re.finditer(rb'\x00\x03',b):
  j=m.end()
  if j+16>len(b): continue
  a,z,name,number=struct.unpack_from('<4I',b,j)
  if z==number and a<len(p.names) and name<len(p.names) and p.names[a].startswith('/Game'):
   yield p.fname(a,z).rsplit('/',1)[1]

def lists(b):
 d=Read(b);out={}
 for i in attrs(d):
  n=d.num()
  if n>len(b)//4:return {}
  out[i]=[d.num('i') for _ in range(n)]
 return out

def timeline(p):
 def visit(commands,prev='',depth=0):
  if depth>20:raise ValueError(p.path)
  pose=prev
  for ref in commands:
   if not 0<ref<=len(p.ex):continue
   name,b=p.ex[ref-1]
   op=re.sub(r'_\d+$','',name).replace('BCS_ChobiCommand_','').replace('CBS_Command_','')
   if op in ('Switch','If','Case','Random','Weight'):
    for idx,branch in lists(b).items():
     if idx or op in ('Switch','Random'):yield from visit(branch,pose,depth+1)
    continue
   if op in ('PlayFamAnim','PlaySearchFamAnim','PlayFamAnimNoVoice'):
    find=[k for k in paths(p,b) if k.startswith('DA_FamAnim')]
    pose=find[0] if find else ''
   if op in ('Dialogue','AcceptDialogue'):
    keys=re.findall(rb'(?:EVE|BATTLE|BAR)_[A-Z0-9_\-]+',b)
    if keys: yield keys[0].decode('ascii'),pose
 root=dict(p.ex).get(p.path.stem)
 if root is not None:
  d=Read(root);fs=attrs(d)
  if 0 in fs:yield from visit([d.num('i') for i in range(d.num())])
def poses():
 idx=index();given=defaultdict(Counter)
 for k in idx:
  if k.startswith('CS_'):
   for line,pose in timeline(Package(idx[k])):
    if not pose or pose not in idx:continue
    for ref in Package(idx[pose]).refs:
     m=re.match('T_FAM_STANDBY_A_TYPE([ABC])(?:_([0-9]+))?$',ref.rsplit('/',1)[1])
     if not m:continue
     stage=m[1];face=int(m[2] or 1)
     if stage=='B':face=20+(face>1)
     if stage=='C':face+=30
     if 1<=face<=15 or face in (20,21,31,33,34,35,36,37):
      given[line][face]+=1
 lines=['// Derived from the original PlayFamAnim and Dialogue pairs by tools/poses.py.',
        'static int authoredFace(const string& line,int fallback){',' switch(tag(line)){']
 seen=set()
 for key,v in sorted(given.items()):
  if len(v)!=1: continue
  h=tag(key)
  assert h not in seen;seen.add(h)
  lines.append(' case 0x%08xu:return %d; // %s'%(h,next(iter(v)),key))
 lines+=[' default:return fallback;',' }','}']
 (ROOT/'src/poses.inc').write_text('\n'.join(lines)+'\n',encoding='utf8')
 print('Author poses',len(seen),'across',len(given),'lines')
if __name__=='__main__':poses()
