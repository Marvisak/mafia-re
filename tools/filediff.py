"""Compare a whole rebuilt binary with the original: headers, sections, and the layout and content
of every known object. This covers what reccmp can't: bytes outside functions, the order of
functions and data, and header fields.

Pointers that differ only because their target moved count as equal. Base relocations say which
fields are pointers (in an EXE without them, any differing dword whose target translates counts),
and reccmp's matches say where each target ended up; besides them, the float constants a csv gives
only in the original pair by value, the EH data through the functions that use it and the initializer
tables' entries through the initializers they point to. reccmp works on the
vc6-pdb build, so its addresses are carried over to the byte-exact vc6 build by symbol name
through the two map files.

Build both presets first, then run from the repository root:

    .venv/Scripts/python tools/filediff.py                 # problems only
    .venv/Scripts/python tools/filediff.py --objects       # every object, in the original's order
"""

import argparse
import bisect
import logging
import re
import struct
from collections import Counter, defaultdict
from collections.abc import Callable
from dataclasses import dataclass, field
from pathlib import Path

import reccmpcache  # noqa: F401  (keeps reccmp's inputs between runs)
from reccmp.compare import Compare
from reccmp.cvdump import Cvdump
from reccmp.project.detect import RecCmpProject
from reccmp.types import EntityType

REPO = Path(__file__).resolve().parent.parent

COFF_FIELDS = [
    ("Machine", 0, "H"), ("NumberOfSections", 2, "H"), ("TimeDateStamp", 4, "I"),
    ("PointerToSymbolTable", 8, "I"), ("NumberOfSymbols", 12, "I"),
    ("SizeOfOptionalHeader", 16, "H"), ("Characteristics", 18, "H"),
]
OPT_FIELDS = [
    ("Magic", 0, "H"), ("MajorLinkerVersion", 2, "B"), ("MinorLinkerVersion", 3, "B"),
    ("SizeOfCode", 4, "I"), ("SizeOfInitializedData", 8, "I"), ("SizeOfUninitializedData", 12, "I"),
    ("AddressOfEntryPoint", 16, "I"), ("BaseOfCode", 20, "I"), ("BaseOfData", 24, "I"),
    ("ImageBase", 28, "I"), ("SectionAlignment", 32, "I"), ("FileAlignment", 36, "I"),
    ("MajorOperatingSystemVersion", 40, "H"), ("MinorOperatingSystemVersion", 42, "H"),
    ("MajorImageVersion", 44, "H"), ("MinorImageVersion", 46, "H"),
    ("MajorSubsystemVersion", 48, "H"), ("MinorSubsystemVersion", 50, "H"),
    ("Win32VersionValue", 52, "I"), ("SizeOfImage", 56, "I"), ("SizeOfHeaders", 60, "I"),
    ("CheckSum", 64, "I"), ("Subsystem", 68, "H"), ("DllCharacteristics", 70, "H"),
    ("SizeOfStackReserve", 72, "I"), ("SizeOfStackCommit", 76, "I"),
    ("SizeOfHeapReserve", 80, "I"), ("SizeOfHeapCommit", 84, "I"),
    ("LoaderFlags", 88, "I"), ("NumberOfRvaAndSizes", 92, "I"),
]
DIRECTORIES = ["Export", "Import", "Resource", "Exception", "Security", "BaseReloc", "Debug",
               "Architecture", "GlobalPtr", "TLS", "LoadConfig", "BoundImport", "IAT",
               "DelayImport", "COMDescriptor", "Reserved"]


@dataclass
class Section:
    name: str
    vsize: int
    va: int
    rsize: int
    raw: int
    characteristics: int


