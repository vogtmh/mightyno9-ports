/* The performance test sequences (City places, Radio Tower scenes): every zone placed or reached, five measured variants each with a screenshot
   but quarter, the boss intro skipped and the fight ended for the finisher, then done. */
#include "perf_test.h"
#include "perf_trace.h"
#include "perf_colo_fx.h"
#include "perf_boss_cards.h"
#include "perf_tunnel.h"
#include "boss_card_render.h"
#include "ray_water_project.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void hub_runner_test(void) {
    PerfTest test;
    perf_test_start(&test, PERF_TEST_HUB_ZONES, PERF_TEST_HUB_ZONE_COUNT, PERF_VARIANTS_HUB);
    PerfTestFrame frame = {.frame_ms = 20, .pre_ms = 2, .present_ms = 1, .hub_room_ms = 3,
                           .hub_actors_ms = 4, .hub_ui_ms = 5};
    int lines = 0, shots = 0;
    for (int tick = 0; tick < 50 * 700 && test.active; tick++) {
        const int zone = test.zone, variant = test.variant;
        const int banner_hidden = perf_test_shot_soon(&test);
        PerfTestOut out;
        perf_test_frame(&test, &frame, .02f, &out);
        assert(!out.place && !out.scene_start && !out.skip_boss && !out.kill_boss && !out.hold_finish);
        if (out.shot[0]) {
            assert(banner_hidden && variant != PERF_VAR_QUARTER);
            shots++;
        }
        if (out.line) {
            char name[32], mode[32];
            unsigned frames, slow;
            float fps;
            assert(sscanf(out.line, "T\t%31s\t%31s\t%u\t%f\t%*f\t%*f\t%u", name, mode, &frames, &fps, &slow) == 5);
            assert(!strcmp(name, PERF_TEST_HUB_ZONES[zone].name) &&
                   !strcmp(mode, perf_test_variant_name(variant)));
            assert(fps == 50 && slow == frames);
            assert(frames * .02f >= PERF_TEST_HUB_ZONES[zone].hold - .02f);
            assert(strstr(out.line, "\t2.00\t1.00\t3.00\t4.00\t5.00\n"));
            int columns = 1;
            for (const char *c = out.line; *c; c++) columns += *c == '\t';
            assert(columns == 24);
            lines++;
        }
        if (out.done) assert(!test.active && lines == 40);
    }
    assert(!test.active && lines == 40 && shots == 32);
}

static void tunnel_runner_test(void) {
    const StageProgress progress = {.cleared = 0x35, .recorded = 0x15, .ray_cleared = 3};
    for (int ray = 0; ray < 2; ray++) {
        PerfTunnel tunnel;
        perf_tunnel_start(&tunnel, &progress, ray);
        unsigned stages = 0;
        do {
            assert(tunnel.stage != STAGE_PRISON && tunnel.stage != STAGE_COLOSSEUM);
            assert(!(stages & (1u << tunnel.stage)));
            stages |= 1u << tunnel.stage;
            char stage[16];
            snprintf(stage, sizeof(stage), "stage%d", tunnel.stage);
            PerfTest test;
            perf_test_start(&test, perf_tunnel_zones(&tunnel, stage), 2, PERF_VARIANTS_ARENA);
            int starts = 0, shots = 0, lines = 0, held_at = -1;
            float hold = 0;
            for (int frame = 0; test.active && frame < 60 * 200; frame++) {
                const PerfTestFrame sample = {.frame_ms = 1000.0f / 60, .held = held_at >= 0 && frame >= held_at};
                PerfTestOut out;
                perf_test_frame(&test, &sample, 1.0f / 60, &out);
                if (out.scene_start) {
                    assert(out.scene == PERF_SCENE_TUNNEL && out.hold == (starts ? 4.5f : 1.0f));
                    hold = out.hold;
                    held_at = frame + (int)(hold * 60);
                    starts++;
                }
                assert(!out.place && !out.kill_boss && !out.skip_boss && !out.hold_finish);
                if (test.phase == PERF_PHASE_MEASURE) assert(sample.held && out.hold == hold);
                if (out.shot[0]) {
                    assert(strstr(out.shot, stage) == out.shot);
                    shots++;
                }
                if (out.line) {
                    assert(strstr(out.line, stage) && !strstr(out.line, "timeout"));
                    lines++;
                }
            }
            assert(!test.active && starts == 2 && shots == 14 && lines == 16);
            assert(!memcmp(&tunnel.progress, &progress, sizeof(progress)));
        } while (perf_tunnel_next(&tunnel));
        assert(stages == (ray ? 0x15ffu : 0x5ffu));
    }
}

static void colo_card_comparison_test(PerfBossCards *test) {
    static const char *const variants[] = {"base", "no_movie", "no_bloom", "no_room", "simple_bloom", "reduced_scene",
                                          "reduced_simple", "reduced_no_bloom", "no_boss", "old_material", "still_room"};
    static const int reduced[] = {0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0};
    static const int simple[] = {0, 0, 0, 0, 1, 0, 1, 0, 1, 1, 1};
    static const int off[] = {0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0};
    const unsigned baseline = 1u << CARD_BASE;
    assert(perf_card_passes(STAGE_COLOSSEUM, 0) == baseline);
    assert(perf_card_passes(STAGE_COLOSSEUM, 1) ==
           (baseline | (1u << CARD_NO_MOVIE) | (1u << CARD_NO_ROOM) | (1u << CARD_NO_BLOOM) |
            (1u << CARD_SIMPLE_BLOOM) | (1u << CARD_REDUCED_SCENE) | (1u << CARD_REDUCED_SIMPLE) |
            (1u << CARD_REDUCED_NO_BLOOM) | (1u << CARD_NO_BOSS) | (1u << CARD_OLD_MATERIAL) |
            (1u << CARD_STILL_ROOM)));
    for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++)
        if (stage != STAGE_COLOSSEUM) assert(perf_card_passes(stage, 1) == perf_card_passes(stage, 0));

    /* A stage-only generic request, the opt-in comparison, and the baseline-only override. */
    for (int mode = 0; mode < 3; mode++) {
        test->stage = STAGE_COLOSSEUM;
        test->stage_count = STAGE_COLOSSEUM + 1;
        test->variant = CARD_BASE;
        test->colo_compare = mode != 0;
        test->baseline_only = mode == 2;
        test->failed = 0;
        const unsigned count = mode == 1 ? sizeof(variants) / sizeof(*variants) : 1;
        for (unsigned i = 0; i < count; i++) {
            assert(test->stage == STAGE_COLOSSEUM);
            assert(!strcmp(perf_card_variant(test->variant), variants[i]));
            assert(perf_card_reduced(test->variant) == reduced[i]);
            assert(perf_card_simple(test->variant) == simple[i]);
            assert(perf_card_no_bloom(test->variant) == off[i]);
            assert(perf_cards_next(test, 1) == (i + 1 < count));
        }
        assert(test->stage == test->stage_count && test->variant == CARD_BASE && !test->failed);
    }
}

static void boss_cards_runner_test(void) {
    static PerfBossCards test;
    static const char *const additional[SELECT_STAGE_COUNT] = {
        [STAGE_CITY] = "no_movie_bloom,no_movie_add",
        [STAGE_OIL_PLATFORM] = "no_lowres_fx,no_fullres_fx",
        [STAGE_MILITARY_BASE] = "no_movie_add",
        [STAGE_PRISON] = "no_movie_bloom,no_movie_add",
        [STAGE_ROBOT_FACTORY] = "no_movie_add",
    };
    for (int ray = 0; ray < 2; ray++) {
        test.stage_count = ray ? SELECT_STAGE_COUNT : STAGE_RAY;
        test.stage = STAGE_CITY;
        test.variant = CARD_BASE;
        test.failed = 0;
        int passes = 0;
        for (int stage = 0; stage < test.stage_count; stage++) {
            char variants[128] = "";
            do {
                assert(test.stage == stage);
                passes++;
                const size_t n = strlen(variants);
                snprintf(variants + n, sizeof(variants) - n, "%s%s", n ? "," : "", perf_card_variant(test.variant));
            } while (perf_cards_next(&test, 1) && test.stage == stage);
            char expected[128] = "base";
            if (additional[stage])
                snprintf(expected, sizeof(expected), "base,no_movie,no_bloom,no_room,no_fx,%s", additional[stage]);
            assert(!strcmp(variants, expected));
        }
        assert(passes == 40 + ray && !test.failed);
    }

    test.stage = STAGE_CITY;
    test.variant = CARD_BASE;
    test.stage_count = STAGE_RAY;
    test.baseline_only = 1;
    assert(perf_cards_next(&test, 1) && test.stage == STAGE_OIL_PLATFORM && test.variant == CARD_BASE);
    test.baseline_only = 0;
    test.stage = STAGE_CITY;
    perf_cards_begin(&test, 1000000);
    const PerfCardFrame sample = {.movie_quads = 10, .movie_draws = 12, .fx_lowres_batches = 7,
                                  .scene_width = 720, .fx_lowres_width = 240, .simple_bloom = 1, .boss_draws = 8};
    assert(perf_cards_frame(&test, -1, 2000000, sample) == CARD_WAIT);
    assert(perf_cards_frame(&test, 0, 2016667, sample) == CARD_SAMPLE);
    assert(perf_cards_frame(&test, 2, 2050000, sample) == CARD_SAMPLE);
    assert(perf_cards_frame(&test, -1, 2066667, sample) == CARD_COMPLETE);
    assert(test.count == 2);
    test.file = tmpfile();
    assert(test.file && perf_cards_report(&test, "city", 1));
    rewind(test.file);
    char row[256];
    for (unsigned i = 0; i < test.count; i++) {
        assert(fgets(row, sizeof(row), test.file));
        unsigned index, tick;
        double ms;
        assert(sscanf(row, "C\tcity\tbase\t%u\t%u\t%lf", &index, &tick, &ms) == 3);
        assert(index == i && tick == i * 2 && ms == (i ? 33.333 : 16.667));
        unsigned columns = 1;
        for (const char *c = row; *c; c++) columns += *c == '\t';
        assert(columns == 30 && strstr(row, "\t7\t720\t240\t1\t8\n"));
    }
    assert(fgets(row, sizeof(row), test.file));
    assert(!strcmp(row, "B\tcity\tbase\t2\t0\t2\t40.00\t16.667\t33.333\t33.333\t33.333\t50.0\t50.0\n"));
    assert(!fgets(row, sizeof(row), test.file));
    fclose(test.file);
    test.file = NULL;

    assert(perf_cards_next(&test, 1) && test.stage == STAGE_CITY && test.variant == CARD_NO_MOVIE);
    assert(perf_cards_next(&test, 0) && test.failed && test.stage == STAGE_CITY && test.variant == CARD_NO_BLOOM);
    test.variant = CARD_BASE;
    perf_cards_begin(&test, 1000000);
    assert(perf_cards_frame(&test, -1, 90000000, sample) == CARD_WAIT);
    assert(perf_cards_frame(&test, 0, 90016667, sample) == CARD_SAMPLE);
    assert(perf_cards_frame(&test, 1, 92000000, sample) == CARD_SAMPLE);
    assert(perf_cards_frame(&test, -1, 96000000, sample) == CARD_COMPLETE);
    perf_cards_begin(&test, 1000000);
    assert(perf_cards_frame(&test, -1, 91000000, sample) == CARD_TIMEOUT);
    perf_cards_begin(&test, 1000000);
    assert(perf_cards_frame(&test, 0, 2000000, sample) == CARD_SAMPLE);
    assert(perf_cards_frame(&test, 0, 17000000, sample) == CARD_TIMEOUT);
    test.file = tmpfile();
    assert(test.file && perf_cards_report(&test, "city", 0));
    rewind(test.file);
    assert(fgets(row, sizeof(row), test.file) && !strncmp(row, "C\tcity\tbase\t0\t0\t", 16));
    assert(!fgets(row, sizeof(row), test.file));  /* Partial passes do not produce a B row. */
    fclose(test.file);
    test.file = NULL;
    assert(perf_cards_next(&test, 0) && test.failed && test.stage == STAGE_OIL_PLATFORM && test.variant == CARD_BASE);

    assert(!boss_card_render_flags(1, STAGE_CITY, -1) && !boss_card_render_flags(0, STAGE_CITY, 0));
    assert(!boss_card_render_flags(1, STAGE_COLOSSEUM, 100));
    /* Old Colosseum card layout: gameplay cull rejected the boss at this Y separation. */
    const int old_side_cull = 1299.31f < 860.41f;
    assert(boss_pose_pass(1, 1, old_side_cull) == BOSS_POSE_CARD);
    assert(!boss_pose_pass(1, 0, old_side_cull));
    assert(!boss_pose_pass(0, 1, 1));
    assert(boss_pose_pass(1, 0, 1) == BOSS_POSE_WORLD);
    assert(boss_pose_pass(1, 1, 1) == BOSS_POSE_CARD);
    assert(boss_card_render_flags(1, STAGE_PRISON, 100) == (CARD_RENDER_REDUCED_SCENE | CARD_RENDER_SIMPLE_BLOOM));
    assert(boss_card_render_flags(1, STAGE_ROBOT_FACTORY, 0) == CARD_RENDER_REDUCED_SCENE);
    assert(boss_card_render_flags(1, STAGE_MILITARY_BASE, 0) == CARD_RENDER_SIMPLE_BLOOM);
    assert(boss_card_render_flags(1, STAGE_OIL_PLATFORM, 0) == CARD_RENDER_QUARTER_FX);
    colo_card_comparison_test(&test);
}

