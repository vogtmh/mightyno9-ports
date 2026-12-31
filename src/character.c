#include "character.h"

#include "file_io.h"
#include "trinity_shader.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__ARM_NEON) && (!defined(MN9_SCALAR_SKIN) || defined(MN9_FAST_LIGHTING))
#include <arm_neon.h>
#endif

#define MAX_BONES 128

static CharacterProfile *active_profile;
static CharacterProfileClock profile_clock;

void character_profile_set(CharacterProfile *profile, CharacterProfileClock clock) {
    active_profile = clock ? profile : NULL;
    profile_clock = clock;
}

static int read_all(const char *path, uint8_t **out, size_t *size) {
    *out = file_read_all(path, size);
    return *out ? 0 : -1;
}

/* Inverse of a row-vector affine 4x3 matrix. */
static int invert43(float out[12], const float m[12]) {
    const float d = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) +
                    m[2] * (m[3] * m[7] - m[4] * m[6]);
    if (!(fabsf(d) > 1e-12f)) return 0;
    out[0] = (m[4] * m[8] - m[5] * m[7]) / d; out[1] = (m[2] * m[7] - m[1] * m[8]) / d; out[2] = (m[1] * m[5] - m[2] * m[4]) / d;
    out[3] = (m[5] * m[6] - m[3] * m[8]) / d; out[4] = (m[0] * m[8] - m[2] * m[6]) / d; out[5] = (m[2] * m[3] - m[0] * m[5]) / d;
    out[6] = (m[3] * m[7] - m[4] * m[6]) / d; out[7] = (m[1] * m[6] - m[0] * m[7]) / d; out[8] = (m[0] * m[4] - m[1] * m[3]) / d;
    for (int j = 0; j < 3; j++) out[9 + j] = -(m[9] * out[j] + m[10] * out[3 + j] + m[11] * out[6 + j]);
    return 1;
}

static void mul43(float out[12], const float a[12], const float b[12]);

/* MN9m: SkelMirrorTable as (source bone, mirror axis, flip axis, 0) per bone. Mirrored bone i's component transform is
   the source's with the flip-axis row and the mirror-axis column negated (FMatrix::Mirror), so the skin matrix is
   inv_bind[i] * flip(bind[source]) * skin[source] * mirror; the constant first factor is kept per bone. */
static const uint8_t *parse_mirror(Character *c, const uint8_t *p, const uint8_t *end) {
    uint32_t header[3];
    if ((size_t)(end - p) < 12) return NULL;
    memcpy(header, p, 12);
    if (memcmp(header, "MN9m", 4) || header[1] != 1 || header[2] != c->bone_count ||
        (size_t)(end - p - 12) < (size_t)header[2] * 4) return NULL;
    const uint8_t *table = p + 12;
    c->mirror = calloc(c->bone_count, sizeof(*c->mirror));
    if (!c->mirror) return NULL;
    for (uint32_t i = 0; i < c->bone_count; i++) {
        const uint8_t *e = table + i * 4;
        float bind[12];
        if (e[1] > 2 || e[2] > 2) return NULL;
        if (e[0] == 255 && i > 0) continue;  /* a separate component: follows its (mirrored) parent bone */
        if (e[0] >= c->bone_count || !invert43(bind, c->inv_bind[e[0]])) return NULL;
        for (int col = 0; col < 3; col++) bind[e[2] * 3 + col] = -bind[e[2] * 3 + col];
        mul43(c->mirror[i], c->inv_bind[i], bind);
    }
    c->mirror_table = table;
    return table + (size_t)c->bone_count * 4;
}

/* Exported meshes repeat identical vertices; skinning each copy is wasted work. Only vertices used by exactly the same
   sections merge, so per-section vertex ranges and edits (eye UV offsets) stay valid. Order is preserved. */
static void weld_vertices(Character *c) {
    const uint32_t count = c->vertex_count;
    if (count < 2 || c->section_count > 32) return;
    uint32_t size = 1;
    while (size < count * 2) size <<= 1;
    uint32_t *mask = calloc(count, sizeof(*mask)), *remap = malloc(count * sizeof(*remap));
    uint32_t *table = malloc(size * sizeof(*table));
    if (!mask || !remap || !table) {
        free(mask);
        free(remap);
        free(table);
        return;
    }
    memset(table, 0xff, size * sizeof(*table));
    for (uint32_t s = 0; s < c->section_count; s++)
        for (uint32_t i = c->sections[s].first; i < c->sections[s].first + c->sections[s].count; i++)
            mask[c->indices[i]] |= 1u << s;
    CharVertex *vertices = (CharVertex *)c->vertices;
    int8_t (*normals)[4] = (int8_t (*)[4])c->normals;
    uint32_t kept = 0;
    for (uint32_t v = 0; v < count; v++) {
        const uint32_t m = mask[v];
        uint32_t hash = 2166136261u ^ m;
        const uint8_t *bytes = (const uint8_t *)&vertices[v];
        for (size_t k = 0; k < sizeof(CharVertex); k++) hash = (hash ^ bytes[k]) * 16777619u;
        for (int k = 0; normals && k < 4; k++) hash = (hash ^ (uint8_t)normals[v][k]) * 16777619u;
        uint32_t slot = hash & (size - 1);
        for (; table[slot] != UINT32_MAX; slot = (slot + 1) & (size - 1)) {
            const uint32_t other = table[slot];
            if (mask[other] == m && !memcmp(&vertices[other], &vertices[v], sizeof(CharVertex)) &&
                (!normals || !memcmp(normals[other], normals[v], 4))) break;
        }
        if (table[slot] != UINT32_MAX) {
            remap[v] = table[slot];
            continue;
        }
        vertices[kept] = vertices[v];
        if (normals) memcpy(normals[kept], normals[v], 4);
        mask[kept] = m;
        table[slot] = remap[v] = kept++;
    }
    uint16_t *indices = (uint16_t *)c->indices;
    for (uint32_t i = 0; i < c->index_count; i++) indices[i] = (uint16_t)remap[indices[i]];
    c->vertex_count = kept;
    free(mask);
    free(remap);
    free(table);
}

static const uint8_t *trinity_texel(const LevelTexture *t, int x, int y) {
    const int w = t->width, h = t->height;
    if (t->flags & LEVEL_TEXTURE_CLAMP) {
        x = x < 0 ? 0 : x >= w ? w - 1 : x;
        y = y < 0 ? 0 : y >= h ? h - 1 : y;
    } else x = (x % w + w) % w, y = (y % h + h) % h;
    return t->data + ((size_t)y * w + x) * 4;
}

