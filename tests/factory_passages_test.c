#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "absorb_fx.h"
#include "enemy_fx.h"
#include "factory.h"
#include "factory_intro.h"
#include "zk23_container.h"
#include "material_fx.h"
#include "stage_package.h"
#include "stage_dialogue.h"

static void factory_opening(const char *dir) {
    char path[512], error[256];
    Character screen;
    snprintf(path, sizeof(path), "%s/gm52.bin", dir);
    assert(character_load(&screen, path, error, sizeof(error)) == 0);
    assert(character_has_flag(&screen, BATCH_ALPHA));
    snprintf(path, sizeof(path), "%s/dialogue.bin", dir);
    StageDialogue dialogue;
    assert(stage_dialogue_load(&dialogue, path) == 0);
    const int opening = dialogue_index(&dialogue, 0);
    assert(opening >= 0);
    StageDialogueRun run;
    stage_dialogue_reset(&run, &dialogue, NULL, NULL);
    const DialogueMessage *message = &dialogue.messages[opening];
    assert(message->kind == DIALOGUE_SCRIPTED);
    assert(dialogue.pages[message->first].text[0] && dialogue.pages[message->first].cue[0]);

    FactoryIntro intro;
    factory_intro_reset(&intro, 0);
    factory_intro_update(&intro, 2.0f, &run, NULL, 0.1f);
    assert(run.wait[opening] < 0.0f && !factory_intro_actors(&intro));

    factory_intro_reset(&intro, 1);
    AnimLayer layer;
    float model[12];
    assert(factory_intro_prop(&intro, FACTORY_INTRO_SCREEN, &screen, &layer, model));
    const float open_height = model[8];
    factory_intro_update(&intro, 0.9f, &run, NULL, 0.1f);
    assert(run.wait[opening] < 0.0f);
    factory_intro_update(&intro, 1.0f, &run, NULL, 0.1f);
    assert(run.wait[opening] >= 0.0f);
    {
        assert(factory_intro_prop(&intro, FACTORY_INTRO_SCREEN, &screen, &layer, model));
        Camera camera = {0};
        View view;
        const float sx = factory_intro_camera(&intro, &camera, VIEW_SX);
        camera_view_fov(&camera, &view, sx);
        float skin[128][12];
        LevelVertex *verts = malloc(screen.vertex_count * sizeof(*verts));
        assert(verts);
        character_pose(&screen, NULL, &layer, 1, NULL, 0, 0, skin);
        character_skin(&screen, (const float (*)[12])skin, model, NULL, verts);
        float left = VIEW_W, right = 0;
        for (unsigned i = 0; i < screen.vertex_count; i++) {
            float xy[2];
            assert(absorb_project(&view, &camera, verts[i].pos, xy));
            left = fminf(left, xy[0]);
            right = fmaxf(right, xy[0]);
        }
        /* Visible edges at approximately x=421 and 558 in the 640-pixel reference close-up. */
        assert(fabsf(left * 640 / VIEW_W - 421) < 5 && fabsf(right * 640 / VIEW_W - 558) < 5);
        free(verts);
    }
    factory_intro_update(&intro, 5.15f, &run, NULL, 0.1f);
    assert(factory_intro_prop(&intro, FACTORY_INTRO_SCREEN, &screen, &layer, model));
    assert(layer.clip == character_clip(&screen, "Gm52_Close") && model[8] < 0.6f * open_height);
    factory_intro_update(&intro, 5.5f, &run, NULL, 0.1f);
    assert(!factory_intro_prop(&intro, FACTORY_INTRO_SCREEN, &screen, &layer, model));
    factory_intro_update(&intro, 8.5f, &run, NULL, 0.1f);
    factory_intro_update(&intro, 9.5f, &run, NULL, 1.0f);
    assert(!factory_intro_actors(&intro) && factory_intro_fade(&intro) == 1.0f && run.wait[opening] < 0.0f);
    factory_intro_update(&intro, 11.0f, &run, NULL, 1.5f);
    assert(!intro.active && factory_intro_fade(&intro) == 0.0f);

    factory_intro_reset(&intro, 1);
    assert(factory_intro_skip(&intro, &run, NULL));
    factory_intro_update(&intro, 2.0f, &run, NULL, 0.31f);
    assert(run.wait[opening] < 0.0f && !factory_intro_actors(&intro));
    factory_intro_update(&intro, 3.2f, &run, NULL, 1.2f);
    assert(!intro.active);

    character_free(&screen);
    stage_dialogue_free(&dialogue);
}

static void factory_opening_drone(const char *path) {
    char error[256];
    Character drone;
    assert(character_load(&drone, path, error, sizeof(error)) == 0);

    FactoryIntro intro;
    factory_intro_reset(&intro, 1);
    const float clock[] = {4.0f, 5.74f, 7.0f};
    float lens[3][3], exhaust[3][3], center[3][3], skin[128][12];
    for (int i = 0; i < 3; i++) {
        float frame[12];
        AnimLayer layer;
        intro.time = clock[i];
        assert(factory_intro_prop(&intro, FACTORY_INTRO_DRONE, &drone, &layer, frame));
        character_pose(&drone, NULL, &layer, 1, NULL, 0, 0, skin);
        assert(character_socket(&drone, "screen", (const float (*)[12])skin, frame, lens[i]));
        assert(character_socket(&drone, "L_UFire", (const float (*)[12])skin, frame, exhaust[i]));
        memcpy(center[i], frame + 9, sizeof(center[i]));
    }
    assert(lens[0][1] < center[0][1] - 40 && exhaust[0][1] > center[0][1] + 25);
    assert(lens[1][0] < center[1][0] - 40);  /* the lens turns through the view, not away from it */
    assert(lens[2][1] > center[2][1] + 40 && exhaust[2][1] < center[2][1] - 25);
    assert(center[2][1] > center[0][1] + 400);
    character_free(&drone);
}

