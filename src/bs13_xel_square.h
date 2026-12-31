#ifndef MN9_BS13_XEL_SQUARE_H
#define MN9_BS13_XEL_SQUARE_H

/* Reduced bubbles for Trinity's worm: the cubes of bs13_root and bs13_permeate (50 per particle, 2 to 4 pixels wide) as
   one camera-facing square each, with the beam's square shaders. A sixth of the indices and no alpha test. */
#include "bs13_stream.h"

enum { BS13_CUBE_VERTICES = 24, BS13_CUBE_INDICES = 36 };

/* The number of cubes in a mesh made only of separate, flat-shaded cubes, else 0. Fills 4 vertices and 6 indices per
   cube unless out is NULL. */
static inline unsigned bs13_xel_cubes(const FxMesh *m, Bs13BeamVertex *out, uint16_t *indices) {
    const unsigned cubes = m->index_count / BS13_CUBE_INDICES;
    if (!m->basis || !cubes || m->index_count % BS13_CUBE_INDICES || m->vertex_count != cubes * BS13_CUBE_VERTICES ||
        m->vertex_count > UINT16_MAX) return 0;
    for (uint32_t k = 0; k < m->index_count; k += 3)
        for (int q = 1; q < 3; q++)
            if (m->indices[k + q] / BS13_CUBE_VERTICES != m->indices[k] / BS13_CUBE_VERTICES ||
                memcmp(m->basis[m->indices[k + q]] + 4, m->basis[m->indices[k]] + 4, 3)) return 0;
    for (unsigned i = 0; out && i < cubes; i++) {
        const float *v = m->vertices + (size_t)i * BS13_CUBE_VERTICES * 5;
        float centre[3] = {0}, edge = 1e30f;
        for (int k = 0; k < BS13_CUBE_VERTICES; k++) {
            float d = 0;
            for (int j = 0; j < 3; j++) {
                centre[j] += v[k * 5 + j] / BS13_CUBE_VERTICES;
                d += (v[k * 5 + j] - v[j]) * (v[k * 5 + j] - v[j]);
            }
            if (d > 1e-4f) edge = fminf(edge, sqrtf(d));
        }
        for (unsigned q = 0; q < 4; q++) {
            Bs13BeamVertex *o = &out[i * 4 + q];
            memcpy(o->square.centre, centre, sizeof(centre));
            o->square.half = .5f * edge;
            o->square.corner[0] = q & 1 ? 255 : 0;
            o->square.corner[1] = q >> 1 ? 255 : 0;
            o->square.corner[2] = ((i & 1 ? q : q >> 1) ^ (i >> 1)) & 1 ? 255 : 0;
            o->square.corner[3] = 0;
        }
        static const uint8_t quad[6] = {0, 1, 2, 2, 1, 3};
        for (int q = 0; q < 6; q++) indices[i * 6 + q] = (uint16_t)(i * 4 + quad[q]);
    }
    return cubes;
}

/* Rewrites a cube cloud's record for its squares: eye.xy becomes the square's turn and size, the colours the two ends of
   its shade. The cubes tumble independently, so a square stands for the average over all orientations. With c = N.V of
   a visible face, its share of the outline is 2c dc and its rim part (1 - c)^4; FX_TRINITY_XEL_F keeps c up to c0. */
static inline void bs13_xel_square(FxXelInstance *o, const float right[3], const float up[3]) {
    const float alpha = o->color[3] / 255.0f, rim[3] = {o->rim[0], o->rim[1], o->color2[3] / 255.0f};
    const float cut = (.3333f - alpha) / fmaxf(1e-3f, 1 - alpha);
    const float c0 = cut > 0 ? 1 - sqrtf(sqrtf(cut)) : 1;
    float mean[2][3] = {{0}};
    enum { STEPS = 4 };
    for (int k = 0; k < 2 * STEPS; k++) {  /* equal shares of the kept area, the faces turned away first */
        float edge = 1 - c0 * sqrtf((k + .5f) / (2 * STEPS));
        edge *= edge;
        edge *= edge;
        for (int j = 0; j < 3; j++) {
            const float base = o->color[j] / 255.0f * FX_COLOR_RANGE;
            mean[k / STEPS][j] += fminf(1, sqrtf(fmaxf(0, base + (rim[j] - base) * edge))) / STEPS;
        }
    }
    float size = 0, x = 0, y = 0;
    for (int j = 0; j < 3; j++) {
        size += o->row[j][0] * o->row[j][0] + o->row[j][1] * o->row[j][1] + o->row[j][2] * o->row[j][2];
        x += o->row[j][0] * right[j];
        y += o->row[j][0] * up[j];
    }
    const float length = sqrtf(x * x + y * y);
    const float scale = sqrtf(size / 3) * c0 * 1.2247449f;  /* sqrt(1.5): the mean outline of a tumbling unit cube */
    o->eye[0] = length > 1e-6f ? scale * x / length : scale;
    o->eye[1] = length > 1e-6f ? scale * y / length : 0;
    for (int j = 0; j < 3; j++) {
        o->color[j] = bs13_unorm(mean[1][j]);
        o->color2[j] = bs13_unorm(mean[0][j]);
    }
    o->color[3] = o->color2[3] = 255;
}

#endif
