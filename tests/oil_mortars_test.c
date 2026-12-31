#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "stage_package.h"

static void check(const Level *level, const Character *model, const char *path) {
    int count;
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed);
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK11] = model};
    static Enemies enemies;
    static Player player;
    enemies_init_stage(&enemies, level, models, placed, count);
    free(placed);
    player_init(&player, level, NULL, 0);
    player.y = 27400;
    player.z = 1664;
    int mortars = 0;
    for (int i = 0; i < enemies.count; i++) mortars += enemies.e[i].story == 3 && enemies.e[i].spawn_y < 34000;
    assert(mortars == 5);
    for (int f = 0; f < 120; f++) {
        enemies_update(&enemies, &player, level, &player.grid, 1.0f / 60.0f);
        for (int i = 0; i < enemies.event_count; i++) {
            const EnemyEvent *event = &enemies.events[i];
            assert(event->type != EEV_ZK11_SHOT || event->pos[0] < level->plane_x + 1000);
        }
    }
    player.y = 28214;
    int saw_launch[ENEMY_MAX] = {0}, rising = 0, falling = 0;
    for (int f = 0; f < 180; f++) {
        enemies_update(&enemies, &player, level, &player.grid, 1.0f / 60.0f);
        for (int i = 0; i < enemies.event_count; i++) {
            const EnemyEvent *event = &enemies.events[i];
            if (event->type == EEV_ZK11_SHOT && enemies.e[event->enemy].story == 3) {
                assert(event->pos[0] > level->plane_x + 1000);
                saw_launch[event->enemy] = 1;
            }
            if (event->type != EEV_FIRE) continue;
            const EnemyBullet *shot = &enemies.bullets[event->bullet];
            if (shot->fx_kind != BULLET_FX_ZK11 || shot->vy != 0) continue;
            if (shot->vz > 0) {
                assert(event->pos[0] > level->plane_x + 1000);
                rising++;
            } else {
                assert(fabsf(event->pos[0] - level->plane_x) < .1f && shot->damage == 2);
                falling++;
            }
        }
    }
    int launched = 0;
    for (int i = 0; i < enemies.count; i++) launched += saw_launch[i];
    assert(launched == 5 && rising >= 5 && falling >= 5);
    player_free(&player);
}

int main(int argc, char **argv) {
    assert(argc == 3);
    char path[1024], error[256];
    Level level;
    Character model;
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    assert(character_load(&model, argv[2], error, sizeof(error)) == 0);
    snprintf(path, sizeof(path), "%s/enemies.bin", argv[1]);
    check(&level, &model, path);
    snprintf(path, sizeof(path), "%s/enemies_ray.bin", argv[1]);
    check(&level, &model, path);
    character_free(&model);
    level_free(&level);
    puts("Oil Platform: five mortars launch from the background and rain on the gameplay plane in both layouts");
    return 0;
}
