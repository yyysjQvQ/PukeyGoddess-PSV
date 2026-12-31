"""Generate a private supplement from selected local gameplay and ARM screenshots."""
import argparse, csv, json, subprocess
from pathlib import Path
from reference import BASE, RAW, PAGE, inline
import cv2
import numpy as np

# x,y,w,h in the 960 x 540 PC viewport. These regions measure the artwork
# or widget under test. Other things in each frame are free to differ.
GROUPS=['难度与暂停','击碎酒杯','白银与黄金','碎片与结算','经验与升级','回到酒吧','结局','结局后的操作']
XP=dict(gauge=(389,179,174,24),stats=(319,215,176,112),value=(586,215,32,111),level=(414,135,125,40))
PAUSE=dict(hp=(134,230,295,99),level=(175,155,251,68),wallet=(91,88,144,42),round=(604,82,261,40),buttons=(511,175,252,238),back=(710,422,161,53),title=(426,14,100,35))
ITEM=dict(panel=(257,309,431,105),legend=(417,312,130,22),text=(270,352,188,23))
SAMPLES=[
 (0,'序章',6,'difficulty','难度选择','对照初始数值、选中的难度、确认按钮和顶部标题框。',dict(title=(426,17,100,35),stats=(91,238,156,112),level=(178,139,145,67),check=(469,88,74,45),choice=(486,149,333,51),confirm=(332,382,251,73))),
 (0,'厕所',440.22,'pause-ice','暂停时的醉酒度上限','等级 6 时，上限显示 38，括号里的灵魂加成为 +20。冰锥的扣减单独计入上限。',dict(**PAUSE,ghost=(130,365,61,76))),
 (0,'等级2 轮2',1120,'pause-souls','本次喝下的灵魂','对照左下角三枚灵魂的图案与次序，以及等级 4 时的 26（+10）。暂停背后的镜头不同。',dict(**PAUSE,ghost=(130,365,161,76))),
 (1,'等级3 轮2',140.878,'ref-smash-hit','右杯破碎','对照右侧的红色飞溅、桌上的两只杯子和计分板。两边都在破碎动作中，字幕和播放进度不同。',dict(splash=(495,419,187,49),board=(641,196,129,130))),
 (1,'等级3 轮2',141.625,'ref-smash-rest','击碎后的扣款','双方计分均为 11，扣除 100 后余额 645。字幕、扣款淡出进度与周边特效有差别。',dict(board=(641,196,129,130),wallet=(43,195,170,59),cups=(328,343,186,121))),
 (2,'第二局',560.33,'key-in-hand','手心的白银钥匙','对照手掌、血迹与钥匙的大小和朝向。探索时从不同位置靠近镜子，身后的景物会有变化。',dict(key=(372,155,216,259),palm=(218,122,526,314))),
 (2,'第二局',564.5,'silver-get','白银钥匙的说明窗','核对图标、绿色标题条、说明与确定按钮的位置。PC 使用鼠标，掌机支持按键与触摸。',dict(**ITEM,key=(368,117,166,166))),
 (2,'等级3 轮2',860,'gold-in-hand','手心的黄金钥匙','黄金钥匙有单独的尺寸和挂点。对照手掌上的齿尖、圆心和钥匙顶端。',dict(key=(370,106,291,317),palm=(218,122,526,314))),
 (2,'等级3 轮2',862,'gold-get','黄金钥匙的说明窗','对照黄金钥匙图案与说明文字。两边的镜子角度和按钮焦点不同。',dict(**ITEM,key=(370,101,186,186))),
 (3,'获得女神碎片解锁后续',2345,'fragment-pick','女神碎片落下','对照碎片的落点、角色俯身动作和右侧计分板。这里要先拾取才能进入下一步。',dict(key=(419,285,107,174),board=(673,172,184,169),head=(389,203,138,63))),
 (3,'获得女神碎片解锁后续',2348.46,'fragment-get','女神碎片的说明窗','拾取后碎片切换到亮色图标。说明窗下面仍能看见俯身姿势与计分板。',dict(**ITEM,key=(360,95,182,199))),
 (3,'获得女神碎片解锁后续',2350.757,'fragment-bonus','倾斜的结算板','对照 134 / 78 和 38 / 40 的板面与角色动作。两边都提示 +54，钱包都已到 999。',dict(board=(662,161,205,202),head=(387,207,167,122))),
 (4,'获得女神碎片解锁后续',2364.44,'level-count','经验条滚动','等级 12，经验计数到 51 / 80。右下角的“跳过”只负责完成计数。',dict(**XP,skip=(739,435,131,43))),
 (4,'获得女神碎片解锁后续',2365.21,'level-complete','经验结算完成','同一段结算停在 67 / 80。完成后出现中间的 OK 按钮和等级说明入口。',dict(**XP,ok=(381,352,197,35),help=(627,134,33,38))),
 (4,'第二局',1037.72,'level-up','升至等级 2','对照升级后的 12 / 33，以及醉酒度上限和手牌上限旁的箭头与绿色新值。',dict(**XP,ok=(381,352,197,35),raised=(623,220,53,75))),
 (5,'获得女神碎片解锁后续',2367.61,'walk-keys','回到吧台','白银钥匙、黄金钥匙和女神碎片分别位于吧台前的三处。走近后可以再次查看。',dict(silver=(49,362,49,98),gold=(175,287,58,98),fragment=(844,344,81,120))),
 (5,'获得女神碎片解锁后续',2368.58,'walk-search-start','开始探索','只比较中央提示的高度、文字和位置。实况中的玩家已经开始低头转身。',dict(banner=(318,250,329,46))),
]
# These full-screen illustrations are intentionally separate from the
# gallery and clean view. Only ShowEnding uses a shifted zoom in Lost Paradise.
ENDINGS=[
 ('失败结局 永劫沉沦',228.9,'永劫沉沦'),('坏结局 为你沉醉(进三次吧台后门)',60,'为你沉醉'),
 ('真结局_ 重见繁星',828,'重见繁星'),('坏结局 极寒冰狱',479,'极寒冰狱'),
 ('坏结局 甜心已死(我方超醉)',123,'甜心已死'),('坏结局 自我亵渎',195,'自我亵渎'),
 ('坏结局 潘多拉魔盒',375.3,'潘多拉魔盒'),('坏结局 心生地狱',290,'心生地狱'),
 ('真结局 女神重临',59,'女神重临'),('好结局 失乐园',1158,'失乐园'),
 ('隐藏结局 为地狱干杯(胜利99轮)',698,'为地狱干杯')]
