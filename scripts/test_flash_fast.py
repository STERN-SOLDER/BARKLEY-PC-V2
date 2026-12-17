from pathlib import Path
from types import SimpleNamespace
import importlib.util,io,hashlib,tempfile,contextlib
root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('fast',root/'USB_FIRMWARE/flash_fast.py');fast=importlib.util.module_from_spec(spec);spec.loader.exec_module(fast)
data=(root/'USB_FIRMWARE/converter_assets.bin').read_bytes()
class Device:
 CHIP_NAME='ESP32-S3';secure_download_mode=False
 def __init__(self,digest=None,fail=False):self.digest=digest;self.fail=fail;self.calls=[]
 def flash_md5sum(self,address,size):
  self.calls.append((address,size));assert address==0x810000 and size==len(data)
  if self.fail:raise RuntimeError('injected transport error')
  return self.digest
for matched in [False,True]:
 app=io.BytesIO(b'firmware');assets=io.BytesIO(data);args=SimpleNamespace(addr_filename=[(0x10000,app),(0x810000,assets)],erase_all=False)
 device=Device(hashlib.md5(data).hexdigest() if matched else '0'*32)
 result=fast.select_images(device,args)
 assert result==([(0x10000,app)] if matched else args.addr_filename)
 assert app.tell()==0 and assets.tell()==0 and len(device.calls)==1
 for option in ['erase_all','encrypt','secure_download_mode']:
  args=SimpleNamespace(addr_filename=[(0x10000,app),(0x810000,assets)],erase_all=False)
  if option=='secure_download_mode':device.secure_download_mode=True
  else:setattr(args,option,True)
  device.calls=[];assert fast.select_images(device,args)==args.addr_filename and not device.calls
  device.secure_download_mode=False
args=SimpleNamespace(addr_filename=[(0x10000,app),(0x810000,assets)],erase_all=False)
assert fast.select_images(Device(fail=True),args)==args.addr_filename
assert fast.select_images(Device(),SimpleNamespace(addr_filename=[(0x10000,app)],erase_all=False))==[(0x10000,app)]
class Env(dict):
 def __init__(self,p):super().__init__(PIOENV='barkley_s3');self.root=p;self.ops=[]
 def subst(self,name):return str(self.root) if name=='$PROJECT_DIR' else '/path with spaces/esptool.py'
 def Append(self,**kw):self.ops.append(('append',kw))
 def Prepend(self,**kw):self.ops.append(('prepend',kw))
 def Replace(self,**kw):self.ops.append(('replace',kw))
 def PrependENVPath(self,key,value):self.ops.append(('environment',{key:value}))
with tempfile.TemporaryDirectory(prefix='stern-no-sd-') as d:
 path=Path(d);env=Env(path);code=(root/'scripts/converter_flash.py').read_text();exec(compile(code,'converter_flash.py','exec'),{'Import':lambda *_:None,'env':env});assert not env.ops and not (path/'SD_CARD_S3').exists()
 (path/'USB_FIRMWARE').mkdir();(path/'USB_FIRMWARE/converter_assets.bin').write_bytes(b'prebuilt supplied image')
 env=Env(path);exec(compile(code,'converter_flash.py','exec'),{'Import':lambda *_:None,'env':env});assert any(op[0]=='replace' and op[1].get('UPLOADER','').endswith('/USB_FIRMWARE/flash_fast.py') for op in env.ops);assert not (path/'SD_CARD_S3').exists()
 (path/'USB_FIRMWARE/python_deps').mkdir();(path/'USB_FIRMWARE/python_deps/intelhex-2.3.0-py2.py3-none-any.whl').write_bytes(b'fixture')
 env=Env(path);exec(compile(code,'converter_flash.py','exec'),{'Import':lambda *_:None,'env':env});assert any(op[0]=='environment' and 'PYTHONPATH' in op[1] for op in env.ops)
print('PASS fast USB path: actual supplied10MB image/device MD5 match skips ONLY converter; new device/mismatch/error writes it; firmware preserved; erase/encryption/security never skipped; one device connection; normal Build does not read/pack SD files and works without assets')
