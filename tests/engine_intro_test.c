/* The packaged engine intro plays through at any frame rate; anything else is refused. */
#include <assert.h>
#include <stdio.h>
#include "engine_intro.h"

static uint8_t *load(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    assert(f && fseek(f, 0, SEEK_END) == 0);
    *size = (size_t)ftell(f);
    rewind(f);
    uint8_t *data = malloc(*size);
    assert(data && fread(data, 1, *size, f) == *size);
    fclose(f);
    return data;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    EngineIntro v;
    size_t size;
    assert(engine_intro_open(&v, NULL, 0) < 0 && !v.plm && !v.pcm);
    uint8_t *junk = malloc(4096);
    memset(junk, 0xB3, 4096);
    assert(engine_intro_open(&v, junk, 4096) < 0 && !v.plm && !v.pcm);

    uint8_t *data = load(argv[1], &size);
    assert(engine_intro_open(&v, data, size) == 0);
    const int stride = v.width * 4 + 32;
    uint8_t *rgba = calloc((size_t)stride, (size_t)v.height);
    const double seconds = (double)v.pcm_frames / ENGINE_INTRO_RATE;
    assert(rgba && v.width >= 960 && v.height >= 544 && v.pcm && fabs(seconds - 7.0) < 0.1);
    int loudest = 0;
    for (unsigned i = 0; i < v.pcm_frames * 2; i++) loudest = abs(v.pcm[i]) > loudest ? abs(v.pcm[i]) : loudest;
    assert(loudest > 8000);

    /* A display at the picture rate shows every picture once, also with jitter. */
    int changed = 0;
    for (int i = 0; i < 60; i++) changed += engine_intro_step(&v, (i + (i % 3 - 1) * 0.2) / v.fps, rgba, stride);
    assert(changed == 60 && v.shown == 59 && !v.ended);
    assert(!engine_intro_step(&v, 59.0 / v.fps, rgba, stride));

    /* A hitch catches up instead of falling behind the sound; the end is reached once. */
    assert(engine_intro_step(&v, 4.0, rgba, stride) && v.shown == engine_intro_due(4.0, v.fps));
    assert(engine_intro_step(&v, 60.0, rgba, stride) && v.ended && fabs(v.shown / v.fps - seconds) < 0.2);
    assert(!engine_intro_step(&v, 61.0, rgba, stride));
    engine_intro_close(&v);
    assert(!v.plm && !v.pcm);
    free(rgba);
    return 0;
}
