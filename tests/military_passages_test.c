#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "military_base.h"
#include "boss_bs05.h"
#include "crate_fx.h"
#include "stage_package.h"

static void entrance(Level *level, const Character *beck, float dt, int cleared) {
    Player player;
    player_init(&player, level, beck, 0);
    player.y = player.previous_y = 44840;
    player.z = player.previous_z = 0;
    player.grounded = 1;
    MilitaryBase base;
    military_base_reset(&base, 0, -1, -1);
    static Enemies enemies;
    Crates crates = {0};
    military_base_load_flags(&base, cleared ? MIB_SAVE_ROOM : 0, level, &crates, &player.grid, 0);
    for (int frame = 0; frame < (int)(2 / dt) && player.y < 45080; frame++) {
        const PlayerInput input = {.move = 1};
        player_update(&player, level, beck, &input, dt);
        military_base_update(&base, &player, level, &enemies, &crates, &player.grid, 0, 1, NULL, dt);
    }
    if (player.y < 45080)
        fprintf(stderr, "Military entrance %.0f Hz: y %.2f z %.2f, door open %d t %.2f\n",
                1 / dt, player.y, player.z, base.doors[0].open, base.doors[0].t);
    assert(player.y >= 45080 && base.doors[0].open);
    player_free(&player);
}

static void ledge(Level *level, const Character *beck, float dt) {
    Player player;
    player_init(&player, level, beck, 0);
    player.y = player.previous_y = 85890;
    player.z = player.previous_z = 0;
    player.grounded = 1;
    int grabbed = 0, reached = 0;
    for (int frame = 0; frame < (int)(3 / dt); frame++) {
        const PlayerInput input = {.move = 1, .climb = 1, .jump_pressed = frame == 0, .jump_held = 1};
        player_update(&player, level, beck, &input, dt);
        grabbed |= player.hang == HANG_HOLD;
        if (player.grounded && player.z >= 380) { reached = 1; break; }
    }
    if (!reached) {
        fprintf(stderr, "Military ledge %.0f Hz: y %.2f z %.2f, grabbed %d, platforms %u\n",
                1 / dt, player.y, player.z, grabbed, level->platform_count);
        for (uint32_t i = 0; i < level->segment_count; i++) {
            const float *s = level->segments[i];
            if (fmaxf(s[0], s[2]) < 86080 || fminf(s[0], s[2]) > 86200 ||
                fminf(s[1], s[3]) > 450 || fmaxf(s[1], s[3]) < 250) continue;
            fprintf(stderr, "  segment %u: %.2f %.2f %.2f %.2f\n", i, s[0], s[1], s[2], s[3]);
        }
    }
    assert(grabbed && reached);
    player_free(&player);
}

static void board_landings(Level *level, const Character *beck, float dt) {
    Player player;
    player_init(&player, level, beck, 0);
    assert(level->platform_count == 19);
    for (uint32_t i = 0; i < level->platform_count; i++) {
        const float *board = level->platforms[i];
        for (int k = 1; k < 8; k++) {
            const float y = board[0] + (board[2] - board[0]) * (k / 8.0f);
            const float floor = collide_down(&player.grid, level, y, board[3] + 1, board[3] - 1);
            assert(fabsf(floor - board[3]) < 0.5f);
        }
    }
    player_free(&player);

    /* Both reported ladder exits depend on floor collision at the board's center. */
    const float climb_y[] = {60544, 75456};
    for (unsigned i = 0; i < sizeof(climb_y) / sizeof(climb_y[0]); i++) {
        player_init(&player, level, beck, 0);
        player.respawn_pending = 0;
        player.y = player.previous_y = climb_y[i];
        player.z = player.previous_z = 198;
        int grabbed = 0;
        for (int f = 0; f < (int)(3 / dt); f++) {
            const PlayerInput in = {.climb = 1};
            player_update(&player, level, beck, &in, dt);
            grabbed |= player.ladder >= 0;
            if (grabbed && player.ladder < 0 && player.grounded) break;
        }
        assert(grabbed && player.ladder < 0 && player.grounded && fabsf(player.z - 512) < 0.5f);
        player_free(&player);
    }
}

