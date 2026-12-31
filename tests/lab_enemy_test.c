#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "enemy.h"
#include "support_npc.h"

static Character zk04, zk09;
static void check_mount_pose(const Enemies *enemies, const Enemy *enemy, float floor, float ceiling) {
    float skin[128][12], model[12];
    static LevelVertex vertices[8192];
    enemy_pose(enemies, enemy, skin);
    enemy_model(enemies, enemy, model);
    const Character *character = enemies->models[enemy->type];
    assert(character->vertex_count <= 8192);
    character_skin(character, (const float (*)[12])skin, model, NULL, vertices);
    float low = 1e30f, high = -1e30f;
    for (uint32_t vertex = 0; vertex < character->vertex_count; vertex++) {
        low = fminf(low, vertices[vertex].pos[2]);
        high = fmaxf(high, vertices[vertex].pos[2]);
    }
    const float tolerance = enemy->type == ENEMY_ZK04 ? 4.0f : 1.0f;
    if (low < floor - tolerance || high > ceiling + tolerance)
        fprintf(stderr, "type %d y %.2f z %.2f under %d attached %d state %d: mesh %.2f..%.2f room %.2f..%.2f\n",
                enemy->type, enemy->y, enemy->z, enemy->mount_under, enemy->attached, enemy->state,
                low, high, floor, ceiling);
    assert(low >= floor - tolerance && high <= ceiling + tolerance);
}
static const float room[][4] = {{-2000, 0, 2000, 0}, {-2000, 512, 2000, 512}, {1000, 0, 1000, 512}};

/* The original 8-unit march of the barrier beam; the game now uses a single ray. */
static void check_barrier_length(const CollisionGrid *grid, const Level *level, const Enemy *enemy) {
    if (!enemy->barrier) return;
    const float dz = enemy->mount_under ? -1.0f : 1.0f, *from = enemy->barrier_from;
    float expected = 384.0f;
    for (float distance = 0.0f; distance < 384.0f; distance += 8.0f) {
        const float end = fminf(distance + 8.0f, 384.0f), z0 = from[2] + dz * distance, z1 = from[2] + dz * end;
        const float hit = dz > 0 ? collide_up(grid, level, from[1], z0, z1) : collide_down(grid, level, from[1], z0, z1);
        if (dz > 0 ? COLLIDE_HIT_CEILING(hit) : COLLIDE_HIT_GROUND(hit)) {
            expected = distance + (hit - z0) / dz;
            break;
        }
    }
    assert(fabsf((enemy->barrier_to[2] - from[2]) * dz - expected) < 0.01f);
}

/* A copied Enemies is a different cache owner, so its pose is computed afresh. */
static void check_pose_cache(const Enemies *enemies, int index) {
    static Enemies copy;
    static float cached[128][12], fresh[128][12];
    copy = *enemies;
    enemy_pose(enemies, &enemies->e[index], cached);
    enemy_pose(&copy, &copy.e[index], fresh);
    assert(memcmp(cached, fresh, enemies->models[enemies->e[index].type]->bone_count * sizeof(fresh[0])) == 0);
}

static void fixture(Player *player, Level *level, Enemies *enemies) {
    *level = (Level){0};
    level->segments = room;
    level->segment_count = 3;
    level->spawn_count = 1;
    level->spawns[0][1] = -500;
    level->spawns[0][2] = 64;
    player_init(player, level, NULL, 0);
    player->unlimited_life = 1;
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK04] = &zk04, [ENEMY_ZK09] = &zk09};
    enemies_init(enemies, level, models);
}

static void step(Player *player, const Level *level, Enemies *enemies) {
    const PlayerInput input = {0};
    player_update(player, level, NULL, &input, 1.0f / 60.0f);
    enemies_update(enemies, player, level, &player->grid, 1.0f / 60.0f);
}

