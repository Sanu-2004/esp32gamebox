#include "game.h"
enum { PLATFORMS=12 };
typedef struct { float x,y; int8_t speed; uint8_t type; bool gone; } Platform;
typedef struct { Platform platforms[PLATFORMS]; float top,x,y,v,cam; uint8_t next; uint32_t height; } Jumper;
static void add(GameContext *c,Jumper *s,unsigned index) {
    unsigned prev=(index+PLATFORMS-1)%PLATFORMS;
    float x=s->platforms[prev].x;
    x=px_clamp(x+(int)px_below(&c->rng,51)-25,8,108);
    s->top-=14+px_below(&c->rng,8);
    uint8_t type=(uint8_t)(s->height>80?px_below(&c->rng,4):0);
    s->platforms[index]=(Platform){x,s->top,type==1?12:0,type,false};
}
static bool init(GameContext *c,void *p) {
    Jumper *s=p;
    s->x=63; s->y=51; s->top=55;
    s->platforms[0]=(Platform){53,55,0,0,false};
    for (unsigned i=1;i<PLATFORMS;++i) add(c,s,i);
    return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Jumper *s=p;
    s->x=wrap(s->x+in->left.axis.x*91*GAME_DT,0,128);
    float old=s->y; s->v+=155*GAME_DT; s->y+=s->v*GAME_DT;
    for (unsigned i=0;i<PLATFORMS;++i) {
        Platform *a=&s->platforms[i];
        if (a->speed) {
            a->x+=a->speed*GAME_DT;
            if (a->x<5 || a->x>108) a->speed=(int8_t)-a->speed;
        }
        if (!a->gone && s->v>0 && old+3<=a->y && s->y+3>=a->y &&
            s->x>=a->x-1 && s->x<=a->x+20) {
            s->y=a->y-3; s->v=-104;
            if (a->type==2) a->gone=true;
        }
    }
    if (s->y-s->cam<28) s->cam=s->y-28;
    uint32_t h=(uint32_t)px_clamp(51-s->y,0,1000000);
    if (h>s->height) s->height=h;
    if (s->platforms[s->next].y>s->cam+70) {
        add(c,s,s->next); s->next=(s->next+1)%PLATFORMS;
    }
    if (s->y-s->cam>68) px_finish(c,s->height,false);
    else if (s->height>=3000) px_finish(c,s->height,true);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Jumper *s=p; (void)c;
    hud(r,"HEIGHT",s->height,NULL,0);
    px_clip(r,0,8,128,56);
    for (unsigned i=0;i<PLATFORMS;++i) {
        const Platform *a=&s->platforms[i];
        if (a->gone) continue;
        int x=(int)a->x,y=(int)(a->y-s->cam);
        if (a->type==2) { px_hline(r,x,y,8); px_hline(r,x+11,y,8); }
        else if (a->type==1) px_rect(r,x,y,19,3);
        else px_hline(r,x,y,19);
    }
    circle(r,px_vec(s->x,s->y-s->cam),2,true);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Jumper s={0}; GameContext c={0}; init(&c,&s);
    for (unsigned i=1;i<PLATFORMS;++i)
        CHECK(s.platforms[i-1].y-s.platforms[i].y<=21 &&
              fabsf(s.platforms[i-1].x-s.platforms[i].x)<=25);
    s.y=53; s.v=-25; update(&c,&s,&(InputState){0}); CHECK(s.v>-25 && s.v<0);
    s.y=51.9f; s.v=24; update(&c,&s,&(InputState){0}); CHECK(s.v< -100);
    s.y=5; update(&c,&s,&(InputState){0}); CHECK(s.cam<0);
    s.y=s.cam+69; s.x=0; s.v=0; update(&c,&s,&(InputState){0}); return c.done && !c.won;
}
#endif
GAME(game_jumper,8,CAT_ARCADE,Jumper,"SKY HOPPER","Bounce to 3000 height. Falling ends the run.",
     "LS left/right steers. Wrap at the screen edges.",
     "Land on platforms from above to bounce. Some platforms move or crumble. Reach 3000 height. Falling below the screen ends the run.",NULL,0,false);

