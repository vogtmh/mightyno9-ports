#ifndef MN9_OIL_PLATFORM_H
#define MN9_OIL_PLATFORM_H

/* The Oil Platform (stage 1, Map11_OIL): scripted gimmicks from stages/oil/oil.bin (asset-importer export/oil.rs).
 *
 * Moving footholds (MN9Gm01Pawn): Gm01MoveEvent at level load plays each foothold's SeqAct_Interp; its Completed /
 * Reversed outputs fire after ActivateDelay (hold) and reverse / replay it, so the foothold ping-pongs along its
 * IMF_RelativeToInitial track (MN9Gm01Pawn_32's Matinee loops instead). Beck standing on one is carried
 * (highway_carry: same rules as the Highway's decks).
 *
 * Falling blocks (MN9Gm15Actor): StateStay until Beck lands on one (Attach), StateSign shakes it (Velocity.Z
 * -VibrationValue 100, reversed every IntervalTime .05 s) for FallHeraldTime .35 s with SeTable[0], StateFall drops
 * it (PHYS_Falling) until CheckHitGround / Landed destroys it: Gm15_Floor_break at Location + (0,0,100) and
 * SeTable[1] (none when it fell into a kill / fall-out volume). Falling onto Beck hurts (EncroachDamagePlayer 1).
 * They come back when Beck restarts at a checkpoint.
 *
 * Oil puddles (MN9Gm14Pawn, oil.bin v2; drawn as level meshes, bSlipFloor): an HE_Fire shell touching one (a Zk11
 * fireball's CheckHitOil trace, a Zk12 fire pillar) starts StartIgnition after .2 s: MN9Shell_Gm14Fire burns on it
 * for good (gm14_oil, MN9_Gm14_Oil_Burning_LP_Cue), its CheckHitOil lights every puddle within 260 the same way,
 * and its HitBox (128, 128, 128) at Location + (0, 0, 128) burns Beck (HE_Fire, Damage 3). */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "crate.h"
#include "file_io.h"
#include "highway.h"
#include "particles.h"
#include "enemy.h"
#include "level.h"
#include "oil_aviator.h"
#include "oil_collapse_anim.h"
#include "player.h"

#define OIL_FOOTHOLDS 16
#define OIL_KEYS 16
#define OIL_BLOCKS 48
#define OIL_FX 8
#define OIL_PUDDLES 96
#define GM14_IGNITION 0.2f   /* SetTimer(0.2, 'StartIgnition') */
#define GM14_RADIUS 130.0f   /* CollisionCylinder */
#define GM14_SPREAD 260.0f   /* CheckHitOil */
#define GM14_DAMAGE 3
#define GM14_FX_RANGE 1600.0f
#define GM15_VIBRATION 100.0f
#define GM15_INTERVAL 0.05f
#define GM15_HERALD 0.35f
#define GM15_GRAVITY 1800.0f
#define OIL_VERNIER_RANGE 1600.0f
#define OIL_VERNIERS 6
#define OIL_FLYING 4
#define OIL_IMPACT_VOLUMES 16
/* MN9Gm01Pawn ScalarStateValueList: the direction panel's frames. */
enum { OIL_PANEL_UP, OIL_PANEL_DOWN, OIL_PANEL_LEFT, OIL_PANEL_RIGHT, OIL_PANEL_CHECK, OIL_PANEL_CLOCKWISE,
       OIL_PANEL_FRAMES };

enum { GM15_STAY, GM15_SIGN, GM15_FALL, GM15_GONE };
enum { OIL_SE_GM15_SHAKE = 1, OIL_SE_GM15_BREAK = 2 };

typedef struct {
    float time, value[3], arrive[3], leave[3];
    uint32_t mode; /* 0 constant, 1 linear, 2 curve */
} OilKey;

typedef struct {
    int mover, looping;
    float length, hold;
    unsigned key_count;
    OilKey keys[OIL_KEYS];
    float time, wait;
    int reverse;
    int paused, initial_paused;
    int panel_batch, panel_base, panel_initial;  /* direction panel batch, its first frame texture, -1 */
    int fx, flying;                             /* FlyingEffect (gm01_vernier): MN9Gm01Pawn only */
    float at[3];                                /* actor location, moved (oil_platform_place) */
} OilFoothold;

typedef struct {
    int mover, state;
    float time, vz, bottom, tower_wait; /* bottom: lowest collision z, unmoved */
    int fx;                 /* VernierEffect (Gm15_vernier) until StateFall's StopVernierEffect */
    float at[3];
} OilBlock;

enum { GM14_OIL, GM14_IGNITING, GM14_BURNING };

/* SubSeq_ForcedBattle: touching MN9HostPlayerTrigger_9 takes control (bActiveChangeState 0) and walks Beck to Note_5
   while Pyro (SkeletalMeshActorMAT_2, SubSeq_Bs01_Demo) stands in the background through MS0004..MS0007; his
   Matinee's FireEff blasts and he is gone. Beck walks to Note_8, DynamicBlockingVolume_1 / _0 close the room at
   Note_3 / Note_4 and SubSeq_GenerateEnemy runs: Zk11GimmickSet (three ZK11_GimmickType raining fire from the
   background, x 1361) and, 2 s after the last, GenerateEnemySet_1 (Zk01_Right_DontMove; 1.5 s later a Zk06 carrying
   a container that releases Zk12_ForceBattle), _2 (Zk12_ForceBattle, two Zk10_LRType_Flame5), _4 (two
   ZK11_EnemyType), _3 (two Zk10_Normal_Flame5); each set waits for its survivors. ForcedBattleEnd stops the
   mortars (bActiveAttack 0), SubSeq_AfterSet destroys the walls; under 30 s plays QUICK CLEAR. */
#define OIL_BATTLE_TYPES (1ull << ENEMY_ZK01 | 1ull << ENEMY_ZK06 | 1ull << ENEMY_BOX)
#define OIL_BATTLE_SLOTS 8
#define OIL_BATTLE_TIME_CLEAR 30.0f
enum { OB_ARMED, OB_DEMO, OB_BLAST, OB_WALK, OB_BATTLE, OB_CLEARED };

typedef struct {
    int set, type, variant, facing;
    float delay, x, y, z, p0, p1;  /* delay: after the previous spawn of the set */
} OilBattleSpawn;

static const float oil_battle_trigger[4] = {35211.2f, 1607.8f, 35553.7f, 3282.8f};  /* MN9HostPlayerTrigger_9 */
static const float oil_battle_walls[2] = {35660.7f, 37522.4f};                    /* Note_3, Note_4 */
#define OIL_BATTLE_NOTE5 35632.0f
#define OIL_BATTLE_NOTE8 36270.9f
static const float oil_battle_pyro[3] = {832.0f, 36448.0f, 1956.0f};  /* SkeletalMeshActorMAT_2 */
#define OIL_ZK10_LR (3 | 1 << 4 | 5 << 6 | ZK10_FIXED)
#define OIL_ZK10_NORMAL (15 | 5 << 6)
#define OIL_ZK11_MORTAR (ZK11_GIMMICK | 2 << 1 | 20 << 4)  /* RainFireShotNum 2, StayTime 2 */
static const OilBattleSpawn oil_battle_spawns[] = {
    {0, ENEMY_ZK11, OIL_ZK11_MORTAR, -1, 0.0f, 1361.1f, 35622.4f, 2023.0f, 1800.0f, 1500.0f},   /* Note_33 */
    {0, ENEMY_ZK11, OIL_ZK11_MORTAR, -1, 0.0f, 1361.1f, 36597.8f, 2023.0f, 1800.0f, 1500.0f},   /* Note_34 */
    {0, ENEMY_ZK11, OIL_ZK11_MORTAR, -1, 0.0f, 1361.1f, 37388.3f, 2023.0f, 1800.0f, 1500.0f},   /* Note_31 */
    {1, ENEMY_ZK01, 0, 1, 2.0f, 0.0f, 36075.4f, 1792.7f, 0.0f, 0.0f},             /* Note_35 */
    {1, ENEMY_ZK06, 0, -1, 1.5f, 0.0f, 37042.3f, 1973.8f, 0.0f, 0.0f},            /* Zk06TargetPoint Note_21 */
    {2, ENEMY_ZK12, 3, -1, 0.0f, 0.0f, 37153.3f, 1712.8f, 0.0f, 0.0f},            /* Note_22 */
    {2, ENEMY_ZK10, OIL_ZK10_LR, 1, 0.0f, 0.0f, 36929.2f, 1974.7f, 1300.0f, 0.0f},  /* Note_20 */
    {2, ENEMY_ZK10, OIL_ZK10_LR, 1, 0.0f, 0.0f, 36194.7f, 1976.2f, 1300.0f, 0.0f},  /* Note_23 */
    {3, ENEMY_ZK11, 0, -1, 0.0f, 0.0f, 35915.1f, 1792.7f, 1000.0f, 1000.0f},      /* Note_2 */
    {3, ENEMY_ZK11, 0, -1, 0.0f, 0.0f, 37269.6f, 1792.7f, 1000.0f, 1000.0f},      /* Note_7 */
    {4, ENEMY_ZK10, OIL_ZK10_NORMAL, 1, 0.0f, 0.0f, 36949.5f, 1975.0f, 1300.0f, 0.0f},  /* Note_19 */
    {4, ENEMY_ZK10, OIL_ZK10_NORMAL, 1, 0.0f, 0.0f, 36168.6f, 1977.8f, 1300.0f, 0.0f},  /* Note_30 */
};
#define OIL_BATTLE_SPAWNS ((int)(sizeof(oil_battle_spawns) / sizeof(oil_battle_spawns[0])))

