"""Private side-by-side replay check. No source movie or personal capture enters a package."""
import argparse,base64,csv,hashlib,html,json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/pylib'))
import cv2,numpy as np
from PIL import Image
BASE=ROOT/'work/compare'
RAW=ROOT/'work/emulator/portable/fs/ux0/data/PGST00001'
PAIRS=[
 ["bottles",24,"初次出酒","同一组 5、5、1。底分 11，倍率 1.5，奖励 16。"],
 ["lift",29.5,"更改酒瓶","旧酒架完全升起，原来的三瓶酒离开画面。"],
 ["back",30,"重抽后查看酒瓶","改为 5、1、1。计分板转到背面，下一次更改需要 10 枚硬币。"],
 ["snap",31,"选定本轮酒瓶","右手按原始帧表打响指，出酒奖励随后入账。"],
 ["hand",35,"查看自己的手牌","醉酒度不够时，牌面变暗，说明下方的要求数字显示红色。"],
 ["peek",38,"查看桌面状态","三杯酒、左侧酒瓶和右侧计分板同时可见。"],
 ["glass",42,"选择酒杯","镜头靠近杯子，问号和桌面一起进入近景。"],
 ["hold",44,"拿起杯子","右手拿杯停留片刻，桌上还剩一杯。"],
 ["toast",46,"碰杯","两侧分别播放原素材的举杯动作。"],
 ["drink",47.5,"喝酒","短暂的色彩偏移覆盖舞台和积分板，前景手部保持清晰。"],
 ["closed",50,"咽下后停留","手部离开画面，梵仍然闭着眼。"],
 ["count1",52,"先计算梵的醉酒度","梵为 1，玩家为 0。左下方先出现梵喝下的酒。"],
 ["count3",52.5,"再逐点计算玩家的醉酒度","梵为 1，玩家从 0 数到 3。右侧液柱也随数字升高。"],
 ["judge",54,"第一轮结算","读数为 1 / 9 和 5 / 20，先亮右眼。"],
 ["card",55,"发牌","手牌从下方升起，中央的酒杯变成一张查验牌。"],
 ["cards",56,"两张手牌","新牌落到原有手牌旁，两张牌在雕花边框内停留。"],
 ["target",75,"选择查验对象","中间杯已经查过，右杯处于选中状态。"],
 ["skill",76.5,"打火机打开","第 26 帧。背景降低清晰度，只有动作和按钮保持清楚。"],
 ["lit",77,"打火机点燃","跳过和返回可以分别操作。"],
 ["fire",79,"蓝火升起","右杯的蓝火升起。杯子里的数字随后出现。"],
 ["ribbon",79.5,"火焰散开","按原始帧表展开环形火光，随后显示度数。"],
 ["judge2",93,"第二轮结算","双方累计为 2 和 10。羊头两侧的眼睛都亮起。"],
 ["judge3",116,"第三轮结算","双方累计为 3 和 11，梵换成托腮动作，中间的眼睛也亮起。"]
]
MOTION=[
 (555,"opening-board","开局","梵和桌上的计分板从暗处出现。等级和轮次还没显示。"),
 (564,"offer-in","酒架降下","等级和轮次从右边移入，酒架沿吊链落下。"),
 (568,"first-bounce","第三瓶酒第一次弹起","手指停在第三瓶上，酒瓶弹起，数字变红。"),
 (574,"offer-icon","第三瓶酒第二次弹起","酒瓶会弹两次。酒名和瓶子图案显示在木牌背后。"),
 (577,"bounce-end","瓶身回落","瓶身落回原位，度数继续单独摆动。"),
 (690,"offer-lamp","酒瓶上方的光","数字仍然清楚，灯光会照到梵的头发。"),
 (735,"inspect-card","看手里有什么牌","手牌升起，显示查验牌的说明。酒架留在后面。"),
 (758,"inspect-back","停在返回上","选中返回，手牌放低，说明收起。"),
 (825,"coin-help","硬币的用途","打开硬币说明，按 ○ 关闭，回到原先的三瓶酒。"),
 (939,"half-away","再看第三瓶酒","确认出酒后仍能短暂查看酒瓶。"),
 (940,"turn-side","计分板侧面","羊角随木牌一起往侧面转，能看见木牌的厚度。"),
 (942,"rack-confirm","选酒结束","酒瓶先离开，空架向上收起，木牌上仍是第三瓶酒。"),
 (945,"board-back","计分板翻回正面","酒架和木牌分别运动。"),
 (947,"turn-front","木牌正面","继续沿同一方向转动，回到双方的分数。"),
 (975,"turn-leave","两边的提示退场","洗杯期间，等级和轮次向右淡出，余额向左移出。"),
 (999,"duel-in","对决手势进场","卡牌正在升起，右侧已经可以看到手掌。"),
 (1027,"card-word","战斗字幕","说话时文字从整句话的起点逐个出现。"),
 (1080,"duel-rest","准备对决","按 △ 可以查看当前的酒瓶和计分板。"),
 (1230,"guide","选杯提示","桌子下沿出现选杯框。掌机版在「选吧」旁显示方向键和确认键，触屏轻点酒杯就会选定。"),
 (1350,"toast-start","碰杯起手","梵从左边拿起杯子，衣服下摆被吧台挡住。桌垫上的中间杯仍在原位。"),
 (1362,"toast-lift","举起酒杯","胳膊举到高处，另一只手仍在画面外。"),
 (1540,"left-arrival","左边的酒瓶先出现","先从左下方升起，随后才显示度数。"),
 (1561,"right-arrival","右边的酒瓶入场","轮到你喝下的酒。瓶子先上移，度数稍后淡入。"),
 (2391,"check-show","查验后","火焰散开，已经查过的酒杯露出数字。"),
 (874,"old-rack","抬起旧酒架","酒瓶先撤掉，空酒架向上收起。第一次更改免费，手上已显示下次的价格 10。"),
 (965,"shuffle-lights","洗杯前","从左到右是 1、5、1。梵仍睁着眼，杯底出现魔法阵。"),
 (984,"shuffle-switch","交换杯子","交错时杯子变黑，杯身和数字暂时合在一起。"),
 (1186,"snap-duel","选择对决","右手打响指，手牌和边框随即退出，镜头移向酒杯。"),
 (1265,"glass-press","按下左杯","先播放左杯被压低的几帧。红色问号仍留在左侧。"),
 (1275,"glass-up","左杯进入手中","右手和杯子一起上移。桌上还剩中间杯和右杯。"),
 (1306,"femme-choice","梵选右杯","右边的问号变红，杯身压低。你的手已经抬起。"),
 (1440,"sip-tail","喝下后的余光","杯沿降到画面下方，脸上还留有暖色。背景的色差和亮度逐渐恢复。"),
 (1640,"deal-glass","发牌前的酒杯","结算结束，原有手牌留在下方，新牌先以酒杯的形状出现。"),
 (1655,"deal-flip","新牌翻面","中间是刚发的查验牌，随后会落到手牌旁边。"),
 (1710,"rest-two","收牌后的停留","第一回合结束，手牌收起。梵和计分板仍在正面镜头里。"),
 (1770,"bonus-help","地狱之酒的说明","说明打开时仍能听到当前台词。底下的手和硬币会继续移到原位。"),
 (1815,"rack-two","第二回合出酒","第一次出酒为 5、5、1。此时有 226 枚硬币，可以免费更改一次。"),
 (1834,"read-two","再看酒瓶","木牌翻转，停在酒瓶名称和图案的一面。"),
 (1930,"change-two","又一次更改","选中左侧“更改”。这次不会扣硬币。"),
 (1950,"away-two","收起酒架","移去之前的酒瓶，空酒架在梵的头顶收起。"),
 (1995,"repeat-two","仍是原来的组合","这一次还是 5、5、1，下一次更改需要 10 枚硬币。"),
 (2040,"earn-two","奖励 16 枚","确认后余额从 226 增加到 242。"),
 (2085,"two-card-hand","两张查验牌","右边的牌抬起，手牌说明与视角同时进入画面。"),
 (2093,"card-exit","选择第一张查验牌","手掌和说明一起淡出，没用掉的牌退回桌下。白色鼠标盖住了牌面，保留明度读数并另比对彩色印刷的位置。"),
 (2118,"middle-choice","准备查验中间杯","「返回」旁显示返回键。此时仍然可以取消，确认后才会播放打火机动作。"),
 (2145,"skip-lighter","跳过第一次点火动作","第一次选择跳过打火机特写。确认后仍会播放蓝火和揭晓度数的动作。"),
 (2175,"first-fire","中间杯的蓝火","中间杯的问号正在变成数字，另外两杯还没查验。"),
 (2182,"first-ribbon","第一圈火光散开","蓝色火光向两边展开。中间杯是 1。"),
 (2205,"return-hand","回到剩下的一张牌","视角重新移向手牌，右手正在上抬。选择对决可以保留这张牌。"),
 (2215,"last-card","继续使用查验牌","醉酒度已经够了，查验牌恢复原色。焦点移回卡面，右侧对决按钮恢复黑色。"),
 (2219,"second-exit","收起第二张牌","说明和手掌正在淡出。回到酒杯后仍可取消这次操作。"),
 (2247,"last-target","右杯待查","中间杯已显示 1。第二次改选右侧酒杯。"),
 (2380,"flame-peak","第二次点燃","这次完整播放打火机特写，蓝火在右杯上方展开。"),
 (2430,"pick-two","选择未查的一杯","中间和右边的度数已知。此时选中左杯。"),
 (2490,"take-two","第二轮拿杯","拿起左杯后，中杯和右杯仍留在桌上。"),
 (2520,"middle-away","梵拿中间杯","只剩右边的 5 还没被拿走。"),
 (2565,"toast-two","第二次碰杯","双方举杯，右侧酒杯留在桌垫上。"),
 (2610,"sip-two","再喝一杯烈酒","第二次喝下 5。色差作用在后方，手部和杯底保持清晰。"),
 (2670,"reaction-two","梵的喝酒动作","梵还在喝酒，右边的 5 仍然可见。"),
 (2800,"settled-two","第二回合读数","双方分别累计 2 和 10。右边酒瓶上方是本回合喝下的 5。"),
 (2835,"double-deal","抽到双杯双饮","上一回合用光了手牌。新牌在正中翻过来。"),
 (2865,"rest-three","较早收起发牌画面","新牌出现后可以提前关闭。进入下一轮前短暂停在桌前。"),
 (2970,"rack-three","第三回合出酒","这回是 5、1、1。可以查看酒名和木牌背面。"),
 (3075,"hold-card","保留手牌","手里有一张双杯双饮，选中右手的对决。"),
 (3090,"snap-three","第三次选杯前的手势","右手正在打响指。手牌和边框随后离开。"),
 (3165,"take-three","第三轮拿起中间杯","玩家选中间杯，剩下的两杯中只有一杯是 5。"),
 (3300,"sip-three","这杯只有 1","这次玩家喝下 1，不触发前两轮的烈酒色差。"),
 (3420,"third-early","第三次结算开始","梵的醉酒度先增加。本轮玩家的 1 还没有入账。"),
 (3510,"third-deal","第三次发牌","之前保留的双杯双饮还在，新的查验牌在正中出现。"),
 (3540,"next-hand","下回合手牌","发完后有两张牌，双杯双饮和查验。")
]
MOTION.sort()
LAUNCH=[
 (46,"launch-046","警告页","右下角的梵使用原作待机动画，左侧为原版提示。"),
 (50,"launch-050","待机动作","梵向上移动并在转身时收窄。"),
 (54,"launch-054","动画转身","对照剪影变窄的瞬间和离开画面的方向。"),
 (88,"launch-088","片头","播放 Alliance Arts 标志，下方保留跳过按钮。"),
 (113,"launch-113","标题淡入","门厅影片与标题叠入，四周出现雕花边框。"),
 (118,"launch-118","标题停留","正中标题保持不动，背景灯光继续闪动。"),
 (124,"launch-124","主按钮出现","按钮由下向上依次滑入。掌机根据是否有存档决定起始焦点。"),
 (134,"launch-134","侧栏展开","左边的选项在主按钮之后逐项出现。"),
 (146,"launch-146","主菜单","旧存档存在时可继续游戏。左上角显示 PSV 测试版号。"),
 (174,"launch-174","覆盖确认","选择重新开始时先确认，两个选项上下排列。"),
 (200,"launch-200","纯饮","同一份进度显示等级 7，经验 16 / 54，醉酒度上限 21。"),
 (264,"launch-264","加浓","切换后显示等级 6，经验 30 / 64，醉酒度上限 20。两种预览保留 216 枚硬币。"),
 (284,"launch-284","确认难度","后台的门厅开始放大，标题和按钮依次退出。"),
 (293,"launch-293","标题退出","中央标题尚未消失，两侧的灯随开门镜头移出。"),
 (305,"launch-305","门牌","酒吧门牌出现在上方，开场语音和字幕同时开始。"),
 (315,"launch-315","推门","对照门牌、把手位置和字幕。"),
 (335,"launch-335","门缝打开","左侧门扇前移，门内逐渐变暗。"),
 (375,"launch-375","入场语音","画面转黑，字幕继续保留至语音结束。"),
 (470,"launch-470","序章选择","已看过序章时可以直接开局。PSV 另加了 □，只跳过对白并从酒吧入口开始探索。"),
 (536,"launch-536","首场对决","从同一份 252 经验的进度选择加浓，计分板上限为梵 9、玩家 20。"),
]
PROLOGUE=[
 ("entry-wave",43.25,"入口处招手","梵从吧台后伸手。可以对照凳子的高度、手势和地上的光圈。"),
 ("entry-free",45.90,"可以移动了","语音结束后收回手臂。按键提示改成 PS Vita 的左摇杆。实况里的玩家已经开始转头。"),
 ("stool",49.34,"向高脚凳走","第一次进入酒吧时一路向前，会在凳子附近自动入座。左右画面的行走路线和停留位置有少许差别。"),
 ("armor",445.80,"盔甲可以调查","头盔和手套的亮边来自模型轮廓。留意墙面亮度和背景的景深差异。"),
 ("knight",450.00,"查看盔甲里的灵魂","两边都持有 64 枚硬币，右手报价 50。火焰采用原来的八帧动画，截到的帧可能不同。"),
 ("rear",456.00,"绕到吧台后方","拒绝后可继续走动。经过门口时，梵在亮处，近处还有盔甲的手套。")
]
REGIONS={
 'launch-046':[["mascot",798,347,145,131],["notice title",134,111,316,61]],
 'launch-050':[["mascot",811,299,118,184]],
 'launch-054':[["mascot",810,302,119,189]],
 'launch-088':[["Alliance Arts",174,151,612,211],["skip",808,477,136,51]],
 'launch-113':[["title",273,91,407,195],["border",188,10,581,65]],
 'launch-118':[["door",100,78,184,235],["title",268,91,431,198]],
 'launch-124':[["continue",359,277,242,80],["title",268,91,431,198]],
 'launch-134':[["start",376,288,204,147],["social",63,238,172,140]],
 'launch-146':[["left options",59,234,167,241],["menu",376,288,204,147]],
 'launch-174':[["yes",336,262,286,129],["dialog",257,170,447,103]],
 'launch-200':[["profile",86,157,349,112],["regular",455,139,404,103],["coin",114,127,162,69]],
 'launch-264':[["profile",86,157,349,112],["strong",455,277,404,112],["confirm",328,383,280,86]],
 'launch-284':[["door",330,175,281,163],["window",56,145,206,123]],
 'launch-293':[["window",154,151,129,195],["title",264,106,407,151]],
 'launch-305':[["door logo",263,36,283,88],["door",492,78,117,344]],
 'launch-315':[["door logo",271,10,283,71],["opening",501,89,101,307]],
 'launch-335':[["hinge",508,43,196,401],["left door",146,62,254,296]],
 'launch-375':[["line",314,48,295,91]],
 'launch-470':[["skip",344,277,265,90],["dialog",299,161,361,114]],
 'launch-536':[["board",637,176,154,157],["eyes",374,147,200,101]],
 'rest-two':[("eyes",399,107,164,103),("femme",638,180,146,153)],
 'bonus-help':[("ok",360,343,236,48),("bonus",293,206,344,119)],
 'rack-two':[("balance",38,194,163,66),("deck",382,134,193,201),("line",371,27,222,39)],
 'read-two':[("card",644,204,139,112),("one",516,115,53,60)],
 'change-two':[("left",34,402,173,77),("table",683,201,87,107)],
 'away-two':[("idle",400,117,166,167),("next cost",73,421,101,65)],
 'repeat-two':[("deck",385,128,193,201),("price",52,397,125,81),("bonus",610,391,71,70)],
 'earn-two':[("balance",37,170,182,89),("cup",433,392,99,80)],
 'two-card-hand':[("right card",388,279,139,142),("detail",263,436,320,85),("glass",441,240,94,105)],
 'card-exit':[("palm",744,321,182,182),("card",416,306,96,98)],
 'middle-choice':[("return",743,412,130,54),("cup",440,391,76,88)],
 'skip-lighter':[("lighter",318,287,333,166)],
 'first-fire':[("glass",440,400,80,89)],
 'first-ribbon':[("glass",435,392,86,103)],
 'return-hand':[("check",338,327,138,183),("gesture",769,278,175,229)],
 'last-card':[("check",330,292,155,131),("detail",263,436,320,85)],
 'second-exit':[("cup",440,222,77,104),("palm",741,333,205,186)],
 'last-target':[("one",449,305,68,99),("return",743,412,130,54)],
 'flame-peak':[("one",445,286,67,112)],
 'pick-two':[("guide",310,455,342,58),("one",431,205,96,139),("five",577,233,97,195)],
 'take-two':[("remaining",553,363,113,119),("held",679,225,249,277)],
 'middle-away':[("held",675,221,238,279),("last",556,317,93,164)],
 'toast-two':[("arm",274,139,124,226),("glass",685,181,237,259)],
 'sip-two':[("rim",527,384,294,141)],
 'reaction-two':[("hand",334,182,190,126),("last",560,350,84,133)],
 'settled-two':[("slot",838,365,45,158),("board",394,77,293,366)],
 'double-deal':[("card",399,125,167,238)],
 'rest-three':[("board",633,138,144,211),("eyes",387,119,189,102)],
 'rack-three':[("wallet",39,199,147,59),("name",641,192,144,122)],
 'hold-card':[("retained",332,334,155,181),("duel",783,287,158,214)],
 'snap-three':[("snap",785,300,155,211)],
 'take-three':[("cup",304,393,123,136),("held",687,195,244,288)],
 'sip-three':[("rim",516,374,334,151),("score",658,191,156,135)],
 'third-early':[("face",31,82,315,229),("score",437,207,181,134)],
 'third-deal':[("new",406,139,152,229),("old",332,330,141,183)],
 'next-hand':[("first",282,317,122,202),("second",411,282,123,188)],
 'opening-board':[("skull",652,142,120,88),("face",388,102,181,173)],
 'offer-in':[("tier",706,105,213,50),("incoming",358,62,234,147)],
 'offer-icon':[("bottle",503,143,69,178),("name",641,192,144,122)],
 'offer-lamp':[("bottles",385,128,193,201),("board",636,173,149,160)],
 'inspect-card':[("card",342,274,136,157),("details",263,436,320,85),("back",719,392,148,74)],
 'inspect-back':[("back",697,414,175,63),("lower",340,360,104,161)],
 'coin-help':[("OK",369,342,229,50),("caption",364,178,230,38),("body",291,223,364,81)],
 'rack-confirm':[("face",401,99,159,148),("board",642,194,139,145),("rack",347,226,255,42)],
 'board-back':[("returning",634,150,166,200)],
 'turn-leave':[("heading",727,105,209,46),("balance",21,207,144,42)],
 'duel-in':[("duel",791,265,151,233),("middle glass",430,263,99,117)],
 'card-word':[("caption",384,97,96,32),("card",323,292,150,221)],
 'duel-rest':[("duel",772,254,175,266)],
 'guide':[("guide",310,454,342,55),("cup",284,327,93,85)],
 'left-arrival':[("cork L",70,452,70,72)],
 'right-arrival':[("cork R",827,403,71,107)],
 'judge':[("power L",76,290,50,53),("power R",835,290,50,53),("left",69,415,65,112),("right",834,381,56,145)],
 'judge2':[("power L",76,290,50,53),("power R",835,290,50,53)],
 'judge3':[("power L",76,290,50,53),("power R",835,290,50,53)],
 'check-show':[("power",576,300,72,97),("sign",452,295,58,102)],
 'first-bounce':[("bottle",503,143,69,178),("digit",513,111,59,61)],
 'bounce-end':[("lowest",510,170,61,155),("rest",390,174,113,139)],
 'half-away':[("oak",646,161,146,170)],
 'turn-side':[("oak",644,143,154,192)],
 'turn-front':[("oak",646,161,146,170)],
 'toast-start':[("tray",350,458,253,60),("fingers",308,350,115,95),("neck",393,226,164,101)],
 'toast-lift':[("tray",350,458,253,60),("toast",254,130,165,218)],
 'old-rack':[('face',398,130,162,165),('bonus',263,365,333,95)],
 'shuffle-lights':[('resting pose',398,128,168,173),('wine',352,324,251,154)],
 'shuffle-switch':[('resting pose',397,125,170,170),('black cup',426,321,103,114)],
 'snap-duel':[('card',365,333,128,192),('snap',785,300,155,211)],
 'glass-press':[('pressed left',264,361,135,97),('mark',283,202,105,124)],
 'glass-up':[('lift',661,288,270,239),('middle glass',438,324,87,129)],
 'femme-choice':[('right glass',541,355,85,110),('player hand',680,185,263,285)],
 'sip-tail':[('rim',504,437,299,90),('closed eyes',380,102,190,186)],
 'deal-glass':[('symbol',420,195,120,164),('first card',336,332,139,193)],
 'deal-flip':[('second card',403,146,153,214),('first card',332,302,128,222)],
 'entry-wave':[('stool',327,358,109,128),('hand',442,183,68,100)],
 'stool':[('seat',348,224,127,99)],
 'rear':[('star light',442,107,111,118)],
}
LABELS=['出酒','选择与举杯','计分与发牌','查验','后两次计分']
def category(i):
 return sum(i>=v for v in [4,11,16,21])
