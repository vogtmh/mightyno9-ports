#ifndef MN9_STREET_LIGHTS_H
#define MN9_STREET_LIGHTS_H
/* Movable street lights and flickering emission (level MN9T, tools/export_level.py).
   Map10_Lights: 14 SpotLightMovables; a looping Kismet Matinee (Break_Light, 1.5 s) sets the Brightness of the
   seven tagged SpotLightMovable_ChangeOnOff and, through its event outputs, M_Tut_StreetPorl00_INST's
   Change_Emissive_Light to the same values. The others keep Brightness 6 and the parent material's default 1.
   Shading as the engine's spot light: colour * brightness * pow(saturate(1 - d^2/R^2), falloff)
   * saturate((cos - cos_outer) / (cos_inner - cos_outer))^2 * N.L, added in linear to the lightmap. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "level.h"
#include "viewer.h"

static inline float level_curve_eval(const Level *lv, int curve, float time) {
    if (curve < 0 || (uint32_t)curve >= lv->curve_count) return 1.0f;
    const LevelCurve *c = &lv->curves[curve];
    const float (*k)[2] = lv->curve_keys + c->first_key;
    const float t = c->length > 0 ? fmodf(fmaxf(time, 0.0f), c->length) : time;
    if (t <= k[0][0]) return k[0][1];
    for (uint32_t i = 1; i < c->key_count; i++) {
        if (t > k[i][0]) continue;
        const float span = k[i][0] - k[i - 1][0];
        return span > 0 ? k[i - 1][1] + (k[i][1] - k[i - 1][1]) * (t - k[i - 1][0]) / span : k[i][1];
    }
    return k[c->key_count - 1][1];
}

static inline float street_light_brightness(const Level *lv, const LevelLight *l, float time) {
    return l->curve >= 0 ? level_curve_eval(lv, l->curve, time) : l->brightness;
}

/* MN9Y: each twinned batch shows the lightmap baked for the level nearest its curve's brightness now. */
static inline void level_twins_update(Level *lv, float time) {
    for (uint32_t i = 0; i < lv->twin_count;) {
        const uint32_t batch = lv->twins[i].batch;
        const float v = level_curve_eval(lv, lv->twins[i].curve, time);
        float best = fabsf(v);
        int32_t lightmap = lv->twin_base[i].lightmap;
        const float *tint = lv->twin_base[i].tint;
        for (; i < lv->twin_count && lv->twins[i].batch == batch; i++) {
            const LevelTwin *t = &lv->twins[i];
            if (fabsf(v - t->level) < best) best = fabsf(v - t->level), lightmap = t->lightmap, tint = t->tint;
        }
        lv->batches[batch].lightmap = lightmap;
        memcpy(lv->batches[batch].tint, tint, sizeof(lv->batches[batch].tint));
    }
}

/* Display-space tint scale of an emissive overlay: linear emission * gain shows as tint * gain^(1/2.2). */
static inline float flicker_tint_scale(const Level *lv, uint32_t flags, float time) {
    if (!(flags & BATCH_FLICKER)) return 1.0f;
    const float g = level_curve_eval(lv, BATCH_FLICKER_CURVE(flags), time);
    return g > 0 ? powf(g, 1.0f / 2.2f) : 0.0f;
}

/* Shader constants: pos + 1/R^2, direction + cos_outer, colour * brightness, (1/(cos_inner - cos_outer), falloff). */
static inline void street_light_params(const LevelLight *l, float brightness, float pos[4], float dir[4],
                                       float color[4], float cone[4]) {
    for (int k = 0; k < 3; k++) {
        pos[k] = l->pos[k];
        dir[k] = l->dir[k];
        color[k] = l->color[k] * brightness;
    }
    pos[3] = 1.0f / (l->radius * l->radius);
    dir[3] = l->cos_outer;
    color[3] = 0.0f;
    cone[0] = 1.0f / fmaxf(l->cos_inner - l->cos_outer, 1e-4f);
    cone[1] = l->falloff;
    cone[2] = cone[3] = 0.0f;
}

