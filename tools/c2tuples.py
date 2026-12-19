"""Dump C2's intermediate code for one function: its symbols with their numbers, and its tuples between passes.

VC6's code generator (SP5+PP's C2.DLL, 13.00.9044) keeps a function as a list of tuples, one operation each with
its operands. After inlining, its tree pass (`optimize.c`, `0x1071d3dd`) gives every operand a hash and sorts the
operands of each commutative operation by it, highest first (`0x1071f5e8`; the comparison `0x10724175` in a stable
merge sort, `0x10725527`), and the global optimizer sorts again what it changes. The first operand is the one the
code loads (`fld [a]; fmul [b]`, `mov eax, [a]; add eax, [b]`), so this hash decides which of two memory operands
comes first. The hash (`0x1071f734`, `0x1071f7f0`), a dword at the operand's `+0xc`:

- bits 24 to 31 a depth and bits 16 to 23 a size for an operand that is itself an expression, so the deeper one
  goes first; for a leaf, bit 16 unless it is a constant;
- a variable: its symbol number shifted left by 5 (a compiler temporary by 6), 16 bits;
- an indirection: `(base's hash << 8) + (offset, its two halves xored) + 7`, 16 bits. So of a pointer variable's
  number only the low 3 bits are left: two loads through two pointers come in the order of their numbers mod 8,
  the higher first, and through one pointer the higher offset first; a tie keeps the source's order;
- an integer constant its value folded to 16 bits, a float constant its bits' two halves xored.

A symbol's number is its slot in the function's symbol table: `this` is 1, the parameters follow from the last to
the first, then the locals in the order of their declarations and the compiler's own temporaries where the source
makes them (a class returned by value takes one, a class object whose address a constructor takes two). The
inliner takes the slots behind them (`0x10701701`): for each call it inlines, one for `this`, one for each
parameter from the last to the first, one for each of the callee's locals, then the nested calls' in turn, and one
for a result returned by value. When the call is done it frees (`0x1071d343`) the slots of the parameters it could
substitute (a plain variable, a constant, an expression the body uses once): `this` first, then the others from
the first to the last. A freed slot keeps its number and is the next one handed out, last freed first, before any
new one. So a variable's number depends on every inlined call before it: a getter by value keeps a slot (its
result takes the one its `this` freed), a getter by reference keeps none, and the `this` of the second of two
operator calls takes the slot the first one's argument freed. `--slots` prints the sequence.

    .venv/Scripts/python tools/c2tuples.py ls3df/I3D/visuals/I3d_morph.cpp "UpdateMorphLod@morphBase@@QAEXH" \
        --target-dir ls3df --symbols                 # the symbols with their numbers
    ... --phase trees --grep " mul "                 # the multiplies after the tree pass, operands with hashes
    ... --slots                                      # the inliner's slots: new, reused and freed, in order
    ... --spec spec.py --variant NAME                # a variants spec's variant, header edits included
    ... --out DIR                                    # every phase into DIR, one file each

Phases: `read` (as the front end wrote it, calls not yet inlined), `inlined` (after `0x10740f87`), `trees` (after
the tree pass, the default), `optimized` (after the global optimizer, `0x1073e0ee`), `lowered` (after
`0x10728f2e`). A tuple prints as its opcode, the line (counted from the function's first), `results <= operands`;
an operand as its kind (`reg` a variable or temporary in a register candidate, `mem` a variable, `&` an address,
`*` an indirection, whose base and index are the next operands of the tuple, `#` a constant), its type and
`h=` its hash. Compiler temporaries are named by their numbers (`t5d`); the tuples' own results have numbers from
0x40 and aren't listed among the symbols, an inlined body's copies of its by-value arguments have theirs from
0x100. Only the 13.00.9044 C2.DLL is traced; build the vc6 preset first (the command lines come from it).
"""
import argparse
import hashlib
import re
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import c2trace  # noqa: E402
import variants  # noqa: E402

REPO = variants.REPO
SLOT_NEW, SLOT_REUSED, SLOT_FREED = 0x10701797, 0x107017C0, 0x1071D387    # the number in edx, edx, ebp
FIRST_PASS, FIRST_PASS_DONE = 0x1071CD7E, 0x1076E0E7                         # the function in esi at both
PHASES = {"read": 0x1076E0E2, "inlined": 0x1071CD83, "trees": 0x1071CE6F, "optimized": 0x1076E0F6,
          "lowered": 0x1076E0FD}
OPCODES = {0x25C: "=", 0x25D: "=", 0x25E: "=", 0x260: "conv", 0x26C: "copy", 0x26D: "?:", 0x26E: "add", 0x26F: "sub",
           0x270: "mul", 0x273: "and", 0x27E: "cmp", 0x286: "call", 0x287: "jcc", 0x288: "jmp"}
