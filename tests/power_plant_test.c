/* The Power Plant's forced battle rooms on the real stage: trigger, entry door, walk, crane camera, lights, decor
   wake/destroy, the wave schedule, the exit door and QUICK CLEAR, and a restart arming a room again.
   power_plant_test <stages/egp dir> <zk16.bin> <zk01.bin> <zk18.bin> */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "power_plant.h"
#include "stage_package.h"

#define DT (1.0f / 60.0f)

static Level level;
static Enemies enemies;
static Crates crates;
static MapLights lights;
static PowerPlant pp;
static Player player;

static void pipe_ledges(void) {
    int failures = 0;
    const float top_heights[] = {576.03f, 3968.03f};
    const float start_y[] = {80221.0f, 80222.0f};
    const int rates[] = {30, 45, 60, 120};
    for (unsigned stack = 0; stack < 2; stack++) {
        for (unsigned rate = 0; rate < sizeof(rates) / sizeof(rates[0]); rate++) {
            for (int hold = 12; hold <= 30; hold++) {
                Player climber;
                player_init(&climber, &level, NULL, 0);
                climber.respawn_pending = 0;
                climber.y = climber.previous_y = start_y[stack];
                climber.z = climber.previous_z = top_heights[stack] - 272.0f;
                const float dt = 1.0f / rates[rate];
                PlayerInput input = {.move = 1};
                for (int frame = 0; frame < rates[rate] / 2 && !climber.hang; frame++)
                    player_update(&climber, &level, NULL, &input, dt);
                assert(climber.hang == HANG_HOLD);
                const float middle = climber.ledge_z;
                int caught_top = 0;
                float peak = climber.z;
                for (int frame = 0; frame < rates[rate] * 2; frame++) {
                    input = (PlayerInput){.move = 1, .jump_pressed = frame == 0,
                                          .jump_held = frame * dt < hold / 60.0f};
                    player_update(&climber, &level, NULL, &input, dt);
                    peak = fmaxf(peak, climber.z);
                    caught_top |= climber.hang != HANG_NONE && climber.ledge_z > middle + 100.0f;
                }
                if (!caught_top || !climber.grounded || climber.z <= top_heights[stack] - 8.0f) {
                    fprintf(stderr, "pipe stack %u at %d Hz, hold %d: caught %d, peak %.1f, y %.1f z %.1f grounded %d\n",
                            stack, rates[rate], hold, caught_top, peak, climber.y, climber.z, climber.grounded);
                    failures++;
                }
                player_free(&climber);
            }
        }
    }
    assert(!failures);
}

/* One frame; kill: every forced battle spawn dies as soon as it is in play. Returns the spawns killed. */
static int step(int kill) {
    PlayerInput in = {0};
    power_plant_input(&pp, &player, &in);
    if (in.move > 0.0f) player.y += 550.0f * DT;
    enemies_update(&enemies, &player, &level, &player.grid, DT);
    power_plant_update(&pp, &player, &level, &enemies, &crates, &player.grid, &lights, NULL, DT);
    map_lights_update(&lights, &level, player.y, player.z, DT);
    player.event_count = 0;
    int killed = 0;
    for (int i = 0; kill && i < enemies.count; i++)
        if (enemies.e[i].spawned && enemies.e[i].alive && enemies.e[i].appear <= 0.0f) {
            enemy_remove(&enemies, i);
            killed++;
        }
    return killed;
}

static int awake_decor(float y0, float y1) {
    int n = 0;
    for (int i = 0; i < enemies.count; i++) {
        const Enemy *e = &enemies.e[i];
        n += e->alive && e->type == ENEMY_ZK16 && (e->variant & 2) && e->spawn_y > y0 && e->spawn_y < y1 &&
             e->state != EST_GENERATE;
    }
    return n;
}

static int decor(float y0, float y1) {
    int n = 0;
    for (int i = 0; i < enemies.count; i++) {
        const Enemy *e = &enemies.e[i];
        n += e->alive && e->type == ENEMY_ZK16 && (e->variant & 2) && e->spawn_y > y0 && e->spawn_y < y1;
    }
    return n;
}

