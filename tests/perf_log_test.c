#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "perf_log.h"
#include "perf_overlay.h"
#include "perf_trace.h"

static void near(double actual, double expected) {
    assert(fabs(actual - expected) < 0.000001);
}

static void android_memory_bar_test(void) {
    PerfOverlayQuad quads[41];
    PerfQuadList list = {quads, 0, 41};
    PerfOverlaySample sample = {.resident = 1, .memory_budget = (size_t)12000 << 20};
    const unsigned used_mb[] = {0, 8, 480, 900, 1200};
    const float widths[] = {0, 1, 4.4f, 8.25f, 11};
    for (unsigned i = 0; i < sizeof(used_mb) / sizeof(*used_mb); i++) {
        sample.memory_used = (size_t)used_mb[i] << 20;
        list.count = 0;
        perf_memory_bar(&list, &sample, 0, 150);
        unsigned fills = 0;
        for (int q = 0; q < list.count; q++) {
            if (quads[q].color == PERF_MUTED) continue;
            assert(quads[q].color == PERF_GREEN);
            fills++;
            near(quads[q].x, 0);
            near(quads[q].w, widths[i]);
        }
        assert(fills == (used_mb[i] != 0));
    }
}

/* The LADX HD bar: quarter-second samples, colour bands, every quad inside its 38 px strip at the bottom. */
static void overlay_test(void) {
    android_memory_bar_test();
    static PerfOverlay overlay;
    static PerfOverlayQuad quads[PERF_OVERLAY_MAX_QUADS];
    float fps = 0;
    int samples = 0;
    for (int frame = 0; frame < 60; frame++)
        if (perf_overlay_tick(&overlay, 1.0f / 60, &fps)) samples++, assert(fabsf(fps - 60) < .5f);
    assert(samples == 3 || samples == 4);
    assert(perf_overlay_quads(&overlay, PAUSE_PERF_OFF, quads, PERF_OVERLAY_MAX_QUADS) == 0);
    assert(perf_overlay_quads(&overlay, PAUSE_PERF_DEBUG, quads, PERF_OVERLAY_MAX_QUADS) == 0);
    for (int index = 0; index < 80; index++) {
        const PerfOverlaySample sample = {.fps = index < 70 ? 60 : 30, .target = 60, .cpu_ms = 2, .cull_ms = 8,
                                          .draw_ms = 3, .wait_ms = 1, .memory_used = (size_t)150 << 20,
                                          .memory_budget = (size_t)224 << 20, .free_main = (size_t)90 << 20,
                                          .heap_only = 1, .free_known = 1};
        perf_overlay_record(&overlay, &sample);
    }
    assert(overlay.count == PERF_OVERLAY_HISTORY && perf_fps_color(&overlay.current) == PERF_RED);
    assert(perf_fps_color(&overlay.history[(overlay.next + 9) % PERF_OVERLAY_HISTORY]) == PERF_GREEN);
    assert(perf_memory_color(&overlay.current) == PERF_GREEN);
    int counts[PAUSE_PERF_MODES] = {0};
    for (int mode = PAUSE_PERF_FPS; mode < PAUSE_PERF_MODES; mode++) {
        if (mode == PAUSE_PERF_DEBUG) continue;
        const int count = counts[mode] = perf_overlay_quads(&overlay, mode, quads, PERF_OVERLAY_MAX_QUADS);
        assert(count > 10 && count < PERF_OVERLAY_MAX_QUADS && quads[0].color == PERF_BACK);
        for (int index = 0; index < count; index++) {
            assert(quads[index].x >= -1 && quads[index].x + quads[index].w + quads[index].slant <= 961);
            assert(quads[index].y >= 544 - PERF_OVERLAY_HEIGHT && quads[index].y + quads[index].h <= 544.01f);
        }
        if (mode == PAUSE_PERF_DETAILS) assert(quads[0].x == 0 && quads[0].w == 960);
        else assert(quads[0].x > 0 && quads[0].w < 960 && fabsf(quads[0].x * 2 + quads[0].w - 960) < .01f);
    }
    assert(counts[PAUSE_PERF_FPS] < counts[PAUSE_PERF_LOG] && counts[PAUSE_PERF_LOG] < counts[PAUSE_PERF_GRAPH]);
    assert(counts[PAUSE_PERF_GRAPH] < counts[PAUSE_PERF_DETAILS]);
    /* No heap figures (desktop): "RAM N/A" with an empty gauge, call counts instead of free memory. */
    const PerfOverlaySample bare = {.fps = 59, .target = 60, .cpu_ms = 4, .cull_ms = -1, .draw_ms = -1, .wait_ms = -1,
                                    .draws = 120, .triangles = 40000};
    perf_overlay_record(&overlay, &bare);
    assert(perf_memory_color(&overlay.current) == PERF_MUTED);
    assert(perf_overlay_quads(&overlay, PAUSE_PERF_DETAILS, quads, PERF_OVERLAY_MAX_QUADS) > counts[PAUSE_PERF_FPS]);
    const PerfOverlaySample placed = {.fps = 59, .target = 60, .cpu_ms = 4, .cull_ms = 9, .draw_ms = 3, .wait_ms = 1,
                                      .memory_used = (size_t)150 << 20, .memory_budget = (size_t)224 << 20,
                                      .free_known = 1, .position_known = 1, .y = -54828.24f, .z = 1920.5f};
    perf_overlay_record(&overlay, &placed);
    const int graph_count = perf_overlay_quads(&overlay, PAUSE_PERF_GRAPH, quads, PERF_OVERLAY_MAX_QUADS);
    const float graph_width = quads[0].w;
    int graph = 1;
    while (graph < graph_count && quads[graph].color != PERF_GRAPH) graph++;
    const int after_graph = graph + 1 + (int)overlay.count;
    assert(after_graph < graph_count && quads[after_graph].color == PERF_DIVIDER);
    overlay.current.position_known = 0;
    assert(perf_overlay_quads(&overlay, PAUSE_PERF_GRAPH, quads, PERF_OVERLAY_MAX_QUADS) == graph_count);
    near(quads[0].w, graph_width);
    overlay.current.position_known = 1;

    /* Both modes show coordinates at the same scale as FPS, but Performance stops there. */
    const int positioned_modes[] = {PAUSE_PERF_DETAILS, PAUSE_PERF_PERFORMANCE};
    for (unsigned i = 0; i < sizeof(positioned_modes) / sizeof(*positioned_modes); i++) {
        const int mode = positioned_modes[i];
        const int count = perf_overlay_quads(&overlay, mode, quads, PERF_OVERLAY_MAX_QUADS);
        int graph = 1;
        while (graph < count && quads[graph].color != PERF_GRAPH) graph++;
        const int first = graph + 1 + (int)overlay.count;
        assert(graph > 1 && first < count);
        PerfOverlayQuad expected[256];
        PerfQuadList position = {expected, 0, 256};
        const float fps_scale = quads[1].h;
        perf_text(&position, quads[first].x, "Y -54828.2 Z 1920.5", fps_scale, PERF_WHITE);
        const int end = first + position.count;
        if (mode == PAUSE_PERF_PERFORMANCE) assert(end == count);
        else assert(end < count && quads[end].color == PERF_DIVIDER);
        for (int q = 0; q < position.count; q++) {
            near(quads[first + q].x, expected[q].x);
            near(quads[first + q].y, expected[q].y + 544 - PERF_OVERLAY_HEIGHT);
            near(quads[first + q].w, expected[q].w);
            near(quads[first + q].h, fps_scale);
            assert(quads[first + q].color == PERF_WHITE);
        }
        overlay.current.position_known = 0;
        const int hidden_count = perf_overlay_quads(&overlay, mode, quads, PERF_OVERLAY_MAX_QUADS);
        if (mode == PAUSE_PERF_PERFORMANCE) {
            assert(hidden_count == first);
            overlay.current.position_known = 1;
            overlay.current.y = NAN;
            assert(perf_overlay_quads(&overlay, mode, quads, PERF_OVERLAY_MAX_QUADS) == first);
            overlay.current.y = placed.y;
        } else assert(first < hidden_count && quads[first].color == PERF_DIVIDER);
        overlay.current.position_known = 1;
    }

    PerfOverlaySample android = placed;
    android.resident = 1;
    android.free_known = 0;
    android.memory_used = (size_t)768 << 20;
    android.memory_budget = (size_t)11800 << 20;
    char ram[64];
    perf_memory_text(&android, ram, sizeof(ram));
    assert(strcmp(ram, "RSS 768/11800 MB") == 0);
    perf_overlay_record(&overlay, &android);
    for (int mode = PAUSE_PERF_GRAPH; mode <= PAUSE_PERF_DETAILS; mode++) {
        const int count = perf_overlay_quads(&overlay, mode, quads, PERF_OVERLAY_MAX_QUADS);
        assert(count > counts[PAUSE_PERF_FPS] && count < PERF_OVERLAY_MAX_QUADS);
        for (int index = 0; index < count; index++)
            assert(quads[index].x >= -1 && quads[index].x + quads[index].w + quads[index].slant <= 961);
    }
    android.memory_budget = 0;
    perf_memory_text(&android, ram, sizeof(ram));
    assert(strcmp(ram, "RAM N/A") == 0);
}

