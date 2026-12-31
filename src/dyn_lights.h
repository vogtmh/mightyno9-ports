#ifndef MN9_DYN_LIGHTS_H
#define MN9_DYN_LIGHTS_H
/* Projectile lights. MN9Shell.SpawnFlightEffects -> CreateProjectileLight attaches the shell's ProjectileLightClass
   (a PointLightComponent) while it flies; ExplodeEvent spawns its ExplosionLightClass (MN9ExplosionLight, whose
   TimeShift keys are interpolated over its life). Shaded like the level's baked lights (src/street_lights.h):
   (LightColor / 255)^2.2 * Brightness * (1 - d^2 / R^2)^FalloffExponent 2 * N.L, added in linear. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "enemy.h"
#include "player.h"

#define DYN_LIGHTS_MAX 8
#define DYN_FLASHES_MAX 16
#define DYN_FLASH_MERGE 300.0f
#define DYN_FLASH_COVER 1000.0f  /* port: no buster shot or enemy bullet light this close to a burning flash */

typedef struct {
    float pos[3], radius;
    float color[3];  /* linear, times Brightness */
} DynLight;

/* A ProjectileLightClass default (LightColor bytes, Radius, Brightness) or one MN9ExplosionLight TimeShift key. */
typedef struct {
    float time, radius, brightness;
    unsigned char rgb[3];
} DynLightKey;

/* MN9Shell_Spw09Buster_Light is radius 600, brightness 0.1; widened and brightened by user request. */
static const DynLightKey DYN_BUSTER = {0, 750, 0.14f, {255, 200, 0}};
/* MN9Shell_Spw05Buster_Light: Battalion's bullets (MN9Shell_Spw05Bullet); Dynatron's bits (MN9Spw03BitPawn) recolour it. */
static const DynLightKey DYN_SPW05 = {0, 600, 0.2f, {155, 255, 155}};
static const DynLightKey DYN_BULLET = {0, 600, 0.1f, {255, 200, 0}};          /* MN9Shell_BulletNormal_Light */
static const DynLightKey DYN_MISSILE = {0, 600, 0.3f, {210, 210, 255}};       /* MN9Shell_Missile_Light */
static const DynLightKey DYN_ZK17_SHOT = {0, 500, 0.1f, {255, 255, 255}};     /* MN9Shell_Zk17Bullet_Light */
static const DynLightKey DYN_ZK17_SHELL = {0, 700, 0.2f, {255, 255, 255}};    /* MN9Shell_Zk17Electrification_Light */
/* Zk18's marble and sparks reference MN9Shell_Zk18ElectroMarble_Light / ElectroBullet_Light, but the original shows no
   light from either (user observation): not ported. */

enum { DYN_FLASH_NORMAL, DYN_FLASH_MISSILE, DYN_FLASH_KINDS };
static const DynLightKey DYN_FLASH_KEYS[DYN_FLASH_KINDS][4] = {
    /* MN9ExplosionLight_Normal (Spw09Buster, BulletNormal) */
    {{0.0f, 600, 0.1f, {255, 200, 255}}, {0.1f, 800, 0.2f, {255, 200, 0}}, {0.2f, 600, 0.1f, {255, 200, 100}},
     {0.26f, 0, 0.0f, {255, 200, 100}}},
    /* MN9ExplosionLight_Missile (MN9Shell_Spw05Bullet) */
    {{0.0f, 600, 0.1f, {255, 200, 255}}, {0.1f, 1000, 0.2f, {255, 200, 100}}, {0.2f, 600, 0.1f, {255, 200, 100}},
     {0.26f, 0, 0.0f, {255, 200, 100}}},
};

typedef struct {
    int kind;
    float pos[3], time;
} DynFlash;

typedef struct {
    DynLight lights[DYN_LIGHTS_MAX];
    int count;
    int projectiles;  /* lights[0 .. projectiles): shells and flashes (dyn_lights_update); then the stage's own */
    DynFlash flashes[DYN_FLASHES_MAX];
    int flash_count;
} DynLights;

static inline float dyn_srgb(float byte) { return powf(byte / 255.0f, 2.2f); }

static inline DynLight dyn_light_at(const float pos[3], const DynLightKey *k, float scale) {
    DynLight l = {{pos[0], pos[1], pos[2]}, k->radius, {0, 0, 0}};
    for (int c = 0; c < 3; c++) l.color[c] = dyn_srgb(k->rgb[c]) * k->brightness * scale;
    return l;
}

