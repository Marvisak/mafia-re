"""Reconstruct the original, unprotected Mafia v1.2 Game.exe.

No unprotected copy of Game.exe survives. Three copies of the same build (PE timestamp 0x3F004AA7,
2003-06-30) do, and each one is damaged in a different place:

* Steam (target/Game.exe): a SafeDisc unwrap, the same file as the scene no-CD exe. Its code and
  import table are restored, but:
  - about 2,100 padding gaps between functions hold junk;
  - the import hints are zeroed;
  - the header is damaged: a VLV block over the DOS stub and Rich header, a fake timestamp, no IAT
    directory, and SafeDisc's SizeOfCode;
  - three code patches: no-CD, HKLM -> HKCU, and the missing-archive check NOPed.
* CD 2 of the 2003 re-release (MafiaGame\\Game.exe): the same build under a second protector, probably
  SecuROM. It has clean padding, the original hints and the DOS stub/Rich header, but its import calls
  are redirected and about 20 KB of CRT startup code is encrypted.
* Patch 1.2 (Patch\\Game.exe): the same build under SafeDisc 2.80.011. Its code and data are
  encrypted, but the header and section table are intact. It is used only for cross-checks.

Every output byte comes from one of the copies by an explicit rule, or from a VC6 LINK convention
checked against LS3DF/rw_data/IJoy. Any difference that no rule explains aborts the script.

Two rules rebuild what SafeDisc left behind in all three copies:
* The CRT code CD 2 encrypted comes from Steam, whose padding between the library's code sections
  holds junk. LINK places each library code section at the next address its alignment allows and
  fills the gap with 0xCC, so the script walks the library code section by section (LIBC.LIB's and
  LIBCP.LIB's code sections, relocations masked) and writes 0xCC into every gap of that block. It
  checks the rule on the rest of the library code, where CD 2 is in the clear: every gap there is
  0xCC already.
* SafeDisc appended 0x46 bytes to .rsrc (Steam and the patch exe have them, with VirtualSize 0xD76).
  CD 2's section table says 0xD30, the size of the resource directory, and CD 2's resources match
  Steam's but for that tail and the data entries' RVAs (its .rsrc is at another address).

Optional cross-check: the Japanese patch 1.2 (mafia_patch_1.2_jap.exe, its Patch\\Game.exe) is a
separate link of the same source, built with _UNICODE and never protected. It links the same library
objects (and the wide-character ones), and its padding between them is 0xCC throughout.

Usage (7-Zip must be installed):
    python tools/reconstruct_game_exe.py [--steam target/Game.exe] [--cd2 target/Game.cd2.exe]
        [--patch target/mafia_patch_1.2_eng.exe] [--jp target/mafia_patch_1.2_jap.exe]
        [--out target/Game.orig.exe]
"""

import argparse
import glob
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile

BASE = 0x400000
PE = 0x100                       # e_lfanew of the original (Steam and patch agree)
OPT = PE + 24
SECTIONS = OPT + 0xE0
FILE_SIZE = 0x23F000
TEXT, TEXT_VEND, TEXT_RAW_END = 0x1000, 0x1000 + 0x2212AA, 0x223000   # file offset == RVA up to .rsrc
# Steam and the patch exe end .text with a 24-byte byte-loop strlen at 0x622292 that nothing calls. It sits
# after the .text$x unwind funclets, which VC6 links last, and CD 2 has zeros there. So it was most likely
# appended by SafeDisc, and the linked .text ended at 0x622292 (inference, not proof).
TEXT_VEND_LINKED = 0x1000 + 0x221292
SAFEDISC_APPENDIX = bytes.fromhex('8b4c24048a118d410184d274078a104084d275f92bc148c3')
# SafeDisc also appended 31 bytes ("GetSysteminfo" + data, plaintext in the patch exe) after the import
# names and grew .rdata from 0xAECC (CD 2's section table) to 0xAEEB.
RDATA_VEND_LINKED = 0x223000 + 0xAECC
RDATA, RDATA_END = 0x223000, 0x22E000
DATA, DATA_END = 0x22E000, 0x23E000
RSRC, RSRC_END = 0x23E000, 0x23F000
RSRC_SECTION = 3                       # index of .rsrc in the section table
IMPORT_DIR, IMPORT_DIR_SIZE = 0x22D050, 0xA0
IAT_LO, IAT_HI = 0x223000, 0x22322C
TIMESTAMP = 0x3F004AA7
JP_TIMESTAMP = 0x3F00505D              # the Japanese link, 24 minutes later
CRT_ENCRYPTED = (0x210000, 0x215000)   # CD 2 encrypted this CRT startup code; only Steam has it

