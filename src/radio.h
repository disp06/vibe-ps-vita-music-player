#ifndef VIBE_RADIO_H
#define VIBE_RADIO_H

#define RADIO_MAX 256

typedef struct {
    char group[96];   /* folder name, "" = top level */
    char name[128];
    char url[400];
} Station;

/* rows of the radio list (the current folder, or the action menu of one item) */
enum { RR_UP, RR_ADD, RR_ADD_M3U, RR_FOLDER, RR_STATION, RR_MENU, RR_HINT };
/* actions of RR_MENU rows */
enum { MA_PLAY, MA_OPEN, MA_RENAME, MA_URL, MA_DELETE, MA_BACK };

typedef struct {
    int kind;
    int idx;          /* station index, station count of a folder, or MA_* */
    char text[160];
} RRow;

void radio_load(const char *path);
void radio_save(void);
int radio_count(void);
Station *radio_at(int i);
int radio_add(const char *group, const char *name, const char *url); /* -1 when full */
void radio_set_name(int i, const char *name);
void radio_set_url(int i, const char *url);
void radio_remove(int i);
int radio_has_group(const char *group);
void radio_rename_group(const char *from, const char *to);
void radio_remove_group(const char *group);
void radio_unique_group(const char *base, char *out, int max);
int radio_import_m3u(const char *group, const char *text); /* stations added */

const char *radio_cwd(void);
void radio_enter(const char *group);
void radio_up(void);

void radio_rows_build(void);
int radio_row_count(void);
const RRow *radio_row(int i);
const char *radio_row_text(int i);
void radio_row_value(int i, char *buf, int max);

int radio_menu_open(int row);
int radio_in_menu(void);
void radio_menu_close(void);
int radio_menu_station(void);            /* station index or -1 */
const char *radio_menu_folder(void);     /* folder name or "" */
void radio_set_confirm(int on);
int radio_confirm(void);

int is_http_url(const char *s);
void radio_host_name(const char *url, char *out, int max);

#endif
