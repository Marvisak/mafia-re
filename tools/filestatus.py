"""Each source file's state against the original, by the target's file map: what is left before the file is matched.

The map (`docs/game-files.md` for GAME, `docs/ls3df-files.md` for LS3DF) gives each file's range of code in the
original, up to the end of its marker; what starts the next range and is this file's in ours (the precompiled
headers' deferred copies, the rest of a file whose marker comes mid-file) counts as this file's. A file is matched
when all of this holds:

- Functions: reccmp scores every function in the range (--nolib, as the score lists) identical. Equivalent code
  (`100.00%*`), a lower score, a stub or a missing function is open.
- Code: filediff's objects in the range have the original's bytes (pointers to moved targets aside; a size
  difference `differs` too) and come in the original's order, each in our object of the file (the PDB's section
  contributions say whose code it is). An object that moved past others is `order` (the longest run in the original's
  order stays); one our build keeps in another file is `elsewhere`, or `fold` where the linker folded it with
  identical code and kept another copy (LINK's qsort, settled at the end); one only the original has is `missing`;
  one our file has and the original's range doesn't is `extra` (a copy the original keeps in another file, or none),
  or `kept` where it is a folded copy. The EH handler stubs and funclets, which the linker puts after all files' code,
  count with their file by their bytes and order.
- Data: the `.rdata`, `.data` and `.bss` objects of our object of the file have the original's bytes and come in the
  original's order within each section's initialized and uninitialized part. The zero padding after a file's last
  object in each doesn't count: it comes from where the file starts. Data of ours that filediff can't place in the
  original (no room where ours has it) is `extra`; the data the original has and ours doesn't can't be given a file
  (the summary counts it).

Differences that are only pointers to code or data reccmp hasn't paired (a float constant, a copy of a header's
static, a function without a marker) are counted apart as `pointers`: they depend on what the pointer reaches, not on
the file. A file whose only differences are pointers and folded copies `waits` for the rest of the binary.

It builds the vc6 and vc6-pdb presets first (filediff compares the byte-exact build, reccmp reads the PDB's), unless
--no-build; --exact-build and --pdb-build name other presets (a private pair of trees). Run it from the repository
root:

    .venv/Scripts/python tools/filestatus.py GAME                 # every file, in link order
    .venv/Scripts/python tools/filestatus.py GAME --open --sort size
    .venv/Scripts/python tools/filestatus.py LS3DF --file I3d_light.cpp --file 12
"""

import argparse
import bisect
import logging
import re
import subprocess
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path

import reccmpcache  # noqa: F401  (keeps reccmp's inputs between runs)
from reccmp.compare import Compare
from reccmp.project.detect import RecCmpProject
from reccmp.types import EntityType

import filediff
import progress

REPO = Path(__file__).resolve().parent.parent
MAPS = {"GAME": "docs/game-files.md", "LS3DF": "docs/ls3df-files.md"}
OK = ("identical", "moved pointers", "bss")
# The order categories are listed in and the order that decides an object's category, most telling first. The last
# two are objects of ours outside the file's range: `extra`, and `kept` for a folded copy the original keeps elsewhere.
CATEGORIES = ("missing", "elsewhere", "fold", "differs", "order", "pointers", "extra", "kept")
OUTSIDE = ("extra", "kept")


@dataclass
class File:
    number: int
    start: int
    end: int  # exclusive: the end of the file's marker
    names: list[str]  # its source files as the map writes them
    functions: list[tuple[str, int, str]] = field(default_factory=list)  # (score list status, address, name)
    code: list[tuple[str, filediff.Obj]] = field(default_factory=list)  # (category, object), open ones only
    data: list[tuple[str, filediff.Obj]] = field(default_factory=list)
    code_count: int = 0
    data_count: int = 0

    @property
    def name(self) -> str:
        return " + ".join(self.names)

    @property
    def size(self) -> int:
        return self.end - self.start

    @property
    def open_functions(self) -> list[tuple[str, int, str]]:
        return [f for f in self.functions if f[0] != "100.00%"]

    @property
    def gap(self) -> float:
        return sum(100 - float(s.rstrip("%")) for s, _, _ in self.functions if re.fullmatch(r"[\d.]+%", s))

    def state(self) -> str:
        cats = {c for c, _ in self.code + self.data}
        if not self.open_functions and not cats:
            return "matched"
        if not self.open_functions and cats <= {"fold", "kept", "pointers"}:
            return "waits"
        return "open"


