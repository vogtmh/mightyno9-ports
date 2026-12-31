#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "stage_package.h"
#include "mine_machines.h"
#include "crate_fx.h"
#include "mine_battalion.h"
#include "enemy_fx.h"
#include "arena_boss.h"

static void pipes(Level *level, const Character *beck, float dt) {
    static const float positions[] = {23428.1f, 24370.54f, 25277.8f};
    for (unsigned i = 0; i < sizeof(positions) / sizeof(*positions); i++) {
        Player player;
        player_init(&player, level, beck, 0);
        player.y = player.previous_y = positions[i];
        player.z = player.previous_z = 8500;
        for (int frame = 0; frame < (int)(2 / dt); frame++)
            player_update(&player, level, beck, &(PlayerInput){0}, dt);
        fprintf(stderr, "Mine pipe %.0f Hz at %.1f: feet %.1f, grounded %d\n",
                1 / dt, positions[i], player.z, player.grounded);
        assert(player.grounded && fabsf(player.z - 8128) < 1);
        const int direction = i == 2 ? -1 : 1;
        for (int frame = 0; frame < (int)(1 / dt); frame++) {
            const PlayerInput input = {.move = direction, .jump_pressed = frame == 0, .jump_held = 1};
            player_update(&player, level, beck, &input, dt);
            assert(player.z >= 8127);
        }
        if (direction * (player.y - positions[i]) <= 200)
            fprintf(stderr, "Mine pipe jump at %.1f: feet %.1f %.1f\n", positions[i], player.y, player.z);
        assert(direction * (player.y - positions[i]) > 200);
        player_free(&player);
    }
}

static void ledges(Level *level, const Character *beck, float dt) {
    for (int report = 0; report < 2; report++) {
        Player player;
        player_init(&player, level, beck, 0);
        player.y = player.previous_y = report ? 31050 : 31900;
        player.z = player.previous_z = 1472;
        player.grounded = 1;
        player.facing = report ? -1 : 1;
        int phantom = 0;
        for (int frame = 0; frame < (int)(2 / dt); frame++) {
            const PlayerInput input = {.move = report ? -1 : 1, .jump_pressed = !report && frame == 0,
                                       .jump_held = !report, .dash_pressed = report && frame == 0,
                                       .dash_held = report};
            player_update(&player, level, beck, &input, dt);
            if (player.hang == HANG_HOLD &&
                fabsf(player.ledge_z - (report ? 1536 : 1865.85f)) < 8) phantom = 1;
        }
        fprintf(stderr, "Mine ledge #%d %.0f Hz: phantom %d, feet %.1f %.1f\n",
                report + 9, 1 / dt, phantom, player.y, player.z);
        assert(!phantom);
        player_free(&player);
    }
}

static void crushing(Level *level, const Character *beck, const char *directory, float dt) {
    char path[512];
    OilPlatform platforms;
    snprintf(path, sizeof(path), "%s/footholds.bin", directory);
    assert(oil_platform_load(&platforms, level, path));
    for (int unlimited = 0; unlimited < 2; unlimited++) {
        oil_platform_reset(&platforms, level);
        OilFoothold *platform = NULL;
        const int mover = level_mover_find(level, "MN9Gm01Pawn_14");
        for (unsigned i = 0; i < platforms.foothold_count; i++)
            if (platforms.footholds[i].mover == mover) platform = &platforms.footholds[i];
        assert(platform);
        platform->time = platform->length;
        platform->reverse = 1;
        oil_platform_place(&platforms, level);
        Player player;
        player_init(&player, level, beck, 0);
        player.y = player.previous_y = 15013.66f;
        player.z = player.previous_z = 12104 + level->mover_state[mover].offset[2];
        player.grounded = 1;
        player.unlimited_life = unlimited;
        assert(highway_support_mover(&player, level) == mover);
        for (int frame = 0; frame < (int)(3 / dt) && player.dead_time == 0; frame++) {
            oil_platform_update(&platforms, level, &player, dt);
            if (player.dead_time == 0) player_update(&player, level, beck, &(PlayerInput){0}, dt);
        }
        fprintf(stderr, "Mine crush %.0f Hz, unlimited %d: dead %.2f, feet %.2f %.2f\n",
                1 / dt, unlimited, player.dead_time, player.y, player.z);
        assert(player.dead_time == PLAYER_DEATH_TIME && player.health == 0 && player_has_event(&player, PEV_DEATH));
        player_update(&player, level, beck, &(PlayerInput){0}, PLAYER_DEATH_TIME);
        assert(player_has_event(&player, PEV_RESPAWN) && !player_has_event(&player, PEV_WARP));
        player_free(&player);
    }
    oil_platform_reset(&platforms, level);
}

