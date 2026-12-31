#ifndef MN9_FACTORY_BS12_H
#define MN9_FACTORY_BS12_H
/* The Robot Factory's boss (Map14_Factory_page10): MN9Bs12Pawn, the management system tower at Note_21, and the
   guardians it builds (MN9Bs12GroundWork with its MN9Bs12Waist / Body / Head / L_Arm / R_Arm, one rig in bs12g.bin).
   - BossBattleDemo_Begin (MN9HostPlayerTrigger_0, the stage goal box): the boss door MN9Gm38Pawn_3 opens, Beck walks
     to Note_31, the door closes, NotifyStartFade to black; Dr. White at Note_20, CameraActor_5, Beck at Note_31,
     fade in with SeqAct_Interp_1 (InterpData_5: the camera moves to CameraActor_4 over 1 s, Boss_Boot at 3 s) ->
     BossNotifyState 1: BossAppearing creates the guardian (falls from Location + GuardianSpawnLocation; alarm,
     window warning); bLandingGuardian (LandingMotionTime after it lands) -> BossAppearingAfter: entry pose 2,
     Sleep .5, state 2 -> MS0018, MS0019 -> state 4: BossStartBattle (entry 3, Sleep .5, entry 4, state 5) -> the
     card (BossApp zoom, CameraActor_4 + InterpData_3, BossEncounter12 5 s, white fade) -> SetBossReady (Beck at
     Note_3, Dr. White gone, state 6: EntryEnd) -> fade in -> state 7: StateVSGuardian, BGM_BOSS.
   - The guardian (port of MN9Bs12GroundWork's states, Normal difficulty): StateStay (Sleep StayTime) picks an attack
     (SelectAttackType: AttackTable 1 1 2 = rocket punch, rocket punch, swing down; rush once the tower is at 75%
     and its head lost half its life, the cluster missiles at 50% (bForceClusterTrigger once), recast 25 s), each
     with its belt (MN9MoveFloorVolume MoveSpeedTbl 150 / 300 / 350 / 550) and caterpillar moves. MN9Bs12Head
     (Health = WeakenThreshold 160) takes damage outside StateDefault / the cluster states; its resorption breaks
     the guardian down (StateDamage, the parts explode, StateCanotActive: the ground work stays as a platform).
   - StateNextGuardianCreate: StartOpen (OpenStart, window warning, alarm, SetDamageInfo(false): the tower's
     WeakenThreshold 100 fills, its resorption takes the weakened health), GuardianBreakDownTime later the ground work
     goes; once the ReCreate program (Bs12Recreate: the next guardian assembled in the background) is done
     StartClose and CreateGuardian(true) (stops at FallHeraldHeight 1 s).
   - Health 0: BossBeforeDying (SetGameSpeed .2 for .5 s, the guardian destroyed) -> BossBattleEndScene (the kill
     room, EffectClear, result) -> BossBattleDemo_End (Dr. White, CameraActor_6, MS0020). */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "crate.h"
#include "particles.h"
#include "player.h"
#include "boss_rates.h"
#include "stage_dialogue.h"
#include "tutorial_boss.h"
#include "viewer.h"

#define BS12_Y 58230.0f               /* Note_21 */
#define BS12_Z 1120.0f
#define BS12_RADIUS 320.0f            /* CollisionCylinder r320 h60 */
#define BS12_HALF 60.0f
#define BS12_MESH_Z (-320.0f)         /* MySkeletalMeshComponent Translation, Scale3D 1.2 */
#define BS12_MESH_SCALE 1.2f
#define BS12_HEALTH 600
#define BS12_WEAKEN 100.0f
#define BS12_HEAL_WEAKEN 20.0f
#define BS12_WEAKEN_WAIT 3.0f
#define BS12_ABSORB_RADIUS 200.0f
#define BS12_DAMAGE_WINDOW 0.5f       /* DamageWindowTime */
#define BS12_BREAKDOWN_TIME 10.0f     /* GuardianBreakDownTime */
#define BS12_SPAWN_DY (-510.0f)       /* GuardianSpawnLocation (48, -510, 650) */
#define BS12_SPAWN_DZ 650.0f
#define BS12_FALL_HERALD_DZ 400.0f    /* FallHeraldHeight = Location.Z + 400 */
#define BS12_GRAVITY 1800.0f
#define BS12_ENTRY_SPEED 500.0f       /* EntryMoveAccel / MaxEntryMoveSpeed */
#define BS12_LANDING_TIME 1.05f       /* LandingMotionTime */
#define BS12_DYING_SPEED 0.2f
#define BS12_DYING_TIME 0.5f
#define BS12G_RADIUS 290.0f           /* MN9Bs12GroundWork CollisionCylinder r290 h20 */
#define BS12G_HALF 20.0f
#define BS12G_X 118.0f                /* Location.X 48 + mesh Translation 70 */
#define BS12G_SCALE 0.8f              /* DrawScale */
#define BS12G_PLATFORM 160.0f         /* port: the broken ground work's deck (West_Parts socket * DrawScale) */
#define BS12G_RAIL_TOP 300.0f         /* Bs12_Body1's raised frame, after DrawScale and mesh offset */
#define BS12G_BONES 96
#define BS12_HEAD_HEALTH 160          /* MN9Bs12Head Health = WeakenThreshold */
#define BS12_HEAD_HEAL 32.0f          /* Bs12_Guardian_Head HealWeakenValue */
#define BS12_HEAD_DAMAGE 4            /* MN9Bs12Head.MyHitAttack */
#define BS12_PART_DAMAGE 1            /* MN9HitInfo_Attack default (body, arms) */
#define BS12_SWING_DAMAGE 4           /* MN9Shell_Bs12SwingDownImpact r400 h200 */
#define BS12_MISSILE_DAMAGE 2         /* MN9Shell_Bs12ClusterMissileChild / BombBlast */
#define BS12_BLAST_RADIUS 100.0f
#define BS12_STAY_TIME 0.6f
#define BS12_AFTER_ATTACK 0.8f        /* AfterRocketPunch / SwingDown / ClusterMissile StayTime */
#define BS12_RUSH_HERALD 1.6f
#define BS12_RUSH_ACCEL 800.0f
#define BS12_RUSH_SPEED 1000.0f
#define BS12_RUSH_ATTEMPTS 3
#define BS12_RUSH_RANGE (290.0f + 130.0f + 64.0f)  /* CollisionRadius + CheckRushRange + PlayerWidth */
#define BS12_BACK_ACCEL 200.0f
#define BS12_BACK_SPEED 250.0f
#define BS12_CLUSTER_RECAST 25.0f
#define BS12_FIRE_SPAN 0.8f           /* FireClusterSpan */
#define BS12_ARM_LENGTH 355.0f        /* ArmLenForCheck */
#define BS12_ARM_RADIUS 50.0f
#define BS12_ARM_MOVE 900.0f          /* MoveRocketPunchAccel / Max */
#define BS12_ARM_SWING_MOVE 700.0f
#define BS12_ARM_SWING_ATTACK 4000.0f
#define BS12_ARM_SWING_HERALD 0.8f
#define BS12_ARM_AIM 800.0f
#define BS12_ARM_R_ATTACK 4000.0f
#define BS12_ARM_L_ATTACK 1500.0f
#define BS12_ARM_HERALD 0.2f          /* RocketPunchAttackHeraldTime / StartAimingRArmTime */
#define BS12_ARM_LANDING 0.5f
#define BS12_SHAKE 0.5f
#define BS12_MISSILES 24
#define BS12_FALL_HEIGHT 1000.0f      /* SpawnFallMissileHeight */
#define BS12_FALL_RANGE 100.0f        /* FallMissileSetRange */
#define BS12_FALL_SPAN 2.5f           /* FallMissileSpanShort / Long */
#define BS12_FIRE_STEP (1.5f / 7.0f)
#define BS12_CLUSTER_SHORT 3          /* MaxFireNumClusterShort */
#define BS12_CLUSTER_LONG 5           /* MaxFireNumCluster */
#define BS12_CLUSTER_RISE 800.0f      /* MN9Shell_Bs12ClusterMissile MaxHeight */
#define BS12_CHILD_GRAVITY (1800.0f * 0.7f)
#define BS12_CHILD_HALF 48.0f         /* CollisionCylinder r25 h48 */
#define BS12_CHILD_RADIUS 25.0f
#define BS12_CARD_SHOT_Z 1.0f
#define BS12_CARD_ZOOM .394338f       /* InterpData_3 (InterpLength .3943380117416382), as BOSS_CARD_ZOOM */
#define BS12_CARD_HOLD 5.0f           /* Delay_15 after ShowBossBackground */
#define BS12_CARD_FADE .5f            /* each white fade */
#define BS12_FADE 1.0f                /* NotifyStartFade */
#define BS12_INTRO_INTERP 4.5311689f  /* InterpData_5 */
#define BS12_INTRO_BOOT 3.0f          /* its Boss_Boot event */
#define BS12_DOOR_HALF_Y 64.4f        /* Gm38_TypeStandard, as factory.h */
#define BS12_DOOR_Z0 -9.0f
#define BS12_DOOR_Z1 573.0f
#define BS12_DOOR_Y 55985.0f          /* MN9Gm38Pawn_3 */
#define BS12_DOOR_Z 1785.0f
#define BS12_WALK_Y 56617.40f         /* Note_31 */
#define BS12_BECK_Y 56452.18f         /* Note_3 */
#define BS12_WHITE_Y 56380.30f        /* Note_20 */
#define BS12_END_BECK_Y 57196.41f     /* Note_4 */
#define BS12_END_WHITE_Y 57346.41f    /* Note_28 */

enum { BS12_IDLE, BS12_INTRO, BS12_FIGHT, BS12_DYING, BS12_DONE };
/* BossBattleDemo_Begin, port steps */
enum { BS12S_DOOR, BS12S_WALK, BS12S_BLACK, BS12S_SCENE, BS12S_CARD, BS12S_READY };
/* The guardian's states (MN9Bs12GroundWork) */
enum { BS12G_NONE, BS12G_FALL, BS12G_FALL_STOP, BS12G_LAND, BS12G_ENTRY, BS12G_STAY, BS12G_RUSH, BS12G_PUNCH,
       BS12G_SWING, BS12G_CLUSTER, BS12G_AFTER, BS12G_DAMAGE, BS12G_BROKEN, BS12G_ARM_RECOVER };
/* Arm phases (MN9Bs12ArmBase) */
enum { BS12A_ATTACHED, BS12A_TO_POINT, BS12A_WAIT, BS12A_HERALD, BS12A_ATTACK, BS12A_LANDED, BS12A_BACK,
       BS12A_SWING_UP, BS12A_SWING_DOWN, BS12A_RETURN_UP, BS12A_RETURN_DOWN, BS12A_AIM, BS12A_HOME, BS12A_BLOWN };
/* Merged guardian clips (bs12g.bin: every part's clip under G_<suffix>) */
enum { GC_STAY, GC_DAMAGE, GC_DAMAGE_RETURN, GC_MOVE_BACK, GC_MOVE_BACK_END, GC_MOVE_BACK_START, GC_MOVE_FRONT,
       GC_MOVE_FRONT_END, GC_MOVE_FRONT_START, GC_RUSH_HERALD, GC_RUSH_HERALD_START, GC_RUSH_MOVE, GC_RUSH_MOVE_END,
       GC_RUSH_MOVE_START, GC_RUSH_MOVE_HERALD, GC_MISSILE, GC_MISSILE_HERALD, GC_MISSILE_RETURN, GC_SD_ATTACH,
       GC_SD_ATTACH_HERALD, GC_SD_REMOVE, GC_SD_REMOVE_END, GC_SD_REMOVE_HERALD, GC_RP_ATTACH_BACK,
       GC_RP_ATTACH_BACK_HERALD, GC_RP_ATTACH_FRONT, GC_RP_ATTACH_FRONT_HERALD, GC_RP_REMOVE_BACK,
       GC_RP_REMOVE_BACK_HERALD, GC_RP_REMOVE_FRONT, GC_RP_REMOVE_FRONT_HERALD, GC_APPEAR_POSE,
       GC_APPEAR_POSE_HERALD, GC_APPEAR_STAY, GC_LANDING, GC_FRONT_END, GC_FRONT_HERALD, GC_FRONT_MOVE,
       GC_SDA_FALL, GC_SDA_HERALD, GC_SDA_LANDING, GC_BACK_END, GC_BACK_HERALD, GC_BACK_MOVE, GC_COUNT };
/* Part bone flags (bs12g.bin branch flags) */
enum { BS12P_WAIST = 1, BS12P_BODY = 2, BS12P_HEAD = 4, BS12P_LARM = 8, BS12P_RARM = 16 };
/* Effects (stages/factory/effects.bin; the global ones) */
enum { BS12F_WINDOW, BS12F_WARNING, BS12F_WINDOW_DAMAGE, BS12F_DASH, BS12F_STOPPAGE, BS12F_STAMP, BS12F_BREAK_LEG,
       BS12F_BREAK_BUST, BS12F_BREAK_ARM, BS12F_MUZZLE, BS12F_KNOCK, BS12F_IMPACT, BS12F_JET, BS12F_LIGHT,
       BS12F_LIGHT_DAMAGE, BS12F_SMOKE, BS12F_MISSILE_BREAK, BS12F_EXPLODE, BS12F_WEAK, BS12F_ABSORB, BS12F_COUNT };
#ifndef NDEBUG
enum { BS12_FX_RISING, BS12_FX_FALLING, BS12_FX_BLAST, BS12_FX_BREAK, BS12_FX_PROBES };
#endif
/* One-shot sounds (factory_bs12_sounds) */
enum { BS12E_LAND = 1u << 0, BS12E_TACKLE = 1u << 1, BS12E_TACKLE2 = 1u << 2, BS12E_WALL = 1u << 3,
       BS12E_ARM_UP = 1u << 4, BS12E_ARM_DOWN = 1u << 5, BS12E_ARM_BOTH_UP = 1u << 6, BS12E_DOCKING = 1u << 7,
       BS12E_ARM_ATTACK = 1u << 8, BS12E_ARM_HERALD = 1u << 9, BS12E_ARM_SHOCK = 1u << 10, BS12E_ARM_WALL = 1u << 11,
       BS12E_ARM_BACK = 1u << 12, BS12E_MISSILE_OPEN = 1u << 13, BS12E_MISSILE_SHOT = 1u << 14,
       BS12E_MISSILE_CLOSE = 1u << 15, BS12E_DISAPPEAR = 1u << 16, BS12E_SHUTTER_OPEN = 1u << 17,
       BS12E_SHUTTER_CLOSE = 1u << 18, BS12E_HIT = 1u << 19, BS12E_ABSORB = 1u << 20, BS12E_BOMB = 1u << 21,
       BS12E_WHITE = 1u << 22, BS12E_DOOR_MOVE = 1u << 23, BS12E_DOOR_CLOSE = 1u << 24, BS12E_ARM_OPEN = 1u << 25 };
/* Looping sounds */
enum { BS12L_ALARM, BS12L_SPARK, BS12L_ELECTRIC, BS12L_MOVE_SLOW, BS12L_MOVE_FAST, BS12L_BELT_SLOW, BS12L_BELT_NORMAL,
       BS12L_BELT_FAST, BS12L_ARM, BS12L_COUNT };
enum { BS12_FINE_RUSH = 1, BS12_FINE_ARM = 2, BS12_FINE_MISSILES = 4 };

typedef struct {
    int phase, vertical, hit;
    float t, pos[3], speed, dir[3], target[3], home[3];
    float angle;         /* the fist's turn about the mesh X axis (0 forward, -pi/2 down: CheckPointRotation) */
    int clip;            /* GC_* overlay on its bones, -1 = the body's clip */
    float clip_t;
    int jet[3];          /* VernierEffect handles */
} Bs12Arm;

typedef struct {
    int state, seq, alive, parts;   /* parts: BS12P_* still standing */
    float t, seq_t, y, z, vz, speed, base_y;
    int fall_stop, landed;
    int clip, prev_clip;
    float clip_t, prev_t, blend;
    int head_health, absorb_retreat, damage_combo;
    float weaken, weak_t, recover_t, invincible;
    int can_rush, can_cluster, attack, last_attack[2];
    int punch_pass, rush_left;
    float damage_light;
    Bs12Arm arm[2];      /* 0 L_Arm (front), 1 R_Arm (back) */
    int cluster_phase, cluster_left, cluster_next;  /* next: 0 Span, 1 Span2, 2 the end */
    float cluster_t, cluster_recast;
    int fired, missiles_broken;
    int fx_dash, fx_stoppage, fx_light[2], fx_weak;
} Bs12Guardian;

typedef struct {
    int kind;            /* 0 none, 1 rising, 2 falling, 3 delayed blast */
    float y, z, vz, top, terminal, collide_z, age;
    int fx;
} Bs12Missile;

/* MN9Bs12Pawn's ReCreate program in the background (UpdateReCreateProgram, MN9Bs12ReCreate*: PHYS_Flying, DrawScale
   .8, MoveAccel = MaxMoveSpeed = 1000). Phase 0: the ground work spawns at Location + ReCreateGuardianSpawnLocation
   moved back by Location.Y - LeftLimit and drives 1500 to the right (StateMoveRight); 2: CreateWaistParts: the waist
   (its two MN9Bs12ReCreateRobotArms holding L_ / R_WestJoint) spawns 600 above where the ground work spawned, flies
   right to its West_Parts socket (0.3 speed in the last 200) and down (0.05 in the last 40); on landing both shake
   (Shake = Unite), the arms let go and rise 1200 (StateMoveUp); 5: CreateBodyParts: the body with the head (its two
   arms on L_ / R_HeadJoint) and the arms, the same way onto UpperBody; 6: the ground work Sleeps LastMoveUpWaittime
   .8 and rises 1500 (x2.5 after the first 200); 7: destroyed, bFinReCreateProgram. Bs12's own two robot arms
   (CreateRobotArm, 700 / 900 back from the spawn point, 600 up) move 1500 left while it runs (StateMoveLeft,
   1.2 x speed) and back right with StateVSGuardian. */
#define BS12R_X 1750.0f               /* ReCreateGuardianSpawnLocation (1750, -800, -250) */
#define BS12R_DY (-800.0f)
#define BS12R_DZ (-250.0f)
#define BS12R_HALF 50.0f              /* MN9Bs12ReCreateGroundWork CollisionCylinder h50, MOP_Bottom */
#define BS12R_TRAVEL 1500.0f
#define BS12R_PART_DZ 600.0f
#define BS12R_SPEED 1000.0f
#define BS12R_ARM_RISE 1200.0f
#define BS12R_RISE 1500.0f
#define BS12R_UP_WAIT 0.8f
#define BS12R_UNITE 0.283f            /* Bs12*_Unite */
#define BS12R_ROOM_ARMS 2
enum { BS12R_IDLE, BS12R_GROUND, BS12R_WAIST, BS12R_BODY, BS12R_UP, BS12R_DONE };
enum { BS12R_PART_RIGHT, BS12R_PART_DOWN, BS12R_PART_LANDED };

typedef struct {
    int phase, sub, slow, parts;      /* parts: BS12P_* spawned */
    float t, y, z, v, spawn_y, end;   /* the ground work (end: MoveEndY, then its MoveUp end) */
    float part[2], part_v, target[2]; /* the flying part (y z) and its socket */
    float waist_off[2], body_off[2];  /* world offsets from their sockets */
    float unite_t;                    /* < 0: no Shake */
    int arms_free;                    /* the waist's arms: 0 holding, 1 rising, 2 gone */
    float arm_rise, arm_v, arm_end;
    float room_y[BS12R_ROOM_ARMS], room_v[BS12R_ROOM_ARMS];
    int room_left, room_moved;
    float room_t, grip_t, free_t;     /* since the room arms' last move, the part's spawn, the waist arms' release */
    float skin[BS12G_BONES][12], model[12];
    float sockets[2][3];              /* West_Parts, UpperBody */
    float joints[4][3];               /* L_ / R_WestJoint, L_ / R_HeadJoint */
} Bs12Recreate;

