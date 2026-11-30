#include "combat.h"
enum { SAMPLE_COUNT=300, TRACKS=6, MAX_ECHOES=5, INTERVAL=600 };
typedef struct { uint8_t x,y; int8_t dx,dy; } Sample;
_Static_assert(sizeof(Sample)==4,"Echo samples must remain four bytes");
typedef struct {
    Combat combat;
    Sample track[TRACKS][SAMPLE_COUNT];
    uint8_t live[MAX_ECHOES],count,recording,energy,intervals;
    uint16_t tick,spawn;
    Vec shot_pos,shot_aim;
    bool fired;
} Echo;
static bool init(GameContext *c,void *p) {
    Echo *s=p;
    combat_init(&s->combat,6); s->energy=2; s->spawn=85;
    combat_spawn(&s->combat,&c->rng,0,1); return true;
}
static void forget(Echo *s) {
    if(s->count) {
        --s->count;
        memmove(s->live,s->live+1,s->count*sizeof s->live[0]);
    }
}
static void promote(Echo *s) {
    if(s->count==MAX_ECHOES) forget(s);
    s->live[s->count++]=s->recording;
    for(unsigned track=0;track<TRACKS;++track) {
        bool taken=false;
        for(unsigned j=0;j<s->count;++j) taken|=s->live[j]==track;
        if(!taken) { s->recording=(uint8_t)track; break; }
    }
    ++s->intervals; s->tick=0;
    if(s->intervals%2==0 && s->energy<3) ++s->energy;
}
static void sample_interval(Echo *s) {
    unsigned index=s->tick/2;
    Vec pos=s->fired?s->shot_pos:s->combat.player, aim=s->shot_aim;
    s->track[s->recording][index]=(Sample){
        (uint8_t)(pos.x+0.5f),(uint8_t)(pos.y+0.5f),
        s->fired?(int8_t)roundf(aim.x*100):0,s->fired?(int8_t)roundf(aim.y*100):0
    };
    s->fired=false;
    for(unsigned i=0;i<s->count;++i) {
        Sample old=s->track[s->live[i]][index];
        if(!old.dx && !old.dy) continue;
        Vec p=px_vec(old.x,old.y), dir=px_unit(px_vec(old.dx,old.dy));
        projectile_add(s->combat.bullets,BULLET_MAX,px_add(p,px_mul(dir,4)),
                       px_mul(dir,124),0.9f,TEAM_ECHO,1,0);
    }
}
static void update(GameContext *c,void *p,const InputState *in) {
    Echo *s=p; Combat *a=&s->combat;
    combat_move(a,in->left.axis,59,in->left.click.pressed);
    if(combat_shoot(a,in->right.axis,10,1,0,0.9f)) {
        s->fired=true; s->shot_pos=a->player; s->shot_aim=a->aim;
    }
    if(in->right.click.pressed && s->count && s->energy) { --s->energy; forget(s); }
    if(s->tick&1) sample_interval(s);
    if(px_cooldown(&s->spawn)) {
        combat_spawn(a,&c->rng,px_below(&c->rng,3),1+s->intervals/3);
        s->spawn=(uint16_t)(78-s->intervals*9);
    }
    combat_tick(a,1,13+s->intervals*2.1f,NULL,NULL);
    if(++s->tick==INTERVAL) promote(s);
    unsigned elapsed=s->intervals*INTERVAL+s->tick;
    c->stages=s->intervals;
    if(!a->hp || s->intervals==6) px_finish(c,elapsed/6+a->kills*20,a->hp>0);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Echo *s=p; (void)c;
    hud(r,"HP",s->combat.hp,NULL,0);
    px_text(r,91,1,"ECHO"); px_number(r,111,1,s->count);
    px_text(r,21,1,"SEC"); px_number(r,37,1,s->intervals*10+s->tick/60);
    px_text(r,51,1,"ENERGY"); px_number(r,77,1,s->energy);
    combat_render(&s->combat,r);
    for(unsigned i=0;i<s->count;++i) {
        Sample a=s->track[s->live[i]][s->tick/2];
        int x=a.x,y=a.y;
        px_pixel(r,x-2,y,true); px_pixel(r,x+2,y,true);
        px_pixel(r,x,y-2,true); px_pixel(r,x,y+2,true);
        px_pixel(r,x,y,true);
    }
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Echo s={0}; GameContext c={.rng={5}}; init(&c,&s);
    memset(s.combat.enemies,0,sizeof s.combat.enemies);
    s.spawn=30000; s.combat.player=px_vec(26,28);
    update(&c,&s,&(InputState){.right={.axis={1,0}}});
    for (unsigned i=1;i<599;++i) update(&c,&s,&(InputState){0});
    CHECK(!s.count && s.tick==599 && s.track[0][0].x==26 && s.track[0][0].dx==100);
    update(&c,&s,&(InputState){0});
    CHECK(s.count==1 && !s.tick && s.intervals==1);
    s.combat.player=px_vec(35,28);
    update(&c,&s,&(InputState){0});
    CHECK(!s.combat.bullets[0].life || s.combat.bullets[0].life<0);
    update(&c,&s,&(InputState){0});
    CHECK(s.combat.bullets[0].team==TEAM_ECHO && s.combat.bullets[0].life>0);
    for(unsigned i=0;i<12;++i) update(&c,&s,&(InputState){0});
    CHECK(s.combat.hp==5);
    for(unsigned i=0;i<5;++i) promote(&s);
    CHECK(s.count==5 && s.live[0]==1 && s.intervals==6);
    for(unsigned i=0;i<s.count;++i) CHECK(s.live[i]!=s.recording);
    s.intervals=5; s.tick=599;
    update(&c,&s,&(InputState){0});
    return c.done && c.won && s.count==5;
}
#endif
GAME(game_echo,24,CAT_ORIGINAL,Echo,"ECHO","Survive 60 sec. Your past shots can hit you.",
     "LS moves. RS aims/fires. L3 dash. R3 deletes oldest echo for energy.",
     "Every 10 seconds your actions become a looping echo. Its shots can hit you or foes. Delete the oldest with energy. Survive one minute.",NULL,0,false);

