#include "game.h"
enum { LEVELS=10 };
typedef struct { Vec p,v; bool anchor; } Body;
typedef struct { uint8_t x,y,w,h; } Wall;
typedef struct {
    Vec start[2],exit[2],sw[2];
    Wall walls[3];
    uint8_t switches, hazard;
} Layout;
typedef struct {
    Body bodies[2];
    uint8_t level,strain;
    bool bridge;
    float tension;
    uint32_t age;
} Tether;
static const Layout rooms[LEVELS]={
    {{{14,27},{14,43}},{{108,27},{108,43}},{{0,0},{0,0}},{{0}},0,0},
    {{{13,18},{16,34}},{{104,18},{111,33}},{{0,0},{0,0}},{{41,36,46,10}},0,0},
    {{{13,36},{15,52}},{{111,19},{111,35}},{{0,0},{0,0}},{{36,11,36,19},{78,45,13,16}},0,0},
    {{{12,24},{12,46}},{{110,24},{110,46}},{{66,24},{66,46}},{{0}},1,0},
    {{{13,23},{13,46}},{{108,22},{108,47}},{{64,35},{0,0}},{{30,31,24,8}},2,0},
    {{{12,21},{17,43}},{{111,20},{106,42}},{{69,33},{0,0}},{{38,32,18,17}},3,1},
    {{{16,20},{16,45}},{{113,20},{113,45}},{{66,20},{66,45}},{{30,29,23,7},{74,29,18,7}},1,0},
    {{{18,24},{18,44}},{{103,20},{113,32}},{{62,27},{0,0}},{{34,41,26,14},{89,41,15,12}},2,2},
    {{{12,21},{15,44}},{{105,32},{110,48}},{{65,28},{65,46}},{{39,8,13,18},{32,49,15,14}},1,1},
    {{{12,27},{12,45}},{{112,25},{112,45}},{{66,35},{0,0}},{{31,32,20,8},{84,34,14,6}},2,2}
};
static void level(Tether *s) {
    const Layout *l=&rooms[s->level];
    s->bodies[0]=(Body){l->start[0],{0,0},false};
    s->bodies[1]=(Body){l->start[1],{0,0},false};
    s->bridge=!l->switches; s->strain=0; s->tension=0; s->age=0;
}
static bool init(GameContext *c,void *p) { (void)c; level(p); return true; }
static bool blocked(const Tether *s,Vec p) {
    const Layout *l=&rooms[s->level];
    if(!px_box(p,px_vec(3,11),px_vec(122,50))) return true;
    if(!s->bridge && p.x>=79 && p.x<=86) return true;
    for(unsigned i=0;i<3;++i) {
        Wall w=l->walls[i];
        if(!w.w) continue;
        if(px_box(p,px_vec(w.x-3,w.y-3),px_vec(w.w+6,w.h+6))) return true;
    }
    return false;
}
static void move(Tether *s,Body *b,Vec joystick,Vec spring) {
    if(b->anchor) { b->v=px_vec(0,0); return; }
    b->v=px_limit(px_add(px_mul(b->v,0.87f),px_mul(px_add(px_mul(joystick,310),spring),GAME_DT)),62);
    Vec next=px_add(b->p,px_mul(b->v,GAME_DT));
    if(!blocked(s,px_vec(next.x,b->p.y))) b->p.x=next.x; else b->v.x=0;
    if(!blocked(s,px_vec(b->p.x,next.y))) b->p.y=next.y; else b->v.y=0;
}
static float spring_force(Vec offset,Vec relative_velocity) {
    float length=sqrtf(px_len2(offset));
    if (length<=18) return 0;
    return px_clamp((length-18)*8+px_dot(px_unit(offset),relative_velocity)*2,0,185);
}
static bool linked(Tether *s) {
    const Layout *l=&rooms[s->level];
    Vec a=s->bodies[0].p,b=s->bodies[1].p;
    if(l->switches==1)
        return (px_circle_hit(a,l->sw[0],6) && px_circle_hit(b,l->sw[1],6)) ||
               (px_circle_hit(a,l->sw[1],6) && px_circle_hit(b,l->sw[0],6));
    bool crosses=px_segment_hit(a,b,l->sw[0],4);
    if (l->switches==3) return crosses && (s->bodies[0].anchor || s->bodies[1].anchor) &&
                              px_len2(px_sub(a,b))>24*24;
    return l->switches==2 && crosses;
}
static Vec hazard(const Layout *l,uint32_t age) {
    float p=(float)(age%240)/120;
    if(p>1) p=2-p;
    return l->hazard==1?px_vec(92,13+44*p):px_vec(53+48*p,54);
}
static void update(GameContext *c,void *p,const InputState *in) {
    Tether *s=p; Body *a=&s->bodies[0],*b=&s->bodies[1]; const Layout *l=&rooms[s->level];
    if(in->left.click.pressed) a->anchor=!a->anchor;
    if(in->right.click.pressed) b->anchor=!b->anchor;
    Vec offset=px_sub(b->p,a->p);
    float distance=sqrtf(px_len2(offset));
    s->tension=px_clamp((distance-18)/40,0,1);
    float force=spring_force(offset,px_sub(b->v,a->v));
    Vec spring=px_mul(px_unit(offset),force);
    move(s,a,in->left.axis,spring);
    move(s,b,in->right.axis,px_mul(spring,-1));
    if(distance>57) ++s->strain; else s->strain=0;
    s->bridge|=linked(s);
    Vec h=hazard(l,++s->age);
    if(s->strain>=18 || (l->hazard && (px_circle_hit(a->p,h,5) || px_circle_hit(b->p,h,5)))) {
        px_finish(c,s->level*100,false);
    } else if(s->bridge && px_circle_hit(a->p,l->exit[0],7) && px_circle_hit(b->p,l->exit[1],7)) {
        c->stages=++s->level;
        if(s->level==LEVELS) px_finish(c,1000+(uint32_t)px_clamp(36000-c->ticks*1.0f,0,36000)/60,true);
        else level(s);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Tether *s=p; (void)c; const Layout *l=&rooms[s->level];
    hud(r,"ROOM",s->level+1,NULL,0);
    px_text(r,47,1,"TENSION"); px_rect(r,77,1,49,5);
    px_hline(r,78,3,(int)(s->tension*47));
    for(unsigned i=0;i<3;++i) {
        Wall w=l->walls[i];
        if(w.w) { px_rect(r,w.x,w.y,w.w,w.h); px_hline(r,w.x,w.y+w.h/2,w.w); }
    }
    if(!s->bridge) for(int y=9;y<64;y+=4) px_hline(r,82,y,3);
    if(l->switches) {
        circle(r,l->sw[0],4,s->bridge);
        if(l->switches==1) circle(r,l->sw[1],4,s->bridge);
    }
    if(l->hazard) {
        Vec h=hazard(l,s->age);
        int x=(int)h.x,y=(int)h.y;
        px_text(r,x-1,y-2,"X"); circle(r,h,4,false);
    }
    line(r,s->bodies[0].p,s->bodies[1].p);
    for(unsigned i=0;i<2;++i) {
        const Body *a=&s->bodies[i]; int x=(int)a->p.x,y=(int)a->p.y;
        circle(r,l->exit[i],5,false);
        px_text(r,(int)l->exit[i].x-1,(int)l->exit[i].y-2,i?"B":"A");
        if(i) px_rect(r,x-2,y-2,5,5); else circle(r,a->p,2,true);
        if(a->anchor) px_hline(r,x-4,y+4,9);
    }
    if(s->strain) px_text(r,3,57,"CABLE STRAIN!");
    else if(l->switches==3 && !s->bridge) px_text(r,3,57,"ANCHOR AND PULL");
}
#ifdef PIXEL_GAME_TESTS
/* A bounded two-body reachability search using the real wall, cable and switch rules. */
enum { SEARCH_W=31,SEARCH_H=13,SEARCH_N=SEARCH_W*SEARCH_H,SEARCH_TOTAL=2*SEARCH_N*SEARCH_N };
static Vec node(int pos) { return px_vec(4+4*(pos%SEARCH_W),12+4*(pos/SEARCH_W)); }
static int grid_node(Vec p) { return (int)((p.x-2)/4)+(int)((p.y-10)/4)*SEARCH_W; }
static bool solvable(unsigned room) {
    static uint32_t queue[SEARCH_TOTAL];
    static uint8_t visited[(SEARCH_TOTAL+7)/8];
    memset(visited,0,sizeof visited);
    Tether m={.level=(uint8_t)room}; level(&m);
    const Layout *l=&rooms[room];
    unsigned head=0,tail=0;
    unsigned first=(unsigned)(grid_node(l->start[0])*SEARCH_N+grid_node(l->start[1]));
    if(m.bridge) first+=SEARCH_N*SEARCH_N;
    queue[tail++]=first; px_bit_set(visited,first,true);
    while(head<tail) {
        unsigned key=queue[head++],pair=key%(SEARCH_N*SEARCH_N);
        int a=(int)(pair/SEARCH_N),b=(int)(pair%SEARCH_N);
        m.bridge=key>=SEARCH_N*SEARCH_N;
        Vec x=node(a),y=node(b);
        if(m.bridge && px_circle_hit(x,l->exit[0],6) && px_circle_hit(y,l->exit[1],6)) return true;
        for(unsigned which=0;which<2;++which) for(Direction d=DIR_UP;d<=DIR_LEFT;++d) {
            int at=px_neighbor(which?b:a,d,SEARCH_W,SEARCH_H);
            if(at<0 || blocked(&m,node(at))) continue;
            int n0=which?a:at,n1=which?at:b;
            m.bodies[0]=(Body){node(n0),{0,0},true};
            m.bodies[1]=(Body){node(n1),{0,0},false};
            if(!px_circle_hit(m.bodies[0].p,m.bodies[1].p,46)) continue;
            bool unlock=m.bridge || linked(&m);
            unsigned nkey=(unsigned)(n0*SEARCH_N+n1)+(unlock?SEARCH_N*SEARCH_N:0);
            if(!px_bit(visited,nkey)) {
                px_bit_set(visited,nkey,true); queue[tail++]=nkey;
            }
        }
    }
    return false;
}
static bool test(void) {
    Tether s={0}; GameContext c={0}; init(&c,&s);
    CHECK(spring_force(px_vec(60,0),px_vec(21,0))==185);
    s.bodies[0].p=px_vec(20,25); s.bodies[1].p=px_vec(116,25);
    s.bodies[0].anchor=s.bodies[1].anchor=true;
    for(unsigned i=0;i<17;++i) update(&c,&s,&(InputState){0});
    CHECK(!c.done && s.strain==17 && s.bodies[0].p.x==20);
    update(&c,&s,&(InputState){0}); CHECK(c.done && !c.won);
    s=(Tether){.level=4}; level(&s);
    s.bodies[0].p=px_vec(64,25); s.bodies[1].p=px_vec(64,45);
    CHECK(linked(&s));
    for(unsigned i=0;i<LEVELS;++i) {
        const Layout *l=&rooms[i];
        s=(Tether){.level=(uint8_t)i}; level(&s);
        CHECK(!blocked(&s,l->start[0]) && !blocked(&s,l->start[1]));
        s.bridge=true;
        CHECK(!blocked(&s,l->exit[0]) && !blocked(&s,l->exit[1]) && solvable(i));
    }
    c=(GameContext){0}; s=(Tether){.level=9}; level(&s); s.bridge=true;
    s.bodies[0].p=rooms[9].exit[0]; s.bodies[1].p=px_vec(94,27);
    update(&c,&s,&(InputState){0}); CHECK(!c.done);
    s.bodies[1].p=rooms[9].exit[1];
    update(&c,&s,&(InputState){0}); return c.done && c.won;
}
#endif
GAME(game_tether,27,CAT_ORIGINAL,Tether,"TETHER","Guide both bodies to their exits in ten rooms.",
     "LS drives A, RS drives B. L3/R3 anchor. Use switches. Mind cable strain.",
     "Bring both bodies to their exits. Use anchors and switches, or stretch the cable across a line switch. Too much strain breaks the cable.",NULL,0,false);

