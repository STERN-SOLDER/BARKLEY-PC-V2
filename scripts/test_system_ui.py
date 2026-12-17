from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1];t=r/'tests/system_ui'
with tempfile.TemporaryDirectory(prefix='bpc-system-ui-') as d:
 out=Path(d)/'test';cmd=['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(t/'mocks'),'-I'+str(r/'include'),str(t/'service_test.cpp'),str(r/'src/system_settings.cpp'),'-o',str(out)]
 subprocess.run(cmd,check=True);env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],check=True,env=env)
