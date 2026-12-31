#ifndef MN9_BS13_SHOT_H
#define MN9_BS13_SHOT_H

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "particles.h"

/* Trinity's shot (bs13_piece) as one sprite. Its clouds of small cubes (15 to 25 meshes per shot, up to 22 shots in the
   spray) are simulated and rasterised once by the asset importer with the material's own maths: first the launch with its
   burst, then a seamless loop. The bank stores the result as the texture of the system BS13_SHOT_SYSTEM; for banks
   without it the game bakes it while loading, which takes about two seconds on Vita. The halo and the piece trailing in world space stay live particles. The late burst, two seconds
   after the launch, is left out. */
enum { BS13_SHOT_FIRST = 2, BS13_SHOT_LAUNCH_STEPS = 42, BS13_SHOT_LOOP_STEPS = 36, BS13_SHOT_LAUNCH = 14,
       BS13_SHOT_FRAMES = 32, BS13_SHOT_COLUMNS = 8, BS13_SHOT_VERTICES = 70000 };
#define BS13_SHOT_SYSTEM "bs13_shot_atlas"
#define BS13_SHOT_HALF 96.0f  /* world units from the centre to the tile's edge */

static inline unsigned bs13_shot_frame(float age) {
    const unsigned step = (unsigned)(age * 60.0f + .01f);
    return step < BS13_SHOT_LAUNCH_STEPS ? step / 3 : BS13_SHOT_LAUNCH + step % BS13_SHOT_LOOP_STEPS / 2;
}

/* FX_TRINITY_XEL_F over one triangle, seen along +X; side is twice the tile. */
static inline void bs13_shot_triangle(const FxVertex *v, int side, float *depth, uint8_t *out) {
    float x[3], y[3];
    for (int k = 0; k < 3; k++) {
        x[k] = (v[k].pos[1] / BS13_SHOT_HALF * .5f + .5f) * side;
        y[k] = (.5f - v[k].pos[2] / BS13_SHOT_HALF * .5f) * side;
    }
    const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (fabsf(area) < 1e-6f) return;
    const int x0 = (int)fmaxf(0, floorf(fminf(x[0], fminf(x[1], x[2]))));
    const int x1 = (int)fminf(side - 1, fmaxf(x[0], fmaxf(x[1], x[2])));
    const int y0 = (int)fmaxf(0, floorf(fminf(y[0], fminf(y[1], y[2]))));
    const int y1 = (int)fminf(side - 1, fmaxf(y[0], fmaxf(y[1], y[2])));
    for (int j = y0; j <= y1; j++)
        for (int i = x0; i <= x1; i++) {
            const float px = i + .5f - x[0], py = j + .5f - y[0];
            const float b = (px * (y[2] - y[0]) - (x[2] - x[0]) * py) / area;
            const float c = ((x[1] - x[0]) * py - px * (y[1] - y[0])) / area, a = 1 - b - c;
            if (a < 0 || b < 0 || c < 0) continue;
            const float z = a * v[0].pos[0] + b * v[1].pos[0] + c * v[2].pos[0];
            if (z >= depth[j * side + i]) continue;
            float eye[3];
            for (int k = 0; k < 3; k++)
                eye[k] = (a * v[0].color2[k] + b * v[1].color2[k] + c * v[2].color2[k]) * (2 / 255.0f) - 1;
            const float length = sqrtf(fmaxf(eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2], 1e-6f));
            float edge = 1 - fmaxf(0, eye[2] / length);
            edge *= edge;
            edge *= edge;
            const float alpha = v[0].color[3] / 255.0f;
            if (alpha + (1 - alpha) * edge < .3333f) continue;
            depth[j * side + i] = z;
            const float rim[3] = {v[0].uv[0], v[0].uv[1], v[0].color2[3] / 255.0f};
            uint8_t *p = out + 4 * (j * side + i);
            for (int k = 0; k < 3; k++) {
                const float base = v[0].color[k] / 255.0f * FX_COLOR_RANGE;
                p[k] = (uint8_t)(255 * sqrtf(fminf(1, fmaxf(0, base + (rim[k] - base) * edge))) + .5f);
            }
            p[3] = 255;
        }
}

static inline int bs13_shot_tile(int hq) { return hq ? 256 : 128; }

/* The texture index of the bank's own atlas, or -1. */
static inline int bs13_shot_stored(const EffectLibrary *lib, int hq) {
    const int id = effects_find(lib, BS13_SHOT_SYSTEM), tile = bs13_shot_tile(hq);
    if (id < 0 || lib->systems[id].count != 1) return -1;
    const int texture = lib->emitters[lib->systems[id].first].texture;
    if (texture < 0) return -1;
    const LevelTexture *t = &lib->textures[texture];
    return t->format == TEX_RGBA8 && (int)t->width == tile * BS13_SHOT_COLUMNS &&
           (int)t->height == tile * (BS13_SHOT_FRAMES / BS13_SHOT_COLUMNS) ? texture : -1;
}

