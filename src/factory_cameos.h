#ifndef MN9_FACTORY_CAMEOS_H
#define MN9_FACTORY_CAMEOS_H
/* The Robot Factory's Mighty Number cameos and Dr. White's booth (Map14_Factory_Persistent00 Main_Sequence), each
   started once by its SeqEvent_Touch (CheckPassRestartId: not again after its restart point):
   - Demo_5 (Trigger_1): bKismetNextFlag on MN9Npc01Pawn_0 (Npc01_Stage14_Demo_01: Stay 1 s, Talk 5 s, Stay).
   - Demo_1 (Trigger_0): SeqAct_ActorFactory_11 boots Bs05_DemoType_Stage14_1; SeqAct_Interp_11 moves
     MN9SkeletalMeshActorMAT_0 (Bs03_StoryAnimTree: SlotA / SlotB weighted by their tracks) and is followed by its
     Destroy; SeqAct_Interp_33 then _7 move MN9Bs06PawnDemo_0 (Bs06_DemoType_Stage14_01), whose Destroy also takes
     the spawned Bs05.
   - Demo_2 (Trigger_13): SeqAct_Interp_1 then _3 move MN9Bs06PawnDemo_2 (Bs06_DemoType_Stage14_02), then Destroy.
   - Demo_4 (Trigger_3): Bs05_DemoType_Stage14_4 boots at Note_26 and Bs01_DemoType_Stage14_4 at Note_38; MS0016's
     EndMessage starts SeqAct_Interp_3 on MN9Bs03PawnDemo_1 (Bs03_DemoType_Stage14_4), whose end destroys all three.
   Matinee moves are IMF_RelativeToInitial (offsets from the first key, in the actor's frame at the Interp's start,
   CIM_CurveAutoClamped); EulerTrack Z is the yaw in degrees. An InterpTrackBoolProp sets EnableDemoMove at 0: the
   demo pawns leave BossIdling (hidden) and run their DemoActionTbl.
   Effects, sounds and shells (factory_cameos_fx / factory_cameos_sounds): the components, emitters, SeTbl entries
   and projectiles the demo states start. None of the demo states calls PlayVoice (Bs05's base StateFootMissile does,
   but the demo archetypes carry no voice tables), so the cameos stay silent apart from their sounds.
   Port: the Interp moves are applied as per-frame deltas so DemoHomingPlayerA's pull and a running Matinee add up. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "enemy.h"
#include "particles.h"
#include "player.h"

enum { CAMEO_BS06, CAMEO_BS03, CAMEO_BS05, CAMEO_BS01, CAMEO_BS02, CAMEO_BS04, CAMEO_BS07, CAMEO_BS08, CAMEO_NPC08,
       CAMEO_BS03BIT, CAMEO_BS08BIT, CAMEO_MODELS, CAMEO_WHITE = CAMEO_MODELS };
static const char *const cameo_model_files[CAMEO_MODELS] = {
    "cameo_bs06.bin", "cameo_bs03.bin", "cameo_bs05.bin", "cameo_bs01.bin", "cameo_bs02.bin", "cameo_bs04.bin",
    "cameo_bs07.bin", "cameo_bs08.bin", "cameo_npc08.bin", "cameo_bs03bit.bin", "cameo_bs08bit.bin"};
enum { CK_WHITE, CK_MAT03, CK_BS06, CK_BS03, CK_BS05, CK_BS01, CK_SUP02, CK_SUP04, CK_SUP07, CK_SUP08, CK_NPC08 };
/* Turned round and mirrored (AnimNodeMirror) to face left. */
#define CAMEO_BOSS_FACING(kind) ((kind) == CK_BS05 || (kind) == CK_BS01 || ((kind) >= CK_SUP02 && (kind) <= CK_SUP08))
/* DemoActionTbl StateNo per class (the order of their GotoNextDemoState switches). */
enum { CA06_WAIT, CA06_MOVE, CA06_HOMING, CA06_FLY_TO_MAN, CA06_MAN_TO_FLY };
enum { CA03_STAY, CA03_BIT_OPEN, CA03_BIT_ATTACK, CA03_DISCHARGE, CA03_MOVE };
enum { CA05_WAIT, CA05_JUMP, CA05_GATLING, CA05_MISSILE };
enum { CA01_STAY, CA01_MOVE, CA01_EXPLOSION, CA01_HELLFIRE };
enum { CANPC_STAY, CANPC_TALK };
#define CAMEO_DEMOS 5
#define CAMEO_DEMO3 4               /* Demo_3's support pawns: started by factory_cameos_demo3, not a trigger */
#define CAMEO_ACTORS 5
#define CAMEO_HOMING_QUICK 0.03f    /* Bs06_DemoType CDemoHomingQuickLevel */
#define CAMEO_HOMING_FINISH 50.0f   /* CDemoHomingFinishRadius */
#define CAMEO_APPEAL_RADIUS 300.0f  /* DemoHomingPlayerA: Fly_out within 300 */
#define CAMEO_TURN_RATE 4.0f        /* port: FaceRotation's TurnRate */
#define CAMEO_GRAVITY 1800.0f       /* WorldInfo.DefaultGravityZ, as src/boss_bs05.h */
#define CAMEO_HELLFIRE_SIGN 1.0f    /* MN9Bs01Pawn HellfireSignTime */
#define CAMEO_BLEND 0.1f            /* PlayDemoAnim's default BlendTime */

typedef struct { float t, v[3]; } CameoKey;
typedef struct { const CameoKey *pos, *rot; int pos_n, rot_n; float length; } CameoInterp;
typedef struct { int state; float time, a, b, c, yaw; } CameoAction;
typedef struct { float t; const char *clip; } CameoSlot;
typedef struct { float t, w; } CameoWeight;
typedef struct {
    int kind, model;
    float pos[3], yaw;      /* Location (the cylinder's centre) and yaw in radians, 0 = +X */
    int fly;                /* Bs06 DemoPose: BS06_DemoPoseFly */
    int wait_message;       /* starts with this MSnnnn's EndMessage, -1 = with the trigger */
    int placed;             /* drawn before its demo starts (placed, not booted / BossIdling) */
    const CameoInterp *chain;
    int chain_n;
    int gone_with;          /* destroyed when this actor's Interp chain completes, -1 = never */
    const CameoAction *actions;
    int action_n;
} CameoSpec;
typedef struct { float trigger[4]; const CameoSpec *actors; int count; } CameoDemo;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
/* ---- Demo_1 ---- */
static const CameoKey mat03_pos[9] = {{0, {0, 0, 0}},          {1.513f, {0, 0, 0}},
                                     {2.5f, {347.5f, 0, -316.8f}}, {4.0f, {1243.5f, 0, -572.8f}},
                                     {8.49f, {1243.5f, 0, -572.8f}}, {9.41f, {907.5f, 0, -572.8f}},
                                     {13.991f, {907.5f, 0, -572.8f}}, {16.951f, {2978.0f, 0, -281.7f}},
                                     {18.981f, {4987.5f, 0, 419.2f}}};
static const CameoInterp mat03_chain[1] = {{mat03_pos, NULL, 9, 0, 18.981f}};
/* InterpData_17 SlotA (Bs03_Stay) / SlotB, their weights complementary. */
static const CameoSlot mat03_slot_b[5] = {{0, "Bs03_Stay"}, {1.497f, "Bs03_Move"}, {4.4f, "Bs03_Suction"},
                                         {8.49f, "Bs03_MoveBack"}, {13.991f, "Bs03_Move"}};
static const CameoWeight mat03_weight_b[15] = {{0, 0},     {1.497f, 0}, {1.7f, 1},   {3.5f, 1},   {4.0f, 0},
                                              {4.4f, 0},  {4.6f, 1},   {5.4f, 1},   {6.0f, 0},   {7.249f, 0},
                                              {7.449f, 1}, {7.7f, 1},  {8.2f, 0},   {9.5f, 0},   {10.0f, 1}};
static const CameoKey bs06a_pos0[6] = {{0, {0, 0, 0}},           {5.01f, {0, 0, 0}},
                                      {6.51f, {0, 7984.0f, 0}},  {7.04f, {0, 7984.0f, 0}},
                                      {8.5f, {0, 5184.5f, -422.6f}}, {10.0f, {0, 4192.0f, -464.0f}}};
static const CameoKey bs06a_rot0[6] = {{0, {0, 0, 0}},    {5.01f, {0, 0, 90}}, {6.51f, {0, 0, 90}},
                                      {7.04f, {0, 0, 0}}, {8.5f, {0, 0, 0}},   {10.0f, {0, 0, 0}}};
static const CameoKey bs06a_pos1[3] = {{0, {0, 0, 0}}, {0.2f, {0, 0, 0}}, {2.5f, {9936.0f, 224.0f, 32.0f}}};
static const CameoInterp bs06a_chain[2] = {{bs06a_pos0, bs06a_rot0, 6, 6, 10.0f}, {bs06a_pos1, NULL, 3, 0, 5.0f}};
static const CameoAction bs06a_actions[6] = {{CA06_WAIT, 5.5f, 0, 0, 0},       {CA06_FLY_TO_MAN, 0, 0, 0, 0},
                                            {CA06_WAIT, 3.5f, 0, 0, 0},       {CA06_HOMING, 6.5f, -600, -150, -250, 1.5707963f},
                                            {CA06_MAN_TO_FLY, 1.0f, 0, 0, 0}, {CA06_MOVE, 3.0f, 0, 0, 0}};
static const CameoAction bs05a_actions[6] = {{CA05_JUMP, 0, 0, 0, 0},           {CA05_GATLING, 1, 8, 0, 0},
                                            {CA05_MISSILE, 2, 0, 0, 0},        {CA05_JUMP, 1, 1000, -800, 0},
                                            {CA05_GATLING, 1, 8, 0, 0},        {CA05_JUMP, 1, 1500, 2000, 1000}};
static const CameoSpec demo1_actors[3] = {
    /* MN9SkeletalMeshActorMAT_0: Rotation yaw 16384, no cylinder (the mesh at the Location) */
    {CK_MAT03, CAMEO_BS03, {832.0f, 16500.0f, 2500.0f}, 1.5707963f, 0, -1, 1, mat03_chain, 1, 0, NULL, 0},
    /* MN9Bs06PawnDemo_0: Rotation (0, 0, 0); DemoPose Fly */
    {CK_BS06, CAMEO_BS06, {-600.0f, 14000.0f, 2000.0f}, 0.0f, 1, -1, 0, bs06a_chain, 2, 1, bs06a_actions, 6},
    /* Bs05_DemoType_Stage14_1 at SeqAct_ActorFactory_11.SpawnLocations[0] */
    {CK_BS05, CAMEO_BS05, {832.0f, 18200.0f, 2358.0f}, 0.0f, 0, -1, 0, NULL, 0, 1, bs05a_actions, 6}};

/* ---- Demo_2 ---- */
static const CameoKey bs06b_pos0[4] = {{0, {0, 0, 0}}, {1.699f, {0, -2832.0f, -944.0f}}, {3.5f, {0, -1552.0f, -1776.0f}},
                                      {5.5f, {0, -2752.0f, -2704.0f}}};
static const CameoKey bs06b_rot0[4] = {{0, {0, 0, 0}}, {1.699f, {0, 0, 90}}, {3.5f, {0, 0, 0}}, {5.5f, {0, 0, 90}}};
static const CameoKey bs06b_pos1[3] = {{0, {0, 0, 0}}, {0.2f, {0, 0, 0}}, {2.5f, {-2800.0f, -7424.0f, 0}}};
static const CameoKey bs06b_rot1[3] = {{0, {0, 0, 0}}, {0.2f, {0, 0, -90}}, {2.5f, {0, 0, -90}}};
static const CameoInterp bs06b_chain[2] = {{bs06b_pos0, bs06b_rot0, 4, 4, 6.5f}, {bs06b_pos1, bs06b_rot1, 3, 3, 5.0f}};
static const CameoAction bs06b_actions[4] = {{CA06_WAIT, 6.5f, 0, 0, 0}, {CA06_HOMING, 5.0f, -600, 200, -150},
                                            {CA06_MAN_TO_FLY, 1.0f, 0, 0, 0}, {CA06_MOVE, 3.0f, 0, 0, 0}};
/* MN9Bs06PawnDemo_2 at Bs06_DemoType_Stage14_02's Location (the instance keeps it) */
static const CameoSpec demo2_actors[1] = {
    {CK_BS06, CAMEO_BS06, {-300.0f, 30000.0f, 3500.0f}, 0.0f, 0, -1, 0, bs06b_chain, 2, 0, bs06b_actions, 4}};

/* ---- Demo_4 ---- */
static const CameoKey bs03_pos0[8] = {{0, {0, 0, 0}},
                                     {2.5f, {0, 0, 0}},
                                     {3.5f, {-96.0f, 432.4f, -854.0f}},
                                     {4.0f, {-304.0f, 943.9f, -1136.0f}},
                                     {7.5f, {-304.0f, 1007.9f, -1136.0f}},
                                     {8.0f, {-288.0f, 1071.9f, -1136.0f}},
                                     {8.5f, {-176.0f, 1583.9f, -896.0f}},
                                     {9.5f, {0, 2543.9f, 320.0f}}};
static const CameoKey bs03_rot0[8] = {{0, {0, 0, 0}},       {2.5f, {0, 0, 135}},   {3.5f, {0, 0, 214.9f}},
                                     {4.0f, {0, 0, 225}},  {7.5f, {0, 0, 225}},   {8.0f, {0, 0, 202.5f}},
                                     {8.5f, {0, 0, 163.1f}}, {9.5f, {0, 0, 180}}};
static const CameoInterp bs03_chain[1] = {{bs03_pos0, bs03_rot0, 8, 8, 15.0f}};
static const CameoAction bs03_actions[6] = {{CA03_BIT_OPEN, 0, 6, 0, 0},   {CA03_MOVE, 3.0f, 0, 0, 0},
                                           {CA03_STAY, 0.5f, 0, 0, 0},     {CA03_BIT_ATTACK, 0, 0, 0, 0},
                                           {CA03_DISCHARGE, 1.0f, 0, 0, 0}, {CA03_MOVE, 5.0f, 0, 0, 0}};
static const CameoAction bs05b_actions[4] = {{CA05_WAIT, 3, 200, 900, 0}, {CA05_JUMP, 1, 200, 900, 0},
                                            {CA05_GATLING, 2, 15, 0, 0},  {CA05_JUMP, 1, 1500, 800, -800}};
static const CameoAction bs01_actions[6] = {{CA01_STAY, 1, 0, 0, 0},   {CA01_EXPLOSION, 1, 0, 0, 0},
                                           {CA01_STAY, 2, 0, 0, 0},   {CA01_HELLFIRE, 1, 0, 0, 0},
                                           {CA01_STAY, 2.5f, 0, 0, 0}, {CA01_MOVE, 5, 0, 0, 0}};
static const CameoSpec demo4_actors[3] = {
    /* MN9Bs03PawnDemo_1: no rotation; MS0016 EndMessage -> MS0017 and the Interp */
    {CK_BS03, CAMEO_BS03, {-600.0f, 51240.0f, 2872.0f}, 0.0f, 0, 16, 0, bs03_chain, 1, 0, bs03_actions, 6},
    {CK_BS05, CAMEO_BS05, {808.28f, 49927.6f, 782.18f}, 0.0f, 0, -1, 0, NULL, 0, 0, bs05b_actions, 4},  /* Note_26 */
    {CK_BS01, CAMEO_BS01, {-727.4f, 50636.0f, 2900.0f}, 0.0f, 0, -1, 0, NULL, 0, 0, bs01_actions, 6}};  /* Note_38 */

/* ---- Demo_5 ---- */
static const CameoAction white_actions[3] = {{CANPC_STAY, 1.0f, 0, 0, 0}, {CANPC_TALK, 5.0f, 0.5f, 0, 0},
                                            {CANPC_STAY, 0.1f, 0.2f, 0, 0}};
/* MN9Npc01Pawn_0 (130, 14144, 784): turned to Beck coming from the left (port) */
static const CameoSpec demo5_actors[1] = {
    {CK_WHITE, CAMEO_WHITE, {130.0f, 14144.0f, 784.0f}, 3.1415927f, 0, -1, 1, NULL, 0, -1, white_actions, 3}};

