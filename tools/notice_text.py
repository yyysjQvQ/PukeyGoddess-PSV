"""Build the small startup type subset from the game's own font files.

Only the executable uses it. Existing installations of the external banks
must keep working without replacing fonts.bin or strings.bin.
"""
from pathlib import Path
import struct
from text import build_font,THAI
from port_text import LANGS

# Same order as pg::Language. Each line is centred individually on the panel.
MESSAGES=[
 ('zh-hans','免责声明','本移植版仅供技术学习与交流。'),
 ('zh-hant','免責聲明','本移植版僅供技術學習與交流。'),
 ('ja','免責事項','この移植版は技術の学習と情報交換のみを目的としています。'),
 ('en','Disclaimer','This port is for technical study and discussion only.'),
 ('ko','면책 조항','이 이식판은 기술 학습과 정보 교류만을 위한 것입니다.'),
 ('fr','Avertissement','Ce portage est uniquement destiné à l’apprentissage|et aux échanges techniques.'),
 ('de','Hinweis','Diese Portierung dient ausschließlich dem|technischen Lernen und dem Erfahrungsaustausch.'),
 ('es','Aviso','Esta adaptación tiene como único fin el aprendizaje|y el intercambio de conocimientos técnicos.'),
 ('es-419','Aviso','Esta adaptación tiene como único fin el aprendizaje|y el intercambio de conocimientos técnicos.'),
 ('it','Avvertenza','Questo port è destinato esclusivamente allo studio|e allo scambio di conoscenze tecniche.'),
 ('pl','Zastrzeżenie','Ten port służy wyłącznie do nauki|i wymiany wiedzy technicznej.'),
 ('ru','Отказ от ответственности','Этот порт предназначен только для обучения|и обмена техническими знаниями.'),
 ('pt-br','Aviso','Esta adaptação destina-se exclusivamente ao estudo|e à troca de conhecimentos técnicos.'),
 ('tr','Uyarı','Bu uyarlama yalnızca teknik eğitim ve bilgi|paylaşımı amacıyla hazırlanmıştır.'),
 ('th','ข้อจำกัดความรับผิด','พอร์ตนี้มีไว้เพื่อการศึกษาและแลกเปลี่ยน|ความรู้ด้านเทคนิคเท่านั้น'),
]
FACES={
 'zh-hant':'MiSansTC-Demibold',
 'ja':'ShipporiAntiqueB1-Regular',
 'ko':'MinSans-SemiBold',
 'th':'MiSansThai-Demibold',
}
def quoted(s):
 # Do not feed the private Thai codes back into the general font build.
 return '"'+''.join('\\%03o'%c if c>=127 or c<32 or c in (34,92) else chr(c) for c in s.encode('utf8'))+'"'

def build(path):
 assert [x[0]for x in MESSAGES]==list(LANGS),LANGS
 prefix=['// Built by tools/notice_text.py from the supplied game fonts.']
 items=[]
 for i,(code,heading,detail) in enumerate(MESSAGES):
  parts=detail.split('|')
  assert len(parts)<=2
  lines=[heading,parts[0],parts[1] if len(parts)>1 else '']
  entries={v:chr(0xe000+n)for n,v in enumerate(sorted(set(THAI.findall(''.join(lines)))))}
  lines=[THAI.sub(lambda m:entries[m[0]],v)for v in lines]
  # A few CJK and Korean words and the Thai clusters are absent from
  # one or both stock atlases. Reuse all other existing locale atlases.
  extra='nullptr,0'
  if code in ('zh-hans','zh-hant','ja','ko','th'):
   font=FACES.get(code,'MiSans-Demibold')
   data=build_font(set(''.join(lines)+'?'),font,34,512,{v:k for k,v in entries.items()})
   count,h,w,height=struct.unpack_from('<IIII',data)
   assert w<=512 and height<=512 and h==34
   prefix+=['static constexpr u8 openingFont%d[]={'%i]
   prefix+=[' '+','.join(map(str,data[n:n+32]))+',' for n in range(0,len(data),32)]
   prefix+=['};']
   extra='openingFont%d,sizeof(openingFont%d)'%(i,i)
   print(code,count,w,height,len(data))
  items.append(' {'+','.join(quoted(s)for s in lines)+','+extra+'}, // '+code)
 path.write_text('\n'.join(prefix+['static constexpr OpeningText portLabels[]={']+items+['};','']),encoding='ascii')

if __name__=='__main__':build(Path(__file__).resolve().parents[1]/'src/notice_text.inc')
