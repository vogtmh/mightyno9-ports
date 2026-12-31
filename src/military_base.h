#ifndef MN9_MILITARY_BASE_H
#define MN9_MILITARY_BASE_H
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "crate.h"
#include "enemy.h"
#include "file_io.h"
#include "level.h"
#include "military_cryo.h"
#include "stage_dialogue.h"

/* A_MiB_AiRFan00: one turn per 0.8008 s about world X. */
#define MIB_FAN_SPEED 7.8461f

/* MN9Gm38Pawn doors (Location; SetGround puts the mesh on the floor below):
   0 map04_mib06 MN9Gm38Pawn_0, the sealed room's entrance: bOpen=1 at load, Mib06_EnemyZone -> bOpen=0;
   1 persistent MN9Gm38Pawn_3, its exit: closed until the last wave (SeqAct_ModifyProperty_10/3 bLockOpen=1);
   2 map04_mib13 MN9Gm38Pawn_2: MN9HostPlayerTrigger_5 -> bOpen=1, MN9HostPlayerTrigger_2 -> PlayerWaiting, bOpen=0,
     Delay_8 (0.5 s), player op;
   3 map04_mib14 MN9Gm38Pawn_2, the boss room: SubSeq_BossBattleStartScene ShatterOpen, AIMoveToActor Note_2 ("Beck
     moves a few steps"), ShatterCloseAndDisable (bLockClose=1). Both boss doors are Gm38_TypeBoss (same mesh). */
#define MIB_DOORS 4
#define MIB_DOOR_LEN 0.91667f  /* Gm38_BossDoorOpen */
static const float mib_door_pos[MIB_DOORS][3] = {{-56.789f, 44992.660f, 8.801f},
                                                 {-56.789f, 46846.344f, 8.801f},
                                                 {-55.971f, 93248.688f, -0.124f},
                                                 {-55.971f, 95674.352f, -0.124f}};
/* MN9HostPlayerTrigger cylinders (y, z, radius, half height): mib13 _5 / _2, mib15 _1. */
static const float mib_trigger_open[4] = {93246.836f, 261.294f, 322.8125f, 323.4375f};
static const float mib_trigger_close[4] = {93515.594f, 261.294f, 105.625f, 323.4375f};
static const float mib_trigger_boss[4] = {95679.773f, 261.293f, 202.5f, 323.4375f};
#define MIB_BOSS_NOTE2_Y 96072.992f  /* Note_2: AIMoveToActor's destination */
#define MIB_CORRIDOR_WAIT 0.5f       /* Delay_8 */
#define MIB_SEALED_DEMO 2.0f         /* Delay_1: PlayerDemo after MN9HostPlayerTrigger_0 */
#define MIB_SEALED_START -3.5f       /* Delay_1 + Delay_9: the first wave */
#define MIB_TIME_CLEAR 30.0f         /* SeqAct_ForcedBattleTimeClear_1: Delay_1 Finished .. GenerateEnemySet_0 Out */
#define MIB_GENERATORS 9

typedef struct {
    float position[3], area[4], interval;
    uint32_t limit, kind;
    float time;
} MilitaryGenerator;

typedef struct {
    int open;
    float t;  /* Gm38_BossDoorOpen time: 0 closed .. door_len open */
} MilitaryDoor;

typedef struct {
    int state, wave, next, slots[7], count;
    float time, elapsed;             /* elapsed: since the sealed room's trigger */
    int quick_clear;                 /* PlayForcedBattleTimeClear still to show */
    int ready, corridor, boss_door;  /* corridor / boss_door: 0 armed, 1 open (walking in), 2 closed behind Beck */
    float lock, door_len, door_floor[MIB_DOORS];
    MilitaryDoor doors[MIB_DOORS];
    int cue_move, cue_close;         /* main bank door_move / door_close, -1 = silent */
    MilitaryCryo cryo;
    MilitaryGenerator generators[MIB_GENERATORS];
    unsigned generator_count;
    uint8_t generated[CRATE_MAX];
} MilitaryBase;