/* UDKExplosionLight.Tick: Radius, Brightness and LightColor interpolated between the TimeShift keys. */
static inline int dyn_flash_light(const DynFlash *f, DynLight *out) {
    const DynLightKey *k = DYN_FLASH_KEYS[f->kind];
    int i = 1;
    while (i < 4 && k[i].time < f->time) i++;
    if (i >= 4) return 0;
    const float span = k[i].time - k[i - 1].time, t = span > 0 ? (f->time - k[i - 1].time) / span : 1.0f;
    const float brightness = k[i - 1].brightness + (k[i].brightness - k[i - 1].brightness) * t;
    *out = (DynLight){{f->pos[0], f->pos[1], f->pos[2]}, k[i - 1].radius + (k[i].radius - k[i - 1].radius) * t, {0}};
    for (int c = 0; c < 3; c++) {
        const float rgb = k[i - 1].rgb[c] + ((float)k[i].rgb[c] - k[i - 1].rgb[c]) * t;
        out->color[c] = dyn_srgb(rgb) * brightness;
    }
    return out->radius > 1.0f && brightness > 0.0f;
}

static inline void dyn_lights_reset(DynLights *d) { memset(d, 0, sizeof(*d)); }

static inline void dyn_flash_add(DynLights *d, int kind, const float pos[3]) {
    /* A flash of the same kind still burning nearby restarts here: stacked flashes cost a light pass each. */
    for (int i = 0; i < d->flash_count; i++) {
        DynFlash *f = &d->flashes[i];
        const float dy = f->pos[1] - pos[1], dz = f->pos[2] - pos[2];
        if (f->kind == kind && dy * dy + dz * dz < DYN_FLASH_MERGE * DYN_FLASH_MERGE) {
            *f = (DynFlash){kind, {pos[0], pos[1], pos[2]}, 0.0f};
            return;
        }
    }
    int slot = d->flash_count;
    if (slot == DYN_FLASHES_MAX) {  /* full: replace the oldest */
        slot = 0;
        for (int i = 1; i < DYN_FLASHES_MAX; i++)
            if (d->flashes[i].time > d->flashes[slot].time) slot = i;
    } else {
        d->flash_count++;
    }
    d->flashes[slot] = (DynFlash){kind, {pos[0], pos[1], pos[2]}, 0.0f};
}

/* Keeps the DYN_LIGHTS_MAX lights nearest to the camera along the stage (the stage's own lights: Prison). */
static inline void dyn_lights_offer(DynLights *d, DynLight l, const float cam[3]) {
    const float dist = fabsf(l.pos[1] - cam[1]);
    if (d->count < DYN_LIGHTS_MAX) {
        d->lights[d->count++] = l;
        return;
    }
    int far = 0;
    for (int i = 1; i < d->count; i++)
        if (fabsf(d->lights[i].pos[1] - cam[1]) > fabsf(d->lights[far].pos[1] - cam[1])) far = i;
    if (dist < fabsf(d->lights[far].pos[1] - cam[1])) d->lights[far] = l;
}

/* An impact flash still burning within DYN_FLASH_COVER of pos already lights its surroundings. */
static inline int dyn_flash_covers(const DynLights *d, const float pos[3]) {
    for (int i = 0; i < d->flash_count; i++) {
        const float dy = d->flashes[i].pos[1] - pos[1], dz = d->flashes[i].pos[2] - pos[2];
        if (dy * dy + dz * dz < DYN_FLASH_COVER * DYN_FLASH_COVER) return 1;
    }
    return 0;
}

/* Port: projectile lights (every shell and impact flash, Beck's or an enemy's, on every stage, bloom on or off) follow
   one rule. 1. A shell's light goes dark within DYN_FLASH_COVER of a burning flash (the flash lights that spot).
   2. Lights within half the smaller radius of each other merge (brightness-weighted position, summed colour, larger
   radius): a burst (Zk01: five bullets 120 apart) lights its surroundings almost the same way as one light.
   3. At most DYN_PROJECTILE_LIGHTS remain, nearest to the camera along the stage. With at most DYN_LIGHTS_PER_PASS
   they are always shaded inside the base pass (main.c draw_lit_dyn_batch); surfaces it cannot draw (movers, belts,
   emissive pairs) get no projectile light instead of an extra pass. So any number of shots costs the same.
   One light keeps the base pass on the one-light shader (device 2026-11-03: two cost Power Plant fire_70700 7 fps). */
