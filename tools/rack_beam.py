"""Convert the supplied PC drink light mesh for the fixed 70-degree shot.
Only geometry, UVs and authored material constants are converted here.
The PC cloud map is a separate, independently verified art-bank entry.
"""
from pathlib import Path
import struct
import numpy as np
from mesh import load,mapfile,matrix,Package,paths

def extract(dest):
    p=mapfile('GamePlay')
    src=next(b for n,b in p.ex if n.startswith('BP_DrinkBoard_C_'))
    idx=struct.unpack_from('<I',src,32)[0]-1
    assert p.ex[idx][0]=='DefaultSceneRoot'
    origin=np.array(struct.unpack_from('<3d',p.ex[idx][1],7))
    bp=Package(paths['BP_DrinkBoard'])
    raw=next(b for n,b in bp.ex if n=='SM_GodRays_GEN_VARIABLE')
    location,rot,scale=np.array(struct.unpack_from('<9d',raw,58)).reshape((3,3))
    assert np.allclose(origin,[0,-140,155])
    assert np.allclose(scale,[.2,.2,.1975])
    xyz,_,tex,sections=load('SM_GodRays')
    assert len(sections)==1 and sections[0][0]=='MI_Godray'
    ids=sections[0][1].reshape(-1)
    assert len(xyz)==len(tex)==128 and len(ids)==192 and ids.max()<128
    mi=Package(paths['MI_Godray'])
    assert mi.names[:5]==['Color Rate','OpacityRate','Param','RefractionDepthBias','Speed']
    assert any(v.endswith('/T_CloudNoise') for v in Package(paths['M_GodRay']).refs)
    buf=mi.ex[0][1]
    def scalar(at):
        assert buf[at-5:at]==b'\x02\xff\xff\xff\xff'
        return struct.unpack_from('<f',buf,at)[0]
    power,opacity,speed=map(scalar,(41,78,115))
    color=struct.unpack_from('<4f',buf,174)
    assert np.allclose([opacity,speed,color[0],color[-1]],[.35,.02,1,1])
    # This light appears only at the fixed initial DrinkBoard camera.
    # Project once. Its shelf-relative translation is applied at playback.
    x,y,z=(origin+location+(xyz*scale)@matrix(rot).T).T
    k=480/np.tan(np.deg2rad(35))/(40-y)
    xy=np.stack((480+x*k,272-(z-170)*k)).T
    assert np.isfinite(xy).all() and xy[:,0].min()>370 and xy[:,0].max()<600
    out=['// Generated from SM_GodRays, MI_Godray and BP_DrinkBoard by tools/rack_beam.py.',
         '#pragma once','namespace pg {namespace rackBeam {',
         'constexpr float brightness=%.8ff,opacity=%.8ff,speed=%.8ff;'%(power,opacity,speed),
         'constexpr float tint[3]={%.8ff,%.8ff,%.8ff};'%color[:3],
         'struct Point{float x,y,u,v;};','constexpr Point points[]={']
    for (x,y),(u,v) in zip(xy,tex):
        out.append(' {%.5ff,%.5ff,%.7ff,%.7ff},'%(x,y,u,v))
    out.append('};\nconstexpr unsigned char elements[]={')
    for j in range(0,len(ids),24):
        out.append(' '+','.join(map(str,ids[j:j+24]))+',')
    out+=['};','}}','']
    dest.write_text('\n'.join(out),encoding='utf8')
    print('Drink light:',len(xyz),'mesh vertices,',len(ids)//3,'triangles, rate %.4f, opacity %.4f, scroll %.4f'%(power,opacity,speed))
if __name__=='__main__':extract(Path(__file__).resolve().parents[1]/'src/rack_beam.inc')
