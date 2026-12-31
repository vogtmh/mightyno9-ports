#ifndef MN9_BOSS_BS01_H
#define MN9_BOSS_BS01_H
/* Pyrogen (MN9Bs01Pawn, Bs01_Battle), the Oil Platform boss inside Map11_OIL12_13's chimney (MN9HostPlayerTrigger_1
   starts it, Note_4 is its spawn). The class script's flow:
   - StateStay sleeps StayTime[0] (+ WeakenDelayTime weakened), then GotoNextAction: at or below half Health with
     bIsCheckDoHellfire it goes for the Hellfire; otherwise SelectActionPattern (by Health: > 75 %, > 50 %, rest; set
     at each resorption) picks Lariat / AerialBurst / Explosion from Rand(16), never three times in a row. Each
     faces a random side first (SelectJumpMoveType + StateTurn), heralds (the herald clip, then GetSignTime:
     always SignTime[0] 0.75 on Normal) and runs (StateMove: MoveSpeed 1000, AccelRateMove 2000, the front shield up, a
     MN9Shell_Bs01FirePillar every SpanCreateFirePillarDistance 150);
   - Lariat: Beck in LariatSearchBox ahead -> StateLariatAttack (LariatMoveSpeed 1800, AccelRateLariat 18000, the
     LariatHitBox swing knocks him away); a wall -> StateLariatEnd;
   - AerialBurst: once AerialBurstMoveDistance 300 from the start and Beck within 800, a jump onto him
     (AerialBurstAttackTime 0.8, AerialBurstJumpHeight 200) ending in MN9Shell_Bs01AerialBurst;
   - Explosion: a wall or Beck in ExplosionSearchBox -> the charge (ExplosionAttackHerald) and
     MN9Shell_Bs01Explosion around it;
   - Hellfire: unhittable it jumps to HellfireSignLocation (the chimney's middle, X -425: towards the camera),
     catches fire (bIsHellfireMode: MoveSpeed + HellfireGainMoveSpeed) and goes straight into a random attack
     herald (DivergenceAction). Touching Beck in that mode catches him (CatchPlayer on 'Beck_Hold') and kills him
     after 1.5 s (InstantDeathPlayer). After a resorption it may do it again ReHellfireStayTime[0] 20 s later.
   Weakened (WeakenThreshold 100) it keeps acting at WeakenDelayMoveSpeedRate 0.75 without its fire and pillars;
   HealWeakenValue 20 drains the accumulation (port: after 3 s, every second). A resorption knocks it back
   (StateResorption: HitBackSpeed 500 for HitBackTime 0.3). The fire walls (MN9Shell_Bs01FireWall, damage 4) burn at
   both ends of the arena from its appearance on. Port: the explosions hurt within their radius once per blast; the
   Hellfire's way back from the foreground happens during the following herald. The port replaces its instant
   death with 8 damage and releases Beck after the blast. */
#include "boss_bs05.h"

#define BS01_HEALTH 600
#define BS01_WEAKEN 100.0f          /* Bs01_Battle WeakenThreshold */
#define BS01_HEAL 20.0f             /* HealWeakenValue */
#define BS01_HEAL_DELAY 3.0f
#define BS01_ARENA_Y0 78087.0f      /* the goal trigger's near side .. beyond the far wall */
#define BS01_ARENA_Y1 80400.0f
#define BS01_SPAWN_Y 79871.1f       /* Note_4 */
#define BS01_SPAWN_Z 765.8f
#define BS01_FIREWALL_L 78336.16f   /* CreateFireWall */
#define BS01_FIREWALL_R 80127.88f
#define BS01_FIREWALL_RADIUS 48.0f
#define BS01_RADIUS 48.0f           /* cylinder 48 x 80 */
#define BS01_HEIGHT 160.0f
#define BS01_WALL_OFFSET 154.0f     /* SetWallLocation: CollisionRadius + 10 + 96 */
#define BS01_STAY 0.5f              /* StayTime[0] */
#define BS01_SIGN_TIME 0.75f        /* SignTime[0] */
#define BS01_WEAK_DELAY 1.0f        /* WeakenDelayTime */
#define BS01_WEAK_RATE 0.75f        /* WeakenDelayMoveSpeedRate */
#define BS01_SPEED 1000.0f          /* MoveSpeed[0] */
#define BS01_ACCEL 2000.0f          /* AccelRateMove[0] */
#define BS01_HELLFIRE_GAIN 200.0f   /* HellfireGainMoveSpeed */
#define BS01_LARIAT_SPEED 1800.0f
#define BS01_LARIAT_ACCEL 18000.0f
#define BS01_PILLAR_SPAN 150.0f     /* SpanCreateFirePillarDistance */
#define BS01_PILLAR_LIFE 4.0f       /* MN9Shell_Bs01FirePillar DestroyTime[0] */
#define BS01_PILLAR_HIT 0.88f       /* DurationCollisionEnableTime 1.1 * DestroyTime / 5 */
#define BS01_PILLAR_RISE 0.4f       /* MaxCollisionHeightTime */
#define BS01_PILLAR_HEIGHT 103.0f   /* MaxCollisionHeight */
#define BS01_EXPLOSION_RADIUS 416.0f  /* MN9Shell_Bs01Explosion ExplosionDamageRadius[0] */
#define BS01_AERIAL_RADIUS 544.0f     /* MN9Shell_Bs01AerialBurst ExplosionDamageRadius[0] */
#define BS01_BLAST_DELAY 0.2f         /* TimeBeforeExplode */
#define BS01_DAMAGE 4
#define BS01_AERIAL_DISTANCE 300.0f
#define BS01_AERIAL_REACH 800.0f
#define BS01_AERIAL_HEIGHT 200.0f
#define BS01_AERIAL_TIME 0.8f
#define BS01_HIT_BACK_TIME 0.3f
#define BS01_HIT_BACK_SPEED 500.0f
#define BS01_JUMP_HEIGHT 600.0f     /* JumpHeight */
#define BS01_JUMP_TIME 1.0f         /* DefaultJumpMoveTime */
#define BS01_HELLFIRE_X -425.0f     /* SetHellfireSignLocation */
#define BS01_HELLFIRE_HOLD 1.0f     /* HellfireSignTime */
#define BS01_REHELLFIRE 20.0f       /* ReHellfireStayTime[0] */
#define BS01_CATCH_TIME 1.5f
#define BS01_HELLFIRE_DAMAGE 8
#define BS01_NOTE5_Y 78618.05f      /* Note_BsBattle_Pl: both moves and the post-card teleport */
#define BS01_DECK_LIP 78336.0f
#define BS01_INTRO_X 630.0f
#define BS01_INTRO_Y 79352.5f
#define BS01_INTRO_FEET 990.0f      /* AdjustSet Z 1070 minus collision half-height 80 */
#define BS01_INTRO_JUMP_TIME 0.6f
#define BS01_DEFEAT_REPAIR_TIME 1.1f /* BossSpecialResorption: Sleep(.1) before the effect, then Sleep(1) */
#define BS01_COLLAPSE_TIME (14.0f / 60.0f)

enum { BS01_TURN = 400, BS01_SIGN, BS01_MOVE, BS01_LARIAT, BS01_LARIAT_RETURN, BS01_LARIAT_END, BS01_AERIAL,
       BS01_AERIAL_LAND, BS01_AERIAL_RETURN, BS01_EXPLOSION_HERALD, BS01_EXPLOSION, BS01_EXPLOSION_RETURN,
       BS01_HELLFIRE_JUMP, BS01_HELLFIRE_SIGN, BS01_DIVERGE, BS01_CATCH, BS01_RESORPTION };
enum { BS01_LARIAT_ACT = 1, BS01_AERIAL_ACT, BS01_EXPLOSION_ACT };
enum { BS01_INTRO_NONE, BS01_INTRO_APPROACH, BS01_INTRO_WALK, BS01_INTRO_SETTLE, BS01_INTRO_BACK,
       BS01_INTRO_TURN, BS01_INTRO_FIRE,
       BS01_INTRO_JUMP, BS01_INTRO_DROP, BS01_INTRO_LAND, BS01_INTRO_POSE };
