#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "pixel/engine.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    SDL_GameController *pad;
    uint32_t pixels[PX_WIDTH*PX_HEIGHT];
    RawInput raw;
    Uint8 lit;
    bool focused, rearm, flipped, verify;
    const char *snapshot_dir, *record_path;
    unsigned snapshot_index;
    uint64_t verify_clock;
} Desktop;

static uint64_t time_us(void *arg) {
    const Desktop *d=arg;
    return d->verify?d->verify_clock:SDL_GetTicks64()*1000;
}
static RawInput sample(void *arg) { return ((Desktop *)arg)->raw; }
static bool present(void *arg,const uint8_t *pixels) {
    Desktop *d=arg;
    for (int y=0;y<PX_HEIGHT;++y)
        for (int x=0;x<PX_WIDTH;++x) {
            bool on=(pixels[x+PX_WIDTH*(y>>3)]>>(y&7))&1;
            d->pixels[x+PX_WIDTH*y]=on?UINT32_C(0xFFFFFFFF):UINT32_C(0xFF000000);
        }
    if (SDL_UpdateTexture(d->texture,NULL,d->pixels,PX_WIDTH*(int)sizeof(uint32_t))<0 ||
        SDL_RenderClear(d->renderer)<0 ||
        SDL_RenderCopyEx(d->renderer,d->texture,NULL,NULL,d->flipped?180:0,NULL,SDL_FLIP_NONE)<0) return false;
    if (d->verify) {
        uint32_t actual[PX_WIDTH*PX_HEIGHT];
        if (SDL_RenderReadPixels(d->renderer,NULL,SDL_PIXELFORMAT_ARGB8888,actual,
                                 PX_WIDTH*(int)sizeof(uint32_t))<0) return false;
        for (size_t i=0;i<PX_WIDTH*PX_HEIGHT;++i) {
            size_t source=d->flipped?PX_WIDTH*PX_HEIGHT-1-i:i;
            uint32_t expected=UINT32_C(0xFF000000);
            if (d->pixels[source]&1u) expected|=UINT32_C(0x010101)*d->lit;
            if (actual[i]!=expected) return false;
        }
        if (d->snapshot_dir) {
            char path[512];
            int len=snprintf(path,sizeof path,"%s/%02u.bmp",d->snapshot_dir,d->snapshot_index);
            if (len<0 || (size_t)len>=sizeof path) return false;
            SDL_Surface *screen=SDL_CreateRGBSurfaceWithFormatFrom(actual,PX_WIDTH,PX_HEIGHT,32,
                PX_WIDTH*(int)sizeof(uint32_t),SDL_PIXELFORMAT_ARGB8888);
            if (!screen) return false;
            int result=SDL_SaveBMP(screen,path);
            SDL_FreeSurface(screen);
            if (result<0) return false;
        }
        ++d->snapshot_index;
    }
    SDL_RenderPresent(d->renderer);
    return true;
}
static bool display(void *arg,uint8_t contrast,bool flipped) {
    Desktop *d=arg;
    d->flipped=flipped;
    d->lit=(Uint8)(64+(191u*contrast+127u)/255u);
    return !d->texture || SDL_SetTextureColorMod(d->texture,d->lit,d->lit,d->lit)==0;
}
static StorageStatus load(void *arg,void *data,size_t size) {
    const Desktop *d=arg;
    FILE *f=fopen(d->record_path,"rb");
    if (!f) return errno==ENOENT?PX_IO_MISSING:PX_IO_ERROR;
    size_t count=fread(data,1,size,f);
    int extra=fgetc(f);
    bool failed=ferror(f);
    fclose(f);
    return failed?PX_IO_ERROR:count!=size || extra!=EOF?PX_IO_INVALID:PX_IO_OK;
}
/* The save record and its temporary file are both in the working directory. */
#ifdef _WIN32
enum { TEMP_PATH_SIZE=MAX_PATH };
#else
enum { TEMP_PATH_SIZE=sizeof "pixel32.XXXXXX" };
#endif
static FILE *open_temp(char path[TEMP_PATH_SIZE]) {
#ifdef _WIN32
    if (!GetTempFileNameA(".","pxs",0,path)) return NULL;
    FILE *file=fopen(path,"wb");
#else
    memcpy(path,"pixel32.XXXXXX",TEMP_PATH_SIZE);
    int fd=mkstemp(path);
    if (fd<0) return NULL;
    FILE *file=fdopen(fd,"wb");
    if (!file) close(fd);
#endif
    if (!file) remove(path);
    return file;
}
static bool save(void *arg,const void *data,size_t size) {
    const Desktop *d=arg;
    char path[TEMP_PATH_SIZE];
    FILE *f=open_temp(path);
    if (!f) return false;
    bool ok=fwrite(data,1,size,f)==size;
    ok=(fclose(f)==0) && ok;
#ifdef _WIN32
    if (ok) ok=MoveFileExA(path,d->record_path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
    if (ok) ok=rename(path,d->record_path)==0;
#endif
    if (!ok) remove(path);
    return ok;
}
static void log_msg(void *unused,const char *text) { (void)unused; fprintf(stderr,"%s\n",text); }
static const PlatformOps ops={time_us,sample,present,display,load,save,log_msg,NULL,NULL,NULL};

static void controls(Desktop *d,const Calibration *cal,const Uint8 *keys) {
    const SDL_Scancode neg[]={SDL_SCANCODE_A,SDL_SCANCODE_W,SDL_SCANCODE_LEFT,SDL_SCANCODE_UP};
    const SDL_Scancode pos[]={SDL_SCANCODE_D,SDL_SCANCODE_S,SDL_SCANCODE_RIGHT,SDL_SCANCODE_DOWN};
    const SDL_Scancode btn[]={SDL_SCANCODE_Q,SDL_SCANCODE_E,SDL_SCANCODE_RETURN,SDL_SCANCODE_BACKSPACE};
    const SDL_GameControllerButton padbtn[]={SDL_CONTROLLER_BUTTON_LEFTSTICK,
        SDL_CONTROLLER_BUTTON_RIGHTSTICK,SDL_CONTROLLER_BUTTON_START,SDL_CONTROLLER_BUTTON_BACK};
    d->raw.buttons=0;
    for (unsigned i=0;i<PX_AXES;++i) {
        if (!d->focused) {
            d->raw.axis[i]=cal->axis[i].center;
            continue;
        }
        int state=keys[pos[i]]-keys[neg[i]];
        d->raw.axis[i]=state>0?4095:state<0?0:2048;
        if (!state && d->pad) {
            int v=SDL_GameControllerGetAxis(d->pad,(SDL_GameControllerAxis)i);
            d->raw.axis[i]=(uint16_t)((v+32768)/16);
        }
    }
    for (unsigned i=0;i<PX_BUTTONS;++i)
        if (d->focused && (keys[btn[i]] || (d->pad && SDL_GameControllerGetButton(d->pad,padbtn[i]))))
            d->raw.buttons|=(uint8_t)(1u<<i);
}
static void set_focus(Desktop *d,Engine *e,bool focused) {
    if (d->focused==focused) return;
    d->focused=focused;
    d->rearm=focused;
    if (!focused) px_input_block(&e->input);
}
static void update_controls(Desktop *d,Engine *e,const Uint8 *keys) {
    controls(d,&e->saves.cal,keys);
    if (d->rearm) {
        px_input_sample(&e->input,d->raw,&e->saves.cal,time_us(d));
        px_input_block(&e->input);
        d->rearm=false;
    }
}
static void open_controller(Desktop *d) {
    for (int i=0;!d->pad && i<SDL_NumJoysticks();++i)
        if (SDL_IsGameController(i)) d->pad=SDL_GameControllerOpen(i);
}
static void verify_advance(Desktop *d,Engine *e,const Uint8 *keys) {
    for(unsigned i=0;i<13;++i) {
        d->verify_clock+=5000;
        update_controls(d,e,keys);
        px_engine_step(e);
    }
}
static void verify_key(Desktop *d,Engine *e,SDL_Scancode key) {
    Uint8 keys[SDL_NUM_SCANCODES]={0};
    keys[key]=1; verify_advance(d,e,keys);
    keys[key]=0; verify_advance(d,e,keys);
}
static bool verify_navigation(Desktop *d,Engine *e) {
    d->snapshot_dir=NULL;
    Uint8 keys[SDL_NUM_SCANCODES]={0};
    keys[SDL_SCANCODE_A]=keys[SDL_SCANCODE_W]=1;
    keys[SDL_SCANCODE_RIGHT]=keys[SDL_SCANCODE_DOWN]=1;
    keys[SDL_SCANCODE_Q]=keys[SDL_SCANCODE_E]=1;
    keys[SDL_SCANCODE_RETURN]=keys[SDL_SCANCODE_BACKSPACE]=1;
    controls(d,&e->saves.cal,keys);
    if(d->raw.axis[PX_LX]!=0 || d->raw.axis[PX_LY]!=0 ||
       d->raw.axis[PX_RX]!=4095 || d->raw.axis[PX_RY]!=4095 || d->raw.buttons!=15) return false;
    set_focus(d,e,false); update_controls(d,e,keys);
    for (unsigned i=0;i<PX_AXES;++i) if(d->raw.axis[i]!=2048) return false;
    if(d->raw.buttons) return false;
    set_focus(d,e,true);
    memset(keys,0,sizeof keys);
    verify_advance(d,e,keys);
    verify_key(d,e,SDL_SCANCODE_E);
    if(e->scene!=SC_SETTINGS) return false;
    verify_key(d,e,SDL_SCANCODE_BACKSPACE);
    if(e->scene!=SC_LAUNCHER) return false;
    verify_key(d,e,SDL_SCANCODE_S);
    verify_key(d,e,SDL_SCANCODE_Q);
    if(e->scene!=SC_INFO || e->selected!=1) return false;
    verify_key(d,e,SDL_SCANCODE_RETURN);
    if(e->scene!=SC_GAME || e->active->id!=2) return false;
    verify_key(d,e,SDL_SCANCODE_RETURN);
    if(e->scene!=SC_PAUSE) return false;
    verify_key(d,e,SDL_SCANCODE_RETURN);
    if(e->scene!=SC_GAME) return false;
    keys[SDL_SCANCODE_BACKSPACE]=1;
    verify_advance(d,e,keys);
    set_focus(d,e,false);
    verify_advance(d,e,keys);
    if(e->scene!=SC_GAME || e->input.raw.buttons) return false;
    set_focus(d,e,true);
    verify_advance(d,e,keys);
    keys[SDL_SCANCODE_BACKSPACE]=0;
    verify_advance(d,e,keys);
    if(e->scene!=SC_GAME) return false;
    verify_key(d,e,SDL_SCANCODE_BACKSPACE);
    if(e->scene!=SC_HELP || e->display_warning) return false;
    px_engine_exit(e);
    for(size_t i=0;i<px_registry_count;++i) {
        if(e->selected!=(i+1)%px_registry_count) return false;
        verify_key(d,e,SDL_SCANCODE_RETURN);
        if(e->scene!=SC_INFO || e->display_warning) return false;
        verify_key(d,e,SDL_SCANCODE_E);
        if(e->scene!=SC_HELP || e->cursor!=1 || e->display_warning) return false;
        verify_key(d,e,SDL_SCANCODE_A);
        if(e->scene!=SC_HELP || e->cursor!=0 || e->display_warning) return false;
        verify_key(d,e,SDL_SCANCODE_BACKSPACE);
        if(e->scene!=SC_INFO) return false;
        verify_key(d,e,SDL_SCANCODE_BACKSPACE);
        if(e->scene!=SC_LAUNCHER) return false;
        verify_key(d,e,SDL_SCANCODE_S);
    }
    return !e->display_warning;
}
static bool verify_display(Desktop *d,Engine *e) {
    if (!display(d,255,false)) return false;
    e->saves.calibrated=1;
    e->splash_end=0; e->accumulator=1000000;
    px_engine_step(e);
    if (e->scene!=SC_LAUNCHER || e->display_warning) return false;
    for(size_t i=0;i<px_registry_count;++i) {
        if(!px_engine_launch(e,px_registry[i],42,0)) return false;
        e->next_frame=0;
        px_engine_step(e);
        if(e->display_warning) return false;
    }
    px_engine_exit(e);
    d->verify_clock+=PX_SCREENSAVER_IDLE_US;
    px_engine_step(e);
    if (!e->screensaver || e->display_warning) return false;
    d->verify_clock+=720000;
    px_engine_step(e);
    if (e->display_warning) return false;
    d->snapshot_dir=NULL;
    verify_key(d,e,SDL_SCANCODE_E);
    if (e->screensaver || e->scene!=SC_LAUNCHER) return false;
    if (!display(d,48,true)) return false;
    e->next_frame=0; px_engine_step(e);
    if (e->display_warning || !display(d,e->saves.contrast,false)) return false;
    return verify_navigation(d,e);
}
static bool verify_storage(Desktop *d,Engine *e) {
    char path[TEMP_PATH_SIZE];
    FILE *file=open_temp(path);
    if (!file) return false;
    if (fclose(file)!=0) { remove(path); return false; }
    d->record_path=path;
    uint8_t record[PX_SAVE_BYTES+1]={0};
    bool ok=load(d,record,PX_SAVE_BYTES)==PX_IO_INVALID;
    ok=(remove(path)==0) && ok;
    ok=ok && load(d,record,PX_SAVE_BYTES)==PX_IO_MISSING;
    if (ok) {
        px_engine_init(e,&ops,d,px_registry,px_registry_count,NULL,0,1,33333,false);
        e->saves.flipped=1;
        e->saves.contrast=48;
        e->saves.calibrated=1;
        e->dirty=px_score(&e->saves,1,11,false,99,1);
        ok=px_engine_save(e);
        e->dirty=px_score(&e->saves,1,15,false,77,2);
        ok=ok && px_engine_save(e);
        px_engine_init(e,&ops,d,px_registry,px_registry_count,NULL,0,1,33333,false);
        ScoreEntry best=e->saves.games[0];
        ok=ok && !e->storage_warning && d->flipped && d->lit==100 && e->saves.calibrated &&
           best.best==15 && best.seed==77 && best.stages==2;
        ok=ok && load(d,record,PX_SAVE_BYTES)==PX_IO_OK && save(d,record,sizeof record) &&
           load(d,record,PX_SAVE_BYTES)==PX_IO_INVALID;
        record[PX_SAVE_BYTES-1]^=1;
        ok=ok && save(d,record,PX_SAVE_BYTES);
        px_engine_init(e,&ops,d,px_registry,px_registry_count,NULL,0,1,33333,false);
        ok=ok && e->storage_warning && !d->flipped && !e->saves.games[0].best;
    }
    d->record_path="pixel32.dat";
    return (remove(path)==0) && ok;
}
int main(int argc,char **argv) {
    static Desktop d;
    static Engine engine;
    static _Alignas(max_align_t) uint8_t arena[64*1024];
    if (argc==2 && strcmp(argv[1],"--verify-storage")==0) {
        d.verify=true;
        return verify_storage(&d,&engine)?0:1;
    }
    d.record_path="pixel32.dat";
    bool smoke=argc==2 && strcmp(argv[1],"--smoke")==0;
    d.verify=argc>=2 && strcmp(argv[1],"--verify")==0;
    if (d.verify && argc==3) d.snapshot_dir=argv[2];
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)!=0) {
        log_msg(NULL,SDL_GetError()); return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    d.window=SDL_CreateWindow("PIXEL-32",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                              d.verify?PX_WIDTH:PX_WIDTH*6,d.verify?PX_HEIGHT:PX_HEIGHT*6,
                              d.verify?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE);
    if (d.window) d.renderer=SDL_CreateRenderer(d.window,-1,SDL_RENDERER_SOFTWARE);
    if (d.renderer) {
        SDL_RenderSetLogicalSize(d.renderer,PX_WIDTH,PX_HEIGHT);
        SDL_RenderSetIntegerScale(d.renderer,SDL_TRUE);
        SDL_SetWindowMinimumSize(d.window,PX_WIDTH,PX_HEIGHT);
        d.texture=SDL_CreateTexture(d.renderer,SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_STREAMING,PX_WIDTH,PX_HEIGHT);
    }
    int rc=1;
    if (d.texture) {
        if (!d.verify) open_controller(&d);
        d.focused=d.verify || (SDL_GetWindowFlags(d.window)&SDL_WINDOW_INPUT_FOCUS)!=0;
        Calibration defaults=px_cal_defaults();
        controls(&d,&defaults,SDL_GetKeyboardState(NULL));
        PlatformOps run_ops=ops;
        if (d.verify) { run_ops.save=NULL; run_ops.load=NULL; }
        px_engine_init(&engine,&run_ops,&d,px_registry,px_registry_count,
                       arena,sizeof arena,SDL_GetTicks(),33333,smoke);
        bool running=!d.verify;
        if (d.verify) {
            rc=verify_display(&d,&engine)?0:1;
            if (rc) log_msg(NULL,"SDL framebuffer verification failed");
        }
        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type==SDL_QUIT) running=false;
                if (event.type==SDL_WINDOWEVENT) {
                    if (event.window.event==SDL_WINDOWEVENT_FOCUS_LOST) set_focus(&d,&engine,false);
                    if (event.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) set_focus(&d,&engine,true);
                }
                if (event.type==SDL_CONTROLLERDEVICEREMOVED && d.pad &&
                    SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(d.pad))==event.cdevice.which) {
                    SDL_GameControllerClose(d.pad); d.pad=NULL;
                }
                if (event.type==SDL_CONTROLLERDEVICEADDED || event.type==SDL_CONTROLLERDEVICEREMOVED)
                    open_controller(&d);
            }
            update_controls(&d,&engine,SDL_GetKeyboardState(NULL));
            px_engine_step(&engine);
            SDL_Delay(1);
        }
        if (!d.verify) { px_engine_exit(&engine); rc=0; }
    } else log_msg(NULL,SDL_GetError());
    if (d.pad) SDL_GameControllerClose(d.pad);
    SDL_DestroyTexture(d.texture);
    SDL_DestroyRenderer(d.renderer);
    SDL_DestroyWindow(d.window);
    SDL_Quit();
    return rc;
}

