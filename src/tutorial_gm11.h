#ifndef MN9_TUTORIAL_GM11_H
#define MN9_TUTORIAL_GM11_H
/* The Tutorial's road collapse (Map10_Tutorial_Persistent00 Main_Sequence, SubSeq_Gm11_Demo and SubSeq_Gm11_NotFlag):
   Mighty No. 1 (Bs10 = MN9SkeletalMeshActorMAT_1) stands in the background and breaks three road sections with
   missiles while Beck approaches.
   - NotFlag: L_RoadParts_N, R_RoadParts_N and Gm11_N (the broken pieces) hidden; Gm11_Undisp_N (the intact road) and
     DynamicBlockingVolume_5/7/6 (BlockingVolume_N) in place. Bs10 loops Bs10_Stay (SeqAct_Interp_47).
   - MN9HostPlayerTrigger_3 / _4 touch: SubSeq_Bs10_Break_Road_Missile_0 / _1. _5 only sets a Bool that the 0.5 s
     SeqAct_Delay_8 loop polls once Bs10 stands at its third spot (SeqAct_Interp_56 Completed).
   - Each SubSeq_Bs10_Break_Road_Missile_N: Bs10 Matinee (MissileHerald, 4 x MissileLaunch, MissileReturn); events
     MissileShot_0..3 spawn three Bs10_Missile_DemoUpper at RiseMPointList_N + MN9_bs10_Missile_Fire_Cue;
     MissileShot_3 -> FallMissileSpawnStartDelay -> camera shake after MissileCameraShakeDelay, and both
     LMPointList_N / RMPointList_N spawn their six Bs10_Missile_DemoDownNoCollision_5 one per FallMissileSpawnDelay;
     both sixth spawns -> FallBreakRoadDelay: Destroy Gm11_Undisp_N + BlockingVolume_N, unhide the broken pieces,
     Gm11_FallStart (Gm11_N falls, MN9_Gm11_Bridge_Falling_Cue) and BreakRoadSmokeSpawnDelay -> Gm11_bridge_break at
     SmokeSpawnPointList_N. The fall's Completed -> SubSeq_Gm11_Fall_Finish_N (camera shake, Gm11_bridge_fell) +
     MN9_Gm11_Bridge_Fall_Cue; road 2 also plays SeqAct_Interp_4 on Fall_RingWindow_2.
   - The missile Matinee's Completed -> Bs10_Stay loop and BsRunStartDelay -> Finish -> Bs10 runs to its next spot
     (SeqAct_Interp_48 / _55 / _26, RunStart starts Bs10RunSmokeSpawn) -> turns back (_50 / _56), or is destroyed
     after the last run.
   Matinee moves are IMF_RelativeToInitial: offsets from the first key, turned by the actor's rotation when the
   Matinee starts; Euler yaw keys add to that rotation. Checkpoint rollback restores this controller and its
   movers together instead of replaying SubSeq_Gm11_Flag_1..3. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "level.h"
#include "particles.h"
#include "player.h"

#define GM11_ROADS 3
/* MN9HostPlayerTrigger_3 / _4 / _5: X 0, Z 1158.69, CylinderComponent_1 radius 111.875, half-height 1006.25. */
static const float gm11_trigger_y[GM11_ROADS] = {17334.627f, 27660.623f, 31085.992f};
#define GM11_TRIGGER_Z 1158.6865f
#define GM11_TRIGGER_RADIUS 111.875f
#define GM11_TRIGGER_HALF 1006.25f
#define GM11_PLAYER_RADIUS 34.0f
#define GM11_PLAYER_HALF 64.0f

/* Named Kismet variables (SubSeq_Gm11_Demo). */
#define GM11_FALL_SPAWN_START 0.7f    /* FallMissileSpawnStartDelay */
#define GM11_FALL_SPAWN_DELAY 0.18f   /* FallMissileSpawnDelay */
#define GM11_SHAKE_DELAY 0.9f         /* MissileCameraShakeDelay */
#define GM11_BREAK_DELAY 0.74f        /* FallBreakRoadDelay */
#define GM11_SMOKE_DELAY 0.54f        /* BreakRoadSmokeSpawnDelay */
#define GM11_RUN_START_DELAY 2.0f     /* BsRunStartDelay */
#define GM11_RISE_DESTROY 5.0f        /* RiseMissileDestroyDelay */
#define GM11_RUN_SMOKE_DELAY 0.03f    /* Bs10RunSmokeSpawnDelay */
#define GM11_RUN_SMOKE_SCALE 6.0f     /* Bs10RunSmokeDrawScale */
#define GM11_RUN_SMOKE_DY -32.0f      /* Bs10RunSmokeSpawn SeqAct_AddFloat_1 (Y) */
#define GM11_SHAKE_MISSILE 0.2f       /* CameraShakeScale_Missile */
#define GM11_SHAKE_FALL 0.25f         /* CameraShakeScale_FallRoad */
#define GM11_POLL 0.5f                /* SeqAct_Delay_8 */
/* MissileShot_0..3 in the missile Matinee (InterpData_4 / _5 / _6, 2.748 s). */
static const float gm11_shot_t[4] = {1.00f, 1.22f, 1.43f, 1.65f};
#define GM11_MISSILE_LEN 2.748167f
#define GM11_FALL_SPAWNS 6
#define GM11_T_FALL0 (1.65f + GM11_FALL_SPAWN_START)
#define GM11_T_LAST_SPAWN (GM11_T_FALL0 + (GM11_FALL_SPAWNS - 1) * GM11_FALL_SPAWN_DELAY)
#define GM11_T_SHAKE (GM11_T_FALL0 + GM11_SHAKE_DELAY)
#define GM11_T_BREAK (GM11_T_LAST_SPAWN + GM11_BREAK_DELAY)
#define GM11_T_SMOKE (GM11_T_LAST_SPAWN + GM11_SMOKE_DELAY)
#define GM11_T_RISE_GONE (1.65f + GM11_RISE_DESTROY)
#define GM11_T_RUN (GM11_MISSILE_LEN + GM11_RUN_START_DELAY)