/* ---- Demo_3 (support pawns; Location minus CollisionHeight: MOP_Bottom feet) ---- */
static const CameoSpec demo3_actors[5] = {
    {CK_SUP02, CAMEO_BS02, {304.0f, 46400.0f, 1482.0f}, 0.0f, 0, -1, 0, NULL, 0, -1, NULL, 0},   /* Bs02_FactorySupport */
    {CK_SUP08, CAMEO_BS08, {428.0f, 45392.0f, 1484.0f}, 0.0f, 0, -1, 0, NULL, 0, -1, NULL, 0},   /* Bs08FactorySupport */
    {CK_SUP04, CAMEO_BS04, {1800.0f, 45968.0f, 741.3f}, 0.0f, 0, -1, 0, NULL, 0, -1, NULL, 0},   /* Belt top Z 740, soles at -1.3 */
    {CK_SUP07, CAMEO_BS07, {0.0f, 45144.0f, 1839.0f}, 0.0f, 0, -1, 0, NULL, 0, -1, NULL, 0},     /* Bs07_DemoType_Stage14_3 */
    /* "Boot Npc08Pawn" at Note_33 (Rotation yaw 40960); MOP_Bottom, CollisionHeight 120 */
    {CK_NPC08, CAMEO_NPC08, {0.0f, 45488.0f, 816.0f}, 3.9269908f, 0, -1, 0, NULL, 0, -1, NULL, 0}};
/* Triggers: y, z, radius, half height (CylinderComponent * DrawScale). */
static const CameoDemo cameo_demos[CAMEO_DEMOS] = {
    {{13847.87f, 744.10f, 40.0f, 40.0f}, demo5_actors, 1},     /* Trigger_1 */
    {{18631.87f, 1368.10f, 600.0f, 80.0f}, demo1_actors, 3},   /* Trigger_0 (DrawScale 2) */
    {{26839.87f, 795.40f, 40.0f, 100.0f}, demo2_actors, 1},    /* Trigger_13 */
    {{48375.87f, 960.46f, 40.0f, 250.0f}, demo4_actors, 3},    /* Trigger_3 */
    {{0.0f, 0.0f, -1e9f, -1e9f}, demo3_actors, 5}};

#pragma GCC diagnostic pop

typedef struct {
    int started, visible, gone, chain_done, finished;
    float clock;
    float pos[3], yaw, base_yaw;
    int link;
    float link_t, last_off[3], last_rot;
    int action, phase;
    float action_t, phase_t, wait;
    const char *clip, *from_clip;
    float clip_t, from_t, blend, blend_time;
    int loop, from_loop;
    float vz, vy, vx, floor_z;
    int air, fly, appealed, side, shots;
    float drill[2];  /* Bs04: SCSB_Drill[0 / 1].BoneTranslation.Y */
    int gat;         /* Bs05: GatlingSocketNo */
} CameoRun;

#define CAMEO_SOUNDS 16
#define CAMEO_BURSTS 16
#define CAMEO_SHOTS 24
#define CAMEO_ATTACH 8
enum { CSHOT_GATLING = 1, CSHOT_MISSILE, CSHOT_FROZEN, CSHOT_BS08 };
/* Pending (socket set): the start socket is looked up by factory_cameos_fx. */
typedef struct {
    int kind, fx, phase, target, d, k;  /* fx: handle + 1; target: enemy index, -1 none */
    const char *socket;
    float pos[3], vel[3], via[3], t, life;
} CameoShot;
typedef struct { const char *system, *socket; int d, k; float pos[3]; } CameoBurst;
#define CAMEO_BITS 6
enum { CBIT_NONE, CBIT_FOLLOW, CBIT_GATHER, CBIT_REPLACE, CBIT_FLY, CBIT_STOP };
typedef struct { int state; float pos[3], from[3], dir[3], speed; } CameoBit;

typedef struct {
    int triggered[CAMEO_DEMOS];
    CameoRun run[CAMEO_DEMOS][CAMEO_ACTORS];
    const Character *models[CAMEO_MODELS];
    const Character *white_model;
    const Level *level;
    int d3_phase;   /* factory.h's D3_IDLE .. D3_DONE (0..5) */
    float d3_t;     /* time in that phase */
    float bs07_system_y;
    int d3_supports, d3_skipped;
    int events;     /* CAMEO_EV_* this update */
    float help_slash[3];
    const char *sounds[CAMEO_SOUNDS];
    float sound_y[CAMEO_SOUNDS];
    int sound_count;
    CameoBurst bursts[CAMEO_BURSTS];
    int burst_count;
    CameoShot shots[CAMEO_SHOTS];
    int attach_fx[CAMEO_DEMOS][CAMEO_ACTORS][CAMEO_ATTACH];  /* handle + 1 */
    unsigned loops;  /* CAMEO_LOOPS playing */
    CameoBit bit03[CAMEO_BITS];  /* Demo_4 Dynatron's MN9Bs03BitPawnEx */
    float bit03_t, bit03_angle;
    int beam_fx[CAMEO_BITS + 2]; /* bit and horn arcs, handle + 1 */
    CameoBit bit08;              /* Demo_3 Countershade's MN9Bs08FactoryBit */
    float bit08_t, bit_clock;
} FactoryCameos;

enum { CAMEO_EV_HELP_SLASH = 1, CAMEO_EV_TOWER_LEFT = 2, CAMEO_EV_TOWER_RIGHT = 4 };
enum { D3P_IDLE, D3P_WALK, D3P_SCENE, D3P_BATTLE, D3P_END, D3P_DONE };
/* Sequence_24's InterpData_8 events from the battle's start (Bs02_EndSit 5, Bs08Talk_00 3.5, Bs02_EndAngry 8,
   Bs02_StartBattle 10), InterpData_9's Bs07Start (1 s), Bs02's Note_46, Bs07's CSpecialAttackSetLocation. */
#define SUP_FIRE_BIT 3.5f
#define SUP_END_SIT 5.0f
#define SUP_END_ANGRY 8.0f
#define SUP_START_BATTLE 10.0f
#define SUP_BS07_START 1.0f
#define SUP_BS02_JUMP 800.0f        /* BS02_FSP_HEIGHT_ANGRY_JUMP */
#define SUP_BS02_LAND_WAIT 0.15f    /* BS02_FSP_TIME_ANGRY_LAND_WAIT */
#define SUP_BS02_HOVER 2.0f         /* BS02_FSP_TIME_WATERHOVER */
#define SUP_BS02_STAY 0.5f          /* BS02_FSP_TIME_BATTLE_STAY_WAIT */
#define SUP_BS08_HALF 72.0f         /* actor center above the render origin */
#define SUP_BS08_SPAN 0.2f          /* AttackSpanTime; MaxFireNum 3, then 4 spans */
#define SUP_BS07_GRAVITY 3.0f       /* CustomGravityScalingRate */
#define SUP_FLOOR 704.0f
#define SUP_ICE_BLOCKS 6            /* BS02_FSP_ICEBLOCK_NUM_MAX */
#define SUP_ICE_HEIGHT 96.0f        /* BS02_FSP_ICEBLOCK_SINGLE_HEIGHT */
#define SUP_FREEZE_POSE 0.5f        /* BS02_FSP_TIME_BEFORE_FREEZING_WAIT */
#define SUP_ICE_CREATE (SUP_FREEZE_POSE + 0.1f)
#define SUP_FREEZE_FALL (SUP_ICE_CREATE + 0.5f)
/* CreateIceBlocks' base: Location.Z - CollisionHeight - OFFSET_TOP_FROM_BODY (50) - 96 * (6 - 0.5), at Note_46. */
#define SUP_ICE_BASE (989.2f - 50.0f - SUP_ICE_HEIGHT * 5.5f)
#define SUP_ICE_TOP (SUP_ICE_BASE + SUP_ICE_HEIGHT * (SUP_ICE_BLOCKS - 0.5f))
static const float sup_note46[3] = {-500.0f, 46500.0f, 989.2f};       /* Note_46, feet */
static const float sup_special[3] = {-600.0f, 45750.0f, 1100.0f};     /* CSpecialAttackSetLocation (emitter) */
static const float sup_bs07_system[3] = {1564.8164f, 44740.633f, 704.0f};  /* Note_5 (StateSkipStayStage14_3's) */
#define SUP_DRILL_SPEED 4800.0f     /* MN9Bs04Pawn RPunchMoveSpeed */
#define SUP_DRILL_RANGE 170.0f      /* Bs04_DemoType_Stage14_3 CDrillRangeLimit */
#define SUP_DRILL_CHECK 0.04f       /* RPunchAttackCheckTimeMin */
#define SUP_DRILL_ANGLE 15.0f       /* CFirstAttackAngle (CSecondAttackAngle 0) */
#define SUP_SEARCH 3000.0f          /* BS02_FSP_DIST_SEARCH_MAX */
#define SUP_FROZEN_SPEED 1000.0f    /* MN9Shell_Bs02FrozenShot MaxSpeed */
#define SUP_FROZEN_GRAVITY (CAMEO_GRAVITY * 0.2f)  /* StayGravity after StayWaitStartFall 0.1 */
#define SUP_FROZEN_DROP_DELAY 0.1f
#define SUP_FROZEN_HALF 30.0f       /* MN9Shell_Bs02FrozenShot.CollisionCylinder */
#define SUP_BULLET_SPEED 1500.0f    /* as src/boss_bs08.h BS08_BULLET_SPEED */
#define SUP_HIT_RADIUS 100.0f       /* the shells' CheckRadius */
#define SUP_FROZEN_DAMAGE 6         /* Bs02_FrozenShotFactorySupport: HE_Ice, HG_Player */
#define SUP_BULLET_DAMAGE 2         /* MN9Shell_Bs08FactoryBulletNormal: HG_Player */
/* MN9Bs08FactoryBit.UpdateMoveEndLocation: the depth bit the bullets ricochet off, from Bs08's Location. */
static const float sup_bs08_bit[3] = {-1500.0f, 100.0f, -200.0f};
#define NPC08_HIT_DAMAGE 1.6f       /* InterpData_9 HitDamage (Bs07Start 1 s) */
#define NPC08_EXPLODE 2.0f          /* StateDie: Sleep(2), BootEffectExplosion */
#define NPC08_HIDE 0.5f             /* Sleep(0.5), SetHidden */

static inline float cameo_clip_length(const FactoryCameos *c, int model, const char *clip) {
    const Character *ch = model == CAMEO_WHITE ? c->white_model : c->models[model];
    const int k = ch && clip ? character_clip(ch, clip) : -1;
    return k >= 0 ? character_clip_length(ch, k) : 0.5f;
}

static inline void cameo_play(CameoRun *r, const char *clip, int loop, float blend) {
    if (r->clip && !strcmp(r->clip, clip) && r->loop && loop) return;
    r->from_clip = r->clip, r->from_t = r->clip_t, r->from_loop = r->loop;
    r->clip = clip, r->clip_t = 0.0f, r->loop = loop;
    r->blend_time = blend;
    r->blend = blend > 0.0f && r->from_clip ? 0.0f : 1.0f;
}

static inline void cameo_sound_at(FactoryCameos *c, float y, const char *cue) {
    if (c->sound_count >= CAMEO_SOUNDS) return;
    c->sound_y[c->sound_count] = y;
    c->sounds[c->sound_count++] = cue;
}

static inline void cameo_sound(FactoryCameos *c, const CameoRun *r, const char *cue) {
    cameo_sound_at(c, r->pos[1], cue);
}

/* An emitter at the actor's socket (or its feet without one), spawned by factory_cameos_fx. */
static inline void cameo_burst(FactoryCameos *c, const CameoRun *r, const char *system, const char *socket) {
    if (c->burst_count >= CAMEO_BURSTS) return;
    const int index = (int)(r - &c->run[0][0]);
    CameoBurst *b = &c->bursts[c->burst_count++];
    b->system = system, b->socket = socket;
    b->d = index / CAMEO_ACTORS, b->k = index % CAMEO_ACTORS;
    memcpy(b->pos, r->pos, sizeof(b->pos));
}

static inline void cameo_fire(FactoryCameos *c, const CameoRun *r, int kind, const char *socket) {
    for (int i = 0; i < CAMEO_SHOTS; i++) {
        CameoShot *s = &c->shots[i];
        if (s->kind) continue;
        const int index = (int)(r - &c->run[0][0]);
        memset(s, 0, sizeof(*s));
        s->kind = kind, s->socket = socket, s->target = -1;
        s->d = index / CAMEO_ACTORS, s->k = index % CAMEO_ACTORS;
        memcpy(s->pos, r->pos, sizeof(s->pos));
        s->vel[1] = (float)r->side;
        return;
    }
}

static inline const char *cameo_idle_clip(int kind, int fly) {
    return kind == CK_WHITE ? "Npc01_Stay" : kind == CK_BS06 ? (fly ? "Bs06_OutA_Loop" : "Bs06_Stay")
         : kind == CK_BS05 ? "BS05_Stay" : kind == CK_BS01 ? "Bs01_Stay"
         : kind == CK_SUP02 ? "Bs02_Sit" : kind == CK_SUP08 ? "Bs08_StaySit"
         : kind == CK_SUP04 ? "Bs04_Stay" : kind == CK_SUP07 ? "Bs07_DemoStay"
         : kind == CK_NPC08 ? "Bs10_Stay" : "Bs03_Stay";
}

static inline void factory_cameos_reset(FactoryCameos *c) {
    const Character *models[CAMEO_MODELS];
    const Character *white = c->white_model;
    memcpy(models, c->models, sizeof(models));
    const Level *level = c->level;
    memset(c, 0, sizeof(*c));
    memcpy(c->models, models, sizeof(models));
    c->white_model = white;
    c->level = level;
    for (int d = 0; d < CAMEO_DEMOS; d++)
        for (int i = 0; i < cameo_demos[d].count; i++) {
            const CameoSpec *s = &cameo_demos[d].actors[i];
            CameoRun *r = &c->run[d][i];
            memcpy(r->pos, s->pos, sizeof(r->pos));
            r->yaw = r->base_yaw = s->yaw;
            r->visible = s->placed;
            r->fly = s->fly;
            r->action = -1;
            r->side = s->kind == CK_SUP02 ? -1 : 1;
            cameo_play(r, cameo_idle_clip(s->kind, s->fly), 1, 0.0f);
        }
}

static inline void factory_cameos_init(FactoryCameos *c, const Character *const models[CAMEO_MODELS], const Level *level) {
    memset(c, 0, sizeof(*c));
    for (int m = 0; m < CAMEO_MODELS; m++) c->models[m] = models ? models[m] : NULL;
    c->level = level;
    factory_cameos_reset(c);
}

/* Monotone cubic through the keys (CIM_CurveAutoClamped: flat at the ends and at extrema). */
static inline float cameo_tangent(const CameoKey *k, int i, int c) {
    const float d0 = (k[i].v[c] - k[i - 1].v[c]) / (k[i].t - k[i - 1].t);
    const float d1 = (k[i + 1].v[c] - k[i].v[c]) / (k[i + 1].t - k[i].t);
    if (d0 * d1 <= 0.0f) return 0.0f;
    const float m = (k[i + 1].v[c] - k[i - 1].v[c]) / (k[i + 1].t - k[i - 1].t);
    const float limit = 3.0f * fminf(fabsf(d0), fabsf(d1));
    return fabsf(m) > limit ? copysignf(limit, m) : m;
}

static inline void cameo_curve(const CameoKey *k, int n, float t, float out[3]) {
    if (!k || n <= 0) {
        out[0] = out[1] = out[2] = 0.0f;
        return;
    }
    if (t <= k[0].t || n == 1) {
        memcpy(out, k[0].v, sizeof(float) * 3);
        return;
    }
    if (t >= k[n - 1].t) {
        memcpy(out, k[n - 1].v, sizeof(float) * 3);
        return;
    }
    int i = 0;
    while (i + 1 < n - 1 && t >= k[i + 1].t) i++;
    const float dt = k[i + 1].t - k[i].t, u = (t - k[i].t) / dt;
    for (int c = 0; c < 3; c++) {
        const float m0 = i > 0 ? cameo_tangent(k, i, c) : 0.0f, m1 = i + 2 < n ? cameo_tangent(k, i + 1, c) : 0.0f;
        const float h00 = 2 * u * u * u - 3 * u * u + 1, h10 = u * u * u - 2 * u * u + u;
        const float h01 = -2 * u * u * u + 3 * u * u, h11 = u * u * u - u * u;
        out[c] = h00 * k[i].v[c] + h10 * dt * m0 + h01 * k[i + 1].v[c] + h11 * dt * m1;
    }
}

static inline float cameo_weight(const CameoWeight *w, int n, float t) {
    if (t <= w[0].t) return w[0].w;
    for (int i = 0; i + 1 < n; i++) {
        if (t >= w[i + 1].t) continue;
        const float u = (t - w[i].t) / (w[i + 1].t - w[i].t);
        return w[i].w + (w[i + 1].w - w[i].w) * u * u * (3 - 2 * u);
    }
    return w[n - 1].w;
}

