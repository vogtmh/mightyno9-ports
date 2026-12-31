#ifndef MN9_TUTORIAL_BOSS_H
#define MN9_TUTORIAL_BOSS_H
/* The Tutorial's boss room (Map10_TUT07 Main_Sequence, SubSeq_BossBattleStartScene / SubSeq_BossBattleEndScene) and
    MN9Bs10Pawn's encounter, combat and finisher, up to the result screen:
   - Trigger_1 Touch -> MS0014 (Event:0109).
   - MN9HostPlayerTrigger_1 -> SeqAct_ActorFactoryBoss_1 (Bs10_Normal at Note_2; PostBeginPlay puts it at X 990 in
     the background) -> BossBattleStartScene: Player no-op, PlayerDemo, HUD off, Delay_8 (1 s) -> CameraShake_0,
     Wall_Break, PlayerDemoAnim_0 (Surprise -> SurpriseStay), MS0015. Its end -> Gm38 door opens, Delay_0 (1 s), Beck
     walks to Note_5; Finished -> door closes, BGM_INTRO, MS0016, BossNotifyState 1 (BossAppearing: walk in to X 0,
     turn, RunReturn, state 2). MS0016 ended and state 2 -> MS0017 -> state 4 (BattlePose; 5 at Appearance2) ->
     ZoomIn sound, camera to CameraActor_0 + Interp_6 -> BossEncounter10 + bgm_boss_appear + Delay_13 (5 s) -> white
     fade -> camera back, movie off, SetBossReady (state 6 at Note_3), Beck at Note_5, fade in -> control, state 7.
     KismetSkip_1 (during MS0015) / KismetSkip_0 (from the walk's end until Delay_13) as in the Kismet.
     - Charge/retreat, propeller missiles and ceiling cutter/debris use the recovered action table.
         Buster hits fill the weaken meter (MN9BossPawn.TakeDamage), a dash or
     swoop absorbs the weakened boss for 80 of its 320 Health, the fourth absorb -> BossBeforeDying.
     An absorb (MN9BossPawn.TakeDamage -> SpawnResorptionDamageEffect + Resorption(Player, true)): pl03_hit tinted
     by PickupXel_Boss's WeakenEffectColor, StartResorptionSlow (game speed 0.1 for 0.01 s of game time after
     0.01 s), BootResultEffect (percent at Location: Bs10_Body1 has no 'Gauge' socket) + AddCombo, the grade sound,
     DropXel (PickupXel_Boss flies to Beck; GiveTo: StartResorptionSlow + pickup sound), SetDamageInvincible.
     The health gauge is src/boss_gauge.h.
     - End: white fade -> skippable BossKillRoom animation, camera, effects and audio -> white fade ->
         BossSpecialResorption (Bs10_Defeat, eff_BSend_repair), then EffectClear -> Delay 1 s -> FadeMasterVolume ->
     ResultBasic (src/stage_result.h) -> title. */
#include <math.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "crate.h"
#include "enemy.h"
#include "message_window.h"
#include "particles.h"
#include "player.h"
#include "boss_rates.h"
#include "stage_result.h"
#include "start_effect.h"
#include "story_script.h"
#include "viewer.h"
#include "tutorial_outro.h"

#define BOSS_PLAYER_RADIUS 34.0f
#define BOSS_PLAYER_HALF 64.0f
/* Trigger_1 (MS0014) and MN9HostPlayerTrigger_1: Location (y, z), cylinder radius, half-height. */
static const float boss_call_trigger[4] = {60289.375f, 769.940f, 90.0f, 456.25f};
static const float boss_host_trigger[4] = {62971.344f, 716.251f, 91.5625f, 837.5f};
#define BOSS_NOTE5_Y 63481.566f      /* AIMoveToActor / Teleport destination */
#define BOSS_NOTE5_FEET 448.0f       /* Note_5 z 512 - Beck's half-height 64 */
#define BOSS_Y 64256.0f              /* Note_2 / Note_3 */
#define BOSS_Z 590.601f              /* Note_3 (SetBossReady) */
#define BOSS_START_X 990.0f          /* MN9Bs10Pawn.PostBeginPlay */
#define BOSS_RADIUS 120.0f           /* CylinderComponent */
#define BOSS_HALF 120.0f
#define BOSS_ORIGIN_Z -120.0f        /* MeshOriginPoint MOP_Bottom: SkeletalMesh.Origin.Z = -CollisionHeight */
#define BOSS_CENTER_SOCKET 195.0f    /* Bs10_Body1 'Center' above the mesh origin */
#define BOSS_YAW_START 155.0f        /* degrees */
#define BOSS_YAW_LEFT 220.0f
#define BOSS_YAW_RIGHT 90.0f
#define BOSS_TURN_RATE 6.0f
#define BOSS_WALK_SPEED 600.0f       /* MoveSpeed[0] / 2 along -X */
#define BOSS_HEALTH 320
#define BOSS_WEAKEN_THRESHOLD 80.0f
#define BOSS_HEAL_WEAKEN 16.0f       /* HealWeakenValue per second after WeakenRecoverWait */
#define BOSS_WEAKEN_WAIT 3.0f
#define BOSS_HIT_INVINCIBLE 0.1f     /* DamageInvincibleTime */
#define BOSS_ABSORB_DAMAGE 80
#define BOSS_ABSORB_RADIUS 200.0f    /* MN9Shell_Resorption cylinder */
#define BOSS_SHOT_EXTENT 20.0f
#define BOSS_DYING_TIME 0.125f       /* BossBeforeDying: Sleep 0.125 at game speed 0.1 */
#define BOSS_DYING_SPEED 0.1f
#define BOSS_SLOW_DELAY 0.01f        /* StartResorptionSlow: SlomotionTimer after 0.01 s */
#define BOSS_SLOW_TIME 0.01f         /* SetGameSpeed(0.1), SlomotionEndTimer after 0.1 * 0.1 s of game time */
#define BOSS_SLOW_SPEED 0.1f
#define BOSS_XEL_ACCEL 4000.0f       /* MN9PickupXel Pickup.Tick: MoveSpeed += 4000 / s towards Beck */
#define BOSS_XEL_LIFE 1.0f           /* LifeSpan */
#define BOSS_XEL_RADIUS 22.0f        /* PickupXel_Boss CollisionCylinder */
/* Kismet timings. */
#define BOSS_DELAY_START 1.0f        /* Delay_8 */
#define BOSS_DELAY_WALK 1.0f         /* Delay_0 */
#define BOSS_SURPRISE_WAIT 1.5f      /* Delay_3 */
#define BOSS_SKIP_FADE_OUT 0.3f      /* NotifyStartFade_5 */
#define BOSS_SKIP_HOLD 0.5f          /* Delay_9 */
#define BOSS_FADE 1.0f               /* NotifyStartFade default FadeTime */
#define BOSS_CAM_BLEND 0.2f          /* MN9SeqActCamInterpToCamActor_3 */
#define BOSS_INTERP_LEN 0.394338f    /* InterpData_4 */
#define BOSS_ENCOUNTER_TIME 5.0f     /* Delay_13 */
#define BOSS_DEFEAT_FADE 0.5f        /* kill room white fade */
#define BOSS_LAST_STAGE_RAY_FADE 3.0f /* BossKillRoom: StageID_LastStage -> NotifyStartFade_14 */
#define BOSS_REPAIR_DELAY 0.3f
#define BOSS_DEFEAT_HOLD 4.0f
#define BOSS_SCENE_REPAIR 0.1f       /* BossSpecialResorption: SpecialResorptionEffect timer */
#define BOSS_SCENE_MUSIC 1.0f        /* SubSeq_BossKilled Delay_0 -> bgm_menu (FadeInTime 0.5) */
#define BOSS_SCENE_MUSIC_FADE 0.5f
#define BOSS_RETURN_MUSIC (BOSS_DEFEAT_FADE + 1.0f)  /* NotifyStartFade_2 -> Delay_3 -> bgm_menu */
#define BOSS_SCENE_MESSAGE 2.0f      /* Delay_6 -> SeqAct_BsDefeatMessage */
#define BOSS_CLEAR_WAIT 1.0f         /* SubSeq_BossBattleEndScene Delay_7 */
#define BOSS_VOLUME_FADE 0.5f        /* SeqAct_FadeMasterVolume */
#define BOSS_SHAKE_SCALE 0.25f       /* SeqAct_CameraShake_0 ShakeScale */
#define BOSS_SHAKE_TIME 1.0f         /* Default__SeqAct_CameraShake Shake0 */
#define BOSS_SHAKE_BLEND_OUT 0.2f
static const float boss_shake_amp[3] = {150.0f, 75.0f, 150.0f}, boss_shake_freq[3] = {40.0f, 30.0f, 60.0f};
/* CameraActor_0 and InterpData_4 (RelativeToInitial; keys at 0.001725 and 0.2, CurveAutoClamped flat tangents). */
static const float boss_cam_pos[3] = {-2723.110f, 63999.910f, 831.090f};
static const float boss_cam_move[3] = {2154.903f, -176.086f, -361.966f};
#define BOSS_CAM_T0 0.001725f
#define BOSS_CAM_T1 0.2f
#define BOSS_CAM_ROLL 1.80176f
#define BOSS_CAM_PITCH 13.42529f
#define BOSS_CAM_YAW 21.84082f
/* Gm38_TypeStandard doors MN9Gm38Pawn_3 (entrance) and _2 (exit): Location y, floor (SetGround), closed box. */
#define BOSS_DOORS 2
static const float boss_door_y[BOSS_DOORS] = {63038.898f, 64959.098f};
#define BOSS_DOOR_X -52.911f
#define BOSS_DOOR_Z 448.0f
#define BOSS_DOOR_HALF_Y 64.4f
#define BOSS_DOOR_Z0 -9.0f
#define BOSS_DOOR_Z1 573.0f
#define BOSS_ROOM_Y 60000.0f        /* the doors / boss own the movable walls beyond this (the battles are far before) */

enum { BOSS_MS0014, BOSS_MS0015, BOSS_MS0016, BOSS_MS0017, BOSS_MESSAGES };
#define BOSS_PAGES 5
/* TutorialStage.int MS0014..MS0017. */
static const MessagePage boss_pages[BOSS_PAGES] = {
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "The lab is just ahead. Sanda? Are you still there?\n...Have the robots torn you to pieces?", "me01_33"},
    {MSG_CHARA_NPC, 3, MSG_WINDOW_CONNECTION, "Dr. Sanda",
     "Criminy! Tactful as always, William.\nI'm here, but for Pete's sake, hurry!", "me01_34"},
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck", "What was that?!", "me01_35"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "A demolition unit?\nHow on earth did it manage to get down there?!", "me01_36"},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Dr. White",
     "Beck, quickly -- you must stop it before it\ndestroys the entire laboratory!", "me01_37"}};
static const int boss_messages[BOSS_MESSAGES][2] = {{0, 2}, {2, 1}, {3, 1}, {4, 1}};

/* Scene steps. */
enum { BOSS_IDLE, BOSS_START_DELAY, BOSS_SURPRISE, BOSS_SHAKE_SKIP, BOSS_WALK_DELAY, BOSS_WALK, BOSS_APPEAR,
       BOSS_ZOOM, BOSS_ENCOUNTER, BOSS_WHITE_OUT, BOSS_WHITE_IN, BOSS_FIGHT, BOSS_DYING, BOSS_DEFEAT_OUT,
    BOSS_FINISH, BOSS_FINISH_OUT, BOSS_DEFEAT, BOSS_CLEAR, BOSS_CLEAR_DELAY, BOSS_VOLUME, BOSS_RESULT, BOSS_GET_WEAPON,
    BOSS_GET_OUT, BOSS_EPILOGUE, BOSS_FINISHED,
    /* tutorial_boss_mid_init: a mid-boss room's steps (BOSS_IDLE, BOSS_FIGHT shared) */
    BOSS_MID_CLOSE, BOSS_MID_DROP, BOSS_MID_EXPLODE, BOSS_MID_DONE,
    /* BossKilledFinished: the caller runs its own end scene, then starts clear. */
    BOSS_FINISH_RETURN };
/* A mid-boss: an MN9Bs10Pawn subclass a stage spawns as a forced battle (the Robot Factory's Bs18Event_Begin):
   touching open_trigger opens the entrance; a start trigger -> Player no-op / PlayerDemo, the entrance closes,
   Delay 0.5 -> MN9SeqAct_ActorFactoryForceBattle at spawn_y facing -Y (AdjustSet hangs it 80 below the ceiling,
   StateIdling Sleep(0.5) then drops) -> Delay 0.5 -> MN9BossGauge, PlayerWaiting. Its absorb to 0 -> BossBeforeDying
   (MN9Bs18Pawn: ExplosionSoundCue, Sleep(0.3), Died) -> SeqEvent_Death -> Delay (1 s) -> gauge off, the exit opens. */
typedef struct {
    float door_y[2], door_z[2], floor, ceiling, spawn_y;
    float open_trigger[4];       /* y, z, radius, half-height */
    float start_triggers[2][4];
    int health;
    float weaken, heal_weaken, homing_start[3];
} BossMidRoom;
enum { BOSS_MID_EV_START = 1, BOSS_MID_EV_DEFEAT = 2 };
#define BOSS_MID_SPAWN_DELAY 0.5f   /* Delay_9 */
#define BOSS_MID_HANG 0.5f          /* StateIdling: Sleep(0.5); the Kismet's Delay_1 -> gauge, control */
#define BOSS_MID_HANG_OFFSET 80.0f  /* AdjustSet: CollisionHeight + 80 below the trace hit */
#define BOSS_MID_GRAVITY 3000.0f
#define BOSS_MID_EXPLODE_TIME 0.3f  /* BossBeforeDying: Sleep(0.3) -> Died */
#define BOSS_MID_OPEN_DELAY 1.0f    /* SeqEvent_Death -> Delay_4 (default 1 s) */
#define BOSS_MID_NEAR 3000.0f
/* MN9Bs10Pawn states. */
enum { BS10_HIDDEN, BS10_WAIT, BS10_APPEARING, BS10_APPEAR_END, BS10_IDLE, BS10_POSE, BS10_READY, BS10_DEFEAT };
enum { BC_STAY, BC_RUN_SHIFT, BC_RUN_LOOP, BC_RUN_RETURN, BC_APPEAR1, BC_APPEAR2, BC_DEFEAT,
    BC_RUN_OMEN, BC_RUN_TURN, BC_RUN_BACK, BC_MISSILE_HERALD, BC_MISSILE_LAUNCH, BC_MISSILE_RETURN,
    BC_LASER_HERALD, BC_LASER_START, BC_LASER_LOOP, BC_LASER_OMEN, BC_LASER_RETURN, BOSS_CLIPS };
static const char *const boss_clip_names[BOSS_CLIPS] = {"Bs10_Stay", "Bs10_RunShift", "Bs10_RunLoop",
                                                        "Bs10_RunReturn", "Bs10_Appearance1", "Bs10_Appearance2",
                                                        "Bs10_Defeat", "Bs10_RunOmen", "Bs10_RunTurn", "Bs10_RunBack",
                                                        "Bs10_MissileHerald", "Bs10_MissileLaunch", "Bs10_MissileReturn",
                                                        "Bs10_LaserHerald_cei", "Bs10_LaserStart_cei", "Bs10_LaserLoop_cei",
                                                        "Bs10_LaserOmen_cei", "Bs10_LaserReturn_cei"};
static const float boss_clip_default[BOSS_CLIPS] = {1.15f, 0.617f, 0.483f, 0.917f, 0.75f, 0.417f, 1.417f,
                                                  0.7833f, 0.5333f, 0.2f, 0.9833f, 0.3333f, 0.9833f,
                                                  1.8167f, 0.4833f, 0.65f, 0.8333f, 1.6667f};
enum { BOSS_AI_INIT, BOSS_AI_STAY, BOSS_AI_SHIFT, BOSS_AI_RUN, BOSS_AI_BACK, BOSS_AI_TURN, BOSS_AI_RETURN,
       BOSS_AI_MISSILE_HERALD, BOSS_AI_MISSILE_FIRE, BOSS_AI_MISSILE_RETURN,
       BOSS_AI_LASER_HERALD, BOSS_AI_LASER_START, BOSS_AI_LASER_SWEEP, BOSS_AI_LASER_RETURN };
#define BOSS_PROJECTILES 12
typedef struct {
    int active, debris, effect, phase;
    float pos[3], age, speed, angle, homing_start, height, phase_t, velocity[2];
} BossProjectile;
enum { BB_SURPRISE, BB_SURPRISE_STAY, BB_SURPRISE_RETURN, BB_STAY, BB_FINISH, BB_GET_START, BB_GET_CHARGE, BB_APPEAR,
       BECK_CLIPS };
static const char *const boss_beck_clip_names[BECK_CLIPS] = {"Pl01_Surprise", "Pl01_SurpriseStay",
                                                             "Pl01_SurpriseReturn", "Pl01_Stay", "Pl01_BossDead",
                                                             "PL01_GetWeaponStart", "PL01_GetWeaponCharge",
                                                             "Pl01_Appearance"};
