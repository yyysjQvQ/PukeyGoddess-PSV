"""Build the portable Chinese visual comparison from actual screenshots and QA tables."""
import base64,csv,hashlib,html,re,struct,collections
from pathlib import Path
from html.parser import HTMLParser
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'dist'/'画面与素材核对.html'
QA=ROOT/'docs/qa'
CAP=ROOT/'docs/screens'
STYLE="""
:root{color-scheme:dark;--bg:#160e19;--card:#211521;--pink:#ff87a6;--jade:#76ebc3;--text:#fff3e4;--dim:#d7c7d0;--edge:#533549}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.76 "Microsoft YaHei UI","PingFang SC","Noto Sans CJK SC",sans-serif}
main{width:min(1300px,93%);margin:auto}header{padding:42px 0 30px;border-bottom:1px solid var(--edge)}
header b,.step{font:700 13px/1.8 ui-monospace,Consolas,monospace;color:var(--pink);letter-spacing:.13em}
h1,h2,h3,p{margin:0}h1{font-size:clamp(34px,4.5vw,58px);letter-spacing:.04em;line-height:1.35;margin:.21em 0}
h2{font-size:clamp(24px,3vw,34px);line-height:1.45;margin:7px 0 12px}h3{font-size:19px;color:var(--text);margin-top:22px}
p{max-width:62em;color:var(--dim);margin:.4em 0 .9em}strong{color:var(--text)}em{color:var(--jade);font-style:normal}
a{color:var(--jade);text-underline-offset:.25em}a:focus-visible,summary:focus-visible{outline:2px solid var(--jade);outline-offset:3px}
nav{display:flex;flex-wrap:wrap;gap:8px 26px;margin-top:24px}nav a{text-decoration:none;border-bottom:1px solid var(--jade)}
section{padding:35px 0;border-bottom:1px solid var(--edge);scroll-margin-top:12px}
.twin{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:18px;margin:18px 0}
figure{margin:0;border:1px solid var(--edge);overflow:hidden;background:var(--card);border-radius:8px}
img{display:block;width:100%;height:auto}figcaption{padding:13px 15px;color:var(--dim);font-size:15px}
figcaption b{display:block;color:var(--text);font-size:16px;margin-bottom:3px}figcaption i{font:700 12px/1.5 ui-monospace,Consolas,monospace;color:var(--jade);padding-right:10px}
figcaption .old{color:var(--pink)}.stats{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:16px;margin:24px 0}
.stats div{border-top:2px solid var(--pink);background:var(--card);padding:17px}
.stats strong{display:block;color:var(--pink);font:700 clamp(24px,3vw,35px)/1.3 ui-monospace,Consolas,monospace}
kbd{font:700 .94em ui-monospace,Consolas,monospace;color:var(--text);white-space:nowrap;display:inline-block;padding:0 6px;border-radius:4px;border:1px solid #845670;background:#301c2c;min-width:2em;text-align:center}
ul{padding-left:1.35em;color:var(--dim)}li+li{margin-top:7px}li::marker{color:var(--pink)}
details{margin-top:16px;border:1px solid var(--edge);padding:13px 19px;background:var(--card);border-radius:7px}
details[open] summary{margin-bottom:13px}summary{cursor:pointer;color:var(--jade);font-weight:bold}
.scroller{overflow-x:auto}table{border-collapse:collapse;min-width:510px;width:100%;font-size:15px;color:var(--dim);font-variant-numeric:tabular-nums}
th,td{text-align:left;padding:9px 10px 9px 0;border-bottom:1px solid var(--edge)}th{color:var(--text)}td:last-child{padding-right:0}
code{font:normal .93em/1.6 ui-monospace,Consolas,monospace;overflow-wrap:anywhere}
.detail{max-width:962px;margin:18px 0 30px}
.detail input{width:18px;height:18px;margin:0 10px 0 0;vertical-align:middle;accent-color:var(--jade);cursor:pointer}
.detail label{display:inline-block;padding:8px 0;cursor:pointer;font-weight:700;color:var(--jade)}
.detail input:focus-visible+label{outline:2px solid var(--jade);outline-offset:3px}
.detail .twin{display:block;margin:8px 0}.detail figure{border-radius:0 0 8px 8px}
@media screen{.detail input:not(:checked)~.twin figure:first-child,.detail input:checked~.twin figure:last-child{display:none}}
@media print{.detail input,.detail label{display:none}}
footer{padding:30px 0 44px}footer p{font-size:14px}
@media(max-width:780px){.twin,.stats{grid-template-columns:1fr;gap:12px}main{width:91%}body{font-size:15px}header{padding-top:27px}section{padding:25px 0}details{padding:11px 12px}nav{gap:9px 18px}.stats div{padding:12px}.stats strong{display:inline;padding-right:10px;font-size:21px}}
@media print{body{--text:#1e1319;--dim:#251c24;--edge:#aaa;--pink:#9a194b;--jade:#0a6149;--card:white;--bg:white;font-size:11pt}nav{display:none}figure,.twin,.stats,details{break-inside:avoid}header,section,footer{padding:12px 0}kbd{background:white}h2,h3{break-after:avoid}}
"""
def read(name):
 with (QA/(name+'.csv')).open(encoding='utf-8-sig',newline='') as f:return list(csv.DictReader(f))

