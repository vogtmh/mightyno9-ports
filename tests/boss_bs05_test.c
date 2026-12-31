/* Battalion (src/boss_bs05.h): action sets, weakening by buster hits, absorbing, defeat; with bs05.bin: every clip the
   port plays exists and the skinned pose keeps the bind pose's size (catches wrong bone conjugation). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "boss_bs02.h"
#include "boss_bs05.h"
#include "boss_bs07.h"
#include "highway.h"
#include "enemy_fx.h"
#include "arena_boss.h"
#include "boss_rush_stage.h"
#include "stage_package.h"

static void boss_projectile(void) {
    static Enemies enemies;
    static EffectWorld world;
    static EnemyFx effects;
    fx_world_init(&world, NULL);
    for (int index = 0; index < ENEMY_MAX_BULLETS; index++) effects.bullets[index] = -1;
    assert(enemies_fire(&enemies, 0, 120, 1400, 0, 2, 0, 0, 0) >= 0);
    assert(enemies.events[0].enemy == -1);
    enemy_fx_update(&effects, &world, NULL, &enemies);
    for (int kind = BULLET_FX_BS05_MISSILE; kind < BULLET_FX_COUNT; kind++) {
        enemies.bullets[0].fx_kind = kind;
        enemy_fx_update(&effects, &world, NULL, &enemies);
    }
    enemies.bullets[0].active = 0;
    assert(enemies_fire(&enemies, 0, 120, 1400, 0, 2, 0, 0, 0) == 0);
    assert(enemies.bullets[0].fx_kind == BULLET_FX_NORMAL);
    Player player = {.y = 95566};
    assert(!bs05_can_enter(&player));
    player.y = BS05_ARENA_Y0 + 34;
    assert(bs05_can_enter(&player));
    BossBs05 boss = {.state = BS05_INTRO, .intro_t = 0};
    const char *clip;
    float time, model[12];
    int loop;
    assert(bs05_pose(&boss, &clip, &time, &loop, model));
    assert(!strcmp(clip, "BS05_Appearance1") && !loop && !bs05_showing_encounter(&boss));
    boss.intro_t = 1;
    assert(bs05_pose(&boss, &clip, &time, &loop, model));
    assert(!strcmp(clip, "BS05_Appearance2") && !loop && bs05_showing_encounter(&boss));
    boss.intro_t = 1.4f;
    assert(bs05_pose(&boss, &clip, &time, &loop, model));
    assert(!strcmp(clip, "BS05_Appearance3") && !loop);
}

static const float flat[][4] = {{90000, 0, 99000, 0}};

static void fixture(Player *p, Level *lv, float y) {
    *lv = (Level){0};
    lv->segments = flat;
    lv->segment_count = 1;
    lv->spawn_count = 1;
    lv->spawns[0][1] = y;
    lv->spawns[0][2] = 64;
    player_init(p, lv, NULL, 0);
    p->respawn_pending = 0;
}

static void countershade_depth_immunity(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    BossBs05 boss = {.y = 96300, .d8.alpha = 1, .d8.alpha_target = 1};
    int health = BS08_HEALTH;
    const Shot hit = {.active = 1, .swept = 1, .dir = 1, .previous_y = 96200, .pos = {0, 96400, 80}};

    for (int state = BS08_BIT_HERALD; state <= BS08_ATTACK_RETURN; state++) {
        boss.state = state;
        boss.d8.attack_type = 4;
        boss.action = 5;
        boss.state_t = 0;
        boss.shots = 1;
        boss.d8.shot_wait = 0.1f;
        boss.weaken = boss.d8.chain = 39;
        p.shots[0] = hit;
        bs08_update(&boss, &p, &enemies, NULL, &health, 1.0f / 60);
        assert(boss.state == state && boss.weaken == 39 && boss.d8.chain == 39);
    }

    boss.state = BS08_BIT_HERALD;
    boss.action = 1;
    p.shots[0] = hit;
    bs08_update(&boss, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(boss.state == BS08_BIT_HERALD && boss.weaken > 39);
    boss.d8.attack_type = 2;
    boss.state = BS08_DRAW_LINE;
    p.shots[0] = hit;
    bs08_update(&boss, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(boss.state == BS08_STAY_SIT);
    player_free(&p);
}

static void countershade_relay_vulnerability(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    BossBs05 boss = {.state = BS08_FIRE_BIT, .state_t = BS08_BIT_FIRE_TIME + BS08_FIRE_BIT_WAIT,
                     .y = 96300, .d8 = {.attack_type = 3, .alpha = 1, .alpha_target = 1}};
    int health = BS08_HEALTH;
    const float dt = 1.0f / 60;
    bs08_update(&boss, &p, &enemies, NULL, &health, dt);
    assert(boss.state == BS08_ATTACK_HERALD && bs08_hittable(&boss));
    p.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .previous_y = 96200, .pos = {0, 96400, 80}};
    bs08_update(&boss, &p, &enemies, NULL, &health, dt);
    assert(boss.weaken > 0);
    player_free(&p);
}

static void countershade_sticky_rockets(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    BossBs05 shade = {.state = BS08_ATTACK_HERALD, .y = 96300,
                      .d8 = {.attack_type = 3, .alpha = 1, .alpha_target = 1}};
    int health = BS08_HEALTH;
    const float dt = 1.0f / 60;
    const Shot fresh = {.active = 1, .kind = SHOT_STICKY, .swept = 1, .dir = 1,
                        .previous_y = 96200, .previous_z = 80, .pos = {0, 96400, 80}};
    p.shots[0] = fresh;
    p.shots[1] = (Shot){.active = 1, .kind = SHOT_STICKY, .stuck = -1, .pos = {0, 96450, 80}};
    bs08_update(&shade, &p, &enemies, NULL, &health, dt);
    assert(p.shots[0].stuck == -PLAYER_TARGET_BOSS - 2 && !p.shots[0].sticky_cloaked);
    p.z += 300;
    bs08_stealth(&shade, 1);
    p.shots[2] = fresh;
    bs08_update(&shade, &p, &enemies, NULL, &health, dt);
    assert(p.shots[2].stuck == 0 && p.shots[0].sticky_cloaked && p.shots[0].pos[2] == 80);
    shade.z += 300;
    bs08_update(&shade, &p, &enemies, NULL, &health, dt);
    assert(p.shots[0].sticky_cloaked && p.shots[0].pos[2] == 380);
    assert(p.shots[1].stuck == -1 && !p.shots[1].sticky_cloaked && p.shots[1].pos[2] == 80);
    bs08_stealth(&shade, 0);
    bs08_update(&shade, &p, &enemies, NULL, &health, dt);
    assert(p.shots[0].stuck == -PLAYER_TARGET_BOSS - 2 && !p.shots[0].sticky_cloaked && p.shots[0].pos[2] == 380);
    player_free(&p);
}

static void countershade_dynatron_reveal(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    BossBs05 boss = {.state = BS08_BIT_HERALD, .action = 1, .y = 96300,
                     .d8 = {.attack_type = 3, .alpha = 1, .alpha_target = 1}};
    int health = BS08_HEALTH;
    const Shot bit = {.active = 1, .kind = SHOT_BIT, .stuck = -PLAYER_TARGET_BOSS - 2};
    p.shots[0] = bit;
    bs08_stealth(&boss, 1);
    const float half_delay = BS08_STEALTH_DELAY * 0.5f;
    bs08_update(&boss, &p, &enemies, NULL, &health, half_delay);
    assert(boss.d8.alpha_target == 0 && boss.d8.fade.delay > 0);
    bs08_update(&boss, &p, &enemies, NULL, &health, half_delay);
    assert(boss.d8.alpha_target == 1 && boss.d8.alpha > 0 && boss.weaken == 0); /* no pulse needed */

    for (int powered = 0; powered < 2; powered++) {
        p.shots[0] = bit;
        p.shots[0].powered = powered;
        p.shots[0].retarget = 1;
        bs08_shots(&boss, &p);
        assert(boss.weaken == powered + 1); /* both 4 and 6 round down to 1 after the 0.3 rate */
    }

    boss.d8.alpha_target = 0;
    boss.d8.alpha = 0;
    p.shots[0] = bit;
    p.shots[0].offset[0] = PLAYER_DYNA_RANGE;
    bs08_shots(&boss, &p);
    assert(boss.d8.alpha_target == 0);
    p.shots[0] = bit;
    p.shots[0].tick = PLAYER_DYNA_ACTIVE_TIME;
    bs08_shots(&boss, &p);
    assert(boss.d8.alpha_target == 0);
    p.shots[0] = bit;
    p.shots[0].stuck = 0;
    p.shots[0].swept = 1;
    p.shots[0].previous_y = 96200;
    p.shots[0].pos[1] = 96400;
    p.shots[0].pos[2] = p.shots[0].previous_z = 80;
    bs08_shots(&boss, &p);
    assert(boss.d8.alpha_target == 0 && p.shots[0].stuck == 0);
    boss.d8.attack_type = 4;
    boss.action = 5;
    boss.state = BS08_ATTACK;
    p.shots[0] = bit;
    p.shots[0].retarget = 1;
    bs08_shots(&boss, &p);
    assert(boss.d8.alpha_target == 0 && boss.weaken == 2);
    player_free(&p);
}

static void countershade_attack_return_stealth(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    const float dt = 1.0f / 60;
    BossBs05 boss = {.state = BS08_AFTER_ATTACK, .state_t = BS08_AFTER_ATTACK_TIME - dt,
                     .y = 97400, .d8 = {.base = {0, 97000, 127}, .now_point = 6, .target_point = 6,
                                        .alpha = 1, .alpha_target = 1, .attack_clip_done = 1}};
    int health = BS08_HEALTH;
    bs08_update(&boss, &p, &enemies, NULL, &health, dt);
    assert(boss.state == BS08_ATTACK_RETURN && boss.d8.alpha_target == 0 && !bs08_hittable(&boss));

    int crossed_hub = 0, reappeared = 0;
    for (int frame = 0; frame < 360; frame++) {
        bs08_update(&boss, &p, &enemies, NULL, &health, dt);
        if (boss.d8.alpha_target > 0) {
            assert(boss.state == BS08_BIT_HERALD && boss.d8.now_point == boss.d8.target_point);
            reappeared = 1;
            break;
        }
        assert(!bs08_hittable(&boss));
        if (boss.d8.now_point == 7 || boss.d8.now_point == 8) {
            crossed_hub = 1;
            assert(boss.d8.alpha == 0);
        }
    }
    assert(crossed_hub && reappeared);
    player_free(&p);
}

static void countershade_pose_yaw_at(const BossBs05 *b, const char *name, float time, int loop, float yaw) {
    const char *clip;
    float clip_t, model[12];
    int looping;
    assert(bs08_state_pose(b, &clip, &clip_t, &looping, model));
    assert(!strcmp(clip, name) && fabsf(clip_t - time) < 1e-6f && looping == loop);
    assert(fabsf(model[0] - cosf(yaw)) < 1e-6f && fabsf(model[1] - sinf(yaw)) < 1e-6f);
}

static void countershade_pose_at(const BossBs05 *b, const char *name, float time, int loop) {
    countershade_pose_yaw_at(b, name, time, loop, b->facing * 1.57079633f);
}

static void countershade_defeat_scene(void) {
    const Player p = {.y = 84200, .z = 1632};
    const float d2r = 3.14159265f / 180;
    TutorialBoss scene = {0};
    BossBs05 shade = {.state = BS05_DEAD, .facing = 1, .arena = {0, 1632}, .d8 = {.x = 30, .alpha = 1}};
    Camera cam = {0};
    StageDialogueRun dialogue = {0};
    arena_boss_finish(STAGE_CAPITOL, &scene, &shade, NULL, &p, NULL, 1, NULL, NULL);
    assert(scene.defeat_delay == BOSS_DEFEAT_FADE && scene.get_weapon == PLAYER_WEAPON_COUNTERSHADE);
    scene.step = BOSS_DEFEAT;
    scene.step_t = scene.defeat_delay + .25f;
    arena_boss_finish_update(STAGE_CAPITOL, &scene, &shade, NULL, &dialogue);
    assert(shade.bat.end_scene && shade.facing == -1 && shade.d8.x == 0);
    countershade_pose_yaw_at(&shade, "Bs08_DamageStandBack", .25f, 0, -3.14159265f);
    scene.step_t = scene.defeat_delay + BS08_DEFEAT_REPAIR_TIME + .25f;
    arena_boss_finish_update(STAGE_CAPITOL, &scene, &shade, NULL, &dialogue);
    countershade_pose_yaw_at(&shade, "Bs08_CollapseStart", .25f, 0, -3.14159265f);
    scene.step_t = scene.defeat_delay + BOSS_SCENE_MESSAGE;
    arena_boss_finish_update(STAGE_CAPITOL, &scene, &shade, NULL, &dialogue);
    countershade_pose_yaw_at(&shade, "Bs08_CollapseStay", .25f, 1, -3.14159265f);
    assert(fabsf(tutorial_boss_camera(&scene, &cam) - 1 / tanf(22.5f * d2r)) < 1e-5f);
    assert(fabsf(cam.pos[0] + 829.561f) < .001f && cam.pos[1] == 85008 && cam.pos[2] == 1824);
    assert(fabsf(cam.roll - 300 * 6.283185307f / 65536) < 1e-6f);

    scene.step = BOSS_GET_WEAPON;
    scene.step_t = 0;
    tutorial_boss_camera(&scene, &cam);
    assert(fabsf(cam.pos[0] + 2339.10156f) < .001f && fabsf(cam.yaw - 1.0546875f * d2r) < 1e-6f);
    scene.step_t = 4.52088022f;
    assert(fabsf(tutorial_boss_camera(&scene, &cam) - 1 / tanf(20 * d2r)) < 1e-5f);
    assert(fabsf(cam.pos[0] + 751.239f) < .02f && fabsf(cam.pos[1] - 84190.958f) < .02f &&
           fabsf(cam.pos[2] - 1793.690f) < .02f);
    scene.step = BOSS_GET_OUT;
    assert(fabsf(tutorial_boss_camera(&scene, &cam) - 1 / tanf(22.5f * d2r)) < 1e-5f);
}

/* Every arena's weapon-get camera against its cooked CameraActor and move track, for both characters. */
static void weapon_get_cameras(void) {
    static const struct { int weapon; float start[3], end[3], yaw, beck_y, beck_z; } scenes[] = {
        {PLAYER_WEAPON_BATTALION, {-2284, 96535, 261}, {-754.015f, 96074.602f, 168.681f}, -.527f, BAT_BECK_Y, 0},
        {PLAYER_WEAPON_CRYO, {-2443.57f, 55750.898f, -2985.81f}, {-753.655f, 55269.035f, -3205.985f}, -.352f, 55273.961f, -3392},
        {PLAYER_WEAPON_DYNA, {-2169.48f, 87802.594f, 6154.989f}, {-782.002f, 87374.797f, 5975.667f}, -1.055f, 87366.922f, 5824},
        {PLAYER_WEAPON_MIC, {-2242.87f, 43919.945f, 1089.49f}, {-759.619f, 43499.144f, 735.636f}, -1.055f, 43502.223f, 576},
        {PLAYER_WEAPON_AVIATOR, {-2668, 3675, 68272}, {-910.896f, 3648.528f, 68122.758f}, -.527f, BS06_RETURN_BECK_Y, BS06_RETURN_BECK_Z},
        {PLAYER_WEAPON_PYRO, {-2242.87f, 79247.945f, 1089.49f}, {-759.197f, 78850.180f, 927.636f}, -1.055f, 78847.328f, 768},
    };
    const float d2r = 3.14159265f / 180, narrow = 1 / tanf(20 * d2r), wide = 1 / tanf(22.5f * d2r);
    for (size_t i = 0; i < sizeof(scenes) / sizeof(scenes[0]); i++) {
        for (int ray = 0; ray < 2; ray++) {
            TutorialBoss scene = {.step = BOSS_GET_WEAPON, .get_weapon = scenes[i].weapon, .ray = ray};
            const Camera game = {.pos = {-1100, scenes[i].beck_y + 40, scenes[i].beck_z + 200}};
            const int blends = scenes[i].weapon == PLAYER_WEAPON_CRYO;  /* BlendTime .2, the others cut */
            Camera cam = game;
            const float first = tutorial_boss_camera(&scene, &cam);
            assert(fabsf(first - (blends ? VIEW_SX : wide)) < 1e-4f);
            for (int c = 0; c < 3; c++) assert(fabsf(cam.pos[c] - (blends ? game.pos[c] : scenes[i].start[c])) < .02f);
            for (int frame = 12; frame <= 600; frame++) {
                scene.step_t = (float)frame / 60;
                cam = game;
                View view;
                const float scale = tutorial_boss_camera(&scene, &cam);
                camera_view_fov(&cam, &view, scale);
                const float center[3] = {0, scenes[i].beck_y, scenes[i].beck_z + 64};
                assert(view_visible(&view, &cam, center, 34));
            }
            scene.step_t = 3.5f;
            assert(fabsf(tutorial_boss_camera(&scene, &cam) - wide) < 1e-4f);
            for (int c = 0; c < 3; c++) assert(fabsf(cam.pos[c] - scenes[i].end[c]) < .02f);
            assert(fabsf(cam.yaw / d2r - scenes[i].yaw) < .001f);
            scene.step_t = 4.52088022f;  /* Beck's form change; Ray's is at 8.24 */
            assert(fabsf(tutorial_boss_camera(&scene, &cam) - (ray ? wide : narrow)) < 1e-3f);
            scene.step_t = 8.24f;
            assert(fabsf(tutorial_boss_camera(&scene, &cam) - (ray ? narrow : wide)) < 1e-3f);
        }
    }
}

static void countershade_jump_patterns(void) {
    static const struct {
        int from, to, target;
        float rise, descend_sample, total, y_half_rise, z_half_rise, apex, z_descend_sample, z_at_total;
    } jumps[] = {
        {1, 7, 2, .12f, .28f, .4f, -485.075f, 430, 445, 348.75f, 150.234375f},
        {7, 8, 2, .25f, .375f, .5f, -36.25f, 195, 240, 195, 60},
        {5, 7, 1, .15f, .225f, .3f, -351.875f, 106.25f, 160, 135, 60},
        {8, 6, 6, .15f, .225f, .3f, 338.125f, 135, 160, 106.25f, -55},
        {7, 1, 1, .35f, .4f, .5f, -437.475f, 351.25f, 445, 430, 310},
    };
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    for (unsigned i = 0; i < sizeof(jumps) / sizeof(jumps[0]); i++) {
        const int from = jumps[i].from, to = jumps[i].to, target = jumps[i].target;
        const int visible = i != 3;
        BossBs05 b = {.state = BS08_STAY_SIT, .facing = 1,
                      .d8 = {.base = {12, 97000, 72}, .now_point = from, .next_point = to,
                             .target_point = target, .alpha = visible, .alpha_target = visible}};
        int health = BS08_HEALTH;
        float start[3], end[3];
        bs08_point(&b, from, start);
        bs08_point(&b, to, end);
        if (i == 4) {  /* Launch after displacement: use the actual origin but keep the destination-based apex. */
            start[1] += 20;
            start[2] += 10;
        }
        b.d8.x = start[0], b.y = start[1], b.z = start[2];
        bs08_update(&b, &p, &enemies, NULL, &health, .099f);
        assert(b.state == BS08_STAY_SIT);
        bs08_update(&b, &p, &enemies, NULL, &health, .002f);
        assert(b.state == BS08_JUMP_HERALD && b.facing == 1);  /* No automatic turn toward the destination. */
        const char *herald = from == 5 ? "Bs08_JumpHideHerald" : "Bs08_JumpSitHerald";
        countershade_pose_at(&b, herald, 0, 0);
        bs08_update(&b, &p, &enemies, NULL, &health, .149f);
        assert(b.state == BS08_JUMP_HERALD && b.y == start[1] && b.z == start[2]);
        bs08_update(&b, &p, &enemies, NULL, &health, .002f);
        assert(b.state == BS08_JUMP_UP && !!(b.d8.sounds & 1) == visible);
        countershade_pose_at(&b, "Bs08_JumpStart", 0, 0);

        const float half_rise = jumps[i].rise * .5f;
        bs08_update(&b, &p, &enemies, NULL, &health, half_rise);
        assert(b.state == BS08_JUMP_UP && b.d8.x == end[0]);
        assert(fabsf(b.y - (97000 + jumps[i].y_half_rise)) < .02f && fabsf(b.z - jumps[i].z_half_rise) < .001f);
        if (i == 4) countershade_pose_at(&b, "Bs08_JumpUp", half_rise - 8.0f / 60, 1);
        /* Cross the apex between ticks: clamp Z there, but do not reset the flight clock or clamp Y to apex time. */
        bs08_update(&b, &p, &enemies, NULL, &health, half_rise + .005f);
        assert(b.state == BS08_JUMP_DOWN && b.z == jumps[i].apex);
        const float u = (jumps[i].rise + .005f) / jumps[i].total;
        assert(fabsf(b.y - (start[1] + (end[1] - start[1]) * u * (2 - u))) < .02f);
        countershade_pose_at(&b, "Bs08_JumpTop", 0, 0);

        bs08_update(&b, &p, &enemies, NULL, &health, jumps[i].descend_sample - b.d8.jump_t);
        assert(b.state == BS08_JUMP_DOWN && fabsf(b.z - jumps[i].z_descend_sample) < .001f);
        bs08_update(&b, &p, &enemies, NULL, &health, jumps[i].total - b.d8.jump_t);
        assert(b.state == BS08_JUMP_DOWN && b.y == end[1] && fabsf(b.z - jumps[i].z_at_total) < .001f);
        countershade_pose_at(&b, "Bs08_JumpDown", jumps[i].total - jumps[i].rise - .005f - 8.0f / 60, 1);
        bs08_update(&b, &p, &enemies, NULL, &health, .001f);
        assert(b.state == BS08_LANDING && b.z == end[2]);
        assert(b.d8.now_point == from && b.d8.next_point == to && !(b.d8.sounds & 256));
    }
    player_free(&p);
}

static void countershade_landing_routes(void) {
    static const struct {
        int from, to, target, facing, next, exit_facing, visible;
        const char *clip;
    } landings[] = {
        {5, 7, 2, 1, 8, 1, 1, "Bs08_JumpLandingNormal"},
        {6, 8, 1, -1, 7, -1, 0, "Bs08_JumpLandingNormal"},
        {1, 7, 5, 1, 5, -1, 1, "Bs08_JumpLandingReversal"},
        {2, 8, 6, -1, 6, 1, 1, "Bs08_JumpLandingReversal"},
        {7, 1, 1, -1, 7, 1, 0, "Bs08_JumpLandingReversal"},
        {8, 4, 4, -1, 7, 1, 1, "Bs08_JumpLandingReversal"},
        {7, 5, 5, -1, 7, 1, 1, "Bs08_JumpLandingHideReversal"},
        {8, 6, 6, 1, 7, -1, 0, "Bs08_JumpLandingHideReversal"},
    };
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    for (unsigned i = 0; i < sizeof(landings) / sizeof(landings[0]); i++) {
        const int from = landings[i].from, to = landings[i].to, target = landings[i].target;
        const int facing = landings[i].facing, visible = landings[i].visible;
        const int reversal = i >= 2, short_landing = i == 2 || i == 3;
        BossBs05 b = {.facing = facing, .d8 = {.base = {0, 97000, 72}, .now_point = from, .next_point = to,
                      .target_point = target, .alpha = visible, .alpha_target = visible}};
        int health = BS08_HEALTH;
        float end[3];
        bs08_point(&b, to, end);
        b.y = end[1], b.z = end[2] + 1;
        bs08_begin_landing(&b);
        assert(b.facing == (reversal ? -facing : facing));
        countershade_pose_at(&b, landings[i].clip, 0, 0);
        if (!short_landing) {
            bs08_update(&b, &p, &enemies, NULL, &health, .232f);
            assert(b.state == BS08_LANDING && b.d8.now_point == from && b.d8.next_point == to);
            assert(!(b.d8.sounds & 256));
            countershade_pose_at(&b, landings[i].clip, .232f, 0);
        }
        bs08_update(&b, &p, &enemies, NULL, &health, .002f);
        assert(b.d8.now_point == to && b.d8.next_point == landings[i].next);
        assert(b.z == end[2] && b.facing == landings[i].exit_facing && !!(b.d8.sounds & 256) == visible);
        if (to == target) {
            assert(b.state == BS08_BIT_HERALD && b.action == 1 && b.d8.alpha_target == 1);
        } else {
            assert(b.state == BS08_STAY_SIT && b.d8.alpha_target == visible);
            bs08_update(&b, &p, &enemies, NULL, &health, .1f);
            assert(b.state == BS08_JUMP_HERALD && b.d8.next_point == landings[i].next);
        }
    }
    assert(bs08_next_hop(7, 2) == 8 && bs08_next_hop(8, 1) == 7);
    assert(bs08_next_hop(7, 1) == 1 && bs08_next_hop(8, 2) == 2);

    BossBs05 interrupted = {.state = BS08_LANDING, .weaken = BS08_WEAKEN,
                            .d8 = {.now_point = 5, .next_point = 7, .target_point = 2, .alpha_target = 1}};
    int health = BS08_HEALTH;
    bs08_update(&interrupted, &p, &enemies, NULL, &health, .01f);
    assert(interrupted.state == BS05_WEAK && interrupted.d8.now_point == 7 && interrupted.d8.next_point == 8);
    player_free(&p);
}

static void countershade_confusion(void) {
    const float dt = 1.0f / 60;
    for (int scenario = 0; scenario < 4; scenario++) {
        Player p;
        Level lv;
        fixture(&p, &lv, 96000);
        if (scenario == 3) player_give_acxel(&p, ACXEL_ARMOR, 5);
        const int mad = scenario != 0;
        BossBs05 boss = {.y = 95750, .z = p.z + 64 - BS08_HALF - 30, .facing = 1,
                         .d8 = {.attack_type = scenario >= 2 ? 3 : scenario, .bit = scenario >= 2}};
        for (int k = 0; k < BS08_BITS; k++) {
            boss.d8.bits[k].pos[1] = 95840 + 30 * k;
            boss.d8.bits[k].pos[2] = p.z + 64;
        }
        assert(bs08_fire(&boss, &p) == 0);
        Bs08Shell *s = &boss.d8.shells[0];
        assert(s->kind == (mad ? BS08_SHELL_MAD : BS08_SHELL_NORMAL));
        for (int frame = 0; frame < 16 && s->kind; frame++) bs08_step_shells(&boss, &p, dt);
        if (scenario >= 2) assert(s->reflections == 4);
        assert(p.health == PLAYER_MAX_HEALTH - (scenario == 3 ? 1 : mad ? 2 : 4));
        assert(p.confused == (mad && scenario != 3 ? 10 : 0));
        if (scenario == 1) {
            p.hurt_time = p.vy = p.vz = p.z = 0;
            p.grounded = 1;
            player_update(&p, &lv, NULL, &(PlayerInput){.move = 1, .jump_pressed = 1, .jump_held = 1}, dt);
            assert(p.vy < 0 && p.grounded && p.shots[0].active);
            player_update(&p, &lv, NULL, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, dt);
            assert(!p.grounded && p.vz > 0);
            for (int frame = 0; frame < 599; frame++) player_update(&p, &lv, NULL, &(PlayerInput){0}, dt);
            player_update(&p, &lv, NULL, &(PlayerInput){.move = 1}, dt);
            assert(p.confused == 0 && p.vy > 0);
        }
        player_free(&p);
    }
}

static void countershade_bit_layout(void) {
    const float left[][BS08_BITS][3] = {
        {{0,-388,70}, {0,-98,200}, {0,212,10}, {0,362,250}},
        {{0,-392,500}, {0,-2,80}, {0,288,250}, {0,478,80}},
        {{0,-248,340}, {0,-50,20}, {0,272,100}, {0,292,450}},
        {{0,-458,280}, {0,-458,360}, {0,-458,440}, {-1580,0,220}},
    };
    BossBs05 boss = {.state = BS08_FIRE_BIT, .facing = 1, .d8.base = {21, 97000, 100}};
    Bs08Data *d = &boss.d8;
    for (int row = 0; row < 8; row++) {
        d->now_point = row < 6 ? row + 1 : row - 5;
        d->attack_type = row < 6 ? 2 : 4;
        bs08_fire_bit(&boss);
        const Bs08Bit *a = &d->bits[BS08_ASSAULT];
        const float quarter = a->duration[0] * .5f;
        bs08_move_bits(d, quarter);
        assert(fabsf(a->pos[0] - (a->path[0][0] - 200)) < .001f);
        float arrive = a->duration[0] + a->duration[1] + a->duration[2];
        bs08_move_bits(d, arrive - quarter + BS08_BIT_LAST_WAIT * .5f);
        assert(!a->settled && a->pos[0] == a->path[3][0]);
        assert(d->bit_depth ? a->alpha == .2f : a->alpha == 1);
        bs08_move_bits(d, 1);
        for (int bit = 0; bit < BS08_BITS; bit++) {
            const float *expected = left[row / 2][bit];
            assert(d->bits[bit].settled);
            for (int axis = 0; axis < 3; axis++)
                assert(d->bits[bit].pos[axis] == d->base[axis] + expected[axis] * (axis == 1 && row % 2 ? -1 : 1));
        }
    }
}

