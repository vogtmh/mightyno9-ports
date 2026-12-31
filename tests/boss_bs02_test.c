/* No assets needed for the default regressions. Use --assets <bs02.bin> <effects.bin> [hammer|pre-jet|legacy]
   for the rig and effects checks, --grounded-effects <effects.bin> [pre-fix] for just the landed ice,
   or --barrage-effects <bs02.bin> <effects.bin> for the full barrage sweep. */
#include <assert.h>
#include <stdio.h>

#include "arena_boss.h"
#include "enemy_fx.h"
#include "input_bindings.h"

#define DT (1.0f / 60.0f)

static const float room[] = {0, 0, 1728, 1000};
static const float segments[][4] = {{0, 0, 1728, 0}};
static const Level level = {.segments = segments, .segment_count = 1, .spawn_count = 1};
static BossBs05 boss;
static Enemies enemies;
static Player beck;
static Crates crates;
static int hp;

static void reset(void) {
    player_init(&beck, &level, NULL, 0);
    beck.y = beck.previous_y = 1500;
    beck.hidden = 1;
    memset(&enemies, 0, sizeof(enemies));
    memset(&crates, 0, sizeof(crates));
    crates.kind_count = 1;
    crates.kinds[0] = (CrateKind){.half_width = 48, .bottom = -48, .top = 48, .health = 8};
    bs05_init(&boss, 0, room, 400, NULL);
    boss.level = &level;
    boss.grid = &beck.grid;
    boss.crates = &crates;
    boss.d2.jet_omen_fx = boss.d2.jet_fx = boss.d2.freezing_fx = -1;
    boss.d2.hammer_omen_fx = boss.d2.hammer_fx = -1;
    for (int i = 0; i < BS02_ICE_BLOCKS; i++) boss.ice[i] = -1;
    hp = BS02_HEALTH;
}

static void step(float dt) {
    enemies_update(&enemies, &beck, &level, &beck.grid, dt);
    bs02_update(&boss, &beck, &enemies, NULL, &hp, dt);
}

static int events(int type) {
    int count = 0;
    for (int i = 0; i < enemies.event_count; i++) count += enemies.events[i].type == type;
    return count;
}

static void volleys(int advanced) {
    reset();
    hp = advanced ? 180 : 181;
    const unsigned masks[][4] = {{0, 0, 2, 0}, {0x04, 0x0a, 0x03, 0x0f}};
    const int lengths[][4] = {{3, 3, 3, 0}, {4, 4, 4, 4}};
    const int count = advanced ? 4 : 3;
    unsigned seen = 0;
    for (int volley = 0; volley < count; volley++) {
        boss.set |= 2;
        bs02_begin_action(&boss, &beck, hp);
        assert(boss.state == BS02_SHOT_HERALD && boss.d2.volley_phase == (advanced ? 2 : 1));
        const int row = boss.d2.volley_order[boss.d2.volley_no];
        assert(!(seen & (1u << row)));
        seen |= 1u << row;
        int shots = 0;
        unsigned bound = 0;
        for (int frame = 0; frame < 600 && boss.state != BS05_WAIT; frame++) {
            step(DT);
            for (int i = 0; i < enemies.event_count; i++) if (enemies.events[i].type == EEV_FIRE) {
                const EnemyBullet *b = &enemies.bullets[enemies.events[i].bullet];
                assert(b->damage == 2 && b->radius == 30 && b->vz == 0);
                assert(b->fx_kind == BULLET_FX_BS02_BOUND || b->fx_kind == BULLET_FX_BS02_STAY);
                if (b->fx_kind == BULLET_FX_BS02_BOUND) bound |= 1u << shots;
                assert(b->vy == (b->fx_kind == BULLET_FX_BS02_BOUND ? 500 : 750));
                shots++;
            }
        }
        assert(boss.state == BS05_WAIT && !(boss.set & 2) && !boss.action);
        assert(shots == lengths[advanced][row] && bound == masks[advanced][row]);
    }
    assert(seen == (1u << count) - 1 && boss.d2.volley_no == 0);
    player_free(&beck);
}

static void retry_volley(void) {
    reset();
    boss.set = 2;
    bs02_begin_action(&boss, &beck, hp);
    boss.z = 96;  /* simulate one destroyed block below the firing pose */
    boss.action = 1;
    const int row = boss.d2.volley_no;
    step(DT);
    assert(boss.state == BS02_FALL && boss.action == 1);
    for (int i = 0; i < 80 && boss.state != BS02_SHOT_HERALD; i++) step(DT);
    assert(boss.state == BS02_SHOT_HERALD && boss.action == 1 && boss.d2.volley_no == row);
    player_free(&beck);
}

static void projectiles(void) {
    reset();
    const float from[] = {0, 250, 230};
    int i = enemies_fire_bs02(&enemies, BULLET_FX_BS02_STAY, from, 100, 0, PLAYER_FREEZE_TIME, room);
    assert(i >= 0);
    EnemyBullet *b = &enemies.bullets[i];
    enemies_update(&enemies, &beck, &level, &beck.grid, .1f);
    assert(b->pos[2] == 230 && b->pos[1] == 260 && b->vz == 0);
    enemies_update(&enemies, &beck, &level, &beck.grid, .1f);
    assert(fabsf(b->vz + 36) < .01f);
    for (int j = 0; j < 120 && !b->bs02_grounded; j++) enemies_update(&enemies, &beck, &level, &beck.grid, DT);
    assert(b->active && b->bs02_grounded && b->life == 3 && b->pos[2] == 30 && !b->vz && !b->vy);
    assert(events(EEV_BS02_ARENA_GROUND) == 1);
    enemies_update(&enemies, &beck, &level, &beck.grid, 2.98f);
    assert(b->active && b->pos[2] == 30);
    enemies_update(&enemies, &beck, &level, &beck.grid, .03f);
    assert(!b->active && events(EEV_BULLET_VANISH) == 1);

    const float near_wall[] = {0, 1650, 400};
    i = enemies_fire_bs02(&enemies, BULLET_FX_BS02_BOUND, near_wall, 500, 0, PLAYER_FREEZE_TIME, room);
    b = &enemies.bullets[i];
    int bounces = 0, kicked = 0;
    for (int j = 0; j < 500 && b->active; j++) {
        enemies_update(&enemies, &beck, &level, &beck.grid, DT);
        assert(b->pos[1] >= 30 && b->pos[1] <= 1698);
        if (events(EEV_BS02_ARENA_BOUNCE)) {
            if (!bounces) assert(b->vy == -500);
            kicked |= b->vz == 1600;
            bounces++;
        }
    }
    assert(!b->active && b->bs02_bounces == 0 && bounces == 3 && kicked && events(EEV_BULLET_HIT) == 1);

    const float high[] = {0, 700, 800};
    i = enemies_fire_bs02(&enemies, BULLET_FX_BS02_BARRAGE, high, 0, -2500, PLAYER_FREEZE_TIME, room);
    b = &enemies.bullets[i];
    enemies_update(&enemies, &beck, &level, &beck.grid, .19f);
    assert(b->active && b->radius == 30 && b->vz == -2500 && fabsf(b->pos[2] - 325) < .01f);
    enemies_update(&enemies, &beck, &level, &beck.grid, .02f);
    assert(!b->active && fabsf(b->pos[2] - 300) < .01f);

    beck.hidden = 0;
    beck.y = beck.previous_y = 700;
    const float low[] = {0, 700, 230};
    const int health = beck.health;
    i = enemies_fire_bs02(&enemies, BULLET_FX_BS02_BARRAGE, low, 0, -2500, PLAYER_FREEZE_TIME, room);
    enemies_update(&enemies, &beck, &level, &beck.grid, .1f);
    assert(!enemies.bullets[i].active && beck.health == health - 3 && events(EEV_BULLET_HIT) == 1);
    assert(beck.frozen == 6 && !beck.vy && !beck.vz);
    player_free(&beck);
}

