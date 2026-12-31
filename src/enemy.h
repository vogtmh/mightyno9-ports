#ifndef MN9_ENEMY_H
#define MN9_ENEMY_H
/* The Tutorial's enemies, behaving after their original pawn defaults:
   - Zk07 flies after Beck, lines up with him and fires a single bullet after an attack omen;
   - Zk08 patrols its spot, turns at walls, cliffs and MoveDistance, and charges once Beck is in front of it;
   - Zk05 (Dust Boxer) sits in its bin and throws MN9Shell_Zk05Trash bombs that hop after Beck and explode;
   - Zk06 (forced battle 2) flies in carrying an MN9Shell_Zk06Container (ENEMY_BOX), drops it near Beck, then swoops;
    - Zk01 walks behind its shield (or holds position) and fires bursts of MN9Shell_BulletNormal;
    - Zk04 alternates forward/backward floor movement and turns at obstacles;
    - Zk09 moves between mounting surfaces, extends a barrier and fires an aimed laser.
   Buster hits weaken them (HealthMax / WeakenThreshold); a dash into a weakened enemy absorbs it. */
#include "character.h"
#include "level.h"
#include "player.h"

/* ZK02..ZK24: the Military Base's own types (stage package enemies.bin only); ZK17 / ZK18: the Power Plant's, which
   react to its blackouts (Enemies.lights_off); ZK16: the Power Plant's forced battle walker (variant bit 0: ceiling
   type, bit 1: a sleeping decor robot that waits for enemy_wake); ZK25: the Power Plant's hanging gunner (variant bit 0:
   hangs where placed instead of under the ceiling); BS03BIT / BS03BARRIER: Dynatron's bits and its barrier's bits,
   steered by src/boss_bs03.h. */
enum { ENEMY_ZK07, ENEMY_ZK08, ENEMY_ZK05, ENEMY_ZK06, ENEMY_ZK01, ENEMY_BOX, ENEMY_ZK04, ENEMY_ZK09, ENEMY_ZK02,
    ENEMY_ZK03, ENEMY_ZK22, ENEMY_ZK23, ENEMY_ZK24, ENEMY_ZK28, ENEMY_ZK29, ENEMY_ZK30, ENEMY_ZK17, ENEMY_ZK18,
    ENEMY_ZK16, ENEMY_ZK25, ENEMY_BS03BIT, ENEMY_BS03BARRIER, ENEMY_ZK13, ENEMY_ZK14, ENEMY_ZK15, ENEMY_BS16P, ENEMY_BS16C, ENEMY_BS02,
    ENEMY_ZK31, ENEMY_ZK32, ENEMY_ZK32BG, ENEMY_ZK33, ENEMY_ZK10, ENEMY_ZK11, ENEMY_ZK12, ENEMY_ZK27,
    ENEMY_ZK27L, ENEMY_ZK27R, ENEMY_ZK26, ENEMY_ZK26DIV, ENEMY_ZK50, ENEMY_ZK50H, ENEMY_ZK51, ENEMY_ZK52,
    ENEMY_ZK19, ENEMY_ZK20, ENEMY_ZK21, ENEMY_ZK34, ENEMY_GM46, ENEMY_ZK40S, ENEMY_ZK40M, ENEMY_ZK40L,
    ENEMY_ZK36, ENEMY_ZK36SAW, ENEMY_ZK35, ENEMY_ZK43, ENEMY_DRUM, ENEMY_TYPES };
enum { EA_STAY, EA_MOVE, EA_TURN, EA_OMEN, EA_ATTACK, EA_RETURN, EA_DAMAGE, EA_WEAK_START, EA_WEAK, EA_FALL, EA_LAND,
       EA_HERALD, EA_WILD, EA_OVERLAY, EA_TURN_REV, EA_DROP_OMEN, EA_DROP, EA_BRAKE, EA_DEFENSE, EA_MOVE_START,
    EA_BACK, EA_BACK_START, EA_BACK_STOP, EA_BS16_BEFORE_UPPER, EA_BS16_BEFORE_LOWER,
        EA_BS16_CHARGE_BEFORE_UPPER, EA_BS16_CHARGE_BEFORE_LOWER, EA_COUNT };
enum { EST_IDLE, EST_MOVE, EST_TURN, EST_HERALD, EST_WILD, EST_OMEN, EST_ATTACK, EST_RETURN, EST_DAMAGE, EST_WEAK,
    EST_GENERATE, EST_FALL, EST_APPEAR_UP, EST_APPEAR_MOVE, EST_APPEAR_END, EST_DROP, EST_BRAKE, EST_CARRIED,
    EST_MOVE_START, EST_BACK, EST_BACK_START, EST_BACK_STOP, EST_MOVE_STOP, EST_ZK29_CRASH, EST_ZK30_RETREAT,
    EST_ZK14_MOVING_FALL, EST_ZK14_MOVING_LAND, EST_BS16_DYING, EST_ZK14_JUMP };
