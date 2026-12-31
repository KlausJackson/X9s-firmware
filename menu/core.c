/* Neon menu: state and drawing. No device calls here, so it also builds on a PC. */
#include "core.h"
#include "font.h"

#define RGB(r, g, b) (unsigned short)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3)
#define BG    RGB(9, 11, 15)
#define PANEL RGB(16, 20, 26)
#define GRID  RGB(11, 30, 34)
#define LINE  RGB(28, 84, 96)
#define CYAN  RGB(0, 240, 255)
#define MAG   RGB(255, 0, 220)
#define WHITE RGB(242, 244, 246)
#define GREY  RGB(140, 160, 168)

#define APPS "/mnt/card/apps/"
#define GAMES "/mnt/card/game"
#define MAX_FILES 1500
#define POOL 65536
#define PATH 700
#define ROWS 9

unsigned short screen[W * H];

static const char *const key_names[K_COUNT] = { "UP", "DOWN", "LEFT", "RIGHT", "OPEN (A)", "BACK (B)" };
static const struct { const char *title, *hint, *app; } items[] = {
    { "GAMES",    "browse the card",       0 },
    { "MUSIC",    "player",                APPS "music/music.app" },
    { "PICTURES", "gallery",               APPS "photo/photo.app" },
    { "VIDEO",    "movies",                APPS "video/video.app" },
    { "SETTINGS", "device options",        APPS "setting/setting.app" },
    { "BUTTONS",  "set up the controls",   0 },
};
#define ITEMS ((int)(sizeof items / sizeof *items))

static enum { S_KEYS, S_HOME, S_FILES, S_BACKUP } state;
static enum { B_ASK, B_RUN, B_END } bstate;
static const char *btext, *bdetail;
static int bfiles, bkb;
static struct { unsigned magic; int code[K_COUNT]; } keys;
#define MAGIC 0x4B395858
static int learning, home, last_code, sel, top, count, pool_used;
static const char *note;
static char pool[POOL], path[PATH], back_to[256], command[PATH + 330];
static struct { unsigned short off; unsigned char dir; } files[MAX_FILES];

/* ---------- small helpers ---------- */
static int len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void copy(char *d, const char *s) { while ((*d++ = *s++)) ; }
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static int before(int a, int b) {
    const unsigned char *x = (unsigned char *)pool + files[a].off, *y = (unsigned char *)pool + files[b].off;
    if (files[a].dir != files[b].dir) return files[a].dir > files[b].dir;
    while (*x && low(*x) == low(*y)) x++, y++;
    return low(*x) < low(*y);
}

/* ---------- drawing ---------- */
static void fill(int x, int y, int w, int h, unsigned short c) {
    int i, j;
    for (j = y < 0 ? 0 : y; j < y + h && j < H; j++)
        for (i = x < 0 ? 0 : x; i < x + w && i < W; i++) screen[j * W + i] = c;
}

static void frame(int x, int y, int w, int h, unsigned short c) {
    fill(x, y, w, 1, c); fill(x, y + h - 1, w, 1, c); fill(x, y, 1, h, c); fill(x + w - 1, y, 1, h, c);
}

static void corners(int x, int y, int w, int h, int n, unsigned short c) {
    fill(x, y, n, 2, c);             fill(x, y, 2, n, c);
    fill(x + w - n, y, n, 2, c);     fill(x + w - 2, y, 2, n, c);
    fill(x, y + h - 2, n, 2, c);     fill(x, y + h - n, 2, n, c);
    fill(x + w - n, y + h - 2, n, 2, c); fill(x + w - 2, y + h - n, 2, n, c);
}

static unsigned short mix(unsigned short a, unsigned short b, int t) {   /* t: 0..255 */
    int r = (a >> 11) + (((b >> 11) - (a >> 11)) * t) / 255;
    int g = (a >> 5 & 63) + (((b >> 5 & 63) - (a >> 5 & 63)) * t) / 255;
    int l = (a & 31) + (((b & 31) - (a & 31)) * t) / 255;
    return (unsigned short)(r << 11 | g << 5 | l);
}

static void text(int x, int y, const char *s, unsigned short c, int big, int max) {
    int w = big ? FB_W : FS_W, h = big ? FB_H : FS_H, i, j, n;
    const unsigned char *font = big ? font_b : font_s, *g;
    for (n = 0; *s && n < max; s++) {
        unsigned char ch = (unsigned char)*s;
        if ((ch & 0xC0) == 0x80) continue;          /* rest of a UTF-8 letter */
        if (ch < 32 || ch > 126) ch = '?';
        g = font + (ch - 32) * w * h;
        for (j = 0; j < h; j++) for (i = 0; i < w; i++) {
            int px = x + n * w + i, py = y + j, a = g[j * w + i];
            if (a && px >= 0 && px < W && py >= 0 && py < H) screen[py * W + px] = mix(screen[py * W + px], c, a);
        }
        n++;
    }
}

static void centre(int y, const char *s, unsigned short c, int big) {
    text((W - len(s) * (big ? FB_W : FS_W)) / 2, y, s, c, big, 60);
}

