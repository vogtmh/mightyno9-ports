/* Save files (src/save_game.h) on the real Tutorial level: what is saved, when saving is allowed, and loading onto a
   fresh stage (enemies, crates, finished events, the replayed road collapse and train fall). */
#include <assert.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include "save_game.h"

static Level lv;
static Player player;
static Enemies enemies;
static Crates crates;
static TutorialIntro intro;
static StageStart start;
static TutorialMonitor monitor;
static TutorialBattle battle;
static TutorialBattle2 battle2;
static TutorialHelp help;
static TutorialGm11 gm11;
static TutorialTrain train;
static TutorialCalls calls;
static TutorialBoss boss;
static float play_time;
static StageProgress progress;
static const SaveWorld world = {.player = &player, .level = &lv, .enemies = &enemies, .crates = &crates,
    .intro = &intro, .monitor = &monitor, .battle = &battle, .battle2 = &battle2, .help = &help, .gm11 = &gm11,
    .train = &train, .play_time = &play_time, .calls = &calls, .boss = &boss, .progress = &progress, .start = &start};

/* An older save file: g up to g->size (current layout), with the progress layout for g->version. */
static void write_legacy(const char *path, const SaveGame *g) {
    FILE *file = fopen(path, "wb");
    assert(file);
    if (g->version >= 9 && g->version <= 16) {
        const size_t progress_size = g->version <= 12 ? SAVE_PROGRESS_SIZE_V12 :
                                     g->version == 13 ? SAVE_PROGRESS_SIZE_V13 :
                                     g->version <= 15 ? SAVE_PROGRESS_SIZE_V15 : SAVE_PROGRESS_SIZE_V16;
        SaveGame old = *g;
        old.size = (uint32_t)(g->size - (sizeof(StageProgress) - progress_size));
        assert(save_game_fwrite_old(file, &old, progress_size) == 0);
    } else if (g->version < 4) {
        assert(fwrite(g, g->size, 1, file) == 1);
    } else {
        const size_t at = offsetof(SaveGame, progress), grow = sizeof(StageProgress) - SAVE_PROGRESS_SIZE_V8;
        SaveGame header = *g;
        header.size = (uint32_t)(g->size - grow);
        uint32_t old[2 + 2 * SAVE_PROGRESS_STAGES_V8] = {g->progress.cleared, g->progress.recorded};
        memcpy(old + 2, g->progress.score, SAVE_PROGRESS_STAGES_V8 * 4);
        memcpy(old + 2 + SAVE_PROGRESS_STAGES_V8, g->progress.rank, SAVE_PROGRESS_STAGES_V8 * 4);
        assert(fwrite(&header, at, 1, file) == 1 && fwrite(old, sizeof(old), 1, file) == 1);
        const size_t rest = g->size - at - sizeof(StageProgress);
        assert(!rest || fwrite((const unsigned char *)g + at + sizeof(StageProgress), rest, 1, file) == 1);
    }
    fclose(file);
}

static void legacy_clear_time(const char *path, SaveGame old) {
    SaveGame loaded;
    old.version = 16;
    old.size = offsetof(SaveGame, result_time);
    old.progress.cleared = (1u << STAGE_CITY) | (1u << STAGE_OIL_PLATFORM);
    /* A checkpoint on a replay is still unfinished. */
    write_legacy(path, &old);
    assert(save_game_read(path, &loaded) == 0 && !loaded.progress.clear_seconds && loaded.play_time == old.play_time);

    old.flags |= SAVE_STAGE_CLEAR;
    const struct { float time; uint32_t seconds; } cases[] = {
        {754.5f, 754}, {-1.0f, 0}, {NAN, 0}, {INFINITY, 0}, {STAGE_PROGRESS_MAX_SECONDS + 1u, 0}
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        old.play_time = cases[i].time;
        write_legacy(path, &old);
        assert(save_game_read(path, &loaded) == 0 && loaded.progress.clear_seconds == cases[i].seconds);
    }

    old.play_time = 87.5f;
    old.progress.cleared = 1u << STAGE_OIL_PLATFORM; /* no clear for the saved stage (City) */
    write_legacy(path, &old);
    assert(save_game_read(path, &loaded) == 0 && !loaded.progress.clear_seconds);

    old.progress.cleared |= 1u << STAGE_CITY;
    old = save_game_hub_snapshot(&(SaveGame){0}, &old.progress, old.play_time);
    old.version = 16;
    old.size = offsetof(SaveGame, result_time);
    write_legacy(path, &old);
    assert(save_game_read(path, &loaded) == 0 && !loaded.progress.clear_seconds && loaded.play_time == 87.5f);
    remove(path);
}

/* The short-lived build with the animation fields in each on-disk mover still used version 14. */
static void write_wide_v14(const char *path, SaveGame save) {
    FILE *f = fopen(path, "wb");
    assert(f);
    assert(save.version == 14 && save.size == SAVE_SIZE_V14);
    save.size = 11620;
    const size_t stage = offsetof(SaveGame, stage);
    const size_t movers = offsetof(SaveGame, highway) + offsetof(SaveHighway, movers);
    const unsigned char *data = (const unsigned char *)&save;
    assert(fwrite(data, offsetof(SaveGame, progress) + SAVE_PROGRESS_SIZE_V15, 1, f) == 1);
    assert(fwrite(data + stage, movers - stage, 1, f) == 1);
    unsigned char extra[40];
    memset(extra, 0xab, sizeof(extra));
    for (unsigned i = 0; i < HIGHWAY_MAX_MOVERS; i++) {
        assert(fwrite(&save.highway.movers[i], 28, 1, f) == 1);
        assert(fwrite(extra, sizeof(extra), 1, f) == 1);
    }
    const size_t end = movers + sizeof(save.highway.movers);
    assert(fwrite(data + end, offsetof(SaveGame, one_ups_taken) - end, 1, f) == 1);
    assert(ftell(f) == 11620 && fclose(f) == 0);
}

