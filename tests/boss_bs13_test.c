#include <assert.h>

#include "arena_boss.h"
#include "bs13_stream.h"
#include "bs13_xel_square.h"

#define DT (1.0f / 60.0f)

static BossBs05 boss;
static Player player;
static int health;

static void reset(void) {
    bs13_init_stage(&boss, NULL, NULL, NULL);
    player = (Player){0};
    player.health = 100;
    player.y = BS13_TRIGGER_Y;
    player.z = BS13_GROUND;
    health = BS13_HEALTH;
    boss.y = boss.d13.limits[1] - 87.5f;
    boss.z = BS13_GROUND + BS13_RADIUS + 10;
    boss.d13.talk = 0;
    bs13_stay(&boss);
}

static void step(void) {
    bs13_update(&boss, &player, NULL, NULL, &health, DT);
}

static void demo_core_dive(const Character *core) {
    reset();
    Bs13Data *d = &boss.d13;
    d->demo_core_model = core;
    d->core[0] = -500;
    d->core[1] = d->center_y;
    d->core[2] = d->ground + 338;
    bs13_cloud_dies(&boss);
    d->se_count = d->fx_count = 0;
    const char *clip;
    float time, model[12], skin[128][12], center[3];
    int loop;
    assert(core->bone_count <= 128);
    LevelVertex *vertices = malloc(core->vertex_count * sizeof(*vertices));
    assert(vertices);
    /* Start at the goal so the two waits are the only lead-in. Sample between cooked keys too. */
    for (int i = 0; i < 140; i++) {
        d->phase_t = 4 + i * DT;
        bs13_demo_core_update(&boss);
        const int draw = bs13_core_pose(&boss, &clip, &time, &loop, model);
        assert(draw == (i < 70));
        assert((d->core_stage == BS13_DEMO_CORE_GONE) == (i >= 130));
        if (!draw) continue;
        const AnimLayer layer = {character_clip(core, clip), time, loop};
        assert(layer.clip >= 0 && !loop);
        character_pose(core, NULL, &layer, 1, NULL, 0, 0, skin);
        assert(character_socket(core, "Center", (const float (*)[12])skin, model, center));
        for (int k = 0; k < 3; k++) assert(fabsf(center[k] - d->demo_core_center[k]) < .01f);
        if (i == 20) { /* The low left sweep is behind the blocks. */
            assert(center[0] < -850 && center[1] < d->center_y - 400 && center[2] < d->ground + 64);
            assert(!d->demo_core_floor_hit);
        }
        if (i == 54) assert(center[1] > d->center_y + 800 && center[2] > d->ground + 600);
        if (i == 68) {
            assert(fabsf(center[0] + 100) < 20 && center[1] > d->center_y + 400);
            character_skin(core, (const float (*)[12])skin, model, NULL, vertices);
            float top = -INFINITY;
            for (uint32_t j = 0; j < core->vertex_count; j++) top = fmaxf(top, vertices[j].pos[2]);
            /* At 68/60 s the shrinking wings still clear the floor, but the root is below it. */
            assert(center[2] < d->ground - 70 && top > d->ground + 60 && top < d->ground + 65);
        }
    }
    free(vertices);
    assert(d->fx_count == 1 && !strcmp(d->fx[0], "bs13_permeate"));
    assert(d->fx_pos[0][1] > d->center_y + 450 && d->fx_pos[0][2] == d->ground);
    assert(d->se_count == 2 && !strcmp(d->se[1], "bs13_floor_in"));
}

static void wurm_transition(unsigned route, int skip, const Character *worm, const Character *core) {
    reset();
    Bs13Data *d = &boss.d13;
    d->worm_model = worm;
    d->demo_core_model = core;
    player.character = route & COLO_WURM_RAY ? PLAYER_RAY : PLAYER_BECK;
    player.grounded = 1;
    player.y = BS13_WURM_NOTE17 + 210;
    d->core[0] = 0;
    d->core[1] = d->center_y + 100;
    d->core[2] = d->ground + 720;
    bs13_cloud_dies(&boss);
    unsigned seen = 0;
    int trembled = 0, heavy = 0, shaken = 0;
    for (int i = 0; i < 60 * 45 && d->phase != BS13_PHASE_WORM; i++) {
        player.y += bs13_wurm_walk(d, &player) * 400 * DT;
        step();
        if (d->phase == BS13_PHASE_CLOUD_DEAD) {
            seen |= 1u << d->core_stage;
            if (d->core_stage < BS13_DEMO_CORE_GONE) assert(!d->wurm_cine.core_dead);
        }
        if (d->phase == BS13_PHASE_WORM_INTRO) {
            seen |= 1u << 5;
            assert(!arena_boss_gauge(STAGE_COLOSSEUM, &boss) && bs13_scene(&boss));
            if (d->worm_appearance_t >= 0) seen |= 1u << 6;
            if (d->worm_appearance_t >= 1 && d->worm_appearance_t < 2.2f) {
                assert(!strcmp(d->wmain, "Bs13B_Appearance2_wam_M"));
                assert(fabsf(d->wmain_t + 1 - d->worm_appearance_t) < .0001f);
                assert(d->whead_t == d->wmain_t);
            }
            if (skip && colo_wurm_cinema_can_skip(&d->wurm_cine))
                assert(colo_wurm_cinema_skip(&d->wurm_cine, NULL, NULL));
        }
        trinity_wurm_cinema(&boss, &player, &health, route, NULL, NULL, NULL, DT);
        if (d->wurm_cine.notify == COLO_WURM_READY) assert(d->phase == BS13_PHASE_WORM_INTRO);
        if (d->phase == BS13_PHASE_WORM_INTRO) {  /* a tremble first, one heavy hit, then shaking on */
            const GameRumbleCue cue = bs13_rumble(&boss, DT);
            if (!heavy) trembled += cue == RUMBLE_LIGHT;
            else shaken += cue == RUMBLE_THUD;
            heavy += cue == RUMBLE_HEAVY;
        }
        d->fx_count = d->se_count = 0;
    }
    assert((seen & 63) == 63 && (skip || (seen & 64)));
    assert(d->demo_core_floor_hit);
    if (!skip) assert(trembled > 60 && heavy == 1 && shaken > 30);
    assert(d->phase == BS13_PHASE_WORM && d->wurm_cine.step == COLO_WURM_CINE_DONE);
    assert(player.y == BS13_BECK_Y && player.facing == 1 && d->segments == 15);
    assert(!bs13_scene(&boss) && arena_boss_gauge(STAGE_COLOSSEUM, &boss));
}

static void trinity_intro(StageDialogue *dialogue, AudioBank *bank) {
    reset();
    Level level = {.has_colo_battle_barrier = 1, .plane_x = 200};
    StageDialogueRun run;
    TutorialBoss fx = {0};
    StageDialogue empty = {0};
    stage_dialogue_reset(&run, dialogue ? dialogue : &empty, bank, NULL);
    bs13_init_stage(&boss, NULL, &level, bank);
    assert(!bs13_intro_foreground(&boss));
    boss.state = BS05_INTRO;
    const Bs13Data *d = &boss.d13;
    int seen = 0, spoken = 0;
    const float start_z = boss.z, rush_y = boss.y;
    assert(!bs13_intro_foreground(&boss));
    assert(boss.plane_x == 0 && rush_y == BS13_RIGHT - 120 - 10 - 87.5f && start_z == BS13_GROUND - 3 * 120);
    assert(d->limits[0] == BS13_LEFT + 120 + 10 + 128 && d->limits[1] == BS13_RIGHT - 120 - 10 - 128);
    for (int i = 0; i < 60 * 100 && boss.state == BS05_INTRO; i++) {
        trinity_stage(&boss, &run, &level, &player);
        step();
        if (i < 89) assert(boss.z == start_z && !stage_dialogue_busy(&run, 9));
        if (i == 105) assert(boss.z > start_z && !stage_dialogue_busy(&run, 9));
        trinity_barrier(&boss, &level);
        arena_boss_card(STAGE_COLOSSEUM, &boss, &fx, NULL, NULL, &run);
        stage_dialogue_update(&run, NULL, &player, 1, DT);
        if (run.current >= 0) {
            int id = run.data->messages[run.current].id;
            if (id >= 9 && id <= 13) {
                if (id == 9 && !(spoken & 1)) {
                    assert(!strcmp(d->anim, "Bs13A_Appearance_Stay"));
                    assert(d->anim_t >= 1 && d->anim_t < 1.1f);
                }
                if (id == 10) assert(d->intro_clock >= BS13_BITE_JUMP);
                if (id == 13 && !(spoken & 16)) assert(bs05_showing_encounter(&boss));
                spoken |= 1 << (id - 9);
            }
        }
        Camera cam = {0};
        const float sx = trinity_intro_camera(&boss, &cam);
        if (d->intro_step == BS13_INTRO_BITE && d->intro_clock < BS13_BITE_JUMP) {
            seen |= 1;
            assert(!strcmp(d->anim, "Bs13A_Rush") && d->vy == -900);
            assert(fabsf(boss.y - (rush_y - 900 * d->intro_clock)) < .1f && cam.pos[1] == 53013);
        }
        if (d->intro_step == BS13_INTRO_BITE && d->jump_t > .1f && d->jump_t < .25f) {
            seen |= 2;
            assert(!strcmp(d->anim, "Bs13A_Bites") && player.vy < 0 && player.vz > 0);
            assert(!player.grounded && player.z > d->ground && fabsf(sx - 1.428148f) < .001f);
        }
        if (d->intro_step < BS13_INTRO_POSE) assert(!bs13_intro_foreground(&boss));
        assert(bs13_encounter_render(&boss) == (d->intro_step == BS13_INTRO_CARD));
        assert(bs13_card_render(&boss) == (d->intro_step == BS13_INTRO_CARD && boss.state == BS05_INTRO));
        if (d->intro_step == BS13_INTRO_POSE) {
            if (!(seen & 4)) assert(d->anim_t == 0);
            seen |= 4;
            assert(d->jump_t >= BS13_JUMP_LAND + BS13_JUMP_SETTLE && player.grounded && !player.vy);
            assert(!strcmp(d->anim, "Bs13A_Appearance1"));
            assert(bs13_intro_foreground(&boss) && !bs05_showing_encounter(&boss));
            assert(boss.intro_t < 0 && d->anim_t < BS13_APPEAR1_TIME && cam.pos[0] == -617.1287f);
        }
        if (d->intro_step == BS13_INTRO_CARD && !d->intro_return) {
            const float zoom_t = boss.intro_t - boss.card_t;
            assert(bs13_intro_foreground(&boss) && !strcmp(d->anim, "Bs13A_Appearance2"));
            assert(fabsf(d->anim_t - zoom_t) < .0001f);
            if (zoom_t < .394338f) {
                if (!(seen & 32)) assert(zoom_t == 0 && cam.pos[0] == -368.8667f && boss.card_frame == -2);
                seen |= 32;
                assert(!bs05_showing_encounter(&boss));
            } else if (boss.intro_t < bs05_card_white(&boss)) {
                if (!(seen & 8)) assert(zoom_t < .394338f + DT && boss.card_frame >= 0);
                seen |= 8;
                assert(bs05_showing_encounter(&boss) && cam.pos[0] > -171 && cam.pitch > .13f);
            } else {
                seen |= 64;
                assert(arena_boss_white(&boss) == 1 && !bs05_showing_encounter(&boss));
            }
        }
        if (d->intro_return) {
            seen |= 16;
            assert(!bs13_intro_foreground(&boss) && !strcmp(d->anim, "Bs13A_Stay"));
            assert(boss.plane_x == level.plane_x && boss.y == BS13_CLOUD_READY_Y);
            assert(player.y == BS13_BECK_Y && level.colo_battle_barrier_on);
        } else assert(!level.colo_battle_barrier_on);
        for (int j = 0; j < PLAYER_MAX_SHOTS; j++) assert(!player.shots[j].active);
    }
    assert(seen == 127 && boss.state == BS13_C_STAY);
    if (dialogue) assert(spoken == 31);
    bs13_init_stage(&boss, NULL, NULL, bank);
    boss.state = BS05_INTRO;
    trinity_stage(&boss, &run, &level, &player);
    assert(!stage_dialogue_busy(&run, 9));
    assert(trinity_intro_skip(&boss, &run, NULL));
    assert(!stage_dialogue_busy(&run, 9) && arena_boss_white(&boss) == 1);
    assert(d->intro_step == BS13_INTRO_CARD && !d->intro_return && !bs13_intro_foreground(&boss));
    for (int i = 0; i < 92; i++) {
        step();
        assert(!bs13_intro_foreground(&boss));
    }
    assert(boss.state == BS13_C_STAY && boss.d13.intro_return && boss.y == BS13_CLOUD_READY_Y);
}

static void encounter_render(void) {
    BossBs05 b = {0};
    b.state = BS13_C_STAY;
    assert(!bs13_encounter_render(&b));
    b.trinity = 1;
    b.state = BS05_IDLE;
    assert(!bs13_encounter_render(&b));
    b.state = BS13_C_STAY;
    for (int phase = BS13_PHASE_CLOUD; phase <= BS13_PHASE_SEED_FINISH; phase++) {
        b.d13.phase = phase;
        assert(bs13_encounter_render(&b) == (phase <= BS13_PHASE_CORE) && !bs13_card_render(&b));
    }
    b.state = BS05_DEAD;
    b.d13.phase = BS13_PHASE_WORM;
    assert(!bs13_encounter_render(&b));
}