enum { BS01_SOCKET_CENTER, BS01_SOCKET_HOLD, BS01_SOCKET_HEAD, BS01_SOCKET_SPINE, BS01_SOCKET_HIP,
       BS01_SOCKET_LHAND, BS01_SOCKET_RHAND, BS01_SOCKET_LLEG, BS01_SOCKET_RLEG, BS01_SOCKET_LSHOULDER,
       BS01_SOCKET_RSHOULDER, BS01_SOCKET_LARM, BS01_SOCKET_RARM, BS01_SOCKETS };

static const char *const BS01_SOCKET_NAMES[BS01_SOCKETS] = {"Center", "Beck_Hold", "F_Head", "F_Spine2", "F_Hip",
                                                            "F_LHand", "F_RHand", "F_LLeg", "F_RLeg",
                                                            "F_LShoulder", "F_RShoulder", "F_LArm", "F_RArm"};

static inline int bs01_can_enter(const Player *player) {
    return player->y >= BS01_ARENA_Y0 && player->y <= BS01_ARENA_Y1 - 34 &&
           player->z <= BS01_SPAWN_Z + 200.0f && player->z >= BS01_SPAWN_Z - 200.0f;
}

static inline int bs01_story_can_enter(const Player *p) {
    /* MN9HostPlayerTrigger_1: cylinder center (Y 78205.48, Z 2705.01), radius 118.125, half-height 1084.375. */
    return !p->hidden && ((fabsf(p->y - 78205.484f) <= 118.125f + 34 &&
                           p->z + 128 >= 2705.01f - 1084.375f && p->z <= 2705.01f + 1084.375f) ||
                          bs01_can_enter(p));  /* a checkpoint or preview already on the arena floor */
}

static inline int bs01_walking(const BossBs05 *b, const Player *p) {
    return b->state == BS05_INTRO && b->d1.intro_scene == BS01_INTRO_WALK && p->y < BS01_NOTE5_Y;
}

static inline void bs01_anim(Bs01Data *d, const char *name, int loop) {
    if (d->anim != name) d->anim_t = 0.0f;
    d->anim = name;
    d->anim_loop = loop;
}

static inline void bs01_se(Bs01Data *d, const char *cue) {
    if (d->sound_count < BS01_SOUNDS) d->sounds[d->sound_count++] = cue;
}

static inline void bs01_fx(Bs01Data *d, const char *system, float x, float y, float z) {
    if (d->burst_count >= BS01_BURSTS) return;
    d->bursts[d->burst_count].system = system;
    d->bursts[d->burst_count].pos[0] = x;
    d->bursts[d->burst_count].pos[1] = y;
    d->bursts[d->burst_count].pos[2] = z;
    d->burst_count++;
}

static inline void bs01_init_stage(BossBs05 *boss, const CollisionGrid *grid, const Level *level,
                                   const AudioBank *bank) {
    float floor = collide_down(grid, level, BS01_SPAWN_Y, BS01_SPAWN_Z + 200.0f, BS01_SPAWN_Z - 400.0f);
    if (!COLLIDE_HIT_GROUND(floor)) floor = 768.0f;
    const float arena[4] = {BS01_ARENA_Y0, floor, BS01_ARENA_Y1, 3800.0f};
    bs05_init(boss, level->plane_x, arena, BS01_SPAWN_Y, bank);
    boss->pyro = 1;
    boss->level = level;
    Bs01Data *d = &boss->d1;
    /* SetWallLocation: the chimney's walls traced from the spawn, CollisionRadius + 10 + 96 off them */
    const float z = floor + 80.0f;
    const float left = collide_side(grid, level, z, BS01_SPAWN_Y, BS01_ARENA_Y0 - 400.0f);
    const float right = collide_side(grid, level, z, BS01_SPAWN_Y, BS01_ARENA_Y1 + 400.0f);
    d->left = (left > BS01_ARENA_Y0 - 400.0f + 1.0f ? left : 78250.0f) + BS01_WALL_OFFSET;
    d->right = (right < BS01_ARENA_Y1 + 400.0f - 1.0f ? right : 80250.0f) - BS01_WALL_OFFSET;
    d->sign_y = (d->left + d->right) * 0.5f;  /* SetHellfireSignLocation */
    d->check_hellfire = 1;
    d->wall_fx[0] = d->wall_fx[1] = d->dash_fx = d->charge_fx = d->hell_fx = d->elbow_fx = d->hell_charge_fx = -1;
    for (int k = 0; k < BS01_BODY_FX; k++) d->body_fx[k] = -1;
    for (int k = 0; k < BS01_PILLARS; k++) d->pillars[k].fx = -1, d->pillars[k].t = -1.0f;
    d->last_pillar_index = -1;
    d->anim = "Bs01_BackStay";
    d->anim_loop = 1;
    d->firewall_sound = 0;
    boss->facing = -1;  /* PostBeginPlay SetFaceLR(false) */
    boss->card_t = 4.0625f;  /* BattlePose at 3.6; the EndBattlePose poll (.0625), Delay_34 .4, then the camera */
}

static inline int bs01_hittable(const BossBs05 *boss) {
    const int s = boss->state;
    return s != BS05_INTRO && s != BS05_DYING && s != BS05_DEAD && s != BS01_HELLFIRE_JUMP &&
           s != BS01_HELLFIRE_SIGN && s != BS01_DIVERGE && s != BS01_CATCH && boss->invincible <= 0 &&
           !(s == BS01_TURN && boss->d1.turn_return == BS01_DIVERGE) && boss->d1.x > BS01_HELLFIRE_X * 0.5f;
}

static inline void bs01_box(const BossBs05 *boss, float box[4]) {
    box[0] = boss->y - BS01_RADIUS - 10.0f;
    box[1] = boss->z;
    box[2] = boss->y + BS01_RADIUS + 10.0f;
    box[3] = boss->z + BS01_HEIGHT + 30.0f;
}

static inline void bs01_add_weaken(BossBs05 *boss, float amount) {
    if (!bs01_hittable(boss) || boss->d1.weak) return;
    boss->weaken += amount;
    boss->flash = .08f;
    boss->d1.hit_fire = 1;  /* TakeDamage: CreateHitBodyFireEffect */
}

/* Busters: the moving shield (MN9Shell_Bs01Shield ahead of it) stops them from the front. */
static inline void bs01_shots(BossBs05 *boss, Player *player) {
    float box[4];
    bs01_box(boss, box);
    if (bs01_hittable(boss) && !boss->d1.shield)
        player_add_ray_boss_target(player, PLAYER_TARGET_BOSS, box);
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &player->shots[index];
        if (!player_shot_can_contact(shot)) { boss->shot_hits &= ~(UINT64_C(1) << index); continue; }
        if (!bs01_hittable(boss)) continue;
        if (shot->kind != SHOT_BUSTER) {
            const int damage = player_shot_boss_part(player, index, box, 20.0f, PLAYER_TARGET_BOSS,
                !(boss->d1.shield && shot->dir * boss->facing < 0));
            if (damage) bs01_add_weaken(boss, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS01, player, shot)));
            continue;
        }
        if (!shot->swept || (boss->shot_hits >> index & 1u) || !player_shot_before_wall(shot, box)) continue;
        if (fmaxf(shot->previous_y, shot->pos[1]) < box[0] - 20 || fminf(shot->previous_y, shot->pos[1]) > box[2] + 20 ||
            shot->pos[2] < box[1] - 20 || shot->pos[2] > box[3] + 20) continue;
        const float entry = shot->dir > 0 ? box[0] : box[2];
        if (boss->d1.shield && shot->dir * boss->facing < 0) {  /* blocked by the shield */
            shot->pos[1] = entry;
            player_shot_hit(player, index);
            continue;
        }
        const int damage = player_shot_damage(shot);
        if (shot->powered) {
            boss->shot_hits |= UINT64_C(1) << index;
            player_shot_impact(player, index, entry, shot->pos[2]);
        } else {
            shot->pos[1] = entry;
            player_shot_hit(player, index);
        }
        bs01_add_weaken(boss, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS01, player, shot)));
    }
}