static void conveyors(Level *level, const Character *beck, const char *directory, float dt) {
    char path[512], error[256];
    Character models[4];
    /* The treads scroll at code 2; code 3 is the saws' rotation, not another belt speed. */
    unsigned base_indices = 0, glow_indices = 0;
    for (uint32_t i = 0; i < level->batch_count; i++) {
        const LevelBatch *belt = &level->batches[i];
        const unsigned rate = (belt->flags >> 25) & 3u;
        if (!(belt->flags & BATCH_BELT) || rate == 3) continue;
        assert(rate == 2 && !(belt->flags & (BATCH_BELT_V | BATCH_BELT_QUARTER | BATCH_BELT_DRIVEN)));
        if (belt->flags & BATCH_EMISSIVE_OVERLAY) {
            assert(belt->diffuse >= 0 && (belt->flags & BATCH_ADDITIVE) && belt->tint[0] > 1);
            glow_indices += belt->index_count;
        } else {
            base_indices += belt->index_count;
        }
    }
    /* Base and glow can merge independently. */
    assert(base_indices > 0 && glow_indices == base_indices);
    snprintf(path, sizeof(path), "%s/floors.bin", directory);
    assert(stage_floors_load(level, path) == 0);
    Crates crates;
    for (int kind = 0; kind < 4; kind++) {
        snprintf(path, sizeof(path), "%s/crates%d.bin", directory, kind);
        assert(character_load(&models[kind], path, error, sizeof(error)) == 0);
        assert((kind ? crates_add_kind(&crates, &models[kind]) : crates_init(&crates, &models[kind])) == kind);
        crates_stage_blast(&crates, kind, kind);
    }
    Player player;
    player_init(&player, level, beck, 0);
    player.y = player.previous_y = 63760;
    player.z = player.previous_z = 0;
    player.grounded = 1;
    crates_attach(&crates, &player.grid);
    player.kill_floor_damage = stage_kill_floor_damage(STAGE_MILITARY_BASE);
    MilitaryBase base;
    military_base_reset(&base, 0, -1, -1);
    snprintf(path, sizeof(path), "%s/conveyors.bin", directory);
    assert(military_base_load_conveyors(&base, path));
    int barrel = -1;
    for (int i = 0; i < crates.placed; i++)
        if (crates.c[i].kind == 2 &&
            fabsf(crates.c[i].y - 64128) < 128) barrel = i;
    assert(barrel >= 0);
    int wood = -1, middle = 0, lower = 0, boarded = 0, jumping = 0, launched = 0, dash_started = 0;
    for (int frame = 0; frame < (int)(30 / dt) && crates.c[barrel].alive; frame++) {
        military_base_generate(&base, &player, &crates, &player.grid, dt);
        if (wood < 0)
            for (int i = crates.placed; i < crates.count; i++)
                if (base.generated[i] == 2 && crates.c[i].alive) { wood = i; break; }
        PlayerInput input = {.move = player.y < 63760 ? 1 : 0};
        if (wood >= 0 && crates.c[wood].alive) {
            const Crate *box = &crates.c[wood];
            const CrateKind *kind = &crates.kinds[box->kind];
            const float bottom = box->z + kind->bottom, top = box->z + kind->top;
            middle |= box->grounded && bottom >= 496 && bottom <= 516;
            lower |= box->grounded && fabsf(bottom) < 2;
            if (middle && bottom < 192 && !boarded) {
                input.move = player.y > box->y ? -1 : 1;
                input.jump_pressed = !jumping;
                input.jump_held = 1;
                jumping = 1;
                if (player.grounded && fabsf(player.z - top) < 2) boarded = 1;
            }
            if (boarded) {
                input.move = 1;
                input.dash_pressed = !dash_started;
                input.dash_held = 1;
                input.jump_pressed = !launched && player.y > 63530;
                input.jump_held = input.jump_pressed || launched;
                input.shoot_held = 1;
                input.shoot_pressed = frame % (int)(.2f / dt) == 0;
                launched |= input.jump_pressed;
                dash_started = 1;
            }
        }
        player_update(&player, level, beck, &input, dt);
        crates_update(&crates, &player, level, dt);
        if (player.dead_time > 0) break;
    }
    fprintf(stderr, "Military conveyor %.0f Hz: middle %d lower %d boarded %d, player %.1f %.1f, barrel %d at %.1f %.1f\n",
            1 / dt, middle, lower, boarded, player.y, player.z, crates.c[barrel].alive,
            crates.c[barrel].y, crates.c[barrel].z);
    assert(middle && lower && boarded && !crates.c[barrel].alive);
    for (int frame = 0; frame < (int)(3 / dt) && player.z < 512; frame++) {
        const PlayerInput input = {.move = 1, .climb = 1};
        player_update(&player, level, beck, &input, dt);
        crates_update(&crates, &player, level, dt);
    }
    assert(player.z >= 512 && player.dead_time == 0);
    crates.count = crates.placed = 0;
    player.y = 40000;
    military_base_generate(&base, &player, &crates, &player.grid, 3);
    assert(crates.count == 0);
    player.y = 63760;
    player.z = 0;
    for (int tick = 0; tick < 12; tick++) military_base_generate(&base, &player, &crates, &player.grid, 3);
    assert(crates.count == 20);
    int reusable = -1;
    for (unsigned generator = 0; generator < 2; generator++) {
        unsigned live = 0;
        for (int slot = 0; slot < crates.count; slot++) {
            if (base.generated[slot] != generator + 1 || !crates.c[slot].alive) continue;
            assert(crates.c[slot].kind == (int)base.generators[generator].kind);
            live++;
            reusable = slot;
        }
        assert(live == base.generators[generator].limit);
    }
    assert(reusable >= 0);
    crates_break(&crates, &player.grid, reusable);
    military_base_generate(&base, &player, &crates, &player.grid, 3);
    assert(crates.count == 20 && crates.c[reusable].alive);
    crates_reset(&crates);
    player.events[0] = (PlayerEvent){.type = PEV_RESPAWN};
    player.event_count = 1;
    static Enemies enemies;
    military_base_update(&base, &player, level, &enemies, &crates, &player.grid, 0, 1, NULL, dt);
    for (int slot = 0; slot < CRATE_MAX; slot++) assert(base.generated[slot] == 0);
    for (unsigned generator = 0; generator < base.generator_count; generator++)
        assert(base.generators[generator].time == 0);
    player_free(&player);
    for (int kind = 0; kind < 4; kind++) character_free(&models[kind]);
}

