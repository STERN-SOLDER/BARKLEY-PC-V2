from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='stern-appboot-') as d:
 out=Path(d)/'test'
 subprocess.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/app_boot/mocks'),'-I'+str(r/'tests/app_loader/mocks'),'-I'+str(r/'tests/files/mocks'),'-I'+str(r/'tests/shared/image_mocks'),'-I'+str(r/'include'),str(r/'tests/app_boot/test.cpp'),str(r/'src/app_boot.cpp'),'-o',str(out)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],check=True,env=env)
