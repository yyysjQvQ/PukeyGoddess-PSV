from html.parser import HTMLParser
from manual import ROOT, OUT, SECTIONS, page
import base64,itertools,math
class Doc(HTMLParser):
 def __init__(self):
  super().__init__();self.ids=set();self.links=set();self.imgs=[];self.marks=0;self.stack=[]
 def handle_starttag(self,k,attrs):
  a=dict(attrs)
  if k not in ('img','meta'):self.stack.append(k)
  assert k not in ('script','iframe','video','object','form','embed','style-x')
  assert not any(key.startswith('on') for key in a)
  if 'id' in a:assert a['id'] not in self.ids;self.ids.add(a['id'])
  if 'href' in a:assert a['href'].startswith('#');self.links.add(a['href'][1:])
  if 'src' in a:
   assert k=='img' and a['src'].startswith('data:image/png;base64,') and a['alt']
   self.imgs.append(base64.b64decode(a['src'].split(',',1)[1],validate=True))
  if k=='span' and 'aria-hidden' in a:self.marks+=1
 def handle_endtag(self,k):
  assert self.stack.pop()==k,k
html=OUT.read_text('utf-8')
assert html.replace("\r\n","\n")==page()
check=Doc();check.feed(html);check.close()
assert not check.stack and check.ids==check.links and len(check.ids)==len(SECTIONS)+1 and check.marks==3*len(SECTIONS)
assert check.imgs==[(ROOT/'docs/screens'/f'{name}.png').read_bytes() for name,*_ in SECTIONS]
# At small widths even an unobtrusive marker can hide a key cap.
# Actual Vita screen coordinates and bounding radii in source pixels.
glyphs={
 'bottles':[(814,265,14),(604,320,14),(70,426,16),(817,438,16)],
 'ref-inspect':[(772,452,13)],
 'ref-hand':[(812,439,16),(752,262,14)],
 'ref-glass':[(346,479,13),(453,479,15),(614,479,13),(820,309,14)],
 'ref-trick-detail':[(837,445,12)],
 'ref-skill':[(663,441,11),(784,441,11)],
 'ref-mark':[(815,422,16),(909,422,16)],
 'pad-rule-on':[(814,265,14),(835,411,16),(69,416,16)],
}
assert glyphs.keys()<=set(name for name,*_ in SECTIONS)
for w in range(320,2101):
 width=min(760,w*.92) if w<=980 else (min(1200,w*.93)-min(42,max(20,w*.03)))*1.57/2.57
 height=width*544/960
 size=min(26,max(16,w*.038)) if w<=980 else min(26,max(17,w*.023))
 radius=size*.5+2
 for name,_,_,_,pts in SECTIONS:
  centers=[(x/960*width,y/544*height) for x,y,*_ in pts]
  for x,y in centers:assert min(x,width-x,y,height-y)>radius,(w,name,x,y,radius)
  for gx,gy,extent in glyphs.get(name,[]):
   pos=(gx/960*width,gy/544*height)
   for center in centers:
    assert math.dist(center,pos)>radius+extent/960*width,(w,name,center,pos)
  for a,b in itertools.combinations(centers,2):
   assert math.dist(a,b)>2*radius,(w,name,a,b)
print(f'Static HTML check passed. {len(SECTIONS)} self-contained 960x544 captures, {len(check.ids)} local anchors, {check.marks} markers. No scripts or external loads. 1,781 layout-width checks.')

