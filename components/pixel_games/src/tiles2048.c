#include "game.h"
typedef struct {
    uint8_t tile[16],previous[16];
    uint32_t score,old_score;
    Rng old_rng;
    bool undo;
} Tiles;
static unsigned coord(Direction d,unsigned line_id,unsigned index) {
    switch (d) {
    case DIR_UP: return index*4+line_id;
    case DIR_DOWN: return (3-index)*4+line_id;
    case DIR_RIGHT: return line_id*4+3-index;
    default: return line_id*4+index;
    }
}
static bool shift(Tiles *s,Direction d) {
    bool changed=false;
    for (unsigned line_id=0;line_id<4;++line_id) {
        unsigned count=0;
        uint8_t seq[4]={0},out[4]={0};
        for (unsigned j=0;j<4;++j) {
            unsigned k=coord(d,line_id,j);
            if (s->tile[k]) seq[count++]=s->tile[k];
        }
        for (unsigned j=0,k=0;j<count;++j,++k) {
            out[k]=seq[j];
            if (j+1<count && seq[j]==seq[j+1]) { ++out[k]; ++j; s->score+=1u<<out[k]; }
        }
        for (unsigned j=0;j<4;++j) {
            unsigned k=coord(d,line_id,j);
            if (s->tile[k]!=out[j]) { changed=true; s->tile[k]=out[j]; }
        }
    }
    return changed;
}
static void add(GameContext *c,Tiles *s) {
    unsigned free=0;
    for (unsigned i=0;i<16;++i) if (!s->tile[i]) ++free;
    if (!free) return;
    unsigned k=px_below(&c->rng,free);
    for (unsigned i=0;i<16;++i) if (!s->tile[i] && !k--) {
        s->tile[i]=(uint8_t)(px_below(&c->rng,10)==0?2:1); break;
    }
}
static bool moves(const Tiles *s) {
    for (int i=0;i<16;++i) {
        uint8_t t=s->tile[i];
        if (!t || (i%4!=3 && t==s->tile[i+1]) || (i<12 && t==s->tile[i+4])) return true;
    }
    return false;
}
static bool init(GameContext *c,void *p) {
    add(c,p); add(c,p); return true;
}
static void update(GameContext *c,void *p,const InputState *in) {
    Tiles *s=p;
    if (in->left.click.pressed && s->undo) {
        memcpy(s->tile,s->previous,16); s->score=s->old_score; c->rng=s->old_rng;
        s->undo=false;
    } else if (in->left.edge && in->left.dir) {
        uint8_t before[16]; memcpy(before,s->tile,16);
        uint32_t score=s->score;
        if (shift(s,in->left.dir)) {
            memcpy(s->previous,before,16);
            s->old_score=score; s->old_rng=c->rng; s->undo=true;
            add(c,s);
        }
        for (int i=0;i<16;++i) if (s->tile[i]>=11) { px_finish(c,s->score,true); return; }
        if (!moves(s)) px_finish(c,s->score,false);
    }
}
static void render(const GameContext *c,const void *p,Renderer *r) {
    const Tiles *s=p; (void)c;
    hud(r,"SCORE",s->score,NULL,0);
    if (s->undo) px_text(r,94,1,"L3 UNDO");
    for (int i=0;i<16;++i) {
        int x=1+32*(i%4),y=9+13*(i/4);
        px_rect(r,x,y,30,12);
        unsigned v=s->tile[i];
        if (v) px_number(r,x+9,y+4,1u<<v);
        else px_pixel(r,x+14,y+6,true);
    }
}
#ifdef PIXEL_GAME_TESTS
static bool test(void) {
    Tiles s={.tile={1,1,1,1}};
    CHECK(shift(&s,DIR_LEFT) && s.tile[0]==2 && s.tile[1]==2 && !s.tile[2] && s.score==8);
    s=(Tiles){.tile={1,1,2}};
    CHECK(shift(&s,DIR_LEFT) && s.tile[0]==2 && s.tile[1]==2);
    GameContext c={.rng={44}};
    s=(Tiles){.tile={1}};
    update(&c,&s,&(InputState){.left={.dir=DIR_LEFT,.edge=true}});
    CHECK(c.rng.state==44 && !s.undo);
    update(&c,&s,&(InputState){.left={.dir=DIR_RIGHT,.edge=true}});
    CHECK(c.rng.state!=44 && s.undo);
    update(&c,&s,&(InputState){.left={.click={.pressed=true}}});
    CHECK(c.rng.state==44 && s.tile[0]==1 && !s.tile[3]);
    for (unsigned i=0;i<16;++i) s.tile[i]=(uint8_t)(1+(i+i/4)%2);
    update(&c,&s,&(InputState){.left={.dir=DIR_LEFT,.edge=true}});
    return c.done && !c.won;
}
#endif
GAME(game_tiles,9,CAT_PUZZLE,Tiles,"2048","Merge pairs until a tile reaches 2048.",
     "Flick LS to slide all tiles. L3 undoes one move.",
     "Equal tiles merge once per move. A tile appears only after a valid slide. Reach 2048 to win. If no moves remain, you lose.",NULL,0,false);