static void floor_enemy(void) {
    Player player;
    Level level;
    static Enemies enemies;
    fixture(&player, &level, &enemies);
    assert(enemies.count == 14);
    assert(fabsf(enemies.e[0].spawn_y - 44736.0f) < 0.1f);
    enemies.count = 0;
    const int index = enemies_spawn_plain(&enemies, ENEMY_ZK04, 0, 60, 1, &player);
    assert(index >= 0);
    int forward = 0, backward = 0, turned = 0;
    for (int frame = 0; frame < 1200; frame++) {
        step(&player, &level, &enemies);
        const Enemy *enemy = &enemies.e[index];
        forward |= enemy->state == EST_MOVE;
        backward |= enemy->state == EST_BACK;
        turned |= enemy->facing < 0;
        assert(enemy->y <= 966.01f && enemy->z >= 59.99f);
    }
    assert(forward && backward && turned);
    /* bCanGotoStateDamage stays on at Normal: a hit stops it, but not while frozen. */
    Enemy *hit = &enemies.e[index];
    for (int frame = 0; frame < 600 && !(hit->state == EST_MOVE && fabsf(hit->vy) > 300.0f); frame++)
        step(&player, &level, &enemies);
    assert(hit->state == EST_MOVE);
    hit->freeze = 1.0f;
    enemy_damage(&enemies, index, 1, 1, 0);
    assert(hit->state == EST_MOVE);
    hit->freeze = 0.0f;
    enemy_damage(&enemies, index, 1, 1, 0);
    assert(hit->state == EST_DAMAGE && hit->vy == 0.0f);
    for (int frame = 0; frame < 180 && hit->state != EST_MOVE; frame++) step(&player, &level, &enemies);
    assert(hit->state == EST_MOVE);
    enemy_weaken(&enemies, index);
    const float stopped = enemies.e[index].y;
    for (int frame = 0; frame < 120; frame++) step(&player, &level, &enemies);
    assert(fabsf(enemies.e[index].y - stopped) < 0.01f);
    fixture(&player, &level, &enemies);
    enemies.e[0].alive = 0;
    enemies_reset(&enemies);
    assert(enemies.e[0].alive && enemies.e[0].facing == 1);
}

static void laser_enemy(int under) {
    Player player;
    Level level;
    static Enemies enemies;
    fixture(&player, &level, &enemies);
    assert(enemies.e[4].type == ENEMY_ZK09 && !enemies.e[4].mount_under);
    assert(enemies.e[5].mount_under);
    enemies.count = 0;
    const int index = enemies_spawn_plain(&enemies, ENEMY_ZK09, 0, under ? 5 : 507, -1, &player);
    Enemy *enemy = &enemies.e[index];
    enemy->mount_under = under;
    enemy->spawned = 0;
    enemies_reset(&enemies);
    player.y = player.previous_y = -300;
    player.z = player.previous_z = 192;
    int moved = 0, attack = 0;
    for (int frame = 0; frame < 600; frame++) {
        player.event_count = 0;
        enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60.0f);
        moved |= enemy->state == EST_MOVE;
        attack |= enemy->state == EST_ATTACK && enemy->laser_length > 0.0f;
        assert(enemy->z >= 69.99f && enemy->z <= 442.01f);
        assert(enemy->laser_length <= 533.01f);
        check_barrier_length(&player.grid, &level, enemy);
        if (frame % 7 == 0) check_pose_cache(&enemies, index);
        if (frame == 0 || frame == 599) check_mount_pose(&enemies, enemy, 0, 512);
    }
    assert(moved && attack && enemy->barrier && enemy->attached);
    float straight[3], aimed[3];
    enemy->aim = 0.0f;
    assert(enemy_socket(&enemies, enemy, "Fire", straight));
    enemy->aim = 0.3f;
    assert(enemy_socket(&enemies, enemy, "Fire", aimed));
    assert(aimed[2] > straight[2] + 1.0f);
    check_pose_cache(&enemies, index);
    enemy->aim = 0.0f;
    check_pose_cache(&enemies, index);
    enemy->state = EST_ATTACK;
    enemy->state_time = 0.0f;
    enemy->laser_length = 533.0f;
    player.y = player.previous_y = straight[1] - 200.0f;
    player.z = player.previous_z = straight[2] - 64.0f;
    player.unlimited_life = 0;
    player.invincible = player.hurt_time = 0.0f;
    enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60.0f);
    assert(player.health == PLAYER_MAX_HEALTH - 2);
    const float blocked_room[][4] = {{-2000, 0, 2000, 0}, {-2000, 512, 2000, 512},
                                    {straight[1] - 100, -512, straight[1] - 100, 1024}};
    level.segments = blocked_room;
    Player blocked_player;
    player_init(&blocked_player, &level, NULL, 0);
    player.health = PLAYER_MAX_HEALTH;
    player.invincible = player.hurt_time = 0.0f;
    enemies_update(&enemies, &player, &level, &blocked_player.grid, 1.0f / 60.0f);
    assert(player.health == PLAYER_MAX_HEALTH && enemy->laser_to[1] >= straight[1] - 100.01f);
    level.segments = room;
    player.unlimited_life = 1;
    const int health = enemy->health;
    const float barrier_z = (enemy->barrier_from[2] + enemy->barrier_to[2]) * 0.5f;
    player.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .previous_y = -100,
                             .previous_z = barrier_z, .pos = {0, 100, barrier_z}};
    enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60.0f);
    assert(enemy->health == health && !player.shots[0].active);
    player.shots[0].swept = 0;
    enemy_weaken(&enemies, index);
    enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60.0f);
    assert(enemy->laser_length == 0.0f && enemy_weakened(enemy));
    fixture(&player, &level, &enemies);
    enemies.e[4].barrier = 1;
    enemies.e[4].laser_length = 500;
    enemies_reset(&enemies);
    assert(!enemies.e[4].barrier && enemies.e[4].laser_length == 0.0f);
}

