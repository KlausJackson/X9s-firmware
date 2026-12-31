"""Read/write Actions .res picture containers.
Header 16 B: 'RES' 0x19, u16 count, rest kept. Entry 16 B: u32 offset, u16 length, u8 type, 9 B name.
Type 7: u16 w, u16 h, u32 zlen, zlib(RGB565).  Type 8: same, zlib(RGB565 LE + alpha byte per pixel).
Other types are kept untouched.
Pictures over 64 KB do not fit the u16 length: stock files store a small placeholder there (16 or 24) and
the real size is only in zlen, so the original field is kept for them."""
import struct, zlib
from PIL import Image


def load(path):
    d = open(path, "rb").read(); n = struct.unpack_from("<H", d, 4)[0]; items = []
    assert d[:4] == b"RES\x19", path
    for i in range(n):
        o, l, t, name = struct.unpack_from("<IHB9s", d, 16 + 16 * i)
        z = struct.unpack_from("<I", d, o + 4)[0] + 8 if t in (7, 8) else l
        items.append([name, t, d[o:o + max(l, z)], l if z > 0xFFFF else None])
    return d[:16], items


def save(path, head, items):
    pos = 16 + 16 * len(items); tab = body = b""
    for name, t, b, big in items:
        n = len(b)
        if n > 0xFFFF:
            assert big is not None, f"{name} is {n} bytes; limit is 65535"
            n = big
        tab += struct.pack("<IHB9s", pos, n, t, name); body += b; pos += len(b)
    open(path, "wb").write(head + tab + body)


def decode(t, b):
    if t not in (7, 8): return None
    w, h, z = struct.unpack_from("<HHI", b); u = zlib.decompress(b[8:8 + z]); s = t - 5
    out = bytearray(w * h * 4)
    for i in range(w * h):
        v = u[i * s] | u[i * s + 1] << 8
        r, g, bl = v >> 11, v >> 5 & 63, v & 31
        out[i * 4:i * 4 + 4] = bytes((r << 3 | r >> 2, g << 2 | g >> 4, bl << 3 | bl >> 2, u[i * 3 + 2] if t == 8 else 255))
    return Image.frombytes("RGBA", (w, h), bytes(out))


def encode(t, im):
    w, h = im.size; p = im.convert("RGBA").tobytes(); u = bytearray()
    for i in range(0, len(p), 4):
        u += struct.pack("<H", (p[i] >> 3) << 11 | (p[i + 1] >> 2) << 5 | p[i + 2] >> 3)
        if t == 8: u.append(p[i + 3])
    z = zlib.compress(bytes(u), 9)
    return struct.pack("<HHI", w, h, len(z)) + z