static inline void bs01_melee(BossBs05 *boss, Player *player) {
    float attack[4], body[4];
    if (player->attack.boss_hit || !player_attack_box(player, attack) || !bs01_hittable(boss)) return;
    bs01_box(boss, body);
    if (attack[0] > body[2] || attack[2] < body[0] || attack[1] > body[3] || attack[3] < body[1]) return;
    player->attack.boss_hit = 1;
    bs01_add_weaken(boss, boss_scaled_damage(player_attack_damage(player), boss_attack_rate(&BOSS_RATES_BS01, player)));
    if (!(boss->d1.shield && player->facing * boss->facing < 0))
        player_boss_attack_struck(player, PLAYER_TARGET_BOSS, body);
    if (!boss->d1.weak && boss->weaken < BS01_WEAKEN) player_ray_tackle_bump(player);
}

/* StartMove: the move speed and acceleration (weakened slower, in Hellfire mode faster). */
static inline void bs01_speed(const BossBs05 *boss, float *speed, float *accel) {
    const Bs01Data *d = &boss->d1;
    *speed = d->weak ? BS01_SPEED * BS01_WEAK_RATE : d->hellfire ? BS01_SPEED + BS01_HELLFIRE_GAIN : BS01_SPEED;
    *accel = d->weak ? BS01_ACCEL * BS01_WEAK_RATE : d->hellfire ? BS01_ACCEL + BS01_HELLFIRE_GAIN : BS01_ACCEL;
}

/* CreateFirePillar on the floor under y. */
static inline void bs01_pillar(BossBs05 *boss, float y) {
    Bs01Data *d = &boss->d1;
    if (d->weak) return;
    int slot = 0;  /* a free one, else the oldest */
    for (int k = 0; k < BS01_PILLARS; k++) {
        if (d->pillars[k].t < 0.0f) { slot = k; break; }
        if (d->pillars[k].t > d->pillars[slot].t) slot = k;
    }
    Bs01Pillar *q = &d->pillars[slot];
    q->y = y;
    q->z = boss->arena[1];
    q->t = 0.0f;
    q->spawned = 0;
    d->last_pillar_index = slot;
}

/* CheckCreateFirePillar: one per SpanCreateFirePillarDistance passed. */
static inline void bs01_pillars_along(BossBs05 *boss) {
    Bs01Data *d = &boss->d1;
    if (d->weak) return;
    for (int guard = 0; guard < 8 && fabsf(boss->y - d->last_pillar) >= BS01_PILLAR_SPAN; guard++) {
        d->last_pillar += boss->y < d->last_pillar ? -BS01_PILLAR_SPAN : BS01_PILLAR_SPAN;
        bs01_pillar(boss, d->last_pillar);
    }
}

static inline void bs01_blast(BossBs05 *boss, float radius, float stay, const char *fx, const char *sound) {
    Bs01Data *d = &boss->d1;
    d->blast_t = -BS01_BLAST_DELAY;
    d->blast_stay = stay;
    d->blast_radius = radius * (d->weak ? 0.75f : 1.0f);  /* WeakenReducedExplosionRadiusRate */
    d->blast_pos[0] = boss->plane_x;
    d->blast_pos[1] = boss->y;
    d->blast_pos[2] = boss->z + 80.0f;
    d->blast_hit = 0;
    bs01_fx(d, fx, boss->plane_x, boss->y, boss->z);
    bs01_se(d, sound);
}

/* StartBodyFireEffect (all eleven) / StopBodyFireEffect (the head's stays). */
static inline void bs01_body_fire(BossBs05 *boss, int on) {
    Bs01Data *d = &boss->d1;
    if (on && (d->weak || d->body_fire)) return;
    if (on) bs01_se(d, "bs01_tackle");
    d->body_fire = on;
}

static inline void bs01_hellfire_mode(BossBs05 *boss, int on) {
    if (on && boss->d1.weak) return;
    boss->d1.hellfire = on;
}

/* BossDying.BeginState: every fire on him goes out. */
static inline void bs01_extinguish(BossBs05 *boss) {
    Bs01Data *d = &boss->d1;
    d->shield = d->fire_dash = d->elbow = d->charge = d->hell_charge = 0;
    bs01_body_fire(boss, 0);
    bs01_hellfire_mode(boss, 0);
}

static inline void bs01_enter(BossBs05 *boss, int state) {
    Bs01Data *d = &boss->d1;
    bs05_state(boss, state);
    d->phase = 0;
    switch (state) {
    case BS05_WAIT:
        bs01_anim(d, "Bs01_Stay", 1);
        boss->vy = 0;
        break;
    case BS01_TURN:
        bs01_anim(d, "Bs01_ReversionFirst", 0);
        boss->vy = 0;
        break;
    case BS01_SIGN: {
        static const char *const start[4] = {NULL, "Bs01_LariatHeraldStart", "Bs01_AerialHeraldStart",
                                             "Bs01_ExplosionHeraldStart"};
        bs01_anim(d, start[d->action], 0);
        d->sign_time = BS01_SIGN_TIME;
        d->sign_x = d->x;
        bs01_body_fire(boss, 1);
        if (d->action == BS01_LARIAT_ACT) d->voice = "bs01_voice3";
        if (d->action == BS01_AERIAL_ACT) {
            bs01_se(d, "bs01_aerial_herald");
            d->voice = "bs01_voice4";
        }
        if (d->action == BS01_EXPLOSION_ACT) d->voice = "bs01_voice5";
        break;
    }
    case BS01_MOVE:  /* StateMove.BeginState */
        bs01_anim(d, "Bs01_Run", 1);
        d->shield = 1;
        d->fire_dash = !d->weak;
        d->last_pillar = boss->y;
        d->move_start = boss->y;
        if (!d->weak) {
            bs01_se(d, "bs01_tackle");
            bs01_pillar(boss, boss->y);
        }
        if (d->action == BS01_EXPLOSION_ACT) bs01_se(d, "bs01_explosion_run");
        break;
    case BS01_LARIAT:
        bs01_anim(d, "Bs01_LariatAttack", 0);
        bs01_se(d, "bs01_lariat");
        d->hit_player = 0;
        d->elbow = 1;
        break;
    case BS01_LARIAT_RETURN:
        bs01_anim(d, "Bs01_LariatAttackReturn", 0);
        boss->vy = 0;
        d->elbow = 0;
        d->shield = d->fire_dash = 0;
        break;
    case BS01_LARIAT_END:
        bs01_anim(d, "Bs01_Stay", 1);
        boss->vy = 0;
        d->elbow = 0;
        d->shield = d->fire_dash = 0;
        break;
    case BS01_AERIAL: {
        bs01_anim(d, "Bs01_AerialAttack", 0);
        d->shield = d->fire_dash = 0;
        d->jump_from[0] = d->x, d->jump_from[1] = boss->y, d->jump_from[2] = boss->z;
        const float target = fmaxf(d->left, fminf(d->right, d->target_y));
        d->jump_to[0] = d->x, d->jump_to[1] = target, d->jump_to[2] = boss->z;
        d->jump_height = BS01_AERIAL_HEIGHT;
        d->jump_time = BS01_AERIAL_TIME;
        d->jump_t = 0.0f;
        d->allow_fine = 1;
        boss->vy = 0;
        bs01_se(d, "bs01_aerial_jump");
        break;
    }
    case BS01_AERIAL_LAND:
        bs01_anim(d, "Bs01_AerialAttackLanding", 0);
        d->allow_fine = 0;
        boss->z = boss->arena[1];
        bs01_blast(boss, BS01_AERIAL_RADIUS, 0.2f, "bs01_fallend", "bs01_aerial_land");
        d->shake = 0.6f;
        break;
    case BS01_AERIAL_RETURN: bs01_anim(d, "Bs01_AerialAttackReturn", 0); break;
    case BS01_EXPLOSION_HERALD:
        bs01_anim(d, "Bs01_ExplosionAttackHerald", 0);
        d->shield = d->fire_dash = 0;
        boss->vy = 0;
        /* CheckDeleteFirePillar: the pillar it stands in goes */
        if (d->last_pillar_index >= 0 && d->pillars[d->last_pillar_index].t >= 0.0f &&
            fabsf(d->pillars[d->last_pillar_index].y - boss->y) < BS01_RADIUS)
            d->pillars[d->last_pillar_index].t = BS01_PILLAR_LIFE - 0.3f;
        bs01_se(d, "bs01_explosion_herald");
        d->voice = "bs01_voice6";
        d->allow_fine = 2;
        d->charge = 1;
        break;
    case BS01_EXPLOSION:
        bs01_anim(d, "Bs01_ExplosionAttack", 0);
        d->charge = 0;
        d->allow_fine = 0;
        bs01_blast(boss, BS01_EXPLOSION_RADIUS, 0.1f, "bs01_explosion", "bs01_blast");
        d->shake = 0.6f;
        break;
    case BS01_EXPLOSION_RETURN: bs01_anim(d, "Bs01_ExplosionAttackReturn", 0); break;
    case BS01_HELLFIRE_JUMP:  /* StateHellfireStandby: ChangeHit(false) */
        bs01_anim(d, "Bs01_HellfireJumpHerald", 0);
        boss->vy = 0;
        d->jump_from[0] = d->x, d->jump_from[1] = boss->y, d->jump_from[2] = boss->z;
        d->jump_to[0] = BS01_HELLFIRE_X, d->jump_to[1] = d->sign_y, d->jump_to[2] = boss->arena[1] - 30.0f;
        d->jump_height = BS01_JUMP_HEIGHT;
        d->jump_time = BS01_JUMP_TIME;
        d->jump_t = -1.0f;
        break;
    case BS01_HELLFIRE_SIGN:
        bs01_anim(d, "Bs01_HellfireHeraldStart", 0);
        bs01_body_fire(boss, 1);
        bs01_hellfire_mode(boss, 1);
        break;
    case BS01_CATCH:  /* StateHellfireAttack: CatchPlayer */
        bs01_anim(d, "Bs01_HellfireAttackStart", 0);
        boss->vy = 0;
        d->shield = d->fire_dash = d->elbow = 0;
        d->hell_charge = 1;
        d->caught = 1;
        bs01_se(d, "bs01_catch");
        d->voice = "bs01_voice7";
        break;
    case BS01_RESORPTION:
        bs01_anim(d, d->damage_back ? "Bs01_DamageBack" : "Bs01_DamageFront", 0);
        d->shield = d->fire_dash = d->elbow = d->charge = d->hell_charge = 0;
        d->allow_fine = 0;
        d->voice = (bs05_rand(boss) & 1u) ? "bs01_voice10" : "bs01_voice9";
        break;
    default:
        break;
    }
}

