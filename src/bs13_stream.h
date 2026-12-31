#ifndef MN9_BS13_STREAM_H
#define MN9_BS13_STREAM_H

/* Convergence Radiation: keep the complete Cascade meshes out of the normal game FX pool. Each live convergence
   shell owns its own two emitter clocks. Both meshes are clouds of small boxes, drawn instanced: one record per
   particle, over geometry uploaded once. */
#include <stddef.h>
#include "boss_bs13.h"

enum { BS13_SHELL_EMITTERS = 2, BS13_SHELL_PARTICLES = 16 };  /* at most 7 live at once */

/* A shell's FxInstance without the unused emitter and particle slots: 5 KiB instead of 143. */
typedef struct {
    unsigned id;
    int alive;
    uint32_t count[BS13_SHELL_EMITTERS];
    uint8_t head[offsetof(FxInstance, em)];
    uint8_t emitter[BS13_SHELL_EMITTERS][offsetof(FxEmitterState, p)];
    FxParticle p[BS13_SHELL_EMITTERS][BS13_SHELL_PARTICLES];
} Bs13Shell;

typedef struct {
    const EffectLibrary *lib;
    int system;
    uint32_t rng;
    Bs13Shell shell[BS13_XELS];
    FxInstance work;  /* the shell being updated */
} Bs13Stream;

static inline void bs13_shell_unpack(const Bs13Shell *s, FxInstance *in) {
    memcpy(in, s->head, sizeof(s->head));
    for (int e = 0; e < BS13_SHELL_EMITTERS; e++) {
        memcpy(&in->em[e], s->emitter[e], sizeof(s->emitter[e]));
        memcpy(in->em[e].p, s->p[e], s->count[e] * sizeof(FxParticle));
    }
}

static inline void bs13_shell_pack(Bs13Shell *s, FxInstance *in) {
    s->alive = in->alive;
    for (int e = 0; e < BS13_SHELL_EMITTERS; e++) {
        FxEmitterState *st = &in->em[e];
        if (st->count > BS13_SHELL_PARTICLES) st->count = BS13_SHELL_PARTICLES;
        s->count[e] = st->count;
        memcpy(s->emitter[e], st, sizeof(s->emitter[e]));
        memcpy(s->p[e], st->p, st->count * sizeof(FxParticle));
    }
    memcpy(s->head, in, sizeof(s->head));
}

/* A restarted fight reuses beam IDs: forget the old shells, and replay the same particles. */
static inline void bs13_stream_reset(Bs13Stream *stream) {
    stream->rng = 12345u;
    for (int i = 0; i < BS13_XELS; i++) stream->shell[i].alive = 0;
}

static inline Bs13Stream *bs13_stream_create(const EffectLibrary *lib) {
    const int system = effects_find(lib, "bs13_beam");
    if (system < 0) return NULL;
    const FxSystem *s = &lib->systems[system];
    if (s->count != BS13_SHELL_EMITTERS) return NULL;
    const FxEmitter *mesh = &lib->emitters[s->first], *trail = mesh + 1;
    if (mesh->flags != FXF_LOCAL || trail->flags || mesh->material != FX_MAT_TRINITY_XEL || !mesh->dists[FXD_DYNAMIC].count ||
        mesh->mesh < 0 || !lib->meshes[mesh->mesh].basis ||
        trail->mesh < 0 || trail->material != FX_MAT_DEFAULT || trail->blend != FX_BLEND_ADDITIVE) return NULL;
    Bs13Stream *stream = calloc(1, sizeof(*stream));
    if (!stream) return NULL;
    stream->lib = lib;
    stream->system = system;
    bs13_stream_reset(stream);
    return stream;
}

/* context: any world over the same library. */
static inline void bs13_stream_update(Bs13Stream *stream, EffectWorld *context, const BossBs05 *b, float dt) {
    if (context->lib != stream->lib) return;
    FxInstance *in = &stream->work;
    for (int i = 0; i < BS13_XELS; i++) {
        const Bs13Xel *x = &b->d13.xels[i];
        Bs13Shell *s = &stream->shell[i];
        /* Defeated in the sweep, she still finishes it (bs13_worm_defeat). */
        const int worm = b->d13.phase == BS13_PHASE_WORM || b->d13.phase == BS13_PHASE_WORM_DEAD;
        if (!b->trinity || !worm || x->kind != BS13_XEL_BEAM) {
            s->alive = 0;
            continue;
        }
        const float pos[3] = {b->plane_x, x->y, x->z};
        if (s->alive && s->id == x->beam_id) {
            bs13_shell_unpack(s, in);
            memcpy(in->origin, pos, sizeof(in->origin));
        } else {
            /* CalcRotation measures from +Z, with the sign selected by CheckVecLR. */
            fx_instance_start(in, stream->lib, stream->system, pos, atan2f(x->dir[0], x->dir[1]));
            s->id = x->beam_id;
        }
        fx_instance_update(context, &stream->rng, in, dt);
        bs13_shell_pack(s, in);
    }
}