#define DYN_PROJECTILE_LIGHTS 1
#define DYN_CANDIDATES 64

static inline void dyn_candidate(DynLight *c, int *n, DynLight l, int shell, const DynLights *d) {
    if (*n == DYN_CANDIDATES || (shell && dyn_flash_covers(d, l.pos))) return;
    for (int i = 0; i < *n; i++) {
        DynLight *m = &c[i];
        const float merge = 0.5f * fminf(m->radius, l.radius);
        float d2 = 0.0f;
        for (int k = 0; k < 3; k++) d2 += (m->pos[k] - l.pos[k]) * (m->pos[k] - l.pos[k]);
        if (d2 >= merge * merge) continue;
        const float wm = m->color[0] + m->color[1] + m->color[2], wl = l.color[0] + l.color[1] + l.color[2];
        const float t = wm + wl > 0.0f ? wl / (wm + wl) : 0.5f;
        for (int k = 0; k < 3; k++) {
            m->pos[k] += (l.pos[k] - m->pos[k]) * t;
            m->color[k] += l.color[k];
        }
        m->radius = fmaxf(m->radius, l.radius);
        return;
    }
    c[(*n)++] = l;
}

/* After player_update and enemies_update: this frame's projectile lights and explosion flashes. */
static inline void dyn_lights_update(DynLights *d, const Player *p, const Enemies *s, const float cam[3], float dt) {
    for (int i = 0; i < d->flash_count;) {
        d->flashes[i].time += dt;
        if (d->flashes[i].time > DYN_FLASH_KEYS[d->flashes[i].kind][3].time) d->flashes[i] = d->flashes[--d->flash_count];
        else i++;
    }
    for (int i = 0; p && i < p->event_count; i++) {
        const PlayerEvent *e = &p->events[i];
        const Shot *shot = e->shot >= 0 && e->shot < PLAYER_MAX_SHOTS ? &p->shots[e->shot] : NULL;
        /* Ray's W05 shares Beck's buster shell kind and particles, not its world lights. */
        if ((!shot || shot->ray != PLAYER_WEAPON_BATTALION) &&
            ((e->type == PEV_SHOT_HIT && shot && shot->kind == SHOT_BUSTER) || e->type == PEV_SHOT_PIERCE))
            dyn_flash_add(d, DYN_FLASH_NORMAL, e->pos);
        if (e->type == PEV_SHOT_EXPLODE) dyn_flash_add(d, DYN_FLASH_MISSILE, e->pos);  /* explode_sticky */
    }
    for (int i = 0; s && i < s->event_count; i++) {
        const EnemyEvent *e = &s->events[i];
        if (e->type != EEV_BULLET_HIT || e->bullet < 0 || e->bullet >= ENEMY_MAX_BULLETS) continue;
        const EnemyBullet *b = &s->bullets[e->bullet];
        if (b->fx_kind == BULLET_FX_NORMAL)
            dyn_flash_add(d, b->homing > 0.0f ? DYN_FLASH_MISSILE : DYN_FLASH_NORMAL, e->pos);
        else if (b->fx_kind == BULLET_FX_BS05_MISSILE) dyn_flash_add(d, DYN_FLASH_MISSILE, e->pos);
    }
    DynLight c[DYN_CANDIDATES];
    int n = 0;
    for (int i = 0; i < d->flash_count; i++) {
        DynLight l;
        if (dyn_flash_light(&d->flashes[i], &l)) dyn_candidate(c, &n, l, 0, d);
    }
    for (int i = 0; p && i < PLAYER_MAX_SHOTS; i++) {
        const Shot *shot = &p->shots[i];
        if (!shot->active) continue;
        if (shot->kind == SHOT_BUSTER && shot->ray != PLAYER_WEAPON_BATTALION)
            dyn_candidate(c, &n, dyn_light_at(shot->pos, &DYN_BUSTER, 1.0f), 1, d);
        else if (shot->kind == SHOT_STICKY && !shot->sticky_cloaked)
            dyn_candidate(c, &n, dyn_light_at(shot->pos, &DYN_SPW05, 1.0f), 1, d);
        else if (shot->kind == SHOT_BIT && s && shot->stuck > 0 && shot->stuck <= s->count &&
                 enemy_weakened(&s->e[shot->stuck - 1])) {
            /* Both versions extinguish the light on attachment, then ChangeColor uses the weakened host's color. */
            float w[3];
            enemy_weaken_effect_color(s->e[shot->stuck - 1].type, w);
            const DynLightKey k = {0, DYN_SPW05.radius, DYN_SPW05.brightness,
                                   {(unsigned char)(w[0] * 255.0f + 0.5f), (unsigned char)(w[1] * 255.0f + 0.5f),
                                    (unsigned char)(w[2] * 255.0f + 0.5f)}};
            dyn_candidate(c, &n, dyn_light_at(shot->pos, &k, 1.0f), 1, d);
        } else if (shot->kind == SHOT_BIT && shot->ray == PLAYER_WEAPON_DYNA && !shot->stuck &&
                   shot->time >= PLAYER_RAY_BIT_OPEN_DELAY) {
            /* Ray's OpenAnimation lights the shell; Beck's bit has OpenDelay 0 and never runs that timer. */
            const DynLightKey k = {0, DYN_SPW05.radius, 0.1f, {155, 155, 255}};
            dyn_candidate(c, &n, dyn_light_at(shot->pos, &k, 1.0f), 1, d);
        }
    }
    for (int i = 0; s && i < ENEMY_MAX_BULLETS; i++) {
        const EnemyBullet *b = &s->bullets[i];
        if (!b->active) continue;
        const DynLightKey *k = b->fx_kind == BULLET_FX_ZK17 ? &DYN_ZK17_SHOT :
                               b->fx_kind == BULLET_FX_ZK18 ? NULL :
                               b->fx_kind == BULLET_FX_BS05_MISSILE || b->homing > 0.0f ? &DYN_MISSILE :
                               b->fx_kind == BULLET_FX_NORMAL ? &DYN_BULLET : NULL;
        if (k) dyn_candidate(c, &n, dyn_light_at(b->pos, k, 1.0f), 1, d);
    }
    for (int i = 0; s && i < s->count; i++) {
        const Enemy *e = &s->e[i];
        if (!e->alive || !e->active || e->shell_state == SHELL_NONE || e->type != ENEMY_ZK17) continue;
        float at[3] = {s->plane_x, e->y, e->z};
        enemy_socket(s, e, "Fire", at);
        dyn_candidate(c, &n, dyn_light_at(at, &DYN_ZK17_SHELL, 1.0f), 1, d);
    }
    d->count = 0;
    for (int i = 0; i < n; i++) {
        if (d->count < DYN_PROJECTILE_LIGHTS) {
            d->lights[d->count++] = c[i];
            continue;
        }
        int far = 0;
        for (int j = 1; j < d->count; j++)
            if (fabsf(d->lights[j].pos[1] - cam[1]) > fabsf(d->lights[far].pos[1] - cam[1])) far = j;
        if (fabsf(c[i].pos[1] - cam[1]) < fabsf(d->lights[far].pos[1] - cam[1])) d->lights[far] = c[i];
    }
    d->projectiles = d->count;
}

