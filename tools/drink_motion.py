"""Convert BP_Drink's two timelines from the supplied PC installation.
The three channels of its floating-number location track have identical
control points. The separate popup track affects only the bottle.
"""
import math, struct
from pathlib import Path
from table_motion import pkg

def curve(data,at,n):
    assert struct.unpack_from('<I',data,at)[0]==n
    result=[]
    for i in range(n):
        pos=at+4+27*i
        assert data[pos]==2 and data[pos+2]==0
        t,v,arr,aw,leave,lw=struct.unpack_from('<6f',data,pos+3)
        assert not aw and not lw and arr==leave
        result.append((t,v,arr))
    return result

def generate(path):
    obj=pkg("BP_Drink")
    parts={name:data for name,data,*_ in obj.ex}
    popup=curve(parts["CurveVector_1"],4,5)
    assert all(abs(t-.1*j)<1.e-6 and v==5*(j%2) and m==0 for j,(t,v,m) in enumerate(popup))
    loc=[curve(parts["CurveVector_0"],4+i*168,6) for i in range(3)]
    assert loc[0]==loc[1]==loc[2]
    pitch=curve(parts["CurveFloat_0"],4,6)
    loop=struct.unpack_from('<f',parts['Timeline_Template'],10)[0]
    duration=struct.unpack_from('<f',parts['Timeline_Popup_Template'],8)[0]
    assert math.isclose(loop,1.95,abs_tol=1.e-6) and duration==.5
    code=parts['ExecuteUbergraph_BP_Drink']
    def literal(at):
        assert code[at]==0x37
        return struct.unpack_from('<d',code,at+1)[0]
    constants=[literal(at) for at in (1603,1714,2120,3938,4123,4132)]
    assert constants==[.5,8.,1.3,2.,.3,.8]
    out=['// Generated from BP_Drink by tools/drink_motion.py.', '#pragma once',
         'namespace pg {namespace drinkMotion {',
         'struct Key { float time,value,slope; };']
    for name,keys in [('popup',popup),('location',loc[0][1:]),('pitch',pitch[1:])]:
        out.append('constexpr Key '+name+'[]={')
        out.extend(' {%.8ff,%.8ff,%.8ff},'%key for key in keys)
        out.append('};')
    for name,value in zip(('movement','angle','focus','start','slow','fast','period','refractory'),constants+[loop,duration]):
        out.append('constexpr float '+name+'=%.8ff;'%value)
    out+=['}}','']
    path.write_text('\n'.join(out),encoding='utf8')
    print('BP_Drink popup, number location XYZ, number pitch and timeline playback parameters verified.')

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'src/drink_motion.inc')
