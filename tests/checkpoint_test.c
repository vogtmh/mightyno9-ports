#include <assert.h>
#include <stdio.h>

#include "checkpoint.h"
#include "checkpoint_jump.h"
#include "enemy.h"
#include "items.h"
#include "pause_menu.h"
#include "support_npc.h"

static const float DT = 1.0f / 60.0f;

enum { LIFT, DOOR };

typedef struct {
    Level level;
    LevelMoverState movers[2];
    Player player;
    Items items;
    Enemy enemies[2];
    unsigned cleared_rooms;
} Fixture;

/* The fixture stands in for the game loop: both restart triggers restore the
   same regions, then rebuild derived collision and reapply the current option. */
static void restore_world(const Checkpoint *saved, Fixture *f, const GraphicsSettings *settings) {
    assert(checkpoint_restore(saved));
    level_movers_update(&f->level);
    f->player.unlimited_life = settings->unlimited_life;
}

static void check_geometry(const Fixture *f, float lift_z, float wall_y) {
    assert(collide_down(&f->player.grid, &f->level, 320, 200, -10) == lift_z);
    assert(collide_side(&f->player.grid, &f->level, 64, 480, 640) == wall_y);
}

static void advance_past_checkpoint(Fixture *f) {
    f->movers[LIFT].offset[2] = 24;
    f->movers[DOOR].offset[2] = 0;
    level_movers_update(&f->level);
    f->player.y = 700;
    f->player.z = 0;
    items_update(&f->items, &f->player, DT);
    f->enemies[1].alive = 0;
    f->enemies[1].health = 0;
    f->cleared_rooms |= 2;

    check_geometry(f, 24, 560);
    assert(f->items.it[0].taken && f->items.it[1].taken);
    assert(!f->enemies[0].alive && !f->enemies[1].alive && f->cleared_rooms == 3);
}

static void die_and_respawn(Fixture *f) {
    Player *p = &f->player;
    p->y = 900;  /* The kill volume is lethal even with Unlimited Life. */
    player_update(p, &f->level, NULL, NULL, DT);
    assert(player_has_event(p, PEV_DEATH) && p->hidden && p->health == 0);
    for (int frame = 0; frame < 60 * (PLAYER_DEATH_TIME + 1); frame++) {
        player_update(p, &f->level, NULL, NULL, DT);
        if (player_has_event(p, PEV_RESPAWN)) return;
    }
    assert(!"death never signalled a respawn");
}

static void request_menu_restart(GraphicsSettings *settings) {
    PauseMenu menu = {0};
    pause_menu_open(&menu);
    const PauseInput up = {.up = 1};
    assert(pause_menu_update(&menu, settings, &up, DT) == PAUSE_ACT_NONE);
    assert(pause_menu_update(&menu, settings, &up, DT) == PAUSE_ACT_NONE);
    assert(menu.item == pause_main_row(&menu, PAUSE_RESTART));
    assert(pause_menu_update(&menu, settings, &(PauseInput){.select = 1}, DT) == PAUSE_ACT_NONE);
    assert(pause_menu_update(&menu, settings, &(PauseInput){0}, (PAUSE_DECIDE_TICKS + 1) * DT) == PAUSE_ACT_RESTART);
}

