"""Link with VC6's LINK so that it keeps the copies of folded functions a table names.

LINK folds identical functions (/OPT:ICF): it sorts every function COMDAT of its inputs, the ones /OPT:REF drops
included, by size and relocation count with an unstable qsort, and keeps the first copy of each identical group in
sorted order. So which copy survives depends on every function the original's objects had, also those that are in no
linked file: the functions the linker dropped. Where a target's source has all it can be shown to have had and the
copies still differ, the original's choices are recorded in a table, one line per group:

    ?SetCallback@I3D_scene@@UAGXP6GIPAVI3D_frame@@W4LS3D_CALLBACK_MESSAGE@@II@ZI@Z
    ?ArrayUnwindFilter@@YAHPAU_EXCEPTION_POINTERS@@@Z > ?FrameUnwindFilter@@YAHPAU_EXCEPTION_POINTERS@@@Z

the decorated name of the copy the original kept (its group is the one LINK reports it in; `> names` gives the other
copies where LINK's report names a group by static symbols). `#` starts a comment.

As a linker launcher (CMake's <LANG>_LINKER_LAUNCHER) it links twice:

    python tools/foldlink.py --shim <dir> --table <file> -- LINK.EXE <arguments...>

- the given command with /VERBOSE, for the libraries' members in load order and LINK's report of the groups;
- then <dir>/LINK.EXE with the same arguments: a copy of the linker whose qsort (MSVCRF.dll, tools/foldsort.c) is
  VC6's and then, for the sort of the function COMDATs, exchanges two copies of a group where the table's copy isn't
  first. The array LINK sorts is rebuilt here from the objects (every executable COMDAT in load order, a duplicate
  definition and the `_$E` initializers left out), which gives each name its index.

It fails if a table line names no folded copy of this link, or if the linker's sort wasn't the one prepared.

    python tools/foldlink.py --make-shim <linkq directory> <dir>

makes <dir> from a directory tools/linkq.py made (LINK.EXE importing MSVCRQ.dll): LINK.EXE importing MSVCRF.dll,
which forwards everything to msvcrt.dll but qsort; CL, LINK and their DLLs must be on PATH.
"""

import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import linkq

SCN_CODE, SCN_COMDAT, SCN_EXECUTE, SCN_WRITE = 0x20, 0x1000, 0x20000000, 0x80000000
COMDAT_ASSOCIATIVE = 5
SYM_EXTERNAL, SYM_STATIC = 2, 3


class Object:
    """A COFF object's sections with their COMDAT selection and leader symbol."""

    def __init__(self, data: bytes):
        _, sections, _, symbols_at, symbols, optional, _ = struct.unpack_from("<HHIIIHH", data, 0)
        self.sections = []
        for i in range(sections):
            at = 20 + optional + 40 * i
            name = data[at:at + 8].rstrip(b"\0")
            raw_size, = struct.unpack_from("<I", data, at + 16)
            relocations, = struct.unpack_from("<H", data, at + 32)
            flags, = struct.unpack_from("<I", data, at + 36)
            self.sections.append((name, raw_size, relocations, flags))
        strings = symbols_at + 18 * symbols
        self.selection, self.leader, self.leader_class = {}, {}, {}
        table = []
        i = 0
        while i < symbols:
            at = symbols_at + 18 * i
            raw = data[at:at + 8]
            if raw[:4] == b"\0\0\0\0":
                start = strings + struct.unpack_from("<I", raw, 4)[0]
                name = data[start:data.index(b"\0", start)].decode("latin1")
            else:
                name = raw.rstrip(b"\0").decode("latin1")
            value, section, _, storage, aux = struct.unpack_from("<IhHBB", data, at + 8)
            table.append((name, value, section, storage, aux, data[at + 18:at + 18 + 18 * aux]))
            i += 1 + aux
        for name, value, section, storage, aux, record in table:
            if section > 0 and storage == SYM_STATIC and aux == 1 and value == 0 and name.startswith(".") \
                    and section not in self.selection:
                self.selection[section] = record[14]
        for name, value, section, storage, aux, record in table:
            if section > 0 and section not in self.leader and not (
                    storage == SYM_STATIC and aux == 1 and name.startswith(".")
                    and name.encode("latin1") == self.sections[section - 1][0]):
                self.leader[section] = name
                self.leader_class[section] = storage


