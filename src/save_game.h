#ifndef MN9_SAVE_GAME_H
#define MN9_SAVE_GAME_H
/* Stable City, Power Plant and Highway saves, shared by the Vita and desktop builds: three manual files and one autosave holding Beck's place,
   health and checkpoint, the score and play time, which placed enemies and crates are gone, and how far the scripted
   events got. Loading starts the stage afresh (the caller's New Game reset) and replays that progress onto it:
   finished cutscenes and battles are put in their end state, the road collapse and the train fall are run to their
   end without sound or effects. Saving waits for calm moments (no cutscene, battle, collapse or death running), so
   every saved event is either untouched or finished. A restart at a checkpoint still brings every enemy back, like
   the original game. */
#include "fs_compat.h"
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

#include "boss_bs05.h"
#include "crate.h"
#include "enemy.h"
#include "items.h"
#include "military_base.h"
#include "pause_menu.h"
#include "player.h"
#include "power_plant.h"
#include "prison_sanda.h"
#include "stage_select.h"
#include "highway.h"
#include "stage_dialogue.h"
#include "tutorial_battle.h"
#include "tutorial_battle2.h"
#include "tutorial_boss.h"
#include "tutorial_calls.h"
#include "tutorial_help.h"
#include "tutorial_intro.h"
#include "tutorial_monitor.h"
#include "tutorial_train.h"
#include "water_works.h"

#define SAVE_VERSION 17
/* v4..v8 stored StageProgress with 12 stages (the Ray stage's score/rank came with v9), v9..v12 without ray_cleared,
   v13 without beck_cleared / call_cleared, v14..v15 without ray_briefing_seen, and v16 without clear_seconds. */
#define SAVE_PROGRESS_STAGES_V8 12
#define SAVE_PROGRESS_SIZE_V8 (8 + 8 * SAVE_PROGRESS_STAGES_V8)
#define SAVE_PROGRESS_SIZE_V12 (8 + 8 * SELECT_STAGE_COUNT)
#define SAVE_PROGRESS_SIZE_V13 (SAVE_PROGRESS_SIZE_V12 + 4)
#define SAVE_PROGRESS_SIZE_V15 (SAVE_PROGRESS_SIZE_V13 + 8)
#define SAVE_PROGRESS_SIZE_V16 (SAVE_PROGRESS_SIZE_V15 + 4)
#define SAVE_AUTOSAVE_SLOT PAUSE_AUTOSAVE_SLOT
#define SAVE_MAX_ENEMIES 64
#define SAVE_ALL_ENEMIES (SAVE_MAX_ENEMIES * 2)  /* v7 appends the gone flags of placed enemies 64..127 */
#define SAVE_MAX_CRATES 32
#define SAVE_ALL_CRATES CRATE_MAX                /* v8 appends the gone flags of crates 32..127 */
#define SAVE_REPLAY_DT (1.0f / 30.0f)
#define SAVE_REPLAY_LIMIT 120.0f  /* seconds of road collapse replayed at most per road */
/* The Power Plant places 96 enemies; a stage-clear capture of a larger stage keeps only the first SAVE_ALL_ENEMIES. */

enum { SAVE_MONITOR = 1, SAVE_BATTLE = 2, SAVE_BATTLE2 = 4, SAVE_TRAIN = 8, SAVE_ROAD0 = 16 /* .. SAVE_ROAD0 << 2 */,
    SAVE_CALL0 = 128 /* .. SAVE_CALL0 << (CALLS - 1) */, SAVE_BOSS_CALL = 512, SAVE_STAGE_CLEAR = 1024 };

enum { SAVE_HIW_TIMED = 1, SAVE_HIW_BATTLE = 2, SAVE_HIW_SCROLL = 4, SAVE_HIW_HELPER = 8,
    SAVE_HIW_HELPER2 = 16, SAVE_HIW_CANCELLED = 32, SAVE_HIW_DIALOGUE0 = 64, SAVE_HIW_DIALOGUE1 = 128,
    SAVE_HIW_TUNNEL = 256, SAVE_HIW_SUNSET = 512 };

enum { SAVE_PP_ROOM0 = 1 /* .. SAVE_PP_ROOM0 << (PP_ROOMS - 1) */, SAVE_PP_RUN = 4, SAVE_PP_SLASH = 8, SAVE_PP_SWARM_OUT = 16 };

/* Water Works stage_flags: water_works.h fights done (WWB_FIGHTS bits from SAVE_WWB_FIGHT0) */
enum { SAVE_WWB_FIGHT0 = 1 };
#define SAVE_STAGE_FLAGS 31u

/* On-disk Highway state: never let changes to LevelMoverState change the save layout. */
typedef struct {
    int32_t hidden, destroyed;
    float offset[3], roll, pitch;
} SaveMoverState;

typedef struct {
    uint32_t count, flags, car_started, dialogue_done, car_count;
    float furthest_y, scroll_time, helper_time, car_time[HIGHWAY_CAR_LOOPS];
    SaveMoverState movers[HIGHWAY_MAX_MOVERS];
    float strength[HIGHWAY_MAX_MOVERS];
    uint8_t enabled[HIGHWAY_MAX_MOVERS], active[HIGHWAY_MAX_MOVERS];
    HighwayTraffic traffic[2];
    float enemies[SAVE_MAX_ENEMIES][3], crates[SAVE_MAX_CRATES][3];
    int32_t crate_health[SAVE_MAX_CRATES];
} SaveHighway;

/* Settled world state only; effects, collision walls and demo poses are rebuilt on apply. */
typedef struct {
    uint32_t present;  /* zero for upgraded v1..10 files, whose Prison actors were not recorded */
    uint32_t door_count, card_count, support_count;
    uint32_t open[PRISON_DOORS], taken[PRISON_CARDS], support_gone[PRISON_SUPPORTS];
    float open_time[PRISON_DOORS];
    uint32_t keys, collected, group_count[3];
    uint32_t containers_open[CRATE_MAX / 32];
} SavePrison;

/* The file, little endian as written by both builds. */
typedef struct {
    char magic[4];         /* "MN9V" */
    uint32_t version, size;
    uint32_t level_check;  /* the level these indices belong to */
    float play_time;        /* stage simulation clock, separate from the result timer */
    uint32_t score;
    float y, z, checkpoint[2];
    int32_t facing, health, checkpoint_volume;
    uint32_t flags;        /* SAVE_* */
    uint32_t enemy_count, crate_count;
    uint8_t enemy_gone[SAVE_MAX_ENEMIES];  /* placed enemies (not Kismet spawns) in Enemies order */
    uint8_t crate_gone[SAVE_MAX_CRATES];
    float xel_time[3];
    int32_t recovery[2];   /* the health stocks before boost (written as 0; loaded as boost) */
    uint32_t xel_order[5], xel_sequence;
    StageProgress progress;
    uint32_t stage;
    SaveHighway highway;
    uint32_t weapon;
    float weapon_energy[PLAYER_WEAPON_COUNT];
    uint8_t enemy_gone_more[SAVE_ALL_ENEMIES - SAVE_MAX_ENEMIES];
    uint32_t stage_flags;    /* Power Plant: SAVE_PP_*, Water Works: SAVE_WWB_*, Prison: SAVE_PRISON_* */
    uint32_t dialogue_done;  /* Power Plant / Water Works: stage messages already opened */
    uint8_t crate_gone_more[SAVE_ALL_CRATES - SAVE_MAX_CRATES];
    uint32_t dialogue_pending;
    SavePrison prison;
    uint32_t character;      /* PLAYER_*; files before v12 played Prison as Call, every other stage as Beck */
    uint32_t one_ups_taken;  /* v15: pick-once items by placed MN9I ordinal */
    float result_time;      /* v17: current run's timer from ResultStats */
} SaveGame;

