#ifndef MN9_COLO_OPENING_H
#define MN9_COLO_OPENING_H

/* Authored Common.StartDemo motion and light data. The caller owns playback, visibility and teardown. */
#include "story_script.h"

#define COLO_OPENING_FILE "opening.bin"
#define COLO_CAMEO_FILE "cameo.bin"
#define COLO_OPENING_MAX_KEYS 96
#define COLO_OPENING_MAX_LIGHTS 8
#define COLO_OPENING_DEG .01745329252f

enum { COLO_OPENING_CAMERA, COLO_OPENING_AVIATOR, COLO_OPENING_BECK, COLO_OPENING_TRACKS };

typedef struct {
    float pos[3], rot[3]; /* initial actor transform; rot is pitch/yaw/roll radians */
    unsigned first[2], count[2]; /* position and Euler */
} ColoOpeningTrack;

typedef struct {
    float pos[3], radius, falloff, rgb[3]; /* linear RGB, multiplied by authored brightness */
} ColoOpeningLight;

typedef struct {
    int loaded;
    float length, fov; /* Matinee length, not the Kismet handoff time; horizontal FOV in degrees */
    unsigned light_count;
    ColoOpeningTrack track[COLO_OPENING_TRACKS];
    StoryKey keys[COLO_OPENING_MAX_KEYS];
    ColoOpeningLight lights[COLO_OPENING_MAX_LIGHTS];
} ColoOpeningData;

typedef struct {
    int loaded;
    float length, reveal;
    ColoOpeningTrack track;
    StoryKey keys[COLO_OPENING_MAX_KEYS];
} ColoCameoData;