static void battalion_dialogue(const Level *level, const char *directory, float dt) {
    char path[512];
    StageDialogue data;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(!stage_dialogue_load(&data, path));
    const int id = dialogue_index(&data, 7);
    assert(id >= 0);
    const DialogueMessage *message = &data.messages[id];
    assert(message->kind == DIALOGUE_TOUCH && message->count == 4);
    const float y = (message->box[0] + message->box[2]) * .5f;
    const float z = (message->box[1] + message->box[3]) * .5f - 64;
    assert(fabsf(y - 72831.164f) < .1f && fabsf(z + 64 - 833.660f) < .1f);
    int volumes[2] = {-1, -1};
    for (unsigned i = 0; i < level->volume_count; i++) {
        const LevelVolume *volume = &level->volumes[i];
        if (volume->type != VOLUME_CHECKPOINT) continue;
        const float center = (volume->box[0] + volume->box[2]) * .5f;
        if (fabsf(center - 71724) < 2) volumes[0] = (int)i;
        if (fabsf(center - 79837) < 2) volumes[1] = (int)i;
    }
    assert(volumes[0] >= 0 && volumes[1] >= 0);
    for (int scenario = 0; scenario < 4; scenario++) {
        StageDialogueRun run;
        stage_dialogue_reset(&run, &data, NULL, NULL);
        stage_dialogue_skip_start(&run);
        Player player = {.y = y - 500, .z = z, .checkpoint_volume = volumes[scenario != 0]};
        player.checkpoint[0] = scenario == 0 ? 71724.38f : 79841.75f;
        /* Checkpoint 5 resume, untouched live run with checkpoint 6 registered, and two ways to resume past it. */
        if (scenario == 3) player.checkpoint_volume = -1;
        if (scenario != 1) military_base_resume_dialogue(&run, NULL, level, &player);
        stage_dialogue_update(&run, NULL, &player, 1, dt);
        assert(run.current < 0 && run.wait[id] < 0);
        player.y = y;
        unsigned pages = 0;
        int ended = 0;
        for (int frame = 0; frame * dt < 30; frame++) {
            stage_dialogue_update(&run, NULL, &player, 1, dt);
            if (run.current == id && run.msg.state == MSG_SHOWING) pages |= 1u << (run.msg.page - message->first);
            if (run.ended_id == 7) ended++;
        }
        assert(pages == (scenario < 2 ? 15u : 0u) && ended == (scenario < 2));
        const int boss = dialogue_index(&data, 8);
        assert(boss >= 0 && !run.done[boss] && run.wait[boss] < 0);
    }
    stage_dialogue_free(&data);
}