/* Lights shaded together in one additive pass over a batch (their linear light summed before the gamma step). */
#define DYN_LIGHTS_PER_PASS 4

/* Light indices along the stage, so the lights sharing a pass are neighbours (small clip boxes). */
static inline void dyn_lights_order(const DynLights *d, int order[DYN_LIGHTS_MAX]) {
    for (int i = 0; i < d->count; i++) {
        int j = i;
        for (; j > 0 && d->lights[order[j - 1]].pos[1] > d->lights[i].pos[1]; j--) order[j] = order[j - 1];
        order[j] = i;
    }
}

/* Uniforms of one pass: positions relative to the first light (GPU precision far from the world origin), 1/R^2;
   colours; unused slots black. */
static inline void dyn_light_group(const DynLights *d, const int *ids, int n, float origin[3],
                                   float light[DYN_LIGHTS_PER_PASS][4], float color[DYN_LIGHTS_PER_PASS][4]) {
    memset(light, 0, sizeof(float) * 4 * DYN_LIGHTS_PER_PASS);
    memset(color, 0, sizeof(float) * 4 * DYN_LIGHTS_PER_PASS);
    for (int k = 0; k < 3; k++) origin[k] = n > 0 ? d->lights[ids[0]].pos[k] : 0.0f;
    for (int i = 0; i < n && i < DYN_LIGHTS_PER_PASS; i++) {
        const DynLight *l = &d->lights[ids[i]];
        for (int k = 0; k < 3; k++) {
            light[i][k] = l->pos[k] - origin[k];
            color[i][k] = l->color[k];
        }
        light[i][3] = 1.0f / (l->radius * l->radius);
    }
}

