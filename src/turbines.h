#ifndef MN9_TURBINES_H
#define MN9_TURBINES_H
/* Power Plant MN9Turbine wings (exported movers "EGP_Turbine_N", asset-importer level_extra.rs turbine_records):
   Roll += RotationSpeed (80000 / 65536 turns) per second about world X; Touch -> TakeDamage(myDamage 1000). */
#include <math.h>
#include <string.h>

#include "level.h"
#include "player.h"

#define TURBINE_MAX 16
#define TURBINE_SPEED 7.6699039f    /* 80000 * 2 pi / 65536 rad/s */
/* The wing's bristle tips are soft: Beck is hit inside this share of the drawn radius. */
#define TURBINE_TOUCH_SCALE 0.85f

typedef struct {
    const Level *level;
    const LevelMover *movers;  /* level->movers when scanned: a reloaded level rescans */
    int count, mover[TURBINE_MAX];
    float radius[TURBINE_MAX];
} Turbines;

/* Finds the turbine movers and their drawn radius (Y/Z extent of their batches about the location). */
static inline void turbines_scan(Turbines *t, const Level *level) {
    t->level = level;
    t->movers = level->movers;
    t->count = 0;
    for (uint32_t m = 0; m < level->mover_count && t->count < TURBINE_MAX; m++) {
        const LevelMover *mv = &level->movers[m];
        if (strncmp(mv->name, "EGP_Turbine_", 12)) continue;
        float r = 0.0f;
        for (uint32_t k = 0; level->batch_bounds && k < mv->batch_count; k++) {
            const LevelBounds *b = &level->batch_bounds[mv->batches[k]];
            for (int axis = 1; axis < 3; axis++)
                r = fmaxf(r, fmaxf(fabsf(b->max[axis] - mv->location[axis]), fabsf(b->min[axis] - mv->location[axis])));
        }
        t->mover[t->count] = (int)m;
        t->radius[t->count++] = r;
    }
}

/* Squared distance from (y, z) to the box y0, z0, y1, z1. */
static inline float turbine_box_dist2(const float box[4], float y, float z) {
    const float dy = y < box[0] ? box[0] - y : y > box[2] ? y - box[2] : 0.0f;
    const float dz = z < box[1] ? box[1] - z : z > box[3] ? z - box[3] : 0.0f;
    return dy * dy + dz * dz;
}

/* Spins the wings; returns 1 when Beck touched one this frame (already hurt). */
static inline int turbines_update(Turbines *t, Level *level, Player *player, float time) {
    if (t->level != level || t->movers != level->movers) turbines_scan(t, level);
    int hit = 0;
    for (int i = 0; i < t->count; i++) {
        LevelMoverState *s = &level->mover_state[t->mover[i]];
        s->roll = fmodf(time * TURBINE_SPEED, 6.2831853f);
        if (!player || s->hidden || s->destroyed || !player_vulnerable(player)) continue;
        const float *c = level->movers[t->mover[i]].location, r = t->radius[i] * TURBINE_TOUCH_SCALE;
        float box[4];
        player_box(player, box);
        if (r > 0.0f && turbine_box_dist2(box, c[1], c[2]) < r * r) {
            player_hurt(player, 1000, c[1]);
            hit = 1;
        }
    }
    return hit;
}

#endif
