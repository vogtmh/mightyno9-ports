#ifndef MN9_PLAYER_H
#define MN9_PLAYER_H
#include <float.h>
#include <math.h>

#include "character.h"
#include "game_rumble.h"
#include "level.h"

typedef struct {
    float wall[4], bottom, top;
} ShotWallOpening;

typedef struct {
    float move;          /* -1..1 along the stage (+Y) */
    float climb;         /* -1..1: up on the stick / D-pad is positive */
    int jump_pressed, jump_held, dash_pressed, dash_held, shoot_pressed, shoot_held;
    int shift_held;      /* Action Shift (EAK_ActionShift) */
    int form_select;     /* EAK_FormSelect1 / 2: +1 / -1 on the press */
    int form_apply;      /* EAK_FormChange (ReXelection) */
    int freeze_triggers; /* raw action edges, before controls are filtered or combined */
    int hold_death_fade; /* delay the start of a scripted death fade while a scene finishes */
} PlayerInput;

typedef struct {
    float cell;
    float y0, plane_x;
    int cells;
    uint32_t *start, *items;  /* per cell: segment indices [start[c], start[c+1]) */
    /* Movable solid boxes (crates): y0, z0, y1, z1, tested edge by edge like the level's segments. */
    const float (*boxes)[4];
    int box_count;
    const uint8_t *box_slippery;    /* per live box, when supplied by the crate manager */
    const uint8_t *box_cryo_pass;   /* actor boxes that Ray W02 crosses, in the same order as boxes */
    int box_cryo_pass_count;        /* some stage movement walls are appended after this tagged prefix */
    int pillar_ice_count;            /* generated Gm17 ice blocks, first in boxes */
    const float (*walk_surfaces)[4];  /* moving, one-way floor segments */
    int walk_surface_count;
    int cryo_pass_walk_surfaces;    /* the Factory guardian wreck's support surfaces */
    int cryo_guardian_wall_set;
    float cryo_guardian_wall[4];    /* match the guardian's wall after the Factory sorts its live walls */
    ShotWallOpening shot_openings[2]; /* vulnerable targets in the front faces of movement walls */
    int shot_opening_count;
} CollisionGrid;

/* MN9Spw09Pawn.MaxAmmoCount: at most three buster shots in flight; slots for the special weapons' projectiles (Dynatron
   fires five bits). */
#define PLAYER_MAX_SHOTS 8
#define PLAYER_BUSTER_SHOTS 3

/* MN9Pl01Controller SpecialWeaponNo: Beck's buster and the eight Mighty forms (MN9Spw0NPawn). */
enum { PLAYER_WEAPON_BUSTER, PLAYER_WEAPON_PYRO, PLAYER_WEAPON_CRYO, PLAYER_WEAPON_DYNA, PLAYER_WEAPON_MIC,
       PLAYER_WEAPON_BATTALION, PLAYER_WEAPON_AVIATOR, PLAYER_WEAPON_BRANDISH, PLAYER_WEAPON_COUNTERSHADE,
       PLAYER_WEAPON_COUNT };
#define PLAYER_SUPPORTED_WEAPONS ((1u << PLAYER_WEAPON_COUNT) - 1u)
#define PLAYER_WEAPON_ENERGY 100.0f
#define PLAYER_TACKLE_TOP_SPEED_TIME 0.6f
/* MN9PlayerController.WeaponTrayOpenTime */
#define PLAYER_TRAY_TIME 2.0f
enum { TACKLE_BUMP_BACK = 1, TACKLE_BUMP_UP };  /* Player.tackle_bump: off a dash, off a dive */
enum { TACKLE_NONE, TACKLE_HERALD, TACKLE_DRIVE, TACKLE_BUMP,
       ATTACK_CHARGE,      /* Pyro charging (level 1..5) */
       ATTACK_BLAST,       /* PlayerSpw01Blast: hovering 0.3 s while the blast burns */
       ATTACK_OVERHEAT,    /* PlayerSpw01BlastLimitOver(Waiting) */
       ATTACK_HOVER,       /* Aviator StateHoldPropeller */
       ATTACK_SLASH,       /* Brandish StateAttackSlash */
       ATTACK_SPIN,        /* PlayerSpw07SpinSlash */
       ATTACK_DIZZY,       /* PlayerSpw07SpinSlashWaiting */
       ATTACK_FALL_HERALD, ATTACK_FALL, ATTACK_FALL_LAND,  /* PlayerSpw07FallSlash(Waiting) */
       ATTACK_CLAW,        /* Ray StateAttackW00Scratch */
       ATTACK_BOMB,        /* Ray StateAttackW07Bomb: the world stops while she slashes all around */
       ATTACK_PULL };      /* Ray, Seismic: the drill stuck in a ledge pulls her to it (PlayerLedgeHanging) */
/* Shot kinds: buster, Spw02 freeze bullet, Spw03 bit, Spw05 bullet / its blasts, Spw08 ricochet, Spw06 propeller,
   Ray's Shell_Pl03W04Arm drill (moves with her) and Shell_Pl03W03ElecBall (a current along a surface). */
enum { SHOT_BUSTER, SHOT_FREEZE, SHOT_BIT, SHOT_STICKY, SHOT_BLAST, SHOT_RICOCHET, SHOT_PROPELLER, SHOT_DRILL,
       SHOT_RIPPLE, SHOT_KINDS };
#define PLAYER_RAY_BIT_OPEN_DELAY 0.05f  /* MN9Shell_Pl03W03ElecBullet.OpenDelay */

