#ifndef MN9_PRISON_SANDA_H
#define MN9_PRISON_SANDA_H
/* Dr. Sanda's scenes in the Prison (Map08_CallStage_Persistent00 Kismet), played as Call.
   SubSeq_CallPathDemo: touching Trigger_2 (once) starts PlayerDemo; after 1 s Call walks to Note_6 under a 1.5 s fade,
   Sanda (MN9Npc03Pawn Npc03_0, CallPatch DemoActionTbl) appears, MS0002 with her FingerSnap; Call walks onto the patch
   support at Note_22, waits 2.5 s, walks back to Note_9, MS0003 (its first page ends: Sanda's StageSelect), Call's
   Negative, she walks to Note_22 and control returns 1 s later.
   SubSeq_ForcedBattle: touching MN9HostPlayerTrigger_2 (once until cleared) starts PlayerDemo and destroys Npc03_0;
   after 1 s the view blends (1 s) to CameraActor_1 with InterpData_12's dolly while Call walks to Note_7 and the screen
   fades out (1.5 s); at black the entry MN9Gm38Pawn_0 lock-closes and Sanda (Npc03_4, ForcedBattle table) is at her
   keyboard; fade in (1.5 s), MS0004 0.5 s later. MS0004 ends: RedLightOn (eff_lamp_event at RedLight0..5 and
   MN9_Amb_Alert_LP_Cue), MS0005 while Sanda turns, surprised. MS0005 ends: RedLightOff, MS0006 while Call walks to Note_21
   and sets up her gun. MS0006 ends: the view returns (1 s), DemoEnd: control, the GenerateEnemySet waves (each spawn
   waits for the previous ActorAdded; a set ends once all of it spawned and died) and SeqAct_ForcedBattleTimeClear
   (SecondsToClear 60).
   SubSeq_ForcedBattleAfterDemo0: 1 s, fade out, Call at Note_1 walks to Note_8, cut to CameraActor_0, Sanda
   (Npc03_1, ForcedBattle_After table) replaces Npc03_4; fade in, the exit MN9Gm38Pawn_2 lock-opens, MS0007..MS0014 with
   the monitor sounds; then control, RestartID 4 (PlayerStart_6) and the view returns.
   KismetSkip jumps each demo to its end state under a 1 s fade. A death before the battle is cleared re-arms the room
   (SubSeq_CheckRetryPoint: entry open, exit shut); once cleared it stays so (SAVE_PRISON_ROOM). SubSeq_StartDemo:
   Sanda (Npc03_3) beside Call, MS0000 with CameraActor_2, MS0001. Port: the monitor's live captures (TextureNum 0
   and 2) are flat stand-ins; Sanda faces left by mirroring her model. */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "boss_bs05.h"
#include "character.h"
#include "crate.h"
#include "enemy.h"
#include "level.h"
#include "particles.h"
#include "player.h"
#include "prison.h"
#include "stage_dialogue.h"
#include "viewer.h"

#define PSD_DOOR_LEN 0.91667f        /* Gm38_BossDoorOpen */
#define PSD_DOOR_Z 640.0f            /* MN9Gm38Pawn_0 / _2 Location Z */
#define PSD_NPC_BLEND 0.1f           /* MN9DemoPawn InitBlendTime (AnimActionBlend) */
#define PSD_CALL_BLEND 0.1f          /* bDemoAnimState: BlendByProperty */
#define PSD_CAMERA_SX 2.4142136f     /* CameraActor FOVAngle 45 */
#define PSD_TIME_CLEAR 60.0f         /* SecondsToClear */
#define PSD_LAMPS 6
#define PSD_SPAWNS 13
#define PSD_SETS 4
#define PSD_RANGE 2500.0f            /* drawn within this of the camera */
#define PSD_EPS 1e-4f                /* step timers: summed frame times fall just short of a whole delay */

/* ForcedBattle_Gm38_L (MN9Gm38Pawn_0), _R (_2); the boss room's MN9Gm38Pawn_3 (Map08_CallStage06b, Gm38_TypeBoss) */
#define PSD_DOORS 3
#define PSD_BOSS_DOOR 2
static const float psd_door_y[PSD_DOORS] = {20738.0f, 22530.0f, 34368.0f};
static const float psd_door_z[PSD_DOORS] = {PSD_DOOR_Z, PSD_DOOR_Z, 634.0f};
static const float psd_room_trigger[4] = {20970.85f, 1074.439f, 135.3125f, 521.25f};  /* y, z, radius, half height */
static const float psd_path_trigger[4] = {11598.632f, 894.731f, 127.5f, 485.15625f};  /* Trigger_2 */
#define PSD_NOTE_1 21694.18f
#define PSD_NOTE_4 12079.984f
#define PSD_NOTE_6 11850.538f
#define PSD_NOTE_7 21872.266f
#define PSD_NOTE_8 21725.004f
#define PSD_NOTE_9 11979.46f
#define PSD_NOTE_21 21841.441f
#define PSD_NOTE_22 12097.283f
#define PSD_RESTART4_Y 21648.738f    /* PlayerStart_6 (ExtraCost 4 = RestartID 4) */
#define PSD_RESTART4_Z 720.0f
#define PSD_SUPPORT_Y 12096.0f       /* MN9Spt02Pawn_6, destroyed by the path demo's skip */
static const float psd_camera1[3] = {-2262.485f, 21589.156f, 1004.102f};  /* CameraActor_1 */
static const float psd_dolly[3] = {656.0012f, 311.9707f, -164.0008f};      /* InterpData_12: relative end key */
#define PSD_DOLLY_KEY0 0.001725f
#define PSD_DOLLY_KEY1 1.0f
static const float psd_camera0[3] = {-1546.485f, 21905.156f, 844.102f};    /* CameraActor_0 */
/* SubSeq_StartDemo: CameraActor_2 (Rotation yaw 9216, FOVAngle 45), MN9Npc03Pawn_3 near PlayerStart. */
static const float psd_camera2[3] = {-639.855f, 5036.064f, 852.102f};
#define PSD_CAMERA2_YAW 0.88357f
#define PSD_START_RANGE 3000.0f      /* port: no start demo for a stage begun elsewhere (save, --pos) */
static const float psd_lamps[PSD_LAMPS][3] = {   /* PointLightToggleable_0..5 (RedLight0..5) */
    {1636.438f, 21894.535f, 853.894f}, {-278.918f, 21788.287f, 591.522f}, {612.711f, 21190.551f, 865.357f},
    {811.761f, 21922.051f, 853.894f}, {1636.438f, 21377.482f, 853.894f}, {811.761f, 21337.57f, 853.894f}};

/* MN9SeqAct_ActorFactoryForceBattle: facing 0 = bTurnForPlayer (face Call); delay after the previous ActorAdded. */
typedef struct {
    int type, variant, facing;
    float y, z, delay, p0, p1;
} PsdSpawn;

static const PsdSpawn psd_spawns[PSD_SPAWNS] = {
    /* GenerateEnemySet_0: Zk35_NoContainer at Note_14, _13, _11, _10 */
    {ENEMY_ZK35, ZK35_NO_CONTAINER, 0, 20960.76f, 1228.0f, 0.0f, 0, 0},
    {ENEMY_ZK35, ZK35_NO_CONTAINER, 0, 21216.76f, 1228.0f, 0.5f, 0, 0},
    {ENEMY_ZK35, ZK35_NO_CONTAINER, 0, 21472.76f, 1228.0f, 0.5f, 0, 0},
    {ENEMY_ZK35, ZK35_NO_CONTAINER, 0, 21728.76f, 1228.0f, 0.5f, 0, 0},
    /* GenerateEnemySet_1: Zk07_CallForceBattle (Spawn Archetype) at Note_20, _19, _17, _18; Zk35_NoContainer at Note_15 */
    {ENEMY_ZK07, ZK07_FORCE_BATTLE, 0, 22272.76f, 1228.0f, 0.0f, 0, 0},
    {ENEMY_ZK07, ZK07_FORCE_BATTLE, 0, 20992.76f, 1228.334f, 1.0f, 0, 0},
    {ENEMY_ZK07, ZK07_FORCE_BATTLE, 0, 21312.76f, 1228.0f, 4.0f, 0, 0},
    {ENEMY_ZK07, ZK07_FORCE_BATTLE, 0, 21952.76f, 1228.0f, 0.0f, 0, 0},
    {ENEMY_ZK35, ZK35_NO_CONTAINER, 0, 21632.76f, 1228.0f, 2.0f, 0, 0},
    /* GenerateEnemySet_3: Zk36_ForceBattleRight at Note_33 */
    {ENEMY_ZK36, ZK36_FORCE_BATTLE, 1, 21056.0f, 857.0f, 0.0f, 0, 0},
    /* GenerateEnemySet_4: Zk22_Cannon at Note_34, Zk22_Missile at Note_35, Zk36_ForceBattleLeft at Note_2 */
    {ENEMY_ZK22, 0, 0, 21376.0f, 708.5f, 0.0f, 1.0f, 0},
    {ENEMY_ZK22, 1, 0, 21888.0f, 708.5f, 0.0f, 1.7f, 1.0f},
    {ENEMY_ZK36, ZK36_FORCE_BATTLE, -1, 22208.0f, 857.0f, 3.0f, 0, 0},
};
static const int psd_set_size[PSD_SETS] = {4, 5, 1, 3};
#define PRISON_SANDA_TYPES (1ull << ENEMY_ZK07 | 1ull << ENEMY_ZK22 | 1ull << ENEMY_ZK35 | 1ull << ENEMY_ZK36 | \
                            1ull << ENEMY_ZK36SAW)

