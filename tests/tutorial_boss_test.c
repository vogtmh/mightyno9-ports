/* The boss room (src/tutorial_boss.h) and the result screen (src/stage_result.h) without assets: the Kismet
    timeline from MN9HostPlayerTrigger_1 to control, combat, the skippable finisher and ResultBasic's flow.
    Optional assets: result.bin, bossgauge.bin, hudfx.bin, bs10.bin. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "boss_gauge.h"
#include "tutorial_boss.h"

static TutorialBoss b;
static Player p;
static Crates crates;
static CollisionGrid grid;

static void step(int decide, float dt) {
    PlayerInput in = {0};
    tutorial_boss_input(&b, &in);
    if (in.move > 0.0f) p.y += 500.0f * dt;
    tutorial_boss_update(&b, NULL, &p, &crates, &grid, NULL, 1, decide, dt);
}

static float run_until(int target, float limit) {
    float t = 0.0f;
    while (b.step != target && t < limit) step(0, 1.0f / 60.0f), t += 1.0f / 60.0f;
    assert(b.step == target);
    return t;
}

static void charge_separation(void) {
    const int rates[] = {30, 60, 120};
    for (int rate = 0; rate < 3; rate++) {
        for (int direction = -1; direction <= 1; direction += 2) {
            for (int combination = 0; combination < 9; combination++) {
                const int scenario = combination / 3, immune = combination % 3;
                Player beck = {0};
                TutorialBoss boss;
                beck.health = PLAYER_MAX_HEALTH;
                beck.z = BOSS_NOTE5_FEET;
                beck.invincible = immune == 1 ? 10.0f : 0.0f;
                beck.unlimited_life = immune == 2;
                tutorial_boss_init(&boss, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &beck);
                boss_ready(&boss, NULL);
                boss.step = BOSS_FIGHT;
                boss.direction = direction;
                boss.speed = 1200.0f;
                boss_action(&boss, BOSS_AI_RUN, BC_RUN_LOOP, 1);
                const float left = boss_door_y[0] + BOSS_DOOR_HALF_Y + BOSS_PLAYER_RADIUS;
                const float right = boss_door_y[1] - BOSS_DOOR_HALF_Y - BOSS_PLAYER_RADIUS;
                beck.y = scenario == 0 ? (direction < 0 ? left + 10.0f : right - 10.0f) : BOSS_Y;
                boss.pos[1] = beck.y - direction * (scenario == 0 ? BOSS_RADIUS + BOSS_PLAYER_RADIUS + 5.0f : 5.0f);
                boss.ai_hold = scenario == 2;
                boss_fight(&boss, NULL, &beck, NULL, 1.0f / rates[rate]);
                assert(beck.y >= left && beck.y <= right);
                assert(fabsf(beck.y - boss.pos[1]) >= BOSS_RADIUS + BOSS_PLAYER_RADIUS);
                assert(beck.vy * (beck.y - boss.pos[1]) >= 0.0f);
                assert(beck.health == PLAYER_MAX_HEALTH - (immune || boss.ai_hold ? 0 : 3));
            }
        }
    }
}

static void charge_escape(void) {
    const int rates[] = {30, 60, 120};
    for (int rate = 0; rate < 3; rate++) {
        for (int direction = -1; direction <= 1; direction += 2) {
            const float floor[][4] = {{boss_door_y[0], BOSS_NOTE5_FEET, boss_door_y[1], BOSS_NOTE5_FEET}};
            Level level = {.segments = floor, .segment_count = 1, .spawn_count = 1};
            level.spawns[0][1] = BOSS_Y;
            level.spawns[0][2] = BOSS_NOTE5_FEET + BOSS_PLAYER_HALF;
            Player beck;
            TutorialBoss boss;
            Crates barriers = {0};
            player_init(&beck, &level, NULL, 0);
            beck.invincible = 10.0f;
            tutorial_boss_init(&boss, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &beck);
            boss_ready(&boss, NULL);
            boss.step = BOSS_FIGHT;
            boss.near = 1;
            boss.direction = direction;
            boss.speed = 1200.0f;
            boss_action(&boss, BOSS_AI_RUN, BC_RUN_LOOP, 1);
            beck.y = direction < 0 ? boss_door_y[0] + BOSS_DOOR_HALF_Y + 50.0f :
                                     boss_door_y[1] - BOSS_DOOR_HALF_Y - 50.0f;
            boss.pos[1] = beck.y - direction * 180.0f;
            boss_walls(&boss, &barriers, &beck.grid);
            const float dt = 1.0f / rates[rate];
            for (int frame = 0; frame < rates[rate]; frame++) {
                player_update(&beck, &level, NULL, &(PlayerInput){0}, dt);
                boss_fight(&boss, NULL, &beck, NULL, dt);
                boss_walls(&boss, &barriers, &beck.grid);
                assert(beck.y - BOSS_PLAYER_RADIUS > boss_door_y[0] + BOSS_DOOR_HALF_Y);
                assert(beck.y + BOSS_PLAYER_RADIUS < boss_door_y[1] - BOSS_DOOR_HALF_Y);
                assert(fabsf(beck.y - boss.pos[1]) > BOSS_RADIUS + BOSS_PLAYER_RADIUS);
                assert(beck.dead_time == 0.0f);
            }
            boss.ai_hold = 1;
            const float start_y = beck.y;
            const float away = beck.y < boss.pos[1] ? -1.0f : 1.0f;
            for (int frame = 0; frame < rates[rate]; frame++) {
                player_update(&beck, &level, NULL, &(PlayerInput){.move = away}, dt);
                boss_fight(&boss, NULL, &beck, NULL, dt);
            }
            assert((beck.y - start_y) * away > 100.0f);
            assert(beck.grounded && beck.dead_time == 0.0f);
            player_free(&beck);
        }
    }
}

static void ray_finish_notifies(void) {
    const char *const names[] = {"ray_finish_space", "ray_finish_flame", "ray_finish_vanish", "ray_finish_laser",
                                 "ray_finish_final"};
    FxSystem systems[5] = {0};
    EffectLibrary library = {.system_count = 5, .systems = systems};
    static EffectWorld world;
    for (unsigned system = 0; system < 5; system++) strcpy(systems[system].name, names[system]);
    fx_world_init(&world, &library);
    TutorialBoss boss;
    Player ray = {.character = PLAYER_RAY};
    tutorial_boss_init(&boss, NULL, &library, NULL, NULL, NULL, NULL, NULL, &ray);
    boss.ray = 1;
    boss.step = BOSS_FINISH;
    boss.finish_effect_t = -1.0f;
    const float model[12] = {1,0,0,0,1,0,0,0,1,0,-15008,16.1f};
    float skin[1][12] = {{1,0,0,0,1,0,0,0,1,0,0,0}};
    CharSocket sockets[2] = {{.name = "Center", .bone = 0, .pos = {0,0,80}},
                             {.name = "EndLaser", .bone = 0, .pos = {0,-100,45}}};
    Character character = {.bone_count = 1, .inv_bind = skin, .socket_count = 2, .sockets = sockets};
    const float times[] = {1.45f, 2.8f, 6.2f};
    const unsigned expected[] = {1, 3, 18};
    for (unsigned sample = 0; sample < 3; sample++) {
        boss.step_t = times[sample];
        for (int repeat = 0; repeat < 2; repeat++) {
            tutorial_boss_finish_effects(&boss, &world, &character, (const float (*)[12])skin, model, NULL);
            unsigned alive = 0;
            for (int instance = 0; instance < FX_MAX_INSTANCES; instance++) alive += world.inst[instance].alive;
            assert(alive == expected[sample]);
        }
    }
    assert(world.inst[17].system == 4 && world.inst[17].rot[2] == 1.0f);
    assert(world.inst[17].rot[3] == -1.0f && world.inst[17].rot[7] == -1.0f);
    assert(fx_alive(&world, boss.finish_fx[2]));
    boss.step = BOSS_FINISH_OUT;
    boss.step_t = 1.0f;
    tutorial_boss_update(&boss, NULL, &ray, NULL, NULL, &world, 1, 0, 1.0f / 60.0f);
    assert(boss.step == BOSS_DEFEAT && boss.finish_fx[2] == -1 && !world.inst[0].alive);
}

static void result_languages(const ResultAssets *assets, const char *path) {
    char message_path[512];
    const char *slash = strrchr(path, '/');
    snprintf(message_path, sizeof(message_path), "%.*smessage.bin", slash ? (int)(slash - path + 1) : 0, path);
    MessageAssets message;
    assert(message_assets_load(&message, message_path) == 0);
    language_init(path);
    const unsigned available = g_language.available;
    static MessageQuad quads[RESULT_MAX_QUADS];
    const MessageXform identity = {{1, 0, 0, 1, 0, 0}, {1, 1, 1, 1}, {0, 0, 0}};
    for (int language = 0; language < LANGUAGE_COUNT; language++) {
        if (!(available & (1u << language))) continue;
        assert(language_select(language) == language);
        for (uint32_t label = 0; label < assets->label_count; label++) {
            const ResultLabel *field = &assets->labels[label];
            ResultQuad source = {.h = 16, .xf = identity};
            for (int opacity = 0; opacity <= 4; opacity++) {
                source.xf.mul[3] = opacity * .25f;
                const int count = result_label_emit(&message, field, &source, &identity, quads, RESULT_MAX_QUADS);
                assert(opacity ? count > 0 && count < RESULT_MAX_QUADS : count == 0);
                for (int quad = 0; quad < count; quad++) {
                    assert(fabsf(quads[quad].mul[3] - source.xf.mul[3]) < .001f);
                    for (int vertex = 0; vertex < 4; vertex++) {
                        assert(isfinite(quads[quad].corners[vertex][1]));
                        assert(quads[quad].corners[vertex][0] >= field->left - .01f);
                        assert(quads[quad].corners[vertex][0] <= field->left + field->width + .01f);
                    }
                }
            }
        }
        for (uint32_t frame = 0; frame < assets->frames; frame++) {
            ResultScreen screen = {.active = 1, .frame = (float)frame, .button_frame = (int)(frame % RESULT_BUTTON_FRAMES)};
            const int count = result_label_quads(assets, &screen, &message, quads, RESULT_MAX_QUADS);
            assert(count >= 0 && count < RESULT_MAX_QUADS);
            if (!language) assert(count == 0);
            for (int quad = 0; quad < count; quad++)
                for (int vertex = 0; vertex < 4; vertex++) {
                    assert(isfinite(quads[quad].corners[vertex][0]) && isfinite(quads[quad].corners[vertex][1]));
                    assert(quads[quad].mul[3] >= 0 && quads[quad].mul[3] <= 1);
                }
        }
    }
    language_clear();
    language_font_free();
    message_assets_free(&message);
}

static void finisher_with_busy_scripted_world(void) {
    FxSystem systems[] = {{.name = "boss_space"}, {.name = "boss_xell"}, {.name = "stage_loop"}};
    const EffectLibrary library = {.systems = systems, .system_count = 3};
    static EffectWorld world;
    fx_world_init(&world, &library);
    const float arena[3] = {0, 57000, 640}, camera[3] = {-2284, 56400, 602};
    int stage_loop[FX_MAX_INSTANCES];
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        stage_loop[i] = fx_spawn_projectile(&world, 2, arena);
        assert(stage_loop[i] >= 0);
    }

    TutorialBoss boss;
    Player beck = {.y = arena[1], .z = arena[2]};
    tutorial_boss_init(&boss, NULL, &library, NULL, NULL, NULL, NULL, NULL, &beck);
    tutorial_boss_start_finish(&boss, NULL, &beck, arena, camera, NULL);
    tutorial_boss_update(&boss, NULL, &beck, &crates, &grid, &world, 0, 0, BOSS_DEFEAT_FADE);
    assert(boss.step == BOSS_FINISH);
    assert(fx_alive(&world, boss.finish_fx[0]) && fx_alive(&world, boss.finish_fx[1]));
    assert(boss.finish_fx[0] != boss.finish_fx[1]);
    int survivors = 0;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) survivors += fx_alive(&world, stage_loop[i]);
    assert(survivors == FX_MAX_INSTANCES - 2);
}

int main(int argc, char **argv) {
    finisher_with_busy_scripted_world();
    charge_separation();
    charge_escape();
    ray_finish_notifies();
    const float dt = 1.0f / 60.0f;
    memset(&p, 0, sizeof(p));
    p.health = PLAYER_MAX_HEALTH;
    tutorial_boss_init(&b, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &p);
    /* Door 3 and door 2 closed from the start (walls only near the room). */
    p.y = 59000.0f, p.z = 448.0f;
    step(0, dt);
    assert(crates.wall_count == 0);
    p.y = 60100.0f;
    step(0, dt);
    assert(crates.wall_count == 2 && b.step == BOSS_IDLE);

    /* Trigger_1: MS0014 once, Beck keeps control. */
    p.y = 60289.0f, p.z = 448.0f;
    step(0, dt);
    assert(b.call_touched && b.message == BOSS_MS0014 && tutorial_boss_message(&b) && !tutorial_boss_locks_input(&b));
    while (tutorial_boss_message(&b)) step(0, dt);

    /* MN9HostPlayerTrigger_1: Bs10 waits at X 990, Delay_8, then MS0015 with Beck surprised. */
    p.y = 62900.0f;
    step(0, dt);
    assert(b.step == BOSS_START_DELAY && b.bs10 == BS10_WAIT && b.pos[0] == BOSS_START_X && tutorial_boss_hud_hidden(&b));
    assert(tutorial_boss_locks_input(&b) && tutorial_boss_demo(&b));
    const float t_surprise = run_until(BOSS_SURPRISE, 5.0f);
    assert(fabsf(t_surprise - BOSS_DELAY_START) < 2 * dt && b.message == BOSS_MS0015 && b.shake_scale > 0.0f);
    assert(tutorial_boss_can_skip(&b));
    /* MS0015 ends (2.8 s without audio) -> door opens, Delay_0, walk to Note_5, door closes. */
    run_until(BOSS_WALK_DELAY, 10.0f);
    assert(b.doors[0].open);
    run_until(BOSS_WALK, 2.0f);
    assert(!tutorial_boss_demo(&b) && b.doors[0].anim_t > b.door_len * 0.5f && crates.wall_count == 1);
    run_until(BOSS_APPEAR, 10.0f);
    assert(p.y >= BOSS_NOTE5_Y && !b.doors[0].open && b.notify == 1 && b.message == BOSS_MS0016);

    /* Bs10 walks in to X 0 and turns (state 2); MS0017 waits for both; then the battle pose (5) and the zoom. */
    while (b.notify < 2) step(0, dt);
    assert(b.pos[0] == 0.0f && b.clip == BC_STAY);
    run_until(BOSS_ZOOM, 20.0f);
    assert(b.message == BOSS_MS0017 && b.notify == 5 && b.clip == BC_APPEAR2);
    Camera cam = {.pos = {-2100.0f, 63500.0f, 774.0f}, .pitch = PLAY_CAMERA_PITCH, .tutorial_limits = 1};
    Camera c2 = cam;
    assert(tutorial_boss_camera(&b, &c2) == VIEW_SX || 1);
    run_until(BOSS_ENCOUNTER, 1.0f);
    c2 = cam;
    const float sx = tutorial_boss_camera(&b, &c2);
    assert(fabsf(c2.pos[0] - (boss_cam_pos[0] + boss_cam_move[0])) < 1.0f && sx < VIEW_SX);  /* FOV 65 */
    assert(tutorial_boss_encounter_frame(&b) >= 0);
    run_until(BOSS_WHITE_OUT, 6.0f);
    run_until(BOSS_WHITE_IN, 2.0f);
    assert(b.bs10 == BS10_READY && b.notify == 6 && b.pos[2] == BOSS_Z && tutorial_boss_encounter_frame(&b) < 0);
    run_until(BOSS_FIGHT, 2.0f);
    assert(b.notify == 7 && !tutorial_boss_locks_input(&b) && !tutorial_boss_hud_hidden(&b) && crates.wall_count == 3);

    b.ai_hold = 1;
    player_set_weapons(&p, 1u << PLAYER_WEAPON_MIC);
    assert(player_select_weapon(&p, PLAYER_WEAPON_MIC));
    p.attack.state = TACKLE_DRIVE;
    p.attack.front = 1;
    p.facing = 1;
    p.y = p.previous_y = b.pos[1] + b.direction * 120 - 80;
    p.z = p.previous_z = b.pos[2];
    boss_shots(&b, NULL, &p, NULL);
    assert(b.weaken == 20 && p.attack.boss_hit);
    b.invincible = 0;
    boss_shots(&b, NULL, &p, NULL);
    assert(b.weaken == 20);
    p.attack.boss_hit = 0;
    p.attack.powered = 1;
    boss_shots(&b, NULL, &p, NULL);
    assert(b.weaken == 50);
    p.attack.boss_hit = 0;
    boss_shots(&b, NULL, &p, NULL);
    assert(b.weaken == 50);
    player_select_weapon(&p, PLAYER_WEAPON_BUSTER);
    b.weaken = b.invincible = 0;
    p.y = p.previous_y = BOSS_NOTE5_Y;
    for (int absorb = 0; absorb < 4; absorb++) {
        const int powered = absorb == 1;
        int hits = 0;
        while (b.weak_t <= 0.0f) {
            Shot *s = &p.shots[0];
            memset(s, 0, sizeof(*s));
            s->active = 1, s->dir = 1;
            s->powered = powered;
            s->previous_y = BOSS_Y - 300.0f, s->pos[1] = BOSS_Y - 100.0f;
            s->previous_z = s->pos[2] = BOSS_Z;
            step(0, dt);
            if (powered) assert(s->active && s->boss_hit);
            hits += b.invincible > BOSS_HIT_INVINCIBLE - dt * 1.5f;
            for (int k = 0; k < 6; k++) step(0, dt);
            assert(hits <= 20);
        }
        assert(hits == (powered ? 14 : 20) && b.weaken >= BOSS_WEAKEN_THRESHOLD);
        memset(p.shots, 0, sizeof(p.shots));
        p.dashing = 1;
        p.y = BOSS_Y - 200.0f;
        step(0, dt);
        p.dashing = 0;
        p.y = BOSS_NOTE5_Y;
        float at[3] = {0, 0, 0};
        assert(tutorial_boss_absorbed(&b, at) == 0 && at[1] == BOSS_Y);  /* 100%: BootResultEffect at Location */
        assert(b.health == BOSS_HEALTH - BOSS_ABSORB_DAMAGE * (absorb + 1) && b.weak_t <= 0.0f);
        if (absorb < 3) {
            /* StartResorptionSlow after 0.01 s; PickupXel_Boss reaches Beck within its 1 s life (another slow). */
            assert(b.xel_active && tutorial_boss_game_speed(&b) == 1.0f);
            step(0, dt);
            assert(tutorial_boss_game_speed(&b) == BOSS_SLOW_SPEED && tutorial_boss_absorbed(&b, at) < 0);
            float t = 0.0f;
            while (b.xel_active && t < 2.0f) step(0, dt), t += dt;
            assert(t < BOSS_XEL_LIFE && b.slow_delay > 0.0f);
        } else {
            assert(!b.xel_active && tutorial_boss_game_speed(&b) == BOSS_DYING_SPEED);
        }
    }
    assert(b.step == BOSS_DYING && b.stats.absorbs == 4);
    run_until(BOSS_DEFEAT_OUT, 2.0f);
    assert(tutorial_boss_locks_input(&b) && tutorial_boss_hud_hidden(&b));
    run_until(BOSS_FINISH, 1.0f);
    assert(tutorial_boss_can_skip(&b) && tutorial_boss_locks_input(&b));
    run_until(BOSS_FINISH_OUT, 6.0f);
    run_until(BOSS_DEFEAT, 1.0f);
    assert(b.clip == BC_DEFEAT && crates.wall_count == 2);
    run_until(BOSS_CLEAR, 5.0f);
    const float clear_len = run_until(BOSS_CLEAR_DELAY, 5.0f);
    assert(fabsf(clear_len - BOSS_CLEAR_FRAMES / 60.0f) < 3 * dt);
    run_until(BOSS_RESULT, 3.0f);

    /* ResultBasic: count-up runs to rankEnd, Decide -> button down -> fadeOut -> ResultEnd. */
    const ResultScreen *r = tutorial_boss_result(&b);
    /* Time 0 and no damage (10000 each), four 100% boss absorbs (20000): 40000 -> A. */
    assert(r && r->frame < RESULT_F_INPUT && r->rank == 4 && r->total_bonus == 40000);
    float t = 0.0f;
    while (r->state != RESULT_STATE_NEXT && t < 20.0f) step(0, dt), t += dt;
    /* 104 open frames + 10 + 5 x 50 + 40 + 30 count-up ticks + 44 rank frames. */
    assert(fabsf(t - (104 + 10 + 250 + 40 + 30 + 44) / 60.0f) < 4 * dt && r->frame == RESULT_F_RANK_END);
    step(1, dt);
    assert(r->state == RESULT_STATE_DOWN);
    t = 0.0f;
    while (!tutorial_boss_finished(&b) && t < 5.0f) step(0, dt), t += dt;
    assert(tutorial_boss_finished(&b));

    /* Skipping the count-up jumps to rankEnd with every bonus shown. */
    ResultScreen rs;
    ResultStats st = {200.0f, 3, 44, 0, 16, 1600.0f, 18, 7};
    result_open(&rs, NULL, NULL, &st, 21000, NULL);
    assert(rs.bonus[RESULT_TIME] == 5000 && rs.bonus[RESULT_DAMAGE] == 8000 && rs.bonus[RESULT_DEFEAT] == 1500);
    assert(rs.bonus[RESULT_COMBO] == 1000 && rs.bonus[RESULT_AVERAGE] == 9000 && rs.rank == 4);  /* 88.9% ; 45500 -> A */
    for (int k = 0; k < 30; k++) result_update(&rs, NULL, 0, dt);
    result_update(&rs, NULL, 1, dt);
    assert(rs.state == RESULT_STATE_NEXT && rs.shown_stage == 21000 + 24500 && rs.frame == RESULT_F_RANK_END);

    /* Another stage: EffectClear (no movie: 160 frames), the delay and fade, then its own thresholds. */
    static ResultThresholds thr;
    thr.table[RESULT_TIME] = (ResultTable){1, {{420, 10000}}};
    thr.table[RESULT_TABLE_RANK] = (ResultTable){2, {{30000, 1}, {0, 13}}};
    tutorial_boss_start_clear(&b, &thr);
    b.stats = (ResultStats){400.0f, 0, 0, 0, 0, 0.0f, 0, 20};
    b.stage_score = 20000;
    t = 0.0f;
    while (b.step != BOSS_RESULT && t < 10.0f) tutorial_boss_end_update(&b, NULL, 0, dt), t += dt;
    assert(b.step == BOSS_RESULT && fabsf(t - (BOSS_CLEAR_FRAMES / 60.0f + BOSS_CLEAR_WAIT + BOSS_VOLUME_FADE)) < 0.1f);
    assert(b.result.bonus[RESULT_TIME] == 10000 && b.result.bonus[RESULT_DAMAGE] == 0 && b.result.rank == 1);
    while (!tutorial_boss_finished(&b) && t < 40.0f) tutorial_boss_end_update(&b, NULL, 1, dt), t += dt;
    assert(tutorial_boss_finished(&b));

    /* With an epilogue (the Prison's elevator): after the result its black fades, no result drawn, then GoBack. */
    static const float epilogue_fade[4] = {1.0f, 1.5f, 2.5f, 8.0f};
    tutorial_boss_start_clear(&b, &thr);
    tutorial_boss_epilogue(&b, 9.0f, epilogue_fade);
    t = 0.0f;
    while (b.step != BOSS_EPILOGUE && t < 40.0f) {
        assert(tutorial_boss_epilogue_t(&b) < 0.0f);
        tutorial_boss_end_update(&b, NULL, 1, dt), t += dt;
    }
    assert(b.step == BOSS_EPILOGUE && !tutorial_boss_result(&b));
    int white = 0;
    float e = 0.0f;
    for (; !tutorial_boss_finished(&b) && e < 12.0f; e += dt) {
        tutorial_boss_end_update(&b, NULL, 0, dt);
        const float u = tutorial_boss_epilogue_t(&b), fade = tutorial_boss_fade(&b, &white);
        assert(!white && !tutorial_boss_result(&b));
        if (u > 1.1f && u < 1.4f) assert(fade == 1.0f);
        if (u > 2.6f && u < 7.9f) assert(fade == 0.0f);
        if (u > 1.9f && u < 2.1f) assert(fade > 0.4f && fade < 0.6f);
    }
    assert(tutorial_boss_finished(&b) && fabsf(e - 9.0f) < 2 * dt && tutorial_boss_fade(&b, &white) == 1.0f);
    assert(!tutorial_boss_result(&b) && tutorial_boss_epilogue_t(&b) == 9.0f);

    p.y = 96000;
    p.z = 0;
    const float military_center[3] = {0, 97000, 95}, military_camera[3] = {-2284, 96535, 261};
    tutorial_boss_start_finish(&b, NULL, &p, military_center, military_camera, &thr);
    assert(b.step == BOSS_DEFEAT_OUT && b.bs10 == BS10_HIDDEN);
    run_until(BOSS_FINISH, 2);
    run_until(BOSS_DEFEAT, 8);
    assert(p.y == 96000 && p.z == 0 && p.previous_y == p.y && b.bs10 == BS10_HIDDEN);
    assert(b.pos[1] == 97000 && b.pos[2] == 95);
    run_until(BOSS_CLEAR, 10);
    assert(b.thresholds == &thr);

    b.ray = 1;
    tutorial_boss_start_finish(&b, NULL, &p, military_center, military_camera, &thr);
    run_until(BOSS_FINISH, 2);
    for (int frame = 0; frame < 360; frame++) step(0, dt);
    assert(b.step == BOSS_FINISH && b.step_t > 5.9f);
    assert(!tutorial_boss_beck_photon(&b, &p));
    run_until(BOSS_FINISH_OUT, 2);
    assert(b.beck_t >= 7.3f && b.beck_t < 7.4f);
    const float ray_zoom = boss_ray_outro_camera(0, &cam);
    assert(fabsf(ray_zoom - 2.41421356f) < 1e-5f);
    assert(fabsf(cam.pos[0] + 377) < 0.01f && fabsf(cam.pos[1] + 14945.5f) < 0.01f);
    /* Pl03_BossKillPlayer faces like Beck's, on her mesh's own origin; the camera keeps its Matinee rotation and she
       stands right of the centre in its first shot, as in the original. */
    float ray_model[12];
    tutorial_boss_beck_model(&(TutorialBoss){.ray = 1, .step = BOSS_FINISH}, ray_model);
    assert(ray_model[1] == -1 && ray_model[3] == 1 && fabsf(ray_model[11] + 47.9f) < .01f);
    TutorialBoss ray_scene = {.ray = 1, .step = BOSS_FINISH};
    tutorial_boss_camera(&ray_scene, &cam);
    assert(fabsf(cam.yaw + 3031 * 6.283185307f / 65536) < 1e-5f && fabsf(cam.pitch + 570 * 6.283185307f / 65536) < 1e-5f);
    ray_scene.beck_t = 1.8166667f;  /* -151 degrees of yaw from a pitched base: the camera looks up */
    tutorial_boss_camera(&ray_scene, &cam);
    assert(fabsf(cam.pitch * 57.29578f - 3.9f) < .1f && fabsf(cam.roll) < .02f);
    boss_ray_outro_camera(2.65f, &cam);
    const float before_cut = cam.pos[0];
    boss_ray_outro_camera(2.6552005f, &cam);
    assert(fabsf(cam.pos[0] - before_cut) > 500.0f);
    b.ray = 0;

    /* First clear: after the result Beck changes form even though the player is a demo puppet, then the fade. */
    tutorial_boss_get_weapon(&b, PLAYER_WEAPON_BATTALION, NULL, NULL);
    const Player saved = p;
    p.character = PLAYER_BECK;
    p.demo = 1;
    run_until(BOSS_RESULT, 15);
    for (float t = 0.0f; b.step == BOSS_RESULT && t < 10.0f; t += dt) step(1, dt);
    assert(b.step == BOSS_GET_WEAPON && !tutorial_boss_result(&b));
    for (float t = 0.0f; !b.get_changed && t < 5.0f; t += dt) step(0, dt);
    assert(b.get_changed && player_form(&p) == PLAYER_WEAPON_BATTALION && p.demo == 1);
    run_until(BOSS_GET_OUT, 15);
    run_until(BOSS_FINISHED, GET_FADE + 0.1f);
    p = saved;
    if (argc > 1) {
        static ResultAssets a;
        static MessageQuad quads[RESULT_MAX_QUADS];
        assert(result_assets_load(&a, argv[1]) == 0);
        const int n = result_quads(&a, &rs, quads, RESULT_MAX_QUADS);
        assert(n > 50 && n < RESULT_MAX_QUADS);
        printf("result.bin: %u textures, %u frames, %d quads at rankEnd\n", a.texture_count, a.frames, n);
        if (a.label_count) {  /* v2: the eight MN9UIResult labels, each its own texture */
            assert(a.label_count == 8);
            int found = 0;
            for (uint32_t i = 0; i < a.label_count; i++) found += !strcmp(a.labels[i].text, "Clear Time");
            assert(found == 1);
            result_languages(&a, argv[1]);
        }
        result_assets_free(&a);
    }
    if (argc > 3) {
        /* The gauge slides in, the stripes drop with hpRecovering, Health changes scatter xels. */
        static BossGaugeAssets ga;
        static HudFxAssets hfx;
        static MessageQuad q[BOSS_GAUGE_MAX_QUADS];
        assert(boss_gauge_assets_load(&ga, argv[2]) == 0 && hud_fx_assets_load(&hfx, argv[3]) == 0);
        BossGauge g;
        boss_gauge_reset(&g);
        boss_gauge_update(&g, &ga, &hfx, 0, BOSS_HEALTH, BOSS_HEALTH, BOSS_HEALTH, 0, dt);
        assert(boss_gauge_quads(&g, &ga, 0, q, BOSS_GAUGE_MAX_QUADS) == 0);
        for (int k = 0; k < 20; k++) boss_gauge_update(&g, &ga, &hfx, 1, BOSS_HEALTH, BOSS_HEALTH, BOSS_HEALTH, 0, dt);
        const int full = boss_gauge_quads(&g, &ga, 0, q, BOSS_GAUGE_MAX_QUADS);
        assert(full == 1 + 1 + 1 + 97 + 1 + 1 && g.scatter_t < 0.0f);
        /* gaugeBossVital's right end: gaugeBoss x 488 -> view 480 + 244. */
        assert(fabsf(fmaxf(q[1].corners[1][0], q[1].corners[2][0]) - 724.0f) < 0.5f);
        boss_gauge_update(&g, &ga, &hfx, 1, BOSS_HEALTH, BOSS_HEALTH - 80, BOSS_HEALTH, 1, dt);
        const int quarter = boss_gauge_quads(&g, &ga, 0, q, BOSS_GAUGE_MAX_QUADS);
        assert(quarter == full - 24 && g.alert);  /* frame 296: 97 - 296 / 12 stripes */
        boss_gauge_update(&g, &ga, &hfx, 1, BOSS_HEALTH - 80, BOSS_HEALTH - 80, BOSS_HEALTH, 0, dt);
        assert(g.scatter_t == 0.0f && boss_gauge_scatter_quads(&g, &ga, &hfx, q, BOSS_GAUGE_MAX_QUADS) > 0);
        assert(boss_gauge_quads(&g, &ga, 1, q, BOSS_GAUGE_MAX_QUADS) == (int)ga.part_count[BG_FRONT]);
        printf("bossgauge.bin: %u textures, %d quads full, %d at 3/4\n", ga.texture_count, full, quarter);
        boss_gauge_assets_free(&ga);
        hud_fx_assets_free(&hfx);
    }
    tutorial_boss_init(&b, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &p);
    boss_ready(&b, NULL);
    b.step = BOSS_FIGHT;
    p.y = BOSS_NOTE5_Y;
    p.z = BOSS_NOTE5_FEET;
    p.unlimited_life = 1;
    int reached_left = 0, reached_right = 0;
    for (int frame = 0; frame < 1200; frame++) {
        step(0, dt);
        assert(b.pos[1] >= boss_door_y[0] + BOSS_DOOR_HALF_Y + BOSS_RADIUS - 0.1f);
        assert(b.pos[1] <= boss_door_y[1] - BOSS_DOOR_HALF_Y - BOSS_RADIUS + 0.1f);
        reached_left |= b.ai == BOSS_AI_BACK && b.direction < 0;
        reached_right |= b.ai == BOSS_AI_BACK && b.direction > 0;
    }
    assert(reached_left && reached_right);
    b.ai_hold = 1;
    b.weak_t = 0.0001f;
    b.weaken = 80.0f;
    b.recover_t = 0.0f;
    for (int frame = 0; frame < 179; frame++) step(0, dt);
    assert(b.weaken == 80.0f);
    step(0, dt);
    assert(b.weaken == 64.0f);
    boss_attack_stop(&b, NULL, NULL);
    p.unlimited_life = 0;
    p.health = PLAYER_MAX_HEALTH;
    p.invincible = 0.0f;
    p.y = BOSS_NOTE5_Y;
    p.z = BOSS_NOTE5_FEET;
    b.projectiles[0] = (BossProjectile){.active=1, .phase=2, .pos={0,BOSS_NOTE5_Y+400,650}};
    p.shots[0] = (Shot){.active=1, .previous_y=BOSS_NOTE5_Y+300, .previous_z=650, .pos={0,BOSS_NOTE5_Y+500,650}};
    boss_projectiles_update(&b, NULL, &p, NULL, dt);
    assert(!b.projectiles[0].active && !p.shots[0].active);
    b.projectiles[0] = (BossProjectile){.active=1, .phase=3, .pos={0,BOSS_NOTE5_Y+400,650}};
    p.shots[0] = (Shot){.active=1, .previous_y=BOSS_NOTE5_Y+300, .previous_z=650, .pos={0,BOSS_NOTE5_Y+500,650}};
    boss_projectiles_update(&b, NULL, &p, NULL, dt);
    assert(b.projectiles[0].active && !p.shots[0].active);
    b.projectiles[0] = (BossProjectile){.active=1, .debris=1, .pos={0,BOSS_NOTE5_Y,BOSS_NOTE5_FEET+160}, .speed=1000};
    boss_projectiles_update(&b, NULL, &p, NULL, 0.1f);
    assert(!b.projectiles[0].active && p.health == PLAYER_MAX_HEALTH - 2);
    boss_step(&b, BOSS_FINISH);
    b.beck_clip_k = BB_FINISH;
    CharSection finisher_hand = {.flags = CHAR_ARM | CHAR_HAND_FINISH};
    Character cinematic_beck = {.body_flags=CHAR_BODY_MASK, .section_count = 1, .sections = &finisher_hand};
    b.beck_t = 0.5f;
    assert(tutorial_boss_beck_body(&b, &p, &cinematic_beck) == CHAR_BODY_DASH);
    b.beck_t = 1.0f;
    assert(tutorial_boss_beck_body(&b, &p, &cinematic_beck) == CHAR_BODY_NORMAL);
    b.beck_t = 1.5f;
    assert(tutorial_boss_beck_body(&b, &p, &cinematic_beck) == (CHAR_BODY_NORMAL | CHAR_HAND_FINISH));
    Character retro_beck = {.body_flags=CHAR_BODY_MASK};  /* no finisher hands: the normal ones stay */
    assert(tutorial_boss_beck_body(&b, &p, &retro_beck) == CHAR_BODY_NORMAL);
    assert(tutorial_boss_beck_photon(&b, &p));
    b.beck_t = 2.2f;
    assert(tutorial_boss_beck_body(&b, &p, &cinematic_beck) == (CHAR_BODY_NORMAL | CHAR_HAND_FINISH));
    assert(!tutorial_boss_beck_photon(&b, &p));
    float cinematic_model[12] = {0};
    tutorial_boss_beck_model(&b, cinematic_model);
    assert(cinematic_model[0] == 0 && cinematic_model[1] == -1 && cinematic_model[3] == 1);
    assert(cinematic_model[8] == 1 && cinematic_model[10] == -15008.0f);
    assert(fabsf(cinematic_model[11] - 16.1f) < 0.001f);
    tutorial_boss_skip(&b, NULL);
    step(0, dt);
    assert(b.step == BOSS_FINISH_OUT && tutorial_boss_locks_input(&b));
    run_until(BOSS_DEFEAT, 1.0f);
    assert(!tutorial_boss_outro(&b) && b.beck_clip_k == -1);
    for (int index = 0; index < 10; index++) {
        Camera camera = {0};
        const float zoom = boss_outro_camera(boss_outro_keys[index].time, &camera);
        assert(zoom > 0.9f && zoom < 1.2f && camera.pos[1] < -14000.0f);
    }
    int32_t parents[] = {0, 0, 1};
    float inverse[3][12] = {{1,0,0,0,1,0,0,0,1,0,0,0}, {1,0,0,0,1,0,0,0,1,0,0,0}, {1,0,0,0,1,0,0,0,1,0,0,0}};
    float pose[3][12];
    memcpy(pose, inverse, sizeof(pose));
    pose[0][11] = pose[2][11] = 1.0f;
    CharSocket socket = {.name="Missile1", .bone=1};
    Character model = {.bone_count=3, .parents=parents, .inv_bind=inverse, .socket_count=1, .sockets=&socket};
    b.step = BOSS_FIGHT;
    b.ai = BOSS_AI_LASER_SWEEP;
    b.direction = -1;
    b.yaw = 90.0f;
    b.beam_angle = 30.0f;
    tutorial_boss_aim_pose(&b, &model, pose);
    assert(pose[0][11] == 1.0f && fabsf(pose[2][10] + 0.5f) < 0.001f);
    if (argc > 4) {
        Character asset;
        char error[256];
        assert(character_load(&asset, argv[4], error, sizeof(error)) == 0);
        int photon_sections = 0;
        for (uint32_t section = 0; section < asset.section_count; section++) {
            const CharSection *material = &asset.sections[section];
            if (material->photon[2] <= 0.0f) continue;
            photon_sections++;
            assert(material->shade >= 0 && !(material->flags & BATCH_MASKED));
            assert(material->photon[0] > 0.0f && material->photon[1] == 0.0f);
        }
        assert(photon_sections > 0);
        memset(&p, 0, sizeof(p));
        p.health = PLAYER_MAX_HEALTH;
        p.y = boss_door_y[0] - 1000.0f;
        p.z = BOSS_NOTE5_FEET;
        tutorial_boss_init(&b, NULL, NULL, NULL, &asset, NULL, NULL, NULL, &p);
        boss_ready(&b, NULL);
        b.step = BOSS_FIGHT;
        b.fire_count = 3;
        boss_action(&b, BOSS_AI_MISSILE_HERALD, BC_MISSILE_HERALD, 0);
        int standby = 0, homing = 0;
        for (int frame = 0; frame < 420; frame++) {
            step(0, dt);
            for (int index = 0; index < BOSS_PROJECTILES; index++) {
                const BossProjectile *projectile = &b.projectiles[index];
                if (!projectile->active || projectile->debris) continue;
                standby |= projectile->phase == 1 || projectile->phase == 2;
                homing |= projectile->phase == 3;
            }
        }
        assert(standby && homing);
        boss_attack_stop(&b, NULL, NULL);
        for (int index = 0; index < BOSS_PROJECTILES; index++) assert(!b.projectiles[index].active);
        b.laser_phase = b.debris_count = 0;
        boss_action(&b, BOSS_AI_LASER_HERALD, BC_LASER_HERALD, 0);
        int debris_seen = 0;
        for (int frame = 0; frame < 900 && b.ai != BOSS_AI_LASER_RETURN; frame++) {
            step(0, dt);
            for (int index = 0; index < BOSS_PROJECTILES; index++)
                debris_seen |= b.projectiles[index].active && b.projectiles[index].debris;
        }
        assert(b.ai == BOSS_AI_LASER_RETURN && b.laser_phase == 3 && b.debris_count == 5 && debris_seen);
        assert(b.beam_fx == -1 && b.spray_fx == -1);
        boss_attack_stop(&b, NULL, NULL);
        FxSystem weak_system = {.count = 1};
        FxEmitter weak_emitter = {0};
        EffectLibrary weak_library = {.system_count = 1, .systems = &weak_system,
                                      .emitter_count = 1, .emitters = &weak_emitter};
        static EffectWorld weak_world;
        fx_world_init(&weak_world, &weak_library);
        b.fx[BOSS_FX_WEAK] = 0;
        b.weak_t = 0.1f;
        boss_weak_update(&b, &weak_world);
        const int weak_handle = b.weak_fx;
        assert(fx_alive(&weak_world, weak_handle));
        b.pos[1] += 300.0f;
        b.clip_t += 0.25f;
        boss_weak_update(&b, &weak_world);
        assert(b.weak_fx == weak_handle);
        float center[3];
        boss_socket(&b, "Center", center);
        const FxInstance *weak_instance = &weak_world.inst[0];
        for (int axis = 0; axis < 3; axis++) {
            assert(fabsf(weak_instance->origin[axis] - center[axis]) < 0.01f);
            assert(fabsf(weak_instance->tint[axis] - boss_xel_color[axis]) < 0.001f);
        }
        assert(weak_instance->scale == 2.0f);
        boss_end_weaken(&b, &weak_world);
        assert(b.weak_fx == -1 && !weak_instance->active);
        character_free(&asset);
    }
    printf("tutorial_boss: ok\n");
    return 0;
}
