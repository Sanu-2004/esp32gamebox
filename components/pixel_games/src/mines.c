#include "game.h"
enum { W=15,H=9,N=W*H, MINES=19, MINE=16, FLAG=32, OPENED=64 };
typedef struct {
    uint8_t field[N],queue[N],cursor,remaining,flags;
    bool seeded;
} Mines;
static unsigned neighbors(int cell,uint8_t out[8]) {
    int x=cell%W,y=cell/W; unsigned count=0;
    for (int dy=-1;dy<=1;++dy)
        for (int dx=-1;dx<=1;++dx)
            if ((dx||dy) && (unsigned)(x+dx)<W && (unsigned)(y+dy)<H)
                out[count++]=(uint8_t)((y+dy)*W+x+dx);
    return count;
}
static void seed(GameContext *c,Mines *s) {
    uint8_t safe[8], spots[N]; unsigned safe_count=neighbors(s->cursor,safe),count=0;
    for (unsigned i=0;i<N;++i) {
        bool allowed=i!=s->cursor;
        for (unsigned j=0;j<safe_count;++j) if (safe[j]==i) allowed=false;
        if (allowed) spots[count++]=(uint8_t)i;
    }
    for (unsigned i=0;i<MINES;++i) {
        unsigned chosen=i+px_below(&c->rng,count-i);
        unsigned at=spots[chosen]; spots[chosen]=spots[i]; spots[i]=(uint8_t)at;
        s->field[at]|=MINE;
        uint8_t adj[8]; unsigned n=neighbors((int)at,adj);
        for (unsigned j=0;j<n;++j) ++s->field[adj[j]];
    }
    s->seeded=true;
}
static bool init(GameContext *c,void *p) {
    Mines *s=p; (void)c; s->remaining=N-MINES; s->cursor=4*W+7; return true;
}
static void reveal(GameContext *c,Mines *s) {
    unsigned at=s->cursor;
    if (s->field[at]&(FLAG|OPENED)) return;
    if (!s->seeded) seed(c,s);
    if (s->field[at]&MINE) { s->field[at]|=OPENED; px_finish(c,seconds(c->ticks),false); return; }
    unsigned head=0,tail=0;
    s->field[at]|=OPENED; --s->remaining;
    s->queue[tail++]=(uint8_t)at;
    while (head<tail) {
        unsigned cur=s->queue[head++];
        if (s->field[cur]&15) continue;
        uint8_t adj[8]; unsigned n=neighbors((int)cur,adj);
        for (unsigned i=0;i<n;++i) {
            unsigned next=adj[i];
            if (!(s->field[next]&(MINE|FLAG|OPENED))) {
                s->field[next]|=OPENED;
                --s->remaining;
                s->queue[tail++]=(uint8_t)next;
            }
        }
    }
    if (!s->remaining) { c->stages=1; px_finish(c,seconds(c->ticks),true); }
}
static void update(GameContext *c,void *p,const InputState *in) {
    Mines *s=p;
    if (stepped(in->left)) {
        int next=px_neighbor(s->cursor,in->left.dir,W,H);
        if(next>=0) s->cursor=(uint8_t)next;
    }
    if (in->right.click.pressed && !(s->field[s->cursor]&OPENED)) {
        s->field[s->cursor]^=FLAG;
        if (s->field[s->cursor]&FLAG) ++s->flags; else --s->flags;
    }
    if (in->left.click.pressed) reveal(c,s);
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Mines *s=p;
    hud(r,"MINES",MINES,"FLAGS",s->flags);
    for (int i=0;i<N;++i) {
        int x=19+6*(i%W),y=9+6*(i/W);
        uint8_t t=s->field[i];
        if (t&OPENED) {
            if (t&MINE) px_text(r,x+2,y+1,"X");
            else if(t&15) px_number(r,x+2,y+1,t&15);
        } else if (t&FLAG) px_text(r,x+2,y+1,"F");
        else px_pixel(r,x+3,y+3,true);
        if (i==s->cursor) px_rect(r,x,y,6,6);
        else px_pixel(r,x,y,true);
    }
    if (c->done) px_text(r,1,20,c->won?"OK":"BOOM");
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    for (uint32_t i=1;i<=110;++i) {
        GameContext c={.rng={i}}; Mines s={0}; init(&c,&s); s.cursor=(uint8_t)(i%N);
        unsigned first=s.cursor;
        update(&c,&s,&(InputState){.right={.click={.pressed=true}}});
        reveal(&c,&s); CHECK(!s.seeded && s.flags==1);
        update(&c,&s,&(InputState){.right={.click={.pressed=true}}});
        reveal(&c,&s);
        CHECK((s.field[first]&127)==OPENED && s.remaining<N-MINES);
        unsigned mines=0;
        for (int at=0;at<N;++at) {
            if (s.field[at]&MINE) { ++mines; continue; }
            unsigned adjacent=0; uint8_t adj[8]; unsigned n=neighbors(at,adj);
            for (unsigned j=0;j<n;++j) adjacent+=(s.field[adj[j]]&MINE)!=0;
            CHECK((s.field[at]&15)==adjacent);
            s.cursor=(uint8_t)at; reveal(&c,&s);
        }
        CHECK(mines==MINES && c.done && c.won);
    }
    return true;
}
#endif
GAME(game_mines,10,CAT_PUZZLE,Mines,"MINESWEEPER","Clear every safe square. First reveal is safe.",
     "LS moves cursor. L3 reveals. R3 flags.",
     "Numbers count mines in the eight nearby cells. Your first reveal is safe. Flags mark guesses. Uncover all safe cells. Revealing a mine loses.",NULL,0,true);