/* Screen rectangle (pixels, y down, inclusive) of a world box for scissoring; 0 = off screen. */
static inline int light_box_rect(const float box_min[3], const float box_max[3], const View *v, const Camera *c,
                                 int rect[4]) {
    float center[3], radius = 0;
    for (int k = 0; k < 3; k++) {
        center[k] = (box_min[k] + box_max[k]) * 0.5f;
        radius += (box_max[k] - box_min[k]) * (box_max[k] - box_min[k]) * 0.25f;
    }
    if (!view_visible(v, c, center, sqrtf(radius))) return 0;
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    for (int i = 0; i < 8; i++) {
        const float p[3] = {i & 1 ? box_max[0] : box_min[0], i & 2 ? box_max[1] : box_min[1],
                            i & 4 ? box_max[2] : box_min[2]};
        const float d[3] = {p[0] - c->pos[0], p[1] - c->pos[1], p[2] - c->pos[2]};
        const float z = d[0] * v->forward[0] + d[1] * v->forward[1] + d[2] * v->forward[2];
        if (z < VIEW_NEAR) {
            x0 = y0 = -1e30f;
            x1 = y1 = 1e30f;
            break;
        }
        const float x = (d[0] * v->right[0] + d[1] * v->right[1] + d[2] * v->right[2]) * VIEW_SX / z;
        const float y = (d[0] * v->up[0] + d[1] * v->up[1] + d[2] * v->up[2]) * VIEW_SY / z;
        x0 = fminf(x0, x), x1 = fmaxf(x1, x), y0 = fminf(y0, y), y1 = fmaxf(y1, y);
    }
    rect[0] = (int)fmaxf(0.0f, floorf((x0 * 0.5f + 0.5f) * VIEW_W));
    rect[2] = (int)fminf(VIEW_W - 1.0f, ceilf((x1 * 0.5f + 0.5f) * VIEW_W));
    rect[1] = (int)fmaxf(0.0f, floorf((0.5f - y1 * 0.5f) * VIEW_H));
    rect[3] = (int)fminf(VIEW_H - 1.0f, ceilf((0.5f - y0 * 0.5f) * VIEW_H));
    return rect[0] <= rect[2] && rect[1] <= rect[3];
}

/* Screen rectangle of a sphere from its tangent planes (much tighter than its bounding box's corners); falls back to
   light_box_rect when the camera is inside or too close to the sphere. 0 = off screen. */
static inline int light_sphere_rect(const float pos[3], float radius, const View *v, const Camera *c, int rect[4]) {
    if (!view_visible(v, c, pos, radius)) return 0;
    const float d[3] = {pos[0] - c->pos[0], pos[1] - c->pos[1], pos[2] - c->pos[2]};
    const float cz = d[0] * v->forward[0] + d[1] * v->forward[1] + d[2] * v->forward[2];
    if (cz - radius < VIEW_NEAR) {
        const float lo[3] = {pos[0] - radius, pos[1] - radius, pos[2] - radius};
        const float hi[3] = {pos[0] + radius, pos[1] + radius, pos[2] + radius};
        return light_box_rect(lo, hi, v, c, rect);
    }
    const float cx = d[0] * v->right[0] + d[1] * v->right[1] + d[2] * v->right[2];
    const float cy = d[0] * v->up[0] + d[1] * v->up[1] + d[2] * v->up[2];
    const float r2 = radius * radius, den = cz * cz - r2;
    float s[2][2];
    for (int axis = 0; axis < 2; axis++) {
        const float a = axis ? cy : cx, root = radius * sqrtf(fmaxf(a * a + den, 0.0f));
        s[axis][0] = (a * cz - root) / den;
        s[axis][1] = (a * cz + root) / den;
    }
    const float x0 = s[0][0] * VIEW_SX, x1 = s[0][1] * VIEW_SX, y0 = s[1][0] * VIEW_SY, y1 = s[1][1] * VIEW_SY;
    rect[0] = (int)fmaxf(0.0f, floorf((x0 * 0.5f + 0.5f) * VIEW_W));
    rect[2] = (int)fminf(VIEW_W - 1.0f, ceilf((x1 * 0.5f + 0.5f) * VIEW_W));
    rect[1] = (int)fmaxf(0.0f, floorf((0.5f - y1 * 0.5f) * VIEW_H));
    rect[3] = (int)fminf(VIEW_H - 1.0f, ceilf((0.5f - y0 * 0.5f) * VIEW_H));
    return rect[0] <= rect[2] && rect[1] <= rect[3];
}