/* SelectJumpMoveType + CheckTurnJumpMove: a random side, turning first when it faces the other one. */
static inline void bs01_go(BossBs05 *boss, int next) {
    Bs01Data *d = &boss->d1;
    const int side = (bs05_rand(boss) & 1u) ? 1 : -1;
    if (side != boss->facing) {
        d->turn_return = next;
        bs01_enter(boss, BS01_TURN);
    } else bs01_enter(boss, next);
}

/* GotoNextAction */
static inline void bs01_next_action(BossBs05 *boss, int health) {
    Bs01Data *d = &boss->d1;
    if (d->check_hellfire && !d->weak && health <= BS01_HEALTH / 2) {
        d->check_hellfire = 0;
        boss->ex_mode = 1;
        /* CheckTurnHellfire: face the chimney's middle */
        if ((d->sign_y < boss->y && boss->facing > 0) || (d->sign_y > boss->y && boss->facing < 0)) {
            d->turn_return = BS01_HELLFIRE_JUMP;
            bs01_enter(boss, BS01_TURN);
        } else bs01_enter(boss, BS01_HELLFIRE_JUMP);
        return;
    }
    for (int attempt = 0; attempt < 8; attempt++) {
        const unsigned r = bs05_rand(boss) % 16u;
        int action;
        if (d->pattern == 0) action = r < 8 ? BS01_LARIAT_ACT : BS01_AERIAL_ACT;
        else if (d->pattern == 1) action = r < 5 ? BS01_LARIAT_ACT : r < 10 ? BS01_AERIAL_ACT : BS01_EXPLOSION_ACT;
        else action = r < 5 ? BS01_LARIAT_ACT : r < 11 ? BS01_AERIAL_ACT : BS01_EXPLOSION_ACT;
        if (d->old[0] == d->old[1] && d->old[0] == action) continue;
        d->old[1] = d->old[0];
        d->old[0] = action;
        d->action = action;
        break;
    }
    bs01_go(boss, BS01_SIGN);
}

/* UpdateJumpMoveLocation: Y (and X towards the Hellfire spot) eased out, Z up then down over the halves. */
static inline int bs01_jump(BossBs05 *boss, float dt) {
    Bs01Data *d = &boss->d1;
    d->jump_t = fminf(d->jump_time, d->jump_t + dt);
    const float t = d->jump_time > 0 ? d->jump_t / d->jump_time : 1.0f, out = 1.0f - (1.0f - t) * (1.0f - t);
    boss->y = d->jump_from[1] + (d->jump_to[1] - d->jump_from[1]) * out;
    d->x = d->jump_from[0] + (d->jump_to[0] - d->jump_from[0]) * out;
    const float top = d->jump_from[2] + d->jump_height;
    if (t < 0.5f) {
        const float u = t * 2.0f;
        boss->z = d->jump_from[2] + (top - d->jump_from[2]) * (1.0f - (1.0f - u) * (1.0f - u));
    } else {
        const float u = (t - 0.5f) * 2.0f;
        boss->z = top + (d->jump_to[2] - top) * u * u;
    }
    return d->jump_t >= d->jump_time;
}

static inline void bs01_intro_phase(Bs01Data *d, int phase) {
    d->intro_scene = phase;
    d->intro_scene_t = 0;
}

static inline void bs01_intro_begin(BossBs05 *b) {
    b->y = BS01_INTRO_Y;
    b->z = BS01_INTRO_FEET;
    b->d1.x = BS01_INTRO_X - b->plane_x;
    b->walk_in = 1;
    b->intro_t = -1;
    b->card_t = .4625f;  /* the .0625 s BossNotifyState poll, then Delay_34 .4 */
    bs01_intro_phase(&b->d1, BS01_INTRO_APPROACH);
    if (b->ray_player) b->d7.card_skipped = 1;
}

