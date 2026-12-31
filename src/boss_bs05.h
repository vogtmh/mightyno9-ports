#ifndef MN9_BOSS_BS05_H
#define MN9_BOSS_BS05_H
/* Battalion (MN9Bs05Pawn, Bs05_Battle archetype), the Military Base boss, in its arena (Map04_MiB15:
   MN9HostPlayerTrigger_1 starts it, Note_6 is its spawn point). A port of the class script's state machine with the
   difficulty-0 tables (the port's Normal):
   - action sets (SetActionPatternTbl, drawn without replacement by LotteryActionPattern): A JumpS, FootMissile;
     B JumpL x2; C JumpL, GatlingLanded; D JumpL, GatlingLanded, CeilingJump; E (added 10 s after MainGun ends)
     JumpL, JumpS, Ignition, GatlingLanded, CeilingJump. Each ends in StateWait. At a set's end, at or
     below half Health and not yet in ExMode, ActionSetGun (ReadyMainGun, MainGun) runs once and switches to the
     ExMode sets (B_Ex JumpL x2, GatlingLanded; D_Ex JumpL, GatlingLanded, CeilingJump, Ignition, FootMissile);
   - jumps JumpHeightTbl / JumpSpeedTbl (S 1200 / 2000, L 2000 / 500, main gun 1500 / 5000, ceiling 5000 / 300),
     the landing turns to Beck (TurnLanded) when he is behind;
   - GatlingLanded: four flat MN9Shell_Bs05Gatling shots from the gatling's Fire1..6 sockets then four slanted ones;
     the ceiling attack hovers under the ceiling (StateGatlingCeilingAtk, six shots down) and falls onto Beck;
   - FootMissile: four missiles crawl along the floor and rise straight up once they pass Beck
     (MN9Shell_Bs05FootMissile.CheckStartHoming);
   - MainGun: the shell deals heavy damage in flight and sticks in the wall as a bomb that Ignition sets off unless
     Cryosphere froze it. A Cryosphere hit freezes Battalion (FreezeTime 10): slower, and weakened it stands frozen;
   - boss damage rules (MN9BossPawn): hits fill WeakenAccumulationDamage by AttackKindDamageRate, at the
     WeakenThreshold 100 (or the remaining Health) it is weakened while it keeps fighting, HealWeaken drains the
     accumulation 20 a second after 3 s; a dash absorbs it (StateResorption): Health -= the accumulation, Health 600.
   Hits and technical bonuses: FINE PLAY when every flat gatling shot or the main gun shell passed a grounded Beck. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "colo_wurm_cinema.h"
#include "crate.h"
#include "enemy.h"
#include "particles.h"
#include "player.h"
#include "boss_rates.h"

#define BOSS_CARD_ZOOM .394338f      /* the card camera's InterpData (InterpLength .3943380117416382) */
#define BOSS_CARD_HOLD 5.0f          /* Delay after ShowBossBackground, then the white NotifyStartFade */
#define BOSS_CARD_FADE .5f           /* each white fade (out, then in after the camera returns) */

#define BS05_HEALTH 600
#define BS05_WEAKEN 100              /* WeakenThreshold */
#define BS05_CONTACT_DAMAGE 4        /* Bs05_Battle MyHitAttack */
#define BAT_GAT_ZONE_RADIUS 60.0f    /* MN9Shell_Bs05GatlingShield CollisionCylinder */
#define BAT_GAT_ZONE_HEIGHT 20.0f
#define BAT_GAT_ZONE_DAMAGE 3
#define BS05_HALF_WIDTH 70.0f        /* the body (its cylinder is 48 x 100; the arms reach further) */
#define BS05_HEIGHT 240.0f
#define BS05_GRAVITY 1800.0f
#define BS05_WEAK_TIME 4.0f          /* the other arena bosses: collapsed before they get up again unabsorbed */
#define BS05_DYING_TIME 0.125f       /* MN9BossPawn.BossBeforeDying: Sleep(0.125) at game speed .1, then the kill room */
#define BS05_RESORPTION 200.0f       /* MN9Shell_Resorption 200 x 200 */

/* Battalion (Bs05_Battle defaults, difficulty 0 entries of the tables). */
#define BAT_RADIUS 48.0f             /* cylinder: the walls stop it */
#define BAT_WALL_MARGIN 240.0f       /* full animated arms reach 232 units beyond the pawn */
#define BAT_WEAKEN_WAIT 0.5f         /* WeakenWaitTimeTbl */
#define BAT_LAND_WAIT 0.1f           /* LandWaitTimeTbl / WeakenLandWaitTimeTbl */
#define BAT_HEAL_DELAY 3.0f          /* HealWeakenStartTime */
#define BAT_HEAL 20.0f               /* HealWeakenDamage per HealWeakenInterval 1 s */
#define BAT_WEAKEN_EXTENT 1.5f       /* WeakenExtentTime: after an absorb */
#define BAT_PATTERN_E_TIME 10.0f     /* AddPatternE_Timer */
#define BAT_SHOT_RADIUS 10.0f        /* gatling shells and missiles */
#define BAT_GATLING_SPEED 1200.0f    /* MN9Shell_Bs05Gatling */
#define BAT_GATLING_DAMAGE 3
#define BAT_GATLING_LIFE 2.0f
#define BAT_MISSILES 4
#define BAT_MISSILE_SPEED 1000.0f    /* MN9Shell_Bs05FootMissile */
#define BAT_MISSILE_DAMAGE 3
#define BAT_MISSILE_LIFE 4.0f
#define BAT_MISSILE_TRIGGER 100.0f   /* CheckStartHoming: within this of Beck once it passed him */
#define BAT_SHELL_SPEED 3000.0f      /* MN9Shell_Bs05MainBullet */
#define BAT_SHELL_DAMAGE 12          /* Heavy hit without a full-health one-shot, unlike the original HAP_Kill. */
#define BAT_SHELL_RADIUS 40.0f
#define BAT_SHELL_HEIGHT 20.0f
#define BAT_SHELL_FREEZE 10.0f       /* FreezeTime */
#define BAT_BLAST_RADIUS 680.0f      /* HitAttackBomb */
#define BAT_BLAST_DAMAGE 10
#define BAT_BLAST_OMEN 1.0f
#define BAT_BLASTS 3
#define BAT_HIT_COOLDOWN 0.1f        /* SetDamageInvincible, gated by the incoming combo */
#define BAT_FREEZE_TIME 10.0f        /* MN9BadStatusFreeze */
#define BAT_FREEZE_GRADE_GRACE 3.0f   /* FreezeResorptionGradeTime */
#define BAT_FREEZE_DOT 4.0f          /* weaken a second while frozen */
#define BAT_GUN_OMEN 2.5f            /* MainGunOmenTimeTbl */
#define BAT_FINE_PLAY 3000
#define BAT_DEFEAT_Y 96809.219f      /* SubSeq_BossKilled: Note_1 (the boss), Note_32 (Beck) */
#define BAT_BECK_Y 96075.758f
#define BAT_COLLAPSE_TIME 1.0f       /* BossSpecialResorption -> BossCollapse */
static const float bat_return_camera[3] = {-893.561f, 96846.094f, 152.045f};  /* BossKilledReturnCamera */

enum { BS05_IDLE, BS05_INTRO, BS05_WAIT, BS05_WEAK, BS05_DYING, BS05_DEAD };
/* Battalion's states (Bs05StateNameTbl), from 300 so the other arena bosses' ranges stay apart. */
enum { BAT_WAIT = 300, BAT_JUMP, BAT_JUMP_LANDED, BAT_TURN, BAT_MISSILE, BAT_GATLING, BAT_CEIL_JUMP, BAT_CEIL_ATK,
       BAT_CEIL_FALL, BAT_FREEZE_FALL, BAT_FREEZE_LANDED, BAT_READY_GUN, BAT_MAIN_GUN, BAT_IGNITION,
       BAT_RESORPTION, BAT_FREEZE, BAT_STATE_END };
/* Action set entries (BS05_SN_*). */
enum { BAT_ACT_JUMP_S, BAT_ACT_JUMP_L, BAT_ACT_MISSILE, BAT_ACT_GATLING, BAT_ACT_CEILING, BAT_ACT_READY_GUN,
       BAT_ACT_MAIN_GUN, BAT_ACT_IGNITION, BAT_ACT_WAIT };
enum { BAT_SET_A, BAT_SET_B, BAT_SET_C, BAT_SET_D, BAT_SET_E, BAT_SET_B_EX, BAT_SET_D_EX, BAT_SET_GUN, BAT_SETS };
static const signed char bat_sets[BAT_SETS][7] = {
    {BAT_ACT_JUMP_S, BAT_ACT_MISSILE, BAT_ACT_WAIT, -1},
    {BAT_ACT_JUMP_L, BAT_ACT_JUMP_L, BAT_ACT_WAIT, -1},
    {BAT_ACT_JUMP_L, BAT_ACT_GATLING, BAT_ACT_WAIT, -1},
    {BAT_ACT_JUMP_L, BAT_ACT_GATLING, BAT_ACT_CEILING, BAT_ACT_WAIT, -1},
    {BAT_ACT_JUMP_L, BAT_ACT_JUMP_S, BAT_ACT_IGNITION, BAT_ACT_GATLING, BAT_ACT_CEILING, BAT_ACT_WAIT, -1},
    {BAT_ACT_JUMP_L, BAT_ACT_JUMP_L, BAT_ACT_GATLING, BAT_ACT_WAIT, -1},
    {BAT_ACT_JUMP_L, BAT_ACT_GATLING, BAT_ACT_CEILING, BAT_ACT_IGNITION, BAT_ACT_MISSILE, BAT_ACT_WAIT, -1},
    {BAT_ACT_READY_GUN, BAT_ACT_MAIN_GUN, BAT_ACT_WAIT, -1},
};
/* JumpHeightTbl / JumpSpeedTbl: short, long, main gun, ceiling. */
enum { BAT_JUMP_S, BAT_JUMP_L, BAT_JUMP_GUN, BAT_JUMP_CEILING };
static const float bat_jump_height[4] = {1200, 2000, 1500, 5000};
static const float bat_jump_speed[4] = {2000, 500, 5000, 300};
/* BS05_SeTbl. */
enum { BAT_SE_LAND, BAT_SE_SHOT, BAT_SE_CANNON, BAT_SE_MISSILE, BAT_SE_SET_ARM, BAT_SE_JUMP, BAT_SE_DRIVE_PILE,
       BAT_SE_TRANSFORM, BAT_SE_FOOT, BAT_SE_ARM_UP, BAT_SE_CHARGE, BAT_SE_HIT, BAT_SE_EXPLOSION, BAT_SE_FREEZE,
       BAT_SE_COUNT };
/* One-shot effects bs05_effects spawns (Bs05ComEff00 landing smoke, bs05_Jumpfire, bs05_BulletFlash, bs05_BulletHit,
   bs05_Explosion, bs05_MissileSmoke). */
enum { BAT_FX_LAND, BAT_FX_JUMP, BAT_FX_FLASH, BAT_FX_SHELL_HIT, BAT_FX_EXPLOSION, BAT_FX_MISSILE_SMOKE,
       BAT_FX_REFRACT, BAT_FX_COUNT };
#define BAT_EVENTS 24

typedef struct {
    int bullet;            /* its enemy bullet (the pool moves it and hits Beck), -1 gone */
    int homing, dir;       /* StatePlSearch until it passes Beck, then StateSetHoming: straight up */
} BatMissile;

typedef struct {
    const char *suffix;
    float time;
    int loop;
} BatArmAnim;

typedef struct {
    int set, pos;                  /* PlayingActionPattern: the running set and the next entry in it, -1 none */
    int bag[BAT_SETS], bag_count;  /* ActionPatternTbl: sets not drawn yet */
    int pattern_e, ex_mode, ex_flag, main_gun;
    float pattern_e_t;             /* AddPatternE_Timer, armed by the main gun */
    int prev_state;
    int seq;                       /* step inside the state */
    float seq_t, anim_t, wait_time;
    const char *anim;              /* the body clip (BS05_* / Bs05_*) */
    int anim_loop;
    BatArmAnim gatling_anim, pile_anim;
    int jump_kind, airborne, move_dir, shots, gat_socket, damage_back, gun_omen, explosion_flag;
    float jump_speed, jump_accel, jump_start_z, hover_z;
    int weakened, hit_combo;
    float heal_t, extent_t, freeze_t, freeze_dot_t, freeze_grade_t;
    /* fine play: bPlayerOnFloor / bEndAvoidCrouchingDash / GatlingGroundFlat */
    int on_floor, avoid_done, flat_complete, fine_done[2];
    unsigned flat_volley, flat_count;
    int fine_play;                 /* FINE PLAYs to award (the mains add the bonus and clear it) */
    BatMissile missiles[BAT_MISSILES];
    /* MN9Shell_Bs05MainGun: flying, then stuck in the wall as a bomb */
    int shell, shell_stuck, shell_avoided, shell_touched, blasts;
    unsigned shell_detonations;
    float shell_y, shell_z, shell_vy, shell_vz, shell_freeze, blast_t;
    int camera_event, camera_right; /* MN9CameraBattleBs05 mode 1 and its side */
    int camera_active;             /* bs05_camera still blends (towards the event view or back) */
    float cam_pos[3], cam_at[3];
    const Character *model;
    /* Sockets relative to (plane_x, y, z), sampled from the combat pose. */
    float fire[3], fire_dir[3], gat_fire[6][3], gat_dir[3], foot[3], lfoot[4][3], rfoot[4][3];
    int sockets_valid;
    float gat_root[3];             /* MN9Shell_Bs05GatlingShield's base, relative like the sockets */
    int gat_root_valid;
    /* sound, voice and effect events for bs05_effects */
    int se[BAT_EVENTS], se_count;
    int voice[BAT_EVENTS], voice_count;
    int fx[BAT_EVENTS];
    float fx_pos[BAT_EVENTS][3];
    int fx_count;
    int msg_open;                  /* set by the caller: a message window shows (PlayVoice stays quiet) */
    int end_scene;                 /* bs05_defeat_scene ran */
    /* bs05_effects' instances */
    int omen_fx, shell_fx, shell_glow_fx, shell_hit_fx, shell_ice_fx, ice_fx, ice_kind, blast_omen_fx, charge_cue, voice_cue;
} BatData;

#define BS03_BITS 8
#define BS03_BARRIER_BITS 6
#define BS03_TRAIL 30
#define BS03_THUNDER_MAX 16
#define BS03_BREAKS 16

