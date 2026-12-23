"""Read the seven distinct reaction times from the supplied Fam animation scripts."""
import re,struct
from pathlib import Path
from chobi import script
from reactions import animation
from table_motion import pkg
from bank import tag

def generate(dst):
    out=['// Generated from CS_FamAnim_Drink_* by tools/drink_cues.py.',
         '#pragma once','namespace pg {namespace drinkCues {']
    times={}
    for strength in ('Weak','Strong','Final'):
        for take in ('C' if strength=='Final' else 'ABC'):
            name='Drink_'+strength+'_'+take+'_00'
            source='CS_FamAnim_'+name
            assert any(q.split('/')[-1]==source for q in pkg('DA_FamAnim_'+name).refs)
            p=pkg(source)
            first,second=script(p)
            raw=p.ex[first[0]-1][1]
            assert first[2]=='Wait' and len(raw)==10
            seconds=round(struct.unpack_from('<f',raw,2)[0],5)
            film=animation(name)
            if strength=='Final':
                assert second[2]=='Dialogue'
                key,=re.findall(rb'BATTLE_[A-Za-z0-9_-]+',p.ex[second[0]-1][1])
                out+=['constexpr float finalAt=%.4ff;'%seconds,
                      'constexpr const char* finalLine="%s";'%key.decode('ascii')]
                assert film in times
            else:
                assert second[2]=='RunScript'
                assert second[3].endswith('CS_Battle_Drink_'+('Low'if strength=='Weak' else'High'))
                assert film not in times
                times[film]=seconds
    assert len(times)==6
    out+=['inline float reaction(const char* film){',' switch(tag(film)){']
    for src,seconds in times.items():
        out.append(' case 0x%08xu:return %.4ff; // %s'%(tag(src),seconds,src))
    out+=[' default:return %.4ff;'%times['T_FAM_DRINK_A_TYPEA_01'],' }','}','}}']
    dst.write_text('\n'.join(out)+'\n',encoding='utf-8')
    print('Seven animation scripts, six drink films. The finale has a fixed response.')

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'src/drink_cues.inc')

