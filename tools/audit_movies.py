"""Re-encode the supplied MP4s in a new directory and check every packed frame.

This checks the Vita conversion against the original input, including compressed
RGB, the matte where present, held-frame references and frame placement. It
does not claim that a downsampled JPEG is pixel-identical to an HD master.
"""
from pathlib import Path
import tempfile,hashlib,struct,csv
from concurrent.futures import ThreadPoolExecutor
import movie
from validate_assets import entries,tag

def sha(b):
 return hashlib.sha256(b).hexdigest()

def validate():
 files=sorted((movie.RAW/'Movie').rglob('*.mp4'))
 packed=dict(entries('movie'))
 assert len(files)==len(packed) and set(packed)=={tag(p.stem) for p in files}
 # Bypass the normal conversion cache. Only remove scratch copies that
 # this verifier has created and compared successfully, never the originals.
 tmp=Path(tempfile.mkdtemp(prefix='movie-audit-',dir=movie.WORK))
 old=movie.OUT
 movie.OUT=tmp/'baseline'
 movie.OUT.mkdir()
 def verify(src):
  dst=movie.video(src)
  assert dst.resolve().is_relative_to(tmp.resolve()) and dst.stem==src.stem
  rebuilt=dst.read_bytes()
  assert packed[tag(src.stem)]==rebuilt,src
  w,h,fps,n,mask=struct.unpack_from('<HHIII',rebuilt)
  distinct={struct.unpack_from('<III4H',rebuilt,16+20*i) for i in range(n)}
  assert n>0 and all(bool(m)==bool(mask) for off,l,m,*xy in distinct)
  result=[src.stem,w,h,fps,n,len(distinct),mask,sha(src.read_bytes()),sha(rebuilt),'MATCH']
  baseline=movie.OUT/dst.name
  if baseline!=dst and baseline.exists():baseline.unlink()
  dst.unlink()
  return result
 try:
  with ThreadPoolExecutor(max_workers=2) as pool:
   rows=list(pool.map(verify,files))
 finally:
  movie.OUT=old
 for path in tmp.iterdir():
  if path.is_dir() and not any(path.iterdir()):path.rmdir()
 if not any(tmp.iterdir()):tmp.rmdir()
 with (movie.WORK/'movie-audit.csv').open('w',newline='',encoding='utf8') as fp:
  w=csv.writer(fp)
  w.writerow(['video','width','height','fps_x1000','frames','jpeg','alpha','mp4_sha256','vita_sha256','result'])
  w.writerows(rows)
 print('Verified %d original MP4 inputs, %d keyed, %d frames, %d compressed samples.'%(
       len(rows),sum(r[6] for r in rows),sum(r[4] for r in rows),sum(r[5] for r in rows)))
 print('All rebuilt Vita entries match movie.bin byte for byte.')
if __name__=='__main__':validate()