/* The atlas (premultiplied RGBA8), or NULL: without the system or the memory the cubes stay. The caller frees it. */
static inline uint8_t *bs13_shot_atlas(const EffectLibrary *lib, LevelTexture *texture, int hq) {
    const int id = effects_find(lib, "bs13_piece");
    if (id < 0 || lib->systems[id].count != BS13_SHOT_FIRST + 3) return NULL;
    FxEmitter emitters[2];
    memcpy(emitters, lib->emitters + lib->systems[id].first + BS13_SHOT_FIRST, sizeof(emitters));
    for (int k = 0; k < 2; k++)
        if (emitters[k].material != FX_MAT_TRINITY_XEL || emitters[k].mesh < 0 || !(emitters[k].flags & FXF_LOCAL) ||
            lib->meshes[emitters[k].mesh].specks) return NULL;
    FxSystem system = lib->systems[id];
    system.first = 0;
    system.count = 2;
    EffectLibrary part = *lib;
    part.systems = &system;
    part.emitters = emitters;
    part.system_count = 1;
    part.emitter_count = 2;

    const int tile = bs13_shot_tile(hq), side = 2 * tile, width = tile * BS13_SHOT_COLUMNS;
    const int height = tile * (BS13_SHOT_FRAMES / BS13_SHOT_COLUMNS);
    uint8_t *pixels = calloc((size_t)width * height, 4), *large = malloc((size_t)side * side * 4);
    float *depth = malloc((size_t)side * side * sizeof(*depth));
    FxVertex *vertices = malloc(BS13_SHOT_VERTICES * sizeof(*vertices));
    EffectWorld *world = malloc(sizeof(*world));
    int ok = pixels && large && depth && vertices && world;
    if (ok) {
        const float origin[3] = {0, 0, 0}, eye[3] = {-2000, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
        fx_world_init(world, &part);
        const int handle = fx_spawn_projectile(world, 0, origin);
        ok = handle >= 0;
        for (int step = 0; ok && step < 3 * BS13_SHOT_LOOP_STEPS; step++) {
            /* The same random numbers and spawn phase in every period: the cloud repeats exactly. */
            const int phase = step % BS13_SHOT_LOOP_STEPS;
            world->rng = 112358u + 7919u * (unsigned)phase;
            if (!phase) world->inst[handle & 0xff].em[0].spawn_frac = 0;
            fx_update(world, 1.0f / 60.0f);
            const int loop = step - 2 * BS13_SHOT_LOOP_STEPS;
            int frame;
            if (step < BS13_SHOT_LAUNCH_STEPS && step % 3 == 0) frame = step / 3;
            else if (loop >= 0 && loop % 2 == 0) frame = BS13_SHOT_LAUNCH + loop / 2;
            else continue;
            FxDraw draws[4];
            uint32_t count = 0;
            const uint32_t n = fx_build(world, eye, right, up, vertices, BS13_SHOT_VERTICES, draws, 4, &count);
            memset(large, 0, (size_t)side * side * 4);
            for (int i = 0; i < side * side; i++) depth[i] = 1e9f;
            for (uint32_t d = 0; d < n; d++)
                for (uint32_t i = 0; i + 2 < draws[d].count; i += 3)
                    bs13_shot_triangle(vertices + draws[d].first + i, side, depth, large);
            uint8_t *out = pixels + 4 * tile * (frame / BS13_SHOT_COLUMNS * width + frame % BS13_SHOT_COLUMNS);
            for (int y = 1; y < tile - 1; y++)
                for (int x = 1; x < tile - 1; x++)
                    for (int k = 0; k < 4; k++) {
                        const uint8_t *p = large + 4 * (2 * y * side + 2 * x) + k;
                        out[4 * (y * width + x) + k] = (uint8_t)((p[0] + p[4] + p[4 * side] + p[4 * side + 4] + 2) / 4);
                    }
        }
    }
    free(world);
    free(vertices);
    free(depth);
    free(large);
    if (!ok) {
        free(pixels);
        return NULL;
    }
    *texture = (LevelTexture){.format = TEX_RGBA8, .width = (uint32_t)width, .height = (uint32_t)height, .mips = 1,
                              .size = (uint32_t)(width * height * 4), .data = pixels, .flags = LEVEL_TEXTURE_CLAMP};
    return pixels;
}

#endif
