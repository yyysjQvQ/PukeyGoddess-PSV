"""Generate local QR plates for the four web buttons in WB_Title."""
from cooked import *
import cv2 as cv
import re
def build():
 p=Package(index()['WB_Title'])
 urls=re.findall(rb'https?://[\x21-\x7e]+',dict(p.ex)['ExecuteUbergraph_WB_Title'])
 assert len(urls)==4
 out=['// WB_Title web links. Generated offline by tools/title_links.py.',
      'struct TitleLink{const char* url;int size;u64 rows[45];};',
      'constexpr TitleLink titleLinks[]={']
 for key in ('news-detail/','whoyou_discord/','x.com/','steamcommunity.com/'):
  value=next(x.decode('ascii') for x in urls if key in x.decode('ascii'))
  qr=cv.QRCodeEncoder_create().encode(value)
  n=qr.shape[0];assert n<=45
  image=cv.resize(qr,None,fx=5,fy=5,interpolation=cv.INTER_NEAREST)
  assert cv.QRCodeDetector().detectAndDecode(image)[0]==value
  out.append(' {"%s",%d,{'%(value,n))
  out+=['  0x%xull,'%sum(int(x==0)<<i for i,x in enumerate(row))for row in qr]
  out.append(' }},')
 out.append('};')
 (ROOT/'src/links.inc').write_text('\n'.join(out)+'\n',encoding='utf8')
 print('Verified four QR codes from original buttons')
if __name__=='__main__':build()