/* Visible light with its screen rectangle for scissoring: its lit triangles' box within its sphere (the light is 0
   outside the sphere); 0 = skip. */
static inline int street_light_rect(const LevelLight *l, const View *v, const Camera *c, int rect[4]) {
    int sphere[4];
    if (!light_box_rect(l->box_min, l->box_max, v, c, rect) || !light_sphere_rect(l->pos, l->radius, v, c, sphere))
        return 0;
    for (int k = 0; k < 4; k++) rect[k] = k < 2 ? (rect[k] > sphere[k] ? rect[k] : sphere[k])
                                            : (rect[k] < sphere[k] ? rect[k] : sphere[k]);
    return rect[0] <= rect[2] && rect[1] <= rect[3];
}

/* Adjacent point lights on one flicker curve (the boss-room pair) light the union of their triangles in a single pass:
   each light's term is ~0 (pow(1e-4, falloff)) on triangles outside its sphere. Merged draws index after the level's
   own light_indices, so both index lists can share one buffer. */
typedef struct {
    uint32_t light, first_draw, draw_count;  /* lights light and light + 1 */
} StreetLightPair;

/* Pair pass vertex: each triangle's own copy with its unit face normal (N.L per vertex). */
typedef struct {
    float pos[3], uv0[2], uv1[2], normal[3];
} StreetLightVertex;

typedef struct {
    uint32_t pair_count, draw_count, index_count;
    StreetLightPair *pairs;
    LevelLightDraw *draws;
    uint16_t *indices;
    /* street_light_pair_mesh: merged draw d at vertices[d->first - light_index_count], d->count of them */
    StreetLightVertex *vertices;
    uint32_t max_draw;
} StreetLightMerge;

static inline int street_light_pairable(const LevelLight *a, const LevelLight *b) {
    return a->cos_outer < -1.0f && b->cos_outer < -1.0f && a->curve == b->curve && a->draw_count && b->draw_count;
}

