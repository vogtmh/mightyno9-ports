/* Dynatron on the real Power Plant arena: the move cycle, its bits (created, spread, flying, stopping or sticking),
   the charge and discharge with its blackout, the barrier move after the second absorb (shield, vertex breaks),
   thunderballs, four absorbs, and the kill-room return.
   boss_bs03_test <stages/egp dir> <bs03bit.bin> <bs03barrier.bin> [effects.bin] */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "arena_boss.h"

#define DT (1.0f / 60.0f)

static void world_order(void) {
    const int kinds[] = {SHOT_BUSTER, SHOT_FREEZE};
    for (int k = 0; k < 2; k++) for (int order = -1; order <= 1; order++) {
        BossBs05 boss = {.state = BS05_WAIT, .y = 800, .z = 100};
        float box[4];
        bs03_box(&boss, box);
        const float y = box[0], z = (box[1] + box[3]) * .5f;
        const float wall = y + 5 * order;
        const float segments[][4] = {{0, 0, 2000, 0}, {wall, 0, wall, 400}};
        const Level level = {.segments = segments, .segment_count = 2, .spawn_count = 1};
        Player player;
        player_init(&player, &level, NULL, 0);
        player.shots[0] = (Shot){.active = 1, .kind = kinds[k], .dir = 1, .life = 1,
            .pos = {0, y - 12, z}, .speed = 1500, .max_speed = 1500, .vel = {1500, 0}};
        player_update(&player, &level, NULL, NULL, DT);
        assert(!player.shots[0].active);
        bs03_shots(&boss, &player);
        assert(boss.weaken == (order <= 0 ? 0 : k ? 3 : 4));
        int impacts = 0;
        for (int i = 0; i < player.event_count; i++)
            if (player.events[i].type == PEV_SHOT_HIT && player.events[i].shot == 0) {
                impacts++;
                assert(fabsf(player.events[i].pos[1] - (order <= 0 ? wall : y)) < .01f);
            }
        assert(impacts == 1);
        player_free(&player);
    }
}

static void ray_recontacts(void) {
    BossBs05 boss = {.state = BS05_WAIT, .y = 800, .z = 100};
    float box[4];
    bs03_box(&boss, box);
    const float y = box[0], z = (box[1] + box[3]) * .5f;
    const float segments[][4] = {{0, 0, 2000, 0}, {y - 60, 0, y - 60, 400}};
    const Level level = {.segments = segments, .segment_count = 2, .spawn_count = 1};
    Player player;
    player_init(&player, &level, NULL, 0);
    player_set_character(&player, PLAYER_RAY);
    player.y = y - 100;
    player.z = z - 64;

    player.shots[0] = (Shot){.active = 1, .kind = SHOT_BIT, .ray = PLAYER_WEAPON_DYNA, .retarget = 1, .stuck = -1,
        .pos = {0, box[2] + 30, z}};
    bs03_shots(&boss, &player);
    bs03_shots(&boss, &player);
    assert(boss.weaken == 2);
    player.shots[0].pos[1] = player.y;
    player.shots[0].pos[2] = z + 420;
    player.shots[0].boss_part_hits = 0;
    bs03_shots(&boss, &player);
    assert(boss.weaken == 2);

    boss.weaken = 0;
    player.shots[0] = (Shot){.active = 1, .kind = SHOT_FREEZE, .ray = PLAYER_WEAPON_CRYO, .dir = 1, .life = 1,
        .pos = {0, y - 12, z}, .vel = {1500, 0}};
    player_update(&player, &level, NULL, NULL, DT);
    bs03_shots(&boss, &player);
    assert(boss.weaken == 4 && player.shots[0].dir == 1 && player.shots[0].bound_time > 0);
    player_update(&player, &level, NULL, NULL, DT);  /* BoundTimer: it turns back .01 s after the hit */
    assert(player.shots[0].dir == -1);
    for (int i = 0; i < 15 && boss.weaken == 4; i++) {
        player_update(&player, &level, NULL, NULL, DT);
        bs03_shots(&boss, &player);
    }
    assert(boss.weaken == 8);
    player_free(&player);
}

