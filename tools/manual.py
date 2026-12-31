"""Assemble the offline, printable first-round guide from verified game frames."""
import base64, html, struct, re
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'dist' / 'PSV快速上手.html'
VERSION = re.search(r'appVersion\[\]="([0-9.]+)"', (ROOT / 'src/base.hpp').read_text('utf8'))[1]
SECTIONS = [
  ('title','开局','选择「新游戏」和「纯饮」','标题菜单中的新游戏、继续游戏与设置',[
    (371,321,'第一次进入','看完片头和开场对白，就能从入口自由走动。按 [○] 可推进对白，按住 [L] 可暂时隐藏文字。'),
    (606,356,'读取存档','选「继续游戏」接着玩。战斗中途退出会从本轮开始处继续，结算后读取会保留已经拿到的奖励。'),
    (370,389,'画面与速度','选「设置」可以改语言、按键和帧率。以下示例使用默认键位，按 [○] 确定，按 [×] 返回。')
  ]),
  ('lang-00-main','性能','在设置第一页查看分辨率和调整帧率','语言、自定义按键、分辨率与帧率在同一页',[
    (420,211,'固定 960×544','画质设置只显示「性能优先 960×544」。光标会跳过这一行，用卡时仍保持屏幕分辨率。'),
    (367,256,'选择帧率上限','先选 60 FPS。旧进度会保留已存上限。也可以按住实体 [R] 启动选 60 帧，按住实体 [L] 启动选 30 帧。'),
    (625,299,'查看运行速度','打开「显示帧率」，再按 [×] 保存并返回。上限为 60 时，实际帧率仍取决于场景和设备。')
  ]),
  ('lang-00-pad','改键','自定义按键，图形提示同步更新','十二个操作与实体按键的对应关系',[
    (359,119,'选中操作','在设置第一页打开「自定义按键」。用方向键或左摇杆选择操作，再用当前确定键进入录入。'),
    (693,220,'按一下新键','先松开确定键，再按一个实体键。被占用的按键会自动对调。触摸屏幕或等待九秒可取消。'),
    (286,438,'恢复默认','如果忘记改过的键位，直接点底部「恢复默认」。这个按钮只重置按键。退回设置再退出即可保存。')
  ]),
  ('language-picker','语言','首次启动自动选择，随时可以手动更换','十五种游戏语言按各自的名称排列',[
    (301,100,'首次选择','首次启动且没有已保存的设备偏好时，按掌机系统语言选择。没有对应选项时使用英语。升级会保留已选语言。'),
    (591,202,'即时切换','在设置第一行打开语言列表，用方向键选择后按确定，或者直接点选语言。'),
    (760,421,'保留进度','语言选择会单独保存，之后优先使用该选择。对话、菜单与按键说明一起更换。配音保留原版音轨。')
  ]),
  ('ref-launch-264','难度','先查看两档难度下的成长','左侧显示等级和属性，右侧选中了加浓',[
    (786,309,'切换难度','在右侧选「纯饮」或「加浓」。同一份总经验在不同难度下对应的等级不同，切换时不花硬币。'),
    (322,181,'核对属性','图中累计 252 经验，在「加浓」为 6 级、30 / 64，上限 20。切回「纯饮」为 7 级、16 / 54，上限 21。刚开始玩时会从 1 级起步。'),
    (326,430,'开始这一局','选好难度后将焦点移到「确定」，按 [○]，也可以直接点「确定」。不想开新进度时按 [×] 返回。')
  ]),
  ('ref-launch-470','序章','自己走到吧台，或直接入座','开门之后是否跳过场景的确认框',[
    (338,304,'直接开始对局','选「是」会跳过开场和进门这段路，赢下首战仍可自由探索。'),
    (620,352,'看完整开场','选「否」继续对白和过场，等梵向你招手。'),
    (280,405,'只跳过对白','按 [□] 会停在酒吧入口。已看过序章时会自动出现这个确认框，第一次也可在推门后按 [START] 调出。')
  ]),
  ('walk-entry','移动','从入口自己走到吧台','亮着灯的高脚凳在前方，右边是吧台',[
    (490,109,'跳对白，保留探索','推门时或开场对白时按 [START]，弹出确认框后按 [□]，即可从这里出发。选择「是」会直接进入对局。'),
    (455,417,'走到高脚凳前','用左摇杆朝灯下的凳子走。第一次走到凳子旁会自动入座。右摇杆或在前屏拖动可转头，[L] 和 [R] 每次转 45 度。'),
    (640,274,'再次交谈','以后回到吧台，把屏幕中央的白点对准梵。出现名字时按 [○] 交谈。也可按 [□] 直接靠近吧台。')
  ]),
  ('bottles','选酒','先看酒，再决定要不要换','三瓶酒的度数和右侧双方的醉酒度',[
    (370,153,'酒的度数','瓶口数字是酒的度数，洗杯后顺序会变。按 [□] 更换这组酒，通常每回合第一次免费。'),
    (758,236,'醉酒度','木牌左栏是梵，右栏是你。上数是当前值，下数是上限。达到上限就出局，双方都达到则重来。'),
    (749,444,'就是它了','按 [→] 选中右手，文字旁的箭头会换成确认键。按 [○] 接受后会获得硬币，然后开始洗杯。')
  ]),
  ('bottle-info','看酒','按 ↓ 翻转木牌，查看酒瓶','木牌翻到背面，显示当前酒的瓶身和名称',[
    (372,281,'看清是哪瓶酒','选酒时按 [↓]，或轻点任意一瓶酒。选中的酒瓶会稍微抬高。木牌转到背面，露出瓶身和酒名。'),
    (766,301,'依次看三瓶','用 [←] [→]、[L] [R] 或直接点另一瓶。酒瓶上方的数字代表度数。'),
    (782,422,'回到选酒','按 [×]、[○] 或再点同一瓶，木牌就会翻回正面。查看时不会换酒、扣硬币，也不会改变后面洗杯的结果。')
  ]),
  ('ref-inspect','看牌','选酒或改规则时按 ↑ 看手牌','当前手牌、卡面和下方说明',[
    (205,185,'先看再决定','在选酒或选择梵诡时，按 [↑] 或轻点「查看手牌」。牌面朝下的规则生效时，只会显示卡背。'),
    (334,373,'左右翻牌','按 [←] [→]、[L] [R] 或轻点另一张牌。下方会显示这张卡的效果和使用要求。'),
    (813,416,'回到原来的选择','按 [×] 返回。查看不会使用卡片、消耗硬币或改变酒瓶。回到选酒后，左上角的三横线可以打开暂停菜单。')
  ]),
  ('ref-hand','出牌','手牌暂时用不了，就按 □ 选杯','查验卡需要 1 点醉酒度，当前为 0，可直接选杯',[
    (410,485,'看出牌要求','「查验」需要 1 点醉酒度，图中你的醉酒度为 0。达到门槛后选中手牌，按 [○] 使用。'),
    (744,403,'切到选杯','按 [↓] 选「对决」，再按 [○]，也可按「对决」旁的 [□] 直接进入。需要换回手牌时，在能自由选杯的回合按 [↓]。'),
    (343,217,'查看酒杯','用「查验」可以看指定杯子的内容，梵会从剩下的酒杯里选。对局中按 [△] 查看状态。')
  ]),
  ('ref-glass','选杯','看「选吧」旁的按键选一杯','酒杯下方是方向键和确认键，查看状态旁是三角键',[
    (259,290,'选中酒杯','按 [←] [→] 移动，当前目标上方的问号会变色。'),
    (399,449,'确认喝下','按「选吧」旁的 [○]。把确定键换成 [×] 时，图形会跟着更换。在这个画面，触屏轻点一只杯子就会选定它。'),
    (754,311,'先看状态','按「查看状态」旁的 [△] 查看正在生效的规则，再按返回键回来。')
  ]),
  ('ref-skill','查验','打火机动画里还能返回','查验手里的打火机和画面右下角的两个按钮',[
    (375,339,'先选杯子','用「查验」时，按 [←] [→] 选择要看的杯子，按 [○] 确认。开始播放打火机动画。'),
    (827,402,'还可以改主意','在动画播放期间按 [×]，或点「返回」，回到选杯。这次操作不会扣牌和硬币。'),
    (685,382,'跳过动画','按 [○] 或点「跳过」后，蓝火会落在选中的酒杯上。亮出数字后，再决定喝哪一杯。')
  ]),
  ('ref-mark','弃牌','手牌超出上限时，先勾选再确认','选中的牌有勾号，右手显示弃牌张数',[
    (313,357,'选择要弃的牌','用 [←] [→] 选牌，按 [○] 标记。数量足够时，在已标记牌上再按 [○] 可确认弃牌。[×] 清除全部标记。'),
    (858,358,'核对张数','右手显示已选数量和必须弃掉的数量。数量不足时不能提交。'),
    (466,230,'确认弃牌','数量够时按 [□] 或点右手。若所选牌已打勾，「弃牌」旁还会显示 [○]，也可按该键确认。')
  ]),
  ('ref-judge','结算','两边的酒瓶告诉你这回合喝了什么','左下角是梵喝的酒，右下角是玩家喝的酒，右侧是双方目前的醉酒度',[
    (119,472,'左边是梵','揭晓酒杯后，画面左下角会列出梵喝掉的酒。这里她喝了一杯，度数是 1。选完最后一杯后会连续播放到双方计分结束，按住 [R] 或点屏幕也不会提前结算。'),
    (835,468,'右边是你','看看右下角。图中你喝到的是 5 度的酒。如果这一回合连喝两杯，这里就会出现两个酒瓶。'),
    (653,181,'看双方离上限还有多远','大数显示当前醉酒度，小数显示上限。图中梵是 1 / 9，你是 5 / 20。每次结算会点亮一只眼睛。')
  ]),
  ('pad-rule-on','梵诡','三只眼睛点亮后，梵会提出新规则','左手显示更改费用，右手接受梵诡，下方说明规则',[
    (471,340,'看清规则','梵会先说明规则。一次可能有两条。点说明框的问号可以看帮助。'),
    (129,390,'选择更改','左手显示本次更改费用，可能比换酒贵得多。按 [□] 会直接花费所示硬币。'),
    (770,419,'接受并继续','按 [→] 选中右手，再按「接受」旁的 [○]。互换确认键后，这里会显示 [×]。')
  ]),
  ('fragment-bonus','奖励','超醉后看木牌和硬币','木牌倾斜，梵的数字为 134，左侧超醉奖励逐步加入余额',[
    (643,174,'读取三位数','木牌左边是梵的醉酒度和上限。超过上限时，酒瓶、液柱和数字随木牌一起倾斜。'),
    (120,197,'查看超醉奖励','看左边的奖励和硬币余额。余额最多 999，实际增加量会受上限影响。'),
    (512,348,'继续看演出','梵的反应会根据结果变化。等演出结束，按提示继续。要看完整动作，请把设置中的动作演出设为「完整」。')
  ]),
  ('level-count','成长','逐级查看经验和属性','经验条从当前等级逐点增长，下面列出属性',[
    (279,198,'累计经验','看经验条右侧的下一级要求。一次升多级时会逐级显示，满级为 20。'),
    (589,327,'查看加成','下方列出醉酒度上限、初始手牌、手牌上限和剩余蜡烛。'),
    (746,438,'快速完成','按 [○]、[START] 或点「跳过」直接完成计数。跳过动画也会保留已结算的奖励。')
  ]),
  ('walk-soul','探索','赢下第一场，调查发光的物件','带有蓝色轮廓的留声机',[
    (333,251,'调查灵魂','靠近带轮廓的物件，对准后按 [○] 调查。灵魂出现后先看效果和花费，再选「喝下」或「不要」。'),
    (199,336,'四处看看','留意凳子、角落和墙上的镜子。找到黑兔子可拿到硬币和笔记。按 [SELECT] 可选用地点列表，按 [×] 退出列表。'),
    (770,266,'开始下一场','回吧台与梵交谈，选「和梵一决胜负」。前两个阶段各胜三场后，看看镜子里有什么变化。')
  ]),
  ('soul-upgrade','灵魂','喝下灵魂后，查看刚解锁的效果','前三张普通酒诡升级，牌面左上方出现 NEW',[
    (202,167,'切换卡牌','无名之魂同时强化三张卡。用 [←] [→] 选牌，按 [□] 查看各级效果。'),
    (428,167,'查看解锁条件','刚解锁或升级的卡有「NEW」标记。详情页列出各级效果和醉酒度要求。按 [×] 收起详情。'),
    (610,479,'确认后继续探索','按 [○] 或点「OK」关闭结算。遇到钥匙和碎片时需要手动确认，即使开启自动对话也会等你。')
  ]),
  ('ref-trick-detail','卡片说明','领取酒诡后，按方块查看效果','天堂地狱的四级说明和醉酒度要求',[
    (580,95,'先读绿色说明','第一行写着卡名和等级。绿色字说明效果，例如「天堂地狱」会根据硬币的正反面改变选中杯里的酒。'),
    (145,136,'看使用条件','分隔线下面列出醉酒度要求。上下对照四个等级，问号表示还没解锁。'),
    (874,386,'退回领卡画面','按 [×] 或点「返回」收起详情，再按 [○] 确认。更改过按键时，以屏幕上的图标为准。')
  ]),
  ('walk-keys','道具','回到吧台查看拿到的物品','白银钥匙、黄金钥匙和女神碎片摆在吧台两侧',[
    (110,407,'白银钥匙','拿到钥匙后可以在吧台左侧重新查看。走近并把中央的白点对准它，按 [○]。'),
    (212,302,'黄金钥匙','钥匙会跟随视角移动。看完说明按 [×] 关闭，继续在原地探索。'),
    (868,331,'女神碎片','碎片在另一侧。剧情中碎片落到桌上时，用 [○] 或点按拾取。自动对白会等你完成这一步。')
  ]),
  ('ref-book-pile','笔记','绕到吧台后面翻阅笔记','左边的书堆出现轮廓，正前方是查看提示',[
    (702,195,'绕过吧台','从吧台正面朝右走，绕过尽头转到背面。墙和柱子会遮住目标，要走到能直接看见它的位置。'),
    (427,259,'调查书堆','看到轮廓时按 [○]。用方向键选笔记，再按 [○] 阅读。问号表示尚未解锁。有第二页时可点下方箭头翻页。[×] 返回。'),
    (223,410,'找黑兔子','每次找到黑兔子可得 50 枚硬币并补齐尚未取得的兔子笔记。部分其他条目需从画像或剧情取得。')
  ]),
  ('walk-stairs','楼梯','从洗手间走回酒吧','蓝色的楼梯通向酒吧，左墙挂着画',[
    (617,463,'推开下层的门','还有蜡烛时，普通落败会进入洗手间。调查镜子、灵魂或其他物品后，对准房门按 [○]，进入楼梯间。'),
    (269,230,'自己走上去','左摇杆往前，右摇杆环顾两侧。想走捷径，在洗手间按 [×] 可以看原版上楼过场。'),
    (564,292,'推开上层的门','到顶后对准门，看到「推门回到酒吧」时按 [○]。梵会接着说话，然后进入下一场。')
  ]),
  ('ref-pause','暂停','看数值、调设置，或回到标题','暂停菜单左边是玩家属性，右边是功能选项',[
    (210,227,'确认进度','对局按 [START] 暂停。左侧显示等级、醉酒度上限、剩余蜡烛和手牌数量。'),
    (624,209,'翻看酒诡','选择「酒诡」进入卡册，按 [○] 查看选中卡片的效果。按 [L] [R] 翻看其他分类。'),
    (665,330,'切换存档','回到标题后可以切换剧情和挑战。两种模式各自保留进度，重开前请读清覆盖提示。')
  ]),
  ('pause-souls','回看灵魂','核对喝下的灵魂和属性变化','暂停页左下角列出已喝灵魂，选中的灵魂用绿色边缘标识',[
    (104,379,'按获得顺序查看','进入暂停菜单后，左下角会列出这次喝下的灵魂，按 [←] [→] 切换。'),
    (281,407,'查看说明','也可以点按图标查看已喝下的灵魂。按 [×] 回到暂停菜单。'),
    (440,270,'看属性变化','左侧显示当前属性和加成。冷静消耗的醉酒度上限会带进后续对局。')
  ]),
  ('lang-00-awards','成就','查看 35 项本地成就','成就页示例，金色酒杯标出已取得的成就，右上角显示总进度',[
    (676,114,'打开成就页','标题页按 [SELECT] 或触摸「成就」。金杯表示已解锁，锁形图案表示尚未解锁。'),
    (262,228,'查看名称和说明','按方向键或轻触图标。下方会显示原版名称及说明。按 [L] / [R] 可切换到相邻的收藏页。'),
    (784,421,'跨模式保留','剧情和挑战共用成就。解锁时右上角短暂提示。即使中途退出需要重新对局，已保存的成就也会保留。')
  ]),
  ('colour-settings','原画','查看原图和调整画面特效','设置第一页的画面特效选项',[
    (355,389,'保留人物颜色','在「画面特效」一行按 [←] [→]。选择「角色原色」看原图配色，或选「舞台滤镜」看分阶段调色。两档都会保留第四阶段的梵的人物颜色。'),
    (608,435,'动作演出','想完整看开门、喝酒和胜负动画时选「完整」。阅读剧情时按住 [L] 可暂时隐藏文字。'),
    (407,155,'回看已解锁的图','回到标题界面按 [△]。在结局页选中已解锁的结局，按 [□] 看原画，再按左右键翻页。')
  ]),
]
STYLE="""
:root{color-scheme:dark;--ink:#fff5e7;--mute:#d4c3ce;--line:#473142;--accent:#fa749b;--mint:#66edc4;--ground:#150f19}
*{box-sizing:border-box}
body{margin:0;color:var(--ink);background:var(--ground);font:16px/1.65 "Microsoft YaHei UI","PingFang SC","Noto Sans CJK SC",sans-serif}
main{width:min(1200px,93%);margin:0 auto}
header{padding:42px 0 25px;border-bottom:1px solid var(--line);display:flex;align-items:end;justify-content:space-between;gap:26px;flex-wrap:wrap}
small,.step{font:600 13px/1.4 Consolas,monospace;letter-spacing:.14em;color:var(--accent)}
h1,h2{margin:0;font-weight:750;line-height:1.28;text-wrap:balance}
h1{font-size:clamp(28px,4vw,47px);margin-top:5px}
h1 span{display:inline-block;font-size:.54em;color:var(--accent);margin-left:.68em}
nav{display:flex;flex-wrap:wrap;gap:8px 18px;font-size:15px}
a{color:var(--mint);text-underline-offset:5px;text-decoration-thickness:1px}
a:focus-visible{outline:2px solid currentColor;outline-offset:3px}
.strip{display:flex;gap:8px 23px;flex-wrap:wrap;align-items:center;font-size:15px;color:var(--mute);margin:20px 0 0}
kbd{display:inline-block;vertical-align:1px;min-width:1.57em;padding:0 .27em;text-align:center;border-radius:4px;font:700 .93em/1.45 "Segoe UI Symbol","Microsoft YaHei",sans-serif;border:1px solid #81697b;background:#291e2b;color:var(--ink)}
section{padding:36px 0 38px;border-bottom:1px solid var(--line);scroll-margin-top:6px;break-inside:avoid}
h2{font-size:clamp(22px,2.4vw,29px);display:flex;gap:.65em;align-items:baseline;margin:0 0 21px}
.step{font-size:.77em;letter-spacing:.02em}
.layout{display:grid;grid-template-columns:1.57fr 1fr;gap:clamp(20px,3vw,42px);align-items:center}
figure{margin:0;position:relative;line-height:0;aspect-ratio:960 / 544}
img{width:100%;height:auto;outline:1px solid var(--line);display:block}
ul{list-style:none;padding:0;margin:0;display:grid;gap:15px}
li{padding-left:34px;position:relative}
b{font-size:17px}
p{margin:.14em 0 0;color:var(--mute)}
.marker{position:absolute;display:inline-grid;place-items:center;width:24px;height:24px;border-radius:100%;background:var(--mint);color:#110f13;font:800 15px/1 Arial,sans-serif;top:2px;left:0}
figure .marker{box-shadow:0 0 0 2px #170e1b,0 1px 5px 2px #000b;transform:translate(-50%,-50%);width:clamp(17px,2.3vw,26px);height:auto;aspect-ratio:1;font-size:clamp(11px,1.3vw,16px)}
footer{padding:24px 0 36px;color:var(--mute);font-size:14px}
footer a{float:right}code{color:var(--ink);font-family:Consolas,monospace;overflow-wrap:anywhere}
@media(max-width:980px){main{width:min(760px,92%)}.layout{grid-template-columns:1fr}header{padding-top:27px;gap:17px}li{padding-left:32px}figure .marker{width:clamp(16px,3.8vw,26px);font-size:clamp(11px,2.2vw,16px)}ul{gap:13px}}
@media(max-width:490px){body{font-size:15px}h1 span{margin-left:0;display:block;margin-top:8px}h2{font-size:20px}section{padding:27px 0}nav{gap:5px 14px}main{width:92%}.strip{font-size:14px;gap:7px 13px}b{font-size:16px}}
@page{size:A4 portrait;margin:13mm}
@media print{
 :root{color-scheme:light;--ink:#1b1020;--mute:#332535;--line:#aa9aa8;--accent:#96163e;--mint:#07543c;--ground:#fff}
 nav,footer a{display:none}header{display:block;padding:0 0 7pt}h1{font-size:21pt}small{font-size:9pt}
 body{font-size:10pt;line-height:1.45}main{width:100%}section{padding:15pt 0}
 #bottles,#ref-hand,#walk-stairs{break-before:page}h2{font-size:15pt;margin-bottom:10pt}
 .layout{display:block}.strip{font-size:10pt;margin-top:9pt}ul{gap:5pt}
 figure{width:65%;margin:auto auto 11pt}kbd{background:none}b{font-size:10pt}li{padding-left:20pt}
 .marker,figure .marker{width:15pt;height:15pt;font-size:10pt;border:1pt solid #000;background:white;color:black;box-shadow:none}
 li p{display:inline;margin-left:6pt}footer{font-size:9pt;padding:8pt 0}
}
"""
def inline(line):
 import re
 return re.sub(r'\[([^]]+)\]',r'<kbd>\1</kbd>',html.escape(line))