typedef struct {
    int state, next, set, slots[OIL_BATTLE_SLOTS], count, mortars[3], box, walls_dirty;
    float t, wait, elapsed;
    int quick_clear, blast, cameo;  /* blast: this frame Pyro's FireEff; cameo: Pyro stands in the background */
} OilBattle;

/* SubSeq_Gm16_plural_0..2: touching MN9HostPlayerTrigger_10..20 blows a background tank up (ActorFactoryEmitter
   gm16_explosion_tank at its FirePoint, MN9_Gm48_Tank_Explosion_Cue; 0.1 s later the broken twin is unhidden and
   the tank destroyed) and 0.1 s later sets bTrimber on its MN9Gm16Pawn chimney: StateTimberSign (SeTable[0], the
   cleavage effect, Velocity Y 200 / X -200 reversed every IntervalTime .05 for SignTime .25), StateTimber (Pitch to
   CollapseAngle 105 over TimberTime 1, FEasingSinusoidalIn: it topples across the plane towards the camera),
   StateFall (PHYS_Projectile, no gravity) until touching MN9Gm16Volume: StartFalling (gm16_debris on the plane,
   SeTable[1]), StateBreak (PHYS_Falling, Pitch +60 deg/s, gone after 5 s). StateTimberSign swaps Gm16_Model01
   for Gm16_Model02 at Translation.Z 400 and spawns the stationary Gm16_Model03 base. Touching a Gm15 floor
   starts its StartFall and the chimney's EndFallStandby timers, both .2 s. */
#define OIL_COLLAPSES 11
#define OIL_FINAL_COLLAPSE 7
enum { GM16_STAND, GM16_SIGN, GM16_TIMBER, GM16_FALL, GM16_BREAK, GM16_GONE, GM16_AVIATOR, GM16_AVIATOR_REST };

typedef struct {
    float y, z, radius, half;  /* the trigger cylinder */
    const char *chimney, *before, *after;
    float fire[3];
} OilCollapseDef;

static const OilCollapseDef oil_collapse_defs[OIL_COLLAPSES] = {
    {52260.0f, 2469.0f, 118.125f, 837.5f, "MN9Gm16Pawn_13", "InterpActor_46", "InterpActor_47", {1570.6f, 52398.6f, 2478.4f}},
    {54163.0f, 2469.0f, 118.125f, 837.5f, "MN9Gm16Pawn_23", "InterpActor_4", "InterpActor_5", {1550.3f, 54303.9f, 2480.9f}},
    {58493.0f, 2539.0f, 118.125f, 953.125f, "MN9Gm16Pawn_4", "InterpActor_2", "InterpActor_3", {1815.4f, 58405.0f, 2109.1f}},
    {59458.0f, 2600.0f, 118.125f, 953.125f, "MN9Gm16Pawn_5", "InterpActor_48", "InterpActor_49", {1815.4f, 59632.0f, 2109.1f}},
    {60636.0f, 2600.0f, 118.125f, 953.125f, "MN9Gm16Pawn_6", "InterpActor_52", "InterpActor_53", {1815.4f, 60896.0f, 2109.1f}},
    {61806.0f, 2600.0f, 118.125f, 953.125f, "MN9Gm16Pawn_1", "InterpActor_0", "InterpActor_1", {1815.4f, 62080.0f, 2109.1f}},
    {62980.0f, 2600.0f, 118.125f, 953.125f, "MN9Gm16Pawn_3", "InterpActor_16", "InterpActor_17", {1815.4f, 63327.6f, 2109.1f}},
    {69412.0f, 2115.0f, 118.125f, 1562.5f, "MN9Gm16Pawn_24", "InterpActor_18", "InterpActor_19", {1815.4f, 69326.4f, 2109.1f}},
    {70724.0f, 2320.0f, 118.125f, 1562.5f, "MN9Gm16Pawn_25", "InterpActor_20", "InterpActor_22", {1815.4f, 70986.8f, 2109.1f}},
    {71999.0f, 2320.0f, 118.125f, 1562.5f, "MN9Gm16Pawn_26", "InterpActor_26", "InterpActor_27", {1815.4f, 72674.2f, 2109.1f}},
    {73354.0f, 2320.0f, 118.125f, 1562.5f, "MN9Gm16Pawn_7", "InterpActor_29", "InterpActor_30", {1815.4f, 74445.0f, 2109.1f}},
};

typedef struct {
    int chimney, timber, base, before, after;  /* level movers, -1 */
    int touched, state, tank_started;
    float t, tank_t, pitch, vz, wait, hit[3], shake;
} OilCollapse;

typedef struct {
    float center[3], half[3];
} OilImpactVolume;

typedef struct {
    float y, z, timer;
    int state, fx;
} OilPuddle;

typedef struct {
    int loaded;
    unsigned puddle_count;
    OilPuddle puddles[OIL_PUDDLES];
    float view_y;
    int fx_oil, cue_burning, burning_sound;
    unsigned foothold_count;
    OilFoothold footholds[OIL_FOOTHOLDS];
    unsigned block_count;
    OilBlock blocks[OIL_BLOCKS];
    unsigned sounds;
    int fx_count;
    float fx[OIL_FX][3];
    int cue[2], cues_ready, fx_break, fx_vernier, fx_flying;
    OilBattle battle;
    int fx_blast, cue_blast;
    OilCollapse collapses[OIL_COLLAPSES];
    int final_triggers_disabled;
    OilAviator aviator;
    unsigned impact_count;
    OilImpactVolume impacts[OIL_IMPACT_VOLUMES];
    unsigned collapse_sounds;  /* bit 0 fall, 1 break, 2 tank */
    unsigned collapse_impacts;  /* serial; independent of the audio/FX output pass */
    int collapse_fx_count, collapse_fx_kind[OIL_FX], fx_collapse[4], cue_collapse[3];
    float collapse_fx[OIL_FX][3];
} OilPlatform;

