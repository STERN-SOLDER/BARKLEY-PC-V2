from pathlib import Path
import subprocess,os,tempfile,sys
r=Path(__file__).resolve().parents[2];env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
for name in ['test_api.py','test_ui.py']:subprocess.run([sys.executable,str(r/'tests/keyboard_modes'/name)],check=True,env=env)
with tempfile.TemporaryDirectory(prefix='stern-keyboard-') as d:
 for name in ['model','renderer']:
  exe=Path(d)/name;flags=['g++','-std=c++17','-g','-fsanitize=address,undefined','-I'+str(r/'include')]
  if name=='renderer':flags+=['-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'lib/TFT_eSPI/Fonts')];flags.insert(1,'-I'+str(r/'tests/keyboard_modes/mocks'))
  subprocess.run(flags+[str(r/'tests/keyboard_modes'/(name+'.cpp')),'-o',str(exe)],check=True)
  subprocess.run([str(exe)]+([d] if name=='renderer' else []),check=True,env=env)
subprocess.run(['node',str(r/'tests/web/keyboard.cjs'),str(r/'web/index.html')],check=True)
