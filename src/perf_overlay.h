#ifndef MN9_PERF_OVERLAY_H
#define MN9_PERF_OVERLAY_H
/* The performance bar of the Link's Awakening DX HD port (vita/framework/src/overlay.cpp): a 38 px strip at the
   bottom of the 960x544 view with the frame rate in a 3x5 pixel font, a frame-rate graph (60 quarter-second samples),
   optional stage position, memory and timings. It builds flat coloured quads for either renderer. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "pause_menu.h"

#define PERF_OVERLAY_HISTORY 60
#define PERF_OVERLAY_HEIGHT 38
#define PERF_OVERLAY_MAX_QUADS 1536

typedef struct {
    float fps, target;
    float cpu_ms, cull_ms, draw_ms, wait_ms;  /* < 0: not measured on this platform */
    size_t memory_used, memory_budget;         /* Android: RSS and total device RAM; budget 0: unknown */
    size_t free_main, free_graphics;
    unsigned draws, triangles;
    int heap_only, resident, free_known;
    int position_known;  /* y, z: Beck's stage coordinates (along the stage, height) */
    float y, z;
} PerfOverlaySample;

typedef struct {
    PerfOverlaySample current, history[PERF_OVERLAY_HISTORY];
    unsigned count, next, frames;
    float elapsed;
} PerfOverlay;

/* The top edge is shifted right by slant. Colour as vita2d's RGBA8: 0xAABBGGRR. */
typedef struct { float x, y, w, h, slant; uint32_t color; } PerfOverlayQuad;

enum { PERF_WHITE = 0xFFF4F7F4u, PERF_MUTED = 0xFFCFD3CAu, PERF_GREEN = 0xFFA6E691u, PERF_ORANGE = 0xFF8AC1FFu,
       PERF_RED = 0xFF8080FFu, PERF_BACK = 0xDC12160Fu, PERF_GRAPH = 0xFF26302Bu, PERF_DIVIDER = 0xFF46514Bu };

/* Counts a presented frame of dt wall seconds; every quarter second gives the frame rate for perf_overlay_record. */
static inline int perf_overlay_tick(PerfOverlay *o, float dt, float *fps) {
    o->frames++;
    o->elapsed += dt;
    if (o->elapsed < .25f) return 0;
    *fps = (float)o->frames / o->elapsed;
    o->frames = 0;
    o->elapsed = 0;
    return 1;
}

static inline void perf_overlay_record(PerfOverlay *o, const PerfOverlaySample *sample) {
    o->current = *sample;
    o->history[o->next] = *sample;
    o->next = (o->next + 1) % PERF_OVERLAY_HISTORY;
    if (o->count < PERF_OVERLAY_HISTORY) o->count++;
}

static inline uint32_t perf_fps_color(const PerfOverlaySample *s) {
    const float ratio = s->fps / (s->target > 1 ? s->target : 1);
    return ratio >= .95f ? PERF_GREEN : ratio >= .75f ? PERF_ORANGE : PERF_RED;
}

static inline uint32_t perf_memory_color(const PerfOverlaySample *s) {
    if (!s->memory_budget) return PERF_MUTED;
    if (s->resident) return PERF_GREEN;
    const double ratio = (double)s->memory_used / (double)s->memory_budget;
    return ratio < .8 ? PERF_GREEN : ratio < .9 ? PERF_ORANGE : PERF_RED;
}

typedef struct { PerfOverlayQuad *quads; int count, maximum; } PerfQuadList;

static inline void perf_quad(PerfQuadList *list, float x, float y, float w, float h, uint32_t color, float slant) {
    if (list->count < list->maximum) list->quads[list->count++] = (PerfOverlayQuad){x, y, w, h, slant, color};
}

/* Rows of 3 bits, the high bit the left column. */
static const struct { char c; uint8_t rows[5]; } perf_font[] = {
    {'0', {7, 5, 5, 5, 7}}, {'1', {2, 6, 2, 2, 7}}, {'2', {7, 1, 7, 4, 7}}, {'3', {7, 1, 7, 1, 7}},
    {'4', {5, 5, 7, 1, 1}}, {'5', {7, 4, 7, 1, 7}}, {'6', {7, 4, 7, 5, 7}}, {'7', {7, 1, 1, 1, 1}},
    {'8', {7, 5, 7, 5, 7}}, {'9', {7, 5, 7, 1, 7}}, {'A', {2, 5, 7, 5, 5}}, {'B', {6, 5, 6, 5, 6}},
    {'C', {3, 4, 4, 4, 3}}, {'D', {6, 5, 5, 5, 6}}, {'E', {7, 4, 6, 4, 7}}, {'F', {7, 4, 6, 4, 4}},
    {'G', {3, 4, 5, 5, 3}}, {'H', {5, 5, 7, 5, 5}}, {'I', {7, 2, 2, 2, 7}}, {'J', {1, 1, 1, 5, 2}},
    {'K', {5, 5, 6, 5, 5}}, {'L', {4, 4, 4, 4, 7}}, {'M', {5, 7, 7, 5, 5}}, {'N', {6, 5, 5, 5, 5}},
    {'O', {2, 5, 5, 5, 2}}, {'P', {6, 5, 6, 4, 4}}, {'Q', {2, 5, 5, 6, 3}}, {'R', {6, 5, 6, 5, 5}},
    {'S', {3, 4, 2, 1, 6}}, {'T', {7, 2, 2, 2, 2}}, {'U', {5, 5, 5, 5, 7}}, {'V', {5, 5, 5, 5, 2}},
    {'W', {5, 5, 7, 7, 5}}, {'X', {5, 5, 2, 5, 5}}, {'Y', {5, 5, 2, 2, 2}}, {'Z', {7, 1, 2, 4, 7}},
    {'.', {0, 0, 0, 0, 2}}, {':', {0, 2, 0, 2, 0}}, {'/', {1, 1, 2, 4, 4}}, {'-', {0, 0, 7, 0, 0}},
    {'%', {5, 1, 2, 4, 5}}, {'|', {2, 2, 2, 2, 2}},
};

