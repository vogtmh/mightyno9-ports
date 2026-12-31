#ifndef MN9_BOSS_GAUGE_H
#define MN9_BOSS_GAUGE_H
/* The boss health gauge (tools/export_boss_gauge.py -> bossgauge.bin): CokMain's gaugeBossAll, as
   MN9CokMain.UpdateBoss feeds it every tick:
   - initBossHp(HealthMax, Health) once the boss is set (hp and hpRecovering = Health);
   - setBossHpRecovering(Health - WeakenAccumulationDamage): gaugeBossHp (magenta) shrinks with every Buster hit;
   - setBossHp(Health) + playEff when Health changes: gaugeBossVital (red, behind it) follows and the xel scatter
     (the player gauge's, src/hud_fx.h) bursts at gaugeBossEffXel._x = hpMaxX + hpMaxWidth * (1 - hpRecovering / hpMax);
   - alertOn / alertOff with IsWeaken: gaugeBossVital plays 'alert' (red pulsing white) or 'neutral'.
   CokMainIn / CokMainOut (HUD in / out) play gaugeBossFrameIn / gaugeBossFrameOut: 15 frames sliding up from 256
   below while fading in. gaugeBossAll sits at the stage's bottom centre (960, 1080) = view (480, 544). */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "hud_fx.h"
#include "level.h"
#include "message_window.h"

#define BOSS_GAUGE_MAX_TEXTURES 12
#define BOSS_GAUGE_PARTS 6
#define BOSS_GAUGE_MAX_QUADS 128
#define BOSS_GAUGE_X 480.0f
#define BOSS_GAUGE_Y 544.0f
#define BOSS_GAUGE_SCALE 0.5f
#define BOSS_GAUGE_SLIDE_Y 256.0f   /* gaugeBossFrameIn frame 2: gaugeBoss at y 256, alpha 0 */
#define BOSS_GAUGE_SLIDE_FRAMES 14  /* ... frame 16: y 0, alpha 1 (FrameOut mirrors it) */
#define BOSS_GAUGE_ALERT 5          /* gaugeBossVital 'alert' (loops 5..34); 'neutral' = 0, stops at 4 */
#define BOSS_GAUGE_NEUTRAL_STOP 4
#define BOSS_GAUGE_STRIPE_X0 -20.0f /* gaugeBossHp stripe k at x = -20 - 12 k */
#define BOSS_GAUGE_STRIPE_STEP -12.0f
enum { BG_BACK, BG_FRONT, BG_BAR, BG_STRIPE, BG_CAP, BG_END };
enum { BG_HP_BAR = 1, BG_HP_CAP = 2, BG_HP_END = 4 };

typedef struct {
    int32_t texture;
    float w, h;
    MessageXform xf;
} BossGaugeQuad;

typedef struct {
    float mul[4], add[3];
} BossGaugeCx;

typedef struct {
    float bar_scale, cap_x, cap_scale;
    uint32_t stripes, flags;
} BossGaugeHpFrame;

typedef struct {
    uint32_t texture_count, vital_frames, hp_frames;
    float fps, bar_x, bar_y, hp_max_width, bar_width;
    LevelTexture textures[BOSS_GAUGE_MAX_TEXTURES];
    const BossGaugeQuad *parts[BOSS_GAUGE_PARTS];
    uint32_t part_count[BOSS_GAUGE_PARTS];
    const BossGaugeCx *vital, *hp_cx;  /* hp_cx: bar, stripes, end piece */
    const BossGaugeHpFrame *hp;
    uint8_t *blob;
} BossGaugeAssets;

static inline void boss_gauge_assets_free(BossGaugeAssets *a) {
    free(a->blob);
    memset(a, 0, sizeof(*a));
}

