#include "pixel/support.h"
#include <limits.h>
#include <math.h>
#include <string.h>

void px_arena_init(Arena *a, void *memory, size_t capacity) {
    bool valid=memory && capacity<=UINTPTR_MAX-(uintptr_t)memory;
    *a = (Arena){ .memory=valid?memory:NULL, .capacity=valid?capacity:0 };
}
void *px_arena_alloc(Arena *a, size_t size, size_t align) {
    if (!a->memory || !size || !align || (align & (align-1))) return NULL;
    uintptr_t base = (uintptr_t)a->memory + a->used;
    size_t pad = (size_t)((0u - base) & (align - 1));
    size_t remaining = a->capacity - a->used;
    if (pad > remaining || size > remaining - pad) return NULL;
    void *result = a->memory + a->used + pad;
    a->used += pad + size;
    if (a->used > a->peak) a->peak = a->used;
    memset(result, 0, size);
    return result;
}
void px_arena_reset(Arena *a) { a->used = 0; }

uint32_t px_random(Rng *r) {
    uint32_t x = r->state ? r->state : UINT32_C(0x193a6754);
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return r->state = x;
}
uint32_t px_below(Rng *r, uint32_t limit) {
    return (uint32_t)(((uint64_t)px_random(r) * limit) >> 32);
}
Vec px_unit(Vec v) {
    float sq = px_len2(v);
    return sq > 0 ? px_mul(v, 1.0f/sqrtf(sq)) : px_vec(0,0);
}
Vec px_limit(Vec v, float limit) {
    return px_len2(v) > limit*limit ? px_mul(px_unit(v),limit) : v;
}
bool px_box(Vec p, Vec origin, Vec size) {
    return p.x >= origin.x && p.y >= origin.y &&
           p.x < origin.x+size.x && p.y < origin.y+size.y;
}
bool px_circle_hit(Vec a, Vec b, float radius) {
    return px_len2(px_sub(a,b)) <= radius*radius;
}
bool px_segment_hit(Vec a, Vec b, Vec p, float radius) {
    Vec ab = px_sub(b,a);
    float length = px_len2(ab);
    float t = length > 0 ? px_clamp(px_dot(px_sub(p,a),ab)/length,0,1) : 0;
    return px_circle_hit(px_add(a,px_mul(ab,t)),p,radius);
}
const int8_t px_dx[5] = {0,0,1,0,-1}, px_dy[5] = {0,-1,0,1,0};
int px_neighbor(int cell, Direction dir, int w, int h) {
    if (cell < 0 || w <= 0 || h <= 0 || cell/w >= h || (unsigned)dir > DIR_LEFT)
        return -1;
    int x = cell%w + px_dx[dir], y = cell/w + px_dy[dir];
    return x>=0 && x<w && y>=0 && y<h ? y*w+x : -1;
}
int px_bfs(int w, int h, int start, GridEdge edge, void *arg, uint16_t *q, int16_t *d) {
    if (w <= 0 || h <= 0 || w > INT16_MAX / h || start < 0 || start >= w*h) return 0;
    for (int i=0;i<w*h;++i) d[i]=-1;
    int head=0, tail=0;
    d[start]=0;
    q[tail++]=(uint16_t)start;
    while (head<tail) {
        int p=q[head++];
        for (Direction dir=DIR_UP;dir<=DIR_LEFT;++dir) {
            int n=px_neighbor(p,dir,w,h);
            if (n<0 || d[n]>=0 || (edge && !edge(arg,p,dir,n))) continue;
            d[n]=(int16_t)(d[p]+1);
            q[tail++]=(uint16_t)n;
        }
    }
    return tail;
}
void px_particle(Particles *pool, Vec p, Vec v, uint8_t life) {
    for (size_t i=0;i<sizeof pool->particles/sizeof pool->particles[0];++i)
        if (!pool->particles[i].life) {
            pool->particles[i]=(Particle){p,v,life};
            return;
        }
}
void px_particles_tick(Particles *pool, float dt) {
    for (size_t i=0;i<sizeof pool->particles/sizeof pool->particles[0];++i) {
        Particle *p=&pool->particles[i];
        if (p->life) { --p->life; p->p=px_add(p->p,px_mul(p->v,dt)); }
    }
}
