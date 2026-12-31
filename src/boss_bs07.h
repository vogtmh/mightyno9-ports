#ifndef MN9_BOSS_BS07_H
#define MN9_BOSS_BS07_H

#include "boss_bs05.h"

#define BS07_HEALTH 400
#define BS07_ARENA_Y0 79212.0f
#define BS07_WALL_Y0 79375.125f  /* DynamicBlockingVolume_2 (half width 128) teleported to Note_6 (79247.125) */
#define BS07_WALL_Y1 81280.0f    /* BlockingVolume_0 */
#define BS07_TRIGGER_Y 79589.875f  /* MN9HostPlayerTrigger_1: 79708 less its radius */
#define BS07_ARENA_Y1 84212.0f
#define BS07_MOVE_Y0 79409.257813f
#define BS07_MOVE_Y1 81245.914063f
#define BS07_SPAWN_Y 80940.34375f
#define BS07_HEIGHT 130.0f
#define BS07_RADIUS 45.0f
#define BS07_DEFEAT_Y 80877.1953125f
#define BS07_BECK_Y 79936.34375f
static const float bs07_return_camera[3] = {-1057.56188965f, 80794.296875f, 333.5300293f};

enum { BS07_CUT_HERALD = 100, BS07_CUT, BS07_SLIDE_HERALD, BS07_SLIDE, BS07_JUMP_HERALD,
    BS07_JUMP, BS07_FALL_CUT, BS07_KICK, BS07_RECOVER, BS07_SPECIAL_HERALD, BS07_SPECIAL,
    BS07_AERIAL_CUT, BS07_MOVE, BS07_FALL, BS07_REPAIR_HERALD, BS07_REPAIR,
    BS07_REPAIR_RETURN, BS07_RUNAWAY_HERALD, BS07_RUNAWAY_UP, BS07_RUNAWAY_RETURN,
    BS07_RESORPTION, BS07_SPECIAL_JUMP, BS07_SPECIAL_END, BS07_DEFEATED,
    BS07_SLIDE_APPROACH, BS07_TURN_IN, BS07_TURN_OUT, BS07_KICK_BACK, BS07_STATE_COUNT };

static const int bs07_special_pattern[7] = {2, 8, 10, 0, 12, 2, 6};
static const float bs07_special_move_time[7] = {.7f, .65f, .6f, .375f, .375f, .375f, .375f};
static const float bs07_special_stay_time[7] = {.4f, .2f, .1f, .01f, .01f, .01f, .01f};
static const int bs07_special_hold[7] = {0, 0, 0, 1, 0, 1, 0};
static const int bs07_special_shake[7] = {3, 2, 1, 4, 4, 4, 4};
enum { BS07_SLASH_COMBAT = 1, BS07_SLASH_OMEN_PLAYED = 2, BS07_SLASH_CUT_PLAYED = 4 };

static inline void bs07_special_camera(const BossBs05 *boss, float position[3]) {
    const int pattern = boss->d7.special_shake;
    const float age = boss->d7.special_shake_t;
    const float duration = pattern == 4 ? .6f : .3f;
    if (!pattern || age >= duration) return;
    const float offset = sinf(age * 100) * fminf(1, (duration - age) / .1f);
    position[1] += offset * (pattern == 2 || pattern == 4 ? 50 : 25);
    position[2] += offset * (pattern == 3 || pattern == 4 ? 50 : 25);
}

static inline void bs07_init(BossBs05 *boss, float plane_x, const float arena[4], float spawn_y,
                             const AudioBank *bank) {
    bs05_init(boss, plane_x, arena, spawn_y, bank);
    boss->brandish = 1;
    boss->d7.move_y[0] = arena[0] + 100;
    boss->d7.move_y[1] = arena[2] - 100;
    boss->d7.spawn_floor = arena[1];
    boss->d7.wall_y[0] = arena[0];
    boss->d7.wall_y[1] = arena[2];
    boss->sword_health = 60;
    boss->set = -1;
    boss->d7.aura_fx = -1;
    boss->d7.voice_cue = boss->d7.cut_cue = -1;
    boss->card_t = .8f;  /* EndBattlePose, Delay_1 .8, then MN9SeqActCamInterpToCamActor_0 */
    for (int index = 0; index < 7; index++)
        boss->d7.slashes[index].warning_fx = boss->d7.slashes[index].slash_fx = -1;
}

static inline int bs07_can_enter(const Player *player) {
    return player->y >= BS07_TRIGGER_Y - 34 && player->y <= BS07_ARENA_Y1 - 34;
}

static inline void bs07_init_stage(BossBs05 *boss, const CollisionGrid *grid, const Level *level,
                                   const AudioBank *bank) {
    float ground = collide_down(grid, level, BS07_SPAWN_Y, 403.4573f, -196.5427f);
    if (!COLLIDE_HIT_GROUND(ground)) ground = 138;
    const float arena[4] = {BS07_ARENA_Y0, ground, BS07_ARENA_Y1, ground + 2048};
    bs07_init(boss, level->plane_x, arena, BS07_SPAWN_Y, bank);
    /* SetMoveLimitLocation is independent of the camera's activation volume. */
    boss->d7.move_y[0] = BS07_MOVE_Y0;
    boss->d7.move_y[1] = BS07_MOVE_Y1;
    boss->d7.wall_y[0] = BS07_WALL_Y0;
    boss->d7.wall_y[1] = BS07_WALL_Y1;
}

static inline float bs07_limit(const BossBs05 *boss, float y) {
    return fmaxf(boss->d7.move_y[0], fminf(boss->d7.move_y[1], y));
}

static inline void bs07_ground(BossBs05 *boss, const CollisionGrid *grid, const Level *level) {
    if (boss->state == BS05_INTRO && boss->d7.appearing && boss->d7.appearing < 3) return;
    if (!bs05_active(boss)) return;
    if (boss->state == BS07_SPECIAL || boss->state == BS07_SPECIAL_END) return;
    const float ground = collide_down(grid, level, boss->y, boss->z + 36, boss->arena[1] - 256);
    if (!COLLIDE_HIT_GROUND(ground)) return;
    const float displacement = ground - boss->arena[1];
    const int airborne = boss->state == BS07_JUMP || boss->state == BS07_AERIAL_CUT || boss->state == BS07_FALL_CUT ||
                         boss->state == BS07_KICK || boss->state == BS07_KICK_BACK || boss->state == BS07_FALL;
    if (!airborne && fabsf(boss->z - boss->arena[1]) < 4) boss->z += displacement;
    boss->arena[1] = ground;
    boss->arena[3] += displacement;
}

static inline int bs07_sliding(const BossBs05 *boss) {
    return boss->state == BS07_SLIDE_HERALD || boss->state == BS07_SLIDE;
}

static inline void bs07_box(const BossBs05 *boss, float box[4]) {
    const int sliding = bs07_sliding(boss);
    /* The slide replaces the pawn cylinder with the low shell attached at the model's Root. */
    const float radius = sliding ? 45 : BS07_RADIUS;
    box[0] = boss->y - radius;
    box[1] = boss->z - (sliding ? 30 : 0);
    box[2] = boss->y + radius;
    box[3] = boss->z + (sliding ? 30 : BS07_HEIGHT);
}

static inline uint32_t bs07_body(const BossBs05 *boss) {
    return CHAR_BODY_NORMAL | (boss->state != BS05_IDLE && boss->sword_broken ? CHAR_WEAPON_HIDDEN : 0);
}

static inline void bs07_resorption(BossBs05 *boss, const Player *player) {
    boss->d7.special_setup = 0;
    boss->brandish_damage_back = player->vy * boss->facing > 0;
    boss->vy = 500 * (boss->brandish_damage_back ? boss->facing : -boss->facing);
    boss->vz = 500;
    boss->runaway = 0;
    bs05_state(boss, BS07_RESORPTION);
}

static inline void bs07_sword_damage(BossBs05 *boss, const Player *player, float damage) {
    if (boss->sword_broken || boss->sword_invincible > 0) return;
    boss->sword_health -= (int)damage;
    boss->sword_invincible = .1f;
    boss->d7.sword_hit = 1;
    if (boss->sword_health <= 0) {
        boss->sword_health = 0;
        boss->sword_broken = 1;
        boss->d7.sword_break = 1;
        boss->sword_repair_t = 10;
        bs07_resorption(boss, player);
    }
}