static inline uint32_t colo_opening_u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline float colo_opening_f32(const uint8_t *p) {
    const uint32_t bits = colo_opening_u32(p);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline int colo_opening_read_track(ColoOpeningTrack *x, StoryKey *keys, unsigned *total,
                                          float length, const uint8_t **bytes, size_t *size) {
    if (*size < 32) return -1;
    const uint8_t *p = *bytes;
    for (int j = 0; j < 3; j++) {
        x->pos[j] = colo_opening_f32(p + 4 * j);
        x->rot[j] = colo_opening_f32(p + 12 + 4 * j);
        if (!isfinite(x->pos[j]) || !isfinite(x->rot[j])) return -1;
    }
    x->count[0] = colo_opening_u32(p + 24);
    x->count[1] = colo_opening_u32(p + 28);
    p += 32;
    *size -= 32;
    for (unsigned j = 0; j < 2; j++) {
        if (!x->count[j] || x->count[j] > COLO_OPENING_MAX_KEYS - *total || x->count[j] > *size / 44)
            return -1;
        x->first[j] = *total;
        float last = -1;
        for (unsigned k = 0; k < x->count[j]; k++, p += 44) {
            StoryKey *key = &keys[(*total)++];
            key->time = colo_opening_f32(p);
            key->mode = colo_opening_u32(p + 40);
            if (!isfinite(key->time) || key->time < 0 || key->time <= last || key->time > length || key->mode > 2)
                return -1;
            last = key->time;
            for (int a = 0; a < 3; a++) {
                key->value[a] = colo_opening_f32(p + 4 + 4 * a);
                key->arrive[a] = colo_opening_f32(p + 16 + 4 * a);
                key->leave[a] = colo_opening_f32(p + 28 + 4 * a);
                if (!isfinite(key->value[a]) || !isfinite(key->arrive[a]) || !isfinite(key->leave[a])) return -1;
            }
        }
        *size -= 44 * x->count[j];
    }
    *bytes = p;
    return 0;
}

/* MNCO v1 (colo_opening.rs). Returns 0 on success; on failure the sampler stays disabled. */
static inline int colo_opening_parse(ColoOpeningData *d, const uint8_t *bytes, size_t size) {
    d->loaded = 0;
    d->light_count = 0;
    if (!bytes || size < 20 || memcmp(bytes, "MNCO", 4) || colo_opening_u32(bytes + 4) != 1) return -1;
    d->length = colo_opening_f32(bytes + 8);
    d->fov = colo_opening_f32(bytes + 12);
    const unsigned lights = colo_opening_u32(bytes + 16);
    if (!isfinite(d->length) || d->length <= 0 || !(d->fov > 0 && d->fov < 180) ||
        !lights || lights > COLO_OPENING_MAX_LIGHTS) return -1;

    bytes += 20;
    size -= 20;
    unsigned total = 0;
    for (unsigned i = 0; i < COLO_OPENING_TRACKS; i++)
        if (colo_opening_read_track(&d->track[i], d->keys, &total, d->length, &bytes, &size)) return -1;
    if (size != 32 * lights) return -1;
    for (unsigned i = 0; i < lights; i++, bytes += 32) {
        ColoOpeningLight *l = &d->lights[i];
        l->radius = colo_opening_f32(bytes + 12);
        l->falloff = colo_opening_f32(bytes + 16);
        if (!isfinite(l->radius) || l->radius <= 0 || !isfinite(l->falloff) || l->falloff <= 0) return -1;
        for (int j = 0; j < 3; j++) {
            l->pos[j] = colo_opening_f32(bytes + 4 * j);
            l->rgb[j] = colo_opening_f32(bytes + 20 + 4 * j);
            if (!isfinite(l->pos[j]) || !isfinite(l->rgb[j]) || l->rgb[j] < 0) return -1;
        }
    }
    d->light_count = lights;
    d->loaded = 1;
    return 0;
}

/* Pass stage_file(COLO_OPENING_FILE); missing data is a request to keep the caller's fallback. */
static inline int colo_opening_load(ColoOpeningData *d, const char *path) {
    size_t size = 0;
    uint8_t *bytes = path ? file_read_all(path, &size) : NULL;
    const int result = colo_opening_parse(d, bytes, size);
    free(bytes);
    return result;
}

static inline int colo_cameo_parse(ColoCameoData *d, const uint8_t *bytes, size_t size) {
    d->loaded = 0;
    if (!bytes || size < 16 || memcmp(bytes, "MNCA", 4) || colo_opening_u32(bytes + 4) != 1) return -1;
    d->length = colo_opening_f32(bytes + 8);
    d->reveal = colo_opening_f32(bytes + 12);
    if (!isfinite(d->length) || !(d->reveal >= 0 && d->reveal < d->length)) return -1;
    bytes += 16;
    size -= 16;
    unsigned total = 0;
    if (colo_opening_read_track(&d->track, d->keys, &total, d->length, &bytes, &size) || size) return -1;
    d->loaded = 1;
    return 0;
}

static inline int colo_cameo_load(ColoCameoData *d, const char *path) {
    size_t size = 0;
    uint8_t *bytes = path ? file_read_all(path, &size) : NULL;
    const int result = colo_cameo_parse(d, bytes, size);
    free(bytes);
    return result;
}

static inline void colo_opening_pose(const StoryKey *keys, const ColoOpeningTrack *x, float t,
                                     float pos[3], float rot[3]) {
    float euler[3];
    story_curve(keys + x->first[0], x->count[0], t, 3, pos);
    story_curve(keys + x->first[1], x->count[1], t, 3, euler);
    rot[0] = euler[1] * COLO_OPENING_DEG;
    rot[1] = euler[2] * COLO_OPENING_DEG;
    rot[2] = euler[0] * COLO_OPENING_DEG;
}

/* Returns the horizontal projection scale; returns 0 and leaves cam untouched for a fallback. */
static inline float colo_opening_camera(const ColoOpeningData *d, float t, Camera *cam) {
    if (!d || !d->loaded || !isfinite(t)) return 0;
    float rot[3];
    colo_opening_pose(d->keys, &d->track[COLO_OPENING_CAMERA], t, cam->pos, rot);
    cam->pitch = rot[0];
    cam->yaw = rot[1];
    cam->roll = -rot[2]; /* Viewer rotates the screen axes opposite to UE's actor basis. */
    return 1.0f / tanf(0.5f * d->fov * COLO_OPENING_DEG);
}

/* RotOrigin.Yaw = -16384 on both meshes. Aviator's component translates (0,20,70);
   dummy Beck's mesh origin is (0,0,-64). Apply both in actor space, not to the Matinee keys. */
static inline void colo_opening_mesh(float world[3][3], int aviator, float model[12]) {
    for (int i = 0; i < 3; i++) {
        model[i] = -world[1][i];
        model[3 + i] = world[0][i];
        model[6 + i] = world[2][i];
        model[9 + i] += aviator ? 20 * world[1][i] + 70 * world[2][i] : -64 * world[2][i];
    }
}

static inline void colo_opening_relative(const StoryKey *keys, const ColoOpeningTrack *x, float t,
                                         int aviator, float model[12]) {
    float pos[3], rot[3], key[3][3], key0[3][3], inv[3][3], initial[3][3], offset[3][3], world[3][3];
    colo_opening_pose(keys, x, t, pos, rot);
    story_rotation(rot, key);
    const float *e0 = keys[x->first[1]].value;
    const float *p0 = keys[x->first[0]].value;
    story_rotation((float[3]){e0[1] * COLO_OPENING_DEG, e0[2] * COLO_OPENING_DEG, e0[0] * COLO_OPENING_DEG}, key0);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) inv[i][j] = key0[j][i];
    /* IMF_RelativeToInitial: Key(t) * inverse(Key(0)) * Initial. */
    story_rotation(x->rot, initial);
    story_mul3(inv, initial, offset);
    story_mul3(key, offset, world);
    memcpy(model + 9, x->pos, sizeof(x->pos));
    colo_opening_mesh(world, aviator, model);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) model[9 + i] += (pos[j] - p0[j]) * offset[j][i];
}