# Patches in the Steam .text: file offset -> (original bytes, Steam bytes)
KNOWN_PATCHES = {
    0x166440: (bytes.fromhex('81ec9001'), bytes.fromhex('33c040c3')),          # CD check: sub esp,190h -> return 1
    0x1BEC62: (bytes.fromhex('02'), bytes.fromhex('01')),                      # RegOpenKeyA: HKEY_LOCAL_MACHINE -> HKEY_CURRENT_USER
    0x1BF616: (bytes.fromhex('0f8512030000'), bytes.fromhex('909090909090')),  # jnz to the "archive missing" error
}


def u16(d, o): return struct.unpack_from('<H', d, o)[0]
def u32(d, o): return struct.unpack_from('<I', d, o)[0]
def align(x): return (x + 0xFFF) & ~0xFFF


def extract(archive, member, work):
    seven = shutil.which('7z') or r'C:\Program Files\7-Zip\7z.exe'
    out_dir = tempfile.mkdtemp(dir=work)
    subprocess.run([seven, 'e', '-y', f'-o{out_dir}', archive, member], check=True, stdout=subprocess.DEVNULL)
    return open(os.path.join(out_dir, os.path.basename(member)), 'rb').read()


def load(path, member, work):
    if path.lower().endswith('.iso') or (member == 'Patch\\Game.exe' and os.path.getsize(path) > 10_000_000):
        return extract(path, member, work)
    return open(path, 'rb').read()


def diff_groups(a, b, lo, hi, join=2):
    groups = []
    for i in range(lo, hi):
        if a[i] != b[i]:
            if groups and i - groups[-1][1] <= join:
                groups[-1][1] = i
            else:
                groups.append([i, i])
    return [(x, y + 1) for x, y in groups]


def import_operand(steam, lo, hi):
    """Start of a Steam instruction with an IAT memory operand that covers [lo, hi), or None."""
    for j in range(hi - 6, lo + 1):
        if steam[j] in (0xFF, 0x8B) and steam[j + 1] & 0xC7 == 0x05:
            if IAT_LO <= u32(steam, j + 2) - BASE < IAT_HI and j <= lo and hi <= j + 6:
                return j
        if steam[j] == 0xA1 and IAT_LO <= u32(steam, j + 1) - BASE < IAT_HI and j <= lo and hi <= j + 5:
            return j
    return None


def library_hints(lib_dir):
    """Hints that the VC6 import libraries record, {(DLL, name): hint}."""
    hints = {}
    for lib in glob.glob(os.path.join(lib_dir, '*.LIB')):
        if os.path.basename(lib).upper() not in ('KERNEL32.LIB', 'USER32.LIB', 'ADVAPI32.LIB', 'WINMM.LIB'):
            continue
        d = open(lib, 'rb').read()
        i = 8
        while i < len(d):
            size = int(d[i + 48:i + 58])
            m = d[i + 60:i + 60 + size]
            if len(m) >= 20 and m[:4] == b'\0\0\xff\xff':          # short import member
                sym, dll = m[20:].split(b'\0')[:2]
                hints[(dll.decode().upper(), sym.decode().lstrip('_').split('@')[0])] = u16(m, 16)
            i += 60 + size + (size & 1)
    return hints


def archive_members(path):
    """The members of a COFF archive (.LIB) but its linker and long-name members."""
    d = open(path, 'rb').read()
    assert d[:8] == b'!<arch>\n', f'{path} is not an archive'
    i, members = 8, []
    while i + 60 <= len(d):
        name = d[i:i + 16].decode('latin-1').strip()
        size = int(d[i + 48:i + 58])
        if name not in ('/', '//'):
            members.append(d[i + 60:i + 60 + size])
        i += 60 + size + (size & 1)
    return members