static void battle_barrier(void) {
    reset();
    Level level = {.has_colo_battle_barrier = 1};
    StageDialogueRun run = {0};
    boss.state = BS05_INTRO;
    trinity_stage(&boss, &run, &level, &player);
    assert(!level.colo_battle_barrier_on);
    bs13_stay(&boss);
    trinity_stage(&boss, &run, &level, &player);
    assert(level.colo_battle_barrier_on);
    boss.state = BS05_IDLE;
    trinity_stage(&boss, &run, &level, &player);
    assert(!level.colo_battle_barrier_on);
}

static void cloud_cannon(void) {
    reset();
    Shot *bomb = &player.shots[0];
    *bomb = (Shot){.active = 1, .kind = SHOT_STICKY, .swept = 1,
                   .previous_y = boss.y - 180, .previous_z = boss.z};
    bomb->pos[1] = boss.y - 80;
    bomb->pos[2] = boss.z;
    step();
    assert(bomb->stuck == -PLAYER_TARGET_BOSS - 2 && boss.weaken == 0);
    const float attached_y = bomb->pos[1];
    boss.y -= 200;
    player.tick++;
    step();
    assert(bomb->pos[1] == attached_y - 200 && bomb->boss_seen == (int)player.tick);
    bomb->kind = SHOT_BLAST;
    bomb->stuck = 0;
    bomb->extent[0] = bomb->extent[1] = 300;
    step();
    assert(boss.weaken == 0);
    bs13_set_barrier(&boss, 1);
    step();
    assert(boss.weaken > 0);
}

static void cloud_fire(int kind, float z) {
    player.shots[0] = (Shot){.active = 1, .kind = kind, .dir = 1, .swept = 1, .life = 1,
                             .previous_y = boss.y - 240, .previous_z = z,
                             .pos = {player.plane_x, boss.y + 240, z}};
}

static void cloud_weakening(void) {
    reset();
    player.z += 1200;
    for (int i = 0; i < 7; i++) {
        bs13_ground_separation(&boss);
        assert((boss.d13.barrier > 1) == (i < 6));
        cloud_fire(SHOT_BUSTER, boss.z);
        step();
        assert(player.shots[0].refracted == (i < 6));
        assert(boss.weaken == (i == 6 ? 4 : 0));
    }
    for (int i = 1; i < 20; i++) {
        assert(!bs05_weak(&boss) && boss.weaken == i * 4);
        cloud_fire(SHOT_BUSTER, boss.z);
        step();
    }
    assert(bs05_weak(&boss) && boss.weaken == 80 && health == 400 && boss.d13.heal_t == 3);
    player.dashing = 1;
    player.y = boss.y - 150;
    player.z = boss.z - 64;
    step();
    assert(!bs05_weak(&boss) && health == 320 && boss.weaken == 0 && boss.absorb_level >= 0);

    player.dashing = 0;
    player.z += 1200;
    health = 65;  /* A low-health cloud weakens at its remaining HP instead. */
    for (int i = 0; i < 17; i++) {
        cloud_fire(SHOT_BUSTER, boss.z);
        step();
    }
    assert(bs05_weak(&boss) && boss.weaken == 65);
    for (int i = 0; i < 179; i++) step();
    assert(bs05_weak(&boss) && boss.weaken == 65);
    for (int i = 0; i < 2; i++) step();
    assert(bs05_weak(&boss) && boss.weaken == 45);
    for (int i = 0; i < 180; i++) step();
    assert(!bs05_weak(&boss) && boss.weaken == 0 && health == 65);
}

static void cloud_weapon_contact(void) {
    const int kinds[] = {SHOT_FREEZE, SHOT_RICOCHET, SHOT_BIT, SHOT_PROPELLER};
    for (unsigned i = 0; i < sizeof(kinds) / sizeof(*kinds); i++) {
        reset();
        player.z += 1200;
        cloud_fire(kinds[i], boss.z);
        Shot *shot = &player.shots[0];
        step();
        assert(boss.weaken == 0);
        if (kinds[i] == SHOT_FREEZE) assert(!shot->active && boss.d13.reflect_count == 1);
        if (kinds[i] == SHOT_RICOCHET) assert(shot->refracted && shot->vel[0] < 0 && boss.d13.reflect_count == 1);
        bs13_set_barrier(&boss, 1);
        cloud_fire(kinds[i], boss.z);
        if (kinds[i] == SHOT_PROPELLER) {
            shot->pos[1] = boss.y;
            shot->extent[0] = shot->extent[1] = 32;
        }
        step();
        if (kinds[i] == SHOT_BIT) {
            assert(shot->stuck == -PLAYER_TARGET_BOSS - 2 && boss.weaken == 0);
            shot->retarget = 1;
            step();
        }
        assert(boss.weaken > 0);
    }
    reset();
    Shot *shot = &player.shots[0];
    bs13_set_barrier(&boss, 1);
    cloud_fire(SHOT_FREEZE, boss.z + 480);
    shot->previous_y = boss.y - 120;
    shot->pos[2] = boss.z;
    step();  /* The enclosing rectangle overlaps, but the diagonal misses. */
    assert(boss.weaken == 0 && shot->active);
    cloud_fire(SHOT_BUSTER, boss.z);
    shot->swept = SHOT_SWEEP_WORLD;
    shot->active = 0;
    shot->pos[1] = boss.y - 100;
    step();  /* Another 4 units would reach the cylinder, but the wall stops the shot. */
    assert(boss.weaken == 0);
    shot->pos[1] = boss.y - 90;
    step();
    assert(boss.weaken == 4);

    reset();
    player.facing = 1;
    player.y = boss.y - 200;
    player.z = boss.z - 64;
    player.weapon = PLAYER_WEAPON_BRANDISH;
    player.attack.state = ATTACK_SLASH;
    step();
    assert(boss.d13.barrier > 1 && boss.weaken == 0 && !player.attack.boss_hit && !boss.d13.reflect_count);
    bs13_set_barrier(&boss, 1);
    step();
    assert(boss.weaken > 0 && player.attack.boss_hit && !bs05_weak(&boss));

    reset();
    bs13_set_barrier(&boss, 1);
    *shot = (Shot){.active = 1, .kind = SHOT_BLAST, .ray = PLAYER_WEAPON_PYRO,
                   .pos = {boss.plane_x + 110, boss.y, boss.z}, .extent = {30, 30}};
    step();  /* The blast reaches the cylinder's side, not its centre plane. */
    assert(boss.weaken > 0);
}

static void cloud_shield_transitions(void) {
    reset();
    player.facing = 1;
    player.y = boss.y - 150;
    player.z = boss.z - 64;
    player.weapon = PLAYER_WEAPON_PYRO;
    player.attack.state = ATTACK_BLAST;
    player.attack.level = 3;
    step();
    assert(!boss.weaken && !player.attack.boss_hit && !boss.d13.reflect_count);

    assert(!(bs13_body(&boss) & CHAR_WEAPON_HIDDEN));
    bs13_set_barrier(&boss, 1);
    assert(bs13_body(&boss) & CHAR_WEAPON_HIDDEN);
    assert(boss.d13.fx_count == 1 && !strcmp(boss.d13.fx[0], "bs13_panel_release"));
    bs13_set_barrier(&boss, 0);
    assert(bs13_body(&boss) & CHAR_WEAPON_HIDDEN);
    assert(boss.d13.fx_count == 1);
    step();
    assert(boss.weaken == 28 && player.attack.boss_hit && !bs05_weak(&boss));
    player.attack.state = 0;
    player.dashing = 1;
    step();
    assert(health == BS13_HEALTH && boss.absorb_level < 0 && boss.weaken == 28);
    bs13_set_barrier(&boss, 2);
    assert(!(bs13_body(&boss) & CHAR_WEAPON_HIDDEN));
    assert(boss.d13.fx_count == 2 && !strcmp(boss.d13.fx[1], "bs13_recovery_tooth"));
    bs13_set_barrier(&boss, 4);
    assert(boss.d13.fx_count == 2);
}

static void cloud_volley(void) {
    for (int dodge = 0; dodge <= 1; dodge++) {
        reset();
        if (dodge) player.z += 1000;
        bs13_attack(&boss, BS13_C_G_SEP);
        for (int i = 0; i < 1000 && boss.state != BS13_C_STAY; i++) step();
        assert(boss.state == BS13_C_STAY);
        assert((player.health == 100) == dodge);
        assert(boss.d13.fine_pending == (unsigned)dodge);
        if (dodge) {
            bs13_attack(&boss, BS13_C_G_SEP);
            for (int i = 0; i < 1000 && boss.state != BS13_C_STAY; i++) step();
            assert(boss.d13.fine_pending == 1);
        }
    }
}

static void cloud_return_platforms(void) {
    reset();
    Bs13Data *d = &boss.d13;
    boss.facing = 1;
    bs13_turn(&boss, BS13_C_A_SIGN_ABSORB);
    for (int i = 0; i < 60 && boss.state == BS13_C_TURN; i++) step();
    assert(boss.state == BS13_C_A_SIGN_ABSORB && !d->floor_allow_down);
    int raised = 0;
    for (int i = 0; i < BS13_FLOORS; i++) raised += d->floor_goal[i] > 0;
    assert(raised == 3);
    assert(d->floor_goal[0] + d->floor_goal[1] + d->floor_goal[2] > 0);
    for (int i = 0; i < 150 && boss.state == BS13_C_A_SIGN_ABSORB; i++) step();
    assert(boss.state == BS13_C_A_ABSORB && d->floor_allow_down);
}

static void floor_light(void) {
    reset();
    Bs13Data *d = &boss.d13;
    const float dt = 1 / 60.0f;
    bs13_floor_move(d, 2, 256, BS13_FLOOR_RISE, 0, .1f);
    for (int i = 0; i < 5; i++) bs13_floor_update(&boss, dt);
    assert(d->floor_light[2] == 0 && d->floor_h[2] == 0);  /* still dark during the delay */
    for (int i = 0; i < 120 && d->floor_state[2] == 1; i++) bs13_floor_update(&boss, dt);
    assert(d->floor_state[2] == 2 && d->floor_light[2] > .18f);  /* bright before it moves */
    for (int i = 0; i < 120 && d->floor_state[2]; i++) bs13_floor_update(&boss, dt);
    assert(d->floor_h[2] == 256 && d->floor_light[2] > .18f && d->floor_light[3] == 0);
    for (int i = 0; i < 13; i++) bs13_floor_update(&boss, dt);
    assert(d->floor_light[2] == 0);
}

static void worm_floor_contact(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->wstate = BS13_W_MOVE;
    d->segments = d->foot_center_valid = 3;
    const float floor = bs13_floor_at(d, d->center_y);
    d->foot_center[0][1] = d->foot_center[1][1] = d->center_y;
    d->foot_center[0][2] = floor + 80;
    d->foot_center[1][2] = floor + 210;
    d->intro_head_center[2] = floor + 500;
    bs13_worm_align_floor(d);
    assert(fabsf(d->foot_center[0][2] + BS13_SEG_Z - BS13_SEG_HALF_HEIGHT - floor) < .001f);
    assert(fabsf(d->intro_head_center[2] - d->foot_center[0][2] - 420) < .001f);
    d->segments = 2;
    bs13_worm_align_floor(d);
    assert(fabsf(d->foot_center[1][2] + BS13_SEG_Z - BS13_SEG_HALF_HEIGHT - floor) < .001f);
    d->segments = 0;
    const float z = d->wz;
    bs13_worm_align_floor(d);
    assert(d->wz == z);
}

static void worm_rush_start(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    d->wy = d->center_y;
    d->segments = BS13_WORM_ALL;
    bs13_worm_ready(&boss);
    d->wurm_cine.notify = COLO_WURM_START_BATTLE;
    d->wstate_t = .49f;
    bs13_worm_update(&boss, 400, .02f);
    assert(d->wstate == BS13_W_MOVE);
    const float start = d->rush_y;
    for (int i = 0; i < 9; i++) bs13_worm_update(&boss, 400, .03f);
    assert(fabsf(start - d->rush_y - 58) < .05f);
    assert(!strcmp(d->wfoot, "F_Bs13B_Move5_F"));
    assert(fabsf(d->wmain_t - (.27f - 8.f / 30.f)) < .0001f);
    assert(d->wfoot_t == d->whead_t && d->whead_t == d->wmain_t);
    for (int i = 0; i < 500 && d->wstate == BS13_W_MOVE; i++) {
        bs13_worm_update(&boss, 400, DT);
        if (d->wy >= d->walls[0]) assert(d->wstate == BS13_W_MOVE);
    }
    assert(d->wstate == BS13_W_IN_WALL && d->wy < d->walls[0]);
}