static void mine_fx_runner_test(void) {
    PerfTest test;
    perf_test_start(&test, PERF_TEST_MINE, PERF_TEST_MINE_ZONES, PERF_VARIANTS_ARENA);
    const char *const shots[] = {"drill_electric_22560_base", "drill_electric_22560_target_only",
                                 "zk20_weak_23008_base", "zk20_weak_23008_target_only", "drill_budget_21570_base"};
    const float positions[][2] = {{22560, 9528}, {23008, 6528}, {21570, 6784}};
    int captures = 0, setups = 0;
    for (int tick = 0; tick < 60 * 45 && test.zone < 3; tick++) {
        PerfTestOut out;
        perf_test_frame(&test, &(PerfTestFrame){.held = 1, .frame_ms = 1000.0f / 60}, 1.0f / 60, &out);
        if (out.scene_start) {
            assert(setups < 3 && out.place && out.y == positions[setups][0] && out.z == positions[setups][1]);
            setups++;
        }
        if (out.shot[0]) {
            assert(captures < 5 && !strcmp(out.shot, shots[captures]));
            captures++;
        }
    }
    assert(setups == 3 && captures == 5 && test.zone == 3 && test.active);
}

static void live_runner_test(void) {
    PerfTest test;
    const PerfTestZone mib[] = {PERF_TEST_MIB[3], PERF_TEST_MIB[PERF_TEST_MIB_ZONES - 1]};
    assert(PERF_TEST_MIB[4].scene == PERF_LIVE_MIB_OVERLAY && PERF_TEST_MIB[4].y == mib[0].y &&
           PERF_TEST_MIB[4].z == mib[0].z && PERF_TEST_MIB[4].hold == mib[0].hold);
    perf_test_start(&test, mib, 2, PERF_VARIANTS_CITY);
    PerfTestOut out;
    PerfTestFrame f = {.frame_ms = 9, .interval_us = 20000};
    int places = 0, results = 0;
    for (int tick = 0; test.active && tick < 3000; tick++) {
        f.live_event = test.zone == 1 && test.t > 1;
        f.fight = test.phase == PERF_PHASE_WAIT && test.t > 2;
        perf_test_frame(&test, &f, .009f, &out);
        assert(!out.shot[0] && !out.scene_start && out.variant == PERF_VAR_BASE);
        if (out.place) places++;
        if (out.line) {
            if (results++ == 0) assert(!strcmp(out.line, "T\tconveyors_63760\tevent_not_seen\n"));
            else {
                assert(strstr(out.line, "\nL\tbattalion_main_gun\t"));
                assert(strstr(out.line, "\t20.000\t20.000\t20.000\t100.0\n"));
            }
        }
    }
    assert(!test.active && places == 2 && results == 2);

    perf_test_start(&test, &PERF_TEST_RADIO_TOWER[PERF_TEST_RADIO_TOWER_ZONES - 1], 1, PERF_VARIANTS_RADIO_TOWER);
    f.fight = f.live_event = 0;
    perf_test_frame(&test, &f, .009f, &out);
    assert(out.place && out.live == PERF_LIVE_AVIATOR && test.phase == PERF_PHASE_WAIT);
    perf_test_frame(&test, &f, .009f, &out);
    assert(test.phase == PERF_PHASE_WAIT && !out.line);
    f.fight = 1;
    perf_test_frame(&test, &f, .009f, &out);
    assert(test.phase == PERF_PHASE_MEASURE && !out.line);
    f.live_event = 1;
    perf_test_frame(&test, &f, .009f, &out);
    assert(out.done && strstr(out.line, "\nL\taviator_sweep_kamikaze\t1\t"));

    perf_test_start(&test, &PERF_TEST_MIB[PERF_TEST_MIB_ZONES - 2], 1, 1);
    f.restart_us = 0;
    perf_test_frame(&test, &f, .009f, &out);
    assert(out.place && out.live == PERF_LIVE_RESTART);
    perf_test_frame(&test, &f, .009f, &out);
    assert(!out.done && !out.line);
    f.restart_us = 30450;
    perf_test_frame(&test, &f, .009f, &out);
    assert(out.done && !strcmp(out.line, "Q\tcheckpoint_restart\t30.450\n"));

    perf_test_start(&test, PERF_TEST_CITY, 1, PERF_VARIANTS_CITY);
    test.baseline_only = 1;
    for (int tick = 0; test.active && tick < 500; tick++) {
        perf_test_frame(&test, &f, .009f, &out);
        assert(!out.shot[0] && out.variant == PERF_VAR_BASE && !perf_test_shot_soon(&test));
    }
    assert(out.done && strstr(out.line, "\nL\tstand_3086\t"));
}

static void colo_event_window_test(void) {
    PerfTest test;
    PerfTestOut out;
    perf_test_start(&test, PERF_TEST_COLO_ROUTE, 1, PERF_VARIANTS_CITY);
    PerfTestFrame f = {.frame_ms = 9, .interval_us = 250000, .fight = 1};
    perf_test_frame(&test, &f, .001f, &out);
    assert(!out.place && out.live == PERF_LIVE_COLO_INSERTION && test.phase == PERF_PHASE_WAIT);
    perf_test_frame(&test, &f, .001f, &out);
    assert(test.phase == PERF_PHASE_WAIT && !out.line && !test.frames && !test.timing.count);

    /* The first valid frame counts; neither the wait nor the phase exit does. */
    const unsigned intervals[] = {30000, 10000, 16000};
    f.live_event = 1;
    f.interval_us = 0;
    perf_test_frame(&test, &f, .001f, &out);
    assert(test.phase == PERF_PHASE_WAIT && !test.frames && !test.timing.count);
    for (unsigned i = 0; i < sizeof(intervals) / sizeof(*intervals); i++) {
        f.interval_us = intervals[i];
        perf_test_frame(&test, &f, .001f, &out);
        assert(test.phase == PERF_PHASE_MEASURE && !out.line && !out.done);
        assert(test.frames == i + 1 && test.timing.count == i + 1);
    }
    f.live_event = 0;
    f.interval_us = 500000;
    perf_test_frame(&test, &f, .001f, &out);
    assert(out.done && out.line && test.frames == 3 && test.timing.count == 3);
    const char *timing = strchr(out.line, '\n');
    assert(timing && !strcmp(timing, "\nL\tcolo_insertion\t3\t30.000\t30.000\t30.000\t33.3\t16.000\n"));
}

static void colo_fixed_window_test(void) {
    const PerfTestZone zone = {"colo_landmark", PERF_TEST_LIVE, 4314, -1088, PERF_LIVE_COLO_LANDMARK, .125f};
    PerfTest test;
    PerfTestOut out;
    for (int lose_phase = 0; lose_phase <= 1; lose_phase++) {
        perf_test_start(&test, &zone, 1, PERF_VARIANTS_CITY);
        PerfTestFrame f = {.frame_ms = 9, .interval_us = 250000};
        perf_test_frame(&test, &f, .001f, &out);
        assert(out.place && out.y == zone.y && out.z == zone.z && out.live == zone.scene);
        perf_test_frame(&test, &f, .001f, &out);
        assert(test.phase == PERF_PHASE_WAIT && !out.place && !out.line);

        /* From the first valid present, 15.625 + 46.875 + 62.5 ms reaches hold, not game dt. */
        const unsigned intervals[] = {62500, 15625, 46875};
        f.live_event = 1;
        for (unsigned i = 0; i < sizeof(intervals) / sizeof(*intervals); i++) {
            f.interval_us = intervals[i];
            perf_test_frame(&test, &f, .001f, &out);
            assert(test.phase == PERF_PHASE_MEASURE && !out.line && !out.done);
            assert(test.frames == i + 1 && test.timing.count == i + 1);
        }
        f.live_event = !lose_phase;
        f.interval_us = lose_phase ? 15625 : 62500;
        perf_test_frame(&test, &f, .001f, &out);
        assert(out.done && out.line && test.frames == (lose_phase ? 3u : 4u) && test.timing.count == test.frames);
        if (lose_phase) assert(!strcmp(out.line, "T\tcolo_landmark\tevent_not_seen\n"));
        else {
            const char *timing = strchr(out.line, '\n');
            assert(timing && !strcmp(timing, "\nL\tcolo_landmark\t4\t62.500\t62.500\t62.500\t75.0\t46.875\n"));
        }
    }
}

