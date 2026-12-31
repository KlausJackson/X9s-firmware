/* PC test: drives the real menu code with fake buttons and writes screenshots (PPM).
   usage: host_test CARD_DIR OUT_DIR */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <sys/stat.h>
#include "core.h"
static const char *card, *out; static char last[2048]; static int quit, saved, fails; static char store[64]; static int stored;
static void host(char *d, const char *p) { sprintf(d, "%s%s", card, p + strlen("/mnt/card")); }
int sys_list(const char *p, void (*add)(const char *, int)) {
    char h[2048], f[4096]; struct dirent *e; struct stat s; DIR *d; host(h, p); if (!(d = opendir(h))) return -1;
    while ((e = readdir(d))) { sprintf(f, "%s/%s", h, e->d_name); add(e->d_name, !stat(f, &s) && S_ISDIR(s.st_mode)); }
    closedir(d); return 0; }
int sys_exists(const char *p) { char h[2048]; FILE *f; host(h, p); f = fopen(h, "rb"); if (f) fclose(f); return !!f; }
void sys_launch(const char *c) { strcpy(last, c); }
void sys_quit(int c) { quit = c; }
int sys_load(void *b, int n) { if (!stored) return 0; memcpy(b, store, n); return 1; }
void sys_save(const void *b, int n) { memcpy(store, b, n); stored = 1; saved++; }
static void shot(const char *n) { char p[1024]; FILE *f; int i; core_draw(); sprintf(p, "%s/%s.ppm", out, n); f = fopen(p, "wb"); fprintf(f, "P6 %d %d 255\n", W, H);
    for (i = 0; i < W * H; i++) { int c = screen[i]; fputc((c >> 11) << 3, f); fputc((c >> 5 & 63) << 2, f); fputc((c & 31) << 3, f); } fclose(f); }
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL line %d: %s [%s]\n", __LINE__, #x, last); } } while (0)
enum { U = 0x100, D = 0x200, L = 0x10, R = 0x20, A = 0x40, B = 0x80 };
static void k(int c) { core_key(c, 0); core_draw(); }
int main(int c, char **v) {
    int i, codes[] = { U, D, L, R, A, B }; card = v[1]; out = v[2]; (void)c;
    core_init(); shot("1-setup"); k(U); k(U); shot("2-setup-repeat"); for (i = 1; i < 6; i++) k(codes[i]); CHECK(saved == 1);
    shot("3-home"); k(R); k(A); CHECK(!strcmp(last, "/mnt/card/apps/music/music.app"));
    k(D); k(A); CHECK(!strcmp(last, "/mnt/card/apps/video/video.app"));
    k(D); k(D); k(A); shot("3b-buttons"); for (i = 0; i < 6; i++) k(codes[i]); CHECK(saved == 2);   /* redo the setup */
    k(U); k(U); k(U); k(L); k(A); shot("4-games"); k(B); shot("5-home"); k(B); CHECK(quit == B);
    k(A); for (i = 0; i < 400; i++) core_key(D, 1); shot("6-end"); for (i = 0; i < 40; i++) k(L);
    k(A); shot("7-folder"); last[0] = 0; for (i = 0; i < 60; i++) k(R); k(A); CHECK(strstr(last, "emulator.app playing \"/mnt/card/game/")); printf("launch: %s\n", last);
    shot("8-file"); k(B); shot("9-back");
    /* random buttons: must never crash or leave the card folder */
    srand(1); for (i = 0; i < 60000; i++) { core_key(codes[rand() % 6], rand() % 9 == 0); if (i % 50 == 0) core_draw(); }
    core_init(); CHECK(saved >= 1); printf("done, %d failures\n", fails); return fails; }

/* the backup needs the device; the PC test only needs these names */
void sys_redraw(void) { }
int  sys_backup_wanted(void) { return 0; }
void sys_backup(int start) { (void)start; }
