#ifndef MN9_PERF_GAME_H
#define MN9_PERF_GAME_H
/* Whole-game performance test: the full sweep's stage loop (main.c g_perf_sweep) with a whole route per stage. Ray and
   the Colosseum have their own (PERF_TEST_RAY_ROUTE, PERF_TEST_COLO_ROUTE); every other stage gets traversal landmarks
   from its own level data, its scripted hotspots and its boss from the intro to the stage clear. */

#include "enemy.h"
#include "perf_test.h"

#define PERF_GAME_SPACING 5000.0f       /* one landmark per this much of the stage's length ... */
#define PERF_GAME_FLOOR_HEIGHT 1500.0f  /* ... and height; the length grows until PERF_GAME_LANDMARKS are enough */
#define PERF_GAME_BOSS_CLEAR 1500.0f    /* no landmark this close to the boss trigger */
#define PERF_GAME_STEP 140.0f           /* flat ground needed to each side: Beck walks to and fro */
#define PERF_GAME_LANDMARK_S 4.0f
#define PERF_GAME_FIGHT_S 12.0f
#define PERF_GAME_DEFEAT_S 3.0f  /* per variant */
#define PERF_GAME_BUCKET_US 100u
enum { PERF_GAME_LANDMARKS = 16, PERF_GAME_SPECIALS = 4, PERF_GAME_BOSS_ZONES = 7,
       PERF_GAME_ZONES = PERF_GAME_LANDMARKS + PERF_GAME_SPECIALS + PERF_GAME_BOSS_ZONES,
       PERF_GAME_CANDIDATES = ENEMY_MAX + 32 + 64, PERF_GAME_BUCKETS = 2000 };

typedef struct {
    float y, z;
    int crowd;  /* enemies placed around it */
} PerfGameSpot;

typedef struct {
    unsigned bucket[PERF_GAME_BUCKETS + 1];  /* frame intervals; the last one: 200 ms and more */
    unsigned frames, slow, zones;
    uint64_t max_us;
    double worst_p95;
    char worst[48];
} PerfGameTimes;

typedef struct {
    int active, only;  /* only: a single stage + 1 (MN9_PERF_GAME=mine), 0 all */
    PerfTestZone zones[PERF_GAME_ZONES];
    char names[PERF_GAME_ZONES][48];
    int count;
    PerfGameTimes stage, total;
    PerfLog gap;  /* the frames since the last sample: placement, settling, approach */
    PerfGameTimes between, between_total;
} PerfGame;

static inline int perf_game_ground(const Player *p, const Level *level, float y, float z, float *floor) {
    /* Flying enemies and authored points hover: look for the ground below them. */
    for (int k = 0; k < 10; k++) {
        float side;
        if (!player_checkpoint_floor(p, level, y, z - 100.0f * (float)k, floor)) continue;
        for (int s = -1; s <= 1; s += 2)
            if (!player_checkpoint_floor(p, level, y + (float)s * PERF_GAME_STEP, *floor + 64.0f, &side) ||
                fabsf(side - *floor) > 48.0f) return 0;
        return 1;
    }
    return 0;
}

static inline void perf_game_sort(PerfGameSpot *spots, int count) {
    for (int i = 1; i < count; i++) {
        const PerfGameSpot s = spots[i];
        int k = i;
        for (; k > 0 && spots[k - 1].y > s.y; k--) spots[k] = spots[k - 1];
        spots[k] = s;
    }
}

static inline int perf_game_spot_cell(const PerfGameSpot *s, float spacing) {
    return (int)floorf(s->y / spacing) * 64 + (int)floorf(s->z / PERF_GAME_FLOOR_HEIGHT);
}

