#ifndef MN9_BOSS_BS13_H
#define MN9_BOSS_BS13_H
/* Trinity (Bs13), the Battle Colosseum's last boss in Map15_COLO12, after the class scripts at difficulty index 0:
   - the cloud (MN9Bs13CloudPawn, Bs13_BattleCloud): Health 400, WeakenThreshold 80, HealWeaken 20 / s. While its
     BarrierState (4..0) is above 1 its TeethMesh and RingMesh show and shots refract (HitShield). Its actions
     (CreateActionPatternTbl: First [1, 3], then Normal [2, 3], at half Health Serious [4, 3, 2, 3, 4, 2, 3, 2]) are
     GroStagSepAbsorb left / right / random (0 / 1 / 2: from a wall, ten xels flat across the room at
     SepAbsorbHeightTbl[SepAbsorbPatternTblA], BarrierState following SepAbsorbBarrierStateTblA, then absorbed back
     from the far wall in reverse), AirMoveSepAbsorb (3: across under the ceiling dropping a xel every 60, the boss
     floor raising three platforms ahead that sink as it passes, then back absorbing them from the floor) and
     SepAbsorbRotation (4: at the room's centre the floor forms a bowl, a xel every 10 degrees round 360, then back);
   - the boss floor (MN9Gm45PawnBossManager.StartMove types 0..18 on the seven MN9Gm45PawnBoss blocks): rise at 500
     after LuminescenceTime .2, sink at 800 (StateDownStandby once the boss comes within 386);
   - the worm (MN9Bs13WormHeadPawn, four MN9Bs13WormBodyPawn on Bs13B_Main1's spine sockets): Health 400 / weaken 80,
     absorbing a segment sheds it and all lower segments (each one lost: +100 crawl speed). Actions First [0, 3], Normal [2, 2, 3],
     at half Health [5] then Serious [2, 3, 2, 6, 3, 2, 3, 6, 0, 1, 3, 6]: ground moves (0..2), the central
     two-sided diffuse radiation lobs (3), and the convergence radiation sweep (4..6) with shifting stairs;
   - Kismet: Trigger_15 starts BossAppearing, then MS0009 ends into the rush and back-jump. MS0012 ends into
     BattlePose and the card (BossEncounter13); the cloud's death drops the demo core and the worm rises (MS0014 / MS0015);
     the worm's collapse, a dash into its core, then the cleanup and Trinity reveal before EffectClear and Results.
     The epilogue messages (MS0016..MS0018) are separate from the cleanup.
   Port simplifications are marked "port:". */
#include <stdlib.h>

#include "boss_bs05.h"
#include "bs13_beam.h"
#include "colo_final_camera.h"
#include "level.h"
#include "tutorial_boss.h"

#define BS13_HEALTH 400
#define BS13_WEAKEN 80.0f
#define BS13_HEAL 20.0f
#define BS13_HEAL_DELAY 3.0f
#define BS13_CONTACT_DAMAGE 4      /* Bs13BasePawn MyHitAttack */
#define BS13_XEL_DAMAGE 3          /* Shell_Bs13XelBase */
#define BS13_XEL_RADIUS 40.0f
#define BS13_XEL_SPEED 1500.0f
#define BS13_XEL_ACCEL 4000.0f
#define BS13_RADIUS 120.0f
#define BS13_CLOUD_ROOT_HALF_HEIGHT 120.0f
#define BS13_CLOUD_HALF_HEIGHT 140.0f  /* MN9Shell_Bs13Collision, not the noncolliding root */
/* Map15_COLO12: Trigger_15 (radius 1024), Note_19 (Beck), the blocks' row (Y 52096..53632 step 256, base Z -1536). */
#define BS13_TRIGGER_Y 52864.0f
#define BS13_TRIGGER_R 1024.0f
#define BS13_BECK_Y 52391.710938f
#define BS13_CLOUD_READY_Y 53096.710938f
#define BS13_BECK_RETURN_Y 52508.199219f  /* Note_13 / Rush Note_16; the port stores feet at floor height. */
#define BS13_GROUND -1088.0f       /* block tops: BaseLocation.Z + 448 */
#define BS13_LEFT 51968.0f
#define BS13_RIGHT 53760.0f
#define BS13_FLOOR_BASE 52096.0f
#define BS13_FLOOR_STEP 256.0f
#define BS13_FLOOR_RISE 500.0f
#define BS13_FLOOR_SINK 800.0f
#define BS13_FLOOR_LIGHT .2f       /* LuminescenceTime */
#define BS13_FLOOR_SHINE 3.0f      /* LuminescenceParam.MaxVal: BaseColler_Multiply of a moving block */
/* the worm */
#define BS13_WORM_SPEED 400.0f
#define BS13_WORM_SPEED_LOST 100.0f
#define BS13_SEG_WEAKEN 32.0f
#define BS13_HEAD_RADIUS 128.0f
#define BS13_SEG_RADIUS 64.0f
#define BS13_SEG_HALF_HEIGHT 64.0f
#define BS13_SEG_Z 25.0f
#define BS13_SEG_FLASH .08f
#define BS13_SEG_FALL_DELAY .20f     /* port: pause before the detached pieces fall */
#define BS13_SEG_FALL_TIME .65f
#define BS13_SEG_FALL_GRAVITY 1800.0f
#define BS13_WORM_HEAD_BONE 1
#define BS13_WORM_FOOT_BONE 2
#define BS13_LOB_GRAVITY 1800.0f
#define BS13_LOB_TERMINAL 2000.0f
#define BS13_SPRAY_SHOTS 40
#define BS13_SPRAY_ROUNDS 2        /* DiffuseRadiationExecuteNum */
#define BS13_BEAM_WIDTH 60.0f

enum { BS13_PHASE_CLOUD, BS13_PHASE_CLOUD_DEAD, BS13_PHASE_WORM_INTRO, BS13_PHASE_WORM, BS13_PHASE_WORM_DEAD,
       BS13_PHASE_CORE, BS13_PHASE_FINAL, BS13_PHASE_SEED_FINISH };
enum { BS13_XEL_NONE, BS13_XEL_SEP, BS13_XEL_FALL, BS13_XEL_ABSORB, BS13_XEL_LOB, BS13_XEL_BEAM };
enum { BS13_FINE_GROUND = 1, BS13_FINE_SEGMENTS = 2 };
enum { BS13_INTRO_RISE, BS13_INTRO_BITE, BS13_INTRO_POSE, BS13_INTRO_CARD };
#define BS13_BITE_JUMP .5f
#define BS13_BITE_END 1.0f
#define BS13_JUMP_SPEED 1000.0f
#define BS13_JUMP_GRAVITY 1800.0f
#define BS13_JUMP_LAND (2 * BS13_JUMP_SPEED / BS13_JUMP_GRAVITY)
#define BS13_JUMP_SETTLE .8f
#define BS13_APPEAR1_TIME .833333f
/* the cloud's steps (its states from 600) */
enum { BS13_C_STAY = 600, BS13_C_TURN, BS13_C_STANDBY, BS13_C_G_SEP, BS13_C_G_SIGN_ABSORB, BS13_C_G_ABSORB,
       BS13_C_G_END, BS13_C_A_SIGN, BS13_C_A_SEP, BS13_C_A_SIGN_ABSORB, BS13_C_A_ABSORB, BS13_C_A_END,
       BS13_C_R_SIGN, BS13_C_R_SEP, BS13_C_R_SIGN_ABSORB, BS13_C_R_ABSORB, BS13_C_R_END };
/* the worm's states */
enum { BS13_W_APPEAR, BS13_W_STAY, BS13_W_MOVE, BS13_W_IN_WALL, BS13_W_DIFFUSE, BS13_W_STANDUP, BS13_W_BEAM,
       BS13_W_COLLAPSE, BS13_W_DIVE, BS13_W_EMERGE, BS13_W_CORE, BS13_W_BEAM_OUT };
/* the scenes' clock marks */
enum { BS13_DEMO_CORE_WAIT, BS13_DEMO_CORE_FLY, BS13_DEMO_CORE_VIBRATE, BS13_DEMO_CORE_EXIT, BS13_DEMO_CORE_GONE };
#define BS13_DEMO_CORE_IN (35.0f / 30.0f)
#define BS13_WURM_NOTE17 52295.94140625f
#define BS13_WURM_NOTE14 52382.828125f
#define BS13_WORM_COLLAPSE 3.3333f /* Bs13B_Collapse_M, legacy routes */
#define BS13_CORE_HANDOFF 2.5f    /* StateDead: hide the head and activate DeathEffect */
#define BS13_CORE_RADIUS 96.0f    /* port: keep the playable dash envelope (native radius 32) */
#define BS13_CORE_CEILING_PAD 32.0f  /* legacy ceiling probe */
#define BS13_CORE_START_Z 200.0f     /* legacy launch offset */
#define BS13_CORE_REST_Z (420.0f + 32.0f)  /* ground offset + resized cylinder half-height */
#define BS13_CORE_RISE_DELAY .2f
#define BS13_CORE_SPEED 1500.0f
#define BS13_CORE_BRAKE 1800.0f
#define BS13_CORE_MIN_SPEED 600.0f
#define BS13_CORE_ACCEL 600.0f
#define BS13_FINAL_WHITE 1.0f
#define BS13_FINAL_TIME (COLO_CLEANUP_TRACK + COLO_CLEANUP_RETURN)  /* BossKilledFinished to EffectClear */
#define BS13_FINAL_SHORT_TIME 5.0f
#define BS13_TRINITY_SPAWN .3f
#define BS13_TRINITY_APPEAR (BS13_TRINITY_SPAWN + 3.0f)
#define BS13_TRINITY_OPEN (BS13_TRINITY_APPEAR + 3.0f)
#define BS13_TRINITY_OPEN_TIME 3.166667f
#define BS13_TRINITY_GRAVITY 540.0f  /* DefaultGravityZ * CustomGravityScaling */
#define BS13_TRINITY_TERMINAL 400.0f
#define BS13_TRINITY_LANDING_TIME .666667f
#define BS13_TRINITY_FALL (BS13_TRINITY_OPEN + BS13_TRINITY_OPEN_TIME)

static inline float bs13_trinity_drop(float t) {
    const float limit = BS13_TRINITY_TERMINAL / BS13_TRINITY_GRAVITY;
    const float accel = fminf(t, limit);
    return .5f * BS13_TRINITY_GRAVITY * accel * accel + BS13_TRINITY_TERMINAL * fmaxf(0, t - limit);
}

static inline float bs13_trinity_land(const Bs13Data *d) {
    const float height = fmaxf(0, d->trinity_origin[2] - d->ground);
    const float limit = BS13_TRINITY_TERMINAL / BS13_TRINITY_GRAVITY;
    const float falling = height <= .5f * BS13_TRINITY_TERMINAL * limit ? sqrtf(2 * height / BS13_TRINITY_GRAVITY) :
                          height / BS13_TRINITY_TERMINAL + .5f * limit;
    return BS13_TRINITY_FALL + falling;
}