/* Note positions: RiseMPointList_N, LMPointList_N, RMPointList_N, SmokeSpawnPointList_N, Fall_Finish emitters. */
static const float gm11_rise[GM11_ROADS][3][3] = {
    {{3275, 19334, 600}, {3366, 19269, 600}, {3366, 19373, 600}},   /* Note_48, 47, 46 */
    {{3275, 30203, 600}, {3366, 30139, 600}, {3366, 30242, 600}},   /* Note_51, 50, 28 */
    {{3275, 33147, 600}, {3366, 33083, 600}, {3366, 33186, 600}}};  /* Note_6, 5, 45 */
static const float gm11_fall_points[GM11_ROADS][2][GM11_FALL_SPAWNS][2] = {  /* x, y at z 1800 */
    {{{1036, 19240}, {840, 19144}, {670, 19120}, {479, 19062}, {292, 18983}, {-336, 18934}},    /* Note_57 23 25 20 19 87 */
     {{1230, 19461}, {977, 19581}, {716, 19685}, {484, 19694}, {299, 19758}, {-336, 19896}}},   /* Note_58 18 26 21 61 29 */
    {{{1149, 30084}, {927, 29966}, {758, 29867}, {576, 29809}, {323, 29893}, {-336, 29796}},    /* Note_38 40 39 35 34 32 */
     {{1167, 30314}, {991, 30438}, {792, 30469}, {594, 30497}, {376, 30542}, {-336, 30755}}},   /* Note_33 41 36 37 42 31 */
    {{{1223, 32723}, {1012, 32569}, {789, 32493}, {578, 32417}, {339, 32381}, {-336, 32370}},   /* Note_14 16 15 11 10 8 */
     {{1245, 33674}, {1038, 33702}, {822, 33760}, {597, 33782}, {357, 33748}, {-336, 33687}}}}; /* Note_9 17 12 13 3 7 */
#define GM11_FALL_Z 1800.0f
static const float gm11_smoke[GM11_ROADS][2][3] = {{{0, 18925, 374}, {0, 19714, 374}},   /* Note_52, Note_4 */
                                                  {{0, 29800, 374}, {0, 30589, 374}},   /* Note_55, 56 */
                                                  {{0, 32310, 374}, {0, 33920, 374}}};  /* Note_53, 54 */
static const float gm11_fell[GM11_ROADS][3] = {{-260, 19328, -316}, {-260, 30208, -316}, {-544, 33152, -893}};

/* Scalar Matinee key: InterpCurve point, mode of the segment that starts here (0 linear, 1 cubic). */
typedef struct {
    float t, v, arrive, leave;
    int curve;
} Gm11Key;

/* Gm11_N fall (InterpData_50 / _1 / _14 Z keys; Gm11_1 and Gm11_0 share the same curve). */
static const Gm11Key gm11_fall_01[] = {
    {0.0f, 0.0f, 0, 0, 1},          {0.08f, 0.0f, 0, 0, 0},           {0.117f, -7.461f, -8.11f, -8.11f, 0},
    {0.19f, -18.485f, -14.785f, -14.785f, 0}, {0.293f, -29.47f, -36.925f, -36.925f, 0}, {0.4f, -40.0f, 0, 0, 0},
    {0.523f, -59.629f, 0, 0, 0},     {0.596f, -74.976f, -726.941f, -726.941f, 1},
    {0.711f, -115.483f, -516.534f, -516.534f, 1}, {0.805f, -182.932f, -1078.591f, -1078.591f, 1},
    {0.9f, -320.0f, 0, 0, 1}};
static const Gm11Key gm11_fall_2[] = {
    {0.0f, -8.0f, 0, 0, 1},           {0.0168f, -7.461f, -8.11f, -8.11f, 0}, {0.0653f, -18.485f, -14.785f, -14.785f, 0},
    {0.1435f, -29.47f, -36.925f, -36.925f, 0}, {0.25f, -40.0f, 0, 0, 0}, {0.3734f, -59.629f, 0, 0, 0},
    {0.5266f, -212.494f, -397.329f, -397.329f, 0}, {0.6523f, -420.58f, 0, 0, 0}, {0.8f, -900.0f, 0, 0, 1}};
/* SeqAct_Interp_4 (InterpData_13, linear): Fall_RingWindow_2 Z and Euler X (roll, degrees). */
static const Gm11Key gm11_ring_z[] = {{0.0f, 0.0f, 0, 0, 0}, {0.15f, 24.0f, 0, 0, 0}, {0.35f, 24.0f, 0, 0, 0}};
static const Gm11Key gm11_ring_roll[] = {{0.0f, 0.0f, 0, 0, 0}, {0.15f, 5.625f, 0, 0, 0}, {0.35f, 33.75f, 0, 0, 0}};
#define GM11_RING_LEN 0.35f

static inline float gm11_curve(const Gm11Key *k, int n, float t) {
    if (t <= k[0].t) return k[0].v;
    for (int i = 0; i + 1 < n; i++) {
        if (t > k[i + 1].t) continue;
        const float d = k[i + 1].t - k[i].t, a = d > 0 ? (t - k[i].t) / d : 1.0f;
        if (!k[i].curve) return k[i].v + (k[i + 1].v - k[i].v) * a;
        const float a2 = a * a, a3 = a2 * a;  /* FInterpCurve CubicInterp, tangents scaled by the segment length */
        return (2 * a3 - 3 * a2 + 1) * k[i].v + (a3 - 2 * a2 + a) * k[i].leave * d + (a3 - a2) * k[i + 1].arrive * d +
               (-2 * a3 + 3 * a2) * k[i + 1].v;
    }
    return k[n - 1].v;
}

/* Bs10 Matinees. Move keys: CIM_CurveAutoClamped with zero tangents on every segment (the last key's mode is never
   used), so each segment eases in and out. dx, dy: InterpTrackMove position; yaw: Euler Z in degrees. */
