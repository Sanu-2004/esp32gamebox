#include "combat.h"
typedef struct { Combat combat; uint8_t room,wait; bool manual; float advanced; } Stilltime;
static const Vec positions[]={{21,22},{102,48},{111,20},{20,54},{64,15},{54,55}};
static void room(Stilltime *s) {
    unsigned hp=s->combat.hp;
    combat_init(&s->combat,hp);
    for(unsigned i=0;i<(unsigned)s->room+2;++i) {
        unsigned idx=(i+s->room)%6;
        s->combat.enemies[i]=(Enemy){positions[idx],{0,0},0.5f+i*0.15f,1,(uint8_t)((i+s->room)%3)};
    }
    s->wait=38;
}
static bool init(GameContext *c,void *p) {
    Stilltime *s=p; (void)c; s->combat.hp=3; room(s); return true;
}
static float scale(const InputState *in,bool shot,bool dodging) {
    return px_len2(in->left.axis)>0.04f || px_len2(in->right.axis)>0.12f ||
           shot || dodging ? 1 : 0.05f;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Stilltime *s=p; Combat *a=&s->combat;
    if (s->wait) { --s->wait; return; }
    if (in->right.click.pressed) s->manual=!s->manual;
    combat_move(a,in->left.axis,47,in->left.click.pressed);
    Vec aim=in->right.axis;
    if(s->manual && in->right.edge && px_len2(aim)<=0.12f)
        aim=px_vec(px_dx[in->right.dir],px_dy[in->right.dir]);
    bool shot=false;
    if(!s->manual || in->right.edge)
        shot=combat_shoot(a,aim,15,1,0,1.25f);
    float time=scale(in,shot,a->dash>107);
    s->advanced+=time;
    combat_tick(a,time,21+s->room*2,NULL,NULL);
    if (!a->hp) px_finish(c,s->room*100,false);
    else if (!combat_count(a)) {
        c->stages=++s->room;
        if(s->room==5) px_finish(c,500+(uint32_t)px_clamp(3600-s->advanced,0,3600)/30,true);
        else room(s);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Stilltime *s=p; (void)c;
    hud(r,"ROOM",s->room+1,"HP",s->combat.hp);
    px_text(r,34,1,s->manual?"SINGLE":"AUTO"); combat_render(&s->combat,r);
    if(s->wait) px_text(r,53,54,"READY");
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Stilltime s={0}; GameContext c={0}; init(&c,&s); s.wait=0;
    CHECK(scale(&(InputState){0},false,false)==0.05f);
    CHECK(scale(&(InputState){.left={.axis={1,0}}},false,false)==1);
    Vec start=px_vec(10,35);
    projectile_add(s.combat.bullets,BULLET_MAX,start,px_vec(60,0),2,TEAM_HOSTILE,1,0);
    update(&c,&s,&(InputState){0});
    CHECK(s.combat.bullets[0].p.x>10.04f && s.combat.bullets[0].p.x<10.06f);
    update(&c,&s,&(InputState){.left={.axis={0,1}}});
    CHECK(s.combat.bullets[0].p.x>11.04f && s.combat.bullets[0].p.x<11.06f);
    update(&c,&s,&(InputState){.right={.dir=DIR_RIGHT,.edge=true,.click={.pressed=true}}});
    CHECK(s.manual && s.combat.bullets[1].life>0 && s.combat.bullets[1].team==TEAM_PLAYER);
    s.room=4; memset(s.combat.enemies,0,sizeof s.combat.enemies);
    update(&c,&s,&(InputState){0}); return c.done && c.won;
}
#endif
GAME(game_still,22,CAT_ACTION,Stilltime,"STILLTIME","Clear five rooms. The world slows when you stop.",
     "LS moves. RS aims/fires. L3 dodge. R3 toggles flick fire.",
     "Stand still to slow enemies and shots. Moving or aiming brings them back to full speed. Dodge incoming fire. Clear all five rooms.",NULL,0,false);

