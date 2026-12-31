#ifndef MN9_BOSS_BS04_H
#define MN9_BOSS_BS04_H
/* Seismic (MN9Bs04Pawn, Bs04_Archetype), the Mine boss in Map07_Mine08's arena, after the class script's state
   table (BS04StateNameTbl; states here are BS04_S(StateNo)) and the state code's FinishAnim / Sleep timings:
   - SetupActionPatterns / GetNextActionNo: the first action is HPunch (16); a weakening at or below half Health books
     FieldChange (28); otherwise a bag of HPunch (MaxContinue 2), Rush (34) and BackStep (43) drawn at random, each
     draw leaving the bag (a repeat of the previous action uses up one continue) until it refills;
   - StateStay: turns (TurnStart / TurnEnd) when Beck is behind (CheckTurn), else the next action at once;
   - HPunch: jump herald, a jump onto Beck (Velocity.Y = (target - Y) * 2, JumpHeight 2400) until over the point or
     falling, a hover (HPunchHerald + HPunchAttackHeraldTime), the slam (gravity x HPunchGravity) whose landing shakes
     the camera and drops blocks (SetBlockFallType 0: together; 1: column after column, and a block to catch),
     LandingAttack + HPunchAttackRigidityTime, HPunchReturn, HPunchAttackAfterWaitTime;
   - GraspBlock (BlockFallType 1): CreateThrowBlock 700 above, the catch (ThrowBlockCatchDistance), BlockCatch +
     ThrowBlockCatchWaitTime, the throw (ThrowMoveSpeed 2000 along the facing; breaks on Beck or a wall);
   - Rush: caterpillar legs (SetLegMesh) with the front shield, RushMoveSpeed 3000 (AccelRate 2000) for
     RushMoveTime, turning at RushMoveCheckWallDistance from a wall (Normal difficulty: until a wall), back to legs;
   - BackStep + RPunch: a back jump towards the wall behind, drill arms (SetArmMesh), each drill shot at Beck
     (RPunchMoveSpeed 4800, angle clamped to 0..RPunchFiringAngleMax) until it sticks in a wall, both pulled back;
   - FieldChange (at half Health, invincible): a jump to FieldChangchargePoint, the EX slam breaking every block
     (bBlockAllBreak) and dropping the pillars (bFallPillar: MN9Gm50Manager CreateRange 1200 / CreateCount 6).
   MN9Gm50Manager's columns (SetupFallBitFlag: every column but the boss's and one random safe one; Gm50Pawn
   HeraldTime 2, WBlockRatio 30 % double blocks, MaxBlock 5) spawn Gm24_Bs04 blocks (crates kind 4) that only Seismic,
   his drills and the pillars break (MN9Gm24Pawn TackDamage_Bedrock_Bs04 / Touch). Not ported: the hit-back reaction
   and the pillars' collision (the narrowed arena is a pair of walls).
   Start scene (Map07_Mine08 SubSeq_BossBattleStartScene, bs04_scene): CameraActor_1 watches the demo Gm23 drill
   (MN9Gm23Pawn_5 following InterpActor_1) roll in; Seismic drops from Note_2 (AppearingDrillCatchHerald), catches it
   (DrillCatchStart / End, sparks), punches it away (DrillPunch, eff_Explosion_large, InterpData_0's tumble), turns to
   Beck with MS0017, beats the ground after MS0018 (AppearingGroundBeat with MS0019 / MS0020) and, MS0020 done, plays
   AppearingEnd (Appearance1, the card, Appearance2).
   Boss damage rules as the other arena bosses: buster hits fill the weaken accumulation (x.5), at WeakenThreshold
   120 it collapses and a dash absorbs it. */
#include "boss_bs05.h"

#define BS04_HEALTH 600
#define BS04_S(n) (400 + (n))
#define BS04_RADIUS 70.0f           /* CollisionCylinder 70 x 114 */
#define BS04_HEIGHT 228.0f
#define BS04_ARENA_Y0 43052.0f      /* MN9Gm50Manager_1 (y 43952) +- CreateRange 1800 / 2 */
#define BS04_ARENA_Y1 44852.0f
#define BS04_NARROW_Y0 43352.0f     /* after bFallPillar: CreateRange 1200 */
#define BS04_NARROW_Y1 44552.0f
#define BS04_SPAWN_Y 44560.0f       /* Note_3 (SetBossReady) */
#define BS04_SPAWN_Z 688.0f
#define BS04_BECK_Y 43268.8f        /* Note_1 */
/* Map07_Mine_Persistent00: BossKillRoom's teleport destinations are actor centers. */
#define BS04_RETURN_PLAYER_Y 43502.22265625f  /* Note_18 (Beck), Note_71 (Ray) */
#define BS04_RETURN_BECK_Z 594.057556f
#define BS04_RETURN_RAY_Z 693.599976f
#define BS04_RETURN_BOSS_Y 44402.0f           /* Note_12 */
#define BS04_RETURN_BOSS_Z 688.0f
static const float bs04_return_camera[3] = {-841.041809f, 44133.699219f, 711.003906f};  /* CameraActor_2, FOV 45 */
static const float bs04_return_angles[3] = {24, 3057, -101};
#define BS04_BLOCK_Z 1368.0f        /* Gm50Pawn: Location.Z - BlockHeight */
#define BS04_BLOCK_KIND 4           /* stage crates4.bin: Gm24_Archetype.Gm24_Bs04 */
#define BS04_CHARGE_POINT 43800.0f  /* FieldChangchargePoint */
#define BS04_THRESHOLD 120.0f       /* Bs04_Archetype WeakenThreshold */
#define BS04_JUMP 2400.0f           /* HPunchJumpHeight / FieldChangeJumpHeight */
#define BS04_SLAM_GRAVITY 15.0f     /* HPunchGravity / FieldChangeGravity */
#define BS04_RUSH_SPEED 3000.0f
#define BS04_RUSH_ACCEL 2000.0f
#define BS04_RUSH_TIME 3.0f
#define BS04_RUSH_WALL 180.0f
#define BS04_DRILL_SPEED 4800.0f
#define BS04_DRILL_REACH 2400.0f    /* port: a drill that meets no wall stops here */
#define BS04_THROW_SPEED 2000.0f
#define BS04_CATCH_DISTANCE 160.0f
#define BS04_CARD_T 1.16f           /* AppearingEnd: Appearance1 (1.15), BossNotifyState 5, Kismet polls every .01 */
/* Start scene clock: Delay_15, held during AIMoveToActor, then Delay_9 before InterpData_4. */
#define BS04_SCENE_BECK 1.0f        /* Delay_15, then Note_1 */
#define BS04_WALK_TIMEOUT 2.0f     /* allow the scene to continue if Beck is stuck */
#define BS04_SCENE_CAMERA 2.0f      /* CamInterp_1 to CameraActor_1; InterpData_4 (3 s) moves the demo drill */
#define BS04_CAMERA_IN .5f
#define BS04_CAMERA_OUT 1.0f
#define BS04_SCENE_ENTRY 3.5f       /* its Bs04Entry event: BS04NotifyStateNo 1, the drop from Note_2 */
#define BS04_SCENE_CATCH_END 5.0f   /* InterpData_4 done: No 3, bs04_spark at R_weapon, the cutter stops */
#define BS04_SCENE_PUNCH 5.3f       /* Delay_5: No 4 (AppearingDrillPunch) */
#define BS04_SCENE_EXPLODE 5.7f     /* Delay_12: eff_Explosion_large + Gm23 Explo */
#define BS04_SCENE_FLING 5.8f       /* Delay_6: InterpData_0 (1.2 s), then SeqAct_Destroy */
#define BS04_SCENE_TURN 6.8f        /* Delay_7: No 5 (AppearingTurn), the camera returns, MS0017 */
#define BS04_ENTRY_Z 1696.86f       /* Note_2 minus the cylinder's half height */
#define BS04_DRILL_Y 46464.0f       /* InterpActor_1 / MN9Gm23Pawn_5 */
#define BS04_DRILL_Z 768.0f
#define BS04_BEAT_SHAKE .9f         /* Delay_3 -> CameraShake_0 */
#define BS04_BEAT_PILLARS 1.1f     /* Delay_3 + Delay_11 -> first bFall pair */
#define BS04_BEAT_MS20 3.6f       /* plus the two .25 s pair delays and Delay_10 (2 s) */
enum { BS04_TALK_NONE, BS04_TALK_17, BS04_TALK_18, BS04_TALK_19, BS04_TALK_20, BS04_TALK_READY };
enum { BS04_FX_LAND = 1, BS04_FX_IMPACT = 2, BS04_FX_STICK = 4, BS04_FX_DRILL_BLAST = 8 };
enum { BS04_SOCKET_ROOT, BS04_SOCKET_LBLOCK, BS04_SOCKET_RBLOCK, BS04_SOCKET_LDRILL, BS04_SOCKET_RDRILL };

static inline int bs04_can_enter(const Player *player) { return player->y >= BS04_ARENA_Y0 - 200.0f; }

static inline void bs04_se(Bs04Data *d, const char *name) {
    if (d->sound_count < 6) d->sounds[d->sound_count++] = name;
}

/* PlayVoice(n): voice pairs 0/1, 2/3, 4, 5, 6/7, 8/9, 10, 11/12 (MN9_ACV_mic_N_Cue = bs04_voiceN+1). */
static inline void bs04_voice(BossBs05 *boss, int n) {
    static const char *const voices[8][2] = {
        {"bs04_voice1", "bs04_voice2"}, {"bs04_voice3", "bs04_voice4"}, {"bs04_voice5", NULL},
        {"bs04_voice6", NULL}, {"bs04_voice7", "bs04_voice8"}, {"bs04_voice9", "bs04_voice10"},
        {"bs04_voice11", NULL}, {"bs04_voice12", "bs04_voice13"}};
    const char *const *pair = voices[n];
    boss->d4.voice = pair[1] && (bs05_rand(boss) & 1) ? pair[1] : pair[0];
}

