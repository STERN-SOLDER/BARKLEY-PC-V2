from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='stern-video-') as d:
 p=Path(d);source=p/'clip.avi';silent=p/'silent.avi';pcm=p/'sound.pcm'
 common=['ffmpeg','-hide_banner','-loglevel','error','-y']
 subprocess.run(common+['-f','lavfi','-i','testsrc2=size=320x240:rate=15','-f','lavfi','-i','sine=frequency=997:sample_rate=22050','-t','12','-c:v','mjpeg','-huffman','default','-q:v','5','-pix_fmt','yuvj420p','-c:a','pcm_s16le','-ac','1',str(source)],check=True)
 subprocess.run(common+['-i',str(source),'-vn','-c:a','copy','-f','s16le',str(pcm)],check=True)
 subprocess.run(common+['-f','lavfi','-i','color=c=blue:size=320x240:rate=10','-t','2','-c:v','mjpeg','-huffman','default','-q:v','5','-pix_fmt','yuvj420p',str(silent)],check=True)
 exe=p/'test';subprocess.run(['g++','-std=c++17','-g','-O1','-fsanitize=address,undefined','-I'+str(r/'include'),str(r/'tests/video/avi_test.cpp'),'-o',str(exe)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(exe),str(source),str(pcm),str(silent)],check=True,env=env)
 if (r/'tests/video/frontend.cpp').exists():
  exe=p/'frontend';subprocess.run(['g++','-std=c++17','-g','-O1','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-I'+str(r/'tests/video/mocks'),'-I'+str(r/'include'),str(r/'tests/video/frontend.cpp'),str(r/'src/system_settings.cpp'),'-o',str(exe)],check=True);subprocess.run([str(exe),str(source)],check=True,env=env)

with tempfile.TemporaryDirectory(prefix='stern-video-raster-') as d:
 exe=Path(d)/'test';subprocess.run(['g++','-std=c++17','-g','-O1','-fsanitize=address,undefined','-I'+str(r/'include'),'-I'+str(r/'tests/controls/mocks'),str(r/'tests/video/loading.cpp'),'-o',str(exe)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';subprocess.run([str(exe)],check=True,env=env)
