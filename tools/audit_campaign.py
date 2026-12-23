"""Compare input-route results, including the second 99-win test, across builds."""
from pathlib import Path
import argparse, re
ROOT=Path(__file__).resolve().parents[1]
def compare(source):
 results=[]
 for path in [ROOT/'build/qa/native/journals.log',ROOT/'build/qa/asan/journals.log',source]:
  s=path.read_text('utf-8-sig')
  assert s.rstrip().endswith('Exit 0') and 'misses art=0 text=0 audio=0' in s
  rows=re.findall(r'SUCCESS ending=\d+ W/L/D=\d+/\d+/\d+ retries=\d+ turns=\d+ actions=\d+',s)
  assert len(rows)==12
  assert [int(r.split('=')[1].split(' ')[0]) for r in rows]==[0,1,2,3,4,5,6,7,9,10,8,10]
  assert all('W/L/D=99/' in rows[i] for i in [9,11])
  stats=re.findall(r'(?:All 11 endings verified from fresh profiles|99 wins, both endings preserved), (\d+) journal updates',s)
  assert len(stats)==2 and int(stats[0])<int(stats[1])
  results.append((rows,stats))
 assert results[0]==results[1]==results[2]
 rows,stats=results[0]
 for r in rows:print(r)
 print('Matching MSVC, AddressSanitizer and Vita3K ARM results for 12 routes.')
 print('Journal writes after 11 fresh endings:',stats[0],'After 99 wins on an unlocked profile:',stats[1])
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('log',type=Path,nargs='?',default=ROOT/'work/compare/campaign-arm.log')
 compare(p.parse_args().log)