static void sweep_column(void) {
    reset();
    hp = 180;
    bs02_begin_action(&boss, &beck, hp);
    int shots = 0, turns = 0, rising = 0;
    float elapsed = 0, sweep_start = -1;
    for (int frame = 0; frame < 800 && boss.state != BS02_FREEZING; frame++) {
        const int before = boss.state;
        step(DT);
        elapsed += DT;
        if (sweep_start < 0 && boss.d2.sweep_started) sweep_start = elapsed;
        assert(boss.y >= 100 && boss.y <= 1628);
        if (before == BS02_BREATH_TURNING) assert(!events(EEV_FIRE));
        if (before != BS02_BREATH_TURNING && boss.state == BS02_BREATH_TURNING) turns++;
        if (before != BS02_DASH_UP && boss.state == BS02_DASH_UP) {
            assert(boss.z == 438 && fabsf(elapsed - sweep_start - 7) < .13f);
            rising++;
        }
        if (boss.state == BS02_DASH) assert(boss.z == 684);
        shots += events(EEV_FIRE);
    }
    assert(turns >= 2 && rising == 1 && shots > 180 && shots <= 229 && boss.state == BS02_FREEZING);
    memset(enemies.bullets, 0, sizeof(enemies.bullets));
    beck.y = 100;
    if (fabsf(beck.y - boss.y) < 100) beck.y = 1600;
    step(.049f);
    assert(!bs02_column_stream(&boss) && crates.count == 0);
    step(.002f);
    assert(bs02_column_stream(&boss) && crates.count == 0 && !events(EEV_FIRE));
    step(.098f);
    assert(crates.count == 0 && !events(EEV_FIRE));
    step(.002f);
    assert(crates.count == 6 && !events(EEV_FIRE));
    for (int i = 0; i < 6; i++) assert(bs02_ice_alive(&boss, i) && crates.c[boss.ice[i]].z == 48 + 96 * i);
    step(.5f);
    assert(!bs02_column_stream(&boss) && boss.state == BS02_FREEZE_RETURN && !events(EEV_FIRE));
    while (boss.state == BS02_FREEZE_RETURN) step(DT);
    assert(boss.state == BS02_LAND && boss.z == 576 && (boss.set & 2));
    player_free(&beck);
}

static void visible_beck(float y, float z) {
    beck.hidden = 0;
    beck.y = beck.previous_y = y;
    beck.z = beck.previous_z = z;
    beck.grounded = z == 0;
}

static int player_events(int type) {
    int count = 0;
    for (int i = 0; i < beck.event_count; i++) count += beck.events[i].type == type;
    return count;
}

static void freeze_recovery(void) {
    reset();
    visible_beck(800, 0);
    beck.vy = 1200;
    beck.vz = 400;
    beck.dashing = beck.swept_dash = 1;
    player_freeze(&beck, PLAYER_FREEZE_TIME);
    assert(beck.frozen == 6 && !beck.dashing && !beck.swept_dash && beck.dash_ended);
    assert(!beck.vy && !beck.vz && player_events(PEV_FREEZE) == 1);

    InputBindings bindings;
    input_bindings_defaults(&bindings);
    InputGate gate = {0};
    const uint32_t mash = (1u << IB_PAD_UP) | (1u << IB_PAD_DOWN) | (1u << IB_PAD_LEFT) |
                          (1u << IB_PAD_RIGHT) | (1u << IB_PAD_SOUTH);
    for (int frame = 0; frame < 60; frame++) {
        const InputRaw raw = {.pad = mash | (1u << IB_PAD_EAST) | (1u << IB_PAD_WEST)};
        const InputActions a = input_bindings_evaluate(&bindings, &raw, 1, 0, &gate);
        const PlayerInput input = {.freeze_triggers = input_gacha_count(a.pressed), .jump_held = 1};
        player_update(&beck, &level, NULL, &input, DT);
        assert(beck.freeze_gacha == 5 && beck.frozen > 0 && beck.y == 800);
    }
    for (int batch = 1; batch <= 8; batch++) {
        const InputRaw released = {0}, pressed = {.pad = mash};
        input_bindings_evaluate(&bindings, &released, 1, 0, &gate);
        const InputActions a = input_bindings_evaluate(&bindings, &pressed, 1, 0, &gate);
        const PlayerInput input = {.freeze_triggers = input_gacha_count(a.pressed), .jump_pressed = 1, .jump_held = 1};
        player_update(&beck, &level, NULL, &input, DT);
        assert(beck.freeze_gacha == (batch == 8 ? 0 : (batch + 1) * 5));
    }
    assert(!beck.frozen && beck.grounded && !player_events(PEV_JUMP) && player_events(PEV_THAW) == 1);
    player_update(&beck, &level, NULL, &(PlayerInput){.jump_pressed = 1, .jump_held = 1}, DT);
    assert(player_events(PEV_JUMP) == 1 && !player_events(PEV_THAW));

    visible_beck(800, 0);
    player_freeze(&beck, PLAYER_FREEZE_TIME);
    for (int frame = 1; frame <= 360; frame++) {
        player_update(&beck, &level, NULL, NULL, DT);
        assert((beck.frozen > 0) == (frame < 360));
    }
    assert(player_events(PEV_THAW) == 1);

    player_freeze(&beck, PLAYER_FREEZE_MASH_ONLY);
    for (int frame = 0; frame < 420; frame++) player_update(&beck, &level, NULL, NULL, DT);
    assert(beck.frozen == PLAYER_FREEZE_MASH_ONLY && !player_events(PEV_THAW));
    player_update(&beck, &level, NULL, &(PlayerInput){.freeze_triggers = 1}, DT);
    player_freeze(&beck, PLAYER_FREEZE_TIME);
    assert(beck.frozen == PLAYER_FREEZE_TIME && beck.freeze_gacha == 1 && !player_events(PEV_FREEZE));
    player_free(&beck);
}

static void freeze_interruption(void) {
    reset();
    visible_beck(1200, 0);
    bs02_shuffle_volleys(&boss, 1);
    boss.set = 2;
    boss.action = 1;
    bs05_state(&boss, BS02_SHOT_HERALD);
    boss.state_t = 1;
    player_freeze(&beck, PLAYER_FREEZE_TIME);
    step(DT);
    assert(boss.state == BS05_WAIT && boss.set == 1 && boss.d2.volley_no == 1 && !boss.action && !events(EEV_FIRE));
    beck.frozen = 0;  /* escape doesn't undo the queued counterattack */
    step(.2f);
    assert(boss.state == BS02_HAMMER_HERALD && !(boss.set & 1));
    player_free(&beck);

    reset();
    visible_beck(1200, 0);
    bs05_state(&boss, BS02_BREATH);
    boss.z = 438;
    boss.vy = 500;
    boss.d2.sweep_started = 1;
    player_freeze(&beck, PLAYER_FREEZE_TIME);
    step(DT);
    assert(boss.state == BS02_FALL && boss.d2.cancel_fx && !boss.d2.sweep_started && !boss.vy && !events(EEV_FIRE));
    for (int i = 0; i < 100 && boss.state == BS02_FALL; i++) step(DT);
    assert(boss.state == BS02_HIP_LAND && (boss.set & 1));
    player_free(&beck);

    const int states[] = {BS02_FALL, BS02_LAND, BS02_HIP_LAND, BS05_DYING, BS02_HAMMER_RETURN};
    for (int i = 0; i < 5; i++) {
        reset();
        visible_beck(1200, 0);
        bs05_state(&boss, states[i]);
        boss.z = states[i] == BS02_FALL ? 50 : 0;
        player_freeze(&beck, PLAYER_FREEZE_TIME);
        step(DT);
        assert(boss.state == states[i] && !boss.d2.cancel_fx && !!(boss.set & 1) == (i < 3));
        player_free(&beck);
    }

    reset();
    visible_beck(boss.y, 0);
    boss.z = 684;
    bs05_state(&boss, BS02_FREEZING);
    step(.15f);
    assert(beck.frozen == PLAYER_FREEZE_MASH_ONLY && boss.state == BS02_FALL &&
           !bs02_column_stream(&boss) && (boss.set & 1));
    player_free(&beck);
}