static inline int oil_platform_parse(OilPlatform *o, const Level *level, const uint8_t *data, size_t size) {
    uint32_t version = 0, count = 0;
    memset(o, 0, sizeof(*o));
    if (!data || size < 12 || memcmp(data, "MN9o", 4)) return 0;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version < 1 || count > OIL_FOOTHOLDS) return 0;
    size_t at = 12;
    for (unsigned i = 0; i < count; i++) {
        OilFoothold *f = &o->footholds[i];
        if (size - at < 48) return 0;
        char name[33] = {0};
        memcpy(name, data + at, 32);
        uint32_t looping = 0, keys = 0;
        memcpy(&looping, data + at + 32, 4);
        memcpy(&f->length, data + at + 36, 4);
        memcpy(&f->hold, data + at + 40, 4);
        memcpy(&keys, data + at + 44, 4);
        at += 48;
        if (!keys || keys > OIL_KEYS || size - at < (size_t)keys * 44 || !(f->length > 0 && f->length < 600) ||
            !(f->hold >= 0 && f->hold < 60)) return 0;
        f->looping = looping != 0;
        f->key_count = keys;
        f->mover = level_mover_find(level, name);
        f->panel_batch = f->panel_base = -1;
        f->fx = -1;
        f->flying = !strncmp(name, "MN9Gm01Pawn", 11);
        if (f->mover >= 0) {  /* M_Gm01_Model00_01: six frames (tools: level.rs gm01_panel_frames) */
            const LevelMover *mv = &level->movers[f->mover];
            for (uint32_t k = 0; k < mv->batch_count && f->panel_batch < 0; k++) {
                const int d = level->batches[mv->batches[k]].diffuse;
                for (int back = 0; back < OIL_PANEL_FRAMES && d - back >= 0; back++)
                    if ((level->textures[d - back].flags & LEVEL_TEXTURE_FRAMES) &&
                        d - back + OIL_PANEL_FRAMES <= (int)level->texture_count) {
                        f->panel_batch = (int)mv->batches[k];
                        f->panel_base = d - back;
                        f->panel_initial = back;
                        break;
                    }
            }
        }
        for (unsigned k = 0; k < keys; k++, at += 44) {
            memcpy(&f->keys[k], data + at, 44);
            if (f->keys[k].mode > 2 || (k && f->keys[k].time < f->keys[k - 1].time)) return 0;
        }
        if (version >= 3) {
            uint32_t paused = 0;
            if (size - at < 4) return 0;
            memcpy(&paused, data + at, 4);
            at += 4;
            if (paused > 1) return 0;
            f->paused = f->initial_paused = (int)paused;
        }
    }
    o->foothold_count = count;
    uint32_t puddles = 0;
    if (version >= 2) {
        if (size - at < 4) return 0;
        memcpy(&puddles, data + at, 4);
        at += 4;
        if (puddles > OIL_PUDDLES || size - at < (size_t)puddles * 8) return 0;
        for (unsigned i = 0; i < puddles; i++, at += 8) {
            memcpy(&o->puddles[i].y, data + at, 4);
            memcpy(&o->puddles[i].z, data + at + 4, 4);
            o->puddles[i].fx = -1;
        }
    }
    o->puddle_count = puddles;
    if (version >= 4) {
        if (size - at < 4) return 0;
        memcpy(&o->impact_count, data + at, 4);
        at += 4;
        if (!o->impact_count || o->impact_count > OIL_IMPACT_VOLUMES ||
            size - at < (size_t)o->impact_count * 24) return 0;
        for (unsigned i = 0; i < o->impact_count; i++, at += 24) {
            memcpy(o->impacts[i].center, data + at, 12);
            memcpy(o->impacts[i].half, data + at + 12, 12);
            for (int a = 0; a < 3; a++)
                if (!isfinite(o->impacts[i].center[a]) || !isfinite(o->impacts[i].half[a]) ||
                    o->impacts[i].half[a] <= 0.0f) return 0;
        }
    }
    for (int k = 0; k < OIL_COLLAPSES; k++) {
        OilCollapse *c = &o->collapses[k];
        char part[32];
        c->chimney = level_mover_find(level, oil_collapse_defs[k].chimney);
        snprintf(part, sizeof(part), "%s_Timber", oil_collapse_defs[k].chimney);
        c->timber = level_mover_find(level, part);
        snprintf(part, sizeof(part), "%s_Base", oil_collapse_defs[k].chimney);
        c->base = level_mover_find(level, part);
        c->before = level_mover_find(level, oil_collapse_defs[k].before);
        c->after = level_mover_find(level, oil_collapse_defs[k].after);
        if (c->chimney >= 0 && (c->timber < 0 || c->base < 0 || !o->impact_count)) return 0;
    }
    for (uint32_t m = 0; m < level->mover_count && o->block_count < OIL_BLOCKS; m++) {
        if (strncmp(level->movers[m].name, "MN9Gm15Actor_", 13) || !level->movers[m].segment_count) continue;
        OilBlock *b = &o->blocks[o->block_count++];
        b->mover = (int)m;
        b->fx = -1;
        memcpy(b->at, level->movers[m].location, sizeof(b->at));
        b->bottom = 1e30f;
        for (uint32_t k = 0; k < level->movers[m].segment_count; k++)
            b->bottom = fminf(b->bottom, fminf(level->movers[m].segments[k][1], level->movers[m].segments[k][3]));
    }
    o->loaded = 1;
    return 1;
}

static inline int oil_platform_load(OilPlatform *o, const Level *level, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    const int ok = data && oil_platform_parse(o, level, data, size);
    free(data);
    return ok;
}

static inline float oil_key_curve(const OilFoothold *f, float time, int axis) {
    unsigned next = 1;
    while (next < f->key_count && f->keys[next].time <= time) next++;
    const OilKey *a = &f->keys[next - 1];
    if (next >= f->key_count || a->mode == 0 || time <= a->time) return a->value[axis];
    const OilKey *b = &f->keys[next];
    const float span = b->time - a->time;
    if (span <= 0) return b->value[axis];
    const float u = (time - a->time) / span;
    if (a->mode == 1) return a->value[axis] + (b->value[axis] - a->value[axis]) * u;
    const float u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * a->value[axis] + (u3 - 2 * u2 + u) * span * a->leave[axis] +
           (-2 * u3 + 3 * u2) * b->value[axis] + (u3 - u2) * span * b->arrive[axis];
}

/* The panel frame Kismet requests (RequestaScalarState): each leg's ModifyProperty sets the arrow of its travel
   (Oil: the looping MN9Gm01Pawn_32 gets the check); a paused foothold keeps its material instance's. */
static inline int oil_foothold_panel(const OilFoothold *f) {
    if (f->paused) return f->panel_initial;
    if (f->looping) return OIL_PANEL_CHECK;
    const OilKey *last = &f->keys[f->key_count - 1];
    const float s = f->reverse ? -1.0f : 1.0f, dy = last->value[1] * s, dz = last->value[2] * s;
    if (fabsf(dz) >= fabsf(dy)) return dz >= 0 ? OIL_PANEL_UP : OIL_PANEL_DOWN;
    return dy < 0 ? OIL_PANEL_LEFT : OIL_PANEL_RIGHT;
}

static inline void oil_platform_place(OilPlatform *o, Level *level) {
    for (unsigned i = 0; i < o->foothold_count; i++) {
        OilFoothold *f = &o->footholds[i];
        if (f->mover < 0 || (uint32_t)f->mover >= level->mover_count) continue;
        for (int axis = 0; axis < 3; axis++) {
            level->mover_state[f->mover].offset[axis] = oil_key_curve(f, f->time, axis);
            f->at[axis] = level->movers[f->mover].location[axis] + level->mover_state[f->mover].offset[axis];
        }
        if (f->panel_batch >= 0) level->batches[f->panel_batch].diffuse = f->panel_base + oil_foothold_panel(f);
    }
    level_movers_update(level);
}

static inline void oil_block_reset(OilBlock *b, Level *level) {
    b->state = GM15_STAY;
    b->time = b->vz = b->tower_wait = 0;
    if ((uint32_t)b->mover < level->mover_count) {
        memset(&level->mover_state[b->mover], 0, sizeof(LevelMoverState));
        memcpy(b->at, level->movers[b->mover].location, sizeof(b->at));
    }
}