static void shutter_collision(const char *dir, Level *level, float dt) {
    char path[512], error[256];
    Character models[2];
    for (int i = 0; i < 2; i++) {
        snprintf(path, sizeof(path), "%s/gm53%c.bin", dir, 'a' + i);
        assert(character_load(&models[i], path, error, sizeof(error)) == 0);
    }
    Factory factory;
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    assert(factory_load(&factory, path, &models[0], &models[1]));
    for (int door = 0; door < factory.door_count; door++) {
        factory_reset(&factory);
        FactoryDoor *d = &factory.doors[door];
        const Character *model = &models[d->model];
        LevelVertex *vertices = malloc(model->vertex_count * sizeof(*vertices));
        assert(vertices);
        Player player;
        player_init(&player, level, NULL, 0);
        player.respawn_pending = 0;
        player.y = d->pos[1] - 200;
        player.z = d->pos[2];
        player.event_count = 0;
        Crates crates = {0};
        FactorySwitch *sw = &factory.switches[d->switch_index];
        const float extra[2][4] = {{31090, 2745, 31220, 3330}, {33296, 2745, 33426, 3330}};
        sw->on = 1;
        for (int frame = 0; frame < (int)(4 / dt); frame++) {
            factory_update(&factory, &player, &crates, NULL, level, NULL, extra, 2, dt);
            float time, transform[12];
            assert(factory_door_model_pose(&factory, d->pos[1], d->model, &time, transform));
            const AnimLayer layer = {0, time, 0};
            float skin[128][12];
            character_pose(model, NULL, &layer, 1, NULL, 0, 0, skin);
            character_skin(model, (const float (*)[12])skin, transform, NULL, vertices);
            float box[4] = {1e30f, 1e30f, -1e30f, -1e30f};
            for (uint32_t v = 0; v < model->vertex_count; v++) {
                box[0] = fminf(box[0], vertices[v].pos[1]);
                box[1] = fminf(box[1], vertices[v].pos[2]);
                box[2] = fmaxf(box[2], vertices[v].pos[1]);
                box[3] = fmaxf(box[3], vertices[v].pos[2]);
            }
            int found = 0;
            for (int wall = 0; wall < crates.wall_count; wall++) {
                const float *b = crates.walls[wall];
                if (fabsf(b[0] - box[0]) > .1f || fabsf(b[2] - box[2]) > .1f) continue;
                if (fabsf(b[1] - box[1]) > .1f || fabsf(b[3] - box[3]) > .1f)
                    fprintf(stderr, "Factory door %d at %.3f: rendered z %.1f..%.1f, collision %.1f..%.1f\n",
                            door, time, box[1], box[3], b[1], b[3]);
                assert(fabsf(b[1] - box[1]) < .1f && fabsf(b[3] - box[3]) < .1f);
                found = 1;
            }
            assert(found);
        }
        assert(!sw->on && d->state == FDOOR_CLOSED);
        free(vertices);
        player_free(&player);
    }
    for (int i = 0; i < 2; i++) character_free(&models[i]);
}

static void wave_drops(const char *dir, Level *level, float dt) {
    const int types[] = {ENEMY_ZK01, ENEMY_ZK04, ENEMY_ZK16, ENEMY_ZK24, ENEMY_ZK28};
    const char *names[] = {"zk01", "zk04", "zk16", "zk24", "zk28"};
    Character models[5];
    const Character *by_type[ENEMY_TYPES] = {0};
    char path[512], error[256];
    for (int k = 0; k < 5; k++) {
        snprintf(path, sizeof(path), "%s/../../%s.bin", dir, names[k]);
        assert(character_load(&models[k], path, error, sizeof(error)) == 0);
        by_type[types[k]] = &models[k];
    }
    Factory factory;
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    assert(factory_load(&factory, path, NULL, NULL));
    Player player;
    player_init(&player, level, NULL, 0);
    player.respawn_pending = 0;
    player.y = 24156.55f;
    player.z = BS19_Z;
    static Enemies enemies;
    for (int w = 0; w < factory.wave_count; w++) for (int k = 0; k < factory.waves[w].count; k++) {
        enemies_init_stage(&enemies, level, by_type, NULL, 0);
        const int id = factory_boot_enemy(&enemies, &player, level, &factory.waves[w].spawns[k], BS19_Z);
        assert(id >= 0);
        int reached_floor = 0;
        for (int frame = 0; frame < (int)(3 / dt); frame++) {
            enemies_update(&enemies, &player, level, &player.grid, dt);
            float box[4];
            enemy_collision_box(&enemies.e[id], box);
            if (box[1] <= BS19_Z + 1) reached_floor = 1;
        }
        if (!reached_floor)
            fprintf(stderr, "Factory wave %d spawn %d at %.0f Hz stayed at z %.1f\n",
                    w, k, 1 / dt, enemies.e[id].z);
        assert(reached_floor);
    }
    enemies_init_stage(&enemies, level, by_type, NULL, 0);
    FactorySpawn ground_spawn = factory.waves[1].spawns[0];
    assert(ground_spawn.type == ENEMY_ZK28);
    ground_spawn.pos[1] = BS19_Z + 40;
    const int id = factory_boot_enemy(&enemies, &player, level, &ground_spawn, BS19_Z);
    assert(id >= 0);
    for (int frame = 0; frame < (int)(3 / dt) && !enemies.e[id].settled; frame++)
        enemies_update(&enemies, &player, level, &player.grid, dt);
    float box[4];
    enemy_collision_box(&enemies.e[id], box);
    if (!enemies.e[id].settled || fabsf(box[1] - BS19_Z) >= 1)
        fprintf(stderr, "Factory ground wheel at %.0f Hz: feet %.1f settled %d appear %.2f\n",
                1 / dt, box[1], enemies.e[id].settled, enemies.e[id].appear);
    assert(enemies.e[id].settled && fabsf(box[1] - BS19_Z) < 1);
    player_free(&player);
    for (int k = 0; k < 5; k++) character_free(&models[k]);
}

/* M.O.M.'s tower: the console and the window's pivot face Beck, the pillar's foot stands on the floor. */
static void bs19_tower(const char *dir) {
    char path[512], error[256];
    snprintf(path, sizeof(path), "%s/bs19.bin", dir);
    static Character tower;
    assert(character_load(&tower, path, error, sizeof(error)) == 0);
    Factory f = {.bs19 = {.visible = 1, .clip = BS19_CLIP_STAY}};
    const char *clip;
    float time, model[12], skin[32][12], at[3];
    int loop;
    assert(tower.bone_count <= 32 && factory_bs19_pose(&f, BS19_Y, &clip, &time, &loop, model));
    const AnimLayer layer = {character_clip(&tower, clip), time, loop};
    character_pose(&tower, NULL, &layer, 1, NULL, 0, 0, skin);
    assert(character_socket(&tower, "Eye", (const float (*)[12])skin, model, at));
    assert(at[1] < BS19_Y - 100 && at[0] < 0);
    const float yaw = atan2f(at[0], BS19_Y - at[1]) + BS19_SCREEN_YAW * -.017453293f + 3.14159265f;
    assert(fabsf(yaw) < .03f);
    LevelVertex *vertices = malloc(tower.vertex_count * sizeof(*vertices));
    character_skin(&tower, (const float (*)[12])skin, model, NULL, vertices);
    float lowest = 1e9f;
    for (uint32_t i = 0; i < tower.vertex_count; i++) lowest = fminf(lowest, vertices[i].pos[2]);
    assert(lowest > BS19_Z && lowest < BS19_Z + 10);
    free(vertices);
    character_free(&tower);
}