static void hammer_lifecycle(int advanced) {
    reset();
    hp = advanced ? 180 : 181;
    visible_beck(1050, 0);
    boss.set = 1;
    bs02_begin_action(&boss, &beck, hp);
    assert(bs02_shielded(&boss) && !boss.d2.hammer_damage);
    step(.999f);
    assert(!boss.d2.hammer_damage);
    step(.002f);
    assert(boss.d2.hammer_damage == (advanced ? 8 : 6) && boss.d2.hammer_advanced == advanced);
    step(.698f);
    assert(boss.state == BS02_HAMMER_HERALD && !boss.shots);
    step(.002f);
    assert(boss.shots && boss.state == BS02_HAMMER_HERALD);
    step(.498f);
    assert(boss.state == BS02_HAMMER_HERALD);
    step(.002f);
    assert(boss.state == BS02_HAMMER_JUMP && boss.target_y == 1050);
    beck.hidden = 1;
    for (int i = 0; i < 60 && boss.state == BS02_HAMMER_JUMP; i++) step(DT);
    assert(boss.state == BS02_HAMMER_STAMP && boss.z == 250);
    step(.199f);
    assert(boss.z == 250 && boss.state == BS02_HAMMER_STAMP);
    /* Outside the ordinary cylinder, inside the advanced one, and well off the ground. */
    if (!advanced) {
        visible_beck(1050 + 167, 320);
        bs02_hammer_contact(&boss, &beck, NULL, boss.y, boss.z);
        assert(!boss.d2.hammer_hit && beck.health == PLAYER_MAX_HEALTH);
    }
    visible_beck(1050 + (advanced ? 167 : 123), 320);
    player_freeze(&beck, PLAYER_FREEZE_TIME);
    const int health = beck.health;
    step(.002f);
    assert(boss.d2.hammer_hit && beck.health == health - (advanced ? 8 : 6));
    assert(!(boss.set & 1));
    beck.invincible = 0;
    step(DT);
    assert(beck.health == health - (advanced ? 8 : 6));
    for (int i = 0; i < 90 && boss.state == BS02_HAMMER_STAMP; i++) step(DT);
    assert(boss.state == BS02_HAMMER_LAND && !boss.d2.hammer_damage && bs02_shielded(&boss));
    assert(boss.d2.hammer_shake == .6f);
    step(.201f);
    assert(boss.state == BS02_HAMMER_RETURN && bs02_shielded(&boss));
    step(.199f);
    assert(boss.y == 1050 && bs02_shielded(&boss));
    for (int i = 0; i < 120 && boss.state == BS02_HAMMER_RETURN; i++) step(DT);
    assert(!bs02_shielded(&boss) && boss.y == 864 && boss.z > 0);
    assert(boss.state == (advanced ? BS02_BREATH_HERALD : BS02_HOVER_HERALD));
    player_free(&beck);
}

static void hammer_shield(void) {
    reset();
    boss.set = 1;
    bs02_begin_action(&boss, &beck, hp);
    const Shot buster = {.active = 1, .kind = SHOT_BUSTER, .swept = 1, .powered = 1, .dir = 1,
                         .previous_y = 300, .previous_z = 60, .pos = {0, 410, 60}};
    beck.shots[0] = buster;
    beck.shots[3] = buster;
    beck.shots[3].pos[1] = 330;  /* stopped by a wall before the shield */
    beck.shots[3].swept = SHOT_SWEEP_WORLD;
    bs02_shots(&boss, &beck, hp);
    assert(!beck.shots[3].refracted);
    assert(beck.shots[0].refracted && beck.shots[0].dir == -1 && boss.weaken == 0 && boss.d2.reflect_count == 1);
    beck.shots[1] = (Shot){.active = 1, .kind = SHOT_BLAST, .ray = PLAYER_WEAPON_PYRO,
                           .damage = 16, .pos = {0, 400, 50}, .extent = {80, 80}};
    bs02_shots(&boss, &beck, hp);
    assert(boss.weaken == 0);  /* Pyrogen's blast lacks bZoneHit too */
    beck.shots[1].active = 0;
    visible_beck(300, 0);
    beck.facing = 1;
    beck.weapon = PLAYER_WEAPON_BRANDISH;
    beck.attack.state = ATTACK_SLASH;
    bs02_melee(&boss, &beck, hp);
    assert(boss.weaken == 3);  /* bZoneHit goes through; unchanged Bs02 table: 12 * .3 */
    bs02_melee(&boss, &beck, hp);
    assert(boss.weaken == 3);
    bs05_state(&boss, BS02_HOVER_HERALD);
    beck.shots[2] = buster;
    bs02_shots(&boss, &beck, hp);
    assert(!beck.shots[2].refracted && boss.weaken == 9);
    player_free(&beck);
}

static void expect_pose(const char *expected, int looping) {
    const char *clip;
    float time, model[12];
    int loop;
    assert(bs02_pose(&boss, &clip, &time, &loop, model));
    assert(strcmp(clip, expected) == 0 && loop == looping);
    if (boss.d2.model) {
        float skin[128][12];
        assert(bs02_skin_pose(&boss, skin, model));
    }
}

static void intro_frame(StageDialogueRun *run) {
    static TutorialBoss fx;
    boss.hold = arena_boss_intro_hold(&boss, run);
    step(DT);
    arena_boss_card(STAGE_WATER_WORKS, &boss, &fx, NULL, NULL, run);
    stage_dialogue_update(run, NULL, &beck, 1, DT);
}

static void intro_card_framing(void) {
    Camera cam = {0};
    View view;
    camera_view_fov(&cam, &view, arena_boss_card_camera(STAGE_WATER_WORKS, &boss, &cam));
    const char *clip;
    float t, model[12];
    int loop;
    assert(bs02_pose(&boss, &clip, &t, &loop, model));
    assert(!strcmp(clip, "Bs02_Appearance2") && !loop && bs02_mirrored(&boss));

    /* Project a point at Cryo's head height in the held shot, in clip-space X/W. */
    const float d[] = {model[9] - cam.pos[0], model[10] - cam.pos[1], model[11] + 135 - cam.pos[2]};
    float depth = 0, right = 0;
    for (int i = 0; i < 3; i++) depth += d[i] * view.forward[i], right += d[i] * view.right[i];
    const float x = view.sx * right / depth;
    assert(depth > 0 && x > .30f && x < .55f);  /* retail framing clears the title on the left */
}