/* CalcSepAbsorbHeight: ground + 384 - 64 i; SepAbsorbPatternTblA / SepAbsorbBarrierStateTblA (difficulty 0). */
static const int bs13_pattern_a[10] = {2, 3, 4, 5, 0, 1, 2, 3, 4, 5};
static const int bs13_barrier_a[10] = {4, 4, 3, 3, 2, 2, 1, 1, 0, 0};
static const float bs13_barrier_scale[5] = {.8f, .8f, 1, 1, 1};  /* BarrierStateScaleParam */
/* MN9Gm45PawnBossManager height tables (relative to BaseLocation) */
static const float bs13_air_heights[3] = {640, 384, 256};
static const float bs13_concavity[7] = {512, 256, 128, 0, 128, 256, 512};
static const float bs13_stairs[4] = {512, 384, 256, 128};
/* the action tables */
static const int bs13_cloud_tables[3][8] = {{1, 3}, {2, 3}, {4, 3, 2, 3, 4, 2, 3, 2}};
static const int bs13_cloud_table_len[3] = {2, 2, 8};
static const int bs13_worm_tables[4][12] = {{0, 3}, {2, 2, 3}, {5}, {2, 3, 2, 6, 3, 2, 3, 6, 0, 1, 3, 6}};
static const int bs13_worm_table_len[4] = {2, 3, 1, 12};
/* AttackKindDamageRate: Bs13_BattleCloud, the worm's head and segments (buster, Spw01..08 | claws, Pl03 W01..08) */
static const BossRates BOSS_RATES_BS13 = {{.5f, .5f, .7f, .3f, .3f, 1.0f, .4f, .3f, .5f},
                                          {.4f, .3f, .3f, .2f, .4f, .5f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS13_HEAD = {{.5f, .5f, .4f, .3f, .6f, .4f, .3f, .3f, .5f},
                                               {.4f, .3f, .1f, .1f, .9f, .3f, .2f, .2f, .2f}};
static const BossRates BOSS_RATES_BS13_BODY = {{.5f, 1.0f, .7f, 1.0f, .3f, .4f, .5f, .7f, 1.0f},
                                               {.4f, 1.0f, .2f, .4f, .5f, .3f, .2f, .2f, .2f}};

static inline int bs13_can_enter(const Player *p) {
    /* Trigger_15's top during the drop. Keep the lower part for checkpoint and direct arena starts. */
    return fabsf(p->y - BS13_TRIGGER_Y) <= BS13_TRIGGER_R + 34.0f && p->z <= -303.011658f + 100 &&
           p->z > BS13_GROUND - 200.0f;
}

static inline void bs13_se(Bs13Data *d, const char *name) {
    if (d->se_count < BS13_EVENTS) d->se[d->se_count++] = name;
}

static inline void bs13_fine_play(Bs13Data *d, unsigned flag) {
    if (d->fine_seen & flag) return;
    d->fine_seen |= flag;
    d->fine_pending++;
}

static inline void bs13_fx(Bs13Data *d, const char *system, float x, float y, float z) {
    if (d->fx_count >= BS13_EVENTS) return;
    d->fx[d->fx_count] = system;
    d->fx_scale[d->fx_count] = 1;
    d->fx_roll[d->fx_count] = 0;
    d->fx_pos[d->fx_count][0] = x;
    d->fx_pos[d->fx_count][1] = y;
    d->fx_pos[d->fx_count++][2] = z;
}

/* bs13_fx scaled and turned to rise along the surface's normal: roll 0 up, 1 towards +Y, -1 towards -Y. */
static inline void bs13_fx_surface(Bs13Data *d, const char *system, float x, float y, float z, float scale, int side) {
    const int slot = d->fx_count;
    bs13_fx(d, system, x, y, z);
    if (d->fx_count == slot) return;
    d->fx_scale[slot] = scale;
    d->fx_roll[slot] = 1.5707963f * (float)side;
}

static inline void bs13_anim(Bs13Data *d, const char *clip, int loop) {
    if (d->anim && strcmp(d->anim, clip) == 0 && loop && d->anim_loop) return;
    d->anim = clip;
    d->anim_t = 0;
    d->anim_loop = loop;
    d->anim_next = NULL;
}

/* A one-shot clip, then `next` looping. */
static inline void bs13_anim_then(Bs13Data *d, const char *clip, float length, const char *next) {
    bs13_anim(d, clip, 0);
    d->anim_len = length;
    d->anim_next = next;
}

static inline unsigned bs13_rand(BossBs05 *b, unsigned n) { return n ? bs05_rand(b) % n : 0; }

/* ---- the boss floor ---- */

/* MN9Gm45PawnBoss.StartMove: queued behind a running move unless forced; a block at its base in StateStay ignores
   a forced return. after_down: StateDownStandby once there. */
static inline void bs13_floor_move(Bs13Data *d, int i, float height, float speed, int after_down, float delay) {
    d->floor_goal[i] = height;
    d->floor_speed[i] = speed;
    d->floor_down[i] = after_down;
    d->floor_wait[i] = delay;
    d->floor_state[i] = 1;  /* StateMoveStandby: delay, LightOn, LuminescenceTime */
}

static inline int bs13_floor_left(BossBs05 *b, int base, int a, int c, int limit) {
    limit += 1;
    for (int tries = 0; tries < 64; tries++) {
        const int id = (int)bs13_rand(b, (unsigned)(base - limit > 0 ? base - limit : 1)) + limit;
        if (id != a && id != c) return id;
    }
    return limit;
}

static inline int bs13_floor_right(BossBs05 *b, int base, int a, int c, int limit) {
    for (int tries = 0; tries < 64; tries++) {
        const int id = (int)bs13_rand(b, (unsigned)(limit - base > 0 ? limit - base : 1)) + 1 + base;
        if (id != a && id != c) return id;
    }
    return limit;
}

/* MN9Gm45PawnBossManager.StartMove(Type, Speed 500). */
static inline void bs13_floor_type(BossBs05 *b, int type) {
    Bs13Data *d = &b->d13;
    int id[3];
    switch (type) {
    case 0: case 2:  /* three platforms on the right */
        id[0] = bs13_floor_right(b, 3, -1, -1, 6);
        id[1] = bs13_floor_right(b, 1, id[0], -1, 6);
        id[2] = id[0] != 6 ? (id[1] < id[0] ? bs13_floor_right(b, id[0], -1, -1, 6) : bs13_floor_left(b, id[0], -1, -1, 1))
                           : bs13_floor_left(b, id[0], id[0], id[1], 1);
        for (int k = 0; k < 3; k++) bs13_floor_move(d, id[k], bs13_air_heights[k], BS13_FLOOR_RISE, 1, 0);
        break;
    case 1: case 3:  /* on the left */
        id[0] = (int)bs13_rand(b, 3);
        id[1] = bs13_floor_left(b, 5, id[0], -1, -1);
        id[2] = id[0] != 0 ? (id[1] < id[0] ? bs13_floor_right(b, id[0], -1, -1, 4) : bs13_floor_left(b, id[0], -1, -1, -1))
                           : bs13_floor_right(b, 0, id[0], id[1], 4);
        for (int k = 0; k < 3; k++) bs13_floor_move(d, id[k], bs13_air_heights[k], BS13_FLOOR_RISE, 1, 0);
        break;
    case 6:
        for (int i = 0; i < BS13_FLOORS; i++) bs13_floor_move(d, i, bs13_concavity[i], BS13_FLOOR_RISE, 0, 0);
        break;
    case 4:
        for (int i = 0; i < BS13_FLOORS; i++)
            bs13_floor_move(d, i, i == 0 || i == 6 ? 512 : i == 1 || i == 5 ? 256 : 0, BS13_FLOOR_RISE, 0, 0);
        break;
    case 5: case 7: case 18:  /* ReturnBase */
        for (int i = 0; i < BS13_FLOORS; i++)
            if (d->floor_h[i] > 0 || d->floor_state[i]) bs13_floor_move(d, i, 0, BS13_FLOOR_RISE, 0, 0);
        break;
    case 8:   /* the stairs from the left */
        for (int i = 0; i < 4; i++) bs13_floor_move(d, i, bs13_stairs[i], BS13_FLOOR_RISE, 0, 0);
        break;
    case 13:  /* from the right */
        for (int i = 0; i < 4; i++) bs13_floor_move(d, 6 - i, bs13_stairs[i], BS13_FLOOR_RISE, 0, 0);
        break;
    default: break;
    }
}

static inline void bs13_floor_update(BossBs05 *b, float dt) {
    Bs13Data *d = &b->d13;
    for (int i = 0; i < BS13_FLOORS; i++) {
        switch (d->floor_state[i]) {
        case 1:
            if ((d->floor_wait[i] -= dt) <= -BS13_FLOOR_LIGHT) {
                d->floor_state[i] = 2;
                bs13_se(d, "gm45_move_start");
            }
            break;
        case 2: {
            const float step = d->floor_speed[i] * dt, goal = d->floor_goal[i];
            if (fabsf(goal - d->floor_h[i]) <= step) {
                d->floor_h[i] = goal;
                d->floor_state[i] = d->floor_down[i] ? 3 : 0;
                bs13_se(d, "gm45_move_end");
            } else d->floor_h[i] += goal > d->floor_h[i] ? step : -step;
            break;
        }
        case 3:  /* StateDownStandby: CheckStartDown */
            if (d->floor_allow_down && fabsf(b->y - d->floor_y[i]) <= 256 + BS13_RADIUS + 10)
                bs13_floor_move(d, i, 0, BS13_FLOOR_SINK, 0, 0);
            break;
        default: break;
        }
        /* bLightOn: from the end of the delay until the block stops */
        const int on = d->floor_state[i] == 2 || (d->floor_state[i] == 1 && d->floor_wait[i] <= 0);
        d->floor_light[i] = fminf(fmaxf(d->floor_light[i] + (on ? dt : -dt), 0), BS13_FLOOR_LIGHT);
    }
}

/* The floor top under y (the blocks' raise over the ground). */
static inline float bs13_floor_at(const Bs13Data *d, float y) {
    const int i = (int)floorf((y - (BS13_FLOOR_BASE - BS13_FLOOR_STEP * .5f)) / BS13_FLOOR_STEP);
    return d->ground + (i >= 0 && i < BS13_FLOORS ? d->floor_h[i] : 0);
}

/* Moves the seven block movers (level collision follows). Binds them by name the first time. */
static inline void bs13_floor(BossBs05 *b, Level *level) {
    Bs13Data *d = &b->d13;
    if (!b->trinity || !level) return;
    if (!d->floor_bound) {
        d->floor_bound = 1;
        int n = 0;
        for (uint32_t m = 0; m < level->mover_count && n < BS13_FLOORS; m++)
            if (strstr(level->movers[m].name, "Gm45PawnBoss")) d->floor_mover[n++] = (int)m;
        for (int i = n; i < BS13_FLOORS; i++) d->floor_mover[i] = -1;
        for (int i = 1; i < n; i++)  /* SortMoveFloors: by Location.Y */
            for (int k = i; k > 0 && level->movers[d->floor_mover[k]].location[1] <
                                     level->movers[d->floor_mover[k - 1]].location[1]; k--) {
                const int t = d->floor_mover[k];
                d->floor_mover[k] = d->floor_mover[k - 1];
                d->floor_mover[k - 1] = t;
            }
        for (int i = 0; i < n; i++) d->floor_y[i] = level->movers[d->floor_mover[i]].location[1];
    }
    int moved = 0;
    for (int i = 0; i < BS13_FLOORS; i++) {
        if (d->floor_mover[i] < 0) continue;
        float *offset = level->mover_state[d->floor_mover[i]].offset;
        if (offset[2] != d->floor_h[i]) offset[2] = d->floor_h[i], moved = 1;
        level->mover_state[d->floor_mover[i]].light =
            BS13_FLOOR_SHINE * (1 - cosf(d->floor_light[i] / BS13_FLOOR_LIGHT * 1.5707963f));
    }
    if (moved) level_movers_update(level);
}

/* ---- the cloud ---- */

enum { BS13_CLOUD_RING_BONE = 1, BS13_CLOUD_XEL_BONE = 2 };

static inline int bs13_pose(const BossBs05 *b, const char **clip, float *time, int *loop, float model[12]);

/* The six separation/absorption loops in Bs13A_AnimTree select their small or large child live. */
static inline const char *bs13_cloud_size_clip(const char *clip, int shield) {
    static const char *const pairs[][2] = {
        {"Bs13A_Separation_Ground1", "Bs13A_Separation_Ground5"},
        {"Bs13A_Absorption_Ground1", "Bs13A_Absorption_Ground5"},
        {"Bs13A_Separation_Air1", "Bs13A_Separation_Air5"},
        {"Bs13A_Absorption_Air1", "Bs13A_Absorption_Air5"},
        {"Bs13A_Separation_All1", "Bs13A_Separation_All5"},
        {"Bs13A_Absorption_All1", "Bs13A_Absorption_All5"},
    };
    for (unsigned k = 0; k < sizeof(pairs) / sizeof(*pairs); k++)
        if (!strcmp(clip, pairs[k][0]) || !strcmp(clip, pairs[k][1])) return pairs[k][!!shield];
    return clip;
}

static inline int bs13_cloud_skin_pose(const BossBs05 *b, const Character *c, const char *clip, float time, int loop,
                                       float (*skin)[12]) {
    const Bs13Data *d = &b->d13;
    const int shield = d->barrier > 1;
    const AnimLayer base = {character_clip(c, clip), time, loop};
    if (base.clip < 0) return 0;
    static const char *const sizes[] = {"Bs13A_Size1", "Bs13A_Size2", "Bs13A_Size3", "Bs13A_Size4", "Bs13A_Size5"};
    const int motion = (b->state >= BS13_C_G_SEP && b->state <= BS13_C_R_END &&
                        !((b->state == BS13_C_A_SIGN || b->state == BS13_C_R_SIGN) && b->state_t < .5f)) ||
                       (b->state == BS13_C_TURN && d->turn_return == BS13_C_A_SIGN_ABSORB);
    const char *size = motion ? sizes[d->barrier] : shield ? "Bs13A_Size5_Stop" : "Bs13A_Size1_Stop";
    const AnimLayer overlays[] = {{character_clip(c, "BS13A_Ring"), d->phase_t, 1},
                                  {character_clip(c, size), d->phase_t, 1}};
    const float weights[] = {1, 1};
    const uint8_t masks[] = {BS13_CLOUD_RING_BONE, BS13_CLOUD_XEL_BONE};
    character_pose_layers(c, NULL, &base, 1, overlays, weights, masks, 2, skin);
    if (b->facing < 0) character_mirror(c, skin);
    return 1;
}

static inline void bs13_set_barrier(BossBs05 *b, int state) {
    Bs13Data *d = &b->d13;
    state = state < 0 ? 0 : state > 4 ? 4 : state;
    if (state == d->barrier) return;
    const int was = d->barrier > 1, now = state > 1;
    d->barrier = state;
    if (was != now) {  /* SetBarrierDisable / SetBarrierEnable */
        bs13_se(d, now ? "bs13_xel_wear" : "bs13_xel_come_off");
        bs13_fx(d, now ? "bs13_recovery_tooth" : "bs13_panel_release", d->center[0], d->center[1], d->center[2]);
    }
}


static inline Bs13Xel *bs13_xel(Bs13Data *d, int kind, float y, float z, float dy, float dz, float offset) {
    for (int k = 0; k < BS13_XELS; k++) {
        Bs13Xel *x = &d->xels[k];
        if (x->kind) continue;
        const int fx = x->fx;
        memset(x, 0, sizeof(*x));
        x->fx = fx;
        x->kind = kind;
        x->y = y;
        x->z = z;
        x->dir[0] = dy;
        x->dir[1] = dz;
        x->offset = offset;
        return x;
    }
    return NULL;
}

static inline void bs13_sign(BossBs05 *b) {  /* CreateXelSeparationSignEffect */
    Bs13Data *d = &b->d13;
    bs13_fx(d, "bs13_piece_omen", b->plane_x, d->center[1], d->center[2]);
    bs13_se(d, "bs13_xel_shot");
}

static inline void bs13_turn(BossBs05 *b, int after) {
    Bs13Data *d = &b->d13;
    d->turn_return = after;
    bs13_anim(d, d->barrier > 1 ? "Bs13A_TurnIn" : "Bs13A_TurnIn_sml", 0);
    bs13_se(d, "bs13_turn");
    bs05_state(b, BS13_C_TURN);
    d->step = 0;
}

/* The moving clips (ChangeAnimActionStateMove). */
static inline void bs13_move_anim(Bs13Data *d) {
    const char *start = d->vz > 1 ? "Bs13A_MoveStart_Up" : d->vz < -1 ? "Bs13A_MoveStart_Down" : "Bs13A_MoveStart_Advance";
    const char *loop = d->vz > 1 ? "Bs13A_Move_Up" : d->vz < -1 ? "Bs13A_Move_Down" : "Bs13A_Move_Advance";
    bs13_anim_then(d, start, .65f, loop);
}

/* Accelerates towards the goal on the allowed axes; 1 once both are reached (CheckEndMoveY / Z). */
static inline int bs13_move(BossBs05 *b, float dt) {
    Bs13Data *d = &b->d13;
    float *pos[2] = {&b->y, &b->z};
    int done = 1;
    for (int axis = 0; axis < 2; axis++) {
        float *v = axis ? &d->vz : &d->vy;
        if (!d->allow[axis]) { *v = 0; continue; }
        const float gap = d->goal[axis] - *pos[axis];
        const float dir = gap > 0 ? 1.0f : -1.0f;
        *v = dir * fminf(d->speed, fabsf(*v) + d->accel * dt);
        const float step = *v * dt;
        if (fabsf(step) >= fabsf(gap)) {
            *pos[axis] = d->goal[axis];
            *v = 0;
            d->allow[axis] = 0;
        } else {
            *pos[axis] += step;
            done = 0;
        }
    }
    return done;
}

static inline void bs13_goal(Bs13Data *d, float y, float z, float speed, float accel) {
    d->goal[0] = y;
    d->goal[1] = z;
    d->speed = speed;
    d->accel = accel;
}

/* SetStartType(3): RandSelectStartType, never three times the same. */
static inline int bs13_rand_start(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    int type = (int)bs13_rand(b, 2);
    if (type == d->old_start[0] && d->old_start[0] == d->old_start[1]) type = !type;
    return type;
}

static inline void bs13_set_start(BossBs05 *b, int type) {
    Bs13Data *d = &b->d13;
    d->start_type = type == 3 ? bs13_rand_start(b) : type;
    d->old_start[1] = d->old_start[0];
    d->old_start[0] = d->start_type;
}

static inline float bs13_side_y(const Bs13Data *d, int start) {
    return start == 0 ? d->limits[0] : start == 1 ? d->limits[1] : d->center_y;
}

/* The attack facing of a start side (CheckTurn): from the left wall facing right. */
static inline int bs13_attack_facing(const Bs13Data *d) { return d->start_type == 0 ? 1 : d->start_type == 1 ? -1 : 0; }

static inline void bs13_attack(BossBs05 *b, int step);

/* GotoStateSepAbsorb / GotoStateSepAbsorbRotation: turn towards the goal if needed, move, turn to attack. */
static inline void bs13_standby(BossBs05 *b, int attack) {
    Bs13Data *d = &b->d13;
    d->attack_step = attack;
    d->allow[0] = fabsf(d->goal[0] - b->y) >= 50;
    d->allow[1] = fabsf(d->goal[1] - b->z) >= 50;
    const int toward = d->goal[0] > b->y ? 1 : -1;
    if (d->allow[0] && toward != b->facing) {
        bs13_turn(b, BS13_C_STANDBY);
        return;
    }
    if (!d->allow[0] && !d->allow[1]) {
        const int face = bs13_attack_facing(d);
        if (face && face != b->facing) bs13_turn(b, attack);
        else bs13_attack(b, attack);
        return;
    }
    bs05_state(b, BS13_C_STANDBY);
    bs13_se(d, "bs13_move_start");
    d->vy = d->vz = 0;
    d->vz = d->allow[1] ? (d->goal[1] > b->z ? 2 : -2) : 0;
    bs13_move_anim(d);
}

/* GotoNextAction. */
static inline void bs13_next_action(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    if (d->table_len <= 0) {
        const int type = d->table_type;
        memcpy(d->table, bs13_cloud_tables[type], sizeof(d->table));
        d->table_len = bs13_cloud_table_len[type];
    }
    d->action = d->table[0];
    memmove(d->table, d->table + 1, sizeof(d->table) - sizeof(d->table[0]));
    d->table_len--;
    const float ground_z = d->ground + BS13_RADIUS + 10, air_z = d->ground + 640;
    switch (d->action) {
    case 0: case 1: case 2:
        bs13_set_start(b, d->action == 2 ? 3 : d->action);
        bs13_goal(d, bs13_side_y(d, d->start_type), ground_z, 800, 4000);  /* MoveSpeedDefault / AccelRateDefault */
        bs13_standby(b, BS13_C_G_SEP);
        break;
    case 3:
        bs13_set_start(b, 3);
        bs13_goal(d, bs13_side_y(d, d->start_type), air_z, 800, 4000);
        bs13_standby(b, BS13_C_A_SIGN);
        break;
    default:
        bs13_set_start(b, 2);
        bs13_goal(d, d->center_y, d->ground + 768 - BS13_RADIUS * 2.75f, 800, 4000);  /* SepAbsorbRotationLocation */
        bs13_standby(b, BS13_C_R_SIGN);
        break;
    }
}

static inline void bs13_stay(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    bs05_state(b, BS13_C_STAY);
    d->vy = d->vz = 0;
    bs13_anim(d, "Bs13A_Stay", 1);
}

static inline const char *bs13_size_clip(const Bs13Data *d, const char *five, const char *one) {
    return d->barrier >= 2 ? five : one;
}

/* The attack states' BeginState. */
static inline void bs13_attack(BossBs05 *b, int step) {
    Bs13Data *d = &b->d13;
    bs05_state(b, step);
    d->step = 0;
    d->vy = d->vz = 0;
    switch (step) {
    case BS13_C_G_SEP:  /* StateGroStagSepAbsorbAttackSeparation */
        d->sep_idx = d->sep_count = 0;
        d->ground_volley_clean = 1;
        d->emission = 1;
        bs13_anim_then(d, "Bs13A_SeparationStart_Ground", .9333f, "Bs13A_Separation_Ground5");
        break;
    case BS13_C_A_SIGN:  /* StateAirMoveSepAbsorbSignSeparation */
        d->floor_allow_down = 0;
        bs13_floor_type(b, b->facing < 0 ? 1 : 0);
        d->emission = 1;
        bs13_anim(d, "Bs13A_Stay", 1);
        break;
    case BS13_C_R_SIGN:  /* StateSepAbsorbRotationSignSeparation */
        bs13_floor_type(b, 6);
        d->emission = 1;
        bs13_anim(d, "Bs13A_Stay", 1);
        break;
    default: break;
    }
}

/* XelSeparationGroStag: one xel at the next pattern height, the barrier from SepAbsorbBarrierStateTblA. */
static inline void bs13_ground_separation(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    bs13_set_barrier(b, bs13_barrier_a[d->sep_count]);
    d->sep_count++;
    const int pattern = bs13_pattern_a[d->sep_idx++];
    const float z = d->ground + 384 - 64 * pattern;
    bs13_sign(b);
    bs13_xel(d, BS13_XEL_SEP, b->y + b->facing * BS13_RADIUS, z, (float)b->facing, 0, 0);
}

/* XelAbsorbGroStag: back from the far wall, the barrier up again. */
static inline void bs13_ground_absorb(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    d->sep_count--;
    bs13_set_barrier(b, bs13_barrier_a[d->sep_count]);
    d->sep_idx--;
    const int pattern = bs13_pattern_a[d->sep_idx];
    const float z = d->ground + 384 - 64 * pattern;
    bs13_xel(d, BS13_XEL_ABSORB, b->facing > 0 ? d->walls[1] : d->walls[0], z, (float)-b->facing, 0,
             BS13_RADIUS + 50);
    bs13_se(d, "bs13_xel_wall");
}

/* CheckDistanceChangeBarrierState / CheckAngleChangeBarrierState. */
static inline void bs13_barrier_distance(BossBs05 *b, int down) {
    Bs13Data *d = &b->d13;
    const float span = (d->limits[1] - d->limits[0]) / 5;
    if (fabsf(d->last_barrier - b->y) < span) return;
    bs13_set_barrier(b, d->barrier + (down ? -1 : 1));
    d->last_barrier += span * b->facing;
}

static inline void bs13_barrier_angle(BossBs05 *b, int down) {
    Bs13Data *d = &b->d13;
    if (fabsf(d->last_barrier_angle - d->angle) < 72) return;
    bs13_set_barrier(b, d->barrier + (down ? -1 : 1));
    d->last_barrier_angle += 72 * d->angle_dir;
}

static inline void bs13_rotation_dir(float angle, float out[2]) {
    const float a = angle * .017453293f;
    out[0] = sinf(a);
    out[1] = -cosf(a);
}

/* The xels' flight: SEP / FALL / LOB to a wall or the floor, ABSORB into the cloud. */
static inline void bs13_xels_update(BossBs05 *b, Player *p, float dt) {
    Bs13Data *d = &b->d13;
    float pb[4];
    player_box(p, pb);
    const int can_hit = p->dead_time <= 0 && player_vulnerable(p);
    for (int k = 0; k < BS13_XELS; k++) {
        Bs13Xel *x = &d->xels[k];
        if (!x->kind) continue;
        if (x->kind == BS13_XEL_LOB) {
            x->vz = fmaxf(-BS13_LOB_TERMINAL, x->vz - BS13_LOB_GRAVITY * dt);
            x->y += x->dir[0] * dt;
            x->z += x->vz * dt;
        } else {
            x->speed = x->kind == BS13_XEL_BEAM ? 1000.0f : fminf(BS13_XEL_SPEED, x->speed + BS13_XEL_ACCEL * dt);
            if (x->kind == BS13_XEL_ABSORB) {
                const float ty = d->center[1] - x->y, tz = d->center[2] - x->z, dist = sqrtf(ty * ty + tz * tz);
                if (dist <= x->offset && dist > 1) x->dir[0] = ty / dist, x->dir[1] = tz / dist;  /* incorporated */
                if (dist <= 40 || (dist <= x->offset && dist <= x->speed * dt)) { x->kind = 0; continue; }
            }
            x->y += x->dir[0] * x->speed * dt;
            x->z += x->dir[1] * x->speed * dt;
        }
        if (x->kind != BS13_XEL_ABSORB) {
            const int wall = x->y <= d->walls[0] || x->y >= d->walls[1];
            const int floor = x->z <= bs13_floor_at(d, x->y) && x->dir[1] <= 0 && (x->kind != BS13_XEL_LOB || x->vz < 0);
            if (wall || floor || x->z >= d->ceil) {  /* CreatePermeateEffect */
                bs13_fx(d, "bs13_permeate", b->plane_x, x->y, x->z);
                if (wall) bs13_se(d, "bs13_xel_wall");
                x->kind = 0;
                continue;
            }
        } else if (x->y < d->walls[0] - 400 || x->y > d->walls[1] + 400) {
            x->kind = 0;
            continue;
        }
        const int beam = x->kind == BS13_XEL_BEAM;
        const float ry = beam ? (x->dir[1] ? 100 : BS13_BEAM_WIDTH) : BS13_XEL_RADIUS;
        const float rz = beam ? (x->dir[1] ? BS13_BEAM_WIDTH : 100) : BS13_XEL_RADIUS;
        if (can_hit && pb[0] < x->y + ry && pb[2] > x->y - ry && pb[1] < x->z + rz && pb[3] > x->z - rz) {
            const int before = p->health;
            player_hurt_combat(p, x->damage ? x->damage : BS13_XEL_DAMAGE, x->y);
            if (p->health < before) d->ground_volley_clean = 0;
            player_box(p, pb);
        }
    }
}

static inline int bs13_cloud_hittable(const BossBs05 *b) {
    return b->trinity && b->d13.phase == BS13_PHASE_CLOUD && b->state != BS05_INTRO && b->state != BS05_IDLE &&
           b->state != BS05_DYING && b->state != BS05_DEAD;
}

static inline void bs13_cloud_box(const BossBs05 *b, float box[4]) {
    const Bs13Data *d = &b->d13;
    const float scale = bs13_barrier_scale[d->barrier], r = BS13_RADIUS * scale, h = BS13_CLOUD_HALF_HEIGHT * scale;
    box[0] = d->center[1] - r;
    box[1] = d->center[2] - h;
    box[2] = d->center[1] + r;
    box[3] = d->center[2] + h;
}

/* TakeDamage into WeakenAccumulationDamage; WeakenThreshold (or the remaining Health) weakens it. */
static inline void bs13_damage(BossBs05 *b, float amount, int health) {
    Bs13Data *d = &b->d13;
    b->flash = .08f;
    if (d->weak) return;
    b->weaken += amount;
    if (b->weaken >= BS13_WEAKEN || b->weaken >= (float)health) {
        b->weaken = fminf(b->weaken, fminf(BS13_WEAKEN, (float)health));
        d->weak = 1;
        b->weak_t = 0;
        d->heal_t = BS13_HEAL_DELAY;
    }
}

static inline void bs13_reflect(Bs13Data *d, float y, float z) {
    if (d->reflect_count >= 4) return;
    d->reflect_pos[d->reflect_count][0] = y;
    d->reflect_pos[d->reflect_count++][1] = z;
}


static inline void bs13_cloud_shots(BossBs05 *b, Player *p, const float box[4], int health) {
    Bs13Data *d = &b->d13;
    const int shield = d->barrier > 1;
    if (!shield) player_add_ray_boss_target(p, PLAYER_TARGET_BOSS, box);
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &p->shots[index];
        if (!player_shot_can_contact(shot) || shot->refracted) continue;
        if (shot->kind != SHOT_BUSTER && (!shield || shot->kind == SHOT_STICKY)) {
            const int damage = player_shot_boss_cylinder(p, index, box, d->center[0], 20);
            if (damage && !shield) bs13_damage(b, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS13, p, shot)), health);
            continue;
        }
        if (player_shot_inert(shot) || (b->shot_hits >> index & 1u)) continue;
        const float extent = shot->kind == SHOT_BUSTER ? shot->collision_extent : 20;
        const float t = player_shot_padded_box_entry(shot, box, extent);
        if (t >= 1) continue;
        const float y = shot->previous_y + t * (shot->pos[1] - shot->previous_y);
        const float z = shot->previous_z + t * (shot->pos[2] - shot->previous_z);
        if (shield) {
            const float end_y = shot->pos[1], end_z = shot->pos[2];
            shot->pos[1] = y;
            shot->pos[2] = z;
            if (player_shot_shield(p, index, d->center[1])) bs13_reflect(d, y, z);
            else {
                shot->pos[1] = end_y;
                shot->pos[2] = end_z;
            }
        } else {
            if (shot->powered) b->shot_hits |= UINT64_C(1) << index;
            player_shot_impact(p, index, y, z);
            bs13_damage(b, boss_scaled_damage(player_shot_damage(shot), boss_shot_rate(&BOSS_RATES_BS13, p, shot)), health);
        }
    }
    float attack[4];
    if (p->attack.boss_hit || !player_attack_box(p, attack) || attack[0] > box[2] || attack[2] < box[0] ||
        attack[1] > box[3] || attack[3] < box[1]) return;
    /* ProcessShield returns false for bZoneHit: no damage, reflection or registered strike. */
    if (shield && player_attack_zone(p)) return;
    p->attack.boss_hit = 1;
    if (!shield) {
        bs13_damage(b, boss_scaled_damage(player_attack_damage(p), boss_attack_rate(&BOSS_RATES_BS13, p)), health);
        player_boss_attack_struck(p, PLAYER_TARGET_BOSS, box);
        if (!d->weak) player_ray_tackle_bump(p);
    } else player_tackle_bump(p);
}

static inline void bs13_clear_shots(BossBs05 *b, const Player *p) {
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++)
        if (!p->shots[index].active) b->shot_hits &= ~(UINT64_C(1) << index);
}

static inline int bs13_dash_active(const Player *p) {
    return p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE;
}

static inline void bs13_absorb_at(BossBs05 *b, const float at[3]) {
    memcpy(b->absorb_pos, at, sizeof(b->absorb_pos));
    b->slow_delay = .01f;
    b->slow_speed = 0;
    memcpy(b->xel_pos, at, sizeof(b->xel_pos));
    b->xel_life = 3;
    b->xel_speed = 0;
}

/* The existing head and cloud absorption envelope. */
static inline int bs13_absorb_box(BossBs05 *b, Player *p, const float box[4]) {
    if (p->dead_time > 0 || !bs13_dash_active(p)) return 0;
    float pb[4];
    player_box(p, pb);
    if (pb[1] >= box[3] || pb[3] <= box[1] || pb[0] >= box[2] + 200 || pb[2] <= box[0] - 200)
        return 0;
    const float at[3] = {b->plane_x, (box[0] + box[2]) * .5f, (box[1] + box[3]) * .5f};
    bs13_absorb_at(b, at);
    return 1;
}

/* BossDyingWait in game seconds: Beck's reference video cuts to the tunnel about .2 s of real time after the hit. */
#define BS13_SEED_SLOW .04f

/* SetGameSpeed(.2), Sleep(.5): StateDead. */
static inline void bs13_death_slow(BossBs05 *b) {
    b->slow_delay = 0;
    b->slow_t = .5f;
    b->slow_speed = .2f;
}

/* The cloud's death (StateDead): its death effect at 'Core', the demo core, the floor back and the slow motion, which
   the absorbed xels end early when they reach Beck. */
