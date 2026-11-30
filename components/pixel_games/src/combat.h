#ifndef PIXEL_COMBAT_H
#define PIXEL_COMBAT_H
#include "game.h"

enum { ENEMY_MAX=32, BULLET_MAX=48 };
typedef enum { TEAM_PLAYER, TEAM_HOSTILE, TEAM_ECHO } Team;
typedef struct { Vec p,v; float life; uint8_t damage,pierce; Team team; } Projectile;
typedef struct { Vec p,v; float timer; uint8_t hp,kind; } Enemy;
typedef struct {
    Vec player,aim,velocity;
    Projectile bullets[BULLET_MAX];
    Enemy enemies[ENEMY_MAX];
    Particles particles;
    uint16_t fire,dash,guard;
    uint8_t hp;
    uint32_t kills;
} Combat;
typedef void (*Defeated)(void *,Vec,unsigned);

bool projectile_add(Projectile *pool,unsigned count,Vec p,Vec v,float life,
                    Team team,unsigned damage,unsigned pierce);
void combat_init(Combat *a,unsigned hp);
void combat_move(Combat *a,Vec movement,float speed,bool dash);
bool combat_spawn(Combat *a,Rng *r,unsigned kind,unsigned hp);
bool combat_shoot(Combat *a,Vec aim,unsigned period,unsigned damage,unsigned pierce,float life);
void combat_tick(Combat *a,float scale,float enemy_speed,Defeated defeated,void *arg);
void combat_render(const Combat *a,Renderer *r);
unsigned combat_count(const Combat *a);
#endif
