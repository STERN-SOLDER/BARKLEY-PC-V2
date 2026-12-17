from pathlib import Path
import os, subprocess, tempfile
r=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix="stern-images-") as d:
    binary=Path(d)/"test"
    subprocess.run(["g++","-std=c++17","-O1","-g","-fsanitize=address,undefined","-DCONFIG_IDF_TARGET_ESP32S3=1","-I"+str(r/"tests/shared/mocks"),"-I"+str(r/"include"),str(r/"tests/images/frontend.cpp"),str(r/"src/image_decode.cpp"),str(r/"src/system_settings.cpp"),"-o",str(binary)],check=True)
    env=os.environ.copy();env["ASAN_OPTIONS"]="detect_leaks=0"
    subprocess.run([str(binary)],check=True,env=env)