/* Normal's times, and a hanging one 512 above the floor notices Beck standing on it. */
static void laser_timing(int under) {
    Player player;
    Level level;
    static Enemies enemies;
    fixture(&player, &level, &enemies);
    enemies.count = 0;
    Enemy *enemy = &enemies.e[enemies_spawn_plain(&enemies, ENEMY_ZK09, 0, under ? 5 : 507, -1, &player)];
    enemy->mount_under = under;
    enemy->spawned = 0;
    enemies_reset(&enemies);
    player.y = player.previous_y = -300;
    player.z = player.previous_z = 0;
    float slow = 0, sign = 0;
    for (int frame = 0; frame < 600 && enemy->state != EST_ATTACK; frame++) {
        enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60.0f);
        if (enemy->state == EST_MOVE && fabsf(enemy->vz) <= 100.01f) slow += 1.0f / 60.0f;
        if (enemy->state == EST_OMEN && enemy->phase) sign += 1.0f / 60.0f;
    }
    assert(enemy->state == EST_ATTACK);
    assert(fabsf(slow - 0.75f) < 0.04f && fabsf(sign - 0.6f) < 0.04f);
}

static void placed_mounts(const char *path) {
    Level level; Player player;
    char error[256];
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    player_init(&player, &level, NULL, 0);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK04]=&zk04, [ENEMY_ZK09]=&zk09};
    static Enemies enemies;
    for (int index = 0; index < 14; index++) {
        enemies_init(&enemies, &level, models);
        enemies.e[0] = enemies.e[index];
        enemies.count = 1;
        Enemy *enemy = &enemies.e[0];
        player.y = player.previous_y = 0;
        player.z = player.previous_z = 0;
        player.unlimited_life = 1;
        enemies_update(&enemies, &player, &level, &player.grid, 1.0f/60);
        if (enemy->type == ENEMY_ZK09) assert(enemy->settled && !enemy->active);
        else {
            player.y = enemy->y + 1000;
            for (int frame = 0; frame < 10; frame++)
                enemies_update(&enemies, &player, &level, &player.grid, 1.0f/60);
            assert(enemy->grounded);
        }
         const float floor = collide_down(&player.grid, &level, enemy->y, enemy->z, enemy->z-500);
         const float ceiling = collide_up(&player.grid, &level, enemy->y, enemy->z, enemy->z+500);
         check_mount_pose(&enemies, enemy, floor, ceiling);
        if (enemy->type == ENEMY_ZK09) {
            player.y = enemy->y - 300;
            player.z = enemy->base_z + (enemy->mount_under ? 125 : -125) - 64;
            for (int frame = 0; frame < 600; frame++)
                enemies_update(&enemies, &player, &level, &player.grid, 1.0f/60);
            assert(enemy->attached);
            check_barrier_length(&player.grid, &level, enemy);
            check_pose_cache(&enemies, 0);
            check_mount_pose(&enemies, enemy, floor, ceiling);
            if (fabsf(enemy->spawn_y - 56256.0f) < 1.0f) {
                float roof = ceiling;
                for (int side = -1; side <= 1; side++) {
                    const float hit = collide_up(&player.grid, &level, enemy->y + side * 40.0f,
                                                 enemy->base_z, enemy->base_z + 600.0f);
                    printf("blockade 7 side %d: ceiling %.2f, center %.2f\n", side, hit, enemy->z);
                    roof = fminf(roof, hit);
                }
                check_mount_pose(&enemies, enemy, floor, roof);
            }
        }
    }
    player_free(&player);
    level_free(&level);
}