/* Text vertically centred in the bar; returns the x after the last cell. Lit runs of a glyph row are one quad. */
static inline float perf_text(PerfQuadList *list, float left, const char *value, float scale, uint32_t color) {
    for (; *value; value++, left += 4 * scale) {
        const char c = *value >= 'a' && *value <= 'z' ? (char)(*value - 32) : *value;
        for (size_t glyph = 0; glyph < sizeof(perf_font) / sizeof(perf_font[0]); glyph++) {
            if (perf_font[glyph].c != c) continue;
            for (int row = 0; row < 5; row++)
                for (int column = 0; column < 3;) {
                    if (!(perf_font[glyph].rows[row] & (4 >> column))) { column++; continue; }
                    int end = column;
                    while (end < 3 && (perf_font[glyph].rows[row] & (4 >> end))) end++;
                    perf_quad(list, left + column * scale, 19 - 2.5f * scale + row * scale, (end - column) * scale, scale,
                              color, 0);
                    column = end;
                }
            break;
        }
    }
    return left;
}

static inline float perf_text_width(const char *value, float scale) { return strlen(value) * 4 * scale - scale; }

static inline void perf_graph(PerfQuadList *list, const PerfOverlay *o, float left, float width) {
    perf_quad(list, left, 7, width, 24, PERF_GRAPH, 0);
    const float step = width / PERF_OVERLAY_HISTORY;
    for (unsigned index = 0; index < o->count; index++) {
        const PerfOverlaySample *s = &o->history[(o->next + PERF_OVERLAY_HISTORY - o->count + index) % PERF_OVERLAY_HISTORY];
        const float ratio = s->fps / (s->target > 1 ? s->target : 1), height = 22 * (ratio < 0 ? 0 : ratio > 1 ? 1 : ratio);
        perf_quad(list, left + (PERF_OVERLAY_HISTORY - o->count + index) * step, 30 - height, step > 1 ? step : 1,
                  height > 1 ? height : 1, perf_fps_color(s), 0);
    }
}

static inline void perf_memory_bar(PerfQuadList *list, const PerfOverlaySample *s, float left, float width) {
    const double blocks = s->memory_budget ? 10.0 * (double)s->memory_used / (double)s->memory_budget : 0;
    const int partial = s->resident && blocks > 0 && blocks < 1;
    const int filled = partial ? 0 : (int)lround(blocks);
    const float step = width / 10;
    for (int index = 0; index < 10; index++) {
        const float start = left + index * step;
        if (index < filled) perf_quad(list, start, 10, step - 4, 18, perf_memory_color(s), 4);
        else {
            perf_quad(list, start + 4, 10, step - 4, 1, PERF_MUTED, 0);
            perf_quad(list, start, 27, step - 4, 1, PERF_MUTED, 0);
            perf_quad(list, start, 10, 1, 18, PERF_MUTED, 4);
            perf_quad(list, start + step - 5, 10, 1, 18, PERF_MUTED, 4);
            if (index == 0 && partial)
                perf_quad(list, start, 10, fmaxf(1, (step - 4) * (float)blocks), 18, perf_memory_color(s), 4);
        }
    }
}

static inline void perf_memory_text(const PerfOverlaySample *s, char *text, size_t size) {
    if (s->memory_budget)
        snprintf(text, size, "%s %u/%u MB", s->resident ? "RSS" : s->heap_only ? "RAM HEAP" : "RAM",
                 (unsigned)(s->memory_used >> 20), (unsigned)(s->memory_budget >> 20));
    else snprintf(text, size, "RAM N/A");
}

static inline int perf_overlay_visible(int mode) {
    return (mode >= PAUSE_PERF_FPS && mode <= PAUSE_PERF_LOG) || mode == PAUSE_PERF_PERFORMANCE;
}

static inline int perf_overlay_has_memory(int mode) {
    return mode == PAUSE_PERF_GRAPH || mode == PAUSE_PERF_DETAILS;
}