/* The running Matinee: this frame's change of its offset (in the actor's frame at the Interp's start) and yaw. */
static inline void cameo_interp(const CameoSpec *s, CameoRun *r, float dt) {
    while (r->link < s->chain_n) {
        const CameoInterp *in = &s->chain[r->link];
        r->link_t += dt;
        const float t = fminf(r->link_t, in->length);
        float off[3], rot[3];
        cameo_curve(in->pos, in->pos_n, t, off);
        cameo_curve(in->rot, in->rot_n, t, rot);
        const float c = cosf(r->base_yaw), sn = sinf(r->base_yaw);
        const float d[3] = {off[0] - r->last_off[0], off[1] - r->last_off[1], off[2] - r->last_off[2]};
        r->pos[0] += d[0] * c - d[1] * sn;
        r->pos[1] += d[0] * sn + d[1] * c;
        r->pos[2] += d[2];
        r->yaw += (rot[2] - r->last_rot) * 0.017453293f;
        memcpy(r->last_off, off, sizeof(off));
        r->last_rot = rot[2];
        if (r->link_t < in->length) return;
        dt = r->link_t - in->length;
        r->link++;
        r->link_t = 0.0f;
        r->base_yaw = r->yaw;
        r->last_off[0] = r->last_off[1] = r->last_off[2] = r->last_rot = 0.0f;
    }
    r->chain_done = 1;
}

static inline void cameo_next(CameoRun *r) {
    r->action++;
    r->action_t = r->phase_t = 0.0f;
    r->phase = 0;
}

/* MN9Bs06PawnDemo: DemoStay / DemoMove sleep WaitTime; DemoHomingPlayerA closes on the player + offset (Fly_out
   within 300 in the man pose); DemoChangeFlyToMan / ManToFly swap Stay and the LocationHuntingLeave A loop. */
static inline void cameo_bs06(FactoryCameos *c, const CameoSpec *s, CameoRun *r, const Player *p, float dt) {
    if (r->clip && !strcmp(r->clip, "Bs06_OutA_Start") && r->clip_t >= cameo_clip_length(c, CAMEO_BS06, r->clip))
        cameo_play(r, "Bs06_OutA_Loop", 1, 0.0f);
    if (r->action >= s->action_n) return;
    if (r->action < 0) cameo_next(r);
    const CameoAction *a = &s->actions[r->action];
    switch (a->state) {
    case CA06_FLY_TO_MAN:
        cameo_play(r, "Bs06_Stay", 1, CAMEO_BLEND);
        r->fly = 0;
        cameo_next(r);
        return;
    case CA06_MAN_TO_FLY:
        if (r->phase == 0) {
            cameo_play(r, "Bs06_OutA_Herald", 0, r->appealed ? 0.3f : CAMEO_BLEND);
            cameo_sound(c, r, "bs06_move");  /* PlaySE(1) */
            r->phase = 1;
        }
        if (r->phase == 1 && r->action_t >= 0.23333f) {
            cameo_play(r, "Bs06_OutA_Start", 0, CAMEO_BLEND);
            r->fly = 1;
            r->phase = 2;
            cameo_next(r);
        }
        break;
    case CA06_HOMING: {
        const float target[3] = {a->a, p->y + a->b, p->z + 64.0f + a->c};
        const float d[3] = {target[0] - r->pos[0], target[1] - r->pos[1], target[2] - r->pos[2]};
        const float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (len >= CAMEO_HOMING_FINISH) {
            const float k = CAMEO_HOMING_QUICK * fminf(fmaxf(60.0f * dt, 0.0f), 1.0f / CAMEO_HOMING_QUICK);
            for (int i = 0; i < 3; i++) r->pos[i] += d[i] * k;
        }
        if (!r->appealed && len <= CAMEO_APPEAL_RADIUS && !r->fly) {
            cameo_play(r, "Bs06_Fly_out", 1, CAMEO_BLEND);
            r->appealed = 1;
        }
        const float want = a->yaw;  /* TargetRotator */
        r->yaw += (want - r->yaw) * fminf(1.0f, CAMEO_TURN_RATE * dt);
        if (r->action_t >= a->time) cameo_next(r);
        break;
    }
    default:
        if (!r->fly && a->state == CA06_WAIT) cameo_play(r, "Bs06_Stay", 1, CAMEO_BLEND);
        if (r->action_t >= a->time) cameo_next(r);
        break;
    }
    r->action_t += dt;
}

/* MN9Bs03PawnDemo: StateStay / StateDemoMove sleep MoveTime; BitOpen (BitHerald, Bit); BitAttack (Gather 0.3,
   BitAttackHerald / Start, 0.1 + 0.3 + 0.45 + 0.25); DischargeSign (SuctionStart 0.25) -> Discharge (Herald, Start,
   loop for 0.22 + MoveTime, DischargeEnd); StateDemoFinish hides it. The bits (as src/boss_bs03.h): CreateBits'
   CreateBitsNum orbit at DistForBits, gather over 0.3 s, ReplaceBits (InitMultiway: spread evenly, 0.3 s eased out)
   and fly at 2000 without world collision until the range limit; StartSparkBeam reaches each of them;
   FinishDischarge destroys the bits. */
#define CAMEO_BIT_DIST 180.0f
#define CAMEO_BIT_SPEED 2000.0f
#define CAMEO_BIT_ACCEL (2048.0f * 4.0f)
#define CAMEO_BIT_RANGE 10000.0f   /* DemoActionTbl's BitAttack FlightDistanceLimit */

static inline void cameo_bs03_destroy_bits(FactoryCameos *c, const CameoRun *r, int effects) {
    for (int i = 0; i < CAMEO_BITS; i++) {
        CameoBit *b = &c->bit03[i];
        if (b->state == CBIT_NONE) continue;
        if (effects && c->burst_count < CAMEO_BURSTS) {
            cameo_burst(c, r, "bs03_bit_break", NULL);
            memcpy(c->bursts[c->burst_count - 1].pos, b->pos, sizeof(b->pos));
        }
        b->state = CBIT_NONE;
    }
    if (effects) cameo_sound(c, r, "bs03_bit_erase");  /* SeBitBroken */
}

static inline void cameo_bs03_bits(FactoryCameos *c, const CameoRun *r, float dt) {
    c->bit03_t += dt;
    c->bit03_angle += 90.0f * dt;
    int n = 0, slot = 0;
    for (int i = 0; i < CAMEO_BITS; i++) n += c->bit03[i].state != CBIT_NONE;
    for (int i = 0; i < CAMEO_BITS; i++) {
        CameoBit *b = &c->bit03[i];
        switch (b->state) {
        case CBIT_FOLLOW:
        case CBIT_GATHER: {
            const float a = (c->bit03_angle + 360.0f / (float)(n > 0 ? n : 1) * (float)slot++) * 0.017453293f;
            const float dist = b->state == CBIT_GATHER ? CAMEO_BIT_DIST * fmaxf(0.0f, 1.0f - c->bit03_t / 0.3f)
                                                       : CAMEO_BIT_DIST;
            b->pos[0] = r->pos[0], b->pos[1] = r->pos[1] + cosf(a) * dist, b->pos[2] = r->pos[2] + sinf(a) * dist;
            break;
        }
        case CBIT_REPLACE: {
            const float t = fminf(1.0f, c->bit03_t / 0.3f), eased = 1.0f - (1.0f - t) * (1.0f - t);
            for (int j = 0; j < 3; j++) b->pos[j] = b->from[j] + b->dir[j] * CAMEO_BIT_DIST * eased;
            break;
        }
        case CBIT_FLY: {
            b->speed = fminf(CAMEO_BIT_SPEED, b->speed + CAMEO_BIT_ACCEL * dt);
            const float distance = hypotf(b->pos[1] - b->from[1], b->pos[2] - b->from[2]);
            const float remaining = fmaxf(0.0f, CAMEO_BIT_RANGE - distance);
            const float step = fminf(remaining, b->speed * dt);
            if (step >= remaining) b->state = CBIT_STOP;
            for (int j = 0; j < 3; j++) b->pos[j] += b->dir[j] * step;
            break;
        }
        default:
            break;
        }
    }
}

static inline void cameo_bs03(FactoryCameos *c, const CameoSpec *s, CameoRun *r, float dt) {
    if (r->action >= s->action_n) {
        r->visible = 0;
        cameo_bs03_destroy_bits(c, r, 0);
        return;
    }
    if (r->action < 0) cameo_next(r);
    const CameoAction *a = &s->actions[r->action];
    const float len = cameo_clip_length(c, CAMEO_BS03, r->clip);
    const float prev = r->action_t;
    r->action_t += dt;
    switch (a->state) {
    case CA03_BIT_OPEN:
        if (r->phase == 0) {
            cameo_play(r, "Bs03_BitHerald", 0, CAMEO_BLEND), r->phase = 1;
            for (int i = 0; i < CAMEO_BITS; i++) c->bit03[i].state = i < (int)a->a ? CBIT_FOLLOW : CBIT_NONE;  /* CreateBits */
        } else if (r->phase == 1 && r->clip_t >= len) cameo_play(r, "Bs03_Bit", 0, 0.0f), r->phase = 2;
        else if (r->phase == 2 && r->clip_t >= len) cameo_next(r);
        break;
    case CA03_BIT_ATTACK:
        if (prev <= 0.0f) {  /* SetBitsStatusGather */
            for (int i = 0; i < CAMEO_BITS; i++)
                if (c->bit03[i].state == CBIT_FOLLOW) c->bit03[i].state = CBIT_GATHER;
            c->bit03_t = 0.0f;
        }
        if (r->phase == 0 && r->action_t >= 0.3f) cameo_play(r, "Bs03_BitAttackHerald", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) cameo_play(r, "Bs03_BitAttackStart", 0, 0.0f), r->phase = 2;
        if (prev < 0.4f && r->action_t >= 0.4f) {  /* PlaySeBitOpen, ReplaceBits */
            cameo_sound(c, r, "bs03_bit_open");
            int n = 0, k = 0;
            for (int i = 0; i < CAMEO_BITS; i++) n += c->bit03[i].state == CBIT_GATHER;
            for (int i = 0; i < CAMEO_BITS; i++) {
                CameoBit *b = &c->bit03[i];
                if (b->state != CBIT_GATHER) continue;
                const float angle = 6.2831853f * (float)k++ / (float)n;
                memcpy(b->from, r->pos, sizeof(b->from));
                b->dir[0] = 0.0f, b->dir[1] = -sinf(angle), b->dir[2] = cosf(angle);
                b->state = CBIT_REPLACE;
            }
            c->bit03_t = 0.0f;
        }
        if (prev < 0.7f && r->action_t >= 0.7f)  /* SetBitsStatusFlight */
            for (int i = 0; i < CAMEO_BITS; i++) {
                CameoBit *b = &c->bit03[i];
                if (b->state != CBIT_REPLACE) continue;
                memcpy(b->from, b->pos, sizeof(b->from));
                b->speed = 0.0f, b->state = CBIT_FLY;
            }
        if (r->action_t >= 1.4f) cameo_next(r);
        break;
    case CA03_DISCHARGE:
        if (r->phase == 0) cameo_play(r, "Bs03_SuctionStart", 0, CAMEO_BLEND), cameo_sound(c, r, "bs03_charge"), r->phase = 1;
        else if (r->phase == 1 && r->action_t >= 0.25f) cameo_play(r, "Bs03_DischargeHerald", 0, 0.0f), r->phase = 2;
        else if (r->phase == 2 && r->clip_t >= len) cameo_play(r, "Bs03_DischargeStart", 0, 0.0f), r->phase = 3;
        else if (r->phase == 3 && r->clip_t >= len) cameo_play(r, "Bs03_Discharge", 1, 0.0f), r->phase = 4;
        else if (r->phase == 4 && r->action_t >= 0.25f + 0.22f + a->time) {
            cameo_play(r, "Bs03_DischargeEnd", 0, 0.0f), r->phase = 5;
            cameo_bs03_destroy_bits(c, r, 1);  /* FinishDischarge, DestroyBits */
        } else if (r->phase == 5 && r->clip_t >= len) cameo_next(r);
        break;
    default:
        cameo_play(r, a->state == CA03_MOVE ? "Bs03_Move" : "Bs03_Stay", 1, CAMEO_BLEND);
        if (r->action_t >= a->time) cameo_next(r);
        break;
    }
    cameo_bs03_bits(c, r, dt);
}

/* MN9Bs05PawnDemoStage14 over MN9Bs05Pawn's states: each action, then StateWait for its WaitTime. Jump: JumpHerald,
   JumpStart, the take-off speed JumpHeight (as src/boss_bs05.h) with JumpSpeedY / X, Up / Top / Down by the vertical
   speed, JumpLanding; Gatling: Setup, Herald 0.1, ShotSide every 0.1 per bullet, Return; Missile: Herald, Shot,
   Return. */
static inline void cameo_bs05(FactoryCameos *c, const CameoSpec *s, CameoRun *r, float dt) {
    if (r->action < 0) {
        cameo_next(r);
        r->floor_z = r->pos[2];
    }
    if (r->action >= s->action_n) {
        cameo_play(r, "BS05_Stay", 1, CAMEO_BLEND);
        return;
    }
    const CameoAction *a = &s->actions[r->action];
    const float len = cameo_clip_length(c, CAMEO_BS05, r->clip);
    r->action_t += dt;
    if (r->phase == 9) {  /* StateWait */
        cameo_play(r, "BS05_Stay", 1, CAMEO_BLEND);
        if ((r->wait -= dt) <= 0.0f) cameo_next(r);
        return;
    }
    switch (a->state) {
    case CA05_JUMP:
        if (r->phase == 0) cameo_play(r, "Bs05_JumpHerald", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) {
            cameo_play(r, "Bs05_JumpStart", 0, 0.0f);
            r->vz = a->a, r->vy = a->b, r->vx = a->c, r->air = 1, r->phase = 2;
            cameo_sound(c, r, "bs05_jump");  /* BS05_SeTbl[5] */
            cameo_burst(c, r, "bs05_jump", NULL);
        } else if (r->phase == 2) {
            r->pos[0] += r->vx * dt, r->pos[1] += r->vy * dt;
            r->vz -= CAMEO_GRAVITY * dt;
            r->pos[2] += r->vz * dt;
            if (strcmp(r->clip, "Bs05_JumpStart") || r->clip_t >= 0.183f)
                cameo_play(r, r->vz > 300.0f ? "Bs05_JumpUp" : r->vz < -300.0f ? "Bs05_JumpDown" : "Bs05_JumpTop",
                           r->vz > 300.0f || r->vz < -300.0f, 0.1f);
            if (r->pos[2] <= r->floor_z && r->vz <= 0.0f) {
                r->pos[2] = r->floor_z, r->air = 0;
                cameo_play(r, "Bs05_JumpLanding", 0, 0.05f);
                cameo_sound(c, r, "bs05_land");  /* StateJumpLanded: Bs05ComEff00 at 'Foot', BS05_SeTbl[0] */
                cameo_burst(c, r, "landing_smoke", "Foot");
                r->phase = 3;
            }
        } else if (r->phase == 3 && r->clip_t >= len) r->phase = 9, r->wait = a->time;
        break;
    case CA05_GATLING: {  /* GatFire: GatlingProjectileFire from Fire1..6 in turn, BS05_SeTbl[1] */
        static const char *const fire[6] = {"Fire1", "Fire2", "Fire3", "Fire4", "Fire5", "Fire6"};
        int shoot = 0;
        if (r->phase == 0) cameo_play(r, "Bs05_GatlingNormalSetup", 0, CAMEO_BLEND), r->phase = 1, r->shots = (int)a->a;
        else if (r->phase == 1 && r->clip_t >= len) cameo_play(r, "Bs05_GatlingNormalHerald", 1, 0.0f), r->phase = 2;
        else if (r->phase == 2 && r->clip_t >= 0.1f) cameo_play(r, "Bs05_GatlingNormalShotSide", 0, 0.0f), r->phase = 3, shoot = 1;
        else if (r->phase == 3 && r->clip_t >= 0.1f) {
            if (r->shots > 0) r->clip_t = 0.0f, shoot = 1;
            else cameo_play(r, "Bs05_GatlingNormalReturn", 0, 0.0f), r->phase = 4;
        } else if (r->phase == 4 && r->clip_t >= len) r->phase = 9, r->wait = a->time;
        if (shoot) {
            cameo_fire(c, r, CSHOT_GATLING, fire[r->gat]);
            cameo_sound(c, r, "bs05_shot");
            r->gat = (r->gat + 1) % 6;
            r->shots--;
        }
        break;
    }
    case CA05_MISSILE: {  /* StateFootMissile: Herald (Sleep 0.8), MissileFire x4 every 0.2, Sleep 0.4, Return */
        static const char *const feet[4] = {"LFoot_Fire1", "LFoot_Fire2", "LFoot_Fire3", "LFoot_Fire4"};
        r->phase_t += dt;
        if (r->phase == 0) cameo_play(r, "BS05_FootMissileHerald", 0, CAMEO_BLEND), r->phase = 1, r->phase_t = 0.0f;
        else if (r->phase == 1 && r->phase_t >= 0.8f && r->clip_t >= len) r->phase = 2, r->shots = 4, r->phase_t = 0.2f;
        else if (r->phase == 2 && r->phase_t >= 0.2f) {
            if (r->shots > 0) {
                r->shots--;
                cameo_play(r, "BS05_FootMissileShot", 0, 0.0f);
                r->clip_t = 0.0f;
                cameo_fire(c, r, CSHOT_MISSILE, feet[r->shots]);  /* BootMissileSmokeEffect: BS05_SeTbl[3] */
                cameo_burst(c, r, "bs05_missile_smoke", feet[r->shots]);
                cameo_sound(c, r, "bs05_missile");
                r->phase_t = 0.0f;
            } else if (r->phase_t >= 0.4f) {
                cameo_play(r, "BS05_FootMissileReturn", 0, 0.0f), r->phase = 3;
            }
        } else if (r->phase == 3 && r->clip_t >= len) r->phase = 9, r->wait = a->time;
        break;
    }
    default:
        r->phase = 9, r->wait = a->time;
        break;
    }
}