KINDS = {1: "reg", 2: "mem", 3: "&", 4: "label", 5: "*", 6: "*", 7: "#", 9: "#f"}


class Dumper:
    def __init__(self, function):
        self.function = function
        self.dumps = {}                 # phase -> (name, [tuple lines], {symbol address: (number, name, size)})
        self.slots, self.tracing = [], False
        self.current = False            # whether the function C2 works on is one this dumps, from its first phase

    def first_pass(self, ctx, mem):
        self.tracing = self.function in (mem.cstr(mem.u32(mem.u32(ctx.Esi) + 0x18)) or "?")

    def first_pass_done(self, ctx, mem):
        self.tracing = False

    def slot(self, kind, number):
        if self.tracing:
            self.slots.append((kind, number))

    def symbol(self, mem, sym, symbols):
        if not sym:
            return "null"
        number = mem.u32(sym + 0x1C)
        entry = mem.u32(sym)
        name = mem.cstr(mem.u32(entry + 0x18)) if entry else None
        name = name.removeprefix("_") if name else f"t{number:x}"
        symbols[sym] = (number, name, mem.u32(sym + 0x20), mem.u32(sym + 4) & 0xFF)
        return name

    def operand(self, mem, op, symbols):
        b = mem.read(op, 0x30)
        if len(b) < 0x30:
            return "?"
        d = struct.unpack("<12I", b)
        kind, typ = b[8], struct.unpack_from("<H", b, 0xA)[0]
        text = KINDS.get(kind, f"k{kind}")
        if kind in (1, 2, 3):
            text += " " + self.symbol(mem, d[5], symbols)
        elif kind == 7:
            text += f"{d[6]:x}"
        elif kind in (5, 6) and d[11]:
            text += f"+{d[11]:x}"
        return f"[{text} :{typ:04x} h={d[3]:x}]"

    def dump(self, phase, ctx, mem):
        func = ctx.Esi
        name = mem.cstr(mem.u32(mem.u32(func) + 0x18)) or "?"
        if phase == "read":
            self.current = self.function in name
        if self.function not in name:
            return
        lines, symbols = [], {}
        block = mem.u32(mem.u32(func + 8)) if mem.u32(func + 8) else 0
        blocks = 0
        while block and blocks < 10000:
            first, last = mem.u32(block + 0x1C), mem.u32(block + 0x20)
            lines.append(f"block {blocks}")
            t, count = first, 0
            while t and count < 100000:
                b = mem.read(t, 0x30)
                d = struct.unpack("<12I", b)
                if b[9] & 1:                    # a real instruction: labels and markers have other layouts
                    line = struct.unpack_from("<H", b, 0x10)[0]
                    ops = []
                    for head in (d[8], d[7]):
                        chain, k, n = [], head, 0
                        while k and n < 32:
                            chain.append(self.operand(mem, k, symbols))
                            k, n = mem.u32(k), n + 1
                        ops.append(" ".join(chain))
                    op = OPCODES.get(d[1], f"{d[1]:x}")
                    lines.append(f"  {op:5s} L{line:<4d} {ops[0]}  <=  {ops[1]}")
                if t == last:
                    break
                t, count = mem.u32(t), count + 1
            block, blocks = mem.u32(block), blocks + 1
        self.dumps[phase] = (name, lines, symbols)