static inline int bs07_spinning(const BossBs05 *boss) {
    return boss->state == BS07_CUT || boss->state == BS07_AERIAL_CUT;
}

/* CheckHitPlayerShellBox(HitBoxSize[0]) / CheckHitPlayerShellSphere(AerialTurnCutHitRadius, OffsetSize[0]): a
   player shell inside the spin's region and flying towards Brandish's centre touches its shield. The test point is
   the nearest one on the shot's path this update. */
static inline int bs07_shield_touch(const BossBs05 *boss, const Shot *shot) {
    const float center_z = boss->z + BS07_HEIGHT * .5f;
    const float velocity_y = shot->kind == SHOT_BUSTER ? shot->dir * cosf(shot->pitch) : shot->vel[0];
    if ((shot->previous_y - boss->y) * velocity_y >= 0) return 0;
    if (boss->state == BS07_CUT) {
        const float y = fmaxf(fminf(shot->previous_y, shot->pos[1]), fminf(boss->y, fmaxf(shot->previous_y, shot->pos[1])));
        return fabsf(y - boss->y) <= 230 && fabsf(shot->pos[2] - center_z) <= 130;
    }
    const float center_y = boss->y + boss->facing * 10;
    const float y = fmaxf(fminf(shot->previous_y, shot->pos[1]), fminf(center_y, fmaxf(shot->previous_y, shot->pos[1])));
    const float delta_y = y - center_y, delta_z = shot->pos[2] - (center_z - 15);
    return delta_y * delta_y + delta_z * delta_z <= 220 * 220;
}

static inline int bs07_body_shield(const BossBs05 *boss) {
    return boss->d7.special_setup || boss->state == BS07_RUNAWAY_HERALD ||
           boss->state == BS07_RUNAWAY_UP || boss->state == BS07_RUNAWAY_RETURN;
}

static inline void bs07_shots(BossBs05 *boss, Player *player) {
    if (boss->state == BS07_RESORPTION || boss->state == BS07_DEFEATED) return;
    float box[4];
    bs07_box(boss, box);
    const int spinning = bs07_spinning(boss);
    const int body_shield = bs07_body_shield(boss) && !boss->brandish_weak && boss->state != BS07_SPECIAL;
    if (!spinning && !body_shield && boss->state != BS05_INTRO && boss->state != BS05_DYING &&
        boss->state != BS05_DEAD && boss->state != BS07_SPECIAL)
        player_add_ray_boss_target(player, PLAYER_TARGET_BOSS, box);
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &player->shots[index];
        if (!player_shot_can_contact(shot)) { boss->shot_hits &= ~(UINT64_C(1) << index); continue; }
        if (shot->refracted) continue;
        const int touched = spinning && (shot->swept || shot->kind == SHOT_BUSTER) && bs07_shield_touch(boss, shot);
        if (body_shield || (spinning && !boss->brandish_weak && shot->kind != SHOT_BIT && !shot->ray)) {
            /* ChangeEnableShield: the cylinder's DamageHitInfo is HitShield (HDP_Shield, bRefractablel). bZoneHit
               attacks (blasts, hold propellers) and the bullets / propellers whose HitTouched ignores the refraction
               pass on without effect. */
            const int body = (shot->kind == SHOT_BUSTER || shot->swept) && player_shot_before_wall(shot, box) &&
                fmaxf(shot->previous_y, shot->pos[1]) >= box[0] && fminf(shot->previous_y, shot->pos[1]) <= box[2] &&
                shot->pos[2] >= box[1] && shot->pos[2] <= box[3];
            if ((touched || body) && player_shot_shield(player, index, boss->y) && shot->refracted &&
                boss->d7.reflect_count < 4) {
                boss->d7.reflect_pos[boss->d7.reflect_count][0] = shot->pos[1];
                boss->d7.reflect_pos[boss->d7.reflect_count++][1] = shot->pos[2];
            }
            continue;
        }
        if (shot->kind != SHOT_BUSTER) {
            const int damage = boss->state == BS07_SPECIAL ? 0 : player_shot_boss(player, index, box, 20.0f);
            if (damage && !boss->brandish_weak && boss->state != BS05_WEAK && boss->state != BS05_DYING && boss->state != BS05_INTRO &&
                !spinning && (boss->invincible <= 0 || shot->blast_followup == PLAYER_TARGET_BOSS)) {
                boss->weaken += boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS07, player, shot));
                boss->flash = .08f;
                boss->invincible = .1f;
                if (shot->kind == SHOT_FREEZE) boss->d7.freeze_t = 10;
            }
            if (damage && shot->ray == PLAYER_WEAPON_MIC && shot->kind == SHOT_DRILL)
                bs07_sword_damage(boss, player, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS07, player, shot)));
            continue;
        }
        if (!shot->swept || (boss->shot_hits >> index & 1u) || boss->state == BS07_SPECIAL) continue;
        /* Weakened, the shield's HitDefendProcess is HDP_Damage: the whole spin region takes the hit. */
        if (!touched && (!player_shot_before_wall(shot, box) || fmaxf(shot->previous_y, shot->pos[1]) < box[0] - 20 ||
            fminf(shot->previous_y, shot->pos[1]) > box[2] + 20 ||
            shot->pos[2] < box[1] - 20 || shot->pos[2] > box[3] + 20)) continue;
        const int damage = player_shot_damage(shot);
        const float entry = touched ? shot->pos[1] : shot->dir > 0 ? box[0] : box[2];
        if (shot->powered) {
            boss->shot_hits |= UINT64_C(1) << index;
            player_shot_impact(player, index, entry, shot->pos[2]);
        } else {
            shot->pos[1] = entry;
            player_shot_hit(player, index);
        }
        if (!boss->brandish_weak && boss->state != BS05_WEAK && boss->state != BS05_DYING && boss->state != BS05_INTRO &&
            !spinning && boss->invincible <= 0) {
            boss->weaken += boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS07, player, shot));
            boss->flash = .08f;
            boss->invincible = .1f;
        }
    }
}

static inline int bs07_action_pattern(int near, unsigned choice) {
    choice &= 15u;
    if (near) return choice < 1 ? 0 : choice < 11 ? 1 : 2;
    return choice < 9 ? 0 : 2;
}

static inline int bs07_swordless_pattern(int near, unsigned choice) {
    choice &= 15u;
    return near ? (choice < 4 ? 0 : choice < 10 ? 1 : 2) : (choice < 6 ? 0 : 2);
}

static inline int bs07_runaway_pattern(int near, unsigned choice) {
    choice &= 15u;
    return near ? (choice < 7 ? 0 : choice < 12 ? 1 : 2) : (choice < 4 ? 0 : 2);
}

static inline void bs07_melee(BossBs05 *boss, Player *player) {
    float attack[4], body[4];
    if (player->attack.boss_hit || !player_attack_box(player, attack) || boss->state == BS05_INTRO ||
        boss->state == BS05_WEAK || boss->state == BS05_DYING || boss->state == BS05_DEAD ||
        boss->state == BS07_SPECIAL || boss->state == BS07_RESORPTION || boss->state == BS07_DEFEATED) return;
    bs07_box(boss, body);
    if (attack[0] > body[2] || attack[2] < body[0] || attack[1] > body[3] || attack[3] < body[1]) return;
    player->attack.boss_hit = 1;
    if ((bs07_spinning(boss) || bs07_body_shield(boss)) && !boss->brandish_weak) {
        /* The shield refracts the tackle shell (NotifyHitBump); bZoneHit slashes pass without effect. */
        player_tackle_bump(player);
        return;
    }
    const int damage = boss_scaled_damage(player_attack_damage(player), boss_attack_rate(&BOSS_RATES_BS07, player));
    if (!boss->brandish_weak && boss->invincible <= 0 && boss->state != BS07_CUT && boss->state != BS07_AERIAL_CUT) {
        boss->weaken += damage;
        boss->flash = .08f;
        boss->invincible = .1f;
        player_boss_attack_struck(player, PLAYER_TARGET_BOSS, body);
        player_ray_tackle_bump(player);
    }
    if (player->character != PLAYER_RAY && player->weapon == PLAYER_WEAPON_MIC)
        bs07_sword_damage(boss, player, damage);
}

