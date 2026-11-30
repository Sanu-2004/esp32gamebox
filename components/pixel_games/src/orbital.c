#include "combat.h"
enum { PLANETS=2, ENEMIES=8, SHOTS=24 };
typedef struct { Vec p; float radius,mass; } Planet;
typedef struct { Vec p,v; uint8_t hp,fire; } Ship;
typedef struct { Vec p; bool free; } Fuel;
typedef struct {
    Planet worlds[PLANETS];
    Ship enemies[ENEMIES];
    Projectile shots[SHOTS];
    Fuel pickups[6];
    Vec p,v,aim;
    float fuel;
    uint16_t fire,guard,boost;
    uint8_t wave,hull;
    uint32_t score;
} Orbital;
static Vec gravity(const Orbital *s,Vec p) {
    Vec acceleration={0};
    for(unsigned i=0;i<PLANETS;++i) {
        Planet a=s->worlds[i]; Vec offset=px_sub(a.p,p);
        float squared=px_len2(offset);
        if(squared<=0.0001f) continue;
        float softened=px_clamp(squared,a.radius*a.radius,1000000);
        acceleration=px_add(acceleration,px_mul(px_unit(offset),a.mass/softened));
    }
    return px_limit(acceleration,68);
}
static bool impact(const Orbital *s,Vec from,Vec to,float radius) {
    for(unsigned i=0;i<PLANETS;++i)
        if(px_segment_hit(from,to,s->worlds[i].p,s->worlds[i].radius+radius)) return true;
    return false;
}
static void stage(GameContext *c,Orbital *s) {
    s->worlds[0]=(Planet){{36,24},6+s->wave*0.65f,1700+s->wave*210.0f};
    s->worlds[1]=(Planet){{91,49},6+s->wave*0.4f,1850+s->wave*190.0f};
    s->p=px_vec(62,35); s->v=px_vec(5,-2); s->guard=75;
    s->fuel=px_clamp(s->fuel+42,0,100);
    memset(s->shots,0,sizeof s->shots);
    memset(s->pickups,0,sizeof s->pickups);
    s->pickups[0]=(Fuel){px_vec(63,53),true};
    for(unsigned i=0;i<2u+s->wave;++i) {
        Vec p=px_vec(i%2?8+5*i:120-4*i,14+px_below(&c->rng,32));
        if(impact(s,p,p,4)) p.y=18;
        s->enemies[i]=(Ship){p,{0,0},(uint8_t)(1+s->wave/3),90};
    }
}
static bool init(GameContext *c,void *p) {
    Orbital *s=p;
    s->fuel=70; s->hull=4; s->aim=px_vec(1,0); stage(c,s); return true;
}
static void hurt(Orbital *s) {
    if(!s->guard && s->hull) { --s->hull; s->guard=90; }
}
static Vec bound(Vec p,Vec *v) {
    Vec q=bounded(p,2);
    if(q.x!=p.x) v->x*= -0.66f;
    if(q.y!=p.y) v->y*= -0.66f;
    return q;
}
static void drop_fuel(Orbital *s,Vec p) {
    for(unsigned i=0;i<sizeof s->pickups/sizeof s->pickups[0];++i)
        if(!s->pickups[i].free) { s->pickups[i]=(Fuel){p,true}; return; }
}
static void step(GameContext *c,Orbital *s,Vec thrust,float dt) {
    s->v=px_limit(px_add(px_mul(s->v,0.997f),px_mul(px_add(thrust,gravity(s,s->p)),dt)),74);
    Vec next=px_add(s->p,px_mul(s->v,dt));
    if(impact(s,s->p,next,2)) {
        hurt(s); s->p=px_vec(62,35); s->v=px_vec(-4,2);
    } else s->p=bound(next,&s->v);
    for(unsigned i=0;i<ENEMIES;++i) {
        Ship *e=&s->enemies[i]; if(!e->hp) continue;
        Vec toward=px_unit(px_sub(s->p,e->p));
        Vec v=px_add(e->v,px_mul(px_add(gravity(s,e->p),px_mul(toward,26+s->wave*2)),dt));
        e->v=px_limit(px_mul(v,0.992f),41);
        Vec end=bound(px_add(e->p,px_mul(e->v,dt)),&e->v);
        if(impact(s,e->p,end,2)) {
            e->hp=0; s->score+=10; continue;
        }
        e->p=end;
        if(px_circle_hit(e->p,s->p,4)) hurt(s);
    }
    for(unsigned i=0;i<SHOTS;++i) {
        Projectile *b=&s->shots[i]; if(b->life<=0) continue;
        Vec old=b->p;
        b->v=px_limit(px_add(b->v,px_mul(gravity(s,b->p),dt)),142);
        b->p=px_add(old,px_mul(b->v,dt)); b->life-=dt;
        if(!px_box(b->p,px_vec(0,8),px_vec(128,56)) || impact(s,old,b->p,0.3f)) {
            b->life=0; continue;
        }
        if(b->team==TEAM_HOSTILE && px_segment_hit(old,b->p,s->p,3)) {
            b->life=0; hurt(s);
        }
        if(b->team==TEAM_PLAYER) for(unsigned j=0;j<ENEMIES;++j) {
            Ship *e=&s->enemies[j];
            if(e->hp && px_segment_hit(old,b->p,e->p,3)) {
                b->life=0;
                if(!--e->hp) { s->score+=50; drop_fuel(s,e->p); }
                break;
            }
        }
    }
    (void)c;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Orbital *s=p;
    px_cooldown(&s->guard);
    bool aiming=px_len2(in->right.axis)>0.12f;
    if(aiming) s->aim=px_unit(in->right.axis);
    if(px_cooldown(&s->boost) && in->left.click.pressed && s->fuel>=9) {
        Vec direction=px_len2(in->left.axis)>0.12f?px_unit(in->left.axis):s->aim;
        s->v=px_limit(px_add(s->v,px_mul(direction,54)),75); s->fuel-=9; s->boost=115;
    }
    Vec thrust=px_vec(0,0);
    if(s->fuel>0 && px_len2(in->left.axis)>0.01f) {
        thrust=px_mul(in->left.axis,69);
        s->fuel=px_clamp(s->fuel-sqrtf(px_len2(in->left.axis))*3.6f*GAME_DT,0,100);
    }
    if(px_cooldown(&s->fire) && (aiming || in->right.click.pressed)) {
        projectile_add(s->shots,SHOTS,px_add(s->p,px_mul(s->aim,4)),px_mul(s->aim,108),
                       1.3f,TEAM_PLAYER,1,0);
        s->fire=11;
    }
    bool alive=false;
    for(unsigned i=0;i<ENEMIES;++i) {
        Ship *e=&s->enemies[i]; if(!e->hp) continue;
        alive=true;
        if(e->fire) --e->fire;
        if(!e->fire) {
            Vec t=px_unit(px_sub(px_add(s->p,px_mul(s->v,0.11f)),e->p));
            projectile_add(s->shots,SHOTS,e->p,px_mul(t,64),1.7f,TEAM_HOSTILE,1,0);
            e->fire=(uint8_t)(110-s->wave*12);
        }
    }
    step(c,s,thrust,GAME_DT/2); step(c,s,thrust,GAME_DT/2);
    for(unsigned i=0;i<sizeof s->pickups/sizeof s->pickups[0];++i)
        if(s->pickups[i].free && px_circle_hit(s->p,s->pickups[i].p,5)) {
            s->pickups[i].free=false; s->fuel=px_clamp(s->fuel+18,0,100);
        }
    if(!s->hull) px_finish(c,s->score,false);
    else if(!alive) {
        c->stages=++s->wave; s->score+=200;
        if(s->wave>=5) px_finish(c,s->score+(unsigned)s->fuel,true); else stage(c,s);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Orbital *s=p; (void)c;
    hud(r,"FUEL",(unsigned)s->fuel,"WAVE",s->wave+1);
    px_text(r,46,1,"HULL"); px_number(r,67,1,s->hull);
    px_clip(r,0,8,128,56);
    for(unsigned i=0;i<PLANETS;++i) {
        Planet a=s->worlds[i]; int radius=(int)a.radius;
        circle(r,a.p,radius,false); circle(r,a.p,radius-2,false);
        px_hline(r,(int)a.p.x-2,(int)a.p.y,5);
    }
    for(unsigned i=0;i<ENEMIES;++i) if(s->enemies[i].hp) {
        Vec p1=s->enemies[i].p; int x=(int)p1.x,y=(int)p1.y;
        px_triangle(r,x,y+3,x-3,y-2,x+3,y-2);
    }
    for(unsigned i=0;i<SHOTS;++i) if(s->shots[i].life>0) {
        if(s->shots[i].team==TEAM_PLAYER) line(r,s->shots[i].p,
            px_sub(s->shots[i].p,px_mul(s->shots[i].v,0.018f)));
        else dot(r,s->shots[i].p);
    }
    for(unsigned i=0;i<sizeof s->pickups/sizeof s->pickups[0];++i)
        if(s->pickups[i].free) px_text(r,(int)s->pickups[i].p.x-1,(int)s->pickups[i].p.y-2,"+");
    circle(r,s->p,2,true); line(r,s->p,px_add(s->p,px_mul(s->aim,5)));
    if(s->guard) circle(r,s->p,5,false);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Orbital s={0}; GameContext c={0}; init(&c,&s);
    s.worlds[1].mass=0;
    Planet a=s.worlds[0];
    Vec centre=gravity(&s,a.p),left=gravity(&s,px_add(a.p,px_vec(-7,0))),
        right=gravity(&s,px_add(a.p,px_vec(7,0)));
    CHECK(isfinite(centre.x) && left.x==-right.x && left.x>0 && left.x<=68);
    CHECK(impact(&s,px_add(a.p,px_vec(-15,0)),px_add(a.p,px_vec(15,0)),0));
    s.p=px_add(a.p,px_vec(10,0)); s.v=px_vec(0,20);
    float fuel=s.fuel;
    update(&c,&s,&(InputState){0}); CHECK(s.v.x<0 && s.fuel==fuel);
    update(&c,&s,&(InputState){.left={.axis={0,1}}}); CHECK(s.fuel<fuel);
    s.fuel=40; s.p=s.pickups[0].p; s.v=px_vec(0,0);
    update(&c,&s,&(InputState){0}); CHECK(s.fuel==58 && !s.pickups[0].free);
    Vec velocity=px_vec(2,1); CHECK(bound(px_vec(130,30),&velocity).x==125 && velocity.x<0);
    s.wave=4; memset(s.enemies,0,sizeof s.enemies);
    update(&c,&s,&(InputState){0}); return c.done && c.won && c.stages==5;
}
#endif
GAME(game_orbital,30,CAT_ORIGINAL,Orbital,"ORBITAL","Clear five waves. Planets bend all paths.",
     "LS thrusts. RS aims/fires. L3 boost. R3 shoots along last aim.",
     "Gravity bends ships and shots. Coast to save fuel. Avoid planets and collect fuel pickups. Clear five waves to win.",NULL,0,false);