/* MN9Bs01PawnDemoStage14: StateStay sleeps MoveTime; DemoMoveSign (LariatHerald, Sleep 1) -> DemoMove sleeps
   MoveTime; DemoExplosion (Herald, Attack, Return); DemoHellFire (HellfireHerald for HellfireSignTime,
   HellfireHeraldEnd). BossIdling's StartBodyFireEffect (BodyFire on the head, chest and hands, SeTable[6]); the
   fire dash from 1 s into the sign, the explosion charge over its herald, MN9Shell_Bs01Explosion (bSuppressSounds) at
   the attack, StartHellfire's BodyFireHellfire on from then on (fx: cameo_attachments). */
static inline void cameo_bs01(FactoryCameos *c, const CameoSpec *s, CameoRun *r, float dt) {
    if (r->action >= s->action_n) return;
    if (r->action < 0) cameo_next(r), cameo_sound(c, r, "bs01_tackle");
    const CameoAction *a = &s->actions[r->action];
    const float len = cameo_clip_length(c, CAMEO_BS01, r->clip);
    r->action_t += dt;
    switch (a->state) {
    case CA01_MOVE:
        if (r->phase == 0) cameo_play(r, "Bs01_LariatHeraldStart", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) cameo_play(r, "Bs01_LariatHerald", 1, 0.0f), r->phase = 2, r->phase_t = 0;
        else if (r->phase == 2 && (r->phase_t += dt) >= 1.0f + a->time) cameo_next(r);
        break;
    case CA01_EXPLOSION:
        if (r->phase == 0) cameo_play(r, "Bs01_ExplosionAttackHerald", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) {
            cameo_play(r, "Bs01_ExplosionAttack", 0, 0.0f), r->phase = 2;
            cameo_burst(c, r, "bs01_explosion", NULL);
        } else if (r->phase == 2 && r->clip_t >= len) cameo_play(r, "Bs01_ExplosionAttackReturn", 0, 0.0f), r->phase = 3;
        else if (r->phase == 3 && r->clip_t >= len) cameo_next(r);
        break;
    case CA01_HELLFIRE:
        r->appealed = 1;
        if (r->phase == 0) cameo_play(r, "Bs01_HellfireHeraldStart", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) cameo_play(r, "Bs01_HellfireHerald", 1, 0.0f), r->phase = 2, r->phase_t = 0;
        else if (r->phase == 2 && (r->phase_t += dt) >= CAMEO_HELLFIRE_SIGN) cameo_play(r, "Bs01_HellfireHeraldEnd", 0, 0.0f), r->phase = 3;
        else if (r->phase == 3 && r->clip_t >= len) cameo_next(r);
        break;
    default:
        cameo_play(r, "Bs01_Stay", 1, CAMEO_BLEND);
        if (r->action_t >= a->time) cameo_next(r);
        break;
    }
}

/* MN9Npc01Pawn: the Kismet flag moves on from the first Stay after its Time; Talk (TalkStart, Talking) for its Time
   with AnimBlendTime; the last Stay waits for a flag that never comes. */
static inline void cameo_white(const FactoryCameos *c, const CameoSpec *s, CameoRun *r, float dt) {
    if (r->action < 0) cameo_next(r);
    if (r->action >= s->action_n - 1) {
        cameo_play(r, "Npc01_Stay", 1, s->actions[s->action_n - 1].a);
        return;
    }
    const CameoAction *a = &s->actions[r->action];
    r->action_t += dt;
    if (a->state == CANPC_TALK && r->phase == 0) cameo_play(r, "Npc01_TalkStart", 0, a->a), r->phase = 1;
    else if (a->state == CANPC_TALK && r->phase == 1 && r->clip_t >= cameo_clip_length(c, CAMEO_WHITE, r->clip))
        cameo_play(r, "Npc01_Talking", 1, 0.0f), r->phase = 2;
    if (r->action_t >= a->time) cameo_next(r);
}

static inline void cameo_sup02_jump(FactoryCameos *c, CameoRun *r) {
    r->floor_z = r->pos[2];
    r->vz = sqrtf(2.0f * CAMEO_GRAVITY * SUP_BS02_JUMP), r->air = 1;
    cameo_play(r, "Bs02_JumpStart", 0, 0.0f);
    cameo_sound(c, r, "bs02_jump");
    r->action = 3;
}

/* MN9Bs02FactorySupportPawn: StateSitting until bEndSit -> SitEnd -> AngryJumpHerald -> AngryJump (800 up, JumpStart
   rising, JumpTop / JumpDown falling) -> Landed, 0.15 s, again until bEndAngry -> WaterHoverHerald -> WaterHover to
   Note_46 (2 s, quadratic in / out) -> Freezing (0.5 + 0.1 + 0.5) -> FreezingFall onto its ice blocks ->
   WaitBattleStart -> bStartBattle: BattleStay 0.5, FrozenShot herald / shot / return; bEndBattle: Turn, Victory.
   SeJump / SeLand, WaterHoverEffect (omen jet on Fire_LIN, the advanced jet after 1 s) with its spray on the floor,
   SeFreeze and the freeze breath on Fire_REX, ShotFrozenBullet at the enemy nearest Beck (SearchTarget).
   Port: the ice blocks hold it at Note_46. */
static inline void cameo_sup02(FactoryCameos *c, CameoRun *r, float dt) {
    if (r->action < 0) r->action = 0;
    const float len = cameo_clip_length(c, CAMEO_BS02, r->clip), t = c->d3_t;
    const int battle = c->d3_phase == D3P_BATTLE, ended = c->d3_phase >= D3P_END;
    r->phase_t += dt;
    switch (r->action) {
    case 0:  /* sitting */
        if (battle && t >= SUP_END_SIT) cameo_play(r, "Bs02_SitEnd", 0, CAMEO_BLEND), r->action = 1;
        if (ended) r->action = 9;
        break;
    case 1:  /* SitEnd -> JumpHerald */
        if (r->clip_t >= len) cameo_play(r, "Bs02_JumpHerald", 0, 0.0f), r->action = 2;
        break;
    case 2:  /* herald -> jump */
        if (r->clip_t >= len) cameo_sup02_jump(c, r);
        break;
    case 3:  /* AngryJump */
        r->vz -= CAMEO_GRAVITY * dt;
        r->pos[2] += r->vz * dt;
        if (r->vz < 0.0f) {
            const char *clip = r->vz > -300.0f ? "Bs02_JumpTop" : "Bs02_JumpDown";
            if (strcmp(r->clip, clip)) cameo_play(r, clip, r->vz <= -300.0f, 0.1f);
        }
        if (r->pos[2] <= r->floor_z && r->vz < 0.0f) {
            r->pos[2] = r->floor_z, r->air = 0;
            cameo_play(r, "Bs02_JumpLanding", 0, 0.05f);
            cameo_sound(c, r, "bs02_land");
            r->action = 4, r->phase_t = 0.0f;
        }
        break;
    case 4:  /* StateAngryJumpLanded */
        if (r->phase_t < SUP_BS02_LAND_WAIT) break;
        if (t >= SUP_END_ANGRY || ended) {
            cameo_play(r, "Bs02_WaterHoverHerald", 0, CAMEO_BLEND);
            r->action = 5;
        } else cameo_sup02_jump(c, r);
        break;
    case 5:  /* WaterHoverHerald */
        if (r->clip_t >= len) {
            cameo_play(r, "Bs02_WaterHoverRotation", 1, 0.0f);
            r->pos[2] += 30.0f;  /* MoveStartPosition */
            r->vx = r->pos[0], r->vy = r->pos[1], r->vz = r->pos[2];
            r->action = 6, r->phase_t = 0.0f;
        }
        break;
    case 6: {  /* WaterHover: VEasingQuadraticInOut over BS02_FSP_TIME_WATERHOVER */
        const float u = fminf(r->phase_t / SUP_BS02_HOVER, 1.0f);
        const float e = u < 0.5f ? 2.0f * u * u : 1.0f - 2.0f * (1.0f - u) * (1.0f - u);
        const float from[3] = {r->vx, r->vy, r->vz};
        for (int i = 0; i < 3; i++) r->pos[i] = from[i] + (sup_note46[i] - from[i]) * e;
        if (u >= 1.0f) r->action = 7, r->phase_t = 0.0f;
        break;
    }
    case 7:  /* Freezing, CreateIceBlocks, FreezingFall onto the blocks */
        if (r->phase_t >= SUP_FREEZE_POSE) cameo_play(r, "Bs02_WaterFreeze", 1, CAMEO_BLEND);
        if (r->phase_t >= SUP_ICE_CREATE && !r->appealed) r->appealed = 1, cameo_sound(c, r, "bs02_freeze");
        if (r->phase_t >= SUP_FREEZE_FALL) {
            r->vz = 0.0f;
            cameo_play(r, "Bs02_BehindJumpLanding", 0, 0.0f);
            r->action = 11;
        }
        break;
    case 11:  /* StateFreezingFall */
        r->vz -= CAMEO_GRAVITY * dt;
        r->pos[2] += r->vz * dt;
        if (r->pos[2] <= SUP_ICE_TOP) {
            r->pos[2] = SUP_ICE_TOP;
            cameo_play(r, "Bs02_BehindStaySpecial", 1, CAMEO_BLEND), r->action = 8;
        }
        break;
    case 8:  /* WaitBattleStart */
        if ((battle && t >= SUP_START_BATTLE) || ended) r->action = 10, r->phase_t = 0.0f;
        break;
    case 10:  /* BattleStay -> shoot */
        if (ended) {
            cameo_play(r, "Bs02_BehindTurn", 0, CAMEO_BLEND), r->action = 9;
            break;
        }
        if (r->phase == 0 && r->phase_t >= SUP_BS02_STAY) cameo_play(r, "Bs02_BehindFrozenShotHerald", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) {
            cameo_play(r, "Bs02_BehindFrozenShot", 0, 0.0f), r->phase = 2;
            cameo_fire(c, r, CSHOT_FROZEN, "Fire_REX");
        } else if (r->phase == 2 && r->clip_t >= len) cameo_play(r, "Bs02_BehindFrozenShotReturn", 0, 0.0f), r->phase = 3;
        else if (r->phase == 3 && r->clip_t >= len) {
            cameo_play(r, "Bs02_BehindStaySpecial", 1, CAMEO_BLEND);
            r->phase = 0, r->phase_t = 0.0f;
        }
        break;
    case 9:  /* Turn -> Victory */
        if (strcmp(r->clip, "Bs02_BehindTurn") == 0 && r->clip_t >= len) cameo_play(r, "Bs02_ShakeHand", 1, CAMEO_BLEND);
        else if (strcmp(r->clip, "Bs02_BehindTurn") && strcmp(r->clip, "Bs02_ShakeHand"))
            cameo_play(r, "Bs02_BehindTurn", 0, CAMEO_BLEND);
        break;
    default:
        break;
    }
}

static inline void cameo_bs08_bit_origin(const CameoRun *r, float out[3]) {
    memcpy(out, r->pos, sizeof(r->pos));
    out[2] += SUP_BS08_HALF;
}

/* MN9Bs08FactorySupportPawn: StateSitting until bStartFireBit -> BitHerald -> BitAttack (CreateBits) -> StaySit;
   bStartBattle: DepthShotHerald, DepthShotStay, FireBullet three times 0.2 s apart then a 0.8 s pause; bEndBattle:
   StateVictory (0.3 s, DepthShotReturnStart, DepthShotReturn). The bullets ricochet off the depth bit (not drawn) to
   SelectTarget's enemy (factory_cameos_fx). */
static inline void cameo_sup08(FactoryCameos *c, CameoRun *r, float dt) {
    if (r->action < 0) r->action = 0;
    const float len = cameo_clip_length(c, CAMEO_BS08, r->clip), t = c->d3_t;
    const int battle = c->d3_phase == D3P_BATTLE, ended = c->d3_phase >= D3P_END;
    r->phase_t += dt;
    if (ended && r->action < 5) r->action = 5, r->phase_t = 0.0f;
    switch (r->action) {
    case 0:
        if (battle && t >= SUP_FIRE_BIT) cameo_play(r, "Bs08_BitHerald", 0, CAMEO_BLEND), r->action = 1;
        break;
    case 1:  /* StateFireBit: BS08_SeTbl[5], CreateBits */
        if (r->clip_t >= len) {
            cameo_play(r, "Bs08_BitAttack", 0, 0.0f), cameo_sound(c, r, "bs08_bit_spread"), r->action = 2;
            cameo_bs08_bit_origin(r, c->bit08.from);
            memcpy(c->bit08.pos, c->bit08.from, sizeof(c->bit08.pos));
            c->bit08.state = CBIT_FLY, c->bit08_t = 0.0f;
        }
        break;
    case 2:
        if (r->clip_t >= len) cameo_play(r, "Bs08_StaySit", 1, 0.0f), r->action = 3;
        break;
    case 3:  /* StateBattle: BS08_SeTbl[3] */
        if (t >= SUP_START_BATTLE) {
            cameo_play(r, "Bs08_DepthShotHerald", 0, CAMEO_BLEND), r->action = 4, r->shots = 0;
            cameo_sound(c, r, "bs08_set_arm");
        }
        break;
    case 4:  /* StateBattle: Fire / Span / LongSpan; FireBullet at the depth bit, BS08_SeTbl[4] */
        if (!strcmp(r->clip, "Bs08_DepthShotHerald") && r->clip_t >= len) {
            cameo_play(r, "Bs08_DepthShotStay", 1, 0.0f);
            r->phase_t = 0.0f, r->wait = SUP_BS08_SPAN * 4.0f;
        } else if (strcmp(r->clip, "Bs08_DepthShotHerald") && r->phase_t >= r->wait) {
            cameo_play(r, "Bs08_DepthShotAttack", 0, 0.0f);
            cameo_fire(c, r, CSHOT_BS08, "Fire");
            cameo_sound(c, r, "bs08_shot");
            r->phase_t = 0.0f;
            r->wait = ++r->shots % 3 ? SUP_BS08_SPAN : SUP_BS08_SPAN * 4.0f;
        } else if (!strcmp(r->clip, "Bs08_DepthShotAttack") && r->clip_t >= len) {
            cameo_play(r, "Bs08_DepthShotStay", 1, 0.0f);
        }
        break;
    case 5:  /* StateVictory */
        if (r->phase_t >= 0.3f && r->phase == 0) cameo_play(r, "Bs08_DepthShotReturnStart", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) cameo_play(r, "Bs08_DepthShotReturn", 0, 0.0f), r->phase = 2;
        break;
    default:
        break;
    }
    if (c->bit08.state == CBIT_FLY) {  /* MN9Bs08FactoryBit StateMove3: to the depth point, MoveTimeTable[3] 0.3 s */
        c->bit08_t += dt;
        const float u = fminf(1.0f, c->bit08_t / 0.3f);
        for (int j = 0; j < 3; j++) c->bit08.pos[j] = c->bit08.from[j] + sup_bs08_bit[j] * u * u;
        if (u >= 1.0f) c->bit08.state = CBIT_STOP;
    }
}