enum { BOSS_CUE_WALL, BOSS_CUE_FOOT_IN, BOSS_CUE_MOVE_LP, BOSS_CUE_ZOOM, BOSS_CUE_WHITE, BOSS_CUE_DOOR_MOVE,
       BOSS_CUE_DOOR_CLOSE, BOSS_CUE_HIT, BOSS_CUE_ABSORB, BOSS_CUE_PURIFY, BOSS_CUE_DEAD_DOWN, BOSS_CUE_ENCOUNTER,
       BOSS_CUE_MONITOR, BOSS_CUE_NAME, BOSS_CUE_STATUS, BOSS_CUE_CHARA, BOSS_CUE_VOICE1, BOSS_CUE_VOICE2,
    BOSS_CUE_GREAT, BOSS_CUE_GOOD, BOSS_CUE_BUMP, BOSS_CUE_TURN, BOSS_CUE_MUZZLE_OPEN,
    BOSS_CUE_MUZZLE_CLOSE, BOSS_CUE_FIRE, BOSS_CUE_LASER, BOSS_CUE_BOMB, BOSS_CUE_SPHERE_OPEN,
    BOSS_CUE_SPHERE_CLOSE, BOSS_CUE_PUMP, BOSS_CUE_FINISH_LAND, BOSS_CUE_FINISH_CHARGE,
    BOSS_CUE_FINISH_RELEASE, BOSS_CUE_FINISH_SPREAD, BOSS_CUE_FINISH_SHOT, BOSS_CUE_FINISH_SHOT_LP,
    BOSS_CUE_GET, BOSS_CUE_CHANGE, BOSS_CUE_MONITOR_IMAGE, BOSS_CUE_NEW_FORM, BOSS_CUES };
static const char *const boss_cue_names[BOSS_CUES] = {
    "bs10_wall_break", "bs10_foot_in", "bs10_move_lp", "boss_zoom_in", "white_fade", "door_move", "door_close", "hurt",
    "xel_pickup", "defeat_purify", "bs10_dead_down", "boss_encounter", "boss_monitor", "boss_name", "boss_status",
    "chara_display", "sysv_na_2_1", "sysv_na_2_2", "absorb_great", "absorb_good", "bs10_bump", "bs10_turn",
    "bs10_muzzle_op", "bs10_muzzle_cl", "bs10_missile_fire", "bs10_cutter", "bomb", "bs10_sphere_open",
    "bs10_sphere_close", "bs10_pump", "boss_finish_land", "boss_finish_charge", "boss_finish_release",
    "boss_finish_spread", "boss_finish_shot", "boss_finish_shot_lp", "newskill_get", "newskill_change",
    "newskill_monitor", "newskill_newform"};
/* tools/export_boss_movies.py events. */
enum { ENCOUNTER_EV_ENCOUNTER = 1, ENCOUNTER_EV_MONITOR = 2, ENCOUNTER_EV_NAME = 4, ENCOUNTER_EV_STATUS = 8 };
enum { CLEAR_EV_CHARA = 1, CLEAR_EV_VOICE0 = 2, CLEAR_EV_VOICE1 = 4, CLEAR_EV_END = 16 };
#define BOSS_CLEAR_FRAMES 160
enum { BOSS_FX_WEAK, BOSS_FX_REPAIR, BOSS_FX_ABSORB, BOSS_FX_XEL, BOSS_FX_BEAM, BOSS_FX_SPRAY,
    BOSS_FX_DEBRIS, BOSS_FX_DEBRIS_BREAK, BOSS_FX_MISSILE_BREAK, BOSS_FX_EXPLODE,
    BOSS_FX_SPACE, BOSS_FX_FINISH_XELL, BOSS_FX_GET1, BOSS_FX_GET2, BOSS_FXS };
/* PickupXel_Boss: WeakenEffectColor BGRA (255, 0, 240) sRGB-encoded for 'xellcolor'; WeakenBodyColor (0.3, 0, 1). */
static const float boss_xel_color[3] = {0.973f, 0.0f, 1.0f};
static const float boss_weaken_body[3] = {0.3f, 0.0f, 1.0f};

typedef struct {
    int open;      /* bOpen */
    float anim_t;  /* Gm38_BossDoorOpen time: 0 closed .. length open */
} BossDoor;

typedef struct {
    int call_touched, step;
    float t, step_t;
    int skip1, skipped;          /* CameraShakeSkip, HasSkipped */
    int message;                 /* last BOSS_MS00xx opened, -1 none */
    int ms16_done;               /* MS0016 EndMessage seen */
    MessagePlayer msg;
    /* Bs10 */
    int bs10, notify, clip, clip_loop;
    float pos[3], yaw, target_yaw, clip_t, state_t, speed;
    int health;
    int ai, ai_hold, direction, previous_attack, stationary_attacks;
    unsigned random;
    float ai_t, retreat_from, retreat_to;
    int fired, fire_count, laser_phase, debris_count, beam_fx, spray_fx;
    float fire_t, beam_angle, beam_from[3], beam_to[3], ceiling;
    int finish_fx[3], finish_skipped;
    int finish_return_to_stage, finish_menu_music;
    int finish_cut;             /* Trinity: straight into the kill room; Beck without a fade, Ray out of black */
    int finish_ray_last_stage;  /* Ray's Colosseum exit: long white fade, no EffectClear movie. */
    float finish_effect_t;
    int stage_finish;
    float finish_return[2], finish_camera[3];
    float finish_angles[3];  /* the defeat scene camera's pitch, yaw, roll (radians, port roll sign) */
    int ray;  /* Ray's arena finish: BGM_RAY_BOSS_DEFEAT / BGM_RAY_THEME, no Beck line */
    int rush; /* Boss Rush: the kill room's white ends the battle (BOSS_FINISHED, no defeat scene / result) */
    /* EX time attacks (src/time_attack.h): 1 ends after EffectClear (ClearedChallenge), 2 after the result (36);
       neither gets a weapon or plays the epilogue. */
    int challenge;
    /* tutorial_boss_defeat_scene: 1 = on; defeat_message 1 due, 2 open (the caller's), 3 closed */
    int defeat_scene, defeat_message;
    float scene_beck[2];
    float defeat_delay;  /* time from returning to the arena until BossSpecialResorption starts */
    /* tutorial_boss_get_weapon: the form (PLAYER_WEAPON_*) Beck wins, 0 none; its movies */
    int get_weapon, get_changed, image_frame, image_last, banner_frame, banner_last, banner_held;
    float image_t, banner_t, hold_t;
    const StartEffect *spw_image, *spw_banner;
    BossProjectile projectiles[BOSS_PROJECTILES];
    const Character *model;
    float weaken, weak_t, recover_t, invincible;
    int weak_fx;
    float slow_delay, slow_t;    /* StartResorptionSlow: delay, then game speed 0.1 (game seconds) */
    int absorb_level;            /* Resorption's TimerLevel this frame, -1 none */
    float absorb_pos[3];         /* BootResultEffect location */
    int xel_active, xel_fx;      /* the dropped PickupXel_Boss */
    float xel_pos[3], xel_speed, xel_life;
    /* Beck */
    int beck_clip_k;             /* BB_*, -1 = his own animation */
    float beck_t;
    BossDoor doors[BOSS_DOORS];
    /* The room and Bs10's numbers: the Tutorial's (tutorial_boss_init), or a mid-boss's (tutorial_boss_mid_init). */
    float door_y[BOSS_DOORS], door_x, door_z, home_y, home_z, room_y, weaken_max, heal_weaken, homing_start[3];
    int health_max;
    int mid;                     /* a mid-boss fight: no scene, no result (BOSS_MID_* steps) */
    BossMidRoom room;
    int mid_events;              /* BOSS_MID_EV_* this update */
    float fall_speed;
    float shake_t, shake_phase[3], shake_scale;
    float cam_t, music_gain, encounter_t, clear_t;
    int encounter_frame, clear_frame, clear_last, hud_hidden, walls_dirty, near;
    float white, black;          /* fades this frame */
    /* A stage scene after ResultBasic before SeqAct_GoBack (tutorial_boss_epilogue): its length and black fade out
       until [0], in over [1]..[2], out again from [3] to the end. 0 length: none. */
    float epilogue_time, epilogue_fade[4];
    ResultStats stats;
    int stage_score;             /* MN9PlayerPawn.Score as of the last update */
    ResultScreen result;
    const ResultThresholds *thresholds;  /* NULL: the Tutorial's; another stage's ResultThresholdData */
    const AudioBank *bank;
    const StartEffect *encounter, *clear;
    int cues[BOSS_CUES], beck_clips[BECK_CLIPS], fx[BOSS_FXS];
    float clip_len[BOSS_CLIPS], beck_len[BECK_CLIPS], door_len;
    int clip_index[BOSS_CLIPS];
} TutorialBoss;

static inline void tutorial_boss_init(TutorialBoss *b, const AudioBank *bank, const EffectLibrary *fxlib,
                                      const Character *beck, const Character *bs10, const Character *door,
                                      const StartEffect *encounter, const StartEffect *clear, const Player *p) {
    memset(b, 0, sizeof(*b));
    b->bank = bank;
    b->encounter = encounter, b->clear = clear;
    b->message = b->beck_clip_k = -1;
    b->weak_fx = b->xel_fx = b->absorb_level = -1;
    b->encounter_frame = b->clear_frame = -1;
    b->image_frame = b->banner_frame = -1;
    b->music_gain = 1.0f;
    for (int i = 0; i < BOSS_DOORS; i++) b->door_y[i] = boss_door_y[i];
    b->door_x = BOSS_DOOR_X, b->door_z = BOSS_DOOR_Z;
    b->home_y = BOSS_Y, b->home_z = BOSS_Z, b->room_y = BOSS_ROOM_Y;
    b->health_max = BOSS_HEALTH;
    b->weaken_max = BOSS_WEAKEN_THRESHOLD, b->heal_weaken = BOSS_HEAL_WEAKEN;
    b->homing_start[0] = 0.48f, b->homing_start[1] = 0.45f, b->homing_start[2] = 0.3f;
    b->health = b->health_max;
    b->direction = -1;
    b->random = 0x10b055u;
    b->model = bs10;
    b->beam_fx = b->spray_fx = -1;
    b->finish_fx[0] = b->finish_fx[1] = b->finish_fx[2] = -1;
    b->ceiling = 1184.0f;
    message_init(&b->msg, bank);
    for (int i = 0; i < BOSS_CUES; i++) b->cues[i] = bank ? audio_find_cue(bank, boss_cue_names[i]) : -1;
    for (int i = 0; i < BOSS_CLIPS; i++) {
        b->clip_index[i] = bs10 ? character_clip(bs10, boss_clip_names[i]) : -1;
        b->clip_len[i] = b->clip_index[i] >= 0 ? character_clip_length(bs10, b->clip_index[i]) : boss_clip_default[i];
    }
    for (int i = 0; i < BECK_CLIPS; i++) {
        b->beck_clips[i] = beck ? character_clip(beck, boss_beck_clip_names[i]) : -1;
        b->beck_len[i] = b->beck_clips[i] >= 0 ? character_clip_length(beck, b->beck_clips[i]) : 0.5f;
    }
    const int dc = door ? character_clip(door, "Gm38_BossDoorOpen") : -1;
    b->door_len = dc >= 0 ? character_clip_length(door, dc) : 0.91667f;
    b->fx[BOSS_FX_WEAK] = fxlib ? effects_find(fxlib, "weak") : -1;
    b->fx[BOSS_FX_REPAIR] = fxlib ? effects_find(fxlib, "boss_repair") : -1;
    b->fx[BOSS_FX_ABSORB] = fxlib ? effects_find(fxlib, "boss_absorb") : -1;
    b->fx[BOSS_FX_XEL] = fxlib ? effects_find(fxlib, "xel_boss") : -1;
    const char *attack_fx[] = {"bs10_cutter", "bs10_spray", "bs10_debris", "bs10_debris_break",
                               "bs10_missile_break", "explode_large"};
    for (int index = 0; index < 6; index++) b->fx[BOSS_FX_BEAM + index] = fxlib ? effects_find(fxlib, attack_fx[index]) : -1;
    b->fx[BOSS_FX_SPACE] = fxlib ? effects_find(fxlib, "boss_space") : -1;
    b->fx[BOSS_FX_FINISH_XELL] = fxlib ? effects_find(fxlib, "boss_xell") : -1;
    b->fx[BOSS_FX_GET1] = fxlib ? effects_find(fxlib, "getweapon1") : -1;
    b->fx[BOSS_FX_GET2] = fxlib ? effects_find(fxlib, "getweapon2") : -1;
    result_stats_reset(&b->stats, p);
    b->walls_dirty = 1;
}

static inline void boss_play(const TutorialBoss *b, AudioMixer *mixer, int cue) {
    if (mixer && b->cues[cue] >= 0) audio_play(mixer, b->cues[cue], 1.0f);
}

static inline void boss_stop(const TutorialBoss *b, AudioMixer *mixer, int cue) {
    if (mixer && b->cues[cue] >= 0) audio_stop_cue(mixer, b->cues[cue]);
}

static inline void boss_music(const TutorialBoss *b, AudioMixer *mixer, const char *name) {
    if (b->ray && !strcmp(name, "boss_defeat")) name = "ray_boss_defeat";  /* BossKillRoom's Ray branch */
    else if (b->ray && !strcmp(name, "menu")) name = "ray_theme";
    /* The fight may have left the mixer on the stage's bank (Trinity's Wurm). */
    if (mixer && b->bank) audio_play_music_from(mixer, b->bank, audio_find_music(b->bank, name));
}

static inline void boss_open_message(TutorialBoss *b, AudioMixer *mixer, int k) {
    b->message = k;
    message_open(&b->msg, mixer, boss_pages, boss_messages[k][0], boss_messages[k][1]);
}

static inline void boss_step(TutorialBoss *b, int step) {
    b->step = step;
    b->step_t = 0.0f;
}

static inline void boss_clip(TutorialBoss *b, int clip, int loop) {
    b->clip = clip;
    b->clip_loop = loop;
    b->clip_t = 0.0f;
}

static inline void boss_bs10_state(TutorialBoss *b, int state) {
    b->bs10 = state;
    b->state_t = 0.0f;
}

static inline int boss_touching(const float g[4], const Player *p) {
    return fabsf(p->y - g[0]) < g[2] + BOSS_PLAYER_RADIUS && fabsf(p->z + BOSS_PLAYER_HALF - g[1]) < g[3] + BOSS_PLAYER_HALF;
}

static inline void boss_shake(TutorialBoss *b, float scale) {
    b->shake_scale = scale;
    b->shake_t = 0.0f;
    for (int k = 0; k < 3; k++) b->shake_phase[k] = 1.7f * (float)(k + 1);
}

static inline void boss_door(TutorialBoss *b, AudioMixer *mixer, int i, int open) {
    BossDoor *d = &b->doors[i];
    if (d->open == open) return;
    const int moving = d->anim_t > 0.0f && d->anim_t < b->door_len;
    d->open = open;
    if (!moving) boss_play(b, mixer, open ? BOSS_CUE_DOOR_MOVE : BOSS_CUE_DOOR_CLOSE);  /* AnimDoor: reversal is silent */
    b->walls_dirty = 1;
}

/* Collision boxes: closed (or moving) doors and the boss's body; returns their count (0 when Beck is away). */
static inline int tutorial_boss_wall_list(const TutorialBoss *b, float walls[CRATE_WALLS][4]) {
    int n = 0;
    if (!b->near) return 0;
    for (int i = 0; i < BOSS_DOORS && n < CRATE_WALLS; i++)
        if (b->doors[i].anim_t < b->door_len * 0.5f) {
            const float z = b->mid ? b->room.door_z[i] : b->door_z;
            walls[n][0] = b->door_y[i] - BOSS_DOOR_HALF_Y, walls[n][1] = z + BOSS_DOOR_Z0;
            walls[n][2] = b->door_y[i] + BOSS_DOOR_HALF_Y, walls[n][3] = z + BOSS_DOOR_Z1;
            n++;
        }
    if (b->bs10 >= BS10_READY && b->bs10 != BS10_DEFEAT && n < CRATE_WALLS) {
        walls[n][0] = b->pos[1] - BOSS_RADIUS, walls[n][1] = b->pos[2] - BOSS_HALF;
        walls[n][2] = b->pos[1] + BOSS_RADIUS, walls[n][3] = b->pos[2] + BOSS_HALF;
        n++;
    }
    return n;
}

static inline void boss_walls(TutorialBoss *b, Crates *crates, CollisionGrid *grid) {
    if (!b->walls_dirty || !b->near || !crates) return;
    float walls[CRATE_WALLS][4];
    const int n = tutorial_boss_wall_list(b, walls);
    crates_set_walls(crates, grid, walls, n);
    b->walls_dirty = 0;
}

static inline int tutorial_boss_active(const TutorialBoss *b) { return b->step != BOSS_IDLE; }

/* Beck has no control (PlayerDemo / MovingToActor / the end scene). */
static inline int tutorial_boss_locks_input(const TutorialBoss *b) {
    if (b->mid) return b->step == BOSS_MID_CLOSE || (b->step == BOSS_MID_DROP && b->step_t < BOSS_MID_HANG);
    return b->step != BOSS_IDLE && b->step != BOSS_FIGHT;
}

static inline int tutorial_boss_walking(const TutorialBoss *b) { return b->step == BOSS_WALK; }

/* PlayerDemo: SetHit(false), Velocity.Y = 0 (not while walking to Note_5). */
static inline int tutorial_boss_demo(const TutorialBoss *b) {
    return tutorial_boss_locks_input(b) && !tutorial_boss_walking(b);
}

static inline int tutorial_boss_hud_hidden(const TutorialBoss *b) { return b->hud_hidden; }