def readpng(data):
 result=cv2.imdecode(np.frombuffer(data,dtype=np.uint8),cv2.IMREAD_COLOR)
 assert result is not None and result.shape==(540,960,3)
 return result
def inline(data):
 return 'data:image/png;base64,'+base64.b64encode(data).decode('ascii')
def snapshot(video,s):
 # All the selected times are in the gameplay part. The end of the video,
 # where the user switches applications, is excluded from this viewer.
 assert 18<=s<119 or any(abs(s-n/30.)<.00001 for n,*_ in LAUNCH)
 if video:
  return subprocess.check_output(['ffmpeg','-nostdin','-v','error','-ss',str(s),'-i',str(video),'-frames:v','1','-vf','crop=2560:1440:0:80,scale=960:540:flags=lanczos','-f','image2pipe','-vcodec','png','-'])
 return (BASE/'recording/views'/('f%04d.png'%round(s*2))).read_bytes()
# Control labels move only when there is a key cap next to them. The timed
# build renders both states without an intervening simulation or input step.
PAD_LABELS={'guide':'guide','pick-two':'guide','middle-choice':'return','last-target':'return'}
def check_control(key,pc,ps,plain):
 label=PAD_LABELS[key]
 _,x,y,w,h=next(a for a in REGIONS[key] if a[0]==label)
 def luma(x):return cv2.cvtColor(x,cv2.COLOR_BGR2GRAY)
 origin=luma(pc[y-10:y+h+10,x-10:x+w+10])
 tile=luma(ps[y:y+h,x:x+w])
 scores=cv2.matchTemplate(origin,tile,cv2.TM_CCOEFF_NORMED)
 _,peak,_,(x1,y1)=cv2.minMaxLoc(scores)
 # Retain the unadjusted readings with the actual Vita controls visible.
 # Then test the white strokes separately at the designed displacement.
 if label=='guide':
  ax,ay,bx,by,shift,cx,cy=460,463,502,491,12,453,477
 else:
  ax,ay,bx,by,shift,cx,cy=793,429,827,449,9,784,439
 a=plain[ay:by,ax:bx].min(2)>150
 b=ps[ay:by,ax+shift:bx+shift].min(2)>150
 dice=2.*(a&b).sum()/(a.sum()+b.sum()+1.e-12)
 assert a.sum()>=65 and dice>.965,(key,'moved text',a.sum(),b.sum(),dice)
 icon=ps[cy-10:cy+11,cx-10:cx+11].astype('int16')
 # Default confirm is the red Circle and return is the blue Cross.
 chroma=icon[:,:,2]-icon[:,:,0]
 if label=='return':chroma=-chroma
 colour_pixels=int((chroma>32).sum())
 assert colour_pixels>=60,(key,'key colour',colour_pixels)
 # A changed text run must stay inside the original control.
 diff=cv2.absdiff(plain[y:y+h,x:x+w],ps[y:y+h,x:x+w]).max(2)>12
 assert diff.sum()>300 and not diff[:3].any() and not diff[-3:].any() and not diff[:,:3].any() and not diff[:,-3:].any(),key
 return [key,label,x1-10,y1-10,round(peak,5),shift,round(dice,5),colour_pixels,int(diff.sum())]
