from pathlib import Path
import tempfile,subprocess,os,gzip,struct,hashlib,json
r=Path(__file__).resolve().parents[1]
pack=(r/'USB_FIRMWARE/converter_assets.bin').read_bytes()
magic,version,count=struct.unpack_from('<8sII',pack)
assert (magic,version,count)==(b'BPCVCON1',1,4)
last=4096
for i in range(count):
 name,offset,n,original,digest=struct.unpack_from('<24sIII32s',pack,16+68*i)
 name=name.rstrip(b'\0').decode('ascii');compressed=pack[offset:offset+n]
 assert offset>=last and hashlib.sha256(compressed).digest()==digest
 decoded=gzip.decompress(compressed);assert len(decoded)==original and decoded==(r/'SD_CARD_S3/web/converter'/name).read_bytes();last=offset+n
assert last==len(pack)<=0x17e0000
with tempfile.TemporaryDirectory(prefix='stern-converter-pack-') as d:
 exe=Path(d)/'test';t=r/'tests/converter_assets'
 subprocess.run(['g++','-std=c++17','-g','-O1','-fsanitize=address,undefined','-Wno-deprecated-declarations','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(t/'mocks'),'-I'+str(r/'tests/files/mocks'),'-I'+str(r/'include'),str(t/'test.cpp'),str(r/'src/converter_assets.cpp'),'-lcrypto','-o',str(exe)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
 for mode in ['ok','header','bounds','digest']:subprocess.run([str(exe),str(r/'USB_FIRMWARE/converter_assets.bin'),mode],check=True,env=env)
print('PASS converter pack: exact pinned original bytes after decompression; no SD writes; complete USB upload includes data at0x810000')