typedef struct {
    float t, dx, dy, yaw;
} Gm11MoveKey;
typedef struct {
    const char *clip;
    float start;
    int loop;
} Gm11AnimKey;
typedef struct {
    const char *cue;
    float t;
} Gm11SoundKey;
typedef struct {
    float length;
    int looping;  /* SeqAct_Interp bLooping */
    const Gm11AnimKey *anims;
    int anim_count;
    const Gm11MoveKey *moves;
    int move_count;
    const Gm11SoundKey *sounds;
    int sound_count;
    float run_start;  /* RunStart event, < 0 = none */
    int loop_cue;     /* plays bs10_move_lp (looping), stopped when the Matinee ends */
} Gm11Matinee;

static const Gm11AnimKey gm11_anim_stay[] = {{"Bs10_Stay", 0.0f, 0}};
static const Gm11AnimKey gm11_anim_missile[] = {{"Bs10_MissileHerald", 0.0f, 0}, {"Bs10_MissileLaunch", 0.89f, 0},
                                                {"Bs10_MissileLaunch", 1.11f, 0}, {"Bs10_MissileLaunch", 1.33f, 0},
                                                {"Bs10_MissileLaunch", 1.55f, 0}, {"Bs10_MissileReturn", 1.76f, 0}};
static const Gm11AnimKey gm11_anim_run[] = {{"Bs10_RunShift", 0.0f, 0}, {"Bs10_RunTurn", 0.62f, 0},
                                            {"Bs10_RunLoop", 1.15f, 1}};
static const Gm11AnimKey gm11_anim_return[] = {{"Bs10_RunTurn", 0.0f, 0}, {"Bs10_RunReturn", 0.53f, 0}};
static const Gm11MoveKey gm11_move_run0[] = {  /* InterpData_52 (5 s: InterpLength unset = default) */
    {0.0f, 0, 0, 0}, {0.617f, 0, 0, 0}, {1.15f, 0, 0, -92.0f}, {5.0f, 4163.599f, -10051.811f, -92.0f}};
static const Gm11MoveKey gm11_move_run1[] = {  /* InterpData_2 */
    {0.0f, 4163.597f, -10051.811f, 0}, {0.617f, 4163.597f, -10051.811f, 0}, {1.15f, 4163.599f, -10051.811f, -92.0f},
    {2.65f, 5290.221f, -12771.715f, -92.0f}};
static const Gm11MoveKey gm11_move_run2[] = {  /* InterpData_24 */
    {0.0f, 5290.219f, -12771.713f, 0}, {0.617f, 5290.218f, -12771.713f, 0}, {1.15f, 5290.218f, -12771.713f, -92.0f},
    {2.65f, 6135.185f, -14811.639f, -92.0f}};
static const Gm11MoveKey gm11_move_return0[] = {{0.0f, 0, 0, -157.5f}, {0.533f, 0, 0, -65.017f}};  /* InterpData_47 */
static const Gm11MoveKey gm11_move_return1[] = {{0.0f, 0, 0, -157.5f}, {0.533f, 0, 0, -70.642f}};  /* InterpData_53 */
static const Gm11SoundKey gm11_snd_run0[] = {{"bs10_foot_in", 0.31f}, {"bs10_turn", 0.62f}, {"bs10_move_lp", 1.17f}};
static const Gm11SoundKey gm11_snd_run1[] = {{"bs10_foot_in", 0.33f}, {"bs10_turn", 0.62f}, {"bs10_move_lp", 1.15f}};
static const Gm11SoundKey gm11_snd_run2[] = {{"bs10_foot_in", 0.29f}, {"bs10_turn", 0.62f}, {"bs10_move_lp", 1.15f}};
static const Gm11SoundKey gm11_snd_return0[] = {{"bs10_turn", 0.0f}, {"bs10_foot_set", 0.94f}};
static const Gm11SoundKey gm11_snd_return1[] = {{"bs10_turn", 0.0f}, {"bs10_foot_set", 0.95f}};
static const Gm11SoundKey gm11_snd_missile[GM11_ROADS][2] = {
    {{"bs10_muzzle_op", 0.56f}, {"bs10_muzzle_cl", 1.76f}},
    {{"bs10_muzzle_op", 0.57f}, {"bs10_muzzle_cl", 1.85f}},
    {{"bs10_muzzle_op", 0.58f}, {"bs10_muzzle_cl", 1.84f}}};

enum { GM11_M_STAY, GM11_M_MISSILE0, GM11_M_MISSILE1, GM11_M_MISSILE2, GM11_M_RUN0, GM11_M_RETURN0, GM11_M_RUN1,
       GM11_M_RETURN1, GM11_M_RUN2, GM11_MATINEES };
#define GM11_N(a) ((int)(sizeof(a) / sizeof((a)[0])))
static const Gm11Matinee gm11_matinees[GM11_MATINEES] = {
    {1.15f, 1, gm11_anim_stay, 1, NULL, 0, NULL, 0, -1.0f, 0},  /* Interp_47 / _51 / _60 / _73 / _11 / _68 */
    {GM11_MISSILE_LEN, 0, gm11_anim_missile, 6, NULL, 0, gm11_snd_missile[0], 2, -1.0f, 0},  /* Interp_52 */
    {GM11_MISSILE_LEN, 0, gm11_anim_missile, 6, NULL, 0, gm11_snd_missile[1], 2, -1.0f, 0},  /* Interp_72 */
    {GM11_MISSILE_LEN, 0, gm11_anim_missile, 6, NULL, 0, gm11_snd_missile[2], 2, -1.0f, 0},  /* Interp_69 */
    {5.0f, 0, gm11_anim_run, 3, gm11_move_run0, 4, gm11_snd_run0, 3, 1.15f, 1},     /* Interp_48 */
    {1.5f, 0, gm11_anim_return, 2, gm11_move_return0, 2, gm11_snd_return0, 2, -1.0f, 0},     /* Interp_50 */
    {2.65f, 0, gm11_anim_run, 3, gm11_move_run1, 4, gm11_snd_run1, 3, 1.15f, 1},    /* Interp_55 */
    {1.5f, 0, gm11_anim_return, 2, gm11_move_return1, 2, gm11_snd_return1, 2, -1.0f, 0},     /* Interp_56 */
    {2.65f, 0, gm11_anim_run, 3, gm11_move_run2, 4, gm11_snd_run2, 3, 1.15f, 1}};   /* Interp_26 */

