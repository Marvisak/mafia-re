"""A copy of a VC6 LINK.EXE that sorts with VC6's qsort, whatever Windows it runs on.

LINK sorts each DLL's import slots, and every live function COMDAT before folding identical ones, with the `qsort` of
the msvcrt.dll it imports. That sort isn't stable, so the order of equal entries is the algorithm's: an import table's
order within each DLL, and which copy of a folded group survives (the first in the sorted order). Windows 2000's
msvcrt.dll has VC6's qsort (`qsort.c`, which swaps the middle element to the front); later versions changed it.
LS3DF.dll's, IJoy.dll's and the Russian and Czech setups' originals were linked with VC6's, rw_data's, Game.exe's and
the other setups' with the newer one, which current Windows still has.

This writes, into the output directory:

- `MSVCRQ.dll`: every function and variable the given LINK.EXE imports from MSVCRT.dll, forwarded to the system's
  msvcrt.dll (`name=msvcrt.name`; a decorated C++ name, which a forwarder can't spell, through MSVCRT.LIB's import
  thunk), but `qsort`, which is `qsort.obj` from the toolchain's own LIBC.LIB;
- `LINK.EXE`: a copy of the given one whose import of `MSVCRT.dll` names `MSVCRQ.dll` (the same length) instead;
- next to it, the DLLs LINK loads from its own folder before PATH, where they sit next to the given LINK.EXE
  (VC6 RTM's `VC98/Bin` has them all; SP5's are in `Common/MSDev98/Bin`, on PATH).

The shim is built with the given toolchain's LINK and libraries; LIB, LINK and their DLLs must be on PATH (the
CMake presets' environment). The CMake build runs it at configure time (`CMakeLists.txt`), for each target whose
original was linked with VC6's qsort (`LINKER_TYPE`).

    .venv/Scripts/python tools/linkq.py 3rdparty/msvc600_sp5_vcpp/VC98/Bin/LINK.EXE build/vc6/linkq/sp5
"""

import argparse
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

# The DLLs a VC6 LINK.EXE imports or loads besides the system's (msvcrt, kernel32, imagehlp), copied along where they
# sit next to it, and the tools it starts for resources and debug information
COMPANIONS = ("MSPDB60.DLL", "MSDIS110.DLL", "CVTRES.EXE", "CVPACK.EXE")


class PE:
    """Just enough of a PE file: its sections, an RVA's file offset and the strings there."""

    def __init__(self, data: bytes):
        self.data = data
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            raise ValueError("not a PE file")
        sections = struct.unpack_from("<H", data, pe + 6)[0]
        self.optional = pe + 24
        table = self.optional + struct.unpack_from("<H", data, pe + 20)[0]
        self.spans = []
        for i in range(sections):
            vsize, va, raw_size, raw = struct.unpack_from("<4I", data, table + i * 40 + 8)
            self.spans.append((va, max(vsize, raw_size), raw))

    def offset(self, rva: int) -> int:
        for va, length, raw in self.spans:
            if va <= rva < va + length:
                return raw + rva - va
        raise ValueError(f"RVA 0x{rva:x} outside the sections")

    def string(self, rva: int) -> str:
        at = self.offset(rva)
        return self.data[at:self.data.index(b"\0", at)].decode("ascii")

    def directory(self, index: int) -> int:
        return struct.unpack_from("<I", self.data, self.optional + 96 + 8 * index)[0]

    def imports(self) -> dict[str, tuple[int, list[str]]]:
        """Each imported DLL's name (upper case) -> (file offset of its name string, the names it is asked for)."""
        result = {}
        at = self.offset(self.directory(1))
        while True:
            lookup, _, _, name, thunks = struct.unpack_from("<5I", self.data, at)
            if not name:
                break
            names = []
            entry = self.offset(lookup or thunks)
            while value := struct.unpack_from("<I", self.data, entry)[0]:
                if not value & 0x80000000:
                    names.append(self.string(value + 2))
                entry += 4
            result[self.string(name).upper()] = (self.offset(name), names)
            at += 20
        return result

    def exports(self) -> dict[str, str | None]:
        """The names a DLL exports, each with its forwarder (`dll.name`) or None."""
        start, size = struct.unpack_from("<2I", self.data, self.optional + 96)
        count, functions, names, ordinals = struct.unpack_from("<I4x3I", self.data, self.offset(start) + 20)
        result = {}
        for i in range(count):
            ordinal = struct.unpack_from("<H", self.data, self.offset(ordinals) + 2 * i)[0]
            target = struct.unpack_from("<I", self.data, self.offset(functions) + 4 * ordinal)[0]
            name = self.string(struct.unpack_from("<I", self.data, self.offset(names) + 4 * i)[0])
            result[name] = self.string(target) if start <= target < start + size else None
        return result