def read_map(path: Path) -> list[File]:
    """The map's table: a row with a range (`start–end`) and a File cell naming the row's sources in backticks."""
    files, header = [], None
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.startswith("|"):
            header = None
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if header is None:
            header = cells if "Range" in cells and "File" in cells else None
            continue
        m = re.fullmatch(r"`([0-9a-f]+)–([0-9a-f]+)`", cells[header.index("Range")])
        if not m:
            continue
        names = re.findall(r"`([^`]+\.(?:cpp|c))`", cells[header.index("File")])
        number = int(cells[0]) if header[0] == "#" else len(files) + 1
        files.append(File(number, int(m[1], 16), int(m[2], 16), names))
    return files


def nearest_symbol_map(from_map: dict[str, int], to_map: dict[str, int]):
    """An address of one build in the other, through the nearest symbol below it that both maps have."""
    pairs = sorted((a, to_map[n]) for n, a in from_map.items() if n in to_map)
    keys = [a for a, _ in pairs]

    def convert(addr: int) -> int:
        i = bisect.bisect_right(keys, addr) - 1
        if i < 0:
            return addr
        a, b = pairs[i]
        return b + addr - a

    return convert


def padding_only(o: filediff.Obj, orig: filediff.PE, ours: filediff.PE) -> bool:
    """Whether the object's size differs only by zeros after it (or in .bss), less than an alignment's worth: the
    padding before the next object of another file, which comes from where the file starts, not from the file."""
    osz, usz = o.orig_end - o.orig, o.ours_end - o.ours
    n = min(osz, usz)
    # both ends no further than the next 16-byte boundary after the common part: alignment, not another object
    if any((start + n + 15) & ~15 < end for start, end in ((o.orig, o.orig_end), (o.ours, o.ours_end))):
        return False
    a, b = orig.read(o.orig, osz), ours.read(o.ours, usz)
    if a is None or b is None:
        return True
    return not (a[n:] if osz > usz else b[n:]).strip(b"\0")


def diff_kinds(o: filediff.Obj, orig: filediff.PE, ours: filediff.PE, translate, same_code: bool,
               ignore_size: bool = False) -> tuple[bool, bool]:
    """(real, pointers): whether the object differs in its own bytes, and whether in pointers to targets that no
    paired object holds (nothing to compare them by yet). In a function reccmp scores identical (`same_code`), reccmp
    has compared the operands already, so every pointer into the same section on both sides counts as such: a target
    filediff pairs only by extent (an unannotated header static inside a paired object's extent) proves nothing.
    `ignore_size`: a size difference (padding) doesn't count."""
    real, pointers = o.status == "size" and not ignore_size, False
    if not o.diffs:
        return real, pointers
    a = orig.read(o.orig, o.orig_end - o.orig) or b""
    b = ours.read(o.ours, o.ours_end - o.ours) or b""

    def unpaired(va: int, vb: int) -> bool:
        sa, sb = orig.section_of(va), ours.section_of(vb)
        return sa is not None and sb is not None and sa.name == sb.name and (same_code or translate(va) is None)

    for off, length, kind in o.diffs:
        if kind == "pointer":
            va, vb = (int.from_bytes(x[off:off + 4], "little") for x in (a, b))
            pointers |= unpaired(va, vb)
            real |= not unpaired(va, vb)
        elif kind == "branch":
            ta = o.orig + off + 4 + int.from_bytes(a[off:off + 4], "little", signed=True)
            tb = o.ours + off + 4 + int.from_bytes(b[off:off + 4], "little", signed=True)
            pointers |= unpaired(ta, tb)
            real |= not unpaired(ta, tb)
        else:
            # an EXE has no relocations to say where its pointers are: a differing byte inside a dword that points
            # into the same section on both sides, at nothing paired, is such a pointer
            i = off
            while i < off + length:
                w = next((w for w in range(max(i - 3, 0), i + 1) if w + 4 <= min(len(a), len(b))
                          and unpaired(int.from_bytes(a[w:w + 4], "little"), int.from_bytes(b[w:w + 4], "little"))),
                         None)
                if w is None:
                    real = True
                    i += 1
                else:
                    pointers = True
                    i = w + 4
    return real, pointers