static void world_restart(void) {
    static const float floor[][4] = {{-2000, 0, 2000, 0}};
    static const float lift[][4] = {{240, 0, 400, 0}};
    static const float door[][4] = {{560, 0, 560, 128}};
    static const LevelVolume volumes[] = {
        {.type = VOLUME_CHECKPOINT, .box = {280, 60, 360, 230}},
        {.type = VOLUME_KILL, .box = {860, -40, 940, 180}},
    };
    LevelMover movers[] = {{.segments = lift, .segment_count = 1}, {.segments = door, .segment_count = 1}};
    float live_segments[2][4];
    LevelMoverSpan live_spans[2];
    Fixture f = {0};
    f.level = (Level){.segments = floor, .segment_count = 1, .spawns = {{0, -320, 64}}, .spawn_count = 1,
                      .volumes = volumes, .volume_count = 2, .movers = movers, .mover_count = 2,
                      .mover_state = f.movers, .mover_segments = live_segments, .mover_spans = live_spans};
    player_init(&f.player, &f.level, NULL, 0);
    f.items.count = f.items.placed = 2;
    f.items.it[0] = (Item){.heal = 4, .pos = {0, -320, 32}, .radius = 20, .height = 20};
    f.items.it[1] = (Item){.heal = 4, .pos = {0, 700, 32}, .radius = 20, .height = 20};
    f.enemies[0] = (Enemy){.type = ENEMY_ZK08, .alive = 1, .health = 10};
    f.enemies[1] = (Enemy){.type = ENEMY_ZK08, .alive = 1, .health = 12};

    /* Progress in the first room is already committed when the checkpoint is reached. */
    items_update(&f.items, &f.player, DT);
    assert(f.items.it[0].taken && !f.items.it[1].taken);
    f.enemies[0].alive = f.enemies[0].health = 0;
    f.cleared_rooms = 1;
    f.movers[LIFT].offset[2] = 80;
    f.movers[DOOR].offset[2] = 192;
    level_movers_update(&f.level);
    check_geometry(&f, 80, 640);
    f.player.y = 320;
    f.player.z = 80;
    f.player.facing = -1;
    player_update(&f.player, &f.level, NULL, NULL, DT);
    assert(player_has_event(&f.player, PEV_CHECKPOINT));
    f.player.event_count = 0;  /* The checkpoint event has been consumed. */

    Checkpoint saved = {0};
    checkpoint_begin(&saved);
    checkpoint_add(&saved, &f.player, sizeof(f.player));
    checkpoint_add(&saved, f.movers, sizeof(f.movers));
    checkpoint_add(&saved, &f.items, sizeof(f.items));
    checkpoint_add(&saved, f.enemies, sizeof(f.enemies));
    checkpoint_add(&saved, &f.cleared_rooms, sizeof(f.cleared_rooms));
    assert(checkpoint_finish(&saved));

    GraphicsSettings settings = GRAPHICS_DEFAULTS;
    for (int restart = 0; restart < 3; restart++) {
        settings.unlimited_life = f.player.unlimited_life = restart != 0;
        advance_past_checkpoint(&f);
        if (restart < 2) die_and_respawn(&f);
        else request_menu_restart(&settings);
        restore_world(&saved, &f, &settings);

        check_geometry(&f, 80, 640);
        assert(f.player.y == 320 && f.player.z == 80 && f.player.facing == -1 && f.player.grounded);
        assert(f.player.checkpoint_volume == 0 && f.player.health == PLAYER_MAX_HEALTH);
        assert(!f.player.hidden && f.player.dead_time == 0 && f.player.unlimited_life == (restart != 0));
        assert(!player_has_event(&f.player, PEV_CHECKPOINT) && !player_has_event(&f.player, PEV_RESPAWN));
        assert(f.items.it[0].taken && !f.items.it[1].taken);
        assert(!f.enemies[0].alive && f.enemies[0].health == 0 && f.cleared_rooms == 1);
        assert(f.enemies[1].alive && f.enemies[1].health == 12);
    }
    checkpoint_clear(&saved);
    player_free(&f.player);
}

static void replace_and_invalidate(void) {
    Checkpoint saved = {0};
    int progress = 1, old_room = 10, new_room = 20;
    assert(!checkpoint_restore(&saved));
    checkpoint_begin(&saved);
    checkpoint_add(&saved, &progress, sizeof(progress));
    checkpoint_add(&saved, &old_room, sizeof(old_room));
    assert(checkpoint_finish(&saved));

    progress = 2;
    old_room = 11;
    checkpoint_begin(&saved);
    checkpoint_add(&saved, &new_room, sizeof(new_room));
    checkpoint_add(&saved, &progress, sizeof(progress));
    new_room = 21;
    assert(!checkpoint_restore(&saved) && old_room == 11 && new_room == 21 && progress == 2);
    assert(checkpoint_finish(&saved));
    progress = 3;
    assert(checkpoint_restore(&saved) && old_room == 11 && new_room == 20 && progress == 2);

    checkpoint_clear(&saved);
    progress = 4;
    assert(!checkpoint_restore(&saved) && progress == 4);
    checkpoint_begin(&saved);
    checkpoint_add(&saved, &progress, 0);
    assert(!checkpoint_finish(&saved) && !checkpoint_restore(&saved));
    checkpoint_clear(&saved);
}

