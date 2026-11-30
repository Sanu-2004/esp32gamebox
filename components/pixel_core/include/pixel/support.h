#ifndef PIXEL_SUPPORT_H
#define PIXEL_SUPPORT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { uint8_t *memory; size_t capacity, used, peak; } Arena;
void px_arena_init(Arena *a, void *memory, size_t capacity);
void *px_arena_alloc(Arena *a, size_t size, size_t align);
void px_arena_reset(Arena *a);

typedef struct { uint32_t state; } Rng;
uint32_t px_random(Rng *r);
uint32_t px_below(Rng *r, uint32_t limit);

typedef struct { float x, y; } Vec;
static inline Vec px_vec(float x, float y) { return (Vec){x, y}; }
static inline Vec px_add(Vec a, Vec b) { return px_vec(a.x+b.x, a.y+b.y); }
static inline Vec px_sub(Vec a, Vec b) { return px_vec(a.x-b.x, a.y-b.y); }
static inline Vec px_mul(Vec a, float s) { return px_vec(a.x*s, a.y*s); }
static inline float px_dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y; }
static inline float px_len2(Vec v) { return px_dot(v,v); }
static inline float px_clamp(float x,float lo,float hi) { return x<lo?lo:x>hi?hi:x; }
static inline float px_lerp(float a,float b,float t) { return a+(b-a)*t; }
Vec px_unit(Vec v);
Vec px_limit(Vec v, float limit);
bool px_box(Vec p, Vec origin, Vec size);
bool px_circle_hit(Vec a, Vec b, float radius);
bool px_segment_hit(Vec a, Vec b, Vec p, float radius);
static inline bool px_bit(const uint8_t *bits, unsigned n) { return (bits[n/8] >> (n%8)) & 1; }
static inline void px_bit_set(uint8_t *bits, unsigned n, bool on) {
    uint8_t mask = (uint8_t)(1u << (n%8));
    if (on) bits[n/8] |= mask; else bits[n/8] &= (uint8_t)~mask;
}
typedef enum { DIR_NONE, DIR_UP, DIR_RIGHT, DIR_DOWN, DIR_LEFT } Direction;
extern const int8_t px_dx[5], px_dy[5];
int px_neighbor(int cell, Direction dir, int w, int h);
typedef bool (*GridEdge)(void *, int, Direction, int);
/* Workspaces have w*h entries. Distances are -1 for unreachable cells. */
int px_bfs(int w, int h, int start, GridEdge edge, void *arg, uint16_t *queue, int16_t *dist);

typedef struct { Vec p, v; uint8_t life; } Particle;
typedef struct { Particle particles[24]; } Particles;
void px_particle(Particles *pool, Vec p, Vec v, uint8_t life);
void px_particles_tick(Particles *pool, float dt);
static inline bool px_cooldown(uint16_t *ticks) { if (*ticks) --*ticks; return !*ticks; }
static inline unsigned px_animation(unsigned ticks, unsigned period, unsigned frames) {
    return period && frames ? ticks / period % frames : 0;
}
#endif