/* MN9SkeletalMeshActorMAT_1: Location, Rotation.Yaw 28672 (degrees). */
static const float gm11_bs10_start[3] = {3390.8835f, 19328.0f, 504.0f};
#define GM11_BS10_YAW 157.5f
#define GM11_BS10_ORIGIN_Z -120.0f     /* MN9SkeletalMeshActorMAT_1.OriginZ */
#define GM11_MESH_ROT_ORIGIN -90.0f    /* Bs10_Body1 / Bs10_Missile1 RotOrigin yaw -16384 */
#define GM11_BS10_RADIUS 700.0f  /* culling sphere around the actor */

/* Bs10_Missile_DemoUpper (archetype): MoveSpeedInit 3500 lasts until StateIdling's two zero Sleeps end, StateMoveStart
   caps the speed at MaxMoveSpeedStart 400, StateMove accelerates by AccelRateMove 4000 up to MaxMoveSpeed 4000 (the
   zero-length idle/sign states are folded into the first frame). Bs10_Missile_DemoDownNoCollision (archetype
   MoveSpeed 2000 = TerminalVelocity, MoveVec (0, -0.058, -1)) falls straight, bCollideWorld: its impact explodes with
   ProjExplosionTemplate eff_Explosion_large + ExplosionSound MN9_SE_bomb_Cue (the Kismet timing puts the last impact
   just before the road breaks). Meshes: MySkeletalMeshComponent Translation (0, 0, 40). */
#define GM11_RISE_SPEED0 400.0f
#define GM11_RISE_ACCEL 4000.0f
#define GM11_RISE_SPEED_MAX 4000.0f
#define GM11_DOWN_SPEED 2000.0f
#define GM11_MISSILE_MESH_Z 40.0f
#define GM11_MISSILE_LIFE 10.0f  /* MN9Shell_Bs10PropellerDynamite LifeSpan */
#define GM11_MISSILES 40
enum { GM11_RISE = 1, GM11_DOWN = 2 };

/* SeqAct_CameraShake default Shake0 (Engine.Default__SeqAct_CameraShake): OscillationDuration 1, RotOscillation
   Pitch 150 @ 40, Yaw 75 @ 30, Roll 150 @ 60 (rotator units, radians/s), random initial offsets; the instances set
   OscillationBlendInTime 0, blend out 0.2 (Default__CameraShake). */
#define GM11_SHAKE_TIME 1.0f
#define GM11_SHAKE_BLEND_OUT 0.2f
static const float gm11_shake_amp[3] = {150.0f, 75.0f, 150.0f}, gm11_shake_freq[3] = {40.0f, 30.0f, 60.0f};

/* SoundNodeAttenuation of every cue here: RadiusMin 2400 (bomb 2000), RadiusMax 4000, linear; the listener is the
   player (MN9GameViewportClient keeps PC.bIgnoreAdjustListenerLocation off). */
#define GM11_ATTEN_MIN 2400.0f
#define GM11_ATTEN_MIN_BOMB 2000.0f
#define GM11_ATTEN_MAX 4000.0f

enum { GM11_CUE_FOOT_IN, GM11_CUE_TURN, GM11_CUE_MOVE_LP, GM11_CUE_FOOT_SET, GM11_CUE_MUZZLE_OP, GM11_CUE_MUZZLE_CL,
       GM11_CUE_FIRE, GM11_CUE_FALLING, GM11_CUE_FALL, GM11_CUE_BOMB, GM11_CUES };
static const char *const gm11_cue_names[GM11_CUES] = {"bs10_foot_in", "bs10_turn", "bs10_move_lp", "bs10_foot_set",
                                                       "bs10_muzzle_op", "bs10_muzzle_cl", "bs10_missile_fire",
                                                       "gm11_falling", "gm11_fall", "bomb"};
enum { GM11_FX_BREAK, GM11_FX_FELL, GM11_FX_EXPLODE, GM11_FX_SMOKE, GM11_FXS };
static const char *const gm11_fx_names[GM11_FXS] = {"gm11_break", "gm11_fell", "explode_large", "dash_smoke"};

typedef struct {
    int kind, road;
    float pos[3], speed, age, yaw, pitch;  /* actor rotation (radians) */
} Gm11Missile;

enum { GM11_ROAD_IDLE, GM11_ROAD_RUNNING, GM11_ROAD_DONE };

typedef struct {
    Level *level;
    int active;
    /* Movers: Gm11_Undisp_N, L_RoadParts_N, R_RoadParts_N, Gm11_N, BlockingVolume_N; Fall_RingWindow_2. */
    int undisp[GM11_ROADS], left[GM11_ROADS], right[GM11_ROADS], bridge[GM11_ROADS], block[GM11_ROADS], ring;
    int road[GM11_ROADS];
    float road_t[GM11_ROADS];
    int shots[GM11_ROADS], spawned[GM11_ROADS], rise_gone[GM11_ROADS], shook[GM11_ROADS], smoked[GM11_ROADS];
    int broken[GM11_ROADS], fell[GM11_ROADS];
    float fall_t[GM11_ROADS];
    float ring_t;  /* < 0: not started */
    int touched[GM11_ROADS];
    int road2_bool;          /* SeqAct_SetBool_7 */
    float poll;              /* SeqAct_Delay_8, < 0 = not running */
    /* Bs10 */
    int bs10_alive, bs10_matinee, bs10_road, bs10_sound;
    float bs10_t;
    float bs10_pos[3], bs10_yaw;            /* yaw in degrees (UE) */
    float bs10_base[3], bs10_base_yaw;      /* at the Matinee start */
    float bs10_stay_left;                   /* stay loop then BsRunStartDelay -> run, < 0 = waiting for nothing */
    int bs10_next;                          /* Matinee after the stay, -1 = none */
    int smoke_on;
    float smoke_t;
    float loop_volume;
    Gm11Missile missiles[GM11_MISSILES];
    /* camera shake */
    float shake_t, shake_scale, shake_phase[3];
    uint32_t rng;
    int cue[GM11_CUES], fx[GM11_FXS];
    float listener[3];
} TutorialGm11;