static void countershade_relay(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, 97000);
    BossBs05 boss = {.state = BS08_DRAW_LINE, .facing = 1, .y = 96440, .z = 420,
                     .d8 = {.base = {0, 97000, 100}, .now_point = 1, .attack_type = 2, .alpha = 1, .alpha_target = 1}};
    Bs08Data *d = &boss.d8;
    bs08_fire_bit(&boss);
    bs08_move_bits(d, 2);
    bs08_start_warning(&boss);
    const float origin[3] = {d->warning.pos[0], d->warning.pos[1], d->warning.pos[2]};
    bs08_step_warning(&boss, &p, .06f);
    assert(!d->assault_aim && !memcmp(origin, d->warning.pos, sizeof(origin)));
    bs08_step_warning(&boss, &p, .06f);
    assert(!d->assault_aim && d->warning.pos[2] < origin[2]);
    bs08_step_warning(&boss, &p, 1);
    assert(d->warning.points == 5 && d->warning.stopped && d->assault_aim);
    assert(p.health == PLAYER_MAX_HEALTH);
    float seg[BS08_BITS][2][3];
    assert(bs08_warning_lines(&d->warning, seg) == 4);
    for (int k = 0; k < BS08_BITS; k++) {
        assert(d->bits[k].reaction > 0);
        assert(fabsf(seg[k][1][1] - d->bits[k].pos[1]) <= 8);
        assert(fabsf(seg[k][1][2] - d->bits[k].pos[2]) <= 8);
    }
    assert(d->aim_to[1] == p.y);
    bs08_stop_warning(d);
    assert(bs08_warning_lines(&d->warning, seg) == 0 && d->assault_aim);
    assert(bs08_fire(&boss, &p) == 0);
    Bs08Shell *s = &d->shells[0];
    assert(s->pos[2] == origin[2] && s->speed == 2500 && s->next_bit == 0);
    bs08_step_shells(&boss, &p, .24f);
    assert(s->kind && s->reflections > 0 && s->reflections < 4 && s->dir[0] == 0);
    p.y = 97600;
    bs08_projectiles(&boss, &p, .32f);
    assert(s->kind && s->reflections == 4 && s->next_bit == -1 && s->dir[1] > 0);
    assert(d->aim_to[1] == p.y && d->impact_count == 4);
    for (int k = 0; k < 4; k++) assert(d->impacts[k].kind == (k == 3 ? BS08_IMPACT_ASSAULT : BS08_IMPACT_CHAIN));
    p.y = 97000;
    bs08_projectiles(&boss, &p, .01f);
    assert(d->aim_to[1] == p.y && s->dir[1] > 0);  /* live line, but no homing after the hit */
    bs08_kill_attack(&boss);
    assert(!d->assault_aim && !d->bit && s->kind);
    player_free(&p);
}

static void countershade_depth_projectile(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, 97000);
    BossBs05 boss = {.state = BS08_DRAW_LINE, .facing = 1, .y = 96440, .z = 413,
                     .d8 = {.base = {0, 97000, 100}, .now_point = 1, .attack_type = 4, .alpha = 1}};
    Bs08Data *d = &boss.d8;
    bs08_fire_bit(&boss);
    bs08_move_bits(d, 1.2f);
    bs08_start_warning(&boss);
    bs08_step_warning(&boss, &p, 1);
    assert(d->warning.points == 2 && d->assault_aim && d->aim_from[0] == -1580);
    for (int k = 0; k < BS08_ASSAULT; k++) assert(d->bits[k].reaction == 0);
    const int health = p.health;
    assert(bs08_fire(&boss, &p) == 0);
    Bs08Shell *s = &d->shells[0];
    assert(s->next_bit == BS08_ASSAULT && s->dir[0] < -.8f && s->speed == 2500);
    bs08_projectiles(&boss, &p, .70f);
    assert(s->kind && s->reflections == 4 && s->dir[0] > .8f && s->pos[0] < -1300 && p.health == health);
    bs08_projectiles(&boss, &p, .7f);  /* sweep across the entire gameplay slice, not just endpoint overlap */
    assert(!s->kind && p.health == health - 4 && p.confused == 0);
    assert(d->impacts[0].kind == BS08_IMPACT_ASSAULT && d->impacts[1].kind == BS08_IMPACT_HIT);
    assert(fabsf(d->impacts[1].pos[0]) <= BS08_PLANE_HALF + BS08_SHELL_RADIUS + .01f);

    /* Both the target and a real world wall overlap in Y/Z but are not hit by an off-plane leg. */
    p.invincible = 0;
    boss.level = &lv;
    *s = (Bs08Shell){.pos = {-200, 96930, p.z + 64}, .dir = {0, 1, 0}, .kind = BS08_SHELL_NORMAL,
                     .next_bit = -1, .life = 1, .speed = 2500};
    bs08_step_shells(&boss, &p, .08f);
    assert(s->kind && p.health == health - 4);
    s->pos[2] = 50;
    s->dir[1] = 0;
    s->dir[2] = -1;
    bs08_step_shells(&boss, &p, .05f);
    assert(s->kind && s->pos[2] < 0);
    s->pos[0] = 0;
    s->pos[2] = 50;
    bs08_step_shells(&boss, &p, .05f);
    assert(!s->kind && fabsf(s->pos[2]) < .02f);
    player_free(&p);
}

static void countershade_attack_timing(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 97000);
    p.hidden = 1;
    const float steps[] = {.005f, .017f};
    for (int run = 0; run < 2; run++) for (int type = 0; type <= 4; type++) {
        const float dt = steps[run];
        BossBs05 boss = {.state = BS08_BIT_HERALD, .action = 1, .facing = 1, .y = 96440, .z = 400,
                         .d8 = {.base = {0, 97000, 100}, .now_point = 1, .attack_type = type,
                                .alpha = 1, .alpha_target = 1}};
        Bs08Data *d = &boss.d8;
        int health = BS08_HEALTH, shots = 0, arm = 0, cutoff = 0;
        float time = 0, launched = 0, draw = 0, fire_gate = 0, first = 0, last = 0, offset = 0;
        for (int i = 0; i < 2000 && boss.state != BS08_AFTER_ATTACK; i++) {
            d->sounds = 0;
            time += dt;
            bs08_update(&boss, &p, &enemies, NULL, &health, dt);
            if (d->sounds & 32) launched = time;
            if (d->sounds & 8) arm++;
            if (d->sounds & 64) {
                assert(d->bits[3].settled && arm == 1);
                draw = time;
            }
            if (d->sounds & 128) {
                assert(!d->warning.active && d->assault_aim && boss.state == BS08_DRAW_LINE && shots == 0);
                assert(time - draw >= 1.9f - 1e-4f && time - draw < 1.9f + dt + 1e-4f);
                cutoff++;
            }
            if (!fire_gate && boss.state == BS08_ATTACK) fire_gate = time;
            if (d->sounds & 16) {
                const int mad = type == 1 || type == 3;
                int spawned = 0;
                for (int s = 0; s < BS08_SHELLS; s++) {
                    const Bs08Shell *shell = &d->shells[s];
                    if (!shell->kind || shell->life != 5) continue;
                    assert(shell->kind == (mad ? BS08_SHELL_MAD : BS08_SHELL_NORMAL));
                    assert(shell->speed == (mad ? 1800 : 2500));
                    assert(shell->depth == (type == 4));
                    assert(shell->next_bit == (type == 4 ? BS08_ASSAULT : type >= 2 ? 0 : -1));
                    spawned++;
                }
                assert(spawned == 1);
                if (!shots) {
                    first = time;
                    assert(fabsf(first - fire_gate - dt) < 1e-5f);
                } else offset += type != 4 ? .30f : shots % 5 == 0 ? .60f : .20f;
                assert(time - first >= offset - 1e-4f && time - first < offset + dt + 1e-4f);
                last = time;
                shots++;
            }
        }
        if (type >= 2) {
            assert(fabsf(launched - (BS08_PRE_ATTACK + BS08_BIT_HERALD_TIME)) < 2 * dt + .001f);
            assert(fabsf(draw - (launched + BS08_BIT_FIRE_TIME + BS08_FIRE_BIT_WAIT + BS08_ARM_WAIT + BS08_HERALD)) <
                   2 * dt + .001f);
            assert(fabsf(fire_gate - draw - 2.0f) < dt + .001f && cutoff == 1);
        } else {
            assert(!draw && !cutoff && !launched && arm == 1);
            assert(fabsf(fire_gate - (.4f + .45f)) < 2 * dt + .001f);
        }
        assert(boss.state == BS08_AFTER_ATTACK && time == last && boss.state_t == 0 && d->shot_pose_t == 0);
        assert(shots == (type == 4 ? 15 : type % 2 ? 1 : 5));
        assert(d->alpha_target == 1);  /* Cloak starts at attack return, not after launching the relay. */
    }
    player_free(&p);
}

static void countershade_attack_end_clips(void) {
    static const struct { int point, type; const char *fire, *hold, *retract; } variants[] = {
        {5, 0, "Bs08_ShotStandAttack", "Bs08_ShotStandStay", "Bs08_ShotStandReturn"},
        {6, 3, "Bs08_ShotSitTopAttack", "Bs08_ShotSitTopStay", "Bs08_ShotSitTopReturn"},
        {2, 1, "Bs08_ShotSitSideAttack", "Bs08_ShotSitSideStay", "Bs08_ShotSitSideReturn"},
        {1, 2, "Bs08_ShotSitUnderAttack", "Bs08_ShotSitUnderStay", "Bs08_ShotSitUnderReturn"},
        {4, 0, "Bs08_ShotSitUnderAttack", "Bs08_ShotSitUnderStay", "Bs08_ShotSitUnderReturn"},
        {3, 2, "Bs08_ShotSitSideAttack", "Bs08_ShotSitSideStay", "Bs08_ShotSitSideReturn"},
        {1, 4, "Bs08_DepthShotAttack", "Bs08_DepthShotReturnStart", "Bs08_DepthShotReturn"},
    };
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 97000);
    p.hidden = 1;
    const float dt = 1.0f / 60;
    for (unsigned i = 0; i < sizeof(variants) / sizeof(*variants); i++) {
        const int point = variants[i].point, type = variants[i].type, depth = type == 4;
        BossBs05 b = {.d8 = {.base = {0, 97000, 127}, .now_point = point, .target_point = point,
                            .attack_type = type, .alpha = 1, .alpha_target = 1}};
        Bs08Data *d = &b.d8;
        int health = BS08_HEALTH;
        bs08_set_location_and_face(&b);
        if (type >= 2) bs08_fire_bit(&b);
        bs08_begin_attack(&b);
        b.shots = depth ? 14 : type % 2 ? 0 : 4;
        bs08_update(&b, &p, &enemies, NULL, &health, dt);
        assert(b.state == BS08_AFTER_ATTACK && (d->sounds & 16));
        const float aim = depth ? (180 - 20 * b.facing) * (3.14159265f / 180) : b.facing > 0 ? 0 : 3.14159265f;
        countershade_pose_yaw_at(&b, variants[i].fire, 0, 0, aim);
        for (int frame = 1; frame < 48; frame++) {
            bs08_update(&b, &p, &enemies, NULL, &health, dt);
            assert(b.state == BS08_AFTER_ATTACK && d->alpha_target == 1);
            countershade_pose_yaw_at(&b, variants[i].fire, frame * dt, 0, aim);
        }
        const int hold_frames = depth ? 39 : 42;
        for (int frame = 0; frame < hold_frames; frame++) {
            bs08_update(&b, &p, &enemies, NULL, &health, dt);
            assert(b.state == BS08_AFTER_ATTACK && d->alpha_target == 1);
            countershade_pose_yaw_at(&b, variants[i].hold, frame * dt, !depth, aim);
        }
        bs08_update(&b, &p, &enemies, NULL, &health, dt);
        assert(b.state == BS08_ATTACK_RETURN && d->alpha_target == 0 && !!d->bit == (type >= 2));
        d->chain = BS08_MAX_CHAIN;  /* StateAttackReturn doesn't run CheckCancelAttack. */
        const int clip_frames = depth ? 24 : 29;
        for (int frame = 0; frame < clip_frames + 12; frame++) {
            assert(b.state == BS08_ATTACK_RETURN && !!d->bit == (type >= 2) && bs08_depth_protected(&b) == depth);
            if (frame < clip_frames) countershade_pose_yaw_at(&b, variants[i].retract, frame * dt, 0, aim);
            else countershade_pose_yaw_at(&b, point >= 5 ? "Bs08_StaySitHide" : "Bs08_StaySit",
                                          (frame - clip_frames) * dt, 1, depth ? aim : b.facing * 1.57079633f);
            bs08_update(&b, &p, &enemies, NULL, &health, dt);
        }
        assert(b.state == BS08_STAY_SIT && b.state_t == 0 && !d->bit && !bs08_depth_protected(&b));
    }
    player_free(&p);
}

static void countershade_cancel(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 97000);
    p.hidden = 1;
    BossBs05 b = {.state = BS08_DRAW_LINE, .d8 = {.attack_type = 2, .now_point = 1,
                     .bit = 1, .warning.active = 1, .chain = 39}};
    int health = BS08_HEALTH;
    bs08_update(&b, &p, &enemies, NULL, &health, 0);
    assert(b.state == BS08_DRAW_LINE && b.d8.bit);
    b.d8.chain++;
    bs08_update(&b, &p, &enemies, NULL, &health, 0);
    assert(b.state == BS08_STAY_SIT && !b.d8.bit && !b.d8.warning.active);
    player_free(&p);
}

static Shot countershade_test_hit(const BossBs05 *b, int dir) {
    return (Shot){.active = 1, .swept = 1, .dir = dir, .previous_y = b->y - dir * 100,
                  .pos = {0, b->y + dir * 100, b->z + 70}};
}

static void countershade_recovery(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 97000);
    p.level = &lv;  /* Normally assigned by player_update before the boss tick. */
    MessagePage page = {.window = MSG_WINDOW_CAPTION, .name = "Shade", .text = "EX"};
    const StageDialogue dialogue = {.pages = &page, .message_count = 1,
                                    .messages = {{.id = 16, .count = 1, .kind = DIALOGUE_COMBAT}}};
    const float dt = 1.0f / 60;
    for (int elevated = 0; elevated < 2; elevated++) {
        StageDialogueRun run;
        stage_dialogue_reset(&run, &dialogue, NULL, NULL);
        const int point = elevated ? 1 : 6, facing = elevated ? 1 : -1;
        const float start_y = elevated ? 96440 : 97400, start_z = elevated ? 400 : 0;
        BossBs05 b = {.state = BS08_STAY_SIT, .y = start_y, .z = start_z, .facing = facing,
                     .arena = {96352, elevated ? -100 : 0, 97648, 1000}, .level = elevated ? &lv : NULL,
                     .d8 = {.base = {0, 97000, 127}, .now_point = point, .target_point = point,
                            .alpha = 1, .alpha_target = 1}};
        Bs08Data *d = &b.d8;
        int health = elevated ? 224 : 320;
        p.y = 97000;
        p.shots[0] = countershade_test_hit(&b, 1);
        bs08_update(&b, &p, &enemies, NULL, &health, 0);
        assert(d->hit_direction == 1 && b.weaken > 0 && b.state == BS08_STAY_SIT);
        b.weaken = BS08_WEAKEN - b.weaken;
        p.shots[0] = countershade_test_hit(&b, -1);
        bs08_update(&b, &p, &enemies, NULL, &health, 0);
        assert(b.state == BS05_WEAK && d->hit_direction == 1 && !b.ex_mode);

        p.y = b.y;
        p.z = b.z;
        p.vy = 300;  /* Front when facing left, back when facing right, independently of shot direction. */
        p.dashing = 1;
        bs08_fire_bit(&b);
        bs08_move_bits(d, 2);
        d->assault_aim = 1;
        assert(bs08_update(&b, &p, &enemies, NULL, &health, 0));
        assert(health == (elevated ? 160 : 256) && b.state == BS08_RESORPTION && !b.ex_mode && !d->shadow_count);
        bs08_ex_dialogue(&b, &run, &p, 1);
        assert(!stage_dialogue_busy(&run, 16));
        assert(!d->bit && !d->assault_aim && b.slow_delay > 0 && b.xel_life > 0);
        assert(b.y == start_y && b.z == start_z && b.facing == facing && b.vy == 0 && b.vz == 750);
        assert(!d->recovery_landed && d->recovery_direction == 1 && d->damage_back == elevated);
        assert(d->now_point == point && d->alpha_target == 1 && b.invincible == .1f && d->contact_grace == 1.5f);
        const char *damage = elevated ? "Bs08_DamageBack" : "Bs08_DamageFront";
        const char *retract = elevated ? "Bs08_DamageBackReturn" : "Bs08_DamageFrontReturn";
        countershade_pose_at(&b, damage, 0, 0);
        p.dashing = 0;
        const int exit_frame = elevated ? 46 : 35;
        for (int frame = 1; frame <= exit_frame; frame++) {
            if (frame == 1) p.shots[0] = countershade_test_hit(&b, -1);
            if (frame == 2) {
                assert(b.weaken == 0 && d->hit_direction == 1);
                p.shots[0] = (Shot){0};
            }
            if (frame == 8) {
                assert(bs08_hittable(&b) && d->contact_grace > 1);
                b.weaken = BS08_WEAKEN - 1;
                p.shots[0] = countershade_test_hit(&b, -1);
            }
            bs08_update(&b, &p, &enemies, NULL, &health, dt);
            assert(p.health == PLAYER_MAX_HEALTH);
            if (frame == 8) assert(b.weaken == BS08_WEAKEN && d->hit_direction == 1);
            if (frame < exit_frame) {
                assert(b.state == BS08_RESORPTION && !b.ex_mode && d->now_point == point);
                bs08_ex_dialogue(&b, &run, &p, 1);
                assert(!stage_dialogue_busy(&run, 16));
            }
            if (frame == 12) assert(fabsf(b.z - (start_z + 78)) < .001f);
            if (frame == 23) countershade_pose_at(&b, damage, 20.0f / 60, 0);
            if (frame == 24) countershade_pose_at(&b, retract, 0, 0);
            if (frame == 25 && !elevated) {
                assert(d->recovery_landed && b.z == 0 && b.vy == 0 && b.vz == 0);
                assert(fabsf(b.y - start_y - 16.84722f) < .02f);
            }
            if (frame == 35 && elevated) {
                assert(!d->recovery_landed);
                countershade_pose_at(&b, retract, 11.0f / 60, 0);
            }
        }
        assert(b.state == BS08_STAY_AFTER_DAMAGE && b.ex_mode == elevated && d->shadow_count == elevated);
        bs08_ex_dialogue(&b, &run, &(Player){.character = PLAYER_CALL}, 1);
        bs08_ex_dialogue(&b, &run, &(Player){.character = PLAYER_BECK, .dead_time = 1}, 1);
        bs08_ex_dialogue(&b, &run, &p, 0);
        assert(!stage_dialogue_busy(&run, 16));
        bs08_ex_dialogue(&b, &run, &p, 1);
        assert(stage_dialogue_busy(&run, 16) == elevated && !stage_dialogue_boss_busy(&run));
        if (elevated) {
            stage_dialogue_update(&run, NULL, &p, 1, 0);
            assert(stage_dialogue_message(&run) && !stage_dialogue_open(&run) && !stage_dialogue_boss_busy(&run));
            stage_dialogue_close(&run, NULL, 16);
            bs08_ex_dialogue(&b, &run, &p, 1);
            assert(!stage_dialogue_busy(&run, 16));
            bs08_intro_dialogue_begin(&run, NULL);
            bs08_ex_dialogue(&b, &run, &p, 1);
            assert(stage_dialogue_busy(&run, 16));
        }
        assert(d->now_point == point && d->next_point == (elevated ? 7 : 8) && d->alpha_target == 0);
        assert(d->jump_from_y == b.y && d->jump_from_z == b.z && b.z == 0);
        assert(fabsf(b.y - start_y - (elevated ? 44.55556f : 16.84722f)) < .02f);
        assert(!elevated || (d->attack_type == 4 && d->table_pos == 1 && d->table_no > 0));
        for (int frame = 0; frame < 18; frame++) {
            assert(b.state == BS08_STAY_AFTER_DAMAGE && b.weaken == BS08_WEAKEN);
            countershade_pose_at(&b, retract, 11.0f / 60, 0);
            bs08_update(&b, &p, &enemies, NULL, &health, dt);
        }
        assert(b.state == BS08_JUMP_HERALD);
        for (int frame = 0; frame < 9; frame++) bs08_update(&b, &p, &enemies, NULL, &health, dt);
        assert(b.state == BS08_JUMP_UP && b.y == d->jump_from_y && b.z == d->jump_from_z);
        p.y = 97000;
        bs08_stealth(&b, 0);
        b.state = BS08_STAY_SIT;
        p.shots[0] = countershade_test_hit(&b, 1);
        bs08_update(&b, &p, &enemies, NULL, &health, 0);
        assert(b.state == BS05_WEAK);  /* Another accepted hit can now trigger the retained buildup. */
    }
    BossBs05 lethal = {.state = BS05_WEAK, .facing = 1, .y = 97000, .weaken = 64, .d8.alpha_target = 1};
    int health = 64;
    p.y = lethal.y;
    p.z = 0;
    p.dashing = 1;
    assert(bs08_update(&lethal, &p, &enemies, NULL, &health, 0));
    assert(!health && lethal.state == BS05_DYING && lethal.vz == 0 && !lethal.ex_mode && !lethal.xel_life);
    player_free(&p);
}

static void countershade_contact_grace(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 97000);
    BossBs05 b = {.y = p.y, .facing = 1, .d8.alpha_target = 1};
    bs08_begin_resorption(&b, &p);
    assert(b.d8.recovery_direction == -1 && !b.d8.damage_back);
    /* Hold the visible body in place so the attack range cannot mask the grace period. */
    b.state = BS08_ATTACK_HERALD;
    b.d8.attack_type = 2;
    int health = BS08_HEALTH;
    for (int frame = 1; frame <= 89; frame++) {
        bs08_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
        assert(p.health == PLAYER_MAX_HEALTH);
    }
    assert(b.invincible == 0 && bs08_hittable(&b));
    bs08_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(p.health == PLAYER_MAX_HEALTH - 4);
    p.invincible = 0;
    b.invincible = 1;
    bs08_update(&b, &p, &enemies, NULL, &health, 0);
    assert(!bs08_hittable(&b) && p.health == PLAYER_MAX_HEALTH - 8);
    player_free(&p);
}

static void countershade_material_fades(void) {
    BossBs05 b = {.state = BS08_STAY_SIT, .y = 120, .z = 200, .plane_x = 20,
                  .d8 = {.x = 20, .alpha = 1, .alpha_target = 1}};
    Bs08Data *d = &b.d8;
    bs08_stealth(&b, 1);
    assert(!bs08_hittable(&b) && d->alpha == 1 && d->fade.delay == .15f);
    assert(d->burst_count == 1 && !d->bursts[0].fake && d->bursts[0].pos[2] == 272);
    b.y = 240;  /* The queued burst must stay where stealth was triggered. */
    assert(d->bursts[0].pos[0] == 20 && d->bursts[0].pos[1] == 120);
    bs08_fade_step(&d->fade, 0, .15f);
    assert(d->fade.remaining == 3 && d->fade.part[0] == 1 && d->fade.part[1] == 1 && d->fade.part[2] == 1);
    bs08_fade_step(&d->fade, 0, .10f);
    float opacity[4];
    bs08_opacity(d, opacity);
    assert(opacity[1] == 1 && opacity[2] == 1 && opacity[3] == .5f);
    bs08_fade_step(&d->fade, 0, .10f);
    assert(d->fade.remaining == 2 && d->fade.part[2] == 0 && d->fade.part[1] == 1);
    bs08_fade_step(&d->fade, 0, .05f);
    assert(d->fade.remaining == 1 && d->fade.part[1] == 0 && d->fade.part[0] == 1);
    bs08_fade_step(&d->fade, 0, .05f);
    d->alpha = bs08_fade_alpha(&d->fade);
    assert(!d->fade.remaining && d->alpha == 0);

    bs08_stealth(&b, 0);
    assert(bs08_hittable(&b) && d->fade.delay == .15f && d->alpha == 0);
    assert(d->burst_count == 2 && !d->bursts[1].fake && d->bursts[1].pos[1] == 240);
    bs08_fade_step(&d->fade, 1, .15f);
    assert(bs08_fade_alpha(&d->fade) == 0);
    bs08_fade_step(&d->fade, 1, .05f);
    assert(d->fade.part[0] == 1 && d->fade.part[1] == 0 && d->fade.part[2] == 0);
    bs08_fade_step(&d->fade, 1, .05f);
    assert(d->fade.part[1] == 1 && d->fade.part[2] == 0);
    bs08_fade_step(&d->fade, 1, .20f);
    assert(!d->fade.remaining && d->fade.part[2] == 1);
}

static void countershade_shadows(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    BossBs05 b = {.state = BS08_STAY_SIT, .rng = 42, .d8 = {.base = {0, 96000, 64}, .shadow_count = 2}};
    Bs08Data *d = &b.d8;
    d->now_point = 6;
    bs08_target(&b, &p);
    const int first = d->shadows[0].next_point, second = d->shadows[1].next_point;
    assert(first >= 1 && first <= 6 && second >= 1 && second <= 6);
    assert(first != second && first != d->target_point && second != d->target_point);
    assert(!d->shadows[0].visible && !d->shadows[1].visible && !d->burst_count);
    int health = BS08_HEALTH;
    b.state = BS08_LANDING;
    b.state_t = BS08_LANDING_TIME;
    d->next_point = 7;
    bs08_update(&b, &p, &enemies, NULL, &health, 0);
    assert(!d->shadows[0].visible && !d->burst_count);
    b.state = BS08_LANDING;
    b.state_t = BS08_LANDING_TIME;
    d->next_point = d->target_point;
    bs08_update(&b, &p, &enemies, NULL, &health, 0);
    assert(d->shadows[0].visible && d->shadows[1].visible && d->burst_count == 3);
    for (int k = 0; k < d->shadow_count; k++) {
        Bs08Shadow *s = &d->shadows[k];
        const Bs08Burst *burst = &d->bursts[1 + k];
        assert(s->point == (k ? second : first) && !s->next_point && s->fade.delay == .15f);
        assert(burst->fake && burst->pos[1] == s->pos[1] && burst->pos[2] == s->pos[2] + BS08_HALF);
    }

    Bs08Shadow *s = &d->shadows[0];
    p.y = s->pos[1];
    p.z = s->pos[2] + 8;
    p.plane_x = s->pos[0];
    bs08_shadow_step(s, &p, .15f);
    bs08_shadow_step(s, &p, .05f);
    assert(!s->touch && s->fade.part[1] == 0);
    bs08_shadow_step(s, &p, .05f);
    assert(s->touch && s->flit_t == 0 && s->flits == 3);
    bs08_shadow_step(s, &p, .10f);
    assert(bs08_shadow_flit(s) == .5f && s->touch);
    bs08_shadow_step(s, &p, .10f);
    assert(bs08_shadow_flit(s) == 1 && s->touch);
    bs08_shadow_step(s, &p, .04f);
    assert(fabsf(bs08_shadow_flit(s) - .8f) < 1e-6f && s->touch);
    bs08_shadow_step(s, &p, .04f);
    assert(!s->touch && s->flit_t < 0 && p.health == PLAYER_MAX_HEALTH);
    p.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .previous_y = s->pos[1] - 50,
                        .pos = {s->pos[0], s->pos[1] + 50, s->pos[2] + 72}};
    bs08_shots(&b, &p);
    assert(p.shots[0].active && !b.weaken && s->visible);
    p.hidden = 1;
    for (int flits = 2; flits >= 0; flits--) {
        bs08_shadow_step(s, &p, 1.0f / 60);
        assert(!s->touch && s->flit_t == 0 && s->flits == flits);
        bs08_shadow_step(s, &p, .28f);
        assert(s->flit_t < 0);
    }
    bs08_shadow_step(s, &p, 1.0f / 60);
    assert(s->flit_t < 0);

    bs08_shadows_motion(d, BS08_SHADOW_HERALD);
    bs08_shadow_step(s, &p, .449f);
    bs08_shadows_aim(&b);
    assert(s->pose == BS08_SHADOW_HERALD && !s->line_points);
    bs08_shadow_step(s, &p, .001f);
    assert(s->pose == BS08_SHADOW_DRAW && !s->line_points);
    bs08_shadows_aim(&b);
    assert(s->line_points >= 2 && !d->shadows[1].line_points && !d->warning.active);
    float segments[BS08_SHADOW_LINE_POINTS - 1][2][3];
    bs08_shadow_step(s, &p, .100f);
    assert(!bs08_shadow_lines(s, segments));
    bs08_shadow_step(s, &p, .020f);
    assert(bs08_shadow_lines(s, segments) == 1);
    assert(fabsf(fabsf(segments[0][1][1] - segments[0][0][1]) - 50) < .02f);
    bs08_shadow_step(s, &p, 1.209f);
    assert(s->line_points > 0);
    bs08_shadow_step(s, &p, .001f);
    assert(!s->line_points && !bs08_shadow_lines(s, segments));
    bs08_shadows_motion_at(d, BS08_SHADOW_HERALD, BS08_HERALD + .2f);
    bs08_shadows_aim(&b);  /* A late relay dispatch does not reset the shadow's draw timer. */
    bs08_shadow_step(s, &p, 1.129f);
    assert(s->line_points > 0);
    bs08_shadow_step(s, &p, .001f);
    assert(!s->line_points);
    for (int k = 0; k < BS08_SHELLS; k++) assert(!d->shells[k].kind);
    BossBs05 slice = {.arena = {-100, 0, 100, 200}};
    Bs08Shadow ricochet = {0};
    float dir[3] = {0, 1, 0};
    bs08_shadow_ray(&slice, &ricochet, (const float[3]){0, 0, 100}, dir, BS08_SHADOW_LINE_TIME);
    assert(ricochet.line_points == BS08_SHADOW_LINE_POINTS);
    assert(ricochet.line_distance[1] == 100 && ricochet.line_path[1][1] == 100);
    assert(fabsf(ricochet.line_path[2][1]) < 1e-4f && ricochet.line_path[2][2] == 200);
    bs08_shadows_hide(d);
    assert(d->burst_count == 4 && d->bursts[3].fake && !s->visible && s->fade.delay == .15f);
    d->attack_type = 4;
    bs08_target(&b, &p);
    bs08_shadows_show(&b);
    assert(!s->visible && !d->shadows[1].visible && !s->next_point && !d->shadows[1].next_point);
    player_free(&p);
}

