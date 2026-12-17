from pathlib import Path
import tempfile,subprocess,os
r=Path(__file__).resolve().parents[1];t=r/'tests/files'
with tempfile.TemporaryDirectory(prefix='stern-files-') as d:
 out=Path(d)/'test';subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-Wno-deprecated-declarations','-I'+str(t/'mocks'),'-I'+str(r/'include'),str(t/'store.cpp'),'-lcrypto','-o',str(out)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out),str(Path(d)/'sd')],check=True,env=env)
 out=Path(d)/'removal';subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-I'+str(t/'mocks'),'-I'+str(r/'include'),str(t/'removal.cpp'),'-o',str(out)],check=True)
 subprocess.run([str(out),str(Path(d)/'remove-sd')],check=True,env=env)
