/* Console integration: background audio, standby, display, clocks.
 * The background-playback recipe (SFO ATTRIBUTE 0x88008 + BGM port + answering
 * the shell's close event) follows ABSvita by DarthTigerson (MIT). */
#include "sys.h"
#include "sleep_guard.h"
static SleepGuard guard;
static int resumed, manual;
static double send_after;
#include "config.h"
#include <psp2/kernel/sysmem.h>
#include <psp2/avconfig.h>
#include <psp2/registrymgr.h>
#include <psp2/vshbridge.h>
#include <malloc.h>
#include <psp2/appmgr.h>
#include <psp2/apputil.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <psp2/rtc.h>
#include <psp2/system_param.h>
#include <string.h>

#define IDLE_SUSPEND_S (10 * 60)

static int g_cross = 1, g_screen = 1, g_fg = 1;
static int restore_level, pocket, wake, power_cb = -1;
static void restore_light(void) {
    if (restore_level && sceAVConfigSetDisplayBrightness(restore_level) >= 0)
        restore_level = 0;
}
static int power_event(int id, int count, int flags, void *arg) {
    if (flags & SCE_POWER_CB_SYSTEM_RESUME) resumed=1;
    if (flags & (SCE_POWER_CB_BUTTON_PS_PRESS | SCE_POWER_CB_BUTTON_POWER_PRESS)) manual=1;
    if (!g_screen && (flags & (SCE_POWER_CB_BUTTON_PS_PRESS |
        SCE_POWER_CB_BUTTON_POWER_PRESS | SCE_POWER_CB_SYSTEM_RESUME |
        SCE_POWER_CB_APP_RESUME))) wake = 1;
    return 0;
}
int sys_take_wake(void) {
    sceKernelCheckCallback();
    if (!g_fg || !wake) return 0;
    wake = 0;
    return !g_screen;
}
static volatile int g_quit, g_awake, g_hold_oled;
static volatile unsigned g_last_active;
static int g_perf = -1;

static unsigned now_s(void) { return (unsigned)(sceKernelGetProcessTimeWide() / 1000000); }
double sys_time(void) { return sceKernelGetProcessTimeWide() / 1e6; }

static void request_sleep(void) {
    g_awake=g_hold_oled=0;
    g_last_active=now_s();
    restore_light();
    sleep_sent(&guard,sys_time());
    scePowerRequestSuspend();
}
void sys_timer_sleep(void) {
    guard=(SleepGuard){0};
    resumed=manual=0;
    /* Allow the decoder to process CMD_STOP and drain audio output. */
    send_after=sys_time()+.3;
}
void sys_cancel_sleep(void) { guard.active=0; send_after=0; }
const char *sys_sleep_result(void) { return sleep_result(&guard); }
void sys_sleep_poll(int input) {
    if (send_after && sys_time()>=send_after) {
        send_after=0;
        request_sleep();
        resumed=manual=0;
        return;
    }
    if (sleep_poll(&guard,sys_time(),resumed,input || manual,g_fg && !g_quit))
        request_sleep();
    resumed=manual=0;
}
/* own thread: the frame loop sleeps while the display is off */
static int tick_thread(SceSize a, void *b) {
    for (;;) {
        if (g_hold_oled) sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_OLED_DIMMING);
        if (g_awake) sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
        else if (!g_hold_oled && now_s() - g_last_active > IDLE_SUSPEND_S) {
            /* SFO disables system suspend, so standby when idle ourselves */
            g_last_active = now_s();
            scePowerRequestSuspend();
        }
        sceKernelDelayThread(1000 * 1000);
    }
    return 0;
}

int sys_init(void) {
    SceAppUtilInitParam ip;
    SceAppUtilBootParam bp;
    memset(&ip, 0, sizeof ip);
    memset(&bp, 0, sizeof bp);
    sceAppUtilInit(&ip, &bp);
    int v = 0;
    if (sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_ENTER_BUTTON, &v) == 0)
        g_cross = v == SCE_SYSTEM_PARAM_ENTER_BUTTON_CROSS;
    sceAppMgrAcquireBgmPort();
    power_cb = sceKernelCreateCallback("vibeWake", 0, power_event, NULL);
    if (power_cb >= 0) scePowerRegisterCallback(power_cb);
    g_last_active = now_s();
    SceUID th = sceKernelCreateThread("vibe_power", tick_thread, 0x10000100, 0x2000, 0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    sys_perf(PERF_UI);
    return 0;
}

void sys_exit(void) {
    restore_light();
    if (power_cb >= 0) {
        scePowerUnregisterCallback(power_cb);
        sceKernelDeleteCallback(power_cb);
    }
    sceAppMgrReleaseBgmPort();
    sceAppUtilShutdown();
}

typedef struct { int event; SceUID app_id; char param[56]; } AppMgrEvent;
int sceAppMgrReceiveEventNum(int *num);
int sceAppMgrReceiveEvent(AppMgrEvent *ev);

static void on_event(int e) {
    if (e == 0x20000001) g_quit = 1;               /* closed from LiveArea */
    if (e == 0x10000002) {
        restore_light();
        g_fg = 0;
    }
    if (e == 0x10000001 || e == 0x10000003) {
        if (!g_screen && (!g_fg || e == 0x10000003)) wake = 1;
        g_fg = 1;
    }
}