/* Whether every texel bilinear filtering can read inside the triangle passes the cutoff, whatever the noise adds. */
static int trinity_triangle_solid(const Character *c, const CharTrinityLook *look, const uint16_t *triangle) {
    const LevelTexture *mask = &c->textures[look->maps[0]];
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (int k = 0; k < 3; k++)
        for (int j = 0; j < 2; j++) {
            const float at = c->vertices[triangle[k]].uv[j] * (float)(j ? mask->height : mask->width) - 0.5f;
            lo[j] = fminf(lo[j], at);
            hi[j] = fmaxf(hi[j], at);
        }
    if (!(hi[0] - lo[0] <= mask->width && hi[1] - lo[1] <= mask->height && fabsf(lo[0]) < 1e6f && fabsf(lo[1]) < 1e6f)) return 0;
    int first = 255, second = 510;
    for (int y = (int)floorf(lo[1]); y <= (int)floorf(hi[1]) + 1; y++)
        for (int x = (int)floorf(lo[0]); x <= (int)floorf(hi[0]) + 1; x++) {
            const uint8_t *m = trinity_texel(mask, x, y);
            const int a = look->kind == CHAR_TRINITY_WURM_SPHERE ? m[2] : m[0], b = m[1] + m[3];
            first = a < first ? a : first;
            second = b < second ? b : second;
        }
    /* The shaders' cutoffs (.05 and .2) plus rounding. */
    return look->kind == CHAR_TRINITY_WURM_SPHERE ? first >= 16 : first >= 54 || second >= 54;
}

/* The sub-mask and its grade cancel out: (1, 0) everywhere, looked up as white. */
static int trinity_plain(const Character *c, const CharTrinityLook *look) {
    const LevelTexture *mask = &c->textures[look->maps[5]], *grade = &c->textures[look->maps[6]];
    if (mask->format != TEX_RGBA8 || grade->format != TEX_RGBA8 || !(grade->flags & LEVEL_TEXTURE_CLAMP)) return 0;
    for (uint32_t i = 0; i < (uint32_t)mask->width * mask->height; i++)
        if (mask->data[i * 4] != 255 || mask->data[i * 4 + 1]) return 0;
    const uint8_t *white = grade->data + ((size_t)grade->width - 1) * 4;
    return white[0] == 255 && white[1] == 255 && white[2] == 255;
}

/* Picks each Trinity section's program, sorts its solid triangles first and drops the unread channels of the noise maps. */
static void prepare_trinity(Character *c) {
    uint8_t *use = NULL;  /* per texture: 1 = only red is read, 2 = anything else */
    for (uint32_t s = 0; s < c->section_count; s++) {
        CharSection *cs = &c->sections[s];
        const CharTrinityLook *look = &cs->trinity;
        if (!look->kind || (cs->flags & CHAR_EYE)) continue;
        if (!use && !(use = calloc(c->texture_count + 1, 1))) return;
        const int body = look->kind == CHAR_TRINITY_BODY || look->kind == CHAR_TRINITY_BODY_NO_RIM;
        const int plain = body && trinity_plain(c, look);
        if (look->kind == CHAR_TRINITY_PETAL) continue;
        cs->trinity_fast = 1 + (look->kind == CHAR_TRINITY_BODY ? plain ? TRINITY_FAST_PLAIN : TRINITY_FAST_BODY :
                                look->kind == CHAR_TRINITY_BODY_NO_RIM ? plain ? TRINITY_FAST_FLAT : -1 :
                                look->kind == CHAR_TRINITY_EYE ? TRINITY_FAST_EYE :
                                look->kind == CHAR_TRINITY_WURM_SPHERE ? TRINITY_FAST_SPHERE :
                                look->kind == CHAR_TRINITY_FOOT_INNER ? TRINITY_FAST_FOOT_INNER : TRINITY_FAST_FOOT_OUTER);
        const LevelTexture *mask = &c->textures[look->maps[0]];
        if (!cs->trinity_fast || !(TRINITY_SOLID_KINDS >> (cs->trinity_fast - 1) & 1u) || mask->format != TEX_RGBA8 ||
            mask->mips != 1 || cs->count % 3) continue;
        uint16_t *indices = (uint16_t *)c->indices + cs->first, *rest = malloc(cs->count * sizeof(*rest) + 1);
        if (!rest) continue;
        uint32_t kept = 0, others = 0;
        for (uint32_t i = 0; i < cs->count; i += 3) {
            const uint16_t triangle[3] = {indices[i], indices[i + 1], indices[i + 2]};
            const int solid = trinity_triangle_solid(c, look, triangle);
            memcpy(solid ? indices + kept : rest + others, triangle, sizeof(triangle));
            if (solid) kept += 3;
            else others += 3;
        }
        memcpy(indices + kept, rest, others * sizeof(*rest));
        free(rest);
        cs->solid = kept;
    }
    if (!use) return;
    for (uint32_t s = 0; s < c->section_count; s++) {
        const CharSection *cs = &c->sections[s];
        const uint32_t kind = cs->trinity.kind;
        const int32_t plain[] = {cs->diffuse, cs->dash, cs->shade <= -2 ? -2 - cs->shade : cs->shade};
        for (int j = 0; j < 3; j++) if (plain[j] >= 0 && (uint32_t)plain[j] < c->texture_count) use[plain[j]] |= 2;
        /* t3 of the feet is the packed set's partner: only its red is read. t1 there holds four different noises. */
        const unsigned red = kind == CHAR_TRINITY_PETAL ? 2u : kind == CHAR_TRINITY_WURM_SPHERE ? 6u : kind >= CHAR_TRINITY_FOOT_INNER ? 8u : 14u;
        for (int j = 0; kind && j < (kind == CHAR_TRINITY_EYE ? 5 : 7); j++) use[cs->trinity.maps[j]] |= red >> j & 1u ? 1 : 2;
    }
    for (uint32_t t = 0; t < c->texture_count; t++) {
        LevelTexture *texture = &c->textures[t];
        if (use[t] != 1 || texture->format != TEX_RGBA8 || texture->mips != 1) continue;
        uint8_t *data = (uint8_t *)texture->data;
        const uint32_t texels = (uint32_t)texture->width * texture->height;
        for (uint32_t i = 0; i < texels; i++) data[i] = data[i * 4];
        texture->format = TEX_L8;
        texture->size = texels;
    }
    free(use);
}

