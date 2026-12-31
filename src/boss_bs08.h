#ifndef MN9_BOSS_BS08_H
#define MN9_BOSS_BS08_H
/* Countershade (MN9Bs08Pawn, Bs08_Battle), the Capitol boss in Map12_WH08's Oval Office (SeqEvent_Touch_16 on
   Trigger_16 starts it; SeqAct_ActorFactoryBoss spawns it at Note_0, its BaseLocation). A reduced port of the class
   script:
   - the points (MN9Bs08PawnBase RelativeLoc[1..8] from BaseLocation): 1 / 2 the air conditioners high on the walls,
     3 / 4 the chandelier, 5 / 6 the floor's ends, 7 / 8 the sofas (the hubs of either side);
   - StateStaySit: after a landing on the target point PreAttackTime (0.4) -> the attack, after the attack StayTime
     (0.4) -> StayTimer2: SetAttackType from the attack table, SetTargetPoint, the jump. On a hub on the way
     StayShortTime (0.1) -> the next jump (UpdatePoint: a point -> its side's hub -> the other hub -> the target);
   - SetTargetPoint: a random point of 1..6 but the current one, none within 300 of Beck, none on the side of the
     last CheckRecordNum (2) jumps when they all were; the depth shot (AttackType 4) climbs to the wall point away
     from Beck;
   - the attack tables: AttackTableNormal {1, 1, 2, 1, 2} until recovery from absorption at half Health or less,
     then StartSecondPart (ExModeFlag,
     bUseShadow: one MN9Bs08PawnShadow decoy sits on another point) and the tables SecondA / B / C in a shuffled
     bag. Entry 1: AttackType 0 (MaxFireNumNormal 5 MN9Shell_Bs08BulletNormal, AttackSpanTime 0.3) or 1
     (MaxFireNumMad 1 MN9Shell_Bs08BulletMad); 2: AttackType 2 / 3, the same shots reflected off a fired bit;
     3: AttackType 4, the depth shot: MaxSetDepthShot 3 sets of MaxFireNumDepth 5 off the bit
     (AttackSpanTimeForDepth 0.2, x 3 between sets);
   - chain fire relays through bits 0–3; the depth variant goes straight to bit 3 off-plane. The moving omen
     creates a tracking line at bit 3, and each live shell samples that line when it hits the bit;
   - stealth starts at battle readiness and on attack return, and ends on landing at the next attack point;
   - CheckCancelAttack: ChainDamage >= MaxChainDamage (40) -> StartStealth, DeleteBits, StateStaySit and away;
   - TakeDamage ignores hits during the depth shot, from the bit herald through attack return;
   - damage: HitController_Boss (AttackKindDamageRate, boss_rates.h: buster x 1) fills the weaken accumulation; at WeakenThreshold (64) it collapses
     and a dash absorbs it (HealWeakenValue 16 heals the accumulation if it recovers). Health 320.
   Difficulty-specific attack values are not yet selected at runtime. */
#include "boss_bs05.h"

#define BS08_HEALTH 320
#define BS08_WEAKEN 64.0f
#define BS08_HEAL_WEAKEN 16.0f
#define BS08_BASE_Y 84671.609375f  /* Note_0 */
#define BS08_BECK_Y 84226.21875f  /* Note_6: SubSeq_BossBattleStartScene's AIMoveToActor destination */
#define BS08_DOOR_Y 83952.0f     /* Map12_WH08.MN9Gm38Pawn_0, Gm38_TypeBoss */
#define BS08_BASE_Z 1792.985107f
#define BS08_HALF 72.0f            /* MN9Bs08PawnBase CylinderComponent 40 x 72 */
#define BS08_RADIUS 40.0f
#define BS08_ARENA_HALF 648.0f     /* WallLocation[4] / [5] */
#define BS08_STAY 0.4f
#define BS08_STAY_SHORT 0.1f
#define BS08_PRE_ATTACK 0.4f
#define BS08_JUMP_HERALD_TIME (9.0f / 60.0f)
#define BS08_JUMP_TRANSITION_TIME (8.0f / 60.0f)  /* JumpStart and JumpTop */
#define BS08_LANDING_TIME (14.0f / 60.0f)
#define BS08_FIRE_BIT_WAIT 0.1f
#define BS08_RETURN_WAIT 0.2f
#define BS08_AFTER_ATTACK_TIME 0.7f
#define BS08_FIRE_CLIP_TIME 0.8f
#define BS08_DEPTH_RETURN_START_TIME 0.65f
#define BS08_RETURN_CLIP_TIME (29.0f / 60.0f)
#define BS08_DEPTH_RETURN_CLIP_TIME 0.4f
#define BS08_DAMAGE_CLIP_TIME (20.0f / 60.0f)
#define BS08_DAMAGE_RETURN_START 0.4f
#define BS08_DAMAGE_RETURN_TIME (11.0f / 60.0f)
#define BS08_AFTER_DAMAGE_WAIT 0.3f
#define BS08_DEFEAT_REPAIR_TIME 1.1f  /* BossSpecialResorption: wait 0.1 s, spawn repair, wait 1 s. */
#define BS08_DEFEAT_COLLAPSE_TIME 0.65f
#define BS08_CONTACT_GRACE 1.5f
#define BS08_CONTACT_DAMAGE 4
#define BS08_FIRE_NORMAL 5
#define BS08_FIRE_MAD 1
#define BS08_FIRE_DEPTH 5
#define BS08_SET_DEPTH 3
#define BS08_SPAN 0.3f
#define BS08_SPAN_DEPTH 0.2f
#define BS08_MAX_CHAIN 40.0f
#define BS08_HERALD 0.45f          /* SetTimeInAttackHerald */
#define BS08_ARM_WAIT 0.8f
#define BS08_BIT_HERALD_TIME (19.0f / 60.0f)
#define BS08_BIT_FIRE_TIME (59.0f / 60.0f)
#define BS08_LINE_TIME 1.9f        /* Normal menu difficulty, DrawAttackLineRate[0] * 2 */
#define BS08_ATTACK_LINE_TIME 2.0f
#define BS08_BULLET_SPEED 2500.0f
#define BS08_MAD_SPEED 1800.0f
#define BS08_CONFUSE_TIME 10.0f    /* MN9HitController.ConfuseTime */
#define BS08_LINE_SPEED 2500.0f
#define BS08_BIT_LAST_WAIT 0.2f
#define BS08_SHELL_RADIUS 3.0f
#define BS08_PLANE_HALF 32.0f
#define BS08_ASSAULT (BS08_BITS - 1)

enum { BS08_SHELL_NORMAL = 1, BS08_SHELL_MAD };
enum { BS08_IMPACT_CHAIN, BS08_IMPACT_ASSAULT, BS08_IMPACT_HIT };
#define BS08_STEALTH_DELAY 0.15f   /* SetStealthTime */
#define BS08_SHADOW_LINE_TIME (BS08_LINE_TIME * .7f)
#define BS08_SHADOW_LINE_DELAY .1f
#define BS08_SHADOW_FLIT_TIME .28f

enum { BS08_SHADOW_SIT, BS08_SHADOW_BIT_HERALD, BS08_SHADOW_BIT, BS08_SHADOW_HERALD,
       BS08_SHADOW_DRAW, BS08_SHADOW_FIRE, BS08_SHADOW_AFTER, BS08_SHADOW_RETURN };
#define BS08_WALK_DELAY 1.0f      /* SeqAct_Delay_26 uses Default__SeqAct_Delay */
#define BS08_CAMERA_MOVE 1.5f     /* CamInterp_44 and InterpData_14 */
#define BS08_INTRO_MESSAGE (BS08_CAMERA_MOVE + .5f)  /* Delay_50 after Interp_13 completes */
#define BS08_RECLINE_END .8f      /* Bs08_AppReclineEnd */
#define BS08_BATTLE_WARP .7f      /* BattlePose: Sleep before SetLocationAndFace(6) */
#define BS08_APPEAR_LENGTH .9f    /* FinishAnim(AnimSeqNodeAppear1) */

enum { BS08_INTRO_APPROACH, BS08_INTRO_SHOT, BS08_INTRO_TALK13, BS08_INTRO_TALK14, BS08_INTRO_CARD };

enum { BS08_STAY_SIT = 800, BS08_JUMP_HERALD, BS08_JUMP_UP, BS08_JUMP_DOWN, BS08_LANDING, BS08_BIT_HERALD,
       BS08_FIRE_BIT, BS08_ATTACK_HERALD, BS08_DRAW_LINE, BS08_ATTACK, BS08_AFTER_ATTACK, BS08_ATTACK_RETURN, BS08_FALL,
       BS08_RESORPTION, BS08_STAY_AFTER_DAMAGE };
enum { BS08_LAND_NORMAL, BS08_LAND_REVERSE, BS08_LAND_HIDE_REVERSE };

/* MN9Bs08PawnBase RelativeLoc (cylinder centre from BaseLocation). */
static const float bs08_points[9][3] = {{730, 260, -55}, {0, -560, 385}, {0, 560, 385}, {0, -105, 425},
                                        {0, 105, 425},   {0, -400, -55}, {0, 400, -55}, {0, -290, 60},
                                        {0, 290, 60}};
static const int bs08_table_normal[5] = {1, 1, 2, 1, 2};
static const int bs08_table_second[3][6] = {{3, 2, 1, 2, 2, 1}, {3, 2, 2, 1, 2, 1}, {3, 1, 1, 1, 0, 0}};
static const int bs08_table_second_len[3] = {6, 6, 4};

static inline int bs08_can_enter(const Player *player) {
    return player->y >= BS08_BASE_Y - BS08_ARENA_HALF - 400 && player->y <= BS08_BASE_Y + BS08_ARENA_HALF;
}

static inline unsigned bs08_rand(BossBs05 *boss, unsigned n) {
    boss->rng = boss->rng * 1664525u + 1013904223u;
    return n ? (boss->rng >> 8) % n : 0;
}

