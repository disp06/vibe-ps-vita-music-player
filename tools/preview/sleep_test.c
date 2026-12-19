#include "../../src/sleep_guard.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    SleepGuard g={0};
    sleep_sent(&g,0);
    assert(!sleep_poll(&g,7,0,0,1));
    assert(sleep_poll(&g,8,0,0,1));
    sleep_sent(&g,8);
    assert(!sleep_poll(&g,17,0,0,1) && !g.active && !g.resumed);
    g=(SleepGuard){0};
    sleep_sent(&g,0);
    assert(!sleep_poll(&g,500,1,0,1) && g.resumed);
    assert(!sleep_poll(&g,519,0,0,1));
    assert(sleep_poll(&g,520,0,0,1));
    sleep_sent(&g,520);
    assert(!sleep_poll(&g,600,1,0,1));
    assert(!sleep_poll(&g,621,0,0,1) && !g.active);
    for(int manual=0;manual<=1;manual++){
        g=(SleepGuard){0};
        sleep_sent(&g,0);
        assert(!sleep_poll(&g,60,1,manual,1));
        assert(!sleep_poll(&g,80,0,0,manual) && !g.active);
    }
    puts("PASS timeout, unattended wake, retry limit, manual wake and background");
}