static void number(char *d, int v) {
    char t[12]; int n = 0;
    do t[n++] = (char)('0' + v % 10), v /= 10; while (v);
    while (n) *d++ = t[--n];
    *d = 0;
}

static void backdrop(const char *title, const char *hint) {
    static const char hex[] = "0123456789ABCDEF";
    char code[] = "KEY 00000000"; int i;
    fill(0, 0, W, H, BG);
    for (i = 16; i < W; i += 32) fill(i, 0, 1, H, GRID);
    for (i = 16; i < H; i += 32) fill(0, i, W, 1, GRID);
    fill(0, 0, W, 28, PANEL); fill(0, 28, W, 1, LINE);
    text(12, 5, title, CYAN, 0, 36); text(W - 12 - 8 * FS_W, 5, "X9S//SYS", GREY, 0, 8);
    fill(0, H - 24, W, 24, PANEL); fill(0, H - 25, W, 1, LINE);
    text(12, H - 22, note ? note : hint, note ? MAG : GREY, 0, 36);
    for (i = 0; i < 8; i++) code[4 + i] = hex[(unsigned)last_code >> (28 - 4 * i) & 15];
    text(W - 12 - 12 * FS_W, H - 22, code, LINE, 0, 12);
}

static void draw_keys(void) {
    char step[] = "STEP 1 / 6";
    step[5] = (char)('1' + learning);
    backdrop("BUTTON SETUP", "press the button shown");
    corners(90, 74, 300, 130, 20, CYAN);
    centre(88, step, GREY, 0);
    text((W - len(key_names[learning]) * FB_W) / 2 - 2, 116, key_names[learning], MAG, 1, 20);
    centre(116, key_names[learning], CYAN, 1);
    centre(170, "press it once", WHITE, 0);
}

static void draw_home(void) {
    int i;
    backdrop("> HOME_", "A open   B exit");
    text(16, 34, "X9S", MAG, 1, 3); text(18, 34, "X9S", CYAN, 1, 3);
    text(88, 50, "SELECT A MODULE", GREY, 0, 20);
    for (i = 0; i < ITEMS; i++) {
        int x = 16 + (i & 1) * 228, y = 84 + (i >> 1) * 54, on = i == home;
        fill(x, y, 220, 46, on ? CYAN : PANEL); frame(x, y, 220, 46, on ? CYAN : LINE);
        corners(x, y, 220, 46, 9, on ? WHITE : CYAN);
        text(x + 14, y + 4, items[i].title, on ? BG : WHITE, 0, 16);
        text(x + 14, y + 22, items[i].hint, on ? BG : GREY, 0, 21);
    }
}

static void draw_files(void) {
    char pos[32]; int i, bar;
    backdrop(path + len("/mnt/card/"), "A open  B back  < > page");
    for (i = 0; i < ROWS && top + i < count; i++) {
        int n = top + i, y = 36 + i * 23, on = n == sel;
        if (on) { fill(10, y, 446, 22, CYAN); corners(10, y, 446, 22, 6, WHITE); }
        text(18, y + 1, files[n].dir ? "[+]" : " - ", on ? BG : files[n].dir ? MAG : LINE, 0, 3);
        text(54, y + 1, pool + files[n].off, on ? BG : WHITE, 0, 44);
    }
    if (!count) centre(120, "NOTHING HERE", GREY, 0);
    fill(464, 36, 3, ROWS * 23, LINE);
    if (count > ROWS) {
        bar = ROWS * 23 * ROWS / count; if (bar < 10) bar = 10;
        fill(463, 36 + (ROWS * 23 - bar) * top / (count - ROWS), 5, bar, CYAN);
    }
    if (count) { number(pos, sel + 1); i = len(pos); pos[i++] = '/'; number(pos + i, count); }
    else pos[0] = 0;
    fill(W - 12 - 12 * FS_W, 2, 12 * FS_W + 8, 24, PANEL);
    text(W - 12 - len(pos) * FS_W, 5, pos, WHITE, 0, 12);
}

static void draw_backup(void) {
    char t[64]; int n;
    backdrop("> BACKUP_", bstate == B_ASK ? "A start   B not now" : bstate == B_RUN ? "B stop" : "B back to the menu");
    corners(60, 60, 360, 150, 20, bstate == B_RUN ? MAG : CYAN);
    if (bstate == B_ASK) {
        centre(80, "COPY INTERNAL FILES TO THE CARD", CYAN, 0);
        centre(116, "Only reads the device.", WHITE, 0);
        centre(138, "If it restarts, open this again:", WHITE, 0);
        centre(160, "it skips what got stuck.", WHITE, 0);
        return;
    }
    centre(90, btext, CYAN, 0);
    number(t, bfiles); copy(t + len(t), " files"); centre(126, t, WHITE, 0);
    number(t, bkb); n = len(t); copy(t + n, " KB"); centre(150, t, WHITE, 0);
    n = len(bdetail); text(12, 220, bdetail + (n > 45 ? n - 45 : 0), GREY, 0, 45);
}

void core_backup(const char *text, const char *detail, int files_done, int kb, int finished) {
    btext = text; bdetail = detail; bfiles = files_done; bkb = kb;
    if (state == S_BACKUP) { bstate = finished ? B_END : B_RUN; sys_redraw(); }
}

