#include "combat.h"
bool projectile_add(Projectile *pool,unsigned count,Vec p,Vec v,float life,
                    Team team,unsigned damage,unsigned pierce) {
    for (unsigned i=0;i<count;++i) if (pool[i].life<=0) {
        pool[i]=(Projectile){p,v,life,(uint8_t)damage,(uint8_t)pierce,team}; return true;
    }
    return false;
}
void combat_init(Combat *a,unsigned hp) {
    *a=(Combat){.player={64,36},.aim={1,0},.hp=(uint8_t)hp};
}
void combat_move(Combat *a,Vec move,float speed,bool dash) {
    if (a->fire) --a->fire;
    if (a->guard) --a->guard;
    if (px_cooldown(&a->dash) && dash) {
        Vec dir=px_len2(move)>0.02f?px_unit(move):a->aim;
        a->velocity=px_mul(dir,157); a->dash=120; a->guard=27;
    }
    if (a->dash>107) a->player=bounded(px_add(a->player,px_mul(a->velocity,GAME_DT)),3);
    else {
        a->velocity=px_mul(px_limit(move,1),speed);
        a->player=bounded(px_add(a->player,px_mul(a->velocity,GAME_DT)),3);
    }
}
bool combat_spawn(Combat *a,Rng *rng,unsigned kind,unsigned hp) {
    for (unsigned i=0;i<ENEMY_MAX;++i) if (!a->enemies[i].hp) {
        unsigned edge=px_below(rng,4); Vec p={0};
        for(unsigned attempt=0;attempt<4;++attempt,edge=(edge+1)%4) {
            float along=random_float(rng);
            p=edge==0?px_vec(3,12+47*along):edge==1?px_vec(124,12+47*along):
              edge==2?px_vec(3+121*along,12):px_vec(3+121*along,59);
            if (!px_circle_hit(p,a->player,26)) {
                a->enemies[i]=(Enemy){p,{0,0},0.7f,(uint8_t)hp,(uint8_t)kind}; return true;
            }
        }
    }
    return false;
}
bool combat_shoot(Combat *a,Vec aim,unsigned period,unsigned damage,unsigned pierce,float life) {
    if (px_len2(aim)<=0.12f) return false;
    a->aim=px_unit(aim);
    if (a->fire) return false;
    if (!projectile_add(a->bullets,BULLET_MAX,px_add(a->player,px_mul(a->aim,4)),
                       px_mul(a->aim,124),life,TEAM_PLAYER,damage,pierce)) return false;
    a->fire=(uint16_t)period;
    return true;
}
static void hurt(Combat *a) {
    if (!a->guard && a->hp) { --a->hp; a->guard=70; }
}
static void world(Combat *a,float dt,float speed,Defeated defeated,void *arg) {
    for (unsigned i=0;i<ENEMY_MAX;++i) {
        Enemy *e=&a->enemies[i]; if (!e->hp) continue;
        Vec aim=px_unit(px_sub(a->player,e->p));
        e->timer-=dt;
        if (e->kind==1) {
            if (e->timer<=0) { e->timer=1.9f; e->v=px_mul(aim,speed*2.9f); }
            else if (e->timer<1.5f) e->v=px_mul(aim,speed*0.65f);
        } else if (e->kind==2) {
            e->v=px_mul(aim,speed*(px_circle_hit(e->p,a->player,29)?-0.35f:0.7f));
            if (e->timer<=0) {
                projectile_add(a->bullets,BULLET_MAX,e->p,px_mul(aim,58),2,TEAM_HOSTILE,1,0);
                e->timer=1.7f;
            }
        } else e->v=px_mul(aim,speed);
        e->p=bounded(px_add(e->p,px_mul(e->v,dt)),2);
        if (px_circle_hit(a->player,e->p,5)) hurt(a);
    }
    for (unsigned i=0;i<BULLET_MAX;++i) {
        Projectile *b=&a->bullets[i];
        if (b->life<=0) continue;
        Vec old=b->p;
        b->p=px_add(old,px_mul(b->v,dt));
        b->life-=dt;
        if (b->team!=TEAM_PLAYER && px_segment_hit(old,b->p,a->player,2.5f)) {
            hurt(a); b->life=0; continue;
        }
        if (b->team!=TEAM_HOSTILE) {
            for (unsigned j=0;j<ENEMY_MAX;++j) {
                Enemy *e=&a->enemies[j];
                if (!e->hp || !px_segment_hit(old,b->p,e->p,3)) continue;
                if (e->hp>b->damage) {
                    e->hp-=b->damage; b->life=0;
                } else {
                    e->hp=0; ++a->kills;
                    if (defeated) defeated(arg,e->p,e->kind);
                    px_particle(&a->particles,e->p,px_vec(21,-11),10);
                    px_particle(&a->particles,e->p,px_vec(-17,12),13);
                    if (b->pierce) --b->pierce; else b->life=0;
                }
                if (b->life<=0) break;
            }
        }
        if (!px_box(b->p,px_vec(0,8),px_vec(128,56))) b->life=0;
    }
}
void combat_tick(Combat *a,float scale,float speed,Defeated defeated,void *arg) {
    if (scale>1) {
        world(a,GAME_DT*scale/2,speed,defeated,arg);
        world(a,GAME_DT*scale/2,speed,defeated,arg);
    } else if (scale>0) world(a,GAME_DT*scale,speed,defeated,arg);
    px_particles_tick(&a->particles,GAME_DT);
}
unsigned combat_count(const Combat *a) {
    unsigned n=0;
    for (unsigned i=0;i<ENEMY_MAX;++i) n+=a->enemies[i].hp>0;
    return n;
}
void combat_render(const Combat *a,Renderer *r) {
    px_clip(r,0,8,128,56);
    for(unsigned i=0;i<ENEMY_MAX;++i) {
        const Enemy *e=&a->enemies[i]; if (!e->hp) continue;
        int x=(int)e->p.x,y=(int)e->p.y;
        if(e->kind==0) px_rect(r,x-2,y-2,5,5);
        else if(e->kind==1) px_triangle(r,x,y-3,x+3,y+2,x-3,y+2);
        else { circle(r,e->p,3,false); dot(r,e->p); }
    }
    for (unsigned i=0;i<BULLET_MAX;++i) if (a->bullets[i].life>0) {
        const Projectile *b=&a->bullets[i];
        if(b->team==TEAM_PLAYER) line(r,b->p,px_sub(b->p,px_mul(b->v,0.014f)));
        else if (b->team==TEAM_ECHO) { dot(r,b->p); dot(r,px_sub(b->p,px_mul(b->v,0.025f))); }
        else circle(r,b->p,1,false);
    }
    for(unsigned i=0;i<sizeof a->particles.particles/sizeof a->particles.particles[0];++i)
        if (a->particles.particles[i].life) dot(r,a->particles.particles[i].p);
    circle(r,a->player,2,true);
    line(r,a->player,px_add(a->player,px_mul(a->aim,5)));
    if(a->guard) circle(r,a->player,5,false);
    px_clip(r,0,0,128,64);
}