static inline void bs07_select_action(BossBs05 *boss, const Player *player, int health) {
    if (health <= BS07_HEALTH / 2 && (!boss->gun_done || boss->fight_t >= boss->intro_t)) {
        boss->ex_mode = 1;
        boss->gun_done = 1;
        boss->intro_t = boss->fight_t + 30;
        boss->d7.special_setup = 1;
        boss->d7.special_index = 0;
        boss->vy = boss->vz = 0;
        bs05_state(boss, boss->sword_broken ? BS07_REPAIR_HERALD :
                         !boss->runaway ? BS07_RUNAWAY_HERALD : BS07_SPECIAL_HERALD);
        return;
    }
    if (boss->sword_broken && boss->sword_repair_t <= 0) {
        boss->vy = boss->vz = 0;
        bs05_state(boss, BS07_REPAIR_HERALD);
        return;
    }
    if (!boss->runaway && boss->weaken >= 10) {
        boss->vy = boss->vz = 0;
        bs05_state(boss, BS07_RUNAWAY_HERALD);
        return;
    }
    const int near = fabsf(player->y - boss->y) < 512;
    int pattern;
    unsigned choice;
    do {
        choice = bs05_rand(boss) & 15u;
        pattern = boss->sword_broken ? bs07_swordless_pattern(near, choice) :
              boss->runaway ? bs07_runaway_pattern(near, choice) : bs07_action_pattern(near, choice);
    } while (pattern == boss->set && boss->action >= 2);
    boss->action = pattern == boss->set ? boss->action + 1 : 1;
    boss->set = pattern;
    boss->jump_near = near;
    boss->swoop_check = !near && choice >= (!boss->sword_broken && boss->runaway ? 12u : 10u);
    if (pattern == 0) boss->target_y = boss->y + boss->facing * 1000;
    bs05_state(boss, pattern == 0 ? BS07_MOVE : pattern == 1 ? BS07_SLIDE_APPROACH : BS07_JUMP_HERALD);
}

static inline void bs07_begin_action(BossBs05 *boss, const Player *player, int health) {
    bs05_face(boss, player);
    bs07_select_action(boss, player, health);
}

static inline int bs07_wall_ahead(const BossBs05 *boss, const CollisionGrid *grid, const Level *level, float dt) {
    if (!grid || !level) return 0;
    const float from = boss->y + boss->facing * BS07_RADIUS;
    const float to = from + boss->facing * (10 + fabsf(boss->vy) * dt);
    return collide_side(grid, level, boss->z + BS07_HEIGHT * .5f, from, to) != to;
}

static inline void bs07_turn(BossBs05 *boss) {
    boss->vy = 0;
    bs05_state(boss, BS07_TURN_IN);
}

static inline void bs07_begin_jump(BossBs05 *boss) {
    const int direction = boss->jump_near ? (bs05_rand(boss) & 1u ? 1 : -1) : boss->facing;
    const int jump_type = boss->runaway && boss->jump_near ? (int)(bs05_rand(boss) % 3u) :
                          (bs05_rand(boss) & 1u ? 2 : 0);
    const float span = boss->d7.move_y[1] - boss->d7.move_y[0];
    boss->jump_height = jump_type == 2 ? 410 : 512;
    boss->d7.jump_duration = boss->d7.freeze_t > 0 ? .75f : 1;
    if (boss->d7.freeze_t > 0) boss->jump_height *= .75f;
    boss->jump_t = 0;
    boss->jump_start[0] = boss->y;
    boss->jump_start[1] = boss->z;
    boss->target_y = bs07_limit(boss, boss->y + direction * span * (jump_type == 1 ? .25f : jump_type == 2 ? .5f : 1) *
                               (boss->d7.freeze_t > 0 ? .5f : 1));
    boss->vy = boss->target_y - boss->y;
    boss->vz = 4 * boss->jump_height / boss->d7.jump_duration;
    bs05_state(boss, BS07_JUMP);
}

static inline int bs07_near_shot(const BossBs05 *boss, const Player *player) {
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        const Shot *shot = &player->shots[index];
        if (shot->active && fabsf(shot->pos[1] - boss->y) <= 150 &&
            fabsf(shot->pos[2] - boss->z - BS07_HEIGHT * .5f) <= 200) return 1;
    }
    return 0;
}

static inline void bs07_begin_kick(BossBs05 *boss, const Player *player) {
    const float angle = fmaxf(.26179939f, fminf(1.30899694f,
                        atan2f(boss->z - player->z, (player->y - boss->y) * boss->facing)));
    boss->attack_direction[0] = boss->facing * cosf(angle);
    boss->attack_direction[1] = -sinf(angle);
    boss->vy = boss->vz = 0;
    bs05_state(boss, BS07_KICK);
}

static inline void bs07_recover(BossBs05 *boss) {
    const int state = bs07_sliding(boss) ? BS07_SLIDE : boss->state == BS07_KICK_BACK ? BS07_KICK : boss->state;
    boss->brandish_recover_state = state;
    if (state == BS07_FALL_CUT) boss->d7.landing_hit = 1;
    const float landing = state == BS07_CUT ? .433333f : state == BS07_SLIDE ? .25f :
                          state == BS07_KICK ? .433333f : .216667f;
    const float returning = state == BS07_CUT ? .35f : state == BS07_SLIDE ? .316667f :
                            state == BS07_KICK ? .283333f :
                            state == BS07_AERIAL_CUT || state == BS07_FALL_CUT ? .416667f : 0;
    const float stiff = state == BS07_CUT || state == BS07_SLIDE || state == BS07_AERIAL_CUT ||
                        state == BS07_FALL_CUT ? .7f + (boss->brandish_weak ? .25f : 0) : 0;
    boss->brandish_return_t = landing + stiff;
    boss->brandish_recover_t = boss->brandish_return_t + returning;
    boss->vy = boss->vz = 0;
    bs05_state(boss, BS07_RECOVER);
}

static inline void bs07_appearance_limits(BossBs05 *boss) {
    float *limits = boss->d7.limits;
    const float span = boss->arena[2] - boss->arena[0] + 110;
    const float distance = sqrtf(span * span + 770 * 770);
    limits[0] = boss->arena[0] - 55 - 200 * span / distance;
    limits[1] = boss->arena[2] + 55 + 200 * span / distance;
    limits[2] = boss->arena[1] + 760 + 200 * 770 / distance;
    limits[3] = boss->arena[1] - 10 - 200 * 770 / distance;
    limits[4] = boss->arena[1] + 1160;
    limits[5] = boss->arena[1] - 410;
}

static inline void bs07_special_limits(BossBs05 *boss) {
    const float floor = boss->d7.spawn_floor;
    float *limits = boss->d7.limits;
    const float span = boss->d7.move_y[1] - boss->d7.move_y[0] + 110;
    const float distance = hypotf(span, 770);
    limits[0] = boss->d7.move_y[0] - 55 - 200 * span / distance;
    limits[1] = boss->d7.move_y[1] + 55 + 200 * span / distance;
    limits[2] = floor + 770 + 200 * 770 / distance;
    limits[3] = floor - 200 * 770 / distance;
    limits[4] = floor + 1170;
    limits[5] = floor - 400;
}

static inline void bs07_special_pass(BossBs05 *boss, const Player *player) {
    Bs07Data *data = &boss->d7;
    const int pattern = bs07_special_pattern[data->special_index];
    const float *limits = data->limits;
    float *from = data->special_from, *to = data->special_to;
    if (pattern == 0 || pattern == 2) {
        from[0] = to[0] = player->y;
        from[1] = limits[pattern == 2 ? 4 : 5];
        to[1] = limits[pattern == 2 ? 5 : 4];
        boss->facing = -1;
    } else {
        from[0] = limits[pattern == 8 ? 0 : 1];
        to[0] = limits[pattern == 8 ? 1 : 0];
        from[1] = pattern == 10 ? limits[3] : pattern == 12 ? limits[2] :
                  data->spawn_floor + (pattern == 8 ? 107 : 195);
        to[1] = pattern == 10 ? limits[2] : pattern == 12 ? limits[3] : from[1];
        boss->facing = pattern == 8 ? 1 : -1;
    }
    data->special_t = 0;
    Bs07Slash *slash = &data->slashes[data->special_index];
    memcpy(slash->from, from, sizeof(slash->from));
    memcpy(slash->to, to, sizeof(slash->to));
    slash->fx_events = BS07_SLASH_COMBAT;
    slash->state = 1;
    slash->t = 0;
}