static void poll_events(void) {
    int n = 0;
    if (sceAppMgrReceiveEventNum(&n) == 0)
        while (n-- > 0) {
            AppMgrEvent ev;
            if (sceAppMgrReceiveEvent(&ev) < 0) break;
            on_event(ev.event);
        }
    SceAppMgrAppState st;
    memset(&st, 0, sizeof st);
    if (_sceAppMgrGetAppState(&st, sizeof st, 0x03570011) < 0) return;
    while (st.systemEventNum-- > 0) {
        SceAppMgrSystemEvent ev;
        if (sceAppMgrReceiveSystemEvent(&ev) < 0) break;
        on_event(ev.systemEvent);
    }
}

void sys_tick(int playing, int input, int always_on) {
    if (guard.active || send_after) playing=always_on=0;
    g_awake = playing;
    g_hold_oled = g_fg && ((always_on && g_screen) || (pocket && playing));
    if (playing || input || always_on) g_last_active = now_s();
    static SceUInt64 next;
    SceUInt64 t = sceKernelGetProcessTimeWide();
    if (t < next) return;
    next = t + 100 * 1000;
    poll_events();
}

int sys_quit_requested(void) { return g_quit; }
int sys_visible(void) { return g_screen && g_fg; }
int sys_foreground(void) { return g_fg; }
int sys_screen_on(void) { return g_screen; }

void sys_screen(int on) {
    if (on == g_screen) return;
    g_screen = on;
    if (on) {
        restore_light();
        if (!pocket) scePowerRequestDisplayOn();
        pocket = 0;
        return;
    }
    pocket = cfg.soff_on;
    if (!pocket) { scePowerRequestDisplayOff(); return; }
    /* Leave controller sampling active. Only change the backlight if we
       know its previous level. main_vita also submits a black frame. */
    int level = 0;
    if (g_fg && !restore_level &&
        sceRegMgrGetKeyInt("/CONFIG/DISPLAY/", "brightness", &level) >= 0 &&
        level >= 21 && level <= 65536 && sceAVConfigSetDisplayBrightness(0) >= 0)
        restore_level = level;
}

/* PERF_UI: animated UI on screen. PERF_IDLE: static UI. PERF_ECO: screen off /
 * background, only the decoder runs. */
void sys_perf(int level) {
    if (level == g_perf) return;
    g_perf = level;
    switch (level) {
    case PERF_UI:
        scePowerSetArmClockFrequency(333);
        scePowerSetBusClockFrequency(166);
        scePowerSetGpuClockFrequency(111);
        scePowerSetGpuXbarClockFrequency(111);
        break;
    case PERF_IDLE:
        scePowerSetArmClockFrequency(222);
        scePowerSetBusClockFrequency(166);
        scePowerSetGpuClockFrequency(83);
        scePowerSetGpuXbarClockFrequency(83);
        break;
    case PERF_SAVE:
        scePowerSetArmClockFrequency(222);
        scePowerSetBusClockFrequency(166);
        scePowerSetGpuClockFrequency(83);
        scePowerSetGpuXbarClockFrequency(83);
        break;
    default:
        /* 166 MHz leaves ~4x headroom for FLAC/Vorbis decode on SD2Vita */
        scePowerSetArmClockFrequency(166);
        scePowerSetBusClockFrequency(111);
        scePowerSetGpuClockFrequency(41);
        scePowerSetGpuXbarClockFrequency(83);
        break;
    }
}

int sys_battery(void) { int p = scePowerGetBatteryLifePercent(); return p < 0 ? 100 : p; }
int sys_charging(void) { return scePowerIsBatteryCharging() > 0; }
int sys_enter_is_cross(void) { return g_cross; }

int sys_local_seconds(void) {
    SceDateTime t = {0};
    sceRtcGetCurrentClockLocalTime(&t);
    return 3600*t.hour + 60*t.minute + t.second;
}

void sys_clock(int *h, int *m) {
    SceDateTime t;
    sceRtcGetCurrentClockLocalTime(&t);
    *h = t.hour;
    *m = t.minute;
}

void sys_sample(int *model, int *revision, int *temp, float *cpu, float *heap) {
    static SceKernelSystemInfo prev;
    static SceUInt64 last;
    SceKernelSystemInfo cur = {.size = sizeof cur};
    SceUInt64 now = sceKernelGetProcessTimeWide();
    *cpu = -1;
    if (sceKernelGetSystemInfo(&cur) >= 0) {
        if (last && now > last && now-last < 2000000) {
            double idle = 0;
            int n = 0;
            for (int i=0; i<4; i++) {
                if (!(cur.activeCpuMask & prev.activeCpuMask & (1u<<i))) continue;
                if (cur.cpuInfo[i].idleClock < prev.cpuInfo[i].idleClock) continue;
                idle += cur.cpuInfo[i].idleClock - prev.cpuInfo[i].idleClock;
                n++;
            }
            if (n) {
                double load = 1.0 - idle / ((now-last)*n);
                if (load >= -.02) *cpu = load > 0 ? load : 0;
            }
        }
        last = now;
        prev = cur;
    }
    *heap = mallinfo().uordblks / 1048576.f;
    *temp = scePowerGetBatteryTemp();
    *model = sceKernelGetModel();
#ifdef VIBE_NO_PSCODE
    *revision = -1;
#else
    ScePsCode code = {0};
    *revision = _vshSblAimgrGetPscode(&code) < 0 ? -1 : code.product_sub_code;
#endif
}