static void enter_home(void) {
    static int asked;
    state = S_HOME;
    if (!asked && sys_backup_wanted()) { state = S_BACKUP; bstate = B_ASK; }
    asked = 1;
}

void core_draw(void) {
    if (state == S_BACKUP) draw_backup(); else if (state == S_KEYS) draw_keys(); else if (state == S_HOME) draw_home(); else draw_files();
}

/* ---------- file list ---------- */
static void add(const char *name, int dir) {
    int n = len(name);
    if (name[0] == '.' || count >= MAX_FILES || pool_used + n + 1 > POOL) return;
    if (!dir && n > 4 && (same(name + n - 4, ".sav") || same(name + n - 4, ".ini") || same(name + n - 4, ".txt"))) return;
    files[count].off = (unsigned short)pool_used; files[count++].dir = (unsigned char)!!dir;
    copy(pool + pool_used, name); pool_used += n + 1;
}

static void sort(int n) {    /* heap sort: no recursion, no extra memory */
    int i, root, child, end;
#define SWAP(a, b) do { __typeof__(files[0]) t = files[a]; files[a] = files[b]; files[b] = t; } while (0)
    for (i = n / 2 - 1, end = n; end > 1; ) {
        if (i >= 0) root = i--; else { end--; SWAP(0, end); root = 0; }
        while ((child = 2 * root + 1) < end) {
            if (child + 1 < end && before(child, child + 1)) child++;
            if (!before(root, child)) break;
            SWAP(root, child); root = child;
        }
    }
}

static void show(int n) {
    sel = n < 0 ? 0 : n >= count ? count ? count - 1 : 0 : n;
    if (sel < top) top = sel;
    if (sel >= top + ROWS) top = sel - ROWS + 1;
}

static void open_dir(const char *focus) {
    int i;
    count = pool_used = sel = top = 0; state = S_FILES;
    if (sys_list(path, add)) note = "cannot read this folder";
    sort(count);
    if (focus) for (i = 0; i < count; i++) if (same(pool + files[i].off, focus)) { show(i); break; }
}

static void open_file(void) {
    int n = len(path); const char *name = pool + files[sel].off;
    if (!count) return;
    if (n + len(name) + 2 > PATH) { note = "name is too long"; return; }
    path[n] = '/'; copy(path + n + 1, name);
    if (files[sel].dir) { open_dir(0); return; }
    copy(command, APPS "emulator/emulator.app playing \"");
    copy(command + len(command), path); copy(command + len(command), "\"");
    path[n] = 0;
    sys_launch(command);
}

static void go_up(void) {
    int n = len(path);
    if (same(path, GAMES)) { state = S_HOME; return; }
    while (n && path[n] != '/') n--;
    path[n] = 0;
    back_to[0] = 0; if (len(path + n + 1) < (int)sizeof back_to) copy(back_to, path + n + 1);
    open_dir(back_to);
}

/* ---------- input ---------- */
static void learn(int code) {
    int i;
    for (i = 0; i < learning; i++) if (keys.code[i] == code) { note = "already used, press another"; return; }
    keys.code[learning++] = code;
    if (learning == K_COUNT) { keys.magic = MAGIC; sys_save(&keys, sizeof keys); enter_home(); }
}

void core_key(int code, int repeat) {
    int k;
    last_code = code; note = 0;
    if (state == S_KEYS) { if (!repeat) learn(code); return; }
    for (k = 0; k < K_COUNT && keys.code[k] != code; k++) ;
    if (repeat && k > K_RIGHT) return;
    if (state == S_BACKUP) {
        if (k == K_OK && bstate == B_ASK) sys_backup(1);
        else if (k == K_BACK) { if (bstate == B_RUN) sys_backup(0); else state = S_HOME; }
    } else if (state == S_HOME) switch (k) {
        case K_UP:    if (home > 1) home -= 2; break;
        case K_DOWN:  if (home + 2 < ITEMS) home += 2; break;
        case K_LEFT:  home &= ~1; break;
        case K_RIGHT: if ((home | 1) < ITEMS) home |= 1; break;
        case K_BACK:  sys_quit(code); break;
        case K_OK:
            if (items[home].app) { if (sys_exists(items[home].app)) sys_launch(items[home].app); else note = "app is missing from the card"; }
            else if (home) { learning = 0; state = S_KEYS; }
            else { copy(path, GAMES); open_dir(0); }
    } else switch (k) {
        case K_UP:    show(sel ? sel - 1 : repeat ? 0 : count - 1); break;
        case K_DOWN:  show(sel + 1 < count ? sel + 1 : repeat ? sel : 0); break;
        case K_LEFT:  show(sel - ROWS); break;
        case K_RIGHT: show(sel + ROWS); break;
        case K_OK:    open_file(); break;
        case K_BACK:  go_up(); break;
    }
}

void core_init(void) {
    learning = home = 0; note = 0;
    if (sys_load(&keys, sizeof keys) && keys.magic == MAGIC) enter_home(); else state = S_KEYS;
}