def pic(name,title,line,label='0.9.31'):
 raw=(CAP/(name+'.png')).read_bytes()
 assert raw[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',raw[16:24])==(960,544)
 uri=base64.b64encode(raw).decode('ascii')
 style='old' if label!='0.9.31' else 'now'
 return f'<figure><img alt="{html.escape(title)}" width="960" height="544" loading="lazy" src="data:image/png;base64,{uri}"><figcaption><b><i class="{style}">{label}</i>{title}</b>{line}</figcaption></figure>'
def pair(*cases):return '<div class="twin">'+''.join(pic(*c) for c in cases)+'</div>'
def compare(name,control,title,before,after):
 return (f'<div class="detail"><input type="checkbox" id="{control}"><label for="{control}">对照 0.9.28 · {title}</label>'+
         pair(('v0928/'+name,title,before,'0.9.28'),(name,title,after))+'</div>')
def tab(headers,rows):
 return '<div class="scroller"><table><thead><tr>'+''.join(f'<th scope="col">{html.escape(str(x))}</th>'for x in headers)+'</tr></thead><tbody>'+''.join('<tr>'+''.join(f'<td>{html.escape(str(x))}</td>' for x in row)+'</tr>' for row in rows)+'</tbody></table></div>'
def page(draws=None):
 plates=read('original-colour')
 if draws is None:draws=read('draw-audit')
 src=read('texture-source')
 count=collections.Counter(row['bank'] for row in draws if row['tests with draw calls'])
 totals=collections.Counter(row['bank'] for row in draws)
 assert dict(totals)=={'art':900,'materials':152,'movie':85} and len(draws)==1137
 assert dict(count)=={'art':852,'materials':152,'movie':83},count
 drawn={row['entry'] for row in draws if row['tests with draw calls']}
 assert 'stand1' in drawn and not drawn.intersection({'standHalf','standFar'})
 assert len(src)==1037 and sum(r['relation']=='mapped' for r in src)==1008
 assert len(plates)==51
 ends=[r for r in plates if r['entry'].startswith('T_ENDING_')]
 assert len(ends)==11 and sum(int(r['max PC spread'])<=2 for r in ends)==8
 missing=sorted((r['entry'],r['bank']) for r in draws if not r['tests with draw calls'])
 grades=[]
 for r in ends:
  grades.append((r['entry'],r['source width']+' × '+r['source height'],r['max PC spread'],r['max Vita spread'],'近黑白' if int(r['max PC spread'])<=2 else '彩色'))

 p=['''<!doctype html><html lang="zh-Hans"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src data:; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'">
<title>酒鬼女神的酒诡 · 画面与素材核对</title><style>''',STYLE,'''</style></head>
<body><main id="top"><header><b>PUKEY GODDESS SHOT TRICK　/　PS VITA　0.9.31</b>
<h1>画面与素材核对</h1>
<p>绿色标签为掌机移植工程 0.9.31 桌面测试程序的 960 × 544 输出，粉色标签为旧版或修正前的画面。部分截图使用按录屏设置的对局状态，以便核对动作和数字。下方附 Steam 版原图的颜色和转换记录。</p>
<nav aria-label="页面导航"><a href="#colour">人物与原画颜色</a><a href="#walk">移动探索</a><a href="#battle">选酒和手牌</a><a href="#assets">素材去向</a></nav></header>
''']
 p.append('''<section id="colour"><span class="step">01　/　人物与颜色</span>
<h2>梵的近景细节</h2>
<p>勾选下方选项，在同一个位置切换两种采样精度。两张图使用同一帧、光照和纯色测试背景。留意眼睫毛、刘海边线、领结上的十字和发梢轮廓。页面够宽时按 960 × 544 原尺寸显示。</p>
<div class="detail"><input type="checkbox" id="old-detail"><label for="old-detail">对照 0.9.27 的动画素材</label>''')
 p.append(pair(('v0927/detail-smile','微笑 · 旧采样','同一渲染测试读取旧版素材，取样画面为 768 × 432。','0.9.27'),('detail-smile','微笑 · 新采样','对白和结算近景优先提高采样精度。这段动画使用 1152 × 648，掌机显示分辨率保持不变。')))
 p.append('''</div>
<h2>嘴部颜色和后期场景</h2>
<p>这两张图在相同的脸部动作上叠加同一个口型，放大显示。以前嘴唇周围那块肤色偏暗。现在嘴部和脸使用相同的光照，保留原始透明度与嘴部线条。原素材仍在包里。</p>''')
 p.append(pair(('lip-02-2-0-0','直接叠加原始口型','注意嘴部周围与脸颊接缝处的颜色。','修正前'),('lip-02-2-0-1','按同一光照叠加','口型使用当前面部动画的实际帧号。说话中途停住动作时，嘴和脸仍能对齐。')))
 p.append('''<p>本版在 Vita3K 原生 1 倍下比较了 24 组口型，其中 14 组带有肤色底，另 10 组只有深色线条。14 组的肤色与相邻脸部之间，最大的通道差从 25 降至 3（满值 255）。测试中的 8,605 个纯黑像素没有改变。</p><p>在设置第一页，可把“画面特效”设为“关闭”“角色原色”或“舞台滤镜”。新建设置默认使用“舞台滤镜”。升级保留已有设置。第四阶段的梵在两种特效下都保留颜色。五种对局光照下的 70 个口型样本也单独做了核对，肤色中位值的最大单通道差为 5 / 255。</p>''')
 p.append(pair(('ref-final-portrait','第四阶段 · 选杯','开启舞台滤镜时，场景受紫色灯光影响，人物保留发色与肤色。'),('ref-final-table','第四阶段 · 手牌','从出牌视角核对桌面、酒杯和卡片。')))
 p.append('''<h3>为什么有些结局图还是黑白的</h3>
<p>11 张结局底图中有 8 张在本机原文件里就接近黑白。逐像素检查后，这 8 张图里每一个可见像素最亮和最暗的颜色通道相差都不超过 <em>2 / 255</em>。其余 3 张结局底图保留彩色。37 张剧情素材（含 1 张挥手动作序列图）和 3 张特别插画都有颜色。</p>
<p>将 PC 版原图按相同规则缩放之后，51 张图和安装包里的红、绿、蓝、透明度数据逐字节相同。标题按 <kbd>△</kbd>，在解锁的结局上按 <kbd>□</kbd> 看图，再按左右键翻阅关联剧情图。</p>
<details><summary>查看 11 张结局图的颜色数值</summary><p>差值取整张图所有可见像素中，红绿蓝最大值减最小值的最大差。0 表示完全等值，255 为理论最大值。缩小图片时细节会被相邻像素平均。</p>''')
 p.append(tab(('原图编号','PC 尺寸','原图最大差值','掌机最大差值','原图'),grades))
 p.append('''</details><details><summary>查看后期剧情画面（含剧透）</summary>''')
 p.append(pair(('ref-meet-movie','序章 · 干杯之后','对照实况将预渲染片段改回 660 × 300 的画框。'),('ref-meet-illust','序章 · 进入插画','片段结束后切回剧情插画的构图。')))
 p.append(pair(('ref-first-win','首次胜利 · 说话','梵的前后两层动作重新对齐。头发和衣料按实况分别检查了颜色。'),('ref-first-lean','首次胜利 · 俯身','留意手臂和上身在柜台前的位置。')))
 p.append(pair(('ref-first-dust','首次胜利 · 光点','梵淡出时出现光点。掌机上的光点数量和轨迹经过简化。'),('ref-first-return','首次胜利 · 回到对白','梵重新出现。最后一句结束后稍作停留，再切换到经验结算。')))
 p.append(pair(('prologue-decline','拒绝对局时的第一句','注意梵的头顶和右侧的酒架。'),('prologue-rest','插画停稳后','按原版的十秒移动过程调整插画。对白单独留在上方。')))
 p.append(pair(('room-bed','进入后门','原版的黑色留白保留在插画四周。'),('room-chain','门后的锁链','此处按剧情指令放大插画，并将中心向右下移动。')))
 p.append(pair(('soul-arrival','灵魂提示','按 ○、× 或轻触 OK 继续。快进和自动不会关闭这个窗口。'),('door-letter','展开纸团后','按剧情里指定的位置显示纸条，文字移到插画下方。')))
 p.append(pair(('ice-corridor','走廊里的灵魂','恢复走廊画面上的灵魂动画和对白。'),('postcredits','片尾之后的彩色插画','恢复对应路线片尾之后的对白和全屏插画。')))
 p.append('</details></section>')

 p.append('''<section id="walk"><span class="step">02　/　探索</span><h2>从入口走到吧台</h2>
<p>看完开场对白后就能自己走。要跳过开场，在推门时或开场对白时按 <kbd>START</kbd>，再在确认框按 <kbd>□</kbd>。如果选了“是”，会跳到首场对局，赢了之后仍可走动。</p>''')
 p.append(pair(('ref-launch-050','饮酒提示','原作的梵在右侧转动。提示结束后播放原本的片头。'),('ref-launch-146','主菜单','门厅与标题分开播放，左上显示掌机版号。')))
 p.append(pair(('ref-launch-200','纯饮 · 等级 7','当前 16 / 54，醉酒度上限 21。'),('ref-launch-264','加浓 · 等级 6','同样的 252 经验，改为 30 / 64，醉酒度上限 20。选择前后都是 216 枚硬币。')))
 p.append(pair(('ref-launch-315','推门时的字幕','按 ○ 可跳过完整播放，进门对白时可以按 START。'),('ref-launch-470','序章选择','选择“是”直达首战，按 □ 则略过对白，从酒吧入口起步。')))
 p.append(pair(('v091/locations','地点列表','旧版演示里打开了这个列表。它会遮住场景，容易错过自由移动的操作。','0.9.1'),('walk-entry','从入口出发','沿棋盘花纹地面走向灯下的凳子。需要快速靠近某个地点时再按 SELECT。')))
 p.append(pair(('ref-entry-wave','入口招手','梵的手从吧台后探出。原始 28 帧连续播放两遍。'),('ref-entry-free','语音结束后','招手停止，屏幕下方出现左摇杆提示。无需额外确认。')))
 p.append(pair(('ref-stool','直走到灯下','初次走到凳子附近会自动入座。'),('ref-rear','从吧台后面看过去','前面的梵和门边的手套都保留在三维场景中。')))
 p.append(pair(('ref-armor','查看盔甲','先用白点对准头盔或身体。可调查时轮廓会变成粉色。'),('ref-knight','灵魂和价格','火焰沿用原来的方向和位置。硬币余额 64，喝下这颗灵魂需 50。')))
 p.append(pair(('walk-fam','找到梵','再次来吧台时，右摇杆转头，白点对准梵，出现名字后按 ○。'),('walk-soul','胜利之后','看看吧台上的灵魂和墙上的镜子。黑兔子有 8 个可能的位置。')))
 p.append(pair(('walk-bath','回到洗手间','还有蜡烛时，普通落败会回到这里。可以调查镜子，也能走到门前按 ○。'),('walk-stairs','自己上楼','沿蓝色台阶走到顶，对准门按 ○。在洗手间按 × 也能播放原版的上楼过场。')))
 p.append(pair(('ref-book-pile','找到书堆','把白点对准书脊，轮廓亮起后按 ○。沿吧台右侧绕进去也能走到这里。'),('ref-notes','翻看笔记','从书堆进入笔记页。读到的新内容用粉色 NEW 标出。用 L 和 R 切换收藏分类。')))
 p.append(pair(('ref-notes-extra','笔记 · 剧情补页','解锁额外记录后，点下方箭头翻页。也可以从第一页的最后一项按 →。'),('ref-bar','和梵说话','第三项会解释喝酒的效果。按 × 可回到自由探索。')))
 p.append('<h3>探索时看清新卡的效果</h3><p>下方三组可以原位切换。对比绿色正文、白色的醉酒度要求和左下角的方块键提示。战斗时的字号保持原样。</p>')
 p.append(compare('ref-soul','old-soul','喝下灵魂','原版移植画面上，两行绿色字的实际字高约为 11 至 12 像素。','先看绿色说明，再看右手价格。左手离开，右手喝下。图中这颗灵魂需要 50 枚硬币。'))
 p.append(compare('ref-trick-book','old-grid','领卡提示','卡片沿用原版的两排间距。','左下角的提示字放大。按 □ 查看各级效果和醉酒度要求。'))
 p.append(compare('ref-trick-detail','old-trick','领卡后的说明','旧版正文的可见字高约为 14 像素。','详情面板加宽，简中示例的正文实际字高为 19 像素。四个等级仍可在一屏内查看。'))
 p.append(pair(('soul-result','查看属性变化','喝下灵魂后，四行数值显示喝之前和喝之后的状态。方向键或触屏可选择下方图标。'),('soul-upgrade','解锁酒诡','新解锁的卡片在格子中标红。按 □ 查看等级、效果和使用要求。')))
 p.append('''<details><summary>查看获得钥匙和碎片的过程（含剧透）</summary>''')
 p.append(pair(('key-in-hand','手掌上的白银之钥','原版镜头向下转，完整播放手掌动画后会等你确认。'),('gold-in-hand','手掌上的黄金之钥','钥匙所在的位置按原来的屏幕坐标换算，按 ○ 后查看物品说明。')))
 p.append(pair(('fragment-pick','女神碎片','按 ○ 或点碎片拾取。自动对话不会跳过拾取。'),('fragment-get','物品说明','查看原版图片、名称和说明，按 ○ 或点 OK 后继续。')))
 p.append(pair(('walk-keys','原位查看道具','走近吧台两端，再次核对已经获得的钥匙和碎片。'),('walk-fragment','查看碎片','对准物品会出现操作提示。关闭说明后留在原地。')))
 p.append('</details>')
 p.append('''<p>以上画面来自不同的游戏进度。用模拟摇杆检查了入口、胜利后、洗手间楼梯和吧台后方的步行，共移动 35.41 米。另一组测试从多个起点走到 30 个目标，合计约 119.50 米。两组均未使用地点列表代替步行。</p></section>
<section id="battle"><span class="step">03　/　对局</span><h2>选酒、看牌和喝酒</h2>''')
 p.append(pair(('v091/bottles','旧版选酒','两侧的手较小，木牌以数字显示双方状态。','0.9.1'),('bottles','新版选酒','重新安排手的位置、瓶身大小和吧台视角。两边的液体和数字会跟随醉酒度变化。')))
 p.append(pair(('v091/hand','旧版手牌','卡片靠下，说明在左边。','0.9.1'),('hand','新版手牌','卡面按扇形排开，说明放在下方。醉酒度不足时，要求数字为红色，牌面也会变暗。按 ↓ 选对决，再按 ○。按 □ 也能直接选杯。')))
 p.append(pair(('bottle-info','按 ↓ 看瓶子','翻转木牌后可以左右切换，也可以点瓶子。再按 ○ 或 × 回到选酒。'),('inspect','按 ↑ 查看手牌','在选酒或选择梵诡时查看，不会消耗卡片。盲牌规则生效时会保留卡背。')))
 p.append(pair(('held-cup','举杯','手上的杯子和留在桌上的杯子分开绘制。'),('ref-drink','喝下酒','镜头短暂出现色差。手部使用原来的喝酒序列，最后一张空白帧结束后手会离开。')))
 p.append(pair(('ref-lift','更改酒瓶','旧酒架先完全升起，新的酒瓶才会落下。'),('ref-snap','确认本轮酒瓶','右手按原来的动作顺序打响指。选定这组 5、1、1 后可得到 10 枚硬币。')))
 p.append(pair(('ref-choice-squash','选中左侧酒杯','确认后先播放九帧杯子压低的动作。'),('ref-choice-lift','右手拿到杯子','杯子随右手一起升起，停在右侧。')))
 p.append(pair(('ref-sip-tail','喝下 5 点酒','短暂的色差和暖色随着喝酒动作逐渐淡出。'),('ref-weak-sip','喝下 1 点酒','低度数的这杯没有强烈的色差。前景杯子沿用原始颜色。')))
 p.append(pair(('ref-card','发出新牌','先出现酒杯，再翻成新的查验牌。'),('ref-cards','手牌归位','新牌移动到原牌旁边，两张牌一同停留。')))
 p.append(pair(('ref-mark','超出手牌上限','按 ○ 标记要弃掉的牌。达到数量后再确认，才会丢牌并结算。'),('ref-pause','出牌时暂停','按 START 查看菜单。醉酒度、剩余生命、手牌上限和生效中的梵诡会一起显示。')))
 p.append(pair(('ref-hand-enabled','查验 · 可以使用','达到醉酒度要求后，标题条变亮。下方保留说明和使用要求。'),('ref-hand-double','双杯双饮 · 两行说明','操作提示单独一行，两行文字在说明框内居中。')))
 p.append(pair(('ref-hand-tax','双杯双饮 · 诡计税','标题条右边会标出硬币和费用。底部的 26 表示使用这张牌需要的醉酒度。'),('ref-hand-passive','恶魔之肝 · 被动生效','被动牌的牌面和标题条会变暗，底部显示醉酒度要求 0。')))
 p.append(pair(('ref-win-count','胜利 · 金币入账','梵伏在桌边后，左边出现本局所得。这一局奖励 116 枚金币。'),('ref-win-dust','胜利 · 金币到账','原有 144 枚加上本局奖励，合计 260 枚。亮点从桌边升起。')))
 p.append(pair(('ref-recover-lean','第二阶段 · 向后仰','手搭在桌边时，背部和头发在桌子后面。'),('ref-recover-rest','第二阶段 · 向前伏','上半身伏低，手仍压在桌沿。')))
 p.append(pair(('ref-discard-ready','弃牌 · 右手','选足张数再按 ↓。这时按 ○ 确认，按 ↑ 回到手牌。'),('ref-discard-snap','弃牌 · 响指','确认后，右手开始打响指。已选卡片上仍有勾号。')))
 p.append(pair(('ref-discard-burn','弃牌 · 消失','烧牌用原游戏的噪声图。特效在掌机上做了简化。演出结束时才结算硬币。'),('ref-flip-bounce','天堂地狱 · 硬币回弹','结果图从上方落下，越过中心约 15 像素，再回到画面中央。')))
 p.append('''<h3>积分板如何变化</h3><p>同一局里，先累加梵的醉酒度，再计算你的。每一点都有自己的停顿，液柱也会随之变化。查看酒瓶时，原版三维木牌会沿同一方向转两次，每次转半圈。计分特写仍用原模型生成的正面图和羊头，旧背面图留在包内。下方的计分画面取自按 PC 录屏设置的三个回合。</p>''')
 p.append(pair(('ref-board-start','查看第三瓶酒','转动时能看到木框的厚度。板上的字会随着木牌变窄。'),('ref-board-edge','羊头一起转动','原版木牌和羊角共用 830 个顶点与 1,038 个三角面。')))
 p.append(pair(('ref-board-name','瓶子和酒名转向玩家','翻到背面后，原来的正面文字被木牌挡住。'),('ref-board-return','松开后再转半圈','木牌沿原先的方向继续转动，回到双方的分数。')))
 p.append(pair(('ref-count1','第一回合 · 先算梵的分数','左边的 1 表示梵喝了 1 点，右边还是 0。下排 9 和 20 是两边的上限。'),('ref-count3','第一回合 · 再算你的分数','你喝下的酒有 5 点。此时数字刚跳到 3，最终会停在 5。')))
 p.append(pair(('ref-eye2','第二回合 · 左眼亮起','第一回合点亮右眼。第二回合轮到左眼，刚亮起时会短暂放大。'),('ref-eye3','第三回合 · 中间的眼睛也亮起','留意木牌上方的第三只眼睛。')))
 p.append('<h3>双方喝的酒怎样影响表情</h3><p>选完最后一杯后，干杯、饮酒和双方计分会连续播完。前两回合玩家喝到 5 点，梵闭眼笑。第三回合双方各喝 1 点，她托着脸。下面保留两套画面供直接切换。</p>')
 p.append(compare('ref-judge3','old-sleeve','托腮近景','梵为 3 / 9，你为 11 / 20。原图先缩小再放大。','沿用同一对前后层和原动作节奏。眼睛、刘海与手指的轮廓现在按屏幕大小保留。'))
 p.append(pair(('ref-bored','第二阶段 · 各喝 1 点','按新录屏核对的回合。梵从 43 增至 44，你从 8 增至 9。'),('ref-bored-double','同一局面 · 双倍规则测试','保留同样的初始分数，加上双倍规则。双方各加 2 点，梵仍托着脸。')))
 p.append('''<h3>听选酒声和落杯声</h3><p>按下“接受”后，先是手势声。有硬币入账时，约 0.8 秒后响一次，接着托盘就位。两只杯子几乎同时落下，第三只晚约 0.4 秒。简化动作时只响一次落杯声。弃牌操作的点火声跟随火焰出现，快进也不会重响。</p>''')
 p.append('''<h3>看操作文字旁的按键</h3><p>按键图形跟在各自的操作旁边。左手高亮时，右手的 → 表示先向右选中。只有右手高亮后，才会看到接受所用的确认键。按 □ 会直接更改，可能扣除左手下方显示的硬币。</p>''')
 p.append(pair(('lang-00-main','性能和帧率','固定为性能优先 960 × 544。第一屏能切换 30 和 60 FPS 上限，并开关帧率显示。'),('lang-00-pad','自定义按键','选择操作，松开确定键，再按想用的新键。已占用的键会自动对调。')))
 p.append(pair(('language-picker','原版支持的 15 种语言','首次启动根据掌机的系统语言选择，以后使用已保存的选择。'),('lang-14-lines','泰语历史记录','文字跟随当前选择，语音仍用原版的音轨。')))
 p.append(pair(('lang-02-opening','日文片头','使用原版日文动画片段。'),('lang-03-opening','英文片头','简体、繁体中文选择中文片头，日语选择日文片头，其余语言使用英文片头。')))
 p.append(pair(('pad-rule-on','默认用 ○ 接受','□ 在「更改」旁，○ 在「接受」旁。木牌旁的 ↑ 可以查看手牌。'),('pad-rule-swap','互换后用 × 接受','在「设置」的「自定义按键」里将确定设为 ×，画面上「接受」旁的 ○ 变成 ×。')))
 p.append(pair(('pad-bottle-on','确认酒瓶','选中右手后，按「就是它了」旁的 ○ 确认。按酒架旁的 ↓ 可以翻看酒瓶。'),('ref-glass','选杯','看下方「选吧」旁的图形。按 ← → 选杯，再按 ○ 确认。右边「查看状态」旁有 △。')))
 p.append(pair(('ref-rule-offer','梵提出新规则','在这里按 ↑ 可看手牌。左手更改提案，右手接受。下次更改费用显示在左侧。'),('ref-rule-art','接受后播放梵诡动画','梵先对你的选择作出反应，然后播放原来的彩色分层动画。方形演出按方形显示。')))
 p.append('''<h3>提案、选择与发动</h3><p>首次提案时，第一行会从左侧逐字出现。按 ↑ 能查看手牌，按 × 返回。接受后，酒瓶、规则、卡牌各有一套动作和声音。双重梵诡使用六组组合原画。</p>''')
 p.append(pair(('ref-cut-writing','首次提案 · 正在说话','前七个字从第一行左端开始出现。'),('ref-cut-first','首次提案 · 说完整句','第二行在原文指定的位置换行，首行不会跑到中间。')))
 p.append(pair(('ref-cut-sudden','殊死一搏 · 酒瓶','手停在脸前，画面下方露出酒瓶。'),('ref-cut-fog','脑雾 · 卡牌','两根手指夹住红色的牌，光从手心亮起。')))
 p.append(pair(('ref-cut-tax','诡计税 · 规则','手指在眼睛前围成圈，露出紫色的光。'),('ref-cut-rule-rule','双倍与诡计税','同类组合也有自己的原画。留意左右两个紫色的眼睛。')))
 p.append(pair(('ref-cut-bottle-card','殊死一搏与混沌诡计','两幅原画一起展开，左边酒瓶，右边卡牌。'),('ref-cut-rule-bottle','终杯宣告与末日决战','左边酒瓶，右边规则。左右顺序以组合原画为准。')))
 p.append(pair(('ref-cut-card-card','两张卡牌的组合','两条卡牌类规则同时生效时，播放原版的卡牌组合动作。'),('ref-cut-movie','炼狱七宗罪 · 原素材的黑白分镜','原版文件中的这段分镜就是黑白的。此处依据未标类型的提案和演出脚本推断，现有录像没有拍到这个分支。')))
 p.append(pair(('fragment-bonus','超醉奖励','木牌倾斜时的 134 为三位数，液柱和贴纸都跟随木牌。硬币最多 999。'),('level-count','战后经验','累加时逐级显示变化，按 ○ 跳过动画会直接显示结算值。')))
 p.append(pair(('pause-souls','喝过的灵魂','暂停时沿左下角图标逐个查阅。'),('pause-soul-read','灵魂说明','查看对应图案、名称和效果，再返回暂停菜单。')))
 p.append('''<h3>打出酒诡</h3><p>以下几组是同一技能的不同阶段。出现“返回”时可以取消，这时会保留卡片和费用。选择“跳过”则会执行这张牌。</p>''')
 p.append(pair(('ref-skill','查验 · 打开打火机','先选择酒杯，再播放打火机动作。背景保留暗角，女神、计分板、双手和按钮保持清楚。'),('ref-fire','查验 · 点燃目标杯','蓝色火焰升起后散开，杯子上方显示查验结果。')))
 p.append(pair(('ref-smash-arm','碎杯破局 · 举锤','先指定目标酒杯。右下角仍可返回或跳过。'),('ref-smash-hit','碎杯破局 · 敲碎','在目标位置播放破碎动作，只扣一次费用。接下来由梵选择酒杯。')))
 p.append(pair(('ref-flip-water','天堂地狱 · 停下硬币','出手动作之后按 ○ 停下硬币。白骷髅对应水，红恶魔对应地狱生命之水。'),('ref-flip-smoke','天堂地狱 · 换酒','烟雾只在选中的左杯出现。原来的酒换成水，度数变为 −3。')))
 p.append(pair(('ref-thunder','恶魔的祝福 · 落雷','闪电命中所选酒杯，度数随后改变。'),('ref-thunder-cleared','恶魔的祝福 · 特效消散','这一杯原来的度数为 9，变成 18。')))
 p.append('</section>')

 p.append('''<section id="assets"><span class="step">04　/　素材</span><h2>哪些带进了游戏，哪些没有单独显示</h2>
<p>与 0.9.27 相比，<strong>85 段动画的时长和停帧位置全部保留。36 段女神动画提高了取样分辨率。人物和手部共 66 段动画清理了深色轮廓上的绿幕残色，其余 19 段内容逐字节不变。</strong>对白、常用表情和结算近景优先增加细节，场景继续使用性能优先 960 × 544，使用卡片时不降低输出分辨率。游戏保留全部 891 条音轨和 709 个口型文件。对照原始输入逐项重转音视频，结果与打包的动画和音轨逐字节相符。三维场景仍使用按掌机性能简化的模型。</p>
<div class="stats"><div><strong>900</strong>项图像资源</div><div><strong>85</strong>段预渲染片段，共 8,500 帧</div><div><strong>891</strong>项音乐、音效与语音</div></div>
<p>素材包还保留了 2 项远景图像、7 项合成暗角、4 项地面材质和 2 个原版片头。洗杯的酒液和反光都从原杯身贴图渲染，素材库没有被重新着色。651 个图像条目直接核对了缩放、裁切或分帧后的像素，余下 249 个检查了分层、光照、动画位置等转换结果。</p>
<h3>实际绘制记录</h3>
<p>在电脑测试版中记录了 15 组测试的绘制调用。预加载和只打开文件都不计入。测试包含指定进度和指定动作，因此这些数字仅说明测试碰到的内容。部分已绘制的图层也可能被前景挡住。</p>''')
 kinds={'art':'图像','movie':'预渲染片段','materials':'场景材质'}
 p.append(tab(('种类','安装包内','记录到绘制','没有记录到单独绘制'),[(kinds[k],totals[k],count[k],totals[k]-count[k]) for k in kinds]))
 p.append(f'''<details><summary>查看这 {len(missing)} 个条目的名字和用途</summary>
<ul><li>结算托腮的 20 张原版前后层都还在。固定镜头使用 10 张按屏幕位置合成的底图和局部图，移动镜头仍会取用前后层。此次有 18 张原图没有单独绘制，10 张合成图与 2 张对应暗角都有实际绘制记录。</li>
<li>探索时，远近三个位置都使用同一张清晰的站姿图 stand1。旧版的两张低分辨率远景图 standHalf 和 standFar 仍保留在素材包里。</li>
<li>挥手序列图拆成 28 帧播放。桌垫、木牌与挂架的部分贴图已用于场景和投影。烧牌噪声图供程序计算消失效果。</li>
<li>悬挂的酒瓶和洗杯时的数字用原版数组贴图，看清度数后的酒杯和结算瓶使用原版控件的独立数字。计分板使用原版 Amarante 字体。测试中未出现的几种数字、备用按钮、手势横条、钥匙草图和旧对话框仍在包内。</li>
<li>测试里没有看到单独的闭眼片段。普通眨眼和闭眼是不同的文件。洗杯阶段的原版蓝图调用待机动作，因此保留洗杯专用文件，但这一阶段不使用它。</li>
<li>酒瓶、规则、卡牌和组合使用原有的彩色分层帧。“炼狱七宗罪”没有标注这三类中的任何一类，暂按本机演出脚本播放原有的黑白分镜。这一分支还没有对应的实况可供核实。</li></ul>''')
 p.append(tab(('类别','条目名称'),[(kinds[k],name) for name,k in missing]))
 p.append('''</details><details><summary>查看未单独转换的 29 个 PC 贴图文件</summary>
<p>按文件路径扫描本机已提取资源中带有像素格式信息的贴图，识别到 1,037 个包。其中 1,008 个能追溯到转换记录，包括分层、材质输入与调色表。两组同名的分隔线和对话框逐一解码后，组内像素相同，可以共用贴图。下列 29 个没有单独转换。PS Vita 上的灯光和着色效果保留了简化处理。</p>''')
 kinds={'fallback texture':'默认占位材质','parent material, scene uses 6-10':'母材质中的蘑菇贴图，场景使用另一组','detail map omitted':'简化的细节法线','identity transform':'原色直通表','UE stylized renderer resource':'虚幻渲染器辅助资源','UE material or effect input':'虚幻材质与特效辅助图'}
 p.append(tab(('贴图名','类别'),[(row['name'],kinds[row['relation']])for row in src if row['relation']!='mapped']))
 p.append('''</details></section><footer><a href="#top">回到顶部</a>
<p>本页可离线查看。画面为掌机移植版测试输出，场景光照、动画时序和部分分支仍可能与 PC 版有差异。Vita3K 的表现不能代替实体 PS Vita 的测试。游戏与原作素材归各自权利人所有。</p></footer></main></body></html>''')
 return '\n'.join(p)
class Check(HTMLParser):
 def __init__(self):
  super().__init__();self.ids=set();self.links=set();self.pictures=[];self.stack=[]
 def handle_starttag(self,k,attrs):
  d=dict(attrs)
  assert k not in ('script','iframe','object','link')
  if 'id' in d:assert d['id'] not in self.ids;self.ids.add(d['id'])
  if k=='label':
   assert d['for'] in ('old-detail','old-sleeve','old-trick','old-grid','old-soul');self.links.add(d['for'])
  if 'href' in d:
   assert d['href'][0]=='#';self.links.add(d['href'][1:])
  if 'src' in d:
   assert k=='img' and d['alt'] and d['src'].startswith('data:image/png;base64,')
   self.pictures.append(hashlib.sha256(base64.b64decode(d['src'].split(',',1)[1],validate=True)).digest())
  if k not in ('img','meta','input'):self.stack.append(k)
 def handle_endtag(self,k):
  assert k==self.stack.pop(),k
def main():
 draws=read('draw-audit')
 missing_count=sum(not r['tests with draw calls'] for r in draws)
 data=page(draws)
 check=Check();check.feed(data);check.close()
 assert not check.stack and check.ids==check.links and len(check.ids)==10 and {'old-detail','old-sleeve','old-trick','old-grid','old-soul'}<=check.ids
 assert len(set(check.pictures))==len(check.pictures)==2*data.count('class="twin"') and len(check.pictures)>=44
 known={hashlib.sha256(p.read_bytes()).digest()for p in CAP.rglob('*.png')}
 for value in check.pictures:
  assert value in known
 OUT.parent.mkdir(exist_ok=True)
 OUT.write_text(data,encoding='utf-8')
 print(f'Verified offline guide. {len(check.pictures)} unique exact PNG captures, 5 local anchors, 11 source plates, {missing_count} unobserved draw records, 29 unconverted texture paths.')
if __name__=='__main__':main()
