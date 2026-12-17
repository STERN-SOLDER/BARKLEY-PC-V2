from pathlib import Path
import subprocess,tempfile,os
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='stern-loader-') as d:
 out=Path(d)/'test';subprocess.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-Wno-deprecated-declarations','-I'+str(r/'tests/app_loader/mocks'),'-I'+str(r/'tests/files/mocks'),'-I'+str(r/'tests/shared/image_mocks'),'-I'+str(r/'include'),str(r/'tests/app_loader/test.cpp'),str(r/'src/app_loader.cpp'),str(r/'src/sd_apps.cpp'),'-lcrypto','-o',str(out)],check=True);env=os.environ.copy();env['ASAN_OPTIONS']='detect_leaks=0';
 for app,role in [('mp3_player','STERN_MP3_PLAYER_V1'),('images','STERN_IMAGES_V1'),('video_player','STERN_VIDEO_PLAYER_V1')]:subprocess.run([str(out),str(r/'SD_CARD_S3/apps'/(app+'.bin')),app,role],check=True,env=env)