/* X skips: KismetSkip_1 during MS0015, KismetSkip_0 from the walk's end until Delay_13 finishes. */
static inline int tutorial_boss_can_skip(const TutorialBoss *b) {
    if (b->step == BOSS_FINISH) return 1;
    if (b->step == BOSS_SURPRISE) return b->message == BOSS_MS0015 && !b->skip1;
    return (b->step == BOSS_APPEAR || b->step == BOSS_ZOOM || b->step == BOSS_ENCOUNTER) && !b->skipped;
}

/* Delay_13's end (or a skip): white fade, then the camera returns. */
static inline void boss_white_out(TutorialBoss *b, AudioMixer *mixer) {
    boss_step(b, BOSS_WHITE_OUT);
    boss_play(b, mixer, BOSS_CUE_WHITE);
}

static inline void tutorial_boss_skip(TutorialBoss *b, AudioMixer *mixer) {
    if (!tutorial_boss_can_skip(b)) return;
    if (b->step == BOSS_FINISH) {
        b->finish_skipped = 1;
        return;
    }
    if (b->step == BOSS_SURPRISE) {
        b->skip1 = 1;
        boss_step(b, BOSS_SHAKE_SKIP);
        return;
    }
    b->skipped = 1;
    message_stop(&b->msg);
    boss_white_out(b, mixer);
}

/* SetBossReady: BossReadyBattle (Bs10_Stay, X 0) at Note_3. */
static inline void boss_ready(TutorialBoss *b, AudioMixer *mixer) {
    boss_stop(b, mixer, BOSS_CUE_MOVE_LP);
    boss_bs10_state(b, BS10_READY);
    b->notify = 6;
    b->pos[0] = 0.0f, b->pos[1] = b->home_y, b->pos[2] = b->home_z;
    b->speed = 0.0f;
    b->yaw = b->target_yaw = BOSS_YAW_LEFT;
    boss_clip(b, BC_STAY, 1);
    b->walls_dirty = 1;
}

/* MN9Bs10Pawn: BossAppearing / BossAppearingEnd / BattlePose. */
static inline void boss_bs10_update(TutorialBoss *b, AudioMixer *mixer, float dt) {
    const float prev = b->state_t;
    b->state_t += dt;
    b->clip_t += dt;
    b->yaw += (b->target_yaw - b->yaw) * fminf(1.0f, BOSS_TURN_RATE * dt);
    switch (b->bs10) {
    case BS10_WAIT:
        if (b->notify == 1) boss_bs10_state(b, BS10_APPEARING);
        break;
    case BS10_APPEARING: {
        const float shift = 0.5f, loop = shift + b->clip_len[BC_RUN_SHIFT];
        if (prev < shift && b->state_t >= shift) boss_clip(b, BC_RUN_SHIFT, 0);
        if (prev < shift + 0.2f && b->state_t >= shift + 0.2f) boss_play(b, mixer, BOSS_CUE_FOOT_IN);
        if (prev < loop && b->state_t >= loop) boss_clip(b, BC_RUN_LOOP, 1);
        if (prev < loop + 0.2f && b->state_t >= loop + 0.2f) {
            b->speed = BOSS_WALK_SPEED;
            boss_play(b, mixer, BOSS_CUE_MOVE_LP);
        }
        b->pos[0] -= b->speed * dt;
        if (b->speed > 0.0f && b->pos[0] <= 0.0f) {
            boss_stop(b, mixer, BOSS_CUE_MOVE_LP);
            b->pos[0] = b->speed = 0.0f;
            b->target_yaw = BOSS_YAW_LEFT;
            boss_bs10_state(b, BS10_APPEAR_END);
        }
        break;
    }
    case BS10_APPEAR_END:
        if (prev < 1.0f && b->state_t >= 1.0f) boss_clip(b, BC_RUN_RETURN, 0);
        if (prev < 1.3f && b->state_t >= 1.3f) boss_play(b, mixer, BOSS_CUE_FOOT_IN);
        if (b->state_t >= 1.0f + b->clip_len[BC_RUN_RETURN]) {
            boss_clip(b, BC_STAY, 1);
            b->notify = 2;
            boss_bs10_state(b, BS10_IDLE);
        }
        break;
    case BS10_IDLE:
        if (b->notify == 4) {
            boss_clip(b, BC_APPEAR1, 0);
            boss_bs10_state(b, BS10_POSE);
        }
        break;
    case BS10_POSE:
        if (b->clip == BC_APPEAR1 && b->clip_t >= b->clip_len[BC_APPEAR1]) {
            boss_clip(b, BC_APPEAR2, 0);
            b->notify = 5;
        }
        break;
    default:
        break;
    }
}

/* MN9BossPawn.TakeDamage for the Buster: accepted hits fill the weaken meter. */
static inline void boss_shots(TutorialBoss *b, AudioMixer *mixer, Player *p, EffectWorld *fx) {
    const int moving = b->ai >= BOSS_AI_RUN && b->ai <= BOSS_AI_RETURN;
    const float center = b->pos[1] + b->direction * (moving ? 80.0f : 120.0f);
    const float half = moving ? 80.0f : 120.0f;
    const float box[4] = {center - 90.0f, b->pos[2] + 20.0f - half, center + 90.0f, b->pos[2] + 20.0f + half};
    if (b->bs10 == BS10_READY) player_add_ray_boss_target(p, PLAYER_TARGET_BOSS, box);
    for (int k = 0; k <= PLAYER_MAX_SHOTS; k++) {
        const int melee = k == PLAYER_MAX_SHOTS;
        Shot *s = melee ? NULL : &p->shots[k];
        int damage = 0;
        if (!melee && s->kind != SHOT_BUSTER) {
            if (!(damage = player_shot_boss(p, k, box, BOSS_SHOT_EXTENT))) continue;
        } else if (melee) {
            float attack[4];
            if (p->attack.boss_hit || !player_attack_box(p, attack) || attack[0] > box[2] || attack[2] < box[0] ||
                attack[1] > box[3] || attack[3] < box[1]) continue;
            p->attack.boss_hit = 1;
        } else {
            if (!s->active && !s->swept) continue;
            if (!player_shot_before_wall(s, box)) continue;
            if (s->powered && s->boss_hit) continue;
            const float z_lo = fminf(s->previous_z, s->pos[2]), z_hi = fmaxf(s->previous_z, s->pos[2]);
            if (z_hi < box[1] - BOSS_SHOT_EXTENT || z_lo > box[3] + BOSS_SHOT_EXTENT) continue;
            const float y0 = fminf(s->previous_y, s->pos[1]) - BOSS_SHOT_EXTENT, y1 = fmaxf(s->previous_y, s->pos[1]) + BOSS_SHOT_EXTENT;
            if (y1 < box[0] || y0 > box[2]) continue;
            const float hit_y = s->dir > 0 ? fmaxf(s->previous_y, box[0] - BOSS_SHOT_EXTENT) : fminf(s->previous_y, box[2] + BOSS_SHOT_EXTENT);
            s->boss_hit = 1;
            player_shot_impact(p, k, hit_y, s->pos[2]);
        }
        if ((b->invincible > 0.0f && !(s && s->blast_followup == PLAYER_TARGET_BOSS)) || b->bs10 != BS10_READY) continue;
        b->invincible = BOSS_HIT_INVINCIBLE;
        boss_play(b, mixer, BOSS_CUE_HIT);
        if (b->weak_t > 0.0f) continue;
        if (!damage) damage = melee ? player_attack_damage(p) : player_shot_damage(s);
        const BossRates *rates = b->mid ? &BOSS_RATES_BS18 : &BOSS_RATES_BS10;
        const float rate = melee ? boss_attack_rate(rates, p) : boss_shot_rate(rates, p, s);
        b->weaken = fminf(b->weaken + boss_scaled_damage(damage, rate), fminf(b->weaken_max, (float)b->health));
        if (melee) player_boss_attack_struck(p, PLAYER_TARGET_BOSS, box);
        if (melee && b->weaken < b->weaken_max && b->weaken < (float)b->health) player_ray_tackle_bump(p);
        if (b->weaken >= b->weaken_max || b->weaken >= (float)b->health) {
            b->weak_t = 1e-4f;
            b->recover_t = 0.0f;
            if (fx && b->fx[BOSS_FX_WEAK] >= 0) {
                const float at[3] = {b->pos[0], b->pos[1], b->pos[2] + BOSS_ORIGIN_Z + BOSS_CENTER_SOCKET};
                b->weak_fx = fx_spawn(fx, b->fx[BOSS_FX_WEAK], at);
                /* WeakenEffectColor BGRA (255, 0, 240) -> sRGB-encoded tint, EffectScale 2. */
                fx_set_tint(fx, b->weak_fx, 0.973f, 0.0f, 1.0f);
                fx_set_scale(fx, b->weak_fx, 2.0f);
            }
        }
    }
}

static inline void boss_end_weaken(TutorialBoss *b, EffectWorld *fx) {
    b->weak_t = b->weaken = 0.0f;
    if (fx && b->weak_fx >= 0) fx_deactivate(fx, b->weak_fx);
    b->weak_fx = -1;
}

/* MN9PlayerPawn.StartResorptionSlow. */
static inline void boss_slow(TutorialBoss *b) { b->slow_delay = BOSS_SLOW_DELAY; }

static inline void boss_xel_end(TutorialBoss *b, EffectWorld *fx) {
    if (fx && b->xel_fx >= 0) fx_deactivate(fx, b->xel_fx);
    b->xel_active = 0;
    b->xel_fx = -1;
}

/* MN9PickupXel Pickup: flies to Beck, GiveTo on touch (Type_Boss: StartResorptionSlow, PickupSound). */
static inline void boss_xel_update(TutorialBoss *b, AudioMixer *mixer, Player *p, EffectWorld *fx, float dt) {
    if (!b->xel_active) return;
    if ((b->xel_life -= dt) <= 0.0f) {
        boss_xel_end(b, fx);
        return;
    }
    b->xel_speed += BOSS_XEL_ACCEL * dt;
    const float target[3] = {b->pos[0], p->y, p->z + BOSS_PLAYER_HALF};
    float d[3], len2 = 0.0f;
    for (int k = 0; k < 3; k++) d[k] = target[k] - b->xel_pos[k], len2 += d[k] * d[k];
    const float len = sqrtf(len2), step = b->xel_speed * dt;
    for (int k = 0; k < 3; k++) b->xel_pos[k] = len > step ? b->xel_pos[k] + d[k] / len * step : target[k];
    if (fx && b->xel_fx >= 0) fx_move(fx, b->xel_fx, b->xel_pos);
    if (p->dead_time <= 0.0f && fabsf(b->xel_pos[1] - p->y) < BOSS_XEL_RADIUS + BOSS_PLAYER_RADIUS &&
        fabsf(b->xel_pos[2] - (p->z + BOSS_PLAYER_HALF)) < BOSS_XEL_RADIUS + BOSS_PLAYER_HALF) {
        boss_slow(b);
        boss_play(b, mixer, BOSS_CUE_ABSORB);
        boss_xel_end(b, fx);
    }
}

/* MN9BossPawn.TakeDamage (MN9DamageType_PlayerResorption while weakened) -> Resorption(Player, true). */
static inline void boss_absorb(TutorialBoss *b, AudioMixer *mixer, Player *p, EffectWorld *fx) {
    const float cz = p->z + BOSS_PLAYER_HALF;
    if (fx && b->fx[BOSS_FX_ABSORB] >= 0) {  /* SpawnResorptionDamageEffect at the hit on the body */
        const float hit[3] = {b->pos[0], fminf(fmaxf(p->y, b->pos[1] - BOSS_RADIUS), b->pos[1] + BOSS_RADIUS),
                              fminf(fmaxf(cz, b->pos[2] - BOSS_HALF), b->pos[2] + BOSS_HALF)};
        const int h = fx_spawn(fx, b->fx[BOSS_FX_ABSORB], hit);
        fx_set_tint(fx, h, boss_xel_color[0], boss_xel_color[1], boss_xel_color[2]);
    }
    boss_slow(b);
    const int level = enemy_resorption_level(b->weak_t);
    result_stats_absorb(&b->stats, level);
    b->absorb_level = level;  /* AddCombo + BootResultEffect at Location */
    memcpy(b->absorb_pos, b->pos, sizeof(b->absorb_pos));
    const int damage = (int)b->weaken;
    boss_end_weaken(b, fx);
    if (b->health - damage <= 0) {  /* BossBeforeDying: game speed 0.1 for Sleep(0.125) */
        b->health = 0;
        boss_step(b, b->mid ? BOSS_MID_EXPLODE : BOSS_DYING);
        return;
    }
    b->health -= damage;
    /* DropXel at Location, grade sound, SetDamageInvincible. */
    if (b->xel_active) boss_xel_end(b, fx);
    b->xel_active = 1;
    memcpy(b->xel_pos, b->pos, sizeof(b->xel_pos));
    b->xel_speed = 0.0f;
    b->xel_life = BOSS_XEL_LIFE;
    b->xel_fx = fx && b->fx[BOSS_FX_XEL] >= 0 ? fx_spawn_projectile(fx, b->fx[BOSS_FX_XEL], b->xel_pos) : -1;
    const int grade = enemy_resorption_grade(level);
    if (grade < 2) boss_play(b, mixer, grade == 0 ? BOSS_CUE_GREAT : BOSS_CUE_GOOD);
    b->invincible = BOSS_HIT_INVINCIBLE;
}

/* Performance test (src/perf_test.h): the fight ends as from a final absorb, so the finisher tunnel comes next. */
static inline void tutorial_boss_test_kill(TutorialBoss *b, EffectWorld *fx) {
    if (b->mid || b->step != BOSS_FIGHT) return;
    boss_end_weaken(b, fx);
    if (b->xel_active) boss_xel_end(b, fx);
    b->health = 0;
    boss_step(b, BOSS_DYING);
}

static inline void boss_action(TutorialBoss *b, int state, int clip, int loop) {
    b->ai = state;
    b->ai_t = 0.0f;
    boss_clip(b, clip, loop);
}

static inline void boss_attack_stop(TutorialBoss *b, AudioMixer *mixer, EffectWorld *fx) {
    boss_stop(b, mixer, BOSS_CUE_MOVE_LP);
    boss_stop(b, mixer, BOSS_CUE_LASER);
    if (fx) {
        fx_kill(fx, b->beam_fx);
        fx_kill(fx, b->spray_fx);
        for (int index = 0; index < BOSS_PROJECTILES; index++)
            if (b->projectiles[index].active && b->projectiles[index].debris) fx_kill(fx, b->projectiles[index].effect);
    }
    b->beam_fx = b->spray_fx = -1;
    memset(b->projectiles, 0, sizeof(b->projectiles));
    b->speed = 0.0f;
}

static inline void tutorial_boss_aim_pose(const TutorialBoss *b, const Character *character, float (*pose)[12]) {
    if (b->step != BOSS_FIGHT || b->ai < BOSS_AI_LASER_START || b->ai > BOSS_AI_LASER_RETURN || b->beam_angle == 0.0f) return;
    int root = -1;
    for (uint32_t index = 0; index < character->socket_count; index++)
        if (!strcmp(character->sockets[index].name, "Missile1")) root = (int)character->sockets[index].bone;
    if (root < 0) return;
    const float *bind = character->inv_bind[root];
    float rest[3], pivot[3];
    for (int axis = 0; axis < 3; axis++)
        rest[axis] = -(bind[9] * bind[axis * 3] + bind[10] * bind[axis * 3 + 1] + bind[11] * bind[axis * 3 + 2]);
    for (int axis = 0; axis < 3; axis++)
        pivot[axis] = rest[0] * pose[root][axis] + rest[1] * pose[root][3 + axis] + rest[2] * pose[root][6 + axis] + pose[root][9 + axis];
    const float yaw = (b->yaw - 90.0f) * 0.017453293f;
    const float angle = -b->direction * b->beam_angle * 0.017453293f;
    const float cosine = cosf(angle), sine = sinf(angle), axis_x = cosf(yaw), axis_y = -sinf(yaw);
    for (uint32_t bone = 0; bone < character->bone_count; bone++) {
        int ancestor = (int)bone;
        for (uint32_t depth = 0; depth < character->bone_count && ancestor >= 0 && ancestor != root; depth++) {
            const int parent = character->parents[ancestor];
            if (parent == ancestor) break;
            ancestor = parent;
        }
        if (ancestor != root) continue;
        for (int row = 0; row < 4; row++) {
            float vector[3];
            for (int axis = 0; axis < 3; axis++) vector[axis] = pose[bone][row * 3 + axis] - (row == 3 ? pivot[axis] : 0.0f);
            const float dot = axis_x * vector[0] + axis_y * vector[1];
            pose[bone][row * 3] = vector[0] * cosine + axis_y * vector[2] * sine + axis_x * dot * (1.0f - cosine);
            pose[bone][row * 3 + 1] = vector[1] * cosine - axis_x * vector[2] * sine + axis_y * dot * (1.0f - cosine);
            pose[bone][row * 3 + 2] = vector[2] * cosine + (axis_x * vector[1] - axis_y * vector[0]) * sine;
            if (row == 3) for (int axis = 0; axis < 3; axis++) pose[bone][9 + axis] += pivot[axis];
        }
    }
}

