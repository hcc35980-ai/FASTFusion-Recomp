# usage: mkico.py out.ico a.png b.png ...   (an .ico of PNG entries; sizes read from each PNG's header)
import struct, sys
pngs = [open(p, "rb").read() for p in sys.argv[2:]]
head = struct.pack("<HHH", 0, 1, len(pngs))
off = 6 + 16 * len(pngs)
entries = b""
for d in pngs:
    w, h = struct.unpack(">II", d[16:24])
    entries += struct.pack("<BBBBHHII", w & 255, h & 255, 0, 0, 1, 32, len(d), off)
    off += len(d)
open(sys.argv[1], "wb").write(head + entries + b"".join(pngs))