/* Target ids: enemy index, PLAYER_TARGET_BOSS + n for a boss's pawns, PLAYER_TARGET_WORLD for a wall. */
#define PLAYER_TARGET_WORLD (-1)
#define PLAYER_TARGET_BOSS 1000
#define PLAYER_TARGET_SHUTTER (PLAYER_TARGET_BOSS + 24)
#define PLAYER_MAX_TARGETS 128
#define PLAYER_MAX_BOSS_TARGETS 24
typedef struct {
    float y, z;
    int id, ray_lock_only;
    int hidden_by_world; /* Aviator acquisition only; retained targets ignore line of sight. */
} PlayerTarget;

typedef struct {
    int state, powered;
    int tackle_weapon;     /* Ray's tackle shell variation at launch, independent of temporary cloak/search state. */
    float time, hit_time;
    uint64_t enemy_hits[2], crate_hits[2];
    int boss_hit;
    int level, pulse;
    float charge;          /* Pyro ChargeTimer / Brandish charge */
    int turn, turn_fast;
    int rumble_confirmed;
    float turn_time;
    /* Mic: which MN9Shell_Spw04Tackle volumes exist (TackleFront once on the ground, TackleBottom while falling,
       TackleBack through a top-speed turn, facing turn_dir when it began) and StateBlowHitStop after blowing an
       enemy away (blow_dir: BD_Horizontal 0 / BD_Vertical 1, the velocity it resumes with). */
    int front, bottom, turn_dir, blow_dir;
    float hitstop, blow_vy, blow_vz;
} PlayerWeaponAttack;

typedef struct {
    int active;
    float pos[3], speed, life;
    float previous_y, previous_z;
    float pitch;           /* radians, negative = downwards (MN9Spw09Pawn.GetShellAim) */
    int swept;             /* 1: normal sweep; SHOT_SWEEP_WORLD: clipped and stopped by world this update */
    int dir;
    int powered, boss_hit;
    uint64_t enemy_hits[2], crate_hits[2];
    unsigned trash_hits, boss_projectile_hits, boss_part_hits;
    float bound_time, bound_vel[2]; /* Ray Cryo's deferred BoundTimer velocity. */
    int cryo_swept;         /* this tick's clipped sweep, still available to crate touches after an actor rebound */
    int next_bounce_hits;  /* A horizontal world bounce starts a new hit pass. */
    int blast_followup;    /* boss target that accepted the scratch before this Pyrogen blast */
    int kind;              /* SHOT_* */
    float vel[2];          /* y, z velocity of the special weapons' projectiles */
    float time, tick;      /* age; next damage pulse / active time of a Dynatron bit */
    int stuck;             /* 0 flying, -1 world, n > 0 enemy n - 1, n < -1 boss target -n - 2 */
    int sticky_cloaked;     /* An attached Battalion rocket inherits Countershade's stealth. */
    int boss_seen;
    float offset[2];       /* from the stuck enemy's position */
    int pulse;             /* bounces (ricochet), damage pulses (blast, propeller) */
    float extent[2];       /* area attacks: half width / height around pos */
    float origin[2];       /* propeller: where its return started */
    int retarget;          /* ricochet: aim at nearest enemy (1 without mirroring, 2 may mirror off a live pawn); propeller:
                              returning; bit: a damage tick this frame */
    float accel, max_speed; /* buster shells: AccelRate / MaxSpeed of the shooter's buster */
    int damage;            /* buster shells: HitAttack.Damage when it differs from Beck's (0 = Beck's) */
    float collision_extent; /* cylinder radius and half-height; 0 uses the standard buster extent */
    int ray;               /* Ray's variation code that fired this MN9Shell_Pl03* (weapon id), 0 = not hers */
    int muzzle_left;       /* The firing arm is chosen separately from the projectile's start position. */
    float drill_outward[2]; /* Ray W04 pose: last outward world direction (Y, Z), even while returning. */
    int refracted;         /* glanced off a refracting shield: HitAttack = None, it only flies on */
    /* Ricochet: AttackedActors (the last three reflections, PLAYER_TARGET_WORLD for walls), the target it just
       struck and that contact's normal for the mirror when no next target exists. */
    int recent[3], recent_count, struck;
    int rumble_confirmed;
    float mirror[2];
    float electric_color[3]; /* Ray Dynatron: cached weaken color once the attached target weakens. */
} Shot;

static inline int player_shot_is_ray_cryo(const Shot *s) {
    return s->kind == SHOT_FREEZE && s->ray == PLAYER_WEAPON_CRYO;
}

enum { SHOT_SWEEP_WORLD = 2 };

