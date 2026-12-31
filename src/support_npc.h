#ifndef MN9_SUPPORT_NPC_H
#define MN9_SUPPORT_NPC_H
/* Patch support robots (MN9Spt01Pawn_Place / _Retry; every story stage's items.bin lists them in its MN9S section).
   Place: upside down on the floor (RevStay) until Beck comes within PlayerSearchRadius, then StateDrop: RevDrop,
   Sleep .25, Drop() + SEDrop, RevPull. Retry (a restart after enough deaths): hops in, Stay, Open, Drop(), Close.
   StateExit: TakeOff .5 s, StartFlight + SEExit, Flight, destroyed. Which robots come and what they drop follows the
   stage's retries (SelectPhase): with none only the boss robot, with more deaths every Place robot and bigger tables,
   from five on the Retry robots with power-ups. */
#include <string.h>
#include "character.h"
#include "items.h"

#define SUPPORT_NPCS 16      /* the Factory places 14 (5 Place, 9 Retry) */
#define SUPPORT_SLOTS 8      /* ESptDropItem: SDI_HealthS .. SDI_1Up (ItemArchetype[n]) */
#define SUPPORT_TABLES 11    /* Place Phase1Boss, Phase2..5 Normal / Boss; Retry Phase4, Phase5 */
#define SUPPORT_TABLE_MAX 8
#define SUPPORT_RETRY_MAX 9  /* Default__MN9UIDataStore.RetryCountMax */
#define SUPPORT_HOPS 2       /* Default__MN9Spt01Pawn_Retry.JumpCount */
#define SUPPORT_HOP_SPEED 1000.0f  /* JumpHeight (the launch speed) */
#define SUPPORT_GRAVITY 1800.0f    /* WorldInfo.DefaultGravityZ */

typedef struct {
    float pos[3], yaw;  /* actor location and yaw (radians) */
    float search;       /* PlayerSearchRadius */
    float target_z;     /* TargetOffsetZ */
    float gone_y;       /* Place: a restart from here on finds it gone (CheckRestartID: RestartID >= ExtraCost) */
    float from_y, until_y;  /* Retry: the restarts it comes on (RestartID == ExtraCost) */
    int boss, retry;
} SupportPlace;

typedef struct {
    int slot;
    float rate;  /* DropRate */
} SupportDrop;

/* Place: RevStay until Beck is near, RevDrop (+ Sleep .25, Drop), RevPull. Retry: hops in (StateJump / StateLand,
   Sleep .1 each), Stay .3 s, Open (Drop at its end), Sleep .2, Close. Both: StateExit's TakeOff .5 s, then Flight. */
enum { SUPPORT_WAIT, SUPPORT_DROP, SUPPORT_FLIP, SUPPORT_HOP, SUPPORT_LAND, SUPPORT_STAND, SUPPORT_OPEN, SUPPORT_HOLD,
       SUPPORT_CLOSE, SUPPORT_TAKEOFF, SUPPORT_FLIGHT, SUPPORT_GONE };
typedef struct {
    SupportPlace place[SUPPORT_NPCS];
    int count;
    Item kind[SUPPORT_SLOTS];  /* item templates per ESptDropItem (body 0: not ported, Item_1UpFromSpt01) */
    SupportDrop table[SUPPORT_TABLES][SUPPORT_TABLE_MAX];
    int table_count[SUPPORT_TABLES];
    int retries, phase;  /* DataStore.RetryCount and SelectPhase at the last (re)start */
    int state[SUPPORT_NPCS], hops[SUPPORT_NPCS];
    float time[SUPPORT_NPCS], lift[SUPPORT_NPCS], rise[SUPPORT_NPCS];
    unsigned dropped, exited;  /* robots that called Drop() / StartFlight() during the last update */
} SupportNpcs;

typedef struct {
    uint32_t body;
    int32_t heal;
    float radius, height, scale, yaw;
} SupportKindRecord;

typedef struct {
    float pos[3], yaw, search, target_z, gone_y, from_y, until_y;
    uint32_t flags;  /* 1 bBoss, 2 Retry */
} SupportPlaceRecord;

/* The MN9S section after items.bin's placements; NULL when there is none. */
static inline const uint8_t *support_section(const Character *items_model, size_t *size) {
    uint32_t head[3];
    if (!items_model || !items_model->extra || items_model->extra_size < sizeof(head)) return NULL;
    memcpy(head, items_model->extra, sizeof(head));
    const size_t at = sizeof(head) + (size_t)head[2] * sizeof(ItemRecord);
    if (memcmp(head, "MN9I", 4) != 0 || items_model->extra_size < at + 12 ||
        memcmp(items_model->extra + at, "MN9S", 4) != 0)
        return NULL;
    *size = items_model->extra_size - at;
    return items_model->extra + at;
}