/* Emitter order: the opaque Xel boxes, then their additive trail. Squares follow at BS13_SQUARES + emitter. */
enum { BS13_XEL_BOXES, BS13_TRAIL_BOXES, BS13_SQUARES, BS13_PARTS = 2 * BS13_SQUARES };
enum { BS13_STREAM_INSTANCES = BS13_XELS * BS13_SHELL_PARTICLES };

/* One 20-byte stride for all parts. */
typedef union {
    struct { float pos[3]; uint8_t tangent[4], normal[4]; } box;
    struct { float pos[3], uv[2]; } trail;
    struct { float centre[3], half; uint8_t corner[4]; } square;  /* corner: x, y, shade ramp */
} Bs13BeamVertex;
_Static_assert(sizeof(Bs13BeamVertex) == 20, "beam vertex layout");

typedef struct {
    float row[3][4];     /* mesh to world */
    float turn[2];       /* squares: half-edge scale times the cosine and sine of the screen angle */
    uint8_t color[4], color2[4];
} Bs13BeamInstance;
_Static_assert(sizeof(Bs13BeamInstance) == 64, "beam instance layout");

typedef struct { uint32_t vertex, vertices, index, indices; } Bs13BeamPart;
typedef struct {
    Bs13BeamVertex *vertices;
    uint16_t *indices;
    uint32_t vertex_count, index_count;
    Bs13BeamPart part[BS13_PARTS];
    int outward;  /* every Xel triangle winds the same way: 1 / -1 along its normal, 0 mixed */
} Bs13BeamGeometry;

static inline uint32_t bs13_weld_find(uint16_t *table, uint32_t size, const void *records, size_t stride, size_t bytes,
                                      uint32_t i) {
    const uint8_t *all = records, *key = all + i * stride;
    uint32_t h = 2166136261u;
    for (size_t k = 0; k < bytes; k++) h = (h ^ key[k]) * 16777619u;
    for (h ^= h >> 15;; h++) {
        uint16_t *slot = &table[h & (size - 1)];
        if (*slot == 0xffff) *slot = (uint16_t)i;
        if (!memcmp(all + *slot * stride, key, bytes)) return *slot;
    }
}