static inline void bs13_cloud_dies(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    d->phase = BS13_PHASE_CLOUD_DEAD;
    d->phase_t = 0;
    d->emission = 0;
    d->weak = 0;
    b->weaken = 0;
    for (int k = 0; k < BS13_XELS; k++) d->xels[k].kind = 0;  /* AllDeleteXel */
    bs13_floor_type(b, 18);
    bs13_fx(d, "bs13_death_first", b->plane_x, d->core[1], d->core[2]);
    memcpy(d->core_from, d->core, sizeof(d->core_from));
    memcpy(d->demo_core_center, d->core, sizeof(d->demo_core_center));
    d->core_stage = BS13_DEMO_CORE_WAIT;
    bs13_se(d, "bs13_out");
    bs13_death_slow(b);
    bs05_state(b, BS13_C_STAY);
}

/* ---- the worm ---- */
/* Bs13B_Main1's spine runs up its local Z (spine1 at 84 .. spine5_head at about (-61, 200, 590)); the skeleton pawn
   rolls it along its motion (UpdateRotation: CalcRotation(Velocity)). Port: the worm rises out of the floor, crawls
   from wall to wall and sinks back; wy / wz is its root, wdir the spine's direction. */
#define BS13_WORM_SINK 760.0f      /* root depth under the floor while hidden */
#define BS13_WORM_RISE 700.0f
#define BS13_WORM_DIVE 900.0f
#define BS13_WORM_CRAWL_Z 120.0f   /* the head's height over the floor in the beam's low leg */
#define BS13_WORM_HEAD_Y 200.0f    /* spine5_head in front of the root, standing and crawling */
#define BS13_WORM_START_Y 34.0f    /* StateGroundMoveStandby: the root's distance from the wall */
#define BS13_WORM_FALL_WAIT .3f    /* StartFallWaitTime / StartFallStayTime */
#define BS13_WORM_GRAVITY 1800.0f
#define BS13_WORM_TERMINAL 1300.0f
#define BS13_WORM_STAND 300.0f     /* standing: the root this deep (the head and two segments out, as in the video) */
#define BS13_WORM_ALL ((1u << BS13_SEGMENTS) - 1)

static inline void bs13_worm_segments(Bs13Data *d, unsigned mask) {
    d->segments = (int)mask;
    memset(d->seg_weaken, 0, sizeof(d->seg_weaken));
    memset(d->seg_weak, 0, sizeof(d->seg_weak));
    memset(d->seg_heal, 0, sizeof(d->seg_heal));
    memset(d->seg_flash, 0, sizeof(d->seg_flash));
    d->seg_absorbed = d->seg_detached = d->rush_absorbed = 0;
    d->wfall = d->head_free = d->turn_due = 0;
    d->worm_harmless = 0;
}

static inline int bs13_alive_segments(const Bs13Data *d) {
    int n = 0;
    for (int k = 0; k < BS13_SEGMENTS; k++) n += (d->segments >> k) & 1;
    return n;
}

/* The worm clips' size number: Move{n}_M / _H with n = 1 + the segments left (Main has 2..5). */
static inline int bs13_worm_size(const Bs13Data *d) { return 1 + bs13_alive_segments(d); }

static inline void bs13_worm_anim(Bs13Data *d, const char *main, const char *head, int loop) {
    d->wmain = main;
    d->whead = head;
    d->wmain_t = d->whead_t = 0;
    d->wmain_loop = d->whead_loop = loop;
}

static inline void bs13_worm_move_anim(Bs13Data *d) {
    static char main[32], head[32];
    const int n = bs13_worm_size(d);
    snprintf(main, sizeof(main), "Bs13B_Move%d_M", n < 2 ? 2 : n);
    snprintf(head, sizeof(head), "H_Bs13B_Move%d_H", n);
    bs13_worm_anim(d, main, head, 1);
    d->wfoot = "F_Bs13B_Move5_F";
}

static inline void bs13_worm_turn_anim(Bs13Data *d, int out) {
    static const char *const main[][4] = {
        {"Bs13B_Move2_M", "Bs13B_TurnIn2_M", "Bs13B_TurnIn3_M", "Bs13B_TurnIn4_M"},
        {"Bs13B_Move2_M", "Bs13B_TurnOut2_M", "Bs13B_TurnOut3_M", "Bs13B_TurnOut4_M"}};
    static const char *const head[][4] = {
        {"H_Bs13B_TurnIn1_H", "H_Bs13B_TurnIn2_H", "H_Bs13B_TurnIn3_H", "H_Bs13B_TurnIn4_H"},
        {"H_Bs13B_TurnOut1_H", "H_Bs13B_TurnOut2_H", "H_Bs13B_TurnOut3_H", "H_Bs13B_TurnOut4_H"}};
    const int i = bs13_worm_size(d) - 1;
    if (i > 3) return;
    d->worm_turn = out + 1;
    bs13_worm_anim(d, main[out][i], head[out][i], 0);
    d->wfoot = "F_Bs13B_Turn_F";
    d->wfoot_t = 0;
}

/* GeldBody's ChangeAnimActionState(7), or the head alone (12): numbered by the size before the loss. */
static inline void bs13_worm_fall_anim(Bs13Data *d, int size) {
    static const char *const main[] = {"Bs13B_Move2_M", "Bs13B_Fall3_M", "Bs13B_Fall4_M", "Bs13B_Fall5_M"};
    static const char *const head[] = {"H_Bs13B_Fall1_H", "H_Bs13B_Fall3_H", "H_Bs13B_Fall4_H", "H_Bs13B_Fall5_H"};
    const int i = d->segments ? size - 2 : 0;
    bs13_worm_anim(d, main[i], head[i], 0);
}

static inline void bs13_worm_stand_anim(Bs13Data *d) {
    bs13_worm_anim(d, "Bs13B_Stay5_M", "H_Bs13B_Stay5_H", 1);
    d->wfoot = "F_Bs13B_Stay5_F";
}

/* The worm model: X = Y x Z, Y towards its FaceLR standing (up crawling), Z along wdir; the root at (wy, wz). */
static inline void bs13_worm_model(const BossBs05 *b, float m[12]) {
    const Bs13Data *d = &b->d13;
    const float zy = d->wdir[0], zz = d->wdir[1], f = d->wfacing > 0 ? 1.0f : -1.0f;
    const float s = (d->wstate == BS13_W_MOVE && d->segments) || zz > .5f ? -f : f;
    const float yy = -zz * s, yz = zy * s;
    const float out[12] = {yy * zz - yz * zy, 0, 0, 0, yy, yz, 0, zy, zz, b->plane_x, d->wy, d->wz};
    memcpy(m, out, sizeof(out));
}

static inline void bs13_worm_anchor(BossBs05 *b, float y, float z) {
    Bs13Data *d = &b->d13;
    float m[12];
    bs13_worm_model(b, m);
    d->wy = y - (200 * m[4] + 590 * m[7]);
    d->wz = z - (200 * m[5] + 590 * m[8]);
}

static const float bs13_worm_spine[5][3] = {{0, 0, 84}, {0, 0, 230}, {0, 0, 360}, {0, 0, 500}, {-61, 200, 590}};

/* Spine socket k (spine1..4, spine5_head) until the posed model reports them. */
static inline void bs13_worm_socket(const BossBs05 *b, int k, float out[3]) {
    const Bs13Data *d = &b->d13;
    if (d->spine_valid) {
        memcpy(out, d->spine[k], sizeof(float) * 3);
        return;
    }
    float m[12];
    bs13_worm_model(b, m);
    const float *local = bs13_worm_spine[k];
    /* The spraying clips hold the head straight above the root. */
    const float y = k == BS13_SEGMENTS && d->wstate == BS13_W_DIFFUSE && !d->head_free ? 0 : local[1];
    for (int j = 0; j < 3; j++) out[j] = local[0] * m[j] + y * m[3 + j] + local[2] * m[6 + j] + m[9 + j];
}

static inline void bs13_worm_part_center(const BossBs05 *b, int k, float out[3]) {
    const Bs13Data *d = &b->d13;
    if (k < BS13_SEGMENTS && (d->foot_center_valid & (1u << k)))
        memcpy(out, d->foot_center[k], sizeof(d->foot_center[k]));
    else bs13_worm_socket(b, k, out);
}

/* The child's damage shell is an upright cylinder on its animated Center plus world Z 25. */
static inline void bs13_worm_shell_center(const BossBs05 *b, int k, float out[3]) {
    bs13_worm_part_center(b, k, out);
    if (k < BS13_SEGMENTS) out[2] += BS13_SEG_Z;
}

/* A part sticking out of the floor / walls (the rest is inside them). */
static inline int bs13_worm_part_out(const BossBs05 *b, int k) {
    const Bs13Data *d = &b->d13;
    if (d->wstate == BS13_W_IN_WALL) return 0;
    float at[3];
    bs13_worm_shell_center(b, k, at);
    return at[2] > bs13_floor_at(d, at[1]) - 40 && at[1] > d->walls[0] - 40 && at[1] < d->walls[1] + 40;
}

static inline void bs13_worm_box(const BossBs05 *b, int k, float box[4]) {
    float at[3];
    bs13_worm_shell_center(b, k, at);
    const float r = k == BS13_SEGMENTS ? BS13_HEAD_RADIUS : BS13_SEG_RADIUS;
    const float h = k == BS13_SEGMENTS ? BS13_HEAD_RADIUS : BS13_SEG_HALF_HEIGHT;
    box[0] = at[1] - r;
    box[1] = at[2] - h;
    box[2] = at[1] + r;
    box[3] = at[2] + h;
}

static inline void bs13_worm_hit(BossBs05 *b, int target, float amount, int health) {
    Bs13Data *d = &b->d13;
    if (target == 4) {
        bs13_damage(b, amount, health);
        return;
    }
    if (!(d->segments & (1u << target))) return;
    d->seg_flash[target] = BS13_SEG_FLASH;
    if (d->seg_weak[target]) return;
    d->seg_weaken[target] += amount;
    if (d->seg_weaken[target] >= BS13_SEG_WEAKEN) {
        d->seg_weaken[target] = BS13_SEG_WEAKEN;
        d->seg_weak[target] = 1;
        d->seg_heal[target] = BS13_HEAL_DELAY;
    }
}

static inline int bs13_worm_shield(const Bs13Data *d, int k) {
    if (k == BS13_SEGMENTS && d->phase == BS13_PHASE_WORM_DEAD) return 1;
    if (d->wfall == 2 && (k < BS13_SEGMENTS || d->wstate == BS13_W_MOVE))  /* StateFall */
        return !(k == BS13_SEGMENTS ? d->weak : d->seg_weak[k]);
    return k < BS13_SEGMENTS && !d->seg_weak[k] && d->wstate != BS13_W_MOVE && d->wstate != BS13_W_DIFFUSE;
}

static inline const BossRates *bs13_worm_rates(int k) {
    return k == BS13_SEGMENTS ? &BOSS_RATES_BS13_HEAD : &BOSS_RATES_BS13_BODY;
}

/* Single-contact projectiles take the first exposed part along their sweep, not the lowest segment index.
   Area attacks and attached weapon ticks still get one contact per applicable part. */
static inline void bs13_worm_shots(BossBs05 *b, Player *p, const float (*boxes)[4], unsigned parts, int health) {
    if (!parts) return;
    Bs13Data *d = &b->d13;
    for (int k = 0; k <= BS13_SEGMENTS; k++)
        if ((parts & (1u << k)) && !bs13_worm_shield(d, k)) player_add_ray_boss_target(p, PLAYER_TARGET_BOSS + k, boxes[k]);
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &p->shots[index];
        if (!player_shot_can_contact(shot) || shot->refracted) continue;
        float area[4];
        const int area_live = player_shot_area(shot, area);
        if (area_live || player_shot_inert(shot)) {
            for (int k = 0; k <= BS13_SEGMENTS; k++) {
                const unsigned bit = 1u << k;
                if (!(parts & bit)) continue;
                const int shield = bs13_worm_shield(d, k);
                int damage = 0;
                if (shot->kind == SHOT_BLAST) {
                    if (!area_live || shield || (shot->boss_part_hits & bit) ||
                        !player_shot_area_hits_boss_box(shot, area, boxes[k], p->plane_x)) continue;
                    shot->boss_part_hits |= bit;
                    damage = player_shot_damage(shot);
                } else damage = player_shot_boss_part(p, index, boxes[k], 20, PLAYER_TARGET_BOSS + k, !shield);
                if (!shield && damage)
                    bs13_worm_hit(b, k, boss_scaled_damage(damage, boss_shot_rate(bs13_worm_rates(k), p, shot)), health);
            }
            continue;
        }
        const int buster = shot->kind == SHOT_BUSTER;
        if (buster ? (b->shot_hits >> index & 1u) != 0 : shot->boss_hit) continue;
        for (unsigned candidates = parts; candidates;) {
            int target = -1;
            float entry = 1;
            for (int k = 0; k <= BS13_SEGMENTS; k++) {
                if (!(candidates & (1u << k))) continue;
                const float extent = buster ? (k == BS13_SEGMENTS ? 0 : shot->collision_extent) : 20;
                const float t = player_shot_padded_box_entry(shot, boxes[k], extent);
                if (t < entry) entry = t, target = k;
            }
            if (target < 0) break;
            const float *box = boxes[target];
            const float end_y = shot->pos[1], end_z = shot->pos[2];
            const float y = shot->previous_y + entry * (end_y - shot->previous_y);
            const float z = shot->previous_z + entry * (end_z - shot->previous_z);
            int damage;
            if (bs13_worm_shield(d, target) && shot->kind != SHOT_STICKY) {
                shot->pos[1] = y;
                shot->pos[2] = z;
                if (player_shot_shield(p, index, (box[0] + box[2]) * .5f)) {
                    bs13_reflect(d, y, z);
                    break;
                }
                shot->pos[1] = end_y;
                shot->pos[2] = end_z;
                candidates &= ~(1u << target);
                continue;  /* This weapon passed through the shield. */
            }
            if (buster) {
                if (shot->powered) b->shot_hits |= UINT64_C(1) << index;
                player_shot_impact(p, index, y, z);
                damage = player_shot_damage(shot);
            } else damage = player_shot_boss_part(p, index, box, 20, PLAYER_TARGET_BOSS + target, 1);
            if (damage && !bs13_worm_shield(d, target))
                bs13_worm_hit(b, target, boss_scaled_damage(damage, boss_shot_rate(bs13_worm_rates(target), p, shot)), health);
            break;
        }
    }
    float attack[4];
    if (p->attack.boss_hit || !player_attack_box(p, attack)) return;
    for (int k = 0; k <= BS13_SEGMENTS; k++) {
        if (!(parts & (1u << k))) continue;
        const float *box = boxes[k];
        if (attack[0] > box[2] || attack[2] < box[0] || attack[1] > box[3] || attack[3] < box[1]) continue;
        p->attack.boss_hit = 1;
        const int zone = player_attack_zone(p) && (p->character == PLAYER_RAY || p->weapon != PLAYER_WEAPON_PYRO);
        if (!bs13_worm_shield(d, k) || zone) {
            bs13_worm_hit(b, k, boss_scaled_damage(player_attack_damage(p), boss_attack_rate(bs13_worm_rates(k), p)), health);
            player_boss_attack_struck(p, PLAYER_TARGET_BOSS + k, box);
            if (!(k == BS13_SEGMENTS ? d->weak : d->seg_weak[k])) player_ray_tackle_bump(p);
        } else player_tackle_bump(p);
        break;
    }
}

/* Sweep Beck's feet through the shell expanded by his current body bounds, relative to the foot's motion. */
static inline float bs13_worm_dash_entry(const Player *p, const float box[4], float dy, float dz) {
    float pb[4];
    player_box(p, pb);
    const float reach[4] = {box[0] - (pb[2] - p->y), box[1] - (pb[3] - p->z),
                            box[2] - (pb[0] - p->y), box[3] - (pb[1] - p->z)};
    const Shot path = {.previous_y = p->previous_y + dy, .previous_z = p->previous_z + dz, .pos = {0, p->y, p->z}};
    const float t = player_shot_box_entry(&path, reach);
    if (t < 1 || (p->y >= reach[0] && p->y <= reach[2] && p->z >= reach[1] && p->z <= reach[3])) return t;
    return 2;
}

/* GeldBody removes the lost child and its lower chain. Only the child Beck actually touched is absorbed. */
static inline void bs13_worm_lose_segment(BossBs05 *b, int k) {
    Bs13Data *d = &b->d13;
    const unsigned bit = 1u << k, detached = (unsigned)d->segments & (bit - 1);
    float at[3];
    bs13_worm_shell_center(b, k, at);
    bs13_absorb_at(b, at);
    b->absorb_level = enemy_resorption_level(1);
    bs13_fx(d, "bs13_scatter", at[0], at[1], at[2]);
    d->segments &= ~(int)(bit | detached);
    d->seg_absorbed |= bit;
    d->seg_detached |= detached;
    for (int i = 0; i <= k; i++) {
        if (detached & (1u << i)) {
            bs13_worm_part_center(b, i, d->seg_fall_from[i]);
            d->seg_fall_t[i] = 0;
        }
        d->seg_weak[i] = 0;
        d->seg_weaken[i] = d->seg_heal[i] = d->seg_flash[i] = 0;
    }
}

/* World center for the detached foot visual; it no longer participates in combat. */
static inline int bs13_worm_fall_position(const Bs13Data *d, int k, float out[3]) {
    if (!(d->seg_detached & (1u << k)) || d->seg_fall_t[k] >= BS13_SEG_FALL_TIME) return 0;
    memcpy(out, d->seg_fall_from[k], sizeof(d->seg_fall_from[k]));
    const float fall = fmaxf(0, d->seg_fall_t[k] - BS13_SEG_FALL_DELAY);
    out[2] -= .5f * BS13_SEG_FALL_GRAVITY * fall * fall;
    return 1;
}

static inline void bs13_worm_fall_update(Bs13Data *d, float dt) {
    for (int k = 0; k < BS13_SEGMENTS; k++) {
        if (!(d->seg_detached & (1u << k)) || d->seg_fall_t[k] >= BS13_SEG_FALL_TIME) continue;
        const float t = d->seg_fall_t[k] += dt;
        if (t < BS13_SEG_FALL_DELAY) continue;
        const float *from = d->seg_fall_from[k];
        const float fall = fminf(t, BS13_SEG_FALL_TIME) - BS13_SEG_FALL_DELAY;
        const float z = from[2] - .5f * BS13_SEG_FALL_GRAVITY * fall * fall;
        const float floor = bs13_floor_at(d, from[1]);
        if (t < BS13_SEG_FALL_TIME && z > floor) continue;
        d->seg_fall_t[k] = BS13_SEG_FALL_TIME;
        bs13_fx(d, "bs13_scatter", from[0], from[1], fmaxf(z, floor));
    }
}

static inline float bs13_worm_speed(const Bs13Data *d) {
    return BS13_WORM_SPEED + BS13_WORM_SPEED_LOST * (float)(BS13_SEGMENTS - bs13_alive_segments(d));
}

/* The root over the lowest foot left on the ground (CheckAdjustLocation), or where the fall has it. The posed feet
   refine it in bs13_worm_align_floor. */
static inline float bs13_worm_root_z(const Bs13Data *d) {
    if (d->wfall) return d->wfall_z;
    int k = 0;
    while (k < BS13_SEGMENTS - 1 && !(d->segments & (1 << k))) k++;
    return d->ground + BS13_SEG_HALF_HEIGHT - BS13_SEG_Z - bs13_worm_spine[k][2];
}

/* The skeleton pawn stays upright (UpdateRotation only turns its yaw). rush_y is the head's. */
static inline void bs13_worm_rush_pose(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    d->wdir[0] = 0;
    d->wdir[1] = 1;
    bs13_worm_anchor(b, d->rush_y, d->head_free ? d->head_z : 0);
    if (!d->head_free) d->wz = bs13_worm_root_z(d);
}

static inline void bs13_worm_spray_pose(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    if (d->head_free) {
        bs13_worm_rush_pose(b);
        return;
    }
    d->wdir[0] = 0;
    d->wdir[1] = 1;
    d->wy = d->center_y;
    d->wz = bs13_worm_root_z(d);
}

/* GeldBody / NotifyAllBodyBreak: `before` feet until this frame's losses. */
static inline void bs13_worm_feet_lost(BossBs05 *b, int before) {
    Bs13Data *d = &b->d13;
    const int rush = d->wstate == BS13_W_MOVE;
    d->worm_harmless = 1;  /* StartDisableCollision */
    if (!rush && d->wstate != BS13_W_DIFFUSE) return;
    if (d->segments) {
        d->wvel *= .5f;
        if (!d->wfall) {
            d->wfall = 1;
            d->wfall_t = d->wfall_v = 0;
            d->wfall_z = d->wz;
            /* A turn it hadn't finished yet starts over after the landing. */
            d->turn_due = d->worm_turn == 1;
            if (rush) bs13_worm_fall_anim(d, before + 1);
        }
        d->worm_turn = 0;
        return;
    }
    float head[3];
    bs13_worm_socket(b, BS13_SEGMENTS, head);
    d->head_free = 1;
    d->rush_y = head[1];
    d->head_z = head[2];
    d->wvel = d->wfall_v = d->wfall_t = 0;
    d->worm_turn = 0;
    d->wfall = rush ? 2 : 1;
    if (rush) {
        d->turn_due = (d->beck_y - d->rush_y) * d->wfacing < 0;
        bs13_worm_fall_anim(d, before + 1);
        bs13_worm_rush_pose(b);
    }
}

/* StartFall, then PHYS_Falling until a cylinder reaches the ground (CheckLand). 1 on the landing. */
static inline int bs13_worm_fall_step(BossBs05 *b, float dt) {
    Bs13Data *d = &b->d13;
    d->wfall_t += dt;
    if (d->wfall == 1) {
        if (d->wfall_t < BS13_WORM_FALL_WAIT) return 0;
        d->wfall = 2;
    }
    d->wfall_v = fminf(BS13_WORM_TERMINAL, d->wfall_v + BS13_WORM_GRAVITY * dt);
    const float drop = d->wfall_v * dt;
    float bottom = d->head_z - BS13_HEAD_RADIUS;
    if (!d->head_free) {
        int k = 0;
        float at[3];
        while (k < BS13_SEGMENTS - 1 && !(d->segments & (1 << k))) k++;
        bs13_worm_shell_center(b, k, at);
        bottom = at[2] - BS13_SEG_HALF_HEIGHT;
    }
    const int landed = bottom - drop <= d->ground;
    if (d->head_free) d->head_z = landed ? d->ground + BS13_HEAD_RADIUS : d->head_z - drop;
    else d->wfall_z -= drop;
    if (landed) {
        d->wfall = 0;
        bs13_se(d, "bs13b_drop");
    }
    return landed;
}