/* The point's feet position on the plane (MeshOriginPoint bottom). */
static inline void bs08_point(const BossBs05 *boss, int point, float out[3]) {
    const Bs08Data *d = &boss->d8;
    out[0] = d->base[0] + bs08_points[point][0];
    out[1] = d->base[1] + bs08_points[point][1];
    out[2] = d->base[2] + bs08_points[point][2] - BS08_HALF;
}

static inline void bs08_init_stage(BossBs05 *boss, const CollisionGrid *grid, const Level *level,
                                   const AudioBank *bank) {
    /* the floor at point 5 (the coffee table stands at the centre) */
    float floor = collide_down(grid, level, BS08_BASE_Y - 400.0f, BS08_BASE_Z + 100.0f, BS08_BASE_Z - 400.0f);
    if (!COLLIDE_HIT_GROUND(floor)) floor = 1664.0f;
    const float arena[4] = {BS08_BASE_Y - BS08_ARENA_HALF, floor, BS08_BASE_Y + BS08_ARENA_HALF, floor + 900.0f};
    bs05_init(boss, level->plane_x, arena, BS08_BASE_Y, bank);
    boss->level = level;
    boss->countershade = 1;
    Bs08Data *d = &boss->d8;
    d->base[0] = level->plane_x;
    d->base[1] = BS08_BASE_Y;
    d->base[2] = BS08_BASE_Z;
    d->x = level->plane_x;
    d->alpha = d->alpha_target = 1;
    d->fade = (Bs08Fade){.part = {1, 1, 1}};
    d->now_point = d->next_point = d->target_point = 0;
    boss->z = floor;
    boss->card_t = 1.625f;  /* Delay_7 polls for EndBattlePose every .0625 s after NotifyState 4 (.7 + .9). */
}

static inline int bs08_side(int point) { return point == 0 ? 0 : (point & 1) ? 1 : 2; }
static inline int bs08_hub(int point) { return point == 7 || point == 8; }
static inline int bs08_floor_point(int point) { return point == 5 || point == 6; }

static inline int bs08_next_hop(int now, int target) {
    if (bs08_hub(now)) return bs08_side(now) == bs08_side(target) ? target : (now == 7 ? 8 : 7);
    return bs08_side(now) == 2 ? 8 : 7;
}

/* UpdatePointRecord: the sides of the last jumps (1 left, 2 right). */
static inline void bs08_record(Bs08Data *d) {
    d->record[2] = d->record[1];
    d->record[1] = d->record[0];
    d->record[0] = bs08_side(d->target_point) == 1 ? 2 : 1;
}

/* SelectAttackTable / SetAttackType: the next table entry -> AttackType. */
static inline void bs08_attack_type(BossBs05 *boss) {
    Bs08Data *d = &boss->d8;
    int entry;
    if (!boss->ex_mode) {
        entry = bs08_table_normal[d->table_pos % 5];
        d->table_pos++;
    } else {
        if (d->table_no == 0 || d->table_pos >= bs08_table_second_len[d->table_no - 1]) {
            if (d->table_bag_len < 1) {
                d->table_bag_len = 3;
                for (int k = 0; k < 3; k++) d->table_bag[k] = k + 1;
            }
            const int lot = (int)bs08_rand(boss, (unsigned)d->table_bag_len);
            d->table_no = d->table_bag[lot];
            d->table_bag[lot] = d->table_bag[--d->table_bag_len];
            d->table_pos = 0;
        }
        entry = bs08_table_second[d->table_no - 1][d->table_pos++];
    }
    const int lot = (int)bs08_rand(boss, 2);
    d->attack_type = entry == 3 ? 4 : entry == 2 ? (lot ? 2 : 3) : (lot ? 0 : 1);
}

/* SetTargetPoint: the target and the first hop towards it (NextPoint). */
static inline void bs08_target(BossBs05 *boss, const Player *player) {
    Bs08Data *d = &boss->d8;
    if (d->attack_type == 4) {
        d->target_point = d->base[1] < player->y ? 1 : 2;
    } else {
        int list[6], n = 0;
        for (int point = 1; point <= 6; point++) {
            if (point == d->now_point) continue;
            /* the same side as the last CheckRecordNum jumps: not again */
            if (d->record[0] && d->record[0] == d->record[1] && bs08_side(point) == (d->record[0] == 1 ? 2 : 1))
                continue;
            float at[3];
            bs08_point(boss, point, at);
            const float dy = player->y - at[1], dz = player->z + 64 - (at[2] + BS08_HALF);
            if (dy * dy + dz * dz < 300.0f * 300.0f) continue;
            list[n++] = point;
        }
        if (!n) list[n++] = d->now_point == 5 ? 6 : 5;
        d->target_point = list[bs08_rand(boss, (unsigned)n)];
    }
    bs08_record(d);
    if (d->shadow_count && d->attack_type != 4) {
        int list[5], n = 0;
        for (int point = 1; point <= 6; point++)
            if (point != d->target_point) list[n++] = point;
        for (int k = 0; k < d->shadow_count; k++) {
            const int pick = (int)bs08_rand(boss, (unsigned)n);
            d->shadows[k].next_point = list[pick];
            list[pick] = list[--n];
        }
    } else for (int k = 0; k < BS08_SHADOWS; k++) d->shadows[k].next_point = 0;
    d->next_point = bs08_next_hop(d->now_point, d->target_point);
}

/* SetJumpInfoForJumpUp: sample the actual launch position, not RelativeLoc[NowPoint]. */
static inline void bs08_jump_info(BossBs05 *boss) {
    static const float timing[4][3] = {  /* JumpTime, rise fraction, descent divisor fraction */
        {.4f, .3f, .8f}, {.5f, .5f, .5f}, {.3f, .5f, .5f}, {.5f, .7f, .2f},
    };
    Bs08Data *d = &boss->d8;
    d->jump_from_y = boss->y;
    d->jump_from_z = boss->z;
    bs08_point(boss, d->next_point, d->jump_to);
    const int now = d->now_point, next = d->next_point;
    int pattern;
    if (now >= 1 && now <= 4) {
        pattern = 0;
        d->jump_apex_z = d->jump_from_z + 60;
    } else if (bs08_hub(now) && bs08_hub(next) && now != next) {
        pattern = 1;
        d->jump_apex_z = d->jump_to[2] + 180;
    } else if (bs08_floor_point(now) || (now == 7 && next == 5) || (now == 8 && next == 6)) {
        pattern = 2;
        d->jump_apex_z = (bs08_floor_point(now) ? d->jump_to[2] : d->jump_from_z) + 100;
    } else {
        pattern = 3;
        d->jump_apex_z = d->jump_to[2] + 60;
    }
    d->jump_time = timing[pattern][0];
    d->jump_rise = d->jump_time * timing[pattern][1];
    d->jump_descent = d->jump_time * timing[pattern][2];
    d->jump_t = 0;
}

static inline void bs08_begin_landing(BossBs05 *boss) {
    Bs08Data *d = &boss->d8;
    const int next = d->next_point;
    if (bs08_hub(next) && (boss->facing > 0) == (bs08_points[next][1] < bs08_points[d->target_point][1])) {
        d->landing_clip = BS08_LAND_NORMAL;
    } else {
        boss->facing = boss->facing < 0 ? 1 : -1;
        d->landing_clip = bs08_floor_point(next) ? BS08_LAND_HIDE_REVERSE : BS08_LAND_REVERSE;
    }
    bs05_state(boss, BS08_LANDING);
}

static inline void bs08_end_landing(Bs08Data *d) {
    d->now_point = d->next_point;
    d->next_point = bs08_hub(d->now_point) ? bs08_next_hop(d->now_point, d->target_point) : 7;
    if (d->alpha_target >= .5f) d->sounds |= 256;
}

/* StateStaySit enters with UpdatePoint already applied. Hubs face the next hop, other points face in fixed directions. */
static inline void bs08_set_location_and_face(BossBs05 *boss) {
    Bs08Data *d = &boss->d8;
    const int now = d->now_point;
    float point[3];
    bs08_point(boss, now, point);
    d->x = point[0], boss->y = point[1], boss->z = point[2];
    if (bs08_hub(now)) boss->facing = bs08_points[now][1] < bs08_points[d->next_point][1] ? 1 : -1;
    else boss->facing = now == 1 || now == 4 || now == 5 ? 1 : -1;
}

static inline void bs08_jump_step(BossBs05 *boss, float dt) {
    Bs08Data *d = &boss->d8;
    const float t = (d->jump_t += dt);
    const float u = t / d->jump_time;
    boss->y = d->jump_from_y + (d->jump_to[1] - d->jump_from_y) * (u * (2 - u));
    d->x = d->jump_to[0];
    if (boss->state == BS08_JUMP_UP) {
        const float k = t / d->jump_rise;
        boss->z = d->jump_from_z + (d->jump_apex_z - d->jump_from_z) * (k * (2 - k));
        if (t >= d->jump_rise) {
            boss->z = d->jump_apex_z;
            bs05_state(boss, BS08_JUMP_DOWN);
        }
    } else if (t > d->jump_time) {
        boss->y = d->jump_to[1], boss->z = d->jump_to[2];
        d->jump_t = 0;
        /* The port uses authored supports: synthesize Landed after the retail endpoint snap. */
        bs08_begin_landing(boss);
    } else {
        /* The retail divisor does not necessarily match the time remaining, and the easing is unclamped. */
        const float k = (t - d->jump_rise) / d->jump_descent;
        boss->z = d->jump_apex_z + (d->jump_to[2] - d->jump_apex_z) * (k * k);
    }
}

static inline void bs08_box(const BossBs05 *boss, float box[4]) {
    box[0] = boss->y - BS08_RADIUS - 10.0f;
    box[1] = boss->z;
    box[2] = boss->y + BS08_RADIUS + 10.0f;
    box[3] = boss->z + 2 * BS08_HALF;
}

static inline int bs08_body_active(const BossBs05 *boss) {
    return boss->state != BS05_WEAK && boss->state != BS05_DYING && boss->state != BS05_INTRO &&
           boss->state != BS05_DEAD && boss->d8.alpha_target > 0.5f && fabsf(boss->d8.x - boss->plane_x) < 64.0f;
}

