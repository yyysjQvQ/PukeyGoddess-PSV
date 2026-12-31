"""Verify the control glyphs on native and Vita captures of the same scenes."""
import argparse
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/pylib'))
import cv2
import numpy as np

def verify(folder):
    def image(name):
        p=folder/(name+'.ppm')
        source=p.read_bytes()
        frame=cv2.imdecode(np.frombuffer(source,dtype='uint8'),cv2.IMREAD_COLOR)
        assert frame is not None and frame.shape==(544,960,3),p
        return frame

    def change(a,b,*boxes):
        mask=cv2.absdiff(image(a),image(b)).max(2)>12
        hits=[]
        for x,y,w,h in boxes:
            rect=mask[y-5:y+h+5,x-5:x+w+5]
            hits.append(int(rect.sum()))
            assert hits[-1]>=75,(a,b,x,y,hits[-1])
            rect[:]=False
        # Hidden controls must leave the art, shadows and score unchanged.
        assert not mask.any(),(a,b,int(mask.sum()),np.argwhere(mask)[:5])
        print(a,b,'active pixels',hits,'outside controls',int(mask.sum()))

    if (folder/'input-side-on.ppm').is_file():
        change('input-side-on','input-side-off',(200,253,24,24),(653,393,44,22))
    change('ref-bottles','pad-bottle-off',(800,251,29,29),(590,307,28,27),(56,412,30,30),(803,424,30,30))
    change('pad-rule-on','pad-rule-off',(800,251,29,29),(821,397,30,30),(55,402,30,30))
    change('pad-rule-on','pad-rule-swap',(825,401,22,22))
    change('ref-inspect','pad-inspect-off',(760,440,26,26))
    # The short cup label centers together with the confirm glyph.
    change('ref-glass','pad-glass-off',(806,295,29,29),(439,464,73,30),(333,466,27,27),(601,466,27,27))
    change('ref-glass','pad-glass-swap',(443,469,21,21))
    change('ref-skill','pad-skill-swap',(655,433,18,18),(775,433,18,18))

    def face(name,x,y,blue):
        area=image(name)[y-10:y+11,x-10:x+11].astype('int16')
        diff=area[:,:,0]-area[:,:,2]
        if not blue: diff=-diff
        assert (diff>32).sum()>=60 and (diff< -32).sum()<45,(name,x,y,blue)
    for default,swapped,x,y in [('pad-rule-on','pad-rule-swap',835,411),
                                ('ref-glass','pad-glass-swap',453,479)]:
        face(default,x,y,False)
        face(swapped,x,y,True)
    face('pad-bottle-on',817,438,False)
    print('Inline pad icons verified in seven pairs. Confirm colour follows the button swap.')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--vita',action='store_true',help='Check the portable emulator captures.')
    p.add_argument('--folder',type=Path,help='Read a custom directory of .ppm files.')
    args=p.parse_args()
    default=ROOT/('work/emulator/portable/fs/ux0/data/PGST00001' if args.vita else 'build/screens')
    verify(args.folder or default)
