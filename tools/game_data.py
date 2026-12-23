"""Read the supplied dialogue sequences and authored game data."""
from cooked import *
import re
idx=index()
def pkg(s):return Package(idx[s])
def commands(s):
 p=pkg(s)
 data=dict(p.ex).get(s,p.ex[-1][1])
 d=Read(data);a=attrs(d)
 if 0 not in a:return
 n=d.num()
 if n>10000:raise ValueError((s,n))
 for i in range(n):
  ref=d.num('i')
  if ref<=0:continue
  name,b=p.ex[ref-1]
  op=re.sub(r'_\d+$','',name).replace('BCS_ChobiCommand_','').replace('CBS_Command_','')
  if op=='Comment':continue
  text=[x.decode() for x in re.findall(rb'(?:EVE|BATTLE|BAR|PAST|SYS|END|HELP|SOULS|UI|SEARCH)_[A-Z0-9_\-]+',b)]
  paths=[]
  for m in re.finditer(rb'\x00\x03',b):
   j=m.end()
   if j+16>len(b):continue
   first,z,second,index=struct.unpack_from('<4I',b,j)
   if z==index and first<len(p.names) and second<len(p.names) and p.names[first].startswith('/Game'):
    paths.append(p.fname(first,z).rsplit('/',1)[1])
  if op=='Wait' and len(b)==10:paths.append(str(round(struct.unpack_from('<f',b,2)[0],2)))
  yield op,text,paths,b,p
def list_commands():
 logs=[]
 for s in idx:
  if s.startswith('CS_'):
   ops=list(commands(s))
   logs.append(s+' '+' '.join(op+(':'+','.join(text+paths) if text+paths else '')for op,text,paths,b,p in ops))
 (WORK/'scripts.txt').write_text('\n'.join(logs),encoding='utf8')
if __name__=='__main__':list_commands()
def arrays():
 lines=['// Generated from the provided game tables by tools/game_data.py.']
 def matrix(typename,variable,rows):
  lines.append('constexpr '+typename+' '+variable+'[] = {')
  for row in rows:lines.append(' {'+','.join(map(str,row))+'},')
  lines.append('};')
 d=Read(pkg('DT_PlayerLevelStatus').content);attrs(d);d.read(8);rows=[]
 for i in range(d.num()):
  d.read(8);vals={k:d.num('i') for k in attrs(d)}
  rows.append([vals.get(j,0)for j in range(8)])
 assert len(rows)==20
 matrix('Level','levels',rows)
 story=[]
 for n in range(1,6):
  p=pkg('DA_GameLevel_%02d'%n);d=Read(p.content);fs=attrs(d)
  if 0 in fs:d.num()
  rows=[]
  for i in range(d.num()):
   vals={k:d.num('i') for k in attrs(d)}
   rows.append([vals.get(j,0) for j in range(4)])
  if n==5:matrix('Stage','challenges',rows)
  else:story.extend([[n,(1 if n<3 else 2),r[2],r[3]] for r in rows])
 matrix('Stage','stories',story)
 req=[[0]*4]
 for i in range(1,11):
  b=pkg(f'DA_SkillItemV2_{i:04d}').content
  m=[struct.unpack_from('<4i',b,n+4) for n in range(45,99) if b[n:n+4]==b'\4\0\0\0' and all(-5<=k<70 for k in struct.unpack_from('<4i',b,n+4))]
  assert len(m)==1
  req.append(m[0])
 lines.append('constexpr int costByLevel[][4] = {')
 lines+=[' {'+','.join(map(str,r))+'},' for r in req]+['};']
 (ROOT/'src/tables.inc').write_text('\n'.join(lines)+'\n',encoding='utf8')
 for name in ('DT_StaffRoll','DT_StaffRoll_Ending'):
  d=Read(pkg(name).content);attrs(d);d.read(8);rows=[]
  for i in range(d.num()):
   d.read(8);vals={k:d.string()for k in attrs(d)}
   rows.append('\t'.join(vals.get(k,'').replace('\n',' ').replace('\r',' ') for k in range(3)))
  (ROOT/'assets'/('credits'+('2'if name.endswith('Ending')else '')+'.bin')).write_bytes(('\n'.join(rows)+'\n').encode())
  print(name,len(rows))
if __name__=='__main__':arrays()
