"""Safeguards for the dark character outlines in the conversion pipeline."""
import numpy as np
import movie

def run():
    # A thin black outline can decode as (0,40,0) next to the green screen.
    # Preserve real cool colours away from the outer two pixels.
    raw=np.full((17,19,3),[0,254,0],dtype=np.uint8)
    raw[3:14,3:16]=[35,29,44]
    raw[3,4]=[0,40,0]
    raw[4,5]=[12,58,14]
    raw[7,9]=[0,40,0]
    raw[8,10]=[22,57,38]
    raw[8,11]=[31,79,71]
    raw[6,15]=[219,114,139]
    raw[13,3]=[16,13,22]
    raw[3,10]=[0,20,0]
    raw[5,3]=[0,185,0]
    raw[12,15]=[0,8,2]
    base,original=movie.key(raw)
    opts={'outline':True}
    output,alpha=movie.key(raw,**opts)
    assert np.array_equal(alpha,original)
    assert np.array_equal(output[:,:,::2],base[:,:,::2])
    changes=output[:,:,1]!=base[:,:,1]
    expected=np.zeros_like(changes)
    for y,x in [(3,4),(4,5),(3,10),(12,15)]:expected[y,x]=True
    assert np.array_equal(changes,expected),np.argwhere(changes)
    assert output[3,4,1]==output[3,10,1]==0
    assert output[4,5,1]<=14
    assert np.array_equal(output[5:12,5:14],raw[5:12,5:14])
    assert np.array_equal(output[alpha==0],base[alpha==0])
    # No false neighbours at image boundaries or in fully opaque clips.
    for shape in [(1,1),(32,64),(64,32)]:
        image=np.full((*shape,3),[2,50,5],dtype=np.uint8)
        out,a=movie.key(image,**opts)
        assert np.array_equal(out,image)
        image[0,0]=[0,254,0]
        if shape[0]>1:
            out,a=movie.key(image,**opts)
            assert np.array_equal(out[-1,-1],image[-1,-1])
    print("PASS dark outline spill, true interior green, skin, blue shadow, matte, corners and opaque crops")

if __name__=='__main__':run()
