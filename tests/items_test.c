/* Health items (src/items.h) with the exported items.bin: placements, touch pickup heals, a restart restores them. */
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "items.h"
#include "support_npc.h"

static void oil_support(const char *items_path, const char *robot_path, const char *level_path) {
    Character model = {0}, robot = {0};
    Level level = {0};
    char error[256];
    assert(character_load(&model, items_path, error, sizeof(error)) == 0);
    assert(character_load(&robot, robot_path, error, sizeof(error)) == 0);
    assert(level_load(&level, level_path, error, sizeof(error)) == 0 && level.spawn_count > 6);
    Items items;
    assert(items_init(&items, &model) == 0);
    SupportNpcs npcs;
    support_npcs_init(&npcs, &model);
    assert(npcs.count == 10);

    /* MN9Spt01Pawn_Place_0: the only robot on a first attempt, removed on a restart at checkpoint 6. */
    support_npcs_respawn(&npcs, level.spawns[0][1], 0);
    int boss = -1;
    for (int i = 0; i < npcs.count; i++) {
        if (npcs.state[i] == SUPPORT_GONE) continue;
        assert(boss == -1 && npcs.place[i].boss && !npcs.place[i].retry && npcs.state[i] == SUPPORT_WAIT);
        boss = i;
    }
    assert(boss >= 0 && npcs.phase == 0);
    const SupportPlace *place = &npcs.place[boss];
    assert(fabsf(place->pos[1] - 76760.0f) < 0.1f && fabsf(place->pos[2] - 1756.0f) < 0.1f);
    assert(support_npc_pose(&npcs, &robot, boss).clip >= 0);

    const float near[3] = {level.plane_x, place->pos[1] - 250.0f, place->pos[2]};
    support_npcs_update(&npcs, &robot, near, 1.0f / 60);
    assert(npcs.state[boss] == SUPPORT_DROP && support_npc_pose(&npcs, &robot, boss).clip >= 0);
    int drops = 0;
    for (int frame = 0; frame < 360; frame++) {
        support_npcs_update(&npcs, &robot, near, 1.0f / 60);
        if (npcs.dropped & (1u << boss)) {
            const unsigned rolls[3] = {0};
            drops += support_drop(&npcs, boss, &items, level.plane_x, rolls);
        }
    }
    assert(drops == 1 && npcs.state[boss] == SUPPORT_GONE);

    support_npcs_respawn(&npcs, level.spawns[0][1], 0);
    assert(npcs.state[boss] == SUPPORT_WAIT);
    support_npcs_respawn(&npcs, level.spawns[6][1], 1);
    assert(npcs.phase == 1 && npcs.state[boss] == SUPPORT_GONE);
    level_free(&level);
    character_free(&robot);
    character_free(&model);
    puts("Oil Platform support robot test passed");
}

static int has_event(const Player *p, int type) {
    for (int i = 0; i < p->event_count; i++) if (p->events[i].type == type) return 1;
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 4) {
        oil_support(argv[1], argv[2], argv[3]);
        return 0;
    }
    assert(argc == 2);
    static Character model;
    char error[256];
    assert(character_load(&model, argv[1], error, sizeof(error)) == 0);
    static Items s;
    assert(items_init(&s, &model) == 0 && s.count - s.placed_one_ups == 9 && s.clip >= 0);
    int medium = 0, small = 0;
    for (int i = 0; i < 9; i++) {
        medium += s.it[i].body == CHAR_BODY_NORMAL && s.it[i].heal == 8;    /* Item_HealthM */
        small += s.it[i].body == CHAR_BODY_DASH && s.it[i].heal == 2;       /* Item_HealthS */
        if (i) assert(s.it[i].pos[1] >= s.it[i - 1].pos[1]);
    }
    assert(medium == 4 && small == 5);
    assert(fabsf(s.it[0].pos[1] - 17843.0f) < 1.0f && s.it[0].height == 46.0f);  /* the item on the box */

    Camera camera = {.pos = {-2100, 64000, 838}};
    View view;
    camera_view(&camera, &view);
    assert(items_visible(&s, 0, &view, &camera) == 0);
    camera.pos[1] = s.it[0].pos[1];
    camera.pos[2] = s.it[0].pos[2];
    camera_view(&camera, &view);
    assert(items_visible(&s, 0, &view, &camera) == 1);
    s.it[0].taken = 1;
    assert(items_visible(&s, 0, &view, &camera) == 0);
    items_reset(&s);
    assert(items_visible(&s, 0, &view, &camera) == 1);

    static const float floor_seg[][4] = {{0, 0, 100000, 0}};
    static Level lv;
    lv.segments = floor_seg;
    lv.segment_count = 1;
    lv.spawn_count = 1;
    static Player p;
    player_init(&p, &lv, NULL, 0);
    p.respawn_pending = 0;
    p.health = 5;
    p.y = s.it[0].pos[1] + 200.0f;
    p.z = s.it[0].pos[2] - s.it[0].height;
    p.event_count = 0;
    items_update(&s, &p, 1.0f / 60);
    assert(p.health == 5 && !s.it[0].taken && s.event_count == 0);  /* out of reach */
    p.y = s.it[0].pos[1];
    items_update(&s, &p, 1.0f / 60);
    assert(p.health == 13 && s.it[0].taken && s.event_count == 1 && has_event(&p, PEV_HEAL));
    p.event_count = 0;
    items_update(&s, &p, 1.0f / 60);
    assert(p.health == 13 && s.event_count == 0);  /* gone */
    /* Healing stops at the maximum; the item is still used up. */
    p.y = s.it[1].pos[1];
    p.z = s.it[1].pos[2];
    p.health = PLAYER_MAX_HEALTH - 1;
    items_update(&s, &p, 1.0f / 60);
    assert(p.health == PLAYER_MAX_HEALTH && s.it[1].taken);
    /* Beck restarting at a checkpoint brings them back. */
    player_respawn(&p, &lv, 0);
    PlayerInput in = {0};
    player_update(&p, &lv, NULL, &in, 1.0f / 60);
    items_update(&s, &p, 1.0f / 60);
    assert(!s.it[0].taken && !s.it[1].taken);
    player_free(&p);
    character_free(&model);
    puts("items test passed");
    return 0;
}
