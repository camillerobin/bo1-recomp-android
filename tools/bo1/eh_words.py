import sys, struct, collections, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import title
img = open(title.IMAGE, "rb").read(); B = 0x82000000
fns = [int(l.split()[0], 16) for l in open(sys.argv[1])]
c = collections.Counter()
for a in fns:
    w0, w1 = struct.unpack_from(">II", img, a - B - 8)
    if 0x82100000 <= w0 < 0x82700000 and 0x82000000 <= w1 < 0x82200000: c[w0] += 1
print(c.most_common(6))
