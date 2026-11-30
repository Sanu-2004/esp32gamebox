#include "pixel/engine.h"
#include "idle_logo.h"
#include "previews.h"
#include <stdio.h>
#include <string.h>

static const char *const categories[]={"ALL","CLASSIC","PUZZLE","ARCADE","ACTION","SIMULATION","ORIGINAL"};
static const char *const pause_items[]={"RESUME","RESTART","CONTROLS","SETTINGS","EXIT TO LAUNCHER"};
static const char *const settings_items[]={"BRIGHTNESS","ORIENTATION","DEADZONE","INVERT LX","INVERT LY",
    "INVERT RX","INVERT RY","CALIBRATE","HIGH SCORES","RESET SCORES","DIAGNOSTICS","ABOUT"};
enum { TICK_SCALE=1000000, MAX_CATCHUP=4, SAMPLE_US=5000 };

static void enter(Engine *e,Scene scene) {
    e->scene=scene;
    e->cursor=0;
    e->select_long=false;
    e->screensaver=false;
    e->display_paused=false;
    e->last_activity_us=e->last_us;
    px_input_block(&e->input);
}
static void update_screensaver(Engine *e,uint64_t now) {
    if (e->active ||
        (e->scene!=SC_LAUNCHER && e->scene!=SC_INFO && e->scene!=SC_HELP &&
         e->scene!=SC_SETTINGS && e->scene!=SC_SCORES)) return;
    bool active=e->input.raw.buttons!=0;
    for (unsigned i=0;i<2;++i)
        active|=e->input.stick[i].blocked || px_len2(e->input.axis[i])>0.35f*0.35f;
    if (active) {
        e->last_activity_us=now;
        if (e->screensaver) {
            e->screensaver=false;
            e->next_frame=0;
            px_input_block(&e->input);
        }
    } else if (!e->screensaver && now-e->last_activity_us>=PX_SCREENSAVER_IDLE_US) {
        e->screensaver=true;
        e->next_frame=0;
    }
}
static int roll(int i,int count) { return (i+count)%count; }
static bool fits_category(const Engine *e,int index) {
    return e->category==CAT_ALL || e->registry[index]->category==e->category;
}
static void choose_game(Engine *e,int step) {
    if (!e->registry_count) return;
    int index=e->selected;
    for (size_t i=0;i<e->registry_count;++i) {
        index=roll(index+step,(int)e->registry_count);
        if (fits_category(e,index)) { e->selected=(uint8_t)index; e->mode=0; return; }
    }
}
static void choose_category(Engine *e,int step) {
    for (unsigned n=0;n<CAT_COUNT;++n) {
        e->category=(uint8_t)roll(e->category+step,CAT_COUNT);
        if (e->registry_count && fits_category(e,e->selected)) return;
        uint8_t old=e->selected;
        choose_game(e,1);
        if (old!=e->selected || e->category==CAT_ALL) return;
    }
}
static void log_msg(Engine *e,const char *message) {
    if (e->ops->log) e->ops->log(e->platform,message);
}
static uint32_t frame_rate(uint64_t interval_us) {
    return interval_us?(uint32_t)(1000000u/interval_us):0;
}
static void metrics(Engine *e,const char *reason) {
    if (!e->ops->stats) return;
    PlatformStats s=e->ops->stats(e->platform);
    char message[224];
    snprintf(message,sizeof message,
             "%s game=%u arena=%u/%u heap=%u min=%u max_block=%u stack=%u draw_us=%lu io_us=%lu oled_fps=%lu dropped_ticks=%lu oled_errors=%lu",
             reason,e->active?e->active->id:0,(unsigned)e->arena.used,(unsigned)e->arena.peak,
             (unsigned)s.heap_free,(unsigned)s.heap_min,(unsigned)s.heap_largest,(unsigned)s.stack_min,
             (unsigned long)e->frame_us,(unsigned long)s.display_us,
             (unsigned long)frame_rate(s.display_frame_us),(unsigned long)e->dropped_ticks,
             (unsigned long)s.display_errors);
    log_msg(e,message);
}
static void teardown(Engine *e) {
    if (e->active) {
        metrics(e,"Teardown");
        if (e->active->destroy) e->active->destroy(&e->game,e->state);
    }
    e->active=NULL;
    e->state=NULL;
    e->game=(GameContext){0};
    px_arena_reset(&e->arena);
}
bool px_engine_save(Engine *e) {
    if (!e->dirty) return true;
    uint8_t blob[PX_SAVE_BYTES];
    px_save_encode(&e->saves,blob);
    bool ok=e->ops->save && e->ops->save(e->platform,blob,sizeof blob);
    if (!ok && !e->storage_warning) log_msg(e,"Settings or score could not be saved");
    e->storage_warning=e->dirty=!ok;
    return ok;
}
bool px_engine_launch(Engine *e,const GameDef *game,uint32_t seed,uint8_t mode) {
    teardown(e);
    e->error="GAME COULD NOT START";
    if (game && game->id && game->id<=PX_GAME_COUNT) {
        void *state=px_arena_alloc(&e->arena,game->state_size,game->state_align);
        e->game=(GameContext){.arena=&e->arena,.seed=seed,.rng={seed},.mode=mode,
                              .record=e->saves.games[game->id-1]};
        if (state) {
            e->active=game; e->state=state;
            if (game->init(&e->game,state)) {
                enter(e,SC_GAME);
                metrics(e,"Launch");
                return true;
            }
        } else e->error="GAME ARENA TOO SMALL";
    }
    teardown(e);
    enter(e,SC_ERROR);
    log_msg(e,e->error);
    return false;
}
void px_engine_exit(Engine *e) {
    teardown(e);
    px_engine_save(e);
    enter(e,SC_LAUNCHER);
}
void px_engine_init(Engine *e,const PlatformOps *ops,void *platform,
                    const GameDef *const *registry,size_t count,void *memory,size_t size,
                    uint32_t seed,uint32_t frame_period,bool smoke) {
    *e=(Engine){.ops=ops,.platform=platform,.rng={seed},.smoke=smoke,
                .registry=registry,.registry_count=count,
                .frame_period=frame_period?frame_period:33333};
    px_arena_init(&e->arena,memory,size);
    px_save_defaults(&e->saves);
    uint8_t blob[PX_SAVE_BYTES];
    StorageStatus status=ops->load?ops->load(platform,blob,sizeof blob):PX_IO_MISSING;
    if (status!=PX_IO_MISSING && (status!=PX_IO_OK || !px_save_decode(&e->saves,blob))) {
        e->storage_warning=true;
        log_msg(e,"Saved record unavailable or invalid. Using defaults.");
    }
    if (ops->display_settings)
        e->display_warning=!ops->display_settings(platform,e->saves.contrast,e->saves.flipped);
    e->last_us=ops->time_us(platform);
    e->splash_end=e->last_us+650000;
    px_input_sample(&e->input,ops->sample(platform),&e->saves.cal,e->last_us);
    enter(e,SC_SPLASH);
}
static void begin_cal(Engine *e,uint64_t now) {
    enter(e,SC_CALIBRATE);
    memset(e->cal_sum,0,sizeof e->cal_sum);
    e->cal_count=0;
    e->cal_step=0;
    e->cal_since=now;
    e->cal_error=false;
    e->candidate=e->saves.cal;
    for (unsigned i=0;i<PX_AXES;++i) {
        e->cal_low[i]=4095; e->cal_high[i]=0;
    }
}
static void calibration(Engine *e,const InputState *in,uint64_t now,bool confirm,bool back) {
    if (back) {
        if (e->return_scene==SC_LAUNCHER) {
            e->saves.calibrated=1; e->dirty=true; px_engine_save(e);
        }
        enter(e,e->return_scene);
        return;
    }
    RawInput raw=e->input.raw;
    switch (e->cal_step) {
    case 0:
        if (now-e->cal_since<450000) return;
        for (unsigned i=0;i<PX_AXES;++i) {
            e->cal_sum[i]+=raw.axis[i];
            if (raw.axis[i]<e->cal_low[i]) e->cal_low[i]=raw.axis[i];
            if (raw.axis[i]>e->cal_high[i]) e->cal_high[i]=raw.axis[i];
        }
        if (++e->cal_count>=40) {
            for (unsigned i=0;i<PX_AXES;++i)
                if ((int)e->cal_high[i]-e->cal_low[i]>130) {
                    begin_cal(e,now); e->cal_error=true; return;
                }
            for (unsigned i=0;i<PX_AXES;++i) {
                uint16_t c=(uint16_t)(e->cal_sum[i]/e->cal_count);
                e->candidate.axis[i]=(AxisCal){c,c,c};
            }
            e->cal_step=1;
            e->cal_error=false;
        }
        break;
    case 1:
        for (unsigned i=0;i<PX_AXES;++i) {
            AxisCal *a=&e->candidate.axis[i];
            if (raw.axis[i]<a->min) a->min=raw.axis[i];
            if (raw.axis[i]>a->max) a->max=raw.axis[i];
        }
        if (confirm) {
            e->cal_error=!px_cal_valid(&e->candidate);
            if (!e->cal_error) { e->cal_step=2; e->cal_since=now; }
        }
        break;
    case 2:
        for (unsigned i=0;i<PX_AXES;++i) {
            AxisCal a=e->candidate.axis[i];
            int delta=(int)raw.axis[i]-a.center;
            int span=delta<0?a.center-a.min:a.max-a.center;
            if (delta>70+span/16 || delta< -70-span/16) e->cal_since=now;
        }
        if (now-e->cal_since>=400000) e->cal_step=3;
        break;
    default:
        if (in->left.edge && in->left.dir==DIR_LEFT) begin_cal(e,now);
        else if (confirm) {
            e->saves.cal=e->candidate; e->saves.calibrated=1; e->dirty=true;
            px_engine_save(e);
            enter(e,e->return_scene);
        }
        break;
    }
}
static void request_confirm(Engine *e,ConfirmAction action,Scene from) {
    e->confirm=action;
    e->confirm_parent=from;
    enter(e,SC_CONFIRM);
}
static void result(Engine *e) {
    if ((!e->active->best_time || e->game.won) &&
        px_score(&e->saves,e->active->id,e->game.score,e->active->best_time,
                 e->game.seed,e->game.stages)) e->dirty=true;
    if (e->game.progress_changed) {
        e->saves.games[e->active->id-1].progress=e->game.record.progress;
        e->dirty=true;
    }
    px_engine_save(e);
    metrics(e,"Result");
    enter(e,SC_RESULT);
}
static void settings_change(Engine *e,int delta,bool confirm,uint64_t now) {
    int cursor=e->cursor;
    if (cursor<=2 || (cursor<=6 && confirm)) {
        if (!delta && !confirm) return;
        if (!delta) delta=1;
        if (cursor==0) {
            uint8_t brightness=(uint8_t)px_clamp(e->saves.contrast+delta*16,0,255);
            if (brightness==e->saves.contrast) return;
            e->saves.contrast=brightness;
        }
        if (cursor==1) e->saves.flipped^=1;
        if (cursor==2) e->saves.cal.deadzone=(uint8_t)px_clamp(e->saves.cal.deadzone+delta,5,45);
        if (cursor>=3) e->saves.cal.invert^=(uint8_t)(1u<<(cursor-3));
        if (cursor<=1 && e->ops->display_settings)
            e->display_warning=!e->ops->display_settings(e->platform,e->saves.contrast,e->saves.flipped);
        e->dirty=true;
    } else if (confirm) {
        switch (cursor) {
        case 7: e->return_scene=SC_SETTINGS; begin_cal(e,now); break;
        case 8: enter(e,SC_SCORES); break;
        case 9: request_confirm(e,CF_RESET,SC_SETTINGS); break;
        case 10: e->return_scene=SC_SETTINGS; enter(e,SC_DIAG); break;
        case 11: e->error="PIXEL-32 / BUILD 1"; e->return_scene=SC_SETTINGS; enter(e,SC_ERROR); break;
        default: break;
        }
    }
}
static bool hold_for_display(Engine *e) {
    bool visible=e->ops->display_visible?e->ops->display_visible(e->platform):!e->display_warning;
    bool paused=!visible;
    if (!paused && !e->display_paused) return false;
    if (paused!=e->display_paused) {
        if (paused) e->next_frame=0;
        log_msg(e,paused?"Round paused after display interruption":"Round resumed after display recovery");
        e->display_paused=paused;
    }
    /* Keep drawing the frozen game and discard any elapsed outage time. */
    e->accumulator=0;
    px_input_block(&e->input);
    return true;
}
static void tick(Engine *e,InputState in,uint64_t now) {
    ++e->total_ticks;
    if (e->screensaver) return;
    if (e->scene==SC_GAME && hold_for_display(e)) return;
    if (in.select.long_pressed) e->select_long=true;
    bool back=in.select.released && !e->select_long && in.select.held_ms<1500;
    if (in.select.released) e->select_long=false;
    bool confirm=in.start.pressed || in.left.click.pressed;
    int vertical=in.left.repeat ? px_dy[in.left.dir] : 0;
    int horizontal=in.left.repeat ? px_dx[in.left.dir] : 0;
    const GameDef *selected=e->registry_count?e->registry[e->selected]:NULL;
    switch (e->scene) {
    case SC_SPLASH:
        if (now<e->splash_end) break;
        if (e->smoke) { e->return_scene=SC_LAUNCHER; enter(e,SC_DIAG); }
        else if (!e->saves.calibrated) { e->return_scene=SC_LAUNCHER; begin_cal(e,now); }
        else enter(e,SC_LAUNCHER);
        break;
    case SC_CALIBRATE: calibration(e,&in,now,confirm,back); break;
    case SC_LAUNCHER:
        if (in.select.long_pressed || in.right.click.pressed) {
            e->settings_parent=SC_LAUNCHER; enter(e,SC_SETTINGS);
        } else if (horizontal || back) choose_category(e,horizontal?horizontal:1);
        else if (vertical) choose_game(e,vertical);
        else if (confirm && selected) enter(e,SC_INFO);
        break;
    case SC_INFO:
        if (back) enter(e,SC_LAUNCHER);
        else if (selected && in.right.click.pressed) {
            e->return_scene=SC_INFO;
            enter(e,SC_HELP);
            e->cursor=1;
        } else if (selected && horizontal && selected->mode_count)
            e->mode=(uint8_t)roll(e->mode+horizontal,selected->mode_count);
        else if (confirm) px_engine_launch(e,selected,px_random(&e->rng),e->mode);
        break;
    case SC_GAME:
        if (in.start.pressed || in.select.long_pressed) enter(e,SC_PAUSE);
        else if (back) { e->return_scene=SC_GAME; enter(e,SC_HELP); }
        else {
            in.start=(Button){0}; in.select=(Button){0};
            ++e->game.ticks;
            e->active->update(&e->game,e->state,&in);
            if (e->game.checkpoint_pending) {
                e->game.checkpoint_pending=false;
                if (px_score(&e->saves,e->active->id,0,false,e->game.seed,e->game.stages))
                    e->dirty=true;
                if (!e->game.done) px_engine_save(e);
            }
            if (e->game.done) result(e);
        }
        break;
    case SC_PAUSE:
        if (vertical) e->cursor=(uint8_t)roll(e->cursor+vertical,5);
        if (back) enter(e,SC_GAME);
        else if (confirm) {
            switch(e->cursor) {
            case 0: enter(e,SC_GAME); break;
            case 1: request_confirm(e,CF_RESTART,SC_PAUSE); break;
            case 2: e->return_scene=SC_PAUSE; enter(e,SC_HELP); break;
            case 3: e->settings_parent=SC_PAUSE; enter(e,SC_SETTINGS); break;
            default: request_confirm(e,CF_EXIT,SC_PAUSE); break;
            }
        }
        break;
    case SC_HELP:
        if (back || confirm) enter(e,e->return_scene);
        else if (in.left.edge) e->cursor^=1;
        break;
    case SC_SETTINGS:
        if (vertical) e->cursor=(uint8_t)roll(e->cursor+vertical,12);
        if (back) { px_engine_save(e); enter(e,e->settings_parent); }
        else settings_change(e,horizontal,confirm,now);
        break;
    case SC_CONFIRM:
        if (vertical || horizontal) e->cursor^=1;
        if (back || (confirm && !e->cursor)) enter(e,e->confirm_parent);
        else if (confirm) {
            switch (e->confirm) {
            case CF_RESTART: px_engine_launch(e,e->active,e->game.seed,e->game.mode); break;
            case CF_EXIT: px_engine_exit(e); break;
            case CF_RESET:
                memset(e->saves.games,0,sizeof e->saves.games);
                if (e->active) {
                    e->game.record=(ScoreEntry){0};
                    e->game.progress_changed=false;
                    e->game.checkpoint_pending=false;
                    e->game.stages=0;
                }
                e->dirty=true; px_engine_save(e); enter(e,SC_SETTINGS); break;
            }
        }
        break;
    case SC_RESULT:
        if (vertical || horizontal) e->cursor^=1;
        if (back || (confirm && e->cursor)) px_engine_exit(e);
        else if (confirm) px_engine_launch(e,e->active,e->game.seed,e->game.mode);
        break;
    case SC_DIAG:
        if (in.select.long_pressed) {
            if (e->return_scene==SC_LAUNCHER && !e->saves.calibrated) begin_cal(e,now);
            else enter(e,e->return_scene);
        } else if (horizontal) {
            e->cursor^=1;
            if (e->cursor) metrics(e,"Diagnostics");
        }
        break;
    case SC_SCORES:
        if (back || confirm) enter(e,SC_SETTINGS);
        else if (vertical && e->registry_count)
            e->cursor=(uint8_t)roll(e->cursor+vertical,(int)e->registry_count);
        break;
    case SC_ERROR:
        if (back || confirm) enter(e,e->return_scene==SC_SETTINGS && e->error &&
                                  e->error[0]=='P'?SC_SETTINGS:SC_LAUNCHER);
        break;
    }
}
static void heading(Renderer *r,const char *text) {
    px_text(r,2,1,text); px_hline(r,0,7,PX_WIDTH);
}
static void footer(Engine *e,const char *text) {
    Renderer *r=&e->renderer;
    px_hline(r,0,56,PX_WIDTH);
    px_text(r,2,58,text);
    if (e->storage_warning) px_text(r,124,58,"!");
}
static void menu_item(Renderer *r,int y,const char *text,bool chosen) {
    if (chosen) px_text(r,2,y,">");
    px_text(r,10,y,text);
}
static void score_line(Renderer *r,int y,uint32_t score,bool time) {
    px_text(r,2,y,time?"BEST (SEC)":"BEST");
    if (score) px_number(r,51,y,score); else px_text(r,51,y,"-");
}
static void preview(Renderer *r,const GameDef *game) {
    int x=92,y=23;
    px_rect(r,x,y,32,24);
    if (!game->id || game->id>PX_GAME_COUNT) return;
    const uint16_t *rows=previews[game->id-1];
    for (int row=0;row<8;++row)
        for (int col=0;col<13;++col)
            if (rows[row]&(1u<<col)) px_fill(r,x+3+2*col,y+4+2*row,2,2);
}
static void diagnostics(Engine *e) {
    Renderer *r=&e->renderer;
    PlatformStats s=e->ops->stats?e->ops->stats(e->platform):(PlatformStats){0};
    px_rect(r,0,0,128,64);
    if (!e->cursor) {
        px_line(r,1,1,18,51); px_line(r,126,1,109,51);
        px_text(r,23,3,"INPUT SMOKE");
        const char *const axes[]={"LX","LY","RX","RY"};
        for (unsigned i=0;i<4;++i) {
            int y=11+8*(int)i;
            Vec v=px_normalize(&e->input.raw,&e->saves.cal,i/2);
            int norm=(int)(100*(i%2?v.y:v.x));
            px_text(r,23,y,axes[i]); px_number(r,35,y,e->input.raw.axis[i]);
            if (norm<0) px_text(r,54,y,"-");
            px_number(r,58,y,(uint32_t)(norm<0?-norm:norm));
            px_rect(r,75,y,27,5);
            px_vline(r,88+norm*12/100,y,5);
        }
        px_text(r,23,45,"L3 R3 ST SE");
        for (unsigned i=0;i<PX_BUTTONS;++i)
            if (e->input.raw.buttons&(1u<<i)) px_hline(r,23+12*(int)i,51,7);
    } else {
        const char *const labels[]={"HEAP FREE/MIN","LARGEST/STACK","ARENA/PEAK",
            "DRAW/IO US","DROP/OLED ERR","FLASH KIB/FPS"};
        uint32_t fps=frame_rate(e->ops->stats?s.display_frame_us:e->frame_time);
        uint32_t values[6][2]={
            {(uint32_t)s.heap_free,(uint32_t)s.heap_min},
            {(uint32_t)s.heap_largest,(uint32_t)s.stack_min},
            {(uint32_t)e->arena.used,(uint32_t)e->arena.peak},
            {e->frame_us,s.display_us?s.display_us:e->display_us},{e->dropped_ticks,s.display_errors},
            {s.flash_bytes/1024u,fps}
        };
        for (int i=0;i<6;++i) {
            int y=3+8*i;
            px_text(r,3,y,labels[i]); px_number(r,64,y,values[i][0]);
            px_number(r,96,y,values[i][1]);
        }
    }
    px_text(r,4,57,"L/R PAGE  HOLD SEL BACK");
}
static void render(Engine *e) {
    Renderer *r=&e->renderer;
    const GameDef *selected=e->registry_count?e->registry[e->selected]:NULL;
    px_clear(r);
    if (e->screensaver) {
        px_idle_logo(r,e->last_us-e->last_activity_us-PX_SCREENSAVER_IDLE_US);
        return;
    }
    switch (e->scene) {
    case SC_SPLASH:
        px_rect(r,3,3,122,58); px_rect(r,6,6,116,52); px_text(r,48,26,"PIXEL-32"); break;
    case SC_CALIBRATE: {
        static const char *const steps[]={"Release both sticks.","Move both sticks to all extremes, then press START.",
            "Return both sticks to center.","Review ranges. LEFT retries."};
        heading(r,"STICK CALIBRATION");
        px_wrap_text(r,2,11,122,2,steps[e->cal_step]);
        if (e->cal_step==3) {
            for (unsigned i=0;i<PX_AXES;++i) {
                int x=2+31*(int)i;
                px_number(r,x,23,e->candidate.axis[i].min);
                px_number(r,x,31,e->candidate.axis[i].center);
                px_number(r,x,39,e->candidate.axis[i].max);
            }
        }
        if (e->cal_error) px_text(r,2,45,e->cal_step?"MOVE FARTHER":"KEEP STICKS STILL");
        else if (e->storage_warning) px_text(r,2,48,"STORAGE WARNING");
        footer(e,e->cal_step==3?"START SAVE  SEL CANCEL":"SEL SKIP/CANCEL"); break;
    }
    case SC_LAUNCHER:
        heading(r,"PIXEL-32");
        unsigned id=selected?selected->id:0;
        if (id<10) px_text(r,95,1,"0");
        px_number(r,id<10?99:95,1,id);
        px_text(r,104,1,"/"); px_number(r,108,1,PX_GAME_COUNT);
        px_text(r,3,11,categories[e->category]);
        if (e->storage_warning) px_text(r,3,17,"STORAGE WARNING");
        if (selected) {
            px_wrap_text(r,3,24,86,2,selected->title);
            px_text(r,3,44,categories[selected->category]);
            preview(r,selected);
        }
        footer(e,"START INFO  SEL CAT  R3 SET");
        break;
    case SC_INFO:
        if (!selected) break;
        heading(r,selected->title);
        px_wrap_text(r,2,10,124,2,selected->objective);
        px_wrap_text(r,2,25,124,3,selected->controls);
        if (selected->mode_count) {
            px_text(r,2,49,"L/R"); px_text(r,18,49,selected->modes[e->mode]);
            uint32_t best=e->saves.games[selected->id-1].best;
            if (best) { px_text(r,90,49,"BEST"); px_number(r,107,49,best); }
        } else score_line(r,49,e->saves.games[selected->id-1].best,selected->best_time);
        footer(e,"START PLAY R3 RULES SEL BACK");
        break;
    case SC_GAME:
        e->active->render(&e->game,e->state,r); break;
    case SC_PAUSE:
        heading(r,"PAUSED");
        for (unsigned i=0;i<5;++i) menu_item(r,12+8*(int)i,pause_items[i],e->cursor==i);
        footer(e,"START OK  SEL RESUME"); break;
    case SC_HELP: {
        const GameDef *game=e->active?e->active:selected;
        if (!game) break;
        heading(r,game->title);
        px_text(r,114,1,e->cursor?"2/2":"1/2");
        px_text(r,2,11,e->cursor?"RULES":"CONTROLS");
        px_wrap_text(r,2,20,124,5,e->cursor?game->rules:game->controls);
        footer(e,"LS PAGE  START/SEL BACK"); break;
    }
    case SC_SETTINGS: {
        heading(r,"SETTINGS");
        int first=e->cursor>=5?e->cursor-4:0;
        for (int i=first;i<first+5;++i) {
            int y=11+9*(i-first);
            menu_item(r,y,settings_items[i],e->cursor==i);
            if (i==0) {
                unsigned percent=(100u*e->saves.contrast+127u)/255u;
                px_rect(r,57,y,34,5);
                px_fill(r,58,y+1,(32*e->saves.contrast+127)/255,3);
                px_number(r,97,y,percent);
                px_text(r,97+4*(percent==100?3:percent>=10?2:1),y,"%");
            }
            if (i==1) px_text(r,92,y,e->saves.flipped?"180 DEG":"0 DEG");
            if (i==2) px_number(r,92,y,e->saves.cal.deadzone);
            if (i>=3 && i<=6) px_text(r,92,y,(e->saves.cal.invert&(1u<<(i-3)))?"ON":"OFF");
        }
        footer(e,"L/R ADJUST START OK SEL BACK"); break;
    }
    case SC_CONFIRM:
        heading(r,e->confirm==CF_RESET?"RESET ALL SCORES?":e->confirm==CF_EXIT?"EXIT THIS RUN?":"RESTART THIS RUN?");
        menu_item(r,23,"CANCEL",e->cursor==0); menu_item(r,36,"CONFIRM",e->cursor==1);
        footer(e,"START OK  SEL BACK"); break;
    case SC_RESULT:
        heading(r,e->game.won?"VICTORY":"GAME OVER");
        px_text(r,2,13,e->active->best_time?"TIME (SEC)":"SCORE"); px_number(r,51,13,e->game.score);
        score_line(r,21,e->saves.games[e->active->id-1].best,e->active->best_time);
        menu_item(r,34,"RETRY",e->cursor==0); menu_item(r,44,"EXIT TO LAUNCHER",e->cursor==1);
        footer(e,"START OK  SEL EXIT"); break;
    case SC_DIAG: diagnostics(e); break;
    case SC_SCORES:
        heading(r,"HIGH SCORES");
        if (e->registry_count) {
            const GameDef *g=e->registry[e->cursor];
            ScoreEntry s=e->saves.games[g->id-1];
            px_text(r,2,12,g->title);
            score_line(r,23,s.best,g->best_time);
            px_text(r,2,34,"STAGES"); px_number(r,51,34,s.stages);
            if (s.seed) { px_text(r,2,45,"BEST SEED"); px_number(r,51,45,s.seed); }
        }
        footer(e,"UP/DOWN BROWSE  SEL BACK"); break;
    case SC_ERROR:
        heading(r,"PIXEL-32"); px_wrap_text(r,2,17,124,4,e->error);
        footer(e,"START/SEL BACK"); break;
    }
}
void px_engine_step(Engine *e) {
    uint64_t now=e->ops->time_us(e->platform);
    uint64_t elapsed=now>=e->last_us?now-e->last_us:0;
    e->last_us=now;
    if (now>=e->next_input) {
        px_input_sample(&e->input,e->ops->sample(e->platform),&e->saves.cal,now);
        update_screensaver(e,now);
        e->next_input=now+SAMPLE_US;
    }
    if (elapsed>250000) {
        e->dropped_ticks+=(uint32_t)((elapsed-250000)/16667);
        elapsed=250000;
    }
    e->accumulator+=(uint32_t)elapsed*60;
    int updated=0;
    while (e->accumulator>=TICK_SCALE && updated<MAX_CATCHUP) {
        e->accumulator-=TICK_SCALE;
        tick(e,px_input_take(&e->input),now);
        ++updated;
    }
    if (e->accumulator>=TICK_SCALE) {
        e->dropped_ticks+=e->accumulator/TICK_SCALE;
        e->accumulator%=TICK_SCALE;
    }
    if (now>=e->next_frame && (!e->ops->ready_to_render || e->ops->ready_to_render(e->platform))) {
        e->frame_time=e->frame_count?now-e->last_frame_at:0;
        e->last_frame_at=now;
        ++e->frame_count;
        e->next_frame=now+e->frame_period;
        render(e);
        uint64_t before=e->ops->time_us(e->platform);
        e->frame_us=(uint32_t)(before-now);
        e->display_warning=!e->ops->present(e->platform,e->renderer.pixels);
        if (e->display_warning) ++e->display_errors;
        e->display_us=(uint32_t)(e->ops->time_us(e->platform)-before);
    }
}

