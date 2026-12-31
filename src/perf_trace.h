#ifndef MN9_PERF_TRACE_H
#define MN9_PERF_TRACE_H

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* Session performance trace: one tab-separated line per second of gameplay plus one per hitch. Lines are formatted
   on the main thread into two text buffers; the platform appends a full one to the card on a background thread. */
enum { PERF_TRACE_TEXT = 16384 };
#define PERF_TRACE_HITCH_MS 25.0f
#define PERF_TRACE_SLOW_MS 17.5f  /* missed the 60 Hz vblank */
#define PERF_TRACE_FLUSH_S 10.0
#define PERF_TRACE_PARTIAL_FRAMES 30  /* a shorter second cut off by a pause or a death is dropped */

typedef struct {
    float frame_ms, pre_ms, logic_ms, wait_ms, skin_ms, draw_ms, present_ms;
    float y, z;
    int stage, character, boss, enemies;
    unsigned fx_vertices, draws, triangles;
    unsigned heap_kib, free_main_kib, free_cdram_kib;  /* latest memory sample (the caller refreshes it about twice a second) */
} PerfTraceFrame;

typedef struct {
    char text[2][PERF_TRACE_TEXT];
    unsigned used[2];
    int fill;                /* the buffer being appended to; the other one may still be on its way to the card */
    unsigned dropped;        /* lines lost because the fill buffer was full */
    unsigned records;        /* R and H lines so far: no file before the first one */
    double last_flush;
    unsigned frames, slow;
    int enemies;
    unsigned heap_kib, free_main_kib, free_cdram_kib;  /* peak heap, lowest free memory of the second */
    float max_ms;
    double frame_ms, pre_ms, logic_ms, wait_ms, skin_ms, draw_ms, present_ms, fx_vertices, draws, triangles;
    PerfTraceFrame last;     /* position and boss state for a second cut off by an inactive frame */
} PerfTrace;

static inline void perf_trace_line(PerfTrace *t, const char *fmt, ...) {
    char *at = t->text[t->fill] + t->used[t->fill];
    const unsigned room = PERF_TRACE_TEXT - t->used[t->fill];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(at, room, fmt, ap);
    va_end(ap);
    if (n < 0 || (unsigned)n >= room) {
        *at = 0;
        t->dropped++;
        return;
    }
    t->used[t->fill] += (unsigned)n;
}

static inline void perf_trace_reset_second(PerfTrace *t) {
    t->frames = t->slow = 0;
    t->enemies = 0;
    t->heap_kib = 0;
    t->free_main_kib = t->free_cdram_kib = ~0u;
    t->max_ms = 0;
    t->frame_ms = t->pre_ms = t->logic_ms = t->wait_ms = t->skin_ms = t->draw_ms = t->present_ms = 0;
    t->fx_vertices = t->draws = t->triangles = 0;
}

/* The file's comment lines: title and column names. */
static inline void perf_trace_header(PerfTrace *t, const char *version, const char *started) {
    perf_trace_line(t, "# Mighty No. 9 Vita %s performance trace, started %s\n"
                       "# R = one second of gameplay, H = one frame over %.0f ms, S = settings, D = dropped lines; "
                       "times in ms (means per frame), positions in world units\n"
                       "#R\ttime\tstage\tcharacter\ty\tz\tframes\tfps\tmax_ms\tslow\tpre\tlogic\tgpu_wait\tskin_cull\t"
                       "draw\tpresent\tenemies\tfx_verts\tdraws\ttris\tboss\theap_kib\tfree_main_kib\tfree_cdram_kib\n"
                       "#H\ttime\tstage\tcharacter\ty\tz\tframe_ms\tpre\tlogic\tgpu_wait\tskin_cull\tdraw\tpresent\t"
                       "enemies\tfx_verts\tdraws\ttris\tboss\n",
                    version, started, PERF_TRACE_HITCH_MS);
}

static inline void perf_trace_init(PerfTrace *t, const char *version, const char *started) {
    memset(t, 0, sizeof(*t));
    perf_trace_header(t, version, started);
    perf_trace_reset_second(t);
}

