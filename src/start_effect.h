#ifndef MN9_START_EFFECT_H
#define MN9_START_EFFECT_H
/* Stage-start overlay (effectStart movie) flattened by tools/export_start_effect.py: per 60 fps tick, screen quads
   (960x544) with the Flash colour transform. Textures are premultiplied; draw a quad as
     pass 1: texture * (mul.rgb * mul.a, mul.a), blend ONE / (additive ? ONE : ONE_MINUS_SRC_ALPHA)
     pass 2: silhouette * (add.rgb * mul.a, 0), blend ONE / ONE   (Flash's added colour, only if add > 0) */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "level.h"

/* MN9UIStartEffContent callbacks per tick; must match tools/export_start_effect.py EVENTS. */
enum { START_EV_CHARA = 1, START_EV_VOICE = 2, START_EV_GO = 4, START_EV_PLAYER_START = 8, START_EV_END = 16 };
/* The stage select uses 32 of its own plus the Ray DLC's stage card; the Military Base's SpwGet05 uses 37. */
#define START_MAX_TEXTURES 40

typedef struct {
    uint8_t texture, additive;
    uint16_t pad;
    float corners[4][2];  /* TL TR BR BL */
    float mul[4], add[3];
} StartQuad;

typedef struct {
    uint32_t first, count, events;
} StartFrame;

typedef struct {
    uint32_t texture_count, frame_count, quad_count;
    float fps;
    LevelTexture textures[START_MAX_TEXTURES], silhouettes[START_MAX_TEXTURES];
    const StartFrame *frames;
    const StartQuad *quads;
    uint8_t *blob, *silhouette_data;
} StartEffect;

/* MN9BossMovie: Test_Board00 half-width 128, scale .635, camera offset 127. */
static inline void boss_movie_corner(const float corner[2], float sx, float out[2]) {
    const float scale = (128.0f * .635f / 127.0f) * sx;
    /* The board fills a 16:9 view; the 960x544 view needs it a little taller to hide the last rows. */
    const float vertical = fmaxf(scale, 273.0f / 270.0f);
    out[0] = 480.0f + (corner[0] - 480.0f) * scale;
    out[1] = 272.0f + (corner[1] - 272.0f) * vertical;
}

static inline int boss_movie_quad_visible(const float corners[4][2], float width, float height) {
    unsigned outside = 15;
    for (int k = 0; k < 4 && outside; k++) {
        const float x = corners[k][0], y = corners[k][1];
        outside &= (x < 0 ? 1u : 0u) | (x > width ? 2u : 0u) |
                   (y < 0 ? 4u : 0u) | (y > height ? 8u : 0u);
    }
    return !outside;
}

static inline void start_effect_free(StartEffect *s) {
    free(s->blob);
    free(s->silhouette_data);
    memset(s, 0, sizeof(*s));
}

static inline int start_effect_release_pixels(StartEffect *s) {
    if (!s->blob || !s->texture_count || !s->textures[0].data) return 0;
    const size_t frames = (size_t)s->frame_count * sizeof(StartFrame);
    const size_t quads = (size_t)s->quad_count * sizeof(StartQuad);
    uint8_t *data = malloc(frames + quads);
    if (!data) return -1;
    memcpy(data, s->frames, frames);
    memcpy(data + frames, s->quads, quads);
    free(s->blob);
    free(s->silhouette_data);
    s->blob = data;
    s->silhouette_data = NULL;
    s->frames = (const StartFrame *)data;
    s->quads = (const StartQuad *)(data + frames);
    for (uint32_t texture = 0; texture < s->texture_count; texture++) {
        s->textures[texture].data = NULL;
        s->silhouettes[texture].data = NULL;
    }
    return 0;
}

static inline int start_effect_load(StartEffect *s, const char *path) {
    static const uint8_t blank[8 * 4 * 4];
    memset(s, 0, sizeof(*s));
    size_t size = 0;
    uint8_t *d = file_read_all(path, &size);
    uint32_t h[5];
    if (!d || size < 24 || memcmp(d, "MN9U", 4)) goto fail;
    memcpy(h, d + 4, sizeof(h));
    memcpy(&s->fps, d + 20, 4);
    if (h[0] != 1 || h[1] > START_MAX_TEXTURES || !h[2]) goto fail;
    s->texture_count = h[1], s->frame_count = h[2], s->quad_count = h[3], s->blob = d;
    size_t o = 24, sil = 0;
    for (uint32_t i = 0; i < s->texture_count; i++) {
        uint16_t wh[2];
        if (o + 4 > size) goto fail;
        memcpy(wh, d + o, 4);
        const size_t bytes = (size_t)wh[0] * wh[1] * 4;
        if (o + 4 + bytes > size) goto fail;
        s->textures[i] = (LevelTexture){TEX_RGBA8, wh[0], wh[1], 1, (uint32_t)bytes, d + o + 4, 0};
        o += 4 + bytes;
    }
    if (o + (size_t)s->frame_count * sizeof(StartFrame) + (size_t)s->quad_count * sizeof(StartQuad) > size) goto fail;
    s->frames = (const StartFrame *)(d + o);
    s->quads = (const StartQuad *)(d + o + (size_t)s->frame_count * sizeof(StartFrame));
    for (uint32_t i = 0; i < s->frame_count; i++)
        if (s->frames[i].first + s->frames[i].count > s->quad_count) goto fail;
    /* Silhouettes only for textures a quad adds colour through; the others get a blank stand-in. */
    uint8_t needs[START_MAX_TEXTURES] = {0};
    for (uint32_t i = 0; i < s->quad_count; i++) {
        const StartQuad *q = &s->quads[i];
        if (q->texture >= s->texture_count) goto fail;
        if (q->add[0] + q->add[1] + q->add[2] > 0.0f && !needs[q->texture]) {
            needs[q->texture] = 1;
            sil += s->textures[q->texture].size;
        }
    }
    if (!(s->silhouette_data = malloc(sil ? sil : 1))) goto fail;
    for (uint32_t i = 0, at = 0; i < s->texture_count; i++) {
        const LevelTexture *t = &s->textures[i];
        if (!needs[i]) {
            s->silhouettes[i] = (LevelTexture){TEX_RGBA8, 8, 4, 1, sizeof(blank), blank, 0};
            continue;
        }
        uint8_t *out = s->silhouette_data + at;
        for (uint32_t k = 0; k < t->size; k += 4) out[k] = out[k + 1] = out[k + 2] = out[k + 3] = t->data[k + 3];
        s->silhouettes[i] = *t;
        s->silhouettes[i].data = out;
        at += t->size;
    }
    return 0;
fail:
    free(d);
    memset(s, 0, sizeof(*s));
    return -1;
}

#endif