def run(*command: str, cwd: Path) -> str:
    done = subprocess.run(command, cwd=cwd, capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"{' '.join(command)} failed:\n{done.stdout}{done.stderr}")
    return done.stdout


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("link", type=Path, help="the LINK.EXE to copy")
    parser.add_argument("out", type=Path, help="the directory to write LINK.EXE and MSVCRQ.dll into")
    parser.add_argument("--lib-dir", type=Path, help="the toolchain's VC98/Lib (default: next to the LINK.EXE's Bin)")
    args = parser.parse_args()

    link = args.link.resolve()
    lib_dir = (args.lib_dir or link.parent.parent / "Lib").resolve()
    data = bytearray(link.read_bytes())
    table = PE(bytes(data)).imports()
    if "MSVCRT.DLL" not in table:
        sys.exit(f"{link} imports nothing from MSVCRT.dll")
    name_at, names = table["MSVCRT.DLL"]
    if "qsort" not in names:
        sys.exit(f"{link} doesn't import qsort")

    args.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as scratch:
        work = Path(scratch)
        lines = ["LIBRARY MSVCRQ", "EXPORTS"]
        for name in names:
            if name == "qsort":
                lines.append("  qsort")
            elif "?" in name or "@" in name:
                lines.append(f"  {name}")
            else:
                lines.append(f"  {name}=msvcrt.{name}")
        (work / "msvcrq.def").write_text("\n".join(lines) + "\n")
        member = next(line.strip() for line in run("LIB.EXE", "/NOLOGO", "/LIST", str(lib_dir / "LIBC.LIB"),
                                                    cwd=work).splitlines()
                      if line.strip().lower().endswith("\\qsort.obj"))
        run("LIB.EXE", "/NOLOGO", f"/EXTRACT:{member}", "/OUT:qsort.obj", str(lib_dir / "LIBC.LIB"), cwd=work)
        # VC6's LINK wants a symbol for each forwarded name too: MSVCRT.LIB has them but a few variables (`_osver`),
        # which get a stand-in definition. The export stays the forwarder (checked below).
        link_shim = ("LINK.EXE", "/NOLOGO", "/DLL", "/NOENTRY", "/NODEFAULTLIB", "/MACHINE:IX86", "/DEF:msvcrq.def",
                     "/OUT:MSVCRQ.dll", "qsort.obj", str(lib_dir / "MSVCRT.LIB"))
        done = subprocess.run(link_shim, cwd=work, capture_output=True, text=True)
        missing = re.findall(r"unresolved external symbol (\w+)", done.stdout)
        if done.returncode and missing:
            (work / "standin.c").write_text("".join(f"int {name};\n" for name in missing))
            run("CL.EXE", "/nologo", "/c", "/Zl", "standin.c", cwd=work)
            done = subprocess.run(link_shim + ("standin.obj",), cwd=work, capture_output=True, text=True)
        if done.returncode:
            sys.exit(f"{' '.join(link_shim)} failed:\n{done.stdout}{done.stderr}")
        shim = work / "MSVCRQ.dll"
        exported = PE(shim.read_bytes()).exports()
        if set(exported) != set(names):
            sys.exit(f"MSVCRQ.dll exports {sorted(set(names) ^ set(exported))} wrongly")
        wrong = [name for name, forward in exported.items()
                 if forward != (None if name == "qsort" or "?" in name or "@" in name else f"msvcrt.{name}")]
        if wrong:
            sys.exit(f"MSVCRQ.dll exports {wrong} wrongly")
        shutil.copyfile(shim, args.out / "MSVCRQ.dll")

    old = data[name_at:name_at + 10]
    if old.upper() != b"MSVCRT.DLL":
        sys.exit(f"unexpected import name {old!r}")
    data[name_at:name_at + 10] = b"MSVCRQ.dll"
    (args.out / "LINK.EXE").write_bytes(data)
    for companion in COMPANIONS:
        if (link.parent / companion).exists():
            shutil.copyfile(link.parent / companion, args.out / companion)


if __name__ == "__main__":
    main()