static inline void boss_socket(const TutorialBoss *b, const char *name, float out[3]) {
    memcpy(out, b->pos, sizeof(b->pos));
    out[2] += 180.0f;
    if (!b->model || b->clip_index[b->clip] < 0) return;
    float pose[128][12];
    const AnimLayer layer = {b->clip_index[b->clip], b->clip_t, b->clip_loop};
    character_pose(b->model, NULL, &layer, 1.0f, NULL, 0.0f, 0, pose);
    tutorial_boss_aim_pose(b, b->model, pose);
    const float angle = (b->yaw - 90.0f) * 0.017453293f, cosine = cosf(angle), sine = sinf(angle);
    const float model[12] = {cosine,sine,0,-sine,cosine,0,0,0,1,b->pos[0],b->pos[1],b->pos[2]+BOSS_ORIGIN_Z};
    character_socket(b->model, name, (const float (*)[12])pose, model, out);
}

static inline void boss_weak_update(TutorialBoss *b, EffectWorld *fx) {
    if (!fx || b->weak_t <= 0.0f || b->step != BOSS_FIGHT) return;
    float center[3];
    boss_socket(b, "Center", center);
    if (!fx_alive(fx, b->weak_fx)) {
        b->weak_fx = fx_spawn(fx, b->fx[BOSS_FX_WEAK], center);
        fx_set_tint(fx, b->weak_fx, boss_xel_color[0], boss_xel_color[1], boss_xel_color[2]);
        fx_set_scale(fx, b->weak_fx, 2.0f);
    }
    fx_move(fx, b->weak_fx, center);
}

static inline int boss_segment_hit(float from_y, float from_z, float to_y, float to_z, const float box[4]) {
    float enter = 0.0f, exit = 1.0f;
    const float from[2] = {from_y, from_z}, delta[2] = {to_y - from_y, to_z - from_z};
    for (int axis = 0; axis < 2; axis++) {
        if (fabsf(delta[axis]) < 1e-6f) {
            if (from[axis] < box[axis] || from[axis] > box[axis + 2]) return 0;
        } else {
            float near = (box[axis] - from[axis]) / delta[axis], far = (box[axis + 2] - from[axis]) / delta[axis];
            enter = fmaxf(enter, fminf(near, far));
            exit = fminf(exit, fmaxf(near, far));
            if (enter > exit) return 0;
        }
    }
    return 1;
}

static inline void boss_projectile_spawn(TutorialBoss *b, AudioMixer *mixer, EffectWorld *fx, int debris) {
    for (int index = 0; index < BOSS_PROJECTILES; index++) {
        BossProjectile *projectile = &b->projectiles[index];
        if (projectile->active) continue;
        *projectile = (BossProjectile){0};
        projectile->active = 1;
        projectile->debris = debris;
        projectile->effect = -1;
        if (debris) {
            const float wall = b->direction < 0 ? b->door_y[0] + 210.0f : b->door_y[1] - 210.0f;
            projectile->pos[0] = b->pos[0];
            projectile->pos[1] = b->pos[1] + b->direction * 300.0f + (wall - b->pos[1]) * b->debris_count / 5.0f;
            projectile->pos[2] = b->ceiling;
            if (fx) projectile->effect = fx_spawn_projectile(fx, b->fx[BOSS_FX_DEBRIS], projectile->pos);
        } else {
            static const char *sockets[] = {"Missile1", "Missile2", "Missile3"};
            static const char *aim_sockets[] = {"Missile1_Aim", "Missile2_Aim", "Missile3_Aim"};
            const int slot = b->fired % 3;
            const int socket = b->direction < 0 || slot == 0 ? slot : 3 - slot;
            boss_socket(b, sockets[socket], projectile->pos);
            float aim[3];
            boss_socket(b, aim_sockets[socket], aim);
            projectile->angle = atan2f(aim[2] - projectile->pos[2], aim[1] - projectile->pos[1]);
            projectile->speed = 3000.0f;
            projectile->velocity[0] = cosf(projectile->angle);
            projectile->velocity[1] = sinf(projectile->angle);
            projectile->homing_start = b->homing_start[slot];
            projectile->height = b->door_z + (slot == 0 ? 90.0f : slot == 1 ? 170.0f : 290.0f);
            boss_play(b, mixer, BOSS_CUE_FIRE);
        }
        return;
    }
}

static inline void boss_projectiles_update(TutorialBoss *b, AudioMixer *mixer, Player *p, EffectWorld *fx, float dt) {
    for (int index = 0; index < BOSS_PROJECTILES; index++) {
        BossProjectile *projectile = &b->projectiles[index];
        if (!projectile->active) continue;
        const float from_y = projectile->pos[1], from_z = projectile->pos[2];
        projectile->age += dt;
        if (projectile->debris) {
            projectile->speed += 900.0f * dt;
            projectile->pos[2] -= projectile->speed * dt;
        } else {
            projectile->phase_t += dt;
            if (projectile->phase == 0) {
                projectile->speed = fmaxf(0.0f, projectile->speed - 4500.0f * dt);
                const float vertical = projectile->velocity[1] * projectile->speed - 2700.0f * projectile->age;
                projectile->pos[1] += projectile->velocity[0] * projectile->speed * dt;
                projectile->pos[2] += vertical * dt;
                projectile->angle = atan2f(vertical, projectile->velocity[0] * projectile->speed);
                if (projectile->age >= projectile->homing_start && vertical < 0.0f && projectile->pos[2] <= projectile->height) {
                    projectile->pos[2] = projectile->height;
                    projectile->pos[0] = 0.0f;
                    projectile->phase = 1;
                    projectile->phase_t = projectile->speed = 0.0f;
                    projectile->angle = 1.57079633f;
                }
            } else if (projectile->phase == 1) {
                projectile->speed = fminf(50.0f, projectile->speed + 1000.0f * dt);
                projectile->pos[2] += projectile->speed * dt;
                if (projectile->phase_t >= 1.5f) projectile->phase = 2, projectile->phase_t = projectile->speed = 0.0f;
            } else if (projectile->phase == 2) {
                if (projectile->phase_t >= 0.5f) {
                    projectile->phase = 3;
                    projectile->phase_t = 0.0f;
                    projectile->angle = atan2f(p->z + BOSS_PLAYER_HALF - projectile->pos[2], p->y - projectile->pos[1]);
                }
            } else {
                if (projectile->phase == 3) {
                    const float target = atan2f(p->z + BOSS_PLAYER_HALF - projectile->pos[2], p->y - projectile->pos[1]);
                    const float difference = atan2f(sinf(target - projectile->angle), cosf(target - projectile->angle));
                    projectile->angle += fminf(4.1887902f * dt, fmaxf(-4.1887902f * dt, difference));
                    if (projectile->phase_t >= 0.5f) projectile->phase = 4;
                }
                projectile->speed = fminf(1500.0f, projectile->speed + 2000.0f * dt);
                projectile->pos[1] += cosf(projectile->angle) * projectile->speed * dt;
                projectile->pos[2] += sinf(projectile->angle) * projectile->speed * dt;
            }
        }
        int broken = 0;
        const float extent_y = projectile->debris ? 95.0f : 40.0f;
        const float target_box[4] = {projectile->pos[1] - extent_y - BOSS_SHOT_EXTENT,
                                   projectile->pos[2] - 40.0f - BOSS_SHOT_EXTENT,
                                   projectile->pos[1] + extent_y + BOSS_SHOT_EXTENT,
                                   projectile->pos[2] + 40.0f + BOSS_SHOT_EXTENT};
        for (int shot_index = 0; shot_index < PLAYER_MAX_SHOTS; shot_index++) {
            Shot *shot = &p->shots[shot_index];
            if (shot->powered && (shot->boss_projectile_hits & (1u << index))) continue;
            if ((shot->active || shot->swept) && boss_segment_hit(shot->previous_y, shot->previous_z,
                                                               shot->pos[1], shot->pos[2], target_box)) {
                shot->boss_projectile_hits |= 1u << index;
                player_shot_impact(p, shot_index, projectile->pos[1], projectile->pos[2]);
                broken = projectile->debris || projectile->phase < 3;
                break;
            }
        }
        float player_bounds[4];
        player_box(p, player_bounds);
        player_bounds[0] -= extent_y, player_bounds[2] += extent_y;
        player_bounds[1] -= 40.0f, player_bounds[3] += 40.0f;
        const int contact = !broken && boss_segment_hit(from_y, from_z, projectile->pos[1], projectile->pos[2], player_bounds);
        const int expired = projectile->age >= 10.0f || projectile->pos[2] <= b->door_z ||
                            projectile->pos[1] < b->door_y[0] || projectile->pos[1] > b->door_y[1];
        if (contact) player_hurt(p, 2, projectile->pos[1]);
        if (contact || broken || expired) {
            if (fx) {
                if (projectile->debris) fx_kill(fx, projectile->effect);
                const int effect = projectile->debris ? BOSS_FX_DEBRIS_BREAK : broken ? BOSS_FX_MISSILE_BREAK : BOSS_FX_EXPLODE;
                fx_spawn_impact(fx, b->fx[effect], projectile->pos);
            }
            if (!projectile->debris && !broken && projectile->age < 10.0f) {
                if (fabsf(p->y - projectile->pos[1]) < 120.0f + BOSS_PLAYER_RADIUS &&
                    fabsf(p->z + BOSS_PLAYER_HALF - projectile->pos[2]) < 120.0f + BOSS_PLAYER_HALF)
                    player_hurt(p, 3, projectile->pos[1]);
                boss_play(b, mixer, BOSS_CUE_BOMB);
            }
            projectile->active = 0;
        } else if (fx && projectile->debris) fx_move(fx, projectile->effect, projectile->pos);
    }
}

static inline int tutorial_boss_missile(const TutorialBoss *b, int index, float model[12]) {
    const BossProjectile *projectile = &b->projectiles[index];
    if (!projectile->active || projectile->debris) return 0;
    const float angle = projectile->phase ? 0.0f : projectile->angle - 1.57079633f;
    const float along = cosf(angle), up = sinf(angle);
    const float transform[12] = {0,-along,-up,1,0,0,0,-up,along,
                                projectile->pos[0],projectile->pos[1]-up*40.0f,projectile->pos[2]+along*40.0f};
    memcpy(model, transform, sizeof(transform));
    return 1;
}

static inline void boss_beam_update(TutorialBoss *b, Player *p, EffectWorld *fx) {
    boss_socket(b, "Water_Root", b->beam_from);
    const float radians = b->beam_angle * 0.017453293f;
    const float along = b->direction * sinf(radians), up = cosf(radians);
    float length = 3000.0f;
    if (up > 0.001f) length = fminf(length, fmaxf(0.0f, b->ceiling - b->beam_from[2]) / up);
    const float wall = along < 0.0f ? b->door_y[0] + BOSS_DOOR_HALF_Y : b->door_y[1] - BOSS_DOOR_HALF_Y;
    if (fabsf(along) > 0.001f) length = fminf(length, fmaxf(0.0f, (wall - b->beam_from[1]) / along));
    b->beam_to[0] = b->beam_from[0];
    b->beam_to[1] = b->beam_from[1] + along * length;
    b->beam_to[2] = b->beam_from[2] + up * length;
    if (fx) {
        if (!fx_alive(fx, b->beam_fx)) b->beam_fx = fx_spawn_projectile(fx, b->fx[BOSS_FX_BEAM], b->beam_from);
        if (!fx_alive(fx, b->spray_fx)) b->spray_fx = fx_spawn_projectile(fx, b->fx[BOSS_FX_SPRAY], b->beam_to);
        fx_set_beam(fx, b->beam_fx, b->beam_from, b->beam_to, 768.0f);
        fx_move(fx, b->spray_fx, b->beam_to);
    }
    float bounds[4];
    player_box(p, bounds);
    bounds[0] -= 50.0f, bounds[2] += 50.0f;
    bounds[1] -= 50.0f, bounds[3] += 50.0f;
    if (boss_segment_hit(b->beam_from[1], b->beam_from[2], b->beam_to[1], b->beam_to[2], bounds))
        player_hurt(p, 3, b->beam_from[1]);
}

static inline void boss_combat_update(TutorialBoss *b, AudioMixer *mixer, Player *p, EffectWorld *fx, float dt) {
    if (b->ai_hold || p->dead_time > 0.0f) return;
    boss_projectiles_update(b, mixer, p, fx, dt);
    b->ai_t += dt;
    const float before_y = b->pos[1];
    switch (b->ai) {
    case BOSS_AI_INIT:
    case BOSS_AI_STAY:
        if (b->ai_t >= 1.0f) {
            int attack = 1;
            if (b->ai != BOSS_AI_INIT && b->stationary_attacks < 4) {
                do {
                    b->random = b->random * 1664525u + 1013904223u;
                    attack = 1 + (int)((b->random >> 16) % 3);
                } while (attack == b->previous_attack);
            }
            b->previous_attack = attack;
            if (attack == 1) {
                b->stationary_attacks = 0;
                boss_action(b, BOSS_AI_SHIFT, BC_RUN_SHIFT, 0);
            } else {
                b->stationary_attacks++;
                b->fired = 0;
                b->fire_count = b->weak_t > 0.0f ? 2 : 3;
                b->laser_phase = b->debris_count = 0;
                b->beam_angle = 0.0f;
                boss_action(b, attack == 2 ? BOSS_AI_LASER_HERALD : BOSS_AI_MISSILE_HERALD,
                            attack == 2 ? BC_LASER_HERALD : BC_MISSILE_HERALD, 0);
            }
        }
        break;
    case BOSS_AI_SHIFT:
        if (b->ai_t >= b->clip_len[BC_RUN_SHIFT] + 0.2f + (b->weak_t > 0.0f ? 1.0f : 0.0f)) {
            b->speed = 600.0f;
            boss_action(b, BOSS_AI_RUN, BC_RUN_OMEN, 0);
            boss_play(b, mixer, BOSS_CUE_MOVE_LP);
        }
        break;
    case BOSS_AI_RUN: {
        b->speed = fminf(1200.0f, b->speed + (b->ai_t < 0.2f ? 2400.0f : 16000.0f) * dt);
        b->pos[1] += b->direction * b->speed * dt;
        if (b->clip == BC_RUN_OMEN && b->clip_t >= b->clip_len[BC_RUN_OMEN]) boss_clip(b, BC_RUN_LOOP, 1);
        const float wall = b->direction < 0 ? b->door_y[0] + BOSS_DOOR_HALF_Y : b->door_y[1] - BOSS_DOOR_HALF_Y;
        const float limit = wall - b->direction * BOSS_RADIUS;
        if (b->direction * (b->pos[1] - limit) >= 0.0f) {
            b->pos[1] = limit;
            b->retreat_from = limit;
            b->retreat_to = wall - b->direction * 330.0f;
            b->speed = 0.0f;
            boss_stop(b, mixer, BOSS_CUE_MOVE_LP);
            boss_shake(b, 0.15f);
            boss_play(b, mixer, BOSS_CUE_BUMP);
            boss_action(b, BOSS_AI_BACK, BC_RUN_BACK, 0);
        }
        break;
    }
    case BOSS_AI_BACK: {
        const float fraction = fminf(1.0f, fmaxf(0.0f, (b->ai_t - 0.05f) / 0.2f));
        b->pos[1] = b->retreat_from + (b->retreat_to - b->retreat_from) * fraction * (2.0f - fraction);
        if (fraction >= 1.0f) {
            b->direction = -b->direction;
            boss_play(b, mixer, BOSS_CUE_TURN);
            boss_action(b, BOSS_AI_TURN, BC_RUN_TURN, 0);
        }
        break;
    }
    case BOSS_AI_TURN:
        if (b->ai_t >= 0.45f) boss_action(b, BOSS_AI_RETURN, BC_RUN_RETURN, 0);
        break;
    case BOSS_AI_RETURN:
        if (b->ai_t >= b->clip_len[BC_RUN_RETURN]) boss_action(b, BOSS_AI_STAY, BC_STAY, 1);
        break;
    case BOSS_AI_MISSILE_HERALD:
        if (b->ai_t - dt < 0.6f && b->ai_t >= 0.6f) boss_play(b, mixer, BOSS_CUE_MUZZLE_OPEN);
        if (b->ai_t >= b->clip_len[BC_MISSILE_HERALD] + 0.2f) {
            b->fire_t = 0.0f;
            boss_action(b, BOSS_AI_MISSILE_FIRE, BC_MISSILE_LAUNCH, 0);
        }
        break;
    case BOSS_AI_MISSILE_FIRE:
        b->fire_t -= dt;
        if (b->fire_t <= 0.0f && b->fired < b->fire_count) {
            boss_projectile_spawn(b, mixer, fx, 0);
            b->fired++;
            boss_clip(b, BC_MISSILE_LAUNCH, 0);
            b->fire_t += b->fired == b->fire_count ? 1.5f : fmaxf(0.2f, b->clip_len[BC_MISSILE_LAUNCH]);
        } else if (b->fired >= b->fire_count && b->fire_t <= 0.0f) {
            boss_play(b, mixer, BOSS_CUE_MUZZLE_CLOSE);
            boss_action(b, BOSS_AI_MISSILE_RETURN, BC_MISSILE_RETURN, 0);
        }
        break;
    case BOSS_AI_MISSILE_RETURN:
        if (b->ai_t >= b->clip_len[BC_MISSILE_RETURN]) boss_action(b, BOSS_AI_STAY, BC_STAY, 1);
        break;
    case BOSS_AI_LASER_HERALD:
        if (b->ai_t - dt < 0.75f && b->ai_t >= 0.75f) boss_play(b, mixer, BOSS_CUE_SPHERE_OPEN);
        if (b->ai_t - dt < 1.1f && b->ai_t >= 1.1f) boss_play(b, mixer, BOSS_CUE_PUMP);
        if (b->ai_t >= b->clip_len[BC_LASER_HERALD]) boss_action(b, BOSS_AI_LASER_START, BC_LASER_START, 0);
        break;
    case BOSS_AI_LASER_START:
        if (b->ai_t - dt < 0.1f && b->ai_t >= 0.1f) boss_play(b, mixer, BOSS_CUE_LASER);
        if (b->ai_t >= 0.1f) boss_beam_update(b, p, fx);
        if (b->ai_t >= b->clip_len[BC_LASER_START]) boss_action(b, BOSS_AI_LASER_SWEEP, BC_LASER_OMEN, 0);
        break;
    case BOSS_AI_LASER_SWEEP: {
        static const float wait[] = {0.1f, 0.2f, 0.6f}, duration[] = {0.4f, 0.6f, 2.0f};
        static const float initial[] = {0.0f, -30.0f, 50.0f}, travel[] = {-30.0f, 80.0f, -50.0f};
        const int phase = b->laser_phase;
        const float delay = wait[phase] + (b->weak_t > 0.0f ? 1.0f : 0.0f);
        const float fraction = fminf(1.0f, fmaxf(0.0f, (b->ai_t - delay) / duration[phase]));
        b->beam_angle = initial[phase] + travel[phase] * fraction;
        boss_beam_update(b, p, fx);
        if (phase == 2 && b->debris_count < 5 && b->ai_t >= delay + 0.38f * (b->debris_count + 1)) {
            if (b->debris_count != 2) boss_projectile_spawn(b, mixer, fx, 1);
            b->debris_count++;
        }
        if (b->ai_t >= delay + duration[phase]) {
            b->laser_phase++;
            if (b->laser_phase < 3) boss_action(b, BOSS_AI_LASER_SWEEP, BC_LASER_LOOP, 1);
            else {
                if (fx) fx_kill(fx, b->beam_fx), fx_kill(fx, b->spray_fx);
                b->beam_fx = b->spray_fx = -1;
                boss_stop(b, mixer, BOSS_CUE_LASER);
                boss_action(b, BOSS_AI_LASER_RETURN, BC_LASER_RETURN, 0);
            }
        }
        break;
    }
    case BOSS_AI_LASER_RETURN:
        if (b->ai_t - dt < 0.65f && b->ai_t >= 0.65f) boss_play(b, mixer, BOSS_CUE_SPHERE_CLOSE);
        if (b->ai_t >= b->clip_len[BC_LASER_RETURN]) boss_action(b, BOSS_AI_STAY, BC_STAY, 1);
        break;
    }
    b->target_yaw = b->direction < 0 ? BOSS_YAW_LEFT : BOSS_YAW_RIGHT;
    if (before_y != b->pos[1]) b->walls_dirty = 1;
    if (b->weak_t <= 0.0f && fabsf(p->z + BOSS_PLAYER_HALF - b->pos[2]) < BOSS_HALF + BOSS_PLAYER_HALF &&
        p->y + BOSS_PLAYER_RADIUS > fminf(before_y, b->pos[1]) - BOSS_RADIUS &&
        p->y - BOSS_PLAYER_RADIUS < fmaxf(before_y, b->pos[1]) + BOSS_RADIUS)
        player_hurt(p, 3, before_y);
}