static void countershade_reset_projectiles(void) {
    static EffectWorld world;
    FxSystem systems[] = {{.name = "bs08_shell_omen"}, {.name = "bs08_beacon"},
                          {.name = "bs08_sharpshoot"}, {.name = "bs08_shell"}, {.name = "bs08_blurring"}};
    const EffectLibrary library = {.systems = systems, .system_count = sizeof(systems) / sizeof(*systems)};
    fx_world_init(&world, &library);
    int16_t pcm[8] = {1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000};
    AudioWave wave = {.pcm = pcm, .frames = 8, .channels = 1, .rate = AUDIO_RATE};
    AudioVariant loop = {.weight = 1, .layer_count = 1,
        .layers = {{.wave = 0, .volume = 1, .pitch_min = 1, .pitch_max = 1, .loop = 1}}};
    AudioCue cues[] = {{.name = "bs08_line", .variant_count = 1, .variants = &loop},
                       {.name = "bs08_assault_loop", .variant_count = 1, .variants = &loop}};
    AudioBank bank = {.wave_count = 1, .waves = &wave, .cue_count = 2, .cues = cues};
    AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_cue_bank(&mixer, &bank);
    BossBs05 boss = {.state = BS08_DRAW_LINE, .absorb_level = -1};
    Bs08Data *d = &boss.d8;
    d->bit = d->warning.active = d->assault_aim = d->bits[BS08_ASSAULT].settled = 1;
    d->sounds = 64 | (1u << 9);
    d->shells[0].kind = BS08_SHELL_NORMAL;
    d->shadow_count = 1;
    Bs08Shadow *s = &d->shadows[0];
    s->touch = 1;
    float dir[3] = {0, 1, 0};
    bs08_shadow_ray(&boss, s, s->pos, dir, BS08_SHADOW_LINE_TIME);
    s->line_t = .12f;
    bs08_effects(&boss, &world, &mixer);
    const int handles[] = {d->warning.fx - 1, d->beacon_fx - 1, d->aim_fx - 1, d->shells[0].fx - 1,
                           s->touch_fx - 1, s->line_fx - 1};
    for (unsigned i = 0; i < sizeof(handles) / sizeof(*handles); i++) assert(fx_active(&world, handles[i]));
    int16_t out[2];
    audio_mix(&mixer, out, 1);
    int active = 0;
    for (int i = 0; i < AUDIO_VOICES; i++) active += mixer.voices[i].pcm != NULL;
    assert(active == 2);
    bs08_clear_projectiles(&boss, &world, &mixer);
    for (unsigned i = 0; i < sizeof(handles) / sizeof(*handles); i++) assert(!fx_alive(&world, handles[i]));
    assert(!s->touch && !s->line_points);
    audio_mix(&mixer, out, 1);
    for (int i = 0; i < AUDIO_VOICES; i++) assert(!mixer.voices[i].pcm);
    assert(!d->warning.active && !d->bit && !d->assault_aim && !d->shells[0].kind);
    audio_shutdown(&mixer);
}

static void fight(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    static Crates crates;
    fixture(&p, &lv, 96000);
    p.unlimited_life = 1;
    const float arena[4] = {95664, 0, 97408, 900};
    BossBs05 b;
    bs05_init(&b, 0.0f, arena, 97000, NULL);
    b.battalion = 1;
    assert(!bs05_active(&b));
    b.state = BAT_WAIT;
    p.y = p.previous_y = b.y - 80;
    p.z = p.previous_z = b.z;
    p.facing = 1;
    /* AttackKindDamageRate: Mic's tackle .2; HitShield (the main gun) blocks. */
    player_set_weapons(&p, 1u << PLAYER_WEAPON_MIC);
    assert(player_select_weapon(&p, PLAYER_WEAPON_MIC));
    p.attack.state = TACKLE_DRIVE;
    p.attack.front = 1;
    const float tackle = (float)player_attack_damage(&p) * 0.2f;
    assert(bs05_shots(&b, &p, BS05_HEALTH) == 1 && fabsf(b.weaken - tackle) < 0.01f);
    assert(bs05_shots(&b, &p, BS05_HEALTH) == 0);
    p.attack.boss_hit = 0;
    b.bat.main_gun = 1;
    assert(bs05_shots(&b, &p, BS05_HEALTH) == 1 && fabsf(b.weaken - tackle) < 0.01f);
    b.bat.main_gun = 0;
    /* The accumulation stops at the remaining Health and weakens it there. */
    p.attack.boss_hit = 0;
    b.weaken = b.invincible = 0;
    bs05_shots(&b, &p, 5);
    assert(b.bat.weakened && b.weaken == 5);
    player_select_weapon(&p, PLAYER_WEAPON_BUSTER);
    p.attack.state = TACKLE_NONE;

    bs05_init(&b, 0.0f, arena, 97000, NULL);
    b.battalion = 1;
    p.y = p.previous_y = 96000;
    bs05_start(&b, NULL, &crates, &p.grid);
    assert(bs05_active(&b) && crates.wall_count == 2);
    int health = BS05_HEALTH, fired = 0, jumped = 0, seen[BAT_STATE_END - BAT_WAIT] = {0};
    const float dt = 1.0f / 60.0f;
    /* The start scene's dialogue holds it in the intro. */
    b.hold = 1;
    for (int f = 0; f < 600; f++) bs05_update(&b, &p, &enemies, NULL, &health, dt);
    assert(b.state == BS05_INTRO);
    b.hold = 0;
    for (int f = 0; f < 60 * 60; f++) {
        enemies.event_count = 0;
        player_update(&p, &lv, NULL, &(PlayerInput){0}, dt);
        bs05_update(&b, &p, &enemies, NULL, &health, dt);
        for (int i = 0; i < enemies.event_count; i++) fired += enemies.events[i].type == EEV_FIRE;
        enemies_update(&enemies, &p, &lv, &p.grid, dt);
        jumped |= b.z > 100.0f;
        if (b.state >= BAT_WAIT && b.state < BAT_STATE_END) seen[b.state - BAT_WAIT] = 1;
        assert(b.y >= arena[0] && b.y <= arena[2] && b.z >= arena[1] - 0.01f);
        b.bat.se_count = b.bat.voice_count = b.bat.fx_count = 0;
    }
    printf("bs05: %d shots, states:", fired);
    for (int s = 0; s < BAT_STATE_END - BAT_WAIT; s++)
        if (seen[s]) printf(" %d", s + BAT_WAIT);
    printf("\n");
    /* Above half Health: sets A-D only, no main gun. */
    assert(fired > 20 && jumped && health == BS05_HEALTH);
    assert(seen[BAT_GATLING - BAT_WAIT] && seen[BAT_MISSILE - BAT_WAIT] && seen[BAT_CEIL_ATK - BAT_WAIT]);
    assert(seen[BAT_JUMP_LANDED - BAT_WAIT] && !seen[BAT_MAIN_GUN - BAT_WAIT] && !b.bat.ex_mode);

    /* Six weaken / absorb rounds: buster hits (8 x .5) weaken it while it fights on, a dash absorbs 100. At half
       Health ActionSetGun runs once and the ExMode sets follow. */
    int rounds = 0, gun = 0, shell = 0;
    while (bs05_active(&b) && b.state != BS05_DYING && rounds < 10) {
        for (int f = 0; f < 120; f++) {  /* WeakenExtent and the hop */
            enemies.event_count = 0;
            bs05_update(&b, &p, &enemies, NULL, &health, dt);
            enemies_update(&enemies, &p, &lv, &p.grid, dt);
            gun |= b.state == BAT_MAIN_GUN;
            shell |= b.bat.shell;
            b.bat.se_count = b.bat.voice_count = b.bat.fx_count = 0;
        }
        for (int guard = 0; !b.bat.weakened && guard < 3000; guard++) {
            p.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .previous_y = b.y - 200, .previous_z = b.z + 100,
                                .pos = {0, b.y, b.z + 100}};
            bs05_update(&b, &p, &enemies, NULL, &health, dt);
            gun |= b.state == BAT_MAIN_GUN;
            shell |= b.bat.shell;
            b.bat.se_count = b.bat.voice_count = b.bat.fx_count = 0;
        }
        p.shots[0].active = 0;
        assert(bs05_weak(&b) && b.weaken == fminf(BS05_WEAKEN, (float)health));
        p.y = b.y - 150.0f, p.z = b.z, p.dashing = 1;
        assert(bs05_update(&b, &p, &enemies, NULL, &health, dt) && b.absorb_level >= 0 && !bs05_weak(&b));
        assert(b.slow_delay > 0 && (b.xel_life > 0) == (health > 0));
        assert(health == 0 ? b.state == BS05_DYING : b.state == BAT_RESORPTION);
        p.dashing = 0;
        p.y = b.y - 600.0f;
        rounds++;
    }
    printf("bs05: main gun %d, shell %d, ex flag %d\n", gun, shell, b.bat.ex_flag);
    assert(rounds == 6 && health == 0 && b.state == BS05_DYING && bs05_game_speed(&b) == 0.1f);
    assert(gun && shell && b.bat.ex_mode && b.bat.ex_flag);
    for (int f = 0; f < 200; f++) bs05_update(&b, &p, &enemies, NULL, &health, dt);
    assert(bs05_defeated(&b));
    /* SubSeq_BossKilled: Note_1, BossSpecialResorption, then BossCollapse. */
    bs05_defeat_scene(&b, &enemies);
    const char *clip;
    float time, model[12];
    int loop;
    assert(bs05_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs05_DamageBack") && b.y == BAT_DEFEAT_Y);
    assert(model[4] == -1.0f && bs05_mirrored(&b));
    for (int f = 0; f < 66; f++) bs05_update(&b, &p, &enemies, NULL, &health, dt);
    assert(bs05_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "BS05_CollapseStart"));
    for (int f = 0; f < 60; f++) bs05_update(&b, &p, &enemies, NULL, &health, dt);
    assert(bs05_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "BS05_CollapseStay") && loop);
    bs05_release(&crates, &p.grid);
    assert(crates.wall_count == 0);
    player_free(&p);
}

static void battalion_hit_rules(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, 96000);
    BossBs05 b = {.battalion = 1, .state = BAT_WAIT, .y = 96300, .facing = -1,
                  .arena = {95664, 0, 97408, 900}, .bat = {.wait_time = 1}};
    int health = BS05_HEALTH;
    bat_hit(&b, &p, 10, 0, 0, health);
    bat_hit(&b, &p, 10, 1, 0, health);
    assert(b.weaken == 10 && !b.bat.freeze_t);
    bat_hit(&b, &p, 10, 0, 4, health);
    bat_hit(&b, &p, 10, 0, 0, health);
    assert(b.weaken == 20);
    bs05_update(&b, &p, NULL, NULL, &health, BAT_HIT_COOLDOWN);
    assert(b.bat.hit_combo == -1);
    b.bat.main_gun = 1;
    p.shots[0] = (Shot){.active = 1, .swept = 1, .powered = 1, .dir = 1, .previous_y = 96200,
                        .pos = {0, 96310, 80}};
    assert(bs05_shots(&b, &p, health) == 1);
    assert(p.shots[0].active && p.shots[0].refracted && p.shots[0].dir == -1 && b.weaken == 20);
    b.bat.main_gun = 0;

    b.z = 450;
    b.bat.airborne = 1;
    b.weaken = 100;
    bat_start_weaken(&b, &p);
    b.weak_t = 0.25f;
    bat_freeze(&b, &p);
    assert(b.state == BAT_FREEZE && b.bat.airborne);
    for (int i = 0; i < 10; i++) bs05_update(&b, &p, NULL, NULL, &health, 0.25f);
    assert(b.z == 0 && b.weak_t == 0.25f && b.bat.freeze_grade_t == 0.5f);
    bat_freeze(&b, &p);
    for (int i = 0; i < 3; i++) bs05_update(&b, &p, NULL, NULL, &health, 0.25f);
    assert(b.weaken == 80 && b.weak_t == 0.5f);

    p.previous_y = p.y = b.y - 248;
    p.previous_z = p.z = b.z + 335;
    assert(bat_absorb_contact(&b, &p));
    p.previous_z = p.z = b.z + 337;
    assert(!bat_absorb_contact(&b, &p));
    p.previous_y = b.y - 300;
    p.y = b.y + 300;
    p.previous_z = p.z = b.z + 200;
    assert(bat_absorb_contact(&b, &p));
    player_free(&p);
}

static void battalion_normal_ai(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, 96000);
    const float arena[4] = {95664, 0, 97408, 900};
    BossBs05 b;
    bs05_init(&b, 0, arena, 96700, NULL);
    b.state = BS05_INTRO;
    b.intro_t = bs05_card_end(&b);
    p.previous_y = p.y = b.y + 500;
    int health = BS05_HEALTH;
    bs05_update(&b, &p, NULL, NULL, &health, 0);
    assert(b.state == BAT_WAIT && b.facing == 1);

    b.bat.set = BAT_SET_A;
    b.bat.pos = 2;
    b.bat.weakened = 1;
    bat_begin_action(&b, &p, health);
    assert(b.state == BAT_WAIT && b.bat.pos == 3 && b.bat.wait_time == 0.5f);
    bat_update_state(&b, &p, NULL, health, 0.25f);
    assert(b.state == BAT_WAIT);
    b.bat.weakened = 0;

    b.y = 97200;
    bat_enter(&b, &p, BAT_READY_GUN);
    bat_update_state(&b, &p, NULL, health, 0);
    assert(b.state == BAT_JUMP && b.bat.jump_kind == BAT_JUMP_GUN);
    b.facing = -1;
    bat_enter(&b, &p, BAT_READY_GUN);
    bat_update_state(&b, &p, NULL, health, 0);
    assert(b.state == BAT_READY_GUN && b.bat.seq == 1);

    b.y = 96300;
    bat_start_jump(&b, BAT_JUMP_L);
    bat_move_air(&b, 0.005f);
    assert(b.vy == -250 && fabsf(b.y - 96299.375f) < 0.01f);
    b.z = 350;
    b.vy = b.vz = 0;
    p.y = b.y + 200;
    bat_enter(&b, &p, BAT_CEIL_FALL);
    p.y = b.y - 200;  /* Drop commits to the target it sampled on entry. */
    bat_move_air(&b, 0.05f);
    assert(b.vy == 100 && b.bat.jump_speed == 300 && b.facing == 1);
    player_free(&p);
}

static void battalion_flat_contact(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, 96000);
    p.grounded = 1;
    p.invincible = 1;
    static Enemies enemies;
    const int shot = enemies_fire(&enemies, p.y + 5, p.z + 95, 1200, 0, 1, 0, 0, 3);
    assert(shot >= 0);
    enemies.bat_volley = enemies.bat_passed = 1;
    enemies.bullets[shot].bat_volley = enemies.bullets[shot].bat_shot_bit = 1;
    enemies.bullets[shot].fx_kind = BULLET_FX_BS05_GATLING;
    enemies_update(&enemies, &p, &lv, &p.grid, 1.0f / 60);
    assert(!enemies.bullets[shot].active && !enemies.bat_passed && enemies.bat_touched == 1);
    assert(enemies_fire(&enemies, p.y + 80, p.z + 110, 1200, 0, 1, 0, 0, 3) == shot);
    BossBs05 b = {.state = BAT_GATLING, .bat = {.flat_volley = 1, .flat_count = 1, .flat_complete = 1, .on_floor = 1}};
    bat_fine_play(&b, &p, &enemies);
    assert(!b.bat.fine_play && p.health == PLAYER_MAX_HEALTH);
    player_free(&p);
}

static void battalion_finishing_dash(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, 96000);
    BossBs05 b = {.battalion = 1, .state = BAT_WAIT, .y = p.y, .z = p.z, .weaken = 20,
                  .arena = {95664, 0, 97408, 900},
                  .bat = {.weakened = 1, .heal_t = 3, .wait_time = 1,
                          .shell = 1, .shell_y = p.y, .shell_z = p.z + 64}};
    int health = 20;
    p.dashing = 1;
    assert(bs05_update(&b, &p, NULL, NULL, &health, 0));
    assert(b.state == BS05_DYING && health == 0 && !player_vulnerable(&p));
    player_hurt_combat(&p, 3, p.y);
    bs05_update(&b, &p, NULL, NULL, &health, 1.0f / 60);
    assert(p.health == PLAYER_MAX_HEALTH);
    player_free(&p);
}

static void battalion_arm_timing(void) {
    Player p;
    Level lv;
    fixture(&p, &lv, 96000);
    BossBs05 b = {.battalion = 1, .state = BAT_WAIT, .y = 97000, .facing = -1};
    const float dt = 1.0f / 60;
    int health = BS05_HEALTH, restarts = 0;
    bat_enter(&b, &p, BAT_GATLING);
    for (int i = 0; i < 180 && b.state == BAT_GATLING; i++) {
        bs05_update(&b, &p, NULL, NULL, &health, dt);
        if (b.bat.seq == 4 && b.bat.gatling_anim.time == 0) {
            assert(b.bat.anim_t > 0.15f && b.bat.pile_anim.time > 0.5f);
            assert(!strcmp(b.bat.gatling_anim.suffix, "GatlingNormalShotSlant"));
            restarts++;
        }
    }
    assert(restarts == 3);
    bat_enter(&b, &p, BAT_CEIL_ATK);
    int ceiling_restarts = 0;
    for (int i = 0; i < 180 && b.state == BAT_CEIL_ATK; i++) {
        bs05_update(&b, &p, NULL, NULL, &health, dt);
        if (b.bat.seq == 1 && b.bat.anim_t == 0 && b.bat.gatling_anim.time > 0) {
            assert(b.bat.pile_anim.time == b.bat.gatling_anim.time);
            ceiling_restarts++;
        }
    }
    assert(ceiling_restarts == 4);
    player_free(&p);
}

static void battalion_shell_damage(void) {
    for (int low_health = 0; low_health <= 1; low_health++) {
        Player p;
        Level lv;
        fixture(&p, &lv, 96000);
        if (low_health) p.health = 10;
        BossBs05 b = {.arena = {95664, 0, 97408, 900},
                      .bat = {.shell = 1, .shell_y = p.y + 100, .shell_z = p.z + 64, .shell_vy = -BAT_SHELL_SPEED}};
        bat_shell(&b, &p, 1.0f / 30);
        assert(!b.bat.shell_stuck && b.bat.shell_touched);
        assert(p.health == (low_health ? 0 : PLAYER_MAX_HEALTH - 12) && (p.dead_time > 0) == low_health);
        player_free(&p);
    }
}

/* One state run in isolation (Beck untouchable unless noted): FINE PLAY, the missiles' homing, the bomb, freezing. */
static void battalion_moves(void) {
    Player p;
    Level lv;
    static Enemies enemies;
    fixture(&p, &lv, 96000);
    p.unlimited_life = 1;
    p.grounded = 1;
    const float arena[4] = {95664, 0, 97408, 900};
    const float dt = 1.0f / 60.0f;
    BossBs05 b;
    int health = BS05_HEALTH;
    bs05_init(&b, 0.0f, arena, 97000, NULL);
    b.battalion = 1;
    b.state = BAT_WAIT;
    bs05_update(&b, &p, &enemies, NULL, &health, 0);
    /* CheckAvoidGatCrouchingDash: every ground-flat shot passed a grounded Beck in front. */
    p.y = p.previous_y = 96200;
    p.z = p.previous_z = 0;
    p.crouch = 1;
    bat_enter(&b, &p, BAT_GATLING);
    int frames = 0;
    for (; b.state == BAT_GATLING && frames < 600; frames++) {
        bs05_update(&b, &p, &enemies, NULL, &health, dt);
        enemies_update(&enemies, &p, &lv, &p.grid, dt);
    }
    printf("bs05: gatling %.2f s, fine play %d\n", frames * dt, b.bat.fine_play);
    assert(b.bat.fine_play == 1 && b.bat.fine_done[0]);
    /* NormalSetup .483, herald .1, 4 x .1, .1 + .15, slant to .4, return .233 */
    assert(frames * dt > 1.5f && frames * dt < 1.9f);
    bat_enter(&b, &p, BAT_GATLING);
    for (frames = 0; b.state == BAT_GATLING && frames < 600; frames++) {
        bs05_update(&b, &p, &enemies, NULL, &health, dt);
        enemies_update(&enemies, &p, &lv, &p.grid, dt);
    }
    assert(b.bat.fine_play == 1);  /* once per id */
    p.hidden = 1;
    /* Foot missiles crawl along the floor and rise straight up once they passed Beck. */
    memset(&enemies, 0, sizeof(enemies));
    b.y = 97000, b.z = 0, b.facing = -1, b.bat.airborne = 0;
    bat_default_sockets(&b);
    bat_enter(&b, &p, BAT_MISSILE);
    int homing = 0, launched = 0;
    for (frames = 0; frames < 300; frames++) {
        bs05_update(&b, &p, &enemies, NULL, &health, dt);
        enemies_update(&enemies, &p, &lv, &p.grid, dt);
        for (int i = 0; i < BAT_MISSILES; i++) {
            launched += b.bat.missiles[i].bullet >= 0;
            if (!b.bat.missiles[i].homing || b.bat.missiles[i].bullet < 0) continue;
            homing = 1;
            const EnemyBullet *rising = &enemies.bullets[b.bat.missiles[i].bullet];
            assert(rising->vy == 0.0f && rising->vz == BAT_MISSILE_SPEED);
        }
    }
    assert(launched && homing);
    /* The main gun's shell passes over a grounded Beck: FINE PLAY; it sticks in the wall, Ignition sets it off. */
    memset(&enemies, 0, sizeof(enemies));
    b.bat.fx_count = 0;
    p.hidden = 0;
    p.y = 96500;
    b.y = 97300, b.facing = -1;
    b.bat.main_gun = 1;  /* StateReadyMainGun */
    bat_enter(&b, &p, BAT_MAIN_GUN);
    assert(b.bat.camera_event && b.bat.camera_right);
    for (frames = 0; b.state == BAT_MAIN_GUN && frames < 600; frames++) bs05_update(&b, &p, &enemies, NULL, &health, dt);
    printf("bs05: main gun %.2f s, fine %d state %d ex %d gun %d cam %d avoided %d\n", frames * dt, b.bat.fine_play,
           b.state, b.bat.ex_flag, b.bat.main_gun, b.bat.camera_event, b.bat.shell_avoided);
    assert(b.bat.shell && b.bat.shell_stuck && b.bat.shell_y == arena[0] + BAT_SHELL_RADIUS);
    assert(b.bat.fine_play == 2 && b.state == BAT_TURN && b.bat.ex_flag && !b.bat.main_gun && !b.bat.camera_event);
    /* HeraldFirst .483, HeraldSecond 1.367, .3, GunHerald .35, omen 2.5, .5, ShotSide .717, returns .267 + .25 */
    assert(frames * dt > 6.6f && frames * dt < 6.9f);
    b.bat.fx_count = 0;
    p.y = 97200;  /* beyond the blast */
    bat_enter(&b, &p, BAT_IGNITION);
    for (frames = 0; frames < 200; frames++) bs05_update(&b, &p, &enemies, NULL, &health, dt);
    int blasts = 0;
    for (int i = 0; i < b.bat.fx_count; i++) blasts += b.bat.fx[i] == BAT_FX_EXPLOSION;
    assert(blasts == BAT_BLASTS && !b.bat.blasts);
    /* Frozen (Cryosphere) the bomb stays quiet and Ignition fails. */
    b.bat.shell_freeze = BAT_SHELL_FREEZE;
    b.bat.fx_count = 0;
    bat_enter(&b, &p, BAT_IGNITION);
    int failed = 0;
    for (frames = 0; frames < 200; frames++) {
        bs05_update(&b, &p, &enemies, NULL, &health, dt);
        failed |= !strcmp(b.bat.anim, "BS05_ExplodeFailed");
    }
    blasts = 0;
    for (int i = 0; i < b.bat.fx_count; i++) blasts += b.bat.fx[i] == BAT_FX_EXPLOSION;
    assert(failed && !blasts);
    /* Weakened and frozen it stands in StateFreeze until FreezeTime ends. */
    bs05_init(&b, 0.0f, arena, 97000, NULL);
    b.battalion = 1;
    b.state = BAT_WAIT;
    bs05_update(&b, &p, &enemies, NULL, &health, 0);
    b.weaken = 100;
    bat_start_weaken(&b, &p);
    bat_freeze(&b, &p);
    assert(b.state == BAT_FREEZE && b.bat.freeze_t == BAT_FREEZE_TIME);
    for (frames = 0; b.state == BAT_FREEZE && frames < 1200; frames++) bs05_update(&b, &p, &enemies, NULL, &health, dt);
    assert(frames * dt > 9.9f && frames * dt < 10.1f && b.bat.set == -1);
    player_free(&p);
}