#define SAVE_SIZE_V14 6500
#define SAVE_SIZE_V15 6504
#define SAVE_SIZE_V16 6508
_Static_assert(offsetof(SaveGame, progress) == 204 && offsetof(StageProgress, ray_briefing_seen) == SAVE_PROGRESS_SIZE_V15 &&
               offsetof(StageProgress, clear_seconds) == SAVE_PROGRESS_SIZE_V16 && sizeof(StageProgress) == 132,
               "on-disk progress layout must remain compatible");
_Static_assert(offsetof(SaveGame, stage) == 336 && offsetof(SaveGame, one_ups_taken) == SAVE_SIZE_V14 + 8 &&
               offsetof(SaveGame, result_time) == SAVE_SIZE_V16 + 4 &&
               sizeof(SaveGame) == SAVE_SIZE_V16 + 8, "save layout must remain compatible");

/* Everything a save touches; the builds keep one, pointing at their own state. */
typedef struct {
    Player *player;
    Level *level;
    Enemies *enemies;
    Crates *crates;
    TutorialIntro *intro;
    TutorialMonitor *monitor;
    TutorialBattle *battle;
    TutorialBattle2 *battle2;
    TutorialHelp *help;
    TutorialGm11 *gm11;
    TutorialTrain *train;
    float *play_time;
    TutorialCalls *calls;
    TutorialBoss *boss;
    StageProgress *progress;
    const int *stage;
    Highway *highway;
    StageDialogueRun *dialogue;
    StageStart *start;
    PowerPlant *power_plant;
    const BossBs05 *arena_boss;
    WaterWorks *water_works;
    MilitaryBase *military_base;
    PrisonSanda *prison_sanda;
    Prison *prison;
    Items *items;
} SaveWorld;

typedef struct {
    int checkpoint_volume, pending, failed;
    float notice_time;
} AutoSave;

static inline void save_autosave_reset(AutoSave *autosave, const Player *player) {
    *autosave = (AutoSave){.checkpoint_volume = player->checkpoint_volume};
}

/* What the saved indices depend on: placed enemies and movers (the road collapse / train replays). */
static inline uint32_t save_level_check(const Level *lv) {
    return 0x4D4E0000u ^ lv->enemy_count ^ lv->mover_count << 8 ^ lv->volume_count << 16;
}

/* The placed enemies come first; Kismet spawns are appended after them or reuse spawned slots. */
static inline uint32_t save_placed_enemies(const Enemies *s) {
    uint32_t n = 0;
    while (n < (uint32_t)s->count && !s->e[n].spawned) n++;
    return n;
}

static inline void save_game_path(char *out, size_t size, const char *dir, int slot) {
    snprintf(out, size, "%ssave%d.bin", dir, slot + 1);
}

static inline uint8_t *save_enemy_gone(SaveGame *g, uint32_t index) {
    return index < SAVE_MAX_ENEMIES ? &g->enemy_gone[index] : &g->enemy_gone_more[index - SAVE_MAX_ENEMIES];
}

static inline uint8_t *save_crate_gone(SaveGame *g, uint32_t index) {
    return index < SAVE_MAX_CRATES ? &g->crate_gone[index] : &g->crate_gone_more[index - SAVE_MAX_CRATES];
}

/* No message is waiting or on screen. */
static inline int save_dialogue_idle(const StageDialogueRun *run) {
    if (!run || !run->data) return 1;
    if (message_active(&run->msg)) return 0;
    for (int index = 0; index < run->data->message_count; index++)
        if (run->wait[index] >= 0) return 0;
    return 1;
}

static inline int save_game_delete(const char *dir, int slot) {
    if (slot < 0 || slot >= PAUSE_MANUAL_SLOTS) return -1;
    char path[512];
    save_game_path(path, sizeof(path), dir, slot);
    return mn9_fs_remove(path);
}

/* No road is collapsing, no missile flies and Bs10 waits (or is gone). */
static inline int save_gm11_settled(const TutorialGm11 *g) {
    if (!g->active) return 1;
    for (int r = 0; r < GM11_ROADS; r++)
        if (g->road[r] == GM11_ROAD_RUNNING) return 0;
    if (g->road2_bool && g->road[2] == GM11_ROAD_IDLE) return 0;
    for (int i = 0; i < GM11_MISSILES; i++)
        if (g->missiles[i].kind) return 0;
    if (g->ring_t >= 0.0f && g->ring_t < GM11_RING_LEN) return 0;
    return !g->bs10_alive || (g->bs10_matinee == GM11_M_STAY && g->bs10_next < 0);
}

/* Script phases that must settle before either a disk save or an in-place checkpoint jump. */
static inline int checkpoint_scripts_idle(const SaveWorld *w, int stage) {
    const Player *p = w->player;
    if (p->attack.state || tutorial_intro_locks_input(w->intro) || (w->start && stage_start_locks_input(w->start)) ||
        w->monitor->active || (w->battle->state != BATTLE_IDLE && w->battle->state != BATTLE_DONE) ||
        w->battle2->state == BATTLE2_FIGHT ||
        !save_gm11_settled(w->gm11) || (w->train->touched && !w->train->done) || tutorial_boss_active(w->boss)) return 0;
    switch (stage) {
    case STAGE_MILITARY_BASE:
        return !w->military_base || military_base_saveable(w->military_base);
    case STAGE_PRISON:
        if (w->prison_sanda && !prison_sanda_saveable(w->prison_sanda)) return 0;
        if (w->prison) {
            if (p->exchange || w->prison->sup.eject) return 0;
            for (int i = 0; i < w->prison->sup.count; i++)
                if (w->prison->sup.state[i] != PACK_PLACED && w->prison->sup.state[i] != PACK_GONE) return 0;
        }
        return 1;
    case STAGE_RADIO_TOWER:
        /* The carrier runs off the tower's gameplay plane. */
        return !(fabsf(p->plane_x) > 200);
    case STAGE_WATER_WORKS:
        return w->water_works && water_works_saveable(w->water_works);
    case STAGE_POWER_PLANT: {
        const PowerPlant *pp = w->power_plant;
        return pp && pp->ready && pp->room < 0 && pp->cameo.run != 1 &&
               !(pp->cameo.slash >= 1 && pp->cameo.slash <= 3);
    }
    case STAGE_HIGHWAY: {
        const Highway *h = w->highway;
        if (!h || h->scroll.active || h->demo_cancelled || h->battle.state == 1 || h->timed.state == 1) return 0;
        const char *clip;
        float time, model[12];
        int loop;
        return !highway_helper_pose(h, &clip, &time, &loop, model);
    }
    default: return 1;
    }
}