static void worm_rush(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    d->wnext = BS13_W_MOVE;
    bs13_worm_appear(&boss);
    for (int i = 0; i < 120 && d->wstate != BS13_W_MOVE; i++) step();
    assert(d->wstate == BS13_W_MOVE && d->segments == 15);

    for (int i = 0; i < 40; i++) step();
    float part[3];
    bs13_worm_socket(&boss, 0, part);
    d->seg_weak[0] = 1;
    d->seg_weaken[0] = BS13_SEG_WEAKEN;
    d->seg_heal[0] = BS13_HEAL_DELAY;
    player.y = player.previous_y = part[1];
    player.z = player.previous_z = part[2] - 25;
    player.dashing = 1;
    const int facing = d->wfacing;
    step();
    assert(d->segments == 14 && d->wfacing == facing && health == BS13_HEALTH);
    assert(d->seg_absorbed == 1 && !d->seg_detached);
    /* GeldBody: half the speed and the fall pose, .3 s, then down onto the next foot. Beck behind it: a turn. */
    assert(d->wfall == 1 && !strcmp(d->wmain, "Bs13B_Fall5_M") && !strcmp(d->whead, "H_Bs13B_Fall5_H"));
    assert(fabsf(d->wvel - 200) < 1 && !bs13_worm_shield(d, 4));
    float z = d->wz;
    player.dashing = 0;
    player.z = BS13_GROUND + 1200;
    player.y = d->wy - facing * 300;
    for (int i = 0; i < 16; i++) step();
    assert(d->wfall == 1 && d->wz == z && !d->worm_turn);
    for (int i = 0; i < 6; i++) step();
    assert(d->wfall == 2 && d->wz < z && bs13_worm_shield(d, 4) && bs13_worm_shield(d, 1));
    for (int i = 0; i < 60 && d->wfall; i++) step();
    assert(!d->wfall && d->worm_turn == 1 && !strcmp(d->wmain, "Bs13B_TurnIn4_M"));
    const float y = d->wy;
    for (int i = 0; i < 30; i++) step();
    assert(d->wfacing == -facing && fabsf(d->wy - y) < .01f && !strcmp(d->wmain, "Bs13B_TurnOut4_M"));
    for (int i = 0; i < 50; i++) step();
    assert(!d->worm_turn && (d->wy - y) * facing < 0 && d->wspeed == 500);

    player.dashing = 0;
    player.z = BS13_GROUND + 1200;
    for (int i = 0; i < 320 && d->wstate != BS13_W_IN_WALL; i++) step();
    assert(d->wstate == BS13_W_IN_WALL);
    d->wnext = BS13_W_MOVE;
    bs13_worm_appear(&boss);
    assert(d->wstate == BS13_W_EMERGE && d->segments == 15 && !d->rush_absorbed);
    assert(!d->seg_absorbed && !d->seg_detached);
}

/* Losing a foot with Beck in front: the worm lands and goes on. Losing the last: the head drops and rolls alone. */
static void worm_falls(void) {
    for (int behind = 0; behind < 2; behind++) {
        reset();
        Bs13Data *d = &boss.d13;
        d->phase = BS13_PHASE_WORM;
        bs13_worm_segments(d, BS13_WORM_ALL);
        d->wfacing = 1;
        d->rush_y = d->center_y;
        player.z = BS13_GROUND + 1200;
        player.y = d->center_y + 600;
        bs13_worm_state(&boss, BS13_W_MOVE);
        for (int i = 0; i < 30; i++) step();
        d->se_count = 0;
        const float stand = d->wz;
        bs13_worm_lose_segment(&boss, 1);
        bs13_worm_feet_lost(&boss, 4);
        for (int i = 0; i < 90 && d->wfall; i++) step();
        assert(!d->wfall && !d->worm_turn && d->wfacing == 1 && d->segments == 12);
        assert(d->se_count == 1 && !strcmp(d->se[0], "bs13b_drop") && !strcmp(d->wmain, "Bs13B_Move3_M"));
        assert(stand - d->wz > 200 && d->wspeed == 400);

        d->se_count = 0;
        player.y = d->beck_y = d->rush_y + (behind ? -400 : 400);
        bs13_worm_lose_segment(&boss, 3);
        bs13_worm_feet_lost(&boss, 2);
        assert(d->head_free && d->wfall == 2 && !strcmp(d->whead, "H_Bs13B_Fall1_H") && bs13_worm_shield(d, 4));
        float head[3], last = d->head_z;
        for (int i = 0; i < 90 && d->wfall; i++) {
            step();
            assert(d->head_z < last);
            last = d->head_z;
        }
        bs13_worm_socket(&boss, 4, head);
        assert(!d->wfall && fabsf(head[2] - (BS13_GROUND + BS13_HEAD_RADIUS)) < .01f && !bs13_worm_shield(d, 4));
        assert(d->se_count == 1 && !strcmp(d->se[0], "bs13b_drop"));
        assert(d->worm_turn == behind && !strcmp(d->whead, behind ? "H_Bs13B_TurnIn1_H" : "H_Bs13B_Move1_H"));
        for (int i = 0; i < 90 && (d->worm_turn || d->wvel < 800); i++) step();
        assert(!d->worm_turn && d->wfacing == (behind ? -1 : 1) && d->wspeed == 800 && d->wvel == 800);
        d->rush_y = d->center_y;
        for (int i = 0; i < 24; i++) step();
        assert(!d->worm_harmless);
        bs13_worm_socket(&boss, 4, head);
        assert(fabsf(head[2] - (BS13_GROUND + BS13_HEAD_RADIUS)) < .01f);
        player.y = head[1];
        player.z = BS13_GROUND;
        player.health = 100;
        step();
        assert(player.health < 100);
        for (int i = 0; i < 240 && d->wstate == BS13_W_MOVE; i++) step();
        assert(d->wstate == BS13_W_IN_WALL);
    }
}

/* Without feet the head drops to the floor during the spray, stays there and sinks from where it lies. */
static void worm_spray_fall(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    d->wnext = BS13_W_DIFFUSE;
    player.z += 1300;
    bs13_worm_appear(&boss);
    for (int i = 0; i < 200 && d->wstate != BS13_W_DIFFUSE; i++) step();
    assert(d->wstate == BS13_W_DIFFUSE && d->segments == 12);
    bs13_worm_lose_segment(&boss, 3);
    bs13_worm_feet_lost(&boss, 2);
    float head[3], last;
    bs13_worm_socket(&boss, 4, head);
    last = head[2];
    for (int i = 0; i < 17; i++) step();
    bs13_worm_socket(&boss, 4, head);
    assert(d->wfall == 1 && head[2] == last);
    for (int i = 0; i < 60; i++) step();
    bs13_worm_socket(&boss, 4, head);
    assert(!d->wfall && fabsf(head[2] - (BS13_GROUND + BS13_HEAD_RADIUS)) < .01f && fabsf(head[1] - d->center_y) < .01f);
    for (int i = 0; i < 1500 && d->wstate == BS13_W_DIFFUSE; i++) step();
    assert(d->wstate == BS13_W_DIVE);
    for (last = d->head_z; d->wstate == BS13_W_DIVE; last = d->head_z) {
        step();
        assert(d->head_z < last && last - d->head_z < 11);
    }
    assert(d->wstate == BS13_W_IN_WALL);
}

/* Omens where she comes out, one bs13_penetrate per part through the floor or a wall, bubbles at her base. */
static void worm_bubbles(void) {
    for (int action = 0; action < 3; action++) {
        reset();
        Bs13Data *d = &boss.d13;
        d->phase = BS13_PHASE_WORM;
        d->wnext = action == 0 ? BS13_W_MOVE : action == 1 ? BS13_W_DIFFUSE : BS13_W_STANDUP;
        d->wstart = 0;
        player.z += 1300;
        d->fx_count = d->se_count = 0;
        bs13_worm_appear(&boss);
        assert(d->fx_count == (action != 1));
        if (action == 0) assert(!strcmp(d->fx[0], "bs13_emersion_usual_omen") && d->fx_pos[0][2] == d->ground);
        if (action == 2) assert(!strcmp(d->fx[0], "bs13_emersion_omen") && d->fx_pos[0][1] == d->walls[0] && d->fx_roll[0] > 1.5f);
        int floor = 0, wall[2] = {0}, large = 0, rooted = 0, drips = 0;
        for (int i = 0; i < 1500 && d->wstate != BS13_W_IN_WALL; i++) {
            d->fx_count = d->se_count = 0;
            step();
            for (int k = 0; k < d->fx_count; k++) {
                if (strcmp(d->fx[k], "bs13_penetrate")) continue;
                large += d->fx_scale[k] == 1.5f;
                if (d->fx_pos[k][1] == d->walls[0]) wall[0]++, assert(d->fx_roll[k] > 1.5f);
                else if (d->fx_pos[k][1] == d->walls[1]) wall[1]++, assert(d->fx_roll[k] < -1.5f);
                else floor++, assert(d->fx_pos[k][2] == d->ground && d->fx_roll[k] == 0);
            }
            float at[3];
            rooted += bs13_worm_root(&boss, at);
            drips += d->drip_t > 0;
        }
        assert(d->wstate == BS13_W_IN_WALL && drips > 10);
        if (action == 0) assert(floor == 5 && wall[0] == 0 && wall[1] == 5 && large == 2 && rooted > 100);
        if (action == 1) assert(floor == 3 && !wall[0] && !wall[1] && large == 1 && rooted > 600);
        if (action == 2) assert(!floor && wall[0] == 1 && wall[1] == 1 && large == 2 && !rooted);
    }
}

static void worm_blast_and_fine_play(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    d->wnext = BS13_W_MOVE;
    bs13_worm_appear(&boss);
    bs13_worm_state(&boss, BS13_W_MOVE);
    d->rush_y = BS13_TRIGGER_Y;
    Shot *blast = &player.shots[0];
    *blast = (Shot){.active = 1, .kind = SHOT_BLAST, .damage = 15, .extent = {250, 250}};
    blast->pos[1] = BS13_TRIGGER_Y;
    blast->pos[2] = BS13_GROUND + 250;
    for (int i = 0; i < 5; i++) {
        d->spine_valid = 1;
        d->spine[i][1] = blast->pos[1] + i * 75 - 150;
        d->spine[i][2] = blast->pos[2];
    }
    float sockets[5][3];
    memcpy(sockets, d->spine, sizeof(sockets));
    step();
    assert(d->seg_weaken[0] > 0 && d->seg_weaken[3] > 0 && boss.weaken > 0 && health == BS13_HEALTH);
    const float head_weaken = boss.weaken;
    d->spine_valid = 1;
    step();
    assert(boss.weaken == head_weaken);

    for (int i = 0; i < BS13_SEGMENTS; i++) {
        d->seg_weaken[i] = BS13_SEG_WEAKEN;
        d->seg_weak[i] = 1;
        d->seg_heal[i] = BS13_HEAL_DELAY;
    }
    memcpy(d->spine, sockets, sizeof(sockets));
    d->spine_valid = 1;
    player.previous_y = blast->pos[1] - 450;
    player.y = blast->pos[1] + 450;
    player.z = player.previous_z = blast->pos[2] - 60;
    player.swept_dash = 1;
    step();
    assert(d->segments == 0 && d->fine_pending == 1 && health == BS13_HEALTH);
    assert(d->seg_absorbed == BS13_WORM_ALL && d->rush_absorbed == BS13_WORM_ALL && !d->seg_detached);
    assert(bs13_worm_size(d) == 1 && bs13_worm_speed(d) == 800);
}

static void worm_lower_chain(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    d->wfacing = 1;
    d->rush_y = BS13_TRIGGER_Y;
    bs13_worm_state(&boss, BS13_W_MOVE);
    bs13_worm_segments(d, BS13_WORM_ALL);
    d->foot_center_valid = BS13_WORM_ALL;
    for (int k = 0; k < BS13_SEGMENTS; k++) {
        d->foot_center[k][1] = BS13_TRIGGER_Y + (k - 2) * 200;
        d->foot_center[k][2] = BS13_GROUND + 250;
        bs13_worm_hit(&boss, k, BS13_SEG_WEAKEN - 1, health);
        assert(!d->seg_weak[k]);
        bs13_worm_hit(&boss, k, 1, health);
        assert(d->seg_weak[k] && d->seg_weaken[k] == BS13_SEG_WEAKEN);
    }
    /* Neither endpoint touches foot 3. Crossing it from above must not credit the two feet below it. */
    player.y = player.previous_y = BS13_TRIGGER_Y;
    player.previous_z = BS13_GROUND + 500;
    player.z = BS13_GROUND;
    player.swept_dash = 1;
    step();
    assert(d->segments == 8 && d->seg_absorbed == 4 && d->seg_detached == 3 && d->rush_absorbed == 4);
    assert(d->seg_weak[3] && !d->seg_weak[0] && !d->seg_weak[1] && !d->seg_weak[2]);
    assert(!d->fine_pending && health == BS13_HEALTH && bs13_worm_speed(d) == 700);
    assert(boss.absorb_pos[1] == BS13_TRIGGER_Y && boss.absorb_pos[2] == BS13_GROUND + 275);
    assert(d->wfall == 1 && !strcmp(d->wmain, "Bs13B_Fall5_M"));
    assert(d->fx_count == 1);
    float at[3];
    assert(bs13_worm_fall_position(d, 1, at) && at[2] == BS13_GROUND + 250);
    bs13_worm_fall_update(d, BS13_SEG_FALL_DELAY * .5f);
    assert(bs13_worm_fall_position(d, 1, at) && at[2] == BS13_GROUND + 250 && d->fx_count == 1);
    bs13_worm_fall_update(d, BS13_SEG_FALL_DELAY);
    assert(bs13_worm_fall_position(d, 1, at) && at[2] < BS13_GROUND + 250);
    bs13_worm_fall_update(d, BS13_SEG_FALL_TIME);
    assert(!bs13_worm_fall_position(d, 1, at) && d->fx_count == 3 && d->seg_detached == 3);

    /* The final upper foot can still be absorbed, but losing all four is not the Fine Play. */
    d->foot_center_valid = 8;
    player.y = player.previous_y = d->foot_center[3][1];
    player.z = player.previous_z = d->foot_center[3][2];
    step();
    assert(d->segments == 0 && d->seg_absorbed == 12 && d->seg_detached == 3 && !d->fine_pending);
    assert(bs13_worm_speed(d) == 800 && d->head_free && !strcmp(d->whead, "H_Bs13B_Fall1_H"));
}

