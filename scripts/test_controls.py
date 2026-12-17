from pathlib import Path
import subprocess,tempfile,os,sys
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='stern-controls-') as d:
 out=Path(d)/'test';env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
 subprocess.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/controls/mocks'),'-I'+str(r/'include'),str(r/'tests/controls/renderer.cpp'),str(r/'src/music_launch.cpp'),str(r/'src/keyboard_guide.cpp'),'-o',str(out)],check=True)
 subprocess.run([str(out)]+sys.argv[1:],check=True,env=env)
