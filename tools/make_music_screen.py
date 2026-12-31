"""Neon "now playing" screen for the Music app, card files only.
python make_music_screen.py STOCK_APPS NEON_RES_DIR OUT [preview.png]
Stock Music takes this screen's background from the internal wallpaper. Here the app reads it from its own
music.res instead (one call changed), and music.sty gets light text for the dark background."""
import os, struct, sys
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import appbg, resfile as R

TEXT, HI, DIM = 0xE8F4F5, 0x00F0FF, 0x7FA3A8


def bg():
    argv, sys.argv = sys.argv, ["x", os.devnull, ""]        # reuse the generator's drawing helpers only
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_neon_theme.py"), encoding="utf-8").read().replace("\nmain(*sys.argv[1:3])", "\n")
    g = {"__name__": "helpers", "__file__": __file__}; exec(compile(src, "make_neon_theme.py", "exec"), g); sys.argv = argv
    im = g["background"](); d = ImageDraw.Draw(im); K = g["KEY"] + (255,); L = g["LINE"] + (255,)
    # The status bar text colour is in the device's memory and unknown, so its strip has a middle tone
    # on which both black and white can be read.
    d.rectangle((0, 0, 479, 27), fill=(0, 130, 140, 255)); d.line((0, 28, 479, 28), fill=g["CYAN"] + (255,))
    for b in ((8, 56, 204, 262), (212, 56, 472, 262)): d.rectangle(b, fill=K, outline=L); g["brackets"](d, b, 12)
    return im


def recolour(d):
    """Text of the playing screen's main group -> light. Returns bytes and the pieces for the preview."""
    b = bytearray(d); off = struct.unpack_from("<III", d, 16 + 12)[1]
    first = off + struct.unpack_from("<I", d, off + 20)[0]                         # scene child offset
    n, co = struct.unpack_from("<II", d, first + 29); p = first + co; parts = []
    for _ in range(n):
        t, rid, nxt = struct.unpack_from("<BII", d, p); x, y, w, h = struct.unpack_from("<4h", d, p + 9)
        if t == 2:
            fg = struct.unpack_from("<I", d, p + 17)[0]; assert fg in (0, 0xFF8000), hex(fg)
            c = HI if fg or rid in (0x21AEA382,) else DIM if h <= 14 or rid in (0xF3D78E82, 0xF3D78E80) else TEXT
            struct.pack_into("<I", b, p + 17, c); parts.append(("t", x, y, w, h, c))
        elif t == 4: parts.append(("p", x, y, w, h, struct.unpack_from("<H", d, p + 18)[0]))
        elif t == 1:
            cnt, po = struct.unpack_from("<HI", d, p + 18); parts.append(("p", x, y, w, h, struct.unpack_from("<H", d, p + po)[0]))
        p += nxt
    return bytes(b), parts


def main(stock, neon, out, shot=None):
    s = f"{stock}/music"; d = f"{out}/music/s480272_style_1"; os.makedirs(d, exist_ok=True)
    head, items = R.load(f"{neon}/music/s480272_style_1/music.res"); assert len(items) == 108
    im = bg(); num = len(items) + 1
    items.append([items[-1][0].replace(b"108", b"%d" % num), 7, R.encode(7, im), None])
    R.save(f"{d}/music.res", head[:4] + struct.pack("<H", num) + head[6:], items)
    sty, parts = recolour(open(f"{s}/s480272_style_1/music.sty", "rb").read()); open(f"{d}/music.sty", "wb").write(sty)
    app, done = appbg.patch(open(f"{s}/music.app", "rb").read(), {"_scene_playing_load_style": num}) ; assert len(done) == 1, done
    open(f"{out}/music/music.app", "wb").write(app); print("background", done, "pictures", num)
    if shot:
        dr = ImageDraw.Draw(im)
        for k, x, y, w, h, v in parts:
            if k == "p":
                q = R.decode(items[v - 1][1], items[v - 1][2]); im.alpha_composite(q, (x, y))
            else: dr.text((x, y), "Sample text"[:max(5, w // 9)], fill=(v >> 16, v >> 8 & 255, v & 255), font_size=max(10, h - 5))
        q = R.decode(items[0][1], items[0][2]); im.alpha_composite(q, (3, 0)); im.save(shot)


if __name__ == "__main__": main(*sys.argv[1:])
