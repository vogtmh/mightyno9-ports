/* Whole-game performance test (src/perf_game.h): landmark choice, the phases of a stage's route and its summary. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "perf_game.h"

static void landmarks(void) {
    /* 40000 long, a second floor 3000 above, a pit from 21000 to 23000 and a step at 30000. */
    static const float ground[][4] = {{0, 0, 21000, 0}, {23000, 0, 30000, 0}, {30000, 100, 40000, 100},
                                      {30000, 0, 30000, 100}, {10000, 3000, 20000, 3000}};
    Level level = {.segments = ground, .segment_count = 5, .spawns = {{0, 500, 64}, {0, 22000, 64}}, .spawn_count = 2};
    Player p;
    player_init(&p, &level, NULL, 0);
    static Enemies e;
    const float placed[][2] = {{6000, 60}, {6200, 60}, {6400, 60}, {9000, 60}, {12000, 3400}, {30010, 160}, {36000, 700},
                               {39000, 160}};
    e.count = sizeof(placed) / sizeof(*placed);
    for (int i = 0; i < e.count; i++) e.e[i].spawn_y = placed[i][0], e.e[i].spawn_z = placed[i][1];
    PerfGameSpot spots[PERF_GAME_LANDMARKS];
    const float boss[2] = {39500, 100};
    const int n = perf_game_landmarks(&p, &level, &e, boss, spots);
    assert(n >= 6 && n <= PERF_GAME_LANDMARKS);
    int crowd = 0, upper = 0, flyer = 0;
    for (int i = 0; i < n; i++) {
        assert(spots[i].y < 21000 || spots[i].y > 23000);                    /* nothing in the pit */
        assert(fabsf(spots[i].y - 30000) > PERF_GAME_STEP);                  /* nor against the step */
        assert(fabsf(spots[i].y - boss[0]) >= PERF_GAME_BOSS_CLEAR);
        for (int k = 0; k < i; k++)
            assert(fabsf(spots[i].y - spots[k].y) >= PERF_GAME_SPACING * 0.5f || fabsf(spots[i].z - spots[k].z) > 750);
        crowd |= spots[i].y >= 6000 && spots[i].y <= 6400 && spots[i].z == 0;
        upper |= spots[i].z == 3000;
        flyer |= spots[i].y == 36000 && spots[i].z == 100;                   /* the ground below a flyer */
    }
    assert(crowd && upper && flyer);
    player_free(&p);
}

static void route(void) {
    static PerfGame g;
    static const float ground[][4] = {{0, 0, 40000, 0}};
    Level level = {.segments = ground, .segment_count = 1, .spawns = {{0, 500, 64}}, .spawn_count = 1};
    Player p;
    player_init(&p, &level, NULL, 0);
    static Enemies e;
    const PerfTestZone special = {"drill", PERF_TEST_SCENE, 5, 6, PERF_SCENE_MINE_DRILL, .1f};
    const float boss[2] = {39000, 0};
    const int marks = perf_game_route(&g, "mine", &p, &level, &e, boss, &special, 1, 0);
    assert(marks > 0 && g.count == marks + PERF_GAME_BOSS_ZONES);
    assert(!strcmp(g.zones[marks].name, "mine_drill") && g.zones[marks].scene == PERF_SCENE_MINE_DRILL);
    assert(!strcmp(g.zones[g.count - 1].name, "mine_mission_clear"));

    PerfTest t;
    PerfTestOut out = {0};
    perf_test_start(&t, g.zones, g.count, 1);
    t.baseline_only = t.p50_rows = 1;
    int rows = 0, placed = 0, kills = 0, late_missing = 0;
    for (int frame = 0; frame < 60 * 600 && !out.done; frame++) {
        const PerfTestZone *zone = &t.zones[t.zone];
        /* Every phase shows after 1 s and lasts 3 s, or as long as its zone samples; the late fight never comes. */
        const int sampled = t.phase == PERF_PHASE_WAIT ? t.t >= 1 : zone->hold > 0 || t.t < 3;
        const int late = zone->scene == PERF_LIVE_GAME_LATE;
        const PerfTestFrame f = {.interval_us = 20000, .frame_ms = 20, .held = 1, .live_event = sampled && !late};
        perf_test_frame(&t, &f, .02f, &out);
        placed += out.place;
        if (out.kill_boss) {
            kills++;
            assert(out.live == PERF_LIVE_GAME_FINISH);
        }
        if (!out.line) continue;
        if (late) {
            assert(strstr(out.line, "\ttimeout\n"));
            late_missing = 1;
            continue;
        }
        rows++;
        assert(strstr(out.line, "\nL\t") && strstr(out.line, "\t20.000\t20.000\t20.000\t100.0\t20.000\n"));
        perf_game_add(&g, zone->name, &t.timing);
    }
    assert(out.done && late_missing && rows == g.count - 1);
    assert(placed == marks + 2);  /* the landmarks, the scene and the boss intro; the rest of the boss follows live */
    assert(kills > 1);
    assert(g.stage.zones == (unsigned)rows && g.total.frames == g.stage.frames);
    player_free(&p);
}