/* Robots, item slots and drop tables from items.bin (MN9S v2, asset-importer gimmicks.rs support_robots). */
static inline void support_npcs_init(SupportNpcs *npcs, const Character *items_model) {
    memset(npcs, 0, sizeof(*npcs));
    size_t size = 0, at = 12;
    const uint8_t *s = support_section(items_model, &size);
    uint32_t head[3], n;
    if (!s) return;
    memcpy(head, s, sizeof(head));
    if (head[1] != 2 || head[2] != SUPPORT_SLOTS || size < at + SUPPORT_SLOTS * sizeof(SupportKindRecord) + 4) return;
    for (int i = 0; i < SUPPORT_SLOTS; i++, at += sizeof(SupportKindRecord)) {
        SupportKindRecord k;
        memcpy(&k, s + at, sizeof(k));
        npcs->kind[i] = (Item){.body = k.body, .heal = k.heal, .radius = k.radius, .height = k.height, .scale = k.scale,
                               .yaw = k.yaw};
    }
    memcpy(&n, s + at, 4);
    at += 4;
    if (n != SUPPORT_TABLES) return;
    for (int t = 0; t < SUPPORT_TABLES; t++) {
        if (size < at + 4) return;
        memcpy(&n, s + at, 4);
        at += 4;
        if (n > SUPPORT_TABLE_MAX || size < at + n * 8) return;
        for (uint32_t e = 0; e < n; e++, at += 8) {
            uint32_t slot;
            memcpy(&slot, s + at, 4);
            memcpy(&npcs->table[t][e].rate, s + at + 4, 4);
            npcs->table[t][e].slot = slot < SUPPORT_SLOTS ? (int)slot : 0;
        }
        npcs->table_count[t] = (int)n;
    }
    if (size < at + 4) return;
    memcpy(&n, s + at, 4);
    at += 4;
    if (n > SUPPORT_NPCS || size < at + n * sizeof(SupportPlaceRecord)) return;
    for (uint32_t i = 0; i < n; i++, at += sizeof(SupportPlaceRecord)) {
        SupportPlaceRecord r;
        memcpy(&r, s + at, sizeof(r));
        npcs->place[i] = (SupportPlace){{r.pos[0], r.pos[1], r.pos[2]}, r.yaw, r.search, r.target_z, r.gone_y,
                                        r.from_y, r.until_y, (r.flags & 1u) != 0, (r.flags & 2u) != 0};
        npcs->state[i] = SUPPORT_GONE;
    }
    npcs->count = (int)n;
}

/* SelectPhase at the port's Normal (the original's lowest difficulty, GDL_Easy) with the SupportForClear option on:
   the highest phase whose DropPhaseThreshold (1, 3, 5, 7 for phases 1..4) the stage's retries reached. */
static inline int support_phase(int retries) {
    static const int threshold[5] = {0, 1, 3, 5, 7};
    for (int phase = 4; phase > 0; phase--)
        if (retries >= threshold[phase]) return phase;
    return 0;
}

static inline int support_here(const SupportPlace *p, float checkpoint_y, int phase, int restart) {
    return p->retry ? restart && phase >= 3 && checkpoint_y >= p->from_y && checkpoint_y < p->until_y
                    : (phase > 0 || p->boss) && checkpoint_y < p->gone_y;
}

static inline void support_reset_robot(SupportNpcs *npcs, int i, int here) {
    npcs->state[i] = !here ? SUPPORT_GONE : npcs->place[i].retry ? SUPPORT_HOP : SUPPORT_WAIT;
    npcs->time[i] = npcs->lift[i] = 0.0f;
    npcs->rise[i] = SUPPORT_HOP_SPEED;
    npcs->hops[i] = SUPPORT_HOPS;
}

/* The stage starts (restart 0: RetryCount 0) or Beck restarts at a checkpoint (SaveRestartFlag(true): RetryCount + 1,
   up to RetryCountMax); checkpoint_y: his restart Y. PostBeginPlay: a Place robot needs a phase above 0 (or bBoss)
   and a restart short of its ExtraCost; a Retry robot a restart at its own RestartID and phase 3 or more. */
static inline void support_npcs_respawn(SupportNpcs *npcs, float checkpoint_y, int restart) {
    if (!restart) npcs->retries = 0;
    else if (npcs->retries < SUPPORT_RETRY_MAX) npcs->retries++;
    npcs->phase = support_phase(npcs->retries);
    for (int i = 0; i < npcs->count; i++)
        support_reset_robot(npcs, i, support_here(&npcs->place[i], checkpoint_y, npcs->phase, restart));
    npcs->dropped = npcs->exited = 0;
}