# Normalized correlation only checks shape. A print accidentally rendered
# at half brightness may pass it. Check the original colour separately
# on the desk, during the deal and when control returns to the player.
CARD_REGIONS={('inspect-card','card'),('inspect-back','lower'),('snap-duel','card'),
 ('deal-glass','first card'),('deal-flip','first card'),('deal-flip','second card'),
 ('two-card-hand','right card'),('return-hand','check'),('last-card','check'),
 ('hold-card','retained'),('next-hand','first'),('next-hand','second')}
def card_colours(key,pc,ps,found):
 result=[]
 rects={name:(x,y,w,h) for name,x,y,w,h in REGIONS.get(key,())}
 for _,label,dx,dy,corr in found:
  if (key,label) not in CARD_REGIONS:continue
  x,y,w,h=rects[label]
  def stats(m):
   rgb=m[:,:,::-1].astype(np.float32)
   return (*rgb.mean((0,1),dtype=np.float64),np.ptp(rgb,axis=2).mean(dtype=np.float64))
  ref=np.array(stats(pc[y+dy:y+h+dy,x+dx:x+w+dx]))
  port=np.array(stats(ps[y:y+h,x:x+w]))
  result.append([key,label,*[round(float(v),3) for v in (*ref,*port)]])
  assert np.max(abs(ref-port))<12 and abs(ref[3]-port[3])<7,(key,label,'card colour',ref,port)
 return result