int main(int argc, char **argv) {
    assert(argc >= 5);
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    pipe_ledges();
    int count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", argv[1]);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    static Character zk16, zk01, zk18;
    assert(character_load(&zk16, argv[2], error, sizeof(error)) == 0);
    assert(character_load(&zk01, argv[3], error, sizeof(error)) == 0);
    assert(character_load(&zk18, argv[4], error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK16] = &zk16, [ENEMY_ZK01] = &zk01, [ENEMY_ZK18] = &zk18};
    enemies_init_stage(&enemies, &level, models, placed, count);
    assert(map_lights_init(&lights, &level));
    player_init(&player, &level, NULL, 0);
    player.unlimited_life = 1;
    crates_attach(&crates, &player.grid);
    power_plant_reset(&pp, 0.0f, -1, -1, -1);

    /* Before the trigger: entry open, exit closed (a wall). */
    player.y = 44300.0f;
    player.z = 832.0f;
    step(0);
    assert(pp.ready && pp.room < 0 && pp.doors[0][0].open && !pp.doors[0][1].open && crates.wall_count == 2);
    assert(pp.light_area[0] >= 0 && pp.light_area[1] >= 0);
    printf("light areas: room 1 %d, room 2 %d\n", pp.light_area[0], pp.light_area[1]);
    assert(decor(44800, 45800) == 18 && decor(79400, 80000) == 12);
    {
        /* The boss door: closed at load, opened by Dynatron's start scene (not a wall), drawn near the camera. */
        PowerPlant boss_door = pp;
        float t, model[12];
        assert(!boss_door.boss_door.open && fabsf(boss_door.boss_door_floor - 5824.0f) < 8.0f);
        assert(power_plant_door_pose(&boss_door, 87000.0f, 0, &t, model) && model[10] == 86976.0f && t == 0.0f);
        assert(!power_plant_door_pose(&boss_door, 87000.0f, 1, &t, model));
        power_plant_boss_door(&boss_door, NULL, 1);
        assert(boss_door.boss_door.open && !boss_door.walls_dirty);
    }

    for (int room = 0; room < PP_ROOMS; room++) {
        for (int phase = PP_WALK; phase <= PP_DEMO; phase++) {
            PowerPlant skipped = pp;
            skipped.room = room;
            skipped.state[room] = phase;
            skipped.doors[room][0].open = 0;
            skipped.lamps_on = skipped.alarm_playing = 1;
            skipped.events = PP_EV_MESSAGE;
            Player before = player;
            before.y = power_plant_rooms[room].note_y - 100.0f;
            if (phase == PP_DEMO) before.y = power_plant_rooms[room].note_y;
            before.demo = 1;
            map_lights_force(&lights, (uint32_t)skipped.light_area[room], 0);
            assert(power_plant_skip(&skipped, &before, &enemies, &lights, NULL));
            assert(skipped.state[room] == PP_BATTLE && !power_plant_locks_input(&skipped));
            assert(before.y == power_plant_rooms[room].note_y && !before.demo);
            assert(skipped.t == power_plant_rooms[room].battle && skipped.elapsed == 0.0f);
            assert(skipped.set == 0 && skipped.next == 0 && skipped.count == 0);
            assert(!skipped.doors[room][0].open && !skipped.doors[room][1].open && !skipped.quick_clear);
            assert(!skipped.lamps_on && !skipped.alarm_playing && !(skipped.events & PP_EV_MESSAGE));
            assert(lights.on[skipped.light_area[room]]);
            assert(!power_plant_skip(&skipped, &before, &enemies, &lights, NULL));
        }
    }
    enemies_reset(&enemies);
    map_lights_reset(&lights, &level);

    /* Touch: DemoStart, entry closes, PlayerDemo; 1 s later the walk to Note_4. */
    player.y = 44600.0f;
    step(0);
    assert(pp.room == 0 && pp.state[0] == PP_WALK && !pp.doors[0][0].open && lights.suspended);
    assert(power_plant_locks_input(&pp) && !power_plant_walking(&pp, &player));
    for (int f = 0; f < 60; f++) step(0);
    assert(power_plant_walking(&pp, &player));
    while (pp.state[0] == PP_WALK) step(0);
    assert(player.y >= 44799.0f && lights.on[pp.light_area[0]] == 0);
    /* The crane: blending to the CameraActor, FOV 45. */
    for (int f = 0; f < 120; f++) step(0);
    Camera cam = {.pos = {0.0f, 44800.0f, 1200.0f}, .pitch = -0.05f};
    const float sx = power_plant_camera(&pp, &cam);
    printf("crane at 2 s: camera (%.0f, %.0f, %.0f), sx %.3f\n", cam.pos[0], cam.pos[1], cam.pos[2], sx);
    assert(fabsf(sx - PP_CAMERA_SX) < 1e-3f && cam.pos[0] < -1700.0f && cam.pos[2] > 1500.0f);
    assert(awake_decor(44800, 45800) == 0);
    for (int f = 0; f < 125; f++) step(0);  /* past tA + 4 */
    assert(awake_decor(44800, 45800) == 18 && pp.lamps_on && pp.message == 2);
    assert(power_plant_locks_input(&pp));
    for (int f = 0; f < 245; f++) step(0);  /* past tA + 8 */
    assert(!power_plant_locks_input(&pp) && decor(44800, 45800) == 0 && !pp.lamps_on);
    assert(lights.on[pp.light_area[0]] == 1 && pp.state[0] == PP_BATTLE);

    /* The three sets, killed as they come: 16 spawns, then the exit opens and QUICK CLEAR plays. */
    int spawned = 0;
    for (int f = 0; f < 60 * 25 && pp.state[0] == PP_BATTLE; f++) spawned += step(1);
    printf("room 1: %d spawns, cleared %d after %.1f s\n", spawned, pp.state[0] == PP_CLEARED, pp.elapsed);
    assert(spawned == 16 && pp.state[0] == PP_CLEARED && pp.doors[0][1].open && !pp.doors[0][0].open);
    assert(power_plant_take_reward(&pp) == 1 && !lights.suspended && pp.room < 0);

    /* A restart: the cleared room keeps its doors and stays without its decor. */
    player_add_event(&player, PEV_RESPAWN, player.y, player.z, 0.0f);
    step(0);
    assert(pp.state[0] == PP_CLEARED && pp.doors[0][1].open && decor(44800, 45800) == 0);

    /* Room 2: start it, then restart mid-battle: it arms again with its entry open and the decor back. */
    player.y = 79000.0f;
    player.z = 5824.0f;
    step(0);
    assert(pp.room == 1 && !pp.doors[1][0].open);
    while (pp.state[1] != PP_BATTLE) step(0);
    assert(decor(79400, 80000) == 0);
    for (int f = 0; f < 90; f++) step(0);
    int generators = 0;
    for (int i = 0; i < enemies.count; i++) generators += enemies.e[i].alive && enemies.e[i].type == ENEMY_ZK18 &&
                                                          enemies.e[i].spawned;
    assert(generators == 1);
    player.y = 78078.47f;  /* restart 6 */
    player_add_event(&player, PEV_RESPAWN, player.y, player.z, 0.0f);
    step(0);
    assert(pp.room < 0 && pp.state[1] == PP_ARMED && pp.doors[1][0].open && !lights.suspended);
    assert(decor(79400, 80000) == 12);
    for (int i = 0; i < enemies.count; i++) assert(!(enemies.e[i].alive && enemies.e[i].spawned));

    /* SubSeq_WatariGlassBreak_Set: the panes until the break, the shards hidden until then, flying, then gone. */
    int panes = -1, near = 0, far = 0, flat_near = -1;
    for (uint32_t m = 0; m < level.mover_count; m++) {
        const char *name = level.movers[m].name;
        if (!strcmp(name, "WatariGlass")) panes = (int)m;
        near += !strncmp(name, "WatariNear ", 11);
        far += !strncmp(name, "WatariFar ", 10);
        if (!strcmp(name, "WatariNear 0 0 0")) flat_near = (int)m;
    }
    printf("glass movers: near %d, far %d\n", near, far);
    assert(panes >= 0 && flat_near >= 0 && near > 1 && far > 1 && near + far <= 100);
    PowerPlantCameo glass = {.break_t = -1.0f};
    power_plant_glass(&level, &glass);
    assert(!level.mover_state[panes].destroyed && !level.mover_state[panes].hidden);
    assert(level.mover_state[flat_near].hidden && !level.mover_state[flat_near].destroyed);
    glass.break_t = BRAND_FADE + 1.0f;
    power_plant_glass(&level, &glass);
    assert(level.mover_state[panes].destroyed && !level.mover_state[flat_near].hidden);
    const float *o = level.mover_state[flat_near].offset;
    float want[3];
    pp_glass_track(pp_glass_near, 4, 1.0f, want);
    assert(fabsf(o[0] - want[0]) < 0.01f && fabsf(o[2] - want[2]) < 0.01f && o[0] < -1700.0f && o[2] < -1700.0f);
    for (uint32_t m = 0; m < level.mover_count; m++)  /* every rotated shard moves the same distance */
        if (!strncmp(level.movers[m].name, "WatariNear ", 11)) {
            const float *v = level.mover_state[m].offset;
            assert(fabsf(sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) -
                         sqrtf(want[0] * want[0] + want[1] * want[1] + want[2] * want[2])) < 0.5f);
        }
    glass.break_t = BRAND_FADE + 1.6f;  /* the near Matinee (1.55 s) has completed, the far one (1.9 s) not */
    power_plant_glass(&level, &glass);
    assert(level.mover_state[flat_near].destroyed);
    for (uint32_t m = 0; m < level.mover_count; m++)
        if (!strncmp(level.movers[m].name, "WatariFar ", 10)) assert(!level.mover_state[m].destroyed);
    glass.break_t = BRAND_FADE + 2.0f;
    power_plant_glass(&level, &glass);
    for (uint32_t m = 0; m < level.mover_count; m++)
        if (!strncmp(level.movers[m].name, "Watari", 6)) assert(level.mover_state[m].destroyed);

    map_lights_free(&lights);
    player_free(&player);
    free(placed);
    level_free(&level);
    character_free(&zk16);
    character_free(&zk01);
    character_free(&zk18);
    printf("power plant rooms ok\n");
    return 0;
}
