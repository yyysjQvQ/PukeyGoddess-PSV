"""Register each soul flipbook against its uncropped PC canvas."""
from pathlib import Path
from sprites import paths,texture,fit
from bank import tag
from flipbooks import sprite
from validate_assets import entries
import re,struct
def build(out):
 pictures=dict(entries('art'))
 cels={}
 for k in sorted(paths):
  if not re.fullmatch('T_GHOST_A[A-Za-z0-9_]*_[0-9]{4}',k) or 'Menu' in k:continue
  label=sprite(k+'_Sprite')
  assert label.startswith('ghost'),(k,label)
  kind,j=map(int,label[5:].split('_'))
  src=texture(k)
  assert src.size==(1116,1116)
  x,y,r,b=src.getbbox()
  assert fit(src,210,210,True).size==struct.unpack_from('<HH',pictures[tag(label)]),k
  assert (kind,j) not in cels
  cels[kind,j]=' {0x%08xu,%d,%d,%d,%d}, // %s'%(tag(label),x,y,r-x,b-y,k)
 assert len(cels)==104
 text=['// Complete display bounds. Generated from the sprite references by tools/ghost_poses.py.',
       'static constexpr struct SpiritRect {u32 id;u16 x,y,w,h;} spiritCells[]={']
 text.extend(cels[k,i]for k in range(13) for i in range(8))
 out.write_text('\n'.join(text+['};'])+'\n',encoding='utf8')
 print('Registered 13 soul flipbooks. All 104 cells match the untrimmed 1116 x 1116 canvases.')
if __name__=='__main__':build(Path(__file__).resolve().parents[1]/'src/ghost_poses.inc')

