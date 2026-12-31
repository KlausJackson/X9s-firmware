"""Find or redirect an app's background: every call get_user_bg_pic("bg_xxx.bin") (picture from flash) becomes
sty_create_bitmap(ID) (picture ID from the app's own .res on the card). Two instructions per call.
Usage: python appbg.py APP                      list the calls
Module: patch(data, {function: picture id}) -> new bytes"""
import struct, sys


def info(d):
    ph, sh = struct.unpack_from("<II", d, 28); n, _, sn, _ = struct.unpack_from("<4H", d, 44)
    seg = [struct.unpack_from("<8I", d, ph + 32 * i) for i in range(n)]
    sec = [struct.unpack_from("<10I", d, sh + 40 * i) for i in range(sn)]
    sym = {}; funcs = []
    for s in sec:
        if s[1] != 2: continue
        st = sec[s[6]][4]
        for o in range(s[4], s[4] + s[5], 16):
            nm, v, size, inf = struct.unpack_from("<IIIB", d, o)
            name = d[st + nm:d.index(b"\0", st + nm)].decode("latin1")
            if v: sym[name] = v
            if inf & 15 == 2 and size: funcs.append((v, size, name))
    off = lambda v: next(s[1] + v - s[2] for s in seg if s[0] == 1 and s[2] <= v < s[2] + s[4])
    return seg, sym, funcs, off


def sites(d):
    seg, sym, funcs, off = info(d); t = sym["get_user_bg_pic"]; jal = 0x0C000000 | t >> 2 & 0x3FFFFFF; o, va, fs = seg[0][1], seg[0][2], seg[0][4]
    for p in range(o, o + fs - 4, 4):
        w, slot = struct.unpack_from("<II", d, p)
        if w == jal:
            v = va + p - o; f = next((n for a, s, n in funcs if a <= v < a + s), "?")
            yield p, f, slot, slot >> 26 == 9 and slot >> 16 & 31 == 4     # delay slot must be "addiu a0, ..."


def patch(d, ids):
    b = bytearray(d); _, sym, _, _ = info(d); done = []
    for p, f, slot, ok in sites(d):
        i = ids.get(f)
        assert ok or not i, f"{f}: unexpected instruction {slot:08x}"
        if i: struct.pack_into("<II", b, p, 0x0C000000 | sym["sty_create_bitmap"] >> 2 & 0x3FFFFFF, 0x24040000 | i); done.append((f, i))
    return bytes(b), done


if __name__ == "__main__":
    for x in sites(open(sys.argv[1], "rb").read()): print(sys.argv[1].split("/")[-1], hex(x[0]), x[1], hex(x[2]), "ok" if x[3] else "UNEXPECTED")