static inline float gm11_attenuation(const TutorialGm11 *g, const float pos[3], float rmin) {
    const float d[3] = {pos[0] - g->listener[0], pos[1] - g->listener[1], pos[2] - g->listener[2]};
    const float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (dist <= rmin) return 1.0f;
    if (dist >= GM11_ATTEN_MAX) return 0.0f;
    return (GM11_ATTEN_MAX - dist) / (GM11_ATTEN_MAX - rmin);
}

static inline void gm11_sound(TutorialGm11 *g, AudioMixer *mixer, int cue, const float pos[3]) {
    if (!mixer || g->cue[cue] < 0) return;
    const float v = gm11_attenuation(g, pos, cue == GM11_CUE_BOMB ? GM11_ATTEN_MIN_BOMB : GM11_ATTEN_MIN);
    if (v > 0.0f || cue == GM11_CUE_MOVE_LP) audio_play(mixer, g->cue[cue], v);  /* the loop may come into range */
}

static inline void gm11_mover(TutorialGm11 *g, int m, int hidden, int destroyed) {
    if (m < 0) return;
    g->level->mover_state[m].hidden = hidden;
    g->level->mover_state[m].destroyed = destroyed;
}

static inline void gm11_start_matinee(TutorialGm11 *g, int matinee) {
    g->bs10_matinee = matinee;
    g->bs10_t = 0.0f;
    g->bs10_sound = 0;
    memcpy(g->bs10_base, g->bs10_pos, sizeof(g->bs10_base));
    g->bs10_base_yaw = g->bs10_yaw;
}

/* Bs10's location / rotation inside its Matinee. */
static inline void gm11_bs10_place(TutorialGm11 *g) {
    const Gm11Matinee *m = &gm11_matinees[g->bs10_matinee];
    if (!m->move_count) return;
    const Gm11MoveKey *k = m->moves;
    float t = g->bs10_t, dx = k[m->move_count - 1].dx, dy = k[m->move_count - 1].dy, yaw = k[m->move_count - 1].yaw;
    if (t <= k[0].t) dx = k[0].dx, dy = k[0].dy, yaw = k[0].yaw;
    for (int i = 0; i + 1 < m->move_count; i++) {
        if (t < k[i].t || t > k[i + 1].t) continue;
        const float a = (t - k[i].t) / (k[i + 1].t - k[i].t), s = a * a * (3.0f - 2.0f * a);
        dx = k[i].dx + (k[i + 1].dx - k[i].dx) * s;
        dy = k[i].dy + (k[i + 1].dy - k[i].dy) * s;
        yaw = k[i].yaw + (k[i + 1].yaw - k[i].yaw) * s;
        break;
    }
    dx -= k[0].dx;
    dy -= k[0].dy;
    const float r = g->bs10_base_yaw * 0.017453293f, c = cosf(r), sn = sinf(r);
    g->bs10_pos[0] = g->bs10_base[0] + dx * c - dy * sn;
    g->bs10_pos[1] = g->bs10_base[1] + dx * sn + dy * c;
    g->bs10_yaw = g->bs10_base_yaw + yaw - k[0].yaw;
}

static inline void tutorial_gm11_init(TutorialGm11 *g, Level *level, const AudioBank *bank, const EffectLibrary *lib) {
    memset(g, 0, sizeof(*g));
    g->level = level;
    g->rng = 0x2545f491u;
    for (int i = 0; i < GM11_CUES; i++) g->cue[i] = bank ? audio_find_cue(bank, gm11_cue_names[i]) : -1;
    for (int i = 0; i < GM11_FXS; i++) g->fx[i] = lib ? effects_find(lib, gm11_fx_names[i]) : -1;
    char name[32];
    g->active = 1;
    for (int r = 0; r < GM11_ROADS; r++) {
        snprintf(name, sizeof(name), "Gm11_Undisp_%d", r);
        g->undisp[r] = level_mover_find(level, name);
        snprintf(name, sizeof(name), "L_RoadParts_%d", r);
        g->left[r] = level_mover_find(level, name);
        snprintf(name, sizeof(name), "R_RoadParts_%d", r);
        g->right[r] = level_mover_find(level, name);
        snprintf(name, sizeof(name), "Gm11_%d", r);
        g->bridge[r] = level_mover_find(level, name);
        snprintf(name, sizeof(name), "BlockingVolume_%d", r);
        g->block[r] = level_mover_find(level, name);
        if (g->undisp[r] < 0 || g->bridge[r] < 0) g->active = 0;
    }
    g->ring = level_mover_find(level, "Fall_RingWindow_2");
    g->ring_t = -1.0f;
    g->poll = -1.0f;
    if (level->mover_state)
        memset(level->mover_state, 0, level->mover_count * sizeof(*level->mover_state));
    if (!g->active) return;
    for (int r = 0; r < GM11_ROADS; r++) {  /* SubSeq_Gm11_NotFlag: SeqAct_ToggleHidden_1 Hide */
        gm11_mover(g, g->left[r], 1, 0);
        gm11_mover(g, g->right[r], 1, 0);
        gm11_mover(g, g->bridge[r], 1, 0);
        g->fall_t[r] = -1.0f;
    }
    level_movers_update(level);
    g->bs10_alive = 1;
    memcpy(g->bs10_pos, gm11_bs10_start, sizeof(g->bs10_pos));
    g->bs10_yaw = GM11_BS10_YAW;
    gm11_start_matinee(g, GM11_M_STAY);
    g->bs10_stay_left = -1.0f;
    g->bs10_next = -1;
}