static void effects_transitions(const char *effects_path) {
    static BossBs05 boss;
    static Enemies enemies;
    static EffectWorld world;
    EffectLibrary library = {0};
    char error[256];
    if (effects_path) assert(effects_load(&library, effects_path, error, sizeof(error)) == 0);
    world.lib = &library;
    AudioCue cues[3] = {{.name = "bs03_charge"}, {.name = "bs03_voice_alert"}, {.name = "bs03_discharge"}};
    AudioBank bank = {.cue_count = 3, .cues = cues};
    AudioMixer mixer;
    audio_init(&mixer, &bank);
    mixer.cue_bank = &bank;
    Player player = {0};
    boss.state = BS03_CHARGE;
    boss.absorb_level = -1;
    boss.weak_fx = boss.xel_fx = -1;
    boss.d3.charge_fx2 = boss.d3.intro_fx = boss.d3.barrier_fx = -1;
    for (int index = 0; index < BS03_BITS; index++) boss.d3.beam_fx[index] = -1;
    bs03_effects(&boss, &world, &mixer, &enemies, &player);
    assert(mixer.head == 2 && boss.effects_state == BS03_CHARGE);
    const int charge = boss.d3.charge_fx2;
    for (int frame = 0; frame < 300; frame++) {
        fx_update(&world, DT);
        bs03_effects(&boss, &world, &mixer, &enemies, &player);
        if (effects_path) assert(fx_alive(&world, charge) && boss.d3.charge_fx2 == charge);
    }
    assert(mixer.head == 2);
    boss.effects_state = BS03_DISCHARGE;
    boss.state = BS03_DAMAGE;
    bs03_effects(&boss, &world, &mixer, &enemies, &player);
    assert(mixer.head == 3 && mixer.queue[2].index == AUDIO_BANK_CUE + 2);
    if (effects_path) assert(!fx_alive(&world, charge));
    boss.state = BS05_INTRO;
    boss.intro_t = -1.0f;
    boss.d3.x = 663.0f;
    boss.y = BS03_SPAWN_Y;
    boss.z = BS03_SPAWN_Z;
    bs03_effects(&boss, &world, NULL, &enemies, &player);
    if (effects_path) {
        assert(fx_alive(&world, boss.d3.intro_fx));
        const FxInstance *intro = &world.inst[boss.d3.intro_fx & 255];
        assert(intro->origin[0] == boss.plane_x + boss.d3.x && intro->origin[1] == boss.y && intro->origin[2] == boss.z);
    }
    audio_shutdown(&mixer);
    effects_free(&library);
}

