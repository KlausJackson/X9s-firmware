"""Build a FAT32 image FILE with no partition table (filesystem at sector 0) from a folder.
Layout follows the template in the stock setting.app: 4 KB clusters, 34 reserved sectors, 0 hidden.
Only creates a new regular file; it never opens a drive.
Usage: python make_card_image.py SOURCE_DIR OUTPUT.img SIZE_MB
"""
import os, re, struct, sys

SEC, SPC, RES = 512, 8, 34
CL = SEC * SPC
DATE = ((2024 - 1980) << 9) | (1 << 5) | 1


def short_name(name, used):
    base, ext = os.path.splitext(name)
    clean = lambda s: re.sub(r"[^A-Z0-9_\-~]", "_", s.upper())
    b, e = clean(base), clean(ext[1:])[:3]
    if name == (b + ("." + e if e else "")) and len(b) <= 8 and len(ext) <= 4:
        s = b.ljust(8) + e.ljust(3)
        if s not in used:
            used.add(s); return s.encode(), False
    n = 1
    while True:
        t = f"~{n}"; s = (b[:8 - len(t)] + t).ljust(8) + e.ljust(3)
        if s not in used:
            used.add(s); return s.encode(), True
        n += 1


def entry(short, attr, cl, size):
    return struct.pack("<11sBBBHHHHHHHI", short, attr, 0, 0, 0, DATE, DATE, cl >> 16, 0, DATE, cl & 0xFFFF, size)


def lfn(name, short):
    c = 0
    for x in short: c = (((c & 1) << 7) + (c >> 1) + x) & 0xFF
    u = name.encode("utf-16le"); n = (len(u) + 25) // 26
    if len(u) % 26: u = (u + b"\0\0").ljust(n * 26, b"\xff")
    out = b""
    for i in range(n, 0, -1):
        p = u[(i - 1) * 26:i * 26]
        out += bytes([i | (0x40 if i == n else 0)]) + p[:10] + b"\x0f\0" + bytes([c]) + p[10:22] + b"\0\0" + p[22:]
    return out


def main(src, dst, mb):
    total = mb * 2048
    fatsz = -(-(total - RES) // ((256 * SPC + 2) // 2))
    data = RES + 2 * fatsz; clusters = (total - data) // SPC
    assert 65525 <= clusters < 0x0FFFFFF5, "size is not valid for FAT32"
    fat = [0x0FFFFFF8, 0x0FFFFFFF]
    with open(dst, "xb") as f:
        f.truncate(total * SEC)

        def alloc(n):
            s = len(fat); assert s + n <= clusters + 2, "image too small"
            fat.extend(range(s + 1, s + n)); fat.append(0x0FFFFFFF); return s

        def put(cl, b): f.seek((data + (cl - 2) * SPC) * SEC); f.write(b)

        def add_dir(path, parent, root=False):
            names = sorted(os.listdir(path)); used = set(); items = []; size = 32 if root else 64
            for n in names:
                s, long = short_name(n, used); l = lfn(n, s) if long else b""
                items.append((n, s, l)); size += len(l) + 32
            me = alloc(-(-(size + 32) // CL))
            b = entry(b"X9S        ", 8, 0, 0) if root else \
                entry(b".          ", 16, me, 0) + entry(b"..         ", 16, parent, 0)
            for n, s, l in items:
                p = os.path.join(path, n)
                if os.path.isdir(p): b += l + entry(s, 16, add_dir(p, 0 if root else me), 0)
                else:
                    d = open(p, "rb").read(); c = alloc(-(-len(d) // CL)) if d else 0
                    if d: put(c, d)
                    b += l + entry(s, 32, c, len(d))
            put(me, b); return me

        assert add_dir(src, 0, True) == 2
        t = struct.pack(f"<{len(fat)}I", *fat)
        for k in (0, 1): f.seek((RES + k * fatsz) * SEC); f.write(t)
        b = bytearray(SEC); b[:11] = b"\xeb\x58\x90MSDOS5.0"
        struct.pack_into("<HBHBHHBHHHIII", b, 11, SEC, SPC, RES, 2, 0, 0, 0xF8, 0, 63, 255, 0, total, fatsz)
        struct.pack_into("<HHIHH", b, 40, 0, 0, 2, 1, 6)
        b[64], b[66] = 0x80, 0x29; b[67:71] = b"\x39\x53\x39\x58"
        b[71:90] = b"X9S        FAT32   "; b[510:] = b"\x55\xaa"
        i = bytearray(SEC); i[:4], i[484:488], i[510:] = b"RRaA", b"rrAa", b"\x55\xaa"
        struct.pack_into("<II", i, 488, clusters + 2 - len(fat), len(fat))
        for o in (0, 6): f.seek(o * SEC); f.write(b); f.write(i)
    print("ok", dst, "clusters", clusters, "used", len(fat) - 2)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], int(sys.argv[3]))