static inline int gm11_touching(const Player *p, int r) {
    const float cz = p->z + GM11_PLAYER_HALF;
    return fabsf(p->y - gm11_trigger_y[r]) < GM11_TRIGGER_RADIUS + GM11_PLAYER_RADIUS &&
           fabsf(cz - GM11_TRIGGER_Z) < GM11_TRIGGER_HALF + GM11_PLAYER_HALF;
}

static inline Gm11Missile *gm11_new_missile(TutorialGm11 *g, int kind, int road, const float pos[3]) {
    for (int i = 0; i < GM11_MISSILES; i++) {
        Gm11Missile *m = &g->missiles[i];
        if (m->kind) continue;
        memset(m, 0, sizeof(*m));
        m->kind = kind;
        m->road = road;
        memcpy(m->pos, pos, sizeof(m->pos));
        return m;
    }
    return NULL;
}

static inline void gm11_shake(TutorialGm11 *g, float scale) {
    g->shake_t = 0.0f;
    g->shake_scale = scale;
    for (int k = 0; k < 3; k++) {  /* EOO_OffsetRandom */
        g->rng = g->rng * 1664525u + 1013904223u;
        g->shake_phase[k] = (float)(g->rng >> 8) * (6.2831853f / 16777216.0f);
    }
}

/* Road N's sequence (time r since SubSeq_Bs10_Break_Road_Missile_N started). */
static inline void gm11_road_update(TutorialGm11 *g, int n, float dt, AudioMixer *mixer, EffectWorld *fx) {
    float *r = &g->road_t[n];
    *r += dt;
    while (g->shots[n] < 4 && *r >= gm11_shot_t[g->shots[n]]) {  /* SeqAct_ActorFactory_98 (SpawnCount 3) */
        for (int k = 0; k < 3; k++) {
            Gm11Missile *m = gm11_new_missile(g, GM11_RISE, n, gm11_rise[n][k]);
            if (m) m->speed = GM11_RISE_SPEED0;
        }
        gm11_sound(g, mixer, GM11_CUE_FIRE, gm11_rise[n][0]);
        g->shots[n]++;
    }
    if (!g->rise_gone[n] && *r >= GM11_T_RISE_GONE) {  /* SeqAct_Destroy_21 on the spawned list */
        for (int i = 0; i < GM11_MISSILES; i++)
            if (g->missiles[i].kind == GM11_RISE && g->missiles[i].road == n) g->missiles[i].kind = 0;
        g->rise_gone[n] = 1;
    }
    while (g->spawned[n] < GM11_FALL_SPAWNS && *r >= GM11_T_FALL0 + g->spawned[n] * GM11_FALL_SPAWN_DELAY) {
        for (int side = 0; side < 2; side++) {
            const float *p = gm11_fall_points[n][side][g->spawned[n]];
            const float pos[3] = {p[0], p[1], GM11_FALL_Z};
            Gm11Missile *m = gm11_new_missile(g, GM11_DOWN, n, pos);
            if (!m) continue;
            m->speed = GM11_DOWN_SPEED;
            /* InitializeRotation: Rotator(MoveVec >> (Roll 90)) = (0, -1, 0.058) -> yaw -90, pitch 3.3 degrees. */
            m->yaw = -1.5707963f;
            m->pitch = atan2f(0.058f, 1.0f);
        }
        g->spawned[n]++;
    }
    if (!g->shook[n] && *r >= GM11_T_SHAKE) {
        gm11_shake(g, GM11_SHAKE_MISSILE);
        g->shook[n] = 1;
    }
    if (!g->smoked[n] && *r >= GM11_T_SMOKE) {  /* SeqAct_ActorFactory_6: SpawnCount 2 over the two points */
        for (int k = 0; k < 2; k++)
            if (fx) fx_spawn(fx, g->fx[GM11_FX_BREAK], gm11_smoke[n][k]);
        g->smoked[n] = 1;
    }
    if (!g->broken[n] && *r >= GM11_T_BREAK) {
        gm11_mover(g, g->undisp[n], 0, 1);
        gm11_mover(g, g->block[n], 0, 1);
        gm11_mover(g, g->left[n], 0, 0);
        gm11_mover(g, g->right[n], 0, 0);
        gm11_mover(g, g->bridge[n], 0, 0);
        g->broken[n] = 1;
        g->fall_t[n] = 0.0f;
        gm11_sound(g, mixer, GM11_CUE_FALLING, g->level->movers[g->bridge[n]].location);
    }
    if (g->fall_t[n] >= 0.0f && !g->fell[n]) {
        if (*r - dt >= GM11_T_BREAK) g->fall_t[n] += dt;  /* the Matinee starts at 0 on the break frame */
        const int last = n == 2;
        const Gm11Key *k = last ? gm11_fall_2 : gm11_fall_01;
        const int nk = last ? GM11_N(gm11_fall_2) : GM11_N(gm11_fall_01);
        const float len = k[nk - 1].t;
        g->level->mover_state[g->bridge[n]].offset[2] = gm11_curve(k, nk, g->fall_t[n]) - k[0].v;
        if (g->fall_t[n] >= len) {  /* Completed: SubSeq_Gm11_Fall_Finish_N + MN9_Gm11_Bridge_Fall_Cue */
            g->fell[n] = 1;
            gm11_shake(g, GM11_SHAKE_FALL);
            if (fx) fx_spawn(fx, g->fx[GM11_FX_FELL], gm11_fell[n]);
            gm11_sound(g, mixer, GM11_CUE_FALL, g->level->movers[g->bridge[n]].location);
            if (last && g->ring >= 0) g->ring_t = 0.0f;
        }
    }
    if (g->fell[n] && g->rise_gone[n]) g->road[n] = GM11_ROAD_DONE;
}

static inline void gm11_begin_road(TutorialGm11 *g, int n) {
    g->road[n] = GM11_ROAD_RUNNING;
    g->road_t[n] = 0.0f;
    if (!g->bs10_alive) return;
    gm11_start_matinee(g, GM11_M_MISSILE0 + n);
    g->bs10_road = n;
}

