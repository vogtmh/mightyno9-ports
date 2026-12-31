#ifndef MN9_PRISON_VISUALS_H
#define MN9_PRISON_VISUALS_H
#include "dyn_lights.h"
#include "file_io.h"

typedef struct {
    float pos[3], radius, brightness, rgb[3];
} PrisonLight;
/* A corridor SceneCapture2DActor (Map08_SceneCapture_Lv0N): Location, Rotation (UE units), FieldOfView (degrees),
   FarPlane (0: none), FrameRate, and the Location of the Call_Monitor00_NN screen showing it. */
typedef struct {
    float pos[3], rot[3], fov, far, rate, screen[3];
} PrisonCapture;
#define PRISON_CAPTURES 8
typedef struct {
    PrisonLight lights[12];
    PrisonCapture captures[PRISON_CAPTURES];
    int ready, capture_count;
} PrisonVisuals;

/* MN9P v1: the lights; v2 appends a count and the captures. */
static inline int prison_visuals_load(PrisonVisuals *v, const char *path) {
    memset(v, 0, sizeof(*v));
    size_t size = 0;
    unsigned char *data = file_read_all(path, &size);
    if (!data) return 0;
    uint32_t version = 0, count = 0, captures = 0;
    const size_t lights_end = 12 + sizeof(v->lights);
    if (size >= 12) { memcpy(&version, data + 4, 4); memcpy(&count, data + 8, 4); }
    if (version == 2 && size >= lights_end + 4) memcpy(&captures, data + lights_end, 4);
    const int fits = version == 1 ? size == lights_end :
                     version == 2 && captures <= PRISON_CAPTURES && size == lights_end + 4 + captures * sizeof(PrisonCapture);
    if (fits && !memcmp(data, "MN9P", 4) && count == 12) {
        memcpy(v->lights, data + 12, sizeof(v->lights));
        memcpy(v->captures, data + lights_end + 4, version == 2 ? captures * sizeof(PrisonCapture) : 0);
        v->capture_count = (int)captures;
        v->ready = 1;
        for (int i = 0; i < 12; i++) {
            const PrisonLight *l = &v->lights[i];
            for (int k = 0; k < 3; k++)
                if (!isfinite(l->pos[k]) || !isfinite(l->rgb[k]) || l->rgb[k] < 0 || l->rgb[k] > 255) v->ready = 0;
            if (!isfinite(l->radius) || l->radius <= 0 || !isfinite(l->brightness) || l->brightness < 0) v->ready = 0;
        }
        for (int i = 0; i < v->capture_count; i++) {
            const PrisonCapture *c = &v->captures[i];
            float f[12];
            memcpy(f, c, sizeof(f));
            for (int k = 0; k < 12; k++)
                if (!isfinite(f[k])) v->ready = 0;
            if (c->fov <= 1 || c->fov >= 179 || c->far < 0 || c->rate <= 0) v->ready = 0;
        }
        if (!v->ready) v->capture_count = 0;
    }
    free(data);
    return v->ready;
}

/* MN9K v1 (Cryosphere's room): a count, then per capture a PrisonCapture record and its target aspect. */
static inline int prison_captures_load(PrisonVisuals *v, float *aspect, const char *path) {
    memset(v, 0, sizeof(*v));
    if (!path) return 0;
    size_t size = 0;
    unsigned char *data = file_read_all(path, &size);
    if (!data) return 0;
    uint32_t version = 0, count = 0;
    const size_t record = sizeof(PrisonCapture) + sizeof(float);
    if (size >= 12) { memcpy(&version, data + 4, 4); memcpy(&count, data + 8, 4); }
    if (version == 1 && count <= PRISON_CAPTURES && size == 12 + count * record && !memcmp(data, "MN9K", 4)) {
        v->ready = 1;
        for (uint32_t i = 0; i < count; i++) {
            float f[13];
            memcpy(f, data + 12 + i * record, sizeof(f));
            for (int k = 0; k < 13; k++)
                if (!isfinite(f[k])) v->ready = 0;
            memcpy(&v->captures[i], f, sizeof(PrisonCapture));
            aspect[i] = f[12];
            const PrisonCapture *c = &v->captures[i];
            if (c->fov <= 1 || c->fov >= 179 || c->far < 0 || c->rate <= 0 ||
                            !(aspect[i] > 0.1f && aspect[i] < 10)) v->ready = 0;
        }
        v->capture_count = v->ready ? (int)count : 0;
    }
    free(data);
    return v->ready;
}

/* The elevator room, lowered or not, and the approach from where its lamps are first drawn. Six overlapping lamps cost
   28 ms of GPU time in front of the boss door. */
#define PRISON_ELEVATOR_LAMP_RANGE 4700.0f  /* the combined lamp's radius + 2500, as in prison_visuals_lights */
static inline int prison_elevator_near(const Level *lv, const float cam[3]) {
    const int elevator = level_mover_find(lv, "CallElevator");
    return elevator >= 0 && (lv->mover_state[elevator].offset[2] < 0 ||
                             fabsf(lv->movers[elevator].location[1] - cam[1]) <= PRISON_ELEVATOR_LAMP_RANGE);
}

static inline void prison_visuals_lights(const PrisonVisuals *v, DynLights *d, const Level *lv,
                                         int alarm, const float cam[3], int broad_elevator) {
    if (!v->ready) return;
    const int elevator = level_mover_find(lv, "CallElevator");
    const int combined = broad_elevator && prison_elevator_near(lv, cam);
    for (int i = alarm ? 0 : 6; i < (combined ? 6 : 12); i++) {
        const PrisonLight *l = &v->lights[i];
        float pos[3];
        memcpy(pos, l->pos, sizeof(pos));
        if (i >= 6 && elevator >= 0) level_mover_point(lv, elevator, l->pos, pos);
        if (fabsf(pos[1] - cam[1]) > l->radius + 2500) continue;
        const DynLightKey key = {0, l->radius, l->brightness,
            {(unsigned char)l->rgb[0], (unsigned char)l->rgb[1], (unsigned char)l->rgb[2]}};
        dyn_lights_offer(d, dyn_light_at(pos, &key, 1), cam);
    }
    if (combined) {
        DynLight light = {0};
        for (int i = 6; i < 12; i++) {
            const PrisonLight *l = &v->lights[i];
            light.radius = fmaxf(light.radius, 2.0f * l->radius);
            for (int k = 0; k < 3; k++) {
                light.pos[k] += l->pos[k] / 6.0f;
                /* Visually tuned energy, not the sum of six lamps. */
                light.color[k] += dyn_srgb((unsigned char)l->rgb[k]) * l->brightness * (2.0f / 6.0f);
            }
        }
        float pos[3];
        level_mover_point(lv, elevator, light.pos, pos);
        memcpy(light.pos, pos, sizeof(pos));
        if (fabsf(light.pos[1] - cam[1]) <= light.radius + 2500)
            dyn_lights_offer(d, light, cam);
    }
}
#endif