static void bs19_shutter_cycle(const char *dir, Level *level, float dt) {
    char path[512];
    Factory f;
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    assert(factory_load(&f, path, NULL, NULL));
    Player p;
    player_init(&p, level, NULL, 0);
    p.respawn_pending = 0;
    p.y = bs19_triggers[0][0], p.z = BS19_Z;
    float walls[2][4];
    factory_bs19_update(&f, &p, NULL, level, NULL, walls, 2, dt);
    assert(f.bs19.step == BS19_WAIT);
    p.y = bs19_triggers[1][0];
    factory_bs19_update(&f, &p, NULL, level, NULL, walls, 2, dt);
    assert(f.bs19.step == BS19_BATTLE);

    p.y = BS19_Y - 270.0f;
    p.z = BS19_Z + BS19_CYLINDER_Z - 64.0f;
    const int health = p.health;
    p.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .dir = 1, .life = 1,
        .previous_y = BS19_Y - 250.0f, .pos = {level->plane_x, BS19_Y - 190.0f, p.z + 125.0f}};
    p.shots[0].previous_z = p.shots[0].pos[2];
    factory_bs19_update(&f, &p, NULL, level, NULL, walls, 2, dt);
    assert(p.shots[0].boss_hit && f.bs19.weaken == 0.0f && p.health == health);
    for (int i = 0; i < (int)(3.0f / dt) && !f.bs19.hittable; i++)
        factory_bs19_update(&f, &p, NULL, level, NULL, walls, 2, dt);
    assert(f.bs19.hittable && p.health == health - BS19_CONTACT_DAMAGE);

    p.y = BS19_Y - 350.0f;
    p.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .dir = 1, .life = 1,
        .previous_y = BS19_Y - 300.0f, .pos = {level->plane_x, BS19_Y - 230.0f, BS19_Z + BS19_CYLINDER_Z}};
    p.shots[0].previous_z = p.shots[0].pos[2];
    factory_bs19_update(&f, &p, NULL, level, NULL, walls, 2, dt);
    assert(f.bs19.weaken > 0.0f && f.bs19.window_damage > 0.0f);
    for (int i = 0; i < (int)(.6f / dt); i++) factory_bs19_update(&f, &p, NULL, level, NULL, walls, 2, dt);
    assert(f.bs19.window_damage == 0.0f);

    static Enemies no_enemies;
    player_set_character(&p, PLAYER_RAY);
    p.weapon = PLAYER_WEAPON_AVIATOR;
    p.search = 1;
    factory_bs19_hits(&f, &p, NULL);
    enemies_update(&no_enemies, &p, level, &p.grid, 0);
    assert(p.target == PLAYER_TARGET_SHUTTER + 1 && p.target_pos[0] == BS19_Y);
    p.tick += 2;
    f.bs19.hittable = 0;
    factory_bs19_hits(&f, &p, NULL);
    enemies_update(&no_enemies, &p, level, &p.grid, 0);
    assert(p.target == 0);
    player_free(&p);
}

static void midboss_doors(const char *dir, Level *level, float dt) {
    char path[512];
    Factory factory;
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    assert(factory_load(&factory, path, NULL, NULL));
    Player player;
    player_init(&player, level, NULL, 0);
    player.respawn_pending = 0;
    player.event_count = 0;
    BossMidRoom room;
    factory_bs18_room(&room, &player.grid, level);
    TutorialBoss boss;
    tutorial_boss_init(&boss, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player);
    tutorial_boss_mid_init(&boss, &room);
    player.y = room.open_trigger[0];
    player.z = 2752;
    assert(room.floor < player.z - 300);
    Crates crates = {0};
    for (int phase = 0; phase < 3; phase++) {
        if (phase == 1) player.y = room.start_triggers[0][0];
        if (phase == 2) boss_step(&boss, BOSS_MID_EXPLODE);
        for (int frame = 0; frame < (int)(3 / dt); frame++)
            tutorial_boss_update(&boss, NULL, &player, NULL, &player.grid, NULL, 1, 0, dt);
        float walls[CRATE_WALLS][4];
        const int count = tutorial_boss_wall_list(&boss, walls);
        factory_update(&factory, &player, &crates, NULL, level, NULL, (const float (*)[4])walls, count, 0);
        for (int door = 0; door < 2; door++) {
            float time, model[12];
            assert(factory_gm38_door_pose(&factory, &boss, room.door_y[door], door, &time, model));
            assert(fabsf(model[11] - 2752) < 1);
            const float target = room.door_y[door] + 150;
            const float stop = collide_sweep(&player.grid, level, 2752 + 36, 2752 + 127,
                                             room.door_y[door] - 150, target);
            const int open = phase == 0 ? door == 0 : phase == 2 && door == 1;
            assert((stop >= target - .1f) == open);
            assert((time >= boss.door_len - .001f) == open);
        }
    }
    player_free(&player);
}

static void pipe_platforms(Level *level, const Character *beck, float dt) {
    const float routes[][5] = {
        {28376.40f, 1280, 28210, 1216, -1},
        {28250.23f, 2304, 28400, 2240, 1},
        {40600, 2944, 41120, 2880, 1},
    };
    for (unsigned route = 0; route < sizeof(routes) / sizeof(*routes); route++) {
        const float *r = routes[route];
        Player player;
        player_init(&player, level, beck, 0);
        player.respawn_pending = 0;
        player.y = player.previous_y = r[0];
        player.z = player.previous_z = r[1];
        player.grounded = 0;
        for (int frame = 0; frame < (int)(1 / dt); frame++)
            player_update(&player, level, beck, &(PlayerInput){0}, dt);
        if (!player.grounded || fabsf(player.z - r[3]) >= 1)
            fprintf(stderr, "Factory pipe %u at %.0f Hz: landed at %.1f instead of %.1f\n",
                    route, 1 / dt, player.z, r[3]);
        assert(player.grounded && fabsf(player.z - r[3]) < 1);
        for (int frame = 0; frame < (int)(3 / dt) && (r[2] - player.y) * r[4] > 0; frame++) {
            player_update(&player, level, beck, &(PlayerInput){.move=r[4]}, dt);
            assert(player.z >= (route == 2 && player.y > 40960 ? 2752 : r[3]) - 1);
        }
        assert((player.y - r[2]) * r[4] >= 0);
        assert(player.health == PLAYER_MAX_HEALTH && player.dead_time <= 0);
        player_free(&player);
    }
}

