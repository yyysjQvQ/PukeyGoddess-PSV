"""Inspect the original cooked Chobi shot lists, including alternate branches."""
from poses import paths as links,lists
from cooked import *
from collections import Counter
import csv
def script(p):
 def walk(commands,branch='',depth=0):
  if depth>20:raise ValueError(p.path)
  for ref in commands:
   if not 0<ref<=len(p.ex):continue
   name,b=p.ex[ref-1]
   op=re.sub(r'_\d+$','',name).replace('BCS_ChobiCommand_','').replace('CBS_Command_','')
   if op=='Comment':continue
   keys=[m.decode()for m in re.findall(rb'(?:EVE|BATTLE|BAR|SYS|SOULS|PAST|EPILOGUE)_[A-Z0-9_\-]+',b)]
   yield (ref,branch,op,','.join(links(p,b)),','.join(keys))
   if op in ('Switch','If','Case','Random','Weight'):
    for idx,br in lists(b).items():
     if idx or op in ('Switch','Random'):yield from walk(br,branch+f'{ref}.{idx}/',depth+1)
 root=dict(p.ex).get(p.path.stem)
 if root is not None:
  d=Read(root);fs=attrs(d)
  if 0 in fs:yield from walk([d.num('i') for i in range(d.num())])
def main():
 idx=index();files=[k for k in sorted(idx) if k.startswith('CS_')]
 rows=[]
 for k in files:
  for t in script(Package(idx[k])):rows.append((k,*t))
 with (WORK/'chobi-shots.csv').open('w',encoding='utf-8-sig',newline='') as f:
  w=csv.writer(f);w.writerow(('script','reference','branch','command','asset','string'));w.writerows(rows)
 print(len(files),'scripts',len(rows),'commands')
if __name__=='__main__':main()
