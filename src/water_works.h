#ifndef MN9_WATER_WORKS_H
#define MN9_WATER_WORKS_H
/* Water Works (Map05_WWB_Persistent00, stage 2) scripted state: the two forced battles against the Bs16 pair
   (Map05_WWB09 / Map05_WWB10_Sub02) and what saving needs to know about them.

   Both fights (WWB04_Sub00 and Sequence_8): MN9HostPlayerTrigger_1 -> PlayerDemo, both MN9Gm38Pawn doors bOpen=0
   (the entrance was opened at LevelLoaded) -> Delay 2: player op, SeqAct_ForcedBattleTimeClear (30 s). The enemy
   subsequence starts after 1.5 s (room one) or 1 s (room two), then waits 1.5 s after the appearance cues: Child
   spawns at its Note and its completion spawns Parent. Both SeqEvent_Death -> the exit door bLockOpen=1.
   In the second fight player op drops Bs02_BattleMiddleBoss at Note_2; bStory2 sends it off at the end.
   Cleared checkpoint reloads keep both doors open as a compatibility fallback for saves on either side.
   A restart re-arms an unfinished fight.

   The boss room (Map05_WWB13 Sequence_1): MN9HostPlayerTrigger_1 -> PlayerDemo, MN9Gm38Pawn_0 bOpen=1,
   AIMoveToActor Note_7 ("Beck moves a few steps"), bOpen=0. */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "audio.h"
#include "crate.h"
#include "enemy.h"
#include "level.h"
#include "player.h"
#include "wwb_pyrogen.h"
#include "wwb_tackle.h"

#define WWB_FIGHTS 2
#define WWB_SAVE_MELTED (1u << WWB_FIGHTS)  /* stage_flags: Pyrogen melted the ice */
#define WWB_SAVE_TACKLE (1u << (WWB_FIGHTS + 1))  /* first Pyrogen cameo completed */
#define WWB_DOOR_LEN 0.91667f  /* Gm38_BossDoorOpen */
#define WWB_DEMO 2.0f          /* Delay_1: PlayerDemo, then player op */
#define WWB_PRESPAWN 1.5f      /* GenerateEnemySet_3 / Sequence_8: emitter lead-in */
#define WWB_BS16_HEALTH 80
#define WWB_TIME_CLEAR 30.0f   /* SeqAct_ForcedBattleTimeClear SecondsToClear */
#define WWB_CAMEO_Y 44288.543f /* Map05_WWB10_Sub02 Note_2 */
#define WWB_CAMEO_Z -2042.449f
#define WWB_BOSS_DOOR_X 8.0854f  /* Map05_WWB13 MN9Gm38Pawn_0 (Gm38_TypeBoss) */
#define WWB_BOSS_DOOR_Y 54848.0f
#define WWB_BOSS_DOOR_Z -3334.865f
#define WWB_BOSS_NOTE_Y 55235.453f  /* Note_7: AIMoveToActor's destination */
static const float wwb_boss_trigger[4] = {54855.793f, -3041.179f, 194.6875f, 565.625f};

enum { WWB_FIGHT_IDLE, WWB_FIGHT_ACTIVE, WWB_FIGHT_DONE };

typedef struct {
    float trigger[4];      /* MN9HostPlayerTrigger_1: y, z, radius, half height */
    float door[2][2];      /* MN9Gm38Pawn entrance / exit: y, z */
    float parent[2], child[2];  /* Note spawn points (y, z) */
    float ceil_z, puck_ceil;    /* SetCeilLocationZ / the generator's Initialize per BattleType */
    float intro_delay;         /* from player op to the enemy subsequence */
} WaterWorksFight;

static const WaterWorksFight wwb_fights[WWB_FIGHTS] = {
    {{32763.469f, -3664.130f, 194.6875f, 565.625f},
     {{32383.951f, -4036.591f}, {34240.527f, -4041.580f}},
     {34080.488f, -3327.276f}, {32544.248f, -3327.550f}, -3450.0f, -3335.0f, 1.5f},
    {{43742.641f, -3373.740f, 194.6875f, 565.625f},
     {{43391.898f, -3735.626f}, {45248.098f, -3735.626f}},
     {45079.637f, -3136.232f}, {43559.883f, -3135.950f}, -3275.0f, -3120.0f, 1.0f},
};

