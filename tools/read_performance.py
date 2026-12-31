"""Summarize only the selected PGST run log. Never changes the device."""
import argparse,re,math,sys
from pathlib import Path
import read_gpu_trace as trace
LAYERS='无 暂停 设置 图鉴 帮助 确认 跳转 状态 对话记录 检查 挑战 链接 阅读物品'.split()
PHASES='开始 选酒 接受 洗杯 手牌 选目标 抛硬币 使用卡牌 选杯 揭示 干杯 饮用 计分 发牌 弃牌 特写 规则 选规则 亲吻 卡牌效果 硬币结果'.split()
LENSES='无 对焦 饮用 计分 场景缩放'.split()
assert (len(LAYERS),len(PHASES),len(LENSES))==(len(trace.LAYERS),len(trace.PHASES),len(trace.LENSES))
SCENES='开场提示 标志 标题 难度 推门 剧情 探索 酒吧 灵魂 笔记 对局 结算 结局 制作人员'.split()
def label(values,index):
    return values[int(index)] if 0<=index<len(values) and int(index)==index else '未知'
def parse(data):
    version,windows='?',[]
    for line in data.splitlines():
        m=re.search(r'\bPGST Vita (\d+\.\d+\.\d+)',line)
        if m:version=m[1]
        if 'Perf cap=' not in line:continue
        row={k:float(v) for k,v in re.findall(r'(\w+)=(-?\d+(?:\.\d+)?)(?=\s|$)',line)}
        if not all(k in row for k in ('cap','frames','fps','p95_ms','max_ms','late','skips','gpuMHz')):continue
        if row['cap'] not in (30,60) or row['frames']<2 or not (0<row['fps']<10000):continue
        if not all(math.isfinite(x) for x in row.values()):continue
        row['n']=row['frames']-int(version=='0.9.15')
        if any(v<0 for k,v in row.items() if k!='gpuMHz'):continue
        if row['late']>row['n'] or row['p95_ms']>200:continue
        if not all(row[k].is_integer() for k in ('frames','late','skips','p95_ms','gpuMHz')):continue
        windows.append(row)
    return version,windows
def selection_stats(records):
    # A missing or truncated group does not invalidate the global window.
    def complete(r,keys):
        for key in keys:
            try:
                n,fps,late,main,gfx=(r[key+suffix] for suffix in ('n','fps','late','main_ms','gfx_ms'))
            except KeyError:
                return False
            if not (n.is_integer() and late.is_integer() and late<=n and max(main,gfx)<1e7):return False
            if n and not 0<fps<10000:return False
            if not n and (fps or main or gfx):return False
        return all(sum(r[key+suffix] for key in keys)<=r[suffix] for suffix in ('n','late'))
    basic=('bottle_', 'hand_')
    valid=[r for r in records if complete(r,basic)]
    actions=[r for r in valid if complete(r,basic+('skill_',))]
    for key,label in (('bottle_','选酒'),('hand_','选牌'),('skill_','用牌')):
        selected=[r for r in (actions if key=='skill_' else valid) if r[key+'n']]
        if not selected:continue
        n=sum(r[key+'n'] for r in selected)
        seconds=sum(r[key+'n']/r[key+'fps'] for r in selected)
        slow=sum(r[key+'late'] for r in selected)
        main,gfx=(sum(r[key+'n']*r[key+name] for r in selected)/n for name in ('main_ms','gfx_ms'))
        coverage=''
        if all(key+'sync' in r and r[key+'sync'].is_integer() and r[key+'sync']<=r[key+'n'] for r in selected):
            sync=sum(r[key+'sync'] for r in selected)
            coverage=f'　特效同步 {sync:.0f} 帧'
            if all(key+'compact' in r and r[key+'compact'].is_integer() and r[key+'compact']<=r[key+'sync'] for r in selected):
                compact=sum(r[key+'compact'] for r in selected)
                coverage+=f'　其中二档 {compact:.0f} 帧'
        yield f"{label}　{n:.0f} 帧　平均 {n/seconds:.2f} FPS　超时 {slow:.0f} 帧　主线程其余 {main:.2f} 毫秒　渲染等待 {gfx:.2f} 毫秒{coverage}"

