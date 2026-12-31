/* Power Plant blackouts: the exported MN9W section and src/map_lights.h's volume timers / flicker / lightmap swap.
   map_lights_test <stages/egp dir> */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "level.h"
#include "map_lights.h"

#define DT (1.0f / 60.0f)

static int dark_batches(const Level *lv, const MapLights *m, int area) {
    int n = 0;
    for (uint32_t i = 0; i < lv->batch_count; i++) {
        if (lv->batch_light_area[i] != area) {
            assert(lv->batches[i].lightmap == m->base[i]);
            continue;
        }
        if (lv->batches[i].lightmap == m->base[i] + 1) n++;
        else assert(lv->batches[i].lightmap == m->base[i]);
    }
    return n;
}

/* Runs until t seconds, returns the lights-off events seen. */
static int run(MapLights *m, Level *lv, float *t, float until, float y, float z) {
    int offs = 0;
    while (*t + DT * 0.5f < until) {
        map_lights_update(m, lv, y, z, DT);
        offs += !!(m->events & MAP_LIGHTS_EV_OFF);
        *t += DT;
    }
    return offs;
}

int main(int argc, char **argv) {
    assert(argc >= 2);
    char path[1024], error[256];
    static Level lv;
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&lv, path, error, sizeof(error)) == 0);
    assert(lv.batch_light_area && lv.light_volume_count == 5);
    int per_area[LEVEL_LIGHT_AREAS] = {0};
    for (uint32_t i = 0; i < lv.batch_count; i++)
        if (lv.batch_light_area[i] >= 0) per_area[lv.batch_light_area[i]]++;
    for (int a = 0; a < 4; a++) assert(per_area[a] > 50);
    /* MapLightsVolume_2: Area01, TimeOn 6 / TimeOff 3.5, covering the stage start. */
    const LevelLightVolume *first = &lv.light_volumes[0];
    assert(first->area == 0 && fabsf(first->time_on - 6.0f) < 1e-4f && fabsf(first->time_off - 3.5f) < 1e-4f);
    assert(first->box[0] < 2689.0f && first->box[2] > 2689.0f);

    MapLights m;
    assert(map_lights_init(&m, &lv));
    const float y = 2689.0f, z = 0.0f;
    float t = 0.0f;
    /* Entering clamps the default 10 s to TimeOn. */
    assert(run(&m, &lv, &t, 5.95f, y, z) == 0 && dark_batches(&lv, &m, 0) == 0);
    assert(run(&m, &lv, &t, 6.02f, y, z) == 1 && dark_batches(&lv, &m, 0) == 0);  /* flicker: 0.3 first */
    run(&m, &lv, &t, 6.06f, y, z);
    assert(dark_batches(&lv, &m, 0) == per_area[0]);
    run(&m, &lv, &t, 6.11f, y, z);
    assert(dark_batches(&lv, &m, 0) == 0);
    assert(run(&m, &lv, &t, 9.4f, y, z) == 0 && dark_batches(&lv, &m, 0) == per_area[0]);
    /* Back on after TimeOff 3.5: the reversed flicker ends lit. */
    run(&m, &lv, &t, 9.85f, y, z);
    assert(m.on[0] && dark_batches(&lv, &m, 0) == 0);
    assert(run(&m, &lv, &t, 15.4f, y, z) == 0);
    assert(run(&m, &lv, &t, 15.9f, y, z) == 1 && !m.on[0]);
    /* Leaving in the dark: the area keeps ticking until its lights are back, then stops. */
    const float outside = lv.light_volumes[lv.light_volume_count - 1].box[2] + 5000.0f;
    run(&m, &lv, &t, 19.5f, outside, z);
    assert(m.on[0] && dark_batches(&lv, &m, 0) == 0);
    assert(run(&m, &lv, &t, 40.0f, outside, z) == 0 && m.on[0]);
    /* A restart restores every batch. */
    run(&m, &lv, &t, 41.0f, y, z);
    map_lights_reset(&m, &lv);
    assert(dark_batches(&lv, &m, 0) == 0 && m.time_left[0] == MAP_LIGHTS_TIME_LEFT);
    map_lights_free(&m);

    if (argc >= 3) {
        static AudioBank bank;
        assert(audio_load(&bank, argv[2], error, sizeof(error)) == 0);
        assert(audio_find_cue(&bank, "power_cut") >= 0);
        audio_free(&bank);
    }
    level_free(&lv);
    puts("map lights ok");
    return 0;
}