static inline int boss_gauge_assets_load(BossGaugeAssets *a, const char *path) {
    memset(a, 0, sizeof(*a));
    size_t size = 0, o = 0;
    uint8_t *d = file_read_all(path, &size);
    const uint32_t *h = d ? msg_take(d, size, &o, 44) : NULL;
    if (!h || memcmp(d, "MN9B", 4) || h[1] != 1 || h[2] < 2 || h[2] > BOSS_GAUGE_MAX_TEXTURES ||
        h[4] != BOSS_GAUGE_PARTS || h[5] <= BOSS_GAUGE_ALERT || !h[6])
        goto fail;
    a->blob = d;
    a->texture_count = h[2], a->vital_frames = h[5], a->hp_frames = h[6];
    memcpy(&a->fps, &h[3], 4);
    memcpy(&a->bar_x, &h[7], 16);
    if (!(a->fps > 0.0f) || !(a->bar_width > 0.0f)) goto fail;
    for (uint32_t i = 0; i < a->texture_count; i++) {
        const uint16_t *wh = msg_take(d, size, &o, 4);
        const uint32_t bytes = wh ? (uint32_t)wh[0] * wh[1] * 4 : 0;
        const uint8_t *px = wh ? msg_take(d, size, &o, bytes) : NULL;
        if (!px) goto fail;
        a->textures[i] = (LevelTexture){TEX_RGBA8, wh[0], wh[1], 1, bytes, px, 0};
    }
    for (int p = 0; p < BOSS_GAUGE_PARTS; p++) {
        const uint32_t *n = msg_take(d, size, &o, 4);
        if (!n || !(a->parts[p] = msg_take(d, size, &o, (size_t)*n * sizeof(BossGaugeQuad)))) goto fail;
        a->part_count[p] = *n;
        for (uint32_t q = 0; q < *n; q++)
            if (a->parts[p][q].texture < 0 || (uint32_t)a->parts[p][q].texture >= a->texture_count) goto fail;
    }
    if (!(a->vital = msg_take(d, size, &o, (size_t)a->vital_frames * sizeof(BossGaugeCx))) ||
        !(a->hp_cx = msg_take(d, size, &o, 3 * sizeof(BossGaugeCx))) ||
        !(a->hp = msg_take(d, size, &o, (size_t)a->hp_frames * sizeof(BossGaugeHpFrame))))
        goto fail;
    return 0;
fail:
    free(d);
    memset(a, 0, sizeof(*a));
    return -1;
}

typedef struct {
    int shown;          /* bInScreen */
    float slide;        /* gaugeBossFrameIn frames played: 0 (below, transparent) .. BOSS_GAUGE_SLIDE_FRAMES */
    int init;           /* initBossHp done */
    int hp, recovering, hp_max;
    int alert;          /* bBossWeaken */
    float vital_t;      /* time since alertOn / alertOff */
    float scatter_t;    /* gaugeBossEffXel 'effXelScatter', < 0 when not playing */
} BossGauge;

static inline void boss_gauge_reset(BossGauge *g) {
    memset(g, 0, sizeof(*g));
    g->scatter_t = -1.0f;
}

/* Once per frame. shown: the HUD is in with the boss set; health / recovering = Health and
   Health - WeakenAccumulationDamage out of max; weak: IsWeaken. hfx: the scatter's frame count (may be NULL). */
static inline void boss_gauge_update(BossGauge *g, const BossGaugeAssets *a, const HudFxAssets *hfx, int shown,
                                     int health, int recovering, int max, int weak, float dt) {
    g->shown = shown;
    g->slide = fminf(fmaxf(g->slide + (shown ? dt : -dt) * a->fps, 0.0f), (float)BOSS_GAUGE_SLIDE_FRAMES);
    if (!g->init) {
        g->init = 1;
        g->hp = g->recovering = health;
        g->hp_max = max;
    }
    g->hp_max = max;
    g->recovering = recovering;
    if (health != g->hp) {
        g->hp = health;
        if (hfx && hfx->frames) g->scatter_t = 0.0f;  /* ASBossPlayHPEff */
    } else if (g->scatter_t >= 0.0f && (g->scatter_t += dt) * hfx->fps >= (float)hfx->frames) {
        g->scatter_t = -1.0f;
    }
    if (weak != g->alert) {
        g->alert = weak;
        g->vital_t = 0.0f;
    } else {
        g->vital_t += dt;
    }
}