def summary(text):
    version,windows=parse(text)
    yield f'版本 {version}　完整统计区间 {len(windows)} 个'
    if not windows:yield '日志中没有可用的实时帧率记录。'
    for cap in (60,30):
        records=[w for w in windows if w['cap']==cap]
        if not records:continue
        total=sum(r['n'] for r in records)
        duration=sum(r['n']/r['fps'] for r in records)
        late=sum(r['late'] for r in records)
        slow=max(records,key=lambda r:r['max_ms'])
        yield f"{cap} FPS 档　约 {duration:.1f} 秒　平均 {total/duration:.2f} FPS　超过 {1500/cap:.0f} 毫秒 {late:.0f} 帧　最慢 {slow['max_ms']:.1f} 毫秒"
        yield from selection_stats(records)
        for quality,name in enumerate(('性能','均衡','原生','性能960')):
            selected=[r for r in records if r.get('quality')==quality and 0<r.get('sceneW',0)<=960 and 0<r.get('sceneH',0)<=544]
            if not selected:continue
            nf=sum(r['n'] for r in selected)
            avg=nf/sum(r['n']/r['fps'] for r in selected)
            dims='、'.join(sorted({f"{r['sceneW']:.0f}×{r['sceneH']:.0f}" for r in selected}))
            hits=sum(r['reused'] for r in selected if 0<=r.get('reused',-1)<=r['n'])
            yield f"{name}档　场景尺寸 {dims}　平均 {avg:.2f} FPS　背景复用 {hits:.0f} 帧"
        speeds=[r['gpuMHz'] for r in records if r['gpuMHz']>0]
        freq='未读到有效频率'
        if speeds:
            freq=f'{min(speeds):.0f} 至 {max(speeds):.0f} MHz' if min(speeds)!=max(speeds) else f'{min(speeds):.0f} MHz'
            if len(speeds)<len(records):freq+=f'（有效 {len(speeds)}/{len(records)} 次）'
        worst95=max(r['p95_ms'] for r in records)
        p95=f'{worst95:.0f} 毫秒' if worst95<200 else '超过 199 毫秒'
        yield f"最低区间均值 {min(r['fps'] for r in records):.2f} FPS　最高区间 P95 {p95}　GPU 采样频率 {freq}"
        if all(k in slow for k in ('slow_screen','slow_phase','slow_layer','slow_lens','slow_main_ms','slow_gfx_ms','slow_flip_ms')):
            s=slow['slow_screen'];phase=label(PHASES,slow['slow_phase']) if s==10 else '无'
            yield f"最慢帧　{label(SCENES,s)}　界面 {label(LAYERS,slow['slow_layer'])}　动作 {phase}　镜头 {label(LENSES,slow['slow_lens'])}"
            yield f"主线程其余 {slow['slow_main_ms']:.2f} 毫秒　渲染等待 {slow['slow_gfx_ms']:.2f} 毫秒　换帧等待 {slow['slow_flip_ms']:.2f} 毫秒"
    if windows:
        yield f"最后一段记录的累计跳过绘制次数 {windows[-1]['skips']:.0f}"
        yield '仅统计已写入的完整区间。等待时间来自主线程，包含帧率限制以外的调度影响。'
    for line in text.splitlines():
        if 'GXM error ' in line or 'GXM skipped ' in line:yield line[:180]
if __name__=='__main__':
    if not sys.stdout.isatty():sys.stdout.reconfigure(encoding='utf-8')
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('log',type=Path,help='Path to run.log or run-prev.log')
    f=cli.parse_args().log
    try:
        if f.stat().st_size>8*1024*1024:raise ValueError('Run log exceeds 8 MiB')
        for line in summary(f.read_text(encoding='utf-8-sig',errors='replace')):print(line)
    except (OSError,ValueError) as err:cli.error(str(err))
