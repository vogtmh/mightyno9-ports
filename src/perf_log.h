#ifndef MN9_PERF_LOG_H
#define MN9_PERF_LOG_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { PERF_LOG_CAPACITY = 4096, PERF_LOG_PHASES = 4, PERF_LOG_DETAILS = 18, PERF_LOG_WORST = 3 };
#define PERF_LOG_INTERVAL_US UINT64_C(10000000)

typedef struct {
    uint64_t frame_us;
    uint64_t phase_us[PERF_LOG_PHASES];
    uint64_t character_us[PERF_LOG_PHASES];
    int character_sampled;
    /* Caller-defined split of one frame, reported only for the slowest frames of a window. */
    uint32_t detail_us[PERF_LOG_DETAILS];
    uint32_t audio_commands, audio_mix_us;
    float y;
} PerfLogSample;

typedef struct {
    PerfLogSample frame;
    uint64_t previous_us;
    unsigned index;  /* frame number within the window */
} PerfLogWorst;

typedef struct {
    uint64_t frames_us[PERF_LOG_CAPACITY];
    uint64_t elapsed_us, key;
    uint64_t phase_us[PERF_LOG_PHASES], character_us[PERF_LOG_PHASES];
    unsigned count, character_count;
    PerfLogWorst worst[PERF_LOG_WORST];  /* slowest first */
    unsigned worst_count;
    uint64_t last_us;
} PerfLog;

typedef struct {
    double seconds, fps, mean_ms, p50_ms, p95_ms, p99_ms, max_ms;
    double phase_ms[PERF_LOG_PHASES], character_ms[PERF_LOG_PHASES];
    unsigned frames, character_samples;
} PerfLogSummary;

static inline void perf_log_reset(PerfLog *log, uint64_t key) {
    log->count = log->character_count = log->worst_count = 0;
    log->elapsed_us = log->last_us = 0;
    log->key = key;
    memset(log->phase_us, 0, sizeof(log->phase_us));
    memset(log->character_us, 0, sizeof(log->character_us));
}

static inline void perf_log_keep_worst(PerfLog *log, const PerfLogSample *sample) {
    unsigned at = log->worst_count;
    while (at > 0 && log->worst[at - 1].frame.frame_us < sample->frame_us) at--;
    if (at >= PERF_LOG_WORST) return;
    const unsigned kept = log->worst_count < PERF_LOG_WORST ? log->worst_count : PERF_LOG_WORST - 1;
    memmove(&log->worst[at + 1], &log->worst[at], (kept - at) * sizeof(log->worst[0]));
    log->worst[at] = (PerfLogWorst){*sample, log->last_us, log->count};
    if (log->worst_count < PERF_LOG_WORST) log->worst_count++;
}

static inline int perf_log_record(PerfLog *log, uint64_t key, int active, const PerfLogSample *sample) {
    if (!active || key != log->key) perf_log_reset(log, key);
    if (!active || !sample->frame_us) return 0;
    if (log->count == PERF_LOG_CAPACITY) return 1;
    /* Character-profiling frames skin serially: not representative slow frames. */
    if (!sample->character_sampled) perf_log_keep_worst(log, sample);
    log->last_us = sample->frame_us;
    log->frames_us[log->count++] = sample->frame_us;
    log->elapsed_us += sample->frame_us;
    for (int phase = 0; phase < PERF_LOG_PHASES; phase++) {
        log->phase_us[phase] += sample->phase_us[phase];
        if (sample->character_sampled) log->character_us[phase] += sample->character_us[phase];
    }
    if (sample->character_sampled) log->character_count++;
    return log->elapsed_us >= PERF_LOG_INTERVAL_US || log->count == PERF_LOG_CAPACITY;
}

static int perf_log_compare(const void *left, const void *right) {
    const uint64_t first = *(const uint64_t *)left, second = *(const uint64_t *)right;
    return (first > second) - (first < second);
}

static inline PerfLogSummary perf_log_summary(PerfLog *log) {
    PerfLogSummary summary = {0};
    if (!log->count || !log->elapsed_us) return summary;
    qsort(log->frames_us, log->count, sizeof(*log->frames_us), perf_log_compare);
    summary.frames = log->count;
    summary.character_samples = log->character_count;
    summary.seconds = log->elapsed_us / 1e6;
    summary.fps = log->count / summary.seconds;
    summary.mean_ms = log->elapsed_us / (1000.0 * log->count);
    summary.p50_ms = log->frames_us[(log->count * 50 + 99) / 100 - 1] / 1000.0;
    summary.p95_ms = log->frames_us[(log->count * 95 + 99) / 100 - 1] / 1000.0;
    summary.p99_ms = log->frames_us[(log->count * 99 + 99) / 100 - 1] / 1000.0;
    summary.max_ms = log->frames_us[log->count - 1] / 1000.0;
    for (int phase = 0; phase < PERF_LOG_PHASES; phase++) {
        summary.phase_ms[phase] = log->phase_us[phase] / (1000.0 * log->count);
        if (log->character_count)
            summary.character_ms[phase] = log->character_us[phase] / (1000.0 * log->character_count);
    }
    return summary;
}

#endif