"""Compile with VC6's automatic precompiled headers (/YX), each source creating its own.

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
to the object and deletes that file before and after the compile, so that a rebuild doesn't use an old one.

A source whose own options already name a precompiled header (/Yc or /Yu, with its /Fp) is compiled as it is. Under
/Yu the statics of the precompiled header aren't the using object's at all: it has no $E for them and nothing of
them in its .bss (LS3DF's clipper2.cpp, which uses clipper.cpp's).

    python tools/autopch.py <compiler> <arguments...>
"""
import os
import subprocess
import sys

if len(sys.argv) < 3:
    sys.exit(__doc__)
compiler, args = sys.argv[1], sys.argv[2:]
obj = next((a[3:] for a in args if a.startswith(("/Fo", "-Fo"))), None)
if obj is None or any(a[:3] in ("/Yc", "-Yc", "/Yu", "-Yu") for a in args):
    sys.exit(subprocess.call([compiler] + args))
pch = obj + ".pch"
if os.path.exists(pch):
    os.remove(pch)
result = subprocess.call([compiler] + args + ["/YX", "/Fp" + pch])
if os.path.exists(pch):
    os.remove(pch)
sys.exit(result)