static void particle_slots(void) {
    const float pool[] = {0.5f, 1.0f};
    FxSystem system = {.count = 1};
    FxEmitter emitter = {.duration = 2, .burst_count = 2, .burst_time = {0, 0.25f}, .burst_particles = {2, 1},
                         .dists = {[FXD_LIFETIME] = {.count = 1, .dims = 1, .random = 1}}};
    const EffectLibrary lib = {.system_count = 1, .emitter_count = 1, .systems = &system, .emitters = &emitter,
                               .pool = pool};
    const float origin[] = {0, 320, 80}, moved[] = {0, 700, 0};
    static EffectWorld world;
    fx_world_init(&world, &lib);
    const int original = fx_spawn(&world, 0, origin);
    const int retired = fx_spawn(&world, 0, origin);
    assert(original >= 0 && retired >= 0);
    fx_kill(&world, retired);
    int owner = original;
    const FxInstance *slot = &world.inst[original & 0xff];
    const FxEmitterState *em = &slot->em[0];
    fx_update(&world, 0.125f);
    fx_update(&world, 0.125f);
    assert(em->count == 2 && em->p[0].age == 0.125f);
    unsigned char particles[2 * sizeof(FxParticle)];
    memcpy(particles, em->p, sizeof(particles));
    const uint32_t rng = world.rng;

    Checkpoint saved = {0};
    checkpoint_begin(&saved);
    checkpoint_add(&saved, &owner, sizeof(owner));
    checkpoint_effects(&saved, &world);
    assert(checkpoint_finish(&saved));

    fx_update(&world, 0.25f);
    assert(em->count == 3 && rng != world.rng);
    const uint32_t next_rng = world.rng;
    const float next_lifetime = em->p[2].inv_life;
    fx_kill(&world, owner);
    const int replacement = owner = fx_spawn(&world, 0, moved);
    const int transient = fx_spawn(&world, 0, moved);
    assert(!fx_alive(&world, original) && fx_alive(&world, replacement) && fx_alive(&world, transient));
    assert((replacement & 0xff) == (original & 0xff) && (transient & 0xff) == (retired & 0xff));
    fx_update(&world, 0.125f);

    assert(checkpoint_restore(&saved));
    assert(owner == original && fx_active(&world, owner));
    assert(!fx_alive(&world, replacement) && !fx_alive(&world, transient) && !fx_alive(&world, retired));
    assert(slot->origin[1] == origin[1] && slot->age == 0.25f && world.rng == rng);
    assert(em->time == 0.25f && em->count == 2 && memcmp(em->p, particles, sizeof(particles)) == 0);

    fx_update(&world, 0.25f);
    assert(em->count == 3 && em->p[2].inv_life == next_lifetime && world.rng == next_rng);
    /* The previously vacant slot also rewinds its generation, so replay allocates the same handle. */
    assert(fx_spawn(&world, 0, moved) == transient);
    assert(!fx_alive(&world, retired));
    checkpoint_clear(&saved);
}

static void retry_assistance(void) {
    SupportNpcs saved = {.count = 3};
    saved.place[0] = (SupportPlace){.boss = 1, .gone_y = 500};
    saved.place[1] = (SupportPlace){.gone_y = 500};
    saved.place[2] = (SupportPlace){.retry = 1, .from_y = 100, .until_y = 200};
    support_npcs_respawn(&saved, 150, 0);
    saved.state[0] = SUPPORT_GONE;  /* Consumed before this checkpoint. */
    assert(saved.state[1] == SUPPORT_GONE && saved.state[2] == SUPPORT_GONE);

    SupportNpcs retried = saved;
    support_npcs_checkpoint_retry(&retried, 150, 0);
    assert(retried.retries == 1 && retried.phase == 1 && retried.state[0] == SUPPORT_GONE);
    assert(retried.state[1] == SUPPORT_WAIT && retried.state[2] == SUPPORT_GONE);
    retried = saved;
    support_npcs_checkpoint_retry(&retried, 150, 4);
    assert(retried.retries == 5 && retried.phase == 3 && retried.state[0] == SUPPORT_GONE);
    assert(retried.state[1] == SUPPORT_WAIT && retried.state[2] == SUPPORT_HOP);
}

