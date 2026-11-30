#include "game.h"
enum { ROCKS=24,BOLTS=12 };
typedef struct { Vec p,v; uint8_t size; } Rock;
typedef struct { Vec p,v; uint8_t life; } Bolt;
typedef struct {
    Rock rock[ROCKS]; Bolt bolt[BOLTS];
    Vec ship,v;
    float angle;
    uint16_t guard,cooldown,jump;
    uint8_t lives,wave;
    uint32_t score;
} Asteroids;
static Vec torus(Vec p) { return px_vec(wrap(p.x,0,128),wrap(p.y,8,56)); }
static Vec near_delta(Vec a,Vec b) { return px_vec(wrap(a.x-b.x,-64,128),wrap(a.y-b.y,-28,56)); }
static bool close_to(Vec a,Vec b,float radius) { return px_len2(near_delta(a,b))<=radius*radius; }
static bool rock_add(Asteroids *s,Vec p,Vec v,unsigned size) {
    for (unsigned i=0;i<ROCKS;++i) if (!s->rock[i].size) {
        s->rock[i]=(Rock){p,v,(uint8_t)size}; return true;
    }
    return false;
}
static void spawn(GameContext *c,Asteroids *s) {
    for (unsigned i=0;i<3u+s->wave;++i) {
        Vec p=torus(px_add(s->ship,px_vec(30+px_below(&c->rng,53),
                    (int)px_below(&c->rng,49)-24)));
        rock_add(s,p,px_mul(heading_vec(random_float(&c->rng)*2*PI_F),13+s->wave*3),3);
    }
}
static bool init(GameContext *c,void *p) {
    Asteroids *s=p;
    s->ship=px_vec(64,35); s->lives=3; s->guard=110; spawn(c,s); return true;
}
static void split(Asteroids *s,unsigned i) {
    Rock r=s->rock[i]; s->rock[i].size=0;
    s->score+=10*(4-r.size);
    if (r.size>1) {
        Vec sideways=px_limit(px_vec(-r.v.y,r.v.x),20);
        rock_add(s,r.p,px_add(r.v,sideways),r.size-1);
        rock_add(s,r.p,px_sub(r.v,sideways),r.size-1);
    }
}
static void update(GameContext *c,void *p,const InputState *in) {
    Asteroids *s=p;
    s->angle=remainderf(s->angle+in->left.axis.x*4*GAME_DT,2*PI_F);
    Vec f=heading_vec(s->angle);
    float thrust=px_clamp(-in->left.axis.y,0,1);
    s->v=px_limit(px_add(px_mul(s->v,0.993f),px_mul(f,thrust*76*GAME_DT)),66);
    px_cooldown(&s->guard);
    if (px_cooldown(&s->jump) && in->left.click.pressed) {
        s->v=px_mul(f,98); s->jump=180; s->guard=45;
    }
    s->ship=torus(px_add(s->ship,px_mul(s->v,GAME_DT)));
    if (px_cooldown(&s->cooldown) && (px_len2(in->right.axis)>0.12f || in->right.click.pressed)) {
        Vec aim=px_len2(in->right.axis)>0.12f?px_unit(in->right.axis):f;
        for (unsigned i=0;i<BOLTS;++i) if (!s->bolt[i].life) {
            s->bolt[i]=(Bolt){s->ship,px_mul(aim,112),44}; s->cooldown=10; break;
        }
    }
    for (unsigned i=0;i<BOLTS;++i) if (s->bolt[i].life) {
        Bolt *b=&s->bolt[i]; --b->life; b->p=torus(px_add(b->p,px_mul(b->v,GAME_DT)));
        for (unsigned j=0;j<ROCKS;++j) if (s->rock[j].size && close_to(s->rock[j].p,b->p,s->rock[j].size*2+1)) {
            b->life=0; split(s,j); break;
        }
    }
    bool any=false;
    for (unsigned i=0;i<ROCKS;++i) if (s->rock[i].size) {
        Rock *r=&s->rock[i]; any=true;
        r->p=torus(px_add(r->p,px_mul(r->v,GAME_DT)));
        if (!s->guard && close_to(r->p,s->ship,r->size*2+2)) {
            if (!--s->lives) { px_finish(c,s->score,false); return; }
            s->guard=140; s->v=px_vec(0,0); s->ship=px_vec(64,35);
        }
    }
    if (!any) {
        c->stages=++s->wave;
        if (s->wave==5) px_finish(c,s->score,true); else spawn(c,s);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Asteroids *s=p; (void)c;
    hud(r,"SCORE",s->score,"LIVES",s->lives); px_clip(r,0,8,128,56);
    for (unsigned i=0;i<ROCKS;++i) if (s->rock[i].size) {
        const Rock *a=&s->rock[i]; int z=a->size*2;
        circle(r,a->p,z,false);
        if(a->size>1) px_pixel(r,(int)a->p.x+1,(int)a->p.y-1,true);
    }
    Vec front=px_mul(heading_vec(s->angle),4),side=px_vec(front.y,-front.x);
    Vec a=px_add(s->ship,front),b=px_add(px_sub(s->ship,front),px_mul(side,0.7f)),
        d=px_sub(px_sub(s->ship,front),px_mul(side,0.7f));
    line(r,a,b); line(r,b,d); line(r,d,a);
    if (s->guard) circle(r,s->ship,6,false);
    for (unsigned i=0;i<BOLTS;++i) if(s->bolt[i].life) dot(r,s->bolt[i].p);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    CHECK(close_to(px_vec(0,8),px_vec(127,63),2));
    Asteroids s={.ship={64,35},.lives=2,.guard=20};
    GameContext c={0};
    for(unsigned i=0;i<ROCKS;++i) CHECK(rock_add(&s,s.ship,px_vec(10,0),3));
    split(&s,0); CHECK(s.rock[0].size==2 && s.score==10);
    update(&c,&s,&(InputState){.right={.axis={1,0}}}); CHECK(s.lives==2 && s.cooldown);
    unsigned cooldown=s.cooldown;
    update(&c,&s,&(InputState){.right={.axis={1,0}}});
    CHECK((unsigned)s.cooldown+1==cooldown);
    memset(s.rock,0,sizeof s.rock); s.wave=4;
    update(&c,&s,&(InputState){0}); return c.done && c.won;
}
#endif
GAME(game_asteroids,13,CAT_ARCADE,Asteroids,"ASTEROIDS","Clear five waves of splitting rocks.",
     "LS sides rotate, up thrusts. RS aims/fires. R3 shoots forward. L3 boost.",
     "Big rocks split when hit. The edges wrap. Boost for brief protection. Clear five waves before losing all three ships.",NULL,0,false);

