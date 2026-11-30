#include "game.h"
enum { COLS=9, ROWS=3, FLEET=COLS*ROWS };
typedef struct { Vec p; bool active; } Shot;
typedef struct {
    float x,y,ship,dir;
    uint32_t fleet,score;
    uint16_t enemy_wait,fire_wait,guard,guard_wait;
    uint8_t life,wave;
    Shot friendly[5], hostile[5];
} Invaders;
static Vec alien(const Invaders *s,int i) { return px_vec(s->x+10*(i%COLS),s->y+7*(i/COLS)); }
static void wave(Invaders *s) {
    s->x=17; s->y=14; s->dir=1; s->enemy_wait=70;
    s->fleet=(1u<<FLEET)-1;
    memset(s->friendly,0,sizeof s->friendly); memset(s->hostile,0,sizeof s->hostile);
}
static bool init(GameContext *c,void *p) {
    Invaders *s=p; (void)c;
    s->life=3; s->ship=64; wave(s); return true;
}
static void fire(Shot *pool,Vec p) {
    for (unsigned i=0;i<5;++i) if (!pool[i].active) { pool[i]=(Shot){p,true}; return; }
}
static void update(GameContext *c,void *p,const InputState *in) {
    Invaders *s=p;
    s->ship=px_clamp(s->ship+in->left.axis.x*99*GAME_DT,5,122);
    if (s->guard) --s->guard;
    if (px_cooldown(&s->guard_wait) && in->left.click.pressed) { s->guard=44; s->guard_wait=270; }
    if (px_cooldown(&s->fire_wait) && (in->right.axis.y<-.35f || in->right.click.pressed)) {
        fire(s->friendly,px_vec(s->ship,55)); s->fire_wait=11;
    }
    float desp=0, min=128,max=0, bottom=0;
    for (int i=0;i<FLEET;++i) if (s->fleet&(1u<<i)) {
        Vec a=alien(s,i);
        if(a.x<min) min=a.x;
        if(a.x>max) max=a.x;
        if(a.y>bottom) bottom=a.y;
        desp+=1;
    }
    float dx=s->dir*(10+s->wave*5+(FLEET-desp)*0.8f)*GAME_DT;
    if (min+dx<5 || max+dx>122) { s->dir=-s->dir; s->y+=3; bottom+=3; }
    else s->x+=dx;
    if (bottom>=55) { px_finish(c,s->score,false); return; }
    if (px_cooldown(&s->enemy_wait)) {
        int rank=(int)px_below(&c->rng,(uint32_t)desp);
        for (int i=FLEET-1;i>=0;--i)
            if ((s->fleet&(1u<<i)) && rank--==0) { fire(s->hostile,alien(s,i)); break; }
        s->enemy_wait=(uint16_t)(65-s->wave*10);
    }
    for (unsigned k=0;k<5;++k) {
        Shot *f=&s->friendly[k],*h=&s->hostile[k];
        if (f->active) {
            Vec old=f->p; f->p.y-=105*GAME_DT;
            for(int i=0;i<FLEET;++i) if (s->fleet&(1u<<i)) {
                if (px_segment_hit(old,f->p,alien(s,i),4)) {
                    s->fleet&=~(1u<<i); s->score+=10; f->active=false; break;
                }
            }
            if (f->p.y<8) f->active=false;
        }
        if (h->active) {
            h->p.y+=(42+s->wave*5)*GAME_DT;
            if (px_circle_hit(h->p,px_vec(s->ship,59),4)) {
                h->active=false;
                if (!s->guard) {
                    if (!--s->life) { px_finish(c,s->score,false); return; }
                    s->guard=100;
                }
            }
            if (h->p.y>=64) h->active=false;
        }
    }
    if (!s->fleet) {
        c->stages=++s->wave;
        if (s->wave==5) px_finish(c,s->score,true); else wave(s);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Invaders *s=p; (void)c;
    hud(r,"SCORE",s->score,"LIVES",s->life);
    for(int i=0;i<FLEET;++i) if (s->fleet&(1u<<i)) {
        Vec a=alien(s,i); int x=(int)a.x,y=(int)a.y;
        px_rect(r,x-3,y-2,7,4); px_pixel(r,x,y,true);
        px_pixel(r,x-3,y+2,true); px_pixel(r,x+3,y+2,true);
    }
    for (unsigned i=0;i<5;++i) {
        if(s->friendly[i].active) px_vline(r,(int)s->friendly[i].p.x,(int)s->friendly[i].p.y,2);
        if(s->hostile[i].active) dot(r,s->hostile[i].p);
    }
    int x=(int)s->ship;
    px_triangle(r,x-4,62,x+4,62,x,56);
    if (s->guard) px_circle(r,x,59,5,false);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Invaders s={0}; GameContext c={0}; init(&c,&s);
    s.x=42;
    update(&c,&s,&(InputState){0}); CHECK(s.dir<0 && s.y==17);
    s.fleet=1; s.wave=4; s.friendly[0]=(Shot){px_vec(s.x,s.y+1),true};
    update(&c,&s,&(InputState){0});
    return c.done && c.won && c.score==10;
}
#endif
GAME(game_invaders,5,CAT_CLASSIC,Invaders,"SPACE INVADERS","Defend the line through five waves.",
     "LS moves. Hold RS up to fire, or tap R3. L3 shield.",
     "Shoot the formation before it reaches your line. Dodge shots or use the shield. Clear five waves before you lose all your ships.",NULL,0,false);

