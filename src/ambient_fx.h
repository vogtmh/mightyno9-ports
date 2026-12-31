#ifndef MN9_AMBIENT_FX_H
#define MN9_AMBIENT_FX_H
/* The level's placed Emitter actors (fires, smoke): running while in view, in their own effect world so gameplay
   effects never compete with them for instances. */
#include <string.h>

#include "level.h"
#include "particles.h"
#include "viewer.h"

#define AMBIENT_MAX 256
/* Systems start this long before they come into view, as if they had been burning all along. */
#define AMBIENT_WARM_SECONDS 2.0f

/* Distance on the stage plane (Y, Z) from the camera: the view centre. */
static inline float ambient_view_distance(const Camera *cam, const float pos[3]) {
    return fabsf(pos[1] - cam->pos[1]) + fabsf(pos[2] - cam->pos[2]);
}

typedef struct {
    int system[AMBIENT_MAX], handle[AMBIENT_MAX];
    uint32_t count, running;
    int rain_system, rain_handle;
    int reserved_system;  /* system ID + 1 */
    int reserve_updraft;
} AmbientFx;

static inline void ambient_fx_init(AmbientFx *a, const Level *level, const EffectLibrary *lib) {
    memset(a, 0, sizeof(*a));
    a->rain_system = lib ? effects_find(lib, "stage_rain") : -1;
    a->rain_handle = -1;
    for (uint32_t i = 0; lib && i < level->emitter_count && a->count < AMBIENT_MAX; i++) {
        char name[33];
        memcpy(name, level->emitters[i].system, 32);
        name[32] = 0;
        a->system[a->count] = effects_find(lib, name);
        if (strcmp(name, "bs12_BackMonitor") == 0) a->reserved_system = a->system[a->count] + 1;
        if (!a->reserve_updraft && a->system[a->count] >= 0) {
            const FxSystem *s = &lib->systems[a->system[a->count]];
            for (uint32_t j = 0; j < s->count; j++)
                a->reserve_updraft |= lib->emitters[s->first + j].material == FX_MAT_UPDRAFT;
        }
        a->handle[a->count++] = -1;
    }
}

/* Starts emitters entering the view (plus a margin) and removes those that left it. */
static inline void ambient_fx_update(AmbientFx *a, EffectWorld *w, const Level *level, const View *view,
                                     const Camera *cam) {
    a->running = 0;
    w->reserve_updraft = a->reserve_updraft;
    for (uint32_t i = 0; i < a->count; i++) {
        if (a->system[i] < 0) continue;
        const LevelEmitter *e = &level->emitters[i];
        const float radius = w->lib->systems[a->system[i]].radius * e->scale;
        const int alive = a->handle[i] >= 0 && w->inst[a->handle[i] & 0xff].alive &&
                          w->inst[a->handle[i] & 0xff].generation == (uint32_t)a->handle[i] >> 8;
        if (!alive) a->handle[i] = -1;
        /* Hysteresis: start at 1.5x the bound, stop only beyond 2x. */
        if (a->handle[i] < 0 && view_visible(view, cam, e->pos, radius * 1.5f + 200.0f)) {
            a->handle[i] = fx_spawn(w, a->system[i], e->pos);
            /* A full world (the Power Plant's many siren lamps) gives the slot of the system farthest from the view
               centre to a nearer one. */
            if (a->handle[i] < 0) {
                int victim = -1;
                float farthest = ambient_view_distance(cam, e->pos);
                for (uint32_t j = 0; j < a->count; j++) {
                    if (a->handle[j] < 0) continue;
                    const float d = ambient_view_distance(cam, level->emitters[j].pos);
                    if (d > farthest) farthest = d, victim = (int)j;
                }
                if (victim >= 0) {
                    fx_kill(w, a->handle[victim]);
                    a->handle[victim] = -1;
                    a->handle[i] = fx_spawn(w, a->system[i], e->pos);
                }
            }
            fx_set_scale(w, a->handle[i], e->scale);
            if (level->emitter_rotation) {
                const float *rotation = level->emitter_rotation[i];
                fx_set_orientation(w, a->handle[i], rotation[0], rotation[1], rotation[2]);
            }
            fx_warm(w, a->handle[i], AMBIENT_WARM_SECONDS);
        } else if (a->handle[i] >= 0 && !view_visible(view, cam, e->pos, radius * 2.0f + 400.0f)) {
            fx_kill(w, a->handle[i]);
            a->handle[i] = -1;
        }
        a->running += a->handle[i] >= 0;
    }
}

/* Graphics menu: animations off removes every running level emitter. */
static inline void ambient_fx_weather(AmbientFx *a, EffectWorld *w, int raining, float player_y) {
    if (!raining || a->rain_system < 0) {
        fx_kill(w, a->rain_handle);
        a->rain_handle = -1;
        return;
    }
    const float origin[3] = {0, player_y, 0};
    const int alive = a->rain_handle >= 0 && w->inst[a->rain_handle & 0xff].alive &&
                      w->inst[a->rain_handle & 0xff].generation == (uint32_t)a->rain_handle >> 8;
    if (!alive) {
        a->rain_handle = fx_spawn(w, a->rain_system, origin);
        fx_warm(w, a->rain_handle, .8f);
    } else fx_move(w, a->rain_handle, origin);
    a->running += a->rain_handle >= 0;
}

static inline void ambient_fx_stop(AmbientFx *a, EffectWorld *w) {
    fx_kill(w, a->rain_handle);
    a->rain_handle = -1;
    for (uint32_t i = 0; i < a->count; i++) {
        fx_kill(w, a->handle[i]);
        a->handle[i] = -1;
    }
    a->running = 0;
}

#endif