static void intro_scene(int skip_at, int no_dialogue, int ray) {
    static MessagePage pages[] = {
        {.window = MSG_WINDOW_CAPTION, .name = "Beck"},
        {.window = MSG_WINDOW_CAPTION, .name = "Cryosphere"},
        {.window = MSG_WINDOW_CAPTION, .name = "Cryosphere"},
    };
    static const StageDialogue data = {.pages = pages, .page_count = 3, .message_count = 3, .messages = {
        {.id = 10, .first = 0, .count = 1, .kind = DIALOGUE_BOSS, .delay = 1, .boss = 1},
        {.id = 11, .first = 1, .count = 1, .kind = DIALOGUE_AFTER, .after = 10, .delay = 1.0625f, .boss = 1},
        {.id = 12, .first = 2, .count = 1, .kind = DIALOGUE_SCRIPTED},
    }};
    StageDialogueRun run;
    reset();
    bs02_init_stage(&boss, &beck.grid, &level, NULL);  /* no terrain near the arena: use its fallback floor */
    boss.ray_player = ray;
    bs05_start(&boss, NULL, NULL, &beck.grid);
    stage_dialogue_reset(&run, no_dialogue ? NULL : &data, NULL, NULL);
    if (ray) run.conditions |= DIALOGUE_RAY_PLAYER;
    stage_dialogue_boss(&run);

    int saw_sit = 0, saw_rise = 0, saw_fall = 0, landed = 0, saw_line = 0, saw_pose = 0, skipped = 0;
    int saw_card = 0, saw_return = 0;
    float line_end = -1;
    for (int n = 0; n < 1800 && boss.state == BS05_INTRO; n++) {
        if (!skipped && ((skip_at == 1 && run.current == 0) ||
                         (skip_at == 2 && run.ended_id == 10) ||
                         (skip_at == 3 && boss.d2.intro_step == BS02_INTRO_JUMP) ||
                         (skip_at == 4 && run.current == 1))) {
            assert(stage_dialogue_skip(&run, NULL, 1));
            skipped = 1;
        }
        if (run.ended_id == 11) line_end = boss.t;
        const float prev_x = boss.d2.intro_x, prev_y = boss.y, prev_z = boss.z;
        intro_frame(&run);
        assert(hp == BS02_HEALTH);
        if (bs05_showing_encounter(&boss)) {
            intro_card_framing();
            saw_card = 1;
        } else if (boss.intro_t >= bs05_card_white(&boss)) {
            assert(boss.y == BS02_SPAWN_Y && boss.d2.intro_x == 0 && boss.z == boss.arena[1]);
            saw_return = 1;
        }
        if (boss.d2.intro_step == BS02_INTRO_SIT && !ray) {
            expect_pose("Bs02_Sit", 1);
            assert(boss.intro_t < 0 && boss.y == 56503 && boss.z == -2746 && boss.d2.intro_x == 168);
            saw_sit = 1;
        } else if (boss.d2.intro_step == BS02_INTRO_JUMP) {
            assert(stage_dialogue_boss_busy(&run) && run.current < 0 && boss.intro_t < 0);
            assert(boss.y < 56503 && boss.d2.intro_x < 168);
            if (boss.vz > 0) {
                expect_pose("Bs02_SitEnd", 0);
                assert(boss.z > -2746);
                saw_rise = 1;
            } else {
                expect_pose("Bs02_JumpDown", 0);
                saw_fall = 1;
            }
        } else if (boss.d2.intro_step == BS02_INTRO_STAY) {
            expect_pose("Bs02_StaySpecial", 1);
            assert(saw_fall && boss.z == bs02_intro_land_z(&boss) && !boss.vy && !boss.vz && boss.intro_t < 0);
            assert(boss.y == BS02_INTRO_LAND_Y && boss.d2.intro_x == BS02_INTRO_LAND_X);
            assert(fabsf(boss.d2.intro_x - prev_x) < 4 && fabsf(boss.y - prev_y) < 4 && fabsf(boss.z - prev_z) < 26);
            landed = 1;
            if (run.current == 1 && !saw_line) {
                assert(boss.state_t >= 1.0f - DT && boss.state_t < 1.0625f + DT);
                saw_line = 1;
            }
        } else if (boss.state == BS05_INTRO && boss.d2.intro_step == BS02_INTRO_POSE) {
            expect_pose("Bs02_Appearance2", 0);
            if (!saw_pose) {
                assert(saw_line && line_end >= 0 && boss.t - line_end < 2 * DT && boss.intro_t <= DT);
                assert(boss.card_t == 0 && boss.card_frame == -2 && !stage_dialogue_busy(&run, 12));
            }
            saw_pose = 1;
        }
    }
    assert(boss.state == BS05_WAIT && boss.y == BS02_SPAWN_Y && boss.z == boss.arena[1]);
    assert(!boss.d2.intro_x && !boss.vy && !boss.vz);
    assert(saw_card == !ray && saw_return);
    if (!skip_at && !no_dialogue && !ray) assert(saw_sit && saw_rise && saw_fall && landed && saw_line && saw_pose);
    else assert(!saw_pose && skipped == !!skip_at && saw_line == (skip_at == 4) && landed == (skip_at == 4));
    assert(run.done[2] == (!no_dialogue && !ray));  /* MS0012 still opens on the card, except for Ray. */
    player_free(&beck);
}

static Shot buster_at_boss(int damage) {
    return (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1, .damage = damage,
                  .previous_y = boss.y - 100, .previous_z = boss.z + 60,
                  .pos = {0, boss.y, boss.z + 60}};
}

static void weaken_recovery(void) {
    reset();
    bs05_state(&boss, BS02_BREATH);
    boss.z = BS02_BREATH_HEIGHT;
    boss.facing = 1;
    boss.d2.sweep_started = 1;
    boss.d2.sweep_left = BS02_BREATH_TIME;
    boss.d2.breath_swing_time = 2;
    beck.shots[0] = buster_at_boss(239);  /* .5 -> 119, not 120 */
    step(DT);
    assert(!bs05_weak(&boss) && boss.weaken == 119);
    beck.shots[0] = buster_at_boss(1);    /* positive hits have a minimum of 1 after scaling */
    beck.shots[1] = buster_at_boss(99);
    step(.035f);
    assert(bs05_weak(&boss) && boss.weaken == 120 && hp == 360 && boss.weak_t == 0);
    assert(boss.state == BS02_BREATH && boss.state_t > .035f && events(EEV_FIRE) == 1);
    assert(!beck.shots[0].active && !beck.shots[1].active);
    expect_pose("Bs02_BreathSwingShot", 1);
    float tint[3];
    bs05_tint(&boss, 1, tint);
    assert(tint[0] < tint[2] && tint[1] < tint[2]);

    for (int i = 0; i < 179; i++) step(DT);
    assert(bs05_weak(&boss) && boss.weaken == 120);
    step(DT);
    assert(bs05_weak(&boss) && boss.weaken == 100 && hp == 360);
    beck.shots[0] = buster_at_boss(80);
    step(DT);
    assert(!beck.shots[0].active && boss.weaken == 100 && boss.weak_t > 3);
    for (int i = 0; i < 59; i++) step(DT);
    assert(bs05_weak(&boss) && boss.weaken == 80);
    for (int i = 0; i < 240; i++) step(DT);
    assert(!bs05_weak(&boss) && boss.weaken == 0 && hp == 360 && boss.invincible == 0);
    bs05_tint(&boss, 1, tint);
    assert(tint[0] == 1 && tint[1] == 1 && tint[2] == 1);
    beck.shots[0] = buster_at_boss(9);
    step(DT);
    assert(boss.weaken == 4);  /* no cooldown or stale weak flag on recovery */
    player_free(&beck);
}

static void weakened_attacks(void) {
    reset();
    bs05_state(&boss, BS05_WAIT);
    assert(bs02_damage(&boss, hp, 120));
    boss.set |= 2;
    boss.d2.volley_phase = 1;
    boss.d2.volley_order[0] = 2;  /* Stay, Bound, Stay */
    bs02_begin_action(&boss, &beck, hp);
    int shots = 0;
    for (int i = 0; i < 260 && boss.state != BS05_WAIT; i++) {
        step(DT);
        for (int j = 0; j < enemies.event_count; j++) if (enemies.events[j].type == EEV_FIRE) {
            assert(enemies.bullets[enemies.events[j].bullet].fx_kind ==
                   (shots == 0 ? BULLET_FX_BS02_BOUND : BULLET_FX_BS02_STAY));
            shots++;
        }
    }
    assert(shots == 2 && boss.state == BS05_WAIT && bs05_weak(&boss));
    boss.set |= 1;
    bs02_begin_action(&boss, &beck, hp);
    visible_beck(boss.y + 150, 0);
    beck.dashing = 1;
    beck.shots[0] = buster_at_boss(8);
    step(1.001f);
    assert(boss.state == BS02_HAMMER_HERALD && bs02_shielded(&boss) && boss.d2.hammer_damage == 0);
    assert(boss.absorb_level == -1 && hp == 360 && beck.shots[0].refracted);
    step(.200f);
    assert(boss.d2.hammer_damage == 6 && bs05_weak(&boss));
    expect_pose("Bs02_IceHammerHerald", 1);
    step(.700f);
    expect_pose("Bs02_IceHammerHeraldEnd", 0);
    step(.5f);
    assert(boss.state == BS02_HAMMER_JUMP);
    player_free(&beck);
}