static inline int bs08_hittable(const BossBs05 *boss) {
    return bs08_body_active(boss) && boss->invincible <= 0;
}

static inline int bs08_depth_protected(const BossBs05 *boss) {
    /* BS08_BIT_HERALD also contains StateStaySit's initial PreAttackTime. */
    return boss->d8.attack_type == 4 && boss->state >= BS08_BIT_HERALD && boss->state <= BS08_ATTACK_RETURN &&
           !(boss->state == BS08_BIT_HERALD && boss->action == 1);
}

static inline void bs08_hurt(BossBs05 *boss, float damage, float hit_y) {
    if (damage <= 0 || bs08_depth_protected(boss)) return;
    Bs08Data *d = &boss->d8;
    boss->weaken += damage;
    d->chain += damage;
    boss->flash = .08f;
    /* TakeDamage calls NotifyTakeHit only on the below-threshold branch. A threshold hit during
       resorption keeps its buildup, but StartWeaken needs a new accepted hit after recovery. */
    if (boss->weaken < BS08_WEAKEN) d->hit_direction = (boss->y > hit_y) - (boss->y < hit_y);
    d->defer_weaken = boss->state == BS08_RESORPTION;
    if (d->defer_weaken) boss->weaken = fminf(boss->weaken, BS08_WEAKEN);
}

static inline void bs08_stealth(BossBs05 *boss, int on);

/* Start/EndStealth toggles the attached remote bullet immediately, even while Shade is still fading. */
static inline void bs08_rocket_follow(const BossBs05 *boss, Player *player) {
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
        Shot *shot = &player->shots[i];
        if (!shot->active || shot->kind != SHOT_STICKY || shot->stuck != -PLAYER_TARGET_BOSS - 2) continue;
        shot->sticky_cloaked = boss->d8.alpha_target == 0.0f;
        shot->pos[0] = boss->d8.x;
        shot->pos[1] = boss->y + shot->offset[0];
        shot->pos[2] = boss->z + BS08_HALF + shot->offset[1];
    }
}

static inline void bs08_shots(BossBs05 *boss, Player *player) {
    float box[4];
    bs08_box(boss, box);
    if (bs08_hittable(boss) && !bs08_depth_protected(boss))
        player_add_ray_boss_target(player, PLAYER_TARGET_BOSS, box);
    const int can_stick = bs08_body_active(boss);
    Bs08Data *d = &boss->d8;

    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &player->shots[index];
        if (!player_shot_can_contact(shot)) { boss->shot_hits &= ~(UINT64_C(1) << index); continue; }
        if (shot->kind != SHOT_BUSTER) {
            if (shot->kind == SHOT_BIT) {
                if (shot->stuck == -PLAYER_TARGET_BOSS - 2 && d->alpha_target == 0.0f) {
                    const float dy = boss->y + shot->offset[0] - player->y;
                    const float dz = boss->z + BS08_HALF + shot->offset[1] - (player->z + 64.0f);
                    if (shot->ray == PLAYER_WEAPON_DYNA && d->alpha == 0.0f &&
                        hypotf(dy, dz) < PLAYER_DYNA_RANGE)
                        bs08_stealth(boss, 0);
                    /* MN9Spw03BitPawn.Tick uses bDamageActive, not the next RepeatDamage pulse or the visual fade. */
                    const float dx = d->x - player->plane_x;
                    if (!shot->ray && shot->active && !shot->refracted && shot->tick < PLAYER_DYNA_ACTIVE_TIME &&
                        player->dead_time <= 0.0f && d->fade.delay <= 0.0f && !bs08_depth_protected(boss) &&
                        ((boss->state >= BS08_STAY_SIT && boss->state <= BS08_FALL) ||
                         boss->state == BS08_STAY_AFTER_DAMAGE) &&
                        dx * dx + dy * dy + dz * dz < PLAYER_DYNA_RANGE * PLAYER_DYNA_RANGE)
                        bs08_stealth(boss, 0);
                }
                if (!shot->stuck && !bs08_hittable(boss)) continue;
            }
            if (shot->kind == SHOT_STICKY && !shot->stuck && !can_stick) continue;
            const float hit_y = shot->pos[1];
            const int damage = player_shot_boss(player, index, box, 20.0f);
            if (damage && bs08_hittable(boss))
                bs08_hurt(boss, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS08, player, shot)), hit_y);
            continue;
        }
        if (!shot->swept || (boss->shot_hits >> index & 1u)) continue;

        if (!bs08_hittable(boss) || !player_shot_before_wall(shot, box)) continue;
        if (fmaxf(shot->previous_y, shot->pos[1]) < box[0] - 20 || fminf(shot->previous_y, shot->pos[1]) > box[2] + 20 ||
            shot->pos[2] < box[1] - 20 || shot->pos[2] > box[3] + 20) continue;
        const int damage = player_shot_damage(shot);
        const float entry = shot->dir > 0 ? box[0] : box[2];
        if (shot->powered) {
            boss->shot_hits |= UINT64_C(1) << index;
            player_shot_impact(player, index, entry, shot->pos[2]);
        } else {
            shot->pos[1] = entry;
            player_shot_hit(player, index);
        }
        bs08_hurt(boss, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS08, player, shot)), entry);
    }
    float attack[4];
    if (bs08_hittable(boss) && !player->attack.boss_hit && player_attack_box(player, attack) &&
        attack[0] <= box[2] && attack[2] >= box[0] && attack[1] <= box[3] && attack[3] >= box[1]) {
        player->attack.boss_hit = 1;
        bs08_hurt(boss, boss_scaled_damage(player_attack_damage(player), boss_attack_rate(&BOSS_RATES_BS08, player)),
                  player->y);
        if (!bs08_depth_protected(boss)) {
            player_boss_attack_struck(player, PLAYER_TARGET_BOSS, box);
            if (boss->state != BS08_RESORPTION && boss->weaken < BS08_WEAKEN) player_ray_tackle_bump(player);
        }
    }
}

#include "boss_bs08_projectiles.h"

static inline float bs08_fade_alpha(const Bs08Fade *f) {
    return fmaxf(f->part[0], fmaxf(f->part[1], f->part[2]));
}

static inline void bs08_fade_start(Bs08Fade *f) {
    f->remaining = 3;
    f->delay = BS08_STEALTH_DELAY;
}

static inline void bs08_fade_step(Bs08Fade *f, int show, float dt) {
    const float wait = fminf(f->delay, dt);
    f->delay -= wait;
    dt -= wait;
    if (f->remaining == 0 || dt <= 1e-6f) return;
    /* alfa: hands -> body -> head on hide, reversed on reveal. Retail advances one group per tick. */
    const int group = show ? 3 - f->remaining : f->remaining - 1;
    const float step = dt * (group == 2 ? 5 : 20), target = show ? 1 : 0;
    if (fabsf(f->part[group] - target) <= step + 1e-6f) {
        f->part[group] = target;
        f->remaining--;
    } else f->part[group] += show ? step : -step;
}

static inline void bs08_burst(Bs08Data *d, const float feet[3], int fake) {
    if (d->burst_count == BS08_BURSTS) return;
    d->bursts[d->burst_count++] = (Bs08Burst){{feet[0], feet[1], feet[2] + BS08_HALF}, fake};
}

static inline void bs08_stealth(BossBs05 *boss, int on) {
    Bs08Data *d = &boss->d8;
    if (!d->fade.remaining)
        for (int k = 0; k < 3; k++) d->fade.part[k] = d->alpha;
    d->alpha_target = on ? 0.0f : 1.0f;
    bs08_fade_start(&d->fade);
    d->sounds |= on ? 2 : 4;
    bs08_burst(d, (const float[3]){d->x, boss->y, boss->z}, 0);
}

static inline void bs08_shadows_show(BossBs05 *boss) {
    Bs08Data *d = &boss->d8;
    if (d->attack_type == 4) return;
    for (int k = 0; k < d->shadow_count; k++) {
        Bs08Shadow *s = &d->shadows[k];
        if (!s->next_point) continue;
        s->point = s->next_point;
        s->next_point = 0;
        bs08_point(boss, s->point, s->pos);
        s->visible = 1;
        s->pose = BS08_SHADOW_SIT;
        s->pose_t = 0;
        s->flit_t = -1;
        s->flits = 3;
        if (s->fade.part[1] <= 0) bs08_burst(d, s->pos, 1);
        bs08_fade_start(&s->fade);
    }
}

static inline void bs08_shadows_hide(Bs08Data *d) {
    for (int k = 0; k < d->shadow_count; k++) {
        Bs08Shadow *s = &d->shadows[k];
        if (!s->visible) continue;
        s->visible = s->touch = s->line_points = 0;
        s->flit_t = -1;
        if (s->fade.part[1] > 0) bs08_burst(d, s->pos, 1);
        bs08_fade_start(&s->fade);
    }
}

static inline void bs08_shadows_motion_at(Bs08Data *d, int pose, float elapsed) {
    if (pose == BS08_SHADOW_HERALD && elapsed + 1e-6f >= BS08_HERALD) pose = BS08_SHADOW_DRAW;
    for (int k = 0; k < d->shadow_count; k++) {
        Bs08Shadow *s = &d->shadows[k];
        if (s->visible) s->pose = pose, s->pose_t = elapsed;
    }
}

static inline void bs08_shadows_motion(Bs08Data *d, int pose) {
    bs08_shadows_motion_at(d, pose, 0);
}

static inline float bs08_shadow_flit(const Bs08Shadow *s) {
    if (s->flit_t < 0) return 1;
    const float u = 5 * s->flit_t;
    return u < .5f ? 1 - u : u < 1 ? u : u < 1.2f ? 2 - u : u - .4f;
}