/* Screen passes: the screen is cut into DYN_STRIPS columns; each column takes the lights whose rectangle reaches it
   (in stage order, DYN_LIGHTS_PER_PASS per pass), clipped to the column, and neighbouring columns with the same
   lights merge. So a big light (Zk18's radius-1024 marble covers most of the screen) shares its pass with the few
   lights near each part of the screen instead of every pixel being shaded once per four lights on screen. */
#define DYN_STRIPS 4
#define DYN_PASSES_MAX (DYN_STRIPS * ((DYN_LIGHTS_MAX + DYN_LIGHTS_PER_PASS - 1) / DYN_LIGHTS_PER_PASS))

typedef struct {
    int rect[4];  /* x0, y0, x1, y1 (inclusive) */
    int ids[DYN_LIGHTS_PER_PASS], count;
} DynPass;

#define DYN_COST4 2.2f        /* dyn4_f vs dyn1_f per pixel (estimate) */
#define DYN_COST_PASS 20000.0f

static inline float dyn_passes_cost(const DynPass *p, int n) {
    float c = 0.0f;
    for (int i = 0; i < n; i++)
        c += (float)(p[i].rect[2] - p[i].rect[0] + 1) * (float)(p[i].rect[3] - p[i].rect[1] + 1) *
                 (p[i].count == 1 ? 1.0f : DYN_COST4) +
             DYN_COST_PASS;
    return c;
}

static inline int dyn_lights_passes(const DynLights *d, const int rects[][4], const int *on, int view_w,
                                    DynPass out[DYN_PASSES_MAX]) {
    int order[DYN_LIGHTS_MAX], n = 0, prev[DYN_PASSES_MAX], prev_n = 0;
    dyn_lights_order(d, order);
    for (int s = 0; s < DYN_STRIPS; s++) {
        /* Column edges on 32-pixel tiles: the Vita's region clip works per tile, so neighbours must not overlap. */
        const int x0 = (s * view_w / DYN_STRIPS) & ~31;
        const int x1 = s + 1 < DYN_STRIPS ? (((s + 1) * view_w / DYN_STRIPS) & ~31) - 1 : view_w - 1;
        int ids[DYN_LIGHTS_MAX], k = 0, cur[DYN_PASSES_MAX], cur_n = 0;
        for (int j = 0; j < d->count; j++) {
            const int *r = rects[order[j]];
            if (on[order[j]] && r[0] <= x1 && r[2] >= x0) ids[k++] = order[j];
        }
        for (int g = 0; g < k; g += DYN_LIGHTS_PER_PASS) {
            DynPass p = {{x1, 0x7fffffff, x0, -1}, {0}, k - g < DYN_LIGHTS_PER_PASS ? k - g : DYN_LIGHTS_PER_PASS};
            for (int i = 0; i < p.count; i++) {
                const int *r = rects[p.ids[i] = ids[g + i]];
                if (r[0] < p.rect[0]) p.rect[0] = r[0];
                if (r[1] < p.rect[1]) p.rect[1] = r[1];
                if (r[2] > p.rect[2]) p.rect[2] = r[2];
                if (r[3] > p.rect[3]) p.rect[3] = r[3];
            }
            if (p.rect[0] < x0) p.rect[0] = x0;
            if (p.rect[2] > x1) p.rect[2] = x1;
            int at = -1;
            for (int q = 0; q < prev_n && at < 0; q++) {
                const DynPass *o = &out[prev[q]];
                if (o->count == p.count && o->rect[2] == x0 - 1 && !memcmp(o->ids, p.ids, sizeof(int) * (size_t)p.count))
                    at = prev[q];
            }
            if (at >= 0) out[at].rect[2] = p.rect[2];
            else out[at = n++] = p;
            cur[cur_n++] = at;
        }
        memcpy(prev, cur, sizeof(int) * (size_t)cur_n);
        prev_n = cur_n;
    }
    /* Column passes only pay off when they save shading: compare with whole-screen groups (four lights in stage
       order, union rectangle). Cost = pixels times the shader weight (one light 1, four-light shader DYN_COST4) plus
       DYN_COST_PASS pixels per pass for redrawing the batches. */
    DynPass whole[DYN_PASSES_MAX];
    int nw = 0, ids[DYN_LIGHTS_MAX], k = 0;
    for (int j = 0; j < d->count; j++)
        if (on[order[j]]) ids[k++] = order[j];
    for (int g = 0; g < k; g += DYN_LIGHTS_PER_PASS) {
        DynPass p = {{0x7fffffff, 0x7fffffff, -1, -1}, {0}, k - g < DYN_LIGHTS_PER_PASS ? k - g : DYN_LIGHTS_PER_PASS};
        for (int i = 0; i < p.count; i++) {
            const int *r = rects[p.ids[i] = ids[g + i]];
            if (r[0] < p.rect[0]) p.rect[0] = r[0];
            if (r[1] < p.rect[1]) p.rect[1] = r[1];
            if (r[2] > p.rect[2]) p.rect[2] = r[2];
            if (r[3] > p.rect[3]) p.rect[3] = r[3];
        }
        whole[nw++] = p;
    }
    if (dyn_passes_cost(whole, nw) <= dyn_passes_cost(out, n)) {
        memcpy(out, whole, sizeof(DynPass) * (size_t)nw);
        n = nw;
    }
    return n;
}