static void absorb_hit_back(int stacked, int back) {
    reset();
    hp = 220;
    if (stacked) {
        bs02_create_ice(&boss, &beck);
        for (int i = 1; i < BS02_ICE_BLOCKS; i++) crates_break(&crates, boss.grid, boss.ice[i]);
        boss.z = BS02_ICE_HEIGHT;
        boss.set |= 2;
        bs02_begin_action(&boss, &beck, hp);
    } else {
        bs05_state(&boss, BS02_BREATH);
        boss.d2.sweep_started = 1;
        boss.d2.sweep_left = BS02_BREATH_TIME;
    }
    boss.facing = 1;
    assert(bs02_damage(&boss, hp, 200));
    bs02_heal(&boss, 3.25f);
    assert(bs05_weak(&boss) && boss.weaken == 100);
    const float at[] = {0, 1000, 50};
    const int slot = enemies_fire_bs02(&enemies, BULLET_FX_BS02_STAY, at, 0, 0, PLAYER_FREEZE_TIME, room);
    const int row = boss.d2.volley_no;
    visible_beck(boss.y + 150, boss.z);
    beck.swept_dash = 1;
    beck.vy = back ? 1000 : -1000;
    step(0);
    assert(boss.state == BS02_RESORPTION && hp == 120 && boss.absorb_level == 9 && boss.xel_life == 3);
    assert(boss.weaken == 0 && !bs05_weak(&boss) && boss.d2.heal_t == 0 && enemies.bullets[slot].active);
    assert(!boss.d2.sweep_started && boss.d2.cancel_fx && !boss.d2.hammer_damage && !(boss.set & 2));
    assert(boss.bat.fine_play == !stacked);
    if (stacked) assert(boss.d2.volley_no == row + 1);
    expect_pose(back ? "Bs02_DamageBack" : "Bs02_DamageFront", 0);
    assert(boss.vz == (stacked ? 0 : 750));
    const float y = boss.y, z = boss.z;
    beck.hidden = 1;
    for (int i = 0; i < 23; i++) step(DT);
    expect_pose(back ? "Bs02_DamageBack" : "Bs02_DamageFront", 0);
    step(.018f);
    expect_pose(back ? "Bs02_DamageBackReturn" : "Bs02_DamageFrontReturn", 0);
    if (stacked) assert(bs02_ice_alive(&boss, 0) && boss.y == y && boss.z == z && boss.vy == 0);
    else assert((boss.y - y) * (back ? 1 : -1) > 0 && fabsf(boss.vy) <= 1000);
    for (int i = 0; i < 15 && boss.state == BS02_RESORPTION; i++) step(DT);
    assert(boss.state == (stacked ? BS05_WAIT : BS02_FALL));
    for (int i = 0; i < 120 && boss.state != BS02_BREATH_HERALD; i++) step(DT);
    assert(boss.state == BS02_BREATH_HERALD && boss.ex_mode && hp == 120);
    player_free(&beck);
}

static void lethal_absorb(void) {
    reset();
    hp = 17;
    boss.facing = 1;
    bs05_state(&boss, BS02_HOVER_HERALD);
    beck.shots[0] = buster_at_boss(80);
    step(DT);
    assert(bs05_weak(&boss) && boss.weaken == 17 && hp == 17);
    visible_beck(boss.y - 150, boss.z);
    beck.dashing = 1;
    step(DT);
    assert(boss.state == BS05_DYING && hp == 0 && boss.absorb_level == 0);
    assert(boss.weaken == 0 && !bs05_weak(&boss) && !boss.xel_life && boss.vy == 0 && boss.vz == 0);
    expect_pose("Bs02_DamageFront", 0);
    step(BS05_DYING_TIME);
    assert(bs05_defeated(&boss));
    expect_pose("Bs02_CollapseStay", 1);
    player_free(&beck);
}

static void dash_choices(void) {
    reset();
    boss.z = 684;
    beck.y = 1600;
    bs02_begin_dash(&boss, &beck);
    step(.19f);
    assert(boss.state == BS02_DASH);
    boss.state_t = .949f;
    step(.002f);  /* .1 start, .1 minimum, then .75 short */
    assert(boss.state == BS02_FREEZING && boss.d2.dash_long);

    bs02_begin_dash(&boss, &beck);
    boss.state_t = 1.399f;
    beck.y = boss.y + 75;
    step(.002f);  /* .1 start, .1 minimum, then 1.2 long and .2 extra near Beck */
    assert(boss.state == BS02_DASH && boss.d2.dash_near == 1);
    step(.2f);
    assert(boss.state == BS02_FREEZING && !boss.d2.dash_long);

    boss.y = 1628;
    beck.y = 1700;
    bs02_begin_dash(&boss, &beck);
    step(.19f);
    assert(boss.state == BS02_DASH && boss.y == 1628);
    step(.02f);
    assert(boss.state == BS02_FREEZING && !boss.d2.dash_long);

    boss.y = 500;
    beck.y = 480;
    bs02_begin_dash(&boss, &beck);
    beck.y = boss.y + 300;
    step(.21f);
    assert(boss.state == BS02_DASH && boss.d2.move_dir == 1 && boss.vy > 0);

    bs05_state(&boss, BS02_HOVER);
    boss.d2.hover_near_time = .99f;
    boss.y = beck.y;
    boss.vy = 0;
    step(.02f);
    assert(boss.state == BS02_DASH && boss.z == 684);
    player_free(&beck);
}

static const FxInstance *only_attachment(EffectWorld *world, int handle, int system) {
    assert(system >= 0 && fx_active(world, handle));
    const FxInstance *in = &world->inst[handle & 255];
    assert(in->system == system);
    int active = 0;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) active += world->inst[i].alive && world->inst[i].active;
    assert(active == 1);  /* no second sweep beam, floor spray, or still-emitting jet */
    return in;
}

static void check_attachment(const Character *c, const char *socket, const FxInstance *in) {
    if (!c) {
        assert(in->origin[0] == boss.plane_x && in->origin[1] == boss.y && in->origin[2] == boss.z && in->rot[2] == -1);
        return;
    }
    float skin[128][12], model[12], at[3], time;
    const char *clip;
    int loop;
    assert(c->bone_count <= 128 && bs02_pose(&boss, &clip, &time, &loop, model));
    const AnimLayer layer = {character_clip(c, clip), time, loop};
    assert(layer.clip >= 0);
    character_pose(c, NULL, &layer, 1, NULL, 0, 0, skin);
    if (boss.facing < 0) character_mirror(c, skin);
    assert(character_socket(c, socket, (const float (*)[12])skin, model, at));
    for (int i = 0; i < 3; i++) assert(fabsf(in->origin[i] - at[i]) < .02f);
    assert(in->origin[2] < boss.z - 10 && in->rot[2] < -.8f);  /* local +X points under the body */
}

