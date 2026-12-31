/* Stage package (tools/export_stage.py): the Military Base's level, camera limits, enemies, crates and music, plus the
   format guards. Usage: stage_package_test <stages/mib dir> <zk01.bin> */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ambient_fx.h"
#include "audio.h"
#include "capitol.h"
#include "boss_bs05.h"
#include "boss_bs06.h"
#include "arena_boss.h"
#include "crate.h"
#include "crate_fx.h"
#include "enemy_fx.h"
#include "items.h"
#include "material_fx.h"
#include "military_base.h"
#include "oil_platform.h"
#include "radio_event.h"
#include "radio_tower.h"
#include "sky.h"
#include "stage_dialogue.h"
#include "challenge.h"
#include "ex_detail.h"
#include "boss_rush.h"
#include "time_attack.h"
#include "stage_package.h"
#include "water_works.h"
#include "sun_glare.h"
#include "zk23_container.h"

static void parser_guards(void) {
    unsigned zones = 1;
    int placed = 1;
    uint8_t data[12 + 28] = {'M', 'N', '9', 'Z', 1, 0, 0, 0, 1, 0, 0, 0};
    const float zone[4] = {0, 0, 100, 100};
    const int32_t flags = 3, priority = 0;
    const float speed = 4;
    memcpy(data + 12, zone, 16);
    memcpy(data + 28, &flags, 4);
    memcpy(data + 32, &priority, 4);
    memcpy(data + 36, &speed, 4);
    CameraZone *z = stage_camera_parse(data, sizeof(data), &zones);
    assert(z && zones == 1 && z[0].flags == 3 && z[0].box[2] == 100);
    free(z);
    assert(!stage_camera_parse(data, sizeof(data) - 1, &zones) && zones == 0);
    data[12] = 0xff;  /* y0 = 3.4e38: the box is no longer ordered */
    data[13] = data[14] = data[15] = 0x7f;
    assert(!stage_camera_parse(data, sizeof(data), &zones));
    memcpy(data, "MN9Q", 4);
    assert(!stage_enemies_parse(data, 12, &placed) && placed == 0);
    assert(!stage_camera_parse(NULL, 0, &zones) && !stage_enemies_parse(NULL, 0, &placed));
    assert(!stage_package_name(0) && !stage_package_name(STAGE_CHALLENGE + CHALLENGE_STAGES) &&
           !stage_package_name(-1));
    assert(!strcmp(stage_package_name(1), "oil") && !strcmp(stage_package_name(5), "mib") &&
           !strcmp(stage_package_name(8), "wh") && !strcmp(stage_package_name(9), "prison") &&
           !strcmp(stage_package_name(12), "ray") && !strcmp(stage_package_name(STAGE_CHALLENGE), "ch01") &&
           !strcmp(stage_package_name(STAGE_CHALLENGE + 5), "ch06"));
}

/* The first Military Base Zk23 with its Gm26_TypeZk23 (crates7): it waits, walks its container towards Beck and
   stops while he stands on it; walked to MoveRange it throws it (the crate flies at ThrowSpeed and breaks), then
   tackles back and forth with the dust on; a container driven into Beck hurts him and breaks. */
static void mib_zk23_container(const Level *level, const EnemyPlacement *placed, int count, const char *dir,
                               const char *zk23_path) {
    static Character zk23, base, variants[3], container;
    char path[512], error[256];
    assert(character_load(&zk23, zk23_path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/crates0.bin", dir);
    assert(character_load(&base, path, error, sizeof(error)) == 0);
    for (int i = 0; i < 3; i++) {
        snprintf(path, sizeof(path), "%s/crates%d.bin", dir, i + 1);
        assert(character_load(&variants[i], path, error, sizeof(error)) == 0);
    }
    snprintf(path, sizeof(path), "%s/crates7.bin", dir);
    assert(character_load(&container, path, error, sizeof(error)) == 0);
    EnemyPlacement own[ENEMY_MAX];
    int n = 0;
    for (int i = 0; i < count; i++)
        if (!strncmp(placed[i].type, "zk23", 8)) own[n++] = placed[i];
    assert(n == 7);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK23] = &zk23};
    for (int scenario = 0; scenario < 3; scenario++) {  /* throw, ride, encroach */
        static Enemies enemies;
        static Crates crates;
        enemies_init_stage(&enemies, level, models, own, n);
        assert(crates_init(&crates, &base) == 0);
        for (int i = 0; i < 3; i++) assert(crates_add_kind(&crates, &variants[i]) == i + 1);
        const int kind = crates_add_kind(&crates, &container);
        assert(kind == 4 && crates_carried_kind(&crates) == kind && crates.kinds[kind].health == 24);
        Player p;
        player_init(&p, level, NULL, 0);
        p.respawn_pending = 0;
        p.unlimited_life = scenario == 1;
        crates.plane_x = enemies.plane_x = level->plane_x;
        crates_attach(&crates, &p.grid);
        const Enemy *e = &enemies.e[0];
        assert(e->state == EST_IDLE && e->container);
        p.y = e->y + (scenario == 2 ? -900.0f : -1150.0f);
        p.z = collide_down(&p.grid, level, p.y, e->z + 200.0f, e->z - 3000.0f);
        int cargo_index = -1, thrown = 0, broke = 0, stopped = 0, dash = 0, hurt = 0;
        for (int frame = 0; frame < 60 * 9; frame++) {
            PlayerInput in = {0};
            if (scenario == 1 && frame == 60) {
                const Crate *c = &crates.c[e->crate];
                p.y = c->y;
                p.z = c->z + crates.kinds[kind].top + 1.0f;
            }
            const int health = p.health;
            player_update(&p, level, NULL, &in, 1.0f / 60.0f);
            zk23_containers_hide(&crates, &p.grid);
            enemies_update(&enemies, &p, level, &p.grid, 1.0f / 60.0f);
            zk23_containers_update(&enemies, &crates, &p.grid, &p);
            if (frame == 0) {
                cargo_index = e->crate;
                for (int i = 0; i < enemies.count; i++) {
                    const Enemy *carrier = &enemies.e[i];
                    float at[3];
                    assert(carrier->crate >= crates.placed && enemy_socket(&enemies, carrier, "Fire", at));
                    const Crate *cargo = &crates.c[carrier->crate];
                    assert(cargo->carried && cargo->kind == kind && cargo->x == at[0] &&
                           cargo->y == at[1] && cargo->z == at[2]);
                }
            }
            crates_update(&crates, &p, level, 1.0f / 60.0f);
            hurt |= p.health < health;
            thrown |= crates.c[cargo_index].alive && crates.c[cargo_index].thrown;
            for (int k = 0; k < crates.event_count; k++)
                broke |= crates.events[k].type == CEV_BREAK && crates.events[k].crate == cargo_index;
            stopped |= e->state == EST_MOVE_STOP && e->rider;
            if (e->dash) assert(e->state == EST_ATTACK || e->state == EST_TURN);
            dash |= e->dash;
            if (scenario == 1 && frame > 70) assert(e->state == EST_MOVE_STOP && e->container);
        }
        printf("zk23 scenario %d: thrown %d broke %d stopped %d dash %d hurt %d state %d\n", scenario, thrown, broke,
               stopped, dash, hurt, e->state);
        if (scenario == 0) assert(thrown && broke && dash && !e->container);
        if (scenario == 1) assert(stopped && !broke && !dash);
        if (scenario == 2) assert(!thrown && broke && hurt && dash && !e->container);
        player_free(&p);
    }
    character_free(&zk23);
    character_free(&base);
    for (int i = 0; i < 3; i++) character_free(&variants[i]);
    character_free(&container);
}

/* Each Military Base type near its first placement, Beck standing in front of it: it notices him and acts. */
static void mib_enemies_run(const Level *level, const EnemyPlacement *placed, int count, char **paths) {
    static const int types[5] = {ENEMY_ZK02, ENEMY_ZK03, ENEMY_ZK22, ENEMY_ZK23, ENEMY_ZK24};
    static Character chars[5];
    const Character *models[ENEMY_TYPES] = {0};
    char error[256];
    for (int k = 0; k < 5; k++) {
        assert(character_load(&chars[k], paths[k], error, sizeof(error)) == 0);
        models[types[k]] = &chars[k];
    }
    /* Zk24_Physics body groups: the fixed spine (0) and five loose pieces in bone flag bits 4..6. */
    unsigned pieces[8] = {0};
    for (uint32_t b = 0; b < chars[4].bone_count; b++) pieces[(chars[4].bone_flags[b] >> 4) & 7u]++;
    for (int piece = 1; piece < 6; piece++) assert(pieces[piece] > 0);
    assert(pieces[1] == 6 && pieces[2] == 4 && pieces[3] == 3 && pieces[4] == 4 && pieces[5] == 1);
    static Enemies enemies;
    enemies_init_stage(&enemies, level, models, placed, count);
    assert(enemies.count == 77);
    for (int k = 0; k < 5; k++) {
        int target = -1;
        /* Zk03 / Zk22: a type that fires at the plane (not Zk22_Front); Zk24: a sleeper. */
        for (int i = 0; i < enemies.count && target < 0; i++) {
            const Enemy *e = &enemies.e[i];
            if (e->type != types[k]) continue;
            if (e->type == ENEMY_ZK22 && ((e->variant >> 1) & 1) && ((e->variant >> 2) & 7) > 2) continue;
            if (e->type == ENEMY_ZK24 && !(e->variant & 1)) continue;
            if (e->type == ENEMY_ZK02 && (e->variant & 3) != 1) continue;
            target = i;
        }
        assert(target >= 0);
        enemies_reset(&enemies);
        Player p;
        player_init(&p, level, NULL, 0);
        p.unlimited_life = 1;
        const Enemy *e = &enemies.e[target];
        const float side = e->type == ENEMY_ZK03 || e->type == ENEMY_ZK22 ? (float)e->facing : -1.0f;
        const float ahead = e->type == ENEMY_ZK23 ? 450.0f : e->type == ENEMY_ZK02 ? 120.0f : 300.0f;
        p.y = e->y + side * ahead;
        const float floor = collide_down(&p.grid, level, p.y, e->z, e->z - 3000.0f);
        p.z = COLLIDE_HIT_GROUND(floor) ? floor : e->z - 200.0f;
        int fired = 0, acted = 0, woke = 0, rose = 0;
        static EffectLibrary no_effects;
        static AudioBank no_sounds;
        static EffectWorld world;
        static EnemyFx fx;
        fx_world_init(&world, &no_effects);
        enemy_fx_init(&fx, &no_effects, &no_sounds);
        for (int frame = 0; frame < 600; frame++) {
            const PlayerInput in = {0};
            player_update(&p, level, NULL, &in, 1.0f / 60.0f);
            enemies_update(&enemies, &p, level, &p.grid, 1.0f / 60.0f);
            enemy_fx_update(&fx, &world, NULL, &enemies);
            /* StateWakeUp: the renaturation effect is on exactly while it gets up. */
            assert(fx.waking[target] == (e->type == ENEMY_ZK24 && e->alive && e->active && e->state == EST_APPEAR_UP));
            woke |= fx.waking[target];
            rose |= woke && e->state == EST_IDLE;
            if (e->type == ENEMY_ZK24)  /* PhysicsWeight: in pieces asleep, reassembled once up */
                assert(e->state == EST_GENERATE ? e->ragdoll == 1.0f :
                       e->state == EST_APPEAR_UP ? e->ragdoll >= 0.0f && e->ragdoll <= 1.0f : e->ragdoll == 0.0f);
            for (int i = 0; i < enemies.event_count; i++)
                fired += enemies.events[i].type == EEV_FIRE && enemies.events[i].enemy == target;
            if (e->type == ENEMY_ZK22) assert(e->shots <= ((e->variant & 1) ? 1 : 5));  /* one missile an attack on Normal */
            acted |= e->type == ENEMY_ZK23 ? e->state == EST_ATTACK :
                     e->type == ENEMY_ZK24 ? e->state != EST_GENERATE : e->state == EST_ATTACK || e->state == EST_WILD;
        }
        static const char *const names[5] = {"zk02", "zk03", "zk22", "zk23", "zk24"};
        printf("%s at y %.0f z %.0f (Beck y %.0f z %.0f): fired %d, acted %d\n", names[k], e->spawn_y,
               e->spawn_z, p.y, p.z, fired, acted);
        assert(acted);
        if (e->type == ENEMY_ZK24) assert(woke && rose);
        if (e->type == ENEMY_ZK02 || e->type == ENEMY_ZK03 || e->type == ENEMY_ZK22) assert(fired > 0);
        player_free(&p);
    }
    /* The background Zk22_Front cannons (x 2272) shoot FrontTypeBullets across the plane at Beck in front of them
       (pass sound included) until StateFreezeStory stops them. */
    int background = 0;
    enemies_reset(&enemies);
    for (int i = 0; i < enemies.count; i++) {
        Enemy *e = &enemies.e[i];
        if (e->type != ENEMY_ZK22 || e->story != 3) continue;
        assert(e->spawn_x > 2000);
        background++;
        for (int frozen = 0; frozen < 2; frozen++) {
            enemies_reset(&enemies);
            for (int j = 0; frozen && j < enemies.count; j++)
                if (enemies.e[j].story == 3) enemies.e[j].story = 2;
            Player p;
            player_init(&p, level, NULL, 0);
            p.y = e->y;
            const float floor = collide_down(&p.grid, level, p.y, e->z + 300.0f, e->z - 1000.0f);
            assert(COLLIDE_HIT_GROUND(floor));
            p.z = floor;
            const int health = p.health;
            int fired = 0, passed = 0, hit = 0;
            for (int frame = 0; frame < 300; frame++) {
                const PlayerInput in = {0};
                player_update(&p, level, NULL, &in, 1.0f / 60.0f);
                p.y = e->y;
                enemies_update(&enemies, &p, level, &p.grid, 1.0f / 60.0f);
                for (int k = 0; k < enemies.event_count; k++) {
                    const EnemyEvent *ev = &enemies.events[k];
                    fired += ev->type == EEV_FIRE && ev->pos[0] > 1000.0f;
                    passed += ev->type == EEV_ZK22_PASS;
                    hit += ev->type == EEV_BULLET_HIT;
                }
                if (p.hurt_time > 0.0f) p.hurt_time = 0.0f, p.invincible = 0.0f;
            }
            printf("background zk22 y %.0f frozen %d: fired %d, passed %d, hit %d, health %d -> %d\n", e->y, frozen,
                   fired, passed, hit, health, p.health);
            if (frozen) assert(!fired && !passed);
            else assert(fired >= 5 && passed > 0 && hit > 0 && p.health < health);
            player_free(&p);
        }
        enemies_reset(&enemies);
    }
    assert(background == 4);
    for (int k = 0; k < 5; k++) character_free(&chars[k]);
}

/* Cryosphere's two Kismet scenes: Demo00 passes the freezing-shot spawn points and reveals both ice groups after
   0.8 + 0.5 s; the story run freezes the four background Zk22 0.1 s apart after its Shell event. */
static void cryo_timeline(void) {
    static Enemies enemies;
    memset(&enemies, 0, sizeof(enemies));
    for (int k = 0; k < 4; k++)
        enemies.e[enemies.count++] = (Enemy){.type = ENEMY_ZK22, .alive = 1, .story = 3, .spawn_x = 2272,
                                             .spawn_y = cryo_story_zk22_y[3 - k]};
    Player player = {0};
    MilitaryCryo cryo;
    float pos[3], yaw;
    military_cryo_reset(&cryo, 0);
    for (int actor = 0; actor < 2; actor++) {
        const float *trigger = actor == 0 ? cryo_trigger_demo : cryo_trigger_story;
        player.y = trigger[0];
        player.z = trigger[1] - 64;
        military_cryo_update(&cryo, &player, &enemies, 1.0f);
        assert(!military_cryo_actor(&cryo, actor, pos, &yaw));
        assert(!cryo.demo && !cryo.story && !cryo.ice && !cryo.frozen && !cryo.events);
    }
    military_cryo_reset(&cryo, 1);
    assert(military_cryo_actor(&cryo, 0, pos, &yaw) && pos[1] == cryo_actor_pos[0][1] && yaw == 90.0f);
    player.y = cryo_trigger_demo[0];
    player.z = cryo_trigger_demo[1] - 64;
    unsigned events = 0;
    float min_shot[2] = {1e30f, 1e30f};
    for (int frame = 0; frame < 16 * 60; frame++) {
        military_cryo_update(&cryo, &player, &enemies, 1.0f / 60);
        events |= cryo.events;
        if (cryo.demo_t < 2.0f + CRYO_ICE_DELAY + CRYO_SHOT_TIME) assert(!(cryo.ice & 1));
        for (int k = 0; k < 2 && military_cryo_actor(&cryo, 0, pos, &yaw); k++) {
            const float dy = pos[1] - cryo_shot_from[k][1], dx = pos[0] - cryo_shot_from[k][0];
            min_shot[k] = fminf(min_shot[k], sqrtf(dx * dx + dy * dy));
        }
        player.y = 0;
    }
    assert(cryo.demo == 2 && cryo.ice == 3 && !military_cryo_actor(&cryo, 0, pos, &yaw));
    assert(min_shot[0] < 150 && min_shot[1] < 150);
    const unsigned demo_events = CRYO_EV_WATER_BOOT | CRYO_EV_WATER_EFF | CRYO_EV_SHOT0 | CRYO_EV_SHOT1 |
                                 CRYO_EV_HAMMER0 | CRYO_EV_HAMMER1 | CRYO_EV_DEMO_END;
    assert((events & demo_events) == demo_events);
    player.y = cryo_trigger_story[0];
    player.z = cryo_trigger_story[1] - 64;
    int frozen_at[4] = {-1, -1, -1, -1};
    for (int frame = 0; frame < 8 * 60; frame++) {
        military_cryo_update(&cryo, &player, &enemies, 1.0f / 60);
        for (int k = 0; k < 4; k++)
            if (frozen_at[k] < 0 && enemies.e[3 - k].story == 2) frozen_at[k] = frame;
    }
    for (int k = 0; k < 4; k++) assert(frozen_at[k] >= 209 && frozen_at[k] <= 212 + 6 * k);
    assert(frozen_at[0] < frozen_at[1] && frozen_at[2] < frozen_at[3] && cryo.story == 2);
    assert(military_cryo_actor(&cryo, 1, pos, &yaw) && fabsf(pos[1] - (cryo_actor_pos[1][1] + 1035.9f)) < 1);
    const char *from, *to;
    float from_t, to_t, blend, model[12];
    int from_loop, to_loop;
    assert(military_cryo_pose(&cryo, pos[1], &from, &from_t, &from_loop, &to, &to_t, &to_loop, &blend, model));
    assert(!strcmp(to, "Bs02_ShakeHand") && fabsf(model[11] - (pos[2] + CRYO_ORIGIN_Z)) < 1e-3f);
}

static void capitol_gun_return_route(void) {
    const float incoming[2] = {1, 0};
    float normal[2];
    capitol_snap_normal(-1, 1, incoming, normal);
    assert(fabsf(normal[0] + 0.70710678f) < 1e-6f && fabsf(normal[1] - 0.70710678f) < 1e-6f);
    const float wall[4] = {100, -50, 100, 50};
    assert(capitol_gun_segment(wall, (float[2]){0, 0}, incoming, 300, normal) == 97);
    assert(normal[0] == -1 && normal[1] == 0);
    assert(capitol_gun_segment(wall, (float[2]){200, 0}, (float[2]){-1, 0}, 300, normal) == 97);
    assert(normal[0] == 1 && normal[1] == 0);
    assert(capitol_gun_segment(wall, (float[2]){0, 54}, incoming, 300, normal) == 300);
    assert(capitol_gun_segment(wall, (float[2]){0, 52}, incoming, 300, normal) == 97);
    assert(capitol_gun_segment(wall, (float[2]){0, 0}, (float[2]){0, 1}, 300, normal) == 300);
    assert(capitol_gun_segment((float[4]){-50, 100, 50, 100}, (float[2]){0, 0},
                               (float[2]){0, 1}, 300, normal) == 97);
    assert(normal[0] == 0 && normal[1] == -1);
    assert(capitol_gun_segment((float[4]){100, 0, 0, 100}, (float[2]){0, 0}, incoming, 300, normal) == 94);
    assert(fabsf(normal[0] + 0.70710678f) < 1e-6f && fabsf(normal[1] + 0.70710678f) < 1e-6f);
    assert(capitol_gun_segment((float[4]){0, 100, 100, 0}, (float[2]){0, 0}, incoming, 300, normal) == 94);
    static Capitol stage;
    static Enemies enemies;
    memset(&stage, 0, sizeof(stage));
    memset(&enemies, 0, sizeof(enemies));
    Level level = {0};
    CapitolGun bit_gun = {.bit_count = 1, .bits = {{.pos = {100, 0}}}};
    int what = -1, segment = -1;
    assert(capitol_gun_ray(&stage, &bit_gun, &level, (float[2]){0, 0}, incoming, 300,
                           -1, -1, 1, normal, &what, &segment) == 77);
    assert(what == 0 && normal[0] == -1 && normal[1] == 0);
    bit_gun.bits[0].pos[1] = 100;
    for (int direction = -1; direction <= 1; direction += 2) {
        const float origin[2] = {100 - direction * 100, 0};
        float travel[2] = {direction * 0.70710678f, 0.70710678f};
        assert(capitol_gun_ray(&stage, &bit_gun, &level, origin, travel, 300,
                               -1, -1, 1, normal, &what, &segment) < 300);
        assert(what == 0 && normal[0] == 0 && normal[1] == -1);
        int reflections = 1;
        capitol_gun_reflect(travel, normal, &reflections);
        assert(travel[0] * direction > 0 && travel[1] < 0);
    }
    const float walls[][4] = {{100, -50, 100, 50}, {200, -50, 200, 50}};
    level.segments = walls;
    level.segment_count = 2;
    stage.blocking_count = 1;
    memcpy(stage.blocking[0], (float[4]){100, -50, 150, 50}, sizeof(stage.blocking[0]));
    assert(capitol_gun_ray(&stage, &bit_gun, &level, (float[2]){0, 0}, incoming, 300,
                           -1, -1, 0, normal, &what, &segment) == 193);
    assert(what == -2 && segment == 1);
    assert(capitol_gun_ray(&stage, &bit_gun, &level, (float[2]){300, 0}, (float[2]){-1, 0}, 300,
                           -1, -1, 0, normal, &what, &segment) == 93);
    assert(what == -2 && normal[0] == 1);
    assert(capitol_gun_ray(&stage, &bit_gun, &level, (float[2]){190, 0}, incoming, 20,
                           -1, -1, 0, normal, &what, &segment) == 5);
    assert(what == -2);
    assert(capitol_gun_ray(&stage, &bit_gun, &level, (float[2]){190, 0}, incoming, 4,
                           -1, -1, 0, normal, &what, &segment) == 4);
    assert(what == -1);
    memset(&stage, 0, sizeof(stage));
    memset(&level, 0, sizeof(level));
    Player player = {.y = 14000, .z = 1664, .health = PLAYER_MAX_HEALTH, .hidden = 1};
    stage.has_shade = 1;
    stage.shade.state = SHADE_STAY_SIT;
    stage.shade.current_room = 2;
    stage.room = CAPITOL_HALL_A;
    stage.door = -1;
    stage.gun_index = -1;
    stage.gun_count = 1;
    stage.guns[0] = (CapitolGun){.room = CAPITOL_HALL_A, .y0 = 9000, .y1 = 17000,
                                .min_z = 1800, .max_z = 1900, .from_right = 1};
    capitol_gun_update(&stage, &player, &level, &enemies, 0);
    assert(stage.gun_dir == -1);
    capitol_gun_fire(&stage, &stage.guns[0], &level, &enemies, 1);
    assert(stage.gun_bullet[0] && enemies.bullets[0].vy < 0);
    stage.room = CAPITOL_COLOR_ROOM;
    capitol_gun_update(&stage, &player, &level, &enemies, 0);
    assert(stage.gun == GUN_OFF && !stage.gun_bullet[0] && enemies.bullets[0].life == 0);
    stage.shade.current_room = 1;
    stage.room = CAPITOL_HALL_A;
    capitol_gun_update(&stage, &player, &level, &enemies, 0);
    assert(stage.gun_dir == 1 && stage.gun == GUN_STAY);
    int returned_shots = 0;
    for (int frame = 0; frame < 600; frame++) {
        capitol_gun_update(&stage, &player, &level, &enemies, 1.0f / 60.0f);
        enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60.0f);
        for (int bullet = 0; bullet < ENEMY_MAX_BULLETS; bullet++) {
            if (!enemies.bullets[bullet].active) continue;
            assert(enemies.bullets[bullet].vy > 0);
        }
        for (int event = 0; event < enemies.event_count; event++)
            returned_shots += enemies.events[event].type == EEV_FIRE;
    }
    assert(returned_shots == 9);
    for (int delayed = 0; delayed < 2; delayed++) {
        memset(&enemies, 0, sizeof(enemies));
        player.hidden = 0;
        player.health = PLAYER_MAX_HEALTH;
        const int bullet = enemies_fire_reflect(&enemies, player.y, player.z + 64, GUN_SPEED, 0,
                                                delayed ? 0.2f : 0, GUN_SHELL_LIFE, 2);
        assert(bullet >= 0);
        enemies.bullets[bullet].life = 0;
        enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60.0f);
        assert(!enemies.bullets[bullet].active && player.health == PLAYER_MAX_HEALTH);
        int vanished = 0;
        for (int event = 0; event < enemies.event_count; event++) {
            assert(enemies.events[event].type != EEV_FIRE);
            vanished += enemies.events[event].type == EEV_BULLET_VANISH;
        }
        assert(vanished == 1);
    }
}

static void capitol_randomness(void) {
    static Capitol stage;
    stage.has_shade = 1;
    stage.shade_rooms[1].count = 2;
    stage.shade_rooms[1].notes[0][1] = 19000;
    stage.shade_rooms[1].notes[1][1] = 21000;
    unsigned positions = 0, destinations = 0;
    for (uint64_t seed = 1; seed <= 64; seed++) {
        capitol_shade_seed(&stage.shade, seed);
        capitol_shade_reset(&stage);
        assert(stage.shade.rng == seed);
        capitol_shade_select_room(&stage.shade);
        assert(stage.shade.next_room == 2);
        capitol_shade_relocate(&stage, 19769);
        assert(!stage.shade.decoy);
        positions |= stage.shade.pos[1] == 19000 ? 1u : 2u;
        unsigned bursts = 0;
        for (int attack = 0; attack < 3; attack++) bursts |= 1u << capitol_shade_attack_sets(&stage.shade);
        assert(bursts == 14);
        stage.shade.fin_force_battle = 1;
        capitol_shade_select_room(&stage.shade);
        assert(stage.shade.next_room == 1 || stage.shade.next_room == 4);
        destinations |= 1u << stage.shade.next_room;
        stage.shade.damage = SHADE_LASER_DAMAGE;
        capitol_shade_select_room(&stage.shade);
        assert(stage.shade.next_room == 3);
        capitol_shade_select_room(&stage.shade);
        assert(stage.shade.next_room == 1);
    }
    assert(positions == 3 && destinations == ((1u << 1) | (1u << 4)));
}

static void capitol_dynatron_cameo(void) {
    static Capitol c;
    Player p = {.y = 22400, .z = 1664, .health = PLAYER_MAX_HEALTH};
    const Level level = {0};
    c.room = CAPITOL_COLOR_ROOM;
    c.door = 0;
    c.doors[0].number = 9; /* ColorRoomTelepR */
    c.door_time = CAPITOL_FADE;
    c.shade.start_laser = 1;
    c.net_count = 2;
    c.nets[0].room = CAPITOL_COLOR_ROOM;
    c.nets[1].room = CAPITOL_EAST_ROOM;
    c.dyna_help = 1;
    capitol_net_story(&c, &p, &level, 0);
    assert(c.net_story == NET_STORY_SHADE && c.messages[0] == 6);
    const char *clip;
    float t, m[12], before[12];
    int loop;
    assert(!capitol_dyna_pose(&c, &clip, &t, &loop, m));
    c.door = -1; /* the arrival marker must survive the fade ending before MS0006 does */
    capitol_net_story(&c, &p, &level, 1);
    assert(c.net_story == NET_STORY_DYNA && p.demo && c.message_count == 5 && c.messages[1] == 7);
    assert(capitol_dyna_pose(&c, &clip, &t, &loop, m));
    assert(!strcmp(clip, "Bs03_Stay") && fabsf(m[10] - 23222.459f) < 0.01f);
    c.dyna_dialogue_busy = 1;
    capitol_net_story(&c, &p, &level, 3.25f);
    assert(!c.nets[0].off && !c.nets[1].off && capitol_dyna_bit(&c, 5, m));
    capitol_net_story(&c, &p, &level, 0.25f);
    assert(c.nets[0].off && !c.nets[1].off && c.net_story == NET_STORY_DYNA);
    c.dyna_dialogue_busy = 0;
    capitol_net_story(&c, &p, &level, 1);
    assert(c.net_story == NET_STORY_DYNA_LEAVE && !capitol_dyna_bit(&c, 0, m));
    assert(capitol_dyna_pose(&c, &clip, &t, &loop, before) && !strcmp(clip, "Bs03_Move"));
    capitol_net_story(&c, &p, &level, 1.5f);
    assert(capitol_dyna_pose(&c, &clip, &t, &loop, m) && fabsf(m[11] - before[11] - 1224) < 0.01f);
    capitol_net_story(&c, &p, &level, 1.5f);
    assert(c.net_story == NET_STORY_DONE && c.laser_story && !p.demo);
    assert(!capitol_dyna_pose(&c, &clip, &t, &loop, m) && p.health == PLAYER_MAX_HEALTH);

    c.net_story = NET_STORY_SHADE;
    c.dyna_help = 0;
    c.nets[0].off = 0;
    capitol_net_story(&c, &p, &level, 1);
    assert(c.net_story == NET_STORY_DONE && !c.nets[0].off);
}

static void capitol_dynatron_hunt_damage(void) {
    CapitolShade shade = {.state = SHADE_FIRE_BIT_HERALD, .pos = {0, 500, 72}, .alpha_target = 1};
    Player p = {.health = PLAYER_MAX_HEALTH};
    const Shot bit = {.active = 1, .kind = SHOT_BIT, .stuck = -PLAYER_TARGET_BOSS - 2, .retarget = 1};
    p.shots[0] = bit;
    capitol_shade_shots(&shade, &p, 0);
    assert(shade.damage == 4 && shade.chain == 4);
    p.shots[0] = bit;
    p.shots[0].powered = 1;
    capitol_shade_shots(&shade, &p, 0);
    assert(shade.damage == 10 && shade.chain == 10);

    shade.alpha_target = 0;
    p.shots[0] = bit;
    capitol_shade_shots(&shade, &p, 0);
    assert(shade.alpha_target == 0 && shade.damage == 10); /* the bit's auto-reveal only casts to the arena pawn */
}

static void capitol_encounter(void) {
    capitol_dynatron_hunt_damage();
    capitol_dynatron_cameo();
    capitol_gun_return_route();
    capitol_randomness();
    static Capitol web_stage;
    web_stage.nets_on = 1;
    web_stage.net_count = 1;
    web_stage.room = CAPITOL_COLOR_ROOM;
    web_stage.nets[0] = (CapitolNet){.room = CAPITOL_COLOR_ROOM, .count = 2,
        .parts = {{.group = 0, .line = {0, 100, 500, 300}},
                  {.group = 1, .line = {0, 300, 500, 100}}}};
    float web_lines[2][2][3];
    int web_kinds[2];
    assert(capitol_net_lines(&web_stage, web_lines, web_kinds, 2, 0) == 2);
    assert(web_kinds[0] == NET_LINE_OMEN && web_kinds[1] == NET_LINE_PASSIVE);
    web_stage.nets[0].t = NET_OMEN;
    assert(capitol_net_lines(&web_stage, web_lines, web_kinds, 2, 0) == 2);
    assert(web_kinds[0] == NET_LINE_ACTIVE && web_kinds[1] == NET_LINE_PASSIVE);
    web_stage.nets[0].group = 1;
    assert(capitol_net_lines(&web_stage, web_lines, web_kinds, 2, 0) == 2);
    assert(web_kinds[0] == NET_LINE_PASSIVE && web_kinds[1] == NET_LINE_ACTIVE);
    web_stage.nets[0].off = 1;
    assert(capitol_net_lines(&web_stage, web_lines, web_kinds, 2, 0) == 0);
    float arc[NET_ARC_POINTS][3], next_arc[NET_ARC_POINTS][3];
    const int arc_count = capitol_net_arc(web_lines[0][0], web_lines[0][1], 0, 0, arc);
    assert(arc_count > 2 && arc_count <= NET_ARC_POINTS);
    assert(!memcmp(arc[0], web_lines[0][0], sizeof(arc[0])));
    assert(!memcmp(arc[arc_count - 1], web_lines[0][1], sizeof(arc[0])));
    assert(capitol_net_arc(web_lines[0][0], web_lines[0][1], 0.1f, 0, next_arc) == arc_count);
    assert(memcmp(arc[1], next_arc[1], sizeof(arc[1])));
    assert(capitol_net_arc(web_lines[0][0], web_lines[0][0], 0, 0, arc) == 0);
    static CapitolNetVertex web_vertices[NET_ARC_VERTICES];
    const float screen_wire[2][2] = {{10, 20}, {200, 100}};
    assert(capitol_net_mesh(screen_wire, 2, NET_LINE_PASSIVE, web_vertices) == 6);
    assert(web_vertices[0].color == 0xff19151au);
    assert(capitol_net_mesh(screen_wire, 2, NET_LINE_OMEN, web_vertices) == 12);
    assert(capitol_net_mesh(screen_wire, 2, NET_LINE_ACTIVE, web_vertices) == 24);
    for (int i = 6; i < 24; i++) {
        const uint32_t color = web_vertices[i].color, green = (color >> 8) & 255;
        assert((color & 255) > green && ((color >> 16) & 255) > green);
    }
    assert(capitol_net_mesh(screen_wire, 1, NET_LINE_ACTIVE, web_vertices) == 0);
    web_stage.nets[0] = (CapitolNet){.room = CAPITOL_COLOR_ROOM, .count = 2,
        .parts = {{.group = 0, .line = {0, 100, 500, 100}},
                  {.group = 1, .line = {0, 300, 500, 300}}}};
    Player web_player = {.y = 250, .z = 50, .health = PLAYER_MAX_HEALTH};
    Level web_level = {0};
    capitol_nets_update(&web_stage, &web_player, &web_level, NET_OMEN * 0.5f);
    assert(web_player.dead_time == 0 && web_player.health == PLAYER_MAX_HEALTH);
    web_player.z = 250;
    capitol_nets_update(&web_stage, &web_player, &web_level, NET_OMEN * 0.5f);
    assert(web_player.dead_time == 0 && web_player.health == PLAYER_MAX_HEALTH);
    web_player.z = 50;
    capitol_nets_update(&web_stage, &web_player, &web_level, 0);
    assert(web_player.dead_time == 0 && web_player.health == PLAYER_MAX_HEALTH - NET_DAMAGE);
    assert(web_player.hurt_time > 0 && web_player.invincible > 0);
    capitol_nets_update(&web_stage, &web_player, &web_level, 0);
    assert(web_player.health == PLAYER_MAX_HEALTH - NET_DAMAGE);
    web_player.invincible = 0;
    capitol_nets_update(&web_stage, &web_player, &web_level, 0);
    assert(web_player.dead_time == 0 && web_player.health == PLAYER_MAX_HEALTH - 2 * NET_DAMAGE);
    web_player = (Player){.y = 250, .z = 250, .health = PLAYER_MAX_HEALTH};
    capitol_nets_update(&web_stage, &web_player, &web_level, NET_SWITCH);
    /* SwitchStayTime: both groups are out, the old one's line is safe to cross. */
    assert(web_stage.nets[0].group == 0);
    assert(capitol_net_lines(&web_stage, web_lines, web_kinds, 2, 0) == 2);
    assert(web_kinds[0] == NET_LINE_PASSIVE && web_kinds[1] == NET_LINE_PASSIVE);
    web_player.z = 50;
    capitol_nets_update(&web_stage, &web_player, &web_level, NET_STAY * 0.5f);
    assert(web_player.health == PLAYER_MAX_HEALTH && !web_stage.net_sounds);
    web_player.z = 250;
    capitol_nets_update(&web_stage, &web_player, &web_level, NET_STAY * 0.51f);
    assert(web_stage.nets[0].group == 1 && web_player.dead_time == 0);
    assert(capitol_net_lines(&web_stage, web_lines, web_kinds, 2, 0) == 2);
    assert(web_kinds[0] == NET_LINE_PASSIVE && web_kinds[1] == NET_LINE_OMEN);
    capitol_nets_update(&web_stage, &web_player, &web_level, NET_OMEN);
    assert(web_player.dead_time == 0 && web_player.health == PLAYER_MAX_HEALTH - NET_DAMAGE);
    web_player.invincible = 0;
    web_player.health = NET_DAMAGE;
    capitol_nets_update(&web_stage, &web_player, &web_level, 0);
    assert(web_player.dead_time > 0 && web_player.health == 0);
    const float dash_from[3] = {-1000, 0, 64}, dash_to[3] = {0, 0, 64};
    float dashes[8][2][3];
    assert(capitol_target_dashes(dash_from, dash_to, 0, dashes, 8) == 4);
    assert(dashes[0][0][0] == -1000 && dashes[0][1][0] == -875);
    assert(dashes[1][0][0] == -750 && dashes[1][1][0] == -625);
    assert(capitol_target_dashes(dash_from, dash_to, 0.075f, dashes, 8) == 5);
    assert(dashes[0][0][0] == -1000 && dashes[0][1][0] == -937.5f);
    assert(dashes[4][1][0] == 0);
    assert(capitol_target_dashes(dash_from, dash_to, 0, dashes, 2) == 2);
    assert(capitol_target_dashes(dash_from, dash_from, 0, dashes, 8) == 0);
    CapitolShade shade = {0};
    capitol_shade_stealth(&shade, 0);
    capitol_shade_fade(&shade, 0.1f);
    assert(shade.alpha == 0);
    capitol_shade_fade(&shade, 0.075f);
    assert(fabsf(shade.part_alpha[0] - 0.5f) < 0.0001f);
    assert(shade.part_alpha[1] == 0 && shade.part_alpha[2] == 0);
    capitol_shade_fade(&shade, 1);
    assert(shade.alpha_phase == 3 && shade.part_alpha[2] == 1);
    capitol_shade_stealth(&shade, 1);
    capitol_shade_fade(&shade, 0.25f);
    assert(shade.part_alpha[0] == 1 && shade.part_alpha[1] == 1);
    assert(fabsf(shade.part_alpha[2] - 0.5f) < 0.0001f);
    capitol_shade_fade(&shade, 1);
    assert(shade.alpha == 0 && shade.alpha_phase == 3);
    CharClip clips[2] = {{.name = "Bs08_StaySit"}, {.name = "Bs08_BitHerald"}};
    Character model = {.clips = clips, .clip_count = 2};
    shade.state = SHADE_FIRE_BIT_HERALD;
    shade.clip = "Bs08_StaySit";
    shade.t = 0.25f;
    const AnimLayer real = capitol_shade_layer(&shade, &model, 0);
    const AnimLayer decoy = capitol_shade_layer(&shade, &model, 1);
    assert(real.clip == 0 && decoy.clip == 1 && decoy.time == shade.t);
    shade.decoy_flit_t = 0.1f;
    assert(fabsf(capitol_shade_flit(&shade) - 0.5f) < 0.0001f);
    capitol_shade_stealth(&shade, 0);
    assert(capitol_shade_hittable(&shade));
    capitol_shade_stealth(&shade, 1);
    assert(!capitol_shade_hittable(&shade));

    static Capitol capitol;
    Player player = {0};
    Level level = {0};
    capitol.room = CAPITOL_COLOR_ROOM;
    capitol.door = 3;
    capitol.shade.state = SHADE_STAY_SIT;
    capitol.shade.current_room = 2;
    capitol.shade.pos[0] = 384;
    capitol.shade.clip = "Bs08_StaySit";
    capitol_shade_update(&capitol, &player, &level, NULL, 1.0f / 60);
    assert(capitol.shade.state == SHADE_PRE_ACTION);
    capitol_shade_update(&capitol, &player, &level, NULL, SHADE_PRE_ACTION_TIME);
    assert(capitol.shade.state == SHADE_MOVE_FRONT);
    capitol_shade_update(&capitol, &player, &level, NULL, 0.34f);
    assert(!strcmp(capitol.shade.clip, "Bs08_JumpStart"));
    assert(capitol.shade.pos[0] == 384);
    capitol_shade_update(&capitol, &player, &level, NULL, 0.3f);
    assert(!strcmp(capitol.shade.clip, "Bs08_JumpTop"));
    capitol_shade_update(&capitol, &player, &level, NULL, 0.7f);
    assert(!strcmp(capitol.shade.clip, "Bs08_JumpLandingNormal"));
    assert(capitol.shade.pos[0] == level.plane_x);
    capitol_shade_update(&capitol, &player, &level, NULL, 0.5f);
    assert(capitol.shade.state == SHADE_FIRE_BIT_HERALD);
    capitol_shade_update(&capitol, &player, &level, NULL, 1.0f);
    assert(!strcmp(capitol.shade.clip, "Bs08_JumpLandingNormal") && !capitol.shade.loop);
    capitol.shade.camera[0] = -2100;
    capitol.shade.camera[1] = 1000;
    capitol.shade.pos[1] = 1200;
    capitol.shade.pos[2] = 1700;
    player.y = 1000;
    player.z = 1600;
    capitol_shade_fire_bit(&capitol.shade, &player, 0);
    assert(capitol.shade.bit_from[2] == 1700);
    assert(capitol.shade.bit_to[0] == -1050);
    assert(capitol.shade.bit_to[1] == 1090);
    assert(capitol.shade.bit_to[2] == 1700);
    float bit_model[12];
    for (int direction = -1; direction <= 1; direction += 2) {
        capitol.shade.face = direction;
        capitol_shade_fire_bit(&capitol.shade, &player, 0);
        capitol.shade.face = -direction;
        assert(capitol_bit_pose(&capitol, bit_model));
        assert(bit_model[3] < -0.98f && bit_model[1] > 0.98f);
        assert(bit_model[0] * direction < 0);
    }
    capitol_shade_aim(&capitol.shade, &player, &level);
    assert(capitol.shade.line_end[0] == 0);
    assert(capitol.shade.line_end[1] == player.y);
    assert(capitol.shade.line_dir[0] > 0);
    capitol.shade.decoy = 1;
    capitol.shade.line = 1;
    capitol.shade.line_t = 2;
    float lines[3][2][3];
    assert(capitol_shade_lines(&capitol, lines) == 2);
    assert(lines[1][0][0] == -1050 && lines[1][1][0] == 0);
    FxSystem beacon = {.name = "bs08_beacon"};
    EffectLibrary effects = {.system_count = 1, .systems = &beacon};
    static EffectWorld world;
    fx_world_init(&world, &effects);
    capitol_effects(&capitol, &world, &effects, &player, &level);
    assert(capitol.shade_glow == -1);
    capitol.shade.bit_t = 1.2f;
    capitol_effects(&capitol, &world, &effects, &player, &level);
    const int beacon_handle = capitol.shade_glow;
    assert(beacon_handle >= 0 && fx_alive(&world, beacon_handle));
    capitol.shade.bit = 0;
    capitol_effects(&capitol, &world, &effects, &player, &level);
    assert(capitol.shade_glow == -1 && !fx_alive(&world, beacon_handle));
    static Enemies enemies;
    capitol.shade.state = SHADE_ATTACK;
    capitol.shade.sets_left = capitol.shade.bullets_left = 1;
    capitol.shade.t = capitol.shade.fire_t = 0;
    capitol_shade_update(&capitol, &player, &level, &enemies, 1.0f / 60);
    assert(capitol.shade.state == SHADE_AFTER_ATTACK);
    assert(!strcmp(capitol.shade.clip, "Bs08_DepthShotAttack") && capitol.shade.anim_t == 0);
    capitol_shade_update(&capitol, &player, &level, &enemies, 0.81f);
    assert(!strcmp(capitol.shade.clip, "Bs08_DepthShotStay"));
    memset(&enemies, 0, sizeof(enemies));
    player_init(&player, &level, NULL, 0);
    player.y = player.z = 0;
    const float fire[3] = {0, 0, 64}, drone[3] = {-1000, 0, 64}, target[3] = {0, 0, 64};
    const int shot = enemies_fire_depth(&enemies, fire, drone, target, 2500, 4);
    assert(shot >= 0 && enemies.bullets[shot].pos[0] == 0);
    enemies_update(&enemies, &player, &level, &player.grid, 0.1f);
    assert(enemies.bullets[shot].active && enemies.bullets[shot].pos[0] == -250);
        assert(enemies.event_count == 1 && enemies.events[0].type == EEV_FIRE);
        assert(enemies.events[0].pos[0] == fire[0] && enemies.events[0].pos[1] == fire[1] &&
            enemies.events[0].pos[2] == fire[2]);
    enemies_update(&enemies, &player, &level, &player.grid, 0.35f);
        assert(enemies.event_count == 0);
    assert(enemies.bullets[shot].active && enemies.bullets[shot].depth_leg == 2);
    assert(fabsf(enemies.bullets[shot].pos[0] + 875) < 0.001f);
    enemies_update(&enemies, &player, &level, &player.grid, 0.4f);
    assert(!enemies.bullets[shot].active);
    assert(enemies.event_count > 0 && enemies.events[0].type == EEV_BULLET_HIT);
    player_free(&player);
}

static void capitol_ex_dialogue(const char *directory) {
    char path[1024], error[256];
    StageDialogue data;
    AudioBank audio;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(!stage_dialogue_load(&data, path));
    snprintf(path, sizeof(path), "%s/audio.bin", directory);
    assert(!audio_load(&audio, path, error, sizeof(error)));
    assert(!audio_prepare(&audio, error, sizeof(error)));

    /* Existing saves store record indices; existing voice keys use page indices. */
    static const int saved_ids[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 18, 19, 20, 16};
    assert(data.message_count == (int)(sizeof(saved_ids) / sizeof(*saved_ids)));
    for (int i = 0; i < data.message_count; i++) assert(data.messages[i].id == saved_ids[i]);
    const DialogueMessage *m = &data.messages[dialogue_index(&data, 16)];
    assert(m->kind == DIALOGUE_COMBAT && !m->boss && !m->flags && m->first == 28 && m->count == 2);
    const MessagePage *shade = &data.pages[m->first], *beck = shade + 1;
    assert(!strcmp(shade->name, "Shade") &&
           !strcmp(shade->text, "So will the humans give you a special treat\nfor betraying your own kind, little doggy?"));
    assert(!strcmp(beck->name, "Beck") &&
           !strcmp(beck->text, "You've got it all wrong, Shade!\nI'm here because I want to help you!"));
    assert(!strcmp(shade->cue, "voice_28") && !strcmp(beck->cue, "voice_29"));
    assert(message_cue_duration(&audio, audio_find_cue(&audio, shade->cue)) > 0);
    assert(message_cue_duration(&audio, audio_find_cue(&audio, beck->cue)) > 0);
    audio_free(&audio);
    stage_dialogue_free(&data);
}

static void capitol_rifle_aim(const CapitolShade *shade) {
    const Character *character = shade->model;
    const CharSocket *socket = NULL;
    for (unsigned index = 0; index < character->socket_count; index++)
        if (!strcmp(character->sockets[index].name, "Fire")) socket = &character->sockets[index];
    assert(socket);
    const float *inverse = character->inv_bind[socket->bone];
    float origin[3];
    for (int axis = 0; axis < 3; axis++)
        origin[axis] = -(inverse[9] * inverse[axis * 3] + inverse[10] * inverse[axis * 3 + 1] +
                         inverse[11] * inverse[axis * 3 + 2]);
    for (int decoy = 0; decoy <= shade->decoy; decoy++) {
        float skin[256][12], model[12], fire[3], local_origin[3], breech[3];
        const AnimLayer layer = capitol_shade_layer(shade, character, decoy);
        character_pose(character, NULL, &layer, 1, NULL, 0, 0, skin);
        capitol_shade_model(shade, decoy, model);
        assert(character_socket(character, "Fire", (const float (*)[12])skin, model, fire));
        for (int axis = 0; axis < 3; axis++)
            local_origin[axis] = origin[0] * skin[socket->bone][axis] + origin[1] * skin[socket->bone][axis + 3] +
                                 origin[2] * skin[socket->bone][axis + 6] + skin[socket->bone][axis + 9];
        for (int axis = 0; axis < 3; axis++)
            breech[axis] = local_origin[0] * model[axis] + local_origin[1] * model[axis + 3] +
                           local_origin[2] * model[axis + 6] + model[axis + 9];
        const float barrel_x = fire[0] - breech[0], barrel_y = fire[1] - breech[1];
        const float target_x = shade->bit_to[0] - fire[0], target_y = shade->bit_to[1] - fire[1];
        const float alignment = (barrel_x * target_x + barrel_y * target_y) /
                                (hypotf(barrel_x, barrel_y) * hypotf(target_x, target_y));
        assert(alignment > 0.999f);
    }
}

static void capitol_asset_gun_return(const char *stage_path) {
    const char *separator = strrchr(stage_path, '/');
    assert(separator);
    char level_path[1024], error[256];
    snprintf(level_path, sizeof(level_path), "%.*s/level.bin", (int)(separator - stage_path), stage_path);
    Level level;
    assert(level_load(&level, level_path, error, sizeof(error)) == 0);
    static Capitol stage;
    static Enemies enemies;
    const float positions[] = {9500, 12500, 15500};
    assert(capitol_load(&stage, stage_path));
    for (int gun_index = 0; gun_index < stage.gun_count; gun_index++) {
        const CapitolGun *gun = &stage.guns[gun_index];
        for (int direction = -1; direction <= 1; direction += 2) {
            CapitolGunPath path;
            const float muzzle = direction > 0 ? gun->y0 - GUN_MARGIN : gun->y1 + GUN_MARGIN;
            capitol_gun_trace(&stage, gun, &level, &path, muzzle,
                              gun->min_z + 0.9f * (gun->max_z - gun->min_z), direction, 0, 0);
            const float exit_y = direction > 0 ? gun->y1 + GUN_MARGIN : gun->y0 - GUN_MARGIN;
            if (fabsf(path.pts[path.count - 1][0] - exit_y) >= 0.1f)
                fprintf(stderr, "Incomplete passage %d direction %d: %d points, end %.1f, exit %.1f\n",
                        gun_index, direction, path.count, path.pts[path.count - 1][0], exit_y);
            assert(fabsf(path.pts[path.count - 1][0] - exit_y) < 0.1f);
            int last_bit = -1;
            int chandelier_bounce = 0;
            for (int point = 1; point + 1 < path.count; point++) {
                assert(path.len[point] > path.len[point - 1]);
                if (gun->room == CAPITOL_HALL_A && fabsf(path.pts[point][0] - 11168) < 200 &&
                    path.pts[point][1] > 1900 && path.pts[point][1] < 2200 && path.bit[point] < 0 &&
                    path.pts[point][1] < path.pts[point - 1][1] && path.pts[point + 1][1] > path.pts[point][1]) {
                    chandelier_bounce = 1;
                    printf("Chandelier rebound: direction %d, contact %.1f %.1f\n",
                           direction, path.pts[point][0], path.pts[point][1]);
                }
                for (int previous = 1; previous < point; previous++) {
                    const float separation = hypotf(path.pts[point][0] - path.pts[previous][0],
                                                     path.pts[point][1] - path.pts[previous][1]);
                    const float outgoing_y = path.pts[point + 1][0] - path.pts[point][0];
                    const float outgoing_z = path.pts[point + 1][1] - path.pts[point][1];
                    const float previous_y = path.pts[previous + 1][0] - path.pts[previous][0];
                    const float previous_z = path.pts[previous + 1][1] - path.pts[previous][1];
                    assert(separation > 0.1f || outgoing_y * previous_y + outgoing_z * previous_z <= 0);
                }
                if (path.bit[point] < 0) continue;
                if (path.bit[point] == last_bit)
                    fprintf(stderr, "Repeated relay: gun %d direction %d point %d bit %d\n",
                            gun_index, direction, point, last_bit);
                assert(path.bit[point] != last_bit);
                last_bit = path.bit[point];
                const float outgoing = path.pts[point + 1][0] - path.pts[point][0];
                assert(outgoing * direction > 0);
            }
            if (gun->room == CAPITOL_HALL_A && direction > 0) assert(chandelier_bounce);
        }
    }
    for (int scenario = 0; scenario < 6; scenario++) {
        const int direction = scenario < 3 ? 1 : -1;
        assert(capitol_load(&stage, stage_path));
        memset(&enemies, 0, sizeof(enemies));
        Player player;
        player_init(&player, &level, NULL, 0);
        player.y = positions[scenario % 3];
        player.z = 1664;
        player.hidden = 1;
        capitol_reset(&stage, &player);
        stage.shade.current_room = direction > 0 ? 1 : 2;
        stage.shade.state = SHADE_STAY_SIT;
        stage.room = CAPITOL_HALL_A;
        capitol_gun_update(&stage, &player, &level, &enemies, 0);
        assert(stage.gun_dir == direction && stage.gun_index >= 0);
        const CapitolGun *gun = &stage.guns[stage.gun_index];
        const float muzzle = direction > 0 ? gun->y0 - GUN_MARGIN : gun->y1 + GUN_MARGIN;
        CapitolGunPath path;
        capitol_gun_trace(&stage, gun, &level, &path, muzzle, stage.gun_z, direction, 0, 0);
        assert(path.count > 2 && (path.pts[1][0] - muzzle) * direction > 0);
        int first_bit = -1;
        for (int point = 1; point < path.count; point++) {
            assert(isfinite(path.pts[point][0]) && isfinite(path.pts[point][1]));
            assert(path.len[point] > path.len[point - 1]);
            if (first_bit < 0 && path.bit[point] >= 0) first_bit = point;
        }
        assert(first_bit > 0);
        if (direction > 0) {
            int passed_obstacle = 0;
            for (int point = first_bit + 1; point < path.count; point++) {
                assert(path.pts[point][0] > path.pts[point - 1][0]);
                if (path.pts[point][0] > 11000) {
                    passed_obstacle = 1;
                    break;
                }
            }
            assert(passed_obstacle);
        }
        int spawned = 0, late_spawned = 0;
        for (int frame = 0; frame < 45 * 60; frame++) {
            capitol_gun_update(&stage, &player, &level, &enemies, 1.0f / 60.0f);
            enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60.0f);
            for (int event = 0; event < enemies.event_count; event++) {
                if (enemies.events[event].type != EEV_FIRE) continue;
                assert(stage.gun_dir == direction);
                spawned++;
                late_spawned += frame >= 30 * 60;
            }
        }
        assert(spawned > 0 && late_spawned > 0);
        player_free(&player);
    }
    level_free(&level);
}

static void capitol_asset_encounter(const char *model_path, const char *stage_path) {
    capitol_asset_gun_return(stage_path);
    Character model;
    char error[256];
    assert(character_load(&model, model_path, error, sizeof(error)) == 0);
    assert(model.section_count == 8 && !model.unlit);
    unsigned groups = 0;
    for (unsigned index = 0; index < model.section_count; index++) {
        const CharSection *section = &model.sections[index];
        assert(section->shade >= 0 && (section->flags & BATCH_MASKED));
        assert(!(section->flags & BATCH_BLENDED));
        const unsigned group = CHAR_STEALTH_GROUP(section->flags);
        assert(group >= 1 && group <= 3);
        groups |= 1u << group;
    }
    assert(groups == 14);
    static Capitol capitol;
    static Enemies enemies;
    Level level = {0};
    Player player;
    player_init(&player, &level, NULL, 0);
    player.y = 19769;
    player.z = 1664;
    assert(capitol_load(&capitol, stage_path));
    capitol.room = CAPITOL_COLOR_ROOM;
    capitol.shade.model = &model;
    capitol_shade_reset(&capitol);
    capitol.shade.camera[0] = -2100;
    capitol.shade.camera[1] = 21700;
    FxSystem shell = {.name = "bs08_shell"};
    EffectLibrary effects = {.system_count = 1, .systems = &shell};
    static EffectWorld world;
    static EnemyFx enemy_effects;
    AudioBank bank = {0};
    fx_world_init(&world, &effects);
    enemy_fx_init(&enemy_effects, &effects, &bank);
    int shots = 0, visible_frames = 0;
    unsigned states = 0;
    int previous = -1;
    for (int frame = 0; frame < 20 * 60; frame++) {
        capitol_shade_update(&capitol, &player, &level, &enemies, 1.0f / 60);
        enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
        for (int event = 0; event < enemies.event_count; event++)
            if (enemies.events[event].type == EEV_FIRE) shots++;
        enemy_fx_update(&enemy_effects, &world, NULL, &enemies);
        for (int bullet = 0; bullet < ENEMY_MAX_BULLETS; bullet++) {
            if (!enemies.bullets[bullet].active) continue;
            assert(enemies.bullets[bullet].fx_kind == BULLET_FX_BS08);
            assert(fx_alive(&world, enemy_effects.bullets[bullet]));
            visible_frames++;
        }
        assert(character_clip(&model, capitol.shade.clip) >= 0);
        states |= 1u << capitol.shade.state;
        if (capitol.shade.state != previous) {
            printf("Countershade frame %d state %d clip %s\n", frame, capitol.shade.state, capitol.shade.clip);
            previous = capitol.shade.state;
        }
        if (capitol.shade.state == SHADE_FIRE_BIT_HERALD && capitol.shade.t < SHADE_BEFORE_FIRE_BIT)
            assert(!strcmp(capitol.shade.clip, "Bs08_JumpLandingNormal"));
        if (capitol.shade.state == SHADE_DRAW_LINE && !strcmp(capitol.shade.clip, "Bs08_DepthShotStay")) {
            capitol_rifle_aim(&capitol.shade);
            float lines[3][2][3];
            const int count = capitol_shade_lines(&capitol, lines);
            assert(count == 1 || count == 2);
            if (count == 2) {
                assert(!memcmp(lines[1][0], capitol.shade.bit_to, sizeof(lines[1][0])));
                assert(!memcmp(lines[1][1], capitol.shade.line_end, sizeof(lines[1][1])));
            }
        }
        if (frame == 2 * 60) assert(capitol.shade.state == SHADE_PRE_ACTION);
        if (frame == 5 * 60) assert(capitol.shade.state == SHADE_FIRE_BIT_HERALD);
    }
    for (int state = SHADE_STAY_SIT; state <= SHADE_ATTACK_RETURN; state++)
        assert(states & (1u << state));
    assert(capitol.shade.current_room != 2 && player.health == PLAYER_MAX_HEALTH);
    assert(shots >= 3 && shots <= 9 && shots % 3 == 0 && visible_frames > shots);

    /* Resetting at a restored boss-door position leaves the hunt behind. */
    capitol_place(&player, &level, capitol.boss_entry[1], capitol.boss_entry[2]);
    capitol_reset(&capitol, &player);
    assert(capitol.room == CAPITOL_BOSS_FLOOR && capitol.transfer == 4);
    assert(capitol.shade.state == SHADE_OFF && !capitol_locks_input(&capitol));
    character_free(&model);
    player_free(&player);
}

static void radio_tower_enemy_assets(const char *directory) {
    char path[1024], error[256];
    Character model;
    static const char *const enemy_assets[4] = {"zk26", "zk27", "zk27lshield", "zk27rshield"};
    for (unsigned index = 0; index < 4; index++) {
        snprintf(path, sizeof(path), "%s/%s.bin", directory, enemy_assets[index]);
        assert(character_load(&model, path, error, sizeof(error)) == 0);
        assert(model.vertex_count && model.bone_count && model.clip_count);
        if (index >= 2) assert(model.clip_count == 5);
        if (index == 0) {
            static Enemies enemies;
            const Character *models[ENEMY_TYPES] = {[ENEMY_ZK26] = &model, [ENEMY_ZK26DIV] = &model};
            const Level level = {0};
            const EnemyPlacement placement = {.type = "zk26", .pos = {0, 500, 1000}, .facing = 1};
            enemies_init_stage(&enemies, &level, models, &placement, 1);
            Player player;
            player_init(&player, &level, NULL, 0);
            player.y = player.previous_y = 700;
            player.z = player.previous_z = 936;
            enemies_update(&enemies, &player, &level, &player.grid, 0);
            assert(enemies.count == 2 && enemies.e[0].health == 80);
            const Enemy *child = &enemies.e[enemies.e[0].satellites[0]];
            assert(child->carry == 0 && child->health == 80 && !enemy_counts(child));
            assert(child->y == enemies.e[0].y && child->z == enemies.e[0].z);
            assert(fabsf(child->yaw - enemies.e[0].yaw - 3.14159265f) < 0.001f);
            enemy_remove(&enemies, 0);
            enemies_update(&enemies, &player, &level, &player.grid, 0);
            assert(!child->alive);
            enemies_reset(&enemies);
            enemies_update(&enemies, &player, &level, &player.grid, 0);
            assert(enemies.count == 2 && enemies.e[0].alive && enemies.e[1].alive);
            int separated = 0, rejoined = 0;
            for (int frame = 0; frame < 600 && !rejoined; frame++) {
                enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
                if (enemies.e[0].state == EST_ATTACK) {
                    separated = 1;
                    assert(enemies.e[0].laser_length > 0);
                    assert(fabsf(enemies.e[0].charge - 330) < 0.01f);
                    assert(fabsf(child->y - enemies.e[0].y - 330) < 0.01f);
                }
                rejoined = separated && enemies.e[0].state == EST_IDLE;
            }
            assert(separated && rejoined && enemies.e[0].charge == 0);
            Enemy *parent = &enemies.e[0];
            parent->charge = 330;
            parent->state = EST_ATTACK;
            enemies_update(&enemies, &player, &level, &player.grid, 0);
            const int before = parent->health;
            player.shots[0] = (Shot){.active = 1, .swept = 1, .dir = -1, .previous_y = child->y + 100,
                .previous_z = child->z, .pos = {0, child->y, child->z}};
            enemies_update(&enemies, &player, &level, &player.grid, 0);
            assert(parent->health < before && child->health == parent->health);
            assert(parent->state == EST_ATTACK && parent->charge == 330);
            enemy_weaken(&enemies, parent->satellites[0]);
            assert(enemy_weakened(parent) && enemy_weakened(child));
            assert(parent->laser_length == 0);
            assert(parent->state == EST_DAMAGE && parent->anim == EA_DAMAGE);
            for (int frame = 0; frame < 90; frame++)
                enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
            assert(parent->state == EST_WEAK && parent->anim == EA_WEAK);
            for (int variant = 0; variant < 8; variant++) {
                EnemyPlacement oriented = placement;
                oriented.flags = (uint32_t)variant << 8;
                enemies_init_stage(&enemies, &level, models, &oriented, 1);
                enemies_update(&enemies, &player, &level, &player.grid, 0);
                parent = &enemies.e[0];
                child = &enemies.e[parent->satellites[0]];
                separated = rejoined = 0;
                for (int frame = 0; frame < 600 && !rejoined; frame++) {
                    enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
                    assert(child->to.time == parent->to.time && child->from.time == parent->from.time);
                    if (parent->state == EST_ATTACK) {
                        separated = 1;
                        assert(fabsf(parent->charge - 330) < 0.01f);
                        assert(fabsf(child->y - parent->y - (variant & 1 ? 0 : 330)) < 0.01f);
                        assert(fabsf(child->z - parent->z - (variant & 1 ? 330 : 0)) < 0.01f);
                        float transform[12];
                        enemy_model(&enemies, parent, transform);
                        assert(fabsf(transform[variant & 1 ? 5 : 4] + 1) < 0.001f);
                        assert(fabsf(parent->laser_from[0] - parent->laser_to[0]) < 0.01f);
                        float bounds[4];
                        enemy_collision_box(parent, bounds);
                        assert(fabsf(bounds[2] - bounds[0] - (variant & 1 ? 100 : 60)) < 0.01f);
                        assert(fabsf(bounds[3] - bounds[1] - (variant & 1 ? 60 : 100)) < 0.01f);
                        assert(fabsf((bounds[0] + bounds[2]) * 0.5f - parent->y + (variant & 1 ? 0 : 25)) < 0.01f);
                        assert(fabsf((bounds[1] + bounds[3]) * 0.5f - parent->z + (variant & 1 ? 25 : 0)) < 0.01f);
                        enemy_collision_box(child, bounds);
                        assert(fabsf((bounds[0] + bounds[2]) * 0.5f - child->y - (variant & 1 ? 0 : 25)) < 0.01f);
                        assert(fabsf((bounds[1] + bounds[3]) * 0.5f - child->z - (variant & 1 ? 25 : 0)) < 0.01f);
                    }
                    rejoined = separated && parent->state == EST_IDLE;
                }
                assert(separated && rejoined);
                assert(!parent->attack_collision && !child->attack_collision);
                parent->state = EST_DROP;
                parent->freeze = 2;
                parent->freeze_tick = 1;
                enemies_update(&enemies, &player, &level, &player.grid, 0.01f);
                assert(fabsf(parent->charge - 6) < 0.001f);
            }
            EffectLibrary library;
            snprintf(path, sizeof(path), "%s/effects.bin", directory);
            assert(effects_load(&library, path, error, sizeof(error)) == 0);
            const AudioBank bank = {0};
            static EffectWorld world;
            static FxVertex vertices[32768];
            FxDraw draws[64];
            EnemyFx effects;
            const float camera[3] = {3000, 0, 96}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
            for (int axis = 1; axis <= 2; axis++) {
                fx_world_init(&world, &library);
                enemy_fx_init(&effects, &library, &bank);
                assert(effects.sys_zk26_laser >= 0);
                enemies.event_count = 0;
                parent->freeze = 0;
                parent->laser_length = 330;
                memset(parent->laser_from, 0, sizeof(parent->laser_from));
                memset(parent->laser_to, 0, sizeof(parent->laser_to));
                parent->laser_to[axis] = 330;
                enemy_fx_update(&effects, &world, NULL, &enemies);
                int instance = -1;
                for (int slot = 0; slot < FX_MAX_INSTANCES; slot++)
                    if (world.inst[slot].alive && world.inst[slot].system == effects.sys_zk26_laser) instance = slot;
                assert(instance >= 0);
                for (int component = 0; component < 3; component++)
                    assert(fabsf(world.inst[instance].rot[6 + component] - (component == axis ? 1 : 0)) < 0.001f);
                fx_update(&world, 1.0f / 30);
                uint32_t count = 0;
                const uint32_t built = fx_build(&world, camera, right, up, vertices, 32768, draws, 64, &count);
                assert(built > 0 && count > 0);
                for (uint32_t vertex = 0; vertex < built; vertex++) {
                    assert(vertices[vertex].color[3] <= 64);
                    assert(abs((int)vertices[vertex].color[0] - vertices[vertex].color[1]) <= 60);
                    assert(abs((int)vertices[vertex].color[1] - vertices[vertex].color[2]) <= 60);
                }
                parent->laser_length = 0;
                enemy_fx_update(&effects, &world, NULL, &enemies);
                assert(!world.inst[instance].alive && effects.laser[0] < 0);
            }
            effects_free(&library);
            player_free(&player);
        }
        if (index == 1) {
            assert(enemy_type_named("zk27") == ENEMY_ZK27);
            static Enemies enemies;
            const Character *models[ENEMY_TYPES] = {[ENEMY_ZK27] = &model};
            const Level level = {0};
            const EnemyPlacement placement = {.type = "zk27", .pos = {0, 500, 1000}, .facing = 1};
            enemies_init_stage(&enemies, &level, models, &placement, 1);
            assert(enemies.count == 1 && enemies.e[0].health == 64);
            assert(model.bone_count <= 64);
            float pose_before[64][12], pose_after[64][12];
            enemy_pose(&enemies, &enemies.e[0], pose_before);
            enemies.e[0].roll = 90;
            enemy_pose(&enemies, &enemies.e[0], pose_after);
            int rotated = 0;
            for (uint32_t bone = 0; bone < model.bone_count; bone++) {
                if (model.bone_flags[bone] & BONE_SHOT) {
                    if (memcmp(pose_before[bone], pose_after[bone], sizeof(pose_before[bone]))) rotated++;
                } else assert(!memcmp(pose_before[bone], pose_after[bone], sizeof(pose_before[bone])));
            }
            assert(rotated > 0);
            enemies_reset(&enemies);
            static const int actions[] = {EA_STAY, EA_BRAKE, EA_HERALD, EA_OMEN, EA_ATTACK, EA_RETURN,
                EA_BACK_START, EA_BACK, EA_BACK_STOP, EA_DAMAGE};
            for (unsigned action = 0; action < sizeof(actions) / sizeof(actions[0]); action++)
                assert(enemies.clips[ENEMY_ZK27][actions[action]] >= 0);
            Player player;
            player_init(&player, &level, NULL, 0);
            player.y = 900;
            player.z = 936;
            player.previous_y = player.y;
            player.previous_z = player.z;
            assert(fabsf(enemies.e[0].z - (1016 - 200 * 1.73205f / 3)) < 0.001f);
            for (int frame = 0; frame < 120; frame++)
                enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
            assert(enemies.e[0].state == EST_OMEN);
            assert(fabsf(enemies.e[0].y - 400) < 0.01f);
            assert(fabsf(enemies.e[0].z - (1016 + 200 * 1.73205f / 6)) < 0.01f);
            enemies_reset(&enemies);
            assert(enemies.e[0].y == 500 && enemies.e[0].state == EST_IDLE && enemies.e[0].shots == 1);
            enemies.e[0].dont_move = 1;
            enemies_reset(&enemies);
            for (int frame = 0; frame < 120; frame++)
                enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
            assert(enemies.e[0].y == 500 && enemies.e[0].z == 1016);
            Character shields[2];
            for (int side = 0; side < 2; side++) {
                snprintf(path, sizeof(path), "%s/zk27%cshield.bin", directory, side ? 'r' : 'l');
                assert(character_load(&shields[side], path, error, sizeof(error)) == 0);
                enemies.models[side ? ENEMY_ZK27R : ENEMY_ZK27L] = &shields[side];
                const int type = side ? ENEMY_ZK27R : ENEMY_ZK27L;
                enemies.clips[type][EA_STAY] = character_clip(&shields[side], "Zk27_SL_Stay");
                enemies.clips[type][EA_OMEN] = character_clip(&shields[side], "Zk27_SL_AttackHerald1");
                enemies.clips[type][EA_HERALD] = character_clip(&shields[side], "Zk27_SL_AttackHerald2");
                enemies.clips[type][EA_ATTACK] = character_clip(&shields[side], "Zk27_SL_Attack");
                enemies.clips[type][EA_RETURN] = character_clip(&shields[side], "Zk27_SL_Depot");
            }
            enemies_reset(&enemies);
            enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
            assert(enemies.count == 3);
            for (int side = 0; side < 2; side++) {
                const Enemy *shield = &enemies.e[enemies.e[0].satellites[side]];
                float socket[3];
                assert(enemy_socket(&enemies, &enemies.e[0], side ? "R_weapon" : "L_weapon", socket));
                assert(shield->alive && shield->carry == 0);
                assert(fabsf(shield->y - socket[1]) < 0.001f && fabsf(shield->z - socket[2]) < 0.001f);
                float transform[12], aim[3], up[3];
                enemy_model(&enemies, shield, transform);
                assert(enemy_socket(&enemies, &enemies.e[0], side ? "R_weapon_Aim" : "L_weapon_Aim", aim));
                assert(enemy_socket(&enemies, &enemies.e[0], side ? "R_weapon_Up" : "L_weapon_Up", up));
                float aim_length = 0, up_length = 0;
                for (int axis = 0; axis < 3; axis++) {
                    aim[axis] -= socket[axis];
                    up[axis] -= socket[axis];
                    aim_length += aim[axis] * aim[axis];
                    up_length += up[axis] * up[axis];
                    assert(fabsf(transform[9 + axis] - socket[axis]) < .001f);
                }
                for (int axis = 0; axis < 3; axis++) {
                    assert(fabsf(transform[3 + axis] - aim[axis] / sqrtf(aim_length)) < .001f);
                    assert(fabsf(transform[6 + axis] - up[axis] / sqrtf(up_length)) < .001f);
                }
            }
            int attacks[2] = {-1, -1}, caught = 0;
            for (int frame = 0; frame < 600 && !caught; frame++) {
                enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
                for (int side = 0; side < 2; side++) {
                    const Enemy *shield = &enemies.e[enemies.e[0].satellites[side]];
                    if (shield->phase == 3 && attacks[side] < 0) attacks[side] = frame;
                    if (shield->phase == 3) {
                        const float travel = hypotf(shield->y - shield->area[0], shield->z - shield->area[1]);
                        assert(fabsf(travel - (1400 * shield->charge - 500 * shield->charge * shield->charge)) < 0.01f);
                    }
                    if (shield->phase == 4 && shield->wait == 0) assert(shield->state_time < 2.52f);
                }
                caught = enemies.e[0].state == EST_BACK_STOP;
            }
            assert(caught && attacks[1] >= 0 && attacks[0] - attacks[1] >= 53 && attacks[0] - attacks[1] <= 55);
            Enemy *shield = &enemies.e[enemies.e[0].satellites[0]];
            shield->y = enemies.e[0].y - 200;
            shield->z = enemies.e[0].z;
            player.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .powered = 1,
                .previous_y = shield->y - 100, .previous_z = shield->z, .pos = {0, enemies.e[0].y + 100, shield->z}};
            enemies_update(&enemies, &player, &level, &player.grid, 0);
            assert(!player.shots[0].active && enemies.e[0].health == 64);
            enemy_weaken(&enemies, 0);
            shield->y = enemies.e[0].y - 200;
            shield->z = enemies.e[0].z;
            player.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1,
                .previous_y = shield->y - 100, .previous_z = shield->z, .pos = {0, enemies.e[0].y + 100, shield->z}};
            enemies_update(&enemies, &player, &level, &player.grid, 0);
            assert(enemies.e[0].health < 64);
            enemies_reset(&enemies);
            memset(player.shots, 0, sizeof(player.shots));
            int interrupted = 0;
            caught = 0;
            for (int frame = 0; frame < 900 && !caught; frame++) {
                enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
                const Enemy *right = &enemies.e[enemies.e[0].satellites[1]];
                if (!interrupted && right->phase == 3) {
                    enemy_weaken(&enemies, 0);
                    assert(enemies.e[0].state == EST_DAMAGE && enemies.e[0].resume == EST_ATTACK);
                    interrupted = 1;
                }
                caught = enemies.e[0].state == EST_BACK_STOP;
            }
            assert(interrupted && caught && enemy_weakened(&enemies.e[0]));
            enemies_reset(&enemies);
            enemies_update(&enemies, &player, &level, &player.grid, 0);
            shield = &enemies.e[enemies.e[0].satellites[1]];
            shield->phase = 3;
            shield->y = shield->area[0] = 600;
            shield->z = shield->area[1] = 1000;
            shield->up_y = 1;
            shield->up_z = 0;
            shield->move_speed = 1;
            shield->area[2] = 1400;
            shield->area[3] = 1000;
            const float wall_segments[1][4] = {{650, 500, 650, 1500}};
            const Level wall_level = {.segments = wall_segments, .segment_count = 1};
            player_free(&player);
            player_init(&player, &wall_level, NULL, 0);
            enemies_update(&enemies, &player, &wall_level, &player.grid, 1.0f / 60);
            assert(shield->phase == 4 && shield->y == 600 && shield->area[2] == 600);
            enemy_remove(&enemies, 0);
            enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
            assert(!enemies.e[1].alive && !enemies.e[2].alive);
            for (int side = 0; side < 2; side++) character_free(&shields[side]);
            player_free(&player);
        }
        character_free(&model);
    }
}

static void radio_middle_playable(const char *directory, const Character *const models[RADIO_MIDDLE_MODELS],
                                  const RadioAirship *source) {
    char path[1024], error[256];
    Character beck;
    snprintf(path, sizeof(path), "%s/../../beck.bin", directory);
    assert(!character_load(&beck, path, error, sizeof(error)));
    EffectLibrary effects;
    snprintf(path, sizeof(path), "%s/../../effects.bin", directory);
    assert(!effects_load(&effects, path, error, sizeof(error)));
    assert(effects_find(&effects, "bs15_smoke") >= 0);
    const int attempts = getenv("MN9_TEST_CORE_SURVIVAL") ? 3 : 2;
    for (int official = 0; official < 2; official++)
    for (int attempt = 0; attempt < attempts; attempt++) for (int rate = 30; rate <= 120; rate *= 2) {
        Level level;
        snprintf(path, sizeof(path), "%s/level.bin", directory);
        assert(!level_load(&level, path, error, sizeof(error)));
        RadioTower radio;
        snprintf(path, sizeof(path), "%s/hooks.bin", directory);
        assert(radio_tower_load(&radio, &level, path));
        RadioAirship flight = *source;
        flight.deck_mover = -1;
        assert(radio_airship_deck_attach(&flight, &level));
        static RadioMiddleScene scene;
        memcpy(scene.models, models, sizeof(scene.models));
        radio_middle_scene_reset(&scene);
        Player player;
        player_init(&player, &level, &beck, 0);
        player.unlimited_life = attempt != 2;
        static Enemies projectiles;
        memset(&projectiles, 0, sizeof(projectiles));
        static EffectWorld world;
        fx_world_init(&world, &effects);
        static RadioEvent event;
        snprintf(path, sizeof(path), "%s/event.bin", directory);
        assert(radio_event_load(&event, path, official));
        for (unsigned index = 0; index < radio.count; index++) {
            const RadioHook *hook = &radio.hooks[index];
            if (!(hook->mode & 8)) continue;
            player.hang = HANG_HOOK;
            player.hook = hook->volume;
            player.y = player.previous_y = hook->position[1];
            player.z = player.previous_z = hook->position[2] - 185;
            player.vy = player.vz = 0;
            player.grounded = 0;
        }
        unsigned absorbed = 0;
        unsigned detached = 0;
        int final_blast = 0;
        unsigned pickups = 0;
        float next_shot = 0;
        int core_started = 0;
        for (int frame = 0; frame < rate * 135 && !radio.middle_exited; frame++) {
            const float dt = 1.0f / rate;
            PlayerInput input = {0};
            int target = scene.boss.state == RADIO_MIDDLE_HEAD ? 0 : scene.boss.state == RADIO_MIDDLE_CORE ? 4 : -1;
            if (scene.boss.state == RADIO_MIDDLE_BACK)
                for (int gun = 3; gun > 0; gun--) if (radio_middle_health(&scene, gun)->health > 0) target = gun;
            float bounds[4], position[3];
            if (attempt != 1 && target >= 0 && radio_middle_box(&scene, target, bounds, position)) {
                const int weak = radio_middle_health(&scene, target)->weak;
                const float desired = position[1] - 300;
                if (player.grounded && fabsf(player.y - desired) > 20) input.move = player.y < desired ? 1 : -1;
                else if (player.grounded) {
                    input.jump_pressed = 1;
                    input.move = player.y < position[1] ? 1 : -1;
                }
                input.jump_held = 1;
                if (!weak && frame * dt >= next_shot) {
                    input.shoot_pressed = 1;
                    next_shot = frame * dt + 1.0f / 6;
                }
                input.dash_pressed = weak && !player.grounded && !player.dashing &&
                    player.z + 128 > bounds[1] && player.z < bounds[3];
                if (attempt == 2 && input.dash_pressed) input.move = player.y < position[1] ? 1 : -1;
                input.dash_held = input.dash_pressed || player.dashing;
            }
            if (scene.route == 6 && !radio.middle_exiting) {
                for (unsigned index = 0; index < radio.count; index++) {
                    const RadioHook *hook = &radio.hooks[index];
                    if (!(hook->mode & 16)) continue;
                    const float y = hook->position[1] + oil_key_curve(&hook->curve, hook->curve.length, 1);
                    if (fabsf(player.y - y) > 15) input.move = player.y < y ? 1 : -1;
                    else input.jump_pressed = player.grounded && hook->curve.time >= hook->curve.length;
                    input.jump_held = 1;
                }
            }
            player.demo = 0;
            radio_tower_update(&radio, &level, &player, NULL, dt);
            radio_middle_scene_update(&scene, &radio, &flight, &level, &player, dt);
            if (attempt == 2 && radio.middle_arrived && !core_started) {
                core_started = 1;
                scene.boss.position[0] = 50;
                scene.boss.position[1] = 950;
                scene.boss.position[2] = 550;
                scene.boss.head.health = 0;
                for (int gun = 0; gun < 3; gun++) scene.boss.guns[gun].health = 0;
                scene.boss.lost_parts = (1u << 1) | (1u << 2) | (1u << 4) | (1u << 5);
                scene.visible = 0;
                radio_middle_state(&scene.boss, RADIO_MIDDLE_CORE);
            }
            pickups += scene.reward_pickups;
            radio_middle_projectiles(&scene, &projectiles);
            detached |= scene.debris_started;
            final_blast |= scene.shake_time > 0;
            for (unsigned part = 1; part < RADIO_MIDDLE_PARTS; part++) {
                const RadioMiddleDebris *debris = &scene.debris[part];
                if (!debris->active) continue;
                assert(scene.visible & (1u << part));
                assert(debris->age < (part == 1 ? .7f : 5));
                for (int axis = 0; axis < 12; axis++) assert(isfinite(scene.matrix[part][axis]));
            }
            player_update(&player, &level, &beck, &input, dt);
            radio_middle_scene_combat(&scene, &player);
            enemies_update(&projectiles, &player, &level, &player.grid, dt);
            radio_middle_scene_fire(&scene, &projectiles, &player, dt);
            radio_middle_feedback(&scene, &player, &world, NULL);
            fx_update(&world, dt);
            radio_event_after(&event, &scene, &radio, &flight, &level, &player, NULL, NULL, event.started, dt);
            if (attempt == 1 && scene.clock >= flight.pawn_movement[1].length + 1.1f)
                assert(event.started);
            assert(!scene.shot_sounds && !scene.missile_sounds);
            if (scene.boss.state == RADIO_MIDDLE_CORE) {
                assert(scene.boss.facing == -1 && radio_middle_gauge(&scene));
                float tint[3];
                radio_middle_tint(&scene, 3, tint);
                if (scene.boss.health.weak) {
                    assert(scene.weak_fx[4] && fx_alive(&world, scene.weak_fx[4] - 1));
                    if (radio_middle_white(&scene, 3)) assert(tint[0] == 1 && tint[1] == 1 && tint[2] == 1);
                    else assert(tint[2] == 1 && tint[1] < .71f);
                } else assert(tint[0] == 1 && tint[1] == 1 && tint[2] == 1);
            }
            absorbed |= scene.absorbed;
            if (player.dead_time > 0) fprintf(stderr, "Radio death attempt=%d rate=%d time=%.2f route=%d core=%d accumulation=%d player=(%.1f %.1f)\n",
                attempt, rate, frame * dt, scene.route, scene.boss.health.health, scene.boss.health.accumulation,
                player.y - scene.ship[1], player.z - scene.ship[2]);
            assert(!player.dead_time);
            if (attempt == 1 && scene.boss.state == RADIO_MIDDLE_ESCAPE && !scene.route) {
                assert(scene.boss.clock < 112 && !scene.boss.lost_parts);
                assert((scene.visible & 63u) == 63u);
            }
            if (scene.boss.state == RADIO_MIDDLE_HEAD) {
                assert(radio_middle_box(&scene, 0, bounds, position));
                assert(fabsf(position[1] - scene.ship[1] - 950) < 15);
            }
        }
        fprintf(stderr, "Radio middle physical fight %d Hz: state=%d absorbed=%u core=%d\n",
            rate, scene.boss.state, absorbed, scene.boss.core_dead);
        fprintf(stderr, "Radio middle exit %d Hz, official=%d: route=%d exited=%d player=(%.1f %.1f %.1f)\n",
            rate, official, scene.route, radio.middle_exited, player.plane_x, player.y, player.z);
        assert(radio.middle_arrived && radio.middle_exited);
        if (attempt == 1) {
            assert(!absorbed && !scene.boss.core_dead && scene.boss.escape_requested);
            assert(!pickups);
            assert(event.ended && scene.route == 6 && radio.middle_exit_ready && !player.demo);
        } else if (attempt == 2) {
            assert(absorbed == 16 && scene.boss.core_dead && player.health > 0 && !player.unlimited_life);
            assert(pickups >= 1);
            fprintf(stderr, "Radio normal-health core %d Hz: player HP=%d\n", rate, player.health);
        } else {
            assert((absorbed & 17u) == 17u && scene.boss.core_dead && scene.boss.state == RADIO_MIDDLE_DEAD);
            for (int gun = 0; gun < 3; gun++) assert(!scene.boss.guns[gun].health);
            assert(detached == ((1u << 1) | (0x1ffu << 4)) && final_blast);
            assert(scene.spark_phase == 12 && scene.smoke_mask == 511);
            unsigned absorbed_count = 0;
            for (unsigned target = 0; target < 5; target++) absorbed_count += !!(absorbed & (1u << target));
            assert(pickups >= absorbed_count);
        }
        assert(!radio_middle_gauge(&scene));
        radio_middle_stop_feedback(&scene, &world, NULL);
        for (int target = 0; target < 5; target++) assert(!scene.weak_fx[target]);
        player.event_count = 1;
        player.events[0].type = PEV_WARP;
        radio_event_respawn(&event, &scene, &radio, &flight, &level, &player, NULL, &world, NULL);
        assert(player_has_event(&player, PEV_WARP) && event.ended && radio.middle_exited);
        scene.active = 1;
        scene.route = 5;
        event.active = event.started = event.hook_message = 1;
        event.flyby = 2;
        radio.middle_started = 1;
        level.plane_x = player.plane_x = -6000;
        player.events[0].type = PEV_RESPAWN;
        radio_event_respawn(&event, &scene, &radio, &flight, &level, &player, NULL, &world, NULL);
        assert(!scene.active && !scene.route && !event.active && !event.started && !event.hook_message && !event.flyby);
        assert(!radio.middle_started && !radio.middle_exited && player.plane_x == radio.plane_x);
        player_free(&player);
        level_free(&level);
    }
    character_free(&beck);
    effects_free(&effects);
}

/* Map09_RAT12 SubSeq_BossBattleStartScene with the real dialogue bank: TVEff, MS0013 at TVEffWait, BossAppearing's
   circle, MS0014 at BossNotifyState 2, the walk to the start point, BattlePose on MS0015's end, then the card. */
static void radio_aviator_intro(const char *directory) {
    char path[1024], error[256];
    Level level;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(!level_load(&level, path, error, sizeof(error)));
    static StageDialogue dialogue;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(!stage_dialogue_load(&dialogue, path));
    for (int id = 13; id <= 17; id++) assert(dialogue_index(&dialogue, id) >= 0);
    Character model;
    snprintf(path, sizeof(path), "%s/../../bs06.bin", directory);
    assert(!character_load(&model, path, error, sizeof(error)));
    assert(dialogue.messages[dialogue_index(&dialogue, 15)].kind == DIALOGUE_AFTER);
    assert(dialogue.messages[dialogue_index(&dialogue, 17)].kind == DIALOGUE_COMBAT);
    assert(dialogue_index(&dialogue, 19) >= 0 && dialogue.messages[dialogue_index(&dialogue, 19)].kind == DIALOGUE_DEFEATED);
    for (int rate = 30; rate <= 120; rate *= 2) {
        for (int skip = 0; skip < 2; skip++) {
            const float dt = 1.0f / rate;
            Player player;
            player_init(&player, &level, NULL, 0);
            player.y = 3648.3f;
            player.z = 67936;
            player.demo = 1;
            static BossBs05 boss;
            static Enemies enemies;
            static Crates crates;
            static StageDialogueRun run;
            memset(&enemies, 0, sizeof(enemies));
            memset(&crates, 0, sizeof(crates));
            stage_dialogue_reset(&run, &dialogue, NULL, NULL);
            bs06_init_stage(&boss, &player.grid, &level, NULL);
            boss.d6.model = &model;
            bs05_start(&boss, NULL, &crates, &player.grid);
            radio_boss_intro_begin(&boss, &run);
            const Bs06Camera *drone = &boss.d6.drones[0];
            assert(drone->active && drone->intro == 1);
            int health = BS06_HEALTH;
            Camera cam = {0};
            assert(boss.plane_x + boss.d6.x == -2418 && boss.y == 3675 && boss.z == 68117 && bs06_tv_frame(&boss) == 0);
            assert(!radio_boss_skip(&boss, &run, NULL));
            for (float t = 0; t < 1; t += dt) {
                bs06_update(&boss, &player, &enemies, NULL, &health, dt);
                radio_boss_intro_dialogue(&boss, &run);
            }
            assert(boss.hold && stage_dialogue_busy(&run, 13) && bs06_tv_frame(&boss) >= 59);
            arena_boss_camera(STAGE_RADIO_TOWER, &boss, dt, &cam);
            assert(fabsf(cam.pos[0] + 2668) < 20 && fabsf(cam.pos[1] - 3675) < 20 && fabsf(cam.pos[2] - 68272) < 20);
            /* the TV close-up: Center + 500 along its forward turned -90, behind Aviator's right shoulder */
            const float drone_x = boss.plane_x + drone->x, aviator_x = boss.plane_x + boss.d6.x;
            assert(drone_x - aviator_x > 300 && drone->y - boss.y > 100 && drone->y - boss.y < 300);
            assert(fabsf(drone->yaw - (boss.d6.intro_yaw - .523598776f)) < .01f);
            if (skip) {
                assert(radio_boss_skip(&boss, &run, NULL));
                assert(boss.d6.intro_phase == BS06_INTRO_POSE && bs06_tv_frame(&boss) < 0 && !stage_dialogue_busy(&run, 13));
                assert(boss.y == 4250 && boss.z == 68532 && boss.d6.x == 0);
                for (float t = 0; t < 1.2f && boss.state == BS05_INTRO; t += dt)
                    bs06_update(&boss, &player, &enemies, NULL, &health, dt);
                assert(boss.state == BS06_STAY && drone->intro == 3);
                player_free(&player);
                continue;
            }
            run.ended_id = 13;
            radio_boss_intro_dialogue(&boss, &run);
            run.ended_id = -1;
            assert(boss.d6.intro_phase == BS06_INTRO_APPEAR && bs06_tv_frame(&boss) < 0);
            float lowest = 1e9f;
            for (float t = 0; t < 3.1f; t += dt) {
                bs06_update(&boss, &player, &enemies, NULL, &health, dt);
                radio_boss_intro_dialogue(&boss, &run);
                lowest = fminf(lowest, fabsf(boss.d6.x));
            }
            /* 450 radius around Beck after the spiral, 100 higher, the depth crossing his plane */
            assert(boss.d6.intro_phase == BS06_INTRO_STAY && stage_dialogue_busy(&run, 14));
            assert(fabsf(boss.y - player.y - 225) < 10 && fabsf(boss.z - 68217) < 1 && lowest < 50);
            for (float t = 0; t < 6; t += dt) bs06_update(&boss, &player, &enemies, NULL, &health, dt);
            assert(boss.d6.intro_phase == BS06_INTRO_WAIT && boss.hold && boss.state == BS05_INTRO);
            assert(drone->intro == 2 && drone->vx == 0 && drone->vy == 0 && drone->vz == 0);
            assert(fabsf(boss.y - 4250) < 1 && fabsf(boss.z - 68532) < 1);
            run.ended_id = 15;
            radio_boss_intro_dialogue(&boss, &run);
            run.ended_id = -1;
            boss.hold = 0;
            bs06_update(&boss, &player, &enemies, NULL, &health, dt);
            assert(boss.d6.intro_phase == BS06_INTRO_POSE && !boss.hold && boss.intro_t >= 0);
            for (float t = 0; t < 7 && boss.state == BS05_INTRO; t += dt) {
                boss.hold = 0;
                bs06_update(&boss, &player, &enemies, NULL, &health, dt);
            }
            assert(boss.state == BS06_STAY && boss.y == 4250);
            float camera_goal[3];
            bs06_camera_goal(&boss, camera_goal);
            assert(boss.arena[1] == 68064 && boss.d6.camera_floor == 67936);
            assert(fabsf(camera_goal[0] + 2668) < .1f && camera_goal[1] == 3675 && camera_goal[2] == 68271);
            assert(fabsf(2 * atanf(1 / arena_boss_card_camera(STAGE_RADIO_TOWER, &boss, &cam)) / .017453293f - 45) < .01f);
            assert(drone->active && drone->intro == 3 && fabsf(drone->yaw + 1.5707963f) < 1e-4f);
            assert(fabsf(drone->y - boss.y - 353.55f) < 80);
            for (int frame = 0; frame < 3 * rate; frame++) {
                bs06_update(&boss, &player, &enemies, NULL, &health, dt);
                if (boss.fight_t < 1.2f) assert(drone->active && drone->state != 3);
                else if (boss.fight_t < 2.7f) assert(drone->active && drone->state == 3);
            }
            assert(!drone->active);
            int hunt_drone = 0;
            for (unsigned index = 0; index < 4; index++)
                hunt_drone += boss.d6.drones[index].active && !boss.d6.drones[index].intro;
            assert(hunt_drone == 1);
            if (rate == 30) {
                /* The defeat scene: BossKilledReturnCamera / Note_6 / Note_7, no gauge, MS0019 before EffectClear. */
                static TutorialBoss finish;
                memset(&finish, 0, sizeof(finish));
                const ResultThresholds thresholds = {0};
                arena_boss_finish(STAGE_RADIO_TOWER, &finish, &boss, NULL, &player, &thresholds, 0, NULL, NULL);
                assert(!memcmp(finish.finish_camera, bs06_return_camera, sizeof(bs06_return_camera)));
                assert(fabsf(finish.finish_angles[1] - 2545 * 6.2831853f / 65536) < 1e-5f && finish.finish_angles[2] < 0);
                assert(finish.defeat_scene && finish.scene_beck[0] == BS06_RETURN_BECK_Y);
                finish.step = BOSS_DEFEAT;
                arena_boss_finish_update(STAGE_RADIO_TOWER, &finish, &boss, &enemies, &run);
                assert(boss.d6.end_scene && boss.state == BS06_DEFEATED && boss.facing == -1);
                assert(boss.y == bs06_return_boss[0] && boss.z == bs06_return_boss[1] && !arena_boss_gauge(STAGE_RADIO_TOWER, &boss));
                finish.defeat_message = 1;
                arena_boss_finish_update(STAGE_RADIO_TOWER, &finish, &boss, &enemies, &run);
                assert(finish.defeat_message == 2 && stage_dialogue_defeated_busy(&run));
            }
            player_free(&player);
        }
    }
    character_free(&model);
    stage_dialogue_free(&dialogue);
    level_free(&level);
    fprintf(stderr, "Radio Aviator start scene: TVEff, MS0013-15 choreography, BattlePose and skip pass\n");
}

static void radio_aviator_playable(const char *directory) {
    char path[1024], error[256];
    Level level;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(!level_load(&level, path, error, sizeof(error)));
    Character beck, model;
    snprintf(path, sizeof(path), "%s/../../beck.bin", directory);
    assert(!character_load(&beck, path, error, sizeof(error)));
    snprintf(path, sizeof(path), "%s/../../bs06.bin", directory);
    assert(!character_load(&model, path, error, sizeof(error)));
    Player player;
    player_init(&player, &level, &beck, 0);
    player.y = player.previous_y = player.checkpoint[0] = 4250;
    player.z = player.previous_z = player.checkpoint[1] = 68064;
    player.unlimited_life = 1;
    static BossBs05 boss;
    static Enemies enemies;
    static Crates crates;
    memset(&enemies, 0, sizeof(enemies));
    memset(&crates, 0, sizeof(crates));
    bs06_init_stage(&boss, &player.grid, &level, NULL);
    bs05_start(&boss, NULL, &crates, &player.grid);
    boss.d6.model = &model;
    {   /* a dropped bomb (MoveHeightHigh, Lifetime 1) lands on the deck before its timer ends */
        const float drop_y = 4100;  /* on the platform, clear of Beck */
        bs06_spawn_bomb(&boss, drop_y);
        int landed = 0;
        for (int frame = 0; frame < 61 && !landed; frame++) {
            const float before = boss.d6.bombs[0].timer;
            bs06_bombs_update(&boss, &player, 1.0f / 60);
            if (!boss.d6.bombs[0].active) {
                assert(before > 1.0f / 60);
                assert(boss.d6.explosion_count == 1 && fabsf(boss.d6.explosions[0][2] - boss.arena[1]) < 40);
                landed = 1;
            }
        }
        assert(landed);
        boss.d6.explosion_count = 0;
    }
    int health = BS06_HEALTH, absorbs = 0;
    float next_shot = 0;
    for (int frame = 0; frame < 60 * 720 && health > 0; frame++) {
        const float dt = 1.0f / 60;
        PlayerInput input = {0};
        /* the deck the fight starts on spans y 4096..4352 */
        const float desired = fmaxf(4140, fminf(4310, boss.y - boss.facing * 280));
        if (fabsf(desired - player.y) > 30) input.move = desired > player.y ? 1 : -1;
        else if (player.facing != (player.y < boss.y ? 1 : -1)) input.move = player.y < boss.y ? 1 : -1;
        input.jump_pressed = player.grounded && boss.z + 78 > player.z + 160;
        input.jump_held = 1;
        if (frame * dt >= next_shot && !boss.d6.weak) {
            input.shoot_pressed = 1;
            next_shot = frame * dt + .17f;
        }
        if (boss.d6.weak && fabsf(boss.d6.x) < 100 && fabsf(player.z + 64 - boss.z - 78) < 130 &&
            fabsf(player.y - boss.y) < 450) {
            input.move = player.y < boss.y ? 1 : -1;
            /* the dash's speed carries on in the air afterwards: only from where it can't leave the platform */
            input.dash_pressed = !player.dashing && player.z > 68064 && player.y > 4180 && player.y < 4270;
            input.dash_held = 1;
        }
        if (player.hang != HANG_NONE) {
            input.jump_pressed = 1;
            input.move = player.y < bs06_center(&boss) ? 1 : -1;
        }
        if (boss.state == BS05_INTRO) memset(&input, 0, sizeof(input));
        if (!player.grounded && player.vz < 0 && player.z < 68140)
            input.move = player.y < 4224 ? 1 : -1;
        /* air momentum carries on (original air control): steer back early near the platform's ends */
        if (!player.grounded && (player.y < 4130 || player.y > 4320)) input.move = player.y < 4130 ? 1 : -1;
        player_update(&player, &level, &beck, &input, dt);
        assert(player.dead_time <= 0);
        enemies_update(&enemies, &player, &level, &player.grid, dt);
        absorbs += bs06_update(&boss, &player, &enemies, NULL, &health, dt);
        boss.d6.explosion_count = 0;
        bs06_audio(&boss, NULL);
    }
    fprintf(stderr, "Radio Aviator physical fight: hp=%d absorbs=%d advanced=%d\n", health, absorbs,
        boss.d6.half_health_started);
    assert(!health && absorbs >= 5 && boss.state == BS05_DYING && boss.d6.half_health_started);
    player_free(&player);
    character_free(&beck);
    character_free(&model);
    level_free(&level);
}

static void radio_tower_arena_updraft(const Level *level) {
    assert(level->wind_count == 6);
    const LevelWind *arena = &level->winds[5];
    assert(arena->min[2] == 65952 && arena->max[2] == 68000);
    assert(arena->velocity[0] == 0 && arena->velocity[1] == 0 && arena->velocity[2] == 400);
    Level air = {.plane_x = level->plane_x, .winds = level->winds, .wind_count = level->wind_count};
    Level no_updraft = air;
    no_updraft.wind_count--;
    for (int rate = 30; rate <= 120; rate *= 2) for (int inside = 0; inside <= 1; inside++) {
        Player lifted, falling;
        player_init(&lifted, &air, NULL, 0);
        player_init(&falling, &no_updraft, NULL, 0);
        lifted.y = falling.y = (arena->min[1] + arena->max[1]) * .5f;
        lifted.z = falling.z = inside ? (arena->min[2] + arena->max[2]) * .5f : arena->max[2] + 100;
        lifted.grounded = falling.grounded = 0;
        const PlayerInput idle = {0};
        const float dt = 1.0f / rate;
        player_update(&lifted, &air, NULL, &idle, dt);
        player_update(&falling, &no_updraft, NULL, &idle, dt);
        /* Allow for rounding across collision substeps at Z ~67,000. */
        assert(fabsf(lifted.z - falling.z - (inside ? arena->velocity[2] * dt : 0)) < .04f);
        assert(lifted.vz == falling.vz && lifted.vz < 0);
        player_free(&lifted);
        player_free(&falling);
    }
}

static void radio_tower_updraft(const char *directory) {
    char path[1024], error[256];
    Level level;
    RadioTower radio;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(!level_load(&level, path, error, sizeof(error)));
    snprintf(path, sizeof(path), "%s/hooks.bin", directory);
    assert(radio_tower_load(&radio, &level, path));
    radio_tower_arena_updraft(&level);
    assert(level.winds[4].velocity[2] == 400);
    for (int rate = 30; rate <= 120; rate *= 2) for (int side = -1; side <= 1; side += 2) {
        Player beck;
        player_init(&beck, &level, NULL, 0);
        beck.y = beck.previous_y = 8623;
        beck.z = beck.previous_z = 53859;
        beck.facing = side;
        beck.grounded = 0;
        for (int frame = 0; frame < rate * 4 / 5; frame++) {
            const PlayerInput input = {.move = side, .dash_pressed = frame == 0, .dash_held = 1};
            player_update(&beck, &level, NULL, &input, 1.0f / rate);
        }
        if (beck.dead_time || (beck.y - 8623) * side <= 160)
            fprintf(stderr, "Updraft dash at %d Hz toward %+d ended at %.2f / %.2f (dead %.2f)\n",
                    rate, side, beck.y, beck.z, beck.dead_time);
        assert(!beck.dead_time && (beck.y - 8623) * side > 160);
        player_free(&beck);
    }
    level_free(&level);
}

static void radio_tower_death_taunt(const char *directory) {
    char path[1024], error[256];
    StageDialogue dialogue;
    AudioBank voices;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(!stage_dialogue_load(&dialogue, path));
    snprintf(path, sizeof(path), "%s/audio.bin", directory);
    assert(!audio_load(&voices, path, error, sizeof(error)));
    const Level level = {0};
    for (unsigned pick = 0; pick < 2; pick++) for (int skip = 0; skip < 3; skip++) {
        StageDialogueRun run;
        stage_dialogue_reset(&run, &dialogue, NULL, &voices);
        Player beck;
        player_init(&beck, &level, NULL, 0);
        player_kill(&beck, level.plane_x);
        assert(player_has_event(&beck, PEV_DEATH));
        radio_aviator_death(&beck, &run, pick);
        assert(stage_dialogue_busy(&run, 20 + (int)pick) && !radio_aviator_skip_taunt(&run, NULL));
        assert(player_death_fade(&beck) == 0.0f);
        int respawn = 0, skipped = 0, taunt_end = 0, fade_start = 0, full_black = 0;
        float previous_fade = 0.0f;
        for (int frame = 1; frame <= 600; frame++) {
            if (skip && !skipped && frame >= (skip == 1 ? 1 : 220) && radio_aviator_skip_taunt(&run, NULL)) {
                skipped = 1;
                taunt_end = frame - 1;
            }
            const int busy = radio_aviator_taunt_busy(&run);
            const PlayerInput input = {.hold_death_fade = busy};
            player_update(&beck, &level, NULL, &input, 1.0f / 60);
            if (player_has_event(&beck, PEV_RESPAWN)) {
                assert(previous_fade == 1.0f && !beck.hidden && player_death_fade(&beck) == 0.0f);
                respawn = frame;
                break;
            }
            assert(beck.hidden && beck.health == 0);
            const float fade = player_death_fade(&beck);
            if (busy || frame <= 150) assert(fade == 0.0f);
            assert(fade >= previous_fade && fade <= 1.0f);
            if (fade > 0.0f && !fade_start) fade_start = frame;
            if (fade == 1.0f && !full_black) full_black = frame;
            if (taunt_end && frame == (taunt_end > 150 ? taunt_end : 150) + 15)
                assert(fabsf(fade - 0.5f) < 0.001f);
            previous_fade = fade;
            stage_dialogue_update(&run, NULL, &beck, 1, 1.0f / 60);
            if (busy && !radio_aviator_taunt_busy(&run)) taunt_end = frame;
        }
        if (!respawn || radio_aviator_taunt_busy(&run) || skipped != !!skip)
            fprintf(stderr, "Aviator MS%04u (skip %d): skipped %d, taunt end %d, fade %d, black %d, respawn %d\n",
                    20 + pick, skip, skipped, taunt_end, fade_start, full_black, respawn);
        assert(respawn && !radio_aviator_taunt_busy(&run) && skipped == !!skip);
        if (!skip) assert(taunt_end > 222);
        else if (skip == 1) assert(taunt_end > 0 && taunt_end < 150);
        else assert(taunt_end == 219);
        /* The two waits run concurrently; then 30 frames fading, then 30 frames black. */
        const int gate = taunt_end > 150 ? taunt_end : 150;
        assert(fade_start >= gate + 1 && fade_start <= gate + 2);
        assert(abs(full_black - (gate + 30)) <= 1);
        assert(abs(respawn - (gate + 60)) <= 1);
        player_free(&beck);
    }
    audio_free(&voices);
    stage_dialogue_free(&dialogue);
}

static void radio_tower_items(const char *directory) {
    char path[1024], error[256];
    static RadioMiddleScene timed_scene;
    for (int finish = 29; finish <= 60; finish++) {
        radio_middle_scene_reset(&timed_scene);
        timed_scene.boss.clock = 7;
        radio_middle_state(&timed_scene.boss, RADIO_MIDDLE_HEAD);
        timed_scene.boss.clock = (float)finish;
        radio_middle_state(&timed_scene.boss, RADIO_MIDDLE_BREAK_CORE);
        assert(radio_middle_take_rewards(&timed_scene) == (unsigned)((finish < 30) + (finish - 7 < 50)));
        assert(!radio_middle_take_rewards(&timed_scene));
        radio_middle_state(&timed_scene.boss, RADIO_MIDDLE_BREAK_CORE);
        assert(!radio_middle_take_rewards(&timed_scene));
    }
    static Character middle_models[RADIO_MIDDLE_MODELS];
    const char *parts[] = {"body", "core", "gun", "back", "head", "lwing", "rwing", "bwing", "cont", "prop", "side"};
    for (unsigned part = 0; part < sizeof(parts) / sizeof(parts[0]); part++) {
        Character component;
        snprintf(path, sizeof(path), "%s/bs15%s.bin", directory, parts[part]);
        assert(character_load(&component, path, error, sizeof(error)) == 0);
        assert(component.vertex_count && component.bone_count && component.bone_count <= 128);
        assert(component.texture_count);
        if (!strcmp(parts[part], "body")) assert(!component.unlit && component.sections[0].shade >= 0);
        if (!strcmp(parts[part], "gun")) {
            for (unsigned section = 0; section < component.section_count; section++) {
                const CharSection *material = &component.sections[section];
                if (!(material->flags & BATCH_MASKED) || material->diffuse < 0) continue;
                const LevelTexture *texture = &component.textures[material->diffuse];
                if (texture->format != TEX_RGBA8) continue;
                unsigned opaque = 0;
                for (unsigned pixel = 0; pixel < (unsigned)texture->width * texture->height; pixel++)
                    opaque += texture->data[pixel * 4 + 3] >= 128;
                assert(opaque > 0);
            }
        }
        float skin[128][12] = {{0}}, model[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        for (unsigned bone = 0; bone < component.bone_count; bone++)
            skin[bone][0] = skin[bone][4] = skin[bone][8] = 1;
        LevelVertex *vertices = malloc(component.vertex_count * sizeof(*vertices));
        assert(vertices);
        for (unsigned pose = 0; pose <= component.clip_count; pose++) {
            if (pose) {
                const AnimLayer layer = {(int)pose - 1, 0.2f, 0};
                character_pose(&component, &layer, &layer, 0, NULL, 0, 0, skin);
            }
            character_skin(&component, skin, model, NULL, vertices);
            for (unsigned vertex = 0; vertex < component.vertex_count; vertex++)
                for (int axis = 0; axis < 3; axis++) assert(isfinite(vertices[vertex].pos[axis]));
        }
        for (unsigned texture = 0; texture < component.texture_count; texture++)
            assert(component.textures[texture].width <= 512 && component.textures[texture].height <= 512);
        float socket[3];
        if (part == 0) {
            const char *mounts[] = {"M_Back", "M_Head", "M_Screw", "L_Wing", "R_Wing", "M_Fprop", "M_Bprop",
                                   "L_BWing", "R_BWing", "L_Side", "R_Side", "M_Cont"};
            for (unsigned mount = 0; mount < sizeof(mounts) / sizeof(mounts[0]); mount++) {
                assert(character_socket(&component, mounts[mount], skin, model, socket));
                float mounted[12];
                assert(radio_part_mount(&component, skin, model, mounts[mount], mounted));
                for (int axis = 0; axis < 12; axis++) assert(isfinite(mounted[axis]));
                for (int axis = 0; axis < 3; axis++) {
                    float length = 0;
                    for (int coordinate = 0; coordinate < 3; coordinate++)
                        length += mounted[axis * 3 + coordinate] * mounted[axis * 3 + coordinate];
                    assert(fabsf(length - 1) < 0.001f);
                }
            }
        } else if (part == 3) {
            for (int gun = 0; gun < 3; gun++) {
                char mount[16];
                float mounted[12];
                snprintf(mount, sizeof(mount), "Cent%d", gun + 1);
                assert(radio_part_mount(&component, skin, model, mount, mounted));
            }
        } else if (part == 1) {
            assert(component.clip_count == 7);
            assert(character_socket(&component, "Fire_Mouth", skin, model, socket));
            assert(character_socket(&component, "Shield", skin, model, socket));
        } else if (part == 4) assert(character_socket(&component, "Fire", skin, model, socket));
        if (part == 1 || part == 4 || part == 9) {
            float original[128][12];
            memcpy(original, skin, sizeof(original));
            radio_middle_bone_rotation(&component, skin, 1, part == 4 ? 2 : 1, 50);
            int changed = 0;
            for (unsigned bone = 0; bone < component.bone_count; bone++) {
                if (component.bone_flags[bone] & 1) changed |= memcmp(original[bone], skin[bone], 48) != 0;
                else assert(!memcmp(original[bone], skin[bone], 48));
            }
            assert(changed);
            radio_middle_bone_rotation(&component, skin, 1, part == 4 ? 2 : 1, -50);
            for (unsigned bone = 0; bone < component.bone_count; bone++)
                for (int k = 0; k < 12; k++) assert(fabsf(original[bone][k] - skin[bone][k]) < .001f);
        }
        free(vertices);
        middle_models[part] = component;
    }
    const Character *middle_refs[RADIO_MIDDLE_MODELS];
    for (unsigned asset = 0; asset < RADIO_MIDDLE_MODELS; asset++) middle_refs[asset] = &middle_models[asset];
    static float middle_skin[RADIO_MIDDLE_PARTS][128][12], middle_matrix[RADIO_MIDDLE_PARTS][12];
    RadioMiddleBoss posed_middle;
    radio_middle_start(&posed_middle);
    const float middle_ship[3] = {-6000.494f, 4899.195f, 16454.363f};
    posed_middle.time = posed_middle.clock = 2.2f;
    radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
    assert(!strcmp(radio_middle_body_clip(&posed_middle), "Bs15_Body_Left_rot"));
    posed_middle.time = posed_middle.clock = 2.3f;
    radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
    assert(!strcmp(radio_middle_body_clip(&posed_middle), "Bs15_Body_Front_rot"));
    assert(posed_middle.body_blend == 0);
    posed_middle.time = posed_middle.clock = 2.8f;
    radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
    {
        const Character *body = middle_refs[0];
        const AnimLayer from = {character_clip(body, "Bs15_Body_Left_rot"), 2.8f, 1};
        const AnimLayer to = {character_clip(body, "Bs15_Body_Front_rot"), .5f, 1};
        float expected[128][12];
        assert(from.clip >= 0 && to.clip >= 0 && fabsf(posed_middle.body_blend - .5f) < .0001f);
        character_pose(body, &from, &to, .5f, NULL, 0, 0, expected);
        for (unsigned bone = 0; bone < body->bone_count; bone++)
            for (unsigned coordinate = 0; coordinate < 12; coordinate++)
                assert(fabsf(expected[bone][coordinate] - middle_skin[0][bone][coordinate]) < .001f);
    }
    radio_middle_state(&posed_middle, RADIO_MIDDLE_AFTER_BACK1);
    assert(posed_middle.facing == 1 && !strcmp(radio_middle_body_clip(&posed_middle), "Bs15_Body_Stay"));
    posed_middle.time = .2f;
    assert(!strcmp(radio_middle_body_clip(&posed_middle), "Bs15_Body_Left2_rot"));
    assert(character_clip(middle_refs[0], radio_middle_body_clip(&posed_middle)) >= 0);
    radio_middle_start(&posed_middle);
    for (int damaged = 0; damaged < 2; damaged++) {
        radio_middle_state(&posed_middle, damaged ? RADIO_MIDDLE_BREAK_CORE : RADIO_MIDDLE_BACK);
        const float damage_at = posed_middle.clock;
        for (int sample = 0; sample < 3; sample++) {
            posed_middle.time = 1.1f + sample * 2;
            posed_middle.clock = damage_at + posed_middle.time;
            radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
            for (unsigned part = 4; part <= 5; part++) {
                const Character *wing = middle_refs[radio_middle_assets[part]];
                const char *name = part == 4 ? (damaged ? "Bs15_LWing_Damage" : "Bs15_LWing_Stay") :
                                              (damaged ? "Bs15_RWing_Damage" : "Bs15_RWing_Stay");
                const AnimLayer pose = {character_clip(wing, name), posed_middle.time, !damaged};
                float expected[128][12];
                assert(pose.clip >= 0);
                character_pose(wing, &pose, &pose, 0, NULL, 0, 0, expected);
                assert(!memcmp(expected, middle_skin[part], wing->bone_count * sizeof(expected[0])));
            }
        }
    }
    radio_middle_start(&posed_middle);
    radio_middle_state(&posed_middle, RADIO_MIDDLE_BACK);
    for (int phase = 0; phase < 3; phase++) {
        for (unsigned gun = 0; gun < 3; gun++) {
            posed_middle.gun_phase[gun] = phase;
            posed_middle.gun_time[gun] = .2f;
        }
        radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
        const Character *gun = middle_refs[2];
        const char *name = phase == 1 ? "Zk22_CannonAttackHerald" : phase == 2 ? "Zk22_CannonAttack" : "Zk22_Stay";
        const AnimLayer pose = {character_clip(gun, name), .2f, phase == 0};
        float expected[128][12];
        assert(pose.clip >= 0);
        character_pose(gun, &pose, &pose, 0, NULL, 0, 0, expected);
        radio_middle_bone_rotation(gun, expected, 1, 1, posed_middle.gun_angle[0]);
        assert(!memcmp(expected, middle_skin[13], gun->bone_count * sizeof(expected[0])));
    }
    radio_middle_state(&posed_middle, RADIO_MIDDLE_BREAK_BACK);
    posed_middle.time = 4;
    radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
    {
        const Character *back = middle_refs[3];
        const AnimLayer pose = {character_clip(back, "Bs15_Back_Damage"), 4, 0};
        float expected[128][12];
        character_pose(back, &pose, &pose, 0, NULL, 0, 0, expected);
        assert(!memcmp(expected, middle_skin[1], back->bone_count * sizeof(expected[0])));
    }
    radio_middle_state(&posed_middle, RADIO_MIDDLE_SEPARATE_BACK);
    posed_middle.time = .5f;
    radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
    {
        const Character *back = middle_refs[3];
        const AnimLayer pose = {character_clip(back, "Bs15_Back_Damage"), 3.5f, 0};
        float expected[128][12];
        character_pose(back, &pose, &pose, 0, NULL, 0, 0, expected);
        assert(!memcmp(expected, middle_skin[1], back->bone_count * sizeof(expected[0])));
    }
    radio_middle_state(&posed_middle, RADIO_MIDDLE_CORE);
    for (int exposed = 0; exposed < 2; exposed++) {
        posed_middle.core.state = exposed ? RADIO_CORE_EXPOSE : RADIO_CORE_GUARD;
        posed_middle.core.phase = 0;
        posed_middle.core.time = 2.3f;
        radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
        const Character *core = middle_refs[1];
        const AnimLayer pose = {character_clip(core, exposed ? "Bs15_Screw_Stay_AP" : "Bs15_Screw_Stay"), 2.3f, 1};
        float expected[128][12];
        assert(pose.clip >= 0);
        character_pose(core, &pose, &pose, 0, NULL, 0, 0, expected);
        radio_middle_bone_rotation(core, expected, 1, 1, posed_middle.core.angle);
        assert(!memcmp(expected, middle_skin[3], core->bone_count * sizeof(expected[0])));
    }
    radio_middle_start(&posed_middle);
    for (int state = RADIO_MIDDLE_ENTRANCE; state < RADIO_MIDDLE_DEAD; state++) {
        posed_middle.state = state;
        posed_middle.time = .25f;
        posed_middle.facing = state >= RADIO_MIDDLE_AFTER_HEAD2 && state < RADIO_MIDDLE_AFTER_BACK2 ? -1 : 1;
        for (int core_state = RADIO_CORE_GUARD; core_state <= RADIO_CORE_CLOSE; core_state++) {
            posed_middle.core.state = core_state;
            const unsigned visible = radio_middle_prepare(&posed_middle, middle_refs, middle_ship, middle_skin, middle_matrix);
            assert(visible & 1);
            if (state == RADIO_MIDDLE_ENTRANCE) assert(visible == 0xffff);
            for (unsigned part = 0; part < RADIO_MIDDLE_PARTS; part++) {
                if (!(visible & (1u << part))) continue;
                const Character *component = middle_refs[radio_middle_assets[part]];
                for (int coordinate = 0; coordinate < 12; coordinate++) assert(isfinite(middle_matrix[part][coordinate]));
                LevelVertex *vertices = malloc(component->vertex_count * sizeof(*vertices));
                assert(vertices);
                character_skin(component, middle_skin[part], middle_matrix[part], NULL, vertices);
                for (unsigned vertex = 0; vertex < component->vertex_count; vertex++)
                    for (int coordinate = 0; coordinate < 3; coordinate++) assert(isfinite(vertices[vertex].pos[coordinate]));
                free(vertices);
            }
        }
    }
    for (int rate = 30; rate <= 120; rate *= 2) {
        static RadioMiddleScene firing_scene;
        static Enemies firing_enemies;
        memset(&firing_scene, 0, sizeof(firing_scene));
        memset(&firing_enemies, 0, sizeof(firing_enemies));
        for (unsigned asset = 0; asset < RADIO_MIDDLE_MODELS; asset++) firing_scene.models[asset] = middle_refs[asset];
        radio_middle_scene_reset(&firing_scene);
        firing_scene.active = 1;
        radio_middle_state(&firing_scene.boss, RADIO_MIDDLE_HEAD);
        firing_scene.boss.time = 10;
        Player firing_player = {.health = 20};
        for (int frame = 0; frame < 10 * rate; frame++) {
            firing_scene.visible = radio_middle_prepare(&firing_scene.boss, firing_scene.models,
                middle_ship, firing_scene.skin, firing_scene.matrix);
            assert(firing_scene.visible & (1u << 2));
            float muzzle[3];
            assert(character_socket(middle_refs[4], "Fire", firing_scene.skin[2], firing_scene.matrix[2], muzzle));
            firing_player.y = muzzle[1] - 300;
            firing_player.z = muzzle[2] - 64;
            radio_middle_scene_fire(&firing_scene, &firing_enemies, &firing_player, 1.0f / rate);
        }
        unsigned fired = 0;
        for (int shot = 0; shot < ENEMY_MAX_BULLETS; shot++) if (firing_enemies.bullets[shot].active) {
            fired++;
            assert(fabsf(firing_enemies.bullets[shot].speed - 800) < .01f);
            assert(firing_enemies.bullets[shot].vz < 0);
        }
        assert(fired >= 9 && fired <= 15 && fired % 3 == 0);
        memset(&firing_enemies, 0, sizeof(firing_enemies));
        radio_middle_state(&firing_scene.boss, RADIO_MIDDLE_BACK);
        firing_scene.boss.facing = -1;
        unsigned fired_guns = 0;
        for (int frame = 0; frame < 3 * rate; frame++) {
            firing_scene.visible = radio_middle_prepare(&firing_scene.boss, firing_scene.models,
                middle_ship, firing_scene.skin, firing_scene.matrix);
            assert((firing_scene.visible & (7u << 13)) == (7u << 13));
            float muzzle[3];
            assert(character_socket(middle_refs[2], "Fire1", firing_scene.skin[13], firing_scene.matrix[13], muzzle));
            firing_player.y = muzzle[1] + 500;
            firing_player.z = muzzle[2] - 64;
            const int previous_events = firing_enemies.event_count;
            radio_middle_scene_fire(&firing_scene, &firing_enemies, &firing_player, 1.0f / rate);
            for (int event = previous_events; event < firing_enemies.event_count; event++) {
                const EnemyEvent *fired_event = &firing_enemies.events[event];
                assert(fired_event->type == EEV_FIRE);
                unsigned origin = 0;
                for (int gun = 0; gun < 3; gun++) {
                    assert(character_socket(middle_refs[2], "Fire1", firing_scene.skin[13 + gun],
                        firing_scene.matrix[13 + gun], muzzle));
                    if (fabsf(fired_event->pos[0] - muzzle[0]) < .01f &&
                        fabsf(fired_event->pos[1] - muzzle[1]) < .01f &&
                        fabsf(fired_event->pos[2] - muzzle[2]) < .01f) origin |= 1u << gun;
                }
                assert(origin && !(origin & (origin - 1)) && !(fired_guns & origin));
                fired_guns |= origin;
            }
        }
        fired = 0;
        for (int shot = 0; shot < ENEMY_MAX_BULLETS; shot++) if (firing_enemies.bullets[shot].active) {
            fired++;
            assert(fabsf(firing_enemies.bullets[shot].homing_delay - .4f) < .001f);
            assert(fabsf(firing_enemies.bullets[shot].homing - 2.7f) < .001f);
            assert(fabsf(firing_enemies.bullets[shot].speed - 600) < .01f);
            assert(firing_enemies.bullets[shot].fx_kind == BULLET_FX_BS15_MISSILE);
            assert(firing_enemies.bullets[shot].vy > 0);
        }
        assert(fired == 3 && fired_guns == 7);
        for (int target = 0; target < 3; target++) {
            static RadioMiddleScene tracking_scene;
            static Enemies tracking_enemies;
            memcpy(tracking_scene.models, middle_refs, sizeof(tracking_scene.models));
            radio_middle_scene_reset(&tracking_scene);
            tracking_scene.active = 1;
            tracking_scene.boss.position[1] = 200;
            tracking_scene.boss.position[2] = 300;
            tracking_scene.boss.facing = -1;
            radio_middle_state(&tracking_scene.boss, RADIO_MIDDLE_BACK);
            Player tracking_player = {.health = 20, .plane_x = middle_ship[0], .z = middle_ship[2] - 32};
            unsigned launches[3] = {0};
            for (int frame = 0; frame < 22 * rate; frame++) {
                tracking_player.y = middle_ship[1] + (target == 1 || (target == 2 && frame >= 12 * rate) ? -200 : 1200);
                radio_middle_step(&tracking_scene.boss, &tracking_player, middle_ship, 0, 0, 1.0f / rate);
                tracking_scene.visible = radio_middle_prepare(&tracking_scene.boss, tracking_scene.models,
                    middle_ship, tracking_scene.skin, tracking_scene.matrix);
                memset(&tracking_enemies, 0, sizeof(tracking_enemies));
                radio_middle_scene_fire(&tracking_scene, &tracking_enemies, &tracking_player, 1.0f / rate);
                for (int event = 0; event < tracking_enemies.event_count; event++) {
                    const EnemyEvent *fired_event = &tracking_enemies.events[event];
                    const EnemyBullet *missile = &tracking_enemies.bullets[fired_event->bullet];
                    if (target != 2) assert(missile->vy * (tracking_player.y - missile->pos[1]) > 0);
                    int origin = -1;
                    for (int gun = 0; gun < 3; gun++) {
                        float muzzle[3], rear[3];
                        assert(character_socket(middle_refs[2], "Fire1", tracking_scene.skin[13 + gun],
                            tracking_scene.matrix[13 + gun], muzzle));
                        if (fabsf(missile->pos[1] - muzzle[1]) > .01f || fabsf(missile->pos[2] - muzzle[2]) > .01f) continue;
                        assert(origin < 0);
                        origin = gun;
                        assert(character_socket(middle_refs[2], "Fire1_back", tracking_scene.skin[13 + gun],
                            tracking_scene.matrix[13 + gun], rear));
                        const float facing = tracking_scene.boss.gun_angle[gun] > 100 ? 1 : -1;
                        assert(missile->vy * facing > 0 && (muzzle[1] - rear[1]) * facing > 0);
                    }
                    assert(origin >= 0);
                    launches[origin]++;
                }
            }
            for (int gun = 0; gun < 3; gun++) assert(launches[gun] == 9);
        }
        for (int side = 0; side < 2; side++) {
            for (int gun = 0; gun < 3; gun++) {
                firing_scene.boss.gun_angle[gun] = side ? 205 : 25;
                firing_scene.boss.gun_phase[gun] = 0;
                firing_scene.boss.gun_time[gun] = 0;
            }
            firing_player.y = middle_ship[1] + (side ? -5000 : 5000);
            for (int frame = 0; frame < rate / 2; frame++) {
                const float previous_angle = firing_scene.boss.gun_angle[0];
                firing_scene.visible = radio_middle_prepare(&firing_scene.boss, firing_scene.models,
                    middle_ship, firing_scene.skin, firing_scene.matrix);
                radio_middle_scene_fire(&firing_scene, &firing_enemies, &firing_player, 1.0f / rate);
                const float turn = firing_scene.boss.gun_angle[0] - previous_angle;
                assert(fabsf(turn) <= 480.0f / rate + .001f);
                assert(turn * (side ? -1 : 1) >= 0);
                if (!frame) assert(fabsf(turn) > 0);
            }
            for (int gun = 0; gun < 3; gun++) assert(fabsf(firing_scene.boss.gun_angle[gun] - (side ? 25 : 205)) < .001f);
            firing_scene.visible = radio_middle_prepare(&firing_scene.boss, firing_scene.models,
                middle_ship, firing_scene.skin, firing_scene.matrix);
            for (int gun = 0; gun < 3; gun++) {
                const unsigned part = 13 + gun;
                const float *matrix = firing_scene.matrix[part];
                assert(firing_scene.visible & (1u << part));
                char mount_name[16];
                float mount_position[3];
                snprintf(mount_name, sizeof(mount_name), "Cent%d", gun + 1);
                assert(character_socket(middle_refs[3], mount_name, firing_scene.skin[1], firing_scene.matrix[1], mount_position));
                for (int axis = 0; axis < 3; axis++) assert(fabsf(matrix[9 + axis] - mount_position[axis] + 30 * matrix[6 + axis]) < .01f);
                float front[3], rear[3];
                assert(character_socket(middle_refs[2], "Fire1", firing_scene.skin[part], matrix, front));
                assert(character_socket(middle_refs[2], "Fire1_back", firing_scene.skin[part], matrix, rear));
                const float y = front[1] - rear[1], z = front[2] - rear[2];
                assert(y * (side ? -1 : 1) > 100 && fabsf(z) < fabsf(y) * .1f);
                assert(front[2] < mount_position[2] - 50);
                float box[4], center[3], bottom = 1e30f, top = -1e30f;
                assert(radio_middle_box(&firing_scene, gun + 1, box, center));
                LevelVertex *vertices = malloc(middle_refs[2]->vertex_count * sizeof(*vertices));
                assert(vertices);
                character_skin(middle_refs[2], firing_scene.skin[part], matrix, NULL, vertices);
                for (unsigned vertex = 0; vertex < middle_refs[2]->vertex_count; vertex++) {
                    bottom = fminf(bottom, vertices[vertex].pos[2]);
                    top = fmaxf(top, vertices[vertex].pos[2]);
                }
                free(vertices);
                assert(center[2] >= bottom && center[2] <= top);
                assert(box[1] < top && box[3] > bottom);
            }
        }
        float before[3];
        memcpy(before, firing_enemies.bullets[0].pos, sizeof(before));
        firing_scene.ship_delta[0] = 1;
        firing_scene.ship_delta[1] = -2;
        firing_scene.ship_delta[2] = 4;
        radio_middle_projectiles(&firing_scene, &firing_enemies);
        for (int axis = 0; axis < 3; axis++)
            assert(fabsf(firing_enemies.bullets[0].pos[axis] - before[axis] - firing_scene.ship_delta[axis]) < .001f);
        memset(&firing_enemies, 0, sizeof(firing_enemies));
        radio_middle_state(&firing_scene.boss, RADIO_MIDDLE_CORE);
        firing_scene.visible = radio_middle_prepare(&firing_scene.boss, firing_scene.models,
            middle_ship, firing_scene.skin, firing_scene.matrix);
        firing_scene.boss.core_shots = 3;
        for (int shot = 0; shot < 3; shot++) {
            firing_scene.boss.core.shots[shot][0] = 800;
            firing_scene.boss.core.shots[shot][1] = -1385.6406f;
        }
        radio_middle_scene_fire(&firing_scene, &firing_enemies, &firing_player, 1.0f / rate);
        assert(firing_scene.boss.core_shots == 0);
        radio_middle_scene_fire(&firing_scene, &firing_enemies, &firing_player, 1.0f / rate);
        fired = 0;
        for (int shot = 0; shot < ENEMY_MAX_BULLETS; shot++) fired += firing_enemies.bullets[shot].active != 0;
        assert(fired == 3);
        assert(firing_enemies.event_count == 3);
        for (int event = 0; event < firing_enemies.event_count; event++) {
            const EnemyEvent *fired_event = &firing_enemies.events[event];
            assert(fired_event->type == EEV_FIRE);
            assert(!memcmp(fired_event->pos, firing_enemies.bullets[fired_event->bullet].pos, sizeof(fired_event->pos)));
        }
        firing_scene.head_roll = -15;
        radio_middle_scene_reset(&firing_scene);
        assert(firing_scene.head_roll == 0);
    }
    Character airship;
    snprintf(path, sizeof(path), "%s/gm31.bin", directory);
    assert(character_load(&airship, path, error, sizeof(error)) == 0);
    assert(airship.vertex_count > 0 && airship.bone_count > 0 && airship.texture_count > 0);
    assert(!airship.unlit && airship.sections[0].shade >= 0);
    assert(airship.bone_count <= 128);
    RadioAirship flight;
    assert(radio_airship_parse(&flight, &airship));
    assert(flight.movement.key_count == 4 && flight.rotation.key_count == 4);
    assert(fabsf(flight.movement.length - 35.02f) < 0.001f);
    assert(fabsf(flight.position[0] - 5791.9976f) < 0.01f && flight.position[1] == 8704 && flight.position[2] == 7600);
    assert(flight.pawn_loaded && flight.pawn_movement[0].key_count == 3 && flight.pawn_movement[1].key_count == 3);
    assert(flight.pawn_movement[0].length == 80);
    assert(fabsf(flight.pawn_movement[1].length - 101.88644f) < 0.001f);
    assert(fabsf(flight.pawn_position[2] - 16454.363f) < 0.01f);
    assert(fabsf(flight.handoff[2] - 40602.344f) < 0.01f);
    assert(fabsf(oil_key_curve(&flight.pawn_movement[0], 80, 2) + 3094.0254f) < 0.01f);
    assert(fabsf(oil_key_curve(&flight.pawn_movement[1], 101.88644f, 2) - 24097.982f) < 0.01f);
    assert(flight.deck_count > 0 && flight.deck_count <= 256);
    const float plane_floor[1][4] = {{-100, 40, 100, 40}};
    Level plane_level = {.segments = plane_floor, .segment_count = 1};
    Player plane_player;
    player_init(&plane_player, &plane_level, NULL, 0);
    assert(collide_down(&plane_player.grid, &plane_level, 0, 100, -100) == 40);
    plane_level.plane_x = -6000;
    assert(collide_down(&plane_player.grid, &plane_level, 0, 100, -100) < -1e20f);
    plane_level.plane_x = 0;
    assert(collide_down(&plane_player.grid, &plane_level, 0, 100, -100) == 40);
    player_free(&plane_player);
    assert(flight.battle_view_loaded && flight.battle_view[0].key_count == 3 && flight.battle_view[1].key_count == 3);
    assert(flight.boarding_view_loaded && flight.boarding_view[0].key_count == 4 && flight.boarding_view[1].key_count == 4);
    RadioTower boarding = {0};
    boarding.count = 1;
    boarding.middle_started = 1;
    boarding.hooks[0].mode = 8;
    Camera boarding_camera = {0};
    assert(fabsf(radio_boarding_camera(&boarding, &flight, &boarding_camera) - 1) < .001f);
    for (int axis = 0; axis < 3; axis++) assert(fabsf(boarding_camera.pos[axis] - flight.boarding_camera[axis]) < .001f);
    boarding.hooks[0].curve.time = 1.23205447f;
    radio_boarding_camera(&boarding, &flight, &boarding_camera);
    assert(fabsf(boarding_camera.yaw - 28.10302734f * .01745329252f) < .001f);
    boarding.hooks[0].curve.time = 5;
    radio_boarding_camera(&boarding, &flight, &boarding_camera);
    assert(fabsf(boarding_camera.pos[0] + 6257.70264f) < .01f);
    assert(fabsf(boarding_camera.pitch + 29.15771484f * .01745329252f) < .001f);
    static RadioMiddleScene camera_scene;
    camera_scene.active = 1;
    Camera middle_camera = {0};
    assert(fabsf(radio_middle_camera(&camera_scene, &flight, &middle_camera) - 1) < .001f);
    for (int axis = 0; axis < 3; axis++) assert(fabsf(middle_camera.pos[axis] - flight.battle_camera[axis]) < .001f);
    camera_scene.clock = 2;
    radio_middle_camera(&camera_scene, &flight, &middle_camera);
        assert(fabsf(middle_camera.yaw) < .025f && middle_camera.pitch > .12f && middle_camera.pitch < .14f &&
            fabsf(middle_camera.roll) < .005f);
    assert(middle_camera.pos[0] < flight.pawn_position[0]);
    float deck_min = 1e30f, deck_max = -1e30f;
    for (unsigned segment = 0; segment < flight.deck_count; segment++) {
        deck_min = fminf(deck_min, fminf(flight.deck[segment][0], flight.deck[segment][2]));
        deck_max = fmaxf(deck_max, fmaxf(flight.deck[segment][0], flight.deck[segment][2]));
    }
    assert(deck_max - deck_min > 2000);
    Level deck_level = {0};
    assert(radio_airship_deck_attach(&flight, &deck_level));
    assert(deck_level.mover_count == 1 && deck_level.mover_segment_count == 0);
    assert(radio_airship_deck_attach(&flight, &deck_level) && deck_level.mover_count == 1);
    float deck_position[3];
    memcpy(deck_position, flight.pawn_position, sizeof(deck_position));
    deck_position[1] += 100;
    deck_position[2] -= 200;
    radio_airship_deck_move(&flight, &deck_level, deck_position, 1);
    assert(deck_level.mover_segment_count == flight.deck_count);
    for (unsigned segment = 0; segment < flight.deck_count; segment++)
        for (int coordinate = 0; coordinate < 4; coordinate++)
            assert(fabsf(deck_level.mover_segments[segment][coordinate] - flight.deck[segment][coordinate] -
                         deck_position[coordinate % 2 + 1]) < .01f);
    radio_airship_deck_move(&flight, &deck_level, deck_position, 0);
    assert(deck_level.mover_segment_count == 0);
    level_free(&deck_level);
    flight.deck_mover = -1;
    assert(flight.handoff_loaded && flight.exit_view[0].length == 1);
    assert(fabsf(flight.handoff_player[1] + 808.4822f) < .01f);
    assert(fabsf(flight.handoff_player[2] - 40638.3555f) < .01f);
    for (int rate = 30; rate <= 120; rate *= 2) {
        float apex[2] = {0};
        for (int rising = 0; rising < 2; rising++) {
            static RadioMiddleScene jump_scene;
            RadioTower jump_radio = {.middle_started = 1, .middle_arrived = 1};
            Level jump_level = {.plane_x = flight.pawn_position[0]};
            Player jumper;
            player_init(&jumper, &jump_level, NULL, 0);
            assert(radio_airship_deck_attach(&flight, &jump_level));
            radio_middle_scene_reset(&jump_scene);
            jump_scene.active = 1;
            jump_scene.clock = 10;
            radio_middle_scene_update(&jump_scene, &jump_radio, &flight, &jump_level, &jumper, 0);
            jump_scene.route = rising ? 0 : 2;
            jumper.y = jumper.previous_y = jump_scene.ship[1] + 856;
            jumper.z = jumper.previous_z = jump_scene.ship[2] - 32;
            jumper.grounded = 1;
            int airborne = 0, landed = 0;
            for (int frame = 0; frame < rate * 3; frame++) {
                const float dt = 1.0f / rate;
                const float previous_z = jumper.z;
                const float previous_y = jumper.y;
                const int grounded = jumper.grounded;
                const PlayerInput input = {.jump_pressed = frame == 3, .jump_held = 1};
                radio_middle_scene_update(&jump_scene, &jump_radio, &flight, &jump_level, &jumper, dt);
                assert(fabsf(jumper.z - previous_z - (grounded ? jump_scene.ship_delta[2] : 0)) < .01f);
                assert(fabsf(jumper.y - previous_y - jump_scene.ship_delta[1]) < .01f);
                player_update(&jumper, &jump_level, NULL, &input, dt);
                apex[rising] = fmaxf(apex[rising], jumper.z - jump_scene.ship[2] + 32);
                airborne |= !jumper.grounded;
                landed |= airborne && jumper.grounded;
            }
            assert(airborne && landed && jumper.grounded);
            assert(fabsf(jumper.z - jump_scene.ship[2] + 32) < .1f);
            player_free(&jumper);
            level_free(&jump_level);
            flight.deck_mover = -1;
        }
        assert(apex[0] > 255 && apex[0] < 285);  /* the original's 272 */
        assert(apex[1] > 100 && apex[1] < apex[0] - 50);
    }
    for (int rate = 30; rate <= 120; rate *= 2) {
        static RadioMiddleScene handoff_scene;
        static RadioEvent handoff_event;
        snprintf(path, sizeof(path), "%s/event.bin", directory);
        assert(radio_event_load(&handoff_event, path, 0));
        RadioTower handoff_radio = {.middle_started = 1, .middle_arrived = 1};
        Level handoff_level = {.plane_x = -6000};
        Player handoff_player;
        player_init(&handoff_player, &handoff_level, NULL, 0);
        assert(radio_airship_deck_attach(&flight, &handoff_level));
        const PlayerInput handoff_input = {0};
        radio_middle_scene_reset(&handoff_scene);
        handoff_scene.active = 1;
        handoff_scene.boss.state = RADIO_MIDDLE_DEAD;
        handoff_scene.boss.core_dead = 1;
        for (int frame = 0; frame < rate * 9; frame++) {
            radio_middle_scene_update(&handoff_scene, &handoff_radio, &flight,
                &handoff_level, &handoff_player, 1.0f / rate);
            player_update(&handoff_player, &handoff_level, NULL, &handoff_input, 1.0f / rate);
            radio_event_after(&handoff_event, &handoff_scene, &handoff_radio, &flight, &handoff_level,
                &handoff_player, NULL, NULL, handoff_event.started, 1.0f / rate);
        }
        assert(handoff_event.ended && handoff_event.crushed);
        assert(handoff_scene.route == 6 && handoff_radio.middle_exit_ready && handoff_scene.descend);
        assert(!handoff_player.demo && handoff_scene.fade == 0);
        assert(fabsf(handoff_player.y - flight.handoff_player[1]) < .01f);
        assert(handoff_player.grounded && fabsf(handoff_player.z - handoff_scene.ship[2] + 32) < .1f);
        assert(handoff_player.previous_y == handoff_player.y && handoff_player.previous_z == handoff_player.z);
        for (int frame = 0; frame < rate * 10; frame++) {
            radio_middle_scene_update(&handoff_scene, &handoff_radio, &flight,
                &handoff_level, &handoff_player, 1.0f / rate);
            for (int axis = 0; axis < 3; axis++)
                assert(fabsf(handoff_scene.ship[axis] - flight.handoff[axis]) < .01f);
        }
        assert(handoff_scene.descent_time == 0);
        radio_middle_scene_reset(&handoff_scene);
        assert(!handoff_scene.route && !handoff_scene.descent_time && !handoff_scene.fade);
        player_free(&handoff_player);
        level_free(&handoff_level);
        flight.deck_mover = -1;
    }
    RadioPartHealth part_health;
    {
        static RadioMiddleScene live_scene;
        RadioTower live_radio = {.middle_started = 1, .middle_arrived = 1};
        Level live_level = {.plane_x = flight.pawn_position[0]};
        Player live_player = {.health = 20, .plane_x = flight.pawn_position[0]};
        for (unsigned asset = 0; asset < RADIO_MIDDLE_MODELS; asset++) live_scene.models[asset] = middle_refs[asset];
        radio_middle_scene_reset(&live_scene);
        live_scene.active = 1;
        radio_middle_start(&live_scene.boss);
        unsigned absorbed = 0;
        for (int frame = 0; frame < 60 * 100 && live_scene.boss.state != RADIO_MIDDLE_DEAD; frame++) {
            live_player.dashing = 0;
            live_player.shots[0].active = 0;
            live_player.shots[0].swept = 0;
            radio_middle_scene_update(&live_scene, &live_radio, &flight, &live_level, &live_player, 1.0f / 60);
            int target = live_scene.boss.state == RADIO_MIDDLE_HEAD ? 0 :
                live_scene.boss.state == RADIO_MIDDLE_CORE ? 4 : -1;
            if (live_scene.boss.state == RADIO_MIDDLE_BACK)
                for (int gun = 2; gun >= 0; gun--) if (live_scene.boss.guns[gun].health) target = gun + 1;
            if (target >= 0) {
                float bounds[4], position[3];
                assert(radio_middle_box(&live_scene, target, bounds, position));
                assert(fabsf(position[0] - live_player.plane_x) < 112);
                live_player.z = (bounds[1] + bounds[3]) * .5f - 64;
                live_player.y = bounds[0] - 300;
                live_player.previous_y = live_player.y;
                live_player.previous_z = live_player.z;
                RadioPartHealth *health = radio_middle_health(&live_scene, target);
                if (health->weak) {
                    live_player.y = position[1];
                    live_player.dashing = 1;
                } else if (frame % 6 == 0) {
                    live_player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
                        .previous_y = bounds[0] - 100, .previous_z = live_player.z + 64,
                        .pos = {live_player.plane_x,bounds[2] + 100,live_player.z + 64}, .damage = 4};
                }
            }
            radio_middle_scene_combat(&live_scene, &live_player);
            absorbed |= live_scene.absorbed;
        }
        assert(live_scene.boss.core_dead && live_scene.boss.state == RADIO_MIDDLE_DEAD);
        assert(absorbed == 31);
        level_free(&live_level);
        flight.deck_mover = -1;
    }
    radio_middle_playable(directory, middle_refs, &flight);
    radio_aviator_playable(directory);
    radio_aviator_intro(directory);
    for (unsigned asset = 0; asset < RADIO_MIDDLE_MODELS; asset++) character_free(&middle_models[asset]);
    static RadioMiddleScene combat_scene;
    radio_middle_scene_reset(&combat_scene);
    combat_scene.active = 1;
    combat_scene.boss.state = RADIO_MIDDLE_HEAD;
    combat_scene.visible = 1u << 2;
    const float combat_matrix[12] = {1,0,0, 0,1,0, 0,0,1, -6000,200,300};
    memcpy(combat_scene.matrix[2], combat_matrix, sizeof(combat_matrix));
    Player combat_player = {.plane_x = -6000, .health = 20, .y = 0, .z = 136};
    for (int target = 0; target < 5; target++) {
        radio_middle_scene_reset(&combat_scene);
        combat_scene.active = 1;
        combat_scene.boss.state = target == 0 ? RADIO_MIDDLE_HEAD : target == 4 ? RADIO_MIDDLE_CORE : RADIO_MIDDLE_BACK;
        combat_scene.boss.core.state = RADIO_CORE_EXPOSE;
        const int part = target == 0 ? 2 : target == 4 ? 3 : target + 12;
        combat_scene.visible = 1u << part;
        memcpy(combat_scene.matrix[part], combat_matrix, sizeof(combat_matrix));
        float box[4], position[3];
        assert(radio_middle_box(&combat_scene, target, box, position));
        combat_player.y = box[0] - 300;
        combat_player.z = (box[1] + box[3]) * .5f - 64;
        combat_player.shots[0] = (Shot){.active = 1, .kind = SHOT_BIT, .swept = 1, .dir = 1,
            .previous_y = box[0] - 100, .previous_z = combat_player.z + 64,
            .pos = {-6000, position[1], combat_player.z + 64}};
        radio_middle_scene_combat(&combat_scene, &combat_player);
        assert(combat_player.shots[0].active && combat_player.shots[0].stuck == -PLAYER_TARGET_BOSS - target - 2);
        RadioPartHealth *health = radio_middle_health(&combat_scene, target);
        for (int pulse = 1; pulse <= 3; pulse++) {
            combat_player.shots[0].pulse = pulse;
            combat_player.shots[0].retarget = 1;
            combat_player.shots[0].boss_hit = 0;
            radio_middle_scene_combat(&combat_scene, &combat_player);
            assert(health->accumulation == pulse * (target == 4 ? 1 : 4));
            radio_middle_scene_combat(&combat_scene, &combat_player);
            assert(health->accumulation == pulse * (target == 4 ? 1 : 4));
        }
        const float stuck_y = combat_player.shots[0].pos[1];
        combat_scene.matrix[part][10] += 50;
        combat_player.shots[0].retarget = 0;
        radio_middle_scene_combat(&combat_scene, &combat_player);
        assert(fabsf(combat_player.shots[0].pos[1] - stuck_y - 50) < .01f);
    }
    radio_middle_scene_reset(&combat_scene);
    combat_scene.active = 1;
    combat_scene.boss.state = RADIO_MIDDLE_HEAD;
    combat_scene.visible = 1u << 2;
    memcpy(combat_scene.matrix[2], combat_matrix, sizeof(combat_matrix));
    combat_player.y = 0;
    combat_player.z = 136;
    combat_player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
        .previous_y = 0, .previous_z = 200, .pos = {-6000,400,200}, .damage = 100};
    radio_middle_scene_combat(&combat_scene, &combat_player);
    assert(combat_scene.boss.head.health == 40 && combat_scene.boss.head.weak && !combat_player.shots[0].active);
    combat_player.dashing = 1;
    combat_player.previous_y = 0;
    combat_player.y = 200;
    radio_middle_scene_combat(&combat_scene, &combat_player);
    assert(combat_scene.absorbed == 1 && combat_scene.boss.head.health == 0 && combat_scene.absorb_level[0] == 0);
    radio_middle_scene_combat(&combat_scene, &combat_player);
    assert(combat_scene.absorbed == 0);
    for (int gun = 0; gun < 3; gun++) {
        radio_middle_scene_reset(&combat_scene);
        combat_scene.active = 1;
        combat_scene.boss.state = RADIO_MIDDLE_BACK;
        combat_scene.visible = 1u << (13 + gun);
        memcpy(combat_scene.matrix[13 + gun], combat_matrix, sizeof(combat_matrix));
        combat_player.dashing = 0;
        combat_player.y = 0;
        combat_player.z = 236;
        combat_player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
            .previous_y = 0, .previous_z = 300, .pos = {-6000,400,300}, .damage = 60};
        radio_middle_scene_combat(&combat_scene, &combat_player);
        assert(combat_scene.boss.guns[gun].health == 40 && combat_scene.boss.guns[gun].weak);
        combat_player.dashing = 1;
        combat_player.previous_y = 0;
        combat_player.y = 200;
        radio_middle_scene_combat(&combat_scene, &combat_player);
        assert(combat_scene.absorbed == (2u << gun) && combat_scene.boss.guns[gun].health == 0);
        assert(combat_scene.absorb_level[gun + 1] == 0);
        radio_middle_scene_combat(&combat_scene, &combat_player);
        assert(combat_scene.absorbed == 0);
    }
    radio_middle_scene_reset(&combat_scene);
    combat_scene.active = 1;
    combat_scene.boss.state = RADIO_MIDDLE_CORE;
    combat_scene.boss.core.state = RADIO_CORE_GUARD;
    combat_scene.visible = 1u << 3;
    memcpy(combat_scene.matrix[3], combat_matrix, sizeof(combat_matrix));
    combat_player.dashing = 0;
    combat_player.y = 0;
    combat_player.z = 136;
    combat_player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
        .previous_y = 0, .previous_z = 355, .pos = {-6000,400,355}, .damage = 60};
    radio_middle_scene_combat(&combat_scene, &combat_player);
    assert(combat_scene.boss.health.health == 60 && combat_scene.boss.health.accumulation == 0);
    combat_scene.boss.core.state = RADIO_CORE_EXPOSE;
    combat_player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
        .previous_y = 0, .previous_z = 225, .pos = {-6000,400,225}};
    radio_middle_scene_combat(&combat_scene, &combat_player);
    assert(combat_scene.boss.health.accumulation == 4);
    radio_part_health_step(&combat_scene.boss.health, 0.1f);
    combat_player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
        .previous_y = 0, .previous_z = 225, .pos = {-6000,400,225}, .damage = 120};
    radio_middle_scene_combat(&combat_scene, &combat_player);
    assert(combat_scene.boss.health.health == 60 && combat_scene.boss.health.weak);
    radio_part_health_step(&combat_scene.boss.health, 4);
    combat_player.y = 200;
    combat_player.previous_y = 0;
    combat_player.dashing = 1;
    radio_middle_scene_combat(&combat_scene, &combat_player);
    assert(combat_scene.absorbed == 16 && combat_scene.boss.health.health == 8);
    for (int same_plane = 0; same_plane < 2; same_plane++) {
        static Enemies depth_shots;
        memset(&depth_shots, 0, sizeof(depth_shots));
        Player depth_player;
        const Level empty_level = {.plane_x = -6000};
        player_init(&depth_player, &empty_level, NULL, 0);
        depth_player.y = depth_player.previous_y = 0;
        depth_player.z = depth_player.previous_z = 0;
        const int health = depth_player.health;
        const int shot = enemies_fire(&depth_shots, -10, 64, 100, 0, 5, 0, 0, 4);
        assert(shot >= 0);
        depth_shots.bullets[shot].pos[0] = same_plane ? -6000 : 0;
        enemies_update(&depth_shots, &depth_player, &empty_level, &depth_player.grid, .1f);
        assert(depth_player.health == health - (same_plane ? 4 : 0));
        assert(depth_shots.bullets[shot].active == !same_plane);
        if (same_plane) {
            assert(depth_shots.event_count == 1 && depth_shots.events[0].type == EEV_BULLET_HIT);
            assert(depth_shots.events[0].pos[0] == -6000);
        }
        player_free(&depth_player);
    }
    for (int rate = 30; rate <= 120; rate *= 2) {
        RadioMiddleBoss middle;
        radio_middle_start(&middle);
        Player target = {0};
        unsigned states = 0;
        for (int frame = 0; frame < 80 * rate && middle.state != RADIO_MIDDLE_DEAD; frame++) {
            states |= 1u << middle.state;
            if (middle.state == RADIO_MIDDLE_HEAD && middle.time > 1) middle.head.health = 0;
            if (middle.state == RADIO_MIDDLE_BACK && middle.time > 1)
                for (int gun = 0; gun < 3; gun++) middle.guns[gun].health = 0;
            if (middle.state == RADIO_MIDDLE_CORE && middle.time > 1) middle.health.health = 0;
            radio_middle_step(&middle, &target, flight.pawn_position, 0.2f, 0.2f, 1.0f / rate);
            for (int axis = 0; axis < 3; axis++) assert(isfinite(middle.position[axis]));
        }
        assert(middle.state == RADIO_MIDDLE_DEAD && middle.core_dead);
        assert((states & 0xfffeu) == 0xfffeu);
        radio_middle_reset(&middle);
        assert(middle.state == RADIO_MIDDLE_WAIT && !middle.core_dead && middle.health.health == 60);
        radio_middle_start(&middle);
        const float saved_time = middle.clock;
        radio_middle_step(&middle, &target, flight.pawn_position, .2f, .2f, NAN);
        radio_middle_step(&middle, &target, flight.pawn_position, .2f, .2f, -1);
        target.dead_time = 1;
        radio_middle_step(&middle, &target, flight.pawn_position, .2f, .2f, 1);
        assert(middle.clock == saved_time);
        target.dead_time = 0;
        for (int frame = 0; frame < 142 * rate; frame++)
            radio_middle_step(&middle, &target, flight.pawn_position, .2f, .2f, 1.0f / rate);
        assert(middle.state == RADIO_MIDDLE_DEAD && !middle.core_dead);
    }
    radio_part_health_init(&part_health, 140, 100, 0);
    assert(!radio_part_damage(&part_health, 100, 0) && part_health.health == 140);
    assert(part_health.hit_time == 0);
    assert(radio_part_damage(&part_health, 99, 1) && part_health.health == 41 && !part_health.weak);
    assert(part_health.hit_time > 0);
    radio_part_health_step(&part_health, .1f);
    assert(part_health.hit_time == 0);
    assert(radio_part_damage(&part_health, 1, 1) && part_health.health == 40 && part_health.weak);
    assert(radio_part_absorb(&part_health) == 0 && !part_health.health);
    assert(radio_part_absorb(&part_health) == -1);
    radio_part_health_init(&part_health, 100, 60, 0);
    assert(radio_part_damage(&part_health, 60, 1) && part_health.health == 40 && part_health.weak);
    assert(radio_part_damage(&part_health, 40, 1) && !part_health.health);
    for (int rate = 30; rate <= 120; rate *= 2) {
        radio_part_health_init(&part_health, 60, 60, 1);
        assert(radio_part_damage(&part_health, 100, 1) && part_health.health == 60 && part_health.accumulation == 60);
        assert(!radio_part_damage(&part_health, 10, 1));
        for (int frame = 0; frame < 2 * rate; frame++) radio_part_health_step(&part_health, 1.0f / rate);
        assert(part_health.accumulation == 60 && part_health.weak);
        radio_part_health_step(&part_health, NAN);
        radio_part_health_step(&part_health, -1);
        for (int frame = 0; frame < 2 * rate; frame++) radio_part_health_step(&part_health, 1.0f / rate);
        assert(part_health.accumulation >= 52 && part_health.accumulation <= 56);
        assert(radio_part_absorb(&part_health) == 9 && part_health.health >= 4 && part_health.health <= 8);
        assert(radio_part_damage(&part_health, 60, 1));
        assert(part_health.accumulation == part_health.health);
        assert(radio_part_absorb(&part_health) == 0 && !part_health.health);
    }
    for (int rate = 30; rate <= 120; rate *= 2) for (int facing = -1; facing <= 1; facing += 2) {
        const float core_position[3] = {0, 1000, 2000};
        RadioCore core;
        radio_core_init(&core, core_position);
        assert(!radio_core_can_damage(&core));
        Player target = {0};
        target.y = core_position[1] + facing * 100;
        target.z = core_position[2] - 64;
        int bursts = 0;
        for (int frame = 0; frame < rate * 20; frame++) {
            const int shots = radio_core_step(&core, &target, 1.0f / rate);
            assert(radio_core_can_damage(&core) == (core.state != RADIO_CORE_GUARD));
            if (shots) {
                assert(shots == 3 && core.facing == facing);
                for (int shot = 0; shot < 3; shot++) {
                    assert(fabsf(hypotf(core.shots[shot][0], core.shots[shot][1]) - 800) < 0.01f);
                    assert(core.shots[shot][0] * facing > 0 && core.shots[shot][1] <= 0);
                }
                bursts++;
            }
            if (bursts && core.state == RADIO_CORE_GUARD) break;
        }
        assert(bursts == 3);
        const float saved_time = core.time;
        assert(!radio_core_step(&core, &target, NAN) && core.time == saved_time);
        assert(!radio_core_step(&core, &target, -1) && core.time == saved_time);
        target.y = core.position[1] + 1600;
        for (int frame = 0; frame < rate * 20; frame++)
            assert(!radio_core_step(&core, &target, 1.0f / rate));
    }
    Player observer = {0};
    observer.y = flight.trigger[1];
    observer.z = flight.trigger[2] - 64;
    float transform[12];
    assert(radio_airship_model(&flight, transform));
    radio_airship_update(&flight, &observer, 0, 17.08f);
    assert(flight.started && !flight.finished);
    assert(radio_airship_model(&flight, transform));
    assert(fabsf(transform[9] - (flight.position[0] - 742.3491f)) < 0.01f);
    assert(fabsf(transform[10] - (flight.position[1] + 1762.1592f)) < 0.01f);
    radio_airship_update(&flight, &observer, 2, 0);
    assert(!flight.finished);
    radio_airship_update(&flight, &observer, 0, 20);
    assert(flight.finished && !radio_airship_model(&flight, transform));
    radio_airship_reset(&flight, 0);
    assert(!flight.started && !flight.finished && flight.movement.time == 0);
    radio_airship_reset(&flight, 2);
    assert(flight.finished);
    BossBs05 aviator = {0};
    aviator.d6.active = 1;
    aviator.d6.weak = 1;
    assert(bs05_weak(&aviator));
    aviator.d6.weak = 0;
    assert(!bs05_weak(&aviator));
    for (int action = 0; action < 8; action++)
        assert(bs06_next_action(&aviator, BS06_HEALTH) == bs06_normal_actions[action % 4]);
    assert(!aviator.d6.half_health_started && !aviator.d6.advanced);
    aviator.facing = 1;
    aviator.z = 83 + 512;
    bs06_hunt_begin(&aviator, 0, 1);
    assert(aviator.vy == 300 && aviator.vz == -1150);
    assert(aviator.d6.hunt_accel_y == 750 && aviator.d6.hunt_accel_z == 100);
    for (int frame = 0; frame < 600 && aviator.d6.hunt_phase; frame++) bs06_hunt_step(&aviator, 1.0f / 120);
    assert(!aviator.d6.hunt_phase && aviator.vy == 0 && aviator.vz == 0 && aviator.facing == -1);
    assert(aviator.z >= 83 + 512);
    bs06_hunt_begin(&aviator, 0, 0.5f);
    assert(aviator.vy == -150 && aviator.vz == -575 && aviator.d6.hunt_accel_z == 25);
    for (int table = 0; table < 4; table++) {
        if (table) aviator.d6.advanced = 1;
        for (int action = 0; action < bs06_advanced_lengths[table]; action++)
            assert(bs06_next_action(&aviator, BS06_HEALTH / 2) == bs06_advanced_actions[table][action]);
        assert(aviator.d6.half_health_started && !aviator.d6.advanced && aviator.d6.normal_index == 0);
        assert(aviator.d6.advanced_table == (table + 1) % 4);
        assert(bs06_next_action(&aviator, BS06_HEALTH / 2) == BS06_LOCATION_HUNT);
        assert(aviator.d6.advanced_timer == 20);
        bs06_schedule_tick(&aviator, NAN);
        bs06_schedule_tick(&aviator, -1);
        assert(aviator.d6.advanced_timer == 20);
        bs06_schedule_tick(&aviator, 19.9f);
        assert(!aviator.d6.advanced_ready);
        bs06_schedule_tick(&aviator, 0.2f);
        assert(aviator.d6.advanced_ready && aviator.d6.advanced_timer == 0);
        aviator.d6.advanced_ready = 0;
    }
    Character malformed_airship = airship;
    RadioAirship rejected_flight;
    for (size_t size = 0; size < airship.extra_size; size++) {
        malformed_airship.extra_size = size;
        assert(!radio_airship_parse(&rejected_flight, &malformed_airship) && !rejected_flight.loaded);
    }
    uint8_t *bad_airship_data = malloc(airship.extra_size);
    assert(bad_airship_data);
    memcpy(bad_airship_data, airship.extra, airship.extra_size);
    malformed_airship.extra = bad_airship_data;
    malformed_airship.extra_size = airship.extra_size;
    const size_t legacy_size = 44 + 8 +
        (flight.movement.key_count + flight.rotation.key_count) * sizeof(OilKey) +
        4 + flight.checkpoint_count * 12;
    const uint32_t legacy_version = 1;
    memcpy(bad_airship_data + 4, &legacy_version, sizeof(legacy_version));
    assert(!radio_airship_parse(&rejected_flight, &malformed_airship));
    malformed_airship.extra_size = legacy_size;
    assert(radio_airship_parse(&rejected_flight, &malformed_airship));
    assert(rejected_flight.loaded && !rejected_flight.pawn_loaded);
    memcpy(bad_airship_data, airship.extra, airship.extra_size);
    malformed_airship.extra_size = airship.extra_size;
    const float invalid_position = NAN;
    memcpy(bad_airship_data + legacy_size, &invalid_position, sizeof(invalid_position));
    assert(!radio_airship_parse(&rejected_flight, &malformed_airship));
    memcpy(bad_airship_data, airship.extra, airship.extra_size);
    memcpy(bad_airship_data + 8, &invalid_position, sizeof(invalid_position));
    assert(!radio_airship_parse(&rejected_flight, &malformed_airship));
    free(bad_airship_data);
    for (int rate = 30; rate <= 120; rate *= 2) {
        radio_airship_reset(&flight, 0);
        observer.y = flight.trigger[1] + flight.radius + 35;
        radio_airship_update(&flight, &observer, 0, 1);
        assert(!flight.started && flight.movement.time == 0);
        observer.y = flight.trigger[1];
        observer.hidden = 1;
        radio_airship_update(&flight, &observer, 0, 1);
        assert(!flight.started);
        observer.hidden = 0;
        radio_airship_update(&flight, &observer, 0, NAN);
        radio_airship_update(&flight, &observer, 0, -1);
        assert(!flight.started);
        for (int frame = 0; frame < 10 * rate; frame++)
            radio_airship_update(&flight, &observer, 0, 1.0f / rate);
        assert(fabsf(flight.movement.time - 10) < 0.001f);
        assert(radio_airship_model(&flight, transform));
        const float expected_yaw = (oil_key_curve(&flight.rotation, 10, 2) - 180) * 0.017453293f;
        assert(fabsf(transform[0] - cosf(expected_yaw)) < 0.0001f);
        assert(fabsf(transform[1] - sinf(expected_yaw)) < 0.0001f);
        for (int frame = 0; frame < 26 * rate; frame++)
            radio_airship_update(&flight, &observer, 0, 1.0f / rate);
        assert(flight.finished && flight.movement.time == flight.movement.length);
        observer.event_count = 1;
        observer.events[0].type = PEV_RESPAWN;
        radio_airship_update(&flight, &observer, 2, 0);
        assert(flight.finished && !flight.started && flight.movement.time == 0);
        observer.event_count = 0;
    }
    float airship_skin[128][12];
    const float identity[12] = {1,0,0, 0,1,0, 0,0,1, 0,0,0}, eye[3] = {3000, 0, 96};
    assert(flight.monitor.loaded);
    unsigned screen_sections = 0;
    for (unsigned section = 0; section < airship.section_count; section++)
        screen_sections += !!(airship.sections[section].flags & CHAR_RADIO_SCREEN);
    assert(screen_sections > 0);
    for (int texture = 0; texture < 6; texture++)
        assert(flight.monitor.textures[texture] >= 0 &&
               (unsigned)flight.monitor.textures[texture] < airship.texture_count);
    assert(fabsf(flight.monitor.tracks[0][0][0].length - 3.6927352f) < 0.00001f);
    assert(fabsf(flight.monitor.tracks[2][0][0].length - 3.2818584f) < 0.00001f);
    for (int rate = 30; rate <= 120; rate *= 2) {
        radio_airship_reset(&flight, 0);
        StageDialogueRun speech = {.ended_id = -1};
        flight.started = 1;
        flight.movement.time = 0.5f;
        int captures = 0;
        for (int frame = 0; frame < 4 * rate; frame++) {
            radio_monitor_update(&flight, &speech, NULL, &observer, 1.0f / rate);
            captures += flight.monitor.feed_due;
            for (int actor = 0; actor < 3; actor++) {
                radio_monitor_model(&flight.monitor, actor, transform);
                for (int component = 0; component < 12; component++) assert(isfinite(transform[component]));
            }
        }
        assert(flight.monitor.active && flight.monitor.state == 3 && flight.monitor.phase == 1);
        assert(captures >= 59 && captures <= 61);
        const float paused_clock = flight.monitor.clock;
        observer.dead_time = 1;
        radio_monitor_update(&flight, &speech, NULL, &observer, 1);
        assert(flight.monitor.clock == paused_clock && !flight.monitor.feed_due);
        observer.dead_time = 0;
        radio_monitor_update(&flight, &speech, NULL, &observer, NAN);
        radio_monitor_update(&flight, &speech, NULL, &observer, -1);
        assert(flight.monitor.clock == paused_clock);
        float uv[4], scroll[4], flash[4];
        assert(radio_monitor_params(&flight.monitor, uv, scroll, flash) == -1 && flash[3] == 1);
        for (int message = 1; message <= 2; message++) {
            speech.ended_id = message;
            radio_monitor_update(&flight, &speech, NULL, &observer, 1.0f / rate);
            assert(flight.monitor.screen == 1);
            const int texture = radio_monitor_params(&flight.monitor, uv, scroll, flash);
            assert(flash[3] == 2 && (texture == flight.monitor.textures[2] ||
                   texture == flight.monitor.textures[3] || texture == flight.monitor.textures[4]));
            speech.ended_id = -1;
            for (int frame = 0; frame <= rate / 3; frame++)
                radio_monitor_update(&flight, &speech, NULL, &observer, 1.0f / rate);
            assert(flight.monitor.screen == (message == 1 ? 2 : 0));
            assert(radio_monitor_params(&flight.monitor, uv, scroll, flash) ==
                   (message == 1 ? flight.monitor.textures[5] : -1));
        }
        assert(flight.monitor.state == 4);
        for (int frame = 0; frame < 2 * rate; frame++)
            radio_monitor_update(&flight, &speech, NULL, &observer, 1.0f / rate);
        assert(flight.monitor.state == 5 && flight.monitor.phase == 2);
        for (int frame = 0; frame < 2 * rate; frame++)
            radio_monitor_update(&flight, &speech, NULL, &observer, 1.0f / rate);
        assert(flight.monitor.state == 6);
        for (int frame = 0; frame < 7 * rate; frame++)
            radio_monitor_update(&flight, &speech, NULL, &observer, 1.0f / rate);
        assert(!flight.monitor.active && flight.monitor.finished);
        radio_airship_reset(&flight, 2);
        assert(flight.monitor.finished && !flight.monitor.active && flight.monitor.clock == 0);
        radio_airship_reset(&flight, 0);
        assert(!flight.monitor.finished && flight.monitor.loaded && flight.monitor.exit_time == -1);
    }
    assert(airship.clip_count == 0);
    for (uint32_t bone = 0; bone < airship.bone_count; bone++)
        memcpy(airship_skin[bone], identity, sizeof(identity));
    LevelVertex *airship_vertices = malloc(airship.vertex_count * sizeof(*airship_vertices));
    assert(airship_vertices);
    character_skin(&airship, (const float (*)[12])airship_skin, identity, eye, airship_vertices);
    for (uint32_t vertex = 0; vertex < airship.vertex_count; vertex++)
        for (int axis = 0; axis < 3; axis++) assert(isfinite(airship_vertices[vertex].pos[axis]));
    for (uint32_t texture = 0; texture < airship.texture_count; texture++)
        assert(airship.textures[texture].width <= 512 && airship.textures[texture].height <= 512);
    free(airship_vertices);
    character_free(&airship);
    Character aviator_model;
    snprintf(path, sizeof(path), "%s/../../bs06.bin", directory);
    assert(character_load(&aviator_model, path, error, sizeof(error)) == 0);
    assert(aviator_model.clip_count == 49 && aviator_model.bone_count <= 128);
    const int turn_clip = character_clip(&aviator_model, "Bs06_LocahuntFly_Flat");
    assert(turn_clip >= 0);
    const float turn_length = (aviator_model.clips[turn_clip].frames - 1) / aviator_model.clips[turn_clip].rate;
    assert(fabsf(turn_length - 0.46666667f) < 1e-5f);
    float hunt_end[2] = {0};
    for (int rate = 30; rate <= 120; rate *= 2) {
        BossBs05 hunt = {0};
        hunt.facing = 1;
        hunt.z = 83 + 512;
        hunt.d6.hunt_turn_length = turn_length;
        bs06_hunt_begin(&hunt, 0, 1);
        for (int frame = 0; frame < 5 * rate && hunt.d6.hunt_phase; frame++) bs06_hunt_step(&hunt, 1.0f / rate);
        assert(!hunt.d6.hunt_phase && hunt.facing == -1 && hunt.vy == 0 && hunt.vz == 0);
        if (rate == 30) hunt_end[0] = hunt.y, hunt_end[1] = hunt.z;
        else assert(fabsf(hunt.y - hunt_end[0]) < 0.01f && fabsf(hunt.z - hunt_end[1]) < 0.01f);
    }
    const char *fight_clips[] = {"Bs06_LocahuntHerald", "Bs06_LocahuntFly_In", "Bs06_LocahuntFly_Flat",
                                 "Bs06_LocahuntFly_Rise", "Bs06_Bombing", "Bs06_KonohaShootUp",
                                 "Bs06_KonohaShootDown", "Bs06_SPAttackDash", "Bs06_Appearance1",
                                 "Bs06_DamageFront", "Bs02_CollapseStart", "Bs02_CollapseStay"};
    for (unsigned clip = 0; clip < sizeof(fight_clips) / sizeof(fight_clips[0]); clip++) {
        const int animation = character_clip(&aviator_model, fight_clips[clip]);
        assert(animation >= 0);
        AnimLayer pose = {animation, 0, 0};
        character_pose(&aviator_model, NULL, &pose, 1, NULL, 0, 0, airship_skin);
        float fire[3];
        assert(character_socket(&aviator_model, "FireL", (const float (*)[12])airship_skin, identity, fire));
        for (int axis = 0; axis < 3; axis++) assert(isfinite(fire[axis]));
    }
    for (uint32_t texture = 0; texture < aviator_model.texture_count; texture++)
        assert(aviator_model.textures[texture].width <= 512 && aviator_model.textures[texture].height <= 512);
    for (int state = BS06_STAY; state <= BS06_HUNT_APPEAR_HERALD; state++) {
        const char *clip_name;
        float pose_time, pose_model[12];
        int loop;
        aviator.state = state;
        for (int direction = -1; direction <= 1; direction += 2) {
            aviator.d6.leaf_direction = direction;
            for (int pass = 1; pass <= 3; pass++) {
                aviator.d6.passes = pass;
                assert(bs06_pose(&aviator, &clip_name, &pose_time, &loop, pose_model));
                assert(character_clip(&aviator_model, clip_name) >= 0);
            }
        }
    }
    for (int state = 0; state <= 6; state++) {
        flight.monitor.state = state;
        assert(radio_monitor_pose(&flight.monitor, &aviator_model, 0, airship_skin));
        for (unsigned bone = 0; bone < aviator_model.bone_count; bone++)
            for (int component = 0; component < 12; component++) assert(isfinite(airship_skin[bone][component]));
    }
    character_free(&aviator_model);
    Character combat_model;
    snprintf(path, sizeof(path), "%s/../../bs06cam.bin", directory);
    assert(character_load(&combat_model, path, error, sizeof(error)) == 0);
    assert(combat_model.clip_count == 4);
    assert(character_clip(&combat_model, "Bs06_Camera_Staggers") >= 0);
    float combat_camera_skin[128][12];
    bs06_camera_skin(&combat_model, &(Bs06Camera){.pose_t = .5f}, combat_camera_skin);
    for (uint32_t bone = 0; bone < combat_model.bone_count; bone++)
        for (int component = 0; component < 12; component++)
            assert(isfinite(combat_camera_skin[bone][component]));
    character_free(&combat_model);
    snprintf(path, sizeof(path), "%s/../../bs06bomb.bin", directory);
    assert(character_load(&combat_model, path, error, sizeof(error)) == 0);
    assert(combat_model.vertex_count && combat_model.bone_count <= 128 && !combat_model.clip_count);
    for (uint32_t texture = 0; texture < combat_model.texture_count; texture++)
        assert(combat_model.textures[texture].width <= 512 && combat_model.textures[texture].height <= 512);
    character_free(&combat_model);
    AudioBank aviator_audio;
    snprintf(path, sizeof(path), "%s/audio.bin", directory);
    assert(audio_load(&aviator_audio, path, error, sizeof(error)) == 0);
    const char *aviator_cues[] = {"bs06_rotor", "bs06_move", "bs06_dash", "bs06_shot", "bs06_bomb_fall",
        "bs06_camera_fall", "bs06_camera_move", "bs06_camera_turn", "bs06_camera_up"};
    for (unsigned cue = 0; cue < sizeof(aviator_cues) / sizeof(aviator_cues[0]); cue++)
        assert(audio_find_cue(&aviator_audio, aviator_cues[cue]) >= 0);
    StageDialogue monitor_dialogue;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(stage_dialogue_load(&monitor_dialogue, path) == 0);
    for (int rate = 30; rate <= 120; rate *= 2) {
        StageDialogueRun speech;
        stage_dialogue_reset(&speech, &monitor_dialogue, &aviator_audio, NULL);
        Player spectator = {0};
        for (int frame = 0; frame < 45 * rate; frame++)
            stage_dialogue_update(&speech, NULL, &spectator, 1, 1.0f / rate);
        assert(speech.done[dialogue_index(&monitor_dialogue, 0)] && speech.current < 0);
        radio_airship_reset(&flight, 0);
        spectator.y = flight.trigger[1];
        spectator.z = flight.trigger[2] - 64;
        unsigned completed = 0;
        int photo = 0, returned = 0, departed = 0;
        for (int frame = 0; frame < 60 * rate; frame++) {
            radio_airship_update(&flight, &spectator, 0, 1.0f / rate);
            stage_dialogue_update(&speech, NULL, &spectator, 1, 1.0f / rate);
            radio_monitor_update(&flight, &speech, NULL, &spectator, 1.0f / rate);
            if (speech.ended_id >= 1 && speech.ended_id <= 3) completed |= 1u << speech.ended_id;
            photo |= flight.monitor.screen == 2;
            returned |= photo && flight.monitor.screen == 0 && flight.monitor.active;
            departed |= flight.monitor.state == 6 && flight.monitor.active;
        }
        assert(completed == 14 && photo && returned && departed && flight.monitor.finished);
        for (int checkpoint = 0; checkpoint <= 2; checkpoint += 2) {
            const int current = dialogue_index(&monitor_dialogue, 2);
            const DialogueMessage *message = &monitor_dialogue.messages[current];
            speech.current = current;
            message_open(&speech.msg, NULL, monitor_dialogue.pages, message->first, message->count);
            for (int id = 1; id <= 3; id++) {
                const int index = dialogue_index(&monitor_dialogue, id);
                speech.done[index] = 1;
                speech.wait[index] = 0;
            }
            spectator.event_count = 1;
            spectator.events[0].type = PEV_RESPAWN;
            radio_airship_update(&flight, &spectator, checkpoint, 0);
            radio_monitor_update(&flight, &speech, NULL, &spectator, 0);
            assert(speech.current == -1 && !message_active(&speech.msg) && speech.ended_id == -1);
            for (int id = 1; id <= 3; id++) {
                const int index = dialogue_index(&monitor_dialogue, id);
                assert(speech.done[index] == (checkpoint >= 2) && speech.wait[index] == -1);
            }
        }
    }
    stage_dialogue_free(&monitor_dialogue);
    AudioMixer aviator_mixer = {.bank = &aviator_audio, .cue_bank = &aviator_audio};
    BossBs05 audio_aviator = {.state = BS05_INTRO, .d6 = {.active = 1}};
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(audio_aviator.d6.rotor_on && aviator_mixer.head == 2);
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(aviator_mixer.head == 2);
    audio_aviator.state = BS06_BOMB_MOVE;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(aviator_mixer.head == 3);
    audio_aviator.d6.shots_pending = 2;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(aviator_mixer.head == 5 && !audio_aviator.d6.shots_pending);
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(aviator_mixer.head == 5);
    audio_aviator.state = BS05_DYING;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(!audio_aviator.d6.rotor_on && aviator_mixer.head == 6);
    audio_aviator.d6.shots_pending = 2;
    bs06_audio(&audio_aviator, NULL);
    assert(!audio_aviator.d6.shots_pending);
    audio_aviator.state = BS06_HUNT_APPEAR;
    bs06_audio(&audio_aviator, &aviator_mixer);
    unsigned camera_commands = aviator_mixer.head;
    audio_aviator.d6.drones[0] = (Bs06Camera){.active = 1, .state = 1, .sound_events = 1};
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(aviator_mixer.head == camera_commands + 1);
    audio_aviator.d6.drones[0].state = 2;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(audio_aviator.d6.camera_loop_on && aviator_mixer.head == camera_commands + 2);
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(aviator_mixer.head == camera_commands + 2);
    audio_aviator.d6.drones[0].sound_events = 2;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(aviator_mixer.head == camera_commands + 3);
    bs06_camera_leave(&audio_aviator.d6.drones[0]);
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(!audio_aviator.d6.camera_loop_on && aviator_mixer.head == camera_commands + 5);
    audio_aviator.d6.drones[0].sound_events = 7;
    bs06_audio(&audio_aviator, NULL);
    assert(!audio_aviator.d6.drones[0].sound_events);
    for (int voice = 1; voice <= 14; voice++) {
        char cue_name[32];
        snprintf(cue_name, sizeof(cue_name), "voice_avi_%d", voice);
        assert(audio_find_cue(&aviator_audio, cue_name) >= 0);
    }
    const int previous_voice = audio_aviator.d6.voice_cue;
    audio_aviator.bat.msg_open = 1;
    audio_aviator.state = BS06_HUNT_APPEAR_HERALD;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(audio_aviator.d6.voice_cue == previous_voice);
    audio_aviator.bat.msg_open = 0;
    audio_aviator.state = BS06_HUNT_APPEAR;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(audio_aviator.d6.voice_cue == audio_find_cue(&aviator_audio, "voice_avi_2") + 1);
    const unsigned voice_commands = aviator_mixer.head;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(aviator_mixer.head == voice_commands);
    audio_aviator.state = BS05_DYING;
    bs06_audio(&audio_aviator, &aviator_mixer);
    assert(!audio_aviator.d6.voice_cue);
        for (const char *const *cue = (const char *const[]){"bs15_rotor", "bs15_shot", "bs15_explosion",
            "bs15_wing_break", "zk03_missile", NULL}; *cue; cue++) assert(audio_find_cue(&aviator_audio, *cue) >= 0);
        static RadioMiddleScene feedback_scene;
        radio_middle_scene_reset(&feedback_scene);
        feedback_scene.active = 1;
        feedback_scene.boss.state = RADIO_MIDDLE_CORE;
        Player feedback_player = {0};
        unsigned commands = aviator_mixer.head;
        radio_middle_feedback(&feedback_scene, &feedback_player, NULL, &aviator_mixer);
        assert(feedback_scene.rotor_on && aviator_mixer.head == commands + 1);
        radio_middle_feedback(&feedback_scene, &feedback_player, NULL, &aviator_mixer);
        assert(aviator_mixer.head == commands + 1);
        feedback_scene.shot_sounds = 1;
        feedback_scene.missile_sounds = 2;
        radio_middle_feedback(&feedback_scene, &feedback_player, NULL, &aviator_mixer);
        assert(aviator_mixer.head == commands + 4 && !feedback_scene.shot_sounds && !feedback_scene.missile_sounds);
        feedback_player.dead_time = 1;
        radio_middle_feedback(&feedback_scene, &feedback_player, NULL, &aviator_mixer);
        assert(!feedback_scene.rotor_on && aviator_mixer.head == commands + 5);
        radio_middle_feedback(&feedback_scene, &feedback_player, NULL, &aviator_mixer);
        assert(aviator_mixer.head == commands + 5);
    audio_free(&aviator_audio);
    Character model;
    snprintf(path, sizeof(path), "%s/items.bin", directory);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    Items items;
    assert(items_init(&items, &model) == 0);
    const int pickups = items.count - items.placed_one_ups;  /* the 1-Ups follow them (one_up_test.c) */
    assert(pickups == 5 && items.placed == items.count && items.clip >= 0);
    static const float positions[5][2] = {
        {1166.970459f, 48398.996094f}, {1647.989990f, 8431.000977f},
        {3522.248779f, 2736}, {7518.618164f, 48400}, {7875.157227f, 6255.000488f}
    };
    Player player;
    Level level;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    unsigned matched_checkpoints = 0;
    for (unsigned volume = 0; volume < level.volume_count; volume++) {
        if (level.volumes[volume].type != VOLUME_CHECKPOINT) continue;
        observer.checkpoint_volume = (int)volume;
        const int id = radio_airship_restart_id(&flight, &level, &observer);
        matched_checkpoints |= 1u << id;
    }
    assert(matched_checkpoints == 255);
    for (unsigned spawn = 0; spawn < level.spawn_count; spawn++) {
        Player restart_player;
        player_init(&restart_player, &level, NULL, spawn);
        const PlayerInput idle = {0};
        for (int frame = 0; frame < 120; frame++) {
            player_update(&restart_player, &level, NULL, &idle, 1.0f / 60);
            assert(restart_player.dead_time <= 0);
        }
        fprintf(stderr, "Radio restart %u: y=%.1f z=%.1f grounded=%d\n", spawn,
            restart_player.y, restart_player.z, restart_player.grounded);
        assert(restart_player.grounded);
        const float settled_y = restart_player.y, settled_z = restart_player.z;
        for (int cheat = 0; cheat < 2; cheat++) {
            restart_player.unlimited_life = cheat;
            player_kill(&restart_player, level.plane_x);
            int returned = 0;
            for (int frame = 0; frame < 360; frame++) {
                player_update(&restart_player, &level, NULL, &idle, 1.0f / 60);
                returned |= player_has_event(&restart_player, PEV_RESPAWN);
                assert(!player_has_event(&restart_player, PEV_WARP));
            }
            assert(returned && restart_player.dead_time <= 0 && restart_player.grounded);
            assert(fabsf(restart_player.y - settled_y) < .01f && fabsf(restart_player.z - settled_z) < .01f);
        }
        player_free(&restart_player);
    }
    static RadioTower radio;
    const unsigned original_volumes = level.volume_count;
    snprintf(path, sizeof(path), "%s/hooks.bin", directory);
    size_t hook_size = 0;
    uint8_t *hook_data = file_read_all(path, &hook_size);
    assert(hook_data && !radio_tower_parse(&radio, &level, hook_data, hook_size - 1));
    assert(level.volume_count == original_volumes);
    assert(radio_tower_parse(&radio, &level, hook_data, hook_size));
    assert(!radio_tower_parse(&radio, &level, hook_data, hook_size - 1));
    assert(radio.count == 25 && level.volumes == radio.volumes);
    unsigned visual_counts[3] = {0};
    for (unsigned index = 0; index < radio.count; index++) {
        const RadioHook *hook = &radio.hooks[index];
        assert(hook->visual < 3);
        visual_counts[hook->visual]++;
        assert(radio_tower_hook_visual(&radio, hook->volume) == hook->visual);
        if (hook->mode & 28) assert(hook->visual == 2);
        Player rider = {0};
        assert(radio_tower_hook_lit(&radio, &rider, hook->volume) == (hook->visual != 2));
        rider.hang = HANG_HOOK;
        rider.hook = hook->volume;
        assert(radio_tower_hook_lit(&radio, &rider, hook->volume));
        rider.hook = radio.hooks[(index + 1) % radio.count].volume;
        assert(radio_tower_hook_lit(&radio, &rider, hook->volume) == (hook->visual != 2));
        rider.hook = hook->volume;
        rider.hang = 0;
        assert(radio_tower_hook_lit(&radio, &rider, hook->volume) == (hook->visual != 2));
    }
    assert(visual_counts[0] == 4 && visual_counts[1] == 18 && visual_counts[2] == 3);
    {
        static RadioTower directions;
        directions.count = 1;
        RadioHook *hook = &directions.hooks[0];
        hook->visual = 1;
        hook->volume = 7;
        hook->curve = (OilFoothold){.length = 2, .key_count = 2, .time = 1,
            .keys = {{.mode = 1}, {.time = 2, .value = {0, 400, 0}, .mode = 1}}};
        assert(radio_tower_hook_arrow(&directions, 7) == RADIO_HOOK_RIGHT);
        hook->curve.reverse = 1;
        assert(radio_tower_hook_arrow(&directions, 7) == RADIO_HOOK_LEFT);
        hook->curve.keys[1].value[1] = 0;
        hook->curve.keys[1].value[2] = 400;
        assert(radio_tower_hook_arrow(&directions, 7) == RADIO_HOOK_DOWN);
        hook->curve.reverse = 0;
        assert(radio_tower_hook_arrow(&directions, 7) == RADIO_HOOK_UP);
        hook->curve.time = 2;
        assert(radio_tower_hook_arrow(&directions, 7) == RADIO_HOOK_UP);
        hook->curve.time = 0;
        hook->curve.reverse = 1;
        assert(radio_tower_hook_arrow(&directions, 7) == RADIO_HOOK_UP);
        hook->curve.key_count = 0;
        assert(radio_tower_hook_arrow(&directions, 7) == RADIO_HOOK_LEFT);
    }
    {
        static RadioTower legacy;
        Level legacy_level = {.plane_x = level.plane_x};
        const uint32_t version = 5;
        memcpy(hook_data + 4, &version, 4);
        assert(radio_tower_parse(&legacy, &legacy_level, hook_data, hook_size - radio.count * 4));
        for (unsigned index = 0; index < legacy.count; index++) assert(legacy.hooks[index].visual == 0);
    }
    free(hook_data);
    const char *hook_banks[3] = {"gm29.bin", "gm29twin.bin", "gm29event.bin"};
    for (unsigned visual = 0; visual < 3; visual++) {
        Character model = {0};
        snprintf(path, sizeof(path), "%s/../../%s", directory, hook_banks[visual]);
        assert(!character_load(&model, path, error, sizeof(error)));
        assert(model.bone_count && model.vertex_count && model.clip_count == 1 && model.clips[0].frames > 1);
        unsigned light_sections = 0, cyan_panels = 0;
        for (unsigned section = 0; section < model.section_count; section++) {
            const CharSection *material = &model.sections[section];
            if (visual == 1 && material->photon[2] > material->photon[0]) {
                assert(material->flags & CHAR_HOOK_PANEL);
                assert(material->diffuse >= 0 && (unsigned)material->diffuse + 3 < model.texture_count);
                for (unsigned turn = 1; turn < 4; turn++) {
                    const LevelTexture *previous = &model.textures[material->diffuse + turn - 1];
                    const LevelTexture *rotated = &model.textures[material->diffuse + turn];
                    assert(rotated->format == TEX_RGBA8);
                    assert(rotated->width == previous->height && rotated->height == previous->width);
                    for (unsigned row = 0; row < previous->height; row++)
                        for (unsigned column = 0; column < previous->width; column++) {
                            const unsigned source = (row * previous->width + column) * 4;
                            const unsigned target = (column * previous->height + previous->height - 1 - row) * 4;
                            for (unsigned channel = 0; channel < 4; channel++)
                                assert(abs((int)rotated->data[target + channel] - previous->data[source + channel]) <= 1);
                        }
                }
                assert(material->photon[1] > material->photon[0] && material->shade >= 0);
                assert(material->pulse[0] == 0 && material->pulse[1] == 0);
                assert(material->diffuse >= 0 && (unsigned)material->diffuse < model.texture_count);
                const LevelTexture *panel = &model.textures[material->diffuse];
                assert(panel->format == TEX_RGBA8);
                unsigned background = 0, arrows = 0;
                for (unsigned pixel = 0; pixel < (unsigned)panel->width * panel->height; pixel++) {
                    const uint8_t *colour = panel->data + pixel * 4;
                    assert(colour[3] == 128);
                    background += colour[0] < 32 && colour[1] >= 128 && colour[2] >= 140;
                    arrows += colour[0] > 100;
                }
                assert(background && arrows);
                cyan_panels++;
                continue;
            }
            if (visual == 2 && material->photon[1] > 0) {
                assert(material->dash == material->diffuse);
            } else if (visual == 2) {
                assert(material->dash >= 0 && (unsigned)material->dash < model.texture_count);
                assert(material->dash != material->diffuse);
                const LevelTexture *inactive = &model.textures[material->dash];
                assert(inactive->format == TEX_RGBA8);
                for (unsigned pixel = 0; pixel < (unsigned)inactive->width * inactive->height; pixel++) {
                    const uint8_t *colour = inactive->data + pixel * 4;
                    assert(colour[0] == colour[1] && colour[1] == colour[2]);
                }
            }
            if (material->photon[1] <= 0) continue;
            assert(material->shade >= 0);
            assert(material->photon[1] > material->photon[0] && material->photon[0] > material->photon[2]);
            assert(material->photon[2] > 0 && material->pulse[0] > 0 && material->pulse[1] > 0);
            assert(material->rim[0] == 0 && material->rim[1] == 0 && material->rim[2] == 0);
            assert(material->diffuse >= 0 && (unsigned)material->diffuse < model.texture_count);
            const LevelTexture *texture = &model.textures[material->diffuse];
            assert(texture->format == TEX_RGBA8);
            unsigned lit_pixels = 0, unlit_pixels = 0;
            for (unsigned pixel = 0; pixel < (unsigned)texture->width * texture->height; pixel++) {
                const unsigned mask = texture->data[pixel * 4 + 3];
                assert(mask >= 128);
                lit_pixels += mask < 192;
                unlit_pixels += mask > 250;
            }
            assert(lit_pixels && unlit_pixels);
            float bright[3], dim[3];
            character_photon(material, .25f / material->pulse[0], bright);
            character_photon(material, .75f / material->pulse[0], dim);
            assert(bright[1] > dim[1]);
            light_sections++;
        }
        assert(light_sections);
        assert(cyan_panels == (visual == 1));
        if (visual) {
            assert(model.bone_count == 5);
            float pose[5][12];
            const AnimLayer start = {0, 0, 0};
            character_pose(&model, NULL, &start, 1, NULL, 0, 0, pose);
            for (unsigned bone = 0; bone < model.bone_count; bone++)
                for (unsigned component = 0; component < 12; component++) {
                    const float expected = component == 0 || component == 4 || component == 8 ? 1 : 0;
                    assert(fabsf(pose[bone][component] - expected) < .05f);
                }
            for (unsigned bone = 2; bone <= 4; bone += 2) {
                const float *inverse = model.inv_bind[bone];
                float min_axial = 1e30f, max_axial = -1e30f, min_radial = 1e30f, max_radial = -1e30f;
                unsigned blade_vertices = 0;
                for (unsigned vertex = 0; vertex < model.vertex_count; vertex++) {
                    const CharVertex *blade = &model.vertices[vertex];
                    if (blade->bone[0] != bone || blade->weight[0] != 255) continue;
                    float axial = inverse[10];
                    for (unsigned axis = 0; axis < 3; axis++) axial += blade->pos[axis] * inverse[axis * 3 + 1];
                    min_axial = fminf(min_axial, axial); max_axial = fmaxf(max_axial, axial);
                    min_radial = fminf(min_radial, blade->pos[0]); max_radial = fmaxf(max_radial, blade->pos[0]);
                    blade_vertices++;
                }
                assert(blade_vertices && max_axial - min_axial < .4f * (max_radial - min_radial));
            }
            float rotation_change = 0;
            for (unsigned sample = 0; sample <= 32; sample++) {
                const AnimLayer spin = {0, character_clip_length(&model, 0) * sample / 32, 1};
                character_pose(&model, NULL, &spin, 1, NULL, 0, 0, pose);
                for (unsigned bone = 2; bone <= 4; bone += 2) {
                    const float *inverse = model.inv_bind[bone];
                    rotation_change = fmaxf(rotation_change, fabsf(pose[bone][0] - 1));
                    for (unsigned point = 0; point < 2; point++) {
                        float shaft[3] = {0};
                        for (unsigned axis = 0; axis < 3; axis++) {
                            for (unsigned row = 0; row < 3; row++)
                                shaft[axis] -= inverse[9 + row] * inverse[axis * 3 + row];
                            shaft[axis] += point * 10 * inverse[axis * 3 + 1];
                        }
                        for (unsigned axis = 0; axis < 3; axis++) {
                            float position = pose[bone][9 + axis];
                            for (unsigned row = 0; row < 3; row++)
                                position += shaft[row] * pose[bone][row * 3 + axis];
                            assert(fabsf(position - shaft[axis]) < .05f);
                        }
                    }
                }
            }
            assert(rotation_change > 1);
        }
        LevelVertex *vertices = malloc(model.vertex_count * sizeof(*vertices));
        assert(vertices);
        CharacterSkinCache cache = {0};
        const float transform[12] = PLAYER_HOOK_SKIN;
        const float hook_eye[3] = {-PLAY_CAMERA_DISTANCE, 0, PLAY_CAMERA_HEIGHT};
        const AnimLayer animation = {0, .25f, 1};
        character_skin_cached(&cache, &model, &animation, transform, hook_eye, vertices);
        float min_depth = 1e30f, max_depth = -1e30f, min_side = 1e30f, max_side = -1e30f;
        float min_light = 1, max_light = 0;
        unsigned ring_vertices = 0;
        for (unsigned vertex = 0; vertex < model.vertex_count; vertex++) {
            const float *position = vertices[vertex].pos;
            for (unsigned axis = 0; axis < 3; axis++) assert(isfinite(position[axis]));
            min_light = fminf(min_light, vertices[vertex].uv1[0]);
            max_light = fmaxf(max_light, vertices[vertex].uv1[0]);
            if (position[2] >= 0) continue;
            ring_vertices++;
            min_depth = fminf(min_depth, position[0]); max_depth = fmaxf(max_depth, position[0]);
            min_side = fminf(min_side, position[1]); max_side = fmaxf(max_side, position[1]);
        }
        assert(ring_vertices && max_side - min_side > 2 * (max_depth - min_depth));
        assert(max_light - min_light > .25f);
        free(vertices);
        character_free(&model);
    }
    assert(radio.count == 25 && level.volume_count == original_volumes + 25);
    unsigned boss_hooks = 0;
    for (unsigned index = 0; index < radio.count; index++) {
        if (!(radio.hooks[index].mode & 4)) continue;
        boss_hooks++;
        observer.hang = HANG_HOOK;
        observer.hook = radio.hooks[index].volume;
    }
    assert(boss_hooks == 1);
    for (int rate = 30; rate <= 120; rate *= 2) {
        Player arrival;
        player_init(&arrival, &level, NULL, 0);
        radio_tower_reset(&radio, &level);
        for (unsigned index = 0; index < radio.count; index++) {
            const RadioHook *hook = &radio.hooks[index];
            if (!(hook->mode & 4)) continue;
            arrival.y = arrival.previous_y = hook->position[1];
            arrival.z = arrival.previous_z = hook->position[2] - 190;
            arrival.vz = 500;
            arrival.grounded = 0;
        }
        int grabbed = 0;
        const PlayerInput idle = {0};
        for (int frame = 0; frame < rate * 6; frame++) {
            arrival.demo = radio_tower_scene(&radio);
            radio_tower_update(&radio, &level, &arrival, NULL, 1.0f / rate);
            radio_tower_transfer(&radio, &arrival, &level, 1.0f / rate);
            player_update(&arrival, &level, NULL, &idle, 1.0f / rate);
            grabbed |= arrival.hang == HANG_HOOK;
            assert(arrival.dead_time <= 0);
        }
        assert(grabbed && radio.transferred && !arrival.demo && arrival.grounded);
        assert(radio_tower_arena_ready(&radio, &arrival) && bs06_can_enter(&arrival));
        player_free(&arrival);
    }
    radio_tower_reset(&radio, &level);
    float boss_hook[2] = {0, 0};
    for (unsigned index = 0; index < radio.count; index++)
        if (radio.hooks[index].mode & 4) memcpy(boss_hook, level.volumes[radio.hooks[index].volume].box, sizeof(boss_hook));
    assert(!radio_tower_transfer(&radio, &observer, &level, .4f));
    Camera ride_view = {.pos = {-2100, 3800, 55000}};
    assert(radio_tower_fade(&radio) == 0 && radio_transfer_camera(&radio, &ride_view) == 0);
    assert(!radio_tower_transfer(&radio, &observer, &level, 2.1f));
    /* InterpData_16 at 2.5 s: the hook (and Beck on it) rose 554 and came 530 nearer the camera. */
    assert(fabsf(level.volumes[observer.hook].box[1] - boss_hook[1] - 554.18f) < .5f);
    assert(fabsf(level.plane_x - radio.plane_x + 530.35f) < .5f && observer.plane_x == level.plane_x);
    assert(radio_tower_fade(&radio) == 1);
    const float ride_sx = radio_transfer_camera(&radio, &ride_view);
    assert(fabsf(ride_sx - 1) < .01f && fabsf(ride_view.pos[2] - 55093.32f - 671.94f) < .5f);
    assert(!radio_tower_transfer(&radio, &observer, &level, .3f));
    assert(observer.demo && radio.transfer && !radio.transferred && radio_tower_scene(&radio));
    assert(radio_tower_transfer(&radio, &observer, &level, .1f));
    assert(observer.hang == HANG_NONE && radio.transferred && level.plane_x == radio.plane_x);
    assert(observer.y == radio.arrival[1] && observer.z == radio.arrival[2]);
    assert(observer.previous_y == observer.y && observer.previous_z == observer.z);
    assert(observer.vy == 0 && observer.vz == 0 && observer.spawn < level.spawn_count);
    /* Black until BossStart a second after the teleport, the fade back .5 s after that. */
    assert(radio_tower_scene(&radio) && !radio_tower_arena_ready(&radio, &observer) && radio_tower_fade(&radio) == 1);
    assert(!radio_tower_transfer(&radio, &observer, &level, 1.05f));
    assert(!radio_tower_scene(&radio) && radio_tower_arena_ready(&radio, &observer) && radio_tower_fade(&radio) == 1);
    assert(!radio_tower_transfer(&radio, &observer, &level, .7f));
    assert(radio_tower_fade(&radio) > .4f && radio_tower_fade(&radio) < .6f);
    assert(!radio_tower_transfer(&radio, &observer, &level, 10));
    assert(radio_tower_fade(&radio) == 0 && radio_tower_arena_ready(&radio, &observer));
    radio_tower_reset(&radio, &level);
    assert(!radio.transfer && !radio.transferred && radio.transfer_time == 0);
    unsigned middle_hooks = 0;
    for (unsigned index = 0; index < radio.count; index++) {
        RadioHook *hook = &radio.hooks[index];
        if (!(hook->mode & 8)) continue;
        middle_hooks++;
        observer.hang = HANG_HOOK;
        observer.hook = hook->volume;
        observer.demo = 0;
        for (int frame = 0; frame < 301; frame++) {
            radio_tower_update(&radio, &level, &observer, NULL, 1.0f / 60);
            radio_middle_arrival(&radio, &observer, &level);
            if (!radio.middle_arrived) {
                const PlayerInput escape = {.jump_pressed = 1, .dash_pressed = 1, .move = 1, .climb = -1};
                player_update(&observer, &level, NULL, &escape, 1.0f / 60);
                assert(observer.demo && observer.hang == HANG_HOOK && observer.hook == hook->volume);
            }
        }
        assert(radio.middle_started && radio.middle_arrived && !observer.demo && observer.hang == HANG_NONE);
        assert(observer.hook_last == hook->volume && observer.hook_lock > 0);
        assert(level.plane_x < -5900);
        for (int frame = 0; frame < 400; frame++) radio_tower_update(&radio, &level, &observer, NULL, 1.0f / 60);
        assert(hook->curve.time == 0 && hook->curve.reverse && radio.middle_arrived);
        float hook_origin[3];
        assert(radio_tower_hook_origin(&radio, &observer, &level, hook->volume, hook_origin));
        assert(fabsf(hook_origin[0] - hook->position[0] - 64) < .001f);
        radio_tower_reset(&radio, &level);
        assert(!radio.middle_started && !radio.middle_arrived && level.plane_x == radio.plane_x);
    }
    assert(middle_hooks == 1);
    unsigned return_zone_count = 0;
    snprintf(path, sizeof(path), "%s/camera.bin", directory);
    CameraZone *return_zones = stage_camera_load(path, &return_zone_count);
    assert(return_zones && return_zone_count);
    unsigned exit_hooks = 0;
    for (unsigned index = 0; index < radio.count; index++) {
        RadioHook *hook = &radio.hooks[index];
        if (!(hook->mode & 16)) continue;
        exit_hooks++;
        assert(hook->curve.length == 3 && hook->curve.key_count >= 2);
        assert(!level.volumes[hook->volume].type);
        observer.hang = HANG_NONE;
        radio_tower_update(&radio, &level, &observer, NULL, 4);
        assert(hook->curve.time == 0);
        radio.middle_exit_ready = 1;
        level.plane_x = observer.plane_x = -6000.494f;
        radio_tower_update(&radio, &level, &observer, NULL, 3);
        assert(hook->curve.time == 3 && level.volumes[hook->volume].type == VOLUME_HANG);
        static RadioMiddleScene returning_scene;
        returning_scene.active = 1;
        assert(radio_middle_suppress_ambient(&returning_scene, &radio));
        observer.hang = HANG_HOOK;
        observer.hook = hook->volume;
        const CameraZone return_zone = {.box = {-100000, -100000, 100000, 100000},
            .limit = {0, 0, 2000, 2000}, .flags = CAMERA_ZONE_FRAMING | 15, .force_zoom = 2, .speed = 6};
        Camera return_camera = {.zones = &return_zone, .zone_count = 1};
        Camera authored_return_camera = {.zones = return_zones, .zone_count = return_zone_count, .roll = .4f};
        float return_start_x = 0, return_distance = 0;
        int return_frames = 0;
        for (int frame = 0; frame < 182; frame++) {
            radio_tower_update(&radio, &level, &observer, NULL, 1.0f / 60);
            radio_middle_exit(&radio, &observer, &level);
            assert(!radio_middle_suppress_ambient(&returning_scene, &radio));
            if (!radio.middle_exited) {
                const PlayerInput escape = {.jump_pressed = 1, .dash_pressed = 1, .move = -1, .climb = -1};
                player_update(&observer, &level, NULL, &escape, 1.0f / 60);
                assert(observer.demo && observer.hang == HANG_HOOK && observer.hook == hook->volume);
                assert(radio_return_camera(&radio, &observer, &return_camera));
                assert(radio_return_camera(&radio, &observer, &authored_return_camera));
                assert(!memcmp(return_camera.pos, authored_return_camera.pos, sizeof(return_camera.pos)));
                assert(authored_return_camera.zones == return_zones && authored_return_camera.roll == 0);
                View return_view;
                camera_view(&authored_return_camera, &return_view);
                const float center[3] = {observer.plane_x, observer.y, observer.z + 64};
                authored_return_camera.draw_distance = 10000;
                assert(view_visible(&return_view, &authored_return_camera, center, 80));
                if (!return_frames) {
                    return_start_x = return_camera.pos[0];
                    return_distance = return_camera.pos[0] - observer.plane_x;
                }
                assert(fabsf(return_camera.pos[0] - observer.plane_x - return_distance) < .1f);
                assert(fabsf(return_camera.pos[1] - observer.y) < 500);
                assert(fabsf(return_camera.pos[2] - observer.z) < 500);
                return_frames++;
            } else {
                float previous_camera[3];
                memcpy(previous_camera, authored_return_camera.pos, sizeof(previous_camera));
                camera_follow(&authored_return_camera, observer.plane_x, observer.y, observer.z, observer.facing, 1.0f / 60);
                for (int axis = 0; axis < 3; axis++)
                    assert(fabsf(authored_return_camera.pos[axis] - previous_camera[axis]) < 100);
            }
        }
        assert(return_frames > 150 && return_camera.pos[0] - return_start_x > 5000);
        assert(!radio_return_camera(&radio, &observer, &return_camera));
        assert(radio.middle_exited && !observer.demo && observer.hang == HANG_NONE);
        assert(observer.plane_x == radio.plane_x && level.plane_x == radio.plane_x);
        assert(observer.hook_last == hook->volume && observer.hook_lock > 0);
        assert(observer.y == hook->position[1] && observer.z == hook->position[2] - 185);
        radio_tower_reset(&radio, &level);
        assert(!radio.middle_exit_ready && !radio.middle_exiting && !radio.middle_exited);
    }
    assert(exit_hooks == 1);
    free(return_zones);
    for (int rate = 30; rate <= 120; rate *= 2) {
        radio_tower_reset(&radio, &level);
        RadioHook *west = NULL;
        for (unsigned index = 0; index < radio.count; index++)
            if (radio.hooks[index].position[1] == -4480) west = &radio.hooks[index];
        assert(west && west->position[2] == 45344 && west->mode == 2);
        Player climber;
        player_init(&climber, &level, NULL, 0);
        climber.y = climber.previous_y = -4060;
        climber.z = climber.previous_z = 45088;
        climber.grounded = 1;
        int grabbed = 0;
        for (int frame = 0; frame < rate * 5; frame++) {
            PlayerInput input = {.jump_pressed = frame == 0, .jump_held = 1,
                .move = climber.y > west->position[1] ? -1 : 1};
            if (climber.hang == HANG_HOOK) {
                assert(climber.hook == west->volume);
                grabbed = 1;
                input.move = 0;
            }
            radio_tower_update(&radio, &level, &climber, NULL, 1.0f / rate);
            player_update(&climber, &level, NULL, &input, 1.0f / rate);
            assert(!climber.dead_time);
        }
        assert(grabbed && climber.hang == HANG_HOOK && west->curve.time == west->curve.length);
        assert(climber.z > 45950);
        int intermediate = 0, dashed = 0, landed = 0;
        for (int frame = 0; frame < rate * 6 && !landed; frame++) {
            int jump = frame == 0;
            if (!intermediate && climber.grounded) {
                assert(fabsf(climber.z - 46112) < 1);
                intermediate = 1;
                dashed = 0;
            }
            /* from the intermediate floor: a dash jump to the board's edge, hang on it and climb */
            int dash = intermediate ? !dashed && climber.grounded : !dashed && climber.z > 46160;
            if (intermediate && dashed && climber.dashing && climber.grounded) jump = 1;
            if (dash) dashed = 1;
            const PlayerInput input = {.jump_pressed = jump, .jump_held = 1,
                .dash_pressed = dash, .move = intermediate ? 1 : -1, .climb = 1};
            radio_tower_update(&radio, &level, &climber, NULL, 1.0f / rate);
            player_update(&climber, &level, NULL, &input, 1.0f / rate);
            landed = climber.grounded && climber.z >= 46430;
            assert(!climber.dead_time);
        }
        assert(intermediate && landed);
        player_free(&climber);
    }
    assert(level.wind_count == 6);
    for (unsigned index = 0; index < 4; index++) {
        assert(level.winds[index].velocity[0] == 0 && level.winds[index].velocity[2] == 0);
        assert(level.winds[index].velocity[1] == (index < 2 ? 300 : -300));
        for (int rate = 30; rate <= 120; rate *= 2) {
            Level air = {.winds = &level.winds[index], .wind_count = 1};
            Player drifting;
            player_init(&drifting, &air, NULL, 0);
            drifting.y = drifting.previous_y = (air.winds[0].min[1] + air.winds[0].max[1]) * .5f;
            drifting.z = drifting.previous_z = (air.winds[0].min[2] + air.winds[0].max[2]) * .5f;
            drifting.grounded = 0;
            const float initial_y = drifting.y;
            const PlayerInput idle = {0};
            player_update(&drifting, &air, NULL, &idle, 1.0f / rate);
            assert(fabsf(drifting.y - initial_y - air.winds[0].velocity[1] / rate) < .01f);
            assert(drifting.vy == 0);
            drifting.y = drifting.previous_y = air.winds[0].max[1] + 100;
            const float outside_y = drifting.y;
            player_update(&drifting, &air, NULL, &idle, 1.0f / rate);
            assert(drifting.y == outside_y);
            player_free(&drifting);
        }
    }
    const LevelWind *updraft = &level.winds[4];
    assert(fabsf(updraft->min[1] - 7360) < 0.01f && fabsf(updraft->max[2] - 56800) < 0.01f);
    assert(updraft->velocity[0] == 0 && updraft->velocity[1] == 0 && updraft->velocity[2] == 400);
    unsigned green_lamps = 0;
    for (unsigned batch = 0; batch < level.batch_count; batch++) {
        const LevelBatch *lamp = &level.batches[batch];
        if ((lamp->flags & (BATCH_EMISSIVE_OVERLAY | BATCH_ADDITIVE)) ==
            (BATCH_EMISSIVE_OVERLAY | BATCH_ADDITIVE) && lamp->tint[0] == 0 &&
            lamp->tint[1] > 2 && lamp->tint[2] > .6f && lamp->tint[2] < .8f) green_lamps++;
    }
    assert(green_lamps > 0);
    for (int rate = 30; rate <= 120; rate *= 2) {
        radio_tower_reset(&radio, &level);
        Player climber;
        player_init(&climber, &level, NULL, 0);
        climber.y = climber.previous_y = 8448;
        climber.z = climber.previous_z = 54048;
        climber.grounded = 1;
        radio_tower_update(&radio, &level, &climber, NULL, 0);
        float apex = climber.z;
        for (int frame = 0; frame < rate * 3; frame++) {
            const PlayerInput input = {.jump_pressed = frame == 0, .jump_held = 1};
            radio_tower_update(&radio, &level, &climber, NULL, 1.0f / rate);
            player_update(&climber, &level, NULL, &input, 1.0f / rate);
            apex = fmaxf(apex, climber.z);
            assert(!climber.dead_time);
        }
        assert(apex > 54402);  /* the updraft lifts the 272 jump into hanging reach of the 512 step (top 54560) */
        climber.y = climber.previous_y = 11000;
        climber.z = climber.previous_z = 53000;
        climber.vy = climber.vz = 0;
        climber.grounded = 0;
        for (int frame = 0; frame < rate / 5; frame++) {
            const PlayerInput input = {.dash_pressed = frame == 0, .dash_held = 1};
            player_update(&climber, &level, NULL, &input, 1.0f / rate);
            assert(climber.dashing && !climber.grounded);
        }
        assert(fabsf(climber.z - 53080) < 0.2f);
        player_free(&climber);
    }
    for (int rate = 30; rate <= 120; rate *= 2) {
        Player climber;
        player_init(&climber, &level, NULL, 0);
        climber.y = climber.previous_y = 8448;
        climber.z = climber.previous_z = 54048;
        climber.grounded = 1;
        const PlayerInput idle = {0};
        for (int frame = 0; frame < rate / 2; frame++) player_update(&climber, &level, NULL, &idle, 1.0f / rate);
        assert(climber.grounded && fabsf(climber.z - 54048) < .01f);
        int hung = 0, landed = 0;
        for (int frame = 0; frame < rate * 3 && !landed; frame++) {
            /* up the updraft, towards the step on the way down: hang on its edge and climb */
            const PlayerInput input = {.jump_pressed = frame == 0, .jump_held = 1,
                .move = climber.z >= 54400 || hung ? -1 : 0, .climb = 1};
            player_update(&climber, &level, NULL, &input, 1.0f / rate);
            hung |= climber.hang == HANG_HOLD;
            landed = climber.grounded && climber.z >= 54559;
            assert(!climber.dead_time);
        }
        assert(hung && landed);
        player_free(&climber);
        for (int outside = 0; outside < 3; outside++) {
            Level air = level;
            if (outside == 2) air.plane_x = 1000;
            player_init(&climber, &air, NULL, 0);
            climber.y = climber.previous_y = outside == 0 ? 12000 : 11000;
            climber.z = climber.previous_z = outside == 1 ? 57000 : 53000;
            const float initial_z = climber.z;
            climber.grounded = 0;
            for (int frame = 0; frame < rate / 5; frame++) {
                const PlayerInput input = {.dash_pressed = frame == 0, .dash_held = 1};
                player_update(&climber, &air, NULL, &input, 1.0f / rate);
                assert(climber.dashing && fabsf(climber.z - initial_z) < .01f);
            }
            player_free(&climber);
        }
    }
    radio_tower_reset(&radio, &level);
    unsigned modes[3] = {0};
    for (unsigned index = 0; index < radio.count; index++)
        if (!(radio.hooks[index].mode & 28)) modes[radio.hooks[index].mode]++;
    assert(modes[0] == 4 && modes[1] == 13 && modes[2] == 5);
    int placed_count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &placed_count);
    assert(placed && placed_count == 49);
    int counts[ENEMY_TYPES] = {0}, mounted = 0, stationary = 0;
    for (int index = 0; index < placed_count; index++) {
        const int type = enemy_type_named(placed[index].type);
        assert(type >= 0);
        counts[type]++;
        if (type == ENEMY_ZK25 && (placed[index].flags >> 8 & 1)) mounted++;
        if (type == ENEMY_ZK27 && (placed[index].flags & 1)) stationary++;
        if (type == ENEMY_ZK26) assert(placed[index].param[0] == 400 && placed[index].param[1] == 330);
    }
    for (unsigned index = 0; index < level.enemy_count; index++) {
        const int type = enemy_type_named(level.enemies[index].type);
        assert(type >= 0);
        counts[type]++;
    }
    assert(counts[ENEMY_ZK01] == 8 && counts[ENEMY_ZK03] == 1 && counts[ENEMY_ZK05] == 8);
    assert(counts[ENEMY_ZK08] == 2 && counts[ENEMY_ZK25] == 12 && mounted == 7);
    assert(counts[ENEMY_ZK27] == 6 && stationary == 2);
    assert(counts[ENEMY_ZK26] == 14);
    const uint64_t loaded = stage_enemy_types(&level, placed, placed_count);
    assert((loaded & (1ull << ENEMY_ZK27L)) && (loaded & (1ull << ENEMY_ZK27R)));
    assert(loaded & (1ull << ENEMY_ZK26DIV));
    {
        static Enemies distant;
        static Crates route_crates;
        Character crate_models[2] = {0}, empty = {0};
        const Character *models[ENEMY_TYPES];
        for (int type = 0; type < ENEMY_TYPES; type++) models[type] = &empty;
        Player observer;
        player_init(&observer, &level, NULL, 0);
        observer.y = 3072;
        observer.z = 500;
        observer.hidden = 1;
        enemies_init_stage(&distant, &level, models, placed, placed_count);
        for (int kind = 0; kind < 2; kind++) {
            char error[256];
            snprintf(path, sizeof(path), "%s/crates%d.bin", directory, kind);
            assert(!character_load(&crate_models[kind], path, error, sizeof(error)));
            assert((kind ? crates_add_kind(&route_crates, &crate_models[kind]) :
                           crates_init(&route_crates, &crate_models[kind])) >= 0);
        }
        for (int frame = 0; frame < 600; frame++) {
            enemies_update(&distant, &observer, &level, &observer.grid, 1.0f / 60);
            crates_update(&route_crates, &observer, &level, 1.0f / 60);
        }
        for (int index = 0; index < route_crates.count; index++) {
            assert(route_crates.c[index].alive && route_crates.c[index].grounded);
            assert(fabsf(route_crates.c[index].z - route_crates.c[index].spawn[2]) < 16);
        }
        for (int index = 0; index < distant.count; index++)
            if (distant.e[index].spawn_z > 40000) assert(!distant.e[index].active);
        observer.plane_x = -6000;
        observer.event_count = 1;
        observer.events[0] = (PlayerEvent){.type = PEV_SHOT_HIT, .shot = 0,
            .pos = {-6000, route_crates.c[0].y, route_crates.c[0].z}};
        const int crate_health = route_crates.c[0].health;
        crates_update(&route_crates, &observer, &level, 1.0f / 60);
        assert(route_crates.c[0].health == crate_health);
        observer.plane_x = observer.events[0].pos[0] = 0;
        crates_update(&route_crates, &observer, &level, 1.0f / 60);
        assert(route_crates.c[0].health < crate_health);
        observer.event_count = 0;
        observer.z = 41773;
        enemies_update(&distant, &observer, &level, &observer.grid, 1.0f / 60);
        int nearby_active = 0;
        for (int index = 0; index < distant.count; index++)
            if (distant.e[index].spawn_y == 3072 && distant.e[index].spawn_z == 41773)
                nearby_active |= distant.e[index].active;
        assert(nearby_active);
        level.plane_x = observer.plane_x = -6000;
        radio_tower_reset(&radio, &level);
        observer.plane_x = level.plane_x;
        player_respawn(&observer, &level, observer.spawn);
        observer.respawn_pending = 0;
        enemies_init_stage(&distant, &level, models, placed, placed_count);
        assert(distant.plane_x == radio.plane_x && observer.plane_x == radio.plane_x);
        observer.event_count = 0;
        radio_tower_update(&radio, &level, &observer, &distant, 0);
        RadioHook *occupied_hook = NULL;
        for (unsigned index = 0; index < radio.count; index++)
            if (radio.hooks[index].position[1] == 3552) occupied_hook = &radio.hooks[index];
        assert(occupied_hook && occupied_hook->enemy >= 0);
        Enemy *occupant = &distant.e[occupied_hook->enemy];
        observer.y = occupant->y;
        observer.z = occupant->z - 64;
        enemies_update(&distant, &observer, &level, &observer.grid, 1.0f / 60);
        assert(!occupant->story && occupant->active && enemy_drawn(occupant));
        assert(enemies_hooks_busy(&distant, &level) & (UINT64_C(1) << occupied_hook->volume));
        occupant->alive = 0;
        observer.hook_busy = enemies_hooks_busy(&distant, &level);
        assert(!(observer.hook_busy & (UINT64_C(1) << occupied_hook->volume)));
        observer.hidden = observer.grounded = observer.demo = 0;
        observer.y = observer.previous_y = level.volumes[occupied_hook->volume].box[0];
        observer.z = observer.previous_z = level.volumes[occupied_hook->volume].box[1] - 128;
        observer.vy = observer.hurt_time = 0;
        observer.vz = -100;
        player_update(&observer, &level, NULL, &(PlayerInput){0}, 1.0f / 60);
        assert(observer.hang == HANG_HOOK && observer.hook == occupied_hook->volume);
        for (int kind = 0; kind < 2; kind++) character_free(&crate_models[kind]);
        player_free(&observer);
    }
    free(placed);
    player_init(&player, &level, NULL, 0);
    bs06_init_stage(&aviator, &player.grid, &level, NULL);
    assert(aviator.d6.active && aviator.arena[1] > 66000 && aviator.arena[1] < 68532);
    assert(stage_has_arena_boss(STAGE_RADIO_TOWER));
    assert(arena_boss_health(STAGE_RADIO_TOWER) == 240);
    assert(!strcmp(arena_boss_name(STAGE_RADIO_TOWER), "Aviator"));
    assert(aviator.arena[0] < 4250 && aviator.arena[2] > 4250);
    assert(aviator.arena[2] - aviator.arena[0] > 1500 && aviator.arena[2] - aviator.arena[0] < 4000);
    assert(aviator.arena[3] > aviator.arena[1] + 600);
    bs05_state(&aviator, BS05_INTRO);
    Camera battle_camera = {.pos = {-2100, 3648, 68086}, .yaw = .1f, .pitch = -.1f};
    arena_boss_camera(STAGE_RADIO_TOWER, &aviator, 0, &battle_camera);
    assert(battle_camera.pos[0] == -2100 && battle_camera.pos[1] == 3648 && battle_camera.pos[2] == 68086);
    for (int frame = 0; frame < 240; frame++)
        arena_boss_camera(STAGE_RADIO_TOWER, &aviator, 1.0f / 60, &battle_camera);
    assert(fabsf(battle_camera.pos[1] - bs06_center(&aviator) - 11) < .2f);
    assert(fabsf(battle_camera.pos[0] - aviator.plane_x + 2668) < .2f);
    assert(fabsf(battle_camera.pos[2] - aviator.d6.camera_floor - 335) < .2f);
    assert(battle_camera.yaw == 0 && battle_camera.pitch == 0);
    assert(!memcmp(aviator.d6.camera, battle_camera.pos, sizeof(battle_camera.pos)));
    bs06_create_camera(&aviator);
    Bs06Camera *combat_camera = &aviator.d6.drones[0];
    assert(combat_camera->active && combat_camera->facing == -1);
    assert(combat_camera->y == bs06_center(&aviator) + 936);
    for (int frame = 0; frame < 182; frame++) bs06_cameras_step(&aviator, 1.0f / 60);
    assert(combat_camera->state == 2 && fabsf(combat_camera->z - aviator.arena[1] - 211) < .01f);
    for (int frame = 0; frame < 302 && combat_camera->facing < 0; frame++)
        bs06_cameras_step(&aviator, 1.0f / 60);
    assert(combat_camera->facing == 1 && fabsf(combat_camera->y - bs06_center(&aviator) + 974) < .1f);
    {
        /* Shade's ricochet off a camera drone flies on into Aviator (Spw08Ricochet.GetNextTarget). */
        const float saved_y = aviator.y, saved_z = aviator.z, saved_x = aviator.d6.x;
        const int saved_state = aviator.state;
        aviator.state = BS06_STAY;
        aviator.d6.x = 0;
        aviator.y = combat_camera->y + 500;
        aviator.z = combat_camera->z - 78;
        memset(player.shots, 0, sizeof(player.shots));
        Shot *ricochet = &player.shots[0];
        ricochet->active = ricochet->swept = 1;
        ricochet->kind = SHOT_RICOCHET;
        ricochet->life = 1;
        ricochet->dir = -1;
        ricochet->vel[0] = -2400;
        ricochet->previous_y = combat_camera->y + 80;
        ricochet->pos[1] = combat_camera->y + 30;
        ricochet->previous_z = ricochet->pos[2] = combat_camera->z;
        const float accumulation = combat_camera->accumulation;
        bs06_ricochet_targets(&aviator, &player);
        bs06_cameras_damage(&aviator, &player);
        assert(combat_camera->accumulation > accumulation);
        assert(ricochet->vel[0] > 2300 && fabsf(ricochet->vel[1]) < 100 && ricochet->dir == 1);
        assert(!ricochet->boss_hit && ricochet->retarget == 0);
        bs06_ricochet_targets(&aviator, &player);
        bs06_cameras_damage(&aviator, &player);
        assert(ricochet->vel[0] > 2300);  /* the drone it just hit does not catch it again */
        ricochet->previous_y = aviator.y - 120;
        ricochet->pos[1] = aviator.y - 60;
        const float weaken = aviator.weaken;
        aviator.invincible = 0;
        bs06_combat_damage(&aviator, &player);
        assert(aviator.weaken > weaken);
        /* Aviator's own contact holds until the shot leaves it, then he can be struck again */
        aviator.invincible = 0;
        bs06_combat_damage(&aviator, &player);
        assert(aviator.shot_hits & 1);
        ricochet->pos[1] = aviator.y - 400;
        bs06_combat_damage(&aviator, &player);
        assert(!(aviator.shot_hits & 1));
        /* a wall bounce turns it to Aviator as well */
        ricochet->retarget = 1;
        ricochet->recent_count = 1;
        ricochet->recent[0] = PLAYER_TARGET_WORLD;
        ricochet->pos[1] = aviator.y - 200;  /* nearer to him than to the drone, 500 below him */
        ricochet->vel[0] = -1697;
        ricochet->vel[1] = 1697;
        ricochet->boss_hit = 1;
        bs06_ricochet_targets(&aviator, &player);
        player_ricochet_resolve(&player);
        assert(ricochet->vel[0] > 2300 && fabsf(ricochet->vel[1]) < 100 && !ricochet->boss_hit);
        combat_camera->accumulation = accumulation;
        aviator.state = saved_state;
        aviator.d6.x = saved_x;
        aviator.y = saved_y;
        aviator.z = saved_z;
        aviator.weaken = weaken;
        aviator.shot_hits = combat_camera->shot_hits = 0;
    }
    memset(player.shots, 0, sizeof(player.shots));
    const float drone_accumulation = combat_camera->accumulation, drone_y = combat_camera->y;
    player.shots[0] = (Shot){.active = 1, .kind = SHOT_BIT, .swept = 1, .dir = 1,
        .previous_y = combat_camera->y - 100, .previous_z = combat_camera->z,
        .pos = {player.plane_x, combat_camera->y, combat_camera->z}};
    bs06_cameras_damage(&aviator, &player);
    assert(player.shots[0].active && player.shots[0].stuck == -BS06_TARGET_CAMERA - 2);
    for (int pulse = 1; pulse <= 3; pulse++) {
        combat_camera->y += 20;
        player.shots[0].boss_hit = 0;
        player.shots[0].retarget = 1;
        bs06_cameras_damage(&aviator, &player);
        assert(fabsf(player.shots[0].pos[1] - combat_camera->y) < .01f);
        assert(combat_camera->accumulation == drone_accumulation + pulse * 4);
        bs06_cameras_damage(&aviator, &player);
        assert(combat_camera->accumulation == drone_accumulation + pulse * 4);
    }
    combat_camera->y = drone_y;
    combat_camera->accumulation = 120;
    memset(player.shots, 0, sizeof(player.shots));
    bs06_cameras_damage(&aviator, &player);
    assert(combat_camera->state == 3);
    const float camera_leave_z = combat_camera->z;
    bs06_cameras_step(&aviator, 1.5f);
    assert(!combat_camera->active && fabsf(combat_camera->z - camera_leave_z - 2000) < .01f);
    float camera_goal[3];
    aviator.d6.camera_target[1] = bs06_center(&aviator) + 2000;
    aviator.d6.camera_target[2] = aviator.arena[1];
    bs05_state(&aviator, BS06_SWEEP_STAY);
    bs06_camera_goal(&aviator, camera_goal);
    assert(camera_goal[0] == aviator.plane_x - 2100 && camera_goal[1] == bs06_center(&aviator) + 326);
    assert(camera_goal[2] == aviator.d6.camera_floor + 463);
    aviator.d6.camera_target[1] = bs06_center(&aviator) - 2000;
    aviator.d6.camera_target[2] = aviator.arena[1] + 1000;
    bs05_state(&aviator, BS06_KAMIKAZE_HERALD);
    bs06_camera_goal(&aviator, camera_goal);
    assert(camera_goal[0] == aviator.plane_x - 1550 && camera_goal[1] == bs06_center(&aviator) - 364);
    assert(camera_goal[2] == (aviator.d6.camera_target[2] + aviator.z) * .5f + 300);
    float camera_before[3];
    memcpy(camera_before, battle_camera.pos, sizeof(camera_before));
    arena_boss_camera(STAGE_RADIO_TOWER, &aviator, 10, &battle_camera);
    assert(battle_camera.pos[0] - camera_before[0] == 63);
    assert(fabsf(battle_camera.pos[1] - camera_before[1]) <= 99);
    assert(fabsf(battle_camera.pos[2] - camera_before[2]) <= 99);
    bs06_hunt_appear(&aviator);
    assert(aviator.state == BS06_HUNT_APPEAR && aviator.z > aviator.arena[1] + 2500);
    int hunt_finished = 0;
    for (int frame = 0; frame < 1200 && !hunt_finished; frame++)
        hunt_finished = bs06_hunt_update(&aviator, 1.0f / 60);
    assert(hunt_finished && aviator.state == BS06_STAY && aviator.d6.hunt_dives >= 2);
    assert(aviator.d6.hunt_remaining == 0 && fabsf(aviator.d6.x - 1000) < 0.01f);
    bs06_spawn_bomb(&aviator, aviator.y + 1000);
    assert(aviator.d6.bombs[0].active && aviator.d6.bombs[0].timer == 1);
    const float bomb_height = aviator.d6.bombs[0].z;
    for (int frame = 0; frame < 54; frame++) bs06_bombs_update(&aviator, &player, 1.0f / 60);
    assert(aviator.d6.bombs[0].active && aviator.d6.bombs[0].z < bomb_height - 200);
    for (int frame = 0; frame < 8; frame++) bs06_bombs_update(&aviator, &player, 1.0f / 60);
    assert(!aviator.d6.bombs[0].active && aviator.d6.explosion_count == 1);
    {
        /* A bomb dropped over a grounded Beck bursts on touching him (Touch: Bomb), HurtRadius 3. */
        const Player saved = player;
        player.y = aviator.y;
        player.z = aviator.arena[1];
        player.health = PLAYER_MAX_HEALTH;
        player.invincible = 0;
        bs06_spawn_bomb(&aviator, player.y);
        for (int frame = 0; frame < 62 && aviator.d6.bombs[0].active; frame++)
            bs06_bombs_update(&aviator, &player, 1.0f / 60);
        assert(!aviator.d6.bombs[0].active && aviator.d6.explosions[1][2] > aviator.arena[1] + 100 &&
               aviator.d6.explosions[1][2] < aviator.arena[1] + 200);
        assert(player.health == PLAYER_MAX_HEALTH - 3);
        player = saved;
        aviator.d6.explosion_count = 1;
    }
    Enemies *attack_enemies = calloc(1, sizeof(*attack_enemies));
    assert(attack_enemies);
    for (int action = BS06_BOMB_DROP; action <= BS06_FALLING_LEAF; action++) {
        bs06_begin_action(&aviator, action);
        for (int frame = 0; frame < 600 && aviator.state != BS06_STAY; frame++)
            bs06_normal_update(&aviator, attack_enemies, BS06_HEALTH, 1.0f / 60);
        assert(aviator.state == BS06_STAY && aviator.d6.passes == (action == BS06_BOMB_DROP ? 2 : 3));
    }
    int leaf_bullets = 0;
    for (int index = 0; index < ENEMY_MAX_BULLETS; index++) {
        const EnemyBullet *bullet = &attack_enemies->bullets[index];
        if (!bullet->active) continue;
        leaf_bullets++;
        assert(fabsf(bullet->vy) == 2000 && bullet->vz == 0);
    }
    assert(leaf_bullets > 0);
    bs06_init_stage(&aviator, &player.grid, &level, NULL);
    bs05_state(&aviator, BS06_HUNT_STAY);
    aviator.y = player.y + 1000;
    aviator.z = player.z;
    int aviator_health = BS06_HEALTH;
    player.shots[0] = (Shot){.active = 1, .kind = SHOT_BLAST, .pulse = 1,
        .pos = {0, aviator.y, aviator.z + 78}, .extent = {300, 300}};
    bs06_combat_damage(&aviator, &player);
    assert(aviator.weaken == 2);
    aviator.invincible = 0;
    player_update(&player, &level, NULL, NULL, .16f);
    bs06_combat_damage(&aviator, &player);
    assert(aviator.weaken == 4);
    aviator.weaken = 0;
    for (int hit = 0; hit < 12; hit++) {
        player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
                                .previous_y = aviator.y - 200, .previous_z = aviator.z + 78,
                                .pos = {0, aviator.y + 200, aviator.z + 78}};
        bs06_combat(&aviator, &player, &aviator_health, .11f);
    }
    assert(aviator.d6.weak && aviator.weaken == 48 && aviator_health == 240);
    assert(aviator.state == BS06_HUNT_STAY);
    bs06_combat(&aviator, &player, &aviator_health, 3.01f);
    assert(aviator.d6.weak && aviator.weaken == 36);
    player.y = aviator.y;
    player.dashing = 1;
    aviator.d6.advanced_ready = 1;
    bs05_state(&aviator, BS06_BOMB_MOVE);
    assert(bs06_combat(&aviator, &player, &aviator_health, 0));
    assert(aviator_health == 204 && aviator.state == BS06_ABSORB && !aviator.d6.weak);
    assert(!aviator.d6.advanced_ready && aviator.d6.advanced && aviator.absorb_level >= 0);
    assert(arena_boss_take_fine_play(&aviator) == 1 && !arena_boss_take_fine_play(&aviator));
    bs05_state(&aviator, BS06_BOMB_MOVE);
    bs06_notify_resorption(&aviator);
    assert(!arena_boss_take_fine_play(&aviator));
    bs05_state(&aviator, BS06_LEAF_MOVE);
    aviator.d6.passes = 1;
    bs06_notify_resorption(&aviator);
    assert(!arena_boss_take_fine_play(&aviator));
    aviator.d6.passes = 2;
    bs06_create_camera(&aviator);
    bs06_notify_resorption(&aviator);
    assert(arena_boss_take_fine_play(&aviator) == 1);
    for (int index = 0; index < 4; index++) assert(!aviator.d6.drones[index].active);
    bs05_state(&aviator, BS06_LEAF_STANDBY);
    bs06_create_camera(&aviator);
    bs06_notify_resorption(&aviator);
    assert(!arena_boss_take_fine_play(&aviator));
    for (int index = 0; index < 4; index++) assert(!aviator.d6.drones[index].active);
    bs05_state(&aviator, BS06_HUNT_STAY);
    aviator.d6.weak = 1;
    aviator.weaken = 48;
    aviator_health = 48;
    bs06_create_camera(&aviator);
    assert(bs06_combat(&aviator, &player, &aviator_health, 0));
    assert(!aviator_health && aviator.state == BS05_DYING);
    for (int index = 0; index < 4; index++) assert(!aviator.d6.drones[index].active);
    player.dashing = 0;
    bs06_init_stage(&aviator, &player.grid, &level, NULL);
    bs06_begin_action(&aviator, BS06_SWEEP);
    int tackle_seen = 0, rise_seen = 0;
    for (int frame = 0; frame < 900 && aviator.state != BS06_STAY; frame++) {
        bs06_advanced_update(&aviator, &player, attack_enemies, 1.0f / 60);
        tackle_seen |= aviator.state == BS06_KAMIKAZE_TACKLE;
        rise_seen |= aviator.state == BS06_KAMIKAZE_RISE;
    }
    assert(aviator.state == BS06_STAY && tackle_seen && rise_seen);
    int sweep_bullets = 0;
    for (int index = 0; index < ENEMY_MAX_BULLETS; index++) {
        const EnemyBullet *bullet = &attack_enemies->bullets[index];
        if (bullet->depth_leg) {
            sweep_bullets++;
            assert(bullet->vx < -3900 && bullet->radius == 3);
            assert(bullet->depth_leg == 2 && bullet->depth_fire_pending);
        }
    }
    assert(sweep_bullets > 0);
    bs06_init_stage(&aviator, &player.grid, &level, NULL);
    bs05_state(&aviator, BS06_KAMIKAZE_RISE);
    aviator.y = player.y;
    aviator.z = player.z;
    aviator.d6.x = -500;
    aviator.d6.previous[0] = 500;
    aviator.d6.previous[1] = aviator.y;
    aviator.d6.previous[2] = aviator.z;
    player.health = 20;
    player.invincible = 0;
    bs06_combat(&aviator, &player, &aviator_health, 0);
    assert(player.health == 16);
    player.health = 20;
    player.invincible = 0;
    aviator.y += 1000;
    aviator.d6.previous[1] = aviator.y;
    bs06_combat(&aviator, &player, &aviator_health, 0);
    assert(player.health == 20);
    TutorialBoss ending = {0};
    arena_boss_finish(STAGE_RADIO_TOWER, &ending, &aviator, NULL, &player, NULL, 1, NULL, NULL);
    assert(ending.defeat_scene && ending.get_weapon == PLAYER_WEAPON_AVIATOR);
    ending = (TutorialBoss){0};
    arena_boss_finish(STAGE_RADIO_TOWER, &ending, &aviator, NULL, &player, NULL, 0, NULL, NULL);
    assert(ending.defeat_scene && !ending.get_weapon);
    free(attack_enemies);
    RadioHook *shuttle = &radio.hooks[3];
    assert(!strcmp(shuttle->identity, "Map09_RT_Persistent00:4088"));
    assert(shuttle->curve.length == 2 && shuttle->forward_hold == 0.5f && shuttle->reverse_hold == 0.5f);
    assert(fabsf(oil_key_curve(&shuttle->curve, 2, 2) - 512) < 0.01f);
    player.hang = HANG_HOOK;
    player.hook = shuttle->volume;
    player.y = shuttle->position[1];
    player.z = shuttle->position[2] - 150;
    const PlayerInput idle = {0};
    radio_tower_update(&radio, &level, &player, NULL, 1);
    player_update(&player, &level, NULL, &idle, 0);
    assert(player.hang == HANG_HOOK && fabsf(level.volumes[shuttle->volume].box[1] - shuttle->position[2] - 256) < 0.01f);
    const float carried_z = player.z;
    radio_tower_update(&radio, &level, &player, NULL, 1);
    player_update(&player, &level, NULL, &idle, 0);
    assert(fabsf(player.z - carried_z - 256) < 0.01f);
    radio_tower_update(&radio, &level, &player, NULL, 0.5f);
    assert(shuttle->curve.time == 2);
    radio_tower_update(&radio, &level, &player, NULL, 1);
    assert(fabsf(shuttle->curve.time - 1) < 0.01f && shuttle->curve.reverse);
    radio_tower_reset(&radio, &level);
    RadioHook *ride = &radio.hooks[0];
    assert(ride->mode == 2);
    player.hook = ride->volume;
    radio_tower_update(&radio, &level, &player, NULL, 1);
    assert(ride->curve.time == 1 && !ride->curve.reverse);
    player.hang = HANG_NONE;
    radio_tower_update(&radio, &level, &player, NULL, 0.5f);
    assert(ride->curve.time == 0.5f && ride->curve.reverse);
    player.events[0] = (PlayerEvent){.type = PEV_RESPAWN};
    player.event_count = 1;
    radio_tower_update(&radio, &level, &player, NULL, 0);
    assert(ride->curve.time == 0 && shuttle->curve.time == 0);
    player.event_count = 0;
    static Enemies hook_enemies;
    hook_enemies.count = 1;
    hook_enemies.e[0] = (Enemy){.type = ENEMY_ZK25, .variant = 1, .alive = 1,
        .spawn_y = ride->position[1], .spawn_z = ride->position[2] - 185};
    radio_tower_update(&radio, &level, &player, &hook_enemies, 1);
    assert(ride->curve.time == 0 && ride->enemy == 0 && hook_enemies.e[0].settled);
    assert(fabsf(hook_enemies.e[0].z - level.volumes[ride->volume].box[1] + 145) < 0.01f);
    assert(enemies_hooks_busy(&hook_enemies, &level) & (1ull << ride->volume));
    hook_enemies.e[0].alive = 0;
    radio_tower_update(&radio, &level, &player, &hook_enemies, 0.5f);
    assert(ride->curve.time == 0 && ride->curve.reverse);
    radio_tower_reset(&radio, &level);
    for (int index = 0; index < pickups; index++) {
        const Item *item = &items.it[index];
        assert(item->heal == 8 && item->radius > 0 && item->height > 0);
        assert(fabsf(item->pos[1] - positions[index][0]) < 0.01f);
        assert(fabsf(item->pos[2] - positions[index][1]) < 0.01f);
        player.y = item->pos[1];
        player.z = item->pos[2] - 64;
        player.health = 6;
        items_update(&items, &player, 0);
        assert(items.it[index].taken && player.health == 14);
        assert(items.event_count == 1 && items.events[0].item == index);
        items_update(&items, &player, 0);
        assert(items.event_count == 0 && player.health == 14);
    }
    player.y = -10000;
    player.events[0] = (PlayerEvent){.type=PEV_RESPAWN};
    player.event_count = 1;
    items_update(&items, &player, 0);
    for (int index = 0; index < items.count; index++) assert(!items.it[index].taken);
    player_free(&player);
    level_free(&level);
    character_free(&model);
}

/* EX Mode solo challenges 1-23 (stages/ch01..ch23): the exported rules, the Zk43 maps' foothold, the wave graphs,
   the laser nets, then the clock / clear / fail rules, the player rules and the records file. */
static void challenges(const char *stages) {
    char path[1024], error[256];
    static Challenge c[23];
    for (int k = 0; k < 23; k++) {
        snprintf(path, sizeof(path), "%s/ch%02d/challenge.bin", stages, k + 1);
        assert(challenge_rules_load(&c[k].rules, path) == 0);
        assert(c[k].rules.lives == 1);
        if (k < 6) {
            assert(c[k].rules.starting_health == 20 && c[k].rules.forms == 0);
            assert(c[k].rules.fail == CHALLENGE_FAIL_TIME && c[k].rules.result_type == 1);
        } else {
            /* ChallengeSingleCD007..022: one form each, Pyrogen..Countershade twice over; 23 everything */
            const unsigned form = k < 14 ? 1u << (k - 5) : k < 22 ? 1u << (k - 13) : 0u;
            assert(k == 22 || c[k].rules.forms == form);
        }
        /* the info box's tables (23 may use every form) */
        assert(ex_detail_result(k + 1) == c[k].rules.result_type);
        assert(k == 22 ? ex_detail_forms(23) == 0x1fe : ex_detail_forms(k + 1) == c[k].rules.forms);
    }
    /* the cubes' circuit lines: every glow layer is followed by the mask its pulses run along */
    for (int k = 0; k < 23; k++) {
        Level map;
        snprintf(path, sizeof(path), "%s/ch%02d/level.bin", stages, k + 1);
        assert(level_load(&map, path, error, sizeof(error)) == 0);
        int boxes = 0;
        for (uint32_t i = 0; i < map.batch_count; i++) {
            const LevelBatch *b = &map.batches[i];
            if (!batch_challenge_box(b->flags)) continue;
            boxes++;
            assert(b->diffuse >= 0 && (uint32_t)b->diffuse + 1 < map.texture_count && b->tint[0] == 1);
            const LevelTexture *glow = &map.textures[b->diffuse], *mask = glow + 1;
            assert(mask->format == TEX_DXT5 && mask->width == glow->width && mask->height == glow->height);
        }
        assert(boxes > 0 || k == 14);  /* 15 has only lit platforms */
        level_free(&map);
    }
    float pans[4];
    challenge_box_params(0.5f, pans);
    assert(fabsf(pans[0] - .75f) < 1e-5f && fabsf(pans[1] - .9f) < 1e-5f);
    /* the target maps: 20 Zk43 in 90 s, always powered up */
    for (int k = 6; k < 14; k++)
        assert(c[k].rules.clear == CHALLENGE_CLEAR_KILL_ALL && c[k].rules.total_enemies == 20 &&
               c[k].rules.limit_time == 90 && (c[k].rules.flags & CHALLENGE_POWERED_UP) &&
               !(c[k].rules.flags & CHALLENGE_HEALTH_STOCK));
    assert(c[14].rules.clear == CHALLENGE_CLEAR_TIME && c[14].rules.limit_time == 60 &&
           !(c[14].rules.flags & (CHALLENGE_CAN_WALK | CHALLENGE_CAN_DASH | CHALLENGE_CAN_JUMP)) &&
           (c[14].rules.flags & (CHALLENGE_CAN_ROTATE | CHALLENGE_POWERED_UP)) == (CHALLENGE_CAN_ROTATE | CHALLENGE_POWERED_UP));
    assert(c[15].rules.clear == CHALLENGE_CLEAR_GOAL && c[15].rules.starting_health == 1 && c[15].rules.limit_time == 100);
    assert(c[16].rules.clear == CHALLENGE_CLEAR_TIME && c[16].rules.starting_health == 1);
    assert(c[17].rules.clear == CHALLENGE_CLEAR_GOAL && c[17].rules.limit_time == 999);
    assert(c[18].rules.clear == CHALLENGE_CLEAR_KILL_ALL && c[18].rules.total_enemies == 13 &&
           c[18].rules.fail == CHALLENGE_FAIL_BULLETS && c[18].rules.max_bullets == 6 &&
           (c[18].rules.flags & CHALLENGE_FORCED_LADDER) && !(c[18].rules.flags & CHALLENGE_CAN_JUMP));
    assert(c[19].rules.clear == CHALLENGE_CLEAR_GOAL && c[19].rules.limit_time == 999);
    assert(c[20].rules.clear == CHALLENGE_CLEAR_TIME && c[20].rules.starting_health == 10);
    assert(c[21].rules.clear == CHALLENGE_CLEAR_KILL_ALL && c[21].rules.total_enemies == 35 &&
           c[21].rules.limit_time == 120 && (c[21].rules.flags & CHALLENGE_RANGE_EXTEND));
    assert(c[22].rules.clear == CHALLENGE_CLEAR_GOAL && c[22].rules.limit_time == 240 && c[22].rules.forms == 0);
    /* CH_SINGLE_01..06's MN9MapInfo_Challenge: 1-3 and 6 reach the goal, 4 defeats 20 in 90 s, 5 a 10 combo in 150 s */
    assert(c[0].rules.clear == CHALLENGE_CLEAR_GOAL && c[0].rules.limit_time == 60 && c[0].rules.has_goal);
    assert(!(c[0].rules.flags & (CHALLENGE_CAN_SHOOT | CHALLENGE_CAN_DASH)) && (c[0].rules.flags & CHALLENGE_CAN_JUMP));
    assert(!(c[2].rules.flags & CHALLENGE_CAN_SHOOT) && (c[2].rules.flags & CHALLENGE_CAN_DASH));
    assert(c[3].rules.clear == CHALLENGE_CLEAR_KILL_ALL && c[3].rules.total_enemies == 20 &&
           c[3].rules.limit_time == 90 && !(c[3].rules.flags & CHALLENGE_HEALTH_STOCK));
    assert(c[4].rules.clear == CHALLENGE_CLEAR_COMBO && c[4].rules.limit_time == 150);
    assert(c[5].rules.clear == CHALLENGE_CLEAR_GOAL && c[5].rules.limit_time == 90);

    /* 4: twenty Zk43 (the co-op type: five health) and the Gm15Move foothold */
    Level level;
    snprintf(path, sizeof(path), "%s/ch04/level.bin", stages);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    int placed = 0;
    snprintf(path, sizeof(path), "%s/ch04/enemies.bin", stages);
    EnemyPlacement *zk43 = stage_enemies_load(path, &placed);
    assert(zk43 && placed == 20);
    for (int i = 0; i < placed; i++) assert(enemy_type_named(zk43[i].type) == ENEMY_ZK43);
    static Character zk43_model;
    snprintf(path, sizeof(path), "%s/ch04/zk43.bin", stages);
    assert(character_load(&zk43_model, path, error, sizeof(error)) == 0);
    assert(character_clip(&zk43_model, "Zk43_Stay") >= 0 && character_clip(&zk43_model, "Zk43_PropellerRot") >= 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK43] = &zk43_model};
    static Enemies enemies;
    enemies_init_stage(&enemies, &level, models, zk43, placed);
    assert(enemies.count == 20 && enemies.e[0].health == 5);
    OilPlatform foothold;
    snprintf(path, sizeof(path), "%s/ch04/footholds.bin", stages);
    assert(oil_platform_load(&foothold, &level, path) && foothold.foothold_count == 1);
    assert(stage_has_footholds(STAGE_CHALLENGE + 3) && !stage_has_footholds(STAGE_CHALLENGE));
    assert(stage_has_footholds(STAGE_CHALLENGE + 13) && stage_has_footholds(STAGE_CHALLENGE + 19) &&
           !stage_has_footholds(STAGE_CHALLENGE + 14) && !stage_is_challenge(STAGE_CHALLENGE + 23));
    for (int k = 7; k <= 20; k++) {
        if (k > 14 && k < 20) continue;
        Level other;
        OilPlatform lift;
        snprintf(path, sizeof(path), "%s/ch%02d/level.bin", stages, k);
        assert(level_load(&other, path, error, sizeof(error)) == 0);
        snprintf(path, sizeof(path), "%s/ch%02d/footholds.bin", stages, k);
        assert(oil_platform_load(&lift, &other, path) && lift.foothold_count == 1);
        int count = 0;
        snprintf(path, sizeof(path), "%s/ch%02d/enemies.bin", stages, k);
        EnemyPlacement *placements = stage_enemies_load(path, &count);
        assert(k == 20 ? count > 0 : count == 20);
        if (k < 20)
            for (int i = 0; i < count; i++) assert(enemy_type_named(placements[i].type) == ENEMY_ZK43);
        free(placements);
        level_free(&other);
    }
    /* 23: no lifts, its 15 MN9Gm14Pawn oil puddles and two belts (MN9MoveFloorVolume, -300 along y) */
    {
        Level oil_map;
        OilPlatform puddles;
        snprintf(path, sizeof(path), "%s/ch23/level.bin", stages);
        assert(level_load(&oil_map, path, error, sizeof(error)) == 0);
        snprintf(path, sizeof(path), "%s/ch23/footholds.bin", stages);
        assert(oil_platform_load(&puddles, &oil_map, path) && puddles.foothold_count == 0 &&
               puddles.puddle_count == 15);
        assert(stage_has_footholds(STAGE_CHALLENGE + 22));
        snprintf(path, sizeof(path), "%s/ch23/floors.bin", stages);
        assert(stage_floors_load(&oil_map, path) == 0 && oil_map.move_floor_count == 2);
        level_free(&oil_map);
    }
    /* archetype Health below the class's: 19's one-hit Zk01 / Zk03 / Zk16 / Zk31 and Zk28 at 8 */
    {
        int count = 0;
        snprintf(path, sizeof(path), "%s/ch19/enemies.bin", stages);
        EnemyPlacement *placements = stage_enemies_load(path, &count);
        assert(placements && count == 7);
        for (int i = 0; i < count; i++)
            assert(placements[i].health == (enemy_type_named(placements[i].type) == ENEMY_ZK28 ? 8 : 1));
        static Enemies weak;
        const Character *any[ENEMY_TYPES];
        for (int t = 0; t < ENEMY_TYPES; t++) any[t] = &zk43_model;
        enemies_init_stage(&weak, &level, any, placements, count);
        assert(weak.count == 7);
        for (int i = 0; i < weak.count; i++)
            assert(weak.e[i].death_health > 0 && weak.e[i].health - weak.e[i].death_health == placements[i].health);
        free(placements);
    }

    /* the kill count: Beck controllable, two Zk43 down */
    Player player;
    player_init(&player, &level, NULL, 0);
    challenge_begin(&c[3], 4);
    challenge_update(&c[3], &player, &enemies, 0, 0, 1.0f);
    assert(c[3].state == CHALLENGE_READY && c[3].time == 0);
    challenge_update(&c[3], &player, &enemies, 0, 1, 0.5f);
    enemies.e[3].alive = enemies.e[7].alive = 0;
    challenge_update(&c[3], &player, &enemies, 0, 1, 0.5f);
    assert(c[3].state == CHALLENGE_PLAY && c[3].kills == 2 && fabsf(c[3].time - 1.0f) < 1e-5f);
    for (int i = 0; i < 20; i++) enemies.e[i].alive = 0;
    challenge_update(&c[3], &player, &enemies, 0, 1, 0.5f);
    assert(c[3].state == CHALLENGE_CLEARED && c[3].kills == 20);
    assert(challenge_result_update(&c[3], 0, 1, 0) == CHALLENGE_EV_NONE);  /* the clear shows a moment first */
    free(zk43);
    level_free(&level);

    /* 5: GenerateEnemySet_0..3 looping after the trigger and its 3 s delay, each a spawn chain ending in GenerateEnd */
    snprintf(path, sizeof(path), "%s/ch05/waves.bin", stages);
    assert(challenge_waves_load(&c[4].waves, path) == 0);
    assert(c[4].waves.set_count == 4 && c[4].waves.delay == 3.0f);
    static const int sizes[4] = {2, 2, 2, 4};
    static const int kinds[4] = {ENEMY_ZK08, ENEMY_ZK28, ENEMY_ZK06, ENEMY_ZK16};
    for (int k = 0; k < 4; k++) {
        const ChallengeSet *set = &c[4].waves.sets[k];
        int spawns = 0, ends = 0;
        for (int n = set->node; n < set->node + set->node_count; n++) {
            const ChallengeNode *node = &c[4].waves.nodes[n];
            ends += node->kind == CHALLENGE_NODE_GENERATE_END;
            for (int i = node->spawn; i < node->spawn + node->spawn_count; i++, spawns++)
                assert(enemy_type_named(c[4].waves.spawns[i].type) == kinds[k]);
        }
        assert(spawns == sizes[k] && ends == 1 && set->threshold == 0 && set->next == (k + 1) % 4);
    }
    assert(challenge_waves_types(&c[4].waves) ==
           (1ull << ENEMY_ZK08 | 1ull << ENEMY_ZK28 | 1ull << ENEMY_ZK06 | 1ull << ENEMY_ZK16));

    /* the other wave maps: 15 loops one set of 43 linked Zk07 (Sequence_24 is unlinked) after 0.5 s, 17 chains seven
       sets that also end 7-10 s after their last spawn (TimeEndFlag), 21 one set of Delays, 22 fifteen sets of the 35
       enemies to defeat */
    static const int wave_maps[4] = {15, 17, 21, 22}, wave_sets[4] = {1, 7, 1, 15}, wave_spawns[4] = {43, 0, 6, 35};
    for (int k = 0; k < 4; k++) {
        ChallengeWaves *w = &c[wave_maps[k] - 1].waves;
        snprintf(path, sizeof(path), "%s/ch%02d/waves.bin", stages, wave_maps[k]);
        assert(challenge_waves_load(w, path) == 0 && w->set_count == wave_sets[k]);
        assert(!wave_spawns[k] || w->spawn_count == wave_spawns[k]);
    }
    assert(c[14].waves.sets[0].next == 0 && c[14].waves.sets[0].gap == 0.5f);
    assert(c[20].waves.sets[0].next == -1 && c[21].waves.sets[14].next == -1);
    int time_ends = 0;
    for (int n = 0; n < c[16].waves.node_count; n++) time_ends += c[16].waves.nodes[n].kind == CHALLENGE_NODE_TIME_END;
    assert(time_ends == 7);
    for (int i = 0; i < c[14].waves.spawn_count; i++)
        assert(enemy_type_named(c[14].waves.spawns[i].type) == ENEMY_ZK07 &&
               (c[14].waves.spawns[i].flags >> 8 & ZK07_NO_SHOOT) && c[14].waves.spawns[i].param[0] > 0 &&
               c[14].waves.spawns[i].health == 2);
    for (int i = 0; i < c[21].waves.spawn_count; i++)
        if (enemy_type_named(c[21].waves.spawns[i].type) == ENEMY_ZK03) assert(c[21].waves.spawns[i].health == 1);

    /* 21's schedule: the trigger, its 4 s Delay, a Zk22, then the next one after Delay_4's 6 s */
    {
        ChallengeWaves *w = &c[20].waves;
        static Level box;
        memset(&box, 0, sizeof(box));
        const Character *any[ENEMY_TYPES];
        for (int t = 0; t < ENEMY_TYPES; t++) any[t] = &zk43_model;
        static Enemies spawned;
        enemies_init_stage(&spawned, &box, any, NULL, 0);
        Player at = {0};
        at.y = (w->trigger[0] + w->trigger[2]) * 0.5f;
        at.z = w->trigger[1];
        challenge_waves_reset(w);
        challenge_waves_update(w, &spawned, &at, 0.1f);
        assert(w->step == CHALLENGE_WAVES_DELAY);
        at.y = -100000;
        for (int f = 0; f < 39; f++) challenge_waves_update(w, &spawned, &at, 0.1f);
        assert(spawned.count == 0);
        challenge_waves_update(w, &spawned, &at, 0.11f);
        assert(w->step == CHALLENGE_WAVES_SET && spawned.count == 1 && spawned.e[0].type == ENEMY_ZK22);
        for (int f = 0; f < 59; f++) challenge_waves_update(w, &spawned, &at, 0.1f);
        assert(spawned.count == 1);
        challenge_waves_update(w, &spawned, &at, 0.11f);
        assert(spawned.count == 2);
    }

    /* 6: four MN9Gm37Manager nets, two switching every 3.2 s, .5 s dark in between, two always lit */
    snprintf(path, sizeof(path), "%s/ch06/nets.bin", stages);
    assert(challenge_nets_load(&c[5].nets, path) == 0 && c[5].nets.count == 4);
    int switching = 0;
    for (int k = 0; k < 4; k++) switching += challenge_net_switches(&c[5].nets.nets[k]);
    assert(switching == 2);
    ChallengeNet *net = &c[5].nets.nets[0];
    assert(challenge_net_switches(net) && fabsf(net->switch_time[0] - 3.2f) < 1e-5f && net->omen[0] == 1.2f);
    float lines[CHALLENGE_NETS * CHALLENGE_NET_PARTS][2][3];
    int line_kinds[CHALLENGE_NETS * CHALLENGE_NET_PARTS];
    assert(challenge_net_lines(&c[5].nets, lines, line_kinds, CHALLENGE_NETS * CHALLENGE_NET_PARTS, 0) > 40);
    Player far = {0};
    far.y = -100000;
    challenge_nets_update(&c[5].nets, &far, 0.25f);
    assert(net->group == 0 && net->t == 0.25f);
    challenge_nets_update(&c[5].nets, &far, 3.0f);
    assert(net->group == 0 && challenge_net_dark(net));
    challenge_nets_update(&c[5].nets, &far, 0.5f);
    assert(net->group == 1 && !challenge_net_dark(net) && fabsf(net->t - 0.05f) < 1e-4f);

    /* the goal and the clock (challenge 1) */
    Player beck = {0};
    challenge_begin(&c[0], 1);
    challenge_update(&c[0], &beck, &enemies, 0, 1, 59.0f);
    assert(c[0].state == CHALLENGE_PLAY);
    challenge_update(&c[0], &beck, &enemies, 0, 1, 2.0f);
    assert(c[0].state == CHALLENGE_FAILED && c[0].lost == CHALLENGE_LOST_TIME && c[0].time == 60.0f);
    assert(challenge_result_update(&c[0], 0, 1, 0) == CHALLENGE_EV_NONE);  /* FAILED shows before the choice */
    c[0].state_time = 1.0f;
    assert(challenge_result_update(&c[0], 0, 1, 0) == CHALLENGE_EV_RETRY);
    assert(challenge_result_update(&c[0], 1, 1, 0) == CHALLENGE_EV_QUIT);
    challenge_begin(&c[0], 1);
    beck.y = (c[0].rules.goal[0] + c[0].rules.goal[2]) * 0.5f;
    beck.z = c[0].rules.goal[1] + 10.0f;
    challenge_update(&c[0], &beck, &enemies, 0, 1, 12.5f);
    assert(c[0].state == CHALLENGE_CLEARED && c[0].time == 12.5f);
    PlayerInput in = {.move = 1, .jump_pressed = 1, .shoot_pressed = 1, .dash_pressed = 1, .form_apply = 1};
    challenge_begin(&c[0], 1);
    const PlayerInput rules_in = challenge_filter_input(&c[0], in);
    assert(rules_in.move == 1 && rules_in.jump_pressed && !rules_in.shoot_pressed && !rules_in.dash_pressed &&
           !rules_in.form_apply);
    c[0].state = CHALLENGE_CLEARED;
    assert(challenge_filter_input(&c[0], in).move == 0);
    beck.dead_time = 1.0f;
    challenge_begin(&c[0], 1);
    challenge_update(&c[0], &beck, &enemies, 0, 1, 0.1f);
    assert(c[0].state == CHALLENGE_FAILED && c[0].lost == CHALLENGE_LOST_LIFE);
    challenge_hold_player(&c[0], &beck);
    assert(beck.dead_time == 2.0f);

    /* 19's rules: six bullets, then 2 s after the last shell the challenge fails */
    Player gunner = {0};
    challenge_begin(&c[18], 19);
    gunner.bullets_limited = 1;
    gunner.bullets = 0;
    gunner.shots[0].active = 1;
    challenge_update(&c[18], &gunner, &enemies, 0, 1, 1.0f);
    challenge_update(&c[18], &gunner, &enemies, 0, 1, 1.5f);
    assert(c[18].state == CHALLENGE_PLAY && c[18].bullets_wait == 0);
    gunner.shots[0].active = 0;
    challenge_update(&c[18], &gunner, &enemies, 0, 1, 1.5f);
    assert(c[18].state == CHALLENGE_PLAY);
    challenge_update(&c[18], &gunner, &enemies, 0, 1, 0.6f);
    assert(c[18].state == CHALLENGE_FAILED && c[18].lost == CHALLENGE_LOST_BULLETS);

    /* the player rules: a target map starts as its form, powered once running, without the buster; 15 turns only */
    {
        Level lvl;
        snprintf(path, sizeof(path), "%s/ch07/level.bin", stages);
        assert(level_load(&lvl, path, error, sizeof(error)) == 0);
        Player p;
        player_init(&p, &lvl, NULL, 0);
        challenge_begin(&c[6], 7);
        challenge_setup_player(&c[6], &p);
        assert(p.weapon == challenge_start_weapon(&c[6].rules) && p.weapon != PLAYER_WEAPON_BUSTER);
        assert(p.buster_locked && p.xel_time[ACXEL_POWER] == 0 && !p.bullets_limited);
        assert(!player_select_weapon(&p, PLAYER_WEAPON_BUSTER));
        c[6].state = CHALLENGE_PLAY;
        challenge_apply_rules(&c[6], &p);
        assert(p.xel_time[ACXEL_POWER] == ACXEL_DURATION);
        challenge_begin(&c[14], 15);
        PlayerInput turn = {.move = -1, .jump_pressed = 1};
        const PlayerInput ruled = challenge_filter_input(&c[14], turn);
        assert(ruled.move == -1 && !ruled.jump_pressed);
        challenge_setup_player(&c[14], &p);
        assert(p.walk_lock && !p.forced_ladder);
        challenge_begin(&c[18], 19);
        challenge_setup_player(&c[18], &p);
        assert(p.bullets_limited && p.bullets == 6 && p.forced_ladder);
        player_free(&p);
        level_free(&lvl);
    }

    /* challenges.dat: clears and best times (the save directory is a path prefix) */
    const char *slash = "/tmp/mn9-stage-package-";
    ChallengeRecords records = {0}, loaded;
    assert(challenge_records_clear(&records, 1, 30.0f) && !challenge_records_clear(&records, 1, 31.0f));
    assert(challenge_records_clear(&records, 1, 25.5f) && challenge_records_clear(&records, 36, 70.0f));
    assert(!challenge_records_clear(&records, 37, 1.0f));
    assert(challenge_records_save(&records, slash) == 0);
    challenge_records_load(&loaded, slash);
    assert(loaded.cleared == (1ull | 1ull << 35) && loaded.best_time[0] == 25.5f && loaded.best_time[35] == 70.0f);
    assert(!loaded.opened && !loaded.boss_rush_open);
    records.opened = 0x3f | 1ull << 34;
    records.boss_rush_open = 1;
    records.boss_rush_best = 900;
    assert(challenge_records_save(&records, slash) == 0);
    challenge_records_load(&loaded, slash);
    assert(loaded.opened == records.opened && loaded.boss_rush_open == 1 && loaded.boss_rush_best == 900);
    /* A version 3 file (before the shared unlocks) keeps its records and has nothing opened. */
    {
        snprintf(path, sizeof(path), "%schallenges.dat", slash);
        FILE *old = fopen(path, "r+b");
        const uint32_t version = 3;
        assert(old && fseek(old, 4, SEEK_SET) == 0 && fwrite(&version, 4, 1, old) == 1 && fclose(old) == 0);
        assert(truncate(path, CHALLENGE_RECORDS_V3_SIZE) == 0);
        challenge_records_load(&loaded, slash);
        assert(loaded.cleared == records.cleared && loaded.boss_rush_best == 900 && !loaded.opened && !loaded.boss_rush_open);
    }
    snprintf(path, sizeof(path), "%schallenges.dat", slash);
    remove(path);

    /* Boss Rush: the fixed order, the clock only in the fight, health (with boost) carried, records */
    {
        assert(boss_rush_battles[0].stage == STAGE_CITY && boss_rush_battles[9].character == PLAYER_CALL &&
               boss_rush_battles[11].stage == STAGE_COLOSSEUM);
        BossRush rush;
        boss_rush_begin(&rush);
        assert(rush.active && rush.state == BOSS_RUSH_READY && boss_rush_holding(&rush) && !rush.carry);
        Player fighter = {0};
        fighter.health = 15;
        assert(!boss_rush_update(&rush, &fighter, 0, 0, 1.0f) && rush.time == 0);
        assert(boss_rush_update(&rush, &fighter, 1, 0, 0.5f) && rush.state == BOSS_RUSH_FIGHT);
        boss_rush_update(&rush, &fighter, 1, 0, 2.0f);
        boss_rush_update(&rush, &fighter, 1, 1, 3.0f);
        assert(rush.state == BOSS_RUSH_FINISH && rush.time == 2.0f);
        boss_rush_update(&rush, &fighter, 1, 1, 3.0f);
        assert(rush.time == 2.0f);
        fighter.health = 45;
        assert(boss_rush_next(&rush, &fighter) && rush.index == 1 && rush.health == 45);
        rush.index = 9;
        fighter.character = PLAYER_CALL;
        fighter.health = 8;
        assert(boss_rush_next(&rush, &fighter) && rush.health == 8);
        fighter.character = PLAYER_BECK;
        rush.index = BOSS_RUSH_BOSSES - 1;
        assert(!boss_rush_next(&rush, &fighter) && rush.state == BOSS_RUSH_CLEARED);
        rush.state_time = 9.0f;
        assert(boss_rush_result_update(&rush, 0, 0, 0) == CHALLENGE_EV_QUIT);
        boss_rush_begin(&rush);
        boss_rush_update(&rush, &fighter, 1, 0, 0.1f);
        fighter.dead_time = 0.1f;
        boss_rush_update(&rush, &fighter, 1, 0, 0.1f);
        assert(rush.state == BOSS_RUSH_FAILED);
        assert(boss_rush_result_update(&rush, 0, 1, 0) == CHALLENGE_EV_NONE);
        rush.state_time = 1.5f;
        assert(boss_rush_result_update(&rush, 0, 1, 0) == CHALLENGE_EV_RETRY);
        assert(boss_rush_result_update(&rush, 1, 1, 0) == CHALLENGE_EV_QUIT);
        ChallengeRecords rushed = {0}, reread;
        assert(boss_rush_record(&rushed, 900.5f) && !boss_rush_record(&rushed, 901.0f) &&
               boss_rush_record(&rushed, 800.25f));
        assert(challenge_records_save(&rushed, slash) == 0);
        challenge_records_load(&reread, slash);
        assert(reread.boss_rush_best == 800.25f);
        remove(path);
    }

    /* Time attacks 24-36: StageID order, Call for 33, the clock through scenes, 36's chain and totals */
    {
        TimeAttack ta;
        time_attack_begin(&ta, 23);
        assert(!ta.active);
        time_attack_begin(&ta, 33);
        assert(ta.active && time_attack_stage(&ta)->stage == STAGE_PRISON &&
               time_attack_stage(&ta)->character == PLAYER_CALL);
        static Challenge story;
        time_attack_start(&ta, &story);
        assert(story.number == 33 && story.rules.clear == CHALLENGE_CLEAR_STAGE &&
               challenge_start_weapon(&story.rules) == PLAYER_WEAPON_BUSTER);
        Player runner = {0};
        runner.health = 20;
        Enemies none = {0};
        challenge_update(&story, &runner, &none, 0, 1, 0.5f);
        challenge_update(&story, &runner, &none, 0, 0, 2.0f);  /* a scene: the clock keeps running */
        assert(story.state == CHALLENGE_PLAY && story.time == 2.5f);
        story.stopped = 1;
        challenge_update(&story, &runner, &none, 0, 1, 1.0f);
        assert(story.time == 2.5f && !time_attack_stage_clear(&ta, &story, 1000) && story.state == CHALLENGE_CLEARED);
        time_attack_begin(&ta, TIME_ATTACK_CHAIN);
        assert(time_attack_stage(&ta)->stage == STAGE_CITY);
        for (int k = 0; k < TIME_ATTACK_STAGES; k++) {
            time_attack_start(&ta, &story);
            assert(story.time == 10.0f * k && story.rules.result_type == CHALLENGE_RESULT_BOTH);
            story.time += 10.0f;
            assert(time_attack_stage_clear(&ta, &story, 100) == (k < TIME_ATTACK_STAGES - 1));
        }
        assert(story.state == CHALLENGE_CLEARED && story.score == 1200 && story.time == 120.0f);
        ChallengeRecords timed = {0}, reread;
        assert(challenge_records_result(&timed, &story));
        assert(challenge_records_save(&timed, slash) == 0);
        challenge_records_load(&reread, slash);
        assert((reread.cleared >> 35 & 1u) && reread.best_time[35] == 120.0f && reread.best_score[35] == 1200);
        remove(path);
    }

    /* 21's score result: the score gained, DamageCount (2 hits) * -1000, the 5000 clear bonus */
    {
        static Challenge scored;
        scored = c[20];
        assert(scored.rules.result_type == CHALLENGE_RESULT_SCORE && scored.rules.clear_bonus == 5000 &&
               scored.rules.damage_points == -1000);
        scored.rules.clear = CHALLENGE_CLEAR_GOAL;
        const float goal[4] = {1e6f, 1e6f, 1e6f + 10.0f, 1e6f + 10.0f};
        memcpy(scored.rules.goal, goal, sizeof(goal));
        challenge_begin(&scored, 21);
        Player hit = {0};
        hit.health = 10;
        enemies.score = 1000;
        challenge_update(&scored, &hit, &enemies, 0, 1, 0.1f);
        hit.health = 7;
        challenge_update(&scored, &hit, &enemies, 0, 1, 0.1f);
        hit.health = 9;
        challenge_update(&scored, &hit, &enemies, 0, 1, 0.1f);
        hit.health = 4;
        challenge_update(&scored, &hit, &enemies, 0, 1, 0.1f);
        enemies.score = 1800;
        hit.y = 1e6f + 5.0f;
        hit.z = 1e6f;
        challenge_update(&scored, &hit, &enemies, 0, 1, 0.1f);
        assert(scored.state == CHALLENGE_CLEARED && scored.damage == 2 && scored.score == 3800);
        ChallengeRecords best = {0}, reread;
        assert(challenge_records_result(&best, &scored));
        assert((best.scored >> 20 & 1u) && best.best_score[20] == 3800 && best.best_time[20] == 0);
        scored.score = 3000;
        assert(!challenge_records_result(&best, &scored));
        assert(challenge_records_save(&best, slash) == 0);
        challenge_records_load(&reread, slash);
        assert(reread.cleared == 1ull << 20 && reread.scored == 1ull << 20 && reread.best_score[20] == 3800);
        remove(path);
    }
    char time[24];
    challenge_format_time(time, sizeof(time), 83.456f);
    assert(!strcmp(time, "1:23.46"));
}

/* One frame of walking from standing still on the floor of volume v: the speed reached (-1: Beck lands elsewhere). */
static float wwb_walk_speed(const Level *level, const LevelVolume *v, int melted) {
    Player p;
    player_init(&p, level, NULL, 0);
    p.y = (v->box[0] + v->box[2]) * 0.5f, p.z = v->box[3] + 2.0f, p.vy = p.vz = 0.0f;
    const PlayerInput idle = {0};
    for (int f = 0; f < 30; f++) player_update(&p, level, NULL, &idle, 1.0f / 60.0f);
    if (!p.grounded || p.z < v->box[1] - 4.0f || p.z > v->box[3] + 4.0f) return -1.0f;
    p.vy = 0.0f;
    p.slip_melted = melted;
    PlayerInput walk = {0};
    walk.move = 1.0f;
    player_update(&p, level, NULL, &walk, 1.0f / 60.0f);
    return p.vy;
}

static void water_works_slide(const Level *level) {
    const int rates[] = {30, 60, 120};
    for (unsigned rate = 0; rate < sizeof(rates) / sizeof(rates[0]); rate++) {
        for (int slide = 0; slide <= 1; slide++) {
            Player player;
            player_init(&player, level, NULL, 0);
            player.respawn_pending = 0;
            player.y = player.previous_y = 35650.0f;
            player.z = player.previous_z = -3776.0f;
            player.grounded = 1;
            for (int frame = 0; frame < rates[rate]; frame++) {
                const PlayerInput input = {.move = 1, .climb = slide ? -1 : 0,
                    .dash_pressed = slide && frame == 0, .dash_held = slide};
                player_update(&player, level, NULL, &input, 1.0f / rates[rate]);
            }
            printf("Water Works %s at %d Hz: y %.3f z %.3f\n",
                   slide ? "slide" : "walk", rates[rate], player.y, player.z);
            assert(slide ? player.y > 35950.0f : player.y < 35746.0f);
            player_free(&player);
        }
    }
}

static void water_works_audio_frame(EnemyFx *effects, EffectWorld *world, AudioMixer *mixer,
                                    const Enemies *enemies, int cue, int expected) {
    enemy_fx_update(effects, world, mixer, enemies);
    int16_t out[1600];
    audio_mix(mixer, out, 800);
    int voices = 0;
    for (int i = 0; i < AUDIO_VOICES; i++)
        voices += (mixer->voices[i].pcm || mixer->voices[i].stream) &&
                  mixer->voices[i].cue == AUDIO_BANK_CUE + cue;
    assert(voices == expected);
}

static void water_works_enemy_audio(const char *directory, const Level *level) {
    char path[1024], error[256];
    static Character model;
    snprintf(path, sizeof(path), "%s/../../zk13.bin", directory);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK13] = &model};
    int count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    static Enemies enemies;
    enemies_init_stage(&enemies, level, models, placed, count);
    free(placed);
    AudioBank bank;
    snprintf(path, sizeof(path), "%s/audio.bin", directory);
    assert(audio_load(&bank, path, error, sizeof(error)) == 0);
    assert(audio_prepare(&bank, error, sizeof(error)) == 0);
    const int cue = audio_find_cue(&bank, "zk13_open");
    assert(cue >= 0);
    AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_cue_bank(&mixer, &bank);
    static EnemyFx effects;
    static EffectWorld world;
    EffectLibrary library = {0};
    fx_world_init(&world, &library);
    enemy_fx_init(&effects, &library, &bank);
    Player player;
    player_init(&player, level, NULL, 0);
    player.unlimited_life = 1;
    const float positions[][2] = {{8423, -4352}, {9680, -4382}, {10818, -4666}, {13760, -4352}};
    int opened = 0, tackled = 0;
    for (unsigned spot = 0; spot < sizeof(positions) / sizeof(positions[0]); spot++) {
        player.y = positions[spot][0], player.z = positions[spot][1];
        for (int frame = 0; frame < 180; frame++) {
            enemies_update(&enemies, &player, level, &player.grid, 1.0f / 60);
            int warning = 0;
            for (int i = 0; i < enemies.count; i++) {
                const Enemy *e = &enemies.e[i];
                warning |= e->alive && e->active && e->type == ENEMY_ZK13 && e->state == EST_OMEN;
            }
            for (int i = 0; i < enemies.event_count; i++) {
                opened += enemies.events[i].type == EEV_ZK13_OPEN;
                tackled += enemies.events[i].type == EEV_ZK13_TACKLE;
            }
            water_works_audio_frame(&effects, &world, &mixer, &enemies, cue, warning);
        }
    }
    assert(opened == 5 && tackled == 5);
    enemies.count = 2;
    enemies.event_count = 0;
    for (int exit = 0; exit < 4; exit++) {
        for (int i = 0; i < 2; i++)
            enemies.e[i] = (Enemy){.type = ENEMY_ZK13, .alive = 1, .active = 1, .state = EST_OMEN};
        for (int frame = 0; frame < 60; frame++)
            water_works_audio_frame(&effects, &world, &mixer, &enemies, cue, 1);
        enemies.e[0].state = EST_ATTACK;
        water_works_audio_frame(&effects, &world, &mixer, &enemies, cue, 1);
        if (exit == 0) enemies.e[1].state = EST_ATTACK;
        else if (exit == 1) enemies.e[1].alive = 0;
        else if (exit == 2) enemies.e[1].active = 0;
        else enemies.e[1].state = EST_IDLE;
        water_works_audio_frame(&effects, &world, &mixer, &enemies, cue, 0);
    }
    audio_shutdown(&mixer);
    audio_free(&bank);
    player_free(&player);
    character_free(&model);
}


static void water_works_zk15_armor(const char *placements, const char *effects) {
    char error[256];
    EffectLibrary library;
    assert(effects_load(&library, effects, error, sizeof(error)) == 0);
    const int armor = effects_find(&library, "zk15_armor");
    assert(armor >= 0 && library.systems[armor].count == 1);
    const FxEmitter *emitter = &library.emitters[library.systems[armor].first];
    assert(emitter->mesh >= 0 && emitter->blend == FX_BLEND_TRANSLUCENT);
    const uint32_t layer = library.meshes[emitter->mesh].index_count;
    const FxDist *alpha = &emitter->dists[FXD_ALPHA];
    const int half_opacity = alpha->count && library.pool[alpha->offset] == 0.5f;
    if (!(emitter->flags & FXF_LIVE_SCALE) || layer > 1200 || !half_opacity)
        fprintf(stderr, "Refresh effects.bin with --only effects for the half-opacity, three-layer Zk15 armor\n");
    assert((emitter->flags & FXF_LIVE_SCALE) && layer > 0 && layer <= 1200 && half_opacity);
    int count;
    EnemyPlacement *placed = stage_enemies_load(placements, &count);
    assert(placed);
    static Enemies enemies;
    const Level level = {0};
    const Character model = {0};
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK15] = &model};
    enemies_init_stage(&enemies, &level, models, placed, count);
    free(placed);
    assert(enemies.count == 5);

    const AudioBank bank = {0};
    static EnemyFx feedback;
    static EffectWorld world;
    fx_world_init(&world, &library);
    enemy_fx_init(&feedback, &library, &bank);
    enemy_fx_update(&feedback, &world, NULL, &enemies);
    for (int tick = 0; tick < 60; tick++) fx_update(&world, 1.0f / 60.0f);

    /* The three earlier placements spawn first but none are in the camera's view here. */
    Camera camera = {.pos = {-2100, 23500, -5100}};
    View view;
    camera_view(&camera, &view);
    static FxVertex vertices[32768];
    FxDraw draws[256];
    uint32_t nv;
    const uint32_t n = fx_build_scene(&world, NULL, NULL, 0, 0, 0, 0, &camera, &view,
                                      vertices, 32768, draws, 256, &nv, NULL);
    assert(n == 2 && nv == 6 * layer);
    unsigned seen = 0;
    float original[3][3];
    for (uint32_t i = 0; i < n; i++) {
        assert(draws[i].source_system == (uint32_t)armor + 1 && draws[i].count == 3 * layer);
        const uint32_t first = draws[i].first;
        const float *p = vertices[first].pos;
        assert(fabsf(p[1] - 24211.0f) < 70.0f);
        seen |= p[2] < -4850.0f ? 1u : 2u;
        for (unsigned j = 0; j < 3; j++) {
            const FxVertex *vertex = &vertices[first + j * layer];
            assert(vertex->color[3] == 128);
            const float *point = vertex->pos;
            const float *next = vertices[first + ((j + 1) % 3) * layer].pos;
            assert(fabsf(point[0] - next[0]) + fabsf(point[1] - next[1]) + fabsf(point[2] - next[2]) > 0.1f);
            if (i == 0) memcpy(original[j], point, sizeof(original[j]));
        }
    }
    assert(seen == 3);

    /* Grow an existing effect, with no simulation tick or particle respawn in between. */
    Enemy *first_near = &enemies.e[3];
    const float origin[] = {first_near->x, first_near->y, first_near->z};
    const int handle = feedback.armor[3];
    first_near->armor_scale = 3.0f;
    enemy_fx_update(&feedback, &world, NULL, &enemies);
    assert(feedback.armor[3] == handle);
    assert(fx_build_scene(&world, NULL, NULL, 0, 0, 0, 0, &camera, &view,
                          vertices, 32768, draws, 256, &nv, NULL) == 2 && nv == 6 * layer);
    for (unsigned j = 0; j < 3; j++)
        for (unsigned axis = 0; axis < 3; axis++) {
            const float delta = vertices[draws[0].first + j * layer].pos[axis] - origin[axis];
            assert(fabsf(delta - 3.0f * (original[j][axis] - origin[axis])) < 0.02f);
        }

    /* Culling is per view, not a despawn: the first cloud is immediately available on a camera cut. */
    camera.pos[1] = 12755;
    camera.pos[2] = -4321;
    camera_view(&camera, &view);
    assert(fx_build_scene(&world, NULL, NULL, 0, 0, 0, 0, &camera, &view,
                          vertices, 32768, draws, 256, &nv, NULL) == 1);
    assert(nv == 3 * layer && fabsf(vertices[0].pos[1] - 12755.0f) < 70.0f);
    for (int i = 0; i < enemies.count; i++) assert(fx_alive(&world, feedback.armor[i]));
    printf("Water Works floc: %u triangles per layer, %u vertices for both clouds\n", layer / 3, 6 * layer);
    effects_free(&library);
}

static unsigned stage_hazards(const char *dir, int stage, int isolated) {
    char path[512], error[256];
    snprintf(path, sizeof(path), "%s/level.bin", dir);
    Level level;
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    unsigned hazards = 0;
    const int lethal = stage_kill_floor_damage(stage) == KILL_FLOOR_OFF;
    const PlayerInput input = {0};
    for (uint32_t i = 0; i < level.volume_count; i++) {
        const LevelVolume *v = &level.volumes[i];
        if (v->type != VOLUME_KILL && v->type != VOLUME_FALL_OUT) continue;
        hazards += v->type == VOLUME_KILL;
        /* Platforms can shield a volume's center; overlapping fall-out volumes have their own lethal policy. */
        const Level contact = {.plane_x = level.plane_x, .bottom_z = v->box[1] - 512,
                               .volumes = v, .volume_count = 1};
        const Level *fixture = isolated ? &contact : &level;
        for (int character = PLAYER_BECK; character <= PLAYER_RAY; character++) {
            Player player;
            player_init(&player, fixture, NULL, 0);
            player_set_character(&player, character);
            player.respawn_pending = 0;
            player.kill_floor_damage = stage_kill_floor_damage(stage);
            player.y = player.previous_y = (v->box[0] + v->box[2]) * .5f;
            player.z = player.previous_z = (v->box[1] + v->box[3]) * .5f;
            if (stage == STAGE_HIGHWAY && v->type == VOLUME_KILL) {
                player.z = player.previous_z = v->box[3] + 1;
                player.vz = -120;
                player.invincible = 1;
            }
            player_update(&player, fixture, NULL, &input, 1.0f / 60);
            if (v->type == VOLUME_KILL && !lethal) {
                if (player.dead_time > 0 || player.health != PLAYER_MAX_HEALTH - 4)
                    fprintf(stderr, "%s hazard %u [%.1f %.1f %.1f %.1f], character %d at %.1f %.1f: health %d, dead %.2f\n",
                            dir, i, v->box[0], v->box[1], v->box[2], v->box[3],
                            character, player.y, player.z, player.health, player.dead_time);
                assert(player.dead_time <= 0 && player.health == PLAYER_MAX_HEALTH - 4);
                assert(player.invincible > 0);
                player_update(&player, fixture, NULL, &input, 1.0f / 60);
                assert(player.health == PLAYER_MAX_HEALTH - 4);
            } else {
                assert(player.health == 0 && player.dead_time > 0 && player_has_event(&player, PEV_DEATH));
            }
            player_free(&player);
        }
    }
    for (int character = PLAYER_BECK; character <= PLAYER_RAY; character++) {
        Player player;
        player_init(&player, &level, NULL, 0);
        player_set_character(&player, character);
        player.respawn_pending = 0;
        player.kill_floor_damage = stage_kill_floor_damage(stage);
        player.z = player.previous_z = fminf(-6000.0f, level.bottom_z) - 512.0f;
        player_update(&player, &level, NULL, &input, 1.0f / 60);
        assert(player.dead_time > 0);
        player_free(&player);
    }
    level_free(&level);
    printf("%s: %u traps %s every character; bottomless falls remain lethal.\n",
           dir, hazards, lethal ? "kill" : "damage");
    return hazards;
}

static void water_works_hazards(Level *level) {
    unsigned hazards = 0;
    for (uint32_t i = 0; i < level->volume_count; i++) {
        const LevelVolume *v = &level->volumes[i];
        if (v->type != VOLUME_KILL) continue;
        Player player;
        player_init(&player, level, NULL, 0);
        player.respawn_pending = 0;
        player.kill_floor_damage = KILL_FLOOR_SPIKES;
        player.y = player.previous_y = (v->box[0] + v->box[2]) * .5f;
        player.z = player.previous_z = (v->box[1] + v->box[3]) * .5f;
        const PlayerInput input = {0};
        player_update(&player, level, NULL, &input, 1.0f / 60);
        if (player.dead_time > 0 || player.health != PLAYER_MAX_HEALTH - 4)
            fprintf(stderr, "Water Works hazard %u [%.1f %.1f %.1f %.1f]: player %.1f %.1f, health %d, dead %.2f\n",
                    i, v->box[0], v->box[1], v->box[2], v->box[3], player.y, player.z, player.health, player.dead_time);
        assert(player.dead_time <= 0 && player.health == PLAYER_MAX_HEALTH - 4);
        assert(player.invincible > 0);
        player_update(&player, level, NULL, &input, 1.0f / 60);
        assert(player.health == PLAYER_MAX_HEALTH - 4);
        player_free(&player);
        hazards++;
    }
    assert(hazards > 0);

}

/* Water Works with the Oil Platform cleared: Pyrogen's Trigger_1 scene and the floors Event0308 melts. */
static void water_works_doors(Level *level) {
    for (int f = 0; f < WWB_FIGHTS; f++) {
        WaterWorks w;
        Player p;
        static Enemies enemies;
        static Crates crates;
        memset(&enemies, 0, sizeof(enemies));
        memset(&crates, 0, sizeof(crates));
        player_init(&p, level, NULL, 0);
        p.respawn_pending = 0;
        p.event_count = 0;
        p.y = wwb_fights[f].trigger[0];
        p.z = wwb_fights[f].trigger[1] - 64.0f;
        water_works_reset(&w, 0, -1, -1);
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, 0);
        assert(w.active == f && !w.doors[f][0].open && !w.doors[f][1].open);
        assert(crates.wall_count >= 2);

        /* Death opens both sides immediately; the next attempt must still run the encounter. */
        p.dead_time = 1;
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, .1f);
        assert(w.active == -1 && w.fight[f] == WWB_FIGHT_IDLE);
        assert(w.doors[f][0].open && w.doors[f][1].open);
        p.dead_time = 0;
        p.y = wwb_fights[f].door[0][0] - 200;
        p.event_count = 1;
        p.events[0].type = PEV_RESPAWN;
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, .1f);
        assert(w.doors[f][0].open && !w.doors[f][1].open);
        p.event_count = 0;
        p.y = wwb_fights[f].trigger[0];
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, 0);
        assert(w.active == f && !w.doors[f][0].open && !w.doors[f][1].open);

        w.spawned = 2;
        w.slots[0] = 0, w.slots[1] = 1;
        enemies.count = 2;
        enemies.e[0].type = ENEMY_BS16P, enemies.e[1].type = ENEMY_BS16C;
        enemies.e[1].alive = 1;
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, 0);
        assert(w.active == f && !w.doors[f][0].open && !w.doors[f][1].open);
        enemies.e[1].alive = 0;
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, 0);
        assert(w.active == -1 && w.fight[f] == WWB_FIGHT_DONE);
        assert(!w.doors[f][0].open && w.doors[f][1].open);

        /* A later checkpoint death or a saved cleared room must not close its entrance again. */
        const uint32_t flags = water_works_save_flags(&w);
        p.y = wwb_fights[f].door[0][0] - 200;
        p.event_count = 1;
        p.events[0].type = PEV_RESPAWN;
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, .1f);
        assert(w.doors[f][0].open && w.doors[f][1].open);
        water_works_reset(&w, 0, -1, -1);
        water_works_load_flags(&w, flags, level, &p);
        p.event_count = 0;
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, .1f);
        assert(w.doors[f][0].open && w.doors[f][1].open);
        p.y = wwb_fights[f].trigger[0];
        water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, .1f);
        assert(w.active == -1 && w.doors[f][0].open && w.doors[f][1].open);
        player_free(&p);
    }
}

static void water_works_door_fit(const Level *level, const char *directory) {
    char path[1024], error[256];
    Character door;
    snprintf(path, sizeof(path), "%s/../../gm38.bin", directory);
    assert(character_load(&door, path, error, sizeof(error)) == 0);
    assert(door.bone_count <= 128 && door.section_count >= 4);
    LevelVertex *vertices = malloc(door.vertex_count * sizeof(*vertices));
    assert(vertices);
    Player p;
    player_init(&p, level, NULL, 0);
    WaterWorks w;
    water_works_reset(&w, 0, -1, -1);
    water_works_init(&w, level, &p.grid);
    const float lintel[WWB_FIGHTS] = {-3552, -3232};  /* rendered WWB door-frame undersides */
    for (int f = 0; f < WWB_FIGHTS; f++)
        for (int d = 0; d < 2; d++)
            for (int open = 0; open < 2; open++) {
                w.doors[f][d].t = open ? w.door_len : 0;
                float time, model[12], skin[128][12];
                assert(water_works_door_pose(&w, wwb_fights[f].trigger[0], d, &time, model));
                const AnimLayer layer = {character_clip(&door, "Gm38_BossDoorOpen"), time, 0};
                assert(layer.clip >= 0);
                character_pose(&door, NULL, &layer, 1, NULL, 0, 0, skin);
                character_skin(&door, (const float (*)[12])skin, model, NULL, vertices);
                float top = -1e30f, lower_top = -1e30f, upper_bottom = 1e30f;
                for (unsigned section = 0; section < 4; section++) {
                    const CharSection *s = &door.sections[section];
                    for (unsigned i = s->first; i < s->first + s->count; i++) {
                        const float z = vertices[door.indices[i]].pos[2];
                        top = fmaxf(top, z);
                        if (section % 2) lower_top = fmaxf(lower_top, z);
                        else upper_bottom = fminf(upper_bottom, z);
                    }
                }
                if (!open) {
                    printf("Water Works room %d door %d top %.2f, lintel %.2f\n", f, d, top, lintel[f]);
                    assert(fabsf(top - lintel[f]) < .1f);
                } else {
                    assert(lower_top <= w.door_floor[f][d] + .1f);
                    assert(upper_bottom > w.door_floor[f][d] + 128);
                }
            }
    player_free(&p);
    free(vertices);
    character_free(&door);
}

static void water_works_solids(const Level *level) {
    Player p;
    player_init(&p, level, NULL, 0);
    /* The truss's cooked collision seals the first shaft recess at -960, below its decorative braces. */
    for (float y = 16900; y <= 16940; y += 10) {
        const float ceiling = collide_up(&p.grid, level, y, -1100, -900);
        assert(fabsf(ceiling + 960) < .1f);
    }
    /* The blue pipe cap uses its authored convex box, not the hollow/rimmed render shell. */
    for (float y = 39300; y <= 39420; y += 20) {
        const float ceiling = collide_up(&p.grid, level, y, -3400, -3200);
        assert(fabsf(ceiling + 3264) < .1f);
    }
    player_free(&p);
}

/* Map05_Enemy_Level10.MN9Zk14Pawn_5, with its exported model, ice blocks and terrain. */
static void water_works_zk14(const char *directory, const Level *level) {
    char path[1024], error[256];
    Character model, ice;
    snprintf(path, sizeof(path), "%s/../../zk14.bin", directory);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/crates0.bin", directory);
    assert(character_load(&ice, path, error, sizeof(error)) == 0);
    int count;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    const EnemyPlacement *spot = NULL;
    for (int i = 0; i < count; i++)
        if (!strcmp(placed[i].type, "zk14") && placed[i].pos[1] == 37377.0f && placed[i].pos[2] == -4352.0f)
            spot = &placed[i];
    assert(spot);
    static Enemies enemies;
    static Crates crates;
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK14] = &model};
    const int fall = character_clip(&model, "Zk14_Fall");
    assert(fall >= 0);
    const float fall_length = character_clip_length(&model, fall);
    const int rates[] = {60, 120};
    for (unsigned r = 0; r < sizeof(rates) / sizeof(rates[0]); r++) {
        const int rate = rates[r];
        const float dt = 1.0f / rate;
        Player p;
        player_init(&p, level, NULL, 0);
        p.unlimited_life = 1;
        p.y = p.previous_y = spot->pos[1] - 1000.0f;
        p.z = p.previous_z = spot->pos[2];
        enemies_init_stage(&enemies, level, models, spot, 1);
        assert(enemies.count == 1);
        assert(crates_init(&crates, &ice) == 0);
        crates_attach(&crates, &p.grid);
        WaterWorks w;
        water_works_reset(&w, 0, -1, -1);
        int spouts = 0, launch = -1, froze = -1, blocks = -1, turns = 0;
        float column_y = 0.0f, travel = 0.0f, top = -1e30f;
        int ground_frames = 0, held_fall_frames = 0;
        float end_pose[128][12];
        const Enemy *zk = &enemies.e[0];
        enemies_update(&enemies, &p, level, &p.grid, dt);
        assert(zk->active && zk->state == EST_IDLE && fabsf(zk->z + 50.0f - spot->pos[2]) < .01f);
        /* The body is still embedded in the floor; the flipped stay pose sticks out above it. */
        float skin[128][12], transform[12];
        LevelVertex *v = malloc(model.vertex_count * sizeof(*v));
        assert(v && model.bone_count <= 128);
        enemy_pose(&enemies, zk, skin);
        enemy_model(&enemies, zk, transform);
        character_skin(&model, (const float (*)[12])skin, transform, NULL, v);
        for (unsigned j = 0; j < model.vertex_count; ++j) top = fmaxf(top, v[j].pos[2]);
        free(v);
        assert(top > spot->pos[2] + 30.0f && top < spot->pos[2] + 60.0f);
        const AnimLayer last = {fall, fall_length, 0};
        character_pose(&model, NULL, &last, 1, NULL, 0, 0, end_pose);

        p.y = p.previous_y = spot->pos[1] + 240.0f;
        for (int f = 0; f < 8 * rate; f++) {
            const int facing = zk->facing;
            enemies_update(&enemies, &p, level, &p.grid, dt);
            if ((zk->state == EST_ZK14_JUMP || zk->state == EST_FALL) && zk->to.clip == fall) {
                assert(!zk->to.loop && zk->blend == 1.0f);
                if (zk->to.time >= fall_length + dt) {
                    enemy_pose(&enemies, zk, skin);
                    for (unsigned b = 0; b < model.bone_count; b++)
                        for (int j = 0; j < 12; j++) assert(fabsf(skin[b][j] - end_pose[b][j]) < .001f);
                    held_fall_frames++;
                }
            }
            for (int i = 0; i < enemies.event_count; i++) {
                const EnemyEvent *event = &enemies.events[i];
                if (event->type == EEV_ZK14_SPOUT) {
                    assert(zk->state == EST_ZK14_JUMP && zk->vz == 1850.0f && zk->vy == 150.0f);
                    spouts++;
                    launch = f;
                }
                if (event->type == EEV_PILLAR_FREEZE) froze = f;
                if (event->type == EEV_PILLAR_END) blocks = f, column_y = zk->y;
            }
            crates_update(&crates, &p, level, dt);
            water_works_update(&w, &p, level, &enemies, &crates, &p.grid, 1, NULL, dt);
            if (blocks == f) assert(crates.count == crates.placed + 6 && p.grid.pillar_ice_count == 6);
            if (blocks >= 0) {
                turns += facing != zk->facing;
                travel = fmaxf(travel, fabsf(zk->y - column_y));
                if (zk->state == EST_MOVE) {
                    enemy_model(&enemies, zk, transform);
                    assert(zk->grounded && zk->vz == 0.0f && transform[8] > .999f);
                    ground_frames++;
                }
            }
        }
        printf("Water Works Zk14 at %d Hz: %d launch, freeze %.3f, ice %.3f, %d turns, %.1f units, %.2fs on floor\n",
               rate, spouts, (froze - launch) * dt, (blocks - launch) * dt, turns, travel, ground_frames * dt);
        assert(spouts == 1 && froze > launch && blocks > froze && held_fall_frames > 0);
        assert(fabsf((froze - launch) * dt - .35f) <= dt + .001f);
        assert(fabsf((blocks - launch) * dt - 1.85f) <= dt + .001f);
        assert(travel > 100.0f && turns > 0 && turns < 30 && ground_frames >= 3 * rate);
        player_free(&p);
    }
    free(placed);
    character_free(&ice);
    character_free(&model);
}

static void water_works_gm17(void) {
    const float floor[][4] = {{-2000, 0, 2000, 0}};
    const Level level = {.segments = floor, .segment_count = 1};
    const float dt = 1.0f / 60;
    static Enemies enemies;
    static Crates crates;
    Player p;
    player_init(&p, &level, NULL, 0);
    p.respawn_pending = 0;
    p.y = p.z = 0;
    p.vy = 120.0f;
    enemies_reset(&enemies);
    enemies.pillars[0] = (EnemyPillar){.active = 1};
    for (int f = 1; f <= 51; f++) {
        enemies_update(&enemies, &p, &level, &p.grid, dt);
        assert(p.health == PLAYER_MAX_HEALTH - (f == 51 ? 2 : 0));
        assert((p.frozen > 0) == (f == 51));
    }
    assert(p.vy == 0 && p.vz == 0 && p.frozen == PLAYER_FREEZE_TIME);

    /* An encroaching block shatters rather than occupying Beck's space, without dealing crate impact damage. */
    p.frozen = p.hurt_time = p.invincible = 0;
    p.health = PLAYER_MAX_HEALTH;
    crates_setup(&crates, 48, -48, 48, 0, 16, 8, NULL, 0);
    crates_spawn_ice_column(&crates, &p.grid, &p, 0, 0, 0);
    assert(crates.count == 6 && p.grid.pillar_ice_count == 4 && crates.event_count == 2);
    assert(!crates.c[0].alive && !crates.c[1].alive && p.frozen == PLAYER_FREEZE_MASH_ONLY && p.health == PLAYER_MAX_HEALTH);
    player_update(&p, &level, NULL, NULL, 7);
    assert(p.frozen == PLAYER_FREEZE_MASH_ONLY);
    assert(crates.events[0].type == CEV_BREAK && crates.events[0].pos[2] == 48.0f);

    crates_reset(&crates);
    p.y = 400;
    p.frozen = 0;
    crates_spawn_ice_column(&crates, &p.grid, &p, 0, 0, 0);
    const float dry[] = {0, 400, 528};
    assert(crates_spawn(&crates, &p.grid, 0, dry) >= 0);
    float speed[2];
    for (int dry_base = 0; dry_base <= 1; dry_base++) {
        p.y = p.previous_y = dry_base ? 400 : 0;
        p.z = p.previous_z = 576;
        p.vy = p.vz = 0;
        p.grounded = p.slip_melted = 1;
        const PlayerInput walk = {.move = 1};
        player_update(&p, &level, NULL, &walk, dt);
        assert(p.grounded && p.z == 576 && p.vy > 0);
        speed[dry_base] = p.vy;
    }
    assert(fabsf(speed[0] * 2 - speed[1]) < .01f);

    /* Breaking the support makes the next ice block fall into Beck. */
    p.y = p.z = 0;
    crates_break(&crates, &p.grid, 0);
    crates_update(&crates, &p, &level, dt);
    assert(!crates.c[1].alive && p.frozen > 0 && p.health == PLAYER_MAX_HEALTH);
    player_free(&p);
}

static void water_works_zk14_ice_collision(void) {
    const float ledge[][4] = {{-2000, 300, 340, 300}, {340, 300, 340, 0}, {340, 0, 2000, 0}};
    const Level level = {.segments = ledge, .segment_count = 3};
    const float dt = 1.0f / 60;
    static Enemies enemies;
    static Crates crates;
    Player p;
    player_init(&p, &level, NULL, 0);
    p.y = p.previous_y = 500;
    p.z = p.previous_z = 300;
    p.unlimited_life = 1;
    crates_setup(&crates, 48, -48, 48, 0, 16, 8, NULL, 0);
    crates_spawn_ice_column(&crates, &p.grid, &p, 0, 0, 300);
    const Character dummy = {0};
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK14] = &dummy};
    const EnemyPlacement spawn = {.type = "zk14", .pos = {0, 0, 300}, .facing = 1};
    enemies_init_stage(&enemies, &level, models, &spawn, 1);
    assert(enemies.count == 1);
    Enemy *zk = &enemies.e[0];
    zk->settled = 1;
    zk->state = EST_FALL;
    zk->z = 950;
    zk->vz = -300;
    for (int f = 0; f < 10 && zk->state == EST_FALL; f++) enemies_update(&enemies, &p, &level, &p.grid, dt);
    assert(zk->grounded && zk->state == EST_DROP && zk->z == 926);

    zk->state = EST_MOVE;
    zk->z = 350;
    zk->y = -150;
    for (int f = 0; f < 60; f++) enemies_update(&enemies, &p, &level, &p.grid, dt);
    assert(zk->facing < 0 && zk->y < -150);  /* ice approached from outside is still a wall */

    zk->y = 0;
    zk->vy = 0;
    zk->facing = 1;
    int rebounds = 0;
    for (int f = 0; f < 150; f++) {
        const int before = zk->state;
        enemies_update(&enemies, &p, &level, &p.grid, dt);
        if (before == EST_ZK14_MOVING_FALL && zk->state == EST_ZK14_MOVING_LAND) {
            assert(zk->vz == 300);
            rebounds++;
        }
        assert(zk->facing == 1);  /* no pinball between the faces of the ice that spawned around it */
    }
    assert(zk->y > 1000 && zk->grounded && zk->state == EST_MOVE && rebounds == 1);
    assert(p.grid.pillar_ice_count == 6);  /* escape did not remove the column from the shared grid */
    player_free(&p);
}

static void water_works_tackle(const char *directory, const char *pyro_path, const char *effects_path) {
    char path[1024], error[256];
    StageDialogue data;
    AudioBank audio;
    EffectLibrary effects;
    Character pyro, ice;
    Level level;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(!stage_dialogue_load(&data, path));
    snprintf(path, sizeof(path), "%s/audio.bin", directory);
    assert(!audio_load(&audio, path, error, sizeof(error)));
    assert(!audio_prepare(&audio, error, sizeof(error)));
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(!level_load(&level, path, error, sizeof(error)));
    snprintf(path, sizeof(path), "%s/crates0.bin", directory);
    assert(!character_load(&ice, path, error, sizeof(error)));
    Crates crates;
    assert(!crates_init(&crates, &ice) && crates.placed == 44);
    for (int i = 0; i < crates.placed; i++) assert(fabsf(crates.c[i].x) < 100.0f);
    assert(!character_load(&pyro, pyro_path, error, sizeof(error)) && pyro.bone_count <= 128);
    assert(!effects_load(&effects, effects_path, error, sizeof(error)));
    assert(effects_find(&effects, "bs01_bodyfire_chest_demo") >= 0);
    assert(audio_find_cue(&audio, "bs01_tackle") >= 0 && audio_find_cue(&audio, "ice_break") >= 0);

    /* The original port's record indices are saved as bits; adding MS0006 must not move any of them. */
    static const int saved_ids[] = {0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 15, 16, 17, 6};
    assert(data.message_count == (int)(sizeof(saved_ids) / sizeof(*saved_ids)));
    for (int i = 0; i < data.message_count; i++) assert(data.messages[i].id == saved_ids[i]);
    const int ms5 = dialogue_index(&data, 5), ms6 = dialogue_index(&data, 6);
    for (int id = 5; id <= 6; id++) {
        const DialogueMessage *m = &data.messages[dialogue_index(&data, id)];
        assert(m->kind == DIALOGUE_SCRIPTED && !m->flags && m->count == (id == 5 ? 2 : 1));
        for (int i = m->first; i < m->first + m->count; i++) {
            assert(data.pages[i].window == MSG_WINDOW_CAPTION);
            assert(message_cue_duration(&audio, audio_find_cue(&audio, data.pages[i].cue)) > 0);
        }
    }
    assert(strstr(data.pages[data.messages[ms5].first].text, "only one way"));
    assert(strstr(data.pages[data.messages[ms6].first].text, "take care of Cryo"));

    int checkpoint5 = 0;
    for (unsigned i = 0; i < level.volume_count; i++)
        checkpoint5 |= level.volumes[i].type == VOLUME_CHECKPOINT &&
                       fabsf(level.volumes[i].box[0] - 34.0f - WWBT_RESTART5_Y) < 0.1f;
    assert(checkpoint5);
    Player p = {.y = wwbt_trigger[0], .z = wwbt_trigger[1] - 64.0f};
    StageDialogueRun run;
    stage_dialogue_reset(&run, &data, NULL, &audio);
    stage_dialogue_skip_start(&run);
    WaterWorks w;
    water_works_reset(&w, 0, -1, -1);
    wwbt_update(&w.tackle, &run, NULL, &p, 1, w.door_len, .01f);
    assert(w.tackle.state == WWBT_OFF && !stage_dialogue_busy(&run, 5));
    wwbt_reset(&w.tackle, 1);
    p.checkpoint[0] = WWBT_RESTART5_Y;
    wwbt_update(&w.tackle, &run, NULL, &p, 1, w.door_len, .01f);
    assert(w.tackle.state == WWBT_DONE && !stage_dialogue_busy(&run, 5));
    p.checkpoint[0] = 33303.867f;  /* RestartID 4 */
    p.event_count = 1;
    p.events[0].type = PEV_RESPAWN;
    p.y -= 75.0f;
    wwbt_update(&w.tackle, &run, NULL, &p, 1, w.door_len, .01f);
    p.event_count = 0;
    assert(w.tackle.state == WWBT_READY && !stage_dialogue_busy(&run, 5));
    p.y += 75.0f;
    wwbt_update(&w.tackle, &run, NULL, &p, 0, w.door_len, .01f);
    assert(w.tackle.state == WWBT_READY);

    static EffectWorld world;
    fx_world_init(&world, &effects);
    WaterWorksTackleFx feedback;
    wwbt_fx_init(&feedback);
    const float dt = .005f;
    float page0 = -1, page1 = -1, start = -1, line6 = -1, last_y = wwbt_actor[1];
    int groups = 0, runs = 0, ice_fx = 0;
    for (int f = 0; f < 5000 && w.tackle.state != WWBT_DONE; f++) {
        const float t = f * dt;
        stage_dialogue_update(&run, NULL, &p, 1, dt);
        if (run.current == ms5 && run.msg.end_page == data.messages[ms5].first) page0 = t;
        if (run.msg.end_page == data.messages[ms5].first + 1) page1 = t;
        if (run.current == ms6 && line6 < 0) line6 = t;
        const unsigned before = w.tackle.broken;
        wwbt_update(&w.tackle, &run, NULL, &p, 1, w.door_len, dt);
        if (w.tackle.tackle_sound) start = t;
        assert(!water_works_locks_input(&w));
        assert(water_works_saveable(&w) == (w.tackle.state == WWBT_DONE));
        for (int k = 0; k < WWBT_GROUPS; k++) {
            if (w.tackle.breaks & (1u << k)) {
                assert(k == groups++ && !(before & (1u << k)));
                assert(fabsf(t - start - wwbt_break_at[k]) < 2 * dt);
            }
            for (int i = 0; i < WWBT_LAYERS; i++) {
                float m[12];
                assert(wwbt_ice_model(&w.tackle, k, i, m) == !(w.tackle.broken & (1u << k)));
            }
        }
        const char *a, *b;
        AnimLayer from, to;
        float blend, model[12], skin[128][12];
        const int shown = wwbt_pose(&w.tackle, 40550, &a, &from.time, &from.loop, &b, &to.time, &to.loop, &blend, model);
        if (shown) {
            from.clip = character_clip(&pyro, a);
            to.clip = character_clip(&pyro, b);
            assert(from.clip >= 0 && to.clip >= 0);
            character_pose(&pyro, &from, &to, blend, NULL, 0, 0, skin);
            if (!strcmp(b, "Bs01_Run")) {
                assert(model[10] >= last_y && model[9] >= wwbt_actor[0]);
                last_y = model[10];
                runs++;
            }
        }
        wwbt_effects(&feedback, &w.tackle, &world, NULL, &pyro, (const float (*)[12])skin, shown ? model : NULL);
        if (w.tackle.state == WWBT_WINDUP) assert(fx_alive(&world, feedback.attached[WWBT_FIRE_DASH]));
        if (w.tackle.breaks && !ice_fx)
            for (int k = 0; k < FX_MAX_INSTANCES; k++)
                ice_fx += world.inst[k].alive && world.inst[k].system == effects_find(&effects, "ice_break");
        fx_update(&world, dt);
    }
    assert(start >= 0 && fabsf(start - page0 - .5f) < 2 * dt && page1 > start);
    assert(fabsf(line6 - start - 2.5f) < 3 * dt);
    assert(groups == 7 && ice_fx == 4 && runs && last_y > 44450 && w.tackle.state == WWBT_DONE && !w.tackle.door_t);
    assert(!wwb_pyro_melted(&w.pyro));
    const uint32_t flags = water_works_save_flags(&w);
    assert(flags == WWB_SAVE_TACKLE);
    water_works_reset(&w, 0, -1, -1);
    wwbt_reset(&w.tackle, 1);
    water_works_load_flags(&w, flags, &level, &p);
    assert(w.tackle.state == WWBT_DONE && water_works_saveable(&w));
    p.event_count = 1;
    wwbt_update(&w.tackle, &run, NULL, &p, 1, w.door_len, dt);
    assert(w.tackle.state == WWBT_MESSAGE && stage_dialogue_busy(&run, 5) && !stage_dialogue_busy(&run, 6));
    printf("Water Works first Pyrogen cameo: voiced EndPage0, 7 x 4 ice breaks, voiced MS0006, run-off and restart\n");
    level_free(&level);
    character_free(&ice);
    character_free(&pyro);
    effects_free(&effects);
    audio_free(&audio);
    stage_dialogue_free(&data);
}

static void water_works_pyro(const char *directory) {
    char path[1024], error[256];
    Level level;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    water_works_enemy_audio(directory, &level);
    water_works_hazards(&level);
    water_works_slide(&level);
    water_works_doors(&level);
    water_works_door_fit(&level, directory);
    water_works_solids(&level);
    water_works_zk14(directory, &level);
    water_works_gm17();
    water_works_zk14_ice_collision();
    unsigned slip = 0, melt = 0;
    for (uint32_t i = 0; i < level.volume_count; i++) {
        slip += level.volumes[i].type == VOLUME_SLIP;
        melt += level.volumes[i].type == VOLUME_SLIP_MELT;
    }
    printf("Water Works ice surface volumes: %u lasting, %u meltable\n", slip, melt);
    assert(slip == 38 && melt == 370);
    /* A meltable floor that is not also a lasting one: ice before, ordinary ground after. */
    int checked = 0;
    for (uint32_t i = 0; i < level.volume_count && !checked; i++) {
        const LevelVolume *v = &level.volumes[i];
        if (v->type != VOLUME_SLIP_MELT || v->box[2] - v->box[0] < 200.0f) continue;
        const float y = (v->box[0] + v->box[2]) * 0.5f;
        int lasting = 0;
        for (uint32_t k = 0; k < level.volume_count; k++)
            lasting |= level.volumes[k].type == VOLUME_SLIP && y >= level.volumes[k].box[0] - 40.0f &&
                       y <= level.volumes[k].box[2] + 40.0f && fabsf(level.volumes[k].box[3] - v->box[3]) < 64.0f;
        if (lasting) continue;
        const float ice = wwb_walk_speed(&level, v, 0);
        const float dry = wwb_walk_speed(&level, v, 1);
        if (ice <= 0.0f || dry <= 0.0f) continue;
        assert(ice < dry * 0.75f);  /* AccelRate 1024 on the ice, 2048 on dry ground */
        checked = 1;
    }
    assert(checked);

    /* Event0308 changes 23 material instances. MBoss2 has six alternate frozen looks with the same dry textures. */
    int32_t *frozen = malloc(level.batch_count * sizeof(*frozen));
    uint8_t *pairs = calloc(level.texture_count, 1);
    unsigned target_batches = 0, target_pairs = 0, near_helper = 0, boss_room = 0;
    assert(frozen && pairs);
    for (uint32_t i = 0; i < level.batch_count; i++) {
        const LevelBatch *b = &level.batches[i];
        frozen[i] = b->diffuse;
        if (!(b->flags & BATCH_WWB_ICE)) continue;
        assert(!(b->flags & BATCH_BLENDED) && b->center[1] > 24000.0f);
        assert(b->diffuse >= 0 && (uint32_t)b->diffuse + 1 < level.texture_count);
        const LevelTexture *a = &level.textures[b->diffuse], *d = a + 1;
        assert(a->width == d->width && a->height == d->height && a->data && d->data);
        assert(memcmp(a->data, d->data, level_mip_size(a->format, a->width, a->height)) != 0);
        target_pairs += !pairs[b->diffuse];
        const int mboss2 = b->center[1] >= wwb_fights[1].door[0][0] && b->center[1] <= wwb_fights[1].door[1][0];
        pairs[b->diffuse] |= mboss2 ? 1 : 2;
        target_batches++;
        near_helper += fabsf(b->center[1] - wwbp_trigger[0]) < 1000.0f;
        boss_room += b->center[1] > 55000.0f;
    }
    unsigned room_variants = 0;
    for (uint32_t i = 0; i + 1 < level.texture_count; i++) {
        if (!pairs[i]) continue;
        const LevelTexture *dry = &level.textures[i + 1];
        for (uint32_t j = 0; j < i; j++) {
            if (!pairs[j]) continue;
            const LevelTexture *twin = &level.textures[j + 1];
            if (dry->format != twin->format || dry->width != twin->width || dry->height != twin->height ||
                dry->mips != twin->mips || dry->size != twin->size || memcmp(dry->data, twin->data, dry->size)) continue;
            assert((pairs[i] == 1 && (pairs[j] & 2)) || (pairs[j] == 1 && (pairs[i] & 2)));
            const LevelTexture *a = &level.textures[i], *b = &level.textures[j];
            assert(a->format == b->format && a->width == b->width && a->height == b->height &&
                   a->mips == b->mips && a->size == b->size && memcmp(a->data, b->data, a->size));
            room_variants++;
            break;
        }
    }
    assert((room_variants == 0 || room_variants == 6) && target_pairs == 23 + room_variants);
    assert(target_batches > 300 && near_helper && boss_room);
    printf("Water Works: %u thawable texture pairs (%u MBoss2 frost variants)\n", target_pairs, room_variants);
    free(pairs);

    StageDialogue data;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(!stage_dialogue_load(&data, path));
    const int ms8 = dialogue_index(&data, 8), ms9 = dialogue_index(&data, 9);
    assert(ms8 >= 0 && ms9 >= 0 && data.messages[ms8].kind == DIALOGUE_SCRIPTED);
    assert(data.messages[ms9].kind == DIALOGUE_AFTER && data.messages[ms9].after == 8);
    StageDialogueRun run;
    stage_dialogue_reset(&run, &data, NULL, NULL);
    stage_dialogue_skip_start(&run);
    WaterWorks works;
    water_works_reset(&works, 0.0f, -1, -1);
    WaterWorksPyro *pyro = &works.pyro;
    Player p;
    player_init(&p, &level, NULL, 0);
    const int available = wwb_pyro_available(PLAYER_BECK, 1, 1);
    assert(available && !wwb_pyro_available(PLAYER_BECK, 1, 0) && !wwb_pyro_available(PLAYER_BECK, 0, 1));
    assert(!wwb_pyro_available(PLAYER_RAY, 1, 1) && !wwb_pyro_available(PLAYER_CALL, 1, 1));
    wwb_pyro_reset(pyro, 0);
    p.y = wwbp_trigger[0], p.z = wwbp_trigger[1] - 64.0f;
    const float dt = 1.0f / 60.0f;
    wwb_pyro_update(pyro, &p, &level, &run, NULL, 1, dt);
    assert(!pyro->events && pyro->state == WWBP_CHARGING && !stage_dialogue_busy(&run, 8));
    wwb_pyro_reset(pyro, available);
    p.y = wwbp_trigger[0] - 1000.0f;
    wwb_pyro_update(pyro, &p, &level, &run, NULL, 1, dt);
    assert(pyro->state == WWBP_CHARGING && !pyro->events);
    p.y = wwbp_trigger[0];
    wwb_pyro_update(pyro, &p, &level, &run, NULL, 1, dt);
    assert(pyro->state == WWBP_MESSAGE && pyro->events == WWBP_EV_MESSAGE);
    /* Block the dialogue for longer than Delay_1. It is queued, but no open and no blast. */
    for (int f = 0; f < 3 * 60; f++) {
        stage_dialogue_update(&run, NULL, &p, 0, dt);
        wwb_pyro_dialogue(pyro, &run);
        assert(stage_dialogue_busy(&run, 8) && pyro->state == WWBP_MESSAGE && !water_works_saveable(&works));
        wwb_pyro_update(pyro, &p, &level, &run, NULL, 1, dt);
        assert(!pyro->events && !wwb_pyro_melted(pyro));
    }
    stage_dialogue_update(&run, NULL, &p, 1, dt);
    wwb_pyro_dialogue(pyro, &run);
    assert(run.current == ms8 && stage_dialogue_open(&run) && pyro->state == WWBP_WAITING && pyro->t == 0.0f);
    float t = 0.0f, at[6] = {-1, -1, -1, -1, -1, -1}, white = 0.0f;
    float ended8 = -1.0f, opened9 = -1.0f, completed = -1.0f;
    for (int f = 0; f < 20 * 60 && (opened9 < 0.0f || completed < 0.0f); f++) {
        wwb_pyro_update(pyro, &p, &level, &run, NULL, 1, dt);
        stage_dialogue_update(&run, NULL, &p, 1, dt);
        wwb_pyro_dialogue(pyro, &run);
        t += dt;
        if (run.ended_id == 8) ended8 = t;
        if (run.current == ms9 && opened9 < 0.0f) opened9 = t;
        if (pyro->state == WWBP_DONE && completed < 0.0f) completed = t;
        for (int k = 0; k < 6; k++)
            if (pyro->events & (1u << k)) at[k] = t;
        white = fmaxf(white, wwb_pyro_white(pyro));
        assert(water_works_saveable(&works) == (pyro->state == WWBP_DONE));
        wwb_pyro_surface(pyro, &level, &p);
        assert(p.slip_melted == (at[5] >= 0.0f));
        for (uint32_t i = 0; i < level.batch_count; i++)
            assert(level.batches[i].diffuse == frozen[i] + (p.slip_melted && (level.batches[i].flags & BATCH_WWB_ICE)));
    }
    assert(ended8 > 0.0f && opened9 > ended8 && opened9 - ended8 < 2 * dt);
    assert(pyro->state == WWBP_DONE && white > 0.99f && wwb_pyro_white(pyro) < 0.01f);
    assert(at[0] < 0.0f && fabsf(at[1] - WWBP_DELAY) < 0.04f);
    assert(fabsf(at[2] - WWBP_DELAY - WWBP_EXPLOSION) < 0.04f && fabsf(at[3] - WWBP_DELAY - WWBP_BURSTS) < 0.04f);
    assert(fabsf(at[4] - WWBP_DELAY - WWBP_FADE_OUT) < 0.04f && fabsf(at[5] - WWBP_DELAY - WWBP_FADE_IN) < 0.04f);
    assert(fabsf(completed - WWBP_DELAY - WWBP_LENGTH) < 0.04f);
    const uint32_t flags = water_works_save_flags(&works);
    assert(flags == WWB_SAVE_MELTED);
    water_works_load_flags(&works, 0, &level, &p);
    assert(!p.slip_melted && !level.wwb_ice_thawed);
    water_works_load_flags(&works, flags, &level, &p);
    assert(p.slip_melted && level.wwb_ice_thawed && !wwb_pyro_white(pyro));

    /* Activate the authored checkpoint in the player runtime, rather than assuming a Y threshold. */
    int spawn7 = -1;
    for (uint32_t i = 0; i < level.spawn_count; i++)
        if (fabsf(level.spawns[i][1] - 53764.578f) < 0.1f) spawn7 = (int)i;
    assert(spawn7 >= 0);
    player_respawn(&p, &level, (unsigned)spawn7);
    for (int f = 0; f < 10 && p.checkpoint_volume < 0; f++) player_update(&p, &level, NULL, NULL, dt);
    assert(p.checkpoint_volume >= 0 && wwb_pyro_checkpoint_after(&level, &p));
    const int cp7 = p.checkpoint_volume;
    p.y = 0.0f; /* The current pose is deliberately unrelated to the saved checkpoint. */
    water_works_load_flags(&works, 0, &level, &p);
    assert(pyro->state == WWBP_DONE && p.slip_melted && level.wwb_ice_thawed && !pyro->events && !wwb_pyro_white(pyro));
    p.checkpoint_volume = -1;
    assert(wwb_pyro_checkpoint_after(&level, &p));  /* save from an old pause restart, activation box still agrees */
    p.checkpoint[0] = wwbp_trigger[0] + 30.0f;
    assert(!wwb_pyro_checkpoint_after(&level, &p)); /* merely past Trigger_1 is not RestartID 7 */
    water_works_load_flags(&works, 0, &level, &p);
    assert(pyro->state == WWBP_CHARGING && !p.slip_melted && !level.wwb_ice_thawed);
    p.event_count = 1;
    p.events[0].type = PEV_RESPAWN;
    p.y = 56000.0f;
    wwb_pyro_update(pyro, &p, &level, &run, NULL, 1, dt);
    assert(pyro->state == WWBP_CHARGING && !pyro->events);
    p.checkpoint_volume = cp7;
    p.checkpoint[0] = level.spawns[spawn7][1];
    p.dead_time = 0.5f * dt;
    player_update(&p, &level, NULL, NULL, dt);
    assert(player_has_event(&p, PEV_RESPAWN) && p.checkpoint_volume == cp7);
    wwb_pyro_update(pyro, &p, &level, &run, NULL, 1, dt);
    wwb_pyro_surface(pyro, &level, &p);
    assert(p.slip_melted && level.wwb_ice_thawed && !pyro->events && !wwb_pyro_white(pyro));
    assert(!stage_dialogue_busy(&run, 8) && !stage_dialogue_busy(&run, 9));

    wwb_pyro_reset(pyro, 0);
    water_works_load_flags(&works, flags, &level, &p);
    assert(!p.slip_melted && !level.wwb_ice_thawed); /* RestartID and the save flag do not bypass the helper gate. */
    /* Missing message-window art and missing dialogue data both settle without queuing a blast. */
    p.event_count = 0;
    p.y = wwbp_trigger[0];
    p.z = wwbp_trigger[1] - 64.0f;
    for (int show = 0; show <= 1; show++) {
        stage_dialogue_reset(&run, show ? NULL : &data, NULL, NULL);
        wwb_pyro_reset(pyro, 1);
        wwb_pyro_update(pyro, &p, &level, &run, NULL, show, dt);
        wwb_pyro_dialogue(pyro, &run);
        wwb_pyro_surface(pyro, &level, &p);
        assert(pyro->state == WWBP_DONE && p.slip_melted && level.wwb_ice_thawed && water_works_saveable(&works));
        assert(!(pyro->events & WWBP_EV_BLAST) && !wwb_pyro_white(pyro) && !stage_dialogue_busy(&run, 8));
    }
    printf("Water Works second Pyrogen cameo: %u thawable batches, MS0008 success delay, and RestartID 7 restore\n",
           target_batches);
    free(frozen);
    stage_dialogue_free(&data);
    player_free(&p);
    level_free(&level);
}

static void mine_footholds(const char *directory) {
    char path[1024], error[256];
    Level level;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    OilPlatform platforms;
    snprintf(path, sizeof(path), "%s/footholds.bin", directory);
    assert(oil_platform_load(&platforms, &level, path));
    assert(platforms.foothold_count == 7 && platforms.puddle_count == 0 && platforms.block_count == 0);
    assert(level_mover_find(&level, "MN9Gm01Pawn_0") >= 0);
    static const char *const names[7] = {"MN9Gm01Pawn_10", "MN9Gm01Pawn_11", "MN9Gm01Pawn_12",
        "MN9Gm01Pawn_13", "MN9Gm01Pawn_14", "MN9Gm01Pawn_8", "MN9Gm01Pawn_9"};
    static const float lengths[7] = {4.25f, 2.5f, 2.5f, 2.5f, 2.0f, 2.5f, 1.0f};
    static const float end_y[7] = {-1024.00586f, -260.01758f, -0.029296875f, -0.005859f,
        -0.0322265625f, -260.01758f, 240.99609f};
    static const float end_z[7] = {-0.00048828125f, 0, -256, -273.00390625f, -262.021484375f, 0, -0.003906f};
    for (unsigned index = 0; index < platforms.foothold_count; index++) {
        const OilFoothold *platform = &platforms.footholds[index];
        assert(platform->mover == level_mover_find(&level, names[index]));
        assert(platform->mover >= 0 && level.movers[platform->mover].batch_count > 0);
        assert(level.movers[platform->mover].segment_count > 0);
        assert(platform->length == lengths[index] && !platform->looping);
        assert(platform->initial_paused == (index != 4 && index != 6));
        assert(platform->hold == ((index == 4 || index == 6) ? 0.75f : 0));
        assert(fabsf(oil_key_curve(platform, platform->length, 1) - end_y[index]) < 0.001f);
        assert(fabsf(oil_key_curve(platform, platform->length, 2) - end_z[index]) < 0.001f);
    }
    oil_platform_reset(&platforms, &level);
    Player player;
    player_init(&player, &level, NULL, 0);
    const int support = platforms.footholds[6].mover;
    const LevelMover *mover = &level.movers[support];
    float top = -1e30f, center = 0;
    for (unsigned index = 0; index < mover->segment_count; index++) {
        const float *segment = mover->segments[index];
        if (fabsf(segment[1] - segment[3]) > 0.01f || fabsf(segment[0] - segment[2]) < 68 || segment[1] <= top)
            continue;
        top = segment[1];
        center = (segment[0] + segment[2]) * 0.5f;
    }
    assert(top > -1e20f);
    player.y = center;
    player.z = top;
    player.grounded = 1;
    assert(highway_support_mover(&player, &level) == support);
    oil_platform_update(&platforms, &level, &player, 0.1f);
    assert(fabsf(player.y - center - level.mover_state[support].offset[1]) < 0.01f);
    assert(fabsf(player.z - top - level.mover_state[support].offset[2]) < 0.01f);
    oil_platform_reset(&platforms, &level);
    player.y = 0;
    player.grounded = 0;
    for (int frame = 0; frame < 30; frame++) oil_platform_update(&platforms, &level, &player, 1.0f / 60);
    for (unsigned index = 0; index < platforms.foothold_count; index++) {
        OilFoothold *platform = &platforms.footholds[index];
        const LevelMoverState *state = &level.mover_state[platform->mover];
        if (platform->initial_paused) assert(platform->time == 0 && state->offset[1] == 0 && state->offset[2] == 0);
        else assert(platform->time > 0 && (fabsf(state->offset[1]) > 1 || fabsf(state->offset[2]) > 1));
        platform->paused = 0;
    }
    for (int frame = 0; frame < 300; frame++) oil_platform_update(&platforms, &level, &player, 1.0f / 60);
    assert(platforms.footholds[0].reverse);
    oil_platform_reset(&platforms, &level);
    for (unsigned index = 0; index < platforms.foothold_count; index++) {
        const OilFoothold *platform = &platforms.footholds[index];
        assert(platform->time == 0 && platform->wait == 0 && !platform->reverse);
        assert(platform->paused == platform->initial_paused);
        assert(level.mover_state[platform->mover].offset[1] == 0 && level.mover_state[platform->mover].offset[2] == 0);
    }
    player_free(&player);
    level_free(&level);
}

static void mine_effects(const char *directory, const char *common_path) {
    char path[1024], error[256];
    EffectLibrary library;
    assert(effects_load(&library, common_path, error, sizeof(error)) == 0);
    const int wood = effects_find(&library, "crate_break");
    const unsigned common_count = library.system_count;
    snprintf(path, sizeof(path), "%s/effects.bin", directory);
    assert(effects_append(&library, path, error, sizeof(error)) == 0);
    /* Older exports have the other 19 systems but not the Gm49 warning. Require it with the deep pillar asset. */
    snprintf(path, sizeof(path), "%s/cut4.bin", directory);
    FILE *deep = fopen(path, "rb");
    const int omen = effects_find(&library, "bs04_excavator_omen");
    if (deep) {
        fclose(deep);
        assert(omen >= (int)common_count && library.systems[omen].count == 2);
    }
    assert(library.system_count == common_count + 19 + (omen >= 0) && effects_find(&library, "crate_break") == wood);
    assert(effects_find(&library, "bs04_landing") >= (int)common_count && effects_find(&library, "bs04_rockfall_omen") >= 0);
    static const char *const enemy_fx[] = {"zk19_dig", "zk20_muzzle", "zk20_stone", "zk20_stone_break",
                                           "zk21_explosion", "zk21_omen"};
    for (int i = 0; i < 6; i++) assert(effects_find(&library, enemy_fx[i]) >= (int)common_count);
    AudioBank stage_bank, common_bank = {0};
    snprintf(path, sizeof(path), "%s/audio.bin", directory);
    assert(audio_load(&stage_bank, path, error, sizeof(error)) == 0);
    CrateFx effects;
    crate_fx_init(&effects, &library, &common_bank);
    crate_fx_rocks(&effects, &library, &stage_bank);
    assert(effects.cue_gravel >= 0 && effects.cue_block >= 0 && effects.cue_gravel != effects.cue_block);
    /* the route machines' loops and the last drill's crash */
    assert(audio_find_cue(&stage_bank, "gm23_mining") >= 0 && audio_find_cue(&stage_bank, "gm25_mining") >= 0 &&
           audio_find_cue(&stage_bank, "gm23_wall_crash") >= 0);
    /* the Mine enemies' sounds (src/enemy_fx.h) */
    static const char *const enemy_cues[] = {"zk19_dig", "zk19_out", "zk20_herald", "zk20_shot", "zk20_break",
                                             "zk21_move", "zk21_herald", "zk21_bomb"};
    for (int i = 0; i < 8; i++) assert(audio_find_cue(&stage_bank, enemy_cues[i]) >= 0);
    /* the machines' ShakeSoundCue and the start scene's cutter / blast */
    assert(audio_find_cue(&stage_bank, "gm23_shake") >= 0 && audio_find_cue(&stage_bank, "gm23_cutter_stop") >= 0 &&
           audio_find_cue(&stage_bank, "gm23_explode") >= 0);
    /* Battalion's lines (SubSeq_Bs05_Help_0 / _1 behind IsStageCleared(MilitaryBase) True) wait for that branch */
    StageDialogue dlg;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(stage_dialogue_load(&dlg, path) == 0);
    for (int i = 0; i < dlg.message_count; i++) {
        const int id = dlg.messages[i].id, bat = (id >= 9 && id <= 11) || (id >= 14 && id <= 16);
        assert(!!(dlg.messages[i].flags & DIALOGUE_MILITARYBASE) == bat);
    }
    {  /* Battalion's help scenes (src/mine_battalion.h) trigger them */
        StageDialogueRun run;
        stage_dialogue_reset(&run, &dlg, NULL, NULL);
        const DialogueMessage *fire = &dlg.messages[dialogue_index(&dlg, 15)];
        assert(fire->kind == DIALOGUE_SCRIPTED && !dialogue_allowed(&run, fire));
        run.conditions = DIALOGUE_MILITARYBASE;
        assert(dialogue_allowed(&run, fire) && dialogue_allowed(&run, &dlg.messages[dialogue_index(&dlg, 16)]) &&
               dialogue_allowed(&run, &dlg.messages[dialogue_index(&dlg, 10)]));
    }
    {  /* SubSeq_BossBattleStartScene: MS0017 after the drill catch, MS0020 after the ground beat, MS0021 with the
          card, MS0022 at the field change */
        const DialogueMessage *m17 = &dlg.messages[dialogue_index(&dlg, 17)];
        assert(m17->kind == DIALOGUE_BOSS && fabsf(m17->delay - 6.8f) < 1e-3f);
        assert(dialogue_index(&dlg, 20) >= 0 && dialogue_index(&dlg, 21) >= 0 && dialogue_index(&dlg, 22) >= 0);
        const DialogueMessage *m20 = &dlg.messages[dialogue_index(&dlg, 20)];
        assert(m20->kind == DIALOGUE_AFTER && m20->after == 18 && fabsf(m20->delay - 3.6f) < 1e-3f && m20->boss &&
               !m20->flags);
        assert(dlg.messages[dialogue_index(&dlg, 21)].kind == DIALOGUE_SCRIPTED);
        assert(dlg.messages[dialogue_index(&dlg, 22)].kind == DIALOGUE_COMBAT);
    }
    stage_dialogue_free(&dlg);
    static EffectWorld world;
    static Crates crates;
    static FxVertex vertices[32768];
    FxDraw draws[64];
    const float camera[3] = {3000, 0, 96}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    for (int kind = 0; kind < 3; kind++) {
        assert(effects.sys_rock[kind] >= (int)common_count && effects.sys_rock[kind] != wood);
        memset(&crates, 0, sizeof(crates));
        crates.count = 1;
        crates.kinds[0].flags = CRATE_ROCK | (kind == 1 ? CRATE_BEDROCK : kind == 2 ? CRATE_MACHINE_ONLY : 0);
        crates.event_count = 1;
        crates.events[0] = (CrateEvent){.type=CEV_BREAK, .crate=0, .pos={0, 150, 96}};
        fx_world_init(&world, &library);
        crate_fx_update(&effects, &world, NULL, &crates, NULL);
        assert(world.inst[0].alive && world.inst[0].system == effects.sys_rock[kind]);
        assert(!memcmp(world.inst[0].origin, crates.events[0].pos, sizeof(camera)));
        fx_update(&world, 1.0f / 30);
        uint32_t count = 0;
        assert(fx_build(&world, camera, right, up, vertices, 32768, draws, 64, &count) > 0 && count > 0);
    }
    audio_free(&stage_bank);
    effects_free(&library);
}

/* Plays the after-middle-boss demo with every message closing 2 s after it opens; returns the opened ids. */
static unsigned radio_event_run(RadioEvent *event, int rate, float skip_at, int opened[16]) {
    unsigned count = 0;
    int pending = -1;
    float pending_t = 0;
    radio_event_reset(event);
    radio_event_start(event);
    for (int frame = 0; frame < rate * 90; frame++) {
        int visible = 0;
        for (int index = 0; index < RADIO_EVENT_ACTORS; index++) visible |= event->actors[index].visible;
        if (event->ended && !visible) break;
        const float dt = 1.0f / rate;
        int ended = -1;
        if (pending >= 0 && (pending_t -= dt) <= 0) ended = pending, pending = -1;
        radio_event_update(event, ended, dt);
        if (skip_at > 0 && frame == (int)(skip_at * rate)) radio_event_skip(event);
        if (event->dialogue_id >= 0) {
            assert(count < 16);
            opened[count++] = event->dialogue_id;
            if (!event->skipping) pending = event->dialogue_id, pending_t = 2;
            event->dialogue_id = -1;
        }
        if (event->skipping) pending = -1;
        for (int index = 0; index < RADIO_EVENT_ACTORS; index++)
            for (int axis = 0; axis < 3; axis++) assert(isfinite(event->actors[index].pos[axis]));
        float model[12];
        unsigned type;
        for (int index = 0; index < RADIO_EVENT_ACTORS; index++) {
            const float (*skin)[12] = radio_event_actor(event, index, &type, model);
            if (!skin) continue;
            for (int k = 0; k < 12; k++) assert(isfinite(model[k]) && isfinite(skin[0][k]));
        }
    }
    return count;
}

static void check_shell_mesh(const EffectLibrary *library, int system, int animated) {
    assert(system >= 0 && library->systems[system].count);
    const FxSystem *shell = &library->systems[system];
    int ramps = 0;
    for (unsigned i = 0; i < shell->count; i++) {
        const FxEmitter *e = &library->emitters[shell->first + i];
        if (!(e->flags & FXF_SHELL_FRESNEL)) continue;
        assert(e->blend == FX_BLEND_OPAQUE && e->mesh >= 0 && e->texture >= 0);
        const FxMesh *mesh = &library->meshes[e->mesh];
        assert(mesh->basis && mesh->index_count > 12);
        float lo[3] = {0}, hi[3] = {0};
        for (unsigned v = 0; v < mesh->vertex_count; v++)
            for (int j = 0; j < 3; j++) {
                lo[j] = fminf(lo[j], mesh->vertices[5 * v + j]);
                hi[j] = fmaxf(hi[j], mesh->vertices[5 * v + j]);
            }
        for (int j = 0; j < 3; j++) assert(hi[j] - lo[j] > .5f);
        ramps |= e->sub_h * e->sub_v > 1 ? 2 : 1;
    }
    assert(ramps & 2);
    if (animated) assert(ramps & 1);  /* Aviator has separate launch and sustain emitters. */
    static EffectWorld world;
    static FxVertex vertices[32768];
    FxDraw draws[16];
    const float origin[3] = {0, 0, 0}, eye[3] = {900, 0, 0}, right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    fx_world_init(&world, library);
    assert(fx_spawn(&world, system, origin) >= 0);
    int drawn = 0;
    for (int frame = 0; frame < 60 && !drawn; frame++) {
        fx_update(&world, 1.0f / 120);
        uint32_t count;
        const uint32_t batches = fx_build(&world, eye, right, up, vertices, 32768, draws, 16, &count);
        for (unsigned b = 0; b < batches; b++) {
            if (draws[b].blend != FX_BLEND_OPAQUE || draws[b].count <= 12) continue;
            const FxVertex *v = vertices + draws[b].first;
            for (uint32_t i = 1; i < draws[b].count; i++)
                drawn |= fabsf(v[i].uv[0] - v[0].uv[0]) > .01f;
        }
    }
    assert(drawn);
}

/* Aviator's JetEffect/ContrailEffect/WindEffect and the drones' boost jets follow their sockets and script states. */
static void radio_aviator_special(const char *path, const char *effects_path) {
    Character body;
    EffectLibrary library;
    char error[256];
    assert(!character_load(&body, path, error, sizeof(error)));
    assert(!effects_load(&library, effects_path, error, sizeof(error)));
    const int shell = effects_find(&library, "bs06_sweep_shell");
    check_shell_mesh(&library, effects_find(&library, "enemy_bullet"), 0);
    check_shell_mesh(&library, shell, 1);
    const float arena[4] = {-1100, 0, 1100, 4500};
    static BossBs05 boss;
    static Enemies enemies;
    static EffectWorld world;
    static Level level;
    const AudioBank bank = {0};
    for (int hz = 30; hz <= 120; hz *= 2) {
        bs05_init(&boss, 0, arena, 0, NULL);
        boss.d6.model = &body;
        boss.d6.camera[1] = -60;
        boss.d6.camera[2] = 780;
        memset(&enemies, 0, sizeof(enemies));
        Player player = {.y = 850, .z = 130, .health = 20, .previous_y = 850, .previous_z = 130};
        EnemyFx feedback;
        fx_world_init(&world, &library);
        enemy_fx_init(&feedback, &library, &bank);
        bs05_state(&boss, BS06_STAY);
        bs06_normal_update(&boss, &enemies, BS06_HEALTH / 2, .2f);
        assert(boss.state == BS06_SWEEP_HERALD && boss.d6.half_health_started);
        int frames[BS06_KAMIKAZE_TACKLE - BS06_SWEEP_HERALD + 1] = {0};
        int stationary = 0, tracking = 0, rendered = 0, rise = 0, square_spread = 0;
        float lowest_turn = 0, highest_turn = 0;
        const float dt = 1.0f / hz;
        for (int frame = 0; frame < 12 * hz && boss.state != BS06_STAY; frame++) {
            const int state = boss.state;
            const char *clip;
            float t, m[12];
            int loop;
            assert(bs06_pose(&boss, &clip, &t, &loop, m) && character_clip(&body, clip) >= 0);
            if (state >= BS06_SWEEP_HERALD && state <= BS06_KAMIKAZE_TACKLE) frames[state - BS06_SWEEP_HERALD]++;
            if (state <= BS06_SWEEP_STAY) assert(!strcmp(clip, "Bs06_SPAttackBase"));
            if (state == BS06_SWEEP_WINDUP) assert(!strcmp(clip, "Bs06_SPAutoshootHerald") && !loop);
            if (state == BS06_KAMIKAZE_HERALD) assert(!strcmp(clip, "Bs06_SPAttackChange") && !loop);
            if (state == BS06_KAMIKAZE_RISE) {
                rise++;
                assert(!strcmp(clip, "Bs06_SPAttackDash") && t > 0 && !loop);
            }
            const float y = boss.y, yaw = boss.d6.tackle_yaw;
            bs06_advanced_update(&boss, &player, &enemies, dt);
            const int shots = (int)boss.d6.shots_pending;
            boss.d6.shots_pending = 0;
            if (state == BS06_SWEEP_FOLLOW) {
                assert(boss.y == y);
                stationary += shots;
            } else if (state == BS06_SWEEP_TRACK) tracking += shots;
            else assert(!shots);
            if (shots) {
                assert(shots == 2 && boss.d6.sweep_pose_t < dt + 1e-5f);
                if (boss.state == BS06_SWEEP_FOLLOW || boss.state == BS06_SWEEP_TRACK) {
                    assert(bs06_pose(&boss, &clip, &t, &loop, m));
                    assert(!strcmp(clip, "Bs06_SPAutoshootDischarge") && !loop && t < dt + 1e-5f);
                }
            }
            if (state == BS06_KAMIKAZE_TACKLE) {
                const float turn = boss.d6.tackle_yaw - yaw;
                lowest_turn = fminf(lowest_turn, turn);
                highest_turn = fmaxf(highest_turn, turn);
                assert(fabsf(turn) <= .5236f * dt + 1e-6f);
            } else if (state == BS06_KAMIKAZE_RISE) assert(boss.d6.tackle_yaw == yaw);
            enemies_update(&enemies, &player, &level, &player.grid, dt);
            enemy_fx_update(&feedback, &world, NULL, &enemies);
            fx_update(&world, dt);
            for (int i = 0; i < ENEMY_MAX_BULLETS; i++) {
                const EnemyBullet *bullet = &enemies.bullets[i];
                if (!bullet->active) continue;
                assert(bullet->fx_kind == BULLET_FX_BS06_SWEEP && bullet->depth_leg == 2 && bullet->vx < -3990);
                square_spread |= hypotf(bullet->vy, bullet->vz) > 102;
                assert(fx_alive(&world, feedback.bullets[i]));
                const FxInstance *fx = &world.inst[feedback.bullets[i] & 255];
                assert(fx->system == shell);
                if (bullet->pos[0] < -250 && bullet->pos[0] > -1700)
                    for (unsigned j = 0; j < library.systems[shell].count; j++) rendered |= fx->em[j].count > 0;
            }
        }
        assert(abs(frames[BS06_SWEEP_STAY - BS06_SWEEP_HERALD] - hz) <= 1);
        assert(abs(frames[BS06_SWEEP_WINDUP - BS06_SWEEP_HERALD] - (int)(.4f * hz)) <= 1);
        assert(frames[BS06_SWEEP_FOLLOW - BS06_SWEEP_HERALD] == hz);
        assert(frames[BS06_SWEEP_TRACK - BS06_SWEEP_HERALD] == 3 * hz);
        assert(boss.state == BS06_STAY && stationary == 20 && tracking == 60 && rendered && rise && square_spread);
        assert(lowest_turn < 0 || highest_turn > 0);
        bs06_normal_update(&boss, &enemies, BS06_HEALTH / 2, .2f);
        assert(boss.action == BS06_BOMB_DROP && boss.state == BS06_BOMB_HERALD);
        assert(bs06_next_action(&boss, BS06_HEALTH / 2) == BS06_LOCATION_HUNT);
    }
    Camera camera = {0};
    boss.d6.camera_pitch = 0;
    for (int state = BS06_SWEEP_STAY; state <= BS06_SWEEP_TRACK; state++) {
        bs05_state(&boss, state);
        for (int frame = 0; frame < 60; frame++)
            arena_boss_camera(STAGE_RADIO_TOWER, &boss, 1.0f / 60, &camera);
        assert(camera.pitch < -4.9f * .017453293f);
    }
    const float sweep_pitch = camera.pitch;
    const int kamikaze[] = {BS06_KAMIKAZE_HERALD, BS06_KAMIKAZE_TACKLE, BS06_KAMIKAZE_RISE};
    for (unsigned i = 0; i < sizeof(kamikaze) / sizeof(*kamikaze); i++) {
        bs05_state(&boss, kamikaze[i]);
        arena_boss_camera(STAGE_RADIO_TOWER, &boss, .25f, &camera);
        assert(camera.pitch == sweep_pitch);
    }
    bs05_state(&boss, BS06_KAMIKAZE_RISE);
    boss.d6.x = 0;
    Player player = {0};
    player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
        .previous_y = boss.y - 100, .previous_z = boss.z + 78, .pos = {0, boss.y, boss.z + 78}};
    bs06_combat_damage(&boss, &player);
    assert(player.shots[0].refracted && boss.weaken == 0 && boss.d6.reflect_count == 1);
    assert(bs06_shielded(&boss));
    player = (Player){.y = boss.y, .z = boss.z, .health = 20};
    boss.d6.previous[0] = 0;
    int health = BS06_HEALTH / 2;
    bs06_combat(&boss, &player, &health, 0);
    assert(player.health == 16);
    bs05_state(&boss, BS06_KAMIKAZE_TACKLE);
    player = (Player){.y = boss.y, .z = boss.z, .health = 20};
    bs06_combat(&boss, &player, &health, 0);
    assert(player.health == 12);
    bs05_state(&boss, BS06_STAY);
    assert(!bs06_shielded(&boss));
    effects_free(&library);
    character_free(&body);
    fprintf(stderr, "Aviator's half-health sequence, volley FX, yaw and shield pass at 30/60/120 Hz\n");
}

static void radio_aviator_bombs(const char *path) {
    Character model;
    char error[256];
    assert(!character_load(&model, path, error, sizeof(error)));
    assert(model.bone_count <= 128 && model.normals && !model.unlit);
    const float identity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    float skin[128][12];
    for (unsigned bone = 0; bone < model.bone_count; bone++) memcpy(skin[bone], identity, sizeof(identity));
    LevelVertex *verts = malloc(3 * model.vertex_count * sizeof(*verts));
    assert(verts);
    character_skin(&model, (const float (*)[12])skin, identity, NULL, verts);  /* event's model-space pose */
    static BossBs05 boss;
    Player player = {.y = 1200, .z = 400};
    boss.facing = 1;
    bs06_spawn_bomb(&boss, 100);
    boss.facing = -1;
    bs06_spawn_bomb(&boss, -100);
    float transform[12];
    for (unsigned i = 0; i < 2; i++) {
        assert(bs06_bomb_model(&boss, i, transform));
        assert(transform[0] == (i ? -2 : 2) && transform[5] == 0 && transform[8] == 2);
    }
    bs06_bombs_update(&boss, &player, .25f);
    const float eye[3] = {-1200, 50, 900};
    for (unsigned i = 0; i < 2; i++) {
        assert(bs06_bomb_model(&boss, i, transform));
        assert(fabsf(boss.d6.bombs[i].pitch + .130899694f) < 1e-5f);  /* -7.5 degrees after .25 seconds */
        assert(transform[5] < -.25f && transform[8] > 1.98f && transform[11] < 595);
        assert(i ? transform[7] < -.25f : transform[7] > .25f);
        LevelVertex *out = verts + (i + 1) * model.vertex_count;
        character_skin(&model, (const float (*)[12])skin, transform, eye, out);
        float min_nl = 1, max_nl = 0, min_nv = 1, max_nv = 0;
        for (unsigned v = 0; v < model.vertex_count; v++) {
            min_nl = fminf(min_nl, out[v].uv1[0]);
            max_nl = fmaxf(max_nl, out[v].uv1[0]);
            min_nv = fminf(min_nv, out[v].uv1[1]);
            max_nv = fmaxf(max_nv, out[v].uv1[1]);
            assert(verts[v].uv1[0] == .5f && verts[v].uv1[1] == .5f);
        }
        assert(max_nl - min_nl > .25f && max_nv - min_nv > .25f);
    }
    free(verts);
    character_free(&model);
    for (int kind = 0; kind < 6; kind++) {
        memset(&boss, 0, sizeof(boss));
        boss.state = BS06_BOMB_MOVE;
        boss.d6.x = 1000;
        player = (Player){.y = -170, .z = 531, .health = 20, .facing = 1};
        bs06_spawn_bomb(&boss, 0);
        Bs06Bomb *bomb = &boss.d6.bombs[0];
        Shot *shot = &player.shots[0];
        *shot = (Shot){.active = 1, .swept = 1, .life = 1, .dir = 1, .vel = {2400, 0},
                       .previous_y = -80, .previous_z = bomb->z, .pos = {0, -15, bomb->z}};
        switch (kind) {
        case 0: shot->kind = SHOT_BUSTER; break;
        case 1: case 2:
            shot->kind = SHOT_RICOCHET;
            if (kind == 2) boss.d6.drones[0] = (Bs06Camera){.active = 1, .y = -300, .z = bomb->z};
            break;
        case 3: shot->kind = SHOT_BIT; break;
        case 4: shot->kind = SHOT_FREEZE; break;
        case 5:
            shot->active = 0;
            player.weapon = PLAYER_WEAPON_BRANDISH;
            player.attack.state = ATTACK_SLASH;
            break;
        }
        bs06_ricochet_targets(&boss, &player);
        bs06_combat_damage(&boss, &player);
        if (kind == 3) {
            assert(bomb->active && shot->stuck == -BS06_TARGET_BOMB - 2);
            shot->retarget = 1;
            bs06_combat_damage(&boss, &player);
            assert(bomb->active && bomb->damage == 4);
            shot->boss_hit = 0;
            bs06_combat_damage(&boss, &player);
        }
        assert(!bomb->active && boss.d6.bomb_break_count == 1 && boss.d6.explosion_count == 0);
        if (kind == 1) assert(shot->vel[0] == 2400 && shot->retarget == 0);
        if (kind == 2) assert(shot->vel[0] < -2300 && shot->retarget == 0);
        assert(player.boss_target_count == (kind == 2));
        bs06_bombs_update(&boss, &player, 2);
        assert(boss.d6.explosion_count == 0 && player.health == 20);
    }
    fprintf(stderr, "Aviator's bomb pitch, lighting and shot-down behavior pass\n");
}

static void radio_aviator_jets(const char *directory, const char *assets, const EffectLibrary *library) {
    char path[512], error[256];
    static Level level;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(!level_load(&level, path, error, sizeof(error)));
    static Character body, drone_model;
    snprintf(path, sizeof(path), "%s/bs06.bin", assets);
    assert(!character_load(&body, path, error, sizeof(error)));
    snprintf(path, sizeof(path), "%s/bs06cam.bin", assets);
    assert(!character_load(&drone_model, path, error, sizeof(error)));
    for (int name = 0; name < 4; name++) {
        static const char *const systems[4] = {"bs06_jet", "bs06_contrail", "bs06_remiges", "bs06_drone_jet"};
        assert(effects_find(library, systems[name]) >= 0);
    }
    const int contrail = effects_find(library, "bs06_contrail");
    const FxEmitter *trail_emitter = &library->emitters[library->systems[contrail].first];
    assert(trail_emitter->flags & FXF_SPAWN_PER_UNIT);
    assert(fabsf(trail_emitter->scroll - 5.0f / 25) < 1e-5f);
    /* Every placed emitter plays (the floating platforms' Gm15_vernier, the arena's Gm30_Strongwind_boss), except the
       kill room's BSend_space backdrops. */
    for (uint32_t index = 0; index < level.emitter_count; index++) {
        char name[33] = {0};
        memcpy(name, level.emitters[index].system, 32);
        if (!strstr(name, "BSend_space")) assert(effects_find(library, name) >= 0);
    }
    Player player;
    player_init(&player, &level, NULL, 0);
    static BossBs05 boss;
    static EffectWorld world;
    fx_world_init(&world, library);
    bs06_init_stage(&boss, &player.grid, &level, NULL);
    boss.d6.model = &body;
    boss.d6.camera_model = &drone_model;
    boss.z = boss.arena[1] + 600;
    /* The shared leave movement has two script cues. Enter each through its real transition, back to back. */
    bs05_state(&boss, BS06_HUNT_STAY);
    bs06_hunt_update(&boss, .75f);
    assert(boss.state == BS06_LEAVE);
    bs06_hunt_update(&boss, .25f - 1.0f / 64);
    bs06_jet_effects(&boss, &world);
    for (int index = 0; index < 6; index++) assert(!fx_active(&world, boss.d6.jet_fx[index]));
    bs06_hunt_update(&boss, 1.0f / 64);
    bs06_jet_effects(&boss, &world);
    for (int index = 0; index < 6; index++) assert(fx_active(&world, boss.d6.jet_fx[index]));
    bs06_hunt_update(&boss, 2);
    assert(boss.state == BS06_STAY);
    boss.d6.damaged_stay = 1;
    bs06_normal_update(&boss, NULL, 100, .25f);
    assert(boss.state == BS06_LEAVE);
    bs06_hunt_update(&boss, 1.0f - 1.0f / 64);
    bs06_jet_effects(&boss, &world);
    for (int index = 0; index < 6; index++) assert(!fx_active(&world, boss.d6.jet_fx[index]));
    bs06_hunt_update(&boss, 1.0f / 64);
    bs06_jet_effects(&boss, &world);
    for (int index = 0; index < 6; index++) assert(fx_active(&world, boss.d6.jet_fx[index]));
    bs05_state(&boss, BS06_STAY);
    bs06_jet_effects(&boss, &world);
    fx_update(&world, 3);
    boss.state = BS06_KAMIKAZE_HERALD;
    bs06_jet_effects(&boss, &world);
    for (int index = 0; index < 6; index++) assert(fx_alive(&world, boss.d6.jet_fx[index]) == (index >= 4));
    bs05_state(&boss, BS06_BOMB_HERALD);
    bs06_jet_effects(&boss, &world);
    fx_update(&world, .05f);
    bs06_bomb_pass(&boss);
    bs06_jet_effects(&boss, &world);
    fx_update(&world, .05f);
    /* The launch reposition does not lay a trail from the herald location to the start of the pass. */
    for (int side = 0; side < 2; side++) assert(world.inst[boss.d6.jet_fx[2 + side] & 255].em[0].count == 0);
    for (int index = 0; index < 6; index++) {
        assert(fx_alive(&world, boss.d6.jet_fx[index]));
        const FxInstance *instance = &world.inst[boss.d6.jet_fx[index] & 255];
        assert(fabsf(instance->origin[1] - boss.y) < 400 && fabsf(instance->origin[2] - boss.z - 78) < 400);
        float length = 0;
        for (int k = 0; k < 3; k++) length += instance->rot[k] * instance->rot[k];
        assert(fabsf(length - 1) < 1e-3f);
    }
    static FxVertex vertices[32768];
    FxDraw draws[32];
    const float right[3] = {0, 1, 0}, up[3] = {0, 0, 1};
    /* Sample the two attacks at their port flight speeds. Both sockets keep the authored distance rate
       and the trail covers the whole sampled path, not only the most recent 96 puffs. */
    for (int kamikaze = 0; kamikaze < 2; kamikaze++) {
        if (kamikaze) {
            bs05_state(&boss, BS06_STAY);
            bs06_jet_effects(&boss, &world);
            fx_update(&world, 3);
            bs05_state(&boss, BS06_KAMIKAZE_TACKLE);
            bs06_jet_effects(&boss, &world);
            fx_update(&world, .05f);
        }
        const float start_y = boss.y;
        const float speed = kamikaze ? 10000 : 2500;
        float distance[2] = {0};
        for (int frame = 0; frame < 24; frame++) {
            boss.state_t += 1 / 60.0f;
            if (kamikaze) boss.d6.tackle_pose_t += 1 / 60.0f;
            boss.y += speed / 60;
            bs06_jet_effects(&boss, &world);
            for (int side = 0; side < 2; side++) {
                const FxInstance *in = &world.inst[boss.d6.jet_fx[2 + side] & 255];
                float d[3];
                for (int k = 0; k < 3; k++) d[k] = in->origin[k] - in->last_origin[k];
                distance[side] += sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            }
            fx_update(&world, 1 / 60.0f);
        }
        unsigned total = 0;
        for (int side = 0; side < 2; side++) {
            const FxInstance *in = &world.inst[boss.d6.jet_fx[2 + side] & 255];
            unsigned count = 0;
            float low = 1e9f, high = -1e9f;
            for (int page = 0; page < FX_MAX_EMITTERS; page++) {
                const FxEmitterState *trail = &in->em[page];
                assert(trail->count <= FX_MAX_PARTICLES);
                count += trail->count;
                for (uint32_t i = 0; i < trail->count; i++) {
                    low = fminf(low, trail->p[i].pos[1]);
                    high = fmaxf(high, trail->p[i].pos[1]);
                }
            }
            const float authored = distance[side] * trail_emitter->scroll;
            /* The package has a small timed rate (4/s) in addition to the distance rate. */
            assert(count > FX_MAX_PARTICLES && count > authored - 1.1f && count < authored + 3);
            assert(high - low > speed * .37f && low < start_y + 300 && high > boss.y - 300);
            total += count;
        }
        const float eye[3] = {boss.plane_x - 1200, boss.y, boss.z};
        unsigned count, trail_draws = 0, trail_vertices = 0;
        const unsigned batches = fx_build(&world, eye, right, up, vertices, 32768, draws, 32, &count);
        for (unsigned i = 0; i < batches; i++) if (draws[i].source_system == (unsigned)contrail + 1) {
            assert(draws[i].lowres);
            trail_draws++;
            trail_vertices += draws[i].count;
        }
        assert(trail_draws == 2 && trail_vertices == total * 6);
    }
    /* At the cap, new puffs still reach both sockets. The same asset spawned without the boss opt-in still thins. */
    const int trail_handles[2] = {boss.d6.jet_fx[2], boss.d6.jet_fx[3]};
    float pos[3] = {boss.plane_x, boss.y, boss.z};
    const int ordinary = fx_spawn(&world, contrail, pos);
    assert(ordinary >= 0);
    bs05_state(&boss, BS06_KAMIKAZE_RISE);
    for (int frame = 0; frame < 12; frame++) {
        boss.d6.tackle_pose_t += 1 / 60.0f;
        boss.y += 10000.0f / 60;
        bs06_jet_effects(&boss, &world);
        pos[1] = boss.y;
        fx_move(&world, ordinary, pos);
        fx_update(&world, 1 / 60.0f);
    }
    for (int side = 0; side < 2; side++) {
        assert(boss.d6.jet_fx[2 + side] == trail_handles[side] && fx_active(&world, trail_handles[side]));
        const FxInstance *in = &world.inst[trail_handles[side] & 255];
        float high = -1e9f;
        for (int page = 0; page < FX_MAX_EMITTERS; page++) {
            assert(in->em[page].count == FX_MAX_PARTICLES);
            for (uint32_t i = 0; i < in->em[page].count; i++) high = fmaxf(high, in->em[page].p[i].pos[1]);
        }
        assert(fabsf(high - in->origin[1]) < 30);
    }
    const FxInstance *regular = &world.inst[ordinary & 255];
    assert(regular->em[0].count > 0 && regular->em[0].count < FX_MAX_PARTICLES);
    for (int page = 1; page < FX_MAX_EMITTERS; page++) assert(!regular->em[page].count);
    fx_kill(&world, ordinary);
    const int stale = boss.d6.jet_fx[0];
    boss.state = BS06_STAY;
    bs06_jet_effects(&boss, &world);
    assert(!fx_active(&world, boss.d6.jet_fx[0]) && (!fx_alive(&world, stale) || !world.inst[stale & 255].active));
    if (fx_alive(&world, stale)) {  /* the fading jet stays on its socket */
        boss.y += 300;
        bs06_jet_effects(&boss, &world);
        assert(boss.d6.jet_fx[0] == stale && fabsf(world.inst[stale & 255].origin[1] - boss.y) < 400);
    }
    for (int frame = 0; frame < 300; frame++) {  /* contrails and remiges fade for ~3 s */
        fx_update(&world, 1 / 60.0f);
        bs06_jet_effects(&boss, &world);
    }
    for (int index = 0; index < 6; index++) assert(boss.d6.jet_fx[index] == -1);
    /* MN9Bs06CameraPawn.StartBoost in StateMove, EndBoost on leave. */
    boss.d6.drones[0] = (Bs06Camera){.active = 1, .state = 2, .facing = 1, .yaw = 1.57079633f,
                                   .y = boss.y, .z = boss.z, .from_y = boss.y};
    bs06_jet_effects(&boss, &world);
    for (int jet = 0; jet < 4; jet++) {
        assert(fx_alive(&world, boss.d6.drone_fx[0][jet]));
        const FxInstance *instance = &world.inst[boss.d6.drone_fx[0][jet] & 255];
        assert(fabsf(instance->origin[1] - boss.y) < 200 && fabsf(instance->origin[2] - boss.z) < 200);
    }
    for (int frame = 0; frame < 20; frame++) {
        fx_update(&world, 1 / 60.0f);
        bs06_jet_effects(&boss, &world);
    }
    bs06_camera_leave(&boss.d6.drones[0]);
    bs06_jet_effects(&boss, &world);
    /* EndBoost: the jets fade out on the leaving drone rather than hanging where it was. */
    for (int frame = 0; frame < 12; frame++) {
        boss.d6.drones[0].z += 25;
        fx_update(&world, 1 / 60.0f);
        bs06_jet_effects(&boss, &world);
    }
    for (int jet = 0; jet < 4; jet++) {
        const int handle = boss.d6.drone_fx[0][jet];
        assert(!fx_active(&world, handle));
        if (fx_alive(&world, handle))
            assert(fabsf(world.inst[handle & 255].origin[2] - boss.d6.drones[0].z) < 200);
    }
    boss.d6.drones[0].active = 0;
    bs06_jet_effects(&boss, &world);
    for (int jet = 0; jet < 4; jet++) assert(boss.d6.drone_fx[0][jet] == -1);
    boss.state = BS06_BOMB_MOVE;
    boss.d6.end_scene = 1;
    bs06_jet_effects(&boss, &world);
    for (int index = 0; index < 6; index++) assert(!fx_active(&world, boss.d6.jet_fx[index]));

    /* Two different clips for the same intro drone, with its particle state preserved across the card. */
    boss.d6.end_scene = 0;
    boss.state = BS05_INTRO;
    boss.intro_t = 0;
    bs06_intro_begin(&boss);
    Bs06Camera *drone = &boss.d6.drones[0];
    bs06_intro_drone(&boss, 1 / 60.0f);
    assert(bs06_camera_pose(&drone_model, drone).clip == character_clip(&drone_model, "Bs06_Camera_DemoStay"));
    bs06_jet_effects(&boss, &world);
    fx_update(&world, .2f);
    boss.d6.intro_phase = BS06_INTRO_POSE;
    bs06_intro_drone(&boss, 1 / 60.0f);
    assert(bs06_camera_pose(&drone_model, drone).clip == character_clip(&drone_model, "Bs06_Camera_Stay"));
    bs06_jet_effects(&boss, &world);
    float age[4];
    int handles[4];
    for (int jet = 0; jet < 4; jet++) {
        handles[jet] = boss.d6.drone_fx[0][jet];
        assert(fx_active(&world, handles[jet]));
        const FxInstance *in = &world.inst[handles[jet] & 255];
        age[jet] = in->age;
        assert(in->paused && in->em[0].count > 0);
    }
    fx_update(&world, 1);
    for (int jet = 0; jet < 4; jet++)
        assert(world.inst[handles[jet] & 255].age == age[jet]);
    boss.intro_t = bs05_card_white(&boss);
    bs06_intro_drone(&boss, 1 / 60.0f);
    bs06_jet_effects(&boss, &world);
    fx_update(&world, .05f);
    for (int jet = 0; jet < 4; jet++)
        assert(!world.inst[handles[jet] & 255].paused && world.inst[handles[jet] & 255].age > age[jet]);

    /* The turn starts at 80%, maintains the easing, and resumes after being shot. */
    boss.state = BS06_STAY;
    for (int difficulty = 0; difficulty < 3; difficulty++) {
        boss.d6.difficulty = difficulty;
        const float turn_at = difficulty ? 3.2f : 4.0f;
        *drone = (Bs06Camera){.active = 1, .state = 2, .facing = 1, .yaw = 1.57079633f,
                            .from_y = bs06_center(&boss) - 974, .z = boss.arena[1] + 211};
        bs06_cameras_step(&boss, turn_at - .125f);
        assert(!drone->turning && drone->yaw == 1.57079633f);
        bs06_cameras_step(&boss, .25f);
        float turning[12];
        assert(bs06_camera_model(&boss, 0, turning));
        assert(drone->turning && drone->sound_events == 2 && drone->yaw > 1.57079633f && drone->yaw < 4.71238898f);
        assert(turning[0] * turning[4] - turning[1] * turning[3] > 1.5f);  /* not a reflection */
        const float y = drone->y, t = drone->timer;
        player.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .swept = 1, .dir = 1,
            .previous_y = y - 120, .previous_z = drone->z, .pos = {boss.plane_x, y, drone->z}};
        bs06_cameras_damage(&boss, &player);
        assert(drone->accumulation > 0 && !bs06_drone_boost(drone));
        const int damage = character_clip(&drone_model, "Bs06_Camera_Damage");
        assert(bs06_camera_pose(&drone_model, drone).clip == damage);
        if (!difficulty) {
            bs06_cameras_step(&boss, character_clip_length(&drone_model, damage) + .01f);
            assert(bs06_camera_pose(&drone_model, drone).clip == character_clip(&drone_model, "Bs06_Camera_Staggers"));
        }
        bs06_cameras_step(&boss, drone->hit_hold - .1f);
        assert(drone->y == y && drone->timer == t && !bs06_drone_boost(drone));
        assert(bs06_camera_pose(&drone_model, drone).clip == character_clip(&drone_model, "Bs06_Camera_Stay"));
        bs06_cameras_step(&boss, .2f);
        assert(drone->turning && drone->y > y && drone->timer > t && bs06_drone_boost(drone));
    }

    const int jet = effects_find(library, "bs06_drone_jet");
    const FxEmitter *emitter = &library->emitters[library->systems[jet].first];
    const LevelTexture *mask = &library->textures[emitter->texture];
    assert(mask->format == TEX_RGBA8);
    unsigned lo = 255, hi = 0;
    for (unsigned i = 0; i < (unsigned)mask->width * mask->height * 4; i += 4) {
        const uint8_t *p = mask->data + i;
        assert(p[0] == p[3] && p[1] == p[3] && p[2] == p[3]);
        if (p[3] < lo) lo = p[3];
        if (p[3] > hi) hi = p[3];
    }
    assert(lo < hi);
    for (int i = 0; i < 4; i++) {
        boss.d6.drones[i] = *drone;
        boss.d6.drones[i].y += i * 120;
    }
    const float eye[3] = {boss.plane_x - 1200, drone->y, drone->z};
    for (int frame = 0; frame < 60; frame++) {
        bs06_jet_effects(&boss, &world);
        fx_update(&world, 1 / 60.0f);
        unsigned count;
        if (frame > 20) {
            const unsigned batches = fx_build(&world, eye, right, up, vertices, 32768, draws, 32, &count);
            assert(batches == 16 && count <= 32768);
            unsigned expected = 0;
            for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++)
                expected += world.inst[boss.d6.drone_fx[i][j] & 255].em[0].count * library->meshes[emitter->mesh].index_count;
            assert(count == expected);
        }
    }
    player_free(&player);
    character_free(&body);
    character_free(&drone_model);
    level_free(&level);
    fprintf(stderr, "Radio Aviator jets, contrails, remiges and drone boosts pass\n");
}

static void radio_tower_event(const char *directory, const char *assets, const char *effects_path) {
    char path[512];
    static RadioEvent event;
    snprintf(path, sizeof(path), "%s/event.bin", directory);
    assert(radio_event_load(&event, path, 0));
    static const unsigned models[RADIO_EVENT_ACTORS] = {
        REM_BS06, REM_ZK03, REM_ZK03, REM_ZK03, REM_ZK03, REM_ZK03, REM_ZK03, REM_BOMB, REM_BOMB, REM_BOMB, REM_BOMB,
        REM_BOMB, REM_BOMB, REM_BOMB, REM_BOMB, REM_BOMB, REM_BOMB, REM_BOMB, REM_BOMB, REM_BS08, REM_BIT, REM_BOMB,
        REM_BOMB, REM_GM01, REM_BS06};
    for (int index = 0; index < RADIO_EVENT_ACTORS; index++) assert(event.models[index] == models[index]);
    assert(fabsf(event.matinees[REI_ENTRY].length - 17) < .01f && event.matinees[REI_ENTRY].groups[0].event_count == 3);
    assert(event.matinees[REI_SHELL_EFF].groups[0].event_count == 6 && event.matinees[REI_BS08_ARRIVE].group_count == 2);
    assert(!strcmp(event.matinees[REI_BS08_ARRIVE].groups[1].name, "MoveFloor"));
    for (int model = 0; model < RADIO_EVENT_MODELS - 1; model++) assert(event.native_rotation[model][1] == -16384);
    for (int index = 0; index < RADIO_EVENT_ACTORS; index++) {
        if (event.models[index] == REM_GM01) continue;
        float matrix[12];
        radio_event_model(&event, index, matrix);
        for (int axis = 0; axis < 3; axis++) {
            float origin = matrix[9 + axis];
            for (int component = 0; component < 3; component++)
                origin -= event.native_origin[event.models[index]][component] * matrix[component * 3 + axis];
            assert(fabsf(origin - event.actors[index].pos[axis]) < .01f);
        }
    }
    static Character characters[RADIO_EVENT_MODELS];
    static const char *const banks[RADIO_EVENT_MODELS] = {"bs06.bin", "zk03.bin", "bs06bomb.bin", "bs08.bin", "bs08bit.bin",
                                                          NULL};
    char error[256];
    for (int model = 0; model < RADIO_EVENT_MODELS; model++) {
        if (banks[model]) snprintf(path, sizeof(path), "%s/%s", assets, banks[model]);
        else snprintf(path, sizeof(path), "%s/gm01.bin", directory);
        assert(character_load(&characters[model], path, error, sizeof(error)) == 0);
    }
    /* Every Matinee clip exists in the bank of each model it animates. */
    static const int clip_models[RADIO_EVENT_MATINEES] = {
        REM_BS06, REM_BS06, REM_ZK03, REM_ZK03, REM_ZK03, REM_ZK03, REM_BS06, -1, -1, -1, -1, -1, -1, REM_BS08, REM_BIT,
        REM_BIT, -1, -1, REM_BS08, REM_BS08, -1, REM_BS06, REM_BS06, REM_BIT, REM_BS06};
    for (int matinee = 0; matinee < RADIO_EVENT_MATINEES; matinee++) {
        if (clip_models[matinee] < 0) continue;
        const RadioEventGroup *group = &event.matinees[matinee].groups[0];
        for (unsigned key = 0; key < group->anim_count; key++)
            if (!strstr(group->anims[key].clip, "ropeller")) assert(character_clip(&characters[clip_models[matinee]],
                                                                                   group->anims[key].clip) >= 0);
    }
    EffectLibrary library = {0};
    assert(effects_load(&library, effects_path, error, sizeof(error)) == 0);
    static const char *const systems[] = {"bs06_jet", "bs06_remiges", "zk22_missile", "bs08_shell_omen", "bs08_shell",
                                          "gm31_crash", "gm01_vernier", "explode", "Gm30_Strongwind4"};
    for (unsigned system = 0; system < sizeof(systems) / sizeof(systems[0]); system++)
        assert(effects_find(&library, systems[system]) >= 0);
    radio_aviator_jets(directory, assets, &library);
    {
        static Level wind_level;
        snprintf(path, sizeof(path), "%s/level.bin", directory);
        assert(level_load(&wind_level, path, error, sizeof(error)) == 0);
        const int system = effects_find(&library, "Gm30_Strongwind4");
        const FxEmitter *emitter = &library.emitters[library.systems[system].first];
        assert(emitter->blend == FX_BLEND_ADDITIVE && emitter->texture >= 0);
        const LevelTexture *texture = &library.textures[emitter->texture];
        unsigned nonzero = 0;
        for (unsigned texel = 0; texel < texture->width * texture->height; texel++)
            nonzero += texture->data[texel * 4] > 0;
        assert(nonzero > 0);
        static EffectWorld wind_world;
        fx_world_init(&wind_world, &library);
        unsigned directions[3] = {0};
        for (unsigned index = 0; index < wind_level.emitter_count; index++) {
            const LevelEmitter *placed = &wind_level.emitters[index];
            if (strcmp(placed->system, "Gm30_Strongwind4")) continue;
            assert(wind_level.emitter_rotation);
            const float *rotation = wind_level.emitter_rotation[index];
            const int handle = fx_spawn(&wind_world, system, placed->pos);
            assert(handle >= 0);
            fx_set_orientation(&wind_world, handle, rotation[0], rotation[1], rotation[2]);
            fx_warm(&wind_world, handle, 2);
            const FxInstance *instance = &wind_world.inst[handle & 255];
            assert(instance->em[0].count > 0);
            const float *velocity = instance->em[0].p[0].vel;
            const int axis = rotation[2] == 0 ? 2 : 1;
            const float world_velocity = velocity[0] * instance->rot[axis] + velocity[1] * instance->rot[3 + axis] +
                velocity[2] * instance->rot[6 + axis];
            assert(rotation[2] < 0 ? world_velocity < -3000 : world_velocity > 3000);
            directions[rotation[2] == 0 ? 2 : rotation[2] < 0 ? 0 : 1]++;
            fx_kill(&wind_world, handle);
            Level placed_wind = {.emitters = placed, .emitter_count = 1,
                                  .emitter_rotation = &wind_level.emitter_rotation[index]};
            AmbientFx ambient;
            ambient_fx_init(&ambient, &placed_wind, &library);
            Camera camera = {.pos = {placed->pos[0] - 960, placed->pos[1], placed->pos[2]}};
            View view;
            camera_view(&camera, &view);
            static RadioMiddleScene carrier;
            RadioTower route = {0};
            for (int phase = 0; phase < 4; phase++) {
                carrier.active = phase == 1 || phase == 2;
                route.middle_exiting = phase >= 2;
                route.middle_exited = phase == 3;
                if (radio_middle_suppress_ambient(&carrier, &route)) ambient_fx_stop(&ambient, &wind_world);
                else ambient_fx_update(&ambient, &wind_world, &placed_wind, &view, &camera);
                assert(ambient.running == (phase != 1));
                static FxVertex wind_vertices[4096];
                FxDraw wind_draws[32];
                uint32_t vertex_count = 0;
                fx_build(&wind_world, camera.pos, view.right, view.up, wind_vertices, 4096, wind_draws, 32,
                          &vertex_count);
                assert((vertex_count > 0) == (phase != 1));
            }
            ambient_fx_stop(&ambient, &wind_world);
        }
        assert(directions[0] == 3 && directions[1] == 3 && directions[2] == 2);
        /* The settled return-landing camera sits inside Emitter_4's films; sprite corners all lie off screen, so
           measure projected coverage. */
        Camera landing_camera = {.pos = {-2100, -606, 41215}, .pitch = PLAY_CAMERA_PITCH};
        View landing_view;
        camera_view(&landing_camera, &landing_view);
        unsigned landing_emitter = 0;
        while (landing_emitter < wind_level.emitter_count &&
               (strcmp(wind_level.emitters[landing_emitter].system, "Gm30_Strongwind4") ||
                wind_level.emitters[landing_emitter].pos[1] != 3584)) landing_emitter++;
        assert(landing_emitter < wind_level.emitter_count);
        const float *landing_rotation = wind_level.emitter_rotation[landing_emitter];
        const int landing_wind = fx_spawn(&wind_world, system, wind_level.emitters[landing_emitter].pos);
        fx_set_orientation(&wind_world, landing_wind, landing_rotation[0], landing_rotation[1], landing_rotation[2]);
        fx_warm(&wind_world, landing_wind, 2);
        unsigned covered_frames = 0;
        for (unsigned frame = 0; frame < 120; frame++) {
            fx_update(&wind_world, 1.0f / 60);
            static FxVertex landing_vertices[4096];
            FxDraw landing_draws[32];
            uint32_t vertex_count = 0;
            fx_build(&wind_world, landing_camera.pos, landing_view.right, landing_view.up,
                      landing_vertices, 4096, landing_draws, 32, &vertex_count);
            unsigned covered = 0;
            for (int sample = 0; sample < 32 * 18; sample++) {
                const float screen[2] = {(sample % 32 + .5f) / 16 - 1, (sample / 32 + .5f) / 9 - 1};
                int hit = 0;
                for (uint32_t triangle = 0; !hit && triangle + 2 < vertex_count; triangle += 3) {
                    float projected[3][2], side[3];
                    int behind = 0;
                    for (int corner = 0; corner < 3; corner++) {
                        float d[3], depth = 0, x = 0, y = 0;
                        for (int axis = 0; axis < 3; axis++) {
                            d[axis] = landing_vertices[triangle + corner].pos[axis] - landing_camera.pos[axis];
                            depth += d[axis] * landing_view.forward[axis];
                            x += d[axis] * landing_view.right[axis];
                            y += d[axis] * landing_view.up[axis];
                        }
                        behind |= depth < VIEW_NEAR;
                        projected[corner][0] = x * landing_view.sx / depth;
                        projected[corner][1] = y * landing_view.sy / depth;
                    }
                    if (behind || !landing_vertices[triangle].color[3]) continue;
                    for (int edge = 0; edge < 3; edge++) {
                        const float *a = projected[edge], *b = projected[(edge + 1) % 3];
                        side[edge] = (b[0] - a[0]) * (screen[1] - a[1]) - (b[1] - a[1]) * (screen[0] - a[0]);
                    }
                    hit = (side[0] >= 0 && side[1] >= 0 && side[2] >= 0) || (side[0] <= 0 && side[1] <= 0 && side[2] <= 0);
                }
                covered += hit;
            }
            covered_frames += covered > 32 * 18 / 4;
        }
        printf("Radio landing wind screen-coverage frames: %u/120\n", covered_frames);
        /* 3/120 when the near-camera guard subtracted sprite size; ~93 as quads, ~56 as octagons (the film texture is
           empty outside the octagon, so the drawn coverage is the same; bursty spawns). */
        assert(covered_frames > 40);
        fx_kill(&wind_world, landing_wind);
        level_free(&wind_level);
    }
    for (int official = 0; official < 2; official++) {
        for (int rate = 30; rate <= 120; rate *= 2) {
            assert(radio_event_load(&event, (snprintf(path, sizeof(path), "%s/event.bin", directory), path), official));
            for (int model = 0; model < RADIO_EVENT_MODELS; model++) event.characters[model] = &characters[model];
            radio_event_reset(&event);
            assert(event.actors[REA_BS08].visible == official && !event.actors[REA_BS06].visible);
            float start[3];
            memcpy(start, event.placements[REA_BS06], sizeof(start));
            int opened[16];
            const unsigned count = radio_event_run(&event, rate, 0, opened);
            assert(event.ended && count == 4 && opened[0] == 6 && opened[1] == 7);
            assert(official ? opened[2] == 8 && opened[3] == 11 : opened[2] == 9 && opened[3] == 10);
            assert(event.crushed == !official && !event.actors[REA_BS06].visible);
            for (int zk = 0; zk < 6; zk++) assert(!event.actors[REA_ZK03 + zk].visible);
            for (int actor = REA_BS08; actor <= REA_RIDE; actor++) assert(!event.actors[actor].visible);
            /* The entry Matinee starts from the placement: its first key is subtracted. */
            radio_event_reset(&event);
            radio_event_start(&event);
            radio_event_update(&event, -1, 1.0f / rate);
            assert(fabsf(event.actors[REA_BS06].pos[1] - start[1]) < 2 && fabsf(event.actors[REA_BS06].pos[2] - start[2]) < 2);
            if (official)
                for (int axis = 0; axis < 3; axis++)
                    assert(fabsf(event.actors[REA_BS08].pos[axis] - event.placements[REA_BS08][axis]) < 1);
            /* Effects spawn through the shared world and are retired with their actors. */
            static EffectWorld world;
            fx_world_init(&world, &library);
            for (int frame = 0; frame < rate * 12; frame++) {
                radio_event_update(&event, -1, 1.0f / rate);
                radio_event_effects(&event, &world, NULL, NULL, event.placements[REA_BS06]);
                fx_update(&world, 1.0f / rate);
            }
            assert(event.fx_count == 4);
            for (unsigned fx = 0; fx < event.fx_count; fx++) assert(event.fx[fx].handle >= 0 && event.fx[fx].actor == REA_BS06);
            for (int frame = 0; frame < rate * 2; frame++) {
                radio_event_update(&event, -1, 1.0f / rate);
                radio_event_effects(&event, &world, NULL, NULL, event.placements[REA_BS06]);
            }
            assert(event.fx_count == 0);
            /* Skipping fades out, removes the demo and (without Countershade) crashes the carrier. */
            const unsigned skipped = radio_event_run(&event, rate, 3, opened);
            assert(event.ended && skipped == 2 && event.crushed == !official && event.fade == 0);
            for (int index = 0; index < RADIO_EVENT_ACTORS; index++) assert(!event.actors[index].visible);
            Player flyer = {.y = event.flyby_trigger[1], .z = 44576};
            unsigned flyby_messages = 0;
            for (int frame = 0; frame < rate * 20; frame++) {
                radio_event_update(&event, -1, 1.0f / rate);
                radio_event_flyby(&event, &flyer, 5, 1.0f / rate);
                if (event.dialogue_id == 12) flyby_messages++, event.dialogue_id = -1;
                if (frame == rate * 3 / 2) {
                    assert(fabsf(event.actors[REA_DEMO].time - 1.5f) < .001f);
                    assert(fabsf(event.actors[REA_DEMO].pos[2] - 45072) < 2);
                    assert(event.actors[REA_DEMO].visible);
                }
            }
            assert(!event.active && !event.skipping);
            assert(flyby_messages == 1 && event.flyby == 2 && !event.actors[REA_DEMO].visible);
        }
    }
    for (int model = 0; model < RADIO_EVENT_MODELS; model++) character_free(&characters[model]);
    effects_free(&library);
    /* Aviator's flyby: only before restart point 6, MS0012 after one second, gone 5 s after its Matinee. */
    for (int restart = 0; restart <= 6; restart += 6) {
        assert(radio_event_load(&event, (snprintf(path, sizeof(path), "%s/event.bin", directory), path), 0));
        assert(fabsf(event.matinees[REI_FLYBY].length - 9.77f) < .01f && event.flyby_radius == 200);
        Player flyer = {.y = event.flyby_trigger[1], .z = event.flyby_trigger[2] - 64};
        int opened = 0;
        for (int frame = 0; frame < 60 * 20; frame++) {
            radio_event_update(&event, -1, 1.0f / 60);
            radio_event_flyby(&event, &flyer, restart, 1.0f / 60);
            if (event.dialogue_id == 12) opened++, event.dialogue_id = -1;
            if (!restart && frame == 90) {
                assert(fabsf(event.actors[REA_DEMO].time - 1.5f) < .001f);
                assert(fabsf(event.actors[REA_DEMO].pos[2] - 45072) < 2);
            }
            if (frame == 60 * 5) assert(event.actors[REA_DEMO].visible == !restart);
        }
        assert(opened == !restart && event.flyby == 2 && !event.actors[REA_DEMO].visible);
    }
    assert(!radio_event_parse(&event, (const uint8_t *)"MN9Y", 4, 0));
}

static void ray_beam_effects(const char *path) {
    char error[256];
    EffectLibrary library;
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    const char *names[] = {"bs20_laser", "bs20_laser_omen", "bs20_laser_demo"};
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); i++) {
        const int index = effects_find(&library, names[i]);
        assert(index >= 0);
        const FxSystem *system = &library.systems[index];
        unsigned cores = 0;
        if (i == 2) assert(system->count == 3);
        for (unsigned k = 0; k < system->count; k++) {
            const FxEmitter *e = &library.emitters[system->first + k];
            if (i == 2) {
                assert(e->mesh >= 0);
                assert((e->flags & (FXF_LOCAL | FXF_KILL_ON_DEACTIVATE)) ==
                       (FXF_LOCAL | FXF_KILL_ON_DEACTIVATE));
            }
            if (e->material != FX_MAT_CUTOUT) continue;
            assert(e->mesh >= 0 && e->texture >= 0);
            assert(e->dists[FXD_DYNAMIC].count > 1);
            const LevelTexture *tex = &library.textures[e->texture];
            int emits = 0;
            for (unsigned p = 0; p < tex->width * tex->height; p++) {
                assert(tex->data[4 * p] == 255);
                emits |= tex->data[4 * p + 1] != 0;
            }
            assert(emits);
            cores++;
        }
        assert(cores > 0);
    }
    effects_free(&library);
}

static void ray_xel_effects(const char *path) {
    char error[256];
    EffectLibrary library;
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    const int index = effects_find(&library, "bs20_demo_xel");
    assert(index >= 0);
    const FxSystem *system = &library.systems[index];
    assert(system->count == 3);
    int hole = 0, recharge = 0, diffusion = 0;
    for (unsigned k = 0; k < system->count; k++) {
        const FxEmitter *e = &library.emitters[system->first + k];
        if (e->flags & FXF_LOCAL) {
            assert(e->delay == 0 && e->burst_count == 1 && e->burst_particles[0] == 50);
            hole++;
        } else {
            assert(fabsf(e->delay - 3.6f) < .001f && e->duration == 2 && e->loops == 1 && !e->burst_count);
            const FxDist *rate = &e->dists[FXD_SPAWN_RATE];
            assert(rate->count && library.pool[rate->offset] == 20);
            recharge++;
        }
        if (e->material == FX_MAT_DIFFUSION) {
            assert(e->texture >= 0);
            const LevelTexture *tex = &library.textures[e->texture];
            int dark = 0, visible = 0;
            for (unsigned p = 0; p < tex->width * tex->height; p++) {
                dark |= tex->data[4 * p] == 0;
                visible |= tex->data[4 * p] * 4 > 255 / 3;
            }
            assert(dark && visible);
            diffusion++;
        }
    }
    assert(hole == 2 && recharge == 1 && diffusion > 0);
    effects_free(&library);
}

static void ray_monitors(const char *path) {
    Level level;
    char error[256];
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    const LevelTexture *scan = NULL, *wave = NULL;
    unsigned seen = 0;
    for (uint32_t i = 0; i < level.batch_count; i++) {
        const LevelBatch *batch = &level.batches[i];
        const int mode = level_ray_monitor(&level, batch);
        if (!mode) continue;
        assert(!(seen & (1u << mode)) && batch->lightmap < 0 && batch->index_count);
        seen |= 1u << mode;
        LevelTexture *inputs = &level.textures[batch->diffuse];
        assert(inputs[0].format == TEX_DXT1 && inputs[0].width == inputs[1].width);
        assert(inputs[2].format == TEX_DXT1 && inputs[2].width == 256 && inputs[2].height == 256);
        if (scan) assert(scan->size == inputs[2].size && !memcmp(scan->data, inputs[2].data, scan->size));
        scan = &inputs[2];
        if (mode == 2) assert(inputs[3].format == TEX_DXT5);
        else {
            assert(inputs[3].format == TEX_DXT1 && inputs[3].width == 256 && inputs[3].height == 256);
            if (wave) assert(wave->size == inputs[3].size && !memcmp(wave->data, inputs[3].data, wave->size));
            wave = &inputs[3];
            if (mode == 4) assert(inputs[4].width == 64 && inputs[4].height == 64); /* Base_zk29Mon1 */
        }
        Level truncated = level;
        truncated.texture_count = (uint32_t)batch->diffuse + 1;
        assert(!level_ray_monitor(&truncated, batch));
        const uint16_t flags = inputs[0].flags;
        inputs[0].flags &= ~LEVEL_TEXTURE_RAY_MONITOR_MASK;
        assert(!level_ray_monitor(&level, batch)); /* old exports retain the same still */
        inputs[0].flags = flags;
    }
    assert(seen == ((1u << 2) | (1u << 3) | (1u << 4)));
    level_free(&level);
}

static uint32_t ray_water_le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void ray_water_texture(const LevelTexture *texture, unsigned size, int normal) {
    assert(texture->format == TEX_DXT1 && texture->width == size && texture->height == size);
    const size_t base_size = size * size / 2;
    assert(texture->mips > 1 && texture->size > base_size);
    /* BC1 endpoints: the normal varies in R and G with high B; the mask spans dark and bright in R. */
    unsigned r_min = 31, r_max = 0, g_min = 63, g_max = 0, b_min = 31;
    for (size_t i = 0; i < base_size; i += 8) {
        for (size_t j = i; j < i + 4; j += 2) {
            const unsigned rgb = texture->data[j] | (unsigned)texture->data[j + 1] << 8;
            const unsigned r = rgb >> 11, g = (rgb >> 5) & 63, b = rgb & 31;
            if (r < r_min) r_min = r;
            if (r > r_max) r_max = r;
            if (g < g_min) g_min = g;
            if (g > g_max) g_max = g;
            if (b < b_min) b_min = b;
        }
    }
    if (normal) assert(r_max - r_min > 8 && g_max - g_min > 16 && b_min >= 16);
    else assert(r_min < 4 && r_max > 24);
}

static void ray_water_bad_trailer(const Level *valid) {
    char path[] = "ray-water-test-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0 && close(fd) == 0);
    const size_t prefix = valid->blob_size - 32;
    const uint8_t nan_z[] = {0, 0, 0xc0, 0x7f};
    const uint8_t bad_width[] = {1, 0, 0, 0};
    for (int kind = 0; kind < 3; kind++) {
        uint8_t trailer[32];
        memcpy(trailer, valid->blob + prefix, sizeof(trailer));
        if (kind == 1) memcpy(trailer + 8, nan_z, sizeof(nan_z));
        if (kind == 2) memcpy(trailer + 12, bad_width, sizeof(bad_width));
        FILE *file = fopen(path, "wb");
        assert(file && fwrite(valid->blob, 1, prefix, file) == prefix);
        const size_t size = kind ? sizeof(trailer) : 12;
        assert(fwrite(trailer, 1, size, file) == size && fclose(file) == 0);
        Level fallback;
        char error[256];
        assert(level_load(&fallback, path, error, sizeof(error)) == 0);
        assert(!fallback.ray_reflection.width && !fallback.ray_reflection.height);
        assert(fallback.batch_count == valid->batch_count);
        level_free(&fallback);
    }
    assert(unlink(path) == 0);
}

static void ray_stage_water(const char *path, int hq) {
    char error[256];
    Level level;
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    uint8_t trailer[32];
    FILE *file = fopen(path, "rb");
    assert(file && fseek(file, -(long)sizeof(trailer), SEEK_END) == 0);
    assert(fread(trailer, 1, sizeof(trailer), file) == sizeof(trailer));
    fclose(file);
    const int has_reflection = !memcmp(trailer, "MN9R", 4);
    assert(!hq || has_reflection);
    if (has_reflection) {
        assert(ray_water_le32(trailer + 4) == 1 && ray_water_le32(trailer + 28) == 0);
        assert(level.ray_reflection.width == 512 && level.ray_reflection.height == 512);
        assert(fabsf(level.ray_reflection.z - (-95.852234f)) < .001f);
        uint32_t z_bits;
        memcpy(&z_bits, &level.ray_reflection.z, sizeof(z_bits));
        assert(ray_water_le32(trailer + 8) == z_bits);
        assert(ray_water_le32(trailer + 12) == level.ray_reflection.width);
        assert(ray_water_le32(trailer + 16) == level.ray_reflection.height);
        const int32_t normal = level.ray_reflection.normal, mask = level.ray_reflection.mask;
        assert(normal >= 0 && (uint32_t)normal < level.texture_count);
        assert(mask >= 0 && (uint32_t)mask < level.texture_count && mask != normal);
        assert(ray_water_le32(trailer + 20) == (uint32_t)normal);
        assert(ray_water_le32(trailer + 24) == (uint32_t)mask);
        ray_water_texture(&level.textures[normal], 512, 1);
        ray_water_texture(&level.textures[mask], 256, 0);
        ray_water_bad_trailer(&level);
    } else {
        assert(!level.ray_reflection.width && !level.ray_reflection.height);
    }
    int ripple = -1;
    unsigned front = 0, rear = 0;
    for (unsigned i = 0; i < level.batch_count; i++) {
        const LevelBatch *b = &level.batches[i];
        const int reflective = !!(b->flags & BATCH_RAY_REFLECTION);
        const int animated = (b->flags & ~(BATCH_TWO_SIDED | BATCH_RAY_REFLECTION)) ==
                             (BATCH_ALPHA | BATCH_BELT | (1u << 25));
        assert(!reflective || (has_reflection && animated));
        if (!(b->flags & BATCH_ALPHA) || b->diffuse < 0) continue;
        const LevelTexture *t = &level.textures[b->diffuse];
        const uint8_t flat[] = {43, 52, 56, 153};
        assert(!(t->width == 8 && t->height == 8 && t->size == 256 && !memcmp(t->data, flat, sizeof(flat))));
        if (!animated) continue;
        assert(reflective == has_reflection);
        if (ripple < 0) ripple = b->diffuse;
        assert(b->diffuse == ripple);
        assert(t->width == 64 && t->height == 64 && t->mips > 1);
        for (unsigned j = 0; j < b->vertex_count; j++) {
            const LevelVertex *v = &level.vertices[b->first_vertex + j];
            assert(fabsf(v->uv0[0] - v->pos[1] / 1024) < .001f);
            assert(fabsf(v->uv0[1] - v->pos[0] / 512) < .001f);
            if (reflective) {
                assert(fabsf(v->uv1[0] - (v->pos[0] + 320) / 1024) < .001f);
                assert(fabsf(v->uv1[1] - (v->pos[1] - 704) / 1024) < .001f);
            } else {
                assert(v->uv1[0] == .5f && v->uv1[1] == .5f);
            }
        }
        /* Both sides of the former cutoff must keep their authored water geometry. */
        for (unsigned j = 0; j + 2 < b->index_count; j += 3) {
            int foreground = 1;
            for (unsigned k = 0; k < 3; k++) {
                const LevelVertex *v = &level.vertices[b->first_vertex + level.indices[b->first_index + j + k]];
                foreground &= v->pos[0] <= level.plane_x - 320 + .01f;
            }
            if (foreground) front++;
            else rear++;
        }
    }
    assert(front == 100 && rear == 184);
    level_free(&level);
}

static const float zk50_body_mult[] = {.4761772752f, .2195197195f, .1036340967f};
static const float zk50_eye_mult[] = {.5193178654f, .5193178654f, .5193178654f};
static const float zk50_identity[] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};

/* Compare resolved assets (texture indices may differ after an export). */
static void ray_zk50_texture(const Character *a, int ai, const Character *b, int bi, const float *mult) {
    if (ai < 0 || bi < 0) {
        assert(ai == bi && !mult);
        return;
    }
    const LevelTexture *ta = &a->textures[ai], *tb = &b->textures[bi];
    assert(ta->format == tb->format && ta->width == tb->width && ta->height == tb->height &&
           ta->mips == tb->mips && ta->flags == tb->flags && ta->size == tb->size);
    if (!mult) {
        assert(!memcmp(ta->data, tb->data, ta->size));
        return;
    }
    assert(ta->format == TEX_RGBA8 && ta->size % 4 == 0);
    for (uint32_t i = 0; i < ta->size; i += 4) {
        assert(ta->data[i + 3] == tb->data[i + 3]);
        for (int c = 0; c < 3; c++)
            assert(ta->data[i + c] == (uint8_t)lrintf(tb->data[i + c] * sqrtf(mult[c])));
    }
}

static void ray_zk50_compare_bank(const Character *model, const Character *before) {
    assert(model->section_count == before->section_count);
    assert(!memcmp(model->mirror_table, before->mirror_table, model->bone_count * 4));
    assert(model->vertex_count == before->vertex_count && model->index_count == before->index_count);
    assert(!memcmp(model->vertices, before->vertices, model->vertex_count * sizeof(*model->vertices)));
    assert(!memcmp(model->indices, before->indices, model->index_count * sizeof(*model->indices)));
    for (uint32_t i = 0; i < model->section_count; i++) {
        const CharSection *a = &model->sections[i], *b = &before->sections[i];
        assert(a->first == b->first && a->count == b->count);
        if (i >= 4) continue;  /* Background materials have their own source checks below. */
        assert(a->flags == b->flags);
        assert(!memcmp(a->photon, b->photon, sizeof(a->photon)) && !memcmp(a->pulse, b->pulse, sizeof(a->pulse)));
        assert(!memcmp(a->rim, b->rim, sizeof(a->rim)));
        ray_zk50_texture(model, a->diffuse, before, b->diffuse, NULL);
        ray_zk50_texture(model, a->dash, before, b->dash, NULL);
        ray_zk50_texture(model, a->shade, before, b->shade, NULL);
    }
    assert(model->clip_count == before->clip_count && model->socket_count == before->socket_count);
    for (uint32_t i = 0; i < model->clip_count; i++) {
        const CharClip *a = &model->clips[i], *b = &before->clips[i];
        assert(!strcmp(a->name, b->name) && a->frames == b->frames && a->rate == b->rate);
        assert(!memcmp(a->data, b->data, a->frames * model->bone_count * 7 * sizeof(float)));
    }
}

static void ray_zk50_combat_poses(Enemies *enemies, const Character *model, const Character *before) {
    const char *names[] = {"Zk50_StayB_Long", "Zk50_SwayStart_Long", "Zk50_StayA_Long",
                           "Zk50_StayB_Short", "Zk50_SwayStart_Short", "Zk50_StayA_Short"};
    for (int i = 0; i < 6; i++) {
        Enemy e = {.type = ENEMY_ZK50, .facing = 1, .variant = i >= 3, .blend = 1,
                   .from = {.clip = -1}};
        e.to.clip = character_clip(model, names[i]);
        assert(e.to.clip >= 0 && e.to.clip == character_clip(before, names[i]));
        e.to.time = .63f * character_clip_length(model, e.to.clip);
        if (i % 3 == 2) {  /* Swing transitioning to StayA. */
            e.from = (AnimLayer){character_clip(model, names[i - 1]), .2f, 0};
            assert(e.from.clip >= 0);
            e.blend = .35f;
        }
        float actual[11][12], reference[11][12];
        enemy_pose(enemies, &e, actual);
        character_pose(before, &e.from, &e.to, e.blend, NULL, 0, 0, reference);
        assert(!memcmp(actual, reference, sizeof(actual)));
        const char *sockets[] = {"Root", "Center"};
        for (int j = 0; j < 2; j++) {
            float a[3], b[3];
            assert(character_socket(model, sockets[j], actual, zk50_identity, a));
            assert(character_socket(before, sockets[j], reference, zk50_identity, b));
            assert(!memcmp(a, b, sizeof(a)));
        }
    }
}

static void ray_zk50_bg_pose(Enemies *enemies, Enemy e, const Character *model, const Character *unscaled) {
    const float length = character_clip_length(model, e.to.clip);
    const float samples[] = {0, .17f, .53f, 1.17f}; /* Includes loop wrap. */
    for (unsigned j = 0; j < sizeof(samples) / sizeof(*samples); j++) {
        e.to.time = length * samples[j];
        float scaled[11][12], reference[11][12];
        enemy_pose(enemies, &e, scaled);
        character_pose(unscaled, &e.from, &e.to, e.blend, NULL, 0, 0, reference);
        assert(character_mirror(unscaled, reference));
        float root[3], center[3], ref_root[3], ref_center[3];
        assert(character_socket(model, "Root", scaled, zk50_identity, root));
        assert(character_socket(model, "Center", scaled, zk50_identity, center));
        assert(character_socket(unscaled, "Root", reference, zk50_identity, ref_root));
        assert(character_socket(unscaled, "Center", reference, zk50_identity, ref_center));
        for (int k = 0; k < 3; k++) {
            assert(fabsf(root[k] - ref_root[k]) < .001f);
            assert(fabsf((center[k] - root[k]) - 1.10f * (ref_center[k] - ref_root[k])) < .001f);
        }
    }
}

static void ray_zk50_bg_bounds(const Enemies *enemies, Enemy e, const Character *model, const float anchor[3],
                               LevelVertex *vertices) {
    float center[3], transform[12], skin[11][12];
    enemy_center(enemies, &e, center);
    enemy_model(enemies, &e, transform);
    for (int axis = 0; axis < 3; axis++) assert(center[axis] == anchor[axis] && center[axis] == transform[9 + axis]);

    const CharClip *clip = &model->clips[e.to.clip];
    const unsigned steps = 8, last = (clip->frames - 1) * steps;
    const float radius = enemy_visibility_radius(&e);
    const float padded_limit = radius - 40.0f;  /* Preserve headroom beyond the sampled poses. */
    assert(padded_limit > 0);
    const uint32_t body = enemy_body(&e);
    float max_dist2 = 0.0f, deepest = -INFINITY, leftmost = INFINITY, rightmost = -INFINITY, lowest = INFINITY;
    for (unsigned step = 0; step <= last; step++) {
        e.to.time = ((float)step / steps) / clip->rate;
        if (step == last) e.to.loop = 0;  /* Include the final key rather than wrapping to the first. */
        enemy_pose(enemies, &e, skin);
        float head[3];
        assert(character_socket(model, "Center", (const float (*)[12])skin, transform, head));
        deepest = fmaxf(deepest, head[0] - center[0]);
        leftmost = fminf(leftmost, head[1] - center[1]);
        rightmost = fmaxf(rightmost, head[1] - center[1]);
        lowest = fminf(lowest, head[2] - center[2]);
        character_skin_visible(model, (const float (*)[12])skin, transform, NULL, vertices, 0, body);
        for (uint32_t s = 0; s < model->section_count; s++) {
            const CharSection *section = &model->sections[s];
            if (!character_section_visible(section, 0, body)) continue;
            for (uint32_t i = section->first; i < section->first + section->count; i++) {
                const float *p = vertices[model->indices[i]].pos;
                const float dx = p[0] - center[0], dy = p[1] - center[1], dz = p[2] - center[2];
                const float dist2 = dx * dx + dy * dy + dz * dz;
                assert(dist2 < padded_limit * padded_limit);
                max_dist2 = fmaxf(max_dist2, dist2);
            }
        }
    }
    assert(max_dist2 > 200.0f * 200.0f);  /* Every placement has vertices outside the old sphere. */
    /* The original camera looks along +X. Match the directions seen in the retail MB2 sweep,
       not a particular phase of the randomized loop. The raw archetype roll reverses these. */
    if (e.spawn_y == 39456) assert(deepest < -100.0f && lowest < -200.0f);
    if (e.spawn_y == 38544 || e.spawn_y == 39792) assert(rightmost > 200.0f);
    if (e.spawn_y == 39152) assert(leftmost < -200.0f);
    printf("Ray Zk50 at y %.0f: %s max posed radius %.2f (bound %.0f)\n", e.spawn_y, clip->name,
           sqrtf(max_dist2), radius);
}

static void ray_sewer_tentacles(const char *directory, const char *baseline) {
    char path[512], error[256];
    Level level;
    Character model;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/zk50.bin", directory);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    assert(model.bone_count == 11 && model.mirror_table && model.section_count == 8);
    const uint8_t mirror[] = {0, 1, 2, 3, 4, 5, 6, 8, 7, 10, 9};
    for (unsigned i = 0; i < sizeof(mirror); i++) assert(model.mirror_table[i * 4] == mirror[i]);
    const char *bg_clips[] = {"Zk50_VsRayStay_A", "Zk50_VsRayStay_B", "Zk50_VsRayStay_C"};
    const uint32_t bg_frames[] = {108, 126, 150};
    assert(model.extra_size == 12 + 3 * 12 + 12 * (108 + 126 + 150));
    assert(model.extra == model.mirror_table + 4 * model.bone_count);
    assert(!memcmp(model.extra, "MN9s", 4) && ray_water_le32(model.extra + 4) == 1 &&
           ray_water_le32(model.extra + 8) == 3);
    const uint8_t *record = model.extra + 12;
    for (int i = 0; i < 3; i++) {
        const int clip = character_clip(&model, bg_clips[i]);
        assert(clip >= 0 && ray_water_le32(record) == (uint32_t)clip);
        assert(ray_water_le32(record + 4) == 0 && ray_water_le32(record + 8) == bg_frames[i]);
        record += 12;
        for (uint32_t j = 0; j < 3 * bg_frames[i]; j++, record += 4)
            assert(ray_water_le32(record) == 0x3f8ccccd);  /* Cooked Global_SRT XYZ key. */
    }
    Character unscaled = model, before;
    unscaled.extra = NULL;
    unscaled.extra_size = 0;
    if (baseline) {
        assert(character_load(&before, baseline, error, sizeof(error)) == 0);
        ray_zk50_compare_bank(&model, &before);
    }
    const CharSection *body_section = &model.sections[4], *glass_section = &model.sections[6];
    assert(body_section->diffuse == model.sections[5].diffuse);
    assert(body_section->diffuse != model.sections[0].diffuse);
    assert(body_section->dash >= 0 && body_section->dash != body_section->diffuse &&
           body_section->dash != glass_section->diffuse);
    assert(glass_section->dash == body_section->dash && model.sections[5].dash == body_section->dash);
    const uint32_t coverage = BATCH_ALPHA | BATCH_MASKED | CHAR_PHOTON_MASK;
    for (unsigned i = 0; i < model.section_count; i++) {
        assert(!!(model.sections[i].flags & CHAR_PHOTON_MASK) == (i >= 4 && i <= 6));
        if (i < 4) assert(model.sections[i].dash == model.sections[i].diffuse);
        if (i >= 4 && i <= 6) {
            assert((model.sections[i].flags & coverage) == (CHAR_PHOTON_MASK | (i == 6 ? BATCH_ALPHA : BATCH_MASKED)));
            assert(model.sections[i].shade >= 0 && model.sections[i].pulse[0] == 0);
            assert(model.sections[i].photon[0] > model.sections[i].photon[1]);
        }
    }
    assert(model.sections[7].diffuse != model.sections[3].diffuse);
    assert((model.sections[7].flags & CHAR_EYE) && model.sections[7].shade == -1);
    ray_zk50_texture(&model, model.sections[7].diffuse, &model, model.sections[3].diffuse, zk50_eye_mult);
    const LevelTexture *body = &model.textures[body_section->diffuse], *glass = &model.textures[glass_section->diffuse];
    const LevelTexture *mask = &model.textures[body_section->dash];
    assert(body->format == TEX_RGBA8 && glass->format == TEX_RGBA8 && mask->format == TEX_RGBA8);
    assert(body->size == glass->size && body->size == mask->size && body->mips > 1);
    const uint8_t body_sample[] = {45, 2, 5, 255}; /* Authored Base RGB after Change_eff_Mult. */
    assert(body->size >= 20 && !memcmp(body->data + 16, body_sample, sizeof(body_sample)));
    unsigned mask_clear = 0, mask_solid = 0;
    for (uint32_t i = 3; i < body->size; i += 4) {
        /* Base is fully opaque for this atlas; only Base_mask has cutouts. Glass alfa is 0.5. */
        assert(body->data[i] == 255 && glass->data[i] == 128);
        mask_clear += mask->data[i] == 0;
        mask_solid += mask->data[i] == 255;
    }
    assert(mask_clear > 0 && mask_solid > 0);
    for (int c = 0; c < 3; c++)
        assert(fabsf(model.sections[4].rim[c] - .10f * powf(zk50_body_mult[c], .75f)) < .000001f);
    for (unsigned i = 0; i < model.section_count; i++) {
        assert(character_section_visible(&model.sections[i], 0, enemy_body(&(Enemy){.type = ENEMY_ZK50})) == (i < 4));
        assert(character_section_visible(&model.sections[i], 0, enemy_body(&(Enemy){.type = ENEMY_ZK50, .variant = 4})) == (i >= 4));
    }
    int count;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    static Enemies enemies;
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK50] = &model};
    enemies_init_stage(&enemies, &level, models, placed, count);
    ray_zk50_combat_poses(&enemies, &model, baseline ? &before : &unscaled);

    Player player;
    player_init(&player, &level, NULL, 0);
    player.y = BS20_MB2_BECK_Y;
    const float dt = 1.0f / 60;
    enemies_update(&enemies, &player, &level, &player.grid, dt);
    const float positions[] = {38096, 38544, 38656, 39152, 39456, 39792};
    const int clips[] = {6, 4, 6, 6, 4, 5};
    LevelVertex *vertices = malloc(model.vertex_count * sizeof(*vertices));
    assert(vertices);
    assert(enemy_visibility_radius(&(Enemy){.type = ENEMY_ZK01, .variant = 4}) == 200.0f);
    float rates[6];
    unsigned seen = 0;
    int gameplay = 0;
    for (int i = 0; i < enemies.count; i++) {
        const Enemy *e = &enemies.e[i];
        if (e->type != ENEMY_ZK50) continue;
        float expected[11][12], actual[11][12];
        character_pose(&model, &e->from, &e->to, e->blend, NULL, 0, 0, expected);
        enemy_pose(&enemies, e, actual);
        if (!enemy_zk50_background(e)) {
            assert(memcmp(expected, actual, sizeof(actual)) == 0);
            assert(enemy_visibility_radius(e) == 200.0f);
            gameplay++;
            continue;
        }
        assert(e->alive && !e->active && enemy_drawn(e) && !enemy_counts(e));
        character_mirror(&model, expected);
        assert(memcmp(expected, actual, sizeof(actual)) == 0);
        unsigned j = 0;
        while (j < 6 && e->spawn_y != positions[j]) j++;
        assert(j < 6 && !(seen & (1u << j)) && (e->variant & 7) == clips[j]);
        char clip[32];
        snprintf(clip, sizeof(clip), "Zk50_VsRayStay_%c", 'A' + clips[j] - 4);
        assert(e->to.clip == character_clip(&model, clip) && e->to.clip >= 0 && e->to.loop);
        assert(e->anim_rate >= .8f && e->anim_rate <= 1.2f && e->to.time == dt * e->anim_rate);
        ray_zk50_bg_pose(&enemies, *e, &model, baseline && !before.extra_size ? &before : &unscaled);
        int k = 0;
        while (k < count && (strncmp(placed[k].type, "zk50", 8) || placed[k].pos[1] != e->spawn_y ||
                             ((placed[k].flags >> 8) & 7u) != (unsigned)clips[j])) k++;
        assert(k < count);
        ray_zk50_bg_bounds(&enemies, *e, &model, placed[k].pos, vertices);
        rates[j] = e->anim_rate;
        seen |= 1u << j;
    }
    assert(seen == 0x3f && gameplay == 12 && rates[0] != rates[1]);
    free(vertices);
    for (int i = 0; i < count / 2; i++) {
        const EnemyPlacement entry = placed[i];
        placed[i] = placed[count - 1 - i];
        placed[count - 1 - i] = entry;
    }
    enemies_init_stage(&enemies, &level, models, placed, count);
    free(placed);
    enemies_reset(&enemies);
    for (int i = 0; i < enemies.count; i++) {
        const Enemy *e = &enemies.e[i];
        if (!enemy_zk50_background(e)) continue;
        for (unsigned j = 0; j < 6; j++) if (e->spawn_y == positions[j]) assert(e->anim_rate == rates[j]);
    }
    player_free(&player);
    if (baseline) character_free(&before);
    character_free(&model);
    level_free(&level);
}

static void ray_corridor_collision(const char *directory) {
    char path[512], error[256];
    Level level;
    snprintf(path, sizeof(path), "%s/level.bin", directory);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    Player player;
    player_init(&player, &level, NULL, 0);
    const float reports[][2] = {
        {13448.03f, 0}, {20098.97f, 0}, {21092.45f, 169.13f}, {22406.07f, 256},
        {26015.82f, 310.68f}, {26716.55f, 192}, {27021.89f, 192}, {30475.08f, 191.58f},
        {30855.13f, 0}, {31505.92f, 167.55f}, {55565.89f, 216.84f}, {56216.01f, 111.32f},
        {56931.78f, 171.02f}, {57229.89f, 98.78f}, {57955.78f, 171.01f},
    };
    for (unsigned index = 0; index < sizeof(reports) / sizeof(reports[0]); index++) {
        const float y = reports[index][0], z = reports[index][1];
        assert(collide_sweep(&player.grid, &level, z + 32, z + 127, y, y + 100) == y + 100);
    }
    assert(fabsf(collide_down(&player.grid, &level, 13448.03f, 16, -16)) < .01f);
    assert(fabsf(collide_down(&player.grid, &level, 26716.55f, 200, 180) - 192) < .01f);

    snprintf(path, sizeof(path), "%s/camera.bin", directory);
    Camera cam = {0};
    CameraZone *zones = stage_camera_load(path, &cam.zone_count);
    assert(zones);
    cam.zones = zones;
    cam.pawn_touch_zones = bs20_camera_touch_zones(&cam);
    assert(cam.pawn_touch_zones);
    camera_snap(&cam, level.plane_x, BS20_MB2_BECK_Y, -90, 1);
    const int arena_zone = cam.zone;
    assert(arena_zone > 0 && (cam.pawn_touch_zones >> (arena_zone - 1) & 1));
    camera_follow(&cam, level.plane_x, BS20_MB2_WALL_L + CAMERA_PAWN_RADIUS, -90, -1, 1.f / 60);
    assert(cam.zone == arena_zone);
    camera_follow(&cam, level.plane_x, BS20_MB2_WALL_R - CAMERA_PAWN_RADIUS, -90, 1, 1.f / 60);
    assert(cam.zone == arena_zone);
    camera_follow(&cam, level.plane_x, BS20_MB2_WALL_R + 1, -90, 1, 1.f / 60);
    assert(cam.zone != arena_zone);
    free(zones);
    player_free(&player);
    level_free(&level);
}

static void enemy_death_fx(const char *path) {
    static Enemies enemies = {.count = 1, .e = {{.alive = 1, .active = 1, .type = ENEMY_ZK18,
                                               .health = 4, .trash = -1, .y = 120, .z = 80}}};
    static EffectWorld world;
    static EnemyFx feedback;
    const AudioBank bank = {0};
    EffectLibrary library;
    char error[256];
    assert(effects_load(&library, path, error, sizeof(error)) == 0);
    fx_world_init(&world, &library);
    enemy_fx_init(&feedback, &library, &bank);
    assert(feedback.sys_death >= 0);

    const float origin[3] = {0, 0, 0};
    const int shot = fx_spawn_projectile(&world, effects_find(&library, "shot"), origin);
    const int cosmetic = effects_find(&library, "shot_vanish");
    assert(shot >= 0);
    for (int i = 1; i < FX_MAX_INSTANCES; i++) assert(fx_spawn(&world, cosmetic, origin) >= 0);

    enemy_damage(&enemies, 0, 4, 1, 0);
    assert(!enemies.e[0].alive);
    enemy_fx_update(&feedback, &world, NULL, &enemies);
    assert(fx_alive(&world, shot));
    const FxInstance *burst = NULL;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) {
        const FxInstance *in = &world.inst[i];
        if (!in->alive || in->system != feedback.sys_death) continue;
        assert(!burst);
        burst = in;
    }
    assert(burst && burst->scale == 2.0f && burst->origin[1] == 120 && burst->origin[2] == 80);
    fx_update(&world, 1.0f / 60.0f);
    assert(burst->em[0].count > 0 && burst->em[1].count > 0);
    effects_free(&library);
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--enemy-death-fx")) {
        enemy_death_fx(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--factory-hazards")) {
        assert(stage_hazards(argv[2], STAGE_ROBOT_FACTORY, 0) > 0);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--stage-hazards")) {
        unsigned hazards = 0;
        for (int stage = 1; stage_package_name(stage); stage++) {
            char directory[512];
            snprintf(directory, sizeof(directory), "%s/%s", argv[2], stage_package_name(stage));
            const unsigned count = stage_hazards(directory, stage, 1);
            if (stage == STAGE_HIGHWAY) assert(count > 0);
            hazards += count;
        }
        assert(hazards > 0);
        /* The challenge maps' pits kill; challenge 20 has spikes. */
        assert(stage_kill_floor_damage(STAGE_CHALLENGE + 1) == KILL_FLOOR_OFF &&
               stage_kill_floor_damage(STAGE_CHALLENGE + 19) == KILL_FLOOR_SPIKES);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ray-beam-effects")) {
        ray_beam_effects(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ray-xel-effects")) {
        ray_xel_effects(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ray-monitors")) {
        ray_monitors(argv[2]);
        return 0;
    }
    if ((argc == 3 || (argc == 4 && !strcmp(argv[3], "--hq"))) && !strcmp(argv[1], "--ray-water")) {
        ray_stage_water(argv[2], argc == 4);
        return 0;
    }
    if ((argc == 3 || argc == 4) && !strcmp(argv[1], "--ray-tentacles")) {
        ray_sewer_tentacles(argv[2], argc == 4 ? argv[3] : NULL);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ray-collision")) {
        ray_corridor_collision(argv[2]);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "--radio-aviator-special")) {
        radio_aviator_special(argv[2], argv[3]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--radio-aviator-bombs")) {
        radio_aviator_bombs(argv[2]);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "--radio-aviator-jets")) {
        char error[256];
        EffectLibrary library;
        assert(!effects_load(&library, argv[4], error, sizeof(error)));
        radio_aviator_jets(argv[2], argv[3], &library);
        effects_free(&library);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "--radio-tower-event")) {
        radio_tower_event(argv[2], argv[3], argv[4]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--radio-tower-updraft")) {
        radio_tower_updraft(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--radio-tower-death-taunt")) {
        radio_tower_death_taunt(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--radio-tower-items")) {
        radio_tower_items(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--radio-tower-enemy-assets")) {
        radio_tower_enemy_assets(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--mine-footholds")) {
        mine_footholds(argv[2]);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "--water-works-zk15-armor")) {
        water_works_zk15_armor(argv[2], argv[3]);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "--water-works-tackle")) {
        water_works_tackle(argv[2], argv[3], argv[4]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--water-works-pyro")) {
        water_works_pyro(argv[2]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--challenges")) {
        challenges(argv[2]);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "--mine-effects")) {
        mine_effects(argv[2], argv[3]);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--capitol-ex-dialogue")) {
        capitol_ex_dialogue(argv[2]);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "--countershade")) {
        capitol_encounter();
        capitol_asset_encounter(argv[2], argv[3]);
        return 0;
    }
    capitol_encounter();
    parser_guards();
    cryo_timeline();
    assert(argc == 3 || argc == 8);
    char path[512], error[256];
    Level level;
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    unsigned belts[4] = {0};
    for (uint32_t index = 0; index < level.batch_count; index++) {
        const LevelBatch *batch = &level.batches[index];
        if (!(batch->flags & BATCH_BELT) || (batch->flags & BATCH_EMISSIVE_OVERLAY)) continue;
        belts[(batch->flags >> 25) & 3u]++;
    }
    /* 227 conveyor base batches scroll; rate code 3 = the spinning M_MiB_A_Toge00 saws. */
    assert(!belts[0] && !belts[1] && belts[2] == 227 && belts[3] > 0);
    float spin[6];
    belt_uv(0.1f, BATCH_BELT | (3u << 25), spin);
    assert(fabsf(spin[0] - cosf(.5f)) < 1e-5f && fabsf(spin[2] - sinf(.5f)) < 1e-5f);
    assert(fabsf(spin[0] * .5f + spin[1] * .5f + spin[4] - .5f) < 1e-5f);
    assert(fabsf(spin[2] * .5f + spin[3] * .5f + spin[5] - .5f) < 1e-5f);
    const LevelBatch *belt = &level.batches[1345];
    unsigned glow = 0;
    for (uint32_t index = 0; index < level.batch_count; index++)
        glow += (level.batches[index].flags & (BATCH_EMISSIVE_OVERLAY | BATCH_ADDITIVE)) ==
                (BATCH_EMISSIVE_OVERLAY | BATCH_ADDITIVE);
    assert(glow >= 50);  /* MATERIAL_GLOW layers: indicator lights, wall posts, lamps, saws, iron-frame neon */
    /* M_MN_Sky01: unlit dome with its 64 x 64 colour table and the L8 cloud masks right after it. */
    unsigned skies = 0;
    for (uint32_t index = 0; index < level.batch_count; index++) {
        const LevelBatch *sky = &level.batches[index];
        if (!(sky->flags & BATCH_SKY_LUT)) continue;
        skies++;
        assert((sky->flags & BATCH_SKY) && sky->lightmap < 0 && sky->diffuse >= 0);
        assert((uint32_t)sky->diffuse + 1 < level.texture_count);
        const LevelTexture *lut = &level.textures[sky->diffuse], *clouds = &level.textures[sky->diffuse + 1];
        assert(lut->format == TEX_RGBA8 && lut->width == 64 && lut->height == 64 && lut->mips == 1);
        assert(clouds->format == TEX_L8 && clouds->width >= 64 && clouds->mips > 1);
    }
    assert(skies > 0);
    /* MN_Fogsheet: colour + falloff * opacity, the L8 noise right after it, tint = fogcontrast, fogspeed,
       TextureScaleV + 8 * Falloff (MN_Fogsheet_INST: 30). */
    unsigned fogs = 0;
    for (uint32_t index = 0; index < level.batch_count; index++) {
        const LevelBatch *fog = &level.batches[index];
        if (!(fog->flags & BATCH_FOG)) continue;
        fogs++;
        assert((fog->flags & BATCH_ALPHA) && fog->lightmap < 0 && (uint32_t)fog->diffuse + 1 < level.texture_count);
        assert(level.textures[fog->diffuse].format == TEX_DXT5 && level.textures[fog->diffuse + 1].format == TEX_L8);
        assert(fog->tint[0] == 3.0f && fabsf(fog->tint[1] - 0.1f) < 1e-6f && fmodf(fog->tint[2], 8.0f) == 1.0f);
    }
    assert(fogs == 8);
    float fogp[4];
    const float fog_tint[3] = {8.0f, -0.07f, 0.5f + 8.0f * 70.0f};
    fog_params(fog_tint, 1000.0f, fogp);  /* -70 wraps to 0: both pans are whole repeats every 10 */
    assert(fabsf(fogp[0]) < 1e-3f && fogp[1] == 8.0f && fogp[2] == 0.5f && fogp[3] == 70.0f);
    fog_params(fog_tint, 10.0f, fogp);
    assert(fabsf(fogp[0] + 0.7f) < 1e-5f);
    float scroll[3], sun[4];
    sky01_scroll(10.0f, scroll);  /* Speed 0.5: 4 * 0.5 * 0.003, 4 * 0.5 * 0.005 (same way, port choice), 0.5 * -0.002 */
    assert(fabsf(scroll[0] - .06f) < 1e-5f && fabsf(scroll[1] - .1f) < 1e-5f && fabsf(scroll[2] - .99f) < 1e-5f);
    sky01_sun(sun);
    assert(sun[0] > .999f && sun[1] == 0.0f && sun[2] < 0.0f && sun[2] > -.035f);
    assert(fabsf(sun[0] * sun[0] + sun[2] * sun[2] - 1.0f) < 1e-5f);
    /* Sun glare: found the dome, probe straight along the sun, sprite centred on its screen position. */
    SunGlare glare;
    sun_glare_init(&glare, &level);
    assert(glare.sky >= 0 && (level.batches[glare.sky].flags & BATCH_SKY_LUT));
    Camera gcam = {.pos = {-2100.0f, 4000.0f, 500.0f}, .pitch = PLAY_CAMERA_PITCH};
    View gview;
    camera_view(&gcam, &gview);
    LevelVertex probe[4];
    sun_glare_probe(&gcam, probe);
    float mid[3] = {0, 0, 0};
    for (int c = 0; c < 4; c++)
        for (int k = 0; k < 3; k++) mid[k] += (probe[c].pos[k] - gcam.pos[k]) / 4.0f;
    assert(fabsf(mid[0] / SUN_PROBE_DISTANCE - sun[0]) < 1e-3f && fabsf(mid[2] / SUN_PROBE_DISTANCE - sun[2]) < 1e-3f);
    MessageQuad gq;
    assert(!sun_glare_quad(&glare, &gview, 0, &gq));  /* nothing seen yet */
    for (int f = 0; f < 60; f++) sun_glare_update(&glare, 30, 40, 1.0f / 60.0f);
    assert(fabsf(glare.visibility - .75f) < .01f);
    assert(sun_glare_quad(&glare, &gview, 3, &gq) && gq.texture == ~3);
    const float gx = (gq.corners[0][0] + gq.corners[2][0]) / 2, gy = (gq.corners[0][1] + gq.corners[2][1]) / 2;
    assert(fabsf(gx - VIEW_W / 2.0f) < 1.0f && gy < VIEW_H / 2.0f && gy > VIEW_H / 2.0f - 60.0f);  /* 1.3 deg up */
    sun_glare_update(&glare, 0, 0, 1.0f);
    assert(glare.visibility == 0.0f);
    assert(belt->flags & BATCH_BELT);
    const LevelVertex *top = &level.vertices[belt->first_vertex];
    assert(fabsf(top[0].uv0[0] - top[1].uv0[0]) < .00001f);
    assert(fabsf(top[0].uv0[1] - top[1].uv0[1]) > .5f);
    assert(top[1].pos[1] > top[2].pos[1] && top[1].uv0[0] > top[2].uv0[0]);
    assert(fabsf(top[1].uv0[1] - top[2].uv0[1]) < .00001f);
    /* PlayerStart_1, the opening start (no ExtraCost), comes first; the runtime spawns at index 0. */
    assert(level.spawn_count >= 8 && fabsf(level.spawns[0][1] - 934.8f) < 1 && fabsf(level.spawns[0][2] - 80) < 1);
    assert(level.ladder_count == 15 && level.enemy_count == 0 && level.mover_count == 29);
    /* 8 Kismet ice blocks (only after Water Works) and 21 spinning fan rotors. */
    unsigned ice = 0, fans = 0;
    for (uint32_t m = 0; m < level.mover_count; m++) {
        ice += !strncmp(level.movers[m].name, "MiB_Ice_", 8);
        fans += !strncmp(level.movers[m].name, "MiB_Fan_", 8);
    }
    assert(ice == 8 && fans == 21);
    static MilitaryBase scenery;
    military_base_reset(&scenery, 0, -1, -1);
    military_cryo_reset(&scenery.cryo, 0);
    military_base_scenery(&level, &scenery, 0.4004f);
    for (uint32_t m = 0; m < level.mover_count; m++) {
        if (!strncmp(level.movers[m].name, "MiB_Ice_", 8)) assert(level.mover_state[m].destroyed);
        if (!strncmp(level.movers[m].name, "MiB_Fan_", 8))
            assert(fabsf(fabsf(level.mover_state[m].roll) - 3.1416f) < .01f);
    }
    /* Water Works cleared: the ice exists but stays hidden until Cryosphere's two freezing shots reveal it. */
    military_cryo_reset(&scenery.cryo, 1);
    military_base_scenery(&level, &scenery, 0.0f);
    for (uint32_t m = 0; m < level.mover_count; m++)
        if (!strncmp(level.movers[m].name, "MiB_Ice_", 8))
            assert(!level.mover_state[m].destroyed && level.mover_state[m].hidden);
    scenery.cryo.ice = 1;
    military_base_scenery(&level, &scenery, 0.0f);
    unsigned shown = 0;
    for (uint32_t m = 0; m < level.mover_count; m++)
        if (!strncmp(level.movers[m].name, "MiB_Ice_", 8)) shown += !level.mover_state[m].hidden;
    assert(shown == 3);
    snprintf(path, sizeof(path), "%s/floors.bin", argv[1]);
    assert(stage_floors_load(&level, path) == 0 && level.move_floor_count == 23);
    assert(fabsf(level.move_floors[0].speed + 150) < 0.01f);
    assert(fabsf(level.move_floors[7].speed - 300) < 0.01f);
    Character item_model;
    Items items;
    snprintf(path, sizeof(path), "%s/items.bin", argv[1]);
    assert(character_load(&item_model, path, error, sizeof(error)) == 0);
    assert(items_init(&items, &item_model) == 0 && items.count - items.placed_one_ups == 3);
    assert(items.it[0].heal == 8 && items.it[1].heal == 2 && items.it[2].heal == 8);
    character_free(&item_model);

    unsigned zone_count = 0;
    snprintf(path, sizeof(path), "%s/camera.bin", argv[1]);
    CameraZone *zones = stage_camera_load(path, &zone_count);
    assert(zones && zone_count == 44);
    int start_zone = 0;
    for (unsigned i = 0; i < zone_count; i++)
        start_zone |= zones[i].box[0] <= level.spawns[0][1] && level.spawns[0][1] <= zones[i].box[2] &&
                      (zones[i].flags & 1);
    assert(start_zone);
    /* The stage end (MN9HostPlayerTrigger_1 starts the boss scene) and RTD06MilitaryBase. */
    StageInfo info;
    snprintf(path, sizeof(path), "%s/stage.bin", argv[1]);
    assert(stage_info_load(&info, path) == 0 && info.has_goal);
    assert(info.goal[0] > 95400 && info.goal[2] < 95900 && stage_goal_reached(&info, 95680, 100) &&
           !stage_goal_reached(&info, 90000, 100));
    const ResultThresholds *thr = &info.thresholds;
    assert(thr->table[RESULT_TIME].count == 13 && thr->table[RESULT_TIME].row[0].limit == 420);
    assert(result_table_rank(thr, 76500) == 1 && result_table_rank(thr, 47249) == 7 && result_table_rank(thr, 0) == 13);
    assert(result_table_bonus(thr, RESULT_TIME, 419.5f) == 10000 && result_table_bonus(thr, RESULT_DEFEAT, 96) == 10000);
    int checkpoints = 0, kills = 0;
    for (uint32_t i = 0; i < level.volume_count; i++) {
        checkpoints += level.volumes[i].type == VOLUME_CHECKPOINT;
        kills += level.volumes[i].type == VOLUME_KILL;
    }
    assert(checkpoints >= 7 && kills >= 1);
    {
        /* Battalion's arena: floor and ceiling found in the level around Note_6, the boss trigger inside it. */
        Player p;
        player_init(&p, &level, NULL, 0);
        BossBs05 b;
        bs05_init_stage(&b, &p.grid, &level, NULL);
        printf("bs05 arena y %.0f..%.0f floor %.1f ceiling %.1f\n", b.arena[0], b.arena[2], b.arena[1], b.arena[3]);
        /* Note_6 floats about 80 above the ground like the PlayerStarts; the camera zone tops out at 688. */
        assert(b.arena[1] < BS05_SPAWN_Z && b.arena[1] > BS05_SPAWN_Z - 120.0f);
        assert(b.arena[3] > b.arena[1] + BS05_HEIGHT + 100.0f && b.arena[3] < 700.0f);
        assert(info.goal[2] > b.arena[0] && info.goal[0] < BS05_ARENA_Y1);
        player_free(&p);
    }
    Camera cam = {0};
    cam.zones = zones;
    cam.zone_count = zone_count;
    camera_snap(&cam, level.plane_x, level.spawns[0][1], level.spawns[0][2] - 80, 1);
    /* The start zone's left limit holds the view's left edge (at the volume's near face) at the stage entrance. */
    assert(cam.zone > 0 && (zones[cam.zone - 1].flags & CAMERA_ZONE_FRAMING));
    const CameraZone *start = &zones[cam.zone - 1];
    assert(cam.pos[1] >= start->box[0] + (start->view[3] - cam.pos[0]) / VIEW_SX - 0.1f);

    int placed_count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", argv[1]);
    EnemyPlacement *placed = stage_enemies_load(path, &placed_count);
    assert(placed && placed_count == 84);
    int per_type[ENEMY_TYPES] = {0}, first_zk01 = -1, ceilings = 0, fixed_pods = 0, missiles = 0, sleepers = 0;
    int pod_missiles = 0;
    for (int i = 0; i < placed_count; i++) {
        const int type = enemy_type_named(placed[i].type);
        assert(type >= 0);
        per_type[type]++;
        if (type == ENEMY_ZK01) {
            assert((placed[i].flags & 1) && placed[i].facing < 0);
            if (first_zk01 < 0) first_zk01 = i;
        }
        ceilings += type == ENEMY_ZK02 && (placed[i].flags >> 8 & 3) == 1;
        fixed_pods += type == ENEMY_ZK03 && (placed[i].flags >> 8 & 3) == 0;
        pod_missiles += type == ENEMY_ZK03 && (placed[i].flags >> 10 & 1);  /* Zk03_Archetype MyBullet (an import) */
        missiles += type == ENEMY_ZK22 && (placed[i].flags >> 8 & 1);
        sleepers += type == ENEMY_ZK24 && (placed[i].flags >> 8 & 1);
    }
    assert(per_type[ENEMY_ZK01] == 7 && per_type[ENEMY_ZK02] == 15 && per_type[ENEMY_ZK03] == 19);
    assert(per_type[ENEMY_ZK22] == 21 && per_type[ENEMY_ZK23] == 7 && per_type[ENEMY_ZK24] == 15);
    printf("zk02 ceilings %d, zk03 fixed %d, zk22 missile %d, zk24 sleepers %d\n", ceilings, fixed_pods, missiles,
           sleepers);
    assert(ceilings == 12 && fixed_pods == 10 && missiles == 4 && sleepers == 7 && pod_missiles == 19);
    Character zk01;
    assert(character_load(&zk01, argv[2], error, sizeof(error)) == 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK01] = &zk01};
    static Enemies enemies;
    enemies_init_stage(&enemies, &level, models, placed, placed_count);
    assert(enemies.count == 7 && enemies.e[0].dont_move &&
           fabsf(enemies.e[0].spawn_y - placed[first_zk01].pos[1]) < 0.01f);
    /* The Tutorial's model tail (its own Zk01 placements) stays out. */
    enemies_init(&enemies, &level, models);
    assert(enemies.count == 2);
    {
        static Character wave_models[2];
        const char *names[2] = {"zk24", "zk22"};
        const int types[2] = {ENEMY_ZK24, ENEMY_ZK22};
        const Character *models[ENEMY_TYPES] = {[ENEMY_ZK01] = &zk01};
        for (int index = 0; index < 2; index++) {
            snprintf(path, sizeof(path), "%s/../../%s.bin", argv[1], names[index]);
            assert(character_load(&wave_models[index], path, error, sizeof(error)) == 0);
            models[types[index]] = &wave_models[index];
        }
        static Enemies waves;
        static Crates walls;
        enemies_init_stage(&waves, &level, models, NULL, 0);
        Player player;
        player_init(&player, &level, NULL, 0);
        player.respawn_pending = 0;
        player.y = 45200;
        player.z = 0;
        MilitaryBase base;
        military_base_reset(&base, 0, -1, -1);
        int spawned = 0;
        int sentry_checked = 0;
        int locked_frames = 0;
        for (int frame = 0; frame < 1800 && base.state != 2; frame++) {
            const int before = base.next;
            military_base_update(&base, &player, &level, &waves, &walls, &player.grid, 0, 1, NULL, 1.0f / 60);
            if (frame == 0) {
                /* MN9HostPlayerTrigger_0: the entrance door closes, PlayerDemo for Delay_1, both doors on the floor. */
                assert(base.ready && base.state == 1 && !base.doors[0].open && !base.doors[1].open);
                for (int door = 0; door < MIB_DOORS; door++)
                    assert(base.door_floor[door] >= mib_door_pos[door][2] - 64 &&
                           base.door_floor[door] <= mib_door_pos[door][2] + 64);
            }
            locked_frames += military_base_locks_input(&base);
            spawned += base.next - before;
            if (base.state == 1) assert(walls.wall_count == 2);
            if (before == 4 && base.next > before) {
                Enemy *sentry = &waves.e[base.slots[0]];
                assert(sentry->type == ENEMY_ZK01 && sentry->dont_move && sentry->spawn_z == 96);
                player.y = sentry->y - 300;
                player.z = 0;
                player.unlimited_life = 1;
                for (int tick = 0; tick < 180; tick++)
                    enemies_update(&waves, &player, &level, &player.grid, 1.0f / 60);
                const float floor = collide_down(&player.grid, &level, player.y, 128, -128);
                assert(COLLIDE_HIT_GROUND(floor));
                assert(sentry->grounded && fabsf(sentry->z - (floor + 64)) < 32);
                player.y = sentry->y + 80;
                player.z = floor;
                for (int tick = 0; tick < 600 && sentry->shield_y >= sentry->y; tick++)
                    enemies_update(&waves, &player, &level, &player.grid, 1.0f / 60);
                assert(sentry->shield_y < sentry->y);
                const float shot_z = player.z + 64;
                assert(collide_side(&player.grid, &level, shot_z, player.y, sentry->y - 80) == sentry->y - 80);
                player.shots[0] = (Shot){.active = 1, .swept = 1, .dir = -1, .previous_y = player.y,
                                        .previous_z = shot_z, .pos = {0, sentry->y - 80, shot_z}};
                enemies_update(&waves, &player, &level, &player.grid, 1.0f / 60);
                assert(enemy_weakened(sentry));
                player.dashing = 1;
                enemies_update(&waves, &player, &level, &player.grid, 1.0f / 60);
                assert(!sentry->alive);
                int absorbed = 0;
                for (int event = 0; event < waves.event_count; event++)
                    absorbed |= waves.events[event].type == EEV_ABSORB && waves.events[event].enemy == base.slots[0];
                assert(absorbed);
                player.dashing = 0;
                player.y = 45200;
                sentry_checked++;
            }
            for (int index = 0; index < waves.count; index++) waves.e[index].alive = 0;
        }
        assert(base.state == 2 && base.wave == 3 && spawned == 16 && walls.wall_count == 0 && sentry_checked == 1);
        assert(locked_frames >= 119 && locked_frames <= 121 && base.doors[1].open && !base.doors[0].open);
        /* The boss corridor: MN9HostPlayerTrigger_5 opens its door, _2 closes it behind Beck for Delay_8; mib15's
           trigger opens the boss room door and walks Beck to Note_2, where it shuts. */
        player.y = 93000;
        military_base_update(&base, &player, &level, &waves, &walls, &player.grid, 0, 1, NULL, 1.0f / 60);
        assert(base.corridor == 1 && base.doors[2].open && !military_base_locks_input(&base));
        player.y = 93450;
        military_base_update(&base, &player, &level, &waves, &walls, &player.grid, 0, 1, NULL, 1.0f / 60);
        assert(base.corridor == 2 && !base.doors[2].open && military_base_locks_input(&base) && walls.wall_count == 1);
        for (int tick = 0; tick < 31; tick++)
            military_base_update(&base, &player, &level, &waves, &walls, &player.grid, 0, 1, NULL, 1.0f / 60);
        assert(!military_base_locks_input(&base));
        player.y = 95500;
        military_base_update(&base, &player, &level, &waves, &walls, &player.grid, 0, 1, NULL, 1.0f / 60);
        PlayerInput walk = {0};
        military_base_input(&base, &walk);
        assert(base.boss_door == 1 && base.doors[3].open && military_base_walking(&base) && walk.move == 1.0f);
        float door_t, door_model[12];
        assert(military_base_door_pose(&base, 95600, 0, &door_t, door_model) && door_model[10] == mib_door_pos[2][1]);
        assert(military_base_door_pose(&base, 95600, 1, &door_t, door_model) && door_model[10] == mib_door_pos[3][1]);
        assert(!military_base_door_pose(&base, 95600, 2, &door_t, door_model) &&
               !military_base_door_pose(&base, 63000, 0, &door_t, door_model));
        player.y = MIB_BOSS_NOTE2_Y;
        military_base_update(&base, &player, &level, &waves, &walls, &player.grid, 0, 0, NULL, 1.0f / 60);
        assert(base.boss_door == 2 && !base.doors[3].open && !military_base_locks_input(&base));
        player_free(&player);
        for (int index = 0; index < 2; index++) character_free(&wave_models[index]);
    }
    if (argc == 8) mib_enemies_run(&level, placed, placed_count, argv + 3);
    if (argc == 8) mib_zk23_container(&level, placed, placed_count, argv[1], argv[6]);

    /* Kinds by frequency (tools/export_stage.py crate_archetypes): 27 iron, then 14 wooden. */
    Character iron, wood;
    static Crates crates;
    snprintf(path, sizeof(path), "%s/crates0.bin", argv[1]);
    assert(character_load(&iron, path, error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/crates1.bin", argv[1]);
    assert(character_load(&wood, path, error, sizeof(error)) == 0);
    assert(crates_init(&crates, &iron) == 0 && crates.count == 27 && crates.health == 24);
    assert(crates.kinds[0].half_width > 95 && crates.kinds[0].half_width < 102);
    assert(crates_add_kind(&crates, &wood) == 1 && crates.count == 41 && crates.kinds[1].health == 8);

    AudioBank bank;
    snprintf(path, sizeof(path), "%s/audio.bin", argv[1]);
    assert(audio_load(&bank, path, error, sizeof(error)) == 0 && audio_find_music(&bank, "stage") == 0);
    assert(bank.music[0].track_count >= 1);
    AudioMixer mixer;
    AudioBank empty = {0};
    audio_init(&mixer, &empty);
    audio_music_bank(&mixer, &bank);
    audio_play_music(&mixer, 0);
    int16_t out[2048 * 2];
    int loud = 0;
    for (int block = 0; block < 32; block++) {
        audio_mix(&mixer, out, 2048);
        for (int k = 0; k < 2048 * 2; k++) loud |= out[k] != 0;
    }
    assert(loud);
    audio_music_bank(&mixer, NULL);

    /* Opening, conditional support, and powered-up boss dialogue with stage-bank voices. */
    StageDialogue dlg;
    snprintf(path, sizeof(path), "%s/dialogue.bin", argv[1]);
    /* 12 messages, SeqAct_BsWinMessage's two lines (MS0014 / MS0015) and SeqAct_BsDefeatMessage's MS0013. */
    assert(stage_dialogue_load(&dlg, path) == 0 && dlg.message_count == 15 && dlg.page_count == 28);
    {
        int defeat = 0, defeated = 0;
        for (int i = 0; i < dlg.message_count; i++) {
            defeat += dlg.messages[i].kind == DIALOGUE_DEFEAT;
            defeated += dlg.messages[i].kind == DIALOGUE_DEFEATED && dlg.messages[i].id == 13 && dlg.messages[i].boss;
        }
        assert(defeat == 2 && defeated == 1);
    }
    const DialogueMessage *ms0 = &dlg.messages[dialogue_index(&dlg, 0)];
    assert(ms0->kind == DIALOGUE_START && fabsf(ms0->delay - 2.0f) < 0.01f && !ms0->boss);
    assert(dlg.messages[dialogue_index(&dlg, 1)].kind == DIALOGUE_AFTER && dlg.messages[dialogue_index(&dlg, 1)].after == 0);
    assert(dlg.messages[dialogue_index(&dlg, 3)].flags & DIALOGUE_CONDITIONAL);  /* WaterWorksCleared */
    {
        StageDialogueRun run;
        stage_dialogue_reset(&run, &dlg, NULL, &bank);
        const DialogueMessage *cryo = &dlg.messages[dialogue_index(&dlg, 3)];
        assert(!dialogue_allowed(&run, cryo));
        run.conditions = DIALOGUE_WATERWORKS;
        assert(dialogue_allowed(&run, cryo));
        stage_dialogue_combat(&run);
        assert(run.wait[dialogue_index(&dlg, 11)] == 0 && !stage_dialogue_boss_busy(&run));
        stage_dialogue_cancel_boss(&run);
        assert(run.wait[dialogue_index(&dlg, 11)] < 0);
    }
    assert(dlg.messages[dialogue_index(&dlg, 8)].kind == DIALOGUE_BOSS && dlg.messages[dialogue_index(&dlg, 9)].boss);
    assert(dlg.messages[dialogue_index(&dlg, 10)].kind == DIALOGUE_SCRIPTED && arena_boss_card_message(STAGE_MILITARY_BASE) == 10);
    const MessagePage *first_page = &dlg.pages[ms0->first];
    assert(!strcmp(first_page->name, "Beck") && !strcmp(first_page->text, "What is this place?") &&
           first_page->window == MSG_WINDOW_CAPTION);
    for (int i = 0; i < dlg.page_count; i++) assert(audio_find_cue(&bank, dlg.pages[i].cue) >= 0);
    {
        Player p;
        player_init(&p, &level, NULL, 0);
        StageDialogueRun run;
        stage_dialogue_reset(&run, &dlg, NULL, &bank);
        int opened[DIALOGUE_MAX], count = 0, last = -1, ended_count = 0, previous_end = -1;
        const float dt = 1.0f / 60.0f;
        for (int f = 0; f < 60 * 60; f++) {
            stage_dialogue_update(&run, NULL, &p, 1, dt);
            if (run.ended_id >= 0) {
                assert(previous_end < 0 && run.ended_id == ended_count);
                ended_count++;
            }
            previous_end = run.ended_id;
            if (run.current >= 0 && run.current != last) opened[count++] = dlg.messages[run.current].id;
            last = run.current;
            if (f == 30 * 60) {  /* into MS0002's trigger, later MS0003's (WaterWorks not cleared: silent) */
                const DialogueMessage *m = &dlg.messages[dialogue_index(&dlg, 2)];
                p.y = (m->box[0] + m->box[2]) * 0.5f, p.z = m->box[1] + 10.0f;
            }
            if (f == 45 * 60) {
                const DialogueMessage *m = &dlg.messages[dialogue_index(&dlg, 3)];
                p.y = (m->box[0] + m->box[2]) * 0.5f, p.z = m->box[1] + 10.0f;
            }
        }
        assert(count == 3 && opened[0] == 0 && opened[1] == 1 && opened[2] == 2 && ended_count == 3);
        stage_dialogue_boss(&run);
        assert(stage_dialogue_boss_busy(&run));
        count = 0;
        for (int f = 0; f < 60 * 60 && stage_dialogue_boss_busy(&run); f++) {
            stage_dialogue_update(&run, NULL, &p, 0, dt);  /* the boss scene plays while Beck is held */
            if (run.current >= 0 && run.current != last) opened[count++] = dlg.messages[run.current].id;
            last = run.current;
        }
        assert(!stage_dialogue_boss_busy(&run) && count == 2 && opened[0] == 8 && opened[1] == 9);
        stage_dialogue_reset(&run, &dlg, NULL, &bank);
        assert(!stage_dialogue_skip(&run, NULL, 1));
        stage_dialogue_update(&run, NULL, &p, 1, 2.1f);
        assert(run.current == dialogue_index(&dlg, 0));
        /* While Beck plays the button stays a jump. */
        assert(!stage_dialogue_skip(&run, NULL, 0) && message_active(&run.msg));
        assert(stage_dialogue_skip(&run, NULL, 1) && !message_active(&run.msg) && run.current == -1);
        assert(run.wait[dialogue_index(&dlg, 1)] >= 0);
        stage_dialogue_update(&run, NULL, &p, 1, dt);
        assert(run.current == dialogue_index(&dlg, 1));
        assert(stage_dialogue_skip(&run, NULL, 1));
        stage_dialogue_boss(&run);
        assert(stage_dialogue_skip(&run, NULL, 0) && !stage_dialogue_boss_busy(&run));
        stage_dialogue_boss(&run);
        for (int frame = 0; frame < 600 && run.current < 0; frame++)
            stage_dialogue_update(&run, NULL, &p, 0, dt);
        assert(run.current >= 0 && dlg.messages[run.current].boss);
        assert(stage_dialogue_skip(&run, NULL, 0) && !stage_dialogue_boss_busy(&run));
        for (int index = 0; index < dlg.message_count; index++)
            if (dlg.messages[index].boss) assert(run.done[index] && run.wait[index] < 0);
        player_free(&p);
    }
    /* A stage voice through the cue bank; dropping the bank stops it (the stream points into the bank). */
    audio_cue_bank(&mixer, &bank);
    audio_play_bank_cue(&mixer, audio_find_cue(&bank, dlg.pages[0].cue), 1.0f);
    loud = 0;
    for (int block = 0; block < 8; block++) {
        audio_mix(&mixer, out, 2048);
        for (int k = 0; k < 2048 * 2; k++) loud |= out[k] != 0;
    }
    assert(loud);
    StageDialogueRun skipped_voice;
    stage_dialogue_reset(&skipped_voice, &dlg, NULL, &bank);
    skipped_voice.current = dialogue_index(&dlg, 0);
    message_open(&skipped_voice.msg, NULL, dlg.pages, ms0->first, ms0->count);
    msg_show(&skipped_voice.msg, &mixer, ms0->first);
    audio_mix(&mixer, out, 2048);
    const int voice_cue = AUDIO_BANK_CUE + audio_find_cue(&bank, first_page->cue);
    int active_voice = 0;
    for (int channel = 0; channel < AUDIO_VOICES; channel++)
        if (mixer.voices[channel].cue == voice_cue)
            active_voice |= mixer.voices[channel].stream != NULL || mixer.voices[channel].pcm != NULL;
    assert(active_voice && stage_dialogue_skip(&skipped_voice, &mixer, 1));
    audio_mix(&mixer, out, 2048);
    for (int channel = 0; channel < AUDIO_VOICES; channel++)
        if (mixer.voices[channel].cue == voice_cue)
            assert(!mixer.voices[channel].stream && !mixer.voices[channel].pcm);
    audio_cue_bank(&mixer, NULL);
    for (int k = 0; k < AUDIO_VOICES; k++) assert(!mixer.voices[k].stream && !mixer.voices[k].pcm);
    stage_dialogue_free(&dlg);
    audio_shutdown(&mixer);
    audio_free(&bank);

    character_free(&wood);
    character_free(&iron);
    character_free(&zk01);
    free(placed);
    free(zones);
    level_free(&level);
    puts("stage package: ok");
    return 0;
}