static inline int save_game_allowed(const SaveWorld *w) {
    const Player *p = w->player;
    const int stage = w->stage && *w->stage >= 0 ? *w->stage : STAGE_CITY;
    /* Every stage: only what the file holds may be in play (no boss fight, spawned enemies, falling crates or
       open messages), Beck standing and controllable. */
    if (stage != STAGE_CITY) {
        if (!p->grounded || p->hidden || p->demo || (w->arena_boss && w->arena_boss->state != BS05_IDLE) ||
            w->crates->placed > SAVE_ALL_CRATES || save_placed_enemies(w->enemies) > SAVE_ALL_ENEMIES ||
            (stage != STAGE_RADIO_TOWER && !save_dialogue_idle(w->dialogue))) return 0;
        for (int index = 0; index < w->crates->count; index++) {
            const Crate *crate = &w->crates->c[index];
            if (stage == STAGE_RADIO_TOWER && (fabsf(crate->y - p->y) > 3000 || fabsf(crate->z - p->z) > 2000)) continue;
            if (crate->alive && (!crate->grounded || crate->fuse > 0)) return 0;
        }
        for (int index = 0; index < w->enemies->count; index++) {
            const Enemy *enemy = &w->enemies->e[index];
            if (stage == STAGE_RADIO_TOWER && (fabsf(enemy->y - p->y) > 3000 || fabsf(enemy->z - p->z) > 2000)) continue;
            if (enemy->alive && enemy->spawned) return 0;
        }
    }
    if (stage == STAGE_POWER_PLANT && w->crates->count > SAVE_MAX_CRATES) return 0;
    if (stage == STAGE_HIGHWAY && (!w->highway || w->highway->count != w->level->mover_count ||
        w->highway->count > HIGHWAY_MAX_MOVERS || w->crates->count > SAVE_MAX_CRATES ||
        save_placed_enemies(w->enemies) > SAVE_MAX_ENEMIES)) return 0;
    return p->dead_time <= 0.0f && p->health > 0 && checkpoint_scripts_idle(w, stage);
}

static inline void save_game_capture(const SaveWorld *w, SaveGame *g) {
    const Player *p = w->player;
    memset(g, 0, sizeof(*g));
    memcpy(g->magic, "MN9V", 4);
    g->version = SAVE_VERSION;
    g->size = sizeof(*g);
    g->stage = w->stage && *w->stage >= 0 ? (uint32_t)*w->stage : STAGE_CITY;
    g->character = (uint32_t)p->character;
    if (w->progress) g->progress = *w->progress;
    g->level_check = save_level_check(w->level);
    g->play_time = *w->play_time;
    g->result_time = w->boss->stats.time;
    g->score = w->enemies->score;
    g->y = p->y;
    g->z = p->z;
    g->checkpoint[0] = p->checkpoint[0];
    g->checkpoint[1] = p->checkpoint[1];
    g->facing = p->facing;
    g->health = p->health;
    g->checkpoint_volume = p->checkpoint_volume;
    memcpy(g->xel_time, p->xel_time, sizeof(g->xel_time));
    g->weapon = (uint32_t)p->weapon;
    memcpy(g->weapon_energy, p->weapon_energy, sizeof(g->weapon_energy));
    memcpy(g->xel_order, p->xel_order, sizeof(g->xel_order));
    g->xel_sequence = p->xel_sequence;
    g->flags = (w->monitor->finished ? SAVE_MONITOR : 0) | (w->battle->state == BATTLE_DONE ? SAVE_BATTLE : 0) |
               (w->battle2->state == BATTLE2_DONE ? SAVE_BATTLE2 : 0) | (w->train->done ? SAVE_TRAIN : 0);
    for (int r = 0; r < GM11_ROADS; r++)
        if (w->gm11->touched[r]) g->flags |= SAVE_ROAD0 << r;
    for (int i = 0; i < CALLS; i++)
        if (w->calls->touched[i]) g->flags |= SAVE_CALL0 << i;
    if (w->boss->call_touched) g->flags |= SAVE_BOSS_CALL;
    g->enemy_count = save_placed_enemies(w->enemies);
    if (g->enemy_count > SAVE_ALL_ENEMIES) g->enemy_count = SAVE_ALL_ENEMIES;
    for (uint32_t i = 0; i < g->enemy_count; i++) *save_enemy_gone(g, i) = !w->enemies->e[i].alive;
    /* More crates than the file holds cannot match an unfinished save on load. */
    g->crate_count = (uint32_t)(w->crates->placed < SAVE_ALL_CRATES ? w->crates->placed : SAVE_ALL_CRATES);
    for (uint32_t i = 0; i < g->crate_count; i++) *save_crate_gone(g, i) = !w->crates->c[i].alive;
    if (w->items) g->one_ups_taken = items_one_ups_taken(w->items);
    if (g->stage == STAGE_HIGHWAY && w->highway) {
        const Highway *highway = w->highway;
        SaveHighway *saved = &g->highway;
        saved->count = highway->count <= HIGHWAY_MAX_MOVERS ? highway->count : 0;
        saved->car_count = highway->car_count <= HIGHWAY_CAR_LOOPS ? highway->car_count : 0;
        saved->flags = (highway->timed.state == 2 ? SAVE_HIW_TIMED : 0) |
                       (highway->battle.state == 2 ? SAVE_HIW_BATTLE : 0) |
                       (highway->scroll.finished ? SAVE_HIW_SCROLL : 0) |
                       (highway->helper_started ? SAVE_HIW_HELPER : 0) |
                       (highway->helper_second_started ? SAVE_HIW_HELPER2 : 0) |
                       (highway->demo_cancelled ? SAVE_HIW_CANCELLED : 0) |
                       (highway->dialogue_started[0] ? SAVE_HIW_DIALOGUE0 : 0) |
                       (highway->dialogue_started[1] ? SAVE_HIW_DIALOGUE1 : 0) |
                       (highway->transition_done & 1 ? SAVE_HIW_TUNNEL : 0) |
                       (highway->transition_done & 2 ? SAVE_HIW_SUNSET : 0);
        saved->furthest_y = highway->furthest_y;
        saved->scroll_time = highway->scroll.time;
        saved->helper_time = highway->helper_time;
        memcpy(saved->traffic, highway->traffic, sizeof(saved->traffic));
        for (unsigned index = 0; index < saved->count; index++) {
            const LevelMoverState *state = &w->level->mover_state[index];
            saved->movers[index] = (SaveMoverState){.hidden = state->hidden, .destroyed = state->destroyed,
                .offset = {state->offset[0], state->offset[1], state->offset[2]}, .roll = state->roll, .pitch = state->pitch};
            saved->strength[index] = highway->motion[index].strength;
            saved->enabled[index] = !!highway->motion[index].enabled;
            saved->active[index] = !!highway->motion[index].active;
        }
        for (unsigned index = 0; index < saved->car_count; index++) {
            saved->car_time[index] = highway->cars[index].time;
            if (highway->cars[index].started) saved->car_started |= 1u << index;
        }
        for (uint32_t index = 0; index < g->enemy_count && index < SAVE_MAX_ENEMIES; index++) {
            const Enemy *enemy = &w->enemies->e[index];
            memcpy(saved->enemies[index], (float[3]){enemy->x, enemy->y, enemy->z}, sizeof(float[3]));
        }
        for (uint32_t index = 0; index < g->crate_count && index < SAVE_MAX_CRATES; index++) {
            const Crate *crate = &w->crates->c[index];
            memcpy(saved->crates[index], (float[3]){crate->x, crate->y, crate->z}, sizeof(float[3]));
            saved->crate_health[index] = crate->health > 0 ? crate->health : 0;
        }
        for (int index = 0; w->dialogue && index < DIALOGUE_MAX; index++)
            if (w->dialogue->done[index]) saved->dialogue_done |= 1u << index;
    }
    if (g->stage == STAGE_POWER_PLANT && w->power_plant) {
        const PowerPlant *pp = w->power_plant;
        for (int r = 0; r < PP_ROOMS; r++)
            if (pp->state[r] == PP_CLEARED) g->stage_flags |= SAVE_PP_ROOM0 << r;
        if (pp->cameo.run == 2) g->stage_flags |= SAVE_PP_RUN;
        if (pp->cameo.slash == 4) g->stage_flags |= SAVE_PP_SLASH;
        if (pp->cameo.swarm.alive <= 0) g->stage_flags |= SAVE_PP_SWARM_OUT;
    }
    if (g->stage == STAGE_WATER_WORKS && w->water_works) g->stage_flags = water_works_save_flags(w->water_works);
    if (g->stage == STAGE_MILITARY_BASE && w->military_base)
        g->stage_flags = military_base_save_flags(w->military_base);
    if (g->stage == STAGE_PRISON && w->prison_sanda) g->stage_flags = prison_sanda_save_flags(w->prison_sanda);
    if (g->stage == STAGE_PRISON && w->prison) {
        const Prison *p = w->prison;
        SavePrison *s = &g->prison;
        s->present = 1;
        s->door_count = p->door_count;
        s->card_count = p->card_count;
        s->support_count = p->sup.count;
        s->keys = p->keys;
        s->collected = p->collected;
        for (int i = 0; i < PRISON_DOORS; i++) s->open[i] = p->open[i], s->open_time[i] = p->open_time[i];
        for (int i = 0; i < PRISON_CARDS; i++) s->taken[i] = p->taken[i];
        for (int i = 0; i < PRISON_SUPPORTS; i++) s->support_gone[i] = p->sup.state[i] == PACK_GONE;
        for (int i = 0; i < 3; i++) s->group_count[i] = p->group_count[i];
        for (int i = 0; i < CRATE_MAX / 32; i++) s->containers_open[i] = (uint32_t)(p->containers_open[i / 2] >> (32 * (i & 1)));
    }
    for (int index = 0; g->stage != STAGE_CITY && w->dialogue && index < DIALOGUE_MAX; index++)
        if (w->dialogue->done[index]) g->dialogue_done |= 1u << index;
    if (g->stage == STAGE_RADIO_TOWER && w->dialogue && w->dialogue->data) {
        for (int index = 0; index < w->dialogue->data->message_count; index++) {
            if (w->dialogue->wait[index] >= 0 ||
                (w->dialogue->current == index && message_active(&w->dialogue->msg))) {
                g->dialogue_pending |= 1u << index;
                g->dialogue_done &= ~(1u << index);
            }
        }
    }
}