static inline void bs13_worm_state(BossBs05 *b, int state) {
    Bs13Data *d = &b->d13;
    d->wstate = state;
    d->wstate_t = 0;
    d->worm_turn = 0;
    d->wsplash = 0;
    switch (state) {
    case BS13_W_STAY: bs13_worm_stand_anim(d); break;
    case BS13_W_DIFFUSE:
        d->wfoot = "F_BS13B_Spraying_F";
        d->lobs = 0;
        d->lob_t = 0;
        d->lob_span = .1f;
        bs13_floor_type(b, 4);
        break;
    case BS13_W_STANDUP:
        bs13_worm_anim(d, "Bs13B_Standup_M", "H_Bs13B_Standup_H", 0);
        d->wfoot = "F_Bs13B_Stay5_F";
        bs13_se(d, "bs13b_herald");
        break;
    case BS13_W_COLLAPSE: bs13_floor_type(b, 6); break;
    case BS13_W_MOVE:
        d->wspeed = bs13_worm_speed(d);
        d->wvel = 0;
        bs13_worm_move_anim(d);
        break;
    case BS13_W_DIVE: bs13_worm_move_anim(d); break;
    default: break;
    }
}

/* Out of the floor at y (after the omen), then `after`. */
static inline void bs13_worm_emerge(BossBs05 *b, float y, int facing, int after) {
    Bs13Data *d = &b->d13;
    d->wy = y;
    d->wz = bs13_floor_at(d, y) - BS13_WORM_SINK;
    d->wfacing = facing;
    d->wdir[0] = 0;
    d->wdir[1] = 1;
    d->wafter = after;
    bs13_worm_state(b, BS13_W_EMERGE);
    bs13_worm_stand_anim(d);
    if (after == BS13_W_DIFFUSE || after == BS13_W_COLLAPSE) {
        bs13_worm_anim(d, "BS13B_Spraying_Pose_M", "H_BS13B_Spraying_Pose_H", 0);
        d->wfoot = "F_BS13B_Spraying_F";
    }
    if (after == BS13_W_MOVE) bs13_fx(d, "bs13_emersion_usual_omen", b->plane_x, y, d->ground);
}

/* Back into the floor, then hidden until `next` (a BS13_W_* the IN_WALL timer starts). */
static inline void bs13_worm_dive(BossBs05 *b, int next) {
    b->d13.wnext = next;
    bs13_worm_state(b, BS13_W_DIVE);
}

static inline void bs13_worm_hide(BossBs05 *b, int next, float time) {
    Bs13Data *d = &b->d13;
    d->wnext = next;
    d->wgoal = time;
    d->wstate = BS13_W_IN_WALL;
    d->wstate_t = 0;
    d->spine_valid = d->foot_center_valid = 0;
}

static inline void bs13_worm_select(BossBs05 *b, int health) {
    Bs13Data *d = &b->d13;
    if (health <= BS13_HEALTH / 2 && d->wtable_type < 2) {  /* SetSelectActionPattern: Serious, its first table */
        d->wtable_type = 2;
        d->wtable_len = 0;
    }
    if (d->wtable_len <= 0) {
        memcpy(d->wtable, bs13_worm_tables[d->wtable_type], sizeof(d->wtable));
        d->wtable_len = bs13_worm_table_len[d->wtable_type];
        if (d->wtable_type == 0) d->wtable_type = 1;
        else if (d->wtable_type == 2) d->wtable_type = 3;
    }
    d->waction = d->wtable[0];
    memmove(d->wtable, d->wtable + 1, sizeof(d->wtable) - sizeof(d->wtable[0]));
    d->wtable_len--;
}

static inline int bs13_worm_choose(BossBs05 *b, int health) {
    Bs13Data *d = &b->d13;
    if (d->phase == BS13_PHASE_WORM_DEAD) return BS13_W_COLLAPSE;  /* GotoNextAction with bIsDead */
    bs13_worm_select(b, health);
    const int a = d->waction;
    d->wstart = a == 0 || a == 4 ? 0 : a == 1 || a == 5 ? 1 : (int)bs13_rand(b, 2);
    return a <= 2 ? BS13_W_MOVE : a == 3 ? BS13_W_DIFFUSE : BS13_W_STANDUP;
}

/* The hidden worm's next appearance. */
static inline void bs13_worm_appear(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    switch (d->wnext) {
    case BS13_W_MOVE: {
        const int face = d->wstart ? -1 : 1;
        bs13_worm_segments(d, BS13_WORM_ALL);
        const float root = d->walls[d->wstart] + face * BS13_WORM_START_Y;
        d->rush_y = root + face * BS13_WORM_HEAD_Y;
        bs13_worm_emerge(b, root, face, BS13_W_MOVE);
        break;
    }
    case BS13_W_DIFFUSE:
    case BS13_W_COLLAPSE:
        bs13_worm_segments(d, BS13_WORM_ALL & ~3u);
        bs13_worm_emerge(b, d->center_y, 1, d->wnext);
        break;
    case BS13_W_STANDUP: {
        bs13_worm_segments(d, 0);
        bs13_floor_type(b, d->wstart ? 13 : 8);
        d->wfacing = d->wstart ? -1 : 1;
        d->wdir[0] = 0;
        d->wdir[1] = -1;
        bs13_worm_state(b, BS13_W_STANDUP);
        bs13_worm_anchor(b, d->walls[d->wstart] - d->wfacing * 2 * BS13_HEAD_RADIUS, d->ceil - 260);
        bs13_fx_surface(d, "bs13_emersion_omen", b->plane_x, d->walls[d->wstart], d->ceil - 260, 1, d->wfacing);
        break;
    }
    default: break;
    }
}

/* A random pick that never comes up three times running (SelectDiffuseRadiationTblType, SelectVelocityType). */
static inline int bs13_pick(BossBs05 *b, int count, int old[2]) {
    int pick = (int)bs13_rand(b, (unsigned)count);
    if (pick == old[0] && pick == old[1]) pick = (pick + 1 + (int)bs13_rand(b, (unsigned)count - 1)) % count;
    old[1] = old[0];
    old[0] = pick;
    return pick;
}

/* XelDiffuseRadiation: one xel thrown towards Beck's side. OustTbl moves from near to far and back, ManeuverTbl the
   other way round, eight shots each; both rest a second twice. Returns 0 after the round's last shot. */
static inline int bs13_worm_spray(BossBs05 *b) {
    static const uint8_t patterns[2][5] = {{2, 1, 0, 1, 2}, {0, 1, 2, 1, 0}}, rests[2][2] = {{15, 31}, {15, 23}};
    static const struct { int count; float vz, vy[4]; } throws[3] = {
        {3, 1600, {1600, 950, 800}}, {2, 1800, {500, 400}}, {4, 2000, {275, 200, 125, 50}}};
    Bs13Data *d = &b->d13;
    if (d->weak && (d->lob_idx & 1)) return ++d->lob_idx < BS13_SPRAY_SHOTS;  /* a weakened head skips every other one */
    const int feet = bs13_alive_segments(d);
    int pattern = patterns[d->lob_table][d->lob_idx / 8];
    if (!feet) pattern = 2;
    else if (feet == 1 && pattern == 0) pattern = 1;
    const float vy = throws[pattern].vy[bs13_pick(b, throws[pattern].count, d->lob_velocity)];
    float head[3];
    bs13_worm_socket(b, BS13_SEGMENTS, head);
    Bs13Xel *x = bs13_xel(d, BS13_XEL_LOB, head[1], head[2], d->beck_y < head[1] ? -vy : vy, 0, 0);
    if (x) {
        x->vz = throws[pattern].vz;
        x->damage = d->weak ? 1 : BS13_XEL_DAMAGE;
    }
    bs13_se(d, "bs13b_discharge");
    d->lob_span = d->lob_idx == rests[d->lob_table][0] || d->lob_idx == rests[d->lob_table][1] ? 1.0f : .1f;
    return ++d->lob_idx < BS13_SPRAY_SHOTS;
}

static inline void bs13_worm_spray_round(BossBs05 *b, float wait) {
    Bs13Data *d = &b->d13;
    d->lob_table = bs13_pick(b, 2, d->lob_old);
    d->lob_idx = 0;
    d->lob_t = wait;
}

/* During each leg, the safe staircase crosses the arena one block at a time. */
static inline int bs13_worm_sweep(BossBs05 *b, float t) {
    Bs13Data *d = &b->d13;
    const float down = 3.5f, across = 6.5f, up = 4.0f;
    const int leg = t < down ? 0 : t < down + across ? 1 : 2;
    const float u = fminf(1, leg == 0 ? t / down : leg == 1 ? (t - down) / across : (t - down - across) / up);
    const int face = d->wstart ? -1 : 1;
    const float y0 = d->walls[d->wstart] + face * 150, y1 = d->walls[!d->wstart] - face * 150;
    const float low = d->ground + BS13_WORM_CRAWL_Z, high = d->ceil - 260;
    const float y = leg == 0 ? y0 : leg == 1 ? y0 + (y1 - y0) * u : y1;
    const float z = leg == 0 ? high + (low - high) * u : leg == 1 ? low : low + (high - low) * u;
    d->wfacing = leg == 2 ? -face : face;
    d->wdir[0] = leg == 1 ? (float)face : 0;
    d->wdir[1] = leg == 0 ? -1 : leg == 2 ? 1 : 0;
    d->beam_dir[0] = leg == 1 ? 0 : (float)d->wfacing;
    d->beam_dir[1] = leg == 1 ? 1 : 0;
    d->beam = u >= .40f && u < .57f ? 0 : 2;
    bs13_worm_anchor(b, y, z);
    while (d->beam_step < leg * 3 + (int)(u * 3)) {
        const int change = d->beam_step++, part = change % 3, from_start = d->wstart ? 6 - part : part;
        const int from_end = 6 - from_start;
        const int lower = change < 3 || change >= 6 ? from_start : from_end;
        bs13_floor_move(d, lower, 0, BS13_FLOOR_SINK, 0, 0);
        if (change < 6) bs13_floor_move(d, 6 - lower, bs13_stairs[part], BS13_FLOOR_RISE, 0, 0);
    }
    return t >= down + across + up;
}

/* XelConvergenceRadiation launches independent shells. Earlier shots keep their height
   as the head descends and continue travelling through the pauses between volleys. */
static inline void bs13_beam_fire(BossBs05 *b, float dt) {
    Bs13Data *d = &b->d13;
    if (d->beam != 2) {
        d->beam_next += d->beam_next & 1u; /* never pair across a pause */
        d->beam_wait = 0;
        return;
    }
    float head[3];
    bs13_worm_socket(b, 4, head);
    const float dy = d->beam_dir[0], dz = d->beam_dir[1];
    while (d->beam_wait < dt - 1e-6f) {
        const float offset = 100.0f + 1000.0f * (dt - d->beam_wait);
        Bs13Xel *shot = bs13_xel(d, BS13_XEL_BEAM, head[1] + dy * offset, head[2] + dz * offset, dy, dz, 0);
        if (shot) shot->beam_id = d->beam_next++;
        d->beam_wait += .05f;
    }
    d->beam_wait = fmaxf(0, d->beam_wait - dt);
}

/* One additive core per collision shell. Standard shares only the wider fringe
   of consecutive shots from the same burst, even when the slot pool wraps. */
static inline uint32_t bs13_beam_fx(const BossBs05 *b, FxVertex *out, uint32_t capacity, FxDraw *draw,
                                    int atlas, int hq) {
    const Bs13Data *d = &b->d13;
    if (!b->trinity || (d->phase != BS13_PHASE_WORM && d->phase != BS13_PHASE_WORM_DEAD)) return 0;
    const Bs13Xel *by_id[BS13_XELS] = {0};
    unsigned count = 0;
    for (int k = 0; k < BS13_XELS; k++) {
        const Bs13Xel *x = &d->xels[k];
        if (x->kind != BS13_XEL_BEAM) continue;
        by_id[x->beam_id % BS13_XELS] = x;
        count++;
    }
    if (!count || capacity < count * (atlas < 0 ? 6 : 12)) return 0;
    const unsigned tick = (unsigned)(b->fight_t * (hq ? 30 : 15));
    const unsigned mask = hq ? 15 : 7;
    uint32_t used = 0;
    if (atlas >= 0) {
        for (int k = 0; k < BS13_XELS; k++) {
            const Bs13Xel *x = &d->xels[k];
            if (x->kind != BS13_XEL_BEAM) continue;
            float y = x->y, z = x->z;
            const unsigned mate_id = x->beam_id ^ 1u;
            const Bs13Xel *mate = by_id[mate_id % BS13_XELS];
            if (!hq && mate && mate->beam_id == mate_id && mate->dir[0] == x->dir[0] && mate->dir[1] == x->dir[1] &&
                fabsf(mate->y - y) <= 65 && fabsf(mate->z - z) <= 65) {
                if (x->beam_id & 1u) continue;
                y = .5f * (y + mate->y);
                z = .5f * (z + mate->z);
            }
            bs13_beam_quad(out + used, b->plane_x, y, z, hq ? 148 : 142, (tick + x->beam_id * 5) & mask, hq, 0);
            used += 6;
        }
        *draw++ = (FxDraw){.texture = atlas, .blend = FX_BLEND_TRANSLUCENT, .count = used};
    }
    *draw = (FxDraw){.texture = atlas, .blend = FX_BLEND_ADDITIVE, .first = used, .count = count * 6};
    for (int k = 0; k < BS13_XELS; k++) {
        const Bs13Xel *x = &d->xels[k];
        if (x->kind != BS13_XEL_BEAM) continue;
        bs13_beam_quad(out + used, b->plane_x - 2, x->y, x->z, atlas < 0 ? 36 : 88,
                       (tick + x->beam_id * 3) & mask, hq, 1);
        if (atlas < 0) for (int i = 0; i < 6; i++) {
            out[used + i].color[1] = 4;
            out[used + i].color[2] = 32;
        }
        used += 6;
    }
    return used;
}

/* CheckHitWall: bs13_penetrate once per part and state where it breaks through the floor or a wall, larger for the
   head. Sinking with its feet after the spray makes none. */
static inline void bs13_worm_splashes(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    const int rising = d->wstate == BS13_W_EMERGE, rush = d->wstate == BS13_W_MOVE && !d->worm_turn;
    const int sinking = d->wstate == BS13_W_DIVE && d->head_free;
    const int beam_in = d->wstate == BS13_W_STANDUP, beam_out = d->wstate == BS13_W_BEAM_OUT;
    if (!rising && !rush && !sinking && !beam_in && !beam_out) return;
    /* The wall ahead; behind her while she comes out of it for the beam. */
    const int right = beam_out ? !d->wstart : beam_in ? d->wstart : d->wfacing > 0;
    const float wall = d->walls[right], to = beam_in == right ? -1 : 1;
    for (int k = 0; k <= BS13_SEGMENTS; k++) {
        const unsigned bit = 1u << k;
        const int head = k == BS13_SEGMENTS;
        if ((d->wsplash & bit) || !(((unsigned)d->segments | 1u << BS13_SEGMENTS) & bit)) continue;
        if (rising && head && d->phase == BS13_PHASE_WORM_INTRO) continue;  /* bs13_worm_appearance_update's */
        const float r = head ? BS13_HEAD_RADIUS : BS13_SEG_RADIUS, scale = head ? 1.5f : 1;
        float at[3];
        bs13_worm_shell_center(b, k, at);
        if (rising || sinking) {
            if (rising ? at[2] <= d->ground - r : at[2] - r > d->ground) continue;
            bs13_fx_surface(d, "bs13_penetrate", b->plane_x, at[1], d->ground, scale, 0);
            if (head && rising) bs13_se(d, "bs13b_floor_apr");
        } else {
            if (at[2] <= d->ground || (at[1] + to * r - wall) * to < 0) continue;
            bs13_fx_surface(d, "bs13_penetrate", b->plane_x, wall, at[2], scale, right ? -1 : 1);
        }
        d->wsplash |= bit;
    }
    if ((rising || beam_in) && (d->wsplash >> BS13_SEGMENTS & 1) && d->wstate_t < 1.6f) d->drip_t = .3f;
}

/* GroundingEffect: bubbles around whatever stands on the floor, the lowest foot or the bare head. */
static inline int bs13_worm_root(const BossBs05 *b, float at[3]) {
    const Bs13Data *d = &b->d13;
    if (d->wfall || !(d->wstate == BS13_W_MOVE || d->wstate == BS13_W_DIFFUSE || d->wstate == BS13_W_COLLAPSE ||
                      d->wstate == BS13_W_STAY)) return 0;
    int k = 0;
    while (k < BS13_SEGMENTS && !(d->segments & (1 << k))) k++;
    if (k == BS13_SEGMENTS && !d->head_free) return 0;
    bs13_worm_part_center(b, k, at);
    at[2] = d->ground;
    return at[1] > d->walls[0] && at[1] < d->walls[1];
}

static inline void bs13_worm_hurt(BossBs05 *b, Player *p) {
    Bs13Data *d = &b->d13;
    if (p->dead_time > 0 || !player_vulnerable(p)) return;
    float pb[4];
    player_box(p, pb);
    if (d->wstate == BS13_W_COLLAPSE || d->worm_harmless > 0) return;
    for (int k = 0; k < 5; k++) {
        if (k < 4 && (!(d->segments >> k & 1) || d->seg_weak[k])) continue;
        if ((k == 4 && d->weak) || !bs13_worm_part_out(b, k)) continue;
        float box[4];
        bs13_worm_box(b, k, box);
        if (pb[0] < box[2] - 10 && pb[2] > box[0] + 10 && pb[1] < box[3] - 10 && pb[3] > box[1] + 10) {
            player_hurt_combat(p, BS13_CONTACT_DAMAGE, (box[0] + box[2]) * .5f);
            return;
        }
    }
}

static inline void bs13_worm_spawn(BossBs05 *b, int *health) {
    Bs13Data *d = &b->d13;
    d->phase = BS13_PHASE_WORM_INTRO;
    d->phase_t = 0;
    bs13_worm_segments(d, BS13_WORM_ALL);
    d->wtable_type = 0;
    d->wtable_len = 0;
    d->spine_valid = d->foot_center_valid = 0;
    d->weak = 0;
    d->beam = 0;
    b->weaken = 0;
    *health = BS13_HEALTH;
    d->wy = COLO_WURM_FACTORY_Y;
    d->wz = COLO_WURM_FACTORY_Z;
    d->wstate = BS13_W_IN_WALL;
    d->worm_appearance_t = -1;
}

static inline void bs13_worm_appearance(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    d->wfacing = -1;
    d->wdir[0] = 0;
    d->wdir[1] = 1;
    d->wz = bs13_floor_at(d, d->wy) - BS13_WORM_SINK;
    d->worm_rise_speed = 0;
    bs13_worm_state(b, BS13_W_EMERGE);
    bs13_worm_anim(d, "Bs13B_AppearancePose_wam_M", "H_Bs13B_AppearancePose_wam_H", 0);
    d->wfoot = "F_Bs13B_Appearance1_wam_F";
    bs13_fx(d, "bs13_emersion_first_omen", b->plane_x, d->wy, bs13_floor_at(d, d->wy));
    bs13_se(d, "bs13b_floor_apr_herald");
}

static inline void bs13_worm_ready(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    d->wfacing = -1;
    d->wdir[0] = 0;
    d->wdir[1] = 1;
    d->wz = bs13_floor_at(d, d->wy) - BS13_WORM_STAND;
    bs13_worm_state(b, BS13_W_STAY);
}

/* Distance after t from rest at MoveSpeedDefault 600, AccelRateDefault 3000. */
static inline float bs13_slide(float t, float way) {
    const float ramp = fminf(.2f, fmaxf(0, t));
    return fminf(way, 1500 * ramp * ramp + 600 * fmaxf(0, t - .2f));
}

