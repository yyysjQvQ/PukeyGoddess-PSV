"""Exhaustive structural and decode audit of the runtime asset banks."""
from pathlib import Path
import struct,sys,io,math,hashlib,re
from bank import tag
from ue import ROOT,WORK
sys.path.insert(0,str(WORK/'pylib'))
from PIL import Image
import numpy as np
import lz4.block as lz

def entries(name):
 p=ROOT/'assets'/(name+'.bin')
 with p.open('rb') as f:
  magic,n=struct.unpack('<4sI',f.read(8))
  assert magic==b'PGV1' and 0<n<=32768
  index=[struct.unpack('<III',f.read(12)) for i in range(n)]
  before=0;last=8+12*n
  for key,offset,sz in index:
   assert before<key and offset>=last and offset%16==0 and 0<sz<=64*1024**2
   f.seek(offset);data=f.read(sz)
   assert len(data)==sz
   yield key,data
   before=key;last=offset+sz
  assert p.stat().st_size==last
  print('%-12s %5d valid entries'%(name,n),flush=True)

def validate():
 keys={}
 def scan(name,decode):
  keys[name]=set()
  for k,b in entries(name):
   keys[name].add(k);decode(k,b)
 prints={tag(f'card{i}_{lv}') for i in range(1,13) for lv in range(1,5)}
 def tex(k,b):
  w,h,pad=struct.unpack_from('<HHI',b)
  if k in prints:assert (w,h,pad)==(156,276,0)
  assert 0<w<=2048 and 0<h<=2048 and len(lz.decompress(b[8:],4*w*h))==4*w*h
  if pad&0x80000000:assert w+(pad>>16&32767)<=800 and h+(pad&65535)<=450
 for group in ('art','materials'):scan(group,tex)
 assert prints<=keys['art'] and len(prints)==48
 normal={k^((s*0x3c6ef365)&0xffffffff) for k in keys['art'] for s in (*range(10),12,14)}
 assert len(normal)==len(keys['art'])*12
 dimmed={k^((s*0x3c6ef365)&0xffffffff) for k in prints for s in (10,11)}
 assert len(dimmed)==96 and not normal.intersection(dimmed)
 print('Cards        48 original prints, 96 distinct light variants')
 def snd(k,b):
  ch,frames,size=struct.unpack_from('<III',b)
  assert ch in (1,2) and len(b)==12+size and size%1024==0
  assert 0<frames<=(size//1024)*(2048//ch-7)
  blocks=np.frombuffer(b,dtype=np.uint8,offset=12).reshape((-1,1024))
  assert all((blocks[:,4*j+2]<=88).all() for j in range(ch))
 scan('sound',snd)
 def speech(k,b):
  assert k in keys['sound'] and len(b) and max(b)<=2
 scan('speech',speech)
 counters=[0,0,0]
 canvases={(768,432):0,(960,540):0}
 def movie(k,b):
  w,h,rate,n,keyed=struct.unpack_from('<HHIII',b)
  assert ((w,h)==(768,432) or (keyed==1 and (w,h)==(960,540))) and 0<rate<=24000 and 0<n<=4096
  canvases[(w,h)]+=1
  frames={};base=16+20*n;counters[0]+=n
  for j in range(n):
   record=struct.unpack_from('<III4H',b,16+20*j)
   offset,js,ms,x,y,tw,th=record
   if offset in frames:
    assert frames[offset]==record;continue
   frames[offset]=record
   assert 0<tw<=min(w-x,608 if w==960 else 768) and 0<th<=min(h-y,540) and js>0 and base+offset+js+ms<=len(b)
   assert bool(ms)==bool(keyed)
   if ms:
    mask=lz.decompress(b[base+offset+js:base+offset+js+ms],tw*th)
    assert len(mask)==tw*th
    counters[2]+=1
   with Image.open(io.BytesIO(b[base+offset:base+offset+js])) as im:
    assert im.size==(tw,th) and im.format=='JPEG' and im.mode=='RGB'
    im.load()
    rgb=np.asarray(im)[::12,::12].astype(np.int16)
    green=np.mean((rgb[:,:,1]-np.maximum(rgb[:,:,0],rgb[:,:,2]))>150)
    assert green<.1,('unmasked green',hex(k),j,green)
   counters[1]+=1
 scan('movie',movie)
 assert canvases=={(768,432):49,(960,540):36},canvases
 print('Canvas      ',canvases)
 print('Video        %5d frames, %d distinct JPEG images, %d alpha masks'%tuple(counters))
 world=(ROOT/'assets/world.bin').read_bytes()
 calls,length=struct.unpack_from('<II',world);at=8;cc=0;nv=nt=0;bounds=[];meshes=[];indices=[]
 for i in range(calls):
  tex,c,v,idx,flags,x,y,z,r=struct.unpack_from('<5I4f',world,at);at+=36
  assert tex in keys['materials'] and 0<v<65536 and idx%3==0 and idx>0 and r>0 and math.isfinite(x+y+z+r)
  points=np.frombuffer(world,'<f4',v*5,at);assert np.isfinite(points).all()
  faces=np.frombuffer(world,'<u2',idx,at+v*20);assert faces.max()<v
  bounds.append((v,idx))
  meshes.append((tex,c,flags,points.reshape((-1,5))))
  indices.append(faces)
  size=(v*20+idx*2+3)&~3;at+=size;cc+=size;nv+=v;nt+=idx//3
 assert cc==length
 magic,n,size,checksum=struct.unpack_from('<4sIII',world,at);at+=16
 assert magic==b'LOD1' and n==calls and size==len(world)-at
 h=2166136261
 for x in world[at:]:h=((h^x)*16777619)&0xffffffff
 assert h==checksum
 outlines=[[0,0] for _ in range(23)]
 for point,index in re.findall(r'\{(\d+),(\d+)\}',(ROOT/'src/interact.inc').read_text(encoding="utf-8")):
  for j in range(2):outlines[int(point)][j]+=bounds[int(index)][j]
 totals=[0,0]
 for i,(v,idx) in enumerate(bounds+outlines):
  previous=0
  for quality in range(2):
   count=struct.unpack_from('<I',world,at)[0];at+=4
   assert previous<=(count or idx)<=idx and count%3==0 and v<=65535
   previous=count or idx
   if count:
    faces=np.frombuffer(world,'<u2',count,at);assert faces.max()<v
    at+=(count*2+3)&~3
    if i<calls and not quality:indices[i]=faces
   if i<calls:totals[quality]+=(count or idx)//3
 # Verify the combined buffers contain exactly the same UV/vertex
 # streams and triangles as the visible individual performance meshes.
 magic,count=struct.unpack_from('<4sI',world,at);at+=8
 assert magic==b'BCH1' and 0<count<calls
 grouped=set();maxDrift=0
 for _ in range(count):
  n,nv2,ni2,*ink=struct.unpack_from('<3I4B',world,at);at+=16
  assert 2<=n<=24 and 0<nv2<=65535 and 0<ni2<=1000000 and ni2%3==0
  members=struct.unpack_from('<%dH'%n,world,at);at+=(n*2+3)&~3
  pts=np.frombuffer(world,'<f4',nv2*5,at).reshape((-1,5));at+=nv2*20
  ix=np.frombuffer(world,'<u2',ni2,at);at+=(ni2*2+3)&~3
  assert ix.max()<nv2
  begin=0
  for i in members:
   assert i<calls and i not in grouped
   grouped.add(i)
   t,col,flags,ref=meshes[i]
   assert not flags and t==meshes[members[0]][0]
   maxDrift=max(maxDrift,max(abs((col>>(c*8)&255)-ink[c]) for c in range(4)))
   end=begin+len(indices[i])
   assert np.array_equal(pts[ix[begin:end]],ref[indices[i]])
   begin=end
  assert begin==len(ix)
 assert maxDrift<=4
 print('Batches      %5d parts -> %d, max base tint delta %d/255'%(len(grouped),count,maxDrift))
 assert at==len(world) and 0<totals[0]<totals[1]<nt
 print('Detail       %5d fast, %d balanced, %d native triangles'%(*totals,nt))
 nav=(ROOT/'assets/nav.bin').read_bytes()
 assert len(nav)==1220*570 and set(nav)=={0,1,2,3}
 print('Geometry     %5d batches, %d triangles, %d vertices, 3 navigation zones'%(calls,nt,nv))
 fonts={}
 for k,b in entries('fonts'):
  n,size,w,h=struct.unpack_from('<IIII',b)
  assert 0<n<12000 and size<=(96 if k in (tag('score'),tag('price')) else 48) and w<=2048 and h<=2048
  assert len(lz.decompress(b[16+18*n:],w*h))==w*h
  glyphs=set()
  for i in range(n):
   code,x,y,gx,gy,ox,oy,advance=struct.unpack_from('<I4H2hH',b,16+18*i)
   assert x+gx<=w and y+gy<=h and code not in glyphs
   glyphs.add(code)
  fonts[k]=glyphs
 assert set(map(ord,"0123456789?"))<=fonts[tag('score')]
 assert set(map(ord,"0123456789?+OK()TURN"))<=fonts[tag('price')]
 from port_text import LANGS
 languages=dict(entries("strings"));assert len(languages)==len(LANGS)
 ids=None
 for ix,code in enumerate(LANGS):
  block=languages[tag(code)];raw=io.BytesIO(block)
  n,m,checksum=struct.unpack('<3I',raw.read(12));assert n==1442 and m>=100
  h=2166136261
  for x in block[12:]:h=((h^x)*16777619)&0xffffffff
  assert checksum==h
  seen=set()
  suffix='-%02d'%ix if ix else ''
  normal=fonts[tag('normal'+suffix)];title=fonts[tag('title'+suffix)]
  for i in range(n+m):
   a,b=struct.unpack('<HH',raw.read(4))
   key=raw.read(a).decode('utf8');value=raw.read(b).decode('utf8')
   assert value and key not in seen;seen.add(key)
   assert key.startswith("PSV_")==bool(i>=n)
   assert all(ord(c)<32 or (ord(c) in normal and ord(c) in title) for c in value),(code,key)
  assert not raw.read(1)
  if ids is None:ids=seen
  else:assert ids==seen
  for name in ('credits','credits2'):
   text=(ROOT/f'assets/{name}.bin').read_text(encoding='utf8')
   assert all(ord(c)<32 or ord(c) in normal for c in text)
 print('Text         %d locales, each %d strings, %d PSV labels, both credit rolls covered'%(len(languages),n,m))
 print('All asset checks passed.')
if __name__=='__main__':validate()
