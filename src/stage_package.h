#ifndef MN9_STAGE_PACKAGE_H
#define MN9_STAGE_PACKAGE_H
/* A Mighty stage's own package (tools/export_stage.py): <dir>/level.bin, audio.bin (music 'stage'), camera.bin
   (MN9Z v1: count, then box y0 z0 y1 z1, flags, priority, speed per MN9CameraLimits volume; v2 appends the view:
   extra offset X, Z, pitch and the limit box's near face X; v3 appends the limit box; v4 the too-tall priority,
   forced zoom, zoom and rotation speed) and enemies.bin. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "enemy.h"
#include "file_io.h"
#include "stage_result.h"
#include "stage_select.h"
#include "viewer.h"

static inline int stage_kill_floor_damage(int stage) {
    /* Highway's asphalt and the challenge maps' pits use the original lethal kill volumes; challenge 20's are spikes. */
    return stage == STAGE_HIGHWAY || (stage_is_challenge(stage) && stage != STAGE_CHALLENGE + 20 - 1)
        ? KILL_FLOOR_OFF : KILL_FLOOR_SPIKES;
}

/* stage.bin (MN9X v1): the boss trigger (where the stage ends until its boss is ported) and ResultThresholdData. */
typedef struct {
    int has_goal;
    float goal[4];  /* y0, z0, y1, z1 */
    ResultThresholds thresholds;
} StageInfo;

static inline int stage_info_parse(StageInfo *s, const uint8_t *data, size_t size) {
    memset(s, 0, sizeof(*s));
    if (!data || size < 28 || memcmp(data, "MN9X", 4)) return -1;
    uint32_t version, goal;
    memcpy(&version, data + 4, 4);
    memcpy(&goal, data + 8, 4);
    if (version != 1) return -1;
    s->has_goal = goal != 0;
    memcpy(s->goal, data + 12, 16);
    size_t at = 28;
    for (int t = 0; t < RESULT_TABLES; t++) {
        uint32_t n;
        if (at + 4 > size) return -1;
        memcpy(&n, data + at, 4);
        at += 4;
        if (n > RESULT_TABLE_ROWS || at + (size_t)n * 8 > size) return -1;
        s->thresholds.table[t].count = (int)n;
        for (uint32_t i = 0; i < n; i++, at += 8) {
            int32_t row[2];
            memcpy(row, data + at, 8);
            s->thresholds.table[t].row[i] = (ResultThreshold){(float)row[0], row[1]};
        }
    }
    return 0;
}

static inline int stage_info_load(StageInfo *s, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    const int r = stage_info_parse(s, data, size);
    free(data);
    return r;
}

/* Beck (feet y, z) inside the goal box. */
static inline int stage_goal_reached(const StageInfo *s, float y, float z) {
    return s->has_goal && y >= s->goal[0] && y <= s->goal[2] && z + 64.0f >= s->goal[1] && z <= s->goal[3];
}

/* Stage-select index -> package directory (asset-importer stages.rs STAGES, then the Ray DLC's RAY_STAGE, then the
   challenges.rs CHALLENGES); NULL for City (the Tutorial). */
static inline const char *stage_package_name(int stage) {
    static const char *const names[] = {NULL, "oil", "wwb", "egp", "mine", "mib", "rt", "hiw", "wh",
                                        "prison", "factory", "colo", "ray",
                                        "ch01", "ch02", "ch03", "ch04", "ch05", "ch06", "ch07", "ch08",
                                        "ch09", "ch10", "ch11", "ch12", "ch13", "ch14", "ch15", "ch16",
                                        "ch17", "ch18", "ch19", "ch20", "ch21", "ch22", "ch23"};
    return stage > 0 && stage < (int)(sizeof(names) / sizeof(*names)) ? names[stage] : NULL;
}

static inline int stage_floors_load(Level *level, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    uint32_t version = 0, count = 0;
    if (data && size >= 12) {
        memcpy(&version, data + 4, 4);
        memcpy(&count, data + 8, 4);
    }
    if (!data || size < 12 || memcmp(data, "MN9V", 4) || version != 1 || count > 128 ||
        size != 12 + (size_t)count * sizeof(LevelMoveFloor)) {
        free(data);
        return -1;
    }
    LevelMoveFloor *floors = count ? malloc((size_t)count * sizeof(*floors)) : NULL;
    if (count && !floors) { free(data); return -1; }
    if (count) memcpy(floors, data + 12, (size_t)count * sizeof(*floors));
    free(data);
    for (uint32_t index = 0; index < count; index++) {
        const LevelMoveFloor *floor = &floors[index];
        if (!(floor->box[0] < floor->box[2] && floor->box[1] < floor->box[3] &&
              floor->speed >= -2000 && floor->speed <= 2000)) {
            free(floors);
            return -1;
        }
    }
    free(level->move_floors);
    level->move_floors = floors;
    level->move_floor_count = count;
    return 0;
}

