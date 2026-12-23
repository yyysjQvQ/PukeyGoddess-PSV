"""The diagnostic has its own FPS badge so it cannot mimic the game's launcher."""
from pathlib import Path
import zlib,struct
def chunk(kind,b):
 return struct.pack('>I',len(b))+kind+b+struct.pack('>I',zlib.crc32(kind+b)&0xffffffff)
def badge(path,w,h):
 canvas=[bytearray(w) for _ in range(h)]
 palette=bytes.fromhex('180e20 261529 3e203e 6a2846 f32065 50e9b7 fff7ec')
 def rect(x,y,a,b,c):
  x+=w//2;y+=h//2
  assert 0<=x<=x+a<=w and 0<=y<=y+b<=h
  for v in range(y,y+b):canvas[v][x:x+a]=bytes([c])*a
 # An indexed texture, three frame bars and the 5x7 pixel type.
 for i in range(-w//2+12,w//2-10,16):rect(i,-h//2,1,h,1)
 for j in range(-h//2+5,h//2-4,16):rect(-w//2,j,w,1,1)
 for j,bar in enumerate([8,15,23,10,19,29,25]):
  rect(-40+12*j,-9-bar,8,bar,5 if j<5 else 4)
 rect(-41,-5,82,2,3)
 for i,letters in enumerate([(31,16,16,30,16,16,16),(30,17,17,30,16,16,16),(15,16,16,14,1,1,30)]):
  for row,mask in enumerate(letters):
   for j in range(5):
    if mask & (16>>j):rect(-42+30*i+5*j,5+row*5,5,5,6)
 if w>200:
  for x in (-97,70):
   rect(x,-5,27,2,4);rect(x+5,-1,17,1,3)
 blob=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,3,0,0,0))
 blob+=chunk(b'PLTE',palette)+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+v for v in canvas),9))+chunk(b'IEND',b'')
 Path(path).write_bytes(blob)
def decorate(area):
 badge(area/'icon0.png',128,128)
 badge(area/'livearea/contents/startup.png',280,158)

