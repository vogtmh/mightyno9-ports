#include "particles.h"
#include "bs13_shot.h"

#include "file_io.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(FxXelInstance) == 80 && offsetof(FxXelInstance, row[0]) == 0 &&
               offsetof(FxXelInstance, row[1]) == 16 && offsetof(FxXelInstance, row[2]) == 32 &&
               offsetof(FxXelInstance, eye) == 48 && offsetof(FxXelInstance, rim) == 64 &&
               offsetof(FxXelInstance, color) == 72 && offsetof(FxXelInstance, color2) == 76,
               "Xel instance stream layout");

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

static uint32_t u32(Cursor *c) {
    uint32_t v = 0;
    const void *p = take(c, 4);
    if (p) memcpy(&v, p, 4);
    return v;
}

/* Cube centres for meshes made only of whole, equal, grid-aligned cubes (12 triangles each). The debris cubes are a
   few pixels wide, so a square per cube looks the same at a sixth of the vertices. */
static void mesh_specks(FxMesh *m) {
    if (m->index_count < 600 || m->index_count % 36) return;
    const float *v = m->vertices;
    float lo[3] = {1e30f, 1e30f, 1e30f}, edge = 1e30f;
    for (uint32_t i = 0; i < m->vertex_count; i++)
        for (int k = 0; k < 3; k++) lo[k] = fminf(lo[k], v[i * 5 + k]);
    for (uint32_t t = 0; t < m->index_count; t += 3)
        for (int a = 0; a < 3; a++)
            for (int k = 0; k < 3; k++) {
                const float d = fabsf(v[m->indices[t + a] * 5 + k] - v[m->indices[t + (a + 1) % 3] * 5 + k]);
                if (d > 1e-3f) edge = fminf(edge, d);
            }
    if (!(edge < 1e29f)) return;
    for (uint32_t i = 0; i < m->vertex_count; i++)
        for (int k = 0; k < 3; k++) {
            const float g = (v[i * 5 + k] - lo[k]) / edge;
            if (fabsf(g - roundf(g)) > 1e-3f) return;
        }
    const uint32_t cap = m->index_count / 36;
    float (*cells)[3] = malloc(cap * sizeof(*cells));
    uint32_t *hits = malloc(cap * sizeof(*hits));
    for (int flip = 0; cells && hits && flip < 2; flip++) {
        uint32_t count = 0;
        int ok = 1;
        for (uint32_t t = 0; ok && t < m->index_count; t += 3) {
            const float *a = v + m->indices[t] * 5, *b = v + m->indices[t + 1] * 5, *c = v + m->indices[t + 2] * 5;
            const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            int axis = 0;
            for (int k = 1; k < 3; k++) if (fabsf(n[k]) > fabsf(n[axis])) axis = k;
            for (int k = 0; k < 3; k++) if (k != axis && fabsf(n[k]) > 1e-3f * fabsf(n[axis])) ok = 0;
            float centre[3];
            for (int k = 0; k < 3; k++) {
                const float mid = (a[k] + b[k] + c[k]) / 3.0f;
                centre[k] = k == axis ? mid - ((n[k] > 0) != flip ? 0.5f : -0.5f) * edge
                                      : lo[k] + (floorf((mid - lo[k]) / edge) + 0.5f) * edge;
            }
            uint32_t cell = 0;
            while (cell < count && (fabsf(cells[cell][0] - centre[0]) > 1e-3f * edge ||
                                    fabsf(cells[cell][1] - centre[1]) > 1e-3f * edge ||
                                    fabsf(cells[cell][2] - centre[2]) > 1e-3f * edge))
                cell++;
            if (cell == count) {
                if (count == cap) { ok = 0; break; }
                memcpy(cells[count], centre, sizeof(centre));
                hits[count++] = 0;
            }
            hits[cell]++;
        }
        for (uint32_t cell = 0; ok && cell < count; cell++) ok = hits[cell] == 12;
        if (ok && count == cap) {
            m->specks = cells;
            m->speck_count = count;
            m->speck_half = edge * 0.5f;
            free(hits);
            return;
        }
    }
    free(cells);
    free(hits);
}

/* For each index, the first index naming the same vertex (fx_build copies that vertex instead of transforming it
   again); NULL when no vertex repeats. */
static uint16_t *index_reuse(const uint16_t *indices, uint32_t count, uint32_t vertex_count) {
    if (count <= vertex_count || count > UINT16_MAX) return NULL;
    uint16_t *first = malloc((size_t)vertex_count * sizeof(*first));
    uint16_t *reuse = malloc((size_t)count * sizeof(*reuse));
    if (first && reuse) {
        memset(first, 0xff, (size_t)vertex_count * sizeof(*first));
        for (uint32_t index = 0; index < count; index++) {
            const uint16_t vertex = indices[index];
            if (first[vertex] == UINT16_MAX) first[vertex] = (uint16_t)index;
            reuse[index] = first[vertex];
        }
    } else {
        free(reuse);
        reuse = NULL;
    }
    free(first);
    return reuse;
}

/* Vertex of a sphere ring at the given longitude; the seam longitude has two (u 0.93 and 0.08), so pick the one whose
   u is nearest the neighbouring column's. */
static int ring_vertex(const FxMesh *m, float y, float angle, float near_u) {
    int best = -1;
    for (uint32_t i = 0; i < m->vertex_count; i++) {
        const float *p = m->vertices + i * 5;
        if (fabsf(p[1] - y) > 1e-4f) continue;
        float d = fabsf(atan2f(p[2], p[0]) - angle);
        if (d > 3.14159265f) d = 6.28318531f - d;
        if (d > 1e-3f) continue;
        if (best < 0 || fabsf(p[3] - near_u) < fabsf(m->vertices[best * 5 + 3] - near_u)) best = (int)i;
    }
    return best;
}

/* Smooth latitude-longitude spheres (eff sphere: 12 meridians, 7 rings) stretched into jet streaks ~10 units wide
   (Gm15 and Gm01 verniers: 8064 and 32256 vertices per airship) also get a list over every other meridian and the
   rings nearest 0 and +-45 degrees, reusing their vertices and uvs: 36 instead of 168 triangles. */
static void mesh_sphere_lod(FxMesh *m) {
    if (m->index_count < 300 || m->index_count > 3000) return;
    const float *v = m->vertices;
    float r = 0;
    for (uint32_t i = 0; i < m->vertex_count; i++) {
        const float *p = v + i * 5;
        r = fmaxf(r, sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]));
    }
    for (uint32_t i = 0; i < m->vertex_count; i++) {
        const float *p = v + i * 5;
        if (fabsf(sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]) - r) > 0.01f * r) return;
    }
    const float target[3] = {-0.7071f * r, 0.0f, 0.7071f * r};
    float ring[3];
    int count[3] = {0, 0, 0}, poles[2] = {0, 0};
    for (int k = 0; k < 3; k++) {
        ring[k] = 1e30f;
        for (uint32_t i = 0; i < m->vertex_count; i++) {
            const float y = v[i * 5 + 1];
            if (fabsf(y) < 0.99f * r && fabsf(y - target[k]) < fabsf(ring[k] - target[k])) ring[k] = y;
        }
    }
    if (!(ring[0] < -0.5f * r && fabsf(ring[1]) < 0.1f * r && ring[2] > 0.5f * r)) return;
    for (uint32_t i = 0; i < m->vertex_count; i++) {
        const float y = v[i * 5 + 1];
        for (int k = 0; k < 3; k++) count[k] += fabsf(y - ring[k]) <= 1e-4f;
        if (fabsf(y) >= 0.99f * r) poles[y > 0]++;
    }
    /* Each ring: n longitudes plus the duplicated seam. */
    const int n = count[1] - 1, half = n / 2;
    if (n < 8 || n > 32 || n % 2 || count[0] != n + 1 || count[2] != n + 1 || !poles[0] || !poles[1]) return;
    float angles[33];
    int a = 0, seam = -1;
    for (uint32_t i = 0; i < m->vertex_count; i++) {
        const float *p = v + i * 5;
        if (fabsf(p[1] - ring[1]) > 1e-4f) continue;
        const float angle = atan2f(p[2], p[0]);
        int j = 0;
        while (j < a && fabsf(angles[j] - angle) > 1e-3f) j++;
        if (j < a) seam = j;
        else angles[a++] = angle;
    }
    if (a != n || seam < 0) return;
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && angles[j - 1] > angles[j]; j--) {
            const float t = angles[j];
            angles[j] = angles[j - 1];
            angles[j - 1] = t;
        }
    const float seam_angle = angles[seam];
    for (seam = 0; fabsf(angles[seam] - seam_angle) > 1e-3f; seam++) {}
    int col[3][17];
    for (int k = 0; k < 3; k++) {
        for (int c = 1; c < half; c++)
            if ((col[k][c] = ring_vertex(m, ring[k], angles[(seam + 2 * c) % n], 0.0f)) < 0) return;
        col[k][0] = ring_vertex(m, ring[k], seam_angle, v[col[k][1] * 5 + 3]);
        col[k][half] = ring_vertex(m, ring[k], seam_angle, v[col[k][half - 1] * 5 + 3]);
        if (col[k][0] < 0 || col[k][0] == col[k][half]) return;
    }
    const float *f0 = v + m->indices[0] * 5, *f1 = v + m->indices[1] * 5, *f2 = v + m->indices[2] * 5;
    const float e1[3] = {f1[0] - f0[0], f1[1] - f0[1], f1[2] - f0[2]}, e2[3] = {f2[0] - f0[0], f2[1] - f0[1], f2[2] - f0[2]};
    const int outward = (e1[1] * e2[2] - e1[2] * e2[1]) * (f0[0] + f1[0] + f2[0]) +
                        (e1[2] * e2[0] - e1[0] * e2[2]) * (f0[1] + f1[1] + f2[1]) +
                        (e1[0] * e2[1] - e1[1] * e2[0]) * (f0[2] + f1[2] + f2[2]) > 0;
    uint16_t *lod = malloc((size_t)half * 18 * sizeof(*lod));
    if (!lod) return;
    uint32_t out = 0;
    for (int c = 0; c < half; c++) {
        int tris[6][3];
        for (int pole = 0; pole < 2; pole++) {
            const int k = pole ? 2 : 0, ra = col[k][c], rb = col[k][c + 1];
            const float mid_u = (v[ra * 5 + 3] + v[rb * 5 + 3]) * 0.5f;
            int best = -1;
            for (uint32_t i = 0; i < m->vertex_count; i++)
                if (fabsf(v[i * 5 + 1]) >= 0.99f * r && (v[i * 5 + 1] > 0) == pole &&
                    (best < 0 || fabsf(v[i * 5 + 3] - mid_u) < fabsf(v[best * 5 + 3] - mid_u)))
                    best = (int)i;
            tris[pole * 5][0] = best;
            tris[pole * 5][1] = ra;
            tris[pole * 5][2] = rb;
        }
        for (int k = 0; k < 2; k++) {
            const int t[4] = {col[k][c], col[k][c + 1], col[k + 1][c + 1], col[k + 1][c]};
            const int quad[2][3] = {{t[0], t[1], t[2]}, {t[0], t[2], t[3]}};
            memcpy(tris[1 + k * 2], quad, sizeof(quad));
        }
        for (int t = 0; t < 6; t++) {
            const float *p0 = v + tris[t][0] * 5, *p1 = v + tris[t][1] * 5, *p2 = v + tris[t][2] * 5;
            const float d1[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
            const float d2[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
            const int out_face = (d1[1] * d2[2] - d1[2] * d2[1]) * (p0[0] + p1[0] + p2[0]) +
                                 (d1[2] * d2[0] - d1[0] * d2[2]) * (p0[1] + p1[1] + p2[1]) +
                                 (d1[0] * d2[1] - d1[1] * d2[0]) * (p0[2] + p1[2] + p2[2]) > 0;
            lod[out++] = (uint16_t)tris[t][0];
            lod[out++] = (uint16_t)tris[t][out_face == outward ? 1 : 2];
            lod[out++] = (uint16_t)tris[t][out_face == outward ? 2 : 1];
        }
    }
    m->lod = lod;
    m->lod_count = out;
    m->radius = r;
}

/* Exported mips came from PIL's RGBA resize, which treats the (already premultiplied) colour as straight alpha and
   divides it by the averaged alpha: small mips glowed white, so tiny particles showed as bright pixels. Each level is
   rebuilt as the plain 2x2 average of the one above, which is right for premultiplied and raw channel data alike. */
void fx_rebuild_mips(LevelTexture *t) {
    if (t->format != TEX_RGBA8) return;
    uint8_t *level = (uint8_t *)t->data;
    uint32_t w = t->width, h = t->height;
    for (uint32_t m = 1; m < t->mips; m++) {
        const uint32_t nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
        uint8_t *next = level + (size_t)w * h * 4;
        for (uint32_t y = 0; y < nh; y++)
            for (uint32_t x = 0; x < nw; x++) {
                const uint32_t x0 = x * 2 < w ? x * 2 : w - 1, x1 = x * 2 + 1 < w ? x * 2 + 1 : w - 1;
                const uint32_t y0 = y * 2 < h ? y * 2 : h - 1, y1 = y * 2 + 1 < h ? y * 2 + 1 : h - 1;
                for (int k = 0; k < 4; k++)
                    next[((size_t)y * nw + x) * 4 + k] =
                        (uint8_t)((level[((size_t)y0 * w + x0) * 4 + k] + level[((size_t)y0 * w + x1) * 4 + k] +
                                   level[((size_t)y1 * w + x0) * 4 + k] + level[((size_t)y1 * w + x1) * 4 + k] + 2) >> 2);
            }
        level = next;
        w = nw;
        h = nh;
    }
}

static size_t texture_texels(const LevelTexture *t) {
    size_t n = 0;
    for (uint32_t m = 0, w = t->width, h = t->height; m < t->mips; m++, w = w > 1 ? w / 2 : 1, h = h > 1 ? h / 2 : 1)
        n += (size_t)w * h;
    return n;
}

void effects_pack_smoke(EffectLibrary *lib) {
    const uint32_t n = lib->texture_count;
    uint8_t *kind = malloc(n + 1), *bad = malloc(n + 1);  /* kind: 1 smoke (RG), 2 noise / edge (L8) */
    int32_t *noise = malloc((n + 1) * sizeof(*noise));
    if (!kind || !bad || !noise) {
        for (uint32_t k = 0; k < lib->emitter_count; k++)
            if (lib->emitters[k].material == FX_MAT_SMOKE) lib->emitters[k].material = FX_MAT_DEFAULT;
        free(kind), free(bad), free(noise);
        return;
    }
    for (int demoted = 1; demoted;) {
        memset(kind, 0, n + 1);
        memset(bad, 0, n + 1);
        for (uint32_t t = 0; t <= n; t++) noise[t] = -1;
        for (uint32_t k = 0; k < lib->emitter_count; k++) {
            const FxEmitter *e = &lib->emitters[k];
            const int32_t ids[3] = {e->texture, e->tex2, e->tex3};
            for (int s = 0; s < 3; s++) {
                if (ids[s] < 0) continue;
                const LevelTexture *t = &lib->textures[ids[s]];
                const int want = s ? 2 : 1;
                if (e->material != FX_MAT_SMOKE) {
                    bad[ids[s]] = 1;
                    continue;
                }
                if ((kind[ids[s]] && kind[ids[s]] != want) || t->format != TEX_RGBA8 || !t->data ||
                    t->size < texture_texels(t) * 4)
                    bad[ids[s]] = 1;
                kind[ids[s]] = (uint8_t)want;
            }
            if (e->material != FX_MAT_SMOKE) continue;
            const LevelTexture *a = &lib->textures[e->texture], *b = &lib->textures[e->tex2];
            if ((noise[e->texture] >= 0 && noise[e->texture] != e->tex2) || a->width != b->width ||
                a->height != b->height || a->mips != b->mips)
                bad[e->texture] = 1;
            noise[e->texture] = e->tex2;
        }
        demoted = 0;
        for (uint32_t k = 0; k < lib->emitter_count; k++) {
            FxEmitter *e = &lib->emitters[k];
            if (e->material == FX_MAT_SMOKE && (bad[e->texture] || bad[e->tex2] || bad[e->tex3]))
                e->material = FX_MAT_DEFAULT, demoted = 1;
        }
    }
    uint8_t encode[256];
    for (int v = 0; v < 256; v++) encode[v] = (uint8_t)(powf(v / 255.0f, 1.1f) * 255.0f + 0.5f);
    for (uint32_t t = 0; t < n; t++) {
        if (kind[t] != 2) continue;
        LevelTexture *x = &lib->textures[t];
        uint8_t *p = (uint8_t *)x->data;
        const size_t texels = texture_texels(x);
        for (size_t i = 0; i < texels; i++) p[i] = encode[p[i * 4]];
        x->format = TEX_L8;
        x->size = (uint32_t)texels;
    }
    for (uint32_t t = 0; t < n; t++) {
        if (kind[t] != 1) continue;
        LevelTexture *x = &lib->textures[t];
        uint8_t *p = (uint8_t *)x->data;
        const uint8_t *g = lib->textures[noise[t]].data;
        const size_t texels = texture_texels(x);
        for (size_t i = 0; i < texels; i++) p[i * 4] = encode[p[i * 4]], p[i * 4 + 1] = g[i];
    }
    free(kind), free(bad), free(noise);
}

void effects_scale_emitter(EffectLibrary *lib, const char *system, uint32_t emitter, float color_scale,
                           float alpha_scale) {
    const int index = effects_find(lib, system);
    if (index < 0 || emitter >= lib->systems[index].count) return;
    const FxEmitter *e = &lib->emitters[lib->systems[index].first + emitter];
    const int slots[2] = {FXD_COLOR, FXD_ALPHA};
    const float scales[2] = {color_scale, alpha_scale};
    for (int s = 0; s < 2; s++) {
        const FxDist *d = &e->dists[slots[s]];
        float *values = (float *)lib->pool + d->offset;
        for (uint32_t k = 0; k < (uint32_t)d->count * d->dims * (d->random ? 2u : 1u); k++) values[k] *= scales[s];
    }
}

/* Nothing visible outside the FXF_ROUND octagon (edges 0.84 from the centre): alpha (premultiplied colour) at most
   10/255, or FLAME's cut-out value tex.r * alpha well below its 1/3 threshold. */
static int texture_round(const LevelTexture *t, int flame) {
    if (!t->data || t->format != TEX_RGBA8 || t->width < 8 || t->height < 8) return 0;
    float normal[8][2];
    for (int k = 0; k < 8; k++) {
        const float angle = (float)k * 0.78539816f + 0.39269908f;
        normal[k][0] = cosf(angle);
        normal[k][1] = sinf(angle);
    }
    for (uint32_t y = 0; y < t->height; y++)
        for (uint32_t x = 0; x < t->width; x++) {
            const float px = (x + 0.5f) / t->width * 2.0f - 1.0f, py = 1.0f - (y + 0.5f) / t->height * 2.0f;
            if (px * px + py * py < 0.8398f * 0.8398f) continue;
            int outside = 0;
            for (int k = 0; k < 8 && !outside; k++) outside = px * normal[k][0] + py * normal[k][1] > 0.8398f;
            if (!outside) continue;
            const uint8_t *p = t->data + ((size_t)y * t->width + x) * 4;
            const int value = flame ? p[0] * p[3] / 255 : p[0] > p[3] ? p[0] : p[3];
            if (value > (flame ? 21 : 10) || (!flame && (p[1] > 10 || p[2] > 10))) return 0;
        }
    return 1;
}

/* Extents (centre-relative, half size 1) of the texels any mip shows through FLAME's cut-out at each threshold step,
   grown by one texel of their mip for bilinear filtering. EXPLOSION (erode): step k keeps erode^2.2 > k / 16. */
static void flame_extent(const LevelTexture *t, float out[FX_FLAME_STEPS][2], int explosion) {
    for (int k = 0; k < FX_FLAME_STEPS; k++) out[k][0] = out[k][1] = -1.0f;
    float normal[8][2];
    for (int k = 0; k < 8; k++) {
        normal[k][0] = cosf((float)k * 0.78539816f + 0.39269908f);
        normal[k][1] = sinf((float)k * 0.78539816f + 0.39269908f);
    }
    const uint8_t *p = t->data;
    size_t used = 0;
    for (uint32_t m = 0, w = t->width, h = t->height; t->data && t->format == TEX_RGBA8 && m < t->mips;
         m++, w = w > 1 ? w / 2 : 1, h = h > 1 ? h / 2 : 1) {
        used += (size_t)w * h * 4;
        if (used > t->size) break;
        const float grow = fmaxf(2.0f / (float)w, 2.0f / (float)h);
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = 0; x < w; x++) {
                const float value = powf(p[((size_t)y * w + x) * 4] / 255.0f, 2.2f);
                if (explosion ? value <= 0.0f : value < 1.0f / 3.0f) continue;
                const float px = (x + 0.5f) / w * 2.0f - 1.0f, py = 1.0f - (y + 0.5f) / h * 2.0f;
                float octagon = 0.0f;
                for (int k = 0; k < 8; k++) octagon = fmaxf(octagon, px * normal[k][0] + py * normal[k][1]);
                octagon += 1.307f * grow;  /* a diagonal texel step in the octagon's norm */
                const float square = fmaxf(fabsf(px), fabsf(py)) + grow;
                int top = explosion ? (int)ceilf(value * FX_FLAME_STEPS) - 1 : (int)((value - 1.0f / 3.0f) * 24.0f);
                if (top >= FX_FLAME_STEPS) top = FX_FLAME_STEPS - 1;
                for (int k = 0; k <= top; k++) {
                    out[k][0] = fmaxf(out[k][0], octagon);
                    out[k][1] = fmaxf(out[k][1], square);
                }
            }
        p += (size_t)w * h * 4;
    }
    if (!t->data || t->format != TEX_RGBA8 || used > t->size)
        for (int k = 0; k < FX_FLAME_STEPS; k++) out[k][0] = out[k][1] = 2.0f;
}