static inline void bs08_shadow_step(Bs08Shadow *s, const Player *p, float dt) {
    bs08_fade_step(&s->fade, s->visible, dt);
    if (s->visible || s->pose == BS08_SHADOW_RETURN) s->pose_t += dt;
    if (s->pose == BS08_SHADOW_HERALD && s->pose_t + 1e-6f >= BS08_HERALD) s->pose = BS08_SHADOW_DRAW;
    if (s->line_points && (s->line_t += dt) + 1e-6f >= s->line_lifetime) s->line_points = 0;
    if (!s->visible) return;
    if (s->flit_t >= 0) {
        s->flit_t += dt;
        if (s->flit_t + 1e-6f >= BS08_SHADOW_FLIT_TIME) {
            s->flit_t = -1;
            s->touch = 0;
        }
        return;
    }
    float box[4];
    player_box(p, box);
    if (s->fade.part[1] == 1 && p->dead_time <= 0 && !p->hidden && fabsf(p->plane_x - s->pos[0]) < BS08_RADIUS &&
        box[0] < s->pos[1] + BS08_RADIUS && box[2] > s->pos[1] - BS08_RADIUS &&
        box[1] < s->pos[2] + 2 * BS08_HALF && box[3] > s->pos[2]) {
        s->flit_t = 0;
        s->touch = 1;
    } else if (!s->fade.remaining && s->flits > 0) {
        s->flits--;
        s->flit_t = 0;
    }
}

static inline void bs08_shadows_aim(BossBs05 *boss);

static inline void bs08_stay(BossBs05 *boss) {
    boss->d8.chain = 0;
    bs05_state(boss, BS08_STAY_SIT);
}

static inline void bs08_intro_begin(BossBs05 *boss) {
    boss->walk_in = 1;
    if (!boss->ray_player) {
        /* BossIdling at the background recliner (point 0), hidden until BossNotifyState 1. */
        float point[3];
        bs08_point(boss, 0, point);
        boss->d8.x = point[0], boss->y = point[1], boss->z = point[2];
        boss->d8.alpha = boss->d8.alpha_target = 0;
        boss->d8.fade = (Bs08Fade){0};
    }
}

static inline int bs08_walking(const BossBs05 *boss, const Player *player) {
    return boss->state == BS05_INTRO && boss->walk_in && boss->state_t >= BS08_WALK_DELAY && player->y < BS08_BECK_Y;
}

/* BossBattleStartScene sets bOpen on entry and clears it when AIMoveToActor finishes. */
static inline void bs08_door_update(BossBs05 *boss, AudioMixer *mixer, float length, float dt) {
    Bs08Data *d = &boss->d8;
    if (boss->state == BS05_IDLE) {
        d->door_open = 0;
        d->door_t = 0;
        return;
    }
    const int open = boss->state == BS05_INTRO && boss->walk_in;
    if (open != d->door_open) {
        if (mixer && length > 0 && (d->door_t == 0 || d->door_t == length))
            audio_play(mixer, audio_find_cue(mixer->bank, open ? "door_move" : "door_close"), 1.0f);
        d->door_open = open;
    }
    d->door_t = fminf(length, fmaxf(0, d->door_t + (open ? dt : -dt)));
}

static inline int bs08_door_pose(const BossBs05 *boss, float camera_y, float length, float *time, float model[12]) {
    if (fabsf(camera_y - BS08_DOOR_Y) > 2500.0f) return 0;
    *time = fminf(boss->d8.door_t, fmaxf(0, length - 1e-4f));
    const float at[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, -16.0f, BS08_DOOR_Y, 1632.0f};
    memcpy(model, at, sizeof(at));
    return 1;
}

static inline void bs08_intro_battle_pose(BossBs05 *boss) {
    boss->d8.intro_step = BS08_INTRO_CARD;
    boss->intro_t = 0;
    bs08_stealth(boss, 1);
}

static inline void bs08_intro_update(BossBs05 *boss, Player *player, float dt) {
    Bs08Data *d = &boss->d8;
    if (boss->hold) return;
    switch (d->intro_step) {
    case BS08_INTRO_APPROACH:
        if (boss->state_t < BS08_WALK_DELAY || player->y < BS08_BECK_Y) return;
        /* AIMoveToActor Finished: stop walking and close the entrance before CamInterp_44. */
        player->vy = 0;
        boss->walk_in = 0;
        bs05_arena_walls(boss);
        if (boss->ray_player) bs08_intro_battle_pose(boss);
        else d->intro_step = BS08_INTRO_SHOT;
        break;
    case BS08_INTRO_SHOT: {
        const float before = d->intro_beat;
        d->intro_beat += dt;
        if (before < BS08_CAMERA_MOVE && d->intro_beat >= BS08_CAMERA_MOVE) bs08_stealth(boss, 0);
        break;
    }
    case BS08_INTRO_TALK13:
    case BS08_INTRO_TALK14:
        d->intro_beat += dt;
        break;
    case BS08_INTRO_CARD: {
        const float before = boss->intro_t;
        boss->intro_t += dt;
        if (before < BS08_BATTLE_WARP && boss->intro_t >= BS08_BATTLE_WARP) {
            float point[3];
            bs08_point(boss, 6, point);
            d->x = point[0], boss->y = point[1], boss->z = point[2];
            d->now_point = d->target_point = 6;
            bs08_stealth(boss, 0);
        }
        if (boss->intro_t >= bs05_card_end(boss)) bs05_state(boss, BS05_WAIT);
        break;
    }
    }
}

static inline int bs08_elapsed(float t, float duration) { return t + 1e-6f >= duration; }

static inline int bs08_shot_count(int type) {
    return type == 4 ? BS08_FIRE_DEPTH * BS08_SET_DEPTH : type == 1 || type == 3 ? BS08_FIRE_MAD : BS08_FIRE_NORMAL;
}

static inline float bs08_shot_interval(int type, int fired) {
    if (type != 4) return BS08_SPAN;
    return BS08_SPAN_DEPTH * (fired % BS08_FIRE_DEPTH == 0 ? 3 : 1);
}

static inline void bs08_begin_attack(BossBs05 *boss) {
    boss->d8.shot_wait = boss->d8.shot_pose_t = 0;
    boss->d8.attack_clip_done = 0;
    bs05_state(boss, BS08_ATTACK);
}

static inline float bs08_return_clip_time(int type) {
    return type == 4 ? BS08_DEPTH_RETURN_CLIP_TIME : BS08_RETURN_CLIP_TIME;
}

static inline void bs08_begin_resorption(BossBs05 *boss, const Player *player) {
    Bs08Data *d = &boss->d8;
    bs08_kill_attack(boss);
    d->damage_back = player->vy * boss->facing > 0;
    d->recovery_direction = d->hit_direction ? d->hit_direction : -boss->facing;
    d->recovery_landed = d->defer_weaken = 0;
    d->contact_grace = BS08_CONTACT_GRACE;
    boss->invincible = .1f;
    boss->vy = 0;
    boss->vz = 750;
    bs05_state(boss, BS08_RESORPTION);
}

/* AMN9Pawn::physFalling accelerates once per tick, then integrates in bounded steps. The
   port projects the dry-room collision onto its 2D slice instead of sliding a 3D cylinder. */
static inline void bs08_hit_back(BossBs05 *boss, const Player *player, float dt) {
    Bs08Data *d = &boss->d8;
    if (d->recovery_landed || dt <= 0) return;
    const Level *level = boss->level;
    const CollisionGrid *grid = boss->grid ? boss->grid : (level == player->level ? &player->grid : NULL);
    const float ay = d->recovery_direction * fminf(1000, 50 + fmaxf(0, 10 - fabsf(boss->vy)) / dt);
    float remaining = dt;
    for (int step = 0; step < 8 && remaining > 0; step++) {
        const float h = remaining > .05f ? fminf(.05f, remaining * .5f) : remaining;
        remaining -= h;
        const float dy = (boss->vy + ay * h) * h;
        const float dz = (boss->vz - 1800 * h) * h;
        float y = boss->y + dy, z = boss->z + dz;
        if (grid && level && dy != 0) {
            const float edge = copysignf(BS08_RADIUS, dy);
            for (int i = 0; i < 3; i++)
                y = collide_side(grid, level, boss->z + 1 + i * (BS08_HALF - 1), boss->y + edge, y + edge) - edge;
        }
        if (boss->arena[2] - boss->arena[0] > 2 * BS08_RADIUS)
            y = fminf(boss->arena[2] - BS08_RADIUS, fmaxf(boss->arena[0] + BS08_RADIUS, y));
        const int blocked = fabsf(y - (boss->y + dy)) > 1e-4f;
        boss->y = y;
        boss->vy = blocked ? 0 : fminf(1300, fmaxf(-1300, boss->vy + 2 * ay * h));
        boss->vz = fminf(1300, fmaxf(-1300, boss->vz - 3600 * h));
        if (dz < 0) {
            float floor = boss->arena[1];
            if (grid && level) floor = fmaxf(floor, collide_down(grid, level, y, boss->z, z - .001f));
            if (z <= floor + .001f) {
                boss->z = floor;
                boss->vy = boss->vz = 0;
                d->recovery_landed = 1;
                return;
            }
        } else if (dz > 0) {
            float ceiling = boss->arena[3] > boss->arena[1] + 2 * BS08_HALF ? boss->arena[3] : 1e30f;
            if (grid && level)
                ceiling = fminf(ceiling, collide_up_solid(grid, level, y, boss->z + 2 * BS08_HALF, z + 2 * BS08_HALF));
            const float head = ceiling - 2 * BS08_HALF;
            if (z >= head && boss->z <= head) z = head, boss->vz = 0;
        }
        boss->z = z;
    }
}