/* The busiest standing spot of every stretch, in stage order. boss: the boss trigger's Y and Z. */
static inline int perf_game_landmarks(const Player *p, const Level *live, const Enemies *enemies, const float boss[2],
                                      PerfGameSpot out[PERF_GAME_LANDMARKS]) {
    static PerfGameSpot spots[PERF_GAME_CANDIDATES], best[PERF_GAME_CANDIDATES];
    static Level still;  /* without the lifts and the footholds that fall under Beck */
    const Level *level = &still;
    int count = 0;
    still = *live;
    still.mover_span_count = still.mover_segment_count = 0;
    for (unsigned i = 0; i < level->spawn_count && count < 32; i++) {
        PerfGameSpot s = {level->spawns[i][1], 0, 0};
        if (perf_game_ground(p, level, s.y, level->spawns[i][2], &s.z)) spots[count++] = s;
    }
    for (int i = 0; i < enemies->count && count < PERF_GAME_CANDIDATES - 64; i++) {
        PerfGameSpot s = {enemies->e[i].spawn_y, 0, 0};
        if (!enemies->e[i].spawned && perf_game_ground(p, level, s.y, enemies->e[i].spawn_z, &s.z)) spots[count++] = s;
    }
    if (!count) return 0;
    perf_game_sort(spots, count);
    /* Long stretches without enemies or restarts: the ground at the height of the spots around them. */
    const int known = count;
    for (int i = 1; i < known; i++)
        for (float y = spots[i - 1].y + PERF_GAME_SPACING;
             y < spots[i].y - PERF_GAME_SPACING * 0.5f && count < PERF_GAME_CANDIDATES; y += PERF_GAME_SPACING) {
            PerfGameSpot s = {y, 0, 0};
            if (perf_game_ground(p, level, y, spots[i - 1].z + 200.0f, &s.z) ||
                perf_game_ground(p, level, y, spots[i].z + 200.0f, &s.z)) spots[count++] = s;
        }
    perf_game_sort(spots, count);
    int kept = 0;
    for (int i = 0; i < count; i++) {
        PerfGameSpot s = spots[i];
        if (fabsf(s.y - boss[0]) < PERF_GAME_BOSS_CLEAR && fabsf(s.z - boss[1]) < PERF_GAME_BOSS_CLEAR) continue;
        for (int k = 0; k < enemies->count; k++)
            s.crowd += fabsf(enemies->e[k].spawn_y - s.y) < 1200.0f && fabsf(enemies->e[k].spawn_z - s.z) < 700.0f;
        spots[kept++] = s;
    }
    int found = 0;
    for (float spacing = PERF_GAME_SPACING;; spacing += 1000.0f) {
        found = 0;
        for (int i = 0; i < kept; i++) {
            int k = 0;
            while (k < found && perf_game_spot_cell(&best[k], spacing) != perf_game_spot_cell(&spots[i], spacing)) k++;
            if (k == found) best[found++] = spots[i];
            else if (spots[i].crowd > best[k].crowd) best[k] = spots[i];
        }
        /* Two bests on either side of a border show the same place: keep the busier one. */
        for (int i = 0; i < found; i++)
            for (int k = i + 1; k < found; k++) {
                if (fabsf(best[i].y - best[k].y) >= spacing * 0.5f ||
                    fabsf(best[i].z - best[k].z) >= PERF_GAME_FLOOR_HEIGHT * 0.5f) continue;
                if (best[k].crowd > best[i].crowd) best[i] = best[k];
                memmove(&best[k], &best[k + 1], (size_t)(--found - k) * sizeof(*best));
                k--;
            }
        if (found <= PERF_GAME_LANDMARKS || spacing > 60000.0f) break;
    }
    if (found > PERF_GAME_LANDMARKS) found = PERF_GAME_LANDMARKS;
    perf_game_sort(best, found);
    memcpy(out, best, (size_t)found * sizeof(*out));
    return found;
}

static inline void perf_game_zone(PerfGame *g, PerfTestZone zone) {
    if (g->count >= PERF_GAME_ZONES) return;
    snprintf(g->names[g->count], sizeof(g->names[0]), "%s", zone.name);
    zone.name = g->names[g->count];
    g->zones[g->count++] = zone;
}

/* The route of one stage; defeat: also hold and compare the defeat scene (Pyrogen); specials: its scripted hotspots (run between the landmarks and the boss). */
static inline int perf_game_route(PerfGame *g, const char *stage, const Player *p, const Level *level,
                                  const Enemies *enemies, const float boss[2], const PerfTestZone *specials, int special_count,
                                  int defeat) {
    static const struct { const char *name; int scene; float hold; } parts[PERF_GAME_BOSS_ZONES] = {
        {"boss_intro", PERF_LIVE_GAME_INTRO, 0}, {"boss_card", PERF_LIVE_GAME_CARD, 0},
        {"boss_fight", PERF_LIVE_GAME_FIGHT, PERF_GAME_FIGHT_S}, {"boss_late", PERF_LIVE_GAME_LATE, PERF_GAME_FIGHT_S},
        {"boss_finish", PERF_LIVE_GAME_FINISH, 0},
        {"boss_defeat", PERF_LIVE_GAME_DEFEAT, PERF_GAME_DEFEAT_S}, {"mission_clear", PERF_LIVE_GAME_CLEAR, 0}};
    PerfGameSpot spots[PERF_GAME_LANDMARKS];
    char name[48];
    g->count = 0;
    const int landmarks = perf_game_landmarks(p, level, enemies, boss, spots);
    for (int i = 0; i < landmarks; i++) {
        snprintf(name, sizeof(name), "%s_y%.0f_z%.0f", stage, spots[i].y, spots[i].z);
        perf_game_zone(g, (PerfTestZone){name, PERF_TEST_LIVE, spots[i].y, spots[i].z, PERF_LIVE_GAME_LANDMARK,
                                         PERF_GAME_LANDMARK_S});
    }
    for (int i = 0; i < special_count && i < PERF_GAME_SPECIALS; i++) {
        PerfTestZone zone = specials[i];
        snprintf(name, sizeof(name), "%s_%s", stage, zone.name);
        zone.name = name;
        perf_game_zone(g, zone);
    }
    for (int i = 0; i < PERF_GAME_BOSS_ZONES; i++) {
        if (parts[i].scene == PERF_LIVE_GAME_DEFEAT && !defeat) continue;
        snprintf(name, sizeof(name), "%s_%s", stage, parts[i].name);
        perf_game_zone(g, (PerfTestZone){name, PERF_TEST_LIVE, boss[0], boss[1], parts[i].scene, parts[i].hold});
    }
    return landmarks;
}