typedef struct {
    int loaded, step, scene, notify;
    float t, scene_t, interp_t, card_t;
    int card_frame;
    /* MN9Bs12Pawn */
    int health, open, shielded;
    float weaken, weak_t, recover_t, invincible, open_t, damage_t, break_t;
    int damage_combo;
    int clip;            /* Bs12BG clips: 0 Stay, 1 OpenStart, 2 Open, 3 OpenEnd, 4 Damage */
    float clip_t;
    int force_cluster, force_cluster_done, table;
    int thin_missile_exhaust;
    int absorb_level;
    unsigned fine_play_seen, fine_play_pending;
    float absorb_pos[3];
    Bs12Guardian g;
    Bs12Recreate rc;
    Bs12Missile missiles[BS12_MISSILES];
    float shockwave_y[2], shockwave_time[2];
#ifndef NDEBUG
    unsigned missile_fx_attempts[BS12_FX_PROBES], missile_fx_allocated[BS12_FX_PROBES];
#endif
    int belt, belt_dir;  /* MFSL level 0..3, 4 stop; +1 / -1 */
    int caterpillar;
    float floor, left, right, ceiling;
    int belt_floor;      /* level move_floors index */
    float door_t, door_floor;
    int door_open;
    float black, white, shake, shake_amp;
    int shake_kind;
    int white_visible, beck_teleport, finish_due, music, dialogue, hud_hidden;
    int debug_attack;    /* -1, or the attack type every StateStay picks (captures / tests) */
    float dying_t, epilogue_t;
    unsigned events, loops, playing;
    unsigned random;
    /* bound data */
    const Character *model;
    int bone_count, clips[GC_COUNT], arm_root[2], base_clip, unite_clip;
    float unite_len;
    float clip_len[GC_COUNT], arm_bind[2][3], arm_reach[2], tower_len[5], gm38_len;
    int fx_id[BS12F_COUNT];
    int fx_window, fx_warning, fx_window_damage;
    float skin[BS12G_BONES][12], g_model[12];
    float wreck_surfaces[3][4];
    float sockets[9][3]; /* Head, H_light, L_Missile, R_Missile, West_Parts, UpperBody, L_lidht, Center, M_Bumper */
    float arm_box[2][4], head_box[4];
} FactoryBs12;

static const char *const bs12_clip_names[GC_COUNT] = {
    "G_Stay", "G_Damage", "G_DamageReturn", "G_MoveBack", "G_MoveBackEnd", "G_MoveBackStart", "G_MoveFront",
    "G_MoveFrontEnd", "G_MoveFrontStart", "G_RushHerald", "G_RushHeraldStart", "G_RushMove", "G_RushMoveEnd",
    "G_RushMoveStart", "G_RushMoveHerald", "G_Missile", "G_MissileHerald", "G_MissileReturn", "G_SwingDownAttachArm",
    "G_SwingDownAttachArmHerald", "G_SwingDownRemoveArm", "G_SwingDownRemoveArmEnd", "G_SwingDownRemoveArmHerald",
    "G_RPunchAttachBack", "G_RPunchAttachBackHerald", "G_RPunchAttachFront", "G_RPunchAttachFrontHerald",
    "G_RPunchRemoveBack", "G_RPunchRemoveBackHerald", "G_RPunchRemoveFront", "G_RPunchRemoveFrontHerald",
    "G_AppearancePose", "G_AppearancePoseHerald", "G_AppearanceStay", "G_Landing", "G_RPunchAttackFrontEnd",
    "G_RPunchAttackFrontHerald", "G_RPunchAttackFrontMove", "G_SwingDownAttackFall", "G_SwingDownAttackHerald",
    "G_SwingDownAttackLanding", "G_RPunchAttackBackEnd", "G_RPunchAttackBackHerald", "G_RPunchAttackBackMove"};
static const float bs12_clip_defaults[GC_COUNT] = {
    3.317f, .6f, 1.05f, 1.65f, .55f, .367f, 1.65f, .483f, .333f, .483f, 1.233f, 1.65f, .6f, .15f, .183f, .5f, 1.15f,
    1.9f, .983f, .583f, .283f, .483f, .583f, .983f, .583f, 1.05f, .45f, .867f, .583f, .883f, .417f, .65f, .483f,
    2.983f, 1.1f, .25f, .017f, .017f, .017f, .017f, .25f, .25f, .017f, .017f};
static const char *const bs12_tower_clips[5] = {"Bs12BG_Stay", "Bs12BG_OpenStart", "Bs12BG_Open", "Bs12BG_OpenEnd",
                                                "Bs12BG_Damage"};
static const char *const bs12_socket_names[9] = {"Head", "H_light", "L_Missile", "R_Missile", "West_Parts",
                                                 "UpperBody", "L_lidht", "Center", "M_Bumper"};
/* MN9MoveFloorVolume.MoveSpeedTbl */
static const float bs12_belt_speeds[4] = {150.0f, 300.0f, 350.0f, 550.0f};
/* CreateRobotArm: x y z (RightLimit = y, LeftLimit = y - 1500). */
static const float bs12r_room_arms[BS12R_ROOM_ARMS][3] = {
    {BS12R_X - 200.0f, BS12_Y + BS12R_DY - 700.0f, BS12_Z + BS12R_DZ + 600.0f},
    {BS12R_X + 200.0f, BS12_Y + BS12R_DY - 900.0f, BS12_Z + BS12R_DZ + 600.0f}};

static inline float bs12_rand(FactoryBs12 *b) {
    b->random = b->random * 1664525u + 1013904223u;
    return (float)((b->random >> 8) & 0xffff) / 65536.0f;
}

static inline void bs12_xform(const float m[12], const float v[3], float out[3]) {
    for (int i = 0; i < 3; i++) out[i] = v[0] * m[i] + v[1] * m[3 + i] + v[2] * m[6 + i] + m[9 + i];
}

/* The bind-pose position of a bone (mesh space) from its inverse bind matrix. */
static inline void bs12_bind_position(const float inv[12], float out[3]) {
    const float *r = inv;
    const float det = r[0] * (r[4] * r[8] - r[5] * r[7]) - r[1] * (r[3] * r[8] - r[5] * r[6]) +
                      r[2] * (r[3] * r[7] - r[4] * r[6]);
    if (fabsf(det) < 1e-12f) { out[0] = out[1] = out[2] = 0; return; }
    float m[9];  /* inverse of the 3x3 */
    m[0] = (r[4] * r[8] - r[5] * r[7]) / det, m[1] = (r[2] * r[7] - r[1] * r[8]) / det,
    m[2] = (r[1] * r[5] - r[2] * r[4]) / det;
    m[3] = (r[5] * r[6] - r[3] * r[8]) / det, m[4] = (r[0] * r[8] - r[2] * r[6]) / det,
    m[5] = (r[2] * r[3] - r[0] * r[5]) / det;
    m[6] = (r[3] * r[7] - r[4] * r[6]) / det, m[7] = (r[1] * r[6] - r[0] * r[7]) / det,
    m[8] = (r[0] * r[4] - r[1] * r[3]) / det;
    const float t[3] = {-inv[9], -inv[10], -inv[11]};
    for (int i = 0; i < 3; i++) out[i] = t[0] * m[i] + t[1] * m[3 + i] + t[2] * m[6 + i];
}

static inline float bs12_clip_length(const FactoryBs12 *b, int clip) {
    return clip >= 0 && clip < GC_COUNT ? b->clip_len[clip] : 1.0f;
}

static inline void bs12_shake(FactoryBs12 *b, int kind) {
    b->shake = BS12_SHAKE;
    b->shake_kind = kind;
}

/* Clips, the arm roots, effects, the room's limits (SetWallInfo traces), its belt and the boss door's floor. */
static inline void factory_bs12_bind(FactoryBs12 *b, const Character *tower, const Character *guardian,
                                     const Character *gm38, const EffectLibrary *fx, const CollisionGrid *grid,
                                     const Level *lv) {
    memset(b, 0, sizeof(*b));
    b->model = guardian && guardian->bone_count <= BS12G_BONES ? guardian : NULL;
    b->bone_count = b->model ? (int)b->model->bone_count : 0;
    for (int c = 0; c < GC_COUNT; c++) {
        b->clips[c] = b->model ? character_clip(b->model, bs12_clip_names[c]) : -1;
        b->clip_len[c] = b->clips[c] >= 0 ? character_clip_length(b->model, b->clips[c]) : bs12_clip_defaults[c];
        if (b->clip_len[c] < 0.017f) b->clip_len[c] = 0.017f;
    }
    b->base_clip = b->model ? character_clip(b->model, "G_BasePose") : -1;
    b->unite_clip = b->model ? character_clip(b->model, "G_Unite") : -1;
    b->unite_len = b->unite_clip >= 0 ? character_clip_length(b->model, b->unite_clip) : BS12R_UNITE;
    static const float tower_defaults[5] = {0.083f, 0.85f, 0.033f, 0.6f, 0.133f};
    for (int c = 0; c < 5; c++) {
        const int k = tower ? character_clip(tower, bs12_tower_clips[c]) : -1;
        b->tower_len[c] = k >= 0 ? character_clip_length(tower, k) : tower_defaults[c];
    }
    const int dc = gm38 ? character_clip(gm38, "Gm38_BossDoorOpen") : -1;
    b->gm38_len = dc >= 0 ? character_clip_length(gm38, dc) : 0.91667f;
    /* Each arm's root: the first bone carrying its flag whose parent does not. */
    for (int a = 0; a < 2; a++) {
        b->arm_root[a] = -1;
        const uint8_t flag = a ? BS12P_RARM : BS12P_LARM;
        for (int i = 0; b->model && b->model->bone_flags && i < b->bone_count; i++) {
            const int parent = b->model->parents[i];
            if (b->model->bone_flags[i] == flag && (parent < 0 || b->model->bone_flags[parent] != flag)) {
                b->arm_root[a] = i;
                bs12_bind_position(b->model->inv_bind[i], b->arm_bind[a]);
                break;
            }
        }
        /* The fist's front (L_Arm4 / R_Arm4) from the root, scaled: how far below the root it hangs in the swing. */
        b->arm_reach[a] = BS12_ARM_LENGTH;
        for (uint32_t s = 0; b->model && b->arm_root[a] >= 0 && s < b->model->socket_count; s++)
            if (!strcmp(b->model->sockets[s].name, a ? "R_Arm4" : "L_Arm4"))
                b->arm_reach[a] = fabsf(b->model->sockets[s].pos[1] - b->arm_bind[a][1]) * BS12G_SCALE + BS12_ARM_RADIUS;
    }
    static const char *const fx_names[BS12F_COUNT] = {
        "bs12_window", "bs12_window_warning", "bs12_warning_damage", "bs12_dash", "bs12_stoppage", "bs12_stamp",
        "bs12_break_leg", "bs12_break_bust", "bs12_break_arm", "bs12_muzzle", "bs12_knock", "bs12_impact", "bs12_jet",
        "bs12_light", "bs12_light_damage", "bs12_smoke", "bs12_missile_break", "explode", "weak", "boss_absorb"};
    for (int k = 0; k < BS12F_COUNT; k++) b->fx_id[k] = fx ? effects_find(fx, fx_names[k]) : -1;
    /* SetWallInfo: LeftLimit traced along -Y, UnderLimit down, RightLimit = Location.Y - CollisionRadius. */
    CollisionGrid level_grid = *grid;
    level_grid.box_count = 0;
    const float room_y = BS12_Y + BS12_SPAWN_DY;
    float floor = lv ? collide_down(&level_grid, lv, room_y - 300.0f, BS12_Z, BS12_Z - 1500.0f) : COLLIDE_NO_GROUND;
    b->floor = COLLIDE_HIT_GROUND(floor) ? floor : 704.0f;
    const float wall = lv ? collide_sweep(&level_grid, lv, b->floor + 100.0f, b->floor + 200.0f, room_y - 300.0f,
                                          room_y - 4000.0f) : room_y - 4000.0f;
    b->left = wall > room_y - 3999.0f ? wall : 56021.76f;
    b->right = BS12_Y - BS12_RADIUS;
    const float ceiling = lv ? collide_up(&level_grid, lv, room_y - 300.0f, b->floor + 200.0f, b->floor + 4000.0f)
                             : b->floor + 2000.0f;
    b->ceiling = COLLIDE_HIT_CEILING(ceiling) ? ceiling : b->floor + 2000.0f;
    b->belt_floor = -1;
    for (uint32_t m = 0; lv && m < lv->move_floor_count; m++) {
        const LevelMoveFloor *f = &lv->move_floors[m];
        if (room_y >= f->box[0] && room_y <= f->box[2] && fabsf(f->box[3] - b->floor) < 40.0f) b->belt_floor = (int)m;
    }
    floor = lv ? collide_down(&level_grid, lv, BS12_DOOR_Y, BS12_DOOR_Z, BS12_DOOR_Z - 2000.0f) : COLLIDE_NO_GROUND;
    b->door_floor = COLLIDE_HIT_GROUND(floor) ? floor : b->floor;
    b->debug_attack = -1;
    b->loaded = 1;
}

static inline void bs12_set_clip(Bs12Guardian *g, int clip, float blend) {
    if (g->clip == clip && blend > 0.0f) return;
    g->prev_clip = g->clip, g->prev_t = g->clip_t;
    g->clip = clip, g->clip_t = 0.0f;
    g->blend = blend > 0.0f ? blend : 0.0f;
}

static inline int bs12_clip_done(const FactoryBs12 *b) { return b->g.clip_t >= bs12_clip_length(b, b->g.clip); }

static inline void bs12_seq(Bs12Guardian *g, int seq) {
    g->seq = seq;
    g->seq_t = 0.0f;
}

static inline void bs12_state(Bs12Guardian *g, int state) {
    g->state = state;
    g->t = 0.0f;
    bs12_seq(g, 0);
}

/* ChangeCaterpillarAndMoveFloor / ChangeMoveFloorType: the belt level (4 stops it) and direction. */
static inline void bs12_belt(FactoryBs12 *b, int dir, int level, int caterpillar) {
    b->belt = level, b->belt_dir = dir;
    b->caterpillar = caterpillar;
}

static inline float factory_bs12_belt_time(const FactoryBs12 *b, float time) {
    /* MN9Bs12GroundWork.BeltSpeedTbl and UpdateBeltInfo's signed Vmove. */
    static const float speeds[4] = {1, 1.5f, 2, 3.5f};
    return b->loaded && b->belt >= 0 && b->belt < 4 ? -b->belt_dir * speeds[b->belt] * time : 0;
}

static inline void bs12_kill_effect(EffectWorld *fx, int *handle) {
    if (fx && *handle >= 0) fx_deactivate(fx, *handle);
    *handle = -1;
}

static inline int bs12_spawn(FactoryBs12 *b, EffectWorld *fx, int effect, float y, float z, float scale) {
    if (!fx || b->fx_id[effect] < 0) return -1;
    const float at[3] = {0.0f, y, z};
    const int h = fx_spawn(fx, b->fx_id[effect], at);
    if (scale != 1.0f) fx_set_scale(fx, h, scale);
    return h;
}

static inline void bs12_guardian_effects_off(FactoryBs12 *b, EffectWorld *fx) {
    Bs12Guardian *g = &b->g;
    bs12_kill_effect(fx, &g->fx_dash);
    bs12_kill_effect(fx, &g->fx_stoppage);
    bs12_kill_effect(fx, &g->fx_light[0]);
    bs12_kill_effect(fx, &g->fx_light[1]);
    bs12_kill_effect(fx, &g->fx_weak);
    for (int a = 0; a < 2; a++)
        for (int k = 0; k < 3; k++) bs12_kill_effect(fx, &g->arm[a].jet[k]);
}

static inline void bs12_missiles_clear(FactoryBs12 *b, EffectWorld *fx) {
    for (int i = 0; i < BS12_MISSILES; i++) {
        bs12_kill_effect(fx, &b->missiles[i].fx);
        b->missiles[i].kind = 0;
    }
    b->shockwave_time[0] = b->shockwave_time[1] = 0.0f;
}

/* CreateGuardian(bFallStop): the ground work at Location + GuardianSpawnLocation with every part. */
static inline void bs12_create_guardian(FactoryBs12 *b, EffectWorld *fx, int fall_stop) {
    bs12_guardian_effects_off(b, fx);
    Bs12Guardian *g = &b->g;
    memset(g, 0, sizeof(*g));
    g->alive = 1;
    g->parts = BS12P_WAIST | BS12P_BODY | BS12P_HEAD | BS12P_LARM | BS12P_RARM;
    g->y = g->base_y = BS12_Y + BS12_SPAWN_DY;
    g->z = BS12_Z + BS12_SPAWN_DZ;
    g->fall_stop = fall_stop;
    g->head_health = BS12_HEAD_HEALTH;
    g->clip = g->prev_clip = GC_APPEAR_STAY;
    g->last_attack[0] = g->last_attack[1] = -1;
    g->fx_dash = g->fx_stoppage = g->fx_weak = -1;
    g->fx_light[0] = g->fx_light[1] = -1;
    for (int a = 0; a < 2; a++) {
        g->arm[a].clip = -1;
        for (int k = 0; k < 3; k++) g->arm[a].jet[k] = -1;
    }
    bs12_state(g, BS12G_FALL);
}

static inline void bs12_tower_clip(FactoryBs12 *b, int clip) {
    b->clip = clip;
    b->clip_t = 0.0f;
}

static inline void bs12_window_effects(FactoryBs12 *b, EffectWorld *fx, int window, int warning, int damage) {
    const float at[3] = {0.0f, BS12_Y, BS12_Z + BS12_MESH_Z + 450.0f * BS12_MESH_SCALE};  /* the 'screen' socket */
    int *handles[3] = {&b->fx_window, &b->fx_warning, &b->fx_window_damage};
    const int want[3] = {window, warning, damage}, ids[3] = {BS12F_WINDOW, BS12F_WARNING, BS12F_WINDOW_DAMAGE};
    for (int k = 0; k < 3; k++) {
        if (!want[k]) {
            if (((k == 1 && damage) || (k == 2 && warning)) && fx && *handles[k] >= 0) {
                /* As with DeactivateSystem, live particles outlast a switch between warning and damage. */
                fx_deactivate(fx, *handles[k]);
                *handles[k] = -1;
            } else bs12_kill_effect(fx, handles[k]);
        } else if (fx && *handles[k] < 0 && b->fx_id[ids[k]] >= 0) *handles[k] = fx_spawn(fx, b->fx_id[ids[k]], at);
    }
}

static inline void factory_bs12_reset(FactoryBs12 *b, EffectWorld *fx) {
    if (!b->loaded) return;
    bs12_guardian_effects_off(b, fx);
    bs12_missiles_clear(b, fx);
    bs12_window_effects(b, fx, 0, 0, 0);
    b->step = BS12_IDLE;
    b->scene = 0;
    b->notify = 0;
    b->t = b->scene_t = b->interp_t = b->card_t = 0.0f;
    b->card_frame = -1;
    b->health = BS12_HEALTH;
    b->open = 0, b->shielded = 1;
    b->weaken = b->weak_t = b->recover_t = b->invincible = b->open_t = b->damage_t = b->break_t = 0.0f;
    bs12_tower_clip(b, 0);
    b->force_cluster = b->force_cluster_done = b->table = 0;
    b->fine_play_seen = b->fine_play_pending = 0;
    b->thin_missile_exhaust = 0;
#ifndef NDEBUG
    memset(b->missile_fx_attempts, 0, sizeof(b->missile_fx_attempts));
    memset(b->missile_fx_allocated, 0, sizeof(b->missile_fx_allocated));
#endif
    b->absorb_level = -1;
    memset(&b->g, 0, sizeof(b->g));
    b->g.fx_dash = b->g.fx_stoppage = b->g.fx_weak = b->g.fx_light[0] = b->g.fx_light[1] = -1;
    for (int a = 0; a < 2; a++)
        for (int k = 0; k < 3; k++) b->g.arm[a].jet[k] = -1;
    b->belt = 4, b->belt_dir = 1, b->caterpillar = 0;
    b->door_t = 0.0f, b->door_open = 0;
    b->black = b->white = b->shake = 0.0f;
    b->white_visible = b->beck_teleport = b->finish_due = b->dialogue = b->hud_hidden = 0;
    b->dying_t = b->epilogue_t = 0.0f;
    b->events = b->loops = 0;
    b->random = 0x1212u;
    b->fx_window = b->fx_warning = b->fx_window_damage = -1;
    memset(&b->rc, 0, sizeof(b->rc));
    for (int k = 0; k < BS12R_ROOM_ARMS; k++) b->rc.room_y[k] = bs12r_room_arms[k][1];
}