static inline void bs04_columns(Bs04Data *d, int narrow) {
    d->column_count = narrow ? 6 : 9;
    d->column_y0 = narrow ? 43452.0f : 43152.0f;  /* Location.Y - CreateRange / 2 + width / 2 */
    for (int k = 0; k < BS04_COLUMNS; k++) {
        d->column_wait[k] = -1.0f;
        for (int n = 0; n < BS04_COLUMN_BLOCKS; n++) d->column_blocks[k][n] = -1;
    }
}

static inline void bs04_init_stage(BossBs05 *boss, const CollisionGrid *grid, const Level *level, const AudioBank *bank) {
    float floor = collide_down(grid, level, BS04_SPAWN_Y, BS04_SPAWN_Z + 200.0f, BS04_SPAWN_Z - 600.0f);
    if (!COLLIDE_HIT_GROUND(floor)) floor = 530.0f;
    float ceiling = collide_up(grid, level, BS04_SPAWN_Y, floor + BS04_HEIGHT + 100.0f, floor + 3000.0f);
    if (!COLLIDE_HIT_CEILING(ceiling)) ceiling = floor + 1100.0f;
    const float arena[4] = {BS04_ARENA_Y0, floor, BS04_ARENA_Y1, ceiling};
    bs05_init(boss, level->plane_x, arena, BS04_SPAWN_Y, bank);
    boss->seismic = 1;
    boss->level = level;
    boss->card_t = BS04_CARD_T;
    Bs04Data *d = &boss->d4;
    d->booking = BS04_S(16);
    d->throw_block = -1;
    d->dash_fx = d->shield_fx = d->spark_fx = d->transform_fx = -1;
    d->scene_spark_fx = -1;
    for (int i = 0; i < BS04_PILLARS; i++) d->pillar_omen_fx[i] = -1;
    d->beat_t = -1.0f;
    boss->facing = 1;  /* BossIdling: SetFaceLR(true), towards the drill */
    for (int k = 0; k < BS04_COLUMNS; k++) d->column_fx[k] = -1;
    bs04_columns(d, 0);
}

static inline void bs04_box(const BossBs05 *boss, float box[4]) {
    box[0] = boss->y - BS04_RADIUS;
    box[1] = boss->z;
    box[2] = boss->y + BS04_RADIUS;
    box[3] = boss->z + BS04_HEIGHT;
}

static inline float bs04_wall(const BossBs05 *boss, int side) {
    const int narrow = boss->d4.fall_pillar;
    return side > 0 ? (narrow ? BS04_NARROW_Y1 : boss->arena[2]) : (narrow ? BS04_NARROW_Y0 : boss->arena[0]);
}

static inline float bs04_limit(const BossBs05 *boss, float y) {
    return fmaxf(bs04_wall(boss, -1) + BS04_RADIUS, fminf(bs04_wall(boss, 1) - BS04_RADIUS, y));
}

static inline int bs04_hittable(const BossBs05 *boss) {
    return boss->state != BS05_WEAK && boss->state != BS05_DYING && boss->state != BS05_INTRO &&
           boss->state != BS05_DEAD && boss->state != BS04_S(57) && boss->invincible <= 0;
}

/* CheckTurn: Beck on the side it turns its back on. */
static inline int bs04_behind(const BossBs05 *boss, const Player *player) {
    return (boss->facing < 0) == (player->y >= boss->y);
}

/* SetupActionPatterns + GetNextActionNo. */
static inline int bs04_next_action(BossBs05 *boss) {
    Bs04Data *d = &boss->d4;
    if (d->booking) {
        const int booked = d->booking;
        d->booking = 0;
        d->history = booked;
        d->bag_count = 0;
        return booked;
    }
    if (d->bag_count <= 0) {
        static const int states[3] = {BS04_S(16), BS04_S(34), BS04_S(43)};
        static const int continues[3] = {2, 1, 1};  /* MaxContinueActionCount (Bs04_Archetype [0] = 2) */
        for (int k = 0; k < 3; k++) d->bag[k] = states[k], d->bag_continue[k] = continues[k];
        d->bag_count = 3;
    }
    const int index = (int)(bs05_rand(boss) % (unsigned)d->bag_count);
    const int next = d->bag[index];
    if (next == d->history && --d->bag_continue[index] > 0) {
        d->history = next;
        return next;
    }
    d->bag[index] = d->bag[--d->bag_count];
    d->bag_continue[index] = d->bag_continue[d->bag_count];
    d->history = next;
    return next;
}

/* Reset: legs, arms, drills, shield and the throw block back to normal. */
static inline void bs04_reset_parts(BossBs05 *boss) {
    Bs04Data *d = &boss->d4;
    d->drill = d->cat = d->invincible = 0;
    d->rpunch_ext[0] = d->rpunch_ext[1] = 0;
    d->rpunch_stuck = 0;
    if (d->throw_block >= 0 && boss->crates) crates_break(boss->crates, boss->grid, d->throw_block);
    d->throw_block = -1;
}

static inline void bs04_state(BossBs05 *boss, int state) {
    bs05_state(boss, state);
    boss->d4.rpunch_check = 0;
}

static inline void bs04_begin_action(BossBs05 *boss, const Player *player) {
    boss->vy = boss->vz = 0;
    if (bs04_behind(boss, player)) bs04_state(boss, BS04_S(55));
    else bs04_state(boss, bs04_next_action(boss));
}

static inline int bs04_block_alive(const BossBs05 *boss, int index) {
    return boss->crates && index >= 0 && index < boss->crates->count && boss->crates->c[index].alive &&
           boss->crates->c[index].kind == BS04_BLOCK_KIND;
}

/* MN9Gm50Manager.BlocksFall: SetupFallBitFlag, then each falling column's herald (FallType 1 staggers them). */
static inline void bs04_blocks_fall(BossBs05 *boss, int type) {
    Bs04Data *d = &boss->d4;
    const int n = d->column_count;
    unsigned bits = 0, safe[BS04_COLUMNS];
    int safe_count = 0;
    for (int k = 0; k < n; k++)
        if (fabsf(d->column_y0 + 200.0f * k - boss->y) >= 100.0f + BS04_RADIUS) safe[safe_count++] = (unsigned)k;
    for (int k = 0; k < safe_count; k++) bits |= 1u << safe[k];
    if (safe_count > 0) bits &= ~(1u << safe[bs05_rand(boss) % (unsigned)safe_count]);
    float lag = 0.0f;
    for (int k = 0; k < n; k++) {
        if (!(bits >> k & 1u) || d->column_wait[k] >= 0.0f) continue;
        if (type == 1) lag += 2.0f * (float)(bs05_rand(boss) % 1000u) / 1000.0f + 1.0f;  /* SetupTimeLag */
        d->column_wait[k] = lag + 2.0f;  /* HeraldWaitTime + HeraldTime */
    }
    d->time_lag = lag;
}

static inline void bs04_break_blocks(BossBs05 *boss) {
    Bs04Data *d = &boss->d4;
    for (int k = 0; k < BS04_COLUMNS; k++)
        for (int n = 0; n < BS04_COLUMN_BLOCKS; n++) {
            if (bs04_block_alive(boss, d->column_blocks[k][n])) crates_break(boss->crates, boss->grid, d->column_blocks[k][n]);
            d->column_blocks[k][n] = -1;
        }
}

/* Gm50Pawn.CreateBlock: one block (WBlockRatio 30: two), the oldest beyond MaxBlock killed. */
static inline void bs04_create_blocks(BossBs05 *boss, int column) {
    Bs04Data *d = &boss->d4;
    if (!boss->crates || !boss->grid) return;
    const int count = bs05_rand(boss) % 100u < 30u ? 2 : 1;
    for (int k = 0; k < count; k++) {
        const float at[3] = {boss->plane_x, d->column_y0 + 200.0f * column, BS04_BLOCK_Z + 200.0f * k};
        const int index = crates_spawn(boss->crates, boss->grid, BS04_BLOCK_KIND, at);
        if (index < 0) return;
        int *slots = d->column_blocks[column];
        int n = 0;
        while (n < BS04_COLUMN_BLOCKS && bs04_block_alive(boss, slots[n])) n++;
        if (n == BS04_COLUMN_BLOCKS) {
            crates_break(boss->crates, boss->grid, slots[0]);
            memmove(slots, slots + 1, sizeof(int) * (BS04_COLUMN_BLOCKS - 1));
            n = BS04_COLUMN_BLOCKS - 1;
        }
        slots[n] = index;
    }
}

/* Gm24 Touch / TackDamage_Bedrock_Bs04: Seismic, his body / shield and his drills break the blocks they meet. */
static inline void bs04_touch_blocks(BossBs05 *boss, const float box[4]) {
    if (!boss->crates) return;
    for (int i = boss->crates->placed; i < boss->crates->count; i++) {
        const Crate *c = &boss->crates->c[i];
        if (!c->alive || c->held || c->kind != BS04_BLOCK_KIND) continue;
        const CrateKind *k = &boss->crates->kinds[c->kind];
        if (box[0] < c->y + k->half_width && box[2] > c->y - k->half_width && box[1] < c->z + k->top &&
            box[3] > c->z + k->bottom)
            crates_break(boss->crates, boss->grid, i);
    }
}

/* The drill's head: shoulder height, extended along its firing angle. */
static inline void bs04_drill_head(const BossBs05 *boss, int lr, float out[2]) {
    const Bs04Data *d = &boss->d4;
    const float radians = d->rpunch_angle * .017453293f, ext = d->rpunch_ext[lr];
    float base[2] = {boss->y + boss->facing * 90.0f, boss->z + 170.0f};
    const int socket = lr ? BS04_SOCKET_RDRILL : BS04_SOCKET_LDRILL;
    if (d->sockets_valid) base[0] = d->sockets[socket][1], base[1] = d->sockets[socket][2];
    out[0] = base[0] + boss->facing * cosf(radians) * ext;
    out[1] = base[1] - sinf(radians) * ext;
}

