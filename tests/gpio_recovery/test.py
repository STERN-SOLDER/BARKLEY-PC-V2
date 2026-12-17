from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='gpio-recovery-') as d:
 out=Path(d)/'test';subprocess.run(['g++','-std=c++11','-O1','-g','-fsanitize=address,undefined','-I'+str(r/'include'),str(r/'tests/gpio_recovery/test.cpp'),'-o',str(out)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],check=True,env=env)