enum { EEV_HIT, EEV_WEAKEN, EEV_RECOVER, EEV_ABSORB, EEV_EXPLODE, EEV_FIRE, EEV_BULLET_HIT, EEV_BULLET_VANISH,
       EEV_DETECT, EEV_APPEAR, EEV_LID, EEV_TRASH_SPAWN, EEV_TRASH_BOUNCE, EEV_TRASH_EXPLODE, EEV_TRASH_VANISH,
       EEV_XEL_PICKUP, EEV_XEL_VANISH, EEV_BOX_LAND, EEV_BOX_BREAK, EEV_ARM_OPEN, EEV_ARM_CLOSE, EEV_FALL_ATTACK,
    EEV_PROPELLER, EEV_SHIELD, EEV_MOVE_FRONT, EEV_MOVE_BACK, EEV_LASER_READY, EEV_LASER_MOVE,
    EEV_LASER_STICK, EEV_LASER_CHARGE, EEV_LASER_FIRE, EEV_ZK18_OPEN, EEV_ZK18_CLOSE, EEV_ZK18_CHARGE,
    EEV_ZK18_DISCHARGE, EEV_ZK16_MOVE, EEV_ZK16_TURN, EEV_ZK16_LAND, EEV_BS16_SMASH, EEV_BS16_BOUNCE,
    EEV_BS02_LAND, EEV_BS02_JUMP, EEV_ZK13_OPEN, EEV_ZK13_TACKLE, EEV_ZK14_SPOUT, EEV_PILLAR_FREEZE, EEV_PILLAR_END,
    EEV_ZK15_GROW, EEV_ZK15_ARMOR, EEV_ZK31_APPEAR, EEV_ZK31_ATTACK, EEV_ZK31_ATTACK_END, EEV_ZK31_HIDE,
    EEV_ZK32_JUMP, EEV_ZK32_LAND, EEV_ZK32_HEAD, EEV_ZK33_ARMOR, EEV_ZK10_HERALD, EEV_ZK11_JUMP, EEV_ZK11_SHOT,
    EEV_ZK12_TACKLE, EEV_ZK12_JUMP, EEV_ZK12_TURN, EEV_ZK12_BUMP, EEV_ZK12_ROLL, EEV_ZK12_ARMOR,
    EEV_ZK27_MOVE, EEV_ZK27_HERALD, EEV_ZK27_THROW, EEV_ZK27_RETURN, EEV_ZK27_CATCH,
    EEV_ZK26_SEPARATE, EEV_ZK26_READY, EEV_ZK26_COMBINE,
    /* Ray stage: Zk50 swing / head break-off / bounce, Zk51 find / cling / knock back / fall off, Zk52 water out /
       landing / down / bubbles. */
    EEV_ZK50_SWING, EEV_ZK50_BREAK, EEV_ZK50_BOUND, EEV_ZK51_FIND, EEV_ZK51_CLING, EEV_ZK51_KNOCK, EEV_ZK51_RELEASE,
    EEV_ZK52_OUT, EEV_ZK52_LAND, EEV_ZK52_DOWN, EEV_ZK52_BUBBLE, EEV_ZK52_BUBBLE_END,
    /* Mine: Zk19 digs into / out of rock, Zk20 shot herald / shot (pos = its 'Fire'), Zk21 hop / omen / blast. */
    EEV_ZK19_DIG, EEV_ZK19_OUT, EEV_ZK20_HERALD, EEV_ZK20_SHOT, EEV_ZK21_JUMP, EEV_ZK21_OMEN, EEV_ZK21_BOMB,
    /* Prison: Zk34 spots Call (Enemy_Sight), dashes (attack cue), opens / closes its muzzle around a burst. */
    EEV_ZK34_SIGHT, EEV_ZK34_DASH, EEV_ZK34_OPEN, EEV_ZK34_CLOSE,
    /* Colosseum: Gm46 turns into a block (Gm46_metamorphosis), breaks (Gm46_Break), comes back (Gm46_revival). */
    EEV_GM46_BLOCK, EEV_GM46_BREAK, EEV_GM46_REVIVE,
    /* Colosseum: a Zk40 piece turns to home in (MN9Shell_Zk40Piece.StateHoming: zk40_shell_B + TranceSound). */
    EEV_ZK40_HOMING,
    /* Prison: Zk36 Sensor_Detect / Axe_Ready / Axe_Rolling / Axe_Throw, catches its tomahawk (Axe_back), its eye breaks
       (Axe_back), the tomahawk comes back into its body (Hit_Axe + DeathEffect zk36_hit on 'Center') and it falls
       (Hit_Axe), the tomahawk scrapes a wall (bs16_spark at pos). */
    EEV_ZK36_DETECT, EEV_ZK36_READY, EEV_ZK36_ROLLING, EEV_ZK36_THROW, EEV_ZK36_CATCH, EEV_ZK36_BREAK, EEV_ZK36_HIT,
    EEV_ZK36_DEAD, EEV_ZK36_SPARK,
    /* Prison: Zk35 bite_ready / bite, lands (eff_Landingsmoke at its feet), its bomb blows (zk35_Explosion +
       MN9_SE_bomb_Cue at pos), the empty wire rig is gone (no score). */
    EEV_ZK35_READY, EEV_ZK35_BITE, EEV_ZK35_SMOKE, EEV_ZK35_BOMB, EEV_ZK35_GONE,
    /* Military Base: a background Zk22's FrontTypeBullet passes PlayPassSePosX (MN9_ZK22_Shot_Passing_Cue). */
    EEV_ZK22_PASS,
    /* Zk23: StateMove (SoundCue_Move), StateTurn (SoundCue_Slip), the Throw / Tackle clips' arm notify. */
    EEV_ZK23_MOVE, EEV_ZK23_SLIP, EEV_ZK23_ARM,
    EEV_ZK29_CRASH, EEV_ZK30_BREAK, EEV_BS02_ARENA_GROUND, EEV_BS02_ARENA_BOUNCE,
    EEV_BS16_GENERATE, EEV_BS16_APPEAR, EEV_BS16_SWING, EEV_BS16_DIE, EEV_ZK52_FOOTSTEP,
    /* MN9Shell_Zk06Drum: PlaySeLand, CreateExplosion (pos = its effect's). */
    EEV_DRUM_LAND, EEV_DRUM_EXPLODE };
enum { ZK52_EVENT_WIRE_FLOOR = 1 << 8 };  /* Footstep / land / down event level flag. */
/* Zk34's Shell_Zk34SearchLight (Enemy.shell_state): off, searching (orange), found (red). Zk36's two lights too. */
enum { ZK34_LIGHT_OFF, ZK34_LIGHT_SEARCH, ZK34_LIGHT_FOUND };
/* Variant bits of the Kismet-spawned forms (not placed): Zk36_ForceBattle* (EZk36Type ZK36_TypeForceBattle, stages.rs
   placement bit 8) and Zk35_NoContainer (no container to jump out of). */
#define ZK36_FORCE_BATTLE 1
#define ZK35_NO_CONTAINER 1
/* Zk07_CallForceBattle (the Prison's Sanda room): SearchBox (128, 800, 800). */
#define ZK07_FORCE_BATTLE 1
/* !bCanShoot (the challenge archetypes): StateMove flies straight at Beck through walls (bCollideWorld false). Their
   placement carries MoveSpeedMax (param 0), SearchBox Y (param 1) and Z (variant >> 8). */