enum { PEV_SHOT_FIRED, PEV_SHOT_HIT, PEV_SHOT_VANISH, PEV_SWOOP_START, PEV_SWOOP_LAND, PEV_JUMP, PEV_DASH_JUMP, PEV_LAND,
       PEV_HURT, PEV_DEATH, PEV_RESPAWN, PEV_CHECKPOINT, PEV_ABSORB, PEV_CLIMB, PEV_SHIFT_JUMP,
    PEV_WARP,   /* relocation without a death respawn */
    PEV_HEAL, PEV_SHOT_PIERCE, PEV_XEL_READY,
    PEV_WEAPON_CHANGE, PEV_CHARGE_LEVEL, PEV_BLAST, PEV_SHOT_STICK, PEV_SHOT_EXPLODE, PEV_SHOT_BOUNCE, PEV_SLASH,
    PEV_SPIN, PEV_FALL_SLASH, PEV_FALL_SLASH_LAND, PEV_HOVER, PEV_OVERHEAT, PEV_TRAY_OPEN, PEV_TRAY_CURSOR,
    PEV_BARRIER, PEV_BARRIER_END, PEV_CALL_HOVER, PEV_CLAW,
    PEV_STEALTH, PEV_STEALTH_END,  /* Ray's Countershade cloak: start's shot is STEALTH_FRESH or STEALTH_RESUME */
    PEV_BOMB,          /* Ray's Brandish bomb shell appears (shot = its combo grade 0..2) */
    PEV_BOMB_SLASH,    /* one of Pl03_W07_SwordBom's W07BombSound notifies */
    PEV_LOCK_ON,       /* Ray's Aviator searcher locked onto an enemy (pos: its centre) */
    PEV_HOOK,          /* caught a propeller hook (MN9HangableActor.Attach: CatchSe; pos: the hook) */
    PEV_SPLASH,        /* entered (shot 1) or left (shot 0) water: PlayEntrySplash / PlayExitSplash at the surface */
    PEV_TRANSFORM,   /* ChangeEffect[shot].ActivateSystem: 0 as the old form goes, 1 as the new one appears */
    PEV_MIC_SPIN,
    PEV_MIC_HIT,     /* the tackle struck an enemy (HitEffect / NormalHitSe; pos: the enemy) */
    PEV_MIC_BLOW,    /* the tackle blew an enemy away (CriticalHitEffect / CriticalHitSe; shot = blow_dir, pos: the hit) */
    PEV_EXCHANGE,  /* Call's PlayerReplaceSupport: shot EXCHANGE_EV_* */
    PEV_PROJECTILES_CLEAR, PEV_FREEZE, PEV_THAW,
    PEV_RECOVER,   /* CheckMoribund: health back at MoribundEndThreshold */
    PEV_GRABBED,   /* caught by Pyrogen's Hellfire grab (PlayVoiceMN1Holded) */
    PEV_BITS };    /* the first Dynatron bit sticks (PlayVoiceMN3StickedBit) */

enum { STEALTH_FRESH, STEALTH_RESUME };

/* Playable characters: player_init picks the one its model belongs to (call.bin has Pl02_Hover, Ray's model
   Pl03_W00_AttackNormal). Call has no forms, squat dash, swoop or Action Shift but hovers and raises a barrier; Ray
   fights with her claws. Port choice: Ray does not slowly lose health (MN9Pl03Pawn.AutoPreDamage is not ported). */
enum { PLAYER_BECK, PLAYER_CALL, PLAYER_RAY, PLAYER_CHARACTERS };

typedef struct {
    int type, shot;
    float pos[3];
} PlayerEvent;

enum { SWOOP_NONE, SWOOP_HERALD, SWOOP_DIVE, SWOOP_LAND };
/* HANG_HOOK: PlayerHanging from a MN9HangableActor (Gm29 propeller hook, a VOLUME_HANG point). */
enum { HANG_NONE, HANG_HOLD, HANG_CLIMB, HANG_ROLL, HANG_HOOK };
/* Action Shift: Pl01Controller PlayerReverseJumpSign/PlayerReverseJumping (+Jump) and PlayerBackJumpSign/PlayerBackJumping (+Attack). */
enum { SHIFT_NONE, SHIFT_REVERSE_SIGN, SHIFT_REVERSE, SHIFT_BACK_SIGN, SHIFT_BACK };
/* MN9PlayerController PlayerChangeBegining / PlayerChangeEnding: Beck's form change from the tray. */
enum { CHANGE_NONE, CHANGE_BEGIN, CHANGE_END };
/* MN9Pl02Controller PlayerReplaceSupport: WaitLanded, then Pl02_Exchange with the support taking her place. */
enum { EXCHANGE_NONE, EXCHANGE_LANDING, EXCHANGE_PLAY };
/* Port: kill volumes that hurt. Prison: floors without Call's hover; Mine / Water Works / Factory: traps. */
enum { KILL_FLOOR_OFF, KILL_FLOOR_PRISON, KILL_FLOOR_SPIKES };
/* PEV_EXCHANGE: StartReplaceSupport, Pl02sp_Exchange's SupportEject notify (pos: Backpack socket),
   PlayExchangeEffect, EndReplaceSupport. */
enum { EXCHANGE_EV_START, EXCHANGE_EV_EJECT, EXCHANGE_EV_EFFECT, EXCHANGE_EV_END };

/* MN9Pl01Pawn.Health */
#define PLAYER_MAX_HEALTH 20
/* Port: boost / overcharge up to 300% replace the two health stocks (each a full refill in the original). */
#define PLAYER_BOOST_HEALTH (3 * PLAYER_MAX_HEALTH)
/* One stock Xel filled a stock by 10 of ACXEL_STOCK_MAX: 2 HP. */
#define PLAYER_XEL_BOOST (PLAYER_MAX_HEALTH / 10)
/* 0 up to 100%, 1 boost, 2 overcharge */
static inline int player_health_tier(int health) {
    return health > 2 * PLAYER_MAX_HEALTH ? 2 : health > PLAYER_MAX_HEALTH ? 1 : 0;
}
enum { ACXEL_POWER, ACXEL_SPEED, ACXEL_ARMOR, ACXEL_RECOVERY, ACXEL_RECOVERY_PATCH };
#define ACXEL_DURATION 10.0f
#define ACXEL_STOCK_MAX 100

