#include "combat.h"
typedef struct { Combat combat; uint16_t spawn; uint8_t bombs; uint32_t time; } VectorArena;
static bool init(GameContext *c,void *p) {
    VectorArena *s=p;
    combat_init(&s->combat,5); s->bombs=3;
    combat_spawn(&s->combat,&c->rng,0,1); return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    VectorArena *s=p; Combat *a=&s->combat;
    unsigned wave=s->time/720;
    if (px_cooldown(&s->spawn)) {
        combat_spawn(a,&c->rng,px_below(&c->rng,wave?3:2),1+wave/3);
        s->spawn=(uint16_t)(58-6*wave);
    }
    combat_move(a,in->left.axis,64,in->left.click.pressed);
    combat_shoot(a,in->right.axis,8,1,0,0.95f);
    if (s->bombs && in->right.click.pressed) {
        --s->bombs; a->guard=45;
        for(unsigned i=0;i<ENEMY_MAX;++i)
            if(a->enemies[i].hp && px_circle_hit(a->player,a->enemies[i].p,31)) {
                a->enemies[i].hp=0; ++a->kills;
            }
        for(unsigned i=0;i<BULLET_MAX;++i)
            if(a->bullets[i].team==TEAM_HOSTILE) a->bullets[i].life=0;
    }
    combat_tick(a,1,17+wave*2,NULL,NULL);
    ++s->time;
    c->stages=(uint16_t)wave;
    if (!a->hp || s->time>=3600) px_finish(c,a->kills*15+s->time/60,a->hp>0);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const VectorArena *s=p; (void)c;
    hud(r,"HP",s->combat.hp,"KILLS",s->combat.kills);
    px_text(r,27,1,"BOMB"); px_number(r,45,1,s->bombs);
    combat_render(&s->combat,r);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    VectorArena s={0}; GameContext c={.rng={23}}; init(&c,&s);
    Combat *a=&s.combat;
    for(unsigned i=1;i<ENEMY_MAX;++i) CHECK(combat_spawn(a,&c.rng,1,1));
    CHECK(!combat_spawn(a,&c.rng,0,1));
    for(unsigned i=0;i<ENEMY_MAX;++i) CHECK(!px_circle_hit(a->enemies[i].p,a->player,26));
    CHECK(!combat_shoot(a,px_vec(0.2f,0),8,1,0,1) && combat_shoot(a,px_vec(0,-1),8,1,0,1));
    CHECK(a->bullets[0].v.y<0 && !combat_shoot(a,px_vec(0,1),8,1,0,1));
    combat_move(a,px_vec(1,0),60,true);
    a->enemies[0].p=a->player; combat_tick(a,1,16,NULL,NULL);
    CHECK(a->hp==5 && a->guard);
    s.time=3599; update(&c,&s,&(InputState){0}); return c.done && c.won;
}
#endif
GAME(game_vector,18,CAT_ACTION,VectorArena,"VECTOR ARENA","Survive 60 seconds of escalating attacks.",
     "LS moves. RS aims/fires. L3 dash. R3 limited bomb.",
     "Survive one minute. Keep moving and aim separately. Dash through danger, or use one of three bombs. Kills increase your score.",NULL,0,false);

