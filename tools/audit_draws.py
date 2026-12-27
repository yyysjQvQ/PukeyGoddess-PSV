"""Trace material, sprite and video submissions in the desktop integration runs.

Only nonzero-alpha GL draws count. Texture creation and prefetch are ignored.
A submission can still be occluded. This is coverage of the given tests,
not a claim that unobserved frames are absent from gameplay.
"""
import argparse,csv,os,re,struct,subprocess
from pathlib import Path
from bank import tag
from restore import ROOT
WORK=ROOT/'work'
FILES={'A':'art','V':'movie','M':'materials'}
def keys(bank):
 with (ROOT/'assets'/(bank+'.bin')).open('rb') as f:
  magic,n=struct.unpack('<4sI',f.read(8))
  assert magic==b'PGV1'
  return set(k for k,o,s in struct.iter_unpack('<III',f.read(12*n)))
def names(kind):
 bank=FILES[kind]
 if kind!='M':
  values=(ROOT/'packaging'/(bank+'-names.txt')).read_text('utf8').splitlines()
 else:
  values=(ROOT/'packaging/materials.txt').read_text('utf8').splitlines()
  values.extend(a+s for a in ('counter_surface','counter_reveal','shelf','shelfPatch','shelfSoft','shelfSoftPatch') for s in ('','1','2','3'))
 found={tag(k):k for k in values}
 assert len(found)==len(values) and set(found)==keys(bank),bank
 return found
def audit(scenarios):
 seen={}
 labels={c:names(c)for c in FILES}
 dest=WORK/'draw-audit'
 dest.mkdir(parents=True,exist_ok=True)
 for scenario in scenarios:
  args=('--'+scenario).split()
  res=subprocess.run([ROOT/'build/game.exe',*args],cwd=ROOT,
   env=dict(os.environ,PGST_REPORT_IDS='1'),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
  (dest/(scenario.replace(' ','-')+'.log')).write_bytes(res.stdout)
  if res.returncode:
   print(res.stdout[-1400:].decode('utf8','replace'));res.check_returncode()
  ids=re.findall(rb'DrawID ([AMV]) ([a-f0-9]{8})',res.stdout)
  assert len(ids)>0,scenario
  for key,code in ids:
   t=key.decode('ascii');k=int(code,16)
   assert k in labels[t],(t,hex(k))
   seen.setdefault((t,k),set()).add(scenario)
  print(scenario,len(ids),'drawn, cumulative',len(seen),flush=True)
 with (WORK/'draw-audit.csv').open('w',encoding='utf-8-sig',newline='')as f:
  w=csv.writer(f)
  w.writerow(['bank','entry','entry ID','tests with draw calls'])
  for kind in FILES:
   n=0
   for k,name in sorted(labels[kind].items(),key=lambda item:item[1]):
    used=seen.get((kind,k),set())
    n+=bool(used)
    w.writerow([FILES[kind],name,'%08x'%k,' '.join(sorted(used))])
   print('%s submitted: %d / %d'%(FILES[kind],n,len(labels[kind])))
if __name__=='__main__':
 arg=argparse.ArgumentParser(description=__doc__)
 arg.add_argument('scenarios',nargs='*',default=['suite','screens','locales','workload','walk','walkTest','roam','motion','transitions','longcheck','flow','recorded','lipcheck','lighting','pairs dry'])
 audit(arg.parse_args().scenarios)
