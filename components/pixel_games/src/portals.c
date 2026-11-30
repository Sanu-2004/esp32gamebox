#include "game.h"
enum { W=16,H=7,N=W*H,WALL=1,GAP,SOCKET,PLATE,EXIT,ONEWAY };
typedef struct {
    uint8_t grid[N],player,crate,level;
    int16_t portals[2],lock;
    Direction normals[2],aim;
    uint16_t moves;
} Portal;
typedef struct { uint8_t source,target,box_row,goal_row,gate; } Layout;
static const Layout levels[]={
    {3,3,0,3,0},{2,4,0,5,0},{4,2,3,3,0},{3,2,4,4,0},
    {5,3,2,1,1},{1,4,2,5,0},{2,5,3,4,1},{4,1,3,5,1}
};
static void level(Portal *s) {
    Layout l=levels[s->level];
    for(int y=0;y<H;++y) for(int x=0;x<W;++x)
        s->grid[x+y*W]=!x||x==W-1||!y||y==H-1?WALL:x==7?GAP:0;
    s->grid[5+l.source*W]=s->grid[9+l.target*W]=SOCKET;
    s->player=(uint8_t)(3+l.source*W);
    if(l.gate) {
        for(int y=1;y<H-1;++y) s->grid[12+y*W]=WALL;
        s->grid[12+l.box_row*W]=ONEWAY;
    }
    int crate_x=l.gate?13:11, plate_x=l.gate?14:13;
    s->crate=l.box_row?(uint8_t)(crate_x+l.box_row*W):255;
    if(l.box_row) s->grid[plate_x+l.box_row*W]=PLATE;
    s->grid[14+l.goal_row*W]=EXIT;
    s->aim=DIR_RIGHT; s->lock=s->portals[0]=s->portals[1]=-1;
}
static bool init(GameContext *c,void *p) { (void)c; level(p); return true; }
static bool place(Portal *s,unsigned index) {
    int at=s->player;
    for(unsigned step=0;step<5;++step) {
        at=px_neighbor(at,s->aim,W,H);
        if(at<0 || s->grid[at]==WALL) return false;
        if(s->grid[at]==SOCKET) {
            if(at==s->portals[index^1]) continue;
            s->portals[index]=(int16_t)at;
            s->normals[index]=at%W<7?DIR_LEFT:DIR_RIGHT;
            return true;
        }
    }
    return false;
}
static bool walkable(const Portal *s,int at,Direction dir) {
    if(at<0) return false;
    switch(s->grid[at]) {
    case WALL: case GAP: return false;
    case ONEWAY: return dir==DIR_RIGHT;
    case EXIT: return s->crate==255 || s->grid[s->crate]==PLATE;
    default: return true;
    }
}
static bool move(Portal *s,Direction dir) {
    int next=px_neighbor(s->player,dir,W,H);
    if(!walkable(s,next,dir)) return false;
    if(next==s->crate) {
        int beyond=px_neighbor(next,dir,W,H);
        if(!walkable(s,beyond,dir) || s->grid[beyond]==EXIT) return false;
        s->crate=(uint8_t)beyond;
    }
    if (s->lock==s->player) s->lock=-1;
    for(unsigned i=0;i<2;++i) {
        if(s->portals[i]!=next || s->portals[i^1]<0 || s->lock==next) continue;
        int out=s->portals[i^1];
        int forward=px_neighbor(out,s->normals[i^1],W,H);
        if(out==s->crate || !walkable(s,forward,s->normals[i^1]) || forward==s->crate) break;
        /* A traversal leaves the character outside the paired surface, along its normal. */
        next=forward;
        s->lock=(int16_t)forward;
        break;
    }
    s->player=(uint8_t)next;
    if(s->moves<UINT16_MAX) ++s->moves;
    return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Portal *s=p;
    if(in->right.dir) s->aim=in->right.dir;
    if(in->left.click.pressed) place(s,0);
    if(in->right.click.pressed) place(s,1);
    if(stepped(in->left) && move(s,in->left.dir) && s->grid[s->player]==EXIT) {
        c->stages=++s->level;
        if(s->level==sizeof levels/sizeof levels[0])
            px_finish(c,1000+(uint32_t)px_clamp(800-s->moves,0,800),true);
        else level(s);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Portal *s=p; (void)c; hud(r,"ROOM",s->level+1,"MOVES",s->moves);
    for(int i=0;i<N;++i) {
        int x=i%W*8,y=8+i/W*8;
        switch(s->grid[i]) {
        case WALL: px_fill(r,x,y,8,8); px_pixel(r,x+1,y+1,false); break;
        case GAP: px_line(r,x,y+7,x+7,y); break;
        case SOCKET: px_rect(r,x+1,y+1,6,6); break;
        case PLATE: px_circle(r,x+4,y+4,3,false); break;
        case EXIT: px_text(r,x+3,y+2,"E"); break;
        case ONEWAY: px_text(r,x+3,y+2,">"); break;
        default: break;
        }
        if(s->portals[0]==i) px_text(r,x+3,y+2,"A");
        if(s->portals[1]==i) px_text(r,x+3,y+2,"B");
        if(s->crate==i) px_fill(r,x+2,y+2,5,5);
        if(s->player==i) {
            px_circle(r,x+3,y+3,2,true);
            px_pixel(r,x+3+3*px_dx[s->aim],y+3+3*px_dy[s->aim],true);
        }
    }
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Portal s={0}; GameContext c={0}; init(&c,&s);
    for(unsigned n=0;n<sizeof levels/sizeof levels[0];++n) {
        Layout l=levels[n];
        CHECK(s.level==n && c.stages==n);
        s.aim=DIR_LEFT; CHECK(!place(&s,0)); s.aim=DIR_RIGHT; CHECK(place(&s,0));
        while(s.player/W!=l.target) CHECK(move(&s,s.player/W<l.target?DIR_DOWN:DIR_UP));
        CHECK(move(&s,DIR_RIGHT)); CHECK(place(&s,1));
        CHECK(s.portals[0]!=s.portals[1]);
        while(s.player/W!=l.source) CHECK(move(&s,s.player/W<l.source?DIR_DOWN:DIR_UP));
        CHECK(move(&s,DIR_RIGHT) && s.player%W==10 && s.player/W==l.target && s.lock==s.player);
        if(l.gate) {
            CHECK(!walkable(&s,12+l.goal_row*W,DIR_RIGHT));
            CHECK(!walkable(&s,12+l.box_row*W,DIR_LEFT));
            CHECK(walkable(&s,12+l.box_row*W,DIR_RIGHT));
        }
        if(l.box_row) {
            CHECK(!walkable(&s,14+l.goal_row*W,DIR_RIGHT));
            while(s.player/W!=l.box_row) CHECK(move(&s,s.player/W<l.box_row?DIR_DOWN:DIR_UP));
            if(l.gate) CHECK(move(&s,DIR_RIGHT) && s.player%W==11);
            CHECK(move(&s,DIR_RIGHT) && move(&s,DIR_RIGHT) && s.grid[s.crate]==PLATE);
            if(l.gate) CHECK(!move(&s,DIR_LEFT));
        }
        if(l.box_row && l.box_row==l.goal_row) {
            CHECK(move(&s,l.goal_row==1?DIR_DOWN:DIR_UP));
            while(s.player%W!=14) CHECK(move(&s,DIR_RIGHT));
        }
        Direction exit_direction=DIR_RIGHT;
        if(s.player%W==14) {
            exit_direction=s.player/W<l.goal_row?DIR_DOWN:DIR_UP;
            while(px_neighbor(s.player,exit_direction,W,H)!=14+l.goal_row*W)
                CHECK(move(&s,exit_direction));
        } else {
            while(s.player/W!=l.goal_row)
                CHECK(move(&s,s.player/W<l.goal_row?DIR_DOWN:DIR_UP));
            while(s.player%W!=13) CHECK(move(&s,DIR_RIGHT));
        }
        update(&c,&s,&(InputState){.left={.dir=exit_direction,.edge=true}});
        CHECK(c.stages==n+1);
    }
    return c.done && c.won;
}
#endif
GAME(game_portals,23,CAT_PUZZLE,Portal,"PORTAL LINK","Link sockets. Push crates onto plates to exit.",
     "LS walks/pushes. RS latches aim. L3 places A. R3 places B.",
     "Place both portals on sockets, then step into one to cross the gap. Push crates onto plates to unlock exits. Cross arrows only forward.",NULL,0,false);

