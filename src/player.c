/* Side-scrolling controller for Beck, tuned with the game's own MN9PlayerPawn defaults. */
#include "player.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define GRAVITY -1800.0f          /* WorldInfo.DefaultGravityZ */
/* Measured on the original (per-frame Location at 62 fps): Beck rises and falls at twice the world gravity,
   so the 1400 launch peaks at 272 and a full jump lasts 0.77 s. */
#define RISE_GRAVITY (GRAVITY * 2.0f)
#define FALL_GRAVITY (GRAVITY * 2.0f)
#define TERMINAL_VELOCITY 1300.0f /* MN9Pawn.TerminalVelocity */
/* Measured ground movement: walking ramps up at AccelRate 2048, a released walk keeps ~35% per frame. */
#define GROUND_ACCEL 2048.0f
#define GROUND_BRAKE 64.0f
/* Air control approaches the steering target at 4.3/s, capped at 1.067x unless already faster. */
#define AIR_RATE 4.3f
#define AIR_TARGET 2.06f
#define AIR_CAP 1.067f
#define WALK_SPEED 500.0f         /* MoveSpeedWalk */
#define DASH_SPEED 1800.0f        /* MoveSpeedDashMax */
/* Effective momentum and steering after leaving a dash, calibrated to original Mine stage traces. */
#define DASH_JUMP_CARRY_MAX 1530.0f
#define DASH_JUMP_AIR_TARGET 1.97f
#define DASH_TIME 0.4f            /* DashTime: longest held dash */
#define DASH_SUBTRACT_TIME 0.1f   /* DashSubtractTime: full speed; also the shortest (released) dash */
#define JUMP_SPEED 1400.0f        /* JumpHeight */
#define JUMP_BUFFER 0.08f         /* JumpPrecedeTime */
#define COYOTE_TIME 0.08f         /* FallJumpRespiteTime */
#define RADIUS 34.0f              /* OriginRadius */
#define HEIGHT 128.0f             /* 2 * OriginHeight */
#define CROUCH_HEIGHT 60.0f       /* 2 * CrouchHeight */
#define STEP_UP 36.0f
#define SNAP_DOWN 40.0f
#define CORNER_NUDGE 12.0f       /* rising: sidestep up to this far around an overhang's edge */
#define MAX_FALL 2400.0f
#define DASH_BUFFER 0.2f          /* DashPrecedeTime */
#define SWOOP_SPEED 1000.0f       /* SwoopSpeed */
#define SWOOP_READY 0.2f          /* SwoopReadyTime */
#define SWOOP_LAND_TIME 0.1f      /* SwoopLandRigitTime */
#define SWOOP_EXTRA_FALL 500.0f   /* SwoopTVExtend */
#define COLO_SWOOP_REVEAL_TIME 0.1f  /* ToggleHidden_14 -> PlayerDemoSwooping */
#define WATER_GRAVITY_SCALE (300.0f / 1800.0f)  /* MN9WaterVolume.GravityZ / WorldInfo.DefaultGravityZ */
#define WATER_TERMINAL 700.0f     /* MN9WaterVolume.TerminalVelocity: GetRise/GetFallTerminalVelocity in water */
#define SLIP_ACCEL 1024.0f        /* MN9PlayerPawn.BaseChange on a bSlipFloor base: AccelRate */
#define SLIP_FRICTION 1.2f        /* .. CustomFriction */
#define SLIP_BRAKE 120.0f         /* port: a slide still comes to rest */
#define LADDER_SPEED 400.0f       /* LadderSpeed */
#define LADDER_REGRAB 0.3f        /* DisableLadderClimbTime */
#define SHOT_SPEED 500.0f         /* MN9Shell_Spw09Buster.Speed */
#define SHOT_MAX_SPEED 2000.0f    /* .MaxSpeed */
#define SHOT_ACCEL 20000.0f       /* .AccelRate */
#define SHOT_LIFE 0.7f            /* .LifeSpan */
#define SHOT_HOLD 0.35f           /* cannon arm stays out this long after the last shot */
#define DASH_MIN_SPEED 800.0f     /* MoveSpeedDashMin */
#define DASH_DECEL 6000.0f        /* DashSubtract, per second, inside the dash */
#define REDASH_TIME 0.05f         /* ReDashEnableTime */
#define REDASH_TIME_FALL 0.2f     /* ReDashEnableTimeFall: dash ended in the air */
#define PHOTON_HOLD 0.2f          /* MN9Pl01Pawn.EndDash: DashMaterialEndTimer */
#define LEDGE_IGNORE 0.2f         /* IgnoreLedgeCheckTime after letting go */
#define LEDGE_REACH 32.0f         /* LeadgeCheckLengthH: how far past the body a ledge's wall is looked for */
#define LEDGE_ROOM 32.0f          /* CheckLedgeLandEmptySpace: clear space above and into a ledge to hang from it */
/* StartLedgeHangServer: Location = edge - (radius + 2, height) from LedgeCheck's 1-unit-box hits (measured live). */
#define HANG_OFFSET 126.0f        /* feet below the ledge while hanging */
#define HANG_BACK 38.0f           /* body centre to the wall while hanging */
#define HANG_REACH 144.0f         /* LedgeCheck's down trace starts CollisionHeight + LeadgeCheckLengthV over Location */
#define ROLL_TOP 102.0f           /* highest top above the feet an air dash rolls over */
#define HANG_START_TIME 0.28f     /* Pl01_HangStart */
#define CLIMB_TIME 0.32f          /* Pl01_Climb (it carries the rise as root motion, ending at the actor) */
#define ROLL_TIME 0.22f
#define HOOK_DROP 144.0f          /* StartHang: centre HangHeadDistance 80 under the hook, feet OriginHeight 64 lower */
#define HOOK_HEAD 170.0f          /* GetHangTrigger's HangLocation (M_Head + 20) above the feet: port estimate */
#define HOOK_RELOCK 0.2f          /* EndHang: ClearHangedTriggerTimer */
#define HIT_BACK_TIME 0.3f        /* HitBackTime */
#define HIT_BACK_HOP 500.0f       /* HitBackHopSpeed */
#define HIT_BACK_SPEED 250.0f     /* horizontal knockback: tuned by eye */
#define INVINCIBLE_TIME 1.5f      /* blink time after a hit: tuned by eye */
#define DEATH_TIME PLAYER_DEATH_TIME
#define MORIBUND_START 6          /* MoribundStartThreshold: idles with Pl01_StayDying at or below this */
#define MORIBUND_END 10           /* MoribundEndThreshold: back to Pl01_Stay at or above this */
#define DROP_TIME 0.35f
#define SHIFT_SIGN_TIME 0.15f     /* Pl01_ReverseJumpStartWait: the sign states FinishAnim before jumping */
#define BACK_JUMP_SPEED 800.0f    /* MoveSpeedBackJump (StartReverseJump also launches with it) */
#define BACK_SHOT_START 0.03f     /* BackJumpShotStartTime; then a looping BackJumpShotInterval timer */
#define BACK_SHOT_INTERVAL 0.08f  /* BackJumpShotInterval */
#define BACK_SHOT_COUNT 3         /* BackJumpShotNum */
#define BACK_SHOT_PITCH (-6144.0f / 65536.0f * 6.2831853f)  /* MN9Spw09Pawn.GetShellAim: Pitch 59392 while bBackJump */
#define CALL_DASH_SPEED 1200.0f   /* MN9Pl02Pawn MoveSpeedDashMax = MoveSpeedDashMin: no slowdown */
#define CALL_DASH_TIME 0.3f       /* MN9Pl02Pawn.DashTime */
#define CALL_SHOT_MAX_SPEED 1500.0f  /* MN9Shell_Pl02Buster.MaxSpeed / AccelRate */
#define CALL_SHOT_ACCEL 15000.0f
#define CALL_SHOTS 3
#define CALL_HOVER_BUOYANCY 0.5f  /* MN9Pl02Pawn.StartHover: FallBuoyancy / FallFriction */
#define CALL_HOVER_FRICTION 5.0f
#define CALL_BARRIER_MIN 0.2f     /* BarrierMinTime: the energy drain starts after it */
#define CALL_ENERGY_REGEN 5.0f    /* port choice: Beck's WeaponEnergyAutoRecoveryValue, every 4 s */
#define RAY_CLAW_WAIT 0.2f        /* CheckAttackW00: AttackWaitTimer, and the trigger's 0.2 s key buffer */
#define RAY_CLAW_HIT 0.15f        /* port: the scratch shell lives until the clip's AttackScratchEnd notify */
/* Finite "no hit" sentinels: -ffast-math assumes infinities never occur and folds comparisons with them. */
#define NO_GROUND COLLIDE_NO_GROUND
#define NO_CEILING COLLIDE_NO_CEILING
#define HIT_GROUND(z) COLLIDE_HIT_GROUND(z)
#define HIT_CEILING(z) COLLIDE_HIT_CEILING(z)

/* Pl02sp_AnimTree children by AnimActionState: Dashing plays start then loop, Hovering and LedgeClimbing their own
   clips, every other state Pl02sp_Stay. */
enum { BACKPACK_STAY, BACKPACK_DASH_START, BACKPACK_DASH_LOOP, BACKPACK_HOVER, BACKPACK_ROLLING, BACKPACK_EXCHANGE };
static const int BACKPACK_LOOPS[6] = {0, 0, 1, 1, 0, 0};
enum { A_STAY, A_RUN, A_RUNSTOP, A_JUMPSTART, A_JUMPUP, A_JUMPTOP, A_JUMPDOWN, A_LANDING,
       A_DASH_START, A_DASH_LOOP, A_DASH_FINISH, A_FLY_START, A_FLY_LOOP,
       A_SQUAT_START, A_SQUAT_LOOP, A_SQUAT_FINISH, A_FALL_HERALD, A_FALL_START, A_FALL_LOOP, A_FALL_FINISH,
       A_LADDER, A_LADDER_UP_END, A_SHOT_NORMAL, A_SHOT_LADDER, A_CLIMB, A_HANG_START, A_HANG_LOOP,
    A_DAMAGE_FRONT, A_DAMAGE_BACK, A_STAY_DYING, A_ROLL_START, A_ROLL_LOOP, A_ROLL_LAND, A_FLY_FINISH,
    A_SHIFT_SIGN, A_REVERSE_UP, A_BACK_JUMP, A_CATER_START, A_CATER_MOVE, A_CATER_END,
    A_CATER_UP, A_CATER_DOWN,
    A_SPW01_BLAST, A_SPW01_TIRED, A_SPW06_FALL, A_SPW07_SPIN, A_SPW07_DIZZY, A_SPW07_FALL_HERALD, A_SPW07_FALL,
    A_SPW07_FALL_END,
    /* upper-body overlays */
    A_SPW02_SHOT, A_SPW03_SHOT, A_SPW05_SHOT, A_SPW06_SHOT, A_SPW06_HOLD, A_SPW07_SLASH, A_SPW07_CHARGE_START,
    A_SPW07_CHARGE, A_SPW08_SHOT,
    /* Call and Ray */
    A_CALL_HOVER, A_RAY_CLAW1, A_RAY_CLAW2, A_RAY_CLAW3_HERALD, A_RAY_CLAW3, A_RAY_CLAW_RUN, A_RAY_CLAW_LADDER,
    A_RAY_CLAW_HANG, A_CREEP, A_CREEP_STAY, A_CREEP_MOVE, A_CREEP_GETUP, A_CREEP_DAMAGE,
    /* Ray's variation codes: DefShotAnimRep, W05ShotAnimRep */
    A_RAY_SHOT, A_RAY_SHOT_LADDER, A_RAY_SHOT_HANG, A_RAY_W05_SHOT, A_RAY_W05_SHOT_LADDER, A_RAY_W05_SHOT_HANG,
    A_RAY_W05_BACK_JUMP,
    /* W07SlashAnimRep and the bomb flow */
    A_RAY_W07_SLASH, A_RAY_W07_SLASH_LADDER, A_RAY_W07_SLASH_HANG, A_RAY_W07_CHARGE_START, A_RAY_W07_CHARGE,
    A_RAY_W07_BOMB_HERALD, A_RAY_W07_BOMB, A_RAY_W07_BOMB_RETURN,
    A_RAY_W06_SHOT, A_RAY_W06_SHOT_LADDER, A_RAY_W06_SHOT_HANG,
    A_RAY_W04_SHOT, A_RAY_W04_SHOT_UPPER, A_RAY_W04_SHOT_LADDER, A_RAY_W04_SHOT_HANG, A_RAY_W04_CATCH, A_SHOT_HANG,
    A_APPEAR,
    A_CATER_TURN_FIRST, A_CATER_TURN_SECOND, A_CATER_NORMAL_TURN_FIRST, A_CATER_NORMAL_TURN_SECOND,
    A_EXCHANGE,
    /* Pl03_AnimTree ChangeBegining / ChangeEnding (W03..W07 AnimRep their own pair) */
    A_RAY_CHANGE, A_RAY_CHANGE_RETURN, A_RAY_W03_CHANGE, A_RAY_W03_CHANGE_RETURN, A_RAY_W04_CHANGE,
    A_RAY_W04_CHANGE_RETURN, A_RAY_W05_CHANGE, A_RAY_W05_CHANGE_RETURN, A_RAY_W06_CHANGE, A_RAY_W06_CHANGE_RETURN,
    A_RAY_W07_CHANGE, A_RAY_W07_CHANGE_RETURN,
    /* AnimActionState LedgeHanging (Hanging = the hook's HangStart / HangLoop) */
    A_WALLHOLD_START, A_WALLHOLD_LOOP,
    A_RAY_W05_RETURN, A_RAY_W05_RETURN_LADDER, A_RAY_W05_RETURN_HANG,
    A_RAY_W06_RETURN, A_RAY_W06_RETURN_LADDER, A_RAY_W06_RETURN_HANG,
    A_RAY_W07_RETURN, A_RAY_W07_RETURN_LADDER,
    A_RAY_CLAW_RETURN, A_RAY_CLAW2_RETURN, A_RAY_CLAW3_RETURN, A_RAY_CLAW_RUN_RETURN,
    A_RAY_CLAW_LADDER_RETURN, A_RAY_CLAW_HANG_RETURN,
    A_RAY_SHOT_RETURN, A_RAY_SHOT_RETURN_LADDER, A_RAY_SHOT_RETURN_HANG,
    A_RAY_W04_RETURN, A_RAY_W04_RETURN_UP, A_RAY_W04_RETURN_LADDER, A_RAY_W04_RETURN_HANG,
    A_COUNT };
static const char *const CLIP_NAMES[A_COUNT] = {
    "Pl01_Stay", "Pl01_Run", "Pl01_RunStop", "Pl01_JumpStart", "Pl01_JumpUp", "Pl01_JumpTop", "Pl01_JumpDown",
    "Pl01_JumpLanding", "Pl01_DashNormalStart", "Pl01_DashNormalLoop", "Pl01_DashNormalFinish",
    "Pl01_DashFlyStart", "Pl01_DashFlyLoop", "Pl01_DashSquatStart", "Pl01_DashSquatLoop", "Pl01_DashSquatFinish",
    "Pl01_DashFallHerald", "Pl01_DashFallStart", "Pl01_DashFallLoop", "Pl01_DashFallFinish", "Pl01_LadderLoop",
    "Pl01_LadderUpEnd", "Spw09_ShotNormal", "Spw09_ShotLadder", "Pl01_Climb", "Pl01_HangStart", "Pl01_HangLoop",
    "PL01_DamageFront", "PL01_DamageBack", "Pl01_StayDying", "Pl01_RollingStart", "Pl01_RollingLoop",
    "Pl01_RollingLanding", "Pl01_DashFlyFinish", "Pl01_ReverseJumpStartWait", "Pl01_ReverseJumpUp",
    "Spw09_ShotBackJump", "Spw04_CaterMoveStart", "Spw04_CaterMove", "Spw04_CaterMoveEnd",
    "Spw04_CaterJumpUp", "Spw04_CaterJumpDown",
    "Spw01_ExplosionNormal", "Spw01_Tired", "Spw06_Fall", "Spw07_AttackRotation", "Spw07_AttackRotationEnd",
    "Spw07_AttackFallHerald", "Spw07_AttackFall", "Spw07_AttackFallEnd",
    "Spw02_ShotNormal", "Spw03_ShotNormal", "Spw05_ShotNormal", "Spw06_ShotNormal", "Spw06_SetNormal",
    "Spw07_AttackNormal", "Spw07_AttackChargeStart", "Spw07_AttackCharge", "Spw08_ShotNormal",
    "Pl02_Hover", "Pl03_W00_AttackNormal", "Pl03_W00_Attack2nd", "Pl03_W00_Attack3rdHerald", "Pl03_W00_Attack3rd",
    "Pl03_W00_AttackRun", "Pl03_W00_AttackLadder", "Pl03_W00_AttackHang", "Pl02_Creep", "Pl02_CreepStay",
    "Pl02_CreepMove", "Pl02_CreepGetup", "Pl02_DamageCreep",
    "Pl03_W00_ShotNormal", "Pl03_W00_ShotLadder", "Pl03_W00_ShotHang", "Pl03_W05_ShotNormal", "Pl03_W05_ShotLadder",
    "Pl03_W05_ShotHang", "Pl03_W05_ShotBackJump",
    "Pl03_W07_SwordNormal", "Pl03_W07_SwordLadder", "Pl03_W07_SwordHang", "Pl03_W07_SwordChargeStart",
    "Pl03_W07_SwordCharge", "Pl03_W07_SwordBomHerald", "Pl03_W07_SwordBom", "Pl03_W07_SwordBomReturn",
    "Pl03_W06_ShotNormal", "Pl03_W06_ShotLadder", "Pl03_W06_ShotHang",
    "Pl03_W04_ShotNormal", "Pl03_W04_ShotUpper", "Pl03_W04_ShotLadder", "Pl03_W04_ShotHang", "Pl03_W04_WallCatchStart",
    "Spw09_ShotHang", "Pl01_Appearance", "Spw04_CaterReversionFirst", "Spw04_CaterReversionSecond",
    "Spw04_CaterNormalReversionFirst", "Spw04_CaterNormalTurnSecond", "Pl02_Exchange",
    "Pl03_W00_WeaponChange", "Pl03_W00_WeaponChangeReturn", "Pl03_W03_WeaponChange", "Pl03_W03_WeaponChangeReturn",
    "Pl03_W04_WeaponChange", "Pl03_W04_WeaponChangeReturn", "Pl03_W05_WeaponChange", "Pl03_W05_WeaponChangeReturn",
    "Pl03_W06_WeaponChange", "Pl03_W06_WeaponChangeReturn", "Pl03_W07_WeaponChange", "Pl03_W07_WeaponChangeReturn",
    "Pl01_WallHoldStart", "Pl01_WallHoldLoop",
    "Pl03_W05_ShotNormalReturn", "Pl03_W05_ShotLadderReturn", "Pl03_W05_ShotHangReturn",
    "Pl03_W06_ShotNormalReturn", "Pl03_W06_ShotLadderReturn", "Pl03_W06_ShotHangReturn",
    "Pl03_W07_SwordNormalReturn", "Pl03_W07_SwordLadderReturn",
    "Pl03_W00_AttackNormalReturn", "Pl03_W00_Attack2ndReturn", "Pl03_W00_Attack3rdReturn", "Pl03_W00_AttackRunReturn",
    "Pl03_W00_AttackLadderReturn", "Pl03_W00_AttackHangReturn",
    "Pl03_W00_ShotNormalReturn", "Pl03_W00_ShotLadderReturn", "Pl03_W00_ShotHangReturn",
    "Pl03_W04_ShotNormalReturn", "Pl03_W04_ShotUpperReturn", "Pl03_W04_ShotLadderReturn", "Pl03_W04_ShotHangReturn"};
static const int CLIP_LOOPS[A_COUNT] = {1, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 0,
                                        0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1,
                                        0, 1, 1, 1, 0, 0, 0, 0,
                                        0, 0, 0, 0, 0, 0, 0, 1, 0,
                                        1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0,
                                        0, 0, 0, 0, 0, 0, 0,
                                        0, 0, 0, 0, 1, 0, 0, 0,
                                        0, 0, 0,
                                        0, 0, 0, 0, 0, 0, 0,
                                        [A_WALLHOLD_LOOP] = 1};
_Static_assert(A_COUNT <= (int)(sizeof(((Player *)0)->clips) / sizeof(int)), "Player.clips too small");
/* Spw0N_AnimTree ChangeBegining / ChangeEnding: Pl01_Appearance (SequenceLength) at Rate -4, then 4; ChangeRigidTime 0. */
#define APPEAR_LENGTH 1.0833334f
#define CHANGE_TIME (APPEAR_LENGTH / 4.0f)

/* MN9Pl01Pawn WeaponEnergyAutoRecoveryValue (every 4 s) per weapon: class default 5, Spw01 / 02 / 04 / 06 10, Spw07 2,
   Spw08 40 (archetypes, read from the running original). */
static const float WEAPON_REGEN[PLAYER_WEAPON_COUNT] = {0, 10, 10, 5, 10, 5, 10, 2, 40};
/* MN9Pl03Pawn: Pl03Pawn archetype 20 for No1 and No4, class defaults otherwise (by SpecialWeaponNo). */
static const float RAY_REGEN[PLAYER_WEAPON_COUNT] = {0, 20, 10, 5, 20, 5, 5, 2, 2};
/* MN9Pl03Pawn.MaxAmmoCount (Shell_Pl03W0N in flight) and BackJumpShotNumTbl (Pl03Pawn: No5 5) */
static const int RAY_AMMO[PLAYER_WEAPON_COUNT] = {0, 0, 3, 2, 1, 5, 1, 0, 0};
static const int RAY_BACK_SHOTS[PLAYER_WEAPON_COUNT] = {0, 0, 3, 1, 0, 5, 0, 0, 0};
#define RAY_SHOT_POSE 0.5f        /* StateAttackShot: Sleep(0.5), then the 0.1 s return */
#define RAY_GATLING_WAIT 0.12f    /* CheckAttackW05: AttackWaitTimer */
#define RAY_FREEZE_SPEED 800.0f   /* MN9Shell_Pl03W02FreezeBullet.Speed */
#define RAY_FREEZE_LIFE 2.0f
#define RAY_FREEZE_BOUND 1200.0f  /* BoundShell: vertical speed off a floor / ceiling, horizontal x0.8 */
#define RAY_BLAST_LIFE 0.15f      /* MN9Shell_Pl03W01Blast.CustomLifeSpan; DamageRadius 320 */
#define RAY_BLAST_RADIUS 320.0f
#define RAY_STEALTH_MIN 0.2f      /* StealthMinTime: no drain before it */
#define RAY_SLASH_TIME 0.5f       /* StateAttackW07Slash: Sleep 0.1 (the shell), 0.3, Pl03SlashReturn 0.1 */
#define RAY_SLASH_CHARGE 0.6f     /* W07ChargeTimeMax */
/* StateAttackW07Bomb: Sleep(0.3), the bomb shell (Pl03_W07_SwordBom) for 1 s, then Pl03_W07_SwordBomReturn */
#define RAY_BOMB_START 0.3f
#define RAY_BOMB_RETURN 1.3f
#define RAY_BOMB_TIME 1.8f
#define RAY_BOMB_RADIUS 1000.0f   /* MN9Shell_Pl03W07Bomb.DamageRadius (HurtRadius2 when it goes) */
/* MN9Shell_Pl03W04Arm: MoveSpeed out to the goal and back, StopTime there (archetype 0.2); CheckW04Ledge's
   NearWallCheckLength, its round of enemies (NearWallCheckLength / 2 ahead) and how far above the head it looks */
#define RAY_DRILL_SPEED 3000.0f
#define RAY_DRILL_STOP 0.2f
#define RAY_DRILL_REACH 544.0f
#define RAY_DRILL_RISE 500.0f
/* Shell_Pl03W03ElecBullet: a wall stick spawns a pair of Shell_Pl03W03ElecBall every ElecBallRepeatTime (archetype
   0.6); they run along the surface at MoveSpeed for LifeSpan, CollisionRadius 36 off it */
#define RAY_RIPPLE_REPEAT 0.6f
#define RAY_RIPPLE_SPEED 1000.0f
#define RAY_RIPPLE_LIFE 2.0f
#define RAY_RIPPLE_RADIUS 36.0f
#define FORM_SHOT_HOLD 0.5f       /* StateAttackBuster: the shot arm stays out */
/* Spw01: ChargeLevelTime; Spw01_Blast{Low,Middle,High,Highest} DamageRadius / Damage / EnergyAmount (the powered
   ...2 archetypes: damage x1.5, half the energy). */
static const float PYRO_LEVEL_TIME[6] = {0, 0.01f, 2, 4, 8, 10};
static const float PYRO_RADIUS[6] = {0, 192, 320, 448, 576, 576};
static const int PYRO_DAMAGE[6][2] = {{0, 0}, {24, 36}, {40, 60}, {56, 84}, {80, 120}, {80, 120}};
static const float PYRO_ENERGY[6] = {0, 10, 20, 30, 40, 40};
#define PYRO_BLAST_TIME 0.3f      /* PlayerSpw01Blast Sleep(0.3) */
#define PYRO_BLAST_LIFE 0.15f     /* MN9Shell_Spw01Blast.CustomLifeSpan */
#define PYRO_OVERHEAT_TIME 3.0f   /* BlastLimitOverTime */
#define CRYO_SPEED 1200.0f        /* MN9Shell_Spw02FreezeBullet.Speed */
#define CRYO_LIFE 0.7f
#define CRYO_FALL_START 0.2f      /* gravity scaling 0 until the FallStart timer */
#define DYNA_SPEED 1600.0f        /* MN9Spw03BitPawn.Speed */
#define DYNA_LIFE 1.14f           /* .LifeSpan before sticking (powered x2) */
#define DYNA_REPEAT 0.3f          /* DamageRepeatTimer */
#define KILL_FLOOR_DAMAGE 2       /* port choice: walking the Prison's whole kill-floor stretch costs about half of 20 */
#define SPIKE_DAMAGE 4            /* port choice: Mine / Water Works / Factory traps hurt like a strong hit instead */
#define BATTALION_SPEED 1800.0f   /* MN9Shell_Spw05Bullet.Speed */
#define BATTALION_LIFE 0.78f
#define BATTALION_RANGE 2500.0f   /* RangeOverDistanceH / V (archetype) */
#define BATTALION_RANGE_POWERED_H 1400.0f  /* MN9Shell_Spw05Bullet_PoweredUp */
#define BATTALION_RANGE_POWERED_V 1000.0f
#define BATTALION_RELEASE 0.2f    /* MN9Spw05Pawn.EnableReleaseExplosionTime */
#define BLAST_PULSES 5            /* ExplosionCounter, ExplosionComboTimer 0.15 apart, each removed after 0.5 s */
#define RICOCHET_SPEED 2400.0f    /* MN9Shell_Spw08Ricochet.Speed */
#define RICOCHET_LIFE 2.0f
#define PROPELLER_SPEED 1000.0f   /* MN9Shell_Spw06Propeller.Speed / AccelRate / ShotTime / ReturnTime */
#define PROPELLER_ACCEL 10000.0f
#define PROPELLER_TIME 1.8f       /* MN9Shell_Spw06ShotPropeller.ShotTime */
#define PROPELLER_RETURN 0.5f
#define PROPELLER_RISE 150.0f     /* .RiseSpeed */
/* Traced in the original: the thrown propeller stays at its spawn point for ~0.14 s while its velocity keeps
   integrating (past TurnTimer0), then leaves at ~2000 already decelerating: a first swing of ~210, not ~390. */
#define PROPELLER_HOLD 0.14f
#define HOVER_BUOYANCY 0.35f      /* AMN9Pawn::NewFallVelocity FallBuoyancy / FallFriction while holding the propeller */
#define HOVER_FRICTION 5.0f
#define SPIN_TIME 1.0f            /* MN9Spw07Pawn.SpinSlashTime */
#define TACKLE_SPEED 1400.0f      /* MN9Spw04Pawn SPW04_TACKLE_SPEED */
#define BUMP_GRAVITY 0.85f        /* SPW04_BUMP_GRAVITY (of the falling gravity: the bump peaks at 132) */
#define BUMP_DRIFT_SPEED 230.0f   /* the bump's backwards speed eases to this in the air (measured) */
#define BUMP_DRIFT_RATE 6.0f
/* MN9Pl03Pawn.StartTackleBump: TackleBumpSpeedH / 900 off a dash, TackleBumpSpeedV off a dive, for TackleBumpTime */
#define RAY_BUMP_BACK 600.0f
#define RAY_BUMP_HOP 900.0f
#define RAY_BUMP_UP 1000.0f
#define RAY_BUMP_TIME 0.4f
#define SPIN_COMBO 0.15f          /* MN9Shell_Spw07SpinSlash.ComboCycle */
#define SLASH_CHARGE 0.2f         /* ChargeTimeMax */

static void grid_build(CollisionGrid *g, const Level *lv) {
    memset(g, 0, sizeof(*g));
    g->plane_x = lv->plane_x;
    if (!lv->segment_count) return;
    float lo = 1e30f, hi = -1e30f;
    for (uint32_t i = 0; i < lv->segment_count; i++) {
        const float *s = lv->segments[i];
        lo = fminf(lo, fminf(s[0], s[2]));
        hi = fmaxf(hi, fmaxf(s[0], s[2]));
    }
    g->cell = 256.0f;
    g->y0 = lo - RADIUS * 2;
    g->cells = (int)((hi - g->y0) / g->cell) + 2;
    g->start = calloc((size_t)g->cells + 1, sizeof(uint32_t));
    uint32_t total = 0;
    for (int pass = 0; pass < 2; pass++) {
        uint32_t *fill = pass ? calloc((size_t)g->cells, sizeof(uint32_t)) : NULL;
        for (uint32_t i = 0; i < lv->segment_count; i++) {
            const float *s = lv->segments[i];
            const int c0 = (int)((fminf(s[0], s[2]) - g->y0) / g->cell), c1 = (int)((fmaxf(s[0], s[2]) - g->y0) / g->cell);
            for (int c = c0; c <= c1 && c < g->cells; c++) {
                if (pass) g->items[g->start[c] + fill[c]++] = i;
                else g->start[c + 1]++;
            }
        }
        if (!pass) {
            for (int c = 0; c < g->cells; c++) g->start[c + 1] += g->start[c];
            total = g->start[g->cells];
            g->items = malloc((total ? total : 1) * sizeof(uint32_t));
        }
        free(fill);
    }
}

static void cell_range(const CollisionGrid *g, const Level *lv, float a, float b, int *c0, int *c1) {
    if (!g->cells || fabsf(g->plane_x - lv->plane_x) > 128) { *c0 = 0; *c1 = -1; return; }
    *c0 = (int)((fminf(a, b) - g->y0) / g->cell);
    *c1 = (int)((fmaxf(a, b) - g->y0) / g->cell);
    if (*c0 < 0) *c0 = 0;
    if (*c1 >= g->cells) *c1 = g->cells - 1;
}

/* Edge k (top, bottom, left, right) of a dynamic box as a segment. */
static void box_edge(const float *b, int k, float e[4]) {
    const float y0 = k == 3 ? b[2] : b[0], y1 = k == 2 ? b[0] : b[2];
    const float z0 = k == 0 ? b[3] : b[1], z1 = k == 1 ? b[1] : b[3];
    e[0] = y0; e[1] = z0; e[2] = y1; e[3] = z1;
}

/* Live mover segments k of the movers whose Y extent overlaps [lo, hi] (all of them without spans). */
#define FOR_MOVER_SEGMENTS(lv, lo, hi, k)                                                                         \
    for (uint32_t span_ = 0, spans_ = (lv)->mover_spans ? (lv)->mover_span_count : 1; span_ < spans_; span_++)    \
        if (!(lv)->mover_spans || ((hi) >= (lv)->mover_spans[span_].y0 && (lo) <= (lv)->mover_spans[span_].y1))   \
            for (uint32_t k = (lv)->mover_spans ? (lv)->mover_spans[span_].first : 0,                              \
                          end_ = (lv)->mover_spans ? k + (lv)->mover_spans[span_].count : (lv)->mover_segment_count; \
                 k < end_; k++)

/* Gm46's solid block is published as mover geometry, but is the same actor for W02 contacts. */
static int cryo_pass_mover(const Level *lv, uint32_t span) {
    if (!lv->mover_spans || !lv->movers) return 0;
    const char *name = lv->movers[lv->mover_spans[span].mover].name;
    const char *separator = strrchr(name, ':');
    return !strncmp(separator ? separator + 1 : name, "Gm46Pawn_", 9);
}

static int cryo_pass_box(const CollisionGrid *g, int box) {
    return box < g->box_cryo_pass_count && g->box_cryo_pass && g->box_cryo_pass[box];
}

static void down_test(const float *s, int one_sided, float y, float z_top, float z_bottom, float skip_lo, float skip_hi,
                      float *best) {
    const float dy = s[2] - s[0];
    if (fabsf(dy) < 1e-3f || y < fminf(s[0], s[2]) || y > fmaxf(s[0], s[2])) return;
    if (one_sided && dy > 0.0f) return;  /* a ceiling's back: nothing stands on it */
    const float slope = (s[3] - s[1]) / dy;
    if (fabsf(slope) > 1.5f) return;  /* steeper than ~56 degrees is a wall */
    const float z = s[1] + (y - s[0]) * slope;
    if (z <= z_top && z >= z_bottom && z > *best && (z < skip_lo || z > skip_hi)) *best = z;
}

/* Highest walkable surface under y between z_top and z_bottom, or NO_GROUND; surfaces inside [skip_lo, skip_hi]
   are ignored (dropping through a floor). */
static float ray_down_mode(const CollisionGrid *g, const Level *lv, float y, float z_top, float z_bottom, float skip_lo,
                           float skip_hi, int cryo) {
    float best = NO_GROUND, e[4];
    int c0, c1;
    cell_range(g, lv, y, y, &c0, &c1);
    for (int c = c0; c <= c1; c++)
        for (uint32_t k = g->start[c]; k < g->start[c + 1]; k++)
            down_test(lv->segments[g->items[k]], lv->one_sided, y, z_top, z_bottom, skip_lo, skip_hi, &best);
    FOR_MOVER_SEGMENTS(lv, y, y, k)
        if (!cryo || !cryo_pass_mover(lv, span_))
            down_test(lv->mover_segments[k], lv->one_sided, y, z_top, z_bottom, skip_lo, skip_hi, &best);
    if (!cryo || !g->cryo_pass_walk_surfaces)
        for (int k = 0; k < g->walk_surface_count; k++)
            down_test(g->walk_surfaces[k], 0, y, z_top, z_bottom, skip_lo, skip_hi, &best);
    for (int b = 0; b < g->box_count; b++) {
        if (cryo && cryo_pass_box(g, b)) continue;
        for (int k = 0; k < 2; k++) {
            box_edge(g->boxes[b], k, e);
            down_test(e, 0, y, z_top, z_bottom, skip_lo, skip_hi, &best);
        }
    }
    return best;
}

static float ray_down_skip(const CollisionGrid *g, const Level *lv, float y, float z_top, float z_bottom, float skip_lo,
                           float skip_hi) {
    return ray_down_mode(g, lv, y, z_top, z_bottom, skip_lo, skip_hi, 0);
}

static float ray_down(const CollisionGrid *g, const Level *lv, float y, float z_top, float z_bottom) {
    return ray_down_skip(g, lv, y, z_top, z_bottom, 1.0f, 0.0f);
}

static void up_test(const float *s, float y, float z_bottom, float z_top, float *best) {
    const float dy = s[2] - s[0];
    if (fabsf(dy) < 1e-3f || y < fminf(s[0], s[2]) || y > fmaxf(s[0], s[2])) return;
    const float z = s[1] + (y - s[0]) * (s[3] - s[1]) / dy;
    if (z >= z_bottom && z <= z_top && z < *best) *best = z;
}

/* Lowest ceiling above y between z_bottom and z_top, or NO_CEILING. */
static float ray_up_mode(const CollisionGrid *g, const Level *lv, float y, float z_bottom, float z_top,
                         int jump_through, int cryo) {
    float best = NO_CEILING, e[4];
    int c0, c1;
    cell_range(g, lv, y, y, &c0, &c1);
    for (int c = c0; c <= c1; c++)
        for (uint32_t k = g->start[c]; k < g->start[c + 1]; k++) {
            const uint32_t index = g->items[k];
            const float *segment = lv->segments[index];
            const int skip = jump_through && (lv->segment_through ? lv->segment_through[index]
                                                                  : level_segment_in_platform(lv, segment));
            if (!skip) up_test(segment, y, z_bottom, z_top, &best);
        }
    FOR_MOVER_SEGMENTS(lv, y, y, k)
        if (!cryo || !cryo_pass_mover(lv, span_)) up_test(lv->mover_segments[k], y, z_bottom, z_top, &best);
    for (int b = 0; b < g->box_count; b++) {
        if (cryo && cryo_pass_box(g, b)) continue;
        for (int k = 0; k < 2; k++) {
            box_edge(g->boxes[b], k, e);
            up_test(e, y, z_bottom, z_top, &best);
        }
    }
    return best;
}

static float ray_up_filtered(const CollisionGrid *g, const Level *lv, float y, float z_bottom, float z_top,
                             int jump_through) {
    return ray_up_mode(g, lv, y, z_bottom, z_top, jump_through, 0);
}

static float ray_up(const CollisionGrid *g, const Level *lv, float y, float z_bottom, float z_top) {
    return ray_up_filtered(g, lv, y, z_bottom, z_top, 0);
}

static void side_test(const float *s, float z, float y_from, float dir, float *best) {
    const float dz = s[3] - s[1];
    if (fabsf(dz) < 1e-3f || z < fminf(s[1], s[3]) || z > fmaxf(s[1], s[3])) return;
    if (fabsf(s[2] - s[0]) * 1.5f > fabsf(dz)) return;  /* walkable slopes are not walls */
    const float y = s[0] + (z - s[1]) * (s[2] - s[0]) / dz;
    if ((y - y_from) * dir >= -0.01f && (*best - y) * dir > 0) *best = y;
}

static int shot_wall_open(const CollisionGrid *g, const float box[4], int face, float z) {
    if (face != 2) return 0;
    for (int i = 0; i < g->shot_opening_count; i++) {
        const ShotWallOpening *opening = &g->shot_openings[i];
        if (z >= opening->bottom && z <= opening->top && !memcmp(box, opening->wall, sizeof(opening->wall))) return 1;
    }
    return 0;
}

enum { RAY_BODY, RAY_SHOT, RAY_CRYO };
/* First wall hit moving along y from y_from to y_to at height z; returns y_to if clear. */
static float ray_side_mode(const CollisionGrid *g, const Level *lv, float z, float y_from, float y_to, int mode) {
    float best = y_to, e[4];
    const float dir = y_to > y_from ? 1.0f : -1.0f;
    int c0, c1;
    cell_range(g, lv, y_from, y_to, &c0, &c1);
    for (int c = c0; c <= c1; c++)
        for (uint32_t k = g->start[c]; k < g->start[c + 1]; k++)
            side_test(lv->segments[g->items[k]], z, y_from, dir, &best);
    FOR_MOVER_SEGMENTS(lv, fminf(y_from, y_to) - 0.02f, fmaxf(y_from, y_to) + 0.02f, k)
        if (mode != RAY_CRYO || !cryo_pass_mover(lv, span_)) side_test(lv->mover_segments[k], z, y_from, dir, &best);
    for (int b = 0; b < g->box_count; b++) {
        if (mode == RAY_CRYO && cryo_pass_box(g, b)) continue;
        for (int k = 2; k < 4; k++) {
            if (mode != RAY_BODY && dir > 0 && shot_wall_open(g, g->boxes[b], k, z)) continue;
            box_edge(g->boxes[b], k, e);
            side_test(e, z, y_from, dir, &best);
        }
    }
    return best;
}

