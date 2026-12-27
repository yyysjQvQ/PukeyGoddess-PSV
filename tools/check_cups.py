"""Compare the PS Vita glass light and help headings to the retained measurements of the PC 1.0.2 recording.
Run with the samples directory from tools/emulate.ps1 -Mode samples.
The measurement uses the 960 x 540 aperture of the 960 x 544 frame.
"""
import argparse, csv
from pathlib import Path
# (frame at 30 Hz, name, centre x, floor y, glass height, mean of weakest channel, very bright pixels %)
CASES=[
 (2175,'first-fire',480,459,52,90.4,18.4),
 (2182,'first-ribbon',480,459,52,93.6,20.4),
 (2215,'last-card',480,275,55,93.6,21.1),
 (2247,'last-target',480,459,52,67.2,12.3),
 (2370,'fire',579,459,52,64.6,11.2),
 (2385,'ribbon',579,459,52,94.2,21.2),
 (2391,'check-show',579,459,52,94.4,21.1),
 (2430,'pick-two-centre',480,408,77,49.1,8.3),
 (2430,'pick-two-right',626,408,77,60.9,12.0),
 (2490,'take-two',606,485,66,71.2,15.9),
 (2520,'middle-away',606,485,66,81.8,18.5),
 (2565,'toast-two',606,485,66,90.5,21.8),
 (2670,'reaction-two',606,485,66,89.1,20.3),
]
def read(root,n):
 b=(root/f'shot{n-540:04d}.ppm').read_bytes()
 header=b'P6\n960 544\n255\n'
 assert b.startswith(header) and len(b)==len(header)+960*544*3
 return b[len(header):]
def weakest(data,x,y):
 p=((y+2)*960+x)*3
 return min(data[p:p+3])
def ring(data,x,y,h):
 # The mask excludes the glass and its label. Include the outer halo.
 vals=[weakest(data,x+sign*dx,j) for j in range(y-3-round(.135*h),y-2+round(.135*h))
       for dx in range(round(.44*h),round(.81*h)) for sign in (-1,1)]
 return sum(vals)/len(vals),100*sum(v>180 for v in vals)/len(vals)
def heading(data):
 rows=[y for y in range(167,218) if sum(weakest(data,x,y)>150 for x in range(373,587))>120]
 return min(rows),max(rows),len(rows)
def digits(data,x,y,h):
 # Use the same inner-white mask for every glass. This excludes the
 # pink hair, the cyan ribbons and the dark edge of each numeral.
 values=[]
 for j in range(y-h//2,y+h//2):
  for i in range(x-h//3,x+h//3):
   off=((j+2)*960+i)*3
   r,g,b=data[off:off+3]
   if r>223 and g>220 and b>188 and b<r+6 and g>=r-7:values.append(b)
 return sorted(values)[len(values)//2] if values else 0
def inspect_cups(root,require):
 for frame,x,y,h,b in [(2175,480,360,40,247),(2215,480,169,42,242),(2247,480,360,40,252),
                        (2385,579,360,40,252),(2391,480,360,40,251),(2391,579,360,40,252),
                        (2430,480,259,60,253),(2430,626,259,60,245),(2490,606,359,49,252),
                        (2520,606,359,49,244),(2565,606,359,49,251),(2670,606,359,49,251)]:
  value=digits(read(root,frame),x,y,h)
  print(f'Glass number {frame} at {x},{y} blue {b} -> {value}')
  require(abs(value-b)<=13,f'blue at {frame} x{x}')
 # The second flare illuminates a digit in front of the blue ribbon.
 # The centre digit and side digit are visible by 0.70 s.
 for frame,x in [(2175,480),(2380,579)]:
  data=read(root,frame)
  n=sum(weakest(data,x+i,j)>231 for i in range(-19,20) for j in range(337,383))
  require(n>=160,f'revealed digit at {frame}')
def measure(root):
 tested=[]
 errors=[]
 def require(test,reason):
  if not test:errors.append(reason)
 inspect_cups(root,require)
 for frame,screen,x,y,h,ref,bright in CASES:
  m,p=ring(read(root,frame),x,y,h)
  print(f'{screen} mean of weakest channel {ref:.1f} -> {m:.1f}, bright {bright:.1f}% -> {p:.1f}%')
  tested.append((screen,frame,x,y,h,ref,round(m,2),bright,round(p,2)))
  require(abs(m-ref)<29 and abs(p-bright)<13,screen+' spread')
 for n,screen in [(825,'coin-help'),(1770,'bonus-help')]:
  top,bottom,height=heading(read(root,n))
  print(f'{screen} ribbon rows {top}..{bottom}, height {height}, reference 185..208')
  require(abs(top-185)<=1 and abs(bottom-208)<=1 and height==24,screen+' height')
 mean=sum(abs(row[5]-row[6]) for row in tested)/len(tested)
 frac=sum(abs(row[7]-row[8]) for row in tested)/len(tested)
 print(f'{len(tested)} ring measurements, mean absolute deviation {mean:.2f} on a 0-255 scale, bright area {frac:.2f} percentage points.')
 require(mean<12 and frac<6,'ring average')
 print('Failures:',len(errors),', '.join(errors))
 return tested,errors
if __name__=='__main__':
 p=argparse.ArgumentParser()
 p.add_argument('samples',type=Path)
 p.add_argument('--csv',type=Path)
 args=p.parse_args()
 results,errors=measure(args.samples)
 if args.csv:
  with args.csv.open('w',newline='',encoding='utf-8') as out:
   w=csv.writer(out,lineterminator='\n');w.writerow(('shot','frame','x','floor y','height','PC min mean','PSV min mean','PC bright %','PSV bright %'))
   w.writerows(results)
 if errors:raise SystemExit(1)