static void colo_arena_comparison_test(void) {
    static const char *const names[] = {"colo_arena_target_start", "colo_arena_direct", "colo_arena_batch_fog",
                                        "colo_arena_target_repeat"};
    static const int scenes[] = {PERF_LIVE_COLO_ARENA_TARGET, PERF_LIVE_COLO_ARENA_DIRECT,
                                 PERF_LIVE_COLO_ARENA_BATCH_FOG, PERF_LIVE_COLO_ARENA_TARGET};
    assert(PERF_TEST_COLO_ARENA_ZONES == sizeof(names) / sizeof(*names));
    assert(perf_colo_arena_replay(PERF_LIVE_COLO_ARENA_FULL) && perf_colo_arena_replay(PERF_LIVE_COLO_ARENA_OFF));
    assert(!perf_colo_arena_replay(PERF_LIVE_COLO_WIND) && !perf_colo_arena_replay(PERF_LIVE_COLO_INTRO));

    PerfTest test;
    PerfTestOut out;
    perf_test_start(&test, PERF_TEST_COLO_ARENA, PERF_TEST_COLO_ARENA_ZONES, PERF_VARIANTS_CITY);
    for (int i = 0; i < PERF_TEST_COLO_ARENA_ZONES; i++) {
        const PerfTestZone *zone = &PERF_TEST_COLO_ARENA[i];
        assert(!strcmp(zone->name, names[i]) && zone->kind == PERF_TEST_LIVE && zone->scene == scenes[i]);
        assert(zone->y == 0 && zone->z == 0 && zone->hold == 6);
        assert(perf_live_colo_route(zone->scene) && perf_colo_arena_replay(zone->scene) && perf_colo_places(zone->scene));

        PerfTestFrame f = {.frame_ms = 9, .interval_us = 250000};
        perf_test_frame(&test, &f, .001f, &out);
        assert(out.place && out.y == zone->y && out.z == zone->z && out.live == zone->scene);
        assert(test.phase == PERF_PHASE_WAIT && !out.shot[0] && !out.line);

        /* Even an early readiness signal cannot start the sample before two real seconds. */
        f.live_event = 1;
        for (int tick = 1; tick <= 8; tick++) {
            perf_test_frame(&test, &f, .001f, &out);
            assert(!out.place && !out.shot[0] && !out.line && !out.done && !perf_test_shot_soon(&test));
            assert(test.phase == (tick < 8 ? PERF_PHASE_WAIT : PERF_PHASE_MEASURE));
            assert(test.frames == (unsigned)(tick == 8));
        }
        for (int tick = 1; tick <= 24; tick++) {
            perf_test_frame(&test, &f, .001f, &out);
            assert(!out.place && !out.shot[0] && out.variant == PERF_VAR_BASE && !perf_test_shot_soon(&test));
            assert(test.frames == 1u + tick && !!out.line == (tick == 24));
        }
        char timing[96];
        snprintf(timing, sizeof(timing), "\nL\t%s\t25\t250.000\t250.000\t250.000\t100.0\t250.000\n", names[i]);
        const char *row = strchr(out.line, '\n');
        assert(row && !strcmp(row, timing));
        assert(out.done == (i + 1 == PERF_TEST_COLO_ARENA_ZONES));
    }
    assert(!test.active);
}

static void colo_fight_comparison_test(void) {
    static const char *const modes[] = {"full", "simple", "off", "reduced_off", "simple_old"};
    PerfTest test;
    PerfTestOut out;
    perf_test_start(&test, PERF_TEST_COLO_FIGHT, PERF_TEST_COLO_FIGHT_ZONES, 1);
    for (int i = 0; i < PERF_TEST_COLO_FIGHT_ZONES; i++) {
        const int cloud = (i % 2) == 0;
        const PerfTestZone *zone = &PERF_TEST_COLO_FIGHT[i];
        char name[64], line[110];
        snprintf(name, sizeof(name), "colo_%s_%s", cloud ? "cloud" : "handoff", modes[perf_colo_fight_mode(i)]);
        assert(!strcmp(name, zone->name));
        assert(zone->scene == (cloud ? PERF_LIVE_COLO_CLOUD : PERF_LIVE_COLO_HANDOFF));
        const unsigned frames = cloud ? PERF_COLO_CLOUD_FRAMES : 100;
        const uint64_t interval = (i / 2 + 1) * UINT64_C(100000);
        PerfTestFrame f = {.frame_ms = 9, .interval_us = interval};
        perf_test_frame(&test, &f, .001f, &out);
        assert(out.place == cloud && test.phase == PERF_PHASE_WAIT && !out.line);
        f.live_event = 1;
        for (unsigned tick = 1; tick <= frames; tick++) {
            perf_test_frame(&test, &f, .001f, &out);
            assert(!out.place && !out.shot[0] && (!out.line || (cloud && tick == frames)));
        }
        if (!cloud) {
            f.live_event = 0;
            perf_test_frame(&test, &f, .001f, &out);
        }
        assert(out.line && test.frames == frames);
        snprintf(line, sizeof(line), "\nL\t%s\t%u\t%.3f\t", name, frames, interval / 1000.0);
        assert(strstr(out.line, line));
        assert(out.done == (i + 1 == PERF_TEST_COLO_FIGHT_ZONES));
    }
    assert(!test.active);
}

static void colo_replay_test(const PerfTestZone *zones, int count) {
    PerfTest test;
    PerfTestOut out;
    perf_test_start(&test, zones, count, 1);
    for (int i = 0; i < count; i++) {
        PerfTestFrame f = {.frame_ms = 25, .interval_us = 25000, .live_event = 1};
        perf_test_frame(&test, &f, .025f, &out);
        assert(out.place && out.live == zones[i].scene && test.phase == PERF_PHASE_WAIT);
        assert(!out.shot[0] && !out.ray_capture_shot && !perf_test_shot_soon(&test));
        unsigned warmup = 0;
        do {
            perf_test_frame(&test, &f, .025f, &out);
            assert(!out.place && !out.line && !out.shot[0] && !out.ray_capture_shot && ++warmup <= 32);
            assert(!perf_test_shot_soon(&test));
        } while (test.phase == PERF_PHASE_WAIT);
        assert(warmup >= 30 && test.phase == PERF_PHASE_MEASURE && test.frames == 1);
        for (unsigned j = 1; j < PERF_COLO_CLOUD_FRAMES; j++) {
            perf_test_frame(&test, &f, .025f, &out);
            assert(!out.place && !out.shot[0] && !out.ray_capture_shot && !perf_test_shot_soon(&test));
            assert(!!out.line == (j + 1 == PERF_COLO_CLOUD_FRAMES));
            if (j == 1) assert(test.t == PERF_COLO_FIGHT_DT);
        }
        char timing[96];
        snprintf(timing, sizeof(timing), "\nL\t%s\t720\t25.000\t", zones[i].name);
        assert(test.frames == PERF_COLO_CLOUD_FRAMES && out.line && strstr(out.line, timing));
        assert(out.done == (i + 1 == count));
    }
    assert(!test.active);
}

static void colo_parts_comparison_test(void) {
    static const unsigned omit[] = {COLO_PART_KEEP, COLO_PART_BACKGROUND, COLO_PART_FOREGROUND,
        COLO_PART_PLAYGROUND, COLO_PART_BODY, COLO_PART_FX_DRAW, COLO_PART_FX_BUILD,
        COLO_PART_BUBBLES_DRAW, COLO_PART_BUBBLES_BUILD,
        COLO_PART_KEEP, COLO_PART_BODY, COLO_PART_FX_DRAW, COLO_PART_FX_BUILD,
        COLO_PART_BUBBLES_DRAW, COLO_PART_BUBBLES_BUILD};
    assert(PERF_TEST_COLO_PARTS_ZONES == sizeof(omit) / sizeof(*omit));
    colo_replay_test(PERF_TEST_COLO_PARTS, PERF_TEST_COLO_PARTS_ZONES);
    for (int i = 0; i < PERF_TEST_COLO_PARTS_ZONES; i++) {
        assert(PERF_COLO_PARTS_OMIT[i] == omit[i]);
        const PerfTestZone *zone = &PERF_TEST_COLO_PARTS[i];
        assert(zone->scene == (i < 9 ? PERF_LIVE_COLO_CLOUD : PERF_LIVE_COLO_WURM));
        if (omit[i] == COLO_PART_BUBBLES_DRAW) assert(strstr(zone->name, "_no_bubbles_draw"));
        if (omit[i] == COLO_PART_BUBBLES_BUILD) assert(strstr(zone->name, "_no_bubbles_build"));
    }
}

static void colo_cloud_fx_profile_test(void) {
    colo_replay_test(PERF_TEST_COLO_CLOUD_FX, PERF_TEST_COLO_FX_ZONES);
    for (int i = 0; i < PERF_TEST_COLO_FX_ZONES; i++)
        assert(PERF_TEST_COLO_CLOUD_FX[i].scene == PERF_LIVE_COLO_CLOUD);

    PerfColoFx profile = {0};
    PerfTrace trace = {0};
    FxSystem systems[] = {{.name = "xel"}};
    const EffectLibrary lib = {.systems = systems, .system_count = 1};
    const ColoFxSignature fast = {26, 3, 18, 123}, slow = {326, 7, 300, 456};
    perf_colo_fx_sample(&profile, 0, 0, 16667, 400, 50, fast);
    perf_colo_fx_sample(&profile, 0, 1, 20000, 2200, 130, slow);
    assert(perf_colo_fx_report(&profile, &trace, &lib, "base", 0, 318));
    assert(strstr(trace.text[0], "U\tbase\twindow\t1\t2\t1\t2600\t180\t352\t326\n"));

    perf_colo_fx_emitter(&profile, 0, 0, 18, 0, 100);
    perf_colo_fx_sample(&profile, 1, 0, 17500, 420, 50, fast);
    perf_colo_fx_clear_tick(&profile);
    perf_colo_fx_emitter(&profile, 0, 1, 300, 240, 1500);
    perf_colo_fx_sample(&profile, 1, 1, 17501, 2300, 130, slow);
    assert(perf_colo_fx_report(&profile, &trace, &lib, "detail", 1, 318));
    const char *rank1 = strstr(trace.text[0], "E\tdetail\txel\tmesh\t1500\t300\t240\t1500\t300\t240\n");
    const char *rank2 = strstr(trace.text[0], "E\tdetail\txel\tsprite_or_ribbon\t100\t18\t0\t0\t0\t0\n");
    assert(rank1 && rank2 && rank1 < rank2);
    assert(strstr(trace.text[0], "I\tdetail\t0\t318\t318\n"));
    assert(!perf_colo_fx_report(&profile, &trace, &lib, "bad", 1, 317));
    const ColoFxSignature reordered = {326, 7, 300, 789};
    perf_colo_fx_sample(&profile, 1, 1, 17501, 2300, 130, reordered);
    assert(profile.mismatches == 1);
}