static inline void bs01_intro_update(BossBs05 *b, Player *p, float dt) {
    Bs01Data *d = &b->d1;
    d->intro_scene_t += dt;
    const float t = d->intro_scene_t;
    switch (d->intro_scene) {
    case BS01_INTRO_APPROACH:
        if (t >= 1.0f - 1e-5f) bs01_intro_phase(d, BS01_INTRO_WALK);  /* Delay_2 */
        break;
    case BS01_INTRO_WALK:
        if (!bs01_walking(b, p) && p->grounded) {
            b->walk_in = 0;
            bs05_arena_walls(b);
            bs01_intro_phase(d, BS01_INTRO_SETTLE);
        }
        break;
    case BS01_INTRO_SETTLE:
        /* Delay_3, a second move to the same (already reached) note, then Delay_4. */
        if (t < 2.0f - 1e-5f) break;
        if (b->ray_player) {  /* SeqCond_PlayerType Ray: NotifyStartFade right away, he waits on his perch */
            b->intro_t = bs05_card_white(b) - bs05_card_fade(b);
            bs01_intro_phase(d, BS01_INTRO_POSE);
        } else bs01_intro_phase(d, BS01_INTRO_BACK);
        break;
    case BS01_INTRO_BACK:
        if (!b->hold) {
            bs01_anim(d, "Bs01_Turn", 0);
            bs01_intro_phase(d, BS01_INTRO_TURN);
        }
        break;
    case BS01_INTRO_TURN:
        if (t >= .783333f) {
            bs01_anim(d, "Bs01_Stay", 1);
            if (b->hold) d->intro_scene_t = .783333f;
            else if (t >= .783333f + .8f) bs01_intro_phase(d, BS01_INTRO_FIRE);
        }
        break;
    case BS01_INTRO_FIRE:
        if (t < .2f) bs01_anim(d, "Bs01_FireHeraldStart", 0);
        else if (t < .7f) bs01_anim(d, "Bs01_FireHerald", 1);
        else if (t < 1.45f) {
            if (!d->walls) {
                d->walls = 1;
                bs01_body_fire(b, 1);
            }
            bs01_anim(d, "Bs01_Fire", 0);
        } else if (t < 2.45f) bs01_anim(d, "Bs01_Stay", 1);
        else if (t < 2.6f) bs01_anim(d, "Bs01_JumpHerald", 0);
        else {
            d->jump_from[0] = d->x;
            d->jump_from[1] = b->y;
            d->jump_from[2] = b->z;
            d->jump_to[0] = 0;
            d->jump_to[1] = BS01_SPAWN_Y - 500;
            d->jump_to[2] = b->arena[1];
            d->jump_height = BS01_JUMP_HEIGHT * 2;
            d->jump_time = BS01_INTRO_JUMP_TIME;
            d->jump_t = 0;
            bs01_se(d, "bs01_jump");
            bs01_anim(d, "Bs01_JumpStart", 0);
            bs01_intro_phase(d, BS01_INTRO_JUMP);
        }
        break;
    case BS01_INTRO_JUMP:
        bs01_jump(b, dt);
        if (t >= .2f) bs01_anim(d, "Bs01_JumpTop", 0);
        if (t >= BS01_INTRO_JUMP_TIME * .5f) {
            /* BossAppearingLand sets AppearEndLocation at the apex, then switches to falling physics. */
            d->x = 0;
            b->y = BS01_SPAWN_Y;
            b->z = b->arena[1] + BS01_JUMP_HEIGHT * 2;
            b->vz = 0;
            bs01_anim(d, "Bs01_JumpDown", 0);
            bs01_intro_phase(d, BS01_INTRO_DROP);
        }
        break;
    case BS01_INTRO_DROP:
        b->vz = fmaxf(-3000, b->vz - 3 * BS05_GRAVITY * dt);
        b->z += b->vz * dt;
        if (b->z <= b->arena[1]) {
            b->z = b->arena[1];
            b->vz = 0;
            bs01_anim(d, "Bs01_JumpLanding", 0);
            bs01_se(d, "bs01_land");
            bs01_intro_phase(d, BS01_INTRO_LAND);
        }
        break;
    case BS01_INTRO_LAND:
        if (t >= .233333f) {
            bs01_anim(d, "Bs01_Stay", 1);
            if (!b->hold) {
                b->intro_t = 0;
                bs01_anim(d, "Bs01_Appearance1", 0);
                bs01_intro_phase(d, BS01_INTRO_POSE);
            }
        }
        break;
    case BS01_INTRO_POSE: {
        const float before = b->intro_t;
        if (!b->hold) b->intro_t += dt;
        if (b->intro_t >= .4f && !b->ray_player) bs01_anim(d, "Bs01_Appearance2", 0);
        const float white = bs05_card_white(b);
        if (before < white && b->intro_t >= white) {
            p->y = p->previous_y = BS01_NOTE5_Y;
            p->z = p->previous_z = b->arena[1];
            p->vy = p->vz = 0;
            p->facing = p->grounded = 1;
            if (b->ray_player) {
                d->x = 0;
                b->y = BS01_SPAWN_Y;
                b->z = b->arena[1];
                b->vz = 0;
                b->facing = -1;
                d->walls = 1;
                bs01_body_fire(b, 1);
                bs01_anim(d, "Bs01_Stay", 1);
            }
        }
        if (b->intro_t >= bs05_card_end(b)) bs01_enter(b, BS05_WAIT);
        break;
    }
    }
}

static inline void bs01_defeat_fall(BossBs05 *b, float dt) {
    if (b->z > b->arena[1]) {
        b->z += (b->vz - .5f * BS05_GRAVITY * dt) * dt;
        b->vz -= BS05_GRAVITY * dt;
    }
    if (b->z <= b->arena[1]) {
        b->z = b->arena[1];
        b->vz = 0;
    }
}

static inline void bs01_defeat_pose(BossBs05 *b, float time) {
    const float back_end = 20.0f / 60.0f, recovery_end = back_end + 11.0f / 60.0f;
    const float collapse_end = BS01_DEFEAT_REPAIR_TIME + BS01_COLLAPSE_TIME;
    const char *clip;
    float start;
    int loop = 0;
    if (time < back_end) clip = "Bs01_DamageBack", start = 0;
    else if (time < recovery_end) clip = "Bs01_DamageBackReturn", start = back_end;
    else if (time < BS01_DEFEAT_REPAIR_TIME) clip = "Bs01_Stay", start = recovery_end, loop = 1;
    else if (time < collapse_end) clip = "Bs01_CollapseStart", start = BS01_DEFEAT_REPAIR_TIME;
    else clip = "Bs01_CollapseStay", start = collapse_end, loop = 1;
    bs01_anim(&b->d1, clip, loop);
    b->d1.anim_t = time - start;
    b->state_t = time;
}

/* Runs along its facing; returns 1 when it reached its side's wall (CheckEndLariat). */
static inline int bs01_run(BossBs05 *boss, float speed, float accel, float dt) {
    Bs01Data *d = &boss->d1;
    const float target = boss->facing * speed;
    boss->vy = boss->vy < target ? fminf(target, boss->vy + accel * dt) : fmaxf(target, boss->vy - accel * dt);
    const float next = boss->y + boss->vy * dt;
    if (boss->facing < 0 && next <= d->left) { boss->y = d->left; boss->vy = 0; return 1; }
    if (boss->facing > 0 && next >= d->right) { boss->y = d->right; boss->vy = 0; return 1; }
    boss->y = next;
    return 0;
}

/* SearchMultiPlayerBox: Beck's centre inside the box half (y, z) ahead of it by ahead. */
static inline int bs01_box_has(const BossBs05 *boss, const Player *player, float ahead, float half_y, float half_z) {
    if (player->dead_time > 0 || player->hidden) return 0;
    const float cy = boss->y + boss->facing * ahead, cz = boss->z + 80.0f;
    return fabsf(player->y - cy) <= half_y && fabsf(player->z + 64.0f - cz) <= half_z;
}

static inline void bs01_hold_player(const BossBs05 *boss, Player *player) {
    const Bs01Data *d = &boss->d1;
    player->y = player->previous_y = d->sockets_valid ? d->sockets[BS01_SOCKET_HOLD][1] : boss->y + boss->facing * 40.0f;
    player->z = player->previous_z = (d->sockets_valid ? d->sockets[BS01_SOCKET_HOLD][2] : boss->z + 74.0f) - 64.0f;
    player->vy = player->vz = 0;
    player->facing = boss->facing > 0 ? -1 : 1;
}

