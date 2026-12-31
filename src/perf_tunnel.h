#ifndef MN9_PERF_TUNNEL_H
#define MN9_PERF_TUNNEL_H

#include "perf_test.h"
#include "stage_select.h"

typedef struct {
    int active, stage, ray;
    StageProgress progress;
    PerfTestZone zones[2];
    char names[2][32];
} PerfTunnel;

static inline void perf_tunnel_start(PerfTunnel *t, const StageProgress *progress, int ray) {
    *t = (PerfTunnel){.active = 1, .stage = STAGE_CITY, .ray = ray, .progress = *progress};
}

static inline int perf_tunnel_next(PerfTunnel *t) {
    do t->stage++;
    while (t->stage == STAGE_PRISON || t->stage == STAGE_COLOSSEUM);
    if (t->stage >= SELECT_STAGE_COUNT || (t->stage == STAGE_RAY && !t->ray)) t->active = 0;
    return t->active;
}

static inline const PerfTestZone *perf_tunnel_zones(PerfTunnel *t, const char *stage) {
    static const char *const parts[] = {"early", "late"};
    static const float times[] = {1.0f, 4.5f};
    for (unsigned part = 0; part < 2; part++) {
        snprintf(t->names[part], sizeof(t->names[part]), "%s_%s", stage, parts[part]);
        t->zones[part] = (PerfTestZone){t->names[part], PERF_TEST_SCENE, 0, 0, PERF_SCENE_TUNNEL, times[part]};
    }
    return t->zones;
}

#endif