static inline void oil_collapse_reset(OilCollapse *c, Level *level) {
    /* StageFlagInit: the broken tanks hidden, everything standing. */
    const int movers[5] = {c->chimney, c->before, c->after, c->timber, c->base};
    for (int m = 0; m < 5; m++)
        if (movers[m] >= 0 && (uint32_t)movers[m] < level->mover_count) {
            memset(&level->mover_state[movers[m]], 0, sizeof(LevelMoverState));
            level->mover_state[movers[m]].hidden = m >= 2;
        }
    c->touched = c->tank_started = 0;
    c->state = GM16_STAND;
    c->t = c->tank_t = c->pitch = c->vz = c->wait = c->shake = 0.0f;
}

/* Stage start: every Matinee starts over (Gm01MoveEvent fires at level load) and the blocks are back. */
static inline void oil_platform_reset(OilPlatform *o, Level *level) {
    if (!o->loaded) return;
    for (unsigned i = 0; i < o->foothold_count; i++) {
        o->footholds[i].time = o->footholds[i].wait = 0;
        o->footholds[i].reverse = 0;
        o->footholds[i].paused = o->footholds[i].initial_paused;
    }
    for (unsigned i = 0; i < o->block_count; i++) oil_block_reset(&o->blocks[i], level);
    for (unsigned i = 0; i < o->puddle_count; i++) {
        o->puddles[i].state = GM14_OIL;
        o->puddles[i].timer = 0;
    }
    for (int k = 0; k < OIL_COLLAPSES; k++) oil_collapse_reset(&o->collapses[k], level);
    o->final_triggers_disabled = 0;
    o->collapse_sounds = 0;
    o->collapse_fx_count = 0;
    if (o->battle.state != OB_CLEARED) {  /* a restart before the room is cleared arms it again */
        o->battle.state = OB_ARMED;
        o->battle.cameo = 0;
        o->battle.walls_dirty = 1;
    }
    o->sounds = 0;
    o->fx_count = 0;
    if (o->loaded) oil_platform_place(o, level);
}

static inline int oil_final_bridge(const LevelMover *m) {
    return m->y_min >= 67584.0f && m->y_max <= 74240.0f;
}

static inline void oil_final_bridge_restart(OilPlatform *o, Level *level, const Player *p) {
    if (!o->loaded) return;
    /* SubSeq_Gm16_plural_2 disables its four triggers at UsedRestartID >= 6.
       Saves/restarts can lack the volume index; the left edge of checkpoint 6 is Y=76354.48. */
    o->final_triggers_disabled = p->checkpoint[0] + 34.0f >= 76354.48f;
    for (int k = OIL_FINAL_COLLAPSE; k < OIL_COLLAPSES; k++) oil_collapse_reset(&o->collapses[k], level);
    for (unsigned i = 0; i < o->block_count; i++) {
        OilBlock *b = &o->blocks[i];
        if (oil_final_bridge(&level->movers[b->mover])) oil_block_reset(b, level);
    }
    o->view_y = p->y;
    o->sounds = o->collapse_sounds = 0;
    o->fx_count = o->collapse_fx_count = 0;
    level_movers_update(level);
}

static inline int oil_platform_owns(const OilPlatform *o, int mover) {
    for (unsigned i = 0; i < o->foothold_count; i++)
        if (o->footholds[i].mover == mover) return 1;
    return 0;
}

/* Before player_update: move the footholds and carry Beck along with the one he stands on or hangs from (the Mine's
   Gm01_10 slides under ceiling spikes: Beck crosses hanging from its edge). */
static inline void oil_platform_update(OilPlatform *o, Level *level, Player *player, float dt) {
    if (!o->loaded || dt <= 0) return;
    o->view_y = player->y;
    int support = highway_support_mover(player, level);
    if (support >= 0 && !oil_platform_owns(o, support)) support = -1;
    int hang = -1;
    if (player->dead_time <= 0 && (player->hang == HANG_HOLD || player->hang == HANG_CLIMB || player->hang == HANG_ROLL)) {
        hang = highway_support_at(level, player->ledge_y + (float)player->facing * 6.0f, player->ledge_z, 8.0f);
        if (hang >= 0 && !oil_platform_owns(o, hang)) hang = -1;
    }
    float previous[3] = {0}, hang_previous[3] = {0};
    if (support >= 0) memcpy(previous, level->mover_state[support].offset, sizeof(previous));
    if (hang >= 0) memcpy(hang_previous, level->mover_state[hang].offset, sizeof(hang_previous));
    for (unsigned i = 0; i < o->foothold_count; i++) {
        OilFoothold *f = &o->footholds[i];
        if (f->paused) continue;
        if (f->looping) {
            f->time = fmodf(f->time + dt, f->length);
            continue;
        }
        if (f->wait > 0) {
            f->wait -= dt;
            if (f->wait > 0) continue;
            f->reverse = !f->reverse;
        }
        f->time += f->reverse ? -dt : dt;
        if (!f->reverse && f->time >= f->length) {
            f->time = f->length;
            f->wait = f->hold > 0 ? f->hold : 1e-6f;
        } else if (f->reverse && f->time <= 0) {
            f->time = 0;
            f->wait = f->hold > 0 ? f->hold : 1e-6f;
        }
    }
    oil_platform_place(o, level);
    if (support >= 0) highway_carry(player, level, support, previous);
    player->hang_moving = hang >= 0;
    if (hang >= 0) {
        const float dy = level->mover_state[hang].offset[1] - hang_previous[1];
        const float dz = level->mover_state[hang].offset[2] - hang_previous[2];
        player->y += dy;
        player->z += dz;
        player->ledge_y += dy;
        player->ledge_z += dz;
        player->hang_from[0] += dy;
        player->hang_from[1] += dz;
    }
}

static inline void oil_platform_fx(OilPlatform *o, float x, float y, float z) {
    if (o->fx_count >= OIL_FX) return;
    o->fx[o->fx_count][0] = x;
    o->fx[o->fx_count][1] = y;
    o->fx[o->fx_count][2] = z;
    o->fx_count++;
}

static inline void oil_collapse_fx(OilPlatform *o, int kind, float x, float y, float z) {
    if (o->collapse_fx_count >= OIL_FX) return;
    const int k = o->collapse_fx_count++;
    o->collapse_fx_kind[k] = kind;
    o->collapse_fx[k][0] = x;
    o->collapse_fx[k][1] = y;
    o->collapse_fx[k][2] = z;
}

/* Gm16_Model02's convex collision is a box: +/-320 in X/Y, Z 0..2128, translated up 400. */
typedef struct {
    float center[3], axis[3][3];
} OilTimberBounds;

static inline float oil_dot(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static inline OilTimberBounds oil_timber_bounds(const Level *level, int mover) {
    const LevelMoverState *s = &level->mover_state[mover];
    const float cp = cosf(s->pitch), sp = sinf(s->pitch);
    OilTimberBounds t = {.axis = {{cp, 0, sp}, {0, 1, 0}, {-sp, 0, cp}}};
    for (int a = 0; a < 3; a++)
        t.center[a] = level->movers[mover].location[a] + s->offset[a] + t.axis[2][a] * 1464.0f;
    return t;
}

static inline float oil_timber_radius(const OilTimberBounds *t, const float axis[3]) {
    return 320.0f * (fabsf(oil_dot(t->axis[0], axis)) + fabsf(oil_dot(t->axis[1], axis))) +
           1064.0f * fabsf(oil_dot(t->axis[2], axis));
}

static inline int oil_timber_hits_volume(const OilTimberBounds *t, const OilImpactVolume *v) {
    const float axes[5][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1},
                              {t->axis[0][0], 0, t->axis[0][2]}, {t->axis[2][0], 0, t->axis[2][2]}};
    float delta[3];
    for (int a = 0; a < 3; a++) delta[a] = v->center[a] - t->center[a];
    for (int a = 0; a < 5; a++) {
        const float radius = v->half[0] * fabsf(axes[a][0]) + v->half[1] * fabsf(axes[a][1]) +
                             v->half[2] * fabsf(axes[a][2]);
        if (fabsf(oil_dot(delta, axes[a])) > radius + oil_timber_radius(t, axes[a])) return 0;
    }
    return 1;
}