static inline int bs08_update(BossBs05 *boss, Player *player, Enemies *enemies, AudioMixer *mixer, int *health,
                              float dt) {
    (void)enemies;
    (void)mixer;
    Bs08Data *d = &boss->d8;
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
    if (!bs05_active(boss)) return 0;
    boss->t += dt;
    boss->state_t += dt;
    boss->flash = fmaxf(0, boss->flash - dt);
    boss->invincible = bs08_elapsed(dt, boss->invincible) ? 0 : boss->invincible - dt;
    d->contact_grace = fmaxf(0, d->contact_grace - dt);
    if (boss->state != BS05_INTRO && boss->state != BS05_DYING) boss->fight_t += dt;
    if (d->fade.remaining) {
        bs08_fade_step(&d->fade, d->alpha_target > 0, dt);
        d->alpha = bs08_fade_alpha(&d->fade);
    }
    for (int k = 0; k < d->shadow_count; k++) bs08_shadow_step(&d->shadows[k], player, dt);
    if (!player_time_stop(player)) bs08_projectiles(boss, player, dt);
    bs08_shots(boss, player);
    if (boss->weaken >= BS08_WEAKEN && !d->defer_weaken && boss->state != BS08_RESORPTION &&
        boss->state != BS05_WEAK && boss->state != BS05_DYING) {
        if (boss->state == BS08_LANDING) bs08_end_landing(d);
        bs08_kill_attack(boss);
        bs08_shadows_hide(d);
        if (d->alpha_target == 0) bs08_stealth(boss, 0);
        d->x = boss->plane_x;
        boss->vy = boss->vz = 0;
        boss->weak_t = 0;
        bs05_state(boss, BS05_WEAK);
    }
    if (boss->state >= BS08_BIT_HERALD && boss->state < BS08_ATTACK_RETURN &&
        !(boss->state == BS08_BIT_HERALD && boss->action == 1) && !bs08_depth_protected(boss) &&
        d->chain >= BS08_MAX_CHAIN) {  /* CheckCancelAttack */
        bs08_kill_attack(boss);
        bs08_shadows_hide(d);
        bs08_stealth(boss, 1);
        d->target_point = d->now_point;
        bs08_stay(boss);
    }
    switch (boss->state) {
    case BS05_INTRO:
        bs08_intro_update(boss, player, dt);
        break;
    case BS05_WAIT:  /* BossReadyBattle: stands on the floor; the first jump picks its side's hub */
        d->now_point = d->target_point = boss->y < d->base[1] ? 5 : 6;
        bs08_set_location_and_face(boss);
        bs08_stealth(boss, 1);
        bs08_stay(boss);
        break;
    case BS08_STAY_SIT:
        if (d->now_point != d->target_point) {
            if (boss->state_t >= BS08_STAY_SHORT) {
                bs08_jump_info(boss);
                bs05_state(boss, BS08_JUMP_HERALD);
            }
        } else if (boss->state_t >= BS08_STAY) {  /* StayTimer2 */
            bs08_attack_type(boss);
            bs08_target(boss, player);
            bs08_jump_info(boss);
            bs05_state(boss, BS08_JUMP_HERALD);
        }
        break;
    case BS08_JUMP_HERALD:
        if (boss->state_t >= BS08_JUMP_HERALD_TIME) {
            if (d->alpha_target >= .5f) d->sounds |= 1;
            bs05_state(boss, BS08_JUMP_UP);
        }
        break;
    case BS08_JUMP_UP:
    case BS08_JUMP_DOWN:
        bs08_jump_step(boss, dt);
        break;
    case BS08_LANDING:  /* StateLanding, then StateStaySit.SelectTimer */
        /* A sofa reversal re-tests the flipped facing and waits on the inactive normal node. */
        if (boss->state_t >= BS08_LANDING_TIME || (bs08_hub(d->next_point) && d->landing_clip == BS08_LAND_REVERSE)) {
            bs08_end_landing(d);
            bs08_set_location_and_face(boss);
            if (d->now_point == d->target_point) {
                if (d->alpha_target < 0.5f) bs08_stealth(boss, 0);  /* EndStealth */
                bs08_shadows_show(boss);
                d->chain = 0;
                bs05_state(boss, BS08_BIT_HERALD);
                boss->action = 1;  /* PreAttackTime first */
            } else bs08_stay(boss);
        }
        break;
    case BS08_BIT_HERALD:
        /* PreAttackTimer -> StateFireBitHerald (types 2 / 3 / 4) or StateAttackHerald */
        if (boss->action == 1) {
            if (boss->state_t < BS08_PRE_ATTACK) break;
            d->chain = 0;
            boss->action = 0;
            boss->state_t = 0;
            if (d->attack_type <= 1) {
                d->sounds |= 8;
                bs08_shadows_motion(d, BS08_SHADOW_HERALD);
                bs05_state(boss, BS08_ATTACK_HERALD);
                break;
            }
            bs08_shadows_motion(d, BS08_SHADOW_BIT_HERALD);
        }
        if (boss->state_t >= BS08_BIT_HERALD_TIME) {
            bs08_shadows_motion(d, BS08_SHADOW_BIT);
            bs08_fire_bit(boss);
            bs05_state(boss, BS08_FIRE_BIT);
        }
        break;
    case BS08_FIRE_BIT:
        if (boss->state_t >= BS08_BIT_FIRE_TIME + BS08_FIRE_BIT_WAIT)
            bs05_state(boss, BS08_ATTACK_HERALD);
        break;
    case BS08_ATTACK_HERALD:
        if (d->attack_type >= 2) {
            if (boss->state_t - dt < BS08_ARM_WAIT && boss->state_t >= BS08_ARM_WAIT) {
                d->sounds |= 8;
                bs08_shadows_motion_at(d, BS08_SHADOW_HERALD, boss->state_t - BS08_ARM_WAIT);
            }
            if (boss->state_t >= BS08_ARM_WAIT + BS08_HERALD && d->bit && d->bits[BS08_ASSAULT].settled) {
                bs08_shadows_aim(boss);
                bs08_start_warning(boss);
                bs05_state(boss, BS08_DRAW_LINE);
            }
        } else if (boss->state_t >= BS08_HERALD) {
            bs08_shadows_aim(boss);
            bs08_begin_attack(boss);
        }
        break;
    case BS08_DRAW_LINE:
        if (boss->state_t >= BS08_LINE_TIME) bs08_stop_warning(d);
        if (boss->state_t >= BS08_ATTACK_LINE_TIME) {
            bs08_begin_attack(boss);
        }
        break;
    case BS08_ATTACK:
        d->shot_pose_t += dt;
        if (boss->shots) d->shot_wait -= dt;
        if (d->shot_wait <= 1e-6f) {
            bs08_fire(boss, player);
            boss->shots++;
            d->shot_pose_t = 0;
            if (boss->shots >= bs08_shot_count(d->attack_type)) {
                bs08_shadows_motion(d, BS08_SHADOW_AFTER);
                bs05_state(boss, BS08_AFTER_ATTACK);
            } else bs08_shadows_motion(d, BS08_SHADOW_FIRE);
            /* Carry the fractional frame so later shots don't drift, but fire at most once per tick. */
            if (boss->state == BS08_ATTACK) d->shot_wait += bs08_shot_interval(d->attack_type, boss->shots);
        }
        break;
    case BS08_AFTER_ATTACK: {
        const float hold = d->attack_type == 4 ? BS08_DEPTH_RETURN_START_TIME : BS08_AFTER_ATTACK_TIME;
        if (!d->attack_clip_done) {
            if (bs08_elapsed(boss->state_t, BS08_FIRE_CLIP_TIME)) {
                d->attack_clip_done = 1;
                boss->state_t = 0;
            }
        } else if (bs08_elapsed(boss->state_t, hold)) {
            if (d->alpha_target > 0) bs08_stealth(boss, 1);
            bs08_shadows_motion(d, BS08_SHADOW_RETURN);
            bs08_shadows_hide(d);
            d->attack_clip_done = 0;
            bs05_state(boss, BS08_ATTACK_RETURN);
        }
        break;
    }
    case BS08_ATTACK_RETURN:
        if (!d->attack_clip_done) {
            if (bs08_elapsed(boss->state_t, bs08_return_clip_time(d->attack_type))) {
                d->attack_clip_done = 1;
                boss->state_t = 0;
            }
        } else if (bs08_elapsed(boss->state_t, BS08_RETURN_WAIT)) {
            bs08_kill_attack(boss);
            d->target_point = d->now_point;
            bs08_stay(boss);
        }
        break;
    case BS08_RESORPTION:
        bs08_hit_back(boss, player, dt);
        if (d->recovery_landed && bs08_elapsed(boss->state_t, BS08_DAMAGE_RETURN_START + BS08_DAMAGE_RETURN_TIME)) {
            if (!boss->ex_mode && *health <= BS08_HEALTH / 2) {  /* StateResorption.EndState: StartSecondPart */
                boss->ex_mode = 1;
                d->shadow_count = 1;  /* MaxShadowNum[0]; two slots for difficulty variants. */
                d->table_no = 0;
            }
            bs08_attack_type(boss);
            bs08_target(boss, player);
            if (d->alpha_target > 0) bs08_stealth(boss, 1);
            bs08_jump_info(boss);
            bs05_state(boss, BS08_STAY_AFTER_DAMAGE);
        }
        break;
    case BS08_STAY_AFTER_DAMAGE:
        if (bs08_elapsed(boss->state_t, BS08_AFTER_DAMAGE_WAIT)) bs05_state(boss, BS08_JUMP_HERALD);
        break;
    case BS08_FALL:
        boss->vz -= BS05_GRAVITY * dt;
        boss->z += boss->vz * dt;
        if (boss->z <= boss->arena[1]) {
            boss->z = boss->arena[1];
            boss->vz = 0;
            bs05_state(boss, BS05_WEAK);
        }
        break;
    case BS05_WEAK:
        if (boss->z > boss->arena[1]) {  /* collapses off its perch */
            boss->vz -= BS05_GRAVITY * dt;
            boss->z = fmaxf(boss->arena[1], boss->z + boss->vz * dt);
        }
        boss->weak_t += dt;
        if (boss->weak_t >= 4) {
            boss->weaken = fmaxf(0, boss->weaken - BS08_HEAL_WEAKEN);
            boss->invincible = .5f;
            d->now_point = boss->y < d->base[1] ? 5 : 6;
            d->target_point = d->now_point;
            bs08_stay(boss);
        }
        break;
    case BS05_DYING:
        if (boss->z > boss->arena[1]) boss->z = fmaxf(boss->arena[1], boss->z - 600 * dt);
        if (boss->state_t >= BS05_DYING_TIME) bs05_state(boss, BS05_DEAD);
        break;
    default:
        break;
    }
    bs08_rocket_follow(boss, player);
    float box[4], player_bounds[4];
    bs08_box(boss, box);
    player_box(player, player_bounds);
    const int vertical = player_bounds[1] < box[3] && player_bounds[3] > box[1];
    if (boss->state == BS05_WEAK && player->dead_time <= 0 &&
        (player->dashing || player->swept_dash || player->swoop == SWOOP_DIVE) && vertical &&
        player_bounds[0] < box[2] + 200 && player_bounds[2] > box[0] - 200) {
        *health = (int)fmaxf(0, *health - boss->weaken);
        boss->absorb_level = enemy_resorption_level(boss->weak_t);
        boss->absorb_pos[0] = boss->plane_x;
        boss->absorb_pos[1] = boss->y;
        boss->absorb_pos[2] = boss->z + 60;
        memcpy(boss->xel_pos, boss->absorb_pos, sizeof(boss->xel_pos));
        boss->xel_life = *health > 0 ? 3 : 0;
        boss->xel_speed = 0;
        boss->slow_delay = .01f;
        boss->weaken = 0;
        if (*health > 0) bs08_begin_resorption(boss, player);
        else {
            boss->invincible = 1;
            bs05_state(boss, BS05_DYING);
        }
        return 1;
    }
    if (bs08_body_active(boss) && d->contact_grace <= 1e-6f &&
        boss->state != BS08_JUMP_UP && boss->state != BS08_JUMP_DOWN && player_vulnerable(player) &&
        vertical && player_bounds[0] < box[2] && player_bounds[2] > box[0])
        player_hurt_combat(player, BS08_CONTACT_DAMAGE, boss->y);  /* MyHitAttack */
    return 0;
}

