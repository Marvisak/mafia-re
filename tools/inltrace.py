"""Trace the inlining decisions VC6's back end makes for a source file.

Whether VC6 inlines a call isn't a property of the callee: C2 (P2\\inline.c) decides call by call against a budget of
the function being compiled, and stops inlining altogether once the function has grown past a fixed size. This tool
compiles a source file with the `vc6` build's command line under a small debugger (tools/c2trace.py's) and prints
those decisions with the numbers behind them, so a call the original makes out of line where ours inlines it (or the
reverse) can be read off instead of probed with padding.

The rule, as C2 13.00.9044 has it (the addresses are in its docstring's constants below):

- Every function has a size, which the front end computes and writes into the IL (a 16-bit count: `((void)0);` is
  2, an empty accessor about 17 to 24, a one-statement vector operator about 50 to 70).
- For a function being compiled: budget = 2 * its size, at least 1000 and at most 35000; total = its size.
- Its call sites to inline candidates are taken in order, n of them still to come (this one included). A callee is
  inlined unless
    - the nesting is deeper than the site's limit (8), or
    - total is above 35000 (the cap: nothing but `__forceinline` functions is inlined from there on), or
    - its size is above 40 and above what is left of the budget.
  A callee of 40 or less is inlined whatever the budget.
- An inlined callee adds its size to total, and takes it from the budget if it is above 40. Its own call sites are
  then decided the same way with budget / n as their budget; what they spend is taken from the caller's budget and
  added to total once more. A `__forceinline` callee is always inlined and counts for neither.

    .venv/Scripts/python tools/inltrace.py ls3df/I3D/visuals/I3d_lit_object.cpp            # each function's numbers
    .venv/Scripts/python tools/inltrace.py ls3df/I3D/visuals/I3d_lit_object.cpp Construct  # every decision of one
    .venv/Scripts/python tools/inltrace.py --spec spec.py --variant NAME Construct         # a variants.py variant
    .venv/Scripts/python tools/inltrace.py ls3df/I3D/I3d_scene.cpp --target-dir ls3df_1_1

Without a function it prints one line per function C2 inlined into: its size, its budget, the highest total, the
calls inlined and left out of line, and how many of those the cap refused (`capped`) or the budget (`budget`). With
one (part of its decorated name) it prints every decision in the order C2 makes them, nested ones indented:

    INL  ?size@?$C_list@G@@QBEHXZ size=24 d=1 n=96 budget=11480->11480 total=27011->27035
    call ??GS_vector@@QBE?AU0@ABU0@@Z size=69 d=2 n=4 budget=60->60 total=12625->12625

`d` is the nesting depth, `n` the sites still to come at that depth, budget and total before and after. --edited
compiles another file in place of the source; --spec takes SOURCE, TARGET and a variant's edits (headers too) from a
tools/variants.py spec. Build the vc6 preset first. Only the 13.00.9044 C2.DLL is traced.
"""

import argparse
import hashlib
import re
import sys
import tempfile
import types
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import c2trace  # noqa: E402
import variants  # noqa: E402

REPO = variants.REPO
# 0x10740f87 inlines into one function and calls 0x107388f3(function, depth 1, budget, 0) at BP_TOP (esi the
# function, edi the budget); 0x107388f3 calls 0x1075cc65 for each site at BP_TRY (esi the site, ebx the callee, ebp
# the depth; on the stack the depth, the site's depth limit, the budget's address, a flag and n) and has its answer at
# BP_RES. The test itself is 0x1075cdd1, the charges are in 0x1075ceda and 0x1075cf8a. A function's size is the word
# at +0x62 of its record (read from the IL at 0x1074237e), its flags the dword at +0x68 (0x2000: __forceinline), its
# decorated name at +0x18.
BP_TOP, BP_TRY, BP_RES = 0x10740FD8, 0x10738997, 0x1073899C
TOTAL, CAP, SMALL = 0x107AE364, 35000, 40
FORCED = 0x2000