static float ray_side(const CollisionGrid *g, const Level *lv, float z, float y_from, float y_to) {
    return ray_side_mode(g, lv, z, y_from, y_to, RAY_BODY);
}

static void sweep_test(const float *s, float z_lo, float z_hi, float y_from, float dir, float *best) {
    if (fmaxf(s[1], s[3]) < z_lo || fminf(s[1], s[3]) > z_hi) return;
    float t0 = 0.0f, t1 = 1.0f;
    const float dz = s[3] - s[1];
    if (fabsf(dz) > 1e-6f) {
        const float a = (z_lo - s[1]) / dz, b = (z_hi - s[1]) / dz;
        t0 = fmaxf(0.0f, fminf(a, b));
        t1 = fminf(1.0f, fmaxf(a, b));
        if (t0 > t1) return;
    }
    const float ya = s[0] + (s[2] - s[0]) * t0, yb = s[0] + (s[2] - s[0]) * t1;
    const float near = dir > 0 ? fminf(ya, yb) : fmaxf(ya, yb);
    if ((near - y_from) * dir >= -0.01f && (*best - near) * dir > 0) *best = near;
}

/* Nearest point along y (from y_from towards y_to) of any segment part inside the height band [z_lo, z_hi], whatever
   its slope; returns y_to if clear. Parts reaching behind y_from are ignored (already overlapping). */
static float sweep_side(const CollisionGrid *g, const Level *lv, float z_lo, float z_hi, float y_from, float y_to) {
    float best = y_to, e[4];
    const float dir = y_to > y_from ? 1.0f : -1.0f;
    int c0, c1;
    cell_range(g, lv, y_from, y_to, &c0, &c1);
    for (int c = c0; c <= c1; c++)
        for (uint32_t k = g->start[c]; k < g->start[c + 1]; k++)
            sweep_test(lv->segments[g->items[k]], z_lo, z_hi, y_from, dir, &best);
    FOR_MOVER_SEGMENTS(lv, fminf(y_from, y_to) - 0.02f, fmaxf(y_from, y_to) + 0.02f, k)
        sweep_test(lv->mover_segments[k], z_lo, z_hi, y_from, dir, &best);
    for (int b = 0; b < g->box_count; b++)
        for (int k = 0; k < 4; k++) {
            box_edge(g->boxes[b], k, e);
            sweep_test(e, z_lo, z_hi, y_from, dir, &best);
        }
    return best;
}

/* sweep_side for walls only (steeper than walkable): the lip between the step-up height the ground probe reaches
   and the bottom of the body sweep, so Beck can't slide in with his feet just under a ledge's top. */
static float sweep_lip(const CollisionGrid *g, const Level *lv, float z, float y_from, float y_to) {
    const float z_lo = z + STEP_UP + 0.01f, z_hi = z + STEP_UP + 4.0f, dir = y_to > y_from ? 1.0f : -1.0f;
    float best = y_to, e[4];
    int c0, c1;
    cell_range(g, lv, y_from, y_to, &c0, &c1);
#define LIP_TEST(s) do { const float *q = (s); \
        if (fabsf(q[3] - q[1]) > 1.5f * fabsf(q[2] - q[0])) sweep_test(q, z_lo, z_hi, y_from, dir, &best); } while (0)
    for (int c = c0; c <= c1; c++)
        for (uint32_t k = g->start[c]; k < g->start[c + 1]; k++) LIP_TEST(lv->segments[g->items[k]]);
    FOR_MOVER_SEGMENTS(lv, fminf(y_from, y_to) - 0.02f, fmaxf(y_from, y_to) + 0.02f, k)
        LIP_TEST(lv->mover_segments[k]);
    for (int b = 0; b < g->box_count; b++)
        for (int k = 0; k < 4; k++) {
            box_edge(g->boxes[b], k, e);
            LIP_TEST(e);
        }
#undef LIP_TEST
    return best;
}

float collide_down(const CollisionGrid *g, const Level *lv, float y, float z_top, float z_bottom) {
    return ray_down(g, lv, y, z_top, z_bottom);
}

float collide_up(const CollisionGrid *g, const Level *lv, float y, float z_bottom, float z_top) {
    return ray_up(g, lv, y, z_bottom, z_top);
}

float collide_up_solid(const CollisionGrid *g, const Level *lv, float y, float z_bottom, float z_top) {
    return ray_up_filtered(g, lv, y, z_bottom, z_top, 1);
}

float collide_side(const CollisionGrid *g, const Level *lv, float z, float y_from, float y_to) {
    return ray_side(g, lv, z, y_from, y_to);
}

float collide_sweep(const CollisionGrid *g, const Level *lv, float z_lo, float z_hi, float y_from, float y_to) {
    return sweep_side(g, lv, z_lo, z_hi, y_from, y_to);
}

static int line_test(const float *s, float y0, float z0, float y1, float z1) {
    const float ry = y1 - y0, rz = z1 - z0, sy = s[2] - s[0], sz = s[3] - s[1];
    const float denom = ry * sz - rz * sy;
    if (fabsf(denom) < 1e-9f) return 0;
    const float qy = s[0] - y0, qz = s[1] - z0;
    const float t = (qy * sz - qz * sy) / denom, u = (qy * rz - qz * ry) / denom;
    return t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f;
}

int collide_line(const CollisionGrid *g, const Level *lv, float y0, float z0, float y1, float z1) {
    float e[4];
    int c0, c1;
    cell_range(g, lv, fminf(y0, y1), fmaxf(y0, y1), &c0, &c1);
    for (int c = c0; c <= c1; c++)
        for (uint32_t k = g->start[c]; k < g->start[c + 1]; k++)
            if (line_test(lv->segments[g->items[k]], y0, z0, y1, z1)) return 1;
    FOR_MOVER_SEGMENTS(lv, fminf(y0, y1) - 0.02f, fmaxf(y0, y1) + 0.02f, k)
        if (line_test(lv->mover_segments[k], y0, z0, y1, z1)) return 1;
    for (int b = 0; b < g->box_count; b++)
        for (int k = 0; k < 4; k++) {
            box_edge(g->boxes[b], k, e);
            if (line_test(e, y0, z0, y1, z1)) return 1;
        }
    return 0;
}

static void set_anim(Player *p, int state) {
    if (p->anim_state == state) return;
    p->from = p->to;
    p->blend = 0.0f;
    p->to = (AnimLayer){p->clips[state], 0.0f, CLIP_LOOPS[state]};
    p->anim_state = state;
}

void player_add_event(Player *p, int type, float y, float z, float plane_x) {
    if (p->event_count >= (int)(sizeof(p->events) / sizeof(p->events[0]))) return;
    p->events[p->event_count++] = (PlayerEvent){type, -1, {plane_x, y, z}};
}

static void add_event(Player *p, int type, int shot, float x, float y, float z) {
    if (p->event_count >= (int)(sizeof(p->events) / sizeof(p->events[0]))) return;
    p->events[p->event_count++] = (PlayerEvent){type, shot, {x, y, z}};
}

void player_clear_projectiles(Player *p) {
    memset(p->shots, 0, sizeof(p->shots));
    int keep = 0;
    for (int i = 0; i < p->event_count; i++) {
        const PlayerEvent e = p->events[i];
        switch (e.type) {
        case PEV_SHOT_FIRED: case PEV_SHOT_HIT: case PEV_SHOT_VANISH: case PEV_SHOT_PIERCE:
        case PEV_SHOT_STICK: case PEV_SHOT_EXPLODE: case PEV_SHOT_BOUNCE: case PEV_PROJECTILES_CLEAR:
            break;
        default:
            p->events[keep++] = e;
            break;
        }
    }
    p->event_count = keep;
    player_add_event(p, PEV_PROJECTILES_CLEAR, p->y, p->z, p->plane_x);
}

void player_shot_hit(Player *p, int shot) {
    if (shot < 0 || shot >= PLAYER_MAX_SHOTS) return;
    Shot *s = &p->shots[shot];
    if (!s->active && !s->swept) return;
    s->active = 0;
    s->swept = 0;
    /* Replace a later world hit/expiry with the nearer enemy impact. */
    for (int i = 0; i < p->event_count; i++)
        if (p->events[i].shot == shot && (p->events[i].type == PEV_SHOT_HIT || p->events[i].type == PEV_SHOT_VANISH)) {
            p->events[i] = (PlayerEvent){PEV_SHOT_HIT, shot, {s->pos[0], s->pos[1], s->pos[2]}};
            return;
        }
    add_event(p, PEV_SHOT_HIT, shot, s->pos[0], s->pos[1], s->pos[2]);
}

void player_shot_impact(Player *p, int shot, float y, float z) {
    if (p->shots[shot].powered) {
        add_event(p, PEV_SHOT_PIERCE, shot, p->shots[shot].pos[0], y, z);
    } else {
        p->shots[shot].pos[1] = y;
        p->shots[shot].pos[2] = z;
        player_shot_hit(p, shot);
    }
}

void player_init(Player *p, const Level *level, const Character *c, unsigned spawn) {
    memset(p, 0, sizeof(*p));
    p->character = !c ? PLAYER_BECK : character_clip(c, "Pl02_Hover") >= 0 ? PLAYER_CALL :
                   character_clip(c, "Pl03_W00_AttackNormal") >= 0 ? PLAYER_RAY : PLAYER_BECK;
    p->ray_pose_mirror = c && p->character == PLAYER_RAY && c->mirror != NULL;
    p->plane_x = level->plane_x;
    grid_build(&p->grid, level);
    for (int i = 0; i < A_COUNT; i++) {
        p->clips[i] = c ? character_clip(c, CLIP_NAMES[i]) : -1;
        if (p->clips[i] < 0 && (i < A_RAY_CHANGE || i == A_WALLHOLD_START || i == A_WALLHOLD_LOOP)) p->clips[i] = 0;
    }
    /* Hanging from a hook shoots with Spw09_ShotHang; models without it use the normal shot. */
    if (!c || character_clip(c, CLIP_NAMES[A_SHOT_HANG]) < 0) p->clips[A_SHOT_HANG] = p->clips[A_SHOT_NORMAL];
    if (!c || character_clip(c, CLIP_NAMES[A_WALLHOLD_START]) < 0) {
        p->clips[A_WALLHOLD_START] = p->clips[A_HANG_START];
        p->clips[A_WALLHOLD_LOOP] = p->clips[A_HANG_LOOP];
    }
    static const char *const BACKPACK_CLIPS[6] = {"Pl02sp_Stay", "Pl02sp_DashNormalStart", "Pl02sp_DashNormalLoop",
                                                  "Pl02sp_Hover", "Pl02sp_Rolling", "Pl02sp_Exchange"};
    for (int i = 0; i < 6; i++) p->backpack_clips[i] = c ? character_clip(c, BACKPACK_CLIPS[i]) : -1;
    p->backpack = (AnimLayer){p->backpack_clips[BACKPACK_STAY], 0, 0};
    p->backpack_state = BACKPACK_STAY;
    p->anim_state = -1;
    p->wink_seed = 0x2545f491u;
    player_respawn(p, level, spawn);
    /* The level start is not a respawn: its appear effect belongs to the opening script. */
    p->respawn_pending = 0;
}

void player_free(Player *p) {
    free(p->grid.start);
    free(p->grid.items);
    memset(&p->grid, 0, sizeof(p->grid));
}

void player_set_character(Player *p, int character) {
    p->character = character >= 0 && character < PLAYER_CHARACTERS ? character : PLAYER_BECK;
    p->hover = p->barrier = 0;
    player_set_weapons(p, p->weapons);
}

/* Standing at (y, z) (z: feet, snapped to the floor below) with full health and every action reset. */
static void place(Player *p, const Level *level, float y, float z) {
    p->y = y;
    p->z = z;
    const float ground = ray_down(&p->grid, level, p->y, p->z + 2.0f, p->z - 400.0f);
    if (HIT_GROUND(ground)) p->z = ground;
    p->vy = p->vz = 0;
    p->facing = 1;
    if (p->character == PLAYER_RAY) p->scarf_ready = 0;
    p->grounded = HIT_GROUND(ground);
    p->dashing = p->dash_jump = p->crouch = 0;
    p->swoop = SWOOP_NONE;
    p->colo_swoop = 0;
    p->ladder = -1;
    p->hang = HANG_NONE;
    p->ledge_jump = 0;
    p->hook = p->hook_last = -1;
    p->hook_lock = 0;
    p->hook_time = PLAYER_HOOK_RECOIL;
    p->shift = SHIFT_NONE;
    p->drop_time = p->ledge_ignore = 0;
    p->dash_speed = p->redash_lock = p->redash_rate = p->photon_time = 0;
    p->health = PLAYER_MAX_HEALTH;
    memset(p->xel_time, 0, sizeof(p->xel_time));
    memset(p->xel_order, 0, sizeof(p->xel_order));
    p->xel_sequence = 0;
    p->invincible = p->hurt_time = p->dead_time = 0;
    p->death_fade_duration = p->death_black_hold = 0.0f;
    p->frozen = p->confused = 0;
    p->freeze_gacha = 0;
    p->hidden = 0;
    p->air_dashed = p->dash_started = p->dash_ended = p->swept_dash = 0;
    p->hover = p->barrier = p->barrier_key = 0;
    p->barrier_time = 0;
    p->claw_buffer = p->claw_wait = 0;
    p->tackle_bump = 0;
    p->stealth = p->stealth_saved = 0;
    p->jump_buffer = p->dash_buffer = p->coyote = p->dash_time = p->air_time = 0;
    p->swoop_time = p->ladder_cooldown = p->fire_cooldown = p->hang_time = 0;
    memset(p->muzzle, 0, sizeof(p->muzzle));
    p->previous_y = p->y;
    p->previous_z = p->z;
    p->shot_timer = 10.0f;
    p->buster = 0;
    player_set_weapons(p, p->weapons);
    memset(&p->attack, 0, sizeof(p->attack));
    p->energy_time = 0;
    p->tray_time = 0;
    p->change = CHANGE_NONE;
    p->exchange = EXCHANGE_NONE;
    for (int weapon = 0; weapon < PLAYER_WEAPON_COUNT; weapon++) p->weapon_energy[weapon] = PLAYER_WEAPON_ENERGY;
    memset(p->shots, 0, sizeof(p->shots));
    p->anim_state = -1;
    p->to = (AnimLayer){p->clips[A_STAY], 0, 1};
    p->from = p->to;
    p->blend = 1;
    set_anim(p, A_STAY);
    p->blend = 1;
    p->backpack_state = BACKPACK_STAY;
    p->backpack = (AnimLayer){p->backpack_clips[BACKPACK_STAY], 0, 0};
    p->moribund = 0;
    p->wink_wait = p->wink_t = -1;
    p->wink_left = 0;
}

void player_respawn(Player *p, const Level *level, unsigned spawn) {
    p->spawn = level->spawn_count ? spawn % level->spawn_count : 0;
    const float *s = level->spawn_count ? level->spawns[p->spawn] : level->bounds_min;
    place(p, level, s[1], s[2] - HEIGHT * 0.5f);  /* PlayerStart marks the collision cylinder centre */
    /* The challenge maps sink theirs to 16 above the floor: stand on a floor between the feet and the centre. */
    const float sunk = ray_down(&p->grid, level, p->y, s[2] + 2.0f, s[2] - HEIGHT * 0.5f);
    if (HIT_GROUND(sunk) && sunk > p->z) {
        p->z = sunk;
        p->grounded = 1;
    }
    p->checkpoint[0] = p->y;
    p->checkpoint[1] = p->z;
    p->checkpoint_volume = -1;
    p->respawn_pending = 1;
}

void player_retry_checkpoint(Player *p, const Level *level) {
    place(p, level, p->checkpoint[0], p->checkpoint[1] + 1.0f);
    p->respawn_pending = 1;
}

/* PlayerStart is a cylinder centre. Check the nearby floor and standing room without using crates as a floor. */
int player_checkpoint_floor(const Player *p, const Level *level, float y, float center_z, float *floor) {
    CollisionGrid ground = p->grid;
    ground.box_count = ground.walk_surface_count = 0;
    const float z = ray_down(&ground, level, y, center_z + 2.0f, center_z - HEIGHT);
    if (!HIT_GROUND(z)) return 0;
    for (int k = -1; k <= 1; k++) {
        const float foot = y + k * RADIUS * .75f;
        if (HIT_CEILING(ray_up_filtered(&p->grid, level, foot, z + 2, z + HEIGHT - 1, 1))) return 0;
        if (k && fabsf(ray_side(&p->grid, level, z + HEIGHT * .5f, y, foot) - foot) > .01f) return 0;
    }
    for (int i = 0; i < p->grid.box_count; i++) {
        const float *b = p->grid.boxes[i];
        if (y + RADIUS > b[0] && y - RADIUS < b[2] && z + HEIGHT > b[1] && z + 1 < b[3]) return 0;
    }
    for (uint32_t i = 0; i < level->volume_count; i++) {
        const LevelVolume *v = &level->volumes[i];
        if ((v->type == VOLUME_KILL || v->type == VOLUME_FALL_OUT) && y + RADIUS >= v->box[0] &&
            y - RADIUS <= v->box[2] && z <= v->box[3] && z + HEIGHT >= v->box[1]) return 0;
    }
    *floor = z;
    return 1;
}

void player_jump_checkpoint(Player *p, const Level *level, float y, float z, int volume) {
    place(p, level, y, z);
    p->y = p->previous_y = p->checkpoint[0] = y;
    p->z = p->previous_z = p->checkpoint[1] = z;
    p->checkpoint_volume = volume;
    p->grounded = 1;
    p->event_count = p->respawn_pending = 0;
}

void player_settle(Player *p, const Level *level) {
    const float ground = ray_down(&p->grid, level, p->y, p->z + HEIGHT * 0.5f, p->z - 400.0f);
    if (HIT_GROUND(ground)) p->z = p->previous_z = ground;
}

static void ready_swoop(Player *p, int colo) {
    p->swoop = SWOOP_HERALD;
    p->colo_swoop = colo;
    p->swoop_time = colo ? -COLO_SWOOP_REVEAL_TIME : 0.0f;
    p->dashing = p->dash_jump = 0;
    p->dash_buffer = 0;
    p->shift = SHIFT_NONE;
    p->hover = 0;
}

void player_start_colo_swoop(Player *p, const Level *level) {
    /* Note_1 is a cylinder centre, not a grounded PlayerStart. Leave the normal retry point intact. */
    p->plane_x = level->plane_x;
    p->y = p->previous_y = 1664.0f;
    p->z = p->previous_z = 1728.0f - HEIGHT * 0.5f;
    p->vy = p->vz = 0.0f;
    p->grounded = p->hidden = p->jump_rise = p->respawn_pending = 0;
    p->jump_buffer = p->coyote = 0.0f;
    p->facing = 1;
    ready_swoop(p, 1);
    set_anim(p, A_STAY);
}

static int weapon_powered(const Player *p) { return p->xel_time[ACXEL_POWER] > 0.0f; }

static void reset_attack_hits(PlayerWeaponAttack *a) {
    memset(a->enemy_hits, 0, sizeof(a->enemy_hits));
    memset(a->crate_hits, 0, sizeof(a->crate_hits));
    a->boss_hit = 0;
}

static void reset_shot_hits(Shot *s) {
    memset(s->enemy_hits, 0, sizeof(s->enemy_hits));
    memset(s->crate_hits, 0, sizeof(s->crate_hits));
    s->boss_hit = 0;
    s->boss_part_hits = 0;
    s->trash_hits = 0;
}

/* Spw08Ricochet.UpdateAttackedActor: keeps the last three. */
static void ricochet_remember(Shot *s, int id) {
    if (s->recent_count == 3) {
        s->recent[0] = s->recent[1];
        s->recent[1] = s->recent[2];
        s->recent_count = 2;
    }
    s->recent[s->recent_count++] = id;
}

void player_shot_struck(Player *p, int index, int id, const float box[4]) {
    Shot *s = &p->shots[index];
    if (!s->active || s->kind != SHOT_RICOCHET) return;
    if (id != -2 && !s->rumble_confirmed) {  /* exclude a shield deflection */
        s->rumble_confirmed = 1;
        game_rumble_offer(&p->weapon_rumble, RUMBLE_TICK);
    }
    ricochet_remember(s, id);
    s->struck = id;
    /* the box as a cylinder: the side takes a horizontal normal, the top and bottom a vertical one */
    const float dy = (s->pos[1] - (box[0] + box[2]) * 0.5f) / fmaxf(1.0f, (box[2] - box[0]) * 0.5f);
    const float dz = (s->pos[2] - (box[1] + box[3]) * 0.5f) / fmaxf(1.0f, (box[3] - box[1]) * 0.5f);
    s->mirror[0] = fabsf(dz) > fabsf(dy) ? 0.0f : dy < 0.0f ? -1.0f : 1.0f;
    s->mirror[1] = fabsf(dz) > fabsf(dy) ? (dz < 0.0f ? -1.0f : 1.0f) : 0.0f;
}

/* MN9Shell_Spw05Bullet.SpawnExplosionDamage: BlastRadius 300 (powered 450) cylinders, ExplosionCounter of them. */
static void explode_sticky(Player *p, int index) {
    Shot *s = &p->shots[index];
    if (!s->active || s->kind != SHOT_STICKY) return;
    s->kind = SHOT_BLAST;
    s->stuck = s->sticky_cloaked = 0;
    s->time = 0;
    s->pulse = 1;  /* blast 0 goes off now, blast k after k * ExplosionComboTimer */
    s->extent[0] = s->extent[1] = s->powered ? 450.0f : 300.0f;
    s->vel[0] = s->vel[1] = 0;
    reset_shot_hits(s);
    add_event(p, PEV_SHOT_EXPLODE, index, s->pos[0], s->pos[1], s->pos[2]);
    game_rumble_offer(&p->weapon_rumble, RUMBLE_THUD);
}

static void break_shot(Player *p, int index) {
    Shot *s = &p->shots[index];
    if (!s->active) return;
    s->active = 0;
    add_event(p, PEV_SHOT_VANISH, index, s->pos[0], s->pos[1], s->pos[2]);
}

/* StateAttackW08Stealth.EndState: SetHit(true), the fade effect and Stealth_OFF. */
static void end_stealth(Player *p) {
    if (!p->stealth) return;
    p->stealth = 0;
    add_event(p, PEV_STEALTH_END, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
}

/* A form's own projectiles go when its pawn is replaced: bullets explode, bits break, propellers vanish. */
static void leave_weapon(Player *p) {
    end_stealth(p);  /* ChangeSpecialWeapon: ResetChargePl03 first */
    p->stealth_saved = p->ray_charge = 0;
    p->search_return = 0;
    p->search = p->target = 0;
    p->gatling_rumble_played = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        const Shot *s = &p->shots[i];
        if (!s->active) continue;
        if (s->ray) break_shot(p, i);  /* MN9Shell_Pl03Bullet.Tick: destroyed once SpecialWeaponNo changes */
        else if (s->kind == SHOT_STICKY) explode_sticky(p, i);
        else if (s->kind == SHOT_BIT || s->kind == SHOT_PROPELLER) break_shot(p, i);
    }
    memset(&p->attack, 0, sizeof(p->attack));
}

void player_set_weapons(Player *p, unsigned unlocked) {
    /* Call has no special weapons; Ray's variation codes unlock like Beck's forms. */
    if (p->character == PLAYER_CALL) unlocked = 0;
    p->weapons = (unlocked | 1u | (p->all_weapons && p->character != PLAYER_CALL ? ~0u : 0u)) &
                 PLAYER_SUPPORTED_WEAPONS;
    if (p->weapon < 0 || p->weapon >= PLAYER_WEAPON_COUNT || !(p->weapons & (1u << p->weapon))) {
        if (p->weapon != PLAYER_WEAPON_BUSTER) leave_weapon(p);
        p->weapon = PLAYER_WEAPON_BUSTER;
        memset(&p->attack, 0, sizeof(p->attack));
    }
}

/* States the controller can't leave by changing weapons (ActiveChangeState returns false). */
static int weapon_busy(const Player *p) {
    const int s = p->attack.state;
    return s == TACKLE_BUMP || s == ATTACK_BLAST || s == ATTACK_OVERHEAT || s == ATTACK_SPIN || s == ATTACK_DIZZY ||
           s == ATTACK_FALL_HERALD || s == ATTACK_FALL || s == ATTACK_FALL_LAND || s == ATTACK_BOMB || s == ATTACK_PULL;
}

static int weapon_selectable(const Player *p, int weapon) {
    return weapon >= 0 && weapon < PLAYER_WEAPON_COUNT &&
           ((p->buster_locked ? p->weapons & ~1u : p->weapons | 1u) & PLAYER_SUPPORTED_WEAPONS & (1u << weapon)) &&
           p->dead_time <= 0.0f && !p->demo &&
           p->hurt_time <= 0.0f && !weapon_busy(p) && !p->change;
}

static void switch_weapon(Player *p, int weapon) {
    if (p->weapon != weapon) {
        leave_weapon(p);
        p->shot_timer = 10.0f;
    }
    p->weapon = weapon;
}

/* DecideSpecialWeapon -> PlayerChangeBegining: StartChange stops Beck in the air (PHYS_Flying, no velocity, SetHit
   false), ChangeEffect[0] and TransformSoundCue; ChangeBegining plays, then ChangePlayerPawn. Ray's StartChange
   changes the code at once (ChangeSpecialWeapon, its AnimRep), then ChangeBegining (WeaponChange),
   ChangeRigidTime and ChangeEnding (WeaponChangeReturn). */
#define RAY_CHANGE_BEGIN 0.21666667f
#define RAY_CHANGE_RIGID 0.05f
#define RAY_CHANGE_END 0.06666667f
static int ray_change_clip(const Player *p, int weapon, int back) {
    const int own = weapon >= PLAYER_WEAPON_DYNA && weapon <= PLAYER_WEAPON_BRANDISH ?
                    A_RAY_W03_CHANGE + 2 * (weapon - PLAYER_WEAPON_DYNA) + back : -1;
    return own >= 0 && p->clips[own] >= 0 ? own : A_RAY_CHANGE + back;
}

