#ifndef MN9_BS13_BEAM_H
#define MN9_BS13_BEAM_H

#include "boss_bs05.h"
#include "particles.h"

/* Two rows of animation strips: premultiplied fragments, then additive fire.
   Bake once on stage load so older effect packs work without re-importing. */
static inline uint8_t *bs13_beam_atlas(LevelTexture *texture, int hq) {
    const int tile = hq ? 128 : 64, frames = hq ? 16 : 8;
    const int width = tile * 4, height = tile * frames / 2;
    uint8_t *pixels = calloc((size_t)width * height, 4);
    if (!pixels) return NULL;
    *texture = (LevelTexture){.format = TEX_RGBA8, .width = width, .height = height, .mips = 1,
                              .size = width * height * 4, .data = pixels, .flags = LEVEL_TEXTURE_CLAMP};
    for (int f = 0; f < frames; f++) {
        const float angle = 6.2831853f * f / frames, sn = sinf(angle), cs = cosf(angle);
        uint8_t *fringe = pixels + 4 * tile * ((f / 4) * width + f % 4);
        uint8_t *core = fringe + 4 * width * (height / 2);
        unsigned seed = 112358u;
        for (int i = 0; i < (hq ? 2600 : 830); i++) {
            seed = seed * 1664525u + 1013904223u;
            const float x = (int)(seed >> 24) - 128, y = (int)((seed >> 16) & 255) - 128;
            const float r2 = (x * x + y * y) / 16384.f;
            if (r2 > 1) continue;
            const float spin = (i & 1) ? sn : -sn;
            const int u = tile / 2 + (int)((x * cs - y * spin) * (tile - 8) / 256);
            const int v = tile / 2 + (int)((y * cs + x * spin) * (tile - 8) / 256);
            const int cyan = (seed & 15) < 3, pink = !cyan && r2 < .44f && (seed & 32);
            const int w = 1 + ((seed >> 8) & 3), h = 1 + ((seed >> 12) & 1);
            for (int j = 0; j < h; j++) for (int k = 0; k < w; k++) {
                uint8_t *p = fringe + 4 * ((v + j) * width + u + k);
                p[0] = cyan ? 0 : pink ? 122 : 12;
                p[1] = cyan ? 163 : 6;
                p[2] = cyan ? 190 : pink ? 85 : 47;
                p[3] = cyan ? 196 : 215;
            }
        }
        for (int j = 1; j < tile - 1; j++) for (int i = 1; i < tile - 1; i++) {
            const float x = (2.f * i + 1 - tile) / (tile - 2), y = (2.f * j + 1 - tile) / (tile - 2);
            const float r = 1 - x * x - y * y;
            if (r <= 0) continue;
            seed = seed * 1664525u + 1013904223u;
            const float glow = r * r * (.52f + .42f * (seed >> 24) / 255.f);
            const float white = (seed & 31) < 4 ? glow * glow : 0;
            uint8_t *p = core + 4 * (j * width + i);
            p[0] = (uint8_t)(255 * glow);
            p[1] = (uint8_t)(18 * glow + 205 * white);
            p[2] = (uint8_t)(170 * glow + 75 * white);
            p[3] = (uint8_t)(145 * glow);
        }
    }
    return pixels;
}

static inline void bs13_beam_quad(FxVertex *out, float plane, float y, float z, float half,
                                  unsigned frame, int hq, int core) {
    static const unsigned corners[6] = {0, 1, 2, 2, 1, 3};
    const unsigned frames = hq ? 16 : 8;
    const float du = .25f, dv = 2.f / frames;
    const float u = (frame % 4) * du, v = (frame / 4) * dv + (core ? .5f : 0);
    /* Particle shader scales RGB by four. */
    const uint8_t gain = core ? 47 : 64;
    for (int i = 0; i < 6; i++) {
        const int right = corners[i] & 1, top = corners[i] & 2;
        out[i] = (FxVertex){.pos = {plane, y + (right ? half : -half), z + (top ? half : -half)},
                            .uv = {u + (right ? du : 0), v + (top ? dv : 0)}, .color = {gain, gain, gain, 255}};
    }
}

#endif