int character_load(Character *c, const char *path, char *error, size_t error_size) {
    memset(c, 0, sizeof(*c));
    size_t size = 0;
    if (read_all(path, &c->blob, &size) != 0) {
        snprintf(error, error_size, "cannot read %s", path);
        return -1;
    }
    c->blob_size = size;
    const uint8_t *p = c->blob, *end = c->blob + size;
    uint32_t h[9];
    if (size < sizeof(h)) goto corrupt;
    memcpy(h, p, sizeof(h));
    p += sizeof(h);
    if (memcmp(h, "MN9C", 4) != 0 || h[1] < 3 || h[1] > 5 || h[2] > MAX_BONES || h[8] > 64) goto corrupt;
    c->bone_count = h[2];
    c->vertex_count = h[3];
    c->index_count = h[4];
    c->section_count = h[5];
    c->texture_count = h[6];
    c->clip_count = h[7];
    c->socket_count = h[8];
    c->parents = calloc(c->bone_count, sizeof(int32_t));
    c->inv_bind = calloc(c->bone_count, sizeof(*c->inv_bind));
    c->sections = calloc(c->section_count + 1, sizeof(CharSection));
    c->textures = calloc(c->texture_count + 1, sizeof(LevelTexture));
    c->clips = calloc(c->clip_count + 1, sizeof(CharClip));
    c->sockets = calloc(c->socket_count + 1, sizeof(CharSocket));
    if (!c->parents || !c->inv_bind || !c->sections || !c->textures || !c->clips || !c->sockets) goto corrupt;
    if ((size_t)(end - p) < c->bone_count * 52u) goto corrupt;
    for (uint32_t b = 0; b < c->bone_count; b++) {
        memcpy(&c->parents[b], p, 4);
        memcpy(c->inv_bind[b], p + 4, 48);
        if (c->parents[b] < 0 || (b > 0 && (uint32_t)c->parents[b] >= b)) c->parents[b] = 0;
        p += 52;
    }
    const size_t vbytes = (size_t)c->vertex_count * sizeof(CharVertex), ibytes = (size_t)c->index_count * 2;
    if ((size_t)(end - p) < vbytes + ibytes + 4 + (size_t)c->section_count * 20) goto corrupt;
    c->vertices = (const CharVertex *)p;
    p += vbytes;
    c->indices = (const uint16_t *)p;
    p += ibytes + ibytes % 4;
    for (uint32_t s = 0; s < c->section_count; s++) {
        memcpy(&c->sections[s], p, 20);
        p += 20;
        if (c->sections[s].first + c->sections[s].count > c->index_count) goto corrupt;
        if (c->sections[s].diffuse >= (int32_t)c->texture_count) c->sections[s].diffuse = -1;
        if (c->sections[s].dash >= (int32_t)c->texture_count) c->sections[s].dash = -1;
        c->sections[s].shade = -1;
    }
    if (h[1] >= 4) {
        const size_t nbytes = (size_t)c->vertex_count * 4, sbytes = h[1] >= 5 ? 36 : 16;
        if ((size_t)(end - p) < nbytes + 12 + (size_t)c->section_count * sbytes) goto corrupt;
        c->normals = (const int8_t (*)[4])p;
        p += nbytes;
        memcpy(c->to_light, p, 12);
        p += 12;
        for (uint32_t s = 0; s < c->section_count; s++) {
            CharSection *cs = &c->sections[s];
            memcpy(&cs->shade, p, 4);
            memcpy(cs->rim, p + 4, 12);
            if (h[1] >= 5) {
                memcpy(cs->photon, p + 16, 12);
                memcpy(cs->pulse, p + 28, 8);
            }
            p += sbytes;
            if (cs->shade >= (int32_t)c->texture_count) cs->shade = -1;
        }
    }
    const uint8_t *const texture_records = p;
    for (uint32_t t = 0; t < c->texture_count; t++) {
        const size_t n = level_read_texture(&c->textures[t], p, (size_t)(end - p));
        if (!n) goto corrupt;
        p += n;
    }
    c->texture_bytes = (size_t)(p - texture_records);
    for (uint32_t k = 0; k < c->clip_count; k++) {
        CharClip *clip = &c->clips[k];
        if ((size_t)(end - p) < 40) goto corrupt;
        memcpy(clip->name, p, 32);
        clip->name[31] = 0;
        memcpy(&clip->frames, p + 32, 4);
        memcpy(&clip->rate, p + 36, 4);
        p += 40;
        const size_t bytes = (size_t)clip->frames * c->bone_count * 7 * 4;
        if (!clip->frames || (size_t)(end - p) < bytes) goto corrupt;
        clip->data = (const float *)p;
        p += bytes;
    }
    for (uint32_t k = 0; k < c->socket_count; k++) {
        if ((size_t)(end - p) < 32) goto corrupt;
        memcpy(&c->sockets[k], p, 32);
        c->sockets[k].name[15] = 0;
        if (c->sockets[k].bone >= c->bone_count) goto corrupt;
        p += 32;
    }
    if ((size_t)(end - p) < c->bone_count) goto corrupt;
    c->bone_flags = p;
    {
        const size_t tail = ((size_t)(p - c->blob) + c->bone_count + 3u) & ~(size_t)3u;
        c->extra = tail < size ? c->blob + tail : NULL;
        c->extra_size = tail < size ? size - tail : 0;
    }
    if (c->extra_size >= 4 && !memcmp(c->extra, "MN9m", 4)) {
        const uint8_t *next = parse_mirror(c, c->extra, end);
        if (!next) goto corrupt;
        c->extra = next < end ? next : NULL;
        c->extra_size = next < end ? (size_t)(end - next) : 0;
    }
    if (c->extra_size >= 8 && !memcmp(c->extra, "MN9T", 4)) {
        uint32_t count;
        memcpy(&count, c->extra + 4, 4);
        p = c->extra + 8;
        if (count > c->section_count || count > (size_t)(end - p) / 40) goto corrupt;
        for (uint32_t i = 0; i < count; i++, p += 40) {
            uint32_t index;
            CharTrinityLook t;
            memcpy(&index, p, 4);
            memcpy(&t, p + 4, sizeof(t));
            if (index >= c->section_count || c->sections[index].trinity.kind || t.kind < CHAR_TRINITY_BODY ||
                t.kind > CHAR_TRINITY_PETAL || !isfinite(t.alpha) || t.alpha < 0) goto corrupt;
            for (int j = 0; j < (t.kind == CHAR_TRINITY_EYE ? 5 : 7); j++)
                if (t.maps[j] < 0 || (uint32_t)t.maps[j] >= c->texture_count) goto corrupt;
            c->sections[index].trinity = t;
        }
        c->extra = p < end ? p : NULL;
        c->extra_size = (size_t)(end - p);
    }
    if (c->extra_size >= 4 && !memcmp(c->extra, "MN9s", 4)) {
        uint32_t version, count;
        if (c->extra_size < 12) goto corrupt;
        memcpy(&version, c->extra+4, 4); memcpy(&count, c->extra+8, 4);
        if (version != 1) goto corrupt;
        const uint8_t *scale = c->extra+12;
        for (uint32_t record = 0; record < count; record++) {
            uint32_t header[3];
            if ((size_t)(end-scale) < 12) goto corrupt;
            memcpy(header, scale, 12); scale += 12;
            if (header[0] >= c->clip_count || header[1] >= c->bone_count || !header[2] ||
                header[2] != c->clips[header[0]].frames || header[2] > (size_t)(end-scale)/12) goto corrupt;
            for (size_t value = 0; value < (size_t)header[2]*3; value++) {
                uint32_t bits;
                memcpy(&bits, scale+value*4, 4);
                if ((bits & 0x7f800000u) == 0x7f800000u) goto corrupt;
            }
            scale += (size_t)header[2]*12;
        }
        if (scale != end && !((size_t)(end - scale) >= 4 && !memcmp(scale, "MN9m", 4) &&
                              (scale = parse_mirror(c, scale, end)) != NULL)) goto corrupt;
        if (scale != end) goto corrupt;
    }
    for (uint32_t i = 0; i < c->index_count; i++)
        if (c->indices[i] >= c->vertex_count) goto corrupt;
    weld_vertices(c);
    prepare_trinity(c);
    c->unlit = 1;
    for (uint32_t s = 0; s < c->section_count; s++) {
        CharSection *cs = &c->sections[s];
        if (cs->shade >= 0 || cs->trinity.kind) c->unlit = 0;
        cs->vertex_first = cs->count ? c->vertex_count : 0;
        cs->vertex_end = 0;
        for (uint32_t i = cs->first; i < cs->first + cs->count; i++) {
            if (c->indices[i] < cs->vertex_first) cs->vertex_first = c->indices[i];
            if (c->indices[i] + 1u > cs->vertex_end) cs->vertex_end = c->indices[i] + 1u;
        }
        c->body_flags |= cs->flags & CHAR_BODY_MASK;
    }
    return 0;
corrupt:
    snprintf(error, error_size, "%s is not a valid character file; re-run tools/export_character.py", path);
    character_free(c);
    return -1;
}

