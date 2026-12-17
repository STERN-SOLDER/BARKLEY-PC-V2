"""Prepare a local libc with explicit IRAM/DRAM section placement.

Installed toolchain/SDK files are never modified. A local SDK linker script
retains its memory regions and adds checks; critical libc objects carry .iram1
and .dram1 sections so archive/member path matching is no longer required.
"""
from pathlib import Path
import os
import re
import sys

Import("env")

if env.BoardConfig().get("build.mcu") != "esp32":
    raise RuntimeError("This memory layout fix is for classic ESP32 only")

framework = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32"))
original = framework / "tools" / "sdk" / "esp32" / "ld" / "sections.ld"
source = original.read_text(encoding="utf-8")
sys.path.insert(0, str(Path(env.subst("$PROJECT_DIR")) / "scripts"))
from libc_iram import prepare

toolchain = Path(env.PioPlatform().get_package_dir("toolchain-xtensa-esp32"))
suffix = ".exe" if os.name == "nt" else ""
ar = toolchain / "bin" / ("xtensa-esp32-elf-ar" + suffix)
objcopy = toolchain / "bin" / ("xtensa-esp32-elf-objcopy" + suffix)
libc = toolchain / "xtensa-esp32-elf" / "lib" / "no-rtti" / "libc.a"
patched, code_count, data_count = prepare(
    libc, ar, objcopy, source, Path(env.subst("$BUILD_DIR")) / "stern_libc"
)
env.Prepend(LIBPATH=[str(patched.parent)])
print("STERN OS: explicit libc RAM sections applied (%d code / %d data members)" %
      (code_count, data_count))

                                                                              
                                                                                
source, changed = re.subn(r"\*libc\.a:([^\s()]+)", r"*\1", source)
if changed < 10 or "*lib_a-memset.*(.literal" not in source:
    raise RuntimeError("Unsupported SDK sections.ld; refusing an unverified layout")
source = source.replace("ENTRY(call_start_cpu0);", "ENTRY(call_start_cpu0);\n__stern_memory_layout_version = 1;")
source += '''
ASSERT(memset >= 0x40000000 && memset < 0x400A0000,
       "STERN OS: memset must be in ROM/IRAM, not cached flash")
ASSERT(memcpy >= 0x40000000 && memcpy < 0x400A0000,
       "STERN OS: memcpy must be in ROM/IRAM, not cached flash")
'''

directory = Path(env.subst("$BUILD_DIR")) / "stern_ld"
directory.mkdir(parents=True, exist_ok=True)
output = directory / "sections.ld"
source = "/* STERN OS: libc member placement; upstream license follows. */\n" + source
if not output.exists() or output.read_text(encoding="utf-8") != source:
    output.write_text(source, encoding="utf-8")

                                                                               
                                                                       
env.Prepend(LIBPATH=[str(directory.resolve())])
print("STERN OS: SDK libc placement rules applied (%d selectors)" % changed)
