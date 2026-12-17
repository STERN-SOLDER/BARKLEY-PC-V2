"""Build a local libc whose cache-critical members carry explicit RAM sections.

Only ELF section names change; instructions, symbols and relocations remain
unchanged. The SDK's .iram1/.dram1 rules then place these sections independently
of archive/member filename matching. Installed toolchain files stay untouched.
"""
from pathlib import Path
import fnmatch
import hashlib
import json
import os
import re
import shutil
import subprocess
from elftools.elf.elffile import ELFFile

REVISION = 1

def run(arguments, cwd=None):
    result = subprocess.run([str(arg) for arg in arguments], cwd=cwd,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            text=True, encoding="utf-8", errors="replace")
    if result.returncode:
        raise RuntimeError("libc preparation failed: " + result.stderr.strip())
    return result.stdout

def prepare(original, ar, objcopy, sdk_sections, output_directory):
    original = Path(original).resolve()
    ar = Path(ar).resolve()
    objcopy = Path(objcopy).resolve()
    output_directory = Path(output_directory).resolve()
    output_directory.mkdir(parents=True, exist_ok=True)
    output = output_directory / "libc.a"
    stamp = output_directory / "prepared.json"
    fingerprint = hashlib.sha256(
        original.read_bytes() + sdk_sections.encode("utf-8") + str(REVISION).encode("ascii")
    ).hexdigest()
    if output.exists() and stamp.exists():
        metadata = json.loads(stamp.read_text(encoding="utf-8"))
        if metadata.get("fingerprint") == fingerprint:
            return output, metadata["code_members"], metadata["data_members"]

    rules = re.findall(r"\*libc\.a:([^\s()]+)\(([^)]*)\)", sdk_sections)
    code_patterns = {pattern for pattern, sections in rules if ".text" in sections or ".literal" in sections}
    data_patterns = {pattern for pattern, sections in rules if ".rodata" in sections or ".srodata" in sections}
                                                                               
    for name in ("memcpy", "memset", "memmove", "memcmp", "strlen", "strcmp", "strcat", "itoa"):
        code_patterns.update(("lib_a-" + name + ".*", "libc_a-" + name + ".*", name + ".*"))
    for name in ("ctype_", "impure"):
        data_patterns.update(("lib_a-" + name + ".*", "libc_a-" + name + ".*", name + ".*"))
    if len(code_patterns) < 10:
        raise RuntimeError("Cannot identify SDK cache-safe libc members")

    members = [name.strip() for name in run([ar, "t", original]).splitlines() if name.strip()]
    code = {name for name in members if any(fnmatch.fnmatchcase(name, pat) for pat in code_patterns)}
    data = {name for name in members if any(fnmatch.fnmatchcase(name, pat) for pat in data_patterns)}
    selected = sorted(code | data)
    if not any("memset" in name for name in code) or not any("memcpy" in name for name in code):
        raise RuntimeError("Toolchain libc does not contain the expected memory functions")
    work = output_directory / "members"
    if work.exists():
        shutil.rmtree(work)
    work.mkdir()
    for name in selected:
        if Path(name).name != name or "/" in name or "\\" in name:
            raise RuntimeError("Unexpected archive member name")
                                                                           
    for first in range(0, len(selected), 12):
        run([ar, "x", original] + selected[first:first + 12], cwd=work)
    patched = []
    for name in selected:
        source = work / name
        renamed = work / ("patched-" + name)
        options = []
        tag = re.sub(r"[^A-Za-z0-9_]", "_", name)
        with source.open("rb") as stream:
            elf = ELFFile(stream)
            for index, section in enumerate(elf.iter_sections()):
                old = section.name
                if name in code and (old == ".text" or old.startswith(".text.") or
                                     old == ".literal" or old.startswith(".literal.")):
                    new = ".iram1.stern_libc." + tag + "." + str(index)
                elif name in data and (old in (".rodata", ".sdata2", ".srodata") or
                                       old.startswith((".rodata.", ".sdata2.", ".srodata."))):
                    new = ".dram1.stern_libc." + tag + "." + str(index)
                else:
                    continue
                options.extend(["--rename-section", old + "=" + new])
        if options:
            run([objcopy] + options + [source, renamed])
                                                                      
            os.replace(renamed, source)
            patched.append(source)
    temporary = output_directory / "libc.preparing.a"
    shutil.copyfile(original, temporary)
    for first in range(0, len(patched), 10):
        run([ar, "r", temporary] + patched[first:first + 10])
    run([ar, "s", temporary])
    os.replace(temporary, output)
    stamp.write_text(json.dumps({"fingerprint": fingerprint, "code_members": len(code),
                                 "data_members": len(data)}, indent=2), encoding="utf-8")
    return output, len(code), len(data)