/* Dynatron (src/boss_bs03.h): movement, bit and discharge state. */
typedef struct {
    int move_type, table[7], table_len, table_no, lr, clockwise, check_dir, curves, round, accel_state;
    int spread[3], spread_len, spread_no, ready_attack, end_break, update_dir, creating, next;  /* next: BS03_* */
    int turn_flipped, dark, dark_applied, gacha, sound_state;
    float x, accel, move_t, angle, added_angle, dir[2], base[2], center[2], shake_w;
    float start[2], target[2], ready_time, attack_t, create_t;
    int weak, moving, canceled, fine_done;  /* weakened; an absorb interrupted a move / cost it bits; SetFinePlayFlag */
    float heal_t, extent_t, damaged[2];
    float wall_l, wall_r, floor, ceil, roof;
    int bit[BS03_BITS], bit_state[BS03_BITS], bit_type[BS03_BITS];
    float bit_to[BS03_BITS][2], bit_v[BS03_BITS][2], bit_speed[BS03_BITS];
    float bit_angle[BS03_BITS], bit_age[BS03_BITS], bit_drop[BS03_BITS], bit_rise[BS03_BITS];  /* angle: degrees */
    int bit_place[BS03_BITS], ring_count;  /* the gatling ring */
    float ring_turn;
    float bit_stick[BS03_BITS][2], bit_t;
    float bit_normal[BS03_BITS][2];  /* FloorNormal (y, z) of a stopped bit */
    int bit_opened[BS03_BITS];       /* a stopped bit ready to burst into thunderballs */
    int gatling_next;
    int beam_fx[BS03_BITS], charge_fx2, intro_fx;
    float fire_offset[3];
    int fire_valid;
    /* The barrier move (MN9Shell_Bs03Barrier and its MN9Bs03BarrierBitPawns). */
    int barrier;                     /* 0 none, 1 bits trailing the boss, 2 bits opening, 3 shield up */
    int barrier_done, goto_barrier, shielded, shape, barrier_fx, barrier_fx_shape, barrier_loop, turn_loop;
    int barrier_bit[BS03_BARRIER_BITS];
    float barrier_from[3], barrier_to[3], barrier_t, barrier_rot, speed_break, move_end_t;
    float depth, width, yaw;          /* yaw: the turning boss's model yaw (radians) during the barrier move */
    float trail[BS03_TRAIL][4];      /* OldLocations / OldRotations: x, y, z, yaw per frame, newest first */
    float bit_open_from[BS03_BARRIER_BITS][3];
    int barrier_break;               /* destroyed this frame: the break effect at barrier_from */
    /* MN9Shell_Bs03ThunderBall: crawling along the room's walls. */
    float thunder[BS03_THUNDER_MAX][2], thunder_t[BS03_THUNDER_MAX], thunder_scale[BS03_THUNDER_MAX];
    int thunder_dir[BS03_THUNDER_MAX], thunder_cw[BS03_THUNDER_MAX], thunder_on[BS03_THUNDER_MAX];
    int thunder_fx[BS03_THUNDER_MAX];
    float breaks[BS03_BREAKS][3];    /* bits broken this frame: bs03_BitBreak there */
    int break_count;
} Bs03Data;

#define BS08_BITS 4
#define BS08_SHELLS 32
#define BS08_IMPACTS 32
#define BS08_SHADOWS 2
#define BS08_BURSTS 8
#define BS08_SHADOW_LINE_POINTS 6  /* muzzle, up to four reflections, tip */

typedef struct {
    float pos[3], path[5][3], duration[4], alpha, reaction;
    int settled;
} Bs08Bit;

typedef struct {
    float pos[3], dir[3], life, speed;
    int kind, next_bit, depth, reflections, fx;  /* fx is stored as handle + 1 */
} Bs08Shell;

typedef struct {
    int kind;
    float pos[3];
} Bs08Impact;

typedef struct {
    float pos[3], dir[3], delay;
    float path[BS08_BITS + 1][3];
    int active, next_bit, points, stopped, fx;
} Bs08Warning;

typedef struct {
    float part[3], delay;
    int remaining;
} Bs08Fade;

typedef struct {
    float pos[3], pose_t, flit_t, line_t, line_lifetime;
    float line_path[BS08_SHADOW_LINE_POINTS][3], line_distance[BS08_SHADOW_LINE_POINTS];
    Bs08Fade fade;
    int point, next_point, visible, pose, flits, touch, touch_fx, line_points, line_fx;
} Bs08Shadow;

typedef struct {
    float pos[3];
    int fake;
} Bs08Burst;

/* Countershade (src/boss_bs08.h): the arena bits, their shots, and the separate terminal aim line. */
typedef struct {
    float base[3];                     /* BaseLocation (Note_0) */
    int now_point, next_point, target_point, record[3];
    int table_no, table_pos, table_bag[3], table_bag_len, attack_type;
    float jump_from_y, jump_from_z, jump_to[3], jump_apex_z;
    float jump_t, jump_time, jump_rise, jump_descent;
    int landing_clip;
    float x;                           /* depth: plane_x, or the background point 0 */
    float alpha, alpha_target;
    Bs08Fade fade;
    float chain;
    float contact_grace;
    int hit_direction, recovery_direction, damage_back, recovery_landed, defer_weaken;
    int bit, bit_depth, assault_aim, beacon_fx, aim_fx, attack_clip_done;
    float bit_t, aim_from[3], aim_to[3], shot_pose_t, shot_wait;
    const Character *model;
    Bs08Bit bits[BS08_BITS];
    Bs08Shell shells[BS08_SHELLS];
    Bs08Warning warning;
    Bs08Impact impacts[BS08_IMPACTS];
    int impact_count;
    int shadow_count;
    Bs08Shadow shadows[BS08_SHADOWS];
    Bs08Burst bursts[BS08_BURSTS];
    int burst_count, line_sound;
    unsigned sounds;                   /* SHADE_SE_* style bits for bs08_effects */
    int intro_step, intro_camera_locked, door_open;
    float intro_beat, intro_camera_from[6], door_t;
} Bs08Data;

/* Pyrogen (src/boss_bs01.h): its action, run, jumps, pillars, blasts, fires and their effect handles. */
#define BS01_PILLARS 16
#define BS01_BODY_FX 11
#define BS01_SOUNDS 8
#define BS01_BURSTS 6
typedef struct {
    float y, z, t;  /* t < 0: none */
    int spawned, fx;
} Bs01Pillar;

typedef struct {
    float x;                          /* depth off the plane (the Hellfire spot) */
    float left, right, sign_y;        /* SetWallLocation / SetHellfireSignLocation */
    int action, pattern, old[2], turn_return, phase;
    float sign_time, sign_x, move_start, last_pillar, target_y;
    int weak, check_hellfire, body_fire, hellfire, walls, shield, fire_dash, elbow, charge, hell_charge;
    float heal_t, rehellfire_t, shake;
    int hit_player, caught, damage_back, allow_fine, hit_fire;
    float jump_from[3], jump_to[3], jump_height, jump_time, jump_t;
    Bs01Pillar pillars[BS01_PILLARS];
    int last_pillar_index, pillar_count;
    float blast_t, blast_stay, blast_radius, blast_pos[3];
    int blast_hit;
    const char *anim;
    float anim_t;
    int anim_loop;
    const char *sounds[BS01_SOUNDS];
    int sound_count;
    const char *voice;
    struct { const char *system; float pos[3]; } bursts[BS01_BURSTS];
    int burst_count;
    float sockets[13][3];
    int sockets_valid;
    int wall_fx[2], body_fx[BS01_BODY_FX], hell_fx, dash_fx, charge_fx, hell_charge_fx, elbow_fx, firewall_sound;
    int cameo;        /* the forced battle's demo: 1 standing, 2 the FireEff blast (set by oil_platform.h) */
    float cameo_t;
    int intro_scene;
    float intro_scene_t;
} Bs01Data;

/* Seismic (src/boss_bs04.h). */
#define BS04_COLUMNS 9
#define BS04_COLUMN_BLOCKS 5  /* Gm50Pawn MaxBlock */
#define BS04_PILLARS 8
typedef struct {
    int drill, cat, invincible;                 /* SetArmMesh / SetLegMesh (+ CreateShield, bTackle) / SetInvincibility */
    int booking;                                /* bBattleImmediatelyAfterTheStart / bFieldChange: 16 / 28, 0 none */
    int bag[3], bag_continue[3], bag_count, history;
    int block_type, fall_pillar, end_scene;
    float pillar_t;                             /* since bFallPillar: the Gm49 pillars' fall */
    int column_count;
    float column_y0, column_wait[BS04_COLUMNS];  /* Gm50Pawn HeraldWaitTime + HeraldTime left, < 0 idle */
    int column_blocks[BS04_COLUMNS][BS04_COLUMN_BLOCKS], column_fx[BS04_COLUMNS];
    float time_lag;
    int throw_block, throw_result, throw_state;  /* crate index; 0 caught / 1 missed; 0 falling, 1 held, 2 thrown */
    float throw_vz, throw_dir, throw_check;
    float land_point;
    int rpunch_lr, rpunch_stuck;
    float rpunch_angle, rpunch_ext[2], rpunch_check;
    float rush_time, shake, damage_dir;
    float sockets[5][3];                        /* Root, L_Block, R_Block, L_Drill, R_Drill (bs04_adjust_pose) */
    int sockets_valid;
    float shield_pos[3], shield_rows[9];
    int shield_valid;
    const char *sounds[6], *voice;
    int sound_count, loop_move, loop_quake;
    int dash_fx, shield_fx, spark_fx, transform_fx;
    int fx_events;                              /* BS04_FX_* one-shots for bs04_effects */
    /* SubSeq_BossBattleStartScene (bs04_scene): its clock, the landing on it (0 before), AppearingGroundBeat's clock
       (< 0 until MS0018 ends), the catch's sparks and the demo drill's loops. */
    float scene_t, scene_land, beat_t, walk_t;
    int scene_talk, scene_spark_fx, loop_drill, loop_cutter;
    int pillar_omen_fx[BS04_PILLARS];
    unsigned pillar_started, pillar_landed, pillar_land_fx;
} Bs04Data;

/* K9, the Prison's Bs11 (src/boss_bs11.h): its eye, neck, action tables, bite / prey, called carriers and the start /
   end scenes in the elevator shaft. */
#define BS11_SOCKETS 13
#define BS11_EVENTS 8
/* Kismet outputs the main hands to prison_sanda.h: MN9Gm38Pawn_3's bOpen / Destroy, BsDemo_Npc03 (Dr. Sanda)
   bKismetNextFlag / bKismetLastFlag + bChangeLR / its replacements, Call's SeqAct_PlayerDemoAnim (call_anim). */
enum { BS11_DEMO_DOOR_OPEN = 1, BS11_DEMO_DOOR_CLOSE = 2, BS11_DEMO_DOOR_GONE = 4, BS11_DEMO_SANDA_NEXT = 8,
       BS11_DEMO_SANDA_LAST = 16, BS11_DEMO_SANDA_WIN = 32, BS11_DEMO_SANDA_AFTER = 64, BS11_DEMO_CALL = 128 };
/* EPDA_Pl02_Stay, EPDA_Pl02_DemoStay, EPDA_Pl02_GunSetupStart + EPDA_Pl02_GunSetup (prison_sanda.h PSD_CALL_*). */
enum { BS11_CALL_NONE = -1, BS11_CALL_STAY = 0, BS11_CALL_DEMO_STAY = 1, BS11_CALL_GUN = 3 };
typedef struct {
    int scene;                 /* BS11_SCENE_* of the start scene (intro_t < 0) / the end scene */
    float scene_t;
    float limits[2], after_limits[2];  /* LeftLimit / RightLimit, AfterCollisionWall* */
    int eye, eye_accept, eye_health, blind, blink;
    float eye_invincible, eye_flash;
    int normal_index, blind_index, select, call_enemy, prev_state, turn_next, jump_type;
    int reversal, landing_type, landing_step, bite, shoot_sets;
    float neck, neck_from, neck_to, neck_t, neck_time, neck_pause;
    int neck_dir, neck_phase;
    float fire_t, rapid_t;     /* FireSpanTimer (next shot), RapidFireTimer left (< 0 off) */
    int prey, prey_target;     /* BS11_PREY_*, the eaten enemy's index */
    float bite_start_y;
    int call_table[4], call_count, called;
    int fine_play, fine_ground, fine_done[2];
    float explode_t, death_t, shake;
    int shake_kind;
    float sockets[BS11_SOCKETS][3];
    int sockets_valid;
    float fire_dir[2];
    float body_flash;
    const char *anim;
    float anim_t, anim_rate;
    int anim_loop;
    const char *se[BS11_EVENTS];
    int se_count;
    unsigned fx_events;        /* BS11_FX_* one-shots for bs11_effects */
    float explosions[4][4];    /* pos + large flag of this update's dying explosions */
    int explosion_count;
    int reflect_count;
    float reflect_pos[4][2];
    int talk, help;            /* set for the main: MS0015 (talk 1), help pop-ups bits */
    int howl_fx, eye_fx, gear_loop, call_loop, electric_loop;
    int warped;                /* the start scene teleported Call under the black fade */
    float walk_y;
    /* Kismet outputs for prison_sanda.h: BS11_DEMO_* events, Call's PlayerDemoAnim (PSD_CALL_*, -1 none) */
    unsigned demo_events;
    int call_anim;
    float drop_t;              /* since BossNotifyState 1 (InterpData_8 on CameraActor_4); < 0 before */
    int skipped;               /* MN9SeqEventKismetSkip took the start scene to its white fade */
    float epilogue_t;          /* after ResultBasic (set by the main from tutorial_boss_epilogue_t); < 0 before */
    float wrap_z;              /* MN9ScrollMoveMesh's CameraPos.Z (bs11_room) */
} Bs11Data;

typedef struct {
    float from[2], to[2], t;
    int state, warning_fx, slash_fx;
    unsigned fx_events;
} Bs07Slash;

typedef struct {
    int special_setup, special_index;
    float move_y[2], spawn_floor, wall_y[2];  /* wall_y: where the arena closes around Beck */
    float special_t, special_from[2], special_to[2], limits[6];
    float special_shake_t;
    int special_shake, special_cues, posture_cue;
    Bs07Slash slashes[7];
    int aura_fx, sword_hit, sword_break, sword_repair, landing_hit;
    float freeze_t, jump_duration, slide_start_y;
    int fine_play, fine_done[2], end_scene, msg_open, voice_cue, cut_cue;
    int appearing, appearance_cut, appearance_message;
    float appearance_t;
    float landed_t;
    int card_twirl;
    int card_skipped;
    int reflect_count;          /* shots the spin shield refracted this update (eff_Reflection + reflect cue) */
    float reflect_pos[4][2];
} Bs07Data;

enum { BS06_BOMBS = 16 };

typedef struct {
    int active, facing, damage;
    float y, z, vz, timer, pitch;
    uint64_t shot_hits;
} Bs06Bomb;

typedef struct {
    int active, state, facing, turning;
    float y, z, from_y, from_z, timer, accumulation, pose_t, hit_t, hit_hold;
    uint64_t shot_hits;
    unsigned sound_events;
    int intro, phase;     /* the start scene's camera (CreateCamera(true)): 1 following, 2 parked, 3 after BossStartBattle */
    float x, vx, vy, vz, yaw;
} Bs06Camera;

typedef struct {
    int active, weak, fine_play, end_scene;
    unsigned fine_flags;
    int damaged_stay, damage_direction;
    int camera_active;
    float sweep_speed, sweep_remainder, sweep_pose_t, tackle_speed, tackle_yaw, tackle_pose_t;
    float tackle_base[3], tackle_direction[3], camera[3], camera_target[3], previous[3];
    float camera_floor, camera_pitch;  /* RoomBaseHeight and PitchAngle (degrees down) */
    float freeze, heal_timer, x;
    int normal_index, advanced_table, advanced_index;
    int half_health_started, advanced, advanced_ready;
    float advanced_timer;
    int hunt_phase, hunt_direction, hunt_frozen;
    float hunt_accel_y, hunt_accel_z, hunt_timer, hunt_floor, hunt_freeze_rate;
    float hunt_remainder, hunt_turn_length;
    float hunt_remaining, from_y, from_z, from_x;
    int hunt_dives;
    int passes, leaf_type, leaf_direction, leaf_shot, bomb_pattern, bomb_variant, bomb_line;
    int bomb_bag[3], bomb_index, leaf_bag[4], leaf_index, bomb_bag_ready, leaf_bag_ready;
    float to_z, duration;
    const Character *model;
    const Character *camera_model;  /* the drones' Bs06_Camera mesh (their jet sockets) */
    int jet_fx[6], drone_fx[4][4];  /* JetEffect/ContrailEffect/WindEffect L,R; each drone's JetEffect[0..3] */
    int powered_hunt_exit;  /* Use the Location Hunt jet cue, not generic StateLeave's. */
    Bs06Bomb bombs[BS06_BOMBS];
    Bs06Camera drones[4];
    int drone_created, difficulty;  /* original table index; the port currently runs Normal (0) */
    int rotor_on, audio_state, camera_loop_on;
    int voice_cue;
    unsigned shots_pending;
    int reflect_count;
    float reflect_pos[4][3];
    float explosions[BS06_BOMBS][3], bomb_breaks[BS06_BOMBS][3];
    int explosion_count, bomb_break_count;
    int intro_phase, intro_events, intro_sent, intro_ms15, tv_on;
    float intro_t, tv_t, intro_angle, intro_radius, intro_yaw, intro_blend, intro_from[3];
} Bs06Data;