/* Port: a light skips a surface whose baked light (with the runtime sun) is so bright that the light would raise its
   brightness by less than 15% even at the light's centre ((1.15^2 - 1) of the baked light, linear): there it barely
   shows, yet costs its share of the scene's fill rate (rule for every stage, 2026-11-03). */
#define DYN_VISIBLE_RATIO 0.3225f
static inline int dyn_light_shows(const Level *lv, uint32_t i, const DynLight *l) {
    const float baked = level_batch_light(lv, i);
    const float peak = 0.2126f * l->color[0] + 0.7152f * l->color[1] + 0.0722f * l->color[2];
    return baked <= 0.0f || peak >= baked * DYN_VISIBLE_RATIO;
}

/* A batch the light pass draws: lightmapped, opaque or masked scenery whose bounds reach the light. */
static inline int dyn_light_batch(const Level *lv, uint32_t i, const DynLight *l) {
    const LevelBatch *b = &lv->batches[i];
    const int prison_mover = lv->batch_mover && lv->batch_mover[i] >= 0 &&
                            !strncmp(lv->movers[lv->batch_mover[i]].name, "Call", 4);
    if ((b->lightmap < 0 && !prison_mover) || (b->flags & (BATCH_BLENDED | BATCH_SKY | BATCH_EMISSIVE_OVERLAY | BATCH_LED | BATCH_HOLO |
                                        BATCH_MONITOR)))
        return 0;
    if (!dyn_light_shows(lv, i, l)) return 0;
    DynLight local = *l;
    int moved;
    if (level_batch_hidden(lv, i, &moved)) return 0;
    if (moved >= 0) {
        level_mover_inverse_point(lv, moved, l->pos, local.pos);
        l = &local;
    }
    if (!lv->batch_bounds) {
        float d2 = 0.0f;
        for (int k = 0; k < 3; k++) d2 += (b->center[k] - l->pos[k]) * (b->center[k] - l->pos[k]);
        return d2 < (b->radius + l->radius) * (b->radius + l->radius);
    }
    const LevelBounds *box = &lv->batch_bounds[i];
    float d2 = 0.0f;
    for (int k = 0; k < 3; k++) {
        const float v = l->pos[k] < box->min[k] ? box->min[k] - l->pos[k] : l->pos[k] > box->max[k] ? l->pos[k] - box->max[k] : 0.0f;
        d2 += v * v;
    }
    return d2 < l->radius * l->radius;
}

/* Light passes redraw only the part of a batch inside their lights' spheres: lightable batches are cut into chunks of
   DYN_CHUNK_TRIS consecutive triangles with their bounds, and the full chunks are sorted by depth band (DYN_CHUNK_BAND
   along X), then along the stage (Y centre). The bands keep the back walls out of the chunks near the gameplay plane.
   Chunks keep the authored triangle order: sorting single triangles raised the vertex shading of every frame by half
   (City 1.46 -> 2.25 vertices per triangle in a 16-entry cache) for about 20% fewer light pass triangles. */
#define DYN_CHUNK_TRIS 64
#define DYN_CHUNK_BAND 256.0f

typedef struct {
    float min[3], max[3];
} DynChunk;