static void flame_extents(EffectLibrary *lib, uint32_t first_texture) {
    for (uint32_t k = first_texture; k < lib->texture_count; k++)
        for (int s = 0; s < FX_FLAME_STEPS; s++) lib->flame_extent[k][s][0] = lib->flame_extent[k][s][1] = 2.0f;
    for (uint32_t k = 0; k < lib->emitter_count; k++) {
        const FxEmitter *e = &lib->emitters[k];
        if (e->material != FX_MAT_FLAME || e->mesh >= 0 || e->texture < (int32_t)first_texture ||
            lib->flame_extent[e->texture][0][0] != 2.0f)
            continue;
        flame_extent(&lib->textures[e->texture], lib->flame_extent[e->texture], 0);
    }
    for (uint32_t k = 0; k < lib->emitter_count; k++) {
        const FxEmitter *e = &lib->emitters[k];
        if (e->material != FX_MAT_EXPLOSION || e->mesh >= 0 || e->texture < (int32_t)first_texture ||
            lib->flame_extent[e->texture][0][0] != 2.0f)
            continue;
        flame_extent(&lib->textures[e->texture], lib->flame_extent[e->texture], 1);  /* not a FLAME texture */
    }
}

/* Red at most 2/255 left of u 1/16 and right of u 7/8 in every mip (FXF_TRIM_U). */
static int texture_trim_u(const LevelTexture *t) {
    if (!t->data || t->format != TEX_RGBA8 || t->width < 16) return 0;
    const uint8_t *p = t->data;
    size_t used = 0;
    for (uint32_t m = 0, w = t->width, h = t->height; m < t->mips; m++, w = w > 1 ? w / 2 : 1, h = h > 1 ? h / 2 : 1) {
        used += (size_t)w * h * 4;
        if (used > t->size) return 0;
        const uint32_t step = t->width / w;
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = 0; x < w; x++)
                if (((x + 1) * step <= t->width / 16 || x * step >= t->width * 7 / 8) && p[((size_t)y * w + x) * 4] > 2)
                    return 0;
        p += (size_t)w * h * 4;
    }
    return 1;
}

static uint64_t dist_end(const FxDist *d) {
    return d->count ? d->offset + (uint64_t)d->count * d->dims * (d->random ? 2u : 1u) : 0;
}

int effects_load(EffectLibrary *lib, const char *path, char *error, size_t error_size) {
    size_t size = 0;
    uint8_t *blob = file_read_all(path, &size);
    if (!blob) {
        memset(lib, 0, sizeof(*lib));
        snprintf(error, error_size, "cannot read %s", path);
        return -1;
    }
    return effects_load_memory(lib, blob, size, path, error, error_size);
}