static inline void perf_trace_second(PerfTrace *t, double now, const PerfTraceFrame *f) {
    const double n = t->frames;
    perf_trace_line(t, "R\t%.1f\t%d\t%d\t%.0f\t%.0f\t%u\t%.1f\t%.1f\t%u\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%.0f\t%.0f\t%.0f\t%d\t%u\t%u\t%u\n",
                    now, f->stage, f->character, f->y, f->z, t->frames, t->frames * 1000.0 / t->frame_ms, t->max_ms,
                    t->slow, t->pre_ms / n, t->logic_ms / n, t->wait_ms / n, t->skin_ms / n, t->draw_ms / n,
                    t->present_ms / n, t->enemies, t->fx_vertices / n, t->draws / n, t->triangles / n, f->boss,
                    t->heap_kib, t->free_main_kib, t->free_cdram_kib);
    t->records++;
}

/* One frame; inactive frames (menus, cinematics, loading, deaths) end the current second. */
static inline void perf_trace_frame(PerfTrace *t, double now, int active, const PerfTraceFrame *f) {
    if (!active) {
        if (t->frames >= PERF_TRACE_PARTIAL_FRAMES) perf_trace_second(t, now, &t->last);
        perf_trace_reset_second(t);
        return;
    }
    t->last = *f;
    if (f->frame_ms > PERF_TRACE_HITCH_MS) {
        perf_trace_line(t, "H\t%.2f\t%d\t%d\t%.0f\t%.0f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%u\t%u\t%u\t%d\n", now,
                        f->stage, f->character, f->y, f->z, f->frame_ms, f->pre_ms, f->logic_ms, f->wait_ms, f->skin_ms,
                        f->draw_ms, f->present_ms, f->enemies, f->fx_vertices, f->draws, f->triangles, f->boss);
        t->records++;
    }
    t->frames++;
    t->slow += f->frame_ms > PERF_TRACE_SLOW_MS;
    if (f->frame_ms > t->max_ms) t->max_ms = f->frame_ms;
    if (f->enemies > t->enemies) t->enemies = f->enemies;
    if (f->heap_kib > t->heap_kib) t->heap_kib = f->heap_kib;
    if (f->free_main_kib < t->free_main_kib) t->free_main_kib = f->free_main_kib;
    if (f->free_cdram_kib < t->free_cdram_kib) t->free_cdram_kib = f->free_cdram_kib;
    t->frame_ms += f->frame_ms;
    t->pre_ms += f->pre_ms;
    t->logic_ms += f->logic_ms;
    t->wait_ms += f->wait_ms;
    t->skin_ms += f->skin_ms;
    t->draw_ms += f->draw_ms;
    t->present_ms += f->present_ms;
    t->fx_vertices += f->fx_vertices;
    t->draws += f->draws;
    t->triangles += f->triangles;
    if (t->frame_ms >= 1000.0) {
        perf_trace_second(t, now, f);
        perf_trace_reset_second(t);
    }
}

/* Whether the fill buffer should go to the card now: every PERF_TRACE_FLUSH_S, when half full, or when forced
   (menus, where the game may be closed). */
static inline int perf_trace_due(const PerfTrace *t, double now, int force) {
    if (!t->records || !t->used[t->fill]) return 0;
    return force || now - t->last_flush >= PERF_TRACE_FLUSH_S || t->used[t->fill] >= PERF_TRACE_TEXT / 2;
}

/* Hands out the fill buffer and switches to the other one, which the caller must have finished writing. */
static inline const char *perf_trace_take(PerfTrace *t, double now, unsigned *length) {
    const int full = t->fill;
    *length = t->used[full];
    t->fill ^= 1;
    t->used[t->fill] = 0;
    t->last_flush = now;
    if (t->dropped) {
        const unsigned dropped = t->dropped;
        t->dropped = 0;
        perf_trace_line(t, "D\t%.1f\t%u\n", now, dropped);
    }
    return t->text[full];
}

#endif