static inline int bs07_line_box(const float from[2], const float to[2], const float box[4]) {
    float entry = 0, exit = 1;
    for (int axis = 0; axis < 2; axis++) {
        const float delta = to[axis] - from[axis];
        if (fabsf(delta) < .00001f) {
            if (from[axis] < box[axis] || from[axis] > box[axis + 2]) return 0;
        } else {
            const float first = (box[axis] - from[axis]) / delta;
            const float last = (box[axis + 2] - from[axis]) / delta;
            entry = fmaxf(entry, fminf(first, last));
            exit = fminf(exit, fmaxf(first, last));
            if (entry > exit) return 0;
        }
    }
    return 1;
}

static inline void bs07_appearance_pass(BossBs05 *boss) {
    static const int patterns[6] = {12, 14, 16, 10, 9, 12};
    static const float start_offsets[6][2] = {{-300,0},{150,0},{400,0},{0,0},{0,300},{0,-500}};
    static const float end_offsets[6][2] = {{800,0},{-1400,0},{-600,0},{1200,0},{0,800},{1000,0}};
    Bs07Data *data = &boss->d7;
    const int index = data->special_index, pattern = patterns[index];
    const float *limits = data->limits;
    const int right = pattern == 12 || pattern == 10;
    data->special_from[0] = limits[right ? 1 : 0] + start_offsets[index][0];
    data->special_to[0] = limits[right ? 0 : 1] + end_offsets[index][0];
    data->special_from[1] = (pattern == 14 || pattern == 10 ? limits[3] :
                            pattern == 9 ? boss->arena[1] + 120 : limits[2]) + start_offsets[index][1];
    data->special_to[1] = (pattern == 14 || pattern == 10 ? limits[2] :
                          pattern == 9 ? boss->arena[1] + 120 : limits[3]) + end_offsets[index][1];
    boss->facing = right ? -1 : 1;
    boss->y = data->special_from[0];
    boss->z = data->special_from[1];
    data->special_t = 0;
    Bs07Slash *slash = &data->slashes[index];
    memcpy(slash->from, data->special_from, sizeof(slash->from));
    memcpy(slash->to, data->special_to, sizeof(slash->to));
    slash->state = 1;
    slash->t = 0;
}

static inline int bs07_appearing(BossBs05 *boss) {
    return boss->state == BS05_INTRO && boss->d7.appearing < 4;
}

static inline void bs07_slash_tick(Bs07Slash *slash, Player *player, float dt, int intro) {
    slash->t += dt;
    if (intro) {
        if (slash->t >= .06f) slash->state = 3;
        return;
    }
    if (slash->t < .025f) return;
    const float half_width = 70 - 315 * fmaxf(0, slash->t - .085f);
    if (half_width <= 0) {
        slash->state = 3;
        return;
    }
    if (player->dead_time > 0 || !player_vulnerable(player)) return;
    float box[4];
    player_box(player, box);
    const float delta_y = slash->to[0] - slash->from[0], delta_z = slash->to[1] - slash->from[1];
    const float distance = hypotf(delta_y, delta_z);
    if (distance == 0) return;
    for (int side = -1; side <= 1; side += 2) {
        const float offset_y = -delta_z / distance * half_width * side;
        const float offset_z = delta_y / distance * half_width * side;
        const float from[2] = {slash->from[0] + offset_y, slash->from[1] + offset_z};
        const float to[2] = {slash->to[0] + offset_y, slash->to[1] + offset_z};
        if (bs07_line_box(from, to, box)) {
            player_hurt_combat(player, 4, slash->from[0]);
            return;
        }
    }
}

static inline void bs07_slashes(BossBs05 *boss, Player *player, float dt) {
    for (int index = 0; index < 7; index++) {
        Bs07Slash *slash = &boss->d7.slashes[index];
        if (slash->state == 2) bs07_slash_tick(slash, player, dt, boss->state == BS05_INTRO);
    }
}