def out_of_order(objs: list[filediff.Obj]) -> set[int]:
    """The objects (by id) outside the longest run that lies in the original's order in ours too: what an insertion
    or a size difference leaves in order stays, only what moved past something else is out."""
    objs = sorted(objs, key=lambda o: o.orig)
    tails, tail_index, prev = [], [], [None] * len(objs)
    for i, o in enumerate(objs):
        k = bisect.bisect_left(tails, o.ours)
        if k == len(tails):
            tails.append(o.ours)
            tail_index.append(i)
        else:
            tails[k] = o.ours
            tail_index[k] = i
        prev[i] = tail_index[k - 1] if k else None
    keep, i = set(), tail_index[-1] if tail_index else None
    while i is not None:
        keep.add(i)
        i = prev[i]
    return {id(o) for i, o in enumerate(objs) if i not in keep}


def paired_only(objs: list[filediff.Obj]):
    """An original address's place in ours through the objects reccmp paired (not filediff's guesses)."""
    pairs = sorted((o for o in objs if o.orig is not None and o.ours is not None and o.orig_end
                    and o.kind not in ("inferred", "ours only")), key=lambda o: o.orig)
    starts = [o.orig for o in pairs]

    def translate(v: int) -> int | None:
        i = bisect.bisect_right(starts, v) - 1
        return pairs[i].ours + v - pairs[i].orig if i >= 0 and v < pairs[i].orig_end else None

    return translate