static inline void gm11_bs10_update(TutorialGm11 *g, float dt, AudioMixer *mixer, EffectWorld *fx) {
    if (!g->bs10_alive) return;
    const Gm11Matinee *m = &gm11_matinees[g->bs10_matinee];
    const float before = g->bs10_t;
    g->bs10_t += dt;
    while (g->bs10_sound < m->sound_count && g->bs10_t >= m->sounds[g->bs10_sound].t) {
        for (int c = 0; c < GM11_CUES; c++) {
            if (strcmp(gm11_cue_names[c], m->sounds[g->bs10_sound].cue)) continue;
            gm11_sound(g, mixer, c, g->bs10_pos);
            if (c == GM11_CUE_MOVE_LP) g->loop_volume = gm11_attenuation(g, g->bs10_pos, GM11_ATTEN_MIN);
        }
        g->bs10_sound++;
    }
    if (m->run_start >= 0.0f && before < m->run_start && g->bs10_t >= m->run_start) {
        g->smoke_on = 1;  /* Bs10RunSmokeSpawn Start: SeqAct_Delay_0 first */
        g->smoke_t = 0.0f;
    }
    if (m->looping) {
        if (g->bs10_t >= m->length) g->bs10_t = fmodf(g->bs10_t, m->length);
    } else if (g->bs10_t >= m->length) {
        g->bs10_t = m->length;
        gm11_bs10_place(g);
        if (m->loop_cue && mixer) audio_stop_cue(mixer, g->cue[GM11_CUE_MOVE_LP]);
        if (m->run_start >= 0.0f) g->smoke_on = 0;  /* Bs10RunSmokeSpawn Stop */
        switch (g->bs10_matinee) {
        case GM11_M_MISSILE0: case GM11_M_MISSILE1: case GM11_M_MISSILE2:
            /* Completed -> stay loop; BsRunStartDelay -> Finish -> the run. */
            g->bs10_next = GM11_M_RUN0 + 2 * (g->bs10_matinee - GM11_M_MISSILE0);
            g->bs10_stay_left = GM11_RUN_START_DELAY;
            gm11_start_matinee(g, GM11_M_STAY);
            break;
        case GM11_M_RUN0: gm11_start_matinee(g, GM11_M_RETURN0); break;
        case GM11_M_RUN1: gm11_start_matinee(g, GM11_M_RETURN1); break;
        case GM11_M_RETURN0: gm11_start_matinee(g, GM11_M_STAY); break;  /* Interp_60 */
        case GM11_M_RETURN1:                                             /* Interp_11 + SeqAct_Delay_8 */
            gm11_start_matinee(g, GM11_M_STAY);
            g->poll = 0.0f;
            break;
        case GM11_M_RUN2: g->bs10_alive = 0; break;  /* SeqAct_Destroy_8 */
        }
        return;
    }
    gm11_bs10_place(g);
    if (g->bs10_stay_left >= 0.0f && g->bs10_matinee == GM11_M_STAY) {
        g->bs10_stay_left -= dt;
        if (g->bs10_stay_left < 0.0f && g->bs10_next >= 0) {
            gm11_start_matinee(g, g->bs10_next);
            g->bs10_next = -1;
        }
    }
    if (g->smoke_on && fx) {
        g->smoke_t += dt;
        while (g->smoke_t >= GM11_RUN_SMOKE_DELAY) {
            g->smoke_t -= GM11_RUN_SMOKE_DELAY;
            const float p[3] = {g->bs10_pos[0], g->bs10_pos[1] + GM11_RUN_SMOKE_DY, g->bs10_pos[2]};
            const int h = fx_spawn(fx, g->fx[GM11_FX_SMOKE], p);
            if (h >= 0) fx_set_scale(fx, h, GM11_RUN_SMOKE_SCALE);
        }
    }
    if (m->loop_cue && mixer) {  /* the looping run sound follows Bs10 */
        const float v = gm11_attenuation(g, g->bs10_pos, GM11_ATTEN_MIN);
        if (fabsf(v - g->loop_volume) > 0.01f) {
            audio_cue_volume(mixer, g->cue[GM11_CUE_MOVE_LP], v);
            g->loop_volume = v;
        }
    }
}

static inline void gm11_missiles_update(TutorialGm11 *g, float dt, const Player *p, AudioMixer *mixer,
                                        EffectWorld *fx) {
    const float inv = 1.0f / sqrtf(0.058f * 0.058f + 1.0f);
    for (int i = 0; i < GM11_MISSILES; i++) {
        Gm11Missile *m = &g->missiles[i];
        if (!m->kind) continue;
        m->age += dt;
        if (m->kind == GM11_RISE) {
            m->speed = fminf(m->speed + GM11_RISE_ACCEL * dt, GM11_RISE_SPEED_MAX);
            m->pos[2] += m->speed * dt;
            continue;
        }
        if (m->age >= GM11_MISSILE_LIFE) {
            m->kind = 0;
            continue;
        }
        const float z0 = m->pos[2];
        m->pos[1] += -0.058f * inv * m->speed * dt;
        m->pos[2] += -inv * m->speed * dt;
        const float ground = collide_down(&p->grid, g->level, m->pos[1], z0, m->pos[2]);
        if (COLLIDE_HIT_GROUND(ground)) {
            const float hit[3] = {m->pos[0], m->pos[1], ground};
            if (fx) fx_spawn(fx, g->fx[GM11_FX_EXPLODE], hit);
            gm11_sound(g, mixer, GM11_CUE_BOMB, hit);
            m->kind = 0;
        }
    }
}

