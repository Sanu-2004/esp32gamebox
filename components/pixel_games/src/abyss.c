#include "combat.h"
enum { W=25,H=15,N=W*H,TILE=8,CREATURES=5 };
typedef enum { WANDER, INVESTIGATE, CHASE, RETREAT } Behavior;
typedef struct { Vec p; Direction travel; uint8_t hp; Behavior mode; } Creature;
typedef struct {
    uint8_t wall[N],seen[(N+7)/8];
    uint16_t queue[N];
    int16_t dist[N];
    Vec p,v,aim,pulse_origin;
    Creature monsters[CREATURES];
    Projectile torpedo[4];
    int16_t artifacts[3],air,battery;
    uint16_t pulse,guard,shot;
    float oxygen,power;
    uint8_t hull,ammo,found;
} Abyss;
static Vec center(int at) { return px_vec((at%W+0.5f)*TILE,(at/W+0.5f)*TILE); }
static int cell(Vec p) {
    if(!px_box(p,px_vec(0,0),px_vec(W*TILE,H*TILE))) return -1;
    return (int)p.x/TILE+(int)p.y/TILE*W;
}
static bool pass(void *arg,int at,Direction d,int next) {
    Abyss *s=arg; (void)at; (void)d; return !s->wall[next];
}
static bool blocked(const Abyss *s,Vec p) {
    int at=cell(p);
    return at<0 || s->wall[at];
}
static bool free_at(const Abyss *s,Vec p) {
    return !blocked(s,px_add(p,px_vec(-2,-2))) && !blocked(s,px_add(p,px_vec(2,2))) &&
           !blocked(s,px_add(p,px_vec(-2,2))) && !blocked(s,px_add(p,px_vec(2,-2)));
}
static void map(GameContext *c,Abyss *s) {
    memset(s->wall,1,sizeof s->wall);
    int root=W+1; s->wall[root]=0; s->queue[0]=(uint16_t)root; unsigned depth=1;
    while(depth) {
        int at=s->queue[depth-1],x=at%W,y=at/W;
        Direction choices[4]; unsigned count=0;
        for(Direction d=DIR_UP;d<=DIR_LEFT;++d) {
            int nx=x+2*px_dx[d],ny=y+2*px_dy[d];
            if(nx>0 && nx<W-1 && ny>0 && ny<H-1 && s->wall[nx+ny*W]) choices[count++]=d;
        }
        if(!count) { --depth; continue; }
        Direction d=choices[px_below(&c->rng,count)];
        int step=px_dx[d]+W*px_dy[d];
        s->wall[at+step]=s->wall[at+2*step]=0;
        s->queue[depth++]=(uint16_t)(at+2*step);
    }
    for (int y=1;y<H-1;++y) for(int x=1;x<W-1;++x)
        if((x+y)%2==1 && px_below(&c->rng,4)==0) s->wall[x+y*W]=0;
    for(int y=1;y<=3;++y) for(int x=1;x<=3;++x) s->wall[x+y*W]=0;
    px_bfs(W,H,root,pass,s,s->queue,s->dist);
    int ranges[]={5*W+11,1*W+23,13*W+23};
    for(unsigned i=0;i<3;++i) s->artifacts[i]=(int16_t)ranges[i];
    s->air=9*W+13; s->battery=3*W+9;
    for(unsigned i=0;i<CREATURES;++i) {
        int pos=(3+2*(int)i)*W+(9+2*(int)i);
        s->monsters[i]=(Creature){center(pos),DIR_RIGHT,2,WANDER};
    }
}
static bool init(GameContext *c,void *p) {
    Abyss *s=p;
    map(c,s); s->p=center(W+1); s->aim=px_vec(1,0);
    s->oxygen=100; s->power=100; s->hull=5; s->ammo=8;
    return true;
}
static bool segment_clear(const Abyss *s,Vec a,Vec p) {
    Vec d=px_sub(p,a);
    unsigned steps=(unsigned)(sqrtf(px_len2(d))/3)+1;
    for(unsigned i=1;i<steps;++i) if(blocked(s,px_add(a,px_mul(d,(float)i/steps)))) return false;
    return true;
}
static bool visible(const Abyss *s,Vec p) {
    Vec d=px_sub(p,s->p); float length=px_len2(d);
    if(length<=85) return true;
    if(s->pulse && px_circle_hit(p,s->pulse_origin,(96-s->pulse)*0.88f+1)) return true;
    return s->power>0 && length<=729 && px_dot(px_unit(d),s->aim)>0.69f && segment_clear(s,s->p,p);
}
static void map_seen(Abyss *s) {
    int pos=cell(s->p);
    if(pos<0) return;
    for(int j=-10;j<=10;++j) for(int i=-10;i<=10;++i) {
        int x=pos%W+i,y=pos/W+j;
        if((unsigned)x<W && (unsigned)y<H && visible(s,center(x+y*W))) px_bit_set(s->seen,(unsigned)(x+y*W),true);
    }
}
static void update(GameContext *c,void *p,const InputState *in) {
    Abyss *s=p;
    if(px_len2(in->right.axis)>0.12f) s->aim=px_unit(in->right.axis);
    if(s->pulse) --s->pulse;
    if(in->left.click.pressed && !s->pulse && s->power>=16) {
        s->power-=16; s->pulse=96; s->pulse_origin=s->p;
        for(unsigned i=0;i<CREATURES;++i)
            if(px_circle_hit(s->p,s->monsters[i].p,78)) s->monsters[i].mode=INVESTIGATE;
    }
    if(px_cooldown(&s->shot) && s->ammo && in->right.click.pressed &&
        projectile_add(s->torpedo,4,s->p,px_mul(s->aim,125),0.7f,TEAM_PLAYER,2,0)) {
        --s->ammo; s->shot=25;
    }
    s->v=px_add(px_mul(s->v,0.91f),px_mul(in->left.axis,4.3f));
    Vec delta=px_mul(s->v,GAME_DT);
    if(free_at(s,px_vec(s->p.x+delta.x,s->p.y))) s->p.x+=delta.x; else s->v.x*= -0.2f;
    if(free_at(s,px_vec(s->p.x,s->p.y+delta.y))) s->p.y+=delta.y; else s->v.y*= -0.2f;
    s->oxygen=px_clamp(s->oxygen-0.016f,0,100);
    s->power=px_clamp(s->power-0.002f,0,100);
    int at=cell(s->p);
    for(unsigned i=0;i<3;++i) if(s->artifacts[i]==at) { s->artifacts[i]=-1; ++s->found; }
    if(at==s->air) { s->air=-1; s->oxygen=px_clamp(s->oxygen+37,0,100); }
    if(at==s->battery) { s->battery=-1; s->power=px_clamp(s->power+50,0,100); }
    px_cooldown(&s->guard);
    if(c->ticks%20==1) {
        int source=s->pulse?cell(s->pulse_origin):at;
        if(source>=0) px_bfs(W,H,source,pass,s,s->queue,s->dist);
    }
    for(unsigned i=0;i<CREATURES;++i) {
        Creature *m=&s->monsters[i];
        if(!m->hp) continue;
        bool near=px_circle_hit(m->p,s->p,23) && segment_clear(s,m->p,s->p);
        bool dock=px_circle_hit(m->p,center(W+1),24);
        if(dock) m->mode=RETREAT;
        else if(near) m->mode=CHASE;
        else if(m->mode==CHASE || (m->mode==INVESTIGATE && !s->pulse)) m->mode=WANDER;
        int here=cell(m->p);
        if(here<0) continue;
        Vec target=center(here);
        if(m->mode==CHASE && !dock) target=s->p;
        else {
            if(px_circle_hit(m->p,target,1.1f)) {
                Direction valid[4]; unsigned count=0; int best=s->dist[here];
                for(Direction d=DIR_UP;d<=DIR_LEFT;++d) {
                    int n=px_neighbor(here,d,W,H);
                    if(n<0 || s->wall[n]) continue;
                    valid[count++]=d;
                    if ((m->mode==INVESTIGATE && s->dist[n]>=0 && s->dist[n]<best) ||
                        (m->mode==RETREAT && !px_circle_hit(center(n),center(W+1),23))) {
                        best=s->dist[n]; m->travel=d;
                    }
                }
                if(m->mode==WANDER && count) m->travel=valid[px_below(&c->rng,count)];
            }
            int next=px_neighbor(here,m->travel,W,H);
            /* Aim at the shared edge to finish crossing before seeking the next center. */
            if(next>=0 && !s->wall[next]) target=center(next);
        }
        Vec v=px_mul(px_unit(px_sub(target,m->p)),(m->mode==CHASE?31:17)*GAME_DT);
        if(!blocked(s,px_add(m->p,v))) m->p=px_add(m->p,v);
        if(!s->guard && !dock && px_circle_hit(s->p,m->p,4)) {
            s->guard=70; if(s->hull) --s->hull;
        }
    }
    for(unsigned i=0;i<4;++i) {
        Projectile *b=&s->torpedo[i];
        if(b->life<=0) continue;
        Vec old=b->p; b->p=px_add(old,px_mul(b->v,GAME_DT)); b->life-=GAME_DT;
        if(blocked(s,b->p)) { b->life=0; continue; }
        for(unsigned j=0;j<CREATURES;++j) if(s->monsters[j].hp &&
            px_segment_hit(old,b->p,s->monsters[j].p,4)) {
            s->monsters[j].hp=0; b->life=0; break;
        }
    }
    if(c->ticks%3==0) map_seen(s);
    c->stages=s->found;
    if(!s->hull || s->oxygen<=0) px_finish(c,s->found*100,false);
    else if(s->found==3 && px_circle_hit(s->p,center(W+1),7))
        px_finish(c,500+(unsigned)s->oxygen+(unsigned)s->power+s->hull*20,true);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Abyss *s=p; (void)c;
    hud(r,"O2",(unsigned)s->oxygen,"LOOT",s->found);
    px_text(r,28,1,"BAT"); px_number(r,43,1,(unsigned)s->power);
    px_text(r,58,1,"H"); px_number(r,66,1,s->hull);
    px_text(r,107,1,"A"); px_number(r,116,1,s->ammo);
    px_clip(r,0,8,128,56);
    Vec cam=px_sub(s->p,px_vec(64,37));
    for(int i=0;i<N;++i) {
        Vec p_world=center(i); Vec q=px_sub(p_world,cam);
        if(q.x< -4 || q.x>132 || q.y<4 || q.y>68) continue;
        if(!visible(s,p_world)) {
            if(s->wall[i] && px_bit(s->seen,(unsigned)i)) dot(r,q);
            continue;
        }
        int x=(int)q.x,y=(int)q.y;
        if(s->wall[i]) { px_rect(r,x-4,y-4,8,8); px_pixel(r,x,y,true); }
        if(i==W+1) px_rect(r,x-3,y-3,7,7);
        if(i==s->air || i==s->battery) px_text(r,x-1,y-2,"+");
        for(unsigned j=0;j<3;++j) if(s->artifacts[j]==i) circle(r,q,2,false);
    }
    for(unsigned i=0;i<CREATURES;++i) if(s->monsters[i].hp && visible(s,s->monsters[i].p)) {
        Vec q=px_sub(s->monsters[i].p,cam);
        px_triangle(r,(int)q.x-3,(int)q.y+2,(int)q.x,(int)q.y-3,(int)q.x+3,(int)q.y+2);
    }
    if(s->pulse) circle(r,px_sub(s->pulse_origin,cam),(int)((96-s->pulse)*0.88f)+1,false);
    for(unsigned i=0;i<4;++i) if(s->torpedo[i].life>0) dot(r,px_sub(s->torpedo[i].p,cam));
    px_rect(r,61,35,7,5);
    line(r,px_vec(64,37),px_add(px_vec(64,37),px_mul(s->aim,7)));
    if(blocked(s,px_add(s->p,px_mul(s->aim,9)))) px_text(r,60,48,"!");
    if(s->found==3) px_text(r,2,58,"RETURN TO AIRLOCK");
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    for(uint32_t seed=1;seed<=110;++seed) {
        Abyss s={0}; GameContext c={.rng={seed}}; init(&c,&s);
        for(unsigned i=0;i<3;++i) CHECK(s.dist[s.artifacts[i]]>0);
        Vec q=px_add(s.p,px_vec(0,49));
        CHECK(!visible(&s,q)); s.pulse=20; s.pulse_origin=s.p;
        CHECK(visible(&s,q)); s.pulse=0; CHECK(!visible(&s,q));
        s.monsters[0].p=center(3*W+7);
        update(&c,&s,&(InputState){.left={.click={.pressed=true}}});
        CHECK(s.pulse==96 && s.power<85 && s.monsters[0].mode==INVESTIGATE);
        s.found=3; update(&c,&s,&(InputState){0}); CHECK(c.done && c.won);
        c.done=false; s.oxygen=0;
        update(&c,&s,&(InputState){0}); CHECK(c.done && !c.won);
    }
    return true;
}
#endif
GAME(game_abyss,25,CAT_ORIGINAL,Abyss,"ABYSS","Retrieve three artifacts and return to the airlock.",
     "LS moves. RS latches flashlight. L3 sonar alerts foes. R3 torpedo.",
     "Find three artifacts and return to the airlock. Sonar reveals the cave and alerts creatures. Watch your oxygen, battery and hull.",NULL,0,false);