/* Sorted intervals (perf_log_summary) into the stage's and the game's distribution. */
static inline void perf_game_collect(PerfGameTimes *stage, PerfGameTimes *total, const char *zone, const PerfLog *log) {
    if (!log->count) return;
    unsigned at = (unsigned)((log->count - 1) * 0.95 + 0.5);
    const double p95 = log->frames_us[at] / 1000.0;
    PerfGameTimes *const times[] = {stage, total};
    for (int k = 0; k < 2; k++) {
        PerfGameTimes *t = times[k];
        for (unsigned i = 0; i < log->count; i++) {
            const uint64_t us = log->frames_us[i], b = us / PERF_GAME_BUCKET_US;
            t->bucket[b < PERF_GAME_BUCKETS ? b : PERF_GAME_BUCKETS]++;
            t->slow += us > (uint64_t)(PERF_TEST_SLOW_MS * 1000);
            if (us > t->max_us) t->max_us = us;
        }
        t->frames += log->count;
        t->zones++;
        if (p95 > t->worst_p95) {
            t->worst_p95 = p95;
            snprintf(t->worst, sizeof(t->worst), "%s", zone);
        }
    }
}

/* The intervals behind an L row just written. */
static inline void perf_game_add(PerfGame *g, const char *zone, const PerfLog *log) {
    perf_game_collect(&g->stage, &g->total, zone, log);
}

/* Frames outside the samples, after perf_test_frame; before: its phase until then. Returns the U row when zone's sample
   starts, else NULL. They stay out of the stage's SUM row and get their own, <stage>_between. */
static inline const char *perf_game_between(PerfGame *g, const PerfTest *t, int before, int zone, uint64_t interval_us,
                                            char *line, size_t size) {
    if (before == PERF_PHASE_MEASURE || t->variant != PERF_VAR_BASE) return NULL;
    if (before == PERF_PHASE_ENTER && !zone) {  /* its interval still contains the load */
        perf_log_reset(&g->gap, 0);
        return NULL;
    }
    if (t->phase != PERF_PHASE_MEASURE) {
        if (interval_us && g->gap.count < PERF_LOG_CAPACITY)
            perf_log_record(&g->gap, 0, 1, &(PerfLogSample){.frame_us = interval_us});
        return NULL;
    }
    if (!g->gap.count) return NULL;
    const char *name = t->zones[t->zone].name;
    unsigned slow = 0;
    for (unsigned i = 0; i < g->gap.count; i++) slow += g->gap.frames_us[i] > (uint64_t)(PERF_TEST_SLOW_MS * 1000);
    const PerfLogSummary s = perf_log_summary(&g->gap);
    snprintf(line, size, "U\t%s\t%u\t%.3f\t%.3f\t%.3f\t%.1f\t%.3f\n", name, s.frames, s.p95_ms, s.p99_ms, s.max_ms,
             100.0 * slow / s.frames, s.p50_ms);
    perf_game_collect(&g->between, &g->between_total, name, &g->gap);
    perf_log_reset(&g->gap, 0);
    return line;
}

static inline double perf_game_percentile(const PerfGameTimes *t, double part) {
    const unsigned want = (unsigned)((t->frames - 1) * part + 0.5);
    unsigned seen = 0;
    for (int b = 0; b < PERF_GAME_BUCKETS; b++)
        if ((seen += t->bucket[b]) > want) return (b + 0.5) * PERF_GAME_BUCKET_US / 1000.0;
    return t->max_us / 1000.0;
}

#define PERF_GAME_HEADER "# U\tthe frames before this zone's sample; columns as in L\n" \
                         "# SUM\tstage\tzones\tframes\tp50_interval_ms\tp95_interval_ms\tp99_interval_ms\tmax_interval_ms" \
                         "\tover_17.5ms_pct\tworst_zone\tworst_zone_p95_ms\n"

static inline const char *perf_game_row(const PerfGameTimes *t, const char *stage, char *line, size_t size) {
    if (!t->frames) snprintf(line, size, "SUM\t%s\t0\t0\tno_samples\n", stage);
    else snprintf(line, size, "SUM\t%s\t%u\t%u\t%.2f\t%.2f\t%.2f\t%.3f\t%.1f\t%s\t%.3f\n", stage, t->zones, t->frames,
                  perf_game_percentile(t, 0.5), perf_game_percentile(t, 0.95), perf_game_percentile(t, 0.99),
                  t->max_us / 1000.0, 100.0 * t->slow / t->frames, t->worst, t->worst_p95);
    return line;
}

#endif
