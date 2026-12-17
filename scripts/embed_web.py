"""Embed a deterministic, offline gzip page in flash. No downloaded assets."""
from pathlib import Path
import gzip
Import("env")
root = Path(env.subst("$PROJECT_DIR"))
chip=9 if env.BoardConfig().get("build.mcu")=="esp32s3" else 0
html=(root/"web/index.html").read_text(encoding="utf-8").replace("__BPC_CHIP_ID__",str(chip)).replace("__BPC_APP_MAX__",str(0x400000 if chip==9 else 0x140000))
marker="/*__BPC_VIDEO_CONVERTER__*/"
if html.count(marker)!=1:raise RuntimeError("Missing converter source marker")
html=html.replace(marker,(root/"web/video_converter.js").read_text(encoding="utf-8"))
data=gzip.compress(html.encode("utf-8"),compresslevel=9,mtime=0)
text = "#pragma once\n#include <Arduino.h>\nstatic const uint8_t WEB_PAGE[] PROGMEM = {\n"
text += "\n".join(",".join(str(b) for b in data[i:i+24]) + "," for i in range(0,len(data),24))
text += "\n};\nstatic constexpr size_t WEB_PAGE_SIZE = sizeof(WEB_PAGE);\n"
path = root / "include/web_page.h"
if not path.exists() or path.read_text(encoding="utf-8") != text:
    path.write_text(text,encoding="utf-8")