static inline int street_light_compare_u64(const void *a, const void *b) {
    const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

static inline void street_light_merge_free(StreetLightMerge *m) {
    free(m->pairs);
    free(m->draws);
    free(m->indices);
    free(m->vertices);
    memset(m, 0, sizeof(*m));
}

/* Returns 0 on success (possibly with no pairs), -1 when out of memory (m left empty). */
static inline int street_light_merge(const Level *lv, StreetLightMerge *m) {
    memset(m, 0, sizeof(*m));
    uint32_t draws = 0, indices = 0, pairs = 0;
    for (uint32_t i = 0; i + 1 < lv->light_count; i++)
        if (street_light_pairable(&lv->lights[i], &lv->lights[i + 1])) {
            for (int k = 0; k < 2; k++) {
                const LevelLight *l = &lv->lights[i + k];
                draws += l->draw_count;
                for (uint32_t d = 0; d < l->draw_count; d++) indices += lv->light_draws[l->first_draw + d].count;
            }
            pairs++;
            i++;
        }
    if (!pairs) return 0;
    uint64_t *keys = malloc((indices / 3 + 1) * sizeof(*keys));
    m->pairs = malloc(pairs * sizeof(*m->pairs));
    m->draws = malloc(draws * sizeof(*m->draws));
    m->indices = malloc(indices * sizeof(*m->indices));
    if (!keys || !m->pairs || !m->draws || !m->indices) {
        free(keys);
        street_light_merge_free(m);
        return -1;
    }
    for (uint32_t i = 0; i + 1 < lv->light_count; i++) {
        const LevelLight *a = &lv->lights[i], *b = &lv->lights[i + 1];
        if (!street_light_pairable(a, b)) continue;
        StreetLightPair *pair = &m->pairs[m->pair_count++];
        pair->light = i;
        pair->first_draw = m->draw_count;
        /* Union per batch; a light lists each batch once. */
        const LevelLight *both[2] = {a, b};
        for (int k = 0; k < 2; k++)
            for (uint32_t d = 0; d < both[k]->draw_count; d++) {
                const uint32_t batch = lv->light_draws[both[k]->first_draw + d].batch;
                int seen = 0;
                for (uint32_t e = pair->first_draw; e < m->draw_count && !seen; e++) seen = m->draws[e].batch == batch;
                if (seen) continue;
                uint32_t n = 0;
                for (int j = 0; j < 2; j++)
                    for (uint32_t e = 0; e < both[j]->draw_count; e++) {
                        const LevelLightDraw *src = &lv->light_draws[both[j]->first_draw + e];
                        if (src->batch != batch) continue;
                        for (uint32_t t = 0; t + 2 < src->count; t += 3) {
                            const uint16_t *tri = lv->light_indices + src->first + t;
                            keys[n++] = (uint64_t)tri[0] | (uint64_t)tri[1] << 16 | (uint64_t)tri[2] << 32;
                        }
                    }
                qsort(keys, n, sizeof(*keys), street_light_compare_u64);
                LevelLightDraw *out = &m->draws[m->draw_count++];
                out->batch = batch;
                out->first = lv->light_index_count + m->index_count;
                for (uint32_t t = 0; t < n; t++) {
                    if (t && keys[t] == keys[t - 1]) continue;
                    for (int c = 0; c < 3; c++) m->indices[m->index_count++] = (uint16_t)(keys[t] >> (16 * c));
                }
                out->count = lv->light_index_count + m->index_count - out->first;
            }
        pair->draw_count = m->draw_count - pair->first_draw;
        i++;
    }
    free(keys);
    return 0;
}

/* After street_light_merge, while the level's vertices are loaded. 0 = ok, -1 = out of memory (no vertices). */
static inline int street_light_pair_mesh(const Level *lv, StreetLightMerge *m) {
    if (!m->index_count) return 0;
    m->vertices = malloc(m->index_count * sizeof(*m->vertices));
    if (!m->vertices) return -1;
    for (uint32_t k = 0; k < m->draw_count; k++) {
        const LevelLightDraw *d = &m->draws[k];
        const uint32_t first = d->first - lv->light_index_count;
        const LevelVertex *base = lv->vertices + lv->batches[d->batch].first_vertex;
        if (d->count > m->max_draw) m->max_draw = d->count;
        for (uint32_t t = 0; t + 2 < d->count; t += 3) {
            const LevelVertex *v[3];
            for (int c = 0; c < 3; c++) v[c] = base + m->indices[first + t + c];
            float e1[3], e2[3];
            for (int j = 0; j < 3; j++) e1[j] = v[1]->pos[j] - v[0]->pos[j], e2[j] = v[2]->pos[j] - v[0]->pos[j];
            float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            for (int j = 0; j < 3; j++) n[j] = len > 1e-12f ? n[j] / len : 0.0f;
            for (int c = 0; c < 3; c++) {
                StreetLightVertex *o = &m->vertices[first + t + c];
                memcpy(o->pos, v[c]->pos, sizeof(o->pos));
                memcpy(o->uv0, v[c]->uv0, sizeof(o->uv0));
                memcpy(o->uv1, v[c]->uv1, sizeof(o->uv1));
                memcpy(o->normal, n, sizeof(n));
            }
        }
    }
    return 0;
}

#endif
