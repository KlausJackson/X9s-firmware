/* Copies the X9s's internal files to the card. Opens everything internal read-only and never writes there.
   Small steps from a timer: the firmware restarts the device when an app stops answering for seconds.
   Folders are never listed: on the device /mnt/diska comes back empty and /mnt/sdisk hangs it, so files are asked for
   by name. Every item is noted on the card before it is touched; after a restart the backup goes on with the next one.
     journal.txt  number of each item started; the last one is the item that hung
     log.txt      results: size and FNV-1a hash */
#include "include_case.h"
#include "core.h"
#define DEST   "/mnt/card/x9s-backup/"
#define FW_NEW 0x601
#define FW_ADD 0x209
#define CHUNK  4096
#define NAME   256
#define A "/mnt/diska/apps/"
#define L "/mnt/diska/lib/"
#define S "s480272_style_1/"

/* the last item is the whole chip */
static const char *const items[] = {
    A "manager.app", A "launcher/launcher.app", A "launcher/lang.desktop", A "launcher/lang_s480272.desktop",
    A "launcher/tools.desktop", A "launcher/" S "desktop.so", A "launcher/" S "launcher.sty", A "launcher/" S "launcher.res",
    A "launcher/" S "launcher_en_GB.str", A "config.app", A "msg_serv.app", "/mnt/diska/sys/config.bin",
    L "applib.so", L "style.so", L "fusion.so", L "commonui/commonui.so", L "commonui/" S "commonui.sty",
    L "commonui/" S "commonui.res", L "commonui/" S "commonui_en_GB.str", A "setting/date.desktop", A "anim_on/anim_on.app",
    A "anim_off/anim_off.app", A "m_engine.app", A "fmengine.app", A "usb/usb.app", A "pl_gener/pl_gener.app",
    A "browser/browser.app", A "browser/browser.desktop", A "calibrat/calibrat.app", A "tvoffset/tvoffset.app",
    "/dev/flash" };
#define ITEMS ((int)(sizeof items / sizeof *items))

static enum { IDLE, PICK, COPY, RAW_1, RAW_2 } job;
static unsigned char room[CHUNK + 64], *buf;     /* buf is aligned by hand: the attribute changes the ELF header */
static char to[NAME + 32];
static const char *from = "";
static int item, timer = -1, in = -1, out = -1, nfiles, failed, ticks, noted;
static unsigned total, size, hash, first_hash, first_size;

/* close after every line and flush, so the text survives a restart */
static int put(const char *file, int mode, const char *s, int n) {
    int ok, f = open(file, mode);
    if (f < 0) return 0;
    ok = (int)write(f, s, (size_t)n) == n;
    sys_fsync((unsigned)f); close(f);
    return ok;
}

static void line(const char *what, const char *name, unsigned a, unsigned b) {
    static char s[NAME + 80];
    int n = snprintf(s, sizeof s, "%s %s %u %08X\r\n", what, name, a, b);
    put(DEST "log.txt", FW_ADD, s, n < (int)sizeof s ? n : (int)sizeof s - 1);
}

static int journal(int n) {
    char s[16];
    return put(DEST "journal.txt", FW_ADD, s, snprintf(s, sizeof s, "%d\n", n));
}

static void close_all(void) {
    if (in >= 0) close(in);
    if (out >= 0) close(out);
    in = out = -1;
}

static void finish(const char *text) {
    close_all(); job = IDLE;
    if (timer != -1) kill_timer(timer);
    timer = -1;
    line("end", text, (unsigned)nfiles, (unsigned)failed);
    core_backup(text, "", nfiles, (int)(total >> 10), 1);
}

static void done(void) {
    put(DEST "done.txt", FW_NEW, "1\r\n", 3);
    finish(failed ? "DONE, SOME ITEMS SKIPPED" : "DONE");
}

/* 1 = more to read, 0 = end, -1 = read error, -2 = card error */
static int piece(int keep) {
    int i, k, n;
    for (k = 0; k < 8; k++) {
        n = (int)read(in, buf, CHUNK);
        if (n <= 0) return n < 0 ? -1 : 0;
        if (n > CHUNK) return -1;
        for (i = 0; i < n; i++) hash = (hash ^ buf[i]) * 16777619u;      /* FNV-1a */
        if (keep && (int)write(out, buf, (size_t)n) != n) return -2;
        size += (unsigned)n; total += (unsigned)n;
    }
    return 1;
}

