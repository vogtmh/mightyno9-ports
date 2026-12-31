/* The Vita draws the painted roofs with the level's L8 sun shadow maps and per-vertex shadow UVs instead of the
   roof sidecar's copies; check they are the same data. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "level.h"
#include "roof_material.h"

static float sample(const LevelTexture *t, int stride, float u, float v) {
    const int x = (int)fminf(fmaxf(u * t->width, 0), t->width - 1), y = (int)fminf(fmaxf(v * t->height, 0), t->height - 1);
    return t->data[((size_t)y * t->width + x) * stride] / 255.0f;
}

int main(int argc, char **argv) {
    assert(argc == 3);
    static Level level;
    char error[256];
    if (level_load(&level, argv[1], error, sizeof(error))) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    assert(level.sun_vertices && level.shadow_count > 0);
    RoofMaterial roof;
    assert(roof_material_load(&roof, argv[2], &level) == 0);
    unsigned batches = 0, checked = 0, far = 0;
    for (uint32_t i = 0; i < roof.batch_count; i++) {
        if (roof.offsets[i] == UINT32_MAX) continue;
        const LevelBatch *b = &level.batches[i];
        assert(b->lightmap >= 0 && i < level.sun_batch_count && level.batch_shadow[i] >= 0);
        const LevelTexture *mine = &level.shadows[level.batch_shadow[i]], *theirs = &roof.textures[roof.shadows[i]];
        assert(mine->width == theirs->width && mine->height == theirs->height && theirs->format == TEX_L8);
        const float *x = roof.params[i] + 6;
        for (uint32_t k = 0; k < b->vertex_count; k++) {
            const LevelVertex *v = &level.vertices[b->first_vertex + k];
            const LevelSunVertex *s = &level.sun_vertices[b->first_vertex + k];
            const float su = s->shadow_uv[0] / 65535.0f, sv = s->shadow_uv[1] / 65535.0f;
            const float ru = v->uv1[0] * x[0] + x[2], rv = v->uv1[1] * x[1] + x[3];
            assert(fabsf(su - ru) < 1e-3f && fabsf(sv - rv) < 1e-3f);
        }
        /* Vertices sit on chart borders, where the gutter fill may differ; compare triangle centres. */
        for (uint32_t k = 0; k + 2 < b->index_count; k += 3) {
            float su = 0, sv = 0, ru = 0, rv = 0;
            for (int c = 0; c < 3; c++) {
                const uint32_t n = b->first_vertex + level.indices[b->first_index + k + c];
                su += level.sun_vertices[n].shadow_uv[0] / (3 * 65535.0f);
                sv += level.sun_vertices[n].shadow_uv[1] / (3 * 65535.0f);
                ru += (level.vertices[n].uv1[0] * x[0] + x[2]) / 3;
                rv += (level.vertices[n].uv1[1] * x[1] + x[3]) / 3;
            }
            far += fabsf(sample(mine, 1, su, sv) - sample(theirs, 1, ru, rv)) > 0.05f;
            checked++;
        }
        batches++;
    }
    printf("%u roof batches, %u triangles, %u shadow samples differ\n", batches, checked, far);
    assert(batches == roof.record_count && far * 50 <= checked);
    roof_material_free(&roof);
    level_free(&level);
    return 0;
}