static inline uint16_t bs13_piece_root(uint16_t *parent, uint16_t i) {
    while (parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
}

static inline void bs13_geometry_free(Bs13BeamGeometry *g) {
    free(g->vertices);
    free(g->indices);
    memset(g, 0, sizeof(*g));
}

/* The authored meshes without duplicate vertices, and one square per separate box. */
static inline int bs13_geometry_build(Bs13BeamGeometry *g, const Bs13Stream *stream) {
    enum { TABLE = 16384 };
    const EffectLibrary *lib = stream->lib;
    const FxSystem *s = &lib->systems[stream->system];
    uint32_t vertices = 0, indices = 0;
    memset(g, 0, sizeof(*g));
    for (int e = 0; e < BS13_SQUARES; e++) {
        const FxMesh *m = &lib->meshes[lib->emitters[s->first + e].mesh];
        if (m->vertex_count > TABLE / 2) return 0;
        vertices += m->vertex_count * 5;  /* at most one square per vertex */
        indices += m->index_count + m->vertex_count * 6;
    }
    g->vertices = calloc(vertices, sizeof(*g->vertices));
    g->indices = malloc(indices * sizeof(*g->indices));
    uint16_t *table = malloc(TABLE * sizeof(*table)), *remap = malloc(TABLE * sizeof(*remap));
    uint16_t *parent = malloc(TABLE * sizeof(*parent));
    float (*box)[7] = malloc(TABLE / 2 * sizeof(*box));
    const int ok = g->vertices && g->indices && table && remap && parent && box;
    int inward = 0, outward = 0;
    for (int e = 0; ok && e < BS13_SQUARES; e++) {
        const FxMesh *m = &lib->meshes[lib->emitters[s->first + e].mesh];
        const uint32_t n = m->vertex_count;
        Bs13BeamPart *part = &g->part[e];
        Bs13BeamVertex *out = g->vertices + g->vertex_count;
        *part = (Bs13BeamPart){.vertex = g->vertex_count, .index = g->index_count, .indices = m->index_count};
        memset(table, 0xff, TABLE * sizeof(*table));
        for (uint32_t i = 0; i < n; i++) {
            Bs13BeamVertex *v = &out[part->vertices];
            memcpy(v->trail.pos, m->vertices + i * 5, 5 * sizeof(float));
            if (e == BS13_XEL_BOXES) memcpy(v->box.tangent, m->basis[i], 8);
            remap[i] = (uint16_t)bs13_weld_find(table, TABLE, out, sizeof(*out), sizeof(*out), part->vertices);
            part->vertices += remap[i] == part->vertices;
        }
        for (uint32_t k = 0; k < m->index_count; k++) g->indices[g->index_count + k] = remap[m->indices[k]];
        for (uint32_t k = 0; e == BS13_XEL_BOXES && k < m->index_count; k += 3) {
            const float *a = m->vertices + m->indices[k] * 5, *b = m->vertices + m->indices[k + 1] * 5,
                        *c = m->vertices + m->indices[k + 2] * 5;
            float dot = 0;
            for (int j = 0; j < 3; j++) {
                const int x = (j + 1) % 3, y = (j + 2) % 3;
                dot += ((b[x] - a[x]) * (c[y] - a[y]) - (b[y] - a[y]) * (c[x] - a[x])) *
                       (m->basis[m->indices[k]][4 + j] * (2.0f / 255.0f) - 1.0f);
            }
            if (dot > 0) outward++;
            else inward++;
        }
        g->vertex_count += part->vertices;
        g->index_count += part->indices;

        /* Separate pieces: triangles joined through shared positions. Each one is a box. */
        memset(table, 0xff, TABLE * sizeof(*table));
        for (uint32_t i = 0; i < n; i++)
            parent[i] = (uint16_t)bs13_weld_find(table, TABLE, m->vertices, 5 * sizeof(float), 3 * sizeof(float), i);
        for (uint32_t k = 0; k < m->index_count; k += 3)
            for (int q = 1; q < 3; q++)
                parent[bs13_piece_root(parent, m->indices[k + q])] = bs13_piece_root(parent, m->indices[k]);
        uint32_t pieces = 0;
        memset(remap, 0xff, TABLE * sizeof(*remap));
        for (uint32_t k = 0; k < m->index_count; k++) {
            const uint16_t root = bs13_piece_root(parent, m->indices[k]);
            const float *p = m->vertices + m->indices[k] * 5;
            if (remap[root] == 0xffff) {
                remap[root] = (uint16_t)pieces++;
                for (int j = 0; j < 3; j++) box[remap[root]][j] = box[remap[root]][3 + j] = p[j];
            }
            float *b = box[remap[root]];
            for (int j = 0; j < 3; j++) b[j] = fminf(b[j], p[j]), b[3 + j] = fmaxf(b[3 + j], p[j]);
        }
        /* A stride near the golden section spreads any prefix of the list over the whole cloud. */
        uint32_t stride = (uint32_t)(pieces * .618f) | 1;
        for (uint32_t d = 3; d <= stride; d += 2) if (!(pieces % d) && !(stride % d)) stride += 2, d = 1;
        if (!(pieces & 1) && !(stride & 1)) stride++;
        part = &g->part[BS13_SQUARES + e];
        *part = (Bs13BeamPart){.vertex = g->vertex_count, .vertices = pieces * 4, .index = g->index_count,
                               .indices = pieces * 6};
        for (uint32_t i = 0; i < pieces; i++) {
            const float *b = box[(uint64_t)i * stride % pieces];
            const float half = .5f * cbrtf((b[3] - b[0]) * (b[4] - b[1]) * (b[5] - b[2]));
            for (unsigned q = 0; q < 4; q++) {
                Bs13BeamVertex *v = &g->vertices[g->vertex_count + i * 4 + q];
                for (int j = 0; j < 3; j++) v->square.centre[j] = .5f * (b[j] + b[3 + j]);
                v->square.half = half;
                const unsigned x = q & 1, y = q >> 1, turn = i & 3;
                v->square.corner[0] = x ? 255 : 0;
                v->square.corner[1] = y ? 255 : 0;
                v->square.corner[2] = (turn & 1 ? x : y) ^ (turn >> 1) ? 255 : 0;
            }
            static const uint8_t quad[6] = {0, 1, 2, 2, 1, 3};
            for (int q = 0; q < 6; q++) g->indices[g->index_count + i * 6 + q] = (uint16_t)(i * 4 + quad[q]);
        }
        g->vertex_count += part->vertices;
        g->index_count += part->indices;
    }
    free(table);
    free(remap);
    free(parent);
    free(box);
    g->outward = !inward ? 1 : !outward ? -1 : 0;
    if (!ok) bs13_geometry_free(g);
    return ok;
}

static inline uint8_t bs13_unorm(float v) { return (uint8_t)(v <= 0 ? 0 : v >= 1 ? 255 : v * 255.0f + .5f); }

/* What one square stands for: the box's visible faces. eye: unit view direction in mesh space. The mesh's normals are
   smoothed across the box corners, so even a face seen head-on has bright rims; the two fits below are averages over
   the authored triangles (part of a face kept by the opacity mask, and its mean position on the colour ramp). */
/* Returns the square's half-edge scale. */
static inline float bs13_square_shade(const float eye[3], const float base[3], const float rim[3], Bs13BeamInstance *o) {
    float area = 0, mean[3] = {0}, front[3] = {0}, best = -1;
    for (int k = 0; k < 3; k++) {
        const float a = fminf(1, fabsf(eye[k])), kept = a * fminf(1, .44f + .66f * a);
        const float ramp = .105f * (1 - powf(a, 1.3f));
        float color[3];
        for (int j = 0; j < 3; j++) {
            color[j] = fminf(1, sqrtf(fmaxf(0, base[j] + (rim[j] - base[j]) * ramp)));
            mean[j] += color[j] * kept;
        }
        area += kept;
        if (a > best) best = a, memcpy(front, color, sizeof(front));
    }
    for (int j = 0; j < 3; j++) {
        /* A ramp from the front face to the side faces keeps the mean. */
        o->color[j] = bs13_unorm(front[j]);
        o->color2[j] = bs13_unorm(2 * mean[j] / area - front[j]);
    }
    return sqrtf(area);
}

/* Instance records of one emitter, off-screen particles skipped. */
static inline uint32_t bs13_stream_instances(Bs13Stream *stream, const Camera *cam, const View *view, int part,
                                             Bs13BeamInstance *out, uint32_t capacity) {
    const int emitter = part % BS13_SQUARES, squares = part >= BS13_SQUARES;
    const EffectLibrary *lib = stream->lib;
    const FxMesh *mesh = &lib->meshes[lib->emitters[lib->systems[stream->system].first + emitter].mesh];
    uint32_t n = 0;
    for (int i = 0; i < BS13_XELS; i++) {
        const Bs13Shell *shell = &stream->shell[i];
        if (!shell->alive) continue;
        FxMeshInstance live[BS13_SHELL_PARTICLES];
        memcpy(&stream->work, shell->head, sizeof(shell->head));
        const uint32_t count = shell->count[emitter];
        fx_mesh_instances(lib, &stream->work, (uint32_t)emitter, shell->p[emitter], count, live);
        for (uint32_t k = 0; k < count && n < capacity; k++) {
            const FxMeshInstance *p = &live[k];
            const float *m = p->axes;
            const float size = sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
            if (!(size > 0) || !view_visible(view, cam, p->pos, mesh->radius * size)) continue;
            Bs13BeamInstance *o = &out[n++];
            *o = (Bs13BeamInstance){0};
            for (int j = 0; j < 3; j++) {
                for (int q = 0; q < 3; q++) o->row[j][q] = m[q * 3 + j];
                o->row[j][3] = p->pos[j];
            }
            float eye[3], length = 0;
            for (int q = 0; q < 3; q++) {
                eye[q] = 0;
                for (int j = 0; j < 3; j++) eye[q] += (cam->pos[j] - p->pos[j]) * m[q * 3 + j];
                length += eye[q] * eye[q];
            }
            for (int q = 0; q < 3; q++) eye[q] /= sqrtf(fmaxf(length, 1e-12f));
            float square = 0;
            if (emitter == BS13_TRAIL_BOXES) {
                /* Additive and unculled: a box covers its outline twice, front and back. */
                const float a = p->color[3] < 0 ? 0 : p->color[3] > 1 ? 1 : p->color[3], layers = squares ? 2 : 1;
                for (int j = 0; j < 3; j++) o->color[j] = bs13_unorm(p->color[j] * a * layers / FX_COLOR_RANGE);
                o->color[3] = bs13_unorm(a);
                memcpy(o->color2, o->color, 4);
                square = sqrtf(fabsf(eye[0]) + fabsf(eye[1]) + fabsf(eye[2]));
            } else if (squares) {
                square = bs13_square_shade(eye, p->color, p->dynamic, o);
            } else {
                for (int j = 0; j < 3; j++) {
                    o->color[j] = bs13_unorm(p->color[j] / FX_COLOR_RANGE);
                    o->color2[j] = bs13_unorm(p->dynamic[j] / 8.0f);
                }
            }
            if (squares) {  /* turned like the box edge that lies flattest on the screen */
                int flat = 0;
                for (int q = 1; q < 3; q++) if (fabsf(eye[q]) < fabsf(eye[flat])) flat = q;
                const float *axis = m + flat * 3;
                const float x = axis[0] * view->right[0] + axis[1] * view->right[1] + axis[2] * view->right[2];
                const float y = axis[0] * view->up[0] + axis[1] * view->up[1] + axis[2] * view->up[2];
                const float scale = square * size / sqrtf(fmaxf(x * x + y * y, 1e-12f));
                o->turn[0] = x * scale;
                o->turn[1] = y * scale;
            }
        }
    }
    return n;
}
#endif
