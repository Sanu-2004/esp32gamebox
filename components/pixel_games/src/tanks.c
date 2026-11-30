#include "combat.h"
enum { W=16,H=7,N=W*H,BASE=6*W+8 };
typedef struct { Vec p; uint8_t hp,wait; } Tank;
typedef struct {
    uint8_t tiles[N]; uint16_t queue[N]; int16_t dist[N];
    Tank enemies[5];
    Projectile rounds[20];
    Vec player,aim;
    uint16_t wait,fire,special,boost,guard;
    uint8_t wave,base,lives,left;
    uint32_t score;
} Tanks;
static Vec center(int cell) { return px_vec(4+8*(cell%W),12+8*(cell/W)); }
static int tile(Vec p) {
    if (!px_box(p,px_vec(0,8),px_vec(128,56))) return -1;
    return (int)p.x/8+((int)p.y-8)/8*W;
}
static bool open(void *arg,int at,Direction d,int next) {
    Tanks *s=arg; (void)at; (void)d;
    return s->tiles[next]!=2;
}
static void arena(Tanks *s) {
    memset(s->tiles,0,sizeof s->tiles);
    for(int y=1;y<5;++y) for(int x=2;x<14;++x) {
        if ((x*3+y*2)%10==4) s->tiles[x+y*W]=2;
        else if ((x+y*3+s->wave)%7==0) s->tiles[x+y*W]=1;
    }
    s->tiles[BASE-1]=s->tiles[BASE+1]=s->tiles[BASE-W]=1;
    s->tiles[BASE]=3;
    px_bfs(W,H,BASE,open,s,s->queue,s->dist);
    s->left=(uint8_t)(6+2*s->wave); s->wait=25;
}
static bool init(GameContext *c,void *p) {
    Tanks *s=p; (void)c;
    s->base=3; s->lives=3; s->player=center(BASE-3); s->aim=px_vec(0,-1);
    arena(s); return true;
}
static bool free_at(const Tanks *s,Vec p) {
    for (int y=-2;y<=2;y+=4) for (int x=-2;x<=2;x+=4) {
        int at=tile(px_add(p,px_vec(x,y)));
        if(at<0 || s->tiles[at]) return false;
    }
    for(unsigned i=0;i<5;++i)
        if(s->enemies[i].hp && px_circle_hit(s->enemies[i].p,p,5)) return false;
    return true;
}
static bool impact(GameContext *c,Tanks *s,Projectile *b) {
    int at=tile(b->p);
    if (at<0 || s->tiles[at]==2) return true;
    if (s->tiles[at]==1) { s->tiles[at]=0; return b->damage==1; }
    if (b->team==TEAM_HOSTILE) {
        if (at==BASE) {
            if (!--s->base) px_finish(c,s->score,false);
            return true;
        }
        if (px_circle_hit(b->p,s->player,3)) {
            if (!s->guard) {
                s->guard=94;
                if (!--s->lives) px_finish(c,s->score,false);
            }
            return true;
        }
    } else {
        for (unsigned i=0;i<5;++i) {
            Tank *e=&s->enemies[i];
            if (e->hp && px_circle_hit(b->p,e->p,3)) {
                if (e->hp<=b->damage) { e->hp=0; s->score+=30; }
                else e->hp-=b->damage;
                return true;
            }
        }
    }
    return false;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Tanks *s=p;
    if (px_cooldown(&s->boost) && in->left.click.pressed) s->boost=135;
    if (s->guard) --s->guard;
    Vec move=px_mul(in->left.axis,(s->boost>116?72:37)*GAME_DT);
    if (free_at(s,px_vec(s->player.x+move.x,s->player.y))) s->player.x+=move.x;
    if (free_at(s,px_vec(s->player.x,s->player.y+move.y))) s->player.y+=move.y;
    bool aiming=px_len2(in->right.axis)>0.12f;
    if (aiming) s->aim=px_unit(in->right.axis);
    bool special=px_cooldown(&s->special) && in->right.click.pressed;
    if ((px_cooldown(&s->fire) && aiming) || special) {
        projectile_add(s->rounds,20,px_add(s->player,px_mul(s->aim,3)),px_mul(s->aim,105),
                       1.5f,TEAM_PLAYER,special?3:1,0);
        s->fire=13;
        if(special) s->special=150;
    }
    if (px_cooldown(&s->wait) && s->left)
        for (unsigned i=0;i<5;++i) if (!s->enemies[i].hp) {
            Vec pos=center((int)px_below(&c->rng,W));
            if (px_circle_hit(pos,s->player,20)) break;
            s->enemies[i]=(Tank){pos,(uint8_t)(1+s->wave/2),45};
            --s->left; s->wait=100; break;
        }
    bool any=false;
    for (unsigned i=0;i<5;++i) if (s->enemies[i].hp) {
        Tank *e=&s->enemies[i]; any=true;
        int at=tile(e->p),dest=at;
        if (at<0) continue;
        for (Direction d=DIR_UP;d<=DIR_LEFT;++d) {
            int n=px_neighbor(at,d,W,H);
            if(n>=0 && s->dist[n]>=0 && s->dist[n]<s->dist[dest]) dest=n;
        }
        Vec current_center=center(at);
        const Vec next_center=center(dest);
        /* Align on the current cell's centerline before entering a turn. */
        if (at%W!=dest%W) current_center.x=next_center.x;
        else current_center.y=next_center.y;
        Vec aim=px_unit(px_sub(current_center,e->p));
        int on_path=tile(px_add(e->p,px_mul(aim,3)));
        Vec next=px_add(e->p,px_mul(aim,(15+s->wave*2)*GAME_DT));
        bool blocked=on_path<0 || s->tiles[on_path]==1 || s->tiles[on_path]==3 ||
                     px_circle_hit(next,s->player,5);
        for (unsigned j=0;j<5;++j)
            if (j!=i && s->enemies[j].hp && px_circle_hit(next,s->enemies[j].p,4)) blocked=true;
        if (!blocked) e->p=next;
        if (e->wait) --e->wait;
        if (!e->wait) {
            if (!blocked) aim=px_unit(px_sub(s->player,e->p));
            projectile_add(s->rounds,20,e->p,px_mul(aim,48+s->wave*6),2,TEAM_HOSTILE,1,0);
            e->wait=(uint8_t)(75-s->wave*11);
        }
    }
    for(unsigned i=0;i<20 && !c->done;++i) {
        Projectile *b=&s->rounds[i];
        if(b->life<=0) continue;
        for (unsigned step=0;step<3 && b->life>0;++step) {
            b->p=px_add(b->p,px_mul(b->v,GAME_DT/3)); b->life-=GAME_DT/3;
            if(impact(c,s,b)) b->life=0;
        }
    }
    if (!c->done && !any && !s->left) {
        c->stages=++s->wave; s->score+=s->base*50;
        if(s->wave==4) px_finish(c,s->score,true);
        else { memset(s->rounds,0,sizeof s->rounds); s->player=center(BASE-3); arena(s); }
    }
}
static void draw_tank(Renderer *r,Vec p,Vec direction,bool enemy) {
    int x=(int)p.x,y=(int)p.y;
    px_rect(r,x-3,y-2,7,5); line(r,p,px_add(p,px_mul(direction,5)));
    if(enemy) px_pixel(r,x,y-1,true);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Tanks *s=p; (void)c; hud(r,"BASE",s->base,"LIVES",s->lives);
    for (int i=0;i<N;++i) if (s->tiles[i]) {
        Vec q=center(i); int x=(int)q.x-3,y=(int)q.y-3;
        if (s->tiles[i]==2) px_fill(r,x,y,7,7);
        else if(s->tiles[i]==1) { px_rect(r,x,y,7,7); px_hline(r,x+1,y+3,5); }
        else px_text(r,x+2,y+1,"B");
    }
    for(unsigned i=0;i<5;++i) if(s->enemies[i].hp) draw_tank(r,s->enemies[i].p,px_vec(0,1),true);
    for(unsigned i=0;i<20;++i) if(s->rounds[i].life>0) dot(r,s->rounds[i].p);
    draw_tank(r,s->player,s->aim,false);
    if(s->guard) circle(r,s->player,5,false);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Tanks t={0}; GameContext c={0}; init(&c,&t);
    CHECK(t.dist[0]>0 && t.dist[W-1]>0);
    Projectile b={.p=center(BASE-W),.damage=1};
    CHECK(impact(&c,&t,&b) && !t.tiles[BASE-W]);
    t.enemies[0]=(Tank){t.player,1,0}; CHECK(!free_at(&t,t.player));
    t.base=1; b.p=center(BASE); b.team=TEAM_HOSTILE;
    return impact(&c,&t,&b) && c.done && !c.won;
}
#endif
GAME(game_tanks,15,CAT_ACTION,Tanks,"BASTION TANKS","Protect the base through four tank waves.",
     "LS drives. RS aims/fires. L3 boost, R3 heavy shot.",
     "Protect your base and clear four waves. Shots break bricks. Solid walls block fire. You lose if the base falls or your lives run out.",NULL,0,false);