def page():
 parts=['''<!doctype html><html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src data:; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'">
<title>酒鬼女神的酒诡 · PS Vita 快速上手</title><style>''',STYLE,'''</style></head>
<body><main id="top"><header><div><small>PS VITA  /  ''', VERSION, '''</small><h1>酒鬼女神的酒诡<span>快速上手</span></h1></div><nav aria-label="章节">''']
 for i,(name,nav,*_) in enumerate(SECTIONS,1):
  parts.append(f'<a href="#{name}">{i:02d} {nav}</a>')
 parts.append('</nav></header><div class="strip">')
 for text in ['[○] 确定','[×] 返回','[START] 对局暂停','[△] 对白历史','[R] 加速可快进的对白与动作','设置里可自定义 12 键']:
  parts.append('<span>'+inline(text)+'</span>')
 parts.append('</div><p>启动声明会自动结束。显示半秒后按确认键（默认 <kbd>○</kbd>）、<kbd>START</kbd> 或轻触屏幕即可跳过。</p>')
 for i,(name,nav,title,alt,points) in enumerate(SECTIONS,1):
  raw=(ROOT/'docs/screens'/(name+'.png')).read_bytes()
  assert raw[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',raw[16:24])==(960,544)
  data=base64.b64encode(raw).decode('ascii')
  parts.append(f'<section id="{name}"><h2><span class="step">{i:02d}</span>{title}</h2><div class="layout"><figure><img alt="{alt}" width="960" height="544" src="data:image/png;base64,{data}">')
  for j,(x,y,_,_) in enumerate(points,1):
   parts.append(f'<span aria-hidden="true" class="marker" style="left:{100*x/960:.3f}%;top:{100*y/544:.3f}%">{j}</span>')
  parts.append('</figure><ul>')
  for j,(_,_,subject,body) in enumerate(points,1):
   parts.append(f'<li><span class="marker">{j}</span><b>{subject}</b><p>{inline(body)}</p></li>')
  parts.append('</ul></div></section>')
 parts.append('''<footer><a href="#top">回到顶部</a>
<p>标题画面按 <kbd>△</kbd> 打开收藏。在已解锁的结局上按 <kbd>□</kbd> 查看原图，按左右键翻阅该结局关联的剧情图。部分结局原图就是黑白的。</p>
<p>备份存档时，请退出游戏后复制整个 <code>ux0:/data/PGST00001/</code> 目录，包括两份主存档和可能存在的恢复副本。遇到读档提示请先备份，勿确认删除存档。</p>
<p>画面来自 0.9.31 电脑版测试程序的 960 × 544 输出，绿色编号为说明标记。原作素材归各自权利人所有。</p></footer></main></body></html>''')
 return '\n'.join(parts)
if __name__=='__main__':
 OUT.parent.mkdir(exist_ok=True)
 OUT.write_text(page(),encoding='utf-8')
 print('Offline guide ready,',OUT.stat().st_size,'bytes')
