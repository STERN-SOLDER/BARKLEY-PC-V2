"""Stop the build before producing a BIN if critical libc is in cached flash."""
from pathlib import Path
import sys

Import("env")
sys.path.insert(0, str(Path(env.subst("$PROJECT_DIR")) / "scripts"))
from memory_guard import check_file

                                                                            
                                                                   
env.Depends("$BUILD_DIR/${PROGNAME}.elf", [
    "$BUILD_DIR/stern_ld/sections.ld",
    "$PROJECT_DIR/scripts/check_memory.py",
    "$PROJECT_DIR/scripts/memory_guard.py",
    "$PROJECT_DIR/scripts/fix_memory_layout.py",
    "$PROJECT_DIR/scripts/libc_iram.py",
    "$BUILD_DIR/stern_libc/libc.a",
])

def verify_memory(source, target, env):
    check_file(str(target[0]))
    return 0

env.AddPostAction(
    "$BUILD_DIR/${PROGNAME}.elf",
    env.VerboseAction(verify_memory, "Checking ESP32 cache-safe memory layout"),
)