static void colo_cloud_instancing_comparison_test(void) {
    assert(PERF_COLO_INSTANCING_BASE == 0 && PERF_COLO_INSTANCING_ON == 1 && PERF_TEST_COLO_INSTANCING_ZONES == 2);
    static const char *const names[] = {"colo_cloud_instances_base", "colo_cloud_instances_on"};
    for (int i = 0; i < PERF_TEST_COLO_INSTANCING_ZONES; i++) {
        const PerfTestZone *zone = &PERF_TEST_COLO_CLOUD_INSTANCING[i];
        assert(!strcmp(zone->name, names[i]) && zone->kind == PERF_TEST_LIVE && zone->scene == PERF_LIVE_COLO_CLOUD);
        assert(zone->y == 0 && zone->z == 0 && zone->hold == 12);
    }
    colo_replay_test(PERF_TEST_COLO_CLOUD_INSTANCING, PERF_TEST_COLO_INSTANCING_ZONES);
    colo_replay_test(PERF_TEST_COLO_BUBBLES, PERF_TEST_COLO_BUBBLES_ZONES);
}

/* Every attack zone of fixed length must also leave time to attack before its quiet end. */
static void colo_effects_zones_test(void) {
    int attacks = 0, retry = 0;
    for (int i = 0; i < PERF_TEST_COLO_EFFECTS_ZONES; i++) {
        const PerfTestZone *zone = &PERF_TEST_COLO_EFFECTS[i];
        assert(zone->kind == PERF_TEST_LIVE && (perf_live_colo_route(zone->scene) || zone->scene == PERF_LIVE_RESTART));
        retry += zone->scene == PERF_LIVE_RESTART;
        if (!perf_effects_attacks(zone->scene)) continue;
        attacks++;
        assert(!zone->hold || zone->hold >= 3 * PERF_EFFECTS_QUIET_S);
    }
    assert(attacks && retry == 1);
    assert(!perf_effects_attacks(PERF_LIVE_COLO_CARD) && !perf_effects_attacks(PERF_LIVE_COLO_WIND));
}

static void colo_window_timeout_test(void) {
    PerfTest test;
    PerfTestOut out;
    for (int seen = 0; seen <= 1; seen++) {
        perf_test_start(&test, PERF_TEST_COLO_ROUTE, 1, 1);
        PerfTestFrame f = {.frame_ms = 9, .interval_us = 1000000, .fight = 1};
        perf_test_frame(&test, &f, .001f, &out);
        if (seen) {
            f.live_event = 1;
            perf_test_frame(&test, &f, .001f, &out);
        }
        /* Either the phase never starts, or it starts and never exits. */
        for (int second = 1; second < PERF_TEST_WAIT_S; second++) {
            perf_test_frame(&test, &f, .001f, &out);
            assert(test.phase == (seen ? PERF_PHASE_MEASURE : PERF_PHASE_WAIT) && !out.line && !out.done);
        }
        perf_test_frame(&test, &f, .001f, &out);
        assert(out.done && out.line && !strcmp(out.line, "T\tcolo_insertion\ttimeout\n"));
        assert(test.timing.count == (seen ? (unsigned)PERF_TEST_WAIT_S + 1 : 0));
    }
}

static void ray_stock_projection_test(void) {
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0};
    const uint16_t index[3] = {0, 1, 2};
    LevelVertex verts[3] = {{.pos = {-1, -1, 2}}, {.pos = {1, -1, 2}}, {.pos = {-1, 1, 2}}}, out[6];
    assert(ray_water_project_triangle(verts, index, matrix, out) == 3);
    assert(out[0].pos[2] == .5f && out[0].uv0[0] == .25f && out[0].uv0[1] == .75f);

    verts[2].pos[2] = .5f;
    assert(ray_water_project_triangle(verts, index, matrix, out) == 6);

    int on_near = 0;
    for (int i = 0; i < 6; i++) {
        assert(out[i].pos[2] >= .5f && out[i].pos[2] <= 1.0f);
        assert(out[i].uv0[0] == .5f + .5f * out[i].pos[0] && out[i].uv0[1] == .5f - .5f * out[i].pos[1]);
        on_near += out[i].pos[2] == 1.0f;
    }
    assert(on_near == 3);
    verts[0].pos[2] = verts[1].pos[2] = .5f;
    assert(ray_water_project_triangle(verts, index, matrix, out) == 0);
}

static void ray_stock_waves_test(void) {
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0};
    const uint16_t index[3] = {0, 1, 2}, reversed[3] = {1, 0, 2};
    LevelVertex verts[3] = {{.pos = {-1, -1, 2}}, {.pos = {1, -1, 2}}, {.pos = {-1, 1, 2}}};
    LevelVertex a[6 * RAY_WATER_WAVE_TRIANGLES], b[6 * RAY_WATER_WAVE_TRIANGLES];
    const unsigned n = ray_water_project_waves(verts, index, matrix, 0, a);
    assert(n == 3 * RAY_WATER_WAVE_TRIANGLES);
    assert(ray_water_project_waves(verts, index, matrix, 1, b) == n);
    int changed = 0;
    for (unsigned i = 0; i < n; i++) {
        assert(!memcmp(a[i].pos, b[i].pos, sizeof(a[i].pos)) && a[i].pos[2] == .5f);
        assert(fabsf(a[i].uv0[0] - (.5f + .5f * a[i].pos[0])) <= .014f);
        assert(fabsf(a[i].uv0[1] - (.5f - .5f * a[i].pos[1])) <= .017f);
        changed += fabsf(a[i].uv0[0] - b[i].uv0[0]) > .001f;
    }
    assert(changed == (int)n);
    assert(ray_water_project_waves(verts, reversed, matrix, 0, b) == n);
    for (unsigned i = 0; i < n; i++) if (a[i].pos[1] == -.5f) {
        int found = 0;
        for (unsigned j = 0; j < n; j++) if (fabsf(a[i].pos[0] - b[j].pos[0]) < .00001f && b[j].pos[1] == -.5f) {
            assert(fabsf(a[i].uv0[0] - b[j].uv0[0]) < .00001f && fabsf(a[i].uv0[1] - b[j].uv0[1]) < .00001f);
            found = 1;
        }
        assert(found);
    }
    verts[2].pos[2] = .5f;
    const unsigned clipped = ray_water_project_waves(verts, index, matrix, 0, a);
    assert(clipped && clipped <= 6 * RAY_WATER_WAVE_TRIANGLES);
    for (unsigned i = 0; i < clipped; i++) assert(a[i].pos[2] >= .5f && a[i].pos[2] <= 1.0f);
}

static void ray_reused_capture_projection_test(void) {
    const float capture[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0};
    const float current[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, .25f, 0, 1, 0};
    const uint16_t index[3] = {0, 1, 2};
    /* The third corner is clipped at the current near plane. */
    const LevelVertex verts[3] = {{.pos = {-1, -1, 2}}, {.pos = {1, -1, 2}}, {.pos = {-1, 1, .5f}}};
    LevelVertex a[6 * RAY_WATER_WAVE_TRIANGLES], b[6 * RAY_WATER_WAVE_TRIANGLES];
    assert(ray_water_project_triangle(verts, index, capture, a) == 6);
    assert(ray_water_project_triangle_capture(verts, index, current, capture, b) == 6);
    for (unsigned i = 0; i < 6; i++) {
        assert(b[i].pos[0] > a[i].pos[0] && b[i].pos[2] == a[i].pos[2]);
        assert(fabsf(b[i].uv0[0] - a[i].uv0[0]) < .00001f && fabsf(b[i].uv0[1] - a[i].uv0[1]) < .00001f);
    }
    const unsigned n = ray_water_project_waves(verts, index, capture, .37f, a);
    assert(n > 0 && ray_water_project_waves_capture(verts, index, current, capture, .37f, b) == n);
    for (unsigned i = 0; i < n; i++) {
        assert(b[i].pos[0] > a[i].pos[0] && b[i].pos[2] == a[i].pos[2]);
        assert(fabsf(b[i].uv0[0] - a[i].uv0[0]) < .00001f && fabsf(b[i].uv0[1] - a[i].uv0[1]) < .00001f);
    }
}

static void ray_capture_policy_test(void) {
    const unsigned full = RAY_PASS_CAPTURE | RAY_PASS_RECEIVER;
    const unsigned modes[] = {0, RAY_PASS_CAPTURE, RAY_PASS_RECEIVER, full, full};
    assert(!perf_ray_water_passes(1, PERF_LIVE_RAY_ZK52, RAY_DIAG_RIPPLE));
    for (int d = 0; d < RAY_DIAG_COUNT; d++) {
        assert(perf_ray_water_passes(1, PERF_LIVE_NONE, d) == modes[d]);
        assert(perf_ray_water_passes(0, PERF_LIVE_NONE, d) == full);
        for (int vita = 0; vita <= 1; vita++) {
            assert(!perf_ray_water_passes(vita, PERF_LIVE_RAY_MB2_RIPPLE, d));
            assert(perf_ray_water_passes(vita, PERF_LIVE_RAY_MB2_REFLECTION, d) == full);
            assert(perf_ray_water_passes(vita, PERF_LIVE_RAY_MB2_STOCK_COPY, d) == full);
            assert(perf_ray_water_passes(vita, PERF_LIVE_RAY_MB2_STOCK_NO_DEPTH, d) == full);
        }
    }
}

