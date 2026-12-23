"""Convert the actual game board for the half turns over the bottle table.
The bar, the UI and the prop all share the PC coordinate system. Preserve
the mounting point, normal directions, widget offsets and UV seams.
"""
from pathlib import Path
import struct
import numpy as np
from mesh import load,mapfile,Package,paths

def extract(dest):
    level=mapfile('GamePlay')
    obj=Package(paths['BP_Board'])
    instance=next(b for n,b,*_ in level.ex if n=='StaticMeshActor_0' and b'\x06\0\0\0Board\0' in b)
    root,=struct.unpack_from('<I',instance,134)
    assert level.ex[root-1][0]=='RootComponent'
    raw=level.ex[root-1][1]
    x,y,z,rx,yaw,rz=struct.unpack_from('<6d',raw,2)
    assert np.allclose((x,y,z,rx,yaw,rz),(71.063623,-170.88393,170.,0.,35.,0.))
    fields={n:b for n,b,*_ in obj.ex}
    front=struct.unpack_from('<9d',fields['BoardWidget'],71)
    back=struct.unpack_from('<9d',fields['BoardWidgetBack'],35)
    assert np.allclose(front,(0,4,5,0,90,0,.075,.075,.075))
    assert np.allclose(back,(0,-2,0,0,-90,0,.046875,.046875,.046875))
    eyes=[struct.unpack_from('<3d',fields['EyeMesh_'+k],26) for k in ('Right','Left','Center')]
    assert np.allclose(eyes,[(3,4,26),(-3,4,26),(0,8,29)])
    xyz,normals,tex,parts=load('SM_Board01')
    assert len(parts)==1 and parts[0][0]=='MI_Board01'
    assert any(v.endswith('/T_Board01_C') for v in Package(paths['MI_Board01']).refs)
    triangles=parts[0][1]
    assert len(xyz)==len(tex)==len(normals)==830 and triangles.shape==(1038,3)
    assert 0<=triangles.min() and triangles.max()<len(xyz) and 0<=tex.min() and tex.max()<=1
    assert np.isfinite(np.c_[xyz,tex]).all()
    # Group triangles by the direction of their normals. The player
    # never sees the unlit white material in the original game.
    normal=normals[triangles].mean(axis=1)
    groups=np.argmax(abs(normal),axis=1)
    groups=2*groups+(np.take_along_axis(normal,groups[:,None],axis=1)[:,0]<0)
    out=['// SM_Board01, GamePlay, BP_Board. Regenerate with tools/board_mesh.py.',
         '#pragma once','namespace pg {namespace boardMesh {',
         'constexpr Vec pivot{%.7ff,%.7ff,%.7ff};'%(x,y,z),
         'constexpr float yaw=%.4ff,front=%.4ff,rear=%.4ff;'%(yaw,front[1],back[1]),
         'constexpr Vec eyes[]={'+','.join('{%.2ff,%.2ff,%.2ff}'%p for p in eyes)+'};',
         'constexpr Vtx vertices[]={']
    for (x,y,z),(u,v) in zip(xyz,tex):
        out.append(' {%.6ff,%.6ff,%.6ff,%.8ff,%.8ff},'%(x,y,z,u,v))
    out+=['};','constexpr u16 elements[]={']
    batches=[];offset=0
    for i in range(6):
        chunk=triangles[groups==i].reshape(-1)
        assert len(chunk)>0
        n=normal[groups==i].mean(axis=0)
        batches.append((offset,len(chunk),*n))
        for j in range(0,len(chunk),24):
            out.append(' '+','.join(map(str,chunk[j:j+24]))+',')
        offset+=len(chunk)
    assert offset==triangles.size
    out+=['};','struct Part{u16 first,count;Vec normal;};','constexpr Part parts[]={']
    out+=[' {%d,%d,{%.6ff,%.6ff,%.6ff}},'%row for row in batches]
    out+=['};','}}','']
    dest.write_text('\n'.join(out),encoding='utf8')
    print('Rotating score board:',len(xyz),'vertices,',len(triangles),'triangles,',len(batches),'face groups, pivot and two label transforms checked.')
if __name__=='__main__':extract(Path(__file__).resolve().parents[1]/'src/board_mesh.inc')