static void sniper_switch(const char *dir, Level *level, float dt) {
    Character models[2];
    char path[512], error[256];
    Crates crates = {0};
    for (int i = 0; i < 2; i++) {
        snprintf(path, sizeof(path), "%s/crates%d.bin", dir, i + 1);
        assert(!character_load(&models[i], path, error, sizeof(error)));
        assert(i ? crates_add_kind(&crates, &models[i]) >= 0 : !crates_init(&crates, &models[i]));
    }
    Factory factory;
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    assert(factory_load(&factory, path, NULL, NULL));
    factory_bind(&factory, &crates);
    FactoryDoor *door = NULL;
    for (int i = 0; i < factory.door_count; i++)
        if (factory.doors[i].pos[1] > 28000 && factory.doors[i].pos[1] < 29000) door = &factory.doors[i];
    assert(door);
    FactorySwitch *sw = &factory.switches[door->switch_index];
    assert(sw->crate >= 0);
    const Crate *crate = &crates.c[sw->crate];
    const CrateKind *kind = &crates.kinds[crate->kind];
    Player player;
    player_init(&player, level, NULL, 0);
    player.respawn_pending = 0;
    player.y = 28589.95f;
    player.z = 2752;
    crates_attach(&crates, &player.grid);
    player.shots[0] = (Shot){.active=1, .kind=SHOT_RICOCHET, .dir=-1, .life=2,
        .pos={level->plane_x, crate->y + kind->half_width + 64, crate->z + (kind->bottom + kind->top) * .5f},
        .vel={-4000, 0}};
    int switched = 0, opening = 0;
    for (int frame = 0; frame < (int)(.9f / dt); frame++) {
        player_update(&player, level, NULL, &(PlayerInput){0}, dt);
        crates_update(&crates, &player, level, dt);
        factory_update(&factory, &player, &crates, NULL, level, NULL, NULL, 0, dt);
        switched |= !!(factory.events & FACTORY_EV_SWITCH);
        opening |= door->state == FDOOR_OPENING && door->t > 0;
    }
    assert(switched && opening);
    player_free(&player);
    for (int i = 0; i < 2; i++) character_free(&models[i]);
}

static void box_to_platform(Level *level, const Character *beck, float dt) {
    int hook = -1;
    for (uint32_t i = 0; i < level->volume_count; i++)
        if (level->volumes[i].type == VOLUME_HANG && fabsf(level->volumes[i].box[0] - 17525.05f) < .1f &&
            fabsf(level->volumes[i].box[1] - 2555.37f) < .1f) hook = (int)i;
    assert(hook >= 0);
    Player player;
    player_init(&player, level, beck, 0);
    player.respawn_pending = 0;
    player.kill_floor_damage = stage_kill_floor_damage(STAGE_ROBOT_FACTORY);
    player.y = player.previous_y = 17598.97f;
    player.z = player.previous_z = 1856;
    player.grounded = 1;
    const float box_pos[1][3] = {{0, 17568.5f, 1664}};
    Crates crates = {0};
    crates_setup(&crates, 96, 0, 192, 0, 3, 0, box_pos, 1);
    crates_attach(&crates, &player.grid);
    int reached = 0;
    for (int frame = 0; frame < (int)(8 / dt) && player.dead_time <= 0; frame++) {
        const PlayerInput input = {.move = -1, .climb = 1, .jump_pressed = player.grounded, .jump_held = 1};
        player_update(&player, level, beck, &input, dt);
        assert(player.noclip == 0 && !player.unlimited_life);
        if (player.grounded && player.y < 17408 && player.z >= 2175.5f) {
            reached = 1;
            break;
        }
    }
    if (!reached)
        fprintf(stderr, "Factory box route at %.0f Hz: y %.1f z %.1f, health %d, dead %.2f, hang %d\n",
                1 / dt, player.y, player.z, player.health, player.dead_time, player.hang);
    assert(reached && player.health > 0);
    const int platform_health = player.health;
    for (int frame = 0; frame < (int)(4 / dt) && player.dead_time <= 0 && player.hook != hook; frame++) {
        const PlayerInput input = {.move = 1, .jump_pressed = player.grounded, .jump_held = 1};
        player_update(&player, level, beck, &input, dt);
    }
    if (player.hook != hook)
        fprintf(stderr, "Factory hook at %.0f Hz: y %.1f z %.1f, health %d, hang %d\n",
                1 / dt, player.y, player.z, player.health, player.hang);
    assert(player.hook == hook && player.hang == HANG_HOOK);
    reached = 0;
    for (int frame = 0; frame < (int)(4 / dt) && player.dead_time <= 0; frame++) {
        const PlayerInput input = {.move = 1, .climb = 1, .jump_pressed = frame == 0, .jump_held = 1};
        player_update(&player, level, beck, &input, dt);
        assert(player.noclip == 0 && !player.unlimited_life);
        if (player.grounded && player.y > 17832 && player.z >= 2623.5f) {
            reached = 1;
            break;
        }
    }
    if (!reached)
        fprintf(stderr, "Factory hook-to-walkway at %.0f Hz: y %.1f z %.1f, health %d, hang %d\n",
                1 / dt, player.y, player.z, player.health, player.hang);
    assert(reached && player.health > 0);
    assert(player.health == platform_health);
    player_free(&player);
}

static void conveyor_ledge(Level *level, const Character *beck, float dt, int aviator) {
    Player player;
    player_init(&player, level, beck, 0);
    player.respawn_pending = 0;
    player.kill_floor_damage = stage_kill_floor_damage(STAGE_ROBOT_FACTORY);
    player.y = player.previous_y = 18782;
    player.z = player.previous_z = 896;
    player.grounded = 1;
    if (aviator) {
        player.weapons |= 1u << PLAYER_WEAPON_AVIATOR;
        assert(player_select_weapon(&player, PLAYER_WEAPON_AVIATOR));
    }
    const float box_pos[1][3] = {{0, 18770, 704}};
    Crates crates = {0};
    crates_setup(&crates, 96, 0, 192, 0, 3, 0, box_pos, 1);
    crates_attach(&crates, &player.grid);
    int passed = 0;
    float peak = player.z;
    for (int frame = 0; frame < (int)(1.6f / dt); frame++) {
        const PlayerInput input = {.move = player.z > 960, .jump_pressed = frame == 0,
                                   .jump_held = frame * dt < .7f,
                                   .shoot_held = aviator};
        player_update(&player, level, beck, &input, dt);
        peak = fmaxf(peak, player.z);
        assert(player.hang != HANG_HOLD || fabsf(player.ledge_z - 1138) >= 1);
        if (player.y > 18907 && player.z >= 1137) {
            passed = 1;
            break;
        }
    }
    if (passed != aviator)
        fprintf(stderr, "Factory conveyor ledge at %.0f Hz (Aviator %d): y %.1f z %.1f peak %.1f\n",
                1 / dt, aviator, player.y, player.z, peak);
    assert(passed == aviator);
    player_free(&player);
}