#define ZK07_NO_SHOOT 2
/* K9's carriers (ENEMY_ZK06 variant): MN9Bs11CallZk34inZk06Pawn / Zk35inZk06Pawn; their freight's SetType BossBattle. */
#define ZK06_BS11_CARRIER 2
/* Zk06_Normal_Drum (CarryType Zk06_CarryTypeDrum, stages.rs placement bit 10): brings an MN9Shell_Zk06Drum (ENEMY_DRUM)
   on 'Dram' that bounces, rolls on and explodes. */
#define ZK06_DRUM 4
/* Zk11 placement variant (stages.rs bits 8 up): ZK11_GimmickType rains RainFireShotNum shells (0: the class's 4) and
   rests StayTime tenths of a second (0: its type's); the Challenge 20 archetypes rain over 1200 and look 700 up. */
#define ZK11_GIMMICK 1
#define ZK11_SHELLS(variant) (((variant) >> 1) & 7)
#define ZK11_STAY_TENTHS(variant) (((variant) >> 4) & 31)
#define ZK11_WIDE_RAIN (1 << 9)
#define ZK11_HIGH_SEARCH (1 << 10)
#define ZK34_BOSS_BATTLE 4
#define ZK35_BOSS_BATTLE 2
/* ENEMY_BOX variants for K9's wooden crates (0 is the normal Kismet-handled crate). */
enum { BS11_CRATE_ZK34 = 1, BS11_CRATE_ZK35 };
/* Zk24 placement variant (enemies.bin flags bits 8..9): TypeRagdoll sleeps; bWeakenStart stays absorbable. */
#define ZK24_RAGDOLL_START 1
#define ZK24_WEAKEN_START 2

/* MN9EnemyPawn.StateForceBattle: hidden, no hit and no physics for Sleep(1) after StartAppear. */
#define ENEMY_APPEAR_TIME 1.0f

#define ENEMY_MAX 128  /* Power Plant places 81 + its forced battles + Dynatron's 8 bits; shot hit masks are two
                          64-bit words */
#define ENEMY_MAX_BULLETS 24
#define ENEMY_MAX_TRASH 8
#define ENEMY_MAX_XELS 8

/* ArchetypedPickupXel: Stock (Zk07/Zk08/Zk04/Zk02/Zk03/Zk24), Power (Zk05/Zk01/Zk23), Defense (Zk06/Zk30/Zk18),
   Speed (Zk09/Zk22/Zk28/Zk17). */
enum { XEL_STOCK, XEL_POWER, XEL_DEFENSE, XEL_SPEED, XEL_KINDS };
/* Zk33's armour (MN9Zk33ArmorPawn, PickupXel_Defense) drops its own Xel: EnemyXel.type carries this. */
#define ENEMY_XEL_ZK33_ARMOR ENEMY_TYPES
static inline int enemy_xel_kind(int type) {
    return type == ENEMY_ZK05 || type == ENEMY_ZK01 || type == ENEMY_ZK23 || type == ENEMY_ZK25 || type == ENEMY_ZK13 ||
           type == ENEMY_BS16P || type == ENEMY_BS16C || type == ENEMY_BS02 || type == ENEMY_ZK33 ||
           type == ENEMY_ZK50 || type == ENEMY_ZK50H || type == ENEMY_ZK19 || type == ENEMY_ZK20 ||
           type == ENEMY_ZK40M ? XEL_POWER : type == ENEMY_ZK40L ? XEL_DEFENSE :
           type == ENEMY_ZK06 || type == ENEMY_ZK30 || type == ENEMY_ZK18 || type == ENEMY_BS03BARRIER ||
           type == ENEMY_XEL_ZK33_ARMOR || type == ENEMY_ZK11 || type == ENEMY_ZK21 || type == ENEMY_ZK34 ||
           type == ENEMY_ZK35 ? XEL_DEFENSE :
           type == ENEMY_ZK09 || type == ENEMY_ZK22 || type == ENEMY_ZK28 || type == ENEMY_ZK17 || type == ENEMY_ZK15 ||
           type == ENEMY_ZK31 || type == ENEMY_ZK12 || type == ENEMY_ZK51 ? XEL_SPEED : XEL_STOCK;
}

/* Before GPU upload: repair old Zk07 exports that used a shading mask as opacity.
    Textures are backed by the character's owned, writable blob. Other types are unchanged. */
void enemy_prepare_materials(Character *c, int type);

