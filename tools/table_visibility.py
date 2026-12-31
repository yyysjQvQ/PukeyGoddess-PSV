"""Build the opaque tabletop visibility data from the supplied local pack.
Run only after rebuilding the LOD1 stream in tools/lod.py.
"""
from pathlib import Path
import struct
import numpy as np
import pyclipper as pc

def parts(data, all_materials=False):
    count,size=struct.unpack_from('<II',data)
    a,extra=8,8+size+count*36
    assert data[extra:extra+4]==b'LOD1'
    ptr=extra+16
    chunks=[]
    for i in range(count):
        tag,col,n,k,flags,x,y,z,r=struct.unpack_from('<5I4f',data,a)
        a+=36
        v=np.frombuffer(data,'<f4',5*n,a).reshape(n,5)
        a+=20*n
        ids=np.frombuffer(data,'<u2',k,a)
        a+=(k*2+3)&~3
        chunks.append((i,tag,flags,x,y,z,r,v,ids,col))
    assert a==extra
    for i in range(count+23):
        for j in range(2):
            k,=struct.unpack_from('<I',data,ptr)
            ptr+=4
            if i<count and k and not j:
                ids=np.frombuffer(data,'<u2',k,ptr)
                chunks[i]=(*chunks[i][:8],ids,chunks[i][-1])
            ptr+=(k*2+3)&~3
    assert data[ptr:ptr+4]==b'BCH1'
    items,=struct.unpack_from('<I',data,ptr+4)
    ptr+=8
    for i in range(items):
        m,n,k,col=struct.unpack_from('<4I',data,ptr)
        ptr+=16
        refs=struct.unpack_from('<%dH'%m,data,ptr)
        ptr+=(m*2+3)&~3
        v=np.frombuffer(data,'<f4',n*5,ptr).reshape(n,5)
        ptr+=20*n
        ids=np.frombuffer(data,'<u2',k,ptr)
        ptr+=(k*2+3)&~3
        chunks[refs[0]]=(*chunks[refs[0]][:7],v,ids,col)
        for j in refs[1:]:chunks[j]=None
    assert ptr==len(data)
    flat=2166136261
    for b in b'flat':flat=((flat^b)*16777619)&0xffffffff
    return [q for q in chunks if q and (all_materials or q[1]==flat and not q[2]) and
        abs(q[3])<170 and -177<=q[4]<=-107 and (115<=q[5]<160 or 52<=q[5]<64 and abs(q[3])<1)]