static void generated_robots(const char *dir, Level *level, float dt) {
    char path[512], error[256];
    Character model;
    snprintf(path, sizeof(path), "%s/../../zk24.bin", dir);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    const Character *by_type[ENEMY_TYPES] = {[ENEMY_ZK24] = &model};
    static Enemies enemies;
    enemies_init_stage(&enemies, level, by_type, NULL, 0);
    Factory factory;
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    assert(factory_load(&factory, path, NULL, NULL));
    Player player;
    player_init(&player, level, NULL, 0);
    player.respawn_pending = 0;
    player.y = 52000;
    player.z = 3000;
    int passed_middle = 0, reached_lower = 0;
    for (int frame = 0; frame < (int)(12 / dt); frame++) {
        factory_update(&factory, &player, NULL, &enemies, level, NULL, NULL, 0, dt);
        const Enemy *first = &enemies.e[0];
        const float y = first->y;
        float box[4];
        enemy_collision_box(first, box);
        const int on_middle = first->grounded && y > 52400 && y < 52700 && fabsf(box[1] - 1536) < 1;
        enemies_update(&enemies, &player, level, &player.grid, dt);
        if (enemies.count) {
            if (on_middle) {
                assert(fabsf(first->y - y - (first->vy - 300) * dt) < .02f);
                passed_middle = 1;
            }
            enemy_collision_box(first, box);
            if (first->grounded && first->y < 52096 && box[1] <= 1281) reached_lower = 1;
        }
    }
    if (!passed_middle || !reached_lower || enemies.count != 5)
        fprintf(stderr, "Factory robots at %.0f Hz: middle %d lower %d count %d first y %.1f z %.1f grounded %d vz %.1f\n",
                1 / dt, passed_middle, reached_lower, enemies.count, enemies.e[0].y, enemies.e[0].z,
                enemies.e[0].grounded, enemies.e[0].vz);
    assert(passed_middle && reached_lower && enemies.count == 5);
    assert(fabsf(enemies.e[0].y - enemies.e[4].y) > 400);
    player_free(&player);
    character_free(&model);
}

static void generated_boxes(const char *dir, Level *level, float dt) {
    char path[512], error[256];
    Character model;
    snprintf(path, sizeof(path), "%s/crates0.bin", dir);
    assert(!character_load(&model, path, error, sizeof(error)));
    Crates crates;
    assert(!crates_init(&crates, &model));
    Factory factory;
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    assert(factory_load(&factory, path, NULL, NULL));
    Player player;
    player_init(&player, level, NULL, 0);
    player.respawn_pending = 0;
    player.y = 18781;
    player.z = 704;
    crates_attach(&crates, &player.grid);
    int passed = 0, destroyed_at_field[2] = {0}, carried[2] = {0};
    for (int frame = 0; frame < (int)(30 / dt); frame++) {
        int sample = -1, upper = 0;
        float before = 0;
        for (int i = crates.placed; i < crates.count; i++) {
            const Crate *c = &crates.c[i];
            const float bottom = c->z + crates.kinds[c->kind].bottom;
            if (c->alive && c->grounded && c->y > 17800 && c->y < 18000 &&
                (fabsf(bottom - 704) < 1 || fabsf(bottom - 1664) < 1)) {
                sample = i;
                before = c->y;
                upper = bottom > 1000;
                break;
            }
        }
        crates_update(&crates, &player, level, dt);
        for (int i = 0; i < crates.event_count; i++) {
            const CrateEvent *e = &crates.events[i];
            if (e->type != CEV_BREAK || e->crate < crates.placed) continue;
            if (e->pos[1] > 18650 && e->pos[1] < 18816 &&
                e->pos[2] > 704 && e->pos[2] < 960) destroyed_at_field[0] = 1;
            if (e->pos[1] > 17472 && e->pos[1] < 17638 &&
                e->pos[2] > 1664 && e->pos[2] < 2163) destroyed_at_field[1] = 1;
        }
        factory_update(&factory, &player, &crates, NULL, level, NULL, NULL, 0, dt);
        if (sample >= 0) {
            const float step = crates.c[sample].y - before;
            assert(fabsf(step - (upper ? -150 : 150) * dt) < .02f);
            carried[upper] = 1;
        }
        for (int i = crates.placed; i < crates.count; i++) {
            const Crate *c = &crates.c[i];
            const CrateKind *k = &crates.kinds[c->kind];
            if (c->alive && c->grounded && fabsf(c->y - player.y) < 100 &&
                fabsf(c->z + k->bottom - 704) < 1) passed = 1;
        }
    }
    if (!passed || !destroyed_at_field[0] || !destroyed_at_field[1]) {
        fprintf(stderr, "Factory boxes at %.0f Hz: reached conveyor end %d, broke at lower/upper field %d/%d\n",
                1 / dt, passed, destroyed_at_field[0], destroyed_at_field[1]);
        fprintf(stderr, "  kind: half %.1f bottom %.1f top %.1f\n",
                crates.kinds[0].half_width, crates.kinds[0].bottom, crates.kinds[0].top);
        for (int i = crates.placed; i < crates.count; i++)
            fprintf(stderr, "  crate %d: alive %d grounded %d y %.1f z %.1f\n",
                    i, crates.c[i].alive, crates.c[i].grounded, crates.c[i].y, crates.c[i].z);
    }
    assert(passed && carried[0] && carried[1] && destroyed_at_field[0] && destroyed_at_field[1]);
    player_free(&player);
    character_free(&model);
}

static void pyro_laser_timeout(const char *dir, const Level *level, float dt) {
    char path[512];
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    Factory f;
    assert(factory_load(&f, path, NULL, NULL));
    Player p = {0};
    int tested = 0;
    for (int k = 0; k < f.net_count; k++) {
        const int sw = f.nets[k].switch_index;
        assert(sw >= 0);
        FactorySwitch *s = &f.switches[sw];
        if (!s->timeout) continue;
        s->on = 1;
        for (int frame = 1; frame <= (int)(4.0f / dt) + 1; frame++) {
            factory_update(&f, &p, NULL, NULL, level, NULL, NULL, 0, dt);
            const float elapsed = frame * dt;
            if (elapsed < 4.0f - dt) assert(!factory_net_burning(&f, k));
            if (elapsed > 4.0f) assert(factory_net_burning(&f, k));
        }
        tested++;
    }
    assert(tested == 4);
}