static void ray_mb2_runner_test(void) {
    assert(PERF_TEST_RAY_ZONES == 4 && PERF_TEST_RAY_PORT_ZONES == 2);
    const PerfTestZone *zones = PERF_TEST_RAY;
    assert(zones[0].scene == PERF_LIVE_RAY_MB2_RIPPLE && zones[1].scene == PERF_LIVE_RAY_MB2_REFLECTION);
    assert(zones[0].hold == zones[1].hold);
    PerfTest test;
    perf_test_start(&test, zones, PERF_TEST_RAY_ZONES, 1);
    PerfTestOut out;
    for (int i = 0; i < PERF_TEST_RAY_ZONES; i++) {
        const int probe = zones[i].scene == PERF_LIVE_RAY_MB2_REFLECTION;
        assert(zones[i].scene == PERF_LIVE_RAY_MB2_RIPPLE + i && zones[i].y == zones[0].y && zones[i].z == zones[0].z);
        PerfTestFrame f = {.interval_us = 20000, .frame_ms = 9};
        perf_test_frame(&test, &f, .009f, &out);
        assert(out.place && out.live == zones[i].scene && test.phase == PERF_PHASE_WAIT);
        perf_test_frame(&test, &f, .009f, &out);
        assert(test.phase == PERF_PHASE_WAIT && !out.line);
        f.fight = f.live_event = 1;
        perf_test_frame(&test, &f, .009f, &out);
        assert(test.phase == PERF_PHASE_SETTLE && !out.line && !out.shot[0]);
        for (int tick = 0; tick < 60 && test.phase == PERF_PHASE_SETTLE; tick++) {
            const int banner_hidden = perf_test_shot_soon(&test);
            perf_test_frame(&test, &f, .009f, &out);
            assert(!out.line && !out.place && (!out.shot[0] || banner_hidden));
        }
        assert(test.phase == (probe ? PERF_PHASE_RAY_PROBE : PERF_PHASE_GAP));
        assert(!strcmp(out.shot, zones[i].name) && out.ray_capture_shot == probe && perf_test_shot_soon(&test));
        assert(!perf_test_ray_probe(&test));
        /* Slow screenshot frames must not reach the timing, receiver or capture totals. */
        f.interval_us = 400000;
        f.ray_reflection = f.ray_capture = 1;
        if (probe) {
            for (int tick = 0; tick < PERF_RAY_PROBE_END_TICK; tick++) {
                assert(test.phase == PERF_PHASE_RAY_PROBE && perf_test_ray_probe(&test) == (tick > 0));
                assert(perf_test_shot_soon(&test));
                perf_test_frame(&test, &f, .009f, &out);
                assert(!strcmp(out.shot, tick + 1 == PERF_RAY_PROBE_SHOT_TICK ? "ray_mb2_receiver" : ""));
                assert(!out.ray_capture_shot && !out.line && !out.place);
                assert(!test.frames && !test.timing.count && !test.ray_reflection_frames && !test.ray_capture_frames);
            }
            assert(test.phase == PERF_PHASE_GAP && test.t == 0 && !perf_test_ray_probe(&test));
        }
        perf_test_frame(&test, &f, .009f, &out);
        assert(test.phase == PERF_PHASE_MEASURE && !out.line && !out.shot[0]);
        assert(!test.frames && !test.timing.count && !test.ray_reflection_frames && !test.ray_capture_frames);
        f.interval_us = 20000;
        f.ray_reflection = i;
        for (int tick = 0; tick < 420 && test.phase == PERF_PHASE_MEASURE; tick++) {
            perf_test_frame(&test, &f, .009f, &out);
            assert(!out.shot[0] && !out.place);
        }
        char expected[80];
        snprintf(expected, sizeof(expected), "\nW\t%s\t%u\t%u\n", zones[i].name, test.frames, i ? test.frames : 0);
        assert(out.line && strstr(out.line, "\t20.000\t20.000\t20.000\t100.0\n") && strstr(out.line, expected));
        assert(test.ray_capture_frames == test.frames && !strstr(out.line, "\nK\t"));
        assert(out.done == (i == PERF_TEST_RAY_ZONES - 1));
    }
}

