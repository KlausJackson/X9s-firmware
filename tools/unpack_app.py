"""Unpack a program from the X9s flash (pages packed with zlib) to a plain ELF: python unpack_app.py IN OUT
Table __bcomprtab: u32 address, file offset, size, packed size per page."""
import struct, sys, zlib


def unpack(d):
    sh, = struct.unpack_from("<I", d, 32); n, si = struct.unpack_from("<HH", d, 48)
    sec = [list(struct.unpack_from("<10I", d, sh + 40 * i)) for i in range(n)]
    name = lambda s: d[sec[si][4] + s[0]:d.index(b"\0", sec[si][4] + s[0])]
    tab = next((s for s in sec if name(s) == b"__bcomprtab"), None)
    if not tab: return d
    mem = {}
    for o in range(tab[4], tab[4] + tab[5], 16):
        va, off, raw, z = struct.unpack_from("<4I", d, o); p = zlib.decompress(d[off:off + z]); assert len(p) == raw; mem[va] = p
    get = lambda a, s: b"".join(p[max(0, a - v):max(0, a + s - v)] for v, p in sorted(mem.items()) if v < a + s and v + len(p) > a)
    out = bytearray(d[:0x80]); keep = []
    for i in range(struct.unpack_from("<H", d, 44)[0]):
        p = list(struct.unpack_from("<8I", d, 52 + 32 * i)); b = get(p[2], p[4]); assert len(b) == p[4]
        out += b"\0" * (-(len(out) - p[2]) % 16); p[1] = len(out); struct.pack_into("<8I", out, 52 + 32 * i, *p); out += b; keep.append(p)
    for s in sec:
        if s[2] & 2 and s[1] != 8: s[4] = next(p[1] + s[3] - p[2] for p in keep if p[2] <= s[3] <= p[2] + p[4])
        elif s[1] != 8 and s[1]: b = d[s[4]:s[4] + s[5]]; s[4] = len(out); out += b
        elif s[1] == 8: s[4] = len(out)
    out += b"\0" * (-len(out) % 4); struct.pack_into("<I", out, 32, len(out))
    for s in sec: out += struct.pack("<10I", *s)
    return bytes(out)


if __name__ == "__main__": open(sys.argv[2], "wb").write(unpack(open(sys.argv[1], "rb").read()))