/* MN9J v1: original GenerateContainer spawn notes, trigger bounds, named delays and live-object limits. */
static inline int military_base_load_conveyors(MilitaryBase *base, const char *path) {
    size_t size = 0;
    uint8_t *data = path ? file_read_all(path, &size) : NULL;
    uint32_t version = 0, count = 0;
    base->generator_count = 0;
    if (data && size >= 12) {
        memcpy(&version, data + 4, 4);
        memcpy(&count, data + 8, 4);
    }
    int valid = data && size >= 12 && !memcmp(data, "MN9J", 4) && version == 1 &&
                count == MIB_GENERATORS && size == 12 + count * 40;
    for (unsigned i = 0; valid && i < count; i++) {
        MilitaryGenerator *g = &base->generators[i];
        memset(g, 0, sizeof(*g));
        memcpy(g, data + 12 + i * 40, 40);
        valid = isfinite(g->interval) && g->interval > 0 && g->limit > 0 &&
                g->limit <= CRATE_MAX && g->kind < CRATE_KINDS;
        for (int axis = 0; axis < 3; axis++) valid &= isfinite(g->position[axis]);
        for (int axis = 0; axis < 4; axis++) valid &= isfinite(g->area[axis]);
        valid &= g->area[0] < g->area[2] && g->area[1] < g->area[3];
    }
    free(data);
    if (valid) base->generator_count = count;
    memset(base->generated, 0, sizeof(base->generated));
    return valid;
}

static inline void military_base_generate(MilitaryBase *base, const Player *player, Crates *crates,
                                          CollisionGrid *grid, float dt) {
    for (unsigned i = 0; i < base->generator_count; i++) {
        MilitaryGenerator *g = &base->generators[i];
        g->time -= dt;
        if (g->time > 0) continue;
        g->time = g->interval;
        if (player->y + 34 < g->area[0] || player->y - 34 > g->area[2] ||
            player->z + 128 < g->area[1] || player->z > g->area[3]) continue;
        unsigned live = 0;
        for (int slot = crates->placed; slot < crates->count; slot++)
            live += base->generated[slot] == i + 1 && crates->c[slot].alive &&
                    crates->c[slot].kind == (int)g->kind;
        if (live >= g->limit) continue;
        const int slot = crates_spawn(crates, grid, (int)g->kind, g->position);
        if (slot < 0) {
            fprintf(stderr, "Military Base conveyor %u: cannot spawn crate kind %u\n", i, g->kind);
            continue;
        }
        crates->c[slot].grounded = 0;
        base->generated[slot] = (uint8_t)(i + 1);
    }
}

/* Exported movers (tools/export_level.py): MiB_Fan_* rotors spin; the MiB_Ice_* blocks (InterpActor_2..9) exist only
   once Water Works is cleared (SeqCond_CompareBool_3, else destroyed with Cryo) and stay hidden (ToggleHidden_1) until
   Cryosphere's freezing shots: Ice_0..2 = InterpActor_3 / 8 / 9, Ice_3..7 = InterpActor_6 / 4 / 5 / 2 / 7. */
static inline void military_base_scenery(Level *level, const MilitaryBase *base, float time) {
    int changed = 0;
    for (uint32_t m = 0; m < level->mover_count; m++) {
        LevelMoverState *s = &level->mover_state[m];
        const char *name = level->movers[m].name;
        if (!strncmp(name, "MiB_Fan_", 8)) {
            s->roll = -fmodf(time * MIB_FAN_SPEED, 6.2831853f);
        } else if (!strncmp(name, "MiB_Ice_", 8)) {
            const int n = atoi(name + 8), group = n == 3 || n == 8 || n == 9 ? 1 : 2;
            const int destroyed = !base->cryo.enabled, hidden = !(base->cryo.ice & group);
            if (s->destroyed != destroyed) s->destroyed = destroyed, changed = 1;
            s->hidden = hidden;
        }
    }
    if (changed) level_movers_update(level);
}

/* Trigger_6 -> CheckPassRestartId_2: MS0007 is one four-page message, only for RestartID < 6.
   Classify the saved checkpoint, not Beck's current position or a checkpoint he just touched live. */