def archive_members(path: Path) -> dict[str, bytes]:
    data = path.read_bytes()
    if data[:8] != b"!<arch>\n":
        sys.exit(f"{path} is no library")
    at, long_names, members = 8, b"", {}
    while at < len(data):
        header = data[at:at + 60]
        name = header[:16].decode("latin1").strip()
        size = int(header[48:58])
        body = data[at + 60:at + 60 + size]
        if name == "//":
            long_names = body
        elif name != "/":
            if name.startswith("/") and name[1:].isdigit():
                name = re.split(rb"[\n\0]", long_names[int(name[1:]):int(name[1:]) + 300])[0].decode("latin1")
            members.setdefault(name.rstrip("/").replace("\\", "/").split("/")[-1], body)
        at += 60 + size + (size & 1)
    return members


def load_order(arguments: list[str], report: list[str]) -> list[Object]:
    """The link's objects as LINK loads them: the command line's, then each library member of pass 1's report."""
    objects = [Object(Path(a).read_bytes()) for a in arguments if a.lower().endswith(".obj")]
    start = next(i for i, line in enumerate(report) if line.startswith("Start Pass1"))
    end = next((i for i, line in enumerate(report) if line.startswith("End Pass1")), len(report))
    libraries, cache, seen = {}, {}, set()
    for line in report[start:end]:
        if found := re.match(r"\s+Searching (.*):$", line):
            libraries[Path(found.group(1)).name.lower()] = Path(found.group(1))
        elif found := re.match(r"\s+Loaded (.*?)\((.*)\)$", line):
            library, member = found.group(1), found.group(2)
            if (library, member) in seen:
                continue
            seen.add((library, member))
            path = libraries[library.lower()]
            if path not in cache:
                cache[path] = archive_members(path)
            body = cache[path].get(member)
            # an import library's short members are no objects
            if body is not None and body[:2] == b"\x4c\x01" and body[:4] != b"\0\0\xff\xff":
                objects.append(Object(body))
    return objects


def sorted_names(objects: list[Object]) -> list[str | None]:
    """The array LINK sorts before it folds, each entry by its leader's name (None for an associative section)."""
    defined, names = set(), []
    for item in objects:
        for number, (name, raw_size, _, flags) in enumerate(item.sections, 1):
            if not flags & SCN_COMDAT:
                continue
            selection = item.selection.get(number, 2)
            leader = item.leader.get(number)
            if selection != COMDAT_ASSOCIATIVE and leader is not None and item.leader_class.get(number) == SYM_EXTERNAL:
                if leader in defined:
                    continue
                defined.add(leader)
            if not flags & SCN_EXECUTE or raw_size <= 0 or (flags & SCN_WRITE and not flags & SCN_CODE):
                continue
            if selection != COMDAT_ASSOCIATIVE and leader and leader.startswith("_$E"):
                continue
            names.append(leader if selection != COMDAT_ASSOCIATIVE else None)
    return names


def reported_groups(report: list[str]) -> list[list[str]]:
    """LINK's report of the folds: each group's decorated names, the selected one first."""
    decorated = re.compile(r"\((\?[^)]*|_[^)]*)\) from ")
    groups, i = [], 0
    while i < len(report):
        if report[i].strip() == "Selected symbol:":
            group = []
            i += 1
            while i < len(report) and report[i].strip():
                if "Replaced symbol" not in report[i] and (found := decorated.search(report[i])):
                    group.append(found.group(1))
                i += 1
            if group:
                groups.append(group)
        else:
            i += 1
    return groups


def read_table(path: Path) -> list[tuple[str, list[str]]]:
    entries = []
    for line in path.read_text().splitlines():
        line = line.split("#")[0].strip()
        if line:
            keep, _, others = line.partition(">")
            entries.append((keep.strip(), others.split()))
    return entries