/* The worm's turn each frame (its pawns' states, simplified: port). */
static inline void bs13_worm_update(BossBs05 *b, int health, float dt) {
    Bs13Data *d = &b->d13;
    const float t = d->wstate_t += dt;
    d->wmain_t += dt;
    d->whead_t += dt;
    d->wfoot_t += dt;
    d->worm_harmless = fmaxf(0, d->worm_harmless - dt);
    d->drip_t = fmaxf(0, d->drip_t - dt);
    bs13_worm_fall_update(d, dt);
    switch (d->wstate) {
    case BS13_W_EMERGE: {
        const float depth = d->wafter == BS13_W_MOVE ? 0 : BS13_WORM_STAND;
        const float top = bs13_floor_at(d, d->wy) - depth;
        if (d->wafter == BS13_W_COLLAPSE)  /* StateDeadStandby: no omen, the skeleton's MoveSpeed and AccelRateMove */
            d->wz = fminf(top, d->wz + fminf(800, 8000 * t) * dt);
        else {
            if (t < .5f) break;  /* the emersion omen */
            d->wz = fminf(top, d->wz + BS13_WORM_RISE * dt);
        }
        if (!strcmp(d->wmain, "BS13B_Spraying_Pose_M")) {
            float head[3];
            bs13_worm_socket(b, BS13_SEGMENTS, head);  /* StateActionAppearStandby */
            if (head[2] > d->ground - BS13_HEAD_RADIUS) {
                if (d->wafter == BS13_W_DIFFUSE) bs13_worm_anim(d, "BS13B_Spraying_Up_M", "H_BS13B_Spraying_Up_H", 0);
                else bs13_worm_anim(d, "Bs13B_Collapse_M", "H_Bs13B_Collapse_H", 0);  /* StartCollapseDemo */
            }
        }
        if (d->wz >= top) {
            const int after = d->wafter;
            bs13_worm_state(b, after);
            if (after == BS13_W_MOVE) bs13_worm_rush_pose(b);
        }
        break;
    }
    case BS13_W_STAY:
        d->wz = bs13_floor_at(d, d->wy) - BS13_WORM_STAND;
        if (d->wurm_cine.notify == COLO_WURM_START_BATTLE && d->phase == BS13_PHASE_WORM && t >= .5f) {
            d->wurm_cine.notify = COLO_WURM_WAIT;
            d->rush_y = d->wy + d->wfacing * BS13_WORM_HEAD_Y;
            bs13_worm_state(b, BS13_W_MOVE);
            bs13_worm_rush_pose(b);
            bs13_worm_anim(d, "Bs13B_MoveStart5_M", "H_Bs13B_MoveStart5_H", 0);
            d->wfoot = "F_Bs13B_Stay5_F";
        } else if (d->phase >= BS13_PHASE_WORM && t >= 1.0f) bs13_worm_dive(b, bs13_worm_choose(b, health));
        break;
    case BS13_W_DIVE: {
        if (d->head_free) {  /* StateDiffuseRadiationEndHeadOnly */
            d->wvel = fminf(600, d->wvel + 3000 * dt);
            d->head_z -= d->wvel * dt;
            bs13_worm_rush_pose(b);
            if (d->head_z <= d->ground - 2 * BS13_HEAD_RADIUS) bs13_worm_hide(b, d->wnext, .5f);
            break;
        }
        const float bottom = bs13_floor_at(d, d->wy) - BS13_WORM_SINK;
        d->wz -= BS13_WORM_DIVE * dt;
        if (d->wz <= bottom) bs13_worm_hide(b, d->wnext, .5f);
        break;
    }
    case BS13_W_IN_WALL:
        if (t >= d->wgoal) bs13_worm_appear(b);
        break;
    case BS13_W_MOVE: {
        if (d->worm_turn) {
            if (d->worm_turn == 1 && d->wmain_t >= 26.f / 60) {
                const float elapsed = d->wmain_t - 26.f / 60;
                d->wfacing = -d->wfacing;
                if (!d->head_free) d->rush_y += 2 * d->wfacing * BS13_WORM_HEAD_Y;  /* the root stays */
                bs13_worm_turn_anim(d, 1);
                d->wmain_t = d->whead_t = d->wfoot_t = elapsed;
            }
            if (d->worm_turn == 2 && d->wmain_t >= 31.f / 60) {
                bs13_worm_state(b, BS13_W_MOVE);
                d->wfoot_t = 0;
            }
            bs13_worm_rush_pose(b);
            break;
        }
        if (d->wfall) {
            d->rush_y += d->wfacing * d->wvel * dt;
            const int landed = bs13_worm_fall_step(b, dt);
            bs13_worm_rush_pose(b);
            if (!landed) break;
            if (d->turn_due || (!d->head_free && (d->beck_y - d->wy) * d->wfacing < 0)) {
                d->turn_due = 0;
                bs13_worm_turn_anim(d, 0);
            } else if (d->head_free) bs13_worm_state(b, BS13_W_MOVE);
            else bs13_worm_move_anim(d);  /* StateGroundMove goes on at the speed it began with */
            bs13_worm_rush_pose(b);
            break;
        }
        if (d->wmain && !strcmp(d->wmain, "Bs13B_MoveStart5_M") && d->wmain_t >= 8.0f / 30.0f) {
            const float elapsed = d->wmain_t - 8.0f / 30.0f;
            bs13_worm_move_anim(d);
            d->wmain_t = d->whead_t = d->wfoot_t = elapsed;
        }
        /* Integrate StateGroundMove's 4 * BaseSpeed acceleration, including the step at the cap. */
        const float accel = 4 * d->wspeed, ramp = fminf(dt, fmaxf(0, (d->wspeed - d->wvel) / accel));
        d->rush_y += d->wfacing * ((d->wvel + .5f * accel * ramp) * ramp + d->wspeed * (dt - ramp));
        d->wvel = fminf(d->wspeed, d->wvel + accel * ramp);
        bs13_worm_rush_pose(b);
        /* StateGroundMove ends when the skeleton, not the leading head, clears the wall. */
        const float exit = d->walls[d->wfacing > 0] + d->wfacing * 500.0f;
        if (((d->head_free ? d->rush_y : d->wy) - exit) * d->wfacing > 0) {
            bs13_se(d, "bs13b_wall_in");
            bs13_worm_hide(b, bs13_worm_choose(b, health), .8f);
        }
        break;
    }
    case BS13_W_DIFFUSE:
        if (d->wfall) bs13_worm_fall_step(b, dt);
        bs13_worm_spray_pose(b);
        if (strcmp(d->wmain, "BS13B_Spraying_Up_M") == 0 && d->wmain_t >= 1.6667f) {
            bs13_worm_anim(d, "BS13B_SprayingStart_M", "H_BS13B_SprayingStart_H", 0);
            bs13_se(d, "bs13b_herald");
        } else if (strcmp(d->wmain, "BS13B_SprayingStart_M") == 0 && d->wmain_t >= .5333f) {
            bs13_worm_anim(d, "BS13B_SprayingLoop_M", "H_BS13B_SprayingLoop_H", 1);
            bs13_worm_spray_round(b, .3f);
        } else if (strcmp(d->wmain, "BS13B_SprayingLoop_M") == 0) {
            d->lob_t -= dt;
            while (d->lob_t <= 1e-5f && d->lobs < BS13_SPRAY_ROUNDS) {
                const int more = bs13_worm_spray(b);
                d->lob_t += d->lob_span;
                if (!more && ++d->lobs < BS13_SPRAY_ROUNDS) bs13_worm_spray_round(b, d->lob_t + 1.0f);
            }
            if (d->lobs >= BS13_SPRAY_ROUNDS && d->lob_t <= 1e-5f)
                bs13_worm_anim(d, "BS13B_SprayingReturn_M", "H_BS13B_SprayingReturn_H", 0);
        } else if (strcmp(d->wmain, "BS13B_SprayingReturn_M") == 0 && d->wmain_t >= .4f) {
            const float returned = d->wmain_t;
            bs13_floor_type(b, 5);
            bs13_worm_dive(b, bs13_worm_choose(b, health));  /* StateDiffuseRadiationEnd */
            bs13_worm_anim(d, "BS13B_SprayingReturn_M", "H_BS13B_SprayingReturn_H", 0);
            d->wmain_t = d->whead_t = returned;
            d->wfoot = "F_BS13B_Spraying_F";
        }
        break;
    case BS13_W_STANDUP: {
        /* StateConvergenceRadiationAppearSign, then out of the wall at MoveSpeedDefault. */
        const float face = d->wstart ? -1 : 1;
        bs13_worm_anchor(b, d->walls[d->wstart] + face * (bs13_slide(t - .5f, 2 * BS13_HEAD_RADIUS + 150) -
                                                          2 * BS13_HEAD_RADIUS), d->ceil - 260);
        if (t >= 2.3333f) {
            bs13_worm_state(b, BS13_W_BEAM);
            d->whead = "H_Bs13B_RadiationStart_H";
            d->whead_t = 0;
            d->whead_loop = 0;
            d->beam = 1;  /* the sign */
            d->beam_step = 0;
        }
        break;
    }
    case BS13_W_BEAM:
        if (t - dt < .6f && t >= .6f) {
            d->whead = "H_Bs13B_Radiation_Rot";
            d->whead_t = 0;
        }
        if (t >= .6f && bs13_worm_sweep(b, t - .6f)) {
            d->beam = 0;
            bs13_floor_type(b, 5);
            bs13_worm_state(b, BS13_W_BEAM_OUT);
        }
        break;
    case BS13_W_BEAM_OUT: {  /* StateConvergenceRadiationEnd: into the far wall */
        const float face = d->wstart ? -1 : 1, way = 2 * BS13_HEAD_RADIUS + 150, gone = bs13_slide(t, way);
        bs13_worm_anchor(b, d->walls[!d->wstart] + face * (gone - 150), d->ceil - 260);
        if (gone >= way) bs13_worm_hide(b, bs13_worm_choose(b, health), .8f);
        break;
    }
    default: break;
    }
}

/* ---- the fight ---- */

static inline void bs13_init_stage(BossBs05 *b, const CollisionGrid *grid, const Level *level, const AudioBank *bank) {
    const float ground = BS13_GROUND;
    const float arena[4] = {BS13_LEFT, ground, BS13_RIGHT, ground + 1536};
    bs05_init(b, 0, arena, 0, bank);
    b->trinity = 1;
    b->level = level;
    Bs13Data *d = &b->d13;
    d->ground = ground;
    d->core_ceiling = d->ceil = ground + 1024 + 512;
    d->walls[0] = BS13_LEFT;
    d->walls[1] = BS13_RIGHT;
    if (grid && level) {  /* CalcFieldSize: traces from the spawn */
        const float z = ground + 900, from = BS13_TRIGGER_Y;
        const float left = collide_side(grid, level, z, from, from - 3000), right = collide_side(grid, level, z, from, from + 3000);
        if (left > from - 2990 && left < from - 500) d->walls[0] = left;
        if (right < from + 2990 && right > from + 500) d->walls[1] = right;
    }
    const float right_limit = d->walls[1] - BS13_RADIUS - 10;
    /* Keep the port's extra half-block inset for combat, not PostBeginPlay's AdjustSet. */
    d->limits[0] = d->walls[0] + BS13_RADIUS + 10 + 128;
    d->limits[1] = right_limit - 128;
    d->center_y = (d->walls[0] + d->walls[1]) * .5f;
    b->arena[0] = d->walls[0];
    b->arena[2] = d->walls[1];
    b->y = right_limit - 87.5f;
    b->z = ground - 3 * BS13_CLOUD_ROOT_HALF_HEIGHT;
    b->facing = -1;  /* SetFaceLR(false) */
    d->barrier = 4;
    d->table_type = 0;  /* CreateActionPatternTbl(0) in PostBeginPlay, ActionPatternTblType Normal after it */
    memcpy(d->table, bs13_cloud_tables[0], sizeof(d->table));
    d->table_len = bs13_cloud_table_len[0];
    d->table_type = 1;
    d->old_start[0] = d->old_start[1] = -1;
    d->lob_old[0] = d->lob_old[1] = d->lob_velocity[0] = d->lob_velocity[1] = -1;
    d->emission_fx = d->weak_fx = d->core_fx = d->core_detail_fx = -1;
    d->demo_core_chip_fx = d->demo_core_tail_fx = d->worm_drip_fx = d->worm_roar_fx = d->worm_root_fx = -1;
    d->worm_shield_fx = -1;
    for (int k = 0; k < BS13_SEGMENTS; k++) d->seg_weak_fx[k] = -1;
    for (int k = 0; k < BS13_XELS; k++) d->xels[k].fx = -1;
    for (int i = 0; i < BS13_FLOORS; i++) d->floor_y[i] = BS13_FLOOR_BASE + BS13_FLOOR_STEP * (float)i, d->floor_mover[i] = -1;
    d->phase = BS13_PHASE_CLOUD;
    d->talk = 1;
    d->warp_beck = 1;
    bs13_anim(d, "Bs13A_Move_Up", 1);
    b->card_t = 0;
    b->intro_t = -1;
    d->vz = 0;
}

/* The start / end scenes hold Beck. */
static inline int bs13_scene(const BossBs05 *b) {
    const Bs13Data *d = &b->d13;
    return b->trinity && b->state != BS05_IDLE &&
           (b->state == BS05_INTRO || d->phase == BS13_PHASE_CLOUD_DEAD || d->phase == BS13_PHASE_WORM_INTRO ||
            d->phase == BS13_PHASE_FINAL || d->phase == BS13_PHASE_SEED_FINISH || b->state == BS05_DEAD);
}

/* bIsDead: the shielded head finishes its action, then comes up once more to collapse. */
static inline void bs13_worm_defeat(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    b->weaken = 0;
    d->phase = BS13_PHASE_WORM_DEAD;
    d->phase_t = 0;
    d->worm_center_valid = 0;
    d->worm_harmless = 1.5f;  /* WeakenExtent */
    if (d->wstate == BS13_W_DIVE || d->wstate == BS13_W_IN_WALL) d->wnext = BS13_W_COLLAPSE;
    bs05_state(b, BS05_DYING);
}

static inline int bs13_campaign_core(const Bs13Data *d) {
    /* A completed transition distinguishes the real fight from direct debug starts. */
    return d->wurm_cine.step == COLO_WURM_CINE_DONE;
}

static inline float bs13_core_up_time(float distance) {
    const float ramp = (BS13_CORE_SPEED - BS13_CORE_MIN_SPEED) / BS13_CORE_BRAKE;
    const float ramp_dist = .5f * (BS13_CORE_SPEED + BS13_CORE_MIN_SPEED) * ramp;
    if (distance > ramp_dist) return ramp + (distance - ramp_dist) / BS13_CORE_MIN_SPEED;
    return 2 * distance / (BS13_CORE_SPEED + sqrtf(BS13_CORE_SPEED * BS13_CORE_SPEED - 2 * BS13_CORE_BRAKE * distance));
}

static inline void bs13_start_core(BossBs05 *b, const Player *p) {
    Bs13Data *d = &b->d13;
    d->phase = BS13_PHASE_CORE;
    d->phase_t = 0;
    d->core_fx_pending = 1;
    d->core_hit = 0;
    memset(d->core_fx_offset, 0, sizeof(d->core_fx_offset));
    if (bs13_campaign_core(d)) {
        /* The original moves the head actor, not its Center effect socket. Freeze the posed
           head attachment (or its bind-pose estimate without sockets) before dropping the rig. */
        bs13_worm_socket(b, BS13_SEGMENTS, d->worm_center);
        for (int k = 0; k < 3; k++)
            d->core_fx_offset[k] = d->spine_valid ? d->intro_head_center[k] - d->worm_center[k] : k == 2 ? -69 : 0;
        d->wstate = BS13_W_CORE;
        /* The core now owns wgoal (formerly the burrow timer): seconds from handoff to apex. */
        d->wgoal = BS13_CORE_RISE_DELAY + bs13_core_up_time(fmaxf(0, d->ceil - d->worm_center[2]));
        bs13_se(d, "bs13b_out");
    } else if (!d->cleanup_beck) {
        bs13_se(d, "bs13b_sphere");
    } else if (b->level && p->grid.start) {
        const float ceiling = collide_up_solid(&p->grid, b->level, d->center_y,
                                              d->ground + BS13_CORE_REST_Z + BS13_CORE_CEILING_PAD, d->ceil);
        d->core_ceiling = fminf(d->ceil, ceiling);
    }
}

static inline float bs13_core_land_time(const Bs13Data *d) {
    const float distance = fmaxf(0, d->ceil - (d->ground + BS13_CORE_REST_Z));
    const float ramp = BS13_CORE_MIN_SPEED / BS13_CORE_ACCEL;
    const float ramp_dist = .5f * BS13_CORE_MIN_SPEED * ramp;
    return d->wgoal + (distance <= ramp_dist ? sqrtf(2 * distance / BS13_CORE_ACCEL) :
                      ramp + (distance - ramp_dist) / BS13_CORE_MIN_SPEED);
}

static inline float bs13_core_z_at(const Bs13Data *d, float t) {
    const float rest = d->ground + BS13_CORE_REST_Z;
    if (d->wstate == BS13_W_CORE) {
        /* StateDeadMove: integrate the braking upward speed cap, then reset velocity at the
           field ceiling and accelerate downward from rest. The 600 speed floor is reached
           before downward acceleration can overtake the decaying cap. */
        if (t <= BS13_CORE_RISE_DELAY) return d->worm_center[2];
        if (t < d->wgoal) {
            const float up = t - BS13_CORE_RISE_DELAY;
            const float brake = fminf(up, (BS13_CORE_SPEED - BS13_CORE_MIN_SPEED) / BS13_CORE_BRAKE);
            return fminf(d->ceil, d->worm_center[2] + (BS13_CORE_SPEED - .5f * BS13_CORE_BRAKE * brake) * brake +
                                  (up - brake) * BS13_CORE_MIN_SPEED);
        }
        if (t >= bs13_core_land_time(d)) return rest;
        const float down = t - d->wgoal;
        const float ramp = fminf(down, BS13_CORE_MIN_SPEED / BS13_CORE_ACCEL);
        return fmaxf(rest, d->ceil - .5f * BS13_CORE_ACCEL * ramp * ramp - (down - ramp) * BS13_CORE_MIN_SPEED);
    }
    if (!d->cleanup_beck) return d->ground + 420 + 20 * sinf(t * 3);
    const float start = d->ground + BS13_CORE_START_Z, peak = fmaxf(rest, d->core_ceiling - BS13_CORE_CEILING_PAD);
    const float travel = fmaxf(0, t - BS13_CORE_RISE_DELAY) * BS13_CORE_SPEED;
    if (travel < peak - start) return start + travel;
    return fmaxf(rest, 2 * peak - start - travel);
}

static inline float bs13_final_core_z(const Bs13Data *d) {
    return bs13_core_z_at(d, d->phase_t);
}

static inline void bs13_core_position(const BossBs05 *b, float at[3]) {
    const Bs13Data *d = &b->d13;
    at[0] = d->wstate == BS13_W_CORE ? d->worm_center[0] : b->plane_x;
    at[1] = d->wstate == BS13_W_CORE ? d->worm_center[1] : d->center_y;
    at[2] = bs13_final_core_z(d);
}

static inline int bs13_core_dash(const Bs13Data *d, const Player *p, float before) {
    if (p->dead_time > 0 || !bs13_dash_active(p)) return 0;
    const int campaign = d->wstate == BS13_W_CORE;
    const float ready = campaign ? bs13_core_land_time(d) : 0;
    if (d->phase_t < ready) return 0; /* BossBeforeDying marks the head weak only on arrival. */
    float y0 = p->previous_y, z0 = p->previous_z;
    if (campaign && before < ready) {
        /* Do not count the part of this frame's dash before resorption became possible. */
        const float f = (ready - before) / (d->phase_t - before);
        y0 += (p->y - y0) * f;
        z0 += (p->z - z0) * f;
    }
    const float y = campaign ? d->worm_center[1] : d->center_y, z = bs13_final_core_z(d);
    if (!campaign && d->cleanup_beck) z0 += z - bs13_core_z_at(d, before);
    float box[4];
    player_box(p, box);
    const float target[4] = {y - BS13_CORE_RADIUS - (box[2] - p->y),
                             z - BS13_CORE_RADIUS - (box[3] - p->z),
                             y + BS13_CORE_RADIUS - (box[0] - p->y),
                             z + BS13_CORE_RADIUS - (box[1] - p->z)};
    return boss_segment_hit(y0, z0, p->y, p->z, target);
}

static inline void bs13_start_final(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    float at[3];
    bs13_core_position(b, at);
    d->phase = d->cleanup_beck || d->finish_ray ? BS13_PHASE_SEED_FINISH : BS13_PHASE_FINAL;
    d->phase_t = 0;
    d->final_reveal = d->cleanup_beck;
    if (d->final_reveal) {
        /* AdjustSet and the mesh's bottom origin each lower the spawn by 64. */
        const int from_head = d->wstate != BS13_W_CORE && d->worm_center_valid;
        d->trinity_origin[0] = from_head ? d->worm_center[0] : at[0];
        d->trinity_origin[1] = from_head ? d->worm_center[1] : at[1];
        d->trinity_origin[2] = at[2] - 128;
        /* CreateTrinityMesh spawns her at the head's Center socket, not at the actor Beck dashes into. */
        for (int k = 0; !from_head && k < 3; k++) d->trinity_origin[k] += d->core_fx_offset[k];
        d->trinity_origin[2] = fmaxf(d->ground, d->trinity_origin[2]);
    } else if (d->finish_ray) {
        memcpy(d->trinity_origin, at, sizeof(at));
    } else {
        bs13_fx(d, "bs13_scatter", at[0], at[1], at[2]);
        bs13_floor_type(b, 18);
    }
}

static inline void bs13_resume_final(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    if (d->phase != BS13_PHASE_SEED_FINISH) return;
    d->phase = BS13_PHASE_FINAL;
    d->phase_t = 0;
    bs13_floor_type(b, 18);
}

static inline void bs13_final_update(BossBs05 *b, float before) {
    Bs13Data *d = &b->d13;
    const float t = d->phase_t;
    if (d->final_reveal) {
        const float *at = d->trinity_origin;
        if (before < BS13_TRINITY_SPAWN && t >= BS13_TRINITY_SPAWN)
            bs13_fx(d, "bs13_eclosion", at[0], at[1], at[2] + 128);
        if (before < BS13_TRINITY_SPAWN + 1.3f && t >= BS13_TRINITY_SPAWN + 1.3f) bs13_se(d, "bs13b_sphere");
        if (before < BS13_TRINITY_OPEN && t >= BS13_TRINITY_OPEN) {
            bs13_se(d, "bs13b_purify");
            bs13_fx(d, "bs13_scatter", at[0], at[1], at[2]);
        }
        /* SeTable[7] (Trinity_Drop) belongs to WormHead.CheckLand, not DemoTrinity.StateAppear. */
    }
    const float end = d->final_reveal ? BS13_FINAL_TIME : BS13_FINAL_SHORT_TIME;
    if (t >= end) {
        d->phase_t = end;
        bs05_state(b, BS05_DEAD);
    }
}

/* The retail hurt cylinder is attached to Center. Its pose must be available even when the mesh is culled. */
static inline void bs13_refresh_cloud_sockets(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    const float root[3] = {b->plane_x, b->y, b->z};
    memcpy(d->center, root, sizeof(root));
    memcpy(d->core, root, sizeof(root));
    d->sockets_valid = 0;
    const Character *c = d->cloud_model;
    float skin[128][12], model[12], time;
    const char *clip;
    int loop;
    if (!c || !c->bone_count || c->bone_count > sizeof(skin) / sizeof(skin[0]) ||
        !bs13_pose(b, &clip, &time, &loop, model) || !bs13_cloud_skin_pose(b, c, clip, time, loop, skin)) return;
    d->sockets_valid = character_socket(c, "Center", (const float (*)[12])skin, model, d->center);
    character_socket(c, "Core", (const float (*)[12])skin, model, d->core);
}

static const char *const bs13_spine_names[] = {"spine1", "spine2", "spine3", "spine4", "spine5_head"};

