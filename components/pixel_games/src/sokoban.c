#include "game.h"
enum { W=11,H=7,N=W*H,UNDO=40 };
typedef struct { uint8_t player,box[3]; } Position;
typedef struct {
    uint8_t tiles[N],level,history_count,history_next;
    Position now,history[UNDO];
    uint16_t moves;
} Sokoban;
typedef struct { uint8_t x,y,mirror,post_x,post_y; } Layout;
static const Layout levels[]={
    {3,1,0,2,4},{4,1,1,7,5},{2,2,0,1,1},{5,2,1,8,2},{3,3,0,8,1},
    {4,1,0,4,4},{3,2,1,2,5},{5,1,0,2,2},{2,3,1,7,2},{4,3,0,1,4}
};
static unsigned tile(Layout l,int x,int y) { return (unsigned)(y*W+(l.mirror?W-1-x:x)); }
static void build(Sokoban *s) {
    Layout l=levels[s->level];
    memset(s->tiles,0,sizeof s->tiles);
    for(int y=0;y<H;++y) for(int x=0;x<W;++x)
        if (!x || x==W-1 || !y || y==H-1) s->tiles[x+y*W]=1;
    s->tiles[tile(l,l.post_x,l.post_y)]=1;
    s->now.player=(uint8_t)tile(l,l.x-1,l.y);
    for (unsigned i=0;i<3;++i) {
        s->now.box[i]=(uint8_t)tile(l,l.x,l.y+(int)i);
        s->tiles[tile(l,l.x+2+(i==1),l.y+(int)i)]=2;
    }
    s->history_count=s->history_next=0; s->moves=0;
}
static bool init(GameContext *c,void *p) {
    Sokoban *s=p;
    s->level=c->record.stages<10?(uint8_t)c->record.stages:0;
    build(s); return true;
}
static int crate(const Position *s,int cell) {
    for (int i=0;i<3;++i) if (s->box[i]==cell) return i;
    return -1;
}
static bool move(Sokoban *s,Direction d) {
    int next=px_neighbor(s->now.player,d,W,H);
    if (next<0 || s->tiles[next]==1) return false;
    Position after=s->now;
    int b=crate(&s->now,next);
    if (b>=0) {
        int dest=px_neighbor(next,d,W,H);
        if (dest<0 || s->tiles[dest]==1 || crate(&s->now,dest)>=0) return false;
        after.box[b]=(uint8_t)dest;
    }
    after.player=(uint8_t)next;
    s->history[s->history_next]=s->now;
    s->history_next=(s->history_next+1)%UNDO;
    if (s->history_count<UNDO) ++s->history_count;
    s->now=after;
    if (s->moves<UINT16_MAX) ++s->moves;
    return true;
}
static void undo(Sokoban *s) {
    if (!s->history_count) return;
    --s->history_count;
    s->history_next=(s->history_next+UNDO-1)%UNDO;
    s->now=s->history[s->history_next];
    if (s->moves) --s->moves;
}
static bool solved(const Sokoban *s) {
    for (unsigned i=0;i<3;++i) if (s->tiles[s->now.box[i]]!=2) return false;
    return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Sokoban *s=p;
    if (in->left.click.pressed) undo(s);
    else if (stepped(in->left) && move(s,in->left.dir) && solved(s)) {
        px_checkpoint(c,++s->level);
        if (s->level>=10) px_finish(c,1000+(s->moves<500?500-s->moves:0),true);
        else build(s);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Sokoban *s=p; (void)c;
    hud(r,"LEVEL",s->level+1,"MOVES",s->moves);
    for (int i=0;i<N;++i) {
        int x=20+8*(i%W),y=8+8*(i/W);
        if (s->tiles[i]==1) { px_fill(r,x,y,8,8); px_pixel(r,x+1,y+1,false); }
        if (s->tiles[i]==2) px_circle(r,x+4,y+4,3,false);
        if (crate(&s->now,i)>=0) px_fill(r,x+2,y+2,5,5);
        if (s->now.player==i) px_triangle(r,x+2,y+6,x+6,y+6,x+4,y+1);
    }
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    for (unsigned i=0;i<10;++i) {
        Sokoban s={.level=(uint8_t)i}; build(&s);
        Layout l=levels[i];
        Direction ahead=l.mirror?DIR_LEFT:DIR_RIGHT,back=l.mirror?DIR_RIGHT:DIR_LEFT;
        Position original=s.now;
        CHECK(move(&s,ahead)); undo(&s); CHECK(!memcmp(&s.now,&original,sizeof original));
        Position illegal=s.now;
        illegal.box[1]=(uint8_t)tile(l,l.x+1,l.y); s.now=illegal;
        CHECK(!move(&s,ahead)); s.now=original;
        for (unsigned row=0;row<3;++row) {
            unsigned pushes=2+(row==1);
            for (unsigned j=0;j<pushes;++j) CHECK(move(&s,ahead));
            if (row<2) {
                for (unsigned j=0;j<pushes;++j) CHECK(move(&s,back));
                CHECK(move(&s,DIR_DOWN));
            }
        }
        CHECK(solved(&s));
    }
    Sokoban s={.level=9}; build(&s);
    Layout l=levels[9];
    s.now.box[1]=(uint8_t)tile(l,l.x+3,l.y+1);
    s.now.box[2]=(uint8_t)tile(l,l.x+2,l.y+2);
    s.now.player=(uint8_t)tile(l,l.x,l.y);
    s.now.box[0]=(uint8_t)tile(l,l.x+1,l.y);
    GameContext c={0};
    update(&c,&s,&(InputState){.left={.dir=DIR_RIGHT,.edge=true}});
    return c.done && c.won && c.checkpoint_pending && c.stages==10;
}
#endif
GAME(game_soko,11,CAT_PUZZLE,Sokoban,"SOKOBAN","Push three crates onto rings in ten rooms.",
     "LS walks/pushes. L3 undoes a move.",
     "Push one crate at a time. Fill every ring with a crate to clear the room. Undo if you get stuck. Finish all ten rooms.",NULL,0,false);