static inline void boss_player_separate(const TutorialBoss *b, Player *p, float before_y) {
    if (p->dead_time > 0.0f || p->demo || p->hidden) return;
    const float left = b->door_y[0] + BOSS_DOOR_HALF_Y + BOSS_PLAYER_RADIUS + 1.0f;
    const float right = b->door_y[1] - BOSS_DOOR_HALF_Y - BOSS_PLAYER_RADIUS - 1.0f;
    const float original_y = p->y;
    p->y = fminf(right, fmaxf(left, p->y));
    if (fabsf(p->z + BOSS_PLAYER_HALF - b->pos[2]) < BOSS_HALF + BOSS_PLAYER_HALF) {
        const float reach = BOSS_RADIUS + BOSS_PLAYER_RADIUS + 1.0f;
        if (fabsf(p->y - b->pos[1]) < reach) {
            const float side = p->y < before_y ? -1.0f : p->y > before_y ? 1.0f : -(float)b->direction;
            float target = b->pos[1] + side * reach;
            if (target < left || target > right) target = b->pos[1] - side * reach;
            p->y = target;
            if (p->vy * (p->y - b->pos[1]) < 0.0f) p->vy = 0.0f;
        }
    }
    if ((p->y <= left && p->vy < 0.0f) || (p->y >= right && p->vy > 0.0f)) p->vy = 0.0f;
    if (p->y != original_y) p->previous_y = p->y;
}

static inline void boss_fight(TutorialBoss *b, AudioMixer *mixer, Player *p, EffectWorld *fx, float dt) {
    b->invincible = fmaxf(0.0f, b->invincible - dt);
    const float before_y = b->pos[1];
    boss_combat_update(b, mixer, p, fx, dt);
    boss_player_separate(b, p, before_y);
    boss_shots(b, mixer, p, fx);
    if (b->weak_t <= 0.0f) return;
    b->weak_t += dt;
    if (b->weak_t >= BOSS_WEAKEN_WAIT + b->recover_t) {
        b->recover_t += 1.0f;
        if ((b->weaken -= b->heal_weaken) <= 0.0f) {
            boss_end_weaken(b, fx);
            return;
        }
    }
    const float cz = p->z + BOSS_PLAYER_HALF;
    if (p->dead_time <= 0.0f && (p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE) &&
        fabsf(p->y - b->pos[1]) < BOSS_ABSORB_RADIUS + BOSS_RADIUS && fabsf(cz - b->pos[2]) < BOSS_ABSORB_RADIUS + BOSS_HALF)
        boss_absorb(b, mixer, p, fx);
}

static inline void boss_mid_reset(TutorialBoss *b, AudioMixer *mixer, EffectWorld *fx) {
    boss_attack_stop(b, mixer, fx);
    boss_end_weaken(b, fx);
    boss_xel_end(b, fx);
    b->slow_t = b->slow_delay = 0.0f;
    boss_step(b, BOSS_IDLE);
    b->bs10 = BS10_HIDDEN, b->health = b->health_max;
    b->ai = BOSS_AI_INIT, b->ai_t = 0.0f, b->direction = -1;
    b->previous_attack = b->stationary_attacks = 0;
    for (int i = 0; i < BOSS_DOORS; i++) b->doors[i].open = 0, b->doors[i].anim_t = 0.0f;
    b->walls_dirty = 1;
}

static inline void boss_mid_update(TutorialBoss *b, AudioMixer *mixer, Player *p, EffectWorld *fx, float dt) {
    const float prev = b->step_t - dt;
    b->mid_events = 0;
    const int near = p->y > b->door_y[0] - BOSS_MID_NEAR && p->y < b->door_y[1] + BOSS_MID_NEAR;
    if (near != b->near) b->near = near, b->walls_dirty = 1;
    if (b->step != BOSS_MID_DONE && player_has_event(p, PEV_RESPAWN)) {  /* a restart before the room */
        boss_mid_reset(b, mixer, fx);
        return;
    }
    switch (b->step) {
    case BOSS_IDLE:
        if (p->dead_time > 0.0f) break;
        if (boss_touching(b->room.open_trigger, p)) boss_door(b, mixer, 0, 1);
        if (boss_touching(b->room.start_triggers[0], p) || boss_touching(b->room.start_triggers[1], p)) {
            boss_door(b, mixer, 0, 0);
            b->mid_events |= BOSS_MID_EV_START;
            boss_step(b, BOSS_MID_CLOSE);
        }
        break;
    case BOSS_MID_CLOSE:
        if (b->step_t >= BOSS_MID_SPAWN_DELAY) {
            boss_bs10_state(b, BS10_READY);
            b->pos[0] = 0.0f, b->pos[1] = b->home_y;
            b->pos[2] = fmaxf(b->home_z, b->ceiling - BOSS_HALF - BOSS_MID_HANG_OFFSET);
            b->yaw = b->target_yaw = BOSS_YAW_LEFT;
            b->direction = -1;
            b->speed = b->fall_speed = 0.0f;
            boss_clip(b, BC_STAY, 1);
            b->walls_dirty = 1;
            boss_step(b, BOSS_MID_DROP);
        }
        break;
    case BOSS_MID_DROP:
        if (b->step_t < BOSS_MID_HANG) break;
        b->fall_speed += BOSS_MID_GRAVITY * dt;
        b->pos[2] -= b->fall_speed * dt;
        b->walls_dirty = 1;
        if (b->pos[2] <= b->home_z) {
            b->pos[2] = b->home_z;
            b->fall_speed = 0.0f;
            boss_shake(b, 0.15f);
            boss_play(b, mixer, BOSS_CUE_FOOT_IN);
            b->ai = BOSS_AI_INIT, b->ai_t = 0.0f;
            boss_step(b, BOSS_FIGHT);
        }
        break;
    case BOSS_FIGHT:
        boss_fight(b, mixer, p, fx, dt);
        break;
    case BOSS_MID_EXPLODE:
        boss_attack_stop(b, mixer, fx);
        if (prev < BOSS_MID_EXPLODE_TIME && b->step_t >= BOSS_MID_EXPLODE_TIME) {
            const float at[3] = {b->pos[0], b->pos[1], b->pos[2] + BOSS_ORIGIN_Z + BOSS_CENTER_SOCKET};
            if (fx && b->fx[BOSS_FX_EXPLODE] >= 0) fx_set_scale(fx, fx_spawn(fx, b->fx[BOSS_FX_EXPLODE], at), 2.0f);
            boss_play(b, mixer, BOSS_CUE_BOMB);
            boss_shake(b, 0.25f);
            b->bs10 = BS10_HIDDEN;
            b->walls_dirty = 1;
        }
        if (b->step_t >= BOSS_MID_EXPLODE_TIME + BOSS_MID_OPEN_DELAY) {
            boss_door(b, mixer, 1, 1);
            b->mid_events |= BOSS_MID_EV_DEFEAT;
            boss_step(b, BOSS_MID_DONE);
        }
        break;
    default:
        break;
    }
}

/* Beck's demo animation (SeqAct_PlayerDemoAnim: the first clip once, then the last looped). */
static inline void boss_beck(TutorialBoss *b, int first) {
    b->beck_clip_k = first;
    b->beck_t = 0.0f;
}

/* Once per simulated frame before player_update. allowed: the Tutorial's scripts run. */
/* Map return fade, then EffectClear -> SubSeq_BossBattleEndScene delay -> volume fade -> ResultBasic. */
static inline void boss_end_steps(TutorialBoss *b, AudioMixer *mixer, int decide, float dt) {
    switch (b->step) {
    case BOSS_FINISH_RETURN:
        b->white = fmaxf(0.0f, 1.0f - b->step_t / BOSS_DEFEAT_FADE);
        if (!b->finish_ray_last_stage && b->step_t >= BOSS_RETURN_MUSIC) {
            if (!b->finish_menu_music) {
                b->finish_menu_music = 1;
                b->music_gain = 0.0f;
                boss_music(b, mixer, "menu");
                if (mixer) audio_music_gain(mixer, 0.0f);
            } else if (b->music_gain < 1.0f) {
                b->music_gain = fminf(1.0f, (b->step_t - BOSS_RETURN_MUSIC) / BOSS_SCENE_MUSIC_FADE);
                if (mixer) audio_music_gain(mixer, b->music_gain);
            }
        }
        break;
    case BOSS_CLEAR: {
        b->clear_t += dt;
        b->clear_frame = (int)(b->clear_t * RESULT_FPS);
        const int frames = b->clear && b->clear->frame_count ? (int)b->clear->frame_count : BOSS_CLEAR_FRAMES;
        int end = b->clear_frame >= frames - 1;
        if (b->clear_frame > frames - 1) b->clear_frame = frames - 1;
        for (int f = b->clear_last + 1; b->clear && f <= b->clear_frame; f++) {
            const uint32_t ev = b->clear->frames[f].events;
            if (ev & CLEAR_EV_CHARA) boss_play(b, mixer, BOSS_CUE_CHARA);
            if (ev & CLEAR_EV_VOICE0) boss_play(b, mixer, BOSS_CUE_VOICE1);
            if (ev & CLEAR_EV_VOICE1) boss_play(b, mixer, BOSS_CUE_VOICE2);
            if (ev & CLEAR_EV_END) end = 1;
        }
        b->clear_last = b->clear_frame;
        if (end) {  /* EndPlay + bAutoClose; FSCommand 'EffectClear End' */
            b->clear_frame = -1;
            boss_step(b, b->challenge == 1 ? BOSS_FINISHED : BOSS_CLEAR_DELAY);
        }
        break;
    }
    case BOSS_CLEAR_DELAY:
        if (b->finish_ray_last_stage) b->white = fmaxf(0.0f, 1.0f - b->step_t / BOSS_DEFEAT_FADE);
        if (b->step_t >= BOSS_CLEAR_WAIT) boss_step(b, BOSS_VOLUME);
        break;
    case BOSS_VOLUME:
        if ((b->finish_ray_last_stage || b->finish_menu_music) && mixer)
            audio_music_gain(mixer, fmaxf(0.0f, 1.0f - b->step_t / BOSS_VOLUME_FADE));
        if (b->step_t >= BOSS_VOLUME_FADE) {
            if (mixer) audio_stop_sfx(mixer);
            result_open(&b->result, b->bank, mixer, &b->stats, b->stage_score, b->thresholds);
            boss_step(b, BOSS_RESULT);
        }
        break;
    case BOSS_RESULT:
        result_update(&b->result, mixer, decide, dt);
        if (result_done(&b->result)) {
            if (b->get_weapon && !b->challenge) {
                boss_beck(b, BB_GET_START);
                b->get_changed = b->banner_held = 0;
                b->image_frame = b->image_last = b->banner_frame = b->banner_last = -1;
                b->image_t = b->banner_t = b->hold_t = 0.0f;
                boss_step(b, BOSS_GET_WEAPON);
            } else {
                boss_step(b, b->epilogue_time > 0.0f && !b->challenge ? BOSS_EPILOGUE : BOSS_FINISHED);
            }
        }
        break;
    case BOSS_EPILOGUE: {
        const float t = b->step_t, *f = b->epilogue_fade;
        b->black = t < f[0] ? t / f[0] : t < f[1] ? 1.0f : t < f[2] ? 1.0f - (t - f[1]) / (f[2] - f[1])
                 : t < f[3] ? 0.0f : fminf(1.0f, (t - f[3]) / (b->epilogue_time - f[3]));
        if (t >= f[3] && mixer) audio_music_gain(mixer, 1.0f - b->black);  /* bFadeAudio */
        if (t >= b->epilogue_time) {
            b->black = 1.0f;
            boss_step(b, BOSS_FINISHED);
        }
        break;
    }
    default:
        break;
    }
}

/* MN9Pl01Pawn.StateGetWeapon: PL01_GetWeaponStart (Sleep 2: eff_Getweapon01, MN9_NewSkill_Get_Cue), DashMaterial and
   PL01_GetWeaponCharge, GetWeaponDoChange (the form; Appear at rate 2, MN9_NewSkill_Change_Cue, eff_Getweapon02),
   Sleep .7, MN9UISpwImageEff, Sleep 1, MN9UISpwGetEff (StopTime 5, closes early on a button press). */
#define GET_FX_TIME 2.0f
#define GET_IMAGE_DELAY 0.7f
#define GET_BANNER_DELAY 1.0f
#define GET_STOP_TIME 5.0f
#define GET_FADE 1.0f
enum { SPW_EV_SOUND = 1, SPW_EV_STOP = 2, SPW_EV_END = 4 };

static inline float boss_get_change_time(const TutorialBoss *b) {
    return b->beck_len[BB_GET_START] + b->beck_len[BB_GET_CHARGE];
}

/* Movie frame for a time: events between the last frame shown and this one fire once. */
static inline int boss_spw_frame(const StartEffect *movie, float t, int *last, uint32_t *events) {
    *events = 0;
    if (!movie || !movie->frame_count) return -1;
    int frame = (int)(t * movie->fps);
    if (frame >= (int)movie->frame_count) frame = (int)movie->frame_count - 1;
    for (int f = *last + 1; f <= frame; f++) *events |= movie->frames[f].events;
    if (frame > *last) *last = frame;
    return frame;
}