int effects_load_memory(EffectLibrary *lib, uint8_t *blob, size_t size, const char *path, char *error,
                        size_t error_size) {
    memset(lib, 0, sizeof(*lib));
    lib->blob = blob;
    Cursor c = {blob, blob + size, 1};
    const void *magic = take(&c, 4);
    if (!magic || memcmp(magic, "MN9E", 4) != 0) goto corrupt;
    const uint32_t version = u32(&c);
    if (version < 3 || version > 5) goto corrupt;
    lib->texture_count = u32(&c);
    lib->mesh_count = u32(&c);
    lib->system_count = u32(&c);
    lib->emitter_count = u32(&c);
    const uint32_t pool_count = u32(&c);
    if (!c.ok || lib->texture_count > 256 || lib->mesh_count > 256 || lib->system_count > 512 || lib->emitter_count > 4096)
        goto corrupt;
    lib->textures = calloc(lib->texture_count + FX_SPARE_TEXTURES, sizeof(LevelTexture));
    lib->meshes = calloc(lib->mesh_count + 1, sizeof(FxMesh));
    lib->systems = calloc(lib->system_count + 1, sizeof(FxSystem));
    lib->emitters = calloc(lib->emitter_count + 1, sizeof(FxEmitter));
    if (!lib->textures || !lib->meshes || !lib->systems || !lib->emitters) goto corrupt;
    for (uint32_t i = 0; c.ok && i < lib->texture_count; i++) {
        const size_t n = level_read_texture(&lib->textures[i], c.p, (size_t)(c.end - c.p));
        if (!n) goto corrupt;
        c.p += n;
        fx_rebuild_mips(&lib->textures[i]);
    }
    for (uint32_t i = 0; c.ok && i < lib->mesh_count; i++) {
        FxMesh *m = &lib->meshes[i];
        m->vertex_count = u32(&c);
        m->index_count = u32(&c);
        const uint32_t has_basis = version >= 4 ? u32(&c) : 0;
        if (has_basis > 1) goto corrupt;
        m->vertices = take(&c, (size_t)m->vertex_count * 20);
        m->indices = take(&c, (size_t)m->index_count * 2);
        take(&c, (size_t)m->index_count * 2 % 4);
        if (has_basis) m->basis = take(&c, (size_t)m->vertex_count * sizeof(*m->basis));
        for (uint32_t k = 0; c.ok && k < m->index_count; k++)
            if (m->indices[k] >= m->vertex_count) goto corrupt;
        for (uint32_t k = 0; c.ok && k < m->vertex_count; k++) {
            const float *p = m->vertices + k * 5;
            m->radius = fmaxf(m->radius, sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]));
        }
        if (c.ok) mesh_sphere_lod(m);
        if (c.ok) m->reuse = index_reuse(m->indices, m->index_count, m->vertex_count);
        if (c.ok && m->lod) m->lod_reuse = index_reuse(m->lod, m->lod_count, m->vertex_count);
        if (c.ok) mesh_specks(m);
    }
    lib->pool = take(&c, (size_t)pool_count * 4);
    for (uint32_t i = 0; c.ok && i < lib->system_count; i++) {
        const void *p = take(&c, sizeof(FxSystem));
        if (!p) goto corrupt;
        memcpy(&lib->systems[i], p, sizeof(FxSystem));
        lib->systems[i].name[31] = 0;
        if (lib->systems[i].first + lib->systems[i].count > lib->emitter_count || lib->systems[i].count > FX_MAX_EMITTERS)
            goto corrupt;
    }
    _Static_assert(offsetof(FxEmitter, orbit) == 456 && sizeof(FxEmitter) == 504, "MN9E emitter layout");
    const size_t emitter_size = version == 5 ? sizeof(FxEmitter) : offsetof(FxEmitter, orbit);
    for (uint32_t i = 0; c.ok && i < lib->emitter_count; i++) {
        const void *p = take(&c, emitter_size);
        if (!p) goto corrupt;
        FxEmitter *e = &lib->emitters[i];
        memcpy(e, p, emitter_size);
        if (e->texture >= (int32_t)lib->texture_count) e->texture = -1;
        if (e->tex2 >= (int32_t)lib->texture_count) e->tex2 = -1;
        if (e->tex3 >= (int32_t)lib->texture_count) e->tex3 = -1;
        if (e->mesh >= (int32_t)lib->mesh_count) e->mesh = -1;
        if ((e->flags & FXF_SHELL_FRESNEL) && (e->texture < 0 || e->mesh < 0 || !lib->meshes[e->mesh].basis))
            goto corrupt;
        if (e->material > FX_MAT_RAY_BEAM ||
            (e->material >= FX_MAT_WEAK_LATTICE && e->material != FX_MAT_TRINITY_XEL && e->texture < 0) ||
            ((e->material == FX_MAT_RAY_WAVE || e->material == FX_MAT_RAY_ICE || e->material == FX_MAT_TRINITY_XEL ||
              e->material == FX_MAT_BS02_GROUND_ICE || e->material == FX_MAT_BS16_PUCK ||
              e->material == FX_MAT_RAY_BEAM) &&
             (e->mesh < 0 || !lib->meshes[e->mesh].basis)) ||
            ((e->material == FX_MAT_RAY_WAVE || e->material == FX_MAT_RAY_CLOAK_FLASH ||
              e->material == FX_MAT_UPDRAFT || e->material == FX_MAT_BS16_PUCK || e->material == FX_MAT_RAY_SPACE) &&
             e->tex2 < 0) ||
            (e->material == FX_MAT_SMOKE && (e->texture < 0 || e->tex2 < 0 || e->tex3 < 0)) ||
            ((e->material == FX_MAT_EXPLOSION || e->material == FX_MAT_PYRO_WALL) &&
             (e->texture < 0 || e->tex2 < 0)))
            e->material = FX_MAT_DEFAULT;
        /* Older packs marked Bs10_Gimmick translucent despite exporting its masked texture. */
        if (e->material == FX_MAT_BS16_PUCK) e->blend = FX_BLEND_MASKED;
        else if (e->blend > FX_BLEND_OPAQUE ||
                 (e->blend == FX_BLEND_MASKED && e->material != FX_MAT_FLAME && e->material != FX_MAT_EXPLOSION))
            e->blend = FX_BLEND_TRANSLUCENT;
        if (e->burst_count > FX_MAX_BURSTS) e->burst_count = FX_MAX_BURSTS;
        if (!(e->duration > 0.0f)) e->duration = 1.0f;
        if (e->sub_h < 1) e->sub_h = 1;
        if (e->sub_v < 1) e->sub_v = 1;
        for (int d = 0; d < FXD_COUNT; d++) {
            const FxDist *x = &e->dists[d];
            if (x->count && (x->dims < 1 || x->dims > 3 || dist_end(x) > pool_count)) goto corrupt;
        }
        const int orbit = e->orbit[FXO_OFFSET].count != 0;
        if (orbit && (e->flags & (FXF_LOCAL | FXF_RIBBON)) != FXF_LOCAL) goto corrupt;
        for (int d = 0; d < FXO_COUNT; d++) {
            const FxDist *x = &e->orbit[d];
            if ((x->count != 0) != orbit) goto corrupt;
            if (orbit && (x->dims != 3 || x->random > 1 || x->scale != 0 || dist_end(x) > pool_count)) goto corrupt;
        }
    }
    if (!c.ok) goto corrupt;
    /* Pixel-sized specks (eff_pl_Kdash 'Dust' HDR sparks, Zk04 detergent droplets) at 40% opacity, user-tuned. */
    effects_scale_emitter(lib, "dash", 3, 1.0f, 0.4f);
    effects_scale_emitter(lib, "zk04_detergent", 0, 1.0f, 0.4f);
    /* Vita budget: the weakened enemies' lattice (eff_Lattice, 2052 indices per particle at 5% opacity) filled the
       particle vertex budget; it spawns at half rate and the renderers draw each particle at twice the opacity. */
    for (uint32_t k = 0; k < lib->emitter_count; k++) {
        FxEmitter *e = &lib->emitters[k];
        if (e->material != FX_MAT_WEAK_LATTICE) continue;
        const FxDist *d = &e->dists[FXD_SPAWN_RATE];
        float *values = (float *)lib->pool + d->offset;
        for (uint32_t n = 0; n < (uint32_t)d->count * d->dims * (d->random ? 2u : 1u); n++) values[n] *= 0.5f;
        for (uint32_t b = 0; b < e->burst_count; b++) e->burst_particles[b] = (e->burst_particles[b] + 1) / 2;
    }
    /* Vita budget: up to nine of the airship mid-boss's damage plumes fill its 90-degree camera with 100-unit puffs
       (GPU fill-bound there); half the puffs at 1.4x alpha keep the plumes about as dense. */
    const int smoke = effects_find(lib, "bs15_smoke");
    for (uint32_t k = 0; smoke >= 0 && k < lib->systems[smoke].count; k++) {
        const FxDist *d = &lib->emitters[lib->systems[smoke].first + k].dists[FXD_SPAWN_RATE];
        float *values = (float *)lib->pool + d->offset;
        for (uint32_t n = 0; n < (uint32_t)d->count * d->dims * (d->random ? 2u : 1u); n++) values[n] *= 0.5f;
        effects_scale_emitter(lib, "bs15_smoke", k, 1.0f, 1.4f);
    }
    /* Same for the burning airship's smoke after the mid-boss (gm31_crash emitters 2, 3: ~500-unit puffs over the
       whole event camera): a quarter of the puffs at 1.68x alpha; its cut-out flames keep their rate. */
    const int crash = effects_find(lib, "gm31_crash");
    for (uint32_t k = 2; crash >= 0 && k < lib->systems[crash].count; k++) {
        const FxEmitter *e = &lib->emitters[lib->systems[crash].first + k];
        if (e->material != FX_MAT_DEFAULT || e->blend != FX_BLEND_TRANSLUCENT) continue;
        const FxDist *d = &e->dists[FXD_SPAWN_RATE];
        float *values = (float *)lib->pool + d->offset;
        for (uint32_t n = 0; n < (uint32_t)d->count * d->dims * (d->random ? 2u : 1u); n++) values[n] *= 0.25f;
        effects_scale_emitter(lib, "gm31_crash", k, 1.0f, 1.68f);
    }
    /* And the kill room's Xel cloud (boss_xell emitter 3: up to 96 soft 100-300-unit blobs around the finisher camera,
       ~3 screens of fill at its end, 7 with the camera held). */
    const int xell = effects_find(lib, "boss_xell");
    if (xell >= 0 && lib->systems[xell].count > 3) {
        FxEmitter *e = &lib->emitters[lib->systems[xell].first + 3];
        if (e->mesh < 0 && e->material == FX_MAT_DEFAULT && e->blend == FX_BLEND_TRANSLUCENT) {
            const FxDist *d = &e->dists[FXD_SPAWN_RATE];
            float *values = (float *)lib->pool + d->offset;
            for (uint32_t n = 0; n < (uint32_t)d->count * d->dims * (d->random ? 2u : 1u); n++) values[n] *= 0.5f;
            for (uint32_t b = 0; b < e->burst_count; b++) e->burst_particles[b] = (e->burst_particles[b] + 1) / 2;
            effects_scale_emitter(lib, "boss_xell", 3, 1.0f, 1.4f);
        }
    }
    /* City road collapses (37-51 fps, fill-bound on translucent smoke): the collapse smoke's 20 puffs per burst
       and the background fires' two long smoke columns each spawn half at 1.4x alpha. */
    for (uint32_t s = 0; s < lib->system_count; s++) {
        const int collapse = !strcmp(lib->systems[s].name, "gm11_break");
        if (!collapse && strcmp(lib->systems[s].name, "eff_blaze_foreground")) continue;
        for (uint32_t k = 0; k < lib->systems[s].count; k++) {
            FxEmitter *e = &lib->emitters[lib->systems[s].first + k];
            if (e->mesh >= 0 || e->blend != FX_BLEND_TRANSLUCENT ||
                e->material != (collapse ? FX_MAT_DEFAULT : FX_MAT_SMOKE))
                continue;
            for (uint32_t b = 0; b < e->burst_count; b++) e->burst_particles[b] = (e->burst_particles[b] + 1) / 2;
            effects_scale_emitter(lib, lib->systems[s].name, k, 1.0f, 1.4f);
        }
    }
    /* And their missile blasts: explode_large's one 400-500-unit fireball (emitter 1) is most of the fill: 85% size
       (GL: explosion coverage -12..17%). */
    const int blast = effects_find(lib, "explode_large");
    if (blast >= 0 && lib->systems[blast].count > 1) {
        const FxDist *d = &lib->emitters[lib->systems[blast].first + 1].dists[FXD_SIZE];
        float *values = (float *)lib->pool + d->offset;
        for (uint32_t n = 0; n < (uint32_t)d->count * d->dims * (d->random ? 2u : 1u); n++) values[n] *= 0.85f;
    }
    /* Highway rain: ~16 near-screen-sized translucent sheets, one per 0.05 s loop (GPU fill-bound on the road with
       bloom); half the sheets (0.1 s loops) at 1.4x alpha. */
    const int rain = effects_find(lib, "stage_rain");
    for (uint32_t k = 0; rain >= 0 && k < lib->systems[rain].count; k++) {
        FxEmitter *e = &lib->emitters[lib->systems[rain].first + k];
        if (e->mesh >= 0 || e->blend != FX_BLEND_TRANSLUCENT) continue;
        e->duration *= 2.0f;
        effects_scale_emitter(lib, "stage_rain", k, 1.0f, 1.4f);
    }
    /* And Pyrogen's burning body (eleven bs01_bodyfire systems, ~190 cut-out flames on the chest alone; its card camera
       sees ~4 screens of them, its fight fills the particle buffer): half the flames at 1.4x alpha, half the
       126-index spark meshes. Zk11's fireball impacts likewise lose half their 504-index debris, the burning airship
       (gm31_crash, 100-400-unit flames over Radio Tower's event camera) half its flames. */
    for (uint32_t s = 0; s < lib->system_count; s++) {
        const char *name = lib->systems[s].name;
        const int zk11 = !strcmp(name, "zk11_hit"), airship = !strcmp(name, "gm31_crash");
        if (strncmp(name, "bs01_bodyfire", 13) && strcmp(name, "bs01_crash") && !zk11 && !airship) continue;
        for (uint32_t k = 0; k < lib->systems[s].count; k++) {
            FxEmitter *e = &lib->emitters[lib->systems[s].first + k];
            const int flame = e->material == FX_MAT_FLAME && !zk11;
            const int mesh = !airship && e->mesh >= 0 && lib->meshes[e->mesh].index_count >= 126 &&
                             lib->meshes[e->mesh].index_count <= 504 && e->dists[FXD_LIFETIME].count &&
                             lib->pool[e->dists[FXD_LIFETIME].offset] > 0.0f;
            if (!flame && !mesh) continue;
            const FxDist *d = &e->dists[FXD_SPAWN_RATE];
            float *values = (float *)lib->pool + d->offset;
            for (uint32_t n = 0; n < (uint32_t)d->count * d->dims * (d->random ? 2u : 1u); n++) values[n] *= 0.5f;
            for (uint32_t b = 0; b < e->burst_count; b++) e->burst_particles[b] = (e->burst_particles[b] + 1) / 2;
            if (flame) effects_scale_emitter(lib, name, k, 1.0f, 1.4f);
        }
    }
    /* Several riprap blocks can break at once in the Mine. Keep the original smoke, but use at most six puffs
       per burst instead of sixteen, without reducing the solid debris. */
    const int riprap = effects_find(lib, "rock_break");
    for (uint32_t k = 0; riprap >= 0 && k < lib->systems[riprap].count; k++) {
        FxEmitter *e = &lib->emitters[lib->systems[riprap].first + k];
        if (e->mesh >= 0 || e->blend != FX_BLEND_TRANSLUCENT) continue;
        for (uint32_t b = 0; b < e->burst_count; b++)
            if (e->burst_particles[b] > 6) e->burst_particles[b] = 6;
    }
    /* Vita fill rate: sprites whose texture is empty outside fx_build's octagon draw as one (42% less fill). */
    int8_t *round = malloc(lib->texture_count * 2 + 1);
    if (round) memset(round, -1, lib->texture_count * 2 + 1);
    for (uint32_t k = 0; round && k < lib->emitter_count; k++) {
        FxEmitter *e = &lib->emitters[k];
        if (e->mesh >= 0 || e->texture < 0 || e->sub_h * e->sub_v != 1 || (e->flags & (FXF_RIBBON | FXF_UV_TILE_12)) ||
            (e->material != FX_MAT_DEFAULT && e->material != FX_MAT_FLAME))
            continue;
        const int flame = e->material == FX_MAT_FLAME;
        int8_t *known = &round[e->texture * 2 + flame];
        if (*known < 0) *known = (int8_t)texture_round(&lib->textures[e->texture], flame);
        if (*known) e->flags |= FXF_ROUND;
    }
    free(round);
    /* Vita fill rate: smoke sprites cut to their smoke texture's content (19% less fill). */
    for (uint32_t k = 0; k < lib->emitter_count; k++) {
        FxEmitter *e = &lib->emitters[k];
        if (e->material == FX_MAT_SMOKE && e->mesh < 0 && e->sub_h * e->sub_v == 1 &&
            !(e->flags & (FXF_RIBBON | FXF_UV_TILE_12)) && texture_trim_u(&lib->textures[e->texture]))
            e->flags |= FXF_TRIM_U;
    }
    lib->flame_extent = malloc((lib->texture_count + 1) * sizeof(*lib->flame_extent));
    if (lib->flame_extent) flame_extents(lib, 0);
    /* Vita fill rate: Pyrogen's burning body and the burning airship (screens of overlapping flames and smoke right
       in front of the camera) draw at half resolution, as do the kill room's Xel tunnel and cloud (boss_space,
       boss_xell, Ray's ray_finish_space: soft full-screen layers, meshes included; 49.6 fps on device). */
    for (uint32_t s = 0; s < lib->system_count; s++) {
        const char *name = lib->systems[s].name;
        const int tunnel = !strcmp(name, "boss_space") || !strcmp(name, "boss_xell") || !strcmp(name, "ray_finish_space");
        if (strncmp(name, "bs01_bodyfire", 13) && strcmp(name, "bs01_crash") && strcmp(name, "gm31_crash") && !tunnel)
            continue;
        for (uint32_t k = 0; k < lib->systems[s].count; k++) {
            FxEmitter *e = &lib->emitters[lib->systems[s].first + k];
            if ((e->mesh < 0 || tunnel) && !(e->flags & FXF_RIBBON)) e->flags |= FXF_LOWRES;
        }
    }
#ifdef __vita__
    /* Pyrogen's Hellfire explosion: its flames cover the screen some 15 times over (25 fps on device).
       Half the flames at 1.8x brightness look about the same; they draw at half resolution, without the
       pattern's empty corners. */
    const int hellfire = effects_find(lib, "bs01_hellfire");
    for (uint32_t k = 0; hellfire >= 0 && k < lib->systems[hellfire].count; k++) {
        FxEmitter *e = &lib->emitters[lib->systems[hellfire].first + k];
        if (e->material != FX_MAT_PYRO_WALL) continue;
        const FxDist *d = &e->dists[FXD_SPAWN_RATE];
        float *values = (float *)lib->pool + d->offset;
        for (uint32_t n = 0; n < (uint32_t)d->count * d->dims * (d->random ? 2u : 1u); n++) values[n] *= 0.5f;
        for (uint32_t b = 0; b < e->burst_count; b++) e->burst_particles[b] = (e->burst_particles[b] + 1) / 2;
        effects_scale_emitter(lib, "bs01_hellfire", k, 1.8f, 1.0f);
        e->flags |= FXF_LOWRES | FXF_ROUND;
    }
    /* Ray's Pyrogen blast, one per claw hit: 12 screens of flames at its peak. */
    const int blast_w01 = effects_find(lib, "ray_w01_explosion");
    for (uint32_t k = 0; blast_w01 >= 0 && k < lib->systems[blast_w01].count; k++)
        lib->emitters[lib->systems[blast_w01].first + k].flags |= FXF_LOWRES;
#endif
    /* FLAME's cut-out value tex.r^2.2 moves into the (unused) alpha of its textures: one pow less per fragment. */
    uint8_t *flame = calloc(lib->texture_count + 1, 1);
    for (uint32_t k = 0; flame && k < lib->emitter_count; k++) {
        const FxEmitter *e = &lib->emitters[k];
        if (e->texture >= 0) flame[e->texture] |= e->material == FX_MAT_FLAME ? 1 : 2;
        if (e->tex2 >= 0) flame[e->tex2] |= 2;
        if (e->tex3 >= 0) flame[e->tex3] |= 2;
    }
    uint8_t linear[256];
    for (int v = 0; v < 256; v++) linear[v] = (uint8_t)(powf(v / 255.0f, 2.2f) * 255.0f + 0.5f);
    for (uint32_t t = 0; flame && t < lib->texture_count; t++) {
        LevelTexture *x = &lib->textures[t];
        if (flame[t] != 1 || x->format != TEX_RGBA8 || !x->data || x->size < texture_texels(x) * 4) continue;
        uint8_t *p = (uint8_t *)x->data;
        for (size_t i = 0, n = texture_texels(x); i < n; i++) p[i * 4 + 3] = linear[p[i * 4]];
    }
    free(flame);
    return 0;
corrupt:
    snprintf(error, error_size, "%s is not a valid effects file; re-run tools/export_effects.py", path);
    effects_free(lib);
    return -1;
}

void effects_free(EffectLibrary *lib) {
    free(lib->textures);
    for (uint32_t mesh = 0; lib->meshes && mesh < lib->mesh_count; mesh++) {
        free(lib->meshes[mesh].reuse);
        free(lib->meshes[mesh].specks);
        free(lib->meshes[mesh].lod);
        free(lib->meshes[mesh].lod_reuse);
    }
    free(lib->meshes);
    free(lib->systems);
    free(lib->emitters);
    free(lib->blob);
    for (int bank = 0; bank < FX_EXTRA_BANKS; bank++) free(lib->extra_blob[bank]);
    free(lib->merged_pool);
    free(lib->flame_extent);
    memset(lib, 0, sizeof(*lib));
}

static uint32_t pool_size(const EffectLibrary *lib) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < lib->emitter_count; i++) {
        const FxEmitter *e = &lib->emitters[i];
        for (int d = 0; d < FXD_COUNT; d++) {
            const uint32_t end = (uint32_t)dist_end(&e->dists[d]);
            if (end > n) n = end;
        }
        for (int d = 0; d < FXO_COUNT; d++) {
            const uint32_t end = (uint32_t)dist_end(&e->orbit[d]);
            if (end > n) n = end;
        }
    }
    return n;
}

int effects_append(EffectLibrary *lib, const char *path, char *error, size_t error_size) {
    EffectLibrary add;
    int bank = 0;
    while (bank < FX_EXTRA_BANKS && lib->extra_blob[bank]) bank++;
    if (bank == FX_EXTRA_BANKS) {
        snprintf(error, error_size, "%s: too many effect banks", path);
        return -1;
    }
    if (effects_load(&add, path, error, error_size) != 0) return -1;
    const uint32_t textures = lib->texture_count + add.texture_count, meshes = lib->mesh_count + add.mesh_count;
    const uint32_t systems = lib->system_count + add.system_count, emitters = lib->emitter_count + add.emitter_count;
    const uint32_t pool_a = pool_size(lib), pool_b = pool_size(&add);
    LevelTexture *t = calloc(textures + FX_SPARE_TEXTURES, sizeof(*t));
    FxMesh *m = calloc(meshes + 1, sizeof(*m));
    FxSystem *s = calloc(systems + 1, sizeof(*s));
    FxEmitter *e = calloc(emitters + 1, sizeof(*e));
    float *pool = malloc(((size_t)pool_a + pool_b + 1) * sizeof(*pool));
    float (*extent)[FX_FLAME_STEPS][2] = malloc((textures + 1) * sizeof(*extent));
    if (!t || !m || !s || !e || !pool || !extent) {
        free(t), free(m), free(s), free(e), free(pool), free(extent);
        effects_free(&add);
        snprintf(error, error_size, "%s: out of memory", path);
        return -1;
    }
    memcpy(t, lib->textures, lib->texture_count * sizeof(*t));
    memcpy(t + lib->texture_count, add.textures, add.texture_count * sizeof(*t));
    memcpy(m, lib->meshes, lib->mesh_count * sizeof(*m));
    memcpy(m + lib->mesh_count, add.meshes, add.mesh_count * sizeof(*m));
    memcpy(s, lib->systems, lib->system_count * sizeof(*s));
    memcpy(e, lib->emitters, lib->emitter_count * sizeof(*e));
    memcpy(pool, lib->pool, pool_a * sizeof(*pool));
    memcpy(pool + pool_a, add.pool, pool_b * sizeof(*pool));
    for (uint32_t i = 0; i < add.system_count; i++) {
        s[lib->system_count + i] = add.systems[i];
        s[lib->system_count + i].first += lib->emitter_count;
    }
    for (uint32_t i = 0; i < add.emitter_count; i++) {
        FxEmitter *x = &e[lib->emitter_count + i];
        *x = add.emitters[i];
        if (x->texture >= 0) x->texture += (int32_t)lib->texture_count;
        if (x->tex2 >= 0) x->tex2 += (int32_t)lib->texture_count;
        if (x->tex3 >= 0) x->tex3 += (int32_t)lib->texture_count;
        if (x->mesh >= 0) x->mesh += (int32_t)lib->mesh_count;
        for (int d = 0; d < FXD_COUNT; d++) x->dists[d].offset += pool_a;
        for (int d = 0; d < FXO_COUNT; d++)
            if (x->orbit[d].count) x->orbit[d].offset += pool_a;
    }
    free(lib->textures);
    free(lib->meshes);
    free(lib->systems);
    free(lib->emitters);
    free(lib->merged_pool);
    free(add.textures);
    free(add.meshes);  /* the reuse and speck tables moved into m */
    free(add.systems);
    free(add.emitters);
    free(add.flame_extent);
    const uint32_t old_textures = lib->texture_count;
    if (lib->flame_extent) memcpy(extent, lib->flame_extent, old_textures * sizeof(*extent));
    free(lib->flame_extent);
    lib->textures = t, lib->meshes = m, lib->systems = s, lib->emitters = e;
    lib->texture_count = textures, lib->mesh_count = meshes, lib->system_count = systems;
    lib->emitter_count = emitters;
    lib->merged_pool = pool;
    lib->pool = pool;
    lib->extra_blob[bank] = add.blob;
    lib->flame_extent = extent;
    flame_extents(lib, old_textures);
    return 0;
}