class Trace:
    def __init__(self, want):
        self.want = want            # part of a decorated name, or None for the summary of every function
        self.functions = []         # [name, size, budget, highest total, inlined, called, capped, budget-refused]
        self.lines = []
        self.stack = []
        self.active = False
        self.base = c2trace.C2_BASE

    @staticmethod
    def u16(mem, addr):
        b = mem.read(addr, 2)
        return int.from_bytes(b, "little") if len(b) == 2 else 0

    def total(self, mem):
        return mem.i32(TOTAL - c2trace.C2_BASE + self.base)

    def on_top(self, ctx, mem):
        self.base = ctx.Eip - BP_TOP + c2trace.C2_BASE
        record = mem.u32(ctx.Esi)
        name = mem.cstr(mem.u32(record + 0x18)) or "?"
        size = self.u16(mem, record + 0x62)
        self.functions.append([name, size, ctx.Edi, self.total(mem), 0, 0, 0, 0])
        self.stack = []
        self.active = self.want is not None and self.want in name
        if self.active:
            self.lines.append(f"{name}: size {size}, budget {ctx.Edi}, total {self.total(mem)}")

    def on_try(self, ctx, mem):
        if not self.functions:
            return
        callee = ctx.Ebx
        self.stack.append((mem.cstr(mem.u32(callee + 0x18)) or "?", self.u16(mem, callee + 0x62),
                           mem.u32(callee + 0x68) & FORCED, mem.i32(ctx.Esp), mem.i32(mem.u32(ctx.Esp + 8)),
                           mem.i32(ctx.Esp + 0x10), self.total(mem), len(self.lines)))
        if self.active:
            self.lines.append(None)

    def on_res(self, ctx, mem):
        if not self.functions or not self.stack:
            return
        name, size, forced, depth, budget, n, total, at = self.stack.pop()
        f = self.functions[-1]
        after = self.total(mem)
        f[3] = max(f[3], after)
        if ctx.Eax:
            f[4] += 1
        else:
            f[5] += 1
            if not forced and total > CAP:
                f[6] += 1
            elif not forced and size > SMALL and budget < size:
                f[7] += 1
        if self.active:
            self.lines[at] = (f"{'  ' * (depth - 1)}{'INL ' if ctx.Eax else 'call'} {name} size={size} d={depth} n={n} "
                              f"budget={budget}->{mem.i32(ctx.Esp + 0x1c)} total={total}->{after}"
                              + (" forced" if forced else ""))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("source", nargs="?", help="the source file, as the vc6 build compiles it (or --spec)")
    ap.add_argument("function", nargs="?", help="(part of) the function's decorated name; omitted: every function")
    ap.add_argument("--spec", help="a tools/variants.py spec: its SOURCE and TARGET, and --variant's edits")
    ap.add_argument("--variant", default="base", help="with --spec: the variant to trace (default: the source as is)")
    ap.add_argument("--edited", help="compile this file in place of the source")
    ap.add_argument("--target-dir", default="", help="for a source several targets compile, the target's folder in "
                    "the build tree whose command line to use (ls3df_1_1)")
    args = ap.parse_args()

    texts, options = {}, {}
    if args.spec:
        spec = {"REPO": REPO}
        exec(Path(args.spec).read_text(), spec)
        function = args.function or args.source
        source = (REPO / spec["SOURCE"]).resolve()
        target_dir = args.target_dir or {v: k for k, v in c2trace.TARGETS.items()}[spec["TARGET"]]
        if args.variant != "base":
            variant = next((v for v in spec["VARIANTS"] if v[0] == args.variant), None)
            if variant is None:
                sys.exit(f"no variant {args.variant!r}")
            texts, error = variants.apply_edits(source, variant[1])
            if error:
                sys.exit(error)
            options = variant[2] if len(variant) > 2 else {}
    else:
        if not args.source:
            ap.error("give a source file or --spec")
        function = args.function
        source = (REPO / args.source).resolve()
        target_dir = args.target_dir
        if args.edited:
            texts = {source: Path(args.edited).read_text()}

    reference = hashlib.sha256(c2trace.C2_REFERENCE.read_bytes()).digest()

    def is_c2(path):
        p = Path(path.removeprefix("\\\\?\\"))
        return p.name.lower() == "c2.dll" and hashlib.sha256(p.read_bytes()).digest() == reference

    trace = Trace(function)
    breakpoints = {BP_TOP: trace.on_top, BP_TRY: trace.on_try, BP_RES: trace.on_res}
    work = Path(tempfile.mkdtemp(prefix="inltrace"))
    traced = []

    # with a function, a call site's breakpoints are set only while a function it names inlines
    gated, gate = ({BP_TRY, BP_RES}, lambda: trace.active) if function else ((), None)

    def run(cmd, env=None, cwd=None, **_):
        # variants.compile_object builds the temporary copy and the command line; the compile runs under the debugger
        with open(work / "cl.txt", "w+") as output:
            traced.append(c2trace.debug(cmd, str(cwd), env, breakpoints, is_c2, output, gated, gate))
            output.seek(0)
            return types.SimpleNamespace(returncode=0, stdout=output.read(), stderr="")

    # a source two targets compile (LS3DF's, for 1.2 and 1.1) takes the target named after its top folder
    cmd = variants.compile_command(source, Path(target_dir or source.relative_to(REPO).parts[0]))
    variants.subprocess = types.SimpleNamespace(run=run)
    obj, error = variants.compile_object(cmd, variants.preset_env("vc6"), source, texts, options, work)
    if obj is None:
        sys.exit(f"the compile failed:\n{error}")
    if not any(traced):
        sys.exit(f"{source.name} isn't compiled with the 13.00.9044 C2.DLL")
    if function:
        if not trace.lines:
            sys.exit(f"no function matching {function!r}; run without one for the list")
        print("\n".join(line for line in trace.lines if line))
        return
    print("  size budget  total  inlined called capped budget  function")
    for name, size, budget, total, inlined, called, capped, refused in trace.functions:
        if inlined or called:
            print(f"{size:6d} {budget:6d} {total:6d} {inlined:8d} {called:6d} {capped:6d} {refused:6d}  {name}")


if __name__ == "__main__":
    main()