/* Gm15's floor/slope hulls are their exported Y/Z collision polygons extruded +/-64 in X. */
static inline int oil_timber_block_separated(const OilTimberBounds *t, const LevelMover *m,
                                             const LevelMoverState *s, const float axis[3]) {
    float lo = 1e30f, hi = -1e30f;
    for (unsigned k = 0; k < m->segment_count; k++)
        for (int end = 0; end < 4; end += 2) {
            const float p = (m->segments[k][end] + s->offset[1]) * axis[1] +
                            (m->segments[k][end + 1] + s->offset[2]) * axis[2];
            lo = fminf(lo, p);
            hi = fmaxf(hi, p);
        }
    const float x = (m->location[0] + s->offset[0]) * axis[0], rx = 64.0f * fabsf(axis[0]);
    const float center = oil_dot(t->center, axis), radius = oil_timber_radius(t, axis);
    return hi + x + rx < center - radius || lo + x - rx > center + radius;
}

static inline int oil_timber_hits_block(const OilTimberBounds *t, const Level *level, const OilBlock *b) {
    const LevelMover *m = &level->movers[b->mover];
    const LevelMoverState *s = &level->mover_state[b->mover];
    if (s->destroyed || !m->segment_count || t->center[1] + 320.0f < m->y_min + s->offset[1] ||
        t->center[1] - 320.0f > m->y_max + s->offset[1]) return 0;
    const float xaxis[3] = {1, 0, 0};
    if (oil_timber_block_separated(t, m, s, xaxis)) return 0;
    for (int a = 0; a < 3; a++)
        if (oil_timber_block_separated(t, m, s, t->axis[a])) return 0;
    for (unsigned k = 0; k <= m->segment_count; k++) {
        const float *seg = k < m->segment_count ? m->segments[k] : NULL;
        const float edge[3] = {seg ? 0 : 1, seg ? seg[2] - seg[0] : 0, seg ? seg[3] - seg[1] : 0};
        const float normal[3] = {0, edge[2], -edge[1]};
        if (oil_timber_block_separated(t, m, s, normal)) return 0;
        for (int a = 0; a < 3; a++) {
            const float *u = t->axis[a];
            const float cross[3] = {u[1] * edge[2] - u[2] * edge[1], u[2] * edge[0] - u[0] * edge[2],
                                    u[0] * edge[1] - u[1] * edge[0]};
            if (oil_timber_block_separated(t, m, s, cross)) return 0;
        }
    }
    return 1;
}

/* MN9Gm16Pawn.StartCameraShake: location only, using the CameraShake blend defaults. */
static inline void oil_collapse_camera(const OilPlatform *o, float pos[3]) {
    for (int k = 0; k < OIL_COLLAPSES; k++) {
        const float left = o->collapses[k].shake;
        if (left <= 0.0f) continue;
        const float elapsed = 1.0f - left;
        const float blend = fminf(1.0f, fminf(elapsed / 0.1f, left / 0.2f));
        const float phase = elapsed * 100.0f + k * 2.4f;
        pos[1] += 10.0f * blend * sinf(phase);
        pos[2] += 60.0f * blend * cosf(phase);
    }
}

static inline void oil_collapse_break(OilPlatform *o, OilCollapse *c, float y, float z, float plane_x) {
    c->state = GM16_BREAK;
    c->t = c->wait = c->vz = 0.0f;
    c->shake = 1.0f;
    o->collapse_impacts++;
    o->collapse_sounds |= 2;
    oil_collapse_fx(o, 1, plane_x, y, z);
}

static inline void oil_collapse_tank(OilPlatform *o, int k) {
    OilCollapse *c = &o->collapses[k];
    if (c->tank_started) return;
    c->tank_started = 1;
    c->tank_t = 0;
    o->collapse_sounds |= 4;
    const float *fire = oil_collapse_defs[k].fire;
    oil_collapse_fx(o, 2, fire[0], fire[1], fire[2]);
}

static inline void oil_collapse_start(OilPlatform *o, int k) {
    OilCollapse *c = &o->collapses[k];
    if (c->touched) return;
    c->touched = 1;
    c->t = 0;
    oil_collapse_tank(o, k);
}

#define OIL_AVIATOR_FIRST_COLLAPSE 2
#define OIL_AVIATOR_COLLAPSE_COUNT 5

static inline void oil_aviator_stage(OilPlatform *o, const Player *p, StageDialogueRun *run, float dt) {
    if (!o->aviator.enabled || p->dead_time > 0) return;
    const unsigned hits = oil_aviator_update(&o->aviator, p, run, dt);
    const float clock = o->aviator.time[3];
    static const float tanks[] = {0, 0.5f, 1.5f, 2.5f, 3.5f};
    for (int i = 0; i < OIL_AVIATOR_COLLAPSE_COUNT; i++) {
        const int k = OIL_AVIATOR_FIRST_COLLAPSE + i;
        if (clock >= tanks[i]) oil_collapse_tank(o, k);
        if (hits & (1u << i)) {
            o->collapses[k].touched = 1;
            o->collapses[k].t = 0;
        }
    }
}

static inline void oil_collapses(OilPlatform *o, Level *level, const Player *player, float dt) {
    int moved = 0;
    for (unsigned b = 0; b < o->block_count; b++) {
        OilBlock *blk = &o->blocks[b];
        if (blk->tower_wait > 0.0f && (blk->tower_wait -= dt) <= 0.00001f) {
            blk->tower_wait = 0.0f;
            if (blk->state < GM15_FALL) {
                blk->state = GM15_FALL;
                blk->vz = 0.0f;
            }
        }
    }
    for (int k = 0; k < OIL_COLLAPSES; k++) {
        const OilCollapseDef *def = &oil_collapse_defs[k];
        OilCollapse *c = &o->collapses[k];
        c->shake = fmaxf(0.0f, c->shake - dt);
        const int flyby = o->aviator.enabled && k >= OIL_AVIATOR_FIRST_COLLAPSE &&
                          k < OIL_AVIATOR_FIRST_COLLAPSE + OIL_AVIATOR_COLLAPSE_COUNT;
        const int disabled = o->final_triggers_disabled && k >= OIL_FINAL_COLLAPSE;
        if (!flyby && !disabled && !c->touched && player->dead_time <= 0.0f &&
            fabsf(player->y - def->y) < def->radius + 34.0f &&
            fabsf(player->z + 64.0f - def->z) < def->half + 64.0f) oil_collapse_start(o, k);
        if (c->tank_started && c->tank_t < 0.1f && (c->tank_t += dt) >= 0.1f) {
            if (c->after >= 0) level->mover_state[c->after].hidden = 0;
            if (c->before >= 0) level->mover_state[c->before].hidden = level->mover_state[c->before].destroyed = 1;
            moved = 1;
        }
        if (!c->touched || c->timber < 0 || c->state == GM16_AVIATOR_REST) continue;
        c->t += dt;
        const float sign_start = flyby ? 0.0f : 0.2f;
        const float sign_end = sign_start + 0.25f;
        LevelMoverState *s = &level->mover_state[c->timber];
        const LevelMover *m = &level->movers[c->timber];
        if (c->wait > 0.0f && (c->wait -= dt) <= 0.00001f)
            oil_collapse_break(o, c, c->hit[1], c->hit[2], level->plane_x);
        switch (c->state) {
        case GM16_STAND:
            if (c->t >= sign_start) {
                c->state = GM16_SIGN;
                if (!flyby) c->t = sign_start;
                level->mover_state[c->chimney].hidden = 1;
                level->mover_state[c->base].hidden = s->hidden = 0;
                o->collapse_sounds |= 1;
                oil_collapse_fx(o, 0, m->location[0], m->location[1], m->location[2]);
                moved = 1;
            }
            break;
        case GM16_SIGN: {  /* Integrate the sign velocity, retaining its final displacement as UE3 does. */
            const float phase = fmodf(fminf(c->t - sign_start, 0.25f), 0.1f);
            const float d = 200.0f * fminf(phase, 0.1f - phase);
            s->offset[0] = -d;
            s->offset[1] = d;
            if (c->t >= sign_end) {
                c->state = flyby ? GM16_AVIATOR : GM16_TIMBER;
                c->pitch = 0.0f;
                if (flyby) gm16_aviator_pose(s, c->t - sign_end);
            }
            moved = 1;
            break;
        }
        case GM16_AVIATOR: {
            const float t = c->t - sign_end;
            gm16_aviator_pose(s, t);
            if (t >= 1.0f) {
                c->state = GM16_AVIATOR_REST;
                c->shake = 1.0f;
                o->collapse_impacts++;
                o->collapse_sounds |= 2;
                oil_collapse_fx(o, 3, m->location[0] - 10 + 707.107f, m->location[1] + 10 + 707.107f, m->location[2]);
            }
            break;
        }
        case GM16_TIMBER: {
            const float u = fminf(1.0f, (c->t - 0.45f) / 1.0f);
            c->pitch = (1.0f - cosf(u * 1.5707963f)) * 105.0f;  /* FEasingSinusoidalIn */
            if (u >= 1.0f) {
                c->state = GM16_FALL;
                c->t = 0.0f;
            }
            moved = 1;
            break;
        }
        case GM16_FALL:
            if (c->t >= 5.0f) {
                c->state = GM16_GONE;
                s->hidden = 1;
                moved = 1;
            }
            break;
        case GM16_BREAK: {
            const float previous_vz = c->vz;
            c->vz = fmaxf(-3000.0f, c->vz - 1800.0f * dt);
            s->offset[2] += (previous_vz + c->vz) * 0.5f * dt;
            c->pitch += 60.0f * dt;
            if (c->t >= 5.0f) {
                c->state = GM16_GONE;
                s->hidden = s->destroyed = 1;
            }
            moved = 1;
            break;
        }
        default:
            break;
        }
        s->pitch = c->pitch * 0.017453293f;
        if (c->state != GM16_TIMBER && c->state != GM16_FALL && c->state != GM16_BREAK) continue;
        const OilTimberBounds timber = oil_timber_bounds(level, c->timber);
        if (c->state != GM16_BREAK) {
            for (unsigned v = 0; v < o->impact_count; v++)
                if (oil_timber_hits_volume(&timber, &o->impacts[v])) {
                    oil_collapse_break(o, c, timber.center[1], o->impacts[v].center[2] + o->impacts[v].half[2],
                                       level->plane_x);
                    break;
                }
        }
        for (unsigned b = 0; b < o->block_count; b++) {
            OilBlock *blk = &o->blocks[b];
            if (blk->state >= GM15_FALL || blk->tower_wait > 0.0f || !oil_timber_hits_block(&timber, level, blk))
                continue;
            blk->tower_wait = 0.2f;
            if (c->state == GM16_TIMBER && c->wait <= 0.0f) {
                c->wait = 0.2f;
                c->hit[1] = timber.center[1];
                c->hit[2] = level->movers[blk->mover].location[2] + level->mover_state[blk->mover].offset[2];
            }
        }
    }
    if (moved) level_movers_update(level);
}