typedef struct {
    float y, z;            /* feet on the gameplay plane */
    float plane_x;
    float vy, vz;
    int facing;            /* +1 towards +Y, -1 back */
    int grounded, dashing, dash_jump, air_dashed;
    int jump_rise;  /* rising from a jump: releasing Jump stops it (CancelJump) */
    int crouch;            /* squat dash, or Call creeping (Down held): collision is CrouchHeight tall */
    int swoop;             /* SWOOP_* */
    int colo_swoop;        /* retail Colosseum insertion; manual swoop keeps its own fall tuning */
    int ladder;            /* index into level->ladders, or -1 */
    int hang;              /* HANG_*: holding a ledge, pulling up, or rolling over it */
    int shift, shift_shots;  /* SHIFT_*; back jump shots still to fire */
    float shift_time;
    int dash_started, dash_ended;  /* set for the frame in which a dash began / ended */
    float coyote, jump_buffer, dash_buffer, dash_time, air_time, swoop_time, ladder_cooldown;
    float dash_speed;                /* DoDash: MoveSpeedDashMax, reduced by DashSubtract after DashSubtractTime */
    float redash_lock, redash_rate;  /* ReDashEnableTimer remaining / started with */
    float photon_time;               /* DashMaterialEndTimer: photon look outlasts the dash body */
    float ledge_y, ledge_z, hang_from[2], hang_time, ledge_ignore;
    int ledge_jump;  /* port: jumped up from a ledge hang; steps clear of its wall once falling back below the top */
    /* Port: toward-wall climbs a ledge (the original: Up only). On a moving ledge (hang_moving, set by the foothold
       carrying it) the push must first be let go after grabbing, so one held through the jump onto the Mine's
       Gm01_10 does not stand Beck up into the ceiling spikes it slides under. */
    int hang_released, hang_moving;
    /* Hooks (level volume indices): the one held (-1 none), the last caught (HangedTrigger), its re-catch lock
       (ClearHangedTriggerTimer) and the time since it was caught (HangRecoilTimer). */
    int hook, hook_last;
    float hook_lock, hook_time;
    float hook_z, hook_vz;  /* the hung hook's height and rising speed (StartJump adds Base.Velocity.Z) */
    uint64_t hook_busy;  /* set before player_update: hooks (volume bits) that carry an enemy can't be caught */
    /* PhysicsVolume is an MN9WaterVolume (Location inside): GravityZ -300, TerminalVelocity 700 both ways. */
    int in_water;
    float water_surface;  /* top of that volume (GetWaterSurfaceZ) */
    float frozen;         /* seconds left in PlayerFreeze, or PLAYER_FREEZE_MASH_ONLY */
    int freeze_gacha;
    float confused;       /* Countershade's HE_Mad: seconds with reversed movement and swapped jump/fire */
    float drop_lo, drop_hi, drop_time;  /* active explicit platform's vertical exclusion */
    float drop_y0, drop_y1;            /* never suppress adjacent solid floors */
    int health, hurt_front, hidden;
    int demo;              /* MN9PlayerController PlayerDemo: SetHit(false), Velocity.Y = 0 */
    int unlimited_life;    /* cheat: refill health and block normal damage, not lethal hazards */
    int no_knockback;      /* cheat: skip hit recoil and stagger, not damage */
    int unlimited_ammo;    /* cheat: full weapon energy, no energy or challenge bullets spent */
    float noclip;          /* debug unstuck (Select): seconds left of free flight without collision or harm */
    int kill_floor_damage; /* port: kill volumes hurt instead, KILL_FLOOR_PRISON or KILL_FLOOR_SPIKES */
    int slip_melted;       /* Water Works: Pyrogen melted the ice, VOLUME_SLIP_MELT floors no longer slip */
    int all_weapons;       /* cheat: every supported weapon selectable regardless of campaign progress */
    /* EX challenge rules (MN9MapInfo_Challenge; the game sets them): bCanWalk false turns without walking,
       bForcedLadder keeps Beck on his ladder, bAttackRangeExtend (Countershade's RangeOverDistanceHEx / VEx), MaxBullets
       (bullets_limited: each shot spends one of `bullets`), UsableSpecialWeapon without SPW_No9 (buster_locked). */
    int walk_lock, forced_ladder, range_extend, bullets_limited, bullets, buster_locked;
    int no_boost;          /* EX challenges without bHealthStock: health stays at most 100% */
    float invincible, hurt_time, dead_time;
    float death_fade_duration, death_black_hold; /* scripted override when duration is positive */
    float xel_time[3];
    unsigned xel_order[5], xel_sequence;
    float checkpoint[2];
    int checkpoint_volume;
    int anim_state;
    AnimLayer from, to;
    float blend;
    int clips[144];
    /* Buster: the shot overlay plays on the upper body while shot_timer is short; the left arm becomes the cannon. */
    AnimLayer shot_anim;
    float shot_timer, fire_cooldown, muzzle[3];
    int buster;
    unsigned weapons;
    int weapon;
    float weapon_energy[PLAYER_WEAPON_COUNT], energy_time;
    /* Form tray: WeaponTrayOpenTimer and ReserveSpecialWeaponIndex (into player_forms) */
    float tray_time;
    int tray_index;
    int change, change_weapon;  /* CHANGE_*; ReserveSpecialWeaponNo being changed into */
    float change_time;
    int exchange;               /* Call: EXCHANGE_* */
    float exchange_time;
    PlayerWeaponAttack attack;
    /* Brandish muffler joints M_Muff2..4: droop about the mesh X axis (radians, + = down) and its rate. */
    float scarf[3], scarf_rate[3], scarf_time;
    float aviator_speed, aviator_arm_roll, aviator_head_roll;
    int scarf_ready;
    Shot shots[PLAYER_MAX_SHOTS];
    PlayerEvent events[24];
    int event_count;
    GameRumbleCue weapon_rumble;
    int dyna_rumble_armed;  /* one attachment cue per volley, not one per bit */
    int lock_rumble_played, gatling_rumble_played;
    unsigned spawn;
    int respawn_pending;
    float previous_y, previous_z;
    int swept_dash;
    /* MN9PlayerInput.CalcGachaCount: Up / Down / Left / Right / Jump triggers this frame (shaking off clingers). */
    int gacha;
    int gacha_dir;
    /* Ricochet and lock-on candidates for standalone boss pawns are kept for the next frame's resolution. */
    PlayerTarget targets[PLAYER_MAX_TARGETS], boss_targets[PLAYER_MAX_BOSS_TARGETS];
    int target_count, boss_target_count;
    unsigned tick, boss_target_tick;
    const Level *level;
    int character;         /* PLAYER_* */
    int ray_pose_mirror;   /* playable Ray bank has a cooked mirror table */
    int hover, barrier, barrier_key;  /* Call: PlayerHovering, the barrier shell, the barrier key last frame */
    float barrier_time;
    float claw_buffer, claw_wait;  /* Ray: IsKeyTrigger(attack, 0.2) and AttackWaitTimer */
    int tackle_bump;               /* Ray: her tackle struck something that holds (TACKLE_BUMP_*), thrown back next update */
    int stealth, stealth_saved;    /* Countershade: dash/swoop ends the cloak but may resume it without a second fee. */
    float stealth_time;
    int ray_charge;                /* Ray, Pyrogen: bChargeW01 (attack held: the tackle detonates too) */
    int combo;                     /* the pawn's absorb Combo (set by the game; Ray's Brandish bomb grows with it) */
    /* Ray, Aviator: StateW06Searching; the pawn its searcher locked onto (target id + 1, 0 none) and that pawn's centre,
       kept by enemies_update; the homing dash's direction (W06DashDir, 0 0 for a plain dash) */
    int search, target;
    float target_pos[2], target_marker[3], dash_dir[2];
    int search_return;
    int bomb_view_valid;
    float bomb_view[2], bomb_center[3];
    int drill_blocked;  /* Ray, Seismic: CheckW04Ledge found an enemy in its round ahead (set by enemies_update) */
    /* Call's backpack (Pl02sp_AnimTree): its clip on the BONE_BACKPACK bones; clip -1 for models without one */
    AnimLayer backpack;
    int backpack_clips[6], backpack_state;
    /* MN9PlayerPawn bMoribund (StartMoribund / EndMoribund) and the wink while waiting (InitWink .. EndWink):
       seconds to the next wink (-1: not waiting), time into the current one (-1: none), winks left in it. */
    int moribund, wink_left;
    float wink_wait, wink_t;
    uint32_t wink_seed;
    CollisionGrid grid;
} Player;