static void defeat_scene(const BossBs05 *defeated, Player *player, Enemies *enemies, const Level *level) {
    static TutorialBoss scene;
    static EffectWorld world;
    FxSystem repair = {.name = "boss_repair"};
    const EffectLibrary library = {.systems = &repair, .system_count = 1};
    world.lib = &library;
    StageDialogueRun run = {0};

    for (int ray = 0; ray < 2; ray++) {
        BossBs05 boss = *defeated;
        boss.ray_player = ray;
        tutorial_boss_init(&scene, NULL, &library, NULL, NULL, NULL, NULL, NULL, player);
        arena_boss_finish(STAGE_POWER_PLANT, &scene, &boss, NULL, player, NULL, 0, NULL, NULL);
        assert(scene.step == BOSS_DEFEAT_OUT && scene.defeat_scene);
        boss_step(&scene, BOSS_FINISH_OUT);
        scene.step_t = BOSS_DEFEAT_FADE - 0.5f * DT;
        arena_boss_finish_update(STAGE_POWER_PLANT, &scene, &boss, enemies, &run);
        assert(!boss.bat.end_scene && boss.z == defeated->z);
        tutorial_boss_update(&scene, NULL, player, NULL, &player->grid, &world, 0, 0, DT);
        assert(scene.step == BOSS_DEFEAT);
        arena_boss_finish_update(STAGE_POWER_PLANT, &scene, &boss, enemies, &run);
        const float floor = collide_down(&player->grid, level, boss.y, 6200, 5500);
        assert(bs05_defeated(&boss) && boss.bat.end_scene && boss.d3.x == 0.0f && boss.facing == -1);
        assert(fabsf(boss.y - 88107.391f) < .01f && boss.z == 5935.0f);
        assert(boss.z + BS03_MESH_Z > floor && boss.z + BS03_MESH_Z < floor + 2.0f);

        const char *clip;
        float time, model[12];
        int loop;
        assert(bs03_pose(&boss, &clip, &time, &loop, model) && model[11] == 5825.0f);
        if (ray) {  /* Ray returns to the already collapsed boss. */
            assert(strcmp(clip, "Bs03_CollapseStay") == 0 && loop && scene.defeat_delay == 0.0f);
            continue;
        }
        assert(strcmp(clip, "Bs03_Stay") == 0 && time == 0.0f);
        for (int frame = 0; frame < 160 && scene.step == BOSS_DEFEAT; frame++) {
            arena_boss_finish_update(STAGE_POWER_PLANT, &scene, &boss, enemies, &run);
            assert(bs03_pose(&boss, &clip, &time, &loop, model) && model[11] == 5825.0f);
            if (frame == 33) assert(strcmp(clip, "Bs03_DamageBack") == 0 && !loop && fabsf(time - .05f) < .001f);
            if (frame == 90) assert(strcmp(clip, "Bs03_DamageBack") == 0 && !loop);
            if (frame == 102) assert(strcmp(clip, "Bs03_CollapseStart") == 0 && !loop && fabsf(time - .1f) < .001f);
            if (frame == 138) assert(strcmp(clip, "Bs03_CollapseStay") == 0 && loop && fabsf(time - .05f) < .001f);
            if (frame < 36) assert(!world.inst[0].alive);
            if (frame == 37) {
                assert(world.inst[0].alive && world.inst[0].origin[2] == scene.pos[2]);
                assert(!world.inst[1].alive);
            }
            if (frame <= 149) assert(scene.defeat_message == 0);
            tutorial_boss_update(&scene, NULL, player, NULL, &player->grid, &world, 0, 0, DT);
        }
        assert(scene.step == BOSS_CLEAR && !world.inst[1].alive);
    }
}

/* One attack of each spread type with Beck below it on the right, then walking to the left while it opens: where the
   bits stand and fly. */