typedef struct {
    int open;
    float t;  /* Gm38_BossDoorOpen time: 0 closed .. door_len open */
} WaterWorksDoor;

typedef struct {
    int fight[WWB_FIGHTS];  /* WWB_FIGHT_* */
    int ready, active, slots[2], intro_done, spawned, quick_clear, gauge_slot;
    float time, door_len, door_floor[WWB_FIGHTS][2];
    WaterWorksDoor doors[WWB_FIGHTS][2];
    int cue_move, cue_close;  /* main bank door_move / door_close, -1 = silent */
    int cameo;                /* the Bs02 cameo's enemy slot, -1 none; cameo_done: dropped this fight */
    int cameo_done;
    int boss_door;            /* 0 armed, 1 open (walking in), 2 closed behind Beck */
    WaterWorksDoor bdoor;
    float bdoor_floor;
    WaterWorksTackle tackle; /* first Pyrogen cameo: background ice */
    WaterWorksPyro pyro;      /* second Pyrogen cameo: melting the slip floors */
} WaterWorks;

/* A fresh stage: door_len from the door model (<= 0: the default), the main bank door cues. */
static inline void water_works_reset(WaterWorks *w, float door_len, int cue_move, int cue_close) {
    memset(w, 0, sizeof(*w));
    w->door_len = door_len > 0.0f ? door_len : WWB_DOOR_LEN;
    w->cue_move = cue_move;
    w->cue_close = cue_close;
    w->active = -1;
    w->cameo = -1;
}

/* No forced battle is running and Pyrogen is not mid-scene. */
static inline int water_works_saveable(const WaterWorks *w) {
    for (int i = 0; i < WWB_FIGHTS; i++)
        if (w->fight[i] == WWB_FIGHT_ACTIVE) return 0;
    return (w->tackle.state == WWBT_OFF || w->tackle.state == WWBT_READY || w->tackle.state == WWBT_DONE) &&
           (w->pyro.state == WWBP_CHARGING || w->pyro.state == WWBP_DONE);
}

/* save_game.h stage_flags: bit i = fight i done, plus the two Pyrogen cameos. */
static inline uint32_t water_works_save_flags(const WaterWorks *w) {
    uint32_t flags = 0;
    for (int i = 0; i < WWB_FIGHTS; i++)
        if (w->fight[i] == WWB_FIGHT_DONE) flags |= 1u << i;
    if (w->pyro.enabled && w->pyro.state == WWBP_DONE) flags |= WWB_SAVE_MELTED;
    if (w->tackle.state == WWBT_DONE) flags |= WWB_SAVE_TACKLE;
    return flags;
}

/* After a load: the doors settle to the loaded fights on the next update. */
static inline void water_works_load_flags(WaterWorks *w, uint32_t flags, Level *level, Player *player) {
    for (int i = 0; i < WWB_FIGHTS; i++) w->fight[i] = flags & (1u << i) ? WWB_FIGHT_DONE : WWB_FIGHT_IDLE;
    wwb_pyro_restore(&w->pyro, level, player, flags & WWB_SAVE_MELTED);
    wwb_pyro_surface(&w->pyro, level, player);
    wwbt_reset(&w->tackle, w->tackle.state != WWBT_OFF);
    if (w->tackle.state != WWBT_OFF && (flags & WWB_SAVE_TACKLE)) w->tackle.state = WWBT_DONE;
    w->ready = 0;
    w->active = -1;
    w->cameo = -1;
}