static inline int save_number_finite(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return (bits & 0x7f800000u) != 0x7f800000u;
}

static inline int save_number_in_range(float value, float minimum, float maximum) {
    return save_number_finite(value) && value >= minimum && value <= maximum;
}

static inline int save_prison_valid(const SavePrison *s) {
    if (!s->present) {
        const SavePrison empty = {0};
        return !memcmp(s, &empty, sizeof(empty));
    }
    if (s->present != 1) return 0;
    if (s->door_count > PRISON_DOORS || s->card_count > PRISON_CARDS || s->support_count > PRISON_SUPPORTS) return 0;
    unsigned taken = 0, spent = 0;
    for (int i = 0; i < PRISON_DOORS; i++) {
        if (s->open[i] > (i < (int)s->door_count ? 1u : 0u) ||
            !save_number_in_range(s->open_time[i], 0, 60) || (!s->open[i] && s->open_time[i] != 0)) return 0;
        spent += s->open[i];
    }
    for (int i = 0; i < PRISON_CARDS; i++) {
        if (s->taken[i] > (i < (int)s->card_count ? 1u : 0u)) return 0;
        taken += s->taken[i];
    }
    for (int i = 0; i < PRISON_SUPPORTS; i++)
        if (s->support_gone[i] > (i < (int)s->support_count ? 1u : 0u)) return 0;
    return s->collected == taken && spent <= taken && s->keys == taken - spent &&
           s->group_count[0] == 0 && s->group_count[1] <= 2 && s->group_count[2] <= 3;
}

static inline int save_highway_valid(const SaveGame *save) {
    const SaveHighway *saved = &save->highway;
    if (save->enemy_count > SAVE_MAX_ENEMIES || save->crate_count > SAVE_MAX_CRATES ||
        !saved->count || saved->count > HIGHWAY_MAX_MOVERS || saved->car_count > HIGHWAY_CAR_LOOPS || saved->flags & ~1023u ||
        saved->car_started & ~((1u << HIGHWAY_CAR_LOOPS) - 1) ||
        !save_number_in_range(saved->furthest_y, -1e9f, 1e9f) ||
        !save_number_in_range(saved->scroll_time, 0, 1e6f) ||
        !save_number_in_range(saved->helper_time, 0, 1e6f) ||
        (saved->scroll_time > 0 && !(saved->flags & SAVE_HIW_SCROLL))) return 0;
    for (unsigned index = 0; index < HIGHWAY_CAR_LOOPS; index++)
        if (!save_number_in_range(saved->car_time[index], 0, 1e6f)) return 0;
    for (unsigned index = 0; index < saved->count; index++) {
        const SaveMoverState *state = &saved->movers[index];
        if (state->hidden < 0 || state->hidden > 1 || state->destroyed < 0 || state->destroyed > 1 ||
            saved->enabled[index] > 1 || saved->active[index] > 1 ||
            !save_number_in_range(saved->strength[index], 0, 1e6f) ||
            !save_number_in_range(state->roll, -100, 100) || !save_number_in_range(state->pitch, -100, 100)) return 0;
        for (int axis = 0; axis < 3; axis++)
            if (!save_number_in_range(state->offset[axis], -1e6f, 1e6f)) return 0;
    }
    for (int lane = 0; lane < 2; lane++) {
        const HighwayTraffic *traffic = &saved->traffic[lane];
        if (traffic->count < 0 || traffic->count > 4 || traffic->current < -1 ||
            traffic->current >= (int)saved->count || traffic->last < 0 || traffic->last > 3 ||
            !save_number_in_range(traffic->wait, -1e6f, 1e6f)) return 0;
        for (int index = 0; index < traffic->count; index++)
            if (traffic->movers[index] < 0 || traffic->movers[index] >= (int)saved->count) return 0;
        if (traffic->count && traffic->last >= traffic->count) return 0;
        int selected = traffic->current == -1;
        for (int index = 0; index < traffic->count; index++)
            if (traffic->movers[index] == traffic->current) selected = 1;
        if (!selected && traffic->count) return 0;
    }
    for (uint32_t index = 0; index < save->enemy_count; index++)
        for (int axis = 0; axis < 3; axis++)
            if (!save_number_in_range(saved->enemies[index][axis], -1e6f, 1e6f)) return 0;
    for (uint32_t index = 0; index < save->crate_count; index++) {
        if (saved->crate_health[index] < 0 || saved->crate_health[index] > 1000000) return 0;
        for (int axis = 0; axis < 3; axis++)
            if (!save_number_in_range(saved->crates[index][axis], -1e6f, 1e6f)) return 0;
    }
    return 1;
}

static inline void save_game_capture_completed(const SaveWorld *world, uint32_t score, SaveGame *save) {
    save_game_capture(world, save);
    save->flags |= SAVE_STAGE_CLEAR;
    save->score = score;
}

static inline int save_game_write_file(const char *path, const SaveGame *g) {
    SaveGame current = *g;
    current.version = SAVE_VERSION;
    current.size = sizeof(current);
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    const int ok = fwrite(&current, sizeof(current), 1, f) == 1 && fflush(f) == 0 && mn9_fs_sync(f) == 0;
    return fclose(f) == 0 && ok ? 0 : -1;
}

