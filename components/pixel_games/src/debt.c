#include "combat.h"
enum { SNAPSHOTS=60, FREEZE_LIMIT=120, DEBT_CAP=180, REWIND_COST=45 };
typedef enum { NORMAL, FREEZE, REPAY } Phase;
typedef struct { Vec p,v; uint32_t tick; } Snapshot;
typedef struct {
    Combat combat;
    Snapshot history[SNAPSHOTS];
    uint32_t time;
    uint16_t debt,frozen,spawn,dash_lock;
    uint8_t head,count;
    Phase phase;
    float spawn_time;
} TimeDebt;
static bool init(GameContext *c,void *p) {
    TimeDebt *s=p;
    combat_init(&s->combat,6); s->spawn=75;
    combat_spawn(&s->combat,&c->rng,0,1); return true;
}
static void record(TimeDebt *s) {
    s->history[s->head]=(Snapshot){s->combat.player,s->combat.velocity,s->time};
    s->head=(s->head+1)%SNAPSHOTS;
    if(s->count<SNAPSHOTS) ++s->count;
}
static bool safe(const TimeDebt *s,Vec where) {
    if(!px_box(where,px_vec(3,11),px_vec(122,50))) return false;
    for(unsigned i=0;i<ENEMY_MAX;++i)
        if(s->combat.enemies[i].hp && px_circle_hit(where,s->combat.enemies[i].p,7)) return false;
    for(unsigned i=0;i<BULLET_MAX;++i) if(s->combat.bullets[i].life>0 &&
        s->combat.bullets[i].team!=TEAM_PLAYER && px_circle_hit(where,s->combat.bullets[i].p,5)) return false;
    return true;
}
static bool rewind_player(TimeDebt *s) {
    if (s->debt>DEBT_CAP-REWIND_COST) return false;
    unsigned start=(s->head+SNAPSHOTS-s->count)%SNAPSHOTS;
    for(unsigned i=0;i<s->count;++i) {
        Snapshot snap=s->history[(start+i)%SNAPSHOTS];
        if(s->time-snap.tick>120 || s->time-snap.tick<12 || !safe(s,snap.p)) continue;
        s->combat.player=snap.p; s->combat.velocity=snap.v;
        s->dash_lock=8;
        s->debt+=REWIND_COST;
        if(s->phase==NORMAL) s->phase=REPAY;
        return true;
    }
    return false;
}
static float time_scale(TimeDebt *s,bool toggle) {
    if(s->phase==NORMAL && toggle) { s->phase=FREEZE; s->frozen=0; }
    else if(s->phase==FREEZE && toggle) s->phase=s->debt?REPAY:NORMAL;
    if(s->phase==FREEZE) {
        ++s->debt; ++s->frozen;
        if(s->debt==DEBT_CAP || s->frozen==FREEZE_LIMIT) s->phase=REPAY;
        return 0;
    }
    if(s->phase==REPAY) {
        if(s->debt) {
            if(!--s->debt) s->phase=NORMAL;
            return 2;
        }
        s->phase=NORMAL;
    }
    return 1;
}
static void update(GameContext *c,void *p,const InputState *in) {
    TimeDebt *s=p; Combat *a=&s->combat;
    if(in->right.click.pressed) rewind_player(s);
    float scale=time_scale(s,in->left.click.pressed);
    if(s->dash_lock) {
        --s->dash_lock;
        if(a->fire) --a->fire;
        if(a->guard) --a->guard;
        a->player=bounded(px_add(a->player,px_mul(a->velocity,GAME_DT)),3);
        a->velocity=px_mul(a->velocity,0.9f);
    } else combat_move(a,in->left.axis,57,false);
    combat_shoot(a,in->right.axis,11,1,0,0.9f);
    unsigned wave=s->time/900;
    s->spawn_time+=scale;
    if(s->spawn_time>=s->spawn) {
        s->spawn_time-=s->spawn;
        s->spawn=(uint16_t)(78-7*wave);
        combat_spawn(a,&c->rng,px_below(&c->rng,3),1+wave/3);
    }
    combat_tick(a,scale,13+wave*2.6f,NULL,NULL);
    if(++s->time%2==0) record(s);
    c->stages=(uint16_t)wave;
    if(!a->hp || s->time>=5400) px_finish(c,s->time/6+a->kills*15,a->hp>0);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const TimeDebt *s=p; (void)c;
    hud(r,"HP",s->combat.hp,"SEC",s->time/60);
    px_text(r,19,1,s->phase==FREEZE?"FREEZE":s->phase==REPAY?"REPAY":"NORMAL");
    px_text(r,47,1,"DEBT"); px_number(r,64,1,s->debt);
    combat_render(&s->combat,r);
    px_rect(r,101,1,26,5); px_hline(r,102,3,s->debt*24/DEBT_CAP);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    TimeDebt s={0}; GameContext c={.rng={44}}; init(&c,&s);
    for(unsigned i=0;i<120;++i) CHECK(time_scale(&s,i==0)==0);
    CHECK(s.phase==REPAY && s.debt==120);
    for(unsigned i=0;i<120;++i) CHECK(time_scale(&s,true)==2);
    CHECK(s.phase==NORMAL && !s.debt && time_scale(&s,false)==1);
    for(unsigned i=1;i<=90;++i) {
        s.time=i*2; s.combat.player=px_vec(10+i,34); record(&s);
    }
    CHECK(s.count==60 && s.head==30);
    s.combat.enemies[0]=(Enemy){.p={41,34},.hp=1};
    s.combat.hp=3; s.combat.kills=11;
    CHECK(rewind_player(&s) && s.combat.player.x>48 && s.combat.player.x<55);
    CHECK(s.phase==REPAY && s.debt==REWIND_COST && s.combat.hp==3 && s.combat.kills==11);
    s.time=5399; update(&c,&s,&(InputState){0});
    return c.done && c.won;
}
#endif
GAME(game_debt,28,CAT_ORIGINAL,TimeDebt,"TIME DEBT","Survive 90 sec. Frozen time comes back at 2x.",
     "LS moves. RS aims/fires. L3 freeze. R3 rewinds your position.",
     "Freeze builds time debt that runs enemies at 2X. Rewind restores only position and speed and adds debt. Survive 90 seconds.",NULL,0,false);

