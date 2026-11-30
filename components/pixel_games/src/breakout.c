#include "game.h"
enum { COLS=12, ROWS=4 };
typedef struct {
    uint16_t row[ROWS], wait;
    float paddle;
    Vec ball,v;
    uint16_t score;
    uint8_t stage,lives,left;
} Breakout;
static void pattern(Breakout *s) {
    s->left=0; s->wait=105;
    for (unsigned y=0;y<ROWS;++y) {
        s->row[y]=0;
        for (unsigned x=0;x<COLS;++x)
            if (!s->stage || (x+y)%4!=s->stage-1u) {
                s->row[y]|=(uint16_t)(1u<<x); ++s->left;
            }
    }
}
static bool init(GameContext *c,void *p) {
    Breakout *s=p; (void)c;
    s->lives=3; s->paddle=64; s->ball=px_vec(64,55); pattern(s); return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Breakout *s=p;
    s->paddle=px_clamp(s->paddle+in->left.axis.x*106*GAME_DT,13,114);
    if (s->wait) {
        s->ball=px_vec(s->paddle,55);
        if (--s->wait && !in->right.click.pressed) return;
        s->wait=0; s->v=px_vec((random_float(&c->rng)-0.5f)*50,-62-s->stage*10);
    }
    for (int sub=0;sub<4;++sub) {
        Vec old=s->ball;
        s->ball=px_add(old,px_mul(s->v,GAME_DT/4));
        if (s->ball.x<1 || s->ball.x>126) {
            s->ball.x=px_clamp(s->ball.x,1,126); s->v.x=-s->v.x;
        }
        if (s->ball.y<9) { s->ball.y=9; s->v.y=fabsf(s->v.y); }
        if (old.y<58 && s->ball.y>=58 && fabsf(s->ball.x-s->paddle)<=12-s->stage) {
            float offset=(s->ball.x-s->paddle)/(12-s->stage);
            float speed=px_clamp(sqrtf(px_len2(s->v))+3,64,138);
            s->v=px_mul(heading_vec(-PI_F/2+offset*1.04f),speed);
            s->ball.y=57.9f;
        }
        int col=((int)s->ball.x-4)/10,row=((int)s->ball.y-12)/6;
        if (s->ball.x>=4 && s->ball.y>=12 && col<COLS && row<ROWS &&
            (s->row[row]&(1u<<col))) {
            s->row[row]&=(uint16_t)~(1u<<col);
            s->score+=10;
            if ((int)old.x<4+col*10 || (int)old.x>=14+col*10) s->v.x=-s->v.x;
            else s->v.y=-s->v.y;
            s->ball=old;
            if (!--s->left) {
                ++s->stage; c->stages=s->stage; s->score+=100;
                if (s->stage==4) px_finish(c,s->score,true);
                else pattern(s);
                return;
            }
        }
        if (s->ball.y>65) {
            if (!--s->lives) px_finish(c,s->score,false); else s->wait=105;
            return;
        }
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Breakout *s=p; (void)c;
    hud(r,"BRICKS",s->score,"LIVES",s->lives);
    for (int y=0;y<ROWS;++y)
        for (int x=0;x<COLS;++x)
            if (s->row[y]&(1u<<x)) {
                if (y%2) px_rect(r,4+x*10,12+y*6,9,5);
                else px_fill(r,4+x*10,12+y*6,9,4);
            }
    px_fill(r,(int)s->paddle-11+s->stage,59,23-2*s->stage,3);
    circle(r,s->ball,1,true);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Breakout s={.row={1},.left=1,.lives=1,.stage=3,.ball={7,11},.v={0,90}};
    GameContext c={0};
    update(&c,&s,&(InputState){0}); CHECK(c.done && c.won && s.score==110 && !s.row[0]);
    c=(GameContext){0}; s=(Breakout){.lives=1,.ball={7,65},.v={0,90}};
    update(&c,&s,&(InputState){0}); return c.done && !c.won;
}
#endif
GAME(game_breakout,4,CAT_CLASSIC,Breakout,"BREAKOUT","Break four brick patterns with three balls.",
     "LS left/right moves paddle. R3 serves early.",
     "Keep the ball above the paddle. Aim bounces with its edges. Miss and lose a ball. Break all the bricks in four rounds before losing three balls.",NULL,0,false);