/* After player_update: Beck's footing starts a block's fall; falling blocks drop, hurt and break. */
static inline void oil_platform_blocks(OilPlatform *o, Level *level, Player *player, float dt) {
    if (!o->loaded || dt <= 0) return;
    oil_collapses(o, level, player, dt);
    if (!o->block_count) return;
    const int support = highway_support_mover(player, level);
    int moved = 0;
    for (unsigned i = 0; i < o->block_count; i++) {
        OilBlock *b = &o->blocks[i];
        LevelMoverState *state = &level->mover_state[b->mover];
        const LevelMover *m = &level->movers[b->mover];
        switch (b->state) {
        case GM15_STAY:
            if (support == b->mover) {
                b->state = GM15_SIGN;
                b->time = 0;
                b->vz = -GM15_VIBRATION;
                o->sounds |= OIL_SE_GM15_SHAKE;
            }
            break;
        case GM15_SIGN: {
            const int before = (int)(b->time / GM15_INTERVAL);
            b->time += dt;
            if ((int)(b->time / GM15_INTERVAL) != before) b->vz = -b->vz;
            state->offset[2] += b->vz * dt;
            moved = 1;
            if (b->time >= GM15_HERALD) {
                b->state = GM15_FALL;
                b->vz = 0;
            }
            break;
        }
        case GM15_FALL: {
            b->vz -= GM15_GRAVITY * dt;
            const float step = b->vz * dt;
            const float bottom = b->bottom + state->offset[2];
            const float cy = (m->y_min + m->y_max) * .5f + state->offset[1];
            /* the static floor under the block (movers are not in the grid) */
            const float ground = collide_down(&player->grid, level, cy, bottom - 1.0f, bottom + step - 1.0f);
            if (ground > bottom + step - 1.0f && ground > -1e29f) {
                b->state = GM15_GONE;
                state->hidden = state->destroyed = 1;
                o->sounds |= OIL_SE_GM15_BREAK;
                oil_platform_fx(o, m->location[0], m->location[1] + state->offset[1],
                                m->location[2] + state->offset[2] + 100.0f);
            } else {
                state->offset[2] += step;
                if (bottom < -20000.0f) { b->state = GM15_GONE; state->hidden = state->destroyed = 1; }
            }
            moved = 1;
            /* EncroachingOn: a falling block that reaches Beck hurts him (EncroachDamagePlayer). */
            if (b->state == GM15_FALL && player->y + 34 > m->y_min + state->offset[1] &&
                player->y - 34 < m->y_max + state->offset[1] && player->z + 128 > bottom + step &&
                player->z < bottom + step + 64 && player_vulnerable(player))
                player_hurt_combat(player, 1, cy);
            break;
        }
        default:
            break;
        }
        for (int k = 0; k < 3; k++) b->at[k] = m->location[k] + state->offset[k];
    }
    if (moved) level_movers_update(level);
}

static inline void oil_puddle_touch(OilPlatform *o, float y, float z, float reach_y, float below, float above) {
    for (unsigned i = 0; i < o->puddle_count; i++) {
        OilPuddle *q = &o->puddles[i];
        if (q->state == GM14_OIL && fabsf(y - q->y) <= GM14_RADIUS + reach_y && z >= q->z - below &&
            z <= q->z + above) {
            q->state = GM14_IGNITING;
            q->timer = GM14_IGNITION;
        }
    }
}

/* After enemies_update (its events are this frame's): fire shells light puddles, fires spread and burn Beck. */
static inline void oil_platform_puddles(OilPlatform *o, const Enemies *enemies, Player *player, float dt) {
    if (!o->puddle_count) return;
    o->view_y = player->y;
    if (dt <= 0) return;
    for (int i = 0; i < enemies->event_count; i++) {
        const EnemyEvent *e = &enemies->events[i];
        if ((e->type != EEV_BULLET_HIT && e->type != EEV_BULLET_VANISH) || e->bullet < 0) continue;
        if (enemies->bullets[e->bullet].fx_kind != BULLET_FX_ZK11) continue;
        /* CheckHitOil: a trace CollisionHeight + 20 down from the fireball */
        oil_puddle_touch(o, e->pos[1], e->pos[2], 32.0f, 4.0f, 32.0f + 52.0f);
    }
    for (int b = 0; b < ENEMY_MAX_BULLETS; b++) {
        const EnemyBullet *s = &enemies->bullets[b];
        if (s->active && s->fx_kind == BULLET_FX_ZK12_PILLAR) oil_puddle_touch(o, s->pos[1], s->pos[2], s->radius, 64.0f, 128.0f);
    }
    for (unsigned i = 0; i < o->puddle_count; i++) {
        OilPuddle *q = &o->puddles[i];
        if (q->state != GM14_IGNITING || (q->timer -= dt) > 0) continue;
        q->state = GM14_BURNING;
        for (unsigned k = 0; k < o->puddle_count; k++) {  /* CheckHitOil */
            OilPuddle *n = &o->puddles[k];
            if (n->state == GM14_OIL && hypotf(n->y - q->y, n->z - q->z) < GM14_SPREAD) {
                n->state = GM14_IGNITING;
                n->timer = GM14_IGNITION;
            }
        }
    }
    if (player->dead_time > 0 || player->hidden || !player_vulnerable(player)) return;
    for (unsigned i = 0; i < o->puddle_count; i++) {
        const OilPuddle *q = &o->puddles[i];
        if (q->state == GM14_BURNING && fabsf(player->y - q->y) <= 128.0f && player->z + 64.0f >= q->z &&
            player->z + 64.0f <= q->z + 256.0f) {
            player_hurt_combat(player, GM14_DAMAGE, q->y);
            break;
        }
    }
}