static inline int bs07_update(BossBs05 *boss, Player *player, const CollisionGrid *grid, const Level *level,
                              int *health, float dt) {
    boss->absorb_level = -1;
    if (boss->d7.special_shake) boss->d7.special_shake_t += dt;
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
    if (boss->state == BS05_WEAK) bs05_state(boss, BS05_WAIT);
    bs07_slashes(boss, player, dt);
    boss->t += dt;
    boss->state_t += dt;
    boss->flash = fmaxf(0, boss->flash - dt);
    boss->invincible = fmaxf(0, boss->invincible - dt);
    boss->sword_invincible = fmaxf(0, boss->sword_invincible - dt);
    boss->sword_repair_t = fmaxf(0, boss->sword_repair_t - dt);
    boss->d7.freeze_t = fmaxf(0, boss->d7.freeze_t - dt);
    if (boss->state != BS05_INTRO && boss->state != BS05_DYING) boss->fight_t += dt;
    if (!boss->sword_broken && boss->state == BS07_MOVE && boss->state_t >= .2f &&
        (boss->runaway || bs07_near_shot(boss, player))) {
        boss->target_y = boss->y + boss->facing * 1000;
        bs05_state(boss, BS07_CUT);
    }
    if (!boss->sword_broken && boss->state == BS07_JUMP && boss->jump_t >= .2f &&
        (boss->runaway || bs07_near_shot(boss, player))) bs05_state(boss, BS07_AERIAL_CUT);
    bs07_shots(boss, player);
    bs07_melee(boss, player);
    if (boss->brandish_weak) {
        boss->weak_t += dt;
        boss->brandish_heal_t -= dt;
        while (boss->brandish_heal_t <= 0 && boss->brandish_weak) {
            boss->weaken = fmaxf(0, boss->weaken - 20);
            boss->brandish_heal_t += 1;
            if (boss->weaken <= 0) boss->brandish_weak = 0;
        }
    }
    if (*health > 0 && !boss->brandish_weak && boss->weaken >= fminf(100, *health) &&
        boss->state != BS05_DYING && boss->state != BS05_INTRO) {
        boss->weaken = fminf(100, *health);
        boss->brandish_weak = 1;
        player->tackle_bump = 0;
        boss->brandish_heal_t = 3;
        boss->weak_t = 0;
    }
    switch (boss->state) {
    case BS05_INTRO:
        if (!boss->d7.appearing) {
            boss->d7.appearing = 1;
            boss->d7.special_index = 0;
            bs07_appearance_limits(boss);
            bs07_appearance_pass(boss);
        }
        boss->d7.appearance_t += dt;
        if (boss->d7.appearing == 1) {
            boss->d7.special_t += dt;
            const float progress = fminf(1, fmaxf(0, (boss->d7.special_t - .01f) / .2f));
            boss->y = boss->d7.special_from[0] + (boss->d7.special_to[0] - boss->d7.special_from[0]) * progress;
            boss->z = boss->d7.special_from[1] + (boss->d7.special_to[1] - boss->d7.special_from[1]) * progress;
            if (progress >= 1) {
                if (++boss->d7.special_index < 6) bs07_appearance_pass(boss);
                else {
                    for (int index = 0; index < 6; index++)
                        boss->d7.slashes[index].state = 2, boss->d7.slashes[index].t = -.025f;
                    boss->d7.appearing = 2;
                    boss->y = BS07_SPAWN_Y;
                    boss->z = boss->d7.limits[4];
                    boss->facing = -1;
                    boss->vy = boss->vz = 0;
                }
            }
        } else if (boss->d7.appearing == 2 && boss->d7.appearance_t >= 1.5f) {
            boss->d7.appearance_cut = 1;
            boss->d7.appearing = 3;
        } else if (boss->d7.appearing == 3 && bs05_fall(boss, dt)) {
            boss->d7.appearing = 4;
            boss->d7.landed_t = 0;
        }
        if (boss->d7.appearing == 4) {
            boss->d7.landed_t += dt;
            if (boss->d7.landed_t < .216667f) break;
            boss->d7.appearing = 5;
            boss->d7.appearance_message = 1;
        }
        if (boss->d7.appearing < 5) break;
        boss->d7.landed_t += dt;
        if (!boss->hold) {
            if (boss->intro_t < 0) boss->intro_t = 0;
            boss->intro_t += dt;
            if (boss->intro_t >= 7.194338f) {
                boss->y = BS07_SPAWN_Y;
                boss->z = boss->arena[1];
                boss->facing = -1;
                bs05_state(boss, BS05_WAIT);
            }
        }
        break;
    case BS05_WAIT:
        if (boss->state_t >= .3f) bs07_begin_action(boss, player, *health);
        break;
    case BS07_REPAIR_HERALD:
        if (boss->state_t >= .166667f) {
            boss->sword_health = 60;
            boss->sword_broken = 0;
            boss->d7.sword_repair = 1;
            bs05_state(boss, BS07_REPAIR);
        }
        break;
    case BS07_REPAIR:
        if (boss->state_t >= 1.0f / 3 + .4f) bs05_state(boss, BS07_REPAIR_RETURN);
        break;
    case BS07_REPAIR_RETURN:
        if (boss->state_t >= 1.0f / 6 + (boss->d7.special_setup ? .05f : 0))
            bs05_state(boss, boss->d7.special_setup ? (!boss->runaway ? BS07_RUNAWAY_HERALD : BS07_SPECIAL_HERALD) : BS05_WAIT);
        break;
    case BS07_RUNAWAY_HERALD:
        if (boss->state_t >= .55f) {
            boss->runaway = 1;
            bs05_state(boss, BS07_RUNAWAY_UP);
        }
        break;
    case BS07_RUNAWAY_UP:
        if (boss->state_t >= .5f) bs05_state(boss, BS07_RUNAWAY_RETURN);
        break;
    case BS07_RUNAWAY_RETURN:
        if (boss->state_t >= .633333f + (boss->d7.special_setup ? .05f : 0))
            bs05_state(boss, boss->d7.special_setup ? BS07_SPECIAL_HERALD : BS05_WAIT);
        break;
    case BS07_CUT_HERALD:
        if (boss->state_t >= .183333f) {
            boss->target_y = boss->y + boss->facing * 1000;
            bs05_state(boss, BS07_CUT);
        }
        break;
    case BS07_SLIDE_APPROACH: {
        boss->vy = fmaxf(-1000, fminf(1000, boss->vy + boss->facing * 10000 * dt));
        const float next_y = boss->y + boss->vy * dt;
        if (bs07_wall_ahead(boss, grid, level, dt) || bs07_limit(boss, next_y) != next_y) {
            bs07_turn(boss);
        } else if (fabsf(player->y - boss->y) <= 80 &&
                   fabsf((player->z + 64) - (boss->z + BS07_HEIGHT * .5f)) <= 500) {
            boss->d7.slide_start_y = boss->y;
            bs05_state(boss, BS07_SLIDE_HERALD);
        } else {
            boss->y = next_y;
        }
        break;
    }
    case BS07_TURN_IN:
        if (boss->state_t >= .116667f) {
            boss->facing = -boss->facing;
            bs05_state(boss, BS07_TURN_OUT);
        }
        break;
    case BS07_TURN_OUT:
        if (boss->state_t >= 1.0f / 12) bs07_select_action(boss, player, *health);
        break;
    case BS07_SLIDE_HERALD:
    case BS07_SLIDE: {
        const float speed = (boss->runaway ? 1800 : 1200) * (boss->d7.freeze_t > 0 ? .75f : 1);
        const float distance = boss->runaway ? 900 : 700;
        boss->vy = fmaxf(-speed, fminf(speed, boss->vy + boss->facing * 9000 * dt));
        const int wall = bs07_wall_ahead(boss, grid, level, dt);
        const float next_y = boss->y + boss->vy * dt;
        if (!wall) boss->y = bs07_limit(boss, next_y);
        if (wall || boss->y != next_y || fabsf(boss->y - boss->d7.slide_start_y) >= distance)
            bs07_recover(boss);
        else if (boss->state == BS07_SLIDE_HERALD && boss->state_t >= .2f) bs05_state(boss, BS07_SLIDE);
        break;
    }
    case BS07_MOVE:
    case BS07_CUT: {
        const int spinning = boss->state == BS07_CUT;
        const int recover = spinning && boss->runaway;
        boss->vy += boss->facing * (spinning ? 4000 : 10000) * dt;
        float maximum_speed = spinning ? 800 : 1000;
        if (boss->runaway) maximum_speed += 400;
        if (boss->brandish_weak && spinning) maximum_speed *= .75f;
        if (boss->d7.freeze_t > 0) maximum_speed *= .75f;
        boss->vy = fmaxf(-maximum_speed, fminf(maximum_speed, boss->vy));
        const int wall = bs07_wall_ahead(boss, grid, level, dt);
        const float next_y = boss->y + boss->vy * dt;
        if (!wall) boss->y = bs07_limit(boss, next_y);
        if (wall || boss->y != next_y) {
            if (recover) bs07_recover(boss);
            else bs07_turn(boss);
        } else if ((boss->y - boss->target_y) * boss->facing >= 0) {
            if (recover) bs07_recover(boss);
            else {
                boss->vy = 0;
                bs05_state(boss, BS05_WAIT);
            }
        } else if (spinning && !boss->runaway && boss->state_t >= .2f) {
            /* StateMove resets its shell-check timer, but preserves the spin's travel origin and speed. */
            bs05_state(boss, BS07_MOVE);
        }
        break;
    }
    case BS07_JUMP_HERALD:
        if (boss->state_t >= .133333f) {
            bs07_begin_jump(boss);
        }
        break;
    case BS07_JUMP:
    case BS07_AERIAL_CUT: {
        boss->jump_t += dt;
        const float duration = boss->d7.jump_duration > 0 ? boss->d7.jump_duration : 1;
        const float progress = fminf(1, boss->jump_t / duration);
        const float half = progress < .5f ? progress * 2 : (progress - .5f) * 2;
        const float height = progress < .5f ? 2 * half - half * half : 1 - half * half;
        boss->y = boss->jump_start[0] + (boss->target_y - boss->jump_start[0]) * progress;
        boss->z = boss->jump_start[1] + boss->jump_height * height;
        boss->vz = 4 * boss->jump_height * (1 - 2 * progress) / duration;
        if (boss->state == BS07_AERIAL_CUT && boss->runaway && fabsf(player->y - boss->y) <= 80 &&
            player->z + 65 < boss->z && player->z + 65 >= boss->z - 1000) {
            boss->vy = boss->vz = 0;
            boss->swoop_check = 0;
            bs05_state(boss, BS07_FALL_CUT);
        } else if (progress >= .5f && boss->swoop_check) {
            boss->swoop_check = 0;
            bs07_begin_kick(boss, player);
        } else if (progress >= 1) {
            boss->z = boss->arena[1];
            bs07_recover(boss);
        }
        break;
    }
    case BS07_KICK: {
        if (boss->state_t < .25f) break;
        const float speed = fminf((2800 + (boss->runaway ? 400 : 0)) * (boss->d7.freeze_t > 0 ? .75f : 1),
                     sqrtf(boss->vy * boss->vy + boss->vz * boss->vz) + 22000 * dt);
        boss->vy = boss->attack_direction[0] * speed;
        boss->vz = boss->attack_direction[1] * speed;
        const float next_y = boss->y + boss->vy * dt;
        const int wall = bs07_wall_ahead(boss, grid, level, dt);
        if (!wall) boss->y = bs07_limit(boss, next_y);
        if (wall || boss->y != next_y) {
            boss->vy = 0;
            bs05_state(boss, BS07_FALL);
        } else {
            boss->z += boss->vz * dt;
            if (boss->z <= boss->arena[1]) {
                boss->z = boss->arena[1];
                boss->vy = -450 * boss->facing;
                boss->vz = 1500;
                bs05_state(boss, BS07_KICK_BACK);
            }
        }
        break;
    }
    case BS07_KICK_BACK: {
        boss->vz -= 2 * BS05_GRAVITY * dt;
        const float next_y = boss->y + boss->vy * dt;
        boss->y = bs07_limit(boss, next_y);
        if (boss->y != next_y) boss->vy = 0;
        boss->z += boss->vz * dt;
        if (boss->vz <= 0 && boss->z <= boss->arena[1]) {
            boss->z = boss->arena[1];
            bs07_recover(boss);
        }
        break;
    }
    case BS07_FALL_CUT:
        if (boss->state_t >= .116667f) {
            boss->vz = fmaxf(-(1800 + (boss->runaway ? 400 : 0)) * (boss->d7.freeze_t > 0 ? .75f : 1),
                             boss->vz - 18000 * dt);
            boss->z += boss->vz * dt;
        }
        if (boss->z <= boss->arena[1]) {
            boss->z = boss->arena[1];
            bs07_recover(boss);
        }
        break;
    case BS07_FALL:
        bs05_fall(boss, dt);
        if (boss->z <= boss->arena[1]) {
            bs07_recover(boss);
        }
        break;
    case BS07_RECOVER:
        if (boss->state_t >= boss->brandish_recover_t) bs05_state(boss, BS05_WAIT);
        break;
    case BS07_RESORPTION:
        if (boss->state_t >= .3f) boss->vy = 0;
        bs05_fall(boss, dt);
        boss->y = bs07_limit(boss, boss->y);
        if (boss->state_t >= .416667f && boss->z <= boss->arena[1]) bs05_state(boss, BS05_WAIT);
        break;
    case BS07_SPECIAL_HERALD:
        if (boss->state_t >= .35f && boss->state_t - dt < .35f) boss->d7.posture_cue = 1;
        if (boss->state_t >= .533333f + .4f + .05f + .133333f) {
            bs07_special_limits(boss);
            boss->jump_start[1] = boss->z;
            bs05_state(boss, BS07_SPECIAL_JUMP);
        }
        break;
    case BS07_SPECIAL_JUMP:
        {
            const float progress = fminf(1, boss->state_t * 2);
            boss->z = boss->jump_start[1] + (boss->d7.limits[4] - boss->jump_start[1]) *
                                           (2 * progress - progress * progress);
        }
        if (boss->state_t >= .5f) {
            boss->d7.special_setup = 0;
            bs05_state(boss, BS07_SPECIAL);
            bs07_special_pass(boss, player);
        }
        break;
    case BS07_SPECIAL: {
        Bs07Data *data = &boss->d7;
        data->special_t += dt;
        while (data->special_index < 7) {
            const int index = data->special_index;
            const float stay = bs07_special_stay_time[index], travel = bs07_special_move_time[index];
            if (data->special_t <= stay) break;
            const float duration = stay + travel;
            const float progress = data->special_t >= duration ? 1 : (data->special_t - stay) / travel;
            boss->y = data->special_from[0] + (data->special_to[0] - data->special_from[0]) * progress;
            boss->z = data->special_from[1] + (data->special_to[1] - data->special_from[1]) * progress;
            if (data->special_t < duration) break;
            const float remaining = data->special_t - duration;
            if (!bs07_special_hold[index]) {
                data->special_shake = bs07_special_shake[index];
                data->special_shake_t = remaining;
                data->special_cues++;
                for (int slash_index = 0; slash_index <= index; slash_index++) {
                    Bs07Slash *slash = &data->slashes[slash_index];
                    if (slash->state != 1) continue;
                    slash->state = 2;
                    slash->t = 0;
                    bs07_slash_tick(slash, player, remaining, 0);
                }
            }
            if (++data->special_index < 7) {
                bs07_special_pass(boss, player);
                data->special_t = remaining;
            } else {
                const unsigned side = 1u - (bs05_rand(boss) & 1u);
                boss->y = data->move_y[side];
                boss->z = data->limits[4];
                boss->facing = side ? -1 : 1;
                boss->vy = boss->vz = 0;
                bs05_state(boss, BS07_SPECIAL_END);
                boss->state_t = remaining;
            }
        }
        break;
    }
    case BS07_SPECIAL_END:
        if (boss->state_t >= .4f) bs05_state(boss, BS07_FALL);
        break;
    case BS05_DYING:
        if (boss->z > boss->arena[1]) bs05_fall(boss, dt);
        if (boss->state_t >= BS05_DYING_TIME) bs05_state(boss, BS05_DEAD);
        break;
    case BS07_DEFEATED:
        if (boss->state_t >= 1.433333f) {
            const float remaining = boss->state_t - 1.433333f;
            bs05_state(boss, BS05_DEAD);
            boss->state_t = remaining;
        }
        break;
    default: break;
    }
    float box[4], player_bounds[4];
    bs07_box(boss, box);
    player_box(player, player_bounds);
    const int vertical = player_bounds[1] < box[3] && player_bounds[3] > box[1];
    if (boss->brandish_weak && boss->state != BS07_SPECIAL && boss->state != BS07_RESORPTION && player->dead_time <= 0 &&
        (player->dashing || player->swept_dash || player->swoop == SWOOP_DIVE) && vertical &&
        player_bounds[0] < box[2] + 200 && player_bounds[2] > box[0] - 200) {
        const int fine = boss->state == BS07_CUT ? 0 : boss->state == BS07_AERIAL_CUT ? 1 : -1;
        if (fine >= 0 && !boss->d7.fine_done[fine]) {
            boss->d7.fine_done[fine] = 1;
            boss->d7.fine_play++;
        }
        *health = (int)fmaxf(0, *health - boss->weaken);
        boss->absorb_level = enemy_resorption_level(boss->weak_t);
        boss->absorb_pos[0] = boss->plane_x;
        boss->absorb_pos[1] = boss->y;
        boss->absorb_pos[2] = boss->z + 75;
        memcpy(boss->xel_pos, boss->absorb_pos, sizeof(boss->xel_pos));
        boss->xel_life = *health > 0 ? 3 : 0;
        boss->xel_speed = 0;
        boss->slow_delay = .01f;
        boss->weaken = 0;
        boss->brandish_weak = 0;
        boss->runaway = 0;
        boss->vy = boss->vz = 0;
        boss->invincible = 1;
        if (*health > 0) bs07_resorption(boss, player);
        else bs05_state(boss, BS05_DYING);
        return 1;
    }
    if (!boss->brandish_weak && boss->state != BS07_SPECIAL && !boss->d7.special_setup &&
        boss->state != BS07_DEFEATED && boss->state != BS05_WEAK && boss->state != BS05_DYING &&
        boss->state != BS05_DEAD && boss->state != BS05_INTRO &&
        player->dead_time <= 0 && player_vulnerable(player)) {
        /* CheckHitPlayerBox / CheckHitPlayerSphere test the player's Location (cylinder centre) against regions
           around Brandish's Location: the spins hit with SwordDamage 4, the falling cut's blade box too. Sliding
           turns his collision off; its MN9Shell_Bs07Collision (radius 45, half height 30 on Root) hits instead. */
        const float center_y = player->y, center_z = player->z + 64;
        const float boss_z = boss->z + BS07_HEIGHT * .5f;
        if (boss->state == BS07_AERIAL_CUT) {
            const float delta_y = center_y - (boss->y + boss->facing * 10), delta_z = center_z - (boss_z - 15);
            if (delta_y * delta_y + delta_z * delta_z <= 220 * 220) player_hurt_combat(player, 4, boss->y);
            return 0;
        }
        if (boss->state == BS07_CUT && !boss->sword_broken) {
            if (fabsf(center_y - boss->y) <= 230 && fabsf(center_z - boss_z) <= 130)
                player_hurt_combat(player, 4, boss->y);
            return 0;
        }
        if (boss->state == BS07_FALL_CUT && !boss->sword_broken &&
            fabsf(center_y - (boss->y + boss->facing * 90)) <= 110 && fabsf(center_z - (boss_z - 40)) <= 30) {
            player_hurt_combat(player, 4, boss->y);
            return 0;
        }
        if (vertical && player_bounds[0] < box[2] && player_bounds[2] > box[0])
            player_hurt_combat(player, boss->state == BS07_CUT || boss->state == BS07_FALL_CUT ? 4 : 3, boss->y);
    }
    return 0;
}