static void ray_route_runner_test(void) {
    static const struct { const char *name; int scene, place; } expected[] = {
        {"ray_opening",       PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_mb1_warehouse", PERF_LIVE_RAY_ROUTE_MB1,      1},
        {"ray_mb1_drop",      PERF_LIVE_RAY_ROUTE_DROP,     0},
        {"ray_lv00",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv01",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv02_dog",      PERF_LIVE_RAY_ROUTE_DOG,      1},
        {"ray_lv03",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv04",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv05",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv06",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv07_mb2",      PERF_LIVE_RAY_ROUTE_MB2,      1},
        {"ray_mb2_exit",      PERF_LIVE_RAY_ROUTE_MB2_EXIT, 0},
        {"ray_lv08",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv09",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv10",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv11",          PERF_LIVE_RAY_ROUTE_AREA,     1},
        {"ray_lv12_ladder",   PERF_LIVE_RAY_ROUTE_LADDER,   1},
        {"ray_lv13_final",    PERF_LIVE_RAY_ROUTE_FINAL,    1},
        {"ray_final_ex",      PERF_LIVE_RAY_ROUTE_EX,       0},
        {"ray_clear",         PERF_LIVE_RAY_ROUTE_CLEAR,    0},
    };
    assert(PERF_TEST_RAY_ROUTE_ZONES == sizeof(expected) / sizeof(*expected));
    assert(PERF_LIVE_RAY_ROUTE_CLEAR - PERF_LIVE_RAY_ROUTE_AREA == 9);
    assert(!perf_live_ray_route(PERF_LIVE_RAY_ROUTE_AREA - 1) && !perf_live_ray_route(PERF_LIVE_RAY_ROUTE_CLEAR + 1));
    PerfTest test;
    PerfTestOut out;
    perf_test_start(&test, PERF_TEST_RAY_ROUTE, PERF_TEST_RAY_ROUTE_ZONES, PERF_VARIANTS_CITY);
    int seconds = 0;
    for (int i = 0; i < PERF_TEST_RAY_ROUTE_ZONES; i++) {
        const PerfTestZone *zone = &PERF_TEST_RAY_ROUTE[i];
        assert(zone->kind == PERF_TEST_LIVE && !strcmp(zone->name, expected[i].name));
        assert(zone->hold > 0 && zone->hold == (int)zone->hold && zone->scene == expected[i].scene);
        assert(perf_live_ray_route(zone->scene) && !perf_live_ray_mb2(zone->scene));
        assert(test.active && test.zone == i && test.phase == PERF_PHASE_ENTER && perf_test_variant_count(&test) == 1);
        perf_test_frame(&test, &(PerfTestFrame){.interval_us = 1000000, .ray_reflection = 1}, .001f, &out);
        assert(out.live == zone->scene && out.place == expected[i].place && test.phase == PERF_PHASE_MEASURE);
        if (out.place) assert(out.y == zone->y && out.z == zone->z);
        assert(!out.done && !out.line && !out.shot[0] && !out.scene_start && !out.hold_finish && !out.skip_boss);
        assert(!test.frames && !test.timing.count && !test.ray_reflection_frames && test.t == 0);

        /* One fast and one slow interval add up to exactly 1/16 s, independently of dt. */
        const unsigned frames = zone->hold * 32u;
        for (unsigned tick = 0; tick < frames; tick++) {
            const int last = tick + 1 == frames;
            const PerfTestFrame f = {.frame_ms = 9, .interval_us = tick % 2 ? 46875 : 15625,
                                     .live_event = !tick || (last && zone->scene != PERF_LIVE_RAY_ROUTE_DOG),
                                     .ray_reflection = i % 2 && tick % 2};
            perf_test_frame(&test, &f, .001f, &out);
            assert(!out.place && !out.shot[0] && !out.ray_capture_shot && !perf_test_shot_soon(&test));
            assert(!out.scene_start && !out.hold_finish && !out.skip_boss && !out.kill_boss && !out.boss_hold);
            assert(out.variant == PERF_VAR_BASE && !!out.line == last);
            if (!last) assert(test.phase == PERF_PHASE_MEASURE && out.live == zone->scene && !out.done);
        }
        char timing[96], water[64], prefix[64];
        snprintf(prefix, sizeof(prefix), "T\t%s\tbase\t%u\t", zone->name, frames);
        snprintf(timing, sizeof(timing), "\nL\t%s\t%u\t46.875\t46.875\t46.875\t50.0\n", zone->name, frames);
        snprintf(water, sizeof(water), "\nW\t%s\t%u\t%u\n", zone->name, frames, i % 2 ? frames / 2 : 0);
        assert(!strncmp(out.line, prefix, strlen(prefix)) && strstr(out.line, timing) && strstr(out.line, water));
        assert(out.done == (i == PERF_TEST_RAY_ROUTE_ZONES - 1));
        seconds += (int)zone->hold;
    }
    assert(!test.active && seconds == 300);
}

static void ray_route_completion_test(void) {
    const PerfTestZone sequence = {"sequence", PERF_TEST_LIVE, 0, 0, PERF_LIVE_RAY_ROUTE_DROP, 2};
    PerfTest test;
    PerfTestOut out;
    for (int late = 0; late <= 1; late++) {
        perf_test_start(&test, &sequence, 1, 1);
        PerfTestFrame f = {.interval_us = 250000, .frame_ms = 9};
        perf_test_frame(&test, &f, .001f, &out);
        assert(!out.place && out.live == sequence.scene && test.phase == PERF_PHASE_MEASURE);
        const unsigned frames = late ? 12 : 72; /* Event at 3 s, or drop failure at hold + 16 s. */
        for (unsigned tick = 0; tick < frames; tick++) {
            const int last = tick + 1 == frames;
            f.live_event = !tick || (late && last); /* An early pulse cannot satisfy the final-frame check. */
            f.ray_reflection = tick >= 8;
            perf_test_frame(&test, &f, .001f, &out);
            assert(!out.place && !out.shot[0] && !!out.line == last && out.done == last);
            if (!last) assert(out.live == sequence.scene && test.phase == PERF_PHASE_MEASURE);
        }
        if (late) {
            assert(strstr(out.line, "\nL\tsequence\t12\t250.000\t250.000\t250.000\t100.0\n"));
            assert(strstr(out.line, "\nW\tsequence\t12\t4\n"));
        } else assert(!strcmp(out.line, "T\tsequence\tevent_not_seen\n"));
    }

    /* Both an ordinary area and a confirmed sequence still need presented intervals. */
    PerfTestZone zone = sequence;
    for (int area = 0; area <= 1; area++) {
        zone.scene = area ? PERF_LIVE_RAY_ROUTE_AREA : sequence.scene;
        perf_test_start(&test, &zone, 1, 1);
        const PerfTestFrame f = {.frame_ms = 250, .live_event = 1};
        perf_test_frame(&test, &f, .25f, &out);
        for (int tick = 0; tick < 8; tick++) {
            perf_test_frame(&test, &f, .25f, &out);
            assert(!!out.line == (tick == 7));
        }
        assert(out.done && !strcmp(out.line, "T\tsequence\tno_interval_samples\n"));
    }

    /* A long window can fill the interval buffer without ending the sample early. */
    zone.hold = (PERF_LOG_CAPACITY + 64) / 64;
    perf_test_start(&test, &zone, 1, 1);
    const PerfTestFrame f = {.interval_us = 15625, .frame_ms = 9, .live_event = 1, .ray_reflection = 1};
    perf_test_frame(&test, &f, .001f, &out);
    for (unsigned tick = 0; tick < PERF_LOG_CAPACITY + 64; tick++)
        perf_test_frame(&test, &f, .001f, &out);
    char cap[64];
    snprintf(cap, sizeof(cap), "# L sequence: capped at %u intervals\n", (unsigned)PERF_LOG_CAPACITY);
    assert(out.done && strstr(out.line, cap) && test.ray_reflection_frames == PERF_LOG_CAPACITY + 64);
}

static void ray_ex_comparison_test(void) {
    static const char *names[] = {"ray_ex_stock", "ray_ex_stills", "ray_ex_no_dash", "ray_ex_stills_no_dash"};
    PerfTest test;
    PerfTestOut out;
    perf_test_start(&test, PERF_TEST_RAY_EX, PERF_TEST_RAY_EX_ZONES, 1);
    for (int i = 0; i < PERF_TEST_RAY_EX_ZONES; i++) {
        const PerfTestZone *zone = &PERF_TEST_RAY_EX[i];
        assert(!strcmp(zone->name, names[i]) && perf_live_ray_ex(zone->scene));
        assert(!perf_live_ray_route(zone->scene) && !perf_live_ray_mb2(zone->scene));
        assert(perf_ray_ex_stills(zone->scene) == (i & 1));
        assert(perf_ray_ex_no_dash(zone->scene) == !!(i & 2));
        const unsigned kept = perf_ray_ex_no_dash(zone->scene) ? 0 : 2;
        PerfTestFrame f = {.interval_us = 33333, .frame_ms = 9, .ray_monitor_draws = 3,
                           .ray_dash_built = 2, .ray_dash_kept = kept};
        perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
        assert(out.place && out.live == zone->scene && test.phase == PERF_PHASE_WAIT);
        assert(out.y == zone->y && out.z == zone->z);
        perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
        assert(test.phase == PERF_PHASE_WAIT && !test.frames);
        PerfTestFrame transform = {.ray_ex_transform = 1, .interval_us = 25000, .frame_ms = 24, .ray_monitor_draws = 1};
        for (unsigned j = 0; j < 6; j++) {
            perf_test_frame(&test, &transform, PERF_RAY_EX_DT, &out);
            assert(test.phase == PERF_PHASE_MEASURE && test.frames == j + 1 && !out.line);
        }
        f.fight = 1;
        perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
        assert(test.phase == PERF_PHASE_MEASURE && !test.frames && !out.line);
        for (unsigned j = 0; j < PERF_RAY_EX_FRAMES; j++) {
            perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
            assert(!out.place && !out.shot[0] && !!out.line == (j == PERF_RAY_EX_FRAMES - 1));
        }
        char intro_timing[96], intro_counts[96], timing[96], counts[96];
        snprintf(intro_timing, sizeof(intro_timing), "\nL\t%s_transform\t6\t25.000\t25.000\t25.000\t100.0\n", zone->name);
        snprintf(intro_counts, sizeof(intro_counts), "\nX\t%s_transform\t40.00\t6\t0\t0\n", zone->name);
        snprintf(timing, sizeof(timing), "\nL\t%s\t%d\t33.333\t33.333\t33.333\t100.0\n", zone->name, PERF_RAY_EX_FRAMES);
        snprintf(counts, sizeof(counts), "\nX\t%s\t30.00\t%u\t%u\t%u\n", zone->name,
                 3u * PERF_RAY_EX_FRAMES, 2u * PERF_RAY_EX_FRAMES, kept * PERF_RAY_EX_FRAMES);
        assert(out.line && strstr(out.line, intro_timing) && strstr(out.line, intro_counts));
        assert(strstr(out.line, timing) && strstr(out.line, counts));
        assert(out.done == (i == PERF_TEST_RAY_EX_ZONES - 1));
    }
    assert(!test.active);

    perf_test_start(&test, PERF_TEST_RAY_EX, 1, 1);
    PerfTestFrame frame = {.interval_us = 16667};
    perf_test_frame(&test, &frame, PERF_RAY_EX_DT, &out);
    frame.fight = 1;
    perf_test_frame(&test, &frame, PERF_RAY_EX_DT, &out);
    assert(out.done && !strcmp(out.line, "T\tray_ex_stock_transform\tevent_not_seen\n"));

    perf_test_start(&test, PERF_TEST_RAY_EX, 1, 1);
    frame.fight = 0;
    perf_test_frame(&test, &frame, PERF_RAY_EX_DT, &out);
    frame.ray_ex_transform = 1;
    perf_test_frame(&test, &frame, PERF_RAY_EX_DT, &out);
    frame.ray_ex_transform = 0;
    frame.fight = 1;
    perf_test_frame(&test, &frame, PERF_RAY_EX_DT, &out);
    frame.fight = 0;
    perf_test_frame(&test, &frame, PERF_RAY_EX_DT, &out);
    assert(out.done && !strcmp(out.line, "T\tray_ex_stock\tevent_not_seen\n"));
}

static void ray_laser_runner_test(void) {
    static const struct { const char *name; int scene, encounter; unsigned options; } modes[] = {
        {"ray_laser_mb2_base",       PERF_LIVE_RAY_LASER_MB2_BASE,       2, 0},
        {"ray_laser_mb2_shell",      PERF_LIVE_RAY_LASER_MB2_SHELL,      2, RAY_LASER_SHELL},
        {"ray_laser_mb2_reflection", PERF_LIVE_RAY_LASER_MB2_REFLECTION, 2, RAY_LASER_REUSE},
        {"ray_laser_mb2_both",       PERF_LIVE_RAY_LASER_MB2_BOTH,       2, RAY_LASER_SHELL | RAY_LASER_REUSE},
        {"ray_laser_final_base",     PERF_LIVE_RAY_LASER_FINAL_BASE,     3, 0},
        {"ray_laser_final_shell",    PERF_LIVE_RAY_LASER_FINAL_SHELL,    3, RAY_LASER_SHELL},
    };
    static const struct { const char *name; int scene, divisor; } resolution[] = {
        {"ray_laser_mb2_full",      PERF_LIVE_RAY_LASER_MB2,           1},
        {"ray_laser_mb2_half",      PERF_LIVE_RAY_LASER_MB2_HALF,      2},
        {"ray_laser_mb2_quarter",   PERF_LIVE_RAY_LASER_MB2_QUARTER,   4},
        {"ray_laser_final_full",    PERF_LIVE_RAY_LASER_FINAL,         1},
        {"ray_laser_final_half",    PERF_LIVE_RAY_LASER_FINAL_HALF,    2},
        {"ray_laser_final_quarter", PERF_LIVE_RAY_LASER_FINAL_QUARTER, 4},
    };
    _Static_assert(sizeof(modes) / sizeof(*modes) == PERF_TEST_RAY_LASER_ZONES, "Ray laser test modes");
    _Static_assert(sizeof(resolution) / sizeof(*resolution) == PERF_TEST_RAY_LASER_ZONES, "Ray laser resolution modes");
    _Static_assert(PERF_RAY_LASER_FRAMES == 156, "AirRay window length");
    for (int i = 0; i < PERF_TEST_RAY_LASER_ZONES; i++) {
        const PerfTestZone *zone = &PERF_TEST_RAY_LASER_RESOLUTION[i];
        assert(zone->kind == PERF_TEST_LIVE && !strcmp(zone->name, resolution[i].name));
        assert(zone->scene == resolution[i].scene && perf_ray_laser_encounter(zone->scene) == 2 + i / 3);
        assert(perf_ray_laser_divisor(zone->scene) == resolution[i].divisor);
        assert(perf_ray_laser_baseline(zone->scene) == (resolution[i].divisor == 1));
        assert(!perf_ray_laser_options(zone->scene));
        for (int j = 0; j < PERF_TEST_RAY_LASER_ZONES; j++) assert(zone->scene != modes[j].scene);
    }
    assert(perf_ray_laser_divisor(PERF_LIVE_NONE) == 1);
    assert(perf_ray_laser_divisor(PERF_LIVE_RAY_EX_BOTH) == 1);
    assert(!perf_ray_laser_encounter(PERF_LIVE_NONE) && !perf_ray_laser_options(PERF_LIVE_NONE));
    assert(!perf_ray_laser_baseline(PERF_LIVE_NONE) && !perf_ray_laser_baseline(PERF_LIVE_RAY_EX_BOTH));
    assert(!strcmp(PERF_RAY_LASER_HEADER, "# A\tzone\ttick\tinterval_ms\tgpu_wait_ms\tskin_cull_ms\tbeam_verts\twave_verts"
                                         "\twave_divisor\treduced_wave_verts\tshell\treuse\tcapture\treceiver\n"
                                         "# K\tzone\tframes\tcapture_frames\n"));
    PerfTest test;
    PerfTestOut out;
    perf_test_start(&test, PERF_TEST_RAY_LASER, PERF_TEST_RAY_LASER_ZONES, 1);
    for (int i = 0; i < PERF_TEST_RAY_LASER_ZONES; i++) {
        const PerfTestZone *zone = &PERF_TEST_RAY_LASER[i];
        const int encounter = modes[i].encounter;
        const unsigned options = modes[i].options;
        const int shell = !!(options & RAY_LASER_SHELL), reuse = !!(options & RAY_LASER_REUSE);
        assert(zone->kind == PERF_TEST_LIVE && !strcmp(zone->name, modes[i].name) && zone->scene == modes[i].scene);
        assert(perf_ray_laser_encounter(zone->scene) == encounter);
        assert(perf_ray_laser_divisor(zone->scene) == 4 && perf_ray_laser_options(zone->scene) == options);
        assert(perf_ray_laser_baseline(zone->scene) == !options);
        assert(!perf_live_ray_mb2(zone->scene) && !perf_live_ray_ex(zone->scene) && !perf_live_ray_route(zone->scene));
        PerfTestFrame f = {.fight = 1, .interval_us = 33333, .frame_ms = 25.0f, .ray_capture = 1, .ray_reflection = 1};
        perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
        assert(out.place && out.live == zone->scene && test.phase == PERF_PHASE_WAIT);
        assert(out.y == (encounter == 2 ? 38136.54f : 59779.16f) && out.z == (encounter == 2 ? 0 : 1114.58f));
        perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
        assert(test.phase == PERF_PHASE_WAIT && !test.frames && !out.shot[0]);
        assert(!test.ray_capture_frames && !test.ray_reflection_frames);

        /* One window of per-tick records and its summary must fit in the writable trace buffer. */
        PerfTrace trace = {0};
        perf_trace_line(&trace, "%s", PERF_RAY_LASER_HEADER);
        for (unsigned tick = 0; tick < PERF_RAY_LASER_FRAMES; tick++) {
            f.live_event = tick == 0;
            f.ray_reflection = encounter == 2 ? 3 : 0;
            f.ray_capture = encounter == 2 && (!reuse || tick % 4 == 0) ? 2 : 0;
            perf_trace_line(&trace, "A\t%s\t%u\t%.3f\t%.3f\t%.3f\t%u\t%u\t%d\t%u\t%d\t%d\t%d\t%d\n",
                            zone->name, tick, 33.333, 12.345, 12.345, 1024u, 16384u, 4, 16384u,
                            shell, reuse, !!f.ray_capture, !!f.ray_reflection);
            perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
            assert(test.frames == tick + 1 && !out.place && !out.shot[0]);
            assert(!!out.line == (tick + 1 == PERF_RAY_LASER_FRAMES));
        }
        const unsigned receivers = encounter == 2 ? PERF_RAY_LASER_FRAMES : 0;
        const unsigned captures = reuse ? (PERF_RAY_LASER_FRAMES + 3) / 4 : receivers;
        assert(test.ray_reflection_frames == receivers && test.ray_capture_frames == captures);
        char expected[192];
        const int expected_len = snprintf(expected, sizeof(expected),
            "\nL\t%s\t%d\t33.333\t33.333\t33.333\t100.0\nW\t%s\t%d\t%u\nK\t%s\t%d\t%u\n",
            zone->name, PERF_RAY_LASER_FRAMES, zone->name, PERF_RAY_LASER_FRAMES, receivers,
            zone->name, PERF_RAY_LASER_FRAMES, captures);
        assert(expected_len > 0 && (size_t)expected_len < sizeof(expected));
        assert(out.line == test.line && memchr(test.line, '\0', sizeof(test.line)));
        assert(!strncmp(out.line, "T\t", 2));
        const char *tail = strchr(out.line, '\n');
        assert(tail && !strcmp(tail, expected));
        const unsigned summary_at = trace.used[0];
        perf_trace_line(&trace, "%s", out.line);
        assert(!trace.dropped && trace.used[0] < sizeof(trace.text[0]));
        assert(trace.used[0] == summary_at + strlen(out.line) && !strcmp(trace.text[0] + summary_at, out.line));
        assert(out.done == (i + 1 == PERF_TEST_RAY_LASER_ZONES));
    }
    perf_test_start(&test, PERF_TEST_RAY_LASER, 1, 1);
    const PerfTestFrame no_launch = {.fight = 1};
    perf_test_frame(&test, &no_launch, PERF_RAY_EX_DT, &out);
    perf_test_frame(&test, &no_launch, PERF_TEST_WAIT_S, &out);
    assert(out.done && !strcmp(out.line, "T\tray_laser_mb2_base\ttimeout\n"));
}

/* Every replay covers the same ticks, takes its two pictures and leaves the ticks around them out of the timing. */
static void beam_runner_test(void) {
    PerfTest test;
    PerfTestOut out;
    perf_test_start(&test, PERF_TEST_BEAM, PERF_TEST_BEAM_ZONES, 1);
    for (int i = 0; i < PERF_TEST_BEAM_ZONES; i++) {
        const PerfTestZone *zone = &PERF_TEST_BEAM[i];
        assert(zone->scene == PERF_TEST_BEAM[PERF_TEST_BEAM_ZONES - 1 - i].scene);
        PerfTestFrame f = {.fight = 1, .interval_us = 8333, .frame_ms = 8};
        perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
        assert(out.place && test.phase == PERF_PHASE_WAIT);
        perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
        assert(test.phase == PERF_PHASE_WAIT && !test.frames);  /* fighting, but no shell yet */
        f.live_event = 1;
        int shots = 0;
        for (int tick = 0; tick < PERF_BEAM_TICKS; tick++) {
            perf_test_frame(&test, &f, PERF_RAY_EX_DT, &out);
            shots += out.shot[0] != 0;
            assert(!!out.line == (tick + 1 == PERF_BEAM_TICKS));
        }
        assert(shots == 2 && test.timing.count == PERF_BEAM_TICKS - 2 * PERF_BEAM_SHOT_TICKS);
        assert(strstr(out.line, "\nL\t") && out.done == (i + 1 == PERF_TEST_BEAM_ZONES));
    }
}

int main(void) {
    live_runner_test();
    colo_event_window_test();
    colo_fixed_window_test();
    colo_arena_comparison_test();
    colo_fight_comparison_test();
    colo_parts_comparison_test();
    colo_cloud_fx_profile_test();
    colo_cloud_instancing_comparison_test();
    colo_window_timeout_test();
    colo_effects_zones_test();
    beam_runner_test();
    ray_stock_projection_test();
    ray_stock_waves_test();
    ray_reused_capture_projection_test();
    ray_capture_policy_test();
    ray_mb2_runner_test();
    ray_route_runner_test();
    ray_route_completion_test();
    ray_ex_comparison_test();
    ray_laser_runner_test();
    hub_runner_test();
    tunnel_runner_test();
    boss_cards_runner_test();
    mine_fx_runner_test();
    PerfTest t;
    perf_test_start(&t, PERF_TEST_CITY, PERF_TEST_CITY_ZONES, PERF_VARIANTS_CITY);
    const int city_variants = perf_test_variant_count(&t);
    assert(city_variants == 9);
    PerfTestFrame f = {.frame_ms = 16.7f, .draws = 500, .triangles = 90000, .fx_vertices = 1200};
    PerfTestOut out;
    int places = 0, shots = 0, lines = 0, kills = 0, skips = 0, holds = 0, done = 0, fight_at = -1, finish_at = -1;
    int flyer_frames = 0, road_held_at = -1, road_starts = 0;
    char last_shot[48] = "";
    float measured = 0;
    for (int frame = 0; frame < 60 * 1800 && !done; frame++) {
        /* The boss intro takes 10 s after Beck reaches the trigger; the finisher starts 3 s after the kill. */
        f.fight = fight_at >= 0 && frame >= fight_at && finish_at < 0;
        f.finish = finish_at >= 0 && frame >= finish_at;
        f.held = road_held_at >= 0 && frame >= road_held_at;  /* a road collapse reaches its hold time 5 s in */
        f.frame_ms = frame % 30 ? 16.7f : 33.4f;
        const int banner_hidden = perf_test_shot_soon(&t);
        perf_test_frame(&t, &f, f.frame_ms / 1000.0f, &out);
        if (out.scene_start) {
            assert(out.scene >= PERF_SCENE_CITY_ROAD0 && out.scene <= PERF_SCENE_CITY_ROAD2 && out.hold == PERF_ROAD_HOLD);
            road_held_at = frame + 300;
            road_starts++;
        }
        if (out.place) {
            assert(places < PERF_TEST_CITY_ZONES - 1 && out.y == PERF_TEST_CITY[places].y && out.z == PERF_TEST_CITY[places].z);
            if (PERF_TEST_CITY[places].kind == PERF_TEST_BOSS) fight_at = frame + 600;
            places++;
        }
        if (out.kill_boss) {
            assert(fight_at >= 0);
            if (f.fight && finish_at < 0) finish_at = frame + 180;
            kills++;
        }
        skips += out.skip_boss;
        holds += out.hold_finish;
        assert(!out.skip_boss || !f.fight);
        if (out.flyers) {
            const PerfTestZone *z = &PERF_TEST_CITY[t.zone];
            assert(out.flyers == PERF_FLYERS && z->kind == PERF_TEST_PLACE &&
                   (z->scene == PERF_PLACE_FLYERS || z->scene == PERF_PLACE_KILL) &&
                   out.fire == (z->scene == PERF_PLACE_KILL));
            flyer_frames++;
        }
        if (out.shot[0]) {
            assert(banner_hidden && strcmp(out.shot, last_shot) && !strstr(out.shot, "quarter"));
            snprintf(last_shot, sizeof(last_shot), "%s", out.shot);
            shots++;
        }
        if (t.phase == PERF_PHASE_MEASURE) measured += f.frame_ms / 1000.0f;
        if (out.line) {
            assert(!strncmp(out.line, "T\t", 2) && !strstr(out.line, "timeout"));
            /* frames, fps: one 33 ms frame in 30, about 58 fps */
            unsigned frames = 0;
            float fps = 0;
            char zone[32], variant[16];
            assert(sscanf(out.line, "T\t%31s\t%15s\t%u\t%f", zone, variant, &frames, &fps) == 4);
            assert(frames > 200 && fps > 55 && fps < 60);
            lines++;
        }
        done = out.done;
    }
    assert(done && !t.active);
    assert(places == PERF_TEST_CITY_ZONES - 1 && kills > 0 && skips > 0 && holds > 0 && flyer_frames > 0 &&
           road_starts == 3);
    assert(shots == PERF_TEST_CITY_ZONES * (city_variants - 1) + 3 * 3 &&
           lines == PERF_TEST_CITY_ZONES * city_variants + 3 * 3);
    assert(measured > (PERF_TEST_CITY_ZONES * city_variants + 3 * 3) * PERF_TEST_MEASURE_S * 0.95f);
    /* A boss that never fights times the zone out; the finisher then times out too and the run still ends. */
    perf_test_start(&t, PERF_TEST_CITY + PERF_TEST_CITY_ZONES - 2, 2, PERF_VARIANTS_CITY);
    int timeouts = 0;
    done = 0;
    for (int frame = 0; frame < 60 * 200 && !done; frame++) {
        PerfTestFrame idle = {.frame_ms = 16.7f};
        perf_test_frame(&t, &idle, 1.0f / 60.0f, &out);
        timeouts += out.line && strstr(out.line, "timeout") != NULL;
        done = out.done;
    }
    assert(done && timeouts == 2);
    /* Radio Tower scenes: each started once, held from the frame it reports its hold time, measured while held; a
       scene that never holds (the official event has no crash fire) times out after the scene wait. */
    perf_test_start(&t, PERF_TEST_RADIO_TOWER, PERF_TEST_RADIO_TOWER_ZONES - 1, PERF_VARIANTS_RADIO_TOWER);
    int starts = 0, scene_lines = 0, held_at = -1, current = -1, rt_shots = 0;
    char variants_seen[256] = "";
    done = timeouts = 0;
    for (int frame = 0; frame < 60 * 900 && !done; frame++) {
        PerfTestFrame scene = {.frame_ms = 16.7f};
        scene.held = held_at >= 0 && frame >= held_at;
        perf_test_frame(&t, &scene, 1.0f / 60.0f, &out);
        if (out.scene_start) {
            assert(out.scene == PERF_TEST_RADIO_TOWER[starts].scene && out.hold == PERF_TEST_RADIO_TOWER[starts].hold);
            current = out.scene;
            held_at = current == PERF_SCENE_RT_FIRE ? -1 : frame + 600;
            starts++;
        }
        assert(!out.place && !out.kill_boss && !out.skip_boss && !out.hold_finish);
        if (!out.done) assert(out.scene == current || t.phase == PERF_PHASE_ENTER);
        if (t.phase == PERF_PHASE_MEASURE) assert(scene.held);
        rt_shots += out.shot[0] != 0;
        if (out.line) {
            timeouts += strstr(out.line, "timeout") != NULL;
            scene_lines += strstr(out.line, "timeout") == NULL;
            char zone[32], variant[16];
            if (sscanf(out.line, "T\t%31s\t%15s", zone, variant) == 2 && !strcmp(zone, "carrier")) {
                strcat(variants_seen, variant);
                strcat(variants_seen, " ");
            }
        }
        done = out.done;
    }
    assert(!strcmp(variants_seen, "base no_bloom no_fx no_level no_far quarter no_flame no_smoke flame75 ") &&
           rt_shots == 3 * 8);
    assert(done && starts == PERF_TEST_RADIO_TOWER_ZONES - 1 && timeouts == 1 && scene_lines == 3 * 9);
    /* Arena stages: places, then the boss trigger twice: an intro part held from the frame it shows (the build freezes
       the intro while boss_hold is set), then the live fight after its intro; last the kill room (no placement). */
    const struct { const PerfTestZone *zones; int count; unsigned variants; int variant_count; } arenas[2] = {
        {PERF_TEST_OIL, PERF_TEST_OIL_ZONES, PERF_VARIANTS_ARENA, 8},
        {PERF_TEST_POWER_PLANT, PERF_TEST_POWER_PLANT_ZONES, PERF_VARIANTS_POWER_PLANT, 6}};
    for (int stage = 0; stage < 2; stage++) {
        const int variant_count = arenas[stage].variant_count;
        perf_test_start(&t, arenas[stage].zones, arenas[stage].count, arenas[stage].variants);
        assert(perf_test_variant_count(&t) == variant_count);
        assert(arenas[stage].zones[arenas[stage].count - 1].kind == PERF_TEST_FINISH);
        int arena_places = 0, arena_lines = 0, trigger_at = -1, boss_zone = -1, kill_at = -1, fire_frames = 0;
        done = 0;
        for (int frame = 0; frame < 60 * 900 && !done; frame++) {
            const PerfTestZone *z = t.zone < arenas[stage].count ? &arenas[stage].zones[t.zone] : NULL;
            PerfTestFrame g = {.frame_ms = 16.7f};
            /* the intro shows 2 s after the trigger, the card at 8 s, the fight at 20 s; the kill room 1 s after the kill */
            const int since = trigger_at >= 0 ? frame - trigger_at : -1;
            g.held = z && z->kind == PERF_TEST_BOSS &&
                     (z->scene == PERF_BOSS_INTRO ? since >= 120 : z->scene == PERF_BOSS_CARD ? since >= 480 : 0);
            g.fight = since >= 1200 && kill_at < 0;
            g.finish = kill_at >= 0 && frame - kill_at >= 60;
            perf_test_frame(&t, &g, 1.0f / 60.0f, &out);
            if (out.place) {
                assert(out.y == arenas[stage].zones[arena_places].y);
                if (arenas[stage].zones[arena_places].kind == PERF_TEST_BOSS) trigger_at = frame, boss_zone = arena_places;
                arena_places++;
            }
            if (t.phase == PERF_PHASE_MEASURE && boss_zone >= 0 && t.zone == boss_zone) {
                const int part = arenas[stage].zones[boss_zone].scene;
                assert(part ? g.held && out.boss_hold == part : g.fight && out.boss_hold == PERF_BOSS_FIGHT);
            }
            const int finishing = !out.done && arenas[stage].zones[t.zone].kind == PERF_TEST_FINISH;
            assert(!out.fire || (!out.done && arenas[stage].zones[t.zone].kind == PERF_TEST_PLACE &&
                                 arenas[stage].zones[t.zone].scene == PERF_PLACE_FIRE));
            fire_frames += out.fire;
            assert((!out.kill_boss || finishing) && out.hold_finish == finishing &&
                   (!out.skip_boss || !arenas[stage].zones[t.zone].scene));
            if (out.kill_boss && kill_at < 0) kill_at = frame;
            if (out.line) {
                assert(!strstr(out.line, "timeout"));
                arena_lines++;
            }
            done = out.done;
        }
        assert(done && arena_places == arenas[stage].count - 1 && arena_lines == arenas[stage].count * variant_count);
        assert((fire_frames > 0) == (arenas[stage].zones == PERF_TEST_POWER_PLANT));
    }
    const char *const bloom_zones[] = {"generator_70700", "fire_70700"};
    const char *const bloom_variants[] = {"base", "target_only", "full_bloom", "simple_bloom"};
    const int bloom_variants_count = sizeof(bloom_variants) / sizeof(*bloom_variants);
    const int bloom_cases = PERF_TEST_POWER_PLANT_BLOOM_ZONES * bloom_variants_count;
    perf_test_start(&t, PERF_TEST_POWER_PLANT_BLOOM, PERF_TEST_POWER_PLANT_BLOOM_ZONES, PERF_VARIANTS_POWER_PLANT_BLOOM);
    t.report_intervals = 1;
    int bloom_places = 0, bloom_rows = 0, bloom_shots = 0;
    done = 0;
    for (int frame = 0; frame < 60 * 60 && !done; frame++) {
        const PerfTestFrame f = {.frame_ms = 16.7f, .interval_us = 16667};
        perf_test_frame(&t, &f, 1.0f / 60.0f, &out);
        if (out.place) {
            assert(out.y == 70709 && out.z == 384 && out.fire == (bloom_places == 1));
            bloom_places++;
        }
        if (out.shot[0]) {
            assert(bloom_shots < bloom_cases);
            char expected[48];
            snprintf(expected, sizeof(expected), "%s_%s", bloom_zones[bloom_shots / bloom_variants_count],
                     bloom_variants[bloom_shots % bloom_variants_count]);
            assert(!strcmp(out.shot, expected));
            bloom_shots++;
        }
        if (out.line) {
            assert(bloom_rows < bloom_cases);
            const char *zone = bloom_zones[bloom_rows / bloom_variants_count];
            char expected[48], interval[64];
            snprintf(expected, sizeof(expected), "T\t%s\t%s\t", zone, bloom_variants[bloom_rows % bloom_variants_count]);
            snprintf(interval, sizeof(interval), "\nL\t%s\t240\t16.667\t16.667\t16.667\t0.0\n", zone);
            assert(!strncmp(out.line, expected, strlen(expected)) && strstr(out.line, interval));
            bloom_rows++;
        }
        done = out.done;
    }
    assert(done && bloom_places == PERF_TEST_POWER_PLANT_BLOOM_ZONES &&
           bloom_rows == bloom_cases && bloom_shots == bloom_cases);
    perf_test_start(&t, PERF_TEST_FACTORY, PERF_TEST_FACTORY_ZONES, PERF_VARIANTS_FACTORY);
    const int factory_runs[] = {PERF_VAR_BASE, PERF_VAR_BASE, PERF_VAR_NO_BLOOM, PERF_VAR_TARGET_ONLY,
                                PERF_VAR_SIMPLE_BLOOM, PERF_VAR_NO_COMBAT_FX, PERF_VAR_BASE, PERF_VAR_NO_UI};
    const int factory_run_count = sizeof(factory_runs) / sizeof(*factory_runs);
    int runs = 0, summaries = 0, replay_frame = 0;
    done = 0;
    for (int i = 0; i < factory_run_count * 800 && !done; i++) {
        const int card = out.scene == PERF_SCENE_FACTORY_CARD;
        const int on_screen = replay_frame >= 20 && replay_frame < 348;
        const float ms = card && !on_screen ? 100.0f : replay_frame % 4 == 0 ? 24.0f : 16.0f;
        replay_frame++;
        perf_test_frame(&t, &(PerfTestFrame){.held = !card || on_screen, .frame_ms = ms}, ms / 1000, &out);
        assert(!out.place && !out.kill_boss);
        if (card) assert(!out.shot[0]);
        if (out.line) {
            char zone[32], variant[32];
            unsigned samples;
            assert(sscanf(out.line, "T\t%31s\t%31s\t%u", zone, variant, &samples) == 3);
            assert(summaries < runs && !strcmp(zone, card ? "bs12_card" : summaries ? "bs12_bloom" : "bs12_visual"));
            assert(!strcmp(variant, perf_test_variant_name(factory_runs[summaries++])));
            assert(samples == (card ? 328u : 480u) && strstr(out.line, "\t16.00\t24.00\t25.00\n"));
            if (card) assert(replay_frame == 349);
        }
        if (out.scene_start) {
            assert(runs < factory_run_count && out.variant == factory_runs[runs]);
            assert(out.scene == (runs >= 6 ? PERF_SCENE_FACTORY_CARD :
                                 runs ? PERF_SCENE_FACTORY_BENCH : PERF_SCENE_FACTORY_VISUAL));
            runs++;
            replay_frame = 0;
        }
        done = out.done;
    }
    assert(done && runs == factory_run_count && summaries == factory_run_count);

    perf_test_start(&t, PERF_TEST_FACTORY_BG, 1, PERF_VARIANTS_FACTORY_BG);
    const int bg_runs[] = {PERF_VAR_BASE, PERF_VAR_FACTORY_FAST, PERF_VAR_FACTORY_FAST_EXHAUST,
                           PERF_VAR_FACTORY_FAST_NO_PROPS, PERF_VAR_FACTORY_FAST_REPEAT};
    const char *bg_names[] = {"base", "fast", "fast_thin_exhaust", "fast_no_props", "fast_thin_repeat"};
    const int bg_count = sizeof(bg_runs) / sizeof(bg_runs[0]);
    runs = summaries = done = 0;
    for (int i = 0; i < 800 * bg_count && !done; i++) {
        const unsigned draws = (unsigned)runs, tris = draws * 100, poses = draws + 1;
        const unsigned simple_draws = runs == 2 || runs == 3 || runs == 5 ? 2 : 0;
        perf_test_frame(&t, &(PerfTestFrame){.held = 1, .frame_ms = 17, .bg_draws = draws,
                                            .bg_tris = tris, .bg_poses = poses,
                                            .bg_simple_draws = simple_draws}, .017f, &out);
        if (out.line) {
            assert(summaries < runs);
            const char *b = strstr(out.line, "\nB\t");
            unsigned samples, total_draws, total_tris, total_poses, total_simple;
            char variant[32];
            assert(!strncmp(out.line, "T\tbs12_background\t", sizeof("T\tbs12_background\t") - 1));
            assert(b && sscanf(b + 1, "B\t%31s\t%u\t%u\t%u\t%u\t%u",
                               variant, &samples, &total_draws, &total_tris, &total_poses, &total_simple) == 6);
            assert(!strcmp(variant, bg_names[summaries++]));
            assert(samples == 480 && total_draws == draws * 480 && total_tris == tris * 480 &&
                   total_poses == poses * 480 && total_simple == simple_draws * 480);
        }
        if (out.scene_start) {
            assert(runs < bg_count && out.variant == bg_runs[runs++] && out.scene == PERF_SCENE_FACTORY_BG);
        }
        done = out.done;
    }
    assert(done && runs == bg_count && summaries == bg_count);
    printf("perf test: %d zones, %d measurements, %.0f s measured\n", PERF_TEST_CITY_ZONES, lines, measured);
    return 0;
}