int effects_find(const EffectLibrary *lib, const char *name) {
    for (uint32_t i = 0; i < lib->system_count; i++)
        if (!strcmp(lib->systems[i].name, name)) return (int)i;
    return -1;
}

static float frand(EffectWorld *w) {
    w->rng = w->rng * 1664525u + 1013904223u;
    return (float)(w->rng >> 8) * (1.0f / 16777216.0f);
}

/* Value of a baked distribution at time t. Random distributions interpolate min..max with per-axis randoms,
   one shared random when the range is uniform in all axes (a locked-axis scale). */
static int eval(const EffectLibrary *lib, const FxDist *d, float t, EffectWorld *w, float out[3]) {
    if (!d->count) return 0;
    const int chunk = d->dims * (d->random ? 2 : 1);
    float x = (t - d->start) * d->scale;
    if (x < 0) x = 0;
    int i = (int)x;
    float a = x - (float)i;
    if (i >= d->count - 1) {
        i = d->count - 1;
        a = 0;
    }
    const float *e0 = lib->pool + d->offset + (size_t)i * chunk;
    const float *e1 = i + 1 < d->count ? e0 + chunk : e0;
    float v[6];
    for (int k = 0; k < chunk; k++) v[k] = e0[k] + (e1[k] - e0[k]) * a;
    if (d->random) {
        int uniform = 1;
        for (int k = 1; k < d->dims; k++) uniform &= v[k] == v[0] && v[d->dims + k] == v[d->dims];
        const float shared = w ? frand(w) : 0.5f;
        for (int k = 0; k < d->dims; k++) {
            const float r = uniform || !w ? shared : frand(w);
            v[k] = v[k] + (v[d->dims + k] - v[k]) * r;
        }
    }
    for (int k = 0; k < 3; k++) out[k] = v[k < d->dims ? k : 0];
    return 1;
}

void fx_world_init(EffectWorld *w, const EffectLibrary *lib) {
    memset(w, 0, sizeof(*w));
    w->lib = lib;
    w->rng = 12345u;
}

static FxInstance *lookup(EffectWorld *w, int handle) {
    if (handle < 0) return NULL;
    FxInstance *in = &w->inst[handle & 0xff];
    return (handle & 0xff) < FX_MAX_INSTANCES && in->alive && in->generation == (uint32_t)handle >> 8 ? in : NULL;
}

unsigned fx_spawn_failures[3], fx_spawn_replaced;
FxPoolFull fx_pool_full;

int fx_pool_census(const EffectWorld *w, FxPoolEntry out[FX_MAX_INSTANCES]) {
    int n = 0;
    for (int i = 0; w->lib && i < FX_MAX_INSTANCES; i++) {
        const FxInstance *in = &w->inst[i];
        if (in->alive)
            out[n++] = (FxPoolEntry){(int)(in->generation << 8 | (uint32_t)i), in->system, in->active, in->priority, in->age,
                                     {in->origin[0], in->origin[1], in->origin[2]}};
    }
    return n;
}

int fx_alive(EffectWorld *w, int handle) {
    return lookup(w, handle) != NULL;
}

int fx_active(EffectWorld *w, int handle) {
    const FxInstance *in = lookup(w, handle);
    return in && in->active;
}

/* A zeroed instance made ready to spawn. */
static void instance_defaults(FxInstance *in, int system, const float pos[3]) {
    in->system = system;
    in->active = in->alive = 1;
    in->tint[0] = in->tint[1] = in->tint[2] = 1;
    in->scale = 1;
    in->continuous_rate = 1;
    memcpy(in->origin, pos, sizeof(in->origin));
    memcpy(in->last_origin, pos, sizeof(in->last_origin));
    in->rot[0] = in->rot[4] = in->rot[8] = 1.0f;
}

int fx_spawn(EffectWorld *w, int system, const float pos[3]) {
    if (!w->lib) return fx_spawn_failures[0]++, -1;
    if (system < 0 || (uint32_t)system >= w->lib->system_count) return fx_spawn_failures[1]++, -1;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        FxInstance *in = &w->inst[i];
        if (in->alive) continue;
        const uint32_t generation = (in->generation + 1) & 0xffffff;
        memset(in, 0, sizeof(*in));
        in->generation = generation;
        in->group = w->spawn_group;
        instance_defaults(in, system, pos);
        return (int)(generation << 8 | (uint32_t)i);
    }
    fx_spawn_failures[2]++;
    if (!fx_pool_full.world) {
        fx_pool_full.world = w;
        fx_pool_full.wanted = system;
        fx_pool_full.count = fx_pool_census(w, fx_pool_full.entry);
    }
    return -1;
}

void fx_set_yaw(EffectWorld *w, int handle, float yaw) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    const float c = cosf(yaw) * in->scale, s = sinf(yaw) * in->scale;
    const float r[9] = {c, s, 0, -s, c, 0, 0, 0, in->scale};
    memcpy(in->rot, r, sizeof(r));
}

void fx_set_scale(EffectWorld *w, int handle, float scale) {
    FxInstance *in = lookup(w, handle);
    if (!in || !(scale > 0.0f)) return;
    for (int k = 0; k < 9; k++) in->rot[k] *= scale / in->scale;
    in->scale = scale;
}

void fx_set_cull_radius(EffectWorld *w, int handle, float radius) {
    FxInstance *in = lookup(w, handle);
    if (in) in->cull_radius = radius;
}

void fx_set_continuous_rate(EffectWorld *w, int handle, float rate) {
    FxInstance *in = lookup(w, handle);
    if (in && rate >= 0.0f && rate <= 1.0f) in->continuous_rate = rate;
}

void fx_set_paused(EffectWorld *w, int handle, int paused) {
    FxInstance *in = lookup(w, handle);
    if (in) in->paused = paused;
}

static void rotation_matrix(float pitch, float yaw, float roll, float m[9]);

void fx_set_beam(EffectWorld *w, int handle, const float from[3], const float to[3], float reference_length) {
    FxInstance *instance = lookup(w, handle);
    if (!instance || reference_length <= 0.0f) return;
    const float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
    const float horizontal = sqrtf(dx * dx + dy * dy);
    const float length = sqrtf(horizontal * horizontal + dz * dz);
    instance->scale = 1.0f;
    fx_set_rotation(w, handle, atan2f(dz, horizontal), horizontal > 0.001f ? atan2f(dy, dx) : -1.5707963f);
    for (int axis = 0; axis < 3; axis++) instance->rot[axis] *= length / reference_length;
    memcpy(instance->origin, from, sizeof(instance->origin));
}

void fx_set_beam_z(EffectWorld *w, int handle, const float from[3], const float to[3], float reference_length) {
    FxInstance *instance = lookup(w, handle);
    if (!instance || reference_length <= 0.0f) return;
    const float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
    const float horizontal = sqrtf(dx * dx + dy * dy);
    const float length = sqrtf(horizontal * horizontal + dz * dz);
    instance->scale = 1.0f;
    rotation_matrix(atan2f(dz, horizontal) - 1.5707963f, horizontal > 0.001f ? atan2f(dy, dx) : 0.0f, 0.0f,
                    instance->rot);
    for (int axis = 6; axis < 9; axis++) instance->rot[axis] *= length / reference_length;
    memcpy(instance->origin, from, sizeof(instance->origin));
}

enum { FX_PRIORITY_IMPACT = 1, FX_PRIORITY_TRAIL, FX_PRIORITY_PROJECTILE, FX_PRIORITY_CINEMATIC };

static int spawn_priority(EffectWorld *w, int system, const float pos[3], int priority) {
    if (!w->lib || system<0 || (uint32_t)system>=w->lib->system_count) return -1;
    int handle=fx_spawn(w,system,pos);
    if(handle<0) {
        int victim=-1;float age=-1;
        for(int i=0;i<FX_MAX_INSTANCES;i++) {
            const FxInstance *in=&w->inst[i];
            if(!in->alive || in->priority>=priority)continue;
            /* Trails and entrances exhaust cosmetic victims before sacrificing higher-priority effects. */
            const int bias = (priority == FX_PRIORITY_TRAIL || priority == FX_PRIORITY_CINEMATIC) && victim >= 0
                                 ? in->priority - w->inst[victim].priority : 0;
            if(bias<0 || (bias==0 && in->em[0].time>age)){age=in->em[0].time;victim=i;}
        }
        if(victim>=0){w->inst[victim].alive=0;handle=fx_spawn(w,system,pos);fx_spawn_replaced++;}
    }
    FxInstance *in=lookup(w,handle);
    if(in)in->priority=priority;
    return handle;
}

int fx_spawn_projectile(EffectWorld *w, int system, const float pos[3]) {
    return spawn_priority(w, system, pos, FX_PRIORITY_PROJECTILE);
}

int fx_spawn_projectile_trail(EffectWorld *w, int system, const float pos[3]) {
    return spawn_priority(w, system, pos, FX_PRIORITY_TRAIL);
}

int fx_spawn_impact(EffectWorld *w, int system, const float pos[3]) {
    return spawn_priority(w, system, pos, FX_PRIORITY_IMPACT);
}

int fx_spawn_cinematic(EffectWorld *w, int system, const float pos[3]) {
    return spawn_priority(w, system, pos, FX_PRIORITY_CINEMATIC);
}

void fx_kill(EffectWorld *w, int handle) {
    FxInstance *in = lookup(w, handle);
    if (in) in->alive = 0;
}

/* The next slot holding this emitter's particles, NULL after the last. */
static const FxEmitterState *next_page(const FxInstance *in, const FxEmitterState *st) {
    const int next = in->next_page[st - in->em];
    return next ? &in->em[next] : NULL;
}

static FxEmitterState *next_page_mut(FxInstance *in, FxEmitterState *st) {
    return (FxEmitterState *)next_page(in, st);
}

static uint32_t particle_total(const FxInstance *in, const FxEmitterState *st) {
    uint32_t count = 0;
    for (; st; st = next_page(in, st)) count += st->count;
    return count;
}

static void clear_particles(FxInstance *in, FxEmitterState *st) {
    for (; st; st = next_page_mut(in, st)) st->count = 0;
}

void fx_stop_emitters(EffectWorld *w, int handle, uint32_t flags) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    const FxSystem *s = &w->lib->systems[in->system];
    for (unsigned i = 0; i < s->count; i++)
        if (w->lib->emitters[s->first + i].flags & flags) {
            clear_particles(in, &in->em[i]);
            in->em[i].finished = 1;
        }
}

void fx_stop_worldspace_emission(EffectWorld *w, int handle) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    const FxSystem *s = &w->lib->systems[in->system];
    for (uint32_t i = 0; i < s->count; i++)
        if (!(w->lib->emitters[s->first + i].flags & FXF_LOCAL)) in->em[i].finished = 1;
}

void fx_set_tint(EffectWorld *w, int handle, float r, float g, float b) {
    FxInstance *in = lookup(w, handle);
    if (in) { in->tint[0]=r; in->tint[1]=g; in->tint[2]=b; }
}

void fx_set_foreground(EffectWorld *w, int handle, int on) {
    FxInstance *in = lookup(w, handle);
    if (in) in->foreground = on;
}

static void rotate(const float r[9], const float v[3], float out[3]) {
    const float x = v[0], y = v[1], z = v[2];
    for (int j = 0; j < 3; j++) out[j] = x * r[j] + y * r[3 + j] + z * r[6 + j];
}

void fx_move(EffectWorld *w, int handle, const float pos[3]) {
    FxInstance *in = lookup(w, handle);
    if (in) memcpy(in->origin, pos, sizeof(in->origin));
}

void fx_set_hidden(EffectWorld *w, int handle, int hidden) {
    FxInstance *in = lookup(w, handle);
    if (in) in->hidden = hidden;
}

void fx_enable_dense_trail(EffectWorld *w, int handle) {
    FxInstance *in = lookup(w, handle);
    if (!in || in->dense_trail) return;
    const FxSystem *s = &w->lib->systems[in->system];
    if (s->count != 1) return;
    const FxEmitter *e = &w->lib->emitters[s->first];
    /* The spare slots already have storage and are included in checkpoint snapshots. Only unsorted sprites
       can share one draw across those slots; ribbons, meshes and depth-sorted flames keep their usual caps. */
    if (e->mesh < 0 && e->material == FX_MAT_DEFAULT &&
        (e->flags & (FXF_SPAWN_PER_UNIT | FXF_LOCAL | FXF_RIBBON)) == FXF_SPAWN_PER_UNIT) {
        in->dense_trail = 1;
        for (int page = 0; page + 1 < FX_MAX_EMITTERS; page++) in->next_page[page] = (uint8_t)(page + 1);
    }
}

void fx_enable_overflow(EffectWorld *w, int handle) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    const FxSystem *s = &w->lib->systems[in->system];
    uint32_t last[FX_MAX_EMITTERS], large = 0;
    for (uint32_t k = 0; k < s->count && k < FX_MAX_EMITTERS; k++) {
        const FxEmitter *e = &w->lib->emitters[s->first + k];
        uint32_t burst = 0;
        for (uint32_t b = 0; b < e->burst_count; b++) burst += e->burst_particles[b];
        if (e->mesh >= 0 && burst > FX_MAX_PARTICLES && !in->next_page[k]) last[large++] = k;
    }
    for (uint32_t slot = s->count, k = 0; large && slot < FX_MAX_EMITTERS; slot++, k = (k + 1) % large) {
        in->next_page[last[k]] = (uint8_t)slot;
        last[k] = slot;
    }
}

void fx_reset_trail_origin(EffectWorld *w, int handle) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    memcpy(in->last_origin, in->origin, sizeof(in->origin));
    in->em[0].unit_frac = 0;
}

void fx_deactivate(EffectWorld *w, int handle) {
    FxInstance *in = lookup(w, handle);
    if (!in || !in->active) return;
    in->active = 0;
    const FxSystem *s = &w->lib->systems[in->system];
    for (uint32_t k = 0; k < s->count; k++)
        if (w->lib->emitters[s->first + k].flags & FXF_KILL_ON_DEACTIVATE) clear_particles(in, &in->em[k]);
}

/* The supported Orbit payloads are time-invariant, unlocked vectors sampled once at spawn. */
static void sample_orbit(EffectWorld *w, const FxDist *d, float v[3]) {
    const float *range = w->lib->pool + d->offset;
    for (int k = 0; k < 3; k++)
        v[k] = d->random ? range[k] + frand(w) * (range[3 + k] - range[k]) : range[k];
}