static inline void boss_get_weapon(TutorialBoss *b, AudioMixer *mixer, Player *p, EffectWorld *fx, float prev,
                                   int decide, float dt) {
    const float change = boss_get_change_time(b);
    const float pos[3] = {b->pos[0], p->y, p->z};
    if (prev < GET_FX_TIME && b->step_t >= GET_FX_TIME) {
        if (fx && b->fx[BOSS_FX_GET1] >= 0) fx_spawn(fx, b->fx[BOSS_FX_GET1], pos);
        boss_play(b, mixer, BOSS_CUE_GET);
    }
    if (!b->get_changed && b->step_t >= change) {
        b->get_changed = 1;
        player_set_weapons(p, p->weapons | 1u << b->get_weapon);
        /* scripted swap: player_select_weapon refuses while the player is a demo puppet */
        const int demo = p->demo;
        p->demo = 0;
        player_select_weapon(p, b->get_weapon);
        p->demo = demo;
        boss_beck(b, BB_APPEAR);
        boss_play(b, mixer, BOSS_CUE_CHANGE);
        if (fx && b->fx[BOSS_FX_GET2] >= 0) fx_spawn(fx, b->fx[BOSS_FX_GET2], pos);
    }
    const float image_start = change + b->beck_len[BB_APPEAR] * 0.5f + GET_IMAGE_DELAY;
    uint32_t events;
    if (b->step_t >= image_start) {
        b->image_t += dt;
        b->image_frame = boss_spw_frame(b->spw_image, b->image_t, &b->image_last, &events);
        if (events & SPW_EV_SOUND) boss_play(b, mixer, BOSS_CUE_MONITOR_IMAGE);
    }
    if (b->step_t < image_start + GET_BANNER_DELAY) return;
    if (!b->spw_banner || !b->spw_banner->frame_count) {
        if (b->step_t >= image_start + GET_BANNER_DELAY + GET_STOP_TIME) boss_step(b, BOSS_GET_OUT);
        return;
    }
    if (b->banner_held) {  /* SpwGetStop: EndStop after StopTime, or the button (bButton) */
        b->hold_t += dt;
        if (b->hold_t >= GET_STOP_TIME || decide) b->banner_held = 0;
    } else {
        b->banner_t += dt;
    }
    b->banner_frame = boss_spw_frame(b->spw_banner, b->banner_t, &b->banner_last, &events);
    if (events & SPW_EV_SOUND) boss_play(b, mixer, BOSS_CUE_NEW_FORM);
    if ((events & SPW_EV_STOP) && !b->hold_t) {
        b->banner_held = 1;
        b->banner_t = (float)b->banner_frame / b->spw_banner->fps;
    }
    if ((events & SPW_EV_END) || (b->banner_frame == (int)b->spw_banner->frame_count - 1 && !b->banner_held))
        boss_step(b, BOSS_GET_OUT);
}

static inline void tutorial_boss_update(TutorialBoss *b, AudioMixer *mixer, Player *p, Crates *crates,
                                        CollisionGrid *grid, EffectWorld *fx, int allowed, int decide, float dt) {
    b->white = b->black = 0.0f;
    b->absorb_level = -1;
    b->t += dt;
    if (b->slow_t > 0.0f) b->slow_t = fmaxf(0.0f, b->slow_t - dt);
    if (b->slow_delay > 0.0f && (b->slow_delay -= dt) <= 0.0f) b->slow_delay = 0.0f, b->slow_t = BOSS_SLOW_TIME;
    boss_xel_update(b, mixer, p, fx, dt);
    const float prev = b->step_t;
    b->step_t += dt;
    if (!b->finish_ray_last_stage || b->step != BOSS_FINISH_OUT) b->beck_t += dt;
    message_update(&b->msg, mixer, dt);
    if (b->shake_scale > 0.0f && (b->shake_t += dt) >= BOSS_SHAKE_TIME) b->shake_scale = 0.0f;
    for (int i = 0; i < BOSS_DOORS; i++) {
        BossDoor *d = &b->doors[i];
        const float before = d->anim_t;
        d->anim_t = fminf(fmaxf(d->anim_t + (d->open ? dt : -dt), 0.0f), b->door_len);
        if ((before < b->door_len * 0.5f) != (d->anim_t < b->door_len * 0.5f)) b->walls_dirty = 1;
    }
    if (b->bs10 != BS10_HIDDEN) boss_bs10_update(b, mixer, dt);
    if (b->mid) {
        boss_mid_update(b, mixer, p, fx, dt);
        boss_weak_update(b, fx);
        return;
    }
    if (!b->stage_finish && (p->y > b->room_y) != b->near) {
        b->near = p->y > b->room_y;
        b->walls_dirty = 1;
    }
    if (allowed && !b->call_touched && p->dead_time <= 0.0f && boss_touching(boss_call_trigger, p)) {
        b->call_touched = 1;
        boss_open_message(b, mixer, BOSS_MS0014);
    }
    /* A restart at a checkpoint during the fight sets the room up again. */
    if (b->step == BOSS_FIGHT && player_has_event(p, PEV_RESPAWN)) {
        boss_attack_stop(b, mixer, fx);
        boss_end_weaken(b, fx);
        boss_xel_end(b, fx);
        b->slow_t = b->slow_delay = 0.0f;
        boss_stop(b, mixer, BOSS_CUE_MOVE_LP);
        b->step = BOSS_IDLE, b->bs10 = BS10_HIDDEN, b->health = b->health_max;
        b->ai = BOSS_AI_INIT, b->ai_t = 0.0f, b->direction = -1;
        b->previous_attack = b->stationary_attacks = 0;
        b->skip1 = b->skipped = b->ms16_done = 0;
        b->walls_dirty = 1;
        boss_music(b, mixer, "bgm1");
    }
    switch (b->step) {
    case BOSS_IDLE:
        if (allowed && p->dead_time <= 0.0f && boss_touching(boss_host_trigger, p)) {
            /* ActorFactoryBoss: Bs10 waits at X 990 for BossNotifyState 1. */
            boss_bs10_state(b, BS10_WAIT);
            b->notify = 0;
            b->pos[0] = BOSS_START_X, b->pos[1] = b->home_y, b->pos[2] = b->home_z;
            b->yaw = b->target_yaw = BOSS_YAW_START;
            b->speed = 0.0f;
            boss_clip(b, BC_STAY, 1);
            b->hud_hidden = 1;
            boss_step(b, BOSS_START_DELAY);
        }
        break;
    case BOSS_START_DELAY:
        if (b->step_t >= BOSS_DELAY_START) {
            boss_shake(b, BOSS_SHAKE_SCALE);
            boss_play(b, mixer, BOSS_CUE_WALL);
            boss_beck(b, BB_SURPRISE);
            boss_open_message(b, mixer, BOSS_MS0015);
            boss_step(b, BOSS_SURPRISE);
        }
        break;
    case BOSS_SURPRISE:
        /* PlayerDemoAnim_0 End Anim -> Delay_3 -> PlayerDemoAnim_2 (SurpriseReturn -> Stay). */
        if (b->beck_clip_k == BB_SURPRISE && b->beck_t >= b->beck_len[BB_SURPRISE] + BOSS_SURPRISE_WAIT)
            boss_beck(b, BB_SURPRISE_RETURN);
        if (b->msg.ended && b->message == BOSS_MS0015) {
            boss_door(b, mixer, 0, 1);
            boss_step(b, BOSS_WALK_DELAY);
        }
        break;
    case BOSS_SHAKE_SKIP:
        /* Fade out 0.3 s, close MS0015, PlayerDemoAnim_1, Delay_9 0.5 s, fade in; Finished -> door, Delay_0. */
        if (prev < BOSS_SKIP_FADE_OUT && b->step_t >= BOSS_SKIP_FADE_OUT) {
            message_stop(&b->msg);
            b->shake_scale = 0.0f;
            boss_beck(b, BB_SURPRISE_RETURN);
        }
        if (b->step_t < BOSS_SKIP_FADE_OUT) b->black = b->step_t / BOSS_SKIP_FADE_OUT;
        else if (b->step_t < BOSS_SKIP_FADE_OUT + BOSS_SKIP_HOLD) b->black = 1.0f;
        else b->black = fmaxf(0.0f, 1.0f - (b->step_t - BOSS_SKIP_FADE_OUT - BOSS_SKIP_HOLD) / BOSS_FADE);
        if (b->step_t >= BOSS_SKIP_FADE_OUT + BOSS_SKIP_HOLD + BOSS_FADE) {
            boss_door(b, mixer, 0, 1);
            boss_step(b, BOSS_WALK_DELAY);
        }
        break;
    case BOSS_WALK_DELAY:
        if (b->step_t >= BOSS_DELAY_WALK) {
            b->beck_clip_k = -1;
            boss_step(b, BOSS_WALK);
        }
        break;
    case BOSS_WALK:
        if (p->y >= BOSS_NOTE5_Y) {
            /* Finished: Gm38_0 closes; BGM_INTRO (fade in 1 s) -> MS0016, BossNotifyState 1, KismetSkip_0. */
            boss_door(b, mixer, 0, 0);
            boss_music(b, mixer, "intro");
            b->music_gain = 0.0f;
            boss_open_message(b, mixer, BOSS_MS0016);
            b->notify = 1;
            boss_step(b, BOSS_APPEAR);
        }
        break;
    case BOSS_APPEAR:
        if (b->music_gain < 1.0f) {
            b->music_gain = fminf(1.0f, b->music_gain + dt / BOSS_FADE);
            if (mixer) audio_music_gain(mixer, b->music_gain);
        }
        if (b->msg.ended && b->message == BOSS_MS0016) b->ms16_done = 1;
        if (b->ms16_done && b->message == BOSS_MS0016 && b->notify >= 2) boss_open_message(b, mixer, BOSS_MS0017);
        if (b->msg.ended && b->message == BOSS_MS0017) b->notify = 4;
        if (b->notify == 5) {
            boss_play(b, mixer, BOSS_CUE_ZOOM);
            b->cam_t = 0.0f;
            boss_step(b, BOSS_ZOOM);
        }
        break;
    case BOSS_ZOOM:
        b->cam_t += dt;
        if (b->step_t >= BOSS_INTERP_LEN) {
            /* Interp_6 Completed: ShowBossBackground, BossEncounter10, bgm_boss_appear, Delay_13. */
            boss_music(b, mixer, "boss_appear");
            if (mixer) audio_music_gain(mixer, 1.0f);
            b->encounter_t = 0.0f;
            b->encounter_frame = 0;
            boss_play(b, mixer, BOSS_CUE_ENCOUNTER);  /* frame 0: EI PlaySEEncounter */
            boss_step(b, BOSS_ENCOUNTER);
        }
        break;
    case BOSS_ENCOUNTER: {
        b->cam_t += dt;
        const int before = b->encounter_frame;
        b->encounter_t += dt;
        b->encounter_frame = (int)(b->encounter_t * RESULT_FPS);
        if (b->encounter && b->encounter->frame_count) {
            if (b->encounter_frame >= (int)b->encounter->frame_count) b->encounter_frame = (int)b->encounter->frame_count - 1;
            for (int f = before + 1; f <= b->encounter_frame; f++) {
                const uint32_t ev = b->encounter->frames[f].events;
                if (ev & ENCOUNTER_EV_ENCOUNTER) boss_play(b, mixer, BOSS_CUE_ENCOUNTER);
                if (ev & ENCOUNTER_EV_MONITOR) boss_play(b, mixer, BOSS_CUE_MONITOR);
                if (ev & ENCOUNTER_EV_NAME) boss_play(b, mixer, BOSS_CUE_NAME);
                if (ev & ENCOUNTER_EV_STATUS) boss_play(b, mixer, BOSS_CUE_STATUS);
            }
        }
        if (b->step_t >= BOSS_ENCOUNTER_TIME) boss_white_out(b, mixer);
        break;
    }
    case BOSS_WHITE_OUT:
        if (b->encounter_frame >= 0) {
            b->encounter_t += dt;
            b->encounter_frame = (int)(b->encounter_t * RESULT_FPS);
            if (b->encounter && b->encounter_frame >= (int)b->encounter->frame_count)
                b->encounter_frame = (int)b->encounter->frame_count - 1;
        }
        b->white = fminf(1.0f, b->step_t / BOSS_FADE);
        if (b->step_t >= BOSS_FADE) {
            /* Returned To Normal: background off, CloseMovie (OnClose stops the encounter loop), SetBossReady,
               Beck to Note_5, ToggleCinematicMode, fade in from white. */
            b->encounter_frame = -1;
            boss_stop(b, mixer, BOSS_CUE_ENCOUNTER);
            message_stop(&b->msg);
            boss_ready(b, mixer);
            p->y = p->previous_y = BOSS_NOTE5_Y;
            p->z = p->previous_z = BOSS_NOTE5_FEET;
            p->facing = 1;
            b->beck_clip_k = -1;
            boss_step(b, BOSS_WHITE_IN);
        }
        break;
    case BOSS_WHITE_IN:
        b->white = fmaxf(0.0f, 1.0f - b->step_t / BOSS_FADE);
        if (b->step_t >= BOSS_FADE) {
            /* Player op, PlayerWaiting, StartBattle (state 7), HUD in; BGM_BOSS only after a skip. */
            b->notify = 7;
            b->hud_hidden = 0;
            if (b->skipped) boss_music(b, mixer, "boss");
            boss_step(b, BOSS_FIGHT);
        }
        break;
    case BOSS_FIGHT:
        boss_fight(b, mixer, p, fx, dt);
        break;
    case BOSS_DYING:
        boss_attack_stop(b, mixer, fx);
        if (b->step_t >= BOSS_DYING_TIME) {
            /* BossBattleEndScene: Player no-op, PlayerDemo, HUD out; [kill room] white fade + music fades. */
            b->hud_hidden = 1;
            boss_play(b, mixer, BOSS_CUE_WHITE);
            boss_step(b, BOSS_DEFEAT_OUT);
        }
        break;
    case BOSS_DEFEAT_OUT:
        if (!b->finish_cut) {
            b->white = fminf(1.0f, b->step_t / BOSS_DEFEAT_FADE);
            b->music_gain = fmaxf(0.0f, 1.0f - b->step_t / BOSS_DEFEAT_FADE);
            if (mixer) audio_music_gain(mixer, b->music_gain);
        }
        if (b->finish_cut || b->step_t >= BOSS_DEFEAT_FADE) {
            static const MessagePage finish_message = {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck",
                                                        "C'mon! Snap out of it...now!", "boss_finish_voice"};
            const float space[3] = {0,-15000,0}, xell[3] = {0,-14792,0};
            b->bs10 = BS10_HIDDEN;
            b->beck_clip_k = BB_FINISH;
            b->beck_t = 0.0f;
            b->music_gain = 1.0f;
            if (mixer) audio_music_gain(mixer, 1.0f);
            boss_music(b, mixer, "boss_defeat");
            if (!b->ray) message_open(&b->msg, mixer, &finish_message, 0, 1);  /* Beck's PlBsResorptionMessage */
            if (fx) {
                /* The kill room shares the scripted world with the stage's hazards and boss effects. */
                b->finish_fx[0] = fx_spawn_cinematic(fx, b->ray ? effects_find(fx->lib, "ray_finish_space") :
                                                                  b->fx[BOSS_FX_SPACE], space);
                fx_set_rotation(fx, b->finish_fx[0], 1.57079633f, 0.0f);
                if (!b->ray) {
                    b->finish_fx[1] = fx_spawn_cinematic(fx, b->fx[BOSS_FX_FINISH_XELL], xell);
                    fx_set_yaw(fx, b->finish_fx[1], 1.57079633f);
                }
            }
            b->finish_effect_t = -1.0f;
            b->walls_dirty = 1;
            boss_step(b, BOSS_FINISH);
        }
        break;
    case BOSS_FINISH: {
        const float fade_in = fmaxf(0.0f, 1.0f - b->step_t / BOSS_DEFEAT_FADE);
        if (!b->finish_cut) b->white = fade_in;
        else if (b->ray) b->black = fade_in;
        static const float events[] = {0.88831866f,1.32987463f,1.67435086f,2.11590672f,3.42951703f};
        for (int index = 0; !b->ray && index < 5; index++)
            if (prev < events[index] && b->step_t >= events[index]) boss_play(b, mixer, BOSS_CUE_FINISH_LAND + index);
        if (!b->ray && prev < events[4] && b->step_t >= events[4]) boss_play(b, mixer, BOSS_CUE_FINISH_SHOT_LP);
        if (fx) {
            float fraction = fminf(1.0f, fmaxf(0.0f, (b->step_t - 1.67435086f) / (2.08145905f - 1.67435086f)));
            fraction *= fraction * (3.0f - 2.0f * fraction);
            const float xell[3] = {0,-14792.0f + 176.00586f * fraction,0};
            fx_move(fx, b->finish_fx[1], xell);
        }
        if (b->step_t >= (b->ray ? 7.3333335f : 5.0f) || b->finish_skipped) {
            boss_play(b, mixer, BOSS_CUE_WHITE);
            boss_step(b, BOSS_FINISH_OUT);
        }
        break;
    }
    case BOSS_FINISH_OUT: {
        const float fade = b->finish_ray_last_stage ? BOSS_LAST_STAGE_RAY_FADE : BOSS_DEFEAT_FADE;
        b->white = fminf(1.0f, b->step_t / fade);
        if (b->step_t >= fade) {
            if (fx) for (int index = 0; index < 3; index++) fx_kill(fx, b->finish_fx[index]);
            b->finish_fx[0] = b->finish_fx[1] = b->finish_fx[2] = -1;
            for (int cue = BOSS_CUE_FINISH_LAND; cue < BOSS_CUES; cue++) boss_stop(b, mixer, cue);
            message_stop(&b->msg);
            b->beck_clip_k = -1;
            if (b->finish_return_to_stage) {
                /* The map's BossKilledFinished owns the return. Ray keeps the music until the result fade. */
                if (mixer && !b->finish_ray_last_stage) {
                    if (b->bank) audio_stop_cue(mixer, audio_find_cue(b->bank, "boss_finish_voice"));
                    audio_play_music(mixer, -1);
                }
                b->finish_return_to_stage = b->stage_finish = b->finish_cut = 0;
                boss_step(b, BOSS_FINISH_RETURN);
                break;
            }
            if (b->rush) {  /* BossKilledFinishedPersistant -> BossRush_BossKillRoomEnd: the next battle */
                b->white = 1.0f;
                boss_step(b, BOSS_FINISHED);
                break;
            }
            p->y = b->defeat_scene ? b->scene_beck[0] : b->stage_finish ? b->finish_return[0] : BOSS_NOTE5_Y;
            p->z = b->defeat_scene ? b->scene_beck[1] : b->stage_finish ? b->finish_return[1] : BOSS_NOTE5_FEET;
            p->previous_y = p->y;
            p->previous_z = p->z;
            p->facing = 1;
            p->vy = p->vz = 0.0f;
            if (!b->stage_finish) {
                b->pos[0] = 0.0f, b->pos[1] = b->home_y, b->pos[2] = b->home_z;
                b->yaw = b->target_yaw = BOSS_YAW_LEFT;
                boss_bs10_state(b, BS10_DEFEAT);
                boss_clip(b, BC_DEFEAT, 0);
            }
            boss_step(b, BOSS_DEFEAT);
        }
        break;
    }
    case BOSS_DEFEAT:
        b->white = fmaxf(0.0f, 1.0f - b->step_t / BOSS_DEFEAT_FADE);
        if (b->defeat_scene) {
            const float scene_t = b->step_t - b->defeat_delay, scene_prev = prev - b->defeat_delay;
            if (scene_prev < BOSS_SCENE_REPAIR && scene_t >= BOSS_SCENE_REPAIR) {
                if (fx && b->fx[BOSS_FX_REPAIR] >= 0) fx_set_scale(fx, fx_spawn(fx, b->fx[BOSS_FX_REPAIR], b->pos), 2.0f);
                boss_play(b, mixer, BOSS_CUE_PURIFY);
            }
            if (scene_prev < BOSS_SCENE_MUSIC && scene_t >= BOSS_SCENE_MUSIC) {
                boss_music(b, mixer, "menu");
                b->music_gain = 0.0f;
            }
            if (scene_t >= BOSS_SCENE_MUSIC && b->music_gain < 1.0f) {
                b->music_gain = fminf(1.0f, (scene_t - BOSS_SCENE_MUSIC) / BOSS_SCENE_MUSIC_FADE);
                if (mixer) audio_music_gain(mixer, b->music_gain);
            }
            if (!b->defeat_message && scene_t >= BOSS_SCENE_MESSAGE) b->defeat_message = 1;
            if (b->defeat_message == 3) {
                b->clear_t = 0.0f;
                b->clear_frame = b->clear_last = -1;
                boss_step(b, BOSS_CLEAR);
            }
            break;
        }
        if (prev < BOSS_REPAIR_DELAY && b->step_t >= BOSS_REPAIR_DELAY) {
            if (fx && b->fx[BOSS_FX_REPAIR] >= 0) {
                const float at[3] = {b->pos[0], b->pos[1], b->pos[2] +
                                     (b->stage_finish ? 0 : BOSS_ORIGIN_Z + BOSS_CENTER_SOCKET)};
                fx_set_scale(fx, fx_spawn(fx, b->fx[BOSS_FX_REPAIR], at), 2.0f);
            }
            boss_play(b, mixer, BOSS_CUE_PURIFY);
            if (!b->stage_finish) boss_play(b, mixer, BOSS_CUE_DEAD_DOWN);
        }
        if (b->step_t >= BOSS_REPAIR_DELAY + BOSS_DEFEAT_HOLD) {
            b->clear_t = 0.0f;
            b->clear_frame = b->clear_last = -1;
            boss_step(b, BOSS_CLEAR);
        }
        break;
    case BOSS_GET_WEAPON:
        boss_get_weapon(b, mixer, p, fx, prev, decide, dt);
        break;
    case BOSS_GET_OUT:  /* EndSpwGetEff: MN9UIFade out, FadeoutBGM, GoBackAfterStageClear */
        b->black = fminf(1.0f, b->step_t / GET_FADE);
        if (mixer) audio_music_gain(mixer, 1.0f - b->black);
        if (b->step_t >= GET_FADE) boss_step(b, BOSS_FINISHED);
        break;
    default:
        boss_end_steps(b, mixer, decide, dt);
        break;
    }
    boss_weak_update(b, fx);
    if (!b->stage_finish) boss_walls(b, crates, grid);
}

