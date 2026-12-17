"""Host-only input tests; never flashes hardware or touches SD files."""
from pathlib import Path
import argparse, os, shutil, subprocess, tempfile
p=argparse.ArgumentParser();p.add_argument('--sanitize',action='store_true');args=p.parse_args()
root=Path(__file__).resolve().parents[1]
cxx=shutil.which(os.environ.get('CXX','g++')) or shutil.which('clang++')
if not cxx:raise SystemExit('Install g++ or clang++ for host tests. Firmware builds still use PlatformIO.')
with tempfile.TemporaryDirectory(prefix='bpc-input-') as directory:
    common=[cxx,'-std=c++11','-g','-Wall','-Wextra','-Wno-unused-parameter']
    if args.sanitize:common+=['-fsanitize=address,undefined']
    tests=root/'tests/input_rev5'
    source=(root/'src/main.cpp').read_text()
    poll=source[source.index('void pollKeys(bool ui) {'):source.index('void pollSerial(bool ui) {')]
    shell=Path(directory)/'shell.cpp'
    shell.write_text((tests/'shell_prefix.h').read_text()+poll+(tests/'shell_suffix.cpp').read_text())
    for name,sources,flags in [
        ('engine',[tests/'engine_test.cpp'],[]),
        ('shell',[shell,root/'src/keypad.cpp'],['-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(tests/'mocks')]),
        ('app_console',[tests/'app_console_test.cpp',root/'src/keypad.cpp'],['-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(tests/'mocks')]),
        ('auto_driver',[tests/'auto_driver_test.cpp',root/'src/keypad.cpp'],['-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(tests/'mocks')]),
        ('gpio_driver',[tests/'gpio_driver_test.cpp',root/'src/keypad.cpp'],['-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(tests/'mocks')]),
        ('driver',[tests/'driver_test.cpp',root/'src/keypad.cpp'],['-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(tests/'mocks')])]:
        binary=Path(directory)/(name+('.exe' if os.name=='nt' else ''))
        subprocess.run(common+flags+['-I'+str(root/'include')]+[str(x) for x in sources]+['-o',str(binary)],check=True)
        run_env=os.environ.copy();run_env.setdefault('ASAN_OPTIONS','detect_leaks=0')
        subprocess.run([str(binary)],env=run_env,check=True)