static inline void bs04_shots(BossBs05 *boss, Player *player) {
    float box[4];
    bs04_box(boss, box);
    const Bs04Data *d = &boss->d4;
    if (bs04_hittable(boss) && !d->invincible && !d->cat)
        player_add_ray_boss_target(player, PLAYER_TARGET_BOSS, box);
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &player->shots[index];
        if (!player_shot_can_contact(shot)) { boss->shot_hits &= ~(UINT64_C(1) << index); continue; }
        /* SetInvincibility (HitShield) and the rush's front shield (MN9Shell_Bs04Shield on 'Shield') */
        const int shielded = d->invincible || (d->cat && shot->dir == -boss->facing);
        if (shot->kind != SHOT_BUSTER) {
            const int damage = player_shot_boss_part(player, index, box, 20.0f, PLAYER_TARGET_BOSS, !shielded);
            if (damage && bs04_hittable(boss) && !shielded) boss->weaken += boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS04, player, shot)), boss->flash = .08f;
            continue;
        }
        if (!shot->swept || (boss->shot_hits >> index & 1u) || !player_shot_before_wall(shot, box)) continue;
        if (fmaxf(shot->previous_y, shot->pos[1]) < box[0] - 20 || fminf(shot->previous_y, shot->pos[1]) > box[2] + 20 ||
            shot->pos[2] < box[1] - 20 || shot->pos[2] > box[3] + 20) continue;
        const int damage = player_shot_damage(shot);
        const float entry = shot->dir > 0 ? box[0] : box[2];
        if (shot->powered && !shielded) {
            boss->shot_hits |= UINT64_C(1) << index;
            player_shot_impact(player, index, entry, shot->pos[2]);
        } else {
            shot->pos[1] = entry;
            player_shot_hit(player, index);
        }
        if (bs04_hittable(boss) && !shielded) boss->weaken += boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS04, player, shot)), boss->flash = .08f;
    }
    float attack[4];
    if (!player->attack.boss_hit && player_attack_box(player, attack) && bs04_hittable(boss) &&
        (!d->invincible || player_attack_tackle(player)) && attack[0] < box[2] && attack[2] > box[0] && attack[1] < box[3] && attack[3] > box[1]) {
        player->attack.boss_hit = 1;
        if (d->invincible) {  /* HitShield */
            player_ray_tackle_bump(player);
            return;
        }
        boss->weaken += boss_scaled_damage(player_attack_damage(player), boss_attack_rate(&BOSS_RATES_BS04, player));
        if (boss->weaken < BS04_THRESHOLD) player_ray_tackle_bump(player);
        if (!(d->cat && player->facing == -boss->facing))
            player_boss_attack_struck(player, PLAYER_TARGET_BOSS, box);
        boss->flash = .08f;
    }
}

static inline void bs04_hurt(BossBs05 *boss, Player *player, const float box[4], int damage) {
    float player_bounds[4];
    player_box(player, player_bounds);
    if (player->dead_time <= 0 && player_vulnerable(player) && player_bounds[0] < box[2] && player_bounds[2] > box[0] &&
        player_bounds[1] < box[3] && player_bounds[3] > box[1])
        player_hurt_combat(player, damage, boss->y);
}

/* A jump (Velocity.Y, JumpHeight) inside the arena; returns 1 on landing. Ceiling clamps the rise. */
static inline int bs04_fall(BossBs05 *boss, float gravity, float dt) {
    boss->vz -= gravity * dt;
    boss->y = bs04_limit(boss, boss->y + boss->vy * dt);
    boss->z += boss->vz * dt;
    if (boss->z + BS04_HEIGHT > boss->arena[3]) boss->z = boss->arena[3] - BS04_HEIGHT, boss->vz = fminf(boss->vz, 0);
    if (boss->z <= boss->arena[1] && boss->vz <= 0) {
        boss->z = boss->arena[1];
        boss->vz = boss->vy = 0;
        return 1;
    }
    return 0;
}

/* SetupMoveHPunchJump / SetupMoveFieldChangeJump / SetupMoveBackStep, StartJump. */
static inline void bs04_jump(BossBs05 *boss, float target, float height) {
    boss->d4.land_point = target;
    boss->vy = (target - boss->y) * 2.0f;
    boss->vz = height;
    boss->z += 1.0f;
}

/* The landing of a slam: LandedEffect, camera shake, the fall SE. */
static inline void bs04_slam(BossBs05 *boss) {
    Bs04Data *d = &boss->d4;
    d->fx_events |= BS04_FX_LAND | BS04_FX_IMPACT;
    d->shake = .5f;
    bs04_se(d, "bs04_fall_attack");
}

static inline void bs04_pillars(BossBs05 *boss, Player *player) {
    Bs04Data *d = &boss->d4;
    d->fall_pillar = 1;
    bs04_break_blocks(boss);
    bs04_columns(d, 1);
    if (boss->crates && boss->grid) {
        const float walls[2][4] = {{BS04_NARROW_Y0 - 64.0f, boss->arena[1] - 400.0f, BS04_NARROW_Y0, boss->arena[3] + 800.0f},
                                   {BS04_NARROW_Y1, boss->arena[1] - 400.0f, BS04_NARROW_Y1 + 64.0f, boss->arena[3] + 800.0f}};
        crates_set_walls(boss->crates, boss->grid, walls, 2);
    }
    /* the pillars come down where Beck stood: push him inside */
    if (player->y < BS04_NARROW_Y0 + 40.0f) player->y = BS04_NARROW_Y0 + 40.0f;
    if (player->y > BS04_NARROW_Y1 - 40.0f) player->y = BS04_NARROW_Y1 - 40.0f;
    boss->y = bs04_limit(boss, boss->y);
}

static inline void bs04_update_blocks(BossBs05 *boss, float dt) {
    Bs04Data *d = &boss->d4;
    d->time_lag = fmaxf(0.0f, d->time_lag - dt);
    for (int k = 0; k < d->column_count; k++) {
        if (d->column_wait[k] < 0.0f) continue;
        d->column_wait[k] -= dt;
        if (d->column_wait[k] <= 0.0f) {
            d->column_wait[k] = -1.0f;
            bs04_create_blocks(boss, k);
        }
    }
}

/* The throw block: falls from 700 above (PHYS_Falling) into the hands, rides 'L_Block' / 'R_Block', flies at
   ThrowMoveSpeed until it meets Beck (Damage 2) or a wall. */
static inline void bs04_update_throw(BossBs05 *boss, Player *player, float dt) {
    Bs04Data *d = &boss->d4;
    if (d->throw_block < 0) return;
    if (!bs04_block_alive(boss, d->throw_block)) {
        d->throw_block = -1;
        return;
    }
    Crate *c = &boss->crates->c[d->throw_block];
    const CrateKind *kind = &boss->crates->kinds[c->kind];
    const int socket = boss->facing < 0 ? BS04_SOCKET_LBLOCK : BS04_SOCKET_RBLOCK;
    const float hand_y = d->sockets_valid ? d->sockets[socket][1] : boss->y + boss->facing * 40.0f;
    const float hand_z = d->sockets_valid ? d->sockets[socket][2] : boss->z + 260.0f;
    if (d->throw_state == 0) {
        d->throw_vz -= BS05_GRAVITY * dt;
        c->z += d->throw_vz * dt;
        if (c->z + kind->bottom <= boss->arena[1]) {
            c->z = boss->arena[1] - kind->bottom;
            d->throw_vz = 0;
        }
    } else if (d->throw_state == 1) {
        c->y = hand_y;
        c->z = hand_z;
    } else {
        c->y += d->throw_dir * BS04_THROW_SPEED * dt;
        const float box[4] = {c->y - kind->half_width, c->z + kind->bottom, c->y + kind->half_width, c->z + kind->top};
        float player_bounds[4];
        player_box(player, player_bounds);
        const int hit = player->dead_time <= 0 && player_bounds[0] < box[2] && player_bounds[2] > box[0] &&
                        player_bounds[1] < box[3] && player_bounds[3] > box[1];
        if (hit && player_vulnerable(player)) player_hurt_combat(player, 2, c->y);
        if (hit || c->y < bs04_wall(boss, -1) + kind->half_width || c->y > bs04_wall(boss, 1) - kind->half_width) {
            crates_break(boss->crates, boss->grid, d->throw_block);
            d->throw_block = -1;
        }
    }
}

static inline int bs04_walking(const BossBs05 *boss, const Player *player) {
    return boss->state == BS05_INTRO && boss->intro_t < 0 && boss->walk_in &&
           boss->d4.scene_t == BS04_SCENE_BECK && player->y < BS04_BECK_Y;
}

static inline void bs04_close_entrance(BossBs05 *boss) {
    if (!boss->walk_in) return;
    boss->walk_in = 0;
    bs05_arena_walls(boss);
}

/* Delay_9 starts on AIMoveToActor's Finished output, not when Beck starts walking. */
static inline int bs04_approach_holds_scene(BossBs05 *boss, Player *player, float dt) {
    Bs04Data *d = &boss->d4;
    if (!boss->walk_in || d->scene_t > BS04_SCENE_BECK || d->scene_t + dt < BS04_SCENE_BECK) return 0;
    if (player->y >= BS04_BECK_Y && player->grounded) {
        player->vy = 0;
        player->facing = 1;
        bs04_close_entrance(boss);
        return 0;
    }
    if (d->scene_t == BS04_SCENE_BECK) d->walk_t += dt;
    d->scene_t = BS04_SCENE_BECK;
    return d->walk_t < BS04_WALK_TIMEOUT;
}

static inline void bs04_place_beck(const BossBs05 *boss, Player *player) {
    player->y = player->previous_y = BS04_BECK_Y;
    player->z = player->previous_z = boss->arena[1];
    player->vy = player->vz = 0;
    player->grounded = player->facing = 1;
}