/* What a New Game does to the stage. */
static void new_stage(void) {
    static const float crate_pos[3][3] = {{0, 6632, 100}, {0, 6744, 100}, {0, 6840, 100}};
    const Character *none[ENEMY_TYPES] = {0};
    player_respawn(&player, &lv, 0);
    player.respawn_pending = 0;
    enemies_init(&enemies, &lv, none);
    enemies.count = 6;  /* placed enemies without models: only alive / spawned matter here */
    for (int i = 0; i < enemies.count; i++) enemies.e[i].alive = 1;
    crates_setup(&crates, 101.7f, -96, 100.6f, -96, 8, 8, crate_pos, 3);
    crates_attach(&crates, &player.grid);
    stage_start_init(&start, NULL, NULL, NULL, 1);
    tutorial_intro_init(&intro, NULL, NULL, NULL, 1);
    tutorial_monitor_init(&monitor, NULL);
    tutorial_battle_init(&battle, NULL, 1);
    tutorial_battle2_init(&battle2);
    tutorial_help_init(&help, NULL);
    tutorial_gm11_init(&gm11, &lv, NULL, NULL);
    tutorial_train_init(&train, &lv, NULL, NULL);
    tutorial_calls_init(&calls, NULL);
    tutorial_boss_init(&boss, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player);
    play_time = 0.0f;
}