def assess(files: list[File], comparison: Compare, target, pdb_path: Path, orig: filediff.PE,
           ours: filediff.PE) -> int:
    """Fill each file's functions, code and data; returns the number of the original's data objects ours lacks."""
    report = progress.nolib_report(target, comparison)
    starts = [f.start for f in files]

    def file_at(addr: int) -> File | None:
        i = bisect.bisect_right(starts, addr) - 1
        return files[i] if i >= 0 and addr < files[i].end else None

    for addr, entity in sorted(report.entities.items()):
        f = file_at(addr)
        if f is not None and entity.type == EntityType.FUNCTION:
            f.functions.append((progress.status(entity), addr, entity.name))

    objs, _, contributions = filediff.analyse(comparison, target, orig, ours)
    translate = paired_only(objs)
    ours_map = filediff.load_map(ours.path.with_suffix(".map"))
    to_pdb = nearest_symbol_map(ours_map, filediff.load_map(pdb_path.with_suffix(".map")))
    names_at = Counter(ours_map.values())
    by_module = {n.lower(): f for f in files for n in f.names}

    def owner(o: filediff.Obj) -> File | None:
        if o.ours is None:
            return None
        return by_module.get(contributions.module(o.pdb if o.pdb is not None else to_pdb(o.ours)))

    def code_section(addr: int, pe: filediff.PE) -> bool:
        s = pe.section_of(addr)
        return s is not None and bool(s.characteristics & 0x20000000)

    missing_data = 0
    code, code_objs, data = {f.number: [] for f in files}, [], {}
    for o in objs:
        in_code = code_section(o.orig, orig) if o.orig is not None else code_section(o.ours, ours)
        if in_code:
            code_objs.append(o)
            f = file_at(o.orig) if o.orig is not None else None
            if f is not None:
                code[f.number].append(o)
        elif o.orig is not None and o.ours is None:
            missing_data += 1
        elif o.orig is not None:
            g = owner(o)
            if g is not None:
                data.setdefault(g.number, []).append(o)
        else:
            # only ours has it, and filediff found no room for it in the original where ours has it
            g = owner(o)
            if g is not None:
                g.data.append(("extra", o))

    # What follows a file's marker (the precompiled headers' deferred copies, the rest of a long file whose marker
    # comes mid-file) lies in the next file's range: the objects that start a range and are the previous file's in
    # ours are that file's, since the bytes can't tell the two apart
    for prev, f in zip(files, files[1:]):
        objs_f = sorted(code[f.number], key=lambda o: o.orig)
        n = 0
        while n < len(objs_f) and objs_f[n].ours is not None and owner(objs_f[n]) is prev:
            n += 1
        code[prev.number] += objs_f[:n]
        code[f.number] = objs_f[n:]
    placed = {id(o): number for number, objs_f in code.items() for o in objs_f}
    eh_code = {}
    for o in code_objs:
        g = owner(o)
        if g is None or placed.get(id(o)) == g.number:
            continue
        if o.orig is not None and file_at(o.orig) is None:
            # outside every file's range: the EH handler stubs and funclets (.text$x), which the linker puts after
            # the code of all files, each object's in link order
            eh_code.setdefault(g.number, []).append(o)
        else:
            g.code.append(("kept" if names_at[o.ours] > 1 else "extra", o))

    identical = {addr for f in files for status, addr, _ in f.functions if status == "100.00%"}

    def category(o: filediff.Obj, moved: set[int], last: bool = False) -> str | None:
        ignore_size = last and o.status == "size" and padding_only(o, orig, ours)
        real, pointers = diff_kinds(o, orig, ours, translate, o.orig in identical, ignore_size)
        return "differs" if real else "order" if id(o) in moved else "pointers" if pointers else None

    for f in files:
        objs_f = sorted(code[f.number], key=lambda o: o.orig)
        f.code_count = len(objs_f)
        moved = out_of_order([o for o in objs_f if o.ours is not None and owner(o) is f])
        for o in objs_f:
            if o.ours is None:
                cat = "missing"
            elif owner(o) is not f:
                cat = "fold" if names_at[o.ours] > 1 else "elsewhere"
            else:
                cat = category(o, moved)
            if cat:
                f.code.append((cat, o))
        eh = sorted(eh_code.get(f.number, []), key=lambda o: o.orig)
        f.code_count += len(eh)
        moved = out_of_order(eh)
        for o in eh:
            cat = category(o, moved)
            if cat:
                f.code.append((cat, o))

        objs_f = data.get(f.number, [])
        f.data_count = len(objs_f)
        groups = {}
        for o in objs_f:
            groups.setdefault((orig.section_of(o.orig).name, o.status == "bss"), []).append(o)
        for group in groups.values():
            moved = out_of_order(group)
            group.sort(key=lambda o: o.orig)
            for o in group:
                cat = category(o, moved, o is group[-1])
                if cat:
                    f.data.append((cat, o))
    return missing_data


def summary(items: list[tuple[str, filediff.Obj]], total: int) -> str:
    """`ok/total` of the file's own objects, then the open ones by category and ours outside its range."""
    counts = Counter(c for c, _ in items)
    own = sum(n for c, n in counts.items() if c not in OUTSIDE)
    rest = [f"{c} {counts[c]}" for c in CATEGORIES if counts.get(c)]
    return f"{total - own}/{total}" + (" " + ", ".join(rest) if rest else "")


def print_table(files: list[File]) -> None:
    width = max(len(f.name) for f in files)
    print(f"{'#':>3}  {'size':>7}  {'file':{width}}  {'functions':16}  {'state':7}  code / data")
    for f in files:
        fn = f"{len(f.functions) - len(f.open_functions)}/{len(f.functions)}"
        if f.gap:
            fn += f" -{f.gap:.2f}"
        elif f.open_functions:
            fn += " *"
        print(f"{f.number:>3}  {f.size:>#7x}  {f.name:{width}}  {fn:16}  {f.state():7}  "
              f"{summary(f.code, f.code_count)} / {summary(f.data, f.data_count)}")