static inline int bs01_update(BossBs05 *boss, Player *player, Enemies *enemies, AudioMixer *mixer, int *health,
                              float dt) {
    (void)enemies;
    (void)mixer;
    Bs01Data *d = &boss->d1;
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
    if (!bs05_active(boss)) {
        if (d->caught) { player->demo = 0; d->caught = 0; }
        return 0;
    }
    if (player->dead_time > 0) {
        if (d->caught) { player->demo = 0; d->caught = 0; }
        return 0;
    }
    boss->t += dt;
    boss->state_t += dt;
    d->anim_t += dt;
    boss->flash = fmaxf(0, boss->flash - dt);
    boss->invincible = fmaxf(0, boss->invincible - dt);
    d->shake = fmaxf(0, d->shake - dt);
    if (boss->state != BS05_INTRO && boss->state != BS05_DYING) boss->fight_t += dt;
    if (d->rehellfire_t > 0 && (d->rehellfire_t -= dt) <= 0) d->check_hellfire = 1;  /* ReDoHellfire */
    if (boss->state != BS05_INTRO && boss->state != BS05_DYING) d->walls = 1;  /* BossReadyBattle: CreateFireWall */
    bs01_shots(boss, player);
    bs01_melee(boss, player);
    if (!d->weak && boss->weaken >= BS01_WEAKEN && boss->state != BS05_DYING && boss->state != BS05_DEAD &&
        boss->state != BS05_INTRO) {  /* StartWeaken: the fire goes out, it slows down */
        d->weak = 1;
        boss->weak_t = 0;
        d->heal_t = BS01_HEAL_DELAY;
        bs01_body_fire(boss, 0);
        bs01_hellfire_mode(boss, 0);
        d->fire_dash = 0;
    }
    if (d->weak) {
        boss->weak_t += dt;
        if ((d->heal_t -= dt) <= 0.0f) {
            boss->weaken -= BS01_HEAL;
            d->heal_t += 1.0f;
            if (boss->weaken <= 0.0f) boss->weaken = 0.0f, d->weak = 0;
        }
    }
    float speed, accel;
    bs01_speed(boss, &speed, &accel);
    switch (boss->state) {
    case BS05_INTRO:
        if (d->intro_scene) {
            bs01_intro_update(boss, player, dt);
            break;
        }
        /* BossAppearing (AppearTurn), BossAppearingFire (FireHeraldStart, the walls catch fire with the Fire,
           the jump down onto AppearEndLocation), BattlePose (Appearance) */
        if (!boss->hold) {
            if (boss->intro_t < 0) boss->intro_t = 0;
            boss->intro_t += dt;
            const float t = boss->intro_t;
            if (t < 0.783f) bs01_anim(d, "Bs01_Turn", 0);
            else if (t < 0.983f) bs01_anim(d, "Bs01_FireHeraldStart", 0);
            else if (t < 1.483f) bs01_anim(d, "Bs01_FireHerald", 1);
            else if (t < 2.233f) {
                if (!d->walls) {  /* AppearFireSeqState 2: StartBodyFireEffect, CreateFireWall */
                    d->walls = 1;
                    bs01_body_fire(boss, 1);
                }
                bs01_anim(d, "Bs01_Fire", 0);
            } else if (t < 3.6f) bs01_anim(d, "Bs01_Stay", 1);
            else if (t < 4.0f) bs01_anim(d, "Bs01_Appearance1", 0);  /* BattlePose: Appearance1 .4 s, then 2 */
            else bs01_anim(d, "Bs01_Appearance2", 0);
            if (t >= bs05_card_end(boss)) {
                boss->facing = -1;
                bs01_body_fire(boss, 1);
                bs01_enter(boss, BS05_WAIT);
            }
        }
        break;
    case BS05_WAIT:  /* StateStay */
        if (boss->state_t >= BS01_STAY + (d->weak ? BS01_WEAK_DELAY : 0.0f)) bs01_next_action(boss, *health);
        break;
    case BS01_TURN:  /* ReversionFirst, flip, ReversionSecond */
        if (d->phase == 0 && d->anim_t >= 0.117f) {
            boss->facing = -boss->facing;
            bs01_anim(d, "Bs01_ReversionSecond", 0);
            d->phase = 1;
        } else if (d->phase == 1 && d->anim_t >= 0.133f) {
            if (d->turn_return == BS01_DIVERGE) {
                d->action = 0;
                bs01_enter(boss, BS01_DIVERGE);
            } else bs01_enter(boss, d->turn_return);
        }
        break;
    case BS01_DIVERGE: {  /* StateHellfireSignReturn: DivergenceAction */
        const unsigned r = bs05_rand(boss) % 16u;
        d->action = r < 5 ? BS01_LARIAT_ACT : r < 11 ? BS01_AERIAL_ACT : BS01_EXPLOSION_ACT;
        bs01_enter(boss, BS01_SIGN);
        break;
    }
    case BS01_SIGN: {
        static const char *const loops[4] = {NULL, "Bs01_LariatHerald", "Bs01_AerialHerald", "Bs01_ExplosionHerald"};
        static const float starts[4] = {0, 0.383f, 0.4f, 0.4f};
        if (d->phase == 0 && d->anim_t >= starts[d->action]) {
            d->phase = 1;
            bs01_anim(d, loops[d->action], 1);
            if (d->action == BS01_LARIAT_ACT) bs01_se(d, "bs01_ground_beat");
        }
        const float total = starts[d->action] + d->sign_time;
        if (d->sign_x < 0.0f) d->x = d->sign_x * fmaxf(0.0f, 1.0f - boss->state_t / total);  /* back from the Hellfire spot */
        if (d->x > -1.0f) d->x = 0.0f;
        if (d->phase == 1 && boss->state_t >= total) {
            d->x = 0.0f;
            bs01_enter(boss, BS01_MOVE);
        }
        break;
    }
    case BS01_MOVE: {
        const int wall = bs01_run(boss, speed, accel, dt);
        bs01_pillars_along(boss);
        if (d->action == BS01_LARIAT_ACT) {
            if (bs01_box_has(boss, player, 100.0f, 100.0f, 80.0f)) bs01_enter(boss, BS01_LARIAT);
            else if (wall) bs01_enter(boss, BS01_LARIAT_END);
        } else if (d->action == BS01_AERIAL_ACT) {
            /* CheckEndAerialBurstMove (port: a wall ends the run too) */
            if ((fabsf(boss->y - d->move_start) > BS01_AERIAL_DISTANCE &&
                 fabsf(player->y - boss->y) <= BS01_AERIAL_REACH) || wall) {
                d->target_y = player->y;
                bs01_enter(boss, BS01_AERIAL);
            }
        } else if (wall || bs01_box_has(boss, player, 300.0f, 300.0f, 1000.0f)) {
            bs01_enter(boss, BS01_EXPLOSION_HERALD);
        }
        break;
    }
    case BS01_LARIAT: {
        float lariat_speed = d->weak ? BS01_LARIAT_SPEED * BS01_WEAK_RATE : BS01_LARIAT_SPEED;
        if (!d->hit_player) bs01_run(boss, lariat_speed, BS01_LARIAT_ACCEL, dt);
        else {
            const float next = boss->y + boss->vy * dt;
            boss->y = fmaxf(d->left, fminf(d->right, next));
        }
        bs01_pillars_along(boss);
        /* CheckHitPlayerBox (LariatHitBox ahead): momentum (0, 4500, 500) */
        if (!d->hit_player && bs01_box_has(boss, player, 100.0f, 100.0f + 34.0f, 80.0f + 64.0f) &&
            player_vulnerable(player)) {
            d->hit_player = 1;
            player_hurt_combat(player, BS01_DAMAGE, boss->y);
            bs01_fx(d, "bs01_flamehit", boss->plane_x, player->y, player->z + 64.0f);
        }
        if (d->anim_t >= 0.317f) bs01_enter(boss, BS01_LARIAT_RETURN);
        break;
    }
    case BS01_LARIAT_RETURN:
        if (d->anim_t >= 0.267f) bs01_enter(boss, BS01_LARIAT_END);
        break;
    case BS01_LARIAT_END:  /* Sleep(0.3) */
        if (boss->state_t >= 0.3f) bs01_enter(boss, BS05_WAIT);
        break;
    case BS01_AERIAL:
        if (bs01_jump(boss, dt)) bs01_enter(boss, BS01_AERIAL_LAND);
        break;
    case BS01_AERIAL_LAND:
        if (d->anim_t >= 0.417f) bs01_enter(boss, BS01_AERIAL_RETURN);
        break;
    case BS01_AERIAL_RETURN:
        if (d->anim_t >= 0.417f) bs01_enter(boss, BS05_WAIT);
        break;
    case BS01_EXPLOSION_HERALD:
        if (d->anim_t >= 0.417f) bs01_enter(boss, BS01_EXPLOSION);
        break;
    case BS01_EXPLOSION:
        if (d->anim_t >= 0.117f) bs01_enter(boss, BS01_EXPLOSION_RETURN);
        break;
    case BS01_EXPLOSION_RETURN:
        if (d->anim_t >= 0.233f) bs01_enter(boss, BS05_WAIT);
        break;
    case BS01_HELLFIRE_JUMP:
        if (d->jump_t < 0.0f) {
            if (d->anim_t >= 0.233f) {
                d->jump_t = 0.0f;
                bs01_se(d, "bs01_jump");
                d->voice = (bs05_rand(boss) & 1u) ? "bs01_voice2" : "bs01_voice1";
            }
        } else {
            const float t = d->jump_t / d->jump_time;
            bs01_anim(d, t < 0.15f ? "Bs01_HellfireJumpStart" : t < 0.5f ? "Bs01_HellfireJumpUp" :
                         t < 0.7f ? "Bs01_HellfireJumpTop" : "Bs01_HellfireJumpDown", t < 0.15f || (t >= 0.5f && t < 0.7f) ? 0 : 1);
            if (bs01_jump(boss, dt)) {
                bs01_se(d, "bs01_land");
                bs01_enter(boss, BS01_HELLFIRE_SIGN);
            }
        }
        break;
    case BS01_HELLFIRE_SIGN:
        if (d->phase == 0 && boss->state_t >= 0.2f) {
            d->phase = 1;
            bs01_se(d, "bs01_charge");
        }
        if (d->phase == 1 && d->anim_t >= 0.967f) {
            d->phase = 2;
            bs01_anim(d, "Bs01_HellfireHerald", 1);
        }
        if (d->phase == 2 && d->anim_t >= BS01_HELLFIRE_HOLD) {
            d->phase = 3;
            bs01_anim(d, "Bs01_HellfireHeraldEnd", 0);
        }
        if (d->phase == 3 && d->anim_t >= 0.2f) bs01_go(boss, BS01_DIVERGE);
        break;
    case BS01_CATCH:
        if (d->caught) {
            bs01_hold_player(boss, player);
            player->demo = 1;
        }
        if (d->phase == 0 && d->anim_t >= 0.15f) {
            d->phase = 1;
            bs01_anim(d, "Bs01_HellfireAttack", 1);
        }
        if (d->phase <= 1 && boss->state_t >= BS01_CATCH_TIME) {
            /* Port: ordinary heavy damage instead of InstantDeathPlayer. */
            d->phase = 2;
            d->hell_charge = 0;
            bs01_se(d, "bs01_hellfire");
            d->voice = "bs01_voice8";
            bs01_fx(d, "bs01_hellfire", boss->plane_x + d->x, boss->y, boss->z);
            d->shake = 1.0f;
            player->demo = 0;
            d->caught = 0;
            player_hurt_combat(player, BS01_HELLFIRE_DAMAGE, boss->y);
            bs01_body_fire(boss, 0);
            bs01_hellfire_mode(boss, 0);
            bs01_anim(d, "Bs01_Stay", 1);
        }
        if (d->phase == 2 && boss->state_t >= BS01_CATCH_TIME + 2.25f) {
            d->phase = 3;
            bs01_anim(d, "Bs01_Restoration", 0);
            bs01_body_fire(boss, 1);
            bs01_hellfire_mode(boss, 1);
        }
        if (d->phase == 3 && d->anim_t >= 0.567f + 0.5f) bs01_enter(boss, BS05_WAIT);
        break;
    case BS01_RESORPTION:
        /* the hit back away from Beck's dash, then DamageFront/BackReturn once landed */
        boss->vz -= BS05_GRAVITY * dt;
        boss->y = fmaxf(d->left, fminf(d->right, boss->y + boss->vy * dt));
        boss->z += boss->vz * dt;
        if (boss->z <= boss->arena[1]) boss->z = boss->arena[1], boss->vz = 0, boss->vy = 0;
        if (d->phase == 0 && boss->state_t >= BS01_HIT_BACK_TIME) {
            d->phase = 1;
            bs01_anim(d, d->damage_back ? "Bs01_DamageBackReturn" : "Bs01_DamageFrontReturn", 0);
        }
        if (d->phase == 1 && d->anim_t >= 0.183f && boss->z <= boss->arena[1]) bs01_enter(boss, BS05_WAIT);
        break;
    case BS05_DYING:
        bs01_defeat_fall(boss, dt);
        if (boss->state_t >= BS05_DYING_TIME) {
            d->walls = 0;
            bs05_state(boss, BS05_DEAD);
        }
        break;
    default:
        break;
    }
    /* the fire pillars rise and burn */
    float player_bounds[4];
    player_box(player, player_bounds);
    const int can_hurt = player->dead_time <= 0 && player_vulnerable(player) && !d->caught;
    for (int k = 0; k < BS01_PILLARS; k++) {
        Bs01Pillar *q = &d->pillars[k];
        if (q->t < 0.0f) continue;
        q->t += dt;
        if (q->t >= BS01_PILLAR_LIFE) { q->t = -1.0f; continue; }
        const float height = BS01_PILLAR_HEIGHT * fminf(1.0f, q->t / BS01_PILLAR_RISE);
        if (can_hurt && q->t < BS01_PILLAR_HIT && player_bounds[0] < q->y + 48.0f && player_bounds[2] > q->y - 48.0f &&
            player_bounds[1] < q->z + height && player_bounds[3] > q->z)
            player_hurt_combat(player, BS01_DAMAGE, q->y);
    }
    /* the explosions: TimeBeforeExplode, then DoExplosionDamageStayTime of damage in the radius */
    if (d->blast_radius > 0.0f) {
        d->blast_t += dt;
        if (d->blast_t >= d->blast_stay) d->blast_radius = 0.0f;
        else if (d->blast_t >= 0.0f && !d->blast_hit) {
            const float dy = player->y - d->blast_pos[1], dz = player->z + 64.0f - d->blast_pos[2];
            if (can_hurt && dy * dy + dz * dz < d->blast_radius * d->blast_radius) {
                d->blast_hit = 1;
                player_hurt_combat(player, BS01_DAMAGE, d->blast_pos[1]);
            }
        }
    }
    /* the fire walls at both ends */
    if (d->walls && can_hurt) {
        const float walls[2] = {BS01_FIREWALL_L, BS01_FIREWALL_R};
        for (int k = 0; k < 2; k++)
            if (player_bounds[0] < walls[k] + BS01_FIREWALL_RADIUS && player_bounds[2] > walls[k] - BS01_FIREWALL_RADIUS) {
                player_hurt_combat(player, BS01_DAMAGE, walls[k]);
                break;
            }
    }
    float box[4];
    bs01_box(boss, box);
    const int vertical = player_bounds[1] < box[3] && player_bounds[3] > box[1];
    const int near_plane = d->x > BS01_HELLFIRE_X * 0.5f;
    /* Resorption: Health -= WeakenAccumulationDamage (or BossBeforeDying), NotifyResorption */
    if (d->weak && near_plane && boss->state != BS05_DYING && boss->state != BS01_CATCH && player->dead_time <= 0 &&
        (player->dashing || player->swept_dash || player->swoop == SWOOP_DIVE) && vertical &&
        player_bounds[0] < box[2] + 200 && player_bounds[2] > box[0] - 200) {
        boss->absorb_level = enemy_resorption_level(boss->weak_t);
        boss->absorb_pos[0] = boss->plane_x;
        boss->absorb_pos[1] = boss->y;
        boss->absorb_pos[2] = boss->z + 80;
        boss->slow_delay = .01f;
        if (d->allow_fine) boss->bat.fine_play++;  /* SetFinePlayFlag */
        d->allow_fine = 0;
        d->weak = 0;
        d->blast_radius = 0.0f;
        d->damage_back = player->vy * boss->facing > 0;  /* CheckDamageDirection */
        const float away = d->damage_back ? boss->facing : -boss->facing;
        if (*health - (int)boss->weaken > 0) {
            *health -= (int)boss->weaken;
            memcpy(boss->xel_pos, boss->absorb_pos, sizeof(boss->xel_pos));
            boss->xel_life = 3;
            boss->xel_speed = 0;
            boss->weaken = 0;
            boss->invincible = 0.5f;
            d->pattern = *health * 100 > BS01_HEALTH * 75 ? 0 : *health * 100 > BS01_HEALTH * 50 ? 1 : 2;
            if (!d->check_hellfire && d->rehellfire_t <= 0) d->rehellfire_t = BS01_REHELLFIRE;
            boss->vy = away * BS01_HIT_BACK_SPEED * 0.7071f;
            boss->vz = BS01_HIT_BACK_SPEED * 0.7071f;
            d->x = 0.0f;
            bs01_enter(boss, BS01_RESORPTION);
        } else {
            *health = 0;
            boss->xel_life = 0;
            boss->weaken = 0;
            bs01_extinguish(boss);
            boss->vy = 0;
            boss->vz = fminf(0, boss->vz);
            bs01_anim(d, d->damage_back ? "Bs01_DamageBack" : "Bs01_DamageFront", 0);
            d->voice = "bs01_voice11";
            bs05_state(boss, BS05_DYING);
        }
        return 1;
    }
    /* touching it: MyHitAttack 4, the shield's 4; in Hellfire mode it catches Beck */
    if (bs01_hittable(boss) && near_plane && !d->weak && boss->state != BS01_RESORPTION && can_hurt && vertical &&
        player_bounds[0] < box[2] && player_bounds[2] > box[0]) {
        if (d->hellfire) {
            bs01_enter(boss, BS01_CATCH);
            player_add_event(player, PEV_GRABBED, player->y, player->z, player->plane_x);
        }
        else player_hurt_combat(player, BS01_DAMAGE, boss->y);
    }
    return 0;
}

