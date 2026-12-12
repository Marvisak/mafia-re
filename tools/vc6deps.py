"""Write the depfile Ninja reads for a VC6 compile, which can't list its includes itself (it has no /showIncludes).

CMake's Ninja rules read a depfile next to each object (<object>.d, deps = gcc), which VC6 doesn't write. This
compiler launcher, the first of every VC6 target's (vc6_header_dependencies in CMakeLists.txt), runs the rest of its
command line and after a successful compile writes that file: the object depends on every file of the repository its
source includes, directly or through the headers it names. The system's and the SDKs' headers (3rdparty/, the INCLUDE
path) aren't listed: they change only with a toolchain pin.

    python tools/vc6deps.py <launchers...> <compiler> <arguments...> <source>

The include lines are read without the preprocessor, so the list is a superset: lines in #if blocks count too, which
at worst rebuilds a file more, never one less. A quoted name is looked for where VC6 looks: in the including file's
folder, in those of the files that included it, then in the /I folders; one in angle brackets only in the /I
folders. An include line that names a macro can't be followed and fails the compile. A source that uses another
file's precompiled header (-autopch-header-of, tools/autopch.py) depends on that file and its includes too.

    python tools/vc6deps.py --check [<build tree>]

compares, for every compile of the tree (build/vc6 by default) that goes through this launcher, the files it lists
with those the preprocessor reads (CL /E), and names each one it misses: run it after changing how files include.
"""
import json
import os
import re
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
REPO_KEY = os.path.normcase(str(REPO)) + os.sep
OUTSIDE = {"3rdparty", "build", ".venv"}    # the repository's folders whose files aren't the project's
INCLUDE_LINE = re.compile(rb'^[ \t]*#[ \t]*include\b[ \t]*(?:"([^"\r\n]+)"|<([^>\r\n]+)>|([^\r\n]*))', re.M)
CREATOR = "-autopch-header-of="


def is_project_file(path: str) -> bool:
    key = os.path.normcase(path)
    return key.startswith(REPO_KEY) and key[len(REPO_KEY):].split(os.sep, 1)[0] not in OUTSIDE


def includes(source: str, dirs: list[str]) -> list[str]:
    """The project files SOURCE includes, directly or through the files they include, in the order first reached."""
    found, seen = [], set()

    def walk(path: str, outer: list[str]) -> None:
        # OUTER: the folders of the files that included PATH, the nearest first
        with open(path, "rb") as f:
            text = f.read()
        here = [os.path.dirname(path)] + outer
        for m in INCLUDE_LINE.finditer(text):
            quoted, angled, other = m.groups()
            if other is not None:
                line = m.group(0).decode("latin-1").strip()
                raise SystemExit(f"vc6deps: {path}: an include line it can't follow: {line}")
            name = (quoted or angled).decode("latin-1")
            for folder in (here + dirs if quoted else dirs):
                candidate = os.path.abspath(os.path.join(folder, name))
                if os.path.isfile(candidate):
                    break
            else:
                continue    # on the INCLUDE path, or in an #if block that isn't compiled
            key = os.path.normcase(candidate)
            if key in seen:
                continue
            seen.add(key)
            if is_project_file(candidate):
                found.append(candidate)
                walk(candidate, here)

    walk(os.path.abspath(source), [])
    return found


def parse(args: list[str]):
    """The object, the /I folders, the source and the creators of the precompiled header from a command line."""
    obj = next((a[3:] for a in args if a.startswith(("/Fo", "-Fo"))), None)
    dirs = []
    for i, a in enumerate(args):
        if a in ("/I", "-I") and i + 1 < len(args):
            dirs.append(args[i + 1])
        elif a.startswith(("/I", "-I")) and len(a) > 2:
            dirs.append(a[2:])
    creators = [a[len(CREATOR):] for a in args if a.startswith(CREATOR)]
    return obj, [os.path.abspath(d) for d in dirs], args[-1], creators


def dependencies(args: list[str]) -> list[str]:
    _, dirs, source, creators = parse(args)
    files = []
    for creator in creators:
        files += [os.path.abspath(creator)] + includes(creator, dirs)
    files += includes(source, dirs)
    return list(dict.fromkeys(files))


def write_depfile(obj: str, files: list[str]) -> None:
    def escape(path: str) -> str:
        return path.replace("\\", "/").replace("$", "$$").replace("#", "\\#").replace(" ", "\\ ")

    with open(obj + ".d", "w", newline="\n") as f:
        f.write(" \\\n  ".join([escape(obj) + ":"] + [escape(p) for p in files]) + "\n")


def check(tree: Path) -> int:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import variants     # the preset's environment; imported here, as it loads reccmp

    env = variants.preset_env("vc6")
    ninja = REPO / ".venv" / "Scripts" / "ninja.exe"
    db = json.loads(subprocess.run([str(ninja), "-C", str(tree), "-t", "compdb"], capture_output=True, text=True,
                                   check=True).stdout)
    entries = [e for e in db if "vc6deps.py" in e["command"] and e["output"].lower().endswith(".obj")]
    line = re.compile(rb'^#line \d+ "(.*)"', re.M)
    dropped = ("/Fo", "-Fo", "/Fd", "-Fd", "/Fp", "-Fp", "/Yc", "-Yc", "/Yu", "-Yu", "-autopch-")

    def one(entry):
        args = [t.strip('"') for t in shlex.split(entry["command"], posix=False)]
        cl = next(i for i, t in enumerate(args) if t.lower().endswith("cl.exe"))
        options = [a for a in args[cl + 1:-1] if not a.startswith(dropped) and a not in ("-c", "/c")]
        r = subprocess.run([args[cl]] + options + ["/E", args[-1]], cwd=entry["directory"], env=env,
                           capture_output=True)
        if r.returncode:
            return entry["output"], None, r.stderr.decode("latin-1")
        source = os.path.normcase(os.path.abspath(args[-1]))
        read = {os.path.normcase(os.path.abspath(m.group(1).decode("latin-1").replace("\\\\", "\\")))
                for m in line.finditer(r.stdout)}
        read = {p for p in read if is_project_file(p) and p != source}
        listed = {os.path.normcase(p) for p in dependencies(args)}
        return entry["output"], (sorted(read - listed), len(listed - read)), ""

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        results = list(pool.map(one, entries))
    missed = extra = failed = 0
    for obj, result, error in results:
        if result is None:
            failed += 1
            print(f"{obj}: the preprocessor failed\n{error}")
            continue
        missing, more = result
        extra += more
        if missing:
            missed += len(missing)
            print(f"{obj} misses:\n    " + "\n    ".join(missing))
    print(f"{len(results)} compiles: {missed} files missed, {extra} listed that the preprocessor doesn't read"
          + (f", {failed} failed" if failed else ""))
    return 1 if missed or failed else 0


def main() -> None:
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__)
    if args[0] == "--check":
        sys.exit(check(Path(args[1]) if len(args) > 1 else REPO / "build" / "vc6"))
    result = subprocess.call(args)
    if result:
        sys.exit(result)
    obj = parse(args)[0]
    if obj:
        write_depfile(obj, dependencies(args))


main()