/* MN9Bs04PawnDemoStage14 at Bs19PawnR: StateDemoStay (CStayTime 1) -> StateDemoAttackA (RPunchAttack1 herald,
   PlaySE(5), CFirstAttackSignTime 1, SetRPunchAngle(-15), PlaySE(6), the drill (SCSB_Drill BoneTranslation.Y at
   RPunchMoveSpeed) out to CDrillRangeLimit 170 where it sticks: PlaySE(7), the spark, End, CFirstAttackDelayTime 0.5)
   -> StateDemoAttackB (RPunchAttack2, 0.5, angle 0, 0.75) -> StateDemoAttackReturn0 (both drills back, PlaySE(8))
   -> Return1 -> Stay; once the system is destroyed: Return, ChangeHand (hands), StateDemoAppeal (DemoGutsPoseStart,
   DemoGutsPose). RPunchLR: A's the left drill facing right, B the other. */
static inline void cameo_sup04(FactoryCameos *c, CameoRun *r, float dt) {
    if (r->action < 0) r->action = 0;
    const float len = cameo_clip_length(c, CAMEO_BS04, r->clip);
    const int ended = c->d3_phase >= D3P_END;
    static const char *const herald_start[2] = {"Bs04_RPunchAttack1HeraldStart", "Bs04_RPunchAttack2HeraldStart"};
    static const char *const herald[2] = {"Bs04_RPunchAttack1Herald", "Bs04_RPunchAttack2Herald"};
    static const char *const attack[2] = {"Bs04_RPunchAttack1Start", "Bs04_RPunchAttack2Start"};
    static const char *const attack_end[2] = {"Bs04_RPunchAttack1End", "Bs04_RPunchAttack2End"};
    static const char *const drill_socket[2] = {"L_Drill", "R_Drill"};
    static const float sign[2] = {1.0f, 0.5f}, delay[2] = {0.5f, 0.75f};
    r->phase_t += dt;
    const int k = r->action & 1, lr = r->side > 0 ? k : 1 - k;
    switch (r->phase) {
    case 0:  /* StateDemoStay */
        if (ended && r->fly) cameo_play(r, "Bs04_RPunchChangeHand", 0, CAMEO_BLEND), r->phase = 7;
        else if (r->phase_t >= 1.0f) {
            cameo_play(r, "Bs04_RPunchChangeDrill", 0, CAMEO_BLEND);
            r->fly = 1, r->action = 0, r->phase = 1;
        }
        break;
    case 1:  /* drills out -> herald */
        if (r->clip_t >= len) cameo_play(r, herald_start[k], 0, 0.0f), cameo_sound(c, r, "bs04_drill_ready"), r->phase = 2;
        break;
    case 2:
        if (r->clip_t >= len) cameo_play(r, herald[k], 1, 0.0f), r->phase = 3, r->phase_t = 0.0f;
        break;
    case 3:
        if (r->phase_t >= sign[k]) {
            cameo_play(r, attack[k], 0, 0.0f), r->phase = 4, r->phase_t = 0.0f;
            cameo_sound(c, r, "bs04_drill_shoot");
        }
        break;
    case 4:  /* SetRPunchMove until bAdsorptionWall (not before RPunchAttackCheckTimeMin) */
        r->drill[lr] = fminf(SUP_DRILL_RANGE, r->drill[lr] + SUP_DRILL_SPEED * dt);
        if (r->drill[lr] >= SUP_DRILL_RANGE && r->phase_t >= SUP_DRILL_CHECK) {
            cameo_play(r, attack_end[k], 0, 0.0f), r->phase = 5;
            cameo_sound(c, r, "bs04_drill_stick");
            cameo_burst(c, r, "bs04_spark", drill_socket[lr]);
            if (k == 0) c->events |= CAMEO_EV_TOWER_RIGHT;
        }
        break;
    case 5:
        if (r->clip_t >= len) r->phase = 6, r->phase_t = 0.0f;
        break;
    case 6:
        if (r->phase_t < delay[k]) break;
        if (k == 0) {
            r->action = 1;
            cameo_play(r, herald_start[1], 0, CAMEO_BLEND), cameo_sound(c, r, "bs04_drill_ready"), r->phase = 2;
        } else {
            r->phase = 11;
        }
        break;
    case 11:  /* StateDemoAttackReturn0 */
        for (int i = 0; i < 2; i++) r->drill[i] = fmaxf(0.0f, r->drill[i] - SUP_DRILL_SPEED * dt);
        if (r->drill[0] <= 0.0f && r->drill[1] <= 0.0f) {
            cameo_play(r, "Bs04_RPunchAttackReturn", 0, CAMEO_BLEND), r->phase = 8;
            cameo_sound(c, r, "bs04_drill_back");
        }
        break;
    case 8:  /* StateDemoAttackReturn1 */
        if (r->clip_t < len) break;
        if (ended) cameo_play(r, "Bs04_RPunchChangeHand", 0, 0.0f), r->phase = 7;
        else cameo_play(r, "Bs04_Stay", 1, CAMEO_BLEND), r->phase = 0, r->phase_t = 0.0f;
        break;
    case 7:  /* ChangeHand -> StateDemoAppeal */
        if (r->clip_t >= len) r->fly = 0, cameo_play(r, "Bs04_DemoGutsPoseStart", 0, 0.0f), r->phase = 9;
        break;
    case 9:
        if (r->clip_t >= len) cameo_play(r, "Bs04_DemoGutsPose", 1, 0.0f), r->phase = 10;
        break;
    default:
        break;
    }
}

/* Bs07_DemoType_Stage14_3's DemoActionTbl after the FallSlash, up to AttackSystemLoop, and its
   DemoActionSystemAttackTbl (looped): StateNo, MoveTime, JumpSpeedZ (the take-off speed), JumpSpeedY / X. */
enum { S07_STAY, S07_JUMP, S07_TALK_HOP, S07_TURN, S07_LAND_SLASH, S07_AERIAL_SLASH };
typedef struct { int state; float time, z, y, x; } Sup07Entry;
static const Sup07Entry sup07_demo[7] = {
    {S07_STAY, 0.1f, 0, 0, 0}, {S07_TALK_HOP, 10.0f, 1500, -500, 0}, {S07_TURN, 0, 0, 0, 0}, {S07_STAY, 0.5f, 0, 0, 0},
    {S07_STAY, 6.0f, 0, 0, 0}, {S07_JUMP, 10.0f, 5000, -450, 2500}, {S07_TURN, 0, 0, 0, 0}};
static const Sup07Entry sup07_system[15] = {
    {S07_STAY, 0.5f, 0, 0, 0},           {S07_LAND_SLASH, 0.2f, 0, 0, 0},    {S07_STAY, 0.5f, 0, 0, 0},
    {S07_JUMP, 0.1f, 4000, 1500, 0},     {S07_AERIAL_SLASH, 10.0f, 0, 0, 0}, {S07_TURN, 0, 0, 0, 0},
    {S07_LAND_SLASH, 0.2f, 0, 0, 0},     {S07_STAY, 0.5f, 0, 0, 0},          {S07_JUMP, 0.1f, 2500, 0, 0},
    {S07_AERIAL_SLASH, 10.0f, 0, 0, 0},  {S07_LAND_SLASH, 0.2f, 0, 0, 0},    {S07_STAY, 0.5f, 0, 0, 0},
    {S07_JUMP, 0.1f, 4000, -1500, 0},    {S07_AERIAL_SLASH, 10.0f, 0, 0, 0}, {S07_TURN, 0, 0, 0, 0}};
#define SUP_BS07_RANGE 800.0f   /* SystemAttackMoveRangeYPlus (Minus 0) from SystemAttackBaseLocation */
#define SUP_BS07_STIFF 0.7f     /* GetStiffTime, as src/boss_bs07.h */
#define SUP_BS07_TALK_Y 44880.0f  /* Staging in front of Beck at Note_32 (44550) for MS0009. */
#define SUP_BS07_SPECIAL_SIGN 0.3f    /* DemoActionTbl's SpecialSlash MoveTime after takeoff */
#define SUP_BS07_SPECIAL_SPEED 5000.0f
#define SUP_BS07_SPECIAL_DIVE 0.55f
#define SUP_BS07_DIVE_SPEED 2600.0f
#define SUP_BS07_EXIT_Z (SUP_FLOOR - 240.0f)
/* Ceiling under the upper floor, used by the port's local support-pawn motion. */
#define SUP_BS07_CEILING 1300.0f

static inline int cameo_sup07_fall(CameoRun *r, float g, float dt, int ceiling) {
    r->vz -= g * dt;
    r->pos[2] += r->vz * dt;
    if (ceiling && r->pos[2] > SUP_BS07_CEILING)
        r->pos[2] = SUP_BS07_CEILING, r->vz = fminf(r->vz, 0.0f);
    if (r->pos[2] > SUP_FLOOR) return 0;
    r->pos[2] = SUP_FLOOR, r->air = 0, r->vz = r->vy = r->vx = 0.0f;
    return 1;
}

static inline void cameo_sup07_move_y(FactoryCameos *c, CameoRun *r, int system, float dt) {
    r->pos[1] += r->vy * dt;
    if (system) r->pos[1] = fminf(fmaxf(r->pos[1], c->bs07_system_y), c->bs07_system_y + SUP_BS07_RANGE);
}

/* One table entry (StateStayDemo, StateJumpDemo / StateLandingDemo, StateTurnDemo, StateLandSlashDemo / Finish,
   StateAerialSlashDemo / Finish); 1 when it has gone to the next. */
static inline int cameo_sup07_entry(FactoryCameos *c, CameoRun *r, const Sup07Entry *e, int system, float len, float g,
                                    float dt) {
    switch (e->state) {
    case S07_STAY:
        if (r->phase == 0) cameo_play(r, system ? "Bs07_Stay" : "Bs07_DemoStay", 1, CAMEO_BLEND), r->phase = 1, r->wait = e->time;
        return (r->wait -= dt) <= 0.0f;
    case S07_TURN:  /* TurnStart, SetFaceLR, TurnEnd */
        if (r->phase == 0) cameo_play(r, "Bs07_TurnIn", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) r->side = -r->side, cameo_play(r, "Bs07_TurnOut", 0, 0.0f), r->phase = 2;
        else if (r->phase == 2 && r->clip_t >= len) return 1;
        return 0;
    case S07_LAND_SLASH:  /* GroundTurnCut along the facing (boss_bs07's cut: 4000 / 800) for MoveTime */
        if (r->phase == 0) {
            cameo_play(r, "Bs07_RollCutLoop", 1, CAMEO_BLEND);
            cameo_burst(c, r, "landing_smoke", NULL);  /* CreateSmokeEffectMiddle */
            r->phase = 1, r->wait = e->time, r->vy = 0.0f;
        }
        if (r->phase == 1) {
            r->vy = fmaxf(-800.0f, fminf(800.0f, r->vy + (float)r->side * 4000.0f * dt));
            cameo_sup07_move_y(c, r, system, dt);
            if ((r->wait -= dt) <= 0.0f) {  /* StateLandSlashDemoFinish: SeTable[8], GroundTurnCutEnd, stiff, Return */
                c->events |= CAMEO_EV_TOWER_LEFT;
                cameo_sound(c, r, "bs07_roll_end");
                cameo_play(r, "Bs07_RollCutEND", 0, 0.0f), r->phase = 2, r->vy = 0.0f;
            }
        } else if (r->phase == 2 && r->clip_t >= len) r->phase = 3, r->wait = SUP_BS07_STIFF;
        else if (r->phase == 3 && (r->wait -= dt) <= 0.0f) cameo_play(r, "Bs07_RollCutReturn", 0, 0.0f), r->phase = 4;
        else if (r->phase == 4 && r->clip_t >= len) return 1;
        return 0;
    case S07_AERIAL_SLASH:  /* only while falling */
        if (!r->air && r->phase == 0) return 1;
        if (r->phase == 0) cameo_play(r, "Bs07_AirRollCutLoop", 1, CAMEO_BLEND), r->phase = 1;
        if (r->phase == 1) {
            cameo_sup07_move_y(c, r, system, dt);
            if (cameo_sup07_fall(r, g, dt, 1)) {  /* StateAerialSlashDemoFinish: SeTable[7], [8] */
                c->events |= CAMEO_EV_TOWER_LEFT;
                cameo_sound(c, r, "bs07_land"), cameo_sound(c, r, "bs07_roll_end");
                cameo_play(r, "Bs07_AirRollCutLanding", 0, 0.0f), r->phase = 2;
            }
        } else if (r->phase == 2 && r->clip_t >= len) r->phase = 3, r->wait = SUP_BS07_STIFF;
        else if (r->phase == 3 && (r->wait -= dt) <= 0.0f) cameo_play(r, "Bs07_AirRollCutReturn", 0, 0.0f), r->phase = 4;
        else if (r->phase == 4 && r->clip_t >= len) return 1;
        return 0;
    case S07_JUMP:
    case S07_TALK_HOP:  /* JumpSign, JumpInit (SeTable[3], the small smoke), MoveTime after the top, Landing */
        if (e->x > 0.0f && r->phase == 0 && c->d3_phase == D3P_SCENE && !c->d3_supports) return 0;
        if (r->phase == 0) cameo_play(r, "Bs07_JampHerald", 0, CAMEO_BLEND), r->phase = 1;
        else if (r->phase == 1 && r->clip_t >= len) {
            cameo_sound(c, r, "bs07_jump");
            cameo_burst(c, r, "dash_smoke", NULL);
            cameo_play(r, "Bs07_JampStart", 0, 0.0f);
            r->vz = e->z, r->vy = e->y, r->air = 1, r->phase = 2, r->wait = e->time, r->phase_t = 0.0f;
        } else if (r->phase == 2) {
            if (e->x > 0.0f) {
                r->pos[0] = fminf(r->pos[0] + e->x * dt, sup_bs07_system[0]);
                const float dy = sup_bs07_system[1] - r->pos[1], step = fabsf(e->y) * dt;
                r->pos[1] += fmaxf(-step, fminf(step, dy));
            } else {
                cameo_sup07_move_y(c, r, system, dt);
                if (e->state == S07_TALK_HOP) r->pos[1] = fmaxf(r->pos[1], SUP_BS07_TALK_Y);
            }
            const int landed = cameo_sup07_fall(r, g, dt, !e->x), falling = r->vz <= 0.0f;
            if (r->clip_t >= len || strcmp(r->clip, "Bs07_JampStart")) {
                const char *clip = falling ? "Bs07_JampDown" : "Bs07_JampUp";
                if (strcmp(r->clip, clip)) cameo_play(r, clip, 1, 0.05f);
            }
            if (landed) cameo_play(r, "Bs07_JampLanding", 0, 0.05f), r->phase = 3;
            else if (falling && (r->wait -= dt) <= 0.0f) return 1;
        } else if (r->phase == 3 && r->clip_t >= len) return 1;
        return 0;
    default:
        return 0;
    }
}

/* MN9Bs07PawnDemo (DemoActionTbl): BossIdlingDemo until EnableDemoMove (InterpData_9 Bs07Start) -> FallSlash
   (DownCutHerald, DownCutLoop falling at CustomGravityScalingRate 3, the landing as StateFallSlashEndDemo) -> the
   table: a hop toward Beck, Turn, face Beck through the dialogue, then the jump into the background, Turn -> AttackSystemLoop at Bs19PawnL (the land /
   aerial slash table from SystemAttackBaseLocation) until bDestroyedSystem; EndDemo: the special slash from
   CSpecialAttackSetLocation (SPAttackHerald, SPAttackLoop, bs07_HelpSlash), then an airborne exit. SeTable[1] and
   FallCutEffect while falling, SeTable[2] landing, SeTable[3] with the small smoke on each jump, GroundTurnCutEffect /
   AerialTurnCutEffect and TurnCutLoopSe while slashing, SeTable[8] (and [7] in the air) when a slash ends.
   Port: depth motion stops at the rear platform; system attacks use the landing position as their Y anchor. */