/* The start scene's timed steps up to MS0017; AppearingGroundBeat after MS0018 ends. */
static inline void bs04_scene(BossBs05 *boss, float dt) {
    Bs04Data *d = &boss->d4;
    const float before = d->scene_t, t = d->scene_t += dt;
#define BS04_PASSED(at) (before < (at) && t >= (at))
    if (t < BS04_SCENE_ENTRY) return;
    if (BS04_PASSED(BS04_SCENE_ENTRY)) {
        boss->y = BS04_SPAWN_Y;
        boss->z = BS04_ENTRY_Z;
        boss->vy = boss->vz = 0;
    }
    if (d->scene_land <= 0) {
        if (bs04_fall(boss, BS05_GRAVITY, dt)) {  /* AppearingDrillCatchHerald.Landed: PlaySE(12) */
            d->scene_land = t;
            bs04_se(d, "bs04_land");
        }
        return;
    }
    if (BS04_PASSED(BS04_SCENE_PUNCH)) bs04_se(d, "bs04_arms_rolling");  /* AppearingDrillPunch: PlaySE(10) */
    if (BS04_PASSED(BS04_SCENE_EXPLODE)) {
        d->fx_events |= BS04_FX_DRILL_BLAST;
        bs04_se(d, "gm23_explode");
    }
    if (BS04_PASSED(BS04_SCENE_TURN)) bs04_se(d, "bs04_foot");  /* AppearingTurn.PlayFootStepSound */
    if (BS04_PASSED(BS04_SCENE_TURN + .3167f)) boss->facing = -1;
#undef BS04_PASSED
}

/* The scene's clip until AppearingEnd; 0 while Seismic is not there yet. */
static inline int bs04_scene_pose(const BossBs05 *boss, const char **clip, float *time, int *loop) {
    const Bs04Data *d = &boss->d4;
    const float s = d->scene_t;
    *loop = 0;
    if (s < BS04_SCENE_ENTRY) return 0;
    if (d->scene_land <= 0) *clip = "Bs04_JumpDown", *time = 0;
    else if (d->beat_t >= 0) {  /* MN9AnimBlendByFlow_2: Herald, Beat, Return, Stay */
        const float b = d->beat_t;
        if (b < .8167f) *clip = "Bs04_AppGroundBeatHerald", *time = b;
        else if (b < 3.4667f) *clip = "Bs04_AppGroundBeat", *time = b - .8167f;
        else if (b < 4.2334f) *clip = "Bs04_AppGroundBeatReturn", *time = b - 3.4667f;
        else *clip = "Bs04_Stay", *time = b - 4.2334f, *loop = 1;
    } else if (s >= BS04_SCENE_TURN + .6334f) *clip = "Bs04_Stay", *time = s - BS04_SCENE_TURN - .6334f, *loop = 1;
    else if (s >= BS04_SCENE_TURN + .3167f) *clip = "Bs04_ReversionSecond", *time = s - BS04_SCENE_TURN - .3167f;
    else if (s >= BS04_SCENE_TURN) *clip = "Bs04_ReversionFirst", *time = s - BS04_SCENE_TURN;
    else if (s >= BS04_SCENE_PUNCH + .4667f)  /* MN9AnimBlendByFlow_1: Herald, Punch */
        *clip = "Bs04_AppDrillPunch", *time = fminf(s - BS04_SCENE_PUNCH - .4667f, .9167f);
    else if (s >= BS04_SCENE_PUNCH) *clip = "Bs04_AppDrillPunchHerald", *time = s - BS04_SCENE_PUNCH;
    else if (s >= BS04_SCENE_CATCH_END) *clip = "Bs04_AppDrillCatchEnd", *time = fminf(s - BS04_SCENE_CATCH_END, .4833f);
    else *clip = "Bs04_AppDrillCatchHerald", *time = fminf(s - d->scene_land, .3167f);
    return 1;
}

/* FInterpCurve's Hermite segment (tangents per second, span the key distance). */
static inline float bs04_hermite(float p0, float m0, float p1, float m1, float u, float span) {
    const float u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * p0 + (u3 - 2 * u2 + u) * span * m0 + (-2 * u3 + 3 * u2) * p1 + (u3 - u2) * span * m1;
}

/* InterpActor_1's InterpData_0 (IMF_RelativeToInitial, CIM_CurveAuto): the punched drill's offset and Euler
   (roll, pitch, yaw in degrees). */
static inline void bs04_drill_tumble(float t, float offset[3], float euler[3]) {
    static const float keys[5] = {0, .5f, .70141637f, .97554666f, 1.2f};
    static const float pos[5][3] = {{0, 0, 0}, {-896.0f, 635.191f, 42.784f}, {-1328.0f, 918.625f, -67.734f},
                                    {-1675.492f, 1111.426f, -468.702f}, {-1891.706f, 1215.59f, -1026.212f}};
    static const float pos_tangent[5][3] = {{0, 0, 0}, {-1893.312f, 1309.672f, -96.567f},
                                            {-1639.149f, 1001.446f, -1075.576f}, {-1130.615f, 595.617f, -1922.402f},
                                            {0, 0, 0}};
    static const float rot[5][3] = {{0, 0, 0}, {45.0f, 0, 0}, {62.051f, -9.756f, -.791f},
                                    {75.959f, -6.086f, -2.966f}, {86.792f, -8.635f, .11f}};
    static const float rot_tangent[5][3] = {{0, 0, 0}, {88.465f, -13.909f, -1.128f}, {65.103f, -12.799f, -6.238f},
                                            {49.623f, 2.248f, 1.807f}, {0, 0, 0}};
    t = fminf(fmaxf(t, 0), keys[4]);
    int k = 0;
    while (k < 3 && t > keys[k + 1]) k++;
    const float span = keys[k + 1] - keys[k], u = (t - keys[k]) / span;
    for (int axis = 0; axis < 3; axis++) {
        offset[axis] = bs04_hermite(pos[k][axis], pos_tangent[k][axis], pos[k + 1][axis], pos_tangent[k + 1][axis], u, span);
        euler[axis] = bs04_hermite(rot[k][axis], rot_tangent[k][axis], rot[k + 1][axis], rot_tangent[k + 1][axis], u, span);
    }
}

/* The demo drill (helper slot 1, the Gm23 model): InterpData_4 (-1376 Y in 3 s), InterpData_2 (-38 Y in .3 s), the
   tumble, gone at its end. Same mesh axes as the route Gm23 (mine_machine_rows), Translation Z -192. */
static inline int bs04_drill_pose(const BossBs05 *boss, float model[12], float *time) {
    const float s = boss->d4.scene_t;
    if (!boss->seismic || boss->state != BS05_INTRO || boss->intro_t >= 0 || s >= BS04_SCENE_FLING + 1.2f) return 0;
    float pos[3] = {boss->plane_x, BS04_DRILL_Y, BS04_DRILL_Z}, euler[3] = {0, 0, 0}, offset[3];
    pos[1] -= 1376.035f * fminf(fmaxf(s - BS04_SCENE_CAMERA, 0) / 3.0f, 1);
    pos[1] -= 38.43f * fminf(fmaxf(s - BS04_SCENE_CATCH_END, 0) / .3f, 1);
    if (s > BS04_SCENE_FLING) {
        bs04_drill_tumble(s - BS04_SCENE_FLING, offset, euler);
        for (int axis = 0; axis < 3; axis++) pos[axis] += offset[axis];
    }
    const float k = .017453293f, roll = euler[0] * k, pitch = euler[1] * k, yaw = euler[2] * k;
    const float sr = sinf(roll), cr = cosf(roll), sp = sinf(pitch), cp = cosf(pitch), sy = sinf(yaw), cy = cosf(yaw);
    const float x[3] = {cp * cy, cp * sy, sp};  /* FRotationMatrix axes */
    const float y[3] = {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp};
    const float z[3] = {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp};
    const float m[12] = {-x[0], -x[1], -x[2], -y[0], -y[1], -y[2], z[0], z[1], z[2],
                         pos[0] - 192.0f * z[0], pos[1] - 192.0f * z[1], pos[2] - 192.0f * z[2]};
    memcpy(model, m, sizeof(m));
    /* Gm23_Rotation at the route drills' AnimSpeedRate 4, winding down after the punch */
    const float wind = fminf(fmaxf(s - BS04_SCENE_PUNCH, 0), .4f);
    *time = 4.0f * (fminf(s, BS04_SCENE_PUNCH) + wind - wind * wind / .8f);
    return 1;
}

/* Map07_Mine08's Gm49 pillars. Actor yaw and mesh RotOrigin cancel; Origin Z = -CollisionHeight.
   Gm49Demo0..5 are cued in pairs after the ground beat. Gm49Left/Right stay up until FieldChange. */
#define BS04_PILLAR_HEIGHT 600.0f
#define BS04_PILLAR_SPEED 800.0f
#define BS04_PILLAR_OMEN 3.0f
static const float bs04_pillar_at[BS04_PILLARS][3] = {
    {0, 42864, 2576}, {0, 43190, 2576}, {0, 44730, 2576}, {0, 45024, 2576},
    {672, 43344, 2576}, {672, 44560, 2576}, {1056, 43728, 2608}, {1056, 44176, 2608},
};
static const int bs04_pillar_pair[BS04_PILLARS] = {2, -1, -1, 2, 1, 1, 0, 0};

static inline float bs04_pillar_elapsed(const BossBs05 *boss, int i) {
    const int pair = bs04_pillar_pair[i];
    if (boss->state == BS05_IDLE) return -1;
    if (pair < 0)  /* FieldChange keeps the port's immediate narrow-arena transition. */
        return boss->d4.fall_pillar ? BS04_PILLAR_OMEN + boss->d4.pillar_t : -1;
    if (boss->d7.card_skipped) return -1;
    return boss->d4.beat_t - (BS04_BEAT_PILLARS + .25f * pair);
}

static inline float bs04_pillar_fall_duration(const BossBs05 *boss, int i) {
    return fmaxf(0, bs04_pillar_at[i][2] - BS04_PILLAR_HEIGHT - boss->arena[1]) / BS04_PILLAR_SPEED;
}

static inline int bs04_pillar_model(const BossBs05 *boss, int i, float model[12]) {
    if (!boss->seismic || i < 0 || i >= BS04_PILLARS) return 0;
    const float *at = bs04_pillar_at[i];
    const float duration = bs04_pillar_fall_duration(boss, i);
    /* SetBossReady sets bSetGround on the six demo pillars when the scene is skipped. */
    const float fall = boss->d7.card_skipped && bs04_pillar_pair[i] >= 0 ? duration :
                       fminf(fmaxf(0, bs04_pillar_elapsed(boss, i) - BS04_PILLAR_OMEN), duration);
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, at[0], at[1], at[2] - BS04_PILLAR_HEIGHT - BS04_PILLAR_SPEED * fall};
    memcpy(model, m, sizeof(m));
    return 1;
}

