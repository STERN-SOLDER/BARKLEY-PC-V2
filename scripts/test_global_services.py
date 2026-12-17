from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1];t=r/'tests/global_services'
with tempfile.TemporaryDirectory(prefix='stern-global-') as d:
 exe=Path(d)/'core'
 subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(t/'mocks'),'-I'+str(r/'include'),str(t/'core.cpp'),'-o',str(exe)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(exe)],env=env,check=True)

with tempfile.TemporaryDirectory(prefix='stern-global-ui-') as d:
 for name,flags,sources in [
  ('network_ui',['-I'+str(r/'tests/hardware_test/mocks')],[t/'network_ui.cpp',r/'src/network_app.cpp']),
  ('led',['-I'+str(t/'mocks')],[t/'led.cpp']),
  ('clock',['-I'+str(t/'mocks'),'-I'+str(r/'tests/battery/mocks')],[t/'clock.cpp'])]:
  exe=Path(d)/name
  subprocess.run(['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1']+flags+['-I'+str(r/'include')]+list(map(str,sources))+['-o',str(exe)],check=True)
  subprocess.run([str(exe)],env=env,check=True)