static void drills(float dt) {
    MineMachines machines;
    mine_machines_init(&machines);
    machines.player_y = 6110;
    const char *clip;
    float time, model[12];
    int loop;
    assert(mine_machine_pose(&machines, MINE_GM23, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Gm23_Rotation") && time == 0 && !loop);
    assert(model[9] == 0 && model[10] == 6400 && model[11] == 15476);
    assert(!mine_machines_near(&machines, &(Player){.y = 6400, .z = 15476}));
    machines.help = machines.patrols_on = 1;
    Player player = {.y = 1000, .z = 16640, .demo = 1};
    for (int frame = 0; frame < (int)(1 / dt); frame++)
        mine_machines_update(&machines, &player, NULL, NULL, NULL, dt);
    assert(!mine_patrol_present(&machines, MINE_PATROL_GONE));
    for (int i = 3; i <= 5; i++) {
        int facing, moving;
        const float y = mine_patrol_y(&machines, i, &facing, &moving);
        assert(mine_patrol_present(&machines, i) && moving && fabsf(y - mine_patrol_info[i].y) > 100);
    }
}

static void ladder_quake(Level *level, const Character *beck, float dt) {
    MineMachines m;
    mine_machines_init(&m);
    Player p;
    player_init(&p, level, beck, 0);
    p.y = 21410;
    p.z = 10567;
    mine_approach_update(&m, &p, dt);
    assert(m.approach == MINE_QUAKE_ARMED && m.approach_weight == 0);
    p.y = 21900;
    p.z = 10048;
    mine_approach_update(&m, &p, dt);
    Camera cam = {0};
    mine_machines_camera(&m, &cam);
    assert(m.rumble == RUMBLE_LIGHT && cam.roll != 0 && cam.pos[1] == 0);

    /* The upper drill hits the riprap while Beck is still near the ladder. */
    Crates crates = {.count = 1, .placed = 1, .kind_count = 1};
    crates.kinds[0] = (CrateKind){.flags = CRATE_ROCK | CRATE_FIXED, .half_width = 100, .bottom = -96, .top = 96};
    crates.c[0] = (Crate){.alive = 1, .grounded = 1, .health = 1, .y = 23264, .z = 9376};
    p.y = 22560;
    p.z = 9550;
    p.demo = 1;
    int breaks = 0, impacts = 0;
    float peak_position = 0, peak_roll = 0;
    for (int frame = 0; frame < (int)(4 / dt); frame++) {
        crates.event_count = 0;
        mine_machines_update(&m, &p, &crates, &p.grid, NULL, dt);
        mine_approach_update(&m, &p, dt);
        crates_step(&crates, &p, level, dt);
        cam = (Camera){0};
        mine_machines_camera(&m, &cam);
        peak_position = fmaxf(peak_position, fmaxf(fabsf(cam.pos[1]), fabsf(cam.pos[2])));
        peak_roll = fmaxf(peak_roll, fabsf(cam.roll));
        impacts += m.rumble == RUMBLE_THUD;
        for (int i = 0; i < crates.event_count; i++)
            breaks += crates.events[i].type == CEV_BREAK && crates.events[i].pos[2] == 9376;
    }
    assert(m.patrols_on && m.approach == MINE_QUAKE_DONE && m.approach_weight == 0);
    assert(!crates.c[0].alive && breaks == 1 && impacts == 1);
    assert(peak_position > 2 && peak_position <= 6.01f);
    assert(peak_roll > .004f && peak_roll < .006f);
    player_free(&p);
}

static int gate_rocks(const Crates *crates) {
    int alive = 0;
    for (int i = 0; i < crates->count; i++) {
        const Crate *c = &crates->c[i];
        alive += c->alive && crate_mine_gate_rock(c, &crates->kinds[c->kind]);
    }
    return alive;
}

static void last_drill(Level *level, const Character *beck, const char *directory, float dt) {
    Crates crates;
    char path[512], error[256];
    for (int i = 0; i < 3; i++) {
        Character rock;
        snprintf(path, sizeof(path), "%s/crates%d.bin", directory, i);
        assert(character_load(&rock, path, error, sizeof(error)) == 0);
        assert((i ? crates_add_kind(&crates, &rock) : crates_init(&crates, &rock)) == i);
        character_free(&rock);
    }
    assert(gate_rocks(&crates) == 4);
    Player p;
    player_init(&p, level, beck, 4);
    crates_attach(&crates, &p.grid);
    p.y = p.previous_y = 38335.0f;
    p.z = p.previous_z = 576.0f;
    p.facing = p.grounded = 1;
    int grabbed_rock = 0, upper_ledge = 0;
    for (int f = 0; f < (int)(3 / dt) && !upper_ledge; f++) {
        const PlayerInput input = {.move = 1, .climb = 1, .jump_held = 1,
                                   .jump_pressed = f == 0 || p.hang == HANG_HOLD};
        player_update(&p, level, beck, &input, dt);
        if (p.hang == HANG_HOLD) {
            grabbed_rock |= p.ledge_z > 960 && p.ledge_z < 980;
            upper_ledge |= p.ledge_z >= 1216;
        }
    }
    assert(grabbed_rock && upper_ledge);

    MineMachines machines;
    mine_machines_init(&machines);
    for (int retry = 0; retry < 3; retry++) {
        p.y = 31500.0f;
        p.z = 576.0f;
        p.demo = 1;
        for (int f = 0; f < (int)(26 / dt); f++)
            mine_machines_update(&machines, &p, &crates, &p.grid, NULL, dt);
        assert(machines.state[MINE_GM23] == MINE_DONE && gate_rocks(&crates) == 0);
        if (retry == 2) break;

        p.y = 38335.0f;
        p.z = 576.0f;
        p.demo = 0;
        if (retry == 0) p.dead_time = dt;
        else player_respawn(&p, level, 4);
        player_update(&p, level, beck, &(PlayerInput){0}, dt);
        assert(player_has_event(&p, PEV_RESPAWN));
        crates_update(&crates, &p, level, dt);
        mine_machines_checkpoint(&machines, &p);
        assert(machines.state[MINE_GM23] == MINE_WAIT && gate_rocks(&crates) == 4);
    }
    player_free(&p);
}

static void zk19_dust_lifecycle(EffectWorld *world) {
    EnemyFx fx;
    static const AudioBank bank = {0};
    enemy_fx_init(&fx, world->lib, &bank);
    static Enemies enemies;
    enemies.count = 1;
    Enemy *e = &enemies.e[0];
    *e = (Enemy){.type = ENEMY_ZK19, .alive = 1, .active = 1, .y = 14900, .z = 13000, .area = {13000, 12000}};
    assert(fx.sys_zk19_dig >= 0);
    for (int pass = 0; pass < 3; pass++) {
        e->state = EST_HERALD;
        enemies.event_count = 1;
        enemies.events[0] = (EnemyEvent){.type = EEV_ZK19_DIG, .enemy = 0, .pos = {0, 14900, 13000}};
        enemy_fx_update(&fx, world, NULL, &enemies);
        const int handle = fx.zk19_dig[0];
        assert(fx_active(world, handle));
        enemies.event_count = 0;
        e->state = EST_WILD;
        for (int frame = 0; frame < 60; frame++) {
            fx_update(world, 1.0f / 60);
            enemy_fx_update(&fx, world, NULL, &enemies);
        }
        assert(fx.zk19_dig[0] == handle && fx_active(world, handle));
        assert(world->inst[handle & 255].em[0].count > 0);
        for (int slot = 0; slot < FX_MAX_INSTANCES; slot++)
            assert(slot == (handle & 255) || !world->inst[slot].active || world->inst[slot].system != fx.sys_zk19_dig);

        if (pass == 0) {
            e->state = EST_MOVE;
            enemies.events[0].type = EEV_ZK19_OUT;
            enemies.event_count = 1;
        } else if (pass == 1) e->active = 0;
        else e->alive = 0;
        enemy_fx_update(&fx, world, NULL, &enemies);
        assert(!fx_active(world, handle) && fx_alive(world, handle));
        for (int frame = 0; frame < 240; frame++) fx_update(world, 1.0f / 60);
        for (int slot = 0; slot < FX_MAX_INSTANCES; slot++)
            assert(!world->inst[slot].alive || world->inst[slot].system != fx.sys_zk19_dig);
        e->active = e->alive = 1;
    }
}

static void drill_route_effects(EffectWorld *world, int electric) {
    MineMachines machines;
    MineBattalion battalion;
    mine_machines_init(&machines);
    machines.player_y = mine_broken_pos[1];
    machines.player_z = mine_broken_pos[2];
    machines.patrols_on = 1;
    const int patrol = MINE_MACHINES + MINE_PATROL_GONE;
    const char *clip;
    float time, model[12];
    int loop;
    mine_battalion_reset(&battalion, &machines, 0);
    assert(mine_machine_pose(&machines, MINE_GM23, &clip, &time, &loop, model) && loop);
    assert(mine_patrol_model(&machines, MINE_PATROL_GONE, model));
    const float start = model[10];
    machines.patrol_t = 1.0f;
    assert(mine_patrol_model(&machines, MINE_PATROL_GONE, model) && model[10] != start);
    mine_machines_sparks(&machines, world, NULL);
    const int moving_spark = machines.spark[patrol];
    assert(fx_alive(world, moving_spark));

    mine_battalion_reset(&battalion, &machines, 1);
    assert(mine_machine_pose(&machines, MINE_GM23, &clip, &time, &loop, model) && !loop);
    assert(fabsf(model[10] - mine_broken_pos[1]) < 192.0f);
    assert(!mine_patrol_model(&machines, MINE_PATROL_GONE, model));
    mine_machines_sparks(&machines, world, NULL);
    mine_battalion_effects(&battalion, NULL, world, NULL, machines.player_y, machines.player_z);
    assert(!fx_alive(world, moving_spark));
    int fires = 0;
    const int fire_system = effects_find(world->lib, "eff_blaze_foreground_hight");
    assert(fire_system >= 0);
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        const FxInstance *in = &world->inst[i];
        if (!in->alive) continue;
        if (in->system == electric) assert(fabsf(in->origin[0] - mine_broken_pos[0]) > 1.0f);
        fires += in->system == fire_system;
    }
    assert(fires == 3);
}

static void drill_checkpoint_load(const Level *level, const Character *beck) {
    Player p;
    player_init(&p, level, beck, 0);
    int checkpoint[2] = {-1, -1};
    for (unsigned i = 0; i < level->volume_count; i++) {
        const LevelVolume *volume = &level->volumes[i];
        if (volume->type != VOLUME_CHECKPOINT) continue;
        const float y = (volume->box[0] + volume->box[2]) * 0.5f;
        const float z = (volume->box[1] + volume->box[3]) * 0.5f;
        if (y > 22000 && y < 22500 && z > 10000) checkpoint[0] = (int)i;
        if (y > 22900 && y < 23100 && z > 4000 && z < 4200) checkpoint[1] = (int)i;
    }
    assert(checkpoint[0] >= 0 && checkpoint[1] >= 0);
    for (int save = -1; save < 2; save++) {
        MineMachines machines;
        mine_machines_init(&machines);
        p.checkpoint_volume = save < 0 ? -1 : checkpoint[save];
        p.y = 22329;
        p.z = 10048;
        p.demo = 1;
        mine_machines_load_checkpoint(&machines, level, &p);
        float initial[12], loaded[12];
        assert(mine_patrol_model(&machines, 0, initial));
        mine_machines_update(&machines, &p, NULL, &p.grid, NULL, 0.5f);
        assert(mine_patrol_model(&machines, 0, loaded));
        assert((initial[10] != loaded[10]) == (save == 0));
    }
    player_free(&p);
}

static void first_drill_effects(const EffectLibrary *library, int electric) {
    static EffectWorld gameplay, ambient;
    fx_world_init(&gameplay, library);
    fx_world_init(&ambient, library);
    MineMachines machines;
    mine_machines_init(&machines);
    machines.player_y = 22560;
    machines.player_z = 9550;
    machines.patrols_on = 1;
    machines.patrol_t = 2.0f;  /* first inward pass, while the drill breaks the ladder rocks */
    mine_machines_sparks(&machines, &ambient, NULL);
    assert(fx_alive(&ambient, machines.spark[MINE_MACHINES]));
    fx_update(&ambient, 1.0f / 60);

    const int rock = effects_find(library, "rock_break");
    assert(rock >= 0);
    const FxSystem *s = &library->systems[rock];
    unsigned puffs = 0;
    int smoke_texture = -1;
    for (uint32_t i = 0; i < s->count; i++) {
        const FxEmitter *e = &library->emitters[s->first + i];
        if (e->mesh >= 0 || e->blend != FX_BLEND_TRANSLUCENT) continue;
        smoke_texture = e->texture;
        for (uint32_t b = 0; b < e->burst_count; b++) puffs += e->burst_particles[b];
    }
    assert(smoke_texture >= 0 && puffs > 0 && puffs <= 6);
    Crates crates = {.count = 1, .kind_count = 1, .event_count = 1};
    crates.kinds[0].flags = CRATE_ROCK;
    crates.events[0] = (CrateEvent){CEV_BREAK, 0, {0, 23264, 9376}};
    CrateFx rock_fx = {0};
    crate_fx_rocks(&rock_fx, library, NULL);
    const Player listener = {.y = 22560, .z = 9550};
    for (int i = 0; i < FX_MAX_INSTANCES; i++)
        crate_fx_update(&rock_fx, &gameplay, NULL, &crates, &listener);
    fx_update(&gameplay, 1.0f / 60);

    /* Breaks can fill the shared vertex buffer during the entrance. The electric draw should still make it in. */
    static FxVertex vertices[32768];
    FxDraw draws[256];
    uint32_t count;
    Camera cam = {.pos = {-2100, 22560, 9920}};
    View view;
    camera_view_fov(&cam, &view, VIEW_SX);
    const int reserve = mine_entrance_fx_reserve(&machines);
    assert(reserve == electric + 1);
    const uint32_t batches = fx_build_scene(&gameplay, NULL, &ambient, 0, reserve, 0, 0, &cam, &view,
                                            vertices, 32768, draws, 256, &count, NULL);
    int sparks = 0, smoke = 0;
    for (uint32_t i = 0; i < batches; i++) {
        sparks |= draws[i].source_system == (uint32_t)electric + 1 && draws[i].material == FX_MAT_ELECTRIC;
        smoke |= draws[i].source_system == (uint32_t)rock + 1 && draws[i].texture == smoke_texture;
    }
    assert(sparks && smoke);
    machines.patrol_t = 4.0f;
    assert(mine_entrance_fx_reserve(&machines) == 0);
}

static void drill_effects(const char *directory) {
    char path[512], error[256];
    EffectLibrary library;
    snprintf(path, sizeof(path), "%s/../../effects.bin", directory);
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/effects.bin", directory);
    assert(effects_append(&library, path, error, sizeof(error)) == 0);
    const int system = effects_find(&library, "gm23_kill_area");
    assert(system >= 0);
    first_drill_effects(&library, system);
    MineMachines machines;
    mine_machines_init(&machines);
    machines.player_y = 23428;
    machines.player_z = 7680;
    machines.patrols_on = 1;
    machines.patrol_t = 6.5f;
    static EffectWorld world;
    fx_world_init(&world, &library);
    zk19_dust_lifecycle(&world);
    drill_route_effects(&world, system);
    fx_world_init(&world, &library);
    for (int frame = 0; frame < 120; frame++) {
        mine_machines_sparks(&machines, &world, NULL);
        fx_update(&world, 1.0f / 60);
    }
    const int handle = machines.spark[MINE_MACHINES + 6];
    assert(fx_alive(&world, handle));
    assert(world.inst[handle & 0xff].system == system);
    fx_set_foreground(&world, handle, 1);
    world.only_foreground = 1;
    static FxVertex vertices[32768];
    FxDraw draws[FX_MAX_EMITTERS];
    uint32_t count;
    const uint32_t batches = fx_build(&world, (float[]){-2100, 23428, 7900}, (float[]){0, 1, 0},
        (float[]){0, 0, 1}, vertices, 32768, draws, FX_MAX_EMITTERS, &count);
    assert(batches && count);
    unsigned visible = 0;
    for (uint32_t batch = 0; batch < batches; batch++) {
        assert(draws[batch].material == FX_MAT_ELECTRIC && draws[batch].texture >= 0);
        for (uint32_t i = draws[batch].first; i < draws[batch].first + draws[batch].count; i++)
            visible += vertices[i].color[0] > 0 && fabsf(vertices[i].pos[1] - machines.player_y) < 800 &&
                       fabsf(vertices[i].pos[2] - 7796) < 400;
    }
    assert(visible);
    effects_free(&library);
}

static void weak_effect(const char *directory) {
    char path[512], error[256];
    EffectLibrary library;
    snprintf(path, sizeof(path), "%s/../../effects.bin", directory);
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    const EnemyFx enemy_fx = {.sys_weak = effects_find(&library, "weak")};
    assert(enemy_fx.sys_weak >= 0);
    static EffectWorld world;
    static FxVertex vertices[32768];
    FxDraw draws[FX_MAX_EMITTERS];
    const float center[3] = {0, 23040, 6657};
    float reach[2] = {0};
    for (int unscaled = 0; unscaled < 2; unscaled++) {
        fx_world_init(&world, &library);
        const int handle = enemy_fx_spawn_weak(&enemy_fx, &world, ENEMY_ZK20, center);
        assert(fx_alive(&world, handle));
        if (unscaled) fx_set_scale(&world, handle, 1.0f);
        for (int f = 0; f < 120; f++) fx_update(&world, 1.0f / 60);
        uint32_t count;
        const uint32_t batches = fx_build(&world, (float[]){-2100, 23040, 6657}, (float[]){0, 1, 0},
            (float[]){0, 0, 1}, vertices, 32768, draws, FX_MAX_EMITTERS, &count);
        for (uint32_t batch = 0; batch < batches; batch++) {
            if (draws[batch].material != FX_MAT_WEAK_LATTICE) continue;
            for (uint32_t i = draws[batch].first; i < draws[batch].first + draws[batch].count; i++)
                reach[unscaled] = fmaxf(reach[unscaled], fabsf(vertices[i].pos[2] - center[2]));
        }
    }
    assert(reach[1] > 0 && reach[0] > 1.8f * reach[1]);
    effects_free(&library);
}

static void shield(const char *directory) {
    char path[512], error[256];
    Character seismic;
    EffectLibrary library;
    snprintf(path, sizeof(path), "%s/../../bs04.bin", directory);
    assert(character_load(&seismic, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/effects.bin", directory);
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    static EffectWorld world;
    for (int facing = -1; facing <= 1; facing += 2) {
        BossBs05 boss = {.state = BS04_S(37), .state_t = 1, .facing = facing, .y = 44000, .z = 576};
        boss.d4.cat = 1;
        const char *name;
        float time, model[12], skin[128][12];
        int loop;
        assert(seismic.bone_count <= 128 && bs04_pose(&boss, &name, &time, &loop, model));
        const AnimLayer pose = {.clip = character_clip(&seismic, name), .time = time, .loop = loop};
        assert(pose.clip >= 0);
        character_pose(&seismic, &pose, &pose, 1, NULL, 0, 0, skin);
        if (bs04_mirrored(&boss)) assert(character_mirror(&seismic, skin));
        bs04_adjust_pose(&boss, &seismic, skin, model);
        fx_world_init(&world, &library);
        bs04_effects(&boss, &world, NULL);
        assert(fx_alive(&world, boss.d4.shield_fx));
        const FxInstance *instance = &world.inst[boss.d4.shield_fx & 0xff];
        for (int axis = 0; axis < 3; axis++)
            assert(fabsf(instance->origin[axis] - boss.d4.shield_pos[axis]) < 0.01f);
        if (fx_alive(&world, boss.d4.dash_fx)) fx_kill(&world, boss.d4.dash_fx);
        for (int frame = 0; frame < 30; frame++) fx_update(&world, 1.0f / 60);
        static FxVertex vertices[65536];
        FxDraw draws[FX_MAX_EMITTERS];
        uint32_t count = 0;
        const uint32_t draw_count = fx_build(&world, (float[]){-2100, boss.y, boss.z + 200},
            (float[]){0, 1, 0}, (float[]){0, 0, 1}, vertices, 65536, draws, FX_MAX_EMITTERS, &count);
        assert(count && draw_count);
        float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
        for (uint32_t i = 0; i < count; i++)
            for (int axis = 0; axis < 3; axis++) {
                lo[axis] = fminf(lo[axis], vertices[i].pos[axis]);
                hi[axis] = fmaxf(hi[axis], vertices[i].pos[axis]);
            }
        fprintf(stderr, "Mine shield facing %d: relative centre %.1f %.1f %.1f, spans %.1f %.1f %.1f\n",
            facing, (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2 - boss.y,
            (lo[2] + hi[2]) / 2 - boss.z, hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]);
        assert(hi[2] - lo[2] > hi[1] - lo[1]);
        assert(facing * ((lo[1] + hi[1]) / 2 - boss.y) > 100);
    }
    effects_free(&library);
    character_free(&seismic);
}

static void framing(Level *level, const Character *beck, const char *directory) {
    char path[512];
    unsigned count;
    snprintf(path, sizeof(path), "%s/camera.bin", directory);
    CameraZone *zones = stage_camera_load(path, &count);
    assert(zones && count);
    for (int rate = 30; rate <= 120; rate *= 2) {
        const float dt = 1.0f / rate;
        Player player;
        player_init(&player, level, beck, 0);
        player.y = player.previous_y = 15600;
        player.z = player.previous_z = 12983.41f;
        player.grounded = 1;
        Camera camera = {.zones = zones, .zone_count = count};
        camera_snap(&camera, level->plane_x, player.y, player.z, 1);
        for (int frame = 0; frame < (int)(2 / dt); frame++) {
            player_update(&player, level, beck, &(PlayerInput){.move = 1}, dt);
            camera_follow(&camera, level->plane_x, player.y, player.z, 1, dt);
            assert(player.y < 15978 && camera.zone > 0);
            assert(camera.pos[1] + (level->plane_x - camera.pos[0]) / VIEW_SX < 16500);
        }
        player_free(&player);
    }
    for (int rate = 30; rate <= 120; rate *= 2)
        for (int jump = 0; jump <= 1; jump++) {
            const float dt = 1.0f / rate;
            Player player;
            player_init(&player, level, beck, 0);
            player.y = player.previous_y = 31389.7f;
            player.z = player.previous_z = 1472;
            player.grounded = 1;
            player.facing = -1;
            Camera camera = {.zones = zones, .zone_count = count};
            camera_snap(&camera, level->plane_x, player.y, player.z, -1);
            for (int frame = 0; frame < (int)(3 / dt); frame++) {
                const PlayerInput input = {.move = -1, .jump_pressed = jump && frame == 0,
                    .jump_held = jump, .dash_pressed = !jump && frame == 0, .dash_held = !jump};
                player_update(&player, level, beck, &input, dt);
                camera_follow(&camera, level->plane_x, player.y, player.z, -1, dt);
                if (player.y < 30860 || player.z < 1471)
                    fprintf(stderr, "Mine lower-rock entry %.0f Hz jump %d: feet %.1f %.1f\n",
                            1 / dt, jump, player.y, player.z);
                assert(player.y >= 30860 && player.z >= 1471 && camera.zone == 25);
            }
            player_free(&player);
        }
    free(zones);
}

static void pillar_bands(const char *directory) {
    for (int rear = 0; rear <= 1; rear++) {
        char path[512], error[256];
        Character pillar;
        snprintf(path, sizeof(path), "%s/cut%d.bin", directory, rear ? 4 : 2);
        assert(character_load(&pillar, path, error, sizeof(error)) == 0);
        assert(pillar.texture_count > 1);
        const LevelTexture *body = &pillar.textures[0];
        assert(body->format == TEX_RGBA8);
        const unsigned texels = (unsigned)body->width * body->height;
        unsigned lit = 0;
        for (unsigned i = 0; i < texels; i++) {
            const uint8_t *p = body->data + 4 * i;
            const int r = p[0], g = p[1], b = p[2];
            lit += rear ? r >= 170 && g >= 105 && g < r - 15 && g > b + 50
                        : g >= 180 && g > r + 15 && g > b + 60;
        }
        assert(lit > texels / 100);
        character_free(&pillar);
    }
}

static void boss_intro(Level *level, const Character *beck, const char *directory, float dt) {
    char path[512];
    StageDialogue dialogue;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(stage_dialogue_load(&dialogue, path) == 0);
    for (int id = 17; id <= 20; id++) assert(dialogue_index(&dialogue, id) >= 0);
    StageDialogueRun run;
    stage_dialogue_reset(&run, &dialogue, NULL, NULL);
    StageInfo stage;
    snprintf(path, sizeof(path), "%s/stage.bin", directory);
    assert(stage_info_load(&stage, path) == 0 && stage.has_goal);
    Player p;
    player_init(&p, level, beck, 0);
    const float entry_y = stage.goal[0];
    const float entry_z = collide_down(&p.grid, level, entry_y, stage.goal[3], stage.goal[1] - 64);
    assert(COLLIDE_HIT_GROUND(entry_z) && stage_goal_reached(&stage, entry_y, entry_z));
    player_jump_checkpoint(&p, level, entry_y, entry_z, -1);
    assert(bs04_can_enter(&p));
    BossBs05 b;
    Crates crates = {0};
    bs04_init_stage(&b, &p.grid, level, NULL);
    assert(entry_y < b.arena[0]);
    b.walk_in = 1;
    bs05_start(&b, NULL, &crates, &p.grid);
    assert(crates.wall_count == 1 && crates.walls[0][0] == b.arena[2]);
    bs04_intro_dialogue_begin(&run, NULL);
    const Camera normal = {.pos = {-2242.87f, 43919.95f, 1089.49f}};
    Camera cam = normal;
    b.d4.scene_t = BS04_SCENE_CAMERA + BS04_CAMERA_IN;
    assert(fabsf(arena_boss_card_camera(STAGE_XEL_MINE, &b, &cam) - 2.414214f) < .001f);
    assert(fabsf(cam.pos[1] - 44767.945f) < .01f);
    cam = normal;
    b.d4.scene_t = BS04_SCENE_TURN + .75f;
    arena_boss_card_camera(STAGE_XEL_MINE, &b, &cam);
    assert(cam.pos[1] > normal.pos[1] + 30 && cam.pos[1] < 44700);
    cam = normal;
    b.d4.scene_t = BS04_SCENE_TURN + BS04_CAMERA_OUT;
    assert(arena_boss_card_camera(STAGE_XEL_MINE, &b, &cam) == VIEW_SX && cam.pos[1] == normal.pos[1]);
    b.d4.scene_t = 0;

    unsigned messages = 0, last_pairs = 0;
    int health = BS04_HEALTH, shook = 0, steps = 0, arrived = -1, camera_cut = 0;
    float beats[3] = {0};
    for (int frame = 0; frame < (int)(90 / dt) && b.state == BS05_INTRO; frame++) {
        const int walking = bs04_walking(&b, &p);
        const float before = p.y;
        p.demo = !walking;
        player_update(&p, level, beck, &(PlayerInput){.move = walking ? 1.0f : 0.0f}, dt);
        if (walking) {
            assert(b.d4.scene_t == BS04_SCENE_BECK && (frame + 1) * dt >= BS04_SCENE_BECK);
            assert(crates.wall_count == 1 && p.y >= before && p.y - before < 600 * dt);
            steps += p.y > before;
        } else assert(p.y == before);
        const float y = p.y, z = p.z;
        const int was_open = b.walk_in;
        b.hold = arena_boss_intro_hold(&b, &run);
        bs04_update(&b, &p, NULL, NULL, &health, dt);
        assert(p.y == y && p.z == z);
        if (was_open && !b.walk_in) {
            arrived = frame;
            assert(p.grounded && p.y >= BS04_BECK_Y && p.y - BS04_BECK_Y < 600 * dt);
            assert(crates.wall_count == 2 && crates.walls[0][2] == b.arena[0]);
            assert(b.d4.scene_t <= BS04_SCENE_BECK + dt);
        }
        if (!camera_cut && b.d4.scene_t >= BS04_SCENE_CAMERA) {
            assert(arrived >= 0 && (frame - arrived) * dt >= BS04_SCENE_CAMERA - BS04_SCENE_BECK - dt);
            camera_cut = 1;
        }
        bs04_intro_dialogue(&b, &run);
        stage_dialogue_update(&run, NULL, &p, 1, dt);
        if (run.ended_id >= 17 && run.ended_id <= 20) messages |= 1u << (run.ended_id - 17);
        if (b.intro_t >= 0) assert(messages == 15);
        if (b.d4.beat_t >= BS04_BEAT_SHAKE && b.d4.beat_t < BS04_BEAT_SHAKE + dt) shook |= b.d4.shake > 0;
        for (int k = 0; k < BS04_PILLARS; k++) {
            float model[12];
            assert(bs04_pillar_model(&b, k, model));
            const int pair = bs04_pillar_pair[k];
            const float top = bs04_pillar_at[k][2] - BS04_PILLAR_HEIGHT;
            if (pair < 0 || b.d4.beat_t < BS04_BEAT_PILLARS + .25f * pair + BS04_PILLAR_OMEN)
                assert(model[11] == top);
            else if (model[11] < top && !(last_pairs & (1u << pair))) {
                beats[pair] = b.d4.beat_t;
                last_pairs |= 1u << pair;
            }
        }
        b.d4.sound_count = 0;
    }
    assert(steps > 4 && camera_cut && b.state == BS05_WAIT && shook && last_pairs == 7);
    assert(fabsf(beats[0] - 4.1f) < 2 * dt && fabsf(beats[1] - 4.35f) < 2 * dt && fabsf(beats[2] - 4.6f) < 2 * dt);
    assert(b.d4.pillar_landed == 0xf9 && !b.d4.fall_pillar);
    bs04_pillars(&b, &p);
    b.d4.pillar_t = 3;
    bs04_pillar_update(&b);
    assert(b.d4.pillar_landed == 0xff && b.d4.column_count == 6);

    bs05_release(&crates, &p.grid);
    player_jump_checkpoint(&p, level, entry_y, entry_z, -1);
    bs04_init_stage(&b, &p.grid, level, NULL);
    b.walk_in = 1;
    bs05_start(&b, NULL, &crates, &p.grid);
    bs04_intro_dialogue_begin(&run, NULL);
    assert(!stage_dialogue_busy(&run, 17) && !bs04_intro_skip(&b, &p, &run, NULL));
    for (int frame = 0; frame < (int)(2 / dt) && !bs04_walking(&b, &p); frame++)
        bs04_update(&b, &p, NULL, NULL, &health, dt);
    assert(bs04_walking(&b, &p) && crates.wall_count == 1);
    p.demo = 0;
    player_update(&p, level, beck, &(PlayerInput){.move = 1.0f}, dt);
    assert(p.y > entry_y && p.y < BS04_BECK_Y);
    assert(bs04_intro_skip(&b, &p, &run, NULL) && b.intro_t == bs05_card_white(&b));
    assert(!bs04_walking(&b, &p) && !b.walk_in && crates.wall_count == 2 && p.y == BS04_BECK_Y);
    for (int i = 0; i < BS04_PILLARS; i++) {
        float model[12];
        assert(bs04_pillar_model(&b, i, model));
        if (bs04_pillar_pair[i] >= 0) assert(fabsf(model[11] - b.arena[1]) < .01f);
        else assert(model[11] > b.arena[1] + 1000);
    }
    for (int frame = 0; frame < (int)(2 / dt) && b.state == BS05_INTRO; frame++)
        bs04_update(&b, &p, NULL, NULL, &health, dt);
    assert(b.state == BS05_WAIT && b.d4.pillar_land_fx == 0);

    /* If Beck is blocked, play the scene and recover only when the screen goes white. */
    bs05_release(&crates, &p.grid);
    player_jump_checkpoint(&p, level, entry_y, entry_z, -1);
    bs04_init_stage(&b, &p.grid, level, NULL);
    b.walk_in = 1;
    bs05_start(&b, NULL, &crates, &p.grid);
    b.d4.scene_talk = BS04_TALK_READY;
    int recovered = 0;
    for (int frame = 0; frame < (int)(20 / dt) && b.state == BS05_INTRO; frame++) {
        bs04_update(&b, &p, NULL, NULL, &health, dt);
        if (b.walk_in) assert(p.y == entry_y && crates.wall_count == 1);
        else if (!recovered) {
            assert(b.d4.scene_t >= BS04_SCENE_TURN + BS04_CAMERA_OUT);
            assert(arena_boss_white(&b) == 1 && p.y == BS04_BECK_Y && crates.wall_count == 2);
            recovered = 1;
        }
    }
    assert(recovered && b.state == BS05_WAIT);
    player_free(&p);
    stage_dialogue_free(&dialogue);
}

static void boss_defeat(Level *level, const Character *beck, float dt) {
    const float unit = 6.283185307f / 65536.0f;
    for (int clear = 0; clear < 3; clear++) {
        const int first = clear == 0, ray = clear == 2;
        Player p;
        player_init(&p, level, beck, 0);
        if (ray) player_set_character(&p, PLAYER_RAY);
        BossBs05 b;
        bs04_init_stage(&b, &p.grid, level, NULL);
        b.ray_player = ray;
        b.d4.fall_pillar = 1;
        b.y = 43800;
        b.facing = 1;
        bs05_state(&b, BS05_DEAD);
        p.y = 43700;
        p.z = b.arena[1];
        const float floor = collide_down(&p.grid, level, 43502.22265625f, 700, 400);
        assert(floor > 530.06f && floor < 629.60f);

        TutorialBoss scene;
        StageDialogueRun run = {0};
        tutorial_boss_init(&scene, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &p);
        arena_boss_finish(STAGE_XEL_MINE, &scene, &b, NULL, &p, NULL, first, NULL, NULL);
        assert(scene.step == BOSS_DEFEAT_OUT && scene.defeat_scene);
        assert(scene.get_weapon == (first ? PLAYER_WEAPON_MIC : 0));
        unsigned seen = 0;
        for (int frame = 0; frame < (int)(12 / dt) && scene.step != BOSS_DEFEAT; frame++) {
            arena_boss_finish_update(STAGE_XEL_MINE, &scene, &b, NULL, &run);
            assert(!b.d4.end_scene && b.y == 43800 && p.y == 43700);
            seen |= (scene.step == BOSS_FINISH) | 2 * (scene.step == BOSS_FINISH_OUT);
            tutorial_boss_update(&scene, NULL, &p, NULL, &p.grid, NULL, 0, 0, dt);
        }
        assert(seen == 3 && scene.step == BOSS_DEFEAT);
        arena_boss_finish_update(STAGE_XEL_MINE, &scene, &b, NULL, &run);
        assert(fabsf(p.y - 43502.22265625f) < .01f && p.y > 43352 && p.facing == 1);
        const float feet = ray ? 693.599976f - 64 : floor;
        assert(fabsf(p.z - feet) < .01f && p.previous_y == p.y && p.previous_z == p.z);
        assert(b.d4.end_scene && bs05_defeated(&b) && b.facing == -1);
        assert(b.y == 44402 && b.z == 574 && scene.pos[1] == b.y && scene.pos[2] == 688);
        Camera cam = {0};
        assert(fabsf(tutorial_boss_camera(&scene, &cam) - 2.414214f) < .001f);
        assert(fabsf(cam.pos[0] + 841.041809f) < .01f && fabsf(cam.pos[1] - 44133.699219f) < .01f &&
               fabsf(cam.pos[2] - 711.003906f) < .01f);
        assert(fabsf(cam.pitch - 24 * unit) < .00001f && fabsf(cam.yaw - 3057 * unit) < .00001f &&
               fabsf(cam.roll - 101 * unit) < .00001f);
        for (int frame = 0; frame < (int)(20 / dt) && scene.step != BOSS_GET_WEAPON &&
             scene.step != BOSS_FINISHED; frame++) {
            arena_boss_finish_update(STAGE_XEL_MINE, &scene, &b, NULL, &run);
            tutorial_boss_update(&scene, NULL, &p, NULL, &p.grid, NULL, 0, 1, dt);
        }
        assert(scene.step == (first ? BOSS_GET_WEAPON : BOSS_FINISHED));
        if (first) {
            for (int frame = 0; frame < (int)(12 / dt) && !scene.get_changed; frame++)
                tutorial_boss_update(&scene, NULL, &p, NULL, &p.grid, NULL, 0, 0, dt);
            assert(scene.get_changed && p.weapon == PLAYER_WEAPON_MIC && (p.weapons & (1u << PLAYER_WEAPON_MIC)));
        }
        player_free(&p);
    }
}

int main(int argc, char **argv) {
    assert(argc == 4);
    char path[512], error[256];
    Level level;
    Character beck;
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    assert(character_load(&beck, argv[2], error, sizeof(error)) == 0);
    for (int rate = 30; rate <= 120; rate *= 2) {
        const float dt = 1.0f / rate;
        if (!strcmp(argv[3], "pipes")) pipes(&level, &beck, dt);
        else if (!strcmp(argv[3], "ledges")) ledges(&level, &beck, dt);
        else if (!strcmp(argv[3], "crushing")) crushing(&level, &beck, argv[1], dt);
        else if (!strcmp(argv[3], "last_drill")) last_drill(&level, &beck, argv[1], dt);
        else if (!strcmp(argv[3], "weak_effect")) { weak_effect(argv[1]); break; }
        else if (!strcmp(argv[3], "drills")) {
            drills(dt);
            ladder_quake(&level, &beck, dt);
            if (rate == 30) {
                drill_checkpoint_load(&level, &beck);
                drill_effects(argv[1]);
            }
        }
        else if (!strcmp(argv[3], "shield")) { shield(argv[1]); break; }
        else if (!strcmp(argv[3], "framing")) { framing(&level, &beck, argv[1]); break; }
        else if (!strcmp(argv[3], "pillar_bands")) { pillar_bands(argv[1]); break; }
        else if (!strcmp(argv[3], "boss_intro")) boss_intro(&level, &beck, argv[1], dt);
        else if (!strcmp(argv[3], "boss_defeat")) boss_defeat(&level, &beck, dt);
        else assert(!"unknown Mine passage test");
    }
    character_free(&beck);
    level_free(&level);
    return 0;
}
