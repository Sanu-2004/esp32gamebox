#include "game.h"

typedef struct { Vec ball,velocity; float paddle[2]; uint8_t points[2],serve; } Pong;
static const char *const modes[]={"SOLO EASY","SOLO QUICK","LOCAL DUEL"};
static void serve(GameContext *c,Pong *s,int side) {
    s->ball=px_vec(64,35);
    s->velocity=px_vec(side*52,random_float(&c->rng)*32-16);
    s->serve=54;
}
static bool init(GameContext *c,void *p) {
    Pong *s=p; s->paddle[0]=s->paddle[1]=35; serve(c,s,1); return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Pong *s=p;
    s->paddle[0]=px_clamp(s->paddle[0]+in->left.axis.y*75*GAME_DT,17,55);
    float speed=c->mode==1?62:40;
    float move=c->mode==2?in->right.axis.y*75:
        px_clamp(((s->velocity.x>0?s->ball.y:35)-s->paddle[1])*5,-speed,speed);
    s->paddle[1]=px_clamp(s->paddle[1]+move*GAME_DT,17,55);
    if (s->serve) { --s->serve; return; }
    Vec prev=s->ball;
    s->ball=px_add(s->ball,px_mul(s->velocity,GAME_DT));
    if (s->ball.y<10 || s->ball.y>61) {
        s->ball.y=px_clamp(s->ball.y,10,61); s->velocity.y=-s->velocity.y;
    }
    int side=s->velocity.x>0;
    float plane=side?120:7;
    if ((side?prev.x<=plane && s->ball.x>=plane:prev.x>=plane && s->ball.x<=plane)) {
        float impact=px_lerp(prev.y,s->ball.y,(plane-prev.x)/(s->ball.x-prev.x));
        float offset=(impact-s->paddle[side])/9;
        if (fabsf(offset)<=1) {
            float magnitude=px_clamp(sqrtf(px_len2(s->velocity))+5,52,145);
            s->ball.x=plane;
            s->velocity=px_mul(heading_vec(offset*0.95f),magnitude);
            if (side) s->velocity.x=-s->velocity.x;
        }
    }
    if (s->ball.x<0 || s->ball.x>=128) {
        unsigned winner=s->ball.x<0;
        if (++s->points[winner]==7) {
            c->stages=(uint16_t)(winner==0);
            px_finish(c,s->points[0],winner==0 || c->mode==2);
        } else serve(c,s,winner?-1:1);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Pong *s=p; (void)c;
    hud(r,"LEFT",s->points[0],"RIGHT",s->points[1]);
    for (int y=10;y<64;y+=5) px_vline(r,64,y,2);
    px_fill(r,4,(int)s->paddle[0]-7,2,15);
    px_fill(r,122,(int)s->paddle[1]-7,2,15);
    circle(r,s->ball,1,true);
    if (s->serve) px_text(r,48,10,"READY");
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    GameContext c={0}; Pong s={0}; init(&c,&s);
    s.serve=0; s.ball=px_vec(8,35); s.velocity=px_vec(-140,0);
    update(&c,&s,&(InputState){0});
    CHECK(s.velocity.x>0 && px_len2(s.velocity)<=145*145+0.01f);
    s.ball=px_vec(127,10); s.velocity=px_vec(120,-10);
    update(&c,&s,&(InputState){0}); CHECK(s.points[0]==1 && s.serve);
    update(&c,&s,&(InputState){0}); CHECK(s.points[0]==1);
    s.points[0]=6; s.serve=0; s.ball.x=128; s.velocity.x=80;
    update(&c,&s,&(InputState){0});
    return c.done && c.won;
}
#endif
GAME(game_pong,3,CAT_CLASSIC,Pong,"PONG","First to seven points wins.",
     "LS up/down moves left paddle. RS up/down moves right in local mode.",
     "Send the ball past the other paddle to score. Edge hits change the angle. Serves are automatic. First to seven wins.",modes,3,false);