static const void *blob_move(const void *p, const uint8_t *old, size_t start, size_t end, size_t size, uint8_t *blob) {
    const uint8_t *b = p;
    if (!b || b < old || b >= old + size) return p;
    const size_t at = (size_t)(b - old);
    return blob + (at < start ? at : at - (end - start));
}

int character_release_textures(Character *c) {
    if (!c->blob || !c->texture_count || !c->textures[0].data) return 0;
    const size_t blob_size = c->blob_size;
    const size_t start = (size_t)(c->textures[0].data - c->blob) - 16;
    const size_t end = start + c->texture_bytes;
    uint8_t *blob = malloc(blob_size - (end - start) + 1);
    if (!blob) return -1;
    memcpy(blob, c->blob, start);
    memcpy(blob + start, c->blob + end, blob_size - end);
    const uint8_t *old = c->blob;
#define MOVE(p) (p) = blob_move((p), old, start, end, blob_size, blob)
    MOVE(c->vertices);
    MOVE(c->normals);
    MOVE(c->indices);
    MOVE(c->bone_flags);
    MOVE(c->extra);
    MOVE(c->mirror_table);
    for (uint32_t k = 0; k < c->clip_count; k++) MOVE(c->clips[k].data);
#undef MOVE
    for (uint32_t t = 0; t < c->texture_count; t++) c->textures[t].data = NULL;
    free(c->blob);
    c->blob = blob;
    c->blob_size = blob_size - (end - start);
    return 0;
}

void character_free(Character *c) {
    free(c->parents);
    free(c->inv_bind);
    free(c->sections);
    free(c->textures);
    free(c->clips);
    free(c->sockets);
    free(c->mirror);
    free(c->blob);
    memset(c, 0, sizeof(*c));
}

int character_clip(const Character *c, const char *name) {
    for (uint32_t k = 0; k < c->clip_count; k++)
        if (!strcmp(c->clips[k].name, name)) return (int)k;
    return -1;
}

float character_clip_length(const Character *c, int clip) {
    if (clip < 0 || (uint32_t)clip >= c->clip_count) return 0;
    const CharClip *k = &c->clips[clip];
    return k->frames > 1 ? (float)(k->frames - 1) / k->rate : 0.0f;
}

/* Bone-local quat+pos of one layer at its time. */
static void sample(const Character *c, const AnimLayer *l, float (*out)[7]) {
    const CharClip *k = &c->clips[l->clip];
    float f = l->time * k->rate;
    const float last = (float)(k->frames - 1);
    if (k->frames < 2) f = 0;
    else if (l->loop) f = fmodf(f, last) + (f < 0 ? last : 0);
    else f = f < 0 ? 0 : f > last ? last : f;
    const uint32_t i0 = (uint32_t)f, i1 = i0 + 1 < k->frames ? i0 + 1 : i0;
    const float a = f - (float)i0;
    const float *p0 = k->data + (size_t)i0 * c->bone_count * 7, *p1 = k->data + (size_t)i1 * c->bone_count * 7;
    for (uint32_t b = 0; b < c->bone_count; b++) {
        const float *x = p0 + b * 7, *y = p1 + b * 7;
        const float s = x[0] * y[0] + x[1] * y[1] + x[2] * y[2] + x[3] * y[3] < 0 ? -a : a;
        for (int j = 0; j < 4; j++) out[b][j] = x[j] * (1 - a) + y[j] * s;
        for (int j = 4; j < 7; j++) out[b][j] = x[j] * (1 - a) + y[j] * a;
    }
}

/* UE3 FQuatRotationTranslationMatrix, row vectors: 3x3 rotation then translation row. */
static void quat_pos_matrix(const float *qp, float m[12]) {
    float x = qp[0], y = qp[1], z = qp[2], w = qp[3];
    const float n = sqrtf(x * x + y * y + z * z + w * w);
    if (n > 0) x /= n, y /= n, z /= n, w /= n;
    m[0] = 1 - 2 * (y * y + z * z); m[1] = 2 * (x * y + w * z);     m[2] = 2 * (x * z - w * y);
    m[3] = 2 * (x * y - w * z);     m[4] = 1 - 2 * (x * x + z * z); m[5] = 2 * (y * z + w * x);
    m[6] = 2 * (x * z + w * y);     m[7] = 2 * (y * z - w * x);     m[8] = 1 - 2 * (x * x + y * y);
    m[9] = qp[4]; m[10] = qp[5]; m[11] = qp[6];
}

/* out = a * b for row-vector affine 4x3 matrices. */
static void mul43(float out[12], const float a[12], const float b[12]) {
    float r[12];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++)
            r[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j] + (i == 3 ? b[9 + j] : 0);
    memcpy(out, r, sizeof(r));
}

static int pose_scales(const Character *c, const AnimLayer *layer, float (*scales)[3]) {
    for (uint32_t i = 0; i < c->bone_count; i++) for (int axis = 0; axis < 3; axis++) scales[i][axis] = 1;
    if (!layer || layer->clip < 0 || (uint32_t)layer->clip >= c->clip_count || !c->extra || c->extra_size < 12 ||
        memcmp(c->extra, "MN9s", 4)) return 0;
    uint32_t version, count;
    memcpy(&version, c->extra + 4, 4); memcpy(&count, c->extra + 8, 4);
    if (version != 1) return 0;
    int found = 0;
    const uint8_t *p = c->extra + 12, *end = c->extra + c->extra_size;
    for (uint32_t record = 0; record < count; record++) {
        uint32_t header[3];
        if ((size_t)(end-p) < 12) return found;
        memcpy(header, p, 12); p += 12;
        const uint32_t clip = header[0], bone = header[1], frames = header[2];
        if (!frames || frames > (size_t)(end-p)/12 || bone >= c->bone_count || clip >= c->clip_count ||
            frames != c->clips[clip].frames) return found;
        if (clip == (uint32_t)layer->clip) {
            found = 1;
            const float last = (float)(frames-1);
            float frame = layer->time * c->clips[clip].rate;
            if (layer->loop && last > 0) { frame = fmodf(frame, last); if (frame < 0) frame += last; }
            else frame = fmaxf(0, fminf(last, frame));
            const uint32_t first = (uint32_t)frame, next = first+1 < frames ? first+1 : first;
            float a[3], b[3];
            memcpy(a, p+first*12, 12); memcpy(b, p+next*12, 12);
            for (int axis = 0; axis < 3; axis++) scales[bone][axis] = a[axis] + (b[axis]-a[axis])*(frame-first);
        }
        p += (size_t)frames*12;
    }
    return found;
}