/* Bit mask of the enemy types a stage spawns (models to load): its level file's Zk07/Zk08 records plus enemies.bin. */
static inline uint64_t stage_enemy_types(const Level *lv, const EnemyPlacement *placed, int count) {
    uint64_t types = 0;
    char name[9] = {0};
    for (uint32_t i = 0; i < lv->enemy_count; i++) {
        memcpy(name, lv->enemies[i].type, 8);
        const int type = enemy_type_named(name);
        if (type >= 0) types |= 1ull << type;
    }
    for (int i = 0; placed && i < count; i++) {
        const int type = enemy_type_named(placed[i].type);
        if (type >= 0) types |= 1ull << type;
    }
    if (types & (1ull << ENEMY_ZK27)) types |= (1ull << ENEMY_ZK27L) | (1ull << ENEMY_ZK27R);
    if (types & (1ull << ENEMY_ZK26)) types |= 1ull << ENEMY_ZK26DIV;
    if (types & (1ull << ENEMY_ZK50)) types |= 1ull << ENEMY_ZK50H;
    if (types & (1ull << ENEMY_ZK36)) types |= 1ull << ENEMY_ZK36SAW;  /* its MN9Shell_Zk36Tomahawk */
    return types;
}

/* Returns the zones (free() them) and their count, or NULL when the file is missing or invalid. */
static inline CameraZone *stage_camera_parse(const uint8_t *data, size_t size, unsigned *count) {
    *count = 0;
    if (!data || size < 12 || memcmp(data, "MN9Z", 4)) return NULL;
    uint32_t version, n;
    memcpy(&version, data + 4, 4);
    memcpy(&n, data + 8, 4);
    if (version < 1 || version > 4 || !n || n > 1024) return NULL;
    const size_t stride = version == 4 ? 76 : version == 3 ? 60 : version == 2 ? 44 : 28;
    if (size < 12 + (size_t)n * stride) return NULL;
    CameraZone *zones = calloc(n, sizeof(*zones));
    if (!zones) return NULL;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *r = data + 12 + (size_t)i * stride;
        memcpy(zones[i].box, r, 16);
        memcpy(&zones[i].flags, r + 16, 4);
        memcpy(&zones[i].priority, r + 20, 4);
        memcpy(&zones[i].speed, r + 24, 4);
        if (version >= 2) memcpy(zones[i].view, r + 28, 16);
        else zones[i].flags &= ~CAMERA_ZONE_FRAMING;
        memcpy(zones[i].limit, version >= 3 ? r + 44 : r, 16);
        if (version >= 4) {
            memcpy(&zones[i].too_tall, r + 60, 4);
            memcpy(&zones[i].force_zoom, r + 64, 4);
            memcpy(&zones[i].zoom_speed, r + 68, 4);
            memcpy(&zones[i].rotation_speed, r + 72, 4);
        }
        if (!(zones[i].box[0] <= zones[i].box[2] && zones[i].box[1] <= zones[i].box[3] && zones[i].speed > 0) ||
            zones[i].too_tall < 0 || zones[i].too_tall > 3 || zones[i].force_zoom < 0 || zones[i].force_zoom > 2) {
            free(zones);
            return NULL;
        }
    }
    *count = n;
    return zones;
}

static inline CameraZone *stage_camera_load(const char *path, unsigned *count) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    CameraZone *zones = stage_camera_parse(data, size, count);
    free(data);
    return zones;
}

/* enemies.bin, MN9Q v1: count, then type[8], location xyz, facing, flags per placed pawn (EnemyPlacement); v2 appends
   two per-type floats, v3 (challenge maps) an i32 Health override. */
static inline EnemyPlacement *stage_enemies_parse(const uint8_t *data, size_t size, int *count) {
    *count = 0;
    if (!data || size < 12 || memcmp(data, "MN9Q", 4)) return NULL;
    uint32_t version, n;
    memcpy(&version, data + 4, 4);
    memcpy(&n, data + 8, 4);
    const size_t stride = version == 3 ? 40 : version == 2 ? 36 : 28;
    if (version < 1 || version > 3 || !n || n > ENEMY_MAX || size < 12 + (size_t)n * stride) return NULL;
    EnemyPlacement *placed = calloc(n, sizeof(*placed));
    if (!placed) return NULL;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *r = data + 12 + (size_t)i * stride;
        memcpy(placed[i].type, r, 8);
        memcpy(placed[i].pos, r + 8, 12);
        memcpy(&placed[i].facing, r + 20, 4);
        memcpy(&placed[i].flags, r + 24, 4);
        if (version >= 2) memcpy(placed[i].param, r + 28, 8);
        if (version == 3) memcpy(&placed[i].health, r + 36, 4);
    }
    *count = (int)n;
    return placed;
}

static inline EnemyPlacement *stage_enemies_load(const char *path, int *count) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    EnemyPlacement *placed = stage_enemies_parse(data, size, count);
    free(data);
    return placed;
}

#endif