/* Npc03_AnimTree clips (sanda.bin) and their lengths. */
enum { PSD_C_STAY, PSD_C_REVERSAL01, PSD_C_REVERSAL02, PSD_C_THINK_START, PSD_C_THINK, PSD_C_THINK_RETURN,
       PSD_C_FINGER_SNAP, PSD_C_KEYBOARD_START, PSD_C_KEYBOARD, PSD_C_WARNING, PSD_C_LOOK_OVER, PSD_C_STAGE_SELECT,
       PSD_C_SURPRISED_START, PSD_C_SURPRISED, PSD_C_COUNT };
static const char *const psd_clip_names[PSD_C_COUNT] = {
    "Npc03_Stay", "Npc03_Reversal01", "Npc03_Reversal02", "Npc03_Think_Start", "Npc03_Think", "Npc03_Think_Return",
    "Npc03_FingerSnap", "Npc03_UseKeyBoardStart", "Npc03_UseKeyBoard", "Npc03_WhileWarningStay",
    "Npc03_Stay_LookOver", "Npc03_StageSelect", "Npc03_Surprised_Start", "Npc03_Surprised"};
static const float psd_clip_len[PSD_C_COUNT] = {2.8167f, 0.5667f, 0.9667f, 0.9167f, 3.9833f, 0.7333f, 0.85f,
                                                1.6167f, 1.8167f, 2.9833f, 2.65f, 5.65f, 0.8167f, 0.9833f};
static const uint16_t psd_clip_loops = 1u << PSD_C_STAY | 1u << PSD_C_THINK | 1u << PSD_C_KEYBOARD |
                                       1u << PSD_C_WARNING | 1u << PSD_C_LOOK_OVER | 1u << PSD_C_STAGE_SELECT |
                                       1u << PSD_C_SURPRISED;

/* MN9Npc03Pawn StateNameTbl entries used here: DemoWaitState (loops), DemoAnimWaitState (a CheckAnimNodeSeq clip,
   then a loop through AnimBlendByFlow), DemoReversal. */
enum { PSD_N_STAY, PSD_N_FINGER_SNAP, PSD_N_STAGE_SELECT, PSD_N_USE_KEYBOARD, PSD_N_SURPRISED, PSD_N_WARNING,
       PSD_N_REVERSAL, PSD_N_KEYBOARD_START, PSD_N_THINK, PSD_N_THINK_RETURN, PSD_N_LOOK_OVER, PSD_N_COUNT };
static const signed char psd_state_clips[PSD_N_COUNT][2] = {  /* check clip (-1: a wait state), then loop clip */
    {-1, PSD_C_STAY}, {PSD_C_FINGER_SNAP, -1}, {-1, PSD_C_STAGE_SELECT}, {-1, PSD_C_KEYBOARD},
    {PSD_C_SURPRISED_START, PSD_C_SURPRISED}, {-1, PSD_C_WARNING}, {PSD_C_REVERSAL01, -1},
    {PSD_C_KEYBOARD_START, PSD_C_KEYBOARD}, {PSD_C_THINK_START, PSD_C_THINK}, {PSD_C_THINK_RETURN, -1},
    {-1, PSD_C_LOOK_OVER}};

/* DemoActionParameters: StateNo, bKismetEnable, AnimBlendTime (< 0: bChangeAnimBlendTime false), Time. */
typedef struct {
    int state, kismet;
    float blend, time;
} PsdAction;
static const PsdAction psd_table_patch[5] = {  /* Npc03_CallPatch */
    {PSD_N_STAY, 1, -1, 0}, {PSD_N_FINGER_SNAP, 0, -1, 1.0f}, {PSD_N_STAY, 1, -1, 0},
    {PSD_N_STAGE_SELECT, 0, -1, 3.0f}, {PSD_N_STAY, 1, -1, 0.001f}};
static const PsdAction psd_table_forced[6] = {  /* Npc03_ForcedBattle */
    {PSD_N_USE_KEYBOARD, 1, -1, 0}, {PSD_N_SURPRISED, 0, -1, 1.5f}, {PSD_N_WARNING, 1, -1, 0.001f},
    {PSD_N_REVERSAL, 0, -1, 0.2f}, {PSD_N_KEYBOARD_START, 1, -1, 0.001f}, {PSD_N_USE_KEYBOARD, 1, -1, 0.001f}};
static const PsdAction psd_table_after[8] = {  /* Npc03_ForcedBattle_After */
    {PSD_N_USE_KEYBOARD, 1, -1, 0}, {PSD_N_STAY, 1, 0.5f, 0}, {PSD_N_THINK, 1, 0.1f, 0.001f},
    {PSD_N_THINK_RETURN, 0, -1, 0.1f}, {PSD_N_REVERSAL, 0, -1, 0.001f}, {PSD_N_LOOK_OVER, 1, -1, 0.001f},
    {PSD_N_REVERSAL, 0, -1, 0.001f}, {PSD_N_STAY, 1, 0.3f, 0.001f}};

/* Map08_CallStage06b BsDemo_Npc03 (MN9Npc03Pawn_5, Npc03_CallStage_BsBattle; replaced by _ForcedBattle_Win in the end
   scene and _BsBattle_AfterEv after the result): bChangeAnimBlendTime false throughout. */
static const PsdAction psd_table_bs_battle[2] = {{PSD_N_STAY, 1, -1, 0}, {PSD_N_WARNING, 1, -1, 0.001f}};
static const PsdAction psd_table_bs_win[2] = {{PSD_N_STAY, 1, -1, 0}, {PSD_N_FINGER_SNAP, 1, -1, 0}};
static const PsdAction psd_table_bs_after[1] = {{PSD_N_STAY, 1, -1, 0.001f}};
static const PsdAction psd_table_start[1] = {{PSD_N_STAY, 1, -1, 0}};  /* Npc03_CallStage_StartDemo */

enum { PSD_NPC_PATCH, PSD_NPC_FORCED, PSD_NPC_AFTER, PSD_NPC_BOSS, PSD_NPC_START, PSD_NPCS };
static const float psd_npc_pos[PSD_NPCS][3] = {  /* Npc03_0, Npc03_4, Npc03_1 Location; Npc03_5 at Note_1; Npc03_3 */
    {144.0f, 11658.0f, 727.0f}, {465.0f, 22207.0f, 721.0f}, {465.0f, 22207.0f, 721.0f}, {550.0f, 35046.0f, -3990.0f},
    {144.0f, 3536.0f, 720.0f}};

typedef struct {
    const PsdAction *table;
    int count;
    float floor;          /* the mesh origin: the floor below, MOP_Bottom with Translation Z -2 */
    int gone;             /* destroyed */
    int action;           /* CurrentDemoActionId; -1 = DemoIdling (hidden) */
    int next_id;          /* DemoActionId */
    int state, phase;     /* PSD_N_*; DemoReversal: 0 Reversal01, 1 Reversal02, 2 DemoStay */
    int finished;         /* DemoFinish */
    int flag, last, change_lr;  /* bKismetNextFlag, bKismetLastFlag, bChangeLR */
    int facing;           /* DirLR: +1 = +Y */
    int keyboard;         /* Keyboad_LP_Se playing */
    float t;              /* in the state (phase) */
    AnimLayer from, to;   /* clip: PSD_C_* */
    int follow;           /* the flow node's next clip, -1 none */
    float blend, blend_time;
} PsdNpc;

typedef struct {
    int open, gone;
    float t;              /* Gm38_BossDoorOpen time: 0 shut .. door_len open */
} PsdDoor;

enum { PSD_PATH_ARMED, PSD_PATH_DEMO, PSD_PATH_DONE };
enum { PSD_ROOM_ARMED, PSD_ROOM_INTRO, PSD_ROOM_BATTLE, PSD_ROOM_AFTER, PSD_ROOM_DONE };
enum { PSD_START_ARMED, PSD_START_DEMO, PSD_START_DONE };
enum { PSD_CALL_NONE = -1, PSD_CALL_STAY, PSD_CALL_DEMO_STAY, PSD_CALL_NEGATIVE, PSD_CALL_GUN };
enum { PSD_CC_STAY, PSD_CC_DEMO_STAY, PSD_CC_NEGATIVE, PSD_CC_GUN_START, PSD_CC_GUN, PSD_CC_COUNT };
static const char *const psd_call_clip_names[PSD_CC_COUNT] = {
    "Pl01_Stay", "Pl01_SurpriseStay", "Pl01_Surprise", "Pl02_GunSetupStart", "Pl02_GunSetup"};  /* call.bin labels */
static const float psd_call_clip_len[PSD_CC_COUNT] = {1.0f, 1.0f, 0.8167f, 0.65f, 1.4833f};

typedef struct {
    int ready, path, room;
    int start;              /* PSD_START_* */
    float since_player;     /* StageStart.since_player (prison_sanda_stage_start); < 0 = not yet */
    int step;               /* PSD_S_* of the running scene */
    float t, scene_t;       /* in the step; since the scene (or its last message) started */
    int msg, msg_open;      /* the message the scene waits for */
    int skip_enabled, skipping;
    /* AIMoveToActor */
    int walk, walk_dir;
    float walk_y;
    /* PlayerDemoAnim */
    int call_anim;
    float call_t;
    AnimLayer call_from;
    int call_from_valid;
    /* MN9SeqActCamInterpToCamActor: 1 CameraActor_1 (+ Interp_15's dolly), 2 CameraActor_0 */
    int cam_kind, cam_in;
    float cam_t, cam_blend, dolly_t;
    float fade, fade_to, fade_rate;
    PsdDoor doors[PSD_DOORS];
    float door_len, door_floor[PSD_DOORS], restart_floor;
    PsdNpc npc[PSD_NPCS];
    /* the waves */
    int set, next, slots[8], slot_type[8], count;
    float wait, elapsed;
    int quick_clear;
    int lamps_on, alarm_playing, keyboard_playing;
    int lamp_fx[PSD_LAMPS], sys_lamp;
    int cue_move, cue_close, cue_alert, cue_keyboard, cue_monitor;  /* main bank doors; stage bank (-1 silent) */
    int npc_clip[PSD_C_COUNT], call_clip[PSD_CC_COUNT];  /* model clip indices (-1: not bound) */
    float call_len[PSD_CC_COUNT];
    /* M_Call_Monitor00_09_INST TextureNum; its first baked texture (-1 not searched, -2 none), the value drawn */
    int monitor, monitor_first, monitor_shown;
} PrisonSanda;