def launch(shim: Path, table: Path, command: list[str]) -> int:
    first = subprocess.run(command + ["/VERBOSE"], capture_output=True, text=True, errors="replace")
    if first.returncode:
        sys.stdout.write(first.stdout[-4000:] + first.stderr)
        return first.returncode
    report = first.stdout.splitlines()
    names = sorted_names(load_order(command[1:], report))
    index = {name: i for i, name in enumerate(names) if name}
    groups = reported_groups(report)
    lines = []
    for keep, others in read_table(table):
        members = [keep] + others if others else next((group for group in groups if keep in group), None)
        if members is None:
            sys.exit(f"{table}: {keep} is in no group LINK folds")
        missing = [name for name in members if name not in index]
        if missing:
            sys.exit(f"{table}: no function COMDAT named {missing[0]}")
        lines.append("%d %s %d" % (len(members), " ".join(str(index[name]) for name in members), index[keep]))
    with tempfile.TemporaryDirectory() as scratch:
        swaps, log = Path(scratch) / "swaps.txt", Path(scratch) / "log.txt"
        swaps.write_text("%d %d\n%s\n" % (len(names), len(lines), "\n".join(lines)))
        environment = dict(os.environ, FOLDLINK_SWAPS=str(swaps), FOLDLINK_LOG=str(log))
        second = subprocess.run([str(shim / "LINK.EXE")] + command[1:], env=environment)
        if second.returncode:
            return second.returncode
        done = log.read_text().splitlines() if log.exists() else []
    if len([line for line in done if line.startswith("group ")]) != len(lines):
        sys.exit(f"foldlink: LINK sorted another array than the {len(names)} function COMDATs prepared")
    return 0


def make_shim(source: Path, out: Path) -> None:
    data = bytearray((source / "LINK.EXE").read_bytes())
    name_at, names = linkq.PE(bytes(data)).imports()["MSVCRQ.DLL"]
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as scratch:
        work = Path(scratch)
        lines = ["LIBRARY MSVCRF", "EXPORTS"]
        for name in names:
            lines.append(f"  {name}" if name == "qsort" or "?" in name or "@" in name else f"  {name}=msvcrt.{name}")
        (work / "msvcrf.def").write_text("\n".join(lines) + "\n")
        shutil.copyfile(Path(__file__).with_name("foldsort.c"), work / "foldsort.c")
        linkq.run("CL.EXE", "/nologo", "/c", "/O2", "/Zl", "foldsort.c", cwd=work)
        link_shim = ("LINK.EXE", "/NOLOGO", "/DLL", "/NOENTRY", "/NODEFAULTLIB", "/MACHINE:IX86", "/DEF:msvcrf.def",
                     "/OUT:MSVCRF.dll", "foldsort.obj", "MSVCRT.LIB", "KERNEL32.LIB")
        done = subprocess.run(link_shim, cwd=work, capture_output=True, text=True)
        missing = re.findall(r"unresolved external symbol (\w+)", done.stdout)
        if done.returncode and missing:
            # the variables MSVCRT.LIB has no symbol for, as tools/linkq.py
            (work / "standin.c").write_text("".join(f"int {name};\n" for name in missing))
            linkq.run("CL.EXE", "/nologo", "/c", "/Zl", "standin.c", cwd=work)
            done = subprocess.run(link_shim + ("standin.obj",), cwd=work, capture_output=True, text=True)
        if done.returncode:
            sys.exit(f"{' '.join(link_shim)} failed:\n{done.stdout}{done.stderr}")
        shutil.copyfile(work / "MSVCRF.dll", out / "MSVCRF.dll")
    if bytes(data[name_at:name_at + 10]).upper() != b"MSVCRQ.DLL":
        sys.exit(f"{source / 'LINK.EXE'} doesn't import MSVCRQ.dll")
    data[name_at:name_at + 10] = b"MSVCRF.dll"
    (out / "LINK.EXE").write_bytes(data)
    for companion in ("MSVCRQ.dll",) + linkq.COMPANIONS:
        if (source / companion).exists():
            shutil.copyfile(source / companion, out / companion)


def main() -> None:
    arguments = sys.argv[1:]
    if len(arguments) == 3 and arguments[0] == "--make-shim":
        make_shim(Path(arguments[1]).resolve(), Path(arguments[2]).resolve())
    elif len(arguments) > 5 and arguments[0] == "--shim" and arguments[2] == "--table" and arguments[4] == "--":
        sys.exit(launch(Path(arguments[1]), Path(arguments[3]), arguments[5:]))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