static inline void bs04_pillar_update(BossBs05 *boss) {
    Bs04Data *d = &boss->d4;
    unsigned starting = 0, landing = 0;
    for (int i = 0; i < BS04_PILLARS; i++) {
        const float t = bs04_pillar_elapsed(boss, i) - BS04_PILLAR_OMEN;
        if (t < 0) continue;
        const unsigned bit = 1u << i;
        if (!(d->pillar_started & bit)) starting |= bit;
        if (!(d->pillar_landed & bit) && t >= bs04_pillar_fall_duration(boss, i)) landing |= bit;
    }
    d->pillar_started |= starting;
    d->pillar_landed |= landing;
    d->pillar_land_fx |= landing;
    if (starting) bs04_se(d, "gm49_falling");
    if (landing) {
        bs04_se(d, "gm49_fall");
        d->shake = .5f;
    }
}

static inline int bs04_pillar_pose(const BossBs05 *boss, const Character *c, int i, float (*skin)[12]) {
    const int rotation = character_clip(c, "Gm49_Rotation");
    if (rotation < 0) return 0;
    const float t = bs04_pillar_elapsed(boss, i);
    const int rolling = t >= 0 && t - BS04_PILLAR_OMEN < bs04_pillar_fall_duration(boss, i);
    const AnimLayer drill = {rotation, rolling ? t : 0, 1};
    /* PostBeginPlay randomizes each lamp's initial frame. Stable offsets keep them out of phase on retries too. */
    const AnimLayer lamp = {character_clip(c, "Gm49_RotationLight"), boss->t + .381966f * i, 1};
    character_pose(c, NULL, &drill, 1, &lamp, 1, BONE_GM49_LAMP, skin);
    return 1;
}