static void jump_route(void) {
    static const float segments[][4] = {{-2000, 0, 7000, 0}};
    static const LevelVolume volumes[] = {
        {.type = VOLUME_CHECKPOINT, .box = {1100, 80, 1372, 230}}, /* Radio Tower restart 2 */
        {.type = VOLUME_KILL, .box = {5330, 10, 5550, 100}},
        {.type = VOLUME_CHECKPOINT, .box = {5303, 80, 5603, 230}}, /* restart 1 */
    };
    Level level = {.segments = segments, .segment_count = 1, .spawns = {{0, 589, 80}, {0, 5453, 80}, {0, 1236, 80}},
                   .spawn_count = 3, .volume_count = 3, .volumes = volumes};
    Player player;
    player_init(&player, &level, NULL, 0);
    CheckpointJump jump;
    assert(!checkpoint_jump_target(STAGE_RADIO_TOWER, &level, &player, &jump)); /* lethal landing */
    level.volumes = (const LevelVolume[]){volumes[0], {0}, volumes[2]};
    assert(checkpoint_jump_target(STAGE_RADIO_TOWER, &level, &player, &jump));
    assert(jump.y == 5453 && jump.z == 0 && jump.volume == 2);
    const unsigned spawn = player.spawn;
    player_jump_checkpoint(&player, &level, jump.y, jump.z, jump.volume);
    assert(player.grounded && player.spawn == spawn && !player.respawn_pending && !player.event_count);
    assert(checkpoint_jump_target(STAGE_RADIO_TOWER, &level, &player, &jump));
    assert(jump.y == 1236 && jump.volume == 0);
    player_jump_checkpoint(&player, &level, jump.y, jump.z, jump.volume);
    player.y += 500;
    player_retry_checkpoint(&player, &level);
    assert(player.y == jump.y && player.z == jump.z && player.checkpoint_volume == jump.volume);
    assert(!checkpoint_jump_target(STAGE_RADIO_TOWER, &level, &player, &jump));
    assert(!checkpoint_jump_target(STAGE_CAPITOL, &level, &player, &jump));
    player_free(&player);
}

