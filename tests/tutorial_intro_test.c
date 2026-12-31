/* The shared stage start (src/stage_start.h) and the City's demo after it (src/tutorial_intro.h) against the timings in
   the stage maps' Kismet. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tutorial_intro.h"

static int near(float a, float b, float eps) { return fabsf(a - b) <= eps; }

int main(void) {
    const float dt = 1.0f / 60.0f;
    StageStart st;
    stage_start_init(&st, NULL, NULL, NULL, 1);
    TutorialIntro s;
    tutorial_intro_init(&s, NULL, NULL, NULL, 1);
    Player p;
    memset(&p, 0, sizeof(p));
    p.y = 3456.0f;
    assert(stage_start_fade(&st) == 1.0f && stage_start_beck_hidden(&st));
    float t = 0, core_start = -1, core_end = -1, appear = -1, demo = -1, page0 = -1, done = -1;
    int actions[16], action_count = 0, last_action = -2, facings[4], facing_count = 0, last_facing = 1;
    int camera_checked = 0, core_checked = 0, returned = 0;
    for (int frame = 0; frame < 60 * 40; frame++) {
        stage_start_update(&st, NULL, &p, 0.0f, dt);
        tutorial_intro_update(&s, &st, NULL, &p, dt);
        t += dt;
        PlayerInput in = {0};
        in.jump_pressed = 1;
        stage_start_input(&st, &in);
        tutorial_intro_input(&s, &in);
        if (intro_locks_input(&st, &s)) assert(!in.jump_pressed);
        if (in.move > 0.0f) p.y += 500.0f * dt;  /* MoveSpeedWalk */
        if (st.events & STAGE_START_EV_CORE_START) core_start = t;
        if (st.events & STAGE_START_EV_CORE_END) core_end = t;
        if (st.events & STAGE_START_EV_BECK_APPEAR) appear = t;
        if (s.demo_t >= 0.0f && demo < 0.0f) demo = t;
        if (s.msg.page == 0 && page0 < 0.0f) page0 = t;
        if (s.finished && done < 0.0f) done = t;
        if (s.npc.action != last_action) actions[action_count++] = last_action = s.npc.action;
        if (s.npc.facing != last_facing) facings[facing_count++] = last_facing = s.npc.facing;
        if (t > 0.5f && t < 0.52f) assert(stage_start_fade(&st) > 0.0f && stage_start_fade(&st) < 1.0f);
        if (t > 1.01f) assert(stage_start_fade(&st) == 0.0f);
        if (!core_checked && t >= 1.5f) {
            float c[3];
            assert(stage_start_core(&st, c));
            assert(near(c[0], -372.1f, 20.0f) && near(c[1], 3456.0f - 320.2f, 20.0f) && near(c[2], 64.0f + 576.0f, 20.0f));
            core_checked = 1;
        }
        if (!camera_checked && s.demo_t >= 2.6f && !s.finished) {
            Camera c = {{-2100.0f, 3500.0f, 390.0f}, 0.0f, -0.05f, 0, 0, 0, 0, 0};
            tutorial_intro_camera(&s, 0.0f, &c);
            assert(near(c.pos[0], -1171.11f * INTRO_FOV_SCALE, 0.5f) && near(c.pos[1], 3776.0f, 0.5f));
            assert(near(c.pos[2], 144.0f, 0.5f) && c.pitch == 0.0f);
            camera_checked = 1;
        }
        if (done >= 0.0f && t > done + INTRO_CAMERA_RETURN + 0.05f) {
            Camera c = {{-2100.0f, 3500.0f, 390.0f}, 0.0f, -0.05f, 0, 0, 0, 0, 0};
            tutorial_intro_camera(&s, 0.0f, &c);
            assert(c.pos[0] == -2100.0f && c.pitch == -0.05f);
            returned = 1;
            break;
        }
    }
    printf("core %.3f..%.3f appear %.3f demo %.3f MS0000 %.3f done %.3f Beck y %.1f\n", core_start, core_end, appear, demo,
           page0, done, p.y);
    assert(near(core_start, STAGE_START_FADE_TIME, dt) &&
           near(core_end, STAGE_START_FADE_TIME + STAGE_START_CORE_TIME, dt));
    assert(appear == core_end);
    /* effectStart tick 128 ('EffectStart PlayerStart') after the movie opened with the Core. */
    assert(near(demo, STAGE_START_FADE_TIME + 128.0f / 60.0f, dt * 1.5f));
    assert(near(page0, demo + INTRO_DEMO_DELAY + INTRO_DOLLY_TIME, dt * 1.5f));
    assert(p.y >= INTRO_NOTE59_Y - 4.0f && p.y < INTRO_NOTE59_Y + 12.0f);
    /* DemoActionTbl in order: Stay, Reversal, OpStTarkToStart, Think, OpStTark, Stay, Reversal. */
    assert(action_count == 7);
    for (int k = 0; k < 7; k++) assert(actions[k] == k);
    assert(facing_count == 2 && facings[0] == -1 && facings[1] == 1);
    assert(core_checked && camera_checked && returned && !intro_locks_input(&st, &s));

    /* Any other stage: the same opening, control at 'EffectStart PlayerStart'. */
    StageStart other;
    stage_start_init(&other, NULL, NULL, NULL, 1);
    TutorialIntro none;
    tutorial_intro_init(&none, NULL, NULL, NULL, 0);
    float unlocked = -1.0f;
    for (int frame = 1; frame <= 60 * 5 && unlocked < 0.0f; frame++) {
        stage_start_update(&other, NULL, &p, 0.0f, dt);
        tutorial_intro_update(&none, &other, NULL, &p, dt);
        if (!intro_locks_input(&other, &none)) unlocked = (float)frame * dt;
    }
    assert(near(unlocked, STAGE_START_FADE_TIME + 128.0f / 60.0f, dt * 1.5f));
    assert(!none.npc.flag && none.npc.facing == 1 && none.npc.state == NPC_STAY);
    puts("tutorial intro timeline passed");
    return 0;
}
