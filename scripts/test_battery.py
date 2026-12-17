from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='bpc-battery-') as d:
 out=Path(d)/'ledger'
 cmd=['g++','-std=c++17','-g','-Wall','-Wextra','-Wno-misleading-indentation','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/power_ui/mocks'),'-I'+str(r/'tests/battery/mocks'),'-I'+str(r/'include'),str(r/'tests/battery/ledger_test.cpp'),'-o',str(out)]
 subprocess.run(cmd,check=True);env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(out)],check=True,env=env)

 out=Path(d)/'ui'
 cmd=['g++','-std=c++17','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/hardware_test/mocks'),'-I'+str(r/'include'),str(r/'tests/battery/ui_test.cpp'),str(r/'src/battery_app.cpp'),'-o',str(out)]
 subprocess.run(cmd,check=True);subprocess.run([str(out)],check=True,env=env)