/* Ray, the Ray stage's Bs20 (src/boss_bs20.h): the state machine, its action lists, laser, shock waves, claw and the
   forced-battle / start-scene steps. */
#define BS20_WAVES 16
#define BS20_EVENTS 12
typedef struct {
    int encounter;            /* 1, 2: MN9Bs20_1 / _2Pawn forced battles; 3: MN9Bs20_3Pawn, the stage boss */
    int progress;             /* forced battles won (bit per encounter), kept across bs20_init_stage */
    int scene, scene_step;    /* BS20_SCENE_*: the demo around the fight (0 none) */
    float scene_t, last_pc_hit_duration;
    int talk;                 /* the main opens the start scene's messages (stage_dialogue_boss) and clears this */
    int mb1_page_events;      /* MS0001 drives the intro's howls instead of the legacy timer */
    int warp_beck;            /* the main teleports Beck to warp_to (PEV_WARP) and clears this */
    float warp_to[2];
    float t, battle_time;
    float mb1_door_t;
    int mb1_door_open;
    int mb1_camera_locked;
    float mb1_camera_from[6];  /* outgoing gameplay position and yaw/pitch/roll */
    int after_turn, after_warp, air_start;
    unsigned air_dash_landings;  /* survives a same-frame transition to resorption */
    int hidden, no_hit, shield, reckless, dash_fx, brake_fx, claw_fx, howl, weak;
    float heal_t;
    float suspend_hit, howl_boot, howl_stop;
    int physics;              /* 0 walking / falling, 1 staying in the air, 2 gravity-free moving */
    float accel, speed_max, friction, dir_y, gravity_scale;
    float move_dir[2];        /* AirDashMoveDirectionVec */
    signed char patterns[6][6];
    int pattern_len[6];
    int selection[6], selection_len;
    signed char data[6][6];
    int data_len[6], data_first, data_count;
    int alpha, beta, ex_flag;
    int enable_counter, counter_checked, counter_attack, counter_history[2], counter_index;
    int dash_stay[3], dash_stay_index;
    int laser;                /* 0 off, 1 omen, 2 attack */
    float laser_angle, laser_t, laser_shot_y, laser_from[3], laser_to[3];
    float demo_x;             /* depth offset while Ray is off the gameplay plane */
    float hit_wall_t, hit_wall[3];
    float wave_boot_t[BS20_WAVES], wave_boot_y[BS20_WAVES];
    int wave_pending;
    float wave_y[BS20_WAVES], wave_t[BS20_WAVES];
    int wave_hit[BS20_WAVES];
    float claw_boot, claw_life, claw_pos[2];
    int claw_done;
    int damage_seq, hit_back_dir;
    float walls[2], ground, water_z, ground_start;
    float spawn[2];
    const char *anim;
    float anim_t, anim_rate;
    int anim_loop;
    const char *se[BS20_EVENTS];
    float se_pos[BS20_EVENTS][3];
    int se_count;
    const char *voice;
    const char *fx[BS20_EVENTS];
    float fx_pos[BS20_EVENTS][3];
    int fx_count;
    int fine_play, ground_laser_fine_pending;
    int runaway_fx, dash_fx_h, brake_fx_h, scream_fx_h, laser_fx_h, omen_fx_h, hit_wall_fx_h, claw_fx_h;
    int wave_fx[BS20_WAVES], spin_sound, scream_sound, herald_sound, music_track;
    int demo_beam_fx, demo_floor_fx, demo_xel_fx, demo_xel_sound;
    int beck_gesture;
    float beck_gesture_t;
} Bs20Data;

/* Trinity, the Colosseum's Bs13 (src/boss_bs13.h): the cloud (barrier, separation / absorption xels), the boss floor's
   seven MN9Gm45PawnBoss blocks, the worm (head, four segments) and the scenes between them. */
#define BS13_XELS 64
#define BS13_EVENTS 12
#define BS13_FLOORS 7
#define BS13_SEGMENTS 4
typedef struct {
    int kind;                  /* BS13_XEL_*, 0 free */
    unsigned beam_id;          /* stable across reuse of earlier projectile slots */
    float y, z, dir[2], speed, offset, vz;
    int fx, damage;            /* damage: 0 the usual BS13_XEL_DAMAGE */
} Bs13Xel;

typedef struct {
    int phase;                 /* BS13_PHASE_* */
    float phase_t;
    float ground, ceil, walls[2], limits[2], center_y;  /* FieldSize / MoveLimitLocation (the cloud's) */
    int talk;                  /* the main opens MS0009 (1) or MS0014 (2) and clears this */
    int warp_beck;             /* the main teleports Beck to Note_19 and clears this */
    int intro_step, intro_line, intro_return;
    int intro_bite_ready, intro_pose_ready;
    float intro_clock, jump_y, jump_z, jump_t;
    /* the cloud */
    int barrier, table[8], table_len, table_type, action, start_type, old_start[2];
    int step, turn_return, attack_step;  /* BS13_C_*, the step a turn returns to, the standby's attack */
    float step_t;
    float goal[2], vy, vz, speed, accel;
    int allow[2];
    int sep_idx, sep_count, emission;
    int ground_volley_clean;
    unsigned fine_seen, fine_pending;
    float last_xel, last_barrier, angle, angle_count, last_angle, last_barrier_angle, angle_dir;
    int weak;
    float heal_t;
    const char *anim, *anim_next;
    float anim_t, anim_len;
    int anim_loop;
    Bs13Xel xels[BS13_XELS];
    /* the boss floor (MN9Gm45PawnBossManager / MN9Gm45PawnBoss), sorted by Y */
    int floor_bound, floor_mover[BS13_FLOORS];
    float floor_y[BS13_FLOORS], floor_h[BS13_FLOORS], floor_goal[BS13_FLOORS], floor_speed[BS13_FLOORS];
    float floor_wait[BS13_FLOORS];
    int floor_state[BS13_FLOORS], floor_down[BS13_FLOORS], floor_allow_down;
    float floor_light[BS13_FLOORS];  /* LuminescenceTimer */
    const Character *cloud_model, *worm_model, *demo_core_model;
    /* World sockets from the posed models. The foot centers are optional in older packs. */
    float center[3], core[3], spine[5][3], worm_center[3], foot_center[BS13_SEGMENTS][3];
    int sockets_valid, spine_valid, worm_center_valid;
    unsigned foot_center_valid;
    /* the worm */
    float wy, wz, rush_y;
    int worm_turn; /* 1: turn in, 2: turn out */
    float wspeed, wvel;        /* BaseSpeed of the current ground move, its velocity along wfacing */
    int wfall;                 /* after losing feet: 1 the wait, 2 falling */
    float wfall_t, wfall_v, wfall_z;  /* wfall_z: the root's height while it isn't grounded */
    int head_free, turn_due;   /* the head without its skeleton, at (rush_y, head_z) */
    float head_z, beck_y, worm_harmless;
    int wfacing, wstate, waction, wtable[12], wtable_len, wtable_type, wstart;
    float wstate_t, wdir[2], wgoal, beam_dir[2];
    int beam_step;
    ColoWurmCinema wurm_cine;
    float core_from[3], demo_core_center[3], intro_head_center[3];
    float worm_rise_speed, wurm_walk_t;
    int wurm_walk_step;
    int core_stage, demo_core_floor_hit, demo_core_chip_fx, demo_core_tail_fx;
    int worm_drip_fx, worm_roar_fx, worm_shield_fx;
    float worm_appearance_t;
    int wafter, wnext;
    int segments;              /* alive bits (spine1..4) */
    unsigned seg_absorbed, seg_detached;  /* per appearance; detached feet aren't resorbed */
    unsigned rush_absorbed;               /* player absorptions on the current rush dash (Fine Play) */
    float seg_weaken[BS13_SEGMENTS], seg_heal[BS13_SEGMENTS], seg_flash[BS13_SEGMENTS];
    float seg_fall_t[BS13_SEGMENTS], seg_fall_from[BS13_SEGMENTS][3];
    int seg_weak[BS13_SEGMENTS], seg_weak_fx[BS13_SEGMENTS];
    int lobs, beam;
    float lob_t, lob_span;
    int lob_idx, lob_table, lob_old[2], lob_velocity[2];  /* DiffuseRadiationTblIdx / TblType, the last two picks */
    const char *wmain, *whead, *wfoot;
    float wmain_t, whead_t, wfoot_t;
    int wmain_loop, whead_loop;
    /* playable core and pre-results cleanup */
    int cleanup_beck;         /* Beck's pre-results reveal, also used in EX and Rush */
    int finish_ray;           /* Ray's campaign stops at Results instead of starting the reveal. */
    int final_reveal;          /* latched on the core hit so Trinity remains posed through Results */
    float core_ceiling, trinity_origin[3];
    int core_loop, core_fx_pending, core_fx, core_detail_fx;
    int core_hit;              /* BossDyingWait: the last dash's slow motion */
    float core_fx_offset[3];   /* the head's Center socket from its actor */
    /* events for bs13_effects */
    const char *se[BS13_EVENTS];
    int se_count;
    const char *fx[BS13_EVENTS];
    float fx_pos[BS13_EVENTS][3], fx_scale[BS13_EVENTS], fx_roll[BS13_EVENTS];
    int fx_count;
    unsigned wsplash;          /* parts whose splash this state already made */
    int worm_root_fx;
    float drip_t;
    int reflect_count;
    float reflect_pos[4][2];
    float beam_wait;
    unsigned beam_next;
    int emission_fx, weak_fx, discharge_loop, absorb_loop, worm_loop, beam_loop;
} Bs13Data;

typedef struct {
    const Character *model;
    int intro_step;
    float intro_air_time, intro_x;
    int volley_phase, volley_no, volley_order[4];
    int move_dir, dash_long, dash_near, sweep_started;
    float hover_near_time, sweep_left, breath_shot_time, breath_swing_time;
    int jet_omen_fx, jet_fx, freezing_fx, freezing_facing, cancel_fx;
    int hammer_damage, hammer_hit, hammer_advanced, hammer_omen_fx, hammer_fx;
    float hammer_shake;
    int reflect_count;
    float reflect_pos[4][3];
    int weak, hammer_weak, damage_back, damage_landed;
    float heal_t, weaken_extent;
} Bs02Data;

typedef struct {
    int brandish;
    Bs06Data d6;
    Bs02Data d2;
    int state, facing, action, set, gun_done, shots, absorb_level, hit_fx;
    int hold;              /* set by the caller: the start scene (MS0008..MS0010) still plays, the intro waits */
    int walk_in;           /* the start scene walks Beck in: the arena's left wall waits for the boss's update */
    float y, z, vy, vz, t, state_t, fight_t, weaken, weak_t, invincible, target_y, flash, intro_t;
    float card_t;          /* intro_t of the card camera's MN9SeqActCamInterpToCamActor (the card follows its Matinee) */
    int card_frame;        /* last BossEncounter frame whose events played; -1 before the card, -2 zooming, -3 done */
    float jump_start[2], jump_height, jump_t;
    float attack_direction[2];
    int jump_near, swoop_check;
    int sword_health, sword_broken;
    float sword_invincible, sword_repair_t;
    int brandish_weak;
    float brandish_heal_t;
    int brandish_damage_back;
    int brandish_recover_state;
    float brandish_return_t, brandish_recover_t;
    Bs07Data d7;
    int runaway, ex_mode;
    float runaway_start_z;
    float arena[4];        /* y0, floor z, y1, ceiling z */
    float absorb_pos[3];
    float plane_x;
    int weak_fx, xel_fx, charge_fx, effects_state;
    float slow_delay, slow_t, xel_life, xel_speed, xel_pos[3];
    float slow_speed;      /* game speed while slow_t runs, 0: StartResorptionSlow's .1 */
    unsigned rng;
    uint64_t shot_hits;    /* powered shots that already went through it */
    int music;             /* the 'boss' music track or -1 */
    Bs03Data d3;
    int battalion;         /* bs05_init_stage: Battalion's own state machine below runs */
    BatData bat;
    Crates *crates;        /* bs05_start's: Cryosphere builds ice-block crates */
    CollisionGrid *grid;
    const Level *level;    /* set by the stage's init (Cryosphere: floors on its ice blocks) */
    int ice[6];            /* Cryosphere's CreatedIceBlocks (crate indices, -1 none) */
    int countershade;
    Bs08Data d8;            /* Countershade */
    int pyro;               /* Pyrogen: weakened while it keeps fighting (d1.weak) */
    Bs01Data d1;
    int ray;                /* Ray (Bs20): src/boss_bs20.h */
    int ray_player;         /* Ray is playing (SeqCond_PlayerType Ray): no card, BGM_RAY_BOSS, Ray's defeat flow */
    Bs20Data d20;
    int seismic;            /* Seismic (Bs04): src/boss_bs04.h */
    Bs04Data d4;
    int k9;                 /* K9 (Bs11): src/boss_bs11.h */
    Bs11Data d11;
    int trinity;            /* Trinity (Bs13): src/boss_bs13.h */
    Bs13Data d13;
} BossBs05;

static inline void bs05_init(BossBs05 *b, float plane_x, const float arena[4], float spawn_y, const AudioBank *bank) {
    memset(b, 0, sizeof(*b));
    b->plane_x = plane_x;
    memcpy(b->arena, arena, sizeof(b->arena));
    b->y = spawn_y;
    b->z = arena[1];
    b->facing = -1;
    b->rng = 0x5u;
    b->absorb_level = -1;
    b->intro_t = -1;
    b->card_t = .9f - BOSS_CARD_ZOOM;
    b->card_frame = -1;
    b->weak_fx = b->xel_fx = b->charge_fx = -1;
    b->music = bank ? audio_find_music(bank, "boss") : -1;
    BatData *d = &b->bat;
    d->set = -1;
    d->prev_state = -1;
    d->anim = "BS05_Stay";
    d->anim_loop = 1;
    for (int i = 0; i < BAT_MISSILES; i++) d->missiles[i].bullet = -1;

    d->omen_fx = d->shell_fx = d->shell_glow_fx = d->shell_hit_fx = d->shell_ice_fx = d->ice_fx = d->blast_omen_fx = -1;
    d->charge_cue = d->voice_cue = -1;
}

/* Map04_MiB15's camera zone, the closed Gm38 door's interior face, and Note_6's spawn. */
#define BS05_ARENA_Y0 95664.0f
#define BS05_ARENA_Y1 97408.0f
#define BS05_DOOR_INNER_Y 95722.75f
#define BS05_SPAWN_Y 97000.0f
#define BS05_SPAWN_Z 79.0f
static inline int bs05_can_enter(const Player *p) {
    return p->y >= BS05_ARENA_Y0 + 34.0f && p->y <= BS05_ARENA_Y1 - 34.0f;
}

/* Every stage's SubSeq_BossBattleStartScene: the card camera's Matinee, then ShowBossBackground with the
   BossEncounter movie for Delay 5, a white NotifyStartFade out, the camera back and the fade in again. */
static inline float bs05_card_start(const BossBs05 *boss) { return boss->card_t + BOSS_CARD_ZOOM; }
/* These white NotifyStartFades keep the class default FadeTime 1. */
static inline float bs05_card_fade(const BossBs05 *boss) {
    return boss->k9 || boss->ray || boss->trinity || boss->countershade ? 1.0f : BOSS_CARD_FADE;
}
static inline float bs05_card_white(const BossBs05 *boss) { return bs05_card_start(boss) + BOSS_CARD_HOLD + bs05_card_fade(boss); }
static inline float bs05_card_end(const BossBs05 *boss) {
    return bs05_card_white(boss) + bs05_card_fade(boss) + (boss->trinity ? .5f : 0);
}

static inline int bs05_showing_encounter(const BossBs05 *boss) {
    return boss->state == BS05_INTRO && !boss->d7.card_skipped && boss->intro_t >= bs05_card_start(boss) &&
           boss->intro_t < bs05_card_white(boss);
}