static inline int bs07_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]) {
    if (boss->state == BS05_IDLE) return 0;
    *time = boss->state_t;
    *loop = 0;
    switch (boss->state) {
    case BS05_INTRO:
        if (boss->d7.appearing == 1) { *clip = "Bs07_SPAttackLoop"; *loop = 1; break; }
        if (boss->d7.appearing == 2 || boss->d7.appearing == 3) { *clip = "Bs07_JampDown"; break; }
        if (boss->d7.appearing == 4) { *clip = "Bs07_JampLanding"; *time = boss->d7.landed_t; break; }
        if (boss->intro_t < 0) {
            *time = fmaxf(0, boss->d7.landed_t - .216667f);
            *clip = *time < .5f ? "Bs07_Appearance0" : "Bs07_Appearance0_loop";
            if (*time >= .5f) { *time -= .5f; *loop = 1; }
        } else {
            *clip = boss->intro_t < .833333f ? "Bs07_Appearance1" : "Bs07_Appearance2";
            *time = boss->intro_t < .833333f ? boss->intro_t : boss->intro_t - .833333f;
        }
        break;
    case BS07_CUT_HERALD: *clip = "Bs07_CutStart"; break;
    case BS07_SLIDE_APPROACH:
    case BS07_MOVE: *clip = "Bs07_Run"; *loop = 1; break;
    case BS07_TURN_IN: *clip = "Bs07_TurnIn"; break;
    case BS07_TURN_OUT: *clip = "Bs07_TurnOut"; break;
    case BS07_CUT: *clip = "Bs07_RollCutLoop"; *loop = 1; break;
    case BS07_SLIDE_HERALD: *clip = "Bs07_SlidingHerald"; break;
    case BS07_SLIDE: *clip = "Bs07_SlidingLoop"; *loop = 1; break;
    case BS07_JUMP_HERALD: *clip = "Bs07_JampHerald"; break;
    case BS07_JUMP:
        *clip = boss->jump_t < boss->d7.jump_duration * .5f ? "Bs07_JampUp" : "Bs07_JampDown";
        *time = boss->jump_t < boss->d7.jump_duration * .5f ? boss->jump_t : boss->jump_t - boss->d7.jump_duration * .5f;
        break;
    case BS07_FALL: *clip = "Bs07_JampDown"; break;
    case BS07_AERIAL_CUT: *clip = "Bs07_AirRollCutLoop"; *loop = 1; break;
    case BS07_FALL_CUT:
        *clip = boss->state_t < .016667f ? "Bs07_DownCutHerald" : "Bs07_DownCutLoop";
        if (boss->state_t >= .016667f) *time = fmaxf(0, boss->state_t - .116667f);
        break;
    case BS07_KICK:
        *clip = boss->state_t < .15f ? "Bs07_SwopeHerald" : "Bs07_SwopeLoop";
        if (boss->state_t >= .15f) *time = fmaxf(0, boss->state_t - .25f);
        *loop = boss->state_t >= .15f;
        break;
    case BS07_KICK_BACK: *clip = "Bs07_SwopeBack"; break;
    case BS07_RECOVER: {
        const int state = boss->brandish_recover_state;
        const int returning = boss->state_t >= boss->brandish_return_t;
        *clip = state == BS07_CUT ? (returning ? "Bs07_RollCutReturn" : "Bs07_RollCutEND") :
                state == BS07_SLIDE ? (returning ? "Bs07_SlidingReturn" : "Bs07_SlidingLanding") :
                state == BS07_KICK ? (returning ? "Bs07_SwopeReturn" : "Bs07_SwopeLanding") :
                state == BS07_AERIAL_CUT || state == BS07_FALL_CUT ?
                    (returning ? "Bs07_AirRollCutReturn" : "Bs07_AirRollCutLanding") : "Bs07_JampLanding";
        if (returning) *time -= boss->brandish_return_t;
        break;
    }
    case BS07_RESORPTION:
        *clip = boss->brandish_damage_back ? (boss->state_t < .3f ? "Bs07_DamageBack" : "Bs07_DamageBackReturn") :
                                            (boss->state_t < .3f ? "Bs07_DamageFront" : "Bs07_DamageFrontReturn");
        if (boss->state_t >= .3f) *time -= .3f;
        break;
    case BS07_SPECIAL_HERALD:
        *clip = boss->state_t < .933333f ? "Bs07_SPAttackHerald" :
                boss->state_t < .983333f ? "Bs07_Stay" : "Bs07_JampHerald";
        if (boss->state_t >= .983333f) *time -= .983333f;
        break;
    case BS07_SPECIAL_JUMP: *clip = "Bs07_JampUp"; break;
    case BS07_SPECIAL_END: *clip = "Bs07_JampDown"; break;
    case BS07_SPECIAL: *clip = "Bs07_SPAttackLoop"; break;
    case BS07_REPAIR_HERALD: *clip = "Bs07_RebornHerald"; break;
    case BS07_REPAIR: *clip = "Bs07_Reborn"; break;
    case BS07_REPAIR_RETURN: *clip = "Bs07_RebornReturn"; break;
    case BS07_RUNAWAY_HERALD: *clip = "Bs07_RecklessHerald"; break;
    case BS07_RUNAWAY_UP: *clip = "Bs07_Reckless"; *loop = 1; break;
    case BS07_RUNAWAY_RETURN: *clip = "Bs07_RecklessReturn"; break;
    case BS05_WEAK: *clip = "Bs07_CollapseStay"; *loop = 1; break;
    case BS05_DYING: *clip = "Bs07_CollapseStart"; break;
    case BS07_DEFEATED:
        *clip = boss->state_t < 1.1f ? "Bs07_DamageBack" : "Bs07_CollapseStart";
        if (boss->state_t >= 1.1f) *time -= 1.1f;
        break;
    case BS05_DEAD: *clip = "Bs07_CollapseStay"; *loop = 1; break;
    default: *clip = "Bs07_Stay"; *loop = 1; break;
    }
    const float yaw = boss->facing > 0 ? 0 : 3.14159265f;
    const float cosine = cosf(yaw), sine = sinf(yaw);
    const float pitch = boss->state == BS07_SPECIAL || (boss->state == BS05_INTRO && boss->d7.appearing == 1) ?
        atan2f(boss->d7.special_to[1] - boss->d7.special_from[1],
               fabsf(boss->d7.special_to[0] - boss->d7.special_from[0])) : 0;
    const float pitch_cosine = cosf(pitch), pitch_sine = sinf(pitch);
    const float transform[12] = {cosine, sine, 0, -sine * pitch_cosine, cosine * pitch_cosine, pitch_sine,
                                  sine * pitch_sine, -cosine * pitch_sine, pitch_cosine,
                                boss->state == BS07_SPECIAL || (boss->state == BS05_INTRO && boss->d7.appearing == 1) ? -300 : boss->plane_x,
                                boss->y, boss->z};
    memcpy(model, transform, sizeof(transform));
    return 1;
}

