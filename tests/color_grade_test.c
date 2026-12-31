#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "color_grade.h"

int main(int argc, char **argv) {
    static uint8_t identity[GRADE_BYTES], mixed[GRADE_BYTES], blue[GRADE_BYTES];
    grade_identity(identity);
    for (unsigned value = 0; value < 256; value++) {
        const float input[3] = {value / 255.0f, ((value * 37) % 256) / 255.0f, (255 - value) / 255.0f};
        float output[3];
        grade_sample(identity, input, output);
        for (unsigned channel = 0; channel < 3; channel++) assert(fabsf(output[channel] - input[channel]) < 0.000001f);
    }
    for (unsigned pixel = 0; pixel < GRADE_PIXELS; pixel++) {
        blue[pixel * 4 + 2] = blue[pixel * 4 + 3] = 255;
    }
    ColorGrade grade = {.count = 2, .regions = {
        {.stage = 0, .unbounded = 1, .rgba = identity},
        {.stage = 0, .radius = 10, .half = {10, 10, 10}, .rgba = blue}
    }};
    float weights[GRADE_MAX_REGIONS];
    assert(!grade_weights(&grade, 1, (float[3]){0,0,0}, weights));
    assert(grade_weights(&grade, 0, (float[3]){30,0,0}, weights));
    assert(weights[0] == 1 && weights[1] == 0);
    grade_weights(&grade, 0, (float[3]){15,0,0}, weights);
    assert(weights[0] == 0.5f && weights[1] == 0.5f);
    grade_mix(&grade, weights, mixed);
    assert(mixed[0] == 0 && mixed[2] == 128);
    grade_weights(&grade, 0, (float[3]){0,0,0}, weights);
    grade_mix(&grade, weights, mixed);
    assert(!memcmp(mixed, blue, GRADE_BYTES));
    /* overlay: grey 0.5 is neutral, a dark colour darkens shadows more than highlights */
    memcpy(mixed, identity, GRADE_BYTES);
    grade_overlay(mixed, (float[3]){0.5f, 0.5f, 0.5f}, 1.0f);
    for (unsigned i = 0; i < GRADE_BYTES; i++) assert(abs(mixed[i] - identity[i]) <= 1);
    memcpy(mixed, identity, GRADE_BYTES);
    grade_overlay(mixed, (float[3]){0.25f, 0.25f, 0.25f}, 0.8f);
    const unsigned dark = (4 * 256 + 4 * 16 + 4) * 4, bright = (14 * 256 + 14 * 16 + 14) * 4;
    assert(mixed[dark] < identity[dark] * 0.65f && mixed[bright] < identity[bright] && mixed[bright] > identity[bright] * 0.75f);
    assert(mixed[3] == 255 && mixed[GRADE_BYTES - 4] == 255);
    memcpy(blue, identity, GRADE_BYTES);
    grade_overlay(blue, (float[3]){0.266f, 0.220f, 0.191f}, 0.8f);
    memcpy(mixed, identity, GRADE_BYTES);
    grade_military_overlay(mixed);
    const float surfaces[2][3] = {{0.10f, 0.15f, 0.22f}, {0.30f, 0.70f, 0.80f}};
    for (unsigned surface = 0; surface < 2; surface++) {
        float before[3], after[3];
        grade_sample(blue, surfaces[surface], before);
        grade_sample(mixed, surfaces[surface], after);
        for (unsigned channel = 0; channel < 3; channel++) {
            if (surface == 0) {
                assert(after[channel] > before[channel] * 1.6f);
                assert(after[channel] < before[channel] * 2.2f);
            } else {
                assert(after[channel] >= before[channel] - 1 / 255.0f);
                assert(after[channel] - before[channel] < 0.02f);
            }
        }
        assert(after[0] < after[1] && after[1] < after[2]);
    }
    for (unsigned pixel = 0; pixel < GRADE_PIXELS; pixel++) assert(mixed[pixel * 4 + 3] == 255);
    for (unsigned channel = 0; channel < 3; channel++) {
        assert(mixed[channel] == 0 && mixed[GRADE_BYTES - 4 + channel] == 255);
        for (unsigned value = 1; value < 16; value++)
            assert(mixed[value * 273 * 4 + channel] >= mixed[(value - 1) * 273 * 4 + channel]);
    }
    const size_t size = 12 + GRADE_RECORD_BYTES;
    uint8_t *data = calloc(1, size);
    memcpy(data, "MNLT", 4);
    data[4] = data[8] = data[16] = 1;
    memcpy(data + 52, identity, GRADE_BYTES);
    assert(!grade_parse(&grade, data, size));
    assert(grade.count == 1 && grade.regions[0].unbounded);
    assert(!memcmp(grade.regions[0].rgba, identity, GRADE_BYTES));
    assert(grade_parse(&grade, data, size - 1) < 0 && !grade.count);
    data[20] = 0xff; data[21] = 0xff; data[22] = 0xff; data[23] = 0x7f;
    assert(grade_parse(&grade, data, size) < 0 && !grade.count);
    data[8] = 255; data[9] = 255;
    assert(grade_parse(&grade, data, size) < 0);
    free(data);
    if (argc > 1) {
        FILE *file = fopen(argv[1], "rb");
        assert(file);
        assert(!fseek(file, 0, SEEK_END));
        const long length = ftell(file);
        assert(length >= 12 && !fseek(file, 0, SEEK_SET));
        data = malloc((size_t)length);
        assert(data && fread(data, 1, (size_t)length, file) == (size_t)length);
        fclose(file);
        assert(grade_parse(&grade, data, (size_t)length) == 0);
        assert(grade.count);
        assert(grade_weights(&grade, 0, (float[3]){0, 0, 0}, weights));
        grade_mix(&grade, weights, mixed);
        assert(memcmp(mixed, identity, GRADE_BYTES));
        printf("source LUT bank: %u regions validated\n", grade.count);
        free(data);
    }
    puts("color grading: identity, interpolation, stages, military shadows, region blending and corrupt data passed");
    return 0;
}