typedef struct {
    int type, alive, active, state, resume, facing, health, grounded, anim;
    float y, z;            /* collision cylinder centre on the plane */
    float vy, vz, yaw, bob;
    float state_time, cooldown, flash, weak_time;
    float spawn_y, spawn_z;
    int spawn_facing;
    int spawned;           /* by a Kismet ActorFactory: gone after a restart */
    int may_rest;          /* spawned, but its battle is behind Beck: sleeps out of range like a placed enemy */
    int hold;              /* bStartAction false: stays, takes no damage */
    int announce;          /* EEV_APPEAR still to report */
    float appear;          /* ForceBattle appear time left */
    int weak;              /* HitController.bWeaken (Zk05 keeps acting while weakened: no StateWeaken) */
    int check_turn;        /* Zk05 bCheckTurn */
    int wild;              /* Zk08 bWild: never cleared once set */
    int trash;             /* Zk05: trash held at the 'Fire' socket, or -1 */
    int settled;           /* Zk05 AdjustSet done */
    float x;               /* depth off the plane (Zk06 flying in from the camera side) */
    float ay, az, speed_max;  /* Zk06 flight: Acceleration and SetMoveSpeed */
    int carry;             /* Zk06: its container (ENEMY_BOX index), -1 none; box: its carrier, -1 once dropped */
    int phase;             /* step within a state's latent code */
    int attack_collision;
    float wait;            /* latent Sleep left */
    int force_stop;        /* Zk06 bForceStopAttacking */
    float base_y, base_z;  /* Zk06 BaseLocation; Zk01 BaseLocation (y) */
    float attack_z;        /* Zk06 AttackTargetLocation.Z */
    float target_y;        /* Zk06 PlLocation.Y (AttackAlert) */
    float spin;            /* Zk06 AppearMoveTurnDegree */
    float app_from[3], arc[3];  /* Zk06 AppearMove start point and arc direction (x, y, z) */
    float sound_time;      /* Zk06 propeller sound timer */
    int propeller;         /* Zk06 ProppellerState */
    int shots;             /* Zk01 ProjectileCount */
    int start_move;        /* Zk01 bAllowedToStartMove */
    int dont_move;
    int parallel_flight;
    int mount_under, barrier, attached;
    float aim, laser_length;
    float roll, roll_speed;  /* Zk28 SkelControlTire.WheelRoll / MoveSpeedTire, degrees */
    float ragdoll;           /* Zk24 PhysicsWeight: 1 = lying in pieces (StateSleep), back to 0 over WakeUpTime */
    float laser_from[3], laser_to[3], barrier_from[3], barrier_to[3];
    int shield_hit;        /* Zk01 ShieldWasHitOnce */
    float shield_y, shield_z;  /* Zk01 'Shield' socket this frame */
    int damage_dir;        /* Zk01 DamageDirection (+1 from +Y) */
    int no_weak_state;     /* bCanGotoStateWeaken cleared (Zk06 after a drop) */
    float anim_rate;       /* playback rate of the 'to' layer (AnimNode Rate) */
    int variant;           /* stage placement flags bits 8+ (Zk02 spot / size, Zk03 set type, Zk22 weapon, Zk24 sleep) */
    float param[2];        /* stage placement parameters (Zk03 speed / distance, Zk22 waits) */
    int death_health;      /* dies at or below this health: HealthMax minus the archetype's lower Health (challenges) */
    float up_y, up_z;      /* Zk02: the direction it grows out of its surface */
    float freeze, freeze_tick;  /* Cryosphere bad status: time left, next FreezeDmage */
    float spawn_x;         /* placed off the plane (depth): background scenery, see story */
    int story;             /* background pawn: 1 stays out of play (StateStay), 2 StateFreezeStory (bStory) */
    int light_area;        /* Zk17 / Zk18 AreaId: the MN9MapLightsVolume it touches (0 if none) */
    /* Zk17: NowAngle / BaseAngle (degrees) on its circle around base_y / base_z, MoveSpeed, bIsStop, bIsAttack. */
    float angle, base_angle, move_speed;
    int stopping, attack_ready;
    int braked;            /* Zk17 bIsStop: once set by the first stop it is never cleared again */
    /* Zk17's MN9Shell_Zk17Electrification / Zk18's MN9Shell_Zk18ElectroMarble at 'Fire': DrawScale, state (SHELL_*)
       and latent Sleep left; Zk17 attack_sign: AttackSignEffect time left. */
    float shell_scale, shell_time, attack_sign;
    int shell_state;
    float drop_through;    /* Zk16 spawned inside an MN9PlayerOnlyVolume: floors above this height are ignored (0: none) */
    float area[4];         /* Zk15: its water volume (y0, z0, y1, z1); Bs16: lowest / highest centre z, puck ceiling,
                              partner's y */
    AnimLayer from, to, overlay;
    float blend;
    int armor;             /* Zk15: MN9Zk15Armor CurrentLevel (0 crushed .. 5) */
    float charge, cool;    /* Bs16: charge smash (DurationChargeTime) / cool time (DurationCoolTime) left */
    int allow_charge;      /* Bs16 bIsAllowCharge */
    int bs16_pending;      /* WeakenAccumulationDamage, separate from committed health */
    float bs16_heal;       /* time to the next HealWeakenDamage tick */
    float bs16_contact_grace;  /* post-resorption WeakenExtent: suppress this boss's body damage */
    int bs16_allow_smash, bs16_smash_attempted, bs16_center_jet;
    float armor_scale;     /* its ArmorEffect scale (EffectScaleList, growing / declining) */
    float alpha;           /* Zk31 'alfa' (0 unseen .. 1 visible) */
    int head;              /* Zk32: MN9Zk32Head mesh 1..4 on its neck, 0 once broken off */
    /* The broken-off MN9Zk32Head (StateBreakOff, then StateDisappear): mesh head_debris 1..4 for head_time, its world
       transform at the break (head_world), tumble pivot, flight offset / velocity, tumble axes (1 pitch, 2 yaw, 4 roll)
       and angle. */
    int head_debris, head_axes;
    float head_time, head_angle, head_world[12], head_pivot[3], head_offset[3], head_vel[3];
    int satellites[2];
    /* MN9AIPawn.StateBlow (SetBlowStop): blown away by the Mic tackle, spinning (blow_angle, degrees) with its
       MN9Shell_Spw04Blowed hitting the other enemies once each (blow_hits) for blow_damage until BlowLifeSpan or
       a wall. blow_lr: BlowLR, blow_dir: the tackle's AttackDir (1 = straight down). */
    int blown, blow_lr, blow_dir, blow_damage;
    float blow_time, blow_angle;
    uint64_t blow_hits[2];
    /* Zk23: carries its Gm26_TypeZk23 (bContainer; zk23_container.h owns the crate, index crate or -1), Beck rides it
       (AttachGrandChild), ThrowContainer requested this frame, ProjDashOmenEffect on. */
    int container, crate, rider, throw_crate, dash;
} Enemy;

static inline int enemy_zk27_shield(int type) { return type == ENEMY_ZK27L || type == ENEMY_ZK27R; }

/* SHELL_LOW: Zk17 StateAttack / Zk18 StateScaleUpStay, at MinScale; SHELL_DELETE: shrinking away. */
enum { SHELL_NONE, SHELL_STAY, SHELL_SCALE_DOWN, SHELL_LOW, SHELL_SCALE_UP, SHELL_DELETE };

/* MN9Shell_Zk05Trash: held, flying (StateMove) or just landed (StateLand). */
enum { TRASH_HELD, TRASH_MOVE, TRASH_LAND };

typedef struct {
    int active, state, owner, move_vec, hit_world;
    float pos[3], vy, vz, normal[2];  /* normal: HitWorldNormal (y, z) */
    float time;                       /* since StartMove: explodes at ExplosionTime */
} EnemyTrash;

