from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1];t=r/'tests/power_ui'
with tempfile.TemporaryDirectory(prefix='bpc-power-') as d:
 base=['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(t/'mocks'),'-I'+str(r/'tests/battery/mocks'),'-I'+str(r/'include')]
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
 for name,sources in [('icon',[t/'icon_test.cpp']),('sleep',[t/'sleep_test.cpp',r/'src/sleep_service.cpp',r/'src/sleep_screen.cpp',r/'src/battery_service.cpp'])]:
  out=Path(d)/name;subprocess.run(base+list(map(str,sources))+['-o',str(out)],check=True);subprocess.run([str(out)],check=True,env=env)
