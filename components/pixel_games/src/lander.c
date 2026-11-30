#include "game.h"
typedef struct {
    uint8_t ground[128],pad,width,stage;
    Vec p,v;
    float angle,spin,fuel;
    uint32_t score;
} Lander;
static void generate(GameContext *c,Lander *s) {
    s->width=22-3*s->stage;
    s->pad=(uint8_t)(17+px_below(&c->rng,75));
    uint8_t y=(uint8_t)(51+px_below(&c->rng,8));
    for (unsigned i=0;i<128;++i) {
        if (i%7==0) y=(uint8_t)px_clamp((int)y+(int)px_below(&c->rng,11)-5,42,60);
        s->ground[i]=y;
    }
    uint8_t pad_y=s->ground[s->pad];
    for (unsigned i=s->pad-4u;i<(unsigned)s->pad+s->width+4;++i) s->ground[i]=pad_y;
    s->p=px_vec(s->pad+s->width/2.0f+(s->stage&1?16:-16),14);
    s->v=px_vec(s->stage*2,1); s->angle=0; s->spin=0; s->fuel=100;
}
static bool init(GameContext *c,void *p) { generate(c,p); return true; }
static void update(GameContext *c,void *p,const InputState *in) {
    Lander *s=p;
    s->spin=px_clamp(s->spin*0.91f+in->left.axis.x*0.25f,-2.6f,2.6f);
    if (in->left.click.pressed && s->fuel>=6) { s->angle*=0.22f; s->spin=0; s->fuel-=6; }
    s->angle=remainderf(s->angle+s->spin*GAME_DT,2*PI_F);
    float thrust=px_clamp(-in->left.axis.y,0,1);
    if (s->fuel<=0) thrust=0;
    Vec force=px_vec(sinf(s->angle)*thrust*49,17-cosf(s->angle)*thrust*49);
    s->fuel=px_clamp(s->fuel-thrust*13*GAME_DT,0,100);
    s->v=px_limit(px_add(s->v,px_mul(force,GAME_DT)),64);
    s->p=px_add(s->p,px_mul(s->v,GAME_DT));
    int x=(int)s->p.x;
    if (s->p.y<9) { s->p.y=9; s->v.y=0; }
    if (x<3 || x>=125) { px_finish(c,s->score,false); return; }
    int height=s->ground[x];
    for(int i=x-2;i<=x+2;++i) if(s->ground[i]<height) height=s->ground[i];
    if(s->p.y+3<height) return;
    if (x>=s->pad+2 && x<(int)s->pad+s->width-2 && fabsf(s->angle)<0.32f &&
        fabsf(s->v.x)<8 && fabsf(s->v.y)<12) {
        s->score+=100+(unsigned)s->fuel+(unsigned)(12-fabsf(s->v.y))*3;
        c->stages=++s->stage;
        if (s->stage==4) px_finish(c,s->score,true); else generate(c,s);
    } else px_finish(c,s->score,false);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Lander *s=p; (void)c;
    hud(r,"FUEL",(unsigned)s->fuel,"PAD",s->stage+1);
    for (unsigned x=1;x<128;++x) px_line(r,(int)x-1,s->ground[x-1],(int)x,s->ground[x]);
    px_hline(r,s->pad,s->ground[s->pad]+2,s->width);
    Vec forward=px_vec(sinf(s->angle),-cosf(s->angle)),side=px_vec(-forward.y,forward.x);
    Vec nose=px_add(s->p,px_mul(forward,4)),bottom=px_sub(s->p,px_mul(forward,3));
    Vec a=px_add(bottom,px_mul(side,3)),b=px_sub(bottom,px_mul(side,3));
    line(r,nose,a); line(r,nose,b); line(r,a,b);
    px_text(r,45,1,"V"); px_number(r,52,1,(unsigned)fabsf(s->v.y));
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Lander s={0}; GameContext c={0}; init(&c,&s);
    for (unsigned i=s.pad;i<(unsigned)s.pad+s.width;++i) CHECK(s.ground[i]==s.ground[s.pad]);
    update(&c,&s,&(InputState){0}); CHECK(s.v.y>1 && s.fuel==100);
    update(&c,&s,&(InputState){.left={.axis={0,-1}}}); CHECK(s.v.y<1 && s.fuel<100);
    s.stage=3; s.p=px_vec(s.pad+5,s.ground[s.pad]-3); s.v=px_vec(0,1);
    update(&c,&s,&(InputState){0}); CHECK(c.won && c.done);
    c=(GameContext){0}; s.p.y=s.ground[s.pad]-3; s.v.y=22;
    update(&c,&s,&(InputState){0}); return c.done && !c.won;
}
#endif
GAME(game_lander,16,CAT_SIM,Lander,"LUNAR LANDER","Land on four marked pads upright and slowly.",
     "LS sides rotate. LS up thrusts. L3 stabilizes for fuel.",
     "Land inside each marked pad, upright and moving slowly. Thrust and stabilizing consume fuel. A hard landing crashes. Clear four pads.",NULL,0,false);