static void model(const char *path) {
    Character c;
    char error[256];
    assert(character_load(&c, path, error, sizeof(error)) == 0);
    BossBs05 b;
    const float arena[4] = {0, 0, 2000, 900};
    bs05_init(&b, 0.0f, arena, 1000, NULL);
    static float pose[128][12];
    static LevelVertex verts[16384];
    assert(c.bone_count <= 128 && c.vertex_count <= 16384);
    assert(c.bone_count == 103 && character_clip(&c, "w0_P1_MainGunHeraldSecond") >= 0 &&
           character_clip(&c, "w1_G_GatlingNormalShotSide") >= 0 &&
           character_clip(&c, "w4_P1_MainGunHeraldSecond") >= 0);
    {   /* ChangeArmMeshType(1): R_Wpn2's spare pile replaces the gatling during the main gun */
        int gatling = 0, spare = 0;
        for (uint32_t s = 0; s < c.section_count; s++) {
            const CharSection *sec = &c.sections[s];
            if (sec->flags & CHAR_ATTACHED_WEAPON) {
                gatling++;
                assert(character_section_visible(sec, 0, CHAR_BODY_NORMAL) &&
                       !character_section_visible(sec, 0, CHAR_BODY_NORMAL | CHAR_WEAPON_HIDDEN | CHAR_FORM(2)));
            }
            if ((sec->flags & CHAR_FORM_MASK) == CHAR_FORM(2)) {
                spare++;
                assert(!character_section_visible(sec, 0, CHAR_BODY_NORMAL) &&
                       character_section_visible(sec, 0, CHAR_BODY_NORMAL | CHAR_WEAPON_HIDDEN | CHAR_FORM(2)));
            }
        }
        assert(gatling > 0 && spare > 0);
        b.battalion = 1;
        b.state = BAT_MAIN_GUN;
        b.bat.seq = 0;
        assert(!bs05_main_gun_piles(&b));
        b.bat.seq = 3;
        assert(bs05_main_gun_piles(&b));
        b.bat.seq = 8, b.bat.seq_t = 0.05f;
        assert(bs05_main_gun_piles(&b));
        b.bat.seq_t = 0.15f;
        assert(!bs05_main_gun_piles(&b));
        b.state = BS05_IDLE;
    }
    {
        const AnimLayer body = {character_clip(&c, "BS05_Stay"), 0, 1};
        const AnimLayer arm = {character_clip(&c, "w0_P1_MainGunHeraldSecond"), 0.8f, 0};
        const float weight = 1;
        const uint8_t mask = 8;
        static LevelVertex initial[16384];
        const float identity[12] = {1,0,0,0,1,0,0,0,1,0,0,0};
        character_pose(&c, NULL, &body, 1, NULL, 0, 0, pose);
        character_skin(&c, (const float (*)[12])pose, identity, NULL, initial);
        character_pose_layers(&c, NULL, &body, 1, &arm, &weight, &mask, 1, pose);
        character_skin(&c, (const float (*)[12])pose, identity, NULL, verts);
        int changed = 0;
        for (uint32_t vertex = 0; vertex < c.vertex_count; vertex++)
            for (int axis = 0; axis < 3; axis++)
                if (fabsf(initial[vertex].pos[axis] - verts[vertex].pos[axis]) > 1) { changed++; break; }
        assert(changed > 10 && changed < (int)c.vertex_count / 2);
    }
    {
        static Enemies enemies;
        b.state = BAT_GATLING;
        b.bat.model = &c;
        for (int facing = -1; facing <= 1; facing += 2) {
            b.facing = facing;
            bat_anim(&b.bat, "Bs05_GatlingNormalShotSide", 0);
            bat_arm_anim(&b.bat, "GatlingNormalShotSide", "Basic", 0);
            b.bat.anim_t = b.bat.gatling_anim.time = 0.1f;
            b.bat.shots = 6;
            b.bat.gat_socket = 0;
            for (int muzzle = 0; muzzle < 6; muzzle++) {
                bat_gat_fire(&b, &enemies, 2);  /* No draw between the turn and the first shot. */
                assert(b.bat.gat_root_valid && fabsf(b.bat.gat_root[1] * facing - 76.6f) < 3);
                assert(fabsf(b.bat.gat_fire[muzzle][1] * facing - 206.6f) < 10);
                assert(b.bat.gat_dir[1] * facing > 95 && fabsf(b.bat.gat_dir[2]) < 10);
            }
            bat_anim(&b.bat, "Bs05_GatlingCeilingShot", 0);
            bat_arm_anim(&b.bat, "GatlingCeilingShot", "GatlingCeilingShot", 0);
            b.bat.anim_t = b.bat.gatling_anim.time = b.bat.pile_anim.time = 0.1f;
            bat_refresh_sockets(&b);
            assert(b.bat.gat_dir[2] < -45);
        }
        b.facing = -1;
        b.bat.model = NULL;
        bat_arm_anim(&b.bat, "Stay", "Basic", 1);
    }
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    /* Every body clip Battalion plays (src/boss_bs05.h bat_anim / bs05_pose). */
    static const char *const clips[] = {
        "BS05_Stay", "Bs05_JumpReturn", "Bs05_DamageBackReturn", "Bs05_DamageFrontReturn", "Bs05_JumpHerald",
        "Bs05_JumpStart", "Bs05_JumpUp", "Bs05_JumpTop", "Bs05_JumpDown", "Bs05_JumpLanding", "Bs05_ReversionFirst",
        "Bs05_ReversionSecond", "BS05_FootMissileHerald", "BS05_FootMissileShot", "BS05_FootMissileReturn",
        "Bs05_GatlingNormalSetup", "Bs05_GatlingNormalHerald", "Bs05_GatlingNormalShotSide",
        "Bs05_GatlingNormalShotSlant", "Bs05_GatlingNormalReturn", "Bs05_GatlingCeilingJumpHerald",
        "Bs05_GatlingCeilingJumpStart", "Bs05_GatlingCeilingJumpUp", "Bs05_GatlingCeilingHerald",
        "Bs05_GatlingCeilingShot", "Bs05_GatlingCeilingReturn", "Bs05_MainGunHeraldFirst", "Bs05_MainGunHeraldSecond",
        "Bs05_MainGunHerald", "Bs05_MainGunShotSide", "Bs05_MainGunReturnFirst", "Bs05_MainGunReturnSecond",
        "BS05_Explode", "BS05_ExplodeFailed", "BS05_ExplodeReturn", "Bs05_DamageBack", "Bs05_DamageFront",
        "BS05_CollapseStart", "BS05_CollapseStay", "BS05_Appearance1", "BS05_Appearance2", "BS05_Appearance3"};
    b.battalion = 1;
    b.state = BAT_WAIT;
    for (unsigned s = 0; s < sizeof(clips) / sizeof(clips[0]); s++) {
        bat_anim(&b.bat, clips[s], 0);
        b.bat.anim_t = 0.1f;
        const char *name;
        float t, m[12];
        int loop;
        assert(bs05_pose(&b, &name, &t, &loop, m));
        const int clip = character_clip(&c, name);
        if (clip < 0) printf("missing clip %s\n", name);
        assert(clip >= 0);
        bs05_skin_pose(&b, &c, pose);
        if (s == 0) {
            const BatData *d = &b.bat;
            printf("bs05 sockets (facing %d): fire %.0f %.0f %.0f dir %.2f %.2f %.2f, gatling %.0f %.0f %.0f dir %.2f %.2f "
                   "%.2f, lfoot1 %.0f %.0f %.0f, rfoot1 %.0f %.0f %.0f, foot %.0f %.0f %.0f\n", b.facing, d->fire[0],
                   d->fire[1], d->fire[2], d->fire_dir[0], d->fire_dir[1], d->fire_dir[2], d->gat_fire[0][0],
                   d->gat_fire[0][1], d->gat_fire[0][2], d->gat_dir[0], d->gat_dir[1], d->gat_dir[2], d->lfoot[0][0],
                   d->lfoot[0][1], d->lfoot[0][2], d->rfoot[0][0], d->rfoot[0][1], d->rfoot[0][2], d->foot[0],
                   d->foot[1], d->foot[2]);
            assert(d->sockets_valid && d->gat_fire[0][1] * (float)b.facing > 0.0f && d->fire[2] > 50.0f);
            /* the GatlingShield's base: on the gatling arm, near its muzzles */
            printf("bs05 gatling root %.0f %.0f %.0f\n", d->gat_root[0], d->gat_root[1], d->gat_root[2]);
            assert(d->gat_root_valid && fabsf(d->gat_root[1]) < 250.0f && d->gat_root[2] > 50.0f &&
                   d->gat_root[2] < 300.0f);
            const float dy = d->gat_fire[0][1] - d->gat_root[1], dz = d->gat_fire[0][2] - d->gat_root[2];
            assert(sqrtf(dy * dy + dz * dz) < 200.0f);
        }
        character_skin(&c, (const float (*)[12])pose, m, NULL, verts);
        float slo[3] = {1e30f, 1e30f, 1e30f}, shi[3] = {-1e30f, -1e30f, -1e30f};
        for (uint32_t v = 0; v < c.vertex_count; v++)
            for (int k = 0; k < 3; k++) {
                slo[k] = fminf(slo[k], verts[v].pos[k]);
                shi[k] = fmaxf(shi[k], verts[v].pos[k]);
            }
        printf("  %-32s %5.0f %5.0f %5.0f .. %5.0f %5.0f %5.0f\n", name, slo[0], slo[1], slo[2], shi[0], shi[1], shi[2]);
        for (int k = 0; k < 3; k++) {
            lo[k] = fminf(lo[k], slo[k]);
            hi[k] = fmaxf(hi[k], shi[k]);
        }
    }
    printf("bs05.bin posed bounds %.0f %.0f %.0f .. %.0f %.0f %.0f\n", lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
    /* About 260 tall and 160 wide standing; a wrong bind conjugation stretched the arms to 630 x 610. */
    assert(hi[2] - lo[2] < 400.0f && hi[0] - lo[0] < 450.0f && hi[1] - lo[1] < 450.0f);
    character_free(&c);
}

static void brandish_effects(const char *path) {
    if (!path) return;
    EffectLibrary library;
    char error[256];
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    static EffectWorld world;
    fx_world_init(&world, &library);
    BossBs05 boss;
    const float arena[4] = {79212, 128, 84212, 2176};
    bs07_init(&boss, 0, arena, 80940, NULL);
    const int states[] = {BS07_CUT, BS07_SLIDE, BS07_AERIAL_CUT, BS07_FALL_CUT, BS07_KICK};
    const char *names[] = {"bs07_whirl", "bs07_slide", "bs07_whirl_air", "bs07_fall", "bs07_kick"};
    for (unsigned index = 0; index < sizeof(states) / sizeof(states[0]); index++) {
        const int old = boss.charge_fx;
        bs05_state(&boss, states[index]);
        bs07_effects(&boss, &world, NULL);
        assert(fx_alive(&world, boss.charge_fx));
        assert(world.inst[boss.charge_fx & 0xff].system == effects_find(&library, names[index]));
        if (old >= 0 && old != boss.charge_fx) assert(!fx_alive(&world, old));
        boss.y += 100;
        bs07_effects(&boss, &world, NULL);
        assert(world.inst[boss.charge_fx & 0xff].origin[1] == boss.y);
        fx_update(&world, 1.0f / 60);
    }
    const int cleanup[] = {BS07_RECOVER, BS05_WEAK, BS05_DYING, BS05_DEAD, BS05_IDLE};
    for (unsigned index = 0; index < sizeof(cleanup) / sizeof(cleanup[0]); index++) {
        bs05_state(&boss, BS07_CUT);
        bs07_effects(&boss, &world, NULL);
        const int old = boss.charge_fx;
        assert(fx_alive(&world, old));
        bs05_state(&boss, cleanup[index]);
        bs07_effects(&boss, &world, NULL);
        assert(boss.charge_fx < 0 && !fx_alive(&world, old));
    }
    bs05_state(&boss, BS07_MOVE);
    boss.runaway = boss.brandish_weak = 1;
    bs07_effects(&boss, &world, NULL);
    const int aura = boss.d7.aura_fx, weak = boss.weak_fx;
    assert(fx_alive(&world, aura) && fx_alive(&world, weak));
    assert(world.inst[aura & 0xff].system == effects_find(&library, "bs07_aura"));
    boss.runaway = boss.brandish_weak = 0;
    bs07_effects(&boss, &world, NULL);
    assert(!fx_alive(&world, aura) && !fx_alive(&world, weak));
    bs05_state(&boss, BS07_SPECIAL);
    Player special_player = {.y=80500, .z=128, .health=20};
    bs07_special_limits(&boss);
    bs07_special_pass(&boss, &special_player);
    bs07_effects(&boss, &world, NULL);
    Bs07Slash *slash = &boss.d7.slashes[0];
    const int warning = slash->warning_fx;
    assert(fx_alive(&world, warning));
    assert(world.inst[warning & 0xff].system == effects_find(&library, "bs07_cut_omen"));
    slash->state = 2;
    slash->t = 0;
    bs07_effects(&boss, &world, NULL);
    const int cutting = slash->slash_fx;
    assert(fx_alive(&world, warning) && fx_alive(&world, cutting));
    assert(world.inst[cutting & 0xff].system == effects_find(&library, "bs07_cut_line"));
    assert(fabsf(world.inst[cutting & 0xff].rot[8] + 1) < .00001f);  /* vertical, downwards, unscaled */
    bs07_effects(&boss, &world, NULL);
    assert(slash->warning_fx == warning && slash->slash_fx == cutting);
    bs05_state(&boss, BS05_WAIT);
    bs07_effects(&boss, &world, NULL);
    assert(fx_alive(&world, warning) && fx_alive(&world, cutting) && slash->state == 0);
    for (int i = 0; i < 80; i++) fx_update(&world, 1.0f / 60);
    assert(fx_alive(&world, warning) && !fx_alive(&world, cutting));
    for (int i = 0; i < 27; i++) fx_update(&world, 1.0f / 60);
    assert(!fx_alive(&world, warning));
    /* bs01_BodyFire has no texture and BLEND_Additive: the cutting lines add their colour, never cover the scene */
    const char *lines[] = {"bs07_cut_omen", "bs07_cut_line"};
    for (unsigned index = 0; index < 2; index++) {
        const FxSystem *system = &library.systems[effects_find(&library, lines[index])];
        for (uint32_t emitter = system->first; emitter < system->first + system->count; emitter++)
            assert(library.emitters[emitter].blend == FX_BLEND_ADDITIVE && library.emitters[emitter].texture < 0);
    }
    /* ProcessShield: eff_Reflection where the spin refracted a shot */
    assert(effects_find(&library, "shield_reflect") >= 0);
    boss.d7.reflect_count = 1;
    boss.d7.reflect_pos[0][0] = boss.y - 150;
    boss.d7.reflect_pos[0][1] = boss.z + 65;
    bs07_effects(&boss, &world, NULL);
    int reflected = 0;
    for (int index = 0; index < FX_MAX_INSTANCES; index++)
        reflected += world.inst[index].system == effects_find(&library, "shield_reflect") &&
                     world.inst[index].origin[1] == boss.y - 150;
    assert(reflected == 1 && boss.d7.reflect_count == 0);
    {
        /* SubSeq_BossBattleStartScene: bs07_AppearSlash at Note_3 until SetBossReady */
        const int appear = effects_find(&library, "bs07_appear_slash");
        assert(appear >= 0);
        int halves = 0;
        for (uint32_t emitter = library.systems[appear].first;
             emitter < library.systems[appear].first + library.systems[appear].count; emitter++)
            halves += library.emitters[emitter].mesh >= 0 && library.emitters[emitter].texture >= 0 &&
                      library.emitters[emitter].material == FX_MAT_DEFAULT;
        assert(halves == 5);  /* four car halves and the eff_iceball fireball */
        static Highway entrance;
        static Level empty;
        highway_clear_arena_effects(&entrance, &empty, &world, NULL);
        assert(fx_alive(&world, entrance.appear_fx) && world.inst[entrance.appear_fx & 0xff].system == appear);
        assert(world.inst[entrance.appear_fx & 0xff].origin[1] == 80880.273438f);
        const int handle = entrance.appear_fx;
        highway_boss_ready(&entrance, &world);
        assert(!fx_alive(&world, handle) && entrance.appear_fx == 0);
    }
    Highway highway = {.helper_count = 3, .helper_enabled = 1, .helper_started = 1, .helper_time = 1};
    highway.helpers[0].end = 9;
    highway.helpers[0].translation.count = highway.helpers[0].angles.count = highway.helpers[0].animation_count = 1;
    highway.helpers[1] = highway.helpers[0];
    highway.helpers[1].end = 45;
    LevelMover truck = {.location = {0, 1000, 0}};
    LevelMoverState truck_state = {.hidden = 1};
    Level level = {.mover_count = 1, .movers = &truck, .mover_state = &truck_state};
    highway_helper_effects(&highway, &level, &world);
    const uint32_t rain = highway.helper_fx[0];
    assert(fx_alive(&world, rain) && world.inst[rain & 0xff].system == effects_find(&library, "hiw_mic_rain"));
    highway.helper_time = 9;
    highway_helper_effects(&highway, &level, &world);
    assert(!fx_alive(&world, rain));
    highway.scroll.helper_time = 3.5f;
    highway.scroll.time = 4.5f;
    truck_state.hidden = 0;
    highway_helper_effects(&highway, &level, &world);
    assert(fx_alive(&world, highway.helper_fx[0]) && fx_alive(&world, highway.helper_fx[1]));
    assert(world.inst[highway.helper_fx[0] & 0xff].system == effects_find(&library, "hiw_mic_dash"));
    assert(world.inst[highway.helper_fx[1] & 0xff].origin[1] == 1000);
    uint32_t fires[3];
    for (unsigned index = 0; index < 3; index++) {
        fires[index] = highway.helper_fx[index + 2];
        assert(fx_alive(&world, fires[index]));
        assert(world.inst[fires[index] & 0xff].system == effects_find(&library, "eff_blaze_distant"));
    }
    assert(world.inst[fires[0] & 0xff].origin[0] == 109);
    assert(world.inst[fires[0] & 0xff].origin[1] == 1843.9921875f);
    assert(world.inst[fires[1] & 0xff].origin[2] == 93);
    assert(world.inst[fires[2] & 0xff].origin[0] == 222);
    truck_state.offset[1] = 250;
    truck_state.roll = 1.57079633f;
    highway_helper_effects(&highway, &level, &world);
    assert(world.inst[fires[0] & 0xff].origin[1] == 2093.9921875f);
    assert(world.inst[fires[0] & 0xff].origin[2] == 157);
    const uint32_t dash = highway.helper_fx[0], truck_rain = highway.helper_fx[1];
    highway.demo_cancelled = 1;
    highway_helper_effects(&highway, &level, &world);
    assert(!fx_alive(&world, dash) && !fx_alive(&world, truck_rain));
    for (unsigned index = 0; index < 3; index++) assert(!fx_alive(&world, fires[index]));
    effects_free(&library);
}

static void brandish_movement_bounds(void) {
    Level level;
    Player player;
    fixture(&player, &level, 80000);
    BossBs05 boss;
    bs07_init_stage(&boss, &player.grid, &level, NULL);
    assert(boss.arena[0] == 79212 && boss.arena[2] == 84212);
    assert(bs07_limit(&boss, 79212) == 79409.257813f);
    assert(bs07_limit(&boss, 84212) == 81245.914063f);
    /* The walls stop Beck where Brandish turns, inside the camera's limits; the fight starts past the left one. */
    assert(fabsf(boss.d7.wall_y[0] + 34 - BS07_MOVE_Y0) < 1 && fabsf(boss.d7.wall_y[1] - 34 - BS07_MOVE_Y1) < 1);
    player.y = boss.d7.wall_y[0] + 34;
    assert(!bs07_can_enter(&player));
    player.y = 79708;
    assert(bs07_can_enter(&player));
    bs07_appearance_limits(&boss);
    assert(boss.d7.limits[0] < boss.arena[0] && boss.d7.limits[1] > boss.arena[2]);
    for (int facing = -1; facing <= 1; facing += 2) {
        bs07_init_stage(&boss, &player.grid, &level, NULL);
        boss.facing = facing;
        boss.y = facing == 1 ? 81200 : 79450;
        bs07_begin_jump(&boss);
        assert(boss.target_y == (facing == 1 ? 81245.914063f : 79409.257813f));
        int health = BS07_HEALTH;
        for (int frame = 0; frame < 60; frame++) {
            bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 60);
            assert(boss.y >= 79409.257813f && boss.y <= 81245.914063f);
        }
    }
    player_free(&player);
}

static void brandish_slide(void) {
    const float arena[4] = {0, 100, 5000, 2148};
    const float walls[][4] = {{2550, 100, 2560, 300}};
    CollisionGrid grid = {.boxes=walls, .box_count=1};
    const Level level = {0};
    BossBs05 boss;
    int health = BS07_HEALTH;
    Player player = {.y=2580, .z=601, .health=20};
    bs07_init(&boss, 0, arena, 2500, NULL);
    boss.facing = 1;
    bs05_state(&boss, BS07_SLIDE_APPROACH);
    bs07_update(&boss, &player, &grid, &level, &health, .01f);
    assert(boss.state == BS07_TURN_IN && boss.facing == 1 && boss.y == 2500 && boss.vy == 0);
    bs07_update(&boss, &player, NULL, NULL, &health, .12f);
    assert(boss.state == BS07_TURN_OUT && boss.facing == -1);
    bs07_update(&boss, &player, NULL, NULL, &health, .09f);
    assert(boss.state != BS07_TURN_OUT && boss.facing == -1);

    for (int runaway = 0; runaway < 2; runaway++) {
        bs07_init(&boss, 0, arena, 2500, NULL);
        boss.facing = 1;
        boss.runaway = runaway;
        boss.d7.freeze_t = 1;
        bs05_state(&boss, BS07_SLIDE_APPROACH);
        player.y = 2581;
        bs07_update(&boss, &player, NULL, NULL, &health, .1f);
        assert(boss.state == BS07_SLIDE_APPROACH && boss.y == 2600 && boss.vy == 1000);
        player.y = 2680;
        player.z = 602;
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.state == BS07_SLIDE_APPROACH);
        player.z = 601;
        bs07_update(&boss, &player, NULL, NULL, &health, .01f);
        assert(boss.state == BS07_SLIDE_HERALD && boss.d7.slide_start_y == 2600);
        boss.d7.freeze_t = 0;
        player.z = 100;
        player.health = 20;
        player.hurt_time = player.invincible = 0;
        bs07_update(&boss, &player, NULL, NULL, &health, .01f);
        assert(boss.state == BS07_SLIDE_HERALD && boss.y > 2600 && boss.vy == 1090 && player.health == 17);
        for (int i = 0; i < 100 && bs07_sliding(&boss); i++)
            bs07_update(&boss, &player, NULL, NULL, &health, .01f);
        const float distance = runaway ? 900 : 700;
        assert(boss.state == BS07_RECOVER && boss.brandish_recover_state == BS07_SLIDE);
        assert(boss.y - 2600 >= distance && boss.y - 2600 <= distance + 18);
    }

    bs07_init(&boss, 0, arena, 2500, NULL);
    boss.facing = 1;
    boss.d7.slide_start_y = boss.y;
    bs05_state(&boss, BS07_SLIDE_HERALD);
    bs07_update(&boss, &player, &grid, &level, &health, .01f);
    assert(boss.state == BS07_RECOVER && boss.brandish_recover_state == BS07_SLIDE && boss.y == 2500);
}

static void brandish_ground_spin(void) {
    const float arena[4] = {0, 100, 5000, 2148};
    const float walls[][4] = {{2560, 100, 2570, 300}};
    const CollisionGrid grid = {.boxes=walls, .box_count=1};
    const Level level = {0};
    Player player = {.y=4500, .z=100, .health=20};
    BossBs05 boss;
    int health = BS07_HEALTH;
    bs07_init(&boss, 0, arena, 2500, NULL);
    boss.facing = 1;
    boss.vy = 800;
    boss.target_y = 3500;
    bs05_state(&boss, BS07_CUT);
    bs07_update(&boss, &player, NULL, NULL, &health, .2f);
    assert(boss.state == BS07_MOVE && boss.y == 2660 && boss.vy == 800 && boss.target_y == 3500);
    player.shots[0] = (Shot){.active=1, .pos={0, boss.y + 100, boss.z + 65}};
    bs07_update(&boss, &player, NULL, NULL, &health, .1f);
    assert(boss.state == BS07_MOVE);
    player.shots[0].pos[1] = boss.y + 100;
    bs07_update(&boss, &player, NULL, NULL, &health, .1f);
    assert(boss.state == BS07_CUT && boss.target_y == 3760);
    player.shots[0].active = 0;

    for (int runaway = 0; runaway < 2; runaway++) {
        for (int wall = 0; wall < 2; wall++) {
            bs07_init(&boss, 0, arena, 2500, NULL);
            boss.facing = 1;
            boss.runaway = runaway;
            boss.vy = 800;
            boss.target_y = wall ? 2508 : 3500;
            boss.y = wall ? 2500 : 3496;
            bs05_state(&boss, BS07_CUT);
            bs07_update(&boss, &player, wall ? &grid : NULL, wall ? &level : NULL, &health, .01f);
            assert(boss.state == (runaway ? BS07_RECOVER : wall ? BS07_TURN_IN : BS05_WAIT));
            assert(boss.vy == 0);
        }
    }
}

static void brandish_kick_back(void) {
    const float arena[4] = {0, 100, 5000, 2148};
    const float walls[][4] = {{2560, 100, 2570, 300}};
    const CollisionGrid grid = {.boxes=walls, .box_count=1};
    const Level level = {0};
    BossBs05 boss;
    int health = BS07_HEALTH;
    Player player = {.z=100, .health=20};
    for (int facing = -1; facing <= 1; facing += 2) {
        bs07_init(&boss, 0, arena, 2500, NULL);
        boss.facing = facing;
        boss.z = 101;
        player.y = boss.y + 128 * facing;
        bs07_begin_kick(&boss, &player);
        boss.state_t = .25f;
        boss.vy = 1200 * facing;
        boss.vz = -1200;
        bs07_update(&boss, &player, NULL, NULL, &health, .01f);
        assert(boss.state == BS07_KICK_BACK && boss.z == 100);
        assert(boss.vy == -450 * facing && boss.vz == 1500);
        const float impact_y = boss.y;
        for (int i = 0; i < 15; i++) bs07_update(&boss, &player, NULL, NULL, &health, .01f);
        assert(boss.state == BS07_KICK_BACK && boss.z > 100 && boss.vz > 0);
        assert(fabsf(boss.y - (impact_y - 67.5f * facing)) < .01f);
        for (int i = 0; i < 100 && boss.state == BS07_KICK_BACK; i++)
            bs07_update(&boss, &player, NULL, NULL, &health, .01f);
        assert(boss.state == BS07_RECOVER && boss.z == 100 && boss.vz == 0 && boss.vy == 0);
        assert(boss.brandish_recover_state == BS07_KICK && boss.brandish_return_t == .433333f);
    }

    bs07_init(&boss, 0, arena, 2500, NULL);
    boss.facing = 1;
    boss.z = 101;
    player.y = boss.y + 128;
    bs07_begin_kick(&boss, &player);
    boss.state_t = .25f;
    boss.vy = 1200;
    boss.vz = -1200;
    bs07_update(&boss, &player, &grid, &level, &health, .01f);
    assert(boss.state == BS07_FALL && boss.y == 2500 && boss.vy == 0);
}

static void brandish_collision_states(void) {
    const float arena[4] = {0, 100, 5000, 2148};
    const Shot bullet = {.active=1, .swept=1, .previous_y=2400, .pos={0, 2480, 165}, .dir=1};
    BossBs05 boss;
    Player player = {0};
    for (int state = BS07_SLIDE_HERALD; state <= BS07_SLIDE; state++) {
        bs07_init(&boss, 0, arena, 2500, NULL);
        bs05_state(&boss, state);
        player.shots[0] = bullet;
        bs07_shots(&boss, &player);
        assert(player.shots[0].active && boss.weaken == 0);
        player.shots[0].pos[2] = 110;
        bs07_shots(&boss, &player);
        assert(!player.shots[0].active && boss.weaken == 4);
    }

    const int states[] = {BS07_RUNAWAY_HERALD, BS07_RUNAWAY_UP, BS07_RUNAWAY_RETURN,
                          BS07_REPAIR_HERALD, BS07_REPAIR, BS07_REPAIR_RETURN,
                          BS07_SPECIAL_HERALD, BS07_SPECIAL_JUMP};
    for (unsigned i = 0; i < sizeof(states) / sizeof(states[0]); i++) {
        bs07_init(&boss, 0, arena, 2500, NULL);
        bs05_state(&boss, states[i]);
        boss.d7.special_setup = i >= 3;
        player.shots[0] = bullet;
        player.shots[0].pos[1] = 2400;
        bs07_shots(&boss, &player);
        assert(player.shots[0].active && !player.shots[0].refracted && boss.weaken == 0);
        player.shots[0] = bullet;
        bs07_shots(&boss, &player);
        assert(player.shots[0].active && player.shots[0].refracted && boss.weaken == 0);
    }
    player.shots[0] = (Shot){.active=1, .kind=SHOT_BLAST, .pos={0, 2500, 165}, .extent={200, 200}};
    bs07_shots(&boss, &player);
    assert(player.shots[0].active && !player.shots[0].boss_hit && boss.weaken == 0);
    boss.brandish_weak = 1;
    player.shots[0] = bullet;
    bs07_shots(&boss, &player);
    assert(!player.shots[0].active && !player.shots[0].refracted);
    boss.brandish_weak = 0;

    player = (Player){.y=2440, .z=100, .facing=1, .grounded=1, .weapon=PLAYER_WEAPON_MIC};
    player.attack.state = TACKLE_DRIVE;
    player.attack.front = 1;
    bs07_melee(&boss, &player);
    assert(player.attack.state == TACKLE_BUMP && boss.weaken == 0 && boss.sword_health == 60);
    boss.d7.special_setup = 0;
    bs05_state(&boss, BS07_SPECIAL);
    player.shots[0] = bullet;
    bs07_shots(&boss, &player);
    assert(player.shots[0].active && !player.shots[0].refracted);
    bs05_state(&boss, BS07_REPAIR_HERALD);
    bs07_shots(&boss, &player);
    assert(!player.shots[0].active && boss.weaken == 4);
}