static void spreads(const BossBs05 *arena, Player *p, Enemies *s, const Level *level) {
    const float middle = (arena->d3.wall_l + arena->d3.wall_r) * 0.5f;
    int health = BS03_HEALTH;
    for (int type = 0; type < 4; type++) for (int moved = 0; moved < 2; moved++) {
        BossBs05 b = *arena;
        Bs03Data *d = &b.d3;
        b.y = middle;
        b.z = d->floor + 400.0f;
        b.facing = 1;
        p->y = p->previous_y = middle + 500.0f;
        p->z = p->previous_z = d->floor;
        p->invincible = 1.0f;
        bs03_create_bits(&b, s, p);
        assert(bs03_following(&b) == 6);
        for (int f = 0; f < 70; f++) bs03_update_bits(&b, s, p, health, DT);
        for (int i = 0; i < 6; i++) {
            const Enemy *e = bs03_bit(&b, s, i);
            assert(d->bit_state[i] == BS03_BIT_FOLLOW);
            assert(fabsf(hypotf(e->y - b.y, e->z - b.z - BS03_BIT_RISE) - BS03_BIT_DIST) < 0.1f);
        }
        d->spread[0] = type;
        d->spread_len = d->spread_no = 1;
        d->move_type = 2;
        d->bit_t = 0.0f;
        for (int i = 0; i < 6; i++) d->bit_state[i] = BS03_BIT_GATHER;
        bs05_state(&b, BS03_SHOOT_HERALD);
        int launched = 0, order = 0;
        float first_y = 0.0f, first_z = 0.0f;
        for (int f = 0; f < 300 && launched < 6; f++) {
            if (moved && b.state_t > 0.9f) p->y = p->previous_y = middle - 500.0f;  /* still opening: 0.7 .. 1.3 s */
            int before[BS03_BITS];
            memcpy(before, d->bit_state, sizeof(before));
            bs03_update(&b, p, s, NULL, &health, DT);
            enemies_update(s, p, level, &p->grid, DT);
            p->invincible = 1.0f;
            for (int i = 0; i < 6; i++) {
                if (before[i] == BS03_BIT_FLY || d->bit_state[i] != BS03_BIT_FLY) continue;
                launched++;
                const Enemy *e = bs03_bit(&b, s, i);
                /* all towards where Beck is now: the fan opens 62.5 degrees either way, the line flies parallel */
                const float aim[2] = {p->y - b.y, p->z + 64 - b.z};
                const float along = (d->bit_v[i][0] * aim[0] + d->bit_v[i][1] * aim[1]) / hypotf(aim[0], aim[1]);
                assert(along > (type == 0 ? 0.46f : type == 2 ? 0.999f : 0.6f));
                assert(d->bit_speed[i] <= BS03_BIT_ACCEL * DT * 1.01f);
                /* the disc's +Z axis points where it flies */
                float m[12];
                enemy_model(s, e, m);
                assert(fabsf(m[7] - d->bit_v[i][0]) < 0.01f && fabsf(m[8] - d->bit_v[i][1]) < 0.01f);
                if (type == 1) {  /* focus: through the point half way */
                    const float half[2] = {b.y + (p->y - b.y) * 0.5f - e->y, b.z + (p->z + 64 - b.z) * 0.5f - e->z};
                    const float off = half[0] * d->bit_v[i][1] - half[1] * d->bit_v[i][0];
                    assert(fabsf(off) < 2.0f);
                }
                if (type == 3) {  /* gatling: one by one from the same place in front of the boss, at Beck */
                    assert(d->bit_place[i] == order++);
                    if (order == 1) first_y = e->y, first_z = e->z;
                    assert(fabsf(e->y - first_y) < 2.0f && fabsf(e->z - first_z) < 2.0f);
                    assert(fabsf(e->y - b.y - BS03_BIT_DIST * (float)b.facing) < 2.0f);
                }
            }
        }
        assert(launched == 6);
        bs03_clear_bits(&b, s);
        d->break_count = 0;
    }
    p->invincible = 0.0f;
}

/* Bits take hits only once they have stopped. */
static void bit_shield(const BossBs05 *arena, Player *p, Enemies *s, const Level *level) {
    BossBs05 b = *arena;
    b.y = (b.d3.wall_l + b.d3.wall_r) * 0.5f;
    b.z = b.d3.floor + 400.0f;
    p->y = p->previous_y = b.y - 600.0f;
    p->z = p->previous_z = b.d3.floor;
    bs03_create_bits(&b, s, p);
    for (int f = 0; f < 70; f++) bs03_update_bits(&b, s, p, BS03_HEALTH, DT);
    for (int stopped = 0; stopped < 2; stopped++) {
        if (stopped) b.d3.bit_state[0] = BS03_BIT_STOP, bs03_update_bits(&b, s, p, BS03_HEALTH, 0.0f);
        const Enemy *e = bs03_bit(&b, s, 0);
        const int before = e->health;
        memset(p->shots, 0, sizeof(p->shots));
        p->shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .previous_y = e->y - 60, .previous_z = e->z,
                             .pos = {0, e->y, e->z}};
        enemies_update(s, p, level, &p->grid, 0);
        assert(!p->shots[0].active && (e->health < before) == stopped);
    }
    bs03_clear_bits(&b, s);
}

