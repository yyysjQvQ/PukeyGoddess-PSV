"""Verify the original gameplay capture's board liquid and lit socket samples."""
from check_comics import ROOT,read,np
import argparse

# 960 x 540 reference coordinates. The Vita adds a two-row letterbox.
# Sample opaque colour inside each tube. The moving bubbles, bloom and
# recording codec can change individual pixels substantially.
BANDS=[
 ('ref-judge',426,403,417,(207,147,176)),
 ('ref-judge',683,385,421,(148,202,189)),
 ('ref-judge2',426,380,415,(217,155,185)),
 ('ref-judge2',683,303,310,(30,192,146)),
 ('ref-judge2',683,319,333,(109,207,175)),
 ('ref-judge2',683,385,419,(159,214,201)),
 ('ref-judge3',426,344,358,(210,136,169)),
 ('ref-judge3',683,290,300,(5,185,138)),
 ('ref-judge3',683,308,324,(83,200,166)),
 ('ref-judge3',683,350,380,(132,197,178)),
 ('ref-judge3',683,395,415,(153,204,193)),
 ('ref-first-win',680,180,236,(221,60,145)),
 ('ref-first-win',680,301,318,(228,162,194)),
 ('ref-first-win',849,227,243,(10,141,108)),
 ('ref-first-win',849,301,320,(120,169,159)),
 ('ref-slump',680,177,242,(223,60,146)),
 ('ref-slump',849,236,245,(14,158,125)),
 ('ref-slump',849,306,321,(129,175,166)),
 ('ref-recover-lean',680,184,224,(252,47,166)),
 ('ref-recover-lean',680,304,322,(255,182,219)),
 ('ref-recover-lean',849,237,257,(30,159,120)),
 ('ref-recover-lean',849,296,316,(165,195,186))
]
def check(folder):
 shots={k:read(folder/(k+'.ppm'))[2:542].astype('float32')for k,_,_,_,_ in BANDS}
 errors=[];off=[]
 for k,x,y,stop,want in BANDS:
  a=shots[k][y:stop,x-3:x+3]
  rgb=np.median(a,axis=(0,1))
  diff=np.abs(np.array(want)-rgb)
  print(k,x,y,stop,'RGB',*np.rint(rgb).astype(int),'max delta',round(float(diff.max()),1))
  errors.extend(diff)
  if diff.max()>28:off.append((k,x,y))
 for k,eyes in [('ref-judge',1),('ref-judge2',2),('ref-judge3',3),('ref-first-win',2),('ref-slump',1),('ref-recover-rest',3)]:
  if k not in shots:shots[k]=read(folder/(k+'.ppm'))[2:542].astype('float32')
  if k.startswith('ref-judge'):
   slots=[(573,132),(529,132),(548,106)]
  else:slots=[(780,144),(751,144),(765,127)]
  c=0
  for x,y in slots:
   tile=shots[k][y-8:y+9,x-8:x+9]
   mask=(tile[:,:,0]>135)&(tile[:,:,0]-tile[:,:,1]>65)&(tile[:,:,2]>83)
   c+=int(mask.sum()>=8)
  print(k,'lit sockets',c)
  if c!=eyes:off.append((k,'lights',c))
 print('Average absolute channel deviation %.2f, peak %.1f'%(np.mean(errors),max(errors)))
 assert not off and np.mean(errors)<11,off
 print('22 tube colour samples and 6 board states verified.')
