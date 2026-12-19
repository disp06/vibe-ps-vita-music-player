#ifndef VIBE_SLEEP_GUARD_H
#define VIBE_SLEEP_GUARD_H
/* Main thread only. A successful request alone cannot prove sleep. */
typedef struct {
    int attempts, active, resumed, grace;
    double deadline;
} SleepGuard;
static inline const char *sleep_result(const SleepGuard *s) {
    if (s->resumed) return "Resume seen";
    if (s->active) return "Checking";
    return s->attempts ? "Unconfirmed" : "No test yet";
}
static inline void sleep_sent(SleepGuard *s,double now) {
    s->attempts++;
    s->active=1;
    s->grace=0;
    s->deadline=now+8;
}
static inline int sleep_poll(SleepGuard *s,double now,int resumed,int input,int foreground) {
    if (!s->active) return 0;
    if (resumed && !s->grace) {
        s->resumed=1;
        s->grace=1;
        s->deadline=now+20;
    }
    if (input) s->active=0;
    if (!s->active || now<s->deadline) return 0;
    s->active=0;
    return foreground && s->attempts<2;
}
#endif