static void jump_eligibility(void) {
    enum { WWB_HIGH, WWB_LOW, OIL_NEXT, HIGHWAY_NEXT, PLANT_NEXT, HAZARD };
    static const float floor[][4] = {{0, 0, 26000, 0}};
    static const float blocked[][4] = {{16513, 0, 16913, 180}};
    LevelVolume volumes[] = {
        [WWB_HIGH] = {.type = VOLUME_CHECKPOINT, .box = {16613, 950, 16813, 1050}},
        [WWB_LOW] = {.type = VOLUME_CHECKPOINT, .box = {16613, 0, 16813, 128}},
        [OIL_NEXT] = {.type = VOLUME_CHECKPOINT, .box = {17333, 0, 17533, 128}},
        [HIGHWAY_NEXT] = {.type = VOLUME_CHECKPOINT, .box = {23558, 0, 23758, 128}},
        [PLANT_NEXT] = {.type = VOLUME_CHECKPOINT, .box = {24250, 0, 24450, 128}},
        [HAZARD] = {.box = {16513, -40, 16913, 180}},
    };
    Level level = {.segments = floor, .segment_count = 1, .spawns = {{0, 1294, 64}, {0, 16713, 64}},
                   .spawn_count = 2, .volumes = volumes, .volume_count = HAZARD};
    const StageDialogue dialogue = {.message_count = 3, .messages = {
        {.id = 0, .kind = DIALOGUE_START, .delay = 4.13333f},
        {.id = 8, .kind = DIALOGUE_SCRIPTED},
        {.id = 9, .kind = DIALOGUE_AFTER, .after = 8},
    }};
    StageDialogueRun run;
    stage_dialogue_reset(&run, &dialogue, NULL, NULL);
    Player player;
    player_init(&player, &level, NULL, 0);
    WaterWorks water;
    water_works_reset(&water, 0, -1, -1);
    static Enemies enemies;
    static Crates crates;
    static Highway highway;
    static BossBs05 arena;
    PowerPlant plant = {.ready = 1, .room = -1};
    TutorialIntro intro = {0};
    StageStart start = {.since_player = -1};
    TutorialMonitor monitor = {0};
    TutorialBattle battle = {0};
    TutorialBattle2 battle2 = {0};
    TutorialGm11 gm11 = {0};
    TutorialTrain train = {0};
    TutorialCalls calls = {0};
    TutorialBoss boss = {0};
    float play_time = 0;
    int stage = STAGE_WATER_WORKS;
    const SaveWorld world = {.stage = &stage, .player = &player, .level = &level, .dialogue = &run,
        .enemies = &enemies, .crates = &crates, .water_works = &water, .highway = &highway, .power_plant = &plant,
        .arena_boss = &arena, .intro = &intro, .start = &start, .monitor = &monitor, .battle = &battle,
        .battle2 = &battle2, .gm11 = &gm11, .train = &train, .calls = &calls, .boss = &boss, .play_time = &play_time};
    CheckpointJump jump;

    /* MS0000 is queued, not visible: Save and Next checkpoint must disagree. */
    assert(run.wait[0] > 0 && !message_active(&run.msg));
    PauseMenu menu = {0};
    GraphicsSettings settings = GRAPHICS_DEFAULTS;
    pause_menu_open(&menu);
    settings.cheats_menu = menu.cheats_menu = 1;
    menu.can_save = save_game_allowed(&world);
    menu.can_next_checkpoint = checkpoint_jump_find(&world, &jump);
    assert(!menu.can_save && menu.can_next_checkpoint && !pause_main_hidden(&menu, PAUSE_NEXT_CHECKPOINT));
    assert(jump.stop == 1 && jump.volume == WWB_LOW && jump.y == 16713 && jump.z == 0);
    menu.item = pause_main_row(&menu, PAUSE_NEXT_CHECKPOINT);
    assert(pause_menu_update(&menu, &settings, &(PauseInput){.select = 1}, DT) == PAUSE_ACT_NONE);
    volumes[HAZARD].type = VOLUME_FALL_OUT;
    level.volume_count++;
    assert(pause_menu_update(&menu, &settings, &(PauseInput){0}, (PAUSE_DECIDE_TICKS + 1) * DT) == PAUSE_ACT_NEXT_CHECKPOINT);
    assert(menu.can_next_checkpoint && !checkpoint_jump_find(&world, &jump)); /* Recheck the landing on selection. */
    level.volume_count--;
    player.grid.boxes = blocked;
    player.grid.box_count = 1;
    assert(!checkpoint_jump_find(&world, &jump));
    player.grid.boxes = NULL;
    player.grid.box_count = 0;
    level.spawns[1][2] = 1000;
    assert(!checkpoint_jump_find(&world, &jump));
    level.spawns[1][2] = 64;
    run.msg.state = MSG_SHOWING;
    run.current = 0;
    assert(!checkpoint_jump_find(&world, &jump));
    run.msg.state = MSG_IDLE;
    run.current = -1;
    run.wait[0] = -1;
    assert(save_game_allowed(&world));
    for (int i = 1; i < dialogue.message_count; i++) {
        run.wait[i] = 0;
        assert(!checkpoint_jump_find(&world, &jump));
        run.wait[i] = -1;
    }

    start.active = 1;
    assert(!checkpoint_jump_find(&world, &jump));
    start.active = 0;
    arena.state = BS05_INTRO;
    assert(!checkpoint_jump_find(&world, &jump));
    arena.state = BS05_IDLE;
    water.fight[0] = WWB_FIGHT_ACTIVE;
    water.active = 0;
    assert(!checkpoint_jump_find(&world, &jump));
    water.time = WWB_DEMO;
    assert(!water_works_locks_input(&water) && !checkpoint_jump_find(&world, &jump));
    water.fight[0] = WWB_FIGHT_DONE;
    water.active = -1;
    water.tackle.state = WWBT_WINDUP;
    assert(!checkpoint_jump_find(&world, &jump));
    water.tackle.state = WWBT_DONE;
    water.pyro.state = WWBP_BLAST;
    assert(!checkpoint_jump_find(&world, &jump));
    water.pyro.state = WWBP_DONE;
    water.boss_door = 1;
    assert(!checkpoint_jump_find(&world, &jump));
    water.boss_door = 0;

    enemies.count = 1;
    enemies.e[0] = (Enemy){.type = ENEMY_ZK08, .alive = 1, .spawned = 1, .y = player.y - 8000};
    assert(!save_game_allowed(&world) && checkpoint_jump_find(&world, &jump));
    stage = STAGE_OIL_PLATFORM;
    level.spawns[1][1] = 17433;
    assert(!save_game_allowed(&world) && checkpoint_jump_find(&world, &jump));
    enemies.e[0].alive = 0;
    crates.count = crates.placed = 1;
    crates.c[0] = (Crate){.alive = 1, .grounded = 1, .fuse = 1};
    assert(!save_game_allowed(&world) && checkpoint_jump_find(&world, &jump));
    crates.count = crates.placed = 0;
    stage = STAGE_HIGHWAY;
    level.spawns[1][1] = 23658;
    assert(checkpoint_jump_find(&world, &jump));
    highway.scroll.active = 1;
    assert(!checkpoint_jump_find(&world, &jump));
    highway.scroll.active = 0;
    highway.checkpoint_pending = 1;
    assert(!checkpoint_jump_find(&world, &jump));
    stage = STAGE_POWER_PLANT;
    level.spawns[1][1] = 24350;
    assert(checkpoint_jump_find(&world, &jump));
    plant.room = 0;
    assert(!checkpoint_jump_find(&world, &jump));

    stage = STAGE_WATER_WORKS;
    level.spawns[1][1] = 16713;
    run.wait[0] = dialogue.messages[0].delay;
    enemies.e[0].alive = 1;
    assert(checkpoint_jump_find(&world, &jump));
    AutoSave autosave = {.checkpoint_volume = player.checkpoint_volume, .pending = 1};
    player_jump_checkpoint(&player, &level, jump.y, jump.z, jump.volume);
    save_autosave_reset(&autosave, &player);
    assert(enemies.e[0].alive && run.wait[0] == dialogue.messages[0].delay && !run.done[0]);
    assert(!player_has_event(&player, PEV_CHECKPOINT) && !player_has_event(&player, PEV_RESPAWN));
    enemies.e[0].alive = 0;
    run.wait[0] = -1;
    SaveGame snapshot;
    assert(save_game_allowed(&world) && !save_autosave_due(&autosave, &world, &snapshot));
    player_retry_checkpoint(&player, &level);
    assert(player.y == jump.y && player.z == jump.z && player.checkpoint_volume == WWB_LOW);
    player_free(&player);
}