enum { BS08_POSE_HERALD, BS08_POSE_STAY, BS08_POSE_FIRE, BS08_POSE_RETURN };

/* The real and decoy poses can differ at the same perch (the decoy does not shoot through the relay). */
static inline const char *bs08_shot_clip(int point, int attack, int part) {
    static const char *const clips[][4] = {
        {"Bs08_ShotStandHerald", "Bs08_ShotStandStay", "Bs08_ShotStandAttack", "Bs08_ShotStandReturn"},
        {"Bs08_ShotSitSideHerald", "Bs08_ShotSitSideStay", "Bs08_ShotSitSideAttack", "Bs08_ShotSitSideReturn"},
        {"Bs08_ShotSitUnderHerald", "Bs08_ShotSitUnderStay", "Bs08_ShotSitUnderAttack", "Bs08_ShotSitUnderReturn"},
        {"Bs08_ShotSitTopHerald", "Bs08_ShotSitTopStay", "Bs08_ShotSitTopAttack", "Bs08_ShotSitTopReturn"},
        {"Bs08_DepthShotHerald", "Bs08_DepthShotStay", "Bs08_DepthShotAttack", "Bs08_DepthShotReturn"},
    };
    const int kind = attack == 4 ? 4 : point == 1 || point == 2 ? (attack >= 2 ? 2 : 1) :
                     point == 3 || point == 4 ? (attack >= 2 ? 1 : 2) : attack >= 2 ? 3 : 0;
    return clips[kind][part];
}

static inline const char *bs08_bit_clip(int point, int depth, int fire) {
    static const char *const clips[][2] = {{"Bs08_BitHerald", "Bs08_BitAttack"},
        {"Bs08_BitHideHerald", "Bs08_BitHideAttack"}, {"Bs08_BitHideLeftHerald", "Bs08_BitHideLeftAttack"},
        {"Bs08_BitLeftHerald", "Bs08_BitLeftAttack"}};
    return clips[depth ? 0 : point == 6 ? 1 : point == 5 ? 2 : point == 2 || point == 3 ? 3 : 0][fire];
}

static inline void bs08_model(float model[12], const float pos[3], float yaw) {
    const float cos_y = cosf(yaw), sin_y = sinf(yaw);
    const float m[12] = {cos_y, sin_y, 0, -sin_y, cos_y, 0, 0, 0, 1, pos[0], pos[1], pos[2]};
    memcpy(model, m, sizeof(m));
}

static inline int bs08_state_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]) {
    const Bs08Data *d = &boss->d8;
    if (boss->state == BS05_IDLE) return 0;
    *time = boss->state_t;
    *loop = 0;
    const int standing = bs08_floor_point(d->now_point) || d->now_point == 0;
    const char *sit = standing ? "Bs08_StaySitHide" : "Bs08_StaySit";
    const int return_seated = boss->state == BS08_ATTACK_RETURN && d->attack_clip_done;
    switch (boss->state) {
    case BS05_INTRO:
    {
        const float t = boss->intro_t;
        if (d->intro_step < BS08_INTRO_TALK14) {
            *clip = "Bs08_AppRecline", *time = boss->t, *loop = 1;
        } else if (d->intro_step == BS08_INTRO_TALK14 && d->intro_beat < BS08_RECLINE_END) {
            *clip = "Bs08_AppReclineEnd", *time = d->intro_beat;
        } else if (t < BS08_BATTLE_WARP) {
            *clip = "Bs08_AppStayStand", *loop = 1;
            *time = fmaxf(0, d->intro_beat - BS08_RECLINE_END) + fmaxf(t, 0);
        } else if (t < BS08_BATTLE_WARP + BS08_APPEAR_LENGTH) {
            *clip = "Bs08_Appearance1", *time = t - BS08_BATTLE_WARP;
        } else {
            *clip = "Bs08_Appearance2", *time = t - BS08_BATTLE_WARP - BS08_APPEAR_LENGTH;
        }
    }
        break;
    case BS08_STAY_SIT: *clip = sit; *loop = 1; break;
    case BS08_JUMP_HERALD: *clip = bs08_floor_point(d->now_point) ? "Bs08_JumpHideHerald" : "Bs08_JumpSitHerald"; break;
    case BS08_JUMP_UP:
    case BS08_JUMP_DOWN:
        *loop = boss->state_t >= BS08_JUMP_TRANSITION_TIME;
        if (boss->state == BS08_JUMP_UP) *clip = *loop ? "Bs08_JumpUp" : "Bs08_JumpStart";
        else *clip = *loop ? "Bs08_JumpDown" : "Bs08_JumpTop";
        if (*loop) *time -= BS08_JUMP_TRANSITION_TIME;
        break;
    case BS08_LANDING:
        *clip = d->landing_clip == BS08_LAND_NORMAL ? "Bs08_JumpLandingNormal" :
                d->landing_clip == BS08_LAND_REVERSE ? "Bs08_JumpLandingReversal" : "Bs08_JumpLandingHideReversal";
        break;
    case BS08_BIT_HERALD:
        *clip = boss->action == 1 ? sit : bs08_bit_clip(d->now_point, d->attack_type == 4, 0);
        *loop = boss->action == 1;
        break;
    case BS08_FIRE_BIT:
    case BS08_ATTACK_HERALD:
        if (boss->state == BS08_FIRE_BIT && boss->state_t < BS08_BIT_FIRE_TIME)
            *clip = bs08_bit_clip(d->now_point, d->attack_type == 4, 1);
        else if (boss->state == BS08_FIRE_BIT || (d->attack_type >= 2 && boss->state_t < BS08_ARM_WAIT)) {
            *clip = sit;
            *loop = 1;
            *time = boss->t;
        } else {
            *clip = bs08_shot_clip(d->now_point, d->attack_type, BS08_POSE_HERALD);
            if (d->attack_type >= 2) *time -= BS08_ARM_WAIT;
        }
        break;
    case BS08_DRAW_LINE:
        *time += BS08_HERALD;
        *loop = *time >= BS08_ARM_WAIT;  /* the remainder of the aim pose continues into the draw state */
        *clip = bs08_shot_clip(d->now_point, d->attack_type, *loop ? BS08_POSE_STAY : BS08_POSE_HERALD);
        if (*loop) *time -= BS08_ARM_WAIT;
        break;
    case BS08_ATTACK:
        *clip = bs08_shot_clip(d->now_point, d->attack_type, BS08_POSE_FIRE);
        *time = d->shot_pose_t;
        break;
    case BS08_AFTER_ATTACK:
        if (!d->attack_clip_done) *clip = bs08_shot_clip(d->now_point, d->attack_type, BS08_POSE_FIRE);
        else {
            *loop = d->attack_type != 4;
            *clip = *loop ? bs08_shot_clip(d->now_point, d->attack_type, BS08_POSE_STAY) : "Bs08_DepthShotReturnStart";
        }
        break;
    case BS08_ATTACK_RETURN:
        *clip = return_seated ? sit : bs08_shot_clip(d->now_point, d->attack_type, BS08_POSE_RETURN);
        *loop = return_seated;
        break;
    case BS08_RESORPTION:
    case BS08_STAY_AFTER_DAMAGE:
        if (boss->state == BS08_RESORPTION && !bs08_elapsed(*time, BS08_DAMAGE_RETURN_START)) {
            *clip = d->damage_back ? "Bs08_DamageBack" : "Bs08_DamageFront";
            *time = fminf(*time, BS08_DAMAGE_CLIP_TIME);
        } else {
            *clip = d->damage_back ? "Bs08_DamageBackReturn" : "Bs08_DamageFrontReturn";
            *time = boss->state == BS08_STAY_AFTER_DAMAGE ? BS08_DAMAGE_RETURN_TIME :
                    fminf(BS08_DAMAGE_RETURN_TIME, fmaxf(0, *time - BS08_DAMAGE_RETURN_START));
        }
        break;
    case BS05_WEAK: *clip = boss->weak_t < 1.2f ? "Bs08_CollapseStart" : "Bs08_CollapseStay"; *loop = boss->weak_t >= 1.2f;
        *time = boss->weak_t < 1.2f ? boss->weak_t : boss->weak_t - 1.2f;
        break;
    case BS05_DYING: *clip = "Bs08_CollapseStart"; break;
    case BS05_DEAD:
        if (boss->bat.end_scene && *time >= 0.0f && *time < BS08_DEFEAT_REPAIR_TIME) {
            *clip = "Bs08_DamageStandBack";
        } else if (boss->bat.end_scene && *time >= BS08_DEFEAT_REPAIR_TIME &&
                   *time < BS08_DEFEAT_REPAIR_TIME + BS08_DEFEAT_COLLAPSE_TIME) {
            *clip = "Bs08_CollapseStart";
            *time -= BS08_DEFEAT_REPAIR_TIME;
        } else {
            *clip = "Bs08_CollapseStay";
            *loop = 1;
            if (boss->bat.end_scene) *time = fmaxf(0.0f, *time - (BS08_DEFEAT_REPAIR_TIME + BS08_DEFEAT_COLLAPSE_TIME));
        }
        break;
    default: *clip = "Bs08_Stay"; *loop = 1; break;
    }
    const float pos[3] = {d->x, boss->y, boss->z};
    const float f = boss->facing > 0 ? 1 : -1;
    float yaw = f * 1.57079633f;
    if (boss->state == BS05_INTRO || (boss->state == BS05_DEAD && boss->bat.end_scene))
        yaw -= 1.57079633f;  /* Bs08_Body1's native RotOrigin yaw. */
    else if (bs08_depth_protected(boss)) yaw = (180 - 20 * f) * (3.14159265f / 180);
    else if (boss->state >= BS08_ATTACK_HERALD && boss->state <= BS08_ATTACK_RETURN && !return_seated)
        yaw = f > 0 ? 0 : 3.14159265f;  /* The exported shooting clips aim along model +Y, not +X. */
    bs08_model(model, pos, yaw);
    return 1;
}

