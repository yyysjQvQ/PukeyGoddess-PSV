"""Precompute zero-alpha holes in hand actions and character animation.
Always retain adjacent texels and use a single draw per sample. This runs on
the packed frames, and never modifies a clip or the artwork bank.
"""
import struct
from fill import ROOT,entries,tag,lz,np,alpha_coverage

def main():
 selected={tag(name):name for name in (ROOT/'packaging/movie-names.txt').read_text('utf8').splitlines() if name.startswith(('T_PLAYER_','T_FAM_'))}
 frames=[];pieces=[];total=saved=unique=0
 for key,data in entries('movie'):
  if key not in selected:continue
  w,h,rate,n,masked=struct.unpack_from('<HHIII',data)
  assert masked and (w,h) in ((768,432),(960,540))
  rows=sorted({struct.unpack_from('<III4H',data,16+20*i) for i in range(n)})
  start=16+20*n;before=after=0
  for off,jpeg,mask,x,y,width,height in rows:
   assert mask and x+width<=w and y+height<=h and width<=(608 if w==960 else 768) and height<=540
   p=start+off+jpeg
   a=np.frombuffer(lz.decompress(data[p:p+mask],width*height),'u1').reshape(height,width)
   # Four-pixel tiles fit in a byte. A nonzero alpha keeps its entire
   # tile and at least four extra pixels in each direction.
   tiles=np.pad(a,((0,-height%4),(0,-width%4)))
   small=tiles.reshape(tiles.shape[0]//4,4,tiles.shape[1]//4,4).max(axis=(1,3))
   strips=alpha_coverage(small,pad=1,cost=35,cutoff=.85)
   unique+=1;before+=a.size
   if not strips:after+=a.size;continue
   bounds=np.zeros_like(a)
   assert len(strips)<=20
   for l,t,r,b in strips:
    assert 0<=l<r<=192 and 0<=t<b<=135
    bounds[t*4:b*4,l*4:r*4]+=1
   assert int(bounds.max())==1 and not np.any((a!=0)&(bounds==0))
   after+=int(bounds.sum())
   frames.append((key,off,width,height,len(pieces),len(strips)))
   pieces.extend(strips)
  total+=before;saved+=before-after
  print(selected[key],len(rows),'drawn %.2f%%'%(after*100/before))
 assert frames==sorted(frames) and len(pieces)<65536
 out=['// Generated from decoded, padded alpha planes by tools/film_coverage.py.',
 'struct FilmPiece {u8 left,top,right,bottom;};',
 'struct FilmMask {u32 id,offset;u16 w,h,begin,n;};',
 'static constexpr FilmMask filmMasks[]={',*[' {0x%08xu,%d,%d,%d,%d,%d},'%x for x in frames],'};',
 'static constexpr FilmPiece filmPieces[]={',*[' {%d,%d,%d,%d},'%tuple(x) for x in pieces],'};']
 print('Trimmed',len(frames),'/',unique,'frames with',len(pieces),'regions. Retained %.2f%% of pixels, table %d bytes.'%(100-100*saved/total,len(pieces)*4+len(frames)*16))
 (ROOT/'src/film_coverage.inc').write_text('\n'.join(out)+'\n',encoding='utf8')
if __name__=='__main__':main()
