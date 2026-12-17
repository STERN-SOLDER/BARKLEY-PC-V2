"""Current wheel visual contract plus unchanged physical status/boot contracts."""
from pathlib import Path
import subprocess,tempfile,os,json,hashlib,sys
r=Path(__file__).resolve().parents[1];env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
subprocess.run([sys.executable,str(r/'tests/wheel/test_shell.py')],check=True,env=env)
with tempfile.TemporaryDirectory(prefix='stern-wheel-visual-') as d:
 for name,source,extra in [('raster',r/'tests/wheel/render.cpp',[str(Path(d)/'preview.ppm')]),('bar',r/'tests/shell_visuals/bar.cpp',[])]:
  exe=Path(d)/name;subprocess.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/global_services/mocks'),'-I'+str(r/'include'),str(source),'-o',str(exe)],check=True);subprocess.run([str(exe)]+extra,env=env,check=True)
expected=json.loads((r/'tests/shell_visuals/boot_reference_hashes.json').read_text())
for name,digest in expected.items():assert hashlib.sha256((r/name).read_bytes()).hexdigest()==digest
provenance=json.loads((r/'assets/wheel_menu/provenance.json').read_text())
for name,digest in provenance['source_sha256'].items():assert hashlib.sha256((r/'assets/wheel_menu'/name).read_bytes()).hexdigest()==digest
print('PASS exact original boot frames/timing and owner font/rail/logo source identity; new wheel geometry replaces the historical wordmark/list layout')