static inline int bs08_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]) {
    return boss->d8.alpha > 0 && bs08_state_pose(boss, clip, time, loop, model);
}

static inline int bs08_fire_frame(const BossBs05 *boss, float from[3], float heading[3]) {
    const Bs08Data *d = &boss->d8;
    const float f = boss->facing > 0 ? 1 : -1;
    from[0] = d->x;
    from[1] = boss->y + f * 50;
    from[2] = boss->z + BS08_HALF + 30;
    heading[0] = heading[2] = 0;
    heading[1] = f;
    if (!d->model || d->model->bone_count > 128) return 0;
    const char *clip;
    float time, model[12], skin[128][12], rows[9];
    int loop;
    if (!bs08_state_pose(boss, &clip, &time, &loop, model)) return 0;
    if (boss->state == BS08_ATTACK && !boss->shots) {
        /* Fire reads the socket before restarting the recoil clip. */
        loop = d->attack_type >= 2;
        clip = bs08_shot_clip(d->now_point, d->attack_type, loop ? BS08_POSE_STAY : BS08_POSE_HERALD);
        time = loop ? BS08_ATTACK_LINE_TIME + BS08_HERALD - BS08_ARM_WAIT : BS08_HERALD;
    }
    const AnimLayer layer = {character_clip(d->model, clip), time, loop};
    if (layer.clip < 0) return 0;
    character_pose(d->model, NULL, &layer, 1, NULL, 0, 0, skin);
    if (!character_socket_frame(d->model, "Fire", (const float (*)[12])skin, model, from, rows)) return 0;
    memcpy(heading, rows, 3 * sizeof(float));  /* Fire has zero RelativeRotation; the socket forward is +X. */
    return 1;
}

static inline void bs08_opacity(const Bs08Data *d, float out[4]) {
    out[0] = d->alpha;
    for (int k = 0; k < 3; k++) out[k + 1] = d->fade.remaining ? d->fade.part[k] : d->alpha;
}

static inline void bs08_shadow_opacity(const Bs08Shadow *s, float out[4]) {
    const float flit = bs08_shadow_flit(s);
    out[0] = bs08_fade_alpha(&s->fade) * flit;
    for (int k = 0; k < 3; k++) out[k + 1] = s->fade.part[k] * flit;
}

static inline int bs08_shadow_facing(int point) { return point == 1 || point == 4 || point == 5 ? 1 : -1; }

static inline float bs08_clip_length(const Character *model, const char *clip, float fallback) {
    const int index = model ? character_clip(model, clip) : -1;
    return index >= 0 ? character_clip_length(model, index) : fallback;
}

static inline void bs08_shadow_motion(const Bs08Shadow *s, const Character *rig,
                                      const char **clip, float *time, int *loop, float model[12]) {
    const int floor = bs08_floor_point(s->point), f = bs08_shadow_facing(s->point);
    const char *sit = floor ? "Bs08_StaySitHide" : "Bs08_StaySit";
    *clip = sit;
    *time = s->pose_t;
    *loop = 1;
    int shooting = 0;
    switch (s->pose) {
    case BS08_SHADOW_BIT_HERALD:
        *clip = bs08_bit_clip(s->point, 0, 0);
        *loop = 0;
        break;
    case BS08_SHADOW_BIT:
        if (*time < BS08_BIT_FIRE_TIME) *clip = bs08_bit_clip(s->point, 0, 1), *loop = 0;
        else *time -= BS08_BIT_FIRE_TIME;
        break;
    case BS08_SHADOW_HERALD:
    case BS08_SHADOW_DRAW: {
        const char *herald = bs08_shot_clip(s->point, 0, BS08_POSE_HERALD);
        const float length = bs08_clip_length(rig, herald, .8f);
        *loop = *time >= length;
        *clip = *loop ? bs08_shot_clip(s->point, 0, BS08_POSE_STAY) : herald;
        if (*loop) *time -= length;
        shooting = 1;
        break;
    }
    case BS08_SHADOW_FIRE:
    case BS08_SHADOW_AFTER:
        *loop = s->pose == BS08_SHADOW_AFTER && *time >= BS08_FIRE_CLIP_TIME;
        *clip = bs08_shot_clip(s->point, 0, *loop ? BS08_POSE_STAY : BS08_POSE_FIRE);
        if (*loop) *time -= BS08_FIRE_CLIP_TIME;
        shooting = 1;
        break;
    case BS08_SHADOW_RETURN:
        if (*time < BS08_RETURN_CLIP_TIME) {
            *clip = bs08_shot_clip(s->point, 0, BS08_POSE_RETURN);
            shooting = 1;
            *loop = 0;
        } else *time -= BS08_RETURN_CLIP_TIME;
        break;
    default: break;
    }
    bs08_model(model, s->pos, shooting ? (f > 0 ? 0 : 3.14159265f) : f * 1.57079633f);
}

static inline int bs08_shadow_pose(const BossBs05 *boss, int index, const char **clip, float *time, int *loop,
                                   float model[12]) {
    if (!bs05_active(boss) || index < 0 || index >= boss->d8.shadow_count) return 0;
    const Bs08Shadow *s = &boss->d8.shadows[index];
    if (!s->point || bs08_fade_alpha(&s->fade) <= 0) return 0;
    bs08_shadow_motion(s, boss->d8.model, clip, time, loop, model);
    return 1;
}

/* The shadow's AttackType stays zero: spawn its omen along Fire, not towards Beck or the real relay. */
static inline void bs08_shadow_ray(const BossBs05 *boss, Bs08Shadow *s, const float from[3], float dir[3],
                                   float lifetime) {
    s->line_lifetime = lifetime;
    if (lifetime <= BS08_SHADOW_LINE_DELAY) return;
    const float width = boss->arena[2] - boss->arena[0], height = boss->arena[3] - boss->arena[1];
    float pos[3];
    memcpy(pos, from, sizeof(pos));
    memcpy(s->line_path[0], pos, sizeof(pos));
    s->line_t = s->line_distance[0] = 0;
    s->line_points = 1;
    const float reach = (lifetime - BS08_SHADOW_LINE_DELAY) * BS08_LINE_SPEED;
    for (int i = 1; i < BS08_SHADOW_LINE_POINTS; i++) {
        const float remaining = reach - s->line_distance[i - 1];
        float length = remaining;
        int axis = 0;
        for (int a = 1; a < 3; a++) {
            if ((a == 1 ? width : height) <= 0 || fabsf(dir[a]) <= 1e-6f) continue;
            const float edge = boss->arena[a - 1 + (dir[a] > 0 ? 2 : 0)];
            const float t = (edge - pos[a]) / dir[a];
            if (t > .01f && t < length) length = t, axis = a;
        }
        /* The port exports Y/Z collision segments, not the full swept UE3 arena geometry. */
        if (boss->level) for (uint32_t k = 0; k < boss->level->segment_count; k++) {
            const float *seg = boss->level->segments[k];
            const float y = seg[2] - seg[0], z = seg[3] - seg[1];
            const float denom = dir[1] * z - dir[2] * y;
            if (fabsf(denom) <= 1e-6f) continue;
            const float dy = seg[0] - pos[1], dz = seg[1] - pos[2];
            const float t = (dy * z - dz * y) / denom, u = (dy * dir[2] - dz * dir[1]) / denom;
            if (t > .01f && t < length && u >= 0 && u <= 1 &&
                fabsf(pos[0] + t * dir[0] - boss->plane_x) <= BS08_PLANE_HALF) {
                length = t;
                axis = fabsf(z) > fabsf(y) ? 1 : 2;
            }
        }
        bs08_end_at(pos, pos, dir, length);
        memcpy(s->line_path[i], pos, sizeof(pos));
        s->line_distance[i] = s->line_distance[i - 1] + length;
        s->line_points++;
        if (!axis || i == BS08_SHADOW_LINE_POINTS - 1) break;
        dir[0] = 0;
        if (i == 1 && axis == 1) {
            dir[1] = copysignf(.70710678f, -dir[1]);
            dir[2] = .70710678f;
        } else {
            dir[axis] = -dir[axis];
            const float len = hypotf(dir[1], dir[2]);
            if (len <= 1e-6f) break;
            dir[1] /= len;
            dir[2] /= len;
        }
    }
}

