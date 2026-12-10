#ifndef VIBE_DISPLAY_STATE_H
#define VIBE_DISPLAY_STATE_H

/* screen state machine: active -> dimming -> off -> waking -> active */
enum { DS_ACTIVE, DS_DIMMING, DS_OFF, DS_WAKING };

void ds_init(double now);
/* call once per frame; returns 1 when the screen should be on.
 *   screen_on: the screen as it is now (changes made elsewhere are followed)
 *   input:     a button or touch arrived this frame
 *   timeout:   seconds of inactivity before sleeping, 0 = never
 *   hold:      keep the screen on this frame (e.g. a toast is showing) */
int ds_update(double now, int screen_on, int input, int playing, int foreground, int timeout, int hold);
int ds_state(void);

#endif
