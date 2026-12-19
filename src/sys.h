#ifndef VIBE_SYS_H
#define VIBE_SYS_H

/* UI: animated, IDLE: static UI, ECO: screen off/background, SAVE: opt-in power saving while playing with the screen off */
enum { PERF_UI = 0, PERF_IDLE = 1, PERF_ECO = 2, PERF_SAVE = 3 };

void sys_timer_sleep(void);
void sys_cancel_sleep(void);
const char *sys_sleep_result(void);
void sys_sleep_poll(int input);
int sys_init(void);
void sys_exit(void);
/* call every loop iteration; playing keeps the console out of standby,
 * always_on additionally holds the OLED awake */
void sys_tick(int playing, int input, int always_on);
int sys_quit_requested(void);
int sys_visible(void);        /* screen on and app in the foreground */
int sys_foreground(void);
void sys_screen(int on);
int sys_take_wake(void);
void sys_sample(int *model, int *revision, int *temp, float *cpu, float *heap);
int sys_screen_on(void);
void sys_perf(int level);
int sys_battery(void);
int sys_charging(void);
int sys_local_seconds(void);
void sys_clock(int *h, int *m);
int sys_enter_is_cross(void);
double sys_time(void);        /* seconds, monotonic */

#endif
