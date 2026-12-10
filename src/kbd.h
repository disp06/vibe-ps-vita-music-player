#ifndef VIBE_KBD_H
#define VIBE_KBD_H
#include "app.h"

enum { KB_NONE, KB_ADD_NAME, KB_ADD_URL, KB_EDIT_NAME, KB_EDIT_URL, KB_M3U_URL, KB_RENAME_FOLDER };
enum { KB_RES_NONE, KB_RES_DONE, KB_RES_CANCEL };

void kb_open(int purpose, const char *title, const char *initial, int maxlen);
void kb_close(void);
int kb_active(void);
int kb_purpose(void);
const char *kb_text(void);
int kb_input(const Input *in);  /* KB_RES_* */
void kb_draw(void);

#endif