for i,(file,t,key) in enumerate(ENDINGS):
 note=('对照原插画、顶部标题、台词和绿色结局名。黑白插画保留游戏原图的颜色。' if i<9 else
       '这里显示的是结局页的原图，按本机结局指令放大 1.55 倍并调整中心。上一张对白插画另行保留。' if i==9 else
       '第 99 轮结束后的横幅插画。对照画面裁切、上方对白和下方结局名。')
 regions=dict(art=(120,151,717,245)if i>=9 else (283,148,394,239),title=(424,15,113,35),name=(398,405,162,43),voice=(282,94 if i>=9 else 71,390,33))
 SAMPLES.append((6,file,t,'ref-ending-%02d'%i,key,note,regions))
SAMPLES.extend([
 (7,ENDINGS[5][0],198.43,'ref-grow-first','结局经验累加','两边都在累加经验。实况显示 21 / 30，掌机样本显示 24 / 30。左下角是自动保存提示，右下角可跳过计数。',dict(**XP,save=(24,468,210,48),skip=(739,412,131,62))),
 (7,ENDINGS[5][0],200.25,'ref-grow-save','跨级后的能力变化','对照 6 级时的四项变化和两只手的位置，存档提示仍然可见。',dict(**XP,save=(24,468,210,48),hands=(730,306,211,167))),
 (7,ENDINGS[5][0],201,'ref-retry','继续游戏','右手选中继续游戏。对照状态差值、手掌和文字条方向。',dict(**XP,left=(11,380,215,89),right=(762,349,177,106))),
 (7,ENDINGS[5][0],201.39,'ref-end-left','选中左侧标题画面','左手指向上方，右手与文字条开始退场。两段录像在过渡时刻相差数帧。',dict(left=(12,285,259,209))),
 (7,ENDINGS[1][0],65.75,'ref-end-right','选中右侧继续游戏','右手抬起，随后切回存档点。此处对照右手的原始动画帧。',dict(right=(667,304,285,202))),
 (7,ENDINGS[0][0],236.8,'ref-game-over','新游戏选项','此处右手显示新游戏。掌机版另保留方块键的重试快捷操作。',dict(**XP,left=(12,379,214,78),right=(774,378,165,84))),
 (7,ENDINGS[9][0],1166.52,'ref-grow-last','离开酒吧后的经验条','对照 15 级时的经验变化、跳过按钮和自动保存提示。',dict(**XP,save=(20,474,214,46),skip=(739,412,131,62))),
 (7,ENDINGS[9][0],1168,'ref-grow-final','单手返回标题','结局脚本只允许显示左手。保存提示和手部动画进度会随操作时间变化。',dict(**XP,left=(12,379,214,75))),
])
# Additional situation checks. References come from the supplied v1.0.0
# playthrough. Keep its rendering settings separate from the user's v1.0.2.
GROUPS.extend(['初遇梵','开场选择','梵诡与酒诡','对局反应','灵魂和笔记','吧台后门','冰廊与蓝火','走廊和纸条','其他剧情'])
SAMPLES.extend([
 (8,'序章',20,'ref-intro','坐在沙发上的人','对照插画的宽度、外框和右下角的跳过按钮。',dict(art=(258,172,433,256),skip=(753,414,113,49))),
 (8,'序章',87.6,'ref-meet-movie','第一次碰杯之后','对照 660×300 特写的上沿、脸部比例和嘴形。右图取自动画第 0.6 秒，文字出现的进度有差异。',dict(movie=(213,173,545,250))),
 (8,'序章',108,'ref-meet-illust','停在笑脸上的对白','左图和右图都进入了停留阶段。对照发丝、嘴形、背景和下沿的倾斜角度。',dict(art=(157,145,648,290),face=(355,168,250,123))),
 (9,'序章',144.6,'ref-accept','选择拒绝','左手的拒绝选项点亮，右手保留另一项。对照手和中间插画的位置。',dict(art=(275,183,401,165),left=(7,267,219,206),right=(720,281,221,186))),
 (9,'序章',147.62,'prologue-decline','拒绝后的第一句','注意梵的头顶和右侧酒架的位置。记录时两边的文字显示进度有差异。',dict(art=(174,162,634,238))),
 (9,'序章',151.9,'prologue-middle','向下移动的插画','这张插画按原脚本用十秒向下移动。左右画面均取自同一次移动的中途。',dict(art=(194,153,551,252))),
 (9,'序章',157.5,'prologue-rest','插画停稳','观察发梢、双手和下沿。实况刚切换对白，掌机样本显示完整句子。实况第 161.5 秒能看到同一句完整对白。',dict(art=(292,152,426,258),caption=(245,82,477,58))),
 (10,'等级3 轮2',108,'ref-rule-offer','梵提出交易','右图保留本机新版的查看手牌入口。两次提议的费用、点数和回合不同，实况的酒架也更亮。',dict(frame=(265,306,416,107),left=(7,277,204,205),head=(312,107,309,178))),
 (10,'等级3 轮2',120,'ref-rule-yes','答应交易后','对照梵的手势、闭眼动作和桌面。双方计分与对白由各自对局决定。',dict(hand=(255,151,154,193),face=(350,87,242,196))),
 (10,'第二局',131.55,'ref-cut-writing','首次提出梵诡 · 逐字显示','前面七个字从第一行左端开始出现。手部进场和对白播放的进度不同。',dict(caption=(362,21,128,26))),
 (10,'第二局',135.2,'ref-cut-first','首次提出梵诡 · 完整两行','两行对白保留原始换行。首回右侧增加了新版查看手牌按钮。',dict(first=(362,21,205,26),second=(362,45,230,25))),
 (10,'第二局',825.213,'ref-cut-sudden','殊死一搏','露出酒瓶，右手挡在脸前。原来的程序把它算进了规则演出。',dict(art=(304,118,348,309),caption=(265,27,430,27))),
 (10,'等级4 轮1',565.287,'ref-cut-endtimes','末日决战','上方的台词出自本次实况。看酒瓶的开口和指尖。',dict(art=(304,118,348,309),caption=(265,27,430,27))),
 (10,'等级2 轮2',399.609,'ref-cut-chaos','混沌诡计','红色卡牌从手里亮起来，画框维持方形。',dict(art=(304,118,348,309),caption=(265,27,430,27))),
 (10,'等级4 轮3',598.737,'ref-cut-fog','脑雾','对照两根手指、卡牌和红光。',dict(art=(304,118,348,309),caption=(265,27,430,27))),
 (10,'等级3 轮2',1289.519,'ref-cut-limit','限制','两边都使用卡牌动画。对白指的是只能使用一种酒诡。',dict(art=(304,118,348,309),caption=(265,27,430,27))),
 (10,'等级2 轮2',941.440,'ref-cut-tax','诡计税','手指围成眼睛，紫色高光盖过脸上的阴影。',dict(art=(304,118,348,309),caption=(265,27,430,27))),
 (10,'等级2 轮2',189.583,'ref-cut-double','双倍','和诡计税使用同一段规则动画，台词和效果不同。',dict(art=(304,118,348,309),caption=(265,27,430,27))),
 (10,'等级3 轮2',361.284,'ref-cut-bottle-card','殊死一搏 ＋ 混沌诡计','左边是酒瓶，右边是卡牌。组合时画面两侧同时展开。',dict(art=(134,117,692,298),caption=(265,27,430,27))),
 (10,'等级3 轮2',765.935,'ref-cut-rule-rule','双倍 ＋ 诡计税','同类型的组合要显示两组紫色的眼睛。',dict(art=(134,117,692,298),caption=(265,27,430,27))),
 (10,'等级4 轮3',475.772,'ref-cut-bottle-rule','恶魔谕令 ＋ 末日决战','组合图的左右顺序来自原画，不跟随菜单的排列顺序。',dict(art=(134,117,692,298),caption=(265,27,430,27))),
 (10,'等级4 轮3',1237.116,'ref-cut-rule-bottle','终杯宣告 ＋ 末日决战','第四阶段使用另一条组合音效。对局读数与实况不同。',dict(art=(134,117,692,298),caption=(265,27,430,27))),
 (10,'第二局',431.53,'ref-rule-hold','梵诡插图','出现酒瓶图案时，对照画框、背景、手和单眼。局面与台词不同。',dict(art=(295,78,349,363))),
 (10,'第二局',431.95,'ref-rule-art','梵诡插图收起','同一段动作的后半，对照四角收缩和中心图案。原图保持彩色。',dict(art=(300,120,348,273))),
 (10,'获得女神碎片解锁后续',1592,'ref-flip-water','白色骷髅','硬币停稳时，对照白色骷髅和圆环。两局的酒杯、钱包和背景光线不同。',dict(token=(416,206,128,128))),
 (10,'坏结局 自我亵渎',101.9,'ref-discard','弃牌前','还未勾选，右边的手是半透明的，第三张牌抬起。',dict(cards=(228,296,344,124),hand=(782,341,138,150))),
 (10,'坏结局 自我亵渎',102.08,'ref-mark','勾选第三张牌','观察变暗的卡面、右上粉色勾和右手标签。两局余额和计分不同。',dict(prompt=(317,235,333,60),cards=(219,287,374,130))),
 (10,'坏结局 自我亵渎',102.33,'ref-discard-ready','移向弃牌按钮','实况把鼠标移到右手，掌机按 ↓。这时还可以撤回。',dict(hand=(745,320,201,187),cards=(228,308,356,160))),
 (10,'坏结局 自我亵渎',102.54,'ref-discard-snap','右手确认','按确认后播放响指动作，保留这轮选择。两次截图不在同一帧。',dict(hand=(590,291,350,236))),
 (10,'坏结局 自我亵渎',103.61,'ref-discard-burn','弃牌燃尽','对照燃烧的位置和剩余牌。掌机根据原版火焰噪声贴图绘制边缘。',dict(burn=(450,293,145,128),left=(226,309,207,96))),
 (10,'第二局',84,'ref-hand-double','双杯双饮 Lv. 1','对照两行说明之间的距离，以及下方的醉酒度要求。',dict(detail=(244,463,421,40),need=(416,507,128,20))),
 (10,'获得女神碎片解锁后续',624,'ref-hand-tax','双杯双饮 Lv. 3','对照标题条右侧的硬币和 100。需要的醉酒度在最下面一行。',dict(tax=(632,425,54,30),detail=(244,463,451,40))),
 (10,'等级4 轮3',272,'ref-hand-passive','恶魔之肝 Lv. 2','对照被动牌较暗的标题条和两行说明。实况切入时背景也在变暗。',dict(ribbon=(332,439,297,21),detail=(244,463,421,40))),
 (10,'第二局',1068,'ref-trick-book','查看酒诡','检查标题和卡背。左图已收集更多卡，右图为刚拿到酒诡时的页面。',dict(title=(422,10,113,44),cover=(739,262,87,150))),
 (11,'序章',295.25,'ref-first-win','首次胜利','两边都显示 6 和 10，梵双手压住桌面。进账动画和字幕的时刻不同。',dict(board=(645,183,146,148),actor=(306,126,361,282))),
 (11,'序章',302.7,'ref-first-lean','扶住桌沿','查看眼睛、手臂和手指与桌面接触的位置。',dict(head=(315,76,290,185),hands=(261,413,421,60))),
 (11,'序章',306.75,'ref-first-dust','俯身时的光点','原版这一段使用独立的光点系统。掌机保留开始时刻，光点数量和轨迹会有差别。',dict(head=(284,227,382,212),hands=(228,412,515,51))),
 (11,'序章',342.18,'ref-first-return','恢复对话','画面重新亮起后不再显示钱包。最后一句说完才进入升级。',dict(actor=(296,80,345,334),board=(662,153,172,212))),
 (11,'第二局',312,'ref-first-toast','举杯回应','这里比较共用的举杯动作。左边是第二局，右边是初遇梵。',dict(hand=(639,160,301,238),face=(382,124,201,156))),
 (11,'第二局',186.55,'ref-slump','倒在桌下','比较伏在桌边的动作和双方 20 与 9 的读数。',dict(board=(645,183,146,148),actor=(151,332,477,129))),
 (11,'第二局',187,'ref-win-count','结算金币增加','梵伏在桌边后，左边显示本局获得的 116 枚金币。数字按时间逐步增加。',dict(wallet=(0,177,223,74),actor=(151,332,477,129))),
 (11,'第二局',187.80,'ref-win-dust','结算后光点','数字停在 260，亮点从左侧桌沿往上飘。粒子每次的位置会变化。',dict(wallet=(0,177,223,74),actor=(151,332,477,129))),
 (11,'等级2 轮2',1047.98,'ref-recover-lean','第二阶段 · 扬起头','对照 44 比 13 的胜利动作。双手仍在桌边，头向后仰。',dict(face=(315,73,321,242),hands=(213,391,447,76))),
 (11,'等级2 轮2',1048.83,'ref-recover-rest','第二阶段 · 低下头','同一段动作的最后一张原画，前后两层分别放在桌沿前后。',dict(face=(302,231,336,200),hands=(213,391,447,76))),
 (11,'第二局',196,'ref-victory','回到桌前','对照起身之后的表情和计分板。字幕和光照不同。',dict(board=(645,183,146,148),face=(357,101,239,153))),
 (11,'第二局',476.15,'ref-collapse','向左倾倒','原版和掌机版都是 20 比 4。对照梵的双手和头发，这时金币栏还没有出现。',dict(actor=(212,101,508,327))),
 (11,'坏结局 自我亵渎',173.75,'ref-shock','惊讶的表情','核对双眼、嘴形、耳朵和桌上酒杯。两边计分均为 5 和 0。',dict(face=(296,94,334,192),board=(645,183,146,148))),
 (12,'序章',376,'ref-soul','留声机前的灵魂','对照灵魂图案、说明窗和两侧的手。玩家位置和选中的选项不同。',dict(soul=(351,150,243,156),panel=(235,300,480,118))),
 (12,'等级2 轮2',8,'ref-soul-help','灵魂说明','只看弹出的说明、绿色标题和 OK 按钮。背景取决于玩家进入的位置。',dict(popup=(235,187,479,153),ok=(378,327,204,56))),
 (12,'兔子的所有笔记',2,'ref-notes','笔记目录','原版目录有 17 项。收集和阅读进度不同，粉色 NEW 标记的位置随之变化。',dict(title=(408,9,142,47),first=(91,114,234,50))),
 (12,'兔子的所有笔记',26,'ref-note','打开笔记','对照文本框宽度和下方确认键。掌机根据文字行数调节高度。',dict(body=(248,140,455,223),ok=(373,366,215,56))),
])
ROOM='超醉后解锁吧台后门和色欲之魂(界限大于10)'
SAMPLES.extend([
 (13,ROOM,518,'room-bed','房间里的沙发','对照插画的尺寸和中央位置。小图四周的黑色来自原画。',dict(art=(300,163,355,233))),
 (13,ROOM,535,'room-talk','梵伸出手','注意双手的高度、袖口以及说话时的上方字幕。',dict(art=(193,163,566,248))),
 (13,ENDINGS[1][0],27,'room-sleeve','握住手腕','这里对照纵向的小幅插画。实况中的上一句台词尚未消失。',dict(art=(371,164,218,250))),
 (13,ROOM,544,'room-reach','梵靠近镜头','对照两侧的手、梵的脸和黑色画框。',dict(art=(104,121,742,312),face=(389,120,190,152))),
 (13,ENDINGS[1][0],45,'room-chain','右侧锁链','此处原脚本放大插画并改变中心。注意链环和伸手的透视关系，双方停在不同台词。',dict(art=(102,150,728,263),chain=(681,107,165,291))),
 (13,ROOM,553.05,'soul-scene','出现的灵魂','对照紫色火焰和上方的名称。火焰是单独播放的精灵动画。',dict(soul=(390,209,187,226))),
 (13,ROOM,556,'soul-arrival','确认灵魂提示','按 ○、× 或轻触 OK 继续。自动播放和按住 R 都会在这一步等待。',dict(panel=(244,166,463,198),ok=(378,319,204,62))),
 (14,ENDINGS[3][0],428.6,'ice-scene','掌心的蓝色火焰','比较灵魂的大小、掌心颜色和下沿的画框。',dict(art=(130,109,603,307),soul=(387,139,220,222))),
 (14,ENDINGS[3][0],432,'ice-corridor','沿走廊飘起','原走廊镜头与蓝色火焰分层播放。注意灵魂的挂点和表情。',dict(soul=(389,146,224,269),hall=(127,161,709,231))),
 (14,ENDINGS[0][0],195,'lost-start','梵托起蓝火','核对插画在画框中的留白，文字进度以各自的剧情为准。',dict(art=(239,168,473,258))),
 (14,ENDINGS[0][0],210,'lost-mid','梵抱住蓝火','比较梵的侧脸和手中的光，左图和右图处于不同台词。',dict(art=(249,168,468,242))),
 (14,ENDINGS[0][0],225,'lost-last','靠近蓝火','对照全幅的暖色头发、冷色火焰和上方压暗的背景。',dict(art=(123,145,702,285),face=(445,122,235,220))),
 (15,ENDINGS[2][0],615,'door-hall','走廊的远端','先看到画面中央的小幅走廊插画。对照两侧烛光。',dict(art=(284,161,398,235))),
 (15,ENDINGS[2][0],621,'door-glance','从门缝向外看','注意门缝的宽度和手的位置。',dict(art=(380,161,223,236))),
 (15,ENDINGS[2][0],636,'door-farewell','门后的告别','对照梵改变后的表情和两侧阴影。',dict(art=(384,159,209,234))),
 (15,ENDINGS[2][0],648.45,'door-corridor','沿走廊前进','此处为连续播放的走廊镜头。光晕会根据播放进度变化。',dict(hall=(106,157,746,271))),
 (15,ENDINGS[2][0],654,'door-entry','另一端的门','参考门轴、门上的文字和暖色烛灯的位置。',dict(door=(362,127,254,273),room=(127,151,691,214))),
 (15,ENDINGS[2][0],660,'door-palm','手里的纸团','观察纸团的大小、手指和手掌叠放顺序。',dict(art=(150,114,654,320),paper=(350,128,265,261))),
 (15,ENDINGS[2][0],663,'door-fold','握紧的纸团','尺寸和位置由本机脚本中的缩放和位移决定。',dict(art=(412,145,172,184))),
 (15,ENDINGS[2][0],668,'door-open','开始展开','保留第二张纸团插画的轮廓。',dict(art=(339,111,312,218))),
 (15,ENDINGS[2][0],672,'door-letter','纸条展开','插画继续放在画面上侧。对白框改用这张图的独立坐标，留出下方文字空间。',dict(art=(318,88,365,254),caption=(326,352,305,74))),
 (16,ENDINGS[4][0],100,'fall-red','红色标题','红色字直接出现在黑色背景上。掌机版按原版样式绘制，字体轮廓有差别。',dict(title=(357,214,246,112))),
 (16,ENDINGS[4][0],108,'fall-after','标题退场','标题消失后，台词出现在画面上方。',dict(caption=(330,20,322,44))),
 (16,ENDINGS[8][0],44,'seal-shot','封印前的插画','注意梵的双臂、上方字幕和画面下沿。原插画颜色较暗。',dict(art=(103,143,751,270))),
 (16,ENDINGS[8][0],52,'seal-last','暗红色的近景','对照面部和深色插画的外沿。',dict(art=(276,155,415,238))),
 (16,ENDINGS[9][0],958,'angel-message','中间的独白','这时对白位于中央横条，周围仍保留画框。',dict(strip=(88,226,231,96),text=(333,236,300,63))),
 (16,ENDINGS[9][0],966,'angel-first','回过头','观察源插画右侧的暖色光线和人物头发边缘。',dict(art=(236,171,478,224))),
 (16,ENDINGS[9][0],970,'angel-next','握手','对照手指、两侧袖口和斜向的插画边缘。',dict(art=(258,171,419,226))),
 (16,ENDINGS[9][0],972,'angel-last','再一次回头','同一取景切换到另一张表情，核对眼睛和嘴部。',dict(art=(236,171,478,224))),
 (16,ENDINGS[9][0],975,'angel-voice','只剩下对白','台词在黑底中央显示。对照位置和等待图标。',dict(caption=(331,222,295,91))),
])

