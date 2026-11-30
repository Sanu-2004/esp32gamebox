#include "combat.h"
enum { XP_MAX=22, UPGRADES=6 };
typedef struct { Vec p; uint16_t value; } Gem;
typedef struct {
    Combat combat;
    Gem gems[XP_MAX];
    uint16_t xp,need,spawn,special;
    uint8_t level,upgrades[UPGRADES],choices[3],cursor;
    uint32_t lived;
    bool choosing,confirm_armed;
} Horde;
static const char *const options[]={"DAMAGE","FIRE RATE","MOVE SPEED","PIERCING","RANGE","HEAL / MAX HP"};
static bool init(GameContext *c,void *p) {
    Horde *s=p; combat_init(&s->combat,5); s->level=1; s->need=4;
    combat_spawn(&s->combat,&c->rng,0,1);
    return true;
}
static void drop(void *arg,Vec p,unsigned kind) {
    Horde *s=arg;
    unsigned nearest=0; float best=1e9f;
    for(unsigned i=0;i<XP_MAX;++i) {
        Gem *g=&s->gems[i];
        if (!g->value) { *g=(Gem){p,(uint16_t)(1+kind)}; return; }
        float d=px_len2(px_sub(g->p,p));
        if(d<best) { nearest=i; best=d; }
    }
    unsigned count=s->gems[nearest].value+1u+kind;
    s->gems[nearest].value=(uint16_t)(count<=UINT16_MAX?count:UINT16_MAX);
}
static void choose(GameContext *c,Horde *s) {
    unsigned first=px_below(&c->rng,UPGRADES);
    for(unsigned i=0;i<3;++i) s->choices[i]=(uint8_t)((first+i*2)%UPGRADES);
    s->cursor=0; s->choosing=true; s->confirm_armed=false;
}
static void apply(Horde *s) {
    unsigned u=s->choices[s->cursor];
    if(s->upgrades[u]<20) ++s->upgrades[u];
    if(u==5) {
        unsigned next=s->combat.hp+3u;
        unsigned max=5u+s->upgrades[u];
        s->combat.hp=(uint8_t)(next<max?next:max);
    }
    ++s->level; s->choosing=false;
    s->xp-=s->need; s->need+=2;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Horde *s=p; Combat *a=&s->combat;
    if (s->choosing) {
        if(stepped(in->left)) s->cursor=(uint8_t)((s->cursor+3+px_dy[in->left.dir])%3);
        if(!in->left.click.held && !in->left.click.pressed) s->confirm_armed=true;
        if(s->confirm_armed && in->left.click.pressed) apply(s);
        return;
    }
    combat_move(a,in->left.axis,51+3*s->upgrades[2],in->left.click.pressed);
    Vec aim=in->right.axis;
    if(px_len2(aim)<=0.12f) {
        float best=1e9f;
        for(unsigned i=0;i<ENEMY_MAX;++i) if(a->enemies[i].hp) {
            Vec rel=px_sub(a->enemies[i].p,a->player);
            float d=px_len2(rel);
            if(d<best) { best=d; aim=px_unit(rel); }
        }
    }
    unsigned fire_rate=(unsigned)px_clamp(21-s->upgrades[1]*2,5,21);
    combat_shoot(a,aim,fire_rate,1+s->upgrades[0],s->upgrades[3],0.44f+s->upgrades[4]*0.1f);
    unsigned phase=s->lived/1800;
    if (px_cooldown(&s->spawn)) {
        combat_spawn(a,&c->rng,phase?px_below(&c->rng,3):0,1+phase/3);
        s->spawn=(uint16_t)(75-phase*6);
    }
    if(px_cooldown(&s->special) && in->right.click.pressed) {
        for(unsigned i=0;i<8;++i) {
            Vec v=heading_vec(i*PI_F/4);
            projectile_add(a->bullets,BULLET_MAX,px_add(a->player,px_mul(v,4)),px_mul(v,99),
                           0.6f,TEAM_PLAYER,2+s->upgrades[0],1);
        }
        s->special=360;
    }
    combat_tick(a,1,12+phase*1.9f,drop,s);
    for(unsigned i=0;i<XP_MAX;++i) if(s->gems[i].value &&
       px_circle_hit(a->player,s->gems[i].p,6)) {
        unsigned xp=s->xp+s->gems[i].value;
        s->xp=(uint16_t)(xp<UINT16_MAX?xp:UINT16_MAX); s->gems[i].value=0;
    }
    ++s->lived;
    c->stages=(uint16_t)phase;
    if(!a->hp || s->lived>=18000) px_finish(c,a->kills*10+s->lived/60,a->hp>0);
    else if(s->xp>=s->need) choose(c,s);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Horde *s=p; (void)c;
    hud(r,"HP",s->combat.hp,"SEC",s->lived/60);
    px_text(r,29,1,"LV"); px_number(r,42,1,s->level);
    if(s->choosing) {
        for(unsigned i=0;i<3;++i) {
            if(s->cursor==i) px_text(r,7,15+10*(int)i,">");
            px_text(r,16,15+10*(int)i,options[s->choices[i]]);
        }
        px_text(r,7,52,"LS SELECT   L3 CONFIRM"); return;
    }
    combat_render(&s->combat,r);
    for(unsigned i=0;i<XP_MAX;++i) if(s->gems[i].value) {
        Vec q=s->gems[i].p; px_rect(r,(int)q.x-1,(int)q.y-1,3,3);
    }
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Horde s={0}; GameContext c={0}; init(&c,&s);
    for(unsigned i=0;i<XP_MAX+1;++i) drop(&s,px_vec((float)i,20),0);
    unsigned xp=0; for(unsigned i=0;i<XP_MAX;++i) xp+=s.gems[i].value;
    CHECK(xp==XP_MAX+1);
    s.xp=s.need; choose(&c,&s); s.choices[0]=5; s.combat.hp=2;
    update(&c,&s,&(InputState){.left={.click={.held=true,.pressed=true}}}); CHECK(s.choosing);
    update(&c,&s,&(InputState){0});
    update(&c,&s,&(InputState){.left={.click={.held=true,.pressed=true}}});
    CHECK(!s.choosing && s.combat.hp==5 && s.level==2 && s.lived==0);
    s.lived=17999; update(&c,&s,&(InputState){0});
    return c.done && c.won && s.level==2;
}
#endif
GAME(game_horde,20,CAT_ACTION,Horde,"HORDE SURVIVOR","Survive five minutes. Collect gems and upgrade.",
     "LS moves. Auto-fire, RS overrides aim. L3 dash/pick. R3 burst.",
     "Collect XP from defeated enemies and pick upgrades. Auto-fire aims at the nearest foe. Keep moving and survive five minutes.",NULL,0,false);