static inline void bs05_init_stage(BossBs05 *b, const CollisionGrid *grid, const Level *lv, const AudioBank *bank) {
    float floor = collide_down(grid, lv, BS05_SPAWN_Y, BS05_SPAWN_Z + 200.0f, BS05_SPAWN_Z - 400.0f);
    if (floor <= COLLIDE_NO_GROUND * 0.5f) floor = BS05_SPAWN_Z;
    float ceiling = collide_up(grid, lv, BS05_SPAWN_Y, floor + BS05_HEIGHT + 100.0f, floor + 3000.0f);
    if (ceiling >= COLLIDE_NO_CEILING * 0.5f) ceiling = floor + 900.0f;
    const float left = collide_side(grid, lv, floor + 128.0f, BS05_SPAWN_Y, BS05_ARENA_Y0);
    const float right = collide_side(grid, lv, floor + 128.0f, BS05_SPAWN_Y, BS05_ARENA_Y1);
    const float arena[4] = {fmaxf(left, BS05_DOOR_INNER_Y), floor, right, ceiling};
    bs05_init(b, lv->plane_x, arena, BS05_SPAWN_Y, bank);
    b->battalion = 1;
    b->card_t = .9375f;  /* Appearance1 (.9) sets EndBattlePose; Kismet polls it every .0625 s */
}

static inline unsigned bs05_rand(BossBs05 *b) {
    b->rng = b->rng * 1103515245u + 12345u;
    return (b->rng >> 16) & 0x7fffu;
}

static inline void bs05_state(BossBs05 *b, int state) {
    b->state = state;
    b->state_t = 0.0f;
    b->shots = 0;
}

static inline int bs05_active(const BossBs05 *b) { return b->state != BS05_IDLE && b->state != BS05_DEAD; }
static inline int bs05_defeated(const BossBs05 *b) { return b->state == BS05_DEAD; }
static inline int bs05_weak(const BossBs05 *b) {
    if (b->trinity) return b->d13.weak;
    return b->state == BS05_WEAK || (b->brandish && b->brandish_weak) ||
           (b->battalion && b->bat.weakened) || b->d3.weak || (b->pyro && b->d1.weak) || (b->d6.active && b->d6.weak) ||
           (b->ray && b->d20.weak) || b->d2.weak;
}

/* Resorption slow; BossBeforeDying runs at .1 too (K9 and Trinity play their own end scenes instead). */
static inline float bs05_game_speed(const BossBs05 *boss) {
    if (boss->slow_t > 0 && boss->slow_speed > 0) return boss->slow_speed;
    return boss->slow_t > 0 || (boss->state == BS05_DYING && !boss->k9 && !boss->trinity) ? 0.1f : 1.0f;
}

static inline void bat_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer);

static inline void bs05_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer) {
    const float center[3] = {boss->plane_x + (boss->d6.active ? boss->d6.x : 0), boss->y,
                             boss->z + (boss->d6.active ? 78 : boss->brandish ? 75 : 120)};
    if (boss->battalion) bat_effects(boss, world, mixer);
    if (!boss->trinity && bs05_weak(boss) && boss->state != BS05_DYING && boss->state != BS05_DEAD) {
        if (!fx_alive(world, boss->weak_fx)) {
            /* PickupXel_Boss WeakenEffectColor (sRGB-encoded); EffectScale: MN9Bs07Pawn 1.25, the others 1 */
            boss->weak_fx = fx_spawn(world, effects_find(world->lib, "weak"), center);
            fx_set_tint(world, boss->weak_fx, 0.973f, 0, 1);
            fx_set_scale(world, boss->weak_fx, boss->brandish ? 1.25f : 1.0f);
        }
        fx_move(world, boss->weak_fx, center);
    } else {
        fx_kill(world, boss->weak_fx);
        boss->weak_fx = -1;
    }
    if (boss->absorb_level >= 0) {
        if (mixer && enemy_resorption_grade(boss->absorb_level) < 2)
            audio_play(mixer, audio_find_cue(mixer->bank,
                       enemy_resorption_grade(boss->absorb_level) ? "absorb_good" : "absorb_great"), 1.0f);
        const int impact = fx_spawn(world, effects_find(world->lib, "boss_absorb"), boss->absorb_pos);
        fx_set_tint(world, impact, 0.973f, 0, 1);
        fx_kill(world, boss->xel_fx);
        boss->xel_fx = -1;
    }
    if (boss->xel_life > 0 && boss->state != BS05_IDLE) {
        if (!fx_alive(world, boss->xel_fx))
            boss->xel_fx = fx_spawn_projectile(world, effects_find(world->lib, "xel_boss"), boss->xel_pos);
        fx_move(world, boss->xel_fx, boss->xel_pos);
    } else {
        fx_kill(world, boss->xel_fx);
        boss->xel_fx = -1;
    }
}

static inline void bs05_arena_walls(BossBs05 *b) {
    if (b->crates) {
        if (b->ray && b->d20.encounter == 2 && b->state == BS05_INTRO && b->d20.scene) return;
        const float left = b->brandish ? b->d7.wall_y[0] : b->arena[0];
        const float right = b->brandish ? b->d7.wall_y[1] : b->arena[2];
        const float walls[2][4] = {{left - 64.0f, b->arena[1] - 400.0f, left, b->arena[3] + 800.0f},
                                   {right, b->arena[1] - 400.0f, right + 64.0f, b->arena[3] + 800.0f}};
        crates_set_walls(b->crates, b->grid, walls + b->walk_in, 2 - b->walk_in);
    }
}

/* MN9HostPlayerTrigger_1: the battle (and its music) starts; the arena closes behind Beck. */
static inline void bs05_start(BossBs05 *b, AudioMixer *mixer, Crates *crates, CollisionGrid *grid) {
    if (b->state != BS05_IDLE) return;
    bs05_state(b, BS05_INTRO);
    if (mixer) {  /* BGM_INTRO for the start scene (Ray's music follows its scenes) */
        int music = b->ray ? b->music : audio_find_music(mixer->bank, b->ray_player ? "ray_boss" : "intro");
        if (music < 0) music = b->music;
        if (music >= 0) audio_play_music(mixer, music);
    }
    b->crates = crates;
    b->grid = grid;
    bs05_arena_walls(b);
}

static inline void bs05_face(BossBs05 *b, const Player *p) { b->facing = p->y >= b->y ? 1 : -1; }

/* Moves with gravity inside the arena; returns 1 on landing. */
static inline int bs05_fall(BossBs05 *b, float dt) {
    b->vz -= BS05_GRAVITY * dt;
    b->y += b->vy * dt;
    b->z += b->vz * dt;
    if (b->y < b->arena[0] + BS05_HALF_WIDTH) b->y = b->arena[0] + BS05_HALF_WIDTH, b->vy = 0.0f;
    if (b->y > b->arena[2] - BS05_HALF_WIDTH) b->y = b->arena[2] - BS05_HALF_WIDTH, b->vy = 0.0f;
    if (b->z + BS05_HEIGHT > b->arena[3]) b->z = b->arena[3] - BS05_HEIGHT, b->vz = fminf(b->vz, 0.0f);
    if (b->z <= b->arena[1] && b->vz <= 0.0f) {
        b->z = b->arena[1];
        b->vz = b->vy = 0.0f;
        return 1;
    }
    return 0;
}

static inline void bs05_box(const BossBs05 *b, float out[4]) {
    out[0] = b->y - BS05_HALF_WIDTH;
    out[1] = b->z;
    out[2] = b->y + BS05_HALF_WIDTH;
    out[3] = b->z + BS05_HEIGHT;
}

/* ---- Battalion ---- */

static inline void bat_se(BossBs05 *b, int se) {
    BatData *d = &b->bat;
    if (d->se_count < BAT_EVENTS) d->se[d->se_count++] = se;
}

/* PlayVoice: a random entry of the number's playlist (BS05_VoiceTbl[n] = MN9_ACV_bat_<n + 1>); quiet while a
   message window shows (IsDispUIMessage). */
static inline void bat_voice(BossBs05 *b, int play_no) {
    static const signed char lists[12][2] = {{1, -1}, {2, 3}, {4, 5}, {6, 7}, {8, -1}, {9, -1}, {10, -1}, {11, -1},
                                             {12, -1}, {13, 14}, {15, 16}, {17, 18}};
    BatData *d = &b->bat;
    if (d->msg_open || play_no < 0 || play_no >= 12 || d->voice_count >= BAT_EVENTS) return;
    const int pick = lists[play_no][1] >= 0 ? (int)(bs05_rand(b) & 1u) : 0;
    d->voice[d->voice_count++] = lists[play_no][pick] + 1;
}

static inline void bat_fx(BossBs05 *b, int kind, const float pos[3]) {
    BatData *d = &b->bat;
    if (d->fx_count >= BAT_EVENTS) return;
    d->fx[d->fx_count] = kind;
    memcpy(d->fx_pos[d->fx_count++], pos, sizeof(float) * 3);
}

static inline void bat_socket(const BossBs05 *b, const float rel[3], float out[3]) {
    out[0] = b->plane_x + rel[0];
    out[1] = b->y + rel[1];
    out[2] = b->z + rel[2];
}

/* Socket estimates until the posed model reports them (tests, a missing model). */
static inline void bat_default_sockets(BossBs05 *b) {
    BatData *d = &b->bat;
    const float f = (float)b->facing;
    const float fire[3] = {0, f * 130.0f, 150.0f}, dir[3] = {0, f, 0}, foot[3] = {0, 0, 0};
    memcpy(d->fire, fire, sizeof(fire));
    memcpy(d->fire_dir, dir, sizeof(dir));
    memcpy(d->gat_dir, dir, sizeof(dir));
    memcpy(d->foot, foot, sizeof(foot));
    for (int i = 0; i < 6; i++) {
        const float at[3] = {0, f * 120.0f, 110.0f};
        memcpy(d->gat_fire[i], at, sizeof(at));
    }
    for (int i = 0; i < 4; i++) {
        const float at[3] = {0, f * (40.0f + 8.0f * (float)i), 20.0f};
        memcpy(d->lfoot[i], at, sizeof(at));
        memcpy(d->rfoot[i], at, sizeof(at));
    }
}

static inline void bat_anim(BatData *d, const char *clip, int loop) {
    d->anim = clip;
    d->anim_t = 0.0f;
    d->anim_loop = loop;
}

static inline void bat_next(BatData *d) {
    d->seq++;
    d->seq_t = 0.0f;
}

/* SetArmPlayAnim: a NULL clip leaves that mesh's current playback untouched. */
static inline void bat_arm_anim(BatData *d, const char *gatling, const char *pile, int loop) {
    if (gatling) d->gatling_anim = (BatArmAnim){gatling, 0, loop};
    if (pile) d->pile_anim = (BatArmAnim){pile, 0, loop};
}


/* SetActionPatternTbl (difficulty 0): A, B (B_Ex), C, D (D_Ex), and E once AddPatternE_Timer ran. */
static inline void bat_fill_bag(BatData *d) {
    d->bag_count = 0;
    d->bag[d->bag_count++] = BAT_SET_A;
    d->bag[d->bag_count++] = d->ex_mode ? BAT_SET_B_EX : BAT_SET_B;
    d->bag[d->bag_count++] = BAT_SET_C;
    d->bag[d->bag_count++] = d->ex_mode ? BAT_SET_D_EX : BAT_SET_D;
    if (d->pattern_e) d->bag[d->bag_count++] = BAT_SET_E;
}

/* GetPatternStateNo: the playing set's next entry; a spent set draws a new one (LotteryActionPattern, without
   replacement), or ActionSetGun once at half Health before ExMode. */
static inline int bat_pattern(BossBs05 *b, int health) {
    BatData *d = &b->bat;
    if (d->set < 0 || bat_sets[d->set][d->pos] < 0) {
        if (!d->ex_mode && health <= BS05_HEALTH / 2) {
            d->set = BAT_SET_GUN;
            d->bag_count = 0;
        } else {
            if (d->bag_count <= 0) bat_fill_bag(d);
            const int pick = (int)(bs05_rand(b) % (unsigned)d->bag_count);
            d->set = d->bag[pick];
            for (int i = pick; i + 1 < d->bag_count; i++) d->bag[i] = d->bag[i + 1];
            d->bag_count--;
        }
        d->pos = 0;
    }
    return bat_sets[d->set][d->pos++];
}

/* GetActionEndStateNo: TurnLanded during the main gun or when Beck is behind, else StateWait. */
static inline int bat_end_state(const BossBs05 *b, const Player *p) {
    if (b->bat.main_gun) return BAT_TURN;
    return (b->facing < 0) == (p->y >= b->y) ? BAT_TURN : BAT_WAIT;
}

/* CompareNearestWall: traces 1000 either way; -1 the left wall is nearer, 1 the right one. */
static inline int bat_nearest_wall(const BossBs05 *b, const Player *p) {
    const float lo = fmaxf(b->arena[0], b->y - 1000), hi = fminf(b->arena[2], b->y + 1000);
    const float z = b->z + 100.0f;
    const float left = b->y - (p->level ? collide_side(&p->grid, p->level, z, b->y, lo) : lo);
    const float right = (p->level ? collide_side(&p->grid, p->level, z, b->y, hi) : hi) - b->y;
    const int lhit = b->arena[0] >= lo || left < 1000.0f, rhit = b->arena[2] <= hi || right < 1000.0f;
    if (lhit && rhit) return left < right ? -1 : 1;
    return !lhit ? 1 : -1;
}


