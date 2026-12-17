"""Inspect the linked image, independently of ELF section/image conversion."""
from pathlib import Path
from elftools.elf.elffile import ELFFile

CRITICAL_CODE = {
    "memset", "__memset_aux", "memcpy", "__memcpy_aux", "memmove", "memcmp",
    "strlen", "strcmp", "strcat", "itoa",
}
CRITICAL_DATA = {"_ctype_", "_impure_ptr", "_global_impure_ptr"}

def check_file(filename, verbose=True):
    found = {}
    problems = []
    with Path(filename).open("rb") as stream:
        elf = ELFFile(stream)
        symbols = elf.get_section_by_name(".symtab")
        if symbols is None:
            raise RuntimeError("ELF has no symbol table; memory placement not verified")
        for symbol in symbols.iter_symbols():
            name = symbol.name
            if name not in CRITICAL_CODE | CRITICAL_DATA | {"__stern_memory_layout_version"}:
                continue
            if symbol["st_shndx"] == "SHN_UNDEF":
                continue
            address = int(symbol["st_value"])
            found[name] = address
            if name == "__stern_memory_layout_version":
                continue
            if name in CRITICAL_CODE:
                                                                          
                safe = 0x40000000 <= address < 0x400A0000
            else:
                safe = 0x3FF80000 <= address < 0x40000000
            if not safe:
                problems.append("%s=0x%08x" % (name, address))
    for required in ("memset", "memcpy"):
        if required not in found:
            problems.append("missing " + required)
    if found.get("__stern_memory_layout_version") != 1:
        problems.append("project memory layout was not applied")
    if problems:
        raise RuntimeError(
            "UNSAFE ESP32 MEMORY LAYOUT: " + ", ".join(problems) +
            ". Image generation/upload stopped. Run Clean and check the memory-layout script."
        )
    if verbose:
        detail = " ".join("%s=0x%08x" % (name, found[name])
                          for name in ("memset", "memcpy", "memcmp", "strlen") if name in found)
        print("STERN OS memory check: PASS / " + detail)
    return found