/* Install a manual save only after the new file is fully written and synced. */
static inline int save_game_write(const char *path, const SaveGame *g) {
    char temporary[520];
    const int size = snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    if (size < 0 || size >= (int)sizeof(temporary)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (save_game_write_file(temporary, g) == 0 && mn9_fs_rename(temporary, path) == 0) return 0;
    const int error = errno;
    mn9_fs_remove(temporary);
    errno = error;
    return -1;
}

static inline SaveGame save_game_hub_snapshot(const SaveGame *completed, const StageProgress *progress, float play_time) {
    /* A hub save can also follow retirement from a checkpoint, with no stage-clear snapshot. */
    SaveGame save = completed->flags & SAVE_STAGE_CLEAR ? *completed : (SaveGame){
        .flags = SAVE_STAGE_CLEAR, .stage = STAGE_CITY, .character = PLAYER_BECK,
        .weapon = PLAYER_WEAPON_BUSTER, .play_time = play_time
    };
    memcpy(save.magic, "MN9V", 4);
    save.progress = *progress;
    return save;
}

static inline int save_game_write_hub(const char *path, const SaveGame *completed,
                                      const StageProgress *progress, float play_time) {
    const SaveGame save = save_game_hub_snapshot(completed, progress, play_time);
    return save_game_write(path, &save);
}

static inline int save_game_read(const char *path, SaveGame *g);

/* A diagnostic can substitute the temporary-file writer to exercise a failed write on-device. */
static inline int save_autosave_write_with(AutoSave *autosave, const char *dir, const SaveGame *save,
                                           int (*write_override)(const char *, const SaveGame *, void *), void *context) {
    char path[512], temporary[520], backup[520];
    save_game_path(path, sizeof(path), dir, SAVE_AUTOSAVE_SLOT);
    snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    snprintf(backup, sizeof(backup), "%s.bak", path);
    int result = write_override ? write_override(temporary, save, context) : save_game_write_file(temporary, save);
    int moved = 0;
    if (result == 0) {
        int mode;
        if (mn9_fs_mode(path, &mode) == 0) {
            SaveGame previous;
            if (!S_ISREG(mode)) result = -1;
            else if (save_game_read(path, &previous) == 0) {
                result = mn9_fs_rename(path, backup);
                moved = result == 0;
            } else result = mn9_fs_remove(path);
        } else if (errno != ENOENT) result = -1;
        if (result == 0) result = mn9_fs_rename(temporary, path);
        if (result == 0) mn9_fs_remove(backup);
        else if (moved) mn9_fs_rename(backup, path);
    }
    if (result != 0) mn9_fs_remove(temporary);
    autosave->pending = 0;
    autosave->failed = result != 0;
    autosave->notice_time = result == 0 ? 2.5f : 6.0f;
    return result == 0 ? 1 : -1;
}

static inline int save_autosave_write(AutoSave *autosave, const char *dir, const SaveGame *save) {
    return save_autosave_write_with(autosave, dir, save, NULL, NULL);
}

/* save_autosave_update's decision: 1 with *save captured when a checkpoint autosave is due (the caller writes it). */
static inline int save_autosave_due(AutoSave *autosave, const SaveWorld *world, SaveGame *save) {
    const Player *player = world->player;
    if (player_has_event(player, PEV_DEATH) || player_has_event(player, PEV_RESPAWN) || player_has_event(player, PEV_WARP) ||
        player->dead_time > 0.0f || player->health <= 0) {
        autosave->pending = 0;
        return 0;
    }
    if (player_has_event(player, PEV_CHECKPOINT) && player->checkpoint_volume != autosave->checkpoint_volume) {
        autosave->checkpoint_volume = player->checkpoint_volume;
        autosave->pending = 1;
    }
    if (!autosave->pending || !player->grounded || player->demo || !save_game_allowed(world)) return 0;
    save_game_capture(world, save);
    return 1;
}

static inline int save_autosave_update(AutoSave *autosave, const SaveWorld *world, const char *dir) {
    SaveGame save;
    return save_autosave_due(autosave, world, &save) ? save_autosave_write(autosave, dir, &save) : 0;
}

static inline size_t save_progress_size(uint32_t version) {
    return version <= 8 ? SAVE_PROGRESS_SIZE_V8 : version <= 12 ? SAVE_PROGRESS_SIZE_V12 :
           version == 13 ? SAVE_PROGRESS_SIZE_V13 : version <= 15 ? SAVE_PROGRESS_SIZE_V15 :
           version == 16 ? SAVE_PROGRESS_SIZE_V16 : sizeof(StageProgress);
}

/* Expands the progress in a v4..v16 file read into g in its original layout. Missing fields start at zero,
   except that before v14 any clear not Ray's counts as Beck's. */
static inline void save_progress_upgrade(SaveGame *g, size_t size) {
    unsigned char *base = (unsigned char *)g;
    const size_t at = offsetof(SaveGame, progress), old_size = save_progress_size(g->version);
    StageProgress progress = {0};
    if (g->version <= 8) {
        uint32_t old[SAVE_PROGRESS_SIZE_V8 / 4];
        memcpy(old, base + at, sizeof(old));
        progress.cleared = old[0];
        progress.recorded = old[1];
        memcpy(progress.score, old + 2, SAVE_PROGRESS_STAGES_V8 * 4);
        memcpy(progress.rank, old + 2 + SAVE_PROGRESS_STAGES_V8, SAVE_PROGRESS_STAGES_V8 * 4);
    } else memcpy(&progress, base + at, old_size);
    if (g->version <= 13) progress.beck_cleared = progress.cleared & ~progress.ray_cleared;
    memmove(base + at + sizeof(StageProgress), base + at + old_size, size - at - old_size);
    g->progress = progress;
}

/* Writes the v9..v16 prefix of progress and the fields after it; g->size counts the old layout. For tests. */
static inline int save_game_fwrite_old(FILE *f, const SaveGame *g, size_t progress_size) {
    const size_t at = offsetof(SaveGame, progress), rest = g->size - at - progress_size;
    return fwrite(g, at + progress_size, 1, f) == 1 &&
           fwrite((const unsigned char *)g + at + sizeof(StageProgress), rest, 1, f) == 1 ? 0 : -1;
}

/* A development build of v14 accidentally included 40 extra bytes per mover (Avi's animation matrix).
   Accept those files too, ignoring rotation data the Highway doesn't use. */
#define SAVE_V14_MOVER_EXTRA 40
static inline int save_game_read_wide_v14(FILE *f, SaveGame *g, size_t header_size) {
    /* Rebuild the compact v14 byte layout for save_progress_upgrade. */
    const size_t movers = offsetof(SaveGame, highway) + offsetof(SaveHighway, movers) -
                          (sizeof(StageProgress) - SAVE_PROGRESS_SIZE_V15);
    unsigned char *data = (unsigned char *)g;
    if (fread(data + header_size, movers - header_size, 1, f) != 1) return 0;
    for (unsigned i = 0; i < HIGHWAY_MAX_MOVERS; i++)
        if (fread(data + movers + i * sizeof(SaveMoverState), sizeof(SaveMoverState), 1, f) != 1 ||
            fseek(f, SAVE_V14_MOVER_EXTRA, SEEK_CUR) != 0) return 0;
    const size_t end = movers + sizeof(g->highway.movers);
    if (fread(data + end, SAVE_SIZE_V14 - end, 1, f) != 1) return 0;
    g->size = SAVE_SIZE_V14;
    return 1;
}

/* Returns 0 for a valid supported save; it may still belong to another level export. */
static inline int save_game_read(const char *path, SaveGame *g) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    memset(g, 0, sizeof(*g));
    const size_t header_size = offsetof(SaveGame, level_check);
    int ok = fread(g, header_size, 1, f) == 1 && !memcmp(g->magic, "MN9V", 4);
    size_t expected = 0;
    if (ok) {
        expected = g->version == 1 || g->version == 2 ? offsetof(SaveGame, xel_time) :
                    g->version == 3 ? offsetof(SaveGame, progress) :
                    g->version == 4 ? offsetof(SaveGame, stage) :
                    g->version == 5 ? offsetof(SaveGame, weapon) :
                    g->version == 6 ? offsetof(SaveGame, enemy_gone_more) :
                    g->version == 7 ? offsetof(SaveGame, crate_gone_more) :
                    g->version <= 9 ? offsetof(SaveGame, dialogue_pending) :
                    g->version == 10 ? offsetof(SaveGame, prison) :
                    g->version == 11 ? offsetof(SaveGame, character) :
                    g->version <= 14 ? offsetof(SaveGame, one_ups_taken) :
                    g->version <= 16 ? offsetof(SaveGame, result_time) : sizeof(*g);
        if (g->version >= 4) expected -= sizeof(StageProgress) - save_progress_size(g->version);
        if (g->version == 14 && g->size == SAVE_SIZE_V14 + HIGHWAY_MAX_MOVERS * SAVE_V14_MOVER_EXTRA) {
            ok = save_game_read_wide_v14(f, g, header_size);
        } else {
            ok = g->version >= 1 && g->version <= SAVE_VERSION && g->size == expected;
            if (ok) ok = fread((unsigned char *)g + header_size, expected - header_size, 1, f) == 1;
        }
    }
    fclose(f);
    if (ok && g->version >= 4 && g->version <= 16) save_progress_upgrade(g, expected);
    if (ok && g->version < 12) g->character = g->stage == STAGE_PRISON ? PLAYER_CALL : PLAYER_BECK;
    if (!ok || g->character >= PLAYER_CHARACTERS || g->enemy_count > (g->version >= 7 ? SAVE_ALL_ENEMIES : SAVE_MAX_ENEMIES) ||
        g->crate_count > (g->version >= 8 ? SAVE_ALL_CRATES : SAVE_MAX_CRATES) || g->stage >= SELECT_STAGE_COUNT ||
        g->stage_flags & ~SAVE_STAGE_FLAGS) return -1;
    if (g->version < 6)
        for (int weapon = 0; weapon < PLAYER_WEAPON_COUNT; weapon++) g->weapon_energy[weapon] = PLAYER_WEAPON_ENERGY;
    if (g->weapon >= PLAYER_WEAPON_COUNT || !(PLAYER_SUPPORTED_WEAPONS & (1u << g->weapon))) return -1;
    for (int weapon = 0; weapon < PLAYER_WEAPON_COUNT; weapon++) {
        uint32_t bits;
        memcpy(&bits, &g->weapon_energy[weapon], sizeof(bits));
        if ((bits & UINT32_C(0x7f800000)) == UINT32_C(0x7f800000) ||
            g->weapon_energy[weapon] < 0 || g->weapon_energy[weapon] > PLAYER_WEAPON_ENERGY) return -1;
    }
    for (int kind = 0; kind < 3; kind++)
        if (!isfinite(g->xel_time[kind]) || g->xel_time[kind] < 0 || g->xel_time[kind] > ACXEL_DURATION) return -1;
    for (int slot = 0; slot < 2; slot++)
        if (g->recovery[slot] < 0 || g->recovery[slot] > ACXEL_STOCK_MAX) return -1;
    if (g->version < 4 && (g->flags & SAVE_STAGE_CLEAR)) g->progress.cleared = 1;
    if (!save_number_finite(g->result_time) || g->result_time < 0 ||
        g->progress.clear_seconds > STAGE_PROGRESS_MAX_SECONDS || g->progress.ray_briefing_seen > 1 ||
        g->progress.cleared & ~((1u << SELECT_STAGE_COUNT) - 1) ||
        g->progress.recorded & ~g->progress.cleared ||
        (g->progress.ray_cleared | g->progress.beck_cleared | g->progress.call_cleared) & ~g->progress.cleared) return -1;
    for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++)
        if (g->progress.score[stage] > 9999999u || g->progress.rank[stage] > 21u) return -1;
    if (g->stage == STAGE_HIGHWAY && !save_highway_valid(g)) return -1;
    if (g->stage == STAGE_PRISON && g->version >= 11 && !save_prison_valid(&g->prison)) return -1;
    /* Old files know at most the last clear's time. A hub-only snapshot also sets SAVE_STAGE_CLEAR,
       but has no level check and may carry a retired checkpoint's timer. */
    if (g->version <= 16 && (g->flags & SAVE_STAGE_CLEAR) && g->level_check &&
        (g->progress.cleared & (1u << g->stage)) && save_number_finite(g->play_time) &&
        g->play_time >= 0 && (double)g->play_time < STAGE_PROGRESS_MAX_SECONDS + 1u)
        g->progress.clear_seconds = (uint32_t)g->play_time;
    return 0;
}