static inline void tutorial_gm11_update(TutorialGm11 *g, float dt, const Player *p, AudioMixer *mixer, EffectWorld *fx) {
    if (!g->active) return;
    g->listener[0] = p->plane_x;
    g->listener[1] = p->y;
    g->listener[2] = p->z + GM11_PLAYER_HALF;
    for (int r = 0; r < GM11_ROADS; r++) {
        if (g->touched[r] || !gm11_touching(p, r)) continue;
        g->touched[r] = 1;
        if (r < 2) gm11_begin_road(g, r);
        else g->road2_bool = 1;
    }
    if (g->poll >= 0.0f) {  /* SeqAct_Delay_8 -> SeqCond_CompareBool_8 */
        g->poll += dt;
        if (g->poll >= GM11_POLL) {
            g->poll = 0.0f;
            if (g->road2_bool) {
                g->poll = -1.0f;
                gm11_begin_road(g, 2);
            }
        }
    }
    gm11_bs10_update(g, dt, mixer, fx);
    for (int r = 0; r < GM11_ROADS; r++)
        if (g->road[r] == GM11_ROAD_RUNNING) gm11_road_update(g, r, dt, mixer, fx);
    if (g->ring_t >= 0.0f && g->ring_t < GM11_RING_LEN) {
        g->ring_t = fminf(g->ring_t + dt, GM11_RING_LEN);
        LevelMoverState *s = &g->level->mover_state[g->ring];
        s->offset[2] = gm11_curve(gm11_ring_z, GM11_N(gm11_ring_z), g->ring_t);
        s->roll = gm11_curve(gm11_ring_roll, GM11_N(gm11_ring_roll), g->ring_t) * 0.017453293f;
    }
    gm11_missiles_update(g, dt, p, mixer, fx);
    if (g->shake_scale > 0.0f) {
        g->shake_t += dt;
        if (g->shake_t >= GM11_SHAKE_TIME) g->shake_scale = 0.0f;
    }
    level_movers_update(g->level);
}

/* Performance test: road n whole again (as SubSeq_Gm11_NotFlag) and its missile sequence started over. */
static inline void tutorial_gm11_restart_road(TutorialGm11 *g, int n) {
    if (!g->active || n < 0 || n >= GM11_ROADS) return;
    gm11_mover(g, g->undisp[n], 0, 0);
    gm11_mover(g, g->block[n], 0, 0);
    gm11_mover(g, g->left[n], 1, 0);
    gm11_mover(g, g->right[n], 1, 0);
    gm11_mover(g, g->bridge[n], 1, 0);
    g->level->mover_state[g->bridge[n]].offset[2] = 0.0f;
    if (n == 2 && g->ring >= 0) {
        g->ring_t = -1.0f;
        g->level->mover_state[g->ring].offset[2] = g->level->mover_state[g->ring].roll = 0.0f;
    }
    for (int i = 0; i < GM11_MISSILES; i++)
        if (g->missiles[i].road == n) g->missiles[i].kind = 0;
    g->shots[n] = g->spawned[n] = g->rise_gone[n] = g->shook[n] = g->smoked[n] = g->broken[n] = g->fell[n] = 0;
    g->fall_t[n] = -1.0f;
    g->touched[n] = 1;
    if (n == 2) g->road2_bool = 1, g->poll = -1.0f;
    gm11_begin_road(g, n);
    level_movers_update(g->level);
}

/* Camera shake rotation (radians) for this frame: pitch, yaw, roll. */
static inline void tutorial_gm11_shake(const TutorialGm11 *g, float out[3]) {
    out[0] = out[1] = out[2] = 0.0f;
    if (g->shake_scale <= 0.0f) return;
    const float left = GM11_SHAKE_TIME - g->shake_t;
    const float w = g->shake_scale * (left < GM11_SHAKE_BLEND_OUT ? left / GM11_SHAKE_BLEND_OUT : 1.0f);
    for (int k = 0; k < 3; k++)
        out[k] = w * gm11_shake_amp[k] * sinf(g->shake_phase[k] + gm11_shake_freq[k] * g->shake_t) *
                 (6.2831853f / 65536.0f);
}

/* Bs10's current clip (looked up by name in the character) and model matrix; 0 when gone. */
static inline int tutorial_gm11_bs10_pose(const TutorialGm11 *g, const char **clip, float *time, int *loop,
                                          float model[12]) {
    if (!g->active || !g->bs10_alive) return 0;
    const Gm11Matinee *m = &gm11_matinees[g->bs10_matinee];
    int k = 0;
    while (k + 1 < m->anim_count && g->bs10_t >= m->anims[k + 1].start) k++;
    *clip = m->anims[k].clip;
    *time = g->bs10_t - m->anims[k].start;
    *loop = m->anims[k].loop;
    /* Bs10_Body1 RotOrigin yaw -16384; PreBeginPlay sets SkeletalMesh.Origin.Z = OriginZ. */
    const float r = (g->bs10_yaw + GM11_MESH_ROT_ORIGIN) * 0.017453293f, c = cosf(r), sn = sinf(r);
    const float mm[12] = {c, sn, 0, -sn, c, 0, 0, 0, 1, g->bs10_pos[0], g->bs10_pos[1], g->bs10_pos[2] + GM11_BS10_ORIGIN_Z};
    memcpy(model, mm, sizeof(mm));
    return 1;
}

/* Missile i's model matrix (mesh Translation included); 0 if the slot is empty. */
static inline int tutorial_gm11_missile(const TutorialGm11 *g, int i, float model[12]) {
    const Gm11Missile *m = &g->missiles[i];
    if (!g->active || !m->kind) return 0;
    const float cy = cosf(m->yaw), sy = sinf(m->yaw), cp = cosf(m->pitch), sp = sinf(m->pitch);
    /* FRotationMatrix rows (roll 0): X (cp cy, cp sy, sp), Y (-sy, cy, 0), Z (-sp cy, -sp sy, cp); the mesh's
       RotOrigin (yaw -90) maps mesh X to -Y and mesh Y to X first. */
    const float mm[12] = {sy, -cy, 0, cp * cy, cp * sy, sp, -sp * cy, -sp * sy, cp,
                          m->pos[0] - sp * cy * GM11_MISSILE_MESH_Z, m->pos[1] - sp * sy * GM11_MISSILE_MESH_Z,
                          m->pos[2] + cp * GM11_MISSILE_MESH_Z};
    memcpy(model, mm, sizeof(mm));
    return 1;
}

#endif
