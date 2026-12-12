#ifndef VIBE_PLAYLISTS_H
#define VIBE_PLAYLISTS_H

#include "app.h"

#define PL_MAX 64
#define PL_NAME_MAX 96

/* rows of the playlists page (list of playlists, one playlist, or a menu) */
enum { PLR_UP, PLR_NEW, PLR_EMPTY, PLR_PLAYLIST, PLR_ADD, PLR_TRACK, PLR_MENU, PLR_HINT };
/* actions of PLR_MENU rows */
enum { PMA_PLAY, PMA_RENAME, PMA_DELETE, PMA_UP, PMA_DOWN, PMA_REMOVE, PMA_BACK };

typedef struct {
    int kind;
    int idx;          /* playlist / track index or PMA_* */
    char text[160];
} PlRow;

void pl_load(const char *path);
void pl_save(void);
int pl_count(void);
const char *pl_name(int i);
int pl_track_count(int i);
const char *pl_track(int pi, int ti);
int pl_create(const char *name);            /* -1 when the name exists or full */
int pl_rename(int i, const char *name);     /* -1 when the name exists */
void pl_delete(int i);
void pl_add(int pi, const char *path);
int pl_add_many(int pi, char **paths, int n);
void pl_remove(int pi, int ti);
void pl_move(int pi, int ti, int dir);      /* dir -1 = up, +1 = down */
int pl_find(const char *name);
int pl_current(void);                       /* playlist open on the page, -1 = list */
void pl_set_current(int i);

/* rows of the page, rebuilt every frame */
void pl_rows_build(void);
int pl_row_count(void);
const PlRow *pl_row(int i);
const char *pl_row_text(int i);
void pl_row_value(int i, char *buf, int max);

int pl_menu_open(int row);   /* returns 1 and resets selection when a menu opens */
int pl_in_menu(void);
void pl_menu_close(void);
int pl_menu_playlist(void);  /* open playlist menu: playlist index, else -1 */
int pl_menu_track_pl(void);  /* open track menu: playlist index, else -1 */
int pl_menu_track(void);     /* open track menu: track index, else -1 */
void pl_set_confirm(int on);
int pl_confirm(void);

#endif
