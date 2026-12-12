#include <assert.h>
static void self_test(void) {
    config_defaults();
    app_screen_off_keys(B_R, 0);
    assert(next_count == 1);
    cfg.soff_double = 1;
    app_screen_off_keys(B_L, 1);
    app_screen_off_keys(B_L, 1.5);
    assert(prev_count == 0);
    app_screen_off_keys(B_L, 1.7);
    assert(prev_count == 1);
    app_screen_off_keys(B_R, 2);
    app_screen_off_keys(B_L, 2.1);
    app_screen_off_keys(B_R, 2.2);
    assert(next_count == 1 && prev_count == 1);
    app_screen_off_keys(B_R, 2.3);
    assert(next_count == 2);
    cfg.soff_on = 0;
    app_screen_off_keys(B_R, 3);
    app_screen_off_keys(B_R, 3.2);
    assert(next_count == 2);
    cfg.soff_on = 1;
    cfg.soff_next = B_SQUARE;
    app_screen_off_keys(B_SQUARE, 4);
    app_screen_off_keys(B_SQUARE, 4.3);
    assert(next_count == 3);
    ui.page = PAGE_SETTINGS;
    ui.set_mode = SET_SOUND;
    ui.set_sel = 3;
    Input confirm = {.held=B_OK,.down=B_OK};
    app_input(&confirm);
    assert(ui.set_mode == SET_DSP);
    app_input(&confirm);
    assert(cfg.crossfeed);
    Input chord = {.held=B_L|B_R|B_SELECT,.down=B_L|B_R|B_SELECT};
    ui.t = 10;
    app_input(&chord);
    chord.down = 0;
    ui.t = 12.99;
    app_input(&chord);
    assert(!cfg.tape);
    ui.t = 13;
    app_input(&chord);
    assert(cfg.tape && ui.page == PAGE_PLAYING);
    assert(next_count == 3 && prev_count == 1);
    for (int rate=44100; rate<=48000; rate+=3900) {
        DspParams params = {0};
        int16_t pcm[128] = {16000};
        dsp_configure(&params, rate);
        dsp_process(pcm,64);
        assert(pcm[0] == 16000 && !pcm[1]);
        params.crossfeed = 1;
        dsp_configure(&params, rate);
        dsp_process(pcm,64);
        int n=(rate+2000)/4000;
        for(int i=0;i<n;i++) assert(!pcm[2*i+1]);
        assert(pcm[2*n+1] > pcm[2*n+3] && pcm[2*n+3]>0);
        dsp_reset();
        memset(pcm,0,sizeof pcm);
        dsp_process(pcm,64);
        for(int i=0;i<128;i++) assert(!pcm[i]);
    }
    Input release = {0};
    app_input(&release);
    config_defaults();
    assert(app_pocket_input(B_R,1,16)==0 && next_count==4);
    assert(app_pocket_input(B_L,1,17)==0 && prev_count==2);
    cfg.soff_next=B_SQUARE;
    cfg.soff_double=1;
    assert(app_pocket_input(B_R,1,18)==B_R && next_count==4);
    assert(!app_pocket_input(B_SQUARE,1,19));
    assert(!app_pocket_input(0,1,19.1) && next_count==4);
    assert(!app_pocket_input(B_SQUARE,1,19.2) && next_count==5);
    assert(app_pocket_input(B_SELECT,1,20)==B_SELECT);
    ui.page = PAGE_SETTINGS;
    ui.set_mode = SET_MAIN;
    ui.set_scroll = 0;
    ui.hits_on=1;
    ui.nhits=0;
    ui_list_area(0,80,960,420,60);
    Input tap = {.touch=1,.tx=100,.ty=410};
    for (int i=0;i<10;i++) {
        assert(!ui.engineering);
        ui.t=21+.25*i;
        app_input(&tap);
        app_input(&release);
    }
    assert(ui.engineering);
    tap.ty=ui.H-74;
    app_input(&tap);
    app_input(&tap);
    app_input(&release);
    assert(cfg.warmth);
    Input back = {.down=B_BACK};
    app_input(&back);
    assert(!ui.engineering);
    int previous_page = ui.page;
    cfg.soff_on = 0;
    ui.locked = 1; /* A stale lock must also clear. */
    app_screen_wake();
    assert(!ui.locked && ui.page == previous_page);
    cfg.soff_on = 1;
    app_screen_wake();
    assert(ui.locked && ui.page == previous_page);
    app_input(&back);
    assert(ui.locked);
    Input start={.down=B_START};
    app_input(&start);
    assert(!ui.locked);
    ui.page=PAGE_PLAYING;
    ui.nhits=0;
    ui_hit(0,0,350,350,ACT_VISUAL,0);
    tap.ty=120;
    for(int i=1;i<=6;i++){
        app_input(&tap);
        app_input(&release);
        assert(cfg.visual==i%6);
    }
    DspParams warm={.warmth=1};
    dsp_configure(&warm,48000);
    int16_t block[960];
    double second=0,mean=0;
    for (int pass=0;pass<40;pass++) {
        for(int i=0;i<480;i++){
            block[i*2]=16000*sin(2*M_PI*i/48);
            block[i*2+1]=0;
        }
        dsp_process(block,480);
    }
    for(int i=0;i<480;i++){
        second+=block[i*2]*cos(4*M_PI*i/48);
        mean+=block[i*2];
        assert(!block[i*2+1]);
    }
    assert(fabs(second/240)>100 && fabs(mean/480)<4);
    puts("PASS pocket routing, double press, shortcut, DSP menu, crossfeed, ten taps, both wake modes, lock, visual cycle, warmth harmonic and DC");
}
