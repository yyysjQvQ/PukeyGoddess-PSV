from ue import *
def unpack():
 for typ in (Io,Pak):
  obj=typ()
  print(typ.__name__,len(obj.index),obj.root)
  (WORK/(typ.__name__+'.txt')).write_text('\n'.join(sorted(obj.index)),encoding='utf8')
  total=0; count=0
  for s in sorted(obj.index):
   if s.startswith(GAMEID+'/Content/Bacchus/'):rel=s.split('/Bacchus/')[1]
   elif s.startswith(GAMEID+'/Content/_Fab/'):rel=s.split('/Content/')[1]
   else:continue
   if rel.endswith(('_EN.mp4','_JP.mp4')):continue
   out=WORK/'raw'/rel
   assert out.resolve().is_relative_to((WORK/'raw').resolve())
   out.parent.mkdir(exist_ok=True,parents=True)
   size=obj.info(s)[1] if typ==Pak else obj.reg[obj.index[s]][1]
   if not out.exists() or out.stat().st_size!=size:
    data=obj.get(s); assert size==len(data)
    out.write_bytes(data)
   total+=size;count+=1
  print(count,total)
if __name__=='__main__':unpack()