def checks(key,pc,ps,plain=None):
 gray=lambda a:cv2.cvtColor(a,cv2.COLOR_BGR2GRAY)
 out=[]
 def locate(label,x,y,w,h,limit,minimum,r=10):
  origin=gray(pc[y-r:y+h+r,x-r:x+w+r])
  original_control=plain is not None and label==PAD_LABELS.get(key)
  crop=gray((plain if original_control else ps)[y:y+h,x:x+w])
  if original_control:label+=' (hints off)'
  if key=='card-exit' and label=='card':
   # The white mouse cursor crosses this dark, fading card. Keep the
   # full region for both readings. Track its blue and red printing in
   # chroma and retain the independent luma displacement in the CSV.
   scores=cv2.matchTemplate(origin,crop,cv2.TM_CCOEFF_NORMED)
   _,value,_,(x1,y1)=cv2.minMaxLoc(scores)
   out.append([key,'luma (includes cursor)',x1-r,y1-r,round(value,4)])
   assert max(abs(x1-r),abs(y1-r))<=limit,(key,'luma',x1-r,y1-r)
   def colour(im):return cv2.cvtColor(im,cv2.COLOR_BGR2YCrCb)[:,:,1:].copy()
   origin=colour(pc[y-r:y+h+r,x-r:x+w+r])
   crop=colour(ps[y:y+h,x:x+w])
   label='card chroma'
  corr=cv2.matchTemplate(origin,crop,cv2.TM_CCOEFF_NORMED)
  _,peak,_,(x1,y1)=cv2.minMaxLoc(corr)
  dx=x1-r;dy=y1-r
  out.append([key,label,dx,dy,round(peak,4)])
  assert peak>minimum and max(abs(dx),abs(dy))<=limit,(key,label,dx,dy,peak)
 for label,x,y,w,h in REGIONS.get(key,()):
  if label=='snap':locate(label,x,y,w,h,5,.90)
  else:locate(label,x,y,w,h,7,.65)
 if key in ['count1','count3','judge','judge2','judge3']:
  moving=key.startswith('count')
  locate('FEMME',452,210,68,88,7 if moving else 2,.8)
  locate('YOU',565,209,59,90,7 if moving else 2,.8)
  locate('limits',455,307,167,40,7 if moving else 2,.8)
  locate('board',399,70,308,372,5,.65)
  locate('badge',448,363,89,87,7,.70)
  if not moving:
   total={'judge':1,'judge2':2,'judge3':3}[key]
   for j,(cx,cy) in enumerate([(571,130),(526,131),(546,105)]):
    def centre(a):
     rr=a[cy-10:cy+10,cx-7:cx+7].astype(np.int16)
     b,g,r=rr.transpose(2,0,1)
     mask=(r>154)&(b>77)&(g<144)&(r>g+73)
     ys,xs=np.where(mask)
     if j>=total:
      assert len(xs)<4,(key,j,len(xs));return None
     assert len(xs)>20,(key,j,len(xs))
     return np.array([xs.mean(),ys.mean()])
    a=centre(pc);b=centre(ps)
    if a is not None:
     dx,dy=(a-b).round(2)
     assert max(abs(dx),abs(dy))<=1.55,(key,j,dx,dy)
     out.append([key,['right eye','left eye','centre eye'][j],dx,dy,''])
 if key in ['peek','bottles','fire','ribbon']:
  locate('board',639,185,146,153,4,.72)
 if key=='hold':locate('held glass',674,294,271,207,6,.83)
 if key=='toast':locate('cheers',653,180,287,278,6,.80)
 if key=='drink':locate('sip',575,416,336,113,7,.87)
 if key=='skill':locate('lighter',318,287,333,166,5,.82)
 if key in ['fire','ribbon','first-fire','first-ribbon','flame-peak']:
  # Only the bright cyan part of this effect has green and blue above red.
  def flame(a):
   b,g,r=a.astype(np.int16).transpose(2,0,1)
   return (g-r>7)&(b-r>15)&(b>132)
  cx=480 if key.startswith('first-')else 579
  a,b=[flame(v[218:400,cx-134:cx+124]) for v in (pc,ps)]
  dice=2*np.count_nonzero(a&b)/max(1,int(a.sum()+b.sum()))
  out.append([key,'flame overlap','','',round(dice,4)])
  assert dice>.68,(key,dice)
 return out