enum { BULLET_FX_NORMAL, BULLET_FX_BS05_MISSILE, BULLET_FX_BS05_GATLING, BULLET_FX_BS05_GUN, BULLET_FX_ZK17,
       BULLET_FX_ZK18, BULLET_FX_BS16, BULLET_FX_BS02, BULLET_FX_ZK11, BULLET_FX_ZK12_BOMB, BULLET_FX_ZK12_PILLAR,
       BULLET_FX_BS08, BULLET_FX_BS08_MAD, /* bs08_shell / bs08_shell_conf: harpoons turned along their flight */
    BULLET_FX_BS15, BULLET_FX_BS15_MISSILE,
    BULLET_FX_ZK20,  /* MN9Shell_Zk20Stone: zk20_StoneBall, zk20_StoneBreak when it breaks */
    BULLET_FX_ZK40,  /* MN9Shell_Zk40Piece: zk40_shell_A, zk40_shell_B once it homes in */
    BULLET_FX_MISSILE,  /* Zk03's ZK03_BulletMissile: eff_Missile, eff_Explosion + bomb when it ends */
    BULLET_FX_ZK30,
    BULLET_FX_BS02_STAY, BULLET_FX_BS02_BOUND, BULLET_FX_BS02_BARRAGE,
    BULLET_FX_BS06_SWEEP,
    BULLET_FX_COUNT };

static inline int enemy_bs02_arena_bullet(int kind) {
    return kind >= BULLET_FX_BS02_STAY && kind <= BULLET_FX_BS02_BARRAGE;
}

enum { ZK30_MISSILE_DROP, ZK30_MISSILE_RISE, ZK30_MISSILE_HANG, ZK30_MISSILE_HOME, ZK30_MISSILE_BLAST };

typedef struct {
    int active, dir, fx_kind;
    float pos[3], speed, life, accel;
    int angled;            /* moves along (vy, vz) instead of dir: fans, aimed shots, missiles */
    int shield_refracted;  /* MN9Shell_BulletNormal: flies away with HitAttack removed */
    float vy, vz;
    float homing_delay, homing;  /* missiles: seconds until they steer, turn rate (rad/s) towards Beck */
    int damage;            /* 0: BULLET_DAMAGE */
    float radius;          /* 0: BULLET_RADIUS */
    int breakable;         /* bIsBreakable: Beck's shots destroy it */
    /* MN9Shell_Zk18ElectroBullet: flies straight until it meets a surface, then crawls along it (normal: the
       surface's outward normal (y, z), 0 while flying). */
    int crawl;
    float normal[2];
    /* MN9Shell_Bs16Ball: reflects off the level and below ceiling (its CheckHitCeil height) instead of breaking,
       and keeps going after hitting Beck. */
    int bounce;
    int bs16_charge_reflections;  /* charged wall reflections left (zero: normal puck) */
    int bs16_touching_player;     /* the charge timer resets on contact, not every frame of overlap */
    float bs16_spin;              /* the puck's speed-dependent actor rotation */
    float ceiling;
    float freeze;          /* MN9Shell_Bs02FrozenShot / freeze breath: a hit freezes Beck this long */
    float confuse;         /* HE_Mad status duration on a successful hit */
    float gravity;         /* lobbed shells (MN9Shell_Bs02FrozenShot): vz loses this per second */
    float bs02_fall_delay, bs02_world_delay, bs02_floor;
    int bs02_grounded, bs02_bounces;
    float charge_timer;    /* the Bs16 puck's NotifyAllowCharge timer */
    int health_checked;    /* the pair's CheckHealth has fired */
    float delay;           /* Zk11 rain fireball: waits unseen (RainFireBallExParam.WaitTimer) */
    int pillar;            /* MN9Shell_Zk12Bomb: a fire pillar where it lands */
    int persist;           /* MN9Shell_Zk12FirePillar: stays (and burns) after touching Beck */
    /* MN9Shell_Gm35Bullet: steered along its path by the stage (capitol.h); 2 = burst now. */
    int reflect;
    float limit[2];
    int depth_leg, depth_fire_pending;
    float vx, waypoint[3], depth_direction[3];
    int pass_sound;        /* MN9Zk22FrontBullet: EEV_ZK22_PASS once it reaches PlayPassSePosX before the plane */
    /* MN9Shell_Zk40Piece: ZK40_PIECE_SHOOT / _STOP / _HOMING (0: an ordinary bullet), time in that state and
       StateHoming's AccelRate. */
    int piece, piece_parent;
    float piece_time, piece_accel;
    int missile_owner, missile_phase;
    float missile_left, missile_sample, missile_heading, missile_target;
    unsigned bat_volley, bat_shot_bit;  /* Battalion's flat shots: report results before this slot is recycled. */
} EnemyBullet;

static inline int enemy_zk30_missile_visible(const EnemyBullet *b) {
    return b->active && b->fx_kind == BULLET_FX_ZK30 && b->missile_phase != ZK30_MISSILE_BLAST;
}

enum { ZK40_PIECE_NONE, ZK40_PIECE_SHOOT, ZK40_PIECE_STOP, ZK40_PIECE_HOMING };

static inline int enemy_is_zk40(int type) { return type >= ENEMY_ZK40S && type <= ENEMY_ZK40L; }

/* MN9Shell_Zk36Tomahawk (an ENEMY_ZK36SAW, Enemy.phase): attached to its Zk36's 'Saw' (StateStay), flying out
   (StateMove), braking (StateStop), the pause before it returns (StateReturnStay), coming back (StateReturn), stopped by
   a wall (StateHitWall), stuck in its dying owner (HitTomahawk). */
enum { ZK36SAW_STAY, ZK36SAW_MOVE, ZK36SAW_STOP, ZK36SAW_RETURN_STAY, ZK36SAW_RETURN, ZK36SAW_HIT_WALL, ZK36SAW_STUCK };
static inline int enemy_zk36_saw_out(const Enemy *e) {
    return e->type == ENEMY_ZK36SAW && e->alive && e->phase != ZK36SAW_STAY && e->phase != ZK36SAW_STUCK;
}

#define ENEMY_MAX_PILLARS 4
typedef struct {
    int active;
    float y, ground, t;  /* t: since StateAppear */
} EnemyPillar;

/* MN9PickupXel dropped by an absorbed enemy (DropXel): flies to Beck, GiveTo on touch. */
typedef struct {
    int active, type;  /* type: the enemy type it came from (its ArchetypedPickupXel) */
    float pos[3], speed, life;
    int grade;   /* the absorb's resorption grade (RecoveryResorptionWeaponEnergy) */
    float rate;  /* the absorbing tackle's RecoveryRate */
} EnemyXel;

