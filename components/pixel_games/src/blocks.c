#include "game.h"
enum { W=10,H=20 };
typedef struct {
    uint16_t rows[H], delay, gravity, lines;
    uint32_t score;
    uint8_t bag[7], used, next, piece, rot, lock_resets;
    int8_t x,y,hold;
    bool held;
} Blocks;
/* Four clockwise rotations of each piece in a 4x4 local grid. */
static const uint16_t shapes[7][4]={
    {0x00F0,0x4444,0x0F00,0x2222}, {0x0066,0x0066,0x0066,0x0066},
    {0x0072,0x0262,0x0270,0x0232}, {0x0036,0x0462,0x0360,0x0231},
    {0x0063,0x0264,0x0630,0x0132}, {0x0071,0x0226,0x0470,0x0322},
    {0x0074,0x0622,0x0170,0x0223}
};
static unsigned draw(GameContext *c,Blocks *s) {
    if (s->used==7) {
        for (unsigned i=0;i<7;++i) s->bag[i]=(uint8_t)i;
        for (unsigned i=6;i>0;--i) {
            unsigned j=px_below(&c->rng,i+1);
            uint8_t swap=s->bag[i]; s->bag[i]=s->bag[j]; s->bag[j]=swap;
        }
        s->used=0;
    }
    return s->bag[s->used++];
}
static bool legal(const Blocks *s,int x,int y,unsigned piece,unsigned rotation) {
    uint16_t bits=shapes[piece][rotation];
    for(int i=0;i<16;++i) if (bits&(1u<<i)) {
        int col=x+i%4,row=y+i/4;
        if (col<0 || col>=W || row>=H || (row>=0 && (s->rows[row]&(1u<<col)))) return false;
    }
    return true;
}
static void spawn(GameContext *c,Blocks *s,unsigned piece) {
    s->piece=(uint8_t)piece; s->rot=0; s->x=3; s->y=0; s->gravity=s->delay=0; s->lock_resets=0;
    if (!legal(s,s->x,s->y,s->piece,0)) px_finish(c,s->score,false);
}
static void advance(GameContext *c,Blocks *s) {
    unsigned next=s->next;
    s->next=(uint8_t)draw(c,s);
    spawn(c,s,next);
}
static bool init(GameContext *c,void *p) {
    Blocks *s=p;
    s->hold=-1; s->used=7; s->next=(uint8_t)draw(c,s);
    advance(c,s); return true;
}
static unsigned compact(Blocks *s) {
    int write=H-1;
    for (int read=H-1;read>=0;--read)
        if (s->rows[read]!=0x3FF) s->rows[write--]=s->rows[read];
    unsigned removed=(unsigned)(write+1);
    while(write>=0) s->rows[write--]=0;
    return removed;
}
static void lock(GameContext *c,Blocks *s) {
    for (int i=0;i<16;++i) if (shapes[s->piece][s->rot]&(1u<<i)) {
        int y=s->y+i/4;
        if (y<0) { px_finish(c,s->score,false); return; }
        s->rows[y]|=(uint16_t)(1u<<(s->x+i%4));
    }
    unsigned n=compact(s);
    static const unsigned reward[]={0,100,300,500,800};
    s->score+=reward[n]*(1u+s->lines/10u);
    s->lines=(uint16_t)(s->lines+n);
    c->stages=s->lines/10;
    s->held=false;
    advance(c,s);
}
static bool rotate(Blocks *s,int d) {
    static const int8_t kicks[][2]={{0,0},{-1,0},{1,0},{-2,0},{2,0},{0,-1}};
    unsigned target=(s->rot+d+4)%4;
    for (unsigned i=0;i<sizeof kicks/sizeof kicks[0];++i) {
        int x=s->x+kicks[i][0],y=s->y+kicks[i][1];
        if (legal(s,x,y,s->piece,target)) {
            s->x=(int8_t)x; s->y=(int8_t)y; s->rot=(uint8_t)target; return true;
        }
    }
    return false;
}
static int ghost(const Blocks *s) {
    int y=s->y;
    while (legal(s,s->x,y+1,s->piece,s->rot)) ++y;
    return y;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Blocks *s=p;
    if (in->left.click.pressed && !s->held) {
        int old=s->hold; s->hold=(int8_t)s->piece; s->held=true;
        if (old<0) advance(c,s); else spawn(c,s,(unsigned)old);
        if (c->done) return;
    }
    bool adjusted=false;
    int dx=stepped(in->left)?px_dx[in->left.dir]:0;
    if (dx && legal(s,s->x+dx,s->y,s->piece,s->rot)) { s->x+=dx; adjusted=true; }
    int spin=stepped(in->right)?px_dx[in->right.dir]:0;
    if (spin && rotate(s,spin)) adjusted=true;
    if (adjusted && s->delay && s->lock_resets<12) { s->delay=0; ++s->lock_resets; }
    if (in->right.click.pressed) { s->y=(int8_t)ghost(s); lock(c,s); return; }
    unsigned period=s->lines>=100?6:48-4*(s->lines/10);
    if (in->left.dir==DIR_DOWN) period=3;
    if (++s->gravity>=period) {
        s->gravity=0;
        if (legal(s,s->x,s->y+1,s->piece,s->rot)) { ++s->y; s->delay=0; }
    }
    if (!legal(s,s->x,s->y+1,s->piece,s->rot) && ++s->delay>=28) lock(c,s);
}
static void draw_piece(Renderer *r,int x,int y,unsigned piece,unsigned rot,bool solid) {
    for (int i=0;i<16;++i) if (shapes[piece][rot]&(1u<<i)) {
        if (solid) px_fill(r,x+3*(i%4),y+3*(i/4),2,2);
        else px_pixel(r,x+3*(i%4),y+3*(i/4),true);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Blocks *s=p; (void)c;
    px_rect(r,2,1,32,62);
    for (int y=0;y<H;++y)
        for(int x=0;x<W;++x)
            if (s->rows[y]&(1u<<x)) px_fill(r,3+x*3,2+y*3,2,2);
    px_clip(r,3,2,30,60);
    draw_piece(r,3+s->x*3,2+ghost(s)*3,s->piece,s->rot,false);
    draw_piece(r,3+s->x*3,2+s->y*3,s->piece,s->rot,true);
    px_clip(r,0,0,128,64);
    px_text(r,40,4,"SCORE"); px_number(r,66,4,s->score);
    px_text(r,40,14,"LINES"); px_number(r,66,14,s->lines);
    px_text(r,40,27,"NEXT"); draw_piece(r,64,25,s->next,0,true);
    px_text(r,40,45,"HOLD"); if (s->hold>=0) draw_piece(r,64,43,(unsigned)s->hold,0,true);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    GameContext c={.rng={50}}; Blocks s={.used=7};
    unsigned mask=0;
    for (unsigned i=0;i<7;++i) mask|=1u<<draw(&c,&s);
    CHECK(mask==127);
    memset(&s,0,sizeof s); init(&c,&s);
    s.piece=0; s.rot=1; s.x=-2;
    CHECK(legal(&s,-2,0,0,1) && rotate(&s,1) && s.x==0);
    s.rows[H-1]=0x3FF; s.rows[H-2]=7;
    CHECK(compact(&s)==1 && s.rows[H-1]==7);
    InputState in={.left={.click={.pressed=true}}};
    update(&c,&s,&in); int saved=s.hold;
    CHECK(saved>=0 && s.held);
    update(&c,&s,&in); CHECK(s.hold==saved);
    update(&c,&s,&(InputState){.right={.click={.pressed=true}}});
    CHECK(!s.held && s.y==0 && s.rows[H-1]!=0);
    s.rows[0]=s.rows[1]=0x3FF; spawn(&c,&s,1);
    return c.done && !c.won;
}
#endif
GAME(game_blocks,2,CAT_CLASSIC,Blocks,"FALLING BLOCKS","Clear full rows. Stay below the top.",
     "LS sides/down move/drop. RS left/right rotates. L3 hold, R3 hard drop.",
     "Make full rows to clear them. The outline shows where the piece lands. Hold once per piece. Gravity speeds up. A blocked spawn ends the run.",NULL,0,false);