static void worm_segment_contacts(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    bs13_worm_segments(d, 3);
    d->spine_valid = 1;
    d->spine[0][1] = BS13_TRIGGER_Y + 400;
    d->spine[0][2] = BS13_GROUND + 400;
    d->foot_center[0][1] = BS13_TRIGGER_Y;
    d->foot_center[0][2] = BS13_GROUND + 200;
    d->foot_center[1][1] = BS13_TRIGGER_Y + 180;
    d->foot_center[1][2] = BS13_GROUND + 200;
    d->foot_center_valid = 3;
    float boxes[BS13_SEGMENTS + 1][4];
    bs13_worm_box(&boss, 0, boxes[0]);
    bs13_worm_box(&boss, 1, boxes[1]);
    assert(boxes[0][0] == BS13_TRIGGER_Y - 64 && boxes[0][2] == BS13_TRIGGER_Y + 64);
    assert(boxes[0][1] == BS13_GROUND + 161 && boxes[0][3] == BS13_GROUND + 289);
    d->foot_center_valid = 2;
    float fallback[4];
    bs13_worm_box(&boss, 0, fallback);
    assert(fallback[0] == BS13_TRIGGER_Y + 336 && fallback[1] == BS13_GROUND + 361);

    Shot *shot = &player.shots[0];
    const Shot pass = {.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = -1,
                       .previous_y = BS13_TRIGGER_Y + 400, .previous_z = BS13_GROUND + 225,
                       .pos = {0, BS13_TRIGGER_Y - 300, BS13_GROUND + 225}};
    bs13_worm_state(&boss, BS13_W_MOVE);
    *shot = pass;
    shot->swept = SHOT_SWEEP_WORLD;
    shot->collision_extent = 20;
    shot->pos[1] = boxes[1][2] + 8;
    bs13_worm_shots(&boss, &player, (const float (*)[4])boxes, 3, health);
    assert(!d->seg_weaken[0] && !d->seg_weaken[1]);

    bs13_worm_state(&boss, BS13_W_STAY);
    *shot = pass;
    bs13_worm_shots(&boss, &player, (const float (*)[4])boxes, 3, health);
    assert(shot->refracted && d->reflect_count == 1 && !d->seg_weaken[0] && !d->seg_weaken[1]);
    bs13_worm_state(&boss, BS13_W_MOVE);
    *shot = pass;
    bs13_worm_shots(&boss, &player, (const float (*)[4])boxes, 3, health);
    assert(!shot->active && !d->seg_weaken[0] && d->seg_weaken[1] == 4 && shot->pos[1] == boxes[1][2]);
    assert(bs13_worm_section_flash(&boss, 9u << CHAR_SEGMENT_SHIFT) == 1);
    assert(bs13_worm_section_flash(&boss, 1u << CHAR_SEGMENT_SHIFT) == 0);
    bs13_worm_state(&boss, BS13_W_DIFFUSE);
    *shot = pass;
    shot->previous_y = BS13_TRIGGER_Y - 300;
    shot->pos[1] = BS13_TRIGGER_Y + 400;
    shot->dir = 1;
    bs13_worm_shots(&boss, &player, (const float (*)[4])boxes, 3, health);
    assert(!shot->active && d->reflect_count == 1 && d->seg_weaken[0] == 4 && d->seg_weaken[1] == 4);
}

static void worm_segment_pose(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    bs13_worm_segments(d, BS13_WORM_ALL);
    bs13_worm_state(&boss, BS13_W_MOVE);
    int32_t parents[] = {-1, 0, 0, 1, 3, 2};
    const uint8_t flags[] = {0, 0, 0, BS13_WORM_FOOT_BONE, BS13_WORM_FOOT_BONE, BS13_WORM_FOOT_BONE};
    CharSocket sockets[] = {{"spine1", 1, {0, 0, 0}}, {"spine2", 2, {0, 0, 0}},
                            {"Foot1Center", 4, {0, 0, 20}}};
    Character rig = {.bone_count = 6, .parents = parents, .bone_flags = flags, .socket_count = 3, .sockets = sockets};
    const float model[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, BS13_TRIGGER_Y, BS13_GROUND};
    float skin[6][12];
    for (int k = 0; k < 6; k++) {
        memcpy(skin[k], model, sizeof(model));
        skin[k][10] = skin[k][11] = 0;
    }
    bs13_store_worm_sockets(&boss, &rig, (const float (*)[12])skin, model);
    assert(d->foot_center_valid == 1 && d->foot_center[0][2] == BS13_GROUND + 20);
    float box[4];
    bs13_worm_box(&boss, 0, box);
    assert(box[1] == BS13_GROUND - 19);
    bs13_worm_align_floor(d);
    bs13_worm_box(&boss, 0, box);
    assert(box[1] == BS13_GROUND);

    bs13_worm_lose_segment(&boss, 1);
    float fall[3];
    assert(bs13_worm_fall_position(d, 0, fall));
    d->foot_center[0][1] += 100;
    uint32_t body = CHAR_BODY_NORMAL | ((uint32_t)d->segments << CHAR_SEGMENT_SHIFT) | (1u << 28);
    bs13_worm_apply_fall(&boss, &rig, skin, model, &body);
    assert(body & (1u << CHAR_SEGMENT_SHIFT));
    assert(!(body & (2u << CHAR_SEGMENT_SHIFT)));
    assert(skin[3][10] == -100 && skin[4][10] == -100 && skin[1][10] == 0 && skin[5][10] == 0);
}

/* StateDiffuseRadiation: two rounds of 40 xels towards Beck, shorter throws with fewer feet, half of them weakened. */
static void worm_spray(void) {
    for (int mode = 0; mode < 4; mode++) {
        const int feet = mode < 3 ? 2 - mode : 2, weak = mode == 3;
        reset();
        Bs13Data *d = &boss.d13;
        d->phase = BS13_PHASE_WORM;
        d->wnext = BS13_W_DIFFUSE;
        player.y = d->center_y - 600;
        player.z += 1300;
        bs13_worm_appear(&boss);
        assert(d->wy == d->center_y && bs13_alive_segments(d) == 2);
        for (int i = 0; i < 200 && d->wstate != BS13_W_DIFFUSE; i++) step();
        assert(d->wstate == BS13_W_DIFFUSE && d->floor_goal[0] == 512 && d->floor_goal[6] == 512);
        if (feet < 2) bs13_worm_segments(d, feet ? 8 : 0);
        /* The appearance clip already started on the way up. */
        const float sign = 1.6667f - d->wmain_t + .5333f + .3f;
        int shots = 0, peak = 0, frames = 0, first = 0, last = 0;
        float fastest = 0, slowest = 1e9f, vz = 0;
        for (; frames < 1500 && d->wstate == BS13_W_DIFFUSE; frames++) {
            if (weak) d->weak = 1, d->heal_t = 9, boss.weaken = BS13_WEAKEN;
            player.y = d->center_y + (frames / 100 % 2 ? 600 : -600);
            d->se_count = 0;
            unsigned before = 0;
            for (int i = 0; i < BS13_XELS; i++) before |= d->xels[i].kind ? 1u << (i & 31) : 0;
            step();
            int air = 0;
            for (int i = 0; i < BS13_XELS; i++) air += d->xels[i].kind == BS13_XEL_LOB;
            peak = air > peak ? air : peak;
            for (int k = 0; k < d->se_count; k++) shots += !strcmp(d->se[k], "bs13b_discharge");
            for (int i = 0; i < 32; i++) {
                const Bs13Xel *x = &d->xels[i];
                if (x->kind != BS13_XEL_LOB || (before >> i & 1)) continue;
                if (!first) first = frames;
                last = frames;
                assert((x->dir[0] < 0) == (player.y < d->center_y) && x->damage == (weak ? 1 : 3));
                fastest = fmaxf(fastest, fabsf(x->dir[0]));
                slowest = fminf(slowest, fabsf(x->dir[0]));
                vz = fmaxf(vz, x->vz);
            }
        }
        assert(shots == (weak ? 40 : 80) && d->wstate == BS13_W_DIVE && d->floor_goal[0] == 0);
        assert(fastest == (feet == 2 ? 1600 : feet ? 500 : 275) && slowest == 50 && vz == 2000);
        assert(abs(first - (int)(sign * 60)) <= 4);
        /* .1 s apart, with two rests of 1 s in each round (skipped while weakened) and 1 s between the rounds. */
        const float seconds = (last - first) * DT, expected = weak ? 8.8f : 12.5f;
        assert(fabsf(seconds - expected) < .25f);
        assert(peak < 24 && peak > (weak ? 5 : 10));
    }
}

static void worm_beam_stream(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    d->spine_valid = 1;
    d->spine[4][1] = d->walls[1] - 150;
    d->spine[4][2] = d->ground + 500;
    d->beam_dir[0] = -1;
    d->beam = 2;
    player.z = d->ground + 450;
    for (int i = 0; i < 30; i++) {
        bs13_xels_update(&boss, &player, DT);
        bs13_beam_fire(&boss, DT);
        d->spine[4][2] -= 2;
    }
    assert(player.health == 100); /* Not an instantaneous hit across the arena. */
    int shots = 0;
    for (int i = 0; i < BS13_XELS; i++) if (d->xels[i].kind == BS13_XEL_BEAM) shots++;
    assert(shots == 10 && d->xels[0].z > d->xels[9].z);
    static FxVertex vertices[16384];
    FxDraw draw[2];
    for (int hq = 0; hq <= 1; hq++) {
        LevelTexture atlas;
        uint8_t *pixels = bs13_beam_atlas(&atlas, hq);
        assert(pixels && atlas.size == 4u * atlas.width * atlas.height);
        const uint32_t n = bs13_beam_fx(&boss, vertices, 16384, draw, 4, hq);
        assert(draw[0].blend == FX_BLEND_TRANSLUCENT && draw[1].blend == FX_BLEND_ADDITIVE);
        assert(draw[0].count == (hq ? shots : shots / 2) * 6u);
        assert(draw[1].first == draw[0].count && draw[1].count == shots * 6u && n == draw[1].first + draw[1].count);
        for (int i = 0; i < shots; i++) {
            const FxVertex *quad = vertices + draw[1].first + i * 6;
            assert(fabsf((quad[0].pos[1] + quad[5].pos[1]) * .5f - d->xels[i].y) < .01f);
            assert(quad[0].uv[1] >= .5f && quad[5].uv[1] <= 1);
        }
        free(pixels);
    }
    d->xels[0].dir[0] = 1;
    bs13_beam_fx(&boss, vertices, 16384, draw, 4, 0);
    assert(draw[0].count == 6 * 6); /* never combine opposing shots */
    d->xels[0].dir[0] = -1;
    assert(bs13_beam_fx(&boss, vertices, 1, draw, 4, 0) == 0);
    assert(bs13_beam_fx(&boss, vertices, 16384, draw, -1, 0) == 6u * shots);
    d->beam = 0;
    for (int i = 0; i < 30; i++) bs13_xels_update(&boss, &player, DT);
    assert(player.health < 100 && bs13_beam_fx(&boss, vertices, 16384, draw, 4, 0));
    for (int i = 0; i < 90; i++) bs13_xels_update(&boss, &player, DT);
    assert(!bs13_beam_fx(&boss, vertices, 16384, draw, 4, 0));
}

static void worm_sweep(void) {
    for (int side = 0; side < 2; side++) {
        reset();
        Bs13Data *d = &boss.d13;
        d->phase = BS13_PHASE_WORM;
        d->wnext = BS13_W_STANDUP;
        d->wstart = side;
        player.z += 1200;
        bs13_worm_appear(&boss);
        assert(d->floor_goal[side ? 6 : 0] > 0);
        int fired[3] = {0}, paused[3] = {0}, swapped = 0;
        float start[3] = {0}, end[3] = {0};
        for (int i = 0; i < 1200 && d->wstate != BS13_W_IN_WALL; i++) {
            step();
            if (d->wstate != BS13_W_BEAM || d->beam == 1) continue;
            const int leg = d->wstate_t < 4.1f ? 0 : d->wstate_t < 10.6f ? 1 : 2;
            float head[3];
            bs13_worm_socket(&boss, 4, head);
            const float pos = head[leg == 1 ? 1 : 2];
            if (!fired[leg]) start[leg] = pos;
            end[leg] = pos;
            if (d->beam == 2) {
                fired[leg]++;
                assert(d->beam_dir[1] == (leg == 1));
            } else paused[leg]++;
            if (leg == 1 && d->floor_h[side ? 0 : 6] > 400) swapped = 1;
        }
        assert(d->wstate == BS13_W_IN_WALL && swapped);
        for (int leg = 0; leg < 3; leg++) assert(fired[leg] > 60 && paused[leg] > 15);
        assert(start[0] - end[0] > 800 && end[2] - start[2] > 800);
        assert((end[1] - start[1]) * (side ? -1 : 1) > 1100);
    }
}

/* BossDyingWait: about .2 s of real time at a fifth of the speed, then the kill room. */
static void core_hit_slow(void) {
    assert(boss.d13.phase == BS13_PHASE_CORE && boss.d13.core_hit && bs05_game_speed(&boss) == .2f);
    int real = 0;
    for (; real < 400 && boss.d13.phase == BS13_PHASE_CORE; real++)
        bs13_update(&boss, &player, NULL, NULL, &health, DT * bs05_game_speed(&boss));
    assert(abs(real - 12) <= 2 && bs05_game_speed(&boss) == 1);
}