typedef struct {
    int type, enemy, bullet;  /* bullet: index into bullets, or into trash for EEV_TRASH_*, xels for EEV_XEL_* */
    float pos[3];
    int level;  /* EEV_ABSORB: TimerLevel (0 = 100% .. 9 = 10%); EEV_ZK52_FOOTSTEP: foot cue number (1..4). */
    int bullet_kind;  /* EEV_BULLET_HIT / VANISH: the slot may be reused before effects run */
    float path[2];    /* incoming direction for the Bs16 puck's impact side and spark rotation */
} EnemyEvent;

static inline int enemy_is_bs16(int type) { return type == ENEMY_BS16P || type == ENEMY_BS16C; }

static inline int enemy_weakened(const Enemy *e) { return e->weak || e->state == EST_WEAK; }

/* An enemy Kismet counts (SeqEvent_Death): everything but the container, Dynatron's bits and Cryosphere's cameo. */
static inline int enemy_counts(const Enemy *e) {
    return e->type != ENEMY_BOX && e->type != ENEMY_DRUM && e->type != ENEMY_BS03BIT && e->type != ENEMY_BS03BARRIER && e->type != ENEMY_BS02 &&
           e->type != ENEMY_GM46 && e->type != ENEMY_ZK36SAW && e->type != ENEMY_ZK35 &&
           !enemy_zk27_shield(e->type) && e->type != ENEMY_ZK26DIV && !(e->type == ENEMY_ZK50 && (e->variant & 7) >= 4);
}

/* MN9EnemyPawn / MN9Zk07Pawn StateWeaken.BeginState: ChangeEyePattern(1) (crossed eyes); Zk05 has no StateWeaken.
   MN9Zk17Pawn.StateStay.BeginState: ChangeEyePattern(7) (asleep). */
static inline int enemy_eye_pattern(const Enemy *e) {
    if (e->type == ENEMY_ZK17 && e->state == EST_IDLE) return 7;
    if (e->type == ENEMY_ZK36) {
        if (e->state == EST_DAMAGE) return 1;     /* StateDamage.BeginState, dizzy */
        if (e->state == EST_BACK_STOP) return 2;  /* StateCatchTomahawk, eye broken */
    }
    return e->state == EST_WEAK ? 1 : 0;
}
static inline float enemy_eye_v(const Enemy *e) {
    /* Zk36's Eye material uses four atlas rows; the other enemy eyes use eight. */
    const float row = e->type == ENEMY_ZK36 ? 0.25f : 0.125f;
    return -row * (float)enemy_eye_pattern(e);
}

/* Sewer Zk50 BackGround A/B/C idle without participating in combat. */
static inline int enemy_zk50_background(const Enemy *e) {
    const int kind = e->variant & 7;
    return e->type == ENEMY_ZK50 && kind >= 4 && kind <= 6;
}

/* Sections to draw: Zk33's armour until it breaks, a Zk32's head (CHAR_FORM 1..4). */
static inline uint32_t enemy_body(const Enemy *e) {
    if (e->type == ENEMY_BS02) return CHAR_BODY_NORMAL | CHAR_FORM(e->facing < 0 ? 2 : 1);  /* SetArmMesh */
    if (e->type == ENEMY_ZK33) return CHAR_BODY_NORMAL | (e->armor ? 0u : (uint32_t)CHAR_WEAPON_HIDDEN);
    if (e->type == ENEMY_ZK32 || e->type == ENEMY_ZK32BG)
        return CHAR_BODY_NORMAL | CHAR_FORM(e->head ? e->head : e->head_debris);
    /* Zk10: its FlameType bars (bits 24..27) with DisplayFlameBarCount segments (28..31), see CHAR_SEGMENT. */
    if (e->type == ENEMY_ZK10) return CHAR_BODY_NORMAL | (uint32_t)(e->variant & 15) << 24 | (uint32_t)(e->shots & 15) << 28;
    if (e->type == ENEMY_ZK12) return CHAR_BODY_NORMAL | (e->armor ? 0u : (uint32_t)CHAR_WEAPON_HIDDEN);
    if (e->type == ENEMY_ZK50) return CHAR_BODY_NORMAL | CHAR_FORM(enemy_zk50_background(e) ? 2 : 1);
    if (e->type == ENEMY_ZK52) return CHAR_BODY_NORMAL | CHAR_FORM(e->head);  /* InitLeg: LegMesh 1..4 */
    /* Zk35: its MN9Shell_Zk35Bomb body (head 1) until it blows. */
    if (e->type == ENEMY_ZK35) return CHAR_BODY_NORMAL | (e->head ? 0u : (uint32_t)CHAR_WEAPON_HIDDEN);
    return CHAR_BODY_NORMAL;
}

/* Zk31 is drawn only once it fades in ('alfa'). */
static inline int enemy_drawn(const Enemy *e) {
    return (e->type != ENEMY_ZK31 || e->alpha >= 0.5f) && !(e->type == ENEMY_ZK12 && e->state == EST_GENERATE) &&
           !(e->type == ENEMY_ZK52 && (e->state == EST_GENERATE || e->state == EST_HERALD)) &&
           !(e->type == ENEMY_GM46 && e->state != EST_IDLE && e->state != EST_DAMAGE);  /* its block is a mover */
}

/* MN9EnemyPawn.GetResorptionTimerLevel: Clamp((ResorptionGradeTimer - (0.75 - 0.25)) / 0.25, 0, 9). */
static inline int enemy_resorption_level(float weak_time) {
    const int level = (int)((weak_time - 0.5f) / 0.25f);
    return level < 0 ? 0 : level > 9 ? 9 : level;
}

/* CalcResorptionBonus with ResorptionGradeLevel {0, 3, 9}: grade 0 (great), 1 (good) or 2 (no grade sound). */
static inline int enemy_resorption_grade(int level) { return level <= 0 ? 0 : level <= 3 ? 1 : 2; }