/* ---------------------------------------------------------------------------------------------------------------
   Posing: the merged rig's clips, arm overlays, the destroyed parts collapsed, the flying arms moved to their actor. */

static inline void bs12_guardian_model(const FactoryBs12 *b, float out[12]) {
    /* The parts' meshes face +Y; the guardian turns to -Y (towards Beck). */
    const float s = BS12G_SCALE;
    const float m[12] = {-s, 0, 0, 0, -s, 0, 0, 0, s, BS12G_X, b->g.y, b->g.z - BS12G_HALF + 20.0f * (1.0f - s)};
    memcpy(out, m, sizeof(m));
}

static inline void bs12_world_to_mesh(const float model[12], const float v[3], float out[3]) {
    const float s2 = model[0] * model[0] + model[1] * model[1] + model[2] * model[2];
    for (int j = 0; j < 3; j++) out[j] = (v[0] * model[3 * j] + v[1] * model[3 * j + 1] + v[2] * model[3 * j + 2]) / s2;
}

/* The arm root's world position in the current skin (before the detach offsets). */
static inline void bs12_arm_socket(const FactoryBs12 *b, int a, float out[3]) {
    out[0] = BS12G_X, out[1] = b->g.y, out[2] = b->g.z + 200.0f;
    if (b->arm_root[a] < 0) return;
    float posed[3];
    bs12_xform(b->skin[b->arm_root[a]], b->arm_bind[a], posed);
    bs12_xform(b->g_model, posed, out);
}

static inline void bs12_pose(FactoryBs12 *b) {
    const Bs12Guardian *g = &b->g;
    bs12_guardian_model(b, b->g_model);
    if (!b->model || !g->alive) {
        /* No rig: the sockets' bind heights (DrawScale .8) over the ground work. */
        static const float rest[9][2] = {{-90, 370}, {-200, 480}, {10, 400}, {10, 400}, {8, 160}, {-80, 190},
                                         {-130, 190}, {0, 0}, {-290, 190}};
        for (int k = 0; k < 9; k++)
            b->sockets[k][0] = BS12G_X, b->sockets[k][1] = g->y + rest[k][0], b->sockets[k][2] = g->z + rest[k][1];
        return;
    }
    const Character *c = b->model;
    const int clip = b->clips[g->clip];
    AnimLayer to = {clip >= 0 ? clip : 0, g->clip_t, g->clip == GC_STAY || g->clip == GC_RUSH_HERALD ||
                    g->clip == GC_RUSH_MOVE || g->clip == GC_MOVE_BACK || g->clip == GC_MOVE_FRONT ||
                    g->clip == GC_APPEAR_STAY};
    if (!to.loop) to.time = fminf(to.time, bs12_clip_length(b, g->clip) - 1e-3f);
    AnimLayer from = to;
    float blend = 1.0f;
    if (g->blend > 0.0f && g->clip_t < g->blend && b->clips[g->prev_clip] >= 0) {
        from.clip = b->clips[g->prev_clip];
        from.time = fminf(g->prev_t, bs12_clip_length(b, g->prev_clip) - 1e-3f);
        from.loop = 0;
        blend = g->clip_t / g->blend;
    }
    AnimLayer overlays[2];
    float weights[2];
    uint8_t masks[2];
    int n = 0;
    for (int a = 0; a < 2; a++) {
        const Bs12Arm *arm = &g->arm[a];
        if (arm->clip < 0 || b->clips[arm->clip] < 0) continue;
        overlays[n] = (AnimLayer){b->clips[arm->clip], fminf(arm->clip_t, bs12_clip_length(b, arm->clip) - 1e-3f), 0};
        weights[n] = 1.0f;
        masks[n] = a ? BS12P_RARM : BS12P_LARM;
        n++;
    }
    character_pose_layers(c, &from, &to, blend, overlays, weights, masks, n, b->skin);
    /* Sockets of the attached pose. */
    for (int k = 0; k < 9; k++)
        if (!character_socket(c, bs12_socket_names[k], (const float (*)[12])b->skin, b->g_model, b->sockets[k])) {
            b->sockets[k][0] = BS12G_X;
            b->sockets[k][1] = g->y - (k == 8 ? BS12G_RADIUS : 0.0f);
            b->sockets[k][2] = g->z + (k == 8 ? 190.0f : 300.0f);
        }
    /* Flying arms: their bones follow the arm actor, turned about its root. */
    for (int a = 0; a < 2; a++) {
        const Bs12Arm *arm = &g->arm[a];
        if (arm->phase == BS12A_ATTACHED || b->arm_root[a] < 0) continue;
        float socket[3], offset[3], mesh[3], root[3];
        bs12_arm_socket(b, a, socket);
        bs12_xform(b->skin[b->arm_root[a]], b->arm_bind[a], root);
        for (int k = 0; k < 3; k++) offset[k] = arm->pos[k] - socket[k];
        offset[0] = 0.0f;
        bs12_world_to_mesh(b->g_model, offset, mesh);
        const float ca = cosf(arm->angle), sa = sinf(arm->angle);
        /* M = T(-root) R T(root): rows x, (0 c s), (0 -s c) */
        const float rot[12] = {1, 0, 0, 0, ca, sa, 0, -sa, ca, 0, root[1] - (root[1] * ca - root[2] * sa),
                               root[2] - (root[1] * sa + root[2] * ca)};
        const uint8_t flag = a ? BS12P_RARM : BS12P_LARM;
        for (int i = 0; i < b->bone_count; i++) {
            if (!c->bone_flags || c->bone_flags[i] != flag) continue;
            float *m = b->skin[i], r[12];
            for (int row = 0; row < 4; row++)
                for (int col = 0; col < 3; col++)
                    r[row * 3 + col] = m[row * 3] * rot[col] + m[row * 3 + 1] * rot[3 + col] +
                                       m[row * 3 + 2] * rot[6 + col] + (row == 3 ? rot[9 + col] : 0.0f);
            memcpy(m, r, sizeof(r));
            for (int k = 0; k < 3; k++) m[9 + k] += mesh[k];
        }
    }
    /* Destroyed parts collapse into the ground work. */
    const int gone = (BS12P_WAIST | BS12P_BODY | BS12P_HEAD | BS12P_LARM | BS12P_RARM) & ~g->parts;
    for (int i = 0; gone && c->bone_flags && i < b->bone_count; i++)
        if (c->bone_flags[i] & gone) memset(b->skin[i], 0, sizeof(b->skin[i]));
}

/* ---------------------------------------------------------------------------------------------------------------
   The ReCreate program (see Bs12Recreate). */

static inline float bs12r_step(float *v, float accel, float max, float dt) {
    *v = fminf(*v + accel * dt, max);
    return *v * dt;
}

/* The ground work's model (MOP_Bottom, facing -Y as the guardian), the parts at their offsets, the sockets. */
static inline void bs12r_pose(FactoryBs12 *b) {
    Bs12Recreate *r = &b->rc;
    const float s = BS12G_SCALE;
    const float m[12] = {-s, 0, 0, 0, -s, 0, 0, 0, s, BS12R_X, r->y, r->z - BS12R_HALF * s};
    memcpy(r->model, m, sizeof(m));
    /* Bind-pose sockets (mesh space) without the rig. */
    static const float rest[6][3] = {{0, -10, 199}, {0, 100, 239}, {256, 17, 298}, {-256, 17, 298},
                                     {125, 115, 650}, {-125, 115, 650}};
    static const char *const names[6] = {"West_Parts", "UpperBody", "L_WestJoint", "R_WestJoint", "L_HeadJoint",
                                         "R_HeadJoint"};
    const Character *c = b->model;
    float mesh_off[2][3];
    const float world_off[2][3] = {{0, r->waist_off[0], r->waist_off[1]}, {0, r->body_off[0], r->body_off[1]}};
    for (int k = 0; k < 2; k++) bs12_world_to_mesh(r->model, world_off[k], mesh_off[k]);
    if (c) {
        const int unite = r->unite_t >= 0.0f && r->unite_t < b->unite_len && b->unite_clip >= 0;
        const AnimLayer layer = {unite ? b->unite_clip : b->base_clip >= 0 ? b->base_clip : 0,
                                 unite ? r->unite_t : 0.0f, 0};
        character_pose(c, NULL, &layer, 1.0f, NULL, 0.0f, 0, r->skin);
        const int body = BS12P_BODY | BS12P_HEAD | BS12P_LARM | BS12P_RARM;
        for (int i = 0; c->bone_flags && i < b->bone_count; i++) {
            const int flag = c->bone_flags[i];
            if (flag & ~r->parts) { memset(r->skin[i], 0, sizeof(r->skin[i])); continue; }
            const float *off = flag & BS12P_WAIST ? mesh_off[0] : flag & body ? mesh_off[1] : NULL;
            for (int k = 0; off && k < 3; k++) r->skin[i][9 + k] += off[k];
        }
    }
    for (int k = 0; k < 6; k++) {
        float *out = k < 2 ? r->sockets[k] : r->joints[k - 2];
        if (c && character_socket(c, names[k], (const float (*)[12])r->skin, r->model, out)) continue;
        const float *off = k < 2 ? NULL : k < 4 ? world_off[0] : world_off[1];
        bs12_xform(r->model, rest[k], out);
        for (int j = 0; off && j < 3; j++) out[j] += off[j];
    }
}

static inline void bs12r_start(FactoryBs12 *b) {
    Bs12Recreate *r = &b->rc;
    r->phase = BS12R_GROUND;
    r->sub = r->slow = 0;
    r->parts = 0;
    r->t = r->v = 0.0f;
    r->spawn_y = r->y = BS12_Y + BS12R_DY - (BS12_Y - b->left);
    r->z = BS12_Z + BS12R_DZ;
    r->end = r->y + BS12R_TRAVEL;
    r->waist_off[0] = r->waist_off[1] = r->body_off[0] = r->body_off[1] = 0.0f;
    r->unite_t = -1.0f;
    r->arms_free = 0;
    r->arm_rise = r->arm_v = 0.0f;
    r->room_left = r->room_moved = 1;
    r->room_t = 0.0f;
    r->room_v[0] = r->room_v[1] = 0.0f;
    bs12r_pose(b);
}

/* CreateWaistParts / CreateBodyParts: 600 above where the ground work spawned, bound for its socket. */
static inline void bs12r_spawn_part(FactoryBs12 *b, int part) {
    Bs12Recreate *r = &b->rc;
    bs12r_pose(b);
    const float *socket = r->sockets[part == BS12P_WAIST ? 0 : 1];
    r->parts |= part == BS12P_WAIST ? BS12P_WAIST : BS12P_BODY | BS12P_HEAD | BS12P_LARM | BS12P_RARM;
    r->part[0] = r->spawn_y, r->part[1] = BS12_Z + BS12R_DZ + BS12R_PART_DZ;
    r->target[0] = socket[1], r->target[1] = socket[2];
    r->part_v = 0.0f;
    r->grip_t = 0.0f;
    r->sub = BS12R_PART_RIGHT, r->slow = 0;
}

/* The flying part's StateMoveRight / StateMoveDown; 1 once it landed. */
static inline int bs12r_move_part(Bs12Recreate *r, float dt) {
    if (r->sub == BS12R_PART_RIGHT) {
        if (!r->slow && fabsf(r->target[0] - r->part[0]) < 200.0f) r->slow = 1;
        const float k = r->slow ? 0.3f : 1.0f;
        r->part[0] += bs12r_step(&r->part_v, BS12R_SPEED * k, BS12R_SPEED * k, dt);
        if (r->part[0] > r->target[0]) r->part[0] = r->target[0], r->part_v = 0.0f, r->sub = BS12R_PART_DOWN, r->slow = 0;
    } else if (r->sub == BS12R_PART_DOWN) {
        if (!r->slow && hypotf(r->target[0] - r->part[0], r->target[1] - r->part[1]) < 40.0f) r->slow = 1;
        const float k = r->slow ? 0.05f : 1.0f;
        r->part[1] -= bs12r_step(&r->part_v, BS12R_SPEED * k, BS12R_SPEED * k, dt);
        if (r->part[1] < r->target[1]) {
            r->part[1] = r->target[1], r->part_v = 0.0f, r->sub = BS12R_PART_LANDED;
            r->unite_t = 0.0f;
            return 1;
        }
    }
    return 0;
}

static inline void bs12r_update(FactoryBs12 *b, float dt) {
    Bs12Recreate *r = &b->rc;
    if (r->unite_t >= 0.0f) r->unite_t += dt;
    r->grip_t += dt, r->free_t += dt;
    switch (r->phase) {
    case BS12R_GROUND:
        r->y += bs12r_step(&r->v, BS12R_SPEED, BS12R_SPEED, dt);
        if (r->y > r->end) {
            r->y = r->end, r->v = 0.0f;
            r->phase = BS12R_WAIST;
            bs12r_spawn_part(b, BS12P_WAIST);
        }
        break;
    case BS12R_WAIST:
        if (r->sub != BS12R_PART_LANDED) {
            bs12r_move_part(r, dt);
        } else if (r->arms_free == 0 && r->unite_t >= b->unite_len) {  /* FinishAnim(Shake): the arms let go */
            r->arms_free = 1;
            r->arm_rise = r->arm_v = r->free_t = 0.0f;
            r->arm_end = BS12R_ARM_RISE;
        } else if (r->arms_free == 1) {
            r->arm_rise += bs12r_step(&r->arm_v, BS12R_SPEED, BS12R_SPEED, dt);
            if (r->arm_rise > r->arm_end) {
                r->arms_free = 2;
                r->phase = BS12R_BODY;
                bs12r_spawn_part(b, BS12P_BODY);
            }
        }
        break;
    case BS12R_BODY:
        if (bs12r_move_part(r, dt)) {
            r->phase = BS12R_UP;
            r->t = r->v = 0.0f;
            r->end = r->z + BS12R_RISE;
            r->slow = 0;
        }
        break;
    case BS12R_UP:
        r->t += dt;
        if (r->t < BS12R_UP_WAIT) break;
        if (!r->slow && fabsf(r->end - r->z) < 1300.0f) r->slow = 1;  /* bSpeedUp */
        r->z += bs12r_step(&r->v, BS12R_SPEED * (r->slow ? 2.5f : 1.0f), BS12R_SPEED * (r->slow ? 2.5f : 1.0f), dt);
        if (r->z > r->end) r->phase = BS12R_DONE;
        break;
    default:
        break;
    }
    /* The flying part's offset from its socket (0 once it landed and rides along). */
    const int flying = r->sub != BS12R_PART_LANDED;
    for (int k = 0; k < 2; k++) {
        r->waist_off[k] = r->phase == BS12R_WAIST && flying ? r->part[k] - r->target[k] : 0.0f;
        r->body_off[k] = r->phase == BS12R_BODY && flying ? r->part[k] - r->target[k] : 0.0f;
    }
}

/* Bs12's robot arms: StateMoveLeft (x1.2) to LeftLimit, StateMoveRight back to RightLimit. */
static inline void bs12r_room_arms_update(Bs12Recreate *r, float dt) {
    r->room_t += dt;
    for (int k = 0; k < BS12R_ROOM_ARMS; k++) {
        const float right = bs12r_room_arms[k][1], left = right - BS12R_TRAVEL;
        if (r->room_left && r->room_y[k] >= left)
            r->room_y[k] -= bs12r_step(&r->room_v[k], BS12R_SPEED * 1.2f, BS12R_SPEED * 1.2f, dt);
        else if (!r->room_left && r->room_y[k] <= right)
            r->room_y[k] += bs12r_step(&r->room_v[k], BS12R_SPEED, BS12R_SPEED, dt);
        else
            r->room_v[k] = 0.0f;
    }
}

