"""Publish the lossless 960 x 544 screenshots made by the ARM check run."""
from pathlib import Path
import tempfile,subprocess
ROOT=Path(__file__).resolve().parents[1]
ORIGINAL=ROOT/'work/emulator/portable/fs/ux0/data/PGST00001'
SHOTS='title difficulty intro bottles inspect hand toast explore key soul walk-entry walk-fam walk-mirror walk-soul walk-bath walk-stairs walk-upper walk-return grade3-1 grade3-2 colour-settings soul-scene ice-scene ice-corridor epilogue postcredits seal-clean held-cup greeting bar-cup bar-cheer bar-talk late-gesture bottle-info drink-result soul-result soul-full soul-upgrade soul-upgrade2 soul-max key-in-hand gold-in-hand silver-get gold-get fragment-pick fragment-get'.split()
SHOTS.extend('ref-bored ref-bored-double ref-inspect ref-hand ref-pause ref-target ref-judge ref-rule-offer ref-rule-yes ref-rule-art ref-final-portrait ref-final-table ref-book-pile ref-notes ref-trick-detail ref-lift ref-snap ref-skill ref-fire ref-drink ref-count1 ref-count3 ref-judge3 ref-soul ref-bar ref-meet-illust ref-discard ref-mark ref-level ref-trick-book ref-retry ref-back ref-bottles ref-greeting lip-02-2-0-0 lip-02-2-0-1'.split())
SHOTS.extend('ref-eye1 ref-eye2 ref-eye3 ref-smash-pick ref-smash-arm ref-smash-hit ref-smash-rest ref-flip-hand ref-flip-spin ref-flip-water ref-flip-smoke ref-flip-ready ref-thunder ref-thunder-cleared'.split())
SHOTS.extend('ref-entry-wave ref-entry-free ref-stool ref-rear ref-armor ref-knight ref-sip-tail ref-weak-sip ref-choice-squash ref-choice-lift ref-card ref-cards'.split())
SHOTS.extend('ref-board-start ref-board-edge ref-board-name ref-board-return ref-board-number ref-help'.split())
SHOTS.extend('fragment-bonus walk-keys walk-silver walk-gold walk-fragment walk-search-start level-count level-complete level-up pause-ice pause-ice-read pause-souls pause-soul-read'.split())
SHOTS.extend('ref-launch-%03d'%i for i in (50,88,146,174,200,264,293,315,470,536))
SHOTS.extend('ref-ending-%02d'%i for i in range(11))
SHOTS.extend('ref-grow-first ref-grow-last ref-grow-save ref-grow-final ref-game-over ref-end-left ref-end-right ref-end-left-exit ref-end-right-exit'.split())
SHOTS.extend('prologue-decline prologue-rest room-bed room-chain soul-arrival door-letter'.split())
SHOTS.extend('ref-notes-extra ref-meet-movie ref-discard-ready ref-discard-snap ref-discard-burn ref-first-win ref-first-lean ref-first-dust ref-first-return ref-flip-bounce'.split())
SHOTS.extend('ref-hand-enabled ref-hand-double ref-hand-tax ref-hand-passive'.split())
SHOTS.extend('ref-win-count ref-win-dust'.split())
SHOTS.extend('ref-recover-lean ref-recover-rest'.split())
SHOTS.extend('ref-cut-writing ref-cut-first ref-cut-sudden ref-cut-endtimes ref-cut-chaos ref-cut-fog ref-cut-limit ref-cut-tax ref-cut-double ref-cut-bottle-card ref-cut-rule-rule ref-cut-bottle-rule ref-cut-rule-bottle ref-cut-rule-card ref-cut-bottle-bottle ref-cut-card-card ref-cut-movie'.split())
SHOTS.extend('pad-bottle-off pad-bottle-on pad-rule-on pad-rule-swap pad-rule-off pad-glass-off pad-glass-swap pad-skill-swap pad-inspect-off ref-glass'.split())
SHOTS.extend('input-map input-changed input-wait language-picker lang-00-opening lang-02-opening lang-03-opening lang-00-pad lang-00-main lang-00-direct lang-01-title lang-02-title lang-03-main lang-14-lines'.split())
SHOTS.append('lang-00-awards')
assert len(SHOTS)==len(set(SHOTS))
def main():
 target=ROOT/'docs/screens';target.mkdir(parents=True,exist_ok=True)
 for name in SHOTS:
  src=ORIGINAL/(name+'.ppm')
  rgb=src.read_bytes()
  assert rgb.startswith(b'P6\n960 544\n255\n') and len(rgb.split(b'\n',3)[3])==960*544*3,name
  out=target/(name+'.png')
  with tempfile.TemporaryDirectory(dir=target) as temp:
   tmp=Path(temp)/'temp.png'
   ffmpeg=['ffmpeg','-nostdin','-v','error']
   subprocess.run([*ffmpeg,'-i',str(src),'-frames:v','1','-pix_fmt','rgb24',str(tmp)],check=True)
   check=subprocess.check_output([*ffmpeg,'-i',str(tmp),'-pix_fmt','rgb24','-f','rawvideo','-'])
   assert check==rgb.split(b'\n',3)[3],name
   tmp.replace(out)
  print(name,len(check),'RGB bytes verified')
if __name__=='__main__':main()
