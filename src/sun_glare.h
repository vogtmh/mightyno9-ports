#ifndef MN9_SUN_GLARE_H
#define MN9_SUN_GLARE_H
/* Stand-in for the original's bloom around the M_MN_Sky01 sun (PORT CHOICE, no full-screen pass): an additive glow
   sprite drawn over everything at the sun's screen position, so it spills over the window frames. Its strength follows
   how much of the sun disc a depth-tested probe quad found unoccluded (GPU occlusion query on Mac; the counts arrive a
   frame or two late, so the glare eases towards them). The Vita draws sun_glare_billboard depth-tested instead: its
   GXM visibility test hung the GPU on the first frame (device log 2026-10-06). */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "level.h"
#include "message_window.h"
#include "sky.h"
#include "viewer.h"

#define SUN_GLARE_SIZE 64
#define SUN_GLARE_RADIUS (7.0f * 3.14159265f / 180.0f) /* sprite half size */
#define SUN_PROBE_RADIUS (2.4f * 3.14159265f / 180.0f) /* the disc's visible core */
/* Probe depth: behind every level surface (the Military Base reaches ~20000 units) and well inside the dome. */
#define SUN_PROBE_DISTANCE 100000.0f
#define SUN_GLARE_EASE 10.0f
#define SUN_GLARE_STRENGTH 1.0f

typedef struct {
    int sky;          /* the BATCH_SKY_LUT batch, -1: the level has no M_MN_Sky01 */
    float visibility; /* eased 0..1 */
} SunGlare;

static inline void sun_glare_init(SunGlare *g, const Level *level) {
    g->sky = -1;
    g->visibility = 0.0f;
    for (uint32_t i = 0; level && i < level->batch_count && g->sky < 0; i++)
        if ((level->batches[i].flags & BATCH_SKY_LUT) && level->batches[i].radius > 4.0f * SUN_PROBE_DISTANCE)
            g->sky = (int)i;
}

/* Visible / total probe samples of an earlier frame. */
static inline void sun_glare_update(SunGlare *g, uint32_t visible, uint32_t total, float dt) {
    const float target = total ? fminf((float)visible / (float)total, 1.0f) : 0.0f;
    g->visibility += (target - g->visibility) * fminf(dt * SUN_GLARE_EASE, 1.0f);
}

/* Camera-facing quad of half angle radius around the sun at SUN_PROBE_DISTANCE (uv0 0..1 across it). */
static inline void sun_glare_square(const Camera *cam, float radius, LevelVertex out[4]) {
    float sun[4];
    sky01_sun(sun);
    const float up[3] = {0.0f, 0.0f, 1.0f};
    float side[3] = {sun[1] * up[2] - sun[2] * up[1], sun[2] * up[0] - sun[0] * up[2], sun[0] * up[1] - sun[1] * up[0]};
    const float length = sqrtf(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
    for (int k = 0; k < 3; k++) side[k] /= length;
    const float top[3] = {side[1] * sun[2] - side[2] * sun[1], side[2] * sun[0] - side[0] * sun[2],
                          side[0] * sun[1] - side[1] * sun[0]};
    const float half = SUN_PROBE_DISTANCE * tanf(radius);
    static const float corner[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    for (int c = 0; c < 4; c++) {
        memset(&out[c], 0, sizeof(out[c]));
        for (int k = 0; k < 3; k++)
            out[c].pos[k] = cam->pos[k] + sun[k] * SUN_PROBE_DISTANCE +
                            (side[k] * corner[c][0] + top[k] * corner[c][1]) * half;
        out[c].uv0[0] = corner[c][0] * 0.5f + 0.5f;
        out[c].uv0[1] = 0.5f - corner[c][1] * 0.5f;
    }
}

/* The probe over the sun disc's visible core (positions only matter). */
static inline void sun_glare_probe(const Camera *cam, LevelVertex out[4]) { sun_glare_square(cam, SUN_PROBE_RADIUS, out); }

/* The glare as a world quad behind all level geometry: depth testing occludes it per pixel. */
static inline void sun_glare_billboard(const Camera *cam, LevelVertex out[4]) {
    sun_glare_square(cam, SUN_GLARE_RADIUS, out);
}

/* The glare sprite in view pixels (additive, ~texture); 0 when it is not visible. */
static inline int sun_glare_quad(const SunGlare *g, const View *v, int texture, MessageQuad *q) {
    float sun[4];
    sky01_sun(sun);
    const float x = sun[0] * v->right[0] + sun[1] * v->right[1] + sun[2] * v->right[2];
    const float y = sun[0] * v->up[0] + sun[1] * v->up[1] + sun[2] * v->up[2];
    const float z = sun[0] * v->forward[0] + sun[1] * v->forward[1] + sun[2] * v->forward[2];
    const float strength = g->visibility * SUN_GLARE_STRENGTH;
    if (g->sky < 0 || z < 0.1f || strength < 0.004f) return 0;
    const float cx = VIEW_W * 0.5f * (1.0f + x * v->sx / z), cy = VIEW_H * 0.5f * (1.0f - y * v->sy / z);
    const float r = VIEW_W * 0.5f * v->sx * tanf(SUN_GLARE_RADIUS);
    memset(q, 0, sizeof(*q));
    q->texture = ~texture;
    const float corners[4][2] = {{cx - r, cy - r}, {cx + r, cy - r}, {cx + r, cy + r}, {cx - r, cy + r}};
    memcpy(q->corners, corners, sizeof(corners));
    q->uv[2] = q->uv[3] = 1.0f;
    q->mul[0] = q->mul[1] = q->mul[2] = 1.0f;
    q->mul[3] = strength;
    return 1;
}

/* Warm radial glow (RGBA8, premultiplied, no mips): pale yellow centre fading through orange. */
static inline void sun_glare_texture(uint8_t pixels[SUN_GLARE_SIZE * SUN_GLARE_SIZE * 4], LevelTexture *out) {
    for (int y = 0; y < SUN_GLARE_SIZE; y++)
        for (int x = 0; x < SUN_GLARE_SIZE; x++) {
            const float dx = (x + 0.5f) / SUN_GLARE_SIZE * 2.0f - 1.0f, dy = (y + 0.5f) / SUN_GLARE_SIZE * 2.0f - 1.0f;
            const float d = fminf(sqrtf(dx * dx + dy * dy), 1.0f), a = (1.0f - d) * (1.0f - d);
            const float warm = 1.0f - d;  /* 1 = pale centre, 0 = orange rim */
            const float rgb[3] = {1.0f, 0.55f + 0.4f * warm, 0.15f + 0.55f * warm * warm};
            uint8_t *p = pixels + (y * SUN_GLARE_SIZE + x) * 4;
            for (int k = 0; k < 3; k++) p[k] = (uint8_t)(rgb[k] * a * 255.0f + 0.5f);
            p[3] = (uint8_t)(a * 255.0f + 0.5f);
        }
    memset(out, 0, sizeof(*out));
    out->format = TEX_RGBA8;
    out->width = out->height = SUN_GLARE_SIZE;
    out->mips = 1;
    out->size = SUN_GLARE_SIZE * SUN_GLARE_SIZE * 4;
    out->data = pixels;
}

#endif