def measure(a,b,bounds,search=14):
 x,y,w,h=bounds
 x0=max(0,x-search); y0=max(0,y-search)
 region=b[y0:y+h+search,x0:x+w+search]; tile=a[y:y+h,x:x+w]
 assert tile.shape==(h,w) and tile.std()>0 and region.shape[0]>=h and region.shape[1]>=w
 scores=cv2.matchTemplate(region,tile,cv2.TM_CCOEFF_NORMED)
 _,peak,_,(u,v)=cv2.minMaxLoc(scores)
 return round(float(scores[y-y0,x-x0]),5),round(peak,5),u+x0-x,v+y0-y

def main():
 ap=argparse.ArgumentParser(description=__doc__)
 ap.add_argument('--videos',required=True,type=Path)
 ap.add_argument('--capture',type=Path,default=RAW,help='Folder with Vita ARM renders')
 ap.add_argument('--output',type=Path,default=BASE/'实况补充对照.html')
 args=ap.parse_args()
 frames=[]; rows=[]
 for group,source,t,k,label,note,regions in SAMPLES:
  movie=args.videos/(source+'.mp4')
  if not movie.is_file():raise FileNotFoundError(movie)
  png=subprocess.check_output(['ffmpeg','-nostdin','-v','error','-ss',str(t),'-threads','3','-i',str(movie),'-an','-frames:v','1','-vf','scale=960:540:flags=area','-f','image2pipe','-c:v','png','-'])
  a=cv2.imdecode(np.frombuffer(png,np.uint8),cv2.IMREAD_COLOR)
  ps=cv2.imdecode(np.frombuffer((args.capture/(k+'.ppm')).read_bytes(),np.uint8),cv2.IMREAD_COLOR)
  assert ps.shape==(544,960,3) and a.shape==(540,960,3)
  b=ps[2:542].copy()
  ok,encoded=cv2.imencode('.png',b,[cv2.IMWRITE_PNG_COMPRESSION,5]);assert ok
  aa,bb=[cv2.cvtColor(x,cv2.COLOR_BGR2GRAY) for x in (a,b)]
  for name,rect in regions.items():
   try:values=measure(aa,bb,rect)
   except AssertionError as ex:raise ValueError((k,source,t,name,rect))from ex
   rows.append([k,source,t,name,*rect,*values])
  frames.append(dict(id=k,t=t,name=label,desc=note,source=source,section=group,prologue=True,pc=inline(png),vita=inline(encoded.tobytes())))
 doc=PAGE.replace('录屏对照 ·','实况补充对照 ·').replace('原版录屏与掌机版对照','实况补充对照')
 doc=doc[:doc.index('<footer>')]+"""<footer>使用 <span class="kbd">←　→</span> 切换画面。选择“滑动对照”可以调整分割线。左侧是你提供的 1.0.0 实况，仅用于补充主录屏未覆盖的场景。右侧是 Vita3K 分别运行的测试场景，按主题排列。<br>
左图按比例缩至 960 × 540，右图上下各裁掉两行。实际机位、按钮焦点、光照、字幕和动画进度会有差异。画面与片名仅保存在本机对照页里。</footer>"""+doc[doc.index('</footer>')+9:]
 doc=doc.replace("+time(f.t);","+f.source+'　'+time(f.t);")
 doc=doc.replace('@@JSON@@',json.dumps({'groups':GROUPS,'frames':frames},ensure_ascii=False,separators=(',',':')))
 assert doc.count('data:image/png;base64,')==2*len(frames) and '@@' not in doc
 assert len({f['id'] for f in frames})==len(frames)
 assert {f['section'] for f in frames}==set(range(len(GROUPS)))
 assert args.output.suffix.lower()=='.html' and str(args.videos.resolve()) not in doc
 args.output.parent.mkdir(exist_ok=True,parents=True)
 with open(args.output.parent/'long-checks.csv','w',encoding='utf-8-sig',newline='') as stream:
  out=csv.writer(stream)
  out.writerow(['capture','file','second','region','x','y','width','height','correlation','best_within_14px','dx','dy'])
  out.writerows(rows)
 args.output.write_text(doc,encoding='utf8')
 print(len(frames),'pairs from',len({f['source'] for f in frames}),'videos,',len(rows),'regions. Correlations use luma, not pixel equality.')
 print(args.output)
if __name__=='__main__':main()