typedef struct {
    const Character *models[ENEMY_TYPES];
    int clips[ENEMY_TYPES][EA_COUNT];
    int propellers[3];  /* Zk07 rotor / lamp overlay per ChangeProppellerAnimActionState, -1 if missing */
    int zk06_propellers[2];  /* Zk06 ProppellerState 0 / 1 */
    int zk09_under[EA_COUNT];
    int take[3];        /* Zk06 carrying variants of EA_STAY, EA_MOVE, EA_TURN (TakeStay / TakeMove / TakeTurn1) */
    int take_turn_rev, take_move_start;
    int take_drum[2];   /* EA_DROP_OMEN / EA_DROP with a drum (OpenHerald_Drum / Open_Drum) */
    int zk33_purge[EA_COUNT];  /* MN9Zk33Pawn.SwapAnim: its clips without the armour (-1: unchanged) */
    int zk35_bomb[EA_COUNT];   /* Zk35_Bomb_AnimTree: the bomb body's clip (overlay) for each of the pawn's */
    int zk51_clinging;         /* MN9Zk51Manager.StickCount: Zk51 stuck on Beck (the HelpMessageBitAdhesion pop-up) */
    int bs16_aimed_charge;     /* above Normal a charged Bs16 return aims at Beck instead of using a fixed slope */
    Enemy e[ENEMY_MAX];
    int count, layout_unloaded;
    int hold_fire;         /* a scripted area change holds Beck: shots vanish and nobody fires; enemies keep moving */
    EnemyBullet bullets[ENEMY_MAX_BULLETS];
    unsigned bat_volley, bat_passed, bat_touched;
    EnemyTrash trash[ENEMY_MAX_TRASH];
    EnemyXel xels[ENEMY_MAX_XELS];
    /* MN9Gm17WaterPillarPawn (Zk14's spout): water column, frozen, then six ice blocks the stage spawns as crates
       (ice_requests: y, ground; taken by water_works.h). */
    EnemyPillar pillars[ENEMY_MAX_PILLARS];
    float ice_requests[ENEMY_MAX_PILLARS][2];
    int ice_request_count;
    EnemyEvent events[32];
    int event_count;
    unsigned score;
    unsigned rng;
    float plane_x;
    unsigned lights_off;  /* MN9MapInfo_04: bit a set while light area a is out (CheckIsLightsOnId false) */
} Enemies;

/* models: the zk07 / zk08 / zk05 / zk06 / zk01 / container characters (any may be NULL: those enemies are skipped).
   Zk05 placements come from its file's MN9N tail (tools/export_enemies.py), Zk07 / Zk08 from the level. */
void enemies_init(Enemies *s, const Level *lv, const Character *const models[ENEMY_TYPES]);
/* Another stage (stage package enemies.bin): placements by type name, facing and flags (1 = bDontMove); the
   Tutorial's placement tails in the model files are ignored. */
typedef struct {
    char type[8];
    float pos[3];
    int32_t facing;
    uint32_t flags;
    float param[2];
    int32_t health;  /* the archetype's Health override (enemies.bin v3, MNCW v3); 0: the class default */
} EnemyPlacement;
void enemies_init_stage(Enemies *s, const Level *lv, const Character *const models[ENEMY_TYPES],
                        const EnemyPlacement *placed, int count);
/* Ray's City (enemies_ray.bin, Map10_Ray_Enemy_*): her streams hold every placement, so the level's Zk07 / Zk08 are
   left out as well as the placement tails. */
void enemies_init_layout(Enemies *s, const Level *lv, const Character *const models[ENEMY_TYPES],
                         const EnemyPlacement *placed, int count);
/* ENEMY_* of a type name ("zk01", up to 8 characters), -1 if unknown. */
int enemy_type_named(const char *name);
/* Everyone back at their spot with full health (Beck restarted at a checkpoint); spawned enemies are removed. */
void enemies_reset(Enemies *s);
/* Unstream the stage enemies and their projectiles without kills or changes to placements. */
void enemies_unload_layout(Enemies *s);
/* MN9SeqAct_ActorFactoryForceBattle: an enemy at a spawn point (collision centre), appearing over
   ENEMY_APPEAR_TIME. Returns its index, or -1. */
int enemies_spawn(Enemies *s, int type, float y, float z, int facing, int hold);
/* enemies_spawn with an archetype's variant bits and params (as stages.rs packs them for placed enemies). */
int enemies_spawn_variant(Enemies *s, int type, float y, float z, int facing, int variant, float p0, float p1);
/* An archetype's Health below the class HealthMax (EnemyPlacement.health, 0: none): it dies after that much damage,
   weakening as usual. */
void enemy_override_health(Enemies *s, int i, int health);
#define ZK10_FIXED (1 << 10)  /* Zk10 variant: bAttackRotation false */
/* SeqAct_ActorFactory: no appear effect. A Zk06 is spawned with its container attached to 'Box' (e->carry) and
   starts with StateAppearUp from Beck's side of the screen. */
int enemies_spawn_plain(Enemies *s, int type, float y, float z, int facing, const Player *p);
/* MN9Zk21Rock.CreateEnemy: count (1..3) Zk21 jump out of a rock broken at (y, z). */
void enemies_zk21_rock(Enemies *s, float y, float z, int count, const Player *p);
/* MN9Zk35Container.PlayDying: its Zk35_EnemyInContainer jumps out of the container broken at (y, z) (its Location);
   returns the Zk35's index or -1. */
int enemies_zk35_container(Enemies *s, float y, float z, const Player *p);
/* K9's CreateFriend: a MN9Bs11CallZk06PawnBase carrier at (y, z) bringing a Zk34 (Zk34_BossBattle) or Zk35
   (Zk35_BossBattle); returns the carrier's index or -1. */
int enemies_bs11_call(Enemies *s, int zk35, float y, float z, const Player *p);
/* K9's bite: the Zk34 / Zk35 (not carried) inside box nearest to y (its distance in *distance), -1 none. */
int enemies_bs11_target(const Enemies *s, const CollisionGrid *grid, const Level *level,
                        const float head[3], const float reach[3], float *distance_sq);
/* MN9Zk34Pawn / MN9Zk35Pawn StatePreyDeath: eaten, gone without explosion, score or Xel. */
void enemies_bs11_eat(Enemies *s, int i);
void enemies_bs11_despawn(Enemies *s);
/* MN9Shell_Bs11Shield touches: a carrier dies, a Zk35 meeting a shield other than the mouth (prey_shield) blows up. */
void enemies_bs11_shields(Enemies *s, const float (*shields)[4], int count, int prey_shield);
/* Moves the enemies and resolves shots, bullets and contact with the player. */
void enemies_update(Enemies *s, Player *p, const Level *lv, const CollisionGrid *grid, float dt);
/* A boss's projectile in the shared bullet pool (EEV_FIRE with enemy -1); damage 0 = the bullet default. */
int enemies_fire(Enemies *s, float y, float z, float vy, float vz, float life, float homing_delay, float homing,
                 int damage);
