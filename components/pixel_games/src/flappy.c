#include "game.h"
typedef struct { float x; uint8_t center; bool scored; } Pipe;
typedef struct { Pipe pipes[3]; float y,v; uint32_t score; bool started; } Flyer;
static unsigned gap(const Flyer *s) { return s->score>=16?11:15-s->score/4; }
static uint8_t next_gap(GameContext *c,unsigned prev) {
    return (uint8_t)px_clamp((int)prev+(int)px_below(&c->rng,17)-8,23,48);
}
static bool init(GameContext *c,void *p) {
    Flyer *s=p; s->y=34;
    unsigned center=34;
    for (unsigned i=0;i<3;++i) { center=next_gap(c,center); s->pipes[i]=(Pipe){105+48.0f*i,(uint8_t)center,false}; }
    return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Flyer *s=p;
    bool flap=in->right.click.pressed || (in->left.dir==DIR_UP && in->left.edge);
    if (flap) { s->v=-36; s->started=true; }
    if (!s->started) return;
    s->v=px_clamp(s->v+142*GAME_DT,-45,71); s->y+=s->v*GAME_DT;
    if (s->y<11 || s->y>61) { px_finish(c,s->score,false); return; }
    float max_x=-1000; unsigned last=34;
    for (unsigned i=0;i<3;++i) {
        Pipe *pipe=&s->pipes[i];
        pipe->x-=(30+px_clamp(s->score*0.8f,0,22))*GAME_DT;
        if (pipe->x>max_x) { max_x=pipe->x; last=pipe->center; }
        if (pipe->x<34 && pipe->x+10>28 && fabsf(s->y-pipe->center)+2>=gap(s)) {
            px_finish(c,s->score,false); return;
        }
        if (!pipe->scored && pipe->x+10<=28) { pipe->scored=true; ++s->score; }
    }
    for (unsigned i=0;i<3;++i)
        if (s->pipes[i].x<-11) { last=next_gap(c,last); max_x+=48; s->pipes[i]=(Pipe){max_x,(uint8_t)last,false}; }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Flyer *s=p; (void)c;
    hud(r,"GAPS",s->score,NULL,0);
    for (unsigned i=0;i<3;++i) {
        int x=(int)s->pipes[i].x,cnt=s->pipes[i].center,half=(int)gap(s);
        px_fill(r,x,8,10,cnt-half-8);
        px_fill(r,x,cnt+half,10,64-cnt-half);
    }
    static const uint8_t bird[]={0x60,0xF8,0xB0,0x60};
    px_sprite(r,28,(int)s->y-2,5,4,bird,PX_TRANSPARENT);
    if (!s->started) px_text(r,3,53,"TAP R3 OR LS UP");
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Flyer s={0}; GameContext c={0}; init(&c,&s);
    update(&c,&s,&(InputState){.left={.dir=DIR_UP,.edge=true}});
    CHECK(s.started && s.v<0);
    s.pipes[0]=(Pipe){17.9f,34,false};
    update(&c,&s,&(InputState){0}); CHECK(s.score==1);
    update(&c,&s,&(InputState){0}); CHECK(s.score==1);
    for (int i=0;i<110;++i) { unsigned v=next_gap(&c,34); CHECK(v>=26 && v<=42); }
    s.y=63; update(&c,&s,&(InputState){0}); return c.done && c.score==1;
}
#endif
GAME(game_flyer,7,CAT_CLASSIC,Flyer,"FLAPPY FLYER","Fly through gaps as the pipes speed up.",
     "Tap R3 or flick LS up to flap.",
     "Flap and let gravity bring you down. Score once per gap. The pipes speed up and gaps shrink. Touch a pipe or leave the play area and the run ends.",NULL,0,false);