static inline int oil_battle_locks_input(const OilPlatform *o) {
    return o->battle.state == OB_DEMO || o->battle.state == OB_BLAST || o->battle.state == OB_WALK;
}

static inline uint64_t oil_battle_released_zones(const OilPlatform *o, const Camera *cam, float checkpoint_y) {
    if (o->battle.state != OB_CLEARED && checkpoint_y <= oil_battle_walls[1]) return 0;
    /* SubSeq_AfterSet resets horizontal limits and priority on MN9CameraLimits_12 and _16.
       Identify them by brush bounds so existing camera exports also work. */
    const float boxes[2][4] = {{35184, 1472, 35824, 2688}, {35696, 1500, 37496, 2400}};
    uint64_t released = 0;
    for (unsigned i = 0; i < cam->zone_count && i < 64; i++)
        for (int k = 0; k < 2; k++) {
            const float *b = cam->zones[i].box;
            if (fabsf(b[0] - boxes[k][0]) < 1 && fabsf(b[1] - boxes[k][1]) < 1 &&
                fabsf(b[2] - boxes[k][2]) < 1 && fabsf(b[3] - boxes[k][3]) < 1)
                released |= 1ull << i;
        }
    return released;
}

/* AIMoveToActor: to Note_5 during the demo, to Note_8 once Pyro is gone. */
static inline int oil_battle_walking(const OilPlatform *o, const Player *player) {
    const int s = o->battle.state;
    return (s == OB_DEMO && player->y < OIL_BATTLE_NOTE5 - 1.0f) || (s == OB_WALK && player->y < OIL_BATTLE_NOTE8 - 1.0f);
}

static inline void oil_battle_input(const OilPlatform *o, const Player *player, PlayerInput *in) {
    if (!oil_battle_locks_input(o)) return;
    memset(in, 0, sizeof(*in));
    if (oil_battle_walking(o, player)) in->move = 1.0f;
}

static inline int oil_battle_spawn(OilBattle *b, const OilBattleSpawn *sp, Enemies *enemies, const Player *player,
                                   int mortar) {
    int i;
    if (sp->type == ENEMY_ZK06) {
        i = enemies_spawn_plain(enemies, ENEMY_ZK06, sp->y, sp->z, sp->facing, player);
        if (i >= 0 && b->count < OIL_BATTLE_SLOTS) b->slots[b->count++] = b->box = enemies->e[i].carry;
    } else {
        i = enemies_spawn_variant(enemies, sp->type, sp->y, sp->z, sp->facing, sp->variant, sp->p0, sp->p1);
    }
    if (i < 0) return 0;
    Enemy *e = &enemies->e[i];
    if (sp->type == ENEMY_ZK01) e->dont_move = 1;
    if (sp->x != 0.0f) {  /* the background mortars: never on the plane, never hit */
        e->spawn_x = e->x = sp->x - enemies->plane_x;
        e->story = 3;
    }
    if (mortar >= 0) b->mortars[mortar] = i;
    else if (b->count < OIL_BATTLE_SLOTS) b->slots[b->count++] = i;
    return 1;
}

/* After enemies_update. demo_busy: MS0004..MS0007 are still waiting or on screen. */
static inline void oil_battle_update(OilPlatform *o, Player *player, Enemies *enemies, Crates *crates,
                                     CollisionGrid *grid, int demo_busy, float dt) {
    OilBattle *b = &o->battle;
    b->blast = 0;
    if (player_has_event(player, PEV_RESPAWN) && b->state != OB_CLEARED && b->state != OB_ARMED) {
        b->state = OB_ARMED;  /* the spawned enemies are gone (enemies_reset); the walls open */
        b->cameo = 0;
        b->walls_dirty = 1;
    }
    if (b->state == OB_ARMED && player->dead_time <= 0.0f && !player->hidden &&
        player->y + 34.0f > oil_battle_trigger[0] && player->y - 34.0f < oil_battle_trigger[2] &&
        player->z + 128.0f > oil_battle_trigger[1] && player->z < oil_battle_trigger[3]) {
        b->state = OB_DEMO;
        b->t = 0.0f;
        b->cameo = 1;
    }
    b->t += dt;
    switch (b->state) {
    case OB_DEMO:
        if (b->t > 1.0f && !demo_busy && player->y >= OIL_BATTLE_NOTE5 - 1.0f) {
            b->state = OB_BLAST;
            b->t = 0.0f;
        }
        break;
    case OB_BLAST:  /* Interp_12: FireHerald, the FireEff blast, then Destroy */
        if (b->t >= 0.5f && b->cameo) {
            b->cameo = 0;
            b->blast = 1;
        }
        if (b->t >= 1.0f) {
            b->state = OB_WALK;
            b->t = 0.0f;
        }
        break;
    case OB_WALK:
        if (player->y >= OIL_BATTLE_NOTE8 - 1.0f) {
            b->state = OB_BATTLE;
            b->walls_dirty = 1;
            b->next = b->set = b->count = 0;
            b->wait = 0.0f;
            b->elapsed = 0.0f;
            b->box = -1;
            for (int k = 0; k < 3; k++) b->mortars[k] = -1;
        }
        break;
    case OB_BATTLE: {
        b->elapsed += dt;
        b->wait -= dt;
        for (int i = 0; i < enemies->event_count; i++)  /* the container's SeqEvent_Death: Zk12_ForceBattle */
            if (enemies->events[i].type == EEV_BOX_BREAK && b->box >= 0 && enemies->events[i].enemy == b->box) {
                const OilBattleSpawn zk12 = {1, ENEMY_ZK12, 3, -1, 0.0f, 0.0f, enemies->events[i].pos[1],
                                             enemies->events[i].pos[2] + 50.0f, 0.0f, 0.0f};
                b->box = -1;
                oil_battle_spawn(b, &zk12, enemies, player, -1);
            }
        if (b->box >= 0 && !enemies->e[b->box].alive) b->box = -1;
        while (b->next < OIL_BATTLE_SPAWNS && oil_battle_spawns[b->next].set == b->set && b->wait <= 0.0f) {
            const int mortar = b->set == 0 ? b->next : -1;
            if (!oil_battle_spawn(b, &oil_battle_spawns[b->next], enemies, player, mortar)) break;
            if (++b->next < OIL_BATTLE_SPAWNS && oil_battle_spawns[b->next].set == b->set)
                b->wait += oil_battle_spawns[b->next].delay;
        }
        const int set_done = b->next >= OIL_BATTLE_SPAWNS || oil_battle_spawns[b->next].set != b->set;
        int alive = b->box >= 0;
        for (int k = 0; k < b->count; k++) alive |= enemies->e[b->slots[k]].alive;
        if (set_done && !alive) {
            b->count = 0;
            if (b->next < OIL_BATTLE_SPAWNS) {
                b->set = oil_battle_spawns[b->next].set;
                b->wait = oil_battle_spawns[b->next].delay;
            } else {
                b->state = OB_CLEARED;
                b->quick_clear = b->elapsed < OIL_BATTLE_TIME_CLEAR;
                b->walls_dirty = 1;
                for (int k = 0; k < 3; k++)  /* bActiveAttack 0: back to scenery */
                    if (b->mortars[k] >= 0 && enemies->e[b->mortars[k]].alive) enemies->e[b->mortars[k]].story = 1;
            }
        }
        break;
    }
    default:
        break;
    }
    if (b->walls_dirty && crates && grid) {
        float walls[2][4];
        for (int k = 0; k < 2; k++) {
            const float wall[4] = {oil_battle_walls[k] - 32.0f, 1600.0f, oil_battle_walls[k] + 32.0f, 3400.0f};
            memcpy(walls[k], wall, sizeof(wall));
        }
        const int on = b->state == OB_BATTLE;
        crates_set_walls(crates, grid, on ? (const float (*)[4])walls : NULL, on ? 2 : 0);
        b->walls_dirty = 0;
    }
}

