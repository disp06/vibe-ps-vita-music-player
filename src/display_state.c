/* Display sleep policy as an explicit state machine (brief item 6).
 * Auto-sleep only happens while playing in the foreground. A wake debounce keeps
 * the screen from going off within WAKE_HOLD seconds of a wake, so it can't flicker. */
#include "display_state.h"

#define DIM_TIME 2.0    /* seconds of dimming before the screen goes off */
#define WAKE_TIME 0.3   /* seconds spent waking before the state is active again */
#define WAKE_HOLD 2.0   /* no automatic sleep this soon after a wake */

static int st = DS_ACTIVE;
static double t_st, t_input, t_wake = -10;

void ds_init(double now) {
    st = DS_ACTIVE;
    t_st = now;
    t_input = now;
    t_wake = -10;
}

int ds_state(void) { return st; }

int ds_update(double now, int screen_on, int input, int playing, int foreground, int timeout, int hold) {
    if (input) t_input = now;
    /* the screen was changed elsewhere (SELECT, the OS): follow it */
    if (!screen_on && st != DS_OFF && st != DS_WAKING) st = DS_OFF;
    if (screen_on && st == DS_OFF) {
        st = DS_ACTIVE;
        t_input = now;
    }

    switch (st) {
    case DS_OFF:
        if (input) {
            st = DS_WAKING;
            t_st = now;
            t_wake = now;
        }
        break;
    case DS_WAKING:
        if (now - t_st > WAKE_TIME) st = DS_ACTIVE;
        break;
    default: {
        int can_sleep = timeout > 0 && playing && foreground && !hold && now - t_wake > WAKE_HOLD;
        double idle = now - t_input;
        if (input || !can_sleep) st = DS_ACTIVE;
        else if (idle > timeout) st = DS_OFF;
        else if (idle > timeout - DIM_TIME) st = DS_DIMMING;
        else st = DS_ACTIVE;
        break;
    }
    }
    return st != DS_OFF;
}