static inline int save_game_read_slot(const char *dir, int slot, SaveGame *save) {
    if (slot < 0 || slot > SAVE_AUTOSAVE_SLOT) return -1;
    char path[512], backup[520];
    save_game_path(path, sizeof(path), dir, slot);
    if (save_game_read(path, save) == 0) return 0;
    if (slot != SAVE_AUTOSAVE_SLOT) return -1;
    snprintf(backup, sizeof(backup), "%s.bak", path);
    return save_game_read(backup, save);
}

static inline uint32_t save_game_ray_only_clears(const StageProgress *p) {
    return p->ray_cleared & ~(p->beck_cleared | p->call_cleared);
}

/* GetSaveDataInfo sums the best scores for the main campaign, not the current checkpoint's score. */
static inline uint32_t save_game_slot_score(const SaveGame *g) {
    if (g->version < 4) return g->flags & SAVE_STAGE_CLEAR ? g->score : 0;
    const StageProgress *p = &g->progress;
    /* The port shares best scores across characters; only Ray-only clears can be distinguished. */
    const uint32_t recorded = p->recorded & ~save_game_ray_only_clears(p);
    uint32_t score = 0;
    for (int stage = 0; stage < SELECT_CARD_COUNT; stage++)
        if (recorded & (1u << stage)) score += p->score[stage];
    return score;
}

/* What the save files page shows. */
static inline void save_game_slots(PauseMenu *m, const char *dir) {
    for (int k = 0; k < PAUSE_SLOTS; k++) {
        SaveGame g;
        m->slot[k] = (PauseSlot){0};
        if (save_game_read_slot(dir, k, &g) == 0) {
            /* The original previews the main campaign's forms, not Ray's variation codes. */
            const unsigned cleared = g.progress.cleared & ~save_game_ray_only_clears(&g.progress);
            m->slot[k] = (PauseSlot){1, g.progress.clear_seconds, save_game_slot_score(&g), stage_weapons(cleared) >> 1};
        }
    }
}

