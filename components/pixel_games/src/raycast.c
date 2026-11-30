#include "game.h"
#include <float.h>
enum { W=15,H=11,N=W*H,DOOR=5*W+7,KEY=2*W+3,EXIT=8*W+13,RAYS=64 };
typedef struct { Vec p; uint16_t wait; uint8_t hp,kind; } Guard;
typedef struct {
    uint8_t map[N];
    uint16_t queue[N];
    int16_t dist[N];
    Vec p;
    float angle;
    Guard guards[5];
    uint8_t hp,ammo;
    uint16_t cooldown,blinking;
    bool key,door,aid,cache;
    unsigned kills;
} Dungeon;
typedef struct { float z; bool horizontal; } Ray;
static const Vec aid={3.5f,8.5f},cache={9.5f,5.5f};
static bool pass(void *arg,int at,Direction d,int next) {
    Dungeon *s=arg; (void)at; (void)d; return !s->map[next];
}
static bool solid(const Dungeon *s,int x,int y) {
    return (unsigned)x>=W || (unsigned)y>=H || s->map[x+y*W];
}
static void map(GameContext *c,Dungeon *s) {
    for(int y=0;y<H;++y) for(int x=0;x<W;++x)
        s->map[x+y*W]=(!x || x==W-1 || !y || y==H-1 || x==7)?1:0;
    s->map[DOOR]=2;
    for(int y=2;y<H-1;y+=2) for(int x=2;x<W-1;x+=2)
        if(y!=8 && px_below(&c->rng,3)) s->map[x+y*W]=1;
}
static bool init(GameContext *c,void *p) {
    Dungeon *s=p; map(c,s);
    s->p=px_vec(1.5f,5.5f); s->hp=5; s->ammo=13;
    s->guards[0]=(Guard){{5.5f,1.5f},70,2,0};
    s->guards[1]=(Guard){{5.5f,9.5f},90,1,1};
    s->guards[2]=(Guard){{11.5f,3.5f},50,2,0};
    s->guards[3]=(Guard){{13.5f,7.5f},90,3,2};
    return true;
}
static Ray ray(const Dungeon *s,Vec origin,Vec dir) {
    int x=(int)origin.x,y=(int)origin.y;
    float dx=dir.x!=0?fabsf(1/dir.x):FLT_MAX,dy=dir.y!=0?fabsf(1/dir.y):FLT_MAX;
    int sx=dir.x<0?-1:1,sy=dir.y<0?-1:1;
    float tx=dir.x==0?FLT_MAX:dx*(sx<0?origin.x-x:x+1-origin.x);
    float ty=dir.y==0?FLT_MAX:dy*(sy<0?origin.y-y:y+1-origin.y);
    for(int i=0;i<W+H;++i) {
        if (tx<ty) {
            x+=sx; if(solid(s,x,y)) return (Ray){tx,true}; tx+=dx;
        } else {
            y+=sy; if(solid(s,x,y)) return (Ray){ty,false}; ty+=dy;
        }
    }
    return (Ray){W+H,false};
}
static bool clear(const Dungeon *s,Vec p,float radius) {
    return !solid(s,(int)floorf(p.x-radius),(int)floorf(p.y-radius)) &&
           !solid(s,(int)floorf(p.x+radius),(int)floorf(p.y-radius)) &&
           !solid(s,(int)floorf(p.x-radius),(int)floorf(p.y+radius)) &&
           !solid(s,(int)floorf(p.x+radius),(int)floorf(p.y+radius));
}
static Vec move(const Dungeon *s,Vec p,Vec d,float radius) {
    if(clear(s,px_vec(p.x+d.x,p.y),radius)) p.x+=d.x;
    if(clear(s,px_vec(p.x,p.y+d.y),radius)) p.y+=d.y;
    return p;
}
static void use(Dungeon *s) {
    if(px_circle_hit(s->p,px_vec(3.5f,2.5f),0.84f)) s->key=true;
    if(s->key && px_circle_hit(s->p,px_vec(7.5f,5.5f),1.45f)) {
        s->door=true; s->map[DOOR]=0;
    }
}
static void update(GameContext *c,void *p,const InputState *in) {
    Dungeon *s=p;
    s->angle=remainderf(s->angle+in->right.axis.x*2.55f*GAME_DT,2*PI_F);
    Vec forward=heading_vec(s->angle),right=px_vec(-forward.y,forward.x);
    Vec travel=px_add(px_mul(forward,-in->left.axis.y),px_mul(right,in->left.axis.x));
    s->p=move(s,s->p,px_mul(travel,2.75f*GAME_DT),0.21f);
    if(in->left.click.pressed) use(s);
    if(!s->aid && px_circle_hit(s->p,aid,0.55f)) { s->aid=true; s->hp=(uint8_t)px_clamp(s->hp+2,0,5); }
    if(!s->cache && px_circle_hit(s->p,cache,0.55f)) { s->cache=true; s->ammo+=9; }
    px_cooldown(&s->blinking);
    if(px_cooldown(&s->cooldown) && s->ammo && in->right.click.pressed) {
        s->cooldown=15; --s->ammo;
        float limit=ray(s,s->p,forward).z; int first=-1;
        for(unsigned i=0;i<5;++i) if(s->guards[i].hp) {
            Vec delta=px_sub(s->guards[i].p,s->p);
            float z=px_dot(delta,forward);
            if(z>0 && z<limit && fabsf(px_dot(delta,right))<0.33f) { limit=z; first=(int)i; }
        }
        if(first>=0 && !--s->guards[first].hp) ++s->kills;
    }
    if(c->ticks%15==1) px_bfs(W,H,(int)s->p.x+(int)s->p.y*W,pass,s,s->queue,s->dist);
    for(unsigned i=0;i<5;++i) if(s->guards[i].hp) {
        Guard *g=&s->guards[i]; Vec delta=px_sub(s->p,g->p);
        if(px_len2(delta)>36) continue;
        if(g->wait) --g->wait;
        if(px_len2(delta)<0.44f && !g->wait && !s->blinking) {
            if (s->hp) --s->hp;
            s->blinking=65; g->wait=75;
        }
        Vec aim=px_unit(delta);
        float wall_dist=ray(s,g->p,aim).z;
        if (wall_dist*wall_dist<px_len2(delta)) {
            int at=(int)g->p.x+(int)g->p.y*W,best=at;
            for(Direction d=DIR_UP;d<=DIR_LEFT;++d) {
                int target=px_neighbor(at,d,W,H);
                if(target>=0 && !s->map[target] && s->dist[target]>=0 &&
                   (s->dist[best]<0 || s->dist[target]<s->dist[best])) best=target;
            }
            if(best==at) continue;
            aim=px_unit(px_sub(px_vec(best%W+0.5f,best/W+0.5f),g->p));
        }
        if(px_len2(delta)>0.26f) g->p=move(s,g->p,px_mul(aim,(0.80f+0.16f*g->kind)*GAME_DT),0.16f);
    }
    if(!s->hp) px_finish(c,s->kills*50,false);
    else if(s->door && px_circle_hit(s->p,px_vec(13.5f,8.5f),0.55f)) {
        c->stages=1; px_finish(c,300+s->kills*50+s->hp*20,true);
    }
}
static void object(Renderer *r,const float *depth,Vec camera,Vec f,Vec right,Vec p,unsigned kind) {
    Vec vector=px_sub(p,camera); float z=px_dot(vector,f);
    if(z<0.16f || z>16) return;
    float screen=64+96*px_dot(vector,right)/z;
    int half=(int)px_clamp(12/z,1,28),height=(int)px_clamp(20/z,2,38);
    if (screen+half<0 || screen-half>=128) return;
    int x=(int)screen,base=36+height/2;
    for (int col=x-half;col<=x+half;++col) {
        if ((unsigned)col>=128 || depth[col/2]<=z) continue;
        if (kind==0) {
            if (col==x-half || col==x+half) px_vline(r,col,base-height,height); else {
                px_pixel(r,col,base-height,true); px_pixel(r,col,base,true);
            }
        } else {
            int d=abs(col-x);
            if (d*2<=half) px_vline(r,col,base-height/2,height/2+1);
            else px_pixel(r,col,base-height/3,true);
        }
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Dungeon *s=p; (void)c;
    hud(r,"HP",s->hp,"AMMO",s->ammo);
    px_text(r,35,1,s->door?"EXIT":s->key?"KEY IN HAND":"FIND KEY");
    px_clip(r,0,8,128,56);
    Vec forward=heading_vec(s->angle),right=px_vec(-forward.y,forward.x);
    float depth[RAYS];
    for(int i=0;i<RAYS;++i) {
        float camera=(2.0f*(i+0.5f)/RAYS-1)*0.66667f;
        Ray hit=ray(s,s->p,px_add(forward,px_mul(right,camera)));
        depth[i]=hit.z;
        int h=(int)px_clamp(24/(hit.z>0.02f?hit.z:0.02f),1,30),top=36-h,bottom=36+h;
        for (int col=i*2;col<i*2+2;++col) {
            px_pixel(r,col,top,true); px_pixel(r,col,bottom,true);
            for(int y=top+2;y<bottom;y+=hit.horizontal?4:2)
                if(hit.z<3 || ((col+y/2)&1)) px_pixel(r,col,y,true);
        }
    }
    for(unsigned i=0;i<5;++i)
        if(s->guards[i].hp) object(r,depth,s->p,forward,right,s->guards[i].p,0);
    if(!s->key) object(r,depth,s->p,forward,right,px_vec(3.5f,2.5f),1);
    object(r,depth,s->p,forward,right,px_vec(13.5f,8.5f),1);
    if(!s->aid) object(r,depth,s->p,forward,right,aid,1);
    if(!s->cache) object(r,depth,s->p,forward,right,cache,1);
    px_invert(r,63,35); px_invert(r,64,36); px_invert(r,65,35); px_invert(r,64,34);
    if(s->cooldown>11) px_triangle(r,56,63,72,63,64,48);
    if(px_circle_hit(s->p,px_vec(3.5f,2.5f),0.84f) && !s->key) px_text(r,2,58,"L3 TAKE KEY");
    if(s->key && !s->door && px_circle_hit(s->p,px_vec(7.5f,5.5f),1.45f)) px_text(r,2,58,"L3 OPEN DOOR");
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    for(uint32_t seed=1;seed<=110;++seed) {
        Dungeon s={0}; GameContext c={.rng={seed}}; init(&c,&s);
        int start=5*W+1;
        px_bfs(W,H,start,pass,&s,s.queue,s.dist);
        CHECK(s.dist[KEY]>0 && s.dist[EXIT]<0);
        Ray east=ray(&s,s.p,px_vec(1,0)),west=ray(&s,s.p,px_vec(-1,0));
        CHECK(fabsf(east.z-5.5f)<0.001f && fabsf(west.z-0.5f)<0.001f);
        CHECK(ray(&s,s.p,px_vec(1,0.05f)).z==east.z);
        CHECK(!clear(&s,px_vec(7.5f,5.5f),0.21f));
        s.p=px_vec(3.5f,2.5f); use(&s); CHECK(s.key);
        s.p=px_vec(6.5f,5.5f); use(&s); CHECK(s.door);
        px_bfs(W,H,start,pass,&s,s.queue,s.dist); CHECK(s.dist[EXIT]>0);
        memset(s.guards,0,sizeof s.guards);
        s.p=px_vec(13.5f,8.5f); update(&c,&s,&(InputState){0}); CHECK(c.done && c.won);
    }
    return true;
}
#endif
GAME(game_dungeon,21,CAT_ACTION,Dungeon,"RAYCAST DUNGEON","Find the key, unlock the door, reach the exit.",
     "LS up/down walks, sides strafe. RS sides turn. L3 interact, R3 shoot.",
     "Find the key, then use it on the locked door. Grab health and ammo along the way. Reach the exit before your HP runs out.",NULL,0,false);