static void brandish_special_geometry(void) {
    const float floor = 138;
    const float arena[4] = {BS07_ARENA_Y0, floor, BS07_ARENA_Y1, floor + 2048};
    BossBs05 boss;
    bs07_init(&boss, 12, arena, BS07_SPAWN_Y, NULL);
    boss.d7.move_y[0] = BS07_MOVE_Y0;
    boss.d7.move_y[1] = BS07_MOVE_Y1;
    boss.arena[1] += 30;  /* a local floor probe must not move any of the authored pass endpoints */
    bs07_special_limits(&boss);
    const float left = 79168.28f, right = 81486.89f;
    const float low = floor - 73.564f, high = floor + 843.564f;
    const float top = floor + 1170, bottom = floor - 400;
    Player player = {.y=80200, .z=floor, .health=20};
    const float expected[7][4] = {{80200, top, 80200, bottom}, {left, floor + 107, right, floor + 107},
                                  {right, low, left, high}, {80300, bottom, 80300, top},
                                  {right, high, left, low}, {80400, top, 80400, bottom},
                                  {right, floor + 195, left, floor + 195}};
    bs05_state(&boss, BS07_SPECIAL);
    for (int i = 0; i < 7; i++) {
        boss.d7.special_index = i;
        if (i == 3 || i == 5) player.y += 100;
        bs07_special_pass(&boss, &player);
        const Bs07Slash *slash = &boss.d7.slashes[i];
        assert(fabsf(slash->from[0] - expected[i][0]) < .02f && fabsf(slash->from[1] - expected[i][1]) < .02f);
        assert(fabsf(slash->to[0] - expected[i][2]) < .02f && fabsf(slash->to[1] - expected[i][3]) < .02f);
        assert(boss.y == BS07_SPAWN_Y && boss.z == floor);
    }
    boss.d7.special_index = 0;
    player.y = 80200;
    bs07_special_pass(&boss, &player);
    player.y = 80400;
    int health = BS07_HEALTH;
    bs07_update(&boss, &player, NULL, NULL, &health, .4f);
    assert(boss.y == BS07_SPAWN_Y && boss.z == floor);
    bs07_update(&boss, &player, NULL, NULL, &health, .35f);
    assert(boss.y == 80200 && fabsf(boss.z - (top + bottom) * .5f) < .001f);
    bs07_update(&boss, &player, NULL, NULL, &health, .351f);
    assert(boss.d7.special_index == 1 && boss.y == 80200 && boss.z == bottom);

    boss.d7.special_index = 6;
    bs07_special_pass(&boss, &player);
    bs07_update(&boss, &player, NULL, NULL, &health, .39f);
    assert(boss.state == BS07_SPECIAL_END && boss.z == top);
    assert(boss.y == BS07_MOVE_Y0 || boss.y == BS07_MOVE_Y1);
    bs07_update(&boss, &player, NULL, NULL, &health, .39f);
    assert(boss.state == BS07_SPECIAL_END && boss.z == top);
    bs07_update(&boss, &player, NULL, NULL, &health, .02f);
    assert(boss.state == BS07_FALL && boss.z == top);
    bs07_update(&boss, &player, NULL, NULL, &health, .02f);
    assert(boss.z < top);
}

static void brandish_special_release(void) {
    const float arena[4] = {0, 100, 5000, 2148};
    const float release[5] = {1.100f, 1.950f, 2.650f, 3.420f, 4.190f};
    const int first[5] = {0, 1, 2, 3, 5}, last[5] = {0, 1, 2, 4, 6};
    const int shake[5] = {3, 2, 1, 4, 4};
    BossBs05 boss;
    Player player = {.y=2500, .z=100, .health=20, .invincible=100};
    int health = BS07_HEALTH;
    bs07_init(&boss, 0, arena, 2500, NULL);
    bs05_state(&boss, BS07_SPECIAL);
    bs07_special_limits(&boss);
    bs07_special_pass(&boss, &player);
    float elapsed = 0;
    for (int group = 0; group < 5; group++) {
        bs07_update(&boss, &player, NULL, NULL, &health, release[group] - elapsed - .001f);
        assert(boss.d7.slashes[first[group]].state == 1 && boss.d7.special_cues == group);
        bs07_update(&boss, &player, NULL, NULL, &health, .003f);
        elapsed = release[group] + .002f;
        assert(boss.d7.special_cues == group + 1 && boss.d7.special_shake == shake[group]);
        float camera[3] = {0};
        bs07_special_camera(&boss, camera);
        assert(camera[0] == 0 && camera[1] > 0 && camera[2] > 0);
        assert(fabsf(camera[1] * (group == 0 ? 2 : 1) - camera[2] * (group == 1 ? 2 : 1)) < .00001f);
        for (int i = first[group]; i <= last[group]; i++) {
            assert(boss.d7.slashes[i].state == 2);
            assert(fabsf(boss.d7.slashes[i].t - .002f) < .00001f);
        }
    }
    assert(boss.state == BS07_SPECIAL_END);
    bs07_update(&boss, &player, NULL, NULL, &health, .1f);
    assert(boss.d7.slashes[5].state == 2 && boss.d7.slashes[6].state == 2);
    bs07_update(&boss, &player, NULL, NULL, &health, .21f);
    assert(boss.d7.slashes[5].state == 3 && boss.d7.slashes[6].state == 3);
    bs07_update(&boss, &player, NULL, NULL, &health, .3f);
    float camera[3] = {0};
    bs07_special_camera(&boss, camera);
    assert(camera[1] == 0 && camera[2] == 0);
}

static void brandish_special_setup(void) {
    const float arena[4] = {0, 100, 5000, 2148};
    BossBs05 boss;
    Player player = {.y=3600, .z=100, .health=20};
    int health = BS07_HEALTH / 2;
    bs07_init(&boss, 0, arena, 2500, NULL);
    boss.sword_broken = 1;
    bs07_begin_action(&boss, &player, health);
    assert(boss.d7.special_setup && boss.state == BS07_REPAIR_HERALD);
    bs07_update(&boss, &player, NULL, NULL, &health, .166667f);
    bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 3 + .4f);
    assert(boss.state == BS07_REPAIR_RETURN && !boss.sword_broken);
    bs07_update(&boss, &player, NULL, NULL, &health, .21f);
    assert(boss.state == BS07_REPAIR_RETURN);
    bs07_update(&boss, &player, NULL, NULL, &health, .01f);
    assert(boss.state == BS07_RUNAWAY_HERALD);
    bs07_update(&boss, &player, NULL, NULL, &health, .55f);
    bs07_update(&boss, &player, NULL, NULL, &health, .25f);
    assert(boss.state == BS07_RUNAWAY_UP && boss.z == 100 && boss.runaway);
    bs07_update(&boss, &player, NULL, NULL, &health, .25f);
    assert(boss.state == BS07_RUNAWAY_RETURN && boss.z == 100);
    bs07_update(&boss, &player, NULL, NULL, &health, .67f);
    assert(boss.state == BS07_RUNAWAY_RETURN && boss.z == 100);
    bs07_update(&boss, &player, NULL, NULL, &health, .02f);
    assert(boss.state == BS07_SPECIAL_HERALD && boss.z == 100 && !boss.d7.posture_cue);
    bs07_update(&boss, &player, NULL, NULL, &health, .34f);
    assert(!boss.d7.posture_cue);
    bs07_update(&boss, &player, NULL, NULL, &health, .02f);
    assert(boss.d7.posture_cue);
    boss.d7.posture_cue = 0;
    bs07_update(&boss, &player, NULL, NULL, &health, .2f);
    assert(!boss.d7.posture_cue && boss.d7.special_setup);
}

static void brandish(const char *path) {
    brandish_movement_bounds();
    brandish_special_setup();
    brandish_special_release();
    brandish_special_geometry();
    brandish_slide();
    brandish_ground_spin();
    brandish_kick_back();
    brandish_collision_states();
    {
        assert(boss_scaled_damage(12, .3f) == 3);
        assert(boss_scaled_damage(4, .1f) == 1);
        assert(boss_scaled_damage(0, .5f) == 0);
        const float arena[4] = {0, 100, 5000, 2148};
        BossBs05 boss;
        Player player = {.y=2400, .z=100, .previous_y=2400, .previous_z=100, .facing=1, .health=20};
        int health = 400;
        bs07_init(&boss, 0, arena, 2500, NULL);
        bs05_state(&boss, BS05_WAIT);
        player.character = PLAYER_RAY;
        player.weapon = PLAYER_WEAPON_PYRO;
        player.weapon_energy[PLAYER_WEAPON_PYRO] = 20;
        player.attack.state = ATTACK_CLAW;
        bs07_melee(&boss, &player);
        assert(boss.weaken == 4);
        assert(player.weapon_energy[PLAYER_WEAPON_PYRO] == 0);
        bs07_shots(&boss, &player);
        assert(boss.weaken == 8);
        bs07_shots(&boss, &player);
        assert(boss.weaken == 8);
        memset(player.shots, 0, sizeof(player.shots));
        player.character = PLAYER_BECK;
        memset(&player.attack, 0, sizeof(player.attack));
        boss.weaken = boss.invincible = 0;
        player.weapon = PLAYER_WEAPON_BRANDISH;
        player.attack.state = ATTACK_SLASH;
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.weaken == 3 && boss.sword_health == 60 && boss.invincible == .1f);
        player.attack.state = TACKLE_NONE;
        boss.weaken = boss.invincible = 0;
        player.shots[0] = (Shot){.active=1, .swept=1, .previous_y=2300, .pos={0,2500,175}, .dir=1};
        player.shots[1] = player.shots[0];
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.weaken == 4);
        player.shots[1].active = 0;
        boss.invincible = 0;
        boss.weaken = 100;
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.brandish_weak && bs05_weak(&boss));
        bs05_state(&boss, BS07_CUT);
        player.shots[0] = (Shot){.active=1, .powered=1, .swept=1, .previous_y=2300, .pos={0,2500,175}, .dir=1};
        bs07_shots(&boss, &player);
        assert(player.shots[0].active && boss.weaken == 100);
        bs07_init(&boss, 0, arena, 2500, NULL);
        boss.runaway = 1;
        bs05_state(&boss, BS07_MOVE);
        boss.target_y = 3500;
        memset(player.shots, 0, sizeof(player.shots));
        bs07_update(&boss, &player, NULL, NULL, &health, .2f);
        assert(boss.state == BS07_CUT && boss.vy == -800);
        boss.facing = 1;
        boss.target_y = 4500;
        boss.y = 2500;
        boss.vy = 0;
        bs07_update(&boss, &player, NULL, NULL, &health, .4f);
        assert(boss.vy == 1200);
        boss.brandish_weak = 1;
        boss.weaken = 100;
        boss.brandish_heal_t = 3;
        bs07_update(&boss, &player, NULL, NULL, &health, .01f);
        assert(boss.vy == 900);
        bs07_init(&boss, 0, arena, 2500, NULL);
        boss.runaway = 1;
        boss.jump_near = 1;
        bs07_begin_jump(&boss);
        boss.target_y = boss.y;
        player.y = boss.y;
        player.z = 100;
        bs07_update(&boss, &player, NULL, NULL, &health, .2f);
        assert(boss.state == BS07_JUMP);
        bs07_update(&boss, &player, NULL, NULL, &health, .01f);
        assert(boss.state == BS07_FALL_CUT && boss.jump_t > .2f);
        bs07_init(&boss, 0, arena, 2500, NULL);
        boss.d7.freeze_t = 10;
        bs07_begin_jump(&boss);
        assert(boss.d7.jump_duration == .75f && (boss.jump_height == 307.5f || boss.jump_height == 384));
        bs07_update(&boss, &player, NULL, NULL, &health, .75f);
        assert(boss.state == BS07_RECOVER && boss.z == 100);
        bs07_init(&boss, 0, arena, 2500, NULL);
        bs07_special_limits(&boss);
        boss.d7.special_index = 3;
        bs05_state(&boss, BS07_SPECIAL);
        bs07_special_pass(&boss, &player);
        bs07_update(&boss, &player, NULL, NULL, &health, .385f);
        assert(boss.d7.special_index == 4 && boss.d7.slashes[3].state == 1);
        bs07_update(&boss, &player, NULL, NULL, &health, .385f);
        assert(boss.d7.special_index == 5 && boss.d7.slashes[3].state == 2 && boss.d7.slashes[4].state == 2);
        bs07_init(&boss, 0, arena, 2500, NULL);
        Bs07Slash *slash = &boss.d7.slashes[0];
        slash->from[0] = slash->to[0] = 2500;
        slash->from[1] = 0;
        slash->to[1] = 2000;
        slash->state = 2;
        player.y = 2430;
        player.health = 20;
        player.invincible = 0;
        bs07_slashes(&boss, &player, .02f);
        assert(player.health == 20);
        bs07_slashes(&boss, &player, .01f);
        assert(player.health == 16);
        player.health = 20;
        player.hurt_time = player.invincible = 0;
        player.y = 2500;
        bs07_slashes(&boss, &player, .05f);
        assert(player.health == 20 && slash->state == 2);
        player.y = 2450;
        bs07_slashes(&boss, &player, .07f);
        assert(player.health == 16 && slash->state == 2);
        player.health = 20;
        player.hurt_time = player.invincible = 0;
        player.y = 2500;
        bs07_slashes(&boss, &player, .158f);
        assert(player.health == 20 && slash->state == 3);
    }
    {
        BossBs05 boss;
        const float arena[4] = {0, 100, 5000, 2148};
        Player player = {.y=3500, .z=100, .health=20};
        int health = BS07_HEALTH;
        bs07_init(&boss, 0, arena, 2500, NULL);
        boss.weaken = 10;
        bs07_begin_action(&boss, &player, health);
        assert(boss.state == BS07_RUNAWAY_HERALD && !boss.runaway && !boss.ex_mode);
        player.shots[0] = (Shot){.active=1, .swept=1, .dir=1, .previous_y=2300, .pos={0,2500,175}};
        bs07_shots(&boss, &player);
        assert(boss.weaken == 10);
        player.shots[0].active = 0;
        bs07_update(&boss, &player, NULL, NULL, &health, .55f);
        assert(boss.runaway && boss.state == BS07_RUNAWAY_UP);
        bs07_update(&boss, &player, NULL, NULL, &health, .5f);
        assert(boss.state == BS07_RUNAWAY_RETURN && boss.z == 100);
        bs07_update(&boss, &player, NULL, NULL, &health, .65f);
        assert(boss.state == BS05_WAIT && boss.z == 100 && boss.runaway);
        boss.weaken = 100;
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.state == BS05_WAIT && boss.brandish_weak && boss.runaway);
        boss.weaken = 0;
        boss.brandish_weak = 0;
        bs07_begin_action(&boss, &player, 200);
        assert(boss.state == BS07_SPECIAL_HERALD && boss.ex_mode);
        int weights[2][3] = {{0}};
        for (int near = 0; near < 2; near++)
            for (unsigned choice = 0; choice < 16; choice++) weights[near][bs07_runaway_pattern(near, choice)]++;
        assert(weights[0][0] == 4 && weights[0][2] == 12);
        assert(weights[1][0] == 7 && weights[1][1] == 5 && weights[1][2] == 4);
    }
    {
        Player player;
        Level level;
        fixture(&player, &level, 96920);
        const float arena[4] = {95000, 0, 98000, 2000};
        BossBs05 boss;
        bs07_init(&boss, 0, arena, 97000, NULL);
        bs05_state(&boss, BS05_WAIT);
        player_set_weapons(&player, 1u << PLAYER_WEAPON_MIC);
        assert(player_select_weapon(&player, PLAYER_WEAPON_MIC));
        player.attack.state = TACKLE_DRIVE;
        player.attack.front = 1;
        player.invincible = 100;
        int health = BS07_HEALTH;
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.sword_health == 40 && boss.weaken == 20 && !boss.sword_broken);
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.sword_health == 40 && boss.weaken == 20);
        player.attack.boss_hit = 0;
        bs07_update(&boss, &player, NULL, NULL, &health, .1f);
        assert(boss.sword_health == 20 && boss.weaken == 40 && !boss.sword_broken);
        player.attack.boss_hit = 0;
        bs07_update(&boss, &player, NULL, NULL, &health, .1f);
        assert(boss.sword_broken && boss.sword_health == 0 && boss.state == BS07_RESORPTION && boss.weaken == 60);
        player.dashing = 1;
        assert(!bs07_update(&boss, &player, NULL, NULL, &health, 0));
        assert(health == 400 && boss.sword_broken && !boss.brandish_weak);
        player.dashing = 0;
        player.attack.state = TACKLE_NONE;
        bs07_update(&boss, &player, NULL, NULL, &health, 1);
        assert(boss.state == BS05_WAIT);
        bs07_update(&boss, &player, NULL, NULL, &health, 10);
        assert(boss.state == BS07_REPAIR_HERALD && boss.sword_broken);
        bs07_update(&boss, &player, NULL, NULL, &health, .166667f);
        assert(boss.state == BS07_REPAIR);
        bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 3 + .4f);
        assert(boss.state == BS07_REPAIR_RETURN && !boss.sword_broken && boss.sword_health == 60);
        bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 6);
        assert(boss.state == BS05_WAIT);
        player_free(&player);
    }
    BossBs05 jump;
    const float jump_arena[4] = {0, 100, 5000, 2148};
    Player jump_player = {.y=2500, .z=100, .health=20};
    int jump_health = BS07_HEALTH;
    bs07_init(&jump, 0, jump_arena, 2500, NULL);
    jump.facing = 1;
    bs07_begin_jump(&jump);
    assert(jump.jump_height == 410 || jump.jump_height == 512);
    const float peak = jump.jump_height;
    const float destination = jump.target_y;
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .25f);
    assert(fabsf(jump.z - (100 + peak * .75f)) < .001f);
    assert(fabsf(jump.y - (2500 + (destination - 2500) * .25f)) < .001f);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .25f);
    assert(jump.state == BS07_JUMP && fabsf(jump.z - 100 - peak) < .001f);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .5f);
    assert(jump.state == BS07_RECOVER && jump.y == destination && jump.z == 100);
    bs07_init(&jump, 0, jump_arena, 2500, NULL);
    jump.facing = 1;
    jump.swoop_check = 1;
    bs07_begin_jump(&jump);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .5f);
    assert(jump.state == BS07_KICK && !jump.swoop_check);
    bs07_init(&jump, 0, jump_arena, 2500, NULL);
    jump.facing = 1;
    bs07_begin_jump(&jump);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .25f);
    const float reaction_height = jump.jump_height;
    jump_player.shots[0] = (Shot){.active=1, .swept=1, .previous_y=jump.y - 100,
                                  .pos={0, jump.y, jump.z + 65}, .dir=1};
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .25f);
    assert(jump.state == BS07_AERIAL_CUT && jump.jump_t == .5f && jump.weaken == 0);
    assert(fabsf(jump.z - 100 - reaction_height) < .001f);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .5f);
    assert(jump.state == BS07_RECOVER && jump.z == 100);
    bs05_state(&jump, BS07_MOVE);
    jump.facing = 1;
    jump.y = 2500;
    jump.target_y = 3500;
    jump_player.shots[0] = (Shot){.active=1, .pos={0, jump.y + 100, jump.z + 65}};
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .01f);
    assert(jump.state == BS07_MOVE);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .19f);
    assert(jump.state == BS07_CUT);
    bs05_state(&jump, BS07_CUT);
    jump.d7.reflect_count = 0;
    jump_player.shots[0] = (Shot){.active=1, .swept=1, .previous_y=jump.y-300,
                                  .pos={0, jump.y-100, jump.z + 65}, .dir=1};
    bs07_shots(&jump, &jump_player);
    /* MN9Shell_Spw09Buster.HitTouched: refracted up and back, harmless, LifeSpan .5 */
    assert(jump_player.shots[0].active && jump_player.shots[0].refracted && jump.weaken == 0);
    assert(jump_player.shots[0].dir == -1 && fabsf(jump_player.shots[0].pitch - .78539816f) < 1e-5f);
    assert(jump_player.shots[0].speed == 1000 && jump_player.shots[0].life == .5f && !jump_player.shots[0].swept);
    assert(jump.d7.reflect_count == 1 && player_shot_inert(&jump_player.shots[0]));
    bs07_shots(&jump, &jump_player);
    assert(jump.d7.reflect_count == 1 && jump.weaken == 0);
    jump.d7.reflect_count = 0;
    jump_player.shots[0] = (Shot){.active=1, .powered=1, .swept=1, .previous_y=jump.y-300,
                                  .pos={0, jump.y-100, jump.z + 65}, .dir=1};
    bs07_shots(&jump, &jump_player);
    assert(jump_player.shots[0].active && jump_player.shots[0].refracted && jump.weaken == 0);
    /* moving away from Brandish: CheckHitPlayerShellBox ignores it */
    jump_player.shots[0] = (Shot){.active=1, .swept=1, .previous_y=jump.y+50,
                                  .pos={0, jump.y+100, jump.z + 65}, .dir=1};
    bs07_shots(&jump, &jump_player);
    assert(jump_player.shots[0].active && !jump_player.shots[0].refracted);
    /* outside the 230 x 130 region */
    jump_player.shots[0] = (Shot){.active=1, .swept=1, .previous_y=jump.y-320,
                                  .pos={0, jump.y-300, jump.z + 65}, .dir=1};
    bs07_shots(&jump, &jump_player);
    assert(jump_player.shots[0].active && !jump_player.shots[0].refracted);
    /* freeze bullets shut down, ricochets glance off, bZoneHit blasts pass without damage */
    jump_player.shots[0] = (Shot){.active=1, .swept=1, .kind=SHOT_FREEZE, .previous_y=jump.y-150,
                                  .pos={0, jump.y-120, jump.z + 65}, .vel={1500, 0}, .dir=1};
    bs07_shots(&jump, &jump_player);
    assert(!jump_player.shots[0].active && jump.weaken == 0);
    jump_player.shots[0] = (Shot){.active=1, .swept=1, .kind=SHOT_RICOCHET, .previous_y=jump.y-150,
                                  .pos={0, jump.y-120, jump.z + 65}, .vel={2400, 0}, .dir=1};
    bs07_shots(&jump, &jump_player);
    assert(jump_player.shots[0].active && jump_player.shots[0].refracted && jump_player.shots[0].vel[0] < 0 &&
           jump_player.shots[0].vel[1] > 0);
    jump_player.shots[0] = (Shot){.active=1, .kind=SHOT_BLAST, .previous_y=jump.y, .pos={0, jump.y, jump.z + 65},
                                  .extent={200, 200}};
    bs07_shots(&jump, &jump_player);
    assert(jump_player.shots[0].active && jump.weaken == 0);
    memset(jump_player.shots, 0, sizeof(jump_player.shots));
    /* a driving Mic tackle bounces off the spin without touching the swords */
    jump_player.weapon = PLAYER_WEAPON_MIC;
    jump_player.attack.state = TACKLE_DRIVE;
    jump_player.attack.front = 1;
    jump_player.y = jump.y - 60;
    jump_player.z = jump.z;
    jump_player.facing = 1;
    jump_player.grounded = 1;
    jump_player.hurt_time = jump_player.dead_time = 0;
    const int sword_before = jump.sword_health;
    bs07_melee(&jump, &jump_player);
    assert(jump_player.attack.state == TACKLE_BUMP && jump_player.vy == -550 && jump_player.vz == 900);
    assert(jump.sword_health == sword_before && jump.weaken == 0);
    jump_player.weapon = PLAYER_WEAPON_BUSTER;
    jump_player.attack.state = TACKLE_NONE;
    jump_player.vy = jump_player.vz = 0;
    {
        /* CheckHitPlayerBox / Sphere against the player's centre; the slide's low Bs07Collision can be jumped. */
        const struct { int state; float dy, dz; int damage; } cases[] = {
            {BS07_CUT, 220, 0, 4}, {BS07_CUT, 240, 0, 0}, {BS07_CUT, 0, 140, 0},
            {BS07_AERIAL_CUT, 225, -15, 4}, {BS07_AERIAL_CUT, -215, -15, 0},
            {BS07_FALL_CUT, 90, -40, 4}, {BS07_FALL_CUT, -120, 0, 0},
            {BS07_SLIDE, 60, 0, 3}, {BS07_SLIDE, 60, 40, 0}, {BS07_MOVE, 60, 0, 3},
        };
        const float arena[4] = {0, 100, 5000, 2148};
        for (unsigned index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
            BossBs05 boss;
            int health = BS07_HEALTH;
            bs07_init(&boss, 0, arena, 2500, NULL);
            boss.facing = 1;
            boss.z = 600;
            boss.target_y = 4500;
            boss.jump_start[0] = boss.target_y = boss.y;
            boss.jump_start[1] = boss.z;
            boss.jump_height = 0;
            boss.d7.jump_duration = 1;
            boss.d7.slide_start_y = boss.y;
            bs05_state(&boss, cases[index].state);
            if (cases[index].state != BS07_AERIAL_CUT && cases[index].state != BS07_FALL_CUT) boss.target_y = 4500;
            Player player = {.y=boss.y + cases[index].dy, .z=boss.z + cases[index].dz, .health=20, .facing=-1};
            bs07_update(&boss, &player, NULL, NULL, &health, 0);
            assert(20 - player.health == cases[index].damage);
        }
    }
    jump.y = 2500;
    jump.z = 600;
    jump.facing = 1;
    jump_player.y = 3000;
    jump_player.z = 100;
    bs07_begin_kick(&jump, &jump_player);
    assert(fabsf(jump.attack_direction[0] - .70710678f) < .001f);
    assert(fabsf(jump.attack_direction[1] + .70710678f) < .001f);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .24f);
    assert(jump.vy == 0 && jump.vz == 0);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .01f);
    assert(fabsf(sqrtf(jump.vy * jump.vy + jump.vz * jump.vz) - 220) < .01f);
    jump_player.y = 1000;
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .01f);
    assert(jump.vy > 0);
    jump.y = 4899;
    jump.z = 1000;
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, .01f);
    assert(jump.state == BS07_FALL && jump.y == 4900);
    bs07_update(&jump, &jump_player, NULL, NULL, &jump_health, 2);
    assert(jump.state == BS07_RECOVER && jump.z == 100);
    int choices[2][3] = {{0}};
    for (int near = 0; near < 2; near++)
        for (unsigned choice = 0; choice < 16; choice++) choices[near][bs07_action_pattern(near, choice)]++;
    assert(choices[0][0] == 9 && choices[0][1] == 0 && choices[0][2] == 7);
    assert(choices[1][0] == 1 && choices[1][1] == 10 && choices[1][2] == 5);
    Player player;
    Level level;
    fixture(&player, &level, 96000);
    BossBs05 boss;
    const float arena[4] = {95000, 0, 98000, 2000};
    bs07_init(&boss, 0, arena, 97000, NULL);
    boss.state = BS05_WAIT;
    int health = BS07_HEALTH, states[BS07_STATE_COUNT] = {0};
    for (int near = 0; near < 2; near++) {
        player.y = boss.y - (near ? 100 : 512);
        boss.set = -1;
        boss.action = 0;
        for (int selection = 0; selection < 128; selection++) {
            bs07_begin_action(&boss, &player, health);
            assert(boss.action <= 2);
            if (!near) assert(boss.state != BS07_SLIDE_APPROACH);
        }
    }
    player.y = boss.y - 100;
    boss.state = BS05_WAIT;
    boss.state_t = 0;
    for (int frame = 0; frame < 3600; frame++) {
        bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 60);
        states[boss.state] = 1;
        assert(boss.y >= arena[0] && boss.y <= arena[2] && boss.z >= arena[1]);
    }
    assert(states[BS07_MOVE] && states[BS07_SLIDE] && states[BS07_JUMP]);
    health = 200;
    boss.state = BS05_WAIT;
    boss.state_t = 1;
    bs07_update(&boss, &player, NULL, NULL, &health, .01f);
    assert(boss.d7.special_setup && boss.intro_t == boss.fight_t + 30);
    int passes[7] = {0};
    for (int frame = 0; frame < 900; frame++) {
        bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 60);
        states[boss.state] = 1;
        if (boss.state == BS07_SPECIAL) passes[boss.d7.special_index] = 1;
    }
    assert(states[BS07_SPECIAL] && states[BS07_SPECIAL_JUMP] && states[BS07_SPECIAL_END]);
    for (int index = 0; index < 7; index++) assert(passes[index]);
    boss.state = BS05_WAIT;
    boss.state_t = 1;
    boss.fight_t = boss.intro_t;
    boss.shots = 4;
    bs07_update(&boss, &player, NULL, NULL, &health, .01f);
    assert(boss.state == BS07_SPECIAL_HERALD && boss.d7.special_index == 0);
    bs07_update(&boss, &player, NULL, NULL, &health, 1.12f);
    assert(boss.state == BS07_SPECIAL_JUMP);
    bs07_update(&boss, &player, NULL, NULL, &health, .5f);
    assert(boss.state == BS07_SPECIAL);
    bs07_update(&boss, &player, NULL, NULL, &health, .01f);
    assert(boss.state == BS07_SPECIAL);
    health = BS07_HEALTH;
    for (int round = 0; round < 4; round++) {
        boss.state = BS05_WAIT;
        boss.state_t = boss.invincible = boss.weaken = 0;
        boss.brandish_weak = 0;
        boss.shot_hits = 0;
        boss.z = 0;
        for (int hit = 0; hit < 25; hit++) {
            boss.invincible = 0;
            player.shots[0] = (Shot){.active=1, .swept=1, .dir=1, .previous_y=boss.y-200,
                                     .previous_z=75, .pos={0,boss.y,75}};
            bs07_update(&boss, &player, NULL, NULL, &health, 0);
        }
        assert(boss.state == BS05_WAIT && boss.brandish_weak && boss.weaken == 100);
        player.y = boss.y - 100;
        player.z = 0;
        player.dashing = 1;
        assert(bs07_update(&boss, &player, NULL, NULL, &health, 0));
        assert(health == 300 - round * 100 && boss.absorb_level >= 0);
        player.dashing = 0;
    }
    assert(boss.state == BS05_DYING);
    bs07_update(&boss, &player, NULL, NULL, &health, 3);
    assert(bs05_defeated(&boss));
    bs07_init(&boss, 0, arena, 97000, NULL);
    boss.state = BS05_WAIT;
    health = BS07_HEALTH;
    player.y = boss.y - 600;
    player.invincible = 100;
    for (int hit = 0; hit < 17; hit++) {
        boss.invincible = 0;
        player.shots[0].active = 0;
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        player.shots[0] = (Shot){.active=1, .powered=1, .swept=1, .dir=1, .previous_y=boss.y-200,
                                 .previous_z=75, .pos={0,boss.y,75}};
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.weaken == fminf(100, (hit + 1) * 6));
        bs07_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.weaken == fminf(100, (hit + 1) * 6));
    }
    assert(boss.state == BS05_WAIT && boss.brandish_weak && health == BS07_HEALTH);
    bs05_state(&boss, BS07_CUT);
    boss.target_y = boss.y + 700;
    boss.facing = 1;
    const float weak_start_y = boss.y;
    bs07_update(&boss, &player, NULL, NULL, &health, .1f);
    assert(boss.state == BS07_CUT && boss.y > weak_start_y && boss.brandish_weak);
    for (int frame = 0; frame < 175; frame++) bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 60);
    assert(boss.weaken == 80 && boss.brandish_weak);
    for (int frame = 0; frame < 60; frame++) bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 60);
    assert(boss.weaken == 60 && boss.brandish_weak);
    for (int frame = 0; frame < 180; frame++) bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 60);
    assert(boss.weaken == 0 && !boss.brandish_weak && health == BS07_HEALTH);
    bs05_state(&boss, BS07_JUMP);
    boss.jump_start[0] = boss.target_y = boss.y;
    boss.jump_start[1] = boss.z = 0;
    boss.jump_height = 410;
    boss.jump_t = 0;
    boss.sword_broken = 1;
    boss.invincible = 0;
    boss.shot_hits = 0;
    boss.weaken = 54;
    health = 55;
    player.shots[0] = (Shot){.active=1, .swept=1, .dir=1, .previous_y=boss.y-200, .pos={0,boss.y,75}};
    bs07_update(&boss, &player, NULL, NULL, &health, 0);
    assert(boss.brandish_weak && boss.weaken == 55 && boss.state == BS07_JUMP);
    player.y = boss.y;
    player.z = boss.z;
    player.dashing = 1;
    assert(bs07_update(&boss, &player, NULL, NULL, &health, 0));
    assert(health == 0 && boss.state == BS05_DYING && !boss.brandish_weak);
    /* BossBeforeDying: 0.125 s of game time at speed .1 (1.25 s real), then the kill room */
    assert(bs05_game_speed(&boss) == 0.1f);
    player.dashing = 0;
    for (int frame = 0; frame < 70; frame++)
        bs07_update(&boss, &player, NULL, NULL, &health, bs05_game_speed(&boss) / 60.0f);
    assert(boss.state == BS05_DYING);
    for (int frame = 0; frame < 10 && boss.state == BS05_DYING; frame++)
        bs07_update(&boss, &player, NULL, NULL, &health, bs05_game_speed(&boss) / 60.0f);
    assert(boss.state == BS05_DEAD && bs05_defeated(&boss) && bs05_game_speed(&boss) == 1.0f);
    player_free(&player);
    if (path) {
        Character character;
        char error[256];
        assert(character_load(&character, path, error, sizeof(error)) == 0);
        assert(character.extra_size >= 12 && !memcmp(character.extra, "MN9s", 4));
        {
            uint32_t count;
            memcpy(&count, character.extra+8, 4);
            const uint8_t *record = character.extra+12;
            const int card = character_clip(&character, "Bs07_Appearance2");
            int card_scales = 0;
            for (uint32_t i = 0; i < count; i++) {
                uint32_t header[3];
                memcpy(header, record, 12); record += 12;
                if ((int)header[0] == card) {
                    float last[3];
                    memcpy(last, record+(header[2]-1)*12, 12);
                    for (int axis = 0; axis < 3; axis++) assert(fabsf(last[axis]-1.15f) < .00001f);
                    card_scales++;
                }
                record += header[2]*12;
            }
            assert(card_scales == 2);
            float scaled[128][12], unscaled[128][12];
            AnimLayer layer = {card, .3f, 0};
            character_pose(&character, NULL, &layer, 1, NULL, 0, 0, scaled);
            const uint8_t *extra = character.extra;
            character.extra = NULL;
            character_pose(&character, NULL, &layer, 1, NULL, 0, 0, unscaled);
            character.extra = extra;
            int changed = 0;
            for (unsigned bone = 0; bone < character.bone_count; bone++)
                changed += memcmp(scaled[bone], unscaled[bone], sizeof(scaled[bone])) != 0;
            assert(changed >= 2);
        }
        const char *repair_clips[] = {"Bs07_RebornHerald", "Bs07_Reborn", "Bs07_RebornReturn"};
        for (unsigned index = 0; index < 3; index++) assert(character_clip(&character, repair_clips[index]) >= 0);
        unsigned sword_sections = 0;
        for (unsigned index = 0; index < character.section_count; index++) {
            const CharSection *section = &character.sections[index];
            if (!(section->flags & CHAR_ATTACHED_WEAPON)) continue;
            sword_sections++;
            assert(character_section_visible(section, 0, CHAR_BODY_NORMAL));
            assert(!character_section_visible(section, 0, CHAR_BODY_NORMAL | CHAR_WEAPON_HIDDEN));
        }
        assert(sword_sections > 0);
        static float pose[128][12];
        static LevelVertex vertices[16384];
        assert(character.bone_count <= 128 && character.vertex_count <= 16384);
        for (int state = 0; state < BS07_STATE_COUNT; state++) {
            if (!states[state] && state != BS05_WEAK && state != BS05_DEAD && state != BS05_INTRO) continue;
            boss.state = state;
            const char *name;
            float time, transform[12];
            int loop;
            assert(bs07_pose(&boss, &name, &time, &loop, transform));
            const int clip = character_clip(&character, name);
            assert(clip >= 0);
            const AnimLayer layer = {clip, .1f, loop};
            character_pose(&character, NULL, &layer, 1, NULL, 0, 0, pose);
            character_skin(&character, (const float (*)[12])pose, transform, NULL, vertices);
            float minimum = 1e30f, maximum = -1e30f;
            for (uint32_t vertex = 0; vertex < character.vertex_count; vertex++) {
                minimum = fminf(minimum, vertices[vertex].pos[2]);
                maximum = fmaxf(maximum, vertices[vertex].pos[2]);
            }
            assert(maximum - minimum < 500);
        }
        {
            /* Bs07_AnimTree's AnimNodeMirror: the card faces left by the mirrored pose, not a rotation alone. */
            assert(character.mirror);
            BossBs05 card = boss;
            card.state = BS05_INTRO;
            card.d7.appearing = 5;
            card.d7.card_skipped = 0;
            card.intro_t = 3;
            card.facing = -1;
            const char *name;
            float time, transform[12];
            int loop;
            assert(bs07_pose(&card, &name, &time, &loop, transform) && !strcmp(name, "Bs07_Appearance2"));
            assert(bs07_pose_mirrored(&card) && bs07_eye_pattern(&card) == 5 && transform[0] < -.99f);
            card.d7.card_skipped = 1;
            assert(bs07_eye_pattern(&card) == 0);
            card.facing = 1;
            assert(!bs07_pose_mirrored(&card));
            static float plain[128][12], mirrored[128][12];
            const AnimLayer layer = {character_clip(&character, name), time, loop};
            character_pose(&character, NULL, &layer, 1, NULL, 0, 0, plain);
            unsigned unscaled = 0;
            for (unsigned bone = 0; bone < character.bone_count; bone++) {
                if (!(character.bone_flags[bone] & BONE_UNSCALED)) continue;
                unscaled++;
                for (int row = 0; row < 3; row++) {
                    const float *r = plain[bone] + row * 3;
                    assert(fabsf(sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]) - 1) < .001f);
                }
            }
            assert(unscaled >= 2);
            memcpy(mirrored, plain, sizeof(plain));
            assert(character_mirror(&character, mirrored));
            static const float identity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
            float left[3], right[3];
            assert(character_socket(&character, "L_weapon", (const float (*)[12])mirrored, identity, left));
            assert(character_socket(&character, "R_weapon", (const float (*)[12])plain, identity, right));
            assert(fabsf(left[0] + right[0]) < .01f && fabsf(left[1] - right[1]) < .01f && fabsf(left[2] - right[2]) < .01f);
            assert(character_mirror(&character, mirrored));
            for (unsigned bone = 0; bone < character.bone_count; bone++)
                for (int k = 0; k < 12; k++) assert(fabsf(mirrored[bone][k] - plain[bone][k]) < .01f);
            unsigned eyes = 0;
            for (unsigned index = 0; index < character.section_count; index++)
                eyes += (character.sections[index].flags & CHAR_EYE) != 0;
            assert(eyes == 1);
        }
        character_free(&character);
    }
    puts("boss_bs07: ok");
}