enum {
    PSD_S_NONE,
    /* SubSeq_CallPathDemo */
    PSD_S_PATH_DELAY, PSD_S_PATH_FADE_OUT, PSD_S_PATH_BLACK, PSD_S_PATH_FADE_IN, PSD_S_PATH_HOLD, PSD_S_PATH_MS2,
    PSD_S_PATH_WALK22, PSD_S_PATH_WAIT, PSD_S_PATH_WALK9, PSD_S_PATH_MS3, PSD_S_PATH_NEGATIVE, PSD_S_PATH_WALK_OUT,
    PSD_S_PATH_END,
    /* SubSeq_ForcedBattle */
    PSD_S_INTRO, PSD_S_INTRO_MSG, PSD_S_BATTLE,
    /* SubSeq_ForcedBattleAfterDemo0 */
    PSD_S_AFTER_DELAY, PSD_S_AFTER_FADE_OUT, PSD_S_AFTER_WALK, PSD_S_AFTER_HOLD, PSD_S_AFTER_FADE_IN, PSD_S_AFTER_PRE,
    PSD_S_AFTER_MSG,
    /* KismetSkip */
    PSD_S_SKIP_FADE, PSD_S_SKIP_DELAY0, PSD_S_SKIP_WALK, PSD_S_SKIP_DELAY, PSD_S_SKIP_FADE_IN,
    /* SubSeq_GameStart.SubSeq_StartDemo */
    PSD_S_START_WAIT, PSD_S_START_MS0, PSD_S_START_FADE_OUT, PSD_S_START_FADE_IN, PSD_S_START_MS1,
    PSD_S_START_SKIP_FADE, PSD_S_START_SKIP_DELAY, PSD_S_START_SKIP_FADE_IN,
};

/* ---- Npc03 (MN9DemoPawn) ---- */

static inline void psd_npc_init(PsdNpc *n, const PsdAction *table, int count, float floor) {
    memset(n, 0, sizeof(*n));
    n->table = table;
    n->count = count;
    n->floor = floor;
    n->action = -1;
    n->facing = 1;
    n->follow = -1;
    n->to = n->from = (AnimLayer){PSD_C_STAY, 0, 1};
    n->blend = 1.0f;
}

/* GotoFirstDemoState: back to DemoIdling, the actor restored. */
static inline void psd_npc_first(PsdNpc *n) {
    psd_npc_init(n, n->table, n->count, n->floor);
}

static inline void psd_npc_play(PsdNpc *n, int clip, int follow, float blend) {
    n->from = n->to;
    n->to = (AnimLayer){clip, 0, (int)(psd_clip_loops >> clip & 1u)};
    n->follow = follow;
    n->blend_time = blend;
    n->blend = blend > 0.0f && n->action >= 0 ? 0.0f : 1.0f;
}

static inline float psd_npc_action_blend(const PsdNpc *n) {
    const float b = n->table[n->action].blend;
    return b >= 0.0f ? b : PSD_NPC_BLEND;  /* SetActionAnimBlendTime */
}

/* EndState (Keyboad_LP_Se keeps playing into DemoFinish), then BeginState of the action's state. */
static inline void psd_npc_enter(PsdNpc *n, int state, int finish) {
    if (!finish) n->keyboard = 0;
    if (finish) return;
    const float blend = psd_npc_action_blend(n);
    n->state = state;
    n->phase = 0;
    n->t = 0.0f;
    const int check = psd_state_clips[state][0], loop = psd_state_clips[state][1];
    psd_npc_play(n, check >= 0 ? check : loop, check >= 0 ? loop : -1, blend);
    if (state == PSD_N_USE_KEYBOARD) n->keyboard = 1;
}

/* GotoNextDemoState: CurrentDemoActionId = DemoActionId++ (or DemoFinish past the table). */
static inline void psd_npc_next(PsdNpc *n) {
    if (n->next_id >= n->count) {
        psd_npc_enter(n, n->state, 1);
        n->finished = 1;
        return;
    }
    const int was_idle = n->action < 0;
    n->action = n->next_id++;
    n->flag = 0;
    psd_npc_enter(n, n->table[n->action].state, 0);
    if (was_idle) {  /* SetHidden(false): she appears in the pose */
        n->from = n->to;
        n->blend = 1.0f;
    }
}

/* DemoSkip: SetFaceLR(bChangeLR), the table's last action. */
static inline void psd_npc_skip(PsdNpc *n) {
    n->facing = n->change_lr ? 1 : -1;
    n->change_lr = 0;
    n->finished = 0;
    n->next_id = n->count - 1;
    n->action = n->next_id++;
    n->flag = 0;
    psd_npc_enter(n, n->table[n->action].state, 0);
}

/* bKismetLastFlag (with bChangeLR); now: snap to it (under black, or at a level load). */
static inline void psd_npc_set_last(PsdNpc *n, int change_lr, int now) {
    n->last = 1;
    n->change_lr = change_lr;
    if (!now) return;
    n->last = 0;
    n->gone = 0;
    psd_npc_skip(n);
    n->from = n->to;
    n->blend = 1.0f;
}

static inline int psd_npc_visible(const PsdNpc *n) {
    return !n->gone && (n->action >= 0 || n->finished);
}

static inline void psd_npc_update(PsdNpc *n, float dt) {
    if (n->gone) return;
    /* DemoBaseState.Tick */
    if (!n->finished) {
        if (n->last) {
            n->last = 0;
            psd_npc_skip(n);
        } else if (n->change_lr) {
            n->facing = -n->facing;
            n->change_lr = 0;
        }
    }
    n->from.time += dt;
    n->to.time += dt;
    n->blend = n->blend_time > 0.0f ? fminf(1.0f, n->blend + dt / n->blend_time) : 1.0f;
    const float len = psd_clip_len[n->to.clip];
    if (!n->to.loop && n->to.time >= len) {
        if (n->follow >= 0) {
            n->to = (AnimLayer){n->follow, n->to.time - len, (int)(psd_clip_loops >> n->follow & 1u)};
            n->follow = -1;
        } else n->to.time = len - 1e-4f;
    }
    if (n->action < 0 && !n->finished) {  /* DemoIdling */
        if (n->flag) psd_npc_next(n);
        return;
    }
    if (n->finished) return;
    n->t += dt;
    const PsdAction *a = &n->table[n->action];
    int time_end;
    if (n->state == PSD_N_REVERSAL && n->phase < 2) {
        if (n->t < psd_clip_len[n->phase ? PSD_C_REVERSAL02 : PSD_C_REVERSAL01]) return;
        n->t = 0.0f;
        if (n->phase++ == 0) {
            n->facing = -n->facing;  /* DirLR = !DirLR: AnimActionBlend.BlendTime 0 */
            psd_npc_play(n, PSD_C_REVERSAL02, -1, 0.0f);
        } else psd_npc_play(n, PSD_C_STAY, -1, psd_npc_action_blend(n));  /* GotoState(DemoStay) */
        return;
    }
    const int check = n->state == PSD_N_REVERSAL ? -1 : psd_state_clips[n->state][0];
    if (check >= 0) {  /* Sleep(0.01), FinishAnim(CheckAnimNodeSeq) -> bAnimEnd, Sleep(Time) */
        const float anim_end = fmaxf(0.01f, psd_clip_len[check]);
        if (n->state == PSD_N_KEYBOARD_START && n->t >= anim_end) n->keyboard = 1;
        time_end = n->t >= anim_end + a->time;
    } else time_end = n->t >= a->time;
    if (time_end && (!a->kismet || n->flag)) psd_npc_next(n);  /* GotoNextDemoStateCheck */
}

/* ---- the scenes ---- */

static inline void psd_fade(PrisonSanda *s, float to, float time) {
    s->fade_to = to;
    s->fade_rate = time > 0.0f ? fabsf(to - s->fade) / time : 1e6f;
}

static inline void psd_walk(PrisonSanda *s, const Player *p, float y) {
    s->walk = 1;
    s->walk_y = y;
    s->walk_dir = y >= p->y ? 1 : -1;
    s->call_anim = PSD_CALL_NONE;
}

/* AIMoveToActor finished: reached the Note (or Call took a patch support on the way). */
static inline int psd_walk_done(PrisonSanda *s, const Player *p) {
    if (!s->walk) return 1;
    if ((s->walk_dir > 0 ? p->y >= s->walk_y - 1.0f : p->y <= s->walk_y + 1.0f) || p->exchange != EXCHANGE_NONE) {
        s->walk = 0;
        return 1;
    }
    return 0;
}

static inline AnimLayer psd_call_layer(const PrisonSanda *s, int kind, float t) {
    static const signed char clips[4][2] = {{-1, PSD_CC_STAY}, {-1, PSD_CC_DEMO_STAY},
                                            {PSD_CC_NEGATIVE, PSD_CC_DEMO_STAY}, {PSD_CC_GUN_START, PSD_CC_GUN}};
    const int first = clips[kind][0], loop = clips[kind][1];
    if (first >= 0 && t < s->call_len[first]) return (AnimLayer){s->call_clip[first], t, 0};
    return (AnimLayer){s->call_clip[loop], first >= 0 ? t - s->call_len[first] : t, 1};
}