typedef struct {
    DynChunk *chunks;
    uint32_t *first;  /* per batch: its first chunk; first[i + 1] - first[i] chunks (0 = draw the whole batch) */
    uint32_t *lit, stamp;  /* per batch: == stamp when the base pass already shaded this frame's lights on it */
} DynChunks;

static inline void dyn_chunks_free(DynChunks *c) {
    free(c->chunks);
    free(c->first);
    free(c->lit);
    memset(c, 0, sizeof(*c));
}

typedef struct {
    int group;  /* Level.glow_count: chunks of triangles with the same glows, or across a boundary, keep their place */
    int32_t band;
    float key;
    uint32_t chunk;
} DynSortChunk;

static inline int dyn_sort_chunk(const void *a, const void *b) {
    const DynSortChunk *s = a, *t = b;
    if (s->group != t->group) return s->group < t->group ? -1 : 1;
    if (s->band != t->band) return s->band < t->band ? -1 : 1;
    if (s->key != t->key) return s->key < t->key ? -1 : 1;
    return (s->chunk > t->chunk) - (s->chunk < t->chunk);
}

/* Reorders indices (the level's index array or its GPU copy, before drawing; opaque and masked batches only, so the
   order does not show) and builds the chunk table. Returns 0, or -1 without memory (whole batches are drawn). */
static inline int dyn_chunks_build(DynChunks *c, const Level *lv, uint16_t *indices) {
    memset(c, 0, sizeof(*c));
    c->first = calloc(lv->batch_count + 1, sizeof(uint32_t));
    uint32_t total = 0, most = 0;
    for (uint32_t i = 0; c->first && i < lv->batch_count; i++) {
        const LevelBatch *b = &lv->batches[i];
        const int lightable = b->lightmap >= 0 && b->index_count >= 3 * DYN_CHUNK_TRIS &&
                              !(b->flags & (BATCH_BLENDED | BATCH_SKY | BATCH_EMISSIVE_OVERLAY | BATCH_LED |
                                            BATCH_HOLO | BATCH_MONITOR)) &&
                              !(lv->batch_mover && lv->batch_mover[i] >= 0);
        if (lightable) {
            total += (b->index_count / 3 + DYN_CHUNK_TRIS - 1) / DYN_CHUNK_TRIS;
            if (b->index_count / 3 > most) most = b->index_count / 3;
        }
    }
    c->chunks = c->first ? malloc((total ? total : 1) * sizeof(DynChunk)) : NULL;
    c->lit = c->chunks ? calloc(lv->batch_count + 1, sizeof(uint32_t)) : NULL;
    const uint32_t most_chunks = (most + DYN_CHUNK_TRIS - 1) / DYN_CHUNK_TRIS;
    DynSortChunk *order = c->lit ? malloc((most_chunks ? most_chunks : 1) * sizeof(DynSortChunk)) : NULL;
    uint16_t *copy = order ? malloc((most ? most : 1) * 3 * sizeof(uint16_t)) : NULL;
    if (!copy) {
        free(order);
        dyn_chunks_free(c);
        return -1;
    }
    uint32_t at = 0;
    for (uint32_t i = 0; i < lv->batch_count; i++) {
        const LevelBatch *b = &lv->batches[i];
        c->first[i] = at;
        const int lightable = b->lightmap >= 0 && b->index_count >= 3 * DYN_CHUNK_TRIS &&
                              !(b->flags & (BATCH_BLENDED | BATCH_SKY | BATCH_EMISSIVE_OVERLAY | BATCH_LED |
                                            BATCH_HOLO | BATCH_MONITOR)) &&
                              !(lv->batch_mover && lv->batch_mover[i] >= 0);
        if (!lightable) continue;
        const uint32_t n = b->index_count / 3, chunks = (n + DYN_CHUNK_TRIS - 1) / DYN_CHUNK_TRIS;
        const uint32_t full = n / DYN_CHUNK_TRIS;  /* the short tail chunk stays last: chunk k starts at k * TRIS */
        uint16_t *ix = indices + b->first_index;
        const LevelVertex *v = lv->vertices + b->first_vertex;
        memcpy(copy, ix, (size_t)n * 3 * sizeof(uint16_t));
        for (uint32_t k = 0; k < chunks; k++) {
            float x = 0.0f, y = 0.0f;
            for (uint32_t q = k * DYN_CHUNK_TRIS * 3; q < (k + 1) * DYN_CHUNK_TRIS * 3 && q < n * 3; q++) {
                x += v[copy[q]].pos[0];
                y += v[copy[q]].pos[1];
            }
            const uint32_t count = (k + 1 < chunks || n % DYN_CHUNK_TRIS == 0 ? DYN_CHUNK_TRIS : n % DYN_CHUNK_TRIS) * 3;
            int group = 0;
            if (lv->glow_count) {
                uint32_t end = 0, last = k * DYN_CHUNK_TRIS * 3 + count;
                for (int m = (1 << LEVEL_GLOW_SLOTS) - 1; m >= 0 && lv->glow_slot[i][0] >= 0; m--, group += 2)
                    if ((end += lv->glow_count[i][m]) > k * DYN_CHUNK_TRIS * 3) {
                        group += end < last;
                        break;
                    }
            }
            order[k] = (DynSortChunk){group, (int32_t)floorf(x / ((float)count * DYN_CHUNK_BAND)), y / (float)count, k};
        }
        qsort(order, full, sizeof(DynSortChunk), dyn_sort_chunk);
        for (uint32_t k = 0; k < chunks; k++) {
            const uint32_t s = order[k].chunk * DYN_CHUNK_TRIS * 3;
            const uint32_t e = s + DYN_CHUNK_TRIS * 3 < n * 3 ? s + DYN_CHUNK_TRIS * 3 : n * 3;
            uint16_t *dst = ix + k * DYN_CHUNK_TRIS * 3;
            memcpy(dst, copy + s, (e - s) * sizeof(uint16_t));
            DynChunk *box = &c->chunks[at + k];
            for (uint32_t q = 0; q < e - s; q++)
                for (int a = 0; a < 3; a++) {
                    const float p = v[dst[q]].pos[a];
                    if (q == 0 || p < box->min[a]) box->min[a] = p;
                    if (q == 0 || p > box->max[a]) box->max[a] = p;
                }
        }
        at += chunks;
    }
    c->first[lv->batch_count] = at;
    free(order);
    free(copy);
    return 0;
}