static inline void military_base_resume_dialogue(StageDialogueRun *run, AudioMixer *mixer,
                                                  const Level *level, const Player *player) {
    if (!run || !run->data) return;
    float y = player->checkpoint[0];
    const int volume = player->checkpoint_volume;
    if (volume >= 0 && (unsigned)volume < level->volume_count && level->volumes[volume].type == VOLUME_CHECKPOINT) {
        const float *box = level->volumes[volume].box;
        y = (box[0] + box[2]) * .5f;
    }
    /* Old saves may hold a position inside the trigger rather than PlayerStart.Location. */
    if (y < (71724.38f + 79841.75f) * .5f) return;  /* midpoint of RestartID 5 and 6 */
    const int message = dialogue_index(run->data, 7);
    if (message < 0) return;
    stage_dialogue_close(run, mixer, 7);
    run->done[message] = 1;
}

static inline int military_touching(const float g[4], const Player *p) {
    return fabsf(p->y - g[0]) < g[2] + 34.0f && fabsf(p->z + 64.0f - g[1]) < g[3] + 64.0f;
}

/* AnimDoor: a reversal mid-way is silent. */
static inline void military_door(MilitaryBase *b, AudioMixer *mixer, int i, int open) {
    MilitaryDoor *d = &b->doors[i];
    if (d->open == open) return;
    const int moving = d->t > 0.0f && d->t < b->door_len;
    d->open = open;
    const int cue = open ? b->cue_move : b->cue_close;
    if (!moving && mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

/* Floors under the doors and their start states; the caller sets door_len / cues first (0 / -1 when unknown). */
static inline void military_base_init(MilitaryBase *b, const Level *level, const CollisionGrid *grid) {
    if (b->door_len <= 0.0f) b->door_len = MIB_DOOR_LEN;
    for (int i = 0; i < MIB_DOORS; i++) {
        /* SetGround: a line trace Location +-64; no hit keeps the Location (the door slots are deeper). */
        const float z = mib_door_pos[i][2];
        const float floor = grid ? collide_down(grid, level, mib_door_pos[i][1], z + 64.0f, z - 64.0f) : -1e30f;
        b->door_floor[i] = COLLIDE_HIT_GROUND(floor) && floor >= z - 64.0f ? floor : z;
        b->doors[i] = (MilitaryDoor){0};
    }
    b->doors[0] = (MilitaryDoor){1, b->door_len};
    b->ready = 1;
}

/* A fresh stage: door_len from the door model's Gm38_BossDoorOpen (<= 0: the default), main bank door cues. */
static inline void military_base_reset(MilitaryBase *b, float door_len, int cue_move, int cue_close) {
    memset(b, 0, sizeof(*b));
    b->door_len = door_len > 0.0f ? door_len : MIB_DOOR_LEN;
    b->cue_move = cue_move;
    b->cue_close = cue_close;
}

/* The scripted moments take Beck's controls: PlayerDemo, PlayerWaiting and the walk into the boss room. */
static inline int military_base_locks_input(const MilitaryBase *b) {
    return (b->state == 1 && b->time < MIB_SEALED_START + MIB_SEALED_DEMO) || b->lock > 0.0f || b->boss_door == 1;
}

static inline int military_base_walking(const MilitaryBase *b) { return b->boss_door == 1; }

/* The trigger is outside the arena. Only hand off after the walk, or when spawned inside (Boss Rush). */
static inline int military_base_arena_ready(const MilitaryBase *b, const Player *p) {
    return !military_base_walking(b) && p->grounded && p->y >= MIB_BOSS_NOTE2_Y;
}

static inline void military_base_input(const MilitaryBase *b, PlayerInput *in) {
    if (!military_base_locks_input(b)) return;
    memset(in, 0, sizeof(*in));
    if (military_base_walking(b)) in->move = 1.0f;
}

/* The door's pose for draw slot k (0/1: the nearest doors within 2500 of the camera); 0 = nothing to draw. */
static inline int military_base_door_pose(const MilitaryBase *b, float camera_y, int k, float *time, float model[12]) {
    int found = 0;
    for (int i = 0; i < MIB_DOORS && b->ready; i++) {
        if (fabsf(mib_door_pos[i][1] - camera_y) > 2500.0f) continue;
        if (found++ != k) continue;
        *time = fminf(b->doors[i].t, b->door_len - 1e-4f);
        const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, mib_door_pos[i][0], mib_door_pos[i][1], b->door_floor[i]};
        memcpy(model, m, sizeof(m));
        return 1;
    }
    return 0;
}

typedef struct {
    int type, facing;
    float y, z, delay;
} MilitarySpawn;

static const MilitarySpawn military_spawns[16] = {
    {ENEMY_ZK24, -1, 45536, 96, 0}, {ENEMY_ZK24, -1, 46240, 96, 0},
    {ENEMY_ZK24, -1, 45344, 96, 1}, {ENEMY_ZK24, -1, 46496, 96, 1},
    {ENEMY_ZK01, -1, 46688, 96, 0}, {ENEMY_ZK24, -1, 45376, 96, 2},
    {ENEMY_ZK24, -1, 45536, 96, 2.1f}, {ENEMY_ZK24, -1, 45696, 96, 2.2f},
    {ENEMY_ZK24, -1, 45856, 96, 2.3f},
    {ENEMY_ZK24, -1, 45664, 352, 0}, {ENEMY_ZK24, -1, 46176, 352, 0},
    {ENEMY_ZK24, -1, 45408, 544, 2}, {ENEMY_ZK24, -1, 45920, 544, 2},
    {ENEMY_ZK24, -1, 46432, 544, 2}, {ENEMY_ZK01, 1, 45152, 96, 3},
    {ENEMY_ZK22, -1, 46688, 96, 3}
};

static inline void military_corridor_wall(const MilitaryBase *base, Crates *crates, CollisionGrid *grid) {
    const float wall[1][4] = {{mib_door_pos[2][1] - 32.0f, base->door_floor[2] - 16.0f,
                               mib_door_pos[2][1] + 32.0f, base->door_floor[2] + 584.0f}};
    crates_set_walls(crates, grid, wall, 1);
}

/* boss_idle: no stage boss fight is running (the boss room door may arm again after a retry). */
static inline void military_base_update(MilitaryBase *base, const Player *player, const Level *level, Enemies *enemies,
                                         Crates *crates, CollisionGrid *grid, int waterworks, int boss_idle,
                                         AudioMixer *mixer, float dt) {
    if (!base->ready) {
        military_base_init(base, level, grid);
        military_cryo_reset(&base->cryo, waterworks);
    }
    military_cryo_update(&base->cryo, player, enemies, dt);
    for (int i = 0; i < MIB_DOORS; i++) {
        MilitaryDoor *d = &base->doors[i];
        d->t = fminf(fmaxf(d->t + (d->open ? dt : -dt), 0.0f), base->door_len);
    }
    base->lock = fmaxf(base->lock - dt, 0.0f);
    if (base->state == 2 && player->y < mib_door_pos[0][1]) military_door(base, mixer, 0, 1);
    if (player_has_event(player, PEV_RESPAWN)) {
        memset(base->generated, 0, sizeof(base->generated));
        for (unsigned i = 0; i < base->generator_count; i++) base->generators[i].time = 0;
        /* Restarting reloads the sublevels: the doors and triggers Beck has not passed for good arm again. */
        if (base->state == 1) {
            base->state = base->wave = base->next = base->count = 0;
            base->time = 0;
            crates_set_walls(crates, grid, NULL, 0);
        }
        if (base->state == 0) base->doors[0] = (MilitaryDoor){1, base->door_len}, base->doors[1] = (MilitaryDoor){0};
        if (player->y < mib_trigger_close[0]) {
            if (base->corridor == 2 && boss_idle) crates_set_walls(crates, grid, NULL, 0);
            base->corridor = 0, base->doors[2] = (MilitaryDoor){0};
        }
        /* The main loop resets Battalion later in the same respawn frame. */
        base->boss_door = 0;
        base->doors[3] = (MilitaryDoor){0};
        base->lock = 0;
        return;
    }
    if (player->dead_time > 0 || player->hidden) return;
    military_base_generate(base, player, crates, grid, dt);
    if (base->corridor == 0 && military_touching(mib_trigger_open, player)) {
        military_door(base, mixer, 2, 1);
        base->corridor = 1;
    } else if (base->corridor == 1 && military_touching(mib_trigger_close, player)) {
        military_door(base, mixer, 2, 0);
        base->lock = MIB_CORRIDOR_WAIT;
        base->corridor = 2;
        military_corridor_wall(base, crates, grid);
    }
    if (base->boss_door == 0 && boss_idle && military_touching(mib_trigger_boss, player)) {
        military_door(base, mixer, 3, 1);
        base->boss_door = 1;
    } else if (base->boss_door == 1 && player->y >= MIB_BOSS_NOTE2_Y) {
        military_door(base, mixer, 3, 0);
        base->boss_door = 2;
    }
    if (base->state == 0 && player->y + 34 >= 45132 && player->y - 34 <= 45403 &&
        player->z < 1397 && player->z + 128 > -37) {
        static const float walls[2][4] = {{44960.66f, -500, 45024.66f, 1500},
                                         {46814.34f, -500, 46878.34f, 1500}};
        base->state = 1;
        base->time = MIB_SEALED_START;
        base->elapsed = 0;
        military_door(base, mixer, 0, 0);
        crates_set_walls(crates, grid, walls, 2);
    }
    if (base->state != 1) return;
    base->time += dt;
    base->elapsed += dt;
    static const int ends[3] = {4, 9, 16};
    while (base->next < ends[base->wave] && base->time >= military_spawns[base->next].delay) {
        const MilitarySpawn *spawn = &military_spawns[base->next];
        const int index = enemies_spawn(enemies, spawn->type, spawn->y, spawn->z, spawn->facing, 0);
        if (index < 0) return;
        if (spawn->type == ENEMY_ZK01 || spawn->type == ENEMY_ZK22) enemies->e[index].dont_move = 1;
        if (spawn->type == ENEMY_ZK22) enemies->e[index].variant = 2;
        base->slots[base->count++] = index;
        base->next++;
    }
    if (base->next != ends[base->wave]) return;
    for (int index = 0; index < base->count; index++)
        if (enemies->e[base->slots[index]].alive) return;
    base->wave++;
    base->count = 0;
    base->time = -1;
    if (base->wave == 3) {
        base->state = 2;
        base->quick_clear = base->elapsed - MIB_SEALED_DEMO < MIB_TIME_CLEAR;
        military_door(base, mixer, 1, 1);
        crates_set_walls(crates, grid, NULL, 0);
    }
}

static inline int military_base_take_reward(MilitaryBase *b) {
    const int reward = b->quick_clear;
    b->quick_clear = 0;
    return reward;
}

/* Save stage_flags: sealed room cleared, corridor door closed behind Beck, Cryo's demo / story seen. */
enum { MIB_SAVE_ROOM = 1, MIB_SAVE_CORRIDOR = 2, MIB_SAVE_CRYO_DEMO = 4, MIB_SAVE_CRYO_STORY = 8 };

/* No scripted moment is running (they are not saved). */
static inline int military_base_saveable(const MilitaryBase *b) {
    return b->ready && b->state != 1 && b->corridor != 1 && b->boss_door == 0 && b->lock <= 0.0f &&
           b->cryo.demo != 1 && b->cryo.story != 1;
}

static inline unsigned military_base_save_flags(const MilitaryBase *b) {
    return (b->state == 2 ? MIB_SAVE_ROOM : 0u) | (b->corridor == 2 ? MIB_SAVE_CORRIDOR : 0u) |
           (b->cryo.demo == 2 ? MIB_SAVE_CRYO_DEMO : 0u) | (b->cryo.story == 2 ? MIB_SAVE_CRYO_STORY : 0u);
}

/* On a fresh stage (after military_base_reset): what military_base_update would have left behind. */
static inline void military_base_load_flags(MilitaryBase *b, unsigned flags, const Level *level, Crates *crates,
                                            CollisionGrid *grid, int waterworks) {
    military_base_init(b, level, grid);
    military_cryo_reset(&b->cryo, waterworks);
    if (flags & MIB_SAVE_ROOM) {
        b->state = 2;
        b->wave = 3;
        b->doors[0] = (MilitaryDoor){0};
        b->doors[1] = (MilitaryDoor){1, b->door_len};
    }
    if (flags & MIB_SAVE_CORRIDOR) {
        b->corridor = 2;
        military_corridor_wall(b, crates, grid);
    }
    if (waterworks && (flags & MIB_SAVE_CRYO_DEMO)) b->cryo.demo = 2, b->cryo.ice = 3;
    if (waterworks && (flags & MIB_SAVE_CRYO_STORY)) b->cryo.story = 2, b->cryo.frozen = 4;
}
#endif