void character_pose_layers_aviator(const Character *c, const AnimLayer *from, const AnimLayer *to, float blend,
                                   const AnimLayer *overlays, const float *weights, const uint8_t *overlay_bones,
                                   int overlay_count, float arm_roll, float head_roll, float (*skin)[12]) {
    const uint64_t profile_start = active_profile ? profile_clock() : 0;
    static float a[MAX_BONES][7], b[MAX_BONES][7], world[MAX_BONES][12];
    sample(c, to, b);
    float scales[MAX_BONES][3], layer_scales[MAX_BONES][3];
    const int scaled = c->extra && c->extra_size >= 12 && memcmp(c->extra, "MN9s", 4) == 0;
    if (scaled) pose_scales(c, to, scales);
    if (from && from->clip >= 0 && blend < 1.0f) {
        sample(c, from, a);
        if (scaled) pose_scales(c, from, layer_scales);
        for (uint32_t i = 0; i < c->bone_count; i++) {
            const float s = a[i][0] * b[i][0] + a[i][1] * b[i][1] + a[i][2] * b[i][2] + a[i][3] * b[i][3] < 0 ? -blend : blend;
            for (int j = 0; j < 4; j++) b[i][j] = a[i][j] * (1 - blend) + b[i][j] * s;
            for (int j = 4; j < 7; j++) b[i][j] = a[i][j] * (1 - blend) + b[i][j] * blend;
            if (scaled) for (int axis = 0; axis < 3; axis++)
                scales[i][axis] = layer_scales[i][axis] * (1 - blend) + scales[i][axis] * blend;
        }
    }
    for (int k = 0; k < overlay_count; k++) {
        const AnimLayer *overlay = &overlays[k];
        if (overlay->clip < 0 || weights[k] <= 0.0f) continue;
        const float w = weights[k] > 1.0f ? 1.0f : weights[k];
        sample(c, overlay, a);
        const int overlay_scaled = scaled && pose_scales(c, overlay, layer_scales);
        for (uint32_t i = 0; i < c->bone_count; i++) {
            if (overlay_bones[k] != BONE_ALL && !(c->bone_flags[i] & overlay_bones[k])) continue;
            const float s = a[i][0] * b[i][0] + a[i][1] * b[i][1] + a[i][2] * b[i][2] + a[i][3] * b[i][3] < 0 ? -w : w;
            for (int j = 0; j < 4; j++) b[i][j] = b[i][j] * (1 - w) + a[i][j] * s;
            for (int j = 4; j < 7; j++) b[i][j] = b[i][j] * (1 - w) + a[i][j] * w;
            if (overlay_scaled) for (int axis = 0; axis < 3; axis++)
                scales[i][axis] = scales[i][axis] * (1 - w) + layer_scales[i][axis] * w;
        }
    }
    for (uint32_t i = 0; i < c->bone_count; i++) {
        float local[12];
        quat_pos_matrix(b[i], local);
        if (scaled) for (int row = 0; row < 3; row++) for (int col = 0; col < 3; col++) local[row*3+col] *= scales[i][row];
        if (c->bone_flags && (arm_roll != 0.0f || head_roll != 0.0f)) {
            const uint8_t flags = c->bone_flags[i];
            const float roll = flags & BONE_AVIATOR_HEAD ? head_roll : flags & BONE_AVIATOR_ARM ? arm_roll : 0.0f;
            if (roll != 0.0f) {
                const float cs = cosf(roll), sn = sinf(roll);
                const float wheel[12] = {1, 0, 0, 0, cs, -sn, 0, sn, cs, 0, 0, 0};
                mul43(local, wheel, local);
            }
        }
        if (i == 0) memcpy(world[0], local, sizeof(local));
        else mul43(world[i], local, world[c->parents[i]]);
        if (scaled && (c->bone_flags[i] & BONE_UNSCALED))
            for (int row = 0; row < 3; row++) {
                const float *r = world[i] + row * 3, length = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
                if (length > 0) for (int col = 0; col < 3; col++) world[i][row * 3 + col] /= length;
            }
        mul43(skin[i], c->inv_bind[i], world[i]);
    }
    if (active_profile) active_profile->elapsed[CHAR_PROFILE_POSE] += profile_clock() - profile_start;
}

void character_pose_layers(const Character *c, const AnimLayer *from, const AnimLayer *to, float blend,
                           const AnimLayer *overlays, const float *weights, const uint8_t *overlay_bones, int overlay_count,
                           float (*skin)[12]) {
    character_pose_layers_aviator(c, from, to, blend, overlays, weights, overlay_bones, overlay_count, 0, 0, skin);
}

void character_pose(const Character *c, const AnimLayer *from, const AnimLayer *to, float blend, const AnimLayer *overlay,
                    float overlay_weight, uint8_t overlay_bones, float (*skin)[12]) {
    character_pose_layers(c, from, to, blend, overlay, &overlay_weight, &overlay_bones, overlay ? 1 : 0, skin);
}

int character_mirror(const Character *c, float (*skin)[12]) {
    if (!c->mirror) return 0;
    static float source[MAX_BONES][12];
    memcpy(source, skin, sizeof(float) * 12 * c->bone_count);
    for (uint32_t i = 0; i < c->bone_count; i++) {
        const uint8_t *e = c->mirror_table + i * 4;
        if (e[0] == 255) {
            float parent[12], relative[12];
            if (!invert43(parent, source[c->parents[i]])) continue;
            mul43(relative, source[i], parent);
            mul43(skin[i], relative, skin[c->parents[i]]);
            continue;
        }
        mul43(skin[i], c->mirror[i], source[e[0]]);
        for (int row = 0; row < 4; row++) skin[i][row * 3 + e[1]] = -skin[i][row * 3 + e[1]];
    }
    return 1;
}

int character_reattach_branch(const Character *c, float (*skin)[12], uint8_t mask, int opposite,
                              const float socket[12], float root_position[3]) {
    if (!c->bone_flags || !c->mirror_table) return 0;
    int root = 0;
    while (root < (int)c->bone_count && !(c->bone_flags[root] & mask)) root++;
    if (root == (int)c->bone_count) return 0;
    const int anchor = c->parents[root];
    if (anchor < 0 || c->mirror_table[root * 4] != 255) return 0;
    const int target = opposite ? c->mirror_table[anchor * 4] : anchor;
    if (target >= root) return 0;
    float a[12], r[12], local[12], shift[12], inverse[12];
    if (!invert43(a, c->inv_bind[anchor]) || !invert43(r, c->inv_bind[root])) return 0;
    mul43(a, a, skin[anchor]);
    mul43(r, r, skin[root]);
    if (!invert43(inverse, a)) return 0;
    mul43(local, r, inverse);
    /* The legacy character exporter treats the attachment root like a non-root track. UE uses its conjugate. */
    for (int i = 0; i < 3; i++) for (int k = i + 1; k < 3; k++) {
        const float x = local[i * 3 + k];
        local[i * 3 + k] = local[k * 3 + i];
        local[k * 3 + i] = x;
    }
    if (!invert43(a, c->inv_bind[target]) || !invert43(inverse, r)) return 0;
    mul43(a, a, skin[target]);
    mul43(local, local, socket);
    mul43(local, local, a);
    if (root_position) memcpy(root_position, local + 9, 3 * sizeof(float));
    mul43(shift, inverse, local);
    for (uint32_t bone = (uint32_t)root; bone < c->bone_count; bone++)
        if (c->bone_flags[bone] & mask) mul43(skin[bone], skin[bone], shift);
    return 1;
}