/* Sets a mid-boss room up (after tutorial_boss_init); a new run calls it again. */
static inline void tutorial_boss_mid_init(TutorialBoss *b, const BossMidRoom *room) {
    b->mid = 1;
    b->room = *room;
    for (int i = 0; i < BOSS_DOORS; i++) b->door_y[i] = room->door_y[i];
    b->door_x = 0.0f, b->door_z = room->floor;
    b->home_y = room->spawn_y, b->home_z = room->floor + (BOSS_Z - BOSS_DOOR_Z);  /* the Tutorial's Note_3 height */
    b->room_y = room->door_y[0] - BOSS_MID_NEAR;
    b->ceiling = room->ceiling;
    b->health_max = room->health;
    b->weaken_max = room->weaken, b->heal_weaken = room->heal_weaken;
    memcpy(b->homing_start, room->homing_start, sizeof(b->homing_start));
    boss_mid_reset(b, NULL, NULL);
}

static inline void tutorial_boss_start_finish(TutorialBoss *boss, AudioMixer *mixer, const Player *player,
                                              const float center[3], const float camera[3],
                                              const ResultThresholds *thresholds) {
    boss->stage_finish = 1;
    boss->finish_skipped = boss->finish_return_to_stage = boss->finish_ray_last_stage = boss->finish_menu_music = 0;
    boss->thresholds = thresholds;
    boss->finish_return[0] = player->y;
    boss->finish_return[1] = player->z;
    if (camera) memcpy(boss->finish_camera, camera, sizeof(boss->finish_camera));
    boss->finish_angles[0] = boss->finish_angles[1] = boss->finish_angles[2] = 0;
    memcpy(boss->pos, center, sizeof(boss->pos));
    boss->bs10 = BS10_HIDDEN;
    boss->hud_hidden = 1;
    boss->music_gain = 1;
    if (!boss->finish_cut) boss_play(boss, mixer, BOSS_CUE_WHITE);
    boss_step(boss, BOSS_DEFEAT_OUT);
}

/* SubSeq_BossKilled with BossSpecialResorption (Battalion): after the kill room Beck stands at beck (y, z), the
   SpecialResorptionEffect at the boss centre, bgm_menu, then the caller's SeqAct_BsDefeatMessage before EffectClear. */
static inline void tutorial_boss_defeat_scene(TutorialBoss *boss, float beck_y, float beck_z) {
    boss->defeat_scene = 1;
    boss->defeat_message = 0;
    boss->defeat_delay = 0.0f;
    boss->scene_beck[0] = beck_y;
    boss->scene_beck[1] = beck_z;
}

/* Ray's Colosseum BossKilledFinished bypasses EffectClear and goes straight to the result delay. */
static inline void tutorial_boss_start_clear(TutorialBoss *b, const ResultThresholds *thresholds) {
    b->thresholds = thresholds;
    b->clear_t = 0.0f;
    b->clear_frame = b->clear_last = -1;
    b->epilogue_time = 0.0f;
    boss_step(b, b->finish_ray_last_stage ? BOSS_CLEAR_DELAY : BOSS_CLEAR);
}

/* After the result (instead of GoBack at once): a stage scene of this length with its black fades. */
static inline void tutorial_boss_epilogue(TutorialBoss *b, float length, const float fade[4]) {
    b->epilogue_time = length;
    memcpy(b->epilogue_fade, fade, sizeof(b->epilogue_fade));
}

/* The epilogue's clock, -1 outside it. */
static inline float tutorial_boss_epilogue_t(const TutorialBoss *b) {
    return b->step == BOSS_EPILOGUE ? b->step_t : b->step == BOSS_FINISHED && b->epilogue_time > 0.0f ? b->epilogue_time : -1.0f;
}

static inline void tutorial_boss_end_update(TutorialBoss *b, AudioMixer *mixer, int decide, float dt) {
    b->white = b->black = 0.0f;
    b->absorb_level = -1;
    b->step_t += dt;
    boss_end_steps(b, mixer, decide, dt);
}

/* After enemies_update: what the result screen counts. */
static inline void tutorial_boss_stats(TutorialBoss *b, const Player *p, const Enemies *e, int controllable, float dt) {
    result_stats_update(&b->stats, p, e, controllable && b->step < BOSS_DYING, dt);
    b->stage_score = (int)e->score;
}

static inline void tutorial_boss_input(const TutorialBoss *b, PlayerInput *in) {
    if (!tutorial_boss_locks_input(b)) return;
    memset(in, 0, sizeof(*in));
    if (tutorial_boss_walking(b)) in->move = 1.0f;
}

static inline const MessagePlayer *tutorial_boss_message(const TutorialBoss *b) {
    return message_active(&b->msg) ? &b->msg : NULL;
}

/* Fade over the scene: alpha, *white = 1 for a white fade. */
static inline float tutorial_boss_fade(const TutorialBoss *b, int *white) {
    *white = b->white > 0.0f;
    if (b->step == BOSS_FINISHED && b->rush) return *white = 1, 1.0f;
    if (b->step == BOSS_FINISHED && b->epilogue_time > 0.0f) return 1.0f;
    if (b->step == BOSS_VOLUME || b->step == BOSS_RESULT || b->step == BOSS_FINISHED) return 0.0f;
    return *white ? b->white : b->black;
}

/* ResultBasic while open, else NULL; finished: the caller returns to the title (GoBack). */
static inline const ResultScreen *tutorial_boss_result(const TutorialBoss *b) {
    return b->step == BOSS_RESULT || (b->step == BOSS_FINISHED && !b->get_weapon && b->epilogue_time <= 0.0f)
               ? &b->result : NULL;
}

/* After the result: Beck wins form weapon (the first clear) with MN9UISpwImageEff / MN9UISpwGetEff's movies. */
static inline void tutorial_boss_get_weapon(TutorialBoss *b, int weapon, const StartEffect *image,
                                            const StartEffect *banner) {
    b->get_weapon = weapon;
    b->spw_image = image;
    b->spw_banner = banner;
}

/* The get-weapon movies' frames to draw (image under banner), -1 = none. */
static inline void tutorial_boss_spw_frames(const TutorialBoss *b, int *image, int *banner) {
    const int on = b->step == BOSS_GET_WEAPON || b->step == BOSS_GET_OUT;
    *banner = on ? b->banner_frame : -1;
    /* the banner's window covers the holograms once it is in */
    *image = on && b->banner_frame < 17 ? b->image_frame : -1;
}

static inline int tutorial_boss_finished(const TutorialBoss *b) { return b->step == BOSS_FINISHED; }

/* The form won by the get-weapon scene, unlocked before the save records the clear (bits for player_set_weapons). */
static inline unsigned tutorial_boss_weapons(const TutorialBoss *b) {
    return b->get_weapon && b->get_changed ? 1u << b->get_weapon : 0u;
}

/* WorldInfo.Game.SetGameSpeed: scales the simulation's time step (BossBeforeDying, StartResorptionSlow). */
static inline float tutorial_boss_game_speed(const TutorialBoss *b) {
    if (b->step == BOSS_DYING) return BOSS_DYING_SPEED;
    return b->slow_t > 0.0f ? BOSS_SLOW_SPEED : 1.0f;
}

/* This frame's absorb for the percent / combo overlays (src/absorb_fx.h): TimerLevel, or -1. */
static inline int tutorial_boss_absorbed(const TutorialBoss *b, float pos[3]) {
    if (b->absorb_level >= 0) memcpy(pos, b->absorb_pos, sizeof(b->absorb_pos));
    return b->absorb_level;
}

/* src/boss_gauge.h inputs (MN9CokMain.UpdateBoss); returns whether the HUD shows the boss gauge. */
static inline int tutorial_boss_gauge(const TutorialBoss *b, int *health, int *recovering, int *weak) {
    *health = b->health;
    *recovering = b->health - (int)b->weaken;
    *weak = b->weak_t > 0.0f;
    if (b->mid)
        return b->step == BOSS_FIGHT || b->step == BOSS_MID_EXPLODE ||
               (b->step == BOSS_MID_DROP && b->step_t >= BOSS_MID_HANG);
    return b->step >= BOSS_FIGHT && b->step < BOSS_RESULT && !b->hud_hidden;
}

/* Bs10's body colour: StartWeakenEffect pulses WeakenBodyColor + 0.25 (1 + sin(pi t)) (gamma-encoded). */
static inline void tutorial_boss_tint(const TutorialBoss *b, float base, float out[3]) {
    const float pulse = 0.25f * (1.0f + sinf(b->weak_t * 3.14159265f));
    for (int k = 0; k < 3; k++) out[k] = b->weak_t > 0.0f ? base * sqrtf(fminf(boss_weaken_body[k] + pulse, 1.0f)) : base;
}
static inline int tutorial_boss_encounter_frame(const TutorialBoss *b) { return b->encounter_frame; }
static inline int tutorial_boss_clear_frame(const TutorialBoss *b) { return b->clear_frame; }

/* Camera shake rotation (radians): pitch, yaw, roll. */
static inline void tutorial_boss_shake(const TutorialBoss *b, float out[3]) {
    out[0] = out[1] = out[2] = 0.0f;
    if (b->shake_scale <= 0.0f) return;
    const float left = BOSS_SHAKE_TIME - b->shake_t;
    const float w = b->shake_scale * (left < BOSS_SHAKE_BLEND_OUT ? left / BOSS_SHAKE_BLEND_OUT : 1.0f);
    for (int k = 0; k < 3; k++)
        out[k] = w * boss_shake_amp[k] * sinf(b->shake_phase[k] + boss_shake_freq[k] * b->shake_t) * (6.2831853f / 65536.0f);
}

static inline float boss_smooth(float a) {
    a = fminf(fmaxf(a, 0.0f), 1.0f);
    return a * a * (3.0f - 2.0f * a);
}

/* VTBlend_EaseInOut, BlendExp 2. */
static inline float boss_ease(float a) {
    a = fminf(fmaxf(a, 0.0f), 1.0f);
    return a < 0.5f ? 2.0f * a * a : 1.0f - 2.0f * (1.0f - a) * (1.0f - a);
}

static inline float boss_hermite(float p0, float m0, float p1, float m1, float u, float span) {
    const float u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * p0 + (u3 - 2 * u2 + u) * span * m0 + (-2 * u3 + 3 * u2) * p1 + (u3 - u2) * span * m1;
}

/* The stages' SubSeq_BossBattleEndScene cameras after GetWeapon: each arena's own CameraActor and move track
   (RelativeToInitial), one per form. Beck's and Ray's tracks differ only in the FOV change. */
typedef struct {
    int weapon;
    float middle, blend;             /* the middle key's time; the blend from the gameplay camera */
    float base[3], base_rot[2];      /* CameraActor location; pitch, yaw (degrees) */
    float pos[2][3], tangent[2][3];  /* keys at middle and 3.5; tangents at 0 and middle */
    float rot[2][3], rot_tangent[3]; /* pitch, yaw, UE roll (degrees); the tangent at middle */
} BossGetCamera;

static inline const BossGetCamera *boss_get_camera_track(int weapon) {
    static const BossGetCamera tracks[] = {
        {PLAYER_WEAPON_BATTALION, 2.6f, 0, {-2284, 96535, 261}, {0, 0},  /* Map04_MiB15 */
         {{1490.60059f, -454.53125f, -89.4011536f}, {1529.98511f, -460.398438f, -92.318634f}},
         {{1004.71503f, -308.703583f, -55.9590225f}, {74.1697388f, -11.3036652f, -5.43720818f}},
         {{-4.72412109f, -.505371094f, 0}, {-5.09765625f, -.52734375f, 0}}, {-.644204319f, -.0402118191f, 0}},
        {PLAYER_WEAPON_CRYO, 2.6f, .2f, {-2443.57007f, 55750.8984f, -2985.81006f}, {0, 0},  /* Map05_WWB13 */
         {{1660.80457f, -474.816406f, -212.18457f}, {1689.91479f, -481.863281f, -220.174561f}},
         {{1004.71503f, -308.703583f, -55.9590225f}, {55.6481323f, -13.5322342f, -14.7657166f}},
         {{-2.35107422f, -.329589844f, -.0659179688f}, {-2.4609375f, -.3515625f, -.0659179688f}},
         {-.1999681f, -.0386844091f, 0}},
        {PLAYER_WEAPON_DYNA, 2.6f, 0, {-2169.47998f, 87802.5938f, 6154.98877f}, {0, 0},  /* Map06_EGP13 */
         {{1372.05151f, -423, -172.784668f}, {1387.47754f, -427.796875f, -179.322266f}},
         {{1004.71503f, -308.703583f, -55.9590225f}, {29.8033752f, -9.26610565f, -12.0779915f}},
         {{-4.81201172f, -1.01074219f, 0}, {-5.09765625f, -1.0546875f, 0}}, {-.509059668f, -.0804236382f, 0}},
        {PLAYER_WEAPON_MIC, 2.5f, 0, {-2242.87012f, 43919.9453f, 1089.48999f}, {0, 0},  /* Map07_Mine08 */
         {{1455.92053f, -398.145996f, -338.962769f}, {1483.25073f, -420.800781f, -353.854065f}},
         {{1137.88354f, -268.370392f, -252.307159f}, {49.2673035f, -38.429924f, -25.7861404f}},
         {{-4.81201172f, -.988769531f, 0}, {-5.09765625f, -1.0546875f, 0}}, {-.482661963f, -.110103652f, 0}},
        {PLAYER_WEAPON_AVIATOR, 2.57394552f, 0, {-2668, 3675, 68272}, {0, 0},  /* Map09_RAT12 */
         {{1705.22498f, -25.3502579f, -142.800095f}, {1757.10352f, -26.4724121f, -149.242188f}},
         {{1004.71503f, -17.8009014f, -106.601624f}, {95.5658875f, -2.02031612f, -11.582077f}},
         {{-4.81201172f, -.505371094f, 0}, {-5.09765625f, -.52734375f, 0}}, {-.501632571f, -.0396108851f, 0}},
        {PLAYER_WEAPON_PYRO, 2.6f, 0, {-2242.87012f, 79247.9453f, 1089.48999f}, {0, 0},  /* Map11_OIL12_13 */
         {{1450.26233f, -386.421875f, -158.070862f}, {1483.67334f, -397.765625f, -161.853699f}},
         {{1177.51721f, -440.912689f, -131.062866f}, {52.9043884f, -29.6079884f, -8.47674179f}},
         {{-4.8339839f, -1.01074195f, 0}, {-5.09765577f, -1.05468798f, 0}}, {-.484441012f, -.076315999f, 0}},
        {PLAYER_WEAPON_COUNTERSHADE, 2.5f, 0, {-2339.10156f, 84672.0625f, 1891.03174f}, {.87890625f, 1.0546875f},  /* Map12_WH08 */
         {{1552.38354f, -498.539063f, -119.466797f}, {1577.05933f, -510.25f, -121.546509f}},
         {{1004.71503f, -261.421265f, -74.4019089f}, {44.6881714f, -20.9517822f, -3.75724411f}},
         {{-4.83398438f, -.329589844f, -.236206055f}, {-5.09765625f, -.3515625f, -.236206055f}},
         {-.448946953f, -.0367012173f, 0}},
        {PLAYER_WEAPON_BRANDISH, 2.6f, 0, {-2723.11011f, 80271.9063f, 686.090027f}, {0, 0},  /* Map13_HIW09 */
         {{1868.89954f, -321.869629f, -386.091003f}, {1963.10925f, -329.390625f, -394.502441f}},
         {{1177.51721f, -308.703583f, -257.265472f}, {256.086975f, -16.3885841f, -46.6589813f}},
         {{-4.82734776f, -1.01316023f, 0}, {-5.09765625f, -1.0546875f, 0}}, {-.45919019f, -.0722475052f, 0}},
    };
    for (size_t i = 0; i < sizeof(tracks) / sizeof(tracks[0]); i++)
        if (tracks[i].weapon == weapon) return &tracks[i];
    return &tracks[0];
}