int main(int argc, char **argv) {
    assert(argc >= 4);
    world_order();
    ray_recontacts();
    effects_transitions(argc > 4 ? argv[4] : NULL);
    char path[1024], error[256];
    static Level level;
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    static Character bit, barrier_bit;
    assert(character_load(&bit, argv[2], error, sizeof(error)) == 0);
    assert(character_load(&barrier_bit, argv[3], error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_BS03BIT] = &bit, [ENEMY_BS03BARRIER] = &barrier_bit};
    static Enemies s;
    enemies_init_stage(&s, &level, models, NULL, 0);
    Player player;
    player_init(&player, &level, NULL, 0);
    player.unlimited_life = 1;

    static BossBs05 boss;
    bs03_init_stage(&boss, &player.grid, &level, NULL);
    const Bs03Data *d = &boss.d3;
    printf("arena y %.0f..%.0f, floor %.0f, flight ceiling %.0f (room %.0f)\n", d->wall_l, d->wall_r, d->floor, d->ceil,
           d->roof);
    assert(d->wall_l > BS03_DOOR_Y && d->wall_r > d->wall_l + 1000.0f && d->wall_r < BS03_SPAWN_Y + 2500.0f);
    assert(fabsf(d->floor - 5824.0f) < 8.0f && d->roof > d->floor + 500.0f);
    assert(fabsf(d->ceil - (d->floor + (d->roof - d->floor) * BS03_HEIGHT_SCALE)) < 0.5f);
    assert(d->ceil == d->roof);
    {
        BossBs05 flight = boss;
        flight.d3.move_type = 2;
        flight.d3.accel = 1.0f;
        flight.d3.dir[1] = -1.0f;
        flight.d3.angle = -90.0f;
        flight.d3.update_dir = 1;
        for (int right = 0; right < 2; right++) {
            flight.y = right ? d->wall_r - 150.0f : d->wall_l + 150.0f;
            flight.z = d->floor + 200.0f;
            flight.d3.clockwise = !right;
            flight.d3.angle = -90.0f;
            flight.d3.added_angle = 0.0f;
            flight.d3.update_dir = 1;
            for (int frame = 0; frame < 8; frame++) bs03_move_step(&flight, DT);
            assert(right ? flight.d3.dir[0] < -0.99f : flight.d3.dir[0] > 0.99f);
        }
    }
    spreads(&boss, &player, &s, &level);
    bit_shield(&boss, &player, &s, &level);
    /* The trigger starts the fight before the door; after Delay_6 the walk takes Beck past it to Note_1, where the
       arena's left wall closes behind him. */
    Player at_door = {0};
    at_door.y = BS03_TRIGGER_Y - BS03_TRIGGER_R - 10.0f;
    at_door.z = d->floor;
    assert(!bs03_can_enter(&at_door));
    at_door.y = BS03_TRIGGER_Y - BS03_TRIGGER_R + 1.0f;
    assert(bs03_can_enter(&at_door) && at_door.y + 34.0f < boss.arena[0] - 64.0f);
    assert(boss.walk_in && BS03_NOTE_Y - 34.0f > boss.arena[0]);
    bs05_start(&boss, NULL, NULL, NULL);
    assert(boss.state == BS05_INTRO && bs03_scene(&boss));
    assert(!bs03_walking(&boss, &at_door));
    boss.state_t = BS03_WALK_DELAY;
    assert(bs03_walking(&boss, &at_door));
    at_door.y = BS03_NOTE_Y;
    assert(!bs03_walking(&boss, &at_door));
    {
        const char *clip;
        float time, model[12];
        int loop;
        boss.intro_t = -1.0f;
        assert(bs03_pose(&boss, &clip, &time, &loop, model));
        assert(strcmp(clip, "Bs03_DemoStay") == 0 && loop && time == 0.0f);
    }
    player.y = player.previous_y = (d->wall_l + d->wall_r) * 0.5f - 300.0f;
    player.z = player.previous_z = d->floor;
    int health = BS03_HEALTH;
    /* The intro: from behind onto the plane, then its start point. */
    for (float t = 0.0f; t < bs05_card_end(&boss) + 0.1f; t += DT) bs03_update(&boss, &player, &s, NULL, &health, DT);
    assert(boss.state == BS03_STAY && boss.d3.x == 0.0f);

    int seen[16] = {0}, created = 0, flying = 0, stopped = 0, stuck = 0, dark = 0, moves[3] = {0}, spreads[4] = {0};
    int last_state = -1;
    float lowest = 1e9f, highest = -1e9f;
    for (float t = 0.0f; t < 90.0f; t += DT) {
        const int before = bs03_bits_alive(&boss, &s, -1);
        bs03_update(&boss, &player, &s, NULL, &health, DT);
        enemies_update(&s, &player, &level, &player.grid, DT);
        player.invincible = 0.0f;
        assert(isfinite(boss.y) && isfinite(boss.z));
        assert(boss.y >= d->wall_l && boss.y <= d->wall_r && boss.z >= d->floor && boss.z <= d->ceil);
        if (boss.state >= BS03_STAY && boss.state < BS03_STAY + 16) seen[boss.state - BS03_STAY] = 1;
        if (boss.state != last_state && boss.state == BS03_MOVE_READY) moves[d->move_type]++;
        if (boss.state == BS03_MOVE) {
            lowest = fminf(lowest, boss.z - BS03_HALF);
            highest = fmaxf(highest, boss.z - BS03_HALF);
        }
        if (boss.state != last_state && boss.state == BS03_SHOOT) {
            for (int i = 0; i < BS03_BITS; i++)
                if (d->bit_state[i] != BS03_BIT_NONE) {
                    spreads[d->bit_type[i]]++;
                    break;
                }
        }
        last_state = boss.state;
        created += bs03_bits_alive(&boss, &s, -1) > before && before == 0;
        flying |= bs03_bits_alive(&boss, &s, BS03_BIT_FLY) > 0;
        stopped |= bs03_bits_alive(&boss, &s, BS03_BIT_STOP) > 0;
        stuck = stuck > bs03_bits_alive(&boss, &s, BS03_BIT_STICK) ? stuck : bs03_bits_alive(&boss, &s, BS03_BIT_STICK);
        dark |= d->dark;
        for (int i = 0; i < BS03_BITS; i++) {
            const Enemy *e = bs03_bit(&boss, &s, i);
            if (e) assert(isfinite(e->y) && isfinite(e->z));
        }
    }
    printf("states:");
    for (int i = 0; i <= BS03_DAMAGE - BS03_STAY; i++) printf(" %d", seen[i]);
    printf("\nmoves wave %d mobius %d around %d; bit sets %d, spreads %d %d %d %d, flying %d stopped %d stuck %d, "
           "blackout %d, Beck hp %d\n", moves[0], moves[1], moves[2], created, spreads[0], spreads[1], spreads[2],
           spreads[3], flying, stopped, stuck, dark, player.health);
    assert(seen[BS03_MOVE_TARGET - BS03_STAY] && seen[BS03_MOVE - BS03_STAY] && seen[BS03_SHOOT_HERALD - BS03_STAY]);
    assert(seen[BS03_SHOOT - BS03_STAY] && seen[BS03_CHARGE - BS03_STAY] && seen[BS03_DISCHARGE - BS03_STAY]);
    assert(seen[BS03_DISCHARGE_END - BS03_STAY]);
    assert(moves[0] && moves[2] && created >= 2 && flying && (stopped || stuck) && stuck <= BS03_STICK_MAX && dark);
    assert(health == BS03_HEALTH);
    printf("body bottom while moving: %.0f..%.0f above the floor\n", lowest - d->floor, highest - d->floor);
    assert(highest - d->floor > 400.0f && highest < d->roof && lowest - d->floor < 90.0f);

    {
        bs03_create_bits(&boss, &s, &player);
        boss.d3.bit_state[0] = BS03_BIT_STICK;
        boss.d3.gacha = 0;
        player.gacha = 1;
        for (int press = 0; press < BS03_GACHA - 1; press++) bs03_update_bits(&boss, &s, &player, health, DT);
        assert(boss.d3.bit_state[0] == BS03_BIT_STICK && boss.d3.gacha == BS03_GACHA - 1);
        bs03_update_bits(&boss, &s, &player, health, DT);
        assert(boss.d3.bit_state[0] == BS03_BIT_NONE && boss.d3.gacha == 0);
        player.gacha = 0;
        bs03_clear_bits(&boss, &s);
    }

    {
        bs03_create_bits(&boss, &s, &player);
        boss.d3.bit_state[0] = BS03_BIT_STOP;
        boss.y = (d->wall_l + d->wall_r) * 0.5f;
        boss.z = d->ceil - 60.0f;
        const float initial_z = boss.z;
        bs05_state(&boss, BS03_DISCHARGE);
        for (int frame = 0; frame < 72; frame++) bs03_update(&boss, &player, &s, NULL, &health, DT);
        assert(boss.state == BS03_DISCHARGE && boss.z == initial_z);
        for (int frame = 0; frame < 37; frame++) bs03_update(&boss, &player, &s, NULL, &health, DT);
        assert(boss.state == BS03_DISCHARGE_END && boss.z < initial_z && boss.z > d->floor + 180.0f);
        bs03_clear_bits(&boss, &s);
    }

    /* NotifyThunder: an opened, stopped bit bursts into two thunderballs crawling the room's walls both ways. */
    {
        bs03_create_bits(&boss, &s, &player);
        Enemy *e = bs03_bit(&boss, &s, 0);
        assert(e);
        e->y = (d->wall_l + d->wall_r) * 0.5f;
        e->z = d->floor + BS03_THUNDER_SIZE;
        boss.d3.bit_state[0] = BS03_BIT_STOP;
        boss.d3.bit_opened[0] = 1;
        boss.d3.bit_normal[0][0] = 0.0f, boss.d3.bit_normal[0][1] = 1.0f;
        bs03_thunder_burst(&boss, &s);
        int balls = 0;
        for (int i = 0; i < BS03_THUNDER_MAX; i++) balls += d->thunder_on[i];
        assert(balls == 2 && d->thunder_cw[0] != d->thunder_cw[1] && d->thunder_dir[0] != d->thunder_dir[1]);
        int turned = 0;
        for (float t = 0.0f; t < 3.4f; t += DT) {
            const int dir = d->thunder_dir[0];
            bs03_thunder_update(&boss, &player, DT);
            turned += d->thunder_on[0] && d->thunder_dir[0] != dir;
            for (int i = 0; i < 2; i++)
                assert(d->thunder[i][0] >= d->wall_l && d->thunder[i][0] <= d->wall_r &&
                       d->thunder[i][1] >= d->floor && d->thunder[i][1] <= d->roof);
        }
        assert(turned >= 1 && !d->thunder_on[0] && !d->thunder_on[1]);
        bs03_clear_bits(&boss, &s);
        boss.d3.break_count = 0;
    }

    /* Weakened it keeps flying; HealWeakenDamage takes 16 a second after 3 s, and then it is not weakened any more. */
    {
        BossBs05 b = boss;
        b.weaken = BS03_WEAKEN + 20.0f;
        bs05_state(&b, BS03_MOVE);
        b.d3.move_type = 0, b.d3.move_t = 0.0f, b.d3.round = 0, b.d3.end_break = 0, b.d3.attack_t = 1e9f;
        b.d3.accel_state = 0;
        const float from = b.y;
        float travel = 0.0f, t = 0.0f;
        player.y = d->wall_l + 60.0f;
        for (; t < 12.0f && (t == 0.0f || b.d3.weak); t += DT) {
            bs03_update(&b, &player, &s, NULL, &health, DT);
            player.invincible = 1.0f;
            travel = fmaxf(travel, fabsf(b.y - from));
            assert(b.weaken <= BS03_WEAKEN && bs05_weak(&b) == (b.d3.weak != 0));
        }
        assert(fabsf(t - 7.0f) < 0.1f && b.weaken == 0.0f && travel > 300.0f && health == BS03_HEALTH);
        bs03_clear_bits(&b, &s);
        player.invincible = 0.0f;
    }

    /* Buster hits fill the weakening to 80; a dash absorbs it and knocks the boss back; four rounds. */
    for (int round = 0; round < 4; round++) {
        boss.weaken = BS03_WEAKEN;
        boss.invincible = 0.0f;
        bs03_update(&boss, &player, &s, NULL, &health, DT);
        assert(d->weak && boss.state != BS05_WEAK);
        for (float t = 0.0f; t < 1.0f; t += DT) bs03_update(&boss, &player, &s, NULL, &health, DT);
        assert(d->weak && boss.state != BS05_WEAK);
        player.y = boss.y - 60.0f;
        player.z = boss.z - 64.0f;
        boss.d3.extent_t = 0.0f;
        player.dashing = 1;
        assert(bs03_update(&boss, &player, &s, NULL, &health, DT) == 1);
        player.dashing = 0;
        assert(health == BS03_HEALTH - BS03_WEAKEN * (round + 1));
        assert(!bs03_following(&boss) && !d->weak && d->extent_t > 1.0f);
        if (round < 3) {
            assert(boss.state == BS03_DAMAGE);
            player.y = d->wall_l + 60.0f;
            player.z = d->floor;
            for (float t = 0.0f; t < 1.5f; t += DT) bs03_update(&boss, &player, &s, NULL, &health, DT);
            assert(boss.state != BS03_DAMAGE && !d->weak);
        }
        if (round == 1) {
            /* 65% Health or less: StateBarrierMoveReady (ExModeFlag, shielded), the round of the room, the bits
               spreading out round the barrier. */
            assert(boss.state == BS03_BARRIER_READY && boss.ex_mode && d->shielded);
            boss.weaken = BS03_WEAKEN;
            float deepest = 0.0f;
            for (float t = 0.0f; t < 12.0f && boss.state != BS03_STAY; t += DT) {
                bs03_update(&boss, &player, &s, NULL, &health, DT);
                enemies_update(&s, &player, &level, &player.grid, DT);
                player.invincible = 0.0f;
                assert(!d->weak && isfinite(d->x));
                assert(boss.y >= d->wall_l && boss.y <= d->wall_r);
                deepest = fminf(deepest, d->x);
            }
            assert(boss.state == BS03_STAY && deepest < -1000.0f && fabsf(d->x) < 1.0f);
            int alive = 0;
            for (int i = 0; i < BS03_BARRIER_BITS; i++) {
                const Enemy *e = bs03_barrier_bit(&boss, &s, i);
                if (e) alive++, assert(e->phase >= 1 && fabsf(hypotf(e->y - boss.y, e->z - boss.z - BS03_BARRIER_Z) -
                                                               BS03_BARRIER_DIST) < 2.0f);
            }
            printf("barrier: depth %.0f, %d bits, shape %d, speed break %.1f s\n", deepest, alive, d->shape,
                   d->speed_break);
            assert(alive == BS03_BARRIER_BITS && d->barrier == 3 && d->shape == 3 && d->speed_break > 4.0f);
            /* Each bit gone takes a vertex off; the fourth breaks it (fine play inside the speed break). */
            for (int k = 0; k < 4; k++) {
                assert(d->barrier);
                enemy_remove(&s, d->barrier_bit[k]);
                bs03_update(&boss, &player, &s, NULL, &health, DT);
            }
            assert(!d->barrier && !d->shielded && d->barrier_break && (d->sound_state & BS03_SOUND_VOICE_BREAK));
            for (int i = 0; i < BS03_BARRIER_BITS; i++) assert(!bs03_barrier_bit(&boss, &s, i));
        }
    }
    assert(boss.state == BS05_DYING);
    for (float t = 0.0f; t < 3.0f; t += DT) bs03_update(&boss, &player, &s, NULL, &health, DT);
    assert(bs05_defeated(&boss) && !d->dark);
    defeat_scene(&boss, &player, &s, &level);

    player_free(&player);
    character_free(&bit);
    character_free(&barrier_bit);
    level_free(&level);
    printf("boss bs03 ok\n");
    return 0;
}
