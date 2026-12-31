#ifndef MN9_PERF_BOSS_CARDS_H
#define MN9_PERF_BOSS_CARDS_H

#include "perf_test.h"
#include "perf_trace.h"
#include "stage_select.h"

enum { CARD_BASE, CARD_NO_MOVIE, CARD_NO_BLOOM, CARD_NO_ROOM, CARD_NO_FX, CARD_NO_MOVIE_BLOOM,
       CARD_NO_MOVIE_ADD, CARD_NO_LOWRES_FX, CARD_NO_FULLRES_FX, CARD_SIMPLE_BLOOM, CARD_REDUCED_SCENE,
       CARD_REDUCED_SIMPLE, CARD_REDUCED_NO_BLOOM, CARD_NO_BOSS, CARD_OLD_MATERIAL,
       CARD_STILL_ROOM, CARD_VARIANTS };
enum { CARD_WAIT, CARD_SAMPLE, CARD_COMPLETE, CARD_TIMEOUT, CARD_OVERFLOW };
#define CARD_STALL_US UINT64_C(15000000)
#if defined(MN9_PORT) && !defined(__ANDROID__)
enum { CARD_SAMPLE_LIMIT = 16384 };  /* The headless desktop renderer is not capped by vsync. */
#else
enum { CARD_SAMPLE_LIMIT = 1024 };
#endif

typedef struct {
    PerfTraceFrame timing;
    uint64_t interval_us;
    unsigned tick, fx_draws, movie_quads, movie_draws, movie_us, fx_lowres_batches, boss_draws;
    unsigned scene_width, fx_lowres_width;
    int bloom, target, simple_bloom;
} PerfCardFrame;

typedef struct {
    FILE *file;
    int stage, variant, stage_count, failed, ready, baseline_only, colo_compare;
    unsigned count;
    uint64_t started, previous, changed;
    PerfCardFrame frames[CARD_SAMPLE_LIMIT];
} PerfBossCards;

static inline const char *perf_card_variant(int variant) {
    static const char *const names[] = {"base", "no_movie", "no_bloom", "no_room", "no_fx", "no_movie_bloom",
                                        "no_movie_add", "no_lowres_fx", "no_fullres_fx", "simple_bloom",
                                        "reduced_scene", "reduced_simple", "reduced_no_bloom", "no_boss", "old_material",
                                        "still_room"};
    return names[variant];
}

static inline int perf_card_reduced(int variant) {
    return variant == CARD_REDUCED_SCENE || variant == CARD_REDUCED_SIMPLE || variant == CARD_REDUCED_NO_BLOOM;
}

static inline int perf_card_simple(int variant) {
    return variant == CARD_SIMPLE_BLOOM || variant == CARD_REDUCED_SIMPLE || variant == CARD_NO_BOSS ||
           variant == CARD_OLD_MATERIAL || variant == CARD_STILL_ROOM;
}

static inline int perf_card_no_bloom(int variant) {
    return variant == CARD_NO_BLOOM || variant == CARD_NO_MOVIE_BLOOM || variant == CARD_REDUCED_NO_BLOOM;
}

static inline unsigned perf_card_passes(int stage, int colo_compare) {
    const unsigned original = (1u << (CARD_NO_FX + 1)) - 1;
    switch (stage) {
    case STAGE_CITY:
    case STAGE_PRISON: return original | (1u << CARD_NO_MOVIE_BLOOM) | (1u << CARD_NO_MOVIE_ADD);
    case STAGE_MILITARY_BASE:
    case STAGE_ROBOT_FACTORY: return original | (1u << CARD_NO_MOVIE_ADD);
    case STAGE_OIL_PLATFORM: return original | (1u << CARD_NO_LOWRES_FX) | (1u << CARD_NO_FULLRES_FX);
    case STAGE_COLOSSEUM:
        if (colo_compare)
            return (original & ~(1u << CARD_NO_FX)) | (1u << CARD_SIMPLE_BLOOM) | (1u << CARD_REDUCED_SCENE) |
                   (1u << CARD_REDUCED_SIMPLE) | (1u << CARD_REDUCED_NO_BLOOM) | (1u << CARD_NO_BOSS) |
                   (1u << CARD_OLD_MATERIAL) | (1u << CARD_STILL_ROOM);
        return 1u << CARD_BASE;
    default: return 1u << CARD_BASE;
    }
}

