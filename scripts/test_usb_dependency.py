"""Exercise actual esptool4 without globally installed intelhex (no hardware)."""
from pathlib import Path
import os,sys,subprocess,tempfile,shutil,zipfile,hashlib
r=Path(__file__).resolve().parents[1]
if len(sys.argv)!=2:raise SystemExit('Pass the root of a test esptool4 install with its intelhex copy removed.')
sdk=Path(sys.argv[1]).resolve();entry=sdk/'esptool.py';loader=r/'USB_FIRMWARE/flash_fast.py';wheel=r/'USB_FIRMWARE/python_deps/intelhex-2.3.0-py2.py3-none-any.whl'
assert entry.exists() and not (sdk/'intelhex').exists()
def run(args,ok=True,env=None):
 result=subprocess.run([sys.executable]+list(map(str,args)),capture_output=True,text=True,env=env,timeout=30)
 text=result.stdout+result.stderr
 assert (result.returncode==0)==ok,(result.returncode,text)
 return text
base=os.environ.copy();base.pop('PYTHONPATH',None)
                                                                      
text=run(['-S',entry,'version'],False,base);assert "No module named 'intelhex'" in text
                                                                                
assert '4.9.0' in run(['-I',loader,'--bpc-esptool',entry,'version'])
text=run(['-I',loader,'--bpc-esptool',entry,'--chip','esp32s3','image_info',r/'USB_FIRMWARE/stern_os.bin'])
assert 'Checksum' in text and 'valid' in text.lower()
                                                                          
env=base.copy();env['PYTHONPATH']=str(wheel)
assert '4.9.0' in run(['-S',entry,'version'],env=env)
assert 'elf2image' in run(['-S',entry,'elf2image','--help'],env=env)
with tempfile.TemporaryDirectory(prefix='USB upload with spaces ') as d:
 root=Path(d);copy=root/'flash_fast.py';shutil.copyfile(loader,copy)
 text=run(['-I',copy,'--bpc-esptool',entry,'version'],False);assert 'Missing bundled intelhex' in text and 'Traceback' not in text
 (root/'python_deps').mkdir();local=root/'python_deps'/wheel.name;local.write_bytes(b'damaged wheel')
 text=run(['-I',copy,'--bpc-esptool',entry,'version'],False);assert 'checksum failed' in text
 shutil.copyfile(wheel,local);assert '4.9.0' in run(['-I',copy,'--bpc-esptool',entry,'version'])
 installed=root/'existing site';installed.mkdir()
 with zipfile.ZipFile(wheel) as z:
  for item in z.namelist():
   if item.startswith('intelhex/') and not item.endswith('/'):z.extract(item,installed)
 code='import sys,importlib.util;sys.path.insert(0,'+repr(str(installed))+');s=importlib.util.spec_from_file_location("fast",'+repr(str(loader))+');m=importlib.util.module_from_spec(s);s.loader.exec_module(m);m.load_esptool('+repr(str(entry))+');import intelhex;assert intelhex.__file__.startswith('+repr(str(installed))+');assert '+repr(str(wheel))+' not in sys.path'
 run(['-I','-c',code])
print('PASS actual esptool4.9 CLI: exact missing-intelhex failure reproduced; offline wrapper/import/image checksum and native elf2image entry fixed; existing installed module retained; path spaces and missing/corrupt dependency checked; no serial connection, pip, SDK edits or firmware rebuild')