static void spawn_particle(EffectWorld *w, FxInstance *in, const FxEmitter *e, FxEmitterState *st, float t) {
    FxParticle *p = NULL;
    for (FxEmitterState *page = st; page && !p; page = next_page_mut(in, page))
        if (page->count < FX_MAX_PARTICLES) p = &page->p[page->count++];
    if (!p) {
        /* Keep the trail attached to the source even if the remaining lifetime exceeds its storage. */
        if (!(e->flags & FXF_SPAWN_PER_UNIT)) return;
        FxEmitterState *oldest_page = st;
        p = &st->p[0];
        for (FxEmitterState *page = st; page; page = next_page_mut(in, page))
            for (uint32_t index = 0; index < page->count; index++)
                if (page->p[index].rel > p->rel) oldest_page = page, p = &page->p[index];
        const uint32_t last = oldest_page->count - 1;
        *p = oldest_page->p[last];
        p = &oldest_page->p[last];
    }
    const EffectLibrary *lib = w->lib;
    memset(p, 0, sizeof(*p));
    float v[3], life[3] = {1, 1, 1};
    eval(lib, &e->dists[FXD_LIFETIME], t, w, life);
    /* Lifetime 0 means the particle lives as long as its system. */
    /* Only an authored zero is endless: a random lifetime close to it must still end. */
    p->inv_life = life[0] > 0.0f ? 1.0f / fmaxf(life[0], 0.001f) : 0.0f;
    p->size[0] = p->size[1] = p->size[2] = 1.0f;
    eval(lib, &e->dists[FXD_SIZE], t, w, p->size);
    if (!(e->flags & FXF_LIVE_SCALE))
        for (int k = 0; k < 3; k++) p->size[k] *= in->scale;
    eval(lib, &e->dists[FXD_VELOCITY], t, w, p->vel);
    float loc[3] = {0, 0, 0};
    eval(lib, &e->dists[FXD_LOCATION], t, w, loc);
    if (e->dists[FXD_SPHERE_RADIUS].count) {
        float r[3], dir[3], len2;
        eval(lib, &e->dists[FXD_SPHERE_RADIUS], t, w, r);
        do {
            for (int k = 0; k < 3; k++) dir[k] = frand(w) * 2.0f - 1.0f;
            len2 = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2];
        } while (len2 > 1.0f || len2 < 1e-4f);
        if (e->flags & FXF_SPHERE_UPPER) dir[2] = fabsf(dir[2]);
        const float scale = (e->flags & FXF_SPHERE_SURFACE) ? r[0] / sqrtf(len2) : r[0];
        float scale_v[3] = {0, 0, 0};
        const int has_v = (e->flags & FXF_SPHERE_VELOCITY) && eval(lib, &e->dists[FXD_SPHERE_VEL], t, w, scale_v);
        for (int k = 0; k < 3; k++) {
            loc[k] += dir[k] * scale;
            if (has_v) p->vel[k] += dir[k] * scale * scale_v[0];
        }
    }
    if (e->dists[FXD_CYL_RADIUS].count) {
        float r[3], h[3] = {0, 0, 0}, scale_v[3] = {0, 0, 0};
        eval(lib, &e->dists[FXD_CYL_RADIUS], t, w, r);
        eval(lib, &e->dists[FXD_CYL_HEIGHT], t, w, h);
        const float angle = frand(w) * 6.2831853f;
        const float radius = (e->flags & FXF_CYL_SURFACE) ? r[0] : r[0] * sqrtf(frand(w));
        const float offset[3] = {cosf(angle) * radius, sinf(angle) * radius, (frand(w) - 0.5f) * h[0]};
        if ((e->flags & FXF_CYL_VELOCITY) && eval(lib, &e->dists[FXD_CYL_VEL], t, w, scale_v))
            for (int k = 0; k < ((e->flags & FXF_CYL_RADIAL) ? 2 : 3); k++) p->vel[k] += offset[k] * scale_v[0];
        for (int k = 0; k < 3; k++) loc[k] += offset[k];
    }
    if (eval(lib, &e->dists[FXD_ROTATION], t, w, v)) p->rot[0] = v[0];
    if (eval(lib, &e->dists[FXD_ROTATION_RATE], t, w, v)) p->rot_rate[0] = v[0];
    eval(lib, &e->dists[FXD_MESH_ROTATION], t, w, p->rot);
    eval(lib, &e->dists[FXD_MESH_ROTATION_RATE], t, w, p->rot_rate);
    if (eval(lib, &e->dists[FXD_CAMERA_OFFSET], t, w, v)) p->camera_offset = v[0];
    eval(lib, &e->dists[FXD_ACCEL], t, w, p->accel);
    p->color[0] = p->color[1] = p->color[2] = p->color[3] = 1.0f;
    eval(lib, &e->dists[FXD_START_COLOR], t, w, p->color);
    if (eval(lib, &e->dists[FXD_START_ALPHA], t, w, v)) p->color[3] = v[0];
    if (e->orbit[FXO_OFFSET].count) {
        sample_orbit(w, &e->orbit[FXO_OFFSET], p->orbit_offset);
        sample_orbit(w, &e->orbit[FXO_PHASE], p->orbit_phase);
        sample_orbit(w, &e->orbit[FXO_RATE], p->orbit_rate);
    }
    memcpy(p->base_vel, p->vel, sizeof(p->vel));
    if (e->flags & FXF_LOCAL) {
        memcpy(p->pos, loc, sizeof(loc));
    } else {
        float r[3];
        rotate(in->rot, loc, r);
        for (int k = 0; k < 3; k++) p->pos[k] = in->origin[k] + r[k];
        if (!(e->flags & FXF_VELOCITY_WORLD)) {
            rotate(in->rot, p->vel, p->vel);
            memcpy(p->base_vel, p->vel, sizeof(p->vel));
        }
    }
}

static void update_particles(const EffectLibrary *lib, const FxEmitter *e, FxEmitterState *st, float dt) {
    for (uint32_t i = 0; i < st->count;) {
        FxParticle *p = &st->p[i];
        p->rel += dt * p->inv_life;
        p->age += dt;
        if (p->rel >= 1.0f) {
            *p = st->p[--st->count];
            continue;
        }
        float v[3];
        for (int k = 0; k < 3; k++) {
            p->base_vel[k] += p->accel[k] * dt;
            p->vel[k] = p->base_vel[k];
        }
        if (eval(lib, &e->dists[FXD_VEL_LIFE], p->rel, NULL, v))
            for (int k = 0; k < 3; k++) p->vel[k] = (e->flags & FXF_VEL_LIFE_ABSOLUTE) ? v[k] : p->base_vel[k] * v[k];
        for (int k = 0; k < 3; k++) {
            p->pos[k] += p->vel[k] * dt;
            p->rot[k] += p->rot_rate[k] * dt;
        }
        i++;
    }
}

static void spawn_emitter(EffectWorld *w, FxInstance *in, const FxEmitter *e, FxEmitterState *st, float dt) {
    const EffectLibrary *lib = w->lib;
    if (!in->active || st->finished) return;
    st->time += dt;
    const float et = st->time - e->delay;
    if (et < 0) return;
    /* UE3 SetupEmitterDuration: a loop lasts delay + duration and spawns only after its delay, unless
       bDelayFirstLoopOnly. */
    const int every_loop = e->delay > 0 && !(e->flags & FXF_DELAY_FIRST_LOOP);
    const float period = every_loop ? e->delay + e->duration : e->duration;
    const int loop = (int)((every_loop ? st->time : et) / period);
    if (e->loops > 0 && loop >= e->loops) {
        /* A step past the emitter's whole duration (bs12_BackMonitor: 0.01 s) still fires its last loop's bursts. */
        if (st->loop != e->loops - 1) {
            st->loop = e->loops - 1;
            st->bursts_done = 0;
        }
        for (uint32_t b = 0; b < e->burst_count; b++)
            if (!(st->bursts_done & (1u << b))) {
                st->bursts_done |= 1u << b;
                for (uint32_t n = 0; n < e->burst_particles[b]; n++) spawn_particle(w, in, e, st, e->duration);
            }
        st->finished = 1;
        return;
    }
    if (loop != st->loop) {
        st->loop = loop;
        st->bursts_done = 0;
    }
    const float lt = every_loop ? st->time - (float)loop * period - e->delay : et - (float)loop * e->duration;
    if (lt < 0) return;
    for (uint32_t b = 0; b < e->burst_count; b++)
        if (!(st->bursts_done & (1u << b)) && lt >= e->burst_time[b] * e->duration) {
            st->bursts_done |= 1u << b;
            for (uint32_t n = 0; n < e->burst_particles[b]; n++) spawn_particle(w, in, e, st, lt);
        }
    float rate[3];
    if (eval(lib, &e->dists[FXD_SPAWN_RATE], lt, w, rate) && rate[0] > 0) {
        st->spawn_frac += rate[0] * dt * in->continuous_rate;
        while (st->spawn_frac >= 1.0f) {
            st->spawn_frac -= 1.0f;
            spawn_particle(w, in, e, st, lt);
        }
    }
    if ((e->flags & FXF_SPAWN_PER_UNIT) && !(e->flags & FXF_LOCAL) && e->scroll > 0) {
        const float from[3] = {in->last_origin[0], in->last_origin[1], in->last_origin[2]};
        const float to[3] = {in->origin[0], in->origin[1], in->origin[2]};
        const float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
        const float distance = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        float rate = e->scroll;
        if (!in->dense_trail) {
            /* Ordinary trails still thin to fit one particle page over their lifetime. */
            float life[3] = {1, 1, 1};
            eval(lib, &e->dists[FXD_LIFETIME], lt, NULL, life);
            if (dt > 0 && distance > 0 && life[0] > 0)
                rate = fminf(rate, (float)(FX_MAX_PARTICLES - 8) * dt / (life[0] * distance));
        }
        const float amount = distance * rate * in->continuous_rate;
        st->unit_frac += amount;
        const float whole = floorf(st->unit_frac);
        const int count = (int)fminf(whole, (float)((in->dense_trail ? FX_MAX_EMITTERS : 1) * FX_MAX_PARTICLES));
        st->unit_frac -= whole;
        for (int n = 1; n <= count; n++) {
            /* Carry the leftover distance across frames; if a step hits the cap, keep the newest puffs. */
            const float u = in->dense_trail ? 1 - (st->unit_frac + (float)(count - n)) / amount
                                           : (float)n / (float)count;
            for (int k = 0; k < 3; k++) in->origin[k] = from[k] + d[k] * u;
            spawn_particle(w, in, e, st, lt);
        }
        memcpy(in->origin, to, sizeof(to));
    }
}

static void update_emitter(EffectWorld *w, FxInstance *in, const FxEmitter *e, FxEmitterState *st, float dt) {
    for (FxEmitterState *page = st; page; page = next_page_mut(in, page)) update_particles(w->lib, e, page, dt);
    spawn_emitter(w, in, e, st, dt);
    if (!e->orbit[FXO_OFFSET].count) return;
    /* UE3 advances Orbit after spawning, including on the spawn tick. */
    for (FxEmitterState *page = st; page; page = next_page_mut(in, page))
        for (uint32_t i = 0; i < page->count; i++) {
            FxParticle *p = &page->p[i];
            for (int k = 0; k < 3; k++) p->orbit_phase[k] += p->orbit_rate[k] * dt;
        }
}

static void update_instance(EffectWorld *w, FxInstance *in, float dt) {
    in->age += dt;
    const FxSystem *s = &w->lib->systems[in->system];
    int busy = 0;
    for (uint32_t k = 0; k < s->count; k++) {
        const FxEmitter *e = &w->lib->emitters[s->first + k];
        FxEmitterState *st = &in->em[k];
        update_emitter(w, in, e, st, dt);
        busy |= in->active && !st->finished;
        busy |= particle_total(in, st) > 0;
    }
    memcpy(in->last_origin, in->origin, sizeof(in->last_origin));
    if (!busy) in->alive = 0;
}

int fx_instance_update(EffectWorld *context, uint32_t *rng, FxInstance *in, float dt) {
    const uint32_t shared = context->rng;
    context->rng = *rng;
    update_instance(context, in, dt);
    *rng = context->rng;
    context->rng = shared;
    return in->alive;
}

void fx_update(EffectWorld *w, float dt) {
    if (!w->lib) return;
    w->time += dt;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        FxInstance *in = &w->inst[i];
        if (!in->alive) continue;
        if (in->paused) {
            memcpy(in->last_origin, in->origin, sizeof(in->last_origin));
            continue;
        }
        update_instance(w, in, dt);
    }
}

void fx_warm(EffectWorld *w, int handle, float seconds) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    const FxSystem *s = &w->lib->systems[in->system];
    for (float t = 0; t < seconds; t += 1.0f / 30.0f) {
        in->age += 1.0f / 30.0f;
        for (uint32_t k = 0; k < s->count; k++) update_emitter(w, in, &w->lib->emitters[s->first + k], &in->em[k], 1.0f / 30.0f);
    }
}

/* UE3 FRotationMatrix for (pitch, yaw, roll) in radians, row vectors. */
static void rotation_matrix(float pitch, float yaw, float roll, float m[9]) {
    const float sp = sinf(pitch), cp = cosf(pitch), sy = sinf(yaw), cy = cosf(yaw), sr = sinf(roll), cr = cosf(roll);
    m[0] = cp * cy;                  m[1] = cp * sy;                  m[2] = sp;
    m[3] = sr * sp * cy - cr * sy;   m[4] = sr * sp * sy + cr * cy;   m[5] = -sr * cp;
    m[6] = -(cr * sp * cy + sr * sy); m[7] = cy * sr - cr * sp * sy;  m[8] = cr * cp;
}

static void particle_world_position(const FxInstance *in, const FxEmitter *e, const FxParticle *p, float out[3]) {
    if (!(e->flags & FXF_LOCAL)) {
        memcpy(out, p->pos, sizeof(p->pos));
        return;
    }
    float pos[3];
    const float *center = p->pos;
    if (e->orbit[FXO_OFFSET].count) {
        float m[9];
        rotation_matrix(p->orbit_phase[1], p->orbit_phase[2], p->orbit_phase[0], m);
        rotate(m, p->orbit_offset, pos);
        for (int k = 0; k < 3; k++) pos[k] += p->pos[k];
        center = pos;
    }
    rotate(in->rot, center, out);
    for (int k = 0; k < 3; k++) out[k] += in->origin[k];
}

static void mul33(float out[9], const float a[9], const float b[9]) {
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) out[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j];
}

void fx_set_rotation(EffectWorld *w, int handle, float pitch, float yaw) {
    fx_set_orientation(w, handle, pitch, yaw, 0);
}

void fx_set_orientation(EffectWorld *w, int handle, float pitch, float yaw, float roll) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    rotation_matrix(pitch, yaw, roll, in->rot);
    for (int k = 0; k < 9; k++) in->rot[k] *= in->scale;
}

void fx_set_roll(EffectWorld *w, int handle, float roll) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    rotation_matrix(0.0f, 0.0f, roll, in->rot);
    for (int k = 0; k < 9; k++) in->rot[k] *= in->scale;
}

void fx_instance_start(FxInstance *in, const EffectLibrary *lib, int system, const float pos[3], float roll) {
    memset(in, 0, offsetof(FxInstance, em));
    for (uint32_t k = 0; k < lib->systems[system].count; k++) memset(&in->em[k], 0, offsetof(FxEmitterState, p));
    instance_defaults(in, system, pos);
    rotation_matrix(0.0f, 0.0f, roll, in->rot);
}

void fx_set_basis(EffectWorld *w, int handle, const float rows[9]) {
    FxInstance *in = lookup(w, handle);
    if (!in) return;
    for (int k = 0; k < 9; k++) in->rot[k] = rows[k] * in->scale;
}

static uint8_t unorm(float v, float range) {
    v = v / range * 255.0f + 0.5f;
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}

/* Ribbon: the particles joined oldest to newest, then to the source; U runs along the whole strip. */
static uint32_t build_ribbon(const EffectLibrary *lib, const FxInstance *in, const FxEmitter *e, const FxEmitterState *st,
                             const float cam_pos[3], FxVertex *out, uint32_t nv, uint32_t max_vertices) {
    float pos[FX_MAX_PARTICLES + 1][3], width[FX_MAX_PARTICLES + 1], side[FX_MAX_PARTICLES + 1][3];
    uint8_t col[FX_MAX_PARTICLES + 1][4];
    int order[FX_MAX_PARTICLES];
    uint32_t n = 0;
    for (uint32_t i = 0; i < st->count; i++) {
        int j = (int)n++;
        while (j > 0 && st->p[order[j - 1]].age < st->p[i].age) { order[j] = order[j - 1]; j--; }
        order[j] = (int)i;
    }
    for (uint32_t i = 0; i < n; i++) {
        const FxParticle *p = &st->p[order[i]];
        float c[4], v[3], size = p->size[0];
        memcpy(pos[i], p->pos, sizeof(pos[i]));
        if (p->camera_offset != 0.0f) {
            const float to[3] = {cam_pos[0] - pos[i][0], cam_pos[1] - pos[i][1], cam_pos[2] - pos[i][2]};
            const float len = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
            if (len > 1e-3f)
                for (int j = 0; j < 3; j++) pos[i][j] += to[j] / len * p->camera_offset;
        }
        memcpy(c, p->color, sizeof(c));
        if (eval(lib, &e->dists[FXD_COLOR], p->rel, NULL, v)) memcpy(c, v, sizeof(v));
        if (eval(lib, &e->dists[FXD_ALPHA], p->rel, NULL, v)) c[3] = v[0];
        if (eval(lib, &e->dists[FXD_SIZE_LIFE], p->rel, NULL, v) && (e->flags & FXF_SIZE_LIFE_X)) size *= v[0];
        const float a = c[3] < 0 ? 0 : c[3] > 1 ? 1 : c[3];
        if (e->material == FX_MAT_CUTOUT) {
            float dyn[3] = {1, 1, 1};
            eval(lib, &e->dists[FXD_DYNAMIC], p->rel, NULL, dyn);
            for (int j = 0; j < 3; j++) {
                const float k = c[j] * in->tint[j];
                col[i][j] = unorm(k * k * dyn[j], FX_COLOR_RANGE);
            }
        } else {
            for (int j = 0; j < 3; j++) col[i][j] = unorm(c[j] * in->tint[j] * a, FX_COLOR_RANGE);
        }
        col[i][3] = unorm(a, 1.0f);
        if (e->material == FX_MAT_ELECTRIC) {
            for (int channel = 0; channel < 3; channel++)
                col[i][channel] = unorm(sqrtf(fmaxf(c[channel] * in->tint[channel] * c[3], 0.0f) /
                                              FX_ELECTRIC_RANGE), 1.0f);
            col[i][3] = 255;
        }
        width[i] = size * 0.5f;
    }
    if (in->active && n > 0) {
        float loc[3] = {0, 0, 0}, r[3];
        eval(lib, &e->dists[FXD_LOCATION], 0.0f, NULL, loc);
        rotate(in->rot, loc, r);
        const float *newest = pos[n - 1];
        const float offset[3] = {newest[0] - st->p[order[n - 1]].pos[0], newest[1] - st->p[order[n - 1]].pos[1],
                                 newest[2] - st->p[order[n - 1]].pos[2]};  /* the newest particle's camera offset */
        for (int j = 0; j < 3; j++) pos[n][j] = in->origin[j] + r[j] + offset[j];
        memcpy(col[n], col[n - 1], 4);
        width[n] = width[n - 1];
        n++;
    }
    if (n < 2) return nv;
    for (uint32_t i = 0; i < n; i++) {
        const float *a = pos[i > 0 ? i - 1 : 0], *b = pos[i + 1 < n ? i + 1 : n - 1];
        const float t[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const float to[3] = {cam_pos[0] - pos[i][0], cam_pos[1] - pos[i][1], cam_pos[2] - pos[i][2]};
        float s[3] = {t[1] * to[2] - t[2] * to[1], t[2] * to[0] - t[0] * to[2], t[0] * to[1] - t[1] * to[0]};
        const float len = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
        for (int j = 0; j < 3; j++) side[i][j] = len > 1e-4f ? s[j] / len * width[i] : 0.0f;
    }
    static const int corner[6][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}};
    for (uint32_t i = 0; i + 1 < n && nv + 6 <= max_vertices; i++) {
        for (int q = 0; q < 6; q++) {
            const uint32_t k = i + (uint32_t)corner[q][0];
            const float across = corner[q][1] ? 1.0f : -1.0f;
            FxVertex *o = &out[nv++];
            for (int j = 0; j < 3; j++) o->pos[j] = pos[k][j] + side[k][j] * across;
            o->uv[0] = (float)k / (float)(n - 1);
            o->uv[1] = (float)corner[q][1];
            memcpy(o->color, col[k], 4);
            memset(o->color2, 0, 4);
        }
    }
    return nv;
}

