#ifndef MN9_HUD_FX_H
#define MN9_HUD_FX_H
/* Health gauge damage animations (tools/export_hud_fx.py -> hudfx.bin), as MN9CokMain.UpdatePlHp plays them when
   Beck's Health drops: gaugePlAll.shakeAll (gaugePl shakes) and the gauge's xel scatter - cubes bursting from the
   bar's new end (gaugePlEffXel._x = hpMaxX + hpMaxWidth * hp / hpMax, gotoAndPlay 'effXelScatter'; the port's bar
   is split for boost: src/health_bar.h).
   The scatter follows the gauge's widescreen offset (src/hud_layout.h). */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "health_bar.h"
#include "hud_layout.h"
#include "level.h"
#include "message_window.h"

#define HUD_FX_MAX_TEXTURES 4
#define HUD_FX_MAX_QUADS 32
#define HUD_GAUGE_SCALE 0.5f
#define HUD_GAUGE_X (88.0f + HUD_LEFT_OFFSET)
#define HUD_GAUGE_Y 8.0f
#define HUD_HP_X 176.0f      /* hpMaxX = gaugePlHp._x */
#define HUD_HP_WIDTH 384.0f  /* hpMaxWidth = gaugePlHp._width (full bar) */
#define HUD_HP_Y 104.0f      /* gaugePlEffXel._y */

typedef struct {
    int32_t texture;
    float w, h;
    MessageXform xf;
} HudFxQuad;

typedef struct {
    uint32_t texture_count, frames, quad_count, shake_frames;
    float fps;
    LevelTexture textures[HUD_FX_MAX_TEXTURES];
    const uint32_t *ranges;
    const HudFxQuad *quads;
    const float (*shake)[2];
    uint8_t *blob;
} HudFxAssets;

typedef struct {
    int health;           /* last seen; -1 = not yet */
    float scatter_t, shake_t;  /* < 0: not playing */
    float scatter_x;      /* gaugePl stage x of the clip */
} HudFx;

static inline void hud_fx_assets_free(HudFxAssets *a) {
    free(a->blob);
    memset(a, 0, sizeof(*a));
}

static inline int hud_fx_assets_load(HudFxAssets *a, const char *path) {
    memset(a, 0, sizeof(*a));
    size_t size = 0, o = 0;
    uint8_t *d = file_read_all(path, &size);
    const uint32_t *h = d ? msg_take(d, size, &o, 28) : NULL;
    if (!h || memcmp(d, "MN9K", 4) || h[1] != 1 || !h[2] || h[2] > HUD_FX_MAX_TEXTURES || !h[3] || !h[5]) goto fail;
    a->blob = d;
    a->texture_count = h[2], a->frames = h[3], a->quad_count = h[4], a->shake_frames = h[5];
    memcpy(&a->fps, &h[6], 4);
    if (!(a->fps > 0.0f)) goto fail;
    for (uint32_t i = 0; i < a->texture_count; i++) {
        const uint16_t *wh = msg_take(d, size, &o, 4);
        const uint32_t bytes = wh ? (uint32_t)wh[0] * wh[1] * 4 : 0;
        const uint8_t *px = wh ? msg_take(d, size, &o, bytes) : NULL;
        if (!px) goto fail;
        a->textures[i] = (LevelTexture){TEX_RGBA8, wh[0], wh[1], 1, bytes, px, 0};
    }
    if (!(a->ranges = msg_take(d, size, &o, (size_t)a->frames * 8)) ||
        !(a->quads = msg_take(d, size, &o, (size_t)a->quad_count * sizeof(HudFxQuad))) ||
        !(a->shake = msg_take(d, size, &o, (size_t)a->shake_frames * 8)))
        goto fail;
    for (uint32_t f = 0; f < a->frames; f++)
        if (a->ranges[f * 2] > a->quad_count || a->ranges[f * 2 + 1] > a->quad_count - a->ranges[f * 2] ||
            a->ranges[f * 2 + 1] > HUD_FX_MAX_QUADS)
            goto fail;
    for (uint32_t i = 0; i < a->quad_count; i++)
        if (a->quads[i].texture < 0 || (uint32_t)a->quads[i].texture >= a->texture_count) goto fail;
    return 0;
fail:
    free(d);
    memset(a, 0, sizeof(*a));
    return -1;
}