/* Runs the road collapse for every road Beck had reached until Bs10 waits again (or is gone): no sound, no effects. */
static inline void save_gm11_replay(TutorialGm11 *g, Player *p, uint32_t flags) {
    if (!g->active) return;
    const float y = p->y, z = p->z;
    for (int r = 0; r < GM11_ROADS; r++) {
        if (!(flags & (SAVE_ROAD0 << r))) continue;
        p->y = gm11_trigger_y[r];
        p->z = GM11_TRIGGER_Z - GM11_PLAYER_HALF;
        tutorial_gm11_update(g, SAVE_REPLAY_DT, p, NULL, NULL);
        for (float t = 0.0f; t < SAVE_REPLAY_LIMIT && !save_gm11_settled(g); t += SAVE_REPLAY_DT)
            tutorial_gm11_update(g, SAVE_REPLAY_DT, p, NULL, NULL);
    }
    p->y = y;
    p->z = z;
}

/* The save belongs to this level export and enemy / crate set (a stage reset keeps both counts). */
static inline int save_game_fits(const SaveWorld *w, const SaveGame *g) {
    const uint32_t stage = w->stage && *w->stage >= 0 ? (uint32_t)*w->stage : STAGE_CITY;
    if (g->stage != stage) return 0;
    if (stage == STAGE_PRISON && g->version >= 11 && !save_prison_valid(&g->prison)) return 0;
    if (stage == STAGE_PRISON && g->version >= 11 && g->prison.present) {
        const Prison *p = w->prison;
        const SavePrison *s = &g->prison;
        if (!p || !save_prison_valid(s) || s->door_count != (unsigned)p->door_count ||
            s->card_count != (unsigned)p->card_count || s->support_count != (unsigned)p->sup.count) return 0;
        unsigned groups[3] = {0};
        for (int i = 0; i < p->card_count; i++)
            if (s->taken[i] && p->groups[i] > 0 && p->groups[i] < 3) groups[p->groups[i]]++;
        if (memcmp(groups, s->group_count, sizeof(groups))) return 0;
    }
    if (stage == STAGE_HIGHWAY) {
        if (!w->highway || !save_highway_valid(g) || g->highway.count != w->highway->count ||
            g->highway.count != w->level->mover_count || g->highway.car_count != w->highway->car_count ||
            g->highway.scroll_time > w->highway->scroll.duration) return 0;
        for (int lane = 0; lane < 2; lane++)
            if (g->highway.traffic[lane].count != w->highway->traffic[lane].count ||
                memcmp(g->highway.traffic[lane].movers, w->highway->traffic[lane].movers,
                       sizeof(g->highway.traffic[lane].movers))) return 0;
    }
    const uint32_t placed = save_placed_enemies(w->enemies);
    int enemies_fit = g->enemy_count == placed;
    if (g->enemy_count == 21 && placed == 37 && w->level->enemy_count == 18) {
        enemies_fit = 1;
        for (uint32_t index = 18; index < placed; index++) {
            const int expected = index < 21 ? ENEMY_ZK05 : index < 23 ? ENEMY_ZK01 :
                                 index < 27 ? ENEMY_ZK04 : ENEMY_ZK09;
            if (w->enemies->e[index].type != expected) enemies_fit = 0;
        }
    }
    return (g->version == 1 || g->level_check == save_level_check(w->level)) &&
           enemies_fit &&
           g->crate_count == (uint32_t)w->crates->placed;
}

/* After the caller's New Game reset (player at the start, everything initialised, no respawn pending). Returns 0, or
   -1 (nothing changed) when the save does not fit. */