static void pack_tangent_eye(const uint8_t basis[8], const float eye[3], const float pos[3], float scale, uint8_t out[3]) {
    float t[3], n[3], b[3], v[3];
    const float snorm = 2.0f / 255.0f;
    for (int j = 0; j < 3; j++) {
        t[j] = basis[j] * snorm - 1.0f;
        n[j] = basis[4 + j] * snorm - 1.0f;
        v[j] = (eye[j] - pos[j]) * scale;
    }
    const float sign = basis[7] * snorm - 1.0f;
    for (int j = 0; j < 3; j++)
        b[j] = sign * (n[(j + 1) % 3] * t[(j + 2) % 3] - n[(j + 2) % 3] * t[(j + 1) % 3]);
    for (int j = 0; j < 3; j++)
        t[j] = sign * (b[(j + 1) % 3] * n[(j + 2) % 3] - b[(j + 2) % 3] * n[(j + 1) % 3]);
    const float *axes[] = {t, b, n};
    for (int j = 0; j < 3; j++)
        out[j] = unorm(0.5f + 0.5f * (v[0] * axes[j][0] + v[1] * axes[j][1] + v[2] * axes[j][2]), 1.0f);
}

/* A speck stands for a tumbling cube, whose smoothed normals show the rim colour towards its edges: the packed eye
   leans outwards at the corners, more on one side, for the rim share of the full mesh's visible faces (a fifth). */
static void speck_rim(const float corner[2], const float rim[3], FxVertex *o) {
    const float eye[3] = {.62f * corner[0] + .25f, .62f * corner[1] + .25f, .2f};
    const float scale = .99f / sqrtf(eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2]);
    for (int j = 0; j < 3; j++) o->color2[j] = unorm(.5f + .5f * eye[j] * scale, 1.0f);
    o->uv[0] = rim[0];
    o->uv[1] = rim[1];
}

typedef struct {
    const FxParticle *particle;
    uint32_t emitter;
} FxRayWaveShell;

static int ray_wave_mesh(const EffectLibrary *lib, const FxEmitter *e) {
    return e->material == FX_MAT_RAY_WAVE && e->mesh >= 0 && !(e->flags & FXF_RIBBON) &&
           lib->meshes[e->mesh].index_count && !lib->meshes[e->mesh].specks;
}

static FxRayWaveShell ray_wave_shell(const EffectLibrary *lib, const FxInstance *in) {
    const FxSystem *s = &lib->systems[in->system];
    FxRayWaveShell best = {0};
    float best_size = 0.0f;
    /* Keep one envelope for the whole burst: shorter-lived layers expand and expire sooner. */
    for (uint32_t k = 0; k < s->count; k++) {
        if (!ray_wave_mesh(lib, &lib->emitters[s->first + k])) continue;
        for (const FxEmitterState *st = &in->em[k]; st; st = next_page(in, st)) {
            for (uint32_t n = 0; n < st->count; n++) {
                const FxParticle *p = &st->p[n];
                const float size = fmaxf(fabsf(p->size[0]), fmaxf(fabsf(p->size[1]), fabsf(p->size[2])));
                if (!best.particle || p->inv_life < best.particle->inv_life ||
                    (p->inv_life == best.particle->inv_life && size > best_size)) {
                    best = (FxRayWaveShell){p, k};
                    best_size = size;
                }
            }
        }
    }
    return best;
}

enum { FX_UPDRAFT_SKIP = -1, FX_UPDRAFT_ALL, FX_UPDRAFT_ONLY };

int fx_mesh_plain(const EffectLibrary *lib, const FxEmitter *e) {
    const FxMesh *mesh = e->mesh >= 0 ? &lib->meshes[e->mesh] : NULL;
    return mesh && mesh->index_count && !mesh->specks && !mesh->lod && e->material == FX_MAT_DEFAULT &&
           (e->blend == FX_BLEND_TRANSLUCENT || e->blend == FX_BLEND_ADDITIVE) &&
           !(e->flags & (FXF_RIBBON | FXF_LOWRES | FXF_FIRE | FXF_SHELL_FRESNEL));
}

static int fx_build_group_skipped(const EffectWorld *w, const FxInstance *in) {
    return w->skip_build_group && in->group == w->skip_build_group;
}

/* Which part of their particles the shared systems may draw, and in *left their indices: index_budget less what the
   other systems need. */
static float xel_shared_part(const EffectWorld *w, const FxXelBatch *batch, uint64_t culled, uint32_t *left) {
    uint64_t need[2] = {0, 0};
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        const FxInstance *in = &w->inst[i];
        if (!in->alive || in->hidden || fx_build_group_skipped(w, in) || (w->only_foreground && !in->foreground) ||
            (culled >> i & 1u)) continue;
        for (int x = 0; x < FX_XEL_SYSTEMS; x++) {
            if (batch->source[x] != (unsigned)in->system + 1) continue;
            const FxSystem *s = &w->lib->systems[in->system];
            for (uint32_t k = 0; k < s->count; k++)
                if (batch->emitter_mask[x] >> k & 1u)
                    need[batch->shared >> x & 1u] += (uint64_t)particle_total(in, &in->em[k]) *
                                                     w->lib->meshes[w->lib->emitters[s->first + k].mesh].index_count;
        }
    }
    *left = need[0] < batch->index_budget ? batch->index_budget - (uint32_t)need[0] : 0;
    return need[1] <= *left ? 1.0f : (float)*left / (float)need[1];
}

