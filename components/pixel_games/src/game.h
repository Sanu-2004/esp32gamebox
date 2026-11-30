#ifndef PIXEL_GAME_HELPERS_H
#define PIXEL_GAME_HELPERS_H
#include "pixel/engine.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef PIXEL_GAME_TESTS
#define GAME_TEST test
#else
#define GAME_TEST NULL
#endif
#define GAME(symbol,number,cat,type,name,goal,keys,rules,options,count,timed) \
    const GameDef symbol={number,cat,name,goal,keys,rules,options,count,timed, \
        sizeof(type),_Alignof(type),init,update,render,NULL,GAME_TEST}
#define CHECK(expression) do { if (!(expression)) return false; } while(0)
enum { GAME_HZ=60 };
#define GAME_DT (1.0f/GAME_HZ)
#define PI_F 3.14159265358979323846f
static inline bool stepped(Stick s) { return s.dir && (s.edge || s.repeat); }
static inline float random_float(Rng *r) { return (float)px_below(r,65536)/65536.0f; }
static inline Vec heading_vec(float radians) { return px_vec(cosf(radians),sinf(radians)); }
static inline void hud(Renderer *r,const char *label,uint32_t score,const char *label2,uint32_t value) {
    px_text(r,1,1,label); px_number(r,1+px_measure(label)+5,1,score);
    if (label2) { px_text(r,75,1,label2); px_number(r,75+px_measure(label2)+5,1,value); }
    px_hline(r,0,7,128);
}
static inline void dot(Renderer *r,Vec p) { px_pixel(r,(int)p.x,(int)p.y,true); }
static inline void circle(Renderer *r,Vec p,int radius,bool solid) {
    px_circle(r,(int)p.x,(int)p.y,radius,solid);
}
static inline void line(Renderer *r,Vec a,Vec b) { px_line(r,(int)a.x,(int)a.y,(int)b.x,(int)b.y); }
static inline float wrap(float value,float origin,float period) {
    if (value<origin) return value+period;
    if (value>=origin+period) return value-period;
    return value;
}
static inline Vec bounded(Vec p,float radius) {
    return px_vec(px_clamp(p.x,radius,127-radius),px_clamp(p.y,8+radius,63-radius));
}
static inline unsigned seconds(uint32_t ticks) { return ticks/GAME_HZ+1u; }
#endif