static void brandish_finish(const char *directory) {
    {
        const float corners[2][2] = {{0,2},{960,542}};
        float first[2], last[2];
        boss_movie_corner(corners[0], 1 / tanf(65 * .008726646f), first);
        boss_movie_corner(corners[1], 1 / tanf(65 * .008726646f), last);
        assert(first[0] < 0 && last[0] > 960);
        assert(first[1] < -.5f && last[1] > 544.5f);
        const float centre[2] = {480,272};
        boss_movie_corner(centre, 2, first);
        assert(first[0] == 480 && first[1] == 272);
        const float left[4][2] = {{-20, 20}, {-1, 25}, {-2, 50}, {-25, 45}};
        const float crossing[4][2] = {{-20, 20}, {1, 25}, {-2, 50}, {-25, 45}};
        const float spanning[4][2] = {{-20, -20}, {980, -20}, {980, 560}, {-20, 560}};
        assert(!boss_movie_quad_visible(left, 960, 544));
        assert(boss_movie_quad_visible(crossing, 960, 544));
        assert(boss_movie_quad_visible(spanning, 960, 544));
    }
    BossBs05 boss;
    const float arena[4] = {79212, 128, 84212, 2176};
    Player player = {.y=BS07_SPAWN_Y, .z=128, .health=20, .dashing=1};
    int health = 400;
    bs07_init(&boss, 0, arena, player.y, NULL);
    bs05_start(&boss, NULL, NULL, NULL);
    boss.hold = 1;
    const int initial_health = player.health;
    int passes = 0, cut = 0;
    for (int frame = 0; frame < 180; frame++) {
        bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / 60);
        if (boss.d7.appearing == 1) passes |= 1 << boss.d7.special_index;
        cut |= boss.d7.appearance_cut;
    }
    assert(passes == 63 && cut && boss.d7.appearing == 5 && boss.d7.appearance_message);
    assert(boss.state == BS05_INTRO && boss.intro_t < 0 && boss.z == arena[1]);
    assert(player.health == initial_health && health == 400);
    for (int hz = 30; hz <= 120; hz *= 2) {
        for (int card = 0; card < 2; card++) {
            BossBs05 skip;
            bs07_init(&skip, 0, arena, BS07_SPAWN_Y, NULL);
            bs05_start(&skip, NULL, NULL, NULL);
            skip.intro_t = card ? 3 : -1;
            skip.d7.appearing = card ? 5 : 1;
            StageDialogueRun run;
            stage_dialogue_reset(&run, NULL, NULL, NULL);
            assert(highway_boss_skip(&skip, &run, NULL));
            assert(!highway_boss_skip(&skip, &run, NULL));
            assert(!bs05_showing_encounter(&skip));
            int hp = 400;
            Player idle = {.y=BS07_BECK_Y, .z=128, .health=20};
            for (int tick = 0; tick < hz+2; tick++) bs07_update(&skip, &idle, NULL, NULL, &hp, 1.0f/hz);
            assert(skip.state == BS05_WAIT && skip.y == BS07_SPAWN_Y && skip.facing == -1);
            assert(!skip.d7.appearance_message && !skip.d7.appearance_cut);
        }
    }
    {
        const char *clip;
        float time, model[12];
        int loop;
        boss.intro_t = .4f;
        assert(bs07_pose(&boss, &clip, &time, &loop, model));
        assert(strcmp(clip, "Bs07_Appearance1") == 0 && fabsf(time - .4f) < .0001f);
        boss.intro_t = 1.1f;
        assert(bs07_pose(&boss, &clip, &time, &loop, model));
        assert(strcmp(clip, "Bs07_Appearance2") == 0 && fabsf(time - .266667f) < .0001f);
        boss.intro_t = 2;
        assert(bs05_showing_encounter(&boss));
        boss.facing = -1;
        assert(bs07_pose(&boss, &clip, &time, &loop, model));
        assert(model[0] < -.999f && model[4] < -.999f && boss.facing == -1 && bs07_pose_mirrored(&boss));
        Camera camera = {.pos={-2272,80320,491}};
        const float sx = arena_boss_card_camera(STAGE_HIGHWAY, &boss, &camera);
        assert(fabsf(camera.pos[0] + 220.529541f) < .01f);
        assert(fabsf(camera.pos[1] - 80847.867188f) < .01f);
        assert(fabsf(camera.pos[2] - 185.274109f) < .01f);
        assert(fabsf(sx - 1 / tanf(65 * .008726646f)) < .0001f);
        boss.intro_t = 6.694338f;
        assert(!bs05_showing_encounter(&boss) && arena_boss_white(&boss) > .999f);
        assert(bs07_pose(&boss, &clip, &time, &loop, model));
        assert(model[0] < -.999f && model[4] < -.999f);
        boss.state = BS05_WAIT;
        assert(bs07_pose(&boss, &clip, &time, &loop, model));
        assert(model[0] < -.999f && boss.facing == -1);
    }
    bs07_init(&boss, 0, arena, player.y, NULL);
    boss.brandish_weak = 1;
    boss.brandish_heal_t = 3;
    boss.weaken = 100;
    bs05_state(&boss, BS07_CUT);
    assert(bs07_update(&boss, &player, NULL, NULL, &health, 0));
    assert(arena_boss_take_fine_play(&boss) == 1 && arena_boss_take_fine_play(&boss) == 0);
    boss.brandish_weak = 1;
    boss.weaken = 100;
    boss.z = player.z;
    boss.jump_start[0] = boss.target_y = boss.y;
    boss.jump_start[1] = boss.z;
    boss.jump_t = 0;
    bs05_state(&boss, BS07_AERIAL_CUT);
    assert(bs07_update(&boss, &player, NULL, NULL, &health, 0));
    assert(arena_boss_take_fine_play(&boss) == 1);
    assert(boss.d7.fine_done[0] && boss.d7.fine_done[1]);
    for (int first_clear = 0; first_clear < 2; first_clear++) {
        TutorialBoss finish = {0};
        boss.d7.end_scene = 0;
        arena_boss_finish(STAGE_HIGHWAY, &finish, &boss, NULL, &player, NULL, first_clear, NULL, NULL);
        assert(finish.defeat_scene && finish.scene_beck[0] == BS07_BECK_Y);
        assert(finish.finish_camera[0] == bs07_return_camera[0]);
        assert(finish.get_weapon == (first_clear ? PLAYER_WEAPON_BRANDISH : 0));
        finish.step = BOSS_DEFEAT;
        StageDialogueRun dialogue;
        stage_dialogue_reset(&dialogue, NULL, NULL, NULL);
        arena_boss_finish_update(STAGE_MILITARY_BASE, &finish, &boss, NULL, &dialogue);
        assert(boss.state == BS07_DEFEATED && boss.y == BS07_DEFEAT_Y && boss.d7.end_scene);
        assert(!boss.brandish_weak && !boss.runaway && finish.pos[2] == boss.z + 75);
        {
            const char *clip;
            float time, transform[12];
            int loop;
            boss.state_t = 1.2f;
            assert(bs07_pose(&boss, &clip, &time, &loop, transform));
            assert(!strcmp(clip, "Bs07_CollapseStart") && fabsf(time-.1f) < .0001f);
            boss.state_t = 1.433333f;
            bs07_update(&boss, &player, NULL, NULL, &health, .1f);
            assert(boss.state == BS05_DEAD);
            assert(bs07_pose(&boss, &clip, &time, &loop, transform));
            assert(!strcmp(clip, "Bs07_CollapseStay") && loop && fabsf(time-.1f) < .0001f);
        }
        finish.defeat_message = 1;
        arena_boss_finish_update(STAGE_MILITARY_BASE, &finish, &boss, NULL, &dialogue);
        assert(finish.defeat_message == 2);
        arena_boss_finish_update(STAGE_MILITARY_BASE, &finish, &boss, NULL, &dialogue);
        assert(finish.defeat_message == 3);
        if (first_clear) {
            for (int frame = 0; frame <= 600; frame++) {
                finish.step = BOSS_GET_WEAPON;
                finish.step_t = (float)frame / 60;
                Camera camera = {0};
                const float scale = tutorial_boss_camera(&finish, &camera);
                assert(fabsf(camera.pos[1] - BS07_BECK_Y) < 500);
                assert(camera.pos[0] <= -760 && camera.pos[0] >= -2724);
                View view;
                camera_view_fov(&camera, &view, scale);
                const float beck_center[3] = {boss.plane_x, BS07_BECK_Y, arena[1] + 64};
                assert(view_visible(&view, &camera, beck_center, 34));
            }
        }
    }
    if (directory) {
        char path[512], error[256];
        AudioBank bank;
        snprintf(path, sizeof(path), "%s/audio.bin", directory);
        assert(audio_load(&bank, path, error, sizeof(error)) == 0);
        for (int voice = 1; voice <= 17; voice++) {
            char name[32];
            snprintf(name, sizeof(name), "brand_%d", voice);
            assert(audio_find_cue(&bank, name) >= 0);
        }
        assert(audio_find_cue(&bank, "bs07_cut") >= 0 && audio_find_cue(&bank, "bs07_aura") >= 0);
        assert(audio_find_cue(&bank, "bs07_twirl") >= 0);
        audio_free(&bank);
        StageDialogue dialogue;
        snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
        assert(stage_dialogue_load(&dialogue, path) == 0);
        int defeated = 0;
        for (int index = 0; index < dialogue.message_count; index++)
            defeated += dialogue.messages[index].kind == DIALOGUE_DEFEATED;
        assert(defeated == 1);
        int card_message = -1;
        for (int index = 0; index < dialogue.message_count; index++)
            if (dialogue.messages[index].id == 13) card_message = index;
        assert(card_message >= 0 && dialogue.messages[card_message].kind == DIALOGUE_SCRIPTED);
        stage_dialogue_free(&dialogue);
        StartEffect image = {0}, banner = {0};
        snprintf(path, sizeof(path), "%s/spwimage.bin", directory);
        assert(start_effect_load(&image, path) == 0 && image.frame_count > 0);
        snprintf(path, sizeof(path), "%s/spwget.bin", directory);
        assert(start_effect_load(&banner, path) == 0 && banner.frame_count > 0);
        unsigned events = 0;
        for (unsigned frame = 0; frame < banner.frame_count; frame++) events |= banner.frames[frame].events;
        assert((events & 7) == 7);
        start_effect_free(&image);
        start_effect_free(&banner);
    }
}

/* Cryosphere's freezing builds its ice column under it, it lands on top; breaking the column drops it into the
   pratfall, and the spawned blocks are gone after a reset. */
static void cryosphere_audio(void) {
    static EffectWorld world;
    EffectLibrary library = {0};
    fx_world_init(&world, &library);
    BossBs05 boss = {.weak_fx = -1, .xel_fx = -1, .charge_fx = -1, .absorb_level = -1};
    int16_t pcm[8] = {1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000};
    AudioWave wave = {.pcm = pcm, .frames = 8, .channels = 1, .rate = AUDIO_RATE};
    AudioVariant loop = {.weight = 1, .layer_count = 1,
        .layers = {{.wave = 0, .volume = 1, .pitch_min = 1, .pitch_max = 1, .loop = 1}}};
    AudioVariant once = loop;
    once.layers[0].loop = 0;
    AudioCue cues[] = {
        {.name = "bs02_water", .variant_count = 1, .variants = &loop},
        {.name = "bs02_blizzard", .variant_count = 1, .variants = &loop},
        {.name = "bs02_voice0", .variant_count = 1, .variants = &once},
        {.name = "bs02_land", .variant_count = 1, .variants = &once},
        {.name = "bs02_hammer", .variant_count = 1, .variants = &once},
    };
    AudioBank bank = {.wave_count = 1, .waves = &wave, .cue_count = 5, .cues = cues};
    AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_cue_bank(&mixer, &bank);
    const int states[] = {BS02_HOVER, BS02_DASH, BS02_FREEZING, BS02_BREATH, BS05_WEAK,
                          BS02_HOVER, BS05_DYING, BS02_BREATH, BS05_DEAD,
                          BS02_HOVER, BS05_IDLE};
    const int expected_cue[] = {0, 0, -1, 1, -1, 0, -1, 1, -1, 0, -1};
    for (unsigned step = 0; step < sizeof(states) / sizeof(states[0]); step++) {
        boss.state = states[step];
        for (int frame = 0; frame < 120; frame++) {
            const uint32_t queued = mixer.head;
            bs02_effects(&boss, &world, &mixer);
            if (frame > 0) assert(mixer.head == queued);
            int16_t out[2];
            audio_mix(&mixer, out, 1);
            int active = 0;
            for (int voice = 0; voice < AUDIO_VOICES; voice++) {
                if (!mixer.voices[voice].pcm) continue;
                active++;
                assert(mixer.voices[voice].cue == AUDIO_BANK_CUE + expected_cue[step]);
            }
            assert(active == (expected_cue[step] >= 0));
        }
    }
    const int one_shots[] = {BS02_HOVER_HERALD, BS02_LAND, BS02_HIP_LAND, BS02_HAMMER_LAND};
    for (unsigned step = 0; step < sizeof(one_shots) / sizeof(one_shots[0]); step++) {
        boss.state = one_shots[step];
        const uint32_t queued = mixer.head;
        bs02_effects(&boss, &world, &mixer);
        assert(mixer.head == queued + 1);
        for (int frame = 0; frame < 120; frame++) {
            int16_t out[32];
            audio_mix(&mixer, out, 16);
            bs02_effects(&boss, &world, &mixer);
            assert(mixer.head == queued + 1);
        }
    }
    audio_shutdown(&mixer);
}

