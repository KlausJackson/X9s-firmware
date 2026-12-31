"""Build the "neon" theme from the stock apps folder.
Usage: python make_neon_theme.py STOCK_APPS OUT_DIR     (needs Pillow; X9S_ACCENT=RRGGBB changes the accent)
Writes OUT_DIR/apps/<app>/s480272_style_1/*.res and OUT_DIR/pictures/*.jpg"""
import colorsys, math, os, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
import resfile as R

BG, PANEL, KEY = (9, 11, 15), (16, 20, 26), (12, 15, 20)
LINE, CYAN, MAG = (28, 84, 96), (0, 240, 255), (255, 0, 220)
if os.environ.get("X9S_ACCENT"):   # RRGGBB: accent colour, used to tell app folders apart
    CYAN = tuple(bytes.fromhex(os.environ["X9S_ACCENT"])); LINE = tuple(20 + c // 4 for c in CYAN)
WHITE, GREY = (242, 244, 246), (140, 160, 168)
FB, FR = "C:/Windows/Fonts/CascadiaMono.ttf", "C:/Windows/Fonts/consola.ttf"
S = 4   # glyph supersampling


def font(sz, bold=True):
    f = ImageFont.truetype(FB, sz)
    try: f.set_variation_by_axes([700 if bold else 400])
    except Exception: pass
    return f


def new(w, h): return Image.new("RGBA", (w, h), (0, 0, 0, 0))


def text(im, xy, s, sz, col, anchor="mm", bold=True):
    ImageDraw.Draw(im).text(xy, s, font=font(sz, bold), fill=col, anchor=anchor)


def glitch(im, xy, s, sz, col=CYAN, d=2, anchor="mm"):
    text(im, (xy[0] - d, xy[1]), s, sz, MAG, anchor); text(im, xy, s, sz, col, anchor)


def background(w=480, h=272):
    im = Image.new("RGB", (w, h)); p = im.load()
    for y in range(h):
        for x in range(w):
            g = max(0, 1 - math.hypot(x / w - .05, y / h - .0) / .55); t = max(0, 1 - math.hypot(x / w - .85, y / h) / .6)
            p[x, y] = (int(BG[0]), int(BG[1] + 12 * g + 18 * t), int(BG[2] + 4 * g + 24 * t))
    d = ImageDraw.Draw(im)
    for x in range(16, w, 32): d.line((x, 0, x, h), fill=(11, 30, 34))
    for y in range(16, h, 32): d.line((0, y, w, y), fill=(11, 30, 34))
    return im.convert("RGBA")


def brackets(d, box, n=8, col=CYAN, wd=2):
    x0, y0, x1, y1 = box
    for cx, cy, sx, sy in ((x0, y0, 1, 1), (x1, y0, -1, 1), (x0, y1, 1, -1), (x1, y1, -1, -1)):
        for k in range(wd):
            d.line((cx, cy + sy * k, cx + sx * n, cy + sy * k), fill=col); d.line((cx + sx * k, cy, cx + sx * k, cy + sy * n), fill=col)


def box(im, b, sel=False, fill=None, br=0):
    d = ImageDraw.Draw(im); d.rectangle(b, fill=(CYAN if sel else fill or KEY) + (255,), outline=(CYAN if sel else LINE) + (255,))
    if br: brackets(d, b, br, WHITE if sel else CYAN)


def glyph(name, sz, col):
    n = sz * S; im = new(n, n); d = ImageDraw.Draw(im); u = lambda *a: [v * n for v in a]; w = max(1, int(n * .09))
    P = lambda *a: d.polygon(u(*a), fill=col); B = lambda *a: d.rectangle(u(*a), fill=col)
    if name == "play": P(.25, .12, .88, .5, .25, .88)
    elif name == "pause": B(.2, .14, .42, .86); B(.58, .14, .8, .86)
    elif name == "stop": B(.18, .18, .82, .82)
    elif name == "rew": P(.5, .15, .5, .85, .05, .5); P(.95, .15, .95, .85, .5, .5)
    elif name == "ff": P(.5, .15, .5, .85, .95, .5); P(.05, .15, .05, .85, .5, .5)
    elif name == "prev": P(.9, .12, .9, .88, .28, .5); B(.1, .12, .24, .88)
    elif name == "next": P(.1, .12, .1, .88, .72, .5); B(.76, .12, .9, .88)
    elif name == "left": d.line(u(.68, .1, .3, .5, .68, .9), fill=col, width=w * 2, joint="curve")
    elif name == "right": d.line(u(.32, .1, .7, .5, .32, .9), fill=col, width=w * 2, joint="curve")
    elif name == "ok": d.line(u(.12, .52, .4, .82, .9, .2), fill=col, width=w * 2, joint="curve")
    elif name == "no": d.line(u(.18, .18, .82, .82), fill=col, width=w * 2); d.line(u(.82, .18, .18, .82), fill=col, width=w * 2)
    elif name == "note": B(.36, .1, .46, .75); B(.8, .06, .9, .66); P(.36, .1, .9, .0, .9, .2, .36, .3); d.ellipse(u(.12, .62, .46, .92), fill=col); d.ellipse(u(.56, .53, .9, .83), fill=col)
    elif name == "pad":
        d.rounded_rectangle(u(.03, .25, .97, .78), n * .2, outline=col, width=w); B(.18, .47, .42, .56); B(.255, .395, .345, .635); d.ellipse(u(.56, .5, .68, .62), fill=col); d.ellipse(u(.72, .39, .84, .51), fill=col)
    elif name == "gear":
        for k in range(8):
            a = k * math.pi / 4; c, s = math.cos(a), math.sin(a); d.line(u(.5 + .28 * c, .5 + .28 * s, .5 + .46 * c, .5 + .46 * s), fill=col, width=w * 2)
        d.ellipse(u(.2, .2, .8, .8), fill=col); d.ellipse(u(.37, .37, .63, .63), fill=(0, 0, 0, 0))
    elif name == "mic":
        d.rounded_rectangle(u(.36, .04, .64, .58), n * .14, fill=col); d.arc(u(.22, .25, .78, .75), 0, 180, fill=col, width=w); B(.46, .72, .54, .92); B(.3, .88, .7, .96)
    elif name == "cal": d.rectangle(u(.1, .16, .9, .9), outline=col, width=w); B(.1, .16, .9, .36); B(.26, .5, .4, .62); B(.58, .5, .72, .62); B(.26, .7, .4, .82)
    elif name == "calc":
        d.rectangle(u(.15, .05, .85, .95), outline=col, width=w); B(.27, .18, .73, .36)
        for a in (.27, .45, .63):
            for b in (.47, .63, .79): B(a, b, a + .1, b + .08)
    elif name in ("clock", "swap", "reset", "tplay", "tpause"):
        d.ellipse(u(.12, .2, .88, .96), outline=col, width=w); B(.42, .02, .58, .16)
        if name == "clock": d.line(u(.5, .58, .5, .34), fill=col, width=w); d.line(u(.5, .58, .68, .66), fill=col, width=w)
        elif name == "tplay": P(.4, .4, .72, .58, .4, .76)
        elif name == "tpause": B(.36, .42, .46, .74); B(.54, .42, .64, .74)
        elif name == "swap": d.line(u(.3, .5, .7, .5), fill=col, width=w); d.line(u(.3, .68, .7, .68), fill=col, width=w); P(.6, .4, .76, .5, .6, .52); P(.4, .66, .24, .68, .4, .78)
        else: d.arc(u(.3, .38, .7, .78), 300, 210, fill=col, width=w); P(.56, .3, .74, .44, .54, .52)
    elif name == "pic": d.rectangle(u(.05, .14, .95, .86), outline=col, width=w); P(.14, .78, .4, .42, .58, .64, .7, .52, .87, .78); d.ellipse(u(.62, .24, .78, .4), fill=col)
    elif name == "files": P(.05, .2, .4, .2, .5, .32, .95, .32, .95, .84, .05, .84)
    elif name == "bad": d.rectangle(u(.2, .05, .8, .95), outline=col, width=w); B(.45, .25, .55, .6); B(.45, .7, .55, .8)
    return im.resize((sz, sz), Image.LANCZOS)


def put(im, g, cx, cy): im.alpha_composite(g, (int(cx - g.width / 2), int(cy - g.height / 2)))


def button(w, h, g=None, label=None, sel=False, inset=4, gs=None, sz=11):
    im = new(w, h); b = (inset, inset, w - 1 - inset, h - 1 - inset); box(im, b, sel, br=6 if min(w, h) > 40 else 0)
    c = BG if sel else CYAN
    if g: put(im, glyph(g, gs or int(min(w, h) * .4), c + (255,)), w / 2, h / 2)
    if label: text(im, (w / 2, h / 2), label, sz, c)
    return im


def app_icon(g):
    im = new(59, 50); box(im, (6, 2, 52, 47), br=9); put(im, glyph(g, 28, CYAN + (255,)), 29.5, 25); return im


def panel(w, h, body, pill=None):
    im = new(w, h); d = ImageDraw.Draw(im); d.rectangle(body, fill=PANEL + (235,), outline=LINE + (255,)); brackets(d, body, 14)
    if pill: d.rectangle(pill, fill=BG + (255,), outline=CYAN + (255,)); brackets(d, (pill[0] - 4, pill[1] - 4, pill[2] + 4, pill[3] + 4), 9, MAG, 1)
    return im


def tint(im, lift):
    """Small icons: warm 'selected' colours become cyan; near-black strokes are lifted when asked."""
    im = im.copy(); p = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = p[x, y]
            if not a: continue
            h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            if s > .35 and v > .3: p[x, y] = tuple(int(c * v + 255 * (1 - s) * .5 * v) if c < 200 else int(c * v) for c in CYAN) + (a,)
            elif lift and v < .45: p[x, y] = GREY + (a,)
    return im


def bar(w, h, col):
    im = new(w, h); y = h // 2; ImageDraw.Draw(im).rectangle((0, y - 1, w - 1, y), fill=col + (255,)); return im


def dot(w, h, col, r):
    n = new(w * S, h * S); ImageDraw.Draw(n).rectangle(((w / 2 - r) * S, (h / 2 - r) * S, (w / 2 + r) * S, (h / 2 + r) * S), fill=col + (255,)); return n.resize((w, h), Image.LANCZOS)


def calc_board():
    im = panel(480, 272, (8, 79, 471, 271), (97, 53, 383, 101))
    X = {0: (29, 114), 1: (120, 195), 2: (203, 278), 3: (285, 361), 4: (367, 453)}
    rows = [["", ("Backspace", 1, 2), None, "CE", "C"], ["√", "%", "1/x", "+/-", "÷"], ["MC", "7", "8", "9", "×"],
            ["MR", "4", "5", "6", "-"], ["MS", "1", "2", "3", "+"], ["M+", "0", ".", ("=", 3, 4), None]]
    for r, row in enumerate(rows):
        for c, k in enumerate(row):
            if k is None: continue
            s, a, b = k if isinstance(k, tuple) else (k, c, c); y = 110 + 27 * r
            box(im, (X[a][0], y, X[b][1], y + 23)); text(im, ((X[a][0] + X[b][1]) / 2, y + 12), s, 13, WHITE if s.isdigit() else CYAN)
    return im


def cal_grid():
    im = new(480, 140); d = ImageDraw.Draw(im); d.rectangle((8, -5, 471, 145), fill=PANEL + (235,), outline=LINE + (255,))
    for r in range(6):
        for c in range(7): box(im, (33 + 60 * c, int(5 + 22.6 * r), 86 + 60 * c, int(5 + 22.6 * r) + 19))
    return im


def cassette():
    im = new(480, 147); d = ImageDraw.Draw(im); d.rectangle((30, 10, 449, 160), fill=PANEL + (255,), outline=CYAN + (255,)); brackets(d, (26, 6, 453, 160), 16, MAG, 1)
    text(im, (240, 32), "[ REC // TAPE_01 ]", 16, CYAN); d.rectangle((53, 58, 427, 160), fill=BG + (255,), outline=LINE + (255,))
    for cx in (152, 328):
        n = new(100 * S, 100 * S); q = ImageDraw.Draw(n); q.ellipse((2 * S, 2 * S, 98 * S, 98 * S), outline=CYAN + (255,), width=2 * S); q.ellipse((26 * S, 26 * S, 74 * S, 74 * S), outline=MAG + (255,), width=2 * S)
        for k in range(6):
            a = k * math.pi / 3; q.line([(50 + r * f(a)) * S for r in (14, 23) for f in (math.cos, math.sin)], fill=WHITE + (255,), width=3 * S)
        n = n.resize((100, 100), Image.LANCZOS); im.alpha_composite(n.crop((0, 0, 100, 69)), (cx - 50, 78))
    return im


def eq_slider():
    im = new(30, 125); d = ImageDraw.Draw(im); d.rectangle((13, 2, 16, 121), fill=LINE + (255,))
    for k in range(7): d.line((5 if k != 3 else 1, 6 + 18 * k, 24 if k != 3 else 28, 6 + 18 * k), fill=CYAN + (255,))
    return im


def overrides(app):
    o = {}
    if app == "music":
        o[1] = app_icon("note")
        for i, (w, h) in {2: (94, 98), 3: (89, 91), 4: (74, 74)}.items():
            im = Image.new("RGBA", (w, h), BG + (255,)); box(im, (1, 1, w - 2, h - 2), br=14); put(im, glyph("note", 44, CYAN + (255,)), w / 2, h / 2); o[i] = im
        for k, g in enumerate(("play", "pause", "stop", "rew", "ff", "prev", "next")):
            for s in (0, 1): o[34 + 2 * k + s] = button(72, 72, g, sel=bool(s), inset=9 if k < 3 else 12, gs=24 if k < 3 else 20)
        o[31], o[32], o[33] = bar(233, 6, LINE), bar(233, 6, CYAN), dot(16, 16, MAG, 5)
        o[57] = o[78] = panel(480, 272, (8, 77, 472, 280), (78, 50, 402, 105)); o[61] = o[84] = eq_slider()
        o[64] = o[86] = dot(24, 24, MAG, 7); o[65] = o[87] = dot(24, 24, CYAN, 6)
        for i, s in ((62, "80Hz"), (66, "200Hz"), (68, "1KHz"), (70, "4KHz"), (72, "8KHz"), (88, "TruBass"), (92, "Focus"), (94, "Center"), (96, "Defin."), (98, "Speaker")):
            for k in (0, 1): o[i + k] = button(47, 34, label=s, sel=bool(k), inset=1, sz=11 if len(s) < 6 else 9)
        for b in (74, 104):
            for k, (g, s) in enumerate((("ok", 0), ("ok", 1), ("no", 0), ("no", 1))): o[b + k] = button(60, 52, g, sel=bool(s), gs=20)
        o[90], o[91] = dot(18, 16, LINE, 6), dot(18, 16, CYAN, 6)
        im = new(26, 112); box(im, (2, 0, 23, 108)); text(im, (13, 32), "off", 10, GREY); text(im, (13, 80), "on", 10, GREY); o[100] = im
        for i, s in ((101, "on"), (102, "off")): im = new(20, 60); box(im, (0, 0, 18, 57), True); text(im, (10, 29), s, 9, BG); o[i] = im
    elif app == "emulator": o[1], o[2] = background(), app_icon("pad")
    elif app == "setting": o[30] = app_icon("gear")
    elif app == "calculat":
        o[1], o[32], o[2], o[27] = background(320, 240), background(), calc_board(), app_icon("calc"); o[30] = Image.new("RGBA", (24, 22), KEY + (255,))
        for i, s in zip(list(range(3, 27)) + [28, 29, 31], ["Backspace", "CE", "C", "÷", "+/-", "1/x", "%", "MC", "MR", "MS", "M+", "×", "-", "+", "=", ".", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "√"]): o[i] = s
    elif app == "calendar":
        o[1], o[28] = cal_grid(), app_icon("cal"); im = panel(480, 84, (6, 34, 472, 90), (96, 4, 383, 61)); o[3] = im
        im = new(58, 22); box(im, (3, 1, 55, 20), True); o[7] = im
        im = new(385, 16)
        for k, s in enumerate(("SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT")): text(im, (12 + 60 * k, 8), s, 11, MAG if k in (0, 6) else CYAN)
        o[2] = im
    elif app == "recorder":
        o[9], o[16] = cassette(), app_icon("mic"); o[4], o[5] = Image.new("RGBA", (242, 4), LINE + (255,)), Image.new("RGBA", (242, 4), CYAN + (255,))
        for i, s in ((1, "Standby"), (2, "Recording"), (3, "Pause")): im = new(138, 32); text(im, (69, 16), s, 20, CYAN if i != 2 else MAG); o[i] = im
        o[6], o[7] = dot(26, 25, GREY, 7), dot(26, 25, MAG, 7)
        for i, g in ((8, "pause"), (18, "stop")): im = new(26, 25); put(im, glyph(g, 16, CYAN + (255,)), 13, 12); o[i] = im
    elif app == "photo":
        for k, (g, s) in enumerate((("left", 0), ("left", 1), ("right", 0), ("right", 1))): o[3 + k] = button(34, 64, g, sel=bool(s), inset=5, gs=18)
        for k, s in enumerate(("90", "180", "270", "360")): o[7 + k] = button(64, 64, label=s + "°", inset=9, sz=15)
        for k, (g, s) in enumerate((("play", 0), ("play", 1), ("pause", 0), ("pause", 1))): o[11 + k] = button(64, 64, g, sel=bool(s), inset=9, gs=22)
        im = Image.new("RGBA", (480, 27), BG + (255,)); ImageDraw.Draw(im).line((0, 0, 480, 0), fill=CYAN + (255,)); o[15] = im
        for i, g, s in ((21, 0, 0), (22, 0, 1), (23, "bad", 0), (24, "bad", 1), (25, "files", 0), (26, "files", 1)):
            im = new(83, 63); d = ImageDraw.Draw(im); b = (1, 1, 78, 58)
            if g: d.rectangle(b, fill=KEY + (255,)); put(im, glyph(g, 32, (CYAN if s else GREY) + (255,)), 40, 30)
            d.rectangle(b, outline=(CYAN if s else LINE) + (255,), width=2 if s else 1); o[i] = im
        im = new(52, 52); box(im, (0, 0, 48, 48)); put(im, glyph("pic", 32, CYAN + (255,)), 24, 24); o[27] = im
        o[28] = panel(480, 272, (14, 56, 465, 280))
    elif app == "watch":
        o[1], o[2], o[17] = background(), panel(480, 272, (8, 79, 471, 280), (97, 53, 383, 101)), app_icon("clock")
        for i, s in ((5, True), (6, False)): im = new(400, 39); box(im, (3, 1, 47, 36), s); box(im, (71, 1, 397, 36), s); o[i] = im
        for i, g, s in ((18, "tplay", 0), (19, "tpause", 1), (20, "swap", 1), (21, "reset", 0)): o[i] = button(60, 60, g, sel=bool(s), gs=30)
    return o


def pictures(out):
    os.makedirs(out, exist_ok=True)
    def sm(im, s, x, y, a="lm", c=GREY): text(im, (x, y), s, 11, c, a, False)
    def glow(im, box_, amt=.5):
        g = im.filter(ImageFilter.GaussianBlur(7)); return ImageChops.screen(im.convert("RGB"), Image.eval(g.convert("RGB"), lambda v: int(v * amt))).convert("RGBA")
    im = background(); d = ImageDraw.Draw(im)
    glitch(im, (240, 116), "X9S", 78, d=4); im = glow(im, None); d = ImageDraw.Draw(im); brackets(d, (118, 58, 362, 170), 20, CYAN, 3)
    text(im, (240, 196), "KLAUS JACKSON", 18, WHITE); d.rectangle((140, 220, 340, 226), outline=LINE); d.rectangle((142, 222, 290, 224), fill=CYAN)
    sm(im, "SYS.BOOT // HANDHELD", 14, 18); sm(im, "ATJ2273S", 466, 18, "rm"); sm(im, "> loading_", 240, 244, "mm", (0, 255, 60))
    im.convert("RGB").save(out + "/1-startup.jpg", quality=95, subsampling=0)
    im = background(); d = ImageDraw.Draw(im); glitch(im, (240, 126), "OFFLINE", 54, d=3); im = glow(im, None); d = ImageDraw.Draw(im); brackets(d, (92, 80, 388, 172), 18, MAG, 3); sm(im, "SYS.HALT // GOODBYE", 240, 200, "mm")
    im.convert("RGB").save(out + "/2-shutdown.jpg", quality=95, subsampling=0)
    im = background(); d = ImageDraw.Draw(im); brackets(d, (4, 4, 475, 267), 16, (0, 130, 140), 1); im.convert("RGB").save(out + "/3-wallpaper.jpg", quality=95, subsampling=0)


def main(src, out):
    sys.stdout.reconfigure(encoding="utf-8")
    for app in sorted(os.listdir(src)):
        d = f"{src}/{app}/s480272_style_1"
        if not os.path.isdir(d): continue
        for f in [f for f in os.listdir(d) if f.lower().endswith(".res")]:
            head, items = R.load(f"{d}/{f}"); ov = overrides(app); done = 0
            for it in items:
                num = int(it[0].strip(b"\0")[3:]); im = R.decode(it[1], it[2])
                if im is None: continue
                n = ov.get(num)
                if isinstance(n, str): w, h = im.size; n = button(w, h, label=n, sel=True, inset=1, sz=max(14, h // 2))
                if n is None: n = tint(im, app in ("music", "emulator"))
                if n.size != im.size: n = n.resize(im.size, Image.LANCZOS)   # zapps skins are drawn for 800x480
                it[2] = R.encode(it[1], n); done += 1
            t = f"{out}/apps/{app}/s480272_style_1"; os.makedirs(t, exist_ok=True); R.save(f"{t}/{f}", head, items); print(app, f, done)
    pictures(out + "/pictures")


main(*sys.argv[1:3])