static void pyro_switch_walkway(const char *dir, const Level *level, const Character *beck, float dt) {
    char path[512], error[256];
    Character base, switches;
    snprintf(path, sizeof(path), "%s/crates0.bin", dir);
    assert(character_load(&base, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/crates2.bin", dir);
    assert(character_load(&switches, path, error, sizeof(error)) == 0);
    Crates crates;
    Player p;
    assert(crates_init(&crates, &base) == 0);
    assert(crates_add_kind(&crates, &switches) == 1);
    player_init(&p, level, beck, 0);
    p.respawn_pending = 0;
    p.y = p.previous_y = 42075.0f;
    p.z = p.previous_z = 2752.0f;
    p.grounded = 1;
    crates.plane_x = level->plane_x;
    crates_attach(&crates, &p.grid);
    p.shots[0] = (Shot){.active = 1, .kind = SHOT_RICOCHET, .dir = 1, .life = 1,
        .pos = {level->plane_x, 42090.0f, 2800.0f}, .vel = {2000.0f, 0}};
    int switched = 0;
    for (int i = 0; i < (int)(2.0f / dt) && p.y < 42500.0f; i++) {
        player_update(&p, level, beck, &(PlayerInput){.move = 1}, dt);
        crates_update(&crates, &p, level, dt);
        for (int e = 0; e < crates.event_count; e++)
            switched |= crates.events[e].type == CEV_SWITCH;
        assert(p.grounded && fabsf(p.z - 2752.0f) < 1.0f);
    }
    assert(p.y >= 42500.0f && switched);
    player_free(&p);
    character_free(&switches);
    character_free(&base);
}

static void statue_exhibit(const char *dir, Level *level) {
    char path[512], error[256];
    Character models_zk32[2];
    const Character *models[ENEMY_TYPES] = {
        [ENEMY_ZK32] = &models_zk32[0], [ENEMY_ZK32BG] = &models_zk32[1],
    };
    for (int i = 0; i < 2; i++) {
        snprintf(path, sizeof(path), "%s/../../zk32%s.bin", dir, i ? "bg" : "");
        assert(character_load(&models_zk32[i], path, error, sizeof(error)) == 0);
    }
    snprintf(path, sizeof(path), "%s/enemies.bin", dir);
    int count = 0;
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    static Enemies enemies;
    enemies_init_stage(&enemies, level, models, placed, count);
    free(placed);
    assert(enemies.count == 6);
    Enemy *first = NULL;
    int heads = 0;
    for (int i = 0; i < enemies.count; i++) {
        Enemy *e = &enemies.e[i];
        float m[12];
        enemy_model(&enemies, e, m);
        assert(fabsf(m[9] - 160.0f) < 0.01f && m[3] < -0.999f);
        assert(!e->settled);
        if (e->type == ENEMY_ZK32BG) {
            assert(e->story && e->head >= 1 && e->head <= 3);
            heads |= 1 << e->head;
        } else if (e->spawn_y == 7008.0f) first = e;
        const Character *c = models[e->type];
        for (uint32_t j = 0; j < c->section_count; j++)
            if (character_section_visible(&c->sections[j], 0, enemy_body(e)))
                assert(!(c->sections[j].flags & BATCH_BLENDED));
    }
    assert(first && heads == 0xe);
    Player p;
    player_init(&p, level, NULL, 0);
    p.respawn_pending = 0;
    p.y = 6300.0f;
    p.z = 896.0f;
    EffectLibrary library;
    static EffectWorld world;
    static EnemyFx effects;
    const AudioBank bank = {0};
    snprintf(path, sizeof(path), "%s/../../effects.bin", dir);
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    fx_world_init(&world, &library);
    enemy_fx_init(&effects, &library, &bank);
    const int first_index = (int)(first - enemies.e);
    assert(effects.sys_zk32_jet >= 0);
    int crossed_depth = 0, saw_jets = 0, followed = 0;
    float jet_start = 0.0f;
    const float start = first->x;
    for (int i = 0; i < 180 && !first->settled; i++) {
        enemies_update(&enemies, &p, level, &p.grid, 1.0f / 60.0f);
        enemy_fx_update(&effects, &world, NULL, &enemies);
        fx_update(&world, 1.0f / 60.0f);
        crossed_depth |= first->x > 1.0f && first->x < start - 1.0f;
        if (first->state == EST_APPEAR_UP) {
            for (int j = 0; j < 3; j++) assert(fx_alive(&world, effects.zk32_jets[first_index][j]));
            float socket[3];
            assert(enemy_socket(&enemies, first, "Fire_B", socket));
            int attached = 0;
            for (int j = 0; j < FX_MAX_INSTANCES; j++) {
                const FxInstance *in = &world.inst[j];
                attached |= in->alive && in->active && in->system == effects.sys_zk32_jet &&
                    fabsf(in->origin[0] - socket[0]) < 0.01f && fabsf(in->origin[2] - socket[2]) < 0.01f;
            }
            assert(attached);
            if (!saw_jets) jet_start = socket[2];
            saw_jets = 1;
            followed |= fabsf(socket[2] - jet_start) > 100.0f;
        } else {
            for (int j = 0; j < FX_MAX_INSTANCES; j++)
                assert(!world.inst[j].alive || !world.inst[j].active || world.inst[j].system != effects.sys_zk32_jet);
        }
    }
    assert(crossed_depth && saw_jets && followed && first->settled && first->x == 0.0f);
    const Enemy landed = *first;
    for (int i = 0; i < enemies.count; i++)
        if (&enemies.e[i] != first)
            assert(fabsf(enemies.e[i].x - start) < 0.01f && enemies.e[i].state == EST_IDLE);
    for (int i = 0; i < 3; i++) {
        p.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .powered = 1, .swept = 1, .dir = 1,
            .previous_y = first->y - 60.0f, .previous_z = first->z,
            .pos = {level->plane_x, first->y + 60.0f, first->z}, .life = 1};
        enemies_update(&enemies, &p, level, &p.grid, 1.0f / 60.0f);
        assert(first->weak == (i == 2));
    }
    const Character *actor = models[ENEMY_ZK32];
    const int damage = character_clip(actor, "Zk32_Damage");
    const float duration = character_clip_length(actor, damage);
    assert(damage >= 0 && duration > 0.1f && first->state == EST_WEAK && first->to.clip == damage && !first->to.loop);
    assert(!first->head && first->head_debris && enemy_head_opacity(first) == 1.0f);
    int faded_mesh = 0;
    for (uint32_t j = 0; j < actor->section_count; j++) {
        const uint32_t flags = actor->sections[j].flags;
        if ((flags & CHAR_FORM_MASK) == CHAR_FORM(first->head_debris)) {
            assert(CHAR_STEALTH_GROUP(flags) == 1);
            faded_mesh = 1;
        }
    }
    assert(faded_mesh);
    for (int i = 0; i < (int)ceilf(duration * 60.0f); i++)
        enemies_update(&enemies, &p, level, &p.grid, 1.0f / 60.0f);
    assert(first->to.clip == damage && first->to.time >= duration && first->state == EST_WEAK);
    /* On either side of Beck, its combat silhouette still shows part of the face. */
    for (int side = -1; side <= 1; side += 2) {
        *first = landed;
        p.dead_time = 0.0f;
        p.y = first->y + side * 600.0f;
        for (int i = 0; i < 180 && !(first->state == EST_ATTACK && first->facing == side); i++)
            enemies_update(&enemies, &p, level, &p.grid, 1.0f / 60.0f);
        float m[12];
        enemy_model(&enemies, first, m);
        assert(first->state == EST_ATTACK && first->facing == side);
        assert(fabsf(m[3] + 0.34202014f) < 0.01f);
    }
    effects_free(&library);
    player_free(&p);
    character_free(&models_zk32[1]);
    character_free(&models_zk32[0]);
}

static void upper_deck_carrier(const char *dir, Level *level) {
    char path[512], error[256];
    Character zk23, base, cargo;
    snprintf(path, sizeof(path), "%s/../../zk23.bin", dir);
    assert(character_load(&zk23, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/crates0.bin", dir);
    assert(character_load(&base, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/crates7.bin", dir);
    assert(character_load(&cargo, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/enemies.bin", dir);
    int count = 0;
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK23] = &zk23};
    static Enemies enemies;
    Player p;
    Crates crates;
    enemies_init_stage(&enemies, level, models, placed, count);
    assert(crates_init(&crates, &base) == 0);
    assert(crates_add_kind(&crates, &cargo) >= 0);
    player_init(&p, level, NULL, 0);
    p.respawn_pending = 0;
    p.y = 18033.0f, p.z = 704.0f;
    enemies_update(&enemies, &p, level, &p.grid, 1.0f / 60.0f);
    zk23_containers_update(&enemies, &crates, &p.grid, &p);
    int found = 0;
    for (int i = 0; i < enemies.count; i++) {
        const Enemy *e = &enemies.e[i];
        if (!factory_waiting_carrier(e)) continue;
        assert(e->alive && !e->active && e->crate >= 0);
        assert(crates.c[e->crate].alive && crates.c[e->crate].carried);
        found++;
    }
    assert(found == 1);
    player_free(&p);
    free(placed);
    character_free(&cargo);
    character_free(&base);
    character_free(&zk23);
}

static void laser_wall_depth(const char *dir, float plane_x) {
    char path[512];
    snprintf(path, sizeof(path), "%s/factory.bin", dir);
    Factory f;
    assert(factory_load(&f, path, NULL, NULL));
    float lines[FACTORY_NETS * FACTORY_NET_PARTS][2][3];
    const int n = factory_net_lines(&f, lines, FACTORY_NETS * FACTORY_NET_PARTS, plane_x);
    assert(f.net_count == 6 && n == 18);
    for (int i = 0; i < n; i += 3)
        for (int a = 0; a < 3; a++)
            for (int b = a + 1; b < 3; b++)
                for (int end = 0; end < 2; end++)
                    assert(fabsf(lines[i + a][end][0] - lines[i + b][end][0]) > 100.0f);
}

static void laser_radiance(void) {
    Factory f = {.net_count = 1, .net_depth = 1, .switch_count = 1};
    f.nets[0] = (FactoryNet){.switch_index = 0, .count = 2, .parts = {{-200, 0, 200, 0}, {-200, 0, 200, 0}},
                            .depth = {{0, 0}, {120, 120}}};
    static FxVertex a[2048], b[2048];
    FxDraw draw;
    const Camera cam = {.pos = {-800, 0, 0}};
    const View view = {.forward = {1, 0, 0}, .right = {0, 1, 0}, .up = {0, 0, 1}, .sx = 1, .sy = 1};
    const uint32_t count = factory_laser_fx(&f, 0, &view, &cam, 0.0f, a, 2048, &draw);
    assert(count > 0 && draw.count == count && draw.blend == FX_BLEND_ADDITIVE);
    assert(factory_laser_fx(&f, 0, &view, &cam, 0.12f, b, 2048, &draw) == count);
    int animated = 0, independent = 0, emissive = 0;
    for (uint32_t i = 0; i < count / 2; i++) {
        animated |= a[i].pos[2] != b[i].pos[2];
        independent |= a[i].pos[2] != a[i + count / 2].pos[2];
        const uint8_t *color = a[i].color;
        if (color[3]) assert(color[0] > color[1] && color[2] > color[1]);
        emissive |= color[0] >= 64 && color[2] >= 64 && color[3] == 255;
        assert(a[i].pos[0] == 0 && a[i + count / 2].pos[0] == 120);
    }
    assert(animated && independent && emissive);
    f.switches[0].on = 1;
    assert(!factory_laser_fx(&f, 0, &view, &cam, 0.0f, a, 2048, &draw));
}

static void pyro_laser_camera(const char *dir, float plane_x) {
    char path[512];
    snprintf(path, sizeof(path), "%s/camera.bin", dir);
    unsigned count = 0;
    CameraZone *zones = stage_camera_load(path, &count);
    assert(zones);
    Camera cam = {.zones = zones, .zone_count = count};
    camera_follow(&cam, plane_x, 42319.0f, 2752.0f, 1, 10.0f);
    assert(fabsf(cam.pos[1] - 41722.0f) < 1.0f);
    camera_follow(&cam, plane_x, 42428.0f, 2752.0f, -1, 1.0f / 60.0f);
    assert(fabsf(cam.pos[1] - 41722.0f) < 1.0f);
    free(zones);
}

static void aviator_wheel_pose(const Level *level, const Character *beck) {
    Player p;
    player_init(&p, level, beck, 0);
    p.weapon = PLAYER_WEAPON_AVIATOR;
    const PlayerInput hold = {.shoot_held = 1};
    for (int i = 0; i < 60; i++) player_update(&p, level, beck, &hold, 1.0f / 60.0f);
    assert(p.attack.state == ATTACK_HOVER && fabsf(p.aviator_arm_roll - 3.49f) < 0.01f);
    Player stopped = p;
    stopped.aviator_arm_roll = stopped.aviator_head_roll = 0.0f;
    float spin[128][12], still[128][12];
    assert(beck->bone_count <= 128);
    player_pose(&p, beck, &p.from, &p.to, p.blend, 1, spin);
    player_pose(&stopped, beck, &p.from, &p.to, p.blend, 1, still);
    float model[12], fire[3], idle_fire[3], rows[9], mirrored_fire[3], mirrored_rows[9];
    player_model(&p, level, model);
    assert(character_socket_frame(beck, "AviatorFireL", (const float (*)[12])spin, model, fire, rows));
    p.facing = -p.facing;
    player_model(&p, level, model);
    assert(character_socket_frame(beck, "AviatorFireL", (const float (*)[12])spin, model, mirrored_fire, mirrored_rows));
    assert(fabsf(fire[1] + mirrored_fire[1] - 2.0f * p.y) < 0.001f);
    assert(fabsf(fire[2] - mirrored_fire[2]) < 0.001f);
    for (int k = 0; k < 9; k++)
        assert(fabsf(rows[k] - (k % 3 == 1 ? -mirrored_rows[k] : mirrored_rows[k])) < 0.001f);
    p.facing = -p.facing;
    player_model(&p, level, model);
    player_pose(&p, beck, &p.from, &p.to, p.blend, 0, spin);
    assert(character_socket(beck, "AviatorFireL", (const float (*)[12])spin, model, idle_fire));
    assert(fire[2] > idle_fire[2] + 20.0f);
    player_pose(&p, beck, &p.from, &p.to, p.blend, 1, spin);
    int arms = 0, head = 0;
    for (uint32_t bone = 0; bone < beck->bone_count; bone++) {
        const uint8_t flags = beck->bone_flags[bone];
        if (!(flags & (BONE_AVIATOR_ARM | BONE_AVIATOR_HEAD))) continue;
        assert(memcmp(spin[bone], still[bone], sizeof(spin[bone])) != 0);
        arms += !!(flags & BONE_AVIATOR_ARM);
        head += !!(flags & BONE_AVIATOR_HEAD);
    }
    assert(arms == 4 && head == 1);
    const float before = p.aviator_head_roll;
    player_update(&p, level, beck, &(PlayerInput){0}, 1.0f / 60.0f);
    assert(p.attack.state != ATTACK_HOVER && p.aviator_arm_roll == 0.0f && p.aviator_head_roll > before);
}

static void belt_materials(const Level *level) {
    int animated_stripes = 0;
    for (uint32_t i = 0; i < level->batch_count; i++) {
        const LevelBatch *b = &level->batches[i];
        if (!(b->flags & BATCH_EMISSIVE_OVERLAY) || !(b->flags & BATCH_BELT)) continue;
        for (uint32_t v = b->first_vertex; v < b->first_vertex + b->vertex_count; v++) {
            const float *p = level->vertices[v].pos;
            if (fabsf(p[1] - 18205.0f) > 65.0f || fabsf(p[2] - 704.0f) > 1.0f) continue;
            float uv[6];
            belt_uv(1.0f, b->flags, uv);
            assert(fabsf(uv[4] - .25f) < 1e-6f && uv[5] == 0.0f);
            animated_stripes = 1;
            break;
        }
    }
    assert(animated_stripes);
    for (uint32_t floor = 0; floor < level->move_floor_count; floor++) {
        const LevelMoveFloor *mf = &level->move_floors[floor];
        if (mf->speed == 0) continue;
        int animated = 0;
        for (uint32_t i = 0; i < level->batch_count && !animated; i++) {
            const LevelBatch *b = &level->batches[i];
            if (!(b->flags & BATCH_BELT)) continue;
            for (uint32_t v = b->first_vertex; v < b->first_vertex + b->vertex_count; v++) {
                const float *p = level->vertices[v].pos;
                if (p[1] < mf->box[0] || p[1] > mf->box[2] ||
                    p[2] < mf->box[1] - 1 || p[2] > mf->box[3] + 1) continue;
                float uv[6];
                belt_uv(1, b->flags, uv);
                assert(fabsf(uv[4] - ((b->flags & (1u << 25)) ? .75f : .25f)) < 1e-6f && uv[5] == 0);
                animated = 1;
                break;
            }
        }
        if (!animated) fprintf(stderr, "Factory belt %u has movement but no animated surface\n", floor);
        assert(animated);
    }
    int driven = 0;
    for (uint32_t i = 0; i < level->batch_count; i++)
        driven |= !!(level->batches[i].flags & BATCH_BELT_DRIVEN);
    assert(driven);
}

int main(int argc, char **argv) {
    assert(argc == 4);
    char path[512], error[256];
    Level level;
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/floors.bin", argv[1]);
    assert(!stage_floors_load(&level, path));
    belt_materials(&level);
    factory_opening(argv[1]);
    factory_opening_drone(argv[3]);
    laser_wall_depth(argv[1], level.plane_x);
    laser_radiance();
    pyro_laser_camera(argv[1], level.plane_x);
    statue_exhibit(argv[1], &level);
    upper_deck_carrier(argv[1], &level);
    Character beck;
    assert(character_load(&beck, argv[2], error, sizeof(error)) == 0);
    aviator_wheel_pose(&level, &beck);
    const float rates[] = {30, 60, 120};
    bs19_tower(argv[1]);
    for (unsigned i = 0; i < sizeof(rates) / sizeof(*rates); i++) {
        generated_boxes(argv[1], &level, 1 / rates[i]);
        generated_robots(argv[1], &level, 1 / rates[i]);
        box_to_platform(&level, &beck, 1 / rates[i]);
        shutter_collision(argv[1], &level, 1 / rates[i]);
        wave_drops(argv[1], &level, 1 / rates[i]);
        bs19_shutter_cycle(argv[1], &level, 1 / rates[i]);
        midboss_doors(argv[1], &level, 1 / rates[i]);
        pipe_platforms(&level, &beck, 1 / rates[i]);
        sniper_switch(argv[1], &level, 1 / rates[i]);
        conveyor_ledge(&level, &beck, 1 / rates[i], 0);
        conveyor_ledge(&level, &beck, 1 / rates[i], 1);
        pyro_laser_timeout(argv[1], &level, 1 / rates[i]);
        pyro_switch_walkway(argv[1], &level, &beck, 1 / rates[i]);
    }
    character_free(&beck);
    level_free(&level);
    puts("Factory: animated belts, generated boxes, conveyor ledge, hook route, shutters, wave drops, elevated doors and pipes pass.");
    return 0;
}
