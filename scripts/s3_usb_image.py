"""Stamp and verify only the standalone ESP32-S3 UART diagnostic image.

Classic ESP32 libc/linker patches do not apply to this target. Use the SDK's
S3 linker scripts and the native section-based S3 image generation.
"""
from pathlib import Path
import hashlib
import struct
from elftools.elf.elffile import ELFFile

Import("env")

if env.BoardConfig().get("build.mcu") != "esp32s3":
    raise RuntimeError("S3 USB test must be built for esp32s3")
if env.BoardConfig().get("build.arduino.memory_type") != "opi_opi":
    raise RuntimeError("N32R16V requires the Octal flash / Octal PSRAM SDK")

PROFILE = env.subst("$PIOENV")
DIAGNOSTIC = PROFILE == "barkley_s3_usb"
ROLE = ("BARKLEY_S3_USB_TEST" if DIAGNOSTIC else env.GetProjectOption("custom_app_role")).encode()
VERSION = ("0.1.0" if DIAGNOSTIC else env.GetProjectOption("custom_app_version")).encode()
                                                                   
                                                                            


def stamp(source, target, env):
    path = Path(str(target[0]))
    with path.open("rb") as stream:
        elf = ELFFile(stream)
        symbols = elf.get_section_by_name(".symtab").get_symbol_by_name("esp_app_desc")
        if not symbols or len(symbols) != 1:
            raise RuntimeError("Missing ESP application descriptor")
        symbol = symbols[0]
        section = elf.get_section(symbol["st_shndx"])
        if section["sh_type"] != "SHT_PROGBITS" or symbol["st_size"] != 256:
            raise RuntimeError("Unexpected ESP application descriptor")
        offset = section["sh_offset"] + symbol["st_value"] - section["sh_addr"]
    data = bytearray(path.read_bytes())
    if struct.unpack_from("<I", data, offset)[0] != 0xABCD5432:
        raise RuntimeError("Invalid descriptor magic")
    data[offset + 16:offset + 48] = VERSION.ljust(32, b"\0")
    data[offset + 48:offset + 80] = ROLE.ljust(32, b"\0")
    path.write_bytes(data)


def verify(source, target, env):
    data = Path(str(target[0])).read_bytes()
    if len(data) < 288 or len(data) > int(env.BoardConfig().get("upload.maximum_size")):
        raise RuntimeError("Diagnostic image exceeds app0")
    if data[0] != 0xE9 or struct.unpack_from("<H", data, 12)[0] != 9:
        raise RuntimeError("Image is not ESP32-S3 (chip ID 9)")
    if data[0x50:0x70].rstrip(b"\0") != ROLE or data[23] != 1:
        raise RuntimeError("Diagnostic identity or appended hash is missing")
    if data[0x30:0x50].rstrip(b"\0") != VERSION:
        raise RuntimeError("Application version does not match the selected profile")
    position, checksum = 24, 0xEF
    for _ in range(data[1]):
        if position + 8 > len(data):
            raise RuntimeError("Truncated segment header")
        length = struct.unpack_from("<I", data, position + 4)[0]
        position += 8
        if not length or position + length > len(data):
            raise RuntimeError("Truncated segment")
        for byte in data[position:position + length]:
            checksum ^= byte
        position += length
    checksum_position = position | 15
    if checksum_position + 33 != len(data) or data[checksum_position] != checksum:
        raise RuntimeError("ESP image checksum/length failed")
    if hashlib.sha256(data[:checksum_position + 1]).digest() != data[checksum_position + 1:]:
        raise RuntimeError("ESP image SHA256 failed")
    if data[3] >> 4 != 5:
        raise RuntimeError("N32R16V image must declare 32 MB flash")
    elf_path = Path(env.subst("$BUILD_DIR/${PROGNAME}.elf"))
    if data[0xB0:0xD0] != hashlib.sha256(elf_path.read_bytes()).digest():
        raise RuntimeError("App descriptor ELF SHA256 mismatch")
    with elf_path.open("rb") as stream:
        symbols = ELFFile(stream).get_section_by_name(".symtab")
        if not DIAGNOSTIC and not symbols.get_symbol_by_name("_ZN8SystemUI4pollEv"):
            raise RuntimeError("Missing mandatory SystemUI battery service. Link system_ui.cpp and use SystemUI::Frame in the application loop.")
        if not DIAGNOSTIC and not any(s.name.startswith("_ZN14BatteryService6updateE") for s in symbols.iter_symbols()):
            raise RuntimeError("Missing mandatory BatteryService charge latch. Link battery_service.cpp in every compatible S3 application.")
        if not DIAGNOSTIC and not symbols.get_symbol_by_name("_ZN14NetworkService4pollEv"):
            raise RuntimeError("Missing mandatory NetworkService. Link network_service.cpp and clock_service.cpp.")
                                                                           
                                                                             
        if not DIAGNOSTIC and not symbols.get_symbol_by_name("_ZN14SystemSettings3getEv"):
            raise RuntimeError("Missing mandatory shared settings reader. Link system_settings.cpp.")
        if env.GetProjectOption("custom_gba_dynarec", "no") == "yes":
                                                                              
                                                                                       
            for required in ("execute_arm", "execute_arm_translate", "xj_exec_alloc_psram",
                             "esp_mmu_map", "esp_cache_msync", "stern_gba_jit_begin",
                             "stern_gba_jit_sync", "stern_gba_jit_check",
                             "xt_fast_ld_u8", "xt_fast_st_u8"):
                entries = symbols.get_symbol_by_name(required)
                if not entries or not entries[0]["st_value"]:
                    raise RuntimeError("Dynarec firmware missing required implementation: " + required)
            if ROLE != b"STERN_GBA_PLAYER_V1":
                raise RuntimeError("Executable PSRAM profile is reserved for the GBA application")
            print("GBA Dynarec: translator/interpreter/MMU/cache/assembly linkage PASS (not a hardware test)")
        for name in ("memcpy", "memset"):
            entries = symbols.get_symbol_by_name(name)
            if not entries:
                raise RuntimeError("Missing critical libc symbol: " + name)
            address = entries[0]["st_value"]
            if not (0x40000000 <= address < 0x40080000 or 0x40370000 <= address < 0x403E0000):
                raise RuntimeError(name + " must be in S3 ROM/IRAM")
    print("S3 image: chip=ESP32-S3, identity/checksum/SHA256 PASS")


env.Depends("$BUILD_DIR/${PROGNAME}.elf", "$PROJECT_DIR/scripts/s3_usb_image.py")
if DIAGNOSTIC:
    env.AddPostAction("$BUILD_DIR/${PROGNAME}.elf", env.VerboseAction(stamp, "Stamping S3 diagnostic identity"))
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", env.VerboseAction(verify, "Verifying S3 diagnostic image"))