static void land_mines(Level *level, const Character *beck, const char *directory, float dt) {
    char path[512], error[256];
    Character model;
    EffectLibrary library;
    static EffectWorld world;
    Crates crates;
    snprintf(path, sizeof(path), "%s/crates3.bin", directory);
    assert(!character_load(&model, path, error, sizeof(error)));
    assert(!crates_init(&crates, &model));
    crates_stage_blast(&crates, 0, 3);
    snprintf(path, sizeof(path), "%s/../../effects.bin", directory);
    assert(!effects_load(&library, path, error, sizeof(error)));
    CrateFx fx;
    const AudioBank bank = {0};
    crate_fx_init(&fx, &library, &bank);
    assert(fx.sys_mine_fire >= 0 && fx.sys_mine_fire != fx.sys_explode);
    int slot = -1;
    float nearest = 400;
    for (int i = 0; i < crates.placed; i++) {
        const float distance = fabsf(crates.c[i].y - 70580);
        if (distance < nearest) nearest = distance, slot = i;
    }
    assert(slot >= 0);
    const Crate *mine = &crates.c[slot];
    for (int dodge = 0; dodge <= 1; dodge++) {
        Player player;
        player_init(&player, level, beck, 0);
        crates_reset(&crates);
        crates_attach(&crates, &player.grid);
        fx_world_init(&world, &library);
        player.plane_x = mine->x;
        player.y = mine->y;
        player.z = mine->z;
        player.respawn_pending = 0;
        const int health = player.health;
        crates_update(&crates, &player, level, 0);
        assert(mine->fuse > 0 && player.health == health && !crates.event_count);
        int flames = 0;
        for (int frame = 1; mine->alive && frame * dt < .5f; frame++) {
            const float elapsed = frame * dt;
            crates_update(&crates, &player, level, dt);
            crate_fx_update(&fx, &world, NULL, &crates, &player);
            for (int e = 0; e < crates.event_count; e++) {
                if (crates.events[e].crate != slot || crates.events[e].type != CEV_EXPLODE) continue;
                assert(elapsed >= .22f - .0001f && elapsed <= .22f + dt + .0001f);
                assert(mine->alive && player.health == health);
                int spawned = 0;
                for (int i = 0; i < FX_MAX_INSTANCES; i++)
                    spawned |= world.inst[i].alive && world.inst[i].system == fx.sys_mine_fire;
                assert(spawned);
                if (dodge) player.z += 400;
                flames++;
            }
            if (mine->alive) assert(player.health == health);
            else assert(elapsed >= .30f - .0001f && elapsed <= .30f + dt + .0001f);
        }
        assert(flames == 1 && !mine->alive && player.health == health - (dodge ? 0 : 2));
        const float eye[3] = {mine->x + 900, mine->y, mine->z + 96};
        const float right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
        static FxVertex vertices[8192];
        FxDraw draws[32];
        int visible = 0;
        for (int frame = 0; frame * dt < .5f && !visible; frame++) {
            fx_update(&world, dt);
            uint32_t count;
            const uint32_t batches = fx_build(&world, eye, right, up, vertices, 8192, draws, 32, &count);
            for (uint32_t i = 0; i < batches; i++)
                visible |= draws[i].source_system == (uint32_t)fx.sys_mine_fire + 1 && draws[i].count > 0;
        }
        assert(visible);
        player_free(&player);
    }
    effects_free(&library);
    character_free(&model);
}