views=[[(0,40,170),(0,65,170)],[(0,0,165),(0,20,165)]]
def mask(tri,eye,margin=.0002,depth=.000004,writes=None):
    scale=1<<27
    p=tri-np.array(eye)
    z=-p[:,:,1]
    assert z.min()>5
    xy=p[:,:,(0,2)]/z[:,:,None]
    near=np.min(z,axis=1)
    far=np.max(z,axis=1)
    # A corner must remain covered at subpixel precision. Enlarge
    # every tested triangle with an outward safety margin.
    lo,hi=np.min(xy,axis=1)-margin,np.max(xy,axis=1)+margin
    coords=np.rint(xy*scale).astype(np.int64)
    paths=[]
    for q in coords:
        q=q.tolist()
        if not pc.Orientation(q):q.reverse()
        paths.append(q)
    valid=np.array([pc.Area(q)>4 for q in paths])
    keep=np.zeros(len(tri),bool)
    # Reciprocal depth is affine on the projected triangle. Include a
    # slanted cover only when it stays in front throughout the overlap.
    xyz=np.concatenate([xy,np.ones((len(z),3,1))],axis=2)
    coeff=np.zeros((len(z),3))
    valid&=np.abs(np.linalg.det(xyz))>1.e-12
    coeff[valid]=np.linalg.solve(xyz[valid],(1./z[valid])[:,:,None])[:,:,0]
    # Process front to back. Use only faces which stay in the output.
    for i in np.argsort(np.mean(z,axis=1),kind='stable'):
        test=keep & valid & (near<far[i])
        if writes is not None:
            # Sprites without a depth write cannot hide earlier depth
            # writers. Among these opaque, ordered draws an occluder must
            # also be later in the command stream and closer to the eye.
            test &= writes | ((~writes[i]) & (np.arange(len(tri)) > i))
        rect=np.all((lo<=hi[i]) & (hi>=lo[i]),axis=1)
        refs=np.nonzero(test & rect)[0]
        if len(refs) and valid[i]:
            delta=coeff[refs]-coeff[i]
            limit=depth+np.linalg.norm(delta[:,:2],axis=1)*(4./scale)
            over=(delta@xyz[i].T).min(axis=1)
            back=(xyz[refs]@delta[:,:,None]).min(axis=1)[:,0]
            refs=refs[np.maximum(over,back)>limit]
        if len(refs)==0 or not valid[i]:
            keep[i]=True
            continue
        shape=pc.PyclipperOffset()
        shape.AddPath(paths[i],pc.JT_SQUARE,pc.ET_CLOSEDPOLYGON)
        grown=shape.Execute(int(margin*scale))
        if not grown:
            keep[i]=True
            continue
        region=pc.Pyclipper()
        region.AddPaths(grown,pc.PT_SUBJECT,True)
        region.AddPaths([paths[j]for j in refs],pc.PT_CLIP,True)
        keep[i]=bool(region.Execute(pc.CT_DIFFERENCE,pc.PFT_NONZERO,pc.PFT_NONZERO))
    return keep


def checksum(data):
    h=2166136261
    for b in data:
        h=((h^b)*16777619)&0xffffffff
    return h

def generate(world,out):
    pieces=parts(world.read_bytes())
    # Match the order and palette UVs used by World::prepareTable.
    vv=[]
    ii=[]
    base=0
    for j,row in enumerate(pieces):
        v=row[7].copy()
        v[:,3:]=((j+.5)/32,.5)
        vv.append(v)
        ii.append(row[8].astype('i4')+base)
        base+=len(v)
    vertices=np.vstack(vv).astype('<f4')
    ids=np.concatenate(ii)
    assert 0<base and len(pieces)<=32 and 0<=ids.min()<=ids.max()<base
    assert base*20+len(views)*6144*2<=6144*20
    assert len(ids)<=12288 and len(ids)%3==0
    tri=vertices[ids,:3].reshape(-1,3,3).astype('f8')
    bits=np.zeros(len(tri),np.uint8)
    lines=['// Generated from assets/world.bin by tools/table_visibility.py.',
        '#pragma once','namespace tableView {',
        'constexpr u32 vertexHash=0x%08xu,indexHash=0x%08xu;'%
        (checksum(vertices.tobytes()),checksum(ids.astype('<u2').tobytes())),
        'constexpr unsigned runs=%d;'%len(views),
        'inline int from(Vec pos){']
    for i,group in enumerate(views):
        union=np.any(np.stack([mask(tri,e)for e in group]),axis=0)
        bits[union]|=1<<i
        n=int(union.sum())
        assert 0<n<=2048 and n<len(tri)
        print('Group',i,group,'retaining',n,'of',len(tri),'faces')
        for x,y,z in group:
            lines.append(' if(pos.x==%d.f&&pos.y==%d.f&&pos.z==%d.f)return %d;'%(x,y,z,i))
    lines+=[' return -1;','}','constexpr u8 visible[]={']
    for i in range(0,len(bits),60):
        lines.append(' '+','.join(map(str,bits[i:i+60]))+',')
    lines+=['};','} // namespace tableView','']
    out.write_bytes('\n'.join(lines).encode('ascii'))

if __name__=='__main__':
    root=Path(__file__).resolve().parents[1]
    generate(root/'assets/world.bin',root/'src/table_visibility.inc')
