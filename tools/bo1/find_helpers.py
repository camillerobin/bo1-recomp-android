#!/usr/bin/env python3
"""Find the C runtime's register save/restore helpers and setjmp/longjmp in a
Black Ops executable by their instruction patterns (XenonRecomp's README)."""
import struct, sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import title
img = open(title.IMAGE, "rb").read()
BASE = 0x82000000
def secs():
    pe = struct.unpack_from("<I", img, 0x3C)[0]
    n = struct.unpack_from("<H", img, pe + 6)[0]
    opt = struct.unpack_from("<H", img, pe + 20)[0]
    o = pe + 24 + opt
    for i in range(n):
        name = img[o:o+8].rstrip(b"\0").decode()
        vs, va, rs, ro, = struct.unpack_from("<IIII", img, o + 8)
        ch = struct.unpack_from("<I", img, o + 36)[0]
        yield name, va, vs, ch
        o += 40
code = [(n, va, vs) for n, va, vs, ch in secs() if ch & 0x20]
def words(va, vs):
    for off in range(0, vs, 4):
        yield BASE + va + off, struct.unpack_from(">I", img, va + off)[0]
def find(seq):
    hits = []
    for n, va, vs in code:
        w = [struct.unpack_from(">I", img, va + o)[0] for o in range(0, vs, 4)]
        for i in range(len(w) - len(seq)):
            if w[i:i+len(seq)] == seq: hits.append(BASE + va + 4*i)
    return hits
pats = {
 "restgprlr_14": [0xE9C1FF68], "savegprlr_14": [0xF9C1FF68],
 "restfpr_14": [0xC9CCFF70], "savefpr_14": [0xD9CCFF70],
 "restvmx_14": [0x3960FEE0, 0x7DCB60CE], "savevmx_14": [0x3960FEE0, 0x7DCB61CE],
 "restvmx_64": [0x3960FC00, 0x100B60CB], "savevmx_64": [0x3960FC00, 0x100B61CB],
}
for k, p in pats.items():
    print(f"{k:14s}", " ".join(f"0x{h:08X}" for h in find(p)))