/* Retry assistance counts attempts, not stage progress. Keep the checkpoint's
   existing robots and drops; only bring in robots made eligible by more retries. */
static inline void support_npcs_checkpoint_retry(SupportNpcs *npcs, float checkpoint_y, int retries) {
    const int saved_phase = npcs->phase;
    npcs->retries = retries < SUPPORT_RETRY_MAX ? retries + 1 : SUPPORT_RETRY_MAX;
    npcs->phase = support_phase(npcs->retries);
    for (int i = 0; i < npcs->count; i++) {
        const SupportPlace *p = &npcs->place[i];
        if (!support_here(p, checkpoint_y, saved_phase, 1) && support_here(p, checkpoint_y, npcs->phase, 1))
            support_reset_robot(npcs, i, 1);
    }
    npcs->dropped = npcs->exited = 0;
}

/* EX challenges: MN9Spt01Pawn_Place.PostBeginPlay destroys the robot in GameMode 1 (no Patch support). */
static inline void support_npcs_remove(SupportNpcs *npcs) {
    for (int i = 0; i < npcs->count; i++) npcs->state[i] = SUPPORT_GONE;
}

static inline AnimLayer support_npc_pose(const SupportNpcs *npcs, const Character *character, int index) {
    static const char *const names[SUPPORT_GONE + 1] = {
        "Spt01_Reverse_Stay", "Spt01_Reverse_ItemVomit", "Spt01_Reverse_Exit1", "Spt01_JumpUp", "Spt01_JumpLanding",
        "Spt01_Stay", "Spt01_ItemVomit", "Spt01_ItemVomit", "Spt01_ItemVomitReturn", "Spt01_Reverse_Exit2",
        "Spt01_FlightMove", "Spt01_Stay"};
    const int state = npcs->state[index];
    const char *name = state == SUPPORT_HOP && npcs->rise[index] < 0.0f ? "Spt01_JumpDown" : names[state];
    const int clip = character_clip(character, name);
    float time = npcs->time[index];
    if (state == SUPPORT_HOLD) time = character_clip_length(character, clip);  /* Open stays on its last frame */
    const int loop = state == SUPPORT_WAIT || state == SUPPORT_TAKEOFF || state == SUPPORT_STAND;
    return (AnimLayer){clip, time, loop};
}

static inline void support_next(SupportNpcs *npcs, int index, int state) {
    npcs->state[index] = state;
    npcs->time[index] = 0.0f;
}

static inline void support_npcs_update(SupportNpcs *npcs, const Character *character, const float player[3], float dt) {
    npcs->dropped = npcs->exited = 0;
    if (dt <= 0.0f) return;
    for (int index = 0; index < npcs->count; index++) {
        const int state = npcs->state[index];
        if (state == SUPPORT_GONE) continue;
        const SupportPlace *place = &npcs->place[index];
        npcs->time[index] += dt;
        const float t = npcs->time[index];
        const float length = character_clip_length(character, support_npc_pose(npcs, character, index).clip);
        switch (state) {
        case SUPPORT_WAIT: {
            const float dx = player[0] - place->pos[0];
            const float dy = player[1] - place->pos[1];
            const float dz = player[2] - place->pos[2];
            if (dx*dx + dy*dy + dz*dz < place->search * place->search) support_next(npcs, index, SUPPORT_DROP);
            break;
        }
        case SUPPORT_DROP:
            if (t >= length + 0.25f) {
                npcs->dropped |= 1u << index;
                support_next(npcs, index, SUPPORT_FLIP);
            }
            break;
        case SUPPORT_FLIP:
        case SUPPORT_CLOSE:
            if (t >= length) support_next(npcs, index, SUPPORT_TAKEOFF);
            break;
        case SUPPORT_HOP:  /* StartJump, then falling back onto its spot (Landed) */
            npcs->rise[index] -= SUPPORT_GRAVITY * dt;
            npcs->lift[index] += npcs->rise[index] * dt;
            if (npcs->lift[index] <= 0.0f && npcs->rise[index] < 0.0f) {
                npcs->lift[index] = 0.0f;
                support_next(npcs, index, SUPPORT_LAND);
            }
            break;
        case SUPPORT_LAND:  /* Sleep .1, then the next hop or StateDrop */
            if (t >= 0.1f) {
                if (--npcs->hops[index] > 0) {
                    npcs->rise[index] = SUPPORT_HOP_SPEED;
                    support_next(npcs, index, SUPPORT_HOP);
                } else support_next(npcs, index, SUPPORT_STAND);
            }
            break;
        case SUPPORT_STAND:
            if (t >= 0.3f) support_next(npcs, index, SUPPORT_OPEN);
            break;
        case SUPPORT_OPEN:
            if (t >= length) {
                npcs->dropped |= 1u << index;
                support_next(npcs, index, SUPPORT_HOLD);
            }
            break;
        case SUPPORT_HOLD:
            if (t >= 0.2f) support_next(npcs, index, SUPPORT_CLOSE);
            break;
        case SUPPORT_TAKEOFF:
            if (t >= 0.5f) {
                npcs->exited |= 1u << index;
                support_next(npcs, index, SUPPORT_FLIGHT);
            }
            break;
        case SUPPORT_FLIGHT:
            if (t >= length) support_next(npcs, index, SUPPORT_GONE);
            break;
        default:
            break;
        }
    }
}