/* Older dialogue exports inferred these from MS0008 rather than SubSeq_GenerateEnemy. */
static inline void oil_battle_dialogue_setup(StageDialogue *data) {
    for (int id = 10; id <= 11; id++) {
        const int i = dialogue_index(data, id);
        if (i < 0) continue;
        DialogueMessage *m = &data->messages[i];
        m->kind = DIALOGUE_SCRIPTED;
        m->after = -1;
        m->delay = id == 10 ? 3.5f : 0.0f;
    }
}

static inline void oil_battle_dialogue(const OilBattle *battle, int previous, int character, StageDialogueRun *run) {
    if (character != PLAYER_BECK || previous == battle->state) return;
    if (battle->state == OB_BATTLE) stage_dialogue_trigger(run, 10);
    if (previous == OB_BATTLE && battle->state == OB_CLEARED) stage_dialogue_trigger(run, 11);
}

static inline int oil_battle_take_reward(OilPlatform *o) {
    const int r = o->battle.quick_clear;
    o->battle.quick_clear = 0;
    return r;
}

/* Cues through the stage bank (stages.rs "oil" cues), effects in the stage FX world. */
static inline void oil_platform_output(OilPlatform *o, AudioMixer *mixer, const AudioBank *bank, EffectWorld *world,
                                       const EffectLibrary *lib) {
    if (mixer && bank) {
        if (!o->cues_ready) {
            o->cue[0] = audio_find_cue(bank, "gm15_shake");
            o->cue[1] = audio_find_cue(bank, "gm15_break");
            o->cue_burning = audio_find_cue(bank, "gm14_burning");
            o->cue_blast = audio_find_cue(bank, "bs01_blast");
            o->cue_collapse[0] = audio_find_cue(bank, "gm16_fall");
            o->cue_collapse[1] = audio_find_cue(bank, "gm16_break");
            o->cue_collapse[2] = audio_find_cue(bank, "gm48_explosion");
            o->cues_ready = 1;
        }
        for (int k = 0; k < 2; k++)
            if ((o->sounds & (1u << k)) && o->cue[k] >= 0) audio_play_bank_cue(mixer, o->cue[k], 1.0f);
    }
    o->sounds = 0;
    int burning = 0;
    for (unsigned i = 0; i < o->puddle_count; i++) {
        OilPuddle *q = &o->puddles[i];
        const int near = q->state == GM14_BURNING && fabsf(q->y - o->view_y) < GM14_FX_RANGE;
        burning |= near && fabsf(q->y - o->view_y) < GM14_FX_RANGE * 0.75f;
        if (!world || !lib) continue;
        if (!o->fx_oil) o->fx_oil = effects_find(lib, "gm14_oil") + 1;
        if (near && o->fx_oil > 0 && !fx_alive(world, q->fx)) {
            const float at[3] = {0, q->y, q->z};
            q->fx = fx_spawn(world, o->fx_oil - 1, at);
        } else if (!near && q->fx >= 0) {
            fx_kill(world, q->fx);
            q->fx = -1;
        }
    }
    if (mixer && bank && o->cue_burning >= 0 && burning != o->burning_sound) {
        if (burning) audio_play_bank_cue(mixer, o->cue_burning, 1.0f);
        else audio_stop_cue(mixer, AUDIO_BANK_CUE + o->cue_burning);
    }
    o->burning_sound = burning;
    for (int k = 0; k < 3; k++)
        if ((o->collapse_sounds & (1u << k)) && mixer && bank && o->cues_ready && o->cue_collapse[k] >= 0)
            audio_play_bank_cue(mixer, o->cue_collapse[k], 1.0f);
    o->collapse_sounds = 0;
    if (world && lib) {
        static const char *const systems[] = {"gm16_cleavage", "gm16_debris", "gm16_tank", "gm16_aviator_collapse"};
        for (int k = 0; k < 4; k++)
            if (!o->fx_collapse[k]) o->fx_collapse[k] = effects_find(lib, systems[k]) + 1;
        if (!o->fx_collapse[3]) o->fx_collapse[3] = o->fx_collapse[1];
        for (int k = 0; k < o->collapse_fx_count; k++) {
            const int sys = o->fx_collapse[o->collapse_fx_kind[k]];
            if (sys > 0) fx_spawn(world, sys - 1, o->collapse_fx[k]);
        }
    }
    o->collapse_fx_count = 0;
    if (o->battle.blast) {  /* Pyro's FireEff */
        if (mixer && bank && o->cue_blast >= 0) audio_play_bank_cue(mixer, o->cue_blast, 1.0f);
        if (world && lib) {
            if (!o->fx_blast) o->fx_blast = effects_find(lib, "bs01_explosion") + 1;
            if (o->fx_blast > 0) fx_spawn(world, o->fx_blast - 1, oil_battle_pyro);
        }
        o->battle.blast = 0;
    }
    if (world && lib) {
        if (!o->fx_vernier) o->fx_vernier = effects_find(lib, "Gm15_vernier") + 1;
        /* Each jet pair is ~6k vertices: only the OIL_VERNIERS blocks nearest Beck burn. */
        float limit = OIL_VERNIER_RANGE;
        for (int pass = 0, n = 0; pass < 2; pass++, n = 0) {
            for (unsigned i = 0; i < o->block_count; i++)
                if (o->blocks[i].state <= GM15_SIGN && fabsf(o->blocks[i].at[1] - o->view_y) < limit) n++;
            if (n <= OIL_VERNIERS) break;
            limit *= 0.5f;
        }
        for (unsigned i = 0; i < o->block_count; i++) {
            OilBlock *b = &o->blocks[i];
            const int on = b->state <= GM15_SIGN && fabsf(b->at[1] - o->view_y) < limit;
            if (on && o->fx_vernier > 0) {
                if (!fx_alive(world, b->fx)) b->fx = fx_spawn(world, o->fx_vernier - 1, b->at);
                fx_move(world, b->fx, b->at);
            } else if (b->fx >= 0) {
                fx_deactivate(world, b->fx);
                b->fx = -1;
            }
        }
        if (!o->fx_break) o->fx_break = effects_find(lib, "gm15_break") + 1;
        for (int k = 0; k < o->fx_count; k++)
            if (o->fx_break > 0) fx_spawn(world, o->fx_break - 1, o->fx[k]);
        /* Every MN9Gm01Pawn's FlyingEffComponent (auto-activated at its origin): the OIL_FLYING nearest burn. */
        if (!o->fx_flying) o->fx_flying = effects_find(lib, "gm01_vernier") + 1;
        float reach = OIL_VERNIER_RANGE;
        for (int pass = 0, n = 0; pass < 3; pass++, n = 0) {
            for (unsigned i = 0; i < o->foothold_count; i++)
                if (o->footholds[i].mover >= 0 && o->footholds[i].flying && fabsf(o->footholds[i].at[1] - o->view_y) < reach) n++;
            if (n <= OIL_FLYING) break;
            reach *= 0.5f;
        }
        for (unsigned i = 0; i < o->foothold_count; i++) {
            OilFoothold *f = &o->footholds[i];
            const int on = f->mover >= 0 && f->flying && fabsf(f->at[1] - o->view_y) < reach;
            if (on && o->fx_flying > 0) {
                if (!fx_alive(world, f->fx)) f->fx = fx_spawn(world, o->fx_flying - 1, f->at);
                fx_move(world, f->fx, f->at);
            } else if (f->fx >= 0) {
                fx_deactivate(world, f->fx);
                f->fx = -1;
            }
        }
    }
    o->fx_count = 0;
}

#endif