class PE:
    def __init__(self, path: Path):
        self.path = path
        self.data = open(path, "rb").read()
        d = self.data
        self.pe = struct.unpack_from("<I", d, 0x3C)[0]
        self.coff = {n: struct.unpack_from("<" + f, d, self.pe + 4 + o)[0] for n, o, f in COFF_FIELDS}
        self.opt_off = self.pe + 24
        self.opt = {n: struct.unpack_from("<" + f, d, self.opt_off + o)[0] for n, o, f in OPT_FIELDS}
        self.base = self.opt["ImageBase"]
        self.dirs = [struct.unpack_from("<II", d, self.opt_off + 96 + 8 * i) for i in range(16)]
        self.sections = []
        off = self.opt_off + self.coff["SizeOfOptionalHeader"]
        for _ in range(self.coff["NumberOfSections"]):
            name = d[off:off + 8].rstrip(b"\0").decode("latin-1")
            vsize, va, rsize, raw = struct.unpack_from("<IIII", d, off + 8)
            ch = struct.unpack_from("<I", d, off + 36)[0]
            self.sections.append(Section(name, vsize, va, rsize, raw, ch))
            off += 40
        self.relocs = self._relocs()

    def section_of(self, va: int) -> Section | None:
        rva = va - self.base
        for s in self.sections:
            if s.va <= rva < s.va + max(s.vsize, s.rsize):
                return s
        return None

    def offset(self, va: int) -> int | None:
        s = self.section_of(va)
        if s is None:
            return None
        rva = va - self.base
        if rva - s.va >= s.rsize:
            return None  # uninitialized part
        return s.raw + rva - s.va

    def read(self, va: int, size: int) -> bytes | None:
        """None if va is in no section's raw data; past the end of the raw data the section reads as zeros."""
        o = self.offset(va)
        if o is None:
            return None
        s = self.section_of(va)
        raw_left = s.va + s.rsize - (va - self.base)
        data = self.data[o:o + min(size, raw_left)]
        return data + bytes(size - len(data))

    def u32(self, va: int) -> int:
        return struct.unpack("<I", self.read(va, 4))[0]

    def _relocs(self) -> set[int]:
        rva, size = self.dirs[5]
        out = set()
        if not rva:
            return out
        pos, end = self.base + rva, self.base + rva + size
        while pos < end:
            page, block = struct.unpack("<II", self.read(pos, 8))
            if block == 0:
                break
            entries = self.read(pos + 8, block - 8)
            for (e,) in struct.iter_unpack("<H", entries):
                if e >> 12 == 3:
                    out.add(self.base + page + (e & 0xFFF))
            pos += block
        return out

    def cstring(self, va: int) -> str:
        o = self.offset(va)
        end = self.data.index(b"\0", o)
        return self.data[o:end].decode("latin-1")

    def imports(self) -> dict[str, int]:
        """IAT slot address for every DLL!name."""
        rva, _ = self.dirs[1]
        out = {}
        pos = self.base + rva
        while True:
            oft, _, _, name, ft = struct.unpack("<IIIII", self.read(pos, 20))
            if not ft:
                break
            dll = self.cstring(self.base + name).upper()
            thunks = oft or ft
            i = 0
            while True:
                t = self.u32(self.base + thunks + 4 * i)
                if not t:
                    break
                fn = f"#{t & 0xFFFF}" if t & 0x80000000 else self.cstring(self.base + t + 2)
                out[f"{dll}!{fn}"] = self.base + ft + 4 * i
                i += 1
            pos += 20
        return out

    def export_fields(self) -> tuple[set[int], int | None]:
        """Addresses of the export address table's RVA entries, and of the export timestamp."""
        rva, _ = self.dirs[0]
        if not rva:
            return set(), None
        d = self.read(self.base + rva, 40)
        nfun, _, afun = struct.unpack_from("<III", d, 20)
        return {self.base + afun + 4 * i for i in range(nfun)}, self.base + rva + 4

    def exports(self) -> tuple[int, dict[str, int]]:
        rva, _ = self.dirs[0]
        if not rva:
            return 0, {}
        d = self.read(self.base + rva, 40)
        ts = struct.unpack_from("<I", d, 4)[0]
        nfun, nnames, afun, anames, aords = struct.unpack_from("<IIIII", d, 20)
        out = {}
        for i in range(nnames):
            name = self.cstring(self.base + self.u32(self.base + anames + 4 * i))
            ordinal = struct.unpack("<H", self.read(self.base + aords + 2 * i, 2))[0]
            out[name] = self.base + self.u32(self.base + afun + 4 * ordinal)
        return ts, out