static inline int bs04_update(BossBs05 *boss, Player *player, Enemies *enemies, AudioMixer *mixer, int *health,
                              float dt) {
    (void)mixer, (void)enemies;
    Bs04Data *d = &boss->d4;
    boss->absorb_level = -1;
    boss->slow_t = fmaxf(0, boss->slow_t - dt);
    if (boss->slow_delay > 0 && (boss->slow_delay -= dt) <= 0) boss->slow_t = .01f;
    if (boss->xel_life > 0) {
        boss->xel_life = fmaxf(0, boss->xel_life - dt);
        boss->xel_speed += 4000 * dt;
        const float dy = player->y - boss->xel_pos[1], dz = player->z + 64 - boss->xel_pos[2];
        const float distance = sqrtf(dy * dy + dz * dz);
        const float fraction = distance > 0 ? fminf(1, boss->xel_speed * dt / distance) : 1;
        boss->xel_pos[1] += dy * fraction;
        boss->xel_pos[2] += dz * fraction;
        if (fraction == 1) { boss->xel_life = 0; boss->slow_delay = .01f; }
    }
    d->shake = fmaxf(0, d->shake - dt);
    if (d->fall_pillar) d->pillar_t += dt;
    if (!bs05_active(boss)) return 0;
    if (d->beat_t >= 0 && !boss->d7.card_skipped) {
        const float beat = d->beat_t;
        d->beat_t += dt;
        if (beat < .8167f && d->beat_t >= .8167f) bs04_se(d, "bs04_ground_beat");
        if (beat < BS04_BEAT_SHAKE && d->beat_t >= BS04_BEAT_SHAKE) d->shake = .5f;
    }
    bs04_pillar_update(boss);
    boss->t += dt;
    boss->state_t += dt;
    boss->flash = fmaxf(0, boss->flash - dt);
    boss->invincible = fmaxf(0, boss->invincible - dt);
    if (boss->state != BS05_INTRO && boss->state != BS05_DYING) boss->fight_t += dt;
    bs04_shots(boss, player);
    bs04_update_blocks(boss, dt);
    bs04_update_throw(boss, player, dt);
    if (boss->weaken >= BS04_THRESHOLD && boss->state != BS05_WEAK && boss->state != BS05_DYING) {
        bs04_reset_parts(boss);
        boss->vy = 0;
        boss->weak_t = 0;
        bs04_state(boss, BS05_WEAK);
    }
    const float t = boss->state_t;
    switch (boss->state) {
    case BS05_INTRO:
        if (boss->intro_t < 0 && !bs04_approach_holds_scene(boss, player, dt)) {
            bs04_scene(boss, dt);
            if (d->scene_t >= BS04_SCENE_TURN + BS04_CAMERA_OUT && d->scene_t >= BS04_SCENE_FLING + 1.2f &&
                d->scene_talk == BS04_TALK_READY) boss->intro_t = 0;
        }
        if (!boss->hold && boss->intro_t >= 0) {
            boss->intro_t += dt;
            if (boss->walk_in && boss->intro_t >= bs05_card_white(boss)) {
                /* A blocked approach leaves the wall open until ShowBossBackground's white cut. */
                boss->intro_t = bs05_card_white(boss);
                bs04_place_beck(boss, player);
                bs04_close_entrance(boss);
            }
            if (boss->intro_t >= bs05_card_end(boss)) {
                boss->facing = -1;  /* BossStartBattle: SetFaceLR(false) */
                bs04_state(boss, BS05_WAIT);
            }
        }
        break;
    case BS05_WAIT:  /* StateStay */
        bs04_begin_action(boss, player);
        break;
    case BS04_S(55):  /* TurnStart: ReversionFirst */
        if (t >= .3167f) {
            boss->facing = -boss->facing;
            bs04_state(boss, BS04_S(56));
        }
        break;
    case BS04_S(56):  /* TurnEnd: ReversionSecond, then GetNextActionNo */
        if (t >= .3167f) bs04_state(boss, bs04_next_action(boss));
        break;
    case BS04_S(16):  /* HPunchJumpHerald */
    case BS04_S(28):  /* FieldChangeJumpHerald (ExModeFlag, SetInvincibility) */
        if (boss->state == BS04_S(28) && t == dt) d->invincible = 1, boss->ex_mode = boss->bat.ex_flag = 1;
        if (t >= .3167f) {
            const int field = boss->state == BS04_S(28);
            bs05_face(boss, player);
            bs04_jump(boss, field ? BS04_CHARGE_POINT : bs04_limit(boss, player->y), BS04_JUMP);
            bs04_se(d, "bs04_jump");
            bs04_voice(boss, 0);
            bs04_state(boss, field ? BS04_S(29) : BS04_S(17));
        }
        break;
    case BS04_S(17):  /* HPunchJumpUp: until over the land point or falling */
    case BS04_S(29): {
        const float before = boss->y;
        bs04_fall(boss, BS05_GRAVITY, dt);
        const int over = (boss->y - d->land_point) * (before - d->land_point) <= 0.0f && boss->vy != 0;
        if (over || boss->vz <= 0) {
            boss->vy = boss->vz = 0;
            bs04_state(boss, boss->state == BS04_S(29) ? BS04_S(30) : BS04_S(18));
            if (boss->state == BS04_S(30)) bs04_se(d, "bs04_arms_rolling");
        }
        break;
    }
    case BS04_S(18):  /* HPunchJumpUpStay: PHYS_Flying, HPunchHerald, HPunchAttackHeraldTime */
        if (t >= .3167f + .15f) {
            bs04_voice(boss, 1);
            bs04_state(boss, BS04_S(19));
        }
        break;
    case BS04_S(30):  /* FieldChangeJumpUpCharge: EXHerald */
        if (t >= .8167f) {
            bs04_se(d, "bs04_arms_raise");
            bs04_voice(boss, 2);
            bs04_state(boss, BS04_S(31));
        }
        break;
    case BS04_S(19):  /* HPunchAttackDown / FieldChangeAttackDown: gravity x 15 */
    case BS04_S(31):
        if (bs04_fall(boss, BS05_GRAVITY * BS04_SLAM_GRAVITY, dt)) {
            bs04_slam(boss);
            if (boss->state == BS04_S(19)) {
                d->block_type = (int)(bs05_rand(boss) & 1u);  /* SetBlockFallType */
                bs04_blocks_fall(boss, d->block_type);
                bs04_state(boss, BS04_S(20));
            } else {
                bs04_pillars(boss, player);  /* bBlockAllBreak, bFallPillar */
                bs04_state(boss, BS04_S(32));
            }
        }
        break;
    case BS04_S(20):  /* LandingAttack, rigidity, HPunchReturn, after wait; GetNextHPunchAttack */
        if (t >= .7333f + 1.0f + .7f + 1.5f) {
            if (d->block_type == 1) bs04_state(boss, bs04_behind(boss, player) ? BS04_S(21) : BS04_S(23));
            else bs04_state(boss, BS05_WAIT);
        }
        break;
    case BS04_S(21):  /* GraspBlockTurnStart */
        if (t >= .3167f) {
            boss->facing = -boss->facing;
            bs04_state(boss, BS04_S(22));
        }
        break;
    case BS04_S(22):
        if (t >= .3167f) bs04_state(boss, BS04_S(23));
        break;
    case BS04_S(23):  /* GraspBlockStance: BlockHerald, then CreateThrowBlock */
        if (t >= .15f) {
            if (d->throw_block >= 0 && boss->crates) crates_break(boss->crates, boss->grid, d->throw_block);
            const float at[3] = {boss->plane_x, boss->y, boss->z + 700.0f};
            d->throw_block = boss->crates ? crates_spawn(boss->crates, boss->grid, BS04_BLOCK_KIND, at) : -1;
            if (d->throw_block >= 0) {
                boss->crates->c[d->throw_block].held = 1;
                crates_refresh(boss->crates, boss->grid);
            }
            d->throw_state = 0;
            d->throw_vz = 0;
            bs04_state(boss, BS04_S(24));
        }
        break;
    case BS04_S(24): {  /* GraspBlockCatch */
        if (d->throw_block < 0) {
            d->throw_result = 1;
            bs04_state(boss, BS04_S(25));
            break;
        }
        const Crate *c = &boss->crates->c[d->throw_block];
        const int socket = boss->facing < 0 ? BS04_SOCKET_LBLOCK : BS04_SOCKET_RBLOCK;
        const float hand_z = d->sockets_valid ? d->sockets[socket][2] : boss->z + 260.0f;
        if (fabsf(c->z - hand_z) < BS04_CATCH_DISTANCE || c->z < hand_z) {
            bs04_se(d, "bs04_grasp");
            bs04_voice(boss, 3);
            d->throw_state = 1;
            d->throw_result = 0;
            bs04_state(boss, BS04_S(25));
        }
        break;
    }
    case BS04_S(25):  /* BlockCatch, ThrowBlockCatchWaitTime, BlockThrowHerald */
        if (t >= .4167f + 1.0f + .0833f) {
            if (d->throw_result == 0 && d->throw_block < 0) d->throw_result = 1;
            bs04_se(d, "bs04_throw");
            bs04_state(boss, BS04_S(26));
        }
        break;
    case BS04_S(26): {  /* GraspBlockThrow */
        const float start = d->throw_result == 0 ? .0833f : .5167f;
        if (t >= start && t - dt < start) {
            if (d->throw_result == 0) bs04_voice(boss, 4);
            if (d->throw_block >= 0) d->throw_state = 2, d->throw_dir = (float)boss->facing;
        }
        if (t >= start + (d->throw_result == 0 ? 1.1333f : 1.3667f)) {
            d->throw_check = 0;
            bs04_state(boss, BS04_S(27));
        }
        break;
    }
    case BS04_S(27):  /* GraspBlockThrowReturn: until the block is gone or ThrowBlockCheckTimeMax */
        if (d->throw_block < 0 || t > 4.0f) bs04_state(boss, BS05_WAIT);
        break;
    case BS04_S(32):  /* FieldChangeAttackDownLand: EXLandingAttack, FieldChangeAttackWaitTime */
        if (t >= .65f + 1.5f) bs04_state(boss, BS04_S(33));
        break;
    case BS04_S(33):  /* EXReturn, FieldChangeAttackAfterTime 0, SetInvincibility(false) */
        if (t >= .4833f) {
            d->invincible = 0;
            bs04_state(boss, BS05_WAIT);
        }
        break;
    case BS04_S(34):  /* RushChangeCaterpillarStart: transformation, RushTransformEffectWaitTime */
        if (t >= .1f) bs04_state(boss, BS04_S(35));
        break;
    case BS04_S(35):  /* RushChangeCaterpillarEnd: SetLegMesh, CreateShield, bTackle */
        if (t >= .15f) {
            d->cat = 1;
            d->rush_time = BS04_RUSH_TIME;
            bs04_state(boss, BS04_S(36));
        }
        break;
    case BS04_S(36):  /* RushMoveHerald */
        if (t >= .4833f) {
            bs04_voice(boss, 5);
            bs04_state(boss, BS04_S(37));
        }
        break;
    case BS04_S(37): {  /* RushMove */
        boss->vy = fmaxf(-BS04_RUSH_SPEED, fminf(BS04_RUSH_SPEED, boss->vy + boss->facing * BS04_RUSH_ACCEL * dt));
        boss->y = bs04_limit(boss, boss->y + boss->vy * dt);
        d->rush_time = fmaxf(0, d->rush_time - dt);
        const float ahead = boss->facing > 0 ? bs04_wall(boss, 1) - (boss->y + BS04_RADIUS)
                                             : (boss->y - BS04_RADIUS) - bs04_wall(boss, -1);
        if (ahead <= BS04_RUSH_WALL) bs04_state(boss, BS04_S(38));  /* CheckRushLimit */
        break;
    }
    case BS04_S(38):  /* RushMoveTurnStart: RushMoveStopFriction 6 */
        boss->vy *= fmaxf(0, 1 - 6 * dt);
        boss->y = bs04_limit(boss, boss->y + boss->vy * dt);
        if (t >= .4833f) {
            boss->vy = 0;
            bs04_se(d, "bs04_turn");
            boss->facing = -boss->facing;
            bs04_state(boss, BS04_S(39));
        }
        break;
    case BS04_S(39):  /* RushMoveTurnEnd: SetNextRushState */
        if (t >= .5f) bs04_state(boss, d->rush_time <= 0 ? BS04_S(40) : BS04_S(36));
        break;
    case BS04_S(40):  /* RushMoveEnd */
        boss->vy = 0;
        if (t >= .5667f) bs04_state(boss, BS04_S(41));
        break;
    case BS04_S(41):  /* RushChangeFootStart: back to legs */
        if (t >= .1f + .15f) {
            d->cat = 0;
            bs04_state(boss, BS04_S(42));
        }
        break;
    case BS04_S(42):
        if (t >= .2167f) bs04_state(boss, BS05_WAIT);
        break;
    case BS04_S(43):  /* BackStepHerald */
        if (t >= .3167f) {
            /* SetupMoveBackStep: MoveSpeed = distance to the wall behind * 2, JumpHeight 800 */
            const float target = boss->facing > 0 ? bs04_wall(boss, -1) + BS04_RADIUS : bs04_wall(boss, 1) - BS04_RADIUS;
            bs04_jump(boss, target, 800.0f);
            bs04_state(boss, BS04_S(44));
        }
        break;
    case BS04_S(44):  /* BackStepStart */
        if (bs04_fall(boss, BS05_GRAVITY, dt)) {
            bs04_se(d, "bs04_land");
            d->fx_events |= BS04_FX_LAND;
            bs04_state(boss, BS04_S(45));
        }
        break;
    case BS04_S(45):  /* BackStepLand */
        if (t >= .4833f) {
            bs04_voice(boss, 6);
            bs04_state(boss, BS04_S(46));
        }
        break;
    case BS04_S(46):  /* RPunchChangeDrill */
        if (t >= .3833f) {
            d->drill = 1;
            bs04_state(boss, BS04_S(47));
        }
        break;
    case BS04_S(47):  /* RPunchAttackAHerald / BHerald: aim, RPunchHeraldTime */
    case BS04_S(50):
        if (t == dt) {
            bs04_se(d, "bs04_drill_ready");
            bs05_face(boss, player);
            /* GetRPunchFiringAngle: below the drill's line is positive, clamped to Min 0 .. Max 30 degrees */
            float head[2];
            const int lr = boss->state == BS04_S(47) ? (boss->facing < 0) : (boss->facing > 0);
            d->rpunch_lr = lr;
            bs04_drill_head(boss, lr, head);
            const float dy = fabsf(player->y - head[0]), dz = head[1] - (player->z + 64.0f);
            d->rpunch_angle = fmaxf(0.0f, fminf(30.0f, atan2f(dz, fmaxf(dy, 1.0f)) * 57.29578f));
        }
        if (t >= .8f) {
            bs04_se(d, "bs04_drill_shoot");
            bs04_state(boss, boss->state == BS04_S(47) ? BS04_S(48) : BS04_S(51));
        }
        break;
    case BS04_S(48):  /* RPunchAttackA / B: the drill flies until it sticks (bAdsorptionWall) */
    case BS04_S(51): {
        const int lr = d->rpunch_lr;
        d->rpunch_ext[lr] = fminf(BS04_DRILL_REACH, d->rpunch_ext[lr] + BS04_DRILL_SPEED * dt);
        float head[2];
        bs04_drill_head(boss, lr, head);
        const int stuck = head[0] <= bs04_wall(boss, -1) || head[0] >= bs04_wall(boss, 1) || head[1] <= boss->arena[1] ||
                          d->rpunch_ext[lr] >= BS04_DRILL_REACH;
        if ((stuck && t >= .04f) || t > 2.5f) {
            if (stuck) {
                bs04_se(d, "bs04_drill_stick");
                d->shake = .2f;
                d->fx_events |= BS04_FX_STICK;
            }
            bs04_state(boss, boss->state == BS04_S(48) ? BS04_S(49) : BS04_S(52));
        }
        break;
    }
    case BS04_S(49):  /* RPunchAttackAEnd: RPunchAttack1End, RPunchAttackAfterWaitTime */
        if (t >= .2333f + .2f) bs04_state(boss, BS04_S(50));
        break;
    case BS04_S(52):  /* RPunchAttackBEnd: + RPunchAttackReturnWaitTime */
        if (t >= .2333f + .2f + .5f) bs04_state(boss, BS04_S(53));
        break;
    case BS04_S(53):  /* RPunchAttackReturn: both drills pulled back */
        d->rpunch_ext[0] = fmaxf(0, d->rpunch_ext[0] - BS04_DRILL_SPEED * dt);
        d->rpunch_ext[1] = fmaxf(0, d->rpunch_ext[1] - BS04_DRILL_SPEED * dt);
        if (d->rpunch_ext[0] <= 0 && d->rpunch_ext[1] <= 0) {
            bs04_se(d, "bs04_drill_back");
            bs04_state(boss, BS04_S(54));
        }
        break;
    case BS04_S(54):  /* RPunchChangeHand: RPunchAttackReturn, SetArmMesh(false), RPunchChangeHand */
        if (t >= .75f) d->drill = 0;
        if (t >= .75f + .2167f) bs04_state(boss, BS05_WAIT);
        break;
    case BS04_S(57): {  /* StateResorption: hit back (HitBackHeight 1000, HitBackMoveSpeed 400), DamageReactionTime,
                           DamageReturn; still airborne: StateFall -> StateLand, else StateStay */
        const int grounded = boss->z <= boss->arena[1] && boss->vz <= 0;
        const int landed = !grounded && bs04_fall(boss, BS05_GRAVITY, dt);
        if (landed) bs04_se(d, "bs04_land");
        if (t >= .4f + .25f) {
            if (landed) bs04_state(boss, BS04_S(8));
            else if (grounded) bs04_state(boss, BS05_WAIT);
        }
        break;
    }
    case BS04_S(8):  /* StateLand: JumpLanding */
        if (t >= .5667f) bs04_state(boss, BS05_WAIT);
        break;
    case BS05_WEAK:
        if (boss->z > boss->arena[1]) bs04_fall(boss, BS05_GRAVITY, dt);
        boss->weak_t += dt;
        if (boss->weak_t >= 4) {
            boss->weaken = fmaxf(0, boss->weaken - 20);  /* HealWeakenValue 20 */
            boss->invincible = .5f;
            bs04_state(boss, BS05_WAIT);
        }
        break;
    case BS05_DYING:
        if (boss->z > boss->arena[1]) bs04_fall(boss, BS05_GRAVITY, dt);
        if (t >= BS05_DYING_TIME) bs04_state(boss, BS05_DEAD);
        break;
    default:
        break;
    }
    float box[4], player_bounds[4];
    bs04_box(boss, box);
    if (boss->state != BS05_INTRO) bs04_touch_blocks(boss, box);
    /* the drills: 'L_Drill' / 'R_Drill' shells (Damage 4) and the rope between (MN9Shell_Bs04HandRope, Damage 3) */
    for (int lr = 0; lr < 2; lr++) {
        if (d->rpunch_ext[lr] <= 0) continue;
        float head[2];
        bs04_drill_head(boss, lr, head);
        const float drill[4] = {head[0] - 50, head[1] - 50, head[0] + 50, head[1] + 50};
        bs04_touch_blocks(boss, drill);
        bs04_hurt(boss, player, drill, 4);
        const float rope[4] = {fminf(head[0], boss->y), head[1] - 20, fmaxf(head[0], boss->y), head[1] + 20};
        bs04_hurt(boss, player, rope, 3);
    }
    player_box(player, player_bounds);
    const int vertical = player_bounds[1] < box[3] && player_bounds[3] > box[1];
    if (boss->state == BS05_WEAK && player->dead_time <= 0 &&
        (player->dashing || player->swept_dash || player->swoop == SWOOP_DIVE) && vertical &&
        player_bounds[0] < box[2] + 200 && player_bounds[2] > box[0] - 200) {
        *health = (int)fmaxf(0, *health - boss->weaken);
        boss->absorb_level = enemy_resorption_level(boss->weak_t);
        boss->absorb_pos[0] = boss->plane_x;
        boss->absorb_pos[1] = boss->y;
        boss->absorb_pos[2] = boss->z + 114;
        memcpy(boss->xel_pos, boss->absorb_pos, sizeof(boss->xel_pos));
        boss->xel_life = *health > 0 ? 3 : 0;
        boss->xel_speed = 0;
        boss->slow_delay = .01f;
        boss->weaken = 0;
        boss->invincible = 1;
        if (*health > 0) {
            /* StateResorption.BeginState: PlayVoice(7); IsHealthAndLessHalf books the field change */
            bs04_voice(boss, 7);
            if (*health <= BS04_HEALTH / 2 && !d->fall_pillar) d->booking = BS04_S(28), d->bag_count = 0;
            d->damage_dir = player->y <= boss->y ? 1.0f : -1.0f;
            boss->vy = 400.0f * d->damage_dir;
            boss->vz = 1000.0f;
            boss->z += 1.0f;
            bs04_state(boss, BS04_S(57));
        } else {
            bs04_break_blocks(boss);  /* BossDying: bBlockAllBreak, ForceAllBreakBlock */
            boss->vz = 0;
            bs04_state(boss, BS05_DYING);
        }
        return 1;
    }
    /* MyHitAttack (Damage 4, bZoneHit): touching the body */
    if (boss->state != BS05_WEAK && boss->state != BS05_DYING && boss->state != BS05_DEAD &&
        boss->state != BS05_INTRO && boss->state != BS04_S(57))
        bs04_hurt(boss, player, box, 4);
    return 0;
}