static void jump_review_assets(const char *assets) {
    static const char *const files[SELECT_STAGE_COUNT] = {
        [STAGE_CITY] = "tutorial.bin", [STAGE_RAY] = "stages/ray/level.bin", [STAGE_RADIO_TOWER] = "stages/rt/level.bin",
        [STAGE_COLOSSEUM] = "stages/colo/level.bin", [STAGE_ROBOT_FACTORY] = "stages/factory/level.bin",
        [STAGE_PRISON] = "stages/prison/level.bin", [STAGE_HIGHWAY] = "stages/hiw/level.bin", [STAGE_XEL_MINE] = "stages/mine/level.bin",
        [STAGE_MILITARY_BASE] = "stages/mib/level.bin", [STAGE_POWER_PLANT] = "stages/egp/level.bin",
        [STAGE_WATER_WORKS] = "stages/wwb/level.bin", [STAGE_OIL_PLATFORM] = "stages/oil/level.bin",
    };
    int failures = 0;
    for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++) {
        if (!files[stage]) continue;
        char path[1024], error[256];
        snprintf(path, sizeof(path), "%s/%s", assets, files[stage]);
        Level level;
        if (level_load(&level, path, error, sizeof(error)) != 0) {
            fprintf(stderr, "%s\n", error);
            failures++;
            continue;
        }
        Player player;
        player_init(&player, &level, NULL, 0);
        const CheckpointStop *route = checkpoint_stops[stage];
        for (int i = 1; i < CHECKPOINT_ROUTE_MAX && (route[i].trigger_y || route[i].synthetic); i++) {
            CheckpointJump jump;
            if (checkpoint_jump_target(stage, &level, &player, &jump) && jump.stop == i) {
                player_jump_checkpoint(&player, &level, jump.y, jump.z, jump.volume);
            } else {
                fprintf(stderr, "%s: no landing for stop %d\n", files[stage], i);
                failures++;
                player.checkpoint_volume = route[i].synthetic;
                for (unsigned v = 0; v < level.volume_count; v++)
                    if (checkpoint_stop_matches(&route[i], &level.volumes[v])) player.checkpoint_volume = (int)v;
            }
        }
        player_free(&player);
        level_free(&level);
    }
    assert(!failures);
}

int main(int argc, char **argv) {
    world_restart();
    jump_route();
    jump_eligibility();
    if (argc > 1) jump_review_assets(argv[1]);
    replace_and_invalidate();
    particle_slots();
    retry_assistance();
    puts("runtime checkpoint regression tests passed");
    return 0;
}