static int start_change(Player *p, int weapon) {
    if (p->character == PLAYER_CALL) return player_select_weapon(p, weapon);
    if (!weapon_selectable(p, weapon)) return 0;
    if (p->weapon == weapon) return 1;
    p->change = CHANGE_BEGIN;
    p->change_weapon = weapon;
    p->change_time = 0.0f;
    p->dashing = p->dash_jump = 0;
    p->swoop = SWOOP_NONE;
    p->shift = SHIFT_NONE;
    p->shift_shots = 0;
    p->hover = 0;
    memset(&p->attack, 0, sizeof(p->attack));
    add_event(p, PEV_WEAPON_CHANGE, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
    add_event(p, PEV_TRANSFORM, 0, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
    if (p->character == PLAYER_RAY) {
        switch_weapon(p, weapon);
        p->vy = p->vz = 0.0f;
        set_anim(p, ray_change_clip(p, weapon, 0));
        return 1;
    }
    set_anim(p, A_APPEAR);
    p->to.time = APPEAR_LENGTH;
    return 1;
}

static void update_ray_change(Player *p, const Level *lv, float dt) {
    p->change_time += dt;
    if (p->demo) p->change_time = RAY_CHANGE_BEGIN + RAY_CHANGE_RIGID + RAY_CHANGE_END;
    if (p->change == CHANGE_BEGIN && p->change_time >= RAY_CHANGE_BEGIN + RAY_CHANGE_RIGID) {
        p->change = CHANGE_END;
        p->change_time -= RAY_CHANGE_BEGIN + RAY_CHANGE_RIGID;
        p->tray_time = 0.0f;
        add_event(p, PEV_TRANSFORM, 1, lv->plane_x, p->y, p->z + HEIGHT * 0.5f);  /* StartChangeEndAnim */
        set_anim(p, ray_change_clip(p, p->weapon, 1));
    }
    if (p->change == CHANGE_END && p->change_time >= RAY_CHANGE_END) {
        p->change = CHANGE_NONE;
        if (p->ladder < 0 && p->hang == HANG_NONE) p->vz = 0.0f;
    }
    p->vy = 0.0f;
    if (p->change) p->to.time = fminf(p->change_time, p->change == CHANGE_BEGIN ? RAY_CHANGE_BEGIN : RAY_CHANGE_END);
    p->from.time += dt;
    p->blend = fminf(1.0f, p->blend + dt / 0.1f);
}

static void update_change(Player *p, const Level *lv, float dt) {
    if (p->character == PLAYER_RAY) {
        update_ray_change(p, lv, dt);
        return;
    }
    if (p->change == CHANGE_BEGIN) {
        switch_weapon(p, p->change_weapon);
        p->tray_time = 0.0f;
        p->change = CHANGE_END;
        p->change_time = 0.0f;
        add_event(p, PEV_TRANSFORM, 1, lv->plane_x, p->y, p->z + HEIGHT * 0.5f);
    }
    p->change_time += dt;
    if (p->demo) p->change_time = CHANGE_TIME;
    if (p->change == CHANGE_END && p->change_time >= CHANGE_TIME) {
        p->change = CHANGE_NONE;
        if (p->ladder < 0 && p->hang == HANG_NONE) p->vz = 0.0f;
    }
    p->vy = 0.0f;
    if (p->change) p->to.time = p->change_time * 4.0f;
    p->from.time += dt;
    p->blend = fminf(1.0f, p->blend + dt / 0.1f);
}

int player_select_weapon(Player *p, int weapon) {
    if (!weapon_selectable(p, weapon)) return 0;
    if (p->weapon != weapon) {
        switch_weapon(p, weapon);
        add_event(p, PEV_WEAPON_CHANGE, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
    }
    return 1;
}

int player_cycle_weapon(Player *p, int direction) {
    if (!direction) return 0;
    const int step = direction < 0 ? -1 : 1;
    for (int offset = 1; offset <= PLAYER_WEAPON_COUNT; offset++) {
        const int weapon = (p->weapon + step * offset + PLAYER_WEAPON_COUNT) % PLAYER_WEAPON_COUNT;
        if (player_select_weapon(p, weapon)) return 1;
    }
    return 0;
}

int player_forms(const Player *p, int forms[PLAYER_WEAPON_COUNT]) {
    int count = 0;
    for (int weapon = PLAYER_WEAPON_BUSTER + 1; weapon < PLAYER_WEAPON_COUNT; weapon++)
        if (p->weapons & PLAYER_SUPPORTED_WEAPONS & (1u << weapon)) forms[count++] = weapon;
    return count;
}

/* SwitchReserveSpecialWeapon: the first press opens the tray, presses while it is open move the reserve; DecideSpecialWeapon
   transforms into the reserve, or back to Beck when it is the current form. */
static void update_tray(Player *p, const PlayerInput *in, int locked, float dt) {
    int forms[PLAYER_WEAPON_COUNT];
    const int count = player_forms(p, forms);
    p->tray_time = fmaxf(0.0f, p->tray_time - dt);
    if (p->tray_index >= count) p->tray_index = 0;
    if (!count || locked || p->demo) return;
    if (in->form_select) {
        if (p->tray_time > 0.0f) {
            p->tray_index = (p->tray_index + (in->form_select > 0 ? 1 : count - 1)) % count;
            add_event(p, PEV_TRAY_CURSOR, -1, p->plane_x, p->y, p->z);
        } else {
            add_event(p, PEV_TRAY_OPEN, -1, p->plane_x, p->y, p->z);
        }
        p->tray_time = PLAYER_TRAY_TIME;
    }
    if (in->form_apply && p->hang != HANG_HOOK) {  /* PlayerHanging.DecideSpecialWeapon does nothing */
        const int target = forms[p->tray_index] == p->weapon ? PLAYER_WEAPON_BUSTER : forms[p->tray_index];
        if (start_change(p, target) && !p->change) p->tray_time = 0.0f;  /* PlayerChangeEnding clears the tray timer */
    }
}

static void set_box(float box[4], float y, float z, float half_y, float half_z) {
    box[0] = y - half_y;
    box[1] = z - half_z;
    box[2] = y + half_y;
    box[3] = z + half_z;
}

/* Ray's claws: the third scratch (level 2) waits for Attack3rdHerald. */
static float claw_herald(const PlayerWeaponAttack *a) { return a->level == 2 ? 0.2f : 0.0f; }

int player_attack_tackle(const Player *p) {
    return p->character == PLAYER_RAY && p->attack.state != ATTACK_CLAW && p->attack.state != ATTACK_SLASH &&
           p->dead_time <= 0.0f && p->hurt_time <= 0.0f && !p->demo && (p->dashing || p->swoop == SWOOP_DIVE);
}

/* Collision cylinders on the plane (radius x half-height around Location = feet + 64, plus ShellOffset). */
int player_attack_boxes(const Player *p, float boxes[3][4], int dirs[3]) {
    if (p->character == PLAYER_RAY || p->weapon != PLAYER_WEAPON_MIC)
        return (dirs[0] = 0, player_attack_box(p, boxes[0]));
    const PlayerWeaponAttack *a = &p->attack;
    if (p->dead_time > 0.0f || p->hurt_time > 0.0f || p->demo || a->state != TACKLE_DRIVE || a->hitstop > 0.0f)
        return 0;
    const float y0 = fminf(p->previous_y, p->y), y1 = fmaxf(p->previous_y, p->y);
    const float z0 = fminf(p->previous_z, p->z), z1 = fmaxf(p->previous_z, p->z);
    int n = 0;
    /* CreateTackleFront / CreateTackleBack: r10 h60 at (+-SPW04_TACKLE_FRONT/BACK_OFFSET_H 80, 0, 30) */
    for (int back = 0; back < 2; back++) {
        if (back ? !(a->turn && a->turn_fast) : !a->front) continue;
        const float side = back ? -80.0f * (float)a->turn_dir : 80.0f * (float)p->facing;
        boxes[n][0] = y0 + side - 10;
        boxes[n][2] = y1 + side + 10;
        boxes[n][1] = z0 + 94 - 60;
        boxes[n][3] = z1 + 94 + 60;
        dirs[n++] = 0;
    }
    if (a->bottom) {  /* CreateTackleBottom: r70 h15, SPW04_TACKLE_BOTTOM_OFFSET_V 70 under the centre */
        boxes[n][0] = y0 - 70;
        boxes[n][2] = y1 + 70;
        boxes[n][1] = z0 + 64 - 70 - 15;
        boxes[n][3] = z1 + 64 - 70 + 15;
        dirs[n++] = 1;
    }
    return n;
}

int player_attack_box(const Player *p, float box[4]) {
    if (p->dead_time > 0.0f || p->hurt_time > 0.0f || p->demo) return 0;
    const PlayerWeaponAttack *a = &p->attack;
    const float f = (float)p->facing, center = p->z + HEIGHT * 0.5f;
    if (p->character == PLAYER_RAY) {
        if (a->state == ATTACK_CLAW) {
            /* MN9Shell_Pl03Scratch r120 h140 at ShellOffset (0, 120, 40); Scratch3 r240 at (0, 240, 40) */
            const float start = claw_herald(a);
            if (a->time < start || a->time >= start + RAY_CLAW_HIT) return 0;
            const float r = a->level == 2 ? 240.0f : 120.0f;
            set_box(box, p->y + r * f, center + 40.0f, r, 140.0f);
            return 1;
        }
        if (a->state == ATTACK_SLASH) {  /* MN9Shell_Pl03W07Slash r120 h100 at ShellOffset (0, 120, 0), 0.1 s */
            if (a->time >= 0.1f) return 0;
            set_box(box, p->y + 120.0f * f, center, 120.0f, 100.0f);
            return 1;
        }
        if (!player_attack_tackle(p)) return 0;
        if (p->swoop == SWOOP_DIVE) {
            const int cloak = a->tackle_weapon == PLAYER_WEAPON_COUNTERSHADE;
            set_box(box, p->y, center - 75.0f, cloak ? 40.0f : 120.0f, cloak ? 72.0f : 40.0f);
        } else if (a->tackle_weapon == PLAYER_WEAPON_AVIATOR)  /* Shell_Pl03W06Tackle h80, 80 along W06DashDir */
            set_box(box, p->y + 80.0f * p->dash_dir[0], center + 80.0f * p->dash_dir[1], 40.0f, 80.0f);
        else  /* MN9Shell_Pl03Tackle r40 h72, 80 along the dash + AbsOffset2 (0, 0, 5) */
            set_box(box, p->y + 80.0f * f, center + 5.0f, 40.0f, 72.0f);
        return 1;
    }
    switch (p->weapon) {
    case PLAYER_WEAPON_MIC: {
        float boxes[3][4];
        int dirs[3];
        if (!player_attack_boxes(p, boxes, dirs)) return 0;
        memcpy(box, boxes[0], sizeof(boxes[0]));
        return 1;
    }
    case PLAYER_WEAPON_PYRO:
        if (a->state != ATTACK_BLAST || a->time >= PYRO_BLAST_LIFE) return 0;
        set_box(box, p->y, center, PYRO_RADIUS[a->level], PYRO_RADIUS[a->level]);
        return 1;
    case PLAYER_WEAPON_AVIATOR:  /* MN9Shell_Spw06HoldPropeller: r90 h30 at ShellOffset (0, 20, 100) */
        if (a->state != ATTACK_HOVER) return 0;
        set_box(box, p->y + 20.0f * f, center + 100.0f, 90.0f, 30.0f);
        return 1;
    case PLAYER_WEAPON_BRANDISH:
        if (a->state == ATTACK_SLASH && a->time < 0.1f) {  /* NormalSlash r120 h100 at (0, 120, 0), 0.1 s */
            set_box(box, p->y + 120.0f * f, center, 120.0f, 100.0f);
            return 1;
        }
        if (a->state == ATTACK_SPIN) {  /* SpinSlash r240 h120 at (0, 0, 60) */
            set_box(box, p->y, center + 60.0f, 240.0f, 120.0f);
            return 1;
        }
        if (a->state == ATTACK_FALL) {  /* FallSlash r130 h240 at (0, 170, 100) */
            set_box(box, p->y + 170.0f * f, center + 100.0f, 130.0f, 240.0f);
            return 1;
        }
        return 0;
    default:
        return 0;
    }
}

int player_attack_damage(const Player *p) {
    const int powered = p->attack.powered;
    if (p->character == PLAYER_RAY)  /* Shell_Pl03Scratch / Scratch3 / W07Slash / Tackle / W08Tackle HitAttack (PowerUp archetypes) */
        return p->attack.state == ATTACK_SLASH ? (powered ? 18 : 12) :
               p->attack.state != ATTACK_CLAW ? (p->attack.tackle_weapon == PLAYER_WEAPON_COUNTERSHADE ?
                   (powered ? 48 : 32) : powered ? 36 : 24) :
               p->attack.level == 2 ? (powered ? 54 : 36) : powered ? 18 : 12;
    switch (p->weapon) {
    case PLAYER_WEAPON_PYRO: return PYRO_DAMAGE[p->attack.level][powered];
    case PLAYER_WEAPON_AVIATOR: return powered ? 48 : 32;
    case PLAYER_WEAPON_BRANDISH:
        return p->attack.state == ATTACK_SPIN ? (powered ? 12 : 8) : p->attack.state == ATTACK_FALL ? (powered ? 84 : 56) :
               powered ? 18 : 12;
    default: return powered ? 60 : 40;
    }
}

int player_attack_reflects(const Player *p) {
    float box[4];
    /* Ray's MN9Shell_Pl03W07Slash has the same MyHitDefend */
    return p->weapon == PLAYER_WEAPON_BRANDISH && (p->attack.state == ATTACK_SLASH || p->attack.state == ATTACK_SPIN) &&
           player_attack_box(p, box);
}

int player_attack_zone(const Player *p) {
    /* Spw01 blasts, Spw06 hold propeller, Spw07 slashes, Pl03 scratches and W07 slash; the tackles are not. */
    if (p->character == PLAYER_RAY) return p->attack.state == ATTACK_CLAW || p->attack.state == ATTACK_SLASH;
    return p->weapon == PLAYER_WEAPON_PYRO || p->weapon == PLAYER_WEAPON_AVIATOR || p->weapon == PLAYER_WEAPON_BRANDISH;
}

/* StartBump: backwards 550 and JumpHeight 900 off the ground, x1.3 and no rise in the air. */
static void start_bump(Player *p) {
    const int ground_bump = p->grounded;
    memset(&p->attack, 0, sizeof(p->attack));
    p->attack.state = TACKLE_BUMP;
    p->vy = -550 * (float)p->facing * (ground_bump ? 1 : 1.3f);
    p->vz = ground_bump ? 900 : 0;
    p->grounded = 0;
}

void player_ray_tackle_bump(Player *p) {
    if (player_attack_tackle(p)) p->tackle_bump = p->swoop == SWOOP_DIVE ? TACKLE_BUMP_UP : TACKLE_BUMP_BACK;
}

void player_tackle_bump(Player *p) {
    if (p->attack.state == TACKLE_DRIVE) start_bump(p);
    else player_ray_tackle_bump(p);
}

/* MN9Pl03Controller.PlayerTackleBump: she can steer (DoFall) but not act, and SetHit(false) keeps her safe. */
static void start_ray_bump(Player *p, int bump) {
    memset(&p->attack, 0, sizeof(p->attack));
    p->attack.state = TACKLE_BUMP;
    p->vy = bump == TACKLE_BUMP_UP ? 0.0f : -RAY_BUMP_BACK * (float)p->facing;
    p->vz = bump == TACKLE_BUMP_UP ? RAY_BUMP_UP : RAY_BUMP_HOP;
    p->grounded = p->dashing = p->dash_jump = p->jump_rise = 0;
    p->swoop = SWOOP_NONE;
    p->jump_buffer = p->dash_buffer = p->claw_buffer = p->coyote = 0;
}

/* PlayerSpw04TackleDriving.NotifyHitBlow -> PlayerSpw04TackleHitStop: StartBlow keeps the velocity and stops
   (SPW04_HITSTOP_RIGID_TIME, SetHit(false)); the tackle volumes go until it resumes. */
void player_tackle_blow(Player *p, int blow_dir, float y, float z) {
    PlayerWeaponAttack *a = &p->attack;
    if (p->character != PLAYER_BECK || p->weapon != PLAYER_WEAPON_MIC || a->state != TACKLE_DRIVE || a->hitstop > 0.0f)
        return;
    a->hitstop = 0.2f;
    a->blow_dir = blow_dir;
    a->blow_vy = p->vy;
    a->blow_vz = p->vz;
    a->bottom = 0;  /* StateTackle.EndState: DestroyTackleBottom */
    add_event(p, PEV_MIC_BLOW, blow_dir, p->plane_x, y, z);
    game_rumble_offer(&p->weapon_rumble, RUMBLE_THUD);
}

/* EndBlow: the saved velocity back; a blow from below bounces into StartStamp (JumpHeight, or
   SPW04_STAMP_HEIGHT_WEAK 800 without the jump held). */
static void end_blow(Player *p, const PlayerInput *in) {
    PlayerWeaponAttack *a = &p->attack;
    a->hitstop = 0.0f;
    p->vy = a->blow_vy;
    p->vz = a->blow_vz;
    if (a->blow_dir == 1) {
        p->vz = in->jump_held ? JUMP_SPEED : 800.0f;
        p->jump_rise = in->jump_held;
        p->grounded = 0;
        add_event(p, PEV_JUMP, -1, p->plane_x, p->y, p->z);
    }
}

int player_shot_shield(Player *p, int shot, float shield_y) {
    if (shot < 0 || shot >= PLAYER_MAX_SHOTS) return 0;
    Shot *s = &p->shots[shot];
    if (!player_shot_can_contact(s) || s->refracted) return 0;
    if (s->ray == PLAYER_WEAPON_DYNA && s->kind == SHOT_BIT) {
        s->vel[0] = s->pos[1] == shield_y ? -400.0f * s->dir : (s->pos[1] > shield_y ? 400.0f : -400.0f);
        s->vel[1] = 600.0f;
        s->stuck = s->swept = s->retarget = 0;
        s->refracted = 1;
        return 1;
    }
    if (s->ray && s->ray != PLAYER_WEAPON_BATTALION) return 0;
    /* ProcessShield: HitNormal = Normal(shell - shield) on Y; HitTouched: Init(Normal(HitNormal + (0,0,1)) * 2) */
    const float side = s->pos[1] >= shield_y ? 1.0f : -1.0f;
    switch (s->kind) {
    case SHOT_BUSTER:
        s->dir = (int)side;
        s->pitch = 0.78539816f;
        s->speed = 2.0f * SHOT_SPEED;
        break;
    case SHOT_RICOCHET:
        s->dir = (int)side;
        s->vel[0] = side * RICOCHET_SPEED * 1.41421356f;
        s->vel[1] = RICOCHET_SPEED * 1.41421356f;
        break;
    case SHOT_FREEZE:
        player_shot_hit(p, shot);
        return 1;
    default:
        return 0;
    }
    if (s->swept == SHOT_SWEEP_WORLD) {
        s->active = 1;
        for (int i = 0; i < p->event_count; i++)
            if (p->events[i].shot == shot && p->events[i].type == PEV_SHOT_HIT) {
                --p->event_count;
                memmove(&p->events[i], &p->events[i + 1], (p->event_count - i) * sizeof(p->events[0]));
                break;
            }
    }
    s->refracted = 1;
    s->life = 0.5f;
    s->swept = 0;
    return 1;
}

int player_shot_damage(const Shot *s) {
    switch (s->kind) {
    case SHOT_FREEZE: return s->ray ? (s->powered ? 36 : 24) : s->powered ? 18 : 12;
    case SHOT_BIT: return s->ray ? (s->powered ? 36 : 24) : s->powered ? 6 : 4;
    case SHOT_BLAST: return s->damage > 0 ? s->damage : s->ray ? (s->powered ? 24 : 16) : s->powered ? 12 : 8;
    case SHOT_RICOCHET: return s->powered ? 30 : 20;
    case SHOT_PROPELLER: return s->powered ? 24 : 16;
    case SHOT_STICKY: return 0;
    case SHOT_DRILL: return s->damage;
    case SHOT_RIPPLE: return s->powered ? 24 : 16;
    default: return s->damage > 0 ? s->damage : s->powered ? 12 : 8;
    }
}

int player_shot_area(const Shot *s, float box[4]) {
    if (!s->active) return 0;
    if (s->kind == SHOT_BLAST) {
        /* Blast k is live from k * 0.15 s for 0.5 s; Ray's Shell_Pl03W01Blast for its CustomLifeSpan 0.15 s. */
        if (s->time >= (s->ray ? RAY_BLAST_LIFE : (BLAST_PULSES - 1) * 0.15f + 0.5f)) return 0;
    } else if (s->kind == SHOT_DRILL) {
        if (s->pulse == 3) return 0;  /* stuck in the ledge */
    } else if (s->kind != SHOT_RIPPLE && (s->kind != SHOT_PROPELLER || s->retarget)) return 0;
    set_box(box, s->pos[1], s->pos[2], s->extent[0], s->extent[1]);
    return 1;
}

int player_shot_area_reaches(const Shot *s, float x, float y, float z) {
    if (!player_shot_is_brandish_bomb(s)) return 1;
    const float dx = x - s->pos[0], dy = y - s->pos[1], dz = z - s->pos[2];
    return dx * dx + dy * dy + dz * dz <= RAY_BOMB_RADIUS * RAY_BOMB_RADIUS;
}

/* Shell_Pl03W01Blast: SetCollisionSize(DamageRadius, DamageRadius), a disk in XY extruded along Z. */
static int pyro_blast_height_overlaps(const Shot *s, const float box[4]) {
    return s->pos[2] - s->extent[1] <= box[3] && s->pos[2] + s->extent[1] >= box[1];
}

int player_pyro_blast_hits_cylinder(const Shot *s, float x, const float box[4]) {
    const float dx = x - s->pos[0], dy = (box[0] + box[2]) * 0.5f - s->pos[1];
    const float reach = s->extent[0] + (box[2] - box[0]) * 0.5f;
    return pyro_blast_height_overlaps(s, box) && dx * dx + dy * dy <= reach * reach;
}

int player_pyro_blast_hits_box(const Shot *s, float x, float half_depth, const float box[4]) {
    const float dx = fmaxf(0.0f, fabsf(x - s->pos[0]) - half_depth);
    const float dy = fmaxf(0.0f, fmaxf(box[0] - s->pos[1], s->pos[1] - box[2]));
    return pyro_blast_height_overlaps(s, box) && dx * dx + dy * dy <= s->extent[0] * s->extent[0];
}

int player_shot_area_hits_boss_box(const Shot *s, const float area[4], const float box[4], float plane_x) {
    if (area[0] > box[2] || area[2] < box[0] || area[1] > box[3] || area[3] < box[1]) return 0;
    /* Boss hurt boxes carry only Y/Z bounds on the gameplay plane. */
    if (player_shot_is_pyro_blast(s)) return player_pyro_blast_hits_box(s, plane_x, 0.0f, box);
    return player_shot_area_reaches(s, plane_x, (box[0] + box[2]) * 0.5f, (box[1] + box[3]) * 0.5f);
}

int player_brandish_bomb_visible(const Player *p) {
    return p->attack.state == ATTACK_BOMB && p->attack.pulse && p->attack.time < RAY_BOMB_RETURN;
}

int player_shot_inert(const Shot *s) {
    return s->kind == SHOT_BLAST || s->kind == SHOT_PROPELLER || s->kind == SHOT_DRILL || s->kind == SHOT_RIPPLE ||
           s->stuck != 0 || s->refracted;
}

static void shot_attachment_rumble(Player *p, const Shot *s) {
    if (s->kind != SHOT_BIT) return;
    if (!s->ray) {
        if (!p->dyna_rumble_armed) return;
        p->dyna_rumble_armed = 0;
    }
    game_rumble_offer(&p->weapon_rumble, RUMBLE_TICK);
}

static void ray_freeze_bound(Shot *s, float normal_z, int world) {
    s->bound_vel[0] = s->vel[0] * (normal_z != 0.0f ? 0.8f : -0.8f);
    s->bound_vel[1] = normal_z != 0.0f ? normal_z * RAY_FREEZE_BOUND : s->vel[1];
    s->bound_time = 0.01f;
    s->swept = 0;
    s->next_bounce_hits = world && normal_z == 0.0f;
}

int player_shot_strike(Player *p, int index, int enemy_index, float y, float z) {
    Shot *s = &p->shots[index];
    switch (s->kind) {
    case SHOT_BIT:
    case SHOT_STICKY:
        if (enemy_index < 0) {
            /* A shield / boss: the bit bounces off and breaks, the bullet holds where it hit. */
            if (s->kind == SHOT_BIT) {
                break_shot(p, index);
                return 0;
            }
            s->stuck = -1;
            s->vel[0] = s->vel[1] = 0;
            add_event(p, PEV_SHOT_STICK, index, s->pos[0], s->pos[1], s->pos[2]);
            return 0;
        }
        /* GetSticky: attached to the enemy, it stops moving. */
        s->stuck = enemy_index + 1;
        s->offset[0] = s->pos[1] - y;
        s->offset[1] = s->pos[2] - z;
        s->vel[0] = s->vel[1] = 0;
        s->tick = 0;
        add_event(p, PEV_SHOT_STICK, index, s->pos[0], s->pos[1], s->pos[2]);
        shot_attachment_rumble(p, s);
        return 0;
    case SHOT_RICOCHET:
        /* HitTouched explodes without shutting down, then CalcReflection (MaxReflectionNum 12, powered 8). */
        add_event(p, PEV_SHOT_PIERCE, index, s->pos[0], s->pos[1], s->pos[2]);
        if (++s->pulse >= (s->powered ? 8 : 12)) s->life = fminf(s->life, 0.01f);
        s->retarget = 2;
        return player_shot_damage(s);
    case SHOT_FREEZE:
        if (s->ray) ray_freeze_bound(s, 0.0f, 0);
        else if (s->powered) add_event(p, PEV_SHOT_PIERCE, index, s->pos[0], s->pos[1], s->pos[2]);
        else player_shot_hit(p, index);
        return player_shot_damage(s);
    default:
        return player_shot_damage(s);
    }
}

int player_shot_boss(Player *p, int index, const float box[4], float extent) {
    return player_shot_boss_part(p, index, box, extent, PLAYER_TARGET_BOSS, 1);
}

static float shot_box_entry(const float from[2], const float to[2], const float box[4]) {
    const float delta[2] = {to[0] - from[0], to[1] - from[1]};
    float enter = 0, exit = 1;
    for (int axis = 0; axis < 2; axis++) {
        if (fabsf(delta[axis]) < 1e-6f) {
            if (from[axis] < box[axis] || from[axis] > box[axis + 2]) return 1;
            continue;
        }
        const float a = (box[axis] - from[axis]) / delta[axis], b = (box[axis + 2] - from[axis]) / delta[axis];
        enter = fmaxf(enter, fminf(a, b));
        exit = fminf(exit, fmaxf(a, b));
        if (enter > exit) return 1;
    }
    return enter;
}

float player_shot_box_entry(const Shot *s, const float box[4]) {
    return shot_box_entry((float[]){s->previous_y, s->previous_z}, s->pos + 1, box);
}

int player_shot_before_wall(const Shot *s, const float box[4]) {
    /* A stopped shell cannot use the usual hitbox padding to reach through a wall. */
    return s->swept != SHOT_SWEEP_WORLD ||
        ((s->previous_y != s->pos[1] || s->previous_z != s->pos[2]) && player_shot_box_entry(s, box) < 1);
}

float player_shot_padded_box_entry(const Shot *s, const float box[4], float extent) {
    if (!s->swept || !player_shot_before_wall(s, box)) return 1;
    if (s->swept == SHOT_SWEEP_WORLD) return player_shot_box_entry(s, box);
    const float padded[4] = {box[0] - extent, box[1] - extent, box[2] + extent, box[3] + extent};
    return player_shot_box_entry(s, padded);
}

static int shot_area_hits_boss_cylinder(const Shot *s, const float area[4], const float box[4], float x) {
    if (player_shot_is_pyro_blast(s)) return player_pyro_blast_hits_cylinder(s, x, box);
    if (player_shot_is_brandish_bomb(s)) {
        /* Distance from the spherical blast to the nearest point of the cylinder. */
        const float y = (box[0] + box[2]) * .5f, r = (box[2] - box[0]) * .5f;
        const float dx = s->pos[0] - x, dy = s->pos[1] - y, dist = sqrtf(dx * dx + dy * dy);
        const float t = dist > r ? r / dist : 1;
        return player_shot_area_reaches(s, x + dx * t, y + dy * t, fmaxf(box[1], fminf(box[3], s->pos[2])));
    }
    return player_shot_area_hits_boss_box(s, area, box, x);
}

static int shot_boss_part(Player *p, int index, const float box[4], float extent, int target, int attachable,
                          const float *cylinder_x) {
    Shot *s = &p->shots[index];
    if (!player_shot_can_contact(s) || s->kind == SHOT_BUSTER) return 0;
    const float y = (box[0] + box[2]) * .5f, z = (box[1] + box[3]) * .5f;
    const uint32_t part = UINT32_C(1) << (target - PLAYER_TARGET_BOSS);
    if (s->stuck == -target - 2) {
        s->boss_seen = p->tick;
        s->pos[1] = y + s->offset[0];
        s->pos[2] = z + s->offset[1];
        if (!attachable || !player_shot_zap(s) || s->boss_hit) return 0;
        s->boss_hit = 1;
        return player_shot_damage(s);
    }
    if (s->kind == SHOT_BIT && s->stuck && s->ray) {
        const float origin[2] = {p->y, p->z + HEIGHT * 0.5f};
        const float reach[4] = {box[0] - 20, box[1] - 20, box[2] + 20, box[3] + 20};
        if (!attachable || !player_shot_zap(s) || (s->boss_part_hits & part) ||
            shot_box_entry(origin, s->pos + 1, reach) >= 1) return 0;
        s->boss_part_hits |= part;
        return player_shot_damage(s);
    }
    if (s->stuck < -1) return 0;
    float area[4];
    if (player_shot_area(s, area)) {
        if ((s->boss_part_hits & part) || !(cylinder_x ? shot_area_hits_boss_cylinder(s, area, box, *cylinder_x) :
                                                          player_shot_area_hits_boss_box(s, area, box, p->plane_x))) return 0;
        s->boss_part_hits |= part;
        if (attachable) player_area_contact_rumble(p, s);
        return player_shot_damage(s);
    }
    if (s->boss_hit || !s->swept || player_shot_inert(s)) return 0;
    if (cylinder_x) {
        const float t = player_shot_padded_box_entry(s, box, extent);
        if (t >= 1) return 0;
        s->pos[1] = s->previous_y + t * (s->pos[1] - s->previous_y);
        s->pos[2] = s->previous_z + t * (s->pos[2] - s->previous_z);
    } else {
        if (!player_shot_before_wall(s, box) ||
            fmaxf(s->previous_y, s->pos[1]) < box[0] - extent || fminf(s->previous_y, s->pos[1]) > box[2] + extent ||
            fmaxf(s->previous_z, s->pos[2]) < box[1] - extent || fminf(s->previous_z, s->pos[2]) > box[3] + extent)
            return 0;
        if (s->swept == SHOT_SWEEP_WORLD) {
            const float t = player_shot_box_entry(s, box);
            s->pos[1] = s->previous_y + t * (s->pos[1] - s->previous_y);
            s->pos[2] = s->previous_z + t * (s->pos[2] - s->previous_z);
        } else s->pos[1] = fmaxf(box[0] - extent, fminf(box[2] + extent, s->pos[1]));
    }
    s->boss_hit = 1;
    if (attachable && (s->kind == SHOT_BIT || s->kind == SHOT_STICKY)) {
        s->stuck = -target - 2;
        s->boss_seen = p->tick;
        s->offset[0] = s->pos[1] - y;
        s->offset[1] = s->pos[2] - z;
        s->vel[0] = s->vel[1] = 0;
        s->tick = 0;
        s->swept = s->boss_hit = 0;
        add_event(p, PEV_SHOT_STICK, index, s->pos[0], s->pos[1], s->pos[2]);
        shot_attachment_rumble(p, s);
        return 0;
    }
    if (s->kind == SHOT_RICOCHET) {
        const int damage = player_shot_strike(p, index, -2, s->pos[1], s->pos[2]);
        player_shot_struck(p, index, PLAYER_TARGET_BOSS, box);
        return damage;
    }
    return player_shot_strike(p, index, -2, s->pos[1], s->pos[2]);
}

int player_shot_boss_part(Player *p, int index, const float box[4], float extent, int target, int attachable) {
    return shot_boss_part(p, index, box, extent, target, attachable, NULL);
}

int player_shot_boss_cylinder(Player *p, int index, const float box[4], float x, float extent) {
    return shot_boss_part(p, index, box, extent, PLAYER_TARGET_BOSS, 1, &x);
}

int player_shot_box(Player *p, const float box[4]) {
    for (int k = 0; k < PLAYER_MAX_SHOTS; k++) {
        Shot *s = &p->shots[k];
        if (!s->active) continue;
        const int kind = s->kind;
        if (kind != SHOT_BUSTER) {
            if (player_shot_boss_part(p, k, box, 10.0f, PLAYER_TARGET_BOSS + 23, 0)) return kind;
            continue;
        }
        if (!s->swept) continue;
        const float y0 = fminf(s->previous_y, s->pos[1]), y1 = fmaxf(s->previous_y, s->pos[1]);
        if (y1 < box[0] - 10.0f || y0 > box[2] + 10.0f || s->pos[2] < box[1] - 10.0f || s->pos[2] > box[3] + 10.0f)
            continue;
        player_shot_hit(p, k);
        return kind;
    }
    return -1;
}

void player_shot_follow(Player *p, int index, int alive, float y, float z) {
    Shot *s = &p->shots[index];
    if (!s->active || s->stuck <= 0) return;
    if (!alive) {
        if (s->kind == SHOT_STICKY) explode_sticky(p, index);
        else break_shot(p, index);
        return;
    }
    s->previous_y = s->pos[1];
    s->previous_z = s->pos[2];
    s->pos[1] = y + s->offset[0];
    s->pos[2] = z + s->offset[1];
}

void player_shot_aim(Player *p, int index, float y, float z) {
    Shot *s = &p->shots[index];
    const float dy = y - s->pos[1], dz = z - s->pos[2], length = sqrtf(dy * dy + dz * dz);
    if (length < 1.0f) return;
    s->vel[0] = dy / length * RICOCHET_SPEED;
    s->vel[1] = dz / length * RICOCHET_SPEED;
    s->dir = s->vel[0] < 0.0f ? -1 : 1;
}

int player_shot_zap(const Shot *s) {
    /* Ray's bullet on a wall still zaps along its line (DamageLineTowardsPlayer) */
    return s->active && !s->refracted && s->kind == SHOT_BIT && (s->stuck > 0 || s->stuck < -1 || (s->ray && s->stuck == -1)) && s->retarget;
}

static int spawn_shot(Player *p, int kind, float y, float z, float pitch, float speed, float life);
static int spawn_shot_at(Player *p, int kind, float x, float y, float z, float pitch, float speed, float life);

static void spend_weapon_energy(const Player *p, float *energy, float cost) {
    if (!p->unlimited_ammo) *energy = fmaxf(0.0f, *energy - cost);
}

void player_melee_contact_rumble(Player *p) {
    if (p->character != PLAYER_RAY || p->weapon != PLAYER_WEAPON_BUSTER ||
        p->attack.state != ATTACK_CLAW || p->attack.level != 2 || p->attack.rumble_confirmed) return;
    p->attack.rumble_confirmed = 1;
    game_rumble_offer(&p->weapon_rumble, RUMBLE_LIGHT);
}

void player_area_contact_rumble(Player *p, Shot *s) {
    if (s->kind != SHOT_DRILL || !s->ray || s->rumble_confirmed) return;
    s->rumble_confirmed = 1;
    game_rumble_offer(&p->weapon_rumble, RUMBLE_HIT);
}

/* MN9Shell_Pl03Scratch / Tackle.SpawnW01Blast: with Pyrogen a scratch hitting an enemy (or, in Detonation Stand-by,
   the tackle) spawns one Shell_Pl03W01Blast at it for its EnergyAmount (BlastCount 1 per shell). */
void player_attack_struck(Player *p, float y, float z) {
    player_attack_struck_at(p, p->plane_x, y, z);
}

void player_attack_struck_at(Player *p, float x, float y, float z) {
    player_melee_contact_rumble(p);
    if (p->character != PLAYER_RAY || p->weapon != PLAYER_WEAPON_PYRO || p->attack.pulse) return;
    if (p->attack.state != ATTACK_CLAW && !p->ray_charge) return;
    const float cost = weapon_powered(p) ? 10.0f : 20.0f;
    if (p->weapon_energy[PLAYER_WEAPON_PYRO] < cost) return;
    const int i = spawn_shot_at(p, SHOT_BLAST, x, y, z, 0.0f, 0.0f, RAY_BLAST_LIFE);
    if (i < 0) return;
    p->shots[i].ray = PLAYER_WEAPON_PYRO;
    p->shots[i].extent[0] = p->shots[i].extent[1] = RAY_BLAST_RADIUS;
    spend_weapon_energy(p, &p->weapon_energy[PLAYER_WEAPON_PYRO], cost);
    p->attack.pulse = i + 1;
    game_rumble_offer(&p->weapon_rumble, RUMBLE_HIT);
}

void player_boss_attack_struck(Player *p, int target, const float box[4]) {
    if (p->character != PLAYER_RAY) return;
    player_attack_struck(p, (box[0] + box[2]) * .5f, (box[1] + box[3]) * .5f);
    if (p->weapon == PLAYER_WEAPON_PYRO && p->attack.state == ATTACK_CLAW &&
        p->attack.pulse > 0 && p->attack.pulse <= PLAYER_MAX_SHOTS) {
        Shot *blast = &p->shots[p->attack.pulse - 1];
        if (blast->active && blast->kind == SHOT_BLAST && blast->ray == PLAYER_WEAPON_PYRO)
            blast->blast_followup = target;
    }
}

/* MN9PickupXel.GiveTo -> RecoveryResorptionWeaponEnergy (MN9Pl01Pawn / MN9Pl03Pawn; Call has none):
   (GradeRate[grade] * 2 - 1) * 5 * rate for the current weapon; Ray multiplies the absorbing tackle's RecoveryRate. */
void player_xel_energy(Player *p, int grade, float rate) {
    static const float GRADE_RATE[3] = {2.0f, 1.5f, 1.0f};  /* MN9PlayerPawn.GradeRate */
    if (p->character == PLAYER_CALL || p->dead_time > 0.0f) return;
    const int g = grade < 0 ? 0 : grade > 2 ? 2 : grade;
    float *energy = &p->weapon_energy[p->weapon];
    *energy = fminf(PLAYER_WEAPON_ENERGY, *energy + (GRADE_RATE[g] * 2.0f - 1.0f) * 5.0f * rate);
}

float player_tackle_recovery(const Player *p) {
    return p->character == PLAYER_RAY && p->attack.tackle_weapon == PLAYER_WEAPON_COUNTERSHADE &&
           (p->dashing || p->swept_dash || p->swoop == SWOOP_DIVE) ? 1.5f : 1.0f;
}

int player_time_stop(const Player *p) {
    /* Beck's StartChange sets bPlayersOnly; Ray's does not */
    return ((p->character == PLAYER_RAY && p->attack.state == ATTACK_BOMB) ||
            (p->change && p->character != PLAYER_RAY) || p->exchange) &&
           p->dead_time <= 0.0f;
}

/* Pl02_Exchange's SequenceLength; MN9Pl02Controller ExchangeEffectWaitTime (Pl02_Exchange's PlayParticleEffect
   notify); Pl02sp_Exchange's SupportEject notify. */
#define EXCHANGE_LENGTH 1.4666667f
#define EXCHANGE_EFFECT_TIME 0.968f
#define EXCHANGE_EJECT_TIME 0.46f

int player_start_exchange(Player *p) {
    if (p->character != PLAYER_CALL || p->exchange || p->change || p->dead_time > 0.0f || p->demo) return 0;
    p->exchange = EXCHANGE_LANDING;
    p->exchange_time = 0.0f;
    p->dashing = p->dash_jump = 0;
    p->hover = 0;
    p->shift = SHIFT_NONE;
    memset(&p->attack, 0, sizeof(p->attack));
    return 1;
}

static void update_exchange(Player *p, const Level *lv, const Character *c, float dt) {
    const float length = c && p->clips[A_EXCHANGE] > 0 ? character_clip_length(c, p->clips[A_EXCHANGE]) : EXCHANGE_LENGTH;
    const float before = p->exchange_time;
    p->exchange_time += dt;
    const float center = p->z + HEIGHT * 0.5f;
    if (before < EXCHANGE_EJECT_TIME && p->exchange_time >= EXCHANGE_EJECT_TIME)
        add_event(p, PEV_EXCHANGE, EXCHANGE_EV_EJECT, lv->plane_x, p->y - (float)p->facing * 20.0f, center + 30.0f);
    if (before < EXCHANGE_EFFECT_TIME && p->exchange_time >= EXCHANGE_EFFECT_TIME)
        add_event(p, PEV_EXCHANGE, EXCHANGE_EV_EFFECT, lv->plane_x, p->y, center);
    p->vy = 0.0f;
    p->to.time = fminf(p->exchange_time, length);
    p->from.time += dt;
    p->blend = fminf(1.0f, p->blend + dt / 0.1f);
    if (p->backpack.clip >= 0) p->backpack.time += dt;
    if (p->exchange_time >= length) {
        /* EndReplaceSupport: AddWeaponEnergy(MaxWeaponEnergy) */
        p->weapon_energy[p->weapon] = PLAYER_WEAPON_ENERGY;
        p->exchange = EXCHANGE_NONE;
        add_event(p, PEV_EXCHANGE, EXCHANGE_EV_END, lv->plane_x, p->y, center);
        set_anim(p, A_STAY);
        p->backpack_state = BACKPACK_STAY;
        p->backpack = (AnimLayer){p->backpack_clips[BACKPACK_STAY], 0, 0};
    }
}

int player_form(const Player *p) {
    if (p->character != PLAYER_BECK || p->weapon == PLAYER_WEAPON_BUSTER || p->weapon == PLAYER_WEAPON_MIC ||
        p->dashing || p->swoop == SWOOP_DIVE)
        return 0;
    return p->weapon;
}

/* MN9Spw04Pawn.TakeDamage: IsDefencedFromFront (TackleFront, the hit ahead of Location) / IsDefencedFromBottom
   (TackleBottom, the hit below Location) against enemies and their shells. */
void player_hurt_combat_at(Player *p, int damage, float from_y, float from_z) {
    const PlayerWeaponAttack *a = &p->attack;
    if (p->weapon == PLAYER_WEAPON_MIC && p->character == PLAYER_BECK && a->state == TACKLE_DRIVE &&
        ((a->front && (from_y - p->y) * p->facing > 0) || (a->bottom && from_z < p->z + HEIGHT * 0.5f))) return;
    player_hurt(p, damage, from_y);
}

void player_hurt_combat(Player *p, int damage, float from_y) {
    player_hurt_combat_at(p, damage, from_y, 1e30f);
}

void player_box(const Player *p, float box[4]) {
    const float h = p->crouch ? CROUCH_HEIGHT : HEIGHT;
    box[0] = p->y - RADIUS;
    box[1] = p->z;
    box[2] = p->y + RADIUS;
    box[3] = p->z + h;
}

/* StartReverseJumpSign..EndReverseJump: SetHit(false). The back jump shot has no such call; Ray's cloak
   (StateAttackW08Stealth) and bomb (StateAttackW07Bomb.BeginState) do. */
/* MN9Pl03Pawn.StartDash: SetHit(false) for DashInvinsibleTImer 0.1 s, the whole homing dash (W06DashDir). */
static int ray_dash_hidden(const Player *p) {
    return p->character == PLAYER_RAY && p->dashing &&
           (p->dash_time < 0.1f || p->dash_dir[0] != 0.0f || p->dash_dir[1] != 0.0f);
}
int player_vulnerable(const Player *p) {
    return p->dead_time <= 0.0f && p->invincible <= 0.0f && !p->demo && p->shift != SHIFT_REVERSE_SIGN &&
           p->shift != SHIFT_REVERSE && !p->stealth && !p->change && !player_time_stop(p) && !ray_dash_hidden(p) &&
           !p->tackle_bump && !(p->character == PLAYER_RAY && p->attack.state == TACKLE_BUMP) &&
           !(p->attack.hitstop > 0.0f) &&  /* StateBlowHitStop: SetHit(false) */
           p->noclip <= 0.0f;
}

int player_visible(const Player *p) {
    if (p->hidden) return 0;
    return p->invincible <= 0.0f || p->hurt_time > 0.0f || fmodf(p->invincible, 0.1f) >= 0.05f;
}

static void die(Player *p, float plane_x) {
    if (p->dead_time > 0.0f || p->noclip > 0.0f) return;
    p->health = 0;
    p->dead_time = DEATH_TIME;
    p->frozen = p->confused = 0;
    p->freeze_gacha = 0;
    p->hidden = 1;  /* Beck bursts (the death effect) */
    p->vy = p->vz = 0;
    p->dashing = p->dash_jump = 0;
    p->shift = SHIFT_NONE;
    p->ladder = -1;
    p->hang = HANG_NONE;
    p->swoop = SWOOP_NONE;
    p->hover = p->barrier = 0;
    p->stealth = p->stealth_saved = p->ray_charge = 0;
    p->search = p->target = 0;
    add_event(p, PEV_DEATH, -1, plane_x, p->y, p->z + HEIGHT * 0.5f);
}

/* Hanging, Beck's body overlaps the wall by RADIUS - HANG_BACK; step back clear of it (up to a wall behind) so bolts
   and brackets under the edge don't catch his feet. */
static void clear_ledge_wall(Player *p, const Level *lv) {
    const float dir = p->ledge_y > p->y ? 1.0f : -1.0f, to = p->ledge_y - dir * (RADIUS + 0.5f);
    const float back = sweep_side(&p->grid, lv, p->z + STEP_UP + 1.0f, p->z + HEIGHT - 1.0f, p->y, to - dir * RADIUS);
    const float move = fminf((p->y - to) * dir, (p->y - (back + dir * RADIUS)) * dir);
    if (move > 0.0f) p->y -= dir * move;
}

/* Letting go of a ledge (or knocked off it). */
static void leave_ledge(Player *p, const Level *lv) {
    if (p->hang != HANG_HOLD) return;
    p->hang = HANG_NONE;
    if (lv) clear_ledge_wall(p, lv);
}

/* A kill volume or the bottom of the stage. */
static void fall_out(Player *p, const Level *lv) {
    die(p, lv->plane_x);
}

void player_kill(Player *player, float plane_x) {
    die(player, plane_x);
}

void player_heal(Player *p, int amount) {
    if (amount <= 0 || p->dead_time > 0.0f) return;
    if (p->health < PLAYER_MAX_HEALTH)
        p->health = p->health + amount < PLAYER_MAX_HEALTH ? p->health + amount : PLAYER_MAX_HEALTH;
    add_event(p, PEV_HEAL, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
}

void player_hurt(Player *p, int damage, float from_y) {
    if (!player_vulnerable(p) || damage <= 0) return;
    if (p->unlimited_life && p->no_knockback) return;  /* Both toggles restore the old cheat's ignored hits. */
    if (!p->unlimited_life) {
        if (p->xel_time[ACXEL_ARMOR] > 0.0f) damage = damage > 1 ? damage / 2 : 1;
        p->health -= damage;
        if (p->health <= 0) {
            die(p, p->plane_x);
            return;
        }
    }
    p->invincible = INVINCIBLE_TIME;
    if (!p->no_knockback) {
        const float away = from_y > p->y ? -1.0f : 1.0f;
        p->hurt_front = away * (float)p->facing < 0.0f;
        p->hurt_time = HIT_BACK_TIME;
        p->vy = away * HIT_BACK_SPEED;
        p->vz = HIT_BACK_HOP;
        p->grounded = 0;
        p->dashing = p->dash_jump = p->jump_rise = 0;
        p->shift = SHIFT_NONE;
        p->ladder = -1;
        leave_ledge(p, p->level);
        p->hang = HANG_NONE;
        p->swoop = SWOOP_NONE;
        p->hover = 0;
    }
    add_event(p, PEV_HURT, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
}

/* AppendBadStatus extends the timer on a repeat hit, but only BeginState resets the mash count. */
void player_freeze(Player *p, float seconds) {
    if (p->dead_time > 0.0f || p->hidden) return;
    if (seconds <= 0.0f) return;
    const int starting = p->frozen <= 0.0f;
    p->frozen = seconds;
    p->vy = p->vz = 0;
    if (!starting) return;
    p->freeze_gacha = 0;
    p->hurt_time = 0;
    p->dash_ended |= p->dashing;
    p->dash_started = p->dashing = p->dash_jump = p->swept_dash = p->jump_rise = p->hover = 0;
    p->jump_buffer = p->dash_buffer = p->claw_buffer = 0;
    p->swoop = SWOOP_NONE;
    p->shift = SHIFT_NONE;
    leave_ledge(p, p->level);
    p->hang = HANG_NONE;
    p->ladder = -1;
    memset(&p->attack, 0, sizeof(p->attack));
    p->shot_timer = 10;
    add_event(p, PEV_FREEZE, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
}

void player_give_acxel(Player *p, int type, float seconds) {
    if (p->dead_time > 0.0f || type < ACXEL_POWER || type > ACXEL_ARMOR) return;
    if (p->xel_time[type] <= 0.0f) p->xel_order[type] = ++p->xel_sequence;
    p->xel_time[type] = fmaxf(p->xel_time[type], seconds);
}

static int player_health_limit(const Player *p) {
    return p->no_boost ? PLAYER_MAX_HEALTH : PLAYER_BOOST_HEALTH;
}

void player_refill_health(Player *p) {
    const int limit = player_health_limit(p);
    if (p->dead_time > 0.0f || p->health >= limit) return;
    p->health = limit;
    add_event(p, PEV_HEAL, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
}

void player_give_xel(Player *p, int type) {
    if (p->dead_time > 0.0f) return;
    if (type >= ACXEL_POWER && type <= ACXEL_ARMOR) {
        player_give_acxel(p, type, ACXEL_DURATION);
    } else if (type == ACXEL_RECOVERY || type == ACXEL_RECOVERY_PATCH) {
        const int limit = player_health_limit(p);
        if (p->health >= limit) return;
        const int before = p->health;
        p->health += type == ACXEL_RECOVERY_PATCH ? PLAYER_MAX_HEALTH : PLAYER_XEL_BOOST;
        if (p->health > limit) p->health = limit;
        const int tier = player_health_tier(p->health);
        if (tier > player_health_tier(before))
            add_event(p, PEV_XEL_READY, tier - 1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
    }
}

/* Lowest ceiling over the head probes (the middle 70% of the body). */
static float ceiling(const CollisionGrid *g, const Level *lv, float y, float head, float top) {
    float best = NO_CEILING;
    for (int k = -1; k <= 1; k++) {
        const float probe = y + k * RADIUS * .7f;
        best = fminf(best, ray_up_filtered(g, lv, probe, head, top, 1));
        if (lv->colo_battle_barrier_on) {
            float face[4];
            box_edge(lv->colo_battle_barrier, 1, face);
            up_test(face, probe, head, top, &best);
        }
    }
    return best;
}

static void move_and_collide(Player *p, const Level *lv, float dt) {
    const CollisionGrid *g = &p->grid;
    const float height = p->crouch ? CROUCH_HEIGHT : HEIGHT;
    if (p->demo) p->vy = 0.0f;
    float surface_speed = 0;
    for (uint32_t index = 0; !p->demo && p->grounded && p->vz <= 0 && index < lv->move_floor_count; index++) {
        const LevelMoveFloor *floor = &lv->move_floors[index];
        if (p->y >= floor->box[0] && p->y <= floor->box[2] &&
            p->z >= floor->box[1] - STEP_UP && p->z <= floor->box[3] + STEP_UP) {
            surface_speed = floor->speed;
            break;
        }
    }
    float wind_y = 0, wind_z = 0;
    for (uint32_t index = 0; !p->demo && !p->grounded && index < lv->wind_count; index++) {
        const LevelWind *wind = &lv->winds[index];
        const float center_z = p->z + height * 0.5f;
        if (p->plane_x >= wind->min[0] && p->plane_x <= wind->max[0] &&
            p->y >= wind->min[1] && p->y <= wind->max[1] &&
            center_z >= wind->min[2] && center_z <= wind->max[2]) {
            wind_y = wind->velocity[1];
            wind_z = wind->velocity[2];
        }
    }
    const float horizontal_speed = p->vy + surface_speed + wind_y;
    const float vertical_speed = p->vz + wind_z;
    /* Horizontal: the whole body above step-up height, so jagged or ribbed sides stop Beck at their outermost point
       instead of letting the ceiling probes catch overhangs after a jump. */
    if (horizontal_speed != 0.0f) {
        const float dir = horizontal_speed > 0 ? 1.0f : -1.0f;
        float target = p->y + horizontal_speed * dt;
        float hit = sweep_side(g, lv, p->z + STEP_UP + 4, p->z + height - 1, p->y, target + dir * RADIUS);
        const float lip = sweep_lip(g, lv, p->z, p->y, target + dir * RADIUS);
        if ((lip - hit) * dir < 0) hit = lip;
        if (lv->colo_battle_barrier_on) for (int k = 2; k < 4; k++) {
            float face[4];
            box_edge(lv->colo_battle_barrier, k, face);
            sweep_test(face, p->z + STEP_UP, p->z + height - 1, p->y, dir, &hit);
        }
        if ((hit - (target + dir * RADIUS)) * dir < 0) {
            /* A face already inside the body stops Beck; pushing him back would skip the walls behind him. */
            target = (hit - dir * RADIUS - p->y) * dir > 0 ? hit - dir * RADIUS : p->y;
            p->vy = 0;
            /* PlayerDashing has no HitWall: the dash runs its time and Ray's tackle stays out against the wall. */
            if (p->character != PLAYER_RAY) p->dashing = 0;
        }
        p->y = target;
    }
    /* Vertical */
    if (vertical_speed > 0) {
        const float head = p->z + height, top = head + vertical_speed * dt;
        /* From just under the head: a ceiling touching it (zero headroom) must stop the jump, not let it in. */
        const float probe = head - 2.0f;
        const float ceil = ceiling(g, lv, p->y, probe, top);
        float nudge = 0.0f;
        /* Corner correction: slip sideways past the edge of a shallow overhang (a truck's top lip). */
        for (float d = 1.0f; HIT_CEILING(ceil) && nudge == 0.0f && d <= CORNER_NUDGE; d += 1.0f)
            for (float s = -1.0f; s <= 1.0f; s += 2.0f) {
                const float y = p->y + s * d, edge = y + s * RADIUS;
                if (!HIT_CEILING(ceiling(g, lv, y, probe, top)) &&
                    sweep_side(g, lv, p->z + STEP_UP + 4, head - 1, p->y, edge) == edge) {
                    nudge = s * d;
                    break;
                }
            }
        if (nudge != 0.0f) {
            p->y += nudge;
            p->z += vertical_speed * dt;
        } else if (HIT_CEILING(ceil)) {
            p->z = ceil - height - 0.1f;
            /* An updraft can still push a falling player into the roof. Keep that fall velocity. */
            p->vz = fminf(p->vz, 0.0f);
        } else {
            p->z += vertical_speed * dt;
        }
        p->grounded = 0;
        return;
    }
    const float drop = vertical_speed * dt;
    const float bottom = p->z + drop - (p->grounded ? SNAP_DOWN : 0.0f) - 0.5f;
    float ground = NO_GROUND;
    /* Feet are inset from the body: small fittings beside a wall must not become standing platforms. */
    const float probes[3] = {p->y, p->y - RADIUS * 0.5f, p->y + RADIUS * 0.5f};
    const float skip_lo = p->drop_time > 0.0f ? p->drop_lo : 1.0f, skip_hi = p->drop_time > 0.0f ? p->drop_hi : 0.0f;
    /* Up to the body sweep's lower edge: a bevelled lip there is stepped onto, not slid under (steep lips block). */
    const float reach = STEP_UP + 4.0f;
    for (int k = 0; k < 3; k++) {
        const int inside = probes[k] >= p->drop_y0 && probes[k] <= p->drop_y1;
        ground = fmaxf(ground, ray_down_skip(g, lv, probes[k], p->z + reach, bottom,
                                            inside ? skip_lo : 1.0f, inside ? skip_hi : 0.0f));
        if (lv->colo_battle_barrier_on) {
            float face[4];
            box_edge(lv->colo_battle_barrier, 0, face);
            down_test(face, 0, probes[k], p->z + reach, bottom, 1.0f, 0.0f, &ground);
        }
    }
    /* The cylinder cannot sink into a slot narrower than itself (a doorway's threshold): both rims hold it. */
    if (!HIT_GROUND(ground) && p->drop_time <= 0.0f) {
        const float left = ray_down(g, lv, p->y - RADIUS, p->z + reach, bottom);
        const float right = ray_down(g, lv, p->y + RADIUS, p->z + reach, bottom);
        if (HIT_GROUND(left) && HIT_GROUND(right)) ground = fmaxf(left, right);
    }
    if (HIT_GROUND(ground)) {
        p->z = ground;
        p->vz = 0;
        p->grounded = 1;
    } else {
        p->z += drop;
        p->grounded = 0;
    }
    if (p->drop_time > 0.0f && p->z + STEP_UP + 4.0f < p->drop_lo - 1.0f) p->drop_time = 0.0f;
}

/* A solid moved dy sideways this frame, its vertical extent bottom..top and its leading face now at face: whatever of
   the body it reached moves along (UE3's encroachment push). Beck must have been outside it. Returns 0 untouched,
   1 pushed clear, -1 when a wall or his grip holds him: the solid must not move there. */
int player_push_side(Player *p, const Level *lv, float face, float bottom, float top, float dy) {
    const float height = p->crouch ? CROUCH_HEIGHT : HEIGHT, dir = dy > 0.0f ? 1.0f : -1.0f;
    if (dy == 0.0f || p->dead_time > 0.0f || p->hidden) return 0;
    if (p->z + STEP_UP + 4.0f >= top || p->z + height <= bottom + 1.0f) return 0;
    const float depth = (face - (p->y - dir * RADIUS)) * dir;
    if (depth <= 0.0f || depth > RADIUS + fabsf(dy) + 2.0f) return 0;
    if (p->hang != HANG_NONE || p->ladder >= 0) return -1;
    const float edge = face + dir * 2.0f * RADIUS;
    const float hit = sweep_side(&p->grid, lv, p->z + STEP_UP + 4.0f, p->z + height - 1.0f, p->y, edge);
    const int held = (hit - edge) * dir < -0.01f;
    const float y = (held ? hit : edge) - dir * RADIUS;
    if ((y - p->y) * dir > 0.0f) p->y = y;
    if (p->vy * dir < 0.0f) p->vy = 0.0f;
    return held ? -1 : 1;
}

/* Only explicitly exported jump-through boards qualify (thin scenery is solid); no probe may stand on solid floor.
   out: the run of touching boards at that height (y0, bottom, y1, top): bridges are cooked as many pieces. */
static int on_board(const Level *lv, float y, float z) {
    for (uint32_t i = 0; i < lv->platform_count; i++) {
        const float *b = lv->platforms[i];
        if (y >= b[0] && y <= b[2] && fabsf(z - b[3]) <= 2.0f) return 1;
    }
    return 0;
}

static int drop_platform(const Player *p, const Level *lv, float out[4]) {
    const float foot = RADIUS * 0.5f;
    int supported = 0, solid = 0;
    float y_on = 0.0f;
    for (int k = -1; k <= 1; k++) {
        const float y = p->y + foot * k, g = ray_down(&p->grid, lv, y, p->z + 2, p->z - 2);
        if (!HIT_GROUND(g)) continue;
        if (on_board(lv, y, g)) supported = 1, y_on = y;
        else solid = 1;
    }
    if (!supported || solid) return 0;
    out[0] = out[2] = y_on;
    out[1] = 1e30f;
    out[3] = -1e30f;
    for (int grown = 1; grown;) {
        grown = 0;
        for (uint32_t i = 0; i < lv->platform_count; i++) {
            const float *b = lv->platforms[i];
            if (fabsf(p->z - b[3]) > 2.0f || b[0] > out[2] + 1.0f || b[2] < out[0] - 1.0f) continue;
            if (b[0] < out[0] || b[2] > out[2] || b[1] < out[1] || b[3] > out[3]) grown = 1;
            out[0] = fminf(out[0], b[0]);
            out[2] = fmaxf(out[2], b[2]);
            out[1] = fminf(out[1], b[1]);
            out[3] = fmaxf(out[3], b[3]);
        }
    }
    return 1;
}

static float orient(float py, float pz, float qy, float qz, float ry, float rz) {
    return (qy - py) * (rz - pz) - (qz - pz) * (ry - py);
}

/* Whether segment s properly crosses the line a-b (touching does not count). */
static int crosses(const float *s, float ay, float az, float by, float bz) {
    return orient(s[0], s[1], s[2], s[3], ay, az) * orient(s[0], s[1], s[2], s[3], by, bz) < 0.0f &&
           orient(ay, az, by, bz, s[0], s[1]) * orient(ay, az, by, bz, s[2], s[3]) < 0.0f;
}

/* A zero-extent trace from a to b that hits no collision. */
static int line_clear(const CollisionGrid *g, const Level *lv, float ay, float az, float by, float bz) {
    float e[4];
    int c0, c1;
    cell_range(g, lv, fminf(ay, by), fmaxf(ay, by), &c0, &c1);
    for (int c = c0; c <= c1; c++)
        for (uint32_t k = g->start[c]; k < g->start[c + 1]; k++)
            if (crosses(lv->segments[g->items[k]], ay, az, by, bz)) return 0;
    FOR_MOVER_SEGMENTS(lv, fminf(ay, by), fmaxf(ay, by), k)
        if (crosses(lv->mover_segments[k], ay, az, by, bz)) return 0;
    for (int b = 0; b < g->box_count; b++)
        for (int k = 0; k < 4; k++) {
            box_edge(g->boxes[b], k, e);
            if (crosses(e, ay, az, by, bz)) return 0;
        }
    return 1;
}

/* Trace the player body against a segment expanded by its rectangular side-view cylinder. */
static int body_trace_hits(const float s[4], const float from[2], const float to[2]) {
    const float axes[3][2] = {{1, 0}, {0, 1}, {s[1] - s[3], s[2] - s[0]}};
    float enter = 0, leave = 1;
    for (int i = 0; i < 3; i++) {
        const float y = axes[i][0], z = axes[i][1];
        if (y == 0 && z == 0) continue;
        const float a = y * s[0] + z * s[1], b = y * s[2] + z * s[3];
        const float extent = fabsf(y) * (RADIUS - 0.1f) + fabsf(z) * (HEIGHT * 0.5f - 0.1f);
        const float start = y * from[0] + z * from[1], d = y * (to[0] - from[0]) + z * (to[1] - from[1]);
        const float lo = fminf(a, b) - extent, hi = fmaxf(a, b) + extent;
        if (fabsf(d) < 1e-5f) {
            if (start <= lo || start >= hi) return 0;
        } else {
            const float t0 = (lo - start) / d, t1 = (hi - start) / d;
            enter = fmaxf(enter, fminf(t0, t1));
            leave = fminf(leave, fmaxf(t0, t1));
            if (enter >= leave) return 0;
        }
    }
    return 1;
}

static int drill_hang_clear(const Player *p, const Level *lv, float wall, float top) {
    const CollisionGrid *g = &p->grid;
    const float from[2] = {p->y, p->z + HEIGHT * 0.5f};
    const float to[2] = {wall - p->facing * HANG_BACK, top - HANG_OFFSET + HEIGHT * 0.5f};
    const float lo = fminf(from[0], to[0]) - RADIUS, hi = fmaxf(from[0], to[0]) + RADIUS;
    int c0, c1;
    cell_range(g, lv, lo, hi, &c0, &c1);
    for (int c = c0; c <= c1; c++)
        for (uint32_t k = g->start[c]; k < g->start[c + 1]; k++)
            if (body_trace_hits(lv->segments[g->items[k]], from, to)) return 0;
    FOR_MOVER_SEGMENTS(lv, lo, hi, k)
        if (body_trace_hits(lv->mover_segments[k], from, to)) return 0;
    for (int b = 0; b < g->box_count; b++) {
        const float *box = g->boxes[b];
        if (to[0] + RADIUS > box[0] && to[0] - RADIUS < box[2] &&
            to[1] + HEIGHT * 0.5f > box[1] && to[1] - HEIGHT * 0.5f < box[3]) return 0;
        for (int k = 0; k < 4; k++) {
            float edge[4];
            box_edge(box, k, edge);
            if (body_trace_hits(edge, from, to)) return 0;
        }
    }
    return 1;
}

/* A ceiling between Beck and the ledge top would pull him into solid rock or an overhanging crate. */
static int ledge_buried(const Player *p, const Level *lv, float top) {
    const float from = p->z + HEIGHT * 0.5f;
    return from < top + STEP_UP && HIT_CEILING(ray_up(&p->grid, lv, p->y, from, top + STEP_UP));
}

/* IsEnableHangLeadgeActor rejects bSlipFloor on the candidate, not on the player's current floor, and bNoLedgeCheck:
   a Gm46 until it turns into its block (its mover is hidden while the virus cluster shows). */
static int slippery_ledge(const Player *p, const Level *lv, float y, float z) {
    const CollisionGrid *g = &p->grid;
    for (uint32_t span = 0; lv->mover_spans && lv->mover_state && span < lv->mover_span_count; span++) {
        const LevelMoverSpan *s = &lv->mover_spans[span];
        if (y < s->y0 || y > s->y1 || !lv->mover_state[s->mover].hidden || !cryo_pass_mover(lv, span)) continue;
        for (uint32_t k = s->first; k < s->first + s->count; k++) {
            const float *q = lv->mover_segments[k];
            if (y >= fminf(q[0], q[2]) && y <= fmaxf(q[0], q[2]) && z >= fminf(q[1], q[3]) - 1.0f &&
                z <= fmaxf(q[1], q[3]) + 1.0f) return 1;
        }
    }
    for (int i = 0; i < g->box_count; i++) {
        if (!(g->box_slippery ? g->box_slippery[i] : i < g->pillar_ice_count)) continue;
        const float *b = g->boxes[i];
        if (y >= b[0] && y <= b[2] && fabsf(z - b[3]) < 1.0f) return 1;
    }
    for (uint32_t i = 0; i < lv->volume_count; i++) {
        const LevelVolume *v = &lv->volumes[i];
        if ((v->type == VOLUME_SLIP || (v->type == VOLUME_SLIP_MELT && !p->slip_melted)) &&
            y >= v->box[0] && y <= v->box[2] && z >= v->box[1] - 4.0f && z <= v->box[3] + 4.0f) return 1;
    }
    return 0;
}

/* A ledge in front: a wall at height probe_z within reach whose top lies in [top_lo, top_hi], with room to stand
   on it. Returns the wall face (y) and the top (z). */
static int find_ledge(const Player *p, const Level *lv, float probe_z, float top_lo, float top_hi, float *wall_y,
                      float *top_z) {
    const CollisionGrid *g = &p->grid;
    const float dir = (float)p->facing, reach = p->y + dir * (RADIUS + LEDGE_REACH);
    const float wall = ray_side(g, lv, probe_z, p->y, reach);
    if ((wall - reach) * dir >= 0.0f) return 0;
    const float probe = wall + dir * 6.0f;
    const float top = ray_down(g, lv, probe, top_hi, top_lo);
    if (!HIT_GROUND(top) || slippery_ledge(p, lv, probe, top)) return 0;
    for (int k = 0; k <= 2; k++)
        if (HIT_CEILING(ray_up(g, lv, probe + dir * RADIUS * (float)k, top + 1.0f, top + HEIGHT))) return 0;
    const float over = ray_side(g, lv, top + STEP_UP, p->y, probe + dir * RADIUS * 2.0f);
    if ((over - (probe + dir * RADIUS * 2.0f)) * dir < 0.0f || ledge_buried(p, lv, top)) return 0;
    *wall_y = wall;
    *top_z = top;
    return 1;
}

/* MN9PlayerPawn.LedgeCheck for hanging: a top in the column LeadgeCheckLengthH past the body, its wall found below the
   top, and only LEDGE_ROOM clear above it (shallow recesses in a wall are ledges too). */
static int find_hang_ledge(const Player *p, const Level *lv, float top_lo, float top_hi, float *wall_y, float *top_z) {
    const CollisionGrid *g = &p->grid;
    const float dir = (float)p->facing, reach = p->y + dir * (RADIUS + LEDGE_REACH);
    float column = NO_GROUND, wall = reach, column_y = p->y;
    for (float distance = LEDGE_REACH; distance >= 8.0f; distance -= 8.0f) {
        column_y = p->y + dir * (RADIUS + distance);
        column = ray_down(g, lv, column_y, top_hi, top_lo);
        if (!HIT_GROUND(column)) continue;
        wall = ray_side(g, lv, column - LEDGE_REACH, p->y, reach);
        for (float dz = 4.0f; (wall - reach) * dir >= 0.0f && dz < LEDGE_REACH; dz += 4.0f)
            wall = ray_side(g, lv, column - dz, p->y, reach);
        if ((wall - reach) * dir < 0.0f) break;
    }
    if (!HIT_GROUND(column) || (wall - reach) * dir >= 0.0f) return 0;
    /* The edge itself may stand higher than the column (a truck's rim). */
    const float edge_y = wall + dir * 6.0f;
    const float edge = ray_down(g, lv, edge_y, top_hi, top_lo);
    const float top = HIT_GROUND(edge) ? edge : column;
    if (slippery_ledge(p, lv, HIT_GROUND(edge) ? edge_y : column_y, top) || ledge_buried(p, lv, top)) return 0;
    /* Sliced render meshes have internal faces: a top inside solid geometry has its wall right above it too. The Mine
       traces CheckLedgeLandEmptySpace's diagonal (LEDGE_ROOM on and up from the edge), which also rejects the 8-deep
       brackets studding its walls; the horizontal checks below only look just past the edge there, as a crib's post
       may stand behind the log the hands hold. */
    if (lv->one_sided && !line_clear(g, lv, wall + dir, top + 1.0f, wall + dir * LEDGE_ROOM, top + LEDGE_ROOM))
        return 0;
    const float into = wall + dir * (lv->one_sided ? 4.0f : LEDGE_REACH);
    for (float dz = 8.0f; dz <= LEDGE_ROOM; dz += LEDGE_ROOM - 8.0f)
        if ((ray_side(g, lv, top + dz, p->y, into) - into) * dir < 0.0f) return 0;
    *wall_y = wall;
    *top_z = top;
    return 1;
}

/* LedgeRollingCheck: standing room on the ledge Beck hangs from. */
static int ledge_room(const Player *p, const Level *lv) {
    const CollisionGrid *g = &p->grid;
    const float dir = (float)p->facing, probe = p->ledge_y + dir * 6.0f, top = p->ledge_z;
    /* Starts a step up: the grabbed edge can be a bevel just below the real top. */
    for (int k = 0; k <= 2; k++)
        if (HIT_CEILING(ray_up(g, lv, probe + dir * RADIUS * (float)k, top + STEP_UP, top + HEIGHT))) return 0;
    const float over = ray_side(g, lv, top + STEP_UP, p->y, probe + dir * RADIUS * 2.0f);
    return (over - (probe + dir * RADIUS * 2.0f)) * dir >= 0.0f && !ledge_buried(p, lv, top);
}

static void grab_ledge(Player *p, int mode, float wall_y, float top_z) {
    p->hang = mode;
    p->ledge_jump = 0;
    p->hang_released = p->hang_moving = 0;
    p->ledge_y = wall_y;
    p->ledge_z = top_z;
    p->hang_time = 0;
    p->vy = p->vz = 0;
    p->dashing = p->dash_jump = 0;
    p->shift = SHIFT_NONE;
    p->grounded = 0;
    if (mode == HANG_HOLD) {
        p->y = wall_y - (float)p->facing * HANG_BACK;
        p->z = top_z - HANG_OFFSET;
    }
    p->hang_from[0] = p->y;
    p->hang_from[1] = p->z;
    set_anim(p, mode == HANG_HOLD ? A_WALLHOLD_START : A_ROLL_START);
}

/* Leaving a ledge or ladder with Jump: IsEnableFall (Jump + Down held) lets go, otherwise IsEnableJump jumps. */
static void jump_off(Player *p, const Level *lv, const PlayerInput *in) {
    p->jump_buffer = 0;
    p->vz = 0;
    if (in->climb < -0.5f) return;
    p->vz = JUMP_SPEED;
    p->jump_rise = 1;
    add_event(p, PEV_JUMP, -1, lv->plane_x, p->y, p->z);
    set_anim(p, A_JUMPSTART);
}

/* MN9PlayerPawn.GetHangTrigger: a touching hook (its CollisionCylinder r 128 h 64 at +24 overlaps Beck's) whose offset
   from HangLocation is within (-64, 64) across and (-128, 96) up; the nearest wins, the one just let go is skipped
   until ClearHangedTriggerTimer. */
static int find_hook(const Player *p, const Level *lv) {
    int best = -1;
    float best_d = 0.0f;
    for (uint32_t i = 0; i < lv->volume_count; i++) {
        const LevelVolume *v = &lv->volumes[i];
        if (v->type != VOLUME_HANG || ((int)i == p->hook_last && p->hook_lock > 0.0f)) continue;
        if (i < 64 && (p->hook_busy >> i) & 1u) continue;  /* GetAttachedActor() > 0 */
        const float dy = v->box[0] - p->y, dz = v->box[1] - (p->z + HOOK_HEAD);
        if (dy <= -64.0f || dy >= 64.0f || dz <= -128.0f || dz >= 96.0f) continue;
        if (p->z >= v->box[1] + 88.0f || p->z + HEIGHT <= v->box[1] - 40.0f) continue;
        const float d = dy * dy + dz * dz;
        if (best < 0 || d < best_d) {
            best = (int)i;
            best_d = d;
        }
    }
    return best;
}

/* StartHang: stop, hang HangHeadDistance under the hook (SetBase); the hook plays CatchSe and recoils. */
static void grab_hook(Player *p, const Level *lv, int hook) {
    const LevelVolume *v = &lv->volumes[hook];
    p->hang = HANG_HOOK;
    p->hook = p->hook_last = hook;
    p->hook_time = 0;
    p->hang_time = 0;
    p->vy = p->vz = 0;
    p->dashing = p->dash_jump = p->crouch = 0;
    p->grounded = 0;
    p->y = v->box[0];
    p->z = v->box[1] - HOOK_DROP;
    p->hook_z = v->box[1];
    p->hook_vz = 0;
    set_anim(p, A_HANG_START);
    add_event(p, PEV_HOOK, -1, lv->plane_x, v->box[0], v->box[1]);
}

static void finish_ledge(Player *p, const Level *lv) {
    if (p->hang_moving) {
        /* Hands can be on a bevel below the floor where Beck stands. Use that floor for the rider handoff. */
        const float floor = ray_down(&p->grid, lv, p->y, p->z + STEP_UP, p->z);
        if (HIT_GROUND(floor)) p->z = floor;
    }
    p->hang = HANG_NONE;
    p->grounded = 1;
}

/* Hanging: up / towards the wall pulls Beck up, Jump jumps, Down + Jump lets go. Climbing and rolling are timed. */
static void update_hang(Player *p, const Level *lv, const PlayerInput *in, float dt) {
    const float dir = (float)p->facing;
    p->hang_time += dt;
    if (p->hang == HANG_HOOK) {
        /* PlayerHanging: DoHang turns to the stick and follows the hook's recoil; IsEnableFall / IsEnableJump. */
        const LevelVolume *v = &lv->volumes[p->hook];
        if (in->move > 0.3f) p->facing = 1;
        else if (in->move < -0.3f) p->facing = -1;
        p->y = v->box[0];
        p->z = v->box[1] - HOOK_DROP + player_hook_bob(p, p->hook);
        p->vy = p->vz = 0;
        if (dt > 0.0f) p->hook_vz = (v->box[1] - p->hook_z) / dt;
        p->hook_z = v->box[1];
        if (in->jump_pressed) {
            p->hang = HANG_NONE;
            jump_off(p, lv, in);
            /* MN9PlayerPawn.StartJump: off a base that moves up, JumpHeight + Base.Velocity.Z */
            if (p->vz > 0.0f && p->hook_vz > 0.0f) p->vz += p->hook_vz;
        }
        return;
    }
    if (p->hang == HANG_HOLD) {
        if (in->move * dir <= 0.3f) p->hang_released = 1;
        if (in->jump_pressed) {
            /* letting go steps clear of the wall at once; a jump only once it falls back below the top */
            p->ledge_jump = in->climb >= -0.5f;
            if (p->ledge_jump) p->hang = HANG_NONE;
            else leave_ledge(p, lv);
            p->ledge_ignore = LEDGE_IGNORE;
            jump_off(p, lv, in);
        } else if (p->hang_time >= HANG_START_TIME && (in->climb > 0.5f || ((p->hang_released || !p->hang_moving) && in->move * dir > 0.3f)) &&
                   ledge_room(p, lv)) {
            /* Pl01_Climb starts offset down at the hands and ends at the actor: move the actor to the top now. */
            p->hang = HANG_CLIMB;
            p->hang_time = 0;
            p->y = p->ledge_y + dir * (RADIUS + 2.0f);
            p->z = p->ledge_z;
            set_anim(p, A_CLIMB);
            p->blend = 1.0f;
            add_event(p, PEV_CLIMB, -1, lv->plane_x, p->y, p->z);
        }
        return;
    }
    if (p->hang == HANG_CLIMB) {
        if (p->hang_time >= CLIMB_TIME) finish_ledge(p, lv);
        return;
    }
    /* Roll: a quick arc over the edge. */
    const float t = fminf(1.0f, p->hang_time / ROLL_TIME);
    const float top_y = p->ledge_y + dir * (RADIUS + 2.0f);
    p->z = p->hang_from[1] + (p->ledge_z - p->hang_from[1]) * fminf(1.0f, t * 1.6f);
    p->y = p->hang_from[0] + (top_y - p->hang_from[0]) * t;
    if (p->anim_state == A_ROLL_START && p->to.time >= 0.07f) set_anim(p, A_ROLL_LOOP);
    if (t >= 1.0f) {
        p->z = p->ledge_z;
        finish_ledge(p, lv);
        set_anim(p, A_ROLL_LAND);
    }
}

static float air_velocity(float v, float target, float speed, float target_scale, float dt) {
    const float k = 1.0f - expf(-AIR_RATE * dt);
    if (target == 0.0f) return v * (1.0f - k);
    const float dir = target > 0.0f ? 1.0f : -1.0f;
    const float next = v + (dir * speed * target_scale - v) * k;
    const float limit = fmaxf(speed * AIR_CAP, v * dir);
    return next * dir > limit ? dir * limit : next;
}

static float ground_velocity(float v, float target, float dt) {
    if (target == 0.0f || v * target < 0.0f) v *= expf(-GROUND_BRAKE * dt);
    if (target == 0.0f) return fabsf(v) < 1.0f ? 0.0f : v;
    if (v * target >= target * target) return target;
    const float step = GROUND_ACCEL * dt;
    return v + fmaxf(-step, fminf(step, target - v));
}

/* Standing on a bSlipFloor mesh (VOLUME_SLIP / VOLUME_SLIP_MELT) or on generated Gm17 ice. */
static int on_slip_floor(const Player *p, const Level *lv) {
    for (int i = 0; i < p->grid.pillar_ice_count && i < p->grid.box_count; i++) {
        const float *ice = p->grid.boxes[i];
        if (p->y + RADIUS - 1.0f > ice[0] && p->y - RADIUS + 1.0f < ice[2] && fabsf(p->z - ice[3]) < 1.0f)
            return 1;
    }
    for (uint32_t i = 0; i < lv->volume_count; i++) {
        const LevelVolume *v = &lv->volumes[i];
        if ((v->type == VOLUME_SLIP || (v->type == VOLUME_SLIP_MELT && !p->slip_melted)) && p->y >= v->box[0] &&
            p->y <= v->box[2] && p->z >= v->box[1] - 4.0f && p->z <= v->box[3] + 4.0f) return 1;
    }
    return 0;
}

/* Is the point inside a water volume? Returns that volume's top (GetWaterSurfaceZ), else NO_GROUND. */
static float water_at(const Level *lv, float y, float z) {
    float surface = NO_GROUND;
    for (uint32_t i = 0; i < lv->volume_count; i++) {
        const LevelVolume *v = &lv->volumes[i];
        if (v->type == VOLUME_WATER && y >= v->box[0] && y <= v->box[2] && z >= v->box[1] && z <= v->box[3] &&
            v->box[3] > surface) surface = v->box[3];
    }
    return surface;
}

/* PhysicsVolume changes at the pawn's Location (the cylinder centre): PawnEntered/LeavingVolumeExtra splash. */
static void update_water(Player *p, const Level *lv) {
    const float surface = water_at(lv, p->y, p->z + HEIGHT * 0.5f);
    const int in_water = surface != NO_GROUND;
    if (in_water != p->in_water && !p->hidden && p->dead_time <= 0.0f)
        add_event(p, PEV_SPLASH, in_water, lv->plane_x, p->y, in_water ? surface : p->water_surface);
    p->in_water = in_water;
    if (in_water) p->water_surface = surface;
}

static void check_volumes(Player *p, const Level *lv) {
    if (fabsf(p->grid.plane_x - lv->plane_x) > 128) return;
    float b[4];
    player_box(p, b);
    for (uint32_t i = 0; i < lv->volume_count; i++) {
        const LevelVolume *v = &lv->volumes[i];
        if (b[2] < v->box[0] || b[0] > v->box[2] || b[3] < v->box[1] || b[1] > v->box[3]) continue;
        if (v->type == VOLUME_KILL && p->kill_floor_damage == KILL_FLOOR_PRISON) {
            /* hit from behind, so the knockback carries on across the floor */
            player_hurt(p, KILL_FLOOR_DAMAGE, p->y - (float)p->facing);
            continue;
        }
        if (v->type == VOLUME_KILL && p->kill_floor_damage == KILL_FLOOR_SPIKES) {
            /* spike walls push Beck off them, spike floors and ceilings back the way he came */
            const int wall = v->box[3] - v->box[1] > v->box[2] - v->box[0];
            /* A body stopped flush by collision has not entered the spike wall. */
            if (wall && (b[2] <= v->box[0] || b[0] >= v->box[2])) continue;
            const float ahead = p->vy > 1.0f ? 1.0f : p->vy < -1.0f ? -1.0f : (float)p->facing;
            player_hurt(p, SPIKE_DAMAGE, wall ? (v->box[0] + v->box[2]) * 0.5f : p->y + ahead);
            continue;
        }
        if (v->type == VOLUME_KILL || v->type == VOLUME_FALL_OUT) {
            fall_out(p, lv);
            return;
        }
        if (v->type == VOLUME_CHECKPOINT && p->grounded && (int)i != p->checkpoint_volume) {
            p->checkpoint[0] = p->y;
            p->checkpoint[1] = p->z;
            p->checkpoint_volume = (int)i;
            add_event(p, PEV_CHECKPOINT, -1, lv->plane_x, p->y, p->z);
        }
    }
}

/* Room to stand up from a squat dash. */
static int can_stand(const Player *p, const Level *lv) {
    const float lo = p->z + CROUCH_HEIGHT, hi = p->z + HEIGHT;
    for (int k = -1; k <= 1; k++)
        if (HIT_CEILING(ray_up(&p->grid, lv, p->y + RADIUS * 0.7f * (float)k, lo, hi))) return 0;
    return 1;
}

static int find_ladder(const Level *lv, float y, float z_lo, float z_hi) {
    for (uint32_t i = 0; i < lv->ladder_count; i++) {
        const float *b = lv->ladders[i];
        if (y >= b[0] && y <= b[2] && z_hi >= b[1] && z_lo <= b[3]) return (int)i;
    }
    return -1;
}

static void fire_shot(Player *p, float plane_x, int want, float pitch) {
    const int call = p->character == PLAYER_CALL, powered = p->xel_time[ACXEL_POWER] > 0.0f;
    /* Retail Call has one shell in flight normally and three with Power Xel; the port always allows three (G9). */
    const int ammo = call ? CALL_SHOTS : PLAYER_BUSTER_SHOTS;
    int active = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) active += p->shots[i].active && p->shots[i].kind == SHOT_BUSTER;
    if (want && active < ammo && !(p->bullets_limited && p->bullets <= 0 && !p->unlimited_ammo) &&
        p->swoop != SWOOP_LAND) {
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
            Shot *s = &p->shots[i];
            if (player_shot_can_contact(s)) continue;
            memset(s, 0, sizeof(*s));
            s->powered = powered;
            s->accel = call ? CALL_SHOT_ACCEL : SHOT_ACCEL;
            s->max_speed = call ? CALL_SHOT_MAX_SPEED : SHOT_MAX_SPEED;
            s->damage = call ? (powered ? 16 : 8) : 0;  /* Pl02_Buster / Pl02_Buster2 HitAttack */
            s->collision_extent = call ? 40.0f : 0.0f;  /* MN9Shell_Pl02Buster.CollisionCylinder */
            const int have_muzzle = p->muzzle[0] != 0.0f || p->muzzle[1] != 0.0f || p->muzzle[2] != 0.0f;
            s->active = 1;
            s->swept = 0;
            s->dir = p->facing;
            s->speed = SHOT_SPEED;
            s->life = SHOT_LIFE;
            s->pos[0] = have_muzzle ? p->muzzle[0] : plane_x;
            s->pos[1] = have_muzzle ? p->muzzle[1] : p->y + 60.0f * (float)p->facing;
            s->pos[2] = have_muzzle ? p->muzzle[2] : p->z + 80.0f;
            s->previous_y = s->pos[1];
            s->previous_z = s->pos[2];
            s->pitch = pitch;
            add_event(p, PEV_SHOT_FIRED, i, s->pos[0], s->pos[1], s->pos[2]);
            p->shot_timer = 0.0f;
            if (p->bullets_limited && !p->unlimited_ammo) p->bullets--;
            break;
        }
    }
}

static int spawn_shot(Player *p, int kind, float y, float z, float pitch, float speed, float life) {
    return spawn_shot_at(p, kind, p->plane_x, y, z, pitch, speed, life);
}

static int spawn_shot_at(Player *p, int kind, float x, float y, float z, float pitch, float speed, float life) {
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        Shot *s = &p->shots[i];
        if (player_shot_can_contact(s)) continue;
        memset(s, 0, sizeof(*s));
        s->active = 1;
        s->kind = kind;
        s->powered = weapon_powered(p);
        s->dir = p->facing;
        s->pitch = pitch;
        s->pos[0] = x;
        s->pos[1] = s->previous_y = y;
        s->pos[2] = s->previous_z = z;
        s->speed = speed;
        s->vel[0] = cosf(pitch) * speed * (float)p->facing;
        s->vel[1] = sinf(pitch) * speed;
        s->life = life;
        if (kind == SHOT_PROPELLER) game_rumble_offer(&p->weapon_rumble, RUMBLE_TICK);
        add_event(p, PEV_SHOT_FIRED, i, s->pos[0], y, z);
        return i;
    }
    return -1;
}

/* GetShellStartLocation: Location + (0, 100 forward, 17) (ladder +8; back jump 120 forward, -20); Init traces back
   from the muzzle so a shell never starts inside a wall. */
static void shot_origin(const Player *p, const Level *lv, float pitch, float forward_scale, float out[2]) {
    const int back = p->shift == SHIFT_BACK;
    const float z = p->z + HEIGHT * 0.5f + (back ? -20.0f : p->ladder >= 0 ? 8.0f : 17.0f);
    const float y = p->y + (back ? 120.0f : 100.0f) * cosf(pitch) * forward_scale * (float)p->facing;
    const float wall = ray_side(&p->grid, lv, z, p->y, y);
    out[0] = (wall - y) * (float)p->facing < 0.0f ? wall - (float)p->facing : y;
    out[1] = z;
}

static int count_shots(const Player *p, int kind, int *oldest) {
    int n = 0;
    float age = -1.0f;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        const Shot *s = &p->shots[i];
        if (!s->active || s->kind != kind) continue;
        n++;
        if (oldest && s->time > age) {
            age = s->time;
            *oldest = i;
        }
    }
    return n;
}

/* Attack press of the shooting forms (ProjectileFire); pitch is the back jump's GetShellAim. */
static void form_fire(Player *p, const Level *lv, float pitch) {
    const int powered = weapon_powered(p);
    float *energy = &p->weapon_energy[p->weapon];
    float at[2];
    /* MaxBullets: out of bullets, Battalion can still set off the one in flight */
    const int empty = p->bullets_limited && p->bullets <= 0 && !p->unlimited_ammo;
    if (empty && p->weapon != PLAYER_WEAPON_BATTALION) return;
    switch (p->weapon) {
    case PLAYER_WEAPON_CRYO: {  /* MaxAmmoCount 3, EnergyAmount 5 / 2 */
        const float cost = powered ? 2.0f : 5.0f;
        if (count_shots(p, SHOT_FREEZE, NULL) >= 3 || *energy < cost) return;
        shot_origin(p, lv, pitch, 1.0f, at);
        if (spawn_shot(p, SHOT_FREEZE, at[0], at[1], pitch, CRYO_SPEED, CRYO_LIFE) < 0) return;
        spend_weapon_energy(p, energy, cost);
        break;
    }
    case PLAYER_WEAPON_DYNA: {  /* five bits fanned ShootAngle 10 apart; a new volley breaks the old one */
        const float cost = powered ? 10.0f : 20.0f, degree = 3.14159265f / 180.0f;
        if (*energy < cost) return;
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
            if (p->shots[i].active && p->shots[i].kind == SHOT_BIT) break_shot(p, i);
        shot_origin(p, lv, 0.0f, 0.0f, at);
        const float base = p->shift == SHIFT_BACK ? -20.0f * degree : 0.0f;
        for (int k = 0; k < 5; k++)
            if (spawn_shot(p, SHOT_BIT, at[0], at[1], base + (float)(k - 2) * 10.0f * degree, DYNA_SPEED,
                           powered ? DYNA_LIFE * 2.0f : DYNA_LIFE) >= 0)
                p->dyna_rumble_armed = 1;
        spend_weapon_energy(p, energy, cost);
        break;
    }
    case PLAYER_WEAPON_BATTALION: {  /* a press detonates the bullet out; otherwise fires one (EnergyAmount 10 / 5) */
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
            if (p->shots[i].active && p->shots[i].kind == SHOT_STICKY) {
                if (p->shots[i].sticky_cloaked && p->shift != SHIFT_BACK) return;
                explode_sticky(p, i);
                if (p->shift != SHIFT_BACK) return;
            }
        const float cost = powered ? 5.0f : 10.0f;
        if (*energy < cost || empty) return;
        shot_origin(p, lv, pitch, 1.0f, at);
        if (spawn_shot(p, SHOT_STICKY, at[0], at[1], pitch, BATTALION_SPEED, BATTALION_LIFE) < 0) return;
        spend_weapon_energy(p, energy, cost);
        p->attack.charge = 0.0f;
        p->attack.level = 0;
        break;
    }
    case PLAYER_WEAPON_COUNTERSHADE: {  /* EnergyAmount 30 / 15; ShootingBullets keeps the two newest shells */
        const float cost = powered ? 15.0f : 30.0f;
        if (*energy < cost) return;
        int oldest = -1;
        if (count_shots(p, SHOT_RICOCHET, &oldest) >= 2) break_shot(p, oldest);
        shot_origin(p, lv, pitch, 1.0f, at);
        if (spawn_shot(p, SHOT_RICOCHET, at[0], at[1], pitch, RICOCHET_SPEED, RICOCHET_LIFE) < 0) return;
        spend_weapon_energy(p, energy, cost);
        break;
    }
    case PLAYER_WEAPON_AVIATOR: {  /* a tap on a ladder throws the propeller (EnergyAmount 5 / 2) */
        const float cost = powered ? 2.0f : 5.0f;
        if (count_shots(p, SHOT_PROPELLER, NULL) || *energy < cost) return;
        shot_origin(p, lv, 0.0f, 1.0f, at);
        const int i = spawn_shot(p, SHOT_PROPELLER, at[0], at[1], 0.0f, PROPELLER_SPEED, PROPELLER_TIME);
        if (i < 0) return;
        p->shots[i].extent[0] = p->shots[i].extent[1] = 96.0f;
        p->shots[i].offset[0] = PROPELLER_ACCEL * (float)p->facing;
        spend_weapon_energy(p, energy, cost);
        break;
    }
    default:
        return;
    }
    p->shot_timer = 0.0f;
    if (p->bullets_limited && !p->unlimited_ammo) p->bullets--;
}

static void propeller_return(Shot *s) {
    s->retarget = 1;
    s->tick = s->time;
    s->origin[0] = s->pos[1];
    s->origin[1] = s->pos[2];
}

/* Ricochet CalcReflection after a wall: retarget next, vanish at MaxReflectionNum. */
static void ricochet_bounce(Player *p, int index, float y, float z) {
    Shot *s = &p->shots[index];
    reset_shot_hits(s);
    ricochet_remember(s, PLAYER_TARGET_WORLD);
    s->retarget = 1;
    s->dir = s->vel[0] < 0.0f ? -1 : 1;
    if (++s->pulse >= (s->powered ? 8 : 12)) {
        break_shot(p, index);
        return;
    }
    add_event(p, PEV_SHOT_BOUNCE, index, s->pos[0], y, z);
}

static void fly_shot(Player *p, const Level *lv, int index, float dt);

static void ricochet_contact(const float segment[4], const Shot *shot, float *time, float normal[2]) {
    const float axes[3][2] = {{1, 0}, {0, 1}, {segment[1] - segment[3], segment[2] - segment[0]}};
    float enter = -1e30f, leave = *time, hit_normal[2] = {0};
    for (int axis = 0; axis < 3; axis++) {
        const float *basis = axes[axis];
        const float start = segment[0] * basis[0] + segment[1] * basis[1];
        const float end = segment[2] * basis[0] + segment[3] * basis[1];
        const float extent = 20.0f * (fabsf(basis[0]) + fabsf(basis[1]));
        const float origin = shot->pos[1] * basis[0] + shot->pos[2] * basis[1];
        const float velocity = shot->vel[0] * basis[0] + shot->vel[1] * basis[1];
        const float low = fminf(start, end) - extent, high = fmaxf(start, end) + extent;
        if (fabsf(velocity) < 1e-6f) {
            if (origin < low || origin > high) return;
            continue;
        }
        const float first = (low - origin) / velocity, last = (high - origin) / velocity;
        const float near = fminf(first, last), far = fmaxf(first, last);
        if (near > enter) {
            enter = near;
            const float scale = (velocity < 0 ? 1.0f : -1.0f) / hypotf(basis[0], basis[1]);
            hit_normal[0] = basis[0] * scale;
            hit_normal[1] = basis[1] * scale;
        }
        leave = fminf(leave, far);
        if (enter > leave) return;
    }
    if (enter < -1e-6f || enter > *time) return;
    *time = fmaxf(enter, 0);
    normal[0] = hit_normal[0];
    normal[1] = hit_normal[1];
}

static void fly_ricochet(Player *p, const Level *level, int index, float dt) {
    Shot *shot = &p->shots[index];
    float time = dt, normal[2] = {0}, edge[4];
    const float low = fminf(shot->pos[1], shot->pos[1] + shot->vel[0] * dt) - 20;
    const float high = fmaxf(shot->pos[1], shot->pos[1] + shot->vel[0] * dt) + 20;
    int first, last;
    cell_range(&p->grid, level, low, high, &first, &last);
    for (int cell = first; cell <= last; cell++)
        for (uint32_t item = p->grid.start[cell]; item < p->grid.start[cell + 1]; item++)
            ricochet_contact(level->segments[p->grid.items[item]], shot, &time, normal);
    FOR_MOVER_SEGMENTS(level, low, high, segment)
        ricochet_contact(level->mover_segments[segment], shot, &time, normal);
    for (int box = 0; box < p->grid.box_count; box++)
        for (int face = 0; face < 4; face++) {
            box_edge(p->grid.boxes[box], face, edge);
            float contact = time, candidate[2] = {0};
            ricochet_contact(edge, shot, &contact, candidate);
            if (candidate[0] == 0 && candidate[1] == 0) continue;
            if (shot->vel[0] > 0 && shot_wall_open(&p->grid, p->grid.boxes[box], face,
                                                   shot->pos[2] + shot->vel[1] * contact)) continue;
            time = contact;
            memcpy(normal, candidate, sizeof(normal));
        }
    shot->pos[1] += shot->vel[0] * time;
    shot->pos[2] += shot->vel[1] * time;
    if (normal[0] == 0 && normal[1] == 0) return;
    /* Damage events use the surface contact, not the centre of the shell's 20-unit collision extent. */
    const float hit_y = shot->pos[1] - (normal[0] != 0 ? copysignf(20, normal[0]) : 0);
    const float hit_z = shot->pos[2] - (normal[1] != 0 ? copysignf(20, normal[1]) : 0);
    shot->pos[1] += normal[0] * 0.01f;
    shot->pos[2] += normal[1] * 0.01f;
    const float speed = hypotf(shot->vel[0], shot->vel[1]);
    const float dot = normal[0] * shot->vel[0] + normal[1] * shot->vel[1];
    if (dot <= -0.95f * speed) {
        const float turn = normal[0] >= 0 ? 1.0f : -1.0f;
        shot->vel[0] = (normal[0] - turn * normal[1]) * speed * 0.70710678f;
        shot->vel[1] = (normal[1] + turn * normal[0]) * speed * 0.70710678f;
    } else {
        shot->vel[0] -= 2 * dot * normal[0];
        shot->vel[1] -= 2 * dot * normal[1];
    }
    ricochet_bounce(p, index, hit_y, hit_z);
}

static void add_boss_target(Player *p, int id, float y, float z, int ray_lock_only, int hidden_by_world) {
    if (p->boss_target_tick != p->tick) {
        p->boss_target_tick = p->tick;
        p->boss_target_count = 0;
    }
    if (p->boss_target_count < PLAYER_MAX_BOSS_TARGETS)
        p->boss_targets[p->boss_target_count++] = (PlayerTarget){y, z, id, ray_lock_only, hidden_by_world};
}

void player_add_boss_target(Player *p, int id, float y, float z) {
    add_boss_target(p, id, y, z, 0, 0);
}

static int target_line_clear(const Player *p, const float from[2], const float to[2]);

void player_add_ray_boss_target(Player *p, int id, const float box[4]) {
    if (!p->search || p->character != PLAYER_RAY || p->weapon != PLAYER_WEAPON_AVIATOR) return;
    const float from[2] = {p->y, p->z + HEIGHT * .5f};
    const float to[2] = {(box[0] + box[2]) * .5f, (box[1] + box[3]) * .5f};
    /* SearchRockOnTarget uses VisibleActors for enemies, but AllActors for the shutter pawn. */
    const int occluded = id != PLAYER_TARGET_SHUTTER && !player_target_visible(p, from, to, box);
    add_boss_target(p, id, to[0], to[1], 1, occluded);
}

void player_shot_target(Player *p, int index, int id) {
    Shot *s = &p->shots[index];
    if (!s->active || s->kind != SHOT_RICOCHET || !s->recent_count) return;
    s->recent[s->recent_count - 1] = s->struck = id;
}

static int segments_cross(const float a[4], const float b[4]) {
    const float ry = a[2] - a[0], rz = a[3] - a[1], sy = b[2] - b[0], sz = b[3] - b[1];
    const float den = ry * sz - rz * sy;
    if (fabsf(den) < 1e-6f) return 0;
    const float qy = b[0] - a[0], qz = b[1] - a[1];
    const float t = (qy * sz - qz * sy) / den, u = (qy * rz - qz * ry) / den;
    return t > 1e-3f && t < 1.0f - 1e-3f && u >= 0.0f && u <= 1.0f;
}

/* IsExistWallForward: nothing of the world between the shot and the target. */
int player_target_visible(const Player *p, const float from[2], const float to[2], const float target_box[4]) {
    const Level *lv = p->level;
    if (!lv) return 1;
    const float line[4] = {from[0], from[1], to[0], to[1]};
    int first, last;
    cell_range(&p->grid, lv, from[0], to[0], &first, &last);
    for (int cell = first; cell <= last; cell++)
        for (uint32_t item = p->grid.start[cell]; item < p->grid.start[cell + 1]; item++)
            if (segments_cross(line, lv->segments[p->grid.items[item]])) return 0;
    const float low = fminf(from[0], to[0]), high = fmaxf(from[0], to[0]);
    FOR_MOVER_SEGMENTS(lv, low, high, segment)
        if (segments_cross(line, lv->mover_segments[segment])) return 0;
    float edge[4];
    for (int box = 0; box < p->grid.box_count; box++) {
        const float *b = p->grid.boxes[box];
        if (target_box && b[0] >= target_box[0] - 1 && b[1] >= target_box[1] - 1 &&
            b[2] <= target_box[2] + 1 && b[3] <= target_box[3] + 1) continue;
        for (int face = 0; face < 4; face++) {
            box_edge(b, face, edge);
            if (segments_cross(line, edge)) return 0;
        }
    }
    return 1;
}

static int target_line_clear(const Player *p, const float from[2], const float to[2]) {
    return player_target_visible(p, from, to, NULL);
}

static int ricochet_recent(const Shot *s, int id) {
    for (int k = 0; k < s->recent_count; k++)
        if (s->recent[k] == id) return 1;
    return 0;
}

void player_ricochet_resolve(Player *p) {
    const int boss_fresh = p->boss_target_count && p->tick - p->boss_target_tick <= 1;
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *s = &p->shots[index];
        if (!s->active || s->kind != SHOT_RICOCHET || !s->retarget) continue;
        const float radius = s->powered ? 1500.0f : 1000.0f, from[2] = {s->pos[1], s->pos[2]};
        float nearest = radius * radius;
        const PlayerTarget *best = NULL;
        int struck_alive = s->struck >= PLAYER_TARGET_BOSS || s->struck < 0;
        for (int list = 0; list < 2; list++) {
            const PlayerTarget *t = list ? p->boss_targets : p->targets;
            const int count = list ? (boss_fresh ? p->boss_target_count : 0) : p->target_count;
            for (int k = 0; k < count; k++) {
                if (t[k].ray_lock_only) continue;
                if (t[k].id == s->struck) struck_alive = 1;
                if (ricochet_recent(s, t[k].id)) continue;
                const float dy = t[k].y - from[0], dz = t[k].z - from[1], d = dy * dy + dz * dz;
                if (d >= nearest) continue;
                const float to[2] = {t[k].y, t[k].z};
                if (!s->powered && !target_line_clear(p, from, to)) continue;
                nearest = d;
                best = &t[k];
            }
        }
        if (best) player_shot_aim(p, index, best->y, best->z);
        else if (s->retarget == 2 && struck_alive) {
            const float dot = s->vel[0] * s->mirror[0] + s->vel[1] * s->mirror[1];
            if (dot < 0.0f) {  /* MirrorVectorByNormal off the struck pawn */
                s->vel[0] -= 2.0f * dot * s->mirror[0];
                s->vel[1] -= 2.0f * dot * s->mirror[1];
            }
            s->dir = s->vel[0] < 0.0f ? -1 : 1;
        }
        if (boss_fresh) s->boss_hit = 0;  /* the boss tracks each pawn's contact itself */
        s->retarget = 0;
    }
}

/* SpawnElecBall: one Shell_Pl03W03ElecBall each way along the surface (SetParam: CollisionRadius off it). */
static void spawn_ripples(Player *p, int index) {
    const Shot b = p->shots[index];
    for (int k = -1; k <= 1; k += 2) {
        const int i = spawn_shot(p, SHOT_RIPPLE, b.pos[1] + b.offset[0] * RAY_RIPPLE_RADIUS,
                                 b.pos[2] + b.offset[1] * RAY_RIPPLE_RADIUS, 0.0f, 0.0f, RAY_RIPPLE_LIFE);
        if (i < 0) return;
        Shot *s = &p->shots[i];
        s->ray = PLAYER_WEAPON_DYNA;
        s->powered = b.powered;
        s->offset[0] = b.offset[0];
        s->offset[1] = b.offset[1];
        s->vel[0] = -b.offset[1] * (float)k * RAY_RIPPLE_SPEED;  /* the normal turned 90 degrees either way */
        s->vel[1] = b.offset[0] * (float)k * RAY_RIPPLE_SPEED;
        s->dir = s->vel[0] < 0.0f ? -1 : 1;
        s->extent[0] = s->extent[1] = RAY_RIPPLE_RADIUS;
    }
}

/* ElecBall.Tick: onwards along the surface for its LifeSpan, round an outer corner where the surface turns away under
   it (up a wall and over its top), gone where something blocks the way (an inner corner). */
static void crawl_ripple(Player *p, const Level *lv, int index, float dt) {
    Shot *s = &p->shots[index];
    const CollisionGrid *g = &p->grid;
    const float y = s->pos[1] + s->vel[0] * dt, z = s->pos[2] + s->vel[1] * dt, r = RAY_RIPPLE_RADIUS, n = r + 16.0f;
    if ((s->life -= dt) <= 0.0f) {
        break_shot(p, index);
        return;
    }
    int support, blocked;
    if (s->offset[0] != 0.0f) {  /* on a wall: up or down it */
        const float probe = y - s->offset[0] * n;
        support = (ray_side(g, lv, z, y, probe) - probe) * s->offset[0] > 0.0f;
        blocked = s->vel[1] > 0.0f ? HIT_CEILING(ray_up(g, lv, y, s->pos[2], z + r)) :
                                     HIT_GROUND(ray_down(g, lv, y, s->pos[2], z - r));
    } else {  /* on a floor / ceiling: along it */
        const float ahead = y + (s->vel[0] < 0.0f ? -r : r);
        support = s->offset[1] > 0.0f ? HIT_GROUND(ray_down(g, lv, y, z, z - n)) : HIT_CEILING(ray_up(g, lv, y, z, z + n));
        blocked = (ray_side(g, lv, z, s->pos[1], ahead) - ahead) * (s->vel[0] < 0.0f ? -1.0f : 1.0f) < 0.0f;
    }
    if (blocked) {
        break_shot(p, index);
        return;
    }
    if (!support) {
        /* the new surface faces where it was heading; it runs on down that face, a step past the edge */
        const float speed = hypotf(s->vel[0], s->vel[1]), dy = s->vel[0] / speed, dz = s->vel[1] / speed;
        const float edge_y = s->pos[1] - s->offset[0] * r, edge_z = s->pos[2] - s->offset[1] * r;
        s->pos[1] = edge_y + dy * r - s->offset[0] * 2.0f;
        s->pos[2] = edge_z + dz * r - s->offset[1] * 2.0f;
        s->vel[0] = -s->offset[0] * speed;
        s->vel[1] = -s->offset[1] * speed;
        s->offset[0] = dy;
        s->offset[1] = dz;
        s->dir = s->vel[0] < 0.0f ? -1 : 1;
        /* settle on the new face */
        const float reach = 2.0f * n;
        if (dy != 0.0f) {
            const float to = s->pos[1] - dy * reach, wall = ray_side(g, lv, s->pos[2], s->pos[1], to);
            if ((wall - to) * dy <= 0.0f) {
                break_shot(p, index);
                return;
            }
            s->pos[1] = wall + dy * r;
        } else {
            const float face = dz > 0.0f ? ray_down(g, lv, s->pos[1], s->pos[2], s->pos[2] - reach)
                                         : ray_up(g, lv, s->pos[1], s->pos[2], s->pos[2] + reach);
            if (dz > 0.0f ? !HIT_GROUND(face) : !HIT_CEILING(face)) {
                break_shot(p, index);
                return;
            }
            s->pos[2] = face + dz * r;
        }
        return;
    }
    s->pos[1] = y;
    s->pos[2] = z;
}
static void update_special_shot(Player *p, const Level *lv, int index, float dt) {
    Shot *s = &p->shots[index];
    if (s->bound_time > 0.0f) {
        const float waiting = fminf(dt, s->bound_time);
        s->bound_time -= waiting;
        s->life -= waiting;
        s->time += waiting;
        if (s->life <= 0.0f) { break_shot(p, index); return; }
        if (s->bound_time > 0.0f) return;
        s->vel[0] = s->bound_vel[0];
        s->vel[1] = s->bound_vel[1];
        s->dir = s->vel[0] < 0.0f ? -1 : 1;
        add_event(p, PEV_SHOT_BOUNCE, index, s->pos[0], s->pos[1], s->pos[2]);
        dt -= waiting;
        if (dt <= 0.0f) return;
    }
    if (s->next_bounce_hits) {
        reset_shot_hits(s);
        s->next_bounce_hits = 0;
        s->pulse++;
    }
    s->previous_y = s->pos[1];
    s->previous_z = s->pos[2];
    s->swept = 1;
    s->time += dt;
    if (s->refracted) {
        s->swept = 0;
        if (s->kind == SHOT_BIT && s->ray) {
            s->vel[1] += FALL_GRAVITY * dt;
            const float y = s->pos[1] + s->vel[0] * dt, z = s->pos[2] + s->vel[1] * dt;
            if (ray_side(&p->grid, lv, s->pos[2], s->pos[1], y) != y ||
                (s->vel[1] < 0 && HIT_GROUND(ray_down(&p->grid, lv, y, s->pos[2], z))) ||
                (s->vel[1] > 0 && HIT_CEILING(ray_up(&p->grid, lv, y, s->pos[2], z)))) {
                break_shot(p, index);
                return;
            }
        }
        s->pos[1] += s->vel[0] * dt;
        s->pos[2] += s->vel[1] * dt;
        if ((s->life -= dt) <= 0.0f) break_shot(p, index);
        return;
    }
    if (s->kind == SHOT_BIT) s->retarget = 0;
    switch (s->kind) {
    case SHOT_DRILL: {
        /* MN9Shell_Pl03W04Arm (SetBase on Ray): StateMove at MoveSpeed to GoalLocation (Ray-relative, or the ledge
           point), StateStop for StopTime, StateReturn to where it started; at a ledge StateWait sticks there and
           StartLedgeMoving pulls her up. offset: Ray-relative position, origin: the return point, vel: the goal. */
        s->swept = 0;
        /* leaving StateAttackShotW04* (hit, a dash, a cancelled pull): EndState destroys the arm */
        if (p->hurt_time > 0.0f || p->dashing || (s->pulse == 3 && p->attack.state != ATTACK_PULL)) {
            s->active = 0;
            p->shot_timer = RAY_SHOT_POSE;
            return;
        }
        const float cy = p->y, cz = p->z + HEIGHT * 0.5f;
        const float goal[2] = {s->retarget ? s->vel[0] - cy : s->vel[0], s->retarget ? s->vel[1] - cz : s->vel[1]};
        const float *to = s->pulse == 2 ? s->origin : goal;
        if (s->pulse == 0) s->pitch = atan2f(goal[1] - s->origin[1], fabsf(goal[0] - s->origin[0]));
        if (s->pulse == 0 || s->pulse == 2) {
            const float dy = to[0] - s->offset[0], dz = to[1] - s->offset[1], d = sqrtf(dy * dy + dz * dz);
            if (d > 0.0f) {
                /* MoveReturn compensates for reversed travel; StateStop/StateWait keep this orientation. */
                const float outward = s->pulse == 2 ? -1.0f : 1.0f;
                s->drill_outward[0] = dy * outward;
                s->drill_outward[1] = dz * outward;
            }
            const float step = RAY_DRILL_SPEED * dt;
            if (d > step) {
                s->offset[0] += dy / d * step;
                s->offset[1] += dz / d * step;
            } else if (s->pulse == 2) {
                s->active = 0;  /* back in the arm: Destroyed, then Pl03ShotReturn */
                p->shot_timer = RAY_SHOT_POSE;
                return;
            } else if (s->retarget) {
                s->pulse = 3;
                p->attack = (PlayerWeaponAttack){.state = ATTACK_PULL};
                p->ledge_y = s->vel[0];
                p->ledge_z = s->vel[1];
                add_event(p, PEV_SHOT_STICK, index, p->plane_x, s->vel[0], s->vel[1]);
                game_rumble_offer(&p->weapon_rumble, RUMBLE_LIGHT);
            } else {
                s->pulse = 1;
                s->tick = 0.0f;
            }
        }
        if (s->pulse == 1) {
            s->offset[0] = goal[0];
            s->offset[1] = goal[1];
            if ((s->tick += dt) >= RAY_DRILL_STOP) s->pulse = 2;
        }
        if (s->pulse == 3) {
            s->offset[0] = goal[0];
            s->offset[1] = goal[1];
        }
        s->pos[0] = p->plane_x;
        s->pos[1] = cy + s->offset[0];
        s->pos[2] = cz + s->offset[1];
        return;
    }
    case SHOT_BLAST: {
        s->swept = 0;
        if (s->ray) {
            if (s->ray == PLAYER_WEAPON_BRANDISH ? s->time > 0.0f : s->time >= RAY_BLAST_LIFE) s->active = 0;
            return;
        }
        const int pulse = (int)(s->time / 0.15f) + 1;
        if (pulse > s->pulse && pulse <= BLAST_PULSES) {
            s->pulse = pulse;
            reset_shot_hits(s);
        }
        if (s->time >= (BLAST_PULSES - 1) * 0.15f + 0.5f) s->active = 0;
        return;
    }
    case SHOT_PROPELLER: {
        s->swept = 0;
        if (s->retarget) {
            /* StateReturn: no damage; back to Beck in ReturnTime, swinging out towards the camera. */
            const float r = fminf(1.0f, (s->time - s->tick) / PROPELLER_RETURN);
            s->pos[1] = s->origin[0] + (p->y - s->origin[0]) * r;
            s->pos[2] = s->origin[1] + (p->z + HEIGHT * 0.5f + 100.0f - s->origin[1]) * r;
            s->pos[0] = p->plane_x - sinf(3.14159265f * r) * 1000.0f;
            if (r >= 1.0f) break_shot(p, index);
            return;
        }
        /* Every pulse (0.12 s, then 0.35 s apart) re-hits, resets the rise and reverses the horizontal acceleration. */
        if (s->time >= 0.12f + 0.35f * (float)s->pulse) {
            s->pulse++;
            reset_shot_hits(s);
            s->vel[1] = s->offset[1] = PROPELLER_RISE;
            s->offset[0] = -s->offset[0];
        }
        s->vel[0] = fmaxf(-20000.0f, fminf(20000.0f, s->vel[0] + s->offset[0] * dt));
        s->vel[1] += s->offset[1] * dt;
        if (s->time >= PROPELLER_HOLD) {
            s->pos[1] += s->vel[0] * dt;
            s->pos[2] += s->vel[1] * dt;
        }
        if (s->time >= s->life) propeller_return(s);
        return;
    }
    case SHOT_BIT:
    case SHOT_STICKY:
        if (s->stuck) {
            s->swept = 0;
            if (s->stuck < -1 && p->tick - s->boss_seen > 1) {
                if (s->kind == SHOT_STICKY) explode_sticky(p, index);
                else break_shot(p, index);
                return;
            }
            if (s->kind == SHOT_STICKY) {
                if (fabsf(s->pos[1] - p->y) > (s->powered ? BATTALION_RANGE_POWERED_H : BATTALION_RANGE) ||
                    fabsf(s->pos[2] - p->z) > (s->powered ? BATTALION_RANGE_POWERED_V : BATTALION_RANGE))
                    explode_sticky(p, index);
                return;
            }
            const float dy = s->pos[1] - p->y, dz = s->pos[2] - (p->z + HEIGHT * 0.5f);
            if (s->ray) {
                /* StateSticky: LifeTimeSticky runs on, RepeatDamage only while bDamageActive (BitDamageDistance) */
                if (s->tick >= PLAYER_DYNA_ACTIVE_TIME - 1e-4f || p->dead_time > 0.0f) {
                    break_shot(p, index);
                    return;
                }
                const int before = (int)(s->tick / DYNA_REPEAT + 1e-4f), first = s->tick == 0.0f;
                s->tick += dt;
                s->retarget = ((int)(s->tick / DYNA_REPEAT + 1e-4f) > before || first) &&
                              dy * dy + dz * dz < PLAYER_DYNA_RANGE * PLAYER_DYNA_RANGE;
                if (s->retarget) { s->pulse++; reset_shot_hits(s); }
                if (s->stuck == -1 && s->tick >= s->origin[0]) {
                    s->origin[0] += RAY_RIPPLE_REPEAT;
                    spawn_ripples(p, index);
                }
                return;
            }
            if ((s->stuck > 0 || s->stuck < -1) && p->dead_time <= 0.0f &&
                dy * dy + dz * dz < PLAYER_DYNA_RANGE * PLAYER_DYNA_RANGE) {
                if (s->tick >= PLAYER_DYNA_ACTIVE_TIME - 1e-4f) {
                    break_shot(p, index);
                    return;
                }
                const int before = (int)(s->tick / DYNA_REPEAT + 1e-4f);
                s->tick += dt;
                s->retarget = (int)(s->tick / DYNA_REPEAT + 1e-4f) > before;
                if (s->retarget) { s->pulse++; reset_shot_hits(s); }
            }
            return;
        }
        fly_shot(p, lv, index, dt);
        return;
    case SHOT_FREEZE:
    case SHOT_RICOCHET:
        fly_shot(p, lv, index, dt);
        return;
    case SHOT_RIPPLE:
        s->swept = 0;
        crawl_ripple(p, lv, index, dt);
        return;
    default:
        return;
    }
}

/* Straight (and, for the freeze bullet, falling) flight with the world reactions of each kind. */
static void fly_shot(Player *p, const Level *lv, int index, float dt) {
    Shot *s = &p->shots[index];
    const CollisionGrid *g = &p->grid;
    {
        s->life -= dt;
        if (s->kind == SHOT_FREEZE && s->time > CRYO_FALL_START) s->vel[1] += FALL_GRAVITY * dt;
        if (s->kind == SHOT_RICOCHET &&
            (s->life <= 0.0f || fabsf(s->pos[1] - p->y) > (p->range_extend ? 2800.0f : 1600.0f) ||
             fabsf(s->pos[2] - p->z) > (p->range_extend ? 2000.0f : 1000.0f))) {
            break_shot(p, index);
            return;
        }
        if (s->kind == SHOT_RICOCHET) {
            fly_ricochet(p, lv, index, dt);
            return;
        }
        const float ty = s->pos[1] + s->vel[0] * dt, tz = s->pos[2] + s->vel[1] * dt;
        const int through = s->powered && !s->ray && (s->kind == SHOT_FREEZE || s->kind == SHOT_BIT);
        const int cryo = player_shot_is_ray_cryo(s);
        s->cryo_swept = cryo && (ty != s->pos[1] || tz != s->pos[2]);
        const float side = through || s->vel[0] == 0.0f ? ty :
            ray_side_mode(g, lv, s->pos[2], s->pos[1], ty, cryo ? RAY_CRYO : RAY_SHOT);
        const float floor = !through && s->vel[1] < 0.0f ? ray_down_mode(g, lv, ty, s->pos[2], tz, 1, 0, cryo) : NO_GROUND;
        const float roof = !through && s->vel[1] > 0.0f ? ray_up_mode(g, lv, ty, s->pos[2], tz, 0, cryo) : NO_CEILING;
        const float side_t = (side - ty) * (s->vel[0] < 0.0f ? -1.0f : 1.0f) < 0.0f ?
            (side - s->pos[1]) / (ty - s->pos[1]) : 1.0f;
        const float vertical_t = HIT_GROUND(floor) ? (floor - s->pos[2]) / (tz - s->pos[2]) :
            HIT_CEILING(roof) ? (roof - s->pos[2]) / (tz - s->pos[2]) : 1.0f;
        const int wall = side_t < 1.0f && side_t <= vertical_t;
        if (wall || HIT_GROUND(floor) || HIT_CEILING(roof)) {
            if (wall) {
                s->pos[2] += (tz - s->pos[2]) * side_t;
                s->pos[1] = s->kind == SHOT_FREEZE && !s->ray ? side :
                    side - (s->vel[0] < 0.0f ? -1.0f : 1.0f);
            } else {
                s->pos[1] += (ty - s->pos[1]) * vertical_t;
                const int stopping = s->kind == SHOT_FREEZE && !s->ray;
                s->pos[2] = HIT_GROUND(floor) ? floor + !stopping : roof - !stopping;
            }
            if (s->kind == SHOT_FREEZE && s->ray) {
                ray_freeze_bound(s, wall ? 0.0f : HIT_GROUND(floor) ? 1.0f : -1.0f, 1);
                s->swept = SHOT_SWEEP_WORLD;
            } else if (s->kind == SHOT_STICKY) {
                s->stuck = -1;
                s->vel[0] = s->vel[1] = 0;
                add_event(p, PEV_SHOT_STICK, index, s->pos[0], s->pos[1], s->pos[2]);
            } else if (s->kind == SHOT_BIT && s->ray) {
                /* GetSticky: StateWallSticky; offset keeps the surface normal for the ElecBalls */
                s->offset[0] = wall ? (s->vel[0] < 0.0f ? 1.0f : -1.0f) : 0.0f;
                s->offset[1] = wall ? 0.0f : HIT_GROUND(floor) ? 1.0f : -1.0f;
                s->stuck = -1;
                s->vel[0] = s->vel[1] = 0;
                s->tick = s->origin[0] = 0.0f;
                add_event(p, PEV_SHOT_STICK, index, s->pos[0], s->pos[1], s->pos[2]);
                shot_attachment_rumble(p, s);
            } else if (s->kind == SHOT_BIT) {
                break_shot(p, index);
            } else {
                s->active = 0;
                if (s->kind == SHOT_FREEZE) s->swept = SHOT_SWEEP_WORLD;
                add_event(p, PEV_SHOT_HIT, index, s->pos[0], s->pos[1], s->pos[2]);
            }
            return;
        }
        s->pos[1] = ty;
        s->pos[2] = tz;
        s->dir = s->vel[0] < 0.0f ? -1 : 1;
        if (s->life <= 0.0f && s->kind != SHOT_RICOCHET) {
            if (s->kind == SHOT_STICKY) explode_sticky(p, index);
            else break_shot(p, index);
        }
    }
}

static void update_shots(Player *p, const Level *lv, float dt) {
    p->shot_timer += dt;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        Shot *s = &p->shots[i];
        s->swept = 0;
        if (!s->active) continue;
        if (s->kind != SHOT_BUSTER) {
            update_special_shot(p, lv, i, dt);
            continue;
        }
        s->previous_y = s->pos[1];
        s->previous_z = s->pos[2];
        s->swept = !s->refracted;
        s->speed = fminf(s->speed + (s->accel > 0.0f ? s->accel : SHOT_ACCEL) * dt,
                         s->max_speed > 0.0f ? s->max_speed : SHOT_MAX_SPEED);
        s->life -= dt;
        const float dir = (float)s->dir, step = s->speed * dt;
        const float target = s->pos[1] + dir * cosf(s->pitch) * step, target_z = s->pos[2] + sinf(s->pitch) * step;
        const int no_world = s->powered || (s->ray && s->refracted);
        const float hit = no_world ? target : ray_side(&p->grid, lv, s->pos[2], s->pos[1], target);
        const float floor = !no_world && s->pitch < 0.0f ? ray_down(&p->grid, lv, target, s->pos[2], target_z) : NO_GROUND;
        const float side_t = (hit - target) * dir < 0 ? (hit - s->pos[1]) / (target - s->pos[1]) : 1.0f;
        const float floor_t = HIT_GROUND(floor) ? (floor - s->pos[2]) / (target_z - s->pos[2]) : 1.0f;
        if (side_t < 1.0f && side_t <= floor_t) {
            s->pos[2] += (target_z - s->pos[2]) * side_t;
            s->pos[1] = hit;
            add_event(p, PEV_SHOT_HIT, i, s->pos[0], hit, s->pos[2]);
            if (s->swept) s->swept = SHOT_SWEEP_WORLD;
            s->active = 0;
        } else if (HIT_GROUND(floor)) {
            s->pos[1] += (target - s->pos[1]) * floor_t;
            s->pos[2] = floor;
            add_event(p, PEV_SHOT_HIT, i, s->pos[0], s->pos[1], floor);
            if (s->swept) s->swept = SHOT_SWEEP_WORLD;
            s->active = 0;
        } else if (s->life <= 0.0f) {
            s->pos[1] = target;
            s->pos[2] = target_z;
            add_event(p, PEV_SHOT_VANISH, i, s->pos[0], s->pos[1], s->pos[2]);
            s->active = 0;
        } else {
            s->pos[1] = target;
            s->pos[2] = target_z;
        }
    }
}

static void grab_ladder(Player *p, const Level *lv, int ladder) {
    const float *b = lv->ladders[ladder];
    p->ladder = ladder;
    p->y = (b[0] + b[2]) * 0.5f;
    p->vy = p->vz = 0;
    p->dashing = p->dash_jump = p->crouch = 0;
    p->shift = SHIFT_NONE;
    p->grounded = 0;
    p->swoop = SWOOP_NONE;
    set_anim(p, A_LADDER);
}

int player_force_ladder(Player *p) {
    if (p->ladder >= 0) return 1;
    if (!p->level) return 0;
    const int ladder = find_ladder(p->level, p->y, p->z, p->z + HEIGHT);
    if (ladder < 0) return 0;
    grab_ladder(p, p->level, ladder);
    return 1;
}

/* Climbing: no gravity, the ladder volume bounds the movement; stepping off at the top or onto floor below. */
static void end_search(Player *p);

static void update_ladder(Player *p, const Level *lv, const PlayerInput *in, float dt) {
    const float *b = lv->ladders[p->ladder];
    if (p->search && fabsf(in->climb) > 0.3f) {
        end_search(p);
        p->search_return = 0;
        p->aviator_arm_roll = 0;
        p->shot_timer = RAY_SHOT_POSE + 0.1f;
    }
    const int shot_lock = p->character == PLAYER_RAY && p->shot_timer < 0.10f &&
        (p->weapon == PLAYER_WEAPON_CRYO || p->weapon == PLAYER_WEAPON_DYNA || p->weapon == PLAYER_WEAPON_BATTALION);
    p->vz = !shot_lock && fabsf(in->climb) > 0.3f ? LADDER_SPEED * (in->climb > 0 ? 1.0f : -1.0f) : 0.0f;
    if (p->forced_ladder) {
        /* ActiveChangeState / EndClimbLadder / NotifyLanded ignore the ladder's exits; DoLadderHang stops at its
           bottom, the floor and ceilings still block. */
        float next = p->z + p->vz * dt;
        if (p->vz > 0.0f) {
            const float roof = ceiling(&p->grid, lv, p->y, p->z + HEIGHT, next + HEIGHT);
            if (HIT_CEILING(roof)) next = roof - HEIGHT - 0.1f;
            next = fminf(next, fmaxf(p->z, b[3] - HEIGHT * 0.5f));
        } else if (p->vz < 0.0f) {
            const float ground = ray_down(&p->grid, lv, p->y, p->z + STEP_UP * 0.5f, next - 1.0f);
            next = fmaxf(fmaxf(next, b[1]), HIT_GROUND(ground) ? ground : next);
            next = fminf(next, p->z);
        }
        p->z = next;
        return;
    }
    if (in->jump_pressed || (fabsf(in->move) > 0.5f && fabsf(in->climb) < 0.3f && p->z < b[1] + 8.0f)) {
        p->ladder = -1;
        p->ladder_cooldown = LADDER_REGRAB;
        p->vz = 0;
        if (in->jump_pressed) jump_off(p, lv, in);
        return;
    }
    const float next = p->z + p->vz * dt;
    if (p->vz > 0.0f) {
        const float roof = ceiling(&p->grid, lv, p->y, p->z + HEIGHT, next + HEIGHT);
        if (HIT_CEILING(roof)) {
            p->z = roof - HEIGHT - 0.1f;
            p->vz = 0.0f;
            return;
        }
    }
    if (p->vz > 0) {
        /* MN9LadderVolume.GetPlatformZ: the first surface tracing down the volume's centre from its top;
           IsEnableLadderTopClimb once the head passes it, StartLadderTopClimb stands Beck on it. */
        float platform = ray_down(&p->grid, lv, 0.5f * (b[0] + b[2]), b[3], b[1]);
        if (!HIT_GROUND(platform) || platform < b[1] + HEIGHT) platform = b[3];
        if (next + HEIGHT >= platform || next + HEIGHT * 0.5f >= b[3]) {
            const float ground = platform < b[3] ? platform : ray_down(&p->grid, lv, p->y, b[3] + STEP_UP, b[3] - HEIGHT);
            if (HIT_GROUND(ground) && !HIT_CEILING(ceiling(&p->grid, lv, p->y, ground + 1.0f, ground + HEIGHT))) {
                p->z = ground;
                p->grounded = 1;
                p->ladder = -1;
                p->ladder_cooldown = LADDER_REGRAB;
                p->vz = 0;
                set_anim(p, A_LADDER_UP_END);
                return;
            }
            if (next + HEIGHT * 0.5f >= b[3]) {
                p->z = fminf(next, b[3] - HEIGHT * 0.5f);
                return;
            }
        }
    }
    if (p->vz < 0) {
        const float ground = ray_down(&p->grid, lv, p->y, p->z + STEP_UP * 0.5f, next - 1.0f);
        if (HIT_GROUND(ground)) {
            p->z = ground;
            p->grounded = 1;
            p->ladder = -1;
            p->ladder_cooldown = LADDER_REGRAB;
            p->vz = 0;
            return;
        }
        if (next + HEIGHT < b[1]) {
            p->ladder = -1;
            p->ladder_cooldown = LADDER_REGRAB;
        }
    }
    p->z = next;
}

/* BackJumpShotNum (0 = IsEnableBackJump false) and GetShellAim's back jump pitch. */
static int back_jump_shots(int weapon) {
    switch (weapon) {
    case PLAYER_WEAPON_BUSTER: return BACK_SHOT_COUNT;
    case PLAYER_WEAPON_CRYO: return 2;
    case PLAYER_WEAPON_DYNA:
    case PLAYER_WEAPON_BATTALION:
    case PLAYER_WEAPON_COUNTERSHADE: return 1;
    default: return 0;
    }
}

static float back_jump_pitch(int weapon) {
    return weapon == PLAYER_WEAPON_BUSTER ? BACK_SHOT_PITCH : weapon == PLAYER_WEAPON_DYNA ? 0.0f :
           -8192.0f / 65536.0f * 6.2831853f;
}

static int shift_shot_count(const Player *p) {
    return p->character == PLAYER_BECK ? back_jump_shots(p->weapon) :
           p->character == PLAYER_RAY ? RAY_BACK_SHOTS[p->weapon] : 0;
}

static int pyro_level(float charge) {
    int level = 0;
    while (level < 5 && charge >= PYRO_LEVEL_TIME[level + 1]) level++;
    return level;
}

/* MN9Spw01Pawn UpdateCharge / CheckAttack: hold to charge, release to blast; level 5 overheats. Charging pauses (keeps
   its level) while attacks are disabled (dash, swoop, ledge climb...). */
static void update_pyro(Player *p, const PlayerInput *in, int can_attack, float dt) {
    PlayerWeaponAttack *a = &p->attack;
    float *energy = &p->weapon_energy[PLAYER_WEAPON_PYRO];
    const int powered = weapon_powered(p);
    if (a->state == ATTACK_BLAST || a->state == ATTACK_OVERHEAT) {
        a->time += dt;
        if (a->state == ATTACK_BLAST && a->time >= PYRO_BLAST_TIME) {
            if (a->level == 5) {
                a->state = ATTACK_OVERHEAT;  /* SetBlastLimitOver: BlastLimitOverTime */
                a->time = 0;
                add_event(p, PEV_OVERHEAT, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
            } else memset(a, 0, sizeof(*a));
        } else if (a->state == ATTACK_OVERHEAT && a->time >= PYRO_OVERHEAT_TIME) memset(a, 0, sizeof(*a));
        return;
    }
    if (!can_attack) return;
    const int level = pyro_level(a->charge);
    const float cost = PYRO_ENERGY[level < 1 ? 1 : level] * (powered ? 0.5f : 1.0f);
    if (in->shoot_held && !in->shoot_pressed && *energy >= cost) {
        if (powered && a->charge < 0.5f) a->charge = 0.5f;
        a->charge = fminf(PYRO_LEVEL_TIME[5], a->charge + dt * (powered ? 2.0f : 1.0f));
        a->state = ATTACK_CHARGE;
        const int now = pyro_level(a->charge);
        if (now > a->level) {
            a->level = now;
            add_event(p, PEV_CHARGE_LEVEL, now, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        }
        return;
    }
    if (!in->shoot_held && a->level > 0 && *energy >= cost) {
        /* ProjectileFire(Level): energy at release; StartBlast stops Beck in the air. */
        spend_weapon_energy(p, energy, cost);
        const int blast_level = a->level;
        memset(a, 0, sizeof(*a));
        a->state = ATTACK_BLAST;
        a->level = blast_level;
        a->powered = powered;
        add_event(p, PEV_BLAST, blast_level, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        game_rumble_offer(&p->weapon_rumble, blast_level >= 4 ? RUMBLE_HEAVY :
                          blast_level >= 2 ? RUMBLE_THUD : RUMBLE_HIT);
        return;
    }
    memset(a, 0, sizeof(*a));
}

/* MN9Spw06Pawn: hold to hover under the propeller, release to throw it; a press while it flies recalls it. */
static void update_aviator(Player *p, const Level *lv, const PlayerInput *in, int can_attack, float dt) {
    PlayerWeaponAttack *a = &p->attack;
    float *energy = &p->weapon_energy[PLAYER_WEAPON_AVIATOR];
    const int powered = weapon_powered(p);
    int propeller = -1;
    count_shots(p, SHOT_PROPELLER, &propeller);
    if (a->state == ATTACK_HOVER) {
        if (!can_attack || p->ladder >= 0) {
            memset(a, 0, sizeof(*a));
            return;
        }
        const float before = a->time;
        a->time += dt;
        a->powered = powered;
        /* PropellerConsumeSpeed 6 / s after PropellerMinTime (0 powered) */
        const float drain = fmaxf(0.0f, a->time - 0.2f) - fmaxf(0.0f, before - 0.2f);
        spend_weapon_energy(p, energy, drain * (powered ? 0.0f : 6.0f));
        a->hit_time += dt;
        if (a->hit_time >= 0.5f) {
            a->hit_time = 0;
            reset_attack_hits(a);
        }
        if (*energy <= 0.0f) {
            memset(a, 0, sizeof(*a));
            return;
        }
        if (!in->shoot_held) {
            memset(a, 0, sizeof(*a));
            float at[2];
            shot_origin(p, lv, 0.0f, 1.0f, at);
            const int i = spawn_shot(p, SHOT_PROPELLER, at[0], at[1], 0.0f, PROPELLER_SPEED, PROPELLER_TIME);
            if (i >= 0) {
                p->shots[i].extent[0] = p->shots[i].extent[1] = 96.0f;
                p->shots[i].offset[0] = PROPELLER_ACCEL * (float)p->facing;
                p->shot_timer = 0.0f;
            }
        }
        return;
    }
    if (!can_attack) return;
    if (in->shoot_pressed && propeller >= 0) {
        if (!p->shots[propeller].retarget) propeller_return(&p->shots[propeller]);
        return;
    }
    if (p->ladder >= 0) {
        if (in->shoot_pressed) form_fire(p, lv, 0.0f);
        return;
    }
    const float cost = powered ? 1.0f : 3.0f;
    if (in->shoot_held && propeller < 0 && *energy >= cost && p->hang == HANG_NONE) {
        spend_weapon_energy(p, energy, cost);
        memset(a, 0, sizeof(*a));
        a->state = ATTACK_HOVER;
        a->powered = powered;
        p->aviator_speed = 0.0f;
        add_event(p, PEV_HOVER, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
    }
}

static void update_aviator_wheels(Player *p, float dt) {
    if (p->character == PLAYER_RAY && p->weapon == PLAYER_WEAPON_AVIATOR) {
        if (p->search_return && p->shot_timer - RAY_SHOT_POSE + dt >= 0.1f) p->search_return = 0;
        if (p->search || p->search_return)
            p->aviator_arm_roll = fmodf(p->aviator_arm_roll - 200.0f * 0.017453293f * dt, 6.2831853f);
        else p->aviator_arm_roll = 0.0f;
        return;
    }
    if (p->character != PLAYER_BECK || p->weapon != PLAYER_WEAPON_AVIATOR) {
        p->aviator_speed = p->aviator_arm_roll = p->aviator_head_roll = 0.0f;
        return;
    }
    const int holding = p->attack.state == ATTACK_HOVER;
    const float speed = p->aviator_speed, accel = holding ? 400.0f : -400.0f;
    const float ramp = fminf(dt, (holding ? 1000.0f - speed : speed) / 400.0f);
    const float next = speed + accel * ramp;
    p->aviator_speed = next;
    const float roll = ((speed + next) * 0.5f * ramp + next * (dt - ramp)) * 0.017453293f;
    p->aviator_head_roll = fmodf(p->aviator_head_roll + roll, 6.2831853f);
    p->aviator_arm_roll = holding ? fmodf(p->aviator_arm_roll + roll, 6.2831853f) : 0.0f;
}

/* MN9Spw07Pawn: a tap slashes; holding charges for ChargeTimeMax, the release spins (or, falling with Down held,
   dives in the fall slash). */
static void update_brandish(Player *p, const PlayerInput *in, int can_attack, float dt) {
    PlayerWeaponAttack *a = &p->attack;
    float *energy = &p->weapon_energy[PLAYER_WEAPON_BRANDISH];
    const int powered = weapon_powered(p);
    const float cost = powered ? 10.0f : 20.0f;
    switch (a->state) {
    case ATTACK_SPIN: {
        a->time += dt;
        const int combo = (int)(a->time / SPIN_COMBO);
        if (combo > a->pulse && combo <= 5) {  /* ComboIncrementTimer stops after combo 5 */
            a->pulse = combo;
            reset_attack_hits(a);
        }
        if (a->time >= SPIN_TIME) {
            const int grounded = p->grounded;
            memset(a, 0, sizeof(*a));
            if (grounded) {
                a->state = ATTACK_DIZZY;
                a->powered = powered;
            }
        }
        return;
    }
    case ATTACK_DIZZY:
    case ATTACK_FALL_LAND:
        a->time += dt;
        if (a->time >= 1.0f) memset(a, 0, sizeof(*a));  /* RigidTime 1 */
        return;
    case ATTACK_FALL_HERALD:
        a->time += dt;
        if (a->time >= 0.1f) {
            /* StartFallSlash: energy now, -SwoopSpeed down with double gravity. */
            spend_weapon_energy(p, energy, cost);
            a->state = ATTACK_FALL;
            a->time = 0;
            a->powered = powered;
            reset_attack_hits(a);
            p->vz = -SWOOP_SPEED;
            add_event(p, PEV_FALL_SLASH, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        }
        return;
    case ATTACK_FALL:
        return;
    case ATTACK_SLASH:
        a->time += dt;
        if (a->time >= 0.5f) a->state = 0;
        break;
    default:
        break;
    }
    if (!can_attack) return;
    if (in->shoot_pressed) {
        memset(a, 0, sizeof(*a));
        a->state = ATTACK_SLASH;
        a->powered = powered;
        add_event(p, PEV_SLASH, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        return;
    }
    /* The slash shell holds the only ammo for its 0.1 s: the charge restarts until it is gone. */
    const int ammo = !(a->state == ATTACK_SLASH && a->time < 0.1f);
    if (in->shoot_held && *energy >= cost) {
        if (!ammo) a->charge = 0;
        else if (!a->level && (a->charge += dt) >= SLASH_CHARGE) {
            a->charge = SLASH_CHARGE;
            a->level = 1;
            a->state = 0;  /* ChargeAction cancels the slash pose */
            add_event(p, PEV_CHARGE_LEVEL, 1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        }
        return;
    }
    if (!in->shoot_held && a->level && *energy >= cost) {
        const int air_down = !p->grounded && in->climb < -0.5f && p->ladder < 0 && p->hang == HANG_NONE;
        memset(a, 0, sizeof(*a));
        a->powered = powered;
        if (air_down) {
            a->state = ATTACK_FALL_HERALD;  /* ReadyFallSlash: velocity 0, gravity 0 */
            p->vy = p->vz = 0;
        } else {
            spend_weapon_energy(p, energy, cost);
            a->state = ATTACK_SPIN;
            p->ladder = -1;
            add_event(p, PEV_SPIN, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        }
        return;
    }
    a->charge = 0;
    a->level = 0;
}

/* MN9Spw05Pawn: holding past EnableReleaseExplosionTime lets the release detonate the bullet. */
static void update_battalion(Player *p, const PlayerInput *in, float dt) {
    int sticky = -1;
    count_shots(p, SHOT_STICKY, &sticky);
    if (sticky < 0) {
        p->attack.charge = 0;
        p->attack.level = 0;
        return;
    }
    if (in->shoot_held) {
        p->attack.charge += dt;
        if (p->attack.charge >= BATTALION_RELEASE) p->attack.level = 1;
    } else if (p->attack.level) explode_sticky(p, sticky);
    if (!in->shoot_held) p->attack.charge = 0;
}

/* MN9PlayerPawn WinkSeqNoTbl / WinkSeqTimeTbl: EPTN_Eye7, EPTN_Close, EPTN_Eye7, then back (ends of the steps). */
static const float WINK_STEPS[3] = {0.04f, 0.10f, 0.14f};
static const int WINK_EYES[3] = {7, 1, 7};

static int wink_rand(Player *p, uint32_t n) {
    p->wink_seed = p->wink_seed * 1664525u + 1013904223u;
    return (int)((p->wink_seed >> 16) % n);
}

/* CheckMoribund, then the wink: StartWait -> InitWink sets WinkTimer to Rand(4) + 4 s; WinkTimer winks once, or twice
   one time in eight (EndWink replays PlayWink 0.1 s later), then rearms. EndWait / StartMoribund / EndMoribund call
   ResetWink, which clears the timers until the next wait (wink_wait -2). */
static void update_wink(Player *p, float dt) {
    const int moribund = p->moribund ? p->health < MORIBUND_END : p->health <= MORIBUND_START;
    if (moribund != p->moribund) {
        p->moribund = moribund;
        if (!moribund) add_event(p, PEV_RECOVER, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        p->wink_wait = -2;
        p->wink_t = -1;
    }
    const int waiting = p->grounded && (p->anim_state == A_STAY || p->anim_state == A_STAY_DYING) &&
                        p->dead_time <= 0 && p->hurt_time <= 0 && p->frozen <= 0;
    if (!waiting) {
        p->wink_wait = p->wink_t = -1;
        p->wink_left = 0;
        return;
    }
    if (p->wink_t >= 0) {
        p->wink_t += dt;
        if (p->wink_t < WINK_STEPS[2]) return;
        p->wink_t = -1;
        p->wink_wait = --p->wink_left > 0 ? 0.1f : (float)(wink_rand(p, 4) + 4);
        return;
    }
    if (p->wink_wait <= -1.5f) return;
    if (p->wink_wait < 0) {
        p->wink_wait = (float)(wink_rand(p, 4) + 4);
        p->wink_left = 0;
        return;
    }
    p->wink_wait -= dt;
    if (p->wink_wait > 0) return;
    if (p->wink_left <= 0) p->wink_left = wink_rand(p, 8) == 0 ? 2 : 1;
    p->wink_t = 0;
}

int player_eye_pattern(const Player *p) {
    /* StartDamage / StartFreeze close the eyes until EndDamage / EndFreeze. */
    if (p->hurt_time > 0 || p->frozen > 0) return 1;
    if (p->wink_t >= 0) {
        int step = 0;
        while (step < 2 && p->wink_t >= WINK_STEPS[step]) step++;
        /* WinkSeqTimer: bMoribund turns EPTN_Eye7 / EPTN_Normal into EPTN_Eye6. */
        return WINK_EYES[step] == 7 && p->moribund ? 6 : WINK_EYES[step];
    }
    return p->moribund ? 6 : 0;
}

/* M_Muff1 stays fixed to M_Spine2. Approximate the cooked constraints with a pitch spring per moving joint:
   Brandish has three (50/30/30 degrees); Ray's PL03_Body_Physics has two (30/30). */
static void update_scarf(Player *p, float dt) {
    static const float LIMIT[3] = {0.8726646f, 0.5235988f, 0.5235988f};
    const int ray = p->character == PLAYER_RAY;
    if (!ray && p->weapon != PLAYER_WEAPON_BRANDISH) {
        p->scarf_ready = 0;
        return;
    }
    const float drag = 0.0025f, forward = p->vy * (float)p->facing;
    /* droop from the bind direction (-Y, behind) towards -Z */
    const float droop = atan2f(1.0f + drag * p->vz, drag * forward);
    const float flutter = 0.1f * fminf(1.5f, drag * sqrtf(forward * forward + p->vz * p->vz));
    const int steps = dt > 0.0f ? (int)ceilf(dt * 120.0f) : 0;
    const float h = steps ? dt / (float)steps : 0.0f;
    for (int s = 0; s < steps || (!p->scarf_ready && s == 0); s++) {
        p->scarf_time += h;
        float base = 0.0f;
        for (int k = 0; k < (ray ? 2 : 3); k++) {
            const float limit = LIMIT[ray ? k + 1 : k];
            float target = fmaxf(-limit, fminf(limit, droop - base));
            target += flutter * sinf(p->scarf_time * (11.0f + 3.0f * (float)k) + 1.7f * (float)k);
            target = fmaxf(-limit, fminf(limit, target));
            if (!p->scarf_ready) {
                p->scarf[k] = target;
                p->scarf_rate[k] = 0.0f;
            } else {
                p->scarf_rate[k] += (60.0f * (target - p->scarf[k]) - 7.0f * p->scarf_rate[k]) * h;
                p->scarf[k] += p->scarf_rate[k] * h;
                if (fabsf(p->scarf[k]) > limit) {
                    p->scarf[k] = copysignf(limit, p->scarf[k]);
                    p->scarf_rate[k] = 0.0f;
                }
            }
            base += p->scarf[k];
        }
        p->scarf_ready = 1;
    }
}

/* MN9Pl02Pawn.StartBarrier (CheckBarrier: the Action Shift key's trigger) costs the shell's EnergyAmount; ContinueBarrier
   drains EnergyConsumeSpeed once BarrierMinTime is over and ends it when the key is up or the energy is gone.
   pl02_barrier 10 + 6/s, Pl02_barrier2 (Power Xel) 5 + 3/s. */
static void update_call_barrier(Player *p, const PlayerInput *in, int locked, float dt) {
    const int pressed = in->shift_held && !p->barrier_key;
    p->barrier_key = in->shift_held;
    float *energy = &p->weapon_energy[PLAYER_WEAPON_BUSTER];
    const int powered = weapon_powered(p);
    if (!p->barrier) {
        const float cost = powered ? 5.0f : 10.0f;
        if (pressed && !locked && !p->demo && *energy >= cost) {
            spend_weapon_energy(p, energy, cost);
            p->barrier = 1;
            p->barrier_time = 0;
            add_event(p, PEV_BARRIER, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        }
        return;
    }
    p->barrier_time += dt;
    if (p->barrier_time < CALL_BARRIER_MIN) return;
    spend_weapon_energy(p, energy, (powered ? 3.0f : 6.0f) * dt);
    if (!in->shift_held || *energy <= 0.0f || p->demo) {
        p->barrier = 0;
        add_event(p, PEV_BARRIER_END, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
    }
}

/* StateAttackW00Scratch waits 0.2 s + 0.3 s before Pl03SlashReturn, with an extra hold while airborne. */
static float claw_return_start(const PlayerWeaponAttack *a) {
    return claw_herald(a) + 0.5f + a->hit_time;
}

/* MN9Shell_Pl03Scratch.PostBeginPlay: a FastTrace 120 to either side, up, down or diagonally down from the scratch
   that hits the world blasts it there (so a scratch on the ground always does). */
static void ray_claw_blast(Player *p, const Level *lv) {
    if (p->weapon != PLAYER_WEAPON_PYRO) return;
    const CollisionGrid *g = &p->grid;
    const float r = p->attack.level == 2 ? 240.0f : 120.0f, d = 120.0f;
    const float y = p->y + r * (float)p->facing, z = p->z + HEIGHT * 0.5f + 40.0f;
    const int near = ray_side(g, lv, z, y, y + d) != y + d || ray_side(g, lv, z, y, y - d) != y - d ||
                     HIT_CEILING(ray_up(g, lv, y, z, z + d)) || HIT_GROUND(ray_down(g, lv, y, z, z - d)) ||
                     !line_clear(g, lv, y, z, y + d, z - d) || !line_clear(g, lv, y, z, y - d, z - d);
    if (near) player_attack_struck(p, y, z);
}

static void update_ray_claw(Player *p, const Level *lv, const PlayerInput *in, int can_attack, float dt) {
    PlayerWeaponAttack *a = &p->attack;
    p->claw_buffer = in->shoot_pressed ? RAY_CLAW_WAIT : fmaxf(0.0f, p->claw_buffer - dt);
    p->claw_wait = fmaxf(0.0f, p->claw_wait - dt);
    if (a->state == ATTACK_CLAW) {
        const float before = a->time, start = claw_herald(a);
        a->time += dt;
        if (before < start && a->time >= start) {
            add_event(p, PEV_CLAW, a->level, p->plane_x, p->y, p->z);
            ray_claw_blast(p, lv);
        }
        if (before < start + 0.2f && a->time >= start + 0.2f && !p->grounded && p->ladder < 0 && p->hang == HANG_NONE)
            a->hit_time = 0.3f;
        if (p->grounded) a->hit_time = fminf(a->hit_time, fmaxf(0.0f, a->time - start - 0.2f));
        if (a->time >= claw_return_start(a) + 0.1f) memset(a, 0, sizeof(*a));
    }
    if (!can_attack || p->claw_buffer <= 0.0f || p->claw_wait > 0.0f || (a->state == ATTACK_CLAW && a->level >= 2))
        return;
    const int standing = p->grounded && fabsf(p->vy) <= 1.0f && p->ladder < 0 && p->hang == HANG_NONE;
    const int level = a->state == ATTACK_CLAW && standing ? a->level + 1 : 0;
    memset(a, 0, sizeof(*a));
    a->state = ATTACK_CLAW;
    a->level = level;
    a->powered = weapon_powered(p);
    p->claw_buffer = 0;
    p->claw_wait = RAY_CLAW_WAIT;
    if (level < 2) {
        add_event(p, PEV_CLAW, level, p->plane_x, p->y, p->z);
        ray_claw_blast(p, lv);
    }
}

/* MN9Pl03Pawn.StartFire: CheckStartFire (AmmoCount left, WeaponEnergy >= the shell's EnergyAmount), then
   StateAttackShot creates GetBulletShell at GetShellStartLocation; the shell's Destroyed gives the ammo back. */
static int ray_fire(Player *p, const Level *lv, float pitch) {
    const int w = p->weapon, powered = weapon_powered(p);
    int kind, active = 0;
    float cost, speed, life;
    switch (w) {
    case PLAYER_WEAPON_CRYO:  /* Shell_Pl03W02FreezeBullet (PowerUp: EnergyAmount 2) */
        kind = SHOT_FREEZE, cost = powered ? 2.0f : 5.0f, speed = RAY_FREEZE_SPEED, life = RAY_FREEZE_LIFE;
        break;
    case PLAYER_WEAPON_BATTALION:  /* Shell_Pl03W05Bullet: the buster's flight (PowerUp: EnergyAmount 1) */
        kind = SHOT_BUSTER, cost = powered ? 1.0f : 2.0f, speed = SHOT_SPEED, life = SHOT_LIFE;
        break;
    case PLAYER_WEAPON_DYNA:  /* Shell_Pl03W03ElecBullet: Spw03's bit flight (PowerUp: EnergyAmount 7) */
        kind = SHOT_BIT, cost = powered ? 7.0f : 15.0f, speed = DYNA_SPEED, life = DYNA_LIFE;
        break;
    default:
        return -1;
    }
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) active += p->shots[i].active && p->shots[i].ray == w && p->shots[i].kind == kind;
    if (active >= RAY_AMMO[w] || p->weapon_energy[w] < cost) return -1;
    if (w == PLAYER_WEAPON_DYNA)  /* PostBeginPlay destroys every other MN9Shell_Pl03W03ElecBullet */
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
            if (p->shots[i].active && p->shots[i].ray == w && p->shots[i].kind == SHOT_BIT) break_shot(p, i);
    float at[2];
    shot_origin(p, lv, pitch, 1.0f, at);
    const int i = spawn_shot(p, kind, at[0], at[1], pitch, speed, life);
    if (i < 0) return -1;
    Shot *s = &p->shots[i];
    s->ray = w;
    s->muzzle_left = (p->facing > 0) ^ (p->ladder >= 0);
    /* The projectile's start is independent of the mesh-attached muzzle flash. */
    p->muzzle[0] = lv->plane_x;
    p->muzzle[1] = at[0];
    p->muzzle[2] = at[1];
    if (kind == SHOT_BUSTER) {
        s->accel = SHOT_ACCEL;
        s->max_speed = SHOT_MAX_SPEED;
        s->damage = powered ? 18 : 12;
        if (pitch == 0.0f && !p->gatling_rumble_played) {
            p->gatling_rumble_played = 1;
            game_rumble_offer(&p->weapon_rumble, RUMBLE_TICK);
        }
    }
    spend_weapon_energy(p, &p->weapon_energy[w], cost);
    p->shot_timer = 0.0f;
    return i;
}

/* CheckAttackW02 / W05: a press, or W05's held attack whenever AttackWaitTimer (0.12 s) is not running; never with
   Action Shift held on the ground (the back jump), and on a ladder the stick turns Ray first. Returns 1 to fire. */
static int update_ray_weapon(Player *p, const PlayerInput *in, int can_attack, float dt) {
    p->claw_wait = fmaxf(0.0f, p->claw_wait - dt);
    float *energy = &p->weapon_energy[p->weapon];
    if (p->weapon == PLAYER_WEAPON_COUNTERSHADE) {
        /* CheckAttackW08 enters StateAttackW08Stealth for GetW08StealthConsumeEnergy; UpdateChargeW08 drains
           GetW08StealthConsumeSpeed per second after StealthMinTime and ends it on release or at 0 energy. */
        const int powered = weapon_powered(p);
        const float cost = powered ? 10.0f : 20.0f;
        if (!in->shoot_held || p->demo || *energy <= 0.0f) {
            p->stealth_saved = 0;
            end_stealth(p);
        } else if (p->stealth) {
            p->stealth_time += dt;
            if (p->stealth_time >= RAY_STEALTH_MIN) spend_weapon_energy(p, energy, (powered ? 5.0f : 10.0f) * dt);
            if (*energy <= 0.0f) end_stealth(p);
        } else if (can_attack && (p->stealth_saved || *energy >= cost)) {
            const int start = p->stealth_saved ? STEALTH_RESUME : STEALTH_FRESH;
            if (start == STEALTH_FRESH) {
                spend_weapon_energy(p, energy, cost);
                game_rumble_offer(&p->weapon_rumble, RUMBLE_TICK);
            }
            p->stealth = 1;
            p->stealth_saved = 0;
            p->stealth_time = 0.0f;
            add_event(p, PEV_STEALTH, start, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        }
        return 0;
    }
    const int gatling = p->weapon == PLAYER_WEAPON_BATTALION;
    if (gatling && (!in->shoot_held || in->shoot_pressed)) p->gatling_rumble_played = 0;
    if (!can_attack || (in->shift_held && p->grounded)) return 0;
    if (gatling ? !in->shoot_held || p->claw_wait > 0.0f : !in->shoot_pressed) return 0;
    if (p->ladder >= 0 && fabsf(in->move) > 0.3f) p->facing = in->move > 0.0f ? 1 : -1;
    if (gatling) p->claw_wait = RAY_GATLING_WAIT;
    return 1;
}

static int brandish_finite(float value) {
    /* The game builds with -ffast-math, which can fold isfinite away. */
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return (bits & 0x7f800000u) != 0x7f800000u;
}

void player_brandish_set_view(Player *p, float plane_x, const float eye[3], const float forward[3]) {
    p->bomb_view_valid = 0;
    if (p->attack.state == ATTACK_BOMB && p->attack.pulse) plane_x = p->bomb_center[0];
    if (!brandish_finite(plane_x)) return;
    for (int k = 0; k < 3; k++)
        if (!brandish_finite(eye[k]) || !brandish_finite(forward[k])) return;
    if (fabsf(forward[0]) <= 1e-6f) return;
    const float t = (plane_x - eye[0]) / forward[0];
    if (!brandish_finite(t) || t < 0.0f) return;
    const float y = eye[1] + t * forward[1], z = eye[2] + t * forward[2];
    if (!brandish_finite(y) || !brandish_finite(z)) return;
    p->bomb_view[0] = y;
    p->bomb_view[1] = z;
    p->bomb_view_valid = 1;
}

/* CheckAttackW07 / PlayerChargeW07: a press slashes (one Shell_Pl03W07Slash at a time, no energy); holding with the
   bomb's energy charges for W07ChargeTimeMax (ChargeActionW07: W07ChargeEffect, W07SlashChargeCue) and the release
   starts StateAttackW07Bomb. The bomb shell takes its energy when it appears; GetW07Bomb picks Bomb1 / Bomb2 from
   Combo >= W07Combo1Value 20 / W07Combo2Value 40. */
static void update_ray_brandish(Player *p, const PlayerInput *in, int can_attack, float dt) {
    PlayerWeaponAttack *a = &p->attack;
    float *energy = &p->weapon_energy[PLAYER_WEAPON_BRANDISH];
    const int powered = weapon_powered(p);
    const float cost = powered ? 30.0f : 60.0f;  /* Shell_Pl03W07Bomb* EnergyAmount (PowerUp: 30) */
    const float center = p->z + HEIGHT * 0.5f;
    if (a->state == ATTACK_BOMB) {
        static const float SLASHES[6] = {0.0f, 0.175f, 0.35f, 0.515f, 0.7f, 0.8875f};  /* W07BombSound notifies */
        static const int DAMAGE[3][2] = {{36, 54}, {48, 72}, {64, 96}};  /* Bomb / Bomb1 / Bomb2 (PowerUp) */
        const float before = a->time;
        a->time += dt;
        const int appeared = before < RAY_BOMB_START && a->time >= RAY_BOMB_START && *energy >= cost;
        if (appeared) {
            p->bomb_center[0] = p->plane_x;
            p->bomb_center[1] = p->y;
            p->bomb_center[2] = center;
        }
        /* PostRenderFor only moves the shell when it has a new screen-centre intersection. */
        if ((appeared || a->pulse) && p->bomb_view_valid) {
            p->bomb_center[1] = p->bomb_view[0];
            p->bomb_center[2] = p->bomb_view[1];
        }
        if (appeared) {
            a->powered = powered;
            a->level = p->combo >= 40 ? 2 : p->combo >= 20 ? 1 : 0;
            a->pulse = 1;
            spend_weapon_energy(p, energy, cost);
            add_event(p, PEV_BOMB, a->level, p->bomb_center[0], p->bomb_center[1], p->bomb_center[2]);
        }
        for (int k = 0; a->pulse && k < 6; k++)
            if (before < RAY_BOMB_START + SLASHES[k] && a->time >= RAY_BOMB_START + SLASHES[k])
                add_event(p, PEV_BOMB_SLASH, k, p->bomb_center[0], p->bomb_center[1], p->bomb_center[2]);
        if (a->time + 1e-5f >= RAY_BOMB_TIME) {
            if (a->pulse) {
                const float *pos = p->bomb_center;
                const int i = spawn_shot_at(p, SHOT_BLAST, pos[0], pos[1], pos[2], 0.0f, 0.0f, RAY_BLAST_LIFE);
                if (i >= 0) {
                    Shot *s = &p->shots[i];
                    s->ray = PLAYER_WEAPON_BRANDISH;
                    s->extent[0] = s->extent[1] = RAY_BOMB_RADIUS;
                    s->damage = DAMAGE[a->level][a->powered];
                    s->time = -dt;  /* Destroyed deals damage once, after this frame's shot update. */
                    game_rumble_offer(&p->weapon_rumble, RUMBLE_HEAVY);
                }
            }
            memset(a, 0, sizeof(*a));
        }
        return;
    }
    if (a->state == ATTACK_SLASH) {
        a->time += dt;
        if (a->time >= RAY_SLASH_TIME) a->state = 0;
    }
    if (!can_attack) {
        if (!in->shoot_held) a->charge = 0, a->level = 0;
        return;
    }
    if (!in->shoot_held && a->level) {
        memset(a, 0, sizeof(*a));
        a->state = ATTACK_BOMB;
        p->vy = p->vz = 0.0f;  /* StartAttackW07Bomb: Velocity 0, PHYS_Flying */
        return;
    }
    if (in->shoot_pressed) {
        if (a->state == ATTACK_SLASH && a->time < 0.1f) return;  /* IsEnableCreateShell: the last slash is still out */
        memset(a, 0, sizeof(*a));
        a->state = ATTACK_SLASH;
        a->powered = powered;
        add_event(p, PEV_SLASH, -1, p->plane_x, p->y, center);
        return;
    }
    if (in->shoot_held && *energy >= cost) {
        if (a->level) a->time += dt;  /* the charge pose's clock */
        else if ((a->charge += dt) >= RAY_SLASH_CHARGE) {
            a->charge = RAY_SLASH_CHARGE;
            a->level = 1;
            a->state = 0;  /* ChargeActionW07: ChangeAttackFlow(0) */
            a->time = 0;
            add_event(p, PEV_CHARGE_LEVEL, 1, p->plane_x, p->y, center);
        }
        return;
    }
    a->charge = 0;
    a->level = 0;
}

/* StateW06Searching End: EndW06Search, ChangeAttackFlow(2), Sleep(0.1). */
static void end_search(Player *p) {
    if (!p->search) return;
    p->search = p->target = 0;
    p->search_return = 1;
    p->shot_timer = RAY_SHOT_POSE;
}

static void ray_tackle_launch(Player *p) {
    p->attack = (PlayerWeaponAttack){.powered = weapon_powered(p),
        .tackle_weapon = p->stealth ? PLAYER_WEAPON_COUNTERSHADE : PLAYER_WEAPON_BUSTER};
    p->stealth_saved = p->stealth;
    end_stealth(p);
}

/* CheckAttackW06 / UpdateChargeW06: a press with a homing dash's energy enters StateW06Searching (Pl03Shot held);
   its Shell_Pl03W06Searcher locks onto an enemy (enemies_update keeps p->target) while attack stays held and energy
   remains. A dash then homes in on the target (StartDash: W06DashDir) and ends the search. */
static void update_ray_aviator(Player *p, const PlayerInput *in, int can_attack) {
    if (p->search) {
        if (!can_attack || !in->shoot_held || p->weapon_energy[PLAYER_WEAPON_AVIATOR] <= 0.0f) end_search(p);
        else p->shot_timer = fminf(p->shot_timer, 0.25f);  /* Pl03_W06_ShotNormal holds its last frame */
        return;
    }
    const float cost = weapon_powered(p) ? 5.0f : 10.0f;  /* Shell_Pl03W06Tackle EnergyAmount (PowerUp 5) */
    if (!can_attack || !in->shoot_pressed || p->weapon_energy[PLAYER_WEAPON_AVIATOR] < cost ||
        (p->ladder >= 0 && fabsf(in->climb) > 0.3f))
        return;
    if (p->ladder >= 0 && fabsf(in->move) > 0.3f) p->facing = in->move > 0.0f ? 1 : -1;
    p->search = 1;
    p->target = p->search_return = 0;
    p->lock_rumble_played = 0;
    p->shot_timer = 0.0f;
}

static int drill_shot(const Player *p) {
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p->shots[i].active && p->shots[i].kind == SHOT_DRILL) return i;
    return -1;
}

/* CheckW04Ledge: a wall within NearWallCheckLength ahead, then from the floor up in 64 steps (to the ceiling, at
   most RAY_DRILL_RISE above the head) the first top just past the wall with room on it, which she can hang from
   below without going through the floor. */
static int drill_ledge(const Player *p, const Level *lv, float *wall_y, float *top_z) {
    const CollisionGrid *g = &p->grid;
    const float dir = (float)p->facing, reach = p->y + dir * RAY_DRILL_REACH;
    const float head = p->z + HEIGHT, center = p->z + HEIGHT * 0.5f;
    const float roof = ray_up(g, lv, p->y, center, head + RAY_DRILL_RISE);
    const float floor = ray_down(g, lv, p->y, center, p->z - 128.0f);
    const float max_top = HIT_CEILING(roof) ? roof : head + RAY_DRILL_RISE;
    const float min_top = HIT_GROUND(floor) ? floor : p->z - 128.0f;
    for (float band = min_top; band + 16.0f < max_top; band += 64.0f) {
        for (float h = band + 1.0f; h < fminf(band + 64.0f, max_top); h += 16.0f) {
            const float wall = ray_side(g, lv, h, p->y, reach);
            if ((wall - reach) * dir >= 0.0f) continue;
            const float probe = wall + dir * 32.0f;
            const float top = ray_down(g, lv, probe, fminf(band + 80.0f, max_top), band);
            if (!HIT_GROUND(top) || top < h || slippery_ledge(p, lv, probe, top) ||
                HIT_CEILING(ray_up(g, lv, probe, top + 1.0f, top + 32.0f)) ||
                !drill_hang_clear(p, lv, wall, top)) continue;
            *wall_y = wall;
            *top_z = top;
            return 1;
        }
    }
    return 0;
}

/* CheckAttackW04 (a press with the arm's energy and ammo 1): Up alone shoots StateAttackShotW04Vertical (122 above
   Location to 400 above), otherwise StateAttackShotW04Horizon (100 ahead and 20 up, to 500 ahead, from the opposite
   arm on a hook); a ledge in reach without enemies around (and Action Shift not held) turns it into
   StateAttackShotW04WallHang. Pl03Shot holds while the arm is out; its stick pulls Ray to the ledge. */
static void update_ray_drill(Player *p, const Level *lv, const PlayerInput *in, int can_attack) {
    const int drill = drill_shot(p);
    if (p->attack.state == ATTACK_PULL) {
        memset(&p->attack, 0, sizeof(p->attack));
        const float probe = p->ledge_y + p->facing * 32.0f, top = p->ledge_z;
        const float support = ray_down(&p->grid, lv, probe, top + 2.0f, top - 2.0f);
        if (HIT_GROUND(support) && !slippery_ledge(p, lv, probe, support) &&
            drill_hang_clear(p, lv, p->ledge_y, support)) {
            if (drill >= 0) p->shots[drill].active = 0;
            grab_ledge(p, HANG_HOLD, p->ledge_y, support);
            p->shot_timer = RAY_SHOT_POSE + 0.1f;
        } else if (drill >= 0) p->shots[drill].pulse = 2;
        return;
    }
    if (drill >= 0) {
        p->shot_timer = fminf(p->shot_timer, 0.2f);  /* Pl03_W04_Shot* holds its last frame */
        return;
    }
    if (!can_attack || !in->shoot_pressed) return;
    if ((p->ladder >= 0 || p->hang == HANG_HOOK) && fabsf(in->move) > 0.3f)
        p->facing = in->move > 0.0f ? 1 : -1;
    const int powered = weapon_powered(p);
    const float cost = powered ? 10.0f : 20.0f;  /* Shell_Pl03W04Arm EnergyAmount (PowerUp 10) */
    if (p->weapon_energy[PLAYER_WEAPON_MIC] < cost) return;
    const int free = p->ladder < 0 && p->hang == HANG_NONE;  /* Physics Walking / Falling */
    const int up = free && in->climb > 0.5f && fabsf(in->move) < 0.3f;
    float wall = 0.0f, top = 0.0f;
    const int blocked = p->drill_blocked & (up ? 2 : 1);
    const int ledge = free && !in->shift_held && !blocked && drill_ledge(p, lv, &wall, &top);
    const float dir = (float)p->facing, cz = p->z + HEIGHT * 0.5f;
    const float start[2] = {up ? 0.0f : 100.0f * dir, up ? 122.0f : 20.0f};
    const int i = spawn_shot(p, SHOT_DRILL, p->y + start[0], cz + start[1], up ? 1.5707963f : 0.0f, 0.0f, 10.0f);
    if (i < 0) return;
    Shot *s = &p->shots[i];
    s->ray = PLAYER_WEAPON_MIC;
    s->muzzle_left = (dir < 0.0f) ^ (p->hang == HANG_HOOK);
    s->dir = dir > 0.0f ? 1 : -1;
    s->extent[0] = 60.0f;  /* CollisionCylinder r60 h40 */
    s->extent[1] = 40.0f;
    s->damage = powered ? 36 : 24;
    s->offset[0] = s->origin[0] = start[0];
    s->offset[1] = s->origin[1] = start[1];
    s->retarget = ledge;
    s->vel[0] = ledge ? wall : up ? 0.0f : 500.0f * dir;
    s->vel[1] = ledge ? top : up ? 400.0f : 20.0f;
    s->drill_outward[0] = (ledge ? wall - p->y : s->vel[0]) - start[0];
    s->drill_outward[1] = (ledge ? top - cz : s->vel[1]) - start[1];
    if (s->drill_outward[0] == 0.0f && s->drill_outward[1] == 0.0f) {
        s->drill_outward[0] = up ? 0.0f : dir;
        s->drill_outward[1] = up ? 1.0f : 0.0f;
    }
    spend_weapon_energy(p, &p->weapon_energy[PLAYER_WEAPON_MIC], cost);
    p->shot_timer = 0.0f;
}

void player_start_noclip(Player *p) {
    p->noclip = PLAYER_NOCLIP_TIME;
}

/* Unstuck flight: straight moves by the stick, no collision, gravity, volumes or attacks; the falling pose holds. */
static void update_noclip(Player *p, const Level *lv, const PlayerInput *in, float dt) {
    p->noclip = fmaxf(0.0f, p->noclip - dt);
    p->grounded = p->dashing = p->dash_jump = p->crouch = p->jump_rise = 0;
    p->swoop = SWOOP_NONE;
    p->shift = SHIFT_NONE;
    p->hang = HANG_NONE;
    p->ladder = -1;
    p->hover = 0;
    memset(&p->attack, 0, sizeof(p->attack));
    p->vy = in->move * WALK_SPEED;
    p->vz = in->climb * WALK_SPEED;
    if (in->move > 0.3f) p->facing = 1;
    else if (in->move < -0.3f) p->facing = -1;
    p->y += p->vy * dt;
    p->z += p->vz * dt;
    if (p->noclip <= 0.0f) p->vy = p->vz = 0.0f;  /* collision returns: fall from rest */
    update_shots(p, lv, dt);
    if (p->anim_state != A_JUMPDOWN) set_anim(p, A_JUMPDOWN);
}

void player_update(Player *p, const Level *lv, const Character *c, const PlayerInput *input, float dt) {
    static const PlayerInput no_input;
    const int was_grounded = p->grounded, was_dashing = p->dashing, was_swoop = p->swoop;
    p->event_count = 0;
    p->weapon_rumble = RUMBLE_NONE;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        if (p->shots[i].swept == SHOT_SWEEP_WORLD) p->shots[i].swept = 0;
        p->shots[i].cryo_swept = 0;
    }
    p->tick++;
    p->level = lv;
    if (p->unlimited_ammo)
        for (int weapon = 0; weapon < PLAYER_WEAPON_COUNT; weapon++)
            p->weapon_energy[weapon] = PLAYER_WEAPON_ENERGY;
    if (p->respawn_pending) {
        add_event(p, PEV_RESPAWN, -1, lv->plane_x, p->y, p->z);
        p->respawn_pending = 0;
    }
    p->previous_y = p->y;
    p->previous_z = p->z;
    p->swept_dash = 0;
    const int ray_bump = p->tackle_bump;
    p->tackle_bump = 0;
    {
        const PlayerInput *in = input ? input : &no_input;
        const int dir = in->move > 0.5f ? 1 : in->move < -0.5f ? 2 : in->climb > 0.5f ? 3 : in->climb < -0.5f ? 4 : 0;
        p->gacha = (dir && dir != p->gacha_dir) + (in->jump_pressed != 0);
        p->gacha_dir = dir;
    }
    p->plane_x = lv->plane_x;
    /* PlayerDamage skips Pyro's CheckAttack/UpdateCharge without clearing the stored charge. */
    const int pyro_charging = p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_PYRO &&
                              p->attack.state == ATTACK_CHARGE;
    if (p->dead_time > 0.0f || p->demo || (p->hurt_time > 0.0f && !pyro_charging))
        memset(&p->attack, 0, sizeof(p->attack));
    p->invincible = fmaxf(0.0f, p->invincible - dt);
    p->confused = fmaxf(0.0f, p->confused - dt);
    p->ledge_ignore = fmaxf(0.0f, p->ledge_ignore - dt);
    /* EndHang, however the hang ended (jump, hit, death, a respawn): the hook can't be caught again for a moment. */
    if (p->hook >= 0 && p->hang != HANG_HOOK) {
        p->hook = -1;
        p->hook_lock = HOOK_RELOCK;
    } else p->hook_lock = fmaxf(0.0f, p->hook_lock - dt);
    p->hook_time += dt;
    /* Keep the exclusion until the whole ground probe has cleared the floor. */
    p->dash_started = p->dash_ended = 0;
    if (p->dead_time > 0.0f) {
        update_shots(p, lv, dt);
        const float fade_start = p->death_fade_duration + p->death_black_hold;
        if (p->death_fade_duration > 0.0f && p->dead_time >= fade_start && input && input->hold_death_fade)
            p->dead_time = fmaxf(p->dead_time - dt, fade_start);
        else p->dead_time -= dt;
        if (p->dead_time <= 0.0f) {
            player_retry_checkpoint(p, lv);
            p->respawn_pending = 0;
            add_event(p, PEV_RESPAWN, -1, lv->plane_x, p->y, p->z);
        }
        return;
    }
    if (p->noclip > 0.0f) {
        if (p->demo || p->change || p->exchange != EXCHANGE_NONE) p->noclip = 0.0f;
        else {
            update_noclip(p, lv, input ? input : &no_input, dt);
            return;
        }
    }
    if (p->change) {
        if (p->character == PLAYER_RAY) update_shots(p, lv, dt);  /* no bPlayersOnly: Ray's shots keep flying */
        update_change(p, lv, dt);
        return;
    }
    if (p->exchange == EXCHANGE_LANDING && p->grounded) {
        /* StartReplaceSupportAnim + StartReplaceSupport */
        p->exchange = EXCHANGE_PLAY;
        p->exchange_time = 0.0f;
        p->vy = p->vz = 0.0f;
        set_anim(p, A_EXCHANGE);
        if (p->backpack_clips[BACKPACK_EXCHANGE] >= 0) {
            p->backpack_state = BACKPACK_EXCHANGE;
            p->backpack = (AnimLayer){p->backpack_clips[BACKPACK_EXCHANGE], 0, 0};
        }
        add_event(p, PEV_EXCHANGE, EXCHANGE_EV_START, lv->plane_x, p->y, p->z + HEIGHT * 0.5f);
    }
    if (p->exchange == EXCHANGE_PLAY) {
        if (p->demo) p->exchange_time = EXCHANGE_LENGTH;
        update_exchange(p, lv, c, dt);
        return;
    }
    if (p->exchange == EXCHANGE_LANDING) input = &no_input;
    if (p->unlimited_life && p->health < PLAYER_MAX_HEALTH) p->health = PLAYER_MAX_HEALTH;
    if (!p->demo)
        for (int kind = 0; kind < 3; kind++) p->xel_time[kind] = fmaxf(0.0f, p->xel_time[kind] - dt);
    /* Knocked back: no control until HitBackTime is over. */
    if (p->attack.state == TACKLE_BUMP) {
        p->attack.time += dt;
        if (p->attack.time >= (p->character == PLAYER_RAY ? RAY_BUMP_TIME - 1e-4f : .5f)) memset(&p->attack, 0, sizeof(p->attack));
    }
    if (ray_bump && !p->demo && p->hurt_time <= 0.0f && p->frozen <= 0.0f && p->ladder < 0 && p->hang == HANG_NONE)
        start_ray_bump(p, ray_bump);
    const PlayerInput *raw = input ? input : &no_input;
    const int was_frozen = p->frozen > 0.0f;
    if (was_frozen) {
        p->freeze_gacha += raw->freeze_triggers;
        if (p->frozen != PLAYER_FREEZE_MASH_ONLY) p->frozen -= dt;
        if (p->frozen <= 0.00002f || p->freeze_gacha >= PLAYER_FREEZE_GACHA_MAX) {
            p->frozen = 0;
            p->freeze_gacha = 0;
            add_event(p, PEV_THAW, -1, p->plane_x, p->y, p->z + HEIGHT * 0.5f);
        }
    }
    /* The final mash press is still PlayerFreeze's input, not a jump or attack. */
    const int locked = p->hurt_time > 0.0f || p->attack.state == TACKLE_BUMP || was_frozen;
    PlayerInput controls = *raw;
    if (p->confused > 0.0f && !p->demo) {
        controls.move = -controls.move;
        controls.jump_pressed = raw->shoot_pressed;
        controls.jump_held = raw->shoot_held;
        controls.shoot_pressed = raw->jump_pressed;
        controls.shoot_held = raw->jump_held;
    }
    update_tray(p, &controls, locked, dt);
    if (p->change) {
        p->dash_ended = was_dashing;
        p->vy = p->vz = 0.0f;
        return;
    }
    if (p->attack.hitstop > 0.0f) {  /* PlayerSpw04TackleHitStop: no move, no tackle charge (UpdateCharge) */
        if (locked || p->weapon != PLAYER_WEAPON_MIC) memset(&p->attack, 0, sizeof(p->attack));
        else if ((p->attack.hitstop -= dt) > 0.0f) {
            p->vy = p->vz = 0.0f;
            p->dash_ended = was_dashing;
            return;
        } else end_blow(p, &controls);
    }
    if (p->weapon == PLAYER_WEAPON_MIC && p->character == PLAYER_BECK && p->attack.state != TACKLE_BUMP) {
        if (!controls.shoot_held || locked || p->demo || p->ladder >= 0 || p->hang != HANG_NONE ||
            p->swoop != SWOOP_NONE || p->dashing || p->shift != SHIFT_NONE ||
            p->weapon_energy[PLAYER_WEAPON_MIC] <= 0) memset(&p->attack, 0, sizeof(p->attack));
        else {
            const int powered = p->xel_time[ACXEL_POWER] > 0;
            const float cost = powered ? 5 : 10;
            if (!p->attack.state && p->weapon_energy[PLAYER_WEAPON_MIC] >= cost) {
                spend_weapon_energy(p, &p->weapon_energy[PLAYER_WEAPON_MIC], cost);
                p->attack.state = TACKLE_HERALD;
            }
            if (p->attack.state) {
                const float previous_time = p->attack.time;
                p->attack.time += dt;
                p->attack.powered = powered;
                if (p->attack.time >= .1f) p->attack.state = TACKLE_DRIVE;
                if (p->attack.state == TACKLE_DRIVE) {
                    /* StartTackle makes TackleFront unless falling (port: also once a falling tackle lands);
                       StateTackle.Tick makes TackleBottom when falling, Landed takes it away. */
                    if (p->grounded) p->attack.front = 1, p->attack.bottom = 0;
                    else if (p->vz < 0.0f) p->attack.bottom = 1;
                }
                if (!p->attack.turn && p->attack.state == TACKLE_DRIVE && controls.move * p->facing < -0.3f) {
                    p->attack.turn = 1;
                    p->attack.turn_time = 0.0f;
                    p->attack.turn_dir = p->facing;
                    p->attack.turn_fast = previous_time >= PLAYER_TACKLE_TOP_SPEED_TIME && fabsf(p->vy) >= 1350.0f;
                    if (p->attack.turn_fast) add_event(p, PEV_MIC_SPIN, 0, lv->plane_x, p->y, p->z);
                }
                if (p->attack.turn) {
                    p->attack.turn_time += dt;
                    const float first = p->attack.turn_fast ? 0.21666667f : 0.15f;
                    const float second = p->attack.turn_fast ? 0.25f : 0.23333333f;
                    if (p->attack.turn == 1 && p->attack.turn_time >= first) {
                        p->attack.turn_time -= first;
                        p->attack.turn = 2;
                        p->facing = -p->facing;
                    }
                    if (p->attack.turn == 2 && p->attack.turn_time >= second) {
                        p->attack.turn = 0;
                        p->attack.turn_time = 0.0f;
                    }
                }
                const float drain_time = fmaxf(0, p->attack.time - .2f) - fmaxf(0, previous_time - .2f);
                spend_weapon_energy(p, &p->weapon_energy[PLAYER_WEAPON_MIC], drain_time * (powered ? 3 : 6));
                p->attack.hit_time += dt;
                if (p->attack.hit_time >= .1f) {
                    p->attack.hit_time = fmodf(p->attack.hit_time, .1f);
                    memset(p->attack.enemy_hits, 0, sizeof(p->attack.enemy_hits));
                    memset(p->attack.crate_hits, 0, sizeof(p->attack.crate_hits));
                    p->attack.boss_hit = 0;
                }
                if (p->weapon_energy[PLAYER_WEAPON_MIC] <= 0) memset(&p->attack, 0, sizeof(p->attack));
            }
        }
    }
    /* CheckAttack is skipped while dashing, swooping, hit, in the Action Shift jumps and climbing over a ledge;
       Ray never attacks from a ledge; Beck only uses No1 and No7 there. Hooks keep CheckAttack. */
    const int hang_attack = p->hang == HANG_NONE ||
        (p->hang == HANG_HOOK && (p->weapon != PLAYER_WEAPON_AVIATOR || p->character == PLAYER_RAY)) ||
        (p->hang == HANG_HOLD && p->character == PLAYER_BECK &&
         (p->weapon == PLAYER_WEAPON_PYRO || p->weapon == PLAYER_WEAPON_BRANDISH));
    const int can_attack = !locked && !p->demo && !p->dashing && p->swoop == SWOOP_NONE && p->shift == SHIFT_NONE &&
                           hang_attack;
    int ray_shoot = 0;
    if (p->character == PLAYER_CALL) update_call_barrier(p, &controls, locked, dt);
    else if (p->character == PLAYER_RAY) {
        if (p->weapon == PLAYER_WEAPON_BUSTER || p->weapon == PLAYER_WEAPON_PYRO)
            update_ray_claw(p, lv, &controls, can_attack, dt);
        else if (p->weapon == PLAYER_WEAPON_BRANDISH) update_ray_brandish(p, &controls, can_attack, dt);
        else if (p->weapon == PLAYER_WEAPON_AVIATOR) update_ray_aviator(p, &controls, can_attack);
        else if (p->weapon == PLAYER_WEAPON_MIC) update_ray_drill(p, lv, &controls, can_attack);
        else ray_shoot = update_ray_weapon(p, &controls, can_attack, dt);
        /* UpdateChargeW01: holding attack with a blast's energy is Detonation Stand-by (the tackle explodes too) */
        p->ray_charge = p->weapon == PLAYER_WEAPON_PYRO && controls.shoot_held && !locked && !p->demo &&
                        p->weapon_energy[PLAYER_WEAPON_PYRO] >= (weapon_powered(p) ? 10.0f : 20.0f);
    } else if (p->weapon == PLAYER_WEAPON_PYRO) update_pyro(p, &controls, can_attack, dt);
    else if (p->weapon == PLAYER_WEAPON_AVIATOR) update_aviator(p, lv, &controls, can_attack, dt);
    else if (p->weapon == PLAYER_WEAPON_BRANDISH) {
        update_brandish(p, &controls, can_attack, dt);
        if (p->attack.state == ATTACK_SPIN) p->hang = HANG_NONE;
    } else if (p->weapon == PLAYER_WEAPON_BATTALION) update_battalion(p, &controls, dt);
    update_aviator_wheels(p, dt);
    /* the hovering propeller switches regeneration off, and so does Call's barrier */
    const float regen = p->character == PLAYER_CALL ? CALL_ENERGY_REGEN :
                        p->character == PLAYER_RAY ? RAY_REGEN[p->weapon] : WEAPON_REGEN[p->weapon];
    if (!p->demo && regen > 0.0f && p->attack.state != ATTACK_HOVER && !p->barrier && !p->stealth &&
        p->weapon_energy[p->weapon] < PLAYER_WEAPON_ENERGY) {
        p->energy_time += dt;
        while (p->energy_time >= 4) {
            p->energy_time -= 4;
            p->weapon_energy[p->weapon] = fminf(PLAYER_WEAPON_ENERGY, p->weapon_energy[p->weapon] + regen);
        }
    } else p->energy_time = 0;
    if (controls.climb < -0.5f && fabsf(controls.move) < -controls.climb * 0.6f) controls.move = 0.0f;
    /* Overheat and the fall slash take all control; the blast, the dizzy spin end and the fall slash landing only let a
       dash cancel them. */
    const int weapon_state = p->attack.state;
    const int weapon_lock = weapon_state == ATTACK_OVERHEAT || weapon_state == ATTACK_FALL_HERALD ||
                            weapon_state == ATTACK_FALL || weapon_state == ATTACK_BOMB || weapon_state == ATTACK_PULL;
    const int weapon_hold = weapon_state == ATTACK_BLAST || weapon_state == ATTACK_DIZZY ||
                            weapon_state == ATTACK_FALL_LAND;
    PlayerInput dash_only = no_input;
    dash_only.dash_pressed = controls.dash_pressed;
    dash_only.dash_held = controls.dash_held;
    const PlayerInput *in = locked || weapon_lock || (p->demo && p->hang == HANG_HOOK) ?
        &no_input : weapon_hold ? &dash_only : &controls;
    p->hurt_time = fmaxf(0.0f, p->hurt_time - dt);
    p->jump_buffer = in->jump_pressed ? JUMP_BUFFER : fmaxf(0.0f, p->jump_buffer - dt);
    p->dash_buffer = in->dash_pressed ? DASH_BUFFER : fmaxf(0.0f, p->dash_buffer - dt);
    p->redash_lock = fmaxf(0.0f, p->redash_lock - dt);
    p->photon_time = fmaxf(0.0f, p->photon_time - dt);
    p->coyote = p->grounded ? COYOTE_TIME : fmaxf(0.0f, p->coyote - dt);
    p->ladder_cooldown = fmaxf(0.0f, p->ladder_cooldown - dt);
    /* StateAttackShotW04Base.DoWalk: no turning while the arm is out, no walking away from it on the ground */
    const int drilling = p->character == PLAYER_RAY && drill_shot(p) >= 0;
    if (p->swoop == SWOOP_NONE && p->hang == HANG_NONE && p->shift == SHIFT_NONE && !locked && !weapon_lock &&
        !weapon_hold && weapon_state != ATTACK_SPIN && !drilling &&
        !(p->character == PLAYER_BECK && p->weapon == PLAYER_WEAPON_MIC && p->attack.state)) {
        if (in->move > 0.3f) p->facing = 1;
        else if (in->move < -0.3f) p->facing = -1;
    }
    const int ray_bumped = p->character == PLAYER_RAY && p->attack.state == TACKLE_BUMP && !was_frozen;
    if (ray_bumped && fabsf(controls.move) > 0.3f) p->facing = controls.move > 0.0f ? 1 : -1;
    update_shots(p, lv, dt);
    /* The sign states have no ActiveChangeState: nothing else can start until the jump. */
    const int shift_sign = p->shift == SHIFT_REVERSE_SIGN || p->shift == SHIFT_BACK_SIGN;

    if (!shift_sign && p->ladder < 0 && p->ladder_cooldown <= 0.0f && p->swoop == SWOOP_NONE && p->hang == HANG_NONE) {
        int ladder = -1;
        if (in->climb > 0.5f) {
            ladder = find_ladder(lv, p->y, p->z, p->z + HEIGHT);
            if (ladder >= 0 && lv->ladders[ladder][3] <= p->z + HEIGHT) ladder = -1;  /* already at the top */
        }
        if (ladder < 0 && in->climb < -0.5f && p->grounded) {
            /* Standing on top of a ladder (the volume reaches below the floor): climb down through the opening. */
            ladder = find_ladder(lv, p->y, p->z - 16.0f, p->z - 8.0f);
            if (ladder >= 0 && lv->ladders[ladder][3] >= p->z && lv->ladders[ladder][1] < p->z - HEIGHT)
                p->z -= HEIGHT * 0.5f + STEP_UP;
            else ladder = -1;
        }
        if (ladder >= 0) grab_ladder(p, lv, ladder);
    }

    if (p->hang != HANG_NONE || p->ladder >= 0) p->hover = 0;
    const int was_hanging = p->hang != HANG_NONE;
    const int ledge_jump_now = p->hang == HANG_HOLD && in->jump_pressed && in->climb >= -0.5f;
    int ray_ladder_shot = -1;
    if (was_hanging) update_hang(p, lv, in, dt);
    if (!was_hanging && p->ladder >= 0) {
        if (ray_shoot) {
            ray_ladder_shot = ray_fire(p, lv, 0.0f);
            ray_shoot = 0;
        }
        update_ladder(p, lv, in, dt);
    } else if (!was_hanging || (ledge_jump_now && p->hang == HANG_NONE)) {
        /* IsEnableBackJump (Shift + Attack) and IsEnableReverseJump (Shift + Jump) come first, on the ground only.
           Call's Shift raises her barrier; Ray's SPW_No9 has no back jump shots (BackJumpShotNumTbl). */
        const int back_shots = shift_shot_count(p);
        if (!(p->weapon == PLAYER_WEAPON_MIC && p->character == PLAYER_BECK) && p->character != PLAYER_CALL &&
            p->shift == SHIFT_NONE &&
            in->shift_held && p->grounded && !locked &&
            p->swoop == SWOOP_NONE && !weapon_lock && !weapon_hold && weapon_state != ATTACK_SPIN &&
            (!p->crouch || can_stand(p, lv)) && ((in->shoot_pressed && back_shots) || p->jump_buffer > 0)) {
            p->shift = in->shoot_pressed && back_shots ? SHIFT_BACK_SIGN : SHIFT_REVERSE_SIGN;
            p->shift_time = 0;
            p->dashing = p->dash_jump = p->crouch = 0;
            p->jump_buffer = p->dash_buffer = 0;
            if (p->shift == SHIFT_REVERSE_SIGN) p->facing = -p->facing;  /* StartReverseJumpSign turns around */
        }
        if ((p->shift == SHIFT_REVERSE_SIGN || p->shift == SHIFT_BACK_SIGN) && p->shift_time >= SHIFT_SIGN_TIME - 1e-4f) {
            /* StartJump at JumpHeight; the reverse jump runs the way Beck now faces, the back jump backwards. */
            p->shift = p->shift == SHIFT_REVERSE_SIGN ? SHIFT_REVERSE : SHIFT_BACK;
            p->shift_time = 0;
            p->shift_shots = p->shift == SHIFT_BACK ? shift_shot_count(p) : 0;
            p->vz = JUMP_SPEED;
            p->grounded = 0;
            add_event(p, PEV_SHIFT_JUMP, -1, lv->plane_x, p->y, p->z);
        }
        if (p->shift != SHIFT_NONE) p->shift_time += dt;
        const int shift_jump = p->shift == SHIFT_REVERSE || p->shift == SHIFT_BACK;
        const int signing = p->shift == SHIFT_REVERSE_SIGN || p->shift == SHIFT_BACK_SIGN;
        /* ActiveChangeState tries IsEnableJump before IsEnableDash: a jump this frame wins over a new dash. */
        const int jump_now = p->shift == SHIFT_NONE && p->jump_buffer > 0 && p->coyote > 0 && p->swoop == SWOOP_NONE &&
                             (!p->crouch || can_stand(p, lv));
        /* IsEnableDash: DashPrecedeTime only while falling and not rising from a jump; otherwise this frame's press. */
        const int dash_request = in->dash_pressed || (!p->grounded && p->vz <= 0.0f && p->dash_buffer > 0);
        const int cancelable = weapon_state == ATTACK_BLAST || weapon_state == ATTACK_SPIN ||
                               weapon_state == ATTACK_HOVER || weapon_state == ATTACK_DIZZY ||
                               weapon_state == ATTACK_FALL_LAND || weapon_state == ATTACK_CLAW;
        /* MN9Pl02Pawn: no swoop (MN9PlayerController.IsEnableSwoop) and no squat dash (IsEnableDashCrouch). */
        const int call = p->character == PLAYER_CALL;
        const float dash_max = call ? CALL_DASH_SPEED : DASH_SPEED, dash_min = call ? CALL_DASH_SPEED : DASH_MIN_SPEED;
        const float dash_length = call ? CALL_DASH_TIME : DASH_TIME;
        if (!signing && !jump_now && !call && p->swoop == SWOOP_NONE && !p->grounded && p->dash_buffer > 0 &&
            in->climb < -0.5f) {
            if (cancelable) memset(&p->attack, 0, sizeof(p->attack));
            ready_swoop(p, 0);
        }
        /* IsEnableDash: never while crouched. */
        if (!signing && !jump_now && dash_request && !p->dashing && p->swoop == SWOOP_NONE && p->redash_lock <= 0.0f &&
            !(call && p->crouch)) {
            if (cancelable) memset(&p->attack, 0, sizeof(p->attack));
            p->dashing = 1;
            p->dash_time = 0;
            p->dash_speed = dash_max;
            p->air_dashed = !p->grounded;
            /* still ducked under something (Ray bumped off a target in a low passage): slide on */
            p->crouch = p->grounded && !call &&
                        (in->climb < -0.5f || (p->character == PLAYER_RAY && p->crouch && !can_stand(p, lv)));
            p->dash_buffer = 0;
            p->shift = SHIFT_NONE;  /* the shift jumps extend PlayerFalling, which may air dash */
            p->hover = 0;
            if (p->character == PLAYER_RAY) {  /* SpawnResorptionShell: a new tackle shell */
                ray_tackle_launch(p);
                /* StartDash: GetW06DashDir, the searcher's target direction while a Shell_Pl03W06Tackle's energy is
                   left; the dash flies there (PHYS_Falling) and leaves StateW06Searching */
                const float cost = p->attack.powered ? 5.0f : 10.0f;
                if (p->search && p->target && p->weapon_energy[PLAYER_WEAPON_AVIATOR] >= cost) {
                    const float dy = p->target_pos[0] - p->y, dz = p->target_pos[1] - (p->z + HEIGHT * 0.5f);
                    const float length = sqrtf(dy * dy + dz * dz);
                    if (length > 1.0f) {
                        p->dash_dir[0] = dy / length;
                        p->dash_dir[1] = dz / length;
                        p->attack.tackle_weapon = PLAYER_WEAPON_AVIATOR;
                        if (fabsf(dy) > 1.0f) p->facing = dy > 0.0f ? 1 : -1;
                        spend_weapon_energy(p, &p->weapon_energy[PLAYER_WEAPON_AVIATOR], cost);
                        p->crouch = 0;
                    }
                }
                end_search(p);
            }
        }
        /* PlayerDashing checks Jump before checking whether the dash has ended. */
        const int beck_dash_takeoff = jump_now && p->dashing && p->character == PLAYER_BECK;
        if (p->dashing && !beck_dash_takeoff) {
            /* DoDash slows only once DashSubtractTimer has expired; IsEndDashImpl ends a released dash after it,
               a held one when DashTimer expires. The small epsilon keeps whole-frame counts at 60 Hz. */
            if (p->dash_time >= DASH_SUBTRACT_TIME - 1e-4f)
                p->dash_speed = fmaxf(dash_min, p->dash_speed - DASH_DECEL * dt);
            p->dash_time += dt;
            if (p->dash_time > dash_length + 1e-4f || (!in->dash_held && p->dash_time > DASH_SUBTRACT_TIME + 1e-4f)) {
                /* A squat dash keeps sliding while there is no room to stand. */
                if (!(p->crouch && p->grounded && !can_stand(p, lv))) p->dashing = 0;
            }
        }
        if (!p->dashing && p->crouch && can_stand(p, lv)) p->crouch = 0;
        /* MN9Pl02Controller.CheckCrouch: Call crouches while Down is held on the ground and stands up once there is
           room (IsEnableUnCrouch). */
        if (call && p->grounded && !p->dashing && in->climb < -0.5f && p->shift == SHIFT_NONE) p->crouch = 1;
        if (p->shift == SHIFT_NONE && p->jump_buffer > 0 && p->coyote > 0 && p->swoop == SWOOP_NONE &&
            (!p->crouch || can_stand(p, lv))) {
            float platform[4];
            const int board = drop_platform(p, lv, platform);
            p->jump_buffer = p->coyote = 0;
            if (in->climb < -0.5f && p->grounded && !p->dashing && board) {
                /* Down + Jump: fall through the floor Beck stands on. */
                p->drop_lo = platform[1] - 1.0f;
                p->drop_hi = platform[3] + 1.0f;
                p->drop_y0 = platform[0];
                p->drop_y1 = platform[2];
                p->drop_time = DROP_TIME;
                p->grounded = 0;
                p->vz = 0;
            } else {
                p->vz = JUMP_SPEED;
                p->jump_rise = 1;
                p->grounded = 0;
                p->dash_jump = p->dashing;
                if (beck_dash_takeoff)
                    p->vy = copysignf(fminf(fabsf(p->vy), DASH_JUMP_CARRY_MAX), p->vy);
                p->dashing = p->crouch = 0;
                add_event(p, p->dash_jump ? PEV_DASH_JUMP : PEV_JUMP, -1, lv->plane_x, p->y, p->z);
                set_anim(p, A_JUMPSTART);
            }
        }
        /* The shift jumps never CancelJump: always full height. Released while rising, the original stops at once. */
        if (p->vz <= 0.0f || p->grounded) p->jump_rise = 0;
        if (p->jump_rise && !in->jump_held && p->swoop == SWOOP_NONE && !shift_jump && !locked)
            p->vz = 0.0f, p->jump_rise = 0;  /* short hop */

        const float speed = p->dashing ? dash_max :
            WALK_SPEED * (p->xel_time[ACXEL_SPEED] > 0.0f ? 1.5f : 1.0f) *
            (call && p->crouch ? 0.5f : 1.0f);  /* MN9Pl02Pawn CrouchedPct */
        if (p->dashing) {
            p->vy = p->dash_speed * (float)p->facing;
        } else if (locked) {
            /* keep the knockback; the Seismic bump eases off towards a slow drift (measured), the floor brakes it */
            if (ray_bumped) {
                const float target = fabsf(controls.move) > 0.2f && !p->walk_lock ?
                    RAY_BUMP_BACK * (controls.move > 0.0f ? 1.0f : -1.0f) : 0.0f;
                p->vy = p->grounded ? ground_velocity(p->vy, target, dt) :
                                      air_velocity(p->vy, target, RAY_BUMP_BACK, AIR_TARGET, dt);
            } else if (p->attack.state == TACKLE_BUMP) {
                if (p->grounded) p->vy = ground_velocity(p->vy, 0.0f, dt);
                else {
                    const float drift = copysignf(BUMP_DRIFT_SPEED, p->vy);
                    if (fabsf(p->vy) > BUMP_DRIFT_SPEED)
                        p->vy = drift + (p->vy - drift) * expf(-BUMP_DRIFT_RATE * dt);
                }
            }
        } else if (signing) {
            p->vy = 0;  /* StartBackJumpSign: SetMoveSpeed(0) */
        } else if (p->shift != SHIFT_NONE) {
            /* DoBackJump: no steering, MoveSpeedBackJump towards the jump direction */
            p->vy = BACK_JUMP_SPEED * (float)(p->shift == SHIFT_REVERSE ? p->facing : -p->facing);
        } else if (p->attack.state == TACKLE_HERALD && p->grounded) {
            p->vy = 0;
        } else if (p->attack.state == TACKLE_DRIVE || p->attack.state == TACKLE_HERALD) {
            /* CaterpillarMove: AccelRate up to SPW04_TACKLE_SPEED on the ground; the air keeps what it had */
            if (p->attack.turn) p->vy *= fmaxf(0.0f, 1.0f - 2.0f * dt);
            else if (p->grounded) p->vy = ground_velocity(p->vy, TACKLE_SPEED * (float)p->facing, dt);
        } else if (weapon_lock || weapon_hold) {
            p->vy = 0;  /* StartBlast / StartFall(acceleration 0) / FallSlash / RigidTime */
        } else if (weapon_state == ATTACK_SPIN) {
            /* DoSpinSlash = DoWalk without turning, at MoveSpeedWalk */
            const float target = fabsf(in->move) > 0.2f && !p->walk_lock ? WALK_SPEED * (in->move > 0 ? 1.0f : -1.0f) : 0.0f;
            p->vy = p->grounded ? ground_velocity(p->vy, target, dt) : air_velocity(p->vy, target, WALK_SPEED, AIR_TARGET, dt);
        } else {
            const float target = fabsf(in->move) > 0.2f && !p->walk_lock ? speed * (in->move > 0 ? 1.0f : -1.0f) : 0.0f;
            if (p->grounded && !p->dashing && on_slip_floor(p, lv)) {
                /* BaseChange on a bSlipFloor base: CustomFriction 1.2, AccelRate 1024 (ice) */
                if (target != 0.0f) p->vy += fmaxf(-SLIP_ACCEL * dt, fminf(SLIP_ACCEL * dt, target - p->vy));
                else {
                    const float slow = fabsf(p->vy) * SLIP_FRICTION * dt + SLIP_BRAKE * dt;
                    p->vy = fabsf(p->vy) <= slow ? 0.0f : p->vy - copysignf(slow, p->vy);
                }
                if (fabsf(p->vy) > DASH_SPEED) p->vy = copysignf(DASH_SPEED, p->vy);
            } else if (!p->grounded) {
                const float target_scale = p->dash_jump && p->character == PLAYER_BECK ? DASH_JUMP_AIR_TARGET : AIR_TARGET;
                p->vy = air_velocity(p->vy, target, speed, target_scale, dt);
            }
            else p->vy = ground_velocity(p->vy, target, dt);
            if (drilling && p->grounded && p->vy * (float)p->facing < 0.0f) p->vy = 0.0f;
        }
          /* Normal ascent and descent use the measured gravity; special-action gravity/caps are unchanged. */
          const int normal_gravity = p->swoop == SWOOP_NONE && !locked;
          const int colo_dive = p->colo_swoop && p->swoop == SWOOP_DIVE;
          float late_gravity = 0.0f, late_limit = 0.0f;
          /* StartSwoop: CustomGravityScaling 2 and TerminalVelocityExtend = SwoopTVExtend. */
          float gravity = colo_dive ? GRAVITY * 2.0f : ray_bumped ? FALL_GRAVITY :
              p->attack.state == TACKLE_BUMP ? FALL_GRAVITY * BUMP_GRAVITY :
              normal_gravity ? (p->vz > 0 ? RISE_GRAVITY : FALL_GRAVITY) : GRAVITY;
          float fall_limit = colo_dive ? TERMINAL_VELOCITY + SWOOP_EXTRA_FALL :
              normal_gravity || ray_bumped ? TERMINAL_VELOCITY : MAX_FALL;
          if (weapon_state == ATTACK_BLAST || weapon_state == ATTACK_FALL_HERALD || weapon_state == ATTACK_BOMB ||
              weapon_state == ATTACK_PULL) {
              gravity = 0.0f;  /* hovering in place */
              p->vz = 0.0f;
          } else if (weapon_state == ATTACK_FALL) {
              gravity = GRAVITY * 2.0f;  /* CustomGravityScaling 2 */
              fall_limit = MAX_FALL + SWOOP_EXTRA_FALL;
          }
          update_water(p, lv);
          if (p->in_water) {
              /* The volume's GravityZ replaces the world's: the port's land rise / fall tuning doesn't apply (hooks
                 like WWB08's sit ~600 above the reservoir floor, out of reach of the tuned 522 apex). */
              const float scale = p->attack.state == TACKLE_BUMP && !ray_bumped ? BUMP_GRAVITY : weapon_state == ATTACK_FALL ? 2.0f : 1.0f;
              if (gravity != 0.0f) gravity = GRAVITY * WATER_GRAVITY_SCALE * scale;
              fall_limit = WATER_TERMINAL + (weapon_state == ATTACK_FALL ? SWOOP_EXTRA_FALL : 0.0f);
          }
          /* PlayerHovering (IsEnableHover): Call keeps the jump key held while falling, away from ReDashEnableTimer;
             StartHover stops the fall and NewFallVelocity then sinks her slowly. */
          if (call) {
              const int can_hover = !p->grounded && !p->dashing && !locked && !weapon_lock && in->jump_held &&
                                    p->redash_lock <= 0.0f;
              if (!can_hover) p->hover = 0;
              else if (!p->hover && p->vz < 0.0f) {
                  p->hover = 1;
                  p->vz = 0.0f;
                  add_event(p, PEV_CALL_HOVER, -1, lv->plane_x, p->y, p->z);
              }
          }
          if (weapon_state == ATTACK_HOVER || p->hover) {
              /* NewFallVelocity: Vz(1 - FallFriction dt) + g(1 - FallBuoyancy) dt, friction only while falling */
              const float g = p->vz > 0.0f ? RISE_GRAVITY : GRAVITY;
              const float buoyancy = p->hover ? CALL_HOVER_BUOYANCY : HOVER_BUOYANCY;
              const float friction = p->hover ? CALL_HOVER_FRICTION : HOVER_FRICTION;
              p->vz = p->vz * (1.0f - (p->vz < 0.0f ? friction : 0.0f) * dt) + g * (1.0f - buoyancy) * dt;
          } else {
              /* half the gravity before the move, half after: the original's exact parabola */
              late_gravity = gravity * dt * 0.5f;
              late_limit = fall_limit;
              p->vz = fmaxf(p->vz + late_gravity, -fall_limit);
          }
        if (p->in_water && p->vz > WATER_TERMINAL) p->vz = WATER_TERMINAL;  /* GetRiseTerminalVelocity */
        if (p->dashing && !p->grounded) p->vz = 0.0f;  /* StartDash: CustomGravityScaling = 0 */
        if (!p->dashing) p->dash_dir[0] = p->dash_dir[1] = 0.0f;
        else if (p->dash_dir[0] != 0.0f || p->dash_dir[1] != 0.0f) {  /* GetDashDir: W06DashDir */
            p->vy = p->dash_speed * p->dash_dir[0];
            p->vz = p->dash_speed * p->dash_dir[1];
        }
        switch (p->swoop) {
        case SWOOP_HERALD:  /* hang in the air for SwoopReadyTime, then dive */
            p->vy = p->vz = 0;
            p->swoop_time += dt;
            if (p->swoop_time >= SWOOP_READY) {
                p->swoop = SWOOP_DIVE;
                if (p->character == PLAYER_RAY) ray_tackle_launch(p);
                p->vz = -SWOOP_SPEED;
                add_event(p, PEV_SWOOP_START, -1, lv->plane_x, p->y, p->z);
            }
            break;
        case SWOOP_DIVE:
            p->vy = 0;
            p->vz = fmaxf(p->vz, -((p->in_water ? WATER_TERMINAL : MAX_FALL) + SWOOP_EXTRA_FALL));
            break;
        case SWOOP_LAND:
            p->vy = 0;
            p->swoop_time += dt;
            if (p->swoop_time >= SWOOP_LAND_TIME) p->swoop = SWOOP_NONE;
            break;
        default:
            break;
        }

        /* jumped from a ledge hang and not over its top: falling now, step clear of the wall before the ground probe */
        if (p->ledge_jump && !p->grounded && p->vz <= 0.0f && p->z < p->ledge_z) {
            clear_ledge_wall(p, lv);
            p->ledge_jump = 0;
        }
        p->swept_dash = p->dashing;
        const int steps = (int)ceilf(dt / (1.0f / 120.0f));
        const float pushed_vy = p->vy;
        for (int s = 0; s < steps; s++) move_and_collide(p, lv, dt / (float)steps);
        if (late_gravity != 0.0f && !p->grounded && !p->dashing && (p->swoop == SWOOP_NONE || colo_dive) &&
            (p->dash_dir[0] == 0.0f && p->dash_dir[1] == 0.0f))
            p->vz = fmaxf(p->vz + late_gravity, -late_limit);
        if (p->attack.state == TACKLE_DRIVE && fabsf(pushed_vy) >= 1 && fabsf(p->vy) < 1) start_bump(p);
        if (p->swoop == SWOOP_DIVE && p->grounded) {
            p->swoop = SWOOP_LAND;
            p->swoop_time = 0;
            add_event(p, PEV_SWOOP_LAND, -1, lv->plane_x, p->y, p->z);
        }
        if (p->attack.state == ATTACK_FALL && p->grounded) {
            p->attack.state = ATTACK_FALL_LAND;  /* LandFallSlash */
            p->attack.time = 0;
            add_event(p, PEV_FALL_SLASH_LAND, -1, lv->plane_x, p->y, p->z);
            game_rumble_offer(&p->weapon_rumble, RUMBLE_THUD);
        }
        /* PlayerFalling / PlayerDashing: IsEnableHang comes before the ledges. */
        if (!p->grounded && p->swoop == SWOOP_NONE && p->shift == SHIFT_NONE && !p->hover && !locked && !weapon_lock &&
            p->attack.state != ATTACK_SPIN && p->hang == HANG_NONE) {
            const int hook = find_hook(p, lv);
            if (hook >= 0) grab_hook(p, lv, hook);
        }
        /* Ledges: an air dash into a low one rolls over it; falling while pushing towards a high one hangs. Ray's tackle
           shell touches what is in front as the dash starts, before the first IsEnableLedge. */
        const int ray_tackle_first = p->character == PLAYER_RAY && p->dashing && !was_dashing;
        if (!ray_tackle_first && !p->grounded && p->swoop == SWOOP_NONE && !locked && !weapon_lock && p->attack.state != ATTACK_SPIN &&
            p->hang == HANG_NONE && p->ledge_ignore <= 0.0f && p->drop_time <= 0.0f) {
            float wall_y, top_z;
            if (p->swept_dash &&
                find_ledge(p, lv, p->z + STEP_UP + 4.0f, p->z + STEP_UP, p->z + ROLL_TOP, &wall_y, &top_z))
                grab_ledge(p, HANG_ROLL, wall_y, top_z);
            else if (p->vz <= 0.0f && in->move * (float)p->facing > 0.3f &&
                     find_hang_ledge(p, lv, p->z + STEP_UP + 4.0f, p->z + HANG_REACH, &wall_y, &top_z))
                grab_ledge(p, HANG_HOLD, wall_y, top_z);
        }
        /* NotifyJumpApexServer: both shift jumps become PlayerFalling at the apex. */
        if ((p->shift == SHIFT_REVERSE || p->shift == SHIFT_BACK) && (p->vz <= 0.0f || p->grounded)) {
            if (p->shift == SHIFT_BACK && p->shift_shots < shift_shot_count(p))  /* Spw09 EndBackJump */
                p->shot_timer = p->character == PLAYER_RAY ? RAY_SHOT_POSE + 0.1f : SHOT_HOLD + 0.1f;
            p->shift = SHIFT_NONE;
            p->shift_shots = 0;
        }
    }
    if (p->grounded) {
        p->ledge_jump = 0;
        /* ReDashTimerLandedCheck: landing shortens the fall lock to ReDashEnableTime. */
        if (!was_grounded && p->redash_lock > 0.0f && p->redash_rate > REDASH_TIME) {
            const float elapsed = p->redash_rate - p->redash_lock;
            p->redash_lock = elapsed > REDASH_TIME ? 0.0f : REDASH_TIME - elapsed;
            p->redash_rate = REDASH_TIME;
        }
        if (!was_grounded && p->hang == HANG_NONE && p->anim_state != A_CLIMB) add_event(p, PEV_LAND, -1, lv->plane_x, p->y, p->z);
        p->air_time = 0;
        p->dash_jump = 0;
        p->air_dashed = 0;
    } else {
        p->air_time += dt;
    }
    update_water(p, lv);
    check_volumes(p, lv);
    if (p->z < fminf(-6000.0f, lv->bottom_z)) fall_out(p, lv);  /* below anything in the stage */
    p->dash_started = p->dashing && !was_dashing;
    p->dash_ended = !p->dashing && was_dashing;
    /* EndDash: ReDashEnableTimer, longer while falling; the photon material lingers (DashMaterialEndTimer). */
    if (p->dash_ended) {
        p->redash_rate = p->redash_lock = p->grounded ? REDASH_TIME : REDASH_TIME_FALL;
        p->photon_time = PHOTON_HOLD;
    }
    if (was_swoop == SWOOP_DIVE && p->swoop != SWOOP_DIVE) p->photon_time = PHOTON_HOLD;
    if (p->swoop == SWOOP_NONE) p->colo_swoop = 0;

    /* Animation */
    const int state = p->anim_state;
    const float t = p->to.time, len = c ? character_clip_length(c, p->to.clip) : 0;
    const int finished = !p->to.loop && t >= len;
    float anim_rate = 1.0f;
    if (p->frozen > 0.0f && p->character != PLAYER_RAY) {
        /* Pl01/Pl02 StartFreezeAnim selects the Damage node; StartFreezeGachaAnim restarts it. */
        set_anim(p, p->character == PLAYER_CALL && p->crouch ? A_CREEP_DAMAGE : A_DAMAGE_FRONT);
        if (raw->freeze_triggers) p->to.time = 0;
    } else if (p->hurt_time > 0.0f) {
        set_anim(p, p->character == PLAYER_CALL && p->crouch ? A_CREEP_DAMAGE :
                    p->hurt_front ? A_DAMAGE_FRONT : A_DAMAGE_BACK);
    } else if (p->attack.state == ATTACK_BOMB && p->character == PLAYER_RAY) {
        /* the bomb shell's Pl03_W07_SwordBom between Ray's herald and return (she hides while it plays) */
        const float time = p->attack.time;
        set_anim(p, time < RAY_BOMB_START ? A_RAY_W07_BOMB_HERALD :
                    time < RAY_BOMB_RETURN ? A_RAY_W07_BOMB : A_RAY_W07_BOMB_RETURN);
    } else if (p->attack.state == ATTACK_PULL && p->character == PLAYER_RAY) {
        set_anim(p, A_RAY_W04_CATCH);  /* pulled up by the drill */
    } else if (p->hang == HANG_HOLD) {
        if (state != A_WALLHOLD_START && state != A_WALLHOLD_LOOP) set_anim(p, A_WALLHOLD_START);
        else if (state == A_WALLHOLD_START && finished) set_anim(p, A_WALLHOLD_LOOP);
    } else if (p->hang == HANG_HOOK) {
        if (state != A_HANG_START && state != A_HANG_LOOP) set_anim(p, A_HANG_START);
        else if (state == A_HANG_START && finished) set_anim(p, A_HANG_LOOP);
    } else if (p->hang != HANG_NONE) {
        /* update_hang picks the climb / roll clips */
    } else if (p->ladder >= 0) {
        set_anim(p, A_LADDER);
        anim_rate = fabsf(p->vz) / LADDER_SPEED;  /* the climb cycle only runs while moving */
    } else if (p->swoop == SWOOP_HERALD) {
        set_anim(p, p->swoop_time < 0.0f ? A_STAY : A_FALL_HERALD);
    } else if (p->swoop == SWOOP_DIVE) {
        if (state != A_FALL_START && state != A_FALL_LOOP) set_anim(p, A_FALL_START);
        else if (state == A_FALL_START && finished) set_anim(p, A_FALL_LOOP);
    } else if (p->shift == SHIFT_REVERSE_SIGN || p->shift == SHIFT_BACK_SIGN) {
        set_anim(p, A_SHIFT_SIGN);  /* both sign states play the ReverseJumpSign node */
    } else if (p->shift == SHIFT_REVERSE) {
        set_anim(p, A_REVERSE_UP);
    } else if (p->shift == SHIFT_BACK) {
        const int w05 = p->character == PLAYER_RAY && p->weapon == PLAYER_WEAPON_BATTALION &&
                        p->clips[A_RAY_W05_BACK_JUMP] >= 0;
        set_anim(p, w05 ? A_RAY_W05_BACK_JUMP : A_BACK_JUMP);
    } else if (p->attack.state == ATTACK_BLAST) {
        set_anim(p, A_SPW01_BLAST);
    } else if (p->attack.state == ATTACK_OVERHEAT) {
        if (p->grounded) set_anim(p, A_SPW01_TIRED);
        else set_anim(p, A_JUMPDOWN);
    } else if (p->attack.state == ATTACK_SPIN) {
        set_anim(p, A_SPW07_SPIN);
    } else if (p->attack.state == ATTACK_DIZZY) {
        set_anim(p, A_SPW07_DIZZY);
    } else if (p->attack.state == ATTACK_FALL_HERALD) {
        set_anim(p, A_SPW07_FALL_HERALD);
    } else if (p->attack.state == ATTACK_FALL) {
        set_anim(p, A_SPW07_FALL);
    } else if (p->attack.state == ATTACK_FALL_LAND) {
        set_anim(p, A_SPW07_FALL_END);
    } else if (p->weapon == PLAYER_WEAPON_MIC && p->character == PLAYER_BECK && p->attack.state && p->clips[A_CATER_MOVE] >= 0) {
        if (p->attack.state == TACKLE_DRIVE && p->attack.turn)
            set_anim(p, p->attack.turn_fast ?
                     (p->attack.turn == 1 ? A_CATER_TURN_FIRST : A_CATER_TURN_SECOND) :
                     (p->attack.turn == 1 ? A_CATER_NORMAL_TURN_FIRST : A_CATER_NORMAL_TURN_SECOND));
        else set_anim(p, p->attack.state == TACKLE_HERALD ? A_CATER_START :
                      p->grounded ? A_CATER_MOVE : p->vz > 0 ? A_CATER_UP : A_CATER_DOWN);
    } else if (state == A_CATER_START || state == A_CATER_MOVE || state == A_CATER_UP || state == A_CATER_DOWN ||
               state == A_CATER_TURN_FIRST || state == A_CATER_TURN_SECOND ||
               state == A_CATER_NORMAL_TURN_FIRST || state == A_CATER_NORMAL_TURN_SECOND) {
        set_anim(p, A_CATER_END);
    } else if (state == A_CATER_END && !finished) {
    } else if (p->grounded) {
        const int idle = p->moribund ? A_STAY_DYING : A_STAY;
        if (was_swoop == SWOOP_DIVE || p->swoop == SWOOP_LAND) set_anim(p, A_FALL_FINISH);
        else if (p->character == PLAYER_CALL && p->crouch) {
            if (state != A_CREEP && state != A_CREEP_STAY && state != A_CREEP_MOVE) set_anim(p, A_CREEP);
            else if (state != A_CREEP || finished) set_anim(p, fabsf(p->vy) > 1 ? A_CREEP_MOVE : A_CREEP_STAY);
        } else if (state == A_CREEP || state == A_CREEP_STAY || state == A_CREEP_MOVE) set_anim(p, A_CREEP_GETUP);
        else if (!was_grounded && state != A_LADDER_UP_END && state != A_CLIMB && state != A_ROLL_LAND)
            set_anim(p, fabsf(p->vy) > 1 ? A_RUN : A_LANDING);
        else if (p->dashing && p->crouch)
            set_anim(p, state == A_SQUAT_START && !finished ? A_SQUAT_START :
                        state == A_SQUAT_START || state == A_SQUAT_LOOP ? A_SQUAT_LOOP : A_SQUAT_START);
        else if (p->dashing) set_anim(p, state == A_DASH_START && !finished ? A_DASH_START :
                                        state == A_DASH_START || state == A_DASH_LOOP ? A_DASH_LOOP : A_DASH_START);
        else if (state == A_DASH_START || state == A_DASH_LOOP) set_anim(p, A_DASH_FINISH);
        else if (state == A_SQUAT_START || state == A_SQUAT_LOOP) set_anim(p, A_SQUAT_FINISH);
        else if (fabsf(p->vy) > 1) {
            if ((state != A_DASH_FINISH && state != A_SQUAT_FINISH && state != A_FALL_FINISH && state != A_CLIMB &&
                 state != A_ROLL_LAND && state != A_CREEP_GETUP) || finished)
                set_anim(p, A_RUN);
        } else if (state == A_RUN) set_anim(p, A_RUNSTOP);
        else if ((state == A_RUNSTOP || state == A_LANDING || state == A_DASH_FINISH || state == A_SQUAT_FINISH ||
                  state == A_FALL_FINISH || state == A_LADDER_UP_END || state == A_CLIMB || state == A_ROLL_LAND ||
                  state == A_CREEP_GETUP) &&
                 !finished) {
        } else set_anim(p, idle);
    } else if (p->dashing) {
        /* Air dash only: a dash jump uses Pl01_JumpStart like any jump (MN9Pl01Pawn.StartJumpAnim). */
        if (state != A_FLY_START && state != A_FLY_LOOP) set_anim(p, A_FLY_START);
        else if (state == A_FLY_START && finished) set_anim(p, A_FLY_LOOP);
    } else if (state == A_FLY_START || state == A_FLY_LOOP) {
        set_anim(p, A_FLY_FINISH);
    } else if (state == A_FLY_FINISH && !finished) {
    } else if (state == A_JUMPSTART && !finished && p->vz > 0) {
    } else if (p->attack.state == ATTACK_HOVER && p->vz < 0.0f) set_anim(p, A_SPW06_FALL);
    else if (p->hover) set_anim(p, A_CALL_HOVER);
    else if (p->vz > 250.0f) set_anim(p, A_JUMPUP);
    else if (p->vz > -250.0f && state != A_JUMPDOWN) set_anim(p, A_JUMPTOP);
    else if (p->vz <= -250.0f && (state != A_JUMPTOP || finished)) set_anim(p, A_JUMPDOWN);
    p->to.time += dt * anim_rate;
    if (p->weapon == PLAYER_WEAPON_MIC && p->attack.state == TACKLE_DRIVE && p->attack.turn)
        p->to.time = p->attack.turn_time;
    p->from.time += dt;
    p->blend = fminf(1.0f, p->blend + dt / 0.1f);
    update_wink(p, dt);
    update_scarf(p, dt);
    if (p->backpack.clip >= 0) {
        int next = p->hover ? BACKPACK_HOVER : p->hang == HANG_ROLL ? BACKPACK_ROLLING :
                   !p->dashing ? BACKPACK_STAY :
                   p->backpack_state == BACKPACK_DASH_LOOP ? BACKPACK_DASH_LOOP : BACKPACK_DASH_START;
        if (next == BACKPACK_DASH_START && p->backpack_state == BACKPACK_DASH_START &&
            p->backpack.time >= (c ? character_clip_length(c, p->backpack.clip) : 0.0f))
            next = BACKPACK_DASH_LOOP;
        if (next != p->backpack_state) {
            p->backpack_state = next;
            p->backpack = (AnimLayer){p->backpack_clips[next], 0, BACKPACK_LOOPS[next]};
        } else p->backpack.time += dt;
    }
    /* Apply the raised firing pose before querying the socket. Previously this used the
       previous frame's lowered hand, then advanced the new bullet before its first draw. */
    const int shooter = (p->weapon == PLAYER_WEAPON_BUSTER || p->weapon == PLAYER_WEAPON_CRYO ||
                         p->weapon == PLAYER_WEAPON_DYNA || p->weapon == PLAYER_WEAPON_BATTALION ||
                         p->weapon == PLAYER_WEAPON_COUNTERSHADE) &&
                        p->character != PLAYER_RAY && !p->barrier &&  /* MN9Pl02Pawn.StartFire: not behind the barrier */
                        !(p->character == PLAYER_CALL && p->crouch);  /* StartCrouch leaves StateAttackBuster */
    int fire = shooter && in->shoot_pressed && p->shift == SHIFT_NONE && (p->hang == HANG_NONE || p->hang == HANG_HOOK) &&
               !locked && p->dead_time <= 0 && p->swoop != SWOOP_LAND;
    const int back_shot = p->shift == SHIFT_BACK;
    /* BackJumpShotStart, then BackJumpShot every interval: StartFire until BackJumpShotNum shots. */
    if (p->shift == SHIFT_BACK && p->shift_shots > 0 &&
        p->shift_time >= BACK_SHOT_START + BACK_SHOT_INTERVAL * (float)(shift_shot_count(p) - p->shift_shots + 1) - 1e-4f) {
        p->shift_shots--;
        fire = 1;
    }
    if (fire && p->weapon == PLAYER_WEAPON_BUSTER) p->shot_timer = 0;
    const float aim_time = 1.0f / 60.0f; /* first fully raised frame in Spw09_ShotNormal */
    const int previous_shot_clip = p->shot_anim.clip;
    p->shot_anim = (AnimLayer){p->clips[p->ladder >= 0 ? A_SHOT_LADDER : p->hang == HANG_HOOK ? A_SHOT_HANG : A_SHOT_NORMAL],
                               aim_time, 0};
    if (p->character == PLAYER_RAY) {
        p->buster = 0;
        if (p->weapon == PLAYER_WEAPON_BRANDISH) {
            /* W07SlashAnimRep: Pl03Slash for the posture; AttackMode 2 plays the charge flow */
            const PlayerWeaponAttack *a = &p->attack;
            if (a->state == ATTACK_SLASH) {
                const int ret = p->ladder >= 0 ? A_RAY_W07_RETURN_LADDER : A_RAY_W07_RETURN;
                const int clip = p->ladder >= 0 ? A_RAY_W07_SLASH_LADDER :
                                 p->hang != HANG_NONE ? A_RAY_W07_SLASH_HANG : A_RAY_W07_SLASH;
                if (p->hang != HANG_HOOK && a->time >= 0.4f && p->clips[ret] >= 0)
                    p->shot_anim = (AnimLayer){p->clips[ret], a->time - 0.4f, 0};
                else p->shot_anim = (AnimLayer){p->clips[clip], a->time, 0};
            } else if (a->level) {
                const int start_clip = p->clips[A_RAY_W07_CHARGE_START];
                const float start = c && start_clip >= 0 ? character_clip_length(c, start_clip) : 0.0f;
                p->shot_anim = a->time < start ? (AnimLayer){start_clip, a->time, 0} :
                               (AnimLayer){p->clips[A_RAY_W07_CHARGE], a->time - start, 1};
            }
            return;
        }
        if (p->weapon != PLAYER_WEAPON_BUSTER && p->weapon != PLAYER_WEAPON_PYRO) {
            /* StateAttackShot: Pl03Shot (DefShotAnimRep / W05ShotAnimRep) for the posture, replayed per shell */
            const int fired = fire || ray_shoot ? ray_fire(p, lv, back_shot ? BACK_SHOT_PITCH : 0.0f) : ray_ladder_shot;
            const int w05 = p->weapon == PLAYER_WEAPON_BATTALION, w06 = p->weapon == PLAYER_WEAPON_AVIATOR;
            /* CreateBulletShell chooses FireL05 iff the left arm has W05. Use the posture that will be drawn:
               a ladder shot can launch before Ray jumps off it, and ray_fire has reset the shot timer by now. */
            if (w05 && fired >= 0)
                p->shots[fired].muzzle_left = (player_ray_arms(p) & CHAR_FORM_MASK) == CHAR_FORM(PLAYER_WEAPON_BATTALION);
            if (p->weapon == PLAYER_WEAPON_MIC) {
                /* W04ShotAnimRep / W04ShotAnimRepUpper (StateAttackShotW04Vertical) */
                const int d = drill_shot(p);
                const int up = d >= 0 ? !p->shots[d].retarget && p->shots[d].origin[0] == 0.0f :
                    previous_shot_clip >= 0 && (previous_shot_clip == p->clips[A_RAY_W04_SHOT_UPPER] ||
                                                previous_shot_clip == p->clips[A_RAY_W04_RETURN_UP]);
                const int clip = p->ladder >= 0 ? A_RAY_W04_SHOT_LADDER : p->hang == HANG_HOOK ? A_RAY_W04_SHOT_HANG :
                                 up ? A_RAY_W04_SHOT_UPPER : A_RAY_W04_SHOT;
                const int ret = p->ladder >= 0 ? A_RAY_W04_RETURN_LADDER : p->hang == HANG_HOOK ? A_RAY_W04_RETURN_HANG :
                                up ? A_RAY_W04_RETURN_UP : A_RAY_W04_RETURN;
                p->shot_anim = p->shot_timer >= RAY_SHOT_POSE && p->clips[ret] >= 0 ?
                    (AnimLayer){p->clips[ret], p->shot_timer - RAY_SHOT_POSE, 0} : (AnimLayer){p->clips[clip], p->shot_timer, 0};
                return;
            }
            const int clip = p->ladder >= 0 ? (w05 ? A_RAY_W05_SHOT_LADDER : w06 ? A_RAY_W06_SHOT_LADDER : A_RAY_SHOT_LADDER) :
                             p->hang != HANG_NONE ? (w05 ? A_RAY_W05_SHOT_HANG : w06 ? A_RAY_W06_SHOT_HANG : A_RAY_SHOT_HANG) :
                             w05 ? A_RAY_W05_SHOT : w06 ? A_RAY_W06_SHOT : A_RAY_SHOT;
            const int return_clip = p->ladder >= 0 ? (w06 ? A_RAY_W06_RETURN_LADDER : w05 ? A_RAY_W05_RETURN_LADDER : A_RAY_SHOT_RETURN_LADDER) :
                p->hang == HANG_HOOK ? (w06 ? A_RAY_W06_RETURN_HANG : w05 ? A_RAY_W05_RETURN_HANG : A_RAY_SHOT_RETURN_HANG) :
                w06 ? A_RAY_W06_RETURN : w05 ? A_RAY_W05_RETURN : A_RAY_SHOT_RETURN;
            if (p->shot_timer >= RAY_SHOT_POSE && p->clips[return_clip] >= 0)
                p->shot_anim = (AnimLayer){p->clips[return_clip], p->shot_timer - RAY_SHOT_POSE, 0};
            else p->shot_anim = (AnimLayer){p->clips[clip], p->shot_timer, 0};
            return;
        }
        /* DefSlashAnimRep: the scratch clip for the posture, Attack2nd / Attack3rd for the combo */
        const PlayerWeaponAttack *a = &p->attack;
        const float herald = claw_herald(a);
        int clip = p->ladder >= 0 ? A_RAY_CLAW_LADDER : p->hang != HANG_NONE ? A_RAY_CLAW_HANG :
                   p->grounded && fabsf(p->vy) > 1.0f ? A_RAY_CLAW_RUN : A_RAY_CLAW1;
        const int ret = a->level == 2 ? A_RAY_CLAW3_RETURN : a->level == 1 ? A_RAY_CLAW2_RETURN :
            clip == A_RAY_CLAW_LADDER ? A_RAY_CLAW_LADDER_RETURN : clip == A_RAY_CLAW_HANG ? A_RAY_CLAW_HANG_RETURN :
            clip == A_RAY_CLAW_RUN ? A_RAY_CLAW_RUN_RETURN : A_RAY_CLAW_RETURN;
        if (a->level == 1) clip = A_RAY_CLAW2;
        if (a->level == 2) clip = a->time < herald ? A_RAY_CLAW3_HERALD : A_RAY_CLAW3;
        const float return_at = claw_return_start(a);
        p->shot_anim = a->time >= return_at && p->clips[ret] >= 0 ?
            (AnimLayer){p->clips[ret], a->time - return_at, 0} :
            (AnimLayer){p->clips[clip], a->level == 2 && a->time >= herald ? a->time - herald : a->time, 0};
        return;
    }
    if (p->weapon == PLAYER_WEAPON_BUSTER) {
        if (fire && c) {
            float model[12];
            static float shot_skin[128][12];
            player_model(p, lv, model);
            character_pose(c, &p->from, &p->to, p->blend, &p->shot_anim, player_shot_weight(p), BONE_SHOT, shot_skin);
            character_socket(c, "FireL", (const float (*)[12])shot_skin, model, p->muzzle);
        } else if (fire) memset(p->muzzle, 0, sizeof(p->muzzle));
        fire_shot(p, lv->plane_x, fire, back_shot ? BACK_SHOT_PITCH : 0.0f);
        p->buster = p->shot_timer < SHOT_HOLD + 0.1f;
        return;
    }
    if (fire) form_fire(p, lv, back_shot ? back_jump_pitch(p->weapon) : 0.0f);
    /* Upper-body overlays (StartFire / StartPropellor / the slash nodes) and the shot arm (ArmLMeshBuster). */
    static const int SHOT_CLIPS[PLAYER_WEAPON_COUNT] = {0, 0, A_SPW02_SHOT, A_SPW03_SHOT, 0, A_SPW05_SHOT,
                                                         A_SPW06_SHOT, 0, A_SPW08_SHOT};
    const PlayerWeaponAttack *a = &p->attack;
    if (p->weapon == PLAYER_WEAPON_AVIATOR && a->state == ATTACK_HOVER)
        p->shot_anim = (AnimLayer){p->clips[A_SPW06_HOLD], a->time, 0};
    else if (p->weapon == PLAYER_WEAPON_BRANDISH && a->state == ATTACK_SLASH)
        p->shot_anim = (AnimLayer){p->clips[A_SPW07_SLASH], a->time, 0};
    else if (p->weapon == PLAYER_WEAPON_BRANDISH && a->level)
        p->shot_anim = (AnimLayer){p->clips[A_SPW07_CHARGE], a->time, 1};
    else if (p->weapon == PLAYER_WEAPON_BRANDISH)
        p->shot_anim = (AnimLayer){p->clips[A_SPW07_CHARGE_START], a->charge, 0};
    else if (SHOT_CLIPS[p->weapon] && p->ladder < 0)
        p->shot_anim = (AnimLayer){p->clips[SHOT_CLIPS[p->weapon]], p->shot_timer, 0};
    if (p->weapon == PLAYER_WEAPON_BRANDISH && a->level && !a->state) p->attack.time += dt;  /* charge loop clock */
    p->buster = p->weapon == PLAYER_WEAPON_BRANDISH ? a->state || a->level :
                p->weapon == PLAYER_WEAPON_PYRO ? 0 : a->state == ATTACK_HOVER || p->shot_timer < FORM_SHOT_HOLD;
}

float player_shot_weight(const Player *p) {
    /* Spw09_ShotBackJump already aims the whole body. */
    if (p->character == PLAYER_RAY) {
        if (p->hurt_time > 0 || p->dead_time > 0 || (p->hang != HANG_NONE && p->hang != HANG_HOOK)) return 0.0f;
        if (p->weapon == PLAYER_WEAPON_BUSTER || p->weapon == PLAYER_WEAPON_PYRO)
            return p->attack.state == ATTACK_CLAW ? 1.0f : 0.0f;
        if (p->weapon == PLAYER_WEAPON_BRANDISH) {
            const PlayerWeaponAttack *a = &p->attack;
            if (a->state == ATTACK_SLASH)
                return p->hang == HANG_NONE ? 1.0f : fmaxf(0.0f, fminf(1.0f, (RAY_SLASH_TIME - a->time) / 0.1f));
            return a->level && !a->state ? 1.0f : 0.0f;
        }
        if (p->shift == SHIFT_BACK) return 0.0f;
        if (p->shot_timer >= RAY_SHOT_POSE + 0.1f && p->weapon != PLAYER_WEAPON_AVIATOR) return 0.0f;
        if (p->shot_timer >= RAY_SHOT_POSE && p->shot_anim.clip >= 0 && p->weapon != PLAYER_WEAPON_AVIATOR) {
            static const int returns[] = {A_RAY_W05_RETURN, A_RAY_W05_RETURN_LADDER, A_RAY_W05_RETURN_HANG,
                A_RAY_SHOT_RETURN, A_RAY_SHOT_RETURN_LADDER, A_RAY_SHOT_RETURN_HANG,
                A_RAY_W04_RETURN, A_RAY_W04_RETURN_UP, A_RAY_W04_RETURN_LADDER, A_RAY_W04_RETURN_HANG};
            for (unsigned k = 0; k < sizeof(returns) / sizeof(*returns); k++)
                if (p->shot_anim.clip == p->clips[returns[k]]) return p->shot_anim.time < 0.1f;
        }
        if (p->weapon == PLAYER_WEAPON_AVIATOR) return p->search || p->search_return;
        return fmaxf(0.0f, fminf(1.0f, 1.0f - (p->shot_timer - RAY_SHOT_POSE) / 0.1f));
    }
    if ((p->hang != HANG_NONE && p->hang != HANG_HOOK) || p->hurt_time > 0 || p->dead_time > 0 || p->shift == SHIFT_BACK)
        return 0;
    const PlayerWeaponAttack *a = &p->attack;
    switch (p->weapon) {
    case PLAYER_WEAPON_BUSTER:
        if (p->shot_timer < SHOT_HOLD) return 1.0f;
        return fmaxf(0.0f, 1.0f - (p->shot_timer - SHOT_HOLD) / 0.1f);
    case PLAYER_WEAPON_PYRO:
    case PLAYER_WEAPON_MIC:
        return 0;
    case PLAYER_WEAPON_BRANDISH:
        return a->state == ATTACK_SLASH || (!a->state && (a->level || a->charge > 0.0f)) ? 1.0f : 0.0f;
    default:
        if (a->state == ATTACK_HOVER || p->shot_timer < FORM_SHOT_HOLD) return 1.0f;
        return fmaxf(0.0f, 1.0f - (p->shot_timer - FORM_SHOT_HOLD) / 0.1f);
    }
}

int player_ray_drill_returning(const Player *p) {
    return p->character == PLAYER_RAY && p->weapon == PLAYER_WEAPON_MIC && !p->dashing &&
           p->shot_timer >= RAY_SHOT_POSE && player_shot_weight(p) > 0.0f;
}

/* Pl03Pawn.ArmPatternTbl selects the back, front, or both claw/weapon meshes. */
uint32_t player_ray_arms(const Player *p) {
    const int claw = PLAYER_RAY_CLAW_FORM, hand = PLAYER_RAY_HAND_FORM;
    const int weapon = p->weapon ? p->weapon : claw;
    const int hook = p->hang == HANG_HOOK, ladder = p->ladder >= 0;
    const int hanging = p->hang != HANG_NONE && p->hang != HANG_ROLL;
    int front = ladder, attack = p->change || p->attack.state == ATTACK_BOMB || p->shift == SHIFT_BACK;
    if (p->attack.state == ATTACK_CLAW) {
        if (p->attack.level == 2) return CHAR_RAY_ARMS(weapon, weapon);
        attack = 1;
        front = ladder || (!hook && p->attack.level != 1);
    } else if (p->weapon == PLAYER_WEAPON_BRANDISH) {
        attack |= p->attack.state == ATTACK_SLASH || p->attack.level != 0;
    } else if (p->weapon != PLAYER_WEAPON_BUSTER && p->weapon != PLAYER_WEAPON_PYRO &&
               p->weapon != PLAYER_WEAPON_COUNTERSHADE && player_shot_weight(p) > 0.0f) {
        attack = 1;
        if (p->weapon == PLAYER_WEAPON_MIC) {
            const int d = drill_shot(p);
            if (d >= 0) return p->shots[d].muzzle_left ? CHAR_RAY_ARMS(weapon, claw) : CHAR_RAY_ARMS(hand, weapon);
            front = !hook;
        }
    }
    if (p->change || p->attack.state == ATTACK_BOMB || (!attack && hanging)) front = 0;
    if (!attack && (!hanging || !p->weapon)) return CHAR_RAY_ARMS(hand, weapon);
    const int left = (p->facing > 0) ^ front;
    if (p->weapon == PLAYER_WEAPON_BUSTER) return left ? CHAR_RAY_ARMS(hand, claw) : CHAR_RAY_ARMS(claw, claw);
    return left ? CHAR_RAY_ARMS(weapon, claw) : CHAR_RAY_ARMS(hand, weapon);
}

/* The waiting attack drives the whole body; locomotion blends from the neck and shoulders. */
uint8_t player_shot_bones(const Player *p) {
    const int attacker = p->weapon == PLAYER_WEAPON_BRANDISH || p->character == PLAYER_RAY;
    if (attacker && p->grounded && fabsf(p->vy) <= 1.0f && p->hang == HANG_NONE &&
        p->ladder < 0 && player_shot_weight(p) > 0.0f)
        return (uint8_t)BONE_ALL;
    return BONE_SHOT;
}

void player_mirror_pose(const Player *p, const Character *c, float (*skin)[12]) {
    /* CurrentYawLR still selects the mirror node on ladders, where WallDir overrides the model yaw. */
    if (p->character == PLAYER_RAY && p->ray_pose_mirror && p->facing < 0) character_mirror(c, skin);
}

static void player_model_rotation(const Player *p, float out[9]) {
    if (p->ladder >= 0) {
        const float climb[9] = {0, -1, 0, 1, 0, 0, 0, 0, 1};
        memcpy(out, climb, sizeof(climb));
    } else {
        /* Cooked Ray turns 180 degrees after pose mirroring. Other models and older Ray banks reflect Y. */
        const float x = p->facing < 0 && !player_mirrored(p) ? -1.0f : 1.0f;
        const float rot[9] = {x, 0, 0, 0, (float)p->facing, 0, 0, 0, 1};
        memcpy(out, rot, sizeof(rot));
    }
}

static void ray_drill_shell_pose(const Player *p, const Shot *s, const float inv_bind[12], const float model_rot[9],
                                 float skin[12]) {
    /* UpdateBone: BoneTranslation = Location, BoneRotation = Rotator(MoveDir * MoveReturn * -ArmLR),
       Roll = 32768. The left mesh points out along local +X; the right points out along -X. */
    const float side = s->muzzle_left ? 1.0f : -1.0f;
    const float y = side * s->drill_outward[0], z = side * s->drill_outward[1];
    const float length = sqrtf(y * y + z * z);
    if (!(length > 0.0f)) return;
    /* A straight-up shot has no yaw in its travel direction. Keep the yaw of the cooked ShotUpper
       pose at that pole so the shell and the animated W_Top don't quarter-twist the yellow shaft. */
    const int upper_pole = y == 0.0f && !s->retarget && s->origin[0] == 0.0f;
    const float cy = y == 0.0f && !upper_pole ? 1.0f : 0.0f;
    const float sy = y < 0.0f || upper_pole ? -1.0f : y > 0.0f ? 1.0f : 0.0f;
    const float cp = fabsf(y) / length, sp = z / length;
    const float world[12] = {cp * cy, cp * sy, sp,
                             sy, -cy, 0,
                             sp * cy, sp * sy, -cp,
                             s->pos[0] - p->plane_x, s->pos[1] - p->y, s->pos[2] - p->z};
    /* Row vectors: remove model translation above, then apply R^T to all rows before skinning. */
    float joint[12];
    for (int row = 0; row < 12; row += 3)
        for (int j = 0; j < 3; j++)
            joint[row + j] = world[row] * model_rot[j * 3] + world[row + 1] * model_rot[j * 3 + 1] +
                             world[row + 2] * model_rot[j * 3 + 2];
    for (int row = 0; row < 12; row += 3)
        for (int j = 0; j < 3; j++)
            skin[row + j] = inv_bind[row] * joint[j] + inv_bind[row + 1] * joint[3 + j] +
                            inv_bind[row + 2] * joint[6 + j] + (row == 9 ? joint[9 + j] : 0.0f);
}

void player_pose(const Player *p, const Character *c, const AnimLayer *from, const AnimLayer *to, float blend, int shot,
                 float (*skin)[12]) {
    AnimLayer layers[2];
    float weights[2];
    uint8_t bones[2];
    int n = 0;
    if (shot) {
        layers[n] = p->shot_anim;
        weights[n] = player_shot_weight(p);
        bones[n++] = player_shot_bones(p);
    }
    if (p->backpack.clip >= 0) {
        layers[n] = p->backpack;
        weights[n] = 1.0f;
        bones[n++] = BONE_BACKPACK;
    }
    character_pose_layers_aviator(c, from, to, blend, layers, weights, bones, n,
                                  shot && p->weapon == PLAYER_WEAPON_AVIATOR ? p->aviator_arm_roll : 0.0f,
                                  shot && p->weapon == PLAYER_WEAPON_AVIATOR ? p->aviator_head_roll : 0.0f, skin);
    player_mirror_pose(p, c, skin);
    /* Pl03_AnimTree RShell / LShell: Shell_Pl03W04Arm.UpdateBone moves the firing arm's drill bone to the shell. */
    const int d = p->character == PLAYER_RAY && c->bone_flags ? drill_shot(p) : -1;
    if (d < 0) return;
    const Shot *s = &p->shots[d];
    const uint8_t flag = s->muzzle_left ? BONE_DRILL_L : BONE_DRILL_R;
    int root = -1;
    for (uint32_t b = 0; b < c->bone_count && root < 0; b++)
        if ((c->bone_flags[b] & flag) && (c->parents[b] < 0 || !(c->bone_flags[c->parents[b]] & flag))) root = (int)b;
    if (root < 0) return;
    float rot[9];
    player_model_rotation(p, rot);
    if (p->ray_pose_mirror) {
        /* The cooked shell joints are leaves; the other end of the shaft is on the animated W_Top. */
        ray_drill_shell_pose(p, s, c->inv_bind[root], rot, skin[root]);
        return;
    }
    /* Legacy banks keep the previous animated depth and additive pitch. */
    const float *inv = c->inv_bind[root], *m = skin[root];
    float pivot[3], at[3];
    for (int axis = 0; axis < 3; axis++)
        pivot[axis] = -(inv[9] * inv[axis * 3] + inv[10] * inv[axis * 3 + 1] + inv[11] * inv[axis * 3 + 2]);
    for (int j = 0; j < 3; j++) at[j] = pivot[0] * m[j] + pivot[1] * m[3 + j] + pivot[2] * m[6 + j] + m[9 + j];
    /* player_model's rotation (orthonormal): world = at * R + t, so model = (world - t) * R^T */
    float world[3];
    for (int j = 0; j < 3; j++) world[j] = at[0] * rot[j] + at[1] * rot[3 + j] + at[2] * rot[6 + j];
    const float rel[3] = {world[0], s->pos[1] - p->y, s->pos[2] - p->z};
    float delta[3];
    for (int i = 0; i < 3; i++)
        delta[i] = rel[0] * rot[i * 3] + rel[1] * rot[i * 3 + 1] + rel[2] * rot[i * 3 + 2] - at[i];
    const float pitch = s->pitch, cp = cosf(pitch), sp = sinf(pitch);
    const int forward = p->ladder < 0 ? 1 : 0;
    const float sign = p->ladder < 0 ? 1.0f : -(float)p->facing;
    for (uint32_t b = 0; b < c->bone_count; b++) {
        if (!(c->bone_flags[b] & flag)) continue;
        float *bone = skin[b];
        for (int row = 0; row < 12; row += 3) {
            const float y = bone[row + forward] - (row == 9 ? at[forward] : 0.0f);
            const float z = bone[row + 2] - (row == 9 ? at[2] : 0.0f);
            bone[row + forward] += (cp - 1.0f) * y - sign * sp * z;
            bone[row + 2] += (cp - 1.0f) * z + sign * sp * y;
        }
        for (int j = 0; j < 3; j++) bone[9 + j] += delta[j];
    }
}

void player_scarf_pose(const Player *p, const Character *c, float (*skin)[12]) {
    static float chain[256][12];
    static int depth[256];
    if (!p->scarf_ready || !c->bone_flags || c->bone_count > 256) return;
    for (uint32_t b = 0; b < c->bone_count; b++) {
        if (!(c->bone_flags[b] & BONE_SCARF)) continue;
        const int parent = c->parents[b];
        const int linked = parent >= 0 && (c->bone_flags[parent] & BONE_SCARF);
        depth[b] = linked ? depth[parent] + 1 : 0;
        const float angle = depth[b] < 3 ? p->scarf[depth[b]] : 0.0f, cs = cosf(angle), sn = sinf(angle);
        /* Bind-space rotation about the mesh X axis through the joint (row vectors: v' = v * r). */
        const float *inv = c->inv_bind[b];
        float pivot[3];
        for (int axis = 0; axis < 3; axis++)
            pivot[axis] = -(inv[9] * inv[axis * 3] + inv[10] * inv[axis * 3 + 1] + inv[11] * inv[axis * 3 + 2]);
        const float r[12] = {1, 0, 0, 0, cs, sn, 0, -sn, cs, 0, pivot[1] - (pivot[1] * cs - pivot[2] * sn),
                             pivot[2] - (pivot[1] * sn + pivot[2] * cs)};
        const float *next = linked ? chain[parent] : NULL;
        for (int row = 0; row < 4; row++)
            for (int col = 0; col < 3; col++)
                chain[b][row * 3 + col] = !next ? r[row * 3 + col] :
                    r[row * 3] * next[col] + r[row * 3 + 1] * next[3 + col] + r[row * 3 + 2] * next[6 + col] +
                    (row == 3 ? next[9 + col] : 0.0f);
        float m[12];
        memcpy(m, skin[b], sizeof(m));
        for (int row = 0; row < 4; row++)
            for (int col = 0; col < 3; col++)
                skin[b][row * 3 + col] = chain[b][row * 3] * m[col] + chain[b][row * 3 + 1] * m[3 + col] +
                                         chain[b][row * 3 + 2] * m[6 + col] + (row == 3 ? m[9 + col] : 0.0f);
    }
}

void player_model(const Player *p, const Level *level, float out[12]) {
    player_model_rotation(p, out);
    out[9] = level->plane_x;
    out[10] = p->y;
    out[11] = p->z;
}