def render_symbols(symbols):
    out = ["  number  mod 8  size  name"]
    for number, name, size, kind in sorted(set(symbols.values())):
        if kind != 3:                           # the tuples' own temporaries are numbered apart, from 0x40
            out.append(f"  {number:6d}  {number % 8:5d}  {size:4x}  {name}")
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("source", help="the source file, as the vc6 build compiles it")
    ap.add_argument("function", help="(part of) the function's decorated name")
    ap.add_argument("--phase", default="trees", choices=list(PHASES), help="the phase to print (default trees)")
    ap.add_argument("--symbols", action="store_true", help="print the phase's symbols with their numbers instead")
    ap.add_argument("--grep", help="only the tuple lines matching this regular expression")
    ap.add_argument("--slots", action="store_true", help="print the symbol slots the first pass (the inliner and "
                    "the tree pass) takes new, reuses and frees, in order, instead")
    ap.add_argument("--out", help="write every phase into this directory (tuples and symbols)")
    ap.add_argument("--target-dir", default="", help="the target's folder in the build tree whose command line to "
                    "use (ls3df_1_1, setup_czech)")
    ap.add_argument("--edited", help="compile this file in place of the source")
    ap.add_argument("--spec", help="a tools/variants.py spec; with --variant, compile that variant's edits")
    ap.add_argument("--variant", help="the variant of --spec to compile")
    args = ap.parse_args()
    if bool(args.spec) != bool(args.variant):
        sys.exit("--spec and --variant go together")

    source = (REPO / args.source).resolve()
    work = Path(tempfile.mkdtemp(prefix="c2tuples"))
    reference = hashlib.sha256(c2trace.C2_REFERENCE.read_bytes()).digest()

    def is_c2(path):
        p = Path(path.removeprefix("\\\\?\\"))
        return p.name.lower() == "c2.dll" and hashlib.sha256(p.read_bytes()).digest() == reference

    dumper = Dumper(args.function)
    breakpoints = {addr: (lambda ctx, mem, phase=phase: dumper.dump(phase, ctx, mem)) for phase, addr in PHASES.items()}
    if args.slots:
        breakpoints.update({FIRST_PASS: dumper.first_pass, FIRST_PASS_DONE: dumper.first_pass_done,
                            SLOT_NEW: lambda ctx, mem: dumper.slot("new", ctx.Edx),
                            SLOT_REUSED: lambda ctx, mem: dumper.slot("reused", ctx.Edx),
                            SLOT_FREED: lambda ctx, mem: dumper.slot("freed", ctx.Ebp)})
    env = variants.preset_env("vc6")
    state = {}
    # C2's driver takes each function through the phases in order, `read` first (the first pass, with the slots, comes
    # between `read` and `optimized`): every breakpoint but `read`'s is set only while the function is one to dump
    gated = set(breakpoints) - {PHASES["read"]}

    def compile_under_debugger(cmd, cwd):
        with open(work / "cl.txt", "w+") as output:
            state["traced"] = c2trace.debug(cmd, str(cwd), env, breakpoints, is_c2, output, gated,
                                            lambda: dumper.current)
            output.seek(0)
            state["log"] = output.read()

    if args.spec:
        spec = {"REPO": REPO}
        exec(Path(args.spec).read_text(), spec)
        edits = {v[0]: v[1] for v in spec["VARIANTS"]}.get(args.variant)
        if edits is None:
            sys.exit(f"no variant {args.variant!r} in {args.spec}")
        texts, err = variants.apply_edits(source, edits)
        if err:
            sys.exit(err)

        class Runner:                           # variants.compile_object's compile, run under the debugger
            @staticmethod
            def run(cmd, env=None, cwd=None, **_):
                compile_under_debugger(cmd, cwd)
                return argparse.Namespace(returncode=0, stdout=state["log"], stderr="")

        command = variants.compile_command(source, Path(args.target_dir))     # runs Ninja itself: before the swap
        real, variants.subprocess = variants.subprocess, Runner
        try:
            obj, error = variants.compile_object(command, env, source, texts, {}, work)
        finally:
            variants.subprocess = real
        if obj is None:
            sys.exit(f"the compile failed:\n{error}")
    else:
        cmd = c2trace.command(source, Path(args.edited).resolve() if args.edited else None, work, args.target_dir)
        compile_under_debugger(cmd, variants.BUILD)
        if not (work / "trace.obj").exists():
            sys.exit(f"the compile failed:\n{cmd}\n{state['log']}")
    if not state.get("traced"):
        sys.exit(f"{args.source} isn't compiled with the 13.00.9044 C2.DLL")
    if not dumper.dumps:
        sys.exit(f"no function matching {args.function!r}")

    if args.out:
        out = Path(args.out)
        out.mkdir(parents=True, exist_ok=True)
        for phase, (name, lines, symbols) in dumper.dumps.items():
            (out / f"{phase}.txt").write_text("\n".join([name] + lines + ["symbols"] + render_symbols(symbols)) + "\n")
        print(f"{', '.join(dumper.dumps)} written to {out}")
        return
    if args.phase not in dumper.dumps:
        sys.exit(f"the function didn't reach the phase {args.phase}")
    name, lines, symbols = dumper.dumps[args.phase]
    if args.slots:
        print(f"{name}, slots (numbers in hex)")
        row = []
        for kind, number in dumper.slots:
            row.append(f"{kind} {number:x}")
            if len(row) == 8:
                print("  " + ", ".join(row))
                row = []
        if row:
            print("  " + ", ".join(row))
        return
    print(f"{name}, {args.phase}")
    if args.symbols:
        print("\n".join(render_symbols(symbols)))
        return
    pattern = re.compile(args.grep) if args.grep else None
    for line in lines:
        if not pattern or pattern.search(line):
            print(line)


if __name__ == "__main__":
    main()
