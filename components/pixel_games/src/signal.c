#include "combat.h"
enum { W=3,H=3,ROOMS=W*H,DOCK=4,UPGRADES=3,BANK_MASK=1023 };
typedef enum { PATROL, CHASE, ATTACK } Tactic;
typedef struct {
    Vec p,home;
    uint8_t hp, wait;
    Tactic tactic;
} Drone;
typedef struct { uint8_t x,y,w,h; } Barrier;
typedef struct {
    uint8_t doors,loot,supply;
    Vec cargo;
    Barrier wall[2];
    Drone enemies[2];
} Room;
typedef struct {
    Room rooms[ROOMS];
    Projectile rounds[16];
    Vec p,aim,drift;
    float battery;
    uint16_t bank,carried,guard,dash,fire;
    uint8_t room,hp,ammo,bags,expedition,choice,up[UPGRADES];
    bool preparing;
} Signal;
static const char *const upgrades[]={"HULL +1","BATTERY +20","BAG +1"};
static const uint8_t prices[]={9,7,8};
static unsigned bit(Direction d) { return 1u<<(d-1); }
static Direction opposite(Direction d) { return (Direction)((d+1)%4+1); }
static bool edge(void *arg,int at,Direction d,int next) {
    Signal *s=arg; (void)next; return (s->rooms[at].doors&bit(d))!=0;
}
static void map(GameContext *c,Signal *s) {
    uint16_t stack[ROOMS]={DOCK}; unsigned n=1,visited=1u<<DOCK;
    while(n) {
        int at=stack[n-1]; Direction options[4]; unsigned count=0;
        for (Direction d=DIR_UP;d<=DIR_LEFT;++d) {
            int next=px_neighbor(at,d,W,H);
            if(next>=0 && !(visited&(1u<<next))) options[count++]=d;
        }
        if(!count) { --n; continue; }
        Direction d=options[px_below(&c->rng,count)];
        int next=px_neighbor(at,d,W,H);
        s->rooms[at].doors|=(uint8_t)bit(d);
        s->rooms[next].doors|=(uint8_t)bit(opposite(d));
        visited|=1u<<next; stack[n++]=(uint16_t)next;
    }
    for(int at=0;at<ROOMS;++at)
        for(Direction d=DIR_RIGHT;d<=DIR_DOWN;++d) {
            int next=px_neighbor(at,d,W,H);
            if(next>=0 && px_below(&c->rng,3)==0) {
                s->rooms[at].doors|=(uint8_t)bit(d); s->rooms[next].doors|=(uint8_t)bit(opposite(d));
            }
        }
    for(unsigned i=0;i<ROOMS;++i) {
        if(i==DOCK) continue;
        Room *r=&s->rooms[i];
        unsigned depth=(unsigned)(abs((int)(i%W)-1)+abs((int)(i/W)-1));
        r->loot=(uint8_t)(2+2*depth+px_below(&c->rng,4));
        r->cargo=px_vec(39+px_below(&c->rng,46),37);
        r->supply=(uint8_t)(1+px_below(&c->rng,3));
        r->wall[0]=(Barrier){30,15,(uint8_t)(8+px_below(&c->rng,17)),12};
        r->wall[1]=(Barrier){(uint8_t)(79+px_below(&c->rng,14)),46,12,11};
        r->enemies[0]=(Drone){{26,40},{26,40},(uint8_t)(1+s->expedition),46,PATROL};
        if(depth>=2 || s->expedition>=1)
            r->enemies[1]=(Drone){{106,32},{106,32},(uint8_t)(1+s->expedition),62,PATROL};
    }
}
static unsigned capacity(const Signal *s) { return 4u+s->up[2]; }
static unsigned target(const Signal *s) { return 9u+3u*s->expedition; }
static bool init(GameContext *c,void *p) {
    Signal *s=p;
    s->bank=c->record.progress&BANK_MASK;
    for(unsigned i=0;i<UPGRADES;++i) s->up[i]=(uint8_t)((c->record.progress>>(10+2*i))&3);
    s->expedition=c->record.stages>=3?2:(uint8_t)c->record.stages;
    s->room=DOCK; s->p=px_vec(64,37); s->aim=px_vec(1,0);
    s->preparing=s->bank>0;
    for(unsigned i=0;i<s->expedition*5u;++i) px_random(&c->rng);
    map(c,s);
    s->battery=100+s->up[1]*20; s->hp=4+s->up[0]; s->ammo=24;
    return true;
}
static bool buy(Signal *s,unsigned selected) {
    if(selected>=UPGRADES || s->up[selected]>=3) return false;
    unsigned cost=prices[selected]+s->up[selected]*4;
    if(s->bank<cost) return false;
    s->bank=(uint16_t)(s->bank-cost); ++s->up[selected];
    s->hp=4+s->up[0]; s->battery=100+s->up[1]*20;
    return true;
}
static bool solid(const Room *r,Vec p,float radius) {
    for(unsigned i=0;i<2;++i) {
        Barrier b=r->wall[i];
        if(b.w && px_box(p,px_vec(b.x-radius,b.y-radius),px_vec(b.w+2*radius,b.h+2*radius)))
            return true;
    }
    return false;
}
static Direction threshold(Vec pos) {
    if(pos.y<11 && fabsf(pos.x-64)<11) return DIR_UP;
    if(pos.y>60 && fabsf(pos.x-64)<11) return DIR_DOWN;
    if(pos.x<3 && fabsf(pos.y-36)<9) return DIR_LEFT;
    if(pos.x>124 && fabsf(pos.y-36)<9) return DIR_RIGHT;
    return DIR_NONE;
}
static void travel(Signal *s,Vec move) {
    Room *r=&s->rooms[s->room];
    Vec next=px_add(s->p,move);
    Direction d=threshold(next);
    if(d && edge(s,s->room,d,0)) {
        int destination=px_neighbor(s->room,d,W,H);
        if(destination>=0) {
            s->room=(uint8_t)destination;
            if(d==DIR_UP) next.y=58;
            if(d==DIR_DOWN) next.y=13;
            if(d==DIR_LEFT) next.x=122;
            if(d==DIR_RIGHT) next.x=5;
            s->p=next;
            memset(s->rounds,0,sizeof s->rounds);
            return;
        }
    }
    next=bounded(next,3);
    if(!solid(r,px_vec(next.x,s->p.y),2)) s->p.x=next.x;
    if(!solid(r,px_vec(s->p.x,next.y),2)) s->p.y=next.y;
}
static void interact(GameContext *c,Signal *s) {
    if(c->done) return;
    Room *r=&s->rooms[s->room];
    if(s->room==DOCK && s->carried>=target(s) && px_circle_hit(s->p,px_vec(64,37),10)) {
        unsigned bank=s->bank+s->carried;
        s->bank=(uint16_t)(bank>BANK_MASK?BANK_MASK:bank);
        c->record.progress=s->bank;
        for(unsigned i=0;i<UPGRADES;++i) c->record.progress|=(uint16_t)(s->up[i]<<(10+i*2));
        c->progress_changed=true;
        c->stages=s->expedition+1;
        px_finish(c,100*c->stages+s->carried*20+(unsigned)s->battery,true);
        s->carried=0; s->bags=0;
    } else if(r->loot && s->bags<capacity(s) && px_circle_hit(s->p,r->cargo,7)) {
        s->carried+=r->loot; r->loot=0; ++s->bags;
    } else if(r->supply && px_circle_hit(s->p,px_vec(99,20),8)) {
        if(r->supply==1) s->ammo+=10;
        else if(r->supply==2) s->battery=px_clamp(s->battery+22,0,100+s->up[1]*20);
        else if(s->hp<4+s->up[0]) ++s->hp;
        r->supply=0;
    }
}
static void drone(Signal *s,Room *r,Drone *e,uint32_t ticks) {
    if(!e->hp) return;
    Vec diff=px_sub(s->p,e->p); float distance=px_len2(diff);
    Vec direction=px_unit(diff);
    if(distance<31*31) e->tactic=ATTACK;
    else if(distance<53*53) e->tactic=CHASE;
    else e->tactic=PATROL;
    if(e->wait) --e->wait;
    if(e->tactic==ATTACK && !e->wait) {
        projectile_add(s->rounds,16,e->p,px_mul(direction,58+s->expedition*8),1.4f,TEAM_HOSTILE,1,0);
        e->wait=70;
    }
    if(e->tactic==PATROL) direction=px_unit(px_sub(px_add(e->home,
        px_vec(9*sinf(ticks*0.017f),4*cosf(ticks*0.021f))),e->p));
    if(e->tactic==ATTACK && distance<13*13) direction=px_mul(direction,-0.6f);
    Vec next=bounded(px_add(e->p,px_mul(direction,(16+s->expedition*4)*GAME_DT)),3);
    if(!solid(r,px_vec(next.x,e->p.y),2)) e->p.x=next.x;
    if(!solid(r,px_vec(e->p.x,next.y),2)) e->p.y=next.y;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Signal *s=p;
    if(s->preparing) {
        if(stepped(in->left)) s->choice=(uint8_t)((s->choice+3+px_dy[in->left.dir])%3);
        if(in->left.click.pressed) buy(s,s->choice);
        if(in->right.click.pressed) s->preparing=false;
        return;
    }
    if(px_len2(in->right.axis)>0.12f) s->aim=px_unit(in->right.axis);
    if(px_cooldown(&s->dash) && in->right.click.pressed && s->battery>=4) {
        Vec direction=px_len2(in->left.axis)>0.12f?px_unit(in->left.axis):s->aim;
        s->dash=140; s->guard=30; s->drift=px_mul(direction,130); s->battery-=4;
    }
    px_cooldown(&s->guard);
    travel(s,px_mul(s->dash>128?s->drift:px_mul(in->left.axis,57),GAME_DT));
    if(px_cooldown(&s->fire) && s->ammo && px_len2(in->right.axis)>0.12f &&
       projectile_add(s->rounds,16,s->p,px_mul(s->aim,127),1,TEAM_PLAYER,1,0)) {
        s->fire=11; --s->ammo;
    }
    if(in->left.click.pressed) interact(c,s);
    if(c->done) return;
    Room *r=&s->rooms[s->room];
    for(unsigned i=0;i<2;++i) drone(s,r,&r->enemies[i],c->ticks);
    for(unsigned i=0;i<16;++i) {
        Projectile *b=&s->rounds[i]; if(b->life<=0) continue;
        Vec old=b->p; b->p=px_add(b->p,px_mul(b->v,GAME_DT)); b->life-=GAME_DT;
        if(solid(r,b->p,0) || !px_box(b->p,px_vec(0,8),px_vec(128,56))) { b->life=0; continue; }
        if(b->team==TEAM_HOSTILE && px_segment_hit(old,b->p,s->p,3)) {
            if(!s->guard && s->hp) { --s->hp; s->guard=55; }
            b->life=0;
        }
        if(b->team==TEAM_PLAYER) for(unsigned j=0;j<2;++j) {
            Drone *e=&r->enemies[j];
            if(e->hp && px_segment_hit(old,b->p,e->p,4)) {
                --e->hp; b->life=0; break;
            }
        }
    }
    if(s->room!=DOCK) s->battery=px_clamp(s->battery-(s->dash>128?0.045f:0.019f),0,160);
    if(!s->hp || !s->battery) px_finish(c,0,false);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Signal *s=p; (void)c;
    if(s->preparing) {
        hud(r,"BANK",s->bank,"RUN",s->expedition+1);
        for(unsigned i=0;i<UPGRADES;++i) {
            int y=12+9*(int)i;
            if(i==s->choice) px_text(r,2,y,">");
            px_text(r,10,y,upgrades[i]);
            if(s->up[i]==3) px_text(r,70,y,"MAX");
            else px_number(r,70,y,prices[i]+4*s->up[i]);
        }
        px_text(r,2,44,"UPGRADES SAVE ON EXTRACT");
        px_text(r,2,55,"L3 BUY  R3 DEPLOY");
        return;
    }
    hud(r,"HP",s->hp,NULL,0);
    px_text(r,20,1,"BAT"); px_number(r,36,1,(unsigned)s->battery);
    px_text(r,52,1,"AM"); px_number(r,64,1,s->ammo);
    px_text(r,81,1,"C"); px_number(r,88,1,s->carried);
    px_text(r,98,1,"B"); px_number(r,105,1,s->bank);
    const Room *room=&s->rooms[s->room];
    px_rect(r,0,8,128,56);
    if(room->doors&bit(DIR_UP)) for(int x=54;x<=74;++x) px_pixel(r,x,8,false);
    if(room->doors&bit(DIR_DOWN)) for(int x=54;x<=74;++x) px_pixel(r,x,63,false);
    if(room->doors&bit(DIR_LEFT)) for(int y=29;y<=44;++y) px_pixel(r,0,y,false);
    if(room->doors&bit(DIR_RIGHT)) for(int y=29;y<=44;++y) px_pixel(r,127,y,false);
    for(unsigned i=0;i<2;++i) {
        Barrier b=room->wall[i];
        if(b.w) { px_rect(r,b.x,b.y,b.w,b.h); px_line(r,b.x,b.y,b.x+b.w-1,b.y+b.h-1); }
        if(room->enemies[i].hp) circle(r,room->enemies[i].p,3,false);
    }
    if(room->loot) { circle(r,room->cargo,3,false); dot(r,room->cargo); }
    if(room->supply) px_text(r,98,17,"+");
    if(s->room==DOCK) { px_rect(r,56,31,17,13); px_text(r,60,35,"D"); }
    for(unsigned i=0;i<16;++i) if(s->rounds[i].life>0) dot(r,s->rounds[i].p);
    circle(r,s->p,2,true); line(r,s->p,px_add(s->p,px_mul(s->aim,5)));
    if(s->room==DOCK) {
        px_text(r,3,55,s->carried>=target(s)?"L3 EXTRACT":"CARGO GOAL");
        if(s->carried<target(s)) px_number(r,49,55,target(s));
    } else if(room->loot && px_circle_hit(s->p,room->cargo,7))
        px_text(r,3,55,s->bags<capacity(s)?"L3 TAKE CARGO":"BAG FULL");
    else if(room->supply && px_circle_hit(s->p,px_vec(99,20),8)) px_text(r,3,55,"L3 TAKE SUPPLY");
    else {
        px_text(r,3,55,"ROOM"); px_number(r,22,55,s->room+1);
        px_text(r,35,55,"BAG"); px_number(r,51,55,s->bags);
        px_text(r,58,55,"/"); px_number(r,64,55,capacity(s));
    }
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    for(uint32_t seed=1;seed<=110;++seed) {
        Signal s={0}; GameContext c={.rng={seed},.record={.progress=60}};
        init(&c,&s);
        uint16_t queue[ROOMS]; int16_t dist[ROOMS];
        CHECK(px_bfs(W,H,DOCK,edge,&s,queue,dist)==ROOMS);
        CHECK(!s.rooms[DOCK].loot && !s.rooms[DOCK].enemies[0].hp);
        CHECK(buy(&s,0) && s.bank==51 && s.hp==5);
        s.room=0; s.p=s.rooms[0].cargo; s.bags=(uint8_t)capacity(&s);
        interact(&c,&s); CHECK(s.rooms[0].loot && !s.carried);
        --s.bags; interact(&c,&s); CHECK(!s.rooms[0].loot && s.carried>0);
        s.room=DOCK; s.p=px_vec(64,37); s.carried=15;
        interact(&c,&s); CHECK(c.done && c.won && c.progress_changed && s.bank==66);
        interact(&c,&s); CHECK(s.bank==66 && (c.record.progress>>10)==1);
        GameContext d={.rng={seed},.record=c.record}; Signal death={0}; init(&d,&death);
        CHECK(death.bank==66 && death.up[0]==1);
        death.preparing=false; death.carried=15; death.hp=0; death.room=0;
        update(&d,&death,&(InputState){0});
        CHECK(d.done && !d.won && !d.progress_changed && death.bank==66);
    }
    return true;
}
#endif
GAME(game_signal,29,CAT_ORIGINAL,Signal,"SIGNAL LOST","Loot station rooms. Return to dock to bank cargo.",
     "LS moves. RS aims/fires. L3 take/extract. R3 dash or deploy.",
     "Loot cargo and return to the dock once you meet its goal. Watch ammo, battery and hull. Extraction banks cargo. Failed runs lose carried loot.",NULL,0,false);