/* Hit boxes (y0 z0 y1 z1) from the pose: the head around its sockets, the arms along their length. */
static inline void bs12_boxes(FactoryBs12 *b) {
    const float *head = b->sockets[0], *light = b->sockets[1];
    b->head_box[0] = fminf(head[1], light[1]) - 90.0f, b->head_box[2] = fmaxf(head[1], light[1]) + 60.0f;
    b->head_box[1] = fminf(head[2], light[2]) - 60.0f, b->head_box[3] = fmaxf(head[2], light[2]) + 90.0f;
    for (int a = 0; a < 2; a++) {
        const Bs12Arm *arm = &b->g.arm[a];
        float p[3];
        if (arm->phase == BS12A_ATTACHED) bs12_arm_socket(b, a, p);
        else memcpy(p, arm->pos, sizeof(p));
        const float along = 220.0f, across = 70.0f;
        if (arm->vertical) {
            b->arm_box[a][0] = p[1] - across, b->arm_box[a][2] = p[1] + across;
            b->arm_box[a][1] = p[2] - b->arm_reach[a], b->arm_box[a][3] = p[2] + 120.0f;
        } else {
            b->arm_box[a][0] = p[1] - along, b->arm_box[a][2] = p[1] + along * 0.6f;
            b->arm_box[a][1] = p[2] - across, b->arm_box[a][3] = p[2] + across;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------------------
   Damage to Beck. */

static inline int bs12_overlap(const float a[4], const float b[4]) {
    return a[0] <= b[2] && a[2] >= b[0] && a[1] <= b[3] && a[3] >= b[1];
}

static inline int bs12_beck_resorption_hit(const Player *p, const float box[4]) {
    const float r = BS12_ABSORB_RADIUS;  /* MN9Shell_Resorption: radius and half-height both 200 */
    const float reach[4] = {box[0] - r, box[1] - r, box[2] + r, box[3] + r};
    return boss_segment_hit(p->previous_y, p->previous_z + 64.0f, p->y, p->z + 64.0f, reach);
}

static inline void bs12_hurt(Player *p, const float box[4], int damage) {
    if (p->dead_time > 0.0f || p->hidden || !player_vulnerable(p)) return;
    float beck[4];
    player_box(p, beck);
    if (bs12_overlap(beck, box)) player_hurt(p, damage, 0.5f * (box[0] + box[2]));
}

/* ---------------------------------------------------------------------------------------------------------------
   Shots: the head (MN9Bs12Head, shielded in StateDefault / the cluster states), the tower (shielded while closed),
   the guardian's body (MyHitDefend: they stop there). */

typedef struct {
    float box[4];
    int target;   /* 0 blocks, 1 head, 2 tower */
} Bs12Target;

static inline int bs12_head_damageable(const Bs12Guardian *g) {
    return g->alive && (g->parts & BS12P_HEAD) && g->state != BS12G_FALL && g->state != BS12G_FALL_STOP &&
           g->state != BS12G_LAND && g->state != BS12G_ENTRY && g->state != BS12G_CLUSTER &&
           !(g->state == BS12G_AFTER && g->attack == 3) && g->state != BS12G_DAMAGE && g->state != BS12G_BROKEN;
}

static inline void bs12_hit_head(FactoryBs12 *b, EffectWorld *fx, float damage, int combo) {
    Bs12Guardian *g = &b->g;
    if (!bs12_head_damageable(g) || (g->invincible > 0.0f && combo <= g->damage_combo)) return;
    g->invincible = 0.1f;
    g->damage_combo = combo;
    g->damage_light = 0.3f;
    b->events |= BS12E_HIT;
    if (g->weak_t > 0.0f) return;
    g->weaken = fminf(g->weaken + damage, (float)g->head_health);
    if (!g->can_rush && g->weaken >= 0.5f * BS12_HEAD_HEALTH) g->can_rush = g->can_cluster = 1;
    if (g->weaken >= (float)g->head_health) {
        g->weak_t = 1e-4f;
        g->recover_t = 0.0f;
        if (fx && b->fx_id[BS12F_WEAK] >= 0) {
            g->fx_weak = fx_spawn(fx, b->fx_id[BS12F_WEAK], b->sockets[0]);
            fx_set_tint(fx, g->fx_weak, 0.973f, 0.0f, 1.0f);
            fx_set_scale(fx, g->fx_weak, 2.0f);
        }
    }
}

static inline void bs12_hit_tower(FactoryBs12 *b, EffectWorld *fx, float damage, int combo) {
    if (!b->open || (b->invincible > 0.0f && combo <= b->damage_combo) || b->step != BS12_FIGHT) return;
    b->invincible = 0.1f;
    b->damage_combo = combo;
    b->events |= BS12E_HIT;
    /* TakeDamage: the window's damage look for DamageWindowTime, Bs12BG_Damage */
    b->damage_t = BS12_DAMAGE_WINDOW;
    if (b->clip != 1) bs12_tower_clip(b, 4);
    bs12_window_effects(b, fx, 0, 0, 1);
    if (b->weak_t > 0.0f) return;
    b->weaken = fminf(b->weaken + damage, fminf(BS12_WEAKEN, (float)b->health));
    if (b->weaken >= BS12_WEAKEN || b->weaken >= (float)b->health) {
        b->weak_t = 1e-4f;
        b->recover_t = 0.0f;
    }
}

static inline int bs12_weaken_damage(const Player *p, const Shot *s, int head, int damage) {
    const BossRates *rates = head ? &BOSS_RATES_BS12_HEAD : &BOSS_RATES_BS12;
    return boss_scaled_damage(damage, s ? boss_shot_rate(rates, p, s) : boss_attack_rate(rates, p));
}

static inline void bs12_window_box(float box[4]) {
    const float window[4] = {BS12_Y - BS12_RADIUS, BS12_Z - BS12_HALF, BS12_Y + BS12_RADIUS, BS12_Z + BS12_HALF};
    memcpy(box, window, sizeof(window));
}

#define BS12_SHOT_EXTENT 20.0f

static inline void bs12_shot_opening(CollisionGrid *grid, const float wall[4], const float target[4]) {
    ShotWallOpening *opening = &grid->shot_openings[grid->shot_opening_count++];
    memcpy(opening->wall, wall, sizeof(opening->wall));
    opening->bottom = target[1] - BS12_SHOT_EXTENT;
    opening->top = target[3] + BS12_SHOT_EXTENT;
}

static inline void bs12_shots(FactoryBs12 *b, Player *p, EffectWorld *fx) {
    Bs12Target targets[4];
    int n = 0;
    const Bs12Guardian *g = &b->g;
    if (g->alive && (g->parts & BS12P_HEAD)) targets[n].target = 1, memcpy(targets[n++].box, b->head_box, sizeof(b->head_box));
    /* A blast that overlaps the wreck and the open window still hits M.O.M. */
    if (b->open) targets[n].target = 2, bs12_window_box(targets[n++].box);
    if (g->alive) {
        const float top = g->parts & BS12P_BODY ? 560.0f : BS12G_PLATFORM;
        const float body[4] = {g->y - BS12G_RADIUS, b->floor, g->y + BS12G_RADIUS, b->floor + top};
        targets[n].target = 0, memcpy(targets[n++].box, body, sizeof(body));
    }
    if (!b->open) targets[n].target = 2, bs12_window_box(targets[n++].box);
    for (int t = 0; t < n; t++)
        if (targets[t].target == 1 ? bs12_head_damageable(g) : targets[t].target == 2 && b->open)
            player_add_ray_boss_target(p, PLAYER_TARGET_BOSS + targets[t].target, targets[t].box);
    const float ext = BS12_SHOT_EXTENT;
    const int ray_pyro = p->character == PLAYER_RAY && p->weapon == PLAYER_WEAPON_PYRO;
    /* The scratch is combo 0, its follow-up blast is combo 1, and Ray's base tackle is combo 2. */
    const int contact_first = ray_pyro && (p->attack.state == ATTACK_CLAW || player_attack_tackle(p));
    for (int i = 0; i <= PLAYER_MAX_SHOTS; i++) {
        const int k = contact_first ? i - 1 : i;
        const int melee = k < 0 || k == PLAYER_MAX_SHOTS;
        Shot *s = melee ? NULL : &p->shots[k];
        int hit = -1, damage = 0;
        for (int t = 0; t < n && hit < 0; t++) {
            const float *box = targets[t].box;
            if (!melee && s->kind != SHOT_BUSTER) {
                /* HitTouched excludes GroundWork, not its head or the tower. Do not consume the sweep. */
                if (!targets[t].target && player_shot_is_ray_cryo(s)) continue;
                if ((damage = player_shot_boss_part(p, k, box, ext,
                    PLAYER_TARGET_BOSS + targets[t].target, targets[t].target != 0))) hit = t;
            } else if (melee) {
                float attack[4];
                if (p->attack.boss_hit || !player_attack_box(p, attack) || !bs12_overlap(attack, box)) continue;
                p->attack.boss_hit = 1;
                hit = t;
            } else {
                if (!s->active && !s->swept) break;
                if (!player_shot_before_wall(s, box)) continue;
                if (s->powered && s->boss_hit) break;
                const float z_lo = fminf(s->previous_z, s->pos[2]), z_hi = fmaxf(s->previous_z, s->pos[2]);
                if (z_hi < box[1] - ext || z_lo > box[3] + ext) continue;
                const float y0 = fminf(s->previous_y, s->pos[1]) - ext, y1 = fmaxf(s->previous_y, s->pos[1]) + ext;
                if (y1 < box[0] || y0 > box[2]) continue;
                const float hit_y = s->dir > 0 ? fmaxf(s->previous_y, box[0] - ext) : fminf(s->previous_y, box[2] + ext);
                s->boss_hit = 1;
                player_shot_impact(p, k, hit_y, s->pos[2]);
                hit = t;
            }
        }
        if (melee && hit >= 0 && !targets[hit].target) player_ray_tackle_bump(p);
        if (hit < 0 || !targets[hit].target) continue;
        if (!damage) damage = melee ? player_attack_damage(p) : player_shot_damage(s);
        const int head = targets[hit].target == 1;
        int combo = 0;
        if (s && s->kind == SHOT_BLAST) {
            if (s->ray == PLAYER_WEAPON_PYRO) combo = 1;
            else if (!s->ray && s->pulse > 0) combo = s->pulse - 1;
        } else if (melee && ray_pyro && player_attack_tackle(p)) combo = 2;
        const int scaled = bs12_weaken_damage(p, s, head, damage);
        if (head) bs12_hit_head(b, fx, scaled, combo);
        else bs12_hit_tower(b, fx, scaled, combo);
        /* closed, or a head that takes no damage: HitShield */
        if (melee && (head ? g->weak_t : b->weak_t) <= 0.0f) player_ray_tackle_bump(p);
        if (melee && ray_pyro && (head ? bs12_head_damageable(g) : b->open)) {
            const float *box = targets[hit].box;
            player_attack_struck(p, (box[0] + box[2]) * 0.5f, (box[1] + box[3]) * 0.5f);
        }
    }
}

static inline void bs12_award_fine_play(FactoryBs12 *b, unsigned flag) {
    if (b->fine_play_seen & flag) return;
    b->fine_play_seen |= flag;
    b->fine_play_pending |= flag;
}

static inline int factory_bs12_take_fine_play(FactoryBs12 *b) {
    unsigned pending = b->fine_play_pending;
    b->fine_play_pending = 0;
    int count = 0;
    for (; pending; pending &= pending - 1) count++;
    return count;
}

/* ---------------------------------------------------------------------------------------------------------------
   The cluster missiles (MN9Bs12Body.FireCluster / CreateFallMissile). */

static inline Bs12Missile *bs12_missile_slot(FactoryBs12 *b) {
    for (int i = 0; i < BS12_MISSILES; i++)
        if (!b->missiles[i].kind) return &b->missiles[i];
    return NULL;
}

static inline void bs12_missile_exhaust(const Bs12Missile *m, float out[3]) {
    out[0] = 0.0f;
    out[1] = m->y;
    out[2] = m->z + (m->kind == 2 ? 50.0f : -20.0f);
}

#ifndef NDEBUG
static inline void bs12_record_missile_fx(FactoryBs12 *b, int probe, int handle) {
    b->missile_fx_attempts[probe]++;
    b->missile_fx_allocated[probe] += handle >= 0;
}
#endif

static inline int bs12_spawn_exhaust(FactoryBs12 *b, EffectWorld *fx, const Bs12Missile *m) {
    int handle = -1;
    if (fx && b->fx_id[BS12F_SMOKE] >= 0) {
        float exhaust[3];
        bs12_missile_exhaust(m, exhaust);
        handle = m->kind == 2 ? fx_spawn_projectile(fx, b->fx_id[BS12F_SMOKE], exhaust) :
                               fx_spawn(fx, b->fx_id[BS12F_SMOKE], exhaust);
        if (b->thin_missile_exhaust) fx_set_continuous_rate(fx, handle, 0.5f);
    }
#ifndef NDEBUG
    bs12_record_missile_fx(b, m->kind == 2 ? BS12_FX_FALLING : BS12_FX_RISING, handle);
#endif
    return handle;
}

static inline void bs12_fire_cluster(FactoryBs12 *b, EffectWorld *fx, int left) {
    const float *muzzle = b->sockets[left ? 2 : 3];
    Bs12Missile *m = bs12_missile_slot(b);
    b->events |= BS12E_MISSILE_SHOT;
    bs12_spawn(b, fx, BS12F_MUZZLE, muzzle[1], muzzle[2], 1.0f);
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->kind = 1;
    m->y = muzzle[1], m->z = muzzle[2];
    m->vz = 400.0f;
    m->top = muzzle[2] + BS12_CLUSTER_RISE;
    m->fx = bs12_spawn_exhaust(b, fx, m);
}

static inline void bs12_drop(FactoryBs12 *b, EffectWorld *fx, float y, float z, int type) {
    static const float terminal[3] = {1000.0f, 1200.0f, 1600.0f};  /* MaxMoveSpeedInit */
    Bs12Missile *m = bs12_missile_slot(b);
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->kind = 2;
    m->y = y, m->z = z;
    m->terminal = terminal[type];
    m->collide_z = b->sockets[5][2] + 338.0f;  /* bNeedCollisionZ = Location.Z + 338 */
    m->fx = bs12_spawn_exhaust(b, fx, m);
}

/* CreateFallMissile for CurrentClusterPhase / LastFireNumCluster (Normal: no MakeBlankSpaceForCluster). */
static inline void bs12_fall_missiles(FactoryBs12 *b, EffectWorld *fx, const Player *p) {
    Bs12Guardian *g = &b->g;
    const float body_z = b->sockets[5][2], width = b->right - b->left;
    if (g->cluster_phase < 2) {
        const int count = 10;
        const float step = width / count;
        for (int k = 0; k < count; k++) {
            if (g->cluster_phase == 0 ? k <= 3 : k >= count - 4) continue;
            float z = body_z + BS12_FALL_HEIGHT;
            z += g->cluster_phase == 0 ? BS12_FALL_RANGE * (count - 1) - BS12_FALL_RANGE * k : BS12_FALL_RANGE * k;
            bs12_drop(b, fx, b->left + step * k + 60.0f, z, 0);
        }
        return;
    }
    const float step = width / 12.0f, z = body_z + BS12_FALL_HEIGHT;
    float y = b->left + 60.0f;
    int type = 2;
    if (g->cluster_left % 7 == 6) {
        if (g->cluster_phase == 2) {
            y += step * (float)((int)(bs12_rand(b) * 2.0f) ? (int)(bs12_rand(b) * 3.0f) + 9 : (int)(bs12_rand(b) * 3.0f));
            type = 2;
        } else {
            y = fminf(fmaxf(p->y, b->left + 60.0f), b->right - 60.0f);
            type = 1;
        }
    } else {
        y += step * (float)(g->cluster_left % 2 == 0 ? (int)(bs12_rand(b) * 3.0f) : (int)(bs12_rand(b) * 3.0f) + 9);
    }
    bs12_drop(b, fx, y, z, type);
}

static inline void bs12_missile_blast(EffectWorld *fx, Bs12Missile *m) {
    bs12_kill_effect(fx, &m->fx);
    m->kind = 3;
    m->age = 0.0f;
}

static inline void bs12_missiles_update(FactoryBs12 *b, Player *p, EffectWorld *fx, float dt) {
    float fan[4];
    const int fan_active = p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_AVIATOR && !p->hidden &&
                           player_attack_box(p, fan);
    for (int i = 0; i < BS12_MISSILES; i++) {
        Bs12Missile *m = &b->missiles[i];
        if (!m->kind) continue;
        if (m->kind == 1) {
            m->vz += 10.0f * dt;
            m->z += m->vz * dt;
            if (m->z > m->top) {
                bs12_kill_effect(fx, &m->fx);
                m->kind = 0;
                continue;
            }
        } else if (m->kind == 3) {
            const float previous = m->age;
            m->age += dt;
            if (previous < 0.1f && m->age >= 0.1f) {
                const int system = b->fx_id[BS12F_EXPLODE];
                const float at[3] = {0.0f, m->y, m->z};
                const int handle = fx && system >= 0 ? fx_spawn_projectile(fx, system, at) : -1;
#ifndef NDEBUG
                bs12_record_missile_fx(b, BS12_FX_BLAST, handle);
#else
                (void)handle;
#endif
                b->events |= BS12E_BOMB;
            }
            if (m->age >= 0.2f) {
                float beck[4];
                player_box(p, beck);
                const float y = m->y - fmaxf(beck[0], fminf(beck[2], m->y));
                const float z = m->z - fmaxf(beck[1], fminf(beck[3], m->z));
                if (!p->hidden && y * y + z * z <= BS12_BLAST_RADIUS * BS12_BLAST_RADIUS)
                    player_hurt(p, BS12_MISSILE_DAMAGE, m->y);
                m->kind = 0;
            }
            continue;
        } else {
            if ((m->age += dt) >= 4.0f) {
                bs12_kill_effect(fx, &m->fx);
                m->kind = 0;
                continue;
            }
            m->vz = fmaxf(m->vz - BS12_CHILD_GRAVITY * dt, -m->terminal);
            m->z += m->vz * dt;
            if (m->z >= m->collide_z) goto move_exhaust;
            const float box[4] = {m->y - BS12_CHILD_RADIUS, m->z - BS12_CHILD_HALF, m->y + BS12_CHILD_RADIUS,
                                  m->z + BS12_CHILD_HALF};
            float beck[4];
            player_box(p, beck);
            int broken = fan_active && bs12_overlap(fan, box);
            if (!broken && p->dead_time <= 0.0f && !p->hidden && bs12_overlap(beck, box)) {
                bs12_hurt(p, box, BS12_MISSILE_DAMAGE);
                bs12_missile_blast(fx, m);
                continue;
            }
            /* TakeDamage: the held fan or a shot breaks it without a blast. */
            for (int k = 0; k < PLAYER_MAX_SHOTS && !broken; k++) {
                Shot *s = &p->shots[k];
                if (!s->active) continue;
                if (s->kind != SHOT_BUSTER) {
                    if (player_shot_boss_part(p, k, box, 10.0f, PLAYER_TARGET_BOSS + 23, 0)) broken = 1;
                    continue;
                }
                const float y0 = fminf(s->previous_y, s->pos[1]) - 10.0f, y1 = fmaxf(s->previous_y, s->pos[1]) + 10.0f;
                if (y1 < box[0] || y0 > box[2] || s->pos[2] < box[1] - 10.0f || s->pos[2] > box[3] + 10.0f) continue;
                player_shot_impact(p, k, m->y, m->z);
                broken = 1;
            }
            if (broken) {
                if (b->g.state == BS12G_CLUSTER && ++b->g.missiles_broken == 16)
                    bs12_award_fine_play(b, BS12_FINE_MISSILES);
                const int handle = bs12_spawn(b, fx, BS12F_MISSILE_BREAK, m->y, m->z, 1.0f);
#ifndef NDEBUG
                bs12_record_missile_fx(b, BS12_FX_BREAK, handle);
#else
                (void)handle;
#endif
                bs12_kill_effect(fx, &m->fx);
                m->kind = 0;
                continue;
            }
            if (m->z - BS12_CHILD_HALF <= b->floor) {
                m->z = b->floor + BS12_CHILD_HALF;
                bs12_missile_blast(fx, m);
                bs12_shake(b, 1);
                continue;
            }
        }
move_exhaust:
        if (fx && m->fx >= 0) {
            float exhaust[3];
            bs12_missile_exhaust(m, exhaust);
            fx_move(fx, m->fx, exhaust);
        }
    }
}

/* ---------------------------------------------------------------------------------------------------------------
   Arms (MN9Bs12L_Arm / R_Arm): straight moves at a speed towards a target. */

static inline int bs12_arm_move(Bs12Arm *arm, const float target[3], float speed, float dt) {
    float d[3], len = 0.0f;
    for (int k = 1; k < 3; k++) d[k] = target[k] - arm->pos[k], len += d[k] * d[k];
    len = sqrtf(len);
    const float step = speed * dt;
    if (len <= step || len < 1e-3f) {
        arm->pos[1] = target[1], arm->pos[2] = target[2];
        return 1;
    }
    for (int k = 1; k < 3; k++) arm->pos[k] += d[k] / len * step;
    return 0;
}

static inline void bs12_arm_phase(Bs12Arm *arm, int phase) {
    arm->phase = phase;
    arm->t = 0.0f;
    arm->speed = 0.0f;
}

static inline void bs12_arm_detach(FactoryBs12 *b, int a) {
    Bs12Arm *arm = &b->g.arm[a];
    bs12_arm_socket(b, a, arm->pos);
    memcpy(arm->home, arm->pos, sizeof(arm->home));
    arm->hit = 0;
}

static inline void bs12_jets(FactoryBs12 *b, EffectWorld *fx, int a, int on) {
    Bs12Arm *arm = &b->g.arm[a];
    for (int k = 0; k < 3; k++) {
        if (!on) bs12_kill_effect(fx, &arm->jet[k]);
        else if (fx && arm->jet[k] < 0 && b->fx_id[BS12F_JET] >= 0) arm->jet[k] = fx_spawn(fx, b->fx_id[BS12F_JET], arm->pos);
        if (fx && arm->jet[k] >= 0) {
            const float at[3] = {0.0f, arm->pos[1] + (arm->vertical ? 0.0f : 200.0f), arm->pos[2] +
                                 (arm->vertical ? 200.0f : 0.0f) + 30.0f * (k - 1)};
            fx_move(fx, arm->jet[k], at);
        }
    }
}

static inline void bs12_arm_impact(FactoryBs12 *b, EffectWorld *fx, Bs12Arm *arm, int swing) {
    if (swing) {
        bs12_spawn(b, fx, BS12F_IMPACT, arm->pos[1], b->floor, 1.0f);
        b->events |= BS12E_ARM_SHOCK;
    } else {
        bs12_spawn(b, fx, BS12F_KNOCK, arm->pos[1] - (arm->vertical ? 0.0f : BS12_ARM_LENGTH * 0.6f),
                   arm->vertical ? b->floor : arm->pos[2], 1.0f);
        b->events |= BS12E_ARM_WALL;
    }
    bs12_shake(b, 1);
}

/* Swing down: up to End + 800, over it, down to End; the herald, the drop, the impact (MN9Shell_Bs12SwingDownImpact),
   back up, over the socket, down onto it. */
static inline void bs12_arm_swing(FactoryBs12 *b, Player *p, EffectWorld *fx, int a, float dt) {
    Bs12Arm *arm = &b->g.arm[a];
    arm->t += dt;
    arm->clip_t += dt;
    switch (arm->phase) {
    case BS12A_SWING_UP: {
        const float up[3] = {0, arm->pos[1], arm->target[2] + 800.0f};
        arm->speed = fminf(arm->speed + BS12_ARM_SWING_MOVE * dt, BS12_ARM_SWING_MOVE);
        if (bs12_arm_move(arm, up, arm->t > 6.0f ? 1e6f : arm->speed, dt)) {
            arm->pos[1] = arm->target[1];
            arm->vertical = 1;
            bs12_arm_phase(arm, BS12A_SWING_DOWN);
        }
        break;
    }
    case BS12A_SWING_DOWN:
        arm->speed = fminf(arm->speed + BS12_ARM_SWING_MOVE * dt, BS12_ARM_SWING_MOVE);
        if (bs12_arm_move(arm, arm->target, arm->t > 6.0f ? 1e6f : arm->speed, dt)) {
            bs12_arm_phase(arm, BS12A_HERALD);
            arm->clip = GC_SDA_HERALD, arm->clip_t = 0.0f;
            b->events |= BS12E_ARM_HERALD;
        }
        break;
    case BS12A_HERALD:
        if (arm->t >= (b->g.weak_t > 0.0f ? 1.2f : BS12_ARM_SWING_HERALD)) {
            bs12_arm_phase(arm, BS12A_ATTACK);
            arm->clip = GC_SDA_FALL, arm->clip_t = 0.0f;
            b->events |= BS12E_ARM_ATTACK;
        }
        break;
    case BS12A_ATTACK:
        arm->speed = fminf(arm->speed + BS12_ARM_SWING_ATTACK * dt, BS12_ARM_SWING_ATTACK);
        arm->pos[2] -= arm->speed * dt;
        if (arm->pos[2] - b->arm_reach[a] <= b->floor) {
            arm->pos[2] = b->floor + b->arm_reach[a];
            bs12_arm_impact(b, fx, arm, 1);
            b->shockwave_y[a] = arm->pos[1];
            b->shockwave_time[a] = 0.6f;
            bs12_arm_phase(arm, BS12A_LANDED);
            arm->clip = GC_SDA_LANDING, arm->clip_t = 0.0f;
        }
        break;
    case BS12A_LANDED:
        if (arm->t >= bs12_clip_length(b, GC_SDA_LANDING) + BS12_SHAKE) {
            bs12_arm_phase(arm, BS12A_RETURN_UP);
            b->events |= BS12E_ARM_BACK;
        }
        break;
    case BS12A_RETURN_UP: {
        float home[3];
        bs12_arm_socket(b, a, home);
        const float up[3] = {0, arm->pos[1], home[2] + 800.0f};
        arm->speed = fminf(arm->speed + BS12_ARM_SWING_MOVE * dt, BS12_ARM_SWING_MOVE);
        if (bs12_arm_move(arm, up, arm->t > 6.0f ? 1e6f : arm->speed, dt)) {
            arm->pos[1] = home[1];
            arm->vertical = 0;
            arm->clip = -1;
            bs12_arm_phase(arm, BS12A_RETURN_DOWN);
        }
        break;
    }
    case BS12A_RETURN_DOWN: {
        float home[3];
        bs12_arm_socket(b, a, home);
        arm->speed = fminf(arm->speed + BS12_ARM_SWING_MOVE * dt, BS12_ARM_SWING_MOVE);
        if (bs12_arm_move(arm, home, arm->t > 6.0f ? 1e6f : arm->speed, dt)) bs12_arm_phase(arm, BS12A_HOME);
        break;
    }
    default:
        break;
    }
    if (arm->phase == BS12A_ATTACK || arm->phase == BS12A_SWING_DOWN || arm->phase == BS12A_HERALD ||
        arm->phase == BS12A_SWING_UP || arm->phase == BS12A_RETURN_UP || arm->phase == BS12A_RETURN_DOWN)
        bs12_hurt(p, b->arm_box[a], BS12_PART_DAMAGE);
}

/* Rocket punch: L_Arm sweeps the belt while R_Arm tracks Beck, then R_Arm drops straight down. */
static inline void bs12_arm_punch(FactoryBs12 *b, Player *p, EffectWorld *fx, int a, float dt) {
    Bs12Arm *arm = &b->g.arm[a];
    arm->t += dt;
    arm->clip_t += dt;
    switch (arm->phase) {
    case BS12A_TO_POINT:
        arm->speed = fminf(arm->speed + BS12_ARM_MOVE * dt, BS12_ARM_MOVE);
        if (bs12_arm_move(arm, arm->target, arm->t > 6.0f ? 1e6f : arm->speed, dt)) bs12_arm_phase(arm, BS12A_WAIT);
        break;
    case BS12A_HERALD:
        if (arm->t >= BS12_ARM_HERALD) {
            bs12_arm_phase(arm, BS12A_ATTACK);
            arm->clip = a ? GC_BACK_MOVE : GC_FRONT_MOVE, arm->clip_t = 0.0f;
            b->events |= BS12E_ARM_ATTACK;
            arm->dir[1] = a ? 0.0f : -1.0f;
            arm->dir[2] = a ? -1.0f : 0.0f;
        }
        break;
    case BS12A_AIM: {  /* R_Arm: StateRocketPunchAiming follows Beck at AimingRocketPunchRArmAccel */
        const float limit = fmaxf(b->left, b->sockets[5][1] - 400.0f);
        const float direction = p->y > arm->pos[1] ? 1.0f : -1.0f;
        if (arm->speed * direction < 0.0f) arm->speed *= 0.2f;
        arm->speed = fmaxf(-BS12_ARM_AIM, fminf(BS12_ARM_AIM, arm->speed + direction * BS12_ARM_AIM * dt));
        arm->pos[1] = fmaxf(b->left, fminf(limit, arm->pos[1] + arm->speed * dt));
        break;
    }
    case BS12A_ATTACK: {
        const float accel = a ? BS12_ARM_R_ATTACK : BS12_ARM_L_ATTACK;
        arm->speed = fminf(arm->speed + accel * dt, accel);
        arm->pos[1] += arm->dir[1] * arm->speed * dt;
        arm->pos[2] += arm->dir[2] * arm->speed * dt;
        const float reach = b->arm_reach[a] * fabsf(cosf(arm->angle));
        const int wall = !a && arm->pos[1] - reach <= b->left;
        const int floor = arm->pos[2] - BS12_ARM_RADIUS - 30.0f - b->arm_reach[a] * fabsf(sinf(arm->angle)) <= b->floor;
        if (wall || (a && floor)) {
            if (wall) arm->pos[1] = b->left + reach;
            if (floor) arm->pos[2] = b->floor + BS12_ARM_RADIUS + 30.0f + b->arm_reach[a] * fabsf(sinf(arm->angle));
            bs12_arm_impact(b, fx, arm, 0);
            bs12_arm_phase(arm, BS12A_LANDED);
            arm->clip = a ? GC_BACK_END : GC_FRONT_END, arm->clip_t = 0.0f;
        }
        break;
    }
    case BS12A_LANDED:
        if (arm->t >= BS12_ARM_LANDING) {
            bs12_arm_phase(arm, BS12A_BACK);
            b->events |= BS12E_ARM_BACK;
        }
        break;
    case BS12A_BACK:
        arm->speed = fminf(arm->speed + BS12_ARM_MOVE * dt, BS12_ARM_MOVE);
        if (bs12_arm_move(arm, arm->target, arm->t > 6.0f ? 1e6f : arm->speed, dt)) {
            arm->clip = -1;
            bs12_arm_phase(arm, BS12A_WAIT);
        }
        break;
    case BS12A_HOME: {
        float home[3];
        bs12_arm_socket(b, a, home);
        arm->speed = fminf(arm->speed + BS12_ARM_MOVE * dt, BS12_ARM_MOVE);
        if (bs12_arm_move(arm, home, arm->t > 6.0f ? 1e6f : arm->speed, dt)) {
            arm->phase = BS12A_ATTACHED;
            b->events |= BS12E_DOCKING;
        }
        break;
    }
    default:
        break;
    }
    if (arm->phase != BS12A_ATTACHED && arm->phase != BS12A_WAIT) bs12_hurt(p, b->arm_box[a], BS12_PART_DAMAGE);
}

/* ---------------------------------------------------------------------------------------------------------------
   The guardian's states. */

/* SelectAttackType (Normal): the forced cluster, the cluster at half the tower's life, the rush at 75%, else the
   AttackTable. */
static inline int bs12_select_attack(FactoryBs12 *b) {
    Bs12Guardian *g = &b->g;
    static const int table[3] = {1, 1, 2};
    const float life = (float)b->health / BS12_HEALTH;
    int type;
    if (b->force_cluster) {
        type = 3;
        b->force_cluster = 0;
    } else if (g->cluster_recast <= 0.0f && life <= 0.5f && g->can_cluster) {
        type = g->last_attack[0] == 3 && g->last_attack[1] == 3 ? (g->can_rush ? 0 : -1) : 3;
    } else if (life <= 0.75f && g->can_rush) {
        type = g->last_attack[0] == 0 && g->last_attack[1] == 0 ? -1
             : g->last_attack[0] == 0 && bs12_rand(b) < 0.5f ? -1 : 0;
    } else type = -1;
    if (type < 0) {
        type = table[b->table];
        b->table = (b->table + 1) % 3;
    }
    if (b->debug_attack >= 0) type = b->debug_attack;
    g->last_attack[1] = g->last_attack[0];
    g->last_attack[0] = type;
    return type;
}

static inline void bs12_stay(FactoryBs12 *b) {
    Bs12Guardian *g = &b->g;
    bs12_state(g, BS12G_STAY);
    bs12_set_clip(g, GC_STAY, 0.2f);
    bs12_belt(b, 1, 4, 0);
}

static inline void bs12_after(FactoryBs12 *b) {
    Bs12Guardian *g = &b->g;
    bs12_state(g, BS12G_AFTER);
    bs12_set_clip(g, GC_STAY, 0.2f);
    bs12_belt(b, 1, 4, 0);
}

static inline void bs12_start_attack(FactoryBs12 *b) {
    Bs12Guardian *g = &b->g;
    g->attack = bs12_select_attack(b);
    switch (g->attack) {
    case 0:  /* StateRushHeraldStart */
        g->rush_left = BS12_RUSH_ATTEMPTS;
        bs12_state(g, BS12G_RUSH);
        bs12_set_clip(g, GC_RUSH_HERALD_START, 0.1f);
        b->events |= BS12E_TACKLE;
        break;
    case 1:  /* StateRocketPunchDetachRArmHerald */
        g->punch_pass = 0;
        bs12_state(g, BS12G_PUNCH);
        bs12_set_clip(g, GC_RP_REMOVE_BACK_HERALD, 0.1f);
        b->events |= BS12E_ARM_UP;
        break;
    case 2:  /* StateSwingDownHerald */
        bs12_state(g, BS12G_SWING);
        bs12_set_clip(g, GC_SD_REMOVE_HERALD, 0.1f);
        b->events |= BS12E_ARM_UP;
        break;
    default:  /* StateClusterMissileHerald */
        bs12_state(g, BS12G_CLUSTER);
        bs12_set_clip(g, GC_MISSILE_HERALD, 0.1f);
        b->events |= BS12E_MISSILE_OPEN;
        break;
    }
}

static inline void bs12_rush(FactoryBs12 *b, Player *p, EffectWorld *fx, float dt) {
    Bs12Guardian *g = &b->g;
    switch (g->seq) {
    case 0:  /* RushHeraldStart */
        if (bs12_clip_done(b)) {
            bs12_seq(g, 1);
            bs12_set_clip(g, GC_RUSH_HERALD, 0.1f);
            bs12_belt(b, 1, 3, 4);
            b->events |= BS12E_TACKLE2;
            if (fx && g->fx_dash < 0 && b->fx_id[BS12F_DASH] >= 0) g->fx_dash = fx_spawn(fx, b->fx_id[BS12F_DASH], b->sockets[7]);
        }
        break;
    case 1:  /* RushHerald: Sleep(RushHeraldTime) */
        if (g->seq_t >= BS12_RUSH_HERALD) {
            bs12_seq(g, 2);
            bs12_set_clip(g, GC_RUSH_MOVE_HERALD, 0.1f);
        }
        break;
    case 2:
        if (bs12_clip_done(b)) {
            bs12_seq(g, 3);
            bs12_set_clip(g, GC_RUSH_MOVE_START, 0.1f);
            g->speed = 0.0f;
        }
        break;
    case 3:  /* RushMoveStart / RushMove: UpdateRushMove (half the acceleration when weakened) */
    case 4:
        if (g->seq == 3 && bs12_clip_done(b)) bs12_set_clip(g, GC_RUSH_MOVE, 0.1f), g->seq = 4;
        {
            const float scale = g->weak_t > 0.0f ? 0.5f : 1.0f;
            g->speed = fminf(g->speed + scale * BS12_RUSH_ACCEL * dt, scale * BS12_RUSH_SPEED);
        }
        g->y -= g->speed * dt;
        if (g->y - BS12_RUSH_RANGE < b->left) {
            g->y = b->left + BS12_RUSH_RANGE;
            g->speed = 0.0f;
            bs12_shake(b, 1);
            b->events |= BS12E_WALL;
            bs12_belt(b, 1, 4, 0);
            bs12_kill_effect(fx, &g->fx_dash);
            bs12_seq(g, 5);
            bs12_set_clip(g, GC_RUSH_MOVE_END, 0.1f);
        }
        break;
    case 5:  /* RushMoveEnd */
        if (bs12_clip_done(b)) {
            bs12_seq(g, 6);
            bs12_set_clip(g, GC_MOVE_BACK_START, 0.1f);
            bs12_belt(b, -1, 0, 1);
            g->speed = 0.0f;
        }
        break;
    case 6:  /* MoveBackStart / MoveBack: UpdateAfterRushMove */
    case 7:
        if (g->seq == 6 && bs12_clip_done(b)) bs12_set_clip(g, GC_MOVE_BACK, 0.1f), g->seq = 7;
        g->speed = fminf(g->speed + BS12_BACK_ACCEL * dt, BS12_BACK_SPEED);
        g->y += g->speed * dt;
        if (g->y >= g->base_y) {
            g->y = g->base_y;
            bs12_belt(b, 1, 4, 0);
            bs12_seq(g, 8);
            bs12_set_clip(g, GC_MOVE_BACK_END, 0.1f);
        }
        break;
    case 9:  /* StateKnockBack */
        g->speed = fminf(g->speed + 2000.0f * dt, 2000.0f);
        g->y = fminf(g->y + g->speed * dt, g->base_y);
        g->vz -= BS12_GRAVITY * dt;
        g->z += g->vz * dt;
        if (g->z <= b->floor + BS12G_HALF) {
            g->z = b->floor + BS12G_HALF;
            g->vz = g->speed = 0.0f;
            bs12_belt(b, 1, 4, 0);
            bs12_seq(g, 10);
            bs12_set_clip(g, GC_DAMAGE_RETURN, 0.1f);
        }
        break;
    case 10:  /* StateKnockBackEnd */
        if (g->seq_t >= 0.2f + bs12_clip_length(b, GC_DAMAGE_RETURN)) {
            if (g->rush_left > 0) {
                bs12_seq(g, 3);
                bs12_set_clip(g, GC_RUSH_MOVE_START, 0.1f);
                bs12_belt(b, 1, 3, 4);
                if (b->fx_id[BS12F_DASH] >= 0) g->fx_dash = bs12_spawn(b, fx, BS12F_DASH, g->y, g->z, 1.0f);
            } else {
                bs12_seq(g, 6);
                bs12_set_clip(g, GC_MOVE_BACK_START, 0.1f);
                bs12_belt(b, -1, 0, 1);
            }
        }
        break;
    default:  /* MoveBackEnd */
        if (bs12_clip_done(b)) bs12_stay(b);
        break;
    }
    (void)p;
}

static inline void bs12_punch(FactoryBs12 *b, Player *p, EffectWorld *fx, float dt) {
    Bs12Guardian *g = &b->g;
    Bs12Arm *l = &g->arm[0], *r = &g->arm[1];
    const float *body = b->sockets[5];
    for (int a = 0; a < 2; a++)
        if (g->arm[a].phase != BS12A_ATTACHED) bs12_arm_punch(b, p, fx, a, dt);
    switch (g->seq) {
    case 0:  /* DetachRArmHerald */
        if (bs12_clip_done(b)) {
            bs12_seq(g, 1);
            bs12_set_clip(g, GC_RP_REMOVE_BACK, 0.1f);
            bs12_arm_detach(b, 1);
            r->target[0] = 0, r->target[1] = body[1] - 700.0f, r->target[2] = body[2] + 700.0f;
            bs12_arm_phase(r, BS12A_TO_POINT);
            b->events |= BS12E_ARM_OPEN;
        }
        break;
    case 1:  /* DetachRArm: waits R_Arm.bFinState */
        if (bs12_clip_done(b) && r->phase == BS12A_WAIT) {
            bs12_seq(g, 2);
            bs12_set_clip(g, GC_RP_REMOVE_FRONT_HERALD, 0.1f);
        }
        break;
    case 2:  /* DetachLArmHerald */
        if (bs12_clip_done(b)) {
            bs12_seq(g, 3);
            bs12_set_clip(g, GC_RP_REMOVE_FRONT, 0.1f);
            bs12_arm_detach(b, 0);
            l->target[0] = 0, l->target[1] = body[1] - 450.0f, l->target[2] = body[2] + 60.0f;
            if (l->target[2] > l->pos[2] - 120.0f) l->target[2] = l->pos[2] - 120.0f;
            /* port: the fist sweeps the belt (its mesh hangs below the actor; Beck jumps over it) */
            l->target[2] = fminf(l->target[2], b->floor + 100.0f);
            bs12_arm_phase(l, BS12A_TO_POINT);
            b->events |= BS12E_ARM_OPEN;
        }
        break;
    case 3:  /* DetachLArm */
        if (bs12_clip_done(b) && l->phase == BS12A_WAIT) {
            bs12_seq(g, 4);
            bs12_set_clip(g, GC_STAY, 0.2f);
            bs12_belt(b, -1, 2, 1);  /* MoveFloorSpeedForRocketPunch */
            bs12_arm_phase(l, BS12A_HERALD);
            l->clip = GC_FRONT_HERALD, l->clip_t = 0.0f;
            b->events |= BS12E_ARM_HERALD;
        }
        break;
    case 4:
        if (r->phase == BS12A_WAIT && l->phase == BS12A_ATTACK) bs12_arm_phase(r, BS12A_AIM);
        if (r->phase == BS12A_AIM && l->phase == BS12A_WAIT) {
            bs12_arm_phase(r, BS12A_HERALD);
            r->vertical = 1;
            r->clip = GC_BACK_HERALD, r->clip_t = 0.0f;
            b->events |= BS12E_ARM_HERALD;
            bs12_seq(g, 9);
        }
        break;
    case 9:
        if (r->phase != BS12A_WAIT) break;
        r->vertical = 0;
        if (++g->punch_pass == 1) {
            bs12_seq(g, 4);
            bs12_arm_phase(l, BS12A_HERALD);
            l->clip = GC_FRONT_HERALD, l->clip_t = 0.0f;
            b->events |= BS12E_ARM_HERALD;
            break;
        }
        bs12_belt(b, 1, 4, 0);
        bs12_seq(g, 5);
        bs12_set_clip(g, GC_RP_ATTACH_BACK_HERALD, 0.1f);
        bs12_arm_phase(r, BS12A_HOME);
        break;
    case 5:  /* AttachRArmHerald */
        if (bs12_clip_done(b) && r->phase == BS12A_ATTACHED) {
            bs12_seq(g, 6);
            bs12_set_clip(g, GC_RP_ATTACH_BACK, 0.1f);
        }
        break;
    case 6:  /* AttachRArm */
        if (bs12_clip_done(b)) {
            bs12_seq(g, 7);
            bs12_set_clip(g, GC_RP_ATTACH_FRONT_HERALD, 0.1f);
            bs12_arm_phase(l, BS12A_HOME);
        }
        break;
    case 7:  /* AttachLArmHerald: waits the L arm */
        if (bs12_clip_done(b) && l->phase == BS12A_ATTACHED) {
            bs12_seq(g, 8);
            bs12_set_clip(g, GC_RP_ATTACH_FRONT, 0.1f);
        }
        break;
    default:  /* AttachLArm, Sleep(AfterRocketPunchStayTime) */
        if (bs12_clip_done(b)) bs12_after(b);
        break;
    }
}

static inline void bs12_swing(FactoryBs12 *b, Player *p, EffectWorld *fx, float dt) {
    Bs12Guardian *g = &b->g;
    for (int a = 0; a < 2; a++)
        if (g->arm[a].phase != BS12A_ATTACHED && g->arm[a].phase != BS12A_HOME) bs12_arm_swing(b, p, fx, a, dt);
    switch (g->seq) {
    case 0:  /* SwingDownHerald */
        if (bs12_clip_done(b)) {
            bs12_seq(g, 1);
            bs12_set_clip(g, GC_SD_REMOVE, 0.1f);
        }
        break;
    case 1:  /* SwingDownDetachArm */
        if (bs12_clip_done(b)) {
            bs12_seq(g, 2);
            bs12_set_clip(g, GC_SD_REMOVE_END, 0.1f);
            /* FinDetachArm: End = body + SwingDownRelativeVec, the arms SwingDownArmRangeY apart */
            const float *body = b->sockets[5];
            for (int a = 0; a < 2; a++) {
                Bs12Arm *arm = &g->arm[a];
                bs12_arm_detach(b, a);
                arm->target[0] = 0;
                arm->target[1] = body[1] - 700.0f + (a ? -60.0f : 60.0f);
                arm->target[2] = body[2] + 800.0f;
                bs12_arm_phase(arm, BS12A_SWING_UP);
            }
            b->events |= BS12E_ARM_BOTH_UP;
        }
        break;
    case 2:  /* SwingDownFinDetachArm */
        if (bs12_clip_done(b)) {
            bs12_seq(g, 3);
            bs12_set_clip(g, GC_STAY, 0.2f);
            bs12_belt(b, 1, 2, 2);  /* MoveFloorSpeedForSwingDown */
        }
        break;
    case 3:  /* SwingDownAttack: waits both arms */
        if (g->arm[0].phase == BS12A_HOME && g->arm[1].phase == BS12A_HOME) {
            bs12_belt(b, 1, 4, 0);
            g->arm[0].phase = g->arm[1].phase = BS12A_ATTACHED;
            b->events |= BS12E_DOCKING;
            bs12_seq(g, 4);
            bs12_set_clip(g, GC_SD_ATTACH_HERALD, 0.1f);
        }
        break;
    case 4:
        if (bs12_clip_done(b)) {
            bs12_seq(g, 5);
            bs12_set_clip(g, GC_SD_ATTACH, 0.1f);
            b->events |= BS12E_ARM_DOWN;
        }
        break;
    default:
        if (bs12_clip_done(b)) bs12_after(b);
        break;
    }
}

/* AttackClusterMissile's FallMissile label: CreateFallMissile, LastFireNumCluster - 1, then Span (phases 0 / 1, the
   end of phase 2), Span2 (the next shot) or the end. */
static inline void bs12_cluster_fall(FactoryBs12 *b, EffectWorld *fx, const Player *p) {
    Bs12Guardian *g = &b->g;
    bs12_fall_missiles(b, fx, p);
    if (g->cluster_left > 0) g->cluster_left--;
    g->cluster_next = g->cluster_phase < 2 || (g->cluster_phase == 2 && g->cluster_left < 1) ? 0
                    : g->cluster_left > 0 ? 1 : 2;
}

/* StateClusterMissileHerald -> StateFireClusterMissile (R, FireClusterSpan, L) -> StateAttackClusterMissile ->
   StateClusterMissileReturn. */
static inline void bs12_cluster(FactoryBs12 *b, Player *p, EffectWorld *fx, float dt) {
    Bs12Guardian *g = &b->g;
    switch (g->seq) {
    case 0:
        if (bs12_clip_done(b)) {
            bs12_seq(g, 1);
            bs12_set_clip(g, GC_MISSILE, 0.1f);
            bs12_fire_cluster(b, fx, 0);
            g->fired = 1;
        }
        break;
    case 1:
        if (g->fired == 1 && g->seq_t >= BS12_FIRE_SPAN) {
            bs12_fire_cluster(b, fx, 1);
            g->fired = 2;
        }
        if (g->fired == 2 && bs12_clip_done(b)) {
            for (int i = 0; i < BS12_MISSILES; i++)
                if (b->missiles[i].kind == 1) return;
            bs12_seq(g, 2);
            bs12_belt(b, 1, 2, 2);  /* ChangeMoveFloor(1) */
            g->cluster_phase = 0, g->cluster_left = 0;
            g->missiles_broken = 0;
            g->cluster_t = 0.0f;
            bs12_cluster_fall(b, fx, p);
        }
        break;
    case 2: {  /* AttackClusterMissile: Span / Span2 / FallMissile */
        if (g->cluster_next == 2) {
            bs12_seq(g, 3);
            break;
        }
        g->cluster_t += dt;
        const float span = g->cluster_next == 0 && g->cluster_phase < 2 ? BS12_FALL_SPAN : BS12_FIRE_STEP;
        if (g->cluster_t < span) break;
        g->cluster_t -= span;
        if (g->cluster_next == 0) {  /* Span: the next phase, its belt and body move */
            g->cluster_phase++;
            g->cluster_left = g->cluster_phase == 2 ? BS12_CLUSTER_SHORT * 7 : BS12_CLUSTER_LONG * 7;
            bs12_belt(b, g->cluster_phase % 2 ? -1 : 1, 2, g->cluster_phase % 2 ? 1 : 2);
            bs12_set_clip(g, g->cluster_phase % 2 ? GC_MOVE_BACK : GC_MOVE_FRONT, 0.2f);
        }
        bs12_cluster_fall(b, fx, p);
        break;
    }
    case 3:  /* Sleep(3), the belt stops, Sleep(1) */
        if (g->seq_t >= 3.0f && b->belt != 4) bs12_belt(b, 1, 4, 0), bs12_set_clip(g, GC_STAY, 0.2f);
        if (g->seq_t >= 4.0f) {
            bs12_seq(g, 4);
            bs12_set_clip(g, GC_MISSILE_RETURN, 0.1f);
            b->events |= BS12E_MISSILE_CLOSE;
        }
        break;
    default:
        if (bs12_clip_done(b)) {
            bs12_after(b);
        }
        break;
    }
}

/* The parts explode (ExplosionEffect per part, DisappearSoundCue); StateCanotActive keeps the ground work. */
static inline void bs12_break_down(FactoryBs12 *b, EffectWorld *fx) {
    Bs12Guardian *g = &b->g;
    bs12_spawn(b, fx, BS12F_BREAK_BUST, b->sockets[5][1], b->sockets[5][2] + 150.0f, 1.0f);
    bs12_spawn(b, fx, BS12F_BREAK_LEG, b->sockets[4][1], b->sockets[4][2], 1.0f);
    for (int a = 0; a < 2; a++) {
        float at[3];
        if (g->arm[a].phase == BS12A_ATTACHED) bs12_arm_socket(b, a, at);
        else memcpy(at, g->arm[a].pos, sizeof(at));
        bs12_spawn(b, fx, BS12F_BREAK_ARM, at[1], at[2], 1.0f);
        g->arm[a].phase = BS12A_ATTACHED;
        g->arm[a].clip = -1;
        bs12_jets(b, fx, a, 0);
    }
    b->events |= BS12E_DISAPPEAR;
    g->parts = 0;
    bs12_kill_effect(fx, &g->fx_dash);
    bs12_kill_effect(fx, &g->fx_light[0]);
    bs12_kill_effect(fx, &g->fx_light[1]);
    bs12_kill_effect(fx, &g->fx_weak);
    bs12_state(g, BS12G_BROKEN);
    bs12_set_clip(g, GC_STAY, 0.0f);
    g->speed = 0.0f;
    bs12_belt(b, -1, 0, 1);
    /* StateNextGuardianCreate: StartOpen */
    b->open = 1, b->shielded = 0;
    b->open_t = b->break_t = 0.0f;
    bs12_tower_clip(b, 1);
    bs12_window_effects(b, fx, 0, 1, 0);
    b->events |= BS12E_SHUTTER_OPEN;
    bs12r_start(b);  /* MovestartRobotArm(false), UpdateReCreateProgram */
}

static inline void bs12_tackle_counter(FactoryBs12 *b, Player *p, EffectWorld *fx) {
    Bs12Guardian *g = &b->g;
    if (!g->alive || p->character != PLAYER_BECK || p->weapon != PLAYER_WEAPON_MIC ||
        (g->state != BS12G_RUSH && g->state != BS12G_PUNCH && g->state != BS12G_SWING)) return;
    float boxes[3][4];
    int dirs[3];
    const int count = player_attack_boxes(p, boxes, dirs);
    for (int i = 0; i < count; i++) {
        if (g->state == BS12G_RUSH) {
            if (g->seq != 3 && g->seq != 4) return;
            const float *shield = b->sockets[8];
            const float bumper[4] = {shield[1] - 80.0f, shield[2] - 80.0f, shield[1] + 80.0f, shield[2] + 80.0f};
            const int head = (g->parts & BS12P_HEAD) && bs12_overlap(boxes[i], b->head_box);
            if (!head && (!(g->parts & BS12P_WAIST) || !bs12_overlap(boxes[i], bumper))) continue;
            --g->rush_left;
            g->vz = 500.0f;
            g->speed = 0.0f;
            bs12_seq(g, 9);
            bs12_set_clip(g, GC_DAMAGE, 0.1f);
            bs12_kill_effect(fx, &g->fx_dash);
            player_tackle_bump(p);
            return;
        }
        for (int a = 0; a < 2; a++) {
            if (g->arm[a].phase == BS12A_ATTACHED || !bs12_overlap(boxes[i], b->arm_box[a])) continue;
            Bs12Arm *arm = &g->arm[a];
            player_tackle_blow(p, p->facing, arm->pos[1], arm->pos[2]);
            bs12_award_fine_play(b, BS12_FINE_ARM);
            for (int k = 0; k < 2; k++) {
                Bs12Arm *part = &g->arm[k];
                if (part->phase == BS12A_ATTACHED) continue;
                if (k == a || g->state == BS12G_SWING) {
                    bs12_arm_phase(part, BS12A_BLOWN);
                    part->dir[1] = p->facing * 700.0f;
                    part->dir[2] = 500.0f;
                } else bs12_arm_phase(part, BS12A_HOME);
            }
            bs12_state(g, BS12G_ARM_RECOVER);
            bs12_belt(b, 1, 4, 0);
            return;
        }
    }
}

static inline void bs12_guardian_update(FactoryBs12 *b, Player *p, EffectWorld *fx, float dt) {
    Bs12Guardian *g = &b->g;
    if (!g->alive) return;
    g->t += dt, g->seq_t += dt, g->clip_t += dt;
    g->invincible = fmaxf(0.0f, g->invincible - dt);
    g->damage_light = fmaxf(0.0f, g->damage_light - dt);
    g->cluster_recast = fmaxf(0.0f, g->cluster_recast - dt);
    switch (g->state) {
    case BS12G_FALL: {
        if (g->fall_stop && g->z > BS12_Z + BS12_FALL_HERALD_DZ) {  /* EntryMove down to FallHeraldHeight */
            g->z = fmaxf(g->z - BS12_ENTRY_SPEED * dt, BS12_Z + BS12_FALL_HERALD_DZ);
            if (g->z <= BS12_Z + BS12_FALL_HERALD_DZ) bs12_state(g, BS12G_FALL_STOP);
            break;
        }
        const float old_z = g->z;
        g->vz -= BS12_GRAVITY * dt;
        g->z += g->vz * dt;
        if (b->step == BS12_FIGHT && !p->hidden) {
            const float crush[4] = {g->y - BS12G_RADIUS, fmaxf(b->floor, g->z - BS12G_HALF),
                                    g->y + BS12G_RADIUS, old_z + BS12G_HALF};
            float beck[4];
            player_box(p, beck);
            if (bs12_overlap(beck, crush)) player_kill(p, p->plane_x);
        }
        if (g->z - BS12G_HALF <= b->floor) {  /* Landed: LandingEffect, the landing sound, the big shake */
            g->z = b->floor + BS12G_HALF;
            g->vz = 0.0f;
            bs12_spawn(b, fx, BS12F_STAMP, g->y, b->floor, 1.0f);
            b->events |= BS12E_LAND;
            bs12_shake(b, 2);
            bs12_state(g, BS12G_LAND);
            bs12_set_clip(g, GC_LANDING, 0.1f);
            g->landed = 0;
        }
        break;
    }
    case BS12G_FALL_STOP:
        if (g->t >= 1.0f) bs12_state(g, BS12G_FALL);  /* ReFallTimer */
        break;
    case BS12G_LAND:
        if (!g->landed && g->t >= BS12_LANDING_TIME) g->landed = 1;  /* bLandingGuardian */
        if (b->step == BS12_FIGHT && bs12_clip_done(b)) bs12_stay(b);
        break;
    case BS12G_ENTRY:
        break;
    case BS12G_STAY:
        if (g->t >= BS12_STAY_TIME && b->step == BS12_FIGHT) bs12_start_attack(b);
        break;
    case BS12G_AFTER:
        if (g->t >= BS12_AFTER_ATTACK) {
            if (g->attack == 3) g->cluster_recast = BS12_CLUSTER_RECAST;
            bs12_stay(b);
        }
        break;
    case BS12G_RUSH:
        bs12_rush(b, p, fx, dt);
        break;
    case BS12G_PUNCH:
        bs12_punch(b, p, fx, dt);
        break;
    case BS12G_SWING:
        bs12_swing(b, p, fx, dt);
        break;
    case BS12G_ARM_RECOVER:
        for (int a = 0; a < 2; a++) {
            Bs12Arm *arm = &g->arm[a];
            if (arm->phase == BS12A_ATTACHED) continue;
            arm->t += dt;
            if (arm->phase == BS12A_BLOWN) {
                arm->dir[2] -= BS12_GRAVITY * dt;
                arm->pos[2] = fmaxf(b->floor + BS12_ARM_RADIUS, arm->pos[2] + arm->dir[2] * dt);
                arm->pos[1] = fmaxf(b->left, fminf(b->right, arm->pos[1] + arm->dir[1] * dt));
                if (arm->t >= 1.5f) bs12_arm_phase(arm, BS12A_HOME);
            } else {
                float socket[3];
                bs12_arm_socket(b, a, socket);
                arm->vertical = 0;
                arm->clip = -1;
                if (bs12_arm_move(arm, socket, BS12_ARM_MOVE, dt)) {
                    bs12_arm_phase(arm, BS12A_ATTACHED);
                    b->events |= BS12E_DOCKING;
                }
            }
        }
        if (g->arm[0].phase == BS12A_ATTACHED && g->arm[1].phase == BS12A_ATTACHED) bs12_stay(b);
        break;
    case BS12G_CLUSTER:
        bs12_cluster(b, p, fx, dt);
        break;
    case BS12G_DAMAGE:
        if (g->clip == GC_DAMAGE && bs12_clip_done(b)) bs12_set_clip(g, GC_DAMAGE_RETURN, 0.1f);
        else if (g->clip == GC_DAMAGE_RETURN && bs12_clip_done(b)) {
            if (g->head_health <= 0) bs12_break_down(b, fx);
            else if (g->arm[0].phase != BS12A_ATTACHED || g->arm[1].phase != BS12A_ATTACHED) {
                for (int a = 0; a < 2; a++)
                    if (g->arm[a].phase != BS12A_ATTACHED) bs12_arm_phase(&g->arm[a], BS12A_HOME);
                bs12_state(g, BS12G_ARM_RECOVER);
            }
            else if (g->absorb_retreat) {
                bs12_state(g, BS12G_RUSH);
                bs12_seq(g, 6);
                bs12_set_clip(g, GC_MOVE_BACK_START, 0.1f);
                bs12_belt(b, -1, 0, 1);
            } else bs12_stay(b);
        }
        break;
    case BS12G_BROKEN:  /* StateCanotActive: back to BaseLocationY at AfterRushAccel */
        g->clip_t = 0.0f;
        if (g->y < g->base_y) {
            g->speed = fminf(g->speed + BS12_BACK_ACCEL * dt, BS12_BACK_SPEED);
            g->y = fminf(g->y + g->speed * dt, g->base_y);
            if (g->y >= g->base_y) bs12_belt(b, 1, 4, 0);
        } else if (b->belt != 4) bs12_belt(b, 1, 4, 0);
        break;
    default:
        break;
    }
    for (int a = 0; a < 2; a++) {
        Bs12Arm *arm = &g->arm[a];
        const int flying = arm->phase != BS12A_ATTACHED && arm->phase != BS12A_WAIT && arm->phase != BS12A_LANDED &&
                           arm->phase != BS12A_BLOWN;
        bs12_jets(b, fx, a, flying && g->state != BS12G_BROKEN);
        /* The fist turns down for the swing, along its dive for the R arm's punch, back level otherwise. */
        float goal = 0.0f;
        if (arm->vertical) goal = -1.5707963f;
        else if (g->state == BS12G_PUNCH && a && (arm->phase == BS12A_ATTACK || arm->phase == BS12A_LANDED ||
                                                  arm->phase == BS12A_HERALD))
            goal = arm->phase == BS12A_HERALD ? arm->angle : atan2f(arm->dir[2], -arm->dir[1]);
        const float step = 4.0f * dt;
        arm->angle += fmaxf(-step, fminf(step, goal - arm->angle));
        if (arm->phase == BS12A_ATTACHED) arm->angle = 0.0f;
    }
    /* The head's weaken (HealWeakenValue after the wait) */
    if (g->weak_t > 0.0f) {
        g->weak_t += dt;
        if (g->weak_t >= BS12_WEAKEN_WAIT + g->recover_t) {
            g->recover_t += 1.0f;
            if ((g->weaken -= BS12_HEAD_HEAL) <= 0.0f) {
                g->weaken = g->weak_t = 0.0f;
                bs12_kill_effect(fx, &g->fx_weak);
            }
        }
    }
}

/* ---------------------------------------------------------------------------------------------------------------
   The scene and the fight. */

static inline void bs12_teleport(Player *p, float y, float z, int facing) {
    p->y = p->previous_y = y;
    p->z = p->previous_z = z;
    p->vy = p->vz = 0.0f;
    p->facing = facing;
}

/* The card's clock (card_t) from BossNotifyState 5: the zoom's Interp, the movie with its Delay, the white fade. */
static inline float bs12_card_start(const FactoryBs12 *b) { (void)b; return BS12_CARD_ZOOM; }
static inline float bs12_card_white(const FactoryBs12 *b) { return bs12_card_start(b) + BS12_CARD_HOLD + BS12_CARD_FADE; }

/* Starts BossBattleDemo_Begin (the stage goal box). */
static inline void factory_bs12_start(FactoryBs12 *b, StageDialogueRun *dialogue, AudioMixer *mixer) {
    if (!b->loaded || b->step != BS12_IDLE) return;
    b->step = BS12_INTRO;
    b->scene = BS12S_DOOR, b->scene_t = 0.0f;
    b->door_open = 1;
    b->events |= BS12E_DOOR_MOVE;
    b->music = 1;  /* the caller switches to the global music bank */
    if (dialogue) {
        stage_dialogue_rearm(dialogue, mixer, 18);
        stage_dialogue_rearm(dialogue, mixer, 19);
    }
}

/* Each frame after crates_update and before factory_update: the boss room. Returns the walls it adds (the closed
   boss door, the guardian's body and the ClaerWall over it, or its broken ground work). */
static inline int factory_bs12_update(FactoryBs12 *b, Player *p, Level *lv, EffectWorld *fx, StageDialogueRun *dialogue,
                                      TutorialBoss *card, AudioMixer *mixer, const StartEffect *movie,
                                      float walls[][4], int max, float dt) {
    b->events = 0;
    b->absorb_level = -1;
    b->beck_teleport = 0;
    p->grid.walk_surfaces = NULL;
    p->grid.walk_surface_count = 0;
    p->grid.cryo_pass_walk_surfaces = p->grid.cryo_guardian_wall_set = 0;
    p->grid.shot_opening_count = 0;
    if (!b->loaded) return 0;
    const int alive = p->dead_time <= 0.0f;
    if (b->step != BS12_IDLE && b->step != BS12_DONE && player_has_event(p, PEV_RESPAWN)) {
        factory_bs12_reset(b, fx);
        b->music = 2;  /* back to the stage's music */
        if (dialogue) stage_dialogue_cancel_boss(dialogue);
    }
    b->t += dt;
    b->clip_t += dt;
    b->invincible = fmaxf(0.0f, b->invincible - dt);
    b->shake = fmaxf(0.0f, b->shake - dt);
    const float prev_door = b->door_t;
    b->door_t = fminf(fmaxf(b->door_t + (b->door_open ? dt : -dt), 0.0f), b->gm38_len);
    if (!b->door_open && prev_door > 0.0f && b->door_t <= 0.0f) b->events |= BS12E_DOOR_CLOSE;
    /* Tower clips: OpenStart -> Open, Damage back to Stay / Open, OpenEnd -> Stay */
    if (b->clip == 1 && b->clip_t >= b->tower_len[1]) bs12_tower_clip(b, 2);
    if (b->clip == 3 && b->clip_t >= b->tower_len[3]) bs12_tower_clip(b, 0);
    if (b->clip == 4 && b->clip_t >= b->tower_len[4]) bs12_tower_clip(b, b->open ? 2 : 0);
    if (b->damage_t > 0.0f && (b->damage_t -= dt) <= 0.0f) bs12_window_effects(b, fx, !b->open, b->open, 0);
    Bs12Guardian *g = &b->g;
    switch (b->step) {
    case BS12_IDLE:
        break;
    case BS12_INTRO: {
        b->scene_t += dt;
        switch (b->scene) {
        case BS12S_DOOR:  /* OpenBossDoor; Delay_6 (1 s) -> Beck walks to Note_31 */
            if (b->scene_t >= 1.0f) b->scene = BS12S_WALK, b->scene_t = 0.0f;
            break;
        case BS12S_WALK:
            if (p->y >= BS12_WALK_Y - 4.0f || b->scene_t >= 4.0f) {  /* CloseBossDoor, NotifyStartFade */
                b->door_open = 0;
                b->events |= BS12E_DOOR_MOVE;
                b->scene = BS12S_BLACK, b->scene_t = 0.0f;
            }
            break;
        case BS12S_BLACK:
            b->black = fminf(1.0f, b->scene_t / BS12_FADE);
            if (b->scene_t >= BS12_FADE) {  /* Dr. White, CameraActor_5, Beck at Note_31; fade in with the Interp */
                bs12_teleport(p, BS12_WALK_Y, b->floor, 1);
                b->beck_teleport = 1;
                b->scene = BS12S_SCENE, b->scene_t = 0.0f;
                b->interp_t = 0.0f;
                b->white_visible = 1;
                bs12_window_effects(b, fx, 1, 0, 0);
            }
            break;
        case BS12S_SCENE: {
            b->black = fmaxf(0.0f, 1.0f - b->scene_t / BS12_FADE);
            if (b->scene_t >= BS12_FADE && b->music == 0 && card) {
                boss_music(card, mixer, "intro");  /* Cue_BGM_INTRO with the fade's end */
                b->music = -1;
            }
            const float prev = b->interp_t;
            b->interp_t += dt;
            if (prev < BS12_INTRO_BOOT && b->interp_t >= BS12_INTRO_BOOT) {  /* Boss_Boot: BossNotifyState 1 */
                b->notify = 1;
                bs12_create_guardian(b, fx, 0);
                bs12_window_effects(b, fx, 0, 1, 0);
            }
            if (b->notify == 1 && g->state == BS12G_LAND && g->landed) {  /* BossAppearingAfter */
                bs12_window_effects(b, fx, 1, 0, 0);
                bs12_state(g, BS12G_ENTRY);
                bs12_set_clip(g, GC_APPEAR_STAY, 0.4f);
                b->notify = -2;
                b->scene_t = 0.0f;
            }
            if (b->notify == -2 && g->t >= 0.5f) {  /* Sleep(0.5), BossNotifyState 2 -> MS0018 */
                b->notify = 2;
                if (dialogue) stage_dialogue_trigger(dialogue, 18);
            }
            if (b->notify == 2 && dialogue && !stage_dialogue_busy(dialogue, 18) && !stage_dialogue_busy(dialogue, 19)) {
                b->notify = 4;  /* BossStartBattle */
                bs12_set_clip(g, GC_APPEAR_POSE_HERALD, 0.1f);
                g->t = 0.0f;
            }
            if (b->notify == 2 && !dialogue) b->notify = 4, bs12_set_clip(g, GC_APPEAR_POSE_HERALD, 0.1f), g->t = 0.0f;
            if (b->notify == 4 && g->t >= 0.5f) {
                bs12_set_clip(g, GC_APPEAR_POSE, 0.1f);
                b->notify = 5;
                b->scene = BS12S_CARD, b->scene_t = 0.0f;
                b->card_t = 0.0f;
                if (card) boss_play(card, mixer, BOSS_CUE_ZOOM);
                b->card_frame = -2;
            }
            break;
        }
        case BS12S_CARD: {
            b->card_t += dt;
            const float start = bs12_card_start(b), white = bs12_card_white(b);
            if (b->card_t >= start && b->card_t < white) {
                if (b->card_frame < 0 && card) boss_music(card, mixer, "boss_appear");
                const int frame = (int)((b->card_t - start) * (movie && movie->fps > 0 ? movie->fps : 60));
                if (movie && card) for (int f = b->card_frame < 0 ? 0 : b->card_frame + 1; f <= frame && f < (int)movie->frame_count; f++)
                    for (int k = 0; k < 4; k++) if (movie->frames[f].events & (1u << k)) boss_play(card, mixer, BOSS_CUE_ENCOUNTER + k);
                b->card_frame = frame;
            }
            if (b->card_t >= white - BS12_CARD_FADE && !(b->events & BS12E_WHITE) && b->white <= 0.0f)
                b->events |= BS12E_WHITE;
            b->white = b->card_t < white - BS12_CARD_FADE ? 0.0f : fmaxf(0.0f, 1.0f - fabsf(b->card_t - white) / BS12_CARD_FADE);
            if (b->card_t >= white) {  /* SetBossReady: Beck at Note_3, Dr. White gone, BossNotifyState 6 */
                if (card) boss_stop(card, mixer, BOSS_CUE_ENCOUNTER);
                b->card_frame = -1;
                bs12_teleport(p, BS12_BECK_Y, b->floor, 1);
                b->beck_teleport = 1;
                b->white_visible = 0;
                b->notify = 6;
                bs12_set_clip(g, GC_STAY, 0.1f);
                bs12_state(g, BS12G_ENTRY);
                b->scene = BS12S_READY, b->scene_t = 0.0f;
            }
            break;
        }
        default:  /* the white fade back, BossNotifyState 7 */
            b->white = fmaxf(0.0f, 1.0f - b->scene_t / BS12_CARD_FADE);
            if (b->scene_t >= BS12_CARD_FADE) {
                b->white = 0.0f;
                b->notify = 7;
                b->step = BS12_FIGHT;
                if (card) boss_music(card, mixer, "boss");
                bs12_stay(b);
                b->shielded = 1;
            }
            break;
        }
        break;
    }
    case BS12_FIGHT:
        bs12_shots(b, p, fx);
        if (alive && !p->hidden) bs12_tackle_counter(b, p, fx);
        /* The head's resorption: Beck dashes into the weakened head */
        if (g->alive && g->weak_t > 0.0f && bs12_head_damageable(g) && alive &&
            (p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE)) {
            float beck[4], reach[4];
            player_box(p, beck);
            memcpy(reach, b->head_box, sizeof(reach));
            reach[0] -= 60.0f, reach[2] += 60.0f, reach[1] -= 60.0f, reach[3] += 60.0f;
            if (p->character == PLAYER_BECK ? bs12_beck_resorption_hit(p, b->head_box) : bs12_overlap(beck, reach)) {
                b->absorb_level = enemy_resorption_level(g->weak_t);
                memcpy(b->absorb_pos, b->sockets[0], sizeof(b->absorb_pos));
                if (fx && b->fx_id[BS12F_ABSORB] >= 0) fx_spawn(fx, b->fx_id[BS12F_ABSORB], b->absorb_pos);
                b->events |= BS12E_ABSORB;
                g->head_health -= (int)g->weaken;
                g->weaken = g->weak_t = 0.0f;
                bs12_kill_effect(fx, &g->fx_weak);
                if (g->state == BS12G_RUSH && (g->seq == 3 || g->seq == 4))
                    bs12_award_fine_play(b, BS12_FINE_RUSH);
                g->absorb_retreat = g->state == BS12G_RUSH && g->seq >= 3 && g->seq <= 7;
                g->head_health = g->head_health > 0 ? g->head_health : 0;
                g->speed = 0.0f;
                g->vz = 0.0f;
                g->z = b->floor + BS12G_HALF;
                bs12_belt(b, 1, 4, 0);
                bs12_kill_effect(fx, &g->fx_dash);
                bs12_state(g, BS12G_DAMAGE);
                bs12_set_clip(g, GC_DAMAGE, 0.1f);
            }
        }
        /* The tower's resorption while open */
        float window[4];
        bs12_window_box(window);
        if (b->open && b->weak_t > 0.0f && alive && (p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE) &&
            (p->character == PLAYER_BECK ? bs12_beck_resorption_hit(p, window) :
             fabsf(p->y - BS12_Y) < BS12_ABSORB_RADIUS + BS12_RADIUS &&
             fabsf(p->z + 64.0f - BS12_Z) < BS12_ABSORB_RADIUS + BS12_HALF)) {
            const int damage = (int)b->weaken;
            b->absorb_level = enemy_resorption_level(b->weak_t);
            b->absorb_pos[0] = 0.0f, b->absorb_pos[1] = BS12_Y, b->absorb_pos[2] = BS12_Z;
            if (fx && b->fx_id[BS12F_ABSORB] >= 0) fx_spawn(fx, b->fx_id[BS12F_ABSORB], b->absorb_pos);
            b->events |= BS12E_ABSORB;
            b->weaken = b->weak_t = 0.0f;
            b->invincible = 0.1f;
            b->health -= damage;
            if (!b->force_cluster_done && b->health <= BS12_HEALTH / 2) b->force_cluster = b->force_cluster_done = 1;
            if (b->health <= 0) {  /* BossBeforeDying */
                b->health = 0;
                b->open = 0;
                bs12_guardian_effects_off(b, fx);
                bs12_missiles_clear(b, fx);
                bs12_window_effects(b, fx, 0, 0, 0);
                g->alive = 0;
                bs12_belt(b, 1, 4, 0);
                b->step = BS12_DYING, b->dying_t = 0.0f;
                break;
            }
        }
        if (b->weak_t > 0.0f) {
            b->weak_t += dt;
            if (b->weak_t >= BS12_WEAKEN_WAIT + b->recover_t) {
                b->recover_t += 1.0f;
                if ((b->weaken -= BS12_HEAL_WEAKEN) <= 0.0f) b->weaken = b->weak_t = 0.0f;
            }
        }
        bs12_guardian_update(b, p, fx, dt);
        /* StateNextGuardianCreate: the ground work goes after GuardianBreakDownTime, the new one once the program is
           done (StartClose, CreateGuardian(true)). */
        if (b->open) {
            b->open_t += dt;
            bs12r_update(b, dt);
            if (g->alive && g->state == BS12G_BROKEN && b->open_t >= b->tower_len[1] + BS12_BREAKDOWN_TIME) {
                bs12_spawn(b, fx, BS12F_BREAK_LEG, g->y, b->floor + 100.0f, 1.0f);
                bs12_guardian_effects_off(b, fx);
                g->alive = 0;
                b->events |= BS12E_DISAPPEAR;
                bs12_belt(b, 1, 4, 0);
            }
            if (b->rc.phase == BS12R_DONE && !g->alive) {
                b->open = 0, b->shielded = 1;
                b->rc.phase = BS12R_IDLE;
                bs12_tower_clip(b, 3);
                bs12_window_effects(b, fx, 1, 0, 0);
                b->damage_t = 0.0f;
                b->events |= BS12E_SHUTTER_CLOSE;
                bs12_create_guardian(b, fx, 1);
            }
        }
        break;
    case BS12_DYING:  /* SetGameSpeed(0.2), Sleep(0.5), the kill room */
        b->dying_t += dt;
        if (b->dying_t >= BS12_DYING_TIME && !b->finish_due) b->finish_due = 1;
        break;
    default:
        break;
    }
    bs12_missiles_update(b, p, fx, dt);
    for (int a = 0; a < 2; a++) {
        if (b->shockwave_time[a] <= 0.0f) continue;
        b->shockwave_time[a] = fmaxf(0.0f, b->shockwave_time[a] - dt);
        if (b->shockwave_time[a] > 0.4f || b->shockwave_time[a] <= 0.0f) continue;
        const float y = b->shockwave_y[a];
        const float wave[4] = {y - 400.0f, b->floor, y + 400.0f, b->floor + 200.0f};
        bs12_hurt(p, wave, BS12_SWING_DAMAGE);
    }
    if (b->step == BS12_INTRO) bs12_guardian_update(b, p, fx, dt);
    bs12_pose(b);
    bs12r_room_arms_update(&b->rc, dt);
    /* bLandingGuardian -> StateVSGuardian: MovestartRobotArm(true) */
    if (b->rc.room_left && !b->open && g->alive && g->state != BS12G_FALL && g->state != BS12G_FALL_STOP &&
        (g->state != BS12G_LAND || g->t >= BS12_LANDING_TIME))
        b->rc.room_left = 0, b->rc.room_t = 0.0f;
    if (b->rc.phase != BS12R_IDLE && b->rc.phase != BS12R_DONE) bs12r_pose(b);
    bs12_boxes(b);
    /* Lights, rush and wreck sparks follow their sockets. */
    if (g->alive && fx) {
        const int lit[2] = {(g->parts & BS12P_HEAD) != 0, (g->parts & BS12P_WAIST) != 0};
        const float *at[2] = {b->sockets[1], b->sockets[6]};
        for (int k = 0; k < 2; k++) {
            const int want = lit[k] ? (g->damage_light > 0.0f ? BS12F_LIGHT_DAMAGE : BS12F_LIGHT) : -1;
            if (want < 0) { bs12_kill_effect(fx, &g->fx_light[k]); continue; }
            if (g->fx_light[k] < 0 && b->fx_id[want] >= 0) g->fx_light[k] = fx_spawn(fx, b->fx_id[want], at[k]);
            if (g->fx_light[k] >= 0) fx_move(fx, g->fx_light[k], at[k]);
        }
        if (g->fx_weak >= 0) fx_move(fx, g->fx_weak, b->sockets[0]);
        if (g->fx_dash >= 0) fx_move(fx, g->fx_dash, b->sockets[7]);
        if (g->state == BS12G_BROKEN && b->fx_id[BS12F_STOPPAGE] >= 0) {
            float at[3], axes[9];
            memcpy(at, b->sockets[4], sizeof(at));
            const int framed = b->model && character_socket_frame(b->model, "West_Parts",
                (const float (*)[12])b->skin, b->g_model, at, axes);
            if (!fx_alive(fx, g->fx_stoppage)) g->fx_stoppage = fx_spawn(fx, b->fx_id[BS12F_STOPPAGE], at);
            if (g->fx_stoppage >= 0) {
                fx_move(fx, g->fx_stoppage, at);
                if (framed) {
                    /* West_Parts has relative pitch +90 and roll -90. */
                    const float rows[9] = {axes[6], axes[7], axes[8], -axes[0], -axes[1], -axes[2],
                                           -axes[3], -axes[4], -axes[5]};
                    fx_set_basis(fx, g->fx_stoppage, rows);
                }
            }
        }
    }
    /* Contact: the head (Damage 4), the body; the rushing ground work pushes Beck along. */
    if (g->alive && b->step == BS12_FIGHT && g->parts) {
        bs12_hurt(p, b->head_box, BS12_HEAD_DAMAGE);
        const float body[4] = {g->y - BS12G_RADIUS + 60.0f, b->floor + 160.0f, g->y + BS12G_RADIUS, b->floor + 560.0f};
        bs12_hurt(p, body, BS12_PART_DAMAGE);
    }
    /* The belt: MN9MoveFloorVolume speed level and direction */
    if (lv && b->belt_floor >= 0 && b->belt_floor < (int)lv->move_floor_count)
        lv->move_floors[b->belt_floor].speed = b->belt < 4 ? (float)b->belt_dir * bs12_belt_speeds[b->belt] : 0.0f;
    /* Loops */
    b->loops = 0;
    if ((b->step == BS12_INTRO && b->notify == 1) || b->open) b->loops |= 1u << BS12L_ALARM;
    if (g->alive && g->state == BS12G_RUSH && g->seq >= 1 && g->seq <= 4) b->loops |= 1u << BS12L_SPARK;
    if (g->alive && g->state == BS12G_BROKEN) b->loops |= 1u << BS12L_ELECTRIC;
    if (g->alive && b->caterpillar) b->loops |= 1u << (b->caterpillar >= 3 ? BS12L_MOVE_FAST : BS12L_MOVE_SLOW);
    if (b->belt < 4) b->loops |= 1u << (b->belt == 3 ? BS12L_BELT_FAST : b->belt == 0 ? BS12L_BELT_SLOW : BS12L_BELT_NORMAL);
    for (int a = 0; g->alive && a < 2; a++)
        if (g->arm[a].phase == BS12A_ATTACK) b->loops |= 1u << BS12L_ARM;
    /* Walls: the boss door while closed, the guardian (its ClaerWall up to the ceiling) or its ground work */
    int n = 0;
    if (g->alive && g->state == BS12G_BROKEN) {
        /* Side profile of the raised Bs12_Body1 frame. It supports Beck without filling the open frame for shots. */
        const float y = g->y, deck = b->floor + BS12G_PLATFORM, rail = b->floor + BS12G_RAIL_TOP;
        const float surfaces[3][4] = {{y - 125, deck, y + 10, rail},
                                      {y + 10, rail, y + 190, rail},
                                      {y + 190, rail, y + 290, deck}};
        memcpy(b->wreck_surfaces, surfaces, sizeof(surfaces));
        p->grid.walk_surfaces = (const float (*)[4])b->wreck_surfaces;
        p->grid.walk_surface_count = 3;
        p->grid.cryo_pass_walk_surfaces = 1;
    }
    if (n < max && b->door_t < 0.5f * b->gm38_len && fabsf(p->y - BS12_DOOR_Y) < 3000.0f) {
        walls[n][0] = BS12_DOOR_Y - BS12_DOOR_HALF_Y, walls[n][1] = b->door_floor + BS12_DOOR_Z0;
        walls[n][2] = BS12_DOOR_Y + BS12_DOOR_HALF_Y, walls[n][3] = b->door_floor + BS12_DOOR_Z1;
        n++;
    }
    if (n < max && g->alive && g->state != BS12G_FALL && g->state != BS12G_FALL_STOP) {
        const float top = g->parts ? b->ceiling : b->floor + BS12G_PLATFORM;
        walls[n][0] = g->y - BS12G_RADIUS, walls[n][1] = b->floor - 8.0f;
        walls[n][2] = g->y + BS12G_RADIUS, walls[n][3] = top;
        /* This box merges GroundWork and its MN9PlayerOnlyVolume_Bs12, not an arena wall. */
        p->grid.cryo_guardian_wall_set = 1;
        memcpy(p->grid.cryo_guardian_wall, walls[n], sizeof(walls[n]));
        if (b->step == BS12_FIGHT && bs12_head_damageable(g)) bs12_shot_opening(&p->grid, walls[n], b->head_box);
        /* The rush wall pushes Beck; the ground work's lethal hit belongs to the falling entry. */
        if (alive && g->parts && p->y + 34.0f > walls[n][0] && p->y - 34.0f < walls[n][2] && p->z < top) {
            p->y = p->previous_y = fmaxf(walls[n][0] - 34.5f, b->left + 34.0f);
            if (g->state == BS12G_RUSH && (g->seq == 3 || g->seq == 4) && g->speed > 0.0f &&
                player_vulnerable(p) && !p->hidden)
                player_hurt(p, BS12_HEAD_DAMAGE, g->y);
        }
        n++;
    }
    /* The tower (bWorldGeometry, its mesh blocking): RightLimit closes the room. */
    if (n < max && b->step != BS12_IDLE && fabsf(p->y - BS12_Y) < 3000.0f) {
        walls[n][0] = b->right, walls[n][1] = b->floor - 8.0f;
        walls[n][2] = BS12_Y + BS12_RADIUS, walls[n][3] = b->ceiling;
        if (b->step == BS12_FIGHT && b->open) {
            float window[4];
            bs12_window_box(window);
            bs12_shot_opening(&p->grid, walls[n], window);
        }
        if (alive && p->y + 34.0f > b->right) p->y = p->previous_y = b->right - 34.5f;
        n++;
    }
    return n;
}

/* ---------------------------------------------------------------------------------------------------------------
   Queries for the mains. */

static inline int factory_bs12_active(const FactoryBs12 *b) { return b->step == BS12_INTRO || b->step == BS12_FIGHT || b->step == BS12_DYING; }
static inline int factory_bs12_reserved_loop(const FactoryBs12 *b) {
    if (!factory_bs12_active(b)) return 0;
    return b->fx_id[b->g.alive && b->g.state == BS12G_BROKEN ? BS12F_STOPPAGE : BS12F_SMOKE] + 1;
}
static inline int factory_bs12_reserved_blast(const FactoryBs12 *b) {
    return factory_bs12_active(b) ? b->fx_id[BS12F_EXPLODE] + 1 : 0;
}

/* Debug: the fight at once (the guardian landed at its base, Beck at Note_3). */
static inline void factory_bs12_debug_fight(FactoryBs12 *b, Player *p, EffectWorld *fx) {
    if (!b->loaded) return;
    factory_bs12_reset(b, fx);
    bs12_create_guardian(b, fx, 0);
    b->g.z = b->floor + BS12G_HALF;
    b->step = BS12_FIGHT;
    b->scene = BS12S_READY;
    b->notify = 7;
    b->music = 1;
    bs12_stay(b);
    bs12_window_effects(b, fx, 1, 0, 0);
    bs12_teleport(p, BS12_BECK_Y, b->floor, 1);
}

/* Performance test: the fight ends at once, without the open tower's last resorption. */
static inline void factory_bs12_test_kill(FactoryBs12 *b, EffectWorld *fx) {
    if (b->step != BS12_FIGHT) return;
    b->open = 0;
    bs12_guardian_effects_off(b, fx);
    bs12_missiles_clear(b, fx);
    bs12_window_effects(b, fx, 0, 0, 0);
    b->g.alive = 0;
    bs12_belt(b, 1, 4, 0);
    b->step = BS12_DYING, b->dying_t = 0.0f;
}

/* Debug: the head's resorption at once (StateDamage, then the breakdown). */
static inline void factory_bs12_debug_break(FactoryBs12 *b) {
    if (b->step != BS12_FIGHT || !b->g.alive) return;
    b->g.head_health = 0;
    bs12_belt(b, 1, 4, 0);
    bs12_state(&b->g, BS12G_DAMAGE);
    bs12_set_clip(&b->g, GC_DAMAGE, 0.1f);
}

/* BossRoomBeforeCameraDelete (with the scene's black fade) destroyed the boss room's MN9CameraLimits_0. */
static inline int factory_bs12_camera_events(const FactoryBs12 *b) {
    return b->step != BS12_IDLE && !(b->step == BS12_INTRO && b->scene < BS12S_SCENE) ? CAMERA_ZONE_REMOVABLE : 0;
}

static inline int factory_bs12_locks_input(const FactoryBs12 *b) {
    return b->step == BS12_INTRO || b->step == BS12_DYING;
}

/* AIMoveToActor: Beck walks to Note_31 in the scene's walk. */
static inline void factory_bs12_input(const FactoryBs12 *b, const Player *p, PlayerInput *in) {
    if (!factory_bs12_locks_input(b)) return;
    memset(in, 0, sizeof(*in));
    if (b->step == BS12_INTRO && b->scene == BS12S_WALK && p->y < BS12_WALK_Y - 4.0f) in->move = 1.0f;
}

static inline float factory_bs12_game_speed(const FactoryBs12 *b) {
    return b->step == BS12_DYING && b->dying_t < BS12_DYING_TIME ? BS12_DYING_SPEED : 1.0f;
}

/* src/boss_gauge.h inputs: the guardian's head (BossNo 12) while it fights, the tower (BossNo 19) once it breaks. */
static inline int factory_bs12_gauge(const FactoryBs12 *b, int *health, int *recovering, int *weak, int *max, int *tower) {
    if (b->step != BS12_FIGHT && !(b->step == BS12_INTRO && b->scene == BS12S_READY)) return 0;
    const Bs12Guardian *g = &b->g;
    if (g->alive && g->parts & BS12P_HEAD) {
        *health = g->head_health, *recovering = g->head_health - (int)g->weaken, *weak = g->weak_t > 0.0f;
        *max = BS12_HEAD_HEALTH, *tower = 0;
    } else {
        *health = b->health, *recovering = b->health - (int)b->weaken, *weak = b->weak_t > 0.0f;
        *max = BS12_HEALTH, *tower = 1;
    }
    return 1;
}

/* The tower's clip, time and model (Note_21, the mesh component's offset and scale). */
static inline int factory_bs12_pose(const FactoryBs12 *b, const char **clip, float *time, int *loop, float out[12]) {
    if (!b->loaded) return 0;
    *clip = bs12_tower_clips[b->clip];
    *loop = b->clip == 0 || b->clip == 2;
    *time = *loop ? b->clip_t : fminf(b->clip_t, b->tower_len[b->clip] - 1e-4f);
    const float k = BS12_MESH_SCALE;
    /* The exported tower opens toward +Y; its console faces the wreck (-Y) in the original fight. */
    const float m[12] = {-k, 0, 0, 0, -k, 0, 0, 0, k, 0.0f, BS12_Y, BS12_Z + BS12_MESH_Z};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* The guardian's skin matrices (bs12g.bin) and model, if it stands. */
static inline const float (*factory_bs12_guardian(const FactoryBs12 *b, float model[12]))[12] {
    if (!b->g.alive || !b->model) return NULL;
    memcpy(model, b->g_model, sizeof(b->g_model));
    return (const float (*)[12])b->skin;
}

/* The next guardian being assembled in the background (the guardian rig, Bs12Recreate), NULL while none. */
static inline const float (*factory_bs12_recreate(const FactoryBs12 *b, float model[12]))[12] {
    if (!b->model || b->rc.phase == BS12R_IDLE || b->rc.phase == BS12R_DONE) return NULL;
    memcpy(model, b->rc.model, sizeof(b->rc.model));
    return (const float (*)[12])b->rc.skin;
}

#define BS12_ROBOT_ARMS 6
/* The robot arms' Gm51 skins: Gm51_Stay (also MN9Gm51PawnBG's), Bs12's own pair, the carrying pair (the waist's and
   the head's never meet). */
enum { BS12_ARM_STAY, BS12_ARM_ROOM, BS12_ARM_CARRY, BS12_ARM_POSES };

/* MN9Bs12ReCreateRobotArm i (Gm51_Body1): 0..1 Bs12's own, 2..3 the waist's (L_ / R_WestJoint), 4..5 the head's
   (L_ / R_HeadJoint). Facing left (SetFaceLR) as MN9Gm51PawnBG's mesh yaw; *pose: its BS12_ARM_* skin. */
static inline int factory_bs12_robot_arm(const FactoryBs12 *b, int i, float out[12], int *pose) {
    const Bs12Recreate *r = &b->rc;
    float pos[3];
    *pose = BS12_ARM_STAY;
    if (!b->loaded || i < 0 || i >= BS12_ROBOT_ARMS) return 0;
    if (i < BS12R_ROOM_ARMS) {
        pos[0] = bs12r_room_arms[i][0], pos[1] = r->room_y[i], pos[2] = bs12r_room_arms[i][2];
        *pose = r->room_moved && !r->room_left ? BS12_ARM_STAY : BS12_ARM_ROOM;
    } else {
        const int waist = i < 4, active = r->phase != BS12R_IDLE && r->phase != BS12R_DONE;
        if (!active || !(r->parts & (waist ? BS12P_WAIST : BS12P_HEAD)) || (waist && r->arms_free == 2)) return 0;
        memcpy(pos, r->joints[i - 2], sizeof(pos));
        if (waist && r->arms_free) pos[2] += r->arm_rise;
        *pose = BS12_ARM_CARRY;
    }
    const float m[12] = {0, -1, 0, 1, 0, 0, 0, 0, 1, pos[0], pos[1], pos[2]};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* The clip and time of skin BS12_ARM_ROOM / _CARRY (Gm51_AnimTree's AnimActionState, the clips held at their end):
   StateDefault's Gm51_Catch, StateMoveLeft's Gm51_CatchHerald (the room pair), StateMoveUp's Gm51_CatchEnd (the
   waist's pair letting go). */
static inline const char *factory_bs12_robot_arm_clip(const FactoryBs12 *b, int pose, float *time) {
    const Bs12Recreate *r = &b->rc;
    if (pose == BS12_ARM_ROOM) {
        *time = r->room_moved ? r->room_t : 1e3f;
        return r->room_moved ? "Gm51_CatchHerald" : "Gm51_Catch";
    }
    if (pose == BS12_ARM_CARRY && r->phase == BS12R_WAIST && r->arms_free) {
        *time = r->free_t;
        return "Gm51_CatchEnd";
    }
    *time = pose == BS12_ARM_CARRY ? r->grip_t : 0.0f;
    return pose == BS12_ARM_CARRY ? "Gm51_Catch" : "Gm51_Stay";
}

/* The guardian's body colour while its head is weakened (StartWeakenEffect, as tutorial_boss_tint). */
static inline void factory_bs12_tint(const FactoryBs12 *b, float base, float out[3]) {
    const float wt = b->g.weak_t > 0.0f ? b->g.weak_t : b->weak_t;
    const float pulse = 0.25f * (1.0f + sinf(wt * 3.14159265f));
    for (int k = 0; k < 3; k++) out[k] = wt > 0.0f ? base * sqrtf(fminf(boss_weaken_body[k] + pulse, 1.0f)) : base;
}

/* Missile i: its model matrix and the bs12missile.bin body (CHAR_BODY_NORMAL cluster, CHAR_BODY_DASH child). */
static inline int factory_bs12_missile(const FactoryBs12 *b, int i, uint32_t *body, float out[12]) {
    const Bs12Missile *m = &b->missiles[i];
    if (!m->kind || m->kind == 3) return 0;
    *body = m->kind == 1 ? CHAR_BODY_NORMAL : CHAR_BODY_DASH;
    /* The child's -90 degree spawn pitch and +90 degree mesh pitch cancel. Its bind pose already faces down. */
    const float model[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0.0f, m->y, m->z};
    memcpy(out, model, sizeof(model));
    return 1;
}

/* The boss door MN9Gm38Pawn_3: DoorAnim time and model. */
static inline int factory_bs12_door_pose(const FactoryBs12 *b, float camera_y, float *time, float out[12]) {
    if (!b->loaded || fabsf(camera_y - BS12_DOOR_Y) > 2500.0f) return 0;
    *time = fminf(b->door_t, b->gm38_len - 1e-4f);
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0.0f, BS12_DOOR_Y, b->door_floor};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* Dr. White in the start scene (Note_20) and after the result (BossBattleDemo_End). */
static inline int factory_bs12_white_pose(const FactoryBs12 *b, float epilogue_t, const char **clip, float *time,
                                          float out[12]) {
    float y;
    int facing;
    if (epilogue_t >= 0.0f) {
        y = BS12_END_WHITE_Y, facing = -1;
        *clip = epilogue_t > 4.5f ? "Npc01_TalkingOpSt" : "Npc01_Stay";
        *time = epilogue_t;
    } else if (b->step == BS12_INTRO && b->white_visible) {
        y = BS12_WHITE_Y, facing = 1;
        *clip = b->notify == 2 ? "Npc01_TalkingOpSt" : "Npc01_Stay";
        *time = b->t;
    } else return 0;
    const float f = (float)facing;
    const float m[12] = {1, 0, 0, 0, f, 0, 0, 0, 1, 0.0f, y, b->floor};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* BossEncounter12's frame while the card shows, else -1. */
static inline int factory_bs12_card_frame(const FactoryBs12 *b) {
    return b->step == BS12_INTRO && b->scene == BS12S_CARD && b->card_frame >= 0 ? b->card_frame : -1;
}

static inline float factory_bs12_black(const FactoryBs12 *b) { return b->step == BS12_INTRO ? b->black : 0.0f; }
static inline float factory_bs12_white(const FactoryBs12 *b) { return b->step == BS12_INTRO ? b->white : 0.0f; }

/* The scene's cameras: InterpData_5 (CameraActor_5 to CameraActor_4 over 1 s, the landing shake keys), the card's
   InterpData_3 relative to CameraActor_4, MN9CameraShake over the gameplay view. Returns the view's sx. */
static inline float factory_bs12_camera(const FactoryBs12 *b, Camera *cam) {
    const float radians = .017453293f, unit = 360.0f / 65536.0f;
    if (b->step == BS12_INTRO && (b->scene == BS12S_SCENE || b->scene == BS12S_CARD)) {
        static const float ca5[3] = {-1697.45068f, 57421.043f, 880.0f}, ca4[3] = {-2014.39246f, 56299.8945f, 590.816162f};
        const float u = boss_smooth(b->scene == BS12S_SCENE ? b->interp_t : 1.0f);
        const float yaw5 = -5120 * unit, yaw4 = 4605 * unit, pitch4 = 1729 * unit;
        for (int k = 0; k < 3; k++) cam->pos[k] = ca5[k] + (ca4[k] - ca5[k]) * u;
        float yaw = yaw5 + (yaw4 - yaw5) * u, pitch = pitch4 * u, roll = 0.0f, fov = 45.0f;
        if (b->scene == BS12S_SCENE) {  /* the landing's Z keys */
            static const float keys[11][2] = {{4.0f, 0}, {4.054071f, 116.57f}, {4.09973f, -40.27f}, {4.149566f, 65.15f},
                                              {4.19928f, -32.48f}, {4.245918f, 29.76f}, {4.2979f, -20.31f},
                                              {4.3507f, 17.75f}, {4.41f, -20.58f}, {4.4683f, 7.58f}, {4.53f, 0}};
            for (int k = 0; k < 10; k++)
                if (b->interp_t >= keys[k][0] && b->interp_t < keys[k + 1][0]) {
                    const float s = (b->interp_t - keys[k][0]) / (keys[k + 1][0] - keys[k][0]);
                    cam->pos[2] += keys[k][1] + (keys[k + 1][1] - keys[k][1]) * s;
                }
        } else if (b->card_t < bs12_card_white(b)) {
            /* InterpData_3: (1544.3, 76.2, -165.4) in CameraActor_4's frame, Euler (1.43, 14.14, -7.98) over .2 s */
            static const float move[3] = {1368.1f, 730.8f, 91.7f};
            const float s = boss_smooth(b->card_t / .2f);
            for (int k = 0; k < 3; k++) cam->pos[k] += move[k] * s;
            pitch += 14.139f * s, yaw -= 7.976f * s, roll = -1.428f * s;
            fov = b->card_t < .19f ? 45 + 22 * boss_smooth(b->card_t / .19f) : 67 - 2 * boss_smooth((b->card_t - .19f) / .01f);
        }
        cam->yaw = yaw * radians, cam->pitch = pitch * radians, cam->roll = roll * radians;
        return 1.0f / tanf(fov * radians * 0.5f);
    }
    if (b->shake > 0.0f && (b->step == BS12_FIGHT || b->step == BS12_INTRO)) {
        const float fade = fminf(1.0f, b->shake * 2.0f);
        if (b->shake_kind == 2) {  /* landing: Z 5 @ 100, Y 2 @ 20, bigger */
            cam->pos[2] += fade * 12.0f * sinf(b->t * 100.0f);
            cam->pos[1] += fade * 4.0f * sinf(b->t * 20.0f);
        } else {  /* StartCameraShake: Y 5 @ 100, Z 1 @ 20 */
            cam->pos[1] += fade * 5.0f * sinf(b->t * 100.0f);
            cam->pos[2] += fade * 1.0f * sinf(b->t * 20.0f);
        }
    }
    return 0.0f;
}

/* BossBattleDemo_End over tutorial_boss's epilogue: NotifyStartFade, Beck at Note_4, CameraActor_6 with
   InterpData_4 (3.5 s, Talk00: MS0020), the CameraFade (2.5 s) once it closes. */
static inline float factory_bs12_epilogue_camera(float t, Camera *cam) {
    if (t < 0.0f) return 0.0f;
    const float radians = .017453293f, unit = 360.0f / 65536.0f;
    static const float ca6[3] = {-1288.51587f, 56996.7109f, 976.597107f}, move[3] = {0.7f, -139.8f, -241.0f};
    const float s = t < 2.0f ? 0.0f : boss_smooth((t - 2.0f - 1.5f) / 1.4754670f);
    for (int k = 0; k < 3; k++) cam->pos[k] = ca6[k] + move[k] * s;
    cam->pitch = (1870 * unit - 3.8507f * s) * radians;
    cam->yaw = (7272 * unit - 11.184f * s) * radians;
    cam->roll = -3.8177f * s * radians;
    return 1.0f / tanf(45.0f * radians * 0.5f);
}

static inline void factory_bs12_epilogue(FactoryBs12 *b, TutorialBoss *boss, Player *p, StageDialogueRun *dialogue) {
    const float t = tutorial_boss_epilogue_t(boss);
    if (t < 0.0f || boss->step != BOSS_EPILOGUE) return;
    if (t >= 1.0f && !b->dialogue) {  /* under the black: Beck at Note_4 */
        bs12_teleport(p, BS12_END_BECK_Y, b->floor, 1);
        b->dialogue = 1;
    }
    if (t >= 2.0f + 3.5f && b->dialogue == 1 && dialogue) {
        stage_dialogue_rearm(dialogue, NULL, 20);
        stage_dialogue_trigger(dialogue, 20);
        b->dialogue = 2;
    }
    if (b->dialogue == 2 && (!dialogue || !stage_dialogue_busy(dialogue, 20))) {
        boss->epilogue_fade[3] = t;
        boss->epilogue_time = t + 2.5f;
        b->dialogue = 3;
    }
}

/* The epilogue's fades: black 1 s, hold, fade in 1 s; the scene runs until MS0020 closes. */
static inline void factory_bs12_start_epilogue(TutorialBoss *boss) {
    static const float fade[4] = {1.0f, 1.1f, 2.0f, 59.0f};
    tutorial_boss_epilogue(boss, 60.0f, fade);
}

static inline void factory_bs12_sounds(FactoryBs12 *b, AudioMixer *m, const AudioBank *global) {
    if (!m || !m->cue_bank) return;
    static const struct { unsigned bit; const char *name; } cues[] = {
        {BS12E_LAND, "bs12_land"}, {BS12E_TACKLE, "bs12_tackle_herald"}, {BS12E_TACKLE2, "bs12_tackle_herald2"},
        {BS12E_WALL, "bs12_wall_crash"}, {BS12E_ARM_UP, "bs12_arm_up"}, {BS12E_ARM_DOWN, "bs12_both_arm_down"},
        {BS12E_ARM_BOTH_UP, "bs12_both_arm_up"}, {BS12E_DOCKING, "bs12_arm_docking"},
        {BS12E_ARM_ATTACK, "bs12_arm_attack"}, {BS12E_ARM_HERALD, "bs12_arm_herald"},
        {BS12E_ARM_SHOCK, "bs12_arm_shock"}, {BS12E_ARM_WALL, "bs12_arm_wall"}, {BS12E_ARM_BACK, "bs12_arm_back"},
        {BS12E_MISSILE_OPEN, "bs12_missile_open"}, {BS12E_MISSILE_SHOT, "bs12_missile_shot"},
        {BS12E_MISSILE_CLOSE, "bs12_missile_close"}, {BS12E_DISAPPEAR, "bs12_disappear"},
        {BS12E_SHUTTER_OPEN, "bs12_shutter_open"}, {BS12E_SHUTTER_CLOSE, "bs12_shutter_close"},
        {BS12E_BOMB, "bs19_bomb"}, {BS12E_WHITE, "white_fade"}, {BS12E_ARM_OPEN, "bs12_arm_open"}};
    for (unsigned k = 0; b->events && k < sizeof(cues) / sizeof(cues[0]); k++)
        if (b->events & cues[k].bit) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, cues[k].name), 1.0f);
    if (global) {
        if (b->events & BS12E_HIT) audio_play(m, audio_find_cue(global, "hurt"), 1.0f);
        if (b->events & BS12E_ABSORB) audio_play(m, audio_find_cue(global, "xel_pickup"), 1.0f);
        if (b->events & BS12E_DOOR_MOVE) audio_play(m, audio_find_cue(global, "door_move"), 1.0f);
        if (b->events & BS12E_DOOR_CLOSE) audio_play(m, audio_find_cue(global, "door_close"), 1.0f);
    }
    static const char *const loops[BS12L_COUNT] = {"bs12_alarm", "bs12_spark", "bs12_electric", "bs12_move_slow",
                                                   "bs12_move_fast", "bs12_belt_slow", "bs12_belt_normal",
                                                   "bs12_belt_fast", "bs12_arm_loop"};
    for (int k = 0; k < BS12L_COUNT; k++) {
        const unsigned bit = 1u << k;
        if ((b->loops & bit) == (b->playing & bit)) continue;
        const int cue = audio_find_cue(m->cue_bank, loops[k]);
        if (b->loops & bit) audio_play_bank_cue(m, cue, 1.0f);
        else if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
        b->playing ^= bit;
    }
}

#endif