typedef struct {
    uint32_t first, count;  /* absolute first index, index count */
} DynRun;

/* Draws per batch and pass; skipped chunks up to DYN_RUN_GAP between two runs are drawn instead of a new draw. */
#define DYN_RUNS_MAX 8
#define DYN_RUN_GAP 2

static inline int dyn_chunk_lit(const DynChunk *k, const DynLight *l) {
    float d2 = 0.0f;
    for (int a = 0; a < 3; a++) {
        const float v = l->pos[a] < k->min[a] ? k->min[a] - l->pos[a] : l->pos[a] > k->max[a] ? l->pos[a] - k->max[a] : 0.0f;
        d2 += v * v;
    }
    return d2 < l->radius * l->radius;
}

/* The batch's index runs reaching the spheres of lights ids[0..n): returns the run count (0 = none). Unchunked
   batches are one run. Lights in the level's space (movers are never chunked). */
static inline int dyn_chunk_runs(const DynChunks *c, const Level *lv, uint32_t batch, const DynLights *d,
                                 const int *ids, int n, DynRun runs[DYN_RUNS_MAX]) {
    const LevelBatch *b = &lv->batches[batch];
    const uint32_t c0 = c->chunks ? c->first[batch] : 0, chunks = c->chunks ? c->first[batch + 1] - c0 : 0;
    if (!chunks) {
        runs[0] = (DynRun){b->first_index, b->index_count};
        return 1;
    }
    int count = 0;
    uint32_t end = 0;  /* chunk after the last run */
    for (uint32_t k = 0; k < chunks; k++) {
        int lit = 0;
        for (int i = 0; i < n && !lit; i++) lit = dyn_chunk_lit(&c->chunks[c0 + k], &d->lights[ids[i]]);
        if (!lit) continue;
        const uint32_t first = b->first_index + k * DYN_CHUNK_TRIS * 3;
        const uint32_t stop = (k + 1) * DYN_CHUNK_TRIS * 3 < b->index_count ? (k + 1) * DYN_CHUNK_TRIS * 3 : b->index_count;
        if (count && (k - end <= DYN_RUN_GAP || count == DYN_RUNS_MAX))
            runs[count - 1].count = b->first_index + stop - runs[count - 1].first;
        else
            runs[count++] = (DynRun){first, b->first_index + stop - first};
        end = k + 1;
    }
    return count;
}

#endif