def load_map(path: Path) -> dict[str, int]:
    syms = {}
    for line in open(path, encoding="latin-1"):
        m = re.match(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s", line)
        if m:
            syms.setdefault(m.group(1), int(m.group(2), 16))
    return syms


def load_map_objects(path: Path) -> dict[tuple[str, str], int]:
    """Every symbol of a map by (name, object file): every file's own `$E20` and static functions, and a folded group's
    names under the object whose copy the link kept."""
    syms = {}
    for line in open(path, encoding="latin-1"):
        m = re.match(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$", line)
        if m:
            syms.setdefault((m.group(1), m.group(3)), int(m.group(2), 16))
    return syms


@dataclass
class Obj:
    orig: int | None
    ours: int | None
    name: str
    kind: str
    pdb: int | None = None  # the address in the vc6-pdb build, where reccmp or its map names the object
    orig_end: int = 0
    ours_end: int = 0
    status: str = ""
    notes: list[str] = field(default_factory=list)
    diffs: list[tuple[int, int, str]] = field(default_factory=list)  # (offset, length, kind)


class Contributions:
    """The PDB build's section contributions: the span of each object file's part of a section, and whose it is.
    An object's COMDATs (each function, each float constant) are contributions of their own, so neighbouring ones of
    the same object file (alignment apart) make one span."""

    def __init__(self, pdb: Path, image: PE):
        parsed = Cvdump(str(pdb)).section_contributions().modules().run()
        names = {m.id: Path(m.obj.replace("\\", "/")).name.lower().removesuffix(".obj") for m in parsed.modules}
        refs = []
        for ref in parsed.sizerefs:
            if 0 < ref.section <= len(image.sections) and ref.size:
                va = image.base + image.sections[ref.section - 1].va + ref.offset
                refs.append((va, va + ref.size, names.get(ref.module, "?"), ref.section))
        spans, last = [], None
        for start, end, name, section in sorted(refs):
            if last and last[2] == name and last[3] == section and start - last[1] < 16:
                last[1] = max(last[1], end)
            else:
                last = [start, end, name, section]
                spans.append(last)
        spans = [(s, e, n) for s, e, n, _ in spans]
        self.spans = spans
        self.starts = [s[0] for s in spans]

    def span(self, va: int) -> tuple[int, int, str] | None:
        i = bisect.bisect_right(self.starts, va) - 1
        return self.spans[i] if i >= 0 and va < self.spans[i][1] else None

    def module(self, va: int) -> str | None:
        s = self.span(va)
        return s[2] if s else None


def build_objects(compare: Compare, pdb_map: dict, ours_map: dict, orig: PE, ours: PE,
                  contributions: Contributions, pdb_objects: dict, ours_objects: dict) -> list[Obj]:
    # recomp address in the vc6-pdb build -> address in the vc6 build, via the nearest symbol below that both maps list
    # for the same object file (the two links keep some folded groups' copies in different objects, so a name alone can
    # stand at another place); one of the same contribution where there is one, since the builds' layouts differ
    # between contributions (the debug directory moves .rdata) and unnamed data (a header's static) starts some
    pdb_by_addr = sorted((a, key) for key, a in pdb_objects.items() if key in ours_objects)
    pdb_addrs = [a for a, _ in pdb_by_addr]
    # a symbol itself goes by its name: a folded group's to the copy our link kept, wherever that is
    exact = {a: n for n, a in pdb_map.items() if n in ours_map}

    def to_ours(addr: int) -> int:
        if addr in exact:
            return ours_map[exact[addr]]
        i = bisect.bisect_right(pdb_addrs, addr) - 1
        span = contributions.span(addr)
        if span is not None and (i < 0 or pdb_addrs[i] < span[0]) and i + 1 < len(pdb_addrs) \
                and pdb_addrs[i + 1] < span[1]:
            i += 1
        if i < 0:
            return addr
        a, key = pdb_by_addr[i]
        return ours_objects[key] + addr - a

    objs = {}
    floats = []  # (original address, size) of the float constants reccmp knows only in the original
    for e in compare.get_all():
        t = e.get("type")
        if t in (EntityType.LINE, EntityType.LABEL):
            continue
        kind = EntityType(t).name.lower() if t is not None else "symbol"
        name = e.best_name() or "?"
        if e.orig_addr is not None:
            # reccmp also reports strings it found by scanning the original's data; without a
            # counterpart they only cut other objects short
            if e.recomp_addr is None and kind == "string":
                s = orig.section_of(e.orig_addr)
                if s is not None and s.characteristics & 0x80000000:
                    continue
            ours_addr = to_ours(e.recomp_addr) if e.recomp_addr is not None else None
            if ours_addr is None and t == EntityType.FLOAT:
                floats.append((e.orig_addr, e.get("orig_size") or e.get("size")))
            objs.setdefault(e.orig_addr, Obj(e.orig_addr, ours_addr, name, kind, e.recomp_addr))
        elif e.recomp_addr is not None:
            # known only from our PDB (EH tables, unannotated CRT): placed by infer_ours_only
            objs.setdefault(("ours", e.recomp_addr),
                            Obj(None, to_ours(e.recomp_addr), name, "ours only", e.recomp_addr))

    # VC6 names a float constant by its value (one COMDAT per value, __real@<hex>), so ours is found by the
    # original's bytes, where reccmp knows the size and no paired object has that address of ours (one reccmp
    # knows only from our PDB gives way)
    used = {o.ours for o in objs.values() if o.ours is not None and o.orig is not None}
    ours_only = {o.ours: key for key, o in objs.items() if o.orig is None and o.ours is not None}
    for addr, size in floats:
        value = orig.read(addr, size) if size in (4, 8) else None
        symbol = f"__real@{int.from_bytes(value, 'little'):0{2 * size}x}" if value else None
        ours_addr = ours_map.get(symbol)
        if ours_addr is not None and ours_addr not in used and objs[addr].ours is None:
            objs[addr].ours, objs[addr].pdb = ours_addr, pdb_map.get(symbol)
            used.add(ours_addr)
            objs.pop(ours_only.pop(ours_addr, None), None)

    # imports straight from both import tables
    oi, ui = orig.imports(), ours.imports()
    for name, slot in oi.items():
        o = objs.get(slot)
        if o is None or o.ours is None:
            objs[slot] = Obj(slot, ui.get(name), name, "import")

    result = list(objs.values())
    matched_ours = {o.ours for o in result if o.ours is not None}
    # everything else our map knows about, so the extents of our objects end where they should
    for name, addr in ours_map.items():
        if addr not in matched_ours and ours.section_of(addr) is not None:
            result.append(Obj(None, addr, name, "ours only", pdb_map.get(name)))
            matched_ours.add(addr)
    return result


EH_MAGIC = 0x19930520  # VC6's FuncInfo.magicNumber


class Pairer:
    """Pairs objects reccmp doesn't know in the original with ours, merging with what is known on either side."""

    def __init__(self, objs: list[Obj]):
        self.objs = objs
        self.by_orig = {o.orig: o for o in objs if o.orig is not None}
        self.by_ours = {o.ours: o for o in objs if o.ours is not None}
        self.dropped = set()

    def add(self, a: int, b: int, kind: str, name: str) -> bool:
        """Pair a with b unless either is paired already; False then."""
        oa, ob = self.by_orig.get(a), self.by_ours.get(b)
        if (oa is not None and oa.ours is not None) or (ob is not None and ob.orig is not None):
            return False
        if oa is not None:
            oa.ours = b
            if ob is not None:
                oa.pdb = ob.pdb
                self.dropped.add(id(ob))
        elif ob is not None:
            ob.orig = a
            if ob.kind == "ours only":
                ob.kind = kind
            oa = ob
        else:
            oa = Obj(a, b, name, kind)
            self.objs.append(oa)
        self.by_orig[a] = self.by_ours[b] = oa
        return True

    def finish(self) -> None:
        self.objs[:] = [o for o in self.objs if id(o) not in self.dropped]


def u32_at(pe: PE, va: int) -> int | None:
    data = pe.read(va, 4)
    return struct.unpack("<I", data)[0] if data and len(data) == 4 else None


def pair_initializer_tables(objs: list[Obj], orig: PE, ours: PE) -> None:
    """The entries of the initializer tables (.CRT$XCU, .CRT$XI*) through the initializers they point to, which reccmp
    pairs: entries have no name in the original, and filediff can't place ours where nothing in a table is paired."""
    pairer = Pairer(objs)
    named = {o.name: o for o in objs if o.orig is not None and o.ours is not None}
    for first, last in (("___xc_a", "___xc_z"), ("___xi_a", "___xi_z")):
        a, z = named.get(first), named.get(last)
        if a is None or z is None:
            continue
        ours_entries = {}
        for p in range(a.ours + 4, z.ours, 4):
            ours_entries.setdefault(u32_at(ours, p), p)
        for p in range(a.orig + 4, z.orig, 4):
            target = pairer.by_orig.get(u32_at(orig, p))
            if target is not None and target.ours in ours_entries:
                pairer.add(p, ours_entries[target.ours], "data", f"initializer table entry ({target.name})")
    pairer.finish()


def pair_eh(objs: list[Obj], orig: PE, ours: PE) -> None:
    """VC6's exception handling data has no names reccmp knows in the original: pair it through the functions that
    use it. A paired function's prologue pushes its handler stub (`push -1; push handler`), the stub loads the
    function's FuncInfo (`mov eax, funcinfo; jmp __CxxFrameHandler`), and the FuncInfo points to the unwind map, whose
    entries point to the unwind funclets, and to the try block map, whose catch entries point to the type descriptors
    and the catch funclets."""
    pairer = Pairer(objs)
    add = pairer.add

    def in_section(pe: PE, va: int, executable: bool) -> bool:
        s = pe.section_of(va)
        return s is not None and bool(s.characteristics & 0x20000000) == executable

    u32 = u32_at

    for f in [o for o in objs if o.kind == "function" and o.orig is not None and o.ours is not None]:
        a, b = orig.read(f.orig, 0x20), ours.read(f.ours, 0x20)
        if not a or not b:
            continue
        k = a.find(b"\x6a\xff\x68")
        if k < 0 or k > 0x10 or a[:k + 3] != b[:k + 3]:
            continue
        ha, hb = struct.unpack_from("<I", a, k + 3)[0], struct.unpack_from("<I", b, k + 3)[0]
        if not (in_section(orig, ha, True) and in_section(ours, hb, True)):
            continue
        sa, sb = orig.read(ha, 10), ours.read(hb, 10)
        if not sa or not sb or sa[0] != 0xB8 or sb[0] != 0xB8 or sa[5] != 0xE9 or sb[5] != 0xE9:
            continue
        add(ha, hb, "eh", f"__ehhandler${f.name}")
        fa, fb = struct.unpack_from("<I", sa, 1)[0], struct.unpack_from("<I", sb, 1)[0]
        if u32(orig, fa) != EH_MAGIC or u32(ours, fb) != EH_MAGIC:
            continue
        add(fa, fb, "eh", f"__ehfuncinfo${f.name}")
        states, unwind_a, unwind_b = u32(orig, fa + 4), u32(orig, fa + 8), u32(ours, fb + 8)
        if states and unwind_a and unwind_b:
            add(unwind_a, unwind_b, "eh", f"__unwindtable${f.name}")
            for i in range(states):
                act_a, act_b = u32(orig, unwind_a + 8 * i + 4), u32(ours, unwind_b + 8 * i + 4)
                if act_a and act_b and in_section(orig, act_a, True) and in_section(ours, act_b, True):
                    add(act_a, act_b, "eh", f"__unwindfunclet${f.name}${i}")
        tries, try_a, try_b = u32(orig, fa + 12), u32(orig, fa + 16), u32(ours, fb + 16)
        if tries and try_a and try_b:
            add(try_a, try_b, "eh", f"__tryblocktable${f.name}")
            for i in range(tries):
                n = u32(orig, try_a + 0x14 * i + 12)
                arr_a, arr_b = u32(orig, try_a + 0x14 * i + 16), u32(ours, try_b + 0x14 * i + 16)
                if not (n and arr_a and arr_b):
                    continue
                add(arr_a, arr_b, "eh", f"__catchsym${f.name}${i}")
                for j in range(n):
                    type_a, type_b = u32(orig, arr_a + 16 * j + 4), u32(ours, arr_b + 16 * j + 4)
                    if type_a and type_b:
                        add(type_a, type_b, "eh", f"type descriptor ({f.name})")
                    h_a, h_b = u32(orig, arr_a + 16 * j + 12), u32(ours, arr_b + 16 * j + 12)
                    if h_a and h_b and in_section(orig, h_a, True) and in_section(ours, h_b, True):
                        add(h_a, h_b, "eh", f"__catch${f.name}${i}${j}")
    pairer.finish()


def infer_ours_only(objs: list[Obj], orig: PE, ours: PE) -> None:
    """Our map knows every symbol, the original only the matched ones. Place a symbol that only
    our map has into the original at the same offset from the matched object before it (code and
    data that only moved, like the CRT), as long as that doesn't run into the next known object."""
    orig_starts = sorted(o.orig for o in objs if o.orig is not None)
    orig_only = {o.orig: o for o in objs if o.orig is not None and o.ours is None}
    by_section = defaultdict(list)
    for o in objs:
        if o.ours is not None:
            s = ours.section_of(o.ours)
            if s:
                by_section[s.name].append(o)
    for name, lst in by_section.items():
        lst.sort(key=lambda o: o.ours)
        anchor = None
        for o in lst:
            if o.orig is not None:
                anchor = o
                continue
            if anchor is None:
                continue
            guess = anchor.orig + (o.ours - anchor.ours)
            s = orig.section_of(guess)
            i = bisect.bisect_right(orig_starts, anchor.orig)
            nxt = orig_starts[i] if i < len(orig_starts) else None
            if s is None or s.name != name:
                continue
            if guess in orig_only and orig_only[guess].ours is None:
                # the same object, known to reccmp only in the original
                orig_only[guess].ours, orig_only[guess].pdb = o.ours, o.pdb
                o.ours = None
                anchor = orig_only[guess]
            elif nxt is None or guess < nxt:
                o.orig = guess
                o.kind = "inferred"
    objs[:] = [o for o in objs if o.orig is not None or o.ours is not None]


def branch_fixups(a: bytes, b: bytes, oa: int, ua: int, translate) -> tuple[dict[int, int], int, list[int]]:
    """rel32 calls and jumps aren't base relocations. Find them in the original's code and check
    the rebuild's operand at the same offset against the translated target. Returns
    {offset: 4} for operands to skip in the byte comparison, the number of operands that differ
    only because the target moved, and the offsets of operands that point somewhere else."""
    import capstone

    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    skip, moved, wrong = {}, 0, []
    for insn in md.disasm(a, oa):
        k = insn.address - oa
        raw = bytes(insn.bytes)
        if len(raw) < 5 or not (raw[0] in (0xE8, 0xE9) or (raw[0] == 0x0F and 0x80 <= raw[1] <= 0x8F)):
            continue
        op = k + len(raw) - 4
        if b[k:op] != raw[:-4] or op + 4 > len(b):
            continue
        ta = oa + k + len(raw) + struct.unpack_from("<i", a, op)[0]
        tb = ua + k + len(raw) + struct.unpack_from("<i", b, op)[0]
        if ta == tb - (ua - oa) or translate(ta) == tb:
            if a[op:op + 4] != b[op:op + 4]:
                moved += 1
        else:
            wrong.append(op)
        skip[op] = 4
    return skip, moved, wrong


def assign_extents(objs: list[Obj], orig: PE, ours: PE) -> None:
    def extents(side: str, pe: PE):
        starts = defaultdict(list)
        for o in objs:
            a = getattr(o, side)
            if a is not None:
                s = pe.section_of(a)
                if s:
                    starts[s.name].append(a)
        for s in pe.sections:
            lst = sorted(set(starts[s.name]))
            end = pe.base + s.va + (s.vsize or s.rsize)  # not the file padding after the section
            nxt = {a: (lst[i + 1] if i + 1 < len(lst) else end) for i, a in enumerate(lst)}
            for o in objs:
                a = getattr(o, side)
                if a in nxt and pe.section_of(a) is s:
                    setattr(o, side + "_end", nxt[a])

    extents("orig", orig)
    extents("ours", ours)


def compare_content(o: Obj, orig: PE, ours: PE, translate) -> None:
    osz, usz = o.orig_end - o.orig, o.ours_end - o.ours
    a, b = orig.read(o.orig, osz), ours.read(o.ours, usz)
    if osz != usz:
        o.status = "size"
        o.notes.append(f"size 0x{osz:x} vs 0x{usz:x} ({'+' if usz > osz else '-'}0x{abs(usz - osz):x} in ours)")
    if a is None or b is None:
        if o.status != "size":
            o.status = "bss"
        return
    n = min(len(a), len(b))
    real = moved = wrong = 0
    skip = {}
    s = orig.section_of(o.orig)
    if s is not None and s.characteristics & 0x20000000:  # executable
        skip, moved, wrong_branches = branch_fixups(a[:n], b[:n], o.orig, o.ours, translate)
        wrong = len(wrong_branches)
        o.diffs.extend((off, 4, "branch") for off in wrong_branches)
    orig_rvas, orig_ts = orig.export_fields()
    ours_rvas, ours_ts = ours.export_fields()
    i = 0
    while i < n:
        if i in skip:
            i += skip[i]
            continue
        if o.orig + i == orig_ts and o.ours + i == ours_ts:
            if a[i:i + 4] != b[i:i + 4]:
                o.notes.append("export timestamp (link time)")
            i += 4
            continue
        if a[i] != b[i] and not orig.relocs and not ours.relocs:
            # An EXE has no base relocations to say where the pointers are. Take a differing dword
            # whose original value translates to ours as one, anything else stays a byte difference.
            w = next((w for w in range(max(i - 3, 0), i + 1) if w + 4 <= n
                      and translate(struct.unpack_from("<I", a, w)[0]) == struct.unpack_from("<I", b, w)[0]), None)
            if w is not None:
                moved += 1
                i = w + 4
                continue
        is_rva = o.orig + i in orig_rvas and o.ours + i in ours_rvas
        if (is_rva or (o.orig + i in orig.relocs and o.ours + i in ours.relocs)) and i + 4 <= n:
            va = struct.unpack_from("<I", a, i)[0]
            vb = struct.unpack_from("<I", b, i)[0]
            if is_rva:
                va, vb = va + orig.base, vb + ours.base
            if va != vb:
                if translate(va) == vb:
                    moved += 1
                else:
                    wrong += 1
                    o.diffs.append((i, 4, "pointer"))
            i += 4
            continue
        if a[i] != b[i]:
            real += 1
            if o.diffs and o.diffs[-1][2] == "bytes" and o.diffs[-1][0] + o.diffs[-1][1] == i:
                o.diffs[-1] = (o.diffs[-1][0], o.diffs[-1][1] + 1, "bytes")
            else:
                o.diffs.append((i, 1, "bytes"))
        i += 1
    if real or wrong:
        o.status = o.status or "content"
        if real:
            o.notes.append(f"{real} bytes differ")
        if wrong:
            o.notes.append(f"{wrong} pointers to different targets")
    elif o.status != "size":
        o.status = "moved pointers" if moved else "identical"
    if moved and o.status != "moved pointers":
        o.notes.append(f"{moved} pointers differ only by moved targets")


def analyse(compare: Compare, target, orig: PE, ours: PE) -> tuple[list[Obj], Callable[[int], int | None],
                                                                   Contributions]:
    """Every object of both binaries, paired, with its extents and the comparison of its bytes; the function that
    gives an original address's place in ours (None where no paired object holds it); and the PDB build's section
    contributions."""
    pdb_path = Path(target.recompiled_path)
    pdb_map = load_map(pdb_path.with_suffix(".map"))
    ours_map = load_map(ours.path.with_suffix(".map"))
    contributions = Contributions(Path(target.recompiled_pdb), PE(pdb_path))
    objs = build_objects(compare, pdb_map, ours_map, orig, ours, contributions,
                         load_map_objects(pdb_path.with_suffix(".map")), load_map_objects(ours.path.with_suffix(".map")))
    pair_eh(objs, orig, ours)
    pair_initializer_tables(objs, orig, ours)
    infer_ours_only(objs, orig, ours)
    assign_extents(objs, orig, ours)
    pairs = sorted((o for o in objs if o.orig is not None and o.ours is not None), key=lambda o: o.orig)
    starts = [o.orig for o in pairs]

    def translate(v: int) -> int | None:
        i = bisect.bisect_right(starts, v) - 1
        if i < 0:
            return None
        o = pairs[i]
        if v >= o.orig_end and o.orig_end:
            return None
        return o.ours + v - o.orig

    for o in pairs:
        if o.orig_end and o.ours_end:
            compare_content(o, orig, ours, translate)
    return objs, translate, contributions


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--target", default="RWDATA")
    parser.add_argument("--pdb-build", default=str(REPO / "build" / "vc6-pdb"), help="build tree reccmp uses")
    parser.add_argument("--ours", help="byte-exact build of the binary (default: same path under build/vc6)")
    parser.add_argument("--orig", help="original binary (default: the target's); for a build with the target's code "
                                       "and layout, such as Steam's language setups")
    parser.add_argument("--objects", action="store_true", help="list every object, not just problems")
    parser.add_argument("--bytes", metavar="ADDR", help="dump the differing bytes of the object at this original address")
    args = parser.parse_args()

    logging.basicConfig(level=logging.ERROR)
    target = RecCmpProject.from_directory(Path(args.pdb_build)).get(args.target)
    compare = Compare.from_target(target)
    pdb_path = Path(target.recompiled_path)
    ours_path = Path(args.ours) if args.ours else Path(str(pdb_path).replace("vc6-pdb", "vc6"))
    orig, ours = PE(Path(args.orig) if args.orig else Path(target.original_path)), PE(ours_path)

    print(f"original: {orig.path}\nrebuild:  {ours.path}\n")
    same = sum(x == y for x, y in zip(orig.data, ours.data))
    print(f"file size 0x{len(orig.data):x} vs 0x{len(ours.data):x}; "
          f"{same} of {len(orig.data)} bytes identical at the same offset ({100 * same / len(orig.data):.1f}%)\n")

    print("== Headers")
    stub = orig.data[:orig.pe] == ours.data[:ours.pe]
    print(f"  DOS header, stub and Rich header (0x0-0x{orig.pe:x}): {'identical' if stub else 'DIFFER'}")
    for n, _, _ in COFF_FIELDS:
        if orig.coff[n] != ours.coff[n]:
            note = "  (link time, VC6 LINK always writes the current time)" if n == "TimeDateStamp" else ""
            print(f"  COFF {n}: 0x{orig.coff[n]:x} vs 0x{ours.coff[n]:x}{note}")
    for n, _, _ in OPT_FIELDS:
        if orig.opt[n] != ours.opt[n]:
            print(f"  Optional {n}: 0x{orig.opt[n]:x} vs 0x{ours.opt[n]:x}")
    for i, (x, y) in enumerate(zip(orig.dirs, ours.dirs)):
        if x != y:
            print(f"  Directory {DIRECTORIES[i]}: rva 0x{x[0]:x} size 0x{x[1]:x} vs rva 0x{y[0]:x} size 0x{y[1]:x}")
    ots, oexp = orig.exports()
    uts, uexp = ours.exports()
    if ots != uts:
        print(f"  Export directory TimeDateStamp: 0x{ots:x} vs 0x{uts:x}  (link time)")
    if set(oexp) != set(uexp):
        print(f"  Export names differ: only orig {sorted(set(oexp) - set(uexp))}, only ours {sorted(set(uexp) - set(oexp))}")
    oi, ui = orig.imports(), ours.imports()
    if list(oi) != list(ui):
        print(f"  Import order or set differs: only orig {sorted(set(oi) - set(ui))}, only ours {sorted(set(ui) - set(oi))}")
    print(f"  base relocations: {len(orig.relocs)} vs {len(ours.relocs)}")

    print("\n== Sections (orig vs ours)")
    for s, t in zip(orig.sections, ours.sections):
        diff = [f"{k} 0x{getattr(s, k):x} vs 0x{getattr(t, k):x}" for k in ("vsize", "va", "rsize", "raw")
                if getattr(s, k) != getattr(t, k)]
        print(f"  {s.name:8} va 0x{s.va:x} vsize 0x{s.vsize:x} raw 0x{s.rsize:x}" + ("  | " + ", ".join(diff) if diff else "  | same"))

    objs, _, _ = analyse(compare, target, orig, ours)
    pairs = sorted((o for o in objs if o.orig is not None and o.ours is not None), key=lambda o: o.orig)

    if args.bytes:
        addr = int(args.bytes, 16)
        o = next((p for p in pairs if p.orig <= addr < p.orig_end), None)
        if o is None:
            raise SystemExit(f"no matched object at 0x{addr:x}")
        print(f"{o.name}: orig 0x{o.orig:x}-0x{o.orig_end:x}, ours 0x{o.ours:x}-0x{o.ours_end:x}, {o.status}"
              + (" | " + "; ".join(o.notes) if o.notes else ""))
        for off, length, kind in o.diffs:
            a = orig.read(o.orig + off, length).hex(" ")
            b = ours.read(o.ours + off, length).hex(" ")
            print(f"  +0x{off:04x} {kind:7} orig {o.orig + off:08x}: {a}\n  {'':15} ours {o.ours + off:08x}: {b}")
        return

    for s in orig.sections:
        sec = [o for o in objs if o.orig is not None and orig.section_of(o.orig) is s]
        sec.sort(key=lambda o: o.orig)
        ours_sec = [o for o in objs if o.ours is not None and ours.section_of(o.ours) is not None
                    and ours.section_of(o.ours).name == s.name]
        if not sec and not ours_sec:
            continue
        counts = Counter(o.status or ("orig only" if o.ours is None else "?") for o in sec)
        print(f"\n== {s.name}: {len(sec)} known objects in the original; " + ", ".join(f"{v} {k}" for k, v in counts.most_common()))

        # where the layout shifts: the offset between orig and ours changes
        last_delta = None
        order = [o for o in sec if o.ours is not None]
        out_of_order = 0
        for x, y in zip(order, order[1:]):
            if y.ours < x.ours:
                out_of_order += 1
        if out_of_order:
            print(f"  {out_of_order} objects are in a different order in ours (an object placed before its predecessor)")
        for o in sec:
            delta = (o.ours - o.orig) if o.ours is not None else None
            shift = delta is not None and delta != last_delta
            show = args.objects or o.status not in ("identical", "moved pointers", "bss") or o.ours is None
            if shift and last_delta is not None:
                show = True
            if show:
                d = f"{delta:+#x}" if delta is not None else "  -  "
                ours_s = f"{o.ours:08x}" if o.ours is not None else "--------"
                status = o.status or ("orig only" if o.ours is None else "")
                if shift and last_delta is not None:
                    status = (status + ", " if status else "") + f"layout shifts here (was {last_delta:+#x})"
                size = f"0x{o.orig_end - o.orig:x}" if o.orig_end else "?"
                print(f"  {o.orig:08x} {ours_s} {d:>8}  {size:>7}  {o.kind:8}  {o.name[:60]:60}  {status}"
                      + (" | " + "; ".join(o.notes) if o.notes else ""))
            if delta is not None:
                last_delta = delta
        only_ours = [o for o in ours_sec if o.orig is None]
        if only_ours and args.objects:
            print(f"  symbols in ours without a known original: {len(only_ours)}")
            for o in sorted(only_ours, key=lambda o: o.ours):
                print(f"           {o.ours:08x}            0x{o.ours_end - o.ours:x}  {o.name}")
    print()


if __name__ == "__main__":
    main()
