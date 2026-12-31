#ifndef MN9_RAY_WATER_PROJECT_H
#define MN9_RAY_WATER_PROJECT_H

#include "level.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

#define RAY_WATER_WAVE_STEPS 3
#define RAY_WATER_WAVE_TRIANGLES (RAY_WATER_WAVE_STEPS * RAY_WATER_WAVE_STEPS)

typedef struct {
    float clip[4], offset[2];
} RayWaterVertex;

static inline RayWaterVertex ray_water_clip_vertex(const float *p, const float m[16]) {
    RayWaterVertex v = {0};
    for (unsigned k = 0; k < 4; k++) v.clip[k] = p[0]*m[k] + p[1]*m[k+4] + p[2]*m[k+8] + m[k+12];
    return v;
}

/* Only homogeneous X, Y and W are needed to sample the previous capture. */
static inline void ray_water_capture_vertex(const float *p, const float m[16], float sample[3]) {
    for (unsigned k = 0; k < 3; k++) {
        const unsigned row = k == 2 ? 3 : k;
        sample[k] = p[0]*m[row] + p[1]*m[row+4] + p[2]*m[row+8] + m[row+12];
    }
}

static inline int ray_water_finite(float value) {
    /* Prevent -ffast-math from folding the IEEE-754 exponent check away. */
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    const volatile uint32_t raw = bits;
    return (raw & 0x7f800000u) != 0x7f800000u;
}

static inline int ray_water_capture_ndc(const float sample[3], float *x, float *y) {
    const float w = sample[2];
    if (!ray_water_finite(w) || w <= 1e-6f) return 0;
    const float sx = sample[0] / w, sy = sample[1] / w;
    if (!ray_water_finite(sx) || !ray_water_finite(sy)) return 0;
    *x = sx;
    *y = sy;
    return 1;
}

static inline LevelVertex ray_water_screen_vertex(const RayWaterVertex *v, int near, const float sample[3]) {
    const float x = v->clip[0] / v->clip[3], y = v->clip[1] / v->clip[3];
    float sx = x, sy = y;
    if (sample && !ray_water_capture_ndc(sample, &sx, &sy)) {
        /* No usable previous projection: sample at the current screen location. */
        if (!ray_water_finite(sx)) sx = 0.0f;
        if (!ray_water_finite(sy)) sy = 0.0f;
    }
    return (LevelVertex){{x, y, near ? 1.0f : v->clip[2] / v->clip[3]},
        {0.5f + 0.5f*sx + v->offset[0], 0.5f - 0.5f*sy + v->offset[1]}, {0, 0}};
}

/* The stock texture program accepts affine UVs when clip W is one. Clip at the reverse-Z near plane
   before dividing; viewport clipping and the interpolated reverse-Z depth remain the GPU's job. */
static inline unsigned ray_water_project_clip(const RayWaterVertex *const v[3],
                                               const float *const sample[3], LevelVertex out[6]) {
    float dist[3];
    for (unsigned i = 0; i < 3; i++) dist[i] = v[i]->clip[3] - v[i]->clip[2];
    LevelVertex polygon[4];
    unsigned n = 0;
    for (unsigned b = 0, a = 2; b < 3; a = b++) {
        const int in_a = dist[a] >= 0.0f, in_b = dist[b] >= 0.0f;
        if (in_a != in_b) {
            const float t = dist[a] / (dist[a] - dist[b]);
            RayWaterVertex edge;
            for (unsigned k = 0; k < 4; k++) edge.clip[k] = v[a]->clip[k] + t * (v[b]->clip[k] - v[a]->clip[k]);
            for (unsigned k = 0; k < 2; k++) edge.offset[k] = v[a]->offset[k] + t * (v[b]->offset[k] - v[a]->offset[k]);
            if (!(edge.clip[3] > 0.0f)) return 0;
            float edge_sample[3];
            if (sample) for (unsigned k = 0; k < 3; k++)
                edge_sample[k] = sample[a][k] + t * (sample[b][k] - sample[a][k]);
            polygon[n++] = ray_water_screen_vertex(&edge, 1, sample ? edge_sample : NULL);
        }
        if (in_b) {
            if (!(v[b]->clip[3] > 0.0f)) return 0;
            polygon[n++] = ray_water_screen_vertex(v[b], 0, sample ? sample[b] : NULL);
        }
    }
    unsigned written = 0;
    for (unsigned i = 2; i < n; i++) {
        out[written++] = polygon[0];
        out[written++] = polygon[i-1];
        out[written++] = polygon[i];
    }
    return written;
}

/* m is the current WVP; capture is the previous main WVP combined with the same batch transform,
   or NULL to project UVs with m. Both matrices project the receiver, not the reflected scene. */