/* Clip and time: the BattleAnimTree's sequence for the state and its Seq properties. */
static inline int bs04_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]) {
    if (boss->state == BS05_IDLE) return 0;
    const float t = boss->state_t;
    *time = t;
    *loop = 0;
    *clip = "Bs04_Stay";
#define BS04_SEQ(a, la, b) do { if (t < (la)) *clip = (a); else { *clip = (b); *time = t - (la); } } while (0)
    switch (boss->state) {
    case BS05_INTRO:
        if (boss->intro_t < 0) {
            if (!bs04_scene_pose(boss, clip, time, loop)) return 0;
        } else if (boss->intro_t < 1.15f) *clip = "Bs04_Appearance1", *time = boss->intro_t;
        else *clip = "Bs04_Appearance2", *time = fminf(boss->intro_t - 1.15f, .4167f);
        break;
    case BS04_S(55): case BS04_S(21): *clip = "Bs04_ReversionFirst"; break;
    case BS04_S(56): case BS04_S(22): *clip = "Bs04_ReversionSecond"; break;
    case BS04_S(16): case BS04_S(28): *clip = "Bs04_JumpHerald"; break;
    case BS04_S(17): case BS04_S(29):
        BS04_SEQ("Bs04_JumpStart", .3333f, "Bs04_JumpUp");
        *loop = t >= .3333f;
        break;
    case BS04_S(18): *clip = "Bs04_HPunchHerald"; *time = fminf(t, .3167f); break;
    case BS04_S(19):
        BS04_SEQ("Bs04_HPunchDownStart", .1333f, "Bs04_HPunchDown");
        *loop = t >= .1333f;
        break;
    case BS04_S(20):
        if (t < .7333f) *clip = "Bs04_HPunchLandingAttack";
        else if (t < 1.7333f) *clip = "Bs04_HPunchLandingAttackEnd", *time = t - .7333f, *loop = 1;
        else if (t < 2.4333f) *clip = "Bs04_HPunchReturn", *time = t - 1.7333f;
        else *clip = "Bs04_Stay", *time = t - 2.4333f, *loop = 1;
        break;
    case BS04_S(23): *clip = "Bs04_BlockHerald"; break;
    case BS04_S(24): *clip = "Bs04_BlockHerald"; *time = .15f; break;
    case BS04_S(25):
        if (t < .4167f + 1.0f) *clip = "Bs04_BlockCatch", *time = fminf(t, .4167f);
        else *clip = "Bs04_BlockThrowHerald", *time = t - 1.4167f;
        break;
    case BS04_S(26):
        if (boss->d4.throw_result == 0) BS04_SEQ("Bs04_BlockThrowStart", .0833f, "Bs04_BlockThrow");
        else BS04_SEQ("Bs04_BlockMissStart", .5167f, "Bs04_BlockMiss");
        break;
    case BS04_S(27): *clip = "Bs04_Stay"; *loop = 1; break;
    case BS04_S(30): *clip = "Bs04_EXHerald"; break;
    case BS04_S(31):
        BS04_SEQ("Bs04_EXDownStart", .1f, "Bs04_EXDown");
        *loop = t >= .1f;
        break;
    case BS04_S(32):
        BS04_SEQ("Bs04_EXLandingAttack", .65f, "Bs04_EXLandingAttackEnd");
        *loop = t >= .65f;
        break;
    case BS04_S(33): *clip = "Bs04_EXReturn"; break;
    case BS04_S(34): *clip = "Bs04_Stay"; *loop = 1; break;
    case BS04_S(35): *clip = "Bs04_RushChangeCaterpillar"; break;
    case BS04_S(36): *clip = "Bs04_RushMoveHerald"; break;
    case BS04_S(37):
        BS04_SEQ("Bs04_RushMoveStart", .4833f, "Bs04_RushMove");
        *loop = t >= .4833f;
        break;
    case BS04_S(38): *clip = "Bs04_RushReversionFirst"; break;
    case BS04_S(39): *clip = "Bs04_RushReversionSecond"; break;
    case BS04_S(40): *clip = "Bs04_RushMoveEnd"; break;
    case BS04_S(41):
        if (t < .1f) *clip = "Bs04_RushMoveEnd", *time = .5667f;
        else *clip = "Bs04_RushChangeFootStart", *time = t - .1f;
        break;
    case BS04_S(42): *clip = "Bs04_RushChangeFootEnd"; break;
    case BS04_S(43): *clip = "Bs04_BackStepHerald"; break;
    case BS04_S(44): *clip = "Bs04_BackStepStart"; *time = fminf(t, .3167f); break;
    case BS04_S(45): *clip = "Bs04_BackStepLanding"; break;
    case BS04_S(46): *clip = "Bs04_RPunchChangeDrill"; break;
    case BS04_S(47):
        BS04_SEQ("Bs04_RPunchAttack1HeraldStart", .5667f, "Bs04_RPunchAttack1Herald");
        *loop = t >= .5667f;
        break;
    case BS04_S(48): *clip = "Bs04_RPunchAttack1Start"; *time = fminf(t, .0833f); break;
    case BS04_S(49): *clip = "Bs04_RPunchAttack1End"; *time = fminf(t, .2333f); break;
    case BS04_S(50):
        BS04_SEQ("Bs04_RPunchAttack2HeraldStart", .1333f, "Bs04_RPunchAttack2Herald");
        *loop = t >= .1333f;
        break;
    case BS04_S(51): *clip = "Bs04_RPunchAttack2Start"; *time = fminf(t, .0833f); break;
    case BS04_S(52): case BS04_S(53): *clip = "Bs04_RPunchAttack2End"; *time = fminf(t, .2333f); break;
    case BS04_S(54): BS04_SEQ("Bs04_RPunchAttackReturn", .75f, "Bs04_RPunchChangeHand"); break;
    case BS04_S(57):
        if (t < .4f) *clip = "Bs04_DamageFront";
        else if (t < .65f) *clip = "Bs04_DamageFrontReturn", *time = t - .4f;
        else *clip = "Bs04_JumpDown", *time = t - .65f, *loop = 1;
        break;
    case BS04_S(8): *clip = "Bs04_JumpLanding"; break;
    case BS05_WEAK: case BS05_DYING:
        BS04_SEQ("Bs04_CollapseStart", .8167f, "Bs04_CollapseStay");
        *loop = t >= .8167f;
        break;
    case BS05_DEAD: *clip = "Bs04_CollapseStay"; *loop = 1; break;
    default: *loop = 1; break;
    }
#undef BS04_SEQ
    const float yaw = boss->facing > 0 ? 0 : 3.14159265f;
    const float cosine = cosf(yaw), sine = sinf(yaw);
    const float transform[12] = {cosine, sine, 0, -sine, cosine, 0, 0, 0, 1, boss->plane_x, boss->y, boss->z};
    memcpy(model, transform, sizeof(transform));
    return 1;
}