static unsigned count_lines(const char *text, unsigned length, char kind) {
    unsigned n = 0;
    for (unsigned at = 0; at < length; at++)
        if ((at == 0 || text[at - 1] == '\n') && text[at] == kind) n++;
    return n;
}

/* Session trace: seconds, hitches, partial seconds, buffer hand-over and dropped lines. */
static void trace_test(void) {
    static PerfTrace trace;
    perf_trace_init(&trace, "v1", "2026-10-25 12:00:00");
    assert(trace.used[0] > 0 && !perf_trace_due(&trace, 100, 1));  /* header only: no file yet */
    PerfTraceFrame frame = {.frame_ms = 20, .logic_ms = 2, .skin_ms = 8, .draw_ms = 3, .y = 1000, .z = 64,
                            .stage = 4, .enemies = 3, .fx_vertices = 900, .draws = 100, .triangles = 50000,
                            .heap_kib = 200000, .free_main_kib = 9000, .free_cdram_kib = 300};
    double now = 0;
    for (int k = 0; k < 50; k++) {
        if (k == 20) frame.heap_kib = 210000, frame.free_main_kib = 4000, frame.free_cdram_kib = 0;
        if (k == 21) frame.heap_kib = 205000, frame.free_main_kib = 6000, frame.free_cdram_kib = 200;
        perf_trace_frame(&trace, now += .02, 1, &frame);
    }
    assert(trace.records == 1 && trace.frames == 0);
    unsigned length;
    const char *text = trace.text[0];
    const char *line = strstr(text, "\nR\t") + 1;
    double t, fps, max_ms, logic, skin;
    int stage, character, frames, slow, enemies;
    float y, z;
    assert(sscanf(line, "R\t%lf\t%d\t%d\t%f\t%f\t%d\t%lf\t%lf\t%d\t%*f\t%lf\t%*f\t%lf\t%*f\t%*f\t%d", &t, &stage,
                  &character, &y, &z, &frames, &fps, &max_ms, &slow, &logic, &skin, &enemies) == 12);
    assert(stage == 4 && frames == 50 && slow == 50 && enemies == 3 && y == 1000 && z == 64);
    near(fps, 50);
    near(max_ms, 20);
    near(logic, 2);
    near(skin, 8);
    assert(strstr(line, "\t210000\t4000\t0\n") == strchr(line, '\n') - strlen("\t210000\t4000\t0"));
    frame.frame_ms = 40;
    frame.enemies = 7;
    perf_trace_frame(&trace, now += .04, 1, &frame);
    assert(trace.records == 2 && count_lines(trace.text[0], trace.used[0], 'H') == 1);
    frame.frame_ms = 10;
    for (int k = 0; k < 40; k++) perf_trace_frame(&trace, now += .01, 1, &frame);
    perf_trace_frame(&trace, now, 0, &frame);
    assert(trace.records == 3 && count_lines(trace.text[0], trace.used[0], 'R') == 2);
    for (int k = 0; k < 10; k++) perf_trace_frame(&trace, now += .01, 1, &frame);
    perf_trace_frame(&trace, now, 0, &frame);
    assert(trace.records == 3 && trace.frames == 0);  /* a too short second is dropped */
    assert(!perf_trace_due(&trace, now, 0) && perf_trace_due(&trace, now, 1) && perf_trace_due(&trace, 10.5, 0));
    text = perf_trace_take(&trace, now, &length);
    assert(text == trace.text[0] && trace.fill == 1 && trace.used[1] == 0 && length > 0 && text[length - 1] == '\n');
    assert(count_lines(text, length, '#') == 4 && !perf_trace_due(&trace, now, 1));
    /* A full fill buffer drops lines and reports them at the next hand-over. */
    frame.frame_ms = 30;
    while (!trace.dropped) perf_trace_frame(&trace, now += .03, 1, &frame);
    assert(trace.used[1] < PERF_TRACE_TEXT && trace.text[1][trace.used[1]] == 0);
    text = perf_trace_take(&trace, now, &length);
    assert(text == trace.text[1] && trace.fill == 0 && count_lines(trace.text[0], trace.used[0], 'D') == 1);
}