static void begin(void) { size = 0; hash = 2166136261u; }

static void raw_open(void) {
    close_all();
    if (job == RAW_1) out = open(DEST "flash.bin", FW_NEW);
    in = open("/dev/flash", O_RDONLY);
    begin();
}

static void act(void) {                         /* the item is noted on the card: now touch it */
    int i, n;
    noted = 0;
    if (item++ == ITEMS - 1) { job = RAW_1; raw_open(); line("raw-open", from, (unsigned)in, 0); return; }
    in = open(from, O_RDONLY);
    if (in < 0) { line("no-file", from, 0, 0); return; }
    strcpy(to, DEST); n = (int)strlen(DEST);            /* /mnt/diska/apps/x.app -> diska@apps@x.app */
    for (i = 5; from[i]; i++) to[n++] = from[i] == '/' ? '@' : from[i];
    to[n] = 0;
    out = open(to, FW_NEW); begin(); job = COPY;
}

static int step(void *unused) {
    int r;
    (void)unused;
    switch (job) {
    case IDLE: return 0;
    case PICK:
        if (noted) { act(); break; }
        if (item >= ITEMS) { done(); return 0; }
        from = items[item];
        if (!journal(item)) { finish("CARD WRITE FAILED"); return 0; }
        noted = 1; ticks = 0;                           /* redraw now, so a photo shows the item too */
        break;
    case COPY:
        r = out < 0 ? -2 : piece(1);
        if (r == -2) { finish("CARD WRITE FAILED"); return 0; }
        if (r > 0) break;
        close_all(); job = PICK;
        if (r) { failed++; line("read-error", from, size, hash); } else { nfiles++; line("file", from, size, hash); }
        break;
    case RAW_1: case RAW_2:
        r = in < 0 || (job == RAW_1 && out < 0) ? -1 : size >= 64u << 20 ? 0 : piece(job == RAW_1);
        if (r == -2) { finish("CARD WRITE FAILED"); return 0; }
        if (r > 0) break;
        line(r ? "raw-stopped" : "raw-read", "/dev/flash", size, hash);
        if (job == RAW_1 && size) { first_size = size; first_hash = hash; job = RAW_2; raw_open(); break; }
        if (job == RAW_2) line(size == first_size && hash == first_hash ? "raw-match" : "raw-DIFFERENT", "/dev/flash", size, hash);
        done(); return 0;
    }
    if (!(ticks++ % 12))
        core_backup(job == RAW_1 ? "COPYING CHIP" : job == RAW_2 ? "CHECKING CHIP" : "COPYING FILES", from, nfiles, (int)(total >> 10), 0);
    return 0;
}

int sys_backup_wanted(void) { return sys_exists(DEST "readme.txt") && !sys_exists(DEST "done.txt"); }

void sys_backup(int start) {
    char c; int f, n = 0, last = -1;
    if (!start) {
        if (job == IDLE) return;
        if (job != PICK || noted) journal(item - (job == PICK ? 1 : 2));    /* do this item again next time */
        finish("STOPPED"); return;
    }
    if (job != IDLE) return;
    if ((f = open(DEST "journal.txt", O_RDONLY)) >= 0) {
        while (read(f, &c, 1) == 1) {                  /* last complete line = last item started */
            if (c >= '0' && c <= '9') n = n * 10 + c - '0';
            else if (c == '-') n = -100000;                /* "-1": nothing finished yet */
            else if (c == '\n') { last = n < 0 ? -1 : n; n = 0; }
        }
        close(f);
    }
    buf = room + (64 - ((unsigned long)room & 63));
    nfiles = failed = ticks = noted = 0; total = 0;
    item = last + 1;
    line("start-at-item", item < ITEMS ? items[item] : "end", (unsigned)item, 0);
    if (item >= ITEMS) failed++;
    job = PICK;
    timer = set_timer(20, step, 0);
    if (timer == -1) finish("TIMER FAILED");
}