/* BattleAnimTree's AnimNodeMirror (CurrentYawLR): facing left plays the clips mirrored. */
static inline int bs04_mirrored(const BossBs05 *boss) { return boss->state != BS05_IDLE && boss->facing < 0; }

/* SetArmMesh: hands (form 1) or drills (form 2); SetLegMesh: legs (CHAR_BODY_NORMAL) or caterpillar (DASH). */
static inline uint32_t bs04_body(const BossBs05 *boss) {
    return (boss->d4.cat ? CHAR_BODY_DASH : CHAR_BODY_NORMAL) | CHAR_FORM(boss->d4.drill ? 2 : 1);
}

/* After the pose (and its mirror): the drills' SkelControlSingleBone translation (L_ / R_DrillRope1) moves the
   drill bones' subtrees along the firing line; the sockets the controller uses are stored. */
static inline void bs04_adjust_pose(BossBs05 *boss, const Character *c, float (*skin)[12], const float model[12]) {
    Bs04Data *d = &boss->d4;
    static const char *const names[5] = {"Root", "L_Block", "R_Block", "L_Drill", "R_Drill"};
    float base[2][3];
    int have[2] = {0, 0};
    for (int lr = 0; lr < 2; lr++) have[lr] = character_socket(c, names[3 + lr], (const float (*)[12])skin, model, base[lr]);
    for (int lr = 0; lr < 2; lr++) {
        const float ext = d->rpunch_ext[lr];
        if (ext <= 0 || !have[lr]) continue;
        const float radians = d->rpunch_angle * .017453293f;
        const float world[3] = {0, boss->facing * cosf(radians) * ext, -sinf(radians) * ext};
        const float mesh[3] = {world[0] * model[0] + world[1] * model[1] + world[2] * model[2],
                               world[0] * model[3] + world[1] * model[4] + world[2] * model[5],
                               world[0] * model[6] + world[1] * model[7] + world[2] * model[8]};
        int socket = -1;
        for (uint32_t s = 0; s < c->socket_count; s++)
            if (!strcmp(c->sockets[s].name, names[3 + lr])) socket = (int)s;
        if (socket < 0) continue;
        const int root = (int)c->sockets[socket].bone;
        for (uint32_t bone = 0; bone < c->bone_count; bone++) {
            int b = (int)bone, guard = 0;
            while (b >= 0 && b != root && guard++ < 128) {
                const int parent = c->parents[b];
                if (parent == b) { b = -1; break; }
                b = parent;
            }
            if (b != root) continue;
            for (int axis = 0; axis < 3; axis++) skin[bone][9 + axis] += mesh[axis];
        }
    }
    d->sockets_valid = 1;
    for (int k = 0; k < 5; k++)
        if (!character_socket(c, names[k], (const float (*)[12])skin, model, d->sockets[k])) d->sockets_valid = 0;
    /* the controller's drill head starts at the un-extended socket */
    if (have[0]) memcpy(d->sockets[BS04_SOCKET_LDRILL], base[0], sizeof(base[0]));
    if (have[1]) memcpy(d->sockets[BS04_SOCKET_RDRILL], base[1], sizeof(base[1]));
    d->shield_valid = character_socket_frame(c, "Shield", (const float (*)[12])skin, model,
                                              d->shield_pos, d->shield_rows);
}

static inline void bs04_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer) {
    Bs04Data *d = &boss->d4;
    if (mixer && mixer->cue_bank) {
        for (int k = 0; k < d->sound_count; k++)
            audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, d->sounds[k]), 1);
        if (d->voice) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, d->voice), 1);
        const int moving = d->cat && bs05_active(boss);  /* RushLoopSe while bTackle */
        if (moving != d->loop_move) {
            const int cue = audio_find_cue(mixer->cue_bank, "bs04_move");
            if (moving) audio_play_bank_cue(mixer, cue, 1);
            else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
            d->loop_move = moving;
        }
        const int quake = d->time_lag > 0 && bs05_active(boss);  /* MN9Gm50Manager SeEarthquake */
        if (quake != d->loop_quake) {
            const int cue = audio_find_cue(mixer->cue_bank, "bs04_earthquake");
            if (quake) audio_play_bank_cue(mixer, cue, 1);
            else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
            d->loop_quake = quake;
        }
        /* the demo drill's cutter while it rolls in, MN9_Gm23_Cutter_Stoping_LP from the catch to the punch */
        const float s = d->scene_t;
        const int scene = boss->state == BS05_INTRO && boss->intro_t < 0;
        const int loops[2] = {scene && s >= BS04_SCENE_CAMERA && s < BS04_SCENE_CATCH_END,
                              scene && s >= BS04_SCENE_CATCH_END && s < BS04_SCENE_PUNCH};
        static const char *const names[2] = {"gm23_mining", "gm23_cutter_stop"};
        int *playing[2] = {&d->loop_drill, &d->loop_cutter};
        for (int k = 0; k < 2; k++) {
            if (loops[k] == *playing[k]) continue;
            const int cue = audio_find_cue(mixer->cue_bank, names[k]);
            if (loops[k]) audio_play_bank_cue(mixer, cue, 1);
            else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
            *playing[k] = loops[k];
        }
    }
    d->sound_count = 0;
    d->voice = NULL;
    const float feet[3] = {boss->plane_x, boss->y, boss->z};
    if (d->fx_events & BS04_FX_LAND) fx_spawn(world, effects_find(world->lib, "bs04_landing"), feet);
    if (d->fx_events & BS04_FX_IMPACT) {
        const float at[3] = {boss->plane_x, boss->y + boss->facing * 120.0f, boss->arena[1]};
        fx_spawn(world, effects_find(world->lib, "bs04_impact"), at);
    }
    for (int i = 0; i < BS04_PILLARS; i++) {
        const float t = bs04_pillar_elapsed(boss, i);
        int *omen = &d->pillar_omen_fx[i];
        const float *p = bs04_pillar_at[i];
        if (t >= 0 && t < BS04_PILLAR_OMEN) {
            if (!fx_alive(world, *omen)) {
                const float at[3] = {p[0], p[1], p[2] - BS04_PILLAR_HEIGHT};
                *omen = fx_spawn(world, effects_find(world->lib, "bs04_excavator_omen"), at);
            }
        } else if (*omen >= 0) {
            fx_deactivate(world, *omen);
            *omen = -1;
        }
        if (d->pillar_land_fx & (1u << i)) {
            const float at[3] = {p[0], p[1], boss->arena[1]};
            fx_spawn(world, effects_find(world->lib, "bs04_excavator_landing"), at);
        }
    }
    d->pillar_land_fx = 0;
    if (d->fx_events & BS04_FX_STICK) {
        float head[2];
        bs04_drill_head(boss, d->rpunch_lr, head);
        const float at[3] = {boss->plane_x, head[0], head[1]};
        fx_spawn(world, effects_find(world->lib, "bs04_spark"), at);
    }
    if (d->fx_events & BS04_FX_DRILL_BLAST) {  /* SeqAct_ActorFactory_0 at the demo drill */
        const float at[3] = {boss->plane_x, BS04_DRILL_Y - 1376.035f - 38.43f, BS04_DRILL_Z};
        fx_spawn(world, effects_find(world->lib, "explode_large"), at);
    }
    d->fx_events = 0;
    {  /* SeqAct_ActorFactory_124: bs04_spark on R_weapon from the catch's end to the blast */
        const float s = d->scene_t;
        const int on = boss->state == BS05_INTRO && boss->intro_t < 0 && s >= BS04_SCENE_CATCH_END &&
                       s < BS04_SCENE_EXPLODE;
        float at[3] = {boss->plane_x, boss->y + boss->facing * 150.0f, boss->z + 150.0f};
        if (d->sockets_valid) memcpy(at, d->sockets[BS04_SOCKET_RBLOCK], sizeof(at));
        if (on) {
            if (!fx_alive(world, d->scene_spark_fx))
                d->scene_spark_fx = fx_spawn(world, effects_find(world->lib, "bs04_spark"), at);
            fx_move(world, d->scene_spark_fx, at);
        } else if (d->scene_spark_fx >= 0) {
            fx_kill(world, d->scene_spark_fx);
            d->scene_spark_fx = -1;
        }
    }
    /* Bs04Effect: transformation around the leg change, dash and shield while rushing */
    const int changing = boss->state == BS04_S(34) || boss->state == BS04_S(35) || boss->state == BS04_S(41);
    const float center[3] = {boss->plane_x, boss->y, boss->z + 114.0f};
    struct { int *handle; int on; const char *name; const float *at; } loops[3] = {
        {&d->transform_fx, changing, "bs04_transformation", center},
        {&d->dash_fx, boss->state == BS04_S(37), "bs04_dash", feet},
        {&d->shield_fx, d->cat && bs05_active(boss) && d->shield_valid, "bs04_shield", d->shield_pos},
    };
    for (int k = 0; k < 3; k++) {
        if (loops[k].on) {
            if (!fx_alive(world, *loops[k].handle))
                *loops[k].handle = fx_spawn(world, effects_find(world->lib, loops[k].name), loops[k].at);
            fx_move(world, *loops[k].handle, loops[k].at);
            if (k == 2) fx_set_basis(world, *loops[k].handle, d->shield_rows);
        } else if (*loops[k].handle >= 0) {
            fx_kill(world, *loops[k].handle);
            *loops[k].handle = -1;
        }
    }
    /* Gm50Pawn BlockFallHeraldEffect (bs04_RockFall_Omen) for the herald's last HeraldTime */
    for (int k = 0; k < BS04_COLUMNS; k++) {
        const int on = k < d->column_count && d->column_wait[k] > 0 && d->column_wait[k] <= 2.0f && bs05_active(boss);
        const float at[3] = {boss->plane_x, d->column_y0 + 200.0f * k, BS04_BLOCK_Z + 200.0f};
        if (on && !fx_alive(world, d->column_fx[k]))
            d->column_fx[k] = fx_spawn(world, effects_find(world->lib, "bs04_rockfall_omen"), at);
        else if (!on && d->column_fx[k] >= 0) {
            fx_kill(world, d->column_fx[k]);
            d->column_fx[k] = -1;
        }
    }
    bs05_effects(boss, world, mixer);
}

#endif
