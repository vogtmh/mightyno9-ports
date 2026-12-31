#ifndef MN9_MAP_LIGHTS_H
#define MN9_MAP_LIGHTS_H
/* Power Plant blackouts (MN9MapLightsVolume + MN9MapInfo_04 + Map06_Lights' Kismet). While Beck is inside a lights
   volume its area's lights cycle on (TimeOn) / off (TimeOff); every switch plays the area's Matinee, a 0.25 s
   Brightness flicker (forwards = off, reversed = on). The exporter baked each area's "lights off" lightmap right
   after its "lights on" one (level MN9W); this swaps them by rewriting the batches' lightmap index. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "level.h"

#define MAP_LIGHTS_FLICKER 0.25f
#define MAP_LIGHTS_MAX_VOLUMES 64
/* MN9MapLightsOff_Last's area (the last corridor and Dynatron's room): no volume, only scripted. */
#define MAP_LIGHTS_AREA_LAST 4
/* Default__MN9MapInfo_04.TimeLeft */
#define MAP_LIGHTS_TIME_LEFT 10.0f

enum { MAP_LIGHTS_EV_OFF = 1 };

typedef struct {
    int on[LEVEL_LIGHT_AREAS];
    float time_left[LEVEL_LIGHT_AREAS];
    float matinee[LEVEL_LIGHT_AREAS];  /* Matinee position 0..MAP_LIGHTS_FLICKER */
    int playing[LEVEL_LIGHT_AREAS];    /* +1 forwards (going out), -1 reversed */
    int active[MAP_LIGHTS_MAX_VOLUMES], deactivating[MAP_LIGHTS_MAX_VOLUMES], touching[MAP_LIGHTS_MAX_VOLUMES];
    int active_volume;                 /* MapInfo.ActiveLightsVolumes[0]-like: the volume ticking, -1 = none */
    int32_t *base;                     /* the batches' "lights on" lightmaps */
    int dark[LEVEL_LIGHT_AREAS];       /* what the batches show now */
    int suspended;                     /* DemoStart: every volume OnToggle(off) until DemoEnd */
    unsigned events;
} MapLights;

/* InterpData_1's Brightness keys (constant interpolation): 0.3 / 0 every 0.05 s, 0 from 0.25 s. */
static inline int map_lights_lit_at(float t) {
    if (t >= MAP_LIGHTS_FLICKER) return 0;
    return ((int)(t / 0.05f) & 1) == 0;
}

static inline void map_lights_reset(MapLights *m, Level *level) {
    int32_t *base = m->base;
    memset(m, 0, sizeof(*m));
    m->base = base;
    m->active_volume = -1;
    for (int a = 0; a < LEVEL_LIGHT_AREAS; a++) m->on[a] = 1, m->time_left[a] = MAP_LIGHTS_TIME_LEFT;
    if (base)
        for (uint32_t i = 0; i < level->batch_count; i++) level->batches[i].lightmap = base[i];
}

/* 0 = the level has no switchable lights (m stays inert). */
static inline int map_lights_init(MapLights *m, Level *level) {
    memset(m, 0, sizeof(*m));
    m->active_volume = -1;
    if (!level->batch_light_area || level->light_volume_count > MAP_LIGHTS_MAX_VOLUMES) return 0;
    m->base = malloc((level->batch_count ? level->batch_count : 1) * sizeof(int32_t));
    if (!m->base) return 0;
    for (uint32_t i = 0; i < level->batch_count; i++) m->base[i] = level->batches[i].lightmap;
    map_lights_reset(m, level);
    return 1;
}

static inline void map_lights_free(MapLights *m) {
    free(m->base);
    memset(m, 0, sizeof(*m));
}

/* Enemies.lights_off: bit a while area a's lights are out (0 for a level without switchable lights). */
static inline unsigned map_lights_off_mask(const MapLights *m) {
    unsigned mask = 0;
    for (int a = 0; m->base && a < LEVEL_LIGHT_AREAS; a++)
        if (!m->on[a]) mask |= 1u << a;
    return mask;
}

static inline int map_lights_area_active(const MapLights *m, const Level *level, uint32_t area) {
    for (uint32_t v = 0; v < level->light_volume_count; v++)
        if (m->active[v] && level->light_volumes[v].area == area) return 1;
    return 0;
}

static inline void map_lights_switch(MapLights *m, uint32_t area, int on) {
    m->on[area] = on;
    m->playing[area] = on ? -1 : 1;
    if (!on) m->events |= MAP_LIGHTS_EV_OFF;
}

