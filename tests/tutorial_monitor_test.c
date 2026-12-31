/* The big-monitor cutscene (src/tutorial_monitor.h) against Map10_Tutorial_Persistent00's Main_Sequence and
   MN9ChangeMaterialParamActor_Gm12. Optional argument: audio.bin, to print the timeline with the real voice lengths. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tutorial_monitor.h"

static int near(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static Player player_at(float y, float z) {
    Player p;
    memset(&p, 0, sizeof(p));
    p.y = y;
    p.z = z;
    return p;
}

int main(int argc, char **argv) {
    const float dt = 1.0f / 60.0f;
    static AudioBank bank;
    char error[256];
    const int has_bank = argc > 1 && audio_load(&bank, argv[1], error, sizeof(error)) == 0;
    TutorialMonitor s;
    tutorial_monitor_init(&s, has_bank ? &bank : NULL);
    assert(s.mat.change_num == 0 && s.mat.zoom == 1.0f && s.mat.panner == 0.1f);

    /* Trigger_1: nothing outside the cylinder or while the intro holds Beck. */
    Player away = player_at(11900.0f, 384.0f), p = player_at(12000.0f, 384.0f);
    tutorial_monitor_update(&s, NULL, &away, 1, dt);
    tutorial_monitor_update(&s, NULL, &p, 0, dt);
    assert(!s.started);

    float t = 0, change_at[6] = {-1, -1, -1, -1, -1, -1}, done = -1;
    int changes[8], change_count = 0, last_change = s.mat.change_num, bs06[8], bs06_count = 0, last_bs06 = 0;
    int checked_blend = 0, checked_arrival = 0, checked_pull = 0, flashes = 0;
    float prev_flash = 0;
    for (int frame = 0; frame < 60 * 120 && done < 0.0f; frame++) {
        tutorial_monitor_update(&s, NULL, &p, 1, dt);
        t += dt;
        assert(s.started && (s.active || s.finished));
        PlayerInput in = {0};
        in.move = 1.0f;
        tutorial_monitor_input(&s, &in);
        if (s.active) assert(in.move == 0.0f);
        if (s.mat.change_num != last_change) {
            changes[change_count++] = last_change = s.mat.change_num;
            if (last_change >= 0 && last_change < 6) change_at[last_change] = t;
            if (has_bank) printf("%6.2f s  ChangeNum %d  page %d\n", t, last_change, s.msg.page);
        }
        if (s.bs06_state != last_bs06) bs06[bs06_count++] = last_bs06 = s.bs06_state;
        if (s.mat.flash_value[0] > prev_flash) flashes++;
        prev_flash = s.mat.flash_value[0];
        Camera cam = {{-2100.0f, 12150.0f, 774.0f}, 0.0f, PLAY_CAMERA_PITCH, 0, 1, 0, 0, 0};
        const float sx = tutorial_monitor_camera(&s, &cam);
        if (t < MONITOR_DELAY - dt) assert(sx == VIEW_SX && cam.pos[0] == -2100.0f);
        if (!checked_blend && s.cam_t >= MONITOR_BLEND * 0.5f) {
            /* EaseInOut: half way there at half the blend time. */
            float actor[3];
            monitor_camera_actor(&s, actor);
            assert(near(cam.pos[0], (-2100.0f + actor[0]) * 0.5f, 60.0f));
            checked_blend = 1;
        }
        if (!checked_arrival && s.msg.page == 0) {
            /* InterpData_0 end relative to its first key: CameraActor_2 + (5100.4, 0, 421.1); FOV 45. */
            assert(near(t, MONITOR_DELAY + MONITOR_INTERP3, 2 * dt));
            assert(near(cam.pos[0], 2841.4f, 1.0f) && near(cam.pos[2], 1285.1f, 1.0f) && near(cam.pitch, 0.0f, 1e-6f));
            assert(near(sx, MONITOR_FOV_SX, 1e-4f));
            assert(s.mat.zoom_flag && s.mat.flash_flag[0] && s.mat.flash_flag[1]);
            checked_arrival = 1;
        }
        if (!checked_pull && s.return_t >= 0.0f) {
            /* InterpData_1 end: back by (5248, 0, 288). */
            float actor[3];
            monitor_camera_actor(&s, actor);
            assert(near(actor[0], 2841.4f - 5248.0f, 1.0f) && near(actor[2], 1285.1f - 288.0f, 1.0f));
            assert(s.msg.page == MONITOR_PAGES - 1);
            checked_pull = 1;
        }
        if (s.finished && done < 0.0f) done = t;
    }
    assert(checked_blend && checked_arrival && checked_pull && done > 0.0f);
    const int want_changes[5] = {1, 2, 3, 4, 5};
    assert(change_count == 5 && !memcmp(changes, want_changes, sizeof(want_changes)));
    assert(near(change_at[4] - change_at[3], MONITOR_NOISE_DELAY, 2 * dt));
    const int want_bs06[3] = {2, 3, 4};
    assert(bs06_count == 3 && !memcmp(bs06, want_bs06, sizeof(want_bs06)) && s.camera_state == 1);
    assert(flashes > 0 && s.mat.flash_value[0] == 0.0f && !s.mat.flash_flag[0]);
    assert(s.mat.panner > 0.1f && s.mat.zoom > 1.0f);
    /* MS0006 outlives the camera return; control and HUD are back. */
    assert(!tutorial_monitor_locks_input(&s) && s.msg.page == MONITOR_PAGES - 1 && !s.capture);
    if (has_bank) printf("%6.2f s  control returns\n", done);
    for (int frame = 0; frame < 60 * 20; frame++) tutorial_monitor_update(&s, NULL, &p, 1, dt);
    assert(s.msg.page < 0);
    /* Once only. */
    tutorial_monitor_update(&s, NULL, &p, 1, dt);
    assert(!s.active);

    /* Skip: not before the camera moves; then fade out 0.3 s, Monitor 5, fade in 1 s, control back, no MS0006. */
    tutorial_monitor_init(&s, has_bank ? &bank : NULL);
    tutorial_monitor_update(&s, NULL, &p, 1, dt);
    assert(s.active && !tutorial_monitor_can_skip(&s));
    for (int frame = 0; frame < 60 * 5; frame++) tutorial_monitor_update(&s, NULL, &p, 1, dt);
    assert(tutorial_monitor_can_skip(&s) && s.msg.page >= 0);
    tutorial_monitor_skip(&s, NULL);
    assert(s.msg.page < 0 && tutorial_monitor_fade(&s) == 0.0f);
    float st = 0;
    while (s.active) {
        tutorial_monitor_update(&s, NULL, &p, 1, dt);
        st += dt;
        Camera cam = {{-2100.0f, 12150.0f, 774.0f}, 0.0f, PLAY_CAMERA_PITCH, 0, 1, 0, 0, 0};
        tutorial_monitor_camera(&s, &cam);
        if (st < MONITOR_SKIP_FADE_OUT - dt) assert(s.mat.change_num == 0 && cam.pos[0] > 0.0f);
        if (st > MONITOR_SKIP_FADE_OUT + dt && s.active) assert(s.mat.change_num == 5 && cam.pos[0] == -2100.0f);
        assert(st < 5.0f);
    }
    assert(near(st, MONITOR_SKIP_FADE_OUT + MONITOR_SKIP_FADE_IN, 2 * dt) && s.msg.page < 0 && s.skipped);

    /* Monitor material: the zoom stops just short of 1.6 after 25 s; the flash list loops. */
    MonitorMaterial m;
    monitor_material_init(&m, 0);
    m.zoom_flag = 1;
    for (int frame = 0; frame < 60 * 30; frame++) monitor_material_update(&m, NULL, -1, dt);
    assert(!m.zoom_flag && m.zoom > 1.59f && m.zoom < 1.6f);
    MonitorParams mp;
    monitor_params(&m, &mp);
    assert(mp.news && mp.image == 1 && near(mp.uv[0], 1.0f / m.zoom, 1e-5f) && mp.select[0] == 1.0f);
    m.change_num = 2;
    m.panner = 0.17f;
    monitor_params(&m, &mp);
    assert(mp.news && mp.image == 5 && mp.uv[0] == 0.83f && near(mp.uv[2], 0.17f, 1e-6f) && mp.select[2] == 1.0f);
    m.change_num = 4;
    monitor_params(&m, &mp);
    assert(!mp.news && mp.image == MONITOR_FEED && mp.flash[2] == 0.0f);
    m.change_num = 3;
    for (int k = 0; k < 3; k++) {
        m.time = (k + 0.5f) / 9.0f;
        monitor_params(&m, &mp);
        assert(mp.image == 6 && mp.uv[0] == (k == 0 ? 1.0f : k == 1 ? -1.0f : 1.5f) && mp.flash[2] <= 0.2f);
    }
    if (has_bank) audio_free(&bank);
    puts("tutorial_monitor: ok");
    return 0;
}
