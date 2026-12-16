"""Compile with VC6's automatic precompiled headers (/YX), each source creating its own or using another file's.

LS3DF.dll was built with /YX, the default of a VC6 DLL project. It shows in the order of each object's functions: the
dynamic initializers of the precompiled headers' statics (the engine header's zero vector, ZeroSVector in I3d_math.h)
and the out-of-line copies of their inline functions don't come where the headers define them.

The order is the code generator's (C2): every function body has an offset in the intermediate code, and C2 compiles,
over and over, the function with the lowest offset among those that are needed and not compiled yet.

- The file's own code has its offset in the file's intermediate code. What was precompiled has its offset in the
  .pch file: a header of about 0x3f4 bytes, then the headers' code in the order they were compiled. So an item of
  the headers, once it is needed, comes before the first of the file's functions that has more of the file's code
  before it than the .pch has before the item, and at the end of the file if none has.
- Needed are the file's external functions from the start, what data refers to (the initializers' table, vtables),
  and what the code of a function already compiled refers to, even if the optimizer then drops the reference.
- What counts, in the file and in the headers: function bodies (dead code, unused inline and static functions and
  in-class members too) and their line records, a line number of 128 or more taking more bytes; not comments,
  declarations, macros, enums or extern data, nor the code VC6 inlines into a function. The system's headers count
  like ours: IJoy.dll's one deferred item, an interface's destructor, comes where the original has it only with
  windows.h whole (no WIN32_LEAN_AND_MEAN) and math.h, whose float and long double wrappers are inline functions,
  before the interface.
- A source that uses an existing precompiled header has its own offsets 0x3f4 higher than one that creates it, so
  the headers' items come a little earlier in it. VC6 uses a header whenever the file's include lines start with
  the lines the header was made from, and writes a new one otherwise.

So where a file's $E comes measures the header code before the zero vector: where ours comes earlier than the
original's, the original's headers had more inline code before it. The amounts the files of LS3DF ask for don't
agree with each other, so the original's include lines differed from file to file.

In the VC6 IDE a file used the previous file's header when its include lines and switches matched, which isn't known
for each file. This compiler launcher makes every source create its own: it adds /YX with a precompiled header next
to the object and deletes that file before and after the compile, so that a rebuild doesn't use an old one. It
starts CL through tools/vc6run.py, which keeps the compile from depending on where Windows puts its memory.

Where an object shows that its file used another's header, the source names that file:

    -autopch-header-of=<creator source>     (an option of the source's own; VC6 targets only)

A using file's further headers go into its own intermediate code, ahead of its functions, so their copies have small
offsets and come among the precompiled ones (Game.exe's C_program.cpp: the HUD's, the racing's and the menus' copies
lie among the math header's, where one stream would have them behind every engine class). The launcher then compiles
the creator first, with the source's arguments and its object thrown away, which leaves the header, and the source
after it with the same header file; it fails if that compile wrote the header anew, which means the source's include
lines don't start with the creator's. The creator needs a declaration or `#pragma hdrstop` after its include lines:
a header made from a file of include lines only changes template code in the file that uses it, and a `#define` or
`#if` line after them makes the using compile write its own. The creator may be the source itself, which stands for
a file with the same include lines that made the header before it.

A source whose own options already name a precompiled header (/Yc or /Yu, with its /Fp) is compiled as it is. Under
/Yu the statics of the precompiled header aren't the using object's at all: it has no $E for them and nothing of
them in its .bss (LS3DF's clipper2.cpp, which uses clipper.cpp's). A /Yc compile's header is deleted first: under /Zi
VC6 reads an existing one and fails (C2858) if it was made with another PDB (LS3DF's base classes, which run this
launcher for that alone).

A source whose globals the original laid out as /Yu lays them (the reverse of their declaration order instead of
their names' buckets, C_bridge.cpp) is compiled with /Yc and /Yu explicitly:

    -autopch-yu=<header ending the includes>     (an option of the source's own; VC6 targets only)

The launcher compiles the creator (the /Yc compile, with -autopch-header-of, or the source itself) up to that header,
then the source with /Yu and the same header; both use the /Fp file next to the object.

    python tools/autopch.py <compiler> <arguments...>
"""
import hashlib
import os
import sys

import vc6run

USES = "-autopch-header-of="
YU = "-autopch-yu="

if len(sys.argv) < 3:
    sys.exit(__doc__)
compiler, args = sys.argv[1], sys.argv[2:]
creator = next((a[len(USES):] for a in args if a.startswith(USES)), None)
yu_header = next((a[len(YU):] for a in args if a.startswith(YU)), None)
args = [a for a in args if not a.startswith((USES, YU))]
obj = next((a[3:] for a in args if a.startswith(("/Fo", "-Fo"))), None)
if obj is None or any(a[:3] in ("/Yc", "-Yc", "/Yu", "-Yu") for a in args):
    made = next((a[3:] for a in args if a[:3] in ("/Fp", "-Fp")), None)
    if made and any(a[:3] in ("/Yc", "-Yc") for a in args) and os.path.exists(made):
        os.remove(made)
    sys.exit(vc6run.call([compiler] + args))
pch = obj + ".pch"
if os.path.exists(pch):
    os.remove(pch)
made = None
if yu_header:
    # The /Yc compile, for the header alone: the command line's last argument is the source. The creator, or the
    # source itself, ends its first include lines with the header the source then precompiles up to.
    scratch = obj + ".creator.obj"
    first = [a for a in args[:-1] if not a.startswith(("/Fo", "-Fo"))] + ["/Fo" + scratch, "/Yc" + yu_header,
             "/Fp" + pch, creator or args[-1]]
    result = vc6run.call([compiler] + first)
    if os.path.exists(scratch):
        os.remove(scratch)
    if result or not os.path.exists(pch):
        sys.exit(result or f"autopch: {creator or args[-1]} left no precompiled header")
    result = vc6run.call([compiler] + args + ["/Yu" + yu_header, "/Fp" + pch])
elif creator:
    # The creator's compile, for its header alone: the command line's last argument is the source
    scratch = obj + ".creator.obj"
    first = [a for a in args[:-1] if not a.startswith(("/Fo", "-Fo"))] + ["/Fo" + scratch, creator]
    result = vc6run.call([compiler] + first + ["/YX", "/Fp" + pch])
    if os.path.exists(scratch):
        os.remove(scratch)
    if result or not os.path.exists(pch):
        sys.exit(result or f"autopch: {creator} left no precompiled header")
    with open(pch, "rb") as f:
        made = hashlib.sha1(f.read()).digest()
if not yu_header:
    result = vc6run.call([compiler] + args + ["/YX", "/Fp" + pch])
if made is not None and not result:
    with open(pch, "rb") as f:
        if hashlib.sha1(f.read()).digest() != made:
            result = f"autopch: {args[-1]} wrote its own precompiled header: its include lines don't start with {creator}'s"
    if result and os.path.exists(obj):
        os.remove(obj)      # no object made with the wrong header stays behind
if os.path.exists(pch):
    os.remove(pch)
sys.exit(result)
