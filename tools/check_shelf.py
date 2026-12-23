"""Check source intensity, focus and contrast in the final 960 x 544 framebuffer.
The Vita additive pass must never wash the labels out. Check both the
light and the low-valued pixels on the bottle faces, not just the mean.
"""
from pathlib import Path
import argparse
import numpy as np
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
PHASES=('ref-bottles','ref-back','ref-board-start','ref-board-edge','ref-board-name','ref-board-return','ref-board-number')
def roi(f):
    with Image.open(f) as im:
        assert im.size==(960,544) and im.mode=='RGB'
        return np.array(im.crop((409,101,550,327)),dtype=np.int16)
def check(path):
    stats=[]
    for name in PHASES:
        item=roi(path/(name+'.ppm'))
        white=(item.min(2)>241).mean()
        dark=(item.max(2)<100).mean()
        red=(item[:,:,0]-item[:,:,1]).mean()
        spread=item.std((0,1))
        print('%s white %.3f%%, dark %.2f%%, red minus green %.1f, minimum channel SD %.1f'%
              (name,white*100,dark*100,red,spread.min()))
        assert white<.05 and dark>.01 and red>19 and spread.min()>19,(name,white,dark,red,spread)
        stats.append(white)
    print('Drink shelf, %d rendered frames. Largest fraction of near-white pixels %.3f%%.'%(len(stats),100*max(stats)))
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--vita',action='store_true')
    ap.add_argument('--folder',type=Path)
    opt=ap.parse_args()
    check(opt.folder or ROOT/('work/emulator/portable/fs/ux0/data/PGST00001' if opt.vita else 'build/screens'))

