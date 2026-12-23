"""Keep the PC glass flipbooks' offsets even after individual frames were trimmed."""
from pathlib import Path
from sprites import paths,texture,fit
from bank import tag
from validate_assets import entries
import re,struct
def build(out):
 pictures=dict(entries('art'))
 rows=[]
 for key in sorted(k for k in paths if re.fullmatch('T_GLASS_A_[A-Z0-9_]+_[0-9]{4}',k)):
  src=texture(key)
  assert src.size==(1200,1200),key
  left,top,right,bottom=src.getbbox()
  assert fit(src,110,167,True).size==struct.unpack_from('<HH',pictures[tag(key)]),key
  rows.append(' {0x%08xu,%d,%d,%d,%d}, // %s'%(tag(key),left,top,right-left,bottom-top,key))
 assert len(rows)==27
 out.write_text('// Per-frame PC artwork bounds. Regenerate with tools/glass_poses.py.\n'+
  'static constexpr struct GlassRect{u32 id;int x,y,w,h;} glassRects[]={\n'+'\n'.join(rows)+'\n};\n',encoding='utf8')
 print('Registered',len(rows),'glass cels on 1200 x 1200 canvases')
if __name__=='__main__':build(Path(__file__).resolve().parents[1]/'src/glass_poses.inc')