/* Samples a Matinee actor's mesh-to-world transform. Clamps beyond the keys; visibility is up to the caller. */
static inline int colo_opening_actor(const ColoOpeningData *d, unsigned actor, float t, float model[12]) {
    if (!d || !d->loaded || !isfinite(t) || (actor != COLO_OPENING_AVIATOR && actor != COLO_OPENING_BECK)) return 0;
    colo_opening_relative(d->keys, &d->track[actor], t, actor == COLO_OPENING_AVIATOR, model);
    return 1;
}

/* Additive linear RGB at a world-space probe on the actor. Supply a unit world normal for diffuse
   lighting or NULL for cheap distance-only fill. No ambient term, clamping, or gamma conversion. */
static inline void colo_opening_light_at(const ColoOpeningData *d, const float pos[3], const float normal[3],
                                         float rgb[3]) {
    float sum[3] = {0, 0, 0};
    if (d && d->loaded) for (unsigned i = 0; i < d->light_count; i++) {
        const ColoOpeningLight *l = &d->lights[i];
        float delta[3], d2 = 0;
        for (int k = 0; k < 3; k++) {
            delta[k] = l->pos[k] - pos[k];
            d2 += delta[k] * delta[k];
        }
        const float u = 1 - d2 / (l->radius * l->radius);
        if (u <= 0) continue;
        float w = l->falloff == 1 ? u : l->falloff == 2 ? u * u : powf(u, l->falloff);
        if (normal && d2 > 0) {
            const float dot = normal[0] * delta[0] + normal[1] * delta[1] + normal[2] * delta[2];
            w *= fmaxf(0, dot / sqrtf(d2));
        }
        for (int k = 0; k < 3; k++) sum[k] += l->rgb[k] * w;
    }
    memcpy(rgb, sum, sizeof(sum));
}

/* The Vita toon path uses one light probe per actor, preserving the stage's depth grade. */
static inline void colo_opening_tint(const ColoOpeningData *d, const float pos[3], float rgb[3]) {
    colo_opening_light_at(d, pos, NULL, rgb);
    for (int i = 0; i < 3; i++) rgb[i] += 1;
}

#endif
