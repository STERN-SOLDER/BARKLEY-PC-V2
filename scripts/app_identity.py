"""Give the precompiled Arduino app descriptor a checked project identity.

Only version/project_name data in esp_app_desc are changed, before elf2image
computes ELF/image digests. No instructions, addresses or SDK files change.
"""
from pathlib import Path
import struct
import re
from elftools.elf.elffile import ELFFile
from SCons.Script import COMMAND_LINE_TARGETS

Import("env")

roles = {"esp32dev": ("STERN_SHELL_V1", "0.4.1"),
         "image_viewer": ("STERN_IMAGES_V1", "1.0.2"),
         "barkley_s3": ("STERN_SHELL_V1", env.GetProjectOption("custom_app_version", "0.5.4-s3")),
         "barkley_s3_release": ("STERN_SHELL_V1", env.GetProjectOption("custom_app_version", "0.5.4-s3"))}
profile = env.subst("$PIOENV")
if profile in roles:
    role, version = roles[profile]
else:
    role = env.GetProjectOption("custom_app_role", "")
    version = env.GetProjectOption("custom_app_version", "1.0.0")
    if not re.fullmatch(r"STERN_[A-Z0-9_]{1,22}_V1", role) or role in ("STERN_SHELL_V1", "STERN_UPDATER_V1"):
        raise RuntimeError("SD apps require custom_app_role = STERN_NAME_V1; shell uses esp32dev.")
    if len(version.encode()) > 31:
        raise RuntimeError("Application version must fit 31 bytes")
if role != "STERN_SHELL_V1" and any(t.startswith("upload") for t in COMMAND_LINE_TARGETS):
    raise RuntimeError("Build SD apps only; send the exported BIN through Wi-Fi or SD. USB Upload is for esp32dev shell.")

def stamp_identity(source, target, env):
    path = Path(str(target[0]))
    with path.open("rb") as stream:
        elf = ELFFile(stream)
        matches = elf.get_section_by_name(".symtab").get_symbol_by_name("esp_app_desc")
        if not matches or len(matches) != 1:
            raise RuntimeError("Cannot identify the ESP app descriptor")
        symbol = matches[0]
        section = elf.get_section(symbol["st_shndx"])
        offset = section["sh_offset"] + symbol["st_value"] - section["sh_addr"]
        if section["sh_type"] != "SHT_PROGBITS" or symbol["st_size"] != 256:
            raise RuntimeError("Unexpected ESP app descriptor layout")
    data = bytearray(path.read_bytes())
    if struct.unpack_from("<I", data, offset)[0] != 0xABCD5432:
        raise RuntimeError("Invalid ESP app descriptor magic")
    data[offset + 16:offset + 48] = version.encode().ljust(32, b"\0")
    data[offset + 48:offset + 80] = role.encode().ljust(32, b"\0")
    path.write_bytes(data)
    print("STERN OS app identity: %s / %s" % (role, version))

env.Depends("$BUILD_DIR/${PROGNAME}.elf", "$PROJECT_DIR/scripts/app_identity.py")
env.AddPostAction("$BUILD_DIR/${PROGNAME}.elf",
                  env.VerboseAction(stamp_identity, "Stamping ESP app identity"))
