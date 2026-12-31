#include "roof_material.h"

#include "file_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void roof_material_free(RoofMaterial *r) {
    free(r->samplers);
    free(r->textures);
    free(r->offsets);
    free(r->pairs);
    free(r->shadows);
    free(r->params);
    free(r->data);
    memset(r, 0, sizeof(*r));
}

/* tools/export_roof_test.js checksum: FNV-1a over little-endian words in 4 lanes, tail bytes into lane 0. */
uint32_t roof_material_checksum(const uint8_t *p, size_t n) {
    uint32_t lane[4] = {2166136261u, 2166136261u, 2166136261u, 2166136261u};
    const size_t words = n / 4;
    size_t i = 0;
    for (; i + 4 <= words; i += 4) {
        uint32_t w[4];
        memcpy(w, p + i * 4, 16);
        for (int k = 0; k < 4; k++) lane[k] = (lane[k] ^ w[k]) * 16777619u;
    }
    for (; i < words; i++) {
        uint32_t w;
        memcpy(&w, p + i * 4, 4);
        lane[i & 3] = (lane[i & 3] ^ w) * 16777619u;
    }
    for (size_t b = words * 4; b < n; b++) lane[0] = (lane[0] ^ p[b]) * 16777619u;
    uint32_t h = lane[0];
    for (int k = 1; k < 4; k++) h = (h ^ lane[k]) * 16777619u;
    return h;
}

int roof_material_load(RoofMaterial *r, const char *path, const Level *level) {
    memset(r, 0, sizeof(*r));
    size_t length = 0;
    r->data = path ? file_read_all(path, &length) : NULL;
    if (!r->data) return -1;
    if (length < 32 || length > 128 * 1024 * 1024) goto fail;
    const uint8_t *data = r->data;
    uint32_t h[8];
    memcpy(h, data, 32);
    if (memcmp(data, "MNRT", 4) || h[1] != 5 || h[3] != level->batch_count || h[4] != level->vertex_count ||
        h[5] < 8 || h[5] > 256 || !h[6] || h[6] > h[3] || h[7] != level->blob_size || !level->blob ||
        h[2] != roof_material_checksum(level->blob, level->blob_size))
        goto fail;
    r->texture_count = h[5];
    r->record_count = h[6];
    r->batch_count = h[3];
    r->samplers = calloc(h[5], sizeof(uint32_t));
    r->textures = calloc(h[5], sizeof(LevelTexture));
    r->offsets = malloc((size_t)h[3] * sizeof(uint32_t));
    r->pairs = calloc(h[3], sizeof(uint32_t));
    r->shadows = calloc(h[3], sizeof(uint32_t));
    r->params = calloc(h[3], sizeof(*r->params));
    if (!r->samplers || !r->textures || !r->offsets || !r->pairs || !r->shadows || !r->params) goto fail;
    size_t at = 32;
    for (uint32_t i = 0; i < h[5]; i++) {
        uint32_t sampler;
        if (at + 4 > (size_t)length) goto fail;
        memcpy(&sampler, data + at, 4);
        at += 4;
        if ((sampler & ~0x030301u) || ((sampler >> 8) & 3) > 2 || ((sampler >> 16) & 3) > 2) goto fail;
        LevelTexture *t = &r->textures[i];
        const size_t used = level_read_texture(t, data + at, (size_t)length - at);
        if (!used || (t->format != TEX_DXT1 && t->format != TEX_DXT5 && (t->format != TEX_L8 || (sampler & 1))))
            goto fail;
        r->samplers[i] = sampler;
        at += used;
    }
    for (uint32_t i = 0; i < h[3]; i++) r->offsets[i] = UINT32_MAX;
    const size_t frame_start = at;
    for (uint32_t i = 0; i < h[6]; i++) {
        uint32_t record[4];
        if (at + 68 > (size_t)length) goto fail;
        memcpy(record, data + at, 16);
        if (record[0] >= h[3] || record[1] != level->batches[record[0]].vertex_count || r->offsets[record[0]] != UINT32_MAX ||
            6 + 2 * record[2] >= h[5] || record[3] < 7 || record[3] >= h[5] ||
            at + 68 + (uint64_t)record[1] * ROOF_FRAME_BYTES > (size_t)length)
            goto fail;
        r->pairs[record[0]] = record[2];
        r->shadows[record[0]] = record[3];
        memcpy(r->params[record[0]], data + at + 16, 52);
        at += 68;
        r->offsets[record[0]] = (uint32_t)(at - frame_start);
        at += (size_t)record[1] * ROOF_FRAME_BYTES;
    }
    if (at != (size_t)length) goto fail;
    r->frames = data + frame_start;
    r->frames_size = (size_t)length - frame_start;
    return 0;
fail:
    roof_material_free(r);
    return -1;
}