static void core_launch(int ray) {
    reset();
    Bs13Data *d = &boss.d13;
    player.character = ray ? PLAYER_RAY : PLAYER_BECK;
    d->cleanup_beck = !ray;
    d->wurm_cine.step = COLO_WURM_CINE_DONE;
    d->wurm_cine.route = ray ? COLO_WURM_RAY : 0;
    const float seed[3] = {23, d->center_y + 260, d->ground + 340};
    d->spine_valid = 1;
    memcpy(d->spine[BS13_SEGMENTS], seed, sizeof(seed));
    bs13_start_core(&boss, &player);
    assert(d->wstate == BS13_W_CORE && d->core_fx_pending);
    float at[3];
    bs13_core_position(&boss, at);
    assert(at[0] == seed[0] && at[1] == seed[1] && at[2] == seed[2]);
    assert(bs13_core_z_at(d, .2f) == seed[2]);
    assert(fabsf(bs13_core_z_at(d, .3f) - (seed[2] + 141)) < .01f);
    assert(fabsf(bs13_core_z_at(d, .95f) - (seed[2] + 675)) < .01f);
    const float apex = .7f + (1536 - 340 - 525) / 600.0f;
    assert(fabsf(d->wgoal - apex) < .001f);
    assert(bs13_core_z_at(d, d->wgoal) == d->ceil);
    assert(fabsf(bs13_core_z_at(d, apex + .5f) - (d->ceil - 75)) < .01f);
    assert(fabsf(bs13_core_z_at(d, apex + 1.25f) - (d->ceil - 450)) < .01f);
    const float ready = bs13_core_land_time(d);
    assert(fabsf(ready - (apex + 1.0f + (1536 - 452 - 300) / 600.0f)) < .001f);
    assert(bs13_core_z_at(d, ready) == d->ground + 452);
    assert(bs13_core_z_at(d, ready + 10) == d->ground + 452);

    player.dashing = 1;
    player.y = player.previous_y = seed[1];
    const float blocked[] = {.1f, .4f, apex, ready - DT};
    for (unsigned i = 0; i < sizeof(blocked) / sizeof(*blocked); i++) {
        d->phase_t = blocked[i];
        player.z = player.previous_z = bs13_final_core_z(d) - 25;
        assert(!bs13_core_dash(d, &player, d->phase_t - DT));
    }
    d->phase_t = ready;
    player.z = player.previous_z = d->ground + 452 - 25;
    assert(bs13_core_dash(d, &player, ready - DT));
    player.previous_y = seed[1] - 400;
    player.y = seed[1] + 400;
    d->phase_t = ready + .1f * DT;
    assert(!bs13_core_dash(d, &player, ready - .9f * DT)); /* already passed the core when it enabled */
    assert(bs13_core_dash(d, &player, ready));

    step();
    core_hit_slow();
    assert(d->phase == (ray ? BS13_PHASE_FINAL : BS13_PHASE_SEED_FINISH) && d->final_reveal == !ray);
    if (ray) assert(d->fx_count && !strcmp(d->fx[d->fx_count - 1], "bs13_scatter"));
    const float *finish = ray ? d->fx_pos[d->fx_count - 1] : d->trinity_origin;
    const float zero[3] = {0}, *socket = ray ? zero : d->core_fx_offset;  /* Trinity spawns at the head's Center */
    for (int k = 0; k < 2; k++) assert(fabsf(finish[k] - seed[k] - socket[k]) < .001f);
    assert(fabsf(finish[2] - (d->ground + 452 + socket[2] - (ray ? 0 : 128))) < .001f);
}

/* CreateTrinityMesh uses the head's Center socket, below the actor that Beck dashes into. */
static void trinity_spawn_height(void) {
    BossBs05 boss = {.state = BS05_DYING, .trinity = 1};
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_CORE;
    d->wstate = BS13_W_CORE;
    d->cleanup_beck = 1;
    d->ground = BS13_GROUND;
    d->ceil = d->ground + 2000;
    d->phase_t = 1000;
    d->worm_center[2] = d->ground + 500;
    float core[3];
    bs13_core_position(&boss, core);
    d->core_fx_offset[2] = -69;
    bs13_start_final(&boss);
    assert(d->final_reveal && fabsf(d->trinity_origin[2] - (core[2] - 69 - 128)) < .001f);
    d->worm_appearance_t = BS13_WORM_BUD_TIME;
    assert(fabsf(bs13_petal_offset(&boss, 1) + .7f) < .0001f);
}

static void final_core(void) {
    reset();
    Bs13Data *d = &boss.d13;
    d->cleanup_beck = 1;
    d->wurm_cine.step = COLO_WURM_CINE_DONE;
    d->phase = BS13_PHASE_WORM;
    d->wnext = BS13_W_STANDUP;
    bs13_worm_appear(&boss);
    bs13_worm_state(&boss, BS13_W_BEAM);
    bs13_worm_sweep(&boss, 5);
    float head[3];
    bs13_worm_socket(&boss, 4, head);
    health = 20;
    bs13_damage(&boss, 20, health);
    player.y = player.previous_y = head[1];
    player.z = player.previous_z = head[2] - 25;
    player.dashing = 1;
    assert(bs13_update(&boss, &player, NULL, NULL, &health, DT));
    assert(health == 0 && d->phase == BS13_PHASE_WORM_DEAD);
    player.dashing = 0;
    player.z = d->ground + 1300;
    /* bIsDead: the shielded head finishes the sweep, comes up once more in the centre and collapses. */
    assert(d->wstate == BS13_W_BEAM && bs13_worm_shield(d, BS13_SEGMENTS) && boss.slow_t == 0);
    int fired = 0, blasts = 0, surfaced = -1, burst = 0;
    for (int i = 0; i < 1500 && d->phase == BS13_PHASE_WORM_DEAD; i++) {
        d->fx_count = d->se_count = 0;
        step();
        for (int k = 0; k < d->se_count; k++) if (!strcmp(d->se[k], "bs13b_floor_apr")) surfaced = i;
        burst = i;
        fired += d->wstate == BS13_W_BEAM && d->beam == 2;
        for (int k = 0; k < d->fx_count; k++) blasts += !strcmp(d->fx[k], "explode");
        if (d->wstate == BS13_W_COLLAPSE) assert(!strcmp(d->wmain, "Bs13B_Collapse_M") && d->floor_goal[1] == 256);
    }
    assert(fired > 60 && !blasts);
    /* Beck's reference video: 3.18 s from the floor's sound to the burst. */
    assert(surfaced >= 0 && fabsf((float)(burst - surfaced) * DT - 3.18f) < .15f);
    assert(d->phase == BS13_PHASE_CORE && d->floor_h[0] == 512 && d->floor_h[6] == 512 && d->floor_h[2] == 128);
    assert(d->wstate == BS13_W_CORE && d->wstate_t >= 2.5f && d->wstate_t <= 2.5f + DT + .001f);
    float fallback[3];
    bs13_worm_socket(&boss, BS13_SEGMENTS, fallback);
    assert(bs13_final_core_z(d) == fallback[2]);
    assert(d->worm_center[0] == fallback[0] && d->worm_center[1] == fallback[1]);
    assert(bs13_core_z_at(d, 1) > d->ground + BS13_CORE_REST_Z);

    player.y = player.previous_y = d->worm_center[1];
    player.z = player.previous_z = d->ground + 400;
    for (int i = 0; i < 600; i++) step();
    assert(d->phase == BS13_PHASE_CORE && boss.state == BS05_DYING && !bs13_scene(&boss) && !d->talk);
    player.y = player.previous_y = d->worm_center[1] - 400;
    player.dashing = 1;
    step();
    assert(d->phase == BS13_PHASE_CORE);

    player.previous_z = bs13_final_core_z(d) + 80;
    player.z = player.previous_z + 420;
    player.y = d->worm_center[1] + 400;
    step();
    assert(d->phase == BS13_PHASE_CORE);

    player.z = player.previous_z = d->ground + 400;
    player.y = d->worm_center[1] + 400;
    player.dashing = 0;
    player.swept_dash = 1;
    step();
    core_hit_slow();
    assert(d->phase == BS13_PHASE_SEED_FINISH && bs13_scene(&boss) && !d->talk && d->final_reveal);
    for (int i = 0; i < 10 * 60; i++) step();
    assert(d->phase == BS13_PHASE_SEED_FINISH && d->phase_t == 0 && d->floor_goal[0] == 512);
    bs13_resume_final(&boss);
    assert(d->phase == BS13_PHASE_FINAL && d->floor_goal[0] == 0);
    trinity_return_beck(&boss, &player);
    assert(player.y == BS13_BECK_RETURN_Y && player.facing == 1 && player.demo && !player.dashing);
    const char *clip;
    float t, model[12];
    int loop;
    assert(!bs13_trinity_pose(&boss, &clip, &t, &loop, model));
    boss.hold = 1;   /* No fight or finale message owns the cleanup clock. */
    for (int i = 0; i < 210; i++) step();
    assert(bs13_trinity_pose(&boss, &clip, &t, &loop, model) && !strcmp(clip, "BS13C_Pose"));
    assert(bs13_trinity_bud(&boss, &clip, &t, &loop) && !strcmp(clip, "Bs13C_BudClose"));
    assert(fabsf(bs13_petal_offset(&boss, 0) - .3f) < .0001f);  /* closed petals sample the solid end of the mask */
    assert(bs13_trinity_inside(&boss));  /* the closed flower hides her */
    for (int i = 0; i < 210; i++) step();
    assert(!bs13_trinity_inside(&boss));
    assert(bs13_trinity_pose(&boss, &clip, &t, &loop, model) && !strcmp(clip, "BS13C_Open"));
    assert(bs13_trinity_bud(&boss, &clip, &t, &loop) && !strcmp(clip, "Bs13C_BudOpen"));
    assert(bs13_petal_offset(&boss, 0) < .2f && bs13_petal_offset(&boss, 0) > -.7f);
    d->se_count = 0;
    for (int i = 0; i < 300; i++) step();
    assert(!d->se_count);  /* No Wurm CheckLand cue when Trinity leaves the bud. */
    assert(boss.state == BS05_DYING);  /* Matinee completed, but not Returned To Normal. */
    Camera cam = {.pos = {-1400, 52864, -800}, .pitch = -.08f};
    const float sx = arena_boss_card_camera(STAGE_COLOSSEUM, &boss, &cam);
    assert(fabsf(cam.pos[0] + 1690) < 1 && fabsf(cam.pitch + .04f) < .001f);
    assert(fabsf(sx - colo_camera_sx(46)) < .001f);
    for (int i = 0; i < 31; i++) step();
    assert(boss.state == BS05_DEAD);
    assert(bs13_trinity_pose(&boss, &clip, &t, &loop, model) && !strcmp(clip, "BS13C_LandingLoop"));
    assert(model[0] == -1 && model[4] == -1 && model[11] == d->ground + BS13_TRINITY_KNEEL_LIFT);
    assert(!bs13_trinity_bud(&boss, &clip, &t, &loop));

    /* A legacy EX/Rush high catch may still be falling when the camera track ends. */
    d->trinity_origin[2] = d->core_ceiling - BS13_CORE_CEILING_PAD - 128;
    assert(bs13_trinity_pose(&boss, &clip, &t, &loop, model) && !strcmp(clip, "BS13C_Floating"));
    for (int i = 0; i < 180; i++) step();
    assert(bs13_trinity_pose(&boss, &clip, &t, &loop, model) && !strcmp(clip, "BS13C_LandingLoop"));
    assert(model[11] == d->ground + BS13_TRINITY_KNEEL_LIFT);

    reset();
    d->cleanup_beck = 1;
    bs13_start_core(&boss, &player);
    assert(d->wstate != BS13_W_CORE && bs13_core_z_at(d, 0) == d->ground + BS13_CORE_START_Z);
    player.dashing = 1;
    player.y = player.previous_y = d->center_y;
    player.z = player.previous_z = bs13_core_z_at(d, 0) - 25;
    assert(bs13_core_dash(d, &player, 0));

    reset();
    player.character = PLAYER_RAY; /* Direct debug starts do not have a completed campaign transition. */
    bs13_start_core(&boss, &player);
    assert(d->wstate != BS13_W_CORE && bs13_core_z_at(d, 0) == d->ground + 420);
    bs13_start_final(&boss);
    for (int i = 0; i < 3 + 60 * BS13_FINAL_SHORT_TIME; i++) step();
    assert(boss.state == BS05_DEAD && !boss.d13.final_reveal && !boss.d13.talk);
}

/* StateDead's .5 s at a fifth of the speed, ended early by the absorbed xels reaching Beck. */
static void cloud_death_slow(void) {
    for (int far = 0; far < 2; far++) {
        reset();
        Bs13Data *d = &boss.d13;
        const float at[3] = {0, d->center_y, d->ground + 500};
        memcpy(d->core, at, sizeof(at));
        player.y = at[1] - (far ? 9000 : 250);
        player.z = at[2] - 64;
        bs13_absorb_at(&boss, at);
        bs13_cloud_dies(&boss);
        assert(bs05_game_speed(&boss) == .2f && boss.xel_life > 0);
        float real = 0;
        int slowest = 0;
        for (int i = 0; i < 600 && (boss.slow_t > 0 || boss.slow_delay > 0); i++) {
            const float speed = bs05_game_speed(&boss);
            slowest += speed == .1f;
            real += DT;
            bs13_update(&boss, &player, NULL, NULL, &health, DT * speed);
        }
        assert(far ? fabsf(real - 2.5f) < .05f && !slowest : real > 1.2f && real < 2.4f && slowest);
        assert(bs05_game_speed(&boss) == 1);
    }
}