static void boss_handoff(Level *level, const Character *beck, float dt) {
    Player player;
    player_init(&player, level, beck, 0);
    player.y = player.previous_y = 94900;
    player.z = player.previous_z = 0;
    player.grounded = 1;
    player.respawn_pending = 0;
    MilitaryBase base;
    military_base_reset(&base, 0, -1, -1);
    BossBs05 boss = {0};
    Crates crates = {0};
    static Enemies enemies;
    int health = 0, walked = 0, card = 0;
    for (int frame = 0; frame < (int)(15 / dt); frame++) {
        PlayerInput in = {.move = boss.state == BS05_IDLE ? 1 : 0};
        player.demo = boss.state == BS05_INTRO;
        military_base_input(&base, &in);
        if (military_base_walking(&base)) player.demo = 0;
        player_update(&player, level, beck, &in, dt);
        military_base_update(&base, &player, level, &enemies, &crates, &player.grid,
                             0, boss.state == BS05_IDLE, NULL, dt);
        if (military_base_walking(&base)) {
            assert(base.doors[3].open && boss.state == BS05_IDLE);
            walked = 1;
        }
        if (boss.state == BS05_IDLE && military_base_arena_ready(&base, &player) && bs05_can_enter(&player)) {
            assert(walked && base.boss_door == 2 && !base.doors[3].open && crates.wall_count == 0);
            bs05_init_stage(&boss, &player.grid, level, NULL);
            bs05_start(&boss, NULL, &crates, &player.grid);
            health = 100;
        }
        bs05_update(&boss, &player, &enemies, NULL, &health, dt);
        card |= bs05_showing_encounter(&boss);
        if (boss.state != BS05_IDLE && boss.state != BS05_INTRO) break;
    }
    assert(card && !base.doors[3].open && !military_base_locks_input(&base));
    assert(player.grounded && crates.wall_count == 2 && player.y >= MIB_BOSS_NOTE2_Y);
    const float y = player.y, z = player.z;
    PlayerInput jump = {.move = 1, .jump_pressed = 1, .jump_held = 1};
    military_base_input(&base, &jump);
    player.demo = 0;
    player_update(&player, level, beck, &jump, dt);
    assert(player.y > y && player.z > z);

    player.y = 94900;
    player.events[0] = (PlayerEvent){.type = PEV_RESPAWN};
    player.event_count = 1;
    military_base_update(&base, &player, level, &enemies, &crates, &player.grid, 0, 0, NULL, dt);
    assert(base.boss_door == 0 && !base.doors[3].open && !military_base_arena_ready(&base, &player));
    player.y = BAT_BECK_Y;
    player.grounded = 1;
    assert(military_base_arena_ready(&base, &player));  /* Boss Rush starts past the door. */
    player_free(&player);
}