def library_code(lib_dir):
    """The code sections of LIBC.LIB and LIBCP.LIB: (bytes, relocation mask, alignment)."""
    sections = []
    for lib in ('LIBC.LIB', 'LIBCP.LIB'):
        for obj in archive_members(os.path.join(lib_dir, lib)):
            if len(obj) < 20 or u16(obj, 0) != 0x14C:
                continue                                       # import members
            nsec, opt = u16(obj, 2), u16(obj, 16)
            for s in range(nsec):
                h = 20 + opt + 40 * s
                size, ptr, relocs = struct.unpack_from('<III', obj, h + 16)
                nrel, chars = u16(obj, h + 32), u32(obj, h + 36)
                if not chars & 0x20 or not size:               # IMAGE_SCN_CNT_CODE
                    continue
                mask = bytearray(size)
                for r in range(nrel):
                    off, _, typ = struct.unpack_from('<IIH', obj, relocs + 10 * r)
                    if typ in (6, 7, 0xB, 0x14):               # DIR32, DIR32NB, SECREL, REL32
                        mask[off:off + 4] = b'\1\1\1\1'
                a = (chars >> 20) & 0xF
                sections.append((obj[ptr:ptr + size], bytes(mask), 1 << (a - 1) if a else 16))
    return sections


def import_thunks(d):
    """The start and end of the import thunk table (jmp [IAT slot] in a row) in .text."""
    def thunk(i): return d[i:i + 2] == b'\xff\x25' and IAT_LO <= u32(d, i + 2) - BASE < IAT_HI
    i = d.find(b'\xff\x25', TEXT)
    while not (thunk(i) and thunk(i + 6) and thunk(i + 12)):
        i = d.find(b'\xff\x25', i + 1)
    end = i
    while thunk(end):
        end += 6
    return i, end


def library_gaps(d, sections, start, end):
    """Walk the library code from start as LINK lays it out: each code section, or import thunk, at the next
    address its alignment allows (the longest match where several fit). Returns the gaps between them and the
    offset where no section fits any more (the game's .text$x funclets, linked last)."""
    by_first = {}
    for sec in sections:
        by_first.setdefault(sec[0][0], []).append(sec)
    p, gaps = start, []
    while p < end:
        for q in sorted({(p + a - 1) & ~(a - 1) for a in (1, 2, 4, 8, 16)}):
            size = 6 if d[q:q + 2] == b'\xff\x25' and IAT_LO <= u32(d, q + 2) - BASE < IAT_HI else 0
            for data, mask, a in by_first.get(d[q], ()):
                if (p + a - 1) & ~(a - 1) == q and len(data) > size and q + len(data) <= end \
                        and all(mask[k] or d[q + k] == data[k] for k in range(len(data))):
                    size = len(data)
            if size:
                if q > p:
                    gaps.append((p, q))
                p = q + size
                break
        else:
            return gaps, p
    return gaps, p