void player_init(Player *p, const Level *level, const Character *c, unsigned spawn);
/* ChangeEyePattern: the EPTN_* row of the eye atlas (CHAR_EYE sections move up .125 per row). */
int player_eye_pattern(const Player *p);
/* For a player set up without its model (tests): which character's abilities it has. */
void player_set_character(Player *p, int character);
/* Ray's dash / swoop tackle is the current attack box: it leaves weakened enemies to the absorb. */
int player_attack_tackle(const Player *p);
/* MN9Shell_Pl03Tackle.HitTouched -> NotifyHitBump: call when Ray's tackle damaged a target that is neither finished nor
   weakened by it (no effect for others and for her claws). A target weakened in the same update clears tackle_bump. */
void player_ray_tackle_bump(Player *p);
/* Ray's scratch / tackle damaged a target: Pyrogen's blast. The 2D form uses the player plane. */
void player_attack_struck(Player *p, float y, float z);
void player_attack_struck_at(Player *p, float x, float y, float z);
void player_melee_contact_rumble(Player *p);
void player_area_contact_rumble(Player *p, Shot *s);
void player_boss_attack_struck(Player *p, int target, const float box[4]);
/* An absorbed Xel reached the player: RecoveryResorptionWeaponEnergy for grade 0..2 at this rate. */
void player_xel_energy(Player *p, int grade, float rate);
/* The absorbing tackle's RecoveryRate (Ray's cloaked Countershade tackle 1.5). */
float player_tackle_recovery(const Player *p);
/* Ray's Brandish bomb and Beck's form change: WorldInfo.bPlayersOnly, only the player moves (the game holds the
   enemies). */
int player_time_stop(const Player *p);
/* MN9Spt02Pawn StatePlace.Touch -> ReplaceSupport: Call takes a patch support (refills her energy). Returns 1 when
   started. */
int player_start_exchange(Player *p);
void player_free(Player *p);
/* Back to a PlayerStart (debug / level select); it also becomes the checkpoint. */
void player_respawn(Player *p, const Level *level, unsigned spawn);
/* Legacy retry placement, preserving the active checkpoint's identity. */
void player_retry_checkpoint(Player *p, const Level *level);
int player_checkpoint_floor(const Player *p, const Level *level, float y, float center_z, float *floor);
void player_jump_checkpoint(Player *p, const Level *level, float y, float z, int volume);
/* Stand on the floor found from the collision centre down, like UE3's spawn check lifting a start that overlaps a
   floor (OpDemo's PlayerStart_1 sits 16 units into the bridge deck). */
void player_settle(Player *p, const Level *level);
/* Fresh Colosseum only: place Beck at Note_1 and enter the normal swoop after the scripted reveal delay.
   Call before player_update on STAGE_START_EV_COLO_SPAWN; does not change the checkpoint. */