static inline void bat_enter(BossBs05 *b, const Player *p, int state) {
    BatData *d = &b->bat;
    const int prev = b->state;
    /* EndState */
    if (prev == BAT_GATLING) {
        d->on_floor = 0;
        d->flat_complete = 0;
        d->avoid_done = 1;
        d->flat_count = 0;
    } else if (prev == BAT_MAIN_GUN) {
        d->main_gun = 0;
        d->pattern_e_t = BAT_PATTERN_E_TIME;
        d->ex_flag = 1;
        d->camera_event = 0;
        d->gun_omen = 0;
        d->on_floor = 0;
        d->avoid_done = 1;
    } else if (prev == BAT_RESORPTION || prev == BAT_FREEZE) {
        d->set = -1;
        if (prev == BAT_FREEZE && state != BAT_RESORPTION) bat_voice(b, 8);
    }
    d->prev_state = prev;
    bs05_state(b, state);
    d->seq = 0;
    d->seq_t = 0.0f;
    d->shots = 0;
    const float f = (float)b->facing;
    float foot[3];
    bat_socket(b, d->foot, foot);
    switch (state) {
    case BAT_WAIT:  /* SetStayAnim, then WaitTime (WaitTimeTbl 0, weakened .5) */
        bat_arm_anim(d, "Stay", "Basic", 1);
        if (prev == BAT_JUMP_LANDED) {
            bat_anim(d, "Bs05_JumpReturn", 0);
            d->wait_time = 0.233f;
        } else if (prev == BAT_RESORPTION) {
            bat_anim(d, d->damage_back ? "Bs05_DamageBackReturn" : "Bs05_DamageFrontReturn", 0);
            d->wait_time = 0.15f;
        } else {
            bat_anim(d, "BS05_Stay", 1);
            d->wait_time = 0.0f;
        }
        d->hover_z = d->wait_time;  /* the return animation's end */
        d->wait_time += d->weakened ? BAT_WEAKEN_WAIT : 0.0f;
        break;
    case BAT_JUMP: bat_anim(d, "Bs05_JumpHerald", 0); break;
    case BAT_JUMP_LANDED:
    case BAT_FREEZE_LANDED:
        bat_fx(b, BAT_FX_LAND, foot);
        if (state == BAT_JUMP_LANDED) bat_se(b, BAT_SE_LAND);
        bat_anim(d, "Bs05_JumpLanding", 0);
        bat_arm_anim(d, "JumpLanding", "Basic", 0);
        d->wait_time = BAT_LAND_WAIT;
        break;
    case BAT_TURN: bat_anim(d, "Bs05_ReversionFirst", 0); break;
    case BAT_MISSILE:
        bat_anim(d, "BS05_FootMissileHerald", 0);
        bat_arm_anim(d, "FootMissileHerald", "Basic", 0);
        break;
    case BAT_GATLING:
        d->on_floor = 1;
        d->flat_complete = 0;
        d->avoid_done = 1;
        d->flat_count = d->flat_volley = 0;
        bat_anim(d, "Bs05_GatlingNormalSetup", 0);
        bat_arm_anim(d, "GatlingNormalSetup", "Basic", 0);
        break;
    case BAT_CEIL_JUMP:
        d->jump_start_z = b->z;
        bat_anim(d, "Bs05_GatlingCeilingJumpHerald", 0);
        bat_arm_anim(d, "GatlingCeilingJumpHerald", "Basic", 0);
        break;
    case BAT_CEIL_ATK:
        b->vy = b->vz = 0.0f;
        d->airborne = 0;
        bat_anim(d, "Bs05_GatlingCeilingHerald", 0);
        bat_arm_anim(d, "GatlingCeilingHerald", "GatlingCeilingHerald", 0);
        break;
    case BAT_CEIL_FALL: {  /* SetDirectionPlayer; Speed |dy| + 100 (none within 10) */
        bs05_face(b, p);
        const float dy = fabsf(p->y - b->y);
        d->jump_speed = dy < 10.0f ? 0.0f : dy + 100.0f;
        d->jump_accel = dy < 10.0f ? 0.0f : 2000.0f;
        d->move_dir = b->facing;
        d->airborne = 1;
        bat_anim(d, "Bs05_GatlingCeilingReturn", 0);
        bat_arm_anim(d, "GatlingCeilingReturn", "GatlingCeilingReturn", 0);
        break;
    }
    case BAT_FREEZE_FALL:
        d->jump_speed = 0.0f;
        d->airborne = 1;
        bat_anim(d, "Bs05_GatlingCeilingReturn", 0);
        bat_arm_anim(d, "GatlingCeilingReturn", "GatlingCeilingReturn", 0);
        break;
    case BAT_READY_GUN:  /* HitShield, bMainGun, bExMode */
        d->main_gun = 1;
        d->ex_mode = 1;
        break;
    case BAT_MAIN_GUN:
        d->camera_event = 1;
        d->camera_right = b->facing <= 0;
        d->on_floor = 1;
        d->avoid_done = 0;
        bat_anim(d, "Bs05_MainGunHeraldFirst", 0);
        bat_arm_anim(d, NULL, "MainGunHeraldFirst", 0);
        bat_se(b, BAT_SE_TRANSFORM);
        break;
    case BAT_IGNITION: bat_anim(d, "BS05_Explode", 0); break;
    case BAT_RESORPTION: {  /* StartHitBack: hop HitBackHopSpeed, pushed back HitBackSpeed */
        bat_voice(b, 9);
        const int direction = -b->facing;
        d->damage_back = !((float)direction * f > 0.0f);
        b->vz = 500.0f;
        b->vy = 500.0f * direction;
        d->jump_speed = 500.0f;
        d->jump_accel = 0.0f;
        d->move_dir = direction;
        d->airborne = 1;
        bat_anim(d, d->damage_back ? "Bs05_DamageBack" : "Bs05_DamageFront", 0);
        break;
    }
    case BAT_FREEZE:
        d->freeze_grade_t = BAT_FREEZE_GRADE_GRACE;
        d->damage_back = 1;
        bat_anim(d, "Bs05_DamageBack", 0);
        bat_voice(b, 7);
        break;
    default: break;
    }
}

/* StateWait over: the next entry (BS05_SN_*). */
static inline void bat_begin_action(BossBs05 *b, const Player *p, int health) {
    BatData *d = &b->bat;
    switch (bat_pattern(b, health)) {
    case BAT_ACT_JUMP_S: d->jump_kind = BAT_JUMP_S; bat_enter(b, p, BAT_JUMP); break;
    case BAT_ACT_JUMP_L: d->jump_kind = BAT_JUMP_L; bat_enter(b, p, BAT_JUMP); break;
    case BAT_ACT_MISSILE: bat_enter(b, p, BAT_MISSILE); break;
    case BAT_ACT_GATLING: bat_enter(b, p, BAT_GATLING); break;
    case BAT_ACT_CEILING: bat_enter(b, p, BAT_CEIL_JUMP); break;
    case BAT_ACT_READY_GUN: bat_enter(b, p, BAT_READY_GUN); break;
    case BAT_ACT_MAIN_GUN: bat_enter(b, p, BAT_MAIN_GUN); break;
    case BAT_ACT_IGNITION: bat_enter(b, p, BAT_IGNITION); break;
    case BAT_ACT_WAIT:
        /* The terminal StateWait adds a wait without re-running BeginState or the return clip. */
        d->seq_t = 0;
        d->wait_time = d->weakened ? BAT_WEAKEN_WAIT : 0;
        break;
    default: bat_enter(b, p, BAT_WAIT); break;
    }
}

/* SetStateJumpInit + StartJump: JumpHeightTbl as the take-off speed, JumpSpeedTbl along its facing; frozen, the
   short jump runs at .2 and the others rise .2 (not the main gun's). */
static inline void bat_start_jump(BossBs05 *b, int kind) {
    BatData *d = &b->bat;
    float height = bat_jump_height[kind], speed = bat_jump_speed[kind];
    if (kind != BAT_JUMP_GUN && d->freeze_t > 0.0f) {
        if (kind == BAT_JUMP_S) speed *= 0.2f;
        else height *= 0.2f;
    }
    b->vy = 0.0f;
    b->vz = height;
    d->jump_speed = speed;
    d->jump_accel = bat_jump_speed[kind] * 100.0f;
    d->move_dir = b->facing;
    d->airborne = 1;
    bat_se(b, BAT_SE_JUMP);
    float foot[3];
    bat_socket(b, d->foot, foot);
    bat_fx(b, BAT_FX_JUMP, foot);
}

/* Falling with SetDoWalk's run (HitWall stops it); returns 1 on landing. */
static inline int bat_move_air(BossBs05 *b, float dt) {
    BatData *d = &b->bat;
    const float target = d->move_dir * d->jump_speed * (d->freeze_t > 0.0f ? 0.5f : 1.0f);
    const float delta = target - b->vy;
    const float ramp = target != 0.0f && d->jump_accel > 0.0f ? fminf(dt, fabsf(delta) / d->jump_accel) : 0.0f;
    const float end = ramp < dt || target == 0 || d->jump_accel <= 0 ? target : b->vy + copysignf(d->jump_accel * ramp, delta);
    b->y += (b->vy + end) * 0.5f * ramp + target * (dt - ramp);
    b->vy = end;
    /* Keep the established arena clearance for the animated arms; a wall stops acceleration for this jump. */
    const float lo = b->arena[0] + BAT_WALL_MARGIN, hi = b->arena[2] - BAT_WALL_MARGIN;
    if (b->y < lo || b->y > hi) {
        b->y = fmaxf(lo, fminf(hi, b->y));
        b->vy = d->jump_speed = 0.0f;
    }
    b->vz -= BS05_GRAVITY * dt;
    b->z += b->vz * dt;
    if (b->z + BS05_HEIGHT > b->arena[3]) b->z = b->arena[3] - BS05_HEIGHT, b->vz = fminf(b->vz, 0.0f);
    if (b->z <= b->arena[1] && b->vz <= 0.0f) {
        b->z = b->arena[1];
        b->vy = b->vz = 0.0f;
        d->airborne = 0;
        d->jump_speed = 0.0f;
        return 1;
    }
    return 0;
}

/* The jump's body animation by its vertical speed (JumpStart, JumpUp, JumpTop, JumpDown). */
static inline void bat_air_anim(BatData *d, float vz) {
    if (!strcmp(d->anim, "Bs05_JumpStart") && d->anim_t < 0.183f) return;
    const char *want = vz > 300.0f ? "Bs05_JumpUp" : vz < -300.0f ? "Bs05_JumpDown" : "Bs05_JumpTop";
    if (strcmp(d->anim, want)) bat_anim(d, want, strcmp(want, "Bs05_JumpTop") != 0);
}

static inline void bs05_skin_pose(BossBs05 *boss, const Character *character, float (*pose)[12]);

static inline void bat_refresh_sockets(BossBs05 *b) {
    const Character *model = b->bat.model;
    float pose[128][12];
    if (model && model->bone_count && model->bone_count <= sizeof(pose) / sizeof(pose[0]))
        bs05_skin_pose(b, model, pose);
}

/* GatFire / GatlingProjectileFire: from the gatling's Fire1..6 in turn, its pitch, yaw along the facing. Landed and
   weakened it skips every other shot. mode 0 ceiling, 1 ground flat, 2 slant. Returns the shots left. */
static inline int bat_gat_fire(BossBs05 *b, Enemies *enemies, int mode) {
    BatData *d = &b->bat;
    if (mode == 0 || !(d->weakened && d->shots % 2 == 0)) {
        bat_refresh_sockets(b);
        float at[3];
        bat_socket(b, d->gat_fire[d->gat_socket], at);
        float pitch = mode == 0 ? -1.05f : mode == 2 ? -0.35f : 0.0f;
        if (d->sockets_valid) {
            const float h = sqrtf(d->gat_dir[0] * d->gat_dir[0] + d->gat_dir[1] * d->gat_dir[1]);
            pitch = atan2f(d->gat_dir[2], h);
        }
        const float f = (float)b->facing;
        const int bullet = enemies ? enemies_fire(enemies, at[1], at[2], f * cosf(pitch) * BAT_GATLING_SPEED,
                                                  sinf(pitch) * BAT_GATLING_SPEED, BAT_GATLING_LIFE, 0, 0,
                                                  BAT_GATLING_DAMAGE) : -1;
        if (bullet >= 0) {
            enemies->bullets[bullet].fx_kind = BULLET_FX_BS05_GATLING;
            enemies->bullets[bullet].radius = BAT_SHOT_RADIUS;
            if (mode == 1 && d->flat_count < 4) {
                if (d->flat_count == 0) {
                    if (++enemies->bat_volley == 0) ++enemies->bat_volley;
                    d->flat_volley = enemies->bat_volley;
                    enemies->bat_passed = enemies->bat_touched = 0;
                }
                enemies->bullets[bullet].bat_volley = d->flat_volley;
                enemies->bullets[bullet].bat_shot_bit = 1u << d->flat_count++;
            }
        }
    }
    d->shots--;
    if (++d->gat_socket >= 6) d->gat_socket = 0;
    return d->shots;
}

/* MissileFire: LFoot_FireN facing left, RFoot_FireN facing right: the front foot (the port mirrors the model, so
   pick whichever set is in front). */
static inline void bat_fire_missile(BossBs05 *b, Enemies *enemies, int index) {
    BatData *d = &b->bat;
    float at[3];
    const float f = (float)b->facing;
    bat_refresh_sockets(b);
    bat_socket(b, d->lfoot[index][1] * f >= d->rfoot[index][1] * f ? d->lfoot[index] : d->rfoot[index], at);
    bat_se(b, BAT_SE_MISSILE);
    bat_fx(b, BAT_FX_MISSILE_SMOKE, at);
    if (!enemies) return;
    const int bullet = enemies_fire(enemies, at[1], at[2], (float)b->facing * BAT_MISSILE_SPEED, 0.0f,
                                    BAT_MISSILE_LIFE, 0, 0, BAT_MISSILE_DAMAGE);
    if (bullet < 0) return;
    enemies->bullets[bullet].fx_kind = BULLET_FX_BS05_MISSILE;
    enemies->bullets[bullet].radius = BAT_SHOT_RADIUS;
    for (int i = 0; i < BAT_MISSILES; i++)
        if (d->missiles[i].bullet < 0) {
            d->missiles[i] = (BatMissile){bullet, 0, b->facing};
            break;
        }
}

/* MainBulletFire: the shell from 'Fire' along the socket's direction. */
static inline void bat_fire_shell(BossBs05 *b) {
    BatData *d = &b->bat;
    float at[3];
    bat_refresh_sockets(b);
    bat_socket(b, d->fire, at);
    float dy = (float)b->facing, dz = 0.0f;
    if (d->sockets_valid) {
        const float len = sqrtf(d->fire_dir[1] * d->fire_dir[1] + d->fire_dir[2] * d->fire_dir[2]);
        if (len > 0.1f && d->fire_dir[1] * (float)b->facing > 0.0f) dy = d->fire_dir[1] / len, dz = d->fire_dir[2] / len;
    }
    d->shell = 1;
    d->shell_stuck = d->shell_avoided = d->shell_touched = d->blasts = d->explosion_flag = 0;
    d->shell_y = at[1];
    d->shell_z = at[2];
    d->shell_vy = dy * BAT_SHELL_SPEED;
    d->shell_vz = dz * BAT_SHELL_SPEED;
    d->shell_freeze = 0.0f;
    bat_fx(b, BAT_FX_FLASH, at);
    bat_se(b, BAT_SE_CANNON);
}

static inline void bat_start_weaken(BossBs05 *b, const Player *p) {
    BatData *d = &b->bat;
    d->weakened = 1;
    d->heal_t = BAT_HEAL_DELAY;
    b->weak_t = 0.0f;
    if (d->freeze_t > 0.0f && b->state != BAT_FREEZE) bat_enter(b, p, BAT_FREEZE);
}

/* MN9BossPawn.TakeDamage: the accumulation, capped at WeakenThreshold and Health, weakens it. */
static inline void bat_add_weaken(BossBs05 *b, const Player *p, float amount, int health) {
    BatData *d = &b->bat;
    if (d->weakened || d->extent_t > 0.0f || b->state == BS05_INTRO || b->state == BS05_DYING ||
        b->state == BS05_DEAD)
        return;
    b->weaken += amount;
    const float limit = fminf((float)BS05_WEAKEN, (float)health);
    if (b->weaken >= limit) {
        b->weaken = limit;
        bat_start_weaken(b, p);
    }
}

/* MN9BadStatusFreeze (Cryosphere's HE_Ice): FreezeTime; weakened it stands frozen (StateFreeze). */
static inline void bat_freeze(BossBs05 *b, const Player *p) {
    BatData *d = &b->bat;
    if (d->freeze_t <= 0.0f) {
        d->freeze_dot_t = 1.0f;
        if (d->weakened) bat_se(b, BAT_SE_FREEZE);
    }
    d->freeze_t = BAT_FREEZE_TIME;
    if (d->weakened && b->state != BAT_FREEZE && b->state != BAT_RESORPTION)
        bat_enter(b, p, BAT_FREEZE);
}

static inline void bat_hit(BossBs05 *b, const Player *p, float amount, int freeze, int combo, int health) {
    BatData *d = &b->bat;
    if (d->main_gun || b->state == BS05_INTRO || b->state == BS05_DYING || b->state == BS05_DEAD ||
        (combo != 255 && b->invincible > 0 && d->hit_combo >= combo)) return;
    if (combo != 255) d->hit_combo = combo;
    b->flash = 0.08f;
    if (freeze) bat_freeze(b, p);
    if (d->weakened || d->extent_t > 0 || amount <= 0) return;
    bat_add_weaken(b, p, amount, health);
    if (!d->weakened) b->invincible = BAT_HIT_COOLDOWN;
}

/* Beck's hits on the body (HitShield during the main gun blocks them); powered buster shots pierce once.
   Returns the number of hits. */