static inline void cameo_sup07(FactoryCameos *c, CameoRun *r, float dt) {
    if (r->action < 0) r->action = 0;
    const float len = cameo_clip_length(c, CAMEO_BS07, r->clip), g = CAMEO_GRAVITY * SUP_BS07_GRAVITY;
    r->phase_t += dt;
    if (c->d3_phase >= D3P_END && r->action < 7) {
        const int side = sup_special[1] >= r->pos[1] ? 1 : -1;
        cameo_play(r, side != r->side ? "Bs07_TurnIn" : "Bs07_JampHerald", 0, CAMEO_BLEND);
        r->visible = 1;
        r->action = 7, r->phase = 0, r->phase_t = 0.0f;
    }
    switch (r->action) {
    case 0:  /* hidden in BossIdlingDemo */
        if (c->d3_phase == D3P_SCENE && c->d3_t >= SUP_BS07_START) r->visible = 1;
        if (c->d3_phase >= D3P_BATTLE) r->visible = 1;
        if (r->visible) {
            cameo_play(r, "Bs07_DownCutHerald", 0, 0.0f), r->action = 1, r->vz = 0.0f;
            cameo_sound(c, r, "bs07_fall");
        }
        break;
    case 1:  /* StateFallSlashDemo */
        if (r->clip_t >= len && !strcmp(r->clip, "Bs07_DownCutHerald")) cameo_play(r, "Bs07_DownCutLoop", 1, 0.0f);
        if (strcmp(r->clip, "Bs07_DownCutHerald")) {
            r->vz -= g * dt;
            r->pos[2] += r->vz * dt;
            if (r->pos[2] <= SUP_FLOOR) {
                r->pos[2] = SUP_FLOOR;
                cameo_play(r, "Bs07_AirRollCutLanding", 0, 0.0f);
                cameo_sound(c, r, "bs07_slash_land");
                r->action = 2, r->phase = 0;
            }
        }
        break;
    case 2:  /* StateFallSlashEndDemo: AerialTurnCutLanding, stiff, AerialTurnCutReturn */
        if (r->phase == 0 && r->clip_t >= len) r->phase = 1, r->wait = SUP_BS07_STIFF;
        else if (r->phase == 1 && (r->wait -= dt) <= 0.0f) cameo_play(r, "Bs07_AirRollCutReturn", 0, 0.0f), r->phase = 2;
        else if (r->phase == 2 && r->clip_t >= len) r->action = 3, r->shots = 0, r->phase = 0;
        break;
    case 3:  /* DemoActionTbl */
    case 5: {  /* AttackSystemLoop */
        const int system = r->action == 5, n = system ? 15 : 7;
        if (cameo_sup07_entry(c, r, system ? &sup07_system[r->shots] : &sup07_demo[r->shots], system, len, g, dt)) {
            r->phase = 0, r->phase_t = 0.0f;
            if (++r->shots >= n) {
                if (!system) c->bs07_system_y = r->pos[1];
                r->shots = 0, r->action = 5;
            }
        }
        break;
    }
    case 6:  /* StateSkipStayStage14_3: Sleep(1), then DemoActionId 8 (AttackSystemLoop) */
        if (r->phase_t >= 1.0f) {
            c->bs07_system_y = r->pos[1];
            r->action = 5, r->shots = 0, r->phase = 0, r->phase_t = 0.0f;
        }
        break;
    case 7:  /* StateSpecialAttackDemo */
        if (r->phase == 0 && r->air) {
            r->pos[1] += r->vy * dt;
            cameo_sup07_fall(r, g, dt, 1);
        }
        if (r->phase == 0 && r->clip_t >= len) {
            if (!strcmp(r->clip, "Bs07_TurnIn")) {
                r->side = -r->side;
                cameo_play(r, "Bs07_TurnOut", 0, 0.0f);
            } else if (!strcmp(r->clip, "Bs07_TurnOut")) {
                cameo_play(r, "Bs07_JampHerald", 0, 0.0f);
            } else if (!r->air) {
                const float dx = sup_special[0] - r->pos[0], dy = sup_special[1] - r->pos[1];
                const float dist = hypotf(dx, dy);
                const float speed = dist > 0.0f ? SUP_BS07_SPECIAL_SPEED / dist : 0.0f;
                r->vx = dx * speed;
                r->vy = dy * speed;
                cameo_sound(c, r, "bs07_jump");
                cameo_burst(c, r, "dash_smoke", NULL);
                cameo_play(r, "Bs07_JampStart", 0, 0.0f);
                r->vz = 4000.0f, r->air = 1, r->phase = 1, r->phase_t = 0.0f;
            }
        } else if (r->phase >= 1) {
            r->pos[0] += r->vx * dt;
            r->pos[1] += r->vy * dt;
            r->vz -= g * dt;
            r->pos[2] += r->vz * dt;
            if (r->phase == 1 && r->phase_t >= SUP_BS07_SPECIAL_SIGN) {
                cameo_play(r, "Bs07_SPAttackLoop", 1, 0.0f);
                c->events |= CAMEO_EV_HELP_SLASH;
                memcpy(c->help_slash, sup_special, sizeof(c->help_slash));
                r->phase = 2;
            }
            if (r->phase == 2 && r->phase_t >= SUP_BS07_SPECIAL_DIVE) {
                cameo_play(r, "Bs07_DownCutLoop", 1, 0.0f);
                r->vz = -SUP_BS07_DIVE_SPEED, r->phase = 3;
            } else if (r->phase == 3 && r->pos[2] <= SUP_BS07_EXIT_Z) {
                r->visible = 0, r->gone = 1;
            }
        }
        break;
    default:
        break;
    }
}

/* MN9Npc08Pawn (Demo_3's wrecked Bs10 at Note_33): PlayAnim(0) (Stay) with ParticleComponentStayEffect (bs18_weaken)
   until InterpData_9's HitDamage forces StateDie: CParticleDamage (bs18_cutting) at 'Center', PlayAnim(17) (Defeat),
   Sleep(2), CParticleExplosion (bs18_death) with its explosion sound, the stay effect off, Sleep(0.5), hidden. */
static inline void cameo_npc08(FactoryCameos *c, CameoRun *r, float dt) {
    if (r->action < 0) r->action = 0;
    r->visible = c->d3_phase >= D3P_WALK && r->action < 3;
    r->phase_t += dt;
    const int hit = (c->d3_phase == D3P_SCENE && c->d3_t >= NPC08_HIT_DAMAGE) || c->d3_phase >= D3P_BATTLE;
    switch (r->action) {
    case 0:
        if (hit) {
            cameo_play(r, "Bs10_Defeat", 0, CAMEO_BLEND);
            cameo_burst(c, r, "bs18_cutting", "Center");
            r->action = 1, r->phase_t = 0.0f;
        }
        break;
    case 1:
        if (r->phase_t >= NPC08_EXPLODE) {
            cameo_burst(c, r, "bs18_death", "Center");
            cameo_sound(c, r, "bs18_explo");
            r->action = 2, r->phase_t = 0.0f;
        }
        break;
    case 2:
        if (r->phase_t >= NPC08_HIDE) r->action = 3, r->visible = 0;
        break;
    default:
        break;
    }
}

/* Demo_3's phase (factory.h FactoryDemo3: D3_IDLE .. D3_DONE), its time and CAMEO_D3_* flags (Bs02 / Bs08's
   bRequiredDisp, the scene skipped), before factory_cameos_update. */
enum { CAMEO_D3_SUPPORTS = 1, CAMEO_D3_SKIPPED = 2, CAMEO_D3_EXITED = 4 };
static inline void factory_cameos_demo3(FactoryCameos *c, int phase, float t, int flags) {
    if (phase == D3P_IDLE && c->d3_phase != D3P_IDLE) {  /* a respawn started Demo_3 over */
        memset(&c->bit08, 0, sizeof(c->bit08));
        c->d3_skipped = 0;
        for (int k = 0; k < cameo_demos[CAMEO_DEMO3].count; k++) {
            const CameoSpec *s = &cameo_demos[CAMEO_DEMO3].actors[k];
            CameoRun *r = &c->run[CAMEO_DEMO3][k];
            memset(r, 0, sizeof(*r));
            memcpy(r->pos, s->pos, sizeof(r->pos));
            r->side = s->kind == CK_SUP02 ? -1 : 1;
            r->yaw = r->base_yaw = s->yaw;
            r->clip = NULL;
            cameo_play(r, cameo_idle_clip(s->kind, 0), 1, 0.0f);
        }
    }
    c->triggered[CAMEO_DEMO3] = phase != D3P_IDLE && phase != D3P_DONE ? 1 : c->triggered[CAMEO_DEMO3];
    if (phase == D3P_IDLE) c->triggered[CAMEO_DEMO3] = 0;
    c->d3_phase = phase;
    c->d3_t = t;
    c->d3_supports = (flags & CAMEO_D3_SUPPORTS) != 0;
    if (phase == D3P_DONE && (flags & CAMEO_D3_EXITED)) {
        for (int k = 0; k < cameo_demos[CAMEO_DEMO3].count; k++) {
            const int kind = cameo_demos[CAMEO_DEMO3].actors[k].kind;
            if (kind == CK_SUP02 || kind == CK_SUP08)
                c->run[CAMEO_DEMO3][k].gone = 1, c->run[CAMEO_DEMO3][k].visible = 0;
        }
        c->bit08.state = CBIT_NONE;
    }
    if ((flags & CAMEO_D3_SKIPPED) && !c->d3_skipped) {  /* Sequence_24's KismetSkip */
        c->d3_skipped = 1;
        for (int k = 0; k < cameo_demos[CAMEO_DEMO3].count; k++) {
            CameoRun *r = &c->run[CAMEO_DEMO3][k];
            const int kind = cameo_demos[CAMEO_DEMO3].actors[k].kind;
            if (kind == CK_NPC08 && r->action < 3) r->action = 3, r->visible = 0;  /* Destroy Bs18Pawn */
            if (kind == CK_SUP07 && r->action < 5) {  /* Teleport to Note_5, StateSkipStayStage14_3 */
                memcpy(r->pos, sup_bs07_system, sizeof(r->pos));
                r->side = 1, r->air = 0, r->visible = 1;
                r->action = 6, r->phase = 0, r->phase_t = 0.0f;
                cameo_play(r, "Bs07_Stay", 1, 0.0f);
            }
        }
    }
}

/* ended_message: the MSnnnn whose window closed this frame (StageDialogueRun.ended_id), else -1. */
static inline void factory_cameos_update(FactoryCameos *c, const Player *p, int ended_message, float dt) {
    c->events = 0;
    c->bit_clock += dt;
    c->sound_count = c->burst_count = 0;
    for (int d = 0; d < CAMEO_DEMOS; d++) {
        const CameoDemo *demo = &cameo_demos[d];
        if (!c->triggered[d] && p->dead_time <= 0.0f && fabsf(p->y - demo->trigger[0]) < demo->trigger[2] + 34.0f &&
            fabsf(p->z + 64.0f - demo->trigger[1]) < demo->trigger[3] + 64.0f)
            c->triggered[d] = 1;
        for (int i = 0; i < demo->count; i++) {
            const CameoSpec *s = &demo->actors[i];
            CameoRun *r = &c->run[d][i];
            if (r->gone) continue;
            r->clip_t += dt;
            r->from_t += dt;
            if (r->blend < 1.0f) r->blend = r->blend_time > 0.0f ? fminf(1.0f, r->blend + dt / r->blend_time) : 1.0f;
            if (!r->loop) {
                const float len = cameo_clip_length(c, s->model, r->clip);
                if (r->clip_t > len) r->clip_t = len;
            }
            if (!c->triggered[d]) continue;
            if (!r->started) {
                if (s->wait_message >= 0 && ended_message != s->wait_message) continue;
                r->started = 1;
                r->visible = 1;
                if (s->kind == CK_BS05 || s->kind == CK_BS01) r->side = p->y < r->pos[1] ? -1 : 1;
            }
            r->clock += dt;
            if (s->chain_n && !r->chain_done) cameo_interp(s, r, dt);
            switch (s->kind) {
            case CK_WHITE: cameo_white(c, s, r, dt); break;
            case CK_BS06: cameo_bs06(c, s, r, p, dt); break;
            case CK_BS03: cameo_bs03(c, s, r, dt); break;
            case CK_BS05: cameo_bs05(c, s, r, dt); break;
            case CK_BS01: cameo_bs01(c, s, r, dt); break;
            case CK_SUP02: r->visible = c->d3_phase >= D3P_BATTLE || c->d3_supports; cameo_sup02(c, r, dt); break;
            case CK_SUP08: r->visible = c->d3_phase >= D3P_BATTLE || c->d3_supports; cameo_sup08(c, r, dt); break;
            case CK_SUP04: cameo_sup04(c, r, dt); break;
            case CK_SUP07: if (r->action <= 0) r->visible = 0; cameo_sup07(c, r, dt); break;
            case CK_NPC08: cameo_npc08(c, r, dt); break;
            default: break;
            }
        }
        for (int i = 0; i < demo->count; i++) {
            const int owner = demo->actors[i].gone_with;
            if (owner >= 0 && c->run[d][owner].chain_done) c->run[d][i].gone = 1, c->run[d][i].visible = 0;
        }
    }
}

/* Mesh origin from the Location: MOP_Bottom minus CollisionHeight plus the mesh component's Translation. */
static inline float cameo_mesh_z(int kind) {
    switch (kind) {
    case CK_BS06: return 70.0f;    /* MN9Bs06PawnDemo Translation (0, 20, 70) */
    case CK_BS03: return -110.0f;  /* MOP_Bottom (-70) + Translation z -40 */
    case CK_BS05: return -100.0f;  /* the boss module's floor: CollisionHeight 100 */
    case CK_BS01: return -80.0f;   /* MOP_Bottom, CollisionHeight 80 */
    case CK_WHITE: return -82.0f;  /* MOP_Bottom (-80) + Translation z -2 */
    case CK_NPC08: return -120.0f; /* MOP_Bottom, CollisionHeight 120 */
    default: return 0.0f;
    }
}

