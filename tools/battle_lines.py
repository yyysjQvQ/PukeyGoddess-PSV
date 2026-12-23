"""Build battle dialogue pools from the supplied edition's Chobi graphs.
A common prefix is not a pool. Follow Switch, If, Random and Weight in
their authored order, including the dedicated first glass selection.
"""
from chobi import script,lists
from cooked import ROOT,Package,Read,attrs,index
import csv,struct
from collections import Counter

def branches(package):
    items=list(script(package))
    def conditions(ref):
        labels=[]
        for j in lists(package.ex[ref-1][1]).get(0,[]):
            name,b=package.ex[j-1]
            assert 'ChobiCondition_' in name
            kind=name.split('_')[2]
            # Keep checks for default and non-default comparison operators.
            if kind in ('CurrentPhase','FamTableLevel','GameLevel') and len(b)==10:
                assert attrs(Read(b))==[1]
                kind+=str(struct.unpack_from('<I',b,2)[0])
            elif kind=='CurrentPhase':
                kind+={bytes.fromhex('810301'):'0',bytes.fromhex('0401'):'1',
                       bytes.fromhex('000303'):'01',bytes.fromhex('00050303000000'):'03'}[b[:-4]]
            elif kind in ('ChallengeMode','FamDefeatSealedOnCheer','FamAlcoholPercent','CurrentTurn'):
                assert not attrs(Read(b))
            labels.append(kind)
        return tuple(labels)
    result=[]
    for ref,br,op,thing,key in items:
        if op not in ('If','Case'):continue
        terms=conditions(ref)
        for arm in ([1,2] if op=='If' else [1]):
            prefix=br+str(ref)+'.'+str(arm)+'/'
            choices=[]
            for j,path,action,asset,line in items:
                if not path.startswith(prefix):continue
                if action=='Weight':
                    # None of these pools overrides its default weight.
                    b=package.ex[j-1][1]
                    assert attrs(Read(b))==[1] and len(lists(b)[1])==1
                if action=='Dialogue' and line.startswith('BATTLE_'):
                    choices.append(line)
            if choices:result.append((terms+('Else',)*(arm==2),choices))
    return result

def generate(home=ROOT):
    idx=index()
    source=lambda name:Package(idx['CS_Battle_'+name])
    pools={};rows=[]
    def group(asset,labels,conditions):
        cases=branches(source(asset))
        assert len(cases)==len(labels),(asset,len(cases),labels)
        for key,(terms,choices),required in zip(labels,cases,conditions):
            assert terms==tuple(required.split()),(asset,key,terms,required)
            assert choices and len(set(choices))==len(choices) and key not in pools
            pools[key]=choices
            rows.extend((asset,key,' '.join(terms),i,k) for i,k in enumerate(choices))
    group('Bottle_Wait_Select',
          ['challenge3','challenge2','challenge1','level3','level2','level1',
           'bottle1','bottle2','bottle3','bottle4High','bottle4'],
          ['CurrentPhase0 ChallengeMode FamTableLevel3','CurrentPhase0 ChallengeMode FamTableLevel2',
           'CurrentPhase0 ChallengeMode','CurrentPhase0 GameLevel3','CurrentPhase0 GameLevel2',
           'CurrentPhase0','CurrentPhase1','CurrentPhase2','CurrentPhase3',
           'CurrentPhase4 FamAlcoholPercent','CurrentPhase4'])
    for n in (1,2,3):
        story=pools['level'+str(n)]
        challenge=pools['challenge'+str(n)]
        assert len(story)==5 and challenge[:5]==story and len(challenge)==15
        assert challenge[5:]==pools['challenge1'][5:]
    group('Glass_Wait_Select',['first','later'],['CurrentTurn','CurrentTurn Else'])
    assert len(pools['first'])==1 and len(pools['later'])==5
    selectors=['CurrentPhase01','CurrentPhase03','CurrentPhase4']
    for asset,label in [('Bottle_Cancel','cancel'),('Bottle_Confirm','confirm'),
                        ('Trick_Wait_Select','hand'),('Cheers','cheers')]:
        final=asset=='Cheers'
        group(asset,['last']*final+[label+str(i) for i in [0,2,4]],
              ['FamDefeatSealedOnCheer']*final+selectors)
    for asset,groupname in [('Drink_Low','low'),('Drink_High','high')]:
        group(asset,[groupname+'0',groupname+'4'],selectors[1:])
    # CS_Battle_Win contains one pair of voice-synchronised overkill
    # clips and four separate dialogue pools after AddCoinBattleWin.
    win=source('Win')
    events=list(script(win))
    awards=[]
    for ref,br,op,_,_ in events:
        if op!='Random':continue
        choice=[];which=br+str(ref)+'.'
        for i,path,act,_,line in events:
            if not path.startswith(which):continue
            if act=='Weight':
                assert attrs(Read(win.ex[i-1][1]))==[1]
            if act in ('Dialogue','VoiceSyncDialogue') and line.startswith('BATTLE_WIN_'):
                choice.append(line)
        if choice:awards.append(choice)
    assert [len(c) for c in awards]==[2,2,3,3,2]
    assert set(awards[0]).isdisjoint(awards[3]) and awards[1]==awards[2][1:]
    assert sorted(awards[0]+awards[3])==['BATTLE_WIN_PHASE010_%03d'%i for i in range(0,50,10)]
    for key,terms,choices in zip(('over','highTable','win0','win1','win4'),
            ('Overkill','HighTable','CurrentPhase0','CurrentPhase03','CurrentPhase4'),awards):
        pools[key]=choices
        rows.extend(('Win',key,terms,i,k) for i,k in enumerate(choices))
    def script_time(action,op):
        p=source(action)
        found=[struct.unpack_from('<f',p.ex[j-1][1],len(p.ex[j-1][1])-8)[0] for j,_,name,_,_ in script(p) if name==op]
        assert len(found)==1
        return found[0]
    wait=script_time('Trick_Wait_Select','Wait')
    assert wait==.5
    lines=['// Generated from nine CS_Battle scripts by tools/battle_lines.py.',
           '#pragma once','namespace pg {namespace battleLines {',
           'constexpr float cardDelay=%.4ff;'%wait,
           'struct Pool { const char* const* names; int count; };',
           'template<size_t N> constexpr Pool pool(const char*const(&names)[N]){return {names,int(N)};}']
    for key,choices in pools.items():
        lines.append('constexpr const char* %sKeys[]={'%key)
        lines.extend(' "'+name+'",'for name in choices)
        lines+=['};','constexpr auto %s=pool(%sKeys);'%(key,key)]
    lines+=['}}','']
    (home/'src/battle_lines.inc').write_text('\n'.join(lines),encoding='utf-8')
    with (home/'work/battle-lines.csv').open('w',encoding='utf-8-sig',newline='')as f:
        out=csv.writer(f)
        out.writerow(['script','group','conditions','index','line'])
        out.writerows(rows)
    print(len(pools),'groups,',len(rows),'branches,',len(set(r[-1] for r in rows)),'distinct lines')
if __name__=='__main__':generate()