#if defined(__ARM_NEON) && (!defined(MN9_SCALAR_SKIN) || defined(MN9_FAST_LIGHTING))
static float32x2_t skin_inverse_lengths(float normal_squared, float view_squared) {
    float32x2_t lengths = vdup_n_f32(normal_squared);
    lengths = vset_lane_f32(view_squared, lengths, 1);
    const uint32x2_t positive = vcgt_f32(lengths, vdup_n_f32(0));
    lengths = vbsl_f32(positive, lengths, vdup_n_f32(1));
    float32x2_t inverse = vrsqrte_f32(lengths);
    inverse = vmul_f32(inverse, vrsqrts_f32(vmul_f32(lengths, inverse), inverse));
    inverse = vmul_f32(inverse, vrsqrts_f32(vmul_f32(lengths, inverse), inverse));
    return vbsl_f32(positive, inverse, vdup_n_f32(0));
}
#endif

#if defined(__ARM_NEON) && !defined(MN9_SCALAR_SKIN)
static float32x4_t skin_vector3(const float *values) {
    return vcombine_f32(vld1_f32(values), vld1_lane_f32(values + 2, vdup_n_f32(0), 0));
}

static float skin_dot3(float32x4_t left, float32x4_t right) {
    const float32x4_t product = vmulq_f32(left, right);
    const float32x2_t pairs = vpadd_f32(vget_low_f32(product), vget_high_f32(product));
    return vget_lane_f32(vpadd_f32(pairs, pairs), 0);
}

static void skin_vertices(const Character *character, const float (*bones)[12], const float *eye, uint32_t first,
                          uint32_t end, LevelVertex *out) {
    const int lit = character->normals && eye && !character->unlit;
    const float32x4_t zero = vdupq_n_f32(0);
    const float32x4_t camera = eye ? skin_vector3(eye) : zero;
    const float32x4_t light = skin_vector3(character->to_light);
    for (uint32_t vertex = first; vertex < end; vertex++) {
        const CharVertex *input = &character->vertices[vertex];
        const float *bone = bones[input->bone[0] < character->bone_count ? input->bone[0] : 0];
        const float first_weight = input->weight[0] * (1.0f / 255.0f);
        float32x4_t matrix0 = vmulq_n_f32(vld1q_f32(bone), first_weight);
        float32x4_t matrix1 = vmulq_n_f32(vld1q_f32(bone + 4), first_weight);
        float32x4_t matrix2 = vmulq_n_f32(vld1q_f32(bone + 8), first_weight);
        for (int influence = 1; influence < 4 && input->weight[influence]; influence++) {
            const float weight = input->weight[influence] * (1.0f / 255.0f);
            bone = bones[input->bone[influence] < character->bone_count ? input->bone[influence] : 0];
            matrix0 = vmlaq_n_f32(matrix0, vld1q_f32(bone), weight);
            matrix1 = vmlaq_n_f32(matrix1, vld1q_f32(bone + 4), weight);
            matrix2 = vmlaq_n_f32(matrix2, vld1q_f32(bone + 8), weight);
        }
        const float32x4_t row1 = vextq_f32(matrix0, matrix1, 3);
        const float32x4_t row2 = vextq_f32(matrix1, matrix2, 2);
        float32x4_t position = vmulq_n_f32(matrix0, input->pos[0]);
        position = vmlaq_n_f32(position, row1, input->pos[1]);
        position = vmlaq_n_f32(position, row2, input->pos[2]);
        position = vaddq_f32(position, vextq_f32(matrix2, zero, 1));
        position = vsetq_lane_f32(0, position, 3);
        LevelVertex *output = &out[vertex - first];
        vst1_f32(output->pos, vget_low_f32(position));
        vst1_lane_f32(output->pos + 2, vget_high_f32(position), 0);
        output->uv0[0] = input->uv[0];
        output->uv0[1] = input->uv[1];
        if (lit) {
            const int8_t *packed_normal = character->normals[vertex];
            float32x4_t normal = vmulq_n_f32(matrix0, (float)packed_normal[0]);
            normal = vmlaq_n_f32(normal, row1, (float)packed_normal[1]);
            normal = vmlaq_n_f32(normal, row2, (float)packed_normal[2]);
            normal = vsetq_lane_f32(0, normal, 3);
            const float32x4_t direction = vsubq_f32(camera, position);
            const float32x2_t inverse = skin_inverse_lengths(skin_dot3(normal, normal), skin_dot3(direction, direction));
            float ndl = skin_dot3(normal, light) * vget_lane_f32(inverse, 0);
            float ndv = skin_dot3(normal, direction) * vget_lane_f32(inverse, 0) * vget_lane_f32(inverse, 1);
            ndl = ndl < -1 ? -1 : ndl > 1 ? 1 : ndl;
            ndv = ndv < 0 ? 0 : ndv > 1 ? 1 : ndv;
            output->uv1[0] = 0.5f + ndl * (0.5f * (1.0f - 1.0f / CHAR_SHADE_W));
            output->uv1[1] = 0.5f / CHAR_SHADE_H + ndv * (1.0f - 1.0f / CHAR_SHADE_H);
        } else {
            output->uv1[0] = output->uv1[1] = 0.5f;
        }
    }
}
#else
static void skin_vertices(const Character *c, const float (*bones)[12], const float *eye, uint32_t first, uint32_t end,
                          LevelVertex *out) {
    const int lit = c->normals && eye && !c->unlit;
    /* LUT texel centres: N.L -1..1 -> u, N.V 0..1 -> v. */
    const float us = 0.5f * (1.0f - 1.0f / CHAR_SHADE_W), uo = 0.5f, vs = 1.0f - 1.0f / CHAR_SHADE_H,
                vo = 0.5f / CHAR_SHADE_H;
    for (uint32_t v = first; v < end; v++) {
        const CharVertex *in = &c->vertices[v];
        float m[12];
        const float w0 = in->weight[0] * (1.0f / 255.0f);
        const float *s = bones[in->bone[0] < c->bone_count ? in->bone[0] : 0];
        for (int j = 0; j < 12; j++) m[j] = w0 * s[j];
        for (int k = 1; k < 4 && in->weight[k]; k++) {
            const float w = in->weight[k] * (1.0f / 255.0f);
            s = bones[in->bone[k] < c->bone_count ? in->bone[k] : 0];
            for (int j = 0; j < 12; j++) m[j] += w * s[j];
        }
        LevelVertex o;
        for (int j = 0; j < 3; j++) o.pos[j] = in->pos[0] * m[j] + in->pos[1] * m[3 + j] + in->pos[2] * m[6 + j] + m[9 + j];
        o.uv0[0] = in->uv[0];
        o.uv0[1] = in->uv[1];
        if (lit) {
            const int8_t *nb = c->normals[v];
            float n[3], d[3];
            for (int j = 0; j < 3; j++) {
                n[j] = nb[0] * m[j] + nb[1] * m[3 + j] + nb[2] * m[6 + j];
                d[j] = eye[j] - o.pos[j];
            }
            const float nn = n[0] * n[0] + n[1] * n[1] + n[2] * n[2], dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
#if defined(__ARM_NEON) && defined(MN9_FAST_LIGHTING)
            const float32x2_t inverse = skin_inverse_lengths(nn, dd);
            const float inv = vget_lane_f32(inverse, 0), invd = vget_lane_f32(inverse, 1);
#else
            const float inv = nn > 0 ? 1.0f / sqrtf(nn) : 0, invd = dd > 0 ? 1.0f / sqrtf(dd) : 0;
#endif
            float ndl = (n[0] * c->to_light[0] + n[1] * c->to_light[1] + n[2] * c->to_light[2]) * inv;
            float ndv = (n[0] * d[0] + n[1] * d[1] + n[2] * d[2]) * inv * invd;
            ndl = ndl < -1 ? -1 : ndl > 1 ? 1 : ndl;
            ndv = ndv < 0 ? 0 : ndv > 1 ? 1 : ndv;
            o.uv1[0] = uo + ndl * us;
            o.uv1[1] = vo + ndv * vs;
        } else {
            o.uv1[0] = o.uv1[1] = 0.5f;
        }
        out[v - first] = o;
    }
}
#endif