static inline void bs08_shadows_aim(BossBs05 *boss) {
    Bs08Data *d = &boss->d8;
    for (int k = 0; k < d->shadow_count; k++) {
        Bs08Shadow *s = &d->shadows[k];
        if (!s->visible || s->pose != BS08_SHADOW_DRAW) continue;
        const int f = bs08_shadow_facing(s->point);
        float at[3] = {s->pos[0], s->pos[1] + f * 50, s->pos[2] + BS08_HALF + 30}, dir[3] = {0, f, 0};
        if (d->model && d->model->bone_count <= 128) {
            const char *clip;
            float time, model[12], skin[128][12], basis[9];
            int loop;
            bs08_shadow_motion(s, d->model, &clip, &time, &loop, model);
            const AnimLayer layer = {character_clip(d->model, clip), time, loop};
            if (layer.clip >= 0) {
                character_pose(d->model, NULL, &layer, 1, NULL, 0, 0, skin);
                if (character_socket_frame(d->model, "Fire", (const float (*)[12])skin, model, at, basis))
                    memcpy(dir, basis, sizeof(dir));
            }
        }
        /* The shadow's timer starts on draw-state entry, even if the relay dispatches FireLine later. */
        bs08_shadow_ray(boss, s, at, dir, BS08_SHADOW_LINE_TIME - fmaxf(0, s->pose_t - BS08_HERALD));
    }
}

static inline int bs08_shadow_lines(const Bs08Shadow *s, float out[BS08_SHADOW_LINE_POINTS - 1][2][3]) {
    const float travel = (s->line_t - BS08_SHADOW_LINE_DELAY) * BS08_LINE_SPEED;
    int count = 0;
    for (; count + 1 < s->line_points && travel > s->line_distance[count]; count++) {
        const float delta = s->line_distance[count + 1] - s->line_distance[count];
        const float t = fminf(1, (travel - s->line_distance[count]) / delta);
        memcpy(out[count][0], s->line_path[count], sizeof(out[count][0]));
        bs08_mix(out[count][1], s->line_path[count], s->line_path[count + 1], t);
        if (t < 1) return count + 1;
    }
    return count;
}

static inline int bs08_bit_pose(const BossBs05 *boss, int index, const char **clip, float *time, int *loop,
                                float *alpha, float model[12]) {
    const Bs08Data *d = &boss->d8;
    if (!bs05_active(boss) || !d->bit || index < 0 || index >= BS08_BITS) return 0;
    const Bs08Bit *b = &d->bits[index];
    const float f = boss->facing > 0 ? 1 : -1;
    bs08_model(model, b->pos, f * (d->bit_depth ? 1555 * (6.28318531f / 65536) : 1.57079633f));
    *loop = b->reaction <= 0;
    *clip = *loop ? "Bs08bit_Rotation" : "Bs08bit_Reaction";
    *time = *loop ? d->bit_t : 1.0f / 3 - b->reaction;
    *alpha = b->alpha;
    return 1;
}

/* Draw only as much of the route as the omen projectile has physically visited. */
static inline int bs08_warning_lines(const Bs08Warning *w, float out[BS08_BITS][2][3]) {
    if (!w->active || w->delay > 0) return 0;
    for (int i = 0; i + 1 < w->points; i++) {
        memcpy(out[i][0], w->path[i], sizeof(w->pos));
        memcpy(out[i][1], w->path[i + 1], sizeof(w->pos));
    }
    const int n = w->points - 1;
    if (n == BS08_BITS || (w->stopped && n && !memcmp(w->path[n], w->pos, sizeof(w->pos)))) return n;
    memcpy(out[n][0], w->path[n], sizeof(w->pos));
    memcpy(out[n][1], w->pos, sizeof(w->pos));
    return n + 1;
}

static inline void bs08_cue(AudioMixer *mixer, const char *name, int stop) {
    if (!mixer || !mixer->cue_bank) return;
    const int cue = audio_find_cue(mixer->cue_bank, name);
    if (cue < 0) return;
    if (stop) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
    else audio_play_bank_cue(mixer, cue, 1);
}

static inline void bs08_attach_fx(EffectWorld *w, int *handle, const char *key, int active, const float at[3]) {
    /* Negative marks a projectile slot reused before its old emitter was drawn down. */
    if (*handle < 0 || (!active && *handle)) {
        fx_kill(w, abs(*handle) - 1);
        *handle = 0;
    }
    if (!active) return;
    if (!fx_active(w, *handle - 1)) *handle = fx_spawn_projectile(w, effects_find(w->lib, key), at) + 1;
    fx_move(w, *handle - 1, at);
}

static inline void bs08_projectile_fx(EffectWorld *w, int *handle, const char *key, int active,
                                      const float at[3], const float dir[3]) {
    bs08_attach_fx(w, handle, key, active, at);
    if (*handle) fx_set_rotation(w, *handle - 1, atan2f(dir[2], hypotf(dir[0], dir[1])), atan2f(dir[1], dir[0]));
}

/* A checkpoint can respawn and reinitialize the boss before its next effects tick. */
static inline void bs08_clear_projectiles(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer) {
    Bs08Data *d = &boss->d8;
    bs08_kill_attack(boss);
    if (d->line_sound) bs08_cue(mixer, "bs08_line", 1);
    if (d->sounds & (1u << 10)) bs08_cue(mixer, "bs08_assault_loop", 1);
    d->sounds = d->impact_count = 0;
    d->line_sound = d->burst_count = 0;
    for (int k = 0; k < BS08_SHADOWS; k++) {
        Bs08Shadow *s = &d->shadows[k];
        if (world) {
            if (s->touch_fx) fx_kill(world, s->touch_fx - 1);
            if (s->line_fx) fx_kill(world, s->line_fx - 1);
        }
        *s = (Bs08Shadow){0};
    }
    if (world) {
        bs08_attach_fx(world, &d->warning.fx, NULL, 0, NULL);
        bs08_attach_fx(world, &d->beacon_fx, NULL, 0, NULL);
        bs08_attach_fx(world, &d->aim_fx, NULL, 0, NULL);
    }
    for (int i = 0; i < BS08_SHELLS; i++) {
        Bs08Shell *s = &d->shells[i];
        s->kind = 0;
        if (world && s->fx) bs08_attach_fx(world, &s->fx, NULL, 0, NULL);
    }
}

static inline void bs08_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer) {
    Bs08Data *d = &boss->d8;
    if (!bs05_active(boss)) {
        bs08_clear_projectiles(boss, world, mixer);
        bs05_effects(boss, world, mixer);
        return;
    }
    static const char *const names[] = {"bs08_jump", "bs08_hide", "bs08_appear", "bs08_set_arm", "bs08_shot",
                                        "bs08_bit_spread", NULL, NULL, "bs08_land", "bs08_assault_loop"};
    for (int k = 0; k < (int)(sizeof(names) / sizeof(*names)); k++) {
        if (!(d->sounds & (1u << k)) || !names[k]) continue;
        if (k == 9 && !d->bit) continue;
        bs08_cue(mixer, names[k], 0);
    }
    int line = d->warning.active;
    for (int k = 0; k < d->shadow_count; k++) line |= d->shadows[k].line_points > 0;
    if (mixer && line != d->line_sound) {
        bs08_cue(mixer, "bs08_line", !line);
        d->line_sound = line;
    }
    if (d->sounds & (1u << 10)) bs08_cue(mixer, "bs08_assault_loop", 1);
    for (int i = 0; i < d->impact_count; i++) {
        const Bs08Impact *impact = &d->impacts[i];
        const int shell_hit = impact->kind == BS08_IMPACT_HIT;
        if (!shell_hit) bs08_cue(mixer, impact->kind == BS08_IMPACT_ASSAULT ? "bs08_assault_reflect" : "bs08_bit_reflect", 0);
        if (world && world->lib)
            fx_spawn_impact(world, effects_find(world->lib, shell_hit ? "shot_hit" : "bs08_spark"), impact->pos);
    }
    d->impact_count = 0;
    d->sounds = 0;
    if (world && world->lib) {
        for (int k = 0; k < d->burst_count; k++) {
            const Bs08Burst *burst = &d->bursts[k];
            fx_spawn(world, effects_find(world->lib, burst->fake ? "bs08_appear_fake" : "bs08_appear"), burst->pos);
        }
        for (int k = 0; k < d->shadow_count; k++) {
            Bs08Shadow *s = &d->shadows[k];
            float seg[BS08_SHADOW_LINE_POINTS - 1][2][3], dir[3] = {0};
            const int n = bs08_shadow_lines(s, seg);
            if (n) for (int a = 0; a < 3; a++) dir[a] = seg[n - 1][1][a] - seg[n - 1][0][a];
            bs08_projectile_fx(world, &s->line_fx, "bs08_shell_omen", n > 0, n ? seg[n - 1][1] : NULL, dir);
            if (s->touch) {
                const float at[3] = {s->pos[0], s->pos[1], s->pos[2] + BS08_HALF};
                if (!fx_active(world, s->touch_fx - 1))
                    s->touch_fx = fx_spawn(world, effects_find(world->lib, "bs08_blurring"), at) + 1;
            } else if (s->touch_fx) {
                fx_deactivate(world, s->touch_fx - 1);
                s->touch_fx = 0;
            }
        }
        Bs08Warning *w = &d->warning;
        bs08_projectile_fx(world, &w->fx, "bs08_shell_omen", w->active && w->delay <= 0, w->pos, w->dir);
        const Bs08Bit *assault = &d->bits[BS08_ASSAULT];
        bs08_attach_fx(world, &d->beacon_fx, "bs08_beacon", d->bit && assault->settled, assault->pos);
        bs08_attach_fx(world, &d->aim_fx, "bs08_sharpshoot", d->assault_aim, d->aim_from);
        if (d->aim_fx) fx_set_beam_z(world, d->aim_fx - 1, d->aim_from, d->aim_to, 600);
        for (int i = 0; i < BS08_SHELLS; i++) {
            Bs08Shell *s = &d->shells[i];
            if (s->kind || s->fx)
                bs08_projectile_fx(world, &s->fx, s->kind == BS08_SHELL_MAD ? "bs08_shell_mad" : "bs08_shell",
                                   s->kind, s->pos, s->dir);
        }
    }
    d->burst_count = 0;
    bs05_effects(boss, world, mixer);
}

#endif