/* A scripted Matinee (ForceBattle0N_Lights_OFF / _ON) on area a's lights, whatever the volumes do. */
static inline void map_lights_force(MapLights *m, uint32_t area, int on) {
    if (m->base && area < LEVEL_LIGHT_AREAS && m->on[area] != on) map_lights_switch(m, area, on);
}

/* The light area the exporter gave scenery inside box (y0, z0, y1, z1): the nearest volume's, -1 = none. */
static inline int map_lights_area_near(const Level *level, const float box[4]) {
    int best = -1;
    float gap = 2400.0f;  /* VOLUME_MARGIN */
    for (uint32_t v = 0; v < level->light_volume_count; v++) {
        const float *b = level->light_volumes[v].box;
        const float dy = fmaxf(fmaxf(b[0] - box[2], box[0] - b[2]), 0.0f);
        const float dz = fmaxf(fmaxf(b[1] - box[3], box[1] - b[3]), 0.0f);
        const float d = fmaxf(dy, dz);
        if (d <= gap && (best < 0 || d < gap)) gap = d, best = (int)level->light_volumes[v].area;
    }
    return best;
}

/* feet_y / feet_z: Beck's feet; the touch test uses his collision cylinder (radius 34, height 128). */
static inline void map_lights_update(MapLights *m, Level *level, float feet_y, float feet_z, float dt) {
    m->events = 0;
    if (!m->base) return;
    for (uint32_t v = 0; v < level->light_volume_count; v++) {
        const LevelLightVolume *vol = &level->light_volumes[v];
        const int touching = feet_y + 34.0f > vol->box[0] && feet_y - 34.0f < vol->box[2] &&
                             feet_z + 128.0f > vol->box[1] && feet_z < vol->box[3];
        if (touching && !m->touching[v]) {
            /* Touch: a volume entering an idle area clamps the time left to its own phase length. */
            if (!map_lights_area_active(m, level, vol->area)) {
                const float limit = m->on[vol->area] ? vol->time_on : vol->time_off;
                if (limit < m->time_left[vol->area]) m->time_left[vol->area] = limit;
                if (m->active_volume < 0) m->active_volume = (int)v;
                m->active[v] = 1;
            }
        } else if (!touching && m->touching[v]) {
            /* UnTouch: an area left in the dark keeps ticking until its lights are back. */
            if (m->active_volume == (int)v) m->active_volume = -1;
            const int was = m->active[v];
            m->active[v] = 0;
            if (was && !m->on[vol->area]) m->active[v] = 1, m->deactivating[v] = 1;
            else m->deactivating[v] = 0;
        }
        m->touching[v] = touching;
    }
    for (uint32_t v = 0; v < level->light_volume_count && !m->suspended; v++) {
        const LevelLightVolume *vol = &level->light_volumes[v];
        if (!m->active[v] || (m->active_volume >= 0 && m->active_volume != (int)v && !m->deactivating[v])) continue;
        const uint32_t a = vol->area;
        if (vol->time_on == 0.0f) {
            if (m->on[a]) map_lights_switch(m, a, 0);
            continue;
        }
        if (vol->time_off == 0.0f) {
            if (!m->on[a]) map_lights_switch(m, a, 1);
            continue;
        }
        m->time_left[a] -= dt;
        if (m->time_left[a] < 0.0f) {
            const int on = !m->on[a];
            map_lights_switch(m, a, on);
            m->time_left[a] = on ? vol->time_on : vol->time_off;
            if (on && m->deactivating[v]) m->active[v] = 0, m->deactivating[v] = 0;
        }
    }
    int dark[LEVEL_LIGHT_AREAS], changed = 0;
    for (int a = 0; a < LEVEL_LIGHT_AREAS; a++) {
        if (m->playing[a]) {
            m->matinee[a] += (float)m->playing[a] * dt;
            if (m->matinee[a] <= 0.0f) m->matinee[a] = 0.0f, m->playing[a] = 0;
            if (m->matinee[a] >= MAP_LIGHTS_FLICKER) m->matinee[a] = MAP_LIGHTS_FLICKER, m->playing[a] = 0;
        }
        dark[a] = !map_lights_lit_at(m->matinee[a]);
        changed |= dark[a] != m->dark[a];
    }
    if (!changed) return;
    memcpy(m->dark, dark, sizeof(dark));
    for (uint32_t i = 0; i < level->batch_count; i++) {
        const int a = level->batch_light_area[i];
        level->batches[i].lightmap = m->base[i] + (a >= 0 && dark[a]);
    }
}

#endif
