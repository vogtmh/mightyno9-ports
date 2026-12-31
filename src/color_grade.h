#ifndef MN9_COLOR_GRADE_H
#define MN9_COLOR_GRADE_H
#include <math.h>
#include <stdint.h>
#include <string.h>

#define GRADE_PIXELS 4096
#define GRADE_BYTES (GRADE_PIXELS * 4)
#define GRADE_RECORD_BYTES (40 + GRADE_BYTES)
#define GRADE_MAX_REGIONS 256

typedef struct {
    unsigned stage, unbounded;
    float priority, radius, center[3], half[3];
    const uint8_t *rgba;
} GradeRegion;

typedef struct {
    unsigned count;
    GradeRegion regions[GRADE_MAX_REGIONS];
} ColorGrade;

static inline uint32_t grade_u32(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static inline float grade_float(const uint8_t *bytes) {
    const uint32_t bits = grade_u32(bytes);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline int grade_parse(ColorGrade *grade, const uint8_t *data, size_t size) {
    memset(grade, 0, sizeof(*grade));
    if (size < 12 || memcmp(data, "MNLT", 4) || grade_u32(data + 4) != 1) return -1;
    const unsigned count = grade_u32(data + 8);
    if (count > GRADE_MAX_REGIONS || size != 12 + (size_t)count * GRADE_RECORD_BYTES) return -1;
    for (unsigned index = 0; index < count; index++) {
        const uint8_t *record = data + 12 + (size_t)index * GRADE_RECORD_BYTES;
        GradeRegion *region = &grade->regions[index];
        region->stage = grade_u32(record);
        region->unbounded = grade_u32(record + 4);
        if (region->stage > 48 || region->unbounded > 1) return -1;
        for (unsigned field = 0; field < 8; field++) {
            const uint32_t bits = grade_u32(record + 8 + field * 4);
            if ((bits & 0x7f800000u) == 0x7f800000u) return -1;
        }
        region->priority = grade_float(record + 8);
        region->radius = grade_float(record + 12);
        if (region->radius < 0) return -1;
        for (unsigned axis = 0; axis < 3; axis++) {
            region->center[axis] = grade_float(record + 16 + axis * 4);
            region->half[axis] = grade_float(record + 28 + axis * 4);
            if (region->half[axis] < 0) return -1;
        }
        region->rgba = record + 40;
    }
    grade->count = count;
    return 0;
}

static inline void grade_identity(uint8_t *rgba) {
    for (unsigned green = 0; green < 16; green++)
        for (unsigned blue = 0; blue < 16; blue++)
            for (unsigned red = 0; red < 16; red++) {
                const unsigned offset = (green * 256 + blue * 16 + red) * 4;
                rgba[offset] = red * 17;
                rgba[offset + 1] = green * 17;
                rgba[offset + 2] = blue * 17;
                rgba[offset + 3] = 255;
            }
}

static inline float grade_weight(const GradeRegion *region, const float *position) {
    if (region->unbounded) return 1;
    float distance2 = 0;
    for (unsigned axis = 0; axis < 3; axis++) {
        const float delta = fmaxf(0, fabsf(position[axis] - region->center[axis]) - region->half[axis]);
        distance2 += delta * delta;
    }
    if (distance2 == 0) return 1;
    return region->radius > 0 ? fmaxf(0, 1 - sqrtf(distance2) / region->radius) : 0;
}

static inline int grade_weights(const ColorGrade *grade, unsigned stage, const float *position, float *weights) {
    int active = 0;
    memset(weights, 0, GRADE_MAX_REGIONS * sizeof(*weights));
    for (unsigned index = 0; index < grade->count; index++) {
        const GradeRegion *region = &grade->regions[index];
        if (region->stage != stage) continue;
        const float weight = grade_weight(region, position);
        if (weight <= 0) continue;
        for (unsigned previous = 0; previous < index; previous++) weights[previous] *= 1 - weight;
        weights[index] = weight;
        active = 1;
    }
    return active;
}

static inline void grade_mix(const ColorGrade *grade, const float *weights, uint8_t *rgba) {
    grade_identity(rgba);
    float total = 0;
    for (unsigned index = 0; index < grade->count; index++) total += weights[index];
    for (unsigned pixel = 0; pixel < GRADE_PIXELS; pixel++) {
        for (unsigned channel = 0; channel < 3; channel++) {
            const unsigned offset = pixel * 4 + channel;
            float value = rgba[offset] * fmaxf(0, 1 - total);
            for (unsigned index = 0; index < grade->count; index++)
                if (weights[index] > 0) value += grade->regions[index].rgba[offset] * weights[index];
            rgba[offset] = (uint8_t)fminf(255, fmaxf(0, value + 0.5f));
        }
    }
}

/* MN_OverlayFil00, drawn after the LUT by the MiB / Factory / Colosseum post-process chains: a Photoshop overlay of the
   frame with `color` at `opacity`. It works per channel, so it folds into the LUT; the port takes one colour (the
   original ramps it with depth). */
static inline void grade_overlay(uint8_t *rgba, const float color[3], float opacity) {
    for (unsigned pixel = 0; pixel < GRADE_PIXELS; pixel++)
        for (unsigned channel = 0; channel < 3; channel++) {
            const float base = rgba[pixel * 4 + channel] / 255.0f, c = color[channel];
            const float over = base < 0.5f ? 2 * base * c : 1 - 2 * (1 - base) * (1 - c);
            rgba[pixel * 4 + channel] = (uint8_t)fminf(255, fmaxf(0, (base + (over - base) * opacity) * 255 + 0.5f));
        }
}

/* Approximate MiB's missing depth variation by lifting dark surfaces, not its bright floor or lamps. */
static inline void grade_military_overlay(uint8_t *rgba) {
    static const float overlay[3] = {0.266f, 0.220f, 0.191f};
    grade_overlay(rgba, overlay, 0.8f);
    for (unsigned pixel = 0; pixel < GRADE_PIXELS; pixel++) {
        uint8_t *color = rgba + pixel * 4;
        const float peak = fmaxf(color[0], fmaxf(color[1], color[2])) / 255.0f;
        const float shadow = (1 - peak) * (1 - peak);
        const float gain = 1 + 1.25f * shadow * shadow;
        for (unsigned channel = 0; channel < 3; channel++)
            color[channel] = (uint8_t)fminf(255, color[channel] * gain + 0.5f);
    }
}

/* MN_OverlayColo00_INST where the scene depth can't be sampled (Vita): the original's tint up to depth 2000, where the
   gameplay plane, the arena and the characters are; the desktop shader also fades it with depth (COLO_GRADE_F). */
static inline void grade_colosseum_overlay(uint8_t *rgba) {
    static const float overlay[3] = {0.411206f, 0.380170f, 0.381444f};
    grade_overlay(rgba, overlay, 0.8f);
}

static inline void grade_sample(const uint8_t *rgba, const float *color, float *result) {
    unsigned lower[3];
    float fraction[3];
    for (unsigned axis = 0; axis < 3; axis++) {
        const float value = fminf(1, fmaxf(0, color[axis])) * 15;
        lower[axis] = (unsigned)value;
        fraction[axis] = value - lower[axis];
        result[axis] = 0;
    }
    for (unsigned corner = 0; corner < 8; corner++) {
        unsigned coords[3];
        float weight = 1;
        for (unsigned axis = 0; axis < 3; axis++) {
            const unsigned step = (corner >> axis) & 1;
            coords[axis] = lower[axis] + (step && lower[axis] < 15);
            weight *= step ? fraction[axis] : 1 - fraction[axis];
        }
        const unsigned offset = (coords[1] * 256 + coords[2] * 16 + coords[0]) * 4;
        for (unsigned channel = 0; channel < 3; channel++) result[channel] += rgba[offset + channel] * weight / 255;
    }
}

/* The input whose graded colour is nearest `target` (grid search, then a shrinking neighbourhood search). */
static inline void grade_invert(const uint8_t *rgba, const float target[3], float result[3]) {
    float best = 1e30f;
    for (unsigned i = 0; i < 16 * 16 * 16; i++) {
        const float c[3] = {(i % 16) / 15.0f, (i / 16 % 16) / 15.0f, (i / 256) / 15.0f};
        float g[3], e = 0;
        grade_sample(rgba, c, g);
        for (unsigned k = 0; k < 3; k++) e += (g[k] - target[k]) * (g[k] - target[k]);
        if (e < best) best = e, memcpy(result, c, sizeof(c));
    }
    for (float step = 1 / 15.0f; step > 0.001f; step *= 0.5f)
        for (unsigned pass = 0, moved = 1; pass < 4 && moved; pass++) {
            moved = 0;
            const float centre[3] = {result[0], result[1], result[2]};
            for (unsigned i = 0; i < 27; i++) {
                const int offset[3] = {(int)(i % 3) - 1, (int)(i / 3 % 3) - 1, (int)(i / 9) - 1};
                float c[3], g[3], e = 0;
                for (unsigned k = 0; k < 3; k++) c[k] = fminf(1, fmaxf(0, centre[k] + step * offset[k]));
                grade_sample(rgba, c, g);
                for (unsigned k = 0; k < 3; k++) e += (g[k] - target[k]) * (g[k] - target[k]);
                if (e < best) best = e, memcpy(result, c, sizeof(c)), moved = 1;
            }
        }
}
#endif