def resource_data_entries(d, base):
    """Offsets (from base) of the OffsetToData RVA fields of every resource data entry in a resource directory."""
    fields, todo = [], [0]
    while todo:
        directory = todo.pop()
        for k in range(u16(d, base + directory + 12) + u16(d, base + directory + 14)):
            target = u32(d, base + directory + 16 + 8 * k + 4)
            if target & 0x80000000:
                todo.append(target & 0x7FFFFFFF)
            else:
                fields.append(target)
    return fields


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--steam', default='target/Game.exe')
    ap.add_argument('--cd2', default='target/Game.cd2.exe', help="CD 2's MafiaGame\\Game.exe, or the CD 2 image")
    ap.add_argument('--patch', default='target/mafia_patch_1.2_eng.exe', help='1.2 patch SFX or its extracted Game.exe')
    ap.add_argument('--jp', default='target/mafia_patch_1.2_jap.exe',
                    help="Japanese 1.2 patch SFX or its extracted Game.exe, an optional cross-check (skipped if absent)")
    ap.add_argument('--libs', default='3rdparty/msvc600_sp5_vcpp/VC98/Lib')
    ap.add_argument('--out', default='target/Game.orig.exe')
    args = ap.parse_args()

    with tempfile.TemporaryDirectory() as work:
        steam = open(args.steam, 'rb').read()
        cd2 = load(args.cd2, 'MafiaGame\\Game.exe', work)
        patch = load(args.patch, 'Patch\\Game.exe', work)
        jp = load(args.jp, 'Patch\\Game.exe', work) if args.jp and os.path.exists(args.jp) else None

    assert len(steam) == FILE_SIZE and steam[0x40:0x44] == b'VLV\0', 'unexpected Steam Game.exe'
    assert u32(cd2, u32(cd2, 0x3C) + 8) == TIMESTAMP and u32(patch, PE + 8) == TIMESTAMP, 'not the 1.2 build'
    assert jp is None or u32(jp, u32(jp, 0x3C) + 8) == JP_TIMESTAMP, 'not the Japanese 1.2 build'
    out = bytearray(steam)
    log = {}

    # --- Header: Steam's, minus the damage. ---
    assert cd2[0x40:0x100] == patch[0x40:0x100]
    out[0x40:0x100] = cd2[0x40:0x100]                                  # DOS stub + Rich header
    struct.pack_into('<I', out, PE + 8, TIMESTAMP)
    nsec = u16(out, PE + 6)
    secs = [struct.unpack_from('<8sIIIIIIHHI', out, SECTIONS + 40 * k) for k in range(nsec)]
    assert out[SECTIONS:SECTIONS + 40 * nsec] == patch[SECTIONS:SECTIONS + 40 * nsec], 'section table differs from the patch exe'
    # VC6 LINK conventions, checked against LS3DF, rw_data and IJoy
    struct.pack_into('<I', out, OPT + 4, sum(align(s[1]) for s in secs if s[9] & 0x20))   # SizeOfCode
    struct.pack_into('<I', out, OPT + 8, sum(align(s[1]) for s in secs if s[9] & 0x40))   # SizeOfInitializedData
    struct.pack_into('<I', out, OPT + 56, align(secs[-1][2] + secs[-1][1]))              # SizeOfImage
    struct.pack_into('<II', out, OPT + 96 + 8 * 12, IAT_LO, IAT_HI - IAT_LO)              # IAT directory
    for off in range(OPT, OPT + 0xE0):
        if off in range(OPT + 4, OPT + 12) or off in range(OPT + 16, OPT + 20) or off in range(OPT + 56, OPT + 60) \
                or off in range(OPT + 96 + 8, OPT + 96 + 16) or off in range(OPT + 96 + 96, OPT + 96 + 104):
            continue                                                   # fields SafeDisc rewrote
        assert out[off] == patch[off], f'optional header byte {off:#x} differs from the patch exe'
    assert not any(out[SECTIONS + 40 * nsec:0x1000]), 'header padding not empty'

    # --- .text: CD 2's, plus Steam's where CD 2's protector changed it. ---
    for lo, hi in diff_groups(cd2, steam, TEXT, TEXT_VEND_LINKED):
        if lo in KNOWN_PATCHES:
            orig, patched = KNOWN_PATCHES[lo]
            assert cd2[lo:lo + len(orig)] == orig and steam[lo:lo + len(patched)] == patched and hi <= lo + len(orig)
            out[lo:hi] = cd2[lo:hi]
            log['Steam/no-CD patch undone'] = log.get('Steam/no-CD patch undone', 0) + 1
            continue
        j = import_operand(steam, lo, hi)
        if j is not None:
            out[j:j + 6] = steam[j:j + 6]
            log['import reference redirected by CD 2 protector'] = log.get('import reference redirected by CD 2 protector', 0) + 1
            continue
        fill = cd2[lo]
        if fill in (0x90, 0xCC) and all(x == fill for x in cd2[lo:hi]):
            end = hi
            while cd2[end] == fill:
                end += 1
            assert end % 16 == 0, f'padding at {lo + BASE:#x} does not end at a function boundary'
            out[lo:hi] = cd2[lo:hi]
            log['junk in padding (SafeDisc unwrap)'] = log.get('junk in padding (SafeDisc unwrap)', 0) + 1
            continue
        if hi - lo > 64 and CRT_ENCRYPTED[0] <= lo and hi <= CRT_ENCRYPTED[1]:
            out[lo:hi] = steam[lo:hi]
            log['CRT block encrypted on CD 2 (bytes)'] = log.get('CRT block encrypted on CD 2 (bytes)', 0) + hi - lo
            continue
        sys.exit(f'unexplained .text difference at {lo + BASE:#x}: cd2 {cd2[lo:hi].hex()} steam {steam[lo:hi].hex()}')
    assert steam[TEXT_VEND_LINKED:TEXT_VEND] == SAFEDISC_APPENDIX and not any(cd2[TEXT_VEND_LINKED:TEXT_RAW_END])
    out[TEXT_VEND_LINKED:TEXT_RAW_END] = bytes(TEXT_RAW_END - TEXT_VEND_LINKED)   # raw padding (Steam: strlen + 0x10s)
    struct.pack_into('<I', out, SECTIONS + 8, TEXT_VEND_LINKED - TEXT)            # .text VirtualSize
    log['SafeDisc strlen appendix removed, .text VirtualSize 0x221292 (inferred)'] = 1

    # --- Library code: LINK pads between its sections with 0xCC; Steam has junk there in the block CD 2 encrypted. ---
    library = library_code(args.libs)
    gaps, stop = library_gaps(out, library, import_thunks(out)[1], TEXT_VEND_LINKED)
    assert stop >= CRT_ENCRYPTED[1], f'library code walk stopped at {stop + BASE:#x}, inside the block CD 2 encrypted'
    for lo, hi in gaps:
        assert hi - lo < 16, f'gap of {hi - lo:#x} bytes at {lo + BASE:#x} between library sections'
        if CRT_ENCRYPTED[0] <= lo < CRT_ENCRYPTED[1]:
            assert hi <= CRT_ENCRYPTED[1]
            if any(x != 0xCC for x in out[lo:hi]):
                out[lo:hi] = b'\xcc' * (hi - lo)
                log['junk in library padding (Steam, CD 2 encrypted)'] = log.get('junk in library padding (Steam, CD 2 encrypted)', 0) + 1
        else:
            assert all(x == 0xCC for x in out[lo:hi]), f'library padding at {lo + BASE:#x} is not 0xCC where CD 2 is clear'
            log['library padding checked 0xCC where CD 2 is clear'] = log.get('library padding checked 0xCC where CD 2 is clear', 0) + 1
    if jp is not None:
        jp_gaps, jp_stop = library_gaps(jp, library, import_thunks(jp)[1], 0x1000 + u32(jp, u32(jp, 0x3C) + 24 + 0xE0 + 8))
        assert jp_stop - import_thunks(jp)[1] >= CRT_ENCRYPTED[1] - import_thunks(out)[1], 'library walk stopped early in the Japanese build'
        assert all(all(x == 0xCC for x in jp[lo:hi]) for lo, hi in jp_gaps), 'library padding not 0xCC in the Japanese build'
        log['library padding checked 0xCC in the Japanese build'] = len(jp_gaps)

    # --- .rdata: CD 2's, with the import descriptors from Steam/patch. ---
    descriptors = range(IMPORT_DIR, IMPORT_DIR + IMPORT_DIR_SIZE)
    assert steam[IMPORT_DIR:IMPORT_DIR + IMPORT_DIR_SIZE] == patch[IMPORT_DIR:IMPORT_DIR + IMPORT_DIR_SIZE]
    hint_fields = {}
    hints = library_hints(args.libs)
    for d in range(IMPORT_DIR, IMPORT_DIR + IMPORT_DIR_SIZE - 20, 20):
        oft, name = u32(steam, d), u32(steam, d + 12)
        dll = steam[name:steam.index(b'\0', name)].decode().upper()
        while u32(steam, oft):
            e = u32(steam, oft)
            fn = steam[e + 2:steam.index(b'\0', e + 2)].decode()
            hint_fields[e] = hints.get((dll, fn))
            oft += 4
    cd2_pe = u32(cd2, 0x3C)
    cd2_secs = {struct.unpack_from('<8s', cd2, s)[0].rstrip(b'\0'): struct.unpack_from('<IIII', cd2, s + 8)  # vsize, rva, raw size, raw ptr
                for s in range(cd2_pe + 24 + u16(cd2, cd2_pe + 20), cd2_pe + 24 + u16(cd2, cd2_pe + 20) + 40 * u16(cd2, cd2_pe + 6), 40)}
    rdata_vend = u32(out, SECTIONS + 40 + 8) + RDATA
    assert cd2_secs[b'.rdata'][0] + RDATA == RDATA_VEND_LINKED and not any(cd2[RDATA_VEND_LINKED:RDATA_END])
    assert steam[RDATA_VEND_LINKED:rdata_vend] == patch[RDATA_VEND_LINKED:rdata_vend]
    out[RDATA_VEND_LINKED:RDATA_END] = bytes(RDATA_END - RDATA_VEND_LINKED)
    struct.pack_into('<I', out, SECTIONS + 40 + 8, RDATA_VEND_LINKED - RDATA)     # .rdata VirtualSize
    log['SafeDisc .rdata appendix removed, .rdata VirtualSize 0xAECC (CD 2)'] = 1
    for lo, hi in diff_groups(cd2, steam, RDATA, RDATA_VEND_LINKED, join=1):
        if lo in descriptors and hi - 1 in descriptors:
            continue                                                   # rebuilt below
        e = lo if lo in hint_fields else lo - 1
        assert e in hint_fields and hi <= e + 2, f'unexplained .rdata difference at {lo + BASE:#x}'
        assert hint_fields[e] in (None, u16(cd2, e)), f'CD 2 hint at {e + BASE:#x} disagrees with the import library'
        out[lo:hi] = cd2[lo:hi]
        log['import hint zeroed by Steam unwrap'] = log.get('import hint zeroed by Steam unwrap', 0) + 1
    out[IMPORT_DIR:IMPORT_DIR + IMPORT_DIR_SIZE] = steam[IMPORT_DIR:IMPORT_DIR + IMPORT_DIR_SIZE]
    for d in range(IMPORT_DIR, IMPORT_DIR + IMPORT_DIR_SIZE - 20, 20):
        struct.pack_into('<II', out, d + 4, 0, 0)                      # TimeDateStamp/ForwarderChain: VC6 writes 0, SafeDisc -1

    # --- .data ---
    assert cd2[DATA:DATA_END] == steam[DATA:DATA_END], '.data differs'

    # --- .rsrc: Steam's (= the patch exe's) up to CD 2's VirtualSize; SafeDisc appended the rest. ---
    assert steam[RSRC:RSRC_END] == patch[RSRC:RSRC_END], '.rsrc differs'
    rsrc_size, cd2_rsrc_rva, _, cd2_rsrc = cd2_secs[b'.rsrc']
    rsrc_rva = u32(out, SECTIONS + 40 * RSRC_SECTION + 12)
    assert rsrc_size == u32(out, OPT + 96 + 8 * 2 + 4), '.rsrc VirtualSize is not the resource directory size'
    moved = bytearray(steam[RSRC:RSRC + rsrc_size])
    for field in resource_data_entries(steam, RSRC):
        struct.pack_into('<I', moved, field, u32(moved, field) - rsrc_rva + cd2_rsrc_rva)
    assert cd2[cd2_rsrc:cd2_rsrc + rsrc_size] == moved, ".rsrc differs from CD 2's but for the data entries' RVAs"
    assert not any(cd2[cd2_rsrc + rsrc_size:cd2_rsrc + RSRC_END - RSRC]) and any(steam[RSRC + rsrc_size:RSRC_END])
    out[RSRC + rsrc_size:RSRC_END] = bytes(RSRC_END - RSRC - rsrc_size)
    struct.pack_into('<I', out, SECTIONS + 40 * RSRC_SECTION + 8, rsrc_size)       # .rsrc VirtualSize
    log[f'SafeDisc .rsrc appendix removed, .rsrc VirtualSize 0x{rsrc_size:X} (CD 2)'] = 1

    with open(args.out, 'wb') as f:
        f.write(out)
    for k, v in log.items():
        print(f'{v:6}  {k}')
    if jp is None:
        print('Japanese build not found: the library padding is checked against CD 2 only')
    print(f'wrote {args.out}  md5 {hashlib.md5(out).hexdigest()}  sha1 {hashlib.sha1(out).hexdigest()}')


if __name__ == '__main__':
    main()
