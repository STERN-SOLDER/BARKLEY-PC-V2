"""Host-only validation of the real speaker player, decoder and output lifecycle."""
from pathlib import Path
import tempfile,subprocess,shutil,os
r=Path(__file__).resolve().parents[1];t=r/'tests/mp3_s3'
with tempfile.TemporaryDirectory(prefix='mp3-s3-') as d:
 p=Path(d);sample=p/'sample.mp3'
 subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-f','lavfi','-i','sine=frequency=997:duration=3:sample_rate=48000','-ac','2','-c:a','libmp3lame','-b:a','128k',str(sample)],check=True)
 base=['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-DCONFIG_IDF_TARGET_ESP32S3=1','-DBPC_MP3_RING_CAPACITY=16384','-I'+str(t/'mocks'),'-I'+str(r/'include'),'-I'+str(r/'lib/minimp3')]
 binary=p/'player';subprocess.run(base+[str(t/'player_test.cpp'),str(r/'src/system_settings.cpp'),str(r/'src/apps/mp3_s3/mp3_engine.cpp'),str(r/'src/apps/mp3_s3/mp3_spectrum.cpp'),'-o',str(binary)],check=True)
 env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0'
 subprocess.run([str(binary),str(sample)],check=True,env=env)
 subprocess.run([str(binary),str(sample),'audio-failure'],check=True,env=env)
 backend=p/'backend'
 subprocess.run(base+[str(t/'backend_test.cpp'),str(r/'src/apps/mp3_s3/mp3_speaker.cpp'),'-o',str(backend)],check=True)
 subprocess.run([str(backend)],check=True,env=env)