/* The socket positions of the frame just drawn (body fire, the Hellfire grab). */
static inline void bs01_store_sockets(BossBs05 *boss, const Character *c, const float (*skin)[12],
                                      const float model[12]) {
    Bs01Data *d = &boss->d1;
    d->sockets_valid = 1;
    for (int k = 0; k < BS01_SOCKETS; k++)
        if (!character_socket(c, BS01_SOCKET_NAMES[k], skin, model, d->sockets[k])) d->sockets_valid = 0;
}

static inline int bs01_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]) {
    const Bs01Data *d = &boss->d1;
    if (boss->state == BS05_IDLE && d->cameo) {  /* SkeletalMeshActorMAT_2 in SubSeq_Bs01_Demo, facing Beck */
        *clip = d->cameo == 2 ? "Bs01_Fire" : "Bs01_Stay";
        *time = d->cameo_t;
        *loop = d->cameo != 2;
        const float m[12] = {-1, 0, 0, 0, -1, 0, 0, 0, 1, 832.0f, 36448.0f, 1956.0f};
        memcpy(model, m, sizeof(m));
        return 1;
    }
    if (boss->state == BS05_IDLE) return 0;
    *clip = d->anim ? d->anim : "Bs01_Stay";
    *time = d->anim_t;
    *loop = d->anim_loop;
    if (boss->state == BS05_INTRO && boss->intro_t < 0 && !d->intro_scene) {
        *clip = "Bs01_BackStay";
        *time = boss->t;
        *loop = 1;
    }
    /* Facing left: turned round, the pose mirrored (bs01_mirrored, AnimNodeMirror). */
    const float side = boss->facing > 0 ? 1.0f : -1.0f;
    const float m[12] = {side, 0, 0, 0, side, 0, 0, 0, 1, boss->plane_x + d->x, boss->y, boss->z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* priority: kept over the pillars when the instance budget runs out */
static inline void bs01_attached(EffectWorld *world, int *handle, const char *system, int on, const float at[3],
                                 int priority) {
    if (!on) {
        if (*handle >= 0) fx_deactivate(world, *handle);
        *handle = -1;
        return;
    }
    if (!fx_alive(world, *handle))
        *handle = priority ? fx_spawn_projectile(world, effects_find(world->lib, system), at)
                           : fx_spawn(world, effects_find(world->lib, system), at);
    fx_move(world, *handle, at);
}

static inline void bs01_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer) {
    Bs01Data *d = &boss->d1;
    if (mixer && mixer->cue_bank) {
        for (int k = 0; k < d->sound_count; k++)
            audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, d->sounds[k]), 1);
        if (d->voice) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, d->voice), 1);
        const int walls = d->walls && bs05_active(boss);
        if (walls != d->firewall_sound) {  /* FireWallLoopSe */
            const int cue = audio_find_cue(mixer->cue_bank, "bs01_firewall");
            if (walls) audio_play_bank_cue(mixer, cue, 1);
            else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
            d->firewall_sound = walls;
        }
    }
    d->sound_count = 0;
    d->voice = NULL;
    for (int k = 0; k < d->burst_count; k++)
        fx_spawn(world, effects_find(world->lib, d->bursts[k].system), d->bursts[k].pos);
    d->burst_count = 0;
    bs05_effects(boss, world, mixer);
    const int active = bs05_active(boss) || boss->state == BS05_DEAD;
    const float x = boss->plane_x + d->x;
    float center[3] = {x, boss->y, boss->z + 80.0f};
    if (d->sockets_valid) memcpy(center, d->sockets[BS01_SOCKET_CENTER], sizeof(center));
    /* CreateFireWall: bs01_crash at both ends */
    for (int k = 0; k < 2; k++) {
        const float at[3] = {boss->plane_x, k ? BS01_FIREWALL_R : BS01_FIREWALL_L, boss->arena[1]};
        bs01_attached(world, &d->wall_fx[k], "bs01_crash", d->walls && active, at, 1);
    }
    /* CreateBodyFireEffect: BodyFireTemplate[0..10] on SocketName[0..10]; the head's always, the rest while
       StartBodyFireEffect; the Hellfire's on F_Spine2 */
    static const int sockets[BS01_BODY_FX] = {BS01_SOCKET_HEAD, BS01_SOCKET_SPINE, BS01_SOCKET_HIP,
                                              BS01_SOCKET_LSHOULDER, BS01_SOCKET_RSHOULDER, BS01_SOCKET_LARM,
                                              BS01_SOCKET_RARM, BS01_SOCKET_LHAND, BS01_SOCKET_RHAND,
                                              BS01_SOCKET_LLEG, BS01_SOCKET_RLEG};
    static const char *const systems[BS01_BODY_FX] = {
        "bs01_bodyfire_head", "bs01_bodyfire_chest", "bs01_bodyfire_hip",  "bs01_bodyfire_arm",
        "bs01_bodyfire_arm",  "bs01_bodyfire_arm",   "bs01_bodyfire_arm", "bs01_bodyfire_hand",
        "bs01_bodyfire_hand", "bs01_bodyfire_leg",   "bs01_bodyfire_leg"};
    for (int k = 0; k < BS01_BODY_FX; k++) {
        float at[3] = {x, boss->y, boss->z + (k ? 100.0f : 200.0f)};
        if (d->sockets_valid) memcpy(at, d->sockets[sockets[k]], sizeof(at));
        const int on = active && boss->state != BS05_DEAD && boss->state != BS05_DYING && (k == 0 ? !d->weak : d->body_fire);
        bs01_attached(world, &d->body_fx[k], systems[k], on, at, k < 2);
        fx_set_foreground(world, d->body_fx[k], 1);  /* Pyrogen burns on his card too */
    }
    float spine[3] = {x, boss->y, boss->z + 114.0f};
    if (d->sockets_valid) memcpy(spine, d->sockets[BS01_SOCKET_SPINE], sizeof(spine));
    bs01_attached(world, &d->hell_fx, "bs01_bodyfire_hellfire", active && d->hellfire, spine, 1);
    bs01_attached(world, &d->dash_fx, "bs01_firedash", active && d->fire_dash, center, 0);
    bs01_attached(world, &d->charge_fx, "bs01_explosion_charge", active && d->charge, center, 1);
    bs01_attached(world, &d->hell_charge_fx, "bs01_hellfire_charge", active && d->hell_charge, center, 1);
    const float root[3] = {x, boss->y, boss->z};
    bs01_attached(world, &d->elbow_fx, "bs01_elbow", active && d->elbow, root, 1);
    if (d->hit_fire && active) {  /* CreateHitBodyFireEffect, only while the body burns */
        if (d->body_fire) fx_spawn(world, effects_find(world->lib, "bs01_bodyfire_hit"), spine);
    }
    d->hit_fire = 0;
    for (int k = 0; k < BS01_PILLARS; k++) {
        Bs01Pillar *q = &d->pillars[k];
        if (q->t >= 0.0f && !q->spawned && active) {
            /* every other pillar's flames (the effect budget); all of them burn */
            const float at[3] = {boss->plane_x, q->y, q->z};
            if (!(d->pillar_count++ & 1)) q->fx = fx_spawn(world, effects_find(world->lib, "bs01_firepillar"), at);
            q->spawned = 1;
        } else if ((q->t < 0.0f || !active) && q->fx >= 0) {
            fx_deactivate(world, q->fx);
            q->fx = -1;
        }
    }
}

/* Facing left (and the cameo facing Beck) plays the clips mirrored (character_mirror). */
static inline int bs01_mirrored(const BossBs05 *b) {
    return (b->state != BS05_IDLE && b->facing < 0) || (b->state == BS05_IDLE && b->d1.cameo);
}

#endif