int main(void) {
    overlay_test();
    trace_test();
    static PerfLog log;
    PerfLogSample sample = {.frame_us = 25000, .phase_us = {1000, 9000, 2000, 500},
                            .character_us = {200, 5000, 4000, 600}};
    near(perf_log_summary(&log).fps, 0);
    for (unsigned frame = 0; frame < 400; frame++) {
        sample.character_sampled = frame % 16 == 0;
        assert(perf_log_record(&log, 1, 1, &sample) == (frame == 399));
    }
    PerfLogSummary summary = perf_log_summary(&log);
    near(summary.seconds, 10);
    near(summary.fps, 40);
    near(summary.mean_ms, 25);
    near(summary.p99_ms, 25);
    near(summary.phase_ms[1], 9);
    near(summary.character_ms[1], 5);
    assert(summary.frames == 400 && summary.character_samples == 25);

    perf_log_reset(&log, 2);
    sample.character_sampled = 0;
    for (unsigned frame = 100; frame > 0; frame--) {
        sample.frame_us = frame * 1000;
        assert(!perf_log_record(&log, 2, 1, &sample));
    }
    summary = perf_log_summary(&log);
    near(summary.mean_ms, 50.5);
    near(summary.fps, 100 / 5.05);
    near(summary.p50_ms, 50);
    near(summary.p95_ms, 95);
    near(summary.p99_ms, 99);
    near(summary.max_ms, 100);
    near(summary.character_ms[1], 0);
    assert(summary.character_samples == 0);
    assert(log.worst_count == 3 && log.worst[0].frame.frame_us == 100000 && log.worst[0].previous_us == 0 &&
           log.worst[1].frame.frame_us == 99000 && log.worst[1].previous_us == 100000 &&
           log.worst[2].frame.frame_us == 98000 && log.worst[2].previous_us == 99000);

    perf_log_reset(&log, 5);
    assert(log.worst_count == 0);
    const uint64_t order[] = {3000, 1000, 5000, 2000, 4000};
    for (unsigned k = 0; k < 5; k++) {
        sample.frame_us = order[k];
        sample.y = (float)k;
        assert(!perf_log_record(&log, 5, 1, &sample));
    }
    assert(log.worst_count == 3 && log.worst[0].frame.frame_us == 5000 && log.worst[0].previous_us == 1000 &&
           log.worst[0].frame.y == 2.0f && log.worst[1].frame.frame_us == 4000 && log.worst[1].previous_us == 2000 &&
           log.worst[2].frame.frame_us == 3000 && log.worst[2].previous_us == 0);
    sample.frame_us = 1000;
    assert(!perf_log_record(&log, 3, 1, &sample));
    assert(log.count == 1 && log.elapsed_us == 1000);
    sample.frame_us = 9000;
    sample.character_sampled = 1;
    assert(!perf_log_record(&log, 3, 1, &sample));
    assert(log.count == 2 && log.worst_count == 1 && log.worst[0].frame.frame_us == 1000);
    sample.character_sampled = 0;
    assert(!perf_log_record(&log, 3, 0, &sample));
    assert(log.count == 0 && log.elapsed_us == 0);
    sample.frame_us = 0;
    assert(!perf_log_record(&log, 3, 1, &sample));
    assert(log.count == 0);

    sample.frame_us = 1000;
    for (unsigned frame = 0; frame < PERF_LOG_CAPACITY; frame++)
        assert(perf_log_record(&log, 3, 1, &sample) == (frame == PERF_LOG_CAPACITY - 1));
    assert(perf_log_record(&log, 3, 1, &sample));
    assert(log.count == PERF_LOG_CAPACITY);
    near(perf_log_summary(&log).fps, 1000);

    perf_log_reset(&log, 4);
    sample.frame_us = UINT64_C(5000000000);
    assert(perf_log_record(&log, 4, 1, &sample));
    summary = perf_log_summary(&log);
    near(summary.max_ms, 5000000);
    near(summary.seconds, 5000);
    puts("performance log: timing, percentiles, sampled means, slowest frames, resets, capacity and trace passed");
    return 0;
}