/* Both deaths throw 120 xels at a time: the bursts continue in the system's spare emitter slots. */
static void death_bursts(void) {
    static FxEmitter emitters[8];
    for (int i = 0; i < 8; i++) emitters[i] = (FxEmitter){.mesh = -1, .texture = -1, .duration = 1, .loops = 1};
    for (int i = 0; i < 2; i++) emitters[i].mesh = 0, emitters[i].burst_count = 1, emitters[i].burst_particles[0] = 120;
    FxSystem systems[] = {{.name = "bs13_death_first", .count = 1}, {.name = "bs13_death_second", .count = 8}};
    const float pool = 0;
    const EffectLibrary lib = {.system_count = 2, .systems = systems, .emitter_count = 8, .emitters = emitters, .pool = &pool};
    EffectWorld *world = calloc(1, sizeof(*world));
    const float at[3] = {0};
    assert(world);
    for (int system = 0; system < 2; system++) {
        for (int overflow = 0; overflow < 2; overflow++) {
            emitters[0].loops = system ? 1 : 3;
            fx_world_init(world, &lib);
            const int handle = fx_spawn(world, system, at);
            if (overflow) fx_enable_overflow(world, handle);
            unsigned peak = 0;
            for (int i = 0; i < 170 && fx_alive(world, handle); i++) {
                fx_update(world, DT);
                unsigned count = 0;
                for (int slot = 0; slot < FX_MAX_EMITTERS; slot++) count += world->inst[handle & 0xff].em[slot].count;
                peak = count > peak ? count : peak;
            }
            /* Consecutive loops overlap for one step, so both systems hold two bursts at once. */
            assert(peak == (overflow ? 240u : FX_MAX_PARTICLES * (system ? 2u : 1u)));
        }
    }
    free(world);
}

static void final_demo(StageDialogue *data, AudioBank *voices, int skip) {
    ColoFinal demo;
    TutorialBoss end = {0};
    StageDialogueRun run;
    stage_dialogue_reset(&run, data, NULL, voices);
    arena_boss_finish(STAGE_COLOSSEUM, &end, &boss, NULL, &player, NULL, 0, NULL, NULL);
    assert(end.step == BOSS_CLEAR && !end.epilogue_time);
    colo_final_arm(&demo, &end);
    int saw_results = 0, seen = 0, skipped = 0;
    for (int frame = 0; frame < 60 * 105 && !tutorial_boss_finished(&end); frame++) {
        if (end.step == BOSS_RESULT) {
            saw_results = 1;
            assert(!colo_final_skip(&demo, &end, &run, NULL));
        }
        if (end.step == BOSS_EPILOGUE) {
            assert(saw_results && !tutorial_boss_result(&end));
            if (end.step_t < COLO_FINAL_SKIP) assert(!colo_final_skip(&demo, &end, &run, NULL));
            if (skip && !skipped && (seen & 1) && stage_dialogue_busy(&run, 16)) {
                skipped = colo_final_skip(&demo, &end, &run, NULL);
                assert(skipped && !stage_dialogue_busy(&run, 16));
                assert(end.epilogue_time == end.step_t + 2 && end.epilogue_fade[3] == end.step_t);
                assert(!colo_final_skip(&demo, &end, &run, NULL));
            }
        }
        tutorial_boss_end_update(&end, NULL, 1, DT);
        stage_dialogue_update(&run, NULL, &player, end.step == BOSS_EPILOGUE, DT);
        if (run.current >= 0) {
            const int id = data->messages[run.current].id;
            if (id >= 16 && id <= 18) {
                assert(end.step == BOSS_EPILOGUE && end.step_t >= COLO_FINAL_MESSAGE);
                if (id == 18) assert(demo.quake_at >= 0 && end.step_t >= demo.quake_at + 1.5f);
                seen |= 1 << (id - 16);
            }
        }
        colo_final_update(&demo, &end, &run, NULL, NULL);
    }
    assert(saw_results && tutorial_boss_finished(&end) && end.black == 1);
    if (skip) assert(skipped && seen == 1 && demo.quake_at < 0);
    else if (data) assert(seen == 7 && demo.quake_at >= COLO_FINAL_MESSAGE);
}

static void finale_quake_skip(void) {
    int16_t sample = 100, pcm[2];
    AudioWave wave = {.pcm = &sample, .frames = 1, .channels = 1, .rate = 48000};
    AudioVariant variant = {.weight = 1, .layer_count = 1, .layers = {{0, 1, 1, 1, 1}}};
    AudioCue cue = {.name = "colo_quake", .variant_count = 1, .variants = &variant};
    AudioBank bank = {.waves = &wave, .wave_count = 1, .cues = &cue, .cue_count = 1};
    AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_cue_bank(&mixer, &bank);
    StageDialogueRun run;
    stage_dialogue_reset(&run, NULL, NULL, NULL);
    TutorialBoss end = {.step = BOSS_EPILOGUE, .step_t = 20};
    ColoFinal demo;
    colo_final_arm(&demo, &end);
    demo.step = COLO_FINAL_MS17;
    colo_final_update(&demo, &end, &run, &mixer, &bank);
    audio_mix(&mixer, pcm, 1);
    assert(mixer.voices[0].pcm && mixer.voices[0].loop);
    assert(colo_final_skip(&demo, &end, &run, &mixer));
    for (int second = 1; second <= 2; second++) {
        tutorial_boss_end_update(&end, &mixer, 0, 1);
        colo_final_update(&demo, &end, &run, &mixer, &bank);
        audio_mix(&mixer, pcm, 1);
        if (second == 1) assert(mixer.voices[0].pcm && mixer.voices[0].multiplier == .5f);
    }
    assert(tutorial_boss_finished(&end) && !mixer.voices[0].pcm);
}

static void finale_test(void) {
    finale_quake_skip();
    const int beck_reveal = colo_cleanup_route(PLAYER_BECK, 0);
    assert(beck_reveal && colo_final_route(beck_reveal, 0));
    assert(!colo_final_route(beck_reveal, 1));  /* EX and Boss Rush stop after the reveal. */
    assert(!colo_cleanup_route(PLAYER_CALL, 0) && !colo_cleanup_route(PLAYER_RAY, 0));
    assert(!colo_cleanup_route(PLAYER_BECK, 1));  /* Synthetic performance battles. */
    reset();
    boss.d13.cleanup_beck = 1;
    boss.state = BS05_DEAD;
    step();
    assert(!colo_final_route(boss.d13.final_reveal, 0));
    MessagePage pages[3] = {{0, 0, MSG_WINDOW_CAPTION, "", "Trinity", ""},
                           {1, 1, MSG_WINDOW_CONNECTION, "White", "Beck", ""},
                           {0, 1, MSG_WINDOW_CONNECTION, "Call", "Warning", ""}};
    StageDialogue data = {.pages = pages, .page_count = 3, .message_count = 3,
        .messages = {{.id = 16, .count = 1, .kind = DIALOGUE_TOUCH, .delay = 4.5f,
                      .box = {-1e9f, -1e9f, 1e9f, 1e9f}},
                     {.id = 17, .first = 1, .count = 1, .kind = DIALOGUE_AFTER, .after = 16},
                     {.id = 18, .first = 2, .count = 1, .kind = DIALOGUE_AFTER, .after = 17, .delay = 1.5f}}};
    colo_final_dialogue(&data);
    final_demo(&data, NULL, 0);
    final_demo(&data, NULL, 1);
    final_demo(NULL, NULL, 0);
    Camera cam = {0};
    assert(fabsf(colo_cleanup_camera(9.5f, &cam) - 2.41421356f) < .00001f);
    assert(cam.pos[0] == -1980 && fabsf(cam.pos[2] + 912) < .001f);
    colo_final_camera(1, -1, &cam);
    assert(fabsf(cam.pos[0] + 459.25067f) < .001f && fabsf(cam.pos[1] - 52585.824f) < .01f);
    const float fov = colo_final_camera(11.5f, -1, &cam), z = cam.pos[2];
    assert(cam.pos[0] < -700 && cam.yaw < .5f);
    const Camera base = cam;
    View pulled_back;
    camera_view(&base, &pulled_back);
    assert(colo_final_camera(15, .069165f, &cam) != fov && fabsf(cam.pos[2] - z) > 5);
    /* InterpData_48's first shake peak is almost entirely along the pulled-back camera's up axis. */
    for (int k = 0; k < 3; k++)
        assert(fabsf(cam.pos[k] - base.pos[k] - 8.36171722f * pulled_back.up[k]) < .02f);
    assert(colo_final_camera(16, 1, &cam) == fov && cam.pos[2] == z);
    int jolts = 0;
    GameRumbleCue last = RUMBLE_NONE;
    float turned = 0;
    for (int i = 0; i < 360; i++) {
        const float t = i * DT;
        colo_final_camera(15 + t, t, &cam);
        turned = fmaxf(turned, fmaxf(fabsf(cam.pitch - base.pitch), fabsf(cam.yaw - base.yaw)));
        const GameRumbleCue cue = colo_quake_rumble(t, DT);
        assert(cue >= RUMBLE_LIGHT);
        jolts += cue == RUMBLE_HEAVY && last != RUMBLE_HEAVY;
        last = cue;
    }
    assert(jolts == 4 && turned > .002f && turned < .01f);  /* slight: under .6 degrees */
    assert(colo_quake_rumble(-1, DT) == RUMBLE_NONE);
}

static void pose_worm(const Character *rig, float (*skin)[12]) {
    const char *main, *head, *foot;
    float time, head_t, foot_t, model[12];
    int loop, head_loop;
    uint32_t body;
    if (!bs13_worm_pose(&boss, &main, &time, &loop, &head, &head_t, &head_loop, &foot, &foot_t, model, &body))
        return;
    const AnimLayer to = {character_clip(rig, main), time, loop};
    const AnimLayer overlays[] = {{character_clip(rig, head), head_t, head_loop}, {character_clip(rig, foot), foot_t, 1}};
    const float weights[] = {1, 1};
    const uint8_t masks[] = {1, 2};
    assert(to.clip >= 0 && overlays[0].clip >= 0 && overlays[1].clip >= 0);
    character_pose_layers(rig, NULL, &to, 1, overlays, weights, masks, 2, skin);
    if (boss.d13.wfacing < 0) character_mirror(rig, skin);
    bs13_store_worm_sockets(&boss, rig, (const float (*)[12])skin, model);
    assert(boss.d13.spine_valid);
}

static void worm_rig(const char *path) {
    Character rig;
    char error[256];
    const int loaded = character_load(&rig, path, error, sizeof(error));
    if (loaded) fprintf(stderr, "Cannot load Trinity Wurm: %s\n", error);
    assert(loaded == 0);
    float (*skin)[12] = calloc(rig.bone_count, sizeof(*skin));
    assert(skin);
    reset();
    boss.d13.phase = BS13_PHASE_WORM_INTRO;
    boss.d13.worm_model = &rig;
    bs13_worm_appearance(&boss);
    bs13_worm_anim(&boss.d13, "Bs13B_AppearanceStay_M", "H_Bs13B_AppearanceStay_H", 1);
    for (int facing = -1; facing <= 1; facing += 2) {
        boss.d13.wfacing = facing;
        bs13_refresh_worm_sockets(&boss);
        const float depth = boss.d13.spine[4][0];
        pose_worm(&rig, skin);
        float m[12], aim[3];
        bs13_worm_model(&boss, m);
        assert(character_socket(&rig, "spine5_head_Aim", (const float (*)[12])skin, m, aim));
        assert(fabsf(depth - boss.d13.spine[4][0]) < .01f);
        assert(aim[0] < depth && (aim[1] - boss.d13.spine[4][1]) * facing > 0);
    }
    for (int first = 0; first < BS13_SEGMENTS; first++) {
        reset();
        Bs13Data *d = &boss.d13;
        d->phase = BS13_PHASE_WORM;
        d->worm_model = &rig;
        d->segments = BS13_WORM_ALL & ~((1 << first) - 1);
        d->rush_y = d->center_y;
        bs13_worm_state(&boss, BS13_W_MOVE);
        for (int facing = -1; facing <= 1; facing += 2) {
            d->wfacing = facing;
            bs13_worm_rush_pose(&boss);
            bs13_refresh_worm_sockets(&boss);
            pose_worm(&rig, skin);
            assert(d->foot_center_valid & (1u << first));
            assert(fabsf(d->foot_center[first][2] + BS13_SEG_Z - BS13_SEG_HALF_HEIGHT - d->ground) < .01f);
        }
        if (first > 0) {
            bs13_worm_turn_anim(d, 0);
            for (int frame = 0; frame < 60; frame++) {
                bs13_worm_update(&boss, 400, DT);
                bs13_refresh_worm_sockets(&boss);
                pose_worm(&rig, skin);
                assert(fabsf(d->foot_center[first][2] + BS13_SEG_Z - BS13_SEG_HALF_HEIGHT - d->ground) < .01f);
            }
            assert(!d->worm_turn && d->wfacing == -1);
        }
    }
    for (int action = 0; action < 3; action++) {
        reset();
        Bs13Data *d = &boss.d13;
        d->phase = BS13_PHASE_WORM;
        d->wnext = action == 0 ? BS13_W_MOVE : action == 1 ? BS13_W_DIFFUSE : BS13_W_STANDUP;
        player.z += 1200;
        bs13_worm_appear(&boss);
        unsigned exposed = 0;
        int beam_head = 0;
        for (int i = 0; i < 1200 && d->wstate != BS13_W_IN_WALL && d->wstate != BS13_W_STAY; i++) {
            step();
            pose_worm(&rig, skin);
            for (int k = 0; k < 5; k++)
                if (bs13_worm_part_out(&boss, k)) exposed |= 1u << k;
            if (d->beam == 2 && bs13_worm_part_out(&boss, 4)) beam_head++;
        }
        assert(exposed & (1u << 4));
        if (action == 0) assert(exposed == 31);
        if (action == 1) assert((exposed & 12) == 12);
        if (action == 2) assert(beam_head > 300);
    }
    free(skin);
    character_free(&rig);
}

