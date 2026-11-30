#include "pixel/input.h"
#include <math.h>

Calibration px_cal_defaults(void) {
    Calibration c = { .deadzone=18 };
    for (unsigned i=0;i<PX_AXES;++i) c.axis[i]=(AxisCal){0,2048,4095};
    return c;
}
bool px_cal_valid(const Calibration *c) {
    if (c->invert>=16 || c->deadzone<5 || c->deadzone>45) return false;
    for (unsigned i=0;i<PX_AXES;++i) {
        AxisCal a=c->axis[i];
        if (a.max>4095 || (int)a.center-a.min<180 || (int)a.max-a.center<180) return false;
    }
    return true;
}
static float norm(uint16_t raw, AxisCal a) {
    int delta=(int)raw-a.center;
    int span=delta>=0 ? a.max-a.center : a.center-a.min;
    return span>0 ? px_clamp((float)delta/span,-1,1) : 0;
}
Vec px_normalize(const RawInput *raw, const Calibration *c, unsigned stick) {
    if (stick>1) return px_vec(0,0);
    unsigned x=stick*2, y=x+1;
    Vec v=px_vec(norm(raw->axis[x],c->axis[x]),norm(raw->axis[y],c->axis[y]));
    if (c->invert&(1u<<x)) v.x=-v.x;
    if (c->invert&(1u<<y)) v.y=-v.y;
    float m=sqrtf(px_len2(v)), dead=c->deadzone*0.01f;
    if (m<=dead || dead>=1) return px_vec(0,0);
    return px_mul(v,(px_clamp(m,0,1)-dead)/((1-dead)*m));
}
Direction px_direction(Vec v, Direction current) {
    if (current>=DIR_UP && current<=DIR_LEFT &&
        v.x*px_dx[current]+v.y*px_dy[current]>=0.35f) {
        float other=px_dx[current] ? fabsf(v.y) : fabsf(v.x);
        if (other<0.55f || other <= (px_dx[current] ? fabsf(v.x) : fabsf(v.y))+0.12f)
            return current;
    }
    if (fabsf(v.x)>=fabsf(v.y)) return fabsf(v.x)>=0.55f ? (v.x>0?DIR_RIGHT:DIR_LEFT) : DIR_NONE;
    return fabsf(v.y)>=0.55f ? (v.y>0?DIR_DOWN:DIR_UP) : DIR_NONE;
}
uint8_t px_direction8(Vec v, uint8_t current) {
    unsigned bits=0;
    if (-v.y >= ((current&1)?0.35f:0.55f)) bits|=1;
    if ( v.x >= ((current&2)?0.35f:0.55f)) bits|=2;
    if ( v.y >= ((current&4)?0.35f:0.55f)) bits|=4;
    if (-v.x >= ((current&8)?0.35f:0.55f)) bits|=8;
    return (uint8_t)bits;
}
static void button_sample(Debounce *d, bool raw, uint64_t now) {
    if (d->raw!=raw) { d->raw=raw; d->changed=now; }
    if (now-d->changed>=20000) {
        if (raw!=d->held) {
            d->held=raw;
            if (raw) {
                d->down=now;
                d->long_sent=false;
                if (!d->blocked) d->pending.pressed=true;
            } else if (!d->blocked) {
                d->pending.released=true;
                d->pending.held_ms=(uint32_t)((now-d->down)/1000);
            }
        }
        if (!raw) d->blocked=false;
    }
    if (d->held && !d->blocked) {
        d->pending.held_ms=(uint32_t)((now-d->down)/1000);
        if (!d->long_sent && d->pending.held_ms>=1500) {
            d->long_sent=true;
            d->pending.long_pressed=true;
        }
    }
    d->pending.held=d->held && !d->blocked;
}
void px_input_sample(InputTracker *in, RawInput raw, const Calibration *cal, uint64_t now) {
    in->raw=raw;
    for (unsigned i=0;i<PX_BUTTONS;++i)
        button_sample(&in->button[i],(raw.buttons & (1u<<i))!=0,now);
    for (unsigned i=0;i<2;++i) {
        DirectionInput *s=&in->stick[i];
        Vec v=px_normalize(&raw,cal,i);
        if (s->blocked && px_len2(v)<=0.35f*0.35f) s->blocked=false;
        in->axis[i]=s->blocked ? px_vec(0,0) : v;
        Direction dir=px_direction(in->axis[i],s->dir);
        if (dir!=s->dir) {
            s->dir=dir;
            if (dir!=DIR_NONE) {
                s->pending=dir;
                s->edge=true;
            }
            s->next=now+300000;
        } else if (dir && now>=s->next) {
            if (!s->edge) s->pending=dir;
            s->next=now+120000;
        }
    }
}
static Button take_button(Debounce *d) {
    Button b=d->pending;
    d->pending=(Button){.held=b.held,.held_ms=b.held?b.held_ms:0};
    return b;
}
InputState px_input_take(InputTracker *in) {
    InputState result={0};
    Stick *sticks[2]={&result.left,&result.right};
    for (unsigned i=0;i<2;++i) {
        DirectionInput *s=&in->stick[i];
        *sticks[i]=(Stick){in->axis[i],s->pending?s->pending:s->dir,s->edge,
                          s->pending!=DIR_NONE,take_button(&in->button[i])};
        s->pending=DIR_NONE;
        s->edge=false;
    }
    result.start=take_button(&in->button[PX_START]);
    result.select=take_button(&in->button[PX_SELECT]);
    return result;
}
void px_input_block(InputTracker *in) {
    for (unsigned i=0;i<PX_BUTTONS;++i) {
        Debounce *b=&in->button[i];
        b->blocked=b->raw || b->held;
        b->pending=(Button){0};
    }
    for (unsigned i=0;i<2;++i) {
        in->stick[i]=(DirectionInput){.blocked=px_len2(in->axis[i])>0.35f*0.35f || in->stick[i].blocked};
        in->axis[i]=px_vec(0,0);
    }
}
