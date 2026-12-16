"""Write a tool's id into the @comp.id symbol of an object, or of each object member of a library.

LINK's Rich header counts the objects it links by the tool id in their @comp.id symbol. Where the original linked
objects of a tool that isn't available, but the objects a tool at hand makes are the same apart from that id, this
writes the original's: Steam's Czech setup.exe's objects (VC6's Standard Edition, through tools/clswap.py) and the
import library of binkw32.dll (VS.NET 2002's LIB, see ls3df/CMakeLists.txt). A library's import objects (short
import members) carry no @comp.id and stay as they are.

    python tools/compid.py <object or library> <comp.id in hex>
"""

import struct
import sys
from pathlib import Path


def set_in_object(data: bytearray, at: int, comp_id: int) -> int:
    """Write comp_id into the COFF object at offset `at` of data; returns how many @comp.id symbols it wrote."""
    machine, sections, _, symbols, count = struct.unpack_from("<HHIII", data, at)
    if machine == 0 and sections == 0xffff:
        return 0  # a short import object
    written = 0
    for i in range(count):
        o = at + symbols + 18 * i
        if data[o:o + 8] == b"@comp.id":
            struct.pack_into("<I", data, o + 8, comp_id)
            written += 1
    return written


def set_comp_id(path: Path, comp_id: int) -> int:
    """Write comp_id into the object or library at path; returns how many symbols were written."""
    data = bytearray(path.read_bytes())
    written = 0
    if data[:8] == b"!<arch>\n":
        at = 8
        while at + 60 <= len(data):
            name = bytes(data[at:at + 16]).rstrip()
            size = int(data[at + 48:at + 58].decode().strip())
            if name not in (b"/", b"//"):
                written += set_in_object(data, at + 60, comp_id)
            at += 60 + size + (size & 1)
    else:
        written = set_in_object(data, 0, comp_id)
    if not written:
        sys.exit(f"{path}: no @comp.id symbol")
    path.write_bytes(data)
    return written


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    set_comp_id(Path(sys.argv[1]), int(sys.argv[2], 16))
