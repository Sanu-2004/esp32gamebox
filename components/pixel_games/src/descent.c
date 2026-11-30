#include "game.h"
enum { SHELVES=10, SHOTS=8 };
typedef struct { float x,y; uint8_t width,foe,pickup,spikes; } Shelf;
typedef struct { Vec p; bool used; } DropShot;
typedef struct {
    Shelf shelves[SHELVES]; DropShot shot[SHOTS];
    Vec p; float v,cam,tail;
    uint32_t depth,kills;
    uint16_t guard,fire;
    uint8_t ammo,capacity,hp,recycle,stage,choice;
    bool grounded,upgrade;
} Descent;
static void shelf(GameContext *c,Descent *s,unsigned i) {
    float old=s->shelves[(i+SHELVES-1)%SHELVES].x;
    s->tail+=18+px_below(&c->rng,8);
    uint8_t width=(uint8_t)(26-s->stage*2);
    float x=px_clamp(old+(int)px_below(&c->rng,57)-28,14,114-width);
    s->shelves[i]=(Shelf){x,s->tail,width,(uint8_t)(px_below(&c->rng,4)<s->stage+1u),
                           (uint8_t)(px_below(&c->rng,7)==0),
                           (uint8_t)(s->stage && px_below(&c->rng,4)==0?1+px_below(&c->rng,2):0)};
}
static bool init(GameContext *c,void *p) {
    Descent *s=p; s->p=px_vec(63,23); s->tail=26;
    s->ammo=s->capacity=5; s->hp=4;
    s->shelves[0]=(Shelf){51,26,27,0,0,0};
    for(unsigned i=1;i<SHELVES;++i) shelf(c,s,i);
    return true;
}
static void upgrade(Descent *s,const InputState *in) {
    if (stepped(in->left) && px_dy[in->left.dir])
        s->choice=(uint8_t)((s->choice+3+px_dy[in->left.dir])%3);
    if (in->left.click.pressed) {
        switch(s->choice) {
        case 0: if(s->hp<8) ++s->hp; break;
        case 1: s->capacity+=2; s->ammo=s->capacity; break;
        default: s->guard=320; break;
        }
        s->upgrade=false;
    }
}
static void update(GameContext *c,void *p,const InputState *in) {
    Descent *s=p;
    if (s->upgrade) { upgrade(s,in); return; }
    if(s->guard) --s->guard;
    if(s->fire) --s->fire;
    s->p.x=px_clamp(s->p.x+in->left.axis.x*76*GAME_DT,11,116);
    if(s->grounded && in->left.click.pressed) { s->v=-46; s->grounded=false; }
    if(!s->grounded && s->ammo && !s->fire && (in->right.axis.y>0.4f || in->right.click.pressed))
        for(unsigned i=0;i<SHOTS;++i) if(!s->shot[i].used) {
            s->shot[i]=(DropShot){px_add(s->p,px_vec(0,3)),true};
            s->v=px_clamp(s->v-23,-26,100); --s->ammo; s->fire=9; break;
        }
    float old=s->p.y; s->v=px_clamp(s->v+145*GAME_DT,-55,100); s->p.y+=s->v*GAME_DT;
    s->grounded=false;
    for(unsigned i=0;i<SHELVES;++i) {
        Shelf *a=&s->shelves[i]; float enemy_x=a->x+a->width*0.56f;
        if(s->v>=0 && old+3<=a->y+0.01f && s->p.y+3>=a->y &&
           s->p.x>=a->x-1 && s->p.x<=a->x+a->width+1) {
            s->p.y=a->y-3; s->v=0; s->grounded=true; s->ammo=s->capacity;
            if(a->foe && fabsf(s->p.x-enemy_x)<5) {
                a->foe=0; ++s->kills; s->v=-30; s->grounded=false;
            }
            if(a->pickup) { a->pickup=0; if(s->hp<8) ++s->hp; }
        }
        if(a->spikes && !s->guard && fabsf(s->p.y-a->y+8)<5 &&
           (a->spikes==1?s->p.x<19:s->p.x>109)) {
            s->guard=60; if(s->hp) --s->hp;
        }
        if(a->foe && !s->guard && px_circle_hit(s->p,px_vec(enemy_x,a->y-3),4)) {
            s->guard=60; if(s->hp) --s->hp;
        }
        for(unsigned j=0;j<SHOTS;++j) if(s->shot[j].used && a->foe &&
            px_segment_hit(s->shot[j].p,px_add(s->shot[j].p,px_vec(0,3)),px_vec(enemy_x,a->y-3),3)) {
            a->foe=0; s->shot[j].used=false; ++s->kills;
        }
    }
    for(unsigned i=0;i<SHOTS;++i) if(s->shot[i].used) {
        s->shot[i].p.y+=3;
        if(s->shot[i].p.y>s->cam+65) s->shot[i].used=false;
    }
    if(s->p.y-s->cam>29) s->cam=s->p.y-29;
    if(s->p.y>0 && (uint32_t)s->p.y>s->depth) s->depth=(uint32_t)s->p.y;
    if(s->shelves[s->recycle].y<s->cam-10) {
        shelf(c,s,s->recycle); s->recycle=(s->recycle+1)%SHELVES;
    }
    if(s->depth>=240u*(1u+s->stage)) {
        c->stages=++s->stage;
        if(s->stage<5) { s->upgrade=true; s->choice=0; }
    }
    bool lose=!s->hp || s->p.y<s->cam-15;
    if(lose || s->stage>=5) px_finish(c,s->depth+20*s->kills,!lose);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Descent *s=p; (void)c;
    if(s->upgrade) {
        hud(r,"DEPTH",s->depth,NULL,0);
        static const char *const options[]={"HULL +1","CAPACITY +2","TEMPORARY GUARD"};
        for(int i=0;i<3;++i) {
            if(s->choice==i) px_text(r,7,15+10*i,">");
            px_text(r,16,15+10*i,options[i]);
        }
        px_text(r,7,51,"LS SELECT   L3 CONFIRM"); return;
    }
    hud(r,"DEPTH",s->depth,"AMMO",s->ammo); px_text(r,49,1,"HP"); px_number(r,61,1,s->hp);
    px_clip(r,0,8,128,56); px_vline(r,8,8,56); px_vline(r,120,8,56);
    for(unsigned i=0;i<SHELVES;++i) {
        const Shelf *a=&s->shelves[i]; int y=(int)(a->y-s->cam);
        px_hline(r,(int)a->x,y,a->width);
        if(a->foe) px_rect(r,(int)(a->x+a->width*0.56f)-2,y-5,5,4);
        if(a->spikes) {
            int x=a->spikes==1?9:119,end=a->spikes==1?17:111;
            px_triangle(r,x,y-12,x,y-4,end,y-8);
        }
        if(a->pickup) px_text(r,(int)a->x+2,y-6,"+");
    }
    circle(r,px_vec(s->p.x,s->p.y-s->cam),2,true);
    for(unsigned i=0;i<SHOTS;++i) if(s->shot[i].used)
        px_vline(r,(int)s->shot[i].p.x,(int)(s->shot[i].p.y-s->cam),2);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Descent s={0}; GameContext c={0}; init(&c,&s);
    for(unsigned i=1;i<SHELVES;++i) CHECK(s.shelves[i].y-s.shelves[i-1].y<=25);
    s.p.y=23; s.v=20; s.ammo=1;
    update(&c,&s,&(InputState){0}); CHECK(s.grounded && s.ammo==s.capacity);
    s.grounded=false; s.p.y=19; s.v=10;
    update(&c,&s,&(InputState){.right={.click={.pressed=true}}});
    CHECK(s.ammo+1==s.capacity && s.v<0);
    unsigned n=s.recycle; s.cam=90; s.p.y=111; s.depth=1200; s.stage=4;
    update(&c,&s,&(InputState){0}); return s.recycle!=n && c.done && c.won;
}
#endif
GAME(game_descent,19,CAT_ACTION,Descent,"DEEP DESCENT","Descend five sectors. Land to reload.",
     "LS moves. RS down/R3 shoots in air. L3 jumps or confirms upgrade.",
     "Land on ledges to refill ammo. Shots slow your fall and stomps defeat foes. Pick upgrades along the way. Clear five sectors with hull left.",NULL,0,false);