void player_start_colo_swoop(Player *p, const Level *level);
void player_set_weapons(Player *p, unsigned unlocked);
int player_select_weapon(Player *p, int weapon);
/* PlayerWaiting.EndState under bForcedLadder: hang on the ladder Beck overlaps. Returns 1 when on one. */
int player_force_ladder(Player *p);
int player_cycle_weapon(Player *p, int direction);
/* SpecialWeaponChangeTbl: the unlocked forms (weapon ids, ascending); returns their count. */
int player_forms(const Player *p, int forms[PLAYER_WEAPON_COUNT]);
int player_attack_box(const Player *p, float box[4]);
/* Every live attack volume (Mic: front, bottom, back); dirs[k] 1 = BD_Vertical (the bottom one). */
int player_attack_boxes(const Player *p, float boxes[3][4], int dirs[3]);
int player_attack_damage(const Player *p);
/* Brandish's normal and spin slashes deflect enemy bullets (MN9HitInfo_Shield, bRefractablel). */
int player_attack_reflects(const Player *p);
/* The attack volume's HitAttack has bZoneHit: ProcessShield ignores it, shields don't stop it. */
int player_attack_zone(const Player *p);
/* A shot's current damage area (y0, z0, y1, z1) for the area kinds (blast, propeller); 0 when it deals none now. */
int player_shot_area(const Shot *s, float box[4]);
int player_shot_area_reaches(const Shot *s, float x, float y, float z);
static inline int player_shot_is_brandish_bomb(const Shot *s) {
    return s->kind == SHOT_BLAST && s->ray == PLAYER_WEAPON_BRANDISH;
}
static inline int player_shot_is_pyro_blast(const Shot *s) {
    return s->kind == SHOT_BLAST && s->ray == PLAYER_WEAPON_PYRO;
}
/* Pyrogen narrow phase against the target's Y/Z bounds and X centre. The cylinder radius is half its Y width. */
int player_pyro_blast_hits_cylinder(const Shot *s, float x, const float box[4]);
int player_pyro_blast_hits_box(const Shot *s, float x, float half_depth, const float box[4]);
int player_shot_area_hits_boss_box(const Shot *s, const float area[4], const float box[4], float plane_x);
/* Project the camera's centre ray onto the spawn plane (the shell's fixed X once spawned). */
void player_brandish_set_view(Player *p, float plane_x, const float eye[3], const float forward[3]);
int player_brandish_bomb_visible(const Player *p);
/* True for a shot that can't hit anything right now (a stuck bit / bullet, a returning propeller, an area shot). */
int player_shot_inert(const Shot *s);
/* An enemy hit by point projectile `shot` at (y, z); enemy_index identifies it for sticking. Returns the damage to
   apply (0 for a sticking bullet or bit). */
int player_shot_strike(Player *p, int shot, int enemy_index, float y, float z);
/* The enemy a bit / bullet stuck to moved to (y, z), or is gone (alive 0): bits break, bullets explode. */
void player_shot_follow(Player *p, int shot, int alive, float y, float z);
/* Ricochet retargeting: fly straight at (y, z). */
void player_shot_aim(Player *p, int shot, float y, float z);
/* A boss pawn (id PLAYER_TARGET_BOSS + n) Shade's ricochets may turn to this frame: on Beck's plane only. */
void player_add_boss_target(Player *p, int id, float y, float z);
void player_add_ray_boss_target(Player *p, int id, const float box[4]);
int player_target_visible(const Player *p, const float from[2], const float to[2], const float target_box[4]);
/* The boss pawn `shot` just struck (player_shot_boss records PLAYER_TARGET_BOSS). */
void player_shot_target(Player *p, int shot, int id);
/* A ricochet struck target `id` (enemy index or boss pawn) with hurt box `box`: remembered for retargeting. */
void player_shot_struck(Player *p, int shot, int id, const float box[4]);
/* Spw08Ricochet.CalcReflection for every ricochet that reflected since: the nearest target in MaxSearchRadius not
   among its last three reflections and not behind a wall (powered ricochets see through), otherwise the mirror off
   the enemy it struck (straight on if that killed it). */
void player_ricochet_resolve(Player *p);
/* Dynatron bits deal 4 (powered 6) every DamageRepeatTimer while active: returns 1 on such a tick this frame. */
int player_shot_zap(const Shot *s);
/* Any non-buster shot against a boss hurt box (grown by extent): applies the shot's reaction and returns the damage
   (0 = no hit). Buster shots keep each boss's own handling. */
int player_shot_boss(Player *p, int shot, const float box[4], float extent);
int player_shot_boss_part(Player *p, int shot, const float box[4], float extent, int target, int attachable);
/* Use the cylinder's Y/Z projection for planar attacks and its X centre for 3D blasts. */
int player_shot_boss_cylinder(Player *p, int shot, const float box[4], float x, float extent);
/* First contact fraction along the clipped sweep; 1 if missed or only touched at the end. */
float player_shot_box_entry(const Shot *s, const float box[4]);
float player_shot_padded_box_entry(const Shot *s, const float box[4], float extent);
int player_shot_before_wall(const Shot *s, const float box[4]);

static inline int player_shot_can_contact(const Shot *shot) {
    return shot->active || shot->swept == SHOT_SWEEP_WORLD;
}
/* Beck's shots against a small breakable projectile's box (missiles, shells, bombs): the kind of the shot that hit
   it (that shot reacts as on a boss part), -1 for none. */
int player_shot_box(Player *p, const float box[4]);
/* A refracting shield (MN9HitInfo_Shield, bRefractablel) centred at shield_y touched `shot`: busters and ricochets
   glance off up and away, freeze bullets shut down. Returns 1 when the shot reacted, 0 when it passes on untouched. */