static void attachment_phases(const Character *c, EffectWorld *world, int shared_art) {
    const EffectLibrary *lib = world->lib;
    const int omen_system = effects_find(lib, "bs02_jet_omen");
    const int jet_system = effects_find(lib, shared_art ? "bs02_waterjet" : "bs02_arena_waterjet");
    const int stream_system = effects_find(lib, shared_art ? "bs02_freezing" : "bs02_arena_freezing");
    assert((effects_find(lib, "bs02_arena_waterjet") < 0) == shared_art);
    assert((effects_find(lib, "bs02_arena_freezing") < 0) == shared_art);
    for (int side = -1; side <= 1; side += 2) {
        reset();
        boss.d2.model = c;
        boss.z = 684;
        boss.facing = side;
        bs05_state(&boss, BS02_HOVER_HERALD);
        bs02_effects(&boss, world, NULL);
        assert(boss.d2.jet_omen_fx < 0 && boss.d2.jet_fx < 0);
        bs05_state(&boss, BS02_HOVER);
        boss.state_t = .2f;
        bs02_effects(&boss, world, NULL);
        const int omen = boss.d2.jet_omen_fx;
        const FxInstance *in = only_attachment(world, omen, omen_system);
        check_attachment(c, side > 0 ? "Fire_RIN" : "Fire_LIN", in);
        fx_update(world, .1f);
        assert(in->em[0].count > 0);
        bs05_state(&boss, BS02_RESORPTION);
        bs02_effects(&boss, world, NULL);
        assert(!fx_alive(world, omen));

        const int lift_and_sweep[] = {BS02_BREATH_UP, BS02_BREATH_OMEN, BS02_BREATH, BS02_BREATH_TURNING, BS02_DASH_UP};
        int lift = -1;
        for (unsigned i = 0; i < sizeof(lift_and_sweep) / sizeof(lift_and_sweep[0]); i++) {
            bs05_state(&boss, lift_and_sweep[i]);
            boss.state_t = .2f;
            if (boss.state == BS02_BREATH_TURNING) boss.facing = -side;
            bs02_effects(&boss, world, NULL);
            if (i == 0) lift = boss.d2.jet_omen_fx;
            assert(boss.d2.jet_omen_fx == lift);
            in = only_attachment(world, lift, omen_system);
        }
        check_attachment(c, side > 0 ? "Fire_LIN" : "Fire_RIN", in);
        fx_update(world, .1f);
        bs05_state(&boss, BS02_DASH);
        boss.facing = side;
        bs02_effects(&boss, world, NULL);
        const int jet = boss.d2.jet_fx;
        assert(!fx_active(world, lift));
        only_attachment(world, jet, jet_system);
        boss.state_t = .2f;
        bs02_effects(&boss, world, NULL);
        assert(boss.d2.jet_fx == jet);
        check_attachment(c, side > 0 ? "Fire_RIN" : "Fire_LIN", &world->inst[jet & 255]);
        fx_update(world, .1f);
        assert(world->inst[jet & 255].em[0].count > 0);

        bs05_state(&boss, BS02_FREEZING);
        boss.state_t = .049f;
        bs02_effects(&boss, world, NULL);
        assert(!fx_active(world, jet) && boss.d2.freezing_fx < 0);
        boss.state_t = BS02_STREAM_START;
        bs02_effects(&boss, world, NULL);
        const int stream = boss.d2.freezing_fx;
        in = only_attachment(world, stream, stream_system);
        check_attachment(c, side > 0 ? "Fire_LEX" : "Fire_REX", in);
        float spawn[3];
        memcpy(spawn, in->origin, sizeof(spawn));
        fx_update(world, .1f);
        assert(in->em[0].count > 0);
        boss.state_t = .649f;
        bs02_effects(&boss, world, NULL);
        assert(boss.d2.freezing_fx == stream && !memcmp(spawn, in->origin, sizeof(spawn)));
        boss.state_t = BS02_FREEZING_TIME;
        bs02_effects(&boss, world, NULL);
        assert(!fx_active(world, stream) && boss.d2.freezing_fx < 0);
        for (int i = 0; i < 180; i++) fx_update(world, DT);
        assert(!fx_alive(world, lift) && !fx_alive(world, jet) && !fx_alive(world, stream));

        boss.d2.model = NULL;
        bs05_state(&boss, BS02_DASH);
        bs02_effects(&boss, world, NULL);
        const int fallback = boss.d2.jet_fx;
        check_attachment(NULL, NULL, only_attachment(world, fallback, jet_system));
        visible_beck(1500, 0);
        player_freeze(&beck, PLAYER_FREEZE_TIME);
        step(DT);
        bs02_effects(&boss, world, NULL);
        assert(!fx_alive(world, fallback));

        bs05_state(&boss, BS02_DASH);
        bs02_effects(&boss, world, NULL);
        const int jet_at_reset = boss.d2.jet_fx;
        assert(fx_active(world, jet_at_reset));
        bs02_clear_attached_fx(&boss, world);
        assert(!fx_alive(world, jet_at_reset));
        player_free(&beck);
    }
}

static void weaken_effects(const Character *c, EffectWorld *world) {
    reset();
    boss.d2.model = c;
    bs05_state(&boss, BS02_HOVER);
    boss.z = 325;
    bs02_effects(&boss, world, NULL);
    const int jet = boss.d2.jet_omen_fx;
    assert(fx_active(world, jet));
    assert(bs02_damage(&boss, hp, 120));
    bs02_effects(&boss, world, NULL);
    const int weak = boss.weak_fx;
    assert(fx_active(world, weak) && boss.d2.jet_omen_fx == jet && fx_active(world, jet));
    expect_pose("Bs02_WaterHover", 1);
    assert(bs02_mirrored(&boss) && bs02_body(&boss) == (CHAR_BODY_NORMAL | CHAR_FORM(2)));
    visible_beck(boss.y + 150, boss.z);
    beck.dashing = 1;
    beck.vy = 1000;
    step(0);
    assert(boss.state == BS02_RESORPTION && boss.absorb_level == 0);
    bs02_effects(&boss, world, NULL);
    assert(!fx_alive(world, jet) && !fx_alive(world, weak) && boss.weak_fx < 0);
    expect_pose("Bs02_DamageFront", 0);
    for (int i = 0; i < 25; i++) step(DT);
    expect_pose("Bs02_DamageFrontReturn", 0);
    const float t = boss.state_t, vy = boss.vy, vz = boss.vz;
    visible_beck(boss.y - 150, boss.z);
    beck.vy = -1000;
    beck.shots[0] = buster_at_boss(240);
    step(0);
    assert(hp == 120 && boss.absorb_level == 0 && !bs05_weak(&boss));
    assert(boss.state_t == t && boss.vy == vy && boss.vz == vz);  /* no re-entry into the reaction */
    expect_pose("Bs02_DamageFrontReturn", 0);
    player_free(&beck);
}

static void attachment_fixture(void) {
    static EffectWorld world;
    FxSystem systems[] = {{.name = "bs02_jet_omen", .count = 1}, {.name = "bs02_waterjet", .count = 1},
                          {.name = "bs02_freezing", .count = 1}, {.name = "weak", .count = 1}};
    FxEmitter emitter = {.duration = .2f, .burst_count = 1, .burst_particles = {1}};
    const EffectLibrary lib = {.system_count = 4, .systems = systems, .emitter_count = 1, .emitters = &emitter};
    fx_world_init(&world, &lib);
    attachment_phases(NULL, &world, 1);
    weaken_effects(NULL, &world);
}

static void hammer_assets(const Character *c, EffectWorld *world) {
    const int shell = effects_find(world->lib, "bs02_hammer_shell");
    const int shards = effects_find(world->lib, "bs02_hammer_break");
    assert(shell >= 0 && shards >= 0 && effects_find(world->lib, "player_thaw") >= 0);
    reset();
    boss.d2.model = c;
    boss.set = 1;
    hp = BS02_HEALTH / 2;
    bs02_begin_action(&boss, &beck, hp);
    bs02_effects(&boss, world, NULL);
    const int omen = boss.d2.hammer_omen_fx;
    assert(fx_active(world, omen) && boss.d2.hammer_fx < 0);
    step(.101f);
    bs02_effects(&boss, world, NULL);
    const int handle = boss.d2.hammer_fx;
    assert(fx_active(world, handle));
    const FxInstance *in = &world->inst[handle & 255];
    assert(in->system == shell && in->scale == 1.5f);
    for (int frame = 0; frame < 180 && boss.state != BS02_HAMMER_LAND; frame++) {
        step(DT);
        fx_update(world, DT);
        bs02_effects(&boss, world, NULL);
        if (boss.d2.hammer_damage) {
            assert(boss.d2.hammer_fx == handle && fx_active(world, handle) && in->scale == 1.5f);
            assert(fabsf(in->rot[0] * in->rot[0] + in->rot[1] * in->rot[1] + in->rot[2] * in->rot[2] - 2.25f) < .02f);
        }
    }
    assert(boss.state == BS02_HAMMER_LAND && !fx_alive(world, handle) && !fx_active(world, omen));
    int breaks = 0;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        const FxInstance *effect = &world->inst[i];
        if (effect->alive && effect->system == shards) {
            assert(effect->scale == 1.5f);
            breaks++;
        }
    }
    assert(breaks == 1);
    player_free(&beck);
}