/* white: the texture index whose quads are solid fills (they take the added colour), -1 none. */
static inline int boss_gauge_emit(int white, const BossGaugeQuad *q, const MessageXform *parent, const BossGaugeCx *cx,
                                  MessageQuad *out) {
    MessageXform c = q->xf, x;
    if (cx) {
        const MessageXform t = {{1, 0, 0, 1, 0, 0}, {cx->mul[0], cx->mul[1], cx->mul[2], cx->mul[3]},
                                {cx->add[0], cx->add[1], cx->add[2]}};
        msg_xform_mul(&t, &q->xf, &c);
    }
    msg_xform_mul(parent, &c, &x);
    if (x.mul[3] <= 0.0f) return 0;
    if (q->texture == white)
        for (int k = 0; k < 3; k++) x.mul[k] += x.add[k], x.add[k] = 0.0f;
    const float corners[4][2] = {{0, 0}, {q->w, 0}, {q->w, q->h}, {0, q->h}};
    out->texture = q->texture;
    for (int k = 0; k < 4; k++) {
        out->corners[k][0] = x.m[0] * corners[k][0] + x.m[2] * corners[k][1] + x.m[4];
        out->corners[k][1] = x.m[1] * corners[k][0] + x.m[3] * corners[k][1] + x.m[5];
    }
    out->uv[0] = out->uv[1] = 0.0f;
    out->uv[2] = out->uv[3] = 1.0f;
    for (int k = 0; k < 4; k++) out->mul[k] = fminf(fmaxf(x.mul[k], 0.0f), 1.0f);
    for (int k = 0; k < 3; k++) out->add[k] = fminf(fmaxf(x.add[k], 0.0f), 1.0f);
    return 1;
}

static inline int boss_gauge_part(const BossGaugeAssets *a, int part, const MessageXform *parent,
                                  const BossGaugeCx *cx, MessageQuad *out, int max) {
    int n = 0;
    for (uint32_t i = 0; i < a->part_count[part] && n < max; i++)
        n += boss_gauge_emit((int)a->texture_count - 1, &a->parts[part][i], parent, cx, &out[n]);
    return n;
}

/* gaugeBoss in view pixels (with the slide), 0 while fully out. */
static inline int boss_gauge_root(const BossGauge *g, MessageXform *root) {
    const int k = (int)g->slide;
    if (k <= 0) return 0;
    const float u = (float)k / (float)BOSS_GAUGE_SLIDE_FRAMES;
    *root = (MessageXform){{BOSS_GAUGE_SCALE, 0, 0, BOSS_GAUGE_SCALE, BOSS_GAUGE_X,
                            BOSS_GAUGE_Y + BOSS_GAUGE_SCALE * BOSS_GAUGE_SLIDE_Y * (1.0f - u)},
                           {1, 1, 1, u}, {0, 0, 0}};
    return 1;
}

static inline float boss_gauge_fraction(int value, int max) {
    return max > 0 ? fminf(fmaxf((float)value / (float)max, 0.0f), 1.0f) : 0.0f;
}

