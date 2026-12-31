/* Device layer: window, buttons, folders and starting other apps.
   This firmware's message numbers are one higher than the published SDK's from "active" on
   (checked in the stock watch.app and emulator.app), so they are written out here. */
#include "include_case.h"
#include "core.h"

#define FW_MSG_ACTIVE_SYNC    2011
#define FW_MSG_SET_FOREGROUND 2013
/* open() flags, also different from the SDK headers (stock photo.app and emulator.app) */
#define FW_WRITE_NEW 0x601           /* write, create, empty the file */
#define FW_WRITE_ADD 0x209           /* write, create, append */
#define MANAGER "/mnt/diska/apps/manager.app"
#define KEYFILE "/mnt/card/apps/ebook/menu_keys.bin"
#define LOGFILE "/mnt/card/apps/ebook/menu_log.txt"

static const clk_domain_t clk = { CLK_LOAD_MIN, CLK_LOAD_HIGH_0 };
static int win, dc, away, quit_code, key_notes = 8, sys_notes = 40;

/* One line per step, so a freeze shows how far it got. Written at start, launch, exit, for system messages, and for
   the first few buttons after each of those. */
static void note_step(const char *what, int value) {
    static char line[1200]; static int started;
    int n = 0, i, f = open(LOGFILE, started ? FW_WRITE_ADD : FW_WRITE_NEW);
    if (f < 0) return;
    started = 1;
    while (what[n] && n < 1150) { line[n] = what[n]; n++; }
    line[n++] = ' ';
    for (i = 28; i >= 0; i -= 4) line[n++] = "0123456789ABCDEF"[(unsigned)value >> i & 15];
    line[n++] = '\r'; line[n++] = '\n';
    write(f, line, (size_t)n); close(f);
}

static void present(void) {
    if (away) return;
    core_draw();
    gui_dc_draw_bitmap_ext(dc, (unsigned char *)screen, 0, 0, W, H, 2);
    gui_screen_update();
}

void sys_redraw(void) { present(); }

int sys_list(const char *path, void (*add)(const char *, int)) {
    struct dirent *e; DIR *d = opendir(path);
    if (!d) return -1;
    while ((e = readdir(d)))
        if (!(e->d_attrs & (ATTR_HIDDEN | ATTR_SYSTEM | ATTR_VOLUME))) add(e->d_name, e->d_attrs & ATTR_DIRECTORY);
    closedir(d);
    return 0;
}

int sys_exists(const char *path) {
    int f = open(path, O_RDONLY);
    if (f < 0) return 0;
    close(f); return 1;
}

int sys_load(void *buf, int len) {
    int n, f = open(KEYFILE, O_RDONLY);
    if (f < 0) return 0;
    n = (int)read(f, buf, (size_t)len); close(f);
    return n == len;
}

void sys_save(const void *buf, int len) {
    int f = open(KEYFILE, FW_WRITE_NEW);
    if (f < 0) return;
    write(f, buf, (size_t)len); close(f);
}

void sys_launch(const char *command) {
    static msg_apps_t m;
    memset(&m, 0, sizeof m);
    m.type = MSG_CREAT_APP;
    strncpy(m.content, command, MSG_CONTENT_SIZE - 1);
    note_step(command, 0);
    away = 1;
    enter_background_mode();
    note_step("launch sent", send_async_msg(MANAGER, &m));
}

void sys_quit(int code) {
    if (quit_code) exit_msg_loop();      /* second press: do not wait for the release */
    quit_code = code;
}

static void on_gui(gui_wm_message_t *m) {
    key_event_t *k;
    if (m->msgid != WM_MSG_KEY) { if (m->msgid != WM_MSG_CREATE) gui_wm_default_callback(m); return; }
    k = (key_event_t *)m->data.p;
    if (key_notes > 0) { key_notes--; note_step(away ? "key while away" : "key", (int)(k ? k->val | k->type : 0)); }
    if (away || !k) return;
    if (k->type == KEY_TYPE_DOWN || k->type == KEY_TYPE_HOLD) {
        core_key((int)k->val, k->type == KEY_TYPE_HOLD);
        present();
        clear_key_msg_queue(-1, KEY_TYPE_HOLD);
    } else if (quit_code == (int)k->val && (k->type & (KEY_TYPE_SHORT_UP | KEY_TYPE_LONG_UP | KEY_TYPE_HOLD_UP)))
        exit_msg_loop();
}

static int on_sys(msg_apps_t *m) {
    static msg_reply_t r;
    if (sys_notes > 0) { sys_notes--; note_step("system message", (int)m->type); }
    switch ((int)m->type) {
    case FW_MSG_ACTIVE_SYNC: r.type = MSG_REPLY_SUCCESS; reply_sync_msg(&r); break;
    case MSG_APP_QUIT: exit_msg_loop(); break;
    case FW_MSG_SET_FOREGROUND: 
        clear_key_msg_queue(-1, -1);
        enter_foreground_mode();
        gui_wm_set_focus(win);           /* without this the menu is drawn but gets no buttons */
        away = 0; key_notes = 8;
        present();
        note_step("back in front", 0);
        break;
    }
    return 0;
}

int main(int argc, const char *argv[]) {
    static const char *const names[] = {   /* paths as in the stock apps */
        "/mnt/diska/lib/applib.so", "/mnt/diska/lib/commonui/commonui.so", "/mnt/diska/lib/fusion.so",
        "gui.so", "/mnt/diska/lib/style.so", "apconfig.so" };
    static msg_apps_t msg;
    void *lib[6]; int i, n;
    note_step("start", argc);
    for (n = 0; n < 6; n++) {
        lib[n] = dlopen(names[n], RTLD_LAZY);
        if (!lib[n]) { note_step(names[n], -1); break; }
    }
    if (n == 6) {
        note_step("applib_init", applib_init(argc, argv, APP_TYPE_GUI));
        sys_pm_set_clk_domain(&clk);
        sty_set_screen_rotation(sty_get_view_rotation());
        win = gui_wm_create_window(0, 0, W, H, WM_CREATE_SHOW, on_gui, 0);
        note_step("window", win);
        if (win) {
            gui_wm_set_focus(win);
            dc = gui_dc_get(win);
            note_step("dc", dc);
            core_init();
            present();
            note_step("drawn", 0);
            register_sys_dispatcher((sys_msg_proc)on_sys);
            while (get_msg(&msg)) dispatch_msg(&msg);
            sys_backup(0);
            note_step("loop ended", 0);
            unregister_sys_dispatcher();
            gui_wm_delete_window(win);
        }
        sys_pm_clear_clk_domain(&clk);
        applib_quit();
    }
    for (i = n - 1; i >= 0; i--) dlclose(lib[i]);
    return 0;
}