/* Cryosphere arena only; kind is Stay, Bound or FreezeBarrage. */
int enemies_fire_bs02(Enemies *s, int kind, const float at[3], float vy, float vz, float freeze, const float arena[4]);
/* A shell the stage steers (EnemyBullet.reflect), unseen for delay seconds. */
int enemies_fire_reflect(Enemies *s, float y, float z, float vy, float vz, float delay, float life, int damage);
int enemies_fire_depth(Enemies *s, const float from[3], const float waypoint[3], const float target[3],
                       float speed, int damage);
/* StartWeaken for enemy i. */
void enemy_weaken(Enemies *s, int i);
float enemy_head_opacity(const Enemy *e);
/* TakeDamage from an HG_Player shell that is not Beck's (an ally's); ice: HE_Ice's freeze. */
void enemy_damage(Enemies *s, int i, int damage, int dir, int ice);
/* bPhotonOn on a sleeping Zk16 decor robot (StateWaitWake): it wakes PhotonWakeTimeMax later. */
void enemy_wake(Enemies *s, int i);
/* SeqAct_Destroy: gone without an explosion, score or death event. */
void enemy_explode(Enemies *s, int i);
void enemy_remove(Enemies *s, int i);
void enemies_bs16_appear(Enemies *s, const float note[2]);
/* BoostEffect socket indices: the center thrust is independent of the two smash groups. */
enum { BS16_JET_CENTER = 1u, BS16_JET_UPPER = (1u << 1) | (1u << 4) | (1u << 6),
       BS16_JET_LOWER = (1u << 2) | (1u << 3) | (1u << 5) };
unsigned enemy_bs16_jet_mask(const Enemy *e);
/* Zk23 i's container is gone (thrown or broken): MN9Zk23Pawn.Detach / ContainerDetach. */
void enemy_zk23_detach(Enemies *s, int i);
void enemy_model(const Enemies *s, const Enemy *e, float out[12]);
void enemy_collision_box(const Enemy *enemy, float out[4]);
/* enemy_model is a mirror (reversed triangle winding), from the AnimNodeMirror on CurrentYawLR: Zk05 facing -Y, Zk07
   once its turn passes facing the camera. */
static inline int enemy_mirrored(const Enemy *e) {
    return (e->type == ENEMY_ZK05 && e->facing < 0) || (e->type == ENEMY_ZK07 && e->yaw > 1.5707963f) ||
           (e->type == ENEMY_ZK06 && e->yaw > 1.5707963f && e->state != EST_APPEAR_UP &&
            e->state != EST_APPEAR_MOVE && e->state != EST_APPEAR_END) ||
                     ((e->type == ENEMY_ZK01 || e->type == ENEMY_ZK04 || e->type == ENEMY_ZK09 || e->type == ENEMY_ZK28 ||
                         e->type == ENEMY_ZK29 || e->type == ENEMY_ZK30 || e->type == ENEMY_ZK51 || e->type == ENEMY_ZK52 ||
                         e->type == ENEMY_ZK20 || e->type == ENEMY_ZK21 || e->type == ENEMY_ZK34 ||
                         e->type == ENEMY_ZK36 || e->type == ENEMY_ZK35 || e->type == ENEMY_ZK03 ||
                         e->type == ENEMY_ZK11 || e->type == ENEMY_ZK12 || e->type == ENEMY_ZK23) &&
                      e->yaw > 1.5707963f);
}
void enemy_pose(const Enemies *s, const Enemy *e, float (*skin)[12]);
/* Character colour (gamma-encoded multiplier): white flash when hit, the weaken colour pulse while weakened. */
void enemy_tint(const Enemy *e, float out[3]);
/* WeakenEffect 'xellcolor' (the weaken particles' colour, gamma-encoded). */
void enemy_weaken_effect_color(int type, float out[3]);
/* MN9EnemyPawn.EffectScale (weaken and death effects). */
float enemy_effect_scale(int type);
/* World position of the collision centre. */
void enemy_center(const Enemies *s, const Enemy *e, float out[3]);
/* Render culling radius around enemy_center, shared by the direct and reflected views. */
float enemy_visibility_radius(const Enemy *e);
/* World position of a mesh socket in the current pose; 0 if the model has no such socket. */
/* Zk10: world points of its burning bar segments (tips_only: one per bar); returns the count. */
int enemy_zk10_flames(const Enemies *s, const Enemy *e, float out[][3], int max, int tips_only);
int enemy_socket(const Enemies *s, const Enemy *e, const char *name, float out[3]);
/* Its position and frame (rows X, Y, Z) for a socket rotated by pitch quarter * 90 degrees (-1, 0, 1). */
int enemy_socket_frame(const Enemies *s, const Enemy *e, const char *name, int quarter, float pos[3], float rows[9]);
/* World position of the mesh's 'Gauge' socket (MN9EnemyPawn.ResorptionGradeEffectSocket). */
void enemy_gauge(const Enemies *s, const Enemy *e, float out[3]);

/* MN9Zk25Pawn.SetHang (HangGimmic): it hangs 185 under its hook (SetBase), and GetHangTrigger skips a hook with an
   attached actor. Bit i: volume i (a VOLUME_HANG) still carries a live Zk25. */
static inline uint64_t enemies_hooks_busy(const Enemies *s, const Level *lv) {
    uint64_t busy = 0;
    for (int i = 0; i < s->count; i++) {
        const Enemy *e = &s->e[i];
        if (!e->alive || e->type != ENEMY_ZK25 || !(e->variant & 1)) continue;
        for (uint32_t v = 0; v < lv->volume_count && v < 64; v++) {
            const LevelVolume *h = &lv->volumes[v];
            if (h->type == VOLUME_HANG && fabsf(h->box[0] - e->y) < 64.0f && h->box[1] - e->z > 0.0f &&
                h->box[1] - e->z < 300.0f)
                busy |= 1ull << v;
        }
    }
    return busy;
}

#endif