static inline int bs05_shots(BossBs05 *b, Player *p, int health) {
    float box[4];
    bs05_box(b, box);
    const int exposed = !b->bat.main_gun && b->state != BS05_INTRO && b->state != BS05_DYING && b->state != BS05_DEAD;
    if (exposed) player_add_ray_boss_target(p, PLAYER_TARGET_BOSS, box);
    int hits = 0;
    for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
        Shot *s = &p->shots[k];
        if (!player_shot_can_contact(s) || s->refracted) {
            b->shot_hits &= ~(UINT64_C(1) << k);
            continue;
        }
        if (s->kind != SHOT_BUSTER) {
            const int kind = s->kind, damage = player_shot_boss_part(p, k, box, 20.0f, PLAYER_TARGET_BOSS, !b->bat.main_gun);
            if (!damage) continue;
            hits++;
            const int combo = kind == SHOT_BLAST && !s->ray ? 4 : 0;
            bat_hit(b, p, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS05, p, s)), kind == SHOT_FREEZE,
                    combo, health);
            continue;
        }
        if (!s->swept || (b->shot_hits >> k & 1u) || !player_shot_before_wall(s, box)) continue;
        const float y0 = fminf(s->previous_y, s->pos[1]), y1 = fmaxf(s->previous_y, s->pos[1]);
        if (y1 < box[0] - 20.0f || y0 > box[2] + 20.0f || s->pos[2] < box[1] - 20.0f || s->pos[2] > box[3] + 20.0f)
            continue;
        const float entry = s->dir > 0 ? box[0] : box[2];
        if (b->bat.main_gun) {
            s->pos[1] = entry;
            if (player_shot_shield(p, k, b->y)) bat_fx(b, BAT_FX_REFRACT, s->pos);
            else player_shot_hit(p, k);
            hits++;
            continue;
        }
        if (s->powered) {
            b->shot_hits |= UINT64_C(1) << k;
            player_shot_impact(p, k, entry, s->pos[2]);
        } else {
            s->pos[1] = entry;
            player_shot_hit(p, k);
        }
        hits++;
        bat_hit(b, p, boss_scaled_damage(player_shot_damage(s), boss_shot_rate(&BOSS_RATES_BS05, p, s)), 0, 0, health);
    }
    float attack[4];
    if (!p->attack.boss_hit && player_attack_box(p, attack) && attack[0] <= box[2] && attack[2] >= box[0] &&
        attack[1] <= box[3] && attack[3] >= box[1]) {
        p->attack.boss_hit = 1;
        hits++;
        const float before = b->weaken;
        bat_hit(b, p, boss_scaled_damage(player_attack_damage(p), boss_attack_rate(&BOSS_RATES_BS05, p)), 0, 0, health);
        if (b->bat.main_gun || (b->weaken > before && !b->bat.weakened)) player_ray_tackle_bump(p);
        if (exposed) player_boss_attack_struck(p, PLAYER_TARGET_BOSS, box);
    }
    return hits;
}

/* Beck's shots against a small projectile box (missiles, the shell / bomb): returns the shot kind that hit, -1. */
static inline int bat_shot_box(Player *p, const float box[4]) {
    return player_shot_box(p, box);
}

/* MN9Shell_Bs05FootMissile: StatePlSearch until Beck is within 100 behind it (PlSearchLr), then StartHoming, which
   despite its name only does Init(vect(0,0,1)) and waits: straight up, no steering. Shootable. */
static inline void bat_missiles(BossBs05 *b, Player *p, Enemies *enemies) {
    BatData *d = &b->bat;
    for (int i = 0; i < BAT_MISSILES; i++) {
        BatMissile *m = &d->missiles[i];
        if (m->bullet < 0) continue;
        EnemyBullet *eb = enemies ? &enemies->bullets[m->bullet] : NULL;
        if (!eb || !eb->active || eb->fx_kind != BULLET_FX_BS05_MISSILE) {
            m->bullet = -1;
            continue;
        }
        if (!m->homing) {
            if (fabsf(p->y - eb->pos[1]) <= BAT_MISSILE_TRIGGER && (p->y >= eb->pos[1]) != (m->dir > 0)) {
                m->homing = 1;
                eb->vy = 0.0f;
                eb->vz = BAT_MISSILE_SPEED;
            }
        }
        const float r = BAT_SHOT_RADIUS;
        const float box[4] = {eb->pos[1] - r, eb->pos[2] - r, eb->pos[1] + r, eb->pos[2] + r};
        if (bat_shot_box(p, box) >= 0) {
            eb->active = 0;
            if (enemies->event_count < (int)(sizeof(enemies->events) / sizeof(enemies->events[0])))
                enemies->events[enemies->event_count++] =
                    (EnemyEvent){EEV_BULLET_HIT, -1, m->bullet, {eb->pos[0], eb->pos[1], eb->pos[2]}, 0, eb->fx_kind, {0, 0}};
            m->bullet = -1;
        }
    }
}

/* MN9Shell_Bs05MainGun: the flying shell hurts on contact, then sticks in the wall and waits as a bomb;
   Cryosphere freezes it for 10 s (defusing it); ExplosionFlag: omen 1 s, then three 680 blasts. */
static inline void bat_shell(BossBs05 *b, Player *p, float dt) {
    BatData *d = &b->bat;
    if (!d->shell) return;
    if (d->shell_freeze > 0.0f) d->shell_freeze = fmaxf(0.0f, d->shell_freeze - dt);
    const float box[4] = {d->shell_y - BAT_SHELL_RADIUS, d->shell_z - BAT_SHELL_HEIGHT, d->shell_y + BAT_SHELL_RADIUS,
                          d->shell_z + BAT_SHELL_HEIGHT};
    const int kind = bat_shot_box(p, box);
    if (kind == SHOT_FREEZE) {
        if (d->shell_freeze <= 0.0f) bat_se(b, BAT_SE_FREEZE);
        d->shell_freeze = BAT_SHELL_FREEZE;
        d->blasts = 0;  /* frozen during the omen: back to waiting */
    }
    if (!d->shell_stuck) {
        d->shell_y += d->shell_vy * dt;
        d->shell_z += d->shell_vz * dt;
        if ((d->shell_vy > 0.0f && d->shell_y > p->y) || (d->shell_vy < 0.0f && d->shell_y < p->y))
            d->shell_avoided = 1;
        float pb[4];
        player_box(p, pb);
        if (p->dead_time <= 0.0f && !p->hidden && pb[0] < d->shell_y + BAT_SHELL_RADIUS &&
            pb[2] > d->shell_y - BAT_SHELL_RADIUS && pb[1] < d->shell_z + BAT_SHELL_HEIGHT &&
            pb[3] > d->shell_z - BAT_SHELL_HEIGHT) {
            d->shell_touched = 1;  /* A hit can now be survived, but it is not a Fine Play dodge. */
            player_hurt_combat(p, BAT_SHELL_DAMAGE, d->shell_y);
        }
        int hit = 0;
        if (d->shell_y < b->arena[0] + BAT_SHELL_RADIUS) d->shell_y = b->arena[0] + BAT_SHELL_RADIUS, hit = 1;
        if (d->shell_y > b->arena[2] - BAT_SHELL_RADIUS) d->shell_y = b->arena[2] - BAT_SHELL_RADIUS, hit = 1;
        if (d->shell_z < b->arena[1] + BAT_SHELL_HEIGHT) d->shell_z = b->arena[1] + BAT_SHELL_HEIGHT, hit = 1;
        if (hit) {
            d->shell_stuck = 1;  /* bs05_BulletHit is attached to the stuck shell (bat_effects) */
            bat_se(b, BAT_SE_HIT);
        }
        return;
    }
    if (!d->blasts && d->explosion_flag && d->shell_freeze <= 0.0f) {  /* StateExplosionBsMainGun */
        d->explosion_flag = 0;
        d->blasts = BAT_BLASTS;
        d->blast_t = 0.0f;
        bat_se(b, BAT_SE_EXPLOSION);
    }
    if (d->blasts && (d->blast_t += dt) >= BAT_BLAST_OMEN) {
        d->shell_detonations++;
        const float at[3] = {b->plane_x, d->shell_y, d->shell_z};
        for (; d->blasts > 0; d->blasts--) {
            bat_fx(b, BAT_FX_EXPLOSION, at);
            const float dy = p->y - d->shell_y, dz = p->z + 64.0f - d->shell_z;
            if (p->dead_time <= 0.0f && player_vulnerable(p) && dy * dy + dz * dz < BAT_BLAST_RADIUS * BAT_BLAST_RADIUS)
                player_hurt_combat(p, BAT_BLAST_DAMAGE, d->shell_y);
        }
    }
}

/* CheckAvoidGatCrouchingDash / CheckAvoidMainGunCrouchingDash: SetFinePlayFlag once per fight. */
static inline void bat_fine_play(BossBs05 *b, const Player *p, Enemies *enemies) {
    BatData *d = &b->bat;
    if (b->state == BAT_GATLING && !d->avoid_done) {
        if (!p->grounded) d->on_floor = 0;
        const unsigned shots = (1u << d->flat_count) - 1;
        if (d->flat_complete && d->on_floor && shots && enemies && d->flat_volley == enemies->bat_volley &&
            enemies->bat_passed == shots && !enemies->bat_touched) {
            d->avoid_done = 1;
            if (!d->fine_done[0]) d->fine_done[0] = 1, d->fine_play++;
        }
    } else if (b->state == BAT_MAIN_GUN && !d->avoid_done && d->shell) {
        if (!p->grounded) d->on_floor = 0;
        if (d->shell_avoided && !d->shell_touched && d->on_floor) {
            d->avoid_done = 1;
            if (!d->fine_done[1]) d->fine_done[1] = 1, d->fine_play++;
        }
    }
}

static inline void bat_update_state(BossBs05 *b, Player *p, Enemies *enemies, int health, float dt) {
    BatData *d = &b->bat;
    float foot[3];
    bat_socket(b, d->foot, foot);
    switch (b->state) {
    case BAT_WAIT:
        if (d->seq == 0 && !d->anim_loop && d->seq_t >= d->hover_z) bat_anim(d, "BS05_Stay", 1), d->seq = 1;
        if (d->seq_t >= d->wait_time) bat_begin_action(b, p, health);
        break;
    case BAT_JUMP:  /* Sleep .4, JumpSetting (JumpL: PlayVoice 0), StartJump */
        if (d->seq == 0 && d->seq_t >= 0.4f) {
            bat_next(d);
            if (d->jump_kind == BAT_JUMP_L) bat_voice(b, 0);
            bat_start_jump(b, d->jump_kind);
            bat_anim(d, "Bs05_JumpStart", 0);
        } else if (d->seq == 1) {
            bat_air_anim(d, b->vz);
            if (bat_move_air(b, dt)) bat_enter(b, p, BAT_JUMP_LANDED);
        }
        break;
    case BAT_JUMP_LANDED:
        if (d->seq_t >= 0.383f + d->wait_time) bat_enter(b, p, bat_end_state(b, p));
        break;
    case BAT_TURN:  /* ReversionFirst, SetFaceLR, ReversionSecond */
        if (d->seq == 0 && d->seq_t >= 0.183f) {
            b->facing = -b->facing;
            bat_anim(d, "Bs05_ReversionSecond", 0);
            bat_next(d);
        } else if (d->seq == 1 && d->seq_t >= 0.3f) {
            bat_enter(b, p, BAT_WAIT);
        }
        break;
    case BAT_MISSILE:
        if (d->seq == 0 && d->seq_t >= 0.8f) {
            d->shots = d->weakened ? 2 : 4;
            d->wait_time = d->weakened ? 0.4f : 0.2f;
            bat_voice(b, 3);
            bat_fire_missile(b, enemies, --d->shots);
            bat_anim(d, "BS05_FootMissileShot", 0);
            bat_arm_anim(d, "FootMissileShot", NULL, 0);
            bat_next(d);
        } else if (d->seq == 1 && d->seq_t >= d->wait_time) {
            if (d->shots > 0) {
                bat_fire_missile(b, enemies, --d->shots);
                bat_anim(d, "BS05_FootMissileShot", 0);
                bat_arm_anim(d, "FootMissileShot", NULL, 0);
                d->seq_t = 0.0f;
            } else {
                bat_next(d);
            }
        } else if (d->seq == 2 && d->seq_t >= 0.4f) {
            bat_anim(d, "BS05_FootMissileReturn", 0);
            bat_arm_anim(d, "FootMissileReturn", NULL, 0);
            bat_next(d);
        } else if (d->seq == 3 && d->seq_t >= 0.75f) {
            bat_enter(b, p, bat_end_state(b, p));
        }
        break;
    case BAT_GATLING:
        switch (d->seq) {
        case 0:  /* NormalSetUp */
            if (d->seq_t >= 0.483f) {
                bat_anim(d, "Bs05_GatlingNormalHerald", 1);
                bat_arm_anim(d, "GatlingNormalHerald", NULL, 1);
                bat_next(d);
            }
            break;
        case 1:  /* herald .1, PlayVoice 1, the ground-flat volley */
            if (d->seq_t >= 0.1f) {
                bat_voice(b, 1);
                d->gat_socket = 0;
                d->shots = 8 / 2;  /* MaxGatlingAtkLanded / 2 */
                d->avoid_done = (float)b->facing * (p->y - b->y) < 0.0f;
                bat_gat_fire(b, enemies, 1);
                bat_next(d);
            }
            break;
        case 2:
            if (d->shots > 0) {
                if (d->seq_t >= 0.1f) {
                    bat_anim(d, "Bs05_GatlingNormalShotSide", 0);
                    bat_arm_anim(d, "GatlingNormalShotSide", NULL, 0);
                    bat_gat_fire(b, enemies, 1);
                    d->seq_t = 0.0f;
                }
            } else {
                d->flat_complete = 1;  /* bCompFireGatlingGroundFlat */
                if (d->seq_t >= 0.1f) {
                    d->shots = 8 / 2;
                    bat_anim(d, "Bs05_GatlingNormalShotSlant", 0);
                    bat_next(d);
                }
            }
            break;
        case 3:
            if (d->seq_t >= 0.15f) bat_gat_fire(b, enemies, 2), bat_next(d);
            break;
        case 4:
            if (d->shots > 0) {
                if (d->seq_t >= 0.05f) {
                    bat_arm_anim(d, "GatlingNormalShotSlant", NULL, 0);
                    bat_gat_fire(b, enemies, 2);
                    d->seq_t = 0.0f;
                }
            } else if (d->anim_t >= 0.4f) {
                bat_anim(d, "Bs05_GatlingNormalReturn", 0);
                bat_arm_anim(d, "GatlingNormalReturn", NULL, 0);
                bat_next(d);
            }
            break;
        case 5:
            if (d->seq_t >= 0.233f) {
                if (d->weakened) bat_next(d);
                else bat_enter(b, p, bat_end_state(b, p));
            }
            break;
        default:
            if (d->seq_t >= BAT_WEAKEN_WAIT) bat_enter(b, p, bat_end_state(b, p));
            break;
        }
        break;
    case BAT_CEIL_JUMP:
        if (d->seq == 0) {
            if (d->seq_t >= 0.4f) {
                bat_start_jump(b, BAT_JUMP_CEILING);
                bat_anim(d, "Bs05_GatlingCeilingJumpStart", 0);
                bat_arm_anim(d, "GatlingCeilingJumpStart", "GatlingCeilingJumpStart", 0);
                bat_next(d);
            }
            break;
        }
        if (d->anim_t >= 0.1f && strcmp(d->anim, "Bs05_GatlingCeilingJumpUp")) {
            bat_anim(d, "Bs05_GatlingCeilingJumpUp", 1);
            bat_arm_anim(d, "GatlingCeilingJumpUp", "GatlingCeilingJumpUp", 1);
        }
        if (bat_move_air(b, dt)) {
            bat_enter(b, p, BAT_JUMP_LANDED);
        } else {
            const float hover = d->jump_start_z + 350.0f;
            if (b->vz < 0.0f && b->z <= hover) {
                if (d->freeze_t > 0.0f) {
                    bat_enter(b, p, BAT_FREEZE_FALL);
                } else {
                    b->z = hover;
                    bat_enter(b, p, BAT_CEIL_ATK);
                }
            }
        }
        break;
    case BAT_CEIL_ATK:  /* hovering: herald .4, PlayVoice 2, MaxGatlingAtkCeiling shots every .08, .6 */
        if (d->seq == 0 && d->seq_t >= 0.4f) {
            d->shots = 6;
            bat_anim(d, "Bs05_GatlingCeilingShot", 0);
            bat_arm_anim(d, "GatlingCeilingShot", "GatlingCeilingShot", 0);
            bat_voice(b, 2);
            if (bat_gat_fire(b, enemies, 0) > 0) bat_anim(d, "Bs05_GatlingCeilingShot", 0);
            bat_next(d);
        } else if (d->seq == 1 && d->shots > 0 && d->seq_t >= 0.08f) {
            if (bat_gat_fire(b, enemies, 0) > 0) bat_anim(d, "Bs05_GatlingCeilingShot", 0);
            d->seq_t = 0.0f;
        } else if (d->seq == 1 && d->shots <= 0 && d->seq_t >= 0.6f) {
            bat_enter(b, p, BAT_CEIL_FALL);
        }
        break;
    case BAT_CEIL_FALL:
        if (bat_move_air(b, dt)) bat_enter(b, p, BAT_JUMP_LANDED);
        break;
    case BAT_FREEZE_FALL:
        if (bat_move_air(b, dt)) bat_enter(b, p, BAT_FREEZE_LANDED);
        break;
    case BAT_FREEZE_LANDED:
    case BAT_IGNITION:
        if (b->state == BAT_FREEZE_LANDED && d->seq == 0) {
            if (d->seq_t >= 0.383f) bat_anim(d, "BS05_ExplodeFailed", 0), d->seq = 2, d->seq_t = 0.0f;
            break;
        }
        if (b->state == BAT_IGNITION && d->seq == 0) {  /* Explode: Sleep .9, smoke */
            if (d->seq_t >= 0.9f) bat_fx(b, BAT_FX_LAND, foot), bat_next(d);
            break;
        }
        if (d->seq == 1) {  /* ExplodeMain done: the bomb goes off unless frozen */
            if (d->anim_t >= 0.983f) {
                if (!(d->shell && d->shell_freeze > 0.0f)) {
                    if (d->shell) d->explosion_flag = 1;
                    bat_voice(b, 6);
                    bat_anim(d, "BS05_ExplodeReturn", 0);
                    d->seq = 10;
                    d->seq_t = 0.0f;
                } else {
                    bat_anim(d, "BS05_ExplodeFailed", 0);
                    bat_next(d);
                }
            }
        } else if (d->seq == 2) {  /* ExplodeFailed: smoke at .2, .48, .76 */
            static const float smoke[3] = {0.2f, 0.48f, 0.76f};
            while (d->shots < 3 && d->seq_t >= smoke[d->shots]) bat_fx(b, BAT_FX_LAND, foot), d->shots++;
            if (d->anim_t >= 0.917f) bat_anim(d, "BS05_Stay", 1), bat_next(d);
        } else if (d->seq == 3 && d->seq_t >= 0.1f) {
            bat_anim(d, "BS05_ExplodeReturn", 0);
            bat_next(d);
        } else if ((d->seq == 4 || d->seq == 10) && d->seq_t >= 0.3f) {
            bat_enter(b, p, bat_end_state(b, p));
        }
        break;
    case BAT_READY_GUN:  /* Face the nearer wall before StateSetJumpMainGun. */
        if (d->seq == 0) {
            if (bat_nearest_wall(b, p) * b->facing <= 0) {
                bat_anim(d, "Bs05_ReversionFirst", 0);
                bat_next(d);
            } else {
                d->jump_kind = BAT_JUMP_GUN;
                bat_enter(b, p, BAT_JUMP);
            }
        } else if (d->seq == 1 && d->seq_t >= 0.183f) {
            b->facing = -b->facing;
            bat_anim(d, "Bs05_ReversionSecond", 0);
            bat_next(d);
        } else if (d->seq == 2 && d->seq_t >= 0.3f) {
            d->jump_kind = BAT_JUMP_GUN;
            bat_enter(b, p, BAT_JUMP);
        }
        break;
    case BAT_MAIN_GUN:
        switch (d->seq) {
        case 0:
            if (d->seq_t >= 0.483f) {
                bat_anim(d, "Bs05_MainGunHeraldSecond", 0);
                bat_arm_anim(d, NULL, "MainGunHeraldSecond", 0);
                bat_voice(b, 4);
                bat_next(d);
            }
            break;
        case 1:
            if (!d->shots && d->seq_t >= 0.7f) bat_se(b, BAT_SE_DRIVE_PILE), d->shots = 1;
            if (d->seq_t >= 1.367f) bat_next(d);
            break;
        case 2:
            if (d->seq_t >= 0.3f) {
                bat_anim(d, "Bs05_MainGunHerald", 0);
                bat_arm_anim(d, NULL, "MainGunHerald", 0);
                bat_next(d);
            }
            break;
        case 3:  /* SetCameraMode(0), the omen at 'Fire' */
            if (d->seq_t >= 0.35f) {
                d->camera_event = 0;
                d->gun_omen = 1;
                bat_next(d);
            }
            break;
        case 4:
            if (d->seq_t >= BAT_GUN_OMEN) d->gun_omen = 0, bat_voice(b, 5), bat_next(d);
            break;
        case 5:
            if (d->seq_t >= 0.5f) {
                bat_fire_shell(b);
                bat_anim(d, "Bs05_MainGunShotSide", 0);
                bat_arm_anim(d, NULL, "MainGunShotSide", 0);
                bat_next(d);
            }
            break;
        case 6:
            if (d->seq_t >= 0.717f) {
                bat_anim(d, "Bs05_MainGunReturnFirst", 0);
                bat_arm_anim(d, NULL, "MainGunReturnFirst", 0);
                bat_se(b, BAT_SE_TRANSFORM);
                bat_next(d);
            }
            break;
        case 7:
            if (d->seq_t >= 0.267f) {
                bat_anim(d, "Bs05_MainGunReturnSecond", 0);
                bat_arm_anim(d, "MainGunReturnSecond", "MainGunReturnSecond", 0);
                bat_next(d);
            }
            break;
        default:
            if (d->seq_t >= 0.25f) bat_enter(b, p, bat_end_state(b, p));
            break;
        }
        break;
    case BAT_RESORPTION:  /* Sleep(DamageTime 0): the hop goes on in StateWait */
        bat_enter(b, p, BAT_WAIT);
        break;
    case BAT_FREEZE:
        if (d->freeze_t <= 0.0f) {
            if (d->prev_state == BAT_CEIL_ATK) {
                d->airborne = 1;
                d->jump_speed = 0;
            }
            bat_enter(b, p, BAT_WAIT);
        }
        break;
    default: break;
    }
}

