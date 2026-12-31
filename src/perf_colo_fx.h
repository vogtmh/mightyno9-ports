#ifndef MN9_PERF_COLO_FX_H
#define MN9_PERF_COLO_FX_H

#include "particles.h"
#include "perf_test.h"
#include "perf_trace.h"

enum { COLO_FX_SYSTEM_KINDS = 64, COLO_FX_WINDOW = 60,
       COLO_FX_WINDOWS = (PERF_COLO_CLOUD_FRAMES + COLO_FX_WINDOW - 1) / COLO_FX_WINDOW };

typedef struct {
    unsigned us, vertices, limited;
} ColoFxWork;

typedef struct {
    unsigned system, mesh;
    ColoFxWork tick, all, slow;
} ColoFxSystem;

typedef struct {
    unsigned frames, slow, build_us, upload_us, vertices, peak_vertices;
} ColoFxTotals;

typedef struct {
    unsigned vertices, batches, boss_vertices, draw_order;
} ColoFxSignature;

typedef struct {
    ColoFxSignature baseline[PERF_COLO_CLOUD_FRAMES];
    unsigned mismatches;
    ColoFxTotals cohorts[2], windows[COLO_FX_WINDOWS];
    ColoFxSystem systems[COLO_FX_SYSTEM_KINDS];
    unsigned count, overflow;
} PerfColoFx;

static inline void perf_colo_fx_emitter(void *data, unsigned system, int mesh, unsigned vertices,
                                        unsigned limited, unsigned us) {
    PerfColoFx *p = data;
    unsigned i = 0;
    while (i < p->count && (p->systems[i].system != system || p->systems[i].mesh != (unsigned)mesh)) i++;
    if (i == p->count) {
        if (i == COLO_FX_SYSTEM_KINDS) {
            p->overflow = 1;
            return;
        }
        p->systems[i].system = system;
        p->systems[i].mesh = (unsigned)mesh;
        p->count++;
    }
    ColoFxWork *w = &p->systems[i].tick;
    w->us += us;
    w->vertices += vertices;
    w->limited += limited;
}

static inline void perf_colo_fx_clear_tick(PerfColoFx *p) {
    for (unsigned i = 0; i < p->count; i++) p->systems[i].tick = (ColoFxWork){0};
}

static inline void perf_colo_fx_add_totals(ColoFxTotals *t, int slow, unsigned build_us, unsigned upload_us,
                                           unsigned vertices) {
    t->frames++;
    t->slow += slow;
    t->build_us += build_us;
    t->upload_us += upload_us;
    t->vertices += vertices;
    if (vertices > t->peak_vertices) t->peak_vertices = vertices;
}

static inline void perf_colo_fx_add_work(ColoFxWork *total, const ColoFxWork *tick) {
    total->us += tick->us;
    total->vertices += tick->vertices;
    total->limited += tick->limited;
}

static inline void perf_colo_fx_sample(PerfColoFx *p, int detail, unsigned tick, uint64_t interval_us,
                                       unsigned build_us, unsigned upload_us, ColoFxSignature signature) {
    if (tick >= PERF_COLO_CLOUD_FRAMES) return;
    const int slow = interval_us > (unsigned)(PERF_TEST_SLOW_MS * 1000);
    perf_colo_fx_add_totals(&p->cohorts[slow], slow, build_us, upload_us, signature.vertices);
    perf_colo_fx_add_totals(&p->windows[tick / COLO_FX_WINDOW], slow, build_us, upload_us, signature.vertices);
    if (!detail) {
        p->baseline[tick] = signature;
        return;
    }
    const ColoFxSignature *b = &p->baseline[tick];
    p->mismatches += b->vertices != signature.vertices || b->batches != signature.batches ||
                     b->boss_vertices != signature.boss_vertices || b->draw_order != signature.draw_order;
    for (unsigned i = 0; i < p->count; i++) {
        ColoFxSystem *s = &p->systems[i];
        perf_colo_fx_add_work(&s->all, &s->tick);
        if (slow) perf_colo_fx_add_work(&s->slow, &s->tick);
    }
}

static inline void perf_colo_fx_totals(PerfTrace *trace, const char *zone, const char *cohort, unsigned first_tick,
                                       const ColoFxTotals *t) {
    if (t->frames) perf_trace_line(trace, "U\t%s\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                                   zone, cohort, first_tick, t->frames, t->slow, t->build_us, t->upload_us,
                                   t->vertices, t->peak_vertices);
}

static inline int perf_colo_fx_report(PerfColoFx *p, PerfTrace *trace, const EffectLibrary *lib,
                                      const char *zone, int detail, unsigned boss_vertices) {
    for (int i = 0; i < 2; i++) perf_colo_fx_totals(trace, zone, i ? "slow" : "on_time", 0, &p->cohorts[i]);
    for (unsigned i = 0; i < COLO_FX_WINDOWS; i++)
        perf_colo_fx_totals(trace, zone, "window", i * COLO_FX_WINDOW + 1, &p->windows[i]);
    memset(p->cohorts, 0, sizeof(p->cohorts));
    memset(p->windows, 0, sizeof(p->windows));
    if (!detail) return 1;

    unsigned profiled_vertices = 0, profiled_us = 0;
    for (unsigned i = 0; i < p->count; i++) {
        unsigned best = i;
        for (unsigned j = i + 1; j < p->count; j++) {
            const ColoFxSystem *a = &p->systems[j], *b = &p->systems[best];
            if (a->slow.us > b->slow.us || (a->slow.us == b->slow.us && a->all.us > b->all.us)) best = j;
        }
        const ColoFxSystem top = p->systems[best];
        p->systems[best] = p->systems[i];
        p->systems[i] = top;
        if (!top.all.us && !top.all.vertices && !top.all.limited) continue;
        profiled_vertices += top.all.vertices;
        profiled_us += top.all.us;
        perf_trace_line(trace, "E\t%s\t%s\t%s\t%u\t%u\t%u\t%u\t%u\t%u\n", zone,
                        lib->systems[top.system].name, top.mesh ? "mesh" : "sprite_or_ribbon",
                        top.all.us, top.all.vertices, top.all.limited, top.slow.us, top.slow.vertices, top.slow.limited);
    }
    perf_trace_line(trace, "I\t%s\t%u\t%u\t%u\n", zone, p->mismatches, profiled_vertices, boss_vertices);
    return !p->overflow && profiled_us && profiled_vertices == boss_vertices;
}

#endif