static inline unsigned ray_water_project_triangle_capture(const LevelVertex *verts, const uint16_t index[3],
                                                          const float m[16], const float capture[16],
                                                          LevelVertex out[6]) {
    RayWaterVertex p[3];
    float sample[3][3];
    for (unsigned i = 0; i < 3; i++) {
        const float *pos = verts[index[i]].pos;
        p[i] = ray_water_clip_vertex(pos, m);
        if (capture) ray_water_capture_vertex(pos, capture, sample[i]);
    }
    return ray_water_project_clip((const RayWaterVertex *const[3]){p, p + 1, p + 2},
                                  capture ? (const float *const[3]){sample[0], sample[1], sample[2]} : NULL, out);
}

static inline unsigned ray_water_project_triangle(const LevelVertex *verts, const uint16_t index[3],
                                                  const float m[16], LevelVertex out[6]) {
    return ray_water_project_triangle_capture(verts, index, m, NULL, out);
}

/* Smooth periodic wave without per-vertex trigonometry. Input is measured in cycles. */
static inline float ray_water_wave(float phase) {
    float f = phase - (int)phase;
    if (f < 0.0f) f += 1.0f;
    const float tri = 1.0f - 4.0f * fabsf(f - 0.5f);
    return tri * (2.0f - fabsf(tri));
}

/* Tessellate only the stock reflection UVs, not the level mesh. Wave phases are functions of world
   position, so neighbouring and rotated sheets use the same distortion at their shared edges. */
static inline unsigned ray_water_project_waves_capture(const LevelVertex *verts, const uint16_t index[3],
                                                       const float m[16], const float capture[16], float time,
                                                       LevelVertex out[6 * RAY_WATER_WAVE_TRIANGLES]) {
    const float *a = verts[index[0]].pos, *b = verts[index[1]].pos, *c = verts[index[2]].pos;
    const RayWaterVertex pa = ray_water_clip_vertex(a, m), pb = ray_water_clip_vertex(b, m),
                         pc = ray_water_clip_vertex(c, m);
    RayWaterVertex grid[RAY_WATER_WAVE_STEPS + 1][RAY_WATER_WAVE_STEPS + 1];
    float sa[3], sb[3], sc[3], sample[RAY_WATER_WAVE_STEPS + 1][RAY_WATER_WAVE_STEPS + 1][3];
    if (capture) {
        ray_water_capture_vertex(a, capture, sa);
        ray_water_capture_vertex(b, capture, sb);
        ray_water_capture_vertex(c, capture, sc);
    }
    for (unsigned i = 0; i <= RAY_WATER_WAVE_STEPS; i++) for (unsigned j = 0; j + i <= RAY_WATER_WAVE_STEPS; j++) {
        const float u = (float)i / RAY_WATER_WAVE_STEPS, v = (float)j / RAY_WATER_WAVE_STEPS;
        const float t = (float)(RAY_WATER_WAVE_STEPS - i - j) / RAY_WATER_WAVE_STEPS;
        RayWaterVertex *p = &grid[i][j];
        for (unsigned k = 0; k < 4; k++) p->clip[k] = t * pa.clip[k] + u * pb.clip[k] + v * pc.clip[k];
        if (capture) for (unsigned k = 0; k < 3; k++)
            sample[i][j][k] = t * sa[k] + u * sb[k] + v * sc[k];
        const float x = (t*a[0] + u*b[0] + v*c[0]) / 1024.0f;
        const float y = (t*a[1] + u*b[1] + v*c[1]) / 1024.0f;
        const float cross = ray_water_wave(1.7f * x - 0.8f * y + 0.32f * time);
        p->offset[0] = 0.009f * ray_water_wave(0.7f * x + 1.3f * y - 0.43f * time) + 0.004f * cross;
        p->offset[1] = 0.012f * ray_water_wave(1.1f * x - 0.9f * y + 0.37f * time) - 0.004f * cross;
    }
    unsigned n = 0;
    for (unsigned i = 0; i < RAY_WATER_WAVE_STEPS; i++) for (unsigned j = 0; j + i < RAY_WATER_WAVE_STEPS; j++) {
        const RayWaterVertex *p = &grid[i][j], *q = &grid[i+1][j], *r = &grid[i][j+1];
        n += ray_water_project_clip((const RayWaterVertex *const[3]){p, q, r},
            capture ? (const float *const[3]){sample[i][j], sample[i+1][j], sample[i][j+1]} : NULL, out + n);
        if (i + j + 1 < RAY_WATER_WAVE_STEPS)
            n += ray_water_project_clip((const RayWaterVertex *const[3]){q, &grid[i+1][j+1], r},
                capture ? (const float *const[3]){sample[i+1][j], sample[i+1][j+1], sample[i][j+1]} : NULL, out + n);
    }
    return n;
}

static inline unsigned ray_water_project_waves(const LevelVertex *verts, const uint16_t index[3], const float m[16],
                                               float time, LevelVertex out[6 * RAY_WATER_WAVE_TRIANGLES]) {
    return ray_water_project_waves_capture(verts, index, m, NULL, time, out);
}

#endif
