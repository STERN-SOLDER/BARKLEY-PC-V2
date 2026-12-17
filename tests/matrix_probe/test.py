from pathlib import Path
import tempfile,subprocess,os
r=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='stern-matrix-probe-') as d:
 exe=Path(d)/'test';subprocess.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/matrix_probe/mocks'),'-I'+str(r/'include'),str(r/'tests/matrix_probe/test.cpp'),str(r/'src/matrix_probe.cpp'),'-o',str(exe)],check=True);env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(exe)],check=True,env=env)
