#include "game.h"
enum { W=31,H=13,N=W*H };
typedef struct {
    uint16_t cells[N], start, length, food, elapsed;
    uint8_t occupied[(N+7)/8];
    Direction dir, turn;
} Snake;
static void food(GameContext *ctx,Snake *s) {
    unsigned free=N-s->length;
    if (!free) { px_finish(ctx,s->length-3,true); return; }
    unsigned rank=px_below(&ctx->rng,free);
    for (int i=0;i<N;++i)
        if (!px_bit(s->occupied,i) && rank--==0) { s->food=(uint16_t)i; return; }
}
static bool init(GameContext *ctx,void *state) {
    Snake *s=state;
    s->length=3; s->dir=DIR_RIGHT;
    for (unsigned i=0;i<3;++i) {
        s->cells[i]=(uint16_t)(6*W+12+i); px_bit_set(s->occupied,s->cells[i],true);
    }
    food(ctx,s); return true;
}
static void move(GameContext *ctx,Snake *s) {
    if (s->turn) { s->dir=s->turn; s->turn=DIR_NONE; }
    unsigned head=(s->start+s->length-1)%N, tail=s->cells[s->start];
    int next=px_neighbor(s->cells[head],s->dir,W,H);
    bool grow=next==s->food;
    if (next<0 || (px_bit(s->occupied,(unsigned)next) && (grow || (unsigned)next!=tail))) {
        px_finish(ctx,s->length-3,false); return;
    }
    if (grow) ++s->length;
    else { px_bit_set(s->occupied,tail,false); s->start=(s->start+1)%N; }
    s->cells[(head+1)%N]=(uint16_t)next;
    px_bit_set(s->occupied,(unsigned)next,true);
    if (grow) food(ctx,s);
}
static void update(GameContext *ctx,void *state,const InputState *in) {
    Snake *s=state;
    Direction dir=in->left.dir;
    if (!s->turn && dir && dir!=s->dir && abs((int)dir-(int)s->dir)!=2) s->turn=dir;
    unsigned eaten=s->length-3, speed=eaten<20?14-eaten/2:4;
    if (++s->elapsed>=speed) { s->elapsed=0; move(ctx,s); }
}
static void render(const GameContext *ctx,const void *state,Renderer *r) {
    const Snake *s=state; (void)ctx;
    hud(r,"FOOD",s->length-3,NULL,0); px_rect(r,1,9,126,54);
    for (unsigned i=0;i<s->length;++i) {
        unsigned c=s->cells[(s->start+i)%N];
        px_fill(r,2+4*(int)(c%W),10+4*(int)(c/W),i+1==s->length?4:3,3);
    }
    px_rect(r,2+4*(s->food%W),10+4*(s->food/W),3,3);
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Snake s={0}; GameContext ctx={.rng={20}};
    init(&ctx,&s);
    update(&ctx,&s,&(InputState){.left={.dir=DIR_LEFT}});
    CHECK(!s.turn);
    s.food=s.cells[2]+1; move(&ctx,&s);
    CHECK(s.length==4 && !px_bit(s.occupied,s.food));
    s=(Snake){.length=4,.dir=DIR_LEFT,.food=20,.cells={0,1,W+1,W},.turn=DIR_UP};
    for (unsigned i=0;i<4;++i) px_bit_set(s.occupied,s.cells[i],true);
    move(&ctx,&s);
    CHECK(!ctx.done && s.cells[4]==0 && px_bit(s.occupied,0));
    s.length=N; food(&ctx,&s);
    return ctx.done && ctx.won && ctx.score==N-3;
}
#endif
GAME(game_snake,1,CAT_CLASSIC,Snake,"SNAKE","Eat food and avoid walls and your own tail.",
     "LS turns. One turn per step.",
     "Food grows your snake and speeds it up. You cannot turn straight back. Hit a wall or your body and you lose. Fill the board to win.",NULL,0,false);

