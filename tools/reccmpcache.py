"""Keep reccmp's two slowest inputs between runs: the PDB's dump and the source files' annotations.

Compare.from_target, which every tool here that pairs functions starts with, spends most of its time on two things
that depend only on their files: running cvdump.exe on the PDB and parsing its output (3 s of Game.exe's 7.4), and
parsing every source file of the target for its annotations (another 3). Imported, this module keeps both in pickles
and reuses them while their files are unchanged:

- a PDB's parsed dump in `<pdb>.cvdump-<options>.pickle` next to it, while the PDB has the same size and modification
  time (a dump made while the PDB changed isn't kept);
- each source file's annotations in `build/reccmp-cache/markers-<TARGET>.pickle`, while the file has the same text.

So the first run after a link loads a new dump, and one after a source edit parses only the edited files. Each pickle
holds the reccmp version it was made with, and another version makes it anew. A writer replaces a file whole; one that
a parallel run holds open stays as it is, to be written by a later run.

    import reccmpcache  # noqa: F401    (in a tool, before its first Compare.from_target)

    cd build/vc6-pdb
    ../../.venv/Scripts/python ../../tools/reccmpcache.py --target GAME --verbose 0x584620
        # reccmp-reccmp with the caches: the same arguments, the same output
"""

import hashlib
import importlib.metadata
import os
import pickle
import sys
from pathlib import Path

from reccmp.cvdump.runner import Cvdump
from reccmp.parser.codebase import DecompCodebase
from reccmp.parser.parser import DecompParser

REPO = Path(__file__).resolve().parent.parent
MARKERS = REPO / "build" / "reccmp-cache"
# the reccmp version and this module's format: a pickle made with others is made anew
VERSION = (importlib.metadata.version("reccmp"), 1)


def load(path: Path, key):
    """The data in path if its key is key, else None."""
    try:
        with open(path, "rb") as f:
            if pickle.load(f) == key:
                return pickle.load(f)
    except Exception:   # missing, being replaced, or written by another version: made anew
        pass
    return None


def save(path: Path, key, data) -> None:
    """Writes key and data into path, replacing it whole; leaves it as it is if a parallel run holds it."""
    temporary = path.with_name(f"{path.name}.{os.getpid()}.tmp")
    try:
        path.parent.mkdir(parents=True, exist_ok=True)
        with open(temporary, "wb") as f:
            pickle.dump(key, f, protocol=pickle.HIGHEST_PROTOCOL)
            pickle.dump(data, f, protocol=pickle.HIGHEST_PROTOCOL)
        os.replace(temporary, path)
    except OSError:
        temporary.unlink(missing_ok=True)


# --- the PDB's dump ------------------------------------------------------------------------------------------------

_run = Cvdump.run


def run(self):
    """Cvdump.run, from the pickle next to the PDB while the PDB is the one it was made from."""
    pdb = Path(self._pdb)
    try:
        before = pdb.stat()
    except OSError:
        return _run(self)
    options = "".join(str(o.value) for o in sorted(self.options, key=lambda o: o.value))
    path = pdb.with_name(f"{pdb.name}.cvdump-{options}.pickle")
    key = (VERSION, str(pdb.resolve()).lower(), before.st_size, before.st_mtime_ns)
    parsed = load(path, key)
    if parsed is None:
        parsed = _run(self)
        after = pdb.stat()
        if (after.st_size, after.st_mtime_ns) == (before.st_size, before.st_mtime_ns):
            save(path, key, parsed)
    return parsed


Cvdump.run = run


# --- the annotations -----------------------------------------------------------------------------------------------

def codebase(self, files, module: str, aliases=None) -> None:
    """DecompCodebase.__init__, which parses each file for module's annotations, with the files the pickle has
    unchanged taken from it."""
    self._symbols = []
    module = module.upper()
    path = MARKERS / f"markers-{module}.pickle"
    key = (VERSION, module, aliases)
    known = load(path, key) or {}
    parser = DecompParser(aliases)
    found, parsed = {}, False
    for f in files:
        digest = hashlib.blake2b(f.text.encode("utf-8", "surrogatepass"), digest_size=16).digest()
        entry = known.get(str(f.path))
        if entry is None or entry[0] != digest:
            parser.reset_and_set_filename(f.path)
            parser.read(f.text)
            entry = (digest, list(parser.iter_symbols(module)))
            parsed = True
        found[str(f.path)] = entry
        self._symbols += entry[1]
    if parsed or found.keys() != known.keys():
        save(path, key, found)      # before reccmp changes any of the symbols


DecompCodebase.__init__ = codebase


if __name__ == "__main__":
    from reccmp.tools.asmcmp import main
    sys.exit(main())
