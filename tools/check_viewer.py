"""Check the fixed panel mode and backward compatibility with older logs and reports."""
import json,subprocess
from pathlib import Path
base=Path(__file__).resolve().parents[1]
def main():
 h=(base/'diagnostic/真机帧率查看.html').read_text('utf-8-sig')
 js=h.split('<script>',1)[1].split('</script>',1)[0].split("$('pick').onclick=",1)[0]
 def fixture(version,name):
  return (base/'docs/qa'/version/name).read_text('utf-8-sig')
 a=fixture('0.9.16','emulated-meter-summary.txt')
 b=fixture('0.9.17','emulated-meter-summary.txt')
 c=fixture('0.9.18','emulated-meter-summary.txt')
 d=fixture('0.9.19','emulated-meter-summary.txt')
 e=fixture('0.9.20','emulated-meter-summary.txt')
 f=fixture('0.9.25','emulated-meter-summary.txt')
 direct=fixture('0.9.27','emulated-meter-summary.txt')
 actual=fixture('0.9.31','emulated-meter-summary.txt')
 limited=(base/'diagnostic/模拟器限额对照-0.9.31.txt').read_text('utf-8-sig')
 sample='PGST Vita 0.9.26, play\n'+'\n'.join(f'{(n+1)*10000} Perf cap={cap} fps={fps} frames={fps*10} p95_ms=24 max_ms=38 late=2 main_ms=4.5 gfx_wait_ms=2.1 flip_wait_ms=10 drawMax=220 poolMax=5248 skips=0 screen=10 phase=4 gpuMHz=222 slow_screen=10 slow_layer=0 slow_phase=4 slow_lens=4 slow_main_ms=3 slow_gfx_ms=4 slow_flip_ms=31 quality={quality} sceneW={w} sceneH={hh} reused=8' for n,(cap,fps,quality,w,hh) in enumerate(((60,54,0,576,320),(60,35,1,736,416),(30,28,2,960,544),(60,57,0,576,320),(60,42,3,960,544))))
 preamble='const [first,second,third,fourth,fifth,sixth,direct,game,actual,limited]='+json.dumps([a,b,c,d,e,f,direct,sample,actual,limited])+';\n'
 preamble+='const choiceFile='+json.dumps(fixture('0.9.34','emulator-choices.txt'))+';\n'
 test=r'''
const assert=require('node:assert/strict');
const a=parse(first),b=parse(second),g=parse(game);
assert.equal(a.version,'0.9.16');assert.equal(b.version,'0.9.17');
const c=parse(third);
assert.equal(c.version,'0.9.18');
const d=parse(fourth);
assert.equal(d.version,'0.9.19');
const e=parse(fifth),latest=parse(sixth);
assert.equal(e.version,'0.9.20');
assert.equal(latest.version,'0.9.25');
assert.equal(latest.mode,'性能');
for(const older of [a,b,c,d,e])assert.equal(pairRows(older,latest).length,9);
assert.equal(latest.rows[6].n,1560);
for(const older of [a,b,c])assert.equal(pairRows(older,d).length,9);
assert.equal(d.rows[6].n,1560);
assert.equal(pairRows(a,c).length,9);
assert.equal(pairRows(b,c).length,9);
assert.equal(c.rows[6].n,1560);
assert.equal(g.version,'0.9.26');
const header='391 PGST Vita 0.9.31, play\n';
const intro=game.split('\n')[1].replace('slow_screen=10','slow_screen=1');
const selectRow=(suffix='')=>intro.replace('slow_screen=1','slow_screen=10')+suffix;
const perfHeader='301 PGST Vita 0.9.34, play\n';
const windowA=' bottle_n=100 bottle_fps=50.00 bottle_late=1 bottle_main_ms=6.00 bottle_gfx_ms=4.00 hand_n=200 hand_fps=60.00 hand_late=0 hand_main_ms=4.00 hand_gfx_ms=2.00';
const windowB=' bottle_n=60 bottle_fps=60.00 bottle_late=0 bottle_main_ms=4.00 bottle_gfx_ms=2.00 hand_n=0 hand_fps=0.00 hand_late=0 hand_main_ms=0.00 hand_gfx_ms=0.00';
const selectLog=(...lines)=>parse(perfHeader+lines.map(x=>selectRow(x)).join('\n'));
const selections=selectLog(windowA,windowB,'');
assert.deepEqual(selectionTotals(selections.rows),[
 {label:'选酒',n:160,fps:160/3,late:1,main:5.25,gfx:3.25,sync:null},
 {label:'选牌',n:200,fps:60,late:0,main:4,gfx:2,sync:null}]);
const timed=selectLog(windowA+' bottle_sync=40 hand_sync=80',windowB+' bottle_sync=30 hand_sync=0');
assert.deepEqual(selectionTotals(timed.rows).map(r=>r.sync),[70,80]);
assert.equal(selectionTotals(selectLog(windowA+' bottle_sync=101 hand_sync=80').rows)[0].sync,null);
const actions=' bottle_sync=40 hand_sync=80 skill_n=50 skill_fps=50.00 skill_late=0 skill_main_ms=4.50 skill_gfx_ms=3.75 skill_sync=22 bottle_compact=14 hand_compact=8 skill_compact=9';
const combo=a=>selectionTotals(selectLog(windowA+a).rows);
assert.deepEqual(combo(actions).map(v=>[v.label,v.n,v.sync,v.compact]),[['选酒',100,40,14],['选牌',200,80,8],['用牌',50,22,9]]);
assert.equal(combo(actions.replace('skill_n=50','skill_n=50000')).length,2);
assert.equal(combo(actions.replace('skill_compact=9','skill_compact=99'))[2].compact,undefined);
assert.equal(combo(actions.slice(0,60)).length,2);
assert.equal(combo(actions)[2].fps,50);
assert.deepEqual(selectionTotals(g.rows),[]);
for(const invalid of ['hand_n=500','hand_n=200.5','hand_n=0','hand_n=','hand_n=99999999999']){
 const row=selectLog(windowA.replace('hand_n=200',invalid)).rows;
 assert.equal(row.length,1);assert.deepEqual(selectionTotals(row),[]);
}
for(const invalid of ['hand_late=201','hand_late=0.2','hand_late=','hand_late=XXX']){
 const row=selectLog(windowA.replace('hand_late=0',invalid)).rows;
 assert.equal(row.length,1);assert.deepEqual(selectionTotals(row),[]);
}
assert.deepEqual(selectionTotals(selectLog(windowA.slice(0,-11)).rows),[]);
assert.deepEqual(selectionTotals(selectLog(windowA.replace('bottle_fps=50.00','bottle_fps=0')).rows),[]);
assert.deepEqual(selectionTotals(selectLog(windowA.replace('bottle_late=1','bottle_late=3')).rows),[]);
assert.equal(selectionTotals(selectLog(windowB).rows).length,1);
console.log('PASS selection phases, time-weighted FPS, sample-weighted waits, missing, old, partial and malformed windows');
const loaded=(state,ram,more='')=>parse(header+'507 Journal: health='+state+' slot=-1 seq=256\n840 Movie preload: 45 surfaces, 42.90 MiB, extra=11, compressed='+ram+' MiB\n'+more+intro);
const ok=loaded(0,8);
assert.equal(ok.rows[0].spot,'片头');
assert.equal(ok.alerts.length,0);
assert.deepEqual(ok.details,['动画预读已分配 8 MiB 内存。']);
assert.deepEqual(loaded(0,0).details,['本次未分配额外的动画预读内存，按需读取画面。']);
assert.equal(loaded(0,88).details.length,0);
// An earlier build let two writers flush a partial copy of this prefix.
const prefix='1327 Movie preload: 45 surfaces, 42.90 MiB, extra=11, compressed=';
const legacy=s=>parse(header+s+'\n2307 Journal: health=2 slot=-1 seq=0\n');
assert.deepEqual(legacy(prefix+prefix+'8 MiB').details,ok.details);
assert.deepEqual(legacy(prefix+prefix+'0 MiB').details,loaded(0,0).details);
assert.equal(legacy(prefix+prefix+'8 MiB').alerts.length,1);
for(const line of [prefix+prefix+'88 MiB','broken '+prefix+'8 MiB',prefix+prefix.slice(1)+'8 MiB',prefix.repeat(3)+'8 MiB']){
 assert.equal(legacy(line).details.length,0);
}
assert.match(loaded(1,8).alerts.join(''),/有效进度/);
assert.match(loaded(2,8).alerts.join(''),/未找到.*有效进度/);
assert.match(loaded(3,8).alerts.join(''),/暂停写入/);
assert.equal(loaded(17,8).alerts.length,0);
assert.match(loaded(0,8,'902 Journal recovery copy failed, primary verified seq=257\n').alerts[0],/主档.*副本/);
for(const message of ['Background write failed','Save failed','Final save verification failed']){
 const short=parse(header+'723 '+message+'\n860 '+message);
 assert.equal(short.rows.length,0);assert.equal(short.alerts.length,1);
 assert.match(short.alerts[0],/保存失败/);
}
const journalLine=(fields={})=>{
 const d={slot:'b',kind:'access',stage:'open',code:'8001000d',bytes:0,seq:257,attempts:4,free:'2147483648',total:'68719476736',...fields};
 return '810 Journal failure slot='+d.slot+' kind='+d.kind+' stage='+d.stage+' code=0x'+d.code+' bytes='+d.bytes+' seq='+d.seq+' attempts='+d.attempts+' free='+d.free+' total='+d.total+'\n';
};
const failure=fields=>parse(header+journalLine(fields));
for(const free of ['2000000000','2147483647','2147483648','2147483649','4294967295','4294967296','4294967297','68719476736']){
 const result=failure({free}),msg=result.alerts.join('');
 assert.equal(result.alerts.length,1);assert.match(msg,/主档 B.*只读.*占用/);
 assert.ok(msg.replaceAll(',','').includes(free+' 字节'),msg);
 assert.doesNotMatch(msg,/空间不足|空间不够|清除/);
}
const eio=failure({kind:'write',stage:'write',code:'80010005',bytes:166});
assert.match(eio.alerts[0],/写入.*0x80010005.*166/);
assert.match(failure({kind:'full',stage:'write',code:'8001001c',free:0,attempts:1}).alerts[0],/分配.*空间.*0 字节/);
assert.doesNotMatch(failure({kind:'full',code:'8001000d'}).alerts.join(''),/空间不足|分配.*空间/);
assert.match(failure({kind:'verify',stage:'verify',code:'00000000',bytes:832}).alerts[0],/回读.*备份/);
assert.match(failure({kind:'state',slot:'none',stage:'position',code:'00000000',attempts:0,free:'?',total:'?'}).alerts[0],/进度.*位置.*未写入/);
assert.doesNotMatch(failure({kind:'state',slot:'none',stage:'run',code:'00000000',attempts:0,free:'?',total:'?'}).alerts[0],/ux0/);
const rescue=parse(header+journalLine({slot:'rescue'})+'902 Journal recovery copy failed, primary verified seq=257\n');
assert.equal(rescue.alerts.length,1);assert.match(rescue.alerts[0],/主档.*副本.*0x8001000d/);
const missed=parse(header+journalLine().replace(/free=.*/,'free=? total=? query=0x80010005')+'910 Final save verification failed\n');
assert.equal(missed.alerts.length,1);assert.match(missed.alerts[0],/容量.*未能读取/);assert.doesNotMatch(missed.alerts[0],/0 字节|空间不足/);
assert.doesNotMatch(parse(header+'820 Save failed\n').alerts[0],/空间/);
const retryLine='812 Journal retry succeeded slot=b seq=258 attempts=3\n',retried=parse(header+retryLine);
assert.equal(retried.alerts.length,0);assert.match(retried.details.join(''),/重试.*成功/);
const autoCtx='810 Autosave seq=257 challenge=1 checkpoint=6 round=41 first=0x80010013\n';
const autoFail=parse(header+autoCtx+journalLine({stage:'recheck',attempts:7}));
assert.match(autoFail.details.join(''),/挑战.*41.*结算.*80010013/);
assert.match(autoFail.alerts.join(''),/复核.*8001000d.*7 次/);
assert.match(failure({stage:'changed',attempts:2}).alerts.join(''),/暂停写入.*备份/);
assert.ok(!failure({attempts:8}).alerts.length);
assert.ok(!parse(header+autoCtx+header).details.length);
assert.ok(!parse(header+autoCtx.replace('round=41','round=100001')).details.length);
for(const n of [5,6,7])assert.match(parse(header+retryLine.replace('attempts=3','attempts='+n)).details.join(''),/重试.*成功/);
assert.ok(!parse(header+retryLine.replace('attempts=3','attempts=8')).details.length);
assert.match(parse(header+'820 Journal recovery copy skipped, unavailable during retry, primary verified seq=258\n').alerts[0],/主档.*已通过.*跳过/);
console.log('PASS automatic checkpoint, seven attempts, blocked progress, unavailable mirror and latest session.');
const probe='PGST90002 v0.9.32 session=test-7D10C05D pass=1 trigger=boot result=PASS steps=12 seq=12 slowest_batch_ms=18 slot=- stage=done code=0x00000000 attempts=0 held=not-tested reopened=ok free=2147483648 total=68719476736\n';
const again=probe.replace('pass=1 trigger=boot','pass=2 trigger=button').replace('seq=12','seq=24').replace('held=not-tested','held=0x80010009');
const tested=parse(probe+again);
assert.equal(tested.samples.length,2);
assert.equal(tested.samples[0].pass,1);
assert.equal(tested.samples[1].old,'0x80010009');
assert.equal(tested.samples[1].fresh,'ok');
assert.equal(tested.samples[1].free,'2147483648');
assert.equal(tested.samples[1].valid,true);
assert.equal(tested.samples[1].warn,true);
assert.equal(tested.samples[0].warn,false);
const incomplete=again.replace('result=PASS steps=12','result=FAIL steps=5').replace('stage=done','stage=recheck').replace('0x00000000 attempts=0','0x8001000D attempts=7').replace('slot=-','slot=b');
assert.equal(parse(incomplete).samples[0].code,'0x8001000D');
assert.ok(!parse(incomplete).samples[0].valid);
assert.equal(parse(probe+incomplete.slice(0,84)).invalidSamples,1);
assert.equal(parse(probe.replace('free=2147483648 total=68719476736','free=? total=? query=0x80010013')).samples[0].free,'?');
for(const bad of ['stage=<img>','stage=done steps=13','stage=../data','stage=hi']){
 assert.throws(()=>parse(probe.replace('stage=done',bad)));
}
assert.throws(()=>parse(probe.replace('2147483648','999999999999999999999')));
assert.throws(()=>parse(probe.replace('2147483648','80000000000')));
assert.throws(()=>parse(probe.replace('steps=12','steps=11')));
assert.throws(()=>parse('123 PGST90002 save check 0.9.32 test-DDEEFF00\n'),/summary\.txt/);
console.log('PASS isolated autosave reports, two rounds, stale vs fresh handles, interrupted tail, return code and storage counters.');
const startup=parse(header+'308 Journal read retry succeeded slot=b attempts=3\n');
assert.equal(startup.alerts.length,0);assert.match(startup.details.join(''),/读档.*重试.*成功/);
const locked=parse(header+'304 Journal read unavailable slot=a code=0x8001000d attempts=4\n310 Journal: health=3 slot=1 seq=256\n');
assert.match(locked.alerts.join(''),/暂停写入/);
assert.match(locked.details.join(''),/主档 A.*0x8001000d/);
assert.doesNotMatch(locked.alerts.join(''),/空间/);
assert.deepEqual(parse(header+'304 Journal read unavailable slot=a code=0x8001000d attempts=4\n'+header).details,[]);
const twice=parse(header+journalLine().repeat(10)+retryLine+header+intro);
assert.deepEqual(twice.alerts,[]);assert.ok(!twice.details.join('').includes('重试'));
assert.equal(parse(header+journalLine().repeat(100)).alerts.length,1);
for(const fields of [{free:'-12'},{slot:'<img>'},{kind:'full<script>'},{stage:'../../secret'},{seq:'33;alert'},{bytes:1024},{attempts:30},{code:'<>?'}]){
 const msg=failure(fields).alerts.join('');
 assert.ok(!msg.includes('<')&&!msg.includes('secret')&&!msg.includes('alert'));
}
assert.doesNotMatch(failure({free:'9007199254740993',total:'100'}).alerts.join(''),/字节可用|9,007/);
assert.doesNotMatch(failure({free:'18446744073709551616',total:'18446744073709551617'}).alerts.join(''),/字节可用|18,446/);
console.log('PASS exact 64-bit free bytes, full vs access, short write, failed verification, invalid state, legacy messages, transient recovery and untrusted fields.');

const mixed=loaded(3,8,header+'410 Journal: health=0 slot=0 seq=2\n620 Using streamed movie playback\n');
assert.equal(mixed.alerts.length,0);
assert.deepEqual(mixed.details,['本次使用逐帧读取，未启用动画预读。']);
assert.equal(g.details.length,0);
assert.deepEqual(levels,['性能','均衡','原生','性能960']);
assert.deepEqual(selectRows(g,60,3).map(r=>[r.fps,r.sceneW,r.sceneH]),[[42,960,544]]);
const contrast=parse(direct);
assert.equal(contrast.version,'0.9.27');
const now=parse(actual);
assert.equal(now.version,'0.9.31');
const reference=parse('\ufeffVita3K 限额对照  CPU 60/10000  单逻辑处理器  960 x 544  1x\r\n'+actual);
assert.equal(now.simulation,false);
const measured=parse(limited);
assert.equal(measured.simulation,true);
assert.equal(measured.version,now.version);
assert.equal(pairRows(measured,now).length,9);
assert.equal(reference.simulation,true);
assert.equal(pairRows(reference,now).length,9);
assert.deepEqual(reference.rows,now.rows);
assert.equal(reference.details.filter(x=>x.includes('Vita3K')).length,1);
assert.equal(parse(actual+'\nVita3K 限额对照  CPU 60/10000  单逻辑处理器  960 x 544  1x').simulation,false);
assert.equal(now.mode,'性能960');
assert.equal(now.rows.reduce((s,v)=>s+v.n,0),7104);
assert.equal(pairRows(contrast,now).length,9);
assert.equal(contrast.rows.reduce((s,v)=>s+v.n,0),7104);
assert.equal(latest.rows.reduce((s,v)=>s+v.n,0),7104);
assert.equal(contrast.mode,'性能960');assert.equal(pairRows(latest,contrast).length,9);
assert.equal(g.rows.length,5);assert.deepEqual(selectRows(g,60,-1).map(r=>r.fps),[54,35,57,42]);
assert.deepEqual(selectRows(g,60,0).map(r=>r.fps),[54,57]);
assert.deepEqual(selectRows(g,30,2).map(r=>r.fps),[28]);
assert.equal(selectRows(g,60,2).length,0);
assert.equal(a.mode,'');assert.equal(b.mode,'性能');
const data=pairRows(a,b);
assert.equal(data.length,9);
assert.equal(data[3].a.n,1620);assert.equal(data[3].b.name,'对局');
assert.equal(data[3].delta,b.rows[3].fps-a.rows[3].fps);
assert.deepEqual(pairRows(b,a).map(x=>x.delta),data.map(x=>-x.delta+0));
assert.throws(()=>pairRows(a,g));
assert.throws(()=>pairRows(a,{...b,rows:b.rows.slice(1)}));
assert.throws(()=>pairRows(a,{...b,rows:b.rows.map((v,i)=>i===4?{...v,n:15}:v)}));
assert.throws(()=>pairRows(a,{...b,rows:b.rows.map((v,i)=>i===4?{...v,cap:30}:v)}));
assert.throws(()=>pairRows(a,{...b,rows:b.rows.map((v,i)=>i===4?{...v,name:'不同'}:v)}));
assert.throws(()=>pairRows(a,{...b,alerts:['错误']}));
assert.throws(()=>parse(second.replace(/^合计.*$/m,'')));
assert.throws(()=>parse(second.replace(/(合计 )\d+/,'$1x')));
assert.throws(()=>parse('not a report'));
// Six rows, with two subset rows. Only the two settled groups contribute
// to the average and late totals. Reject a partial or edited report.
{
 const m=parse(choiceFile);
 assert.ok(m.choices&&!m.game);
 assert.deepEqual(m.rows.map(r=>r.n),[2400,1830,800,610,180,180]);
 assert.equal(m.total.n,4230);assert.equal(m.total.late,211);
 assert.equal(m.total.seconds,(44482614+34794629)/1e6);
 assert.equal(m.total.fps,4230e6/(44482614+34794629));
 assert.equal(m.version,'0.9.34');
 assert.equal(m.rows[0].fps,2400e6/44482614);
 assert.equal(m.rows[2].p95,22.361);assert.equal(m.rows[3].max,932.341);
 assert.equal(m.rows[5].sync,0);
 const windows=parse('\ufeff'+choiceFile.replace(/\n/g,'\r\n'));
 assert.deepEqual(pairRows(m,windows).map(p=>p.delta),[0,0,0,0,0,0]);
 assert.throws(()=>pairRows(a,m));assert.throws(()=>pairRows(m,a));
 assert.throws(()=>pairRows(m,g));assert.throws(()=>pairRows(m,{...m,rows:m.rows.slice(1)}));
 const light=parse(choiceFile.replace(/^(bottle|red_bottle) (.*)sync=0 compact=0$/gm,'$1 $2sync=401 compact=250'));
 assert.equal(light.rows[0].sync,401);assert.equal(light.rows[2].compact,250);
 const errors=parse(choiceFile.replace('errors=0 audio_gaps=0','errors=1 audio_gaps=4'));
 assert.ok(errors.alerts.length);assert.throws(()=>pairRows(m,errors));
 const edit=(a,b)=>{assert.ok(choiceFile.includes(a));assert.throws(()=>parse(choiceFile.replace(a,b)))};
 edit('960x544','480x272');edit('60 FPS','30 FPS');edit('2400 ','2401 ');
 edit('44482614','0');edit('53.954','53.4');edit('53.954','NaN');
 edit('22.990','999.000');edit('405.232','-1.000');edit('over25=114','over25=2401');
 edit('sync=0 compact=0','sync=0 compact=1');edit('sync=0 compact=0','sync=2401 compact=0');
 edit('over25=32','over25=190');edit('red_bottle','red_hand');edit('red_hand','<img>');
 edit('frames=4590','frames=4589');edit('audio_gaps=0','audio_gaps=-1');
 assert.throws(()=>parse(choiceFile.trim().split('\n').slice(0,8).join('\n')));
 assert.throws(()=>parse(choiceFile+choiceFile));
 assert.throws(()=>parse(choiceFile.slice(0,80)+' '.repeat(9000)));
 console.log('PASS six battle groups, weighted selection times, BOM, duplicate subsets, invalid timing and separate comparison routes');
}

console.log('PASS preload and journal diagnostics, fixed 0.9.27 and 0.9.31 panel reports, 30/60 limits, prior graphics logs, 9 matched scenes, incomplete, untrusted, mismatched and alert reports');
'''
 subprocess.run(['node','-'],input=(preamble+js+test).encode(),check=True)
if __name__=='__main__':main()