/* The bar in view coordinates, centred at the bottom (full width in Details). */
static inline int perf_overlay_quads(const PerfOverlay *o, int mode, PerfOverlayQuad *quads, int maximum) {
    if (!perf_overlay_visible(mode) || maximum < 1) return 0;
    const int details = mode == PAUSE_PERF_DETAILS;
    const int has_memory = perf_overlay_has_memory(mode);
    const int has_graph = has_memory || mode == PAUSE_PERF_PERFORMANCE;
    PerfQuadList list = {quads, 0, maximum};
    const PerfOverlaySample *s = &o->current;
    char fps[32], ram[64], detail[160], position[32] = "";
    snprintf(fps, sizeof(fps), "%.0f FPS", s->fps);
    if (has_memory) perf_memory_text(s, ram, sizeof(ram));
    if ((details || mode == PAUSE_PERF_PERFORMANCE) && s->position_known && isfinite(s->y) && isfinite(s->z))
        snprintf(position, sizeof(position), "Y %.1f Z %.1f", s->y, s->z);
    float scale = details ? 2 : 3, graph_width = 142, bar_width = 150, gap = 12, detail_scale = 2;
    if (details) {
        int at = snprintf(detail, sizeof(detail), "CPU %.1f", s->cpu_ms);
        if (s->cull_ms >= 0) at += snprintf(detail + at, sizeof(detail) - at, " CULL %.1f", s->cull_ms);
        if (s->draw_ms >= 0) at += snprintf(detail + at, sizeof(detail) - at, " DRAW %.1f", s->draw_ms);
        if (s->wait_ms >= 0) at += snprintf(detail + at, sizeof(detail) - at, " WAIT %.1f", s->wait_ms);
        if (!position[0]) {
            if (s->free_known)
                snprintf(detail + at, sizeof(detail) - at, " FREE %uMB VRAM %uMB", (unsigned)(s->free_main >> 20),
                         (unsigned)(s->free_graphics >> 20));
            else snprintf(detail + at, sizeof(detail) - at, " CALLS %u TRIS %uK", s->draws, (s->triangles + 500) / 1000);
        }
        graph_width = 90;
        bar_width = 110;
        /* 940 = 960 minus 10 px padding on each side. */
        const int gaps = position[0] ? 7 : 6;
        const float position_width = position[0] ? perf_text_width(position, scale) : 0;
        const float slack = 940 - (perf_text_width(fps, scale) + perf_text_width(ram, 2) + perf_text_width(detail, 2) +
                                   position_width + graph_width + bar_width + 2 + gaps * gap);
        if (slack < 0) {
            detail_scale = 2 + slack / (4 * (float)strlen(detail) - 1);
            if (detail_scale < 1) detail_scale = 1;
        } else {
            const float graph_extra = fminf(slack / 2, 142 - graph_width), bar_extra = fminf(slack / 2, 150 - bar_width);
            graph_width += graph_extra;
            bar_width += bar_extra;
            gap += (slack - graph_extra - bar_extra) / gaps;
        }
    }
    perf_quad(&list, 0, 0, 960, PERF_OVERLAY_HEIGHT, PERF_BACK, 0);  /* width fixed below */
    float right = perf_text(&list, 10, fps, scale, has_graph ? perf_fps_color(s) : PERF_WHITE) - scale;
    if (mode == PAUSE_PERF_LOG) right = perf_text(&list, right + gap, "LOG", scale, PERF_RED) - scale;
    if (has_graph) {
        perf_graph(&list, o, right + gap, graph_width);
        right += gap + graph_width;
        if (position[0]) right = perf_text(&list, right + gap, position, scale, PERF_WHITE) - scale;
    }
    if (has_memory) {
        float left = right + gap;
        perf_quad(&list, left, 9, 1, 20, PERF_DIVIDER, 0);
        left += 1 + gap;
        left = perf_text(&list, left, ram, 2, perf_memory_color(s)) - 2 + gap;
        perf_memory_bar(&list, s, left, bar_width);
        right = left + bar_width;
        if (details) {
            left = right + gap;
            perf_quad(&list, left, 9, 1, 20, PERF_DIVIDER, 0);
            left += 1 + gap;
            perf_text(&list, left, detail, detail_scale, PERF_MUTED);
        }
    }
    if (!details) quads[0].w = right + 10;
    const float origin_x = (960 - quads[0].w) / 2, origin_y = 544 - PERF_OVERLAY_HEIGHT;
    for (int index = 0; index < list.count; index++) {
        quads[index].x += origin_x;
        quads[index].y += origin_y;
    }
    return list.count;
}

/* One line of text on a coloured bar where the FPS bar sits (the performance test's progress). */
static inline int perf_overlay_banner(const char *text, uint32_t back, PerfOverlayQuad *quads, int maximum) {
    if (maximum < 1) return 0;
    PerfQuadList list = {quads, 0, maximum};
    perf_quad(&list, 0, 0, 0, PERF_OVERLAY_HEIGHT, back, 0);
    quads[0].w = perf_text(&list, 10, text, 3, PERF_WHITE) - 3 + 10;
    const float origin_x = (960 - quads[0].w) / 2, origin_y = 544 - PERF_OVERLAY_HEIGHT;
    for (int index = 0; index < list.count; index++) {
        quads[index].x += origin_x;
        quads[index].y += origin_y;
    }
    return list.count;
}

#endif