static inline void hud_fx_reset(HudFx *s) { *s = (HudFx){-1, -1.0f, -1.0f, 0.0f}; }

/* Once per frame with Beck's health. */
static inline void hud_fx_update(HudFx *s, const HudFxAssets *a, int health, float dt) {
    if (s->scatter_t >= 0.0f && (s->scatter_t += dt) * a->fps >= (float)a->frames) s->scatter_t = -1.0f;
    if (s->shake_t >= 0.0f && (s->shake_t += dt) * a->fps >= (float)a->shake_frames) s->shake_t = -1.0f;
    if (s->health >= 0 && health < s->health && a->frames) {
        s->scatter_t = s->shake_t = 0.0f;
        s->scatter_x = HUD_HP_X + 2.0f * health_bar_end(health);
    }
    s->health = health;
}

/* View-pixel offset of the whole gauge (gaugePlShake). */
static inline void hud_fx_shake(const HudFx *s, const HudFxAssets *a, float out[2]) {
    out[0] = out[1] = 0.0f;
    if (s->shake_t < 0.0f || !a->shake_frames) return;
    uint32_t f = (uint32_t)(s->shake_t * a->fps);
    if (f >= a->shake_frames) f = a->shake_frames - 1;
    out[0] = a->shake[f][0] * HUD_GAUGE_SCALE;
    out[1] = a->shake[f][1] * HUD_GAUGE_SCALE;
}

/* The scatter's view quads for this frame; returns the count. */
static inline int hud_fx_quads(const HudFx *s, const HudFxAssets *a, MessageQuad *out, int max) {
    if (s->scatter_t < 0.0f || !a->frames) return 0;
    uint32_t f = (uint32_t)(s->scatter_t * a->fps);
    if (f >= a->frames) return 0;
    float shake[2];
    hud_fx_shake(s, a, shake);
    const MessageXform clip = {{HUD_GAUGE_SCALE, 0, 0, HUD_GAUGE_SCALE,
                                HUD_GAUGE_X + HUD_GAUGE_SCALE * s->scatter_x + shake[0],
                                HUD_GAUGE_Y + HUD_GAUGE_SCALE * HUD_HP_Y + shake[1]},
                               {1, 1, 1, 1}, {0, 0, 0}};
    int n = 0;
    for (uint32_t i = 0; i < a->ranges[f * 2 + 1] && n < max; i++) {
        const HudFxQuad *q = &a->quads[a->ranges[f * 2] + i];
        MessageXform x;
        msg_xform_mul(&clip, &q->xf, &x);
        if (x.mul[3] <= 0.0f) continue;
        const float c[4][2] = {{0, 0}, {q->w, 0}, {q->w, q->h}, {0, q->h}};
        MessageQuad *o = &out[n++];
        o->texture = q->texture;
        for (int k = 0; k < 4; k++) {
            o->corners[k][0] = x.m[0] * c[k][0] + x.m[2] * c[k][1] + x.m[4];
            o->corners[k][1] = x.m[1] * c[k][0] + x.m[3] * c[k][1] + x.m[5];
        }
        o->uv[0] = o->uv[1] = 0.0f;
        o->uv[2] = o->uv[3] = 1.0f;
        for (int k = 0; k < 4; k++) o->mul[k] = fminf(fmaxf(x.mul[k], 0.0f), 1.0f);
        for (int k = 0; k < 3; k++) o->add[k] = fminf(fmaxf(x.add[k], 0.0f), 1.0f);
    }
    return n;
}

#endif
