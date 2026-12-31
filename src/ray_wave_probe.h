#ifndef MN9_RAY_WAVE_PROBE_H
#define MN9_RAY_WAVE_PROBE_H

#if defined(MN9_PORT) && defined(__APPLE__)
#include "level.h"

#include <math.h>
#include <stdlib.h>

/* Shared with the GLSL tile selector. U needs more samples: the field tiles 2x and 3x along U. */
#define RAY_WAVE_PROBE_ATLAS_SIZE 2048
#define RAY_WAVE_PROBE_TILE_WIDTH 256
#define RAY_WAVE_PROBE_TILE_HEIGHT 64
#define RAY_WAVE_PROBE_COLUMNS (RAY_WAVE_PROBE_ATLAS_SIZE / RAY_WAVE_PROBE_TILE_WIDTH)
#define RAY_WAVE_PROBE_PHASES (RAY_WAVE_PROBE_COLUMNS * (RAY_WAVE_PROBE_ATLAS_SIZE / RAY_WAVE_PROBE_TILE_HEIGHT))

static inline int ray_wave_probe_valid_mask(const LevelTexture *t) {
    return t && t->format == TEX_RGBA8 && t->width && t->height && t->mips && t->data &&
           t->size >= (size_t)t->width * t->height * 4;
}

/* The stock material samples both linear-red masks with repeat. Match GL_LINEAR's half-texel offset. */
static inline float ray_wave_probe_sample_red(const LevelTexture *t, float u, float v) {
    const float x = u * t->width - 0.5f, y = v * t->height - 0.5f;
    const float fx = floorf(x), fy = floorf(y);
    int x0 = (int)fx % t->width, y0 = (int)fy % t->height;
    if (x0 < 0) x0 += t->width;
    if (y0 < 0) y0 += t->height;
    const int x1 = x0 + 1 == t->width ? 0 : x0 + 1;
    const int y1 = y0 + 1 == t->height ? 0 : y0 + 1;
    const uint8_t *row0 = t->data + (size_t)y0 * t->width * 4;
    const uint8_t *row1 = t->data + (size_t)y1 * t->width * 4;
    const float tx = x - fx, ty = y - fy;
    const float a = row0[4 * x0] + tx * (row0[4 * x1] - row0[4 * x0]);
    const float b = row1[4 * x0] + tx * (row1[4 * x1] - row1[4 * x0]);
    return (a + ty * (b - a)) * (1.0f / 255.0f);
}

/* Map UV 0 and 1 to the first and last interior texel centers; duplicate edges into one-texel gutters. */
static inline float ray_wave_probe_bake_coord(int texel, int pitch) {
    return (float)(texel < 1 ? 0 : texel > pitch - 2 ? pitch - 3 : texel - 1) / (float)(pitch - 3);
}

/* Caller owns the returned tightly packed RGBA8 buffer (linear/clamp, one mip). R = lamp, G = field / 2. */
static inline uint8_t *ray_wave_probe_bake(const LevelTexture *lamp, const LevelTexture *electricity) {
    if (!ray_wave_probe_valid_mask(lamp) || !ray_wave_probe_valid_mask(electricity)) return NULL;
    uint8_t *atlas = malloc((size_t)RAY_WAVE_PROBE_ATLAS_SIZE * RAY_WAVE_PROBE_ATLAS_SIZE * 4);
    if (!atlas) return NULL;

    for (int frame = 0; frame < RAY_WAVE_PROBE_PHASES; frame++) {
        const float phase = 2.0f * frame / RAY_WAVE_PROBE_PHASES;
        const int left = frame % RAY_WAVE_PROBE_COLUMNS * RAY_WAVE_PROBE_TILE_WIDTH;
        const int top = frame / RAY_WAVE_PROBE_COLUMNS * RAY_WAVE_PROBE_TILE_HEIGHT;
        for (int y = 0; y < RAY_WAVE_PROBE_TILE_HEIGHT; y++) {
            const float v = ray_wave_probe_bake_coord(y, RAY_WAVE_PROBE_TILE_HEIGHT);
            uint8_t *dst = atlas + ((size_t)(top + y) * RAY_WAVE_PROBE_ATLAS_SIZE + left) * 4;
            for (int x = 0; x < RAY_WAVE_PROBE_TILE_WIDTH; x++, dst += 4) {
                const float u = ray_wave_probe_bake_coord(x, RAY_WAVE_PROBE_TILE_WIDTH);
                const float mask = ray_wave_probe_sample_red(lamp, u + 0.2f, v * 0.7f + 0.1f);
                /* Exact quarter-turn about (0.5, 0.5): omit the stock 0.000796 term so both pans repeat over phase 2. */
                const float first = ray_wave_probe_sample_red(electricity, 1.0f - (v + phase * 0.5f), u * 2.0f);
                const float second = ray_wave_probe_sample_red(electricity, 1.0f - (v + phase), u * 3.0f);
                dst[0] = (uint8_t)(mask * 255.0f + 0.5f);
                dst[1] = (uint8_t)(mask * (first + second) * 127.5f + 0.5f);
                dst[2] = 0;
                dst[3] = 255;
            }
        }
    }
    return atlas;
}
#endif

#endif
