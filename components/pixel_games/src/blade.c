#include "game.h"
typedef enum { IDLE,WINDUP,ACTIVE,RECOVERY,STAGGER,DEAD,DODGE,PARRY } Phase;
typedef struct { Phase phase; uint16_t timer; float x; int8_t face; uint8_t hp; bool connected; } Actor;
typedef struct {
    Actor player,boss;
    uint8_t boss_id,pattern,posture,combo;
    bool heavy,wave,phase_two;
    float wave_x,wave_v;
    uint16_t between,parry_wait;
    uint32_t tick_start;
} Blade;
static const char *const names[]={"GUARDIAN","DUELIST","SENTINEL"};
static void change(Actor *a,Phase phase,unsigned ticks) {
    a->phase=phase; a->timer=(uint16_t)ticks; a->connected=false;
}
static void start(Blade *s) {
    s->player=(Actor){.phase=IDLE,.x=38,.face=1,.hp=5};
    s->boss=(Actor){.phase=IDLE,.timer=35,.x=90,.face=-1,.hp=(uint8_t)(6+2*s->boss_id)};
    s->posture=0; s->pattern=0; s->combo=0; s->parry_wait=0; s->phase_two=s->wave=false; s->between=100;
}
static bool init(GameContext *c,void *p) {
    Blade *s=p;
    s->boss_id=c->record.stages<3?(uint8_t)c->record.stages:0;
    c->stages=s->boss_id; start(s); return true;
}
static void finish_boss(GameContext *c,Blade *s) {
    change(&s->boss,DEAD,0);
    px_checkpoint(c,s->boss_id+1);
    if(s->boss_id==2) px_finish(c,1000+(uint32_t)px_clamp(36000-(c->ticks-s->tick_start),0,36000)/60,true);
    else s->between=70;
}
static bool parry(Blade *s) {
    if(s->player.phase!=PARRY || s->heavy) return false;
    s->posture+=2;
    change(&s->player,RECOVERY,10);
    change(&s->boss,STAGGER,s->posture>=6?115:29);
    s->wave=false;
    return true;
}
static void hit_player(GameContext *c,Blade *s) {
    Actor *p=&s->player;
    if(p->phase==DODGE && p->timer>4) return;
    if(parry(s)) return;
    if(p->phase==STAGGER || p->phase==DEAD) return;
    if(!--p->hp) {
        change(p,DEAD,0); px_finish(c,s->boss_id*200+s->posture*20,false);
    } else change(p,STAGGER,29);
}
static void swing(GameContext *c,Blade *s) {
    Actor *p=&s->player,*b=&s->boss;
    float rel=b->x-p->x;
    if(p->connected || p->face*rel<0 || fabsf(rel)>17 || b->phase==DEAD) return;
    p->connected=true;
    if(s->posture>=6 || !--b->hp) finish_boss(c,s);
    else if(b->phase!=ACTIVE && b->phase!=WINDUP) change(b,STAGGER,15);
}
static void telegraph(Blade *s,bool chained) {
    Actor *b=&s->boss;
    s->heavy=chained?false:(s->boss_id==2 ? s->pattern%3==2 : s->pattern%4==3);
    unsigned windup=chained?24:s->boss_id==0?39:s->boss_id==1?32:s->phase_two?31:37;
    change(b,WINDUP,windup);
    b->face=s->player.x<b->x?-1:1;
    if(!chained) {
        s->combo=s->boss_id==1?(uint8_t)(1+s->pattern%3):0;
        ++s->pattern;
    }
}
static void boss(GameContext *c,Blade *s) {
    Actor *b=&s->boss,*p=&s->player;
    if(b->timer) --b->timer;
    switch(b->phase) {
    case IDLE:
        b->face=p->x<b->x?-1:1;
        if(s->boss_id==2 && b->hp<=5) s->phase_two=true;
        if(b->timer) break;
        if(fabsf(p->x-b->x)<(s->phase_two?51:19)) telegraph(s,false);
        else b->x+=b->face*(s->boss_id==0?0.29f:0.38f);
        break;
    case WINDUP:
        if(!b->timer) {
            change(b,ACTIVE,11);
            if(s->heavy && s->phase_two) {
                s->wave=true; s->wave_x=b->x; s->wave_v=b->face*1.45f;
            }
        }
        break;
    case ACTIVE:
        if(s->heavy) b->x=px_clamp(b->x+b->face*0.86f,8,119);
        if(!b->connected && fabsf(p->x-b->x)<(s->heavy?23:16) && (p->x-b->x)*b->face>=0) {
            b->connected=true; hit_player(c,s);
        }
        if(b->phase==ACTIVE && !b->timer) change(b,RECOVERY,s->heavy?33:19);
        break;
    case RECOVERY:
        if(!b->timer) {
            if(s->combo && fabsf(p->x-b->x)<24) { --s->combo; telegraph(s,true); }
            else change(b,IDLE,12);
        }
        break;
    case STAGGER:
        if(!b->timer) { if(s->posture>=6) s->posture=3; change(b,IDLE,15); }
        break;
    default: break;
    }
    if(s->wave) {
        s->wave_x+=s->wave_v;
        if(fabsf(s->wave_x-p->x)<4) { hit_player(c,s); s->wave=false; }
        if(s->wave_x<3 || s->wave_x>124) s->wave=false;
    }
}
static void update(GameContext *c,void *state,const InputState *in) {
    Blade *s=state; Actor *p=&s->player,*b=&s->boss;
    if(s->between) {
        if(!--s->between && b->phase==DEAD) { ++s->boss_id; start(s); }
        return;
    }
    px_cooldown(&s->parry_wait);
    if(p->timer) --p->timer;
    switch(p->phase) {
    case IDLE: {
        float dx=in->left.axis.x;
        if(fabsf(dx)>0.2f) p->face=dx>0?1:-1;
        if(in->left.click.pressed) change(p,DODGE,18);
        else if(in->right.click.pressed && !s->parry_wait) {
            s->parry_wait=32; change(p,PARRY,9);
        } else if(in->right.edge && px_dx[in->right.dir]) {
            p->face=px_dx[in->right.dir];
            change(p,WINDUP,6);
        } else {
            float next=px_clamp(p->x+dx*0.89f,5,122);
            if(fabsf(next-b->x)>=6 || fabsf(next-b->x)>fabsf(p->x-b->x)) p->x=next;
        }
        break;
    }
    case WINDUP: if(!p->timer) change(p,ACTIVE,7); break;
    case ACTIVE: swing(c,s); if(!p->timer) change(p,RECOVERY,13); break;
    case DODGE:
        p->x=px_clamp(p->x+p->face*(p->timer>5?1.8f:0.65f),5,122);
        if(!p->timer) change(p,RECOVERY,10);
        break;
    case STAGGER: case PARRY: case RECOVERY:
        if(!p->timer) change(p,IDLE,0);
        break;
    default: break;
    }
    if(!c->done && b->phase!=DEAD) boss(c,s);
}
static void render(const GameContext *c,const void *state,Renderer *r) {
    const Blade *s=state; (void)c;
    const Actor *p=&s->player,*b=&s->boss;
    px_text(r,2,1,"HP"); px_text(r,48,1,names[s->boss_id]);
    px_rect(r,15,1,25,5); px_hline(r,16,3,p->hp*4);
    px_rect(r,91,1,35,5); px_hline(r,92,3,b->hp*3);
    px_text(r,2,10,"POSTURE"); px_rect(r,33,10,26,5); px_hline(r,34,12,s->posture*4);
    px_hline(r,0,55,128);
    int x=(int)p->x,y=(int)b->x;
    px_circle(r,x,40,2,true); px_vline(r,x,42,10);
    px_line(r,x,49,x-3,54); px_line(r,x,49,x+3,54);
    px_circle(r,y,33,4,b->phase!=WINDUP); px_rect(r,y-4,38,9,13);
    px_line(r,y-3,49,y-6,54); px_line(r,y+3,49,y+6,54);
    if(p->phase==PARRY) px_rect(r,x-5,37,11,15);
    if(p->phase==ACTIVE) px_line(r,x,43,x+p->face*16,40);
    if(p->phase==DODGE) px_hline(r,x-p->face*8,48,6);
    if(b->phase==WINDUP) {
        px_text(r,y-1,22,s->heavy?"X":"!");
        px_line(r,y,42,y-b->face*11,32);
        px_text(r,2,58,s->heavy?"X DODGE":"! PARRY");
    }
    if(b->phase==ACTIVE) px_line(r,y,42,y+b->face*15,43);
    if(s->wave) px_triangle(r,(int)s->wave_x-4,54,(int)s->wave_x+4,54,(int)s->wave_x,48);
    if(s->posture>=6) px_text(r,2,58,"SLASH TO FINISH");
    if(s->between) px_text(r,50,22,b->phase==DEAD?"FALLEN":"READY");
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Blade s={0}; GameContext c={0}; init(&c,&s);
    Actor *p=&s.player,*b=&s.boss;
    p->x=48; b->x=62; b->hp=6;
    change(p,ACTIVE,7); swing(&c,&s); swing(&c,&s); CHECK(b->hp==5);
    s.posture=4; change(p,PARRY,7); CHECK(parry(&s) && b->phase==STAGGER && s.posture==6);
    change(p,DODGE,6); hit_player(&c,&s); CHECK(p->hp==5);
    change(p,DODGE,3); hit_player(&c,&s); CHECK(p->hp==4);
    s.boss_id=2; change(b,IDLE,0);
    boss(&c,&s); CHECK(s.phase_two && b->phase==WINDUP);
    unsigned n=b->timer;
    for(unsigned i=1;i<n;++i) { boss(&c,&s); CHECK(b->phase==WINDUP); }
    boss(&c,&s); CHECK(b->phase==ACTIVE);
    s.posture=6; change(p,ACTIVE,7);
    p->face=1; swing(&c,&s);
    return c.won && c.done && c.stages==3;
}
#endif
GAME(game_blade,26,CAT_ORIGINAL,Blade,"BLADE","Defeat Guardian, Duelist and Sentinel.",
     "LS moves. RS flick slashes. L3 dodge. R3 parry ! attacks. Dodge X.",
     "Parry ! strikes to break posture. Dodge X strikes. Slash a staggered boss to finish it. Defeat all three bosses.",NULL,0,false);

