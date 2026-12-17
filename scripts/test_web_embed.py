"""Reproduce a Windows CP1251 build and validate the real embedded UTF-8 page."""
from pathlib import Path
from unittest.mock import patch
import tempfile,gzip,re
r=Path(__file__).resolve().parents[1]
script=(r/'scripts/embed_web.py').read_text(encoding='utf-8')
html=(r/'web/index.html').read_bytes();converter=(r/'web/video_converter.js').read_bytes()
original_read=Path.read_text;original_write=Path.write_text
def windows_read(self,encoding=None,errors=None):return original_read(self,encoding=encoding or 'cp1251',errors=errors)
def windows_write(self,data,encoding=None,errors=None,**kw):return original_write(self,data,encoding=encoding or 'cp1251',errors=errors,**kw)
with tempfile.TemporaryDirectory(prefix='stern-web-encoding-') as d:
 root=Path(d);(root/'web').mkdir();(root/'include').mkdir();(root/'web/index.html').write_bytes(html);(root/'web/video_converter.js').write_bytes(converter)
 class Env:
  def subst(self,_):return str(root)
  def BoardConfig(self):return {'build.mcu':'esp32s3'}
 with patch.object(Path,'read_text',windows_read),patch.object(Path,'write_text',windows_write):
  def build():exec(compile(script,str(r/'scripts/embed_web.py'),'exec'),{'env':Env(),'Import':lambda _:None})
  build();header=root/'include/web_page.h';before=header.stat().st_mtime_ns;build();assert header.stat().st_mtime_ns==before
  text=header.read_text(encoding='utf-8');raw=bytes(map(int,re.findall(r'\d+',text.split('= {',1)[1].split('};',1)[0])))
  actual=gzip.decompress(raw).decode('utf-8')
  expected=html.decode('utf-8').replace('__BPC_CHIP_ID__','9').replace('__BPC_APP_MAX__','4194304').replace('/*__BPC_VIDEO_CONVERTER__*/',converter.decode('utf-8'))
  assert actual==expected and actual.count('const VideoConverter=')==1 and '/*__BPC_VIDEO_CONVERTER__*/' not in actual
  assert 'Copy SD_CARD_S3/web/converter' not in actual and 'вЂ' not in actual and 'Ã' not in actual
print('PASS actual web embed under Windows CP1251 default: exact UTF8 text/JS, deterministic gzip, single converter source, no stale manual-copy message')
