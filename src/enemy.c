#include "enemy.h"
#include "boss_rates.h"
#include "crate.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define GRAVITY -1800.0f
#define MAX_FALL 2400.0f
#define STORY_DEPTH 200.0f      /* placements further off the plane are background scenery (Enemy.story) */
#define ACTIVE_RANGE 1500.0f     /* enemies further than this from Beck (along the stage) sleep */
#define CONTACT_DAMAGE 2         /* MN9EnemyPawn.MyHitAttack.Damage */
#define BULLET_DAMAGE 2          /* MN9Shell_BulletNormal.MyHitAttack.Damage */
#define HIT_FLASH 0.08f
#define DAMAGE_STAY 0.1f         /* MN9Zk08Pawn.DamageStayTime */
/* MN9Zk08Pawn */
#define ZK08_SPEED 310.0f        /* MoveSpeedMax */
#define ZK08_WILD_SPEED 625.0f   /* WildyMoveSpeedMax */
#define ZK08_ACCEL 2000.0f       /* MoveAccele */
#define ZK08_WILD_ACCEL 4000.0f  /* WildyMoveAccele */
#define ZK08_MOVE_DISTANCE 400.0f  /* MoveDistance: IsOverMoveLimit at half of it either side of BaseLocation */
#define ZK08_WILD_DISTANCE 600.0f  /* CheckPlayerDistanceForWildy */
#define ZK08_SEARCH_Y 1400.0f    /* SearchBox (128, 1400, 550) half extents around Location */
#define ZK08_SEARCH_Z 550.0f
#define ZK08_WILD_BOX_Z 80.0f    /* ChangeWildBox.Z */
#define ZK08_WILD_BOX_MAX 400.0f /* MaxWildBoxRange */
#define ZK08_EYE 55.0f           /* UpdateWildRange traces this far above and below Location */
#define ZK08_CHANGE_WILD 1.0f    /* ChangeWildTime[0] */
#define ZK08_WALL_RANGE 70.0f    /* CheckWallRange */
#define ZK08_CLIFF 15.0f         /* CheckCliffWide */
#define ZK08_NO_WILD 1.0f        /* NoCheckTimeForWildy */
#define ZK08_TURN_SPEED 8.73f    /* DefaultTurnSpeed 500 deg/s */
#define ZK08_MOVE_YAW 0.436f     /* MoveBodyAngle: 25 degrees towards the camera */
#define ZK08_OTHER_YAW 0.785f    /* OtherBodyAngle: 45 degrees */
/* MN9Zk07Pawn */
#define ZK07_SPEED 400.0f        /* MoveSpeedMax */
#define ZK07_ACCEL 1200.0f       /* MoveAccele */
#define ZK07_OMEN_SPEED 100.0f   /* MoveSpeedAttackOmen */
#define ZK07_SEARCH_Y 800.0f     /* SearchBox */
#define ZK07_SEARCH_Z 600.0f
#define ZK07_FORCE_SEARCH_Z 800.0f  /* Zk07_CallForceBattle */
#define ZK07_FIRE_WIDE 700.0f    /* FireRangeWide */
#define ZK07_FIRE_HEIGHT 50.0f   /* FireRangeHeight */
#define ZK07_KEEP_AWAY 350.0f    /* stays this far from Beck while lining up: tuned by eye */
#define ZK07_WALL_RANGE 110.0f   /* CheckWallRange */
#define ZK07_OMEN_TIME 0.38f     /* BeforeAttackOmenTime + Zk07_AtackOmen */
#define ZK07_ATTACK_TIME 0.4f    /* Zk07_Atack */
#define ZK07_RETURN_TIME 0.47f   /* Zk07_AttackReturn */
#define ZK07_FIRE_COOLDOWN 1.2f  /* between attacks: tuned by eye */
#define ZK07_TURN_SPEED 12.0f
#define ZK07_OMEN_DELAY 0.05f    /* BeforeAttackOmenTime: then Node_AttackOmen and propeller state 2 */
#define BULLET_SPEED 800.0f      /* MN9Shell_BulletNormal.Speed */
#define BULLET_MAX_SPEED 1600.0f /* Zk07_Normal.BulletMaxSpeed */
#define BULLET_ACCEL 1600.0f     /* Zk07_Normal.BulletAccel */
#define BULLET_LIFE 2.0f         /* LifeSpan */
#define BULLET_RADIUS 10.0f
#define ZK12_PILLAR_DAMAGE 4     /* MN9Shell_Zk12FirePillar HitAttack.Damage */
#define ZK12_PILLAR_TIME 1.0f    /* ZK12_SHELL_FP_TIME_LIFE */
#define SHOT_EXTENT 20.0f        /* MN9Shell_Spw09Buster CollisionCylinder 20 x 20, touching the enemy's cylinder */
/* ArchetypedPickupXel per type (Zk07/Zk08: PickupXel_Stock, Zk05: PickupXel_Power): WeakenBodyColor, multiplied into the
   body colour as Base's Change_Weake + Weake pulse (Min 0, Max 0.5, Speed 0.5) by StartWeakenEffect, and
   WeakenEffectColor (FColor / 255, sRGB-encoded) for the eff_zk_weak 'xellcolor'. */
static const float WEAKEN_BODY_COLOR[ENEMY_TYPES][3] = {{0.0f, 0.2f, 1.0f}, {0.0f, 0.2f, 1.0f}, {1.0f, 0.0f, 0.0f},
                                                                                                             {1.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f},
                                                                                                               {0.0f, 0.2f, 1.0f}, {0.0f, 1.0f, 0.2f},
                                                        {0.0f, 0.2f, 1.0f}, {0.0f, 0.2f, 1.0f}, {0.0f, 1.0f, 0.2f},
                                                        {1.0f, 0.0f, 0.0f}, {0.0f, 0.2f, 1.0f},
                                                        {0.0f, 1.0f, 0.2f}, {0.0f, 0.2f, 1.0f}, {1.0f, 1.0f, 0.0f},
                                                        {0.0f, 1.0f, 0.2f}, {1.0f, 1.0f, 0.0f}, {0.0f, 0.2f, 1.0f},
                                                        {1.0f, 0.0f, 0.0f}, {0.0f, 0.2f, 1.0f}, {1.0f, 1.0f, 0.0f},
                                                        {1.0f, 0.0f, 0.0f}, {0.0f, 0.2f, 1.0f}, {0.0f, 1.0f, 0.2f},
                                                        /* Both Bs16 variants inherit PickupXel_Boss from MN9Bs16BasePawn. */
                                                        [ENEMY_BS16P] = {0.3f, 0.0f, 1.0f}, [ENEMY_BS16C] = {0.3f, 0.0f, 1.0f},
                                                        [ENEMY_ZK31] = {1.0f, 1.0f, 0.0f}, [ENEMY_ZK32] = {0.0f, 0.2f, 1.0f},
                                                                                                                [ENEMY_ZK33] = {1.0f, 0.0f, 0.0f},
                                                        [ENEMY_ZK10] = {0.0f, 0.2f, 1.0f}, [ENEMY_ZK11] = {0.0f, 1.0f, 0.2f},
                                                        [ENEMY_ZK12] = {1.0f, 1.0f, 0.0f}, [ENEMY_ZK27] = {0.0f, 0.2f, 1.0f},
                                                        [ENEMY_ZK26] = {0.0f, 0.2f, 1.0f}, [ENEMY_ZK26DIV] = {0.0f, 0.2f, 1.0f},
                                                        [ENEMY_ZK50] = {1.0f, 0.0f, 0.0f}, [ENEMY_ZK50H] = {1.0f, 0.0f, 0.0f},
                                                        [ENEMY_ZK51] = {0.0f, 1.0f, 0.2f}, [ENEMY_ZK52] = {0.0f, 0.2f, 1.0f},
                                                        [ENEMY_ZK19] = {1.0f, 0.0f, 0.0f}, [ENEMY_ZK20] = {1.0f, 0.0f, 0.0f},
                                                        [ENEMY_ZK21] = {1.0f, 1.0f, 0.0f}, [ENEMY_ZK34] = {0.0f, 1.0f, 0.2f},
                                                        [ENEMY_GM46] = {1.0f, 1.0f, 0.0f}, [ENEMY_ZK40S] = {0.0f, 0.2f, 1.0f},
                                                        [ENEMY_ZK40M] = {1.0f, 0.0f, 0.0f}, [ENEMY_ZK40L] = {1.0f, 1.0f, 0.0f},
                                                        [ENEMY_ZK36] = {0.0f, 0.2f, 1.0f}, [ENEMY_ZK36SAW] = {0.0f, 0.2f, 1.0f},
                                                        [ENEMY_ZK35] = {0.0f, 1.0f, 0.2f}, [ENEMY_ZK43] = {0.0f, 0.2f, 1.0f}};
static const float WEAKEN_EFFECT_COLOR[ENEMY_TYPES][3] = {{0.0f, 0.518f, 1.0f}, {0.0f, 0.518f, 1.0f}, {1.0f, 0.0f, 0.0f},
                                                                                                                 {1.0f, 0.786f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f},
                                                                                                                 {0.0f, 0.518f, 1.0f}, {0.0f, 1.0f, 0.518f},
                                                          {0.0f, 0.518f, 1.0f}, {0.0f, 0.518f, 1.0f}, {0.0f, 1.0f, 0.518f},
                                                          {1.0f, 0.0f, 0.0f}, {0.0f, 0.518f, 1.0f},
                                                          {0.0f, 1.0f, 0.518f}, {0.0f, 0.518f, 1.0f}, {1.0f, 0.786f, 0.0f},
                                                          {0.0f, 1.0f, 0.518f}, {1.0f, 0.786f, 0.0f},
                                                          {0.0f, 0.518f, 1.0f}, {1.0f, 0.0f, 0.0f},
                                                          {0.0f, 0.518f, 1.0f}, {1.0f, 0.786f, 0.0f},
                                                          {1.0f, 0.0f, 0.0f}, {0.0f, 0.518f, 1.0f}, {0.0f, 1.0f, 0.518f},
                                                          /* PickupXel_Boss WeakenEffectColor: BGRA (255, 0, 240, 255). */
                                                          [ENEMY_BS16P] = {0.973f, 0.0f, 1.0f}, [ENEMY_BS16C] = {0.973f, 0.0f, 1.0f},
                                                          [ENEMY_ZK31] = {1.0f, 0.786f, 0.0f}, [ENEMY_ZK32] = {0.0f, 0.518f, 1.0f},
                                                                                                                    [ENEMY_ZK33] = {1.0f, 0.0f, 0.0f},
                                                          [ENEMY_ZK10] = {0.0f, 0.518f, 1.0f}, [ENEMY_ZK11] = {0.0f, 1.0f, 0.518f},
                                                          [ENEMY_ZK12] = {1.0f, 0.786f, 0.0f}, [ENEMY_ZK27] = {0.0f, 0.518f, 1.0f},
                                                          [ENEMY_ZK26] = {0.0f, 0.518f, 1.0f}, [ENEMY_ZK26DIV] = {0.0f, 0.518f, 1.0f},
                                                          [ENEMY_ZK50] = {1.0f, 0.0f, 0.0f}, [ENEMY_ZK50H] = {1.0f, 0.0f, 0.0f},
                                                          [ENEMY_ZK51] = {0.0f, 1.0f, 0.518f}, [ENEMY_ZK52] = {0.0f, 0.518f, 1.0f},
                                                          [ENEMY_ZK19] = {1.0f, 0.0f, 0.0f}, [ENEMY_ZK20] = {1.0f, 0.0f, 0.0f},
                                                          [ENEMY_ZK21] = {1.0f, 0.786f, 0.0f}, [ENEMY_ZK34] = {0.0f, 1.0f, 0.518f},
                                                          [ENEMY_GM46] = {1.0f, 0.786f, 0.0f}, [ENEMY_ZK40S] = {0.0f, 0.518f, 1.0f},
                                                          [ENEMY_ZK40M] = {1.0f, 0.0f, 0.0f}, [ENEMY_ZK40L] = {1.0f, 0.786f, 0.0f},
                                                          [ENEMY_ZK36] = {0.0f, 0.518f, 1.0f},
                                                          [ENEMY_ZK36SAW] = {0.0f, 0.518f, 1.0f},
                                                          [ENEMY_ZK35] = {0.0f, 1.0f, 0.518f},
                                                          [ENEMY_ZK43] = {0.0f, 0.518f, 1.0f}};
/* MN9Zk05Pawn / Zk05_Normal at Normal, difficulty index 0 (the arrays are equal). */
#define ZK05_STAY_TIME 0.5f      /* StayTime */
#define ZK05_SEARCH_Y 960.0f     /* SearchBox (128, 960, 350) half extents; doubled for IsPlayerBack in StateStay */
#define ZK05_SEARCH_Z 350.0f
#define ZK05_SPAN 0.5f           /* DefaultSpanSpawnChildPawnTime */
#define ZK05_WEAK_SPAN 2.5f      /* WeakenSpanSpawnChildPawnTime */
#define ZK05_RELEASE 0.1f        /* StayStartUpChildPawnTime */
/* RandInitialVelocity[Rand(2)] (Y, Z): ZK05_IVLong, ZK05_IVShort; Y is multiplied by FaceLR. */
static const float ZK05_THROW[2][2] = {{600.0f, 1350.0f}, {300.0f, 1350.0f}};
/* User tuning: a throw never flies past a nearer Beck (both data speeds overshoot him up close). */
#define ZK05_AIM_CLOSE 1
/* MN9Shell_Zk05Trash */
#define TRASH_RADIUS 32.0f       /* CollisionCylinder 32 x 32 */
#define TRASH_EXPLODE_TIME 3.0f  /* ExplosionTime, from StartMove */
#define TRASH_SPEED 300.0f       /* MoveSpeed (= MaxSpeed in StateMove) */
#define TRASH_JUMP 1350.0f       /* JumpHeight */
#define TRASH_TERMINAL 1500.0f   /* TerminalVelocity */
#define TRASH_DAMAGE 2           /* MyHitAttack.Damage: touching Beck, then it explodes */
#define TRASH_BLAST_DAMAGE 2     /* ExplosionDamage (HurtRadius) */
#define TRASH_BLAST_RADIUS 48.0f /* ExplosionDamageRadius */
#define TRASH_HOMING 0           /* bIsHoming[0]: only Hard and Hyper turn to Beck, else each landing reverses it */
/* MN9PickupXel: Pickup.Tick MoveSpeed += 4000 * dt towards Beck's Location; LifeSpan 1; CylinderComponent default 22. */
#define XEL_ACCEL 4000.0f
#define XEL_LIFE 1.0f
#define XEL_RADIUS 22.0f
/* MN9Pl01Pawn.SpawnResorptionShell (StartDash / StartSwoop): MN9Shell_Resorption, CollisionCylinder 200 x 200 at Beck's
   Location, absorbs any weakened enemy it touches. */
#define RESORPTION_EXTENT 200.0f
/* MN9Zk06Pawn / Zk06_FrontMap_Default_Container_* at Normal, difficulty index 0. */
#define ZK06_ACCEL 2048.0f           /* Pawn.AccelRate */
#define ZK06_APPEAR_D -800.0f        /* AppearOffsetD (depth), relative to Beck */
#define ZK06_APPEAR_V -1000.0f       /* AppearOffsetV */
#define ZK06_APPEAR_UP_TIME 0.75f    /* AppearUpTimeAll */
#define ZK06_APPEAR_UP 600.0f        /* AppearUpDistance */
#define ZK06_APPEAR_MOVE_TIME 0.8f   /* AppearMoveTimeAll */
#define ZK06_APPEAR_WIDTH 200.0f     /* AppearMoveMaxWidth */
#define ZK06_STAY_TIME 0.2f          /* WaitStayTime[0] */
#define ZK06_SPEED 300.0f            /* MoveSpeedMax */
#define ZK06_MOVE_LIMIT 2500.0f      /* MoveLimitDistance */
#define ZK06_TURN_MARGIN 60.0f       /* MoveTurnMargin */
#define ZK06_TURN_BRAKE 200.0f       /* TurnBreakAcceleration */
#define ZK06_ACTION_RATE 1.0f        /* ActionMotionRate[0] */
#define ZK06_ATTACK_RATE 1.0f        /* AttackMotionRate[0] */
#define ZK06_DROP_START 0.2f         /* WaitDropStartTime */
#define ZK06_DROP_END 0.1f           /* WaitDropEndTime */
#define ZK06_ALERT_TIME 0.1f         /* WaitAttackAlertTime */
#define ZK06_ATTACK_TIME 1.8f        /* AttackTimeAll */
#define ZK06_ATTACK_HEIGHT 560.0f    /* AttackHeight */
#define ZK06_ATTACK_SPEED 2000.0f    /* AttackSpeedMax */
#define ZK06_BREAK_ACCEL -5000.0f    /* AttackBreakAccelV */
#define ZK06_RETURN_SPEED 500.0f     /* ReturnSpeedMax */
#define ZK06_RETURN_DIST 10.0f       /* ReturnFinishDist */
#define ZK06_CHECK_WALL 50.0f        /* StateAttack CheckWall(50) / CheckCeil(50) */
#define ZK06_PROPELLER_SOUND 0.18f   /* ZK06_SE_INTERVAL_PROPPELLER_NORMAL (ATTACK: 0.09) */
/* User tuning: the carriers fly about half as fast as the data says (Move, swoop, Return). */
#define ZK06_SPEED_SCALE 0.5f
/* CheckPlayerSizeContainer = CheckPlayerSizeAttack[1] = (100, 320, 280): box ahead and below. */
#define ZK06_CHECK_Y 320.0f
#define ZK06_CHECK_Z 280.0f
/* MN9Shell_Zk06Container */
#define BOX_DAMAGE 2                 /* EncroachDamage */
#define BOX_CHECK_WALL 30.0f         /* StateBind.CheckWall */
#define BOX_TERMINAL 3000.0f
/* MN9Shell_Zk06Drum */
#define DRUM_CHECK_Y 160.0f          /* CheckPlayerSizeDrum, CheckPlayerSizeAttack[0] */
#define DRUM_ARM_TIME 0.1f           /* StateFall: bCanDamage */
#define DRUM_FALL_SPEED 300.0f       /* DropSpeedH: StateFall's MaxSpeed */
#define DRUM_BOUND_SPEED 500.0f      /* BoundHeight: StateBound's Velocity.Z and MaxSpeed */
#define DRUM_BOUND_SIDE 100.0f       /* BoundSpeedH */
#define DRUM_SPEED 250.0f            /* MoveSpeedMax, also the acceleration (AccelRate 1) */
#define DRUM_LIFE 3.0f               /* Lifetime, from StateBound */
#define DRUM_FROZEN_LIFE 5.0f        /* WaitTimeFrozenEnd */
#define DRUM_BLAST_RADIUS 280.0f     /* ExplosionRadius around Location + ExplosionOffsetCenter */
#define DRUM_BLAST_Z 64.0f
#define DRUM_FIRST_DAMAGE 6          /* MyHitAttack.Damage: the first one HurtRadius reaches ... */
#define DRUM_DAMAGE 2                /* ... then bExplode is set and ProcessDamage takes ExplosionDamage */
#define DRUM_HALF_LENGTH 96.0f
/* MN9Zk01Pawn / Zk01_Left, Zk01_Right */
#define ZK01_ACCEL 300.0f            /* AccelRate */
#define ZK01_SPEED 150.0f            /* BaseSpeed / GroundSpeed */
#define ZK01_WEAK_SPEED 75.0f        /* GroundSpeedWeaken */
#define ZK01_MOVE_DISTANCE 500.0f    /* MaximumMoveDistance */
#define ZK01_START_MOVE 1500.0f      /* DistanceStartMove */
#define ZK01_SCAN 700.0f             /* ScanDistance */
#define ZK01_SCAN_HEIGHT 300.0f      /* ScanHeight */
#define ZK01_SCAN_OFFSET 120.0f      /* ScanHeightOffset */
#define ZK01_WALL 70.0f              /* WallHitDistance */
#define ZK01_LEDGE 70.0f             /* LedgeCheckDistance */
#define ZK01_LEDGE_HEIGHT 150.0f     /* LedgeCheckHeight */
#define ZK01_BEFORE_BEFORE 1.2f      /* TimeBeforeBeforeShot */
#define ZK01_BEFORE_SHOOT 0.4f       /* TimeBeforeShoot (weakened: TimeBeforeShootWeaken) */
#define ZK01_BEFORE_SHOOT_WEAK 2.0f
#define ZK01_AFTER_SHIELD_HIT 0.1f   /* TimeAfterShieldWasHit / TimeBeforeShootAfterShieldWasHit */
#define ZK01_BETWEEN_SHOTS 0.15f     /* TimeBetweenShots */
#define ZK01_SHOTS 1                 /* Zk01_Left / _Right ProjectileMax[0] */
#define ZK01_AFTER_SHOOT 0.8f        /* TimeAfterShoot */
#define ZK01_AFTER_RETURN 2.0f       /* TimeAfterShield */
#define ZK01_AFTER_DAMAGE 0.7f       /* TimeAfterDamage */
#define ZK01_BEFORE_TURN 4.0f        /* TimeBeforeTurning */
#define ZK01_AFTER_TURN 0.7f         /* TimeAfterTurning */
#define ZK01_LANDING 0.7f            /* StateFalling 'Landed': Sleep(0.7) */
#define ZK01_TURN_SPEED 13.0f        /* TurnRate */
#define ZK01_BULLET_SPEED 800.0f     /* MN9Shell_BulletNormal Speed = MaxSpeed */
/* MN9Zk01Shield CollisionCylinder 35 x 75 on socket 'Shield'. */
#define SHIELD_RADIUS 35.0f
#define SHIELD_HALF 75.0f

typedef struct {
    const char *name;
    float radius, half_height, mesh_z;  /* mesh origin relative to the collision centre (MeshOriginPoint) */
    int health, weaken;                 /* HealthMax, WeakenThreshold */
    float gauge;                        /* socket 'Gauge': Global_SRT + (0,-g,0) = g above the mesh origin */
    float scale;                        /* DrawScale */
} EnemyInfo;

static const EnemyInfo INFO[ENEMY_TYPES] = {
    {"zk07", 30.0f, 36.0f, 0.0f, 80, 12, 80.0f, 1.0f},
    {"zk08", 34.0f, 70.0f, -70.0f, 80, 24, 200.0f, 1.0f},
    /* Cylinder 64 x 76; MOP_Bottom (Origin.Z = -76) plus mesh Translation 14, both scaled by DrawScale 1.25. */
    {"zk05", 64.0f, 76.0f, 1.25f * (14.0f - 76.0f), 80, 24, 190.0f, 1.25f},
    {"zk06", 48.0f, 60.0f, 0.0f, 80, 12, 120.0f, 1.0f},
    {"zk01", 30.0f, 80.0f, -80.0f, 64, 8, 180.0f, 1.0f},  /* MOP_Bottom */
    /* MN9Shell_Zk06Container: its StaticMeshComponent (90 x 90 x 180, standing on its origin) is the collision. */
    {"zk06box", 90.0f, 90.0f, -90.0f, 1, 0, 0.0f, 1.0f},
    {"zk04", 34.0f, 60.0f, -60.0f, 80, 24, 160.0f, 1.0f},
    {"zk09", 40.0f, 35.0f, -60.0f, 64, 8, 100.0f, 1.0f},
    /* Military Base (MN9Game class defaults and the stage's archetype overrides). Zk02's skeletal mesh is its collision:
       a box around the head it grows out with. */
    {"zk02", 40.0f, 40.0f, 0.0f, 96, 36, 60.0f, 1.0f},
    {"zk03", 60.0f, 50.0f, 20.0f, 64, 8, 90.0f, 1.0f},    /* PHYS_Flying, mesh Translation (0, 0, 20) */
    {"zk22", 50.0f, 60.0f, -60.0f, 80, 12, 150.0f, 1.0f},
    {"zk23", 48.0f, 80.0f, -80.0f, 96, 36, 210.0f, 1.0f},
    {"zk24", 48.0f, 80.0f, -80.0f, 1000, 24, 230.0f, 1.0f},  /* Health 1000: only absorbing ends it */
    {"zk28", 72.0f, 72.0f, -72.0f, 64, 8, 156.0f, 1.0f},
    {"zk29", 40.0f, 80.0f, 0.0f, 64, 8, 130.0f, 1.0f},
    {"zk30", 45.0f, 60.0f, 0.0f, 64, 30, 110.0f, 1.0f},
    /* Power Plant: Zk17 (archetypes Health 80, class WeakenThreshold 12), Zk18 (Zk18_Normal 96 / 36, MOP_Bottom). */
    {"zk17", 64.0f, 36.0f, 0.0f, 80, 12, 80.0f, 1.0f},
    {"zk18", 96.0f, 100.0f, -100.0f, 96, 36, 310.0f, 1.0f},
    /* Zk16_Ground: cylinder 22 x 26, MOP_Bottom, Health 64, class WeakenThreshold 8; socket 'Gauge' 80 up. */
    {"zk16", 22.0f, 26.0f, -26.0f, 64, 8, 80.0f, 1.0f},
    /* Zk25_Hang*: cylinder 40 x 140 lifted 40 above Location (e->z is its centre), MOP_Bottom and mesh Translation
       (15, 0, 85): the mesh origin 95 below the centre; archetype WeakenThreshold 12. */
    {"zk25", 40.0f, 140.0f, -95.0f, 80, 12, 220.0f, 1.0f},
    /* MN9Bs03BitPawn: cylinder 20 x 20, Health 8. */
    {"bs03bit", 20.0f, 20.0f, 0.0f, 8, 8, 40.0f, 1.0f},
    /* MN9Bs03BarrierBitPawn: cylinder 20 x 20, Health and WeakenThreshold 32. */
    {"bs03barrier", 20.0f, 20.0f, 0.0f, 32, 32, 40.0f, 1.0f},
    /* Water Works: Zk13_Normal (cylinder 25 x 65, MOP_Bottom, Health 64, WeakenThreshold 8), Zk14_Ground (40 x 50,
       Health 80, WeakenThreshold 24), Zk15_Normal (40 x 40, Health 96, WeakenThreshold 36). */
    {"zk13", 25.0f, 65.0f, -65.0f, 64, 8, 140.0f, 1.0f},
    {"zk14", 40.0f, 50.0f, -50.0f, 80, 24, 100.0f, 1.0f},
    {"zk15", 40.0f, 40.0f, 0.0f, 96, 36, 90.0f, 1.0f},
    /* MN9Bs16BasePawn: cylinder 50 x 185, MOP_Bottom, Health 80, WeakenThreshold 40. */
    {"bs16p", 50.0f, 185.0f, -185.0f, 80, 40, 390.0f, 1.0f},
    {"bs16c", 50.0f, 185.0f, -185.0f, 80, 40, 390.0f, 1.0f},
    /* MN9Bs02MiddleBossPawn: cylinder 36 x 54, MOP_Bottom; DamageHitInfo None (never hit). */
    {"bs02", 36.0f, 54.0f, -54.0f, 1000, 1000, 160.0f, 1.0f},
    /* Capitol Building: Zk31 cylinder 70 x 40 (mesh yaw 180), Zk32 45 x 120 MOP_Bottom (archetype Health 96,
       WeakenThreshold 36), Zk33 = Zk01 with CollisionHeight 70; its health / threshold start as the armour's
       (MN9Zk33ArmorPawn 80 / 16) and become the Zk01 defaults (80 / 8) once it breaks. */
    {"zk31", 70.0f, 40.0f, 0.0f, 80, 12, 80.0f, 1.0f},
    {"zk32", 45.0f, 120.0f, -120.0f, 96, 36, 300.0f, 1.0f},
    {"zk32bg", 45.0f, 120.0f, -120.0f, 96, 36, 300.0f, 1.0f},
    {"zk33", 30.0f, 70.0f, -70.0f, 80, 16, 200.0f, 1.0f},
    /* Oil Platform: Zk10 cylinder 64 x 64 (PHYS_Flying, archetypes WeakenThreshold 12), Zk11 90 x 135 MOP_Bottom
       (ZK11_EnemyType Health 128 / WeakenThreshold 60), Zk12 70 x 50 MOP_Bottom (Zk12_FromRight WeakenThreshold 12). */
    {"zk10", 64.0f, 64.0f, 0.0f, 80, 12, 100.0f, 1.0f},
    {"zk11", 90.0f, 135.0f, -135.0f, 128, 60, 300.0f, 1.0f},
    {"zk12", 70.0f, 50.0f, -50.0f, 80, 12, 130.0f, 1.0f},
    {"zk27", 25.0f, 55.0f, -16.0f, 64, 8, 100.0f, 1.0f},
    {"zk27ls", 25.0f, 50.0f, 0.0f, 1, 0, 0.0f, 1.0f},
    {"zk27rs", 25.0f, 50.0f, 0.0f, 1, 0, 0.0f, 1.0f},
    {"zk26", 40.0f, 40.0f, 0.0f, 80, 24, 100.0f, 1.0f},
    {"zk26div", 40.0f, 40.0f, 0.0f, 80, 24, 100.0f, 1.0f},
    /* Ray stage. Zk50: the tentacle hangs from its root (base_y / base_z); its hit cylinder follows the 'Center'
       socket (port: 50 x 50 for the per-bone collision); archetype WeakenThreshold 12. Zk50H: the broken-off head
       (WeakenMesh, cBodyRadius / cBodyHeight 140 / 60 trace; port cylinder 50 x 50). Zk51: 40 x 40 (port), Health
       80, WeakenThreshold 12. Zk52: SetCollisionSize(100, 64) once landed, MOP_Bottom, Health 128 / 60. */
    {"zk50", 50.0f, 50.0f, 0.0f, 80, 12, 60.0f, 1.0f},
    {"zk50head", 50.0f, 50.0f, -50.0f, 80, 12, 100.0f, 1.0f},
    {"zk51", 40.0f, 40.0f, 0.0f, 80, 12, 70.0f, 1.0f},
    {"zk52", 100.0f, 64.0f, -64.0f, 128, 60, 200.0f, 1.0f},
    /* Mine: Zk19 cylinder 30 x 30 (mesh centred), Health 64 / WeakenThreshold 8; Zk20 60 x 128 MOP_Bottom (mesh
       Translation -5), 128 / 60; Zk21 25 x 40 (mesh Translation -40), 80 / 24. */
    {"zk19", 30.0f, 30.0f, 0.0f, 64, 8, 100.0f, 1.0f},
    {"zk20", 60.0f, 128.0f, -133.0f, 128, 60, 340.0f, 1.0f},
    {"zk21", 25.0f, 40.0f, -40.0f, 80, 24, 90.0f, 1.0f},
    /* Prison: Zk34 cylinder 45 x 30 centred 5 above the floor (PHYS_Flying, mesh at Location), Health 2,
       WeakenThreshold 999 (TakeDamage passes 0: it is never hurt). */
    {"zk34", 45.0f, 30.0f, 0.0f, 2, 999, 220.0f, 1.0f},
    /* Colosseum: Gm46 (mesh centred, about 190 across); Health 56. The port's touch box reaches 13 past its
       CollisionMeshComponent (0.82 of the block), as MN9Shell_Gm46Collision passes on touches. */
    {"gm46", 90.0f, 90.0f, 0.0f, 56, 0, 120.0f, 1.0f},
    /* Zk40 (PHYS_Flying, mesh centred): Zk40_Archetype s_size cylinder 40 x 36, Health 64, WeakenThreshold 8; m_size
       72 x 64, 80 / 24; l_size 102 x 88, 128 / 60. */
    {"zk40s", 40.0f, 36.0f, 0.0f, 64, 8, 60.0f, 1.0f},
    {"zk40m", 72.0f, 64.0f, 0.0f, 80, 24, 110.0f, 1.0f},
    {"zk40l", 102.0f, 88.0f, 0.0f, 128, 60, 150.0f, 1.0f},
    /* Prison: Zk36 cylinder 72 x 170, MOP_Bottom (mesh at its feet), Health 200, WeakenThreshold 400 (never weakened),
       'Gauge' 380 up; its MN9Shell_Zk36Tomahawk (CheckHitRadius 190, never damaged); Zk35 cylinder 20 x 20, mesh
       Translation -20, Health 99, WeakenThreshold 999, 'Gauge' 40 up. */
    {"zk36", 72.0f, 170.0f, -170.0f, 200, 400, 380.0f, 1.0f},
    {"zk36saw", 190.0f, 190.0f, 0.0f, 1, 0, 0.0f, 1.0f},
    {"zk35", 20.0f, 20.0f, -20.0f, 99, 999, 40.0f, 1.0f},
    /* Challenge 4: Zk43_TypeCoop (UseGameType ZK43_UGT_COOP): cylinder 32 x 48, PHYS_Flying, Health 5, the class
       WeakenThreshold 24 (above its health: never weakened). */
    {"zk43", 32.0f, 48.0f, 0.0f, 5, 24, 70.0f, 1.0f},
    /* MN9Shell_Zk06Drum: cylinder 48 x 64 around the middle of the lying drum. */
    {"zk06drum", 48.0f, 64.0f, 0.0f, 1, 0, 0.0f, 1.0f},
};

static const char *const CLIPS[ENEMY_TYPES][EA_COUNT] = {
    {"Zk07_Stay", "Zk07_Move", "Zk07_Stay", "Zk07_AtackOmen", "Zk07_Atack", "Zk07_AttackReturn", "Zk07_Damage",
     "Zk07_Damage", "Zk07_Stay", "Zk07_Stay", "Zk07_Stay", "Zk07_MoveOmen", "Zk07_Move", "Zk07_Proppeller1", NULL},
    {"Zk08_StayL", "Zk08_Run", "Zk08_StayR", "Zk08_Run_Wildy_Herald", "Zk08_Run_Wildy", "Zk08_StayL", "Zk08_Damage",
     "Zk08_Squat_Start", "Zk08_Squat", "Zk08_Fall", "Zk08_Landing", "Zk08_Run_Wildy_Herald", "Zk08_Run_Wildy", NULL, NULL},
    /* Zk05_AnimTree: Node_Reversal / Node_ReversalRev (Rate -1), Node_Attack_Herald, Node_Attack, Node_Damage. */
    {"Zk05_Stay", NULL, "Zk05_Reversal", "Zk05_AttackHerald", "Zk05_Attack", NULL, "Zk05_Damage", NULL, NULL,
     "Zk05_Fall", "Zk05_Landing", NULL, NULL, NULL, "Zk05_Reversal"},
    /* Zk06_AnimTree AnimActionState 0..11 (not carrying; s->take holds the carrying variants). */
    {"Zk06_Stay", "Zk06_Move", "Zk06_Turn1", "Zk06_AttackHerald", "Zk06_AttackLoop", NULL, "Zk06_Damage",
     "Zk06_Damage", "Zk06_Stay", NULL, NULL, NULL, NULL, "Zk06_Proppeller1", "Zk06_Turn2", "Zk06_OpenHerald",
     "Zk06_Open", "Zk06_AttackBrake", NULL, "Zk06_MoveStart"},
    /* Zk01_Tree AnimActionState: 0 Stay, 1 Run, 2 RunStop, 3 Defense, 4 AttackOmen, 5 Attack, 6 Damage,
       9 AttackReturn, 10 JumpDown, 11 Landing. */
    {"Zk01_Stay", "Zk01_Run", "Zk01_RunStop", "Zk01_AttackOmen", "Zk01_Attack", "Zk01_AttackReturn", "Zk01_Damage",
     NULL, NULL, "Zk01_JumpDown", "Zk01_Landing", NULL, NULL, NULL, NULL, NULL, NULL, NULL, "Zk01_Defense", NULL},
    {NULL},
    {[EA_STAY] = "Zk04_Stay", [EA_MOVE] = "Zk04_Run", [EA_TURN] = "Zk04_Stay",
     [EA_DAMAGE] = "Zk04_Damage", [EA_WEAK_START] = "Zk04_Damage", [EA_WEAK] = "Zk04_Stay",
     [EA_FALL] = "Zk04_Fall", [EA_LAND] = "Zk04_Landing", [EA_OVERLAY] = "Zk04_FootRot",
     [EA_MOVE_START] = "Zk04_RunStart", [EA_BRAKE] = "Zk04_RunStop", [EA_BACK] = "Zk04_BackRun",
     [EA_BACK_START] = "Zk04_BackRunStart", [EA_BACK_STOP] = "Zk04_BackRunStop"},
    {[EA_STAY] = "Zk09_StayOver", [EA_MOVE_START] = "Zk09_MoveStart_down", [EA_MOVE] = "Zk09_Move_down",
     [EA_BRAKE] = "Zk09_MoveStop_down", [EA_RETURN] = "Zk09_Caution_Over", [EA_OMEN] = "Zk09_AttackHerald_over",
     [EA_ATTACK] = "Zk09_Attack_over", [EA_DAMAGE] = "Zk09_Damage", [EA_WEAK] = "Zk09_StayUnder"},
    {[EA_STAY] = "Zk02_Stay", [EA_MOVE] = "Zk02_StayGrowth", [EA_OMEN] = "Zk02_AttackHerald",
     [EA_ATTACK] = "Zk02_Attack", [EA_RETURN] = "Zk02_StayGrowth", [EA_DAMAGE] = "Zk02_Damage",
     [EA_WEAK_START] = "Zk02_Damage", [EA_WEAK] = "Zk02_StayGrowth"},
    {[EA_STAY] = "Zk03_Stay", [EA_MOVE] = "Zk03_Move", [EA_TURN] = "Zk03_Reversal2", [EA_OMEN] = "Zk03_AtackOmen",
     [EA_ATTACK] = "Zk03_Atack", [EA_RETURN] = "Zk03_AtackReturn", [EA_DAMAGE] = "Zk03_Damage",
     [EA_WEAK_START] = "Zk03_Damage", [EA_WEAK] = "Zk03_Shake"},
    {[EA_STAY] = "Zk22_Stay", [EA_OMEN] = "Zk22_CannonAttackHerald", [EA_ATTACK] = "Zk22_CannonAttack",
     [EA_RETURN] = "Zk22_Stay", [EA_DAMAGE] = "Zk22_Damage", [EA_WEAK_START] = "Zk22_Damage", [EA_WEAK] = "Zk22_Stay",
     [EA_FALL] = "Zk22_Fall", [EA_LAND] = "Zk22_Landing", [EA_HERALD] = "Zk22_MissileAttackHerald",
     [EA_WILD] = "Zk22_MissileAttack", [EA_BACK] = "Zk22_MissileAttackReturn"},
    /* Zk23_AnimTree2 AnimActionState: Stay, Move, Stop (Ridden), ThrowSign, Throw, TackleSign (Omen1 then the looping
       Omen2), Tackle, Turn, Damage (also StateWeaken's). */
    {[EA_STAY] = "Zk23_Stay", [EA_MOVE] = "Zk23_Move", [EA_TURN] = "Zk23_Turn", [EA_OMEN] = "Zk23_TackleOmen1",
     [EA_WILD] = "Zk23_TackleOmen2", [EA_ATTACK] = "Zk23_Tackle", [EA_RETURN] = "Zk23_Stay",
     [EA_DAMAGE] = "Zk23_Damage1", [EA_WEAK_START] = "Zk23_Damage1", [EA_WEAK] = "Zk23_Stay",
     [EA_BRAKE] = "Zk23_Ridden", [EA_DROP_OMEN] = "Zk23_ThrowOmen", [EA_DROP] = "Zk23_Throw"},
    {[EA_STAY] = "Zk24_Stay", [EA_MOVE] = "Zk24_Move", [EA_TURN] = "Zk24_MoveStop", [EA_OMEN] = "Zk24_AttackOmen",
     [EA_ATTACK] = "Zk24_Attack", [EA_RETURN] = "Zk24_AttackReturn", [EA_DAMAGE] = "Zk24_Damage",
     [EA_WEAK_START] = "Zk24_Damage", [EA_WEAK] = "Zk24_Resurrection_stay", [EA_FALL] = "Zk24_JumpDown",
     [EA_LAND] = "Zk24_Landing", [EA_DROP] = "Zk24_Resurrection"},
    {[EA_STAY] = "Zk28_Stay", [EA_MOVE] = "Zk28_Move", [EA_MOVE_START] = "Zk28_MoveStart",
     [EA_TURN] = "Zk28_Bump1", [EA_DAMAGE] = "Zk28_Damage", [EA_WEAK] = "Zk28_Move",
     [EA_HERALD] = "Zk28_JumpStart1", [EA_FALL] = "Zk28_BoundTop", [EA_LAND] = "Zk28_Landing2"},
    {[EA_STAY] = "Zk29_Stay", [EA_MOVE] = "Zk29_Move", [EA_MOVE_START] = "Zk29_MoveStart",
     [EA_DAMAGE] = "Zk29_Damage", [EA_WEAK_START] = "Zk29_Damage", [EA_WEAK] = "Zk29_Move"},
    {[EA_STAY] = "Zk30_Stay", [EA_MOVE] = "Zk30_Move", [EA_MOVE_START] = "Zk30_MoveStart",
     [EA_TURN] = "Zk30_TurnIn", [EA_ATTACK] = "Zk30_Attack", [EA_RETURN] = "Zk30_AttackReturn",
     [EA_DAMAGE] = "Zk30_Damage", [EA_WEAK_START] = "Zk30_Damage", [EA_WEAK] = "Zk30_Fall",
     [EA_FALL] = "Zk30_Fall", [EA_LAND] = "Zk30_Landing"},
    /* Zk17_AnimTree AnimActionState: 0 Stay, 1 Wake, 2 Move, 3 Stop, 4 Damage. */
    {[EA_STAY] = "Zk17_Stay", [EA_HERALD] = "Zk17_Wake", [EA_MOVE] = "Zk17_Move", [EA_BRAKE] = "Zk17_Stop",
     [EA_DAMAGE] = "Zk17_Damage", [EA_WEAK_START] = "Zk17_Damage", [EA_WEAK] = "Zk17_Stay"},
    /* Zk18_AnimTree AnimActionState: 0 Stay, 1 Open, 2 Close, 3 Charge (looping), 4 Damage. */
    {[EA_STAY] = "Zk18_Stay", [EA_OMEN] = "Zk18_Open", [EA_RETURN] = "Zk18_Close", [EA_WILD] = "Zk18_Charge",
     [EA_DAMAGE] = "Zk18_Damage", [EA_WEAK_START] = "Zk18_Damage", [EA_WEAK] = "Zk18_Stay"},
    /* Zk16_AnimTree AnimActionState: 0 Stay, 1 Walk, 2 RunHerald, 3 RunStart -> Run, 4 RunStop, 5 BackJumpUp ->
       BackJumpDown, 6 BackJumpLanding, 7 Fall, 8 FallLanding, 9 Damage. */
    {[EA_STAY] = "Zk16_Stay", [EA_MOVE] = "Zk16_Walk", [EA_TURN] = "Zk16_Stay", [EA_HERALD] = "Zk16_RunHerald",
     [EA_MOVE_START] = "Zk16_RunStart", [EA_WILD] = "Zk16_Run", [EA_BRAKE] = "Zk16_RunStop",
     [EA_BACK_START] = "Zk16_BackJumpUp", [EA_BACK] = "Zk16_BackJumpDown", [EA_BACK_STOP] = "Zk16_BackJumpLanding",
     [EA_FALL] = "Zk16_Fall", [EA_LAND] = "Zk16_FallLanding", [EA_DAMAGE] = "Zk16_Damage",
     [EA_WEAK_START] = "Zk16_Damage", [EA_WEAK] = "Zk16_Stay"},
    /* Zk25_AnimTree AnimActionState: 0 Stay, 1 AttackOmen, 2 Attack, 3/4 Reversal, 5 Search, 6 SearchQuit, 7 Damage. */
    {[EA_STAY] = "Zk25_Stay", [EA_HERALD] = "Zk25_Serch", [EA_OMEN] = "Zk25_AttackOmen", [EA_ATTACK] = "Zk25_Attack",
     [EA_RETURN] = "Zk25_SerchQuit", [EA_DAMAGE] = "Zk25_Damage", [EA_WEAK_START] = "Zk25_Damage",
     [EA_WEAK] = "Zk25_Stay", [EA_TURN] = "Zk25_Reverse1"},
    {[EA_STAY] = "Bs03bit_Stay", [EA_MOVE] = "Bs03bit_Move", [EA_OMEN] = "Bs03bit_Open",
     [EA_ATTACK] = "Bs03bit_Rotation", [EA_DAMAGE] = "Bs03bit_Stay", [EA_WEAK] = "Bs03bit_Stay"},
    /* Bs03_BarrierBitAnimTree AnimActionState: Stay, Open (OpenStart then Open), Opened, Damage. */
    {[EA_STAY] = "Bs03bit_BarrierStay", [EA_OMEN] = "Bs03bit_BarrierOpenStart", [EA_DAMAGE] = "Bs03bit_BarrierDamage",
     [EA_WEAK] = "Bs03bit_BarrierOpen"},
    /* Zk13_AnimTree AnimActionState: 0 Stay, 1 Move, 2 Node_Exit_Herald, 3 Node_Exit, 4 Damage. */
    {[EA_STAY] = "Zk13_Stay", [EA_MOVE] = "Zk13_Move", [EA_OMEN] = "Zk13_ExitHerald", [EA_ATTACK] = "Zk13_Exit",
     [EA_DAMAGE] = "Zk13_Damage", [EA_WEAK] = "Zk13_Move"},
    /* Zk14: 0 Stay, 1 Node_Open, 2 Fall, 3 FallLanding, 4 Move. */
    {[EA_STAY] = "Zk14_Stay", [EA_OMEN] = "Zk14_Open", [EA_FALL] = "Zk14_Fall", [EA_LAND] = "Zk14_FallLanding",
     [EA_MOVE] = "Zk14_Move", [EA_DAMAGE] = "Zk14_Damage", [EA_WEAK] = "Zk14_Move"},
    /* Zk15: 0 Stay, 1 Big (the armour grows while it moves), 2 Node_Damage. */
    {[EA_STAY] = "Zk15_Stay", [EA_MOVE] = "Zk15_Big", [EA_DAMAGE] = "Zk15_Damage", [EA_WEAK] = "Zk15_Stay"},
    /* Bs16 Parent (Body2/Blue) / Child (Body1/Red): entry1 falling, entry2 the rise, then neutral / Before / ready
       per SmashType, Swing01 (wind-up), Swing02 (follow-through). Charged Before names are truncated to 31 bytes. */
    {[EA_BACK] = "Bs16_Blue_ChargeStay_Upper", [EA_BACK_START] = "Bs16_Blue_ChargeStay_Lower",
     [EA_BRAKE] = "Bs16_Blue_Charge_UpperSwing01", [EA_DEFENSE] = "Bs16_Blue_Charge_UpperSwing02",
     [EA_MOVE_START] = "Bs16_Blue_Charge_LowerSwing01", [EA_BACK_STOP] = "Bs16_Blue_Charge_LowerSwing02",
     [EA_STAY] = "Bs16_Blue_Stay", [EA_MOVE] = "Bs16_Blue_Stay", [EA_FALL] = "Bs16_Blue_entry1",
     [EA_LAND] = "Bs16_Blue_entry2", [EA_HERALD] = "Bs16_Blue_Stay_Upper", [EA_OMEN] = "Bs16_Blue_Stay_Lower",
     [EA_ATTACK] = "Bs16_Blue_UpperSwing01", [EA_WILD] = "Bs16_Blue_UpperSwing02",
     [EA_DROP_OMEN] = "Bs16_Blue_LowerSwing01", [EA_DROP] = "Bs16_Blue_LowerSwing02",
     [EA_BS16_BEFORE_UPPER] = "Bs16_Blue_Stay_Upper_Before", [EA_BS16_BEFORE_LOWER] = "Bs16_Blue_Stay_Lower_Before",
     [EA_BS16_CHARGE_BEFORE_UPPER] = "Bs16_Blue_ChargeStay_Upper_Befo",
     [EA_BS16_CHARGE_BEFORE_LOWER] = "Bs16_Blue_ChargeStay_Lower_Befo",
     [EA_DAMAGE] = "Bs16_Blue_Damage", [EA_WEAK_START] = "Bs16_Blue_Damage", [EA_WEAK] = "Bs16_Blue_Damage"},
    {[EA_BACK] = "Bs16_Red_ChargeStay_Upper", [EA_BACK_START] = "Bs16_Red_ChargeStay_Lower",
     [EA_BRAKE] = "Bs16_Red_Charge_UpperSwing01", [EA_DEFENSE] = "Bs16_Red_Charge_UpperSwing02",
     [EA_MOVE_START] = "Bs16_Red_Charge_LowerSwing01", [EA_BACK_STOP] = "Bs16_Red_Charge_LowerSwing02",
     [EA_STAY] = "Bs16_Red_Stay", [EA_MOVE] = "Bs16_Red_Stay", [EA_FALL] = "Bs16_Red_entry1",
     [EA_LAND] = "Bs16_Red_entry2", [EA_HERALD] = "Bs16_Red_Stay_Upper", [EA_OMEN] = "Bs16_Red_Stay_Lower",
     [EA_ATTACK] = "Bs16_Red_UpperSwing01", [EA_WILD] = "Bs16_Red_UpperSwing02",
     [EA_DROP_OMEN] = "Bs16_Red_LowerSwing01", [EA_DROP] = "Bs16_Red_LowerSwing02", [EA_DAMAGE] = "Bs16_Red_Damage",
     [EA_BS16_BEFORE_UPPER] = "Bs16_Red_Stay_Upper_Before", [EA_BS16_BEFORE_LOWER] = "Bs16_Red_Stay_Lower_Before",
     [EA_BS16_CHARGE_BEFORE_UPPER] = "Bs16_Red_ChargeStay_Upper_Befor",
     [EA_BS16_CHARGE_BEFORE_LOWER] = "Bs16_Red_ChargeStay_Lower_Befor",
     [EA_WEAK_START] = "Bs16_Red_Damage", [EA_WEAK] = "Bs16_Red_Damage"},
    /* MN9Bs02MiddleBossPawn AnimActionState: 0 StaySpecial, 1 jump, 3 landing, 4 FrozenShotHerald / Shot / Return. */
    {[EA_STAY] = "Bs02_StaySpecial", [EA_FALL] = "Bs02_JumpDown", [EA_LAND] = "Bs02_JumpLanding",
     [EA_OMEN] = "Bs02_FrozenShotHerald", [EA_ATTACK] = "Bs02_FrozenShot", [EA_RETURN] = "Bs02_FrozenShotReturn",
     [EA_WILD] = "Bs02_JumpStart", [EA_DAMAGE] = "Bs02_Stay", [EA_WEAK] = "Bs02_Stay"},
    /* Zk31 AnimActionState: 0 Stay, 1 AttackHerald, 2 Attack, 3 AttackEnd, 4 Damage. */
    {[EA_STAY] = "Zk31_Stay", [EA_MOVE] = "Zk31_Stay", [EA_OMEN] = "Zk31_AttackHerald", [EA_ATTACK] = "Zk31_Attack",
     [EA_RETURN] = "Zk31_AttackEnd", [EA_DAMAGE] = "Zk31_Damage", [EA_WEAK_START] = "Zk31_Damage",
     [EA_WEAK] = "Zk31_Stay"},
    /* Zk32 AnimActionState: 0 StayA, 1 StayB, 2/3 JumpHeraldA/B, 4/5 JumpUpA/B, 6 JumpDown, 7 Landing, 8 Damage. */
    {[EA_STAY] = "Zk32_StayA", [EA_MOVE] = "Zk32_StayB", [EA_HERALD] = "Zk32_JumpHeraldA",
     [EA_OMEN] = "Zk32_JumpHeraldB", [EA_WILD] = "Zk32_JumpUpA", [EA_ATTACK] = "Zk32_JumpUpB",
     [EA_FALL] = "Zk32_JumpDown", [EA_LAND] = "Zk32_JumpLanding", [EA_DAMAGE] = "Zk32_Damage",
     [EA_WEAK_START] = "Zk32_Damage", [EA_WEAK] = "Zk32_StayB"},
    {[EA_STAY] = "Zk32_StayA"},
    /* Zk33 (Zk01_Tree layout); the _AF_Purge set replaces them once the armour is off (SwapAnim). */
    {"Zk33_Stay", "Zk33_Run", "Zk33_RunStop", "Zk33_AttackOmen", "Zk33_Attack", "Zk33_AttackReturn", "Zk33_Damage",
     NULL, NULL, "Zk33_JumpDown", "Zk33_Landing", NULL, NULL, NULL, NULL, NULL, NULL, NULL, "Zk33_Defense", NULL},
    /* Zk10_AnimTree AnimActionState: Stay, Move*; FlameHerald (its own node: the bar overlay), Rotation, Damage. */
    {[EA_STAY] = "Zk10_Stay", [EA_MOVE] = "Zk10_MoveLeft", [EA_BACK] = "Zk10_MoveRight", [EA_WILD] = "Zk10_MoveUp",
     [EA_FALL] = "Zk10_MoveDown", [EA_OMEN] = "Zk10_FlameHerald", [EA_OVERLAY] = "Zk10_FlameHerald",
     [EA_TURN] = "Zk10_Rotation", [EA_DAMAGE] = "Zk10_Damage", [EA_WEAK_START] = "Zk10_Damage", [EA_WEAK] = "Zk10_Stay"},
    /* MN9Zk11Pawn AnimSeqNode[0..9]: Stay, JumpHerald, JumpUp, JumpDown, JumpLanding, AttackSet, AttackLaunch,
       AttackEnd, Damage, AttackHerald. */
    {[EA_STAY] = "Zk11_Stay", [EA_HERALD] = "Zk11_JumpHerald", [EA_WILD] = "Zk11_JumpUp", [EA_FALL] = "Zk11_JumpDown",
     [EA_LAND] = "Zk11_JumpLanding", [EA_BRAKE] = "Zk11_AttackSet", [EA_ATTACK] = "Zk11_AttackLaunch",
     [EA_RETURN] = "Zk11_AttackEnd", [EA_DAMAGE] = "Zk11_Damage", [EA_OMEN] = "Zk11_AttackHerald",
     [EA_WEAK_START] = "Zk11_Damage", [EA_WEAK] = "Zk11_Stay"},
    {[EA_STAY] = "ZK12_Stay", [EA_HERALD] = "Zk12_FollowHerald", [EA_MOVE_START] = "Zk12_FollowMoveStart",
     [EA_MOVE] = "Zk12_FollowMove", [EA_WILD] = "Zk12_JumpUp", [EA_FALL] = "Zk12_Fall", [EA_LAND] = "Zk12_JumpLanding",
     [EA_ATTACK] = "Zk12_KnockBack", [EA_TURN] = "Zk12_ReversalBefore", [EA_RETURN] = "Zk12_ReversalBehind",
     [EA_DAMAGE] = "Zk12_Damage", [EA_WEAK_START] = "Zk12_EscapeHeraldRotation", [EA_DROP_OMEN] = "Zk12_EscapeMoveHerald",
     [EA_BACK_START] = "Zk12_EscapeMoveStart", [EA_BACK] = "Zk12_EscapeMove", [EA_WEAK] = "Zk12_EscapeMove"},
    {[EA_STAY] = "Zk27_Stay", [EA_MOVE] = "Zk27_Stay", [EA_BRAKE] = "Zk27_Stop",
     [EA_HERALD] = "Zk27_Search", [EA_OMEN] = "Zk27_AttackHerald", [EA_ATTACK] = "Zk27_Attack",
     [EA_RETURN] = "Zk27_AttackReaction", [EA_BACK_START] = "Zk27_CatchHerald", [EA_BACK] = "Zk27_Catch",
     [EA_BACK_STOP] = "Zk27_CatchReaction", [EA_DAMAGE] = "Zk27_Damage", [EA_WEAK] = "Zk27_Stay"},
    {[EA_STAY] = "Zk27_SL_Stay", [EA_OMEN] = "Zk27_SL_AttackHerald1", [EA_HERALD] = "Zk27_SL_AttackHerald2",
     [EA_ATTACK] = "Zk27_SL_Attack", [EA_RETURN] = "Zk27_SL_Depot"},
    {[EA_STAY] = "Zk27_SL_Stay", [EA_OMEN] = "Zk27_SL_AttackHerald1", [EA_HERALD] = "Zk27_SL_AttackHerald2",
     [EA_ATTACK] = "Zk27_SL_Attack", [EA_RETURN] = "Zk27_SL_Depot"},
    {[EA_STAY] = "Zk26_Stay", [EA_MOVE] = "Zk26_Stay", [EA_TURN] = "Zk26_Rotation",
     [EA_OMEN] = "Zk26_SeparationHerald", [EA_ATTACK] = "Zk26_Separation", [EA_RETURN] = "Zk26_Stick",
     [EA_BACK_STOP] = "Zk26_StickEnd", [EA_DAMAGE] = "Zk26_Damage", [EA_WEAK] = "Zk26_Stay"},
    {[EA_STAY] = "Zk26_Stay", [EA_MOVE] = "Zk26_Stay", [EA_TURN] = "Zk26_Rotation",
     [EA_OMEN] = "Zk26_SeparationHerald", [EA_ATTACK] = "Zk26_Separation", [EA_RETURN] = "Zk26_Stick",
     [EA_BACK_STOP] = "Zk26_StickEnd", [EA_DAMAGE] = "Zk26_Damage", [EA_WEAK] = "Zk26_Stay"},
    /* Zk50_Long_AnimTree / Zk50_Short_AnimTree: StickStay, Swing (SwayStart then StayA) and the background loops;
       the short tentacle's clips take the TURN / OMEN / RETURN slots. */
    {[EA_STAY] = "Zk50_StayB_Long", [EA_MOVE_START] = "Zk50_SwayStart_Long", [EA_MOVE] = "Zk50_StayA_Long",
     [EA_TURN] = "Zk50_StayB_Short", [EA_OMEN] = "Zk50_SwayStart_Short", [EA_RETURN] = "Zk50_StayA_Short",
     [EA_BACK] = "Zk50_VsRayStay_A", [EA_BACK_START] = "Zk50_VsRayStay_B", [EA_BACK_STOP] = "Zk50_VsRayStay_C"},
    {[EA_STAY] = "Zk50_Bouncing_JumpDown_A", [EA_WILD] = "Zk50_Bouncing_JumpUp_A",
     [EA_HERALD] = "Zk50_Bouncing_JumpUp_B", [EA_ATTACK] = "Zk50_Bouncing_JumpUp_C",
     [EA_FALL] = "Zk50_Bouncing_JumpDown_A", [EA_LAND] = "Zk50_Bouncing_JumpDown_B",
     [EA_DROP] = "Zk50_Bouncing_JumpDown_C", [EA_DAMAGE] = "Zk50_Damage", [EA_WEAK] = "Zk50_Bouncing_JumpDown_A"},
    {[EA_STAY] = "Zk51_Stay", [EA_ATTACK] = "Zk51_Attack", [EA_BACK] = "Zk51_KnockBack", [EA_DAMAGE] = "Zk51_Damage",
     [EA_WILD] = "ZK51_AttackAnother", [EA_TURN] = "ZK51_FrontStay", [EA_MOVE] = "ZK51_Move",
     [EA_RETURN] = "Zk51_Return", [EA_WEAK] = "Zk51_RoundStay", [EA_MOVE_START] = "Zk51_MovetoStage"},
    {[EA_STAY] = "Zk52_Stay", [EA_MOVE] = "Zk52_Chase", [EA_WILD] = "Zk52_JumpUp", [EA_HERALD] = "Zk52_JumpTop",
     [EA_FALL] = "Zk52_JumpDown", [EA_LAND] = "Zk52_JumpLanding", [EA_DAMAGE] = "Zk52_Damage",
     [EA_WEAK_START] = "Zk52_Down", [EA_WEAK] = "Zk52_DownLoop", [EA_TURN] = "Zk52_ReversalBefore",
     [EA_RETURN] = "Zk52_ReversalBehind"},
    {[EA_STAY] = "Zk19_Stop_Stay", [EA_MOVE] = "Zk19_Stay", [EA_MOVE_START] = "Zk19_Start_Gain",
     [EA_BACK_START] = "Zk19_Start_Fall", [EA_BACK_STOP] = "Zk19_Stop_Gain", [EA_BRAKE] = "Zk19_Stop_Fall",
     [EA_HERALD] = "Zk19_DigOver_Herald", [EA_WILD] = "Zk19_DigOver", [EA_OMEN] = "Zk19_DigUnder_Herald",
     [EA_ATTACK] = "Zk19_DigUnder_", [EA_DAMAGE] = "Zk19_Damage", [EA_WEAK] = "Zk19_Stay"},
    {[EA_STAY] = "Zk20_Stay", [EA_OMEN] = "Zk20_AttackHerald", [EA_ATTACK] = "Zk20_AttackShoot",
     [EA_DAMAGE] = "Zk20_Damage", [EA_TURN] = "Zk20_ReversalBefore", [EA_TURN_REV] = "Zk20_ReversalBehind",
     [EA_RETURN] = "Zk20_AttackReload", [EA_WEAK_START] = "Zk20_Damage", [EA_WEAK] = "Zk20_Stay"},
    {[EA_STAY] = "Zk21_Stay", [EA_MOVE_START] = "Zk21_EntranceJumpUp", [EA_DROP_OMEN] = "Zk21_EntranceJumpTop",
     [EA_DROP] = "Zk21_EntranceJumpDown", [EA_LAND] = "Zk21_EntranceJumpLanding", [EA_WILD] = "Zk21_HignJumpUp",
     [EA_HERALD] = "Zk21_HignJumpTop", [EA_FALL] = "Zk21_HignJumpDown", [EA_BACK_STOP] = "Zk21_HignJumpLanding",
     [EA_MOVE] = "Zk21_LowJumpUp", [EA_TURN] = "Zk21_LowJumpTop", [EA_TURN_REV] = "Zk21_LowJumpDown",
     [EA_RETURN] = "Zk21_LowJumpLanding", [EA_ATTACK] = "Zk21_BombExpansion01", [EA_OMEN] = "Zk21_J_BombExpansion01",
     [EA_WEAK_START] = "Zk21_Destabilizing_Start", [EA_WEAK] = "Zk21_Destabilizing", [EA_DAMAGE] = "Zk21_Damage"},
    /* Zk34_AnimTree AnimActionState: Stay, SearchStart, Search, SearchStartActive, SearchActive (the moving
       guards), Turn1 / Turn2, Find, DashStart, Dash, AttackHerald, Attack, AttackReturn, Damage, HitShell, Repair,
       RepairReturn. */
    {[EA_STAY] = "Zk34_Stay", [EA_MOVE_START] = "Zk34_SearchStart", [EA_MOVE] = "Zk34_Search",
     [EA_BACK_START] = "Zk34_SearchStart_activ", [EA_BACK] = "Zk34_Search_activ", [EA_TURN] = "Zk34_Turn1",
     [EA_TURN_REV] = "Zk34_Turn2", [EA_HERALD] = "Zk34_Find", [EA_DROP_OMEN] = "Zk34_DashStart", [EA_DROP] = "Zk34_Dash",
     [EA_OMEN] = "Zk34_AttackHerald", [EA_ATTACK] = "Zk34_Attack", [EA_RETURN] = "Zk34_AttackReturn",
     [EA_DAMAGE] = "Zk34_Damage", [EA_DEFENSE] = "Zk34_HitShell", [EA_WEAK] = "Zk34_Repair",
     [EA_BACK_STOP] = "Zk34_PepairReturn"},
    {[EA_STAY] = "Gm46_Stay", [EA_DAMAGE] = "Gm46_Hit", [EA_WEAK] = "Gm46_Stay"},
    /* Zk40_AnimTree_S / _M / _L: Stay, Node_Wake (8ShapedStart / HomingStart), the move loops, Node_Turn /
       Node_Turn_Rev (Reversal, the second backwards), Node_Damage. */
    {[EA_STAY] = "Zk40_Stay", [EA_HERALD] = "Zk40_8ShapedStart", [EA_MOVE] = "Zk40_8ShapedLoop",
     [EA_MOVE_START] = "Zk40_HomingStart", [EA_BACK] = "Zk40_HomingLoop", [EA_TURN] = "Zk40_Reversal",
     [EA_TURN_REV] = "Zk40_Reversal", [EA_DAMAGE] = "ZK40_Damage", [EA_WEAK] = "Zk40_Stay"},
    {[EA_STAY] = "Zk40_Stay", [EA_HERALD] = "Zk40_8ShapedStart", [EA_MOVE] = "Zk40_8ShapedLoop",
     [EA_MOVE_START] = "Zk40_HomingStart", [EA_BACK] = "Zk40_HomingLoop", [EA_TURN] = "Zk40_Reversal",
     [EA_TURN_REV] = "Zk40_Reversal", [EA_DAMAGE] = "ZK40_Damage", [EA_WEAK] = "Zk40_Stay"},
    {[EA_STAY] = "Zk40_Stay", [EA_HERALD] = "Zk40_8ShapedStart", [EA_MOVE] = "Zk40_8ShapedLoop",
     [EA_MOVE_START] = "Zk40_HomingStart", [EA_BACK] = "Zk40_HomingLoop", [EA_TURN] = "Zk40_Reversal",
     [EA_TURN_REV] = "Zk40_Reversal", [EA_DAMAGE] = "ZK40_Damage", [EA_WEAK] = "Zk40_Stay"},
    /* Zk36_AnimTree AnimActionState: Stay (StaySeqState Normal / AttackAfter / EyeBreakAfter), Attack (Herald01 then
       Herald02 looping, Attack), Catch, Sight_Damage, Death (Damage; the forced battle's Damage_Short). */
    {[EA_STAY] = "Zk36_Stay", [EA_BACK] = "Zk36_Stay_Attacked", [EA_WEAK] = "Zk36_Stay_Damaged",
     [EA_OMEN] = "Zk36_AttackHerald01", [EA_HERALD] = "Zk36_AttackHerald02", [EA_ATTACK] = "Zk36_Attack",
     [EA_RETURN] = "Zk36_Catch", [EA_DAMAGE] = "Zk36_Sight_Damage", [EA_FALL] = "Zk36_Damage",
     [EA_LAND] = "Zk36_Damage_Short"},
    {NULL},
    /* Zk35_AnimTree AnimActionState 0..11: Stay, EntranceUp, EntranceTop / Down, EntranceLanding, ApproachSet,
       ApproachMoveHerald, ApproachMove, ApproachMoveEnd, KnockBack / KnockBackReturn, WireUp, WireTop / WireDown,
       ApproachSetLoop. */
    {[EA_STAY] = "Zk35_Stay", [EA_MOVE_START] = "Zk35_EntranceUp", [EA_TURN] = "Zk35_EntranceTop",
     [EA_TURN_REV] = "Zk35_EntranceDown", [EA_LAND] = "Zk35_EntranceLanding", [EA_OMEN] = "Zk35_ApproachSet",
     [EA_HERALD] = "Zk35_ApproachMoveHerald", [EA_ATTACK] = "Zk35_ApproachMove", [EA_RETURN] = "Zk35_ApproachMoveEnd",
     [EA_DAMAGE] = "Zk35_KnockBack", [EA_BACK_STOP] = "Zk35_KnockBackReturn", [EA_WILD] = "Zk35_WireUp",
     [EA_FALL] = "Zk35_WireTop", [EA_DROP] = "Zk35_WireDown", [EA_BACK] = "Zk35_ApproachSetLoop"},
    /* Zk43_AnimTree: Zk43_Stay, AnimActionState 1 Zk43_Reaction (NotifyTakeHit), the M_Prop branch Zk43_PropellerRot. */
    {[EA_STAY] = "Zk43_Stay", [EA_DAMAGE] = "Zk43_Reaction", [EA_WEAK] = "Zk43_Stay",
     [EA_OVERLAY] = "Zk43_PropellerRot"},
};
static const char *const ZK09_UNDER[EA_COUNT] = {
    [EA_STAY] = "Zk09_StayUnder", [EA_MOVE_START] = "Zk09_MoveStart_gain", [EA_MOVE] = "Zk09_Move_gain",
    [EA_BRAKE] = "Zk09_MoveStop_gain", [EA_RETURN] = "Zk09_Caution_Under", [EA_OMEN] = "Zk09_AttackHerald_under",
    [EA_ATTACK] = "Zk09_Attack_under", [EA_DAMAGE] = "Zk09_Damage", [EA_WEAK] = "Zk09_StayOver"};
/* -1: one-shot played backwards (see enemy_pose). */
static const int LOOPS[EA_COUNT] = {1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1, -1, 0, 0, 0, 0, 0, 1, 0, 0};

static int anim_loop(int type, int anim) {
    if (type == ENEMY_ZK06 && anim == EA_ATTACK) return 1;   /* Zk06_AttackLoop */
    if (type == ENEMY_ZK06 && anim == EA_TURN_REV) return 0; /* Zk06_Turn2 plays forwards */
    if (type == ENEMY_ZK06 && anim == EA_TURN) return 0;
    if (type == ENEMY_ZK01 && anim == EA_TURN) return 0;     /* Zk01_RunStop */
    if ((type == ENEMY_ZK03 || type == ENEMY_ZK23 || type == ENEMY_ZK24) && anim == EA_TURN) return 0;
    if (type == ENEMY_ZK22 && anim == EA_BACK) return 0;     /* Zk22_MissileAttackReturn */
    if (type == ENEMY_ZK24 && anim == EA_WEAK) return 0;     /* the collapsed pose holds */
    if (type == ENEMY_BS02 && (anim == EA_WILD || anim == EA_OMEN)) return 0;
    if (type == ENEMY_BS16P || type == ENEMY_BS16C) {
        if (anim == EA_HERALD || anim == EA_OMEN || anim == EA_BACK || anim == EA_BACK_START) return 1;  /* ready */
        if (anim == EA_FALL || anim == EA_WILD || anim == EA_WEAK) return 0;
    }
    if (type == ENEMY_ZK13 && anim == EA_ATTACK) return 1;   /* Zk13_Exit loops while it flies */
    if (type == ENEMY_ZK14 && anim == EA_FALL) return 0;     /* Node_Fall holds the last pose through landing */
    if (type == ENEMY_ZK15 && anim == EA_MOVE) return 0;
    if (type == ENEMY_ZK50) return anim == EA_MOVE || anim == EA_RETURN || anim == EA_BACK || anim == EA_BACK_START ||
                                   anim == EA_BACK_STOP;
    if (type == ENEMY_ZK50H) return 0;
    if (type == ENEMY_ZK51) return anim != EA_BACK && anim != EA_DAMAGE;
    if (type == ENEMY_ZK52) return anim == EA_STAY || anim == EA_MOVE || anim == EA_WEAK;
    if (type == ENEMY_ZK19) return anim == EA_STAY || anim == EA_MOVE || anim == EA_WILD || anim == EA_ATTACK || anim == EA_WEAK;
    if (type == ENEMY_ZK20) return anim == EA_STAY || anim == EA_RETURN || anim == EA_WEAK;
    if (type == ENEMY_ZK21) return anim == EA_STAY || anim == EA_WEAK;
    if (type == ENEMY_ZK34)
        return anim == EA_STAY || anim == EA_MOVE || anim == EA_BACK || anim == EA_DROP || anim == EA_WEAK;
    if (type == ENEMY_GM46) return anim == EA_STAY || anim == EA_WEAK;
    if (type >= ENEMY_ZK40S && type <= ENEMY_ZK40L)
        return anim == EA_STAY || anim == EA_MOVE || anim == EA_BACK || anim == EA_WEAK ? 1 : anim == EA_TURN_REV ? -1 : 0;
    if (type == ENEMY_ZK36) return anim == EA_STAY || anim == EA_BACK || anim == EA_WEAK || anim == EA_HERALD;
    if (type == ENEMY_ZK35) return anim == EA_STAY || anim == EA_BACK;
    return LOOPS[anim];
}
/* Zk07_AnimTree AnimProppellerState children (ChangeProppellerAnimActionState 0..2). */
static const char *const ZK07_PROPELLERS[3] = {"Zk07_Proppeller1", "Zk07_Proppeller2", "Zk07_Proppeller3"};

void enemy_prepare_materials(Character *c, int type) {
    if (type != ENEMY_ZK07) return;
    /* Exports with photon glow (MN9C v5) carry the real materials. */
    for (uint32_t i = 0; i < c->section_count; i++)
        if (c->sections[i].photon[0] != 0.0f || c->sections[i].photon[1] != 0.0f || c->sections[i].photon[2] != 0.0f)
            return;
    /* The shared exporter used Beck's PlayerBase cutout rule on Model_Materials.Base/Glass.
       In the old Zk07 file the resulting body alpha is only 0..89: every fragment is discarded.
       Use an opaque approximation for this model (including its glass shell); do not change Beck
       or Zk08. Repair every mip before upload, including the alpha-blended shader fallback. */
    for (uint32_t i = 0; i < c->texture_count; i++) {
        LevelTexture *t = &c->textures[i];
        if (t->format != TEX_RGBA8) continue;
        uint8_t *data = (uint8_t *)t->data;
        for (size_t p = 3; p < t->size; p += 4) data[p] = 255;
    }
    for (uint32_t i = 0; i < c->section_count; i++)
        c->sections[i].flags &= ~(uint32_t)(BATCH_MASKED | BATCH_BLENDED);
    /* Zk07 section 2 is Zk07_Glass1 -> Model_Materials.Materials.Glass:
       BLEND_Translucent, not masked. Refraction is not supported yet; use a
       conservative translucent approximation only for its separate glass texture. */
    if (c->section_count == 3) {
        CharSection *glass = &c->sections[2];
        const int t = glass->diffuse;
        if (t >= 0 && (uint32_t)t < c->texture_count && t != c->sections[0].diffuse && t != c->sections[1].diffuse) {
            LevelTexture *tex = &c->textures[t];
            if (tex->format == TEX_RGBA8) {
                uint8_t *data = (uint8_t *)tex->data;
                for (size_t p = 3; p < tex->size; p += 4) data[p] = 90;
                glass->flags |= BATCH_ALPHA;
            }
        }
    }
}

static void add_event(Enemies *s, int type, int enemy, int bullet, float y, float z) {
    if (s->event_count >= (int)(sizeof(s->events) / sizeof(s->events[0]))) return;
    const int terminal = type == EEV_BULLET_HIT || type == EEV_BULLET_VANISH || type == EEV_ZK30_BREAK;
    const EnemyBullet *shot = bullet >= 0 && bullet < ENEMY_MAX_BULLETS && (type == EEV_FIRE || type == EEV_SHIELD || terminal)
        ? &s->bullets[bullet] : NULL;
    s->events[s->event_count++] = (EnemyEvent){
        type, enemy, bullet, {shot ? shot->pos[0] : s->plane_x, y, z}, 0,
        terminal && shot ? shot->fx_kind : BULLET_FX_NORMAL, {0, 0}
    };
}

void enemies_bs16_appear(Enemies *s, const float note[2]) {
    add_event(s, EEV_BS16_APPEAR, -1, -1, note[0], note[1]);
}

static void set_anim(const Enemies *s, Enemy *e, int anim) {
    if (e->anim == anim) return;
    e->from = e->to;
    e->blend = 0.0f;
    int clip = s->clips[e->type][anim];
    if (e->type == ENEMY_ZK09 && e->mount_under) clip = s->zk09_under[anim];
    if (e->type == ENEMY_ZK33 && !e->armor && s->zk33_purge[anim] >= 0) clip = s->zk33_purge[anim];
    if (e->type == ENEMY_ZK06 && e->carry >= 0) {  /* bIsCarrying picks the Take* children */
        if (anim == EA_STAY) clip = s->take[0];
        else if (anim == EA_MOVE) clip = s->take[1];
        else if (anim == EA_TURN) clip = s->take[2];
        else if (anim == EA_TURN_REV) clip = s->take_turn_rev;
        else if (anim == EA_MOVE_START) clip = s->take_move_start;
        else if (s->e[e->carry].type == ENEMY_DRUM && (anim == EA_DROP_OMEN || anim == EA_DROP))
            clip = s->take_drum[anim == EA_DROP];
    }
    e->to = (AnimLayer){clip, 0.0f, anim_loop(e->type, anim)};
    e->anim = anim;
    e->anim_rate = 1.0f;
    if (enemy_zk50_background(e) && anim == EA_STAY) {
        e->to = (AnimLayer){s->clips[ENEMY_ZK50][EA_BACK + (e->variant & 7) - 4], 0.0f, 1};
        // PostInitAnimTree samples RandRange(.8, 1.2). Key it to placement, independent of combat RNG.
        uint32_t seed;
        memcpy(&seed, &e->spawn_y, sizeof(seed));
        seed = (seed ^ (seed >> 16)) * 0x7feb352du;
        seed = (seed ^ (seed >> 15)) * 0x846ca68bu;
        e->anim_rate = .8f + .4f * ((seed >> 16) / 65535.0f);
    }
}

static void restart_anim(const Enemies *s, Enemy *e, int anim) {
    e->anim = -1;
    set_anim(s, e, anim);
}

/* MN9Zk52Pawn.GetFootStepSoundByMeshType: the material below the pawn selects the wire cue in playback. */
static void zk52_footstep_notifies(Enemies *s, const Enemy *e, float next) {
    static const int cue_by_leg_type[] = {1, 2, 3, 3, 4, 3, 2};
    const uint32_t leg_type = (uint32_t)e->head - 1u;  /* InitLeg(false) sets all four legs to the same type. */
    const Character *c = s->models[ENEMY_ZK52];
    const int clip = e->to.clip;
    const double before = e->to.time;
    if (!e->alive || !(next > before) || !isfinite(next) || leg_type >= sizeof(cue_by_leg_type) / sizeof(*cue_by_leg_type) ||
        !c || clip < 0 || (uint32_t)clip >= c->clip_count || !c->extra || c->extra_size < 12 ||
        memcmp(c->extra, "MN9f", 4)) return;

    uint32_t version, groups, count = 0;
    memcpy(&version, c->extra + 4, 4);
    memcpy(&groups, c->extra + 8, 4);
    if (version != 1) return;
    const uint8_t *p = c->extra + 12, *end = c->extra + c->extra_size;
    const uint8_t *times = NULL;
    for (uint32_t k = 0; k < groups && end - p >= 36; k++) {
        memcpy(&count, p + 32, 4);
        if (count > (size_t)(end - p - 36) / 4) return;
        if (!strncmp((const char *)p, c->clips[clip].name, 32)) {
            times = p + 36;
            break;
        }
        p += 36 + (size_t)count * 4;
    }
    if (!times || !count) return;

    const double length = character_clip_length(c, clip);
    if (!(length > 0) || !isfinite(length)) return;
    /* The active layer advances monotonically until restarted. Visit each crossed loop in playback order. */
    const int limit = (int)(sizeof(s->events) / sizeof(s->events[0]));
    double cycle = e->to.loop ? floor(before / length) * length : 0.0;
    for (; cycle <= next; cycle += length) {
        for (uint32_t n = 0; n < count; n++) {
            float offset;
            memcpy(&offset, times + (size_t)n * 4, 4);
            const double time = cycle + offset;
            if (!(time > before || (time == 0.0 && before == 0.0))) continue;
            if (time > next) break;
            if (s->event_count >= limit) return;
            s->events[s->event_count++] = (EnemyEvent){
                .type = EEV_ZK52_FOOTSTEP, .enemy = (int)(e - s->e), .bullet = -1,
                .pos = {s->plane_x + e->x, e->y, e->z}, .level = cue_by_leg_type[leg_type],
            };
        }
        if (!e->to.loop || cycle + length <= cycle) break;
    }
}

static int anim_done(const Enemies *s, const Enemy *e) {
    return e->to.time >= character_clip_length(s->models[e->type], e->to.clip);
}

/* ChangeProppellerAnimActionState: the rotor / lamp overlay restarts when its state changes. */
static void set_propeller(const Enemies *s, Enemy *e, int state) {
    if (e->type == ENEMY_ZK06) {
        const int clip = s->zk06_propellers[state ? 1 : 0];
        e->propeller = state;
        if (clip >= 0 && e->overlay.clip != clip) e->overlay = (AnimLayer){clip, 0.0f, 1};
        return;
    }
    if (e->type != ENEMY_ZK07 || s->propellers[state] < 0 || e->overlay.clip == s->propellers[state]) return;
    e->overlay = (AnimLayer){s->propellers[state], 0.0f, 1};
}

/* MN9Zk17Pawn.CalcLocation: BaseLocation + (vect(0,-1,0) >> Roll NowAngle) * Radius: 0 degrees is left of it (-Y),
   90 above. */
static float zk17_radius(const Enemy *e) { return e->param[0] > 0.0f ? e->param[0] : 200.0f; }
static void zk17_place(Enemy *e) {
    const float a = e->angle * 0.017453293f;
    e->y = e->base_y - cosf(a) * zk17_radius(e);
    e->z = e->base_z + sinf(a) * zk17_radius(e);
}

static int zk24_weaken_start(const Enemy *e) {
    return e->type == ENEMY_ZK24 && (e->variant & ZK24_WEAKEN_START);
}

static void spawn(const Enemies *s, Enemy *e) {
    const int zk24_sleep = e->type == ENEMY_ZK24 && (e->variant & ZK24_RAGDOLL_START) && !zk24_weaken_start(e);
    e->alive = 1;
    e->active = 0;
    e->blown = 0;
    e->y = e->spawn_y;
    e->z = e->spawn_z;
    e->x = e->spawn_x;
    e->story = e->spawn_x != 0.0f;
    /* A background Front Zk22 (fixed, LookDirection Front) acts there: its FrontTypeBullets fly across the plane. */
    if (e->story && e->type == ENEMY_ZK22 && ((e->variant >> 1) & 1) && ((e->variant >> 2) & 7) != 1 &&
        ((e->variant >> 2) & 7) != 2)
        e->story = 3;
    if (e->story && e->type == ENEMY_ZK11 && (e->variant & 1)) e->story = 3;
    e->vy = e->vz = e->ay = e->az = 0;
    e->facing = e->spawn_facing;
    e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
    e->health = INFO[e->type].health;
    if (enemy_is_bs16(e->type)) {
        e->bs16_pending = e->bs16_smash_attempted = e->bs16_center_jet = e->allow_charge = 0;
        e->bs16_heal = e->bs16_contact_grace = e->charge = e->cool = 0.0f;
        e->bs16_allow_smash = 1;
    }
    e->armor = e->type == ENEMY_ZK15 ? 1 : 0;  /* AppearType 0: Armor.CurrentLevel 1 */
    e->armor_scale = (float)e->armor;
    e->state = e->type == ENEMY_ZK03 ? EST_MOVE :
               e->type == ENEMY_ZK01 ? EST_FALL : zk24_sleep ? EST_GENERATE : EST_IDLE;
    e->state_time = e->cooldown = e->flash = e->weak_time = e->bob = 0;
    e->weak = e->check_turn = e->settled = e->wild = 0;
    e->barrier = e->attached = 0;
    e->aim = e->laser_length = 0.0f;
    e->roll = e->roll_speed = 0.0f;
    e->ragdoll = zk24_sleep ? 1.0f : 0.0f;
    memset(e->laser_from, 0, sizeof(e->laser_from));
    memset(e->laser_to, 0, sizeof(e->laser_to));
    memset(e->barrier_from, 0, sizeof(e->barrier_from));
    memset(e->barrier_to, 0, sizeof(e->barrier_to));
    e->phase = 0;
    e->wait = 0.0f;
    e->force_stop = e->no_weak_state = e->shots = e->start_move = e->shield_hit = 0;
    e->base_y = e->spawn_y;
    e->base_z = e->spawn_z;
    if (e->type == ENEMY_ZK27) {
        e->yaw = 0;
        e->z += 16.0f;
        if (!e->dont_move) e->z -= 200.0f * 1.73205f / 3.0f;
        e->shots = 1;
    }
    e->carry = -1;
    e->satellites[0] = e->satellites[1] = -1;
    e->trash = -1;
    /* MN9Zk23Pawn.PostBeginPlay: SpawnContainer (zk23_container.h drops it when the stage has no such crate). */
    e->container = e->type == ENEMY_ZK23;
    e->crate = -1;
    e->rider = e->throw_crate = e->dash = 0;
    e->grounded = e->type != ENEMY_ZK01 && e->type != ENEMY_ZK29 && e->type != ENEMY_ZK30 && e->type != ENEMY_ZK17;
    e->move_speed = e->shell_scale = e->shell_time = e->attack_sign = 0.0f;
    e->stopping = e->attack_ready = 0;
    if (e->type == ENEMY_ZK26) {
        e->yaw = 0;
        e->angle = e->charge = e->cool = 0;
        e->facing = e->variant & 2 ? -1 : 1;
        e->attack_ready = (e->variant >> 2) & 1;
    }
    e->shell_state = SHELL_NONE;
    if (e->type == ENEMY_ZK17) {  /* AdjustSet: FirstAngle (Right, Up, Left, Down) -> NowAngle = BaseAngle */
        static const float first[4] = {180.0f, 90.0f, 0.0f, 270.0f};
        e->angle = e->base_angle = first[e->variant & 3];
        zk17_place(e);
    }
    if (e->type == ENEMY_ZK16) {
        /* PostBeginPlay: SetTypeCeil -> bIsCeil, DesiredRoll 180, PHYS_Flying; bForceBattleType -> StateWaitWake. */
        e->attached = e->variant & 1;
        e->roll = e->attached ? 180.0f : 0.0f;
        e->drop_through = 0.0f;
        if (e->variant & 2) e->state = EST_GENERATE;
    }
    e->anim = -1;
    e->anim_rate = 1.0f;
    e->to = (AnimLayer){s->clips[e->type][EA_STAY], 0.0f, 1};
    set_anim(s, e, EA_STAY);
    e->from = e->to;
    e->blend = 1.0f;
    e->overlay = (AnimLayer){s->clips[e->type][EA_OVERLAY], 0.0f, 1};
    set_propeller(s, e, 0);
    if (e->type == ENEMY_ZK02) {  /* InitSpot: SpotType -> the surface it grows out of (ceiling, walls) */
        static const float up[4][2] = {{0.0f, 1.0f}, {0.0f, -1.0f}, {-1.0f, 0.0f}, {1.0f, 0.0f}};
        e->up_y = up[e->variant & 3][0];
        e->up_z = up[e->variant & 3][1];
        e->settled = 0;
    }
    if (zk24_sleep) set_anim(s, e, EA_WEAK);  /* StateSleep: lying collapsed */
    if (zk24_weaken_start(e)) {
        /* StateSleep.BeginState starts weakening instead of ragdoll; StateWeaken keeps AnimActionState Stay. */
        e->state = EST_WEAK;
        e->weak = 1;
        e->active = e->story != 0;  /* draw the off-plane placements without running combat for them */
    }
    e->alpha = e->type == ENEMY_ZK31 ? 0.0f : 1.0f;
    if (e->type == ENEMY_ZK33) {
        e->armor = 1;  /* CreateArmor */
        e->state = EST_FALL;
        e->grounded = 0;
    }
    if (e->type == ENEMY_GM46) {  /* StateIdling (hidden) until Beck is AllowRespawnDistance away */
        e->state = EST_GENERATE;
        e->grounded = 0;
    }
    /* Zk32: SelectHeadLots Rand(4) (a fixed pick per placement here), the background statues their HeadType. */
    if (e->type == ENEMY_ZK32) e->head = 1 + (int)((uint32_t)(e->spawn_y * 0.03125f) % 4u);
    e->head_debris = 0;
    if (e->type == ENEMY_ZK32BG) {
        e->head = 1 + (e->variant & 3);
        e->story = 1;
        e->yaw = 1.5707963f;  /* Rotation 0 + RotOrigin: the busts face the camera */
    }
    if (e->type == ENEMY_ZK32) {
        e->story = 0;  /* waits off-plane but still runs the approach AI */
        if (e->x != 0.0f)
            e->yaw = copysignf(1.5707963f, e->x);  /* InitBodyFace + mesh RotOrigin: face the play plane */
    }
    if (e->type == ENEMY_ZK10) {  /* InitSetup: SetFaceLR(true), flying, bars retracted */
        e->facing = 1;
        e->yaw = 0.0f;
        e->grounded = 0;
        e->shots = e->stopping = e->attack_ready = 0;
        e->charge = 0.0f;
        e->propeller = 1;  /* InitMoveDirection */
        e->overlay = (AnimLayer){s->clips[e->type][EA_OMEN], 0.0f, 0};
    }
    if (e->type == ENEMY_ZK12) {  /* StateHidden (FromRight / FromLeft); the fall types drop in at once */
        e->armor = 1;
        e->facing = (e->variant & 3) == 1 ? 1 : -1;
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
        e->state = (e->variant & 3) >= 2 ? EST_HERALD : EST_GENERATE;
        e->cooldown = 0.0f;
    }
    if (e->type == ENEMY_ZK50) {  /* hangs where InitSpot finds the ceiling (update_zk50); background ones idle */
        e->grounded = 0;
        e->base_y = e->y;
        e->base_z = e->z;
        e->state = EST_IDLE;
        e->story = (e->variant & 7) >= 4;
        if (e->story) set_anim(s, e, EA_STAY);
    }
    if (e->type == ENEMY_ZK51) {  /* StateInit at OutbreakLocation; EnemyType 0 waits in the background */
        e->grounded = 0;
        e->story = e->x != 0.0f ? 3 : 0;
        e->facing = -1;
        e->yaw = 3.14159265f;
        set_anim(s, e, (e->variant & 1) ? EA_TURN : EA_WEAK);
    }
    if (e->type == ENEMY_ZK52) {  /* InitSetup / InitLeg: Sewage hides at Zk52HidingOffset, Ground settles */
        e->head = 1 + (int)((uint32_t)(e->spawn_y * 0.03125f) % 4u);
        const int direction = (e->variant >> 1) & 3;
        e->facing = direction == 1 ? -1 : direction == 2 ? 1 : -1;
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
        e->base_y = e->spawn_y;
        e->base_z = e->spawn_z;
        if (e->variant & 1) {
            e->z = e->spawn_z + e->param[0];
            e->grounded = 0;
            e->state = EST_GENERATE;
        } else {
            e->grounded = 0;
            e->state = EST_FALL;
        }
    }
}

/* MN9N placements: v1 float3 Location; v2 appends i32 facing and u32 flags to each record. */
static void add_placed(Enemies *s, const Character *c, int type) {
    uint32_t head[3];
    if (!c || !c->extra || c->extra_size < sizeof(head)) return;
    memcpy(head, c->extra, sizeof(head));
    const size_t stride = head[1] == 1 ? 12u : 20u;
    if (memcmp(c->extra, "MN9N", 4) != 0 || (head[1] != 1 && head[1] != 2) ||
        head[2] > (c->extra_size - sizeof(head)) / stride) return;
    for (uint32_t i = 0; i < head[2] && s->count < ENEMY_MAX; i++) {
        float pos[3];
        const unsigned char *record = c->extra + sizeof(head) + i * stride;
        memcpy(pos, record, sizeof(pos));
        Enemy *e = &s->e[s->count++];
        e->type = type;
        e->spawn_y = pos[1];
        e->spawn_z = pos[2];
        e->spawn_facing = -1;  /* PostBeginPlay SetDirectionPlayer: Beck comes from -Y */
        if (head[1] == 2) {
            int32_t facing;
            uint32_t flags;
            memcpy(&facing, record + 12, 4);
            memcpy(&flags, record + 16, 4);
            e->spawn_facing = facing < 0 ? -1 : 1;
            e->dont_move = (flags & 1u) != 0;
            e->mount_under = (flags & 2u) != 0;
        }
    }
}

/* Last pose per enemy slot: socket queries and drawing in one frame mostly ask for the same pose. */
#define POSE_CACHE_BONES 64
typedef struct {
    const Enemies *owner;
    const Character *model;
    AnimLayer from, to, overlay;
    float blend, aim, aim2, aim_target;
    int overlay_on, mirrored;
} PoseKey;
static struct {
    PoseKey key;
    int valid;
    float pose[POSE_CACHE_BONES][12];
} pose_cache[ENEMY_MAX];

static void enemies_setup(Enemies *s, const Level *lv, const Character *const models[ENEMY_TYPES], int tails,
                          int level_enemies) {
    memset(s, 0, sizeof(*s));
    memset(pose_cache, 0, sizeof(pose_cache));
    s->plane_x = lv->plane_x;
    for (int t = 0; t < ENEMY_TYPES; t++) {
        s->models[t] = models[t];
        const char *const *names = CLIPS[t];
        if (models[t] && enemy_is_bs16(t) && character_clip(models[t], names[EA_STAY]) < 0) {
            /* Older exports baked the opposite AnimSet into this body. Keep it playing until re-exported. */
            const int legacy = t == ENEMY_BS16P ? ENEMY_BS16C : ENEMY_BS16P;
            if (character_clip(models[t], CLIPS[legacy][EA_STAY]) >= 0) names = CLIPS[legacy];
        }
        for (int a = 0; a < EA_COUNT; a++) {
            s->clips[t][a] = models[t] && names[a] ? character_clip(models[t], names[a]) : -1;
            if (s->clips[t][a] < 0 && a < EA_BS16_BEFORE_UPPER) s->clips[t][a] = 0;
        }
    }
    for (int k = 0; k < 3; k++)
        s->propellers[k] = models[ENEMY_ZK07] ? character_clip(models[ENEMY_ZK07], ZK07_PROPELLERS[k]) : -1;
    for (int anim = 0; anim < EA_COUNT; anim++) {
        const int clip = models[ENEMY_ZK09] && ZK09_UNDER[anim] ? character_clip(models[ENEMY_ZK09], ZK09_UNDER[anim]) : -1;
        s->zk09_under[anim] = clip < 0 ? 0 : clip;
    }
    const Character *zk06 = models[ENEMY_ZK06];
    s->zk06_propellers[0] = zk06 ? character_clip(zk06, "Zk06_Proppeller1") : -1;
    s->zk06_propellers[1] = zk06 ? character_clip(zk06, "Zk06_Proppeller2") : -1;
    static const char *const take[5] = {"Zk06_TakeStay", "Zk06_TakeMove", "Zk06_TakeTurn1", "Zk06_TakeTurn2",
                                        "Zk06_TakeMoveStart"};
    int take_clips[5];
    for (int k = 0; k < 5; k++) {
        take_clips[k] = zk06 ? character_clip(zk06, take[k]) : -1;
        if (take_clips[k] < 0) take_clips[k] = 0;
    }
    for (int k = 0; k < 3; k++) s->take[k] = take_clips[k];
    s->take_turn_rev = take_clips[3];
    s->take_move_start = take_clips[4];
    static const char *const take_drum[2] = {"Zk06_OpenHerald_Drum", "Zk06_Open_Drum"};
    for (int k = 0; k < 2; k++) {
        const int clip = zk06 ? character_clip(zk06, take_drum[k]) : -1;
        s->take_drum[k] = clip < 0 ? s->clips[ENEMY_ZK06][k ? EA_DROP : EA_DROP_OMEN] : clip;
    }
    static const char *const ZK33_PURGE[EA_COUNT] = {
        [EA_STAY] = "Zk33_Stay_AF_Purge", [EA_DAMAGE] = "Zk33_Damage_AF_Purge", [EA_FALL] = "Zk33_JumpDown_AF_Purge",
        [EA_LAND] = "Zk33_Landing_AF_Purge", [EA_RETURN] = "Zk33_AttackReturn_AF_Purge",
        [EA_OMEN] = "Zk33_AttackOmen1_AF_Purge_A", [EA_HERALD] = "Zk33_AttackOmen1_AF_Purge_B",
        [EA_ATTACK] = "Zk33_Attack1_AF_Purge", [EA_WILD] = "Zk33_Attack2_AF_Purge",
        [EA_DROP_OMEN] = "Zk33_AttackOmen2_AF_Purge", [EA_BACK] = "Zk33_DamageReturn_AF_Purge"};
    for (int a = 0; a < EA_COUNT; a++)
        s->zk33_purge[a] = models[ENEMY_ZK33] && ZK33_PURGE[a] ? character_clip(models[ENEMY_ZK33], ZK33_PURGE[a]) : -1;
    /* Zk35_Bomb_AnimTree follows the pawn's AnimActionState 4..8 and 11 (ApproachSet .. KnockBack, ApproachSetLoop),
       otherwise Zk35_Bom_Default. */
    static const char *const ZK35_BOMB[EA_COUNT] = {
        [EA_OMEN] = "Zk35_Bom_ApproachSet", [EA_HERALD] = "Zk35_Bom_ApproachMoveHerald",
        [EA_ATTACK] = "Zk35_Bom_ApproachMove", [EA_RETURN] = "Zk35_Bom_ApproachMoveEnd",
        [EA_DAMAGE] = "Zk35_Bom_KnockBack", [EA_BACK_STOP] = "Zk35_Bom_KnockBackReturn",
        [EA_BACK] = "Zk35_Bom_ApproachSetLoop"};
    for (int a = 0; a < EA_COUNT; a++) {
        const Character *zk35 = models[ENEMY_ZK35];
        int clip = zk35 ? character_clip(zk35, ZK35_BOMB[a] ? ZK35_BOMB[a] : "Zk35_Bom_Default") : -1;
        if (clip < 0 && zk35) clip = character_clip(zk35, "Zk35_Bom_Default");
        s->zk35_bomb[a] = clip;
    }
    for (uint32_t i = 0; level_enemies && i < lv->enemy_count && s->count < ENEMY_MAX; i++) {
        const LevelEnemy *le = &lv->enemies[i];
        int type = -1;
        for (int t = 0; t < ENEMY_TYPES; t++)
            if (!strncmp(le->type, INFO[t].name, sizeof(le->type))) type = t;
        if (type < 0 || !models[type]) continue;
        Enemy *e = &s->e[s->count++];
        e->type = type;
        e->spawn_y = le->pos[1];
        e->spawn_z = le->pos[2];
        e->spawn_facing = le->direction >= 0 ? 1 : -1;
    }
    if (tails) {
        add_placed(s, models[ENEMY_ZK05], ENEMY_ZK05);
        add_placed(s, models[ENEMY_ZK01], ENEMY_ZK01);
        add_placed(s, models[ENEMY_ZK04], ENEMY_ZK04);
        add_placed(s, models[ENEMY_ZK09], ENEMY_ZK09);
    }
    s->rng = 1;
}

void enemies_init(Enemies *s, const Level *lv, const Character *const models[ENEMY_TYPES]) {
    enemies_setup(s, lv, models, 1, 1);
    enemies_reset(s);
}

int enemy_type_named(const char *name) {
    for (int t = 0; t < ENEMY_TYPES; t++)
        if (!strncmp(name, INFO[t].name, 8)) return t;
    return -1;
}

static void init_placed(Enemies *s, const Level *lv, const Character *const models[ENEMY_TYPES],
                        const EnemyPlacement *placed, int count, int level_enemies) {
    enemies_setup(s, lv, models, 0, level_enemies);
    for (int i = 0; placed && i < count && s->count < ENEMY_MAX; i++) {
        const int type = enemy_type_named(placed[i].type);
        if (type < 0 || !models[type]) continue;
        Enemy *e = &s->e[s->count++];
        e->type = type;
        e->spawn_y = placed[i].pos[1];
        e->spawn_z = placed[i].pos[2];
        /* Both Zk32 variants start on their authored display, even within the ordinary depth snap range. */
        const float depth = placed[i].pos[0] - lv->plane_x;
        if (fabsf(depth) > STORY_DEPTH || ((type == ENEMY_ZK32 || type == ENEMY_ZK32BG) && fabsf(depth) > 1.0f))
            e->spawn_x = depth;
        e->spawn_facing = placed[i].facing < 0 ? -1 : 1;
        e->dont_move = (placed[i].flags & 1u) != 0;
        e->mount_under = (placed[i].flags & 2u) != 0;
        e->variant = (int)(placed[i].flags >> 8);
        e->param[0] = placed[i].param[0];
        e->param[1] = placed[i].param[1];
        enemy_override_health(s, s->count - 1, placed[i].health);
        /* TouchingMap04LightsVolume: the first MN9MapLightsVolume within CollisionHeight of its Location. */
        const float reach = INFO[type].half_height;
        for (uint32_t v = 0; v < lv->light_volume_count; v++) {
            const float *b = lv->light_volumes[v].box;
            const float dy = fmaxf(fmaxf(b[0] - e->spawn_y, e->spawn_y - b[2]), 0.0f);
            const float dz = fmaxf(fmaxf(b[1] - e->spawn_z, e->spawn_z - b[3]), 0.0f);
            if (dy * dy + dz * dz <= reach * reach && lv->light_volumes[v].area < 32) {
                e->light_area = (int)lv->light_volumes[v].area;
                break;
            }
        }
    }
    enemies_reset(s);
}

void enemies_init_stage(Enemies *s, const Level *lv, const Character *const models[ENEMY_TYPES],
                        const EnemyPlacement *placed, int count) {
    init_placed(s, lv, models, placed, count, 1);
}

void enemies_init_layout(Enemies *s, const Level *lv, const Character *const models[ENEMY_TYPES],
                         const EnemyPlacement *placed, int count) {
    init_placed(s, lv, models, placed, count, 0);
}

void enemies_reset(Enemies *s) {
    s->layout_unloaded = 0;
    for (int i = 0; i < s->count; i++) {
        if (s->e[i].spawned) s->e[i].alive = 0;
        else spawn(s, &s->e[i]);
    }
    memset(s->bullets, 0, sizeof(s->bullets));
    memset(s->trash, 0, sizeof(s->trash));
    memset(s->xels, 0, sizeof(s->xels));
    memset(s->pillars, 0, sizeof(s->pillars));
    s->ice_request_count = 0;
    s->zk51_clinging = 0;
}

void enemies_unload_layout(Enemies *s) {
    s->layout_unloaded = 1;
    for (int i = 0; i < s->count; i++) s->e[i].alive = s->e[i].active = 0;
    memset(s->bullets, 0, sizeof(s->bullets));
    memset(s->trash, 0, sizeof(s->trash));
    s->event_count = 0;
}

int enemies_spawn(Enemies *s, int type, float y, float z, int facing, int hold) {
    if (type < 0 || type >= ENEMY_TYPES || !s->models[type]) return -1;
    int i = 0;
    while (i < s->count && !(s->e[i].spawned && !s->e[i].alive)) i++;
    if (i >= ENEMY_MAX) return -1;
    if (i == s->count) s->count++;
    Enemy *e = &s->e[i];
    memset(e, 0, sizeof(*e));
    e->type = type;
    e->spawned = 1;
    e->spawn_y = y;
    e->spawn_z = z;
    e->spawn_facing = facing;
    spawn(s, e);
    e->hold = hold;
    e->announce = 1;
    e->appear = ENEMY_APPEAR_TIME;
    if (hold) {
        /* StateStay with SetMoveSpeed(0) until bStartAction; then SearchPlayer -> StateMove. */
        e->state = EST_IDLE;
        set_anim(s, e, EA_STAY);
        e->from = e->to;
    }
    return i;
}

/* MN9Zk06Pawn.CreateDrum: hidden with its carrier until StateForceBattle ends. */
static void zk06_create_drum(Enemies *s, int carrier) {
    const Enemy *e = &s->e[carrier];
    const int i = enemies_spawn(s, ENEMY_DRUM, e->y, e->z, e->facing, 0);
    if (i < 0) return;
    Enemy *drum = &s->e[i];
    drum->announce = 0;
    drum->state = EST_CARRIED;
    drum->carry = carrier;
    s->e[carrier].carry = i;
    s->e[carrier].anim = -1;
    set_anim(s, &s->e[carrier], EA_STAY);
    s->e[carrier].from = s->e[carrier].to;
}

int enemies_spawn_variant(Enemies *s, int type, float y, float z, int facing, int variant, float p0, float p1) {
    const int i = enemies_spawn(s, type, y, z, facing, 0);
    if (i < 0) return -1;
    Enemy *e = &s->e[i];
    e->variant = variant;
    e->param[0] = p0;
    e->param[1] = p1;
    spawn(s, e);
    e->announce = 1;
    e->appear = ENEMY_APPEAR_TIME;
    if (type == ENEMY_ZK06 && (variant & ZK06_DRUM)) zk06_create_drum(s, i);
    return i;
}

void enemy_override_health(Enemies *s, int i, int health) {
    if (i < 0 || i >= s->count) return;
    Enemy *e = &s->e[i];
    e->death_health = health > 0 && health < INFO[e->type].health ? INFO[e->type].health - health : 0;
}

static void zk06_appear_up(Enemy *e, const Player *p, float rate);

int enemies_spawn_plain(Enemies *s, int type, float y, float z, int facing, const Player *p) {
    if (type == ENEMY_ZK06 && !s->models[ENEMY_BOX]) return -1;
    /* Zk06_ArcheTypeForceBattle: the container is spawned first, then the carrier, then attached. */
    const int box = type == ENEMY_ZK06 ? enemies_spawn(s, ENEMY_BOX, y, z, facing, 0) : -1;
    if (type == ENEMY_ZK06 && box < 0) return -1;
    const int i = enemies_spawn(s, type, y, z, facing, 0);
    if (i < 0) {
        if (box >= 0) s->e[box].alive = 0;
        return -1;
    }
    Enemy *e = &s->e[i];
    e->announce = 0;
    e->appear = 0.0f;
    if (box >= 0) {
        Enemy *b = &s->e[box];
        b->announce = 0;
        b->appear = 0.0f;
        b->state = EST_CARRIED;
        b->carry = i;
        e->carry = box;
        /* PostBeginPlay (AppearType FromtMap): SetFaceLR(false); StateHidden -> StartAppearing -> StateAppearUp. */
        e->facing = -1;
        e->state = EST_APPEAR_UP;
        e->spin = 230.0f;
        zk06_appear_up(e, p, 0.0f);
        e->anim = -1;
        set_anim(s, e, EA_STAY);
        e->from = e->to;
    }
    return i;
}

static void box(const Enemy *e, float out[4]) {
    const EnemyInfo *info = &INFO[e->type];
    out[0] = e->y - info->radius;
    out[1] = e->z - info->half_height;
    out[2] = e->y + info->radius;
    out[3] = e->z + info->half_height;
    if (e->type == ENEMY_ZK34) out[1] += 130.0f, out[3] += 130.0f;  /* CollisionCylinder Translation: its open body */
    if ((e->type == ENEMY_ZK26 || e->type == ENEMY_ZK26DIV) && e->attack_collision) {
        const int horizontal = e->variant & 1;
        const float side = e->type == ENEMY_ZK26DIV ? -1 : 1;
        const float offset = 25 * side * sinf(e->angle * 0.017453293f);
        const float center_y = e->y + (horizontal ? 0 : offset);
        const float center_z = e->z + (horizontal ? offset : 0);
        const float radius = horizontal ? 50 : 30, height = horizontal ? 30 : 50;
        out[0] = center_y - radius;
        out[1] = center_z - height;
        out[2] = center_y + radius;
        out[3] = center_z + height;
    }
}

/* What shots meet: the body, or Zk15's floc armour around it (DefaultArmorSize x the effect scale). */
static void shot_box(const Enemy *e, float out[4]) {
    box(e, out);
    if (e->type != ENEMY_ZK15 || e->armor <= 0) return;
    const float r = 50.0f * e->armor_scale;
    out[0] = fminf(out[0], e->y - r);
    out[1] = fminf(out[1], e->z - r);
    out[2] = fmaxf(out[2], e->y + r);
    out[3] = fmaxf(out[3], e->z + r);
}

static int overlap(const float a[4], const float b[4]) {
    return a[0] <= b[2] && a[2] >= b[0] && a[1] <= b[3] && a[3] >= b[1];
}

static float approach(float v, float target, float step) {
    return v < target ? fminf(v + step, target) : fmaxf(v - step, target);
}

static void set_state(Enemy *e, int state) {
    e->state = state;
    e->state_time = 0.0f;
}

/* Turns the body towards the current facing; returns 1 once it points there. */
static int turn_body(Enemy *e, float speed, float dt) {
    const float target = e->facing > 0 ? 0.0f : 3.14159265f;
    e->yaw = approach(e->yaw, target, speed * dt);
    return fabsf(e->yaw - target) < 1e-3f;
}

/* Moves the body dy along y unless a wall part inside its height band [z_lo, z_hi] is in the way (it then stops
   against it); returns 1 if blocked. margin: extra reach ahead of the cylinder. */
static int move_side(Enemy *e, const Level *lv, const CollisionGrid *g, float z_lo, float z_hi, float dy, float margin) {
    if (dy == 0.0f) return 0;
    const float dir = dy > 0 ? 1.0f : -1.0f, reach = INFO[e->type].radius + margin, front = e->y + dy + dir * reach;
    const float hit = collide_sweep(g, lv, z_lo, z_hi, e->y, front);
    if ((hit - front) * dir < 0) {
        if ((hit - dir * reach - e->y) * dir > 0) e->y = hit - dir * reach;
        return 1;
    }
    e->y += dy;
    return 0;
}

/* A wall part inside [z_lo, z_hi] within dist ahead of the cylinder. */
void enemy_collision_box(const Enemy *enemy, float out[4]) {
    box(enemy, out);
}

static int wall_ahead(const Enemy *e, const Level *lv, const CollisionGrid *g, float z_lo, float z_hi, float dist) {
    const float dir = (float)e->facing, front = e->y + dir * (INFO[e->type].radius + dist);
    return (collide_sweep(g, lv, z_lo, z_hi, e->y, front) - front) * dir < 0;
}

/* Highest floor / lowest ceiling under or over the whole cylinder width (centre and both sides). */
static float floor_under(const Enemy *e, const Level *lv, const CollisionGrid *g, float z_top, float z_bottom) {
    const float r = INFO[e->type].radius * 0.9f;
    return fmaxf(collide_down(g, lv, e->y, z_top, z_bottom),
                 fmaxf(collide_down(g, lv, e->y - r, z_top, z_bottom), collide_down(g, lv, e->y + r, z_top, z_bottom)));
}

static float ceiling_over(const Enemy *e, const Level *lv, const CollisionGrid *g, float z_bottom, float z_top) {
    const float r = INFO[e->type].radius * 0.9f;
    return fminf(collide_up(g, lv, e->y, z_bottom, z_top),
                 fminf(collide_up(g, lv, e->y - r, z_bottom, z_top), collide_up(g, lv, e->y + r, z_bottom, z_top)));
}

/* A flyer moves (vy, vz) for dt with its whole cylinder kept out of the level (walls stop each axis). */
static void fly_move(Enemy *e, const Level *lv, const CollisionGrid *g, float margin, float dt) {
    const float h = INFO[e->type].half_height;
    if (e->vy != 0.0f && move_side(e, lv, g, e->z - h + 1.0f, e->z + h - 1.0f, e->vy * dt, margin)) e->vy = 0.0f;
    if (e->vz == 0.0f) return;
    const float nz = e->z + e->vz * dt;
    if (e->vz < 0) {
        const float ground = floor_under(e, lv, g, e->z - h, nz - h);
        if (COLLIDE_HIT_GROUND(ground)) {
            e->z = ground + h;
            e->vz = 0.0f;
            return;
        }
    } else {
        const float ceiling = ceiling_over(e, lv, g, e->z + h, nz + h);
        if (COLLIDE_HIT_CEILING(ceiling)) {
            e->z = fminf(e->z, ceiling - h);
            e->vz = 0.0f;
            return;
        }
    }
    e->z = nz;
}

static void walker_physics(Enemy *e, const Level *lv, const CollisionGrid *g, float dt) {
    const EnemyInfo *info = &INFO[e->type];
    /* The body from knee height (it steps over less) to its head. */
    const float feet = e->z - info->half_height;
    const float belt_reach = info->radius * 0.9f;
    float speed = e->vy;
    for (uint32_t i = 0; e->type == ENEMY_ZK24 && e->grounded && e->vz <= 0.0f && i < lv->move_floor_count; i++) {
        const LevelMoveFloor *floor = &lv->move_floors[i];
        if (e->y + belt_reach >= floor->box[0] && e->y - belt_reach <= floor->box[2] &&
            feet >= floor->box[1] - 1.0f && feet <= floor->box[3] + 1.0f) {
            speed += floor->speed;
            break;
        }
    }
    if (speed != 0.0f && move_side(e, lv, g, feet + 36.0f, e->z + info->half_height, speed * dt, 0.0f)) e->vy = 0;
    const float max_fall = e->type == ENEMY_ZK14 ? 1300.0f : MAX_FALL;  /* Zk14 StateJump.EndState */
    e->vz = fmaxf(e->vz + GRAVITY * dt, -max_fall);
    const float drop = e->vz * dt;
    if (drop > 0.0f) {
        const float head = e->z + info->half_height, r = info->radius * 0.9f;
        const float ceiling = fminf(collide_up_solid(g, lv, e->y, head, head + drop),
                                    fminf(collide_up_solid(g, lv, e->y - r, head, head + drop),
                                          collide_up_solid(g, lv, e->y + r, head, head + drop)));
        if (COLLIDE_HIT_CEILING(ceiling)) {
            e->z = fminf(e->z, ceiling - info->half_height);
            e->vz = 0.0f;
            e->grounded = 0;
            return;
        }
    }
    const float bottom = feet + drop - (e->grounded ? 40.0f : 0.0f) - 0.5f;
    /* A center-only trace can drop a Zk24 into the seam before it clears the upper belt. */
    const float ground = e->type == ENEMY_ZK24 && lv->move_floor_count
        ? floor_under(e, lv, g, feet + 36.0f, bottom) : collide_down(g, lv, e->y, feet + 36.0f, bottom);
    if (COLLIDE_HIT_GROUND(ground) && e->vz <= 0.0f) {
        e->z = ground + info->half_height;
        e->vz = 0;
        e->grounded = 1;
    } else {
        e->z += drop;
        e->grounded = 0;
    }
}

/* Wall within reach, no floor just ahead, or past the patrol range: time to turn. */
static int walker_blocked(const Enemy *e, const Level *lv, const CollisionGrid *g, int check_range) {
    const EnemyInfo *info = &INFO[e->type];
    const float dir = (float)e->facing, feet = e->z - info->half_height;
    if (wall_ahead(e, lv, g, feet + 36.0f, e->z + info->half_height, ZK08_WALL_RANGE * 0.5f)) return 1;
    const float ahead = e->y + dir * (info->radius + ZK08_CLIFF);
    if (!COLLIDE_HIT_GROUND(collide_down(g, lv, ahead, feet + 36.0f, feet - 48.0f))) return 1;
    return check_range && (e->y - e->spawn_y) * dir > ZK08_MOVE_DISTANCE * 0.5f;
}

/* SearchPlayer: Beck in SearchBox around the pawn. */
static int zk08_search(const Enemy *e, const Player *p) {
    return p->dead_time <= 0.0f && fabsf(p->y - e->y) <= ZK08_SEARCH_Y && fabsf(p->z + 64.0f - e->z) <= ZK08_SEARCH_Z;
}

/* CheckChangeWild: UpdateWildRange makes ChangeWildBox reach half way to a wall within twice MaxWildBoxRange (traces
   ZK08_EYE above and below Location), the box spans from the pawn that far ahead; or SerchPlayerLine along the upper
   trace hits Beck. */
static int zk08_sees_wild(const Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g) {
    if (p->dead_time > 0.0f) return 0;
    const float dir = (float)e->facing, end = e->y + dir * 2.0f * ZK08_WILD_BOX_MAX;
    const float upper = collide_sweep(g, lv, e->z + ZK08_EYE - 1.0f, e->z + ZK08_EYE + 1.0f, e->y, end);
    const float lower = collide_sweep(g, lv, e->z - ZK08_EYE - 1.0f, e->z - ZK08_EYE + 1.0f, e->y, end);
    const float reach = fminf(fabsf(upper - e->y), fabsf(lower - e->y));
    const float ahead = (p->y - e->y) * dir;
    if (ahead >= 0.0f && ahead <= reach && fabsf(p->z + 64.0f - e->z) <= ZK08_WILD_BOX_Z) return 1;
    float pb[4];
    player_box(p, pb);
    const float eye = e->z + ZK08_EYE, y0 = fminf(e->y, upper), y1 = fmaxf(e->y, upper);
    return eye >= pb[1] && eye <= pb[3] && pb[2] >= y0 && pb[0] <= y1;
}

/* MN9Zk08Pawn at Normal. StateStay until SearchPlayer, then StateMove: within MoveDistance of BaseLocation, looking
   out (StateActOfLookingOut, StateTurn, StateStay) at its end, a wall or a cliff. CheckChangeWild or a touch ->
   StateChangeWild: still for ChangeWildTime, then bWild for good (TakeDamage sets it too). Wild it runs on, cliffs
   included, turning at once at a wall or when Beck is CheckPlayerDistanceForWildy behind it (not for NoCheckTimeForWildy
   after a wall). */
static void update_zk08(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float dir = (float)e->facing;
    /* param: the archetype's WildyMoveSpeedMax / CheckPlayerDistanceForWildy (0: the defaults). */
    const float wild_speed = e->param[0] > 0.0f ? e->param[0] : ZK08_WILD_SPEED;
    const float wild_distance = e->param[1] > 0.0f ? e->param[1] : ZK08_WILD_DISTANCE;
    float target_speed = 0.0f, accel = ZK08_ACCEL;
    e->cooldown = fmaxf(0.0f, e->cooldown - dt);
    if (!e->wild && (e->state == EST_IDLE || e->state == EST_MOVE || e->state == EST_BRAKE || e->state == EST_TURN)) {
        float eb[4], pb[4];
        box(e, eb);
        player_box(p, pb);
        if (p->dead_time <= 0.0f && overlap(eb, pb)) {  /* HitTouch */
            set_state(e, EST_HERALD);
            add_event(s, EEV_DETECT, (int)(e - s->e), -1, e->y, e->z);
        }
    }
    switch (e->state) {
    case EST_IDLE:
        /* StateStay keeps the running anim (only the first stay, set at spawn, shows Stay). */
        if (e->anim != EA_STAY && e->anim != EA_MOVE && e->anim != EA_WILD) set_anim(s, e, e->wild ? EA_WILD : EA_STAY);
        if (zk08_search(e, p)) set_state(e, e->wild ? EST_WILD : EST_MOVE);
        break;
    case EST_MOVE:
        target_speed = ZK08_SPEED * dir;
        set_anim(s, e, EA_MOVE);
        if (zk08_sees_wild(e, p, lv, g)) {
            set_state(e, EST_HERALD);
            add_event(s, EEV_DETECT, (int)(e - s->e), -1, e->y, e->z);
        } else if (e->grounded && walker_blocked(e, lv, g, 1)) {
            set_state(e, EST_BRAKE);
            restart_anim(s, e, e->facing > 0 ? EA_TURN : EA_STAY);  /* Zk08_StayR / Zk08_StayL */
        }
        break;
    case EST_BRAKE:  /* StateActOfLookingOut */
        if (zk08_sees_wild(e, p, lv, g)) {
            set_state(e, EST_HERALD);
            add_event(s, EEV_DETECT, (int)(e - s->e), -1, e->y, e->z);
        } else if (anim_done(s, e)) {
            set_state(e, EST_TURN);
            e->facing = -e->facing;
        }
        break;
    case EST_TURN:
        set_anim(s, e, EA_MOVE);
        if (turn_body(e, ZK08_TURN_SPEED, dt)) set_state(e, EST_IDLE);
        break;
    case EST_HERALD:  /* StateChangeWild: SetMoveSpeed(0), FinishAnim(WildyHerald), then Run_Wildy in place */
        e->wild = 1;
        e->vy = 0.0f;
        if (e->anim != EA_HERALD && e->anim != EA_WILD) restart_anim(s, e, EA_HERALD);
        else if (e->anim == EA_HERALD && anim_done(s, e)) set_anim(s, e, EA_WILD);
        if (e->state_time >= ZK08_CHANGE_WILD) set_state(e, EST_IDLE);
        break;
    case EST_WILD: {
        target_speed = wild_speed * dir;
        accel = ZK08_WILD_ACCEL;
        set_anim(s, e, EA_WILD);
        const float feet = e->z - INFO[e->type].half_height;
        const int wall = wall_ahead(e, lv, g, feet + 36.0f, e->z + INFO[e->type].half_height, ZK08_WALL_RANGE * 0.5f);
        const float behind = (e->y - p->y) * dir;
        if (wall) e->cooldown = ZK08_NO_WILD;
        if (e->grounded && (wall || (e->cooldown <= 0.0f && zk08_search(e, p) && behind > wild_distance))) {
            e->facing = -e->facing;
            e->vy = 0.0f;
        }
        break;
    }
    case EST_DAMAGE:
        /* FinishAnim(Damage), Sleep(DamageStayTime), then StateChangeWild (TakeDamage set bWild). */
        set_anim(s, e, EA_DAMAGE);
        if (e->state_time >= character_clip_length(s->models[e->type], e->to.clip) + DAMAGE_STAY)
            set_state(e, EST_HERALD);
        break;
    case EST_WEAK:
        /* StateWeaken: Damage (unless already playing), Squat_Start, then Squat. */
        if (e->anim != EA_DAMAGE && e->anim != EA_WEAK_START && e->anim != EA_WEAK) set_anim(s, e, EA_DAMAGE);
        else if (e->anim == EA_DAMAGE && e->to.time >= character_clip_length(s->models[e->type], e->to.clip))
            set_anim(s, e, EA_WEAK_START);
        else if (e->anim == EA_WEAK_START && e->to.time >= character_clip_length(s->models[e->type], e->to.clip))
            set_anim(s, e, EA_WEAK);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
    e->vy = approach(e->vy, target_speed, accel * dt);
    walker_physics(e, lv, g, dt);
    if (!e->grounded && e->state != EST_WEAK) set_anim(s, e, EA_FALL);
    if (e->state != EST_TURN) turn_body(e, ZK08_TURN_SPEED, dt);
}

static void fire(Enemies *s, Enemy *e, const float pos[3], float accel) {
    if (s->hold_fire) return;
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++) {
        EnemyBullet *b = &s->bullets[i];
        if (b->active) continue;
        memset(b, 0, sizeof(*b));
        b->active = 1;
        b->dir = e->facing;
        b->speed = BULLET_SPEED;
        b->accel = accel;
        b->life = BULLET_LIFE;
        b->pos[0] = s->plane_x;
        b->pos[1] = pos[1];
        b->pos[2] = pos[2];
        add_event(s, EEV_FIRE, (int)(e - s->e), i, b->pos[1], b->pos[2]);
        return;
    }
}

/* MN9Zk43Pawn as Zk43_TypeCoop (challenge 4): StateHide sends the co-op type to StateCoopStay, which only hovers where
   it was placed (the race type's flight between its MovePoint circle is not used); a hit plays Zk43_Reaction. */
static void update_zk43(Enemies *s, Enemy *e) {
    e->vy = e->vz = 0.0f;
    if (e->state == EST_DAMAGE && !anim_done(s, e)) {
        set_anim(s, e, EA_DAMAGE);
        return;
    }
    if (e->state == EST_DAMAGE) set_state(e, EST_IDLE);
    set_anim(s, e, EA_STAY);
}

static void update_zk07(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float to_player = p->y - e->y, player_z = p->z + 64.0f;
    const int kamikaze = (e->variant & ZK07_NO_SHOOT) != 0;
    const float search_y = e->param[1] > 0.0f ? e->param[1] : ZK07_SEARCH_Y;
    const float search_z = e->variant >> 8 ? (float)(e->variant >> 8) :
                           e->variant & ZK07_FORCE_BATTLE ? ZK07_FORCE_SEARCH_Z : ZK07_SEARCH_Z;
    const int sees = p->dead_time <= 0.0f && fabsf(to_player) < search_y && fabsf(player_z - e->z) < search_z;
    float ty = e->y, tz = e->spawn_z, speed = e->param[0] > 0.0f ? e->param[0] : ZK07_SPEED;
    e->cooldown = fmaxf(0.0f, e->cooldown - dt);
    e->bob += dt;
    switch (e->state) {
    case EST_IDLE:
        set_anim(s, e, EA_STAY);
        set_propeller(s, e, 0);
        ty = e->spawn_y;
        if (sees) set_state(e, EST_MOVE);
        break;
    case EST_MOVE: {
        set_anim(s, e, EA_MOVE);
        set_propeller(s, e, 1);
        if (!sees) {
            set_state(e, EST_IDLE);
            break;
        }
        const int want = to_player > 0 ? 1 : -1;
        if (want != e->facing && fabsf(to_player) > 40.0f) e->facing = want;
        ty = kamikaze ? p->y : p->y - (float)want * ZK07_KEEP_AWAY;
        tz = player_z;
        if (kamikaze) break;
        const int lined_up = fabsf(player_z - e->z) < ZK07_FIRE_HEIGHT && fabsf(to_player) < ZK07_FIRE_WIDE;
        if (lined_up && e->cooldown <= 0.0f && fabsf(e->yaw - (e->facing > 0 ? 0.0f : 3.14159265f)) < 0.1f)
            set_state(e, EST_OMEN);
        break;
    }
    case EST_OMEN:
        set_anim(s, e, EA_OMEN);
        if (e->state_time >= ZK07_OMEN_DELAY) set_propeller(s, e, 2);
        speed = ZK07_OMEN_SPEED;
        tz = e->z;
        if (e->state_time >= ZK07_OMEN_TIME) {
            set_state(e, EST_ATTACK);
            /* the 'Fire' socket on M_Gun, below the body */
            const float muzzle[3] = {s->plane_x, e->y + (float)e->facing * 40.0f, e->z - 20.0f};
            fire(s, e, muzzle, BULLET_ACCEL);
        }
        break;
    case EST_ATTACK:
        set_anim(s, e, EA_ATTACK);
        speed = 0.0f;
        tz = e->z;
        if (e->state_time >= ZK07_ATTACK_TIME) set_state(e, EST_RETURN);
        break;
    case EST_RETURN:
        set_anim(s, e, EA_RETURN);
        set_propeller(s, e, 1);
        speed = ZK07_OMEN_SPEED;
        tz = e->z;
        if (e->state_time >= ZK07_RETURN_TIME) {
            set_state(e, EST_MOVE);
            e->cooldown = ZK07_FIRE_COOLDOWN;
        }
        break;
    case EST_DAMAGE:
        set_anim(s, e, EA_DAMAGE);
        set_propeller(s, e, 0);
        speed = 0.0f;
        tz = e->z;
        if (e->state_time >= DAMAGE_STAY) set_state(e, e->resume);
        break;
    case EST_WEAK:
        set_propeller(s, e, 0);
        speed = 0.0f;
        tz = e->z;
        if (e->anim != EA_WEAK_START && e->anim != EA_WEAK) set_anim(s, e, EA_WEAK_START);
        else if (e->anim == EA_WEAK_START && e->to.time >= character_clip_length(s->models[e->type], e->to.clip))
            set_anim(s, e, EA_WEAK);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
    /* Fly towards (ty, tz), each axis accelerating up to the speed limit; walls stop it. */
    const float dy = ty - e->y, dz = tz - e->z;
    const float want_vy = fabsf(dy) < 8.0f ? 0.0f : copysignf(fminf(speed, fabsf(dy) * 4.0f), dy);
    const float want_vz = fabsf(dz) < 4.0f ? 0.0f : copysignf(fminf(speed, fabsf(dz) * 4.0f), dz);
    e->vy = approach(e->vy, want_vy, ZK07_ACCEL * dt);
    e->vz = approach(e->vz, want_vz, ZK07_ACCEL * dt);
    if (kamikaze) {
        e->y += e->vy * dt;
        e->z += e->vz * dt;
    } else fly_move(e, lv, g, ZK07_WALL_RANGE * 0.25f, dt);
    turn_body(e, ZK07_TURN_SPEED, dt);
}

static void trash_vanish(Enemies *s, int t) {
    EnemyTrash *tr = &s->trash[t];
    if (!tr->active) return;
    if (tr->owner >= 0 && s->e[tr->owner].trash == t) s->e[tr->owner].trash = -1;
    tr->active = 0;
    add_event(s, EEV_TRASH_VANISH, tr->owner, t, tr->pos[1], tr->pos[2]);
}

/* StartExplosion: RequestExplode (eff_Explosion, MN9_SE_bomb) plus DoDamage's HurtRadius; a touch explodes without it. */
static void trash_explode(Enemies *s, Player *p, int t, int blast) {
    EnemyTrash *tr = &s->trash[t];
    if (blast && p->dead_time <= 0.0f && !p->hidden) {
        float pb[4];
        player_box(p, pb);
        const float dy = fmaxf(fmaxf(pb[0] - tr->pos[1], tr->pos[1] - pb[2]), 0.0f);
        const float dz = fmaxf(fmaxf(pb[1] - tr->pos[2], tr->pos[2] - pb[3]), 0.0f);
        if (dy * dy + dz * dz <= TRASH_BLAST_RADIUS * TRASH_BLAST_RADIUS && player_vulnerable(p))
            player_hurt(p, TRASH_BLAST_DAMAGE, tr->pos[1]);
    }
    if (tr->owner >= 0 && s->e[tr->owner].trash == t) s->e[tr->owner].trash = -1;
    tr->active = 0;
    add_event(s, EEV_TRASH_EXPLODE, tr->owner, t, tr->pos[1], tr->pos[2]);
}

static void zk05_fire_socket(const Enemies *s, const Enemy *e, float out[3]) {
    if (!enemy_socket(s, e, "Fire", out)) enemy_center(s, e, out);
}

/* GenerateChildPawn: a trash spawned at the 'Fire' socket and based on it. */
static void zk05_generate(Enemies *s, Enemy *e) {
    if (s->hold_fire) return;
    for (int t = 0; t < ENEMY_MAX_TRASH; t++) {
        EnemyTrash *tr = &s->trash[t];
        if (tr->active) continue;
        memset(tr, 0, sizeof(*tr));
        tr->active = 1;
        tr->state = TRASH_HELD;
        tr->owner = (int)(e - s->e);
        tr->move_vec = e->facing;
        zk05_fire_socket(s, e, tr->pos);
        e->trash = t;
        add_event(s, EEV_TRASH_SPAWN, tr->owner, t, tr->pos[1], tr->pos[2]);
        return;
    }
}

/* StartUpChildPawn: SetBase(None), StartMove (ExplosionTime timer, StateMove) and
   Initialize(RandInitialVelocity[Rand(2)], FaceLR) on the plane (X = 0). */
static void zk05_release(Enemies *s, Enemy *e, const Player *p) {
    EnemyTrash *tr = &s->trash[e->trash];
    s->rng = s->rng * 1103515245u + 12345u;
    const float *v = ZK05_THROW[(s->rng >> 16) & 1];
    float speed = v[0];
    const float ahead = (p->y - tr->pos[1]) * (float)e->facing;
    if (ZK05_AIM_CLOSE && ahead > 0.0f) {
        /* Flight time down to Beck's feet (trash centre one radius above them). */
        const float drop = tr->pos[2] - (p->z + TRASH_RADIUS), g = -GRAVITY;
        const float t = (v[1] + sqrtf(fmaxf(v[1] * v[1] + 2.0f * g * drop, 0.0f))) / g;
        if (t > 0.0f) speed = fminf(speed, ahead / t);
    }
    tr->state = TRASH_MOVE;
    tr->move_vec = e->facing;
    tr->vy = speed * (float)e->facing;
    tr->vz = v[1];
    tr->time = 0.0f;
    tr->pos[0] = s->plane_x;
    e->trash = -1;
}

static void zk05_goto(Enemies *s, Enemy *e, int state) {
    if (e->state == EST_ATTACK && e->trash >= 0) trash_vanish(s, e->trash);  /* StateAttack.EndState */
    set_state(e, state);
    if (state == EST_GENERATE) e->cooldown = e->weak ? ZK05_WEAK_SPAN : ZK05_SPAN;  /* Sleep(GetSpawnChildPawnTimer()) */
}

/* SearchMultiPlayerBox around the pawn. */
static int zk05_sees(const Enemy *e, const Player *p, float scale) {
    return p->dead_time <= 0.0f && fabsf(p->y - e->y) < ZK05_SEARCH_Y * scale &&
           fabsf(p->z + 64.0f - e->z) < ZK05_SEARCH_Z * scale;
}

/* IsPlayerBack: in the search box (doubled in StateStay) and behind FaceLR. */
static int zk05_player_back(const Enemy *e, const Player *p) {
    return zk05_sees(e, p, e->state == EST_IDLE ? 2.0f : 1.0f) && (p->y - e->y) * (float)e->facing < 0.0f;
}

static void zk05_turn(Enemies *s, Enemy *e) {
    e->resume = e->state;  /* TurnReturnStateName */
    e->check_turn = 0;
    zk05_goto(s, e, EST_TURN);
    set_anim(s, e, EA_TURN);
}

/* StateDamage (from TakeDamage): restarts the Damage node on every hit, then StateStay (StateFall while airborne). */
static void zk05_damage(Enemies *s, Enemy *e) {
    if (e->state != EST_DAMAGE) e->resume = e->state == EST_FALL ? EST_FALL : EST_IDLE;
    zk05_goto(s, e, EST_DAMAGE);
    e->anim = -1;
    set_anim(s, e, EA_DAMAGE);
}

static void update_zk05(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const EnemyInfo *info = &INFO[e->type];
    const int index = (int)(e - s->e);
    if (!e->settled) {
        /* PostBeginPlay AdjustSet: onto the floor traced from Location + H down to Location - 3H. */
        const float ground = collide_down(g, lv, e->y, e->z + info->half_height, e->z - 3.0f * info->half_height);
        if (COLLIDE_HIT_GROUND(ground)) e->z = ground + info->half_height;
        e->settled = 1;
    }
    const int done = e->to.time >= character_clip_length(s->models[e->type], e->to.clip);
    switch (e->state) {
    case EST_IDLE:  /* StateStay: Landing after a fall, else Stay; bCanGoToNextState after StayTime */
        if (e->anim != EA_LAND || done) set_anim(s, e, EA_STAY);
        if (zk05_player_back(e, p)) zk05_turn(s, e);
        else if (e->state_time >= ZK05_STAY_TIME && zk05_sees(e, p, 1.0f)) zk05_goto(s, e, EST_GENERATE);
        break;
    case EST_GENERATE:
        set_anim(s, e, EA_STAY);
        if (!zk05_sees(e, p, 1.0f)) zk05_goto(s, e, EST_IDLE);
        else if (e->check_turn && zk05_player_back(e, p)) zk05_turn(s, e);
        else if (e->state_time >= e->cooldown) {
            /* StartGenerate -> StateAttackSign: bCheckTurn, SoundCueSeLid, Node_Attack_Herald */
            zk05_goto(s, e, EST_HERALD);
            e->check_turn = 1;
            add_event(s, EEV_LID, index, -1, e->y, e->z);
            set_anim(s, e, EA_OMEN);
        }
        break;
    case EST_HERALD:
        if (e->anim == EA_OMEN && done) {
            zk05_goto(s, e, EST_ATTACK);
            set_anim(s, e, EA_ATTACK);
            zk05_generate(s, e);
        }
        break;
    case EST_ATTACK:
        if (e->trash >= 0 && e->state_time >= ZK05_RELEASE) zk05_release(s, e, p);
        if (e->anim == EA_ATTACK && done) zk05_goto(s, e, EST_GENERATE);
        break;
    case EST_TURN:  /* Node_Reversal, SetFaceLR(FaceLR < 0, true), Node_ReversalRev */
        if (e->anim == EA_TURN && done) {
            e->facing = -e->facing;
            set_anim(s, e, EA_TURN_REV);
        } else if (e->anim == EA_TURN_REV && done) {
            zk05_goto(s, e, e->resume);
        }
        break;
    case EST_DAMAGE:
        if (e->anim == EA_DAMAGE && done) zk05_goto(s, e, e->resume);
        break;
    case EST_FALL:
        set_anim(s, e, EA_FALL);
        break;
    default:
        zk05_goto(s, e, EST_IDLE);
        break;
    }
    e->vy = 0.0f;
    walker_physics(e, lv, g, dt);
    if (!e->grounded && e->state != EST_FALL) {
        zk05_goto(s, e, EST_FALL);  /* Falling() */
    } else if (e->grounded && e->state == EST_FALL) {
        zk05_goto(s, e, EST_IDLE);  /* StateFall.Landed -> StateStay, BeginState plays Landing */
        set_anim(s, e, EA_LAND);
    } else if (e->grounded && e->state == EST_DAMAGE) {
        e->resume = EST_IDLE;  /* StateDamage.Landed */
    }
    if (e->trash >= 0) zk05_fire_socket(s, e, s->trash[e->trash].pos);
}

/* MN9Shell_Zk05Trash: falls under gravity; HitWall / Landed play the mineball sound and set HitWorldNormal. StateLand
   turns towards Beck (bIsHoming, when he is behind MoveVec) and jumps; StateMove.Tick's CalcMoveVec then reflects the
   velocity off the last hit surface, (Normal(V - (V.N) N) + N) * MoveSpeed, and flips MoveVec. */
static void update_trash(Enemies *s, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    float pb[4];
    player_box(p, pb);
    for (int t = 0; t < ENEMY_MAX_TRASH; t++) {
        EnemyTrash *tr = &s->trash[t];
        if (!tr->active || tr->state == TRASH_HELD) continue;
        tr->time += dt;
        if (tr->time >= TRASH_EXPLODE_TIME) {
            trash_explode(s, p, t, 1);
            continue;
        }
        if (tr->state == TRASH_LAND) {
            const int back = p->dead_time <= 0.0f && fabsf(p->y - tr->pos[1]) < ZK05_SEARCH_Y &&
                             fabsf(p->z + 64.0f - tr->pos[2]) < ZK05_SEARCH_Z && (p->y - tr->pos[1]) * (float)tr->move_vec < 0.0f;
            if (TRASH_HOMING && back) tr->move_vec = -tr->move_vec;
            tr->vz = TRASH_JUMP;  /* StartJump */
            tr->vy = TRASH_SPEED * (float)tr->move_vec;
            tr->state = TRASH_MOVE;
        } else if (tr->hit_world) {
            float vy = tr->vy - (tr->vy * tr->normal[0] + tr->vz * tr->normal[1]) * tr->normal[0];
            float vz = tr->vz - (tr->vy * tr->normal[0] + tr->vz * tr->normal[1]) * tr->normal[1];
            const float len = sqrtf(vy * vy + vz * vz);
            vy = len > 1e-3f ? vy / len : 0.0f;
            vz = len > 1e-3f ? vz / len : 0.0f;
            tr->vy = (vy + tr->normal[0]) * TRASH_SPEED;
            tr->vz = (vz + tr->normal[1]) * TRASH_SPEED;
            tr->move_vec = -tr->move_vec;
            tr->hit_world = 0;
        }
        tr->vz = fmaxf(tr->vz + GRAVITY * dt, -TRASH_TERMINAL);
        int hit = 0;
        if (tr->vy != 0.0f) {
            const float dir = tr->vy > 0 ? 1.0f : -1.0f, target = tr->pos[1] + tr->vy * dt;
            const float wall = collide_side(g, lv, tr->pos[2], tr->pos[1], target + dir * TRASH_RADIUS);
            if ((wall - (target + dir * TRASH_RADIUS)) * dir < 0) {
                tr->pos[1] = wall - dir * TRASH_RADIUS;
                tr->normal[0] = -dir;
                tr->normal[1] = 0.0f;
                tr->vy = 0.0f;
                hit = 1;
            } else {
                tr->pos[1] = target;
            }
        }
        const float nz = tr->pos[2] + tr->vz * dt;
        if (tr->vz <= 0.0f) {
            const float ground = collide_down(g, lv, tr->pos[1], tr->pos[2] - TRASH_RADIUS + 8.0f, nz - TRASH_RADIUS - 0.5f);
            if (COLLIDE_HIT_GROUND(ground)) {
                tr->pos[2] = ground + TRASH_RADIUS;
                tr->normal[0] = 0.0f;
                tr->normal[1] = 1.0f;
                tr->vy = tr->vz = 0.0f;  /* Actor processLanded: PHYS_None */
                tr->state = TRASH_LAND;
                hit = 1;
            } else {
                tr->pos[2] = nz;
            }
        } else {
            const float ceiling = collide_up(g, lv, tr->pos[1], tr->pos[2] + TRASH_RADIUS, nz + TRASH_RADIUS);
            if (COLLIDE_HIT_CEILING(ceiling)) {
                tr->pos[2] = ceiling - TRASH_RADIUS;
                tr->normal[0] = 0.0f;
                tr->normal[1] = -1.0f;
                tr->vz = 0.0f;
                hit = 1;
            } else {
                tr->pos[2] = nz;
            }
        }
        if (hit) {
            tr->hit_world = 1;
            add_event(s, EEV_TRASH_BOUNCE, tr->owner, t, tr->pos[1], tr->pos[2]);
        }
        const float tb[4] = {tr->pos[1] - TRASH_RADIUS, tr->pos[2] - TRASH_RADIUS, tr->pos[1] + TRASH_RADIUS,
                             tr->pos[2] + TRASH_RADIUS};
        if (p->dead_time <= 0.0f && !p->hidden && player_vulnerable(p) && overlap(tb, pb)) {
            player_hurt(p, TRASH_DAMAGE, tr->pos[1]);
            trash_explode(s, p, t, 0);
        }
    }
}

/* ---- Forced battle 2: MN9Zk06Pawn, MN9Shell_Zk06Container, MN9Zk01Pawn ---- */

static int zk06_appearing(const Enemy *e) {
    return e->type == ENEMY_ZK06 && (e->state == EST_APPEAR_UP || e->state == EST_APPEAR_MOVE);
}

/* Shootable / touchable: a Zk06 after StateAppearMove.EndState (SetHit), its container once StartCollideWorld. */
static int enemy_solid(const Enemies *s, const Enemy *e) {
    if (e->blown || e->state == EST_ZK29_CRASH || e->state == EST_ZK30_RETREAT || e->state == EST_BS16_DYING) return 0;
    if (enemy_zk27_shield(e->type)) return 0;
    if (zk06_appearing(e) || e->story || e->type == ENEMY_BS02) return 0;
    if ((e->type == ENEMY_BOX || e->type == ENEMY_DRUM) && e->carry >= 0) return !zk06_appearing(&s->e[e->carry]);
    if (e->type == ENEMY_ZK02) return e->state != EST_IDLE;     /* hidden inside its surface */
    if (e->type == ENEMY_ZK24)  /* StateSleep has no hit info; TypeWeaken's HitDefendThrough lets shots pass. */
        return e->state != EST_GENERATE && !zk24_weaken_start(e);
    /* Zk16: asleep (StateWaitWake), or BackJump's DamageHitInfo None until ResetDefendTime. */
    if (e->type == ENEMY_ZK16) return e->state != EST_GENERATE && !(e->state == EST_BACK && e->cooldown > 0.0f);
    /* MN9Bs03BarrierBitPawn: SetHit(false) while following and opening, true from StateRotateReady. */
    if (e->type == ENEMY_BS03BARRIER) return e->phase >= 1;
    if (e->type == ENEMY_BS03BIT) return e->phase != 3;  /* StateStick: SetReadyMode(false), DamageHitInfo None */
    /* Zk13 / Zk14 lie buried until they come out. */
    if (e->type == ENEMY_ZK13 || e->type == ENEMY_ZK14) return e->state != EST_IDLE;
    /* Zk52 hides in the sewage (no collision) until StateJumpingStart. */
    if (e->type == ENEMY_ZK52) return e->state != EST_GENERATE && e->state != EST_HERALD;
    /* Zk32: SetCollision only once it lands on the plane (StateApproachDown.EndState). */
    if (e->type == ENEMY_ZK32) return e->settled;
    if (e->type == ENEMY_ZK12) return e->state != EST_GENERATE;  /* StateHidden: SetCollision(false) */
    if (e->type == ENEMY_ZK21) return e->state != EST_ATTACK;    /* StateBomb: SetCollision(false) */
    if (e->type == ENEMY_ZK34) return e->attack_collision;  /* AppearCollision .. DeleteCollision: only while open */
    if (e->type == ENEMY_GM46) return e->state != EST_GENERATE;  /* broken: no collision until StartRecovery */
    if (e->type >= ENEMY_ZK40S && e->type <= ENEMY_ZK40L) return e->state != EST_RETURN;  /* StateGoHome */
    /* Zk36: SetCollision(false) once its tomahawk came back into it; the tomahawk and Zk35 (its pawn's TakeDamage is
       empty, bProjTarget false) take no hits, their shields refract (enemy_prison.h). */
    if (e->type == ENEMY_ZK36) return e->state != EST_BACK_STOP;
    if (e->type == ENEMY_ZK36SAW || e->type == ENEMY_ZK35) return 0;
    return 1;
}

static int zk27_shielded(const Enemies *enemies, const Enemy *shield) {
    return enemy_zk27_shield(shield->type) && shield->carry >= 0 && shield->carry < enemies->count &&
           enemies->e[shield->carry].alive && !enemy_weakened(&enemies->e[shield->carry]);
}

/* StateAppearUp.CalcMovement: Beck's Location + (AppearOffsetD, AppearOffsetH 0, AppearOffsetV + rate * distance). */
static void zk06_appear_up(Enemy *e, const Player *p, float rate) {
    e->x = ZK06_APPEAR_D;
    e->y = p ? p->y : e->base_y;
    e->z = (p ? p->z + 64.0f : e->base_z) + ZK06_APPEAR_V + ZK06_APPEAR_UP * rate;
}

/* After a drop / break the Take* animation children no longer apply. */
static void zk06_refresh_anim(const Enemies *s, Enemy *e) {
    const int a = e->anim;
    if (a == EA_STAY || a == EA_MOVE || a == EA_TURN || a == EA_TURN_REV || a == EA_MOVE_START) {
        const float t = e->to.time;
        e->anim = -1;
        set_anim(s, e, a);
        e->to.time = t;
        e->from = e->to;
        e->blend = 1.0f;
    }
}

/* MN9Zk06Pawn.DropContainer -> MN9Shell_Zk06Container.Drop: SetBase(None), StateFall. MN9Shell_Zk06Drum.Drop also
   takes the carrier's FaceLR as its MoveLR and returns to the plane. */
static void zk06_drop(Enemies *s, Enemy *e) {
    if (e->carry < 0) return;
    Enemy *b = &s->e[e->carry];
    b->carry = -1;
    b->state = EST_FALL;
    b->vy = b->vz = 0.0f;
    if (b->type == ENEMY_DRUM) {
        b->state_time = 0.0f;
        b->facing = e->facing;
        b->x = 0.0f;
        b->satellites[0] = (int)(e - s->e);
    }
    e->carry = -1;
    zk06_refresh_anim(s, e);
}

static void bs11_open_crate(Enemies *s, const Enemy *b);
static void damage_enemy(Enemies *s, const Player *p, int i, int damage, int dir);
static float player_center_z(const Player *p);
static void bs11_carrier_start_drop(Enemies *s, Enemy *e);

/* CreateExplosion: SeqEvent_Death (Kismet spawns normal crates' freight), ParentEnemy.BrokenCarryingObject, DyingMe. */
static void box_break(Enemies *s, Enemy *b) {
    if (!b->alive) return;
    if (b->carry >= 0) {
        Enemy *c = &s->e[b->carry];
        c->carry = -1;
        zk06_refresh_anim(s, c);
    }
    b->carry = -1;
    if (b->variant == BS11_CRATE_ZK34 || b->variant == BS11_CRATE_ZK35) bs11_open_crate(s, b);
    b->alive = 0;
    add_event(s, EEV_BOX_BREAK, (int)(b - s->e), -1, b->y, b->z);
}

static void zk06_goto(Enemies *s, Enemy *e, int state, const Player *p) {
    if (e->state == EST_ATTACK) set_propeller(s, e, 0);
    if (e->state == EST_TURN) e->ay = 0.0f;
    const int from = e->state;
    set_state(e, state);
    e->phase = 0;
    e->wait = 0.0f;
    const int i = (int)(e - s->e);
    switch (state) {
    case EST_IDLE:  /* StateStay */
        e->vy = e->vz = e->ay = e->az = 0.0f;
        e->force_stop = 0;
        set_anim(s, e, EA_STAY);
        e->wait = ZK06_STAY_TIME;
        break;
    case EST_MOVE:
        set_anim(s, e, EA_MOVE_START);
        e->speed_max = ZK06_SPEED * ZK06_SPEED_SCALE;
        e->ay = ZK06_ACCEL * (float)e->facing;
        e->az = 0.0f;
        break;
    case EST_TURN:
        e->ay = ZK06_TURN_BRAKE * -(float)e->facing;
        e->az = 0.0f;
        restart_anim(s, e, EA_TURN);
        e->anim_rate = ZK06_ACTION_RATE;
        break;
    case EST_DROP:
        e->vy = e->vz = e->ay = e->az = 0.0f;
        e->no_weak_state = 1;
        e->wait = 0.1f;
        break;
    case EST_OMEN:  /* StateAttackAlert */
        e->vy = e->vz = e->ay = e->az = 0.0f;
        e->target_y = p ? p->y : e->y;
        restart_anim(s, e, EA_OMEN);
        e->anim_rate = ZK06_ATTACK_RATE;
        add_event(s, EEV_ARM_CLOSE, i, -1, e->y, e->z);
        break;
    case EST_ATTACK: {  /* CalcAttackRoute */
        const float t = ZK06_ATTACK_TIME / ZK06_SPEED_SCALE, half = t * 0.5f;
        e->attack_z = e->z;
        e->az = 2.0f * ZK06_ATTACK_HEIGHT / (half * half);
        e->vz = -e->az * half * 1.2f;
        e->vy = 2.0f * (e->target_y - e->y) / t * 1.2f;
        e->ay = 0.0f;
        e->speed_max = ZK06_ATTACK_SPEED * ZK06_SPEED_SCALE;
        set_anim(s, e, EA_ATTACK);
        set_propeller(s, e, 1);
        add_event(s, EEV_FALL_ATTACK, i, -1, e->y, e->z);
        break;
    }
    case EST_BRAKE:  /* StateAttackBreak */
        e->az = ZK06_BREAK_ACCEL;
        e->speed_max = 300.0f;
        restart_anim(s, e, EA_BRAKE);
        e->anim_rate = ZK06_ACTION_RATE;
        break;
    case EST_RETURN:
        e->speed_max = ZK06_RETURN_SPEED * ZK06_SPEED_SCALE;
        set_anim(s, e, EA_STAY);
        e->vy = e->vz = e->ay = 0.0f;
        e->az = 1000.0f;
        break;
    case EST_DAMAGE:
    case EST_WEAK:
        if (from == EST_ATTACK || from == EST_BRAKE) e->force_stop = 1;
        e->vy = e->vz = e->ay = e->az = 0.0f;
        restart_anim(s, e, EA_DAMAGE);
        if (state == EST_WEAK) {
            zk06_drop(s, e);
            e->no_weak_state = 1;
        }
        break;
    default:
        break;
    }
}

/* PHYS_Flying: Velocity += Acceleration dt, capped at the move speed; walls, floors and ceilings stop it. */
static void zk06_fly(Enemy *e, const Level *lv, const CollisionGrid *g, float dt) {
    e->vy += e->ay * dt;
    e->vz += e->az * dt;
    const float speed = sqrtf(e->vy * e->vy + e->vz * e->vz);
    if (speed > e->speed_max && speed > 0.0f) {
        e->vy *= e->speed_max / speed;
        e->vz *= e->speed_max / speed;
    }
    fly_move(e, lv, g, 0.0f, dt);
}

/* StateMove.IsInPlayer: SearchMultiPlayerBox ahead (BoxSize.Y + radius) and below (BoxSize.Z); the wide
   CheckPlayerSizeContainer only while a container hangs below it. */
static int zk06_in_player(const Enemies *s, const Enemy *e, const Player *p) {
    const int container = e->carry >= 0 && s->e[e->carry].type != ENEMY_DRUM;
    const float reach = container ? ZK06_CHECK_Y : DRUM_CHECK_Y;
    const float cy = e->y + (reach + INFO[ENEMY_ZK06].radius) * (float)e->facing, cz = e->z - ZK06_CHECK_Z;
    return p->dead_time <= 0.0f && fabsf(p->y - cy) < reach && fabsf(p->z + 64.0f - cz) < ZK06_CHECK_Z;
}

static void update_zk06(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const EnemyInfo *info = &INFO[e->type];
    const int done = anim_done(s, e);
    if ((e->sound_time -= dt) <= 0.0f) {  /* StartSEProppeller from StateHidden.EndState on */
        add_event(s, EEV_PROPELLER, (int)(e - s->e), -1, e->y, e->z);
        e->sound_time += e->propeller ? ZK06_PROPELLER_SOUND * 0.5f : ZK06_PROPELLER_SOUND;
    }
    switch (e->state) {
    case EST_APPEAR_UP:
        e->spin = fminf(360.0f, e->spin + dt * 180.0f);
        zk06_appear_up(e, p, fminf(e->state_time / ZK06_APPEAR_UP_TIME, 1.0f));
        if (e->state_time >= ZK06_APPEAR_UP_TIME) {
            /* StateAppearMove.BeginState: AppearMoveNormalVec = MoveVec rotated by (pitch 90, roll 270). */
            const float d[3] = {-e->x, e->base_y - e->y, e->base_z - e->z};
            const float len = fmaxf(sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), 1e-3f);
            e->app_from[0] = e->x;
            e->app_from[1] = e->y;
            e->app_from[2] = e->z;
            e->arc[0] = -d[1] / len;
            e->arc[1] = -d[2] / len;
            e->arc[2] = d[0] / len;
            set_state(e, EST_APPEAR_MOVE);
        }
        break;
    case EST_APPEAR_MOVE: {
        const float t = fminf(e->state_time / ZK06_APPEAR_MOVE_TIME, 1.0f);
        float r = e->state_time / (ZK06_APPEAR_MOVE_TIME * 0.5f);
        if (r > 1.0f) r = fmaxf(0.0f, 2.0f - r);
        const float off = ZK06_APPEAR_WIDTH * r * (2.0f - r);
        const float to[3] = {0.0f, e->base_y, e->base_z};
        e->x = e->app_from[0] + (to[0] - e->app_from[0]) * t + e->arc[0] * off;
        e->y = e->app_from[1] + (to[1] - e->app_from[1]) * t + e->arc[1] * off;
        e->z = e->app_from[2] + (to[2] - e->app_from[2]) * t + e->arc[2] * off;
        if (e->state_time >= ZK06_APPEAR_MOVE_TIME) {
            e->x = 0.0f;
            e->y = e->base_y;
            e->z = e->base_z;
            set_state(e, EST_APPEAR_END);  /* AnimNodeInvertFront blend, Velocity.Z -500, Acceleration.Z 2000 */
            e->speed_max = 500.0f;
            e->vy = e->ay = 0.0f;
            e->vz = -500.0f;
            e->az = 2000.0f;
        }
        break;
    }
    case EST_APPEAR_END:
        e->spin = fmaxf(270.0f, e->spin - dt * 450.0f);
        if (e->vz > 0.0f) {
            e->speed_max = 1500.0f;
            e->az = 1500.0f;
        }
        if (e->z > e->base_z) {
            e->z = e->base_z;
            e->spin = 270.0f;
            zk06_goto(s, e, EST_IDLE, p);
        }
        break;
    case EST_IDLE:
        if ((e->wait -= dt) <= 0.0f) zk06_goto(s, e, EST_MOVE, p);
        break;
    case EST_MOVE: {
        if (e->anim == EA_MOVE_START && done) set_anim(s, e, EA_MOVE);
        const float to_player = p->y - e->y;
        if (e->carry >= 0 && fabsf(e->base_y - e->y) > ZK06_MOVE_LIMIT) zk06_goto(s, e, EST_DROP, p);
        else if (zk06_in_player(s, e, p)) zk06_goto(s, e, e->carry >= 0 ? EST_DROP : EST_OMEN, p);
        else if (p->dead_time <= 0.0f && to_player * (float)e->facing < 0.0f && fabsf(to_player) > ZK06_TURN_MARGIN)
            zk06_goto(s, e, EST_TURN, p);
        break;
    }
    case EST_TURN:
        if (e->anim == EA_TURN && done) {
            e->facing = -e->facing;  /* SetFaceLR(FaceLR < 0, true) */
            restart_anim(s, e, EA_TURN_REV);
            e->anim_rate = ZK06_ACTION_RATE;
        } else if (e->anim == EA_TURN_REV && done) {
            zk06_goto(s, e, EST_IDLE, p);
        }
        break;
    case EST_DROP:
        if (e->phase == 0 && (e->wait -= dt) <= 0.0f) {
            e->phase = 1;
            restart_anim(s, e, EA_DROP_OMEN);
            e->anim_rate = ZK06_ACTION_RATE;
        } else if (e->phase == 1 && done) {
            e->phase = 2;
            e->wait = ZK06_DROP_START;
        } else if (e->phase == 2 && (e->wait -= dt) <= 0.0f) {
            e->phase = 3;
            add_event(s, EEV_ARM_OPEN, (int)(e - s->e), -1, e->y, e->z);
            restart_anim(s, e, EA_DROP);
            e->anim_rate = ZK06_ACTION_RATE;
            zk06_drop(s, e);
        } else if (e->phase == 3 && done) {
            e->phase = 4;
            e->wait = ZK06_DROP_END;
        } else if (e->phase == 4 && (e->wait -= dt) <= 0.0f) {
            zk06_goto(s, e, EST_IDLE, p);
        }
        break;
    case EST_OMEN:
        if (e->phase == 0 && done) {
            e->phase = 1;
            e->wait = ZK06_ALERT_TIME;
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) {
            zk06_goto(s, e, EST_ATTACK, p);
        }
        break;
    case EST_ATTACK: {
        if (wall_ahead(e, lv, g, e->z - info->half_height, e->z + info->half_height, ZK06_CHECK_WALL)) {
            zk06_goto(s, e, EST_RETURN, p);
        } else if (COLLIDE_HIT_CEILING(ceiling_over(e, lv, g, e->z + info->half_height,
                                                    e->z + info->half_height + ZK06_CHECK_WALL))) {
            e->base_z = e->z;
            zk06_goto(s, e, EST_IDLE, p);
        } else if (e->vz > 0.0f && e->z > e->attack_z) {
            zk06_goto(s, e, EST_BRAKE, p);
        }
        break;
    }
    case EST_BRAKE:
        e->az = ZK06_BREAK_ACCEL;
        if (e->z <= e->base_z) {
            e->z = e->base_z;
            e->vy = e->vz = e->ay = e->az = 0.0f;
            if (done) zk06_goto(s, e, EST_IDLE, p);
        }
        break;
    case EST_RETURN:
        if (fabsf(e->base_z - e->z) < ZK06_RETURN_DIST || e->base_z + ZK06_RETURN_DIST < e->z) {
            e->z = e->base_z;
            zk06_goto(s, e, EST_IDLE, p);
        }
        break;
    case EST_DAMAGE:
        if (done) zk06_goto(s, e, e->force_stop ? EST_RETURN : EST_IDLE, p);
        break;
    case EST_WEAK:  /* weakened: hovers where it was hit until absorbed (user decision: no flying on) */
        if (e->anim == EA_DAMAGE && done) set_anim(s, e, EA_STAY);
        break;
    default:
        zk06_goto(s, e, EST_IDLE, p);
        break;
    }
    if (e->state == EST_APPEAR_UP || e->state == EST_APPEAR_MOVE) {
        e->yaw = (e->spin - 90.0f) * 3.14159265f / 180.0f;
    } else {
        if (e->state != EST_APPEAR_END) e->spin = e->facing > 0 ? 90.0f : 270.0f;
        e->yaw = (e->spin - 90.0f) * 3.14159265f / 180.0f;
        zk06_fly(e, lv, g, dt);
    }
}

/* StateBind of the container and the drum: CheckWall ahead tells the carrier to drop it. */
static void update_freight(Enemies *s, const Enemy *b, const Player *p, const Level *lv, const CollisionGrid *g) {
    const EnemyInfo *info = &INFO[b->type];
    Enemy *c = &s->e[b->carry];
    if (c->state == EST_APPEAR_UP || c->state == EST_APPEAR_MOVE || c->state == EST_APPEAR_END ||
        c->state == EST_DROP || c->state == EST_WEAK)
        return;
    const float dir = (float)c->facing, front = b->y + dir * (info->radius + BOX_CHECK_WALL);
    const float wall = collide_sweep(g, lv, b->z - info->half_height + 1.0f, b->z + info->half_height, b->y, front);
    if ((wall - front) * dir < 0) {  /* NotifyCarryingObjectTouchWorld */
        if (c->variant & ZK06_BS11_CARRIER) bs11_carrier_start_drop(s, c);
        else zk06_goto(s, c, EST_DROP, p);
    }
}

/* MN9Shell_Zk06Drum.CreateExplosion: HurtRadius is HG_Neutral, so it reaches Beck and the enemies alike. */
static void drum_explode(Enemies *s, Player *p, Enemy *d) {
    if (!d->alive) return;
    if (d->carry >= 0) {  /* ParentEnemy.BrokenCarryingObject */
        Enemy *c = &s->e[d->carry];
        c->carry = -1;
        zk06_refresh_anim(s, c);
    }
    d->carry = -1;
    d->alive = 0;
    const float cy = d->y, cz = d->z + DRUM_BLAST_Z;
    add_event(s, EEV_DRUM_EXPLODE, (int)(d - s->e), -1, cy, cz);
    int damage = DRUM_FIRST_DAMAGE;
    const float py = p->y - cy, pz = player_center_z(p) - cz, player_reach = DRUM_BLAST_RADIUS + 34.0f;
    if (p->dead_time <= 0.0f && !p->hidden && py * py + pz * pz < player_reach * player_reach) {
        if (player_vulnerable(p)) player_hurt_combat(p, damage, cy);
        damage = DRUM_DAMAGE;
    }
    for (int i = 0; i < s->count; i++) {
        const Enemy *e = &s->e[i];
        if (!e->alive || !e->active || e->appear > 0.0f || fabsf(e->x) >= 10.0f || !enemy_solid(s, e)) continue;
        const float dy = e->y - cy, dz = e->z - cz, reach = DRUM_BLAST_RADIUS + INFO[e->type].radius;
        if (dy * dy + dz * dz >= reach * reach) continue;
        damage_enemy(s, p, i, damage, dy < 0.0f ? -1 : 1);
        damage = DRUM_DAMAGE;
    }
}

/* AppendBadStatusFreeze: damage no longer sets it off, ReadyExplosion runs again from WaitTimeFrozenEnd. */
static void drum_freeze(Enemy *d) {
    d->armor = 1;
    d->wait = DRUM_FROZEN_LIFE;
}

static int drum_armed(const Enemy *d) {
    return d->carry < 0 && (d->state != EST_FALL || d->state_time >= DRUM_ARM_TIME);
}

/* Touch. Port choice: its own carrier doesn't set it off; at ZK06_SPEED_SCALE that one often swoops right into it. */
static int drum_touches(const Enemies *s, const Enemy *d) {
    float db[4], eb[4];
    box(d, db);
    for (int i = 0; i < s->count; i++) {
        const Enemy *e = &s->e[i];
        if (e == d || (i == d->satellites[0] && e->type == ENEMY_ZK06) || !e->alive || !e->active || e->appear > 0.0f ||
            fabsf(e->x) >= 10.0f || !enemy_solid(s, e))
            continue;
        box(e, eb);
        if (overlap(db, eb)) return 1;
    }
    return 0;
}

/* MN9Shell_Zk06Drum: StateFall -> StateLand -> StateBound (hops towards MoveLR, Lifetime starts) -> StateMove rolls on;
   a wall, a landing after rolling off an edge, any touch or damage and the end of Lifetime explode it. */
static void update_drum(Enemies *s, Enemy *d, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float h = INFO[d->type].half_height;
    if (d->force_stop || (d->wait > 0.0f && (d->wait -= dt) <= 0.0f)) {  /* StateExplosion */
        drum_explode(s, p, d);
        return;
    }
    if (d->carry >= 0) {
        update_freight(s, d, p, lv, g);
        return;
    }
    if (drum_armed(d) && drum_touches(s, d)) {
        drum_explode(s, p, d);
        return;
    }
    const int rolling = d->state == EST_MOVE;
    if (rolling) {
        d->vy += DRUM_SPEED * (float)d->facing * dt;
        d->vy = fmaxf(-DRUM_SPEED, fminf(DRUM_SPEED, d->vy));
    }
    d->angle += d->vy * dt;
    if (move_side(d, lv, g, d->z - h + 36.0f, d->z + h - 1.0f, d->vy * dt, 0.0f)) {
        if (rolling) {
            drum_explode(s, p, d);
            return;
        }
        d->vy = 0.0f;
    }
    const float feet = d->z - h;
    if (rolling && d->grounded) {
        const float ground = floor_under(d, lv, g, feet + 36.0f, feet - 36.0f);
        if (COLLIDE_HIT_GROUND(ground)) d->z = ground + h;
        else d->grounded = 0, d->vz = 0.0f;
        return;
    }
    const float limit = d->state == EST_FALL ? DRUM_FALL_SPEED : rolling ? DRUM_SPEED : DRUM_BOUND_SPEED;
    d->vz = fmaxf(d->vz + GRAVITY * dt, -limit);
    const float drop = d->vz * dt;
    const float ground = d->vz <= 0.0f ? floor_under(d, lv, g, feet + 36.0f, feet + drop - 0.5f) : COLLIDE_NO_GROUND;
    if (!COLLIDE_HIT_GROUND(ground)) {
        d->z += drop;
        return;
    }
    d->z = ground + h;
    if (rolling) {
        drum_explode(s, p, d);
        return;
    }
    add_event(s, EEV_DRUM_LAND, (int)(d - s->e), -1, d->y, d->z);
    if (d->state == EST_FALL) {
        set_state(d, EST_MOVE_START);  /* StateBound */
        d->vz = DRUM_BOUND_SPEED;
        d->vy = DRUM_BOUND_SIDE * (float)d->facing;
        d->wait = DRUM_LIFE;
    } else {
        set_state(d, EST_MOVE);
        d->vz = 0.0f;
        d->grounded = 1;
    }
}

/* MN9Shell_Zk06Container: StateBind follows 'Box' (see enemies_update);
   StateFall falls until Landed -> StateLand: LandSe, CreateExplosion. */
static void update_box(Enemies *s, Enemy *b, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const EnemyInfo *info = &INFO[b->type];
    if (b->carry >= 0) {
        update_freight(s, b, p, lv, g);
        return;
    }
    b->vz = fmaxf(b->vz + GRAVITY * dt, -BOX_TERMINAL);
    const float bottom = b->z - info->half_height, drop = b->vz * dt;
    const float ground = floor_under(b, lv, g, bottom + 36.0f, bottom + drop - 0.5f);
    if (COLLIDE_HIT_GROUND(ground) && b->vz <= 0.0f) {
        b->z = ground + info->half_height;
        add_event(s, EEV_BOX_LAND, (int)(b - s->e), -1, b->y, b->z);
        box_break(s, b);
    } else {
        b->z += drop;
    }
}

/* MN9Zk01Shield: Zk01 and an armoured Zk33. */
static int zk01_shielded(const Enemy *e) { return e->type == ENEMY_ZK01 || (e->type == ENEMY_ZK33 && e->armor); }

/* IsPlayerInRange: ScanDistance ahead, ScanHeight around Location + ScanHeightOffset (CanSeePlayer not traced). */
static int zk01_in_range(const Enemy *e, const Player *p) {
    if (p->dead_time > 0.0f) return 0;
    const float ahead = (p->y - e->y) * (float)e->facing;
    return ahead >= 0.0f && ahead <= ZK01_SCAN && fabsf(p->z + 64.0f - (e->z + ZK01_SCAN_OFFSET)) <= ZK01_SCAN_HEIGHT * 0.5f;
}

/* Moveforward's checks: patrol range from BaseLocation on the StartDirection side, IsHittingWall, IsInLedge. */
static int zk01_can_move(const Enemy *e, const Level *lv, const CollisionGrid *g) {
    if (!e->grounded) return 0;
    const int start_right = e->spawn_facing > 0;
    if (fabsf(e->base_y - e->y) > ZK01_MOVE_DISTANCE) {
        if ((e->facing < 0 && !start_right) || (e->facing > 0 && start_right)) return 0;
    } else if ((e->y > e->base_y && e->facing > 0 && !start_right) || (e->y < e->base_y && e->facing < 0 && start_right)) {
        return 0;
    }
    const EnemyInfo *info = &INFO[e->type];
    const float dir = (float)e->facing, feet = e->z - info->half_height;
    if (wall_ahead(e, lv, g, feet + 36.0f, e->z + info->half_height, ZK01_WALL - info->radius)) return 0;
    return COLLIDE_HIT_GROUND(collide_down(g, lv, e->y + dir * ZK01_LEDGE, feet + 36.0f, feet - ZK01_LEDGE_HEIGHT));
}

static void zk01_goto(Enemies *s, Enemy *e, int state) {
    if (e->state == EST_OMEN && state != EST_OMEN) e->shield_hit = 0;  /* StateAlert.EndState */
    set_state(e, state);
    e->phase = 0;
    e->shots = 0;
    if (state == EST_OMEN) e->wait = ZK01_BEFORE_BEFORE;      /* label Begin */
    else if (state == EST_TURN) {
        e->wait = ZK01_BEFORE_TURN;
        set_anim(s, e, EA_STAY);
    } else if (state == EST_DAMAGE) {
        e->wait = ZK01_AFTER_DAMAGE;
        restart_anim(s, e, EA_DAMAGE);
    } else if (state == EST_IDLE) {
        set_anim(s, e, EA_STAY);
    }
}

/* ShieldWasHit: Defense, then (first time) StateAlert at label ShieldWasHit. */
static void zk01_shield_hit(Enemies *s, Enemy *e) {
    if (e->state != EST_OMEN && e->state != EST_IDLE && e->state != EST_TURN) return;
    if (e->anim != EA_STAY && e->anim != EA_MOVE && e->anim != EA_TURN && e->anim != EA_DEFENSE &&
        e->anim != EA_RETURN && e->anim != EA_DAMAGE)
        return;
    restart_anim(s, e, EA_DEFENSE);
    if (e->shield_hit) return;
    zk01_goto(s, e, EST_OMEN);
    e->shield_hit = 1;
    e->wait = ZK01_AFTER_SHIELD_HIT;
}

static void update_zk01(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    float target = 0.0f;
    const float speed = e->weak ? ZK01_WEAK_SPEED : ZK01_SPEED;
    const int done = anim_done(s, e);
    switch (e->state) {
    case EST_FALL:  /* StateFalling: JumpDown; Landed -> Landing, Sleep(0.7), StateStay */
        if (e->phase == 0) {
            set_anim(s, e, EA_FALL);
            if (e->grounded) {
                e->phase = 1;
                e->wait = ZK01_LANDING;
                restart_anim(s, e, EA_LAND);
            }
        } else if ((e->wait -= dt) <= 0.0f) {
            zk01_goto(s, e, EST_IDLE);
        }
        break;
    case EST_IDLE: {  /* StateStay.Tick */
        const float dy = p->y - e->y, dz = p->z + 64.0f - e->z;
        if (!e->start_move && dy * dy + dz * dz < ZK01_START_MOVE * ZK01_START_MOVE) e->start_move = 1;
        if (zk01_in_range(e, p)) {
            set_anim(s, e, EA_TURN);
            zk01_goto(s, e, EST_OMEN);
        } else if (e->start_move && !e->dont_move) {
            if (!zk01_can_move(e, lv, g)) {
                set_anim(s, e, EA_TURN);
                zk01_goto(s, e, EST_TURN);
            } else {
                if (e->anim != EA_DEFENSE || done) set_anim(s, e, EA_MOVE);
                target = speed * (float)e->facing;
            }
        }
        break;
    }
    case EST_TURN:  /* StateTurning */
        if (zk01_in_range(e, p)) {
            zk01_goto(s, e, EST_OMEN);
        } else if ((e->wait -= dt) <= 0.0f) {
            if (e->phase == 0) {
                e->facing = -e->facing;  /* TurnAround */
                e->phase = 1;
                e->wait = ZK01_AFTER_TURN;
            } else {
                zk01_goto(s, e, EST_IDLE);
            }
        }
        break;
    case EST_OMEN:  /* StateAlert */
        if ((e->wait -= dt) > 0.0f) break;
        if (e->phase == 0 || e->phase == 4) {  /* AfterBegin */
            if (e->phase == 4 && !zk01_in_range(e, p)) {
                zk01_goto(s, e, EST_IDLE);
                break;
            }
            restart_anim(s, e, EA_OMEN);
            e->wait += e->shield_hit ? ZK01_AFTER_SHIELD_HIT : e->weak ? ZK01_BEFORE_SHOOT_WEAK : ZK01_BEFORE_SHOOT;
            e->phase = 1;
        } else if (e->phase == 1) {  /* shoot */
            float muzzle[3];
            if (!enemy_socket(s, e, "Fire", muzzle)) enemy_center(s, e, muzzle);
            fire(s, e, muzzle, 0.0f);
            restart_anim(s, e, EA_ATTACK);
            if (++e->shots < ZK01_SHOTS) {
                e->wait += ZK01_BETWEEN_SHOTS;
            } else {
                e->shots = 0;
                e->shield_hit = 0;
                e->wait += ZK01_AFTER_SHOOT;
                e->phase = 2;
            }
        } else if (e->phase == 2) {
            set_anim(s, e, EA_RETURN);
            e->wait += ZK01_AFTER_RETURN;
            e->phase = 4;
        }
        break;
    case EST_DAMAGE:
        if ((e->wait -= dt) <= 0.0f) {
            if (e->damage_dir * e->facing > 0) e->facing = -e->facing;  /* StateDamage.EndState TurnAround */
            zk01_goto(s, e, EST_OMEN);
        }
        break;
    default:
        zk01_goto(s, e, EST_IDLE);
        break;
    }
    e->vy = approach(e->vy, target, (target != 0.0f ? ZK01_ACCEL : 4.0f * ZK01_ACCEL) * dt);
    walker_physics(e, lv, g, dt);
    if (!e->grounded && e->state != EST_FALL && e->state != EST_DAMAGE) zk01_goto(s, e, EST_FALL);
    turn_body(e, ZK01_TURN_SPEED, dt);
    float shield[3];
    if (enemy_socket(s, e, "Shield", shield)) {
        e->shield_y = shield[1];
        e->shield_z = shield[2];
    } else {
        e->shield_y = e->y + (float)e->facing * 40.0f;
        e->shield_z = e->z;
    }
}

static void zk04_goto(Enemies *s, Enemy *e, int state) {
    set_state(e, state);
    e->phase = 0;
    const int anim = state == EST_MOVE ? EA_MOVE : state == EST_BACK ? EA_BACK :
                     state == EST_MOVE_START ? EA_MOVE_START : state == EST_MOVE_STOP ? EA_BRAKE :
                     state == EST_BACK_START ? EA_BACK_START : state == EST_BACK_STOP ? EA_BACK_STOP : EA_STAY;
    set_anim(s, e, anim);
    if (state == EST_MOVE || state == EST_BACK)
        add_event(s, state == EST_MOVE ? EEV_MOVE_FRONT : EEV_MOVE_BACK, (int)(e - s->e), -1, e->y, e->z);
}

static void update_zk04(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    float target = 0.0f;
    const int done = anim_done(s, e);
    if (enemy_weakened(e)) {
        if (e->anim != EA_WEAK_START && e->anim != EA_WEAK) restart_anim(s, e, EA_WEAK_START);
        else if (e->anim == EA_WEAK_START && done) set_anim(s, e, EA_WEAK);
        e->vy = 0.0f;
    } else {
        switch (e->state) {
        case EST_IDLE:
            if (e->state_time >= 0.2f && fabsf(p->y - e->y) < 1250.0f && fabsf(p->z + 64.0f - e->z) < 550.0f)
                zk04_goto(s, e, EST_MOVE);
            break;
        case EST_MOVE:
        case EST_BACK: {
            const int back = e->state == EST_BACK;
            const float wave = back ? 0.9f * 0.33f : 0.9f;
            target = 600.0f * (float)e->facing * (back ? -1.0f : 1.0f);  /* MoveSpeedMax[0] */
            const float feet = e->z - 60.0f;
            const float ahead = e->y + (float)e->facing * (2.0f * INFO[e->type].radius + 35.0f);
            const float floor = collide_down(g, lv, ahead, e->z - 15.0f, e->z - 115.0f);
            if (!back && (wall_ahead(e, lv, g, feet + 36.0f, e->z + 60.0f, 50.0f) ||
                          !COLLIDE_HIT_GROUND(floor) || (e->y - e->base_y) * e->facing > 750.0f)) {
                zk04_goto(s, e, EST_MOVE_STOP);
                target = 0.0f;
            } else if (e->state_time >= wave + 0.1f) {
                zk04_goto(s, e, back ? EST_BACK_STOP : EST_BACK_START);
                target = 0.0f;
            } else if (e->state_time >= wave) target = 0.0f;
            break;
        }
        case EST_MOVE_START:
        case EST_BACK_START:
        case EST_BACK_STOP:
            if (done) zk04_goto(s, e, e->state == EST_BACK_START ? EST_BACK : EST_MOVE);
            break;
        case EST_MOVE_STOP:
            if (done) zk04_goto(s, e, EST_TURN);
            break;
        case EST_TURN:
            if (!e->phase && e->state_time >= 0.5f) { e->facing = -e->facing; e->phase = 1; }
            if (e->state_time >= 0.8f) zk04_goto(s, e, EST_MOVE_START);
            break;
        case EST_DAMAGE:
            set_anim(s, e, EA_DAMAGE);
            if (done && e->state_time >= 0.1f) zk04_goto(s, e, EST_IDLE);
            break;
        default:
            zk04_goto(s, e, EST_IDLE);
            break;
        }
        e->vy = approach(e->vy, target, (target != 0.0f ? 2000.0f : 4400.0f)  /* MoveAccele[0] */ * dt);
    }
    walker_physics(e, lv, g, dt);
    turn_body(e, 7.0f, dt);
}

static float beam_limit(const Level *lv, const CollisionGrid *grid, const float from[3], float dy, float dz,
                        float length) {
    /* Vertical beams: one ray already returns the nearest surface the 8-unit march would find. */
    if (dy == 0.0f) {
        const float end = from[2] + dz * length;
        if (dz > 0.001f) {
            const float hit = collide_up(grid, lv, from[1], from[2], end);
            if (COLLIDE_HIT_CEILING(hit)) return (hit - from[2]) / dz;
        } else if (dz < -0.001f) {
            const float hit = collide_down(grid, lv, from[1], from[2], end);
            if (COLLIDE_HIT_GROUND(hit)) return (hit - from[2]) / dz;
        }
        return length;
    }
    for (float distance = 0.0f; distance < length; distance += 8.0f) {
        const float end = fminf(distance + 8.0f, length);
        const float y0 = from[1] + dy * distance, y1 = from[1] + dy * end;
        const float z0 = from[2] + dz * distance, z1 = from[2] + dz * end;
        if (fabsf(dy) > 0.001f) {
            const float hit = collide_sweep(grid, lv, fminf(z0, z1), fmaxf(z0, z1), y0, y1);
            if ((hit - y1) * dy < 0.0f) return distance + fabsf((hit - y0) / dy);
        }
        if (dz > 0.001f) {
            const float hit = collide_up(grid, lv, y1, z0, z1);
            if (COLLIDE_HIT_CEILING(hit)) return distance + (hit - z0) / dz;
        } else if (dz < -0.001f) {
            const float hit = collide_down(grid, lv, y1, z0, z1);
            if (COLLIDE_HIT_GROUND(hit)) return distance + (hit - z0) / dz;
        }
    }
    return length;
}

static int beam_touches(const float from[3], const float to[3], const float bounds[4], float radius) {
    float enter = 0.0f, leave = 1.0f;
    for (int axis = 0; axis < 2; axis++) {
        const float delta = to[axis + 1] - from[axis + 1];
        const float low = bounds[axis] - radius, high = bounds[axis + 2] + radius;
        if (fabsf(delta) < 0.001f) {
            if (from[axis + 1] < low || from[axis + 1] > high) return 0;
        } else {
            const float first = (low - from[axis + 1]) / delta, last = (high - from[axis + 1]) / delta;
            enter = fmaxf(enter, fminf(first, last));
            leave = fminf(leave, fmaxf(first, last));
            if (enter > leave) return 0;
        }
    }
    return 1;
}

/* MN9Zk09Pawn's per-difficulty times, Normal: UpdateMoveSpeedStayTime[0], AttackSignTime[0] plus Sleep(0.1). */
#define ZK09_SLOW_TIME 0.75f
#define ZK09_SIGN_TIME 0.6f
/* Search box half height 250. Beck stands exactly on the floor here, where the engine holds a pawn about 2 units above
   it; under a 512-unit ceiling he would miss the box by 3. */
#define ZK09_SEARCH_Z 254.0f

static void zk09_goto(Enemies *s, Enemy *e, int state) {
    set_state(e, state);
    e->phase = 0;
    set_anim(s, e, state == EST_MOVE_START ? EA_MOVE_START : state == EST_MOVE ? EA_MOVE :
             state == EST_MOVE_STOP ? EA_BRAKE : state == EST_RETURN ? EA_RETURN :
             state == EST_OMEN ? EA_OMEN : state == EST_ATTACK ? EA_ATTACK : EA_STAY);
    int event = -1;
    if (state == EST_MOVE_START) { e->barrier = 1; event = EEV_LASER_READY; }
    if (state == EST_MOVE) event = EEV_LASER_MOVE;
    if (state == EST_MOVE_STOP) { e->attached = 1; e->vz = 0.0f; event = EEV_LASER_STICK; }
    if (state == EST_ATTACK) { e->laser_length = 0.0f; event = EEV_LASER_FIRE; }
    if (event >= 0) add_event(s, event, (int)(e - s->e), -1, e->y, e->z);
}

static int zk09_search(const Enemy *e, const Player *p, float width) {
    return fabsf(p->y - (e->base_y + e->facing * width)) < width &&
           fabsf(p->z + 64.0f - (e->base_z + (e->mount_under ? 125.0f : -125.0f))) < ZK09_SEARCH_Z;
}

static float zk09_surface(const Enemy *enemy, const Level *level, const CollisionGrid *grid, int up, float reach) {
    const float start = enemy->z + (up ? -35.0f : 35.0f);
    const float end = enemy->z + (up ? reach : -reach);
    float surface = up ? collide_up(grid, level, enemy->y, start, end) :
                         collide_down(grid, level, enemy->y, start, end);
    for (int side = -1; side <= 1; side += 2) {
        const float position = enemy->y + side * INFO[enemy->type].radius;
        const float hit = up ? collide_up(grid, level, position, start, end) :
                               collide_down(grid, level, position, start, end);
        surface = up ? fminf(surface, hit) : fmaxf(surface, hit);
    }
    return surface;
}

static void zk09_adjust(Enemy *e, const Level *lv, const CollisionGrid *grid) {
    if (!e->settled) {
        const float surface = zk09_surface(e, lv, grid, !e->mount_under, 350.0f);
        if (e->mount_under ? COLLIDE_HIT_GROUND(surface) : COLLIDE_HIT_CEILING(surface))
            e->z = surface + (e->mount_under ? 70.0f : -70.0f);
        e->base_z = e->z;
        e->settled = 1;
    }
}

static void update_zk09(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *grid, float dt) {
    if (enemy_weakened(e)) {
        e->vz = e->laser_length = e->aim = 0.0f;
        if (e->anim != EA_DAMAGE && e->anim != EA_WEAK) restart_anim(s, e, EA_DAMAGE);
        else if (e->anim == EA_DAMAGE && anim_done(s, e)) set_anim(s, e, EA_WEAK);
    } else {
        switch (e->state) {
        case EST_IDLE:
            if (zk09_search(e, p, 580.0f)) zk09_goto(s, e, EST_MOVE_START);
            break;
        case EST_MOVE_START:
            if (anim_done(s, e)) zk09_goto(s, e, EST_MOVE);
            break;
        case EST_MOVE: {
            const float direction = e->mount_under ? 1.0f : -1.0f;
            const int slow = e->state_time < ZK09_SLOW_TIME;
            e->vz = approach(e->vz, direction * (slow ? 100.0f : 1000.0f), (slow ? 1000.0f : 10000.0f) * dt);
            const float reach = 70.0f + fabsf(e->vz) * dt;
            const float surface = zk09_surface(e, lv, grid, e->mount_under, reach);
            if (e->mount_under ? COLLIDE_HIT_CEILING(surface) : COLLIDE_HIT_GROUND(surface)) {
                e->z = surface - direction * 70.0f;
                zk09_goto(s, e, EST_MOVE_STOP);
            } else e->z += e->vz * dt;
            break;
        }
        case EST_MOVE_STOP:
            if (anim_done(s, e)) zk09_goto(s, e, EST_RETURN);
            break;
        case EST_RETURN:
            if (e->state_time >= 0.5f && zk09_search(e, p, 500.0f)) zk09_goto(s, e, EST_OMEN);
            break;
        case EST_OMEN:
            if (anim_done(s, e) && !e->phase) {
                e->phase = 1;
                e->wait = ZK09_SIGN_TIME;
                add_event(s, EEV_LASER_CHARGE, (int)(e - s->e), -1, e->y, e->z);
            } else if (e->phase && (e->wait -= dt) <= 0.0f) zk09_goto(s, e, EST_ATTACK);
            break;
        case EST_ATTACK:
            if (e->state_time >= 1.0f) { e->laser_length = 0.0f; zk09_goto(s, e, EST_RETURN); }
            break;
        default:
            zk09_goto(s, e, EST_IDLE);
            break;
        }
    }
    if (e->state == EST_RETURN || e->state == EST_OMEN) {
        float fire[3];
        if (!enemy_socket(s, e, "Fire", fire)) enemy_center(s, e, fire);
        const float wanted = atan2f(p->z + 64.0f - fire[2], fmaxf(1.0f, (p->y - fire[1]) * e->facing));
        const float low = e->mount_under ? -0.8726646f : 0.0f, high = e->mount_under ? 0.3490659f : 0.5235988f;
        e->aim = approach(e->aim, fminf(high, fmaxf(low, wanted)), 6.2831853f * dt);
    }
    float bounds[4];
    player_box(p, bounds);
    if (e->barrier) {
        if (!enemy_socket(s, e, e->mount_under ? "WallD3" : "Wall3", e->barrier_from))
            enemy_center(s, e, e->barrier_from);
        const float direction = e->mount_under ? -1.0f : 1.0f;
        const float length = beam_limit(lv, grid, e->barrier_from, 0, direction, 384.0f);
        memcpy(e->barrier_to, e->barrier_from, sizeof(e->barrier_to));
        e->barrier_to[2] += direction * length;
        if (length > 0.0f && beam_touches(e->barrier_from, e->barrier_to, bounds, 15.0f)) player_hurt(p, 2, e->y);
    }
    if (e->state == EST_ATTACK && !enemy_weakened(e)) {
        if (!enemy_socket(s, e, "Fire", e->laser_from)) enemy_center(s, e, e->laser_from);
        const float dy = cosf(e->aim) * e->facing, dz = sinf(e->aim);
        e->laser_length = beam_limit(lv, grid, e->laser_from, dy, dz, fminf(533.0f, e->laser_length + 2000.0f * dt));
        memcpy(e->laser_to, e->laser_from, sizeof(e->laser_to));
        e->laser_to[1] += dy * e->laser_length;
        e->laser_to[2] += dz * e->laser_length;
        if (e->laser_length > 0.0f && beam_touches(e->laser_from, e->laser_to, bounds, 5.0f)) player_hurt(p, 2, e->y);
    }
}

static int drop_enemy_xel(Enemies *s, const Enemy *e, const float c[3]) {
    for (int i = 0; i < ENEMY_MAX_XELS; i++)
        if (!s->xels[i].active) {
            s->xels[i] = (EnemyXel){1, e->type, {c[0], c[1], c[2]}, 0.0f, XEL_LIFE, 2, 1.0f};
            return i;
        }
    return -1;
}

static void zk33_break(Enemies *s, Enemy *e, int type);
static void kill(Enemies *s, Enemy *e, int type) {
    if (e->type == ENEMY_ZK26DIV && e->carry >= 0 && e->carry < s->count) {
        if (s->e[e->carry].alive) kill(s, &s->e[e->carry], type);
        e->alive = e->active = 0;
        return;
    }
    if (e->type == ENEMY_ZK26 || e->type == ENEMY_ZK27 || e->type == ENEMY_ZK36)
        for (int side = 0; side < 2; side++) {
            const int child = e->satellites[side];
            if (child >= 0 && child < s->count) s->e[child].alive = s->e[child].active = 0;
        }
    if (e->type == ENEMY_BOX) {
        box_break(s, e);
        return;
    }
    if (e->type == ENEMY_DRUM) {
        e->force_stop = 1;
        return;
    }
    if (e->type == ENEMY_ZK33 && e->armor) {
        zk33_break(s, e, type);
        return;
    }
    if (e->type == ENEMY_ZK06) zk06_drop(s, e);  /* StartDying_Individual: Drop(true) */
    if (e->type == ENEMY_ZK51 && e->state == EST_ATTACK && s->zk51_clinging > 0) s->zk51_clinging--;
    if (e->trash >= 0) trash_vanish(s, e->trash);  /* MN9Zk05Pawn.KillShell */
    float c[3];
    enemy_center(s, e, c);
    const int xel = type == EEV_ABSORB ? drop_enemy_xel(s, e, c) : -1;
    const int index = (int)(e - s->e);
    add_event(s, type, index, xel, c[1], c[2]);
    e->alive = 0;
    if (enemy_is_zk40(e->type))
        for (int i = 0; i < ENEMY_MAX_BULLETS; i++) {
            EnemyBullet *b = &s->bullets[i];
            if (!b->active || b->fx_kind != BULLET_FX_ZK40 || b->piece_parent != index) continue;
            b->active = 0;
            add_event(s, EEV_BULLET_VANISH, -1, i, b->pos[1], b->pos[2]);
        }
}

/* ---- Military Base types ---- */

/* MN9Shell_BulletNormal (and missiles) along (vy, vz); homing > 0 steers towards Beck after homing_delay. */
static int fire_vec(Enemies *s, Enemy *e, float y, float z, float vy, float vz, float life, float homing_delay,
                    float homing) {
    if (s->hold_fire) return -1;
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++) {
        EnemyBullet *b = &s->bullets[i];
        if (b->active) continue;
        memset(b, 0, sizeof(*b));
        b->active = b->angled = 1;
        b->dir = vy < 0.0f ? -1 : 1;
        b->vy = vy;
        b->vz = vz;
        b->speed = sqrtf(vy * vy + vz * vz);
        b->life = life;
        b->homing_delay = homing_delay;
        b->homing = homing;
        b->pos[0] = s->plane_x;
        b->pos[1] = y;
        b->pos[2] = z;
        add_event(s, EEV_FIRE, e ? (int)(e - s->e) : -1, i, y, z);
        return i;
    }
    return -1;
}

int enemies_fire(Enemies *s, float y, float z, float vy, float vz, float life, float homing_delay, float homing,
                 int damage) {
    const int i = fire_vec(s, NULL, y, z, vy, vz, life, homing_delay, homing);
    if (i >= 0) s->bullets[i].damage = damage;
    return i;
}

int enemies_fire_bs02(Enemies *s, int kind, const float at[3], float vy, float vz, float freeze, const float arena[4]) {
    const int barrage = kind == BULLET_FX_BS02_BARRAGE, bound = kind == BULLET_FX_BS02_BOUND;
    const float radius = 30.0f;  /* CollisionCylinder and FreezeBreathSingle.CheckRadius */
    const float left = arena[0] + radius, right = arena[2] - radius;
    const int event = s->event_count;
    /* Bound.MaxSpeed caps the launch; StateBound's falling physics sets its own vertical kick. */
    if (bound) vy = fmaxf(-1000.0f, fminf(1000.0f, vy));
    const int i = enemies_fire(s, fmaxf(left, fminf(right, at[1])), at[2], vy, vz,
                               barrage ? .2f : 0, 0, 0, barrage ? 3 : 2);
    if (i < 0) return i;
    EnemyBullet *b = &s->bullets[i];
    b->pos[0] = at[0];
    b->fx_kind = kind;
    b->radius = radius;
    b->freeze = freeze;
    b->bs02_fall_delay = barrage ? 0.0f : .1f;
    b->gravity = barrage ? 0.0f : -GRAVITY * (bound ? 1.0f : .2f);
    b->bs02_bounces = bound ? 4 : 0;
    b->bs02_floor = arena[1];
    b->limit[0] = left;
    b->limit[1] = right;
    if (s->event_count > event) s->events[event].pos[0] = at[0];
    return i;
}

int enemies_fire_depth(Enemies *s, const float from[3], const float waypoint[3], const float target[3],
                       float speed, int damage) {
    float first[3], second[3], first_length = 0, second_length = 0;
    for (int axis = 0; axis < 3; axis++) {
        first[axis] = waypoint[axis] - from[axis];
        second[axis] = target[axis] - waypoint[axis];
        first_length += first[axis] * first[axis];
        second_length += second[axis] * second[axis];
    }
    first_length = sqrtf(first_length);
    second_length = sqrtf(second_length);
    if (speed <= 0 || first_length < 1 || second_length < 1) return -1;
    const int event_count = s->event_count;
    const int index = enemies_fire(s, from[1], from[2], first[1] / first_length * speed,
        first[2] / first_length * speed, (first_length + second_length) / speed + 1, 0, 0, damage);
    if (index < 0) return index;
    EnemyBullet *bullet = &s->bullets[index];
    bullet->depth_leg = 1;
    bullet->speed = speed;
    bullet->vx = first[0] / first_length * speed;
    memcpy(bullet->pos, from, sizeof(bullet->pos));
    memcpy(bullet->waypoint, waypoint, sizeof(bullet->waypoint));
    for (int axis = 0; axis < 3; axis++) bullet->depth_direction[axis] = second[axis] / second_length;
    s->event_count = event_count;
    bullet->depth_fire_pending = 1;
    return index;
}

int enemies_fire_reflect(Enemies *s, float y, float z, float vy, float vz, float delay, float life, int damage) {
    const int i = fire_vec(s, NULL, y, z, vy, vz, life, 0.0f, 0.0f);
    if (i < 0) return i;
    EnemyBullet *b = &s->bullets[i];
    b->damage = damage;
    b->reflect = 1;
    if (delay > 0.0f) {
        b->delay = delay;
        s->event_count--;  /* its EEV_FIRE comes when it appears (update_bullets) */
    }
    return i;
}

/* Beck's centre relative to (y, z). */
static void to_beck(const Player *p, float y, float z, float *dy, float *dz) {
    *dy = p->y - y;
    *dz = p->z + 64.0f - z;
}

/* MN9Zk02Pawn (ceiling / wall spots): SearchPlayer -> StateAppear (MoveDistance out at AppearSpeed) -> StateAttack
   (AttackSign, Fire: 3 shots; 5 only above Normal) -> StateExit back in. Shots at its head bones weaken it at
   once (TakeDamage StartWeaken). */
#define ZK02_APPEAR_SPEED 1000.0f   /* AppearSpeed[0] */
#define ZK02_ATTACK_WAIT 0.5f       /* AttackWaitTime[0] */
#define ZK02_ATTACK_AFTER 1.0f      /* AttackAfterTime[0] */
#define ZK02_SEARCH_REST 0.8f       /* StateStay bEnableSearch off until Zk02_Stay's notify: tuned */
#define ZK02_MAX_HEIGHT 500.0f      /* MaxHeight: InitSpot trace length */
static const float ZK02_MOVE[3] = {128.0f, 224.0f, 320.0f};  /* InitSize: SizeS / SizeM / SizeL */

static void zk02_settle(Enemy *e, const Level *lv, const CollisionGrid *g) {
    /* InitSpot: trace MaxHeight against the spot direction (into the surface) and sit on what it hits. */
    if (e->up_z < 0.0f) {
        const float c = collide_up(g, lv, e->spawn_y, e->spawn_z, e->spawn_z + ZK02_MAX_HEIGHT);
        if (COLLIDE_HIT_CEILING(c)) e->base_z = c;
    } else if (e->up_z > 0.0f) {
        const float f = collide_down(g, lv, e->spawn_y, e->spawn_z, e->spawn_z - ZK02_MAX_HEIGHT);
        if (COLLIDE_HIT_GROUND(f)) e->base_z = f;
    } else {
        const float to = e->spawn_y - e->up_y * ZK02_MAX_HEIGHT;
        const float hit = collide_side(g, lv, e->spawn_z, e->spawn_y, to);
        if ((hit - to) * -e->up_y < 0.0f) e->base_y = hit;
    }
    e->y = e->base_y;
    e->z = e->base_z;
    e->settled = 1;
}

static void update_zk02(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (!e->settled) zk02_settle(e, lv, g);
    const int size = (e->variant >> 2) & 3;
    const float reach = ZK02_MOVE[size > 2 ? 2 : size];
    float dy, dz;
    to_beck(p, e->base_y, e->base_z, &dy, &dz);
    /* SearchBox (704, 128, 192) ahead and behind, offset SearchBox.Z out of the surface; walls (256, 128, 256). */
    const int wall = e->up_z == 0.0f;
    const float along = wall ? dz : dy, out = wall ? dy * e->up_y : dz * e->up_z;
    const float half = wall ? 256.0f : 704.0f, depth = wall ? 256.0f : 192.0f;
    const int seen = p->dead_time <= 0.0f && fabsf(along) < 2.0f * half && out > -64.0f && out < 2.0f * depth + reach;
    if (!wall) e->facing = dy >= 0.0f ? 1 : -1;  /* SetDirectionPlayer */
    e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
    float extend = (e->y - e->base_y) * e->up_y + (e->z - e->base_z) * e->up_z;
    switch (e->state) {
    case EST_IDLE:
        set_anim(s, e, EA_STAY);
        if (e->state_time >= ZK02_SEARCH_REST && seen) set_state(e, EST_APPEAR_UP);
        break;
    case EST_APPEAR_UP:
        set_anim(s, e, EA_MOVE);
        extend = fminf(reach, extend + ZK02_APPEAR_SPEED * dt);
        if (extend >= reach) set_state(e, EST_OMEN);
        break;
    case EST_OMEN:
        set_anim(s, e, e->state_time < ZK02_ATTACK_WAIT ? EA_MOVE : EA_OMEN);
        if (e->state_time >= ZK02_ATTACK_WAIT && anim_done(s, e)) set_state(e, EST_ATTACK);
        break;
    case EST_ATTACK:
        set_anim(s, e, EA_ATTACK);
        if (e->phase == 0) {
            /* Fire: (1,0,0), (1,0,+-1) in its frame: X towards Beck, Z out of the surface. */
            static const float fan[3] = {0.0f, 1.0f, -1.0f};
            float at[3] = {s->plane_x, e->y + e->up_y * 30.0f, e->z + e->up_z * 30.0f};
            enemy_socket(s, e, "Fire", at);
            const float fy = wall ? 0.0f : (float)e->facing, fz = wall ? (dz >= 0.0f ? 1.0f : -1.0f) : 0.0f;
            for (int k = 0; k < 3; k++) {
                float vy = fy + e->up_y * fan[k], vz = fz + e->up_z * fan[k];
                const float len = sqrtf(vy * vy + vz * vz);
                fire_vec(s, e, at[1], at[2], vy / len * BULLET_SPEED, vz / len * BULLET_SPEED, BULLET_LIFE, 0, 0);
            }
            e->phase = 1;
        }
        if (anim_done(s, e)) set_state(e, EST_RETURN);
        break;
    case EST_RETURN:
        set_anim(s, e, EA_RETURN);
        if (e->state_time >= ZK02_ATTACK_AFTER) set_state(e, EST_BACK);
        break;
    case EST_BACK:  /* StateExit */
        set_anim(s, e, EA_MOVE);
        extend = fmaxf(0.0f, extend - ZK02_APPEAR_SPEED * dt);
        if (extend <= 0.0f) set_state(e, EST_IDLE);
        break;
    case EST_DAMAGE:
        set_anim(s, e, EA_DAMAGE);
        if (anim_done(s, e)) set_state(e, EST_RETURN);
        break;
    case EST_WEAK:
        set_anim(s, e, e->state_time < 0.25f ? EA_WEAK_START : EA_WEAK);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
    if (e->state != EST_ATTACK) e->phase = 0;
    e->y = e->base_y + e->up_y * extend;
    e->z = e->base_z + e->up_z * extend;
}

/* ---- Power Plant types: they read MN9MapInfo_04.CheckIsLightsOnId(AreaId) ---- */

static int lights_on(const Enemies *s, const Enemy *e) {
    return !(s->lights_off >> (e->light_area & 31) & 1u);
}

/* MN9Zk17Pawn: a drone on a circle around its placement. Asleep (StateStay) while its area is lit; in the dark
   StateWake, then StartElectrification (MN9Shell_Zk17Electrification at 'Fire') and StateMove round the circle; with Beck
   in SearchBox around BaseLocation and ReAttackStayTime passed, StateAttack: the electrification scales down, the
   AttackSignEffect shows for AttackSignEffectTime, as long again later FireBullet aims an MN9Shell_Zk17Bullet at Beck and
   the electrification scales back up StartElectrificationScaleUpStayTime later. Lights back on: StateMoveStop brakes
   (Zk17_Stop) to stop at BaseAngle, then StateStay. No StateDamage (bCanGotoStateDamage false). */
#define ZK17_ACCEL 2400.0f          /* AccelRateMoveSpeed */
#define ZK17_MAX_SPEED 800.0f       /* MaxMoveSpeed[0] */
#define ZK17_REATTACK 1.8f          /* ReAttackStayTime[0] */
#define ZK17_SEARCH_Y 960.0f        /* SearchBox (128, 960, 450): half extents around BaseLocation */
#define ZK17_SEARCH_Z 450.0f
#define ZK17_SIGN_TIME 0.1f         /* AttackSignEffectTime */
#define ZK17_SCALE_UP_STAY 0.5f     /* StartElectrificationScaleUpStayTime */
#define ZK17_SCALING 4.0f           /* MN9Shell_Zk17Electrification.ScalingSpeed */
#define ZK17_SHELL_MIN 0.1f         /* MinScale */
#define ZK17_STOP_MARGIN 100.0f     /* CalcMoveSpeed: brake once the stop distance overshoots the arc by less */
/* MN9Shell_Zk17Bullet.Initialize: 600, +6000/s up to TerminalVelocity 1000 (reached within 0.07 s). */
#define ZK17_BULLET_SPEED 1000.0f
#define ZK17_BULLET_LIFE 2.5f       /* DeleteTime */
#define ZK17_BULLET_RADIUS 15.0f    /* CollisionCylinder */
#define ZK17_BULLET_DAMAGE 2        /* MyHitAttack.Damage */

static float zk17_turn(const Enemy *e) { return (e->variant >> 2 & 1) ? -1.0f : 1.0f; }  /* Zk17_Anticlockwise */

/* Degrees still to go to BaseAngle in its turning direction, 0..360. */
static float zk17_to_base(const Enemy *e) {
    float d = fmodf(zk17_turn(e) * (e->base_angle - e->angle), 360.0f);
    return d < 0.0f ? d + 360.0f : d;
}

/* CalcMoveSpeed / CalcAngle / CalcLocation; returns 1 once StateMoveStop is done (CheckEndMoveStop or stopped). */
static int zk17_move(const Enemies *s, Enemy *e, float dt) {
    const float radius = zk17_radius(e), before = zk17_to_base(e);
    if (e->state == EST_MOVE_STOP && !e->stopping) {
        const float arc = before * 0.017453293f * radius;
        const float need = e->move_speed * e->move_speed / (2.0f * ZK17_ACCEL);  /* CalcMoveStopParameter */
        if (need > arc && need - arc < ZK17_STOP_MARGIN) {
            e->stopping = e->braked = 1;
            set_anim(s, e, EA_BRAKE);
        }
    }
    if (e->stopping) e->move_speed = fmaxf(0.0f, e->move_speed - ZK17_ACCEL * dt);
    else e->move_speed = fminf(ZK17_MAX_SPEED, e->move_speed + ZK17_ACCEL * dt);
    e->angle = fmodf(e->angle + zk17_turn(e) * e->move_speed / radius * 57.29578f * dt + 360.0f, 360.0f);
    zk17_place(e);
    return e->state == EST_MOVE_STOP && e->stopping && (zk17_to_base(e) > before + 1e-3f || e->move_speed <= 0.0f);
}

static void zk17_goto(const Enemies *s, Enemy *e, int state) {
    set_state(e, state);
    e->phase = 0;
    e->attack_sign = 0.0f;  /* StateAttack.EndState: StopAttackSignEffect */
    set_anim(s, e, EA_MOVE);
    /* StateMoveStop.BeginState only clears bIsStop when the anim state is not Move, so from the second blackout on
       it brakes at once (keeping the Move anim) and snaps to BaseAngle where it stops. */
    if (state == EST_MOVE_STOP) e->stopping = e->braked;
}

static void update_zk17(Enemies *s, Enemy *e, const Player *p, float dt) {
    float dy, dz;
    to_beck(p, e->base_y, e->base_z, &dy, &dz);
    const int seen = p->dead_time <= 0.0f && fabsf(dy) < ZK17_SEARCH_Y && fabsf(dz) < ZK17_SEARCH_Z;
    const int dark = !lights_on(s, e);
    e->yaw = 0.0f;
    /* The electrification shell: ScaleDown -> StateAttack (MinScale) / ScaleUp -> StateStay. */
    if (e->shell_state == SHELL_SCALE_DOWN && (e->shell_scale -= ZK17_SCALING * dt) <= ZK17_SHELL_MIN) {
        e->shell_scale = ZK17_SHELL_MIN;
        e->shell_state = SHELL_LOW;
    } else if (e->shell_state == SHELL_SCALE_UP && (e->shell_scale += ZK17_SCALING * dt) >= 1.0f) {
        e->shell_scale = 1.0f;
        e->shell_state = SHELL_STAY;
    }
    if (e->shell_time > 0.0f && (e->shell_time -= dt) <= 0.0f && e->shell_state != SHELL_NONE)
        e->shell_state = SHELL_SCALE_UP;  /* the StartElectrificationScaleUp timer */
    if (e->attack_sign > 0.0f) e->attack_sign = fmaxf(0.0f, e->attack_sign - dt);
    switch (e->state) {
    case EST_IDLE:  /* StateStay */
        set_anim(s, e, EA_STAY);
        e->shell_state = SHELL_NONE;  /* EndElectrification */
        e->move_speed = 0.0f;
        if (!e->weak && dark) {
            set_state(e, EST_HERALD);
            set_anim(s, e, EA_HERALD);
        }
        break;
    case EST_HERALD:  /* StateWake: FinishAnim(Node_Wake), StartElectrification, Sleep(0.01) */
        set_anim(s, e, EA_HERALD);
        if (anim_done(s, e)) {
            e->shell_state = SHELL_STAY;
            e->shell_scale = 1.0f;
            e->stopping = 0;
            zk17_goto(s, e, EST_MOVE);
        }
        break;
    case EST_MOVE:
        zk17_move(s, e, dt);
        if (e->state_time >= ZK17_REATTACK && seen) zk17_goto(s, e, EST_ATTACK);
        else if (!dark) zk17_goto(s, e, EST_MOVE_STOP);  /* CheckBlackout */
        break;
    case EST_ATTACK:
        zk17_move(s, e, dt);
        if (e->shell_state == SHELL_STAY) e->shell_state = SHELL_SCALE_DOWN;
        if (e->phase == 0 && e->shell_state == SHELL_LOW) {  /* Electrification StateAttack: Sleep(0.01) */
            e->phase = 1;
            e->wait = 0.01f;
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) {  /* StartAttackSignEffect */
            e->phase = 2;
            e->attack_sign = ZK17_SIGN_TIME;
        } else if (e->phase == 2 && e->attack_sign <= 0.0f) {  /* StopAttackSignEffect -> SetTimer FireBullet */
            e->phase = 3;
            e->wait = ZK17_SIGN_TIME;
        } else if (e->phase == 3 && (e->wait -= dt) <= 0.0f) {  /* FireBullet */
            float at[3] = {s->plane_x, e->y, e->z};
            enemy_socket(s, e, "Fire", at);
            float vy, vz;
            to_beck(p, at[1], at[2], &vy, &vz);
            const float len = fmaxf(1e-3f, sqrtf(vy * vy + vz * vz));
            const int b = fire_vec(s, e, at[1], at[2], vy / len * ZK17_BULLET_SPEED, vz / len * ZK17_BULLET_SPEED,
                                   ZK17_BULLET_LIFE, 0.0f, 0.0f);
            if (b >= 0) {
                s->bullets[b].fx_kind = BULLET_FX_ZK17;
                s->bullets[b].radius = ZK17_BULLET_RADIUS;
                s->bullets[b].damage = ZK17_BULLET_DAMAGE;
            }
            e->shell_time = ZK17_SCALE_UP_STAY;
            zk17_goto(s, e, EST_MOVE);
            break;
        }
        if (!dark) zk17_goto(s, e, EST_MOVE_STOP);
        break;
    case EST_MOVE_STOP:
        if (zk17_move(s, e, dt)) {
            e->angle = e->base_angle;
            zk17_place(e);
            e->move_speed = 0.0f;
            e->stopping = 0;
            set_state(e, EST_IDLE);
        }
        break;
    case EST_WEAK:  /* MoveSpeed 0, Zk17_Damage, EndElectrification, then StateStay where it is */
        e->move_speed = 0.0f;
        e->shell_state = SHELL_NONE;
        e->attack_sign = 0.0f;
        set_anim(s, e, EA_DAMAGE);
        if (anim_done(s, e)) set_state(e, EST_IDLE);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
}

/* MN9Zk18Pawn: a generator on the floor (AdjustSet). Lit, StateGenerateElectroMarble opens it (Zk18_Open, Open sound
   after 0.6 s) and grows an MN9Shell_Zk18ElectroMarble at 'Fire'; StateReAttackStay (Charge sound) waits
   StayReAttackTime (half after a volley); StateAttackStandby: with Beck in SearchBox the marble shrinks to MinScale,
   StateScaleUpStay fires four MN9Shell_Zk18ElectroBullet along ElectroShellShotAngle (Discharge sound) and the marble
   grows back. A blackout (CheckBlackout) deletes the marble and closes it (StateClose). */
#define ZK18_OPEN_SOUND 0.6f        /* StateGenerateElectroMarble: Sleep(0.6) */
#define ZK18_CLOSE_SOUND 0.2f       /* StateClose: Sleep(0.2) */
#define ZK18_REATTACK 2.0f          /* StayReAttackTime[GetDifficultyLevel()]: [0] Normal 2, Hard/Maniac 1 */
#define ZK18_SEARCH_Y 960.0f        /* SearchBox (128, 960, 750) half extents around Location */
#define ZK18_SEARCH_Z 750.0f
#define ZK18_SCALING 4.0f           /* MN9Shell_Zk18ElectroMarble.DefaultScalingSpeed */
#define ZK18_MARBLE_MIN 0.4f        /* MinScale */
#define ZK18_MARBLE_STAY 0.025f     /* StateScaleUpStay: Sleep(0.025) */
#define ZK18_MARBLE_RADIUS 76.0f    /* CollisionCylinder, times DrawScale */
#define ZK18_MARBLE_DAMAGE 4        /* MyHitAttack.Damage */
#define ZK18_BULLET_SPEED 1000.0f   /* MN9Shell_Zk18ElectroBullet.MoveSpeed */
#define ZK18_BULLET_LIFE 2.5f       /* DestroyTime */
#define ZK18_BULLET_RADIUS 30.0f
#define ZK18_BULLET_DAMAGE 2

static void zk18_close(const Enemies *s, Enemy *e) {
    if (e->shell_state != SHELL_NONE) e->shell_state = SHELL_DELETE;  /* DeleteElectroMarble */
    if (e->anim != EA_STAY) {
        set_state(e, EST_RETURN);
        set_anim(s, e, EA_RETURN);
        e->phase = 1;  /* bIsPlayCloseSe */
    } else {
        set_state(e, EST_IDLE);
    }
}

static void update_zk18(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (!e->settled) {  /* AdjustSet: trace from CollisionHeight above to 3 CollisionHeight below */
        const float h = INFO[ENEMY_ZK18].half_height;
        const float f = collide_down(g, lv, e->spawn_y, e->spawn_z + h, e->spawn_z - 3.0f * h);
        if (COLLIDE_HIT_GROUND(f)) e->base_z = f + h;
        e->z = e->base_z;
        e->settled = 1;
    }
    e->y = e->base_y;
    e->z = e->base_z;
    e->yaw = 0.0f;
    float dy, dz;
    to_beck(p, e->y, e->z, &dy, &dz);
    const int seen = p->dead_time <= 0.0f && fabsf(dy) < ZK18_SEARCH_Y && fabsf(dz) < ZK18_SEARCH_Z;
    const int lit = lights_on(s, e);
    float at[3] = {s->plane_x, e->y, e->z + 210.0f};
    enemy_socket(s, e, "Fire", at);
    /* The marble: ScaleDown -> ScaleUpStay (GenerateElectroShell) -> ScaleUp; Delete shrinks it away. */
    switch (e->shell_state) {
    case SHELL_SCALE_DOWN:
        if ((e->shell_scale -= ZK18_SCALING * dt) <= ZK18_MARBLE_MIN) {
            e->shell_scale = ZK18_MARBLE_MIN;
            e->shell_state = SHELL_LOW;
            e->shell_time = ZK18_MARBLE_STAY;
        }
        break;
    case SHELL_LOW:
        if ((e->shell_time -= dt) > 0.0f) break;
        e->shell_state = SHELL_SCALE_UP;
        if (e->state == EST_ATTACK) {  /* GenerateElectroShell */
            static const float angles[4] = {45.0f, 135.0f, 225.0f, 315.0f};  /* ElectroShellShotAngle */
            for (int k = 0; k < 4; k++) {
                const float a = angles[k] * 0.017453293f;
                const int b = fire_vec(s, e, at[1], at[2], -cosf(a) * ZK18_BULLET_SPEED, sinf(a) * ZK18_BULLET_SPEED,
                                       ZK18_BULLET_LIFE, 0.0f, 0.0f);
                if (b < 0) continue;
                s->bullets[b].fx_kind = BULLET_FX_ZK18;
                s->bullets[b].radius = ZK18_BULLET_RADIUS;
                s->bullets[b].damage = ZK18_BULLET_DAMAGE;
                s->bullets[b].crawl = 1;
            }
            add_event(s, EEV_ZK18_DISCHARGE, (int)(e - s->e), -1, at[1], at[2]);
            set_state(e, EST_HERALD);
            e->wait = ZK18_REATTACK;  /* StateReAttackStay: full unless coming from StateGenerateElectroMarble */
            add_event(s, EEV_ZK18_CHARGE, (int)(e - s->e), -1, at[1], at[2]);
        }
        break;
    case SHELL_SCALE_UP:
        if ((e->shell_scale += ZK18_SCALING * dt) >= 1.0f) {
            e->shell_scale = 1.0f;
            e->shell_state = SHELL_STAY;
        }
        break;
    case SHELL_DELETE:
        if ((e->shell_scale -= ZK18_SCALING * dt) <= 0.0f) {
            e->shell_scale = 0.0f;
            e->shell_state = SHELL_NONE;
        }
        break;
    default:
        break;
    }
    /* Touching the marble hurts (its HitAttack). */
    if (e->shell_state != SHELL_NONE && p->dead_time <= 0.0f && !p->hidden && player_vulnerable(p)) {
        const float r = ZK18_MARBLE_RADIUS * e->shell_scale, mb[4] = {at[1] - r, at[2] - r, at[1] + r, at[2] + r};
        float pb[4];
        player_box(p, pb);
        if (overlap(mb, pb)) player_hurt_combat(p, ZK18_MARBLE_DAMAGE, at[1]);
    }
    switch (e->state) {
    case EST_IDLE:  /* StateStay */
        set_anim(s, e, EA_STAY);
        if (!e->weak && lit) {
            set_state(e, EST_GENERATE);
            set_anim(s, e, EA_OMEN);
            e->phase = 0;
        }
        break;
    case EST_GENERATE:
        if (!lit) {
            zk18_close(s, e);
            break;
        }
        if (e->phase == 0 && e->state_time >= ZK18_OPEN_SOUND) {
            e->phase = 1;
            add_event(s, EEV_ZK18_OPEN, (int)(e - s->e), -1, e->y, e->z);
        }
        if (e->phase == 1 && anim_done(s, e)) {  /* Charge, GenerateElectroMarble */
            set_anim(s, e, EA_WILD);
            e->shell_state = SHELL_STAY;
            e->shell_scale = 1.0f;
            set_state(e, EST_HERALD);
            e->wait = ZK18_REATTACK * 0.5f;
            add_event(s, EEV_ZK18_CHARGE, (int)(e - s->e), -1, at[1], at[2]);
        }
        break;
    case EST_HERALD:  /* StateReAttackStay */
        if (!lit) zk18_close(s, e);
        else if ((e->wait -= dt) <= 0.0f) {
            set_state(e, EST_ATTACK);
            e->attack_ready = 1;
        }
        break;
    case EST_ATTACK:  /* StateAttackStandby */
        if (!lit) zk18_close(s, e);
        else if (e->attack_ready && seen && e->shell_state != SHELL_NONE) {
            e->shell_state = SHELL_SCALE_DOWN;  /* StartScaling */
            e->attack_ready = 0;
        }
        break;
    case EST_RETURN:  /* StateClose */
        if (e->phase == 1 && e->state_time >= ZK18_CLOSE_SOUND) {
            e->phase = 2;
            add_event(s, EEV_ZK18_CLOSE, (int)(e - s->e), -1, e->y, e->z);
        }
        if (e->phase != 1 && anim_done(s, e)) set_state(e, EST_IDLE);
        break;
    case EST_WEAK:
        if (e->shell_state != SHELL_NONE) e->shell_state = SHELL_DELETE;
        set_anim(s, e, EA_DAMAGE);
        if (anim_done(s, e)) set_state(e, EST_IDLE);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
}

/* MN9Zk16Pawn (Zk16_Ground at GetDifficultyLevel 0): a small walker. StateMove patrols MaxMoveDistance around where it
   began walking and turns (StateMoveTurn) at cliffs, walls and that limit. Beck in the box ahead (IsInPlayer) ->
   StateTackleHerald -> StateTackleGround, a charge until he is more than MaxTraceDistanceTackle away; it brakes and
   turns (StateTackleGroundTurn) once he is behind it. A buster shot flying at it inside the attack box makes it
   back-jump away (GotoStateBackJump: facing Beck first). The ceiling type (bIsCeil) walks upside down on the ceiling
   and drops (StateRollingFall) instead. A decor robot (bForceBattleType) sleeps in StateWaitWake until bPhotonOn. */
#define ZK16_STAY 0.1f              /* StayTime */
#define ZK16_MOVE_SPEED 200.0f      /* MaxSpeedMove */
#define ZK16_MOVE_ACCEL 1000.0f     /* AcceleSpeedMove */
#define ZK16_MOVE_LIMIT 500.0f      /* MaxMoveDistance */
#define ZK16_TACKLE_SPEED 1000.0f   /* MaxSpeedTackleTbl[0] */
#define ZK16_TACKLE_ACCEL 5000.0f   /* AcceleSpeedTackle */
#define ZK16_FRICTION 8.0f          /* GroundFriction (Pawn default) */
#define ZK16_FRICTION_TACKLE 2.0f   /* FrictionTackle */
#define ZK16_TRACE 1000.0f          /* MaxTraceDistanceTackle[0] */
#define ZK16_HERALD_TIME 0.0f       /* Zk16_Ground.TackleHeraldTime */
#define ZK16_JUMP_WAIT 0.1f         /* BackJumpWaitTime */
#define ZK16_JUMP_HEIGHT 1200.0f    /* BackJumpHeight */
/* Beck's jump peaks at 0.64 of the original (player.c RISE_GRAVITY); back jumps peak the same (0.8 = sqrt .64), or
   they land beside him on room 2's bridge, 391 above the floor, out of his reach. */
#define ZK16_JUMP_SCALE 0.8f
#define ZK16_JUMP_SPEED 200.0f      /* BackJumpSpeedHorizon */
#define ZK16_DEFEND 0.15f           /* ResetDefendTime */
#define ZK16_LAND_WAIT 0.25f        /* StateLand Sleep(0.25), BackJumpLandWaitTime[0] */
#define ZK16_DAMAGE_TIME 0.5f       /* StateDamage Sleep(0.5) */
#define ZK16_WAKE 0.05f             /* PhotonWakeTimeMax */
#define ZK16_SHELL_W 250.0f         /* CheckAttackWidth */
#define ZK16_SHELL_H 250.0f         /* Zk16_Ground.CheckAttackHeight */
#define ZK16_PLAYER_W 450.0f        /* CheckPlayerWidthTbl[0] */
#define ZK16_PLAYER_H 350.0f        /* CheckPlayerHeight */
#define ZK16_TACKLE_W 100.0f        /* CheckPlayerWidthInTackle */
#define ZK16_TACKLE_H 1000.0f
#define ZK16_CLIFF_H 50.0f          /* CheckCliffRangeH */
#define ZK16_CLIFF_V 100.0f         /* CheckCliffRangeV */
#define ZK16_WALL 50.0f             /* CheckWallRange */
#define ZK16_ROLL_SPEED 1800.0f     /* RollingSpeed: 30 degrees a tick */

/* IsInPlayerShell: one of Beck's shots inside the attack box around it, flying towards it. */
static int zk16_shell(const Enemy *e, const Player *p) {
    for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
        const Shot *shot = &p->shots[k];
        if (!shot->active || player_shot_inert(shot)) continue;
        const float dy = shot->pos[1] - e->y, dz = shot->pos[2] - e->z;
        if (dy * (float)shot->dir < 0.0f && fabsf(dy) <= ZK16_SHELL_W && fabsf(dz) <= ZK16_SHELL_H) return 1;
    }
    return 0;
}

/* IsInPlayer: Beck's cylinder in the box ahead (CheckPlayerWidth wide, beyond its own radius), or around it while
   charging. */
static int zk16_in_player(const Enemy *e, const Player *p) {
    if (p->dead_time > 0.0f || p->hidden) return 0;
    const int tackle = e->state == EST_WILD;
    /* param[0]: the archetype's CheckPlayerHeight (0: the default). */
    const float player_h = e->param[0] > 0.0f ? e->param[0] : ZK16_PLAYER_H;
    const float half_y = tackle ? ZK16_TACKLE_W : ZK16_PLAYER_W, half_z = tackle ? ZK16_TACKLE_H : player_h;
    const float cy = tackle ? e->y : e->y + (INFO[ENEMY_ZK16].radius + ZK16_PLAYER_W) * (float)e->facing;
    return fabsf(p->y - cy) <= half_y + 34.0f && fabsf(p->z + 64.0f - e->z) <= half_z + 64.0f;
}

static float zk16_distance(const Enemy *e, const Player *p) {
    float dy, dz;
    to_beck(p, e->y, e->z, &dy, &dz);
    return sqrtf(dy * dy + dz * dz);
}

static int zk16_front(const Enemy *e, const Player *p) { return (p->y - e->y) * (float)e->facing > 0.0f; }

/* IsCliff: no surface CheckCliffRangeV beyond its feet (head, on the ceiling) just ahead. */
static int zk16_cliff(const Enemy *e, const Level *lv, const CollisionGrid *g) {
    const float h = INFO[ENEMY_ZK16].half_height, ahead = e->y + (INFO[ENEMY_ZK16].radius + ZK16_CLIFF_H) * e->facing;
    if (e->attached) return !COLLIDE_HIT_CEILING(collide_up(g, lv, ahead, e->z, e->z + h + ZK16_CLIFF_V));
    return !COLLIDE_HIT_GROUND(collide_down(g, lv, ahead, e->z, e->z - h - ZK16_CLIFF_V));
}

static void zk16_goto(Enemies *s, Enemy *e, int state, const Player *p) {
    set_state(e, state);
    e->phase = 0;
    switch (state) {
    case EST_IDLE:
        e->vy = 0.0f;
        set_anim(s, e, EA_STAY);
        break;
    case EST_MOVE:
        e->base_y = e->y;
        e->vy = 0.0f;
        set_anim(s, e, EA_MOVE);
        break;
    case EST_TURN:
        e->vy = 0.0f;
        set_anim(s, e, EA_STAY);
        break;
    case EST_HERALD:
        set_anim(s, e, EA_STAY);
        break;
    case EST_WILD:
        e->attack_ready = 1;  /* bIsTackleStarted */
        add_event(s, EEV_ZK16_MOVE, (int)(e - s->e), -1, e->y, e->z);
        restart_anim(s, e, EA_MOVE_START);
        break;
    case EST_BRAKE:
        e->facing = -e->facing;
        add_event(s, EEV_ZK16_TURN, (int)(e - s->e), -1, e->y, e->z);
        set_anim(s, e, EA_BRAKE);
        break;
    case EST_BACK:
        /* GotoStateBackJump: unless weakened; turns to face Beck first. */
        if (p && !zk16_front(e, p)) e->facing = -e->facing;
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
        e->vy = 0.0f;
        e->cooldown = ZK16_DEFEND;
        break;
    case EST_FALL:
        set_anim(s, e, EA_FALL);
        if (e->attached) {  /* StateRollingFall: no longer a ceiling type */
            e->attached = 0;
            e->vy = e->vz = 0.0f;
            e->grounded = 0;
        }
        break;
    case EST_DROP:
        add_event(s, EEV_ZK16_LAND, (int)(e - s->e), -1, e->y, e->z);
        break;
    case EST_DAMAGE:
        e->phase = !e->grounded && !e->attached;  /* bIsFalling */
        e->vy = 0.0f;
        if (e->phase) e->vz = 0.0f;
        restart_anim(s, e, EA_DAMAGE);
        break;
    default:
        break;
    }
}

/* A shot coming in: the ceiling type drops, the ground type back-jumps. */
static int zk16_dodge(Enemies *s, Enemy *e, const Player *p, int ceiling_falls) {
    if (!zk16_shell(e, p)) return 0;
    if (e->attached && ceiling_falls) zk16_goto(s, e, EST_FALL, p);
    else if (!e->attached && !enemy_weakened(e)) zk16_goto(s, e, EST_BACK, p);
    else return 0;
    return 1;
}

static void update_zk16(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const EnemyInfo *info = &INFO[ENEMY_ZK16];
    const float dir = (float)e->facing;
    const float trace = e->param[1] > 0.0f ? e->param[1] : ZK16_TRACE;  /* MaxTraceDistanceTackle */
    float target = 0.0f, accel = 0.0f, friction = ZK16_FRICTION;
    e->cooldown = fmaxf(0.0f, e->cooldown - dt);
    switch (e->state) {
    case EST_GENERATE:  /* StateWaitWake */
        set_anim(s, e, EA_STAY);
        if (e->phase && e->state_time >= ZK16_WAKE) zk16_goto(s, e, EST_IDLE, p);
        break;
    case EST_IDLE:
        e->vy = 0.0f;
        set_anim(s, e, EA_STAY);
        if (!e->attached && !e->grounded) zk16_goto(s, e, EST_FALL, p);
        else if (e->state_time >= ZK16_STAY && !enemy_weakened(e))
            zk16_goto(s, e, e->attack_ready ? EST_HERALD : EST_MOVE, p);
        break;
    case EST_MOVE:
        target = ZK16_MOVE_SPEED * dir;
        accel = ZK16_MOVE_ACCEL;
        if (zk16_dodge(s, e, p, 1)) break;
        if (zk16_in_player(e, p)) {
            if (e->attached) zk16_goto(s, e, EST_FALL, p);
            else if (zk16_front(e, p)) zk16_goto(s, e, EST_HERALD, p);
            else {
                e->stopping = 1;  /* bIsTackleReady */
                zk16_goto(s, e, EST_TURN, p);
            }
        } else if (zk16_cliff(e, lv, g) ||
                   wall_ahead(e, lv, g, e->z - info->half_height + 8.0f, e->z + info->half_height, ZK16_WALL) ||
                   fabsf(e->y - e->base_y) > ZK16_MOVE_LIMIT) {
            zk16_goto(s, e, EST_TURN, p);
        }
        break;
    case EST_TURN:  /* StateMoveTurn: stop, Sleep(0.1), turn about */
        e->vy = 0.0f;
        if (zk16_dodge(s, e, p, 1)) break;
        if (!e->phase && e->state_time >= 0.1f) {
            e->phase = 1;
            e->facing = -e->facing;
        }
        if (e->phase && turn_body(e, ZK08_TURN_SPEED, dt)) {
            const int ready = e->stopping;
            e->stopping = 0;
            zk16_goto(s, e, ready ? EST_HERALD : EST_MOVE, p);
        }
        break;
    case EST_HERALD:
        if (zk16_dodge(s, e, p, 0)) break;
        if (!e->phase && e->state_time >= 0.1f) {
            if (zk16_distance(e, p) > trace) {
                e->attack_ready = 0;
                zk16_goto(s, e, EST_IDLE, p);
                break;
            }
            e->phase = 1;
            e->state_time = 0.0f;
            set_anim(s, e, EA_HERALD);
        }
        if (e->phase && e->state_time >= ZK16_HERALD_TIME) zk16_goto(s, e, EST_WILD, p);
        break;
    case EST_WILD:  /* StateTackleGround */
        if (enemy_weakened(e)) {
            zk16_goto(s, e, EST_IDLE, p);
            break;
        }
        target = ZK16_TACKLE_SPEED * dir;
        accel = ZK16_TACKLE_ACCEL;
        if (e->anim == EA_MOVE_START && anim_done(s, e)) set_anim(s, e, EA_WILD);
        if (!e->grounded) {
            set_state(e, EST_ATTACK);  /* StateTackleFly */
        } else if (zk16_distance(e, p) > trace) {
            e->attack_ready = 0;
            zk16_goto(s, e, EST_IDLE, p);
        } else if (!zk16_dodge(s, e, p, 0) && !zk16_in_player(e, p) && !zk16_front(e, p)) {
            zk16_goto(s, e, EST_BRAKE, p);
        }
        break;
    case EST_ATTACK:  /* StateTackleFly: Landed -> PlaySeLand, StateTackleGround */
        if (e->grounded) {
            add_event(s, EEV_ZK16_LAND, (int)(e - s->e), -1, e->y, e->z);
            zk16_goto(s, e, EST_WILD, p);
        }
        break;
    case EST_BRAKE:  /* StateTackleGroundTurn */
        friction = ZK16_FRICTION_TACKLE;
        if (zk16_dodge(s, e, p, 0)) break;
        if (turn_body(e, ZK08_TURN_SPEED, dt)) {
            if (zk16_distance(e, p) > trace) {
                e->attack_ready = 0;
                zk16_goto(s, e, EST_IDLE, p);
            } else zk16_goto(s, e, EST_WILD, p);
        }
        break;
    case EST_BACK:
        if (!e->phase) {
            e->vy = 0.0f;
            if (e->state_time >= ZK16_JUMP_WAIT) {
                e->phase = 1;
                restart_anim(s, e, EA_BACK_START);
                e->vz = ZK16_JUMP_HEIGHT * ZK16_JUMP_SCALE;
                e->vy = -dir * ZK16_JUMP_SPEED;
                e->grounded = 0;
            }
        } else {
            if (e->vz < 0.0f && e->anim == EA_BACK_START) set_anim(s, e, EA_BACK);
            if (e->grounded) {
                zk16_goto(s, e, EST_DROP, p);
                e->phase = 1;  /* bBackJumpLand */
            }
        }
        break;
    case EST_FALL:
        set_anim(s, e, EA_FALL);
        if (e->grounded) zk16_goto(s, e, EST_DROP, p);
        break;
    case EST_DROP:  /* StateLand */
        set_anim(s, e, e->phase ? EA_BACK_STOP : EA_LAND);
        if (zk16_dodge(s, e, p, 0)) break;
        if (e->state_time >= ZK16_LAND_WAIT) zk16_goto(s, e, EST_IDLE, p);
        break;
    case EST_DAMAGE:
        if (e->phase) {
            if (e->grounded) zk16_goto(s, e, EST_DROP, p);
        } else if (e->state_time >= ZK16_DAMAGE_TIME) {
            zk16_goto(s, e, EST_IDLE, p);
        }
        break;
    case EST_WEAK:  /* IsWeaken: StateStay holds */
        e->vy = 0.0f;
        if (e->anim != EA_WEAK_START && e->anim != EA_WEAK) set_anim(s, e, EA_WEAK_START);
        else if (e->anim == EA_WEAK_START && anim_done(s, e)) set_anim(s, e, EA_WEAK);
        break;
    default:
        zk16_goto(s, e, EST_IDLE, p);
        break;
    }
    if (accel > 0.0f) e->vy = approach(e->vy, target, accel * dt);
    else if (e->grounded || e->attached) e->vy -= e->vy * fminf(1.0f, friction * dt);
    if (e->state != EST_TURN && e->state != EST_BRAKE && e->state != EST_BACK) turn_body(e, ZK08_TURN_SPEED, dt);
    if (!e->attached && e->roll > 0.0f) e->roll = fmaxf(0.0f, e->roll - ZK16_ROLL_SPEED * dt);
    if (e->attached) {
        /* PHYS_Flying on the ceiling; StateMove's StickCeil keeps it there. */
        if (e->vy != 0.0f && move_side(e, lv, g, e->z - info->half_height, e->z + info->half_height - 8.0f,
                                       e->vy * dt, 0.0f)) e->vy = 0.0f;
        const float ceiling = collide_up(g, lv, e->y, e->z, e->z + 100.0f);
        if (COLLIDE_HIT_CEILING(ceiling)) e->z = ceiling - info->half_height;
        return;
    }
    if (e->drop_through > 0.0f) {
        /* Falling through the room's player-only ceiling. */
        e->vz = fmaxf(e->vz + GRAVITY * dt, -MAX_FALL);
        e->z += e->vz * dt;
        e->grounded = 0;
        if (e->z + info->half_height < e->drop_through) e->drop_through = 0.0f;
        return;
    }
    /* PHYS_Walking / Falling on its whole cylinder (it is small enough to rest across seams and notches). */
    const float feet = e->z - info->half_height;
    if (e->vy != 0.0f && move_side(e, lv, g, feet + 12.0f, e->z + info->half_height, e->vy * dt, 0.0f)) e->vy = 0.0f;
    e->vz = fmaxf(e->vz + GRAVITY * dt, -MAX_FALL);
    const float drop = e->vz * dt;
    if (drop > 0.0f) {  /* rising: the head stops at a ceiling (else it went up through room 2's bridge) */
        const float ceiling = collide_up(g, lv, e->y, e->z, e->z + info->half_height + drop);
        if (COLLIDE_HIT_CEILING(ceiling)) {
            e->z = ceiling - info->half_height;
            e->vz = 0.0f;
            e->grounded = 0;
            return;
        }
    }
    const float ground = floor_under(e, lv, g, feet + 12.0f, feet + drop - (e->grounded ? 16.0f : 0.0f) - 0.5f);
    if (COLLIDE_HIT_GROUND(ground) && e->vz <= 0.0f) {
        e->z = ground + info->half_height;
        e->vz = 0.0f;
        e->grounded = 1;
    } else {
        e->z += drop;
        e->grounded = 0;
    }
}

/* MN9Zk25Pawn: hangs from the ceiling (SetHang: Location 195 below the first surface above it) or where placed
   (HangGimmic) and never moves. Beck below it in the SearchBox and within FireRange of its shoulder, at most 60
   degrees below its facing: StateAttackOmen turns the arm to the nearest FireAngle (Serch, then AttackOmen), StateAttack
   fires BulletTimes MN9Shell_BulletNormal (1 weakened) AttackSpan apart, StateAttackReturn turns the arm back and
   waits AttackReturnTime before it looks again. */
#define ZK25_SEARCH 800.0f          /* SearchBox (128, 800, 800) */
#define ZK25_FIRE_RANGE 800.0f      /* FireRange */
#define ZK25_GAP_Y 35.0f            /* AttackRangeGap (0, 35, -20) */
#define ZK25_GAP_Z -20.0f
#define ZK25_ARM_TIME 0.2f          /* ArmRotTime */
#define ZK25_OMEN_TIME 0.3f         /* AfterAttackOmenTime */
#define ZK25_SHOTS 3                /* BulletTimes[0] */
#define ZK25_SPAN 0.15f             /* AttackSpan[0] */
#define ZK25_AFTER_ATTACK 0.15f     /* AfterAttackTime */
#define ZK25_RETURN_TIME 1.5f       /* AttackReturnTime[0] */
#define ZK25_BULLET_SPEED 800.0f    /* BulletMaxSpeed[0] */
#define ZK25_HANG 195.0f            /* SetHang: HitLocation.Z - 195 */
#define ZK25_LIFT 40.0f             /* CollisionCylinder Translation */

/* CheckFire + SelectFireAngle: 0 = no shot, else the FireAngle (-90 level .. -30 steep). */
static float zk25_fire_angle(const Enemy *e, const Player *p) {
    if (p->dead_time > 0.0f || p->hidden) return 0.0f;
    const float location = e->z - ZK25_LIFT, py = p->y, pz = p->z + 64.0f;
    if (fabsf(py - e->y) > ZK25_SEARCH || fabsf(pz - location) > ZK25_SEARCH) return 0.0f;
    const float sy = e->facing > 0 ? e->y - ZK25_GAP_Y : e->y + ZK25_GAP_Y, sz = location - ZK25_GAP_Z;
    const float dy = py - sy, dz = pz - sz;
    if (sz < pz || dy * dy + dz * dz > ZK25_FIRE_RANGE * ZK25_FIRE_RANGE || dy * (float)e->facing <= 0.0f) return 0.0f;
    const float ahead = fabsf(dy);
    if (-tanf(60.0f * 0.017453293f) * ahead >= dz) return 0.0f;
    if (-tanf(10.0f * 0.017453293f) * ahead < dz) return -90.0f;
    if (-tanf(30.0f * 0.017453293f) * ahead < dz) return -70.0f;
    if (-tanf(50.0f * 0.017453293f) * ahead < dz) return -50.0f;
    return -30.0f;
}

/* SetFire: ShotDir (1, 0, -tan(90 + FireAngle)) in the facing frame, from FireR / FireL. */
static void zk25_fire(Enemies *s, Enemy *e) {
    const float down = (90.0f + e->target_y) * 0.017453293f;
    float at[3] = {s->plane_x, e->y + e->facing * 40.0f, e->z - 60.0f};
    enemy_socket(s, e, e->facing > 0 ? "FireR" : "FireL", at);
    const int shot = fire_vec(s, e, at[1], at[2], e->facing * cosf(down) * ZK25_BULLET_SPEED,
                              -sinf(down) * ZK25_BULLET_SPEED, BULLET_LIFE, 0.0f, 0.0f);
    if (shot >= 0) {
        memcpy(s->bullets[shot].pos, at, sizeof(at));
        for (int event = 0; event < s->event_count; event++)
            if (s->events[event].type == EEV_FIRE && s->events[event].bullet == shot)
                memcpy(s->events[event].pos, at, sizeof(at));
    }
    restart_anim(s, e, EA_ATTACK);
}

static void update_zk25(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (!e->settled) {
        float location = e->spawn_z;
        if (!(e->variant & 1)) {
            const float ceiling = collide_up(g, lv, e->y, location - 150.0f, location + 350.0f);
            if (COLLIDE_HIT_CEILING(ceiling)) location = ceiling - ZK25_HANG;
        }
        e->z = location + ZK25_LIFT;
        e->settled = 1;
    }
    e->vy = e->vz = 0.0f;
    switch (e->state) {
    case EST_IDLE:
        set_anim(s, e, EA_STAY);
        e->aim = 0.0f;
        if ((e->target_y = zk25_fire_angle(e, p)) != 0.0f) {
            set_state(e, EST_OMEN);
            e->phase = 0;
            restart_anim(s, e, EA_HERALD);
        }
        break;
    case EST_OMEN:  /* the arm turns to FireAngle over ArmRotTime, then AttackOmen */
        e->aim = e->target_y * fminf(1.0f, e->state_time / ZK25_ARM_TIME);
        if (!e->phase && e->state_time >= ZK25_ARM_TIME) {
            e->phase = 1;
            restart_anim(s, e, EA_OMEN);
        }
        if (e->state_time >= ZK25_ARM_TIME + ZK25_OMEN_TIME) {
            set_state(e, EST_ATTACK);
            e->shots = enemy_weakened(e) ? 1 : ZK25_SHOTS;
            e->wait = 0.0f;
        }
        break;
    case EST_ATTACK:
        if ((e->wait -= dt) <= 0.0f) {
            if (e->shots > 0) {
                zk25_fire(s, e);
                e->shots--;
                e->wait = e->shots > 0 ? ZK25_SPAN : ZK25_AFTER_ATTACK;
            } else {
                set_state(e, EST_RETURN);
                restart_anim(s, e, EA_RETURN);
            }
        }
        break;
    case EST_RETURN:  /* arm back over ArmRotTime, AttackReturnTime, then Beck still in sight -> attack again */
        e->aim = e->target_y * fmaxf(0.0f, 1.0f - e->state_time / ZK25_ARM_TIME);
        if (e->state_time >= ZK25_ARM_TIME + ZK25_RETURN_TIME) {
            const float angle = zk25_fire_angle(e, p);
            if (angle != 0.0f) {
                e->target_y = angle;
                set_state(e, EST_OMEN);
                e->phase = 0;
                restart_anim(s, e, EA_HERALD);
            } else set_state(e, EST_IDLE);
        }
        break;
    case EST_DAMAGE:  /* StateDamage: FinishAnim, then StateStay (the arm resets) */
        e->aim = 0.0f;
        if (anim_done(s, e)) set_state(e, EST_IDLE);
        break;
    case EST_WEAK:
        e->aim = 0.0f;
        set_anim(s, e, EA_WEAK);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
}

/* MN9Zk03Pawn: hovering gun pod. StateMoveFixed / Horizon (MoveDistance along Y, CheckWall) / Vertical; ProcessFire:
   Beck in the box below (CheckPlayerWidth 600, height 200 under FireCheckOffset) -> StateTurn if he is behind ->
   StateAttack: FireWaitTimeStart, AtackOmen, FireWaitTimeReady, one shot at the nearest FireAngleTbl angle,
   FireWaitTimeReturn, FireWaitTimeEnd; FireInterval 1 s (2 s weakened). */
#define ZK03_ACCEL 300.0f           /* MoveAccele */
#define ZK03_WALL 40.0f             /* CheckWallRange */
#define ZK03_CHECK_WIDTH 600.0f     /* CheckPlayerWidth */
#define ZK03_CHECK_HEIGHT 200.0f    /* CheckPlayerHeight */
#define ZK03_FIRE_START 0.2f
#define ZK03_FIRE_READY 0.4f
#define ZK03_FIRE_RETURN 0.6f
#define ZK03_FIRE_END 0.5f
#define ZK03_FIRE_INTERVAL 1.0f
#define ZK03_BULLET_SPEED 1000.0f   /* SpeedBUllet[0] */
#define ZK03_BULLET_LIFE 4.0f
#define ZK03_GUN_DEFAULT -50.0f     /* DefaultAngleGun */
#define ZK03_GUN_READY 0.2f         /* DefaultFireReadyTimeGun */
#define ZK03_MISSILE 4              /* variant: MyBullet ZK03_BulletMissile (every stage's Zk03_Archetype) */

static int zk03_sees(const Enemy *e, const Player *p) {
    const float box_z = e->z - (ZK03_CHECK_HEIGHT + 20.0f);
    return p->dead_time <= 0.0f && fabsf(p->y - e->y) < ZK03_CHECK_WIDTH &&
           p->z + 128.0f > box_z - ZK03_CHECK_HEIGHT && p->z < box_z + ZK03_CHECK_HEIGHT;
}

static void update_zk03(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int set = e->variant & 3;
    const float speed = e->param[0] > 0.0f ? e->param[0] : 300.0f, distance = e->param[1] > 0.0f ? e->param[1] : 500.0f;
    e->cooldown = fmaxf(0.0f, e->cooldown - dt);
    e->bob += dt;
    float tvy = 0.0f, tvz = 0.0f;
    switch (e->state) {
    case EST_MOVE:
        set_anim(s, e, set == 0 ? EA_STAY : EA_MOVE);
        if (set == 1) {
            tvy = speed * (float)e->facing;
            if ((e->y - e->base_y) * (float)e->facing > distance ||
                wall_ahead(e, lv, g, e->z - INFO[e->type].half_height, e->z + INFO[e->type].half_height, ZK03_WALL)) {
                e->resume = EST_MOVE;
                set_state(e, EST_TURN);
            }
        } else if (set == 2) {
            if (e->phase == 0) e->phase = -1;  /* MoveUD -1: down first */
            tvz = speed * (float)e->phase;
            if ((e->z - e->base_z) * (float)e->phase > distance || (e->vz == 0.0f && e->state_time > 0.2f)) {
                e->phase = -e->phase;
                e->state_time = 0.0f;
            }
        }
        if (e->cooldown <= 0.0f && zk03_sees(e, p)) {
            if ((p->y - e->y) * (float)e->facing < 0.0f) {
                e->resume = EST_OMEN;
                set_state(e, EST_TURN);
            } else {
                set_state(e, EST_OMEN);
            }
        }
        break;
    case EST_TURN:
        set_anim(s, e, EA_TURN);
        if (e->state_time - dt <= 0.0f) e->facing = -e->facing;
        if (turn_body(e, 12.0f, dt) && anim_done(s, e)) set_state(e, e->resume);
        break;
    case EST_OMEN:
        set_anim(s, e, e->state_time < ZK03_FIRE_START ? EA_STAY : EA_OMEN);
        if (e->state_time >= ZK03_FIRE_START && e->angle == 0.0f) {
            /* CalcFireAngle: the gun's roll for Beck's direction from straight down, in four steps (FireAngleTbl /
               FireAngleCompTbl); SetGunpodAngle turns the gun there over DefaultFireReadyTimeGun. */
            float dy, dz;
            to_beck(p, e->y, e->z - 30.0f, &dy, &dz);
            const float len = sqrtf(dy * dy + dz * dz), cosine = len > 0.0f ? fabsf(-dz / len) : 1.0f;
            e->angle = cosine < cosf(56.0f * 0.0174533f) ? (cosine < cosf(78.0f * 0.0174533f) ? -90.0f : -67.0f)
                                                         : (cosine < cosf(34.0f * 0.0174533f) ? -45.0f : -23.0f);
            e->base_angle = e->aim;
            e->charge = ZK03_GUN_READY;
        }
        if (e->state_time >= ZK03_FIRE_START + ZK03_FIRE_READY) set_state(e, EST_ATTACK);
        break;
    case EST_ATTACK: {
        set_anim(s, e, EA_ATTACK);
        const float a = -e->angle * 0.0174533f, f = (float)e->facing;
        const int b = fire_vec(s, e, e->y + f * 20.0f, e->z - 40.0f, sinf(a) * f * ZK03_BULLET_SPEED,
                               -cosf(a) * ZK03_BULLET_SPEED, ZK03_BULLET_LIFE, 0, 0);
        if (b >= 0 && (e->variant & ZK03_MISSILE)) {
            s->bullets[b].fx_kind = BULLET_FX_MISSILE;
            s->bullets[b].breakable = 1;
            s->bullets[b].radius = 20.0f;  /* ZK03_BulletMissile CollisionCylinder */
        }
        e->cooldown = ZK03_FIRE_INTERVAL * (e->weak ? 2.0f : 1.0f);
        set_state(e, EST_RETURN);
        break;
    }
    case EST_RETURN:
        set_anim(s, e, e->state_time < ZK03_FIRE_RETURN ? EA_ATTACK : EA_RETURN);
        if (e->state_time >= ZK03_FIRE_RETURN + ZK03_FIRE_END) set_state(e, EST_MOVE);
        break;
    case EST_DAMAGE:
        set_anim(s, e, EA_DAMAGE);
        if (e->state_time >= DAMAGE_STAY) set_state(e, EST_MOVE);
        break;
    case EST_WEAK:
        set_anim(s, e, e->state_time < 0.3f ? EA_WEAK_START : EA_WEAK);
        break;
    default:
        set_state(e, EST_MOVE);
        break;
    }
    e->vy = approach(e->vy, tvy, ZK03_ACCEL * dt);
    e->vz = approach(e->vz, tvz, ZK03_ACCEL * dt);
    fly_move(e, lv, g, 0.0f, dt);
    if (e->state != EST_TURN) turn_body(e, 12.0f, dt);
    /* UpdateGunpodAngle while attacking; StateAttack.EndState puts the gun back to DefaultAngleGun. */
    if (e->state != EST_OMEN && e->state != EST_ATTACK && e->state != EST_RETURN) {
        e->aim = ZK03_GUN_DEFAULT;
        e->angle = e->charge = 0.0f;
    } else if (e->charge > 0.0f) {
        e->aim += (e->angle - e->base_angle) / ZK03_GUN_READY * dt;
        if ((e->charge -= dt) <= 0.0f) e->aim = e->angle, e->charge = 0.0f;
    }
}

/* MN9Zk22Pawn: a turret on a wheel. AllowedToShoot: Beck inside the scan cylinder (1200 x 600) on its side;
   Cannon: wait, CannonAttackHerald (BeforeShootTimer), FireCountCannon 5 shots every 0.13 s; Missile: wait,
   MissileAttackHerald, one homing missile an attack on Normal (MissileHomingStart 0.4, strength 2.7, speed 600). The
   Front type faces the camera: on the plane its shots never hit it, but from the background (story 3) its
   FrontTypeBullets (LifeSpan 3) fly across the plane at Beck. */
#define ZK22_SCAN_R 1200.0f
#define ZK22_SCAN_H 600.0f
#define ZK22_BULLET_SPEED 1000.0f
#define ZK22_BULLET_LIFE 2.0f
#define ZK22_FRONT_LIFE 3.0f
#define ZK22_FRONT_PASS_X 256.0f    /* FrontTypeBullet PlayPassSePosX */
#define ZK22_CANNON_INTERVAL 0.13f
#define ZK22_CANNON_COUNT 5
#define ZK22_CANNON_HERALD 0.5f     /* BeforeShootTimerCannon[0] */
#define ZK22_CANNON_AFTER 0.2f      /* CannonWaitAfterShooting[0] */
#define ZK22_MISSILE_COUNT 1        /* GetDifficultyLevel < 1 leaves after one of FireCountMissile 3 */
#define ZK22_MISSILE_HERALD 0.6f    /* BeforeShootTimerMissile[0] */
#define ZK22_MISSILE_AFTER 0.5f
#define ZK22_MISSILE_SPEED 600.0f
#define ZK22_MISSILE_LIFE 5.0f
#define ZK22_TURN_SPEED 8.38f       /* RotationSpeed 480 deg/s */

static void update_zk22(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int missile = e->variant & 1, fixed = (e->variant >> 1) & 1, look = (e->variant >> 2) & 7;
    const float wait = e->param[0] > 0.0f ? e->param[0] : 1.0f, interval = e->param[1] > 0.0f ? e->param[1] : 1.0f;
    /* The archetype's FireCountCannon (variant bits 5..8) and Cannon / MissileWaitAfterShooting (bits 9..16, tenths
       of a second plus one); 0: the defaults. */
    const int count = (e->variant >> 5) & 15 ? (e->variant >> 5) & 15 : ZK22_CANNON_COUNT;
    const int after_code = (e->variant >> 9) & 255;
    const float after = after_code ? (float)(after_code - 1) * 0.1f : missile ? ZK22_MISSILE_AFTER : ZK22_CANNON_AFTER;
    float dy, dz;
    to_beck(p, e->y, e->z, &dy, &dz);
    if (fixed) e->facing = look == 1 ? -1 : look == 2 ? 1 : e->facing;
    else if (e->state == EST_IDLE) e->facing = dy >= 0.0f ? 1 : -1;
    const int front = fixed && look != 1 && look != 2;
    /* AllowedToShoot: the Front type's cylinder is centred on its own Y (ShootingVector.Y 0), either side. */
    const int across = front && e->story == 3;
    const int seen = (!front || across) && p->dead_time <= 0.0f && fabsf(dy) < ZK22_SCAN_R && fabsf(dz) < ZK22_SCAN_H &&
                     (!fixed || across || dy * (float)e->facing > 0.0f);
    switch (e->state) {
    case EST_IDLE:
        set_anim(s, e, EA_STAY);
        if (seen && e->state_time >= wait && turn_body(e, ZK22_TURN_SPEED, dt)) {
            e->shots = 0;
            set_state(e, missile ? EST_HERALD : EST_OMEN);
        }
        break;
    case EST_OMEN:
        set_anim(s, e, EA_OMEN);
        if (e->state_time >= ZK22_CANNON_HERALD) set_state(e, EST_ATTACK);
        break;
    case EST_ATTACK:
        set_anim(s, e, EA_ATTACK);
        if (e->shots < count && e->state_time >= (float)e->shots * ZK22_CANNON_INTERVAL) {
            if (across) {
                /* From the head's Fire1 towards the camera (CalculateShootingVector LookFrontAngle: -X). */
                const float from[3] = {e->x - INFO[e->type].radius - 20.0f, e->y, e->z + 20.0f};
                const float waypoint[3] = {from[0] - 1.0f, from[1], from[2]};
                const float target[3] = {from[0] - (ZK22_FRONT_LIFE - 1.0f) * ZK22_BULLET_SPEED, from[1], from[2]};
                const int b = enemies_fire_depth(s, from, waypoint, target, ZK22_BULLET_SPEED, 0);
                if (b >= 0) s->bullets[b].pass_sound = 1;
            } else {
                fire_vec(s, e, e->y + (float)e->facing * (INFO[e->type].radius + 20.0f), e->z + 20.0f,
                         (float)e->facing * ZK22_BULLET_SPEED, 0.0f, ZK22_BULLET_LIFE, 0, 0);
            }
            e->shots++;
        }
        if (e->shots >= count && e->state_time >= (float)count * ZK22_CANNON_INTERVAL + after)
            set_state(e, EST_IDLE);
        break;
    case EST_HERALD:
        set_anim(s, e, EA_HERALD);
        if (e->state_time >= ZK22_MISSILE_HERALD) set_state(e, EST_WILD);
        break;
    case EST_WILD:
        set_anim(s, e, EA_WILD);
        if (e->shots < ZK22_MISSILE_COUNT && e->state_time >= (float)e->shots * interval) {
            /* Shell_Missile leaves the head upwards, then homes in (SetHoming). */
            fire_vec(s, e, e->y - (float)e->facing * 20.0f, e->z + INFO[e->type].half_height,
                     (float)e->facing * 0.3f * ZK22_MISSILE_SPEED, 0.95f * ZK22_MISSILE_SPEED, ZK22_MISSILE_LIFE,
                     0.4f, 2.7f);
            e->shots++;
        }
        if (e->shots >= ZK22_MISSILE_COUNT && e->state_time >= (float)(ZK22_MISSILE_COUNT - 1) * interval + after)
            set_state(e, EST_BACK);
        break;
    case EST_BACK:
        set_anim(s, e, EA_BACK);
        if (anim_done(s, e)) set_state(e, EST_IDLE);
        break;
    case EST_DAMAGE:
        set_anim(s, e, EA_DAMAGE);
        if (e->state_time >= DAMAGE_STAY) set_state(e, EST_IDLE);
        break;
    case EST_WEAK:
        set_anim(s, e, e->state_time < 0.4f ? EA_WEAK_START : EA_WEAK);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
    e->vy = 0.0f;
    if (e->story == 3) e->grounded = 1;  /* a background turret keeps its spot */
    else walker_physics(e, lv, g, dt);
}

/* MN9Zk23Pawn (Zk23_TypeNomral / _OilPlant) at difficulty index 0. It carries a Gm26_TypeZk23 on 'Fire'
   (zk23_container.h): StateStay until Beck is in SearchBox; StateMove walks from BaseLocation at MoveSpeed and stands
   while he rides the container (StateStop); a wall, a cliff or MoveRange -> StateThrow (ThrowSign for ThrowSignTime,
   Throw: the container flies off, ThrowTime). StateTackle turns round first on CheckTurn (a wall within 192 or
   TackleRange past BaseLocation), TackleSign for TackleSignTime, ThrowSign 0.2 s, then StateTackleMove drives at
   TacleSpeed with the zk23_DashOmen dust until CheckTurn: StateTurn coasts while it turns, then it drives back. Once
   the container is gone (Detach) it is never stunned again (bCanGotoStateWeaken / bCanGotoStateDamage false). */
#define ZK23_SPEED 200.0f           /* MoveSpeed (AccelRate MoveSpeed) */
#define ZK23_RANGE 800.0f           /* MoveRange (param[1]) */
#define ZK23_TACKLE_RANGE 600.0f    /* TackleRange (param[0]; the Oil Platform's archetype 2000) */
#define ZK23_SEARCH_Y 1200.0f       /* SearchBox */
#define ZK23_SEARCH_Z 320.0f
#define ZK23_THROW_SIGN 0.5f        /* ThrowSignTime */
#define ZK23_THROW_TIME 1.0f        /* ThrowTime */
#define ZK23_TURN_WAIT 0.5f         /* StateTackle: Sleep(0.5) after turning round */
#define ZK23_SIGN 0.8f              /* TackleSignTime[0] */
#define ZK23_SIGN_END 0.2f          /* StateTackle: ThrowSign, Sleep(0.2) */
#define ZK23_TACKLE_SPEED 1200.0f   /* TacleSpeed[0] */
#define ZK23_TACKLE_WEAK 800.0f     /* WeakenTacleSpeed[0] */
#define ZK23_TACKLE_ACCEL 12000.0f  /* TacleAccelRate */
#define ZK23_FRICTION 2.5f          /* CustomFriction */
#define ZK23_DAMAGE_TIME 0.5f       /* StateDamage: Sleep(0.5) */
#define ZK23_OMEN2_SLIP_A 0.25187501f  /* Zk23_TackleOmen2 slip notifies */
#define ZK23_OMEN2_SLIP_B 0.5687499f

static float zk23_param(const Enemy *e, int k, float fallback) { return e->param[k] > 0.0f ? e->param[k] : fallback; }

/* CheckHitWall: a trace range ahead from the container's Location (else the pawn's). */
static int zk23_wall(const Enemies *s, const Enemy *e, const Level *lv, const CollisionGrid *g, float range) {
    float from[3] = {0.0f, e->y, e->z};
    if (e->container) enemy_socket(s, e, "Fire", from);
    const float end = from[1] + range * (float)e->facing;
    return (collide_sweep(g, lv, from[2] - 1.0f, from[2] + 1.0f, from[1], end) - end) * (float)e->facing < 0.0f;
}

/* CheckCliff: nothing within CollisionHeight + 64 below a point two radii ahead. */
static int zk23_cliff(const Enemy *e, const Level *lv, const CollisionGrid *g) {
    const EnemyInfo *info = &INFO[e->type];
    const float y = e->y + 2.0f * info->radius * (float)e->facing;
    return !COLLIDE_HIT_GROUND(collide_down(g, lv, y, e->z, e->z - info->half_height - 64.0f));
}

/* CheckMoveRange / CheckTackleRange: range past BaseLocation in its facing. */
static int zk23_past(const Enemy *e, float range) { return (e->y - e->base_y) * (float)e->facing >= range; }

static int zk23_check_turn(const Enemies *s, const Enemy *e, const Level *lv, const CollisionGrid *g) {
    return zk23_wall(s, e, lv, g, 64.0f * 3.0f) || zk23_past(e, zk23_param(e, 0, ZK23_TACKLE_RANGE));
}

static void zk23_goto(Enemies *s, Enemy *e, int state) {
    const int previous = e->state, index = (int)(e - s->e);
    /* StateTackleMove.EndState keeps the speed and the dust into StateTurn; StateTurn hands both back. */
    if (!((previous == EST_ATTACK && state == EST_TURN) || (previous == EST_TURN && state == EST_ATTACK))) e->dash = 0;
    set_state(e, state);
    e->phase = 0;
    e->wait = 0.0f;
    switch (state) {
    case EST_IDLE: set_anim(s, e, EA_STAY); break;
    case EST_MOVE:
        set_anim(s, e, EA_MOVE);
        add_event(s, EEV_ZK23_MOVE, index, -1, e->y, e->z);
        break;
    case EST_MOVE_STOP: restart_anim(s, e, previous == EST_MOVE ? EA_BRAKE : EA_STAY); break;
    case EST_DROP:
        restart_anim(s, e, EA_DROP_OMEN);
        e->wait = ZK23_THROW_SIGN;
        break;
    case EST_ATTACK:
        if (previous != EST_TURN) restart_anim(s, e, EA_ATTACK);
        e->dash = 1;
        break;
    case EST_TURN:
        e->facing = -e->facing;
        add_event(s, EEV_ZK23_SLIP, index, -1, e->y, e->z);
        break;
    case EST_DAMAGE:
    case EST_WEAK:
        e->vy = 0.0f;
        restart_anim(s, e, EA_DAMAGE);
        break;
    default: break;
    }
}

/* GetBaseStateName: StateStop while Beck rides the container, StateMove with it, StateTackle without. */
static int zk23_base_state(const Enemy *e) { return e->container ? (e->rider ? EST_MOVE_STOP : EST_MOVE) : EST_OMEN; }

/* Detach(Container): thrown or broken. ContainerDetach: StateMove / StateStop tackle at once, StateThrow only if it
   had not thrown it yet. */
void enemy_zk23_detach(Enemies *s, int i) {
    Enemy *e = &s->e[i];
    if (e->type != ENEMY_ZK23 || !e->container) return;
    e->container = 0;
    e->crate = -1;
    e->rider = 0;
    e->base_y = e->y;
    e->no_weak_state = 1;
    if (e->state == EST_MOVE || e->state == EST_MOVE_STOP || (e->state == EST_DROP && e->phase == 0))
        zk23_goto(s, e, EST_OMEN);
}

static void update_zk23(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    float target = 0.0f, accel = 0.0f;
    const float facing = (float)e->facing;
    const int index = (int)(e - s->e);
    switch (e->state) {
    case EST_IDLE:  /* StateStay */
        set_anim(s, e, EA_STAY);
        if (p->dead_time <= 0.0f && fabsf(p->y - e->y) <= ZK23_SEARCH_Y && fabsf(p->z + 64.0f - e->z) <= ZK23_SEARCH_Z) {
            add_event(s, EEV_DETECT, index, -1, e->y, e->z);
            zk23_goto(s, e, e->container ? EST_MOVE : EST_OMEN);
        }
        break;
    case EST_MOVE:  /* StateMove */
        target = ZK23_SPEED * facing;
        accel = ZK23_SPEED;
        if (e->rider) zk23_goto(s, e, EST_MOVE_STOP);
        else if (zk23_wall(s, e, lv, g, 100.0f) || (e->grounded && zk23_cliff(e, lv, g)) ||
                 zk23_past(e, zk23_param(e, 1, ZK23_RANGE))) {
            e->vy = 0.0f;
            zk23_goto(s, e, EST_DROP);
        }
        break;
    case EST_MOVE_STOP:  /* StateStop */
        e->vy = 0.0f;
        if (!e->rider) zk23_goto(s, e, EST_MOVE);
        break;
    case EST_DROP:  /* StateThrow: Sign, Throw */
        if (e->phase == 0 && e->rider) {
            zk23_goto(s, e, EST_MOVE_STOP);
            break;
        }
        if ((e->wait -= dt) > 0.0f) break;
        if (e->phase == 0) {
            restart_anim(s, e, EA_DROP);
            add_event(s, EEV_ZK23_ARM, index, -1, e->y, e->z);
            e->throw_crate = 1;
            e->phase = 1;
            e->wait += ZK23_THROW_TIME;
        } else {
            zk23_goto(s, e, EST_OMEN);
        }
        break;
    case EST_OMEN:  /* StateTackle: (turn round,) TackleSign, ThrowSign, StateTackleMove */
        if (e->phase == 0) {
            e->phase = 2;
            if (zk23_check_turn(s, e, lv, g)) {
                e->facing = -e->facing;
                e->phase = 1;
                e->wait = ZK23_TURN_WAIT;
            }
        }
        if ((e->wait -= dt) > 0.0f) break;
        if (e->phase == 1) e->phase = 2;
        if (e->phase == 2) {
            restart_anim(s, e, EA_OMEN);
            add_event(s, EEV_ZK23_ARM, index, -1, e->y, e->z);
            e->phase = 3;
            e->wait += ZK23_SIGN;
        } else if (e->phase == 3) {
            restart_anim(s, e, EA_DROP_OMEN);
            e->phase = 4;
            e->wait += ZK23_SIGN_END;
        } else {
            zk23_goto(s, e, EST_ATTACK);
        }
        break;
    case EST_ATTACK:  /* StateTackleMove */
        target = (e->weak ? ZK23_TACKLE_WEAK : ZK23_TACKLE_SPEED) * facing;
        accel = ZK23_TACKLE_ACCEL;
        if (zk23_check_turn(s, e, lv, g)) zk23_goto(s, e, EST_TURN);
        break;
    case EST_TURN:  /* StateTurn: Acceleration 0 while it turns round */
        if (turn_body(e, 16.0f, dt)) zk23_goto(s, e, EST_ATTACK);
        break;
    case EST_DAMAGE:
        e->vy = 0.0f;
        if (e->state_time >= ZK23_DAMAGE_TIME) zk23_goto(s, e, zk23_base_state(e));
        break;
    case EST_WEAK:
        e->vy = 0.0f;
        set_anim(s, e, EA_WEAK_START);
        break;
    default:
        zk23_goto(s, e, EST_IDLE);
        break;
    }
    /* Zk23_TackleOmen2 loops while it waits: its slip notifies. */
    if (e->state == EST_OMEN && e->phase == 3 && e->anim == EA_OMEN && anim_done(s, e)) restart_anim(s, e, EA_WILD);
    if (e->anim == EA_WILD) {
        const float len = character_clip_length(s->models[e->type], e->to.clip);
        const float now = len > 0.0f ? fmodf(e->to.time, len) : 0.0f, before = now - dt;
        if ((before < ZK23_OMEN2_SLIP_A && now >= ZK23_OMEN2_SLIP_A) || (before < ZK23_OMEN2_SLIP_B && now >= ZK23_OMEN2_SLIP_B))
            add_event(s, EEV_ZK23_SLIP, index, -1, e->y, e->z);
    }
    if (accel > 0.0f) e->vy = approach(e->vy, target, accel * dt);
    else {
        e->vy *= fmaxf(0.0f, 1.0f - 2.0f * ZK23_FRICTION * dt);
        if (fabsf(e->vy) < 1.0f) e->vy = 0.0f;
    }
    walker_physics(e, lv, g, dt);
    if (e->state != EST_TURN) turn_body(e, 16.0f, dt);
}

/* MN9Zk24Pawn: TypeRagdoll lies collapsed (StateSleep) until Beck enters WakenSearchBox (960 x 256), Resurrection over
   WakeUpTime, Stay 2 s, then walks at GroundSpeed 50 and strikes (AttackSearchBox 192 ahead: AttackSign 1.2 s, blow,
   AttackWait 1.2 s). Weakened it collapses and gets up again after RagdollTime[0] 3 s - still weakened, until
   absorbed: shots alone never destroy it. */
#define ZK24_WAKE_Y 960.0f
#define ZK24_WAKE_Z 256.0f
#define ZK24_WAKE_TIME 0.8f
#define ZK24_STAY 2.0f
#define ZK24_SPEED 50.0f
#define ZK24_RANGE 768.0f
#define ZK24_ATTACK_Y 192.0f
#define ZK24_ATTACK_Z 256.0f
#define ZK24_SIGN 1.2f
#define ZK24_ATTACK_WAIT 1.2f
#define ZK24_RAGDOLL 3.0f           /* RagdollTime[0], from StateWeaken.BeginState */
#define ZK24_BLOW_DAMAGE 2

static float zk29_start_distance(const Enemy *e) {
    return e->param[0] > 0 ? e->param[0] : 2000;
}

static void update_zk29(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float height = INFO[ENEMY_ZK29].half_height;
    const float speed = 1000;  /* MoveSpeed[Normal] */
    if (e->state == EST_ZK29_CRASH) {
        const float feet = e->z - height;
        e->z += (e->vz + .5f * GRAVITY * dt) * dt;
        e->vz += GRAVITY * dt;
        e->y += e->vy * dt;
        const float floor = floor_under(e, lv, g, feet, e->z - height);
        if (e->state_time >= .3f || (e->vz < 0 && COLLIDE_HIT_GROUND(floor))) kill(s, e, EEV_ZK29_CRASH);
        return;
    }
    if (e->state == EST_IDLE) {
        set_anim(s, e, EA_STAY);
        if (fabsf(p->y - e->y) >= zk29_start_distance(e)) return;
        e->facing = -1;
        e->yaw = 3.14159265f;
        set_state(e, e->parallel_flight ? EST_MOVE_START : EST_MOVE);
        if (e->parallel_flight) return;
    }
    if (e->state == EST_MOVE_START) {
        set_anim(s, e, EA_MOVE_START);
        if (anim_done(s, e)) set_state(e, EST_MOVE);
        return;
    }
    if (e->state == EST_WEAK && !e->parallel_flight) {
        if (e->state_time < 8.0f / 15) return;  /* Damage clip (26 frames) then DamageStayTime (.1 s). */
        set_state(e, e->resume);
        if (e->state == EST_IDLE) return;
    }
    set_anim(s, e, e->parallel_flight && enemy_weakened(e) && e->state_time < .55f ? EA_DAMAGE : EA_MOVE);
    e->vy = approach(e->vy, enemy_weakened(e) ? -(speed - 300) : -speed, 10000 * dt);
    e->vz = 0;
    if (!move_side(e, lv, g, e->z - height, e->z + height, e->vy * dt, 10)) return;
    if (e->parallel_flight) {
        e->vy = 0;
        kill(s, e, EEV_ZK29_CRASH);
    } else {
        set_state(e, EST_ZK29_CRASH);
        const float impulse = speed / sqrtf(.3f * .3f + .5f * .5f);
        e->vy = .3f * impulse;
        e->vz = .5f * impulse;
    }
}

#define ZK30_MISSILES 1

static int zk30_missile_count(const Enemies *s, const Enemy *e) {
    int count = 0;
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++) {
        const EnemyBullet *b = &s->bullets[i];
        if (b->active && b->fx_kind == BULLET_FX_ZK30 && b->missile_owner == e - s->e &&
            b->missile_phase != ZK30_MISSILE_BLAST) count++;
    }
    return count;
}

static void zk30_fire(Enemies *s, Enemy *e) {
    if (zk30_missile_count(s, e) >= ZK30_MISSILES) return;
    float muzzle[3] = {s->plane_x, e->y, e->z - 50};
    enemy_socket(s, e, "Fire", muzzle);
    const int index = fire_vec(s, e, muzzle[1], muzzle[2], 0, 0, 5, 0, 0);
    if (index < 0) return;
    EnemyBullet *b = &s->bullets[index];
    b->pos[0] = muzzle[0];
    b->fx_kind = BULLET_FX_ZK30;
    b->missile_owner = (int)(e - s->e);
    b->missile_phase = ZK30_MISSILE_DROP;
    b->missile_left = .3f;
    b->dir = e->facing;
    if (s->event_count && s->events[s->event_count - 1].type == EEV_FIRE && s->events[s->event_count - 1].bullet == index)
        s->events[s->event_count - 1].pos[0] = muzzle[0];
}

static int zk28_cliff(const Enemy *e, const Level *lv, const CollisionGrid *g) {
    for (int reach = 82; reach <= 118; reach += 36) {
        const float y = e->y + e->facing * reach;
        const float ground = collide_down(g, lv, y, e->z, e->z - 172);
        if (!COLLIDE_HIT_GROUND(ground)) continue;
        const float adjacent = collide_down(g, lv, y - e->facing, e->z, e->z - 172);
        return COLLIDE_HIT_GROUND(adjacent) && fabsf(adjacent - ground) > .57735027f;
    }
    return 1;
}

static void zk28_rebound(Enemies *s, Enemy *e) {
    e->resume = e->state;
    e->ay = e->vy;
    e->az = e->vz;
    e->vy = e->vz = 0;
    set_state(e, EST_TURN);
    restart_anim(s, e, EA_TURN);
}

static void update_zk28(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (!e->settled) {
        const float ground = floor_under(e, lv, g, e->z + 150, e->z - 500);
        if (COLLIDE_HIT_GROUND(ground)) e->z = ground + 72;
        e->settled = 1;
    }
    const float weakness = enemy_weakened(e) ? .75f : 1;
    if (e->state == EST_IDLE) {
        set_anim(s, e, EA_STAY);
        if (fabsf(p->y - e->y) < 2500) set_state(e, EST_MOVE_START);
    } else if (e->state == EST_MOVE_START) {
        set_anim(s, e, EA_MOVE_START);
        if (anim_done(s, e)) set_state(e, EST_MOVE);
    } else if (e->state == EST_TURN) {
        if (e->state_time < 1.0f / 30) return;
        e->facing = -e->facing;
        e->grounded = 0;
        const int airborne_bump = e->resume == EST_FALL;
        e->vy = airborne_bump ? -e->ay : 0;
        e->vz = airborne_bump && e->az < 0 ? 0 : 750;
        set_state(e, EST_FALL);
    } else if (e->state == EST_HERALD) {
        e->vy = 0;
        set_anim(s, e, EA_HERALD);
        if (e->state_time >= .25f && e->grounded) {
            e->vy = e->facing * 800 * weakness;
            e->vz = 1500;
            e->grounded = 0;
            set_state(e, EST_FALL);
        } else if (!e->grounded && e->state_time >= .25f) set_state(e, EST_FALL);
    } else if (e->state == EST_RETURN) {
        set_anim(s, e, EA_LAND);
        if (anim_done(s, e)) set_state(e, EST_MOVE);
    } else {
        const float speed = 800 * weakness;
        /* UpdateTire scales BaseMaxMoveSpeedTire / BaseAccelRateTire by MaxMoveSpeed / MoveSpeed[0]. */
        const float tire = 480 * speed / 800;
        e->roll_speed = fminf(tire, e->roll_speed + tire * dt);
        e->vy = approach(e->vy, e->facing * speed, 8000 * dt);
        set_anim(s, e, e->grounded ? EA_MOVE : EA_FALL);
        const float y = e->y + e->facing * 72, end = y + e->facing * (10 + fabsf(e->vy) * dt);
        if ((collide_side(g, lv, e->z, y, end) - end) * e->facing < 0) {
            zk28_rebound(s, e);
            return;
        }
        if (e->state == EST_MOVE && e->grounded && zk28_cliff(e, lv, g)) {
            e->vy = 0;
            set_state(e, EST_HERALD);
            restart_anim(s, e, EA_HERALD);
        }
    }
    if (e->state != EST_MOVE && e->state != EST_FALL) e->roll_speed = fmaxf(0, e->roll_speed - 5 * 480 * dt);
    e->roll = fmodf(e->roll + e->roll_speed * dt, 360);
    walker_physics(e, lv, g, dt);
    if (e->state == EST_FALL && e->grounded) {
        e->vy = 0;
        set_state(e, EST_RETURN);
        restart_anim(s, e, EA_LAND);
    }
    turn_body(e, 12, dt);
}

static void update_zk30(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float dy = p->y - e->y;
    e->cooldown = fmaxf(0, e->cooldown - dt);
    if (e->state == EST_IDLE) {
        set_anim(s, e, EA_STAY);
        if (fabsf(dy) < 2000) set_state(e, EST_MOVE_START);
        return;
    }
    if (e->state == EST_MOVE_START) {
        set_anim(s, e, EA_MOVE_START);
        if (anim_done(s, e)) set_state(e, EST_MOVE);
    } else if (e->state == EST_ZK30_RETREAT) {
        set_anim(s, e, EA_MOVE);
        e->move_speed = approach(e->move_speed, 1000, 10000 * dt);
        e->x -= e->move_speed * dt;
        e->vy = approach(e->vy, 0, 10000 * dt);
        e->y += e->vy * dt;
        e->yaw = approach(e->yaw, 4.01425728f, 6 * dt);
        return;
    } else if (enemy_weakened(e)) {
        set_anim(s, e, e->grounded ? EA_LAND : EA_WEAK);
        e->vy = 0;
        walker_physics(e, lv, g, dt);
    } else {
        e->facing = dy < 0 ? -1 : 1;
        if (e->state == EST_ATTACK) {
            set_anim(s, e, EA_ATTACK);
            e->vy = e->vz = 0;
            if (anim_done(s, e)) {
                zk30_fire(s, e);
                set_state(e, EST_RETURN);
            }
        } else if (e->state == EST_RETURN) {
            set_anim(s, e, EA_RETURN);
            if (anim_done(s, e)) {
                e->cooldown = 1;
                set_state(e, EST_MOVE);
            }
        } else {
            set_anim(s, e, EA_MOVE);
            /* CheckDoMove: hold KeepDistance 448 (+-100) along Y only; PHYS_Flying keeps its authored height. */
            const float distance = fabsf(dy);
            const float target_y = distance > 548 ? e->facing * 1000.0f : distance < 348 ? -e->facing * 1000.0f : 0;
            e->vy = approach(e->vy, target_y, 10000 * dt);
            e->vz = 0;
            fly_move(e, lv, g, 10, dt);
            if (fabsf(dy) < 600 && e->cooldown <= 0 && p->dead_time <= 0 && !s->hold_fire &&
                zk30_missile_count(s, e) < ZK30_MISSILES) {
                set_state(e, EST_ATTACK);
            } else if (e->param[0] < e->param[1] && (e->y < e->param[0] || e->y > e->param[1])) {
                e->move_speed = 0;
                set_state(e, EST_ZK30_RETREAT);
            }
        }
    }
    turn_body(e, 6, dt);
}

static void update_zk24(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    float target = 0.0f;
    float dy, dz;
    to_beck(p, e->y, e->z, &dy, &dz);
    switch (e->state) {
    case EST_GENERATE:  /* StateSleep */
        set_anim(s, e, EA_WEAK);
        e->ragdoll = 1.0f;
        if (p->dead_time <= 0.0f && fabsf(dy) < ZK24_WAKE_Y && fabsf(dz) < ZK24_WAKE_Z) set_state(e, EST_APPEAR_UP);
        break;
    case EST_APPEAR_UP:  /* StateWakeUp: PhysicsWeight -= DeltaTime / WakeUpTime */
        set_anim(s, e, EA_DROP);
        e->ragdoll = fmaxf(0.0f, e->ragdoll - dt / ZK24_WAKE_TIME);
        if (e->state_time >= ZK24_WAKE_TIME && anim_done(s, e)) set_state(e, EST_IDLE);
        break;
    case EST_IDLE:
        set_anim(s, e, EA_STAY);
        e->facing = dy >= 0.0f ? 1 : -1;
        if (e->state_time >= ZK24_STAY) set_state(e, EST_MOVE);
        break;
    case EST_MOVE:
        set_anim(s, e, EA_MOVE);
        if ((dy >= 0.0f ? 1 : -1) != e->facing && fabsf(dy) > 128.0f) {  /* CheckTurn(MoveTurnDistance) */
            e->facing = -e->facing;
        }
        target = ZK24_SPEED * (float)e->facing;
        if (p->dead_time <= 0.0f && dy * (float)e->facing > 0.0f && fabsf(dy) < 2.0f * ZK24_ATTACK_Y &&
            fabsf(dz) < ZK24_ATTACK_Z)
            set_state(e, EST_OMEN);
        else if (e->grounded && (walker_blocked(e, lv, g, 0) || fabsf(e->y - e->spawn_y) > ZK24_RANGE))
            set_state(e, EST_IDLE);
        break;
    case EST_OMEN:
        set_anim(s, e, EA_OMEN);
        if (e->state_time >= ZK24_SIGN) set_state(e, EST_ATTACK);
        break;
    case EST_ATTACK: {
        set_anim(s, e, EA_ATTACK);
        /* AttackBlow: the swing's reach in front of it. */
        const float reach[4] = {fminf(e->y, e->y + (float)e->facing * 2.0f * ZK24_ATTACK_Y), e->z - 80.0f,
                                fmaxf(e->y, e->y + (float)e->facing * 2.0f * ZK24_ATTACK_Y), e->z + 80.0f};
        float pb[4];
        player_box(p, pb);
        if (e->phase == 0 && e->state_time > 0.2f && p->dead_time <= 0.0f && player_vulnerable(p) && overlap(reach, pb)) {
            player_hurt(p, ZK24_BLOW_DAMAGE, e->y);
            e->phase = 1;
        }
        if (anim_done(s, e)) set_state(e, EST_RETURN);
        break;
    }
    case EST_RETURN:
        set_anim(s, e, EA_RETURN);
        if (e->state_time >= ZK24_ATTACK_WAIT) set_state(e, EST_MOVE);
        break;
    case EST_DAMAGE:
        set_anim(s, e, EA_DAMAGE);
        if (e->state_time >= DAMAGE_STAY) set_state(e, EST_IDLE);
        break;
    case EST_WEAK:
        if (zk24_weaken_start(e)) {  /* no RagdollTimer for bWeakenStart */
            set_anim(s, e, EA_STAY);
        } else {
            set_anim(s, e, EA_WEAK_START);
            if (e->state_time >= ZK24_RAGDOLL) set_state(e, EST_APPEAR_UP);
        }
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
    if (e->state != EST_ATTACK) e->phase = 0;
    if (e->state != EST_GENERATE && e->state != EST_APPEAR_UP) e->ragdoll = 0.0f;
    e->vy = approach(e->vy, target, 400.0f * dt);
    walker_physics(e, lv, g, dt);
    turn_body(e, 6.0f, dt);
}

static void update_xels(Enemies *s, Player *p, float dt) {
    float pb[4];
    player_box(p, pb);
    const float target[3] = {s->plane_x, p->y, p->z + 64.0f};
    for (int i = 0; i < ENEMY_MAX_XELS; i++) {
        EnemyXel *x = &s->xels[i];
        if (!x->active) continue;
        if ((x->life -= dt) <= 0.0f) {
            x->active = 0;
            add_event(s, EEV_XEL_VANISH, -1, i, x->pos[1], x->pos[2]);
            continue;
        }
        x->speed += XEL_ACCEL * dt;
        float d[3], len2 = 0.0f;
        for (int k = 0; k < 3; k++) {
            d[k] = target[k] - x->pos[k];
            len2 += d[k] * d[k];
        }
        const float len = sqrtf(len2), step = x->speed * dt;
        for (int k = 0; k < 3; k++) x->pos[k] = len > step ? x->pos[k] + d[k] / len * step : target[k];
        const float xb[4] = {x->pos[1] - XEL_RADIUS, x->pos[2] - XEL_RADIUS, x->pos[1] + XEL_RADIUS, x->pos[2] + XEL_RADIUS};
        if (p->dead_time <= 0.0f && overlap(xb, pb)) {  /* Pickup.ValidTouch -> GiveTo */
            x->active = 0;
            const int kind = enemy_xel_kind(x->type);
            player_give_xel(p, kind == XEL_STOCK ? ACXEL_RECOVERY : kind == XEL_POWER ? ACXEL_POWER :
                kind == XEL_SPEED ? ACXEL_SPEED : ACXEL_ARMOR);
            player_xel_energy(p, x->grade, x->rate);
            add_event(s, EEV_XEL_PICKUP, -1, i, x->pos[1], x->pos[2]);
        }
    }
}

/* MN9Shell_Zk18ElectroBullet (bCollideWorld false, its own traces): CheckHitWall flies straight until a surface,
   CalcMoveVec then slides along it (MoveVec minus its normal part); running into a wall it climbs it and steps onto
   the ledge at its top. pos stays CollisionHeight off the surface (SetLocation(HitLocation + HitNormal *
   CollisionHeight)). Port choice: off a floor's edge it drops down past it, off a ceiling or past a wall's end it flies
   on: the original's CheckCliff wraps round every corner, which makes sparks circle the render-mesh collision's thin
   beams and sink into slopes. */
#define CRAWL_RADIUS 30.0f
#define CRAWL_GROUND (1.5f * CRAWL_RADIUS)
#define CRAWL_SPREAD 12.0f  /* three rays across the spark: single rays slip through collision seams */

static float crawl_down(const CollisionGrid *g, const Level *lv, float y, float top, float bottom) {
    float best = -1e30f;
    for (int k = -1; k <= 1; k++) best = fmaxf(best, collide_down(g, lv, y + k * CRAWL_SPREAD, top, bottom));
    return best;
}

static float crawl_up(const CollisionGrid *g, const Level *lv, float y, float bottom, float top) {
    float best = 1e30f;
    for (int k = -1; k <= 1; k++) best = fminf(best, collide_up(g, lv, y + k * CRAWL_SPREAD, bottom, top));
    return best;
}

static float crawl_side(const CollisionGrid *g, const Level *lv, float z, float from, float to) {
    float best = to;
    for (int k = -1; k <= 1; k++) {
        const float hit = collide_side(g, lv, z + k * CRAWL_SPREAD, from, to);
        if ((hit - best) * (to - from) < 0.0f) best = hit;
    }
    return best;
}
static void crawl_bullet(EnemyBullet *b, const Level *lv, const CollisionGrid *g, float dt) {
    const float r = CRAWL_RADIUS, step = b->speed * dt;
    float y = b->pos[1], z = b->pos[2], dy = b->vy / b->speed, dz = b->vz / b->speed;
    const float ny = b->normal[0], nz = b->normal[1];
    if (ny == 0.0f && nz == 0.0f) {  /* in flight; b->dir: where to run on landing from a vertical flight */
        const float sy = dy < 0.0f ? -1.0f : dy > 0.0f ? 1.0f : (float)b->dir, sz = dz < 0.0f ? -1.0f : 1.0f;
        const float ty = y + dy * step, tz = z + dz * step;
        const float side = dy != 0.0f ? crawl_side(g, lv, z, y, ty + sy * r) : ty + sy * r;
        const float floor = dz < 0.0f ? crawl_down(g, lv, ty, z, tz - r) : -1e30f;
        const float ceiling = dz > 0.0f ? crawl_up(g, lv, ty, z, tz + r) : 1e30f;
        if (COLLIDE_HIT_GROUND(floor)) {
            y = ty, z = floor + r;
            b->normal[1] = 1.0f, dy = sy, dz = 0.0f;
        } else if (COLLIDE_HIT_CEILING(ceiling)) {
            y = ty, z = ceiling - r;
            b->normal[1] = -1.0f, dy = sy, dz = 0.0f;
        } else if ((side - (ty + sy * r)) * sy < 0.0f) {
            y = side - sy * r, z = tz;
            b->normal[0] = -sy, dy = 0.0f, dz = sz;
        } else {
            y = ty, z = tz;
        }
    } else if (nz != 0.0f) {  /* on a floor (nz 1) or a ceiling (nz -1), running along Y */
        const float ty = y + dy * step, side = crawl_side(g, lv, z, y, ty + dy * r);
        if ((side - (ty + dy * r)) * dy < 0.0f) {  /* a wall ahead: up (down) it */
            y = side - dy * r;
            b->normal[0] = -dy, b->normal[1] = 0.0f;
            dz = nz, dy = 0.0f;
        } else {
            y = ty;
            const float s = nz > 0.0f ? crawl_down(g, lv, y, z, z - r - CRAWL_GROUND) :
                                        crawl_up(g, lv, y, z, z + r + CRAWL_GROUND);
            if (nz > 0.0f ? COLLIDE_HIT_GROUND(s) : COLLIDE_HIT_CEILING(s)) {
                z = s + nz * r;
            } else {  /* off the edge: drop down past it (a floor) or fly on (a ceiling) */
                b->normal[1] = 0.0f;
                if (nz > 0.0f) {
                    b->dir = dy < 0.0f ? -1 : 1;
                    dz = -1.0f, dy = 0.0f;
                }
            }
        }
    } else {  /* on a wall facing ny, running along Z */
        const float tz = z + dz * step;
        const float s = dz > 0.0f ? crawl_up(g, lv, y, z, tz + r) : crawl_down(g, lv, y, z, tz - r);
        if (dz > 0.0f ? COLLIDE_HIT_CEILING(s) : COLLIDE_HIT_GROUND(s)) {  /* a ceiling (floor) ahead */
            z = s - dz * r;
            b->normal[0] = 0.0f, b->normal[1] = -dz;
            dy = ny, dz = 0.0f;
        } else {
            z = tz;
            const float to = y - ny * (r + CRAWL_GROUND), wall = crawl_side(g, lv, z, y, to);
            if ((wall - to) * -ny < 0.0f) {
                y = wall + ny * r;
            } else {
                /* Climbed past its top: onto the ledge if there is one, else fly on. */
                const float over = y - ny * 2.0f * r;
                const float top = dz > 0.0f ? crawl_down(g, lv, over, z + r, z - r - CRAWL_GROUND) : -1e30f;
                b->normal[0] = 0.0f;
                b->dir = ny < 0.0f ? 1 : -1;
                if (COLLIDE_HIT_GROUND(top)) {
                    y = over, z = top + r;
                    b->normal[1] = 1.0f;
                    dy = -ny, dz = 0.0f;
                } else if (dz < 0.0f) {
                    b->dir = ny < 0.0f ? -1 : 1;
                }
            }
        }
    }
    b->pos[1] = y;
    b->pos[2] = z;
    b->vy = dy * b->speed;
    b->vz = dz * b->speed;
    if (b->vy != 0.0f) b->dir = b->vy < 0.0f ? -1 : 1;
}

/* MN9Shell_Pl02Barrier: its radius/half-height 200 cylinder takes shell contact, not zone hits. */
static float call_barrier_contact(const Player *p, const float from[3], const float to[3], float radius, float half_height) {
    if (!p->barrier || p->character != PLAYER_CALL || p->dead_time > 0 || p->hidden) return 2;
    const float r = 200.0f + radius, height = 200.0f + half_height;
    const float x = from[0] - p->plane_x, y = from[1] - p->y, z = from[2] - (p->z + 64.0f);
    const float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
    const float a = dx * dx + dy * dy, c = x * x + y * y - r * r;
    float enter = 0.0f, leave = 1.0f;
    if (a > 1e-6f) {
        const float h = x * dx + y * dy, d = h * h - a * c;
        if (d < 0) return 2;
        const float span = sqrtf(d);
        enter = fmaxf(enter, (-h - span) / a);
        leave = fminf(leave, (-h + span) / a);
    } else if (c > 0) return 2;
    if (fabsf(dz) > 1e-6f) {
        const float t0 = (-height - z) / dz, t1 = (height - z) / dz;
        enter = fmaxf(enter, fminf(t0, t1));
        leave = fminf(leave, fmaxf(t0, t1));
    } else if (fabsf(z) > height) return 2;
    return enter <= leave ? enter : 2;
}

static int call_barrier_intercept(Enemies *s, int i, const Player *p, const float from[3], const float to[3], float radius) {
    EnemyBullet *b = &s->bullets[i];
    if (b->persist) return 0;
    const float t = call_barrier_contact(p, from, to, radius, radius);
    if (t > 1) return 0;
    for (int axis = 0; axis < 3; axis++) b->pos[axis] = from[axis] + (to[axis] - from[axis]) * t;
    add_event(s, EEV_SHIELD, -1, i, b->pos[1], b->pos[2]);
    if (b->fx_kind == BULLET_FX_NORMAL && !b->reflect && !b->piece) {
        /* HitTouched sends normal shells outwards and up, with .5 s of harmless flight. */
        const float side = b->pos[1] != p->y ? copysignf(1, b->pos[1] - p->y) : -b->dir;
        const float speed = fmaxf(b->speed, BULLET_SPEED);
        b->shield_refracted = 1;
        b->dir = side < 0 ? -1 : 1;
        b->vy = side * speed * .70710678f;
        b->vz = speed * .70710678f;
        b->life = .5f;
    } else {
        b->active = 0;
        add_event(s, EEV_BULLET_VANISH, -1, i, b->pos[1], b->pos[2]);
    }
    return 1;
}

static void update_depth_bullet(Enemies *s, int index, Player *player, const float player_bounds[4],
                               int reflect, const float slash[4], float dt) {
    EnemyBullet *bullet = &s->bullets[index];
    if (bullet->depth_fire_pending) {
        const int event_count = s->event_count;
        add_event(s, EEV_FIRE, -1, index, bullet->pos[1], bullet->pos[2]);
        if (s->event_count > event_count) {
            memcpy(s->events[event_count].pos, bullet->pos, sizeof(bullet->pos));
            bullet->depth_fire_pending = 0;
        }
    }
    const float radius = bullet->radius > 0 ? bullet->radius : BULLET_RADIUS;
    for (int segment = 0; segment < 2 && dt > 0 && bullet->active; segment++) {
        float from[3];
        memcpy(from, bullet->pos, sizeof(from));
        float step = dt;
        int reached = 0;
        if (bullet->depth_leg == 1) {
            float distance = 0;
            for (int axis = 0; axis < 3; axis++) {
                const float delta = bullet->waypoint[axis] - from[axis];
                distance += delta * delta;
            }
            const float travel_time = sqrtf(distance) / bullet->speed;
            if (travel_time <= step) step = travel_time, reached = 1;
        }
        bullet->pos[0] += bullet->vx * step;
        bullet->pos[1] += bullet->vy * step;
        bullet->pos[2] += bullet->vz * step;
        if (call_barrier_intercept(s, index, player, from, bullet->pos, radius)) return;
        dt -= step;
        if (bullet->pass_sound && (from[0] - s->plane_x - ZK22_FRONT_PASS_X) * (bullet->pos[0] - s->plane_x -
                                                                               ZK22_FRONT_PASS_X) <= 0.0f) {
            bullet->pass_sound = 0;
            add_event(s, EEV_ZK22_PASS, -1, index, bullet->pos[1], bullet->pos[2]);
        }
        if (bullet->depth_leg == 2) {
            float enter = 0, leave = 1;
            const float delta_x = bullet->pos[0] - from[0], extent = 32 + radius;
            if (fabsf(delta_x) < 0.0001f) {
                if (fabsf(from[0] - s->plane_x) > extent) enter = 2;
            } else {
                const float near = (s->plane_x - extent - from[0]) / delta_x;
                const float far = (s->plane_x + extent - from[0]) / delta_x;
                enter = fmaxf(0, fminf(near, far));
                leave = fminf(1, fmaxf(near, far));
            }
            if (enter <= leave) {
                const float from_y = from[1] + (bullet->pos[1] - from[1]) * enter;
                const float from_z = from[2] + (bullet->pos[2] - from[2]) * enter;
                const float to_y = from[1] + (bullet->pos[1] - from[1]) * leave;
                const float to_z = from[2] + (bullet->pos[2] - from[2]) * leave;
                const float bounds[4] = {fminf(from_y, to_y) - radius, fminf(from_z, to_z) - radius,
                                         fmaxf(from_y, to_y) + radius, fmaxf(from_z, to_z) + radius};
                const int shield = reflect && overlap(bounds, slash);
                if (shield || (player->dead_time <= 0 && !player->hidden && overlap(bounds, player_bounds))) {
                    if (!shield && player_vulnerable(player))
                        player_hurt_combat_at(player, bullet->damage > 0 ? bullet->damage : BULLET_DAMAGE, from_y, from_z);
                    bullet->active = 0;
                    bullet->pos[0] = from[0] + delta_x * enter;
                    bullet->pos[1] = from_y;
                    bullet->pos[2] = from_z;
                    const int event_count = s->event_count;
                    add_event(s, EEV_BULLET_HIT, -1, index, from_y, from_z);
                    if (s->event_count > event_count)
                        memcpy(s->events[event_count].pos, bullet->pos, sizeof(bullet->pos));
                }
            }
        }
        if (reached) {
            memcpy(bullet->pos, bullet->waypoint, sizeof(bullet->pos));
            bullet->depth_leg = 2;
            bullet->vx = bullet->depth_direction[0] * bullet->speed;
            bullet->vy = bullet->depth_direction[1] * bullet->speed;
            bullet->vz = bullet->depth_direction[2] * bullet->speed;
            bullet->dir = bullet->vy < 0 ? -1 : 1;
        }
    }
    if (bullet->active && bullet->life <= 0) {
        bullet->active = 0;
        const int event_count = s->event_count;
        add_event(s, EEV_BULLET_VANISH, -1, index, bullet->pos[1], bullet->pos[2]);
        if (s->event_count > event_count) memcpy(s->events[event_count].pos, bullet->pos, sizeof(bullet->pos));
    }
}

static void zk40_piece_update(Enemies *s, int index, const Player *p, const Level *lv, const CollisionGrid *g,
                              float dt);  /* enemy_colo.h */

#define ZK30_MISSILE_RADIUS 25.0f
#define ZK30_MISSILE_HALF 12.5f

static float zk30_missile_contact(const EnemyBullet *b, const float next[2], const Level *lv, const CollisionGrid *g) {
    const float y = b->pos[1], z = b->pos[2], dy = next[0] - y, dz = next[1] - z;
    float hit = 2;
    if (fabsf(dy) > .0001f) {
        const float edge = copysignf(ZK30_MISSILE_RADIUS, dy);
        const float wall = collide_sweep(g, lv, fminf(z, next[1]) - ZK30_MISSILE_HALF,
                                        fmaxf(z, next[1]) + ZK30_MISSILE_HALF, y + edge, next[0] + edge);
        if (wall != next[0] + edge) hit = (wall - y - edge) / dy;
    }
    if (fabsf(dz) > .0001f) {
        const float edge = copysignf(ZK30_MISSILE_HALF, dz);
        for (int side = -1; side <= 1; side++) {
            const float edge_y = next[0] + side * ZK30_MISSILE_RADIUS;
            const float surface = dz < 0 ? collide_down(g, lv, edge_y, z + edge, next[1] + edge) :
                                           collide_up(g, lv, edge_y, z + edge, next[1] + edge);
            if (dz < 0 ? COLLIDE_HIT_GROUND(surface) : COLLIDE_HIT_CEILING(surface))
                hit = fminf(hit, (surface - z - edge) / dz);
        }
    }
    return fmaxf(0, hit);
}

static float zk30_missile_player_contact(const EnemyBullet *b, const float next[2], const float pb[4]) {
    const float extent[2] = {ZK30_MISSILE_RADIUS, ZK30_MISSILE_HALF};
    float enter = 0, leave = 1;
    for (int axis = 0; axis < 2; axis++) {
        const float pos = b->pos[axis + 1], delta = next[axis] - pos;
        const float low = pb[axis] - extent[axis], high = pb[axis + 2] + extent[axis];
        if (fabsf(delta) < .0001f) {
            if (pos < low || pos > high) return 2;
        } else {
            const float t0 = (low - pos) / delta, t1 = (high - pos) / delta;
            enter = fmaxf(enter, fminf(t0, t1));
            leave = fminf(leave, fmaxf(t0, t1));
            if (enter > leave) return 2;
        }
    }
    return enter;
}

static float zk30_missile_player_angle(const EnemyBullet *b, const Player *p) {
    return atan2f(p->z + 64 - b->pos[2], p->y - b->pos[1]);
}

static void update_zk30_missile(Enemies *s, int index, Player *p, const Level *lv, const CollisionGrid *g,
                                const float pb[4], float dt) {
    EnemyBullet *b = &s->bullets[index];
    if (b->missile_phase != ZK30_MISSILE_BLAST &&
        (b->missile_owner < 0 || b->missile_owner >= s->count || !s->e[b->missile_owner].alive)) {
        b->active = 0;
        add_event(s, EEV_ZK30_BREAK, -1, index, b->pos[1], b->pos[2]);
        return;
    }
    while (dt > .000001f) {
        if (b->missile_phase == ZK30_MISSILE_BLAST) {
            b->missile_left -= dt;
            if (b->missile_left <= 0) {
                const float dy = p->y - b->pos[1], dz = p->z + 64 - b->pos[2];
                if (!p->hidden && player_vulnerable(p) && dy * dy + dz * dz <= 120 * 120)
                    player_hurt_combat_at(p, 2, b->pos[1], b->pos[2]);
                b->active = 0;
            }
            return;
        }
        float step = fminf(fminf(dt, b->life), 1.0f / 60);
        if (b->missile_phase == ZK30_MISSILE_HOME) {
            if (b->missile_sample <= 0) {
                b->missile_target = zk30_missile_player_angle(b, p);
                b->missile_sample = .2f;
            }
            step = fminf(step, b->missile_sample);
            b->missile_sample -= step;
            const float turn = remainderf(b->missile_target - b->missile_heading, 6.2831853f);
            const float limit = 1.0471976f * step;  /* 60 degrees/s at Normal. */
            b->missile_heading += fmaxf(-limit, fminf(limit, turn));
            b->speed = fminf(400, b->speed + 400 * step);
            b->vy = cosf(b->missile_heading) * b->speed;
            b->vz = sinf(b->missile_heading) * b->speed;
        } else {
            step = fminf(step, b->missile_left);
            b->missile_left -= step;
            if (b->missile_phase == ZK30_MISSILE_DROP) b->vz = fmaxf(-400, b->vz + GRAVITY * step);
            if (b->missile_phase == ZK30_MISSILE_RISE) b->vz = fminf(50, b->vz + 1000 * step);
        }
        const float next[2] = {b->pos[1] + b->vy * step, b->pos[2] + b->vz * step};
        const int at_plane = fabsf(b->pos[0] - p->plane_x) <= ZK30_MISSILE_RADIUS + 32;
        const float to[3] = {b->pos[0], next[0], next[1]};
        const float shield = call_barrier_contact(p, b->pos, to, ZK30_MISSILE_RADIUS, ZK30_MISSILE_HALF);
        float contact = shield;
        if (at_plane) {
            contact = fminf(contact, zk30_missile_contact(b, next, lv, g));
            if (!p->hidden && p->dead_time <= 0) contact = fminf(contact, zk30_missile_player_contact(b, next, pb));
            const float t = fminf(1, contact);
            const float y = b->pos[1] + (next[0] - b->pos[1]) * t, z = b->pos[2] + (next[1] - b->pos[2]) * t;
            const float bounds[4] = {fminf(b->pos[1], y) - ZK30_MISSILE_RADIUS, fminf(b->pos[2], z) - ZK30_MISSILE_HALF,
                                     fmaxf(b->pos[1], y) + ZK30_MISSILE_RADIUS, fmaxf(b->pos[2], z) + ZK30_MISSILE_HALF};
            if (player_shot_box(p, bounds) >= 0) {
                b->active = 0;
                add_event(s, EEV_ZK30_BREAK, -1, index, b->pos[1], b->pos[2]);
                return;
            }
        }
        const float t = fminf(1, contact);
        b->pos[1] += (next[0] - b->pos[1]) * t;
        b->pos[2] += (next[1] - b->pos[2]) * t;
        b->life -= step;
        dt -= step * t;
        if (contact <= 1 || b->life <= 0) {
            if (shield <= 1 && shield == contact) add_event(s, EEV_SHIELD, -1, index, b->pos[1], b->pos[2]);
            add_event(s, EEV_BULLET_HIT, -1, index, b->pos[1], b->pos[2]);
            b->missile_phase = ZK30_MISSILE_BLAST;
            b->missile_left = .1f;
            b->life = 1;
            continue;
        }
        if (b->missile_left <= 0 && b->missile_phase < ZK30_MISSILE_HOME) {
            switch (++b->missile_phase) {
            case ZK30_MISSILE_RISE:
                b->pos[0] = s->plane_x;
                b->vz = 1000.0f / 60;
                b->missile_left = .4f;
                break;
            case ZK30_MISSILE_HANG:
                b->vz = 0;
                b->missile_left = .5f;
                break;
            case ZK30_MISSILE_HOME:
                b->missile_heading = zk30_missile_player_angle(b, p);
                break;
            }
        }
    }
}

#define BS16_PUCK_SPEED 1000.0f   /* MoveSpeedDefault / MoveSpeedMin */
#define BS16_PUCK_DAMAGE 1        /* DefaultDamage */
#define BS16_CHARGE_DAMAGE 3      /* SmashDamage */

static void bs16_smash(Enemies *s, Enemy *e, EnemyBullet *b, const Player *p);

static int bs16_puck_touches(const Enemy *e, const float from[3], const float to[3], float radius) {
    float bounds[4];
    box(e, bounds);
    return beam_touches(from, to, bounds, radius);
}

static void bs16_impact(Enemies *s, int type, int owner, EnemyBullet *b, float vy, float vz, int charged) {
    const int before = s->event_count;
    add_event(s, type, owner, (int)(b - s->bullets), b->pos[1], b->pos[2]);
    if (s->event_count > before) {
        EnemyEvent *event = &s->events[before];
        const float speed = hypotf(vy, vz);
        if (speed > 0) event->path[0] = vy / speed, event->path[1] = vz / speed;
        event->level = charged;
    }
}

static void update_bs02_bullet(Enemies *s, int i, Player *p, const Level *lv, const CollisionGrid *g,
                               const float pb[4], int reflect, const float slash[4], float dt) {
    EnemyBullet *b = &s->bullets[i];
    const int middle = b->fx_kind == BULLET_FX_BS02;  /* TypeMiddleStay */
    const int stay = middle || b->fx_kind == BULLET_FX_BS02_STAY, bound = b->fx_kind == BULLET_FX_BS02_BOUND;
    const int timed = (!stay && !bound) || b->bs02_grounded;
    const float step = timed ? fminf(dt, b->life) : dt, radius = b->radius;
    const float from[3] = {b->pos[0], b->pos[1], b->pos[2]};
    if (timed) b->life -= step;
    const float falling = fmaxf(0, step - b->bs02_fall_delay);
    b->bs02_fall_delay = fmaxf(0, b->bs02_fall_delay - step);
    float ny = from[1] + b->vy * step, nz = from[2];
    int wall = 0, ground = 0, roof = 0;
    if (!b->bs02_grounded) {
        nz += b->vz * step - .5f * b->gravity * falling * falling;
        if (stay || bound) b->vz = fmaxf(-2000.0f, b->vz - b->gravity * falling);  /* FrozenShot TerminalVelocity */
        const float world_delay = b->bs02_world_delay;
        b->bs02_world_delay = fmaxf(0, world_delay - step);
        const float skip = fminf(1, world_delay / step);
        const float cy = from[1] + (ny - from[1]) * skip, cz = from[2] + (nz - from[2]) * skip;
        if (skip < 1 && (!middle || cz <= b->ceiling) && b->vy != 0.0f) {
            const float lead = b->dir * radius;
            const float side = collide_side(g, lv, cz, cy + lead, ny + lead) - lead;
            const float clamped = fmaxf(b->limit[0], fminf(b->limit[1], side));
            wall = (clamped - ny) * b->dir < 0.0f;
            ny = clamped;
        }
        /* The port's flattened terrain includes several overlapping canopy surfaces. Only trace its lower arena. */
        const float trace_z = middle ? fminf(cz, b->ceiling) : cz;
        if (nz < trace_z) {
            const float hit = collide_down(g, lv, ny, trace_z - radius + .01f, nz - radius);
            const float floor = COLLIDE_HIT_GROUND(hit) ? fmaxf(hit, b->bs02_floor) : b->bs02_floor;
            if (nz <= floor + radius) { nz = floor + radius; ground = 1; }
        } else if (nz > cz) {
            const float hit = collide_up(g, lv, ny, cz + radius - .01f, nz + radius);
            if (COLLIDE_HIT_CEILING(hit)) { nz = hit - radius; roof = 1; }
        }
    }
    const float to[3] = {from[0], ny, nz};
    b->pos[1] = ny;
    b->pos[2] = nz;
    if (call_barrier_intercept(s, i, p, from, to, radius)) return;
    const int at_plane = fabsf(from[0] - p->plane_x) <= radius + 32;
    const int blocked = at_plane && reflect && beam_touches(from, to, slash, radius);
    const int player_hit = !blocked && at_plane && p->dead_time <= 0.0f && !p->hidden && player_vulnerable(p) &&
                           beam_touches(from, to, pb, radius);
    if (player_hit || blocked) {
        if (player_hit) {
            const int health = p->health;
            player_hurt_combat_at(p, b->damage, ny, nz);
            if (p->health < health && b->freeze > 0.0f) player_freeze(p, b->freeze);
        }
        b->active = 0;
        add_event(s, EEV_BULLET_HIT, -1, i, ny, nz);
    } else if (stay && ground) {
        b->bs02_grounded = 1;
        b->life = 3.0f;  /* MaxLifeSpan begins at Landed, not at launch. */
        b->vy = b->vz = 0.0f;
        add_event(s, EEV_BS02_ARENA_GROUND, -1, i, ny, nz);
    } else if (bound && (ground || wall || roof)) {
        if (--b->bs02_bounces <= 0) {
            b->active = 0;
            add_event(s, EEV_BULLET_HIT, -1, i, ny, nz);
        } else {
            if (wall) { b->vy = -b->vy; b->dir = -b->dir; }
            if (ground) b->vz = 1600.0f;  /* BoundSpeedV */
            else if (roof || b->bs02_bounces == 3) b->vz *= -.9f;  /* StateFall.HitWall: BoundReflection */
            add_event(s, EEV_BS02_ARENA_BOUNCE, -1, i, ny, nz);
        }
    } else if ((timed && b->life <= 0.0f) || (middle && nz < lv->bottom_z) ||
               (!stay && !bound && (ground || wall || roof))) {
        b->active = 0;
        add_event(s, EEV_BULLET_VANISH, -1, i, ny, nz);
    } else if (stay && wall) b->vy = 0.0f;
}

static void update_bullets(Enemies *s, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    float pb[4], slash[4];
    player_box(p, pb);
    /* Brandish's slashes are shields (HDP_Shield, bRefractablel): enemy bullets glance off them. */
    const int reflect = player_attack_reflects(p) && player_attack_box(p, slash);
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++) {
        EnemyBullet *b = &s->bullets[i];
        if (!b->active) continue;
        if (b->shield_refracted) {
            b->pos[1] += b->vy * dt;
            b->pos[2] += b->vz * dt;
            if ((b->life -= dt) <= 0) {
                b->active = 0;
                add_event(s, EEV_BULLET_VANISH, -1, i, b->pos[1], b->pos[2]);
            }
            continue;
        }
        if (b->fx_kind == BULLET_FX_BS02 || enemy_bs02_arena_bullet(b->fx_kind)) {
            if (dt > 0) update_bs02_bullet(s, i, p, lv, g, pb, reflect, slash, dt);
            continue;
        }
        if (b->fx_kind == BULLET_FX_ZK30) {
            update_zk30_missile(s, i, p, lv, g, pb, dt);
            continue;
        }
        if (b->reflect && b->life <= 0.0f) {
            b->active = 0;
            add_event(s, EEV_BULLET_VANISH, -1, i, b->pos[1], b->pos[2]);
            continue;
        }
        if (b->delay > 0.0f) {  /* unseen until it appears (Zk11 rain) */
            if ((b->delay -= dt) <= 0.0f) {
                b->delay = 0.0f;
                add_event(s, EEV_FIRE, -1, i, b->pos[1], b->pos[2]);
            }
            continue;
        }
        if (b->angled) {
            b->life -= dt;
            if (b->piece) zk40_piece_update(s, i, p, lv, g, dt);
            const float radius = b->radius > 0.0f ? b->radius : BULLET_RADIUS;
            const int at_plane = fabsf(b->pos[0] - p->plane_x) <= radius + 32;
            if (b->depth_leg) {
                update_depth_bullet(s, i, p, pb, reflect, slash, dt);
                continue;
            }
            if (b->crawl) {
                const float from_y = b->pos[1], from_z = b->pos[2];
                const float from[3] = {b->pos[0], from_y, from_z};
                crawl_bullet(b, lv, g, dt);
                if (call_barrier_intercept(s, i, p, from, b->pos, radius)) continue;
                const float bb[4] = {fminf(from_y, b->pos[1]) - radius, fminf(from_z, b->pos[2]) - radius,
                                     fmaxf(from_y, b->pos[1]) + radius, fmaxf(from_z, b->pos[2]) + radius};
                if (at_plane && reflect && overlap(bb, slash)) {
                    b->active = 0;
                    add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
                } else if (at_plane && p->dead_time <= 0.0f && !p->hidden && overlap(bb, pb)) {
                    if (player_vulnerable(p))
                        player_hurt_combat_at(p, b->damage > 0 ? b->damage : BULLET_DAMAGE, b->pos[1], b->pos[2]);
                    b->active = 0;
                    add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
                } else if (b->life <= 0.0f) {
                    b->active = 0;
                    add_event(s, EEV_BULLET_VANISH, -1, i, b->pos[1], b->pos[2]);
                }
                continue;
            }
            if (b->reflect) {
                /* MN9Shell_Gm35Bullet: capitol.h moves it; here it hits Beck, bursts or runs out. */
                const float from[3] = {b->pos[0], b->pos[1] - b->vy * dt, b->pos[2] - b->vz * dt};
                if (b->reflect == 1 && call_barrier_intercept(s, i, p, from, b->pos, radius)) continue;
                const float bb[4] = {fminf(b->pos[1], from[1]) - radius,
                                     fminf(b->pos[2], from[2]) - radius,
                                     fmaxf(b->pos[1], from[1]) + radius,
                                     fmaxf(b->pos[2], from[2]) + radius};
                if (b->reflect == 2 || (reflect && overlap(bb, slash))) {
                    b->active = 0;
                    add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
                } else if (p->dead_time <= 0.0f && !p->hidden && overlap(bb, pb)) {
                    if (player_vulnerable(p))
                        player_hurt_combat_at(p, b->damage > 0 ? b->damage : BULLET_DAMAGE, b->pos[1], b->pos[2]);
                    b->active = 0;
                    add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
                } else if (b->life <= 0.0f) {
                    b->active = 0;
                    add_event(s, EEV_BULLET_VANISH, -1, i, b->pos[1], b->pos[2]);
                }
                continue;
            }
            if (b->bounce) {
                /* MN9Shell_Bs16Ball: CheckReflection off walls, floors and its ceiling; it flies on through Beck. */
                const float vy = b->vy, vz = b->vz;
                b->bs16_spin = remainderf(b->bs16_spin + (vy < 0 ? 1.0f : -1.0f) * .012566371f * b->speed * dt,
                                          6.2831853f);  /* MaxMoveSpeedAngle: 720 degrees/s at 1000 units/s */
                float ny = b->pos[1] + vy * dt, nz = b->pos[2] + vz * dt;
                const float lead = ny + (b->vy > 0.0f ? radius : -radius);
                const float side = collide_side(g, lv, b->pos[2], b->pos[1], lead);
                int reflections = 0;
                if ((side - lead) * (b->vy > 0.0f ? 1.0f : -1.0f) < 0.0f) {
                    b->vy = -b->vy;
                    ny = b->pos[1];
                    reflections++;
                }
                if (b->vz < 0.0f) {
                    const float floor = collide_down(g, lv, ny, b->pos[2] - radius, nz - radius);
                    if (COLLIDE_HIT_GROUND(floor)) {
                        b->vz = -b->vz;
                        nz = floor + radius;
                        reflections++;
                    }
                } else if (b->vz > 0.0f) {
                    const float ceiling = collide_up(g, lv, ny, b->pos[2] + radius, nz + radius);
                    if (COLLIDE_HIT_CEILING(ceiling) || nz >= b->ceiling) {
                        b->vz = -b->vz;
                        nz = fminf(COLLIDE_HIT_CEILING(ceiling) ? ceiling - radius : 1e30f, b->ceiling);
                        reflections++;
                    }
                }
                const float from[3] = {b->pos[0], b->pos[1], b->pos[2]}, to[3] = {b->pos[0], ny, nz};
                b->dir = b->vy < 0.0f ? -1 : 1;
                b->pos[1] = ny;
                b->pos[2] = nz;
                if (reflections) {
                    bs16_impact(s, EEV_BS16_BOUNCE, -1, b, vy, vz, 0);
                    if (b->bs16_charge_reflections > 0 && (b->bs16_charge_reflections -= reflections) <= 0) {
                        b->bs16_charge_reflections = 0;
                        b->damage = BS16_PUCK_DAMAGE;
                        b->vy *= BS16_PUCK_SPEED / b->speed;
                        b->vz *= BS16_PUCK_SPEED / b->speed;
                        b->speed = BS16_PUCK_SPEED;
                    }
                }
                /* HitTouch uses the same CheckReflection as the timed DoSmash. */
                for (int k = 0; k < s->count; k++) {
                    Enemy *e = &s->e[k];
                    if (!e->alive || !enemy_is_bs16(e->type) || e->state != EST_ATTACK || !e->bs16_allow_smash)
                        continue;
                    if (!bs16_puck_touches(e, from, to, radius)) continue;
                    bs16_smash(s, e, b, p);
                    break;
                }
                if (p->dead_time <= 0.0f && !p->hidden && beam_touches(from, to, pb, radius)) {
                    if (!b->bs16_touching_player) b->charge_timer = 0.0f;
                    b->bs16_touching_player = 1;
                    if (player_vulnerable(p)) player_hurt_combat_at(p, b->damage, ny, nz);
                } else b->bs16_touching_player = 0;
                continue;
            }
            if (b->gravity > 0.0f) b->vz -= b->gravity * dt;
            if (b->homing > 0.0f && (b->homing_delay -= dt) <= 0.0f) {
                /* SetHoming: turn the velocity towards Beck's centre at the homing rate. */
                const float ty = p->y - b->pos[1], tz = p->z + 64.0f - b->pos[2];
                const float want = atan2f(tz, ty), have = atan2f(b->vz, b->vy);
                float turn = want - have;
                while (turn > 3.14159265f) turn -= 6.2831853f;
                while (turn < -3.14159265f) turn += 6.2831853f;
                const float step = b->homing * dt, a = have + (turn > step ? step : turn < -step ? -step : turn);
                b->vy = cosf(a) * b->speed;
                b->vz = sinf(a) * b->speed;
                b->dir = b->vy < 0.0f ? -1 : 1;
            }
            const float ny = b->pos[1] + b->vy * dt, nz = b->pos[2] + b->vz * dt;
            const float side = b->vy != 0.0f ? collide_side(g, lv, b->pos[2], b->pos[1], ny) : ny;
            const float floor = b->vz < 0.0f ? collide_down(g, lv, ny, b->pos[2], nz) : -1e30f;
            const float ceiling = b->vz > 0.0f && (at_plane || b->fx_kind != BULLET_FX_ZK11)
                                      ? collide_up(g, lv, ny, b->pos[2], nz) : 1e30f;
            const float bb[4] = {fminf(b->pos[1], ny) - radius, fminf(b->pos[2], nz) - radius,
                                 fmaxf(b->pos[1], ny) + radius, fmaxf(b->pos[2], nz) + radius};
            const unsigned flat = b->bat_volley == s->bat_volley ? b->bat_shot_bit : 0;
            if (flat && !(s->bat_touched & flat)) {
                float end = side;
                if (nz != b->pos[2] && (COLLIDE_HIT_GROUND(floor) || COLLIDE_HIT_CEILING(ceiling))) {
                    const float plane = COLLIDE_HIT_GROUND(floor) ? floor : ceiling;
                    const float at = (plane - b->pos[2]) / (nz - b->pos[2]);
                    const float y = b->pos[1] + (ny - b->pos[1]) * at;
                    end = b->dir > 0 ? fminf(end, y) : fmaxf(end, y);
                }
                if ((end - p->y) * b->dir > 0) s->bat_passed |= flat;
            }
            if (p->barrier && !b->persist) {
                float end = 1;
                if (side != ny && ny != b->pos[1]) end = fmaxf(0, (side - b->pos[1]) / (ny - b->pos[1]));
                if (nz != b->pos[2] && (COLLIDE_HIT_GROUND(floor) || COLLIDE_HIT_CEILING(ceiling))) {
                    const float plane = COLLIDE_HIT_GROUND(floor) ? floor : ceiling;
                    end = fminf(end, fmaxf(0, (plane - b->pos[2]) / (nz - b->pos[2])));
                }
                const float to[3] = {b->pos[0], b->pos[1] + (ny - b->pos[1]) * end, b->pos[2] + (nz - b->pos[2]) * end};
                if (call_barrier_intercept(s, i, p, b->pos, to, radius)) continue;
            }
            if (b->breakable && at_plane && player_shot_box(p, bb) >= 0) {
                b->active = 0;
                add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
            } else if (at_plane && reflect && overlap(bb, slash)) {
                b->active = 0;
                add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
            } else if (at_plane && p->dead_time <= 0.0f && !p->hidden && overlap(bb, pb) && !(b->persist && !player_vulnerable(p))) {
                s->bat_touched |= flat;
                s->bat_passed &= ~flat;
                if (player_vulnerable(p)) {
                    const int health = p->health;
                    player_hurt_combat_at(p, b->damage > 0 ? b->damage : BULLET_DAMAGE, b->pos[1], b->pos[2]);
                    if (b->freeze > 0.0f && p->health < health) player_freeze(p, b->freeze);
                    if (b->confuse > 0.0f && p->health < health && p->dead_time <= 0.0f &&
                        p->xel_time[ACXEL_ARMOR] <= 0.0f) p->confused = b->confuse;
                }
                if (!b->persist) {
                    b->active = 0;
                    add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
                }
            } else if (!b->persist &&
                       ((side - ny) * (float)b->dir < 0.0f || COLLIDE_HIT_GROUND(floor) || COLLIDE_HIT_CEILING(ceiling))) {
                b->active = 0;
                add_event(s, EEV_BULLET_HIT, -1, i, side, COLLIDE_HIT_GROUND(floor) ? floor : nz);
                if (b->pillar) {  /* MN9Shell_Zk12Bomb.CreateFirePillar where it lands (or against the wall) */
                    const int f = fire_vec(s, NULL, side, (COLLIDE_HIT_GROUND(floor) ? floor : nz - 32.0f) + 10.0f,
                                           0.0f, 0.0f, ZK12_PILLAR_TIME, 0.0f, 0.0f);
                    if (f >= 0) {
                        s->bullets[f].persist = 1;
                        s->bullets[f].radius = 80.0f;
                        s->bullets[f].damage = ZK12_PILLAR_DAMAGE;
                        s->bullets[f].fx_kind = BULLET_FX_ZK12_PILLAR;
                    }
                }
            } else if (b->life <= 0.0f) {
                b->active = 0;
                add_event(s, EEV_BULLET_VANISH, -1, i, ny, nz);
            } else {
                b->pos[1] = ny;
                b->pos[2] = nz;
            }
            continue;
        }
        b->speed = fminf(b->speed + b->accel * dt, BULLET_MAX_SPEED);
        b->life -= dt;
        const float dir = (float)b->dir, target = b->pos[1] + dir * b->speed * dt;
        const float hit = collide_side(g, lv, b->pos[2], b->pos[1], target);
        const float to[3] = {b->pos[0], hit, b->pos[2]};
        if (call_barrier_intercept(s, i, p, b->pos, to, BULLET_RADIUS)) continue;
        const float bb[4] = {fminf(b->pos[1], hit) - BULLET_RADIUS, b->pos[2] - BULLET_RADIUS,
                     fmaxf(b->pos[1], hit) + BULLET_RADIUS, b->pos[2] + BULLET_RADIUS};
        if (reflect && overlap(bb, slash)) {
            b->active = 0;
            add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
        } else if (p->dead_time <= 0.0f && !p->hidden && overlap(bb, pb)) {
            if (player_vulnerable(p)) player_hurt_combat_at(p, BULLET_DAMAGE, b->pos[1], b->pos[2]);
            b->active = 0;
            add_event(s, EEV_BULLET_HIT, -1, i, b->pos[1], b->pos[2]);
        } else if ((hit - target) * dir < 0) {
            b->active = 0;
            add_event(s, EEV_BULLET_HIT, -1, i, hit, b->pos[2]);
        } else if (b->life <= 0.0f) {
            b->active = 0;
            add_event(s, EEV_BULLET_VANISH, -1, i, target, b->pos[2]);
        } else {
            b->pos[1] = target;
        }
    }
}

static float enemy_shot_extent(const Shot *shot) {
    return shot->collision_extent > 0.0f ? shot->collision_extent : SHOT_EXTENT;
}

/* Distance along a shot's sweep to a box (grown by the shot's own extent), or -1 if the sweep misses it. */
static float sweep_distance(const Shot *shot, const float b[4]) {
    if (!player_shot_before_wall(shot, b)) return -1.0f;
    const float extent = enemy_shot_extent(shot);
    const float z_lo = fminf(shot->previous_z, shot->pos[2]), z_hi = fmaxf(shot->previous_z, shot->pos[2]);
    if (z_hi < b[1] - extent || z_lo > b[3] + extent) return -1.0f;
    const float entry = shot->dir > 0 ? b[0] - extent : b[2] + extent;
    const float distance = fmaxf(0, (entry - shot->previous_y) * shot->dir);
    if ((shot->previous_y - (shot->dir > 0 ? b[2] + extent : b[0] - extent)) * shot->dir > 0) return -1.0f;
    return distance <= (shot->pos[1] - shot->previous_y) * shot->dir ? distance : -1.0f;
}

/* Ends shot k where it hit (hit_y along its sweep). */
static void stop_shot(Player *p, int k, float hit_y) {
    Shot *hs = &p->shots[k];
    const float span = hs->pos[1] - hs->previous_y;
    if (fabsf(span) > 1e-3f) hs->pos[2] = hs->previous_z + (hs->pos[2] - hs->previous_z) * (hit_y - hs->previous_y) / span;
    hs->pos[1] = hit_y;
    player_shot_hit(p, k);
}

/* A shield or trash in the way: buster / freeze shots end, the special weapons react as on a wall. */
static void block_shot(Player *p, int k, float hit_y) {
    Shot *shot = &p->shots[k];
    if (shot->kind == SHOT_BUSTER || (shot->kind == SHOT_FREEZE && !shot->ray)) {
        stop_shot(p, k, hit_y);
        return;
    }
    const float span = shot->pos[1] - shot->previous_y;
    if (fabsf(span) > 1e-3f)
        shot->pos[2] = shot->previous_z + (shot->pos[2] - shot->previous_z) * (hit_y - shot->previous_y) / span;
    shot->pos[1] = hit_y;
    if (shot->ray == PLAYER_WEAPON_DYNA && player_shot_shield(p, k, hit_y + shot->dir)) return;
    player_shot_strike(p, k, -2, hit_y, shot->pos[2]);
    const float side = shot->dir > 0 ? 1.0f : -1.0f, face[4] = {hit_y, shot->pos[2] - 1, hit_y + side * 20, shot->pos[2] + 1};
    const float shield[4] = {fminf(face[0], face[2]), face[1], fmaxf(face[0], face[2]), face[3]};
    player_shot_struck(p, k, -2, shield);
}

static int segment_hits_box(const float a[2], const float b[2], const float box[4]) {
    float t0 = 0.0f, t1 = 1.0f;
    for (int axis = 0; axis < 2; axis++) {
        const float d = b[axis] - a[axis], lo = box[axis], hi = box[axis + 2];
        if (fabsf(d) < 1e-6f) {
            if (a[axis] < lo || a[axis] > hi) return 0;
            continue;
        }
        float u0 = (lo - a[axis]) / d, u1 = (hi - a[axis]) / d;
        if (u0 > u1) { const float t = u0; u0 = u1; u1 = t; }
        t0 = fmaxf(t0, u0);
        t1 = fminf(t1, u1);
        if (t0 > t1) return 0;
    }
    return 1;
}

/* ---- Water Works types ---- */

/* ---- Capitol Building ---- */

/* MN9Zk31Pawn: unseen ('alfa' 0) until Beck is in StartAttackRangeBox; fades in (StateAppear), discharges
   (MN9Shell_Zk31Attack: HurtRadius each tick once DoHitDamageStayTime is over) and fades out behind chaff
   (StateDisappear). MoveHorizon / MoveVertical types swing along a sine about BaseLocation meanwhile. */
#define ZK31_SEARCH 1200.0f      /* SearchBox (128, 1200, 1200) */
#define ZK31_RANGE_Y 400.0f      /* StartAttackRangeBox (128, CheckRange[2], 150) */
#define ZK31_RANGE_Z 150.0f
#define ZK31_MOVE_RANGE 200.0f   /* MoveRange */
#define ZK31_CYCLE 1.0f          /* DefaultMoveCycleRate 1 * MoveCycleRateDifficulty[0] */
#define ZK31_ALPHA_SPEED 2.0f    /* AddAlphaSpeed */
#define ZK31_ALPHA_QUICK 20.0f   /* AddAlphaSpeedQuick */
#define ZK31_FIN_APPEAR 0.3f     /* FinAppearTime */
#define ZK31_AFTER_HERALD 0.05f  /* AfterAttackHeraldTime */
#define ZK31_ATTACK_TIME 2.0f    /* AttackTime */
#define ZK31_HIT_DELAY 0.5f      /* MN9Shell_Zk31Attack DoHitDamageStayTime */
#define ZK31_HIT_RADIUS 180.0f   /* EffectSize 180 * EffectScaleDifficulty[0] 1 */
#define ZK31_HIT_DAMAGE 2        /* HitDamage */
#define ZK31_PRE_DISAPPEAR 0.5f  /* PreDisappearTime */
#define ZK31_CHAFF 1.5f          /* SprayChaffTime */
#define ZK31_REATTACK 1.2f       /* ReAttackTime */

static void update_zk31(Enemies *s, Enemy *e, Player *p, float dt) {
    const int i = (int)(e - s->e), set = e->variant & 3;
    e->cooldown = fmaxf(0.0f, e->cooldown - dt);
    if (enemy_weakened(e)) {  /* StateWeaken: Damage, then Stay; visible at once */
        e->alpha = fminf(1.0f, e->alpha + ZK31_ALPHA_QUICK * dt);
        if (e->anim != EA_DAMAGE && e->anim != EA_WEAK) restart_anim(s, e, EA_DAMAGE);
        else if (e->anim == EA_DAMAGE && anim_done(s, e)) set_anim(s, e, EA_WEAK);
        return;
    }
    switch (e->state) {
    case EST_IDLE:
    case EST_MOVE: {
        set_anim(s, e, EA_STAY);
        const float dy = p->y - e->y, dz = p->z + 64.0f - e->z;
        if (fabsf(dy) <= ZK31_SEARCH && fabsf(dz) <= ZK31_SEARCH) e->start_move = 1;  /* bAction */
        if (e->start_move && set) {  /* StateMove.SinWaveMove */
            const float dir = (e->variant & 4) ? -1.0f : 1.0f;
            e->angle += dt * ZK31_CYCLE;
            const float offset = ZK31_MOVE_RANGE * dir * sinf(e->angle);
            if (set == 1) e->y = e->base_y + offset;
            else e->z = e->base_z + offset;
        }
        if (p->dead_time <= 0.0f && e->cooldown <= 0.0f && fabsf(dy) <= ZK31_RANGE_Y && fabsf(dz) <= ZK31_RANGE_Z) {
            set_state(e, EST_HERALD);
            e->phase = 0;
            add_event(s, EEV_ZK31_APPEAR, i, -1, e->y, e->z);
        }
        break;
    }
    case EST_HERALD:  /* StateAppear: fade in, then FinAppearTimer */
        e->alpha = fminf(1.0f, e->alpha + ZK31_ALPHA_SPEED * dt);
        if (e->alpha < 1.0f) break;
        if (e->phase == 0) {
            e->phase = 1;
            e->wait = ZK31_FIN_APPEAR;
        } else if ((e->wait -= dt) <= 0.0f) {
            set_state(e, EST_OMEN);
            restart_anim(s, e, EA_OMEN);
            e->phase = 0;
        }
        break;
    case EST_OMEN:  /* StateAttackHerald: FinishAnim, Sleep(AfterAttackHeraldTime) */
        if (!anim_done(s, e)) break;
        if (e->phase == 0) {
            e->phase = 1;
            e->wait = ZK31_AFTER_HERALD;
        } else if ((e->wait -= dt) <= 0.0f) {
            set_state(e, EST_ATTACK);
            restart_anim(s, e, EA_ATTACK);
            add_event(s, EEV_ZK31_ATTACK, i, -1, e->y, e->z);
        }
        break;
    case EST_ATTACK:
        if (e->state_time >= ZK31_HIT_DELAY && p->dead_time <= 0.0f) {
            const float dy = p->y - e->y, dz = p->z + 64.0f - e->z, reach = ZK31_HIT_RADIUS + 34.0f;
            if (dy * dy + dz * dz <= reach * reach) player_hurt_combat(p, ZK31_HIT_DAMAGE, e->y);
        }
        if (e->state_time >= ZK31_ATTACK_TIME) {
            add_event(s, EEV_ZK31_ATTACK_END, i, -1, e->y, e->z);
            set_state(e, EST_RETURN);
            restart_anim(s, e, EA_RETURN);
        }
        break;
    case EST_RETURN:  /* StateAttackEnd */
        if (anim_done(s, e)) {
            set_state(e, EST_DROP);
            set_anim(s, e, EA_STAY);
            e->phase = 0;
            add_event(s, EEV_ZK31_HIDE, i, -1, e->y, e->z);
        }
        break;
    case EST_DROP:  /* StateDisappear: PreDisappearTimer, fade out, SprayChaffTimer */
        if (e->state_time < ZK31_PRE_DISAPPEAR) break;
        if (e->phase == 0) {
            e->alpha = fmaxf(0.0f, e->alpha - ZK31_ALPHA_SPEED * dt);
            if (e->alpha <= 0.0f) {
                e->phase = 1;
                e->wait = ZK31_CHAFF;
            }
        } else if ((e->wait -= dt) <= 0.0f) {
            set_state(e, EST_IDLE);
            e->cooldown = ZK31_REATTACK;  /* bReAttack */
            e->phase = 0;
        }
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
}

/* MN9Zk32Pawn: a bust waiting in the background; SearchPlayer -> StateApproachHerald / Up / Down (eased jump onto
   the plane), then hops at Beck by its jump table (StateJumpStay / JumpHerald / JumpUp / JumpDown / Landing).
   StartWeaken breaks its head off. */
#define ZK32_SEARCH_Y 800.0f        /* SearchBox (1000, 800, 600) */
#define ZK32_SEARCH_Z 600.0f
#define ZK32_APPROACH_HEIGHT 200.0f /* MaxJumpHeightApproach */
#define ZK32_APPROACH_HALF 0.5f     /* JumpTimeApproach * 0.5 */
#define ZK32_SPAN 0.5f              /* JumpSpanTime (x3 weakened) */
#define ZK32_SPAN_SHORT 0.02f       /* JumpSpanShortTime */
#define ZK32_SPAN_WEAK_SHORT 0.8f   /* JumpSpanWeakenShortTime */
#define ZK32_JUMP_VZ 1100.0f        /* BaseJumpSpeedZ */
#define ZK32_ACCEL 1000.0f          /* DefaultAccel */
#define ZK32_SPEED 1000.0f          /* DefaultMoveSpeed */
#define ZK32_DAMAGE_STAY 0.1f       /* DamageStayTime */
#define ZK32_JUMPS 3                /* SetJumpTable: MaxJumpNum at Normal */
static const float ZK32_JUMP_SPEED[5] = {0.0f, 150.0f, 450.0f, 750.0f, 0.0f};  /* JumpSpeedNormal: Zero..None */
static const int ZK32_TABLE[2][ZK32_JUMPS] = {{1, 1, 2}, {0, 0, 3}};         /* Positive, BigJump */

static int zk32_sees(const Enemy *e, const Player *p) {
    return p->dead_time <= 0.0f && fabsf(p->y - e->y) <= ZK32_SEARCH_Y && fabsf(p->z + 64.0f - e->z) <= ZK32_SEARCH_Z;
}

/* MN9Zk32Head: DefaultMoveSpeed / DefaultAccel, HeadRotTime (then UnfixForRigid: a rigid body under gravity),
   GoToDisAppearTime, AddAlphaSpeed 1 (drawn while 'alfa' >= .5, like Zk31). */
#define ZK32_HEAD_SPEED 500.0f
#define ZK32_HEAD_ACCEL 100.0f
#define ZK32_HEAD_ROT_TIME 0.2f
#define ZK32_HEAD_FADE 0.6f        /* GoToDisAppearTime; AddAlphaSpeed is 1 per second */
#define ZK32_HEAD_SPIN 8.7266463f  /* HeadRotation: 500 degrees/s */
#define ZK32_HEAD_GRAVITY 1800.0f
#define ZK32_HEAD_RADIUS 24.0f

/* Row-vector 4x3 transforms (rows x, y, z, translation): out = a then b. */
static void affine_mul(const float a[12], const float b[12], float out[12]) {
    float r[12];
    for (int row = 0; row < 4; row++)
        for (int col = 0; col < 3; col++)
            r[row * 3 + col] = a[row * 3] * b[col] + a[row * 3 + 1] * b[3 + col] + a[row * 3 + 2] * b[6 + col] +
                               (row == 3 ? b[9 + col] : 0.0f);
    memcpy(out, r, sizeof(r));
}

static void affine_inverse(const float m[12], float out[12]) {
    const float a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], f = m[5], g = m[6], h = m[7], k = m[8];
    const float det = a * (e * k - f * h) - b * (d * k - f * g) + c * (d * h - e * g);
    const float s = fabsf(det) > 1e-12f ? 1.0f / det : 0.0f;
    float r[12] = {(e * k - f * h) * s, (c * h - b * k) * s, (b * f - c * e) * s,
                   (f * g - d * k) * s, (a * k - c * g) * s, (c * d - a * f) * s,
                   (d * h - e * g) * s, (b * g - a * h) * s, (a * e - b * d) * s, 0, 0, 0};
    for (int col = 0; col < 3; col++) r[9 + col] = -(m[9] * r[col] + m[10] * r[3 + col] + m[11] * r[6 + col]);
    memcpy(out, r, sizeof(r));
}

/* The bone carrying head mesh k (its sections are rigidly bound to the 'Head' socket bone); -1 without one. */
static int zk32_head_bone(const Character *c, int k, const CharSection **section) {
    for (uint32_t i = 0; c && i < c->section_count; i++) {
        const CharSection *sec = &c->sections[i];
        if ((sec->flags & CHAR_FORM_MASK) != CHAR_FORM(k) || sec->vertex_first >= sec->vertex_end) continue;
        *section = sec;
        const int bone = c->vertices[sec->vertex_first].bone[0];
        return bone < (int)c->bone_count ? bone : -1;
    }
    return -1;
}

/* StartWeaken -> Head StateBreakOff: SelectRot picks Direction normal(0, +-1, 2) and at least one of pitch / yaw /
   roll; it flies off at DefaultMoveSpeed (AccelRate -Direction.Y * DefaultAccel) tumbling 500 degrees/s. */
static void zk32_break_head(Enemies *s, Enemy *e) {
    const Character *c = s->models[e->type];
    const CharSection *sec = NULL;
    const int bone = zk32_head_bone(c, e->head, &sec);
    e->head_debris = 0;
    if (bone < 0 || c->bone_count > 128) return;
    float skin[128][12], model[12];
    enemy_model(s, e, model);
    enemy_pose(s, e, skin);
    affine_mul(skin[bone], model, e->head_world);
    float sum[3] = {0, 0, 0};
    for (uint32_t v = sec->vertex_first; v < sec->vertex_end; v++)
        for (int k = 0; k < 3; k++) sum[k] += c->vertices[v].pos[k];
    const float n = (float)(sec->vertex_end - sec->vertex_first);
    const float *w = e->head_world;
    for (int k = 0; k < 3; k++)
        e->head_pivot[k] = (sum[0] * w[k] + sum[1] * w[3 + k] + sum[2] * w[6 + k]) / n + w[9 + k];
    unsigned bits[5];
    for (int k = 0; k < 5; k++) {
        s->rng = s->rng * 1103515245u + 12345u;
        bits[k] = (s->rng >> 16) & 1u;
    }
    const float dir_y = bits[4] ? 1.0f : -1.0f, spin = bits[0] ? 1.0f : -1.0f;
    e->head_axes = (int)(bits[1] | bits[2] << 1 | bits[3] << 2);
    if (!e->head_axes) {
        s->rng = s->rng * 1103515245u + 12345u;
        e->head_axes = 1 << ((s->rng >> 16) % 3u);
    }
    const float len = sqrtf(dir_y * dir_y + 4.0f);
    e->head_vel[0] = 0.0f;
    e->head_vel[1] = ZK32_HEAD_SPEED * dir_y / len;
    e->head_vel[2] = ZK32_HEAD_SPEED * 2.0f / len;
    memset(e->head_offset, 0, sizeof(e->head_offset));
    e->head_angle = 0.0f;
    e->head_time = 0.0f;
    e->head_debris = e->head;
    e->head_axes |= spin < 0 ? 8 : 0;
}

static void zk32_head_update(Enemy *e, const Level *lv, const CollisionGrid *g, float dt) {
    if (!e->head_debris) return;
    const float prev_time = e->head_time;
    e->head_time += dt;
    if (e->head_time >= ZK32_HEAD_FADE + 1.0f) {
        e->head_debris = 0;
        return;
    }
    if (prev_time < ZK32_HEAD_ROT_TIME) {
        const float flying = fminf(dt, ZK32_HEAD_ROT_TIME - prev_time);
        /* StateBreakOff.Tick: Acceleration = AccelRate * Direction (PHYS_Flying, no world collision) */
        const float speed = sqrtf(e->head_vel[1] * e->head_vel[1] + e->head_vel[2] * e->head_vel[2]);
        const float rate = speed > 1e-3f ? -(e->head_vel[1] / speed) * ZK32_HEAD_ACCEL / speed : 0.0f;
        for (int k = 1; k < 3; k++) {
            e->head_offset[k] += e->head_vel[k] * flying;
            e->head_vel[k] += e->head_vel[k] * rate * flying;
        }
        const float after = sqrtf(e->head_vel[1] * e->head_vel[1] + e->head_vel[2] * e->head_vel[2]);
        if (after > ZK32_HEAD_SPEED)  /* AirSpeed = DefaultMoveSpeed */
            for (int k = 1; k < 3; k++) e->head_vel[k] *= ZK32_HEAD_SPEED / after;
        e->head_angle += ZK32_HEAD_SPIN * flying;
        if (e->head_time < ZK32_HEAD_ROT_TIME) return;
        e->head_vel[1] = e->head_vel[2] = 0.0f;  /* HeadRotTimer: SetMoveSpeed(0) */
        dt -= flying;
    }
    /* HeadRotTimer: UnfixForRigid. The rigid body falls from rest and settles on the floor below (PORT CHOICE: a
       damped bounce instead of the physics simulation). */
    e->head_vel[1] = 0.0f;
    e->head_vel[2] -= ZK32_HEAD_GRAVITY * dt;
    const float y = e->head_pivot[1] + e->head_offset[1], z = e->head_pivot[2] + e->head_offset[2];
    const float next = z + e->head_vel[2] * dt;
    const float floor = collide_down(g, lv, y, z, next - ZK32_HEAD_RADIUS);
    if (COLLIDE_HIT_GROUND(floor) && next - ZK32_HEAD_RADIUS <= floor && e->head_vel[2] < 0.0f) {
        e->head_offset[2] = floor + ZK32_HEAD_RADIUS - e->head_pivot[2];
        e->head_vel[2] = e->head_vel[2] < -200.0f ? -0.3f * e->head_vel[2] : 0.0f;
    } else e->head_offset[2] += e->head_vel[2] * dt;
}

float enemy_head_opacity(const Enemy *e) {
    return e->type == ENEMY_ZK32 && e->head_debris ? 1.0f - fmaxf(0.0f, e->head_time - ZK32_HEAD_FADE) : 1.0f;
}

/* The head bone's skin matrix for the flying head: its break-off transform, tumbled about the pivot and moved. */
static void zk32_head_pose(const Enemies *s, const Enemy *e, float (*skin)[12]) {
    const Character *c = s->models[e->type];
    const CharSection *sec = NULL;
    const int bone = zk32_head_bone(c, e->head_debris, &sec);
    if (bone < 0) return;
    const float a = e->head_angle * (e->head_axes & 8 ? -1.0f : 1.0f), cs = cosf(a), sn = sinf(a);
    float r[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    /* Pitch turns about the view axis (X), yaw about Z, roll about the stage axis (Y). */
    if (e->head_axes & 1) affine_mul(r, (const float[12]){1, 0, 0, 0, cs, sn, 0, -sn, cs, 0, 0, 0}, r);
    if (e->head_axes & 2) affine_mul(r, (const float[12]){cs, sn, 0, -sn, cs, 0, 0, 0, 1, 0, 0, 0}, r);
    if (e->head_axes & 4) affine_mul(r, (const float[12]){cs, 0, -sn, 0, 1, 0, sn, 0, cs, 0, 0, 0}, r);
    const float *p = e->head_pivot;
    float world[12], model[12], inverse[12];
    memcpy(world, e->head_world, sizeof(world));
    for (int k = 0; k < 3; k++) world[9 + k] -= p[k];
    affine_mul(world, r, world);
    for (int k = 0; k < 3; k++) world[9 + k] += p[k] + e->head_offset[k];
    enemy_model(s, e, model);
    affine_inverse(model, inverse);
    affine_mul(world, inverse, skin[bone]);
}

static void update_zk32(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int i = (int)(e - s->e), set = e->variant & 7, big = set == 1 || set == 4;
    const float half = INFO[e->type].half_height;
    switch (e->state) {
    case EST_IDLE:  /* StateStay */
        set_anim(s, e, EA_STAY);
        /* AT_*_FroceBattle wait for the battle's bActive (start_move). */
        if (set != 2 && (set >= 3 ? e->start_move : zk32_sees(e, p))) {
            set_state(e, EST_HERALD);
            restart_anim(s, e, EA_HERALD);
            /* SetJumpLocation: the plane below it (trace from Location + 50 down 1000), top half-way and 200 up */
            const float floor = collide_down(g, lv, e->y, e->z + 50.0f, e->z - 1000.0f);
            e->app_from[0] = e->x;
            e->app_from[1] = e->y;
            e->app_from[2] = e->z;
            e->attack_z = COLLIDE_HIT_GROUND(floor) ? floor + half : e->z;
            e->arc[0] = e->x * 0.5f;
            e->arc[2] = (e->attack_z < e->z ? e->z : e->attack_z) + ZK32_APPROACH_HEIGHT;
        }
        return;
    case EST_HERALD:
        if (anim_done(s, e)) {
            set_state(e, EST_APPEAR_UP);
            set_anim(s, e, EA_WILD);
            add_event(s, EEV_ZK32_JUMP, i, -1, e->y, e->z);
        }
        return;
    case EST_APPEAR_UP: {  /* FEasingLinear x, FEasingQuadraticOut z */
        const float u = fminf(e->state_time / ZK32_APPROACH_HALF, 1.0f);
        e->x = e->app_from[0] + (e->arc[0] - e->app_from[0]) * u;
        e->z = e->app_from[2] + (e->arc[2] - e->app_from[2]) * (1.0f - (1.0f - u) * (1.0f - u));
        if (u >= 1.0f) {
            set_state(e, EST_APPEAR_MOVE);
            set_anim(s, e, EA_FALL);
        }
        return;
    }
    case EST_APPEAR_MOVE: {  /* FEasingLinear x, FEasingQuadraticIn z */
        const float u = fminf(e->state_time / ZK32_APPROACH_HALF, 1.0f);
        e->x = e->arc[0] * (1.0f - u);
        e->z = e->arc[2] + (e->attack_z - e->arc[2]) * u * u;
        if (u >= 1.0f) {
            e->x = 0.0f;
            e->settled = 1;  /* collision on */
            e->grounded = 1;
            e->shots = ZK32_JUMPS;
            set_state(e, EST_APPEAR_END);
            restart_anim(s, e, EA_LAND);
            add_event(s, EEV_ZK32_LAND, i, -1, e->y, e->z - half);
        }
        return;
    }
    case EST_APPEAR_END:  /* StateLanding */
        e->vy = 0.0f;
        if (anim_done(s, e)) {
            set_state(e, EST_MOVE);
            e->phase = 0;
        }
        break;
    case EST_MOVE:  /* StateJumpStay */
        set_anim(s, e, EA_MOVE);
        e->vy = 0.0f;
        if (zk32_sees(e, p)) {
            if (!e->phase) {  /* SelectNext */
                if (e->shots >= ZK32_JUMPS) {
                    e->shots = 0;
                    e->wait = e->weak ? ZK32_SPAN * 3.0f : ZK32_SPAN;
                } else {
                    e->wait = e->weak ? ZK32_SPAN_WEAK_SHORT : ZK32_SPAN_SHORT;
                }
                e->phase = 1;
            } else if ((e->wait -= dt) <= 0.0f) {  /* JumpSpanTimer: UpdateFace */
                e->facing = p->y > e->y ? 1 : -1;
                set_state(e, EST_OMEN);
                restart_anim(s, e, EA_OMEN);
            }
        } else if (!e->phase) {
            e->shots = 0;
        } else if ((e->wait -= dt) <= 0.0f) {
            e->phase = 0;
        }
        break;
    case EST_OMEN:  /* StateJumpHerald */
        if (anim_done(s, e)) {
            set_state(e, EST_ATTACK);
            set_anim(s, e, EA_ATTACK);
            e->vz = ZK32_JUMP_VZ;
            e->vy = ZK32_JUMP_SPEED[ZK32_TABLE[big][e->shots % ZK32_JUMPS]] * (float)e->facing;
            e->grounded = 0;
            add_event(s, EEV_ZK32_JUMP, i, -1, e->y, e->z);
        }
        break;
    case EST_ATTACK:  /* StateJumpUp */
    case EST_FALL:    /* StateJumpDown */
        if (ZK32_JUMP_SPEED[ZK32_TABLE[big][e->shots % ZK32_JUMPS]] >= 0.1f)
            e->vy = fmaxf(-ZK32_SPEED, fminf(ZK32_SPEED, e->vy + ZK32_ACCEL * (float)e->facing * dt));
        if (e->state == EST_ATTACK && e->vz < 1.0f) {
            set_state(e, EST_FALL);
            set_anim(s, e, EA_FALL);
        } else if (e->state == EST_FALL && e->grounded) {
            e->shots++;
            e->vy = 0.0f;
            set_state(e, EST_APPEAR_END);
            restart_anim(s, e, EA_LAND);
            add_event(s, EEV_ZK32_LAND, i, -1, e->y, e->z - half);
        }
        break;
    case EST_WEAK:  /* StateWeaken: Damage, Sleep(DamageStayTime), StateJumpStay */
        e->vy = 0.0f;
        if (anim_done(s, e) && e->state_time >= character_clip_length(s->models[e->type], e->to.clip) +
                                                     ZK32_DAMAGE_STAY) {
            set_state(e, e->grounded ? EST_MOVE : EST_FALL);
            e->phase = 0;
            e->shots = 0;
        }
        break;
    default:
        set_state(e, EST_MOVE);
        break;
    }
    const int was_grounded = e->grounded;
    walker_physics(e, lv, g, dt);
    if (was_grounded && !e->grounded && e->state != EST_ATTACK && e->state != EST_FALL && e->state != EST_WEAK) {
        set_state(e, EST_FALL);  /* Falling: StateFall */
        set_anim(s, e, EA_FALL);
        e->vy = 0.0f;
    }
    /* UpdateRotation: source yaw 110/250 degrees, 20 degrees toward the camera from either side. */
    const float target_yaw = e->facing > 0 ? 0.34906585f : 2.7925268f;
    e->yaw = approach(e->yaw, target_yaw, 20.0f * dt);
}

/* MN9Zk33Pawn: a Zk01 inside an MN9Zk33ArmorPawn (which takes the hits). Breaking or absorbing the armour
   (NotifyBreakArmor) leaves it bare: StateArmorPurge, the _AF_Purge clips and StateAlert's random firing from
   Fire_BU, then Fire_BC + Fire_BD. */
#define ZK33_ARMOR_WEAKEN 16        /* MN9Zk33ArmorPawn WeakenThreshold */
#define ZK33_WEAKEN 8               /* MN9Zk01Pawn WeakenThreshold */
#define ZK33_RANDOM_SHOTS 5         /* RandomFiringMax */
#define ZK33_RANDOM_SETS 1          /* RandomFiringMaxSet[0] */
#define ZK33_RANDOM_SPEED 1200.0f   /* RandomFiringProjectileSpeed */
#define ZK33_RANDOM_LIFE 0.5f
#define ZK33_PURGE 0.35f            /* ArmorPurgeTime[0] */
#define ZK33_BETWEEN 0.1f           /* StateArmorPurge.EndState: TimeBetweenShots, TimeAfterShield, TimeBeforeBeforeShot */
#define ZK33_AFTER_SHIELD 0.5f
#define ZK33_BEFORE_BEFORE 0.5f
#define ZK33_ENABLE_COLLISION 1.0f  /* EnableCollisionStayTime: HitController.bWeakenExtent until then */

static int zk33_weaken_threshold(const Enemy *e) { return e->armor ? ZK33_ARMOR_WEAKEN : ZK33_WEAKEN; }

/* The armour breaks (its PlayDying / StateResorption -> NoticeBreak): the explosion or absorb event with the armour's
   own Xel, then StateArmorPurge. */
static void zk33_break(Enemies *s, Enemy *e, int type) {
    float c[3];
    enemy_center(s, e, c);
    int xel = -1;
    if (type == EEV_ABSORB)
        for (int i = 0; i < ENEMY_MAX_XELS && xel < 0; i++)
            if (!s->xels[i].active) {
                xel = i;
                s->xels[i] = (EnemyXel){1, ENEMY_XEL_ZK33_ARMOR, {c[0], c[1], c[2]}, 0.0f, XEL_LIFE, 2, 1.0f};
            }
    add_event(s, type, (int)(e - s->e), xel, c[1], c[2]);
    add_event(s, EEV_ZK33_ARMOR, (int)(e - s->e), -1, c[1], c[2]);
    e->armor = 0;
    e->health = INFO[e->type].health;
    e->weak = 0;
    e->weak_time = 0.0f;
    e->shield_hit = 0;
    e->shots = 0;
    e->cooldown = ZK33_ENABLE_COLLISION;
    set_state(e, EST_DROP);
    e->phase = 0;
    restart_anim(s, e, EA_DAMAGE);
}

static void zk33_fire(Enemies *s, Enemy *e, const char *socket) {
    float at[3], aim[3], dir[2] = {(float)e->facing, 0.0f};
    char name[16];
    if (!enemy_socket(s, e, socket, at)) enemy_center(s, e, at);
    snprintf(name, sizeof(name), "%s_Aim", socket);
    if (enemy_socket(s, e, name, aim)) {
        const float dy = aim[1] - at[1], dz = aim[2] - at[2], len = sqrtf(dy * dy + dz * dz);
        if (len > 1e-3f) dir[0] = dy / len, dir[1] = dz / len;
    }
    fire_vec(s, e, at[1], at[2], dir[0] * ZK33_RANDOM_SPEED, dir[1] * ZK33_RANDOM_SPEED, ZK33_RANDOM_LIFE, 0.0f, 0.0f);
}

static void update_zk33(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (e->armor) {
        update_zk01(s, e, p, lv, g, dt);
        return;
    }
    e->cooldown = fmaxf(0.0f, e->cooldown - dt);
    switch (e->state) {
    case EST_DROP:  /* StateArmorPurge: FinishAnim(Damage), Sleep(ArmorPurgeTime), PurgeReturn */
        if (e->phase == 0 && anim_done(s, e)) {
            e->phase = 1;
            e->wait = ZK33_PURGE;
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) {
            e->phase = 2;
            restart_anim(s, e, EA_BACK);
        } else if (e->phase == 2 && anim_done(s, e)) {
            if (e->damage_dir * e->facing > 0) e->facing = -e->facing;  /* EndState: TurnAround */
            set_state(e, EST_OMEN);
            set_anim(s, e, EA_STAY);
            e->phase = 0;
            e->wait = ZK33_BEFORE_BEFORE;
            e->param[1] = 0.0f;  /* RandomFiringState / sign / set count packed below */
            e->shield_hit = 0;
        }
        break;
    case EST_DAMAGE:  /* StateDamage: Sleep(TimeAfterDamage), DamageReturn */
        if ((e->wait -= dt) <= 0.0f) {
            if (e->damage_dir * e->facing > 0) e->facing = -e->facing;
            set_state(e, EST_OMEN);
            e->phase = 0;
            e->wait = ZK33_BEFORE_BEFORE;
        }
        break;
    case EST_OMEN: {  /* StateAlert without the armour */
        if ((e->wait -= dt) > 0.0f) break;
        const int firing = e->shots >> 8, sets = (e->shots >> 4) & 15, count = e->shots & 15;
        if (e->phase == 0) {  /* AfterBegin: face Beck if he is behind, the attack sign */
            if ((p->y - e->y) * (float)e->facing < 0.0f) e->facing = -e->facing;
            restart_anim(s, e, firing ? EA_DROP_OMEN : sets == 0 && count == 0 ? EA_OMEN : EA_HERALD);
            e->phase = 1;
        } else if (e->phase == 1) {
            if (!anim_done(s, e)) break;
            e->phase = 2;
        } else if (e->phase == 2) {  /* shoot */
            if (firing) {
                zk33_fire(s, e, "Fire_BC");
                zk33_fire(s, e, "Fire_BD");
            } else {
                zk33_fire(s, e, "Fire_BU");
            }
            restart_anim(s, e, firing ? EA_WILD : EA_ATTACK);
            if (count + 1 < ZK33_RANDOM_SHOTS) {
                e->shots = firing << 8 | sets << 4 | (count + 1);
                e->wait = ZK33_BETWEEN;
            } else if (!firing) {
                e->shots = 1 << 8 | sets << 4;
                e->wait = ZK33_BETWEEN;
                e->phase = 0;
            } else if (sets + 1 < ZK33_RANDOM_SETS) {
                e->shots = (sets + 1) << 4;
                e->wait = ZK33_BETWEEN;
                e->phase = 0;
            } else {
                e->shots = 0;
                e->wait = ZK01_AFTER_SHOOT + (e->weak ? 1.0f : 0.0f);
                e->phase = 3;
            }
        } else if (e->phase == 3) {
            restart_anim(s, e, EA_RETURN);
            e->phase = 4;
        } else if (anim_done(s, e)) {
            e->phase = 0;
            e->wait = ZK33_AFTER_SHIELD;
        }
        break;
    }
    case EST_FALL:
        set_anim(s, e, EA_FALL);
        if (e->grounded) {
            set_state(e, EST_OMEN);
            restart_anim(s, e, EA_LAND);
            e->phase = 0;
            e->wait = ZK33_BEFORE_BEFORE;
        }
        break;
    default:
        set_state(e, EST_OMEN);
        e->phase = 0;
        e->wait = ZK33_BEFORE_BEFORE;
        break;
    }
    e->vy = 0.0f;
    walker_physics(e, lv, g, dt);
    if (!e->grounded && e->state != EST_FALL) set_state(e, EST_FALL);
    turn_body(e, ZK01_TURN_SPEED, dt);
}

/* ---- Oil Platform enemies -------------------------------------------------------------------------------------
   MN9Zk10Pawn: a flying flame-bar robot. Placement variant bits 0..3 FlameType (1 top, 2 down, 4 left, 8 right),
   4..5 MoveType (none, left-right, up-down), 6..9 FlameRange; param[0] SensingBoxRangeX. StateMove patrols
   MaxMoveRange around InitLocation; CheckPlayerDetection -> StateFlameHerald (FlameHeraldTime, the omen effects),
   StateFlameBarExtend (the FlameHerald node extends DisplayFlameBarCount segments per bar, FlameMoveWaitTime),
   StateFlame (the FlameBarWheel turns at RotationSpeed for FlameTime, renewed while Beck stays in the box), then
   StateFlameBarShrink. Each burning segment carries an MN9Shell_Zk10Flame (cylinder 50, Damage 2). IsWeaken: move
   x WeakenMoveSpeedRate .5, flame time x .5, segments x .5, rotation x .7. */
#define ZK10_HERALD 1.0f        /* FlameHeraldTime */
#define ZK10_MOVE_WAIT 0.5f     /* FlameMoveWaitTime */
#define ZK10_FLAME_TIME 10.0f   /* FlameTime */
#define ZK10_ROTATION -20.0f    /* RotationSpeed[0], degrees per second (param[1]: the archetype's) */
#define ZK10_SPEED 200.0f       /* MoveSpeed[0] */
#define ZK10_ACCEL 200.0f       /* MoveAccelRate[0] */
#define ZK10_RANGE 400.0f       /* MaxMoveRange: turns at half of it either side */
#define ZK10_SENSE_Z 1000.0f    /* SensingBoxRangeY */
#define ZK10_SHRINK_WAIT 0.3f   /* StateFlameBarShrink: Sleep(0.3) */
#define ZK10_FLAME_RADIUS 50.0f /* MN9Shell_Zk10Flame CollisionCylinder */
#define ZK10_FLAME_DAMAGE 2
static const char *const ZK10_SEGMENTS[4][8] = {
    {"Parts_T1", "Parts_T2", "Parts_T3", "Parts_T4", "Parts_T5", "Parts_T6", "Parts_T7", "Parts_T8"},
    {"Parts_D1", "Parts_D2", "Parts_D3", "Parts_D4", "Parts_D5", "Parts_D6", "Parts_D7", "Parts_D8"},
    {"Parts_L1", "Parts_L2", "Parts_L3", "Parts_L4", "Parts_L5", "Parts_L6", "Parts_L7", "Parts_L8"},
    {"Parts_R1", "Parts_R2", "Parts_R3", "Parts_R4", "Parts_R5", "Parts_R6", "Parts_R7", "Parts_R8"}};

/* World points of the displayed segments (tips_only: the last one of each bar); returns how many. */
int enemy_zk10_flames(const Enemies *s, const Enemy *e, float out[][3], int max, int tips_only) {
    const Character *c = s->models[ENEMY_ZK10];
    if (e->type != ENEMY_ZK10 || !c || e->shots <= 0) return 0;
    static float skin[128][12];
    if (c->bone_count > 128) return 0;
    float m[12];
    enemy_model(s, e, m);
    enemy_pose(s, e, skin);
    int n = 0;
    for (int d = 0; d < 4; d++) {
        if (!(e->variant & (1 << d))) continue;
        for (int k = tips_only ? e->shots - 1 : 0; k < e->shots && k < 8 && n < max; k++)
            if (character_socket(c, ZK10_SEGMENTS[d][k], (const float (*)[12])skin, m, out[n])) n++;
    }
    return n;
}

static void update_zk10(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int i = (int)(e - s->e), move = (e->variant >> 4) & 3, range = (e->variant >> 6) & 15;
    const float rotation = e->param[1] != 0.0f ? e->param[1] : ZK10_ROTATION;
    const int weak = enemy_weakened(e);
    const float herald = character_clip_length(s->models[e->type], s->clips[e->type][EA_OMEN]);
    const int detect = p->dead_time <= 0.0f && fabsf(p->y - e->y) <= e->param[0] &&
                       fabsf(p->z + 64.0f - e->z) <= ZK10_SENSE_Z;
    int moving = 0;
    switch (e->state) {
    case EST_IDLE:  /* StateStay: bAttack ? StateFlame : StateMove */
        set_anim(s, e, EA_STAY);
        set_state(e, e->attack_ready ? EST_ATTACK : EST_MOVE);
        break;
    case EST_MOVE:
        moving = 1;
        if (detect) {
            set_state(e, EST_HERALD);
            add_event(s, EEV_ZK10_HERALD, i, -1, e->y, e->z);
        }
        break;
    case EST_HERALD:  /* StateFlameHerald: StopMove, Sleep(FlameHeraldTime) */
        e->vy = e->vz = 0.0f;
        set_anim(s, e, EA_STAY);
        if (e->state_time >= ZK10_HERALD) {
            set_state(e, EST_OMEN);
            e->attack_ready = 1;  /* bAttack */
            e->stopping = 1;      /* SetDisplayFlame */
            e->shots = weak ? (int)fminf(8.0f, (float)range * 0.5f) : range;  /* SetDisplayFlameBar */
            if (e->shots < 1) e->shots = 1;
            e->phase = 0;
        }
        break;
    case EST_OMEN:  /* StateFlameBarExtend: FinishAnim(FlameHerald), Sleep(FlameMoveWaitTime) */
        e->charge = fminf(herald, e->charge + dt);
        if (e->charge >= herald && e->phase == 0) {
            e->phase = 1;
            e->wait = ZK10_MOVE_WAIT;
        } else if (e->phase == 1 && (e->wait -= dt) <= 0.0f) {
            set_state(e, EST_ATTACK);
            e->wait = ZK10_FLAME_TIME * (weak ? 0.5f : 1.0f);
        }
        break;
    case EST_ATTACK:  /* StateFlame */
        moving = 1;
        if (!(e->variant & ZK10_FIXED)) e->roll += rotation * (weak ? 0.7f : 1.0f) * dt;  /* bAttackRotation */
        if (e->roll > 360.0f) e->roll -= 360.0f;
        if (e->roll < -360.0f) e->roll += 360.0f;
        if ((e->wait -= dt) <= 0.0f) {  /* UpdateFlameTime: renewed while Beck is still in the box */
            if (!detect) {
                set_state(e, EST_RETURN);
                e->stopping = 0;
                e->attack_ready = 0;
            } else e->wait = ZK10_FLAME_TIME * (weak ? 0.5f : 1.0f);
        }
        break;
    case EST_RETURN:  /* StateFlameBarShrink: Sleep(0.3), FlameHerald backwards, SetDisplayFlameBar(false) */
        e->vy = e->vz = 0.0f;
        if (e->state_time < ZK10_SHRINK_WAIT) break;
        e->charge = fmaxf(0.0f, e->charge - dt);
        if (e->charge <= 0.0f) {
            e->shots = 0;
            set_state(e, EST_IDLE);
        }
        break;
    case EST_DAMAGE:  /* StateDamage: the wheel keeps turning */
        if (e->attack_ready && !(e->variant & ZK10_FIXED)) e->roll += rotation * (weak ? 0.7f : 1.0f) * dt;
        if (anim_done(s, e)) set_state(e, EST_IDLE);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
    if (moving && move) {
        /* SetupMove / CheckTurn: accelerate along the axis; turn at the range ends and at walls. */
        float *v = move == 1 ? &e->vy : &e->vz;
        const float pos = move == 1 ? e->y - e->spawn_y : e->z - e->spawn_z;
        const float dir = e->propeller >= 0 ? 1.0f : -1.0f;
        if (pos * dir >= ZK10_RANGE * 0.5f) e->propeller = -e->propeller;
        const float speed = ZK10_SPEED * (weak ? 0.5f : 1.0f);
        *v = approach(*v, (e->propeller >= 0 ? 1.0f : -1.0f) * speed, ZK10_ACCEL * dt);
        if (move == 1) e->vz = 0.0f;
        else e->vy = 0.0f;
        const float vy0 = e->vy, vz0 = e->vz;
        fly_move(e, lv, g, 40.0f, dt);  /* CheckWallDistance 40 */
        if ((vy0 != 0.0f && e->vy == 0.0f) || (vz0 != 0.0f && e->vz == 0.0f)) e->propeller = -e->propeller;
        const int forward = e->propeller >= 0;
        if (e->state != EST_DAMAGE)
            set_anim(s, e, move == 1 ? (forward ? EA_BACK : EA_MOVE) : (forward ? EA_WILD : EA_FALL));
    } else if (e->state == EST_MOVE || e->state == EST_ATTACK) {
        e->vy = e->vz = 0.0f;
        set_anim(s, e, e->attack_ready ? EA_TURN : EA_STAY);  /* Rotation while flaming in place */
    }
    e->overlay = (AnimLayer){s->clips[e->type][EA_OMEN], e->charge, 0};
    /* MN9Shell_Zk10Flame on every burning segment. */
    if (e->stopping && p->dead_time <= 0.0f && !p->hidden && fabsf(p->y - e->y) < 1500.0f && player_vulnerable(p)) {
        float at[32][3];
        const int n = enemy_zk10_flames(s, e, at, 32, 0);
        for (int k = 0; k < n; k++) {
            if (fabsf(p->y - at[k][1]) < ZK10_FLAME_RADIUS + 34.0f && fabsf(p->z + 64.0f - at[k][2]) < ZK10_FLAME_RADIUS + 64.0f) {
                player_hurt_combat(p, ZK10_FLAME_DAMAGE, at[k][1]);
                break;
            }
        }
    }
}

/* MN9Zk11Pawn: a mortar turret. StateStayNonTarget waits for Beck in its SearchBox (128, 1100, 600), turns to him by
   StateTurnJump (Jumpturn), then StateStay (StayTime) / StateAttackSign (Default / WeakenAttackSignTime) /
   StateAttack: FirstAttack and, after AttackReloadTime, SecondAttack lob FireShotParameters (Velocity, Angle) shells
   from M_Top (MN9Shell_Zk11FireBall: PHYS_Falling, CustomGravityScaling .5, Damage 2). ZK11_GimmickType (variant
   bit 0) rains RainFireShotNum shells instead: each flies up to UpLimitOffset (param[1]) above it, waits and drops
   at RainFireShotVelocity over RainFireShotAttackSize around it; it watches the whole field (param[0]). */
#define ZK11_STAY 1.0f          /* ZK11_EnemyType StayTime at Normal */
#define ZK11_RAIN_STAY 0.5f     /* ZK11_GimmickType default; the archetype's: ZK11_STAY_TENTHS */
#define ZK11_SIGN 0.5f          /* DefaultAttackSignTime */
#define ZK11_WEAK_SIGN 2.5f     /* WeakenAttackSignTime */
#define ZK11_RELOAD 0.5f        /* AttackReloadTime */
#define ZK11_SEARCH_Y 1100.0f
#define ZK11_SEARCH_Z 600.0f
#define ZK11_JUMP 500.0f
#define ZK11_GRAVITY 900.0f     /* GravityZ 1800 * CustomGravityScaling .5 */
#define ZK11_DAMAGE 2
#define ZK11_RADIUS 32.0f
#define ZK11_RAIN_SHOTS 4       /* RainFireShotNum default; the archetype's: ZK11_SHELLS */
#define ZK11_RAIN_SIZE 600.0f   /* RainFireShotAttackSize (ZK11_WIDE_RAIN: 1200) */
#define ZK11_RAIN_FALL 500.0f   /* RainFireShotVelocity */
#define ZK11_RAIN_RISE 1800.0f  /* ShotRainFireBall Speed */
static const float ZK11_SHOTS[4][2] = {{800.0f, 80.0f}, {830.0f, 72.0f}, {970.0f, 56.0f}, {1040.0f, 50.0f}};
static const float ZK11_SECOND_SHOTS[2][2] = {{880.0f, 66.0f}, {920.0f, 60.0f}};

static float zk11_stay(const Enemy *e) {
    const int tenths = ZK11_STAY_TENTHS(e->variant);
    return tenths ? (float)tenths * 0.1f : (e->variant & ZK11_GIMMICK) ? ZK11_RAIN_STAY : ZK11_STAY;
}

static int zk11_rain_shots(const Enemy *e) {
    return ZK11_SHELLS(e->variant) ? ZK11_SHELLS(e->variant) : ZK11_RAIN_SHOTS;
}

/* Oil Platform's two mortar groups use their shared RespawnInformation.BaseParent trigger volumes. */
static int zk11_rain_field(const Enemy *e, const Player *p) {
    static const float fields[2][4] = {{27574.318f, 1196.0f, 33301.699f, 3244.0f},
                                        {62930.047f, 1037.0f, 75755.938f, 3085.0f}};
    float box[4];
    player_box(p, box);
    return overlap(box, fields[e->spawn_y >= fields[1][0]]);
}

static int zk11_detect(const Enemy *e, const Player *p, float scale) {
    if (p->dead_time > 0.0f || p->hidden) return 0;
    if (e->story == 3 && !e->spawned) return zk11_rain_field(e, p);
    const float half_y = (e->variant & 1) ? e->param[0] : ZK11_SEARCH_Y * scale;
    return fabsf(p->y - e->y) <= half_y && fabsf(p->z + 64.0f - e->z) <= ((e->variant & ZK11_HIGH_SEARCH) ? 700.0f : ZK11_SEARCH_Z) * scale;
}

static void zk11_volley(Enemies *s, Enemy *e, const float shots[][2], int count) {
    float at[3] = {s->plane_x, e->y, e->z + 100.0f};
    enemy_socket(s, e, "Fire", at);
    add_event(s, EEV_ZK11_SHOT, (int)(e - s->e), -1, at[1], at[2]);
    for (int k = 0; k < count; k++) {
        const float a = shots[k][1] * 0.017453293f, v = shots[k][0];
        const int b = fire_vec(s, e, at[1], at[2], (float)e->facing * v * cosf(a), v * sinf(a), 6.0f, 0.0f, 0.0f);
        if (b < 0) continue;
        s->bullets[b].gravity = ZK11_GRAVITY;
        s->bullets[b].damage = ZK11_DAMAGE;
        s->bullets[b].radius = ZK11_RADIUS;
        s->bullets[b].fx_kind = BULLET_FX_ZK11;
    }
}

/* StateAttackGimmick.RainAttack(shellNo): one shell up from M_Top, then down at its slot of the field. */
static void zk11_rain(Enemies *s, Enemy *e, int shell) {
    float at[3] = {s->plane_x + e->x, e->y, e->z + 100.0f};
    enemy_socket(s, e, "Fire", at);
    const int muzzle = s->event_count;
    add_event(s, EEV_ZK11_SHOT, (int)(e - s->e), -1, at[1], at[2]);
    if (s->event_count > muzzle) s->events[muzzle].pos[0] = at[0];
    const float size = (e->variant & ZK11_WIDE_RAIN) ? 2.0f * ZK11_RAIN_SIZE : ZK11_RAIN_SIZE;
    const float top = e->z + e->param[1], slot = size * 2.0f / (float)zk11_rain_shots(e);
    const float rise = fmaxf(0.05f, (top - at[2]) / ZK11_RAIN_RISE);
    const int launch = s->event_count;
    int b = fire_vec(s, e, at[1], at[2], 0.0f, ZK11_RAIN_RISE, rise, 0.0f, 0.0f);
    if (b >= 0) {
        s->bullets[b].damage = ZK11_DAMAGE;
        s->bullets[b].radius = ZK11_RADIUS;
        s->bullets[b].fx_kind = BULLET_FX_ZK11;
        s->bullets[b].pos[0] = s->plane_x + e->x;
        if (s->event_count > launch) s->events[launch].pos[0] = s->bullets[b].pos[0];
    }
    const uint32_t r = (uint32_t)(e->spawn_y * 7.0f) + (uint32_t)shell * 2654435761u + (uint32_t)(e->state_time * 1000.0f);
    const float jitter = ((float)(r % 11u) * 0.2f - 1.0f) * fmaxf(slot * 0.5f - 56.0f, 0.0f);
    const float y = e->y - size + slot * ((float)shell + 0.5f) + jitter;
    /* RainFireBallExParam.WaitTimer: Fixed .1 + Variable .9 * Rand(8) / 8 (after the climb). */
    const float wait = rise + 0.1f + 0.9f * (float)((r >> 8) % 8u) / 8.0f;
    const int queued = s->event_count;
    b = fire_vec(s, e, y, top, 0.0f, -ZK11_RAIN_FALL, 6.0f, 0.0f, 0.0f);
    if (b >= 0) {
        s->bullets[b].damage = ZK11_DAMAGE;
        s->bullets[b].radius = ZK11_RADIUS;
        s->bullets[b].fx_kind = BULLET_FX_ZK11;
        s->bullets[b].delay = wait;
        s->event_count = queued;  /* its EEV_FIRE comes when it appears (update_bullets) */
    }
}

static void update_zk11(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int i = (int)(e - s->e), gimmick = e->variant & 1;
    const float sign = enemy_weakened(e) ? ZK11_WEAK_SIGN : ZK11_SIGN;
    /* UpdateRotation: yaw 24576 / 40960 while bTargetingPlayer (45 degrees off its side towards the camera), else
       32768 (facing the camera). */
    e->yaw = !e->start_move ? 1.5707963f : e->facing > 0 ? 0.7853982f : 2.3561945f;
    e->vy = 0.0f;
    if (e->story == 3) e->grounded = 1;  /* a background mortar keeps its spot */
    else walker_physics(e, lv, g, dt);
    const int behind = zk11_detect(e, p, e->state == EST_MOVE ? 2.0f : 1.0f) && (p->y - e->y) * (float)e->facing < 0.0f;
    switch (e->state) {
    case EST_IDLE:  /* StateStayNonTarget */
        set_anim(s, e, EA_STAY);
        if (zk11_detect(e, p, 1.0f)) {
            if (gimmick) {
                set_state(e, EST_MOVE);
                e->wait = 0.0f;
            } else {
                set_state(e, EST_TURN);
                e->phase = 0;
                restart_anim(s, e, EA_HERALD);
            }
        }
        break;
    case EST_TURN:  /* StateTurnJump: JumpHerald, then the jump that turns it to Beck */
        if (!anim_done(s, e)) break;
        add_event(s, EEV_ZK11_JUMP, i, -1, e->y, e->z);
        e->start_move = 1;  /* bTargetingPlayer */
        if ((p->y - e->y) * (float)e->facing < 0.0f) e->facing = -e->facing;
        e->yaw = e->facing > 0 ? 0.7853982f : 2.3561945f;
        e->vz = ZK11_JUMP;
        e->grounded = 0;
        set_state(e, EST_FALL);
        set_anim(s, e, EA_WILD);
        break;
    case EST_FALL:
        set_anim(s, e, e->vz > 0.0f ? EA_WILD : EA_FALL);
        if (e->grounded && e->state_time > 0.05f) {
            set_state(e, EST_DROP);
            restart_anim(s, e, EA_LAND);
        }
        break;
    case EST_DROP:  /* JumpLanding */
        if (anim_done(s, e)) {
            set_state(e, EST_MOVE);
            e->wait = zk11_stay(e);
        }
        break;
    case EST_MOVE:  /* StateStay */
        set_anim(s, e, EA_STAY);
        e->wait = fmaxf(0.0f, e->wait - dt);
        if (e->wait <= 0.0f && zk11_detect(e, p, 1.0f)) {
            set_state(e, EST_OMEN);
            e->phase = 0;
            restart_anim(s, e, EA_OMEN);
        } else if (!gimmick && (behind || !e->start_move)) {
            set_state(e, EST_TURN);
            restart_anim(s, e, EA_HERALD);
        }
        break;
    case EST_OMEN:  /* StateAttackSign: AttackHerald, then AttackSet while it waits */
        if (e->phase == 0 && anim_done(s, e)) {
            e->phase = 1;
            set_anim(s, e, EA_BRAKE);
        }
        if (e->state_time >= sign) {
            set_state(e, gimmick ? EST_WILD : EST_ATTACK);
            e->phase = 0;
            e->shots = 0;
        }
        break;
    case EST_ATTACK:  /* FirstAttack, AttackReloadTime, SecondAttack, AttackEnd */
        if (e->phase == 0 || e->phase == 2) {
            restart_anim(s, e, EA_ATTACK);
            if (e->phase == 0) zk11_volley(s, e, ZK11_SHOTS, 4);
            else zk11_volley(s, e, ZK11_SECOND_SHOTS, 2);
            e->phase++;
        } else if (e->phase == 1 && anim_done(s, e)) {
            set_anim(s, e, EA_BRAKE);
            e->wait = ZK11_RELOAD;
            e->phase = 5;
        } else if (e->phase == 5 && (e->wait -= dt) <= 0.0f) {
            e->phase = 2;
        } else if (e->phase == 3 && anim_done(s, e)) {
            restart_anim(s, e, EA_RETURN);
            e->phase = 4;
        } else if (e->phase == 4 && anim_done(s, e)) {
            set_state(e, EST_MOVE);
            e->wait = zk11_stay(e);
        }
        break;
    case EST_WILD:  /* StateAttackGimmick: RainFireShotNum launches at rate 1.5, then AttackEnd */
        if (e->phase == 0) {
            if (e->shots < zk11_rain_shots(e)) {
                restart_anim(s, e, EA_ATTACK);
                e->anim_rate = 1.5f;
                zk11_rain(s, e, e->shots++);
                e->phase = 1;
            } else {
                restart_anim(s, e, EA_RETURN);
                e->phase = 2;
            }
        } else if (e->phase == 1 && anim_done(s, e)) {
            e->phase = 0;
        } else if (e->phase == 2 && anim_done(s, e)) {
            set_state(e, EST_MOVE);
            e->wait = zk11_stay(e);
        }
        break;
    case EST_DAMAGE:  /* StateDamage / StateWeaken: Damage, then StateStay (or StateFall in the air) */
        if (anim_done(s, e)) {
            set_state(e, e->grounded ? EST_MOVE : EST_FALL);
            e->wait = zk11_stay(e);
        }
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
}

/* MN9Zk12Pawn: a tracked bomb tank. SetType FromRight (variant 0) waits hidden (no mesh, no collision) until Beck is
   in the box 1300 ahead of it (ZK12_SIZE_CHECK_PLAYER_*_HIDDEN), then StateChaseHerald / StateChase: tackles at him
   (ZK12_SPEED_INITIAL_CHASE, ACCELE 5000, max 900), jumps walls up to 128 high, knocks itself back off higher ones
   and turns once he is behind and out of its front box. StartWeaken breaks its armour (Body2): StateModeChange
   (roll), StateEscapeHerald and StateEscape: runs away from him dropping MN9Shell_Zk12Bomb every
   ZK12_TIME_CREATE_BOMB_INTERVAL, thrown back at ZK12_ANGLE_THROW_BOMB 60 (Speed 800, Damage 6); where a bomb
   lands it raises a MN9Shell_Zk12FirePillar (Damage 4, 1 s). */
#define ZK12_HERALD 0.5f            /* ZK12_TIME_CHASE_HERALD_WAIT */
#define ZK12_CHASE_START 1000.0f    /* ZK12_SPEED_INITIAL_CHASE */
#define ZK12_CHASE_MAX 900.0f       /* Zk12_FromRight ZK12_SPEED_MAX_CHASE */
#define ZK12_ESCAPE_START 1180.0f   /* ZK12_SPEED_INITIAL_ESCAPE */
#define ZK12_ESCAPE_MAX 1000.0f     /* ZK12_SPEED_MAX_ESCAPE */
#define ZK12_ACCEL 5000.0f
#define ZK12_BOMB_INTERVAL 0.6f     /* ZK12_TIME_CREATE_BOMB_INTERVAL[0] */
#define ZK12_MODE_CHANGE 1.2f       /* ZK12_TIME_MODE_CHANGE_WAIT[0] */
#define ZK12_ESCAPE_HERALD 0.5f
#define ZK12_JUMP 1400.0f           /* JumpHeight (initial Z velocity) */
#define ZK12_KNOCK_JUMP 900.0f      /* ZK12_HEIGHT_KNOCKBACK */
#define ZK12_KNOCK_SPEED 350.0f
#define ZK12_KNOCK_GRAVITY 0.8f
#define ZK12_WALL_CHASE 200.0f      /* ZK12_DIST_CHECK_WALL_CHASE */
#define ZK12_WALL_ESCAPE 240.0f
#define ZK12_OVER_WALL 128.0f       /* ZK12_HEIGHT_CAN_OVER_WALL */
#define ZK12_BOMB_SPEED 800.0f
#define ZK12_BOMB_DAMAGE 6
#define ZK12_HIDDEN_OFFSET 1300.0f  /* ZK12_OFFSET_CHECK_PLAYER_AREA_H_HIDDEN (-1300 for FromRight) */

/* IsInPlayer: a box BoxSize (half y, half z) whose near edge touches its front, plus an offset along y. */
static int zk12_box(const Enemy *e, const Player *p, float half_y, float half_z, float offset_y) {
    if (p->dead_time > 0.0f) return 0;
    const float cy = e->y + (-INFO[e->type].radius + half_y) * (float)e->facing + offset_y;
    return fabsf(p->y - cy) <= half_y && fabsf(p->z + 64.0f - e->z) <= half_z;
}

/* IsNeedJump / IsNeedKnockBack: the wall ahead within dist and how high it rises over its feet (-1: none). */
static float zk12_wall(const Enemy *e, const Level *lv, const CollisionGrid *g, float dist) {
    const float feet = e->z - INFO[e->type].half_height, dir = (float)e->facing;
    const float front = e->y + dir * (INFO[e->type].radius + dist);
    const float hit = collide_sweep(g, lv, feet + 10.0f, e->z + INFO[e->type].half_height, e->y, front);
    if ((hit - front) * dir >= 0.0f) return -1.0f;
    const float top = collide_down(g, lv, hit + dir * 10.0f, feet + 192.0f, feet);
    return COLLIDE_HIT_GROUND(top) ? top - feet : 192.0f;
}

static void zk12_bomb(Enemies *s, Enemy *e) {
    const float a = 60.0f * 0.017453293f;
    const int b = fire_vec(s, e, e->y, e->z, -(float)e->facing * ZK12_BOMB_SPEED * cosf(a), ZK12_BOMB_SPEED * sinf(a),
                           6.0f, 0.0f, 0.0f);
    if (b < 0) return;
    s->bullets[b].gravity = -GRAVITY;
    s->bullets[b].damage = ZK12_BOMB_DAMAGE;
    s->bullets[b].radius = 32.0f;
    s->bullets[b].pillar = 1;
    s->bullets[b].fx_kind = BULLET_FX_ZK12_BOMB;
}

static void zk12_run(Enemies *s, Enemy *e, int escape, float dt) {
    const float max = escape ? ZK12_ESCAPE_MAX : ZK12_CHASE_MAX;
    e->vy = approach(e->vy, (float)e->facing * max, ZK12_ACCEL * dt);
    (void)s;
}

static void update_zk12(Enemies *s, Enemy *e, Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const int i = (int)(e - s->e);
    const int escape_mode = !e->armor;
    switch (e->state) {
    case EST_GENERATE:  /* StateHidden */
        e->vy = 0.0f;
        set_anim(s, e, EA_STAY);
        if (zk12_box(e, p, 200.0f, 1500.0f, (e->variant & 3) == 1 ? ZK12_HIDDEN_OFFSET : -ZK12_HIDDEN_OFFSET)) {
            set_state(e, EST_HERALD);
            restart_anim(s, e, EA_HERALD);
        }
        return;
    case EST_HERALD:  /* StateChaseHerald */
        e->vy = 0.0f;
        if (e->state_time >= ZK12_HERALD) {
            set_state(e, EST_MOVE);
            e->phase = 0;
            restart_anim(s, e, EA_MOVE_START);
            add_event(s, EEV_ZK12_TACKLE, i, -1, e->y, e->z);
        }
        break;
    case EST_MOVE:    /* StateChase */
    case EST_BACK: {  /* StateEscape */
        const int escape = e->state == EST_BACK;
        if (e->phase == 0) {
            e->vy = (float)e->facing * (escape ? ZK12_ESCAPE_START : ZK12_CHASE_START);
            e->phase = 1;
        }
        if (e->phase == 1 && anim_done(s, e)) {
            e->phase = 2;
            set_anim(s, e, escape ? EA_BACK : EA_MOVE);
        }
        zk12_run(s, e, escape, dt);
        if (escape && (e->cooldown -= dt) <= 0.0f) {
            e->cooldown = ZK12_BOMB_INTERVAL;
            zk12_bomb(s, e);
        }
        /* IsNeedTurn */
        const int front = (p->y - e->y) * (float)e->facing > 0.0f;
        const int inbox = zk12_box(e, p, 300.0f, 350.0f, 0.0f);
        if (p->dead_time <= 0.0f && (escape ? (inbox && front) : (!inbox && !front))) {
            set_state(e, EST_TURN);
            e->resume = e->state;
            e->phase = 0;
            restart_anim(s, e, EA_TURN);
            add_event(s, EEV_ZK12_TURN, i, -1, e->y, e->z);
            break;
        }
        const float wall = zk12_wall(e, lv, g, escape ? ZK12_WALL_ESCAPE : ZK12_WALL_CHASE);
        const float near = zk12_wall(e, lv, g, 10.0f);
        if (near >= 10.0f && (near > ZK12_OVER_WALL || !e->grounded)) {  /* IsNeedKnockBack */
            set_state(e, EST_DAMAGE);
            e->phase = 1;
            e->vy = -(float)e->facing * ZK12_KNOCK_SPEED;
            e->vz = ZK12_KNOCK_JUMP;
            e->grounded = 0;
            restart_anim(s, e, EA_ATTACK);
            add_event(s, EEV_ZK12_BUMP, i, -1, e->y, e->z);
        } else if (e->phase == 2 && e->grounded && wall > 0.0f && wall <= ZK12_OVER_WALL) {  /* IsNeedJump */
            e->resume = e->state;
            set_state(e, EST_FALL);
            e->vz = ZK12_JUMP;
            e->grounded = 0;
            restart_anim(s, e, EA_WILD);
            add_event(s, EEV_ZK12_JUMP, i, -1, e->y, e->z);
        }
        break;
    }
    case EST_FALL:  /* StateJump: Landed -> back to the chase / escape */
        if (e->state_time > 0.05f && e->grounded) {
            set_state(e, escape_mode ? EST_BACK : EST_MOVE);
            e->phase = 2;
            set_anim(s, e, escape_mode ? EA_BACK : EA_MOVE);
        }
        break;
    case EST_TURN:  /* StateTurn: ReversalBefore, flip, ReversalBehind */
        e->vy = approach(e->vy, 0.0f, 2.0f * ZK12_ACCEL * dt);
        if (e->phase == 0 && anim_done(s, e)) {
            e->facing = -e->facing;
            e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
            restart_anim(s, e, EA_RETURN);
            e->phase = 1;
        } else if (e->phase == 1 && anim_done(s, e)) {
            set_state(e, escape_mode ? EST_BACK : EST_MOVE);
            e->phase = 0;
            restart_anim(s, e, escape_mode ? EA_BACK_START : EA_MOVE_START);
        }
        break;
    case EST_DAMAGE:  /* phase 1: StateKnockBack (gravity x .8), then StateLand; phase 0: a hit flinch */
        if (e->phase == 1) {
            e->vz += GRAVITY * (ZK12_KNOCK_GRAVITY - 1.0f) * dt;  /* walker_physics adds the full gravity */
            if (e->state_time > 0.05f && e->grounded) {
                e->phase = 2;
                e->vy = 0.0f;
                restart_anim(s, e, EA_LAND);
            }
        } else if (e->phase == 2 || e->phase == 0) {
            e->vy = 0.0f;
            if (anim_done(s, e)) {
                set_state(e, escape_mode ? EST_BACK : EST_MOVE);
                e->phase = 0;
                restart_anim(s, e, escape_mode ? EA_BACK_START : EA_MOVE_START);
            }
        }
        break;
    case EST_DROP:  /* StateModeChange: rolls for ZK12_MODE_CHANGE, then faces away from Beck */
        e->vy = 0.0f;
        if (e->phase == 0) {
            restart_anim(s, e, EA_WEAK_START);
            add_event(s, EEV_ZK12_ROLL, i, -1, e->y, e->z);
            e->phase = 1;
        } else if (e->phase == 1 && e->state_time < ZK12_MODE_CHANGE) {
            if (anim_done(s, e)) restart_anim(s, e, EA_WEAK_START);
        } else if (e->phase == 1) {
            e->facing = p->y > e->y ? -1 : 1;
            e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
            restart_anim(s, e, EA_DROP_OMEN);
            e->phase = 2;
            e->wait = ZK12_ESCAPE_HERALD;
        } else if (e->phase == 2 && (e->wait -= dt) <= 0.0f) {
            set_state(e, EST_BACK);
            e->phase = 0;
            e->cooldown = 0.0f;
            restart_anim(s, e, EA_BACK_START);
            add_event(s, EEV_ZK12_TACKLE, i, -1, e->y, e->z);
        }
        break;
    default:
        set_state(e, EST_GENERATE);
        break;
    }
    walker_physics(e, lv, g, dt);
}

/* MN9Zk13Pawn (Zk13_Normal): buried under the floor (AdjustSet: Location = ground - 2 CollisionHeight); Beck inside
   SearchBox (half extents 896 x 1392 around ground + 696) -> StateAppear rises to ground + AppearStopHeight in
   AppearTime (FEasingQuadraticOut) -> StateMove (StayAttackTime[0] - AttackSignTime = 0.8 s at Normal) ->
   StateAttackSign (Node_Exit_Herald, then Sleep(AttackSignTime); EndState stores PlayerLocation) -> StateAttack:
   NowMoveVec = (0,0,-1) turned by the Roll Angle (0 at first: it dives), AccelRateExitMove 30000 to MoveSpeedExit
   1600, CalcRotation turns the Angle at HomingSpecUpdateAngle deg/s towards that stored location; once it passes
   that location's side (CheckExit) StateExit steers the same way onto ExitMoveVec (Roll 80 or 280: nearly level).
   AppearOutOfGround stops early under a ceiling (IsCeilOrFloor, CheckCeilFloorRange). PHYS_Flying without world
   collision; weakened it keeps going at 0.3 speed and half the turn rate. MyHitAttack 2, ExitHitDamage 4 while
   attacking. */
#define ZK13_SEARCH_Y 896.0f
#define ZK13_SEARCH_Z 1392.0f
#define ZK13_APPEAR_HEIGHT 450.0f  /* AppearStopHeight */
#define ZK13_APPEAR_TIME 0.7f
#define ZK13_SIGN_TIME 0.2f        /* AttackSignTime */
#define ZK13_STAY_ATTACK 1.0f      /* StayAttackTime[0] */
#define ZK13_WEAK_STAY_ATTACK 1.5f /* WeakenStayAttackTime[0] */
#define ZK13_SPEED 1600.0f         /* MoveSpeedExit */
#define ZK13_ACCEL 30000.0f        /* AccelRateExitMove */
#define ZK13_TURN 300.0f           /* HomingSpecUpdateAngle, deg/s (WeakenDecreaseUpdateAngleRate 0.5) */
#define ZK13_CEILING 70.0f         /* CheckCeilFloorRange */
#define ZK13_EXIT_DAMAGE 4         /* ExitHitDamage */
#define ZK13_GONE 2500.0f          /* port: an exited Zk13 is removed this far from where it rose */

/* Roll Angle (degrees) -> NowMoveVec (y, z) = (0,0,-1) turned about X. */
static void zk13_dir(float angle, float out[2]) {
    const float a = angle * 0.017453293f;
    out[0] = -sinf(a);
    out[1] = -cosf(a);
}

/* CalcRotation: the target direction's side of (0,-1,0) turned by the Angle sets the turn direction; on the line
   the turn rate decays by HomingSpecUpdateAngle / 1000 per tick. */
static void zk13_turn(Enemy *e, float ty, float tz, float dt) {
    const float a = e->angle * 0.017453293f, d = ty * -cosf(a) + tz * sinf(a);
    const float rate = ZK13_TURN * (e->weak ? 0.5f : 1.0f);
    if (d > 0.0f) e->move_speed = rate;
    else if (d < 0.0f) e->move_speed = -rate;
    else e->move_speed *= rate / 1000.0f;
    e->angle = fmodf(e->angle + e->move_speed * dt + 360.0f, 360.0f);
}

/* CheckExistPlayerLR against the stored PlayerLocation (-1 towards -Y). */
static int zk13_side(const Enemy *e) { return e->target_y < e->y ? -1 : e->target_y > e->y ? 1 : 0; }

static void update_zk13(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float h = INFO[ENEMY_ZK13].half_height;
    if (!e->settled) {
        const float ground = collide_down(g, lv, e->spawn_y, e->spawn_z + h, e->spawn_z - 3.0f * h);
        e->base_z = COLLIDE_HIT_GROUND(ground) ? ground : e->spawn_z - h;
        e->z = e->base_z - 2.0f * h;
        e->angle = 0.0f;
        e->move_speed = 0.0f;
        e->settled = 1;
    }
    const float rate = e->weak ? 0.3f : 1.0f;  /* WeakenDecreaseSpeedRate */
    switch (e->state) {
    case EST_IDLE:
        set_anim(s, e, EA_STAY);
        if (p->dead_time <= 0.0f && fabsf(p->y - e->y) < ZK13_SEARCH_Y &&
            fabsf(p->z + 64.0f - (e->base_z + ZK13_SEARCH_Z * 0.5f)) < ZK13_SEARCH_Z) {
            set_state(e, EST_APPEAR_UP);
            e->phase = 0;
        }
        break;
    case EST_APPEAR_UP: {
        set_anim(s, e, EA_MOVE);
        const float t = fminf(e->state_time / ZK13_APPEAR_TIME, 1.0f), from = e->base_z - 2.0f * h;
        e->z = from + (e->base_z + ZK13_APPEAR_HEIGHT - from) * (1.0f - (1.0f - t) * (1.0f - t));
        if (!e->phase && e->z + h > e->base_z) {  /* CheckSpawnAppearEffect: AppearTemplate + SeTable[0] */
            e->phase = 1;
            add_event(s, EEV_APPEAR, (int)(e - s->e), -1, e->y, e->base_z);
        }
        const int ceiling = e->phase && e->z >= e->base_z &&
                            COLLIDE_HIT_CEILING(collide_up(g, lv, e->y, e->z + h, e->z + h + ZK13_CEILING));
        if (t >= 1.0f || ceiling) set_state(e, EST_MOVE);
        break;
    }
    case EST_MOVE:
        set_anim(s, e, EA_MOVE);
        if (e->state_time >= (e->weak ? ZK13_WEAK_STAY_ATTACK : ZK13_STAY_ATTACK) - ZK13_SIGN_TIME) {
            set_state(e, EST_OMEN);
            add_event(s, EEV_ZK13_OPEN, (int)(e - s->e), -1, e->y, e->z);  /* OpenHeadLoopSe */
        }
        break;
    case EST_OMEN:
        set_anim(s, e, EA_OMEN);
        if (anim_done(s, e) && e->wait <= 0.0f) e->wait = ZK13_SIGN_TIME + 1e-4f;
        if (e->wait > 0.0f && (e->wait -= dt) <= 0.0f) {
            e->wait = 0.0f;
            e->target_y = p->y;  /* StateAttackSign.EndState: SetPlayerLocation, OldExistPlayerLR */
            e->attack_z = p->z + 64.0f;
            e->phase = zk13_side(e);
            set_state(e, EST_ATTACK);
            add_event(s, EEV_ZK13_TACKLE, (int)(e - s->e), -1, e->y, e->z);
        }
        break;
    case EST_ATTACK:
    case EST_RETURN: {
        set_anim(s, e, EA_ATTACK);
        if (e->state == EST_ATTACK) {
            const float ty = e->target_y - e->y, tz = e->attack_z - e->z, len = sqrtf(ty * ty + tz * tz);
            if (len > 1e-4f) zk13_turn(e, ty / len, tz / len, dt);
            const int side = zk13_side(e);
            if (side != e->phase) {  /* CheckExit -> CalcExitMoveVec: (0,0,1) turned by Roll 280 / 80 */
                float d[2];
                zk13_dir(e->angle, d);
                const float r = (d[0] < 0.0f ? 280.0f : 80.0f) * 0.017453293f;
                e->ay = sinf(r);
                e->az = cosf(r);
                set_state(e, EST_RETURN);
            }
        } else {
            zk13_turn(e, e->ay, e->az, dt);
        }
        float d[2];
        zk13_dir(e->angle, d);
        e->vy = approach(e->vy, d[0] * ZK13_SPEED * rate, ZK13_ACCEL * dt);
        e->vz = approach(e->vz, d[1] * ZK13_SPEED * rate, ZK13_ACCEL * dt);
        e->y += e->vy * dt;
        e->z += e->vz * dt;
        if (e->state == EST_RETURN && fabsf(e->y - e->spawn_y) + fabsf(e->z - e->base_z) > ZK13_GONE) {
            e->alive = 0;
            e->active = 0;
        }
        break;
    }
    case EST_DAMAGE:
        set_anim(s, e, EA_DAMAGE);
        if (e->state_time >= DAMAGE_STAY) set_state(e, e->resume);
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
}

/* MN9Zk14Pawn (Zk14_Ground): AdjustSet buries the cylinder, but DesiredRoll exposes the top of the mesh.
   Proximity -> StateOpen -> StateJump (spout, then Sleep .05 and FinishAnim before enabling world collision
   and pitching over) -> StateFall -> StateLand -> StateMoveAlert -> StateMove. It reverses at walls and
   rebounds only when landing after leaving a ledge (StateMovingFall -> StateMovingLand). */
#define ZK14_BOX_Y 900.0f
#define ZK14_BOX_Z 320.0f
#define ZK14_BOX_UP (GM17_ICE_BLOCKS * GM17_ICE_SPACING * 0.5f + 50.0f)
#define ZK14_JUMP 1850.0f
#define ZK14_JUMP_SIDE 150.0f
#define ZK14_FALL_ANIM_DELAY 0.05f
#define ZK14_ROLL 600.0f
#define ZK14_LAND_TIME 0.15f
#define ZK14_ALERT_TIME 0.2f
#define ZK14_ACCEL 800.0f
#define ZK14_SPEED 800.0f
#define ZK14_REBOUND 300.0f

/* A column can solidify around Zk14. Let it exit those already intersecting blocks, not bounce between their faces.
   Non-overlapping ice remains solid, including the top when Zk14 lands on a column from above. */
static int zk14_clear_ice(const Enemy *e, const CollisionGrid *g, float boxes[][4]) {
    float body[4];
    box(e, body);
    int n = 0;
    for (int i = 0; i < g->box_count; i++) {
        const float *b = g->boxes[i];
        if (i < g->pillar_ice_count && body[0] < b[2] && body[2] > b[0] && body[1] < b[3] && body[3] > b[1])
            continue;
        memcpy(boxes[n++], b, sizeof(boxes[0]));
    }
    return n;
}

static void update_zk14(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float h = INFO[ENEMY_ZK14].half_height;
    if (!e->settled) {
        const float ground = collide_down(g, lv, e->spawn_y, e->spawn_z + h, e->spawn_z - 3.0f * h);
        e->z = (COLLIDE_HIT_GROUND(ground) ? ground : e->spawn_z) - h;
        e->settled = 1;
    }
    CollisionGrid clear_grid;
    float clear_boxes[CRATE_MAX + CRATE_WALLS][4];
    if (g->pillar_ice_count && g->box_count <= CRATE_MAX + CRATE_WALLS) {
        const int count = zk14_clear_ice(e, g, clear_boxes);
        if (count != g->box_count) {
            clear_grid = *g;
            clear_grid.boxes = (const float (*)[4])clear_boxes;
            clear_grid.box_count = count;
            clear_grid.pillar_ice_count = 0;
            g = &clear_grid;
        }
    }
    const float speed = ZK14_SPEED * (e->weak ? 0.5f : 1.0f);
    switch (e->state) {
    case EST_IDLE:
        set_anim(s, e, EA_STAY);
        if (!e->weak && p->dead_time <= 0.0f && p->z + 64.0f >= e->z + h && fabsf(p->y - e->y) < ZK14_BOX_Y &&
            fabsf(p->z + 64.0f - (e->z + ZK14_BOX_UP)) < ZK14_BOX_Z)
            set_state(e, EST_OMEN);
        break;
    case EST_OMEN:
        set_anim(s, e, EA_OMEN);
        if (!e->weak && anim_done(s, e)) {
            e->facing = p->y >= e->y ? 1 : -1;
            e->vz = ZK14_JUMP;
            e->vy = ZK14_JUMP_SIDE * (float)e->facing;
            e->grounded = 0;
            set_state(e, EST_ZK14_JUMP);
            /* StateJump.Tick: CreateWaterPiller (WaterPillarUp) out of its hole */
            for (int k = 0; k < ENEMY_MAX_PILLARS; k++) {
                if (s->pillars[k].active) continue;
                s->pillars[k] = (EnemyPillar){1, e->y, e->z + h, 0.0f};
                add_event(s, EEV_ZK14_SPOUT, (int)(e - s->e), k, e->y, e->z + h);
                break;
            }
        }
        break;
    case EST_ZK14_JUMP:
        if (e->state_time >= ZK14_FALL_ANIM_DELAY) set_anim(s, e, EA_FALL);
        if (e->anim != EA_FALL || !anim_done(s, e)) {
            e->vz += GRAVITY * dt;
            e->y += e->vy * dt;
            e->z += e->vz * dt;
        } else {
            e->roll = approach(e->roll, 180.0f * (float)e->facing, ZK14_ROLL * dt);
            walker_physics(e, lv, g, dt);
        }
        if (e->vz <= 0.0f) set_state(e, EST_FALL);
        break;
    case EST_FALL:
        set_anim(s, e, EA_FALL);
        e->roll = approach(e->roll, 180.0f * (float)e->facing, ZK14_ROLL * dt);
        walker_physics(e, lv, g, dt);
        if (e->grounded) {
            e->roll = 180.0f * (float)e->facing;
            set_state(e, EST_DROP);
        }
        break;
    case EST_DROP:  /* StateLand */
        set_anim(s, e, EA_LAND);
        e->vy = 0.0f;
        walker_physics(e, lv, g, dt);
        if (e->state_time >= ZK14_LAND_TIME) set_state(e, EST_HERALD);
        break;
    case EST_HERALD:  /* StateMoveAlert */
        set_anim(s, e, EA_MOVE);
        walker_physics(e, lv, g, dt);
        if (e->state_time >= ZK14_ALERT_TIME) {
            e->facing = p->y >= e->y ? 1 : -1;
            set_state(e, EST_MOVE);
        }
        break;
    case EST_MOVE:
    case EST_DAMAGE:
        set_anim(s, e, e->state == EST_DAMAGE && e->state_time < 0.2f ? EA_DAMAGE : EA_MOVE);
        if (e->state == EST_DAMAGE && e->state_time >= 0.2f) set_state(e, EST_MOVE);
        if (wall_ahead(e, lv, g, e->z - h + 20.0f, e->z + h - 4.0f, 30.0f)) {
            e->facing = -e->facing;
            e->vy = -e->vy;
        }
        e->vy = approach(e->vy, speed * (float)e->facing, ZK14_ACCEL * dt);
        if (fabsf(e->vy) > speed) e->vy = copysignf(speed, e->vy);
        walker_physics(e, lv, g, dt);
        if (!e->grounded) set_state(e, EST_ZK14_MOVING_FALL);
        break;
    case EST_ZK14_MOVING_FALL:
    case EST_ZK14_MOVING_LAND:
        set_anim(s, e, EA_MOVE);
        walker_physics(e, lv, g, dt);
        if (e->grounded) {
            if (e->state == EST_ZK14_MOVING_FALL) {
                e->vz = ZK14_REBOUND;
                e->grounded = 0;
                set_state(e, EST_ZK14_MOVING_LAND);
            } else set_state(e, EST_MOVE);
        }
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
    e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
}

/* MN9Zk15Pawn (Zk15_Normal): drifts inside its MN9WaterVolume (GetWaterVolumeInfo: surface, bottom, left / right
   limits). StateStay StayTime[0] 0.9 s; with Beck in SearchBox (1100 x 800) SelectPattern (PatternRate 30/35/10/25):
   1 once at Beck, 2 twice at Beck, 3 twice straight up, 4 twice straight down (weakened: away from Beck), in one of
   8 directions (Check8WayEnemyToPlayer: the diagonals), MoveTime[0] 0.8 s at MoveAccele[0] 1000 up to
   MoveSpeedMax[0] 300, bouncing off the water's limits and walls; ShortStayTime 0.4 between repeats; CustomFriction
   9.5 brakes it in between. Its floc armour (MN9Zk15Armor) grows on each move. */
#define ZK15_STAY 0.9f
#define ZK15_SHORT_STAY 0.4f
#define ZK15_MOVE_TIME 0.8f
#define ZK15_ARMOR_LEVELS 5       /* MN9Zk15Armor EffectScaleList levels */
#define ZK15_ARMOR_SIZE 50.0f     /* DefaultArmorSize: collision radius / height per effect scale */
#define ZK15_ARMOR_DECLINE 0.2f   /* DeclineTime */
#define ZK15_ACCEL 1000.0f
#define ZK15_SPEED 300.0f
#define ZK15_FRICTION 9.5f
#define ZK15_SEARCH_Y 1100.0f
#define ZK15_SEARCH_Z 800.0f

static void update_zk15(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float h = INFO[ENEMY_ZK15].half_height, r = INFO[ENEMY_ZK15].radius;
    if (!e->settled) {
        /* RespawnInformation.BaseParent: the water volume it was placed in (else stay put). */
        e->area[0] = e->spawn_y - 600.0f, e->area[1] = e->spawn_z - 600.0f;
        e->area[2] = e->spawn_y + 600.0f, e->area[3] = e->spawn_z + 600.0f;
        for (uint32_t i = 0; i < lv->volume_count; i++) {
            const LevelVolume *v = &lv->volumes[i];
            if (v->type != VOLUME_WATER || e->spawn_y < v->box[0] || e->spawn_y > v->box[2] ||
                e->spawn_z < v->box[1] || e->spawn_z > v->box[3]) continue;
            memcpy(e->area, v->box, sizeof(e->area));
            break;
        }
        e->settled = 1;
        e->shots = 0;
    }
    const float y0 = e->area[0] + r, z0 = e->area[1] + h, y1 = e->area[2] - r, z1 = e->area[3] - h;
    switch (e->state) {
    case EST_IDLE:
    case EST_DAMAGE:
        set_anim(s, e, e->state == EST_DAMAGE ? EA_DAMAGE : EA_STAY);
        if (e->state == EST_DAMAGE) {
            if (anim_done(s, e)) set_state(e, EST_IDLE);
            break;
        }
        if (e->state_time >= (e->shots > 0 ? ZK15_SHORT_STAY : ZK15_STAY)) {
            const int sees = p->dead_time <= 0.0f && fabsf(p->y - e->y) < ZK15_SEARCH_Y &&
                             fabsf(p->z + 64.0f - e->z) < ZK15_SEARCH_Z;
            if (e->shots <= 0) {
                if (!sees) {
                    e->state_time = 0.0f;
                    break;
                }
                /* SelectPattern */
                s->rng = s->rng * 1103515245u + 12345u;
                const int lots = (int)((s->rng >> 16) % 100u);
                e->phase = e->weak ? 5 : lots < 30 ? 1 : lots < 65 ? 2 : lots < 75 ? 3 : 4;
                e->shots = e->phase == 1 || e->phase == 5 ? 1 : 2;
            }
            /* SetMoveDirection: 8 ways, the diagonals towards (or away from) Beck */
            float dy = p->y - e->y >= 0.0f ? 1.0f : -1.0f, dz = p->z + 64.0f - e->z >= 0.0f ? 1.0f : -1.0f;
            if (e->phase == 5) dy = -dy, dz = -dz;
            if (e->phase == 3) dy = 0.0f, dz = 1.0f;
            if (e->phase == 4) dy = 0.0f, dz = -1.0f;
            const float n = 1.0f / sqrtf(dy * dy + dz * dz);
            e->ay = dy * n;
            e->az = dz * n;
            set_state(e, EST_MOVE);
            /* StateMove.BeginState: the floc armour grows a level (Armor.StartEffect, ZK15_floc_grow) */
            if (!e->weak && e->armor < ZK15_ARMOR_LEVELS) {
                e->armor++;
                add_event(s, EEV_ZK15_GROW, (int)(e - s->e), -1, e->y, e->z);
            }
        }
        break;
    case EST_MOVE:
        set_anim(s, e, EA_MOVE);
        /* IsWaterSurface / IsWall: reflect off the limits 100 ahead */
        if ((e->ay > 0.0f && e->y + e->ay * 100.0f > y1) || (e->ay < 0.0f && e->y + e->ay * 100.0f < y0)) {
            e->ay = -e->ay;
            e->vy = -e->vy;
        }
        if ((e->az > 0.0f && e->z + e->az * 100.0f > z1) || (e->az < 0.0f && e->z + e->az * 100.0f < z0)) {
            e->az = -e->az;
            e->vz = -e->vz;
        }
        e->vy += e->ay * ZK15_ACCEL * dt;
        e->vz += e->az * ZK15_ACCEL * dt;
        {
            const float v = sqrtf(e->vy * e->vy + e->vz * e->vz), max = ZK15_SPEED * (e->weak ? 0.5f : 1.0f);
            if (v > max) e->vy *= max / v, e->vz *= max / v;
        }
        if (e->state_time >= ZK15_MOVE_TIME) {
            e->shots--;
            set_state(e, EST_IDLE);
        }
        break;
    default:
        set_state(e, EST_IDLE);
        break;
    }
    /* EffectScaleList: level n is 1 + (n - 1) / 2; it grows over the move, declines in DeclineTime */
    const float scale = e->armor > 0 ? 1.0f + 0.5f * (float)(e->armor - 1) : 0.0f;
    e->armor_scale = approach(e->armor_scale, scale,
                              (e->armor_scale < scale ? 0.5f / ZK15_MOVE_TIME : 0.5f / ZK15_ARMOR_DECLINE) * dt);
    if (e->state != EST_MOVE) {
        const float k = fmaxf(0.0f, 1.0f - ZK15_FRICTION * dt);
        e->vy *= k;
        e->vz *= k;
    }
    const float old_y = e->y, old_z = e->z;
    fly_move(e, lv, g, 0.0f, dt);
    if (e->state == EST_MOVE && e->vy == 0.0f && e->ay != 0.0f && e->y == old_y) e->ay = -e->ay;
    if (e->state == EST_MOVE && e->vz == 0.0f && e->az != 0.0f && e->z == old_z) e->az = -e->az;
    e->y = fminf(fmaxf(e->y, y0), y1 > y0 ? y1 : y0);
    e->z = fminf(fmaxf(e->z, z0), z1 > z0 ? z1 : z0);
    e->facing = p->y >= e->y ? 1 : -1;
    turn_body(e, 8.0f, dt);
}

/* MN9Bs16ParentPawn / MN9Bs16ChildPawn, the Water Works mid-boss pair at both ends of a room (variant bit 0: the
   Parent). StateAppearFalling (AppearFallingTime onto the floor) -> StateAppearUppear (entry2) -> StateAppearEnd:
   the Parent's CreateBall puts an MN9Shell_Bs16BallGenerator halfway to its partner, StayTime later the puck flies
   and NoticeStartRally sends both into StateMove. StateMove: CalcMoveDirection heads up or down towards the puck's
   height (MoveSpeed 800, AccelRateMove 3600) between the floor and CeilLocationZ; CheckDoSmash (the puck inside
   SearchBox 280 x 160 around it) -> StateSmash (Swing01, SmashType Rand(2): upper or lower) -> StateSmashReturn
   (Swing02). StartWeaken halves move speed; the Damage animation is the nonlethal resorption reaction. */
#define BS16_FALL_TIME 0.75f      /* AppearFallingTime */
#define BS16_SPEED 800.0f         /* MoveSpeed */
#define BS16_ACCEL 3600.0f        /* AccelRateMove */
#define BS16_SEARCH_Y 280.0f      /* SearchBox */
#define BS16_SEARCH_Z 160.0f
#define BS16_GENERATE 1.3f        /* MN9Shell_Bs16BallGenerator StayTime */
#define BS16_HEAL 8               /* all four room archetypes' HealWeakenValue */
#define BS16_HEAL_FIRST 3.0f      /* MN9BossPawn.HealWeakenDamageFirstTime */
#define BS16_HEAL_INTERVAL 1.0f   /* HealWeakenDamageTime */
#define BS16_NEUTRAL_HOLD 0.5f    /* StateMove: neutral Stay before opening the selected claw */
#define BS16_FORCE_SMASH 0.2f     /* ForceSmashStayTime */
#define BS16_PUCK_RADIUS 25.0f    /* MN9Shell_Bs16Ball.CollisionCylinder */
#define BS16_FIRST_CHARGE 25.0f   /* MN9Bs16BasePawn.PostBeginPlay */
#define BS16_CHARGE_REFLECTIONS 10  /* ReturnDefaltSpeedHitWallNum */
#define BS16_MIN_DIR_Y 0.3f       /* MinMoveDirectionY */
#define BS16_CHARGE_SPEED 1400.0f /* MoveSpeedCharge */
#define BS16_WEAK_SPEED_RATE 0.5f /* WeakenDelayRate */
#define BS16_LOWER_RATE 0.75f     /* ball's MoveSpeedFallingRate for a weakened hitter */
#define BS16_ALLOW_TIME 15.0f     /* NotifyAllowChargeTime */
#define BS16_CHARGE_TIME 5.0f     /* DurationChargeTime */
#define BS16_COOL_TIME 10.0f      /* DurationCoolTime */

static int bs16_puck(const Enemies *s) {
    for (int i = 0; i < ENEMY_MAX_BULLETS; i++)
        if (s->bullets[i].active && s->bullets[i].bounce) return i;
    return -1;
}

static Enemy *bs16_partner(Enemies *s, const Enemy *e) {
    for (int i = 0; i < s->count; i++)
        if (&s->e[i] != e && s->e[i].alive && s->e[i].state != EST_BS16_DYING && enemy_is_bs16(s->e[i].type))
            return &s->e[i];
    return NULL;
}

static void bs16_launch(EnemyBullet *b, float dy, float dz, float speed) {
    float n = hypotf(dy, dz);
    if (n < 1e-3f) dy = 1.0f, dz = 0.0f;
    else dy /= n, dz /= n;
    if (fabsf(dy) < BS16_MIN_DIR_Y) {  /* MN9Shell_Bs16Ball.Tick: give near-vertical shots a horizontal bias */
        dy += dy < 0.0f ? -1.0f : 1.0f;
        n = hypotf(dy, dz);
        dy /= n;
        dz /= n;
    }
    b->vy = dy * speed;
    b->vz = dz * speed;
    b->speed = speed;
    b->dir = b->vy < 0.0f ? -1 : 1;
}

/* ReflectionUp / ReflectionDown: only a charged return above Normal targets the player. */
static void bs16_smash(Enemies *s, Enemy *e, EnemyBullet *b, const Player *p) {
    if (!e->bs16_allow_smash || e->state != EST_ATTACK) return;
    const int charged = e->charge > 0.0f;
    float dy, dz;
    if (charged && s->bs16_aimed_charge) {
        dy = p->y - b->pos[1];
        dz = p->z + 64.0f - b->pos[2];
    } else {
        s->rng = s->rng * 1103515245u + 12345u;
        dy = (float)e->facing;
        dz = 0.5f * (1 + ((s->rng >> 16) & 0x7fffu) % 3u) * (e->phase ? -1.0f : 1.0f);
    }
    bs16_impact(s, EEV_BS16_SMASH, (int)(e - s->e), b, b->vy, b->vz, charged);
    bs16_launch(b, dy, dz, (charged ? BS16_CHARGE_SPEED : BS16_PUCK_SPEED) * (e->weak ? BS16_LOWER_RATE : 1.0f));
    b->damage = charged ? BS16_CHARGE_DAMAGE : BS16_PUCK_DAMAGE;
    b->bs16_charge_reflections = charged ? BS16_CHARGE_REFLECTIONS : 0;
    e->bs16_allow_smash = 0;
    e->bs16_smash_attempted = 1;  /* A contact hit already completed this swing's scheduled smash. */
}

static void bs16_end_charge(Enemy *e, Enemy *partner) {
    if (!partner || e->charge <= 0.0f) return;
    e->charge = 0.0f;
    e->cool = partner->cool = BS16_COOL_TIME;
}

static void bs16_generate(Enemies *s, Enemy *e) {
    const int event = s->event_count;
    const int k = fire_vec(s, e, (e->spawn_y + e->area[3]) * 0.5f, e->spawn_z, BS16_PUCK_SPEED, 0, 1e9f, 0, 0);
    if (k < 0) return;
    EnemyBullet *b = &s->bullets[k];
    b->bounce = 1;
    b->ceiling = e->area[2];
    b->radius = BS16_PUCK_RADIUS;
    b->damage = BS16_PUCK_DAMAGE;
    b->fx_kind = BULLET_FX_BS16;
    b->delay = BS16_GENERATE;
    if (s->event_count > event) s->events[event].type = EEV_BS16_GENERATE;
}

static void bs16_track(Enemy *e, const EnemyBullet *b, float dt) {
    float target = 0.0f;
    if (b) target = b->pos[2] > e->z + 8.0f ? BS16_SPEED : b->pos[2] < e->z - 8.0f ? -BS16_SPEED : 0.0f;
    if (e->weak) target *= BS16_WEAK_SPEED_RATE;
    e->vz = approach(e->vz, target, BS16_ACCEL * dt);
}

static void bs16_recover(Enemies *s, Enemy *e, float dt) {
    if (!e->weak) return;
    e->bs16_heal -= dt;
    while (e->bs16_heal <= 1e-5f) {
        e->bs16_pending -= BS16_HEAL;
        if (e->bs16_pending <= 0) {
            e->bs16_pending = e->weak = 0;
            e->bs16_heal = 0.0f;
            add_event(s, EEV_RECOVER, (int)(e - s->e), -1, e->y, e->z);
            break;
        }
        e->bs16_heal += BS16_HEAL_INTERVAL;
    }
}

unsigned enemy_bs16_jet_mask(const Enemy *e) {
    if (!e->alive || !enemy_is_bs16(e->type)) return 0;
    unsigned mask = e->bs16_center_jet ? BS16_JET_CENTER : 0u;
    if (e->state == EST_ATTACK || e->state == EST_RETURN) {
        const int lower = (e->phase != 0) != (e->state == EST_RETURN);
        mask |= lower ? BS16_JET_LOWER : BS16_JET_UPPER;
    }
    return mask;
}

static void update_bs16(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    if (e->state == EST_BS16_DYING) {
        if (e->state_time + 1e-5f >= .3f) {
            add_event(s, EEV_BS16_DIE, (int)(e - s->e), -1, e->y, e->z);
            e->alive = 0;
        }
        return;
    }
    const float h = INFO[e->type].half_height;
    if (!e->settled) {
        const float ground = collide_down(g, lv, e->spawn_y, e->spawn_z, e->spawn_z - 3000.0f);
        e->area[0] = (COLLIDE_HIT_GROUND(ground) ? ground : e->spawn_z - 800.0f) + h;
        if (e->area[1] < e->area[0]) e->area[1] = e->area[0];
        e->base_z = e->z;
        e->facing = e->area[3] >= e->y ? 1 : -1;
        e->yaw = e->facing > 0 ? 0.0f : 3.14159265f;
        e->settled = 1;
        set_state(e, EST_FALL);
    }
    const int puck = bs16_puck(s);
    EnemyBullet *b = puck >= 0 && s->bullets[puck].delay <= 0.0f ? &s->bullets[puck] : NULL;
    Enemy *partner = bs16_partner(s, e);
    if (e->cooldown < BS16_FIRST_CHARGE) {
        e->cooldown += dt;
        if (e->cooldown + 1e-4f >= BS16_FIRST_CHARGE) e->cooldown = BS16_FIRST_CHARGE, e->allow_charge = 1;
    }
    e->cool = fmaxf(0.0f, e->cool - dt);
    if (partner && e->charge > dt) e->charge -= dt;
    else bs16_end_charge(e, partner);
    if (b && e->state != EST_FALL && e->state != EST_APPEAR_UP && e->state != EST_APPEAR_END &&
        (e->allow_charge || !partner)) {
        e->allow_charge = 0;
        if (!partner) e->charge = 1e9f;
        else if (e->charge <= 0.0f && !e->weak && e->cool <= 0.0f) e->charge = BS16_CHARGE_TIME;
    }
    const int charging = e->charge > 0.0f;
    const int in_search_box = b && fabsf(b->pos[1] - e->y) <= BS16_SEARCH_Y && fabsf(b->pos[2] - e->z) <= BS16_SEARCH_Z;
    /* The port sweeps against the body every tick, unlike retail's HitTouch event. Leaving SearchBox
       alone isn't a new contact: the puck can still overlap the taller body under the ceiling. */
    if (!e->bs16_allow_smash && !in_search_box && (!b || !bs16_puck_touches(e, b->pos, b->pos, b->radius)))
        e->bs16_allow_smash = 1;
    switch (e->state) {
    case EST_FALL: {
        set_anim(s, e, EA_FALL);
        const float t = fminf(e->state_time / BS16_FALL_TIME, 1.0f);
        e->z = e->base_z + (e->area[0] - e->base_z) * t * t;
        if (t >= 1.0f) {
            set_state(e, EST_APPEAR_UP);
            /* StateAppearUppear activates BoostEffect[0]; the smash states only toggle the side jets. */
            e->bs16_center_jet = 1;
        }
        break;
    }
    case EST_APPEAR_UP:
        set_anim(s, e, EA_LAND);
        if ((e->variant & 1) && partner && puck < 0) bs16_generate(s, e);
        if (anim_done(s, e)) set_state(e, EST_APPEAR_END);
        break;
    case EST_APPEAR_END:
        set_anim(s, e, EA_STAY);
        if ((e->variant & 1) && puck < 0) bs16_generate(s, e);  /* retry if no slot was available during the rise */
        if (b) set_state(e, EST_MOVE);  /* NoticeStartRally */
        break;
    case EST_MOVE: {
        const int ready = charging ? (e->phase ? EA_BACK_START : EA_BACK) : e->phase ? EA_OMEN : EA_HERALD;
        const int before = (charging ? EA_BS16_CHARGE_BEFORE_UPPER : EA_BS16_BEFORE_UPPER) + e->phase;
        if (e->state_time + 1e-5f < BS16_NEUTRAL_HOLD) set_anim(s, e, EA_STAY);
        else if (e->anim != ready) {
            if (s->clips[e->type][before] < 0 || (e->anim == before && anim_done(s, e))) set_anim(s, e, ready);
            else set_anim(s, e, before);
        }
        /* The neutral/Before animations don't block a swing when the puck enters SearchBox. */
        bs16_track(e, b, dt);
        if (in_search_box && e->bs16_allow_smash) {
            set_state(e, EST_ATTACK);
            e->bs16_smash_attempted = 0;
            e->vz = 0.0f;
            add_event(s, EEV_BS16_SWING, (int)(e - s->e), -1, e->y, e->z);
        }
        break;
    }
    case EST_ATTACK:
        set_anim(s, e, charging ? (e->phase ? EA_MOVE_START : EA_BRAKE) : e->phase ? EA_DROP_OMEN : EA_ATTACK);
        if (e->state_time + 1e-5f >= BS16_FORCE_SMASH) {
            if (!e->bs16_smash_attempted) {
                e->bs16_smash_attempted = 1;
                if (b) bs16_smash(s, e, b, p);
            }
            if (anim_done(s, e)) set_state(e, EST_RETURN);
        }
        break;
    case EST_RETURN:
        set_anim(s, e, charging ? (e->phase ? EA_BACK_STOP : EA_DEFENSE) : e->phase ? EA_DROP : EA_WILD);
        bs16_track(e, b, dt);
        if (anim_done(s, e)) {
            s->rng = s->rng * 1103515245u + 12345u;  /* SetSmashType: Rand(2) */
            e->phase = (int)((s->rng >> 16) & 1u);
            set_state(e, EST_MOVE);
        }
        break;
    case EST_DAMAGE:  /* NotifyResorption: one Damage clip, then back to the rally */
        set_anim(s, e, EA_DAMAGE);
        if (anim_done(s, e)) set_state(e, EST_MOVE);
        break;
    default:
        set_state(e, EST_MOVE);
        break;
    }
    if (e->state != EST_FALL) {
        e->z += e->vz * dt;
        if (e->z < e->area[0]) e->z = e->area[0], e->vz = fmaxf(e->vz, 0.0f);
        if (e->z > e->area[1]) e->z = e->area[1], e->vz = fminf(e->vz, 0.0f);
    }
}

/* MN9Bs02MiddleBossPawn (Bs02_BattleMiddleBoss), Cryosphere looking in on the second Bs16 fight: dropped at Note_2,
   StateFall -> StateLandAndStay; once Kismet sets bStory (Delay_1 4.5 s) StateShot loops FrozenShotHerald, Sleep(1),
   ShootBullet (Bs02_FrozenShotMiddleStay), FrozenShotReturn, WaitShotIntervalNormal 10 s;
   bStory2 (the fight won) -> StateStayAndJump (0.3 s, JumpHeight 3000) and gone.
   Never hit (DamageHitInfo None). phase 1 = bStory2. */
#define BS02C_STORY 4.5f        /* Delay_1: bStory */
#define BS02C_INTERVAL 10.0f    /* WaitShotIntervalNormal */
#define BS02C_SHOT_SPEED 380.0f /* BulletDistTargetY */

static void bs02_cameo_fire(Enemies *s, Enemy *e) {
    float at[3] = {s->plane_x, e->y + e->facing * 50.0f, e->z + 16.0f};
    enemy_socket(s, e, e->facing > 0 ? "Fire_LEX" : "Fire_REX", at);
    const int k = fire_vec(s, e, at[1], at[2], e->facing * BS02C_SHOT_SPEED, 0, 0, 0, 0);
    if (k < 0) return;
    EnemyBullet *b = &s->bullets[k];
    b->fx_kind = BULLET_FX_BS02;
    b->freeze = PLAYER_FREEZE_TIME;
    b->radius = 30.0f;
    b->damage = 2;
    b->gravity = -GRAVITY;
    b->bs02_fall_delay = .1f;
    /* TypeMiddleStay clears bCollideWorld long enough for the shell to pass through the perch. */
    b->bs02_world_delay = .4f;
    b->ceiling = e->area[0];
    b->bs02_floor = -1e30f;
    b->limit[0] = -1e30f;
    b->limit[1] = 1e30f;
}

static void update_bs02(Enemies *s, Enemy *e, const Player *p, const Level *lv, const CollisionGrid *g, float dt) {
    const float h = INFO[ENEMY_BS02].half_height;
    e->cooldown += dt;
    if (e->phase == 1 && e->state != EST_BACK) set_state(e, EST_BACK);
    const float herald = character_clip_length(s->models[e->type], s->clips[e->type][EA_OMEN]);
    if ((e->state == EST_MOVE || (e->state == EST_OMEN && e->state_time < herald)) && p->y != e->y) {
        const int side = p->y > e->y ? 1 : -1;
        if (side != e->facing) e->facing = side;
    }
    switch (e->state) {
    case EST_IDLE:
        set_state(e, EST_FALL);
        e->vz = 0.0f;
        break;
    case EST_FALL: {
        set_anim(s, e, EA_FALL);
        e->vz = fmaxf(e->vz + GRAVITY * dt, -MAX_FALL);
        const float floor = collide_down(g, lv, e->y, e->z - h, e->z - h + e->vz * dt - 1.0f);
        if (COLLIDE_HIT_GROUND(floor)) {
            e->z = floor + h;
            e->vz = 0.0f;
            set_state(e, EST_APPEAR_END);
            add_event(s, EEV_BS02_LAND, (int)(e - s->e), -1, e->y, floor);
        } else e->z += e->vz * dt;
        if (e->z < lv->bottom_z) e->alive = 0;
        break;
    }
    case EST_APPEAR_END:  /* StateLandAndStay: landing, Sleep(0.2) */
        set_anim(s, e, EA_LAND);
        if (e->state_time >= 0.2f) set_state(e, EST_MOVE);
        break;
    case EST_MOVE:
        set_anim(s, e, EA_STAY);
        if (e->cooldown >= BS02C_STORY && e->state_time >= e->wait) set_state(e, EST_OMEN);
        break;
    case EST_OMEN:  /* FinishAnim(FrozenShotHerald), Sleep(1) */
        set_anim(s, e, EA_OMEN);
        if (e->state_time >= herald + 1.0f) {
            bs02_cameo_fire(s, e);
            set_state(e, EST_ATTACK);
        }
        break;
    case EST_ATTACK:  /* FinishAnim(FrozenShot), Sleep(0.2) */
        set_anim(s, e, EA_ATTACK);
        if (e->state_time >= character_clip_length(s->models[e->type], e->to.clip) + 0.2f) set_state(e, EST_RETURN);
        break;
    case EST_RETURN:
        set_anim(s, e, EA_RETURN);
        if (anim_done(s, e)) {
            e->wait = BS02C_INTERVAL;
            set_state(e, EST_MOVE);
        }
        break;
    case EST_BACK:  /* StateStayAndJump */
        set_anim(s, e, e->state_time < 0.3f ? EA_STAY : EA_WILD);
        if (e->state_time >= 0.3f) {
            if (e->vz <= 0.0f) add_event(s, EEV_BS02_JUMP, (int)(e - s->e), -1, e->y, e->z);
            e->vz = 3000.0f;
            e->z += e->vz * dt;
        }
        if (e->state_time >= 0.8f) e->alive = 0;
        break;
    default:
        set_state(e, EST_MOVE);
        break;
    }
    turn_body(e, 12.0f, dt);
}

static void zk26_state(Enemies *enemies, Enemy *enemy, int state, int animation) {
    set_state(enemy, state);
    restart_anim(enemies, enemy, animation);
    enemy->move_speed = 0;
    if (state == EST_IDLE) enemy->attack_collision = 0;
    if (state == EST_OMEN) enemy->attack_collision = 1;
    const int event = state == EST_DROP ? EEV_ZK26_SEPARATE : state == EST_ATTACK ? EEV_ZK26_READY :
                      state == EST_BACK_STOP ? EEV_ZK26_COMBINE : -1;
    if (event >= 0) add_event(enemies, event, (int)(enemy - enemies->e), -1, enemy->y, enemy->z);
}

static int zk26_round(Enemy *enemy, const Level *level, const CollisionGrid *grid, float speed, float dt) {
    const int horizontal = enemy->variant & 1;
    const float base = horizontal ? enemy->base_y : enemy->base_z;
    const float length = enemy->param[0] > 0 ? enemy->param[0] : 400;
    const float lower = base - (enemy->variant & 2 ? length : 0);
    const float upper = lower + length;
    const float position = horizontal ? enemy->y : enemy->z;
    enemy->move_speed = approach(enemy->move_speed, speed, 10000 * dt);
    float bounds[4];
    box(enemy, bounds);
    const float reach = 0.5f * (horizontal ? bounds[2] - bounds[0] : bounds[3] - bounds[1]);
    const float from[3] = {0, 0.5f * (bounds[0] + bounds[2]), 0.5f * (bounds[1] + bounds[3])};
    float step = enemy->move_speed * dt;
    const float clearance = beam_limit(level, grid, from, horizontal ? enemy->facing : 0,
                                       horizontal ? 0 : enemy->facing, step + reach);
    const int blocked = clearance < step + reach;
    step = fminf(step, fmaxf(0, clearance - reach));
    const float target = fminf(upper, fmaxf(lower, position + enemy->facing * step));
    if (horizontal) enemy->y = target;
    else enemy->z = target;
    if (blocked || (enemy->facing > 0 ? target >= upper : target <= lower)) {
        enemy->facing = -enemy->facing;
        return 1;
    }
    return 0;
}

static void update_zk26_child(Enemies *enemies, Enemy *child);

static void update_zk26(Enemies *enemies, Enemy *enemy, Player *player, const Level *level,
                         const CollisionGrid *grid, float dt) {
    if (enemy->satellites[0] < 0) {
        const int slot = enemies_spawn(enemies, ENEMY_ZK26DIV, enemy->y, enemy->z, -1, 0);
        if (slot >= 0) {
            Enemy *child = &enemies->e[slot];
            enemy->satellites[0] = slot;
            child->carry = (int)(enemy - enemies->e);
            child->appear = child->announce = 0;
            child->variant = enemy->variant;
        }
    }
    enemy->cool = fmaxf(0, enemy->cool - dt);
    enemy->roll = fmodf(enemy->roll + 400 * dt, 360);
    enemy->laser_length = 0;
    if (enemy_weakened(enemy)) {
        if (enemy->state == EST_DAMAGE && !anim_done(enemies, enemy)) return;
        if (enemy->state != EST_WEAK) set_state(enemy, EST_WEAK);
        set_anim(enemies, enemy, EA_WEAK);
        return;
    }
    const int horizontal = enemy->variant & 1;
    switch (enemy->state) {
    case EST_IDLE:
        set_anim(enemies, enemy, EA_STAY);
        if (!enemy->start_move && (player->dead_time > 0 || player->hidden ||
            fabsf(player->y - enemy->y) > (horizontal ? 400 : 300) || fabsf(player->z + 64 - enemy->z) > 300)) break;
        enemy->start_move = 1;
        if (zk26_round(enemy, level, grid, 300, dt)) {
            enemy->phase = 1;
            zk26_state(enemies, enemy, EST_TURN, EA_TURN);
        }
        break;
    case EST_TURN:
        enemy->angle = approach(enemy->angle, enemy->phase ? -90 : 0, 200 * dt);
        if (enemy->angle == (enemy->phase ? -90 : 0)) {
            if (enemy->phase) zk26_state(enemies, enemy, EST_OMEN, EA_STAY);
            else {
                enemy->start_move = 0;
                zk26_state(enemies, enemy, EST_IDLE, EA_STAY);
            }
        }
        break;
    case EST_OMEN:
        if (enemy->state_time >= 0.4f) set_anim(enemies, enemy, EA_OMEN);
        if (enemy->state_time >= 0.4f + 0.1666667f) zk26_state(enemies, enemy, EST_DROP, EA_ATTACK);
        break;
    case EST_DROP: {
        const float maximum = enemy->param[1] > 0 ? enemy->param[1] : 330;
        float step = fminf(maximum - enemy->charge, 1200 * dt);
        const float direction = enemy->attack_ready ? -1 : 1;
        const float from[3] = {0, enemy->y + (!horizontal && !enemy->attack_ready ? enemy->charge : 0),
                              enemy->z + (horizontal && !enemy->attack_ready ? enemy->charge : 0)};
        const float clearance = beam_limit(level, grid, from, horizontal ? 0 : direction,
                                           horizontal ? direction : 0, step + 55);
        const int blocked = clearance < step + 55;
        step = fminf(step, fmaxf(0, clearance - 55));
        enemy->charge += step;
        if (enemy->attack_ready) {
            if (horizontal) enemy->z -= step;
            else enemy->y -= step;
        }
        if (blocked || enemy->charge >= maximum) {
            enemy->attack_ready = !enemy->attack_ready;
            zk26_state(enemies, enemy, EST_ATTACK, EA_ATTACK);
        }
        break;
    }
    case EST_ATTACK:
        if (zk26_round(enemy, level, grid, 700, dt)) zk26_state(enemies, enemy, EST_RETURN, EA_ATTACK);
        break;
    case EST_RETURN:
        if (enemy->state_time >= 0.2f) {
            set_anim(enemies, enemy, EA_RETURN);
            const float step = fminf(enemy->charge, 1200 * dt);
            enemy->charge -= step;
            if (enemy->attack_ready) {
                if (horizontal) enemy->z += step;
                else enemy->y += step;
            }
            if (enemy->charge <= 0) zk26_state(enemies, enemy, EST_BACK_STOP, EA_BACK_STOP);
        }
        break;
    case EST_BACK_STOP:
        if (enemy->state_time >= 0.2166667f + 0.2f) {
            enemy->phase = 0;
            zk26_state(enemies, enemy, EST_TURN, EA_TURN);
        }
        break;
    case EST_DAMAGE:
        if (anim_done(enemies, enemy)) zk26_state(enemies, enemy, EST_IDLE, EA_STAY);
        break;
    default:
        break;
    }
    if (enemy->satellites[0] >= 0) {
        Enemy *child = &enemies->e[enemy->satellites[0]];
        update_zk26_child(enemies, child);
        if (enemy->charge > 0 && (enemy->state == EST_DROP || enemy->state == EST_ATTACK || enemy->state == EST_RETURN)) {
            enemy_socket(enemies, enemy, "Fire", enemy->laser_from);
            enemy_socket(enemies, child, "Fire", enemy->laser_to);
            const float dy = enemy->laser_to[1] - enemy->laser_from[1], dz = enemy->laser_to[2] - enemy->laser_from[2];
            enemy->laser_length = sqrtf(dy * dy + dz * dz);
            float bounds[4];
            player_box(player, bounds);
            if (!player->hidden && player->dead_time <= 0 && beam_touches(enemy->laser_from, enemy->laser_to, bounds, 20))
                player_hurt_combat(player, 2, enemy->y);
        }
    }
}

static void update_zk26_child(Enemies *enemies, Enemy *child) {
    if (child->carry < 0 || child->carry >= enemies->count || !enemies->e[child->carry].alive) {
        child->alive = child->active = 0;
        return;
    }
    Enemy *parent = &enemies->e[child->carry];
    if (child->freeze > parent->freeze) {
        parent->freeze = child->freeze;
        parent->freeze_tick = child->freeze_tick;
    }
    child->freeze = 0;
    child->y = parent->y + (parent->variant & 1 ? 0 : parent->charge);
    child->z = parent->z + (parent->variant & 1 ? parent->charge : 0);
    child->yaw = parent->yaw + 3.14159265f;
    child->angle = parent->angle;
    child->roll = -parent->roll;
    child->health = parent->health;
    child->weak = parent->weak;
    child->weak_time = parent->weak_time;
    child->from = parent->from;
    child->to = parent->to;
    child->blend = parent->blend;
    child->anim = parent->anim;
    child->state = parent->state;
    child->attack_collision = parent->attack_collision;
}

static void zk27_attach(Enemies *enemies, Enemy *owner, Enemy *shield) {
    float position[3] = {enemies->plane_x, owner->y, owner->z - 16};
    enemy_socket(enemies, owner, shield->type == ENEMY_ZK27L ? "L_weapon" : "R_weapon", position);
    shield->x = position[0] - enemies->plane_x;
    shield->y = position[1];
    shield->z = position[2];
    shield->yaw = 0;
}

static void zk27_create_shields(Enemies *enemies, Enemy *owner) {
    for (int side = 0; side < 2; side++) {
        if (owner->satellites[side] >= 0) continue;
        const int slot = enemies_spawn(enemies, side ? ENEMY_ZK27R : ENEMY_ZK27L, owner->y, owner->z, 1, 0);
        if (slot < 0) continue;
        Enemy *shield = &enemies->e[slot];
        owner->satellites[side] = slot;
        shield->carry = (int)(owner - enemies->e);
        shield->appear = 0;
        shield->announce = 0;
        zk27_attach(enemies, owner, shield);
    }
}

static void zk27_target(const Enemy *enemy, int point, float target[2]) {
    static const float triangle[3][2] = {{0, -1.73205f / 3}, {-0.5f, 1.73205f / 6}, {0.5f, 1.73205f / 6}};
    target[0] = enemy->base_y + (enemy->dont_move ? 0 : 200 * triangle[point][0]);
    target[1] = enemy->base_z + 16 + (enemy->dont_move ? 0 : 200 * triangle[point][1]);
}

static int zk27_search(const Enemy *enemy, const Player *player) {
    return player->dead_time <= 0 && !player->hidden && fabsf(player->y - enemy->y) < 1200 &&
           fabsf(player->z + 64 - (enemy->z - 16)) < 550;
}

static void update_zk27(Enemies *enemies, Enemy *enemy, const Player *player, float dt) {
    zk27_create_shields(enemies, enemy);
    if (enemy->state == EST_HERALD || enemy->state == EST_OMEN || enemy->state == EST_ATTACK || enemy->state == EST_BACK)
        enemy->roll = fmodf(enemy->roll + 400 * dt * (enemy_weakened(enemy) || enemy->freeze > 0 ? 0.6f : 1), 360);
    enemy->vy = enemy->vz = 0;
    switch (enemy->state) {
    case EST_IDLE:
        set_anim(enemies, enemy, EA_STAY);
        if (enemy->start_move || zk27_search(enemy, player)) {
            enemy->start_move = 1;
            set_state(enemy, EST_MOVE);
            add_event(enemies, EEV_ZK27_MOVE, (int)(enemy - enemies->e), -1, enemy->y, enemy->z);
        }
        break;
    case EST_MOVE: {
        float target[2];
        zk27_target(enemy, enemy->shots, target);
        const float dy = target[0] - enemy->y, dz = target[1] - enemy->z;
        const float distance = sqrtf(dy * dy + dz * dz);
        const float step = 800 * (enemy_weakened(enemy) ? 0.6f : 1) * dt;
        if (distance <= step) {
            enemy->y = target[0];
            enemy->z = target[1];
            enemy->shots = (enemy->shots + 1) % 3;
            set_state(enemy, EST_BRAKE);
            restart_anim(enemies, enemy, EA_BRAKE);
        } else if (distance > 0) {
            enemy->y += dy * step / distance;
            enemy->z += dz * step / distance;
        }
        break;
    }
    case EST_BRAKE:
        if (anim_done(enemies, enemy)) {
            set_state(enemy, EST_HERALD);
            restart_anim(enemies, enemy, EA_HERALD);
        }
        break;
    case EST_HERALD: {
        const float dy = player->y - enemy->y, dz = player->z + 64 - (enemy->z - 16);
        if (!enemy_weakened(enemy) && zk27_search(enemy, player) && dy * dy + dz * dz < 800 * 800) {
            enemy->facing = dy < 0 ? -1 : 1;
            set_state(enemy, EST_OMEN);
            restart_anim(enemies, enemy, EA_OMEN);
            add_event(enemies, EEV_ZK27_HERALD, (int)(enemy - enemies->e), -1, enemy->y, enemy->z);
        } else if (enemy->state_time >= 1.1f) set_state(enemy, EST_IDLE);
        break;
    }
    case EST_OMEN:
        if (anim_done(enemies, enemy) && enemy->satellites[0] >= 0 && enemy->satellites[1] >= 0) {
            set_state(enemy, EST_ATTACK);
            restart_anim(enemies, enemy, EA_ATTACK);
            add_event(enemies, EEV_ZK27_THROW, (int)(enemy - enemies->e), -1, enemy->y, enemy->z);
            for (int side = 0; side < 2; side++) {
                Enemy *shield = &enemies->e[enemy->satellites[side]];
                shield->phase = 1;
                shield->state_time = 0;
                shield->base_y = shield->y;
                shield->base_z = shield->z;
                shield->wait = (enemy->facing > 0 ? side == 0 : side == 1) ? 0.9f : 0;
            }
        }
        break;
    case EST_ATTACK:
        if (enemy->state_time >= 0.2f) set_anim(enemies, enemy, EA_STAY);
        else if (enemy->state_time >= 0.1f) set_anim(enemies, enemy, EA_RETURN);
        if (enemies->e[enemy->satellites[0]].phase == 6 && enemies->e[enemy->satellites[1]].phase == 6) {
            set_state(enemy, EST_BACK);
            restart_anim(enemies, enemy, EA_BACK_START);
            add_event(enemies, EEV_ZK27_CATCH, (int)(enemy - enemies->e), -1, enemy->y, enemy->z);
            for (int side = 0; side < 2; side++) {
                Enemy *shield = &enemies->e[enemy->satellites[side]];
                shield->phase = 7;
                shield->state_time = 0;
                restart_anim(enemies, shield, EA_RETURN);
            }
        }
        break;
    case EST_BACK:
        if (enemy->state_time >= 0.2f) set_anim(enemies, enemy, EA_BACK);
        if (enemy->state_time >= 0.1333333f + 0.18f + 0.1f) {
            set_state(enemy, EST_BACK_STOP);
            restart_anim(enemies, enemy, EA_BACK_STOP);
            for (int side = 0; side < 2; side++) enemies->e[enemy->satellites[side]].phase = 0;
        }
        break;
    case EST_BACK_STOP:
        if (enemy->state_time >= 0.5f) set_state(enemy, EST_IDLE);
        break;
    case EST_DAMAGE:
        if (anim_done(enemies, enemy)) {
            int detached = 0;
            for (int side = 0; side < 2; side++) {
                const int slot = enemy->satellites[side];
                if (slot >= 0 && enemies->e[slot].phase > 0) detached = 1;
            }
            set_state(enemy, detached ? (enemy->resume == EST_BACK ? EST_BACK : EST_ATTACK) :
                      enemy->resume == EST_MOVE ? EST_MOVE : EST_IDLE);
            restart_anim(enemies, enemy, EA_STAY);
        }
        break;
    default:
        break;
    }
}

#define ZK27_SHIELD_SPEED 1400.0f
#define ZK27_SHIELD_DECEL 1000.0f
#define ZK27_SHIELD_PAUSE 2.5f

static float zk27_flight_time(float distance) {
    return (ZK27_SHIELD_SPEED - sqrtf(fmaxf(0, ZK27_SHIELD_SPEED * ZK27_SHIELD_SPEED -
                                          2 * ZK27_SHIELD_DECEL * distance))) / ZK27_SHIELD_DECEL;
}

static void zk27_aim_shield(Enemy *shield, const Enemy *owner, const Player *player) {
    const float dy = player->y - shield->y, dz = player->z + 64 - shield->z;
    const float distance = sqrtf(dy * dy + dz * dz);
    shield->up_y = distance > 0 ? dy / distance : 1;
    shield->up_z = distance > 0 ? dz / distance : 0;
    const float offset_y = shield->y - owner->y, offset_z = shield->z - (owner->z - 16);
    const float along = offset_y * shield->up_y + offset_z * shield->up_z;
    const float radius = fmaxf(0, 800 * 800 - offset_y * offset_y - offset_z * offset_z + along * along);
    shield->target_y = fmaxf(0, sqrtf(radius) - along);
    shield->move_speed = zk27_flight_time(shield->target_y);
    shield->area[0] = shield->y;
    shield->area[1] = shield->z;
    shield->area[2] = shield->y + shield->up_y * shield->target_y;
    shield->area[3] = shield->z + shield->up_z * shield->target_y;
}

static void update_zk27_shield(Enemies *enemies, Enemy *shield, Player *player, const Level *level,
                               const CollisionGrid *grid, float dt) {
    if (shield->carry < 0 || shield->carry >= enemies->count || !enemies->e[shield->carry].alive) {
        shield->alive = shield->active = 0;
        return;
    }
    Enemy *owner = &enemies->e[shield->carry];
    const float side = shield->type == ENEMY_ZK27L ? 1 : -1;
    if (shield->phase == 0) {
        zk27_attach(enemies, owner, shield);
        set_anim(enemies, shield, owner->state == EST_OMEN ? EA_OMEN : EA_STAY);
    } else if (shield->phase == 1) {
        shield->y = shield->base_y + side * 300 * fminf(0.05f, shield->state_time);
        shield->yaw = side * fminf(1.5707963f, shield->state_time * 500 * 0.017453293f);
        if (shield->state_time >= 0.18f + shield->wait) {
            zk27_aim_shield(shield, owner, player);
            shield->phase = 2;
            shield->state_time = 0;
        }
    } else if (shield->phase == 2) {
        if (shield->state_time >= 0.1f) set_anim(enemies, shield, EA_HERALD);
        if (shield->state_time >= 0.3333333f) {
            shield->phase = 3;
            shield->state_time = 0;
            shield->charge = 0;
            restart_anim(enemies, shield, EA_ATTACK);
        }
    } else if (shield->phase == 3 || shield->phase == 5) {
        const float from[3] = {enemies->plane_x, shield->y, shield->z};
        if (shield->phase == 3 && beam_limit(level, grid, from, shield->up_y, shield->up_z, 100) < 100) {
            const float dy = shield->y - shield->area[0], dz = shield->z - shield->area[1];
            shield->target_y = sqrtf(dy * dy + dz * dz);
            shield->move_speed = zk27_flight_time(shield->target_y);
            shield->area[2] = shield->y;
            shield->area[3] = shield->z;
            shield->phase = 4;
            shield->state_time = shield->charge = 0;
            return;
        }
        shield->roll = fmodf(shield->roll + fmaxf(600, 1200 - 1200 * shield->charge) * dt, 360);
        shield->charge = fminf(shield->move_speed, shield->charge + dt * (enemy_weakened(owner) || owner->freeze > 0 ? 0.6f : 1));
        const float distance = ZK27_SHIELD_SPEED * shield->charge -
                       0.5f * ZK27_SHIELD_DECEL * shield->charge * shield->charge;
        const float direction = shield->phase == 3 ? 1 : -1;
        shield->y = shield->area[shield->phase == 3 ? 0 : 2] + direction * shield->up_y * distance;
        shield->z = shield->area[shield->phase == 3 ? 1 : 3] + direction * shield->up_z * distance;
        if (shield->charge >= shield->move_speed) {
            shield->phase++;
            shield->state_time = 0;
            shield->charge = 0;
        }
    } else if (shield->phase == 4) {
        const float pause = ZK27_SHIELD_PAUSE / (enemy_weakened(owner) || owner->freeze > 0 ? 0.6f : 1) - shield->wait * 0.7f;
        if (shield->state_time >= pause) {
            shield->phase = 5;
            shield->state_time = 0;
            add_event(enemies, EEV_ZK27_RETURN, shield->carry, -1, shield->y, shield->z);
        }
    } else if (shield->phase == 7) {
        const float catch_time = fmaxf(0, shield->state_time - 0.1333333f);
        shield->yaw = side * fmaxf(0, 1.5707963f - catch_time * 500 * 0.017453293f);
        shield->y = shield->area[0] - side * 300 * fminf(0.05f, catch_time);
    }
    if (shield->phase >= 3 && shield->phase <= 5 && !enemy_weakened(owner) && player->dead_time <= 0 && !player->hidden) {
        float body[4], player_bounds[4];
        box(shield, body);
        player_box(player, player_bounds);
        if (overlap(body, player_bounds)) player_hurt_combat(player, 2, shield->y);
    }
}

#include "enemy_ray.h"
#include "enemy_mine.h"
#include "enemy_prison.h"
#include "enemy_colo.h"

void enemy_weaken(Enemies *s, int i) {
    Enemy *e = &s->e[i];
    if (e->type == ENEMY_ZK50) {
        if ((e->variant & 7) < 4) zk50_break_off(s, i);
        return;
    }
    if (e->type == ENEMY_ZK50H) return;
    if (enemy_is_bs16(e->type)) {
        if (e->weak) return;
        e->bs16_pending = e->health < INFO[e->type].weaken ? e->health : INFO[e->type].weaken;
        e->bs16_heal = BS16_HEAL_FIRST;
        e->weak = 1;
        e->weak_time = 0.0f;
        bs16_end_charge(e, bs16_partner(s, e));
        add_event(s, EEV_WEAKEN, i, -1, e->y, e->z);
        return;
    }
    if (e->type == ENEMY_ZK51) {  /* StateWeaken: lets go, Damage clip, then homes in slower (HomingDownSpeed) */
        e->weak = 1;
        e->weak_time = 0;
        e->no_weak_state = 1;
        zk51_goto(s, e, EST_DAMAGE);
        add_event(s, EEV_WEAKEN, i, -1, e->y, e->z);
        return;
    }
    if (e->type == ENEMY_ZK52) {  /* StateWeaken: StopMove, Down then DownLoop */
        e->weak = 1;
        e->weak_time = 0;
        e->vy = 0.0f;
        set_state(e, EST_WEAK);
        restart_anim(s, e, EA_WEAK_START);
        add_event(s, EEV_ZK52_DOWN, i, -1, e->y, e->z);
        add_event(s, EEV_WEAKEN, i, -1, e->y, e->z);
        return;
    }
    if (e->type == ENEMY_ZK26DIV && e->carry >= 0) {
        enemy_weaken(s, e->carry);
        return;
    }
    if (e->type == ENEMY_ZK21) {  /* bCanGotoStateWeaken only once it lands: StateWeaken from StateLanding */
        if (e->state == EST_ATTACK) return;
        e->weak = 1;
        e->weak_time = 0;
        add_event(s, EEV_WEAKEN, i, -1, e->y, e->z);
        return;
    }
    if (e->type == ENEMY_BOX || e->type == ENEMY_DRUM || e->type == ENEMY_BS02 || enemy_zk27_shield(e->type)) return;
    e->weak = 1;
    e->weak_time = 0;
    if (e->type == ENEMY_ZK26 && e->satellites[0] >= 0) {
        Enemy *child = &s->e[e->satellites[0]];
        child->weak = 1;
        child->weak_time = 0;
        e->laser_length = 0;
    }
    if (e->type == ENEMY_ZK09) e->laser_length = 0.0f;
    /* Zk05 / Zk01 have no StateWeaken (bCanGotoStateWeaken false): weakened, they keep acting, slower. A weakened Zk06
       drops its freight and hovers in place. */
    if (e->type == ENEMY_ZK26) {
        set_state(e, e->freeze > 0 ? EST_WEAK : EST_DAMAGE);
        restart_anim(s, e, e->freeze > 0 ? EA_WEAK : EA_DAMAGE);
    } else if (e->type == ENEMY_ZK27) {
        if (e->freeze <= 0 && e->state != EST_DAMAGE) {
            e->resume = e->state;
            set_state(e, EST_DAMAGE);
            restart_anim(s, e, EA_DAMAGE);
        }
    } else if (e->type == ENEMY_ZK29 && !e->parallel_flight) {
        e->resume = e->state == EST_IDLE ? EST_IDLE : EST_MOVE;
        e->vy = e->vz = 0;
        set_state(e, EST_WEAK);
        restart_anim(s, e, EA_DAMAGE);
    } else if (e->type == ENEMY_ZK06) {
        if (e->state != EST_WEAK) zk06_goto(s, e, EST_WEAK, NULL);
    } else if (e->type == ENEMY_ZK32) {  /* StartWeaken: detach the head before switching the body's pose. */
        if (e->head) {
            zk32_break_head(s, e);
            e->head = 0;
            add_event(s, EEV_ZK32_HEAD, i, -1, e->y, e->z + INFO[e->type].half_height);
        }
        e->vy = e->vz = 0.0f;
        set_state(e, EST_WEAK);
        restart_anim(s, e, EA_DAMAGE);
    } else if (e->type == ENEMY_ZK12) {  /* StartWeaken: BreakArmor, StateModeChange */
        e->armor = 0;
        add_event(s, EEV_ZK12_ARMOR, i, -1, e->y, e->z);
        set_state(e, EST_DROP);
        e->phase = 0;
    } else if (e->type != ENEMY_ZK05 && e->type != ENEMY_ZK01 && e->type != ENEMY_ZK33 && e->type != ENEMY_ZK13 && e->type != ENEMY_ZK14 &&
               e->type != ENEMY_ZK15 && e->type != ENEMY_ZK10 && e->type != ENEMY_ZK11 && e->type != ENEMY_ZK27 &&
               e->type != ENEMY_ZK28 && !(e->type == ENEMY_ZK23 && !e->container)) {
        if (e->type == ENEMY_ZK23) e->dash = 0;
        set_state(e, EST_WEAK);
        e->vy = 0;
    }
    add_event(s, EEV_WEAKEN, i, -1, e->y, e->z);
}

void enemy_wake(Enemies *s, int i) {
    Enemy *e = &s->e[i];
    if (!e->alive || e->type != ENEMY_ZK16 || e->state != EST_GENERATE || e->phase) return;
    e->phase = 1;
    e->state_time = 0.0f;
}

/* KilledBy from a script (MN9Bs19Pawn.KillAllEnemy): the enemy explodes. */
void enemy_explode(Enemies *s, int i) {
    if (i >= 0 && i < s->count && s->e[i].alive) kill(s, &s->e[i], EEV_EXPLODE);
}

void enemy_remove(Enemies *s, int i) {
    s->e[i].alive = 0;
    s->e[i].active = 0;
}

/* MN9EnemyPawn.TakeDamage from Beck's weapons: the hit flash, weakening, the damage reaction or death. */
static int bs16_damage(const Enemy *enemy, const Player *p, const Shot *shot, int damage) {
    if (!enemy_is_bs16(enemy->type)) return damage;
    const float rate = shot ? boss_shot_rate(&BOSS_RATES_BS16, p, shot) : boss_attack_rate(&BOSS_RATES_BS16, p);
    return boss_scaled_damage(damage, rate);
}

static void damage_enemy(Enemies *s, const Player *p, int i, int damage, int dir) {
    Enemy *e = &s->e[i];
    if (e->type == ENEMY_ZK26DIV && e->carry >= 0 && e->carry < s->count) {
        if (s->e[e->carry].alive) damage_enemy(s, p, e->carry, damage, dir);
        e->health = s->e[e->carry].health;
        return;
    }
    if (e->type == ENEMY_ZK26 && e->charge <= 0) {
        if (e->cool > 0) return;
        e->cool = 0.05f;
    }
    if (enemy_zk27_shield(e->type)) return;
    if (!e->alive || e->hold) return;  /* MN9Zk08Pawn.TakeDamage returns while !bStartAction */
    if (e->type == ENEMY_BS03BIT && e->armor) return;  /* MyHitShield while it orbits and flies */
    if (enemy_is_bs16(e->type)) {  /* MN9BossPawn.TakeDamage: build recoverable damage, never subtract HP here */
        if (e->state == EST_BS16_DYING || e->weak || damage <= 0 || (p && p->dead_time > 0.0f)) return;
        const int limit = e->health < INFO[e->type].weaken ? e->health : INFO[e->type].weaken;
        e->flash = HIT_FLASH;
        e->damage_dir = dir;
        add_event(s, EEV_HIT, i, -1, e->y, e->z);
        if (damage >= limit - e->bs16_pending) enemy_weaken(s, i);
        else e->bs16_pending += damage;
        return;
    }
    if (e->type == ENEMY_ZK34) {
        zk34_damage(s, e);
        return;
    }
    if (e->type == ENEMY_GM46) {
        gm46_damage(s, e, damage);
        return;
    }
    if (enemy_is_zk40(e->type)) {
        zk40_damage(s, e, damage, dir);
        return;
    }
    if (e->type == ENEMY_ZK36) {
        zk36_damage(s, e, damage);
        return;
    }
    if (e->type == ENEMY_ZK36SAW || e->type == ENEMY_ZK35) return;
    if (e->type == ENEMY_DRUM) {  /* MN9Shell_Zk06Drum.TakeDamage: StateExplosion runs on its next tick */
        if (!e->armor) e->force_stop = 1;
        return;
    }
    if (e->type == ENEMY_BOX) {  /* MN9Shell_Zk06Container.TakeDamage -> CreateExplosion */
        box_break(s, e);
        return;
    }
    if (e->type == ENEMY_ZK15 && e->armor > 0) {
        /* MN9Zk15Armor (bProjTarget, around the 'Center' socket) takes the hit: a level off, crushed below 1 */
        e->armor--;
        add_event(s, EEV_ZK15_ARMOR, i, -1, e->y, e->z);
        if (s->event_count > 0) s->events[s->event_count - 1].level = e->armor;
        return;
    }
    e->flash = HIT_FLASH;
    e->health -= damage;
    if (e->death_health > 0 && e->health <= e->death_health) e->health = 0;
    e->damage_dir = dir;
    add_event(s, EEV_HIT, i, -1, e->y, e->z);
    if (e->health <= 0) {
        kill(s, e, EEV_EXPLODE);
    } else if (e->type == ENEMY_ZK02 && !enemy_weakened(e)) {
        enemy_weaken(s, i);  /* MN9Zk02Pawn.TakeDamage: its head / spine bones -> StartWeaken */
    } else if (e->type == ENEMY_ZK50 || e->type == ENEMY_ZK50H) {
        if (e->type == ENEMY_ZK50 && e->state == EST_IDLE) zk50_swing(s, e);  /* ST_StickStay.TakeDamage */
        if (e->type == ENEMY_ZK50 && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
    } else if (e->type == ENEMY_ZK51) {
        if (!e->weak && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
        else if (e->state == EST_MOVE || e->state == EST_ATTACK) zk51_goto(s, e, EST_DAMAGE);  /* bCanGotoStateDamage */
    } else if (e->type == ENEMY_ZK52) {
        if (!e->weak && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
        else zk52_damage(s, e, dir);
    } else if (e->type == ENEMY_ZK19) {
        if (!enemy_weakened(e) && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
        else zk19_damage(s, e);
    } else if (e->type == ENEMY_ZK20 || e->type == ENEMY_ZK21) {
        /* Zk20: StateDamage only once weakened; Zk21: only the DamageReaction overlay. */
        if (!enemy_weakened(e) && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
    } else if (e->type == ENEMY_ZK05) {
        if (!e->weak && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
        zk05_damage(s, e);
    } else if (e->type == ENEMY_ZK01) {
        if (!e->weak && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
        if (e->state != EST_FALL) zk01_goto(s, e, EST_DAMAGE);
    } else if (e->type == ENEMY_ZK33) {
        if (!e->weak && e->cooldown <= 0.0f && INFO[e->type].health - e->health >= zk33_weaken_threshold(e))
            enemy_weaken(s, i);
        if (e->armor && e->state != EST_FALL) zk01_goto(s, e, EST_DAMAGE);
        else if (!e->armor && e->state != EST_FALL && e->state != EST_DROP) {
            set_state(e, EST_DAMAGE);  /* StateDamage */
            e->wait = ZK01_AFTER_DAMAGE;
            restart_anim(s, e, EA_DAMAGE);
        }
    } else if (e->type == ENEMY_ZK10 || e->type == ENEMY_ZK11 || e->type == ENEMY_ZK12) {
        if (INFO[e->type].health - e->health >= INFO[e->type].weaken && !e->weak) enemy_weaken(s, i);
        if (e->type == ENEMY_ZK10 && e->state != EST_HERALD && e->state != EST_OMEN && e->state != EST_RETURN) {
            set_state(e, EST_DAMAGE);  /* StateDamage */
            restart_anim(s, e, EA_DAMAGE);
        } else if (e->type == ENEMY_ZK11 && e->state != EST_ATTACK && e->state != EST_WILD) {
            set_state(e, EST_DAMAGE);
            restart_anim(s, e, EA_DAMAGE);
        }
    } else if (e->type == ENEMY_ZK26) {
        if (!e->weak && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
    } else if (e->type == ENEMY_ZK27) {
        if (!e->weak && INFO[e->type].health - e->health >= INFO[e->type].weaken) enemy_weaken(s, i);
        if (e->freeze <= 0 && e->state != EST_DAMAGE) {
            e->resume = e->state;
            set_state(e, EST_DAMAGE);
            restart_anim(s, e, EA_DAMAGE);
        }
    } else if (e->type == ENEMY_ZK31 || e->type == ENEMY_ZK32) {
        if (INFO[e->type].health - e->health >= INFO[e->type].weaken && !enemy_weakened(e)) enemy_weaken(s, i);
    } else if (zk06_bs11(e)) {
        /* MN9Bs11CallZk06PawnBase: WeakenThreshold 999, no StateDamage */
    } else if (e->type == ENEMY_ZK08) {
        /* TakeDamage: StateDamage only before bWild (it then goes wild) or on the weakening hit; bWild for good. */
        if (INFO[e->type].health - e->health >= INFO[e->type].weaken && !enemy_weakened(e)) enemy_weaken(s, i);
        else if (!e->wild && e->state != EST_WEAK && e->state != EST_DAMAGE) {
            set_state(e, EST_DAMAGE);
            restart_anim(s, e, EA_DAMAGE);
        }
        e->wild = 1;
    } else if (INFO[e->type].health - e->health >= INFO[e->type].weaken && !enemy_weakened(e)) {
        enemy_weaken(s, i);
    } else if (e->type == ENEMY_ZK23) {
        /* bCanGotoStateDamage until the container is gone */
        if (e->container && e->state != EST_WEAK && e->state != EST_DAMAGE) zk23_goto(s, e, EST_DAMAGE);
    } else if (e->type == ENEMY_ZK06) {
        /* bCanGotoStateDamage: only while moving empty-handed. */
        if (e->state == EST_MOVE && e->carry < 0) zk06_goto(s, e, EST_DAMAGE, p);
    } else if (e->type == ENEMY_ZK16) {
        /* bCanGotoStateDamage false while heralding, charging, braking or airborne in a charge. */
        if (e->state != EST_HERALD && e->state != EST_WILD && e->state != EST_BRAKE && e->state != EST_ATTACK &&
            e->state != EST_GENERATE && e->state != EST_WEAK)
            zk16_goto(s, e, EST_DAMAGE, p);
    } else if (e->type == ENEMY_ZK25) {
        if (e->state != EST_WEAK && e->freeze <= 0.0f) {
            set_state(e, EST_DAMAGE);
            restart_anim(s, e, EA_DAMAGE);
        }
    } else if (e->type == ENEMY_BS03BIT) {
    } else if (e->type == ENEMY_ZK13 || e->type == ENEMY_ZK14) {
    } else if (e->type == ENEMY_ZK15) {
        /* StartWeaken sets bCanGotoStateDamage: StateDamage (Node_Damage) only once weakened. */
        if (e->weak && e->armor > 0) {  /* TakeDamage while weak: Armor.StartArmorCrush */
            e->armor = 0;
            add_event(s, EEV_ZK15_ARMOR, i, -1, e->y, e->z);
        }
        if (e->weak && e->state != EST_DAMAGE) {
            set_state(e, EST_DAMAGE);
            restart_anim(s, e, EA_DAMAGE);
            e->shots = 0;
        }
    } else if (e->type == ENEMY_BS03BARRIER) {
        if (e->phase >= 1) e->phase = 3, e->state_time = 0.0f;  /* TakeDamage: AnimActionState Damage */
    } else if (e->type == ENEMY_ZK04) {
        /* PostBeginPlay clears bCanGotoStateDamage above Normal only; every hit starts StateDamage over. */
        if (e->state != EST_WEAK && e->freeze <= 0.0f) {
            zk04_goto(s, e, EST_DAMAGE);
            restart_anim(s, e, EA_DAMAGE);
            e->vy = 0.0f;
        }
    } else if (e->type != ENEMY_ZK09 && e->type != ENEMY_ZK17 && e->type != ENEMY_ZK18 &&
               e->type != ENEMY_ZK28 && e->type != ENEMY_ZK29 && e->state != EST_WEAK && e->state != EST_DAMAGE && e->state != EST_TURN) {
        e->resume = e->state;
        set_state(e, EST_DAMAGE);
    }
}

void enemy_damage(Enemies *s, int i, int damage, int dir, int ice) {
    if (i < 0 || i >= s->count || !s->e[i].alive) return;
    Enemy *e = &s->e[i];
    if (ice && e->type == ENEMY_DRUM) {
        drum_freeze(e);
        return;
    }
    if (ice && !e->hold && e->type != ENEMY_BOX) e->freeze = 10.0f, e->freeze_tick = 1.0f;  /* CheckBadStatus */
    damage_enemy(s, NULL, i, damage, dir);
}

/* MN9AIPawn.CanBlow: an MN9Shell_Spw04Tackle against a DamageHitInfo with bBlowable (MN9AIPawn's MyHitDefend;
   not MN9Zk33ArmorPawn). Containers, bosses' parts and the pawns with their own TakeDamage never go flying. */
static int enemy_blowable(const Enemy *e) {
    switch (e->type) {
    case ENEMY_BOX: case ENEMY_DRUM: case ENEMY_ZK26DIV: case ENEMY_ZK34: case ENEMY_GM46: case ENEMY_ZK36: case ENEMY_ZK36SAW:
    case ENEMY_ZK35: case ENEMY_BS02: case ENEMY_BS03BIT: case ENEMY_BS03BARRIER: case ENEMY_ZK50H:
        return 0;
    default:
        break;
    }
    if (enemy_zk27_shield(e->type) || enemy_is_zk40(e->type) || enemy_is_bs16(e->type)) return 0;
    return !((e->type == ENEMY_ZK15 || e->type == ENEMY_ZK33) && e->armor);
}

/* MN9EnemyPawn.TakeDamage: CheckBlow returns 2 when the tackle would finish a weakened enemy (its Health is given
   back), then SetBlowStop sends it flying instead of dying (AttackDir: BD_Horizontal away from the tackle volume,
   BD_Vertical straight down). Returns 1 when it went flying. */
static int tackle_blow(Enemies *s, const Player *p, int i, int damage, int blow_dir, float tackle_y) {
    Enemy *e = &s->e[i];
    if (!e->alive || e->blown || e->hold || !enemy_blowable(e) || !enemy_weakened(e)) return 0;
    const int left = e->health - damage;
    if (left > 0 && !(e->death_health > 0 && left <= e->death_health)) return 0;
    e->blown = 1;
    e->blow_dir = blow_dir;
    e->blow_lr = e->y - tackle_y > 0.0f ? 1 : -1;
    e->blow_time = e->blow_angle = 0.0f;
    e->blow_damage = p->attack.powered ? 84 : 56;  /* Spw04_Blowed(2) HitAttack */
    memset(e->blow_hits, 0, sizeof(e->blow_hits));
    e->blow_hits[i >> 6] |= UINT64_C(1) << (i & 63);
    e->vy = e->vz = 0.0f;
    e->flash = HIT_FLASH;
    e->damage_dir = e->blow_lr;
    if (e->type == ENEMY_ZK09) e->barrier = 0;  /* MN9Zk09Pawn.StartBlow: DeleteBarrier */
    add_event(s, EEV_HIT, i, -1, e->y, e->z);
    return 1;
}

/* ProcessDamage's bHitBack: a pawn with bBumpHitBack that the tackle left standing. A weakened one is absorbed instead;
   the container and the Zk15 armor are shells. */
static int enemy_bumps(const Enemy *e) {
    return !enemy_weakened(e) && e->type != ENEMY_BOX && e->type != ENEMY_DRUM && e->type != ENEMY_BS03BIT;
}

/* ProcessShield's bRefract on Ray's tackle: the barriers and shields that have their own bodies. */
static int enemy_refracts(const Enemies *s, const Enemy *e, const float attack[4]) {
    float b[4];
    if (zk27_shielded(s, e)) {
        box(e, b);
        return overlap(attack, b);
    }
    if (e->type == ENEMY_ZK19 && zk19_barriers_up(e)) {
        for (int lower = 0; lower < 2; lower++) {
            zk19_barrier_box(e, lower, b);
            if (overlap(attack, b)) return 1;
        }
        return 0;
    }
    if (zk34_barriers_up(e)) {
        zk34_barrier_box(e, b);
        return overlap(attack, b);
    }
    if (enemy_zk36_saw_out(e)) {
        const float dy = e->y - fmaxf(attack[0], fminf(e->y, attack[2]));
        const float dz = e->z - fmaxf(attack[1], fminf(e->z, attack[3]));
        return dy * dy + dz * dz < ZK36SAW_RADIUS * ZK36SAW_RADIUS;
    }
    if (zk35_shields_up(e)) {
        const float r = ZK35_SHELL_RADIUS;
        const float bomb[4] = {e->laser_to[1] - r, e->laser_to[2] - r, e->laser_to[1] + r, e->laser_to[2] + r};
        const float hand[4] = {e->laser_from[1] - r, e->laser_from[2] - r, e->laser_from[1] + r, e->laser_from[2] + r};
        return overlap(attack, bomb) ||
               ((e->state == EST_ATTACK || (e->state == EST_RETURN && e->check_turn)) && overlap(attack, hand));
    }
    return 0;
}

/* StateBlow: UpdateSpeed sets Velocity to BlowSpeed x AccelRate 2048 every tick and physFlying adds BlowAccel x 2048
   (45 degrees up and away, or straight down) for one tick (a 60 Hz tick here), turning BlowRotSpeed 1800 degrees a
   second; KilledBy after BlowLifeSpan 1 or when it (or its MN9Shell_Spw04Blowed, the cylinder + 20) meets the level.
   The shell strikes every other enemy it touches once. */
#define BLOW_SPEED (2048.0f + 20480.0f / 60.0f)
static void update_blown(Enemies *s, const Player *p, int i, const Level *lv, const CollisionGrid *grid, float dt) {
    Enemy *e = &s->e[i];
    const float c = 0.70710678f;
    e->vy = e->blow_dir ? 0.0f : c * BLOW_SPEED * (float)e->blow_lr;
    e->vz = e->blow_dir ? -BLOW_SPEED : c * BLOW_SPEED;
    const float vy = e->vy, vz = e->vz;
    fly_move(e, lv, grid, 20.0f, dt);
    e->blow_angle = fmodf(e->blow_angle + 1800.0f * dt * (float)e->blow_lr, 360.0f);
    e->blow_time += dt;
    e->flash = fmaxf(0.0f, e->flash - dt);
    float shell[4];
    box(e, shell);
    shell[0] -= 20.0f, shell[1] -= 20.0f, shell[2] += 20.0f, shell[3] += 20.0f;
    for (int j = 0; j < s->count; j++) {
        Enemy *other = &s->e[j];
        const uint64_t bit = UINT64_C(1) << (j & 63);
        float ob[4];
        if ((e->blow_hits[j >> 6] & bit) || !other->alive || other->appear > 0.0f || !enemy_solid(s, other)) continue;
        box(other, ob);
        if (!overlap(shell, ob)) continue;
        e->blow_hits[j >> 6] |= bit;
        damage_enemy(s, p, j, e->blow_damage, e->blow_lr);
    }
    if (e->blow_time >= 1.0f || (vy != 0.0f && e->vy == 0.0f) || (vz != 0.0f && e->vz == 0.0f))
        kill(s, e, EEV_EXPLODE);
}

/* Resorption: the absorb event with its TimerLevel and the Xel's grade and the tackle's RecoveryRate. */
static void absorb(Enemies *s, const Player *p, Enemy *e) {
    const int before = s->event_count;
    if (enemy_is_bs16(e->type)) {
        e->health -= e->bs16_pending;
        e->bs16_pending = e->weak = 0;
        e->bs16_heal = e->freeze = 0.0f;
        float c[3];
        enemy_center(s, e, c);
        add_event(s, EEV_ABSORB, (int)(e - s->e), drop_enemy_xel(s, e, c), c[1], c[2]);
        if (e->health == 0) {
            set_state(e, EST_BS16_DYING);
            e->vz = e->charge = 0.0f;
        } else {
            e->bs16_contact_grace = 1.5f;  /* MN9BossPawn.Resorption: HitController.bWeakenExtent */
            if (e->state == EST_MOVE || e->state == EST_ATTACK || e->state == EST_RETURN || e->state == EST_DAMAGE) {
                set_state(e, EST_DAMAGE);
                e->vz = 0.0f;
                restart_anim(s, e, EA_DAMAGE);
            }
        }
    } else kill(s, e, EEV_ABSORB);
    if (s->event_count <= before) return;
    EnemyEvent *ev = &s->events[before];
    ev->level = enemy_resorption_level(e->weak_time);
    if (ev->bullet >= 0) {
        s->xels[ev->bullet].grade = enemy_resorption_grade(ev->level);
        s->xels[ev->bullet].rate = player_tackle_recovery(p);
    }
}

/* Special weapon projectiles bound to enemies: stuck bits / bullets follow, Dynatron's active bits zap their enemy and
   everything their ray to Beck crosses, ricochets turn towards the next enemy. */
static void update_weapon_links(Enemies *s, Player *p) {
    for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
        Shot *shot = &p->shots[k];
        if (!shot->active) continue;
        if (shot->stuck != 0 && (shot->stuck > 0 || shot->stuck < -1 || shot->ray)) {
            const int index = shot->stuck - 1;
            Enemy *e = index >= 0 && index < s->count ? &s->e[index] : NULL;
            if (shot->stuck > 0) player_shot_follow(p, k, e && e->alive, e ? e->y : 0.0f, e ? e->z : 0.0f);
            if (shot->ray == PLAYER_WEAPON_DYNA && e && enemy_weakened(e))
                enemy_weaken_effect_color(e->type, shot->electric_color);
            /* StateEnemySticky: Ray's dash absorbs the weakened enemy her bullet sits on (Resorption) */
            if (shot->active && shot->ray && e && e->alive && enemy_weakened(e) && p->dead_time <= 0.0f &&
                (p->dashing || p->swoop == SWOOP_DIVE)) {
                absorb(s, p, e);
                player_shot_follow(p, k, 0, 0.0f, 0.0f);
                continue;
            }
            if (!shot->active || !player_shot_zap(shot)) continue;
            const float from[2] = {p->y, p->z + 64.0f}, to[2] = {shot->pos[1], shot->pos[2]};
            for (int i = 0; i < s->count; i++) {
                Enemy *other = &s->e[i];
                float b[4];
                if (!other->alive || other->appear > 0.0f || !enemy_solid(s, other)) continue;
                shot_box(other, b);
                if (shot->ray && i != index) {
                    const float x = s->plane_x + other->x;
                    if (x + INFO[other->type].radius + 20 < fminf(p->plane_x, shot->pos[0]) ||
                        x - INFO[other->type].radius - 20 > fmaxf(p->plane_x, shot->pos[0])) continue;
                    b[0] -= 20; b[1] -= 20; b[2] += 20; b[3] += 20;
                }
                if (i == index || segment_hits_box(from, to, b))
                    damage_enemy(s, p, i, bs16_damage(other, p, shot, player_shot_damage(shot)), other->y >= p->y ? 1 : -1);
            }
            continue;
        }
    }
    /* GetNextTarget's MN9EnemyPawns: alive, hittable, within ArrowDepthLength (10) of Beck's plane. */
    p->target_count = 0;
    for (int i = 0; i < s->count && p->target_count < PLAYER_MAX_TARGETS; i++) {
        const Enemy *e = &s->e[i];
        if (!e->alive || e->appear > 0.0f || !enemy_solid(s, e) || fabsf(e->x) >= 10.0f) continue;
        p->targets[p->target_count++] = (PlayerTarget){.y = e->y, .z = e->z, .id = i};
    }
    player_ricochet_resolve(p);
}

/* IsEnableRockOnTarget: the pawn's GetStickTarget component must have a Defend hit info with bCanStick.
   enemy_solid covers the port's hit-enabled states; a hittable actor isn't necessarily a stick target. */
static int ray_stick_targetable(const Enemies *s, const Enemy *e) {
    if (!e->alive || !e->active || e->appear > 0.0f || !enemy_solid(s, e)) return 0;
    switch (e->type) {
    case ENEMY_BOX:         /* MN9Shell_Zk06Container and MN9Shell_Zk06Drum are shells, not MN9AIPawns. */
    case ENEMY_DRUM:
    case ENEMY_BS03BIT:     /* Both Dynatron bit pawns' MyHitDefend have bCanStick=false. */
    case ENEMY_BS03BARRIER:
    case ENEMY_ZK32BG:      /* Neither bCanBeDamaged nor bProjTarget. */
    case ENEMY_ZK36:        /* The body has MyHitShield; the separate eye shell doesn't qualify. */
        return 0;
    case ENEMY_ZK24:        /* No stick on ThroughDefend; restore MyHitDefend at the end of StateWakeUp. */
        return e->state != EST_WEAK && e->state != EST_APPEAR_UP;
    case ENEMY_ZK52:        /* StateJumpingUp removes DamageHitInfo until the descent. */
        return e->state != EST_WILD;
    default:
        return 1;
    }
}

static void ray_search(const Enemies *s, Player *p) {
    float pb[4];
    player_box(p, pb);
    const float y = p->y, z = (pb[1] + pb[3]) * 0.5f;
    /* CheckW04Ledge: a hittable pawn in the round of NearWallCheckLength / 2 ahead keeps the drill on it */
    p->drill_blocked = 0;
    if (p->character == PLAYER_RAY && p->weapon == PLAYER_WEAPON_MIC)
        for (int i = 0; i < s->count && p->drill_blocked != 3; i++) {
            const Enemy *e = &s->e[i];
            if (!e->alive || !e->active || e->type == ENEMY_BOX || e->type == ENEMY_DRUM || !enemy_solid(s, e)) continue;
            const float dx = s->plane_x + e->x - p->plane_x, dy = e->y - y, dz = e->z - z;
            const float ahead = dy - p->facing * 272.0f, up = dz - 272.0f;
            if (dx * dx + ahead * ahead + dz * dz < 272.0f * 272.0f) p->drill_blocked |= 1;
            if (dx * dx + dy * dy + up * up < 272.0f * 272.0f) p->drill_blocked |= 2;
        }
    if (!p->search) {
        p->target = 0;
        return;
    }
    /* SearchRockOnTarget: visible enemies and the AllActors BS19 shutter share priority. Only fall back to
       visible colliding gimmicks if no new enemy was found. In each group, front beats back, then distance. */
    enum { FRONT_ENEMY, BACK_ENEMY, FRONT_GIMMICK, BACK_GIMMICK, LOCK_BUCKETS };
    const float range_sq = 600.0f * 600.0f;  /* MN9Shell_Pl03W06Searcher.SearchDistance */
    PlayerTarget current = {.id = -1}, best[LOCK_BUCKETS];
    float dist[LOCK_BUCKETS];
    for (int k = 0; k < LOCK_BUCKETS; k++) {
        best[k].id = -1;
        dist[k] = range_sq;
    }
    const float from[2] = {y, z};
    int current_bucket = FRONT_ENEMY;
    const int bosses = p->tick - p->boss_target_tick <= 1 ? p->boss_target_count : 0;
    for (int i = 0; i < s->count + bosses; i++) {
        PlayerTarget candidate;
        int gimmick = 0;
        float center[3], collision[4];
        if (i < s->count) {
            const Enemy *e = &s->e[i];
            if (!ray_stick_targetable(s, e)) continue;
            gimmick = e->type == ENEMY_GM46;
            enemy_center(s, e, center);
            /* GetCenterLocation drives ranking and range; keep the port's existing dash aim point. */
            if (s->models[e->type]) enemy_socket(s, e, "Center", center);
            candidate = (PlayerTarget){.y = e->y, .z = e->z, .id = i};
            if (gimmick) shot_box(e, collision);
        } else {
            candidate = p->boss_targets[i - s->count];
            if (!candidate.ray_lock_only) continue;
            /* Standalone bosses publish an on-plane box centre and their acquisition visibility. */
            center[0] = p->plane_x;
            center[1] = candidate.y;
            center[2] = candidate.z;
        }
        const float dx = center[0] - p->plane_x, dy = center[1] - y, dz = center[2] - z;
        const float d = dx * dx + dy * dy + dz * dz;
        if (!(d < range_sq)) continue;
        const int bucket = (gimmick ? FRONT_GIMMICK : FRONT_ENEMY) + (dy * p->facing < 0);
        if (candidate.id + 1 == p->target) {
            /* UpdateRockOnTarget rechecks eligibility and range, not facing or acquisition visibility. */
            current = candidate;
            current_bucket = bucket;
            continue;
        }
        if (d >= dist[bucket] || (candidate.hidden_by_world && candidate.id != PLAYER_TARGET_SHUTTER) ||
            (i < s->count && !player_target_visible(p, from, (float[]){candidate.y, candidate.z},
                                                   gimmick ? collision : NULL))) continue;
        best[bucket] = candidate;
        dist[bucket] = d;
    }
    for (int k = 0; k < LOCK_BUCKETS; k++) {
        if (best[k].id < 0) continue;
        if (current.id < 0 || (current_bucket >= FRONT_GIMMICK && k < current_bucket)) current = best[k];
        break;
    }
    if (current.id >= 0) {
        p->target_pos[0] = current.y;
        p->target_pos[1] = current.z;
        p->target_marker[0] = p->plane_x;
        p->target_marker[1] = current.y;
        p->target_marker[2] = current.z;
        if (current.id < s->count) {
            const Enemy *e = &s->e[current.id];
            p->target_marker[0] = s->plane_x + e->x;
            if (s->models[e->type]) enemy_socket(s, e, "Center", p->target_marker);
        }
        if (current.id + 1 != p->target) {
            player_add_event(p, PEV_LOCK_ON, p->target_marker[1], p->target_marker[2], p->target_marker[0]);
            if (!p->lock_rumble_played) {
                p->lock_rumble_played = 1;
                game_rumble_offer(&p->weapon_rumble, RUMBLE_TICK);
            }
        }
    }
    p->target = current.id + 1;
}

/* Gm17WaterPiller_Up: StateAppear (.35) -> StateStay (freeze effect, .5 until HE_Ice contact turns on)
   -> StateFrozen (1 s) -> CreateIceBlocks. The first two waits override the class defaults. */
#define PILLAR_APPEAR 0.35f
#define PILLAR_DAMAGE_AT 0.85f
#define PILLAR_END 1.85f
#define PILLAR_HEIGHT (GM17_ICE_BLOCKS * GM17_ICE_SPACING)
#define PILLAR_RADIUS 48.0f    /* MN9Gm17WaterPillarPawn.CollisionCylinder */
static void update_pillars(Enemies *s, Player *p, float dt) {
    float pb[4];
    player_box(p, pb);
    for (int k = 0; k < ENEMY_MAX_PILLARS; k++) {
        EnemyPillar *pl = &s->pillars[k];
        if (!pl->active) continue;
        const float before = pl->t + 0.00001f;
        pl->t += dt;
        const float time = pl->t + 0.00001f;  /* don't delay an authored boundary by a frame on float roundoff */
        if (before < PILLAR_APPEAR && time >= PILLAR_APPEAR) add_event(s, EEV_PILLAR_FREEZE, -1, k, pl->y, pl->ground);
        const float column[4] = {pl->y - PILLAR_RADIUS, pl->ground, pl->y + PILLAR_RADIUS, pl->ground + PILLAR_HEIGHT};
        if (time >= PILLAR_DAMAGE_AT && time < PILLAR_END && !p->hidden && player_vulnerable(p) &&
            overlap(column, pb)) {
            const int health = p->health;
            player_hurt_combat_at(p, CONTACT_DAMAGE, pl->y, pl->ground + PILLAR_HEIGHT * 0.5f);
            if (p->health < health) player_freeze(p, PLAYER_FREEZE_TIME);
        }
        if (time >= PILLAR_END) {
            pl->active = 0;
            add_event(s, EEV_PILLAR_END, -1, k, pl->y, pl->ground);
            if (s->ice_request_count < ENEMY_MAX_PILLARS) {
                s->ice_requests[s->ice_request_count][0] = pl->y;
                s->ice_requests[s->ice_request_count++][1] = pl->ground;
            }
        }
    }
}

void enemies_update(Enemies *s, Player *p, const Level *lv, const CollisionGrid *grid, float dt) {
    s->event_count = 0;
    zk40_level = lv;
    zk40_grid = grid;
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].type == PEV_RESPAWN || (s->layout_unloaded && p->events[i].type == PEV_WARP)) {
            /* Wipe the stage: bullets and trash vanish, weak effects stop, everyone returns. */
            for (int k = 0; k < s->count; k++)
                if (s->e[k].alive && enemy_weakened(&s->e[k])) add_event(s, EEV_RECOVER, k, -1, s->e[k].y, s->e[k].z);
            for (int k = 0; k < ENEMY_MAX_BULLETS; k++)
                if (s->bullets[k].active) add_event(s, EEV_BULLET_VANISH, -1, k, s->bullets[k].pos[1], s->bullets[k].pos[2]);
            for (int k = 0; k < ENEMY_MAX_TRASH; k++) trash_vanish(s, k);
            for (int k = 0; k < ENEMY_MAX_XELS; k++)
                if (s->xels[k].active) add_event(s, EEV_XEL_VANISH, -1, k, s->xels[k].pos[1], s->xels[k].pos[2]);
            enemies_reset(s);
        }
    if (s->hold_fire) {
        for (int k = 0; k < ENEMY_MAX_BULLETS; k++) {
            if (!s->bullets[k].active) continue;
            s->bullets[k].active = 0;
            add_event(s, EEV_BULLET_VANISH, -1, k, s->bullets[k].pos[1], s->bullets[k].pos[2]);
        }
        for (int k = 0; k < ENEMY_MAX_TRASH; k++) trash_vanish(s, k);
    }
    update_pillars(s, p, dt);  /* advance existing pillars before Zk14 can spawn one this tick */
    float pb[4];
    player_box(p, pb);
    pb[0] = fminf(pb[0], p->previous_y - 34.0f);
    pb[2] = fmaxf(pb[2], p->previous_y + 34.0f);
    pb[1] = fminf(pb[1], p->previous_z);
    pb[3] = fmaxf(pb[3], p->previous_z + (p->crouch ? 60.0f : 128.0f));
    const float rb[4] = {fminf(p->y, p->previous_y) - RESORPTION_EXTENT,
                         fminf(p->z, p->previous_z) + 64.0f - RESORPTION_EXTENT,
                         fmaxf(p->y, p->previous_y) + RESORPTION_EXTENT,
                         fmaxf(p->z, p->previous_z) + 64.0f + RESORPTION_EXTENT};
    int shot_target[PLAYER_MAX_SHOTS];  /* enemy index, ENEMY_MAX + trash index (bProjTarget), 2 ENEMY_MAX + Zk01 index
                                           (its shield), or -1 */
    float shot_hit_y[PLAYER_MAX_SHOTS];
    int shot_shield_part[PLAYER_MAX_SHOTS];
    uint64_t shot_enemies[PLAYER_MAX_SHOTS][2] = {{0}};
    /* Select nearest enemy along each world-clipped shot sweep, independent of spawn order. */
    for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
        const Shot *shot = &p->shots[k];
        shot_target[k] = -1;
        float nearest = 1e30f;
        float distances[ENEMY_MAX * 3];
        for (int candidate = 0; candidate < ENEMY_MAX * 3; candidate++) distances[candidate] = -1.0f;
        if (!shot->swept || player_shot_inert(shot)) continue;
        /* Powered buster / freeze shots pierce enemies (shields still stop them). */
        const int pierce = shot->powered && (shot->kind == SHOT_BUSTER || (shot->kind == SHOT_FREEZE && !shot->ray));
        const int ray_cryo = player_shot_is_ray_cryo(shot);
        for (int i = 0; i < s->count * 2 + ENEMY_MAX_TRASH; i++) {
            float b[4];
            int code = i, shield_part = 0;
            if (i < s->count) {
                const Enemy *e = &s->e[i];
                /* depth from Beck's plane: shells start at the arm socket, up to ~65 off it (slim Zk16 is 22) */
                if (!e->alive || e->appear > 0.0f || !enemy_solid(s, e) ||
                    fabsf(s->plane_x + e->x - p->plane_x) > INFO[e->type].radius + enemy_shot_extent(shot) ||
                    ((shot->kind == SHOT_RICOCHET || (shot->kind == SHOT_FREEZE && shot->ray)) &&
                     (shot->enemy_hits[i >> 6] >> (i & 63) & 1u))) continue;
                /* Zk36: only its MN9Shell_Zk36Eye takes hits (while its collision is on); the body refracts. */
                if (e->type == ENEMY_ZK36) {
                    if (!e->barrier) continue;
                    zk36_eye_box(e, b);
                } else
                    shot_box(e, b);
            } else if (i < s->count + ENEMY_MAX_TRASH) {
                const EnemyTrash *tr = &s->trash[i - s->count];
                if (!tr->active || tr->state == TRASH_HELD) continue;
                const float tb[4] = {tr->pos[1] - TRASH_RADIUS, tr->pos[2] - TRASH_RADIUS, tr->pos[1] + TRASH_RADIUS,
                                     tr->pos[2] + TRASH_RADIUS};
                memcpy(b, tb, sizeof(b));
                code = ENEMY_MAX + i - s->count;
            } else {
                const Enemy *e = &s->e[i - s->count - ENEMY_MAX_TRASH];
                if (!e->alive || (!zk01_shielded(e) && !zk27_shielded(s, e) && !(e->type == ENEMY_ZK09 && e->barrier) &&
                                  !zk19_barriers_up(e) && !zk34_barriers_up(e) && !zk36_shields_up(e) &&
                                  !zk35_shields_up(e)) ||
                    e->appear > 0.0f) continue;
                const float sb[4] = {e->shield_y - SHIELD_RADIUS, e->shield_z - SHIELD_HALF, e->shield_y + SHIELD_RADIUS,
                                     e->shield_z + SHIELD_HALF};
                memcpy(b, sb, sizeof(b));
                if (enemy_zk27_shield(e->type)) box(e, b);
                if (e->type == ENEMY_ZK09) {
                    b[0] = e->barrier_from[1] - 15.0f;
                    b[2] = e->barrier_from[1] + 15.0f;
                    b[1] = fminf(e->barrier_from[2], e->barrier_to[2]);
                    b[3] = fmaxf(e->barrier_from[2], e->barrier_to[2]);
                }
                if (e->type == ENEMY_ZK19)  /* the nearer of its two MN9Shell_Zk19Barrier */
                    zk19_barrier_box(e, fabsf(shot->pos[2] - e->laser_to[2]) < fabsf(shot->pos[2] - e->laser_from[2]), b);
                if (e->type == ENEMY_ZK34) zk34_barrier_box(e, b);
                if (e->type == ENEMY_ZK36 || e->type == ENEMY_ZK36SAW || e->type == ENEMY_ZK35) {
                    shield_part = zk36_shield_box(e, shot, b);
                    if (!shield_part) continue;
                }
                code = 2 * ENEMY_MAX + i - s->count - ENEMY_MAX_TRASH;
            }
            const float distance = sweep_distance(shot, b);
            distances[code] = distance;
            /* Gm46 still takes the hit, but must not hide a farther blocking contact on this sweep. */
            if (ray_cryo && code < s->count && s->e[code].type == ENEMY_GM46) continue;
            if (distance >= 0.0f && distance < nearest && (!pierce || code >= 2 * ENEMY_MAX)) {
                nearest = distance;
                shot_target[k] = code;
                shot_shield_part[k] = shield_part;
                shot_hit_y[k] = shot->previous_y + distance * shot->dir;
            }
        }
        if (pierce || ray_cryo) {
            for (int target = 0; target < s->count; target++) {
                if (!pierce && s->e[target].type != ENEMY_GM46) continue;
                const uint64_t bit = UINT64_C(1) << (target & 63);
                if (distances[target] >= 0.0f && distances[target] < nearest && !(shot->enemy_hits[target >> 6] & bit))
                    shot_enemies[k][target >> 6] |= bit;
            }
        }
        if (pierce) {
            for (int target = 0; target < ENEMY_MAX_TRASH; target++) {
                if (distances[ENEMY_MAX + target] < 0.0f || distances[ENEMY_MAX + target] >= nearest ||
                    (shot->trash_hits & (1u << target))) continue;
                p->shots[k].trash_hits |= 1u << target;
                player_shot_impact(p, k, s->trash[target].pos[1], s->trash[target].pos[2]);
                trash_explode(s, p, target, 1);
            }
        } else if (shot_target[k] >= 0 && shot_target[k] < ENEMY_MAX) {
            shot_enemies[k][shot_target[k] >> 6] |= UINT64_C(1) << (shot_target[k] & 63);
        }
    }
    /* MN9Shell_Zk05Trash.TakeDamage -> StartExplosion; MN9Zk01Shield (HitShield) stops the shot. */
    for (int k = 0; k < PLAYER_MAX_SHOTS; k++)
        if (shot_target[k] >= 2 * ENEMY_MAX) {
            Enemy *e = &s->e[shot_target[k] - 2 * ENEMY_MAX];
            if (e->type == ENEMY_ZK34 || e->type == ENEMY_ZK36 || e->type == ENEMY_ZK36SAW || e->type == ENEMY_ZK35) {
                prison_shield_hit(s, p, e, k, shot_hit_y[k], shot_shield_part[k]);
                continue;
            }
            Shot *shot = &p->shots[k];
            const float hit_y = shot_hit_y[k], span = shot->pos[1] - shot->previous_y;
            if (shot->ray == PLAYER_WEAPON_BATTALION) {
                if (fabsf(span) > 1e-3f)
                    shot->pos[2] = shot->previous_z + (shot->pos[2] - shot->previous_z) * (hit_y - shot->previous_y) / span;
                shot->pos[1] = hit_y;
                player_shot_shield(p, k, hit_y + shot->dir);
            } else block_shot(p, k, hit_y);
            add_event(s, EEV_SHIELD, shot_target[k] - 2 * ENEMY_MAX, -1, shot_hit_y[k], p->shots[k].pos[2]);
            if (zk01_shielded(e)) zk01_shield_hit(s, e);
        } else if (shot_target[k] >= ENEMY_MAX) {
            block_shot(p, k, shot_hit_y[k]);
            if (s->trash[shot_target[k] - ENEMY_MAX].active) trash_explode(s, p, shot_target[k] - ENEMY_MAX, 1);
        }
    for (int i = 0; i < s->count; i++) {
        Enemy *e = &s->e[i];
        if (!e->alive) continue;
        if (e->type == ENEMY_ZK32) zk32_head_update(e, lv, grid, dt);
        if (e->blown) {
            update_blown(s, p, i, lv, grid, dt);
            continue;
        }
        if (e->type == ENEMY_ZK09) zk09_adjust(e, lv, grid);
        if (e->appear > 0.0f) {
            if (e->announce) add_event(s, EEV_APPEAR, i, -1, e->y, e->z);
            e->announce = 0;
            e->appear -= dt;
            e->active = 0;
            continue;
        }
        if (e->story && e->story != 3) {  /* background scenery: idles, or holds still frozen (3: acts there) */
            e->active = zk24_weaken_start(e);
            if (e->active) e->weak_time += dt;  /* keep the weakened tint pulsing without allowing resorption */
            set_anim(s, e, EA_STAY);
            if (e->story == 1) e->to.time += dt * e->anim_rate;
            e->blend = 1.0f;
            continue;
        }
        /* Kismet-spawned enemies are part of a forced battle: they never sleep until Beck has left it behind. */
        const float active_range = e->type == ENEMY_ZK28 ? 2500 : e->type == ENEMY_ZK30 ? 2000 : ACTIVE_RANGE;
        e->active = (e->spawned && !e->may_rest) || (e->type == ENEMY_ZK29 && e->state != EST_IDLE) || e->state == EST_ZK30_RETREAT ||
                    (fabsf(s->plane_x - p->plane_x) < STORY_DEPTH &&
                     ((e->type == ENEMY_ZK29 || e->type == ENEMY_ZK30 ?
                       fabsf(e->y - p->y) < (e->type == ENEMY_ZK29 ? zk29_start_distance(e) : 2000) :
                       fabsf(e->y - p->y) < active_range && fabsf(e->z - (p->z + 64.0f)) < active_range) ||
                      (e->type == ENEMY_ZK11 && e->story == 3 && zk11_rain_field(e, p))));
        if (!e->active) continue;
        if (enemy_is_bs16(e->type)) {
            e->bs16_contact_grace = fmaxf(0.0f, e->bs16_contact_grace - dt);
            bs16_recover(s, e, dt);
        }
        /* Cryosphere freeze: half speed and FreezeDmage 4 every second; a weakened enemy is encased (StateFreeze). */
        float edt = dt;
        if (e->freeze > 0.0f) {
            e->freeze = fmaxf(0.0f, e->freeze - dt);
            if (!enemy_weakened(e)) {
                edt = dt * 0.5f;
                if ((e->freeze_tick -= dt) <= 0.0f) {
                    e->freeze_tick += 1.0f;
                    damage_enemy(s, p, i, 4, e->damage_dir);
                    if (!e->alive) continue;
                }
            }
        }
        /* Zk32 finishes its Damage clip and DamageStayTime before passing to StateFreeze. */
        const int encased = e->freeze > 0.0f && enemy_weakened(e) && !enemy_is_bs16(e->type) &&
            !(e->type == ENEMY_ZK32 && e->state == EST_WEAK);
        if (encased) edt = 0.0f;
        else e->state_time += dt;
        e->flash = fmaxf(0.0f, e->flash - dt);
        if (e->hold) {
            set_anim(s, e, EA_STAY);
            e->vy = 0.0f;
            if (e->type == ENEMY_ZK08) walker_physics(e, lv, grid, edt);
        } else if (encased) e->vy = 0.0f;
        else if (e->type == ENEMY_ZK08) update_zk08(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK05) update_zk05(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK06) (zk06_bs11(e) ? update_bs11_carrier : update_zk06)(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK01) update_zk01(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK04) update_zk04(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK09) update_zk09(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_BOX) update_box(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_DRUM) update_drum(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK02) update_zk02(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK03) update_zk03(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK22) update_zk22(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK23) update_zk23(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK24) update_zk24(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK28) update_zk28(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK29) update_zk29(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK30) update_zk30(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK17) update_zk17(s, e, p, edt);
        else if (e->type == ENEMY_ZK18) update_zk18(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK16) update_zk16(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK25) update_zk25(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK27) update_zk27(s, e, p, edt);
        else if (e->type == ENEMY_ZK26) update_zk26(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK26DIV) update_zk26_child(s, e);
        else if (enemy_zk27_shield(e->type)) update_zk27_shield(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK13) update_zk13(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK14) update_zk14(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK15) update_zk15(s, e, p, lv, grid, edt);
        else if (enemy_is_bs16(e->type)) update_bs16(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_BS02) update_bs02(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK31) update_zk31(s, e, p, edt);
        else if (e->type == ENEMY_ZK32) update_zk32(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK33) update_zk33(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK10) update_zk10(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK11) update_zk11(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK12) update_zk12(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK50) update_zk50(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK50H) update_zk50_head(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK51) update_zk51(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK52) update_zk52(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK19) update_zk19(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK20) update_zk20(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK21) update_zk21(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK34) update_zk34(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_GM46) update_gm46(s, e, p, edt);
        else if (enemy_is_zk40(e->type)) update_zk40(s, e, p, edt);
        else if (e->type == ENEMY_ZK36) update_zk36(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK36SAW) update_zk36_saw(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK35) update_zk35(s, e, p, lv, grid, edt);
        else if (e->type == ENEMY_ZK43) update_zk43(s, e);
        else if (e->type == ENEMY_ZK32BG) set_anim(s, e, EA_STAY);
        else if (e->type == ENEMY_BS03BIT)  /* steered by Dynatron (src/boss_bs03.h): phase 1 open, 2 turning, 3 open on Beck */
            set_anim(s, e, e->phase & 1 ? EA_OMEN : e->phase == 2 ? EA_ATTACK : EA_STAY);
        else if (e->type == ENEMY_BS03BARRIER) {
            /* Steered by Dynatron: phase 0 following, 1 opening, 2 rotating, 3 hit (BarrierDamage, then Opened). */
            e->state_time += edt;
            if (e->phase == 1 && e->state_time >= 0.1f) e->phase = 2;
            if (e->phase == 3 && e->state_time >= 0.57f) e->phase = 2;
            set_anim(s, e, e->phase == 0 ? EA_STAY : e->phase == 1 ? EA_OMEN : e->phase == 3 ? EA_DAMAGE : EA_WEAK);
        }
        else update_zk07(s, e, p, lv, grid, edt);
        if (!e->alive || e->state == EST_ZK29_CRASH || e->state == EST_ZK30_RETREAT) continue;
        /* Only absorbing ends MN9EnemyPawn's weakened state (EndWeaken): no recovery timer. Freezing a weakened enemy
           holds its absorb grade for FreezeResorptionGradeTime. */
        if (e->type != ENEMY_ZK26DIV && enemy_weakened(e) && e->freeze <= 10.0f - 3.0f) e->weak_time += dt;
        float eb[4];
        box(e, eb);
        /* Buster shots */
        for (int k = 0; k <= PLAYER_MAX_SHOTS && e->alive; k++) {
            const int tackle = k == PLAYER_MAX_SHOTS;
            const uint64_t bit = UINT64_C(1) << (i & 63);
            float attack_box[4];
            int blow_dir = 0;
            if (tackle) {
                float boxes[3][4];
                int dirs[3], hit = -1;
                const int volumes = (p->attack.enemy_hits[i >> 6] & bit) || !enemy_solid(s, e) ? 0 :
                                    player_attack_boxes(p, boxes, dirs);
                for (int v = 0; v < volumes && hit < 0; v++)
                    if (overlap(boxes[v], eb)) hit = v;
                if (hit < 0) continue;
                memcpy(attack_box, boxes[hit], sizeof(attack_box));
                blow_dir = dirs[hit];
                /* MN9Shell_Pl03Tackle.HitTouched: an enemy in resorption is the dash's to absorb */
                if (player_attack_tackle(p) && enemy_weakened(e)) continue;
                p->attack.enemy_hits[i >> 6] |= bit;
                if (!player_attack_zone(p) && (zk01_shielded(e) || (e->type == ENEMY_ZK09 && e->barrier))) {
                    const float shield_box[4] = {e->shield_y - SHIELD_RADIUS, e->shield_z - SHIELD_HALF,
                                                e->shield_y + SHIELD_RADIUS, e->shield_z + SHIELD_HALF};
                    if (overlap(attack_box, shield_box)) {
                        add_event(s, EEV_SHIELD, i, -1, e->shield_y, e->shield_z);
                        if (zk01_shielded(e)) zk01_shield_hit(s, e);
                        player_ray_tackle_bump(p);
                        continue;
                    }
                }
            } else {
                Shot *shot = &p->shots[k];
                float area[4];
                if (player_shot_area(shot, area)) {
                    /* bZoneHit blasts / propellers: every body in range, shields ignored, once per pulse. */
                    if ((shot->enemy_hits[i >> 6] & bit) || !enemy_solid(s, e)) continue;
                    const float x = s->plane_x + e->x;
                    if (player_shot_is_brandish_bomb(shot)) {
                        if (!player_shot_area_reaches(shot, x, e->y, e->z)) continue;
                    } else if (!overlap(area, eb) ||
                               (player_shot_is_pyro_blast(shot) && !player_pyro_blast_hits_cylinder(shot, x, eb))) continue;
                    shot->enemy_hits[i >> 6] |= bit;
                    damage_enemy(s, p, i, bs16_damage(e, p, shot, player_shot_damage(shot)), e->y >= shot->pos[1] ? 1 : -1);
                    player_area_contact_rumble(p, shot);
                    continue;
                }
                if (!(shot_enemies[k][i >> 6] & bit)) continue;
                shot->enemy_hits[i >> 6] |= bit;
                const int dir = shot->dir > 0 ? 1 : -1;
                if (shot->kind != SHOT_BUSTER) {
                    const int cryo_pass = player_shot_is_ray_cryo(shot) && e->type == ENEMY_GM46;
                    if (!cryo_pass && !(shot->powered && !shot->ray && shot->kind == SHOT_FREEZE)) {
                        const float span = shot->pos[1] - shot->previous_y;
                        if (fabsf(span) > 1e-3f)
                            shot->pos[2] = shot->previous_z + (shot->pos[2] - shot->previous_z) *
                                           (shot_hit_y[k] - shot->previous_y) / span;
                        shot->pos[1] = shot_hit_y[k];
                    }
                    const int freeze = shot->kind == SHOT_FREEZE;
                    const int damage = cryo_pass ? player_shot_damage(shot) :
                        player_shot_strike(p, k, i, e->y, e->z);
                    if (shot->kind == SHOT_RICOCHET) {
                        float hurt[4];
                        shot_box(e, hurt);
                        player_shot_struck(p, k, i, hurt);
                    }
                    if (freeze && !shot->ray && e->type == ENEMY_DRUM) {  /* MN9Shell_Spw02FreezeBullet */
                        drum_freeze(e);
                        continue;
                    }
                    /* CheckBadStatus: HE_Ice freezes for FreezeTime (MN9EnemyController default 10 s). */
                    if (freeze && !e->hold && e->type != ENEMY_BOX && e->type != ENEMY_DRUM && e->type != ENEMY_BS03BIT) {  /* bCanGotoStateFreeze */
                        if (e->freeze <= 0.0f) game_rumble_offer(&p->weapon_rumble, RUMBLE_TICK);
                        e->freeze = 10.0f;
                        e->freeze_tick = 1.0f;
                    }
                    if (damage > 0) damage_enemy(s, p, i, bs16_damage(e, p, shot, damage), dir);
                    continue;
                }
                if (shot->powered) player_shot_impact(p, k, e->y, e->z);
                else stop_shot(p, k, shot_hit_y[k]);
                damage_enemy(s, p, i, bs16_damage(e, p, shot, player_shot_damage(shot)), dir);
                continue;
            }
            if (p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_MIC &&
                tackle_blow(s, p, i, player_attack_damage(p), blow_dir, (attack_box[0] + attack_box[2]) * 0.5f)) {
                /* MN9Shell_Spw04Tackle.HitTouched with Result.bBlow: CriticalHitEffect / Se, NotifyBlow */
                float c[3];
                enemy_center(s, e, c);
                player_tackle_blow(p, blow_dir, c[1], c[2]);
                continue;
            }
            const int armor = e->type == ENEMY_ZK15 && e->armor > 0;
            damage_enemy(s, p, i, bs16_damage(e, p, NULL, player_attack_damage(p)), p->facing);
            if (e->alive && e->health > 0 && !armor && enemy_bumps(e)) player_ray_tackle_bump(p);
            {
                float c[3];
                enemy_center(s, e, c);
                player_attack_struck_at(p, c[0], c[1], c[2]);
                /* MN9Shell_Spw04Tackle.HitTouched with Result.bDamage: HitEffect, NormalHitSe */
                if (p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_MIC) {
                    player_add_event(p, PEV_MIC_HIT, c[1], c[2], s->plane_x + e->x);
                    game_rumble_offer(&p->weapon_rumble, RUMBLE_LIGHT);
                }
            }
        }
        if (!e->alive || e->blown) continue;
        float tackle_box[4];
        if (!p->tackle_bump && player_attack_tackle(p) && player_attack_box(p, tackle_box) &&
            enemy_refracts(s, e, tackle_box)) {
            add_event(s, EEV_SHIELD, i, -1, (tackle_box[0] + tackle_box[2]) * 0.5f, (tackle_box[1] + tackle_box[3]) * 0.5f);
            player_ray_tackle_bump(p);
        }
        const int solid = enemy_solid(s, e);
        if (e->type == ENEMY_DRUM) {
            if (solid && drum_armed(e) && p->dead_time <= 0.0f && !p->hidden && overlap(eb, pb)) {
                drum_explode(s, p, e);
                continue;
            }
        } else
        /* A dash / swoop's resorption shell absorbs a weakened enemy; touching anything else hurts Beck. */
        if (e->type == ENEMY_BOX) {
            /* EncroachingOn: Beck takes EncroachDamage and the container explodes. */
            if (solid && p->dead_time <= 0.0f && !p->hidden && player_vulnerable(p) && overlap(eb, pb)) {
                player_hurt_combat(p, BOX_DAMAGE, e->y);
                box_break(s, e);
                continue;
            }
        } else if (p->dead_time <= 0.0f && enemy_weakened(e) && (p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE) &&
            overlap(eb, rb)) {
            absorb(s, p, e);
        } else if (solid && p->dead_time <= 0.0f && !enemy_weakened(e) && e->type != ENEMY_BS03BIT &&
                   e->type != ENEMY_BS03BARRIER && !(e->type == ENEMY_ZK51 && e->state == EST_ATTACK) &&
                   e->bs16_contact_grace <= 1e-5f && !gm46_harmless(e) && overlap(eb, pb)) {
            /* MyHitAttack.Damage: MN9Zk18Pawn 4, Zk13 ExitHitDamage while attacking, the MN9EnemyPawn default otherwise. */
            player_hurt_combat_at(p, e->type == ENEMY_ZK18 || e->type == ENEMY_ZK36 ? 4 :
                                  e->type == ENEMY_ZK13 && (e->state == EST_ATTACK || e->state == EST_RETURN) ?
                                  ZK13_EXIT_DAMAGE : CONTACT_DAMAGE, e->y, e->z);
        }
        if (e->type == ENEMY_ZK19 && zk19_barriers_up(e) && p->dead_time <= 0.0f) {
            float bb[4];
            for (int lower = 0; lower < 2; lower++) {
                zk19_barrier_box(e, lower, bb);
                if (overlap(bb, pb)) {
                    player_hurt_combat(p, ZK19_BARRIER_DAMAGE, e->y);
                    break;
                }
            }
        }
        if (zk34_barriers_up(e) && p->dead_time <= 0.0f) {
            /* MN9Shell_Zk34Barrier: HitAttack Damage 2; HitTouch on Call while searching -> StateFind. */
            float bb[4];
            zk34_barrier_box(e, bb);
            if (overlap(bb, pb)) {
                player_hurt_combat(p, ZK34_BARRIER_DAMAGE, e->y);
                if (zk34_passive(e)) zk34_goto(s, e, EST_HERALD);
            }
        }
        if (zk21_blasting(e) && p->dead_time <= 0.0f) {
            const float dy = p->y - e->y, dz = player_center_z(p) - e->z;
            if (dy * dy + dz * dz <= ZK21_BLAST_RADIUS * ZK21_BLAST_RADIUS) player_hurt_combat(p, ZK21_BLAST_DAMAGE, e->y);
        }
        if (e->type == ENEMY_ZK26DIV) continue;
        const float next_anim_time = e->to.time + edt * e->anim_rate;
        if (e->type == ENEMY_ZK52) zk52_footstep_notifies(s, e, next_anim_time);
        e->to.time = next_anim_time;
        e->from.time += edt;
        e->overlay.time += edt;
        const float blend_time = e->type == ENEMY_ZK14 && e->anim == EA_FALL ? 0.001f : 0.12f;
        e->blend = fminf(1.0f, e->blend + dt / blend_time);
    }
    /* MN9Shell_Bs16Ball.DestroyParent: the puck goes with the last of the pair. */
    const int puck = bs16_puck(s);
    if (puck >= 0) {
        /* NotifyAllowCharge every NotifyAllowChargeTime; CheckHealth once the pair is down to one HealthMax */
        EnemyBullet *ball = &s->bullets[puck];
        int health = 0, allow = ball->delay <= 0.0f && (ball->charge_timer += dt) + 1e-5f >= BS16_ALLOW_TIME;
        if (allow) ball->charge_timer = 0.0f;
        for (int i = 0; i < s->count; i++)
            if (s->e[i].alive && enemy_is_bs16(s->e[i].type)) health += s->e[i].health;
        if (!ball->health_checked && health <= INFO[ENEMY_BS16P].health) ball->health_checked = allow = 1;
        for (int i = 0; allow && i < s->count; i++)
            if (s->e[i].alive && enemy_is_bs16(s->e[i].type)) s->e[i].allow_charge = 1;
        int pair = 0;
        for (int i = 0; i < s->count && !pair; i++) pair = s->e[i].alive && enemy_is_bs16(s->e[i].type);
        if (!pair) {
            s->bullets[puck].active = 0;
            add_event(s, EEV_BULLET_VANISH, -1, puck, s->bullets[puck].pos[1], s->bullets[puck].pos[2]);
        }
    }
    /* StateBind: carried containers follow the carrier's 'Box' socket, drums its 'Dram' (their Location is the middle). */
    for (int i = 0; i < s->count; i++) {
        Enemy *b = &s->e[i];
        if (!b->alive || (b->type != ENEMY_BOX && b->type != ENEMY_DRUM) || b->carry < 0) continue;
        const Enemy *c = &s->e[b->carry];
        float at[3];
        if (!c->alive || c->carry != i) {
            b->carry = -1;
            b->state = EST_FALL;
        } else if (b->type == ENEMY_DRUM) {
            const int socket = enemy_socket(s, c, "Dram", at);
            b->x = c->x;
            b->y = socket ? at[1] : c->y;
            b->z = socket ? at[2] : c->z - INFO[ENEMY_ZK06].half_height;
        } else if (enemy_socket(s, c, "Box", at)) {
            /* SetBase on 'Box' (socket frame = mesh frame in the bind pose): Location, the mesh origin, sits on the
               socket; e->z is the middle of the mesh (its StaticMeshComponent is the collision). */
            b->x = c->x;
            b->y = at[1];
            b->z = at[2] + INFO[ENEMY_BOX].half_height;
        } else {
            b->x = c->x;
            b->y = c->y;
            b->z = c->z - INFO[ENEMY_ZK06].half_height - INFO[ENEMY_BOX].half_height;
        }
    }
    update_weapon_links(s, p);
    update_bullets(s, p, lv, grid, dt);
    update_trash(s, p, lv, grid, dt);
    update_xels(s, p, dt);
    ray_search(s, p);
    if (lv->wire_floor_count) {
        /* GetMaterialBelowFeet traces from the pawn centre down by twice its collision half-height. */
        for (int i = 0; i < s->event_count; i++) {
            EnemyEvent *event = &s->events[i];
            if (event->type != EEV_ZK52_FOOTSTEP && event->type != EEV_ZK52_LAND && event->type != EEV_ZK52_DOWN)
                continue;
            const float y = event->pos[1], z = event->pos[2];
            const float floor = collide_down(grid, lv, y, z, z - 2.0f * INFO[ENEMY_ZK52].half_height);
            if (COLLIDE_HIT_GROUND(floor) && level_wire_floor_at(lv, y, floor)) event->level |= ZK52_EVENT_WIRE_FLOOR;
        }
    }
}

void enemy_center(const Enemies *s, const Enemy *e, float out[3]) {
    out[0] = s->plane_x + e->x;
    out[1] = e->y;
    out[2] = e->z;
}

float enemy_visibility_radius(const Enemy *e) {
    /* Ray's background Zk50s keep enemy_center at the authored mesh anchor. The mirrored, scaled VsRayStay A/B/C
       loops reach about 489 units from it (ray_tentacles samples every key interval at all six placements).
       Round up to leave room between samples. Combat Zk50s and all other actors keep the old radius. */
    return enemy_zk50_background(e) ? 550.0f : 200.0f;
}

int enemy_socket(const Enemies *s, const Enemy *e, const char *name, float out[3]) {
    static float skin[128][12];
    float m[12];
    enemy_model(s, e, m);
    enemy_pose(s, e, skin);
    return character_socket(s->models[e->type], name, (const float (*)[12])skin, m, out);
}

int enemy_socket_frame(const Enemies *s, const Enemy *e, const char *name, int quarter, float pos[3], float rows[9]) {
    static float skin[128][12];
    const Character *c = s->models[e->type];
    float m[12];
    enemy_model(s, e, m);
    enemy_pose(s, e, skin);
    for (uint32_t index = 0; index < c->socket_count; index++) {
        if (strcmp(c->sockets[index].name, name)) continue;
        const float *bind = c->inv_bind[c->sockets[index].bone], *pose = skin[c->sockets[index].bone];
        float axes[3][3];
        for (int k = 0; k < 3; k++) {
            float local[3], length = 0.0f;
            for (int j = 0; j < 3; j++)
                local[j] = bind[k] * pose[j] + bind[3 + k] * pose[3 + j] + bind[6 + k] * pose[6 + j];
            local[0] = -local[0];  /* UE's mesh X is mirrored against the exported mesh */
            for (int j = 0; j < 3; j++) {
                axes[k][j] = local[0] * m[j] + local[1] * m[3 + j] + local[2] * m[6 + j];
                length += axes[k][j] * axes[k][j];
            }
            length = length > 1e-12f ? 1.0f / sqrtf(length) : 0.0f;
            for (int j = 0; j < 3; j++) axes[k][j] *= length;
        }
        /* RelativeRotation pitch quarter * 16384: X turns towards Z. */
        const float sign = quarter > 0 ? 1.0f : -1.0f;
        for (int j = 0; j < 3; j++) {
            rows[j] = quarter ? sign * axes[2][j] : axes[0][j];
            rows[3 + j] = axes[1][j];
            rows[6 + j] = quarter ? -sign * axes[0][j] : axes[2][j];
        }
        return character_socket(c, name, (const float (*)[12])skin, m, pos);
    }
    return 0;
}

void enemy_gauge(const Enemies *s, const Enemy *e, float out[3]) {
    float m[12];
    enemy_model(s, e, m);
    for (int k = 0; k < 3; k++) out[k] = m[6 + k] * INFO[e->type].gauge + m[9 + k];
}

void enemy_model(const Enemies *s, const Enemy *e, float out[12]) {
    if (e->blown && e->blow_angle != 0.0f) {
        /* StateBlow.UpdateRotation: DesiredPitch turns it about its side axis (the view axis) round its centre. */
        Enemy still = *e;
        still.blown = 0;
        enemy_model(s, &still, out);
        const float a = e->blow_angle * 0.017453293f, ca = cosf(a), sa = sinf(a);
        for (int row = 0; row < 4; row++) {
            float *v = out + 3 * row;
            const float y = row == 3 ? v[1] - e->y : v[1], z = row == 3 ? v[2] - e->z : v[2];
            v[1] = y * ca - z * sa + (row == 3 ? e->y : 0.0f);
            v[2] = y * sa + z * ca + (row == 3 ? e->z : 0.0f);
        }
        return;
    }
    if (e->type == ENEMY_ZK36SAW && zk36_saw_model(s, e, out)) return;
    if (enemy_zk27_shield(e->type) && e->phase == 0 && e->carry >= 0 && e->carry < s->count) {
        const Enemy *owner = &s->e[e->carry];
        const Character *model = s->models[owner->type];
        if (owner->type == ENEMY_ZK27 && model) {
            float skin[128][12], parent[12], position[3], aim[3], up[3];
            const int left = e->type == ENEMY_ZK27L;
            enemy_model(s, owner, parent);
            enemy_pose(s, owner, skin);
            if (character_socket(model, left ? "L_weapon" : "R_weapon", skin, parent, position) &&
                character_socket(model, left ? "L_weapon_Aim" : "R_weapon_Aim", skin, parent, aim) &&
                character_socket(model, left ? "L_weapon_Up" : "R_weapon_Up", skin, parent, up)) {
                float al = 0, ul = 0;
                for (int k = 0; k < 3; k++) {
                    aim[k] -= position[k];
                    up[k] -= position[k];
                    al += aim[k] * aim[k];
                    ul += up[k] * up[k];
                }
                if (al > .000001f && ul > .000001f) {
                    al = sqrtf(al);
                    ul = sqrtf(ul);
                    for (int k = 0; k < 3; k++) aim[k] /= al, up[k] /= ul;
                    const float side[3] = {up[1] * aim[2] - up[2] * aim[1],
                        up[2] * aim[0] - up[0] * aim[2], up[0] * aim[1] - up[1] * aim[0]};
                    /* Shield RotOrigin yaw -16384 is applied after its owning weapon socket. */
                    for (int k = 0; k < 3; k++) {
                        out[k] = -side[k];
                        out[3 + k] = aim[k];
                        out[6 + k] = up[k];
                        out[9 + k] = position[k];
                    }
                    return;
                }
            }
        }
    }
    if (e->type == ENEMY_ZK26 || e->type == ENEMY_ZK26DIV) {
        const float side = e->type == ENEMY_ZK26DIV ? -1 : 1;
        const float angle = e->angle * 0.017453293f, cosine = cosf(angle), sine = sinf(angle);
        if (e->variant & 1) {
            const float model[12] = {0, -side, 0, side * cosine, 0, side * sine, -sine, 0, cosine,
                                    s->plane_x + e->x + 33.5f * side * cosine, e->y, e->z + 33.5f * side * sine};
            memcpy(out, model, sizeof(model));
        } else {
            const float model[12] = {side * sine, -side * cosine, 0, side * cosine, side * sine, 0, 0, 0, 1,
                                    s->plane_x + e->x + 33.5f * side * cosine, e->y + 33.5f * side * sine, e->z};
            memcpy(out, model, sizeof(model));
        }
        return;
    }
    if (e->type == ENEMY_ZK02) {
        /* Rotation (DesiredRoll by SpotType): local +Z points out of its surface (up_y, up_z). */
        const float c = cosf(e->yaw), sn = sinf(e->yaw);
        float b[9] = {c, sn, 0, -sn, c, 0, 0, 0, 1};
        for (int k = 0; k < 3; k++) {
            float *v = b + 3 * k;
            const float x = v[0], y = v[1], z = v[2];
            if (e->up_z < 0.0f) v[0] = -x, v[1] = y, v[2] = -z;        /* ceiling: 180 degrees about Y */
            else if (e->up_y < 0.0f) v[0] = x, v[1] = -z, v[2] = y;    /* right wall: out towards -Y */
            else if (e->up_y > 0.0f) v[0] = x, v[1] = z, v[2] = -y;    /* left wall: out towards +Y */
        }
        const float m[12] = {b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], s->plane_x, e->y, e->z};
        memcpy(out, m, sizeof(m));
        return;
    }
    if (e->type == ENEMY_ZK05) {
        /* UpdateRotation to yaw 16384 / 49152 plus Zk05_AnimTree's AnimNodeMirror: a mirror along Y. */
        const float k = INFO[e->type].scale, f = (float)e->facing;
        const float m[12] = {k, 0, 0, 0, f * k, 0, 0, 0, k, s->plane_x, e->y, e->z + INFO[e->type].mesh_z};
        memcpy(out, m, sizeof(m));
        return;
    }
    if (e->type == ENEMY_ZK16 && e->roll != 0.0f) {
        /* DesiredRoll (ceiling type: 180, back to 0 in StateRollingFall) about its facing axis, around the cylinder
           centre; the mesh origin is at its feet. */
        const float a = e->roll * 0.017453293f, cr = cosf(a), sr = sinf(a), c = cosf(e->yaw), sn = sinf(e->yaw);
        const float mz = INFO[ENEMY_ZK16].mesh_z;
        const float m[12] = {c * cr, sn * cr, sr, -sn, c, 0, -c * sr, -sn * sr, cr,
                             s->plane_x + e->x - c * sr * mz, e->y - sn * sr * mz, e->z + mz * cr};
        memcpy(out, m, sizeof(m));
        return;
    }
    if (e->type == ENEMY_ZK14) {
        /* Native mesh yaw -90, actor yaw +/-90 and DesiredRoll 180. UpdateRolling changes DesiredPitch in the air.
           Translate the mesh before rotating it: the -50 offset lifts the upside-down idle mesh to the surface. */
        const float a = e->roll * 0.017453293f, c = cosf(a), sn = sinf(a), f = (float)e->spawn_facing;
        const float mz = INFO[e->type].mesh_z;
        const float m[12] = {-f, 0, 0, 0, f * c, sn, 0, f * sn, -c,
                             s->plane_x + e->x, e->y + f * sn * mz, e->z - c * mz};
        memcpy(out, m, sizeof(m));
        return;
    }
    if (e->type == ENEMY_ZK13 && e->state != EST_IDLE) {
        /* DesiredPitch = the Roll Angle of its NowMoveVec (local -Z, turned about X). */
        const float a = e->angle * 0.017453293f, c = cosf(a), sn = sinf(a);
        const float mz = INFO[e->type].mesh_z;
        const float m[12] = {1, 0, 0, 0, c, -sn, 0, sn, c, s->plane_x + e->x, e->y + sn * mz, e->z + c * mz};
        memcpy(out, m, sizeof(m));
        return;
    }
    if (e->type == ENEMY_DRUM) {
        float at[3], r[9];
        if (e->carry >= 0 && enemy_socket_frame(s, &s->e[e->carry], "Dram", 0, at, r)) {
            /* A mirrored carrier mirrors its socket frame; the drum itself keeps its winding. */
            const float side = enemy_mirrored(&s->e[e->carry]) ? 1.0f : -1.0f;
            const float m[12] = {side * r[0], side * r[1], side * r[2], r[3], r[4], r[5], r[6], r[7], r[8], at[0] - DRUM_HALF_LENGTH * r[6],
                                 at[1] - DRUM_HALF_LENGTH * r[7], at[2] - DRUM_HALF_LENGTH * r[8]};
            memcpy(out, m, sizeof(m));
            return;
        }
        /* Drop: mesh pitch 90 lays it across the plane, Rotation.Roll turns it. */
        const float a = e->angle * 0.017453293f, c = cosf(a), sn = sinf(a);
        const float m[12] = {0, sn, c, 0, c, -sn, -1, 0, 0, s->plane_x + e->x + DRUM_HALF_LENGTH, e->y, e->z};
        memcpy(out, m, sizeof(m));
        return;
    }
    if (e->type == ENEMY_BS03BIT) {
        /* Actor yaw 0: the disc faces the camera, turned by its Rotation.Roll (local +Z points where it flies). */
        const float a = e->angle * 0.017453293f, c = cosf(a), sn = sinf(a);
        const float m[12] = {0, -c, sn, 1, 0, 0, 0, sn, c, s->plane_x + e->x, e->y, e->z};
        memcpy(out, m, sizeof(m));
        return;
    }
    if (e->type == ENEMY_ZK50) {
        if (enemy_zk50_background(e)) {
            /* InitSpot sets BackGroundZkRotator, but retail PHYS_Flying clears Roll in physicsRotation
               (neither bCrawler nor bRollToDesired), even while ST_BackGround's script Tick does nothing.
               Keep the authored pitch/yaw and apply the skeletal mesh's RotOrigin yaw -16384 first. */
            const float k = 3.14159265f / 32768.0f, pitch = e->param[0] * k, yaw = e->param[1] * k;
            const float sp = sinf(pitch), cp = cosf(pitch), sy = sinf(yaw), cy = cosf(yaw);
            const float m[12] = {sy, -cy, 0, cp * cy, cp * sy, sp, -sp * cy, -sp * sy, cp,
                                 s->plane_x + e->x, e->base_y, e->base_z};
            memcpy(out, m, sizeof(m));
            return;
        }
        const float c = cosf(e->yaw), sn = sinf(e->yaw);
        const float m[12] = {c, sn, 0, -sn, c, 0, 0, 0, 1, s->plane_x + e->x, e->base_y, e->base_z};
        memcpy(out, m, sizeof(m));
        return;
    }
    /* Meshes face +Y at yaw 0; walkers turn their body towards the camera (-X) a little. */
    float tilt = 0.0f;
    if (e->type == ENEMY_ZK08) tilt = e->state == EST_MOVE || e->state == EST_WILD ? ZK08_MOVE_YAW : ZK08_OTHER_YAW;
    const float yaw = e->yaw + (e->yaw < 1.5707963f ? tilt : -tilt);
    const float c = cosf(yaw), sn = sinf(yaw);
    const float bob = e->type == ENEMY_ZK07 && e->state != EST_WEAK ? sinf(e->bob * 3.0f) * 6.0f : 0.0f;
    /* Zk07_AnimTree's AnimNodeMirror (CurrentYawLR): past facing the camera the mesh is mirrored along its side axis,
       so the Zk07 keeps showing its face; facing -Y this is a mirror along Y. */
    const float mx = enemy_mirrored(e) ? -1.0f : 1.0f;
    const float m[12] = {mx * c, mx * sn, 0, -sn, c, 0, 0, 0, 1, s->plane_x + e->x, e->y,
                         e->z + INFO[e->type].mesh_z + bob};
    memcpy(out, m, sizeof(m));
    if (e->state == EST_ZK29_CRASH) {
        const float speeds[3] = {180, 45, 45};
        for (int axis = 0; axis < 3; axis++) {
            const float t = fminf(e->state_time, speeds[axis] / 180);
            const float a = (speeds[axis] - 90 * t) * t * .017453293f;
            const float ca = cosf(a), sa = sinf(a);
            const int j = (axis + 1) % 3, k = (axis + 2) % 3;
            for (int row = 0; row < 3; row++) {
                float *v = out + row * 3;
                const float old = v[j];
                v[j] = old * ca - v[k] * sa;
                v[k] = old * sa + v[k] * ca;
            }
        }
    }
}

/* LOOPS -1: the layer plays its clip backwards (Node_ReversalRev, Rate -1). */
static AnimLayer forward_layer(const Character *c, AnimLayer l) {
    if (l.loop < 0) {
        l.time = fmaxf(0.0f, character_clip_length(c, l.clip) - l.time);
        l.loop = 0;
    }
    return l;
}

static int enemy_skin_mirrored(const Enemy *e) {
    return enemy_zk50_background(e) ||
           (e->facing < 0 && (e->type == ENEMY_BS02 || e->type == ENEMY_ZK25 || enemy_is_zk40(e->type)));
}

static void enemy_pose_compute(const Enemy *e, const Character *c, const AnimLayer *from, const AnimLayer *to,
                               int overlay, float (*skin)[12]);

/* Zk24_Physics while asleep (StartRagdoll fixes M_Spine1): its skeleton is loose parts, and the body groups without a
   constraint to the spine (exported piece index in bone flag bits 4..6) lie scattered on the floor, turned about the
   view axis. Rest angles and offsets stand in for the physics simulation (PORT CHOICE). StateWakeUp blends them back
   to the animation by PhysicsWeight, so the robot reassembles. */
#define ZK24_PIECES 6
#define ZK24_PIECE(flags) (((flags) >> 4) & 7u)

/* Row-vector rotation about unit axis u: the transpose of the column-vector Rodrigues matrix. */
static void axis_rotation(const float u[3], float a, float r[3][3]) {
    const float cs = cosf(a), sn = sinf(a), t = 1.0f - cs;
    const float m[3][3] = {{cs + t * u[0] * u[0], t * u[0] * u[1] + sn * u[2], t * u[0] * u[2] - sn * u[1]},
                           {t * u[0] * u[1] - sn * u[2], cs + t * u[1] * u[1], t * u[1] * u[2] + sn * u[0]},
                           {t * u[0] * u[2] + sn * u[1], t * u[1] * u[2] - sn * u[0], cs + t * u[2] * u[2]}};
    memcpy(r, m, sizeof(m));
}

static void zk24_pieces(const Enemy *e, const Character *c, float (*skin)[12]) {
    static const float angle[ZK24_PIECES] = {0.0f, 1.35f, -1.45f, 1.57f, -1.5f, 0.6f};
    static const float side[ZK24_PIECES] = {0.0f, -55.0f, 60.0f, -25.0f, 20.0f, 85.0f};
    const float w = e->ragdoll, flip = ((int)(e->spawn_y / 64.0f) & 1) ? -1.0f : 1.0f;
    const float mx = enemy_mirrored(e) ? -1.0f : 1.0f, cy = cosf(e->yaw), sy = sinf(e->yaw);
    const float axis[3] = {mx * cy, -sy, 0.0f}, lateral[3] = {mx * sy, cy, 0.0f};  /* world X and Y, model space */
    float joint[64][3], pivot[ZK24_PIECES][3], low[ZK24_PIECES];
    int found[ZK24_PIECES] = {0};
    if (c->bone_count > 64) return;
    for (uint32_t b = 0; b < c->bone_count; b++) {
        const float *bind = c->inv_bind[b];
        float rest[3];
        for (int k = 0; k < 3; k++)
            rest[k] = -(bind[9] * bind[k * 3] + bind[10] * bind[k * 3 + 1] + bind[11] * bind[k * 3 + 2]);
        for (int k = 0; k < 3; k++)
            joint[b][k] = rest[0] * skin[b][k] + rest[1] * skin[b][3 + k] + rest[2] * skin[b][6 + k] + skin[b][9 + k];
        const uint32_t piece = ZK24_PIECE(c->bone_flags[b]);
        if (piece && piece < ZK24_PIECES && !found[piece]) {
            found[piece] = 1;
            memcpy(pivot[piece], joint[b], sizeof(pivot[piece]));
            low[piece] = 1e30f;
        }
    }
    float r[3][3];
    for (uint32_t b = 0; b < c->bone_count; b++) {
        const uint32_t piece = ZK24_PIECE(c->bone_flags[b]);
        if (!piece || piece >= ZK24_PIECES) continue;
        axis_rotation(axis, angle[piece] * flip, r);
        const float *p = pivot[piece], d[3] = {joint[b][0] - p[0], joint[b][1] - p[1], joint[b][2] - p[2]};
        low[piece] = fminf(low[piece], p[2] + d[0] * r[0][2] + d[1] * r[1][2] + d[2] * r[2][2]);
    }
    for (uint32_t b = 0; b < c->bone_count; b++) {
        const uint32_t piece = ZK24_PIECE(c->bone_flags[b]);
        if (!piece || piece >= ZK24_PIECES) continue;
        axis_rotation(axis, angle[piece] * flip * w, r);
        const float *p = pivot[piece];
        /* Resting on the floor (model z 0 = the feet) with a margin for the part's own thickness. */
        const float shift[3] = {lateral[0] * side[piece] * flip * w, lateral[1] * side[piece] * flip * w,
                                (14.0f - low[piece]) * w};
        float m[12];
        memcpy(m, skin[b], sizeof(m));
        for (int row = 0; row < 4; row++) {
            const float o = row == 3 ? 1.0f : 0.0f;
            const float v[3] = {m[row * 3] - o * p[0], m[row * 3 + 1] - o * p[1], m[row * 3 + 2] - o * p[2]};
            for (int col = 0; col < 3; col++)
                skin[b][row * 3 + col] = v[0] * r[0][col] + v[1] * r[1][col] + v[2] * r[2][col] +
                                         o * (p[col] + shift[col]);
        }
    }
}

void enemy_pose(const Enemies *s, const Enemy *e, float (*skin)[12]) {
    const Character *c = s->models[e->type];
    if (c->clip_count == 0) {  /* the container: one static bone */
        for (uint32_t b = 0; b < c->bone_count; b++) {
            static const float identity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
            memcpy(skin[b], identity, sizeof(identity));
        }
        return;
    }
    const int overlay = e->type == ENEMY_ZK07 || e->type == ENEMY_ZK06 || e->type == ENEMY_ZK10 ||
                        (e->type == ENEMY_ZK04 && !enemy_weakened(e)) || e->type == ENEMY_ZK35;
    const AnimLayer from = forward_layer(c, e->from), to = forward_layer(c, e->to);
    const uintptr_t at = (uintptr_t)e, first = (uintptr_t)s->e;
    const int slot = at >= first && at < (uintptr_t)(s->e + ENEMY_MAX) && c->bone_count <= POSE_CACHE_BONES ?
                     (int)(e - s->e) : -1;
    PoseKey key;
    memset(&key, 0, sizeof(key));
    key.owner = s;
    key.model = c;
    key.from = from;
    key.to = to;
    key.blend = e->blend;
    if (overlay) key.overlay = e->overlay;
    key.overlay_on = overlay;
    key.mirrored = enemy_skin_mirrored(e);
    key.aim = e->type == ENEMY_ZK09 || e->type == ENEMY_ZK25 || e->type == ENEMY_ZK03 ? e->aim : e->type == ENEMY_ZK28 || e->type == ENEMY_ZK10 ||
              e->type == ENEMY_ZK27 || enemy_zk27_shield(e->type) || e->type == ENEMY_ZK26 || e->type == ENEMY_ZK26DIV ? e->roll :
              e->type == ENEMY_ZK24 ? e->ragdoll : e->type == ENEMY_ZK34 ? e->aim : 0.0f;
    key.aim2 = e->type == ENEMY_ZK34 ? e->roll :
               e->type == ENEMY_ZK25 || enemy_is_zk40(e->type) ? (float)e->facing : 0.0f;
    key.aim_target = e->type == ENEMY_ZK25 ? e->target_y : 0;
    if (slot >= 0 && pose_cache[slot].valid && memcmp(&pose_cache[slot].key, &key, sizeof(key)) == 0) {
        memcpy(skin, pose_cache[slot].pose, c->bone_count * sizeof(skin[0]));
        if (e->type == ENEMY_ZK32 && e->head_debris) zk32_head_pose(s, e, skin);
        return;
    }
    enemy_pose_compute(e, c, &from, &to, overlay, skin);
    if (slot >= 0) {
        pose_cache[slot].key = key;
        pose_cache[slot].valid = 1;
        memcpy(pose_cache[slot].pose, skin, c->bone_count * sizeof(skin[0]));
    }
    if (e->type == ENEMY_ZK32 && e->head_debris) zk32_head_pose(s, e, skin);
}

static void enemy_pose_compute(const Enemy *e, const Character *c, const AnimLayer *from, const AnimLayer *to,
                               int overlay, float (*skin)[12]) {
    character_pose(c, from, to, e->blend, overlay ? &e->overlay : NULL, overlay ? 1.0f : 0.0f, BONE_SHOT, skin);
    if (enemy_skin_mirrored(e)) character_mirror(c, skin);
    if (e->type == ENEMY_ZK34) {
        /* SkelControlWheel NeckRotation (M_Neck branch, BONE_SHOT) and ArmRotation (M_ArmRoot, piece 1), both
           WheelRollAxis AXIS_Y in bone space. */
        for (int wheel = 0; wheel < 2; wheel++) {
            const float degrees = wheel ? e->roll : e->aim;
            if (degrees == 0.0f) continue;
            int root = -1;
            for (uint32_t bone = 0; bone < c->bone_count && root < 0; bone++) {
                const int in = wheel ? ZK24_PIECE(c->bone_flags[bone]) == 1u : (c->bone_flags[bone] & BONE_SHOT) != 0;
                const int parent_in = c->parents[bone] >= 0 &&
                    (wheel ? ZK24_PIECE(c->bone_flags[c->parents[bone]]) == 1u
                           : (c->bone_flags[c->parents[bone]] & BONE_SHOT) != 0);
                if (in && !parent_in) root = (int)bone;
            }
            if (root < 0) continue;
            /* The root bone's animated axis and pivot in mesh space. */
            const float *bind = c->inv_bind[root], *pose = skin[root];
            float rest[3], pivot[3], axis[3], local[3] = {bind[1], bind[4], bind[7]};
            for (int k = 0; k < 3; k++)
                rest[k] = -(bind[9] * bind[k * 3] + bind[10] * bind[k * 3 + 1] + bind[11] * bind[k * 3 + 2]);
            for (int k = 0; k < 3; k++) {
                pivot[k] = rest[0] * pose[k] + rest[1] * pose[3 + k] + rest[2] * pose[6 + k] + pose[9 + k];
                axis[k] = local[0] * pose[k] + local[1] * pose[3 + k] + local[2] * pose[6 + k];
            }
            const float length = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
            if (length < 1e-6f) continue;
            for (int k = 0; k < 3; k++) axis[k] /= length;
            float r[3][3], q[3];
            axis_rotation(axis, degrees * 0.017453293f, r);
            for (int k = 0; k < 3; k++) q[k] = pivot[k] - (pivot[0] * r[0][k] + pivot[1] * r[1][k] + pivot[2] * r[2][k]);
            for (uint32_t bone = 0; bone < c->bone_count; bone++) {
                const int in = wheel ? ZK24_PIECE(c->bone_flags[bone]) == 1u : (c->bone_flags[bone] & BONE_SHOT) != 0;
                if (!in) continue;
                float m[12];
                memcpy(m, skin[bone], sizeof(m));
                for (int row = 0; row < 3; row++)
                    for (int col = 0; col < 3; col++)
                        skin[bone][row * 3 + col] = m[row * 3] * r[0][col] + m[row * 3 + 1] * r[1][col] + m[row * 3 + 2] * r[2][col];
                for (int col = 0; col < 3; col++)
                    skin[bone][9 + col] = m[9] * r[0][col] + m[10] * r[1][col] + m[11] * r[2][col] + q[col];
            }
        }
    }
    if (e->type == ENEMY_ZK24 && e->ragdoll > 0.0f) zk24_pieces(e, c, skin);
    if (e->type == ENEMY_ZK03) {
        /* SkelControlSingleBone Gunpod_Rotation: Roll = GunAngle added in M_Gunpod_2's bone space (BONE_SHOT). */
        int root = -1;
        for (uint32_t bone = 0; bone < c->bone_count && root < 0; bone++)
            if ((c->bone_flags[bone] & BONE_SHOT) &&
                (c->parents[bone] < 0 || !(c->bone_flags[c->parents[bone]] & BONE_SHOT))) root = (int)bone;
        if (root >= 0) {
            const float *bind = c->inv_bind[root], *pose = skin[root];
            float rest[3], pivot[3], axis[3];
            for (int k = 0; k < 3; k++)
                rest[k] = -(bind[9] * bind[k * 3] + bind[10] * bind[k * 3 + 1] + bind[11] * bind[k * 3 + 2]);
            for (int k = 0; k < 3; k++) {
                pivot[k] = rest[0] * pose[k] + rest[1] * pose[3 + k] + rest[2] * pose[6 + k] + pose[9 + k];
                axis[k] = bind[0] * pose[k] + bind[3] * pose[3 + k] + bind[6] * pose[6 + k];
            }
            const float length = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
            if (length > 1e-6f) {
                for (int k = 0; k < 3; k++) axis[k] /= length;
                float r[3][3], q[3];
                axis_rotation(axis, -e->aim * 0.017453293f, r);  /* UE roll turns the other way round X */
                for (int k = 0; k < 3; k++) q[k] = pivot[k] - (pivot[0] * r[0][k] + pivot[1] * r[1][k] + pivot[2] * r[2][k]);
                for (uint32_t bone = 0; bone < c->bone_count; bone++) {
                    if (!(c->bone_flags[bone] & BONE_SHOT)) continue;
                    float m[12];
                    memcpy(m, skin[bone], sizeof(m));
                    for (int row = 0; row < 3; row++)
                        for (int col = 0; col < 3; col++)
                            skin[bone][row * 3 + col] = m[row * 3] * r[0][col] + m[row * 3 + 1] * r[1][col] + m[row * 3 + 2] * r[2][col];
                    for (int col = 0; col < 3; col++)
                        skin[bone][9 + col] = m[9] * r[0][col] + m[10] * r[1][col] + m[11] * r[2][col] + q[col];
                }
            }
        }
    }
    if (e->type == ENEMY_ZK25 && e->aim != 0.0f) {
        const uint32_t piece = e->facing > 0 ? 1u : 2u;
        int root = -1;
        for (uint32_t bone = 0; bone < c->bone_count && root < 0; bone++)
            if (ZK24_PIECE(c->bone_flags[bone]) == piece &&
                (c->parents[bone] < 0 || ZK24_PIECE(c->bone_flags[c->parents[bone]]) != piece)) root = (int)bone;
        if (root >= 0) {
            const float *bind = c->inv_bind[root];
            const float *pose = skin[root];
            float rest[3], p[3];
            for (int axis = 0; axis < 3; axis++)
                rest[axis] = -(bind[9] * bind[axis * 3] + bind[10] * bind[axis * 3 + 1] + bind[11] * bind[axis * 3 + 2]);
            for (int axis = 0; axis < 3; axis++)
                p[axis] = rest[0] * pose[axis] + rest[1] * pose[3 + axis] + rest[2] * pose[6 + axis] + pose[9 + axis];
            const char *socket = e->facing > 0 ? "FireR" : "FireL";
            int gun = -1;
            for (uint32_t index = 0; index < c->socket_count; index++)
                if (!strcmp(c->sockets[index].name, socket)) gun = (int)c->sockets[index].bone;
            if (gun < 0) return;
            const float *gun_bind = c->inv_bind[gun], *gun_pose = skin[gun];
            float direction[3], magnitude = 0;
            for (int axis = 0; axis < 3; axis++) {
                direction[axis] = (e->facing > 0 ? -1 : 1) *
                    (gun_bind[0] * gun_pose[axis] + gun_bind[3] * gun_pose[3 + axis] + gun_bind[6] * gun_pose[6 + axis]);
                magnitude += direction[axis] * direction[axis];
            }
            if (magnitude < 1e-12f) return;
            for (int axis = 0; axis < 3; axis++) direction[axis] /= sqrtf(magnitude);
            const float target = e->target_y != 0 ? e->target_y : e->aim;
            const float down = (90 + target) * .017453293f;
            const float desired[3] = {0, cosf(down), -sinf(down)};
            float a[3] = {direction[1] * desired[2] - direction[2] * desired[1],
                          direction[2] * desired[0] - direction[0] * desired[2],
                          direction[0] * desired[1] - direction[1] * desired[0]};
            const float length = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
            if (length > 1e-6f) {
                for (int axis = 0; axis < 3; axis++) a[axis] /= length;
                float r[3][3], q[3];
                const float dot = direction[0] * desired[0] + direction[1] * desired[1] + direction[2] * desired[2];
                axis_rotation(a, acosf(fmaxf(-1, fminf(1, dot))) * fminf(1, fabsf(e->aim / target)), r);
                for (int k = 0; k < 3; k++) q[k] = p[k] - (p[0] * r[0][k] + p[1] * r[1][k] + p[2] * r[2][k]);
                for (uint32_t bone = 0; bone < c->bone_count; bone++) {
                    if (ZK24_PIECE(c->bone_flags[bone]) != piece) continue;
                    float m[12];
                    memcpy(m, skin[bone], sizeof(m));
                    for (int row = 0; row < 3; row++)
                        for (int col = 0; col < 3; col++)
                            skin[bone][row * 3 + col] = m[row * 3] * r[0][col] + m[row * 3 + 1] * r[1][col] + m[row * 3 + 2] * r[2][col];
                    for (int col = 0; col < 3; col++)
                        skin[bone][9 + col] = m[9] * r[0][col] + m[10] * r[1][col] + m[11] * r[2][col] + q[col];
                }
            }
        }
    }
        if ((e->type == ENEMY_ZK28 || e->type == ENEMY_ZK10 || e->type == ENEMY_ZK27 || enemy_zk27_shield(e->type) ||
            e->type == ENEMY_ZK26 || e->type == ENEMY_ZK26DIV) && e->roll != 0.0f) {
        /* SkelControlWheel (AXIS_Z, bone space): spin the M_Tire branch (Zk10: M_Flame, FlameBarWheel) about the tire bone's own Z axis. */
        int root = -1;
        for (uint32_t bone = 0; bone < c->bone_count && root < 0; bone++)
            if ((c->bone_flags[bone] & BONE_SHOT) &&
                (c->parents[bone] < 0 || !(c->bone_flags[c->parents[bone]] & BONE_SHOT))) root = (int)bone;
        if (root < 0) return;
        const float *bind = c->inv_bind[root];
        const int roll_axis = e->type == ENEMY_ZK27 ? 1 : 2;
        float p[3], a[3] = {bind[roll_axis], bind[3 + roll_axis], bind[6 + roll_axis]};
        for (int axis = 0; axis < 3; axis++)
            p[axis] = -(bind[9] * bind[axis * 3] + bind[10] * bind[axis * 3 + 1] + bind[11] * bind[axis * 3 + 2]);
        const float length = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        if (length < 1e-6f) return;
        for (int axis = 0; axis < 3; axis++) a[axis] /= length;
        if (e->type == ENEMY_ZK10) {
            /* The wheel turns M_Flame's posed frame: the FlameHerald-extended segments turn with it as one rod. */
            const float *pose = skin[root];
            float pivot[3], axis[3], r[3][3], q[3];
            for (int k = 0; k < 3; k++) {
                pivot[k] = p[0] * pose[k] + p[1] * pose[3 + k] + p[2] * pose[6 + k] + pose[9 + k];
                axis[k] = a[0] * pose[k] + a[1] * pose[3 + k] + a[2] * pose[6 + k];
            }
            const float n = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
            if (n < 1e-6f) return;
            for (int k = 0; k < 3; k++) axis[k] /= n;
            axis_rotation(axis, e->roll * 0.017453293f, r);
            for (int k = 0; k < 3; k++) q[k] = pivot[k] - (pivot[0] * r[0][k] + pivot[1] * r[1][k] + pivot[2] * r[2][k]);
            for (uint32_t bone = 0; bone < c->bone_count; bone++) {
                if (!(c->bone_flags[bone] & BONE_SHOT)) continue;
                float m[12];
                memcpy(m, skin[bone], sizeof(m));
                for (int row = 0; row < 4; row++)
                    for (int col = 0; col < 3; col++)
                        skin[bone][row * 3 + col] = m[row * 3] * r[0][col] + m[row * 3 + 1] * r[1][col] +
                                                    m[row * 3 + 2] * r[2][col] + (row == 3 ? q[col] : 0.0f);
            }
            return;
        }
        const float angle = e->roll * 0.017453293f, cs = cosf(angle), sn = sinf(angle), t = 1.0f - cs;
        /* Row-vector rotation: the transpose of the column-vector Rodrigues matrix. */
        const float r[3][3] = {{cs + t * a[0] * a[0], t * a[0] * a[1] + sn * a[2], t * a[0] * a[2] - sn * a[1]},
                               {t * a[0] * a[1] - sn * a[2], cs + t * a[1] * a[1], t * a[1] * a[2] + sn * a[0]},
                               {t * a[0] * a[2] + sn * a[1], t * a[1] * a[2] - sn * a[0], cs + t * a[2] * a[2]}};
        float q[3];
        for (int k = 0; k < 3; k++) q[k] = p[k] - (p[0] * r[0][k] + p[1] * r[1][k] + p[2] * r[2][k]);
        for (uint32_t bone = 0; bone < c->bone_count; bone++) {
            if (!(c->bone_flags[bone] & BONE_SHOT)) continue;
            float m[12];
            memcpy(m, skin[bone], sizeof(m));
            for (int row = 0; row < 3; row++)
                for (int col = 0; col < 3; col++)
                    skin[bone][row * 3 + col] = r[row][0] * m[col] + r[row][1] * m[3 + col] + r[row][2] * m[6 + col];
            for (int col = 0; col < 3; col++)
                skin[bone][9 + col] = q[0] * m[col] + q[1] * m[3 + col] + q[2] * m[6 + col] + m[9 + col];
        }
    }
    if (e->type == ENEMY_ZK09 && e->aim != 0.0f) {
        float pivot[3] = {0};
        int root = -1;
        for (uint32_t bone = 0; bone < c->bone_count; bone++)
            if ((c->bone_flags[bone] & BONE_SHOT) &&
                (c->parents[bone] < 0 || !(c->bone_flags[c->parents[bone]] & BONE_SHOT))) {
                root = (int)bone;
                break;
            }
        if (root < 0) return;
        const float *bind = c->inv_bind[root];
        float rest[3];
        for (int axis = 0; axis < 3; axis++)
            rest[axis] = -(bind[9] * bind[axis * 3] + bind[10] * bind[axis * 3 + 1] + bind[11] * bind[axis * 3 + 2]);
        for (int axis = 0; axis < 3; axis++)
            pivot[axis] = rest[0] * skin[root][axis] + rest[1] * skin[root][3 + axis] +
                          rest[2] * skin[root][6 + axis] + skin[root][9 + axis];
        const float cosine = cosf(e->aim), sine = sinf(e->aim);
        for (uint32_t bone = 0; bone < c->bone_count; bone++) {
            if (!(c->bone_flags[bone] & BONE_SHOT)) continue;
            for (int row = 0; row < 4; row++) {
                const float y = skin[bone][row * 3 + 1] - (row == 3 ? pivot[1] : 0.0f);
                const float z = skin[bone][row * 3 + 2] - (row == 3 ? pivot[2] : 0.0f);
                skin[bone][row * 3 + 1] = y * cosine - z * sine + (row == 3 ? pivot[1] : 0.0f);
                skin[bone][row * 3 + 2] = y * sine + z * cosine + (row == 3 ? pivot[2] : 0.0f);
            }
        }
    }
}

void enemy_tint(const Enemy *e, float out[3]) {
    for (int k = 0; k < 3; k++) out[k] = 0.9f;
    if (e->flash > 0.0f) {
        out[0] = out[1] = out[2] = 2.0f;
    } else if (enemy_weakened(e)) {
        /* Linear colour * clamp(WeakenBodyColor + (Weake_Max - Weake_Min) * (1 + sin(2pi * Weake_Speed * t)) / 2);
           the drawn colour is gamma-encoded, so the factor is applied as its square root. */
        const float pulse = 0.25f * (1.0f + sinf(e->weak_time * 3.14159265f));
        for (int k = 0; k < 3; k++) out[k] = 0.9f * sqrtf(fminf(WEAKEN_BODY_COLOR[e->type][k] + pulse, 1.0f));
    } else if (e->freeze > 0.0f || (e->type == ENEMY_DRUM && e->armor)) {
        /* eff_freeze frosts the body: a cold tint stands in for it. */
        out[0] = 0.55f;
        out[1] = 0.85f;
        out[2] = 1.25f;
    }
}

void enemy_weaken_effect_color(int type, float out[3]) {
    for (int k = 0; k < 3; k++) out[k] = WEAKEN_EFFECT_COLOR[type][k];
}

float enemy_effect_scale(int type) {
    /* EffectScale: Zk07 0.8, Zk16 0.5, Zk11/Zk18/Zk20 2, MN9EnemyPawn default 1; Zk40 m_size 1.5, l_size 2 */
    if (type == ENEMY_ZK40M) return 1.5f;
    if (type == ENEMY_ZK40L || type == ENEMY_ZK20) return 2.0f;
    if (type == ENEMY_ZK36) return 2.5f;
    return type == ENEMY_ZK07 ? 0.8f : type == ENEMY_ZK18 || type == ENEMY_ZK11 ? 2.0f : type == ENEMY_ZK16 ? 0.5f : 1.0f;
}