/* Actor k of demo d nearest the camera: its model, clips (from -> to by blend) and model matrix. */
static inline int factory_cameo_pose(const FactoryCameos *c, int d, int k, int *model, const char **from_clip,
                                     float *from_t, int *from_loop, const char **clip, float *time, int *loop,
                                     float *blend, float out[12]) {
    if (d < 0 || d >= CAMEO_DEMOS || k >= cameo_demos[d].count) return 0;
    const CameoSpec *s = &cameo_demos[d].actors[k];
    const CameoRun *r = &c->run[d][k];
    if (!r->visible || r->gone || !r->clip) return 0;
    *model = s->model;
    *clip = r->clip, *time = r->clip_t, *loop = r->loop;
    *from_clip = r->from_clip ? r->from_clip : r->clip, *from_t = r->from_t, *from_loop = r->from_loop;
    *blend = r->from_clip ? r->blend : 1.0f;
    if (s->kind == CK_MAT03) {  /* SlotA Bs03_Stay -> SlotB by its weight track */
        int i = 0;
        while (i + 1 < 5 && r->clock >= mat03_slot_b[i + 1].t) i++;
        *from_clip = "Bs03_Stay", *from_t = r->clock, *from_loop = 1;
        *clip = mat03_slot_b[i].clip, *time = r->clock - mat03_slot_b[i].t, *loop = 1;
        *blend = cameo_weight(mat03_weight_b, 15, r->clock);
    }
    const float z = r->pos[2] + cameo_mesh_z(s->kind);
    if (s->kind == CK_WHITE) {  /* the professor model faces +Y; the other side is its reflection */
        const float f = cosf(r->yaw) < 0.0f ? -1.0f : 1.0f;
        const float m[12] = {1, 0, 0, 0, f, 0, 0, 0, 1, r->pos[0], r->pos[1], z};
        memcpy(out, m, sizeof(m));
        return 1;
    }
    if (CAMEO_BOSS_FACING(s->kind)) {  /* boss facing: turned round, mirrored */
        const float f = (float)r->side;
        const float m[12] = {f, 0, 0, 0, f, 0, 0, 0, 1, r->pos[0], r->pos[1], z};
        memcpy(out, m, sizeof(m));
        return 1;
    }
    const float yaw = r->yaw - 1.5707963f, cy = cosf(yaw), sy = sinf(yaw);
    const float m[12] = {cy, sy, 0, -sy, cy, 0, 0, 0, 1, r->pos[0], r->pos[1], z};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* The skeleton for factory_cameo_pose: Bs06's propeller / jet overlays, Bs05's arms (w0..w3 like bs05_skin_pose),
   the bosses' AnimNodeMirror when facing left. */
static inline void factory_cameo_skin(const FactoryCameos *c, int d, int k, const Character *ch, float (*skin)[12]) {
    int model, from_loop, loop;
    const char *from_clip, *clip;
    float from_t, time, blend, m[12];
    if (!ch || !factory_cameo_pose(c, d, k, &model, &from_clip, &from_t, &from_loop, &clip, &time, &loop, &blend, m)) return;
    const CameoSpec *s = &cameo_demos[d].actors[k];
    const CameoRun *r = &c->run[d][k];
    const AnimLayer from = {character_clip(ch, from_clip), from_t, from_loop};
    const AnimLayer to = {character_clip(ch, clip), time, loop};
    if (s->kind == CK_BS06) {
        const AnimLayer overlays[2] = {{character_clip(ch, "Bs06_propeller"), r->clock, 1},
                                       {character_clip(ch, "Bs06_JetRotation"), r->clock, 1}};
        const float weights[2] = {1, 1};
        const uint8_t masks[2] = {1, 2};
        character_pose_layers(ch, from.clip >= 0 ? &from : NULL, &to, from.clip >= 0 ? blend : 1.0f, overlays, weights,
                              masks, 2, skin);
    } else if (s->kind == CK_BS05) {
        AnimLayer arms[4];
        const float weights[4] = {1, 1, 1, 1};
        const uint8_t masks[4] = {8, 16, 32, 64};
        const char *suffix = strchr(clip, '_');
        suffix = suffix ? suffix + 1 : "Stay";
        for (int arm = 0; arm < 4; arm++) {
            char name[40];
            snprintf(name, sizeof(name), "w%d_%s_%s", arm, arm == 1 ? "G" : "P1", suffix);
            int index = character_clip(ch, name);
            if (index < 0) {
                snprintf(name, sizeof(name), "w%d_%s", arm, arm == 1 ? "G_Stay" : "P1_Basic");
                index = character_clip(ch, name);
            }
            arms[arm] = (AnimLayer){index, time, loop};
        }
        character_pose_layers(ch, NULL, &to, 1.0f, arms, weights, masks, 4, skin);
    } else {
        character_pose(ch, from.clip >= 0 ? &from : NULL, &to, from.clip >= 0 ? blend : 1.0f, NULL, 0.0f, 0, skin);
    }
    if (CAMEO_BOSS_FACING(s->kind) && r->side < 0) character_mirror(ch, skin);
    /* Bs04's SCSB_Drill: the drill bone's subtree out along the attack's line (A 15 degrees down, B level). */
    for (int lr = 0; s->kind == CK_SUP04 && lr < 2; lr++) {
        if (r->drill[lr] <= 0.0f) continue;
        const float angle = (lr == (r->side > 0 ? 0 : 1) ? SUP_DRILL_ANGLE : 0.0f) * 0.017453293f;
        const float off[3] = {0.0f, cosf(angle) * r->drill[lr], -sinf(angle) * r->drill[lr]};
        int root = -1;
        for (uint32_t i = 0; i < ch->socket_count; i++)
            if (!strcmp(ch->sockets[i].name, lr ? "R_Drill" : "L_Drill")) root = (int)ch->sockets[i].bone;
        for (uint32_t bone = 0; root >= 0 && bone < ch->bone_count; bone++) {
            int b = (int)bone, guard = 0;
            while (b >= 0 && b != root && guard++ < 128) b = ch->parents[b] == b ? -1 : ch->parents[b];
            if (b != root) continue;
            for (int axis = 0; axis < 3; axis++) skin[bone][9 + axis] += off[axis];
        }
    }
}

/* Section mask: Bs02's support arms (ArmMeshLIn / ArmMeshROut, form 2), Bs04's drills (form 2) or hands (form 1). */
static inline uint32_t factory_cameo_body(const FactoryCameos *c, int d, int k) {
    const int kind = cameo_demos[d].actors[k].kind;
    if (kind == CK_SUP02) return CHAR_BODY_NORMAL | CHAR_FORM(2);
    if (kind == CK_SUP04) return CHAR_BODY_NORMAL | CHAR_FORM(c->run[d][k].fly ? 2 : 1);
    return CHAR_BODY_NORMAL;
}

/* Cryosphere's ice block k (Gm17_IceBlockFactorySupport, centred mesh): stacked 96 apart at Note_46, each turned
   90 * k degrees; 0 before CreateIceBlocks. */
static inline int factory_cameo_ice(const FactoryCameos *c, int k, float out[12]) {
    const CameoRun *r = &c->run[CAMEO_DEMO3][0];
    if (k >= SUP_ICE_BLOCKS || !c->triggered[CAMEO_DEMO3] || !r->appealed) return 0;
    const float yaw = 1.5707963f * (float)k, cy = cosf(yaw), sy = sinf(yaw);
    const float m[12] = {cy, sy, 0, -sy, cy, 0, 0, 0, 1, sup_note46[0], sup_note46[1], SUP_ICE_BASE + SUP_ICE_HEIGHT * k};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* One skin per model: the visible actor of model m nearest the camera (y), within 4000. */
static inline int factory_cameo_nearest(const FactoryCameos *c, int m, float camera_y, int *demo, int *actor) {
    float best = 4000.0f;
    *demo = *actor = -1;
    for (int d = 0; d < CAMEO_DEMOS; d++)
        for (int k = 0; k < cameo_demos[d].count; k++) {
            const CameoRun *r = &c->run[d][k];
            if (cameo_demos[d].actors[k].model != m || !r->visible || r->gone || fabsf(r->pos[1] - camera_y) >= best)
                continue;
            best = fabsf(r->pos[1] - camera_y), *demo = d, *actor = k;
        }
    return *demo >= 0;
}

/* The bit models, one skin each placed per bit: Dynatron's MN9Bs03BitPawnEx (Bs03bit_Rotation, turned as Bs03) and
   Countershade's MN9Bs08FactoryBit (Bs08bit_Stay, lens to the camera as src/boss_bs08.h's bit). */
static inline int factory_cameo_bit_clip(const FactoryCameos *c, int m, const char **clip, float *time) {
    if (m != CAMEO_BS03BIT && m != CAMEO_BS08BIT) return 0;
    *clip = m == CAMEO_BS03BIT ? "Bs03bit_Rotation" : "Bs08bit_Stay";
    *time = c->bit_clock;
    return 1;
}

static inline int factory_cameo_bit(const FactoryCameos *c, int m, int i, float out[12]) {
    const int owner_kind = m == CAMEO_BS03BIT ? CK_BS03 : m == CAMEO_BS08BIT ? CK_SUP08 : -1;
    const CameoBit *b = m == CAMEO_BS03BIT && i < CAMEO_BITS ? &c->bit03[i] : m == CAMEO_BS08BIT && i == 0 ? &c->bit08 : NULL;
    if (!b || b->state == CBIT_NONE) return 0;
    for (int d = 0; d < CAMEO_DEMOS; d++)
        for (int k = 0; k < cameo_demos[d].count; k++) {
            const CameoRun *r = &c->run[d][k];
            if (cameo_demos[d].actors[k].kind != owner_kind || !c->triggered[d] || !r->visible || r->gone) continue;
            const float yaw = r->yaw - 1.5707963f, cy = cosf(yaw), sy = sinf(yaw);
            const float turned[12] = {cy, sy, 0, -sy, cy, 0, 0, 0, 1, b->pos[0], b->pos[1], b->pos[2]};
            const float lens[12] = {0, 1, 0, -1, 0, 0, 0, 0, 1, b->pos[0], b->pos[1], b->pos[2]};
            memcpy(out, m == CAMEO_BS03BIT ? turned : lens, sizeof(turned));
            return 1;
        }
    return 0;
}

/* ---------------------------------------------------------------------------------------------------------------
   Effects, shells and sounds. */

/* One posed actor at a time (factory_cameos_fx invalidates it each frame). */
typedef struct { int d, k, valid; float model[12], skin[128][12]; } CameoPoseCache;
static CameoPoseCache cameo_pose_cache;

/* Actor (d, k)'s socket in world space, its effect axes when asked; else its
   Location 100 up. */
static inline int cameo_socket(const FactoryCameos *c, int d, int k, const char *name, float out[3], float rows[9]) {
    const CameoRun *r = &c->run[d][k];
    const CameoSpec *s = &cameo_demos[d].actors[k];
    const Character *ch = s->model < CAMEO_MODELS ? c->models[s->model] : NULL;
    out[0] = r->pos[0], out[1] = r->pos[1], out[2] = r->pos[2] + 100.0f;
    if (!name || !ch || ch->bone_count > 128) return 0;
    CameoPoseCache *q = &cameo_pose_cache;
    if (!q->valid || q->d != d || q->k != k) {
        int model, from_loop, loop;
        const char *from_clip, *clip;
        float from_t, time, blend;
        q->valid = 0;
        if (!factory_cameo_pose(c, d, k, &model, &from_clip, &from_t, &from_loop, &clip, &time, &loop, &blend, q->model))
            return 0;
        factory_cameo_skin(c, d, k, ch, q->skin);
        q->d = d, q->k = k, q->valid = 1;
    }
    if (rows) {
        if (!character_socket_frame(ch, name, q->skin, q->model, out, rows)) return 0;
        if (s->kind == CK_BS06) {
            for (int j = 0; j < 3; j++) {
                const float x = rows[j];
                rows[j] = -rows[6 + j], rows[6 + j] = x;
            }
        } else if (s->kind == CK_SUP02 && !strcmp(name, "Fire_REX")) {
            /* The breath shell inherits Fire_REX's relative yaw and roll (both 180). */
            for (int j = 0; j < 3; j++) rows[j] = -rows[j], rows[6 + j] = -rows[6 + j];
        }
        return 1;
    }
    return character_socket(ch, name, (const float (*)[12])q->skin, q->model, out);
}

/* The components an actor has running: system, socket ("@floor": under it on the floor, NULL: its Location). */
static inline int cameo_attachments(const FactoryCameos *c, int d, int k, const char *system[CAMEO_ATTACH],
                                    const char *socket[CAMEO_ATTACH], int on[CAMEO_ATTACH]) {
    const CameoSpec *s = &cameo_demos[d].actors[k];
    const CameoRun *r = &c->run[d][k];
    const CameoAction *a = s->actions && r->action >= 0 && r->action < s->action_n ? &s->actions[r->action] : NULL;
    int n = 0;
#define CAMEO_ATTACH_ADD(sys, sock, cond) (system[n] = (sys), socket[n] = (sock), on[n++] = (cond) != 0)
    switch (s->kind) {
    case CK_BS06: {  /* JetEffect / ContrailEffect on L_ / R_Jet, WindEffect on L_ / R_Wing while DemoPose Fly */
        static const char *const sockets[6] = {"L_Jet", "R_Jet", "L_Jet", "R_Jet", "L_Wing", "R_Wing"};
        static const char *const systems[3] = {"bs06_jet", "bs06_contrail", "bs06_remiges"};
        for (int i = 0; i < 6; i++) CAMEO_ATTACH_ADD(systems[i / 2], sockets[i], r->fly);
        break;
    }
    case CK_BS01:
        CAMEO_ATTACH_ADD("bs01_bodyfire_head", "F_Head", 1);
        CAMEO_ATTACH_ADD("bs01_bodyfire_chest", "F_Spine2", 1);
        CAMEO_ATTACH_ADD("bs01_bodyfire_hand", "F_LHand", 1);
        CAMEO_ATTACH_ADD("bs01_bodyfire_hand", "F_RHand", 1);
        CAMEO_ATTACH_ADD("bs01_firedash", "Center", a && a->state == CA01_MOVE && r->phase == 2 && r->phase_t >= 1.0f);
        CAMEO_ATTACH_ADD("bs01_explosion_charge", "Center", a && a->state == CA01_EXPLOSION && r->phase == 1);
        CAMEO_ATTACH_ADD("bs01_bodyfire_hellfire", "F_Spine2", r->appealed);
        break;
    case CK_BS03: {  /* ChargeEffect from DischargeSign; HornThunderOrigin while discharging (the beams: factory_cameos_fx) */
        const int discharge = a && a->state == CA03_DISCHARGE;
        CAMEO_ATTACH_ADD("bs03_charging", "Fire", discharge && r->phase >= 1 && r->phase < 5);
        CAMEO_ATTACH_ADD("bs03_rays_origin", "Fire", discharge && (r->phase == 3 || r->phase == 4));
        break;
    }
    case CK_SUP02:  /* WaterHoverEffect (omen, advanced after 1 s, on to 0.5 s into Freezing), spray, freeze breath */
        CAMEO_ATTACH_ADD("bs02_jet_omen", "Fire_LIN", r->action == 6 && r->phase_t < 1.0f);
        CAMEO_ATTACH_ADD("bs02_waterjet", "Fire_LIN", (r->action == 6 && r->phase_t >= 1.0f) ||
                                                          (r->action == 7 && r->phase_t < SUP_FREEZE_POSE));
        CAMEO_ATTACH_ADD("bs02_spray", "@floor", r->action == 6 || (r->action == 7 && r->phase_t < SUP_FREEZE_POSE));
        CAMEO_ATTACH_ADD("bs02_breath", "Fire_REX", r->action == 7 && r->phase_t >= SUP_ICE_CREATE &&
                                                        r->phase_t < SUP_FREEZE_FALL);
        break;
    case CK_SUP07:  /* FallCutEffect while falling, GroundTurnCutEffect / AerialTurnCutEffect while slashing */
        CAMEO_ATTACH_ADD("bs07_fall", NULL, r->action == 1 && r->clip && !strcmp(r->clip, "Bs07_DownCutLoop"));
        CAMEO_ATTACH_ADD("bs07_whirl", NULL, r->clip && !strcmp(r->clip, "Bs07_RollCutLoop"));
        CAMEO_ATTACH_ADD("bs07_whirl_air", NULL, r->clip && !strcmp(r->clip, "Bs07_AirRollCutLoop"));
        break;
    case CK_NPC08:  /* ParticleComponentStayEffect until the explosion */
        CAMEO_ATTACH_ADD("bs18_weaken", "Center", r->action < 2);
        break;
    default:
        break;
    }
#undef CAMEO_ATTACH_ADD
    return n;
}

/* Countershade selects the unweakened enemy farthest from Beck. */
static inline int cameo_target(const Enemies *enemies, const float from[3], float player_y) {
    int best = -1;
    float best_d = 0.0f;
    for (int i = 0; enemies && i < enemies->count; i++) {
        const Enemy *e = &enemies->e[i];
        if (!e->alive || !enemy_counts(e) || e->hold || enemy_weakened(e)) continue;
        if (fabsf(e->y - from[1]) > 5000.0f) continue;
        const float d = fabsf(e->y - player_y);
        if (best < 0 || d > best_d) best = i, best_d = d;
    }
    return best;
}

/* VisibleActors uses a radius around Cryo, then SearchTarget ranks by Y distance from Beck. */
static inline int cameo_frozen_target(const FactoryCameos *c, const Enemies *enemies, const CameoRun *r,
                                      const Player *p) {
    int best = -1;
    float best_d = 10000.0f;
    for (int i = 0; enemies && i < enemies->count; i++) {
        const Enemy *e = &enemies->e[i];
        if (!e->alive || !enemy_counts(e) || e->hold) continue;
        float at[3];
        enemy_center(enemies, e, at);
        const float dx = at[0] - r->pos[0], dy = at[1] - r->pos[1], dz = at[2] - r->pos[2];
        const float d = fabsf(at[1] - p->y);
        if (d >= best_d || dx * dx + dy * dy + dz * dz > SUP_SEARCH * SUP_SEARCH) continue;
        if (c->level && p->grid.start && collide_line(&p->grid, c->level, r->pos[1], r->pos[2], at[1], at[2])) continue;
        best = i, best_d = d;
    }
    return best;
}

/* First contact along one simulation step; 2 means no contact. */
static inline float cameo_frozen_contact(const float from[3], const float to[3], const float at[3], float radius) {
    float a = 0.0f, b = 0.0f, d = -radius * radius;
    for (int j = 0; j < 3; j++) {
        const float step = to[j] - from[j], offset = from[j] - at[j];
        a += step * step, b += step * offset, d += offset * offset;
    }
    if (d <= 0.0f) return 0.0f;
    const float discriminant = b * b - a * d;
    if (a <= 0.0f || b >= 0.0f || discriminant < 0.0f) return 2.0f;
    const float contact = d / (-b + sqrtf(discriminant));
    return contact <= 1.0f ? contact : 2.0f;
}

static inline float cameo_frozen_pyro(const Player *p, const float from[3], const float to[3], float plane_x) {
    float first = 2.0f, box[4];
    if (p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_PYRO && player_attack_box(p, box)) {
        const float at[3] = {plane_x, (box[0] + box[2]) * 0.5f, (box[1] + box[3]) * 0.5f};
        first = cameo_frozen_contact(from, to, at, (box[2] - box[0]) * 0.5f + SUP_FROZEN_HALF);
    }
    if (p->character == PLAYER_RAY)
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
            const Shot *shot = &p->shots[i];
            if (shot->active && shot->kind == SHOT_BLAST && shot->ray == PLAYER_WEAPON_PYRO)
                first = fminf(first, cameo_frozen_contact(from, to, shot->pos, shot->extent[0] + SUP_FROZEN_HALF));
        }
    return first;
}

static inline void cameo_frozen_step(FactoryCameos *c, CameoShot *s, EffectWorld *w, Enemies *enemies,
                                      const Player *p, float dt) {
    s->t += dt;
    const float falling_dt = fminf(dt, fmaxf(0.0f, s->t - SUP_FROZEN_DROP_DELAY));
    const float previous_vz = s->vel[2];
    s->vel[2] = fmaxf(s->vel[2] - SUP_FROZEN_GRAVITY * falling_dt, -2000.0f);
    float next[3] = {s->pos[0] + s->vel[0] * dt, s->pos[1] + s->vel[1] * dt,
                     s->pos[2] + previous_vz * (dt - falling_dt) + s->vel[2] * falling_dt};
    const int world = c->level && p->grid.start;
    const float plane_x = c->level ? c->level->plane_x : enemies ? enemies->plane_x : 0.0f;
    if (world && fabsf(next[0] - plane_x) <= SUP_FROZEN_HALF) {
        const float wall = collide_side(&p->grid, c->level, next[2], s->pos[1], next[1]);
        if (wall != next[1]) next[1] = wall, s->vel[1] = 0.0f;  /* Support does not bounce or burst on walls. */
    }
    float first = 2.0f;
    int enemy = -1, landed = 0;
    const float top = s->pos[2] - SUP_FROZEN_HALF, bottom = next[2] - SUP_FROZEN_HALF;
    if (bottom < top) {
        const float floor = world ? collide_down(&p->grid, c->level, next[1], top, bottom) : SUP_FLOOR;
        if (floor >= bottom && floor <= top) first = (top - floor) / (top - bottom), landed = 1;
    }
    const float pyro = cameo_frozen_pyro(p, s->pos, next, plane_x);
    if (pyro < first) first = pyro, landed = 0;
    for (int i = 0; enemies && i < enemies->count; i++) {
        const Enemy *e = &enemies->e[i];
        if (!e->alive || !enemy_counts(e) || e->hold) continue;
        float at[3];
        enemy_center(enemies, e, at);
        const float t = cameo_frozen_contact(s->pos, next, at, SUP_HIT_RADIUS);
        if (t < first) first = t, enemy = i, landed = 0;
    }
    for (int j = 0; j < 3; j++) s->pos[j] += (next[j] - s->pos[j]) * fminf(first, 1.0f);
    if (s->fx) fx_move(w, s->fx - 1, s->pos);
    if (first > 1.0f && s->pos[2] >= (world ? c->level->bottom_z : 0.0f)) return;
    if (enemy >= 0)
        enemy_damage(enemies, enemy, SUP_FROZEN_DAMAGE, s->vel[1] < 0.0f ? -1 : 1, 1);
    if (landed) cameo_sound_at(c, s->pos[1], "bs02_freeze");
    if (s->fx) fx_deactivate(w, s->fx - 1);  /* Remove the iceball, but let existing mist expire. */
    if (first <= 1.0f) {
        const int impact = effects_find(w->lib, "spw02_hit");
        if (impact >= 0) {
            const int fx = fx_spawn_impact(w, impact, s->pos);
            const float pitch = landed ? 1.57079633f : atan2f(-s->vel[2], hypotf(s->vel[0], s->vel[1]));
            fx_set_rotation(w, fx, pitch, landed ? 0.0f : atan2f(-s->vel[1], -s->vel[0]));
        }
    }
    s->kind = 0;
}

/* Spawns the bursts, keeps the components on their sockets and flies the shells (an ally's damages the enemy it
   reaches), until their life ends. */
static inline void factory_cameos_fx(FactoryCameos *c, EffectWorld *w, Enemies *enemies, float camera_y,
                                     const Player *p, float dt) {
    cameo_pose_cache.valid = 0;
    if (!w || !w->lib) {
        c->burst_count = 0;
        return;
    }
    for (int i = 0; i < c->burst_count; i++) {
        const CameoBurst *b = &c->bursts[i];
        float at[3];
        memcpy(at, b->pos, sizeof(at));
        if (b->socket) cameo_socket(c, b->d, b->k, b->socket, at, NULL);
        const int system = effects_find(w->lib, b->system);
        if (system >= 0) fx_spawn(w, system, at);
    }
    c->burst_count = 0;
    for (int d = 0; d < CAMEO_DEMOS; d++)
        for (int k = 0; k < cameo_demos[d].count; k++) {
            const CameoRun *r = &c->run[d][k];
            const char *system[CAMEO_ATTACH], *socket[CAMEO_ATTACH];
            int on[CAMEO_ATTACH];
            const int kind = cameo_demos[d].actors[k].kind;
            const int shown = c->triggered[d] && r->visible && !r->gone &&
                              (kind == CK_BS03 || fabsf(r->pos[1] - camera_y) < 3000.0f);
            const int n = cameo_attachments(c, d, k, system, socket, on);
            for (int i = 0; i < n; i++) {
                int *handle = &c->attach_fx[d][k][i];
                if (!shown || !on[i]) {
                    if (*handle && fx_alive(w, *handle - 1)) fx_deactivate(w, *handle - 1);
                    *handle = 0;
                    continue;
                }
                float at[3], rows[9];
                const int framed = kind == CK_BS06 || kind == CK_SUP02;
                const int placed = socket[i] && socket[i][0] != '@' &&
                                   cameo_socket(c, d, k, socket[i], at, framed ? rows : NULL);
                if (!placed) memcpy(at, r->pos, sizeof(at));
                if (socket[i] && socket[i][0] == '@') {
                    const float floor = p && c->level ? collide_down(&p->grid, c->level, at[1], at[2], at[2] - 2000.0f)
                                                       : COLLIDE_NO_GROUND;
                    at[2] = COLLIDE_HIT_GROUND(floor) ? floor : SUP_FLOOR;
                }
                if (!*handle || !fx_alive(w, *handle - 1)) {
                    const int id = effects_find(w->lib, system[i]);
                    *handle = id >= 0 ? fx_spawn(w, id, at) + 1 : 0;
                }
                if (!*handle) continue;
                fx_move(w, *handle - 1, at);
                if (framed && placed) fx_set_basis(w, *handle - 1, rows);
            }
        }
    for (int d = 0; d < CAMEO_DEMOS; d++)
        for (int k = 0; k < cameo_demos[d].count; k++) {
            if (cameo_demos[d].actors[k].kind != CK_BS03) continue;
            const CameoSpec *s = &cameo_demos[d].actors[k];
            const CameoRun *r = &c->run[d][k];
            const int beams = c->triggered[d] && r->visible && !r->gone && r->action >= 0 && r->action < s->action_n &&
                              s->actions[r->action].state == CA03_DISCHARGE && (r->phase == 3 || r->phase == 4);
            static const char *const horns[] = {"L_horn", "R_horn"};
            float head[3];
            if (beams && !cameo_socket(c, d, k, "Fire", head, NULL)) memcpy(head, r->pos, sizeof(head));
            for (int i = 0; i < CAMEO_BITS + 2; i++) {
                int *handle = &c->beam_fx[i];
                const int horn = i >= CAMEO_BITS;
                float origin[3], rows[9];
                if (!beams || (horn ? !cameo_socket(c, d, k, horns[i - CAMEO_BITS], origin, rows)
                                    : c->bit03[i].state == CBIT_NONE)) {
                    if (*handle && fx_alive(w, *handle - 1)) fx_kill(w, *handle - 1);
                    *handle = 0;
                    continue;
                }
                if (!horn) memcpy(origin, head, sizeof(origin));
                if (!*handle || !fx_alive(w, *handle - 1)) {
                    const int id = effects_find(w->lib, "bs03_rays");
                    *handle = id >= 0 ? fx_spawn_cinematic(w, id, origin) + 1 : 0;
                }
                if (!*handle) continue;
                if (horn) {
                    /* CalcHornThunderScale stretches local Z; socket supplies the orientation. */
                    const float scale = hypotf(head[0] - origin[0], hypotf(head[1] - origin[1], head[2] - origin[2])) / 800.0f;
                    for (int axis = 6; axis < 9; axis++) rows[axis] *= scale;
                    fx_move(w, *handle - 1, origin);
                    fx_set_basis(w, *handle - 1, rows);
                } else fx_set_beam_z(w, *handle - 1, head, c->bit03[i].pos, 800.0f);
            }
        }
    for (int i = 0; i < CAMEO_SHOTS; i++) {
        CameoShot *s = &c->shots[i];
        if (!s->kind) continue;
        const CameoRun *r = &c->run[s->d][s->k];
        if (s->socket) {  /* the shell leaves its socket */
            float at[3];
            cameo_socket(c, s->d, s->k, s->socket, at, NULL);
            if (!strncmp(s->socket, "LFoot_", 6)) {  /* MissileFire: whichever foot is in front */
                char name[16];
                float other[3];
                snprintf(name, sizeof(name), "R%s", s->socket + 1);
                if (cameo_socket(c, s->d, s->k, name, other, NULL) && other[1] * r->side > at[1] * r->side)
                    memcpy(at, other, sizeof(at));
            }
            memcpy(s->pos, at, sizeof(at));
            s->socket = NULL;
            const char *name = NULL;
            float speed = 0.0f, dir[3] = {0.0f, (float)r->side, 0.0f};
            if (s->kind == CSHOT_GATLING) name = "enemy_bullet", speed = 1200.0f, s->life = 2.0f;
            else if (s->kind == CSHOT_MISSILE) name = "bs05_missile", speed = 1000.0f, s->life = 4.0f;
            else if (s->kind == CSHOT_FROZEN) {
                s->target = cameo_frozen_target(c, enemies, r, p);
                if (s->target < 0) { s->kind = 0; continue; }
                const Enemy *e = &enemies->e[s->target];
                const float dy = e->y - at[1], dx = enemies->plane_x + e->x - at[0], len = sqrtf(dx * dx + dy * dy);
                dir[0] = len > 0.0f ? dx / len : 0.0f, dir[1] = len > 0.0f ? dy / len : 0.0f;
                name = "bs02_factory_shell", speed = fminf(SUP_FROZEN_SPEED, fminf(len, len * len / 350.0f));
                cameo_sound_at(c, at[1], "bs02_shot");
            } else {  /* Bs08: at the depth bit */
                cameo_bs08_bit_origin(r, s->via);
                for (int j = 0; j < 3; j++) s->via[j] += sup_bs08_bit[j];
                const float v[3] = {s->via[0] - at[0], s->via[1] - at[1], s->via[2] - at[2]};
                const float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                for (int j = 0; j < 3; j++) dir[j] = len > 1.0f ? v[j] / len : 0.0f;
                name = "bs08_shell", speed = SUP_BULLET_SPEED, s->life = 5.0f;
            }
            for (int j = 0; j < 3; j++) s->vel[j] = dir[j] * speed;
            const int id = effects_find(w->lib, name);
            s->fx = id >= 0 ? fx_spawn_projectile(w, id, s->pos) + 1 : 0;
            if (s->kind == CSHOT_FROZEN && s->fx) fx_set_yaw(w, s->fx - 1, atan2f(s->vel[1], s->vel[0]));
        }
        if (s->kind == CSHOT_FROZEN) {
            cameo_frozen_step(c, s, w, enemies, p, dt);
            continue;
        }
        s->t += dt;
        int end = s->t >= s->life;
        for (int j = 0; j < 3; j++) s->pos[j] += s->vel[j] * dt;
        if (s->kind == CSHOT_BS08 && s->phase == 0) {
            const float v[3] = {s->via[0] - s->pos[0], s->via[1] - s->pos[1], s->via[2] - s->pos[2]};
            if (v[0] * s->vel[0] + v[1] * s->vel[1] + v[2] * s->vel[2] <= 0.0f) {  /* ricochet off the bit */
                memcpy(s->pos, s->via, sizeof(s->pos));
                const int spark = effects_find(w->lib, "bs08_spark");
                if (spark >= 0) fx_spawn(w, spark, s->pos);
                if (c->sound_count < CAMEO_SOUNDS) c->sound_y[c->sound_count] = s->pos[1], c->sounds[c->sound_count++] = "bs08_bit_reflect";
                s->phase = 1;
                s->target = cameo_target(enemies, r->pos, p->y);
                float to[3] = {s->pos[0], s->pos[1] + (float)r->side * 1000.0f, s->pos[2]};
                if (s->target >= 0) enemy_center(enemies, &enemies->e[s->target], to);
                const float u[3] = {to[0] - s->pos[0], to[1] - s->pos[1], to[2] - s->pos[2]};
                const float len = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
                for (int j = 0; j < 3; j++) s->vel[j] = len > 1.0f ? u[j] / len * SUP_BULLET_SPEED : 0.0f;
            }
        }
        int hit = -1;
        const int support_shell = s->kind == CSHOT_BS08;
        if (support_shell && enemies && !end)
            for (int e = 0; e < enemies->count; e++) {
                const Enemy *en = &enemies->e[e];
                if (!en->alive || !enemy_counts(en) || en->hold) continue;
                float center[3];
                enemy_center(enemies, en, center);
                const float dx = center[0] - s->pos[0], dy = center[1] - s->pos[1], dz = center[2] - s->pos[2];
                if (dx * dx + dy * dy + dz * dz > SUP_HIT_RADIUS * SUP_HIT_RADIUS) continue;
                enemy_damage(enemies, e, SUP_BULLET_DAMAGE, s->vel[1] < 0.0f ? -1 : 1, 0);
                hit = effects_find(w->lib, "shot_hit");
                end = 1;
                break;
            }
        if (s->fx) {
            fx_move(w, s->fx - 1, s->pos);
            fx_set_yaw(w, s->fx - 1, atan2f(s->vel[1], s->vel[0]));
        }
        if (end) {
            if (s->fx) {
                if (support_shell) fx_kill(w, s->fx - 1);  /* Flight FX contain particles with no expiry. */
                else fx_deactivate(w, s->fx - 1);
            }
            if (hit >= 0) fx_spawn(w, hit, s->pos);
            s->kind = 0;
        }
    }
}

/* The SeTbl cues queued this frame, within earshot of Beck. */
static inline int factory_cameos_reserved_rays(const FactoryCameos *c, const EffectLibrary *lib) {
    if (!lib) return 0;
    for (int i = 0; i < CAMEO_BITS + 2; i++)
        if (c->beam_fx[i]) return effects_find(lib, "bs03_rays") + 1;
    return 0;
}

static inline void factory_cameos_sounds(FactoryCameos *c, AudioMixer *m, float listener_y) {
    for (int i = 0; m && m->cue_bank && i < c->sound_count; i++)
        if (fabsf(c->sound_y[i] - listener_y) < 2500.0f)
            audio_play_bank_cue(m, audio_find_cue(m->cue_bank, c->sounds[i]), 1.0f);
    c->sound_count = 0;
    /* SeDischargeLp (StateDemoDischarge .. FinishDischarge), SeWaterLp (Start .. EndWaterHoverEffect: the hover's
       first second), TurnCutLoopSe (the land / aerial slashes) */
    static const char *const loops[3] = {"bs03_discharge", "bs02_water", "bs07_roll"};
    unsigned want = 0;
    for (int d = 0; d < CAMEO_DEMOS; d++)
        for (int k = 0; k < cameo_demos[d].count; k++) {
            const CameoSpec *s = &cameo_demos[d].actors[k];
            const CameoRun *r = &c->run[d][k];
            if (!c->triggered[d] || !r->visible || r->gone || fabsf(r->pos[1] - listener_y) >= 2500.0f) continue;
            const CameoAction *a = s->actions && r->action >= 0 && r->action < s->action_n ? &s->actions[r->action] : NULL;
            if (s->kind == CK_BS03 && a && a->state == CA03_DISCHARGE && (r->phase == 3 || r->phase == 4)) want |= 1u;
            if (s->kind == CK_SUP02 && r->action == 6 && r->phase_t < 1.0f) want |= 2u;
            if (s->kind == CK_SUP07 && r->clip && (!strcmp(r->clip, "Bs07_RollCutLoop") || !strcmp(r->clip, "Bs07_AirRollCutLoop")))
                want |= 4u;
        }
    for (int i = 0; m && m->cue_bank && i < 3; i++) {
        if (((want ^ c->loops) >> i & 1u) == 0) continue;
        const int cue = audio_find_cue(m->cue_bank, loops[i]);
        if (want >> i & 1u) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
    }
    c->loops = m && m->cue_bank ? want : 0;
}

#endif