static void cryosphere_ice(void) {
    static const float floor_seg[][4] = {{54000, -3328, 57000, -3328}};
    static Player p;
    static Level lv;
    static Crates crates;
    static Enemies enemies;
    lv = (Level){0};
    lv.segments = floor_seg;
    lv.segment_count = 1;
    lv.spawn_count = 1;
    lv.spawns[0][1] = 55000;
    lv.spawns[0][2] = -3328;
    player_init(&p, &lv, NULL, 0);
    p.respawn_pending = 0;
    crates_setup(&crates, 51.6f, -48, 48, 0, 16, 8, NULL, 0);
    crates_attach(&crates, &p.grid);
    BossBs05 boss;
    bs02_init_stage(&boss, &p.grid, &lv, NULL);
    assert(boss.arena[1] == -3328);
    boss.crates = &crates;
    boss.grid = &p.grid;
    boss.y = 56000;
    boss.z = bs02_top(&boss, BS02_HOVER_HEIGHT);
    bs05_state(&boss, BS02_FREEZING);
    int health = BS02_HEALTH;
    for (int f = 0; f < 120 && boss.state != BS02_LAND; f++) bs02_update(&boss, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(boss.state == BS02_LAND && crates.count == BS02_ICE_BLOCKS && crates.placed == 0);
    assert(fabsf(boss.z - (boss.arena[1] + BS02_ICE_BLOCKS * BS02_ICE_HEIGHT)) < 1.0f);
    for (int k = 0; k < BS02_ICE_BLOCKS; k++) crates_break(&crates, &p.grid, boss.ice[k]);
    int prat = 0;
    for (int f = 0; f < 120 && !prat; f++) {
        bs02_update(&boss, &p, &enemies, NULL, &health, 1.0f / 60);
        prat = boss.state == BS02_HIP_LAND;
    }
    assert(prat && boss.z == boss.arena[1]);
    crates_reset(&crates);
    assert(crates.count == 0);
    for (int protected = 0; protected < 3; protected++) {
        p.y = boss.y;
        p.z = boss.arena[1] + (protected == 1 ? 224 : 0);
        p.frozen = protected == 1 ? .75f : 0;
        p.invincible = protected == 2 ? 2 : 0;
        const int before = p.health;
        boss.z = bs02_top(&boss, BS02_HOVER_HEIGHT);
        bs05_state(&boss, BS02_FREEZING);
        for (int frame = 0; frame < 60 && crates.count == 0; frame++)
            bs02_update(&boss, &p, &enemies, NULL, &health, 1.0f / 60);
        assert(crates.count > 0);
        float player[4];
        player_box(&p, player);
        for (int box = 0; box < p.grid.box_count; box++) {
            const float *solid = p.grid.boxes[box];
            assert(player[2] <= solid[0] || player[0] >= solid[2] ||
                   player[3] <= solid[1] || player[1] >= solid[3]);
        }
        assert(p.health == before);
        assert(protected == 2 ? p.frozen == 0 : p.frozen > 0);
        bs02_destroy_ice(&boss);
        crates_reset(&crates);
    }
}

/* Map07_Mine08's start scene: the demo drill rolls in under CameraActor_1, Seismic drops, catches and punches it away,
   turns to Beck; MS0018's end starts the ground beat; the card waits for the scene and the messages (hold). */
static void seismic_intro(void) {
    static const float floor_segments[][4] = {{42000, 580, 46500, 580}};
    Level lv = {0};
    lv.segments = floor_segments;
    lv.segment_count = 1;
    lv.spawn_count = 1;
    lv.spawns[0][1] = BS04_BECK_Y;
    lv.spawns[0][2] = 600;
    Player p;
    player_init(&p, &lv, NULL, 0);
    p.respawn_pending = 0;
    static Enemies enemies;
    static BossBs05 b;
    static StageDialogueRun run;
    int health = BS04_HEALTH;
    bs04_init_stage(&b, &p.grid, &lv, NULL);
    bs05_start(&b, NULL, NULL, NULL);
    assert(b.state == BS05_INTRO && b.facing == 1 && b.d4.beat_t < 0);
    {  /* The two inner Gm49 pillars wait for FieldChange; the other six are driven by the ground beat. */
        float m[12];
        assert(!bs04_pillar_model(&b, BS04_PILLARS, m));
        BossBs05 fallen = b;
        fallen.d4.fall_pillar = 1;
        fallen.d4.pillar_t = 5.0f;
        for (int i = 0; i < BS04_PILLARS; i++) {
            const float top = bs04_pillar_at[i][2] - BS04_PILLAR_HEIGHT;
            assert(bs04_pillar_model(&b, i, m) && m[11] == top);
            assert(bs04_pillar_model(&fallen, i, m) &&
                   fabsf(m[11] - (bs04_pillar_pair[i] < 0 ? b.arena[1] : top)) < 1e-3f);
        }
        /* A Boss Rush has no ground beat: the six stand on the floor from the start. */
        BossBs05 rush = {0};
        static TutorialBoss card;
        int rush_health = 0;
        boss_rush_ready(STAGE_XEL_MINE, &rush, &rush_health, &card, NULL, NULL, &p, NULL, &p.grid, &lv, NULL);
        for (int i = 0; i < BS04_PILLARS; i++)
            if (bs04_pillar_pair[i] >= 0)
                assert(bs04_pillar_model(&rush, i, m) && fabsf(m[11] - rush.arena[1]) < 1e-3f);
    }
    const char *clip;
    float time, model[12];
    int loop;
    float drill_y = 1e9f;
    Camera cam = {.pos = {-3000, 43300, 700}, .yaw = .1f, .pitch = .05f};
    for (int f = 0; f < 60 * 3; f++) {
        b.hold = 1;
        bs04_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
        assert(!bs04_pose(&b, &clip, &time, &loop, model));  /* not there before Bs04Entry */
        assert(bs04_drill_pose(&b, model, &time));
        assert(model[10] <= drill_y);
        drill_y = model[10];
    }
    assert(fabsf(drill_y - (BS04_DRILL_Y - 1376.035f / 3.0f)) < 20.0f);
    const float sx = arena_boss_card_camera(STAGE_XEL_MINE, &b, &cam);
    assert(fabsf(cam.pos[0] + 1986.87f) < 1 && fabsf(cam.pos[1] - 44767.95f) < 1 && cam.yaw == 0 && cam.pitch == 0);
    assert(fabsf(sx - 1 / tanf(22.5f * .017453293f)) < 1e-3f);
    int landed = 0;
    for (int f = 0; f < 60 * 2; f++) {
        b.hold = 1;
        bs04_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
        if (bs04_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs04_AppDrillCatchHerald")) landed = 1;
    }
    assert(landed && b.z == b.arena[1] && fabsf(b.y - BS04_SPAWN_Y) < 1 && b.facing == 1);
    while (b.d4.scene_t < 6.2f) b.hold = 1, bs04_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(bs04_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs04_AppDrillPunch"));
    assert(bs04_drill_pose(&b, model, &time) && model[9] < -300.0f);  /* tumbling towards the camera */
    while (b.d4.scene_t < 7.5f) b.hold = 1, bs04_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(!bs04_drill_pose(&b, model, &time) && b.facing == -1 && b.intro_t < 0);
    assert(bs04_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs04_Stay") && loop);
    while (b.d4.scene_t < BS04_SCENE_TURN + BS04_CAMERA_OUT)
        bs04_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    Camera back = {.pos = {-3000, 43300, 700}, .yaw = .1f, .pitch = .05f};
    assert(arena_boss_card_camera(STAGE_XEL_MINE, &b, &back) == VIEW_SX && back.pos[0] == -3000);
    b.d4.scene_talk = BS04_TALK_18;  /* MS0018 has closed. */
    bs04_intro_dialogue(&b, &run);
    assert(b.d4.beat_t == 0);
    for (int f = 0; f < 30; f++) bs04_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(bs04_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs04_AppGroundBeatHerald"));
    b.d4.scene_talk = BS04_TALK_20;  /* MS0020 has closed. */
    bs04_intro_dialogue(&b, &run);
    b.hold = 0;
    bs04_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(b.intro_t > 0 && bs04_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs04_Appearance1"));
    player_free(&p);
    puts("Seismic start scene: drill catch, punch, turn, ground beat, then AppearingEnd");
}

static void ray_dash_wall(void) {
    for (int airborne = 0; airborne <= 1; airborne++) {
        for (int side = -1; side <= 1; side += 2) {
            BossBs05 b = {.ray = 1, .state = BS20_S(airborne ? 29 : 17), .facing = side,
                          .y = side > 0 ? 942 : 58, .z = airborne ? 250 : 0, .vy = side * 1500};
            Player p = {.y = side > 0 ? 980 : 20, .invincible = 1};
            int health = BS20_HEALTH;
            b.d20.encounter = 3;
            b.d20.walls[1] = 1000;
            b.d20.physics = airborne ? 2 : 0;
            if (!airborne) bs20_set_accel(&b.d20, side, 5300, 1500);
            assert(!bs20_wall_moving(&b));
            bs20_update(&b, &p, NULL, NULL, &health, 1.0f / 60);
            assert(b.state == BS20_S(airborne ? 30 : 20));
            assert(b.y == (side > 0 ? 955 : 45) && b.vy == 0);
            assert(b.d20.air_dash_landings == 0);
        }
    }

    BossBs05 b = {.ray = 1, .state = BS20_S(29), .facing = 1, .y = 500, .z = 60, .vz = -900};
    Player p = {.y = 100, .invincible = 1};
    int health = BS20_HEALTH;
    b.d20.encounter = 3;
    b.d20.walls[1] = 1000;
    b.d20.physics = 2;
    bs20_update(&b, &p, NULL, NULL, &health, 1.0f / 60);
    assert(b.state == BS20_S(31) && b.d20.air_dash_landings == 1);
    bs20_update(&b, &p, NULL, NULL, &health, 1.0f / 60);
    assert(b.d20.air_dash_landings == 1);
}

static void ray_damage_escape(void) {
    for (int encounter = 1; encounter <= 2; encounter++) {
        BossBs05 b = {.ray = 1, .state = BS20_S(6), .facing = 1, .y = 500, .z = 200};
        Player p = {.y = 300, .invincible = 1};
        int health = BS20_MB_HEALTH;
        b.d20.encounter = encounter;
        b.d20.walls[1] = 1000;
        b.d20.t = b.d20.battle_time = 3;
        bs20_damage(&b, &p, 60, p.y, health, 0);
        bs20_update(&b, &p, NULL, NULL, &health, 0.2f);
        bs20_damage(&b, &p, 40, p.y, health, 0);
        assert(b.weaken == 60 && b.state == BS20_S(6));
        bs20_update(&b, &p, NULL, NULL, &health, 0.11f);
        bs20_damage(&b, &p, 40, p.y, health, 0);
        assert(b.state == BS20_S(67) && bs05_game_speed(&b) == 0.1f);
        bs20_update(&b, &p, NULL, NULL, &health, 0.12f);
        assert(b.state == BS20_S(67) && !bs20_grounded(&b));
        bs20_update(&b, &p, NULL, NULL, &health, 0.006f);
        assert(b.d20.scene == (encounter == 1 ? BS20_SCENE_MB1_OUTRO : BS20_SCENE_MB2_OUTRO));
        assert(!bs20_grounded(&b) && bs05_game_speed(&b) == 1);
        if (encounter == 1) {
            for (int frame = 0; frame < 60 * 10 && b.d20.scene_step < BS20_MB1_REVEAL; frame++) {
                assert(!(b.d20.progress & 1));
                bs20_update(&b, &p, NULL, NULL, &health, 1.0f / 60);
            }
            assert(b.d20.scene_step == BS20_MB1_REVEAL && (b.d20.progress & 1));
            assert(arena_boss_white(&b) == 1);
        }
    }
}

static void ray_laser(void) {
    Bs20Data beam = {.laser_angle = 315, .laser_from = {0, 0, 500}};
    const float between_samples[4] = {220, 279, 222, 281};
    const float outside_beam[4] = {220, 345, 222, 347};
    assert(bs20_laser_touches(&beam, between_samples));
    assert(!bs20_laser_touches(&beam, outside_beam));

    for (int scenario = 0; scenario < 4; scenario++) {
        BossBs05 b = {.ray = 1, .state = BS20_S(36), .facing = 1, .y = 500};
        Player p = {.y = scenario == 1 ? 650 : scenario == 2 ? 490 : 300,
                    .z = scenario == 3 ? 90 : 0, .crouch = scenario != 2, .invincible = 2, .health = 20};
        int health = BS20_HEALTH;
        b.d20.encounter = 3;
        b.d20.walls[1] = 1000;
        bs20_enter(&b, &p, 37);
        bs20_stop(&b);
        bs20_update(&b, &p, NULL, NULL, &health, 0.125f);
        assert(b.d20.laser == 2 && b.d20.fine_play == 0);
        bs20_enter(&b, &p, 38);
        bs20_update(&b, &p, NULL, NULL, &health, 0.125f);
        assert(b.d20.laser == 0 && b.d20.fine_play == (scenario == 0));
        assert(p.health == 20);
    }
}

static void ray_defeat_and_ex_dialogue(void) {
    BossBs05 b = {.ray = 1, .state = BS20_S(37), .facing = 1, .y = 800};
    Player p = {.character = PLAYER_BECK, .dead_time = 3};
    int health = BS20_HEALTH;
    b.d20.encounter = 3;
    b.d20.walls[1] = 1000;
    b.d20.spawn[0] = 500;
    b.d20.laser = 2;
    b.d20.ground_laser_fine_pending = 1;
    b.d20.wave_pending = 2;
    b.d20.wave_t[0] = 0.1f;
    bs20_update(&b, &p, NULL, NULL, &health, 1.0f / 60);
    assert(b.state == BS20_S(63) && b.d20.hidden && b.y == 500);
    assert(!b.d20.laser && !b.d20.ground_laser_fine_pending && !b.d20.wave_pending && b.d20.wave_t[0] < 0);
    bs20_update(&b, &p, NULL, NULL, &health, 0.19f);
    assert(b.d20.hidden);
    bs20_update(&b, &p, NULL, NULL, &health, 0.02f);
    assert(b.state == BS20_S(64) && !b.d20.hidden && b.d20.no_hit && b.facing == -1);
    assert(!strcmp(b.d20.anim, "Bs20_Demo_HowlingHerald_G"));
    bs20_update(&b, &p, NULL, NULL, &health, 1.0f);
    assert(b.state == BS20_S(66) && b.d20.howl && !b.d20.progress && health == BS20_HEALTH);

    StageDialogue dialogue = {.message_count = 1, .messages = {{.id = 12, .kind = DIALOGUE_COMBAT}}};
    StageDialogueRun run;
    stage_dialogue_reset(&run, &dialogue, NULL, NULL);
    b.state = BS20_S(6);
    p.dead_time = 0;
    bs20_ex_dialogue(&b, &run, &p, 1);
    assert(!stage_dialogue_busy(&run, 12));
    b.d20.ex_flag = 1;
    p.character = PLAYER_CALL;
    bs20_ex_dialogue(&b, &run, &p, 1);
    assert(!stage_dialogue_busy(&run, 12));
    p.character = PLAYER_BECK;
    bs20_ex_dialogue(&b, &run, &p, 0);
    assert(!stage_dialogue_busy(&run, 12));
    bs20_ex_dialogue(&b, &run, &p, 1);
    assert(stage_dialogue_busy(&run, 12) && !stage_dialogue_boss_busy(&run));
}

static void ray_intro(void) {
    static const float floors[][4] = {{0, 0, 41000, 0}};
    int16_t pcm[8] = {1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000};
    AudioWave wave = {.pcm = pcm, .frames = 8, .channels = 1, .rate = AUDIO_RATE};
    AudioVariant variant = {.weight = 1, .layer_count = 1,
        .layers = {{.wave = 0, .volume = 1, .pitch_min = 1, .pitch_max = 1, .loop = 1}}};
    AudioCue cue = {.name = "bs20_scream", .variant_count = 1, .variants = &variant};
    AudioBank bank = {.wave_count = 1, .waves = &wave, .cue_count = 1, .cues = &cue};
    for (int encounter = 1; encounter <= 2; encounter++) {
        for (int held = 0; held <= 1; held++) {
            Level lv = {.segments = floors, .segment_count = 1, .spawn_count = 1,
                        .spawns = {{0, encounter == 1 ? BS20_MB1_TRIGGER_Y : BS20_MB2_TRIGGER_Y, 64}}};
            Player p;
            player_init(&p, &lv, NULL, 0);
            p.respawn_pending = 0;
            BossBs05 b = {0};
            bs20_init_stage(&b, &p.grid, &lv, NULL, &p);
            assert(b.d20.encounter == encounter);
            bs05_start(&b, NULL, NULL, &p.grid);
            b.hold = held;
            static EffectWorld world;
            EffectLibrary library = {0};
            fx_world_init(&world, &library);
            AudioMixer mixer;
            audio_init(&mixer, &bank);
            audio_cue_bank(&mixer, &bank);
            static Enemies enemies;
            int health = BS20_MB_HEALTH;
            const float dt = 1.0f / 60;
            static const Character character;
            StageDialogueRun run;
            stage_dialogue_reset(&run, NULL, NULL, NULL);
            float howl_time = 0;
            int returned = 0;
            for (int frame = 0; frame < 60 * 10 && b.d20.scene != BS20_SCENE_NONE; frame++) {
                if (bs20_scripted_walk(&b)) {
                    const PlayerInput input = {.move = 1};
                    player_update(&p, &lv, &character, &input, dt);
                }
                bs20_update(&b, &p, &enemies, &mixer, &health, dt);
                bs20_talk(&b, &run);
                bs20_mb1_dialogue(&b, &run, &mixer);
                bs20_effects(&b, &world, &mixer, NULL);
                int16_t out[2];
                audio_mix(&mixer, out, 1);
                int active = 0;
                for (int voice = 0; voice < AUDIO_VOICES; voice++) {
                    if (!mixer.voices[voice].pcm) continue;
                    assert(mixer.voices[voice].cue == AUDIO_BANK_CUE);
                    active++;
                }
                assert(active == b.d20.howl);
                if (b.d20.howl) howl_time += dt;
                returned |= !strcmp(b.d20.anim, "Bs20_Demo_HowlingReturn");
                if (held) {
                    assert(b.state == BS05_INTRO && b.d20.no_hit);
                    assert(b.d20.battle_time == BS20_BATTLE_TIME);
                }
            }
            /* The second encounter only roars on its dialogue's page (bs20_mb1_test.c), which isn't loaded here. */
            if (encounter == 1) assert(howl_time >= 1.19f && howl_time <= 1.24f && returned && !b.d20.howl);
            else assert(howl_time == 0 && !returned && !b.d20.howl);
            if (held) {
                assert(b.d20.scene == BS20_SCENE_MB_INTRO);
                assert(!strcmp(b.d20.anim, "Bs20_RecklessStay") && b.d20.anim_loop);
                b.hold = 0;
                bs20_update(&b, &p, &enemies, &mixer, &health, dt);
                if (encounter == 2) assert(b.d20.scene_step == BS20_MB2_RECOVER);
                for (int frame = 0; encounter == 2 && frame < 120 && b.d20.scene != BS20_SCENE_NONE; frame++)
                    bs20_update(&b, &p, &enemies, &mixer, &health, dt);
            }
            assert(b.d20.scene == BS20_SCENE_NONE && b.state == BS20_S(6) && !b.d20.no_hit);
            audio_shutdown(&mixer);
            player_free(&p);
        }
    }
    puts("Ray intros: bounded roar audio, idle during dialogue, battle only after dialogue and return");
}

static void pyrogen_entrance(Player *p, const Level *lv, Crates *crates, Enemies *enemies,
                             const char *level_path) {
    BossBs05 b;
    const float dt = 1.0f / 60;
    int health = BS01_HEALTH;
    assert(bs01_story_can_enter(p) && !bs01_can_enter(p));
    Camera cam = {0};
    if (level_path && strrchr(level_path, '/')) {
        char path[1024];
        snprintf(path, sizeof(path), "%.*s/camera.bin", (int)(strrchr(level_path, '/') - level_path), level_path);
        cam.zones = stage_camera_load(path, &cam.zone_count);
    }
    camera_snap(&cam, lv->plane_x, p->y, p->z, 1);
    const float upper_camera_y = cam.pos[1], upper_camera_z = cam.pos[2];
    const StageDialogue data = {.message_count = 1,
                                .messages = {{.id = 16, .kind = DIALOGUE_BOSS, .count = 1, .delay = 3, .boss = 1}}};
    StageDialogueRun run;
    stage_dialogue_reset(&run, &data, NULL, NULL);
    arena_boss_init_stage(STAGE_OIL_PLATFORM, &b, &p->grid, lv, NULL, p);
    bs01_intro_begin(&b);
    bs05_start(&b, NULL, crates, &p->grid);
    const char *clip;
    float time, model[12];
    int loop;
    assert(bs01_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs01_BackStay"));
    assert(model[9] == 630 && model[10] == 79352.5f && model[11] > b.arena[1] + 150);
    assert(crates->wall_count == 1);
    const float start_y = p->y;
    float landed_at = 0, dialogue_at = 0;
    int falling_frames = 0;
    /* Touch the trigger in the air as in the reference: the pause still lets Beck land on the deck. */
    p->grounded = 0;
    p->vz = 400;
    for (int f = 0; f < 360 && b.d1.intro_scene != BS01_INTRO_BACK; f++) {
        const int previous = b.d1.intro_scene;
        const int walking = bs01_walking(&b, p);
        p->demo = !walking;
        player_update(p, lv, NULL, &(PlayerInput){.move = walking ? 1 : 0}, dt);
        bs01_update(&b, p, enemies, NULL, &health, dt);
        bs01_intro_dialogue(&b, previous, &run);
        bs01_camera_limits(&b, p, &cam);
        camera_follow(&cam, lv->plane_x, p->y, p->z, p->facing, dt);
        Camera render = cam;
        arena_boss_camera(STAGE_OIL_PLATFORM, &b, dt, &render);
        assert(!memcmp(cam.pos, render.pos, sizeof(cam.pos)));
        if (f < 60) assert(!walking && fabsf(p->y - start_y) < .1f && p->z >= 1663.9f);
        if (p->vz < 0 && p->z < 1600 && !p->grounded) falling_frames++;
        if (!landed_at && b.d1.intro_scene == BS01_INTRO_SETTLE) landed_at = (f + 1) * dt;
        if (stage_dialogue_busy(&run, 16)) {
            assert(b.d1.intro_scene == BS01_INTRO_BACK && run.wait[0] == 0);
            dialogue_at = (f + 1) * dt;
        }
    }
    assert(falling_frames > 5 && cam.pos[1] > upper_camera_y + 300 && cam.pos[2] < upper_camera_z - 300);
    assert(landed_at > 1.5f && fabsf(dialogue_at - landed_at - 2) <= dt);
    assert(p->grounded && fabsf(p->y - BS01_NOTE5_Y) < 20 && crates->wall_count == 2);
    b.hold = arena_boss_intro_hold(&b, &run);
    bs01_update(&b, p, enemies, NULL, &health, dt);
    assert(b.hold && b.d1.intro_scene == BS01_INTRO_BACK && b.intro_t < 0);
    b.hold = 0;
    bs01_update(&b, p, enemies, NULL, &health, dt);
    assert(!strcmp(b.d1.anim, "Bs01_Turn"));
    b.hold = 1;
    for (int f = 0; f < 120; f++) bs01_update(&b, p, enemies, NULL, &health, dt);
    assert(!b.d1.walls && b.d1.intro_scene == BS01_INTRO_TURN);
    b.hold = 0;
    float peak = b.z;
    for (int f = 0; f < 420 && b.d1.intro_scene != BS01_INTRO_LAND; f++) {
        bs01_update(&b, p, enemies, NULL, &health, dt);
        assert(b.intro_t < 0);
        peak = fmaxf(peak, b.z);
    }
    assert(peak > b.arena[1] + 1000 && b.d1.walls && b.d1.body_fire);
    assert(b.z == b.arena[1] && !strcmp(b.d1.anim, "Bs01_JumpLanding"));
    b.hold = 1;
    for (int f = 0; f < 30; f++) bs01_update(&b, p, enemies, NULL, &health, dt);
    assert(b.intro_t < 0);
    b.hold = 0;
    bs01_update(&b, p, enemies, NULL, &health, dt);
    assert(!strcmp(b.d1.anim, "Bs01_Appearance1") && !bs05_showing_encounter(&b));
    for (int f = 0; f < 60 && !bs05_showing_encounter(&b); f++) bs01_update(&b, p, enemies, NULL, &health, dt);
    assert(bs05_showing_encounter(&b) && b.z == b.arena[1]);
    p->y += 100;
    p->facing = -1;
    for (int f = 0; f < 600 && b.intro_t < bs05_card_white(&b); f++) bs01_update(&b, p, enemies, NULL, &health, dt);
    assert(p->y == BS01_NOTE5_Y && p->z == b.arena[1] && p->facing == 1 && p->demo);
    bs01_camera_limits(&b, p, &cam);
    if (cam.zones) {
        const uint64_t rest = cam.removed_zones & (cam.removed_zones - 1);
        assert(rest && !(rest & (rest - 1)));
    }
    free((void *)cam.zones);
    for (int f = 0; f < 600 && b.state == BS05_INTRO; f++) bs01_update(&b, p, enemies, NULL, &health, dt);
    assert(b.state == BS05_WAIT);
    bs05_release(crates, &p->grid);
}

/* Ray walks and drops in as well, then the white fade: no talk, no card, and he is in the arena only behind it. */
static void pyrogen_entrance_ray(Player *p, const Level *lv, Crates *crates, Enemies *enemies) {
    BossBs05 b;
    const float dt = 1.0f / 60;
    int health = BS01_HEALTH, shown = 0, landed = 0;
    p->character = PLAYER_RAY;
    assert(bs01_story_can_enter(p) && !bs01_can_enter(p));
    arena_boss_init_stage(STAGE_OIL_PLATFORM, &b, &p->grid, lv, NULL, p);
    assert(b.ray_player);
    bs01_intro_begin(&b);
    bs05_start(&b, NULL, crates, &p->grid);
    TutorialBoss boss = {0};
    float white = 0;
    int f = 0;
    for (; f < 600 && b.state == BS05_INTRO; f++) {
        const int walking = bs01_walking(&b, p);
        p->demo = !walking;
        player_update(p, lv, NULL, &(PlayerInput){.move = walking ? 1 : 0}, dt);
        bs01_update(&b, p, enemies, NULL, &health, dt);
        arena_boss_card(STAGE_OIL_PLATFORM, &b, &boss, NULL, NULL, NULL);
        white = arena_boss_white(&b);
        assert(!bs05_showing_encounter(&b));
        if (!landed && b.d1.intro_scene == BS01_INTRO_SETTLE) landed = f;
        if (!shown && b.y == BS01_SPAWN_Y) {
            assert(white > .9f && b.z == b.arena[1] && b.d1.x == 0 && b.d1.walls && p->y == BS01_NOTE5_Y);
            shown = f;
        } else if (!shown) assert(b.d1.x > 0 && b.y == BS01_INTRO_Y && !b.d1.walls);
    }
    assert(landed > 60 && fabsf((shown - landed) * dt - 2.0f - BOSS_CARD_FADE) < .1f);
    assert(b.state == BS05_WAIT && white < .1f && crates->wall_count == 2);
    bs05_release(crates, &p->grid);
    p->character = PLAYER_BECK;
}

static void pyrogen_defeat(const Level *lv, const CollisionGrid *grid, Enemies *enemies) {
    const float dt = 1.0f / 60;
    BossBs05 b;
    bs01_init_stage(&b, grid, lv, NULL);
    bs05_state(&b, BS05_WAIT);
    b.z += 160;
    b.vz = 400;
    b.d1.x = 80;
    b.d1.weak = 1;
    b.weaken = BS01_WEAKEN;
    Player p = {.y = b.y - 20, .z = b.z, .dashing = 1, .vy = 600};
    int health = 50;
    assert(bs01_update(&b, &p, enemies, NULL, &health, dt) && health == 0 && b.state == BS05_DYING);
    for (int frame = 0; frame < 120 && b.state != BS05_DEAD; frame++)
        bs01_update(&b, &p, enemies, NULL, &health, dt * .1f);
    assert(b.state == BS05_DEAD && b.z > b.arena[1] + 100);
    TutorialBoss finish = {0};
    StageDialogueRun run = {0};
    arena_boss_finish(STAGE_OIL_PLATFORM, &finish, &b, NULL, &p, NULL, 0, NULL, NULL);
    assert(finish.step == BOSS_DEFEAT_OUT);
    const float air_z = b.z, hit_anim = b.d1.anim_t;
    finish.step_t = .15f;
    arena_boss_finish_update(STAGE_OIL_PLATFORM, &finish, &b, enemies, &run);
    assert(b.z < air_z && b.z > b.arena[1] && b.d1.anim_t > hit_anim);
    finish.step_t = .49f;
    arena_boss_finish_update(STAGE_OIL_PLATFORM, &finish, &b, enemies, &run);
    assert(b.z == b.arena[1] && b.vz == 0);

    finish.step = BOSS_DEFEAT;
    finish.step_t = 0;
    arena_boss_finish_update(STAGE_OIL_PLATFORM, &finish, &b, enemies, &run);
    const char *clip;
    float time, model[12];
    int loop;
    assert(bs01_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs01_DamageBack") && !loop);
    assert(model[9] == lv->plane_x && model[11] == b.arena[1]);
    finish.step_t = 1.2f;
    arena_boss_finish_update(STAGE_OIL_PLATFORM, &finish, &b, enemies, &run);
    assert(bs01_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs01_CollapseStart") && !loop && time > 0);
    finish.step_t = 1.5f;
    arena_boss_finish_update(STAGE_OIL_PLATFORM, &finish, &b, enemies, &run);
    assert(bs01_pose(&b, &clip, &time, &loop, model) && !strcmp(clip, "Bs01_CollapseStay") && loop && time > 0);
}

static void pyrogen_entrance_cleanup(Player *p, const Level *lv) {
    static Enemies s;
    s.count = 2;
    s.e[0] = (Enemy){.type = ENEMY_ZK11, .alive = 1, .active = 1, .spawn_y = 71999, .spawn_z = 2400,
                     .spawn_x = 600, .spawn_facing = 1};
    s.e[1] = (Enemy){.type = ENEMY_ZK11, .alive = 1, .spawned = 1};
    s.score = 420;
    s.bullets[0].active = s.trash[0].active = 1;
    s.event_count = 1;
    p->shots[0] = (Shot){.kind = SHOT_STICKY, .active = 1, .stuck = 1};
    p->shots[1] = (Shot){.kind = SHOT_BUSTER, .swept = 1};
    p->event_count = 0;
    player_add_event(p, PEV_SHOT_EXPLODE, p->y, p->z, p->plane_x);
    player_add_event(p, PEV_LAND, p->y, p->z, p->plane_x);
    enemies_unload_layout(&s);
    player_clear_projectiles(p);
    assert(s.layout_unloaded && !s.e[0].alive && !s.e[1].alive && s.score == 420 && s.event_count == 0);
    assert(!s.bullets[0].active && !s.trash[0].active);
    assert(!p->shots[0].active && !p->shots[1].swept && !player_has_event(p, PEV_SHOT_EXPLODE));
    assert(player_has_event(p, PEV_LAND) && player_has_event(p, PEV_PROJECTILES_CLEAR));
    const int new_bullet = enemies_fire(&s, p->y + 500, p->z + 150, 500, 0, 2, 0, 0, 1);
    assert(new_bullet >= 0);
    enemies_update(&s, p, lv, &p->grid, 1.0f / 60);
    assert(s.layout_unloaded && s.bullets[new_bullet].active);
    p->event_count = 0;
    player_add_event(p, PEV_WARP, p->y, p->z, p->plane_x);
    enemies_update(&s, p, lv, &p->grid, 0);
    assert(!s.layout_unloaded && s.count == 2 && s.e[0].alive && !s.e[1].alive);
    assert(s.e[0].spawn_x == 600 && s.e[0].spawn_y == 71999 && !s.bullets[new_bullet].active);
    p->event_count = 0;
}

static void pyrogen(const char *level_path) {
    static const float floors[][4] = {{77000, 1664, 78324, 1664}, {78250, 768, 80400, 768}};
    Level lv = {.segments = floors, .segment_count = 2, .spawn_count = 1,
                .spawns = {{0, 78200, 1728}}};
    if (level_path) {
        char error[256];
        assert(!level_load(&lv, level_path, error, sizeof(error)));
    }
    Player p;
    player_init(&p, &lv, NULL, 0);
    p.respawn_pending = 0;
    p.y = p.previous_y = 78200;
    p.z = p.previous_z = 1664;
    p.checkpoint[0] = p.y;
    p.checkpoint[1] = p.z;
    BossBs05 b = {0};
    static Crates crates;
    static Enemies enemies;
    const float dt = 1.0f / 60;
    pyrogen_defeat(&lv, &p.grid, &enemies);
    const Player deck = p;
    pyrogen_entrance(&p, &lv, &crates, &enemies, level_path);
    p = deck;
    pyrogen_entrance_ray(&p, &lv, &crates, &enemies);
    pyrogen_entrance_cleanup(&p, &lv);
    p.y = p.previous_y = p.checkpoint[0];
    p.z = p.previous_z = p.checkpoint[1] = 1664;
    p.demo = p.grounded = 0;
    p.vy = p.vz = 0;
    int falling_frames = 0;
    assert(!arena_boss_can_enter(STAGE_OIL_PLATFORM, &b, &p));
    for (int f = 0; f < 300 && !bs01_can_enter(&p); f++) {
        player_update(&p, &lv, NULL, &(PlayerInput){.move = 1}, dt);
        if (p.z > BS01_SPAWN_Z + 200) assert(!arena_boss_can_enter(STAGE_OIL_PLATFORM, &b, &p));
        falling_frames += p.vz < 0 && p.z < 1600;
    }
    assert(falling_frames > 5 && bs01_can_enter(&p) && p.dead_time <= 0);
    arena_boss_init_stage(STAGE_OIL_PLATFORM, &b, &p.grid, &lv, NULL, &p);
    bs05_start(&b, NULL, &crates, &p.grid);
    const float entry_y = p.y, entry_z = p.z;
    int health = BS01_HEALTH;
    b.hold = 1;
    bs01_update(&b, &p, &enemies, NULL, &health, dt);
    assert(p.y == entry_y && p.z == entry_z && !player_has_event(&p, PEV_WARP));
    for (int f = 0; f < 120; f++) {
        p.demo = 1;
        player_update(&p, &lv, NULL, &(PlayerInput){0}, dt);
        bs01_update(&b, &p, &enemies, NULL, &health, dt);
    }
    assert(p.grounded && fabsf(p.z - b.arena[1]) < 1);
    p.demo = 0;

    b.intro_t = b.card_t - dt;
    assert(arena_boss_bloom_allowed(STAGE_OIL_PLATFORM, &b));
    const float card_times[] = {b.card_t, bs05_card_start(&b), bs05_card_white(&b), bs05_card_end(&b) - dt};
    for (unsigned i = 0; i < sizeof(card_times) / sizeof(card_times[0]); i++) {
        b.intro_t = card_times[i];
        assert(!arena_boss_bloom_allowed(STAGE_OIL_PLATFORM, &b));
        assert(arena_boss_bloom_allowed(STAGE_WATER_WORKS, &b));
    }
    b.intro_t = bs05_card_end(&b);
    assert(arena_boss_bloom_allowed(STAGE_OIL_PLATFORM, &b));

    p.health = PLAYER_MAX_HEALTH;
    p.invincible = 0;
    bs01_enter(&b, BS01_CATCH);
    bs01_update(&b, &p, &enemies, NULL, &health, BS01_CATCH_TIME - dt);
    assert(p.demo && b.d1.caught && p.health == PLAYER_MAX_HEALTH);
    bs01_update(&b, &p, &enemies, NULL, &health, dt * 2);
    assert(p.health == PLAYER_MAX_HEALTH - 8 && p.dead_time <= 0 && !p.demo && !b.d1.caught);
    p.y = b.y - 400;
    p.z = b.arena[1];
    bs01_update(&b, &p, &enemies, NULL, &health, .5f);
    assert(p.y == b.y - 400 && p.z == b.arena[1] && !p.demo && p.health == PLAYER_MAX_HEALTH - 8);

    p.health = PLAYER_MAX_HEALTH;
    p.invincible = 0;
    p.xel_time[ACXEL_ARMOR] = 5;
    bs01_enter(&b, BS01_CATCH);
    bs01_update(&b, &p, &enemies, NULL, &health, BS01_CATCH_TIME);
    assert(p.health == PLAYER_MAX_HEALTH - 4 && !p.demo);

    p.xel_time[ACXEL_ARMOR] = 0;
    p.health = 8;
    p.invincible = 0;
    bs01_enter(&b, BS01_CATCH);
    bs01_update(&b, &p, &enemies, NULL, &health, BS01_CATCH_TIME);
    assert(p.dead_time > 0 && p.hidden && !p.demo && !b.d1.caught);
    assert(arena_boss_reset_requested(STAGE_OIL_PLATFORM, &b, &p));
    const float death_y = p.y, death_z = p.z, death_state_t = b.state_t;
    bs01_update(&b, &p, &enemies, NULL, &health, dt);
    assert(p.y == death_y && p.z == death_z && !p.demo && b.state_t == death_state_t);
    /* The game loop opens the arena on death, before the player's checkpoint return. */
    bs05_release(&crates, &p.grid);
    b.state = BS05_IDLE;
    assert(crates.wall_count == 0);
    for (int f = 0; f < 600 && p.dead_time > 0; f++) {
        player_update(&p, &lv, NULL, &(PlayerInput){0}, dt);
        bs01_update(&b, &p, &enemies, NULL, &health, dt);
    }
    assert(player_has_event(&p, PEV_RESPAWN) && !p.hidden && !p.demo && p.health == PLAYER_MAX_HEALTH);
    assert(p.y == p.checkpoint[0] && fabsf(p.z - p.checkpoint[1]) <= 1);
    assert(!arena_boss_can_enter(STAGE_OIL_PLATFORM, &b, &p));
    arena_boss_init_stage(STAGE_OIL_PLATFORM, &b, &p.grid, &lv, NULL, &p);
    assert(!b.d1.caught && !b.d1.hellfire && !b.d1.walls && b.d1.blast_radius == 0);
    bs05_start(&b, NULL, &crates, &p.grid);
    p.unlimited_life = 1;
    player_kill(&p, lv.plane_x);
    assert(p.health == 0 && p.dead_time == PLAYER_DEATH_TIME && player_has_event(&p, PEV_DEATH));
    assert(arena_boss_reset_requested(STAGE_OIL_PLATFORM, &b, &p));
    bs05_release(&crates, &p.grid);
    player_update(&p, &lv, NULL, &(PlayerInput){0}, PLAYER_DEATH_TIME);
    assert(player_has_event(&p, PEV_RESPAWN) && !player_has_event(&p, PEV_WARP));
    player_free(&p);
    if (level_path) level_free(&lv);
    puts("Pyrogen: playable drop, bloom-free card, 8 HP Hellfire, checkpoint return and reset");
}

static void ray_finale(void) {
    MessagePage pages[2] = {{.window = MSG_WINDOW_CAPTION, .text = "Before results"},
                            {.window = MSG_WINDOW_CAPTION, .text = "After results"}};
    StageDialogue data = {.pages = pages, .page_count = 2, .message_count = 2,
                          .messages = {{.id = 10, .count = 1, .kind = DIALOGUE_SCRIPTED},
                                       {.id = 11, .first = 1, .count = 1, .kind = DIALOGUE_SCRIPTED}}};
    const float dt = 1.0f / 60;
    for (int mode = 0; mode < 3; mode++) {
        const int legacy = mode == 2;
        Player player = {0};
        BossBs05 ray = {.ray = 1, .state = BS05_DEAD};
        TutorialBoss finish = {0};
        StageDialogueRun run;
        stage_dialogue_reset(&run, legacy ? NULL : &data, NULL, NULL);
        arena_boss_finish(STAGE_RAY, &finish, &ray, NULL, &player, NULL, 1, NULL, NULL);
        boss_step(&finish, BOSS_DEFEAT);
        finish.defeat_message = 1;
        arena_boss_finish_update(STAGE_RAY, &finish, &ray, NULL, &run);
        assert(!ray.d20.hidden && !strcmp(ray.d20.anim, "Bs20_CollapseStay"));
        assert(!stage_dialogue_busy(&run, 11));
        if (!legacy) {
            stage_dialogue_update(&run, NULL, &player, arena_boss_ray_finale(STAGE_RAY, &finish), dt);
            assert(run.current == 0 && stage_dialogue_busy(&run, 10));
            arena_boss_finish_update(STAGE_RAY, &finish, &ray, NULL, &run);
            assert(finish.defeat_message == 2 && !ray.d20.hidden);
            if (mode == 0) assert(arena_ray_last_skip(&finish, &ray, &run, NULL));
        }
        for (int frame = 0; frame < 600 && finish.step == BOSS_DEFEAT; frame++) {
            arena_boss_finish_update(STAGE_RAY, &finish, &ray, NULL, &run);
            tutorial_boss_update(&finish, NULL, &player, NULL, NULL, NULL, 0, 0, dt);
            stage_dialogue_update(&run, NULL, &player, 1, dt);
            arena_ray_last_dialogue(&finish, &ray, &run);
        }
        assert(finish.step == BOSS_CLEAR && ray.d20.hidden);

        boss_step(&finish, BOSS_RESULT);
        finish.result.state = RESULT_STATE_DONE;
        boss_end_steps(&finish, NULL, 0, dt);
        assert(finish.step == BOSS_EPILOGUE);
        for (int frame = 0; frame < 360 && !tutorial_boss_finished(&finish); frame++) {
            arena_boss_finish_update(STAGE_RAY, &finish, &ray, NULL, &run);
            tutorial_boss_update(&finish, NULL, &player, NULL, NULL, NULL, 0, 0, dt);
            stage_dialogue_update(&run, NULL, &player, arena_boss_ray_finale(STAGE_RAY, &finish), dt);
            if (!legacy && frame == 0) assert(run.current == 1 && stage_dialogue_busy(&run, 11));
            if (!legacy && frame == 60) {
                assert(finish.step == BOSS_EPILOGUE && finish.black < .02f);
                if (mode == 0) assert(stage_dialogue_skip(&run, NULL, 1));
            }
        }
        assert(tutorial_boss_finished(&finish) && !stage_dialogue_busy(&run, 11));
    }

    TutorialBoss challenge = {.challenge = 1};
    BossBs05 ray = {0};
    Player player = {0};
    arena_boss_finish(STAGE_RAY, &challenge, &ray, NULL, &player, NULL, 1, NULL, NULL);
    assert(!challenge.defeat_scene && challenge.epilogue_time == 0);
}

static void countershade_intro(const char *level_path) {
    static const float floor[][4] = {{83000, 1664, 86000, 1664}};
    static Enemies enemies;
    static Crates crates;
    Level level = {.segments = floor, .segment_count = 1, .spawn_count = 1};
    if (level_path) {
        char error[256];
        assert(!level_load(&level, level_path, error, sizeof(error)));
    }
    const float start = 83773.0f;  /* leading edge of retail Trigger_16 */
    Player p;
    player_init(&p, &level, NULL, 0);
    p.y = p.previous_y = start;
    p.z = p.previous_z = collide_down(&p.grid, &level, p.y, 1900, 1550);
    assert(COLLIDE_HIT_GROUND(p.z));
    p.grounded = 1;
    p.respawn_pending = 0;
    BossBs05 b;
    bs08_init_stage(&b, &p.grid, &level, NULL);
    bs08_intro_begin(&b);
    bs05_start(&b, NULL, &crates, &p.grid);
    assert(crates.wall_count == 1 && b.walk_in && !bs08_walking(&b, &p));

    const float shutter_length = 55.0f / 60;
    float shutter_t, shutter_model[12];
    assert(bs08_door_pose(&b, start, shutter_length, &shutter_t, shutter_model) && shutter_t == 0);
    assert(shutter_model[9] == -16 && shutter_model[10] == 83952 && shutter_model[11] == 1632);
    assert(!bs08_door_pose(&b, 62608, shutter_length, &shutter_t, shutter_model));

    const StageDialogue data = {.message_count = 3, .messages = {
        {.id = 13, .kind = DIALOGUE_BOSS, .boss = 1, .delay = 1.5f},
        {.id = 14, .kind = DIALOGUE_AFTER, .boss = 1, .after = 13},
        {.id = 15, .kind = DIALOGUE_SCRIPTED}}};
    StageDialogueRun run;
    stage_dialogue_reset(&run, &data, NULL, NULL);
    bs08_intro_dialogue_begin(&run, NULL);
    assert(!stage_dialogue_busy(&run, 13));

    const float dt = 1.0f / 64;
    int health = BS08_HEALTH, walking_frames = 0;
    for (int i = 0; i < 256 && b.walk_in; i++) {
        const float before = p.y;
        const int walking = bs08_walking(&b, &p);
        assert(walking == (i >= 64));
        p.demo = !walking;
        player_update(&p, &level, NULL, &(PlayerInput){.move = walking}, dt);
        bs08_update(&b, &p, &enemies, NULL, &health, dt);
        bs08_door_update(&b, NULL, shutter_length, dt);
        if (i == 31) assert(b.d8.door_open && b.d8.door_t == .5f);
        if (walking && b.walk_in) {
            assert(b.d8.door_open && b.d8.door_t == shutter_length);
            assert(bs08_door_pose(&b, p.y, shutter_length, &shutter_t, shutter_model) &&
                   shutter_t == shutter_length - 1e-4f);
        }
        walking_frames += walking && p.y > before;
        assert(p.y >= before && p.y - before < 9 && (walking || p.y == start));
        assert(!player_has_event(&p, PEV_WARP));
    }
    assert(walking_frames > 40 && p.y >= BS08_BECK_Y && p.y < BS08_BECK_Y + 9 && p.vy == 0);
    assert(!b.walk_in && crates.wall_count == 2 && b.d8.intro_step == BS08_INTRO_SHOT);
    assert(!b.d8.door_open && b.d8.door_t == shutter_length - dt);

    const Camera gameplay = {.pos = {-2400, 84226, 1800}, .yaw = .1f, .pitch = -.2f};
    Camera cam = gameplay;
    bs08_intro_camera_capture(&b, &gameplay);
    assert(fabsf(arena_boss_card_camera(STAGE_CAPITOL, &b, &cam) - VIEW_SX) < 1e-5f);
    for (int i = 0; i < 128; i++) {
        bs08_update(&b, &p, &enemies, NULL, &health, dt);
        bs08_door_update(&b, NULL, shutter_length, dt);
        bs08_intro_dialogue(&b, &run);
        assert(stage_dialogue_busy(&run, 13) == (i == 127));
        if (i == 47) {
            cam = (Camera){0};  /* The outgoing camera stays at the captured gameplay view. */
            bs08_intro_camera_capture(&b, &cam);
            const float sx = arena_boss_card_camera(STAGE_CAPITOL, &b, &cam);
            assert(fabsf(cam.pos[0] - (-2139.2449f)) < .001f && fabsf(cam.yaw - .075f) < 1e-6f);
            assert(fabsf(sx - 1 / tanf(47.75f * (.017453293f * .5f))) < 1e-5f);
        }
        if (i == 95 || i == 127) {
            cam = gameplay;
            const float sx = arena_boss_card_camera(STAGE_CAPITOL, &b, &cam);
            assert(fabsf(cam.pos[0] - (-1156.9781494f)) < .001f);
            assert(fabsf(cam.pos[1] - 84710.765625f) < .01f && fabsf(cam.pos[2] - 1878.1644287f) < .001f);
            assert(cam.yaw == 0 && cam.pitch == 0 && fabsf(sx - 1 / tanf(27.5f * .017453293f)) < 1e-5f);
        }
    }
    assert(b.d8.door_t == 0 && !b.d8.door_open);
    assert(run.wait[0] == 0 && b.d8.alpha_target == 1 && b.intro_t < 0);
    const float cinematic_yaw = -3.14159265f;
    assert(b.facing == -1);
    countershade_pose_yaw_at(&b, "Bs08_AppRecline", b.t, 1, cinematic_yaw);
    stage_dialogue_close(&run, NULL, 13);
    bs08_intro_dialogue(&b, &run);
    assert(stage_dialogue_busy(&run, 14) && b.intro_t < 0);
    countershade_pose_yaw_at(&b, "Bs08_AppReclineEnd", 0, 0, cinematic_yaw);
    for (int i = 0; i < 52; i++) bs08_update(&b, &p, &enemies, NULL, &health, dt);
    countershade_pose_yaw_at(&b, "Bs08_AppStayStand", 52 * dt - BS08_RECLINE_END, 1, cinematic_yaw);
    stage_dialogue_close(&run, NULL, 14);
    bs08_intro_dialogue(&b, &run);
    for (int i = 0; i < 64; i++) bs08_update(&b, &p, &enemies, NULL, &health, dt);
    countershade_pose_yaw_at(&b, "Bs08_Appearance1", 1 - BS08_BATTLE_WARP, 0, cinematic_yaw);
    for (int i = 64; i < 104; i++) bs08_update(&b, &p, &enemies, NULL, &health, dt);
    assert(b.intro_t == 1.625f && b.d8.now_point == 6 && !bs05_showing_encounter(&b));
    cam = gameplay;
    arena_boss_card_camera(STAGE_CAPITOL, &b, &cam);
    assert(fabsf(cam.pos[0] - (-1157.1015625f)) < .001f && cam.pos[1] == 84712.0859375f);

    assert(fabsf(bs05_card_start(&b) - 2.019338f) < 1e-6f && bs05_card_fade(&b) == 1);
    b.intro_t = bs05_card_start(&b);
    assert(bs05_showing_encounter(&b) && arena_boss_white(&b) == 0);
    countershade_pose_yaw_at(&b, "Bs08_Appearance2", bs05_card_start(&b) - BS08_BATTLE_WARP - BS08_APPEAR_LENGTH,
                            0, cinematic_yaw);
    b.intro_t = bs05_card_white(&b) - .5f;
    assert(bs05_showing_encounter(&b) && arena_boss_white(&b) == .5f);
    b.intro_t = bs05_card_white(&b);
    cam = gameplay;
    assert(!bs05_showing_encounter(&b) && arena_boss_white(&b) == 1);
    assert(arena_boss_card_camera(STAGE_CAPITOL, &b, &cam) == VIEW_SX && cam.pos[0] == gameplay.pos[0]);
    b.intro_t = bs05_card_end(&b) - .5f;
    assert(arena_boss_white(&b) == .5f);
    bs08_update(&b, &p, &enemies, NULL, &health, .5f);
    assert(b.state == BS05_WAIT && arena_boss_white(&b) == 0 && health == BS08_HEALTH);
    bs08_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(b.state == BS08_STAY_SIT && b.d8.now_point == 6 && b.d8.alpha_target == 0);
    assert(b.facing == -1);
    countershade_pose_at(&b, "Bs08_StaySitHide", 0, 1);
    for (int i = 0; i < 23; i++) bs08_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(b.state == BS08_STAY_SIT && b.d8.table_pos == 0);
    bs08_update(&b, &p, &enemies, NULL, &health, 1.0f / 60);
    assert(b.state == BS08_JUMP_HERALD && b.d8.table_pos == 1 && b.d8.next_point == 8);
    player_free(&p);
    if (level_path) level_free(&level);
}

static void countershade_retail_movement_clips(const Character *model) {
    static const struct { const char *name; int intervals; } clips[] = {
        {"Bs08_JumpHideHerald", 9}, {"Bs08_JumpSitHerald", 9},
        {"Bs08_JumpStart", 8}, {"Bs08_JumpTop", 8}, {"Bs08_JumpUp", 19}, {"Bs08_JumpDown", 19},
        {"Bs08_JumpLandingNormal", 14}, {"Bs08_JumpLandingReversal", 14}, {"Bs08_JumpLandingHideReversal", 14},
    };
    for (unsigned i = 0; i < sizeof(clips) / sizeof(clips[0]); i++) {
        const int clip = character_clip(model, clips[i].name);
        assert(clip >= 0 && fabsf(character_clip_length(model, clip) - clips[i].intervals / 60.0f) < 1e-6f);
    }
}

static void countershade_retail_combat_clips(const Character *model) {
    static const struct { const char *name; int intervals; } clips[] = {
        {"Bs08_ShotStandAttack", 48}, {"Bs08_ShotSitTopAttack", 48},
        {"Bs08_ShotSitUnderAttack", 48}, {"Bs08_ShotSitSideAttack", 48}, {"Bs08_DepthShotAttack", 48},
        {"Bs08_ShotStandReturn", 29}, {"Bs08_ShotSitTopReturn", 29},
        {"Bs08_ShotSitUnderReturn", 29}, {"Bs08_ShotSitSideReturn", 29},
        {"Bs08_BitHerald", 19}, {"Bs08_BitAttack", 59},
        {"Bs08_DepthShotHerald", 48}, {"Bs08_DepthShotStay", 49}, {"Bs08_DepthShotReturnStart", 39}, {"Bs08_DepthShotReturn", 24},
        {"Bs08_DamageFront", 20}, {"Bs08_DamageBack", 20},
        {"Bs08_DamageFrontReturn", 11}, {"Bs08_DamageBackReturn", 11},
    };
    for (unsigned i = 0; i < sizeof(clips) / sizeof(*clips); i++) {
        const int clip = character_clip(model, clips[i].name);
        assert(clip >= 0 && fabsf(character_clip_length(model, clip) - clips[i].intervals / 60.0f) < 1e-6f);
    }
}

static void countershade_retail_shadows(BossBs05 *b, const Character *rig) {
    unsigned groups = 0;
    for (uint32_t k = 0; k < rig->section_count; k++) groups |= 1u << CHAR_STEALTH_GROUP(rig->sections[k].flags);
    assert((groups & 0xe) == 0xe);
    const char *const shot[] = {"Bs08_ShotSitSideHerald", "Bs08_ShotSitSideHerald", "Bs08_ShotSitUnderHerald",
                              "Bs08_ShotSitUnderHerald", "Bs08_ShotStandHerald", "Bs08_ShotStandHerald"};
    const char *const bit[] = {"Bs08_BitHerald", "Bs08_BitLeftHerald", "Bs08_BitLeftHerald", "Bs08_BitHerald",
                              "Bs08_BitHideLeftHerald", "Bs08_BitHideHerald"};
    Bs08Data *d = &b->d8;
    d->shadow_count = 1;
    bs05_state(b, BS08_DRAW_LINE);
    for (int point = 1; point <= 6; point++) {
        Bs08Shadow *s = &d->shadows[0];
        *s = (Bs08Shadow){.point = point, .visible = 1, .fade.part = {1, 1, 1}, .flit_t = -1};
        bs08_point(b, point, s->pos);
        const char *clip;
        int loop;
        float time, model[12], skin[128][12], from[3], heading[9];
        bs08_shadows_motion(d, BS08_SHADOW_BIT_HERALD);
        assert(bs08_shadow_pose(b, 0, &clip, &time, &loop, model));
        assert(!strcmp(clip, bit[point - 1]) && character_clip(rig, clip) >= 0);
        bs08_shadows_motion_at(d, BS08_SHADOW_HERALD, BS08_HERALD);
        assert(bs08_shadow_pose(b, 0, &clip, &time, &loop, model));
        assert(!strcmp(clip, shot[point - 1]) && !loop && time == .45f);
        const AnimLayer layer = {character_clip(rig, clip), time, loop};
        assert(layer.clip >= 0 && rig->bone_count <= 128);
        character_pose(rig, NULL, &layer, 1, NULL, 0, 0, skin);
        assert(character_socket_frame(rig, "Fire", (const float (*)[12])skin, model, from, heading));
        bs08_shadows_aim(b);
        assert(s->line_points >= 2 && !memcmp(s->line_path[0], from, sizeof(from)));
        for (int a = 0; a < 3; a++)
            assert(fabsf((s->line_path[1][a] - from[a]) / s->line_distance[1] - heading[a]) < .001f);
    }
    bs08_shadows_hide(d);
    d->shadow_count = 0;
}

/* Optional retail-export integration check, in addition to the data-free state/physics fixtures. */
static void countershade_retail_relay(const char *level_path, const char *character_path) {
    char error[256];
    Character model;
    Level level;
    assert(!character_load(&model, character_path, error, sizeof(error)));
    countershade_retail_movement_clips(&model);
    countershade_retail_combat_clips(&model);
    assert(!level_load(&level, level_path, error, sizeof(error)));
    Player p;
    player_init(&p, &level, NULL, 0);
    p.y = BS08_BECK_Y;
    p.z = 1665;
    p.hidden = 1;
    BossBs05 b;
    bs08_init_stage(&b, &p.grid, &level, NULL);
    b.d8.model = &model;
    countershade_retail_shadows(&b, &model);
    b.d8.alpha = b.d8.alpha_target = 1;
    for (int point = 1; point <= 6; point++) {
        b.d8.now_point = point;
        const int right = point == 2 || point == 3 || point == 6;
        b.facing = right ? -1 : 1;
        float pos[3], origin[3], heading[3];
        bs08_point(&b, point, pos);
        b.d8.x = pos[0];
        b.y = pos[1];
        b.z = pos[2];
        for (int variant = 2; variant <= (point <= 2 ? 4 : 3); variant++) {
            const int depth = variant == 4;
            bs05_state(&b, BS08_ATTACK_HERALD);
            b.state_t = BS08_ARM_WAIT + BS08_HERALD;
            b.d8.attack_type = variant;
            b.d8.alpha = variant != 3;  /* The hidden boss still fires from its animated socket. */
            assert(bs08_fire_frame(&b, origin, heading));
            assert(fabsf(origin[1] - b.y) < 200 && fabsf(origin[2] - b.z) < 220);
            assert(fabsf(hypotf(hypotf(heading[0], heading[1]), heading[2]) - 1) < .001f);
            bs08_fire_bit(&b);
            bs08_move_bits(&b.d8, 2);
            bs08_start_warning(&b);
            for (int frame = 0; frame < 110; frame++) bs08_step_warning(&b, &p, 1.0f / 60);
            if (!b.d8.assault_aim) fprintf(stderr, "Countershade point %d variant %d warning stopped at (%.2f, %.2f, %.2f)\n",
                                         point, variant, b.d8.warning.pos[0], b.d8.warning.pos[1], b.d8.warning.pos[2]);
            assert(b.d8.assault_aim && b.d8.warning.points == (depth ? 2 : 5));
            bs08_stop_warning(&b.d8);
            bs05_state(&b, BS08_ATTACK);
            assert(bs08_fire_frame(&b, origin, heading));
            assert(bs08_fire(&b, &p) == 0);
            Bs08Shell *shell = &b.d8.shells[0];
            assert(!memcmp(shell->pos, origin, sizeof(origin)));
            for (int frame = 0; frame < 110 && shell->kind && shell->next_bit >= 0; frame++)
                bs08_step_shells(&b, &p, 1.0f / 60);
            if (shell->reflections != BS08_BITS)
                fprintf(stderr, "Countershade point %d variant %d shell stopped before bit %d at (%.2f, %.2f, %.2f)\n",
                        point, variant, shell->next_bit, shell->pos[0], shell->pos[1], shell->pos[2]);
            assert(shell->reflections == BS08_BITS && shell->next_bit == -1);
            shell->kind = b.d8.impact_count = 0;
            bs08_kill_attack(&b);
        }
        b.d8.attack_type = 0;
        b.d8.alpha = 1;
        bs05_state(&b, BS08_ATTACK);
        assert(bs08_fire_frame(&b, origin, heading));
        assert(fabsf(origin[0] - p.plane_x) < BS08_PLANE_HALF && fabsf(heading[0]) < .02f);
        assert(heading[1] * b.facing > .3f);
        assert(bs08_fire(&b, &p) == 0);
        assert(!memcmp(b.d8.shells[0].pos, origin, sizeof(origin)));
        assert(!memcmp(b.d8.shells[0].dir, heading, sizeof(heading)));
        b.d8.shells[0].kind = 0;
        b.shots = 1;
        b.d8.shot_pose_t = BS08_SPAN;
        assert(bs08_fire_frame(&b, origin, heading));
        assert(fabsf(origin[0] - p.plane_x) < BS08_PLANE_HALF && fabsf(heading[0]) < .02f);
        assert(heading[1] * b.facing > .3f);
    }
    player_free(&p);
    level_free(&level);
    character_free(&model);
}

static void countershade(void) {
    countershade_intro(NULL);
    countershade_depth_immunity();
    countershade_relay_vulnerability();
    countershade_sticky_rockets();
    countershade_dynatron_reveal();
    countershade_attack_return_stealth();
    countershade_defeat_scene();
    countershade_jump_patterns();
    countershade_landing_routes();
    countershade_confusion();
    countershade_bit_layout();
    countershade_relay();
    countershade_depth_projectile();
    countershade_attack_timing();
    countershade_attack_end_clips();
    countershade_cancel();
    countershade_recovery();
    countershade_contact_grace();
    countershade_material_fades();
    countershade_shadows();
    countershade_reset_projectiles();
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "--countershade")) {
        countershade();
        if (argc > 2) countershade_intro(argv[2]);
        if (argc > 3) countershade_retail_relay(argv[2], argv[3]);
        puts("Countershade: ok");
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--pyrogen")) {
        weapon_get_cameras();
        pyrogen(argc > 2 ? argv[2] : NULL);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--brandish")) {
        brandish(argc > 2 ? argv[2] : NULL);
        brandish_effects(argc > 3 ? argv[3] : NULL);
        brandish_finish(argc > 4 ? argv[4] : NULL);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--battalion")) {
        boss_projectile();
        fight();
        battalion_hit_rules();
        battalion_normal_ai();
        battalion_flat_contact();
        battalion_finishing_dash();
        battalion_arm_timing();
        battalion_shell_damage();
        battalion_moves();
        if (argc > 2) model(argv[2]);
        puts("Battalion: ok");
        return 0;
    }
    boss_projectile();
    countershade();
    fight();
    battalion_hit_rules();
    battalion_normal_ai();
    battalion_flat_contact();
    battalion_finishing_dash();
    battalion_arm_timing();
    battalion_shell_damage();
    battalion_moves();
    cryosphere_audio();
    cryosphere_ice();
    seismic_intro();
    ray_intro();
    ray_dash_wall();
    ray_damage_escape();
    ray_laser();
    ray_defeat_and_ex_dialogue();
    ray_finale();
    if (argc > 1) model(argv[1]);
    puts("boss_bs05: ok");
    return 0;
}
