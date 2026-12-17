"""Host tests for the built-in hardware-test application and encoder transport."""
from pathlib import Path
import argparse,os,shutil,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('--sanitize',action='store_true');a=p.parse_args()
r=Path(__file__).resolve().parents[1];t=r/'tests/hardware_test'
cxx=shutil.which(os.environ.get('CXX','g++')) or shutil.which('clang++')
if not cxx:raise SystemExit('Install a host g++ or clang++ to run software tests.')
with tempfile.TemporaryDirectory(prefix='bpc-hw-') as d:
 common=[cxx,'-std=c++17','-g','-Wall','-Wextra','-Wno-unused-parameter','-Wno-misleading-indentation']
 if a.sanitize:common+=['-fsanitize=address,undefined']
 env=os.environ.copy();env.setdefault('ASAN_OPTIONS','detect_leaks=0')
 cases=[('encoder',[t/'encoder.cpp'],[]),
        ('lifecycle',[t/'lifecycle.cpp',r/'src/hardware_test.cpp',r/'src/menu.cpp'],['-I'+str(t/'mocks')]),
        ('board',[t/'board_test.cpp',r/'src/s3_board.cpp',r/'src/battery_service.cpp'],['-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(t/'board_mocks')])]
 for name,src,flags in cases:
  exe=Path(d)/(name+('.exe' if os.name=='nt' else ''))
  subprocess.run(common+flags+['-I'+str(r/'tests/battery/mocks'),'-I'+str(r/'include')]+list(map(str,src))+['-o',str(exe)],check=True)
  subprocess.run([str(exe)],env=env,check=True)
  if name=='board':
   for scenario in ['missing','timer-missing']:subprocess.run([str(exe),scenario],env=env,check=True)
