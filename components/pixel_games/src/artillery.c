#include "game.h"
typedef struct {
    uint8_t ground[128],hp[2],turn,weapon,delay;
    float angle,power,wind,life;
    Vec tank[2],shell,v;
    uint16_t shots;
} Artillery;
static const char *const modes[]={"SOLO VS AI","PASS AND PLAY"};
static void settle(Artillery *s) {
    for(unsigned i=0;i<2;++i) s->tank[i].y=s->ground[(int)s->tank[i].x]-3;
}
static bool init(GameContext *c,void *p) {
    Artillery *s=p; int h=49;
    for (int x=0;x<128;++x) {
        if (x%4==0) h=(int)px_clamp(h+(int)px_below(&c->rng,9)-4,34,55);
        s->ground[x]=(uint8_t)h;
    }
    s->hp[0]=s->hp[1]=100;
    s->angle=57; s->power=58; s->wind=random_float(&c->rng)*9-4.5f;
    s->tank[0].x=17; s->tank[1].x=110; settle(s); return true;
}
static Vec velocity(float angle,float power,unsigned turn) {
    Vec v=px_mul(heading_vec(-angle*PI_F/180),power);
    if(turn) v.x=-v.x;
    return v;
}
static bool flight(const Artillery *s,Vec *p,Vec *v) {
    v->x+=s->wind/120; v->y+=38.0f/120;
    *p=px_add(*p,px_mul(*v,1.0f/120));
    int x=(int)p->x;
    return x<0 || x>=128 || p->y>=s->ground[x] ||
           (px_circle_hit(*p,s->tank[s->turn^1],3));
}
static void fire(Artillery *s) {
    s->shell=px_add(s->tank[s->turn],px_vec(0,-4));
    s->v=velocity(s->angle,s->power,s->turn);
    s->life=5; ++s->shots;
}
static void ai(GameContext *c,Artillery *s) {
    float best=1e9f; s->weapon=1;
    for(int angle=33;angle<=69;angle+=9) for(int power=48;power<=84;power+=6) {
        Vec p=px_add(s->tank[1],px_vec(0,-4)),v=velocity((float)angle,(float)power,1);
        for (unsigned t=0;t<600;++t) if (flight(s,&p,&v)) break;
        float error=px_len2(px_sub(p,s->tank[0]));
        if (error<best) { best=error; s->angle=(float)angle; s->power=(float)power; }
    }
    s->angle+=(int)px_below(&c->rng,9)-4;
    fire(s);
}
static void explode(GameContext *c,Artillery *s) {
    int x=(int)s->shell.x;
    if (x>=0 && x<128) {
        int radius=s->weapon?15:10;
        for (int i=x-radius;i<=x+radius;++i) {
            if ((unsigned)i>=128) continue;
            int depression=radius-abs(i-x);
            float depth=px_clamp(s->shell.y+depression,0,61);
            if(depth>s->ground[i]) s->ground[i]=(uint8_t)depth;
        }
        for(unsigned i=0;i<2;++i) {
            float d=sqrtf(px_len2(px_sub(s->tank[i],s->shell)));
            unsigned damage=(unsigned)px_clamp((radius-d+2)*3,0,55);
            s->hp[i]=damage>s->hp[i]?0:(uint8_t)(s->hp[i]-damage);
        }
    }
    settle(s);
    s->life=0; s->delay=38;
    if (!s->hp[0] || !s->hp[1]) {
        bool won=s->hp[0] && !s->hp[1];
        c->stages=won?1:0;
        px_finish(c,(won?200:0)+s->hp[0]+100-s->hp[1],won || c->mode==1);
    } else {
        s->turn^=1; s->wind=random_float(&c->rng)*9-4.5f; s->angle=55; s->power=58;
    }
}
static void update(GameContext *c,void *p,const InputState *in) {
    Artillery *s=p;
    if (s->life>0) {
        for(int i=0;i<2;++i) {
            s->life-=GAME_DT/2;
            if (flight(s,&s->shell,&s->v) || s->life<=0) { explode(c,s); break; }
        }
        return;
    }
    if(s->delay) { --s->delay; return; }
    if(s->turn && c->mode==0) { ai(c,s); return; }
    s->angle=px_clamp(s->angle+in->left.axis.x*38*GAME_DT,10,87);
    s->power=px_clamp(s->power-in->right.axis.y*38*GAME_DT,16,86);
    if (in->left.click.pressed) s->weapon^=1;
    if (in->right.click.pressed) fire(s);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Artillery *s=p; (void)c;
    hud(r,"P1",s->hp[0],"P2",s->hp[1]);
    px_text(r,1,10,"A"); px_number(r,7,10,(unsigned)s->angle);
    px_text(r,22,10,"P"); px_number(r,28,10,(unsigned)s->power);
    px_text(r,46,10,s->wind<0?"W-":"W+"); px_number(r,55,10,(unsigned)(fabsf(s->wind)*10));
    px_text(r,76,10,s->weapon?"HEAVY":"NORMAL");
    px_text(r,102,10,"TURN"); px_number(r,121,10,s->turn+1);
    for (int x=0;x<128;++x) {
        px_pixel(r,x,s->ground[x],true);
        if(x%3==0) px_pixel(r,x,s->ground[x]+2,true);
    }
    for(unsigned i=0;i<2;++i) {
        Vec tank=s->tank[i];
        px_rect(r,(int)tank.x-4,(int)tank.y,9,3);
        if (i==s->turn) line(r,tank,px_add(tank,px_mul(px_unit(velocity(s->angle,s->power,i)),6)));
    }
    if(s->life>0) circle(r,s->shell,1,true);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Artillery s={0}; GameContext c={0}; init(&c,&s);
    fire(&s); float y=s.shell.y; flight(&s,&s.shell,&s.v); CHECK(s.shell.y<y);
    s.shell=px_vec(0,65); explode(&c,&s); CHECK(s.turn==1);
    ai(&c,&s); CHECK(s.life>0 && s.shots==2);
    unsigned n;
    for(n=0;n<310 && s.life>0;++n) update(&c,&s,&(InputState){0});
    CHECK(n<310 && s.turn==0 && s.shots==2);
    s.hp[1]=1; s.shell=s.tank[1]; explode(&c,&s);
    return c.won && c.done;
}
#endif
GAME(game_artillery,17,CAT_SIM,Artillery,"POCKET ARTILLERY","Sink the opponent using arcs, wind and craters.",
     "LS sides angle. RS up/down power. L3 weapon. R3 fire.",
     "Take turns firing. Wind bends shots and blasts dig craters. Nearer blasts do more damage. Swap shells to vary the shot. Drain enemy HP to win.",modes,2,false);