def card_panel(folder):
 # Compare the same Check Lv.1 line from the PC hand and inspection
 # at 24.50, 69.50 and 73.83 seconds. Crop off the top two Vita rows.
 def bounds(im,region,pred):
  x,y,w,h=region
  a=im[y:y+h,x:x+w].astype('int16')
  ys,xs=np.where(pred(*a.transpose(2,0,1)))
  assert len(xs)
  return [int(x+xs.min()),int(y+ys.min()),int(1+np.ptp(xs)),int(1+np.ptp(ys))]
 limits=[
  ('description',(242,464,421,36),lambda r,g,b:(g>80)&(g-r>46),(254,477,197,13),(2,2,4,2)),
  ('cost',(388,506,181,20),lambda r,g,b:(r>104)&(r>g-18),(449,512,62,10),(3,2,4,2)),
  ('type',(423,421,125,17),lambda r,g,b:(b>130)&(r>130),(472,426,17,8),(2,2,2,2)),
  ('ribbon',(302,432,355,32),lambda r,g,b:(g>100)&(g-r>70),(339,440,283,19),(2,1,3,1)),
 ]
 failures=[]
 for key in ('ref-hand','ref-inspect','ref-mark'):
  im=read(folder/(key+'.ppm'))[2:542]
  for what,rect,filtering,expected,tol in limits:
   found=bounds(im,rect,filtering)
   print(key,what,'left,top,width,height',*found)
   if any(abs(a-b)>t for a,b,t in zip(found,expected,tol)):failures.append((key,what))
  if key!='ref-mark':
   found=bounds(im,(673,425,42,37),lambda r,g,b:(b>136)&(r>100))
   if any(abs(a-b)>2 for a,b in zip(found,(688,429,21,22))):failures.append((key,'help'))
  if key=='ref-inspect':
   green=np.median(im[444:453,380:423,1])
   if not 163<=green<=195:failures.append((key,'inactive ribbon'))
 for key,right in [('ref-hand-double',402),('ref-hand-tax',527),('ref-hand-passive',402)]:
  a=read(folder/(key+'.ppm'))[2:542].astype('int16')
  body=bounds(a,(242,464,448,40),lambda r,g,b:(g>68)&(g-r>36))
  print(key,'body',*body)
  if abs(body[1]-469)>2 or abs(body[3]-28)>3 or abs(body[0]+body[2]-right)>6:failures.append((key,'two lines'))
  tax=a[427:455,622:686,:]
  bright=(tax[:,:,0]>164)&(tax[:,:,0]-tax[:,:,1]>110)&(tax[:,:,2]>32)&(tax[:,:,2]<160)
  if key=='ref-hand-tax':
   ys,xs=np.where(bright[:,30:])
   print(key,'tax',len(xs),'ink pixels')
   if len(xs)<110 or not (3<xs.min()<11 and 25<xs.max()<33 and 4<ys.min()<12):failures.append((key,'price'))
  elif bright.sum()>25:failures.append((key,'unexpected price'))
  low=a[508:526,425:535]
  col=low.max(2)-low.min(2)
  if np.sum((col<28)&(low[:,:,0]>72))<60 or (col>94).sum()>5:failures.append((key,'requirement'))
 for key,lo,hi in [('ref-hand-enabled',216,255),('ref-hand',160,197),('ref-mark',160,197),('ref-hand-passive',84,145)]:
  green=np.median(read(folder/(key+'.ppm'))[446:455,380:423,1])
  print(key,'green',green)
  if not lo<=green<=hi:failures.append((key,'ribbon colour'))
 assert not failures,failures
 print('Card type, name ribbon, description, cost and help fit the reference panels.')

def settlement(folder):
 # Compare the PC cut at 185.30 s to frames at +1.25, +1.72 and
 # +2.50 s. The wallet arrives only after the character has fallen.
 issues=[]
 for name,want in [('collapse',False),('slump',False),('win-count',True),('win-dust',True),('first-win',True)]:
  im=read(folder/('ref-'+name+'.ppm'))[2:542].astype('int16')
  red=im[194:248,15:222]
  coin=(red[:,:,0]>128)&(red[:,:,1]<48)&(red[:,:,2]<65)
  digits=(im[183:212,99:169].min(axis=2)>144)
  print('Result',name,'wallet',int(coin.sum()),'bonus',int(digits.sum()))
  if (coin.sum()>120)!=want:issues.append(name+' wallet')
  if (digits.sum()>37)!=(name in ('win-count','first-win')):issues.append(name+' bonus')
 assert not issues,issues
 print('Collapse and position of the win award verified.')

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--vita',action='store_true')
 args=p.parse_args()
 folder=ROOT/('work/emulator/portable/fs/ux0/data/PGST00001' if args.vita else 'build/screens')
 check(folder)
 card_panel(folder)
 settlement(folder)

