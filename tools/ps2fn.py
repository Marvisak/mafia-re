"""Disassemble a function of the PS2 build (`target/SLUS_206.71`) by name, or list a source file's functions.

The PS2 ELF has a full symbol table (every function with a size), so the function to read comes from a name and
the bytes from the ELF; Capstone (MIPS64, little-endian) disassembles them. R5900's multimedia instructions and
a few others come out as `.byte`, which never matters for the game code this reads. Names are CodeWarrior's
(`GetChildFrame__9I3D_frameFPCcUi`), see the project notes for the mangling.

    .venv/Scripts/python tools/ps2fn.py GetChildFrame            # every symbol containing the text, then the code
    .venv/Scripts/python tools/ps2fn.py GetChildFrame__9I3D_frameFPCcUi --exact
    .venv/Scripts/python tools/ps2fn.py --list I3D_shadow        # only the matching symbols (name, address, size)
    .venv/Scripts/python tools/ps2fn.py --file multiloop.cpp     # the functions of one source file
    .venv/Scripts/python tools/ps2fn.py --files                  # every source file, in link order

Branch targets and `jal` destinations are resolved to symbol names where one exists, and calls to a symbol print its
name, so the structure of a function (loops, which helper is a call and which is inlined) reads off the listing. Data
references through `lui`/`addiu` pairs aren't resolved.

The ELF names no files but through `__sinit_<file>.cpp`, which every game and engine file has (the math header's
statics, `ZeroSVector` and the direction tables, need it), so that list is complete, in link order (the table of
`.p__sinit_` pointers). Which functions a file holds comes from three facts: each file's initialized data starts with
its own `ZeroSVector`, which its `__sinit_` writes; the symbol table keeps each file's local symbols together (the
globals are hashed); and a relocation names the symbol it uses. So a function that uses a file-local symbol (a
literal `@NNN`, a static, a `static` function) belongs to that file, and the code between two functions of one file
is that file's. The rest lies where two files meet, or is a whole small file that uses no local symbol: those
functions are listed with `?`, and their class names show where the files meet.
"""

import argparse
import bisect
import struct
import sys
from pathlib import Path

import capstone

REPO = Path(__file__).resolve().parent.parent
ELF = REPO / "target" / "SLUS_206.71"