static float cloud_bone_volume(const float m[12]) {
    return m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) +
           m[2] * (m[3] * m[7] - m[4] * m[6]);
}

static void cloud_barrier_rig(const Character *rig) {
    reset();
    boss.facing = 1;
    boss.d13.cloud_model = rig;
    boss.d13.phase_t = .1f;
    bs05_state(&boss, BS13_C_R_SEP);
    bs13_anim(&boss.d13, "Bs13A_Separation_All5", 1);
    const char *clip;
    float model[12], time, large[128][12], small[128][12], spun[128][12];
    int loop;
    assert(bs13_pose(&boss, &clip, &time, &loop, model) && !strcmp(clip, "Bs13A_Separation_All5"));
    assert(bs13_cloud_skin_pose(&boss, rig, clip, time, loop, large));
    bs13_set_barrier(&boss, 1);
    assert(bs13_pose(&boss, &clip, &time, &loop, model) && !strcmp(clip, "Bs13A_Separation_All1"));
    assert(bs13_cloud_skin_pose(&boss, rig, clip, time, loop, small));
    bs13_set_barrier(&boss, 4);
    boss.d13.phase_t += .25f;
    assert(bs13_pose(&boss, &clip, &time, &loop, model) && !strcmp(clip, "Bs13A_Separation_All5"));
    assert(bs13_cloud_skin_pose(&boss, rig, clip, time, loop, spun));
    unsigned xel_bones = 0;
    for (unsigned k = 0; k < rig->bone_count; k++) {
        if (rig->bone_flags[k] & BS13_CLOUD_RING_BONE) assert(memcmp(large[k], spun[k], sizeof(large[k])));
        if (rig->bone_flags[k] & BS13_CLOUD_XEL_BONE) {
            assert(cloud_bone_volume(small[k]) < .75f * cloud_bone_volume(large[k]));
            xel_bones++;
        }
    }
    assert(xel_bones > 0);

    FxSystem systems[] = {{.name = "bs13_recovery_tooth"}, {.name = "bs13_recovery_ring"}, {.name = "bs13_panel_release"}};
    const EffectLibrary lib = {.system_count = 3, .systems = systems};
    EffectWorld *world = malloc(sizeof(*world));
    assert(world);
    fx_world_init(world, &lib);
    bs13_refresh_cloud_sockets(&boss);
    bs13_effects(&boss, world, NULL);
    unsigned seen[3] = {0};
    for (int k = 0; k < FX_MAX_INSTANCES; k++) {
        const FxInstance *fx = &world->inst[k];
        if (!fx->alive) continue;
        const char *socket = fx->system == 1 ? (seen[1] ? "ring2" : "ring1") : "Center";
        seen[fx->system]++;
        if (fx->system == 2) continue;
        float at[3];
        assert(character_socket(rig, socket, (const float (*)[12])spun, model, at));
        for (int j = 0; j < 3; j++) assert(fabsf(fx->origin[j] - at[j]) < .01f);
    }
    assert(seen[0] == 1 && seen[1] == 2 && seen[2] == 1);
    free(world);

    /* The non-moving overlay has a constant authored 0.8 scale on M_Xel. */
    bs13_stay(&boss);
    assert(bs13_pose(&boss, &clip, &time, &loop, model));
    assert(bs13_cloud_skin_pose(&boss, rig, clip, time, loop, large));
    bs13_set_barrier(&boss, 1);
    assert(bs13_cloud_skin_pose(&boss, rig, clip, time, loop, small));
    for (unsigned k = 0; k < rig->bone_count; k++)
        if (rig->bone_flags[k] & BS13_CLOUD_XEL_BONE)
            assert(fabsf(cloud_bone_volume(small[k]) / cloud_bone_volume(large[k]) - .512f) < .002f);
}

static void cloud_rotation_facing(const Character *rig) {
    static const char *const clips[] = {"Bs13A_SeparationStart_All", "Bs13A_Separation_All5", "Bs13A_Separation_All1",
                                       "Bs13A_AbsorptionStart_All", "Bs13A_Absorption_All5", "Bs13A_Absorption_All1",
                                       "Bs13A_AbsorptionReturn_All"};
    const float times[] = {.6f, .3f, .3f, .4f, .3f, .3f, .2f};
    LevelVertex *verts = malloc(rig->vertex_count * sizeof(*verts));
    assert(verts);
    reset();
    boss.d13.cloud_model = rig;
    for (unsigned k = 0; k < sizeof(clips) / sizeof(*clips); k++) {
        bs13_set_barrier(&boss, k == 2 || k == 5 ? 1 : 4);
        bs13_anim(&boss.d13, clips[k], k == 1 || k == 2 || k == 4 || k == 5);
        boss.d13.anim_t = times[k];
        float right[2] = {0, 0};
        for (int facing = 1; facing >= -1; facing -= 2) {
            boss.facing = facing;
            const char *clip;
            float skin[128][12], model[12], time;
            int loop;
            assert(bs13_pose(&boss, &clip, &time, &loop, model) && !strcmp(clip, clips[k]));
            assert(bs13_cloud_skin_pose(&boss, rig, clip, time, loop, skin));
            bs13_refresh_cloud_sockets(&boss);
            assert(boss.d13.sockets_valid);
            for (int j = 0; j < 2; j++) {
                float at[3];
                assert(character_socket(rig, j ? "Core" : "Center", (const float (*)[12])skin, model, at));
                for (int i = 0; i < 3; i++) assert(fabsf(at[i] - (j ? boss.d13.core : boss.d13.center)[i]) < .01f);
            }
            character_skin(rig, (const float (*)[12])skin, model, NULL, verts);
            float eye[2] = {0, 0};
            unsigned count = 0;
            for (unsigned s = 0; s < rig->section_count; s++) {
                const CharSection *section = &rig->sections[s];
                if (section->trinity.kind != CHAR_TRINITY_EYE) continue;
                for (unsigned i = section->first; i < section->first + section->count; i++, count++)
                    for (int j = 0; j < 2; j++) eye[j] += verts[rig->indices[i]].pos[j] - boss.d13.center[j];
            }
            assert(count);
            for (int j = 0; j < 2; j++) eye[j] /= count;
            assert(eye[0] < -35 && eye[0] < -fabsf(eye[1]));
            if (facing > 0) memcpy(right, eye, sizeof(right));
            else if (rig->mirror) assert(fabsf(right[0] - eye[0]) < 20 && fabsf(right[1] + eye[1]) < 20);
        }
    }
    free(verts);
}

static void cloud_rig(const char *path) {
    Character rig;
    char error[256];
    const int loaded = character_load(&rig, path, error, sizeof(error));
    if (loaded) fprintf(stderr, "Cannot load Trinity cloud: %s\n", error);
    assert(loaded == 0);
    reset();
    boss.d13.cloud_model = &rig;
    player.z += 1500;
    bs13_attack(&boss, BS13_C_G_SEP);
    int tested = 0;
    for (int i = 0; i < 1000 && boss.state != BS13_C_STAY; i++) {
        step();
        assert(boss.d13.sockets_valid);
        const float dz = boss.d13.center[2] - boss.z;
        if (boss.d13.barrier > 1 || fabsf(dz) < 40) continue;
        const float side = dz < 0 ? -1 : 1;
        cloud_fire(SHOT_BUSTER, boss.z - side * 90);
        bs13_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.weaken == 0 && player.shots[0].active);
        cloud_fire(SHOT_BUSTER, boss.d13.center[2] + side * 90);
        bs13_update(&boss, &player, NULL, NULL, &health, 0);
        assert(boss.weaken == 4 && !player.shots[0].active);
        tested = 1;
        break;
    }
    assert(tested);
    cloud_barrier_rig(&rig);
    cloud_rotation_facing(&rig);
    boss.d13.cloud_model = NULL;
    character_free(&rig);
}

/* The instanced meshes reproduce the expanded triangles; the squares cover every box once. */
static void stream_instances(Bs13Stream *stream, const Camera *cam) {
    Bs13BeamGeometry g;
    assert(bs13_geometry_build(&g, stream));
    const EffectLibrary *lib = stream->lib;
    const FxSystem *system = &lib->systems[stream->system];
    static Bs13BeamInstance instances[BS13_STREAM_INSTANCES];
    static FxVertex expanded[FX_MAX_PARTICLES * 9000];
    const View view = {.right = {0, 1, 0}, .up = {0, 0, 1}, .forward = {1, 0, 0}, .sx = .001f, .sy = .001f};
    for (int e = 0; e < BS13_SQUARES; e++) {
        const FxMesh *mesh = &lib->meshes[lib->emitters[system->first + e].mesh];
        const Bs13BeamPart *part = &g.part[e], *squares = &g.part[BS13_SQUARES + e];
        assert(part->indices == mesh->index_count && part->vertices <= mesh->vertex_count);
        assert(squares->indices / 6 == squares->vertices / 4 && squares->indices / 6 >= mesh->index_count / 3 / 15);
        for (uint32_t k = 0; k < part->indices; k++) {
            const Bs13BeamVertex *v = &g.vertices[part->vertex + g.indices[part->index + k]];
            assert(g.indices[part->index + k] < part->vertices);
            assert(!memcmp(v->trail.pos, mesh->vertices + mesh->indices[k] * 5, 3 * sizeof(float)));
        }
        /* One shell keeps the expansion small. */
        FxDraw draws[2 * FX_MAX_INSTANCES];
        uint32_t used = 0;
        static EffectWorld one;
        fx_world_init(&one, lib);
        bs13_shell_unpack(&stream->shell[0], &one.inst[0]);
        const unsigned nd = fx_build(&one, cam->pos, view.right, view.up, expanded, 8 * sizeof(expanded) / sizeof(*expanded),
                                     draws, 2 * FX_MAX_INSTANCES, &used);
        assert(nd == 2 && used <= sizeof(expanded) / sizeof(*expanded));
        static Bs13Stream single;
        single.lib = lib;
        single.system = stream->system;
        single.shell[0] = stream->shell[0];
        const uint32_t n = bs13_stream_instances(&single, cam, &view, e, instances, BS13_STREAM_INSTANCES);
        assert(n && n == single.shell[0].count[e] && draws[e].count == n * part->indices);
        for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < part->indices; k += 97) {
            const float *p = g.vertices[part->vertex + g.indices[part->index + k]].trail.pos;
            const FxVertex *want = &expanded[draws[e].first + i * part->indices + k];
            for (int j = 0; j < 3; j++) {
                const float *r = instances[i].row[j];
                assert(fabsf(r[0] * p[0] + r[1] * p[1] + r[2] * p[2] + r[3] - want->pos[j]) < .05f);
            }
            if (e == BS13_TRAIL_BOXES) assert(!memcmp(instances[i].color, want->color, 4));
        }
        assert(bs13_stream_instances(&single, cam, &view, BS13_SQUARES + e, instances, BS13_STREAM_INSTANCES) == n);
        for (uint32_t i = 0; i < n; i++) assert(hypotf(instances[i].turn[0], instances[i].turn[1]) > .5f);
    }
    bs13_geometry_free(&g);
}

static void stream_reference(const char *path) {
    EffectLibrary lib;
    char error[256];
    assert(!effects_load(&lib, path, error, sizeof(error)));
    Bs13Stream *stream = bs13_stream_create(&lib);
    if (!stream) {
        effects_free(&lib);
        puts("No reference mesh in this effects bank; using sprite fallback");
        exit(77);
    }
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_WORM;
    d->beam = 2;
    d->beam_dir[0] = -1;
    d->spine_valid = 1;
    d->spine[4][1] = d->walls[1] - 100;
    d->spine[4][2] = d->ground + 600;
    const Camera cam = {.pos = {-1800, BS13_TRIGGER_Y, -300}};
    static EffectWorld context;
    fx_world_init(&context, &lib);
    float trail_y = 0;
    for (int frame = 0; frame < 90; frame++) {
        bs13_xels_update(&boss, &player, DT);
        bs13_beam_fire(&boss, DT);
        bs13_stream_update(stream, &context, &boss, DT);
        static FxInstance shell;
        const FxInstance *first = &shell;
        bs13_shell_unpack(&stream->shell[0], &shell);
        for (int i = 0; i < BS13_XELS; i++)
            for (int e = 0; e < BS13_SHELL_EMITTERS; e++) assert(stream->shell[i].count[e] < BS13_SHELL_PARTICLES);
        if (frame == 8) {
            assert(first->em[1].count && first->em[0].count);
            trail_y = first->em[1].p[0].pos[1];
        }
        if (frame == 14) {
            assert(first->origin[1] < trail_y - 80 && first->em[1].p[0].pos[1] == trail_y);
            assert(first->em[0].p[0].rot[2] > 2 && first->em[1].p[0].rot[1] > 0);
        }
    }
    stream_instances(stream, &cam);
    /* Defeated in the sweep: the shots in flight and the new ones stay visible until the core appears. */
    assert(!bs13_worm_last_action(&boss));
    bs13_worm_defeat(&boss);
    d->wstate = BS13_W_BEAM;
    assert(bs13_worm_last_action(&boss));  /* the shell around her head, until she collapses */
    const float height = d->spine[4][2];
    d->spine[4][2] = d->ground + 80;
    d->floor_h[BS13_FLOORS - 1] = 512;
    assert(bs13_worm_last_action(&boss));  /* also past a raised block */
    d->floor_h[BS13_FLOORS - 1] = 0;
    d->spine[4][2] = height;
    d->wstate = BS13_W_COLLAPSE;
    assert(!bs13_worm_last_action(&boss));
    d->wstate = BS13_W_BEAM;
    for (int frame = 0; frame < 30; frame++) {
        bs13_xels_update(&boss, &player, DT);
        bs13_beam_fire(&boss, DT);
        bs13_stream_update(stream, &context, &boss, DT);
        int shots = 0;
        for (int i = 0; i < BS13_XELS; i++) {
            const int beam = d->xels[i].kind == BS13_XEL_BEAM;
            assert(!!stream->shell[i].alive == beam);
            shots += beam;
        }
        assert(shots > 5);
    }
    d->phase = BS13_PHASE_CORE;
    bs13_stream_update(stream, &context, &boss, DT);
    for (int i = 0; i < BS13_XELS; i++) assert(!stream->shell[i].alive);
    free(stream);
    effects_free(&lib);
}

