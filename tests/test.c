#include "platform_headless.h"
#include "pixel/sh1106.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

#define EXPECT(p) do { if (!(p)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#p); return false; } } while(0)
static _Alignas(max_align_t) uint8_t arena[65536];
static Engine engine;
static Headless host;

static bool renderer(void) {
    struct { uint32_t low; Renderer r; uint32_t high; } guard={.low=12,.high=34};
    Renderer *r=&guard.r;
    px_clear(r);
    px_pixel(r,127,63,true); px_pixel(r,0,0,true); px_pixel(r,-1,-1,true);
    EXPECT(r->pixels[0]==1 && r->pixels[1023]==128 && !px_get(r,128,63));
    px_clip(r,-4,62,7,8);
    px_line(r,INT_MIN,63,INT_MAX,63);
    EXPECT(px_get(r,0,63) && px_get(r,2,63) && !px_get(r,3,63));
    px_rect(r,INT_MAX,INT_MAX,INT_MAX,INT_MAX);
    px_clear(r);
    static const uint8_t sprite[]={0x80,0x40};
    px_pixel(r,1,0,true);
    px_sprite(r,0,0,2,2,sprite,PX_TRANSPARENT);
    EXPECT(r->pixels[0]==1 && r->pixels[1]==3);
    px_sprite(r,0,0,2,2,sprite,PX_OPAQUE);
    EXPECT(r->pixels[1]==2);
    px_sprite(r,0,0,2,2,sprite,PX_XOR);
    EXPECT(!r->pixels[0] && !r->pixels[1]);
    px_text(r,0,0,"A");
    EXPECT(r->pixels[0]==30 && r->pixels[1]==5 && r->pixels[2]==30);
    uint32_t hash=UINT32_C(2166136261);
    for(unsigned i=0;i<PX_FRAME_BYTES;++i) hash=(hash^r->pixels[i])*UINT32_C(16777619);
    EXPECT(hash==UINT32_C(3388657346));
    EXPECT(px_measure("PIXEL-32")==31 && guard.low==12 && guard.high==34);
    return true;
}
typedef struct { unsigned writes,fail; size_t size[24]; uint8_t bytes[24][129]; } Transport;
static bool transport(void *arg,const uint8_t *data,size_t size) {
    Transport *t=arg;
    unsigned i=t->writes++;
    if (i>=24 || size>129) return false;
    t->size[i]=size; memcpy(t->bytes[i],data,size);
    return t->fail!=i+1;
}
static bool oled(void) {
    Transport t={0};
    Sh1106 d={0}; uint8_t frame[1024]={0};
    EXPECT(!sh1106_init(&d,transport,&t,5,99,false) && !t.writes);
    t.fail=1; EXPECT(!sh1106_init(&d,transport,&t,2,99,false));
    EXPECT(!sh1106_present(&d,frame) && t.writes==1);
    t=(Transport){0};
    EXPECT(sh1106_init(&d,transport,&t,2,99,false));
    EXPECT(t.writes==4 && t.bytes[0][1]==0xAE && t.bytes[3][1]==0xAF);
    EXPECT(sh1106_present(&d,frame) && t.writes==20);
    EXPECT(t.bytes[4][0]==0 && t.bytes[4][1]==0xB0 && t.bytes[4][2]==2);
    EXPECT(t.size[5]==129 && t.bytes[5][0]==0x40 && t.bytes[18][1]==0xB7);
    EXPECT(sh1106_present(&d,frame) && t.writes==20);
    frame[127]=0x55; t.fail=22;
    EXPECT(!sh1106_present(&d,frame));
    EXPECT(t.bytes[20][2]==1 && t.bytes[20][3]==0x18 &&
           t.size[21]==2 && t.bytes[21][1]==0x55);
    t=(Transport){0}; EXPECT(sh1106_present(&d,frame) && t.writes==2 && t.size[1]==129);
    EXPECT(sh1106_set_contrast(&d,48) && sh1106_set_orientation(&d,true) &&
           sh1106_set_orientation(&d,false) && t.writes==5);
    EXPECT(t.size[2]==3 && t.bytes[2][0]==0 && t.bytes[2][1]==0x81 && t.bytes[2][2]==48);
    EXPECT(t.size[3]==3 && t.bytes[3][1]==0xA0 && t.bytes[3][2]==0xC0);
    EXPECT(t.size[4]==3 && t.bytes[4][1]==0xA1 && t.bytes[4][2]==0xC8);
    return true;
}
static bool allocator(void) {
    Arena a;
    memset(arena,0xff,sizeof arena);
    px_arena_init(&a,arena,SIZE_MAX);
    EXPECT(!px_arena_alloc(&a,1,1));
    px_arena_init(&a,arena+1,200);
    uint8_t *p=px_arena_alloc(&a,36,32);
    EXPECT(p && (uintptr_t)p%32==0);
    for (unsigned i=0;i<36;++i) EXPECT(!p[i]);
    size_t peak=a.peak;
    EXPECT(!px_arena_alloc(&a,SIZE_MAX,32) && !px_arena_alloc(&a,1,3));
    EXPECT(!px_arena_alloc(&a,200,1));
    px_arena_reset(&a);
    EXPECT(!a.used && a.peak==peak && px_arena_alloc(&a,200,1));
    return true;
}
static bool input(void) {
    Calibration cal=px_cal_defaults();
    InputTracker in={0};
    RawInput raw={{2000,2048,2048,2048},0};
    cal.axis[PX_LX]=(AxisCal){700,2000,2500};
    EXPECT(px_cal_valid(&cal) && px_normalize(&raw,&cal,0).x==0);
    raw.axis[PX_LX]=2500; EXPECT(px_normalize(&raw,&cal,0).x>0.999f);
    raw.axis[PX_LX]=700; cal.invert=1; EXPECT(px_normalize(&raw,&cal,0).x>0.999f);
    cal.axis[0].min=1999; EXPECT(!px_cal_valid(&cal)); cal=px_cal_defaults();
    EXPECT(px_direction(px_vec(0.45f,0),DIR_RIGHT)==DIR_RIGHT);
    EXPECT(px_direction(px_vec(0.45f,0),DIR_NONE)==DIR_NONE);
    raw.buttons=1u<<PX_SELECT;
    px_input_sample(&in,raw,&cal,100);
    raw.buttons=0; px_input_sample(&in,raw,&cal,5000);
    raw.buttons=1u<<PX_SELECT; px_input_sample(&in,raw,&cal,9000);
    px_input_sample(&in,raw,&cal,28999); EXPECT(!px_input_take(&in).select.pressed);
    px_input_sample(&in,raw,&cal,29000); EXPECT(px_input_take(&in).select.pressed);
    EXPECT(!px_input_take(&in).select.pressed);
    px_input_sample(&in,raw,&cal,1529000); EXPECT(px_input_take(&in).select.long_pressed);
    px_input_sample(&in,raw,&cal,1550000); EXPECT(!px_input_take(&in).select.long_pressed);
    px_input_block(&in);
    px_input_sample(&in,raw,&cal,1600000); EXPECT(!px_input_take(&in).select.held);
    raw.buttons=0; raw.axis[PX_LX]=2048; px_input_sample(&in,raw,&cal,1610000);
    px_input_sample(&in,raw,&cal,1630000); EXPECT(!px_input_take(&in).select.released);
    raw.axis[PX_LX]=4095; px_input_sample(&in,raw,&cal,1635000);
    raw.axis[PX_LX]=2048; px_input_sample(&in,raw,&cal,1640000);
    Stick stick=px_input_take(&in).left;
    EXPECT(stick.dir==DIR_RIGHT && stick.edge && stick.repeat && stick.axis.x==0);
    stick=px_input_take(&in).left;
    EXPECT(stick.dir==DIR_NONE && !stick.edge && !stick.repeat);
    raw.axis[PX_LX]=0; px_input_sample(&in,raw,&cal,1645000);
    EXPECT(px_input_take(&in).left.edge);
    px_input_sample(&in,raw,&cal,1944999); EXPECT(!px_input_take(&in).left.repeat);
    px_input_sample(&in,raw,&cal,1945000);
    stick=px_input_take(&in).left;
    EXPECT(stick.dir==DIR_LEFT && !stick.edge && stick.repeat);
    px_input_sample(&in,raw,&cal,2065000);
    px_input_block(&in); EXPECT(!px_input_take(&in).left.repeat);
    px_input_sample(&in,raw,&cal,2070000); EXPECT(px_input_take(&in).left.dir==DIR_NONE);
    return true;
}
static bool persistence(void) {
    SaveData a,b; uint8_t encoded[PX_SAVE_BYTES];
    px_save_defaults(&a); a.calibrated=1; a.cal.invert=15;
    EXPECT(px_score(&a,1,40,false,123,2) && !px_score(&a,1,20,false,432,0));
    EXPECT(px_score(&a,14,60,true,456,1) && px_score(&a,14,56,true,457,1));
    EXPECT(!px_score(&a,31,20,false,432,0));
    px_save_encode(&a,encoded);
    EXPECT(px_save_decode(&b,encoded) && b.cal.invert==15 &&
        b.games[0].best==40 && b.games[0].seed==123 && b.games[13].best==56);
    encoded[4]++; EXPECT(!px_save_decode(&b,encoded)); encoded[4]--;
    encoded[300]++; EXPECT(!px_save_decode(&b,encoded));
    headless_init(&host);
    px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,arena,sizeof arena,8,33333,false);
    engine.dirty=true; host.fail_write=true;
    EXPECT(!px_engine_save(&engine) && engine.dirty && !host.writes);
    EXPECT(!px_engine_save(&engine) && host.messages==1);
    host.fail_write=false;
    EXPECT(px_engine_save(&engine) && !engine.dirty && host.writes==1);
    return true;
}
static void button(unsigned n,bool held) {
    host.input.buttons=held?(uint8_t)(1u<<n):0;
    headless_advance(&host,&engine,65000);
}
static void pulse(unsigned n) { button(n,true); button(n,false); }
static void flick(unsigned axis,uint16_t value) {
    host.input.axis[axis]=value;
    headless_advance(&host,&engine,42000);
    host.input.axis[axis]=2048;
    headless_advance(&host,&engine,42000);
}
static void down(void) { flick(PX_LY,4095); }
static void start_test_launcher(void) {
    headless_init(&host);
    px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,arena,sizeof arena,8,33333,false);
    engine.saves.calibrated=1;
    headless_advance(&host,&engine,700000);
}
static bool display_settings(void) {
    start_test_launcher();
    EXPECT(engine.scene==SC_LAUNCHER && host.display_changes==1 && host.contrast==128 && !host.flipped);
    pulse(PX_R3);
    EXPECT(engine.scene==SC_SETTINGS && engine.cursor==0);
    flick(PX_LX,0);
    EXPECT(engine.saves.contrast==112 && host.contrast==112 && host.display_changes==2 && !host.writes);
    down();
    flick(PX_LX,4095);
    EXPECT(engine.saves.flipped && host.flipped && host.display_changes==3 && !host.writes);
    pulse(PX_SELECT);
    EXPECT(engine.scene==SC_LAUNCHER && host.writes==1);
    px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,arena,sizeof arena,8,33333,false);
    EXPECT(engine.saves.contrast==112 && host.contrast==112 && engine.saves.flipped &&
           host.flipped && host.display_changes==4 && host.writes==1);
    return true;
}
static bool screensaver(void) {
    start_test_launcher();
    down();
    EXPECT(engine.scene==SC_LAUNCHER && engine.selected==1);
    headless_advance(&host,&engine,PX_SCREENSAVER_IDLE_US-100000);
    EXPECT(!engine.screensaver);
    host.input.axis[PX_RY]=4095;
    headless_advance(&host,&engine,PX_SCREENSAVER_IDLE_US+20000);
    EXPECT(!engine.screensaver);
    host.input.axis[PX_RY]=2080;
    headless_advance(&host,&engine,PX_SCREENSAVER_IDLE_US+20000);
    EXPECT(engine.screensaver && engine.selected==1 && !engine.active && !engine.arena.used);
    uint8_t first_frame[PX_FRAME_BYTES];
    memcpy(first_frame,host.frame,sizeof first_frame);
    unsigned lit=0;
    for (unsigned i=0;i<PX_FRAME_BYTES;++i) lit+=first_frame[i]!=0;
    EXPECT(lit>70);
    headless_advance(&host,&engine,1200000);
    EXPECT(engine.screensaver && memcmp(first_frame,host.frame,sizeof first_frame) && !host.writes);
    button(PX_START,true);
    headless_advance(&host,&engine,330000);
    EXPECT(!engine.screensaver && engine.scene==SC_LAUNCHER && engine.selected==1);
    button(PX_START,false);
    pulse(PX_START);
    EXPECT(engine.scene==SC_INFO);
    pulse(PX_R3);
    EXPECT(engine.scene==SC_HELP && engine.cursor==1);
    headless_advance(&host,&engine,PX_SCREENSAVER_IDLE_US+20000);
    EXPECT(engine.screensaver);
    host.input.axis[PX_LX]=4095;
    headless_advance(&host,&engine,350000);
    EXPECT(!engine.screensaver && engine.scene==SC_HELP && engine.cursor==1);
    host.input.axis[PX_LX]=2048;
    headless_advance(&host,&engine,40000);
    flick(PX_LX,4095);
    EXPECT(engine.scene==SC_HELP && engine.cursor==0);
    pulse(PX_SELECT);
    EXPECT(engine.scene==SC_INFO && engine.selected==1);

    EXPECT(px_engine_launch(&engine,px_registry[6],7,0));
    headless_advance(&host,&engine,PX_SCREENSAVER_IDLE_US+20000);
    EXPECT(!engine.screensaver && engine.scene==SC_GAME);
    pulse(PX_SELECT);
    EXPECT(engine.scene==SC_HELP && engine.cursor==0 && engine.active==px_registry[6]);
    uint32_t ticks=engine.game.ticks;
    flick(PX_LX,4095);
    headless_advance(&host,&engine,PX_SCREENSAVER_IDLE_US+20000);
    EXPECT(!engine.screensaver && engine.cursor==1 && engine.game.ticks==ticks);
    pulse(PX_SELECT);
    EXPECT(engine.scene==SC_GAME && engine.game.ticks>ticks && !host.writes && !engine.dropped_ticks);
    return true;
}
static bool cadence(void) {
    uint32_t frames[2],ticks[2];
    for(unsigned i=0;i<2;++i) {
        headless_init(&host);
        px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,
                       arena,sizeof arena,8,i?125000:33333,false);
        EXPECT(px_engine_launch(&engine,px_registry[6],12,0));
        headless_advance(&host,&engine,1100000);
        frames[i]=host.frames;
        ticks[i]=engine.game.ticks;
        EXPECT(engine.dropped_ticks==0 && host.writes==0);
    }
    EXPECT(ticks[0]==66 && ticks[0]==ticks[1] && frames[0]>frames[1]*2);
    return true;
}
static bool display_backpressure(void) {
    headless_init(&host);
    px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,
                   arena,sizeof arena,8,33333,false);
    EXPECT(px_engine_launch(&engine,px_registry[0],12,0));
    headless_advance(&host,&engine,4000);
    EXPECT(host.frames==1);
    host.display_busy=true;
    headless_advance(&host,&engine,300000);
    EXPECT(engine.game.ticks==18 && engine.dropped_ticks==0);
    EXPECT(host.frames==1 && !memcmp(engine.renderer.pixels,host.frame,PX_FRAME_BYTES));

    host.display_busy=false;
    headless_advance(&host,&engine,4000);
    EXPECT(host.frames==2 && engine.frame_time==304000);
    uint8_t playing[PX_FRAME_BYTES];
    memcpy(playing,host.frame,sizeof playing);
    host.display_busy=true;
    pulse(PX_START);
    EXPECT(engine.scene==SC_PAUSE && host.frames==2);
    EXPECT(!memcmp(engine.renderer.pixels,playing,sizeof playing));
    host.display_busy=false;
    headless_advance(&host,&engine,4000);
    EXPECT(host.frames==3 && memcmp(host.frame,playing,sizeof playing));
    return true;
}
static bool display_interruption(void) {
    start_test_launcher();
    EXPECT(px_engine_launch(&engine,px_registry[6],12,0));
    headless_advance(&host,&engine,120000);
    uint32_t ticks=engine.game.ticks;
    void *state=engine.state;
    unsigned frames=host.frames;
    uint8_t game_frame[PX_FRAME_BYTES];
    memcpy(game_frame,host.frame,sizeof game_frame);

    host.display_offline=true;
    button(PX_START,true);
    headless_advance(&host,&engine,3200000);
    EXPECT(engine.scene==SC_GAME && engine.display_paused && engine.game.ticks==ticks);
    EXPECT(engine.state==state && host.frames>frames);
    EXPECT(!memcmp(host.frame,game_frame,sizeof game_frame));

    host.display_offline=false;
    host.clock+=50000;
    px_engine_step(&engine);
    EXPECT(!engine.display_paused && engine.scene==SC_GAME);
    EXPECT(engine.game.ticks==ticks);
    headless_advance(&host,&engine,120000);
    EXPECT(engine.scene==SC_GAME && engine.state==state && engine.game.ticks>ticks);
    button(PX_START,false);

    host.fail_display=true;
    headless_advance(&host,&engine,150000);
    EXPECT(engine.scene==SC_GAME && engine.display_paused);
    ticks=engine.game.ticks;
    host.fail_display=false;
    headless_advance(&host,&engine,150000);
    EXPECT(engine.scene==SC_GAME && !engine.display_paused && engine.game.ticks>ticks);
    pulse(PX_START);
    EXPECT(engine.scene==SC_PAUSE);
    EXPECT(!engine.dropped_ticks && !host.writes);
    return true;
}
static bool smoke_controls(void) {
    headless_init(&host);
    host.input.buttons=1u<<PX_SELECT;
    px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,
                   arena,sizeof arena,8,33333,true);
    headless_advance(&host,&engine,700000);
    EXPECT(engine.scene==SC_DIAG && engine.cursor==0);
    button(PX_SELECT,false);
    for(unsigned i=0;i<PX_BUTTONS;++i) {
        int indicator=23+12*(int)i;
        button(i,true);
        EXPECT(engine.scene==SC_DIAG && px_get(&engine.renderer,indicator,51));
        button(i,false);
        EXPECT(engine.scene==SC_DIAG && !px_get(&engine.renderer,indicator,51));
    }
    host.input.axis[PX_LX]=4095;
    headless_advance(&host,&engine,65000);
    EXPECT(engine.scene==SC_DIAG && engine.cursor==1);
    host.input.axis[PX_LX]=2048;
    host.input.buttons=1u<<PX_SELECT;
    headless_advance(&host,&engine,1600000);
    EXPECT(engine.scene==SC_CALIBRATE);
    button(PX_SELECT,false);
    EXPECT(engine.scene==SC_CALIBRATE);
    return true;
}
static bool lifetime(void) {
    headless_init(&host);
    px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,arena,sizeof arena,8,33333,false);
    headless_advance(&host,&engine,1900000);
    EXPECT(engine.scene==SC_CALIBRATE && engine.cal_step==1);
    for(unsigned axis=0;axis<4;++axis) host.input.axis[axis]=400;
    headless_advance(&host,&engine,45000);
    for(unsigned axis=0;axis<4;++axis) host.input.axis[axis]=3650;
    headless_advance(&host,&engine,45000);
    button(PX_START,true); button(PX_START,false);
    EXPECT(engine.cal_step==2);
    for(unsigned axis=0;axis<4;++axis) host.input.axis[axis]=2048;
    headless_advance(&host,&engine,500000);
    EXPECT(engine.cal_step==3);
    button(PX_START,true); button(PX_START,false);
    EXPECT(engine.scene==SC_LAUNCHER && host.writes==1);
    button(PX_START,true); EXPECT(engine.scene==SC_INFO);
    headless_advance(&host,&engine,800000); EXPECT(engine.scene==SC_INFO);
    button(PX_START,false); button(PX_START,true); EXPECT(engine.scene==SC_GAME);
    button(PX_START,false); button(PX_START,true); EXPECT(engine.scene==SC_PAUSE);
    uint32_t paused=engine.game.ticks;
    headless_advance(&host,&engine,200000);
    EXPECT(engine.game.ticks==paused);
    button(PX_START,false); button(PX_START,true); EXPECT(engine.scene==SC_GAME);
    button(PX_START,false);
    uint32_t ticks=engine.total_ticks;
    host.clock+=800000; px_engine_step(&engine);
    EXPECT(engine.total_ticks==ticks+4 && engine.dropped_ticks>0);
    pulse(PX_SELECT); EXPECT(engine.scene==SC_HELP);
    pulse(PX_SELECT); EXPECT(engine.scene==SC_GAME);
    host.input.buttons=1u<<PX_SELECT;
    headless_advance(&host,&engine,1590000);
    EXPECT(engine.scene==SC_PAUSE);
    button(PX_SELECT,false);
    EXPECT(engine.scene==SC_PAUSE);
    px_engine_exit(&engine);
    EXPECT(engine.scene==SC_LAUNCHER && !engine.state && !engine.arena.used);
    unsigned writes=host.writes;
    EXPECT(px_score(&engine.saves,1,15,false,123,2));
    engine.dirty=true; EXPECT(px_engine_save(&engine) && host.writes==writes+1);
    pulse(PX_R3); EXPECT(engine.scene==SC_SETTINGS);
    for(unsigned i=0;i<9;++i) down();
    pulse(PX_START); EXPECT(engine.scene==SC_CONFIRM);
    pulse(PX_START); EXPECT(engine.scene==SC_SETTINGS && engine.saves.games[0].best==15);
    for(unsigned i=0;i<9;++i) down();
    pulse(PX_START); EXPECT(engine.scene==SC_CONFIRM);
    down(); pulse(PX_START); EXPECT(engine.scene==SC_SETTINGS && !engine.saves.games[0].best);
    EXPECT(host.writes==writes+2);
    px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,
                   arena,sizeof arena,8,33333,false);
    EXPECT(engine.saves.calibrated && engine.saves.cal.axis[0].min==400 && !engine.saves.games[0].best);
    return true;
}
static bool registry(void) {
    uint32_t ids=0;
    EXPECT(px_registry_count==PX_GAME_COUNT);
    headless_init(&host);
    px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,arena,sizeof arena,1,33333,false);
    for (size_t i=0;i<px_registry_count;++i) {
        const GameDef *g=px_registry[i];
        EXPECT(g->id==i+1 && !(ids&(1u<<g->id)));
        ids|=1u<<g->id;
        EXPECT(g->title && g->controls && g->state_size && g->state_size<sizeof arena);
        EXPECT(px_measure(g->title)<110 && g->rules && *g->rules);
        px_clear(&engine.renderer);
        EXPECT(px_wrap_text(&engine.renderer,2,20,124,12,g->rules)<=5);
        EXPECT(px_wrap_text(&engine.renderer,2,20,124,12,g->controls)<=5);
        if (!g->test || !g->test()) { fprintf(stderr,"Mechanic test failed: %s\n",g->title); return false; }
    }
    Rng random={179};
    for (unsigned i=0;i<120;++i) {
        const GameDef *g=px_registry[i%px_registry_count];
        EXPECT(px_engine_launch(&engine,g,i+1,0));
        Renderer *r=&engine.renderer;
        px_clear(r);
        g->render(&engine.game,engine.state,r);
        unsigned lit=0;
        for (unsigned j=0;j<PX_FRAME_BYTES;++j) lit+=r->pixels[j]!=0;
        EXPECT(lit>10 && engine.arena.used<=sizeof arena);
        pulse(PX_START); EXPECT(engine.scene==SC_PAUSE);
        uint32_t frozen=engine.game.ticks;
        headless_advance(&host,&engine,100000);
        EXPECT(engine.game.ticks==frozen);
        pulse(PX_START); EXPECT(engine.scene==SC_GAME);
        pulse(PX_START); EXPECT(engine.scene==SC_PAUSE);
        down(); pulse(PX_START); EXPECT(engine.scene==SC_CONFIRM);
        down(); pulse(PX_START);
        EXPECT(engine.scene==SC_GAME && engine.game.seed==i+1 && engine.game.ticks<10);
        for (unsigned j=0;j<1200 && !engine.game.done;++j) {
            if (j%7==0) {
                for(unsigned a=0;a<4;++a) host.input.axis[a]=(uint16_t)px_below(&random,4096);
                host.input.buttons=(uint8_t)px_below(&random,4);
            }
            host.clock+=16667; px_engine_step(&engine);
        }
        host.input=(RawInput){{2048,2048,2048,2048},0};
        headless_advance(&host,&engine,42000);
        if (engine.scene==SC_RESULT) pulse(PX_SELECT);
        else if (engine.scene==SC_GAME) {
            pulse(PX_START); EXPECT(engine.scene==SC_PAUSE);
            for(unsigned j=0;j<4;++j) down();
            pulse(PX_START); EXPECT(engine.scene==SC_CONFIRM);
            down(); pulse(PX_START);
        }
        EXPECT(!engine.arena.used && engine.scene==SC_LAUNCHER);
    }
    printf("Registry: %u games, 120 load/run/exit cycles, %u-byte arena peak\n",
           (unsigned)px_registry_count,(unsigned)engine.arena.peak);
    return true;
}
static bool sustained_gameplay(void) {
    static const uint8_t ids[]={24,20,21,28};
    static const uint16_t axis_values[]={0,2048,4095};
    enum { RUN_TICKS=5*60*60, STEP_US=16667, INPUT_PERIOD=24 };
    Rng random={2026};
    for (size_t i=0;i<sizeof ids/sizeof ids[0];++i) {
        const GameDef *game=px_registry[ids[i]-1];
        headless_init(&host);
        px_engine_init(&engine,&headless_ops,&host,px_registry,px_registry_count,
                       arena,sizeof arena,1,33333,false);
        EXPECT(px_engine_launch(&engine,game,1,0));
        size_t game_bytes=engine.arena.used;
        unsigned retries=0;
        for (unsigned tick=0;tick<RUN_TICKS;++tick) {
            if (engine.scene==SC_RESULT) {
                pulse(PX_START);
                EXPECT(engine.game.seed==1 && engine.game.ticks<10);
                ++retries;
            }
            EXPECT(engine.scene==SC_GAME);
            if (tick%INPUT_PERIOD==0) {
                for (unsigned a=0;a<PX_AXES;++a)
                    host.input.axis[a]=axis_values[px_below(&random,3)];
                host.input.buttons=(uint8_t)px_below(&random,4);
            } else if (tick%INPUT_PERIOD==4) host.input.buttons=0;
            uint32_t before=engine.game.ticks;
            host.clock+=STEP_US;
            px_engine_step(&engine);
            EXPECT(engine.active==game && engine.game.ticks>before);
            EXPECT(engine.arena.used==game_bytes && engine.arena.peak==game_bytes);
        }
        EXPECT(engine.dropped_ticks==0 && host.frames>=RUN_TICKS/2);
        printf("Sustained %.24s: %u updates, %u retries, %u bytes in arena\n",
               game->title,RUN_TICKS,retries,(unsigned)game_bytes);
        px_engine_exit(&engine);
        EXPECT(engine.scene==SC_LAUNCHER && !engine.arena.used);
    }
    return true;
}
int main(void) {
    if (!renderer() || !oled() || !allocator() || !input() ||
        !persistence() || !display_settings() || !screensaver() ||
        !cadence() || !display_backpressure() || !display_interruption() || !smoke_controls() ||
        !lifetime() || !registry() || !sustained_gameplay()) return 1;
    puts("PIXEL-32 headless tests passed");
    return 0;
}