/* SeqAct_PlayerDemoAnim. */
static inline void psd_call_anim(PrisonSanda *s, int kind) {
    s->call_from_valid = s->call_anim != PSD_CALL_NONE;
    if (s->call_from_valid) s->call_from = psd_call_layer(s, s->call_anim, s->call_t);
    s->call_anim = kind;
    s->call_t = 0.0f;
}

static inline void psd_open(PrisonSanda *s, StageDialogueRun *run, int id) {
    stage_dialogue_trigger(run, id);
    s->msg = id;
    s->msg_open = 1;
}

/* The awaited message closed (it never opens without dialogue data, or when already done). */
static inline int psd_message_ended(PrisonSanda *s, const StageDialogueRun *run) {
    if (!s->msg_open || (run->ended_id != s->msg && stage_dialogue_busy(run, s->msg))) return 0;
    s->msg_open = 0;
    s->scene_t = 0.0f;
    return 1;
}

static inline void psd_step(PrisonSanda *s, int step) {
    s->step = step;
    s->t = 0.0f;
}

static inline void psd_door(PrisonSanda *s, AudioMixer *mixer, int k, int open) {
    PsdDoor *d = &s->doors[k];
    if (d->open == open) return;
    const int moving = d->t > 0.0f && d->t < s->door_len;
    d->open = open;
    const int cue = open ? s->cue_move : s->cue_close;
    if (!moving && mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

/* bLockOpen / bLockClose under black or at a load: no motion. */
static inline void psd_door_set(PrisonSanda *s, int k, int open) {
    s->doors[k] = (PsdDoor){.open = open, .t = open ? s->door_len : 0.0f};
}

static inline void psd_alarm(PrisonSanda *s, AudioMixer *mixer, int on) {
    s->lamps_on = on;
    if (s->alarm_playing == on) return;
    s->alarm_playing = on;
    if (!mixer || s->cue_alert < 0) return;
    if (on) audio_play_bank_cue(mixer, s->cue_alert, 1.0f);
    else audio_stop_cue(mixer, AUDIO_BANK_CUE + s->cue_alert);
}

static inline void psd_monitor_sound(const PrisonSanda *s, AudioMixer *mixer) {
    if (mixer && s->cue_monitor >= 0) audio_play_bank_cue(mixer, s->cue_monitor, 1.0f);
}

static inline void psd_camera_in(PrisonSanda *s, int kind, float blend) {
    s->cam_kind = kind;
    s->cam_in = 1;
    s->cam_t = 0.0f;
    s->cam_blend = blend;
    s->dolly_t = kind == 1 ? 0.0f : -1.0f;
}

static inline void psd_camera_out(PrisonSanda *s, float blend) {
    if (!s->cam_kind || !s->cam_in) return;
    s->cam_in = 0;
    s->cam_t = 0.0f;
    s->cam_blend = blend;
}

/* RestartID 4: PlayerStart_6 becomes the checkpoint. */
static inline void psd_restart4(const PrisonSanda *s, Player *p) {
    if (p->checkpoint_volume == PRISON_CHECKPOINT4) return;
    p->checkpoint[0] = PSD_RESTART4_Y;
    p->checkpoint[1] = s->restart_floor;
    p->checkpoint_volume = PRISON_CHECKPOINT4;
    if (p->event_count < (int)(sizeof(p->events) / sizeof(p->events[0])))
        p->events[p->event_count++] = (PlayerEvent){.type = PEV_CHECKPOINT, .shot = -1,
                                                   .pos = {p->plane_x, p->y, p->z}};
}

static inline void psd_end_demo(PrisonSanda *s) {
    s->walk = 0;
    s->call_anim = PSD_CALL_NONE;
    s->skip_enabled = s->skipping = 0;
    s->msg_open = 0;
    psd_step(s, PSD_S_NONE);
}

static inline void psd_close_messages(StageDialogueRun *run, AudioMixer *mixer, int first, int last) {
    for (int id = first; id <= last; id++) stage_dialogue_close(run, mixer, id);
}

/* A level (re)load: SubSeq_CheckRetryPoint and Sequence_6 for the progress so far. */
static inline void psd_arm(PrisonSanda *s) {
    const int done = s->room == PSD_ROOM_DONE;
    psd_door_set(s, 0, !done);
    psd_door_set(s, 1, done);
    psd_door_set(s, PSD_BOSS_DOOR, 0);
    psd_npc_first(&s->npc[PSD_NPC_FORCED]);
    psd_npc_first(&s->npc[PSD_NPC_AFTER]);
    psd_npc_first(&s->npc[PSD_NPC_PATCH]);
    psd_npc_init(&s->npc[PSD_NPC_BOSS], psd_table_bs_battle, 2, s->npc[PSD_NPC_BOSS].floor);
    PsdNpc *start = &s->npc[PSD_NPC_START];  /* the archetype's bKismetNextFlag; the path demo destroys her */
    psd_npc_first(start);
    start->flag = 1;
    start->gone = s->path != PSD_PATH_ARMED || s->room != PSD_ROOM_ARMED;
    s->npc[PSD_NPC_FORCED].gone = done;
    if (done) psd_npc_set_last(&s->npc[PSD_NPC_AFTER], 0, 1);  /* ForcedDemoAfter_Npc03SetLast */
    if (done) s->npc[PSD_NPC_PATCH].gone = 1;
    else if (s->path == PSD_PATH_DONE) psd_npc_set_last(&s->npc[PSD_NPC_PATCH], 1, 1);  /* PatchDemoNpc03_SetLast */
    s->lamps_on = 0;
    s->walk = 0;
    s->call_anim = PSD_CALL_NONE;
    s->cam_kind = 0;
    s->fade = s->fade_to = 0.0f;
    s->skip_enabled = s->skipping = 0;
    s->msg_open = 0;
    s->count = 0;
    s->monitor = 0;
    s->step = PSD_S_NONE;
}

/* A fresh stage run. */
static inline void prison_sanda_reset(PrisonSanda *s, float door_len, int cue_move, int cue_close, int cue_alert,
                                      int cue_keyboard, int cue_monitor) {
    memset(s, 0, sizeof(*s));
    s->door_len = door_len > 0.0f ? door_len : PSD_DOOR_LEN;
    s->cue_move = cue_move;
    s->cue_close = cue_close;
    s->cue_alert = cue_alert;
    s->cue_keyboard = cue_keyboard;
    s->cue_monitor = cue_monitor;
    s->sys_lamp = -1;
    s->monitor_first = s->monitor_shown = -1;
    for (int k = 0; k < PSD_LAMPS; k++) s->lamp_fx[k] = -1;
    for (int k = 0; k < PSD_C_COUNT; k++) s->npc_clip[k] = -1;
    for (int k = 0; k < PSD_CC_COUNT; k++) s->call_clip[k] = -1, s->call_len[k] = psd_call_clip_len[k];
    for (int k = 0; k < PSD_DOORS; k++) s->door_floor[k] = psd_door_z[k];
    s->restart_floor = PSD_RESTART4_Z - 64.0f;
    psd_npc_init(&s->npc[PSD_NPC_PATCH], psd_table_patch, 5, psd_npc_pos[0][2] - 82.0f);
    psd_npc_init(&s->npc[PSD_NPC_FORCED], psd_table_forced, 6, psd_npc_pos[1][2] - 82.0f);
    psd_npc_init(&s->npc[PSD_NPC_AFTER], psd_table_after, 8, psd_npc_pos[2][2] - 82.0f);
    psd_npc_init(&s->npc[PSD_NPC_BOSS], psd_table_bs_battle, 2, psd_npc_pos[3][2] - 82.0f);
    psd_npc_init(&s->npc[PSD_NPC_START], psd_table_start, 1, psd_npc_pos[4][2] - 82.0f);
    s->start = PSD_START_ARMED;
    s->since_player = -1.0f;
    psd_arm(s);
}

/* The models' clips: Call's demo clips (call.bin), Sanda's (sanda.bin); either may be NULL. */
static inline void prison_sanda_bind(PrisonSanda *s, const Character *call, const Character *sanda) {
    for (int k = 0; k < PSD_CC_COUNT; k++) {
        s->call_clip[k] = call ? character_clip(call, psd_call_clip_names[k]) : -1;
        if (s->call_clip[k] >= 0) s->call_len[k] = character_clip_length(call, s->call_clip[k]);
    }
    for (int k = 0; k < PSD_C_COUNT; k++) s->npc_clip[k] = sanda ? character_clip(sanda, psd_clip_names[k]) : -1;
}

/* Desktop captures (--sanda-after): the battle just won, its after demo about to start. */
static inline void prison_sanda_preview_after(PrisonSanda *s) {
    s->path = PSD_PATH_DONE;
    s->room = PSD_ROOM_AFTER;
    s->start = PSD_START_DONE;
    s->npc[PSD_NPC_START].gone = 1;
    psd_step(s, PSD_S_AFTER_DELAY);
    psd_door_set(s, 0, 0);
    s->npc[PSD_NPC_PATCH].gone = 1;
    psd_npc_set_last(&s->npc[PSD_NPC_FORCED], 1, 1);
}

/* SAVE_PRISON_* bits. */
enum { SAVE_PRISON_ROOM = 1, SAVE_PRISON_PATH = 2 };
static inline unsigned prison_sanda_save_flags(const PrisonSanda *s) {
    return (s->room == PSD_ROOM_DONE ? SAVE_PRISON_ROOM : 0u) | (s->path == PSD_PATH_DONE ? SAVE_PRISON_PATH : 0u);
}

static inline void prison_sanda_load_flags(PrisonSanda *s, unsigned flags) {
    const PrisonSanda old = *s;
    prison_sanda_reset(s, old.door_len, old.cue_move, old.cue_close, old.cue_alert, old.cue_keyboard, old.cue_monitor);
    s->ready = old.ready;
    s->restart_floor = old.restart_floor;
    s->monitor_first = old.monitor_first;
    memcpy(s->door_floor, old.door_floor, sizeof(s->door_floor));
    memcpy(s->npc_clip, old.npc_clip, sizeof(s->npc_clip));
    memcpy(s->call_clip, old.call_clip, sizeof(s->call_clip));
    memcpy(s->call_len, old.call_len, sizeof(s->call_len));
    for (int i = 0; i < PSD_NPCS; i++) s->npc[i].floor = old.npc[i].floor;
    s->room = flags & SAVE_PRISON_ROOM ? PSD_ROOM_DONE : PSD_ROOM_ARMED;
    s->path = flags & (SAVE_PRISON_PATH | SAVE_PRISON_ROOM) ? PSD_PATH_DONE : PSD_PATH_ARMED;
    s->start = PSD_START_DONE;
    psd_arm(s);
}

/* No scene runs (the save holds only its outcome). */
static inline int prison_sanda_saveable(const PrisonSanda *s) {
    return s->start != PSD_START_DEMO && s->path != PSD_PATH_DEMO &&
           (s->room == PSD_ROOM_ARMED || s->room == PSD_ROOM_DONE);
}

/* PlayerDemo: no control (and no HUD) from a touch until DemoEnd, and in the after demo. */
static inline int prison_sanda_locks_input(const PrisonSanda *s) {
    return s->start == PSD_START_DEMO || (s->start == PSD_START_ARMED && s->since_player >= 0.0f) ||
           s->path == PSD_PATH_DEMO || s->room == PSD_ROOM_INTRO || s->room == PSD_ROOM_AFTER;
}

/* AIMoveToActor walks Call (PlayerDemo off so she runs, and takes the patch support). */
static inline int prison_sanda_walking(const PrisonSanda *s, const Player *p) {
    return prison_sanda_locks_input(s) && (s->walk || (s->path == PSD_PATH_DEMO && p->exchange != EXCHANGE_NONE));
}

static inline void prison_sanda_input(const PrisonSanda *s, const Player *p, PlayerInput *in) {
    if (!prison_sanda_locks_input(s)) return;
    memset(in, 0, sizeof(*in));
    if (s->walk && p->exchange == EXCHANGE_NONE) in->move = (float)s->walk_dir;
}

/* KismetSkip (the confirm button while a demo runs); returns 1 when a skip started. */
static inline int prison_sanda_skip(PrisonSanda *s, StageDialogueRun *run, AudioMixer *mixer) {
    if (!s->skip_enabled || s->skipping) return 0;
    s->skipping = 1;
    s->skip_enabled = 0;
    s->msg_open = 0;
    if (s->start == PSD_START_DEMO) {  /* StartDemoSkipFlag: MS0000 / MS0001 closed, NotifyStartFade_33 */
        psd_close_messages(run, mixer, 0, 1);
        psd_fade(s, 1.0f, 1.0f);
        psd_step(s, PSD_S_START_SKIP_FADE);
        return 1;
    }
    psd_close_messages(run, mixer, 2, 14);
    psd_fade(s, 1.0f, 1.0f);
    psd_step(s, PSD_S_SKIP_FADE);
    return 1;
}

static inline void psd_init(PrisonSanda *s, const Level *level, const CollisionGrid *grid) {
    for (int k = 0; k < PSD_DOORS && grid; k++) {  /* SetGround: a line trace Location +-64 */
        const float floor = collide_down(grid, level, psd_door_y[k], psd_door_z[k] + 64.0f, psd_door_z[k] - 64.0f);
        s->door_floor[k] = COLLIDE_HIT_GROUND(floor) ? floor : psd_door_z[k];
    }
    for (int k = 0; k < PSD_NPCS && grid; k++) {  /* Npc03_5 stands on the elevator once it is down */
        if (k == PSD_NPC_BOSS) continue;
        const float *at = psd_npc_pos[k];
        const float floor = collide_down(grid, level, at[1], at[2], at[2] - 400.0f);
        if (COLLIDE_HIT_GROUND(floor)) s->npc[k].floor = floor - 2.0f;
    }
    if (grid) {
        const float floor = collide_down(grid, level, PSD_RESTART4_Y, PSD_RESTART4_Z, PSD_RESTART4_Z - 400.0f);
        if (COLLIDE_HIT_GROUND(floor)) s->restart_floor = floor;
    }
    s->ready = 1;
}

static inline int psd_spawn(PrisonSanda *s, const PsdSpawn *sp, Enemies *enemies, const Player *p) {
    const int facing = sp->facing ? sp->facing : (p->y >= sp->y ? 1 : -1);
    const int i = enemies_spawn_variant(enemies, sp->type, sp->y, sp->z, facing, sp->variant, sp->p0, sp->p1);
    if (i < 0) return 0;
    s->slot_type[s->count] = sp->type;
    s->slots[s->count++] = i;
    return 1;
}

static inline void psd_start_battle(PrisonSanda *s, AudioMixer *mixer) {
    psd_end_demo(s);
    psd_alarm(s, mixer, 0);
    s->room = PSD_ROOM_BATTLE;
    psd_step(s, PSD_S_BATTLE);
    s->set = s->next = s->count = 0;
    s->wait = 0.0f;
    s->elapsed = 0.0f;
    s->npc[PSD_NPC_FORCED].flag = 1;  /* ForcedDemo_Npc03 */
}

static inline void psd_update_path(PrisonSanda *s, Player *p, Prison *prison, StageDialogueRun *run) {
    PsdNpc *npc = &s->npc[PSD_NPC_PATCH];
    const float t = s->t + PSD_EPS;
    if (s->step >= PSD_S_PATH_FADE_OUT && s->step <= PSD_S_PATH_MS2 && s->walk && psd_walk_done(s, p))
        psd_call_anim(s, PSD_CALL_DEMO_STAY);  /* PlayerDemoAnim_8 */
    switch (s->step) {
    case PSD_S_PATH_DELAY:  /* Delay_38 */
        if (t < 1.0f) break;
        psd_walk(s, p, PSD_NOTE_6);
        psd_fade(s, 1.0f, 1.5f);
        psd_step(s, PSD_S_PATH_FADE_OUT);
        break;
    case PSD_S_PATH_FADE_OUT:
        if (t < 1.5f) break;
        npc->flag = 1;  /* PatchDemo_Npc03 */
        psd_step(s, PSD_S_PATH_BLACK);
        break;
    case PSD_S_PATH_BLACK:
        if (t < 0.5f) break;
        psd_fade(s, 0.0f, 1.5f);
        psd_step(s, PSD_S_PATH_FADE_IN);
        break;
    case PSD_S_PATH_FADE_IN:
        if (t < 1.5f) break;
        s->skip_enabled = 1;
        psd_step(s, PSD_S_PATH_HOLD);
        break;
    case PSD_S_PATH_HOLD:  /* Delay_46 */
        if (t < 1.0f) break;
        npc->flag = 1;
        psd_open(s, run, 2);
        psd_step(s, PSD_S_PATH_MS2);
        break;
    case PSD_S_PATH_MS2:
        if (!psd_message_ended(s, run)) break;
        psd_walk(s, p, PSD_NOTE_22);
        psd_step(s, PSD_S_PATH_WALK22);
        break;
    case PSD_S_PATH_WALK22:
        if (psd_walk_done(s, p)) psd_step(s, PSD_S_PATH_WAIT);
        break;
    case PSD_S_PATH_WAIT:  /* Delay_8 */
        if (t < 2.5f || p->exchange != EXCHANGE_NONE) break;
        psd_walk(s, p, PSD_NOTE_9);
        psd_step(s, PSD_S_PATH_WALK9);
        break;
    case PSD_S_PATH_WALK9:
        if (!psd_walk_done(s, p) || t < 0.01f) break;
        psd_call_anim(s, PSD_CALL_DEMO_STAY);  /* PlayerDemoAnim_2 */
        psd_open(s, run, 3);
        psd_step(s, PSD_S_PATH_MS3);
        break;
    case PSD_S_PATH_MS3:
        if (run->data && run->current >= 0 && run->data->messages[run->current].id == 3 &&
            run->msg.end_page == run->data->messages[run->current].first)
            npc->flag = 1;  /* EndPage0 */
        if (!psd_message_ended(s, run)) break;
        psd_call_anim(s, PSD_CALL_NEGATIVE);  /* PlayerDemoAnim_1 */
        psd_step(s, PSD_S_PATH_NEGATIVE);
        break;
    case PSD_S_PATH_NEGATIVE:  /* End Anim, Delay .5 */
        if (t < s->call_len[PSD_CC_NEGATIVE] + 0.5f) break;
        psd_walk(s, p, PSD_NOTE_22);
        psd_step(s, PSD_S_PATH_WALK_OUT);
        break;
    case PSD_S_PATH_WALK_OUT:
        if (!psd_walk_done(s, p)) break;
        s->skip_enabled = 0;
        psd_step(s, PSD_S_PATH_END);
        break;
    case PSD_S_PATH_END:  /* Delay_35 */
        if (t < 1.0f) break;
        npc->flag = 1;
        psd_end_demo(s);
        s->path = PSD_PATH_DONE;
        break;
    case PSD_S_SKIP_FADE:
        if (t < 1.0f) break;
        /* black: Spt02Pawn_6 destroyed, PatchDemoNpc03_SetLast */
        for (int i = 0; prison && i < prison->sup.count; i++)
            if (fabsf(prison->sup.pos[i][1] - PSD_SUPPORT_Y) < 64.0f && prison->sup.state[i] == PACK_PLACED)
                prison->sup.state[i] = PACK_GONE;
        psd_npc_set_last(npc, 1, 0);
        s->walk = 0;
        psd_step(s, PSD_S_SKIP_DELAY0);
        break;
    case PSD_S_SKIP_DELAY0:
        if (t < 0.1f) break;
        psd_call_anim(s, PSD_CALL_STAY);  /* PlayerDemoAnim_0 */
        p->y = p->previous_y = PSD_NOTE_4;
        p->vy = 0.0f;
        psd_walk(s, p, PSD_NOTE_22);
        psd_step(s, PSD_S_SKIP_WALK);
        break;
    case PSD_S_SKIP_WALK:
        if (psd_walk_done(s, p)) psd_step(s, PSD_S_SKIP_DELAY);
        break;
    case PSD_S_SKIP_DELAY:
        if (t < 0.4f) break;
        psd_fade(s, 0.0f, 1.0f);
        psd_step(s, PSD_S_SKIP_FADE_IN);
        break;
    case PSD_S_SKIP_FADE_IN:
        if (t < 1.0f) break;
        psd_end_demo(s);
        s->path = PSD_PATH_DONE;
        break;
    }
}

static inline void psd_update_intro(PrisonSanda *s, Player *p, StageDialogueRun *run, AudioMixer *mixer, float dt) {
    PsdNpc *npc = &s->npc[PSD_NPC_FORCED];
    const float t = s->t + PSD_EPS, before = t - dt;
#define PSD_AT(x) (before < (x) && t >= (x))
    switch (s->step) {
    case PSD_S_INTRO:
        if (PSD_AT(1.0f)) {  /* Delay_1 */
            psd_walk(s, p, PSD_NOTE_7);
            psd_camera_in(s, 1, 1.0f);
            psd_fade(s, 1.0f, 1.5f);
        }
        if (t >= 1.0f && s->walk && psd_walk_done(s, p)) psd_call_anim(s, PSD_CALL_DEMO_STAY);  /* PlayerDemoAnim_15 */
        if (PSD_AT(2.5f)) {
            npc->flag = 1;  /* ForcedDemo_Npc03 */
            psd_door(s, mixer, 0, 0);  /* ForcedBattle_Gm38_L bLockClose */
        }
        if (PSD_AT(3.0f)) psd_fade(s, 0.0f, 1.5f);
        if (PSD_AT(4.5f)) s->skip_enabled = 1;
        if (t >= 5.0f) {
            psd_open(s, run, 4);
            psd_step(s, PSD_S_INTRO_MSG);
        }
        break;
    case PSD_S_INTRO_MSG:
        if (s->walk && psd_walk_done(s, p))
            psd_call_anim(s, s->msg == 6 ? PSD_CALL_GUN : PSD_CALL_DEMO_STAY);  /* PlayerDemoAnim_14 / _15 */
        if (!psd_message_ended(s, run)) break;
        if (s->msg == 4) {
            psd_alarm(s, mixer, 1);  /* RedLightOn */
            psd_open(s, run, 5);
            npc->flag = npc->change_lr = 1;
        } else if (s->msg == 5) {
            psd_alarm(s, mixer, 0);  /* RedLightOff */
            psd_open(s, run, 6);
            psd_walk(s, p, PSD_NOTE_21);
        } else {
            psd_camera_out(s, 1.0f);
            psd_start_battle(s, mixer);
        }
        break;
    case PSD_S_SKIP_FADE:
        if (t < 1.0f) break;
        psd_npc_set_last(npc, 1, 0);  /* ForcedDemo_Npc03SetLast */
        p->y = p->previous_y = PSD_NOTE_7;
        p->vy = 0.0f;
        psd_alarm(s, mixer, 0);
        psd_walk(s, p, PSD_NOTE_21);
        psd_step(s, PSD_S_SKIP_WALK);
        break;
    case PSD_S_SKIP_WALK:
        if (!psd_walk_done(s, p)) break;
        psd_call_anim(s, PSD_CALL_DEMO_STAY);  /* PlayerDemoAnim_18 */
        psd_camera_out(s, 0.0f);               /* CamInterp_14 */
        psd_step(s, PSD_S_SKIP_DELAY);
        break;
    case PSD_S_SKIP_DELAY:
        if (t < 0.5f) break;
        psd_fade(s, 0.0f, 1.0f);
        psd_step(s, PSD_S_SKIP_FADE_IN);
        break;
    case PSD_S_SKIP_FADE_IN:
        if (t >= 1.0f) psd_start_battle(s, mixer);
        break;
    }
#undef PSD_AT
}

static inline void psd_update_battle(PrisonSanda *s, Player *p, Enemies *enemies, float dt) {
    s->elapsed += dt;
    s->wait -= dt;
    int first = 0;
    for (int k = 0; k < s->set; k++) first += psd_set_size[k];
    const int end = first + psd_set_size[s->set];
    /* a tracked enemy is gone once its slot died or holds something else (a Zk36's saw reusing it) */
    int alive = 0;
    for (int k = 0; k < s->count; k++) {
        const Enemy *e = &enemies->e[s->slots[k]];
        if (e->alive && e->type == s->slot_type[k]) alive = 1;
        else s->slot_type[k] = -1;
    }
    while (s->next < end && s->wait <= 0.0f) {
        if (!psd_spawn(s, &psd_spawns[s->next], enemies, p)) break;
        alive = 1;
        if (++s->next < end) s->wait += psd_spawns[s->next].delay;  /* from this ActorAdded */
    }
    if (s->next < end || alive) return;
    s->count = 0;
    if (++s->set < PSD_SETS) {
        s->wait = 0.0f;
        return;
    }
    /* GenerateEnemy Out: SeqAct_ForcedBattleTimeClear, SubSeq_ForcedBattleAfterDemo0 */
    s->quick_clear = s->elapsed < PSD_TIME_CLEAR;
    s->room = PSD_ROOM_AFTER;
    psd_step(s, PSD_S_AFTER_DELAY);
}

static inline void psd_update_after(PrisonSanda *s, Player *p, StageDialogueRun *run, AudioMixer *mixer, float dt) {
    PsdNpc *npc = &s->npc[PSD_NPC_AFTER];
    const float t = s->t + PSD_EPS;
    switch (s->step) {
    case PSD_S_AFTER_DELAY:  /* Delay_18 */
        if (t < 1.0f) break;
        psd_fade(s, 1.0f, 1.0f);
        psd_step(s, PSD_S_AFTER_FADE_OUT);
        break;
    case PSD_S_AFTER_FADE_OUT:
        if (t < 1.0f) break;
        p->y = p->previous_y = PSD_NOTE_1;
        p->vy = 0.0f;
        s->npc[PSD_NPC_FORCED].gone = 1;  /* ForcedDemoAfter_Npc03SetFirst */
        npc->flag = 1;
        psd_walk(s, p, PSD_NOTE_8);
        psd_step(s, PSD_S_AFTER_WALK);
        break;
    case PSD_S_AFTER_WALK:
        if (!psd_walk_done(s, p)) break;
        psd_camera_in(s, 2, 0.0f);             /* CamInterp_2 */
        psd_call_anim(s, PSD_CALL_DEMO_STAY);  /* PlayerDemoAnim_7 */
        psd_step(s, PSD_S_AFTER_HOLD);
        break;
    case PSD_S_AFTER_HOLD:  /* Delay_0 */
        if (t < 1.0f) break;
        psd_fade(s, 0.0f, 1.0f);
        psd_step(s, PSD_S_AFTER_FADE_IN);
        break;
    case PSD_S_AFTER_FADE_IN:
        if (t < 1.0f) break;
        psd_door(s, mixer, 1, 1);  /* ForcedBattle_Gm38_R bLockOpen */
        s->skip_enabled = 1;
        psd_step(s, PSD_S_AFTER_PRE);
        break;
    case PSD_S_AFTER_PRE:  /* Delay_17 */
        if (t < 1.0f) break;
        psd_open(s, run, 7);
        s->scene_t = 0.0f;
        psd_step(s, PSD_S_AFTER_MSG);
        break;
    case PSD_S_AFTER_MSG: {
        const float u = s->scene_t + PSD_EPS, b = u - dt;
        const int m = s->msg;
#define PSD_AT(x) (b < (x) && u >= (x))
        if (!s->msg_open) {  /* the delayed steps after MS0010 / MS0012 / MS0013 */
            if (m == 10 && PSD_AT(0.5f)) psd_open(s, run, 11), s->monitor = 2;
            if (m == 12 && PSD_AT(0.5f)) psd_open(s, run, 13), s->monitor = 2;
            if (m == 13 && PSD_AT(0.5f)) npc->flag = 1, s->monitor = 0;
            if (m == 13 && PSD_AT(1.5f)) {  /* Delay_5 */
                psd_open(s, run, 14);
                psd_call_anim(s, PSD_CALL_NEGATIVE);  /* PlayerDemoAnim_3 */
            }
        } else if (m == 11 && PSD_AT(2.0f)) {  /* MS0010's end + .5 + 1.5 */
            psd_monitor_sound(s, mixer);
            s->monitor = 1;
        } else if (m == 11 && PSD_AT(2.5f)) {
            s->monitor = 3;
        }
#undef PSD_AT
        if (!psd_message_ended(s, run)) break;
        switch (s->msg) {
        case 7:
            psd_open(s, run, 8);
            npc->flag = npc->change_lr = 1;
            break;
        case 8:
            psd_open(s, run, 9);
            psd_call_anim(s, PSD_CALL_NEGATIVE);  /* PlayerDemoAnim_5 */
            break;
        case 9:
            psd_open(s, run, 10);
            npc->flag = 1;
            break;
        case 10:
        case 12:
        case 13:
            psd_monitor_sound(s, mixer);
            s->monitor = 1;
            if (s->msg == 10) npc->flag = 1;
            break;
        case 11:
            psd_open(s, run, 12);
            s->monitor = 4;
            break;
        case 14:
            psd_end_demo(s);
            psd_restart4(s, p);  /* SetRestartId04 */
            psd_camera_out(s, 1.0f);
            s->room = PSD_ROOM_DONE;
            break;
        }
        break;
    }
    case PSD_S_SKIP_FADE:
        if (t < 1.0f) break;
        s->monitor = 0;
        psd_call_anim(s, PSD_CALL_DEMO_STAY);  /* PlayerDemoAnim_13 */
        psd_camera_out(s, 0.0f);               /* CamInterp_9 */
        s->walk = 0;
        s->npc[PSD_NPC_FORCED].gone = 1;
        psd_npc_set_last(npc, 0, 1);  /* ForcedDemoAfter_Npc03SetLast: Gm38_L lock-close, Gm38_R lock-open */
        psd_door_set(s, 0, 0);
        psd_door_set(s, 1, 1);
        psd_step(s, PSD_S_SKIP_DELAY);
        break;
    case PSD_S_SKIP_DELAY:  /* Delay_20 */
        if (t < 0.5f) break;
        psd_fade(s, 0.0f, 1.0f);
        psd_step(s, PSD_S_SKIP_FADE_IN);
        break;
    case PSD_S_SKIP_FADE_IN:
        if (t < 1.0f) break;
        psd_end_demo(s);
        psd_restart4(s, p);
        s->room = PSD_ROOM_DONE;
        break;
    }
}

/* SubSeq_GameStart.SubSeq_StartDemo from 'EffectStart PlayerStart': Delays 1 + 1, MS0000; .5 later CamInterp_3 blends
   (2.5 s) to CameraActor_2; MS0000's end fades out (.5), the view returns under black, fades in (.5), MS0001, then
   control. KismetSkip: a 1 s fade out, Sanda's last action, .5, the view back and a 1 s fade in. */
static inline void psd_update_start(PrisonSanda *s, StageDialogueRun *run) {
    const float t = s->t + PSD_EPS;
    switch (s->step) {
    case PSD_S_START_WAIT:
        if (t < 2.0f) break;
        psd_open(s, run, 0);
        psd_step(s, PSD_S_START_MS0);
        break;
    case PSD_S_START_MS0:
        if (!s->cam_kind && t >= 0.5f) psd_camera_in(s, 3, 2.5f);  /* Delay_28, CamInterp_3 + Interp_14 (FOV 45) */
        if (!psd_message_ended(s, run)) break;
        psd_fade(s, 1.0f, 0.5f);  /* NotifyStartFade_32 */
        psd_step(s, PSD_S_START_FADE_OUT);
        break;
    case PSD_S_START_FADE_OUT:
        if (t < 0.5f) break;
        psd_camera_out(s, 0.0f);  /* ReturnBlendTime 0 */
        psd_fade(s, 0.0f, 0.5f);  /* NotifyStartFade_30 */
        psd_step(s, PSD_S_START_FADE_IN);
        break;
    case PSD_S_START_FADE_IN:
        if (t < 0.5f) break;
        psd_open(s, run, 1);
        psd_step(s, PSD_S_START_MS1);
        break;
    case PSD_S_START_MS1:
        if (!psd_message_ended(s, run)) break;
        psd_end_demo(s);  /* Out_Start */
        s->start = PSD_START_DONE;
        break;
    case PSD_S_START_SKIP_FADE:
        if (t < 1.0f) break;
        psd_call_anim(s, PSD_CALL_STAY);                     /* PlayerDemoAnim_0 */
        psd_npc_set_last(&s->npc[PSD_NPC_START], 1, 1);      /* StartDemo_Npc03SetLast */
        psd_step(s, PSD_S_START_SKIP_DELAY);
        break;
    case PSD_S_START_SKIP_DELAY:  /* Delay_14 */
        if (t < 0.5f) break;
        psd_camera_out(s, 0.0f);  /* CamInterp_11 */
        psd_fade(s, 0.0f, 1.0f);  /* NotifyStartFade_35 */
        psd_step(s, PSD_S_START_SKIP_FADE_IN);
        break;
    case PSD_S_START_SKIP_FADE_IN:
        if (t < 1.0f) break;
        psd_end_demo(s);
        s->start = PSD_START_DONE;
        break;
    }
}

/* StageStart.since_player: 'EffectStart PlayerStart' starts SubSeq_StartDemo; call before prison_sanda_update. */
static inline void prison_sanda_stage_start(PrisonSanda *s, float since_player) { s->since_player = since_player; }

static inline int psd_touching(const Player *p, const float *g) {
    return p->dead_time <= 0.0f && !p->hidden && fabsf(p->y - g[0]) < g[2] + 34.0f &&
           fabsf(p->z + 64.0f - g[1]) < g[3] + 64.0f;
}

static inline void prison_sanda_walls(const PrisonSanda *s, const Player *p, Prison *prison) {
    if (!prison) return;
    prison->room_wall_mask = 0;
    for (int k = 0; k < PSD_DOORS; k++) {
        if (s->doors[k].open || s->doors[k].gone) continue;
        if (k == PSD_BOSS_DOOR && fabsf(psd_door_y[k] - p->y) > 4000.0f) continue;
        const float y = psd_door_y[k], z = s->door_floor[k];
        const float wall[4] = {y - 32.0f, z - 16.0f, y + 32.0f, z + 584.0f};
        memcpy(prison->room_walls[k], wall, sizeof(wall));
        prison->room_wall_mask |= 1 << k;
    }
}

/* Call before prison_update (it publishes the closed doors as walls); prison may be NULL (no walls). */
static inline void prison_sanda_update(PrisonSanda *s, Player *p, const Level *level, const CollisionGrid *grid,
                                       Enemies *enemies, Prison *prison, StageDialogueRun *run, AudioMixer *mixer,
                                       float dt) {
    if (!s->ready) psd_init(s, level, grid);
    if (player_has_event(p, PEV_RESPAWN)) {
        /* Sequence_6: <2 replays, 2..3 leaves Sanda in her last pose, >=4 destroys her. */
        const int restart = prison_restart_id(p, level);
        if (prison) prison_retry(prison);
        s->path = restart < 2 ? PSD_PATH_ARMED : PSD_PATH_DONE;
        s->room = restart < 4 ? PSD_ROOM_ARMED : PSD_ROOM_DONE;
        if (restart < 2) {
            psd_close_messages(run, mixer, 2, 3);
            stage_dialogue_rearm(run, mixer, 2);
            stage_dialogue_rearm(run, mixer, 3);
        }
        if (s->room != PSD_ROOM_DONE) {
            s->room = PSD_ROOM_ARMED;
            for (int id = 4; id <= 14; id++) stage_dialogue_rearm(run, mixer, id);
        }
        psd_alarm(s, mixer, 0);
        if (s->start == PSD_START_DEMO) s->start = PSD_START_DONE;
        psd_arm(s);
    }
    for (int k = 0; k < PSD_DOORS; k++) {
        PsdDoor *d = &s->doors[k];
        d->t = fminf(fmaxf(d->t + (d->open ? dt : -dt), 0.0f), s->door_len);
    }
    s->t += dt;
    s->scene_t += dt;
    if (s->start == PSD_START_ARMED && s->since_player >= 0.0f) {
        const int near = fabsf(p->y - psd_npc_pos[PSD_NPC_START][1]) < PSD_START_RANGE;
        s->start = near && s->path == PSD_PATH_ARMED && s->room == PSD_ROOM_ARMED ? PSD_START_DEMO : PSD_START_DONE;
        if (s->start == PSD_START_DEMO) {
            psd_step(s, PSD_S_START_WAIT);
            s->t = s->since_player;
            s->skip_enabled = 1;  /* MN9SeqEventKismetSkip_1 */
        }
    }
    if (s->start == PSD_START_DEMO) {
        psd_update_start(s, run);
    } else if (s->path == PSD_PATH_ARMED && s->room == PSD_ROOM_ARMED && psd_touching(p, psd_path_trigger)) {
        s->path = PSD_PATH_DEMO;  /* Patch_PlayerDemoStart */
        s->npc[PSD_NPC_START].gone = 1;  /* StartDemo_Npc03_Destroy */
        psd_step(s, PSD_S_PATH_DELAY);
    } else if (s->room == PSD_ROOM_ARMED && s->path != PSD_PATH_DEMO && psd_touching(p, psd_room_trigger)) {
        s->room = PSD_ROOM_INTRO;  /* Forced_PlayerDemoStart, PatchDemo_Npc03_Destroy */
        s->npc[PSD_NPC_PATCH].gone = 1;
        s->npc[PSD_NPC_START].gone = 1;
        if (s->path == PSD_PATH_ARMED) s->path = PSD_PATH_DONE;  /* Trigger_2 destroyed */
        psd_step(s, PSD_S_INTRO);
    }
    if (s->path == PSD_PATH_DEMO) psd_update_path(s, p, prison, run);
    else if (s->room == PSD_ROOM_INTRO) psd_update_intro(s, p, run, mixer, dt);
    else if (s->room == PSD_ROOM_BATTLE) psd_update_battle(s, p, enemies, dt);
    else if (s->room == PSD_ROOM_AFTER) psd_update_after(s, p, run, mixer, dt);
    for (int k = 0; k < PSD_NPCS; k++) psd_npc_update(&s->npc[k], dt);
    s->call_t += dt;
    s->fade += fmaxf(-s->fade_rate * dt, fminf(s->fade_rate * dt, s->fade_to - s->fade));
    if (s->cam_kind) {
        s->cam_t += dt;
        if (s->dolly_t >= 0.0f) s->dolly_t += dt;
        if (!s->cam_in && s->cam_t >= s->cam_blend) s->cam_kind = 0;
    }
    int keyboard = 0;
    for (int k = 0; k < PSD_NPCS; k++) keyboard |= s->npc[k].keyboard && psd_npc_visible(&s->npc[k]);
    if (keyboard != s->keyboard_playing) {
        s->keyboard_playing = keyboard;
        if (mixer && s->cue_keyboard >= 0) {
            if (keyboard) audio_play_bank_cue(mixer, s->cue_keyboard, 1.0f);
            else audio_stop_cue(mixer, AUDIO_BANK_CUE + s->cue_keyboard);
        }
    }
    prison_sanda_walls(s, p, prison);
}

/* The room monitor (Map08_CallStage04 MN9StaticMeshActor_13): the importer baked one texture per TextureNum, the
   first flagged LEVEL_TEXTURE_FRAMES; this points the monitor's batches at the current one. */
#define PSD_MONITOR_FRAMES 5
static inline void prison_sanda_monitor(PrisonSanda *s, Level *level) {
    if (s->monitor_first == -1) {
        s->monitor_first = -2;
        for (uint32_t t = 0; t + PSD_MONITOR_FRAMES <= level->texture_count; t++)
            if (level->textures[t].flags & LEVEL_TEXTURE_FRAMES) {
                s->monitor_first = (int)t;
                break;
            }
    }
    if (s->monitor_first < 0 || s->monitor_shown == s->monitor) return;
    s->monitor_shown = s->monitor;
    for (uint32_t i = 0; i < level->batch_count; i++) {
        LevelBatch *b = &level->batches[i];
        if (b->diffuse >= s->monitor_first && b->diffuse < s->monitor_first + PSD_MONITOR_FRAMES)
            b->diffuse = s->monitor_first + s->monitor;
    }
}

/* K9's start / end scenes (src/boss_bs11.h, Map08_CallStage06b Kismet): MN9Gm38Pawn_3, BsDemo_Npc03 and Call's
   PlayerDemoAnim from the boss's BS11_DEMO_* outputs; call after the boss update. */
static inline void prison_sanda_boss(PrisonSanda *s, Bs11Data *d, AudioMixer *mixer) {
    const unsigned ev = d->demo_events;
    d->demo_events = 0;
    if (!ev) return;
    PsdNpc *npc = &s->npc[PSD_NPC_BOSS];
    if (ev & BS11_DEMO_DOOR_OPEN) psd_door(s, mixer, PSD_BOSS_DOOR, 1);  /* bOpen 1 */
    if (ev & BS11_DEMO_DOOR_CLOSE) psd_door(s, mixer, PSD_BOSS_DOOR, 0);
    if (ev & BS11_DEMO_DOOR_GONE) s->doors[PSD_BOSS_DOOR].gone = 1;
    if (ev & (BS11_DEMO_SANDA_WIN | BS11_DEMO_SANDA_AFTER)) {
        /* SeqAct_ActorFactoryArchetype at BsDemo_Npc03 (its rotation), the old one destroyed; bKismetNextFlag set */
        const int facing = npc->facing;
        if (ev & BS11_DEMO_SANDA_AFTER) psd_npc_init(npc, psd_table_bs_after, 1, npc->floor);
        else psd_npc_init(npc, psd_table_bs_win, 2, npc->floor);
        npc->facing = facing;
        npc->flag = 1;
    } else if (ev & BS11_DEMO_SANDA_NEXT) npc->flag = 1;
    if (ev & BS11_DEMO_SANDA_LAST) psd_npc_set_last(npc, 1, 0);
    if (ev & BS11_DEMO_CALL) {
        if (d->call_anim < 0) s->call_anim = PSD_CALL_NONE;
        else psd_call_anim(s, d->call_anim == BS11_CALL_STAY ? PSD_CALL_STAY
                                : d->call_anim == BS11_CALL_GUN ? PSD_CALL_GUN : PSD_CALL_DEMO_STAY);
    }
}

/* The view: a camera actor blended in / out (VTBlend_EaseInOut). Returns the horizontal focal length. */
static inline float psd_ease(float a) {
    a = fminf(fmaxf(a, 0.0f), 1.0f);
    return a < 0.5f ? 2.0f * a * a : 1.0f - 2.0f * (1.0f - a) * (1.0f - a);
}

static inline float prison_sanda_camera(const PrisonSanda *s, Camera *camera) {
    if (!s->cam_kind) return VIEW_SX;
    const float a = s->cam_blend > 0.0f ? psd_ease(s->cam_t / s->cam_blend) : 1.0f;
    const float w = s->cam_in ? a : 1.0f - a;
    if (w <= 0.0f) return VIEW_SX;
    float target[3];
    memcpy(target, s->cam_kind == 1 ? psd_camera1 : s->cam_kind == 3 ? psd_camera2 : psd_camera0, sizeof(target));
    if (s->cam_kind == 1) {  /* Interp_15: CurveAutoClamped / CurveAuto keys with zero tangents */
        float k = (s->dolly_t - PSD_DOLLY_KEY0) / (PSD_DOLLY_KEY1 - PSD_DOLLY_KEY0);
        k = fminf(fmaxf(k, 0.0f), 1.0f);
        k = k * k * (3.0f - 2.0f * k);
        for (int i = 0; i < 3; i++) target[i] += psd_dolly[i] * k;
    }
    for (int i = 0; i < 3; i++) camera->pos[i] += (target[i] - camera->pos[i]) * w;
    camera->yaw += ((s->cam_kind == 3 ? PSD_CAMERA2_YAW : 0.0f) - camera->yaw) * w;
    camera->pitch -= camera->pitch * w;
    return VIEW_SX + (PSD_CAMERA_SX - VIEW_SX) * w;
}

static inline float prison_sanda_fade(const PrisonSanda *s) { return s->fade; }

/* RedLightOn's eff_lamp_event emitters. */
static inline void prison_sanda_effects(PrisonSanda *s, EffectWorld *fx, const EffectLibrary *lib) {
    if (s->lamps_on && s->sys_lamp < 0 && lib) s->sys_lamp = effects_find(lib, "eff_lamp_event");
    for (int k = 0; k < PSD_LAMPS; k++) {
        if (s->lamp_fx[k] >= 0 && !fx_alive(fx, s->lamp_fx[k])) s->lamp_fx[k] = -1;  /* the world was reset */
        const int on = s->lamps_on && s->sys_lamp >= 0;
        if (on && s->lamp_fx[k] < 0) s->lamp_fx[k] = fx_spawn(fx, s->sys_lamp, psd_lamps[k]);
        else if (!on && s->lamp_fx[k] >= 0) {
            fx_kill(fx, s->lamp_fx[k]);
            s->lamp_fx[k] = -1;
        }
    }
}

/* Door draw slot k (Gm38 model); 0 = nothing to draw. */
static inline int prison_sanda_door_pose(const PrisonSanda *s, float camera_y, int k, float *time, float model[12]) {
    int found = 0;
    for (int d = 0; d < PSD_DOORS; d++) {
        if (s->doors[d].gone || fabsf(psd_door_y[d] - camera_y) > PSD_RANGE || found++ != k) continue;
        *time = fminf(s->doors[d].t, s->door_len - 1e-4f);
        const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0.0f, psd_door_y[d], s->door_floor[d]};
        memcpy(model, m, sizeof(m));
        return 1;
    }
    return 0;
}

/* Sanda (the visible Npc03 nearest the camera): layers in sanda.bin clips; facing left mirrors Y (draw with the
   cull mode flipped). */
static inline int prison_sanda_npc_pose(const PrisonSanda *s, float camera_y, AnimLayer *from, AnimLayer *to,
                                        float *blend, float model[12]) {
    int best = -1;
    for (int k = 0; k < PSD_NPCS; k++)
        if (psd_npc_visible(&s->npc[k]) && fabsf(psd_npc_pos[k][1] - camera_y) < PSD_RANGE &&
            (best < 0 || fabsf(psd_npc_pos[k][1] - camera_y) < fabsf(psd_npc_pos[best][1] - camera_y))) best = k;
    if (best < 0) return 0;
    const PsdNpc *n = &s->npc[best];
    if (s->npc_clip[n->to.clip] < 0) return 0;
    *to = (AnimLayer){s->npc_clip[n->to.clip], n->to.time, n->to.loop};
    *from = (AnimLayer){s->npc_clip[n->from.clip], n->from.time, n->from.loop};
    *blend = from->clip >= 0 ? n->blend : 1.0f;
    const float m[12] = {1, 0, 0, 0, (float)n->facing, 0, 0, 0, 1, psd_npc_pos[best][0], psd_npc_pos[best][1], n->floor};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* Call's PlayerDemoAnim (bDemoAnimState switches the full body, 0.1 s). */
static inline int prison_sanda_call_pose(const PrisonSanda *s, const Player *p, AnimLayer *from, AnimLayer *to,
                                         float *blend) {
    if (s->call_anim == PSD_CALL_NONE) return 0;
    *to = psd_call_layer(s, s->call_anim, s->call_t);
    if (to->clip < 0) return 0;
    if (s->call_from_valid && s->call_from.clip >= 0) {
        *from = s->call_from;
        from->time += s->call_t;
    } else *from = p->to;
    *blend = fminf(1.0f, s->call_t / PSD_CALL_BLEND);
    return 1;
}

static inline int prison_sanda_take_reward(PrisonSanda *s) {
    const int reward = s->quick_clear;
    s->quick_clear = 0;
    return reward;
}

#endif