static void assets(const char *character_path, const char *effects_path, int legacy, int shared_art, int hammer) {
    static Character c;
    static EffectLibrary lib;
    static EffectWorld world;
    static EnemyFx f;
    char error[256];
    assert(character_load(&c, character_path, error, sizeof(error)) == 0);
    assert(effects_load(&lib, effects_path, error, sizeof(error)) == 0);
    fx_world_init(&world, &lib);
    attachment_phases(&c, &world, shared_art);
    if (hammer) hammer_assets(&c, &world);
    weaken_effects(&c, &world);
    assert(fabsf(character_clip_length(&c, character_clip(&c, "Bs02_DamageBack")) - .3f) < .001f);
    assert(fabsf(character_clip_length(&c, character_clip(&c, "Bs02_DamageBackReturn")) - .183333f) < .001f);
    const AudioBank bank = {0};
    enemy_fx_init(&f, &lib, &bank);
    const int shared = effects_find(&lib, "bs02_shell"), ice = effects_find(&lib, "spw02_shell");
    const int middle = effects_find(&lib, "bs02_middle_flight"), arena = effects_find(&lib, "bs02_arena_stay");
    assert(shared >= 0 && ice >= 0);
    assert(f.boss_bullet[BULLET_FX_BS02] == (middle >= 0 ? middle : arena >= 0 ? arena : shared));
    int cube = -1, round = -1;
    const FxSystem *s = &lib.systems[shared];
    for (unsigned j = 0; j < s->count; j++) {
        const int mesh = lib.emitters[s->first + j].mesh;
        if (mesh >= 0 && lib.meshes[mesh].index_count == 36) cube = mesh;
        if (mesh >= 0 && lib.meshes[mesh].index_count > 100) round = mesh;
    }
    assert(cube >= 0 && round >= 0);
    if (middle >= 0) {
        s = &lib.systems[middle];
        assert(s->count == 2);
        int meshes = 0;
        for (unsigned j = 0; j < s->count; j++) {
            const FxEmitter *e = &lib.emitters[s->first + j];
            if (e->mesh < 0) continue;
            assert(e->mesh == round && (e->flags & FXF_KILL_ON_DEACTIVATE));
            meshes++;
        }
        assert(meshes == 1);
        assert(f.sys_bs02_middle_ground == effects_find(&lib, "bs02_middle_grounding") && f.sys_bs02_middle_ground >= 0);
    }
    if (legacy) {
        assert(f.boss_bullet[BULLET_FX_BS02_STAY] == ice && f.boss_bullet[BULLET_FX_BS02_BOUND] == ice &&
               f.boss_bullet[BULLET_FX_BS02_BARRAGE] == ice && f.sys_bs02_ground == ice);
    } else {
        const char *names[] = {"bs02_arena_stay", "bs02_arena_bound", "bs02_arena_barrage", "bs02_arena_grounding"};
        const unsigned counts[] = {2, 2, 3, 3};
        const int system[] = {f.boss_bullet[BULLET_FX_BS02_STAY], f.boss_bullet[BULLET_FX_BS02_BOUND],
                              f.boss_bullet[BULLET_FX_BS02_BARRAGE], f.sys_bs02_ground};
        for (int k = 0; k < 4; k++) {
            assert(system[k] >= 0 && system[k] == effects_find(&lib, names[k]));
            s = &lib.systems[system[k]];
            assert(s->count == counts[k]);
            int meshes = 0;
            for (unsigned j = 0; j < s->count; j++) {
                const FxEmitter *e = &lib.emitters[s->first + j];
                if (e->mesh < 0) continue;
                meshes++;
                assert(e->mesh != cube && (e->mesh == round) == (k < 2));
                if (k == 0) assert(e->flags & FXF_KILL_ON_DEACTIVATE);
            }
            assert(meshes == (k == 3 ? 2 : 1));
        }
    }
    assert(f.sys_bs02_icehit >= 0 && f.sys_bs02_icehit == effects_find(&lib, "spw02_hit"));

    reset();
    boss.d2.model = &c;
    float pos[2][3], aim[2];
    for (int side = 0; side < 2; side++) {
        boss.facing = side ? 1 : -1;
        bs05_state(&boss, BS02_SHOT);
        bs02_nozzle(&boss, pos[side], aim);
        assert(pos[side][0] == boss.plane_x && (pos[side][1] - boss.y) * boss.facing > 100);
        boss.state = BS02_BREATH;
        boss.d2.breath_swing_time = 2.5f;
        float at[3];
        bs02_nozzle(&boss, at, aim);
        assert(aim[1] < -.8f && at[2] < boss.z);
        assert(fabsf(aim[0]) > .1f && aim[0] * boss.facing > 0);
        int aim_socket = 0;
        for (unsigned j = 0; j < c.socket_count; j++)
            aim_socket |= strcmp(c.sockets[j].name, side ? "Fire_LEX_Aim" : "Fire_REX_Aim") == 0;
        assert(aim_socket == !legacy);
    }
    assert(fabsf(pos[0][1] + pos[1][1] - 2 * boss.y) < .02f);

    const float at[] = {0, 400, 40};
    const int slot = enemies_fire_bs02(&enemies, BULLET_FX_BS02_STAY, at, 0, 0, PLAYER_FREEZE_TIME, room);
    enemy_fx_update(&f, &world, NULL, &enemies);
    assert(fx_alive(&world, f.bullets[slot]) && world.inst[f.bullets[slot] & 255].system == f.boss_bullet[BULLET_FX_BS02_STAY]);
    for (int i = 0; i < 70 && !enemies.bullets[slot].bs02_grounded; i++) {
        step(DT);
        enemy_fx_update(&f, &world, NULL, &enemies);
    }
    assert(fx_alive(&world, f.bullets[slot]) && world.inst[f.bullets[slot] & 255].system == f.sys_bs02_ground);
    beck.hidden = 0;
    beck.y = beck.previous_y = at[1];
    const int health = beck.health;
    step(DT);
    enemy_fx_update(&f, &world, NULL, &enemies);
    assert(!enemies.bullets[slot].active && beck.health == health - 2 && f.bullets[slot] < 0);
    int impacts = 0;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) impacts += world.inst[i].alive && world.inst[i].system == f.sys_bs02_icehit;
    assert(impacts == 1);
    player_free(&beck);
    effects_free(&lib);
    character_free(&c);
}

static void grounded_frame(EnemyFx *f, EffectWorld *world) {
    enemies_update(&enemies, &beck, &level, &beck.grid, DT);
    enemy_fx_update(f, world, NULL, &enemies);
    fx_update(world, DT);
}

