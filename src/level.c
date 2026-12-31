#include "level.h"

#include "file_io.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const uint8_t *p, *end;
    int ok;
} Cursor;

static const void *take(Cursor *c, size_t n) {
    if (!c->ok || (size_t)(c->end - c->p) < n) {
        c->ok = 0;
        return NULL;
    }
    const void *r = c->p;
    c->p += n;
    return r;
}

void level_classify_overlays(Level *level) {
    if (level->batch_pair)
        for (uint32_t i = 0; i < level->batch_count; i++) level->batch_pair[i] = -1;
    for (uint32_t i = 0; i < level->batch_count; i++) {
        LevelBatch *a = &level->batches[i];
        a->flags &= ~BATCH_SURFACE_OVERLAY;
        if (a->flags & BATCH_EMISSIVE_OVERLAY) {
            a->flags |= BATCH_SURFACE_OVERLAY;
            continue;
        }
        if ((a->flags & (BATCH_BLENDED | BATCH_MASKED)) != BATCH_ADDITIVE ||
            a->lightmap != -1 || !a->index_count || !a->vertex_count) continue;
        for (uint32_t j = 0; j < level->batch_count; j++) {
            const LevelBatch *b = &level->batches[j];
            if (b->flags & (BATCH_BLENDED | BATCH_MASKED)) continue;
            if (a->first_vertex != b->first_vertex || a->vertex_count != b->vertex_count ||
                a->first_index != b->first_index || a->index_count != b->index_count ||
                (a->flags & BATCH_TWO_SIDED) != (b->flags & BATCH_TWO_SIDED) ||
                memcmp(a->center, b->center, sizeof(a->center)) || a->radius != b->radius) continue;
            a->flags |= BATCH_SURFACE_OVERLAY;
            if (level->batch_pair && level->batch_pair[j] < 0 &&
                !(a->flags & (BATCH_SKY | BATCH_LED | BATCH_HOLO | BATCH_FLICKER | BATCH_MONITOR))) {
                level->batch_pair[i] = (int32_t)j;
                level->batch_pair[j] = (int32_t)i;
            }
            break;
        }
    }
}

static uint32_t u32(Cursor *c) {
    uint32_t v = 0;
    const void *p = take(c, 4);
    if (p) memcpy(&v, p, 4);
    return v;
}

#define CLUSTER_CELL 2048.0f

