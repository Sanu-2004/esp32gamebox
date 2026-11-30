#include "game.h"
enum { W=17,H=9,N=W*H };
typedef struct {
    uint8_t field[N], player, ghosts[3], stage,lives,remaining;
    uint16_t queue[N], fright;
    int16_t distance[N];
    Direction dir,turn,ghost_dir[3];
    uint16_t score;
} Pac;
static const uint8_t starts[]={W+1,W+W-2,(H-2)*W+W-2,(H-2)*W+1};
static bool pass(void *arg,int pos,Direction d,int next) {
    const Pac *s=arg; (void)pos; (void)d;
    return s->field[next]!=4;
}
static void layout(Pac *s) {
    s->remaining=0; s->fright=0; s->dir=s->turn=DIR_NONE;
    s->player=starts[0];
    for(int y=0;y<H;++y) for(int x=0;x<W;++x) {
        int i=x+y*W;
        bool wall=!x || x==W-1 || !y || y==H-1 ||
                  (!(x%2) && !(y%2)) || (y==4 && (x==5 || x==11));
        s->field[i]=wall?4:1;
        if (!wall) ++s->remaining;
    }
    s->field[starts[0]]=0; --s->remaining;
    for (unsigned i=0;i<3;++i) {
        s->ghosts[i]=starts[i+1]; s->ghost_dir[i]=DIR_NONE;
        s->field[starts[i+1]]=2;
    }
}
static bool init(GameContext *c,void *p) {
    Pac *s=p; (void)c; s->lives=3; layout(s); return true;
}
static bool collision(GameContext *c,Pac *s) {
    for (unsigned g=0;g<3;++g) if (s->ghosts[g]==s->player) {
        if (s->fright) { s->ghosts[g]=starts[g+1]; s->score+=25; }
        else {
            if (!--s->lives) px_finish(c,s->score,false);
            s->player=starts[0]; s->dir=s->turn=DIR_NONE;
            for (unsigned k=0;k<3;++k) { s->ghosts[k]=starts[k+1]; s->ghost_dir[k]=DIR_NONE; }
            return true;
        }
    }
    return false;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Pac *s=p;
    if (in->left.dir) s->turn=in->left.dir;
    if (s->fright) --s->fright;
    if (c->ticks%8==0) {
        int next=px_neighbor(s->player,s->turn,W,H);
        if (next>=0 && s->field[next]!=4 && s->turn) s->dir=s->turn;
        next=px_neighbor(s->player,s->dir,W,H);
        if (next>=0 && s->field[next]!=4) s->player=(uint8_t)next;
        uint8_t pellet=s->field[s->player];
        if (pellet) {
            s->field[s->player]=0; s->score+=pellet==2?5:1;
            if (pellet==2) s->fright=300;
            if (!--s->remaining) {
                c->stages=++s->stage;
                if (s->stage==4) px_finish(c,s->score,true); else layout(s);
                return;
            }
        }
        if (collision(c,s)) return;
    }
    if (c->ticks%(15u-s->stage*2u)!=0) return;
    bool scatter=c->ticks%720<150;
    for (unsigned g=0;g<3;++g) {
        int start=scatter && !s->fright?starts[g+1]:s->player;
        px_bfs(W,H,start,pass,s,s->queue,s->distance);
        int at=s->ghosts[g],best=-1,best_val=-32767;
        Direction previous=s->ghost_dir[g];
        for (Direction d=DIR_UP;d<=DIR_LEFT;++d) {
            int next=px_neighbor(at,d,W,H);
            if (next<0 || s->distance[next]<0) continue;
            int val=(s->fright?s->distance[next]:-s->distance[next])*2;
            if (previous && abs((int)d-(int)previous)==2) val-=3;
            if (val>best_val) { best=next; best_val=val; s->ghost_dir[g]=d; }
        }
        if (best>=0) s->ghosts[g]=(uint8_t)best;
    }
    collision(c,s);
}
static Vec where(unsigned i) { return px_vec(5+7*(int)(i%W),11+6*(int)(i/W)); }
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Pac *s=p;
    hud(r,"DOTS",s->remaining,"LIVES",s->lives);
    for (unsigned i=0;i<N;++i) {
        Vec q=where(i);
        if (s->field[i]==4) px_rect(r,(int)q.x-3,(int)q.y-2,7,6);
        else if(s->field[i]==2) circle(r,q,1,false);
        else if(s->field[i]==1) dot(r,q);
    }
    Vec player=where(s->player); circle(r,player,2,true);
    if (c->ticks%12<6) px_pixel(r,(int)player.x+px_dx[s->dir]*2,(int)player.y+px_dy[s->dir]*2,false);
    for (unsigned i=0;i<3;++i) {
        Vec q=where(s->ghosts[i]); px_rect(r,(int)q.x-2,(int)q.y-2,5,5);
        if (!s->fright) { px_pixel(r,(int)q.x-1,(int)q.y,true); px_pixel(r,(int)q.x+1,(int)q.y,true); }
    }
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Pac s={0}; GameContext c={0}; init(&c,&s);
    CHECK(px_bfs(W,H,s.player,pass,&s,s.queue,s.distance)==s.remaining+1);
    s.player=starts[1]-1; c.ticks=8;
    update(&c,&s,&(InputState){.left={.dir=DIR_RIGHT}});
    CHECK(s.fright==300 && s.score==30 && s.lives==3);
    s.fright=0; s.lives=1; s.ghosts[0]=s.player;
    return collision(&c,&s) && c.done && !c.won;
}
#endif
GAME(game_pac,6,CAT_CLASSIC,Pac,"PAC MAZE","Eat every dot. Power pellets let you eat ghosts.",
     "LS steers. Hold a turn before the next junction.",
     "Eat all dots to advance. Touch a ghost and lose a life. Large pellets let you eat ghosts briefly. Clear four mazes before losing three lives.",NULL,0,false);