/* Her knees and feet stay on the floor from the landing until she stands in FinalDemo. */
static void trinity_floor_contact(const Character *trinity) {
    static float skin[256][12];
    LevelVertex *out = malloc(trinity->vertex_count * sizeof(*out));
    TutorialBoss end = {0};
    reset();
    Bs13Data *d = &boss.d13;
    d->phase = BS13_PHASE_FINAL;
    d->final_reveal = 1;
    d->trinity_origin[2] = d->ground + 324;
    boss.state = BS05_DEAD;
    const float land = bs13_trinity_land(d);
    assert(out);
    for (int frame = 0; frame < 14 * 60; frame++) {
        const float t = frame * DT;
        d->phase_t = land + fminf(t, 4);
        if (t > 4) end.step = BOSS_EPILOGUE, end.step_t = t - 4;
        const char *clip;
        float time, model[12], lowest = 1e9f;
        int loop;
        assert(bs13_trinity_pose(&boss, &clip, &time, &loop, model));
        colo_final_trinity_pose(&end, &clip, &time, &loop, model);
        const AnimLayer layer = {character_clip(trinity, clip), time, loop};
        assert(layer.clip >= 0);
        character_pose(trinity, NULL, &layer, 1, NULL, 0, 0, skin);
        character_skin(trinity, (const float (*)[12])skin, model, NULL, out);
        for (uint32_t v = 0; v < trinity->vertex_count; v++) lowest = fminf(lowest, out[v].pos[2]);
        assert(lowest > d->ground - 1.5f && lowest < d->ground + 9);
    }
    free(out);
}

/* Leaving the core phase must free the slots of both death effects: their meshes live forever. */
static void core_effects_end(const char *path) {
    EffectLibrary lib;
    char error[256];
    assert(!effects_load(&lib, path, error, sizeof(error)));
    static EffectWorld world;
    fx_world_init(&world, &lib);
    reset();
    Bs13Data *d = &boss.d13;
    boss.trinity = 1;
    d->phase = BS13_PHASE_CORE;
    d->core_fx_pending = 1;
    bs13_effects(&boss, &world, NULL);
    const int fx = d->core_fx, detail = d->core_detail_fx;
    for (int k = 0; k < 600; k++) fx_update(&world, DT);
    assert(fx_alive(&world, fx) && fx_alive(&world, detail));
    d->phase = BS13_PHASE_FINAL;
    bs13_effects(&boss, &world, NULL);
    assert(!fx_alive(&world, fx) && !fx_alive(&world, detail));
    effects_free(&lib);
}

/* Trinity's bubbles: every live one is drawn, small cubes carry the rim colour, and instances cost no vertices. */
/* The worm's bubbles as squares: every cube once, and covering, on average, what the kept faces of tumbling cubes cover. */
static void bubble_squares(const char *path) {
    static EffectLibrary lib;
    char error[256];
    assert(!effects_load(&lib, path, error, sizeof(error)));
    unsigned meshes = 0;
    for (uint32_t i = 0; i < lib.mesh_count; i++) {
        const FxMesh *m = &lib.meshes[i];
        const unsigned cubes = bs13_xel_cubes(m, NULL, NULL);
        if (!cubes) continue;
        meshes++;
        assert(cubes == 50);
        Bs13BeamVertex v[200];
        uint16_t indices[300];
        assert(bs13_xel_cubes(m, v, indices) == cubes);
        for (int k = 0; k < 300; k++) assert(indices[k] / 4 == k / 6);
        for (unsigned a = 0; a < cubes; a++) {
            assert(v[a * 4].square.half > 1.5f && v[a * 4].square.half < 3);
            for (unsigned b = 0; b < a; b++) assert(memcmp(v[a * 4].square.centre, v[b * 4].square.centre, 12));
        }
    }
    assert(meshes == 1);
    effects_free(&lib);

    const float right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    float last = 0;
    for (int alpha = 0; alpha <= 255; alpha += 5) {
        FxXelInstance o = {.row = {{2, 0, 0, 0}, {0, 2, 0, 0}, {0, 0, 2, 0}}, .rim = {1, 0}, .color = {20, 0, 60, (uint8_t)alpha}};
        double kept = 0, area = 0;
        for (int k = 0; k < 10000; k++) {  /* the material's mask over the visible faces */
            const double c = (k + .5) / 10000, edge = pow(1 - c, 4), a = alpha / 255.0;
            area += c;
            if (a + (1 - a) * edge >= .3333) kept += c;
        }
        bs13_xel_square(&o, right, up);
        const float side = hypotf(o.eye[0], o.eye[1]) / 2;
        assert(fabs(side * side - 1.5 * kept / area) < .02 && side >= last - 1e-4f);
        assert(o.color[1] == 0 && o.color2[1] == 0 && o.color2[0] >= o.color[0]);  /* the far faces show more rim */
        last = side;
    }
}

static void bubble_budget(const char *path) {
    static EffectLibrary lib;
    static EffectWorld world;
    static FxVertex vertices[32766];
    static FxDraw draws[128];
    static FxXelInstance instances[512];
    static const char *const names[] = {"bs13_piece", "bs13_root", "bs13_penetrate", "bs13_emersion_usual_omen"};
    enum { SYSTEMS = sizeof(names) / sizeof(*names) };
    const float cam[3] = {-2600, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1}, at[3] = {0};
    char error[256];
    assert(!effects_load(&lib, path, error, sizeof(error)));
    FxXelBatch batch = {.instances = instances, .capacity = 512, .index_budget = 72000, .shared = 1};
    for (int x = 0; x < SYSTEMS; x++) {
        const int id = effects_find(&lib, names[x]);
        assert(id >= 0);
        batch.source[x] = (unsigned)id + 1;
        for (uint32_t k = 0; k < lib.systems[id].count; k++) {
            const FxEmitter *e = &lib.emitters[lib.systems[id].first + k];
            if (e->mesh >= 0 && e->material == FX_MAT_TRINITY_XEL && !lib.meshes[e->mesh].specks) batch.emitter_mask[x] |= 1u << k;
        }
    }
    for (int crowd = 0; crowd < 2; crowd++) {
        fx_world_init(&world, &lib);
        for (int k = 0; crowd && k < 30; k++) assert(fx_spawn(&world, (int)batch.source[0] - 1, at) >= 0);
        int handle[SYSTEMS] = {0};
        for (int x = 1; x < SYSTEMS; x++) assert((handle[x] = fx_spawn(&world, (int)batch.source[x] - 1, at)) >= 0);
        for (int i = 0; i < 45; i++) fx_update(&world, DT);
        batch.count = 0;
        world.xel_batch = &batch;
        uint32_t used = 0, indices = 0;
        const uint32_t count = fx_build(&world, cam, right, up, vertices, 32766, draws, 128, &used);
        world.xel_batch = NULL;
        unsigned drawn[SYSTEMS] = {0}, live[SYSTEMS] = {0}, specks = 0;
        for (uint32_t i = 0; i < count; i++) {
            const FxDraw *d = &draws[i];
            const FxEmitter *e = &lib.emitters[lib.systems[d->source_system - 1].first + d->source_emitter];
            if (e->mesh < 0) continue;
            const FxMesh *mesh = &lib.meshes[e->mesh];
            if (d->instance_count) indices += d->count;
            for (int x = 0; x < SYSTEMS; x++)
                if (batch.source[x] == d->source_system)
                    drawn[x] += d->instance_count ? d->instance_count : d->count / (mesh->speck_count * 6);
            if (d->instance_count || !mesh->specks || e->material != FX_MAT_TRINITY_XEL) continue;
            specks++;
            for (uint32_t v = 0; v < d->count; v += 6) {  /* one rim colour per square, not a gradient */
                const FxVertex *q = &vertices[d->first + v];
                for (int j = 1; j < 6; j++) assert(q[j].uv[0] == q->uv[0] && q[j].uv[1] == q->uv[1]);
                assert(q->color2[2] > 127);
            }
        }
        for (int x = 1; x < SYSTEMS; x++) {
            const FxInstance *in = &world.inst[handle[x] & 0xff];
            for (uint32_t k = 0; k < lib.systems[in->system].count; k++) live[x] += in->em[k].count;
            assert(live[x] && drawn[x] == live[x]);
        }
        assert(specks && indices && indices <= batch.index_budget && used < 32766 && (!crowd || drawn[0] >= 30));
    }
    effects_free(&lib);
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--trinity")) {
        Character trinity;
        char error[256];
        assert(!character_load(&trinity, argv[2], error, sizeof(error)));
        trinity_floor_contact(&trinity);
        character_free(&trinity);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--stream")) {
        stream_reference(argv[2]);
        core_effects_end(argv[2]);
        bubble_budget(argv[2]);
        bubble_squares(argv[2]);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "--transition")) {
        Character worm, core, bud;
        char error[256];
        assert(!character_load(&worm, argv[2], error, sizeof(error)));
        assert(!character_load(&core, argv[3], error, sizeof(error)));
        assert(!character_load(&bud, argv[4], error, sizeof(error)));
        assert(character_clip(&bud, "Bs13B_BudOpen") >= 0 && character_clip(&bud, "Bs13B_BudClose") >= 0);
        assert(character_clip(&worm, "Bs13B_AppearancePose_wam_M") >= 0);
        assert(character_clip(&worm, "H_Bs13B_AppearanceStay_H") >= 0);
        assert(character_clip(&worm, "Bs13B_MoveStart5_M") >= 0);
        assert(character_clip(&core, "Bs13A_Core_front") >= 0);
        demo_core_dive(&core);
        wurm_transition(0, 0, &worm, &core);
        character_free(&worm);
        character_free(&core);
        character_free(&bud);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--cloud")) {
        cloud_cannon();
        cloud_weakening();
        cloud_weapon_contact();
        cloud_shield_transitions();
        cloud_rig(argv[2]);
        return 0;
    }
    trinity_intro(NULL, NULL);
    encounter_render();
    battle_barrier();
    cloud_cannon();
    cloud_weakening();
    cloud_weapon_contact();
    cloud_shield_transitions();
    cloud_volley();
    cloud_return_platforms();
    floor_light();
    wurm_transition(0, 0, NULL, NULL);
    wurm_transition(0, 1, NULL, NULL);
    wurm_transition(COLO_WURM_RAY, 0, NULL, NULL);
    wurm_transition(COLO_WURM_RUSH, 0, NULL, NULL);
    cloud_death_slow();
    death_bursts();
    worm_floor_contact();
    worm_falls();
    worm_spray_fall();
    worm_bubbles();
    worm_rush_start();
    worm_rush();
    worm_blast_and_fine_play();
    worm_lower_chain();
    worm_segment_contacts();
    worm_segment_pose();
    worm_spray();
    worm_beam_stream();
    worm_sweep();
    core_launch(0);
    core_launch(1);
    trinity_spawn_height();
    final_core();
    finale_test();
    if (argc > 1) worm_rig(argv[1]);
    if (argc > 2) cloud_rig(argv[2]);
    if (argc == 5) {
        StageDialogue exported;
        AudioBank voices;
        char error[256];
        assert(!stage_dialogue_load(&exported, argv[3]));
        assert(!audio_load(&voices, argv[4], error, sizeof(error)));
        assert(audio_find_music(&voices, "colo_ending") >= 0 && audio_find_cue(&voices, "colo_quake") >= 0);
        assert(audio_find_cue(&voices, "bs13b_core_loop") >= 0 && audio_find_cue(&voices, "bs13b_purify") >= 0);
        assert(audio_find_cue(&voices, "bs13_rush") >= 0 && audio_find_cue(&voices, "bs13_bite") >= 0);
        trinity_intro(&exported, &voices);
        for (int id = 16; id <= 18; id++) {
            const int at = dialogue_index(&exported, id);
            assert(at >= 0 && exported.messages[at].kind == DIALOGUE_SCRIPTED && !exported.messages[at].delay);
            const DialogueMessage *message = &exported.messages[at];
            assert(message->count == (id == 16 ? 2 : id == 17 ? 1 : 4));
            for (int page = 0; page < message->count; page++)
                assert(audio_find_cue(&voices, exported.pages[message->first + page].cue) >= 0);
        }
        for (int i = 0; i < exported.message_count; i++) if (exported.messages[i].id < 16) exported.messages[i].kind = DIALOGUE_SCRIPTED;
        final_demo(&exported, &voices, 0);
        audio_free(&voices);
        stage_dialogue_free(&exported);
    }
    return 0;
}
