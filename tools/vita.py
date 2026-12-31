"""Build the ARMv7 Vita application with the Windows VitaSDK toolchain."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import os,subprocess as sp,sys,time
root=Path(__file__).resolve().parents[1]
sdk=Path(os.environ.get('VITASDK',root.parent/'.tools/vitasdk')).resolve()
os.environ['VITASDK']=str(sdk)
os.environ['PATH']=str(sdk/'bin')+os.pathsep+os.environ['PATH']
os.chdir(root)
def run(*a,**kwargs):
 sp.run(list(map(str,a)),check=True,**kwargs)
def build(mode='release',fresh=False):
 obj=Path('build')/mode;obj.mkdir(parents=True,exist_ok=True)
 stage=obj/'app';(stage/'sce_sys').mkdir(exist_ok=True,parents=True)
 cxx='arm-vita-eabi-g++.exe'
 flags=['-O3','-g0','-std=c++17','-fno-exceptions','-fno-rtti','-ffunction-sections','-fdata-sections','-mfpu=neon','-mfloat-abi=hard','-march=armv7-a','-mtune=cortex-a9','-Isrc','-Wall','-Wextra','-Wno-unused-parameter','-Wno-psabi']
 # The data edition has its own output tree and the release compiler
 # settings. Only its source path and pre-launch data check differ.
 external=mode=='split'
 if external:
  from split_manifest import generate
  generate(obj)
  flags+=['-DPGST_EXTERNAL_DATA=1','-I'+str(obj)]
  mode='release'
 if mode=='choices':
  flags.append('-DPGST_CHOICES=1')
  mode='stress'
 if mode=='logcheck':
  flags.append('-DPGST_CHECK=1')
  sources=[Path('src/base.cpp'),Path('tests/log_threads.cpp')]
 elif mode=='probe':
  flags.append('-DPGST_PROBE=1')
  sources=[Path('src')/(k+'.cpp') for k in ['base','render','movie','vita_gpu']]+[Path('tests/vita_probe.cpp'),Path('tests/gxm_order.cpp')]
 else:
  sources=sorted(p for p in Path('src').glob('*.cpp') if not p.stem.startswith('win_'))
  if mode=='gxmcheck':
   flags+=['-DPGST_CHECK=1','-DPGST_STRESS=1','-DPGST_GXM_AUDIT=1']
   sources.append(Path('tests/gxm_order.cpp'))
  if mode=='meter':
   sources=[s for s in sources if s.name!='main.cpp']+[Path('tests/meter.cpp')]
   flags.append('-DPGST_METER=1')
  if mode in ('check','stress','campaign','preview','endurance','opening','transitions','video'):flags.append('-DPGST_CHECK=1')
  if mode=='i18n':flags+=['-DPGST_CHECK=1','-DPGST_LOCALES=1']
  if mode=='prefetch':flags+=['-DPGST_CHECK=1','-DPGST_PREFETCH_TEST=1']
  if mode=='samples':flags.append('-DPGST_TAKE_SAMPLES=1')
  if mode in ('pairs','samples'):flags+=['-DPGST_CHECK=1','-DPGST_PAIRS=1','-DPGST_PREVIEW=1']
  if mode=='recorded':flags+=['-DPGST_CHECK=1','-DPGST_RECORDED=1']
  if mode=='video':flags.append('-DPGST_VIDEO_TEST=1')
  if mode=='transitions':flags.append('-DPGST_TRANSITIONS=1')
  if mode=='stress':flags.append('-DPGST_STRESS=1')
  if mode in ('campaign','endurance','opening'):flags.append('-DPGST_CAMPAIGN=1')
  if mode in ('endurance','opening'):flags.append('-DPGST_ENDURANCE=1')
  if mode=='opening':flags.append('-DPGST_OPENING_TEST=1')
  if mode=='preview':flags.append('-DPGST_PREVIEW=1')
 headers=max(p.stat().st_mtime for p in [*Path('src').glob('*.hpp'),*Path('src').glob('*.inc'),*Path('tests').glob('*.hpp')])
 if external:
  headers=max(headers,(obj/'split_banks.inc').stat().st_mtime)
 def cc(p):
  o=obj/(p.stem+'.o')
  if fresh or not o.exists() or o.stat().st_mtime<max(headers,p.stat().st_mtime,Path(__file__).stat().st_mtime):
   print('CC',p,flush=True)
   # Avoid bloating the relocation table with duplicated UI and test routines.
   size_flags=['-Os'] if p.stem in ('main','story','menu','settings','controls','battle_ui','reward','explore','scoreboard','catalog','store','game','rules') else []
   # On Windows the ELF converter can abort on these size-optimized
   # entry points. Keep the shared game code at its regular flags.
   # The extra boot notice changes the split ELF layout. Keep that main at -Os.
   if not external and (mode,p.stem) in (('meter','meter'),('i18n','main'),('transitions','main'),('release','main')):size_flags=['-O2']
   if mode in ('video','check') and p.stem=='movie':size_flags+=['-Os']
   if mode=='video' and p.stem=='render':size_flags+=['-Os']
   if mode in ('check','stress','transitions','i18n','release','meter') and p.stem=='battle':size_flags+=['-Os']
   if mode=='gxmcheck' and p.stem=='vita_gpu':size_flags+=['-D__wrap_sceGxmDraw=pgstCheckedDraw']
   run(cxx,*flags,*size_flags,'-c',p,'-o',o)
  return o
 with ThreadPoolExecutor(max_workers=4) as pool:objs=list(pool.map(cc,sources))
 libs='vita2d jpeg png freetype z bz2 SceDisplay_stub SceGxm_stub SceSysmodule_stub SceCtrl_stub SceTouch_stub SceAudio_stub SceCommonDialog_stub SceAppMgr_stub SceAppUtil_stub ScePgf_stub ScePvf_stub ScePower_stub SceLibKernel_stub m'.split()
 elf=obj/'port.elf';velf=obj/'port.velf'
 wrappers=['-Wl,--wrap='+k for k in ('sceGxmBeginScene','sceGxmEndScene','sceGxmDraw','sceGxmDisplayQueueAddEntry','sceGxmReserveVertexDefaultUniformBuffer','sceGxmReserveFragmentDefaultUniformBuffer')]
 if mode=='gxmcheck':
  wrappers+=['-Wl,--wrap='+k for k in ('sceGxmMapMemory','sceGxmUnmapMemory','sceGxmSetVertexProgram','sceGxmSetVertexStream','sceGxmSetFragmentTexture','sceGxmSetFragmentProgram','sceGxmSetFragmentDefaultUniformBuffer','sceGxmSetVertexDefaultUniformBuffer','sceGxmTerminate')]
 if mode in ('probe','gxmcheck'):
  wrappers+=['-Wl,--wrap='+k for k in ('vita2d_start_drawing','vita2d_start_drawing_advanced','vita2d_pool_reset','vita2d_end_drawing','vita2d_swap_buffers','vita2d_free_texture','sceGxmFinish','sceGxmDisplayQueueFinish')]
 if mode=='transitions':wrappers+=['-Wl,--wrap=sceIoOpen','-Wl,--wrap=sceIoWrite']
 # Optional project-local libjpeg-turbo. The SDK library stays available
 # for clean builds, and neither build writes to the SDK.
 jpeg=root/'build/deps/jpeg-neon/libjpeg.a'
 options=['-l'+lib for lib in libs]
 if mode!='logcheck' and jpeg.is_file():
  options[libs.index('jpeg')]=str(jpeg)
  wrappers.append('-Wl,--wrap=jsimd_set_idct_4x4')
  print('JPEG: local NEON, scalar 4x4')
 elif mode!='logcheck':
  print('JPEG: SDK')
 run(cxx,*objs,*wrappers,'-Wl,-q,--gc-sections,--wrap=gpu_free','-Wl,--start-group',*options,'-Wl,--end-group','-o',elf)
 if mode!='logcheck' and jpeg.is_file():
  symbols=sp.check_output(['arm-vita-eabi-nm.exe',elf],text=True)
  for symbol in ('jsimd_idct_ifast_neon','__wrap_jsimd_set_idct_4x4'):
   if ' T '+symbol+'\n' not in symbols:raise RuntimeError('Missing JPEG path '+symbol)
 run('arm-vita-eabi-size.exe',elf)
 run('vita-elf-create.exe','-s',elf,velf)
 run('vita-make-fself.exe','-s',velf,stage/'eboot.bin')
 # The host command-line tool uses the Windows ANSI code page. Reserve exact UTF-8 bytes.
 sfo=stage/'sce_sys/param.sfo'
 meter=mode=='meter'
 appid='PGST90001' if meter else 'PGST00001'
 title='PGST FPS TEST' if meter else 'PUKEY GODDESS SHOT TRICK'
 cn=('酒鬼女神 性能检查' if meter else '酒鬼女神的酒诡').encode('utf-8')
 place='Z'*len(cn)
 run('vita-mksfoex.exe','-s','TITLE_ID='+appid,'-s','APP_VER=01.28','-s','TITLE_11='+place,'-s','STITLE_11='+place,title,sfo)
 blob=sfo.read_bytes()
 assert blob.count(place.encode('ascii'))==2
 sfo.write_bytes(blob.replace(place.encode('ascii'),cn))
 print('Built',stage)
if __name__=='__main__':build(sys.argv[1] if len(sys.argv)>1 else 'release','--fresh' in sys.argv)