int player_shot_shield(Player *p, int shot, float shield_y);
/* NotifyHitBump: a driving Mic tackle struck a shield and bounces back (StartBump). */
/* A shield refracts the tackle (Beck's Seismic drive, Ray's dash or dive); other attacks are left alone. */
void player_tackle_bump(Player *p);
/* NotifyHitBlow: the tackle blew an enemy away at (y, z); Beck hit-stops (StateBlowHitStop). */
void player_tackle_blow(Player *p, int blow_dir, float y, float z);
/* Form whose meshes replace Beck's (the forms file), 0 for Beck's own body (buster, Mic, dash and swoop bodies). */
int player_form(const Player *p);
/* A moving solid's side pushes Beck along (Colosseum blocks): 0 untouched, 1 pushed clear, -1 he cannot give way. */
int player_push_side(Player *p, const Level *level, float face, float bottom, float top, float dy);
void player_update(Player *p, const Level *level, const Character *c, const PlayerInput *in, float dt);/* Debug unstuck: PLAYER_NOCLIP_TIME s without gravity, collision, damage, kill volumes or falling out; the stick moves
   the player in every direction at walking speed. Ends early for demos (cutscenes) and form changes. */
#define PLAYER_NOCLIP_TIME 2.0f
void player_start_noclip(Player *p);/* Contact or bullet damage from something at from_y; ignored while invincible or dead. */
void player_hurt(Player *p, int damage, float from_y);
#define PLAYER_FREEZE_TIME 6.0f    /* MN9HitController_Player.FreezeTime */
#define PLAYER_FREEZE_GACHA_MAX 45 /* MN9PlayerController.FreezeGachaMax */
#define PLAYER_FREEZE_MASH_ONLY FLT_MAX /* Gm17 EncroachingOn omits RemoveTime */
void player_freeze(Player *p, float seconds);
void player_hurt_combat(Player *p, int damage, float from_y);
/* With the hit's height: the Mic tackle's TackleBottom also guards against hits from below its centre. */
void player_hurt_combat_at(Player *p, int damage, float from_y, float from_z);
/* MN9PlayerPawn.HealDamage: health up to the maximum and the heal effect (PEV_HEAL), even at full health. Never takes
   away boost. */
void player_heal(Player *p, int amount);
/* Placed 1-Up: refill to the recovery cap, respecting the current health-stock rules. */
void player_refill_health(Player *p);
/* ACXEL_RECOVERY / _PATCH: boost (+PLAYER_XEL_BOOST / +100%) instead of the health stocks; PEV_XEL_READY when it
   crosses into a higher tier. */
void player_give_xel(Player *p, int type);
/* StartResorptionEffect(type, seconds) for ACXEL_POWER..ACXEL_ARMOR (pickup items: ItemToGive1). */
void player_give_acxel(Player *p, int type, float seconds);
#define PLAYER_DEATH_TIME 3.7f
static inline float player_death_fade(const Player *p) {
    const int scripted = p->death_fade_duration > 0.0f;
    const float black = scripted ? p->death_black_hold : 0.6f;
    const float duration = scripted ? p->death_fade_duration : 0.7f;
    const float start = scripted ? black + duration : 1.3f;
    if (p->dead_time <= 0.0f || p->dead_time >= start) return 0.0f;
    if (p->dead_time <= black) return 1.0f;
    const float progress = (start - p->dead_time) / duration;
    return progress * progress * (3.0f - 2.0f * progress);
}
int player_shot_damage(const Shot *shot);
void player_shot_impact(Player *p, int shot, float y, float z);
void player_add_event(Player *p, int type, float y, float z, float plane_x);
/* PlayerDemo / DemoObstructDestroy: discard shells without triggering their impact behavior. */
void player_clear_projectiles(Player *p);
/* A buster shot hit something other than a wall (an enemy): it ends with the hit effect. */
void player_shot_hit(Player *p, int shot);
/* Collision box on the plane: y0, z0, y1, z1. */
void player_box(const Player *p, float box[4]);
int player_vulnerable(const Player *p);
void player_kill(Player *player, float plane_x);
/* False while blinking after a hit or after falling out of the stage. */
int player_visible(const Player *p);
/* Apply Ray's facing to a freshly sampled component-space pose; player_pose already does this. */
void player_mirror_pose(const Player *p, const Character *c, float (*skin)[12]);
/* Model matrix (row-vector 4x3) placing the character in the world. */
void player_model(const Player *p, const Level *level, float out[12]);
/* Whether player_model reverses triangle winding, independent of component-space pose mirroring. */
static inline int player_mirrored(const Player *p) {
    return p->ladder < 0 && p->facing < 0 && !(p->character == PLAYER_RAY && p->ray_pose_mirror);
}
#define PLAYER_DYNA_RANGE 1200.0f      /* MN9Spw03Pawn.BitDamageDistance */
#define PLAYER_DYNA_ACTIVE_TIME 3.0f   /* MN9Spw03BitPawn.LifeTimeUse */
/* A Dynatron bit `i` at its shot (Beck: MN9Spw03BitPawn's Spw03_Item1, Ray: Shell_Pl03W03ElecBullet's Pl03_Bit1; both
   RotOrigin yaw -16384); 0 = none. */
static inline int player_bit_model(const Player *p, int i, float out[12]) {
    const Shot *s = &p->shots[i];
    if (!s->active || s->kind != SHOT_BIT) return 0;
    const float a = (s->dir < 0 ? 3.14159265f : 0.0f) - 1.5707963f, c = cosf(a), sn = sinf(a);
    const float pitch = s->ray && s->refracted ? s->time * 17.453293f : 0.0f;
    const float cp = cosf(pitch), sp = sinf(pitch);
    const float m[12] = {c * cp, sn * cp, sp, -sn, c, 0, -c * sp, -sn * sp, cp, s->pos[0], s->pos[1], s->pos[2]};
    for (int k = 0; k < 12; k++) out[k] = m[k];
    return 1;
}
/* Pl03Pawn.Tick in W08 stealth: Change_Hide 0.5 on the body; 'alfa' 0 hides Pl03_Muff1/Muff2/Eff1 (group 1).
   Per opacity group, or NULL when opaque. */