/* Swept resorption cylinder against Battalion's pawn cylinder, not his combat hurtbox. */
static inline int bat_absorb_contact(const BossBs05 *b, const Player *p) {
    const float yz[2] = {p->y, p->z + 64.0f};
    const float start[2] = {p->previous_y, p->previous_z + 64.0f};
    const float center[2] = {b->y, b->z + 100.0f};
    const float extent[2] = {BS05_RESORPTION + BAT_RADIUS, BS05_RESORPTION + 100.0f};
    float first = 0.0f, last = 1.0f;
    for (int axis = 0; axis < 2; axis++) {
        const float from = start[axis] - center[axis], move = yz[axis] - start[axis];
        if (fabsf(move) < 0.001f) {
            if (fabsf(from) > extent[axis]) return 0;
            continue;
        }
        const float a = (-extent[axis] - from) / move, z = (extent[axis] - from) / move;
        first = fmaxf(first, fminf(a, z));
        last = fminf(last, fmaxf(a, z));
        if (first > last) return 0;
    }
    return 1;
}

/* One step. enemies: the bullet pool its shots use. Returns 1 the frame it is absorbed (b->absorb_level set). */
static inline int bs05_update(BossBs05 *b, Player *p, Enemies *enemies, AudioMixer *mixer, int *health, float dt) {
    (void)mixer;
    b->absorb_level = -1;
    b->slow_t = fmaxf(0, b->slow_t - dt);
    if (b->slow_delay > 0 && (b->slow_delay -= dt) <= 0) b->slow_t = 0.01f;
    if (b->xel_life > 0) {
        b->xel_life = fmaxf(0, b->xel_life - dt);
        b->xel_speed += 4000 * dt;
        const float target[3] = {b->plane_x, p->y, p->z + 64};
        float distance = 0;
        for (int axis = 0; axis < 3; axis++) {
            const float delta = target[axis] - b->xel_pos[axis];
            distance += delta * delta;
        }
        distance = sqrtf(distance);
        const float fraction = distance > 0 ? fminf(1, b->xel_speed * dt / distance) : 1;
        for (int axis = 0; axis < 3; axis++) b->xel_pos[axis] += (target[axis] - b->xel_pos[axis]) * fraction;
        if (fraction == 1) { b->xel_life = 0; b->slow_delay = 0.01f; }
    }
    if (b->state == BS05_IDLE) return 0;
    if (b->state == BS05_DEAD) {
        b->state_t += dt;
        return 0;
    }
    BatData *d = &b->bat;
    if (!d->sockets_valid) bat_default_sockets(b);
    b->t += dt;
    b->state_t += dt;
    d->seq_t += dt;
    d->anim_t += dt;
    d->gatling_anim.time += dt;
    d->pile_anim.time += dt;
    b->flash = fmaxf(0.0f, b->flash - dt);
    b->invincible = fmaxf(0.0f, b->invincible - dt);
    if (b->invincible <= 0) d->hit_combo = -1;
    d->extent_t = fmaxf(0.0f, d->extent_t - dt);
    if (b->state != BS05_INTRO && b->state != BS05_DYING) b->fight_t += dt;
    if (d->pattern_e_t > 0.0f && (d->pattern_e_t -= dt) <= 0.0f) {  /* AddPatternE_Timer */
        if (d->bag_count < BAT_SETS) d->bag[d->bag_count++] = BAT_SET_E;
        d->pattern_e = 1;
    }
    if (d->weakened) {
        const float grace = b->state == BAT_FREEZE ? fminf(dt, fminf(d->freeze_grade_t, d->freeze_t)) : 0.0f;
        d->freeze_grade_t -= grace;
        b->weak_t += dt - grace;
        if ((d->heal_t -= dt) <= 0.0f) {  /* HealWeakenDamage */
            b->weaken -= BAT_HEAL;
            d->heal_t += 1.0f;
            if (b->weaken <= 0.0f) b->weaken = 0.0f, d->weakened = 0;
        }
    }
    if (d->freeze_t > 0.0f) {
        if ((d->freeze_t -= dt) <= 0.0f) d->freeze_t = 0.0f;
        else if (!d->weakened && (d->freeze_dot_t -= dt) <= 0.0f) {  /* FreezeDmage 4 every FreezeDamageInterval */
            d->freeze_dot_t += 1.0f;
            bat_add_weaken(b, p, BAT_FREEZE_DOT, *health);
        }
    }
    bat_fine_play(b, p, enemies);  /* Read completed bullets before an attack transition discards the volley. */
    if (b->state != BS05_INTRO && b->state != BS05_DYING) bs05_shots(b, p, *health);
    switch (b->state) {
    case BS05_INTRO:
        if (!b->hold) {
            if (b->intro_t < 0) b->intro_t = 0;
            b->intro_t += dt;
            if (b->intro_t >= bs05_card_end(b)) {
                bs05_face(b, p);
                bat_enter(b, p, BAT_WAIT);
            }
        }
        break;
    case BS05_WAIT:  /* --boss-fight */
        bat_enter(b, p, BAT_WAIT);
        break;
    case BS05_DYING:  /* BossBeforeDying */
        if (d->airborne) bat_move_air(b, dt);
        if (b->state_t >= BS05_DYING_TIME) bs05_state(b, BS05_DEAD);
        break;
    default:
        bat_update_state(b, p, enemies, *health, dt);
        /* the resorption hop carries on through the states that do not move it */
        if (d->airborne && b->state != BAT_JUMP && b->state != BAT_CEIL_JUMP && b->state != BAT_CEIL_FALL &&
            b->state != BAT_FREEZE_FALL && b->state != BAT_CEIL_ATK)
            bat_move_air(b, dt);
        break;
    }
    float box[4], pb[4];
    bs05_box(b, box);
    player_box(p, pb);
    if (d->weakened && !d->main_gun && b->state != BS05_DYING && p->dead_time <= 0.0f &&
        (p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE) && bat_absorb_contact(b, p)) {
        /* Resorption: Health -= WeakenAccumulationDamage, or BossBeforeDying when that is the rest. */
        b->absorb_level = enemy_resorption_level(b->weak_t);
        b->absorb_pos[0] = b->plane_x, b->absorb_pos[1] = b->y, b->absorb_pos[2] = b->z + 120.0f;
        b->slow_delay = 0.01f;
        d->weakened = 0;
        d->freeze_t = 0.0f;
        if (*health - (int)b->weaken > 0) {
            *health -= (int)b->weaken;
            memcpy(b->xel_pos, b->absorb_pos, sizeof(b->xel_pos));
            b->xel_life = 3;
            b->xel_speed = 0;
            d->extent_t = BAT_WEAKEN_EXTENT;
            b->invincible = BAT_HIT_COOLDOWN;
            b->weaken = 0.0f;
            bat_enter(b, p, BAT_RESORPTION);
        } else {
            *health = 0;
            b->xel_life = 0;
            b->weaken = 0.0f;
            d->main_gun = d->camera_event = d->gun_omen = 0;
            bat_anim(d, "Bs05_DamageFront", 0);
            /* Disable damage through the slow-motion handoff, including the shared bullet pool. */
            p->invincible = fmaxf(p->invincible, BS05_DYING_TIME + 0.1f);
            bs05_state(b, BS05_DYING);
        }
        return 1;
    }
    bat_missiles(b, p, enemies);
    bat_shell(b, p, dt);
    bat_fine_play(b, p, enemies);
    if (!d->weakened && d->extent_t <= 0.0f && b->state != BS05_DYING && b->state != BS05_DEAD && b->state != BS05_INTRO &&
        p->dead_time <= 0.0f && player_vulnerable(p) && pb[0] < box[2] && pb[2] > box[0] && pb[1] < box[3] &&
        pb[3] > box[1])
        player_hurt_combat(p, BS05_CONTACT_DAMAGE, b->y);
    /* MN9Shell_Bs05GatlingShield: a zone-hit cylinder (60 x 20, damage 3) on the gatling's Root */
    if (!d->weakened && b->state != BS05_INTRO && b->state != BS05_DYING && b->state != BS05_DEAD &&
        fabsf(p->y - b->y) < BAT_WALL_MARGIN + BAT_GAT_ZONE_RADIUS + 40.0f)
        bat_refresh_sockets(b);
    if (d->gat_root_valid && !d->weakened && b->state != BS05_DYING && b->state != BS05_DEAD &&
        b->state != BS05_INTRO && p->dead_time <= 0.0f &&
        player_vulnerable(p)) {
        const float y = b->y + d->gat_root[1], z = b->z + d->gat_root[2];
        if (pb[0] < y + BAT_GAT_ZONE_RADIUS && pb[2] > y - BAT_GAT_ZONE_RADIUS && pb[1] < z + BAT_GAT_ZONE_HEIGHT &&
            pb[3] > z - BAT_GAT_ZONE_HEIGHT)
            player_hurt_combat(p, BAT_GAT_ZONE_DAMAGE, y);
    }
    return 0;
}

/* ChangeArmMeshType(1): StateMainGun turns the gatling into a pile after GunHeraldFirst and back 0.1 s into
   GunReturnSecond. */
static inline int bs05_main_gun_piles(const BossBs05 *b) {
    return b->battalion && b->state == BAT_MAIN_GUN && b->bat.seq >= 1 && !(b->bat.seq >= 8 && b->bat.seq_t >= 0.1f);
}

/* The arena opens again (BossBattleEndScene). */
static inline void bs05_release(Crates *crates, CollisionGrid *grid) {
    if (crates) crates_set_walls(crates, grid, NULL, 0);
}

/* SubSeq_BossKilled after the kill room: Battalion at Note_1 facing Beck, its shots gone; bs05_pose plays
   BossSpecialResorption then BossCollapse. */