int main(int argc, char **argv) {
    char error[256];
    if (argc < 2 || level_load(&lv, argv[1], error, sizeof(error)) != 0) {
        fprintf(stderr, "usage: save_game_test tutorial.bin (%s)\n", argc < 2 ? "no level" : error);
        return 1;
    }
    player_init(&player, &lv, NULL, 0);
    new_stage();
    assert(gm11.active && train.active);

    /* Not during the intro, a forced battle, the collapse or a death. */
    assert(!save_game_allowed(&world));
    tutorial_intro_skip(&intro);
    assert(!save_game_allowed(&world));  /* still in the shared stage start */
    stage_start_skip(&start);
    assert(save_game_allowed(&world));
    battle.state = BATTLE_FIGHT;
    assert(!save_game_allowed(&world));
    battle.state = BATTLE_DONE;
    gm11.road[0] = GM11_ROAD_RUNNING;
    assert(!save_game_allowed(&world));
    gm11.road[0] = GM11_ROAD_IDLE;
    player.dead_time = 1.0f;
    assert(!save_game_allowed(&world));
    player.dead_time = 0.0f;
    assert(save_game_allowed(&world));
    player.attack.state = TACKLE_DRIVE;
    assert(!save_game_allowed(&world));
    player.attack.state = TACKLE_NONE;
    {
        const int radio_stage = STAGE_RADIO_TOWER;
        SaveWorld radio_world = world;
        radio_world.stage = &radio_stage;
        const float plane = player.plane_x;
        static StageDialogue radio_lines;
        static StageDialogueRun radio_run;
        radio_lines.message_count = 3;
        for (int index = 0; index < 3; index++)
            radio_lines.messages[index] = (DialogueMessage){.id = index, .kind = DIALOGUE_SCRIPTED, .delay = 1};
        stage_dialogue_reset(&radio_run, &radio_lines, NULL, NULL);
        radio_world.dialogue = &radio_run;
        player.grounded = 1;
        player.plane_x = 0;
        radio_run.done[0] = 1;
        stage_dialogue_trigger(&radio_run, 1);
        radio_run.current = 2;
        radio_run.done[2] = 1;
        radio_run.msg.state = MSG_SHOWING;
        assert(!save_dialogue_idle(&radio_run) && save_game_allowed(&radio_world));
        const Enemy original_enemy = enemies.e[5];
        enemies.e[5].spawned = 1;
        enemies.e[5].y = player.y + 4000;
        enemies.e[5].z = player.z;
        assert(save_game_allowed(&radio_world));
        enemies.e[5].y = player.y + 100;
        assert(!save_game_allowed(&radio_world));
        enemies.e[5] = original_enemy;
        const Crate original_crate = crates.c[0];
        crates.c[0].grounded = 0;
        crates.c[0].y = player.y;
        crates.c[0].z = player.z + 4000;
        assert(save_game_allowed(&radio_world));
        crates.c[0].z = player.z;
        assert(!save_game_allowed(&radio_world));
        crates.c[0] = original_crate;
        player.grounded = 0;
        assert(!save_game_allowed(&radio_world));
        player.grounded = 1;
        SaveGame radio_save, radio_read;
        save_game_capture(&radio_world, &radio_save);
        assert(radio_save.dialogue_done == 1 && radio_save.dialogue_pending == 6);
        assert(radio_run.done[2] && radio_run.current == 2 && message_active(&radio_run.msg));
        assert(save_game_write("radio_save_test.bin", &radio_save) == 0);
        assert(save_game_read("radio_save_test.bin", &radio_read) == 0);
        remove("radio_save_test.bin");
        stage_dialogue_reset(&radio_run, &radio_lines, NULL, NULL);
        assert(save_game_apply(&radio_world, &radio_read) == 0);
        assert(radio_run.done[0] && !radio_run.done[1] && !radio_run.done[2]);
        assert(radio_run.wait[0] < 0 && radio_run.wait[1] == 1 && radio_run.wait[2] == 1);
        player.plane_x = -6000;
        assert(!save_game_allowed(&radio_world));
        player.plane_x = plane;
    }

    /* Progress: two enemies and a crate gone, the monitor and both battles done, all roads reached, train fallen. */
    enemies.e[1].alive = enemies.e[4].alive = 0;
    enemies.score = 1234;
    crates.c[2].alive = 0;
    monitor.finished = 1;
    battle2.state = BATTLE2_DONE;
    for (int r = 0; r < GM11_ROADS; r++) gm11.touched[r] = 1;
    train.done = 1;
    calls.touched[0] = 1;
    player.y = 45000.0f;
    player.z = 384.0f;
    player.facing = -1;
    player.health = 7;
    player_give_xel(&player, ACXEL_SPEED);
    player_give_xel(&player, ACXEL_POWER);
    player.xel_time[ACXEL_SPEED] = 4.5f;
    player_give_xel(&player, ACXEL_RECOVERY);        /* +2 */
    player_give_xel(&player, ACXEL_RECOVERY_PATCH);  /* +20: 29, boost */
    assert(player.health == 29);
    player.checkpoint[0] = 41000.0f;
    player.checkpoint[1] = 448.0f;
    play_time = 754.5f;
    SaveGame save, read;
    save_game_capture(&world, &save);
    assert(save.flags == (SAVE_MONITOR | SAVE_BATTLE | SAVE_BATTLE2 | SAVE_TRAIN | SAVE_ROAD0 * 7 | SAVE_CALL0));
    assert(save.enemy_count == 6 && save.crate_count == 3);
    const char *path = "save_game_test.bin";
    assert(save_game_write(path, &save) == 0 && save_game_read(path, &read) == 0 && !memcmp(&save, &read, sizeof(save)));
    legacy_clear_time(path, save);
    for (int version = 1; version <= 5; version++) {
        SaveGame legacy = save, loaded;
        legacy.version = version;
        legacy.size = version < 3 ? offsetof(SaveGame, xel_time) :
                      version == 3 ? offsetof(SaveGame, progress) :
                      version == 4 ? offsetof(SaveGame, stage) : offsetof(SaveGame, weapon);
        legacy.flags |= SAVE_STAGE_CLEAR;
        legacy.score = 8600;
        legacy.progress.cleared = 1;
        write_legacy(path, &legacy);
        assert(save_game_read(path, &loaded) == 0);
        assert(loaded.stage == STAGE_CITY);
        assert(loaded.health == 29);
        assert(loaded.weapon == PLAYER_WEAPON_BUSTER && loaded.weapon_energy[PLAYER_WEAPON_MIC] == PLAYER_WEAPON_ENERGY);
        if (version < 3) assert(loaded.xel_time[0] == 0 && loaded.recovery[1] == 0);
        assert(loaded.progress.cleared == 1 && loaded.progress.recorded == 0);
        assert(loaded.progress.clear_seconds == 754 && loaded.play_time == 754.5f);
        if (version < 4) assert(save_game_slot_score(&loaded) == 8600);
        stage_progress_complete(&loaded.progress, 0, 12000, 10);
        assert(save_game_write(path, &loaded) == 0 && save_game_read(path, &loaded) == 0);
        assert(loaded.version == SAVE_VERSION && loaded.size == sizeof(SaveGame));
        assert(loaded.progress.clear_seconds == 754 && loaded.play_time == 754.5f);
        assert(loaded.progress.score[0] == 12000 && loaded.progress.rank[0] == 10);
        remove(path);
    }
    /* v8 (12-stage campaign records): everything after the records moves up, the Ray stage starts empty. */
    for (int version = 8; version <= 9; version++) {
        SaveGame legacy = save, loaded;
        legacy.version = version;
        legacy.size = offsetof(SaveGame, dialogue_pending);
        legacy.progress = (StageProgress){.cleared = 0x7ff, .recorded = 0x401};
        legacy.progress.score[10] = 54321;
        legacy.progress.rank[10] = 4;
        legacy.progress.score[STAGE_RAY] = legacy.progress.rank[STAGE_RAY] = 0;
        legacy.progress.beck_cleared = 0x7ff;  /* not in the file: upgraded clears count as Beck's */
        write_legacy(path, &legacy);
        assert(save_game_read(path, &loaded) == 0);
        assert(!memcmp(&loaded.progress, &legacy.progress, sizeof(legacy.progress)));
        loaded.version = legacy.version;
        assert(!memcmp((const char *)&loaded + offsetof(SaveGame, size) + 4,
                       (const char *)&legacy + offsetof(SaveGame, size) + 4,
                       sizeof(SaveGame) - offsetof(SaveGame, size) - 4));
        remove(path);
    }
    /* v13: Ray's clears kept, the other clears become Beck's, Call starts without marks. */
    {
        SaveGame legacy = save, loaded;
        legacy.version = 13;
        legacy.progress = (StageProgress){.cleared = 0x7, .recorded = 0x1, .ray_cleared = 0x3};
        legacy.size = offsetof(SaveGame, one_ups_taken);
        write_legacy(path, &legacy);
        assert(save_game_read(path, &loaded) == 0);
        assert(loaded.progress.cleared == 0x7 && loaded.progress.ray_cleared == 0x3 &&
               loaded.progress.beck_cleared == 0x4 && loaded.progress.call_cleared == 0);
        assert(loaded.character == save.character && loaded.stage == save.stage);
        remove(path);
    }

    const int highway_stage = STAGE_HIGHWAY;
    SaveWorld highway_world = world;
    highway_world.stage = &highway_stage;
    Highway highway = {.count=lv.mover_count, .car_count=1, .furthest_y=60000, .scroll={.duration=90}};
    highway.cars[0].started = 1;
    highway.cars[0].time = 3;
    highway.battle.state = 2;
    highway_world.highway = &highway;
    player.grounded = 1;
    for (int index = 0; index < crates.count; index++) crates.c[index].grounded = 1;
    assert(save_game_allowed(&highway_world));
    crates.c[0].grounded = 0;
    assert(!save_game_allowed(&highway_world));
    crates.c[0].grounded = 1;
    highway.scroll.active = 1;
    assert(!save_game_allowed(&highway_world));
    highway.scroll.active = 0;
    highway.demo_cancelled = 1;
    assert(!save_game_allowed(&highway_world));
    highway.demo_cancelled = 0;
    crates.c[0].health = 5;
    SaveGame highway_save, highway_read;
    save_game_capture(&highway_world, &highway_save);
    assert(highway_save.stage == STAGE_HIGHWAY && save_game_fits(&highway_world, &highway_save));
    assert(!save_game_fits(&world, &highway_save) && !save_game_fits(&highway_world, &save));
    assert(save_game_write(path, &highway_save) == 0 && save_game_read(path, &highway_read) == 0);
    assert(highway_read.stage == STAGE_HIGHWAY && save_game_apply(&world, &highway_read) < 0);
    assert(highway_read.highway.car_started == 1 && highway_read.highway.car_time[0] == 3);
    SaveGame compact_highway = highway_read;
    compact_highway.version = 14;
    compact_highway.size = offsetof(SaveGame, one_ups_taken);
    write_legacy(path, &compact_highway);
    compact_highway.size = SAVE_SIZE_V14;
    assert(save_game_read(path, &highway_read) == 0 && !memcmp(&compact_highway, &highway_read, sizeof(highway_read)));
    write_wide_v14(path, compact_highway);
    assert(save_game_read(path, &highway_read) == 0 && !memcmp(&compact_highway, &highway_read, sizeof(highway_read)));
    assert(truncate(path, 11619) == 0 && save_game_read(path, &highway_read) < 0);
    highway_read = compact_highway;
    highway.battle.state = 0;
    highway.cars[0].time = 0;
    assert(save_game_apply(&highway_world, &highway_read) == 0);
    assert(highway.battle.state == 2 && highway.cars[0].time == 3 && highway.furthest_y == 60000);
    assert(crates.c[0].health == 5);
    /* v17 keeps clear time across a checkpoint. v16 lacks the timers; v15 also lacks the briefing flag.
       Both retain the exact 1-Up taken (not a regular pickup or robot drop); v14 starts them all uncollected. */
    {
        Items pickups = {.count = 4, .placed = 3, .placed_one_ups = 2,
            .it = {{.body = CHAR_BODY_NORMAL, .taken = 1}, {.body = ITEM_BODY_ONE_UP, .taken = 1},
                   {.body = ITEM_BODY_ONE_UP}, {.body = ITEM_BODY_STOCK, .dropped = 1, .taken = 1}}};
        StageProgress pickup_progress = {.cleared = 7, .ray_cleared = 1, .beck_cleared = 2, .call_cleared = 4,
            .ray_briefing_seen = 1, .clear_seconds = STAGE_PROGRESS_MAX_SECONDS};
        SaveWorld pickup_world = highway_world;
        pickup_world.items = &pickups;
        pickup_world.progress = &pickup_progress;
        player.health = PLAYER_BOOST_HEALTH;
        SaveGame collected, loaded;
        save_game_capture(&pickup_world, &collected);
        assert(collected.one_ups_taken == (1u << 1) && collected.progress.ray_briefing_seen == 1);
        assert(save_game_write(path, &collected) == 0 && save_game_read(path, &loaded) == 0);
        assert(loaded.version == 17 && !memcmp(&collected, &loaded, sizeof(loaded)));
        pickups.it[0].taken = pickups.it[1].taken = 0;
        pickups.it[2].taken = 1;
        player.health = PLAYER_MAX_HEALTH;
        pickup_progress.ray_briefing_seen = pickup_progress.clear_seconds = 0;
        play_time = 0;
        assert(save_game_apply(&pickup_world, &loaded) == 0 && pickup_progress.ray_briefing_seen == 1);
        assert(pickup_progress.clear_seconds == STAGE_PROGRESS_MAX_SECONDS && play_time == 754.5f);
        assert(!pickups.it[0].taken && pickups.it[1].taken && !pickups.it[2].taken && player.health == PLAYER_BOOST_HEALTH);
        items_reset(&pickups);
        assert(pickups.count == 3 && pickups.it[1].taken);
        for (int version = 15; version <= 16; version++) {
            SaveGame old = collected;
            old.version = version;
            old.size = offsetof(SaveGame, result_time);
            write_legacy(path, &old);
            old.size = version == 15 ? SAVE_SIZE_V15 : SAVE_SIZE_V16;
            old.progress.ray_briefing_seen = version == 16;
            old.progress.clear_seconds = 0;
            assert(save_game_read(path, &loaded) == 0 && !memcmp(&old, &loaded, sizeof(loaded)));
            pickups.it[1].taken = 0;
            assert(save_game_apply(&pickup_world, &loaded) == 0 && pickups.it[1].taken);
            assert(pickup_progress.ray_briefing_seen == old.progress.ray_briefing_seen && !pickup_progress.clear_seconds);
        }
        assert(save_game_apply(&pickup_world, &compact_highway) == 0 && !pickups.it[1].taken);
    }
    highway_read.highway.car_count++;
    assert(!save_game_fits(&highway_world, &highway_read));
    highway_read.highway.car_count--;
    AutoSave highway_auto;
    save_autosave_reset(&highway_auto, &player);
    player.event_count = 0;
    player.checkpoint_volume++;
    player_add_event(&player, PEV_CHECKPOINT, player.y, player.z, 0);
    assert(save_autosave_update(&highway_auto, &highway_world, "highway_save_test_") == 1);
    SaveGame automatic_highway;
    assert(save_game_read_slot("highway_save_test_", SAVE_AUTOSAVE_SLOT, &automatic_highway) == 0);
    assert(automatic_highway.stage == STAGE_HIGHWAY && automatic_highway.highway.flags & SAVE_HIW_BATTLE);
    assert(save_autosave_update(&highway_auto, &highway_world, "highway_save_test_") == 0);
    char highway_auto_path[128];
    save_game_path(highway_auto_path, sizeof(highway_auto_path), "highway_save_test_", SAVE_AUTOSAVE_SLOT);
    assert(remove(highway_auto_path) == 0);
    for (int invalid = 0; invalid < 6; invalid++) {
        SaveGame corrupt = highway_read;
        if (!invalid) corrupt.highway.count = HIGHWAY_MAX_MOVERS + 1;
        if (invalid == 1) corrupt.highway.movers[0].offset[1] = 1e9f;
        if (invalid == 2) corrupt.highway.traffic[0].current = (int)corrupt.highway.count;
        if (invalid == 3) {
            const uint32_t not_finite = 0x7fc00000u;
            memcpy(&corrupt.highway.movers[0].offset[1], &not_finite, sizeof(not_finite));
        }
        if (invalid == 4) corrupt.highway.crate_health[0] = -1;
        if (invalid == 5) corrupt.enemy_count = SAVE_MAX_ENEMIES + 1;
        assert(!save_game_fits(&highway_world, &corrupt));
        assert(save_game_write(path, &corrupt) == 0 && save_game_read(path, &corrupt) < 0);
    }
    highway_save.stage = SELECT_STAGE_COUNT;
    assert(save_game_write(path, &highway_save) == 0 && save_game_read(path, &highway_read) < 0);
    remove(path);

    /* Power Plant: cleared rooms, Brandish's cameo, opened messages and more than 64 placed enemies. */
    {
        const int plant_stage = STAGE_POWER_PLANT;
        static PowerPlant plant;
        static BossBs05 arena;
        static StageDialogue lines;
        static StageDialogueRun run;
        lines.message_count = 3;
        for (int i = 0; i < 3; i++) lines.messages[i] = (DialogueMessage){.id = i, .kind = DIALOGUE_SCRIPTED};
        stage_dialogue_reset(&run, &lines, NULL, NULL);
        SaveWorld plant_world = world;
        plant_world.stage = &plant_stage;
        plant_world.power_plant = &plant;
        plant_world.arena_boss = &arena;
        plant_world.dialogue = &run;
        new_stage();
        tutorial_intro_skip(&intro);
        stage_start_skip(&start);
        player.grounded = 1;
        enemies.count = 100;
        for (int i = 0; i < enemies.count; i++) enemies.e[i] = (Enemy){.alive = i % 3 != 0};
        power_plant_reset(&plant, 0, -1, -1, -1);
        assert(!save_game_allowed(&plant_world));  /* not initialised by its first update yet */
        plant.ready = 1;
        assert(save_game_allowed(&plant_world));
        plant.room = 1;
        assert(!save_game_allowed(&plant_world));
        plant.room = -1;
        arena.state = BS05_INTRO;
        assert(!save_game_allowed(&plant_world));
        arena.state = BS05_IDLE;
        power_plant_cameo_reset(&plant.cameo, 1);
        plant.cameo.slash = 2;
        assert(!save_game_allowed(&plant_world));
        plant.cameo.slash = 4;
        plant.cameo.run = 2;
        plant.cameo.swarm.alive = 0;
        plant.state[1] = PP_CLEARED;
        run.done[2] = 1;
        assert(save_game_allowed(&plant_world));
        SaveGame plant_save, plant_read;
        save_game_capture(&plant_world, &plant_save);
        assert(plant_save.enemy_count == 100 && plant_save.stage_flags ==
               (SAVE_PP_ROOM0 << 1 | SAVE_PP_RUN | SAVE_PP_SLASH | SAVE_PP_SWARM_OUT));
        assert(save_game_write(path, &plant_save) == 0 && save_game_read(path, &plant_read) == 0);
        assert(!save_game_fits(&world, &plant_read));
        progress.cleared = 0;
        plant_read.progress.cleared |= 1u << STAGE_HIGHWAY;
        new_stage();
        enemies.count = 100;
        for (int i = 0; i < enemies.count; i++) enemies.e[i] = (Enemy){.alive = 1};
        power_plant_reset(&plant, 0, -1, -1, -1);
        stage_dialogue_reset(&run, &lines, NULL, NULL);
        assert(save_game_apply(&plant_world, &plant_read) == 0);
        assert(plant.state[1] == PP_CLEARED && plant.state[0] == PP_ARMED && plant.cameo.ready && plant.cameo.enabled);
        assert(plant.cameo.run == 2 && plant.cameo.slash == 4 && plant.cameo.swarm.alive == 0);
        assert(power_plant_cameo_glass_time(&plant.cameo) > 10.0f && power_plant_cameo_fade(&plant.cameo) == 0.0f);
        assert(run.done[2] && !run.done[1]);
        for (int i = 0; i < enemies.count; i++) assert(enemies.e[i].alive == (i % 3 != 0));
        plant_read.stage_flags = 32;
        assert(save_game_write(path, &plant_read) == 0 && save_game_read(path, &plant_read) < 0);
        remove(path);
        progress = (StageProgress){0};
        new_stage();
    }

    /* Any other stage (Oil Platform): the shared checks and its messages; Military Base: its scripted moments. */
    {
        const int oil_stage = 1, mib_stage = STAGE_MILITARY_BASE;
        static BossBs05 arena;
        static StageDialogue lines;
        static StageDialogueRun run;
        static MilitaryBase base;
        lines.message_count = 3;
        for (int i = 0; i < 3; i++) lines.messages[i] = (DialogueMessage){.id = i, .kind = DIALOGUE_SCRIPTED};
        stage_dialogue_reset(&run, &lines, NULL, NULL);
        SaveWorld oil_world = world;
        oil_world.stage = &oil_stage;
        oil_world.arena_boss = &arena;
        oil_world.dialogue = &run;
        new_stage();
        tutorial_intro_skip(&intro);
        stage_start_skip(&start);
        player.grounded = 1;
        assert(save_game_allowed(&oil_world));
        player.grounded = 0;
        assert(!save_game_allowed(&oil_world));
        player.grounded = 1;
        enemies.e[2].spawned = 1;
        assert(!save_game_allowed(&oil_world));
        enemies.e[2].spawned = 0;
        arena.state = BS05_INTRO;
        assert(!save_game_allowed(&oil_world));
        arena.state = BS05_IDLE;
        run.done[1] = 1;
        SaveGame oil_save, oil_read;
        save_game_capture(&oil_world, &oil_save);
        assert(oil_save.stage == 1 && oil_save.dialogue_done == 2u);
        assert(save_game_write(path, &oil_save) == 0 && save_game_read(path, &oil_read) == 0);
        new_stage();
        stage_dialogue_reset(&run, &lines, NULL, NULL);
        assert(save_game_apply(&oil_world, &oil_read) == 0 && run.done[1] && !run.done[0]);

        SaveWorld mib_world = oil_world;
        mib_world.stage = &mib_stage;
        mib_world.military_base = &base;
        military_base_reset(&base, 0, -1, -1);
        assert(!save_game_allowed(&mib_world));  /* not initialised by its first update yet */
        military_base_init(&base, &lv, &player.grid);
        military_cryo_reset(&base.cryo, 1);
        assert(save_game_allowed(&mib_world));
        base.state = 1;
        assert(!save_game_allowed(&mib_world));
        base.state = 2;
        base.cryo.story = 1;
        assert(!save_game_allowed(&mib_world));
        base.cryo.story = 2;
        base.cryo.demo = 2;
        base.corridor = 2;
        assert(save_game_allowed(&mib_world));
        SaveGame mib_save, mib_read;
        save_game_capture(&mib_world, &mib_save);
        assert(mib_save.stage_flags == (MIB_SAVE_ROOM | MIB_SAVE_CORRIDOR | MIB_SAVE_CRYO_DEMO | MIB_SAVE_CRYO_STORY));
        assert(save_game_write(path, &mib_save) == 0 && save_game_read(path, &mib_read) == 0);
        mib_read.progress.cleared |= 1u << STAGE_WATER_WORKS;
        new_stage();
        military_base_reset(&base, 0, -1, -1);
        assert(save_game_apply(&mib_world, &mib_read) == 0);
        assert(base.ready && base.state == 2 && base.corridor == 2 && !base.doors[0].open && base.doors[1].open);
        assert(base.cryo.enabled && base.cryo.demo == 2 && base.cryo.ice == 3 && base.cryo.story == 2);
        assert(crates.wall_count == 1);
        crates_set_walls(&crates, &player.grid, NULL, 0);
        remove(path);
        progress = (StageProgress){0};
        new_stage();
    }

    SaveGame completed, completed_read;
    stage_progress_complete(&progress, 0, 26450, 7);
    progress.ray_briefing_seen = 1;
    stage_progress_add_clear_time(&progress, 125.75f);
    save_game_capture_completed(&world, 26450, &completed);
    assert((completed.flags & SAVE_STAGE_CLEAR) && completed.score == 26450);
    assert(completed.progress.score[0] == 26450 && completed.progress.rank[0] == 7);
    char slot_path[128];
    for (int slot = 0; slot < 2; slot++) {
        save_game_path(slot_path, sizeof(slot_path), "save_game_test_", slot);
        if (slot == 1) {
            completed.progress.ray_briefing_seen = 0;
            stage_progress_complete(&completed.progress, 0, 30000, 9);
            stage_progress_add_clear_time(&completed.progress, 98.5f);
            stage_progress_complete(&completed.progress, 1, 18000, 11);
            stage_progress_add_clear_time(&completed.progress, 3500.25f);
            stage_progress_complete(&completed.progress, 0, 24000, 10);
        }
        assert(save_game_write_hub(slot_path, &completed, &completed.progress, 0) == 0);
    }
    assert(save_game_read(slot_path, &completed_read) == 0 && (completed_read.flags & SAVE_STAGE_CLEAR));
    assert(completed_read.progress.score[0] == 30000 && completed_read.progress.rank[0] == 9);
    save_game_path(slot_path, sizeof(slot_path), "save_game_test_", 0);
    assert(save_game_read(slot_path, &completed_read) == 0);
    assert(completed_read.progress.score[0] == 26450 && completed_read.progress.rank[0] == 7);
    new_stage();
    assert(save_game_apply(&world, &completed_read) == 0);
    assert(progress.cleared == 1 && progress.recorded == 1 && progress.score[1] == 0);
    assert(progress.ray_briefing_seen == 1);
    stage_progress_complete(&completed_read.progress, 0, 40000, 3);
    assert(save_game_write(slot_path, &completed_read) == 0);
    save_game_path(slot_path, sizeof(slot_path), "save_game_test_", 1);
    assert(save_game_read(slot_path, &completed_read) == 0);
    assert(completed_read.progress.score[0] == 30000 && completed_read.progress.rank[0] == 9);
    new_stage();
    assert(save_game_apply(&world, &completed_read) == 0);
    assert(progress.cleared == 3 && progress.recorded == 3 && progress.score[1] == 18000);
    assert(progress.ray_briefing_seen == 0);
    save_game_capture(&world, &completed);
    assert(!memcmp(&completed.progress, &progress, sizeof(progress)));
    PauseMenu files = {0};
    save_game_slots(&files, "save_game_test_");
    assert(files.slot[0].used && files.slot[1].used);
    assert(files.slot[0].score == 40000 && files.slot[1].score == 48000);
    assert(files.slot[0].seconds == 125 && files.slot[1].seconds == 3723);
    assert(files.slot[0].forms == 0 && files.slot[1].forms == 1u);

    /* Saving during a replay keeps the two clocks separate from the existing campaign total. */
    save_game_path(slot_path, sizeof(slot_path), "save_game_test_", 2);
    play_time = 105.0f;
    boss.stats.time = 22.75f;
    SaveGame replay;
    save_game_capture(&world, &replay);
    assert(save_game_write(slot_path, &replay) == 0);
    save_game_slots(&files, "save_game_test_");
    assert(files.slot[2].used && files.slot[2].seconds == 3723);
    new_stage();
    assert(save_game_read(slot_path, &replay) == 0 && save_game_apply(&world, &replay) == 0);
    assert(play_time == 105.0f && boss.stats.time == 22.75f && progress.clear_seconds == 3723);
    boss.stats.time += 40.75f;
    stage_progress_complete(&progress, STAGE_CITY, 24000, 13);
    stage_progress_add_clear_time(&progress, boss.stats.time);
    assert(progress.clear_seconds == 3786 && progress.score[STAGE_CITY] == 30000);
    SaveGame replay_result;
    save_game_capture_completed(&world, 24000, &replay_result);
    assert(save_game_write(slot_path, &replay_result) == 0);
    save_game_slots(&files, "save_game_test_");
    assert(files.slot[2].seconds == 3786 && files.slot[2].score == 48000);
    progress.clear_seconds = STAGE_PROGRESS_MAX_SECONDS - 2u;
    stage_progress_add_clear_time(&progress, 3.5f);
    stage_progress_add_clear_time(&progress, 30.0f);
    assert(progress.clear_seconds == STAGE_PROGRESS_MAX_SECONDS);
    progress = replay.progress;

    const SaveGame no_clear_snapshot = {0};
    assert(save_game_write_hub(slot_path, &no_clear_snapshot, &progress, 73) == 0);
    SaveGame hub_read;
    assert(save_game_read(slot_path, &hub_read) == 0);
    assert((hub_read.flags & SAVE_STAGE_CLEAR) && hub_read.play_time == 73);
    assert(hub_read.level_check == 0 && hub_read.score == 0);
    assert(!memcmp(&hub_read.progress, &progress, sizeof(progress)) && save_game_slot_score(&hub_read) == 48000);
    save_game_slots(&files, "save_game_test_");
    assert(files.slot[2].used && files.slot[2].seconds == 3723);

    /* Force a partial write in both manual paths without replacing the valid slot. */
    struct rlimit original_limit, partial_limit;
    assert(getrlimit(RLIMIT_FSIZE, &original_limit) == 0);
    partial_limit = original_limit;
    partial_limit.rlim_cur = 64;
    void (*old_handler)(int) = signal(SIGXFSZ, SIG_IGN);
    assert(old_handler != SIG_ERR && setrlimit(RLIMIT_FSIZE, &partial_limit) == 0);
    char manual_temp[sizeof(slot_path) + sizeof(".tmp")];
    snprintf(manual_temp, sizeof(manual_temp), "%s.tmp", slot_path);
    assert(save_game_write(slot_path, &completed) == -1);
    assert(access(manual_temp, F_OK) == -1 && errno == ENOENT);
    assert(save_game_read_slot("save_game_test_", 2, &completed_read) == 0);
    assert(!memcmp(&hub_read, &completed_read, sizeof(hub_read)));
    assert(save_game_write_hub(slot_path, &no_clear_snapshot, &progress, 74) == -1);
    assert(access(manual_temp, F_OK) == -1 && errno == ENOENT);
    assert(save_game_read_slot("save_game_test_", 2, &completed_read) == 0);
    assert(!memcmp(&hub_read, &completed_read, sizeof(hub_read)));
    assert(setrlimit(RLIMIT_FSIZE, &original_limit) == 0 && signal(SIGXFSZ, old_handler) != SIG_ERR);
    assert(save_game_write_hub(slot_path, &no_clear_snapshot, &progress, 74) == 0);
    assert(save_game_read_slot("save_game_test_", 2, &completed_read) == 0 && completed_read.play_time == 74);
    assert(save_game_delete("save_game_test_", 2) == 0);

    assert(mkdir(slot_path, 0700) == 0);
    assert(save_game_write(slot_path, &completed) == -1);
    assert(access(manual_temp, F_OK) == -1 && errno == ENOENT && rmdir(slot_path) == 0);

    completed.score = 1234; /* in-progress checkpoint points are not a completed stage record */
    stage_progress_complete(&completed.progress, STAGE_COLOSSEUM, 7000, 10);
    stage_progress_complete(&completed.progress, STAGE_RAY, 5000, 10);
    stage_progress_complete(&completed.progress, STAGE_WATER_WORKS, 6000, 10);
    stage_progress_cleared_by(&completed.progress, STAGE_WATER_WORKS, PLAYER_RAY);
    stage_progress_cleared_by(&completed.progress, STAGE_OIL_PLATFORM, PLAYER_RAY);
    stage_progress_cleared_by(&completed.progress, STAGE_OIL_PLATFORM, PLAYER_BECK);
    stage_progress_complete(&completed.progress, STAGE_CAPITOL, 1000, 7);
    stage_progress_cleared_by(&completed.progress, STAGE_CAPITOL, PLAYER_BECK);
    save_game_path(slot_path, sizeof(slot_path), "save_game_test_", 1);
    assert(save_game_write(slot_path, &completed) == 0);
    save_game_slots(&files, "save_game_test_");
    assert(files.slot[0].score == 40000 && files.slot[1].score == 56000);
    assert(files.slot[1].forms == 0x81u);  /* No1 and No8, but not the Ray-only No2. */
    assert(save_game_delete("save_game_test_", -1) != 0);
    assert(save_game_delete("save_game_test_", PAUSE_SLOTS) != 0);
    assert(save_game_delete("save_game_test_", SAVE_AUTOSAVE_SLOT) != 0);
    assert(save_game_delete("save_game_test_", 0) == 0);
    save_game_slots(&files, "save_game_test_");
    assert(!files.slot[0].used && !files.slot[0].forms && files.slot[1].used);
    assert(save_game_delete("save_game_test_", 0) != 0);
    save_game_path(slot_path, sizeof(slot_path), "save_game_test_", 1);
    assert(save_game_read(slot_path, &completed_read) == 0);
    assert(completed_read.score == 1234 && completed_read.progress.score[0] == 30000 &&
           completed_read.progress.rank[0] == 9);
    assert(save_game_delete("save_game_test_", 1) == 0);

    for (int invalid = 0; invalid < 9; invalid++) {
        SaveGame corrupt = completed;
        if (invalid == 0) corrupt.progress.cleared |= 1u << SELECT_STAGE_COUNT;
        if (invalid == 1) corrupt.progress.recorded |= 1u << STAGE_PRISON;
        if (invalid == 2) corrupt.progress.score[0] = 10000000;
        if (invalid == 3) corrupt.progress.rank[0] = 22;
        if (invalid == 4) corrupt.progress.ray_briefing_seen = 2;
        if (invalid == 5) corrupt.progress.clear_seconds = STAGE_PROGRESS_MAX_SECONDS + 1u;
        if (invalid == 6) corrupt.result_time = -1.0f;
        if (invalid == 7) corrupt.result_time = NAN;
        if (invalid == 8) corrupt.result_time = INFINITY;
        assert(save_game_write(path, &corrupt) == 0 && save_game_read(path, &completed_read) != 0);
        assert(progress.cleared == 3 && progress.score[0] == 30000);
    }
    remove(path);

    /* A save of another level export does not load. */
    SaveGame other = read;
    other.level_check ^= 1;
    new_stage();
    assert(!save_game_fits(&world, &other) && save_game_apply(&world, &other) == -1 && player.y != 45000.0f);
    /* A version 1 save (its check also hashed the batch / vertex counts) loads when enemies and crates match. */
    other.version = 1;
    assert(save_game_fits(&world, &other));

    new_stage();
    other = read;
    other.enemy_count = 21;
    enemies.count = 37;
    for (int index = 6; index < enemies.count; index++) {
        enemies.e[index].alive = 1;
        enemies.e[index].spawned = 0;
        enemies.e[index].type = index < 18 ? ENEMY_ZK07 : index < 21 ? ENEMY_ZK05 :
                               index < 23 ? ENEMY_ZK01 : index < 27 ? ENEMY_ZK04 : ENEMY_ZK09;
    }
    assert(save_game_fits(&world, &other) && save_game_apply(&world, &other) == 0);
    for (int index = 21; index < 37; index++) assert(enemies.e[index].alive);
    assert(!enemies.e[1].alive && !enemies.e[4].alive);
    enemies.e[27].type = ENEMY_ZK04;
    assert(!save_game_fits(&world, &other));
    enemies.count = 36;
    assert(!save_game_fits(&world, &other));

    /* Loading onto a fresh stage. */
    new_stage();
    assert(save_game_apply(&world, &read) == 0);
    assert(progress.cleared == 0 && progress.recorded == 0 && progress.score[0] == 0);
    assert(player.y == 45000.0f && player.z == 384.0f && player.facing == -1 && player.health == 29);
    assert(player.xel_time[ACXEL_SPEED] == 4.5f && player.xel_time[ACXEL_POWER] == 10.0f);
    assert(read.recovery[0] == 0 && read.recovery[1] == 0);
    /* Saves from before boost: the stocks (10 of 100 = 2 HP each) become boost, capped at 300%. */
    other = read;
    other.health = 7;
    other.recovery[0] = 10;
    other.recovery[1] = 100;
    new_stage();
    assert(save_game_apply(&world, &other) == 0 && player.health == 29);
    other.health = PLAYER_BOOST_HEALTH - 1;
    new_stage();
    assert(save_game_apply(&world, &other) == 0 && player.health == PLAYER_BOOST_HEALTH);
    new_stage();
    assert(save_game_apply(&world, &read) == 0);
    assert(player.xel_order[ACXEL_SPEED] < player.xel_order[ACXEL_POWER]);
    assert(player.checkpoint[0] == 41000.0f && !player.respawn_pending && play_time == 754.5f);
    for (int i = 0; i < enemies.count; i++) assert(enemies.e[i].alive == (i != 1 && i != 4));
    assert(enemies.score == 1234 && crates.c[0].alive && !crates.c[2].alive && crates.box_count == 2);
    assert(intro.finished && help.stage_start && monitor.finished && !monitor.active && monitor.mat.change_num == 5);
    assert(battle.state == BATTLE_DONE && !battle.ignore_dash && battle2.state == BATTLE2_DONE);
    for (int r = 0; r < GM11_ROADS; r++) {
        assert(gm11.road[r] == GM11_ROAD_DONE && gm11.touched[r] && gm11.fell[r]);
        assert(lv.mover_state[gm11.undisp[r]].destroyed && !lv.mover_state[gm11.bridge[r]].hidden);
    }
    assert(!gm11.bs10_alive && train.done && lv.mover_state[train.train].destroyed);
    assert(calls.touched[0] && !calls.touched[1]);
    assert(save_game_allowed(&world));

    /* A save before the collapse leaves the roads intact and Bs10 waiting. */
    read.flags = 0;
    new_stage();
    assert(save_game_apply(&world, &read) == 0);
    assert(gm11.bs10_alive && !gm11.touched[0] && !lv.mover_state[gm11.undisp[0]].destroyed && !train.done);
    assert(battle.state == BATTLE_IDLE && battle.ignore_dash);
    AutoSave autosave;
    SaveGame automatic, manual;
    const char *auto_dir = "save_game_auto_test_";
    char auto_path[512], temporary[520], backup[520], manual_path[512];
    save_game_path(auto_path, sizeof(auto_path), auto_dir, SAVE_AUTOSAVE_SLOT);
    snprintf(temporary, sizeof(temporary), "%s.tmp", auto_path);
    snprintf(backup, sizeof(backup), "%s.bak", auto_path);
    for (int slot = 0; slot < PAUSE_MANUAL_SLOTS; slot++) {
        save_game_path(manual_path, sizeof(manual_path), auto_dir, slot);
        assert(save_game_write(manual_path, &read) == 0);
    }
    player.grounded = 1;
    player.demo = 0;
    player.event_count = 0;
    save_autosave_reset(&autosave, &player);
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0);
    player.checkpoint_volume = 7;
    player.events[0] = (PlayerEvent){.type = PEV_CHECKPOINT};
    player.event_count = 1;
    monitor.active = 1;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0 && autosave.pending);
    player.event_count = 0;
    monitor.active = 0;
    player.grounded = 0;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0 && autosave.pending);
    player.grounded = 1;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 1 && !autosave.pending && !autosave.failed);
    assert(save_game_read(auto_path, &automatic) == 0 && automatic.checkpoint_volume == 7);
    assert(automatic.y == player.y && automatic.health == player.health);
    assert(!memcmp(&automatic.progress, &progress, sizeof(progress)));
    save_game_slots(&files, auto_dir);
    assert(automatic.play_time == 754.5f && files.slot[SAVE_AUTOSAVE_SLOT].used && !files.slot[SAVE_AUTOSAVE_SLOT].seconds);
    player.events[0] = (PlayerEvent){.type = PEV_CHECKPOINT};
    player.event_count = 1;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0);
    player.checkpoint_volume = 9;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 1);
    assert(save_game_read_slot(auto_dir, SAVE_AUTOSAVE_SLOT, &automatic) == 0 && automatic.checkpoint_volume == 9);
    player.checkpoint_volume = 8;
    battle.state = BATTLE_FIGHT;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0 && autosave.pending);
    player.events[0].type = PEV_DEATH;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0 && !autosave.pending);
    battle.state = BATTLE_DONE;
    player.event_count = 0;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0);
    autosave.pending = 1;
    player.events[0].type = PEV_RESPAWN;
    player.event_count = 1;
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0 && !autosave.pending);
    player.event_count = 0;
    autosave.pending = 1;
    save_autosave_reset(&autosave, &player);
    assert(!autosave.pending && save_autosave_update(&autosave, &world, auto_dir) == 0);
    save_game_capture_completed(&world, 26450, &completed);
    assert(mkdir(temporary, 0700) == 0);
    assert(save_autosave_write(&autosave, auto_dir, &completed) == -1 && autosave.failed);
    assert(save_autosave_update(&autosave, &world, auto_dir) == 0);
    assert(save_game_read(auto_path, &manual) == 0 && !memcmp(&automatic, &manual, sizeof(manual)));
    assert(rmdir(temporary) == 0);
    assert(rename(auto_path, backup) == 0);
    assert(save_game_read_slot(auto_dir, SAVE_AUTOSAVE_SLOT, &manual) == 0);
    assert(!memcmp(&automatic, &manual, sizeof(manual)));
    assert(mkdir(auto_path, 0700) == 0);
    assert(save_autosave_write(&autosave, auto_dir, &completed) == -1);
    assert(save_game_read_slot(auto_dir, SAVE_AUTOSAVE_SLOT, &manual) == 0);
    assert(!memcmp(&automatic, &manual, sizeof(manual)));
    assert(access(temporary, F_OK) != 0 && rmdir(auto_path) == 0);
    FILE *broken = fopen(auto_path, "wb");
    assert(broken && fwrite("bad", 3, 1, broken) == 1 && fclose(broken) == 0);
    assert(save_game_read_slot(auto_dir, SAVE_AUTOSAVE_SLOT, &manual) == 0);
    assert(!memcmp(&automatic, &manual, sizeof(manual)));
    assert(save_autosave_write(&autosave, auto_dir, &completed) == 1 && !autosave.failed);
    assert(access(backup, F_OK) != 0);
    assert(save_game_read(auto_path, &automatic) == 0 && (automatic.flags & SAVE_STAGE_CLEAR));
    assert(automatic.score == completed.score);
    for (int slot = 0; slot < PAUSE_MANUAL_SLOTS; slot++) {
        save_game_path(manual_path, sizeof(manual_path), auto_dir, slot);
        assert(save_game_read(manual_path, &manual) == 0 && !memcmp(&manual, &read, sizeof(manual)));
        assert(remove(manual_path) == 0);
    }
    assert(remove(auto_path) == 0);
    printf("save_game: ok (%u bytes per file)\n", (unsigned)sizeof(SaveGame));
    SaveGame weapon_save = save, weapon_read;
    weapon_save.progress.cleared |= 1u << STAGE_XEL_MINE;
    weapon_save.weapon = PLAYER_WEAPON_MIC;
    weapon_save.weapon_energy[PLAYER_WEAPON_MIC] = 37.5f;
    assert(save_game_write(path, &weapon_save) == 0 && save_game_read(path, &weapon_read) == 0);
    new_stage();
    assert(save_game_apply(&world, &weapon_read) == 0);
    assert(player.weapon == PLAYER_WEAPON_MIC && player.weapon_energy[PLAYER_WEAPON_MIC] == 37.5f);
    assert(!player.attack.state);
    weapon_save.weapon = PLAYER_WEAPON_COUNT;
    assert(save_game_write(path, &weapon_save) == 0 && save_game_read(path, &weapon_read) < 0);
    weapon_save.weapon = PLAYER_WEAPON_MIC;
    for (int invalid = 0; invalid < 3; invalid++) {
        const uint32_t values[] = {UINT32_C(0x7fc00000), UINT32_C(0x7f800000), UINT32_C(0xbf800000)};
        memcpy(&weapon_save.weapon_energy[PLAYER_WEAPON_MIC], &values[invalid], sizeof(float));
        assert(save_game_write(path, &weapon_save) == 0 && save_game_read(path, &weapon_read) < 0);
    }
    remove(path);
    player_free(&player);
    level_free(&lv);
    return 0;
}