/* Drop(): the table and item count for the robot's kind and the phase (Place: Phase1Boss for phase 0, then
   PhaseN Normal / Boss with 1, 1, 2, 3 items; Retry: Phase4 / Phase5 with 2 / 3). count receives the items. */
static inline int support_table(const SupportNpcs *npcs, int index, int *count) {
    const SupportPlace *p = &npcs->place[index];
    const int phase = npcs->phase;
    static const int items[5] = {1, 1, 1, 2, 3};
    *count = items[phase];
    if (p->retry) return phase >= 3 ? 9 + phase - 3 : -1;
    if (phase == 0) return p->boss ? 0 : -1;
    return 1 + (phase - 1) * 2 + p->boss;
}

/* DropItem: LotteryItem picks an entry (Rand(sum of DropRate)), which then leaves the table. Item_1UpFromSpt01 is not
   ported (no lives): its entries stay out of the lottery. Fills slots[], returns how many. */
static inline int support_lottery(const SupportNpcs *npcs, int index, const unsigned *rolls, int *slots) {
    int count = 0;
    const int table = support_table(npcs, index, &count);
    if (table < 0) return 0;
    SupportDrop pool[SUPPORT_TABLE_MAX];
    int size = 0;
    for (int e = 0; e < npcs->table_count[table]; e++)
        if (npcs->kind[npcs->table[table][e].slot].body) pool[size++] = npcs->table[table][e];
    int picked = 0;
    for (int n = 0; n < count && size > 0; n++) {
        int total = 0;
        for (int e = 0; e < size; e++) total += (int)pool[e].rate;
        int pick = 0;
        if (total > 0) {
            int value = (int)(rolls[n] % (unsigned)total);
            while (pick < size - 1 && (value -= (int)pool[pick].rate) >= 0) pick++;
        }
        slots[picked++] = pool[pick].slot;
        pool[pick] = pool[--size];
    }
    return picked;
}

/* DropItem / SpawnItem: item n of count leaves 50 ahead of the robot and 50 up, delayed .1 s each, thrown with
   Vz 1000 so it reaches Beck's plane after FallSpeed / gravity; sideways along the robot's yaw, fanned 70 apart.
   rolls: one random number per item (3). Returns how many items were spawned. */
static inline int support_drop(const SupportNpcs *npcs, int index, Items *items, float plane_x, const unsigned *rolls) {
    const SupportPlace *place = &npcs->place[index];
    int slots[3];
    const int count = support_lottery(npcs, index, rolls, slots);
    const float c = cosf(place->yaw), s = sinf(place->yaw), fall_time = 1000.0f / 1800.0f;
    const float x = place->pos[0] + 50.0f * c, dx = plane_x - x;
    int spawned = 0;
    for (int n = 0; n < count; n++) {
        const float offset = -(float)(count - 1) * 35.0f + (float)n * 70.0f;
        const float vy = (fabsf(c) > 1e-4f ? s / c * dx : 0.0f) + offset;
        spawned += items_drop(items, &npcs->kind[slots[n]], place->pos[1] + 50.0f * s, place->pos[2] + 50.0f,
                              vy / fall_time, 1000.0f, (float)n * 0.1f) >= 0;
    }
    return spawned;
}

/* SkeletalMesh RotOrigin yaw -16384 and Origin Z -32. */
static inline void support_npc_model(const SupportNpcs *npcs, int index, float model[12]) {
    const SupportPlace *place = &npcs->place[index];
    const float a = place->yaw - 1.5707963f, c = cosf(a), s = sinf(a);
    const float transform[12] = {c, s, 0, -s, c, 0, 0, 0, 1, place->pos[0], place->pos[1],
                                 place->pos[2] - 32.0f + npcs->lift[index]};
    memcpy(model, transform, sizeof(transform));
}

#endif