static void skin_profiled_block(const Character *character, const float (*bones)[12], const float *eye,
                                uint32_t first, uint32_t count, LevelVertex *cached, LevelVertex *out) {
    float normals[128][3];
    const int lit = character->normals && eye && !character->unlit;
    const uint64_t start = profile_clock();
    for (uint32_t vertex = 0; vertex < count; vertex++) {
        const CharVertex *input = &character->vertices[first + vertex];
        float matrix[12];
        const float weight0 = input->weight[0] * (1.0f / 255.0f);
        const float *bone = bones[input->bone[0] < character->bone_count ? input->bone[0] : 0];
        for (int entry = 0; entry < 12; entry++) matrix[entry] = weight0 * bone[entry];
        for (int influence = 1; influence < 4 && input->weight[influence]; influence++) {
            const float weight = input->weight[influence] * (1.0f / 255.0f);
            bone = bones[input->bone[influence] < character->bone_count ? input->bone[influence] : 0];
            for (int entry = 0; entry < 12; entry++) matrix[entry] += weight * bone[entry];
        }
        for (int axis = 0; axis < 3; axis++)
            cached[vertex].pos[axis] = input->pos[0] * matrix[axis] + input->pos[1] * matrix[3 + axis] +
                                       input->pos[2] * matrix[6 + axis] + matrix[9 + axis];
        cached[vertex].uv0[0] = input->uv[0];
        cached[vertex].uv0[1] = input->uv[1];
        if (lit) {
            const int8_t *packed = character->normals[first + vertex];
            for (int axis = 0; axis < 3; axis++)
                normals[vertex][axis] = packed[0] * matrix[axis] + packed[1] * matrix[3 + axis] + packed[2] * matrix[6 + axis];
        } else {
            cached[vertex].uv1[0] = cached[vertex].uv1[1] = 0.5f;
        }
    }
    const uint64_t deformed = profile_clock();
    if (lit) {
        for (uint32_t vertex = 0; vertex < count; vertex++) {
            const float *normal = normals[vertex];
            float direction[3];
            for (int axis = 0; axis < 3; axis++) direction[axis] = eye[axis] - cached[vertex].pos[axis];
            const float normal_squared = normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2];
            const float view_squared = direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2];
#if defined(__ARM_NEON) && defined(MN9_FAST_LIGHTING)
            const float32x2_t inverse = skin_inverse_lengths(normal_squared, view_squared);
            const float inverse_normal = vget_lane_f32(inverse, 0), inverse_view = vget_lane_f32(inverse, 1);
#else
            const float inverse_normal = normal_squared > 0 ? 1.0f / sqrtf(normal_squared) : 0;
            const float inverse_view = view_squared > 0 ? 1.0f / sqrtf(view_squared) : 0;
#endif
            float ndl = (normal[0] * character->to_light[0] + normal[1] * character->to_light[1] +
                         normal[2] * character->to_light[2]) * inverse_normal;
            float ndv = (normal[0] * direction[0] + normal[1] * direction[1] + normal[2] * direction[2]) *
                        inverse_normal * inverse_view;
            ndl = ndl < -1 ? -1 : ndl > 1 ? 1 : ndl;
            ndv = ndv < 0 ? 0 : ndv > 1 ? 1 : ndv;
            cached[vertex].uv1[0] = 0.5f + ndl * (0.5f * (1.0f - 1.0f / CHAR_SHADE_W));
            cached[vertex].uv1[1] = 0.5f / CHAR_SHADE_H + ndv * (1.0f - 1.0f / CHAR_SHADE_H);
        }
    }
    const uint64_t shaded = profile_clock();
    memcpy(out, cached, count * sizeof(*cached));
    const uint64_t copied = profile_clock();
    active_profile->elapsed[CHAR_PROFILE_DEFORM] += deformed - start;
    active_profile->elapsed[CHAR_PROFILE_LIGHT] += shaded - deformed;
    active_profile->elapsed[CHAR_PROFILE_COPY] += copied - shaded;
    active_profile->vertices += count;
}

static void skin_range(const Character *c, const float (*bones)[12], const float *eye, uint32_t first, uint32_t end,
                       LevelVertex *out) {
    LevelVertex cached[128];
    while (first < end) {
        const uint32_t count = end - first < 128 ? end - first : 128;
        if (active_profile) {
            skin_profiled_block(c, bones, eye, first, count, cached, out + first);
        } else {
            skin_vertices(c, bones, eye, first, first + count, cached);
            memcpy(out + first, cached, count * sizeof(*cached));
        }
        first += count;
    }
}

void character_skin(const Character *c, const float (*skin)[12], const float model[12], const float *eye,
                    LevelVertex *out) {
    const uint64_t profile_start = active_profile ? profile_clock() : 0;
    static float bones[MAX_BONES][12];
    for (uint32_t b = 0; b < c->bone_count; b++) mul43(bones[b], skin[b], model);
    if (active_profile) active_profile->elapsed[CHAR_PROFILE_POSE] += profile_clock() - profile_start;
    skin_range(c, (const float (*)[12])bones, eye, 0, c->vertex_count, out);
}

