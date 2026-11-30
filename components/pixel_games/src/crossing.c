#include "game.h"
enum { LANES=5 };
typedef struct {
    float offset[LANES],x;
    uint8_t row,homes,life,stage,wait;
    uint16_t score;
} Crossing;
static const uint8_t home[]={17,48,79,110};
static const int8_t base_speed[]={23,-29,33,27,-21};
static const uint8_t step[]={42,34,48,39,44},width[]={13,11,20,22,26};
static bool init(GameContext *c,void *p) {
    Crossing *s=p; s->life=3; s->x=64; s->row=7;
    for(unsigned i=0;i<LANES;++i) s->offset[i]=(float)px_below(&c->rng,step[i]);
    return true;
}
static void reset(Crossing *s) { s->row=7; s->x=64; s->wait=20; }
static float delta(const Crossing *s,int lane) { return base_speed[lane]*(1+s->stage*0.19f)*GAME_DT; }
static bool occupied(const Crossing *s,int lane,float x) {
    float local=fmodf(x-s->offset[lane]+step[lane]*2,step[lane]);
    return local>=0 && local<width[lane];
}
static void hit(GameContext *c,Crossing *s) {
    if (!--s->life) px_finish(c,s->score,false);
    reset(s);
}
static void update(GameContext *c,void *p,const InputState *in) {
    Crossing *s=p;
    if (s->wait) --s->wait;
    bool hopped=false;
    if (stepped(in->left) && !s->wait) {
        s->x=px_clamp(s->x+8*px_dx[in->left.dir],3,124);
        s->row=(uint8_t)px_clamp((int)s->row+px_dy[in->left.dir],0,7);
        s->wait=9;
        hopped=true;
    }
    int real_lane=s->row==1?4:s->row==2?3:s->row==3?2:s->row==5?1:s->row==6?0:-1;
    bool was=real_lane>=2 && occupied(s,real_lane,s->x);
    for (int i=0;i<LANES;++i) s->offset[i]=wrap(s->offset[i]+delta(s,i),0,step[i]);
    if (real_lane>=2) {
        if (!was) { hit(c,s); return; }
        if (!hopped) s->x+=delta(s,real_lane);
        if(s->x<2 || s->x>125) { hit(c,s); return; }
    } else if (real_lane>=0 && occupied(s,real_lane,s->x)) { hit(c,s); return; }
    if (!s->row) {
        for (unsigned i=0;i<4;++i) if (fabsf(s->x-home[i])<=7 && !(s->homes&(1u<<i))) {
            s->homes|=(uint8_t)(1u<<i); s->score+=25; reset(s);
            if (s->homes==15) {
                s->homes=0; c->stages=++s->stage;
                if (s->stage==4) px_finish(c,s->score,true);
            }
            return;
        }
        hit(c,s);
    }
}
static int row_y(int row) { return 9+7*row; }
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Crossing *s=p; (void)c;
    hud(r,"HOME",s->score/25,"LIVES",s->life);
    for (unsigned i=0;i<4;++i) {
        if(s->homes&(1u<<i)) px_fill(r,home[i]-5,9,11,5); else px_rect(r,home[i]-5,9,11,5);
    }
    const int row[]={6,5,3,2,1};
    for (int i=0;i<LANES;++i) {
        int y=row_y(row[i]);
        if (i>=2) for (int x=0;x<128;x+=4) px_pixel(r,x,y+5,true);
        for (int x=(int)s->offset[i]-step[i];x<128;x+=step[i]) {
            if (i>=2) px_rect(r,x,y,width[i],5);
            else px_fill(r,x,y,width[i],5);
        }
    }
    int x=(int)s->x,y=row_y(s->row);
    px_circle(r,x,y+2,2,true); px_pixel(r,x-3,y+1,true); px_pixel(r,x+3,y+1,true);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Crossing s={.offset={0,0,0,0,0},.x=8,.row=1,.life=3};
    GameContext c={0}; update(&c,&s,&(InputState){0});
    CHECK(s.x<8 && s.offset[4]>40 && s.life==3);
    s.x=30; update(&c,&s,&(InputState){0}); CHECK(s.life==2 && s.row==7);
    s.stage=3; s.homes=7; s.row=0; s.x=110;
    update(&c,&s,&(InputState){0});
    return c.done && c.won && c.stages==4;
}
#endif
GAME(game_crossing,12,CAT_ARCADE,Crossing,"RIVER CROSSING","Dodge traffic. Ride logs to four homes.",
     "LS hops. Logs carry you. Each home fits one frog.",
     "Dodge traffic and ride logs across the river. Water costs a life. Reach four different homes each round. Clear four rounds.",NULL,0,false);