static void grounded_effects(const char *path, int pre_fix) {
    static EffectLibrary lib;
    static EffectWorld world;
    static FxVertex vertices[32000];
    char error[256];
    assert(effects_load(&lib, path, error, sizeof(error)) == 0);
    for (int middle = 0; middle <= 1; middle++) {
        const char *name = middle ? "bs02_middle_grounding" : "bs02_arena_grounding";
        const int system = effects_find(&lib, name);
        assert(system >= 0);
        const FxSystem *s = &lib.systems[system];
        assert(s->count == 3);
        const FxEmitter *shards = &lib.emitters[s->first], *core = shards + 1, *smoke = shards + 2;
        assert(shards->mesh >= 0 && core->mesh == shards->mesh && smoke->mesh < 0);
        assert(shards->blend == FX_BLEND_ADDITIVE && core->blend == FX_BLEND_ADDITIVE);
        assert(core->material == (pre_fix ? FX_MAT_DEFAULT : FX_MAT_BS02_GROUND_ICE));
        assert(shards->material == core->material && !!(shards->flags & FXF_SPHERE_UPPER) == !pre_fix);
        assert(!(core->flags & FXF_SPHERE_UPPER) && !(smoke->flags & FXF_SPHERE_UPPER));
        if (!pre_fix) assert(lib.meshes[core->mesh].basis);

        for (int contact = 0; contact <= 1; contact++) {
            reset();
            EnemyFx f;
            const AudioBank bank = {0};
            fx_world_init(&world, &lib);
            enemy_fx_init(&f, &lib, &bank);
            const int kind = middle ? BULLET_FX_BS02 : BULLET_FX_BS02_STAY;
            const int slot = enemies_fire_bs02(&enemies, kind, (const float[]){0, 400, 40},
                                               0, -100, PLAYER_FREEZE_TIME, room);
            assert(slot >= 0);
            EnemyBullet *b = &enemies.bullets[slot];
            /* Start just above a flat floor; the cameo's perch and launch are tested separately. */
            b->ceiling = room[3];
            b->bs02_fall_delay = 0;
            enemy_fx_update(&f, &world, NULL, &enemies);
            const int flight = f.bullets[slot];
            assert(fx_alive(&world, flight));
            for (int i = 0; i < 15 && !b->bs02_grounded; i++) grounded_frame(&f, &world);
            assert(b->active && b->bs02_grounded && b->life == 3 && events(EEV_BS02_ARENA_GROUND) == 1);
            const int ground = f.bullets[slot];
            assert(fx_alive(&world, ground) && !fx_alive(&world, flight));
            const FxInstance *in = &world.inst[ground & 255];
            assert(in->system == system && in->origin[2] == b->pos[2] && in->origin[2] == 30);
            assert(in->em[0].count == 20 && in->em[1].count == 1);
            if (!pre_fix) for (unsigned j = 0; j < in->em[0].count; j++) {
                const FxParticle *p = &in->em[0].p[j];
                assert(p->vel[2] >= 0 && in->origin[2] + p->pos[2] > 0);
            }
            for (int i = 0; i < 168; i++) {
                grounded_frame(&f, &world);
                assert(b->active && !events(EEV_BS02_ARENA_GROUND) && f.bullets[slot] == ground);
            }
            assert(fx_alive(&world, ground) && fabsf(b->life - .2f) < .001f);
            const float eye[] = {850, 400, 150}, right[] = {0, 1, 0}, up[] = {0, 0, 1};
            FxDraw draws[8];
            unsigned nv;
            const unsigned count = fx_build(&world, eye, right, up, vertices, 32000, draws, 8, &nv);
            int ice_draws = 0;
            for (unsigned j = 0; j < count; j++) {
                const FxDraw *d = &draws[j];
                if (d->source_system != (unsigned)system + 1 || d->blend != FX_BLEND_ADDITIVE) continue;
                assert(d->count && d->material == (pre_fix ? FX_MAT_DEFAULT : FX_MAT_RAY_ICE));
                const FxVertex *v = &vertices[d->first];
                assert(v->color[3] > 0 && v->color2[3] == (pre_fix ? 0 : 255));
                ice_draws++;
            }
            assert(nv > 0 && ice_draws == 2);

            const int health = beck.health;
            if (contact) {
                visible_beck(b->pos[1], 0);
                grounded_frame(&f, &world);
                assert(events(EEV_BULLET_HIT) == 1 && beck.health == health - 2 && beck.frozen == PLAYER_FREEZE_TIME);
            } else {
                for (int i = 0; i < 14 && b->active; i++) grounded_frame(&f, &world);
                assert(events(EEV_BULLET_VANISH) == 1 && beck.health == health && !beck.frozen);
                assert(fx_build(&world, eye, right, up, vertices, 32000, draws, 8, &nv) == 0);
            }
            assert(!b->active && !fx_alive(&world, ground) && f.bullets[slot] < 0);
            player_free(&beck);
        }
    }
    effects_free(&lib);
}

static void barrage_draw_budget(const EffectWorld *w, int slot, uint32_t written, uint32_t vertices, uint32_t draws) {
    if (!strcmp(w->lib->systems[w->inst[slot].system].name, "bs02_arena_barrage"))
        assert(written && !vertices && !draws);
}

static void barrage_effects(const char *character_path, const char *effects_path) {
    static Character c;
    static EffectWorld w;
    static EnemyFx f;
    static FxVertex vertices[32768];
    FxDraw draws[256];
    const float eye[] = {-900, 864, 500}, right[] = {0, 1, 0}, up[] = {0, 0, 1};
    EffectLibrary lib;
    const AudioBank bank = {0};
    char error[256];
    assert(character_load(&c, character_path, error, sizeof(error)) == 0);
    assert(effects_load(&lib, effects_path, error, sizeof(error)) == 0);
    assert(lib.blob[4] == 5);
    const int barrage = effects_find(&lib, "bs02_arena_barrage");
    assert(barrage >= 0);
    enemy_fx_init(&f, &lib, &bank);
    fx_world_init(&w, &lib);
    w.build_observer = barrage_draw_budget;
    reset();
    boss.d2.model = &c;
    hp = 180;
    bs02_begin_action(&boss, &beck, hp);
    int fired = 0, peak = 0, emitting = 0;
    const unsigned full = fx_spawn_failures[2];
    for (int frame = 0; frame < 800 && boss.state != BS02_FREEZING; frame++) {
        step(DT);
        fired += events(EEV_FIRE);
        enemy_fx_update(&f, &w, NULL, &enemies);
        bs02_effects(&boss, &w, NULL);
        fx_update(&w, DT);
        int alive = 0, shells = 0;
        for (int i = 0; i < ENEMY_MAX_BULLETS; i++) {
            const EnemyBullet *b = &enemies.bullets[i];
            if (!b->active || b->fx_kind != BULLET_FX_BS02_BARRAGE) continue;
            const int h = f.bullets[i];
            assert(fx_active(&w, h) && w.inst[h & 255].system == barrage);
            shells++;
            if (b->life > .1f) continue;
            const FxEmitterState *em = w.inst[h & 255].em;
            assert(em[0].count && em[1].count && em[2].count);
            emitting++;
        }
        int live_fx = 0;
        for (int i = 0; i < FX_MAX_INSTANCES; i++) {
            const FxInstance *in = &w.inst[i];
            live_fx += in->alive;
            alive += in->alive && in->system == barrage;
        }
        assert(alive == shells);  /* No detached barrage tail after a shell is destroyed. */
        if (live_fx > peak) peak = live_fx;
        uint32_t nv;
        fx_build(&w, eye, right, up, vertices, 32768, draws, 256, &nv);
    }
    assert(boss.state == BS02_FREEZING && fired > 180 && emitting > 0 && fx_spawn_failures[2] == full);
    printf("Cryosphere barrage: %d shells, %d emitting shell-frames, peak %d/%d FX slots, no FX allocation or draw drops\n",
           fired, emitting, peak, FX_MAX_INSTANCES);
    player_free(&beck);
    character_free(&c);
    effects_free(&lib);
}

int main(int argc, char **argv) {
    if (argc == 4 && strcmp(argv[1], "--barrage-effects") == 0) {
        barrage_effects(argv[2], argv[3]);
    } else if (argc > 1 && strcmp(argv[1], "--grounded-effects") == 0) {
        assert(argc == 3 || (argc == 4 && strcmp(argv[3], "pre-fix") == 0));
        grounded_effects(argv[2], argc == 4);
        puts("Cryosphere grounded ice: both variants draw, freeze on contact, and expire");
    } else if (argc > 1) {
        assert((argc == 4 || argc == 5) && strcmp(argv[1], "--assets") == 0);
        const int legacy = argc == 5 && strcmp(argv[4], "legacy") == 0;
        const int shared_art = legacy || (argc == 5 && strcmp(argv[4], "pre-jet") == 0);
        const int hammer = argc == 5 && strcmp(argv[4], "hammer") == 0;
        assert(argc == 4 || shared_art || hammer);
        assets(argv[2], argv[3], legacy, shared_art, hammer);
    } else {
        for (int skip = 0; skip <= 4; skip++) intro_scene(skip, 0, 0);
        intro_scene(0, 1, 0);
        intro_scene(0, 0, 1);
        volleys(0);
        volleys(1);
        retry_volley();
        projectiles();
        sweep_column();
        dash_choices();
        freeze_recovery();
        freeze_interruption();
        hammer_lifecycle(0);
        hammer_lifecycle(1);
        hammer_shield();
        weaken_recovery();
        weakened_attacks();
        absorb_hit_back(0, 0);
        absorb_hit_back(0, 1);
        absorb_hit_back(1, 1);
        lethal_absorb();
        attachment_fixture();
    }
    puts("Cryosphere arena regressions passed");
    return 0;
}