static inline void bs13_store_worm_sockets(BossBs05 *b, const Character *c, const float (*skin)[12], const float model[12]) {
    Bs13Data *d = &b->d13;
    static const char *const feet[] = {"Foot1Center", "Foot2Center", "Foot3Center", "Foot4Center"};
    int ok = 1;
    for (int k = 0; k <= BS13_SEGMENTS; k++) ok &= character_socket(c, bs13_spine_names[k], skin, model, d->spine[k]);
    d->spine_valid = ok;
    if (!character_socket(c, "HeadCenter", skin, model, d->intro_head_center))
        memcpy(d->intro_head_center, d->spine[4], sizeof(d->intro_head_center));
    d->foot_center_valid = 0;
    for (int k = 0; k < BS13_SEGMENTS; k++)
        if (character_socket(c, feet[k], skin, model, d->foot_center[k])) d->foot_center_valid |= 1u << k;
    if (d->phase == BS13_PHASE_WORM_DEAD && d->wstate == BS13_W_COLLAPSE)
        d->worm_center_valid = character_socket(c, "Center", skin, model, d->worm_center);
}

/* CheckAdjustLocation grounds the first surviving cylinder, even after losing several feet. */
static inline void bs13_worm_align_floor(Bs13Data *d) {
    if (d->wstate != BS13_W_MOVE && d->wstate != BS13_W_DIFFUSE && !(d->wstate == BS13_W_DIVE && d->head_free)) return;
    if (d->head_free) {  /* the head pawn moves by itself: keep the posed socket on it */
        if (!d->spine_valid) return;
        const float dy = d->rush_y - d->spine[BS13_SEGMENTS][1], dz = d->head_z - d->spine[BS13_SEGMENTS][2];
        d->wy += dy;
        d->wz += dz;
        d->intro_head_center[1] += dy;
        d->intro_head_center[2] += dz;
        for (int k = 0; k <= BS13_SEGMENTS; k++) d->spine[k][1] += dy, d->spine[k][2] += dz;
        for (int k = 0; k < BS13_SEGMENTS; k++) d->foot_center[k][1] += dy, d->foot_center[k][2] += dz;
        return;
    }
    if (d->wfall) return;
    int k = 0;
    while (k < BS13_SEGMENTS && !(d->segments & (1 << k))) k++;
    if (k == BS13_SEGMENTS || !(d->foot_center_valid & (1u << k))) return;
    const float lift = d->ground + BS13_SEG_HALF_HEIGHT - BS13_SEG_Z - d->foot_center[k][2];
    d->wz += lift;
    d->intro_head_center[2] += lift;
    for (int k = 0; k <= BS13_SEGMENTS; k++) d->spine[k][2] += lift;
    for (int k = 0; k < BS13_SEGMENTS; k++) d->foot_center[k][2] += lift;
}

/* Sample before combat even when the renderer is culled or no draw happened between updates. */
static inline void bs13_refresh_worm_sockets(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    const Character *c = d->worm_model;
    if (!c) return;
    d->spine_valid = d->foot_center_valid = 0;
    float skin[128][12], model[12];
    if (!c->bone_count || c->bone_count > sizeof(skin) / sizeof(skin[0]) || !d->wmain || d->wstate == BS13_W_IN_WALL) return;
    const AnimLayer main = {character_clip(c, d->wmain), d->wmain_t, d->wmain_loop};
    if (main.clip < 0) return;
    const AnimLayer overlays[] = {{d->whead ? character_clip(c, d->whead) : -1, d->whead_t, d->whead_loop},
                                  {character_clip(c, d->wfoot ? d->wfoot : "F_Bs13B_Stay5_F"), d->wfoot_t, 1}};
    const float weights[] = {1, 1};
    const uint8_t masks[] = {BS13_WORM_HEAD_BONE, BS13_WORM_FOOT_BONE};
    character_pose_layers(c, NULL, &main, 1, overlays, weights, masks, 2, skin);
    if (d->wfacing < 0) character_mirror(c, skin);
    bs13_worm_model(b, model);
    bs13_store_worm_sockets(b, c, (const float (*)[12])skin, model);
    bs13_worm_align_floor(d);
}

/* BattlePose.BeginState promotes the Cloud before Appearance1, not when the board opens. */
static inline int bs13_intro_foreground(const BossBs05 *b) {
    const Bs13Data *d = &b->d13;
    return b->trinity && b->state == BS05_INTRO && !b->d7.card_skipped && !d->intro_return &&
           (d->intro_step == BS13_INTRO_POSE || d->intro_step == BS13_INTRO_CARD);
}

/* Start at the card's camera cut and return to normal rendering for the ending. */
static inline int bs13_encounter_render(const BossBs05 *b) {
    return b->trinity && bs05_active(b) && b->d13.phase <= BS13_PHASE_CORE &&
           (b->state != BS05_INTRO || b->d13.intro_step == BS13_INTRO_CARD);
}

/* The card shows the room as a picture; without one it renders its scene at 720x408. */
static inline int bs13_card_render(const BossBs05 *b) {
    return bs13_encounter_render(b) && b->state == BS05_INTRO;
}

static inline void bs13_intro_return(BossBs05 *b, Player *p) {
    Bs13Data *d = &b->d13;
    if (d->intro_return) return;
    d->intro_return = 1;
    p->y = p->previous_y = BS13_BECK_Y;
    p->z = p->previous_z = d->ground;
    p->vy = p->vz = 0;
    p->facing = p->grounded = 1;
    player_add_event(p, PEV_WARP, p->y, p->z, p->plane_x);
    b->plane_x = b->level ? b->level->plane_x : 0;
    b->y = BS13_CLOUD_READY_Y;
    b->z = d->ground + BS13_RADIUS + 10;
    b->facing = -1;
    bs13_anim(d, "Bs13A_Stay", 1);
}

static inline void bs13_intro_step(BossBs05 *b, Player *p, float dt) {
    Bs13Data *d = &b->d13;
    const float down = d->ground + BS13_RADIUS + 10;
    switch (d->intro_step) {
    case BS13_INTRO_RISE:
        /* Delay_47 (landing) and Delay_251 (StartAppearing) precede the Cloud's rise. */
        if (b->z < down && b->state_t < 1.5f) break;
        if (b->z < down) {
            d->vz = fminf(300, d->vz + 1500 * dt);
            if (b->z < d->ground - BS13_RADIUS && b->z + d->vz * dt >= d->ground - BS13_RADIUS) {
                bs13_se(d, "bs13_floor_in");
                bs13_fx_surface(d, "bs13_penetrate", b->plane_x, b->y, d->ground, 1.5f, 0);
            }
            b->z = fminf(down, b->z + d->vz * dt);
            if (b->z >= down) bs13_anim(d, "Bs13A_Appearance_Stay", 1);
        } else {
            /* Sequence_31 waits for BossAppearingEnd (notify 2), then Delay_46 opens MS0009. */
            const float before = d->intro_clock;
            d->intro_clock += dt;
            if (before < 1 && d->intro_clock >= 1 && !d->intro_bite_ready) d->intro_line = 9;
        }
        if (b->z >= down && d->intro_bite_ready) {
            d->intro_step = BS13_INTRO_BITE;
            d->intro_clock = 0;
            d->vy = -900;
            bs13_anim(d, "Bs13A_Rush", 0);
            bs13_se(d, "bs13_rush");
        }
        break;
    case BS13_INTRO_BITE: {
        const float before = d->intro_clock;
        const float t = d->intro_clock += dt;
        b->y -= 900 * (fminf(t, BS13_BITE_END) - fminf(before, BS13_BITE_END));
        if (before < BS13_BITE_JUMP && t >= BS13_BITE_JUMP) {
            bs13_anim(d, "Bs13A_Bites", 0);
            bs13_se(d, "bs13_bite");
            d->intro_line = 10;
            d->jump_y = p->y;
            d->jump_z = p->z;
            p->facing = 1;
        }
        if (before < BS13_BITE_END && t >= BS13_BITE_END) d->vy = 0;
        if (t >= BS13_BITE_JUMP) {
            const float j = d->jump_t = t - BS13_BITE_JUMP;
            const float air = fminf(j, BS13_JUMP_LAND);
            const float settle = fmaxf(0, j - BS13_JUMP_LAND);
            /* LastDemoBackJump is a scene move, not Beck's Shift back-jump (no shot queue). */
            const float y = d->jump_y - 1500 * (air + (1 - expf(-20 * settle)) / 20);
            p->y = p->previous_y = fmaxf(d->walls[0] + 34, y);
            p->z = p->previous_z = d->jump_z + fmaxf(0, air * (BS13_JUMP_SPEED - .5f * BS13_JUMP_GRAVITY * air));
            p->grounded = j >= BS13_JUMP_LAND;
            p->vy = p->y == y ? -1500 * expf(-20 * settle) : 0;
            p->vz = p->grounded ? 0 : BS13_JUMP_SPEED - BS13_JUMP_GRAVITY * air;
            if (d->intro_pose_ready && j >= BS13_JUMP_LAND + BS13_JUMP_SETTLE) {
                p->vy = 0;
                d->intro_step = BS13_INTRO_POSE;
                d->intro_clock = 0;
                bs13_anim(d, "Bs13A_Appearance1", 0);
            }
        }
        break;
    }
    case BS13_INTRO_POSE:
        if ((d->intro_clock += dt) >= BS13_APPEAR1_TIME) {
            d->intro_step = BS13_INTRO_CARD;
            bs13_anim(d, "Bs13A_Appearance2", 0);
            b->intro_t = b->card_t;  /* Notify 5 starts Zoom; the board waits for InterpData_3. */
        }
        break;
    case BS13_INTRO_CARD:
        b->intro_t += dt;
        if (b->intro_t >= bs05_card_white(b) + .5f) bs13_intro_return(b, p);
        if (b->intro_t >= bs05_card_end(b)) {
            bs13_stay(b);
            b->state_t = -.5f;
        }
        break;
    }
}

static inline int bs13_intro_beck(const BossBs05 *b, const Character *c, AnimLayer *layer) {
    const Bs13Data *d = &b->d13;
    if (!b->trinity || b->state != BS05_INTRO || d->intro_return || d->intro_step < BS13_INTRO_BITE ||
        (d->intro_step == BS13_INTRO_BITE && d->intro_clock < BS13_BITE_JUMP)) return 0;
    const float j = d->jump_t, apex = BS13_JUMP_LAND * .5f;
    const char *clip;
    float t;
    if (j < .2f) clip = "Pl01_BackJumpStart", t = j;
    else if (j < apex) clip = "Pl01_BackJumpTop", t = j - .2f;
    else if (j < BS13_JUMP_LAND) clip = "Pl01_BackJumpDown", t = j - apex;
    else clip = "Pl01_LastDemoStay", t = j - BS13_JUMP_LAND;
    *layer = (AnimLayer){character_clip(c, clip), t, j >= BS13_JUMP_LAND};
    return layer->clip >= 0;
}

/* Core_In's uniform Global_SRT scale, keys 31..44. bs13core.bin stores the root's
   rotation and translation only. Scale about that moving root, not the flight goal. */
static inline void bs13_demo_core_shrink(const Character *c, const char *clip, float time, float model[12]) {
    static const float scale[] = {1, 1.001417f, .998388f, .953800f, .909357f, .865497f, .821638f,
                                  .777778f, .733918f, .690059f, .646199f, .602339f, .558479f, .514620f};
    const int index = c ? character_clip(c, clip) : -1;
    if (index < 0 || c->clips[index].frames != 45) return;
    const CharClip *k = &c->clips[index];
    const float frame = fminf(44, time * k->rate);
    if (frame <= 31) return;
    const int i = frame < 44 ? (int)frame : 43;
    const float f = frame - i, s = scale[i - 31] * (1 - f) + scale[i - 30] * f;
    const float *a = k->data + i * c->bone_count * 7 + 4, *b = a + c->bone_count * 7;
    for (int row = 0; row < 3; row++) {
        const float shift = (a[row] * (1 - f) + b[row] * f) * (1 - s);
        for (int j = 0; j < 3; j++) {
            model[9 + j] += shift * model[row * 3 + j];
            model[row * 3 + j] *= s;
        }
    }
}

/* MN9Bs13DemoCorePawn: wait, fly toward the depth plane, vibrate, then play root-motion Core_In. */
static inline int bs13_demo_core_pose(const Bs13Data *d, const char **clip, float *time, int *loop, float model[12]) {
    const float goal[3] = {-500, d->center_y, d->ground + 338};
    float delta[3], distance2 = 0;
    for (int i = 0; i < 3; i++) {
        delta[i] = goal[i] - d->core_from[i];
        distance2 += delta[i] * delta[i];
    }
    const float distance = sqrtf(distance2), flight = d->core_from[0] <= goal[0] ? 0 :
        distance < 150 ? sqrtf(distance / 600) : .5f + (distance - 150) / 600;
    const float t = d->phase_t - 2, arrival = t - flight;
    const float shake = 100 * (.05f - fabsf(fmodf(fmaxf(0, arrival), .1f) - .05f));
    const float dist = t < 0 ? 0 : t < .5f ? 600 * t * t : 150 + 600 * (t - .5f);
    const float f = distance > 0 ? fminf(1, dist / distance) : 1;
    int stage = t < 0 ? BS13_DEMO_CORE_WAIT : arrival < 0 ? BS13_DEMO_CORE_FLY :
        arrival < 2 ? BS13_DEMO_CORE_VIBRATE : arrival < 3 + BS13_DEMO_CORE_IN - 1e-6f ? BS13_DEMO_CORE_EXIT : BS13_DEMO_CORE_GONE;
    *clip = stage < BS13_DEMO_CORE_VIBRATE ? "Bs13A_CoreFly" :
        stage == BS13_DEMO_CORE_VIBRATE ? "Bs13A_Core_front" : "Bs13A_Core_In";
    *time = stage < BS13_DEMO_CORE_VIBRATE ? d->phase_t : stage == BS13_DEMO_CORE_VIBRATE ? arrival : arrival - 2;
    *loop = stage < BS13_DEMO_CORE_EXIT;
    /* UpdateRotation yaw 32768 plus Bs13A_core2 RotOrigin -16384: local X goes right, Y into depth. */
    const float m[12] = {0, 1, 0, -1, 0, 0, 0, 0, 1,
        stage < BS13_DEMO_CORE_VIBRATE ? d->core_from[0] + f * delta[0] : goal[0],
        stage < BS13_DEMO_CORE_VIBRATE ? d->core_from[1] + f * delta[1] : goal[1] - (stage == BS13_DEMO_CORE_VIBRATE ? shake : 0),
        stage < BS13_DEMO_CORE_VIBRATE ? d->core_from[2] + f * delta[2] : goal[2] - (stage == BS13_DEMO_CORE_VIBRATE ? shake : 0)};
    memcpy(model, m, sizeof(m));
    if (stage == BS13_DEMO_CORE_EXIT) bs13_demo_core_shrink(d->demo_core_model, *clip, *time, model);
    return stage;
}

static inline void bs13_demo_core_update(BossBs05 *b) {
    Bs13Data *d = &b->d13;
    float model[12], time;
    int loop;
    const char *clip;
    const int stage = bs13_demo_core_pose(d, &clip, &time, &loop, model);
    if (stage == BS13_DEMO_CORE_EXIT && d->core_stage < stage) bs13_se(d, "bs13_move_floor");
    d->core_stage = stage;
    if (stage == BS13_DEMO_CORE_GONE) return;
    float *at = d->demo_core_center;
    memcpy(at, model + 9, sizeof(d->demo_core_center));
    const Character *c = d->demo_core_model;
    if (c && c->bone_count <= 128) {
        float skin[128][12];
        const AnimLayer layer = {character_clip(c, clip), time, loop};
        if (layer.clip >= 0) {
            character_pose(c, NULL, &layer, 1, NULL, 0, 0, skin);
            character_socket(c, "Center", (const float (*)[12])skin, model, at);
        }
    } else if (stage == BS13_DEMO_CORE_EXIT) {
        /* Without the rig, interpolate through the low pass, crest and final dive. */
        static const float path[][4] = {{0, 0, 0, 0}, {12, -383, -456, -304}, {34, -79, 812, 287},
                                        {41, 360, 499, -299}, {44, 429, 402, -457}};
        const float frame = fminf(44, time / BS13_DEMO_CORE_IN * 44);
        int i = 0;
        while (frame > path[i + 1][0]) i++;
        const float *a = path[i], *b = path[i + 1], f = (frame - a[0]) / (b[0] - a[0]);
        for (int j = 0; j < 3; j++) at[j] += a[j + 1] * (1 - f) + b[j + 1] * f;
    }
    /* CheckHitWall traces 64 down. The first low sweep is behind the Gm45 hulls (X -64 +/-320). */
    if (stage == BS13_DEMO_CORE_EXIT && !d->demo_core_floor_hit && fabsf(at[0] + 64) <= 320) {
        const float floor = bs13_floor_at(d, at[1]);
        if (at[2] - floor <= 64 && at[2] - floor >= -96) {
            d->demo_core_floor_hit = 1;
            bs13_fx(d, "bs13_permeate", at[0], at[1], floor);
            bs13_se(d, "bs13_floor_in");
        }
    }
}

static inline float bs13_wurm_walk(const Bs13Data *d, const Player *p) {
    if (d->phase != BS13_PHASE_CLOUD_DEAD || d->core_stage < BS13_DEMO_CORE_VIBRATE || !p->grounded ||
        (d->wurm_walk_step != 1 && d->wurm_walk_step != 2)) return 0;
    const float dy = (d->wurm_walk_step == 1 ? BS13_WURM_NOTE17 : BS13_WURM_NOTE14) - p->y;
    return fabsf(dy) > 10 ? copysignf(1, dy) : 0;
}

static inline void bs13_wurm_stage_player(Bs13Data *d, Player *p, float dt) {
    if (d->core_stage < BS13_DEMO_CORE_VIBRATE || d->wurm_walk_step >= 4) return;
    d->wurm_walk_t += dt;
    if (d->wurm_walk_step == 0 ? d->wurm_walk_t >= 2 && p->grounded :
        d->wurm_walk_step == 3 ? d->wurm_walk_t >= 2 :
        (p->grounded && !bs13_wurm_walk(d, p)) || d->wurm_walk_t >= 5) {
        d->wurm_walk_t = 0;
        if (++d->wurm_walk_step == 3) p->facing = 1;
    }
}

static inline void bs13_worm_appearance_update(BossBs05 *b, float dt) {
    Bs13Data *d = &b->d13;
    d->wstate_t += dt;
    if (d->wstate_t < .5f) return;
    const float floor = bs13_floor_at(d, d->wy);
    d->wfoot_t += dt;
    if (d->wstate == BS13_W_EMERGE) {
        d->worm_rise_speed = fminf(800, d->worm_rise_speed + dt * 8000);
        d->wz = fminf(floor, d->wz + d->worm_rise_speed * dt);
    }
    d->wmain_t += dt;
    d->whead_t += dt;
    bs13_refresh_worm_sockets(b);
    if (!d->worm_model) bs13_worm_socket(b, 4, d->intro_head_center);
    if (d->worm_appearance_t < 0) {
        float head[3];
        bs13_worm_socket(b, 4, head);
        if (head[2] >= floor - 128 || d->wz >= floor) {
            d->worm_appearance_t = 0;
            bs13_worm_anim(d, "Bs13B_Appearance1_wam_M", "H_Bs13B_Appearance1_wam_H", 0);
            bs13_fx(d, "bs13_blooming", d->intro_head_center[0], d->intro_head_center[1], d->intro_head_center[2]);
            bs13_fx_surface(d, "bs13_penetrate", b->plane_x, head[1], floor, 1.5f, 0);
            bs13_se(d, "bs13b_floor_apr");
        }
        return;
    }
    const float a = d->worm_appearance_t;
    d->worm_appearance_t += dt;
    if (a < .7f && d->worm_appearance_t >= .7f) bs13_se(d, "bs13b_open");
    /* Keep both layers on the appearance clock across fractional-frame cuts. */
    if (a < 2.2f && d->worm_appearance_t >= 2.2f) {
        bs13_worm_anim(d, "Bs13B_AppearanceStay_M", "H_Bs13B_AppearanceStay_H", 1);
        d->wmain_t = d->whead_t = d->worm_appearance_t - 2.2f;
    } else if (a < 1 && d->worm_appearance_t >= 1) {
        bs13_worm_anim(d, "Bs13B_Appearance2_wam_M", "H_Bs13B_Appearance2_wam_H", 0);
        d->wmain_t = d->whead_t = d->worm_appearance_t - 1;
    }
    if (d->worm_appearance_t >= 2.2f && d->wz >= floor)
        colo_wurm_cinema_notify(&d->wurm_cine, COLO_WURM_END_APPEARING);
}

