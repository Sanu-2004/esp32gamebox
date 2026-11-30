#include "game.h"
enum { MAX_W=31,MAX_H=15,MAX_N=MAX_W*MAX_H,VIEW_W=15,VIEW_H=7 };
typedef struct {
    uint8_t walls[MAX_N];
    uint16_t queue[MAX_N],player,goal;
    int16_t distance[MAX_N];
    uint8_t width,height,level,hints,move_tick;
    bool sprint;
    uint16_t hint_ticks;
    unsigned penalty;
} Maze;
static uint8_t wall(Direction d) { return (uint8_t)(1u<<(d-1)); }
static Direction opposite(Direction d) { return (Direction)((d+1)%4+1); }
static bool opening(const Maze *s,int pos,Direction d) {
    return !(s->walls[pos]&wall(d));
}
static bool open(void *arg,int pos,Direction d,int next) {
    (void)next; return opening(arg,pos,d);
}
static void generate(GameContext *c,Maze *s) {
    int width=VIEW_W+8*s->level,height=VIEW_H+4*s->level;
    s->width=(uint8_t)width; s->height=(uint8_t)height;
    int cells=width*height;
    memset(s->walls,15,(size_t)cells);
    s->queue[0]=0;
    uint8_t visited[(MAX_N+7)/8]={1};
    int depth=1;
    while (depth) {
        int at=s->queue[depth-1];
        Direction choices[4]; unsigned n=0;
        for (Direction d=DIR_UP;d<=DIR_LEFT;++d) {
            int to=px_neighbor(at,d,width,height);
            if (to>=0 && !px_bit(visited,(unsigned)to)) choices[n++]=d;
        }
        if (!n) { --depth; continue; }
        Direction d=choices[px_below(&c->rng,n)];
        unsigned to=(unsigned)px_neighbor(at,d,width,height);
        s->walls[at]&=(uint8_t)~wall(d);
        s->walls[to]&=(uint8_t)~wall(opposite(d));
        px_bit_set(visited,to,true);
        s->queue[depth++]=(uint16_t)to;
    }
    px_bfs(width,height,0,open,s,s->queue,s->distance);
    int far=0;
    for (int i=1;i<cells;++i) if (s->distance[i]>s->distance[far]) far=i;
    s->goal=(uint16_t)far; s->player=0; s->hint_ticks=0;
}
static bool init(GameContext *c,void *p) {
    Maze *s=p; s->hints=3; generate(c,s); return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Maze *s=p;
    if (in->left.click.pressed) s->sprint=!s->sprint;
    if (s->hint_ticks) --s->hint_ticks;
    if (in->right.click.pressed && s->hints) {
        --s->hints; s->hint_ticks=150; s->penalty+=5;
        px_bfs(s->width,s->height,s->goal,open,s,s->queue,s->distance);
    }
    if (s->move_tick) --s->move_tick;
    if (stepped(in->left) || (s->sprint && in->left.dir && !s->move_tick)) {
        Direction d=in->left.dir;
        s->move_tick=6;
        if (opening(s,s->player,d))
            s->player=(uint16_t)px_neighbor(s->player,d,s->width,s->height);
    }
    if (s->player==s->goal) {
        c->stages=++s->level;
        if (s->level==3) px_finish(c,seconds(c->ticks)+s->penalty,true);
        else generate(c,s);
    }
}
static void marker(Renderer *r,const Maze *s,Camera origin,int cell,bool goal) {
    int x=4+8*px_screen_x(origin,cell%s->width),y=8+7*px_screen_y(origin,cell/s->width);
    if (goal) px_rect(r,x+2,y+1,5,5); else px_fill(r,x+3,y+2,3,3);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Maze *s=p;
    hud(r,"ROOM",s->level+1,"HINT",s->hints);
    int width=s->width,height=s->height;
    Camera cam={
        (int16_t)px_clamp(s->player%width-VIEW_W/2,0,width-VIEW_W),
        (int16_t)px_clamp(s->player/width-VIEW_H/2,0,height-VIEW_H)
    };
    px_clip(r,4,8,121,50);
    for (int row=0;row<VIEW_H;++row) for (int col=0;col<VIEW_W;++col) {
        int x=4+8*col,y=8+7*row;
        uint8_t m=s->walls[col+cam.x+(row+cam.y)*width];
        if(m&1) px_hline(r,x,y,9);
        if(m&2) px_vline(r,x+8,y,8);
        if(m&4) px_hline(r,x,y+7,9);
        if(m&8) px_vline(r,x,y,8);
    }
    if (s->hint_ticks) {
        int pos=s->player;
        for (unsigned step=0;step<12 && pos!=s->goal;++step) {
            bool advanced=false;
            for (Direction d=DIR_UP;d<=DIR_LEFT;++d) {
                int n=px_neighbor(pos,d,width,height);
                if (n>=0 && opening(s,pos,d) && s->distance[n]<s->distance[pos]) {
                    pos=n; advanced=true;
                    px_pixel(r,8+8*px_screen_x(cam,n%width),11+7*px_screen_y(cam,n/width),true);
                    break;
                }
            }
            if (!advanced) break;
        }
    }
    marker(r,s,cam,s->player,false); marker(r,s,cam,s->goal,true);
    px_clip(r,0,0,128,64);
    px_number(r,3,59,seconds(c->ticks)+s->penalty);
    if (s->sprint) px_text(r,92,59,"SPRINT");
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    for (uint32_t seed=1;seed<=110;++seed) {
        uint8_t level=(uint8_t)(seed%3);
        Maze a={.level=level},b={.level=level};
        GameContext c={.rng={seed}},d=c;
        generate(&c,&a); generate(&d,&b);
        int width=a.width,height=a.height,n=width*height;
        CHECK(!memcmp(a.walls,b.walls,(size_t)n) && a.goal==b.goal);
        CHECK(px_bfs(width,height,0,open,&a,a.queue,a.distance)==n);
        int total=0;
        for (int pos=0;pos<n;++pos) for (Direction dir=DIR_UP;dir<=DIR_LEFT;++dir) {
            int next=px_neighbor(pos,dir,width,height);
            bool pass=opening(&a,pos,dir);
            CHECK(next<0?!pass:pass==opening(&a,next,opposite(dir)));
            total+=pass;
        }
        CHECK(total==2*(n-1));
        px_bfs(width,height,a.goal,open,&a,a.queue,a.distance);
        int steps=a.distance[0];
        int player=0;
        for(int i=0;i<steps;++i) {
            int next=-1;
            for(Direction dir=DIR_UP;dir<=DIR_LEFT;++dir) {
                int cell=px_neighbor(player,dir,width,height);
                if(cell>=0 && opening(&a,player,dir) && a.distance[cell]==a.distance[player]-1) {
                    next=cell; break;
                }
            }
            CHECK(next>=0);
            player=next;
        }
        CHECK(player==a.goal);
    }
    Maze m={.level=2,.width=MAX_W,.height=MAX_H,.goal=1,.walls={13,7}};
    GameContext c={0};
    update(&c,&m,&(InputState){.left={.dir=DIR_RIGHT,.edge=true}});
    return c.done && c.won && c.stages==3;
}
#endif
GAME(game_maze,14,CAT_PUZZLE,Maze,"MAZE ESCAPE","Find the far exit in three growing mazes.",
     "LS moves. L3 sprint toggle. R3 marks path, adds 5 sec.",
     "Follow corridors to the exit in three mazes. A hint draws the shortest path and adds five seconds. Faster finishes rank higher.",NULL,0,true);