PAGE="""<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>录屏对照 · 酒鬼女神的酒诡</title><style>
:root{color-scheme:dark;--rose:#ff80a8;--mint:#72ecc6;--ink:#fff5ee;--bg:#120e14;--line:#46333e}
*{box-sizing:border-box}body{margin:0 auto;width:min(1990px,96%);font:16px/1.65 "Microsoft Yahei UI","PingFang SC",sans-serif;background:var(--bg);color:var(--ink)}header{display:flex;align-items:end;justify-content:space-between;gap:12px;padding:24px 0 15px;border-bottom:1px solid var(--line);flex-wrap:wrap}
small,.counter{font:600 .86rem/1.6 Consolas,monospace;letter-spacing:.09em;color:var(--rose)}h1,h2,p{margin:0}h1{font-size:clamp(1.48rem,3.2vw,2.4rem);line-height:1.45}h2{font-size:clamp(1.16rem,2.2vw,1.55rem)}nav,.group,#controls,aside{display:flex;gap:8px;align-items:center;flex-wrap:wrap}nav{margin:15px 0 9px}#controls{justify-content:space-between;margin:9px 0}button,select{font:inherit;font-weight:600;cursor:pointer;background:#281921;border:1px solid #5b414d;color:var(--ink);border-radius:8px;padding:6px 13px}select{max-width:100%}button[aria-pressed=true]{color:#1d0915;background:var(--rose);border-color:var(--rose)}button:hover,select:hover{border-color:var(--mint)}button:focus-visible,select:focus-visible,input:focus-visible{outline:2px solid var(--mint);outline-offset:3px}
#view{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px;position:relative}figure{position:relative;margin:0;isolation:isolate;border-radius:8px;overflow:hidden}img{display:block;width:100%;height:auto;aspect-ratio:16/9}figcaption{font-size:.92em;display:flex;align-items:center;justify-content:space-between;padding:6px 10px;background:#271c27;color:var(--rose);font-weight:600}figure+figure figcaption{color:var(--mint)}.wipe{width:min(100%,1120px);margin:auto}#view.wipe{grid-template-columns:1fr;gap:0}#view.wipe figure{grid-area:1/1}#view.wipe figure+figure{clip-path:inset(0 0 0 var(--at,50%))}#view.wipe figure+figure figcaption{justify-content:end}#view.wipe:after{content:'';position:absolute;top:0;bottom:0;left:var(--at,50%);border-right:2px solid white;box-shadow:0 0 4px #000;pointer-events:none}
#range{display:block;margin:10px auto 15px;width:min(100%,1120px);accent-color:var(--mint)}#range[hidden]{display:none}
article{padding:16px 0 18px;display:grid;gap:4px}p,footer{color:#d8c8d2}footer{font-size:.91rem;padding:16px 0 24px;border-top:1px solid var(--line)}.kbd{color:var(--mint)}
@media(max-width:850px){#view{grid-template-columns:1fr}header{padding-top:10px}button,select{font-size:.9em;padding:5px 9px}figure{border-radius:4px}}
</style></head>
<body><header><div><small>PUKEY GODDESS SHOT TRICK　/　PS VITA 0.9.31</small><h1>原版录屏与掌机版对照</h1></div>
<div class="group"><button id="sides" aria-pressed="true">并排</button><button id="wipe" aria-pressed="false">滑动对照</button></div></header>
<nav id="tags" aria-label="按场景跳转"></nav>
<section id="controls"><div class="group"><button id="prev" aria-label="上一个画面">←</button><select id="jump" aria-label="选择画面"></select><button id="next" aria-label="下一个画面">→</button></div><b class="counter" id="counter"></b></section>
<div id="view"><figure><figcaption><span id="time"></span></figcaption><img id="pc" width="960" height="540" alt="PC 原版录屏"></figure><figure><figcaption>Vita3K · ARM 实际渲染</figcaption><img id="vita" width="960" height="540" alt="移植版对应画面"></figure></div>
<input type="range" id="range" hidden min="0" max="100" value="50" aria-label="拖动原版和掌机版之间的分割线">
<article aria-live="polite"><h2 id="name"></h2><p id="desc"></p></article>
<footer>使用 <span class="kbd">←　→</span> 切换画面。选择“滑动对照”可以调整分割线。对局以你的 PC 录屏为准。右侧以固定的按键和触摸时序在 Vita3K 内重现。@@TAKE@@“酒吧探索”另用 1.0.0 序章对照相近机位。<br>
为方便比较，左侧去掉录屏黑边并缩放至 960 × 540，右侧从 960 × 544 画面上下各裁掉两行。右侧保留按键提示，因此「选吧」和「返回」文字稍向右移。鼠标、字幕进度、手势、光照和动态特效会有差异。此页只在本机生成，未装入游戏包。</footer>
<script id="data" type="application/json">@@JSON@@</script>
<script>
'use strict';
const byId=id=>document.getElementById(id);
const {frames,groups}=JSON.parse(byId('data').textContent);
let index=0;
const two=v=>String(v).padStart(2,'0');
const time=v=>two(Math.floor(v/60))+':'+(v%60).toFixed(2).padStart(5,'0');
const choose=n=>{
 index=(n+frames.length)%frames.length;
 const f=frames[index];
 byId('pc').src=f.pc;byId('vita').src=f.vita;
 byId('time').textContent=(f.prologue?'PC 1.0.0 实况　':'PC 1.0.2 录屏　')+time(f.t);
 byId('counter').textContent=two(index+1)+' / '+frames.length;
 byId('name').textContent=f.name;byId('desc').textContent=f.desc;
 byId('jump').value=index;
 [...byId('tags').children].forEach((el,j)=>el.setAttribute('aria-pressed',j===f.section));
 location.hash=f.id;
};
const wipe=on=>{
 byId('view').classList.toggle('wipe',on);byId('range').hidden=!on;
 byId('wipe').setAttribute('aria-pressed',on);byId('sides').setAttribute('aria-pressed',!on);
};
groups.forEach((g,i)=>{const a=document.createElement('button');a.textContent=g;a.onclick=()=>choose(frames.findIndex(f=>f.section===i));byId('tags').appendChild(a)});
frames.forEach((f,i)=>{const opt=document.createElement('option');opt.value=i;opt.textContent=time(f.t)+'　'+f.name;byId('jump').appendChild(opt)});
byId('sides').onclick=()=>wipe(false);byId('wipe').onclick=()=>wipe(true);
byId('range').oninput=e=>byId('view').style.setProperty('--at',e.currentTarget.value+'%');
byId('prev').onclick=()=>choose(index-1);byId('next').onclick=()=>choose(index+1);byId('jump').onchange=e=>choose(Number(e.currentTarget.value));
window.addEventListener('keydown',e=>{if(['SELECT','INPUT'].includes(e.target.tagName)||e.altKey||e.ctrlKey||e.metaKey)return;
 if(e.key==='ArrowRight')choose(index+1);else if(e.key==='ArrowLeft')choose(index-1);else return;e.preventDefault()});
function loadHash(){const i=frames.findIndex(f=>f.id===location.hash.slice(1));if(i!==index||!byId('pc').getAttribute('src'))choose(i<0?0:i)}
window.addEventListener('hashchange',loadHash);loadHash();
</script></body></html>"""
def main():
 ap=argparse.ArgumentParser(description=__doc__)
 ap.add_argument('--recording',type=Path,help='PC reference recording 2560x1600, 60Hz, 122.4s. Default reads cached half-second frames.')
 ap.add_argument('--timed',action='store_true',help='Include the 30 Hz game capture made by the pairs build.')
 ap.add_argument('--prologue',type=Path,help='Optional gameplay capture of the original 1.0.0 prologue.')
 ap.add_argument('--verify-only',action='store_true')
 ap.add_argument('--capture',type=Path,default=RAW,help='Capture directory including the launch frames.')
 ap.add_argument('--output',type=Path,default=BASE,help='Directory for local validation tables and the optional page.')
 ap.add_argument('--samples',action='store_true',help='Use the 210 selected shots from the samples test for --timed.')
 opts=ap.parse_args()
 capture=opts.capture
 comparison=capture/('samples' if opts.samples else 'comparison')
 dest=opts.output
 if opts.recording:
  probe=['ffprobe','-v','error','-select_streams','v:0','-show_entries','stream=width,height,r_frame_rate,nb_frames','-of','json',str(opts.recording)]
  info=json.loads(subprocess.check_output(probe))['streams'][0]
  assert (info['width'],info['height'],info['r_frame_rate'],info['nb_frames'])==(2560,1600,'60/1','7344')
 output=[];summary=[];control_rows=[];card_rows=[]
 groups=list(LABELS)
 samples=[(k,s,label,note,category(i),None,False) for i,(k,s,label,note) in enumerate(PAIRS)]
 if opts.timed:
  if not opts.recording:ap.error('--timed needs the full PC recording')
  groups=['启动与难度','第一次选酒','选杯与碰杯','计分和发牌','第二次选酒','连续查验','第二次计分','第三回合']
  from paired_video import S,COUNT
  offsets=[frame for start,length,_ in S for frame in range(start,start+length)]
  assert len(offsets)==len(set(offsets))==COUNT
  assert offsets==list(range(540,3570))
  # Both former close-up checks and the motion pages use the same
  # three-turn session. No separately posed battle frames in timed mode.
  actual=sorted(MOTION+[(round(t*30),k,title,note)for k,t,title,note in PAIRS])
  assert len(actual)==len(set(n for n,*_ in actual))
  def chapter(n):return sum(n>=a for a in (949,1539,1708,2074,2403,2900))
  samples=[(k,n/30.,title,note,0,None,False)for n,k,title,note in LAUNCH]
  samples.extend((k,n/30.,title,note,1+chapter(n),offsets.index(n),False)for n,k,title,note in actual)
  # A single-screen flipbook under the cropped video used to cover the
  # felt on the first beat of the toast. Prove it stays beneath the bar.
  swatches=[]
  for n in range(1342,1372):
   with Image.open(comparison/('shot%04d.ppm'%offsets.index(n))) as img:
    swatches.append(np.asarray(img.crop((376,462,424,512))).astype(float))
  drift=np.abs(np.array(swatches)-swatches[0]).mean((1,2,3))
  assert drift.max()<2.5,drift
  print('Counter foreground, 30 consecutive frames: maximum mean RGB change',round(float(drift.max()),3))
 if opts.prologue:
  groups.append('酒吧探索')
  samples.extend((k,s,label,note,len(groups)-1,None,True) for k,s,label,note in PROLOGUE)
 for k,s,label,note,section,frame,prologue in samples:
  if prologue:
   a=subprocess.check_output(['ffmpeg','-nostdin','-v','error','-ss',str(s),'-threads','4','-i',str(opts.prologue),'-frames:v','1','-vf','scale=960:540:flags=area','-f','image2pipe','-vcodec','png','-'])
  else:a=snapshot(opts.recording,s)
  pc=readpng(a)
  path=capture/('ref-'+k+'.ppm') if frame is None else comparison/('shot%04d.ppm'%frame)
  with Image.open(path) as raw:
   assert raw.size==(960,544) and raw.mode=='RGB'
   ps=np.asarray(raw)[2:542,:,::-1].copy()
  plain=None
  if frame is not None and k in PAD_LABELS:
   with Image.open(comparison/'plain'/('shot%04d.ppm'%frame)) as other:
    assert other.size==(960,544) and other.mode=='RGB'
    plain=np.asarray(other)[2:542,:,::-1].copy()
   control_rows.append(check_control(k,pc,ps,plain))
  verified=checks(k,pc,ps,plain)
  summary+=verified
  if opts.timed:card_rows+=card_colours(k,pc,ps,verified)
  if not opts.verify_only:
   ok,b=cv2.imencode('.png',ps,[cv2.IMWRITE_PNG_COMPRESSION,5]);assert ok and np.array_equal(readpng(b),ps)
   output.append(dict(id=k,t=s,name=label,desc=note,section=section,prologue=prologue,pc=inline(a),vita=inline(b)))
 dest.mkdir(exist_ok=True,parents=True)
 with open(dest/'reference-checks.csv','w',encoding='utf-8-sig',newline='') as f:
  writer=csv.writer(f);writer.writerow(['shot','ROI','dx','dy','NCC or Dice']);writer.writerows(summary)
 if opts.timed:
  assert len(control_rows)==4 and {r[0]for r in control_rows}==set(PAD_LABELS)
  with open(dest/'reference-pad-checks.csv','w',encoding='utf-8-sig',newline='') as f:
   writer=csv.writer(f)
   writer.writerow(['shot','control','shown dx','shown dy','shown NCC','label shift px','text Dice','key colour pixels','control changed pixels'])
   writer.writerows(control_rows)
  print('Four control labels verified with icons on and off.')
  assert {(r[0],r[1]) for r in card_rows}==CARD_REGIONS
  with open(dest/'card-colours.csv','w',encoding='utf-8-sig',newline='') as f:
   writer=csv.writer(f)
   writer.writerow(['shot','ROI','PC R','PC G','PC B','PC channel range','Vita R','Vita G','Vita B','Vita channel range'])
   writer.writerows(card_rows)
  print('Card colour checks:',len(card_rows),'passed on the aligned card faces.')
 digits=[v for v in summary if v[0] in ('judge','judge2','judge3') and v[1] in ('FEMME','YOU','limits')]
 powers=[v for v in summary if v[0] in ('judge','judge2','judge3') and v[1] in ('power L','power R')]
 assert len(powers)==6 and all(max(abs(r[2]),abs(r[3]))<=2 for r in powers)
 print('Drink strength regions:',len(powers),'worst registration delta',max(max(abs(r[2]),abs(r[3])) for r in powers),'px')
 print('Settlement numeric regions:',len(digits),'worst registration delta',max(max(abs(r[2]),abs(r[3])) for r in digits),'px')
 for r in summary:
  if r[1]=='flame overlap':print(r[0],'Dice',r[-1])
 print('Verified',len(summary),'regions in',len(samples),'paired scenes.')
 if opts.verify_only:return
 assert len(output)==len({x['id'] for x in output})==len(samples)
 lesson='启动和难度取自一段连续操作。三回合对局另用一段 101 秒的连续操作，中途没有重设手牌和分数。' if opts.timed else '各个动作单独设置初始状态。'
 doc=PAGE.replace('@@TAKE@@',lesson).replace('@@JSON@@',json.dumps({'groups':groups,'frames':output},ensure_ascii=False,separators=(',',':')))
 assert doc.count('data:image/png;base64,')==2*len(output)
 site=dest/'原版录屏与PSV.html';site.write_text(doc,encoding='utf8')
 print('Private viewer written,',site.stat().st_size,'bytes.')
if __name__=='__main__':main()