static inline int save_game_apply(const SaveWorld *w, const SaveGame *g) {
    Player *p = w->player;
    Enemies *s = w->enemies;
    Crates *c = w->crates;
    if (!save_game_fits(w, g)) return -1;
    if (w->progress) *w->progress = g->progress;
    *w->play_time = g->play_time;
    w->boss->stats.time = g->result_time;
    s->score = g->score;
    for (uint32_t i = 0; i < g->enemy_count; i++)
        if (*save_enemy_gone((SaveGame *)g, i)) s->e[i].alive = 0;
    for (uint32_t i = 0; i < g->crate_count; i++)
        if (*save_crate_gone((SaveGame *)g, i)) c->c[i].alive = 0;
    if (w->items) items_restore_one_ups(w->items, g->version >= 15 ? g->one_ups_taken : 0);
    tutorial_intro_skip(w->intro);
    if (w->start) stage_start_skip(w->start);
    if (g->stage == STAGE_ROBOT_FACTORY && w->dialogue) stage_dialogue_skip_start(w->dialogue);
    if (g->stage == STAGE_CITY) {
        w->help->stage_start = 1;
        if (g->flags & SAVE_MONITOR) {  /* monitor_finish after Monitor 5 */
            w->monitor->started = w->monitor->finished = 1;
            w->monitor->active = w->monitor->capture = 0;
            w->monitor->mat.change_num = 5;
        }
        if (g->flags & SAVE_BATTLE) {  /* TutorialForceBattle Out, without MS0011 */
            w->battle->state = BATTLE_DONE;
            w->battle->ignore_dash = w->battle->ignore_attack = 0;
            w->battle->after_t = -1.0f;
        }
        if (g->flags & SAVE_BATTLE2) w->battle2->state = BATTLE2_DONE;
        for (int i = 0; i < CALLS; i++)
            if (g->flags & (SAVE_CALL0 << i)) w->calls->touched[i] = 1;
        if (g->flags & SAVE_BOSS_CALL) w->boss->call_touched = 1;
        crates_set_walls(c, &p->grid, NULL, 0);
        save_gm11_replay(w->gm11, p, g->flags);
        if ((g->flags & SAVE_TRAIN) && w->train->active) {
            w->train->touched = 1;
            w->train->t = 1000.0f;
            tutorial_train_update(w->train, 0.0f, p, NULL, NULL);
        }
    }
    p->y = p->previous_y = g->y;
    p->z = p->previous_z = g->z;
    p->facing = g->facing < 0 ? -1 : 1;
    p->health = g->health > 0 && g->health <= PLAYER_BOOST_HEALTH ? g->health : PLAYER_MAX_HEALTH;
    p->checkpoint[0] = g->checkpoint[0];
    p->checkpoint[1] = g->checkpoint[1];
    p->checkpoint_volume = g->checkpoint_volume;
    player_set_weapons(p, stage_progress_weapons(&g->progress, (int)g->character));
    p->weapon = p->weapons & (1u << g->weapon) ? (int)g->weapon : PLAYER_WEAPON_BUSTER;
    memcpy(p->weapon_energy, g->weapon_energy, sizeof(p->weapon_energy));
    p->energy_time = 0;
    memset(&p->attack, 0, sizeof(p->attack));
    if (g->version >= 3) {
        memcpy(p->xel_time, g->xel_time, sizeof(p->xel_time));
        for (int slot = 0; slot < 2; slot++) p->health += g->recovery[slot] * PLAYER_MAX_HEALTH / ACXEL_STOCK_MAX;
        if (p->health > PLAYER_BOOST_HEALTH) p->health = PLAYER_BOOST_HEALTH;
        memcpy(p->xel_order, g->xel_order, sizeof(p->xel_order));
        p->xel_sequence = g->xel_sequence;
    }
    p->respawn_pending = 0;
    if (g->stage == STAGE_HIGHWAY) {
        Highway *highway = w->highway;
        const SaveHighway *saved = &g->highway;
        highway->furthest_y = saved->furthest_y;
        highway->scroll.time = saved->scroll_time;
        highway->scroll.active = 0;
        highway->scroll.finished = !!(saved->flags & SAVE_HIW_SCROLL);
        highway->timed.state = saved->flags & SAVE_HIW_TIMED ? 2 : 0;
        highway->battle.state = saved->flags & SAVE_HIW_BATTLE ? 2 : 0;
        highway->helper_started = !!(saved->flags & SAVE_HIW_HELPER);
        highway->helper_second_started = !!(saved->flags & SAVE_HIW_HELPER2);
        highway->helper_time = saved->helper_time;
        highway->demo_cancelled = !!(saved->flags & SAVE_HIW_CANCELLED);
        highway->dialogue_started[0] = !!(saved->flags & SAVE_HIW_DIALOGUE0);
        highway->dialogue_started[1] = !!(saved->flags & SAVE_HIW_DIALOGUE1);
        highway->transition_done = (saved->flags & SAVE_HIW_TUNNEL ? 1u : 0) |
                       (saved->flags & SAVE_HIW_SUNSET ? 2u : 0);
        memset(highway->helper_fx, 0, sizeof(highway->helper_fx));
        memcpy(highway->traffic, saved->traffic, sizeof(saved->traffic));
        for (unsigned index = 0; index < highway->count; index++) {
            const SaveMoverState *state = &saved->movers[index];
            w->level->mover_state[index] = (LevelMoverState){.hidden = state->hidden, .destroyed = state->destroyed,
                .offset = {state->offset[0], state->offset[1], state->offset[2]}, .roll = state->roll, .pitch = state->pitch};
            highway->motion[index].strength = saved->strength[index];
            highway->motion[index].enabled = saved->enabled[index];
            highway->motion[index].active = saved->active[index];
        }
        for (unsigned index = 0; index < highway->car_count; index++) {
            highway->cars[index].time = saved->car_time[index];
            highway->cars[index].started = !!(saved->car_started & (1u << index));
        }
        for (unsigned index = 0; index < highway->demo_count; index++) {
            highway->demos[index].cut_done = highway->demos[index].cut_fx_done = highway->scroll.finished;
            highway->demos[index].explode_done = highway->scroll.finished ? 3u : 0u;
            highway->demos[index].presentation_done = highway->scroll.finished ? ~0u : 0u;
        }
        for (uint32_t index = 0; index < g->enemy_count; index++) {
            s->e[index].x = saved->enemies[index][0];
            s->e[index].y = saved->enemies[index][1];
            s->e[index].z = saved->enemies[index][2];
        }
        for (uint32_t index = 0; index < g->crate_count; index++) {
            c->c[index].x = saved->crates[index][0];
            c->c[index].y = saved->crates[index][1];
            c->c[index].z = saved->crates[index][2];
            c->c[index].health = saved->crate_health[index];
        }
        if (w->dialogue) {
            for (int index = 0; index < DIALOGUE_MAX; index++) {
                w->dialogue->done[index] = !!(saved->dialogue_done & (1u << index));
                if (w->dialogue->done[index]) w->dialogue->wait[index] = -1;
            }
        }
        level_movers_update(w->level);
        crates_refresh(c, &p->grid);
    }
    if (g->stage == STAGE_POWER_PLANT && w->power_plant) {
        /* power_plant_init (first update) arms the uncleared rooms and removes the cleared rooms' decor. */
        PowerPlant *pp = w->power_plant;
        for (int r = 0; r < PP_ROOMS; r++)
            if (g->stage_flags & (SAVE_PP_ROOM0 << r)) pp->state[r] = PP_CLEARED;
        power_plant_cameo_reset(&pp->cameo, !!(g->progress.cleared & (1u << STAGE_HIGHWAY)));
        if (g->stage_flags & SAVE_PP_RUN) pp->cameo.run = 2;
        if (g->stage_flags & SAVE_PP_SLASH) pp->cameo.slash = 4, pp->cameo.break_t = 1000.0f;  /* the glass is gone */
        if (g->stage_flags & SAVE_PP_SWARM_OUT) {
            for (int i = 0; i < GM22_CHILDREN; i++) pp->cameo.swarm.c[i].gone = 1;
            pp->cameo.swarm.alive = 0;
            pp->cameo.swarm.state = 2;
        }
    }
    if (g->stage == STAGE_WATER_WORKS && w->water_works) {
        water_works_load_flags(w->water_works, g->stage_flags, w->level, p);
        crates_refresh(c, &p->grid);
    }
    if (g->stage == STAGE_MILITARY_BASE && w->military_base)
        military_base_load_flags(w->military_base, g->stage_flags, w->level, c, &p->grid,
                                 !!(g->progress.cleared & (1u << STAGE_WATER_WORKS)));
    if (g->stage == STAGE_PRISON) {
        if (w->prison) {
            Prison *pr = w->prison;
            const SavePrison *saved = &g->prison;
            prison_reset(pr);  /* v1..10 did not record this world: deterministic fresh actors. */
            if (g->version >= 11 && saved->present) {
                pr->keys = saved->keys;
                pr->collected = saved->collected;
                for (int i = 0; i < PRISON_DOORS; i++) {
                    pr->open[i] = saved->open[i];
                    pr->open_time[i] = fminf(saved->open_time[i], pr->clip_length);
                }
                for (int i = 0; i < PRISON_CARDS; i++) pr->taken[i] = saved->taken[i];
                for (int i = 0; i < PRISON_SUPPORTS; i++) pr->sup.state[i] = saved->support_gone[i] ? PACK_GONE : PACK_PLACED;
                for (int i = 0; i < 3; i++) pr->group_count[i] = saved->group_count[i];
                for (int i = 0; i < CRATE_MAX / 32; i++)
                    pr->containers_open[i / 2] |= (uint64_t)saved->containers_open[i] << (32 * (i & 1));
            }
        }
        p->exchange = EXCHANGE_NONE;
        p->exchange_time = 0;
        p->demo = 0;
        p->event_count = 0;
        if (w->dialogue) {
            const StageDialogue *data = w->dialogue->data;
            const AudioBank *bank = w->dialogue->msg.bank, *stage_bank = w->dialogue->msg.voices;
            stage_dialogue_reset(w->dialogue, data, bank, stage_bank);
            for (int i = 0; i < DIALOGUE_MAX; i++) w->dialogue->wait[i] = -1;
        }
        if (w->prison_sanda) prison_sanda_load_flags(w->prison_sanda, g->stage_flags);
    }
    if (g->stage != STAGE_CITY && g->stage != STAGE_HIGHWAY && w->dialogue)
        for (int index = 0; index < DIALOGUE_MAX; index++) {
            w->dialogue->done[index] = !!(g->dialogue_done & (1u << index));
            if (w->dialogue->done[index]) w->dialogue->wait[index] = -1;
            if (g->stage == STAGE_RADIO_TOWER && w->dialogue->data &&
                index < w->dialogue->data->message_count && (g->dialogue_pending & (1u << index)))
                dialogue_queue(w->dialogue, index);
        }
    if (g->stage == STAGE_MILITARY_BASE) military_base_resume_dialogue(w->dialogue, NULL, w->level, p);
    if (g->stage == STAGE_PRISON && w->prison) {
        /* Publish restored walls without touching pickups, supports or scripted triggers. */
        if (w->prison_sanda) {
            if (!w->prison_sanda->ready) psd_init(w->prison_sanda, w->level, &p->grid);
            prison_sanda_walls(w->prison_sanda, p, w->prison);
            prison_sanda_monitor(w->prison_sanda, w->level);
        }
        prison_publish_walls(w->prison, p, c, &p->grid);
    }
    return 0;
}

#endif
