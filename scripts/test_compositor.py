from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1];t=r/'tests/compositor'
with tempfile.TemporaryDirectory(prefix='bpc-compositor-') as d:
 out=Path(d)/'test';subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-I'+str(t/'mocks'),'-I'+str(r/'include'),str(t/'capture.cpp'),str(r/'src/system_tft.cpp'),'-o',str(out)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],check=True,env=env)