static void boss_bounds(Level *level, const char *directory, float dt) {
    Player player;
    player_init(&player, level, NULL, 0);
    BossBs05 boss;
    bs05_init_stage(&boss, &player.grid, level, NULL);
    char path[512], error[256];
    snprintf(path, sizeof(path), "%s/../../gm38.bin", directory);
    Character door;
    assert(character_load(&door, path, error, sizeof(error)) == 0);
    float door_edge = -1e30f;
    for (uint32_t v = 0; v < door.vertex_count; v++) door_edge = fmaxf(door_edge, door.vertices[v].pos[1]);
    door_edge += mib_door_pos[3][1];
    assert(boss.arena[0] >= door_edge);
    character_free(&door);
    snprintf(path, sizeof(path), "%s/../../bs05.bin", directory);
    Character model;
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    LevelVertex *vertices = malloc(model.vertex_count * sizeof(*vertices));
    assert(vertices);
    float (*pose)[12] = malloc(model.bone_count * sizeof(*pose));
    assert(pose);
    boss.state = BAT_WAIT;
    float radius = 0;
    for (uint32_t clip = 0; clip < model.clip_count; clip++) {
        const CharClip *c = &model.clips[clip];
        if (strncmp(c->name, "BS05_", 5) && strncmp(c->name, "Bs05_", 5)) continue;
        boss.bat.anim = c->name;
        boss.bat.anim_loop = 0;
        for (int facing = -1; facing <= 1; facing += 2)
        for (int wall = -1; wall <= 1; wall += 2)
        for (uint32_t frame = 0; frame < c->frames; frame++) {
            boss.facing = facing;
            boss.y = wall < 0 ? boss.arena[0] : boss.arena[2];
            boss.bat.jump_speed = 1000;
            boss.bat.move_dir = wall;
            bat_move_air(&boss, dt);
            boss.bat.anim_t = frame / c->rate;
            /* Stress the corresponding arm tracks too, even where gameplay advances them independently. */
            boss.bat.gatling_anim = boss.bat.pile_anim = (BatArmAnim){c->name + 5, boss.bat.anim_t, 0};
            bs05_skin_pose(&boss, &model, pose);
            const char *name;
            float time, matrix[12];
            int loop;
            assert(bs05_pose(&boss, &name, &time, &loop, matrix));
            character_skin(&model, (const float (*)[12])pose, matrix, NULL, vertices);
            for (uint32_t v = 0; v < model.vertex_count; v++) {
                radius = fmaxf(radius, fabsf(vertices[v].pos[1] - boss.y));
                assert(vertices[v].pos[1] >= boss.arena[0] && vertices[v].pos[1] <= boss.arena[2]);
            }
        }
    }
    fprintf(stderr, "Military boss maximum posed radius %.2f\n", radius);
    free(pose);
    free(vertices);
    character_free(&model);
    boss.y = BS05_SPAWN_Y;
    const float left = collide_side(&player.grid, level, boss.arena[1] + 128, boss.y, BS05_ARENA_Y0);
    const float right = collide_side(&player.grid, level, boss.arena[1] + 128, boss.y, BS05_ARENA_Y1);
    if (boss.arena[0] < left - .1f || boss.arena[2] > right + .1f)
        fprintf(stderr, "Military boss arena %.1f..%.1f, actual walls %.1f..%.1f\n",
                boss.arena[0], boss.arena[2], left, right);
    assert(boss.arena[0] >= left - .1f && boss.arena[2] <= right + .1f);
    player_free(&player);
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
        if (!strcmp(argv[3], "door")) {
            entrance(&level, &beck, 1.0f / rate, 0);
            entrance(&level, &beck, 1.0f / rate, 1);
        }
        else if (!strcmp(argv[3], "ledges")) {
            ledge(&level, &beck, 1.0f / rate);
            board_landings(&level, &beck, 1.0f / rate);
        }
        else if (!strcmp(argv[3], "conveyors")) conveyors(&level, &beck, argv[1], 1.0f / rate);
        else if (!strcmp(argv[3], "mines")) land_mines(&level, &beck, argv[1], 1.0f / rate);
        else if (!strcmp(argv[3], "dialogue")) battalion_dialogue(&level, argv[1], 1.0f / rate);
        else if (!strcmp(argv[3], "boss")) {
            boss_handoff(&level, &beck, 1.0f / rate);
            boss_bounds(&level, argv[1], 1.0f / rate);
        }
        else assert(!"unknown Military passage test");
    }
    character_free(&beck);
    level_free(&level);
    return 0;
}
