from pathlib import Path
import subprocess,tempfile,os,sys,ctypes,ctypes.util
from PIL import Image
r=Path(__file__).resolve().parents[1];destination=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path(tempfile.mkdtemp(prefix='stern-qr-'));destination.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='stern-wifi-') as d:
 base=['-g','-O1','-fsanitize=address,undefined'];obj=Path(d)/'qr.o';out=Path(d)/'test'
 subprocess.run(['gcc']+base+['-I'+str(r/'lib/QRCode'),'-c',str(r/'lib/QRCode/qrcode.c'),'-o',str(obj)],check=True)
 subprocess.run(['g++','-std=c++17']+base+['-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/controls/mocks'),'-I'+str(r/'include'),'-I'+str(r/'lib/QRCode'),str(r/'tests/wifi_transfer/render.cpp'),str(obj),'-o',str(out)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out),str(destination)+'/'],check=True,env=env)
                                                                               
import ctypes as c
z=c.CDLL(ctypes.util.find_library('ZXing'))
for n,r,a in [('ZXing_ImageView_new',c.c_void_p,[c.c_void_p,c.c_int,c.c_int,c.c_int,c.c_int,c.c_int]),('ZXing_ReadBarcodes',c.c_void_p,[c.c_void_p,c.c_void_p]),('ZXing_Barcodes_size',c.c_int,[c.c_void_p]),('ZXing_Barcodes_at',c.c_void_p,[c.c_void_p,c.c_int]),('ZXing_Barcode_text',c.c_void_p,[c.c_void_p]),('ZXing_Barcode_isValid',c.c_bool,[c.c_void_p]),('ZXing_Barcodes_delete',None,[c.c_void_p]),('ZXing_ImageView_delete',None,[c.c_void_p]),('ZXing_free',None,[c.c_void_p])]:
 f=getattr(z,n);f.restype=r;f.argtypes=a

def decode(im):
 im=im.convert('L');data=c.create_string_buffer(im.tobytes());view=z.ZXing_ImageView_new(data,im.width,im.height,0x01000000,0,0);result=z.ZXing_ReadBarcodes(view,None);out=[]
 for i in range(z.ZXing_Barcodes_size(result)):
  b=z.ZXing_Barcodes_at(result,i)
  if z.ZXing_Barcode_isValid(b):p=z.ZXing_Barcode_text(b);out.append(c.string_at(p).decode());z.ZXing_free(p)
 z.ZXing_Barcodes_delete(result);z.ZXing_ImageView_delete(view);return out

for f in sorted(destination.glob('qr[0-9]*.ppm'))+[destination/'url.ppm']:
 expected='http://192.168.4.1/' if f.stem=='url' else f.with_suffix('.txt').read_text()
                                                                               
 for scale in [1,3]:
  im=Image.open(f)
  if scale!=1:im=im.resize((320*scale,240*scale),Image.Resampling.NEAREST)
  assert expected in decode(im),(f.name,scale)
print('PASS independent ZXing decode:24 random session passwords + URL, native320x240 and3x; actual circular eyes/gradient/logo pixels')