/* The frames before a sample get their own row; compared scenes run every variant once. */
static void between_and_comparison(void) {
    static PerfGame g;
    static const PerfTestZone zones[] = {{"landmark", PERF_TEST_LIVE, 0, 0, PERF_LIVE_GAME_LANDMARK, 1},
                                         {"defeat", PERF_TEST_LIVE, 0, 0, PERF_LIVE_GAME_DEFEAT, 1}};
    PerfTest t;
    PerfTestOut out = {0};
    perf_test_start(&t, zones, 2, 1);
    t.baseline_only = t.p50_rows = t.comparisons = 1;
    int gaps = 0, samples = 0, plain = 0, no_fx = 0;
    for (int frame = 0; frame < 60 * 60 && !out.done; frame++) {
        const int before = t.phase, zone = t.zone;
        const uint64_t us = before == PERF_PHASE_MEASURE ? 16667 : 30000;
        const PerfTestFrame f = {.interval_us = us, .frame_ms = us / 1e3f, .live_event = before != PERF_PHASE_WAIT || t.t >= .5f};
        perf_test_frame(&t, &f, us / 1e6f, &out);
        char row[160];
        const char *gap = perf_game_between(&g, &t, before, zone, us, row, sizeof(row));
        if (gap) {
            gaps++;
            assert(!strncmp(gap, zone ? "U\tdefeat\t" : "U\tlandmark\t", zone ? 9 : 11) && strstr(gap, "\t100.0\t30.000\n"));
        }
        if (!out.line) continue;
        samples++;
        plain += strstr(out.line, "\nL\tdefeat\t") != NULL;
        no_fx += strstr(out.line, "\nL\tdefeat_no_fx\t") != NULL;
    }
    assert(out.done && gaps == 2 && plain == 1 && no_fx == 1);
    assert(samples == 1 + perf_test_variants_count(PERF_VARIANTS_COMPARE));
    assert(g.between.zones == 2 && g.between.slow == g.between.frames && !g.stage.frames);
}

static void summary(void) {
    static PerfGame g;
    static PerfLog log;
    char line[256];
    assert(strstr(perf_game_row(&g.stage, "city", line, sizeof(line)), "no_samples"));
    for (int zone = 0; zone < 2; zone++) {
        perf_log_reset(&log, 0);
        for (int i = 0; i < 100; i++)
            perf_log_record(&log, 0, 1, &(PerfLogSample){.frame_us = zone && i >= 80 ? 33333 : 16667});
        perf_log_summary(&log);
        perf_game_add(&g, zone ? "city_slow" : "city_fast", &log);
    }
    perf_log_reset(&log, 0);
    perf_log_record(&log, 0, 1, &(PerfLogSample){.frame_us = 450000});
    perf_log_summary(&log);
    perf_game_add(&g, "city_hitch", &log);
    assert(g.stage.frames == 201 && g.stage.zones == 3 && g.stage.slow == 21);
    assert(fabs(perf_game_percentile(&g.stage, .5) - 16.667) < .1 && fabs(perf_game_percentile(&g.stage, .95) - 33.333) < .1);
    assert(perf_game_percentile(&g.stage, 1) == 450.0);
    assert(!strcmp(perf_game_row(&g.stage, "city", line, sizeof(line)),
                   "SUM\tcity\t3\t201\t16.65\t33.35\t33.35\t450.000\t10.4\tcity_hitch\t450.000\n"));
}

int main(void) {
    landmarks();
    route();
    between_and_comparison();
    summary();
    puts("whole-game performance test ok");
    return 0;
}