static inline void water_works_door(WaterWorks *w, AudioMixer *mixer, int f, int k, int open) {
    WaterWorksDoor *d = &w->doors[f][k];
    if (d->open == open) return;
    const int moving = d->t > 0.0f && d->t < w->door_len;
    d->open = open;
    const int cue = open ? w->cue_move : w->cue_close;
    if (!moving && mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

/* On load, checkpoints can put Beck on either side of an encounter. */
static inline void water_works_init(WaterWorks *w, const Level *level, const CollisionGrid *grid) {
    for (int f = 0; f < WWB_FIGHTS; f++)
        for (int k = 0; k < 2; k++) {
            /* SetGround: a line trace Location +-64 */
            const float y = wwb_fights[f].door[k][0], z = wwb_fights[f].door[k][1];
            const float floor = grid ? collide_down(grid, level, y, z + 64.0f, z - 64.0f) : -1e30f;
            w->door_floor[f][k] = COLLIDE_HIT_GROUND(floor) && floor >= z - 64.0f ? floor : z;
            const int open = w->fight[f] == WWB_FIGHT_DONE || (k == 0 && w->fight[f] == WWB_FIGHT_IDLE);
            w->doors[f][k] = (WaterWorksDoor){open, open ? w->door_len : 0.0f};
        }
    const float floor = grid ? collide_down(grid, level, WWB_BOSS_DOOR_Y, WWB_BOSS_DOOR_Z + 64.0f,
                                            WWB_BOSS_DOOR_Z - 64.0f) : -1e30f;
    w->bdoor_floor = COLLIDE_HIT_GROUND(floor) && floor >= WWB_BOSS_DOOR_Z - 64.0f ? floor : WWB_BOSS_DOOR_Z;
    w->ready = 1;
}

/* The fight's door walls: the shut doors block Beck (DynamicBlockingVolumes are not exported). */
static inline void water_works_walls(const WaterWorks *w, Crates *crates, CollisionGrid *grid) {
    float walls[4][4];
    int n = 0;
    for (int f = 0; f < WWB_FIGHTS; f++)
        for (int k = 0; k < 2; k++) {
            if (w->doors[f][k].open || n >= CRATE_WALLS) continue;
            const float y = wwb_fights[f].door[k][0], z = w->door_floor[f][k];
            walls[n][0] = y - 32.0f, walls[n][1] = z - 200.0f, walls[n][2] = y + 32.0f, walls[n][3] = z + 1500.0f;
            n++;
        }
    crates_set_walls(crates, grid, walls, n);
}

/* PlayerDemo while the doors shut, and the walk into the boss room. */
static inline int water_works_locks_input(const WaterWorks *w) {
    return (w->active >= 0 && w->time < WWB_DEMO) || w->boss_door == 1;
}

static inline int water_works_walking(const WaterWorks *w) { return w->boss_door == 1; }

static inline void water_works_input(const WaterWorks *w, PlayerInput *in) {
    if (!water_works_locks_input(w)) return;
    memset(in, 0, sizeof(*in));
    if (water_works_walking(w)) in->move = 1.0f;
}

static inline int water_works_spawn(WaterWorks *w, Enemies *enemies, const WaterWorksFight *f, int parent) {
    const float *at = parent ? f->parent : f->child, *other = parent ? f->child : f->parent;
    const int index = enemies_spawn(enemies, parent ? ENEMY_BS16P : ENEMY_BS16C, at[0], at[1], other[0] > at[0] ? 1 : -1, 0);
    if (index < 0) return -1;
    Enemy *e = &enemies->e[index];
    e->variant = parent ? 1 : 0;
    e->announce = 0;
    e->appear = 0.0f;
    e->area[1] = f->ceil_z;
    e->area[2] = f->puck_ceil;
    e->area[3] = other[0];
    w->slots[parent ? 0 : 1] = index;
    return index;
}

/* boss_idle: the stage boss is not fighting (its door may arm again after a restart). */
static inline void water_works_update(WaterWorks *w, Player *player, const Level *level, Enemies *enemies,
                                      Crates *crates, CollisionGrid *grid, int boss_idle, AudioMixer *mixer,
                                      float dt) {
    if (player->dead_time > 0.0f && w->active >= 0) {
        const int f = w->active;
        w->fight[f] = WWB_FIGHT_IDLE;
        w->active = -1;
        w->cameo = -1;
        water_works_door(w, mixer, f, 0, 1);
        water_works_door(w, mixer, f, 1, 1);
        water_works_walls(w, crates, grid);
    }
    if (player_has_event(player, PEV_RESPAWN)) {
        /* The restart wipes the spawned enemies: an unfinished fight arms again with its doors as loaded. */
        if (w->active >= 0) w->fight[w->active] = WWB_FIGHT_IDLE;
        w->active = -1;
        w->cameo = -1;
        w->ready = 0;
        if (boss_idle) w->boss_door = 0, w->bdoor = (WaterWorksDoor){0};
    }
    if (!w->ready) {
        water_works_init(w, level, grid);
        if (boss_idle) water_works_walls(w, crates, grid);
    }
    for (int f = 0; f < WWB_FIGHTS; f++)
        for (int k = 0; k < 2; k++) {
            WaterWorksDoor *d = &w->doors[f][k];
            d->t = d->open ? fminf(d->t + dt, w->door_len) : fmaxf(d->t - dt, 0.0f);
        }
    w->bdoor.t = w->bdoor.open ? fminf(w->bdoor.t + dt, w->door_len) : fmaxf(w->bdoor.t - dt, 0.0f);
    if (w->boss_door == 2 && boss_idle && player->y < WWB_BOSS_DOOR_Y) w->boss_door = 0;  /* restarted outside */
    if (w->boss_door == 0 && boss_idle && player->dead_time <= 0.0f && !player->hidden &&
        fabsf(player->y - wwb_boss_trigger[0]) < wwb_boss_trigger[2] + 34.0f &&
        fabsf(player->z + 64.0f - wwb_boss_trigger[1]) < wwb_boss_trigger[3] + 64.0f) {
        w->boss_door = 1;
        if (w->cue_move >= 0 && mixer) audio_play(mixer, w->cue_move, 1.0f);
        w->bdoor.open = 1;
    } else if (w->boss_door == 1 && player->y >= WWB_BOSS_NOTE_Y) {
        w->boss_door = 2;
        if (w->cue_close >= 0 && mixer) audio_play(mixer, w->cue_close, 1.0f);
        w->bdoor.open = 0;
    }
    for (int r = 0; r < enemies->ice_request_count; r++)
        crates_spawn_ice_column(crates, grid, player, level->plane_x, enemies->ice_requests[r][0],
                               enemies->ice_requests[r][1]);
    enemies->ice_request_count = 0;
    if (w->active < 0) {
        for (int f = 0; f < WWB_FIGHTS; f++) {
            const float *t = wwb_fights[f].trigger;
            if (w->fight[f] != WWB_FIGHT_IDLE || player->dead_time > 0.0f || fabsf(player->y - t[0]) > t[2] + 34.0f ||
                fabsf(player->z + 64.0f - t[1]) > t[3] + 64.0f) continue;
            w->active = f;
            w->fight[f] = WWB_FIGHT_ACTIVE;
            w->time = 0.0f;
            w->intro_done = w->spawned = 0;
            w->cameo_done = 0;
            w->slots[0] = w->slots[1] = -1;
            w->gauge_slot = -1;
            water_works_door(w, mixer, f, 0, 0);
            water_works_door(w, mixer, f, 1, 0);
            water_works_walls(w, crates, grid);
            break;
        }
        return;
    }
    const int f = w->active;
    w->time += dt;
    if (f == 1 && !w->cameo_done && w->time >= WWB_DEMO) {  /* Delay_2: player op, SeqAct_ActorFactoryBoss_2 */
        w->cameo_done = 1;
        w->cameo = enemies_spawn(enemies, ENEMY_BS02, WWB_CAMEO_Y, WWB_CAMEO_Z, player->y >= WWB_CAMEO_Y ? 1 : -1, 0);
        if (w->cameo >= 0) {
            enemies->e[w->cameo].announce = 0;
            enemies->e[w->cameo].appear = 0.0f;
            enemies->e[w->cameo].area[0] = wwb_fights[f].puck_ceil;  /* ice may pass through the canopy */
        }
    }
    const float intro_at = WWB_DEMO + wwb_fights[f].intro_delay;
    if (!w->intro_done && w->time + 1e-5f >= intro_at) {
        w->intro_done = 1;
        enemies_bs16_appear(enemies, wwb_fights[f].parent);
        enemies_bs16_appear(enemies, wwb_fights[f].child);
    }
    const float spawn_at = intro_at + WWB_PRESPAWN;
    if (w->spawned == 0 && w->time + 1e-5f >= spawn_at && water_works_spawn(w, enemies, &wwb_fights[f], 0) >= 0)
        w->spawned = 1, w->gauge_slot = w->slots[1];
    if (w->spawned == 1 && water_works_spawn(w, enemies, &wwb_fights[f], 1) >= 0)
        w->spawned = 2, w->gauge_slot = w->slots[0];
    for (int j = 0; j < enemies->event_count; j++) {
        const EnemyEvent *event = &enemies->events[j];
        if ((event->type == EEV_HIT || event->type == EEV_ABSORB) && event->enemy >= 0 &&
            (event->enemy == w->slots[0] || event->enemy == w->slots[1]))
            w->gauge_slot = event->enemy;
    }
    if (w->spawned < 2) return;
    for (int k = 0; k < 2; k++)
        if (w->slots[k] >= 0 && enemies->e[w->slots[k]].alive && enemy_is_bs16(enemies->e[w->slots[k]].type)) return;
    /* Both SeqEvent_Death: Destroy_3 -> the exit bLockOpen */
    w->fight[f] = WWB_FIGHT_DONE;
    w->quick_clear = w->time - WWB_DEMO < WWB_TIME_CLEAR;
    w->active = -1;
    if (w->cameo >= 0 && enemies->e[w->cameo].alive && enemies->e[w->cameo].type == ENEMY_BS02)
        enemies->e[w->cameo].phase = 1;  /* bStory2 */
    w->cameo = -1;
    water_works_door(w, mixer, f, 1, 1);
    water_works_walls(w, crates, grid);
}

static inline int water_works_take_reward(WaterWorks *w) {
    const int reward = w->quick_clear;
    w->quick_clear = 0;
    return reward;
}

/* The door's pose for draw slot k (the nearest doors within 2500 of the camera); 0 = nothing to draw. */
static inline int water_works_door_pose(const WaterWorks *w, float camera_y, int k, float *time, float model[12]) {
    int found = 0;
    for (int f = 0; f < WWB_FIGHTS && w->ready; f++)
        for (int d = 0; d < 2; d++) {
            const float y = wwb_fights[f].door[d][0];
            if (fabsf(y - camera_y) > 2500.0f || found++ != k) continue;
            *time = fminf(w->doors[f][d].t, w->door_len - 1e-4f);
            /* These frames rise 480 above the snapped floor; gm38's closed upper leaf ends at 408. */
            const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 480.0f / 408.0f,
                                 f ? 18.0f : -61.0f, y, w->door_floor[f][d]};
            memcpy(model, m, sizeof(m));
            return 1;
        }
    if (w->ready && fabsf(wwbt_door[1] - camera_y) <= 2500.0f && found++ == k) {
        *time = fminf(w->tackle.door_t, w->door_len - 1e-4f);
        const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, wwbt_door[0], wwbt_door[1], wwbt_door[2]};
        memcpy(model, m, sizeof(m));
        return 1;
    }
    if (!w->ready || fabsf(WWB_BOSS_DOOR_Y - camera_y) > 2500.0f || found != k) return 0;
    *time = fminf(w->bdoor.t, w->door_len - 1e-4f);
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, WWB_BOSS_DOOR_X, WWB_BOSS_DOOR_Y, w->bdoor_floor};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* MN9Bs16BasePawn.SetHUD follows the last pawn hit or absorbed, then the survivor. */
static inline int water_works_gauge(const WaterWorks *w, const Enemies *enemies, int *hp, int *recovering, int *weak,
                                    int *max) {
    if (w->active < 0 || w->spawned == 0) return 0;
    const int first = w->gauge_slot == w->slots[1] ? 1 : 0;
    for (int k = 0; k < 2; k++) {
        const int slot = w->slots[first ^ k];
        if (slot < 0) continue;
        const Enemy *e = &enemies->e[slot];
        if (!e->alive || !enemy_is_bs16(e->type)) continue;
        *hp = e->health;
        *recovering = e->health - e->bs16_pending;
        *weak = enemy_weakened(e);
        *max = WWB_BS16_HEALTH;
        return 1;
    }
    return 0;
}

#endif
