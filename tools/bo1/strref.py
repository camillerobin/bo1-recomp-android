#!/usr/bin/env python3
"""strref.py <bo1|bo1mp> <string>...: where each NUL-terminated string lies in the
image, and the functions (.pdata) whose code forms its address (lis + addi/ori,
or lis + a load/store displacement)."""
import sys, struct, bisect, re, os
img = open(os.path.expanduser(f"~/bo-recomp/bo/tu0/{'default' if sys.argv[1]=='bo1' else 'default_mp'}.pe"), "rb").read()
pd = [(int(a,16), int(s,16)) for a,s in (l.split() for l in open(os.path.expanduser(f"~/bo-recomp/bo/tu0/{sys.argv[1]}.pdata.txt")))]
st = [a for a,_ in pd]
B = 0x82000000
words = struct.unpack_from(f">{len(img)//4}I", img)
text0, text1 = 0x120000, 0x700000
def func(a):
    i = bisect.bisect_right(st, a) - 1
    return f"{pd[i][0]:08X}" if i >= 0 and pd[i][0] <= a < pd[i][0] + pd[i][1] else "?"
for s in sys.argv[2:]:
    for m in re.finditer(re.escape(s.encode()) + b"\0", img):
        if m.start() > 0 and img[m.start()-1] != 0: continue
        target = B + m.start(); hi = (target + 0x8000) >> 16; lo = target & 0xFFFF
        hits = []
        for i in range(text0 // 4, min(text1 // 4, len(words))):
            w = words[i]
            if (w >> 26) == 15 and (w & 0xFFFF) == hi and ((w >> 16) & 0x1F) == 0:   # lis rD,hi
                rd = (w >> 21) & 0x1F
                for j in range(i + 1, min(i + 12, len(words))):
                    x = words[j]
                    if (x & 0xFFFF) == lo and ((x >> 16) & 0x1F) == rd and (x >> 26) in (14, 24, 32, 36):
                        hits.append(B + j * 4); break
        print(f"{s} @ {target:08X}: " + " ".join(f"{h:08X}({func(h)})" for h in hits[:12]))