static inline int bs13_update(BossBs05 *b, Player *p, Enemies *enemies, AudioMixer *mixer, int *health, float dt) {
    (void)enemies;
    (void)mixer;
    Bs13Data *d = &b->d13;
    b->absorb_level = -1;
    b->slow_t = fmaxf(0, b->slow_t - dt);
    if (b->slow_delay > 0 && (b->slow_delay -= dt) <= 0) b->slow_t = .01f, b->slow_speed = 0;
    if (b->xel_life > 0) {  /* the absorbed xels flying to Beck */
        b->xel_life = fmaxf(0, b->xel_life - dt);
        b->xel_speed += 4000 * dt;
        const float dy = p->y - b->xel_pos[1], dz = p->z + 64 - b->xel_pos[2];
        const float distance = sqrtf(dy * dy + dz * dz);
        const float fraction = distance > 0 ? fminf(1, b->xel_speed * dt / distance) : 1;
        b->xel_pos[1] += dy * fraction;
        b->xel_pos[2] += dz * fraction;
        if (fraction == 1) {
            b->xel_life = 0;
            if (b->slow_t > .01f && b->slow_speed > 0) b->slow_delay = .01f;  /* PickupXel.GiveTo: StartResorptionSlow */
        }
    }
    if (b->state == BS05_IDLE || !b->trinity) return 0;
    b->t += dt;
    b->state_t += dt;
    const float phase_before = d->phase_t;
    /* The camera can end before a high catch has finished falling; let Trinity settle during EffectClear. */
    if (d->phase != BS13_PHASE_SEED_FINISH && !(d->phase == BS13_PHASE_CORE && d->core_hit) && (b->state != BS05_DEAD || d->final_reveal)) d->phase_t += dt;
    d->anim_t += dt;
    b->flash = fmaxf(0, b->flash - dt);
    for (int k = 0; k < BS13_SEGMENTS; k++) d->seg_flash[k] = fmaxf(0, d->seg_flash[k] - dt);
    if (d->anim_next && d->anim_t >= d->anim_len) {
        const char *next = d->anim_next;
        bs13_anim(d, next, 1);
    }
    if (!d->sockets_valid) {
        d->center[0] = d->core[0] = b->plane_x;
        d->center[1] = d->core[1] = b->y;
        d->center[2] = d->core[2] = b->z;
    }
    bs13_floor_update(b, dt);
    bs13_xels_update(b, p, dt);
    bs13_clear_shots(b, p);
    if (b->state == BS05_DEAD) return 0;
    /* HealWeaken: 20 a second after 3 s */
    if (d->weak) {
        b->weak_t += dt;
        if ((d->heal_t -= dt) <= 0) {
            b->weaken -= BS13_HEAL;
            d->heal_t += 1.0f;
            if (b->weaken <= 0) b->weaken = 0, d->weak = 0;
        }
    }
    for (int k = 0; k < BS13_SEGMENTS; k++)
        if (d->seg_weak[k] && (d->seg_heal[k] -= dt) <= 0) {
            d->seg_weaken[k] -= BS13_HEAL;
            d->seg_heal[k] += 1.0f;
            if (d->seg_weaken[k] <= 0) d->seg_weaken[k] = 0, d->seg_weak[k] = 0;
        }
    if (b->state == BS05_INTRO) {
        bs13_intro_step(b, p, dt);
        bs13_refresh_cloud_sockets(b);
        return 0;
    }
    switch (d->phase) {
    case BS13_PHASE_CLOUD_DEAD:
        bs13_demo_core_update(b);
        bs13_wurm_stage_player(d, p, dt);
        return 0;
    case BS13_PHASE_WORM_INTRO:
        if (d->wurm_cine.notify >= COLO_WURM_START_APPEARING && d->wurm_cine.notify < COLO_WURM_READY &&
            d->wstate != BS13_W_IN_WALL)
            bs13_worm_appearance_update(b, dt);
        if (d->wurm_cine.notify == COLO_WURM_START_BATTLE) {
            d->phase = BS13_PHASE_WORM;
            d->phase_t = 0;
            bs13_worm_select(b, *health);
            bs13_worm_ready(b);
        }
        bs13_refresh_worm_sockets(b);
        if (d->wstate != BS13_W_IN_WALL) bs13_worm_splashes(b);
        return 0;
    case BS13_PHASE_WORM_DEAD:
        if (d->wstate == BS13_W_IN_WALL || d->wstate == BS13_W_COLLAPSE ||
            (d->wstate == BS13_W_EMERGE && d->wafter == BS13_W_COLLAPSE)) {
            bs13_worm_update(b, *health, dt);
            bs13_refresh_worm_sockets(b);
            bs13_worm_splashes(b);
            if (d->wstate == BS13_W_EMERGE) bs13_worm_hurt(b, p);
            if (!d->worm_model) d->spine_valid = d->foot_center_valid = 0;
            if (d->wstate != BS13_W_COLLAPSE) return 0;
            const int campaign = bs13_campaign_core(d);
            const float handoff = campaign ? BS13_CORE_HANDOFF : BS13_WORM_COLLAPSE;
            if (d->wstate_t >= handoff) {
                bs13_start_core(b, p);
                if (campaign) d->phase_t = d->wstate_t - handoff;
            }
            return 0;
        }
        /* fallthrough */
    case BS13_PHASE_WORM: {
        if (d->phase == BS13_PHASE_WORM) b->fight_t += dt;
        const int dash = p->dead_time <= 0 && bs13_dash_active(p);
        const int old_state = d->wstate, old_facing = d->wfacing, feet = bs13_alive_segments(d);
        d->beck_y = p->y;
        float prev[BS13_SEGMENTS][3];
        if (dash)
            for (int k = 0; k < BS13_SEGMENTS; k++) bs13_worm_shell_center(b, k, prev[k]);
        bs13_worm_update(b, *health, dt);
        bs13_refresh_worm_sockets(b);
        bs13_worm_splashes(b);
        bs13_beam_fire(b, dt);
        if (!dash) d->rush_absorbed = 0;
        const int rush = d->wstate == BS13_W_MOVE || (d->wstate == BS13_W_EMERGE && d->wafter == BS13_W_MOVE);
        const unsigned head = 1u << BS13_SEGMENTS;
        unsigned parts = 0, lost = 0;
        float boxes[BS13_SEGMENTS + 1][4];
        for (int k = 0; k <= BS13_SEGMENTS; k++) {
            const unsigned bit = 1u << k;
            if (!(((unsigned)d->segments | head) & bit) || !bs13_worm_part_out(b, k)) continue;
            bs13_worm_box(b, k, boxes[k]);
            parts |= bit;
        }
        bs13_worm_shots(b, p, (const float (*)[4])boxes, parts, *health);
        if (dash) {
            for (;;) {
                int next = -1;
                float first = 2;
                for (int k = 0; k < BS13_SEGMENTS; k++) {
                    if (!(parts & (unsigned)d->segments & (1u << k)) || !d->seg_weak[k]) continue;
                    float dy = 0, dz = 0;
                    if (old_state == d->wstate && old_facing == d->wfacing) {
                        dy = (boxes[k][0] + boxes[k][2]) * .5f - prev[k][1];
                        dz = (boxes[k][1] + boxes[k][3]) * .5f - prev[k][2];
                    }
                    const float t = bs13_worm_dash_entry(p, boxes[k], dy, dz);
                    if (t < first) first = t, next = k;
                }
                if (next < 0) break;
                bs13_worm_lose_segment(b, next);
                lost |= 1u << next;
            }
        }
        if (rush && lost) {
            d->rush_absorbed |= lost;
            if (d->rush_absorbed == BS13_WORM_ALL) bs13_fine_play(d, BS13_FINE_SEGMENTS);
        }
        if ((parts & head) && d->weak && bs13_absorb_box(b, p, boxes[BS13_SEGMENTS])) {
            b->absorb_level = enemy_resorption_level(b->weak_t);
            d->weak = 0;
            if (*health - (int)b->weaken > 0) {
                *health -= (int)b->weaken;
                b->weaken = 0;
                b->invincible = .5f;
            } else {  /* the worm collapses */
                *health = 0;
                bs13_worm_defeat(b);
                return 1;
            }
        } else bs13_worm_hurt(b, p);
        if (lost) {
            bs13_worm_feet_lost(b, feet);
            bs13_refresh_worm_sockets(b);
        }
        if (!d->worm_model) d->spine_valid = d->foot_center_valid = 0;  /* legacy draw supplies the next pose */
        return b->absorb_level >= 0;
    }
    case BS13_PHASE_CORE:
        if (d->core_hit) {
            if (b->slow_t <= 0) bs13_start_final(b);
        } else if (bs13_core_dash(d, p, phase_before)) {
            d->core_hit = 1;
            bs13_death_slow(b);
            b->slow_t = BS13_SEED_SLOW;
        }
        return 0;
    case BS13_PHASE_SEED_FINISH:
        return 0;
    case BS13_PHASE_FINAL:
        bs13_final_update(b, phase_before);
        return 0;
    default: break;
    }
    /* ---- the cloud ---- */
    b->fight_t += dt;
    const float t = b->state_t, before = t - dt;
#define BS13_AT(x) (before < (x) && t >= (x))
    switch (b->state) {
    case BS13_C_STAY:  /* Sleep(StayTime), GotoNextAction */
        if (t >= 1.0f) bs13_next_action(b);
        break;
    case BS13_C_TURN:
        if (d->step == 0 && t >= .25f) {
            b->facing = -b->facing;
            d->step = 1;
            bs13_anim(d, d->barrier > 1 ? "Bs13A_TurnOut" : "Bs13A_TurnOut_sml", 0);
        } else if (d->step == 1 && t >= .25f + .2333f) {
            const int next = d->turn_return;
            if (next == BS13_C_STANDBY) {
                bs05_state(b, BS13_C_STANDBY);
                bs13_move_anim(d);
            } else if (next == BS13_C_A_SIGN_ABSORB) {
                bs05_state(b, BS13_C_A_SIGN_ABSORB);
                d->floor_allow_down = 0;
                bs13_floor_type(b, b->facing < 0 ? 3 : 2);
                d->step = 0;
                bs13_anim_then(d, "Bs13A_AbsorptionStart_Air", 1.15f, bs13_size_clip(d, "Bs13A_Absorption_Air5", "Bs13A_Absorption_Air1"));
            } else bs13_attack(b, next);
        }
        break;
    case BS13_C_STANDBY: {
        if (!d->allow[0] && !d->allow[1]) {
            d->allow[0] = fabsf(d->goal[0] - b->y) >= 1;
            d->allow[1] = fabsf(d->goal[1] - b->z) >= 1;
        }
        if (bs13_move(b, dt)) {
            const int face = bs13_attack_facing(d), attack = d->attack_step;
            if (face && face != b->facing) bs13_turn(b, attack);
            else bs13_attack(b, attack);
        }
        break;
    }
    /* GroStag: the sign (.65, FinishAnim), a xel every ReSepAbsorbSpanTime .55 */
    case BS13_C_G_SEP:
        if (BS13_AT(.65f)) bs13_se(d, "bs13_mouth_open");
        if (t >= .9333f) {
            const int due = 1 + (int)((t - .9333f) / .55f);
            while (d->sep_idx < due && d->sep_idx < 10) bs13_ground_separation(b);
            if (d->sep_idx >= 10 && t >= .9333f + 9 * .55f + .55f) {  /* WaitAbsorb (0), SignAbsorb */
                d->emission = 0;
                bs05_state(b, BS13_C_G_SIGN_ABSORB);
                bs13_anim(d, bs13_size_clip(d, "Bs13A_Separation_Ground5", "Bs13A_Separation_Ground1"), 1);
            }
        }
        break;
    case BS13_C_G_SIGN_ABSORB:  /* Sleep .5, AbsorptionStart, .15 SE, .85, FinishAnim, .1, Sleep .5 */
        if (BS13_AT(.5f)) bs13_anim_then(d, "Bs13A_AbsorptionStart_Ground", 1.15f, "Bs13A_Absorption_Ground1");
        if (BS13_AT(.65f)) bs13_se(d, "bs13_turn");
        if (t >= .5f + 1.15f + .1f + .5f) {
            bs05_state(b, BS13_C_G_ABSORB);
            d->step = 0;
        }
        break;
    case BS13_C_G_ABSORB: {
        const int due = 1 + (int)(t / .55f);
        while (d->step < due && d->sep_idx > 0) {
            bs13_ground_absorb(b);
            d->step++;
        }
        if (d->sep_idx <= 0 && t >= .55f * (float)d->step) {
            bs05_state(b, BS13_C_G_END);
            bs13_anim(d, bs13_size_clip(d, "Bs13A_Absorption_Ground5", "Bs13A_Absorption_Ground1"), 1);
        }
        break;
    }
    case BS13_C_G_END:  /* Sleep(AbsorbEndTime 1.5), AbsorptionReturn_Ground */
        if (BS13_AT(1.5f)) bs13_anim(d, "Bs13A_AbsorptionReturn_Ground", 0);
        if (t >= 1.5f + .6167f) {
            if (d->ground_volley_clean) bs13_fine_play(d, BS13_FINE_GROUND);
            bs13_stay(b);
        }
        break;
    /* AirMove: the sign .5 + SeparationStart_Air, across dropping xels, a turn, back absorbing them */
    case BS13_C_A_SIGN:
        if (BS13_AT(.5f)) bs13_anim(d, "Bs13A_SeparationStart_Air", 0);
        if (t >= .5f + 1.9833f) {
            bs05_state(b, BS13_C_A_SEP);
            bs13_se(d, "bs13_mouth_open");
            d->last_xel = d->last_barrier = b->y;
            bs13_goal(d, b->facing > 0 ? d->limits[1] : d->limits[0], b->z, 500, 3000);
            d->allow[0] = 1;
            d->allow[1] = 0;
            d->floor_allow_down = 1;
            /* SafetyZoneKill: two xels down under it */
            bs13_xel(d, BS13_XEL_SEP, b->y, b->z - BS13_RADIUS, 0, -1, 0);
            bs13_xel(d, BS13_XEL_SEP, b->y - b->facing * BS13_RADIUS, b->z - BS13_RADIUS, 0, -1, 0);
            bs13_anim(d, bs13_size_clip(d, "Bs13A_Separation_Air5", "Bs13A_Separation_Air1"), 1);
        }
        break;
    case BS13_C_A_SEP: {
        const int done = bs13_move(b, dt);
        while (fabsf(d->last_xel - b->y) >= 60) {  /* XelSeparationAirMove */
            d->last_xel += 60 * b->facing;
            bs13_sign(b);
            bs13_xel(d, BS13_XEL_FALL, d->last_xel, b->z - BS13_RADIUS, 0, -1, 0);
        }
        bs13_barrier_distance(b, 1);
        if (done) {
            d->emission = 0;
            bs13_anim(d, bs13_size_clip(d, "Bs13A_Separation_Air5", "Bs13A_Separation_Air1"), 1);
            bs13_turn(b, BS13_C_A_SIGN_ABSORB);
        }
        break;
    }
    case BS13_C_A_SIGN_ABSORB:  /* .22 SE, FinishAnim(AbsorptionStart_Air), Sleep(AbsorbSignTime 1) */
        if (BS13_AT(.22f)) bs13_se(d, "bs13_turn");
        if (t >= 1.15f + 1.0f) {
            bs05_state(b, BS13_C_A_ABSORB);
            d->floor_allow_down = 1;
            d->last_xel = d->last_barrier = b->y;
            bs13_goal(d, b->facing > 0 ? d->limits[1] : d->limits[0], b->z, 500, 3000);
            d->allow[0] = 1;
            d->allow[1] = 0;
        }
        break;
    case BS13_C_A_ABSORB: {
        const int done = bs13_move(b, dt);
        while (fabsf(d->last_xel - b->y) >= 60) {  /* XelAbsorbAirMove: up from the floor */
            d->last_xel += 60 * b->facing;
            bs13_xel(d, BS13_XEL_ABSORB, d->last_xel, bs13_floor_at(d, d->last_xel), 0, 1, BS13_RADIUS + 320);
        }
        bs13_barrier_distance(b, 0);
        if (done) {
            bs05_state(b, BS13_C_A_END);
            bs13_anim(d, "Bs13A_AbsorptionReturn_Air", 0);
        }
        break;
    }
    case BS13_C_A_END:
        if (t >= .6667f) bs13_stay(b);
        break;
    /* Rotation: the bowl, SeparationStart_All, round 360 at 67.5 a second, back */
    case BS13_C_R_SIGN:
        if (BS13_AT(.5f)) bs13_anim(d, "Bs13A_SeparationStart_All", 0);
        if (BS13_AT(.5f + 1.05f)) bs13_se(d, "bs13_mouth_open");
        if (t >= .5f + 1.2f) {
            bs05_state(b, BS13_C_R_SEP);
            d->angle = d->angle_count = d->last_barrier_angle = 0;
            d->angle_dir = p->y < b->y ? 1.0f : -1.0f;  /* CalcSepAbsorbAngleMoveLR */
            d->last_angle = -d->angle_dir * 10;
            bs13_anim(d, bs13_size_clip(d, "Bs13A_Separation_All5", "Bs13A_Separation_All1"), 1);
        }
        break;
    case BS13_C_R_SEP:
    case BS13_C_R_ABSORB: {
        const int sep = b->state == BS13_C_R_SEP;
        const float add = (d->weak ? 67.5f / 1.5f : 67.5f) * d->angle_dir * dt;  /* UpdateSepAbsorbAngle */
        d->angle += add;
        d->angle_count += fabsf(add);
        bs13_barrier_angle(b, sep);
        while (fabsf(d->last_angle - d->angle) >= 10) {
            d->last_angle += 10 * d->angle_dir;
            float dir[2];
            bs13_rotation_dir(d->last_angle, dir);
            if (sep) {
                bs13_sign(b);
                bs13_xel(d, BS13_XEL_SEP, b->y, b->z, dir[0], dir[1], 0);
            } else {
                float y = b->y + dir[0] * 1500, z = b->z + dir[1] * 1500;
                const float ky = dir[0] > 0 ? (d->walls[1] - b->y) / dir[0] : dir[0] < 0 ? (d->walls[0] - b->y) / dir[0] : 1e9f;
                const float kz = dir[1] < 0 ? (d->ground - b->z) / dir[1] : (d->ceil - b->z) / fmaxf(dir[1], 1e-6f);
                const float k = fminf(1500, fminf(ky, kz));
                y = b->y + dir[0] * k;
                z = b->z + dir[1] * k;
                bs13_xel(d, BS13_XEL_ABSORB, y, z, -dir[0], -dir[1], BS13_RADIUS + 50);
            }
        }
        if (d->angle_count >= 360) {
            if (sep) {
                d->emission = 0;
                bs05_state(b, BS13_C_R_SIGN_ABSORB);
                bs13_anim_then(d, "Bs13A_AbsorptionStart_All", .8333f, "Bs13A_Absorption_All1");
            } else {
                bs05_state(b, BS13_C_R_END);
                bs13_floor_type(b, 7);
                bs13_anim(d, bs13_size_clip(d, "Bs13A_Absorption_All5", "Bs13A_Absorption_All1"), 1);
            }
        }
        break;
    }
    case BS13_C_R_SIGN_ABSORB:  /* Sleep(AbsorbSignTime .1) */
        if (t >= .1f) {
            bs05_state(b, BS13_C_R_ABSORB);
            d->angle = d->angle_count = d->last_barrier_angle = 0;
            d->angle_dir = -d->angle_dir;
            d->last_angle = -d->angle_dir * 10;
        }
        break;
    case BS13_C_R_END:  /* Sleep(AbsorbEndTime 1.5), AbsorptionReturn_All */
        if (BS13_AT(1.5f)) bs13_anim(d, "Bs13A_AbsorptionReturn_All", 0);
        if (t >= 1.5f + .4f) bs13_stay(b);
        break;
    default: break;
    }
#undef BS13_AT
    /* Beck: the barrier refracts, else the hits weaken it; touching it hurts; a dash absorbs it weakened */
    bs13_refresh_cloud_sockets(b);
    float box[4];
    bs13_cloud_box(b, box);
    if (bs13_cloud_hittable(b)) bs13_cloud_shots(b, p, box, *health);
    if (d->weak && bs13_absorb_box(b, p, box)) {
        b->absorb_level = enemy_resorption_level(b->weak_t);
        d->weak = 0;
        if (*health - (int)b->weaken > 0) {
            *health -= (int)b->weaken;
            b->weaken = 0;
            b->invincible = .5f;
            if (*health <= BS13_HEALTH / 2 && d->table_type != 2) {  /* SetSelectActionPattern */
                d->table_type = 2;
                d->table_len = 0;
            }
        } else {
            *health = BS13_HEALTH;  /* the worm's gauge */
            b->weaken = 0;
            bs13_cloud_dies(b);
        }
        return 1;
    }
    float pb[4];
    player_box(p, pb);
    if (!d->weak && p->dead_time <= 0 && player_vulnerable(p) && pb[0] < box[2] - 10 && pb[2] > box[0] + 10 &&
        pb[1] < box[3] - 10 && pb[3] > box[1] + 10)
        player_hurt_combat(p, BS13_CONTACT_DAMAGE, d->center[1]);
    return 0;
}

static inline void bs13_ready_cloud(BossBs05 *b, Player *p) {
    Bs13Data *d = &b->d13;
    p->y = p->previous_y = BS13_BECK_Y;
    p->z = p->previous_z = d->ground;
    player_add_event(p, PEV_WARP, p->y, p->z, p->plane_x);
    d->talk = 0;
    d->warp_beck = 0;
    b->intro_t = bs05_card_end(b);
    b->d7.card_skipped = 1;
    b->card_frame = -3;
    b->plane_x = b->level ? b->level->plane_x : 0;
    b->y = d->limits[1] - 87.5f;
    b->z = d->ground + BS13_RADIUS + 10;
    bs13_stay(b);
}

/* Boss Rush setup. MN9_BS13_WORM=1 starts at the Wurm; 2 starts at its collapse and playable core. */
static inline void bs13_debug_fight(BossBs05 *b, Player *p, int *health) {
    bs13_ready_cloud(b, p);
    Bs13Data *d = &b->d13;
    const char *worm = getenv("MN9_BS13_WORM");
    if (worm && (*worm == '1' || *worm == '2')) {
        bs13_worm_spawn(b, health);
        d->phase = BS13_PHASE_WORM;
        bs13_worm_ready(b);
    }
    if (worm && *worm == '2') {
        *health = 0;
        bs13_worm_defeat(b);
    }
}

