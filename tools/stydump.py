"""List what a .sty screen layout draws: python stydump.py FILE.sty
Header 16 B (u32, u32 scene count, u16 w, u16 h, u32), then per scene u32 id, offset, size."""
import struct, sys
d = open(sys.argv[1], "rb").read()


def walk(base, first, count, depth):
    p = base + first
    for _ in range(count):
        t, rid, nxt = struct.unpack_from("<BII", d, p); pad = "  " * depth
        if t == 1:
            x, y, w, h, vis, n, po = struct.unpack_from("<4hBHI", d, p + 9)
            print(f"{pad}frames {rid:08x} @{x},{y} {w}x{h} vis{vis} pics", struct.unpack_from(f"<{n}H", d, p + po))
        elif t == 2:
            x, y, w, h, fg, bg, vis, al, mode, fh, sid = struct.unpack_from("<4hIIBBBBH", d, p + 9)
            print(f"{pad}text   {rid:08x} @{x},{y} {w}x{h} fg{fg:08x} bg{bg:08x} size{fh} str{sid} at {p + 17:#x}")
        elif t == 3:
            ax, ay, x, y, w, h, bg, vis, op, tr, n, co = struct.unpack_from("<6hIBBHII", d, p + 9)
            print(f"{pad}group  {rid:08x} @{x},{y} {w}x{h} bg{bg:08x}"); walk(p, co, n, depth + 1)
        elif t == 4:
            x, y, w, h, vis, pic = struct.unpack_from("<4hBH", d, p + 9)
            print(f"{pad}pic    {rid:08x} @{x},{y} {w}x{h} vis{vis} pic {pic} at {p + 18:#x}")
        else: print(pad, "type?", t); return
        p += nxt


for i in range(struct.unpack_from("<I", d, 4)[0]):
    sid, off, size = struct.unpack_from("<III", d, 16 + 12 * i)
    x, y, w, h, bg, vis, op, tr, n, co = struct.unpack_from("<4hIBBHII", d, off)
    print(f"SCENE {sid:08x} {w}x{h} bg{bg:08x}"); walk(off, co, n, 1)
