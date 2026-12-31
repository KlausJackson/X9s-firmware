#ifndef CORE_H
#define CORE_H
#define W 480
#define H 272
enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_COUNT };
extern unsigned short screen[W * H];

/* Called by the device layer (or the PC test). */
void core_init(void);
void core_draw(void);
void core_key(int code, int repeat);   /* raw button code */

void core_backup(const char *text, const char *detail, int files, int kb, int finished);   /* progress of the backup */

/* Provided by the device layer (or the PC test). */
int  sys_list(const char *path, void (*add)(const char *name, int is_dir));   /* 0 = ok */
int  sys_exists(const char *path);
void sys_launch(const char *command);  /* start an app; the menu gets the screen back afterwards */
void sys_quit(int code);               /* close the menu once this button is released */
int  sys_load(void *buf, int len);     /* saved buttons, returns 1 when complete */
void sys_save(const void *buf, int len);
void sys_redraw(void);
int  sys_backup_wanted(void);          /* the card has a backup folder that is not filled yet */
void sys_backup(int start);            /* 1 = start, 0 = stop */
#endif