static inline float boss_get_camera(const BossGetCamera *track, int ray, float t, Camera *cam) {
    const float d2r = 3.14159265f / 180.0f, clamped = fminf(fmaxf(t, 0.0f), 3.5f);
    const int k = clamped >= track->middle;
    const float start = k ? track->middle : 0.0f, span = (k ? 3.5f : track->middle) - start;
    const float u = (clamped - start) / span;
    float p[3], r[3], initial[3][3], key[3][3], world[3][3];
    for (int c = 0; c < 3; c++) {
        p[c] = boss_hermite(k ? track->pos[0][c] : 0, track->tangent[k][c], track->pos[k][c],
                            k ? 0 : track->tangent[1][c], u, span);
        r[c] = boss_hermite(k ? track->rot[0][c] : 0, k ? track->rot_tangent[c] : 0, track->rot[k][c],
                            k ? 0 : track->rot_tangent[c], u, span) * d2r;
    }
    story_rotation((float[3]){track->base_rot[0] * d2r, track->base_rot[1] * d2r, 0}, initial);
    story_rotation(r, key);
    story_mul3(key, initial, world);
    story_rotator(world, r);
    Camera to = *cam;
    for (int c = 0; c < 3; c++)
        to.pos[c] = track->base[c] + p[0] * initial[0][c] + p[1] * initial[1][c] + p[2] * initial[2][c];
    to.pitch = r[0], to.yaw = r[1], to.roll = -r[2];
    /* FOVAngle 45, 40, 45 at the form change, which Ray reaches later. */
    const float f0 = ray ? 8.2f : 4.46912289f, f1 = ray ? 8.24f : 4.52088022f, f2 = ray ? 8.35f : 4.74175978f;
    float fov = 45;
    if (t >= f0 && t < f1) fov = boss_hermite(45, -16.2887573f, 40, 0, (t - f0) / (f1 - f0), f1 - f0);
    else if (t >= f1 && t < f2) fov = 40 + 5 * (t - f1) / (f2 - f1);
    const float a = t < track->blend ? boss_ease(t / track->blend) : 1.0f;
    if (a < 1.0f) {
        for (int c = 0; c < 3; c++) to.pos[c] = cam->pos[c] + (to.pos[c] - cam->pos[c]) * a;
        to.pitch = cam->pitch + (to.pitch - cam->pitch) * a;
        to.yaw = cam->yaw + (to.yaw - cam->yaw) * a;
        to.roll = cam->roll + (to.roll - cam->roll) * a;
        fov = 47 + (fov - 47) * a;  /* the gameplay camera's FOV (VIEW_SX) */
    }
    *cam = to;
    return 1 / tanf(fov * 0.5f * d2r);
}

/* cam holds the gameplay camera; returns the projection scale (1/tan(FOV/2)). */
static inline float tutorial_boss_camera(const TutorialBoss *b, Camera *cam) {
    if (b->step == BOSS_GET_WEAPON || b->step == BOSS_GET_OUT)
        return boss_get_camera(boss_get_camera_track(b->get_weapon), b->ray,
                               b->step == BOSS_GET_OUT ? 10.0f : b->step_t, cam);
    if (b->step == BOSS_FINISH || b->step == BOSS_FINISH_OUT) {
        if (!b->ray) return boss_outro_camera(fminf(b->beck_t, 5.0f), cam);
        return boss_ray_outro_camera(fminf(b->beck_t, 7.3333335f), cam);
    }
    if (b->stage_finish && b->step == BOSS_DEFEAT) {
        memcpy(cam->pos, b->finish_camera, sizeof(b->finish_camera));
        cam->pitch = b->finish_angles[0];
        cam->yaw = b->finish_angles[1];
        cam->roll = b->finish_angles[2];
        return 1.0f / tanf(45.0f * 0.5f * 0.017453293f);
    }
    if (b->step == BOSS_DEFEAT && b->step_t < 2.3f) {
        cam->pos[0] = -1400.0f, cam->pos[1] = b->home_y - 120.0f, cam->pos[2] = b->home_z + 120.0f;
        cam->yaw = 0.12f, cam->pitch = -0.08f, cam->roll = 0.0f;
        return VIEW_SX;
    }
    if (b->step != BOSS_ZOOM && b->step != BOSS_ENCOUNTER && b->step != BOSS_WHITE_OUT) return VIEW_SX;
    const float t = b->cam_t, u = boss_smooth((t - BOSS_CAM_T0) / (BOSS_CAM_T1 - BOSS_CAM_T0));
    /* FOVAngle track: 45 -> 67 at 0.19 -> 65 at 0.2. */
    const float fov = t < 0.19f ? 45.0f + 22.0f * boss_smooth(t / 0.19f) : 67.0f - 2.0f * boss_smooth((t - 0.19f) / 0.01f);
    const float d2r = 0.017453293f, sx = 1.0f / tanf(fov * 0.5f * d2r);
    float pos[3];
    for (int c = 0; c < 3; c++) pos[c] = boss_cam_pos[c] + boss_cam_move[c] * u;
    const float pitch = BOSS_CAM_PITCH * u * d2r, yaw = BOSS_CAM_YAW * u * d2r, roll = BOSS_CAM_ROLL * u * d2r;
    /* MoveToCamActor: EaseInOut (exponent 2) blend over 0.2 s from the side-scrolling camera. */
    const float a = boss_ease(t / BOSS_CAM_BLEND);
    for (int c = 0; c < 3; c++) cam->pos[c] += (pos[c] - cam->pos[c]) * a;
    cam->pitch += (pitch - cam->pitch) * a;
    cam->yaw += (yaw - cam->yaw) * a;
    cam->roll += (roll - cam->roll) * a;
    return VIEW_SX + (sx - VIEW_SX) * a;
}

/* Bs10's clip (name), time, loop and model matrix; 0 when not in the room. */
static inline int tutorial_boss_bs10_pose(const TutorialBoss *b, const char **clip, float *time, int *loop,
                                          float model[12]) {
    if (b->bs10 == BS10_HIDDEN) return 0;
    *clip = boss_clip_names[b->clip];
    *loop = b->clip_loop;
    *time = b->clip_loop ? b->clip_t : fminf(b->clip_t, b->clip_len[b->clip]);
    const float r = (b->yaw - 90.0f) * 0.017453293f, c = cosf(r), s = sinf(r);
    const float m[12] = {c, s, 0, -s, c, 0, 0, 0, 1, b->pos[0], b->pos[1], b->pos[2] + BOSS_ORIGIN_Z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* Door i: its Gm38_BossDoorOpen time and model matrix (mesh X stays world X). */
static inline void tutorial_boss_door_pose(const TutorialBoss *b, int i, float *time, float model[12]) {
    *time = b->doors[i].anim_t;
    const float z = b->mid ? b->room.door_z[i] : b->door_z;
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, b->door_x, b->door_y[i], z};
    memcpy(model, m, sizeof(m));
}

/* Beck's pose while the scene animates him; 0 = his own animation. */
static inline int tutorial_boss_beck_pose(const TutorialBoss *b, const Player *p, AnimLayer *from, AnimLayer *to,
                                          float *blend) {
    if (b->beck_clip_k < 0) return 0;
    if (b->beck_clip_k == BB_GET_START || b->beck_clip_k == BB_APPEAR) {
        const int *k = b->beck_clips;
        const float u = b->beck_t;
        if (b->beck_clip_k == BB_GET_START) {
            const float l = b->beck_len[BB_GET_START];
            if (k[BB_GET_START] < 0 || k[BB_GET_CHARGE] < 0) return 0;
            *to = u < l ? (AnimLayer){k[BB_GET_START], u, 0} : (AnimLayer){k[BB_GET_CHARGE], u - l, 0};
        } else {
            const float l = b->beck_len[BB_APPEAR] * 0.5f;  /* Appear at rate 2 */
            if (k[BB_APPEAR] < 0 || k[BB_STAY] < 0) return 0;
            *to = u < l ? (AnimLayer){k[BB_APPEAR], u * 2.0f, 0} : (AnimLayer){k[BB_STAY], u - l, 1};
        }
        *from = p->to;
        *blend = fminf(1.0f, u / 0.1f);
        return 1;
    }
    if (b->beck_clip_k == BB_FINISH) {
        *from = *to = (AnimLayer){b->beck_clips[BB_FINISH], fminf(b->beck_t, b->ray ? 7.5f : 5.0f), 0};
        *blend = 1.0f;
        return b->beck_clips[BB_FINISH] >= 0;
    }
    const int *k = b->beck_clips;
    const int first = b->beck_clip_k, last = first == BB_SURPRISE ? BB_SURPRISE_STAY : BB_STAY;
    if (k[first] < 0 || k[last] < 0) return 0;
    const float u = b->beck_t, l1 = b->beck_len[first];
    *to = u < l1 ? (AnimLayer){k[first], u, 0} : (AnimLayer){k[last], u - l1, 1};
    *from = p->to;
    /* bDemoAnimState switches the full body (BlendByProperty 0.1 s); later clips play on the same node. */
    *blend = first == BB_SURPRISE ? fminf(1.0f, u / 0.1f) : 1.0f;
    return 1;
}

static inline int tutorial_boss_outro(const TutorialBoss *b) {
    return b->step == BOSS_FINISH || b->step == BOSS_FINISH_OUT;
}

#define BOSS_RAY_FINAL_LASER 6.15f
/* The kill room has no bloom for speed, but Ray's lasers and teleports need their glow; Vita: the final laser only. */
static inline int tutorial_boss_finish_bloom(const TutorialBoss *b, int final_laser_only) {
    return b->ray && tutorial_boss_outro(b) && (!final_laser_only || b->finish_effect_t >= BOSS_RAY_FINAL_LASER);
}

static inline void tutorial_boss_beck_model(const TutorialBoss *b, float model[12]) {
    if (!tutorial_boss_outro(b)) return;
    const float transform[12] = {0,-1,0,1,0,0,0,0,1,0,-15008,16.1f};
    memcpy(model, transform, sizeof(transform));
    if (b->ray) model[11] -= 64.0f;  /* PL03_Body's mesh origin */
}

static inline uint32_t tutorial_boss_beck_body(const TutorialBoss *b, const Player *p, const Character *beck) {
    if (!tutorial_boss_outro(b)) return player_body(p, beck);
    if (b->ray) {
        /* Pl03_BossKillPlayer: left hand and right claw, then MaterialChange swaps their looks at 1.505 s. */
        return character_body(beck, CHAR_BODY_NORMAL) | CHAR_RAY_ARMS(PLAYER_RAY_HAND_FORM, PLAYER_RAY_CLAW_FORM) |
               (b->beck_t >= 1.505f ? CHAR_RAY_FINISH_LOOK : 0);
    }
    const uint32_t body = character_body(beck, b->beck_t < 0.88831866f ? CHAR_BODY_DASH : CHAR_BODY_NORMAL) |
                          player_arm_form(p);
    /* Retro_BossKillPlayer keeps the normal hands: the Retro Hero model has no finisher hands. */
    return body | (b->beck_t >= 1.32987463f && character_has_flag(beck, CHAR_HAND_FINISH) ? CHAR_HAND_FINISH : 0);
}

static inline int tutorial_boss_beck_photon(const TutorialBoss *b, const Player *p) {
    if (b->ray && tutorial_boss_outro(b)) return 0;
    if (b->step == BOSS_GET_WEAPON && b->step_t >= b->beck_len[BB_GET_START] && !b->get_changed)
        return 1;  /* ChangeDashMaterial(true) */
    return tutorial_boss_outro(b) ? b->beck_t < 0.88831866f ||
                                  (b->beck_t >= 1.32987463f && b->beck_t < 1.67435086f) : player_photon(p);
}

static inline void tutorial_boss_finish_effects(TutorialBoss *boss, EffectWorld *world, const Character *character,
                                               const float (*skin)[12], const float model[12], AudioMixer *mixer) {
    if (!boss->ray || boss->step != BOSS_FINISH || !world || !world->lib) return;
    static const struct { float time; const char *effect; } events[] = {
        {1.45f, "ray_finish_flame"}, {2.2f, "ray_finish_vanish"}, {2.8f, "ray_finish_laser"},
        {3.1f, "ray_finish_vanish"}, {3.3f, "ray_finish_laser"}, {3.6f, "ray_finish_vanish"},
        {3.7f, "ray_finish_laser"}, {3.8f, "ray_finish_vanish"}, {3.95f, "ray_finish_laser"},
        {4.0f, "ray_finish_vanish"}, {4.15f, "ray_finish_laser"}, {4.2f, "ray_finish_vanish"},
        {4.35f, "ray_finish_laser"}, {4.4f, "ray_finish_vanish"}, {4.55f, "ray_finish_laser"},
        {4.9f, "ray_finish_vanish"}, {5.35f, "ray_finish_vanish"}, {BOSS_RAY_FINAL_LASER, "ray_finish_final"}
    };
    float center[3] = {model[9], model[10], model[11] + 75.0f};
    character_socket(character, "Center", skin, model, center);
    for (unsigned event = 0; event < sizeof(events) / sizeof(events[0]); event++) {
        if (boss->finish_effect_t >= events[event].time || boss->step_t < events[event].time) continue;
        float position[3];
        memcpy(position, center, sizeof(position));
        if (strstr(events[event].effect, "laser") || !strcmp(events[event].effect, "ray_finish_final"))
            character_socket(character, "EndLaser", skin, model, position);
        const int handle = fx_spawn_projectile(world, effects_find(world->lib, events[event].effect), position);
        if (mixer && boss->bank) {
            const char *cue = event == 0 ? "ray_finish_stance" : !strcmp(events[event].effect, "ray_finish_final") ?
                              "ray_finish_final" : !strcmp(events[event].effect, "ray_finish_vanish") ?
                              "ray_finish_teleport" : "ray_finish_laser";
            audio_play(mixer, audio_find_cue(boss->bank, cue), 1.0f);
        }
        fx_set_yaw(world, handle, 1.57079633f);
        if (strstr(events[event].effect, "laser") || !strcmp(events[event].effect, "ray_finish_final")) {
            for (uint32_t socket = 0; socket < character->socket_count; socket++) {
                const CharSocket *laser = &character->sockets[socket];
                if (strcmp(laser->name, "EndLaser")) continue;
                float basis[9];
                for (int axis = 0; axis < 3; axis++) {
                    float posed[3];
                    for (int component = 0; component < 3; component++)
                        posed[component] = character->inv_bind[laser->bone][axis] * skin[laser->bone][component] +
                                           character->inv_bind[laser->bone][3 + axis] * skin[laser->bone][3 + component] +
                                           character->inv_bind[laser->bone][6 + axis] * skin[laser->bone][6 + component];
                    for (int component = 0; component < 3; component++)
                        basis[axis * 3 + component] = posed[0] * model[component] + posed[1] * model[3 + component] +
                                                      posed[2] * model[6 + component];
                }
                const float socket_basis[9] = {basis[6], basis[7], basis[8], -basis[0], -basis[1], -basis[2],
                                                -basis[3], -basis[4], -basis[5]};
                fx_set_basis(world, handle, socket_basis);
                break;
            }
        }
        if (event == 0) boss->finish_fx[2] = handle;
    }
    fx_move(world, boss->finish_fx[2], center);
    boss->finish_effect_t = boss->step_t;
}

#endif