static inline void bs05_defeat_scene(BossBs05 *b, Enemies *enemies) {
    BatData *d = &b->bat;
    b->y = BAT_DEFEAT_Y;
    b->z = b->arena[1];
    b->vz = 0.0f;
    b->facing = -1;
    b->state = BS05_DEAD;
    b->state_t = 0.0f;
    b->flash = 0.0f;
    d->end_scene = 1;
    d->airborne = d->shell = d->gun_omen = d->blasts = d->camera_event = d->camera_active = 0;
    d->freeze_t = 0.0f;
    d->weakened = 0;
    for (int i = 0; i < BAT_MISSILES; i++) {
        if (enemies && d->missiles[i].bullet >= 0) enemies->bullets[d->missiles[i].bullet].active = 0;
        d->missiles[i].bullet = -1;
    }
}

/* Clip, time, loop and model matrix for drawing (the Bs10 slot's skinning path). Facing left mirrors the model
   along Y (the AnimTree's AnimNodeMirror with FaceSwitchedLR's arm swap) instead of turning it round. */
static inline int bs05_pose(const BossBs05 *b, const char **clip, float *time, int *loop, float model[12]) {
    if (b->state == BS05_IDLE) return 0;
    const BatData *d = &b->bat;
    *clip = d->anim ? d->anim : "BS05_Stay";
    *time = d->anim_t;
    *loop = d->anim_loop;
    if (b->state == BS05_INTRO) {
        *clip = "BS05_Stay";
        *time = b->state_t;
        *loop = 1;
    }
    if (b->state == BS05_DEAD) {
        *clip = "BS05_CollapseStay";
        *time = b->state_t;
        *loop = 1;
        if (d->end_scene && b->state_t < BAT_COLLAPSE_TIME) {  /* BossSpecialResorption: DamageSeq 1 */
            *clip = "Bs05_DamageBack";
            *loop = 0;
        } else if (d->end_scene && b->state_t < BAT_COLLAPSE_TIME + 0.233f) {
            *clip = "BS05_CollapseStart";
            *time = b->state_t - BAT_COLLAPSE_TIME;
            *loop = 0;
        } else if (d->end_scene) {
            *time = b->state_t - BAT_COLLAPSE_TIME - 0.233f;
        }
    }
    if (b->state == BS05_INTRO && b->intro_t >= 0) {
        *loop = 0;
        if (b->intro_t < 0.9f) {
            *clip = "BS05_Appearance1";
            *time = b->intro_t;
        } else if (b->intro_t < 1.3166667f) {
            *clip = "BS05_Appearance2";
            *time = b->intro_t - 0.9f;
        } else {
            *clip = "BS05_Appearance3";
            *time = 0;
        }
    }
    const float side = b->facing > 0 ? 1.0f : -1.0f;  /* facing left: turned round, the pose mirrored */
    const float m[12] = {side, 0, 0, 0, side, 0, 0, 0, 1, b->plane_x, b->y, b->z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* Bs05_AnimTree's AnimNodeMirror: facing left plays the clips mirrored (character_mirror). */
static inline int bs05_mirrored(const BossBs05 *b) { return b->state != BS05_IDLE && b->facing < 0; }

/* The body clip with the four arms (R_Wpn1 pile, R_Wpn2 gatling, L_Wpn1 / L_Wpn2 piles) playing their
   Bs05WpnG_ / Bs05WpnP1_ counterpart (Basic / Stay when an arm has none), and R_Wpn2's spare pile (arm 4) for
   ChangeArmMeshType(1); then the sockets Battalion fires from. */
static inline void bs05_skin_pose(BossBs05 *boss, const Character *character, float (*pose)[12]) {
    const char *name = "BS05_Stay";
    float time = 0, model[12];
    int loop = 1;
    if (!bs05_pose(boss, &name, &time, &loop, model)) return;
    const AnimLayer body = {character_clip(character, name), time, loop};
    AnimLayer arms[5];
    const float weights[5] = {1, 1, 1, 1, 1};
    const uint8_t masks[5] = {8, 16, 32, 64, 128};
    for (int arm = 0; arm < 5; arm++) {
        char clip[40];
        BatArmAnim playback = arm == 1 ? boss->bat.gatling_anim : boss->bat.pile_anim;
        if (!playback.suffix)
            playback = (BatArmAnim){arm == 1 ? "Stay" : "Basic", boss->t, arm != 1};
        if (boss->state == BS05_INTRO && arm == 1 && !strncmp(name, "BS05_Appearance", 15))
            playback = (BatArmAnim){name + 5, time, loop};
        const char *group = arm == 1 ? "G" : arm == 3 && !strcmp(playback.suffix, "MainGunShotSide") ? "P2" : "P1";
        snprintf(clip, sizeof(clip), "w%d_%s_%s", arm, group, playback.suffix);
        int index = character_clip(character, clip);
        if (index < 0) {
            snprintf(clip, sizeof(clip), "w%d_%s", arm, arm == 1 ? "G_Stay" : "P1_Basic");
            index = character_clip(character, clip);
        }
        arms[arm] = (AnimLayer){index, playback.time, playback.loop};
    }
    /* banks without the spare pile (older exports) leave it out */
    character_pose_layers(character, NULL, &body, 1, arms, weights, masks, arms[4].clip >= 0 ? 5 : 4, pose);
    if (bs05_mirrored(boss)) character_mirror(character, pose);
    if (!boss->battalion) return;
    BatData *d = &boss->bat;
    const float (*skin)[12] = (const float (*)[12])pose;
    const float origin[3] = {boss->plane_x, boss->y, boss->z};
    float at[3], aim[3];
    /* FaceSwitchedLR swaps the components on positive facing; these are the two authored socket
       rotations composed after the arm meshes' native yaw (-90 degrees). Both translations are zero. */
    static const float mounting[2][12] = {
        {-1, 0, 0, 0, 0, -1, 0, -1, 0, 0, 0, 0},
        { 1, 0, 0, 0, 0,  1, 0, -1, 0, 0, 0, 0},
    };
    const int opposite = boss->facing > 0;
    d->gat_root_valid = 0;
    for (int arm = 0; arm < 5; arm++) {
        float root[3];
        if (!character_reattach_branch(character, pose, masks[arm], opposite, mounting[opposite], root)) continue;
        if (arm != 1 || bs05_main_gun_piles(boss)) continue;
        /* The GatlingShield is based on the Root socket on the weapon's animated M_Wpn bone. */
        d->gat_root[0] = root[0] * model[0];
        d->gat_root[1] = root[1] * model[4];
        d->gat_root[2] = root[2];
        d->gat_root_valid = 1;
    }
#define BAT_SOCKET(field, socket)                                                              \
    if (character_socket(character, socket, skin, model, at))                                  \
        for (int k = 0; k < 3; k++) (field)[k] = at[k] - origin[k];
    if (!character_socket(character, "Fire1", skin, model, at)) return;
    if (!d->sockets_valid) bat_default_sockets(boss);
    BAT_SOCKET(d->fire, "Fire")
    BAT_SOCKET(d->foot, "Foot")
    static const char *const fires[6] = {"Fire1", "Fire2", "Fire3", "Fire4", "Fire5", "Fire6"};
    static const char *const lfoot[4] = {"LFoot_Fire1", "LFoot_Fire2", "LFoot_Fire3", "LFoot_Fire4"};
    static const char *const rfoot[4] = {"RFoot_Fire1", "RFoot_Fire2", "RFoot_Fire3", "RFoot_Fire4"};
    for (int i = 0; i < 6; i++) BAT_SOCKET(d->gat_fire[i], fires[i])
    for (int i = 0; i < 4; i++) {
        BAT_SOCKET(d->lfoot[i], lfoot[i])
        BAT_SOCKET(d->rfoot[i], rfoot[i])
    }
#undef BAT_SOCKET
    if (character_socket(character, "Fire_Aim", skin, model, aim) && character_socket(character, "Fire", skin, model, at))
        for (int k = 0; k < 3; k++) d->fire_dir[k] = aim[k] - at[k];
    if (character_socket(character, "Fire1_Aim", skin, model, aim) && character_socket(character, "Fire1", skin, model, at))
        for (int k = 0; k < 3; k++) d->gat_dir[k] = aim[k] - at[k];
    d->sockets_valid = 1;
}

/* Body colour: the hit flash, and WeakenBodyColor's pulse while weakened (PickupXel_Boss: 0.3, 0, 1). */
static inline void bs05_tint(const BossBs05 *b, float base, float out[3]) {
    out[0] = out[1] = out[2] = base;
    if (b->flash > 0.0f) out[0] = out[1] = out[2] = base * 1.8f;
    if (!b->trinity && bs05_weak(b) && b->state != BS05_DYING && b->state != BS05_DEAD) {
        /* the linear factor on gamma-encoded colour: its square root */
        const float pulse = 0.25f * (1.0f + sinf(3.14159265f * b->weak_t));
        out[0] *= sqrtf(fminf(1.0f, 0.3f + pulse)), out[1] *= sqrtf(fminf(1.0f, pulse));
    }
}

/* MN9CameraBattleBs05: SetCameraMode(1) (the main gun's close-up from PointEventCamPos/At R or L) and back to the
   battle view, FInterpTo at EventCamMoveSpeed 10 with its per-update step limits, the look-at at EventCamRotSpeed
   4. pos / target: the caller's view in, the blended one out; returns 1 while it overrides it. */
static inline int bs05_camera(BossBs05 *b, float dt, float pos[3], float target[3]) {
    BatData *d = &b->bat;
    if (!b->battalion || (!d->camera_event && !d->camera_active)) return 0;
    static const float pos_r[3] = {-895.0f, 96421.0f, 172.0f}, at_r[3] = {222.7f, 97037.4f, 61.4f};
    static const float pos_l[3] = {-904.0f, 96614.0f, 182.0f}, at_l[3] = {182.7f, 96065.3f, 66.3f};
    static const float limit[3] = {63.0f, 99.0f, 99.0f};
    if (!d->camera_active) {
        memcpy(d->cam_pos, pos, sizeof(d->cam_pos));
        memcpy(d->cam_at, target, sizeof(d->cam_at));
        d->camera_active = 1;
    }
    const float *goal_pos = d->camera_event ? (d->camera_right ? pos_r : pos_l) : pos;
    const float *goal_at = d->camera_event ? (d->camera_right ? at_r : at_l) : target;
    float off_pos = 0.0f, off_at = 0.0f;
    for (int k = 0; k < 3; k++) {
        const float step_limit = limit[k] * dt * 60.0f;
        const float step = fmaxf(-step_limit, fminf(step_limit, (goal_pos[k] - d->cam_pos[k]) * fminf(1.0f, dt * 10.0f)));
        d->cam_pos[k] += step;
        d->cam_at[k] += (goal_at[k] - d->cam_at[k]) * fminf(1.0f, dt * 4.0f);
        off_pos = fmaxf(off_pos, fabsf(goal_pos[k] - d->cam_pos[k]));
        off_at = fmaxf(off_at, fabsf(goal_at[k] - d->cam_at[k]));
    }
    memcpy(pos, d->cam_pos, sizeof(d->cam_pos));
    memcpy(target, d->cam_at, sizeof(d->cam_at));
    if (!d->camera_event && off_pos < 2.0f && off_at < 5.0f) d->camera_active = 0;
    return 1;
}

/* Battalion's sounds, voices and effects: the events bs05_update queued, the main gun's omen and charge loop, the
   shell (bs05_Bullet_others all along, bs05_BulletEffect while flying, ice while frozen, the blast omen) and its
   own freeze (eff_freeze; eff_freeze_Full standing frozen). */
static inline void bat_effects(BossBs05 *b, EffectWorld *world, AudioMixer *mixer) {
    BatData *d = &b->bat;
    static const char *const se_names[BAT_SE_COUNT] = {
        "bs05_land", "bs05_shot", "bs05_cannon", "bs05_missile", "bs05_set_arm", "bs05_jump", "bs05_drive_pile",
        "bs05_transform", "bs05_foot", "bs05_arm_up", "bs05_charge", "bs05_hit", "bs05_explosion", "enemy_freeze"};
    static const char *const fx_names[BAT_FX_COUNT] = {"landing_smoke", "bs05_jump", "bs05_flash", "bs05_hit",
                                                       "bs05_explosion", "bs05_missile_smoke", "shield_reflect"};
    if (mixer) {
        for (int i = 0; i < d->se_count; i++)
            audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, se_names[d->se[i]]), 1.0f);
        for (int i = 0; i < d->voice_count; i++) {
            char name[16];
            snprintf(name, sizeof(name), "bat_%d", d->voice[i]);
            const int cue = audio_find_cue(mixer->cue_bank, name);
            if (cue < 0) continue;
            if (d->voice_cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + d->voice_cue);  /* StopVoice */
            audio_play_bank_cue(mixer, cue, 1.0f);
            d->voice_cue = cue;
        }
    }
    d->se_count = d->voice_count = 0;
    for (int i = 0; world && i < d->fx_count; i++) fx_spawn(world, effects_find(world->lib, fx_names[d->fx[i]]), d->fx_pos[i]);
    d->fx_count = 0;
    if (!world) return;
    float fire[3];
    bat_socket(b, d->fire, fire);
    if (d->gun_omen) {
        if (!fx_alive(world, d->omen_fx)) d->omen_fx = fx_spawn(world, effects_find(world->lib, "bs05_charge"), fire);
        fx_move(world, d->omen_fx, fire);
        if (mixer && d->charge_cue < 0) {
            d->charge_cue = audio_find_cue(mixer->cue_bank, "bs05_charge");
            audio_play_bank_cue(mixer, d->charge_cue, 1.0f);
        }
    } else {
        fx_kill(world, d->omen_fx);
        d->omen_fx = -1;
        if (mixer && d->charge_cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + d->charge_cue);
        d->charge_cue = -1;
    }
    const float shell[3] = {b->plane_x, d->shell_y, d->shell_z};
    const float yaw = d->shell_vy >= 0.0f ? 1.5707963f : -1.5707963f;
    struct { int *handle; int on; const char *name; int projectile; } parts[5] = {
        {&d->shell_glow_fx, d->shell, "bs05_bullet", 1},
        {&d->shell_fx, d->shell && !d->shell_stuck, "bs05_gun", 1},
        /* HitWall: BootEffects(Bs05BullteHitEffect) attaches it to the shell; its lifetime-0 rocks last as long */
        {&d->shell_hit_fx, d->shell && d->shell_stuck, "bs05_hit", 0},
        {&d->shell_ice_fx, d->shell && d->shell_freeze > 0.0f, "enemy_freeze_full", 0},
        {&d->blast_omen_fx, d->shell && d->blasts > 0, "bs05_explosion_omen", 0},
    };
    for (int i = 0; i < 5; i++) {
        if (!parts[i].on) {
            fx_kill(world, *parts[i].handle);
            *parts[i].handle = -1;
            continue;
        }
        if (!fx_alive(world, *parts[i].handle)) {
            const int system = effects_find(world->lib, parts[i].name);
            *parts[i].handle = parts[i].projectile ? fx_spawn_projectile(world, system, shell) : fx_spawn(world, system, shell);
            if (parts[i].projectile) fx_set_yaw(world, *parts[i].handle, yaw);
        }
        fx_move(world, *parts[i].handle, shell);
    }
    const float center[3] = {b->plane_x, b->y, b->z + 120.0f};
    const int frozen = d->freeze_t > 0.0f && b->state != BS05_DYING && b->state != BS05_DEAD;
    const int full = b->state == BAT_FREEZE;
    if (!frozen || d->ice_kind != full) {
        fx_kill(world, d->ice_fx);
        d->ice_fx = -1;
        d->ice_kind = full;
    }
    if (frozen) {
        if (!fx_alive(world, d->ice_fx))
            d->ice_fx = fx_spawn(world, effects_find(world->lib, full ? "enemy_freeze_full" : "enemy_freeze"), center);
        fx_move(world, d->ice_fx, center);
    }
}

#endif