def read_elf(path):
    data = path.read_bytes()
    assert data[:4] == b"\x7fELF"
    e_shoff = struct.unpack_from("<I", data, 0x20)[0]
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    sections = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        name, typ, flags, addr, offset, size, link, info, align, entsize = (
            struct.unpack_from("<IIIIIIIIII", data, off)
        )
        sections.append(
            dict(
                name=name,
                type=typ,
                addr=addr,
                offset=offset,
                size=size,
                link=link,
                entsize=entsize,
            )
        )
    shstr = sections[e_shstrndx]
    for s in sections:
        n = shstr["offset"] + s["name"]
        s["name"] = data[n : data.index(b"\0", n)].decode()
    symtab = next(s for s in sections if s["type"] == 2)
    strtab = sections[symtab["link"]]
    symbols = []
    for i in range(symtab["size"] // 16):
        st_name, st_value, st_size, st_info, st_other, st_shndx = struct.unpack_from(
            "<IIIBBH", data, symtab["offset"] + i * 16
        )
        n = strtab["offset"] + st_name
        name = data[n : data.index(b"\0", n)].decode(errors="replace")
        symbols.append((name, st_value, st_size, st_info & 0xF, st_info >> 4))
    return data, sections, symbols


def bytes_at(data, sections, addr, size):
    for s in sections:
        if s["type"] == 1 and s["addr"] <= addr < s["addr"] + s["size"]:
            o = s["offset"] + addr - s["addr"]
            return data[o : o + size]
    raise KeyError(f"no section holds {addr:#x}")


def read_relocations(data, sections):
    """Every relocation of the image as (offset, symbol index), by offset."""
    rels = []
    for s in sections:
        if s["type"] == 9:  # SHT_REL
            for o in range(s["offset"], s["offset"] + s["size"], 8):
                r_offset, r_info = struct.unpack_from("<II", data, o)
                rels.append((r_offset, r_info >> 8))
    rels.sort()
    return rels


def map_files(data, sections, symbols):
    """The source files in link order, the code's functions as (address, size, name) by address, and the file each
    function belongs to where a file-local symbol shows it (address -> index into the files)."""
    rels = read_relocations(data, sections)
    offsets = [r[0] for r in rels]

    def used(addr, size):
        i, j = bisect.bisect_left(offsets, addr), bisect.bisect_left(offsets, addr + size)
        return [rels[k][1] for k in range(i, j)]

    files = [n[len(".p__sinit_"):] for n, v, *_ in sorted(
        (s for s in symbols if s[0].startswith(".p__sinit_")), key=lambda s: s[1])]
    index = {f: i for i, f in enumerate(files)}
    funcs_by_name = {}
    for name, value, size, typ, bind in symbols:
        if typ == 2 and size:
            funcs_by_name.setdefault(name, (value, size))

    # each file's initialized data starts with its ZeroSVector, which its __sinit_ writes
    anchors = []
    for i, f in enumerate(files):
        addr, size = funcs_by_name.get("__sinit_" + f, (0, 0))
        zero = {symbols[k][1] for k in used(addr, size) if symbols[k][0] == "ZeroSVector"}
        if len(zero) == 1:
            anchors.append((zero.pop(), i))
    anchors.sort()
    starts = [a for a, _ in anchors]
    data_lo = starts[0]
    data_hi = min(s[1] for s in symbols if s[3] == 2 and s[2] and s[1] > starts[-1])  # the __sinit_ code after it

    # the local symbols are grouped by file: each file's group spans its known members
    nloc = max(i for i, s in enumerate(symbols) if s[4] == 0) + 1
    span = {}

    def member(i, f):
        lo, hi = span.get(f, (i, i))
        span[f] = (min(lo, i), max(hi, i))

    for i in range(nloc):
        name, value, size, typ, bind = symbols[i]
        if typ != 2 and data_lo <= value < data_hi:
            member(i, anchors[bisect.bisect_right(starts, value) - 1][1])
        elif name.startswith(("__sinit_", ".p__sinit_")):
            member(i, index[name.split("__sinit_", 1)[1]])
    groups = sorted((lo, hi, f) for f, (lo, hi) in span.items())
    group_starts = [g[0] for g in groups]

    def file_of_local(i):
        k = bisect.bisect_right(group_starts, i) - 1
        if k >= 0 and i <= groups[k][1]:
            return groups[k][2]
        return None

    funcs = sorted({(v, sz, n) for n, v, sz, t, b in symbols
                    if t == 2 and sz and v < data_lo and not n.startswith("__sinit_")})
    own_index = {symbols[i][1]: i for i in range(nloc) if symbols[i][3] == 2 and symbols[i][2]}
    owner = {}
    for addr, size, name in funcs:
        found = {file_of_local(k) for k in used(addr, size) if k < nloc} - {None}
        if addr in own_index:
            found |= {file_of_local(own_index[addr])} - {None}
        if len(found) == 1:
            owner[addr] = found.pop()
    return files, funcs, owner


def file_ranges(files, funcs, owner):
    """Per file: the indices into funcs of its first and last attributed function, or None."""
    ranges = [None] * len(files)
    for k, (addr, size, name) in enumerate(funcs):
        f = owner.get(addr)
        if f is not None:
            ranges[f] = (ranges[f][0] if ranges[f] else k, k)
    return ranges


def print_file(files, funcs, owner, want):
    matches = [i for i, f in enumerate(files) if f.lower() == want.lower()]
    if not matches:
        print("no file", want, "(--files lists them)")
        return 1
    f = matches[0]
    ranges = file_ranges(files, funcs, owner)
    before = next((ranges[g][1] for g in range(f - 1, -1, -1) if ranges[g]), -1)
    after = next((ranges[g][0] for g in range(f + 1, len(files)) if ranges[g]), len(funcs))
    first, last = ranges[f] if ranges[f] else (after, after - 1)
    print(f"{files[f]}: {'no function uses a local symbol of it' if not ranges[f] else ''}".rstrip())
    for k in range(before + 1, after):
        addr, size, name = funcs[k]
        mark = " " if first <= k <= last else "?"
        print(f"{mark} {addr:#010x} {size:6d}  {name}")
    return 0


def print_files(files, funcs, owner):
    ranges = file_ranges(files, funcs, owner)
    for f, name in enumerate(files):
        if ranges[f]:
            a, b = funcs[ranges[f][0]], funcs[ranges[f][1]]
            n = ranges[f][1] - ranges[f][0] + 1
            print(f"{f:3}  {a[0]:#010x}-{b[0] + b[1]:#010x}  {n:4} function{'s' if n != 1 else ' '}  {name}")
        else:
            print(f"{f:3}  {'':21}     ?            {name}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("name", nargs="?", help="symbol name or a part of it")
    ap.add_argument("--file", help="list the functions of this source file (`multiloop.cpp`)")
    ap.add_argument("--files", action="store_true", help="list the source files in link order with their code")
    ap.add_argument(
        "--exact", action="store_true", help="the whole name, not a substring"
    )
    ap.add_argument(
        "--list", action="store_true", help="list the matching symbols only"
    )
    ap.add_argument("--elf", default=str(ELF))
    args = ap.parse_args()

    data, sections, symbols = read_elf(Path(args.elf))
    if args.file or args.files:
        files, funcs, owner = map_files(data, sections, symbols)
        if args.files:
            return print_files(files, funcs, owner)
        return print_file(files, funcs, owner, args.file)
    if not args.name:
        ap.error("a function name, --file or --files")
    by_addr = {}
    for name, value, size, typ, bind in symbols:
        if typ == 2 and value:  # STT_FUNC
            by_addr.setdefault(value, name)
    matches = [
        s
        for s in symbols
        if s[3] == 2
        and (s[0] == args.name if args.exact else args.name.lower() in s[0].lower())
    ]
    if not matches:
        print("no function symbol matches", args.name)
        return 1
    for name, value, size, typ, bind in matches:
        print(f"{value:#010x} {size:6d}  {'local ' if bind == 0 else 'global'}  {name}")
    if args.list or len(matches) > 1 and not args.exact:
        if len(matches) > 1 and not args.list:
            print("\nseveral match; pass the whole name with --exact")
        return 0

    name, addr, size, _, _ = matches[0]
    code = bytes_at(data, sections, addr, size)
    md = capstone.Cs(
        capstone.CS_ARCH_MIPS, capstone.CS_MODE_MIPS64 | capstone.CS_MODE_LITTLE_ENDIAN
    )
    md.skipdata = True
    print(f"\n{name} ({addr:#x}, {size} bytes)")
    for insn in md.disasm(code, addr):
        text = f"{insn.mnemonic} {insn.op_str}".strip()
        for tok in insn.op_str.replace(",", " ").split():
            if tok.startswith("0x"):
                try:
                    v = int(tok, 16)
                except ValueError:
                    continue
                if v in by_addr:
                    text += f"    ; {by_addr[v]}"
                elif addr <= v < addr + size:
                    text += f"    ; +{v - addr:#x}"
        print(f"  {insn.address:#x}  {text}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