/* MN9Pawn.FaceRotation turns the actor and sets CurrentYawLR; Bs07_AnimTree's AnimNodeMirror plays every clip mirrored
   while facing left (character_mirror on the pose drawn with bs07_pose's model). */
static inline int bs07_pose_mirrored(const BossBs05 *boss) { return boss->state != BS05_IDLE && boss->facing < 0; }

/* ChangeEyePattern: BattlePose.BeginState 5 (the card), BossReadyBattle.BeginState 0. */
static inline int bs07_eye_pattern(const BossBs05 *boss) {
    return boss->state == BS05_INTRO && boss->d7.appearing >= 5 && boss->intro_t >= 0 && !boss->d7.card_skipped ? 5 : 0;
}

static inline void bs07_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer) {
    const int effects_state = bs07_sliding(boss) ? BS07_SLIDE : boss->state;
    if (boss->effects_state != effects_state) {
        fx_kill(world, boss->charge_fx);
        boss->charge_fx = -1;
        if (mixer) {
            if (boss->d7.cut_cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + boss->d7.cut_cue);
            boss->d7.cut_cue = -1;
            const char *sound = boss->state == BS07_CUT ? "bs07_cut" : bs07_sliding(boss) ? "bs07_slide" :
                                boss->state == BS07_JUMP ? "bs07_jump" : boss->state == BS07_FALL_CUT ? "bs07_fall" :
                                boss->state == BS07_KICK ? "bs07_kick" : boss->state == BS07_AERIAL_CUT ? "bs07_cut" :
                                boss->state == BS07_RUNAWAY_UP ? "bs07_aura" : boss->state == BS07_REPAIR ? "bs07_repair" :

                                boss->state == BS07_RECOVER ?
                                    (boss->brandish_recover_state == BS07_CUT ? "bs07_cut_end" : "bs07_land") : NULL;
            if (sound) {
                const int cue = audio_find_cue(mixer->cue_bank, sound);
                audio_play_bank_cue(mixer, cue, 1);
                if (boss->state == BS07_CUT || boss->state == BS07_AERIAL_CUT) boss->d7.cut_cue = cue;
            }
            if (boss->state == BS07_RECOVER && (boss->brandish_recover_state == BS07_AERIAL_CUT ||
                                                boss->brandish_recover_state == BS07_FALL_CUT))
                audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs07_cut_end"), 1);
            if (boss->d7.landing_hit)
                audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs07_slash_land"), 1);
            int voice = boss->state == BS07_JUMP ? 1 + (int)(bs05_rand(boss) & 1u) :
                        boss->state == BS07_CUT ? (boss->runaway ? 4 : 3) :
                        bs07_sliding(boss) ? 5 : boss->state == BS07_AERIAL_CUT ? 6 :
                        boss->state == BS07_FALL_CUT ? 7 : boss->state == BS07_KICK ? 8 :
                        boss->state == BS07_SPECIAL_HERALD ? 9 :
                        boss->state == BS07_SPECIAL ? 10 + (int)(bs05_rand(boss) & 1u) :
                        boss->state == BS07_RUNAWAY_HERALD && !boss->d7.special_setup ? 12 + (int)(bs05_rand(boss) & 1u) :
                        boss->state == BS07_RESORPTION ? (boss->d7.sword_break ? 14 : 16 + (int)(bs05_rand(boss) & 1u)) :
                        boss->state == BS07_REPAIR_HERALD && !boss->d7.special_setup ? 15 : 0;
            if (boss->state == BS07_AERIAL_CUT && boss->runaway && !boss->sword_broken) voice = 0;
            if (voice && !boss->d7.msg_open) {
                char name[32];
                snprintf(name, sizeof(name), "brand_%d", voice);
                if (boss->d7.voice_cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + boss->d7.voice_cue);
                boss->d7.voice_cue = audio_find_cue(mixer->cue_bank, name);
                audio_play_bank_cue(mixer, boss->d7.voice_cue, 1);
            }
        }
        boss->effects_state = effects_state;
    }
    bs05_effects(boss, world, mixer);
    const float origin[3] = {boss->state == BS07_SPECIAL ? -300 : boss->plane_x, boss->y, boss->z};
    if (boss->runaway && bs05_active(boss) && boss->state != BS05_DYING) {
        /* RunawayComponent is a plain actor component: it sits at Location, the cylinder's centre */
        const float centre[3] = {origin[0], origin[1], origin[2] + BS07_HEIGHT * .5f};
        if (!fx_alive(world, boss->d7.aura_fx))
            boss->d7.aura_fx = fx_spawn(world, effects_find(world->lib, "bs07_aura"), centre);
        fx_move(world, boss->d7.aura_fx, centre);
    } else {
        fx_kill(world, boss->d7.aura_fx);
        boss->d7.aura_fx = -1;
    }
    const char *bursts[4] = {"bs07_sword_hit", "bs07_sword_break", "bs07_sword_repair", "bs07_shock"};
    int *events[4] = {&boss->d7.sword_hit, &boss->d7.sword_break, &boss->d7.sword_repair, &boss->d7.landing_hit};
    for (int index = 0; index < 4; index++) {
        if (*events[index]) {
            const int effect = fx_spawn_impact(world, effects_find(world->lib, bursts[index]), origin);
            fx_set_rotation(world, effect, 0, boss->facing > 0 ? 0 : 3.14159265f);
            *events[index] = 0;
        }
    }
    /* ProcessShield: eff_Reflection at the hit and MN9_SE_reflect_Cue from Brandish */
    for (int index = 0; index < boss->d7.reflect_count; index++) {
        const float at[3] = {boss->plane_x, boss->d7.reflect_pos[index][0], boss->d7.reflect_pos[index][1]};
        fx_spawn_impact(world, effects_find(world->lib, "shield_reflect"), at);
        if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "shield_reflect"), 1);
    }
    boss->d7.reflect_count = 0;
    if (mixer && boss->d7.posture_cue)
        audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs07_posture"), 1);
    boss->d7.posture_cue = 0;
    if (mixer && boss->d7.special_cues) {
        const int cue = audio_find_cue(mixer->cue_bank, "bs07_special");
        for (int i = 0; i < boss->d7.special_cues; i++) audio_play_bank_cue(mixer, cue, 1);
    }
    boss->d7.special_cues = 0;
    for (int index = 0; index < 7; index++) {
        Bs07Slash *slash = &boss->d7.slashes[index];
        if (boss->state != BS07_SPECIAL && boss->state != BS07_SPECIAL_END &&
            !(boss->state == BS05_INTRO && boss->d7.appearing && boss->d7.appearing < 4)) {
            if (!(slash->fx_events & BS07_SLASH_COMBAT)) {
                fx_kill(world, slash->warning_fx);
                fx_kill(world, slash->slash_fx);
            }
            slash->warning_fx = slash->slash_fx = -1;
            slash->state = 0;
            slash->fx_events = 0;
            continue;
        }
        const float from[3] = {boss->plane_x, slash->from[0], slash->from[1]};
        if (slash->fx_events & BS07_SLASH_COMBAT) {
            /* Spawn the authored particles with local Z pointing down the cut, without scaling the emitter. */
            const float roll = atan2f(slash->to[0] - slash->from[0], slash->to[1] - slash->from[1]);
            if (!(slash->fx_events & BS07_SLASH_OMEN_PLAYED)) {
                slash->fx_events |= BS07_SLASH_OMEN_PLAYED;
                slash->warning_fx = fx_spawn(world, effects_find(world->lib, "bs07_cut_omen"), from);
                fx_set_roll(world, slash->warning_fx, roll);
                if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs07_special_sign"), 1);
            }
            if (slash->state >= 2 && !(slash->fx_events & BS07_SLASH_CUT_PLAYED)) {
                slash->fx_events |= BS07_SLASH_CUT_PLAYED;
                slash->slash_fx = fx_spawn_impact(world, effects_find(world->lib, "bs07_cut_line"), from);
                fx_set_roll(world, slash->slash_fx, roll);
            }
            continue;
        }
        const float to[3] = {boss->plane_x, slash->to[0], slash->to[1]};
        if (slash->state == 1 || (slash->state == 2 && slash->t < 0)) {
            if (!fx_alive(world, slash->warning_fx)) {
                slash->warning_fx = fx_spawn(world, effects_find(world->lib, "bs07_cut_omen"), from);
                if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs07_special_sign"), 1);
            }
            fx_set_beam_z(world, slash->warning_fx, from, to, 7000);
        } else if (slash->state >= 2) {
            fx_kill(world, slash->warning_fx);
            slash->warning_fx = -1;
            if (slash->slash_fx == -1) {
                slash->slash_fx = fx_spawn_impact(world, effects_find(world->lib, "bs07_cut_line"), from);
                fx_set_beam_z(world, slash->slash_fx, from, to, 7000);
                if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs07_special"), 1);
            }
            if (slash->state == 3) fx_deactivate(world, slash->slash_fx);
        }
    }
    const char *effect = boss->state == BS07_CUT ? "bs07_whirl" :
                         bs07_sliding(boss) ? "bs07_slide" :
                         boss->state == BS07_AERIAL_CUT ? "bs07_whirl_air" :
                         boss->state == BS07_FALL_CUT ? "bs07_fall" :
                         boss->state == BS07_KICK ? "bs07_kick" : NULL;
    if (effect) {
        if (!fx_alive(world, boss->charge_fx))
            boss->charge_fx = fx_spawn(world, effects_find(world->lib, effect), origin);
        fx_move(world, boss->charge_fx, origin);
        fx_set_rotation(world, boss->charge_fx, 0, boss->facing > 0 ? 0 : 3.14159265f);
    }
}

#endif