/* front 0: the frame and both bars (below the scatter); front 1: frameBoss on top. Returns the quad count. */
static inline int boss_gauge_quads(const BossGauge *g, const BossGaugeAssets *a, int front, MessageQuad *out, int max) {
    MessageXform root, x;
    if (!boss_gauge_root(g, &root)) return 0;
    if (front) return boss_gauge_part(a, BG_FRONT, &root, NULL, out, max);
    int n = boss_gauge_part(a, BG_BACK, &root, NULL, out, max);
    /* gaugeBossVital._width = hpMaxWidth * hp / hpMax. */
    const float vital_w = a->hp_max_width * boss_gauge_fraction(g->hp, g->hp_max);
    const MessageXform vital = {{vital_w / a->bar_width, 0, 0, 1, a->bar_x, a->bar_y}, {1, 1, 1, 1}, {0, 0, 0}};
    const int frames = (int)(g->vital_t * a->fps);
    const int vf = g->alert ? BOSS_GAUGE_ALERT + frames % ((int)a->vital_frames - BOSS_GAUGE_ALERT)
                            : (frames < BOSS_GAUGE_NEUTRAL_STOP ? frames : BOSS_GAUGE_NEUTRAL_STOP);
    msg_xform_mul(&root, &vital, &x);
    if (vital_w > 0.0f) n += boss_gauge_part(a, BG_BAR, &x, &a->vital[vf], out + n, max - n);
    /* gaugeBossHp.gotoAndStop(1 + 1183 * (1 - hpRecovering / hpMax)). */
    int f = (int)((1.0f - boss_gauge_fraction(g->recovering, g->hp_max)) * (float)(a->hp_frames - 1) + 1.0f) - 1;
    if (f > (int)a->hp_frames - 1) f = (int)a->hp_frames - 1;
    if (f < 0) f = 0;
    const BossGaugeHpFrame *hf = &a->hp[f];
    const MessageXform hp = {{1, 0, 0, 1, a->bar_x, a->bar_y}, {1, 1, 1, 1}, {0, 0, 0}};
    MessageXform hpx;
    msg_xform_mul(&root, &hp, &hpx);
    if (hf->flags & BG_HP_BAR) {
        const MessageXform s = {{hf->bar_scale, 0, 0, 1, 0, 0}, {1, 1, 1, 1}, {0, 0, 0}};
        msg_xform_mul(&hpx, &s, &x);
        n += boss_gauge_part(a, BG_BAR, &x, &a->hp_cx[0], out + n, max - n);
    }
    for (uint32_t k = 0; k < hf->stripes && n < max; k++) {
        const MessageXform s = {{1, 0, 0, 1, BOSS_GAUGE_STRIPE_X0 + BOSS_GAUGE_STRIPE_STEP * (float)k, 0}, {1, 1, 1, 1}, {0, 0, 0}};
        msg_xform_mul(&hpx, &s, &x);
        n += boss_gauge_part(a, BG_STRIPE, &x, &a->hp_cx[1], out + n, max - n);
    }
    if (hf->flags & BG_HP_END) n += boss_gauge_part(a, BG_END, &hpx, &a->hp_cx[2], out + n, max - n);
    if (hf->flags & BG_HP_CAP) {
        const MessageXform s = {{hf->cap_scale, 0, 0, 1, hf->cap_x, 0}, {1, 1, 1, 1}, {0, 0, 0}};
        msg_xform_mul(&hpx, &s, &x);
        n += boss_gauge_part(a, BG_CAP, &x, NULL, out + n, max - n);
    }
    return n;
}

/* The xel scatter (hudfx.bin textures). Those quads carry the player gauge's x flip; the boss clip has none. */
static inline int boss_gauge_scatter_quads(const BossGauge *g, const BossGaugeAssets *a, const HudFxAssets *hfx,
                                           MessageQuad *out, int max) {
    MessageXform root, x;
    if (g->scatter_t < 0.0f || !hfx || !hfx->frames || !boss_gauge_root(g, &root)) return 0;
    const uint32_t f = (uint32_t)(g->scatter_t * hfx->fps);
    if (f >= hfx->frames) return 0;
    const float hp_max_x = a->bar_x - a->hp_max_width;
    const float ex = hp_max_x + a->hp_max_width * (1.0f - boss_gauge_fraction(g->recovering, g->hp_max));
    const MessageXform clip = {{-1, 0, 0, 1, ex, a->bar_y}, {1, 1, 1, 1}, {0, 0, 0}};
    msg_xform_mul(&root, &clip, &x);
    int n = 0;
    for (uint32_t i = 0; i < hfx->ranges[f * 2 + 1] && n < max; i++) {
        const HudFxQuad *q = &hfx->quads[hfx->ranges[f * 2] + i];
        const BossGaugeQuad bq = {q->texture, q->w, q->h, q->xf};
        n += boss_gauge_emit(-1, &bq, &x, NULL, &out[n]);
    }
    return n;
}

#endif