/* Trinity's shot from its atlas (bs13_shot.h), turned and mirrored per shot. An ended shot fades with its particles. */
static int shot_sprite(const EffectWorld *w, const FxInstance *in, uint32_t particles, const float right[3],
                       const float up[3], FxVertex *out) {
    static const float corners[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    const float left = in->active ? 1.0f : fminf(1.0f, (float)particles / 15.0f);
    if (left <= 0) return 0;
    const unsigned frame = bs13_shot_frame(in->age);
    const unsigned seed = in->generation * 40503u + (unsigned)(in - w->inst) * 9973u;
    const float angle = (float)(seed % 628u) * .01f, cs = cosf(angle), sn = sinf(angle), mirror = seed & 1024u ? -1 : 1;
    const float half = BS13_SHOT_HALF * in->scale;
    const float du = 1.0f / BS13_SHOT_COLUMNS, dv = (float)BS13_SHOT_COLUMNS / BS13_SHOT_FRAMES;
    /* The particle shader scales the colour by FX_COLOR_RANGE. */
    const uint8_t gain = unorm(left, FX_COLOR_RANGE), alpha = unorm(left, 1.0f);
    for (int k = 0; k < 6; k++) {
        const float x = corners[k][0], y = corners[k][1];
        const float r = (x * cs - y * sn) * half, u = (x * sn + y * cs) * half;
        out[k] = (FxVertex){.uv = {((float)(frame % BS13_SHOT_COLUMNS) + .5f + .5f * mirror * x) * du,
                                   ((float)(frame / BS13_SHOT_COLUMNS) + .5f - .5f * y) * dv},
                            .color = {gain, gain, gain, alpha}};
        for (int j = 0; j < 3; j++) out[k].pos[j] = in->origin[j] + right[j] * r + up[j] * u;
    }
    return 1;
}

static uint32_t fx_build_filtered(const EffectWorld *w, int system_filter, int alternate, int updraft_filter,
                                  uint64_t culled, const float cam_pos[3],
                                  const float right[3], const float up[3], FxVertex *out,
                                  uint32_t max_vertices, FxDraw *draws, uint32_t max_draws, uint32_t *vertex_count) {
    uint32_t nv = 0, nd = 0;
    const EffectLibrary *lib = w->lib;
    FxXelBatch *const xel_batch = w->xel_batch;
    FxMeshBatch *const mesh_batch = w->mesh_batch;
    const int xel_free = lib && xel_batch && xel_batch->index_budget; /* instanced Xels cost no vertices */
    uint32_t xel_indices = 0, xel_shared_left = 0;
    const float xel_part = xel_free ? xel_shared_part(w, xel_batch, culled, &xel_shared_left) : 1.0f;
#if defined(MN9_PORT) && defined(__APPLE__)
    int ray_newest = -1;
    if (lib && w->ray_probe_source && w->ray_probe == RAY_PROBE_TAILS) {
        /* All candidates share one source, so the system filter admits or rejects them together. */
        for (int i = 0; i < FX_MAX_INSTANCES; i++) {
            const FxInstance *in = &w->inst[i];
            if (!in->alive || in->hidden || (unsigned)(in->system + 1) != w->ray_probe_source ||
                fx_build_group_skipped(w, in) || (w->only_foreground && !in->foreground) || (culled >> i & 1u) ||
                (ray_newest >= 0 && in->age > w->inst[ray_newest].age)) continue;
            if (ray_wave_shell(lib, in).particle) ray_newest = i;
        }
    }
#endif
    for (int priority=FX_PRIORITY_CINEMATIC;priority>=0;priority--)
    for (int i = 0; lib && i < FX_MAX_INSTANCES && (nd < max_draws || w->build_observer); i++) {
        const FxInstance *in = &w->inst[i];
        if (!in->alive || in->priority != priority || fx_build_group_skipped(w, in) || in->hidden ||
            (w->only_foreground && !in->foreground) || (culled >> i & 1u)) continue;
        const int selected = in->system + 1 == system_filter || in->system + 1 == alternate;
        if (system_filter > 0 || alternate > 0) {
            if (!selected && updraft_filter != FX_UPDRAFT_ONLY) continue;
        } else if (in->system + 1 == -system_filter || in->system + 1 == -alternate) continue;
        const FxSystem *s = &lib->systems[in->system];
        const unsigned source = (unsigned)in->system + 1;
        unsigned xel_emitters = 0, xel_shared = 0;
        for (int x = 0; xel_batch && x < FX_XEL_SYSTEMS; x++)
            if (xel_batch->source[x] == source) xel_emitters = xel_batch->emitter_mask[x], xel_shared = xel_batch->shared >> x & 1u;
        const FxBuildProfile *profile = w->build_profile;
        if (profile && profile->group != in->group) profile = NULL;
        int reduce_wave = source == w->ray_wave_shell_source;
#if defined(MN9_PORT) && defined(__APPLE__)
        const int probe_source = source == w->ray_probe_source;
        const int probe_tail = probe_source && w->ray_probe == RAY_PROBE_TAILS && i != ray_newest;
        reduce_wave |= probe_tail || (probe_source && w->ray_probe == RAY_PROBE_SHELL);
        const int bake_wave = probe_source && (w->ray_probe == RAY_PROBE_MATERIAL || probe_tail);
#else
        const int bake_wave = 0;
#endif
        const FxRayWaveShell wave_shell = reduce_wave ? ray_wave_shell(lib, in) : (FxRayWaveShell){0};
        /* shot_vanish's 20 debris meshes (2052 indices each) alone exceed the whole buffer and hid every shot.
           Brandish's whirl keeps ~90 strands (348 indices) alive; a third of the buffer draws ~31 per emitter. */
        const uint32_t mesh_budget = max_vertices / 8, strand_budget = max_vertices / 3;
        /* Landing smoke sprites must precede their mesh sparks. The mesh emitter
           alone can consume the vertex budget and hide every dust puff. */
        for (int pass = 0; pass < (priority == FX_PRIORITY_IMPACT ? 2 : 1); pass++)
        for (uint32_t k = 0; k < s->count && (nd < max_draws || w->build_observer); k++) {
            const FxEmitter *e = &lib->emitters[s->first + k];
            if (updraft_filter == FX_UPDRAFT_ONLY && !selected && e->material != FX_MAT_UPDRAFT) continue;
            if (updraft_filter == FX_UPDRAFT_SKIP && e->material == FX_MAT_UPDRAFT) continue;
            if (priority == FX_PRIORITY_IMPACT && (e->mesh >= 0) != (pass == 1)) continue;
            const FxEmitterState *st = &in->em[k];
            uint32_t eligible = particle_total(in, st);
            if (w->shot_sprite.source == source && k >= BS13_SHOT_FIRST) {
                if (k == BS13_SHOT_FIRST && nd < max_draws && nv + 6 <= max_vertices &&
                    shot_sprite(w, in, eligible, right, up, out + nv)) {
                    draws[nd++] = (FxDraw){.texture = w->shot_sprite.texture, .tex2 = -1, .tex3 = -1,
                                           .blend = FX_BLEND_TRANSLUCENT, .material = FX_MAT_DEFAULT, .first = nv,
                                           .count = 6, .source_system = source, .source_group = in->group,
                                           .source_emitter = k};
                    nv += 6;
                }
                continue;
            }
            if (!eligible) continue;
            const FxMesh *mesh = e->mesh >= 0 ? &lib->meshes[e->mesh] : NULL;
            const int ray_wave = e->material == FX_MAT_RAY_WAVE;
            const int wave_mesh = (reduce_wave || bake_wave) && ray_wave_mesh(lib, e);
            const FxParticle *shell_particle = NULL;
            if (reduce_wave && wave_mesh) {
                if (!wave_shell.particle || k != wave_shell.emitter) continue;
                shell_particle = wave_shell.particle;
                eligible = 1;
            }
            const int ground_ice = e->material == FX_MAT_BS02_GROUND_ICE;
            const int ice = e->material == FX_MAT_RAY_ICE || ground_ice;
            const int cloak_flash = e->material == FX_MAT_RAY_CLOAK_FLASH;
            const int updraft = e->material == FX_MAT_UPDRAFT;
            const int trinity_xel = e->material == FX_MAT_TRINITY_XEL;
            const int bs16_puck = e->material == FX_MAT_BS16_PUCK;
            const int ray_beam = e->material == FX_MAT_RAY_BEAM;
            const int tangent_eye = ray_wave || ice || trinity_xel || bs16_puck || ray_beam;
            const int shell = (e->flags & FXF_SHELL_FRESNEL) != 0;
            const int force_lod = mesh && mesh->lod && (e->flags & FXF_MESH_LOD);
            /* At half resolution, cheap quads bound the two dense trails to 11,520 vertices even when full. */
            const int round_sprite = (e->flags & FXF_ROUND) && !in->dense_trail;
            const uint32_t per = mesh ? (force_lod ? mesh->lod_count : mesh->specks ? mesh->speck_count * 6 : mesh->index_count)
                                      : round_sprite || e->material == FX_MAT_FLAME ||
                                        e->material == FX_MAT_EXPLOSION ? 18 : 6;
            /* The final laser of Ray's finisher keeps up to 13 electric rings around the beam. */
            const int laser_rings = e->material == FX_MAT_ELECTRIC &&
                                    lib->emitters[s->first].material == FX_MAT_RAY_BEAM;
            /* Trinity's death throws over 450 cubes: with their borrowed storage they may take half the buffer. */
            const uint32_t budget = mesh && (in->next_page[k] || laser_rings) ? max_vertices / 2 :
                                    e->material == FX_MAT_STRAND ? strand_budget :
                                    trinity_xel && mesh && mesh->specks ? max_vertices / 4 : mesh_budget;
            /* Specks keep the full mesh's particle count: as many debris clouds as before, fewer vertices. */
            const uint32_t cost = mesh && !force_lod && !(trinity_xel && mesh->specks) ? mesh->index_count : per;
            const int xel_instanced = xel_free && trinity_xel && k < sizeof(xel_emitters) * CHAR_BIT &&
                                      (xel_emitters & (1u << k)) && mesh && mesh->index_count;
            if (xel_instanced) {
                if (xel_shared) eligible = (uint32_t)ceilf((float)eligible * xel_part);
                uint32_t left = xel_batch->index_budget > xel_indices ? xel_batch->index_budget - xel_indices : 0;
                if (xel_shared && left > xel_shared_left) left = xel_shared_left;  /* the rounding up must not eat the others' */
                const uint32_t most = (left < max_vertices ? left : max_vertices) / mesh->index_count;
                const uint32_t slots = xel_batch->capacity > xel_batch->count ? xel_batch->capacity - xel_batch->count : 0;
                eligible = eligible < most ? eligible : most;
                eligible = eligible < slots ? eligible : slots;
                if (!eligible) continue;
            } else if (mesh && cost && eligible > budget / cost)
                eligible = budget >= cost ? budget / cost : 1;
            const uint32_t ribbon_vertices = (st->count - !in->active) * 6;
            if (nd >= max_draws) {
                w->build_observer(w, i, 0, 0, (e->flags & FXF_RIBBON) ? ribbon_vertices : eligible * per);
                continue;
            }
            const uint64_t profile_start = profile ? profile->clock_us() : 0;
            FxDraw *d = &draws[nd];
            d->texture = e->texture;
            d->tex2 = e->tex2;
            d->tex3 = e->tex3;
            d->blend = e->blend;
            d->material = ground_ice ? FX_MAT_RAY_ICE : e->material;
            d->fire = (e->flags & FXF_FIRE) != 0;
            /* The denser contrails are soft smoke: use the existing half-resolution target to limit fill. */
            d->lowres = (e->flags & FXF_LOWRES) != 0 || in->dense_trail;
            d->source_system = source;
            d->source_group = in->group;
#if defined(MN9_PORT) && defined(__APPLE__)
            d->ray_probe_baked = bake_wave && wave_mesh;
#endif
            /* Ray uses material Time, so successive bursts share a phase. Smoke uses the system clock. */
            d->scroll = cloak_flash || updraft ? w->time : (ray_wave ? w->time : in->age) * e->scroll;
            if (updraft) {
                d->updraft[0] = d->updraft[1] = d->updraft[2] = 1;
                eval(lib, &e->dists[FXD_DYNAMIC], 0, NULL, d->updraft);
            }
            d->first = nv;
            d->instance_first = d->instance_count = 0;
            d->source_emitter = k;
            if (e->flags & FXF_RIBBON) {
                nv = build_ribbon(lib, in, e, st, cam_pos, out, nv, max_vertices);
                d->count = nv - d->first;
                if (profile) profile->record(profile->data, in->system, 0, d->count, ribbon_vertices - d->count,
                                             (unsigned)(profile->clock_us() - profile_start));
                if (w->build_observer) w->build_observer(w, i, d->count, ribbon_vertices - d->count, 0);
                if (d->count) nd++;
                continue;
            }
            /* Reserve for the whole emitter after the stock per-emitter budget, never a partial instance span. */
            const int instance_xel = trinity_xel && e->blend == FX_BLEND_OPAQUE && !d->lowres &&
                !shell && mesh && mesh->index_count && !mesh->specks && !mesh->lod &&
                k < sizeof(xel_emitters) * CHAR_BIT && (xel_emitters & (1u << k)) &&
                xel_batch->instances && xel_batch->count <= xel_batch->capacity &&
                eligible <= xel_batch->capacity - xel_batch->count;
            const int instance_mesh = mesh_batch && !d->lowres && fx_mesh_plain(lib, e) && mesh_batch->ready[e->mesh] &&
                mesh_batch->count <= mesh_batch->capacity && eligible <= mesh_batch->capacity - mesh_batch->count;
            const unsigned instance_first = instance_xel ? xel_batch->count : instance_mesh ? mesh_batch->count : 0;
            unsigned instance_count = 0;
            uint32_t order[FX_MAX_PARTICLES];
            float depths[FX_MAX_PARTICLES];
            const float forward[3] = {right[1] * up[2] - right[2] * up[1],
                                      right[2] * up[0] - right[0] * up[2],
                                      right[0] * up[1] - right[1] * up[0]};
            for (uint32_t particle = 0; e->material == FX_MAT_FLAME && particle < st->count; particle++) {
                float position[3];
                particle_world_position(in, e, &st->p[particle], position);
                float depth = 0;
                for (int axis = 0; axis < 3; axis++) depth += (position[axis] - cam_pos[axis]) * forward[axis];
                uint32_t slot = particle;
                while (slot > 0 && depths[slot - 1] < depth) {
                    depths[slot] = depths[slot - 1];
                    order[slot] = order[slot - 1];
                    slot--;
                }
                depths[slot] = depth;
                order[slot] = particle;
            }
            for (int j = 0; j < 3; j++) d->lo[j] = 1e30f, d->hi[j] = -1e30f;
            uint32_t n = 0, index = 0;
            const FxEmitterState *page = st;
            const int xel_span = instance_xel && xel_free;
            for (; n < eligible && (xel_span || nv + per <= max_vertices); n++) {
                const FxParticle *p;
                if (shell_particle) p = shell_particle;
                else if (e->material == FX_MAT_FLAME) p = &st->p[order[n]];
                else {
                    while (index >= page->count) page = next_page(in, page), index = 0;
                    p = &page->p[index++];
                }
                float wp[3], c[4], v[3], size[3], vel[3];
                float camera_distance = 0.0f;
                const int local = (e->flags & FXF_LOCAL) != 0;
                particle_world_position(in, e, p, wp);
                if (local) rotate(in->rot, p->vel, vel);
                else memcpy(vel, p->vel, sizeof(vel));
                if (p->camera_offset != 0.0f) {
                    const float to[3] = {cam_pos[0] - wp[0], cam_pos[1] - wp[1], cam_pos[2] - wp[2]};
                    const float len = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
                    camera_distance = len;
                    if (len > 1e-3f)
                        for (int j = 0; j < 3; j++) wp[j] += to[j] / len * p->camera_offset;
                }
                memcpy(c, p->color, sizeof(c));
                if (eval(lib, &e->dists[FXD_COLOR], p->rel, NULL, v)) memcpy(c, v, sizeof(v));
                if (eval(lib, &e->dists[FXD_ALPHA], p->rel, NULL, v)) c[3] = v[0];
                for (int j=0;j<3;j++) c[j] *= in->tint[j];
                if (e->flags & FXF_COLOR_FADE) {
                    const float bright = fmaxf(c[0], fmaxf(c[1], c[2]));
                    c[3] *= bright < 0 ? 0 : bright > 1 ? 1 : bright;
                }
                memcpy(size, p->size, sizeof(size));
                const float size_time = e->flags & FXF_SIZE_LIFE_SECONDS ? p->age : p->rel;
                if (eval(lib, &e->dists[FXD_SIZE_LIFE], size_time, NULL, v)) {
                    if (e->flags & FXF_SIZE_LIFE_X) size[0] *= v[0];
                    if (e->flags & FXF_SIZE_LIFE_Y) size[1] *= v[1];
                    if (e->flags & FXF_SIZE_LIFE_Z) size[2] *= v[2];
                }
                if (e->flags & FXF_LIVE_SCALE)
                    for (int j = 0; j < 3; j++) size[j] *= in->scale;
                if (d->lowres) {
                    const float r = fmaxf(fabsf(size[0]), fmaxf(fabsf(size[1]), fabsf(size[2]))) * (mesh ? mesh->radius : 1.0f);
                    for (int j = 0; j < 3; j++) d->lo[j] = fminf(d->lo[j], wp[j] - r), d->hi[j] = fmaxf(d->hi[j], wp[j] + r);
                }
                if (!mesh && p->camera_offset > 0.0f) {
                    /* Not reduced by sprite size: Radio Tower's 3000-unit wind films sit ~2000 from the camera. */
                    const float clearance = camera_distance - p->camera_offset;
                    if (clearance <= 16.0f) continue;
                    const float fade = fminf(1.0f, clearance / p->camera_offset);
                    c[3] *= fade * fade;
                }
                /* Ice, cloak flash and the Bs16 puck keep premultiplied colour for the default fragment fallback. */
                if (shell && c[3] < .3333f) continue;  /* eff_shell_m's whole-mesh opacity mask */
                const float a = shell ? 1.0f : c[3] < 0 ? 0 : c[3] > 1 ? 1 : c[3];
                uint8_t col[4] = {unorm(c[0] * a, FX_COLOR_RANGE), unorm(c[1] * a, FX_COLOR_RANGE),
                                  unorm(c[2] * a, FX_COLOR_RANGE), unorm(a, 1.0f)}, col2[4] = {0, 0, 0, 0};
                float erode = 0.0f, xel_rim[3] = {1, 1, 1};
                if (trinity_xel) {
                    eval(lib, &e->dists[FXD_DYNAMIC], p->rel, NULL, xel_rim);
                    for (int j = 0; j < 3; j++) col[j] = unorm(c[j], FX_COLOR_RANGE);
                    col2[3] = unorm(xel_rim[2], 1.0f);
                } else if (ray_wave) {
                    float dyn[3] = {1, 0, 0};
                    eval(lib, &e->dists[FXD_DYNAMIC], p->rel, NULL, dyn);
                    for (int j = 0; j < 3; j++) col[j] = unorm(c[j], 8.0f);
                    col2[3] = unorm(dyn[0], 1.0f);
                } else if (ray_beam) {
                    float dyn[3] = {1, 0, 0};
                    eval(lib, &e->dists[FXD_DYNAMIC], p->rel, NULL, dyn);
                    for (int j = 0; j < 3; j++) col[j] = unorm(c[j], FX_COLOR_RANGE);
                    col[3] = unorm(dyn[1], 1.0f);
                } else if (ground_ice) {
                    /* The two ice materials share a shader; tangent-eye RGB leaves W free to select grounding. */
                    col2[3] = 255;
                } else if (e->material != FX_MAT_DEFAULT && !ice && !cloak_flash && !updraft && !bs16_puck) {
                    float dyn[3] = {1, 1, 1};
                    eval(lib, &e->dists[FXD_DYNAMIC], p->rel, NULL, dyn);
                    for (int j = 0; j < 3; j++) {
                        /* FLAME: (tex + colour) * dynamic = tex * dynamic + colour * dynamic. */
                        col[j] = unorm(e->material == FX_MAT_FLAME ? dyn[j] :
                                       e->material == FX_MAT_CUTOUT ? c[j] * c[j] * dyn[j] : c[j], FX_COLOR_RANGE);
                        col2[j] = e->material == FX_MAT_EXPLOSION ? unorm(dyn[j], 1.0f)
                                                                  : unorm(c[j] * dyn[j], FX_COLOR_RANGE);
                    }
                    if (e->material == FX_MAT_EXPLOSION) {
                        erode = dyn[0] < 0 ? 0 : dyn[0] > 1 ? 1 : dyn[0];
                        for (int j = 0; j < 3; j++) col[j] = unorm(sqrtf(fmaxf(c[j], 0.0f)), 2.0f);  /* shader: fire * col * 2 */
                    }
                }
                if (e->material == FX_MAT_ELECTRIC) {
                    for (int channel = 0; channel < 3; channel++)
                        col[channel] = unorm(sqrtf(fmaxf(c[channel] * c[3], 0.0f) / FX_ELECTRIC_RANGE), 1.0f);
                    col[3] = 255;
                }
                const float speed2 = vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2];
                const int align = (e->flags & FXF_VELOCITY_ALIGN) && speed2 > 1e-4f;
                if (mesh) {
                    float r[9], m[9];
                    rotation_matrix(p->rot[1], p->rot[2], p->rot[0], r);
                    if (align) {
                        float vr[9];
                        const float horiz = sqrtf(vel[0] * vel[0] + vel[1] * vel[1]);
                        rotation_matrix(atan2f(vel[2], horiz), atan2f(vel[1], vel[0]), 0.0f, vr);
                        mul33(m, r, vr);
                        memcpy(r, m, sizeof(m));
                    } else if (local) {
                        mul33(m, r, in->rot);
                        for (int component = 0; component < 9; component++) r[component] = m[component] / in->scale;
                    }
                    for (int j = 0; j < 3; j++)
                        for (int q = 0; q < 3; q++) m[j * 3 + q] = r[j * 3 + q] * size[j];
                    float eye[3] = {0}, eye_scale = 0.0f;
                    if (tangent_eye) {
                        // The cooked local vertex factory transforms the eye into mesh space before the tangent frame.
                        // Use one encoding scale for the whole particle to preserve interpolation across a triangle.
                        const float to[3] = {cam_pos[0] - wp[0], cam_pos[1] - wp[1], cam_pos[2] - wp[2]};
                        for (int j = 0; j < 3; j++)
                            eye[j] = (to[0] * r[3 * j] + to[1] * r[3 * j + 1] + to[2] * r[3 * j + 2]) /
                                     (fabsf(size[j]) > 1e-4f ? size[j] : copysignf(1e-4f, size[j]));
                        eye_scale = 0.99f / (sqrtf(eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2]) + mesh->radius);
                        if (instance_xel) {
                            FxXelInstance *o = &xel_batch->instances[instance_first + instance_count++];
                            for (int j = 0; j < 3; j++) {
                                o->row[j][0] = m[j];
                                o->row[j][1] = m[3 + j];
                                o->row[j][2] = m[6 + j];
                                o->row[j][3] = wp[j];
                                o->eye[j] = eye[j];
                            }
                            o->eye[3] = eye_scale;
                            memcpy(o->rim, xel_rim, sizeof(o->rim));
                            memcpy(o->color, col, sizeof(o->color));
                            memcpy(o->color2, col2, sizeof(o->color2));
                            if (!xel_span) nv += mesh->index_count; /* the stock span and budget */
                            continue;
                        }
                    }
                    const uint32_t particle_first = nv;
                    float uv_add[2] = {0, 0}, v_mul = 1.0f, u_mul = 1.0f;
                    if (e->flags & FXF_AVIATOR_WIND) {
                        const float scroll = e->scroll * in->age;
                        uv_add[1] = scroll - floorf(scroll);
                        v_mul = 2.0f;
                    } else if (e->flags & (FXF_UV_SCROLL_V | FXF_UV_SPIN)) {
                        float dyn[3] = {0, 0, 0};
                        eval(lib, &e->dists[FXD_DYNAMIC], p->rel, NULL, dyn);
                        if (e->flags & FXF_UV_SCROLL_V) {
                            uv_add[1] = e->scroll * dyn[0];
                        } else {
                            const float time = e->flags & FXF_UV_WORLD_TIME ? w->time : in->age;
                            const float u = 2.0f * time, v = 6.0f * time;
                            uv_add[0] = u - floorf(u);
                            uv_add[1] = v - floorf(v) + e->scroll * dyn[1];
                            v_mul = 2.0f;
                        }
                    } else if (e->sub_h * e->sub_v > 1) {
                        /* Shell ramps follow normalized particle life, including a randomized lifetime. */
                        const int frames = e->sub_h * e->sub_v;
                        int f = (int)(shell ? p->rel * frames : p->age * e->sub_rate);
                        if (f >= frames) f = frames - 1;
                        u_mul = 1.0f / (float)e->sub_h;
                        v_mul = 1.0f / (float)e->sub_v;
                        uv_add[0] = (float)(f % e->sub_h) * u_mul;
                        uv_add[1] = (float)(f / e->sub_h) * v_mul;
                    }
                    if (instance_mesh) {
                        FxMeshRecord *o = &mesh_batch->records[instance_first + instance_count++];
                        for (int j = 0; j < 3; j++) {
                            o->row[j][0] = m[j];
                            o->row[j][1] = m[3 + j];
                            o->row[j][2] = m[6 + j];
                            o->row[j][3] = wp[j];
                        }
                        o->uv[0] = u_mul, o->uv[1] = v_mul;
                        o->uv[2] = uv_add[0], o->uv[3] = uv_add[1];
                        memcpy(o->color, col, sizeof(o->color));
                        nv += mesh->index_count;  /* the stock span and budget, as above */
                        continue;
                    }
                    float shell_eye[3], shell_texel = 0;
                    if (shell) {
                        for (int j = 0; j < 3; j++) {
                            shell_eye[j] = 0;
                            for (int k = 0; k < 3; k++) shell_eye[j] += (cam_pos[k] - wp[k]) * r[3 * j + k];
                        }
                        shell_texel = 0.5f / lib->textures[e->texture].width;
                    }
                    if (mesh->specks) {
                        /* sqrt(1.5): a tumbling cube covers 1.5 faces on average */
                        const float half = mesh->speck_half * 1.22f * (fabsf(size[0]) + fabsf(size[1]) + fabsf(size[2])) / 3.0f;
                        static const float corners[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
                        /* The cube drew its front and back faces over each other: composite two layers. */
                        const float layer = e->blend == FX_BLEND_ADDITIVE ? 2.0f : 2.0f - col[3] / 255.0f;
                        uint8_t speck_col[4];
                        for (int j = 0; j < 4; j++) {
                            const int scaled = j < 3 && e->material != FX_MAT_DEFAULT ? col[j]
                                                                                       : (int)(col[j] * layer + 0.5f);
                            speck_col[j] = (uint8_t)(scaled > 255 ? 255 : scaled);
                        }
                        for (uint32_t q = 0; q < mesh->speck_count; q++) {
                            const float *src = mesh->specks[q];
                            float centre[3];
                            for (int j = 0; j < 3; j++)
                                centre[j] = src[0] * m[j] + src[1] * m[3 + j] + src[2] * m[6 + j] + wp[j];
                            for (int k = 0; k < 6; k++) {
                                FxVertex *o = &out[nv++];
                                for (int j = 0; j < 3; j++)
                                    o->pos[j] = centre[j] + (corners[k][0] * right[j] + corners[k][1] * up[j]) * half;
                                o->uv[0] = (corners[k][0] * 0.5f + 0.5f) * u_mul + uv_add[0];
                                o->uv[1] = (0.5f - corners[k][1] * 0.5f) * v_mul + uv_add[1];
                                memcpy(o->color, speck_col, 4);
                                memcpy(o->color2, col2, 4);
                                if (trinity_xel) speck_rim(corners[k], xel_rim, o);
                            }
                        }
                        continue;
                    }
                    /* Sphere LOD by the streak's width: the middle of its three diameters. */
                    const float sx = fabsf(size[0]), sy = fabsf(size[1]), sz = fabsf(size[2]);
                    const float middle = fmaxf(fminf(sx, sy), fminf(fmaxf(sx, sy), sz));
                    const int lod = force_lod || (mesh->lod && middle * mesh->radius * 2.0f <= FX_SPHERE_LOD_WIDTH);
                    const uint16_t *indices = lod ? mesh->lod : mesh->indices;
                    const uint16_t *reuse = lod ? mesh->lod_reuse : mesh->reuse;
                    const uint32_t count = lod ? mesh->lod_count : mesh->index_count;
                    for (uint32_t q = 0; q < count; q++) {
                        if (reuse && reuse[q] < q) {
                            out[nv++] = out[particle_first + reuse[q]];
                            continue;
                        }
                        const float *src = mesh->vertices + (size_t)indices[q] * 5;
                        FxVertex *o = &out[nv++];
                        for (int j = 0; j < 3; j++) o->pos[j] = src[0] * m[j] + src[1] * m[3 + j] + src[2] * m[6 + j] + wp[j];
                        o->uv[0] = src[3] * u_mul + uv_add[0];
                        o->uv[1] = src[4] * v_mul + uv_add[1];
                        memcpy(o->color, col, 4);
                        memcpy(o->color2, col2, 4);
                        if (tangent_eye) pack_tangent_eye(mesh->basis[indices[q]], eye, src, eye_scale, o->color2);
                        if (trinity_xel) { /* Untextured: reuse the UVs and spare eye byte for dynamic RGB. */
                            o->uv[0] = xel_rim[0];
                            o->uv[1] = xel_rim[1];
                        }
                        if (shell) {
                            const uint8_t *packed = mesh->basis[indices[q]] + 4;
                            float dot = 0, nn = 0, vv = 0;
                            for (int j = 0; j < 3; j++) {
                                const float n = (packed[j] * (2.0f / 255.0f) - 1.0f) /
                                                copysignf(fmaxf(fabsf(size[j]), 1e-4f), size[j]);
                                const float v = shell_eye[j] - src[j] * size[j];
                                dot += n * v;
                                nn += n * n;
                                vv += v * v;
                            }
                            const float facing = dot / sqrtf(fmaxf(nn * vv, 1e-8f));
                            o->uv[0] = uv_add[0] + shell_texel + (1 - fminf(1, fmaxf(0, facing))) *
                                                                   (u_mul - 2 * shell_texel);
                            o->uv[1] = uv_add[1] + v_mul * .5f;
                        }
                    }
                } else {
                    float ax[3], ay[3];
                    if (align) {
                        const float inv = 1.0f / sqrtf(speed2);
                        const float dir[3] = {vel[0] * inv, vel[1] * inv, vel[2] * inv};
                        const float to[3] = {cam_pos[0] - wp[0], cam_pos[1] - wp[1], cam_pos[2] - wp[2]};
                        float cx[3] = {dir[1] * to[2] - dir[2] * to[1], dir[2] * to[0] - dir[0] * to[2], dir[0] * to[1] - dir[1] * to[0]};
                        const float len = sqrtf(cx[0] * cx[0] + cx[1] * cx[1] + cx[2] * cx[2]);
                        for (int j = 0; j < 3; j++) {
                            ax[j] = len > 1e-4f ? cx[j] / len : right[j];
                            ay[j] = dir[j];
                        }
                    } else {
                        const float cr = cosf(p->rot[0]), sr = sinf(p->rot[0]);
                        for (int j = 0; j < 3; j++) {
                            ax[j] = right[j] * cr + up[j] * sr;
                            ay[j] = up[j] * cr - right[j] * sr;
                        }
                    }
                    const float hx = size[0] * 0.5f, hy = size[1] * 0.5f;
                    static const float corners[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
                    /* SubUV flipbook: frames left to right, top to bottom, holding the last one. */
                    float u0 = 0.0f, v0 = 0.0f, du = e->flags & FXF_UV_TILE_12 ? 12.0f : 1.0f, dv = 1.0f;
                    if (e->sub_h * e->sub_v > 1) {
                        const int frames = e->sub_h * e->sub_v;
                        int f = (int)(p->age * e->sub_rate);
                        if (f >= frames) f = frames - 1;
                        du = 1.0f / (float)e->sub_h;
                        dv = 1.0f / (float)e->sub_v;
                        u0 = (float)(f % e->sub_h) * du;
                        v0 = (float)(f / e->sub_h) * dv;
                    }
                    /* Octagon circumscribing radius 0.84 of the half size (eff_InstantDeath_circle's texture is
                       empty beyond 0.83): 42% less fill than the quad; a fan from one corner, 6 triangles. */
                    static const float octagon[18][2] = {
                        {0.909f, 0}, {0.643f, 0.643f}, {0, 0.909f},   {0.909f, 0}, {0, 0.909f}, {-0.643f, 0.643f},
                        {0.909f, 0}, {-0.643f, 0.643f}, {-0.909f, 0}, {0.909f, 0}, {-0.909f, 0}, {-0.643f, -0.643f},
                        {0.909f, 0}, {-0.643f, -0.643f}, {0, -0.909f}, {0.909f, 0}, {0, -0.909f}, {0.643f, -0.643f}};
                    int round = round_sprite;
                    float scale = 1.0f;
                    if (e->material == FX_MAT_FLAME && lib->flame_extent && e->texture >= 0 &&
                        e->sub_h * e->sub_v == 1) {
                        /* Only texels with tex.r^2.2 * alpha > 1/3 survive the cut-out: draw just their extent. */
                        const float alpha = col[3] / 255.0f;
                        if (alpha <= 0.33f) continue;
                        int step = (int)((0.99f / (3.0f * alpha) - 1.0f / 3.0f) * 24.0f);
                        step = step < 0 ? 0 : step >= FX_FLAME_STEPS ? FX_FLAME_STEPS - 1 : step;
                        const float *extent = lib->flame_extent[e->texture][step];
                        if (extent[0] < 0) continue;
                        if (extent[0] <= 0.924f && 3.314f * extent[0] * extent[0] <= 4.0f * extent[1] * extent[1]) {
                            round = 1;
                            scale = extent[0] / 0.84f;
                        } else if (!round && extent[1] < 1.0f) {
                            scale = extent[1];
                        }
                    }
                    if (e->material == FX_MAT_EXPLOSION && lib->flame_extent && e->texture >= 0 &&
                        e->sub_h * e->sub_v == 1 && lib->flame_extent[e->texture][0][0] != 2.0f) {
                        /* Cut where erode^2 <= colour2.r (gamma 2 shader); the table steps are erode^2.2 > k / 16. */
                        if (col[3] * 3 < 255) continue;
                        int step = (int)(powf(erode, 1.1f) * FX_FLAME_STEPS - 0.02f);
                        step = step < 0 ? 0 : step >= FX_FLAME_STEPS ? FX_FLAME_STEPS - 1 : step;
                        const float *extent = lib->flame_extent[e->texture][step];
                        if (extent[0] < 0) continue;
                        if (extent[0] <= 0.924f && 3.314f * extent[0] * extent[0] <= 4.0f * extent[1] * extent[1]) {
                            round = 1;
                            scale = extent[0] / 0.84f;
                        } else if (!round && extent[1] < 1.0f) {
                            scale = extent[1];
                        }
                    }
                    static const float trimmed[6][2] = {{-0.875f, -1}, {0.75f, -1}, {0.75f, 1},
                                                        {-0.875f, -1}, {0.75f, 1}, {-0.875f, 1}};
                    const float(*shape)[2] = round ? octagon : (e->flags & FXF_TRIM_U) ? trimmed : corners;
                    for (int q = 0; q < (round ? 18 : 6); q++) {
                        FxVertex *o = &out[nv++];
                        const float sx = shape[q][0] * scale, sy = shape[q][1] * scale;
                        for (int j = 0; j < 3; j++) o->pos[j] = wp[j] + ax[j] * hx * sx + ay[j] * hy * sy;
                        o->uv[0] = u0 + (sx * 0.5f + 0.5f) * du;
                        o->uv[1] = v0 + (0.5f - sy * 0.5f) * dv;
                        memcpy(o->color, col, 4);
                        memcpy(o->color2, col2, 4);
                    }
                }
            }
            d->count = xel_span ? instance_count * mesh->index_count : nv - d->first;
            if (xel_span) {
                xel_indices += d->count;
                if (xel_shared) xel_shared_left -= d->count;
            }
            if (instance_xel || instance_mesh) {
                assert(d->count == instance_count * mesh->index_count);
                if (d->count) {
                    d->instance_first = instance_first;
                    d->instance_count = instance_count;
                    *(instance_xel ? &xel_batch->count : &mesh_batch->count) = instance_first + instance_count;
                }
            }
            if (profile) profile->record(profile->data, in->system, mesh != NULL, d->count, (eligible - n) * per,
                                         (unsigned)(profile->clock_us() - profile_start));
            if (w->build_observer) w->build_observer(w, i, d->count, (eligible - n) * per, 0);
            if (d->count) nd++;
        }
    }
    *vertex_count = nv;
    return nd;
}

uint32_t fx_build(const EffectWorld *w, const float cam_pos[3], const float right[3], const float up[3], FxVertex *out,
                  uint32_t max_vertices, FxDraw *draws, uint32_t max_draws, uint32_t *vertex_count) {
    return fx_build_filtered(w, 0, 0, FX_UPDRAFT_ALL, 0, cam_pos, right, up, out, max_vertices, draws, max_draws,
                             vertex_count);
}

void fx_mesh_instances(const EffectLibrary *lib, const FxInstance *in, uint32_t emitter, const FxParticle *particles,
                       uint32_t count, FxMeshInstance *out) {
    const FxEmitter *e = &lib->emitters[lib->systems[in->system].first + emitter];
    for (uint32_t k = 0; k < count; k++) {
        const FxParticle *p = &particles[k];
        FxMeshInstance *o = &out[k];
        float v[3], size[3], r[9];
        particle_world_position(in, e, p, o->pos);
        memcpy(o->color, p->color, sizeof(o->color));
        if (eval(lib, &e->dists[FXD_COLOR], p->rel, NULL, v)) memcpy(o->color, v, sizeof(v));
        if (eval(lib, &e->dists[FXD_ALPHA], p->rel, NULL, v)) o->color[3] = v[0];
        for (int j = 0; j < 3; j++) o->color[j] *= in->tint[j];
        for (int j = 0; j < 3; j++) o->dynamic[j] = 1;
        eval(lib, &e->dists[FXD_DYNAMIC], p->rel, NULL, o->dynamic);
        memcpy(size, p->size, sizeof(size));
        if (eval(lib, &e->dists[FXD_SIZE_LIFE], e->flags & FXF_SIZE_LIFE_SECONDS ? p->age : p->rel, NULL, v)) {
            if (e->flags & FXF_SIZE_LIFE_X) size[0] *= v[0];
            if (e->flags & FXF_SIZE_LIFE_Y) size[1] *= v[1];
            if (e->flags & FXF_SIZE_LIFE_Z) size[2] *= v[2];
        }
        rotation_matrix(p->rot[1], p->rot[2], p->rot[0], r);
        if (e->flags & FXF_LOCAL) {
            mul33(o->axes, r, in->rot);
            for (int j = 0; j < 9; j++) o->axes[j] /= in->scale;
        } else memcpy(o->axes, r, sizeof(r));
        for (int j = 0; j < 9; j++) o->axes[j] *= size[j / 3];
    }
}

static uint64_t fx_offscreen(const EffectWorld *world, const Camera *camera, const View *view) {
    _Static_assert(FX_MAX_INSTANCES <= 64, "FX visibility mask must cover every instance");
    uint64_t culled = 0;
    for (int i = 0; world && world->lib && i < FX_MAX_INSTANCES; i++) {
        const FxInstance *in = &world->inst[i];
        if (in->alive && !fx_build_group_skipped(world, in) && in->cull_radius > 0.0f &&
            !view_visible(view, camera, in->origin, in->cull_radius * in->scale))
            culled |= (uint64_t)1 << i;
    }
    return culled;
}

uint32_t fx_build_scene(const EffectWorld *gameplay, const EffectWorld *scripted, const EffectWorld *ambient,
                       int prioritize_scripted, int reserved_ambient_system, int reserved_scripted_system,
                       int reserved_scripted_alternate,
                       const Camera *camera, const View *view, FxVertex *vertices,
                       uint32_t capacity, FxDraw *draws, uint32_t draw_capacity, uint32_t *vertex_count,
                       uint32_t *gameplay_draws) {
    const EffectWorld *worlds[] = {gameplay, scripted, ambient};
    const uint64_t culled[] = {fx_offscreen(gameplay, camera, view), fx_offscreen(scripted, camera, view),
                               fx_offscreen(ambient, camera, view)};
    uint32_t total = 0, count = 0;
    /* The updraft sheet shows where lift is active. Reserve its six vertices, not the rising particles. */
    const int reserve_updraft = ambient && ambient->reserve_updraft;
    if (ambient && (reserved_ambient_system || reserve_updraft))
        count = fx_build_filtered(ambient, reserved_ambient_system, 0,
                                  reserve_updraft ? FX_UPDRAFT_ONLY : FX_UPDRAFT_ALL,
                                  culled[2], camera->pos, view->right, view->up, vertices, capacity, draws,
                                  draw_capacity, &total);
    const uint32_t reserved_ambient_draws = count;
    if (scripted && (reserved_scripted_system || reserved_scripted_alternate)) {
        uint32_t added = 0;
        const uint32_t batches = fx_build_filtered(scripted, reserved_scripted_system, reserved_scripted_alternate,
                                                   FX_UPDRAFT_ALL, culled[1], camera->pos, view->right, view->up,
                                                   vertices + total, capacity - total, draws + count,
                                                   draw_capacity - count, &added);
        for (uint32_t batch = count; batch < count + batches; batch++) draws[batch].first += total;
        count += batches;
        total += added;
    }
    const uint32_t reserved_draws = count;
    const int filters[] = {0, -reserved_scripted_system, -reserved_ambient_system};
    if (gameplay_draws) *gameplay_draws = 0;
    for (unsigned pass = 0; pass < 3; pass++) {
        const unsigned world = prioritize_scripted && pass < 2 ? 1 - pass : pass;
        if (!worlds[world]) continue;
        uint32_t added = 0;
        const uint32_t batches = fx_build_filtered(worlds[world], filters[world], world == 1 ? -reserved_scripted_alternate : 0,
                                                   world == 2 && reserve_updraft ? FX_UPDRAFT_SKIP : FX_UPDRAFT_ALL,
                                                   culled[world], camera->pos, view->right, view->up,
                                                   vertices + total, capacity - total, draws + count, draw_capacity - count, &added);
        if (world == 0 && gameplay_draws) *gameplay_draws = batches;
        for (uint32_t batch = count; batch < count + batches; batch++) draws[batch].first += total;
        const uint32_t layer_start = world == 2 ? reserved_ambient_draws : reserved_draws;
        const uint32_t ranges[3][2] = {{layer_start, count}, {count, count + batches},
                                       {layer_start, count + batches}};
        for (unsigned range = 0; world != 0 && range < 3; range++)
            for (uint32_t left = ranges[range][0], end = ranges[range][1]; left + 1 < end; left++) {
                const FxDraw swap = draws[left];
                draws[left] = draws[--end];
                draws[end] = swap;
            }
        count += batches;
        total += added;
    }
    *vertex_count = total;
    return count;
}