static void support_poses(const char *path) {
    Character character;
    char error[256];
    assert(character_load(&character, path, error, sizeof(error)) == 0);
    const int clip = character_clip(&character, "Spt01_Reverse_Stay");
    assert(clip >= 0 && character.bone_count <= 128 && character.vertex_count <= 8192);
    assert(character_clip(&character, "Spt01_Reverse_ItemVomit") >= 0);
    assert(character_clip(&character, "Spt01_Reverse_Exit1") >= 0);
    /* The City's two robots (Place_0, Place_1 bBoss): a first try keeps only the boss robot (SelectPhase 0). */
    SupportNpcs npcs = {0};
    npcs.count = 2;
    npcs.place[0] = (SupportPlace){{152, 39160, 476}, 3.9268436f, 900, -40, 1e30f, 0, 0, 0, 0};
    npcs.place[1] = (SupportPlace){{152, 62510, 540}, 3.9268436f, 900, -40, 1e30f, 0, 0, 1, 0};
    support_npcs_respawn(&npcs, 0, 0);
    assert(npcs.phase == 0 && npcs.state[0] == SUPPORT_GONE && npcs.state[1] == SUPPORT_WAIT);
    support_npcs_respawn(&npcs, 0, 1);  /* a death: phase 1 */
    assert(npcs.phase == 1);
    float player[3] = {152, 38000, 476};
    support_npcs_update(&npcs, &character, player, 1);
    assert(npcs.state[0] == SUPPORT_WAIT && npcs.state[1] == SUPPORT_WAIT);
    assert(support_npc_pose(&npcs, &character, 0).clip == clip);
    player[1] = npcs.place[0].pos[1];
    player[2] += 1000;
    support_npcs_update(&npcs, &character, player, 1);
    assert(npcs.state[0] == SUPPORT_WAIT);
    player[2] -= 1000;
    support_npcs_update(&npcs, &character, player, 0);
    assert(npcs.state[0] == SUPPORT_WAIT);
    support_npcs_update(&npcs, &character, player, 1.0f/60);
    assert(npcs.state[0] == SUPPORT_DROP && npcs.state[1] == SUPPORT_WAIT);
    assert(support_npc_pose(&npcs, &character, 0).clip == character_clip(&character, "Spt01_Reverse_ItemVomit"));
    for (int frame = 0; frame < 45; frame++) support_npcs_update(&npcs, &character, player, 1.0f/60);
    assert(npcs.state[0] == SUPPORT_FLIP);
    unsigned exits = 0;
    for (int frame = 0; frame < 300; frame++) {
        support_npcs_update(&npcs, &character, player, 1.0f/60);
        exits += npcs.exited & 1u;
        assert(!npcs.dropped);
    }
    assert(npcs.state[0] == SUPPORT_GONE && npcs.state[1] == SUPPORT_WAIT && exits == 1);
    support_npcs_respawn(&npcs, 50000, 1);
    assert(npcs.state[0] == SUPPORT_WAIT && npcs.state[1] == SUPPORT_WAIT);
    /* A stage's boss robot (items.bin MN9S): one item of Phase1Boss, then gone after its restart point. */
    SupportNpcs stage = {0};
    stage.count = 1;
    stage.place[0] = (SupportPlace){{143, 86547, 5916}, 3.9268436f, 900, -40, 86200, 0, 0, 1, 0};
    stage.kind[0] = (Item){.body = CHAR_BODY_DASH, .heal = 2, .radius = 22, .height = 30, .scale = 0.7f};
    stage.kind[1] = (Item){.body = CHAR_BODY_NORMAL, .heal = 8, .radius = 22, .height = 46, .scale = 1};
    stage.table[0][0] = (SupportDrop){0, 100};
    stage.table[0][1] = (SupportDrop){1, 50};
    stage.table_count[0] = 2;
    int slots[3];
    const unsigned picks[5] = {0, 99, 100, 149, 150}, want[5] = {0, 0, 1, 1, 0};
    for (int k = 0; k < 5; k++)
        assert(support_lottery(&stage, 0, &picks[k], slots) == 1 && slots[0] == (int)want[k]);
    support_npcs_respawn(&stage, 0, 0);
    float near[3] = {0, 86300, 5900};
    int drops = 0;
    Items items = {0};
    for (int frame = 0; frame < 120; frame++) {
        support_npcs_update(&stage, &character, near, 1.0f/60);
        if (stage.dropped & 1u) {
            const unsigned roll[3] = {120, 0, 0};
            drops += support_drop(&stage, 0, &items, 0, roll);
        }
    }
    assert(drops == 1 && items.count == 1 && items.it[0].body == CHAR_BODY_NORMAL && items.it[0].heal == 8);
    assert(items.it[0].falling && items.it[0].vel[1] == 1000 && items.it[0].vel[0] < -150 && items.it[0].vel[0] > -250);
    assert(fabsf(items.it[0].pos[1] - (86547 - 35.36f)) < 0.1f && fabsf(items.it[0].pos[2] - 5966) < 0.01f);
    items_reset(&items);
    assert(items.count == 0);
    support_npcs_respawn(&stage, 86300, 1);
    assert(stage.state[0] == SUPPORT_GONE);
    support_npcs_respawn(&stage, 80000, 1);
    assert(stage.state[0] == SUPPORT_WAIT);
    /* A Retry robot: only on a restart at its RestartID from five retries on; hops twice, opens, drops two items of
       Retry Phase4 (the 1Up never: not ported), closes and flies off. */
    SupportNpcs retry = {0};
    retry.count = 1;
    retry.place[0] = (SupportPlace){{111, 5000, 33}, 3.9268436f, 900, 8, 1e30f, 4000, 9000, 0, 1};
    retry.kind[4] = (Item){.body = ITEM_BODY_ATTACK, .heal = 30, .radius = 22, .height = 30, .scale = 1};
    retry.kind[6] = (Item){.body = ITEM_BODY_DEFENSE, .heal = 30, .radius = 22, .height = 30, .scale = 1};
    retry.table[9][0] = (SupportDrop){4, 100};
    retry.table[9][1] = (SupportDrop){6, 100};
    retry.table[9][2] = (SupportDrop){7, 20};
    retry.table_count[9] = 3;
    for (int k = 0; k < 4; k++) {
        support_npcs_respawn(&retry, 5000, 1);
        assert(retry.state[0] == SUPPORT_GONE);
    }
    support_npcs_respawn(&retry, 9500, 1);
    assert(retry.phase == 3 && retry.state[0] == SUPPORT_GONE);
    retry.retries = 4;
    support_npcs_respawn(&retry, 5000, 1);
    assert(retry.state[0] == SUPPORT_HOP);
    Items gifts = {0};
    int gift_drops = 0, landed = 0;
    for (int frame = 0; frame < 600; frame++) {
        support_npcs_update(&retry, &character, near, 1.0f/60);
        landed += retry.state[0] == SUPPORT_LAND && retry.time[0] == 0.0f;
        if (retry.dropped & 1u) {
            const unsigned roll[3] = {150, 0, 0};
            gift_drops += support_drop(&retry, 0, &gifts, 0, roll);
        }
    }
    assert(landed == SUPPORT_HOPS && gift_drops == 2 && retry.state[0] == SUPPORT_GONE);
    assert(gifts.it[0].body == ITEM_BODY_DEFENSE && gifts.it[1].body == ITEM_BODY_ATTACK);
    float skin[128][12], model[12];
    static LevelVertex vertices[8192];
    for (int npc = 0; npc < npcs.count; npc++) {
        support_npc_model(&npcs, npc, model);
        assert(model[0] < 0 && model[1] > 0 && model[3] < 0 && model[4] < 0);
        assert(fabsf(model[11] - (npcs.place[npc].pos[2]-32)) < 0.01f);
        for (int frame = 0; frame < 60; frame++) {
            const AnimLayer layer = {clip, frame / 60.0f, 1};
            character_pose(&character, NULL, &layer, 1, NULL, 0, 0, skin);
            character_skin(&character, (const float (*)[12])skin, model, NULL, vertices);
            float low = 1e30f, high = -1e30f;
            for (uint32_t vertex = 0; vertex < character.vertex_count; vertex++) {
                low = fminf(low, vertices[vertex].pos[2]);
                high = fmaxf(high, vertices[vertex].pos[2]);
            }
            assert(high-low > 50 && high-low < 300);
            assert(low > model[11]-120 && high < model[11]+200);
        }
    }
    character_free(&character);
}

int main(int argc, char **argv) {
    char error[256];
    assert(argc >= 3);
    if (character_load(&zk04, argv[1], error, sizeof(error))) { puts(error); return 1; }
    if (character_load(&zk09, argv[2], error, sizeof(error))) { puts(error); return 1; }
    floor_enemy();
    laser_enemy(0);
    laser_enemy(1);
    laser_timing(0);
    laser_timing(1);
    if (argc > 3) placed_mounts(argv[3]);
    if (argc > 4) support_poses(argv[4]);
    character_free(&zk04);
    character_free(&zk09);
    puts("lab enemies ok");
    return 0;
}