def print_details(f: File) -> None:
    print(f"\n== {f.number}: {f.name}, {f.start:#x}-{f.end:#x} ({f.size:#x} bytes), {f.state()}")
    print(f"  functions: {len(f.functions) - len(f.open_functions)} of {len(f.functions)} identical")
    for status, addr, name in f.open_functions:
        print(f"    {addr:08x}  {status:9} {name}")
    for title, items in (("code", f.code), ("data", f.data)):
        if not items:
            continue
        print(f"  {title}:")
        for cat, o in sorted(items, key=lambda x: (CATEGORIES.index(x[0]) if x[0] in CATEGORIES else 99,
                                                   x[1].orig or x[1].ours)):
            orig_s = f"{o.orig:08x}" if o.orig is not None else "--------"
            ours_s = f"{o.ours:08x}" if o.ours is not None else "--------"
            delta = f"{o.ours - o.orig:+#x}" if o.orig is not None and o.ours is not None else "-"
            notes = (" | " + "; ".join(o.notes)) if o.notes else ""
            print(f"    {cat:9} {orig_s} {ours_s} {delta:>9}  {o.kind:8}  {o.name[:60]}  {o.status}{notes}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("target", choices=sorted(MAPS), help="reccmp target id")
    parser.add_argument("--file", action="append", default=[], metavar="FILE",
                        help="details of a file, by its number in the map or its name (repeatable)")
    parser.add_argument("--open", action="store_true", help="list only the files not matched")
    parser.add_argument("--sort", choices=("order", "size"), default="order", help="the table's order")
    parser.add_argument("--no-build", action="store_true", help="use the builds as they are")
    parser.add_argument("--pdb-build", default="vc6-pdb", metavar="PRESET",
                        help="the PDB build's preset, whose tree is build/<PRESET> (default vc6-pdb)")
    parser.add_argument("--exact-build", default="vc6", metavar="PRESET",
                        help="the byte-exact build's preset, whose tree is build/<PRESET> (default vc6)")
    args = parser.parse_args()

    if not args.no_build:
        for preset in (args.exact_build, args.pdb_build):
            subprocess.run(["cmake", "--build", "--preset", preset], cwd=REPO, check=True,
                           stdout=subprocess.DEVNULL)

    logging.basicConfig(level=logging.CRITICAL)
    files = read_map(REPO / MAPS[args.target])
    pdb_build = REPO / "build" / args.pdb_build
    target = RecCmpProject.from_directory(pdb_build).get(args.target)
    pdb_path = Path(target.recompiled_path)
    orig = filediff.PE(Path(target.original_path))
    ours = filediff.PE(REPO / "build" / args.exact_build / pdb_path.relative_to(pdb_build.resolve()))
    missing_data = assess(files, Compare.from_target(target), target, pdb_path, orig, ours)

    states = Counter(f.state() for f in files)
    print(f"{args.target}: {len(files)} files, {states['matched']} matched, {states['waits']} waiting only for "
          f"pointers or folds, {states['open']} open; {missing_data} data objects of the original have no "
          f"counterpart in ours (no file)\n")
    shown = [f for f in files if not args.open or f.state() != "matched"]
    if args.sort == "size":
        shown.sort(key=lambda f: (f.size, f.number))
    print_table(shown)

    for key in args.file:
        k = key.lower()
        match = [f for f in files if k == str(f.number) or any(k in (n.lower(), n.lower().rsplit(".", 1)[0])
                                                                for n in f.names)]
        if not match:
            raise SystemExit(f"no file {key} in {MAPS[args.target]}")
        for f in match:
            print_details(f)


if __name__ == "__main__":
    main()