static inline int perf_cards_next(PerfBossCards *test, int valid) {
    test->failed |= !valid;
    test->ready = 0;
    if (!test->baseline_only && (valid || test->variant != CARD_BASE)) {
        const unsigned passes = perf_card_passes(test->stage, test->colo_compare);
        while (++test->variant < CARD_VARIANTS)
            if (passes & (1u << test->variant)) return 1;
    }
    test->variant = CARD_BASE;
    return ++test->stage < test->stage_count;
}

static inline void perf_cards_begin(PerfBossCards *test, uint64_t now) {
    test->ready = 1;
    test->count = 0;
    test->started = test->previous = test->changed = now;
}

static inline int perf_cards_frame(PerfBossCards *test, int tick, uint64_t now, PerfCardFrame frame) {
    const uint64_t interval = now - test->previous;
    test->previous = now;
    if (tick < 0) {
        if (test->count) return CARD_COMPLETE;
        return now - test->started >= (uint64_t)(PERF_TEST_SCENE_WAIT_S * 1000000.0f) ? CARD_TIMEOUT : CARD_WAIT;
    }
    if (!test->count || (unsigned)tick != test->frames[test->count - 1].tick) test->changed = now;
    if (now - test->changed >= CARD_STALL_US) return CARD_TIMEOUT;
    if (test->count == CARD_SAMPLE_LIMIT) return CARD_OVERFLOW;
    frame.tick = (unsigned)tick;
    frame.interval_us = interval;
    test->frames[test->count++] = frame;
    return CARD_SAMPLE;
}

/* Buffer rows until the card ends: no formatting or file writes in the measured window. */
static inline int perf_cards_report(const PerfBossCards *test, const char *stage, int complete) {
    const char *variant = perf_card_variant(test->variant);
    static uint64_t intervals[CARD_SAMPLE_LIMIT];
    uint64_t elapsed_us = 0;
    unsigned slow = 0, near_30 = 0;
    for (unsigned i = 0; i < test->count; i++) {
        const PerfCardFrame *f = &test->frames[i];
        const PerfTraceFrame *t = &f->timing;
        intervals[i] = f->interval_us;
        elapsed_us += f->interval_us;
        slow += f->interval_us > (unsigned)(PERF_TEST_SLOW_MS * 1000);
        near_30 += f->interval_us >= 32000;
        if (fprintf(test->file, "C\t%s\t%s\t%u\t%u\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f"
                               "\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%d\t%d\t%u\t%u\t%u\t%u\t%u\t%u\t%d\t%u\n",
                    stage, variant, i, f->tick, f->interval_us / 1000.0, t->frame_ms, t->pre_ms, t->logic_ms,
                    t->wait_ms, t->skin_ms, t->draw_ms, t->present_ms, t->draws, t->triangles, t->fx_vertices, f->fx_draws,
                    f->movie_quads, f->movie_draws, f->movie_us, f->bloom, f->target, t->heap_kib,
                    t->free_main_kib, t->free_cdram_kib, f->fx_lowres_batches, f->scene_width, f->fx_lowres_width,
                    f->simple_bloom, f->boss_draws) < 0) return 0;
    }
    if (!complete) return 1;
    const unsigned n = test->count;
    qsort(intervals, n, sizeof(*intervals), perf_log_compare);
    return fprintf(test->file, "B\t%s\t%s\t%u\t%u\t%u\t%.2f\t%.3f\t%.3f\t%.3f\t%.3f\t%.1f\t%.1f\n",
                   stage, variant, n, test->frames[0].tick, test->frames[n - 1].tick, 1000000.0 * n / elapsed_us,
                   intervals[(n * 50 + 99) / 100 - 1] / 1000.0, intervals[(n * 95 + 99) / 100 - 1] / 1000.0,
                   intervals[(n * 99 + 99) / 100 - 1] / 1000.0, intervals[n - 1] / 1000.0, 100.0 * slow / n,
                   100.0 * near_30 / n) >= 0;
}

#endif