static int compare_u64(const void *a, const void *b) {
    const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

/* 10 bits per axis: +-1M units at 2048 per cell. */
static uint32_t cluster_cell(float v) {
    const float cell = floorf(v / CLUSTER_CELL) + 512.0f;
    return cell < 0.0f ? 0u : cell > 1023.0f ? 1023u : (uint32_t)cell;
}

/* Groups static batches by 2048-unit X/Y/Z cells; movers and batches wider than a cell are always tested. */
static void level_build_clusters(Level *level) {
    const uint32_t n = level->batch_count;
    if (!n) return;
    uint64_t *keys = malloc(n * sizeof(*keys));
    level->clusters = malloc(n * sizeof(*level->clusters));
    level->cluster_batches = malloc(n * sizeof(*level->cluster_batches));
    level->cluster_bits = calloc((n + 31) / 32, sizeof(*level->cluster_bits));
    level->cluster_inside = calloc((n + 31) / 32, sizeof(*level->cluster_inside));
    if (!keys || !level->clusters || !level->cluster_batches || !level->cluster_bits || !level->cluster_inside) {
        free(keys);
        free(level->clusters);
        free(level->cluster_batches);
        free(level->cluster_bits);
        free(level->cluster_inside);
        level->clusters = NULL;
        level->cluster_batches = level->cluster_bits = level->cluster_inside = NULL;
        return;
    }
    for (uint32_t i = 0; i < n; i++) {
        const LevelBatch *b = &level->batches[i];
        const int loose = b->radius > CLUSTER_CELL || (level->batch_mover && level->batch_mover[i] >= 0);
        const uint64_t cell = loose ? 0xFFFFFFFFu
                                    : cluster_cell(b->center[0]) << 20 | cluster_cell(b->center[1]) << 10 |
                                          cluster_cell(b->center[2]);
        keys[i] = cell << 32 | i;
    }
    qsort(keys, n, sizeof(*keys), compare_u64);
    uint32_t count = 0;
    for (uint32_t i = 0; i < n;) {
        const uint64_t cell = keys[i] >> 32;
        LevelCluster *cluster = &level->clusters[count++];
        cluster->first = i;
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        for (; i < n && keys[i] >> 32 == cell; i++) {
            const LevelBatch *b = &level->batches[(uint32_t)keys[i]];
            level->cluster_batches[i] = (uint32_t)keys[i];
            for (int axis = 0; axis < 3; axis++) {
                lo[axis] = fminf(lo[axis], b->center[axis] - b->radius);
                hi[axis] = fmaxf(hi[axis], b->center[axis] + b->radius);
            }
        }
        cluster->count = i - cluster->first;
        for (int axis = 0; axis < 3; axis++) cluster->center[axis] = (lo[axis] + hi[axis]) * 0.5f;
        float radius = 0.0f;
        for (uint32_t k = cluster->first; k < i; k++) {
            const LevelBatch *b = &level->batches[level->cluster_batches[k]];
            const float d[3] = {b->center[0] - cluster->center[0], b->center[1] - cluster->center[1],
                                b->center[2] - cluster->center[2]};
            radius = fmaxf(radius, sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + b->radius);
        }
        /* Margin keeps the enclosing sphere conservative under float rounding. */
        cluster->radius = cell == 0xFFFFFFFFu ? -1.0f : radius * 1.001f + 1.0f;
    }
    level->cluster_count = count;
    free(keys);
}

static uint16_t u16(Cursor *c) {
    uint16_t v = 0;
    const void *p = take(c, 2);
    if (p) memcpy(&v, p, 2);
    return v;
}

static void f32s(Cursor *c, float *out, int n) {
    const void *p = take(c, (size_t)n * 4);
    if (p) memcpy(out, p, (size_t)n * 4);
}

static size_t pad8(size_t n) { return (n + 7) & ~(size_t)7; }

static const void *tail_copy(uint8_t **at, const void *src, size_t bytes) {
    if (!src) return NULL;
    uint8_t *dst = *at;
    memcpy(dst, src, bytes);
    *at += pad8(bytes);
    return dst;
}

static int level_pack_tail(Level *level) {
    size_t total = 0;
#define TAIL_SIZE(field, bytes) if (level->field) total += pad8(bytes);
    LEVEL_RUNTIME_ARRAYS(TAIL_SIZE, level)
#undef TAIL_SIZE
    for (uint32_t m = 0; m < level->mover_count; m++)
        total += pad8((size_t)level->movers[m].batch_count * 4) + pad8((size_t)level->movers[m].segment_count * 16);
    level->tail = malloc(total ? total : 1);
    if (!level->tail) return -1;
    uint8_t *at = level->tail;
#define TAIL_COPY(field, bytes) level->field = tail_copy(&at, level->field, bytes);
    LEVEL_RUNTIME_ARRAYS(TAIL_COPY, level)
#undef TAIL_COPY
    for (uint32_t m = 0; m < level->mover_count; m++) {
        LevelMover *mover = &level->movers[m];
        mover->batches = tail_copy(&at, mover->batches, (size_t)mover->batch_count * 4);
        mover->segments = tail_copy(&at, mover->segments, (size_t)mover->segment_count * 16);
    }
    return 0;
}

/* One texel of mip `mip` as display-space RGB 0..1; 0 if the format is not a colour one. */
static int texel_rgb(const LevelTexture *t, unsigned mip, float u, float v, float out[3]) {
    if (!t->data || t->format == TEX_L8) return 0;
    size_t offset = 0;
    unsigned w = t->width, h = t->height;
    for (unsigned k = 0; k < mip; k++) {
        offset += level_mip_size(t->format, w, h);
        w = w > 1 ? w >> 1 : 1, h = h > 1 ? h >> 1 : 1;
    }
    u -= floorf(u), v -= floorf(v);
    const unsigned x = (unsigned)(u * (float)w) % w, y = (unsigned)(v * (float)h) % h;
    const uint8_t *p = t->data + offset;
    unsigned c565;
    if (t->format == TEX_DXT1 || t->format == TEX_DXT5) {
        const uint8_t *block = p + ((size_t)(y / 4) * ((w + 3) / 4) + x / 4) * (t->format == TEX_DXT5 ? 16 : 8) +
                               (t->format == TEX_DXT5 ? 8 : 0);
        if (offset + level_mip_size(t->format, w, h) > t->size) return 0;
        const unsigned c0 = block[0] | block[1] << 8, c1 = block[2] | block[3] << 8;
        const unsigned index = (block[4 + (y & 3)] >> ((x & 3) * 2)) & 3;
        float e[2][3];
        for (int k = 0; k < 2; k++) {
            const unsigned c = k ? c1 : c0;
            e[k][0] = (float)(c >> 11) / 31.0f, e[k][1] = (float)((c >> 5) & 63) / 63.0f, e[k][2] = (float)(c & 31) / 31.0f;
        }
        for (int ch = 0; ch < 3; ch++) {
            const float a = e[0][ch], b = e[1][ch];
            out[ch] = index == 0 ? a : index == 1 ? b
                    : c0 > c1 || t->format == TEX_DXT5 ? (index == 2 ? (2 * a + b) / 3 : (a + 2 * b) / 3)
                    : index == 2 ? (a + b) / 2 : 0.0f;
        }
        return 1;
    }
    if (t->format == TEX_RGB565) {
        if (offset + (size_t)w * h * 2 > t->size) return 0;
        c565 = p[((size_t)y * w + x) * 2] | p[((size_t)y * w + x) * 2 + 1] << 8;
        out[0] = (float)(c565 >> 11) / 31.0f, out[1] = (float)((c565 >> 5) & 63) / 63.0f, out[2] = (float)(c565 & 31) / 31.0f;
        return 1;
    }
    if (offset + (size_t)w * h * 4 > t->size) return 0;
    for (int ch = 0; ch < 3; ch++) out[ch] = p[((size_t)y * w + x) * 4 + ch] / 255.0f;
    return 1;
}

/* Mean of the batch's linear light luminance over its vertices: (lightmap x tint)^2 from a mip about 1/4 the size (a
   local average), plus the runtime sun (sun_f: colour * N.L * decoded shadow) where the batch has it. */
static float batch_light_of(const Level *level, uint32_t batch, int32_t lightmap) {
    const LevelBatch *b = &level->batches[batch];
    if (lightmap < 0 || (uint32_t)lightmap >= level->texture_count || !b->vertex_count) return -1.0f;
    const LevelTexture *t = &level->textures[lightmap];
    const unsigned mip = t->mips > 2 ? 2 : t->mips ? t->mips - 1u : 0u;
    const int32_t shadow = level->sun_vertices && batch < level->sun_batch_count ? level->batch_shadow[batch] : SUN_NONE;
    const LevelTexture *map = shadow >= 0 && (uint32_t)shadow < level->shadow_count ? &level->shadows[shadow] : NULL;
    const float sun = 0.2126f * level->sun_color[0] + 0.7152f * level->sun_color[1] + 0.0722f * level->sun_color[2];
    double sum = 0;
    uint32_t n = 0;
    const uint32_t step = b->vertex_count > 64 ? b->vertex_count / 64 : 1;  /* load time: at most ~64 samples */
    for (uint32_t i = b->first_vertex; i < b->first_vertex + b->vertex_count; i += step) {
        float rgb[3];
        if (!texel_rgb(t, mip, level->vertices[i].uv1[0], level->vertices[i].uv1[1], rgb)) return -1.0f;
        float m[3];
        for (int ch = 0; ch < 3; ch++) m[ch] = rgb[ch] * b->tint[ch], m[ch] *= m[ch];
        float light = 0.2126f * m[0] + 0.7152f * m[1] + 0.0722f * m[2];
        if (shadow != SUN_NONE) {
            const LevelSunVertex *s = &level->sun_vertices[i];
            float lit = 1.0f;
            if (map && map->data) {
                const unsigned w = map->width ? map->width : 1, h = map->height ? map->height : 1;
                const unsigned x = (unsigned)(s->shadow_uv[0] / 65535.0f * (float)(w - 1));
                const unsigned y = (unsigned)(s->shadow_uv[1] / 65535.0f * (float)(h - 1));
                const float d = map->data[(size_t)y * w + x] / 255.0f;
                const float a = fminf(fmaxf((d + level->sun_decode[0]) * level->sun_decode[1], 0.0f), 1.0f);
                lit = powf(fmaxf(a, 0.0001f), level->sun_decode[2]);
            }
            light += sun * (s->ndl / 65535.0f) * lit;
        }
        sum += light;
        n++;
    }
    return (float)(sum / n);
}

static void level_measure_light(Level *level) {
    level->batch_light = malloc((level->batch_count ? level->batch_count : 1) * sizeof(*level->batch_light));
    for (uint32_t i = 0; level->batch_light && i < level->batch_count; i++) {
        const LevelBatch *b = &level->batches[i];
        LevelBatchLight *l = &level->batch_light[i];
        l->lightmap = b->lightmap;
        l->light[0] = batch_light_of(level, i, b->lightmap);
        l->light[1] = level->batch_light_area && level->batch_light_area[i] >= 0 ?
                      batch_light_of(level, i, b->lightmap + 1) : l->light[0];
    }
}

float level_batch_light(const Level *level, uint32_t batch) {
    if (!level->batch_light) return -1.0f;
    const LevelBatchLight *l = &level->batch_light[batch];
    const int32_t lightmap = level->batches[batch].lightmap;
    /* An MN9Y flicker twin (another lightmap index) is the base light plus a lamp: the base value stands in. */
    return lightmap == l->lightmap + 1 && level->batch_light_area && level->batch_light_area[batch] >= 0 ? l->light[1]
                                                                                                       : l->light[0];
}

void level_release_geometry(Level *level) {
    for (uint32_t i = 0; level->textures && i < level->texture_count; i++) level->textures[i].data = NULL;
    for (uint32_t i = 0; level->shadows && i < level->shadow_count; i++) level->shadows[i].data = NULL;
    level->vertices = NULL;
    level->indices = NULL;
    level->sun_vertices = NULL;
    level->light_indices = NULL;
    free(level->blob);
    level->blob = NULL;
}

static int colo_arena_glow(const Level *level, uint32_t batch) {
    if (!level->has_colo_battle_barrier || !level->has_fog || !level->fog_rays || !level->batch_bounds ||
        batch >= level->batch_count) return 0;
    const LevelBatch *b = &level->batches[batch];
    const unsigned overlay = BATCH_ADDITIVE | BATCH_EMISSIVE_OVERLAY;
    if ((b->flags & overlay) != overlay || b->diffuse < 0 || (uint32_t)b->diffuse >= level->texture_count ||
        !(level->textures[b->diffuse].flags & LEVEL_TEXTURE_COLO_ARENA_GLOW)) return 0;
    const LevelBounds *box = &level->batch_bounds[batch];
    const float *arena = level->colo_battle_barrier;
    if (box->min[0] <= level->plane_x || box->min[1] >= arena[2] || box->max[1] <= arena[0]) return 0;
    return 1;
}

/* The exporter omits dark triangles and repacks vertices, so batch_pair's shared-index
   rule cannot apply. Wall masks retain the exact base bounds; grouped stands do not. */
static void level_pair_colo_walls(Level *level) {
    if (!level->has_colo_battle_barrier || !level->batch_bounds) return;
    int32_t *pair = malloc(level->batch_count * sizeof(*pair));
    if (!pair) return;
    level->colo_wall_pair = pair;
    for (uint32_t i = 0; i < level->batch_count; i++) pair[i] = -1;
    for (uint32_t i = 0; i < level->batch_count; i++) {
        const LevelBatch *e = &level->batches[i];
        if (!colo_arena_glow(level, i) || (e->flags & BATCH_FLICKER) ||
            (level->batch_mover && level->batch_mover[i] >= 0)) continue;
        int32_t base = -1;
        for (uint32_t j = 0; j < level->batch_count; j++) {
            const LevelBatch *b = &level->batches[j];
            if (b->flags != (e->flags & BATCH_TWO_SIDED) || b->lightmap < 0 || b->diffuse < 0 ||
                (level->batch_mover && level->batch_mover[j] >= 0) ||
                (level->batch_pair && level->batch_pair[j] >= 0) ||
                memcmp(level->batch_bounds + i, level->batch_bounds + j, sizeof(LevelBounds))) continue;
            if (base >= 0) { base = -1; break; }
            base = (int32_t)j;
        }
        if (base >= 0 && pair[base] < 0) {
            pair[i] = base;
            pair[base] = (int32_t)i;
        }
    }
}

int level_load(Level *level, const char *path, char *error, size_t error_size) {
    memset(level, 0, sizeof(*level));
    size_t size = 0;
    level->blob = file_read_all(path, &size);
    if (!level->blob) {
        snprintf(error, error_size, "cannot read %s", path);
        return -1;
    }
    level->blob_size = size;

    Cursor c = {level->blob, level->blob + size, 1};
    const void *magic = take(&c, 4);
    if (!magic || memcmp(magic, "MN9L", 4) != 0 || u32(&c) != 5) {
        snprintf(error, error_size, "%s is not a version 5 MN9 level; re-run tools/export_level.py", path);
        level_free(level);
        return -1;
    }
    level->texture_count = u32(&c);
    level->batch_count = u32(&c);
    level->vertex_count = u32(&c);
    level->index_count = u32(&c);
    level->spawn_count = u32(&c);
    if (level->spawn_count > 32) level->spawn_count = 32;
    f32s(&c, level->bounds_min, 3);
    f32s(&c, level->bounds_max, 3);
    for (uint32_t i = 0; i < level->spawn_count; i++) f32s(&c, level->spawns[i], 3);

    level->textures = calloc(level->texture_count ? level->texture_count : 1, sizeof(LevelTexture));
    for (uint32_t i = 0; c.ok && i < level->texture_count; i++) {
        const size_t n = level_read_texture(&level->textures[i], c.p, (size_t)(c.end - c.p));
        if (!n) c.ok = 0;
        else c.p += n;
    }
    level->batches = calloc(level->batch_count ? level->batch_count : 1, sizeof(LevelBatch));
    for (uint32_t i = 0; c.ok && i < level->batch_count; i++) {
        LevelBatch *b = &level->batches[i];
        b->diffuse = (int32_t)u32(&c);
        b->lightmap = (int32_t)u32(&c);
        b->first_vertex = u32(&c);
        b->vertex_count = u32(&c);
        b->first_index = u32(&c);
        b->index_count = u32(&c);
        b->flags = u32(&c);
        f32s(&c, b->center, 3);
        f32s(&c, &b->radius, 1);
        f32s(&c, b->tint, 3);
        if (b->diffuse >= (int32_t)level->texture_count) b->diffuse = -1;
        if (b->lightmap >= (int32_t)level->texture_count) b->lightmap = -1;
        if ((b->flags & BATCH_WWB_ICE) && (b->diffuse < 0 || (uint32_t)b->diffuse + 1 >= level->texture_count))
            b->flags &= ~BATCH_WWB_ICE;
        if (b->first_vertex + b->vertex_count > level->vertex_count ||
            b->first_index + b->index_count > level->index_count)
            c.ok = 0;
    }
    level->vertices = take(&c, (size_t)level->vertex_count * sizeof(LevelVertex));
    level->indices = take(&c, (size_t)level->index_count * 2);
    take(&c, (size_t)level->index_count * 2 % 4);
    f32s(&c, &level->plane_x, 1);
    level->segment_count = u32(&c);
    level->segments = take(&c, (size_t)level->segment_count * 16);
    if (level->segments) {
        level->bottom_z = 0.0f;
        for (uint32_t i = 0; i < level->segment_count; i++)
            level->bottom_z = fminf(level->bottom_z, fminf(level->segments[i][1], level->segments[i][3]) - 2000.0f);
    }
    level->ladder_count = u32(&c);
    level->ladders = take(&c, (size_t)level->ladder_count * 16);
    level->volume_count = u32(&c);
    level->volumes = take(&c, (size_t)level->volume_count * sizeof(LevelVolume));
    /* Only water stages (Water Works' reservoirs reach far below -6000) move the fall-out depth: other stages keep
       stray far-away collision (down to z -600000) that must not delay a pit death. */
    int water = 0;
    for (uint32_t i = 0; level->volumes && i < level->volume_count && !water; i++)
        water = level->volumes[i].type == VOLUME_WATER;
    if (!water) level->bottom_z = 0.0f;
    level->enemy_count = u32(&c);
    level->enemies = take(&c, (size_t)level->enemy_count * sizeof(LevelEnemy));
    /* Optional extensions: MN9P explicit platforms (older exports stay solid), MN9S runtime sun. */
    while (c.ok && c.p < c.end) {
        const void *tag = take(&c, 4);
        uint32_t fog_version;
        if (tag && !memcmp(tag, "MN9P", 4) && !level->platforms && u32(&c) == 1) {
            level->platform_count = u32(&c);
            if (level->platform_count > 4096) c.ok = 0;
            level->platforms = take(&c, (size_t)level->platform_count * 16);
            for (uint32_t i=0;c.ok && i<level->platform_count;i++) {
                const float *b = level->platforms[i];
                if (!(b[0] < b[2] && b[1] < b[3])) c.ok = 0;
            }
        } else if (tag && !memcmp(tag, "MN9S", 4) && !level->sun_vertices && u32(&c) == 1) {
            const uint32_t size = u32(&c);
            const uint8_t *start = c.p;
            const int whole = take(&c, size) != NULL;
            Cursor s = {start, whole ? start + size : start, whole};
            f32s(&s, level->sun_color, 3);
            f32s(&s, level->sun_decode, 3);
            level->shadow_count = u32(&s);
            level->sun_batch_count = u32(&s);
            if (level->shadow_count > 256 || level->sun_batch_count > level->batch_count) s.ok = 0;
            level->shadows = calloc(level->shadow_count ? level->shadow_count : 1, sizeof(LevelTexture));
            for (uint32_t i = 0; s.ok && level->shadows && i < level->shadow_count; i++) {
                const size_t n = level_read_texture(&level->shadows[i], s.p, (size_t)(s.end - s.p));
                if (!n || level->shadows[i].format != TEX_L8) s.ok = 0;
                else s.p += n;
            }
            level->batch_shadow = take(&s, (size_t)level->sun_batch_count * 4);
            for (uint32_t i = 0; s.ok && i < level->sun_batch_count; i++) {
                int32_t v;
                memcpy(&v, &level->batch_shadow[i], 4);
                if (v < SUN_UNSHADOWED || v >= (int32_t)level->shadow_count) s.ok = 0;
            }
            if (u32(&s) != level->vertex_count) s.ok = 0;
            level->sun_vertices = take(&s, (size_t)level->vertex_count * sizeof(LevelSunVertex));
            if (!s.ok || !level->shadows || s.p != s.end) c.ok = 0;
        } else if (tag && !memcmp(tag, "MN9F", 4) && !level->emitters) {
            const uint32_t version = u32(&c);
            const uint32_t size = u32(&c);
            const uint8_t *start = c.p;
            const int whole = take(&c, size) != NULL;
            Cursor s = {start, whole ? start + size : start, whole};
            level->emitter_count = u32(&s);
            level->emitters = take(&s, (size_t)level->emitter_count * sizeof(LevelEmitter));
            if (version == 2) level->emitter_rotation = take(&s, (size_t)level->emitter_count * 3 * sizeof(float));
            if (version != 1 && version != 2) c.ok = 0;
            if (!s.ok || s.p != s.end || level->emitter_count > 4096) c.ok = 0;
        } else if (tag && !memcmp(tag, "MN9T", 4) && !level->lights && u32(&c) == 1) {
            const uint32_t size = u32(&c);
            const uint8_t *start = c.p;
            const int whole = take(&c, size) != NULL;
            Cursor s = {start, whole ? start + size : start, whole};
            level->curve_count = u32(&s);
            level->curve_key_count = u32(&s);
            level->light_count = u32(&s);
            level->light_draw_count = u32(&s);
            level->light_index_count = u32(&s);
            if (level->curve_count > 256 || level->curve_key_count > 65536 || level->light_count > 4096 ||
                level->light_draw_count > 1u << 20 || level->light_index_count > 1u << 26) s.ok = 0;
            level->curves = take(&s, (size_t)level->curve_count * sizeof(LevelCurve));
            level->curve_keys = take(&s, (size_t)level->curve_key_count * 8);
            level->lights = take(&s, (size_t)level->light_count * sizeof(LevelLight));
            level->light_draws = take(&s, (size_t)level->light_draw_count * sizeof(LevelLightDraw));
            level->light_indices = take(&s, (size_t)level->light_index_count * 2);
            take(&s, (size_t)level->light_index_count * 2 % 4);
            for (uint32_t i = 0; s.ok && i < level->curve_count; i++) {
                const LevelCurve *k = &level->curves[i];
                if (!k->key_count || k->first_key > level->curve_key_count ||
                    k->key_count > level->curve_key_count - k->first_key) s.ok = 0;
            }
            for (uint32_t i = 0; s.ok && i < level->light_count; i++) {
                const LevelLight *l = &level->lights[i];
                if (l->curve >= (int32_t)level->curve_count || l->curve < -1 || !(l->radius > 0) ||
                    l->first_draw > level->light_draw_count || l->draw_count > level->light_draw_count - l->first_draw)
                    s.ok = 0;
            }
            for (uint32_t i = 0; s.ok && i < level->light_draw_count; i++) {
                const LevelLightDraw *d = &level->light_draws[i];
                if (d->batch >= level->batch_count || d->count % 3 || d->first > level->light_index_count ||
                    d->count > level->light_index_count - d->first) {
                    s.ok = 0;
                    break;
                }
                for (uint32_t k = 0; k < d->count; k++)
                    if (level->light_indices[d->first + k] >= level->batches[d->batch].vertex_count) s.ok = 0;
            }
            if (!s.ok || s.p != s.end) c.ok = 0;
        } else if (tag && !memcmp(tag, "MN9Y", 4) && !level->twins && u32(&c) == 1) {
            const uint32_t size = u32(&c);
            const uint8_t *start = c.p;
            const int whole = take(&c, size) != NULL;
            Cursor s = {start, whole ? start + size : start, whole};
            level->twin_count = u32(&s);
            if (level->twin_count > 1u << 20) s.ok = 0;
            level->twins = take(&s, (size_t)level->twin_count * sizeof(LevelTwin));
            for (uint32_t i = 0; s.ok && i < level->twin_count; i++) {
                const LevelTwin *t = &level->twins[i];
                if (t->batch >= level->batch_count || t->lightmap < 0 || t->lightmap >= (int32_t)level->texture_count ||
                    level->batches[t->batch].lightmap < 0)
                    s.ok = 0;
            }
            level->twin_base = malloc((level->twin_count ? level->twin_count : 1) * sizeof(LevelTwinBase));
            for (uint32_t i = 0; s.ok && level->twin_base && i < level->twin_count; i++) {
                const LevelBatch *b = &level->batches[level->twins[i].batch];
                level->twin_base[i].lightmap = b->lightmap;
                memcpy(level->twin_base[i].tint, b->tint, sizeof(b->tint));
            }
            if (!s.ok || s.p != s.end || !level->twin_base) c.ok = 0;
        } else if (tag && !memcmp(tag, "MN9M", 4) && !level->movers && u32(&c) == 1) {
            const uint32_t size = u32(&c);
            const uint8_t *start = c.p;
            const int whole = take(&c, size) != NULL;
            Cursor s = {start, whole ? start + size : start, whole};
            level->mover_count = u32(&s);
            if (level->mover_count > 256) s.ok = 0;
            level->movers = calloc(level->mover_count ? level->mover_count : 1, sizeof(LevelMover));
            uint32_t segments = 0;
            for (uint32_t i = 0; s.ok && level->movers && i < level->mover_count; i++) {
                LevelMover *m = &level->movers[i];
                const void *name = take(&s, 32);
                if (name) memcpy(m->name, name, 32);
                m->name[31] = 0;
                f32s(&s, m->location, 3);
                m->batch_count = u32(&s);
                m->segment_count = u32(&s);
                if (m->batch_count > level->batch_count || m->segment_count > 1u << 20) s.ok = 0;
                m->batches = take(&s, (size_t)m->batch_count * 4);
                m->segments = take(&s, (size_t)m->segment_count * 16);
                for (uint32_t k = 0; s.ok && k < m->batch_count; k++)
                    if (m->batches[k] >= level->batch_count) s.ok = 0;
                m->y_min = 1e30f;
                m->y_max = -1e30f;
                for (uint32_t k = 0; s.ok && k < m->segment_count; k++) {
                    m->y_min = fminf(m->y_min, fminf(m->segments[k][0], m->segments[k][2]));
                    m->y_max = fmaxf(m->y_max, fmaxf(m->segments[k][0], m->segments[k][2]));
                }
                m->bounded = s.ok;
                segments += m->segment_count;
            }
            level->mover_state = calloc(level->mover_count ? level->mover_count : 1, sizeof(LevelMoverState));
            level->mover_segments = malloc((segments ? segments : 1) * sizeof(*level->mover_segments));
            level->mover_spans = malloc((level->mover_count ? level->mover_count : 1) * sizeof(*level->mover_spans));
            level->batch_mover = malloc((level->batch_count ? level->batch_count : 1) * sizeof(int16_t));
            if (!s.ok || s.p != s.end || !level->movers || !level->mover_state || !level->mover_segments ||
                !level->mover_spans || !level->batch_mover)
                c.ok = 0;
        } else if (tag && !memcmp(tag, "MN9W", 4) && !level->light_volumes && u32(&c) == 1) {
            const uint32_t size = u32(&c);
            const uint8_t *start = c.p;
            const int whole = take(&c, size) != NULL;
            Cursor s = {start, whole ? start + size : start, whole};
            level->light_volume_count = u32(&s);
            if (level->light_volume_count > 64 || u32(&s) != level->batch_count) s.ok = 0;
            level->light_volumes = take(&s, (size_t)level->light_volume_count * sizeof(LevelLightVolume));
            level->batch_light_area = take(&s, level->batch_count);
            take(&s, (4 - level->batch_count % 4) % 4);
            for (uint32_t i = 0; s.ok && i < level->light_volume_count; i++)
                if (level->light_volumes[i].area >= LEVEL_LIGHT_AREAS) s.ok = 0;
            for (uint32_t i = 0; s.ok && i < level->batch_count; i++) {
                const int a = level->batch_light_area[i];
                if (a >= LEVEL_LIGHT_AREAS || (a >= 0 && (level->batches[i].lightmap < 0 ||
                                                          (uint32_t)level->batches[i].lightmap + 1 >= level->texture_count)))
                    s.ok = 0;
            }
            if (!s.ok || s.p != s.end) c.ok = 0;
        } else if (tag && !memcmp(tag, "MN9H", 4) && !level->has_fog && (fog_version = u32(&c)) >= 1 && fog_version <= 3) {
            level->fog_rays = fog_version >= 2;
            const uint32_t size = u32(&c);
            if (size != sizeof(LevelFog) + (fog_version == 3 ? 4u : 0u)) c.ok = 0;
            const void *fog = take(&c, sizeof(LevelFog));
            if (fog) memcpy(&level->fog, fog, sizeof(LevelFog));
            level->fog_clear_distance = fog_version == 2 ? 23000.0f : 0.0f;
            const void *clear = fog_version == 3 ? take(&c, 4) : NULL;
            if (clear) memcpy(&level->fog_clear_distance, clear, 4);
            level->has_fog = fog && level->fog.density >= 0 && level->fog.max_opacity > 0;
        } else if (tag && !memcmp(tag, "MN9O", 4) && !level->one_sided && u32(&c) == 1) {
            level->one_sided = 1;
        } else if (tag && !memcmp(tag, "MN9G", 4) && !level->wire_floor_segments && u32(&c) == 1) {
            const uint32_t count = u32(&c);
            if (!count || count > level->segment_count || count > (size_t)(c.end - c.p) / 4) c.ok = 0;
            level->wire_floor_segments = take(&c, (size_t)count * 4);
            level->wire_floor_count = count;
            for (uint32_t i = 0; c.ok && i < count; i++) {
                const uint32_t index = level->wire_floor_segments[i];
                if (index >= level->segment_count || (i && index <= level->wire_floor_segments[i - 1])) c.ok = 0;
            }
        } else if (tag && !memcmp(tag, "MN9B", 4) && !level->has_colo_battle_barrier && u32(&c) == 1) {
            const float *bounds = take(&c, sizeof(level->colo_battle_barrier));
            if (!bounds || !(bounds[0] < bounds[2] && bounds[1] < bounds[3])) c.ok = 0;
            else {
                memcpy(level->colo_battle_barrier, bounds, sizeof(level->colo_battle_barrier));
                level->has_colo_battle_barrier = 1;
            }
        } else if (tag && !memcmp(tag, "MN9Q", 4) && !level->glow_slot && u32(&c) == 1) {
            const uint32_t size = u32(&c);
            const uint8_t *start = c.p;
            const int whole = take(&c, size) != NULL;
            Cursor s = {start, whole ? start + size : start, whole};
            const uint32_t base_count = u32(&s), overlay_count = u32(&s);
            if (base_count > level->batch_count || overlay_count > level->batch_count) s.ok = 0;
            const LevelGlowBase *bases = take(&s, (size_t)base_count * sizeof(*bases));
            const uint32_t *overlays = take(&s, (size_t)overlay_count * sizeof(*overlays));
            level->glow_slot = malloc(level->batch_count * sizeof(*level->glow_slot));
            level->glow_merged = calloc(level->batch_count, sizeof(*level->glow_merged));
            level->glow_count = calloc(level->batch_count, sizeof(*level->glow_count));
            if (!s.ok || s.p != s.end || !level->glow_slot || !level->glow_merged || !level->glow_count) {
                c.ok = 0;
                break;
            }
            memset(level->glow_slot, 0xFF, level->batch_count * sizeof(*level->glow_slot));
            for (uint32_t i = 0; c.ok && i < overlay_count; i++) {
                if (overlays[i] >= level->batch_count) c.ok = 0;
                else level->glow_merged[overlays[i]] = 1;
            }
            for (uint32_t i = 0; c.ok && i < base_count; i++) {
                const LevelGlowBase *g = &bases[i];
                uint64_t indices = 0;
                for (int m = 0; m < 1 << LEVEL_GLOW_SLOTS; m++) {
                    indices += g->count[m];
                    if (g->count[m] % 3) c.ok = 0;
                }
                if (g->batch >= level->batch_count || indices != level->batches[g->batch].index_count || g->slot[0] < 0)
                    c.ok = 0;
                for (int k = 0; k < LEVEL_GLOW_SLOTS; k++)
                    if (g->slot[k] < -1 || g->slot[k] >= (int32_t)level->batch_count ||
                        (g->slot[k] >= 0 && !level->glow_merged[g->slot[k]])) c.ok = 0;
                if (!c.ok) break;
                memcpy(level->glow_slot[g->batch], g->slot, sizeof(g->slot));
                memcpy(level->glow_count[g->batch], g->count, sizeof(g->count));
            }
        } else if (tag && !memcmp(tag, "MN9R", 4)) {
            /* Optional EOF trailer: a truncated or unsupported capture never prevents loading the level. */
            if (c.end - c.p == 28 && u32(&c) == 1) {
                const uint32_t z = u32(&c);
                const uint32_t w = u32(&c), h = u32(&c), normal = u32(&c), mask = u32(&c), reserved = u32(&c);
                /* Compare the IEEE-754 magnitude bits: |z| < 1e6, even under -ffast-math. */
                if ((z & 0x7fffffffu) < 0x49742400u && w == 512 && h == 512 && !reserved &&
                    normal < level->texture_count && mask < level->texture_count && normal != mask) {
                    memcpy(&level->ray_reflection.z, &z, sizeof(z));
                    level->ray_reflection.width = w;
                    level->ray_reflection.height = h;
                    level->ray_reflection.normal = (int32_t)normal;
                    level->ray_reflection.mask = (int32_t)mask;
                }
            }
            c.p = c.end;
        } else {
            c.ok = 0;
        }
    }
    if (!c.ok || !level->textures || !level->batches) {
        snprintf(error, error_size, "%s is truncated or corrupt", path);
        level_free(level);
        return -1;
    }
    if (level_pack_tail(level) != 0) {
        snprintf(error, error_size, "out of memory for %s", path);
        level_free(level);
        return -1;
    }
    level->batch_pair = malloc((level->batch_count ? level->batch_count : 1) * sizeof(int32_t));
    level_classify_overlays(level);
    level->batch_bounds = calloc(level->batch_count, sizeof(*level->batch_bounds));
    for (uint32_t batch = 0; level->batch_bounds && batch < level->batch_count; batch++) {
        const LevelBatch *draw = &level->batches[batch];
        if (!draw->vertex_count) continue;
        LevelBounds *bounds = &level->batch_bounds[batch];
        memcpy(bounds->min, level->vertices[draw->first_vertex].pos, sizeof(bounds->min));
        memcpy(bounds->max, bounds->min, sizeof(bounds->max));
        for (uint32_t vertex = draw->first_vertex; vertex < draw->first_vertex + draw->vertex_count; vertex++)
            for (int axis = 0; axis < 3; axis++) {
                const float position = level->vertices[vertex].pos[axis];
                bounds->min[axis] = fminf(bounds->min[axis], position);
                bounds->max[axis] = fmaxf(bounds->max[axis], position);
            }
    }
    if (level->movers) {
        /* Emissive copies (tools/export_static_emissive.js) share their base batch's indices. */
        for (uint32_t i = 0; i < level->batch_count; i++) level->batch_mover[i] = -1;
        for (uint32_t m = 0; m < level->mover_count; m++)
            for (uint32_t k = 0; k < level->movers[m].batch_count; k++) {
                const LevelBatch *b = &level->batches[level->movers[m].batches[k]];
                for (uint32_t i = 0; i < level->batch_count; i++)
                    if (level->batches[i].first_index == b->first_index && level->batches[i].index_count == b->index_count)
                        level->batch_mover[i] = (int16_t)m;
            }
        level_movers_update(level);
    }
    level_pair_colo_walls(level);
    level_build_clusters(level);
    level_measure_light(level);
    if (level->platform_count && level->segment_count) {
        level->segment_through = malloc(level->segment_count);
        for (uint32_t i = 0; level->segment_through && i < level->segment_count; i++)
            level->segment_through[i] = (uint8_t)level_segment_in_platform(level, level->segments[i]);
    }
    return 0;
}

int level_segment_in_platform(const Level *level, const float s[4]) {
    const float y0 = fminf(s[0], s[2]), y1 = fmaxf(s[0], s[2]), z0 = fminf(s[1], s[3]), z1 = fmaxf(s[1], s[3]);
    for (uint32_t board = 0; board < level->platform_count; board++) {
        const float *b = level->platforms[board];
        if (y0 >= b[0] - 0.5f && y1 <= b[2] + 0.5f && z0 >= b[1] - 0.5f && z1 <= b[3] + 0.5f) return 1;
    }
    return 0;
}

int level_wire_floor_at(const Level *level, float y, float floor_z) {
    for (uint32_t i = 0; i < level->wire_floor_count; i++) {
        const uint32_t index = level->wire_floor_segments[i];
        const float *s = level->segments[index];
        const float dy = s[2] - s[0];
        if (floor_z != s[1] || floor_z != s[3] || fabsf(dy) < 1e-3f || (level->one_sided && dy > 0) ||
            y < fminf(s[0], s[2]) || y > fmaxf(s[0], s[2])) continue;
        /* Match down_test's strict tie order. Some upper grates are exactly coplanar with earlier static floors;
           those floors win. Don't round Z: the lower grates sit a few ULP above their non-wire backing. */
        for (uint32_t j = 0; j < index; j++) {
            const float *t = level->segments[j];
            const float d = t[2] - t[0];
            if (fabsf(d) < 1e-3f || (level->one_sided && d > 0) ||
                y < fminf(t[0], t[2]) || y > fmaxf(t[0], t[2])) continue;
            const float slope = (t[3] - t[1]) / d;
            if (fabsf(slope) <= 1.5f && t[1] + (y - t[0]) * slope == floor_z) return 0;
        }
        return 1;
    }
    return 0;
}

float level_fog_amount(const Level *level, const float eye[3]) {
    if (!level->has_fog) return 0.0f;
    const LevelFog *f = &level->fog;
    /* The side view mostly sees the back walls, about this far behind the gameplay plane (Power Plant rooms). */
    const float backdrop = 640.0f;
    const float distance = fmaxf(fabsf(eye[0] - level->plane_x) + backdrop - f->start_distance, 0.0f);
    const float integral = f->density * 0.001f * exp2f(-f->falloff * 0.001f * (eye[2] - f->height)) * distance;
    return fminf(1.0f - exp2f(-integral), f->max_opacity);
}

static float fog_ray_origin(const LevelFog *f, float eye_z) {
    return f->density * 0.001f * exp2f(-f->falloff * 0.001f * (eye_z - f->height));
}

static float fog_render_color(float linear) {
    return powf(linear, 1.0f / 1.1f);
}

/* ExponentialHeightFog pixel shader (GlobalShaderCache): 2^-(origin * (1 - 2^-(falloff dz)) / (falloff dz) *
   (length - start)), origin = density * 2^(-falloff (eye.z - height)), |dz| >= .01. Batches nearer than the level's
   clear distance stay clear (Mine start: none up to 22000 away, then the full integral from 24500; the Oil Platform
   fogs its gameplay plane 2400 away by exactly the integral). */
static float fog_ray_amount(const LevelFog *f, float clear, const float eye[3], const float point[3]) {
    const float d[3] = {point[0] - eye[0], point[1] - eye[1], point[2] - eye[2]};
    const float distance = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const float length = distance - f->start_distance;
    if (distance < clear || length <= 0) return 0.0f;
    const float falloff = f->falloff * 0.001f;
    const float dz = fabsf(d[2]) < 0.01f ? 0.01f : d[2];
    const float shape = fabsf(falloff * dz) < 1e-4f ? 1.0f : (1.0f - exp2f(-falloff * dz)) / (falloff * dz);
    const float origin = fog_ray_origin(f, eye[2]);
    return fminf(1.0f - exp2f(-origin * shape * length), f->max_opacity);
}

void level_fog_uniform(const Level *level, const float eye[3], int batch, float out[4]) {
    float amount = 0.0f;
    if (level->has_fog && level->fog_rays && batch >= 0) {
        /* Its nearest bounds point: large terrain pieces reach from the near cliffs into the haze. */
        const LevelBounds *b = &level->batch_bounds[batch];
        float point[3];
        for (int k = 0; k < 3; k++) point[k] = fminf(fmaxf(eye[k], b->min[k]), b->max[k]);
        amount = fog_ray_amount(&level->fog, level->fog_clear_distance, eye, point);
    } else if (!level->fog_rays) {
        amount = level_fog_amount(level, eye);
    }
    for (int k = 0; k < 3; k++) out[k] = fog_render_color(level->fog.color[k]) * amount;
    out[3] = 1.0f - amount;
}

void level_fog_ray_params(const Level *level, const float eye[3], float ray[4], float fog[4]) {
    const LevelFog *f = &level->fog;
    ray[0] = fog_ray_origin(f, eye[2]);
    ray[1] = f->falloff * 0.001f;
    ray[2] = f->start_distance;
    ray[3] = level->fog_clear_distance;
    for (int k = 0; k < 3; k++) fog[k] = fog_render_color(f->color[k]);
    fog[3] = f->max_opacity;
}

int level_mover_light(const Level *level, uint32_t batch, float tint[3]) {
    const LevelBatch *b = &level->batches[batch];
    const int mover = level->batch_mover ? level->batch_mover[batch] : -1;
    if (mover < 0 || !(b->flags & BATCH_EMISSIVE_OVERLAY) || b->tint[0] != 0 || b->tint[1] != 0 || b->tint[2] != 0) return 0;
    const float light = level->mover_state[mover].light;
    tint[0] = tint[1] = tint[2] = light > 0 ? powf(light, 1.0f / 2.2f) : 0;
    return 1;
}

int level_colo_dome_passed(const LevelBatch *dome, float camera_y) {
    return camera_y > dome->center[1] + dome->radius * 0.25f;  /* Y 10550: last seen near 900, in the way from 18900 */
}

int level_colo_backdrop_fog(const Level *level, uint32_t batch) {
    if (!level->has_colo_battle_barrier || !level->has_fog || !level->fog_rays || !level->batch_bounds ||
        batch >= level->batch_count || (level->batch_mover && level->batch_mover[batch] >= 0) ||
        (level->batch_pair && level->batch_pair[batch] >= 0))
        return 0;
    const LevelBatch *b = &level->batches[batch];
    if (b->lightmap < 0 || (b->flags & ~BATCH_TWO_SIDED)) return 0;
    /* Map15_COLO12's Colo_Farbg01 spans X=-2048..5640 in both placements. Identify it by the
       depth span and overlap with the MN9B arena, not texture/batch IDs that can change on export. */
    const LevelBounds *box = &level->batch_bounds[batch];
    const float *arena = level->colo_battle_barrier;
    return box->min[0] < level->plane_x && box->max[0] > level->plane_x + 5000.0f &&
           box->min[1] < arena[2] && box->max[1] > arena[0] && box->min[2] < arena[3] && box->max[2] > arena[1];
}

float level_colo_arena_glow_scale(const Level *level, uint32_t batch, const float eye[3]) {
    if (!colo_arena_glow(level, batch)) return 1.0f;
    const LevelBatch *b = &level->batches[batch];
    /* The opaque pass already carries fog color. Fade the display-space additive contribution
       directly by visibility; gamma-encoding this blend weight makes the arena glow too bright. */
    return 1.0f - fog_ray_amount(&level->fog, level->fog_clear_distance, eye, b->center);
}

int level_gm47_highlight(const Level *level, const LevelBatch *batch, float specular[3]) {
    if (batch->flags != BATCH_GM47_HIGHLIGHT || batch->diffuse < 0 ||
        (uint32_t)batch->diffuse + 3 >= level->texture_count) return 0;
    const LevelTexture *metadata = &level->textures[batch->diffuse + 3];
    if (metadata->format != TEX_RGBA8 || metadata->width != 4 || metadata->height != 1 ||
        metadata->mips != 1 || metadata->size != 16 || !metadata->data || memcmp(metadata->data, "GM47", 4)) return 0;
    for (int i = 0; i < 3; i++) {
        memcpy(&specular[i], metadata->data + 4 + 4 * i, sizeof(float));
        if (!isfinite(specular[i]) || specular[i] < 0 || specular[i] > 1) return 0;
    }
    return 1;
}

int level_mover_find(const Level *level, const char *name) {
    for (uint32_t i = 0; i < level->mover_count; i++)
        if (!strncmp(level->movers[i].name, name, sizeof(level->movers[i].name))) return (int)i;
    return -1;
}


void level_wwb_ice(Level *level, int thawed) {
    thawed = thawed != 0;
    if (level->wwb_ice_thawed == thawed) return;
    for (uint32_t i = 0; i < level->batch_count; i++) {
        LevelBatch *b = &level->batches[i];
        if (!(b->flags & BATCH_WWB_ICE) || b->diffuse < 0) continue;
        const int32_t frozen = b->diffuse - level->wwb_ice_thawed;
        if (frozen >= 0 && (uint32_t)frozen + 1 < level->texture_count)
            b->diffuse = frozen + thawed;
    }
    level->wwb_ice_thawed = thawed;
}

void level_movers_update(Level *level) {
    uint32_t n = 0, spans = 0;
    for (uint32_t m = 0; m < level->mover_count; m++) {
        const LevelMoverState *s = &level->mover_state[m];
        if (s->destroyed || !level->movers[m].segment_count) continue;
        float y0 = 1e30f, y1 = -1e30f;
        const uint32_t first = n;
        for (uint32_t k = 0; k < level->movers[m].segment_count; k++, n++) {
            const float *src = level->movers[m].segments[k];
            float *dst = level->mover_segments[n];
            dst[0] = src[0] + s->offset[1];
            dst[1] = src[1] + s->offset[2];
            dst[2] = src[2] + s->offset[1];
            dst[3] = src[3] + s->offset[2];
            y0 = fminf(y0, fminf(dst[0], dst[2]));
            y1 = fmaxf(y1, fmaxf(dst[0], dst[2]));
        }
        if (level->mover_spans) level->mover_spans[spans++] = (LevelMoverSpan){m, first, n - first, y0, y1};
    }
    level->mover_segment_count = n;
    level->mover_span_count = spans;
}

int level_batch_hidden(const Level *level, uint32_t batch, int *moved) {
    if (moved) *moved = -1;
    if (!level->batch_mover || level->batch_mover[batch] < 0) return 0;
    const int m = level->batch_mover[batch];
    const LevelMoverState *s = &level->mover_state[m];
    if (moved && (s->offset[0] != 0.0f || s->offset[1] != 0.0f || s->offset[2] != 0.0f || s->roll != 0.0f ||
                  s->pitch != 0.0f || s->use_rotation))
        *moved = m;
    return s->hidden || s->destroyed;
}

/* Row vectors: v' = (v - L) * R + L + offset. */
static void mover_transform(const Level *level, int mover, float rot[9], float t[3]) {
    const LevelMoverState *s = &level->mover_state[mover];
    const float *l = level->movers[mover].location;
    if (s->use_rotation) memcpy(rot, s->rotation, sizeof(s->rotation));
    else {
        const float cr = cosf(s->roll), sr = sinf(s->roll), cp = cosf(s->pitch), sp = sinf(s->pitch);
        const float r[9] = {cp, 0, sp, sr * sp, cr, -sr * cp, -cr * sp, sr, cr * cp};
        memcpy(rot, r, sizeof(r));
    }
    for (int k = 0; k < 3; k++) t[k] = l[k] + s->offset[k] - (l[0] * rot[k] + l[1] * rot[3 + k] + l[2] * rot[6 + k]);
}

void level_mover_point(const Level *level, int mover, const float in[3], float out[3]) {
    float r[9], t[3];
    mover_transform(level, mover, r, t);
    for (int k = 0; k < 3; k++) out[k] = in[0] * r[k] + in[1] * r[3 + k] + in[2] * r[6 + k] + t[k];
}

void level_mover_inverse_point(const Level *level, int mover, const float in[3], float out[3]) {
    float r[9], t[3], v[3];
    mover_transform(level, mover, r, t);
    for (int k = 0; k < 3; k++) v[k] = in[k] - t[k];
    for (int k = 0; k < 3; k++) out[k] = v[0] * r[k * 3] + v[1] * r[k * 3 + 1] + v[2] * r[k * 3 + 2];
}

void level_mover_view(const Level *level, int mover, const float view[16], float out[16]) {
    float r[9], t[3];
    mover_transform(level, mover, r, t);
    const float model[16] = {r[0], r[1], r[2], 0, r[3], r[4], r[5], 0, r[6], r[7], r[8], 0, t[0], t[1], t[2], 1};
    for (int row = 0; row < 4; row++)
        for (int k = 0; k < 4; k++)
            out[row * 4 + k] = model[row * 4] * view[k] + model[row * 4 + 1] * view[4 + k] +
                               model[row * 4 + 2] * view[8 + k] + model[row * 4 + 3] * view[12 + k];
}

size_t level_read_texture(LevelTexture *t, const uint8_t *p, size_t avail) {
    Cursor c = {p, p + avail, 1};
    t->format = u32(&c);
    t->width = u16(&c);
    t->height = u16(&c);
    t->mips = u16(&c);
    t->flags = u16(&c);
    t->size = u32(&c);
    t->data = take(&c, t->size);
    take(&c, (4 - t->size % 4) % 4);
    if (t->mips < 1) t->mips = 1;
    size_t need = 0;
    for (uint32_t m = 0; m < t->mips; m++) need += level_mip_size(t->format, t->width >> m, t->height >> m);
    return c.ok && need <= t->size ? (size_t)(c.p - p) : 0;
}

size_t level_mip_size(uint32_t format, uint32_t width, uint32_t height) {
    if (!width) width = 1;
    if (!height) height = 1;
    switch (format) {
    case TEX_DXT1: return (size_t)((width + 3) / 4) * ((height + 3) / 4) * 8;
    case TEX_DXT5: return (size_t)((width + 3) / 4) * ((height + 3) / 4) * 16;
    case TEX_RGB565: return (size_t)width * height * 2;
    case TEX_L8: return (size_t)width * height;
    default: return (size_t)width * height * 4;
    }
}

void level_free(Level *level) {
    free(level->batch_light);
    free(level->move_floors);
    free(level->textures);
    free(level->shadows);
    free(level->batches);
    free(level->batch_bounds);
    free(level->movers);
    free(level->mover_state);
    free(level->mover_segments);
    free(level->mover_spans);
    free(level->batch_mover);
    free(level->colo_wall_pair);
    free(level->glow_slot);
    free(level->glow_merged);
    free(level->glow_count);
    free(level->batch_pair);
    free(level->twin_base);
    free(level->clusters);
    free(level->cluster_batches);
    free(level->cluster_bits);
    free(level->cluster_inside);
    free(level->segment_through);
    free(level->tail);
    free(level->blob);
    memset(level, 0, sizeof(*level));
}