static inline const float *player_opacity(const Player *p) {
    static const float STEALTH[4] = {0.5f, 0.0f, 0.5f, 0.5f};
    return p->character == PLAYER_RAY && p->stealth ? STEALTH : 0;
}
/* MN9HangableActor.Tick: a caught hook dips sin(t / 0.5 * pi) * -10 for 0.5 s (Beck hangs from it). */
#define PLAYER_HOOK_RECOIL 0.5f
static inline float player_hook_bob(const Player *p, int volume) {
    if (volume != p->hook_last || p->hook_time >= PLAYER_HOOK_RECOIL) return 0.0f;
    return -10.0f * sinf(p->hook_time / PLAYER_HOOK_RECOIL * 3.14159265f);
}
/* Gm29 hook mesh: actor, component and native rotations are zero; skin it with PLAYER_HOOK_SKIN, then draw it
   translated by player_hook_origin (Location + the component's Translation (64, 0, 8) + the recoil). */
#define PLAYER_HOOK_SKIN {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}
static inline void player_hook_origin(const Player *p, const Level *lv, int volume, float out[3]) {
    out[0] = lv->plane_x + 64.0f;
    out[1] = lv->volumes[volume].box[0];
    out[2] = lv->volumes[volume].box[1] + 8.0f + player_hook_bob(p, volume);
}
static inline int level_has_hooks(const Level *lv) {
    for (uint32_t i = 0; i < lv->volume_count; i++)
        if (lv->volumes[i].type == VOLUME_HANG) return 1;
    return 0;
}
static inline int player_has_event(const Player *p, int type) {
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == type) return 1;
    return 0;
}
/* Weight of the upper-body shot overlay (0 = none). */
float player_shot_weight(const Player *p);
/* Bones the shot overlay replaces: BONE_SHOT, or BONE_ALL for Brandish attacks while standing. */
uint8_t player_shot_bones(const Player *p);
/* Swings Brandish's muffler or Ray's cape (BONE_SCARF) in a pose computed by character_pose. */
void player_scarf_pose(const Player *p, const Character *c, float (*skin)[12]);
/* character_pose for the player's model: the shot overlay when `shot` (gameplay poses) and Call's backpack clip. */
void player_pose(const Player *p, const Character *c, const AnimLayer *from, const AnimLayer *to, float blend, int shot,
                 float (*skin)[12]);
/* Photon material is emissive during horizontal dashes and the downward dive. */
static inline int player_photon(const Player *p) {
    return p->dashing || p->swoop == SWOOP_DIVE || p->photon_time > 0.0f;
}
/* Ray's sections: the claws carry CHAR_FORM(PLAYER_RAY_CLAW_FORM), variation code N's arms CHAR_FORM(N). */
#define PLAYER_RAY_CLAW_FORM 9
#define PLAYER_RAY_HAND_FORM 10
uint32_t player_ray_arms(const Player *p);
int player_ray_drill_returning(const Player *p);  /* Pl03ShotReturn, after the shell has retracted. */
static inline uint32_t player_arm_form(const Player *p) {
    return p->character == PLAYER_RAY ? CHAR_FORM(p->weapon ? p->weapon : PLAYER_RAY_CLAW_FORM) : 0;
}
static inline uint32_t player_body(const Player *p, const Character *c) {
    if (p->character == PLAYER_RAY)
        return character_body(c, p->dashing ? CHAR_BODY_DASH : CHAR_BODY_NORMAL) |
            (character_has_flag(c, CHAR_RAY_ARM_LEFT) ? player_ray_arms(p) : player_arm_form(p));
    if (p->weapon == PLAYER_WEAPON_MIC && !p->dashing && p->swoop != SWOOP_DIVE)
        return character_body(c, p->attack.state ? CHAR_BODY_MIC_TACKLE : CHAR_BODY_MIC);
    return character_body(c, p->swoop == SWOOP_DIVE ? CHAR_BODY_SWOOP : p->dashing ? CHAR_BODY_DASH : CHAR_BODY_NORMAL);
}
#define PLAYER_PHOTON_EMISSION 2.5f


/* Collision queries on the level's plane segments; misses return the sentinels below. */
#define COLLIDE_NO_GROUND -1e30f
#define COLLIDE_NO_CEILING 1e30f
#define COLLIDE_HIT_GROUND(z) ((z) > -1e29f)
#define COLLIDE_HIT_CEILING(z) ((z) < 1e29f)
float collide_down(const CollisionGrid *g, const Level *lv, float y, float z_top, float z_bottom);
float collide_up(const CollisionGrid *g, const Level *lv, float y, float z_bottom, float z_top);
/* collide_up ignoring jump-through boards. */
float collide_up_solid(const CollisionGrid *g, const Level *lv, float y, float z_bottom, float z_top);
/* First wall hit moving along y from y_from to y_to at height z; returns y_to if clear. */
float collide_side(const CollisionGrid *g, const Level *lv, float z, float y_from, float y_to);
/* First segment part inside the height band [z_lo, z_hi] moving along y (any slope); returns y_to if clear. */
float collide_sweep(const CollisionGrid *g, const Level *lv, float z_lo, float z_hi, float y_from, float y_to);
/* 1 if the segment (y0, z0)-(y1, z1) crosses any collision segment, mover or box (a world TraceActors hit). */
int collide_line(const CollisionGrid *g, const Level *lv, float y0, float z0, float y1, float z1);

#endif
