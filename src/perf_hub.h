#ifndef MN9_PERF_HUB_H
#define MN9_PERF_HUB_H

#include "perf_test.h"
#include "post_tutorial.h"

typedef struct {
    StageProgress progress;
    unsigned options, characters;
    int character, zone, variant, tick, direction;
    float time;
} PerfHub;

static inline void perf_hub_start(PerfHub *hub, PerfTest *test, PostTutorial *post) {
    *hub = (PerfHub){.progress = post->progress, .options = post->select.options, .characters = post->characters,
                     .character = post->character, .zone = -1, .variant = -1};
    perf_test_start(test, PERF_TEST_HUB_ZONES, PERF_TEST_HUB_ZONE_COUNT, PERF_VARIANTS_HUB);
}

static inline void perf_hub_restore(const PerfHub *hub, PostTutorial *post) {
    post->progress = hub->progress;
    post->select.options = hub->options;
    post->characters = hub->characters;
    post->character = hub->character;
    post_select(post);
    post->select.options = hub->options;
    stage_select_progress(&post->select, &post->progress);
}

/* Use normal menu updates for motion, not frozen screenshots or synthetic card transforms. */
static inline int perf_hub_update(PerfHub *hub, const PerfTest *test, PostTutorial *post, float dt, int live_audio) {
    const int scene = test->zones[test->zone].scene;
    if (hub->zone != test->zone || hub->variant != test->variant) {
        hub->zone = test->zone;
        hub->variant = test->variant;
        hub->time = 0;
        hub->tick = 0;
        hub->direction = 1;
        post->progress = (StageProgress){.cleared = 0xfffu, .recorded = 0xfffu, .beck_cleared = 0xfffu};
        for (int stage = 0; stage < SELECT_CARD_COUNT; stage++) {
            post->progress.score[stage] = 123456u + (unsigned)stage * 1000;
            post->progress.rank[stage] = 10;
        }
        post_select(post);
        post->select.options = STAGE_OPT_ALL;
        stage_select_progress(&post->select, &post->progress);
        post->characters = (1u << PLAYER_BECK) | (1u << PLAYER_CALL);
        post->character = PLAYER_BECK;
        post->time = post->lab.time = post->lab.map_time = 0;
        message_stop(&post->lab.message);
        post_talk_stop(post);
        audio_stop_sfx(&post->mixer);
        audio_stop_sfx(&post->lab.mixer);
        const int page = scene == PERF_HUB_CALL || scene == PERF_HUB_PAN ? POST_OPTIONS :
                         scene == PERF_HUB_WHITE ? POST_EX : POST_MAP;
        post->hub = scene >= PERF_HUB_CARDS && scene != PERF_HUB_PAN ? POST_STAGES : page;
        post->lab.hub_view = page == POST_OPTIONS ? 1 : page == POST_EX ? 2 : 0;
        post->lab.hub_position = post->lab.hub_from = (float)(page - POST_MAP);
        post->lab.hub_elapsed = .4f;
        post->lab.select_zoom = post->hub == POST_STAGES ? 1 : 0;
        post->select.stage = scene == PERF_HUB_SCROLL ? 0 : 5;
    }
    hub->time += fmaxf(0, dt);
    const float interval = scene == PERF_HUB_RAPID ? .08f : scene == PERF_HUB_SCROLL ? .25f : .6f;
    const int tick = (int)(hub->time / interval);
    int move = 0, confirm = 0, cancel = 0;
    if (tick > hub->tick) {
        hub->tick = tick;
        if (scene == PERF_HUB_PAN) {
            if (post->hub == POST_EX) hub->direction = -1;
            else if (post->hub == POST_OPTIONS) hub->direction = 1;
            post->talk_rng = 0;
            post_turn(post, hub->direction);
        } else if (scene == PERF_HUB_SCROLL) {
            const int position = stage_select_position(&post->select);
            if (position == post->select.count - 1) hub->direction = -1;
            else if (position == 0) hub->direction = 1;
            move = hub->direction;
        } else if (scene == PERF_HUB_RAPID) {
            move = tick & 1 ? 1 : -1;
        } else if (scene == PERF_HUB_ACTIONS) {
            confirm = post->select.mode == SELECT_BROWSE;
            cancel = !confirm;
        }
    }
    post->hold_x = 0;
    return post_update(post, move, confirm, cancel, 0, dt, live_audio);
}

#endif