static inline int bs13_pose(const BossBs05 *b, const char **clip, float *time, int *loop, float model[12]) {
    const Bs13Data *d = &b->d13;
    if (b->state == BS05_IDLE || d->phase != BS13_PHASE_CLOUD) return 0;
    *clip = bs13_cloud_size_clip(d->anim ? d->anim : "Bs13A_Stay", d->barrier > 1);
    *time = d->anim_t;
    *loop = d->anim_loop;
    /* UpdateRotation yaw +/-90 plus Bs13A_body1 RotOrigin yaw -90. The All clips turn the face
       towards -X themselves; the left-facing AnimTree mirrors that turn before applying actor yaw. */
    const int left = b->facing < 0 && (!d->cloud_model || d->cloud_model->mirror);  /* old packs have no mirrored pose */
    const float side = left ? -1.0f : 1.0f;
    const float m[12] = {side, 0, 0, 0, side, 0, 0, 0, 1, b->plane_x, b->y, b->z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* A model at (y, z) looking at the camera turned 30 degrees towards `facing` (the Bs13 meshes face their +Y). */
static inline void bs13_face_model(const BossBs05 *b, float y, float z, int facing, float model[12]) {
    const float side = facing > 0 ? 1.0f : -1.0f, a = 30.0f * .017453293f, s = cosf(a), c = sinf(a) * side;
    const float m[12] = {c, s, 0, -s, c, 0, 0, 0, 1, b->plane_x, y, z};
    memcpy(model, m, sizeof(m));
}

/* The intermediate scene owns the Cloud's actor; the final seed normally uses the native death particles. */
static inline int bs13_core_pose(const BossBs05 *b, const char **clip, float *time, int *loop, float model[12]) {
    const Bs13Data *d = &b->d13;
    if (!b->trinity || b->state == BS05_IDLE) return 0;
    const float t = d->phase_t;
    if (d->phase == BS13_PHASE_CLOUD_DEAD) {
        /* FinishAnim precedes Sleep(1): don't draw the clamped last frame during the handoff. */
        const int stage = bs13_demo_core_pose(d, clip, time, loop, model);
        return stage < BS13_DEMO_CORE_EXIT || (stage == BS13_DEMO_CORE_EXIT && *time < BS13_DEMO_CORE_IN - 1e-6f);
    }
    if (d->phase == BS13_PHASE_CORE && d->core_fx < 0) {
        float at[3];
        bs13_core_position(b, at);
        *clip = "Bs13A_CoreFly";
        *time = t;
        *loop = 1;
        bs13_face_model(b, at[1], at[2], -1, model);
        model[9] = at[0];
        return 1;
    }
    return 0;
}

/* Port choice: her knees and toes reach up to 5.5 below the mesh origin while she kneels. */
#define BS13_TRINITY_KNEEL_LIFT 5.5f

static inline int bs13_trinity_pose(const BossBs05 *b, const char **clip, float *time, int *loop, float model[12]) {
    const Bs13Data *d = &b->d13;
    if (!b->trinity || d->phase != BS13_PHASE_FINAL || !d->final_reveal || d->phase_t < BS13_TRINITY_APPEAR) return 0;
    const float t = d->phase_t, land = bs13_trinity_land(d);
    float z = d->trinity_origin[2];
    if (t < BS13_TRINITY_OPEN) {
        *clip = "BS13C_Pose";
        *time = 0;
        *loop = 1;
    } else if (t < BS13_TRINITY_FALL) {
        *clip = "BS13C_Open";
        *time = t - BS13_TRINITY_OPEN;
        *loop = 0;
    } else if (t < land) {
        *clip = "BS13C_Floating";
        *time = t - BS13_TRINITY_FALL;
        *loop = 1;
        z = fmaxf(d->ground + BS13_TRINITY_KNEEL_LIFT, z - bs13_trinity_drop(*time));
    } else {
        const int landed = t >= land + BS13_TRINITY_LANDING_TIME;
        *clip = landed ? "BS13C_LandingLoop" : "BS13C_Landing";
        *time = t - (landed ? land + BS13_TRINITY_LANDING_TIME : land);
        *loop = landed;
        z = d->ground + BS13_TRINITY_KNEEL_LIFT;
    }
    /* SetFaceLR(false, true): body forward (+Y in the mesh) points along world -Y. */
    const float m[12] = {-1, 0, 0, 0, -1, 0, 0, 0, 1, d->trinity_origin[0], d->trinity_origin[1], z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* port: her closed pose is wider than the flower, so a strand of hair and her fingers stuck out of it. She is drawn once
   the petals part; until then only the flower attached to her is. */
#define BS13_TRINITY_INSIDE .45f
static inline int bs13_trinity_inside(const BossBs05 *b) {
    return b->d13.phase_t < BS13_TRINITY_OPEN + BS13_TRINITY_INSIDE;
}

/* port: controller rumble, which the original has only for damage. The impacts follow the sounds queued this frame
   (bs13_effects plays them later in it), longer movements rumble for as long as they last. Call after
   trinity_wurm_cinema. */
static inline GameRumbleCue bs13_sound_rumble(const char *name) {
    static const struct { const char *name; GameRumbleCue cue; } cues[] = {
        {"bs13_floor_in", RUMBLE_THUD},          /* the cloud out of the floor, its core back into it */
        {"bs13_rush", RUMBLE_HIT}, {"bs13_bite", RUMBLE_HEAVY},  /* the intro's lunge at Beck */
        {"bs13_mouth_open", RUMBLE_LIGHT},       /* a cloud attack begins */
        {"bs13_out", RUMBLE_HEAVY},              /* the cloud dies */
        {"bs13_move_floor", RUMBLE_HIT},         /* its core dives */
        {"bs13b_floor_apr", RUMBLE_HEAVY},       /* the worm's head breaks through the floor */
        {"bs13b_open", RUMBLE_THUD},             /* the bud on it opens */
        {"bs13b_wall_in", RUMBLE_THUD},          /* the end of a rush */
        {"bs13b_drop", RUMBLE_THUD},             /* it lands after losing a foot */
        {"bs13b_herald", RUMBLE_HIT},            /* the sign of the spray and the beam */
        {"bs13b_discharge", RUMBLE_LIGHT},       /* every shot of the spray */
        {"bs13b_out", RUMBLE_HEAVY},             /* its head bursts */
        {"bs13b_purify", RUMBLE_THUD},           /* Trinity appears */
    };
    for (unsigned i = 0; i < sizeof(cues) / sizeof(*cues); i++)
        if (!strcmp(name, cues[i].name)) return cues[i].cue;
    return RUMBLE_NONE;
}

/* Whether a clock advanced by dt just passed a multiple of span. */
static inline int bs13_beat(float t, float dt, float span) {
    return floorf(t / span) > floorf((t - dt) / span);
}

static inline GameRumbleCue bs13_rumble(const BossBs05 *b, float dt) {
    const Bs13Data *d = &b->d13;
    GameRumbleCue cue = RUMBLE_NONE;
    if (!b->trinity || b->state == BS05_IDLE) return cue;
    for (int i = 0; i < d->se_count; i++) game_rumble_offer(&cue, bs13_sound_rumble(d->se[i]));
    if (d->phase == BS13_PHASE_CLOUD_DEAD && d->core_stage == BS13_DEMO_CORE_VIBRATE) game_rumble_offer(&cue, RUMBLE_LIGHT);
    const ColoWurmCinema *c = &d->wurm_cine;
    if (d->phase == BS13_PHASE_WORM_INTRO) {
        /* The floor trembles before she shows, shakes while she rises and unfolds, then she roars. */
        const float t = d->worm_appearance_t;
        if (c->step == COLO_WURM_CINE_APPROACH || c->step == COLO_WURM_CINE_TRACK_START)
            game_rumble_offer(&cue, RUMBLE_LIGHT);
        else if (c->step == COLO_WURM_CINE_RISE)
            game_rumble_offer(&cue, t < 0 ? d->wstate_t < .5f ? RUMBLE_LIGHT : RUMBLE_HIT :
                              t < 1.2f ? RUMBLE_THUD : t < 2.2f ? RUMBLE_HIT : RUMBLE_NONE);
        else if (c->step == COLO_WURM_CINE_TALK14 && c->t < 2.5f)
            game_rumble_offer(&cue, c->t < 1.5f ? RUMBLE_THUD : RUMBLE_HIT);
    }
    if (d->phase != BS13_PHASE_WORM && d->phase != BS13_PHASE_WORM_DEAD) return cue;
    if (d->wstate == BS13_W_EMERGE)
        game_rumble_offer(&cue, d->wstate_t < .5f && d->wafter != BS13_W_COLLAPSE ? RUMBLE_LIGHT : RUMBLE_HIT);
    else if (d->wstate == BS13_W_MOVE && !d->wfall && !d->worm_turn && bs13_beat(d->wstate_t, dt, .2f))
        game_rumble_offer(&cue, RUMBLE_LIGHT);
    else if (d->wstate == BS13_W_COLLAPSE)
        game_rumble_offer(&cue, d->wstate_t < BS13_CORE_HANDOFF - 1 ? RUMBLE_LIGHT : RUMBLE_HIT);
    if (d->beam == 2) game_rumble_offer(&cue, bs13_beat(d->wstate_t, dt, .5f) ? RUMBLE_HIT : RUMBLE_LIGHT);
    return cue;
}

static inline int bs13_trinity_bud(const BossBs05 *b, const char **clip, float *time, int *loop) {
    const float t = b->d13.phase_t;
    if (t < BS13_TRINITY_APPEAR || t >= BS13_TRINITY_FALL) return 0;
    const int open = t >= BS13_TRINITY_OPEN;
    *clip = open ? "Bs13C_BudOpen" : "Bs13C_BudClose";
    *time = t - (open ? BS13_TRINITY_OPEN : BS13_TRINITY_APPEAR);
    *loop = 0;
    return 1;
}

/* MN9Bs13DemoBudPawn.StateOpen: Bs13_Bud_UVcontrol falls from 1 to 0 over FlowerTime. The material adds it, less .7,
   to the opening mask's U: closed petals are solid, and they dissolve while the flower opens. */
#define BS13_WORM_BUD_TIME 1.1667f
static inline float bs13_petal_offset(const BossBs05 *b, int worm) {
    const Bs13Data *d = &b->d13;
    const float open = worm ? d->worm_appearance_t / BS13_WORM_BUD_TIME :
                              (d->phase_t - BS13_TRINITY_OPEN) / BS13_TRINITY_OPEN_TIME;
    return .3f - fminf(fmaxf(open, 0), 1);
}

/* The worm: Main's clip, the head's and the segments' overlays (bone flags 1 / 2), its model and section mask. */
static inline int bs13_worm_pose(const BossBs05 *b, const char **main, float *main_t, int *main_loop, const char **head,
                                 float *head_t, int *head_loop, const char **foot, float *foot_t, float model[12],
                                 uint32_t *body) {
    const Bs13Data *d = &b->d13;
    if (!b->trinity || b->state == BS05_IDLE || d->phase < BS13_PHASE_WORM_INTRO || d->phase > BS13_PHASE_WORM_DEAD ||
        d->wstate == BS13_W_IN_WALL || !d->wmain)
        return 0;
    *main = d->wmain;
    *main_t = d->wmain_t;
    *main_loop = d->wmain_loop;
    *head = d->whead;
    *head_t = d->whead_t;
    *head_loop = d->whead_loop;
    *foot = d->wfoot ? d->wfoot : "F_Bs13B_Stay5_F";
    *foot_t = d->wfoot_t;
    bs13_worm_model(b, model);
    *body = CHAR_BODY_NORMAL | ((uint32_t)d->segments << CHAR_SEGMENT_SHIFT) | (1u << 28);
    return 1;
}

/* Renderer hook: after storing the attached pose, translate the detached foot branches independently of the spine.
   Foot branches are separate exported skeletons parented to the same bones as the named spine sockets. */
static inline void bs13_worm_apply_fall(const BossBs05 *b, const Character *c, float (*skin)[12], const float model[12],
                                       uint32_t *body) {
    const Bs13Data *d = &b->d13;
    if (!d->seg_detached || !c->bone_flags) return;
    for (int k = 0; k < BS13_SEGMENTS; k++) {
        float fall[3], at[3];
        if (!bs13_worm_fall_position(d, k, fall)) continue;
        int anchor = -1;
        for (uint32_t i = 0; i < c->socket_count; i++)
            if (strcmp(c->sockets[i].name, bs13_spine_names[k]) == 0) {
                anchor = (int)c->sockets[i].bone;
                break;
            }
        if (anchor < 0) continue;
        bs13_worm_part_center(b, k, at);
        const float delta[3] = {fall[0] - at[0], fall[1] - at[1], fall[2] - at[2]};
        for (uint32_t i = 0; i < c->bone_count; i++) {
            if (!(c->bone_flags[i] & BS13_WORM_FOOT_BONE)) continue;
            int parent = c->parents[i];
            while (parent >= 0 && (c->bone_flags[parent] & BS13_WORM_FOOT_BONE)) parent = c->parents[parent];
            if (parent != anchor) continue;
            for (int axis = 0; axis < 3; axis++) {
                const float *row = model + 3 * axis;
                skin[i][9 + axis] += delta[0] * row[0] + delta[1] * row[1] + delta[2] * row[2];
            }
            *body |= 1u << (CHAR_SEGMENT_SHIFT + k);
        }
    }
}

/* The appearance bud is attached to the full spine5_head socket, without the final bud's mesh yaw. */
static inline int bs13_worm_bud(const BossBs05 *b, const Character *c, const float (*skin)[12], const float parent[12],
                                 const char **clip, float *t, float model[12]) {
    const Bs13Data *d = &b->d13;
    if (d->phase != BS13_PHASE_WORM_INTRO || d->wurm_cine.notify >= COLO_WURM_READY ||
        d->worm_appearance_t >= 35.0f / 30.0f) return 0;
    if (!character_socket(c, "spine5_head", skin, parent, model + 9) ||
        !character_socket(c, "spine5_head_Aim", skin, parent, model) ||
        !character_socket(c, "spine5_head_Up", skin, parent, model + 6)) return 0;
    for (int k = 0; k < 3; k++) {
        model[k] = (model[k] - model[9 + k]) * .01f;
        model[k + 6] = (model[k + 6] - model[k + 9]) * .01f;
    }
    model[3] = model[7] * model[2] - model[8] * model[1];
    model[4] = model[8] * model[0] - model[6] * model[2];
    model[5] = model[6] * model[1] - model[7] * model[0];
    *clip = d->worm_appearance_t < 0 ? "Bs13B_BudClose" : "Bs13B_BudOpen";
    *t = fmaxf(0, d->worm_appearance_t);
    return 1;
}

/* The per-section flash is independent of the head's b->flash. */
static inline float bs13_worm_section_flash(const BossBs05 *b, uint32_t flags) {
    const unsigned section = CHAR_SEGMENT(flags);
    if (!section || (section - 1) % 8) return 0;
    const unsigned k = (section - 1) / 8;
    return k < BS13_SEGMENTS ? b->d13.seg_flash[k] / BS13_SEG_FLASH : 0;
}

/* The barrier's TeethMesh / RingMesh hide at BarrierState 1 and below. */
static inline uint32_t bs13_body(const BossBs05 *b) {
    return CHAR_BODY_NORMAL | (b->d13.barrier > 1 ? 0u : (uint32_t)CHAR_WEAPON_HIDDEN);
}

static inline void bs13_loop(AudioMixer *mixer, const char *name, int on, int *playing) {
    if (on == *playing) return;
    const int cue = audio_find_cue(mixer->cue_bank, name);
    if (on) audio_play_bank_cue(mixer, cue, 1);
    else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
    *playing = on;
}

/* The defeated worm finishes her action behind a pulsing shell (Resorption with bIsDead: ShieldEffect) until StateDead. */
static inline int bs13_worm_last_action(const BossBs05 *b) {
    const Bs13Data *d = &b->d13;
    if (d->phase != BS13_PHASE_WORM_DEAD || d->wstate == BS13_W_COLLAPSE || d->wstate == BS13_W_IN_WALL) return 0;
    float head[3];
    bs13_worm_shell_center(b, BS13_SEGMENTS, head);
    /* The ground, not bs13_floor_at: her sweep also passes the raised blocks. */
    return head[2] > d->ground - 40 && head[1] > d->walls[0] - 40 && head[1] < d->walls[1] + 40;
}

static inline void bs13_attached(EffectWorld *world, int *handle, const char *system, int on, const float at[3]) {
    if (!on) {
        if (*handle >= 0) fx_deactivate(world, *handle);
        *handle = -1;
        return;
    }
    if (!fx_alive(world, *handle)) *handle = fx_spawn_projectile(world, effects_find(world->lib, system), at);
    fx_move(world, *handle, at);
}

/* Start the retail one-shots at Center and both independently animated ring sockets. */
static inline void bs13_cloud_recovery_fx(const BossBs05 *b, EffectWorld *world) {
    const Bs13Data *d = &b->d13;
    const Character *c = d->cloud_model;
    const int tooth = fx_spawn(world, effects_find(world->lib, "bs13_recovery_tooth"), d->center);
    const int ring = effects_find(world->lib, "bs13_recovery_ring");
    float skin[128][12], model[12], time;
    const char *clip;
    int loop;
    if (!c || !c->bone_count || c->bone_count > sizeof(skin) / sizeof(skin[0]) ||
        !bs13_pose(b, &clip, &time, &loop, model) || !bs13_cloud_skin_pose(b, c, clip, time, loop, skin)) {
        fx_spawn(world, ring, d->center);
        return;
    }
    float at[3], basis[9];
    if (character_socket_frame(c, "Center", (const float (*)[12])skin, model, at, basis)) {
        fx_move(world, tooth, at);
        fx_set_basis(world, tooth, basis);
    }
    static const char *const sockets[] = {"ring1", "ring2"};
    for (unsigned k = 0; k < sizeof(sockets) / sizeof(*sockets); k++) {
        if (!character_socket_frame(c, sockets[k], (const float (*)[12])skin, model, at, basis)) continue;
        /* RelativeRotation.Roll = 16384. */
        const float rolled[] = {basis[0], basis[1], basis[2], -basis[6], -basis[7], -basis[8], basis[3], basis[4], basis[5]};
        fx_set_basis(world, fx_spawn(world, ring, at), rolled);
    }
}

static inline void bs13_effects(BossBs05 *b, EffectWorld *world, AudioMixer *mixer) {
    Bs13Data *d = &b->d13;
    if (!b->trinity) return;
    bs05_effects(b, world, mixer);  /* the absorb impact and the xels flying to Beck */
    const int fighting = b->state != BS05_IDLE && b->state != BS05_DEAD;
    const int core_active = fighting && d->phase == BS13_PHASE_CORE;
    const int worm = d->phase == BS13_PHASE_WORM || d->phase == BS13_PHASE_WORM_DEAD;
    if (mixer && mixer->cue_bank) {
        for (int k = 0; k < d->se_count; k++) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, d->se[k]), 1);
        for (int k = 0; k < d->reflect_count; k++)
            audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "shield_reflect"), 1);
        bs13_loop(mixer, "bs13_discharge", fighting && d->emission, &d->discharge_loop);
        bs13_loop(mixer, "bs13b_move", fighting && worm && d->wstate == BS13_W_MOVE, &d->worm_loop);
        bs13_loop(mixer, "bs13b_beam", fighting && d->beam == 2, &d->beam_loop);
        bs13_loop(mixer, "bs13b_core_loop", core_active && !d->core_hit &&
                  (d->wstate != BS13_W_CORE || d->phase_t >= BS13_CORE_RISE_DELAY), &d->core_loop);
    }
    d->se_count = 0;
    if (world) {
        if (core_active) {
            float at[3];
            bs13_core_position(b, at);
            for (int k = 0; k < 3; k++) at[k] += d->core_fx_offset[k];
            if (d->core_fx_pending) {
                d->core_fx = fx_spawn_projectile(world, effects_find(world->lib, "bs13_death_second"), at);
                fx_enable_overflow(world, d->core_fx);
                d->core_detail_fx = fx_spawn_projectile(world, effects_find(world->lib, "bs13_death_second_detail"), at);
                d->core_fx_pending = 0;
            }
            fx_move(world, d->core_fx, at);
            fx_move(world, d->core_detail_fx, at);
        } else {
            fx_kill(world, d->core_fx);
            fx_kill(world, d->core_detail_fx);  /* its endless mesh particles never let a deactivated system end */
            d->core_fx = d->core_detail_fx = -1;
            d->core_fx_pending = 0;
        }
        for (int k = 0; k < d->fx_count; k++) {
            if (!strcmp(d->fx[k], "bs13_recovery_tooth")) bs13_cloud_recovery_fx(b, world);
            else {
                const int fx = fx_spawn(world, effects_find(world->lib, d->fx[k]), d->fx_pos[k]);
                if (!strcmp(d->fx[k], "bs13_death_first")) fx_enable_overflow(world, fx);
                if (d->fx_scale[k] != 1) fx_set_scale(world, fx, d->fx_scale[k]);
                if (d->fx_roll[k]) fx_set_orientation(world, fx, 0, 0, d->fx_roll[k]);
            }
        }
        for (int k = 0; k < d->reflect_count; k++) {
            const float at[3] = {b->plane_x, d->reflect_pos[k][0], d->reflect_pos[k][1]};
            fx_spawn_impact(world, effects_find(world->lib, "shield_reflect"), at);
        }
        for (int k = 0; k < BS13_XELS; k++) {
            Bs13Xel *x = &d->xels[k];
            const float at[3] = {b->plane_x, x->y, x->z};
            bs13_attached(world, &x->fx, "bs13_piece", fighting && x->kind && x->kind != BS13_XEL_BEAM, at);
        }
        const float center[3] = {b->plane_x, d->center[1], d->center[2]};
        bs13_attached(world, &d->emission_fx, "bs13_emission", fighting && d->phase == BS13_PHASE_CLOUD && d->emission, center);
        float head[3];
        bs13_worm_socket(b, 4, head);
        bs13_attached(world, &d->weak_fx, "bs13_weak", fighting && d->weak, d->phase == BS13_PHASE_CLOUD ? center : head);
        const int demo_core = d->phase == BS13_PHASE_CLOUD_DEAD && d->core_stage < BS13_DEMO_CORE_GONE &&
                              !d->demo_core_floor_hit;
        bs13_attached(world, &d->demo_core_chip_fx, "bs13_core_chip", demo_core, d->demo_core_center);
        bs13_attached(world, &d->demo_core_tail_fx, "bs13_core_tail", demo_core && d->core_stage == BS13_DEMO_CORE_EXIT,
                      d->demo_core_center);
        const int showing_wurm = d->phase == BS13_PHASE_WORM_INTRO && d->wurm_cine.notify < COLO_WURM_READY;
        bs13_attached(world, &d->worm_drip_fx, "bs13_drip", fighting && ((showing_wurm && d->worm_appearance_t >= 0) ||
                      (worm && d->drip_t > 0)), showing_wurm || d->spine_valid ? d->intro_head_center : head);
        float root[3] = {0};
        const int rooted = fighting && (worm || d->phase == BS13_PHASE_WORM_INTRO) && bs13_worm_root(b, root);
        bs13_attached(world, &d->worm_root_fx, "bs13_root", rooted, root);
        bs13_attached(world, &d->worm_roar_fx, "bs13_scream", showing_wurm && d->wurm_cine.roar, d->intro_head_center);
        bs13_attached(world, &d->worm_shield_fx, "bs13_no_damage_head", fighting && bs13_worm_last_action(b),
                      d->spine_valid ? d->intro_head_center : head);
        fx_set_continuous_rate(world, d->worm_shield_fx, .5f);  /* port: three of its 229-cube shells at once, not six */
        for (int k = 0; k < BS13_SEGMENTS; k++) {
            const int flash = d->seg_flash[k] > 0;
            const int on = fighting && worm && (d->segments & (1u << k)) &&
                           (d->seg_weak[k] || flash) && bs13_worm_part_out(b, k);
            float at[3];
            bs13_worm_shell_center(b, k, at);
            bs13_attached(world, &d->seg_weak_fx[k], "bs13_weak", on, at);
            if (on) fx_set_scale(world, d->seg_weak_fx[k], flash ? 1.15f : .8f);
        }
    }
    d->fx_count = 0;
    d->reflect_count = 0;
}

#endif