int character_skin_cached(CharacterSkinCache *cache, const Character *character, const AnimLayer *layer,
                          const float model[12], const float *eye, LevelVertex *out) {
    if (character->unlit) eye = NULL;
    const int has_eye = eye != NULL;
    if (cache->character == character && cache->output == out && cache->has_eye == has_eye &&
        cache->layer.clip == layer->clip && cache->layer.time == layer->time && cache->layer.loop == layer->loop &&
        memcmp(cache->model, model, sizeof(cache->model)) == 0 &&
        memcmp(cache->light, character->to_light, sizeof(cache->light)) == 0 &&
        (!has_eye || memcmp(cache->eye, eye, sizeof(cache->eye)) == 0)) return 0;
    float pose[MAX_BONES][12];
    character_pose(character, NULL, layer, 1.0f, NULL, 0.0f, 0, pose);
    character_skin(character, (const float (*)[12])pose, model, eye, out);
    cache->character = character;
    cache->output = out;
    cache->layer = *layer;
    cache->has_eye = has_eye;
    memcpy(cache->model, model, sizeof(cache->model));
    memcpy(cache->light, character->to_light, sizeof(cache->light));
    if (has_eye) memcpy(cache->eye, eye, sizeof(cache->eye));
    return 1;
}

void character_skin_visible(const Character *c, const float (*skin)[12], const float model[12], const float *eye,
                            LevelVertex *out, int buster, uint32_t body) {
    const uint64_t profile_start = active_profile ? profile_clock() : 0;
    static float bones[MAX_BONES][12];
    for (uint32_t b = 0; b < c->bone_count; b++) mul43(bones[b], skin[b], model);
    if (active_profile) active_profile->elapsed[CHAR_PROFILE_POSE] += profile_clock() - profile_start;
    uint32_t first = 0, end = 0;
    /* Sections of one mesh overlap in vertex range; merge before skinning. */
    for (uint32_t s = 0; s < c->section_count; s++) {
        const CharSection *cs = &c->sections[s];
        if (!character_section_visible(cs, buster, body) || cs->vertex_first >= cs->vertex_end) continue;
        if (end > first && cs->vertex_first <= end && cs->vertex_end >= first) {
            if (cs->vertex_first < first) first = cs->vertex_first;
            if (cs->vertex_end > end) end = cs->vertex_end;
            continue;
        }
        skin_range(c, (const float (*)[12])bones, eye, first, end, out);
        first = cs->vertex_first;
        end = cs->vertex_end;
    }
    skin_range(c, (const float (*)[12])bones, eye, first, end, out);
}

uint32_t character_skin_jobs(const Character *c, const float (*skin)[12], const float model[12], const float *eye,
                             LevelVertex *out, int visible_only, int buster, uint32_t body, float (*bones)[12],
                             CharacterSkinJob *jobs, uint32_t max_jobs) {
    uint32_t ranges[65][2], range_count = 0;
    if (!visible_only) {
        ranges[0][0] = 0;
        ranges[0][1] = c->vertex_count;
        range_count = c->vertex_count > 0;
    } else {
        if (c->section_count > 64) return 0;
        for (uint32_t s = 0; s < c->section_count; s++) {
            const CharSection *cs = &c->sections[s];
            if (!character_section_visible(cs, buster, body) || cs->vertex_first >= cs->vertex_end) continue;
            uint32_t k = range_count++;
            for (; k > 0 && ranges[k - 1][0] > cs->vertex_first; k--) memcpy(ranges[k], ranges[k - 1], sizeof(ranges[k]));
            ranges[k][0] = cs->vertex_first;
            ranges[k][1] = cs->vertex_end;
        }
        /* Merge overlapping or touching ranges, as character_skin_visible does, so no vertex is written twice. */
        uint32_t merged = 0;
        for (uint32_t k = 0; k < range_count; k++) {
            if (merged && ranges[k][0] <= ranges[merged - 1][1]) {
                if (ranges[k][1] > ranges[merged - 1][1]) ranges[merged - 1][1] = ranges[k][1];
            } else {
                memcpy(ranges[merged++], ranges[k], sizeof(ranges[k]));
            }
        }
        range_count = merged;
    }
    uint32_t needed = 0;
    for (uint32_t k = 0; k < range_count; k++)
        needed += (ranges[k][1] - ranges[k][0] + CHARACTER_SKIN_JOB_VERTICES - 1) / CHARACTER_SKIN_JOB_VERTICES;
    if (needed > max_jobs) return 0;
    for (uint32_t b = 0; b < c->bone_count; b++) mul43(bones[b], skin[b], model);
    uint32_t count = 0;
    for (uint32_t k = 0; k < range_count; k++)
        for (uint32_t first = ranges[k][0]; first < ranges[k][1]; first += CHARACTER_SKIN_JOB_VERTICES) {
            CharacterSkinJob *job = &jobs[count++];
            job->character = c;
            job->bones = (const float (*)[12])bones;
            job->has_eye = eye != NULL;
            if (eye) memcpy(job->eye, eye, sizeof(job->eye));
            job->first = first;
            job->end = ranges[k][1] - first < CHARACTER_SKIN_JOB_VERTICES ? ranges[k][1] : first + CHARACTER_SKIN_JOB_VERTICES;
            job->out = out;
        }
    return count;
}

void character_skin_job_run(const CharacterSkinJob *job) {
    skin_range(job->character, job->bones, job->has_eye ? job->eye : NULL, job->first, job->end, job->out);
}

int character_socket(const Character *c, const char *name, const float (*skin)[12], const float model[12], float out[3]) {
    for (uint32_t k = 0; k < c->socket_count; k++) {
        const CharSocket *s = &c->sockets[k];
        if (strcmp(s->name, name) != 0) continue;
        float m[12];
        mul43(m, skin[s->bone], model);
        for (int j = 0; j < 3; j++) out[j] = s->pos[0] * m[j] + s->pos[1] * m[3 + j] + s->pos[2] * m[6 + j] + m[9 + j];
        return 1;
    }
    return 0;
}

int character_socket_frame(const Character *c, const char *name, const float (*skin)[12], const float model[12],
                           float position[3], float rows[9]) {
    for (uint32_t index = 0; index < c->socket_count; index++) {
        const CharSocket *socket = &c->sockets[index];
        if (strcmp(socket->name, name)) continue;
        const float *bind = c->inv_bind[socket->bone], *pose = skin[socket->bone];
        for (int k = 0; k < 3; k++) {
            float local[3], length = 0;
            for (int j = 0; j < 3; j++)
                local[j] = bind[k] * pose[j] + bind[3 + k] * pose[3 + j] + bind[6 + k] * pose[6 + j];
            local[0] = -local[0];
            for (int j = 0; j < 3; j++) {
                rows[k * 3 + j] = local[0] * model[j] + local[1] * model[3 + j] + local[2] * model[6 + j];
                length += rows[k * 3 + j] * rows[k * 3 + j];
            }
            if (length <= 1e-12f) return 0;
            length = 1 / sqrtf(length);
            for (int j = 0; j < 3; j++) rows[k * 3 + j] *= length;
        }
        return character_socket(c, name, skin, model, position);
    }
    return 0;
}
