#ifndef MN9_BOSS_BS02_H
#define MN9_BOSS_BS02_H
/* Cryosphere (MN9Bs02Pawn, Bs02_Battle), the Water Works boss in Map05_WWB13's arena (MN9HostPlayerTrigger_1 starts
   it, Note_0 is its spawn). The arena attack states follow BS02StateNameTbl:
   - StateStay.GetNextStateNo: IceHammer once Beck froze (bGotoIceHammer), ShotBullet after a freezing
     (bGotoShotBullet), else FreezeBreath at or below half Health (IsHealthAndLessHalf), WaterHover otherwise;
   - WaterHover: rides its water jet up (WaterHoverAccelerationV 600 to WaterHoverMaxHeight 684) following Beck
     (WaterHoverAccelerationH 500, WaterHoverSpeedH 900) for WaitWaterHoverTime 4 s, then
     StateFreezeBreathAttackOmen dashes at him, then StateFreezing makes a non-damaging stream and a column
     of MaxCreateIceBlock (6) Gm17 ice blocks (IceBlockHeight 96) it lands on; breaking the column drops it
     (IsFloorFalling), from above PratHeight (384) into the pratfall (WaitHipLandTime). Hover, breath and the
     hammer's landing crush the column again (DestroyIceBlocks);
   - FreezeBreath: up to FreezeBreathMaxHeight 438, StateFreezeBreathShake sweeps the arena (FreezeBreathSpeedH 500,
     pausing the barrage on turns), then rises back to hover height for the attack omen and freezing;
   - ShotBullet: Normal phase tables of Stay and Bound shells fired from the active arm nozzle;
   - IceHammer: shielded herald and shell spawn, a jump to Beck's sampled location, a suspended stamp and fall,
     then a return jump toward the field centre. PlayerFrozen cancels the current attack into Stay or Fall.
   - Weaken is independent of the attack state: damage fills a recoverable pool; a dash banks what remains
     and triggers the front/back damage reaction. A standing ice block prevents hit-back, not resorption. */
#include "boss_bs05.h"

#define BS02_HEALTH 360         /* Bs02 Health 360 */
#define BS02_WEAKEN 120         /* WeakenThreshold */
#define BS02_HEAL 20            /* Bs02_Battle overrides the class's HealWeakenValue of 24 */
#define BS02_HEAL_FIRST 3.0f    /* HealWeakenDamageFirstTime; subsequent ticks are one second apart */
#define BS02_DAMAGE_WAIT .4f    /* WaitDamagingTime */
#define BS02_HIT_BACK_H 1000.0f /* DamageHitBackSpeedMax */
#define BS02_HIT_BACK_V 750.0f  /* DamageHitBackSpeedV */
#define BS02_HIT_BACK_ACCEL 2048.0f /* inherited Pawn.AccelRate */
#define BS02_ARENA_Y0 54912.0f     /* the boss door MN9Gm38Pawn_0 (y 54848) .. the far wall */
#define BS02_ARENA_Y1 56640.0f
#define BS02_SPAWN_Y 56335.6f      /* Note_0 */
#define BS02_SPAWN_Z -3270.9f
#define BS02_HEIGHT 108.0f         /* cylinder 36 x 54 */
#define BS02_RADIUS 36.0f
#define BS02_PERCH_X 168.0f       /* BossIdling.BeginState, ahead of the gameplay plane */
#define BS02_PERCH_Y 56503.0f
#define BS02_PERCH_Z (-2692.0f - BS02_HEIGHT * .5f) /* pawn centre to feet */
/* Fit the held Appearance2 pose to CameraActor_3 in the retail card. This is the intro landing,
   not Note_0: SetBossReady only moves her to that note after the fade. */
#define BS02_INTRO_LAND_X (-21.0f)
#define BS02_INTRO_LAND_Y 56334.0f
#define BS02_INTRO_LAND_Z_OFFSET (-7.0f)  /* Relative to the exported 2D floor. */
#define BS02_APPEAR_JUMP_Z 500.0f /* StartJump copies JumpHeight to Velocity.Z */
#define BS02_APPEAR_SPEED 300.0f
#define BS02_APPEAR_START 200.0f
#define BS02_APPEAR_ACCEL 1300.0f
#define BS02_APPEAR_POLL .0625f  /* Map05_WWB13: poll BossNotifyState, then Delay_5 (1 s) */
#define BS02_HOVER_HEIGHT 684.0f   /* WaterHoverMaxHeight */
#define BS02_HOVER_ACCEL_V 600.0f
#define BS02_HOVER_ACCEL_H 500.0f
#define BS02_HOVER_SPEED 900.0f
#define BS02_HOVER_TIME 4.0f       /* WaitWaterHoverTime */
#define BS02_BREATH_HEIGHT 438.0f  /* FreezeBreathMaxHeight */
#define BS02_BREATH_SPEED 500.0f   /* FreezeBreathSpeedH */
#define BS02_BREATH_TIME 7.0f      /* WaitFreezeBreathShakeTime */
#define BS02_BREATH_INTERVAL .035f /* FreezeBreathShotInterval */
#define BS02_BREATH_TURN .1f
#define BS02_BREATH_WALL 200.0f
#define BS02_REACH 30.0f           /* ReachPlayerRadius */
#define BS02_DASH_MARGIN 100.0f    /* FreezeBreathTurnMargin and AddWaitPlayerDist */
#define BS02_DASH_START .1f        /* WaitFreezeBreathStartAttackOmenTime */
#define BS02_DASH_COMPLETE .1f     /* WaitFreezeBreathAttackOmenCompleteTime */
#define BS02_DASH_SHORT .75f
#define BS02_DASH_LONG 1.2f
#define BS02_DASH_NEAR .2f
#define BS02_DASH_SPEED 1300.0f    /* FreezeBreathAttackOmenSpeedH, set at launch */
#define BS02_DASH_FOLLOW_SPEED 1000.0f /* WaterHoverAttackOmenSpeedH, applied by Tick */
#define BS02_TURN_ACCEL 2000.0f
#define BS02_STREAM_START .05f    /* WaitFreezingChangeMotionTime */
#define BS02_COLUMN_TIME .15f     /* plus WaitFreezingCreateIceBlockTime */
#define BS02_FREEZING_TIME .65f   /* plus WaitFreezingTime */
#define BS02_SHOT_SPEED 750.0f     /* FrozenShotSpeedH */
#define BS02_SHOT_WAIT 0.7f        /* WaitFrozenShotReturnTime */
#define BS02_HAMMER_OMEN 1.0f      /* WaitIceHammerOmenTime[0] */
#define BS02_HAMMER_COMPLETE .7f   /* WaitIceHammerCompleteTime */
#define BS02_HAMMER_OMEN_END .5f   /* WaitIceHammerOmenEndTime[0] */
#define BS02_HAMMER_HEIGHT 250.0f  /* IceHammerMaxJumpHeight */
#define BS02_HAMMER_TRAVEL (4.0f / 7.0f) /* IceHammerJumpTimeH / horizontal speed factor */
#define BS02_HAMMER_STAMP_WAIT .2f  /* StateIceHammerStamp: hang before applying 3x gravity */
#define BS02_HAMMER_LAND_WAIT .2f
#define BS02_HAMMER_RETURN_WAIT .2f
#define BS02_HAMMER_RETURN_TRAVEL (2.0f / 1.85f) /* IceHammerReturnTimeH / horizontal speed factor */
#define BS02_HIP_WAIT 2.0f         /* WaitHipLandTime */
#define BS02_ICE_BLOCKS GM17_ICE_BLOCKS  /* MaxCreateIceBlock */
#define BS02_ICE_HEIGHT GM17_ICE_SPACING /* IceBlockHeight */
#define BS02_PRAT_HEIGHT 384.0f    /* PratHeight */

enum { BS02_HOVER_HERALD = 200, BS02_HOVER, BS02_DASH, BS02_FREEZING, BS02_FREEZE_RETURN, BS02_LAND, BS02_HIP_LAND,
       BS02_BREATH_HERALD, BS02_BREATH_UP, BS02_BREATH, BS02_SHOT_HERALD, BS02_SHOT, BS02_SHOT_RETURN,
       BS02_HAMMER_HERALD, BS02_HAMMER_JUMP, BS02_HAMMER_STAMP, BS02_HAMMER_LAND, BS02_HAMMER_RETURN, BS02_FALL,
       BS02_BREATH_OMEN, BS02_BREATH_TURNING, BS02_DASH_UP, BS02_RESORPTION };

enum { BS02_INTRO_NONE, BS02_INTRO_SIT, BS02_INTRO_JUMP, BS02_INTRO_STAY, BS02_INTRO_POSE };

static inline int bs02_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]);
static inline int bs02_mirrored(const BossBs05 *boss);
static inline int bs02_column_stream(const BossBs05 *boss);

static inline int bs02_can_enter(const Player *player) {
    return player->y >= BS02_ARENA_Y0 + 34 && player->y <= BS02_ARENA_Y1 - 34;
}

static inline void bs02_init_stage(BossBs05 *boss, const CollisionGrid *grid, const Level *level,
                                   const AudioBank *bank) {
    float floor = collide_down(grid, level, BS02_SPAWN_Y, BS02_SPAWN_Z + 200.0f, BS02_SPAWN_Z - 400.0f);
    if (!COLLIDE_HIT_GROUND(floor)) floor = -3328.0f;
    float ceiling = collide_up(grid, level, BS02_SPAWN_Y, floor + BS02_HEIGHT + 100.0f, floor + 3000.0f);
    if (!COLLIDE_HIT_CEILING(ceiling)) ceiling = floor + 783.0f;
    const float arena[4] = {BS02_ARENA_Y0, floor, BS02_ARENA_Y1, ceiling};
    bs05_init(boss, level->plane_x, arena, BS02_SPAWN_Y, bank);
    boss->set = 0;  /* bGotoIceHammer (bit 0), bGotoShotBullet (bit 1) */
    boss->level = level;
    boss->d2.jet_omen_fx = boss->d2.jet_fx = boss->d2.freezing_fx = -1;
    boss->d2.hammer_omen_fx = boss->d2.hammer_fx = -1;
    boss->d2.intro_step = BS02_INTRO_SIT;
    boss->card_t = .12f;  /* existing card lead-in when the dialogue scene isn't played */
    for (int k = 0; k < BS02_ICE_BLOCKS; k++) boss->ice[k] = -1;
}

static inline void bs02_intro_place(BossBs05 *boss, float x, float y, float z) {
    boss->d2.intro_x = x;
    boss->y = y;
    boss->z = z;
    boss->vy = boss->vz = 0;
}

static inline float bs02_intro_land_z(const BossBs05 *boss) { return boss->arena[1] + BS02_INTRO_LAND_Z_OFFSET; }

static inline void bs02_intro_land(BossBs05 *boss) {
    bs02_intro_place(boss, BS02_INTRO_LAND_X, BS02_INTRO_LAND_Y, bs02_intro_land_z(boss));
}

static inline float bs02_intro_accel_time(float t) {
    return fminf(t, (BS02_APPEAR_SPEED - BS02_APPEAR_START) / BS02_APPEAR_ACCEL);
}

static inline float bs02_intro_travel(float t) {
    const float a = bs02_intro_accel_time(t);
    return (BS02_APPEAR_START + .5f * BS02_APPEAR_ACCEL * a) * a + BS02_APPEAR_SPEED * (t - a);
}

static inline void bs02_intro_jump(BossBs05 *boss) {
    bs02_intro_place(boss, BS02_PERCH_X, BS02_PERCH_Y, BS02_PERCH_Z);
    boss->d2.intro_step = BS02_INTRO_JUMP;
    boss->d2.intro_air_time = (BS02_APPEAR_JUMP_Z + sqrtf(BS02_APPEAR_JUMP_Z * BS02_APPEAR_JUMP_Z +
        2 * BS05_GRAVITY * fmaxf(0, BS02_PERCH_Z - bs02_intro_land_z(boss)))) / BS05_GRAVITY;
    boss->state_t = 0;
    boss->vy = (BS02_INTRO_LAND_Y - BS02_PERCH_Y) * BS02_APPEAR_START / bs02_intro_travel(boss->d2.intro_air_time);
    boss->vz = BS02_APPEAR_JUMP_Z;
}

static inline void bs02_intro_jump_update(BossBs05 *boss, AudioMixer *mixer) {
    const float t = fminf(boss->state_t, boss->d2.intro_air_time);
    const float travel = bs02_intro_travel(boss->d2.intro_air_time);
    const float u = bs02_intro_travel(t) / travel;
    const float dy = BS02_INTRO_LAND_Y - BS02_PERCH_Y;
    boss->d2.intro_x = BS02_PERCH_X + (BS02_INTRO_LAND_X - BS02_PERCH_X) * u;
    boss->y = BS02_PERCH_Y + dy * u;
    boss->vy = dy * (BS02_APPEAR_START + BS02_APPEAR_ACCEL * bs02_intro_accel_time(t)) / travel;
    boss->z = BS02_PERCH_Z + (BS02_APPEAR_JUMP_Z - .5f * BS05_GRAVITY * t) * t;
    boss->vz = BS02_APPEAR_JUMP_Z - BS05_GRAVITY * t;
    if (t >= boss->d2.intro_air_time) {
        bs02_intro_land(boss);
        boss->d2.intro_step = BS02_INTRO_STAY;
        boss->state_t -= t;
        if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs02_land"), 1);
    }
}

static inline float bs02_limit(const BossBs05 *boss, float y) {
    return fmaxf(boss->arena[0] + 100, fminf(boss->arena[2] - 100, y));
}

static inline float bs02_top(const BossBs05 *boss, float height) {
    return fminf(boss->arena[1] + height, boss->arena[3] - BS02_HEIGHT - 20.0f);
}

static inline int bs02_ice_alive(const BossBs05 *boss, int k) {
    const int i = boss->ice[k];
    return boss->crates && i >= 0 && i < boss->crates->count && boss->crates->c[i].alive;
}

/* DestroyIceBlocks: CrushBlock on every block still standing. */
static inline void bs02_destroy_ice(BossBs05 *boss) {
    for (int k = 0; k < BS02_ICE_BLOCKS; k++) {
        if (bs02_ice_alive(boss, k)) crates_break(boss->crates, boss->grid, boss->ice[k]);
        boss->ice[k] = -1;
    }
}

/* The arena column uses the same Gm17 ice blocks and EncroachingOn as the water pillar. */
static inline void bs02_create_ice(BossBs05 *boss, Player *player) {
    bs02_destroy_ice(boss);
    if (boss->crates && boss->grid)
        crates_spawn_ice_column_tracked(boss->crates, boss->grid, player, boss->plane_x, boss->y, boss->arena[1], boss->ice);
}

/* The floor under it: the arena's, or the top of the ice (or any crate) it stands over. */
static inline float bs02_floor(const BossBs05 *boss) {
    float floor = boss->arena[1];
    if (!boss->grid || !boss->level) return floor;
    for (int side = -1; side <= 1; side++) {
        const float g = collide_down(boss->grid, boss->level, boss->y + side * BS02_RADIUS * .8f, boss->z + 1.0f,
                                     boss->arena[1] - 8.0f);
        if (COLLIDE_HIT_GROUND(g)) floor = fmaxf(floor, g);
    }
    return floor;
}

/* Gravity onto bs02_floor; returns 1 on landing. */
static inline int bs02_fall(BossBs05 *boss, float dt) {
    const float floor = bs02_floor(boss);
    boss->vz -= BS05_GRAVITY * dt;
    boss->z += boss->vz * dt;
    if (boss->z <= floor && boss->vz <= 0.0f) {
        boss->z = floor;
        boss->vz = boss->vy = 0.0f;
        return 1;
    }
    return 0;
}

static inline void bs02_box(const BossBs05 *boss, float box[4]) {
    box[0] = boss->y - BS02_RADIUS - 20.0f;
    box[1] = boss->z;
    box[2] = boss->y + BS02_RADIUS + 20.0f;
    box[3] = boss->z + BS02_HEIGHT + 30.0f;
}

static inline int bs02_hittable(const BossBs05 *boss) {
    return bs05_active(boss) && boss->state != BS05_DYING && boss->state != BS05_INTRO && boss->invincible <= 0;
}

/* MN9BossPawn.TakeDamage: follow-up damage still contacts the pawn, but cannot refill or refresh a weak pool.
   Bs02 inherits CanGotoStateWeaken with bCanGotoStateWeaken false. StartWeaken does not switch its attack state. */
static inline int bs02_damage(BossBs05 *boss, int health, int damage) {
    if (damage <= 0 || health <= 0 || boss->d2.weak || !bs02_hittable(boss)) return 0;
    const int limit = health < BS02_WEAKEN ? health : BS02_WEAKEN;
    boss->weaken = fminf(limit, boss->weaken + damage);
    if (boss->weaken >= limit) {
        boss->d2.weak = 1;
        boss->weak_t = 0;
        boss->d2.heal_t = BS02_HEAL_FIRST;
    } else boss->flash = .08f;
    return 1;
}

static inline void bs02_heal(BossBs05 *boss, float dt) {
    if (!boss->d2.weak) return;
    boss->weak_t += dt;
    boss->d2.heal_t -= dt;
    while (boss->d2.heal_t <= 1e-5f) {
        boss->weaken = fmaxf(0, boss->weaken - BS02_HEAL);
        if (boss->weaken <= 0) {
            boss->d2.weak = 0;
            boss->d2.heal_t = 0;
            break;
        }
        boss->d2.heal_t += 1.0f;
    }
}

static inline int bs02_shielded(const BossBs05 *boss) {
    return boss->state >= BS02_HAMMER_HERALD && boss->state <= BS02_HAMMER_RETURN;
}

/* First overlap of a moving point with a box, expanded by the moving hit volume's extent. */
static inline int bs02_sweep_box(const float box[4], const float from[2], const float to[2], float extent, float *enter) {
    float leave = 1;
    *enter = 0;
    for (int axis = 0; axis < 2; axis++) {
        const float lo = box[axis] - extent, hi = box[axis + 2] + extent;
        const float delta = to[axis] - from[axis];
        if (fabsf(delta) < .001f) {
            if (from[axis] < lo || from[axis] > hi) return 0;
        } else {
            const float a = (lo - from[axis]) / delta, b = (hi - from[axis]) / delta;
            *enter = fmaxf(*enter, fminf(a, b));
            leave = fminf(leave, fmaxf(a, b));
            if (*enter > leave) return 0;
        }
    }
    return 1;
}

static inline void bs02_shots(BossBs05 *boss, Player *player, int health) {
    if (!bs05_active(boss) || boss->state == BS05_DYING || boss->state == BS05_INTRO) return;
    float box[4];
    bs02_box(boss, box);
    const int shield = bs02_shielded(boss);
    if (!shield && !boss->d2.weak && bs02_hittable(boss)) player_add_ray_boss_target(player, PLAYER_TARGET_BOSS, box);
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &player->shots[index];
        if (!player_shot_can_contact(shot)) { boss->shot_hits &= ~(UINT64_C(1) << index); continue; }
        if (shot->refracted) continue;
        /* The released propeller and the projectile blasts do not carry the held weapon's zone attack. */
        if (shield) {
            float enter;
            const float from[] = {shot->previous_y, shot->previous_z}, to[] = {shot->pos[1], shot->pos[2]};
            if (!shot->swept || !player_shot_before_wall(shot, box) || !bs02_sweep_box(box, from, to, 0, &enter)) continue;
            shot->pos[1] = from[0] + (to[0] - from[0]) * enter;
            shot->pos[2] = from[1] + (to[1] - from[1]) * enter;
            if (player_shot_shield(player, index, boss->y)) {
                if (boss->d2.reflect_count < 4) {
                    float *at = boss->d2.reflect_pos[boss->d2.reflect_count++];
                    at[0] = boss->plane_x;
                    at[1] = shot->pos[1];
                    at[2] = shot->pos[2];
                }
            } else {
                shot->pos[1] = to[0];
                shot->pos[2] = to[1];
            }
            continue;
        }
        if (shot->kind != SHOT_BUSTER) {
            const int damage = player_shot_boss(player, index, box, 20.0f);
            bs02_damage(boss, health, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS02, player, shot)));
            continue;
        }
        if (!shot->swept || (boss->shot_hits >> index & 1u) || !player_shot_before_wall(shot, box)) continue;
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
        bs02_damage(boss, health, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS02, player, shot)));
    }
}

static inline void bs02_melee(BossBs05 *boss, Player *player, int health) {
    float attack[4], body[4];
    if (player->attack.boss_hit || !player_attack_box(player, attack) || !bs02_hittable(boss)) return;
    bs02_box(boss, body);
    if (attack[0] > body[2] || attack[2] < body[0] || attack[1] > body[3] || attack[3] < body[1]) return;
    player->attack.boss_hit = 1;
    /* ProcessShield ignores bZoneHit. The original Pyrogen blast is a shell, not a zone hit. */
    const int zone = player_attack_zone(player) && (player->character == PLAYER_RAY || player->weapon != PLAYER_WEAPON_PYRO);
    if (bs02_shielded(boss) && !zone) {
        player_tackle_bump(player);
        return;
    }
    const int damage = boss_scaled_damage(player_attack_damage(player), boss_attack_rate(&BOSS_RATES_BS02, player));
    bs02_damage(boss, health, damage);
    if (damage) player_boss_attack_struck(player, PLAYER_TARGET_BOSS, body);
    if (damage && !boss->d2.weak) player_ray_tackle_bump(player);
}

/* InitShotTableBase/Advance at Normal, difficulty index 0. 0 = Stay, 1 = Bound. */
typedef struct { int count; unsigned bound; } Bs02Volley;
static inline Bs02Volley bs02_volley(const BossBs05 *boss) {
    static const Bs02Volley base[] = {{3, 0}, {3, 0}, {3, 1u << 1}};
    static const Bs02Volley advance[] = {{4, 0x04}, {4, 0x0a}, {4, 0x03}, {4, 0x0f}};
    const int row = boss->d2.volley_order[boss->d2.volley_no];
    return boss->d2.volley_phase == 2 ? advance[row] : base[row];
}

/* CreateShotTable draws each row once, without replacement, per shuffle. */
static inline void bs02_shuffle_volleys(BossBs05 *boss, int phase) {
    const int count = phase == 2 ? 4 : 3;
    int rows[] = {0, 1, 2, 3};
    for (int k = 0; k < count; k++) {
        const int row = (int)(bs05_rand(boss) % (unsigned)(count - k));
        boss->d2.volley_order[k] = rows[row];
        memmove(rows + row, rows + row + 1, (size_t)(count - k - row - 1) * sizeof(rows[0]));
    }
    boss->d2.volley_phase = phase;
    boss->d2.volley_no = 0;
}

static inline void bs02_finish_volley(BossBs05 *boss) {
    boss->set &= ~2;
    boss->action = 0;
    if (++boss->d2.volley_no >= (boss->d2.volley_phase == 2 ? 4 : 3))
        bs02_shuffle_volleys(boss, boss->d2.volley_phase);
}

static inline float bs02_clip_time(const BossBs05 *boss, const char *name, float fallback) {
    const Character *c = boss->d2.model;
    const float length = c ? character_clip_length(c, character_clip(c, name)) : 0.0f;
    return length > 0.0f ? length : fallback;
}

/* Sample the same mirrored pose as the renderer, even off camera or when facing flips this tick. */
static inline int bs02_skin_pose(const BossBs05 *boss, float skin[128][12], float model[12]) {
    const Character *c = boss->d2.model;
    const char *name;
    float time;
    int loop;
    if (!c || c->bone_count > 128 || !bs02_pose(boss, &name, &time, &loop, model)) return 0;
    const AnimLayer layer = {character_clip(c, name), time, loop};
    if (layer.clip < 0) return 0;
    character_pose(c, NULL, &layer, 1, NULL, 0, 0, skin);
    if (bs02_mirrored(boss)) character_mirror(c, skin);
    return 1;
}

static inline void bs02_nozzle(const BossBs05 *boss, float at[3], float aim[2]) {
    const int right = boss->facing > 0;
    const int breath = boss->state == BS02_BREATH || boss->state == BS02_BREATH_OMEN || bs02_column_stream(boss);
    at[0] = boss->plane_x;
    at[1] = boss->y + boss->facing * (breath ? 40.0f : 50.0f);
    at[2] = boss->z + (breath ? 20.0f : 70.0f);
    aim[0] = 0.0f;
    aim[1] = -1.0f;
    const Character *c = boss->d2.model;
    float skin[128][12], model[12];
    if (!bs02_skin_pose(boss, skin, model)) return;
    const char *socket = right ? "Fire_LEX" : "Fire_REX";
    if (!character_socket(c, socket, (const float (*)[12])skin, model, at)) return;
    if (!breath) {
        at[0] = boss->plane_x;  /* ShootBullet sets FireLocation.X = Location.X */
        return;
    }
    float tip[3], dy, dz;
    if (character_socket(c, right ? "Fire_LEX_Aim" : "Fire_REX_Aim", (const float (*)[12])skin, model, tip)) {
        dy = tip[1] - at[1];
        dz = tip[2] - at[2];
    } else {
        /* Older packs carry the socket origins but not the aim points. Fire_REX has a half-turn in yaw. */
        float basis[9];
        if (!character_socket_frame(c, socket, (const float (*)[12])skin, model, tip, basis)) return;
        dy = basis[1] * boss->facing;
        dz = basis[2] * boss->facing;
    }
    const float n = hypotf(dy, dz);
    if (n > .01f) { aim[0] = dy / n; aim[1] = dz / n; }
}

static inline void bs02_fire_volley(BossBs05 *boss, const Player *player, Enemies *enemies) {
    const Bs02Volley volley = bs02_volley(boss);
    const int bound = (volley.bound >> boss->action) & 1u;
    float at[3], aim[2];
    bs02_nozzle(boss, at, aim);
    const float distance = (player->y - at[1]) * boss->facing;
    const float speed = bound ? 500.0f : fmaxf(0, fminf(BS02_SHOT_SPEED, distance));
    enemies_fire_bs02(enemies, bound ? BULLET_FX_BS02_BOUND : BULLET_FX_BS02_STAY,
                      at, boss->facing * speed, 0, PLAYER_FREEZE_TIME, boss->arena);
    boss->action++;
}

static inline void bs02_fire_breath(BossBs05 *boss, Enemies *enemies, float dt) {
    boss->d2.breath_shot_time += dt;
    while (boss->d2.breath_shot_time >= BS02_BREATH_INTERVAL) {
        boss->d2.breath_shot_time -= BS02_BREATH_INTERVAL;
        float at[3], aim[2];
        bs02_nozzle(boss, at, aim);
        enemies_fire_bs02(enemies, BULLET_FX_BS02_BARRAGE, at, aim[0] * 2500.0f, aim[1] * 2500.0f,
                          PLAYER_FREEZE_TIME, boss->arena);
    }
}

static inline void bs02_shot_herald(BossBs05 *boss) {
    bs05_state(boss, BS02_SHOT_HERALD);
    /* Omen increments the one-based ShotTableCount again if it is odd and IsWeaken(). For the final odd
       slot of a three-entry row, SelectShotType reads past the array: default 0 (Stay). */
    boss->shots = boss->d2.weak && !(boss->action & 1);
}

static inline float bs02_hammer_omen_time(const BossBs05 *boss) {
    return BS02_HAMMER_OMEN * (boss->d2.hammer_weak ? 1.2f : 1.0f);
}

/* StateStay.GetNextStateNo */
static inline void bs02_begin_action(BossBs05 *boss, const Player *player, int health) {
    bs05_face(boss, player);
    boss->vy = boss->vz = 0;
    if (boss->set & 1) {
        if ((boss->set & 2) && boss->d2.volley_phase) bs02_finish_volley(boss);
        boss->set &= ~3;  /* StateIceHammerHerald clears both */
        boss->d2.hammer_damage = boss->d2.hammer_hit = boss->d2.hammer_advanced = 0;
        boss->d2.hammer_weak = boss->d2.weak;
        bs05_face(boss, player);
        bs05_state(boss, BS02_HAMMER_HERALD);
    } else if (boss->set & 2) {
        const int phase = health <= BS02_HEALTH / 2 ? 2 : 1;
        if (boss->d2.volley_phase != phase) {
            bs02_shuffle_volleys(boss, phase);
            boss->action = 0;
        }
        if (boss->action >= bs02_volley(boss).count) bs02_finish_volley(boss);
        if (boss->set & 2) bs02_shot_herald(boss);
        else bs05_state(boss, BS05_WAIT);
    } else if (health <= BS02_HEALTH / 2) {
        boss->ex_mode = 1;
        bs02_destroy_ice(boss);
        bs05_state(boss, BS02_BREATH_HERALD);
    } else {
        bs02_destroy_ice(boss);
        bs05_state(boss, BS02_HOVER_HERALD);
    }
}

static inline void bs02_cancel_attack_fx(BossBs05 *boss) {
    boss->d2.cancel_fx = 1;
    boss->d2.sweep_started = 0;
    boss->d2.breath_shot_time = boss->d2.sweep_left = 0;
}

/* PlayerFrozen dispatches on the current state. Already fired shells live independently of the attack. */
static inline void bs02_player_frozen(BossBs05 *boss) {
    if ((boss->set & 1) || bs02_shielded(boss) || boss->state == BS05_DYING ||
        boss->state == BS05_DEAD || boss->state == BS05_IDLE || boss->state == BS05_INTRO) return;
    boss->set |= 1;
    if (boss->state == BS02_FALL || boss->state == BS02_LAND || boss->state == BS02_HIP_LAND ||
        boss->state == BS02_RESORPTION) return;
    if (boss->state >= BS02_SHOT_HERALD && boss->state <= BS02_SHOT_RETURN) bs02_finish_volley(boss);
    /* StateCancel: stop the current motion and emitter schedules, then Stay if walking, Fall otherwise. */
    bs02_cancel_attack_fx(boss);
    boss->vy = boss->vz = 0;
    boss->jump_start[1] = boss->z;
    bs05_state(boss, boss->z <= bs02_floor(boss) + 2.0f ? BS05_WAIT : BS02_FALL);
}

static inline void bs02_hit_hammer(BossBs05 *boss, AudioMixer *mixer) {
    if (boss->d2.hammer_hit) return;
    boss->d2.hammer_hit = 1;
    bs02_destroy_ice(boss);
    const char *cue = (bs05_rand(boss) & 1u) ? "bs02_hammer_voice_a" : "bs02_hammer_voice_b";
    if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, cue), 1);
}

/* The Center-attached shell is live once spawned, not a floor-only shockwave. The player and hammer
   cylinders become rectangles on the gameplay plane. Sweep the shell against Beck during the jump/drop. */
static inline void bs02_hammer_contact(BossBs05 *boss, Player *p, AudioMixer *mixer, float old_y, float old_z) {
    Bs02Data *d = &boss->d2;
    if (!d->hammer_damage || d->hammer_hit || p->hidden || !player_vulnerable(p)) return;
    const float extent = d->hammer_advanced ? 150.0f : 100.0f;
    if (fabsf(p->plane_x - boss->plane_x) > extent + 32.0f) return;
    float box[4];
    player_box(p, box);
    const float center = boss->z + BS02_HEIGHT * .5f, old_center = old_z + BS02_HEIGHT * .5f;
    const float start[] = {old_y, old_center}, finish[] = {boss->y, center};
    float enter;
    if (!bs02_sweep_box(box, start, finish, extent, &enter)) return;
    bs02_hit_hammer(boss, mixer);
    player_hurt_combat_at(p, d->hammer_damage, old_y + (boss->y - old_y) * enter,
                         old_center + (center - old_center) * enter);
}

/* FollowPlayer only reverses once Beck is behind the movement direction by more than CheckDist. */
static inline void bs02_follow(BossBs05 *boss, const Player *player, float margin, float accel, float speed, float dt) {
    if ((player->y - boss->y) * boss->d2.move_dir < -margin) boss->d2.move_dir = -boss->d2.move_dir;
    const float turn = boss->vy * boss->d2.move_dir < 0.0f ? BS02_TURN_ACCEL : accel;
    boss->vy = fmaxf(-speed, fminf(speed, boss->vy + boss->d2.move_dir * turn * dt));
    const float next = boss->y + boss->vy * dt;
    boss->y = bs02_limit(boss, next);
    if (boss->y != next) boss->vy = 0.0f;
}

static inline void bs02_begin_dash(BossBs05 *boss, const Player *player) {
    bs05_face(boss, player);
    boss->d2.move_dir = boss->facing;
    boss->d2.dash_near = 0;
    boss->vy = boss->vz = 0;
    bs05_state(boss, BS02_DASH);
}

static inline void bs02_breath_move(BossBs05 *boss, float dt) {
    boss->vy = fmaxf(-BS02_BREATH_SPEED, fminf(BS02_BREATH_SPEED, boss->vy + boss->facing * 200.0f * dt));
    const float next = boss->y + boss->vy * dt;
    boss->y = bs02_limit(boss, next);
    if (boss->y != next) boss->vy = 0.0f;
}

static inline void bs02_begin_breath_turn(BossBs05 *boss) {
    boss->facing = -boss->facing;
    boss->d2.breath_shot_time = 0.0f;  /* stop the shot timer; restart fresh after the turn */
    bs05_state(boss, BS02_BREATH_TURNING);
}

/* StateFreezing.CreateFreezeBreath(false): visual stream only. */
static inline int bs02_column_stream(const BossBs05 *boss) {
    return boss->state == BS02_FREEZING && boss->state_t >= BS02_STREAM_START && boss->state_t < BS02_FREEZING_TIME;
}

static inline void bs02_rise(BossBs05 *boss, float height, float accel, float dt) {
    const float top = bs02_top(boss, height);
    boss->vz = fminf(boss->vz + accel * dt, 900.0f);
    boss->z = fminf(top, boss->z + boss->vz * dt);
    if (boss->z >= top) boss->vz = 0;
}

static inline const char *bs02_damage_clip(const BossBs05 *boss, int returning) {
    if (boss->d2.damage_back) return returning ? "Bs02_DamageBackReturn" : "Bs02_DamageBack";
    return returning ? "Bs02_DamageFrontReturn" : "Bs02_DamageFront";
}

static inline void bs02_resorption_step(BossBs05 *boss, AudioMixer *mixer, float dt) {
    if (!boss->d2.damage_landed) {
        const int dir = boss->d2.damage_back ? boss->facing : -boss->facing;
        boss->vy = dir * fminf(BS02_HIT_BACK_H, fabsf(boss->vy) + BS02_HIT_BACK_ACCEL * dt);
        boss->y = fmaxf(boss->arena[0] + BS02_RADIUS,
                        fminf(boss->arena[2] - BS02_RADIUS, boss->y + boss->vy * dt));
        const float ceiling = boss->arena[3] - BS02_HEIGHT;
        if (bs02_fall(boss, dt)) {
            boss->d2.damage_landed = 1;
            if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs02_land"), 1);
        } else if (boss->vz > 0 && boss->z > ceiling) {
            boss->z = ceiling;
            boss->vz = 0;
        }
    }
    if (boss->state_t >= BS02_DAMAGE_WAIT + bs02_clip_time(boss, bs02_damage_clip(boss, 1), .183333f)) {
        boss->vy = 0;
        boss->jump_start[1] = boss->z;
        bs05_state(boss, boss->d2.damage_landed ? BS05_WAIT : BS02_FALL);
    }
}

static inline void bs02_resorb(BossBs05 *boss, const Player *player, AudioMixer *mixer, int *health) {
    Bs02Data *d = &boss->d2;
    *health -= (int)boss->weaken;  /* Accumulated, individually rounded hits, less any heals. */
    boss->absorb_level = enemy_resorption_level(boss->weak_t);
    boss->absorb_pos[0] = boss->plane_x;
    boss->absorb_pos[1] = boss->y;
    boss->absorb_pos[2] = boss->z + 60;
    memcpy(boss->xel_pos, boss->absorb_pos, sizeof(boss->xel_pos));
    boss->xel_life = *health > 0 ? 3 : 0;
    boss->xel_speed = 0;
    boss->slow_delay = .01f;
    boss->weaken = 0;
    d->weak = 0;
    d->heal_t = 0;
    boss->flash = 0;
    if (*health > 0) {
        d->weaken_extent = 1.5f;  /* MN9BossPawn: no contact damage from the just-absorbed pawn. */
        boss->invincible = .1f;  /* inherited HitController.DamageInvincibleTime on resorption */
        if (boss->state == BS02_RESORPTION) return;  /* CanGotoStateResorption denies re-entry, not the absorb. */
    }
    if (boss->state >= BS02_SHOT_HERALD && boss->state <= BS02_SHOT_RETURN) bs02_finish_volley(boss);
    bs02_cancel_attack_fx(boss);
    d->hammer_damage = 0;
    boss->vy = boss->vz = 0;
    if (*health <= 0) {
        bs05_state(boss, BS05_DYING);
        return;
    }

    if ((boss->state >= BS02_BREATH_HERALD && boss->state <= BS02_BREATH) ||
        boss->state == BS02_BREATH_OMEN || boss->state == BS02_BREATH_TURNING || boss->state == BS02_DASH_UP)
        boss->bat.fine_play++;  /* NotifyResorption: bPlayingFreezeBreath */

    /* CheckCanHitBack counts live blocks anywhere in the column, not just the floor under her. */
    d->damage_landed = 0;
    for (int k = 0; k < BS02_ICE_BLOCKS; k++) d->damage_landed |= bs02_ice_alive(boss, k);
    if (!d->damage_landed) boss->vz = BS02_HIT_BACK_V;
    d->damage_back = player->vy * boss->facing > 0;
    bs05_state(boss, BS02_RESORPTION);
    if (mixer) {
        const char *cue = (bs05_rand(boss) & 1u) ? "bs02_resorption_a" : "bs02_resorption_b";
        audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, cue), 1);
    }
}

static inline int bs02_update(BossBs05 *boss, Player *player, Enemies *enemies, AudioMixer *mixer, int *health,
                              float dt) {
    boss->absorb_level = -1;
    boss->d2.hammer_shake = fmaxf(0, boss->d2.hammer_shake - dt);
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
    boss->invincible = fmaxf(0, boss->invincible - dt);
    if (boss->state != BS05_INTRO && boss->state != BS05_DYING) boss->fight_t += dt;
    boss->d2.weaken_extent = fmaxf(0, boss->d2.weaken_extent - dt);
    bs02_heal(boss, dt);
    bs02_shots(boss, player, *health);
    bs02_melee(boss, player, *health);
    /* Tick calls PlayerFrozen whenever CheckPlayerFrozen succeeds, not just on freeze entry. */
    if (player->frozen > 0.0f && !player->hidden) bs02_player_frozen(boss);
    /* IsFloorFalling: standing on its ice column when a block under it breaks */
    if ((boss->state == BS05_WAIT || boss->state == BS02_LAND || boss->state == BS02_SHOT_HERALD ||
         boss->state == BS02_SHOT || boss->state == BS02_SHOT_RETURN) &&
        boss->z > bs02_floor(boss) + 2.0f) {
        boss->jump_start[1] = boss->z;
        boss->vz = 0;
        /* A short fall can retry the rest of the volley; a pratfall ends it. */
        bs05_state(boss, BS02_FALL);
    }
    switch (boss->state) {
    case BS05_INTRO:
        if (boss->d2.intro_step == BS02_INTRO_JUMP) bs02_intro_jump_update(boss, mixer);
        if (!boss->hold) {
            if (boss->intro_t < 0) boss->intro_t = 0;
            boss->intro_t += dt;
            if (!boss->ray_player && boss->intro_t >= bs05_card_white(boss))
                bs02_intro_place(boss, 0, BS02_SPAWN_Y, boss->arena[1]);  /* SubSeq_SetBossReady teleports to Note_0 */
            if (boss->intro_t >= bs05_card_end(boss)) bs05_state(boss, BS05_WAIT);
        }
        break;
    case BS05_WAIT:  /* StateStay: WaitStayTime */
        if (boss->state_t >= .2f) bs02_begin_action(boss, player, *health);
        break;
    case BS02_HOVER_HERALD:
        if (boss->state_t >= .32f) {
            boss->d2.move_dir = boss->facing;
            boss->d2.hover_near_time = 0;
            bs05_state(boss, BS02_HOVER);
        }
        break;
    case BS02_HOVER:
        bs02_rise(boss, BS02_HOVER_HEIGHT, BS02_HOVER_ACCEL_V, dt);
        bs02_follow(boss, player, 0, BS02_HOVER_ACCEL_H, BS02_HOVER_SPEED, dt);
        if (boss->z >= bs02_top(boss, BS02_HOVER_HEIGHT) && fabsf(player->y - boss->y) < BS02_REACH)
            boss->d2.hover_near_time += dt;  /* StateWaterHoverUp: ForceGotoFreezeBreath timer */
        else boss->d2.hover_near_time = 0;
        if (boss->z >= bs02_top(boss, BS02_HOVER_HEIGHT) &&
            (boss->state_t >= BS02_HOVER_TIME || boss->d2.hover_near_time >= 1.0f)) bs02_begin_dash(boss, player);
        break;
    case BS02_BREATH_HERALD:
        if (boss->state_t >= .32f) {
            boss->d2.sweep_started = 0;
            boss->d2.breath_shot_time = boss->d2.breath_swing_time = 0;
            bs05_state(boss, BS02_BREATH_UP);
        }
        break;
    case BS02_BREATH_UP:
        bs02_rise(boss, BS02_BREATH_HEIGHT, 500.0f, dt);
        bs02_breath_move(boss, dt);
        if (boss->z >= bs02_top(boss, BS02_BREATH_HEIGHT)) {
            if ((player->y - boss->y) * boss->facing < 0.0f) bs02_begin_breath_turn(boss);
            else bs05_state(boss, BS02_BREATH_OMEN);
        }
        break;
    case BS02_BREATH_OMEN:
    case BS02_BREATH: {
        if (boss->state == BS02_BREATH && !boss->d2.sweep_started && boss->state_t >= .1f) {
            boss->d2.sweep_started = 1;
            boss->d2.sweep_left = BS02_BREATH_TIME;
        } else if (boss->d2.sweep_started) {
            boss->d2.breath_swing_time += dt;
            if ((boss->d2.sweep_left -= dt) <= 0.0f) {
                boss->d2.move_dir = boss->facing;
                bs05_state(boss, BS02_DASH_UP);
                break;
            }
        }
        const float wall = boss->arena[boss->facing > 0 ? 2 : 0];
        if ((wall - boss->y) * boss->facing <= BS02_BREATH_WALL) {
            bs02_begin_breath_turn(boss);
            break;
        }
        bs02_breath_move(boss, dt);
        const float shot_dt = boss->state == BS02_BREATH_OMEN ? fminf(dt, fmaxf(0, boss->state_t - .15f)) : dt;
        bs02_fire_breath(boss, enemies, shot_dt);
        if (boss->state == BS02_BREATH_OMEN && boss->state_t >= 1.15f) bs05_state(boss, BS02_BREATH);
        break;
    }
    case BS02_BREATH_TURNING:
        if (boss->d2.sweep_started) {
            boss->d2.sweep_left -= dt;
            boss->d2.breath_swing_time += dt;
        }
        /* Reverse acceleration, carrying momentum through the turn while the shot timer is stopped. */
        bs02_breath_move(boss, dt);
        if (boss->state_t >= BS02_BREATH_TURN) bs05_state(boss, BS02_BREATH);
        break;
    case BS02_DASH_UP:
        bs02_follow(boss, player, BS02_DASH_MARGIN, BS02_TURN_ACCEL, BS02_BREATH_SPEED, dt);
        if (boss->state_t >= BS02_DASH_START + .05f) bs02_rise(boss, BS02_HOVER_HEIGHT, 1000.0f, dt);
        if (boss->z >= bs02_top(boss, BS02_HOVER_HEIGHT)) bs02_begin_dash(boss, player);
        break;
    case BS02_DASH: {
        const float elapsed = boss->state_t - BS02_DASH_START;
        if (elapsed < 0.0f) break;
        const float step = fminf(elapsed, dt);
        bs02_follow(boss, player, BS02_DASH_MARGIN, BS02_TURN_ACCEL,
                    elapsed <= dt ? BS02_DASH_SPEED : BS02_DASH_FOLLOW_SPEED, step);
        const float distance = player->y - boss->y;
        const int at_wall = (boss->arena[boss->d2.move_dir > 0 ? 2 : 0] - boss->y) * boss->d2.move_dir <= 100.0f;
        const float timeout = BS02_DASH_COMPLETE + (boss->d2.dash_long ? BS02_DASH_LONG : BS02_DASH_SHORT);
        if (elapsed >= timeout && !boss->d2.dash_near)
            boss->d2.dash_near = fabsf(distance) < BS02_DASH_MARGIN ? 1 : -1;
        const int reached = elapsed >= BS02_DASH_COMPLETE &&
            (fabsf(distance) < BS02_REACH || (at_wall && distance * boss->d2.move_dir > 0.0f));
        if (reached || (boss->d2.dash_near && elapsed >= timeout + (boss->d2.dash_near > 0 ? BS02_DASH_NEAR : 0))) {
            /* If Tick ended the dash before the scripted Sleep finished, the time type has not toggled. */
            if (elapsed >= timeout) boss->d2.dash_long = !boss->d2.dash_long;
            boss->vy = boss->vz = 0;
            bs05_state(boss, BS02_FREEZING);
        }
        break;
    }
    case BS02_FREEZING:
        if (!boss->shots && boss->state_t >= BS02_COLUMN_TIME) {
            boss->shots = 1;
            bs02_create_ice(boss, player);
            if (mixer && mixer->cue_bank)
                audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "enemy_freeze"), 1);
            if (player->frozen > 0.0f && !player->hidden) bs02_player_frozen(boss);
        }
        if (boss->state == BS02_FREEZING && boss->state_t >= BS02_FREEZING_TIME) {
            boss->set |= 2;  /* StateFreezingReturn: bGotoShotBullet */
            boss->vz = 0;
            bs05_state(boss, BS02_FREEZE_RETURN);
        }
        break;
    case BS02_FREEZE_RETURN:
        if (bs02_fall(boss, dt)) bs05_state(boss, BS02_LAND);
        break;
    case BS02_FALL:  /* StateFall: the column under it broke */
        if (bs02_fall(boss, dt)) {
            const int pratfall = boss->jump_start[1] - boss->z > BS02_PRAT_HEIGHT;
            if (pratfall && (boss->set & 2) && boss->d2.volley_phase) bs02_finish_volley(boss);
            bs05_state(boss, pratfall ? BS02_HIP_LAND : BS02_LAND);
        }
        break;
    case BS02_LAND:  /* WaitLandTime */
        if (boss->state_t >= .27f + .2f) bs05_state(boss, BS05_WAIT);
        break;
    case BS02_HIP_LAND:  /* Pratfall landing, WaitHipLandTime, PratfallReturn */
        if (boss->state_t >= .55f + BS02_HIP_WAIT + .53f) bs05_state(boss, BS05_WAIT);
        break;
    case BS02_SHOT_HERALD:
        bs05_face(boss, player);
        if (boss->state_t >= bs02_clip_time(boss, "Bs02_FrozenShotHerald", .22f) + .1f) {
            boss->action += boss->shots;  /* the weak Omen already skipped this entry */
            bs05_state(boss, BS02_SHOT);
            bs02_fire_volley(boss, player, enemies);
        }
        break;
    case BS02_SHOT:
        bs05_face(boss, player);
        if (boss->state_t >= bs02_clip_time(boss, "Bs02_FrozenShot", .3f)) bs05_state(boss, BS02_SHOT_RETURN);
        break;
    case BS02_SHOT_RETURN:
        if (boss->state_t >= bs02_clip_time(boss, "Bs02_FrozenShotReturn", .08f) + BS02_SHOT_WAIT) {
            if (boss->action >= bs02_volley(boss).count) {
                bs02_finish_volley(boss);
                bs05_state(boss, BS05_WAIT);
            } else bs02_shot_herald(boss);
        }
        break;
    case BS02_HAMMER_HERALD: {
        const float omen = bs02_hammer_omen_time(boss);
        if (boss->state_t >= omen && !boss->d2.hammer_damage) {
            boss->d2.hammer_advanced = *health <= BS02_HEALTH / 2;
            boss->d2.hammer_damage = boss->d2.hammer_advanced ? 8 : 6;  /* SetAdvancedMode */
        }
        bs02_hammer_contact(boss, player, mixer, boss->y, boss->z);
        if (!boss->shots && boss->state_t >= omen + BS02_HAMMER_COMPLETE) {
            boss->shots = 1;
            if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "enemy_freeze"), 1);
        }
        if (boss->state_t >= omen + BS02_HAMMER_COMPLETE + BS02_HAMMER_OMEN_END) {
            boss->jump_start[0] = boss->y;
            boss->jump_start[1] = boss->z;
            boss->target_y = fmaxf(boss->arena[0] + BS02_RADIUS, fminf(boss->arena[2] - BS02_RADIUS, player->y));
            bs05_face(boss, player);
            bs05_state(boss, BS02_HAMMER_JUMP);
        }
        break;
    }
    case BS02_HAMMER_JUMP: {
        const float y = boss->y, z = boss->z;
        const float t = fminf(1, boss->state_t / BS02_HAMMER_TRAVEL);
        boss->y = boss->jump_start[0] + (boss->target_y - boss->jump_start[0]) * t;
        const float height = fmaxf(0, bs02_top(boss, boss->jump_start[1] - boss->arena[1] + BS02_HAMMER_HEIGHT) - boss->jump_start[1]);
        boss->z = boss->jump_start[1] + height * t * (2 - t);
        bs02_hammer_contact(boss, player, mixer, y, z);
        if (t >= 1 || boss->target_y == boss->jump_start[0]) {
            boss->vz = 0;
            bs05_state(boss, BS02_HAMMER_STAMP);
        }
        break;
    }
    case BS02_HAMMER_STAMP: {
        const float z = boss->z;
        const float falling_dt = fminf(dt, fmaxf(0, boss->state_t - BS02_HAMMER_STAMP_WAIT));
        const float floor = bs02_floor(boss);
        boss->z = fmaxf(floor, z + (boss->vz - 1.5f * BS05_GRAVITY * falling_dt) * falling_dt);
        boss->vz -= 3 * BS05_GRAVITY * falling_dt;
        bs02_hammer_contact(boss, player, mixer, boss->y, z);
        if (falling_dt > 0 && boss->z <= floor) {
            boss->vz = 0;
            bs02_hit_hammer(boss, mixer);
            boss->d2.hammer_damage = 0;
            boss->d2.hammer_shake = .6f;  /* SetCameraShakeVerticalBig */
            bs05_state(boss, BS02_HAMMER_LAND);
        }
        break;
    }
    case BS02_HAMMER_LAND:
        if (boss->z > bs02_floor(boss)) bs02_fall(boss, dt);
        if (boss->state_t >= BS02_HAMMER_LAND_WAIT) {
            boss->jump_start[0] = boss->y;
            boss->jump_start[1] = boss->z;
            boss->target_y = (boss->arena[0] + boss->arena[2]) * .5f;
            boss->facing = boss->target_y >= boss->y ? 1 : -1;
            bs05_state(boss, BS02_HAMMER_RETURN);
        }
        break;
    case BS02_HAMMER_RETURN: {
        if (boss->state_t < BS02_HAMMER_RETURN_WAIT) break;
        const float t = fminf(1, (boss->state_t - BS02_HAMMER_RETURN_WAIT) / BS02_HAMMER_RETURN_TRAVEL);
        boss->y = boss->jump_start[0] + (boss->target_y - boss->jump_start[0]) * t;
        const float height = fmaxf(0, bs02_top(boss, BS02_HOVER_HEIGHT) - boss->jump_start[1]);
        boss->z = boss->jump_start[1] + height * t * (2 - t);
        /* CheckJumpEnd: resume hover/breath at the return apex, not after a second landing. */
        if (t >= 1) bs02_begin_action(boss, player, *health);
        break;
    }
    case BS02_RESORPTION:
        bs02_resorption_step(boss, mixer, dt);
        break;
    case BS05_DYING:
        if (boss->z > boss->arena[1]) bs02_fall(boss, dt);
        if (boss->state_t >= BS05_DYING_TIME) bs05_state(boss, BS05_DEAD);
        break;
    default:
        break;
    }
    float box[4], player_bounds[4];
    bs02_box(boss, box);
    player_box(player, player_bounds);
    const int vertical = player_bounds[1] < box[3] && player_bounds[3] > box[1];
    const int dash = player->dashing || player->swept_dash || player->swoop == SWOOP_DIVE;
    if (boss->d2.weak && !bs02_shielded(boss) && !player->hidden && player->dead_time <= 0 && dash && vertical &&
        player_bounds[0] < box[2] + 200 && player_bounds[2] > box[0] - 200) {
        bs02_resorb(boss, player, mixer, health);
        return 1;
    }
    if (boss->state != BS02_RESORPTION && boss->state != BS05_DYING && boss->state != BS05_DEAD &&
        boss->state != BS05_INTRO && boss->d2.weaken_extent <= 0 && !(boss->d2.weak && dash) &&
        !player->hidden && player_vulnerable(player) && vertical &&
        player_bounds[0] < box[2] && player_bounds[2] > box[0])
        player_hurt_combat(player, boss->state == BS02_DASH ? 4 : 3, boss->y);  /* MyHitAttack */
    return 0;
}

static inline int bs02_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]) {
    if (boss->state == BS05_IDLE) return 0;
    *time = boss->state_t;
    *loop = 0;
    switch (boss->state) {
    case BS05_INTRO:
        switch (boss->d2.intro_step) {
        case BS02_INTRO_JUMP: /* SitSeq = 1: the Sit action's MN9AnimBlendByFall, not the combat Jump action */
            *clip = boss->vz > 0 ? "Bs02_SitEnd" : "Bs02_JumpDown";
            if (boss->vz <= 0) *time = fmaxf(0, *time - BS02_APPEAR_JUMP_Z / BS05_GRAVITY);
            break;
        case BS02_INTRO_STAY:
            *clip = "Bs02_StaySpecial";
            *loop = 1;
            break;
        case BS02_INTRO_POSE:
            *clip = "Bs02_Appearance2";
            *time = fmaxf(0, boss->intro_t);
            break;
        default: /* The existing card lead-in also works without dialogue or animation assets. */
            *clip = boss->intro_t < 0 ? "Bs02_Sit" : boss->intro_t < .12f ? "Bs02_SitEnd" : "Bs02_Appearance2";
            *loop = boss->intro_t < 0;
            *time = boss->intro_t < 0 ? boss->t : boss->intro_t < .12f ? boss->intro_t : boss->intro_t - .12f;
            break;
        }
        break;
    case BS02_HOVER_HERALD: *clip = "Bs02_WaterHoverHerald"; break;
    case BS02_HOVER: *clip = "Bs02_WaterHover"; *loop = 1; break;
    case BS02_DASH_UP:
        *clip = boss->state_t < BS02_DASH_START ? "Bs02_BreathSwingShot" : "Bs02_WaterHover"; *loop = 1; break;
    case BS02_DASH: *clip = "Bs02_WaterHoverRotation"; *loop = 1; break;
    case BS02_FREEZING: *clip = "Bs02_WaterFreeze"; break;
    case BS02_FREEZE_RETURN:
        *clip = boss->state_t < .33f ? "Bs02_WaterFreezeEnd" : "Bs02_JumpDown";
        if (boss->state_t >= .33f) *time = boss->state_t - .33f;
        break;
    case BS02_LAND: *clip = "Bs02_JumpLanding"; break;
    case BS02_FALL:
        *clip = boss->state_t < .08f ? "Bs02_Pratfall" : "Bs02_JumpDown";
        if (boss->state_t >= .08f) *time = boss->state_t - .08f;
        break;
    case BS02_HIP_LAND:
        *clip = boss->state_t < .55f ? "Bs02_PratfallLanding" : boss->state_t < .55f + BS02_HIP_WAIT ?
                "Bs02_PratfallStay" : "Bs02_PratfallReturn";
        *loop = boss->state_t >= .55f && boss->state_t < .55f + BS02_HIP_WAIT;
        *time = boss->state_t < .55f ? boss->state_t : boss->state_t < .55f + BS02_HIP_WAIT ?
                boss->state_t - .55f : boss->state_t - .55f - BS02_HIP_WAIT;
        break;
    case BS02_BREATH_HERALD: *clip = "Bs02_BreathUpHerald"; break;
    case BS02_BREATH_UP: *clip = "Bs02_BreathUp"; *loop = 1; break;
    case BS02_BREATH_OMEN: {
        const float start = bs02_clip_time(boss, "Bs02_BreathShotStart", .25f);
        *clip = *time < start ? "Bs02_BreathShotStart" : "Bs02_BreathShot";
        if (*time >= start) *time -= start;
        break;
    }
    case BS02_BREATH_TURNING:
    case BS02_BREATH: {
        const float herald = bs02_clip_time(boss, "Bs02_BreathSwingShotHerald", .567f);
        const float start = bs02_clip_time(boss, "Bs02_BreathSwingShotStart", 1.183f);
        *time = boss->d2.breath_swing_time;
        *clip = "Bs02_BreathSwingShotHerald";
        if (*time >= herald) {
            *time -= herald;
            *clip = "Bs02_BreathSwingShotStart";
            if (*time >= start) { *time -= start; *clip = "Bs02_BreathSwingShot"; *loop = 1; }
        }
        break;
    }
    case BS02_SHOT_HERALD: *clip = "Bs02_FrozenShotHerald"; break;
    case BS02_SHOT: *clip = "Bs02_FrozenShot"; break;
    case BS02_SHOT_RETURN:
        *loop = boss->state_t >= bs02_clip_time(boss, "Bs02_FrozenShotReturn", .08f);
        *clip = *loop ? "Bs02_Stay" : "Bs02_FrozenShotReturn";
        break;
    case BS02_HAMMER_HERALD: {
        const float end = bs02_hammer_omen_time(boss) + BS02_HAMMER_COMPLETE;
        *loop = *time < end;
        *clip = *loop ? "Bs02_IceHammerHerald" : "Bs02_IceHammerHeraldEnd";
        if (!*loop) *time -= end;
        break;
    }
    case BS02_HAMMER_JUMP: *clip = "Bs02_IceHammerJumpStart"; break;
    case BS02_HAMMER_STAMP:
        *clip = *time < BS02_HAMMER_STAMP_WAIT ? "Bs02_IceHammerJumpDown" : "Bs02_IceHammerJumpAttack";
        *loop = *time >= BS02_HAMMER_STAMP_WAIT;
        if (*loop) *time -= BS02_HAMMER_STAMP_WAIT;
        break;
    case BS02_HAMMER_LAND: *clip = "Bs02_IceHammerJumpAttack"; break;
    case BS02_HAMMER_RETURN:
        *loop = *time >= BS02_HAMMER_RETURN_WAIT;
        *clip = *loop ? "Bs02_IceHammerRolling" : "Bs02_IceHammerJumpAttack";
        if (*loop) *time -= BS02_HAMMER_RETURN_WAIT;
        break;
    case BS02_RESORPTION:
        *clip = bs02_damage_clip(boss, *time >= BS02_DAMAGE_WAIT);
        if (*time >= BS02_DAMAGE_WAIT) *time -= BS02_DAMAGE_WAIT;
        break;
    case BS05_DYING: *clip = bs02_damage_clip(boss, 0); break;
    case BS05_DEAD: *clip = "Bs02_CollapseStay"; *loop = 1; break;
    default: *clip = "Bs02_Stay"; *loop = 1; break;
    }
    const float yaw = boss->facing > 0 ? 0 : 3.14159265f;
    const float cosine = cosf(yaw), sine = sinf(yaw);
    const float transform[12] = {cosine, sine, 0, -sine, cosine, 0, 0, 0, 1,
                                 boss->plane_x + boss->d2.intro_x, boss->y, boss->z};
    memcpy(model, transform, sizeof(transform));
    return 1;
}

/* Bs02_BattleAnimTree's AnimNodeMirror (bIsRight false): facing left plays the clips mirrored. */
static inline int bs02_mirrored(const BossBs05 *boss) { return boss->state != BS05_IDLE && boss->facing < 0; }

/* SetArmMesh: bIsRight shows ArmMesh[1] / [2] (RIn, LOut: section form 1), else [0] / [3] (LIn, ROut: form 2). */
static inline uint32_t bs02_body(const BossBs05 *boss) { return CHAR_BODY_NORMAL | CHAR_FORM(bs02_mirrored(boss) ? 2 : 1); }

/* CreateWaterJet starts in StateWaterHoverUp / StateFreezeBreathUp. The latter keeps its lift jet
   through the barrage and turns, until SetWaterJetBig at entry to StateFreezeBreathAttackOmen. */
static inline int bs02_jet_omen(int state) {
    return state == BS02_HOVER || state == BS02_BREATH_UP || state == BS02_BREATH_OMEN ||
           state == BS02_BREATH || state == BS02_BREATH_TURNING || state == BS02_DASH_UP;
}

static inline void bs02_stop_fx(EffectWorld *world, int *handle, int force) {
    if (force) fx_kill(world, *handle);
    else fx_deactivate(world, *handle);
    *handle = -1;
}

static inline void bs02_clear_attached_fx(BossBs05 *boss, EffectWorld *world) {
    bs02_stop_fx(world, &boss->d2.jet_omen_fx, 1);
    bs02_stop_fx(world, &boss->d2.jet_fx, 1);
    bs02_stop_fx(world, &boss->d2.freezing_fx, 1);
    bs02_stop_fx(world, &boss->d2.hammer_omen_fx, 1);
    bs02_stop_fx(world, &boss->d2.hammer_fx, 1);
}

static inline void bs02_effect_frame(const BossBs05 *boss, int freezing, float at[3], float rows[9]) {
    const int right = boss->facing > 0;
    const char *socket = freezing ? (right ? "Fire_LEX" : "Fire_REX") : (right ? "Fire_RIN" : "Fire_LIN");
    float skin[128][12], model[12];
    if (bs02_skin_pose(boss, skin, model) &&
        character_socket_frame(boss->d2.model, socket, (const float (*)[12])skin, model, at, rows)) {
        /* The export carries socket origins: Fire_RIN and Fire_REX have relative yaw and roll of 180. */
        if (freezing ? !right : right)
            for (int j = 0; j < 3; j++) rows[j] = -rows[j], rows[6 + j] = -rows[6 + j];
    } else {
        /* Older or incomplete character data: point local +X down from under the body. */
        at[0] = boss->plane_x;
        at[1] = boss->y;
        at[2] = boss->z;
        const float down[9] = {0, 0, -1, 0, 1, 0, 1, 0, 0};
        memcpy(rows, down, sizeof(down));
    }
}

static inline void bs02_attached_effects(BossBs05 *boss, EffectWorld *world) {
    Bs02Data *d = &boss->d2;
    const int omen = bs02_jet_omen(boss->state), jet = boss->state == BS02_DASH, freezing = bs02_column_stream(boss);
    const int force = d->cancel_fx || boss->state == BS05_IDLE || boss->state == BS02_RESORPTION ||
                      boss->state == BS05_DYING || boss->state == BS05_DEAD;
    d->cancel_fx = 0;
    if (!omen) bs02_stop_fx(world, &d->jet_omen_fx, force);
    if (!jet) bs02_stop_fx(world, &d->jet_fx, force);
    if (!freezing) bs02_stop_fx(world, &d->freezing_fx, force);
    if (!world->lib || !(omen || jet || freezing)) return;

    int *handle = omen ? &d->jet_omen_fx : jet ? &d->jet_fx : &d->freezing_fx;
    const int active = fx_active(world, *handle);
    /* The non-attacking shell is spawned in world space; only a turn reattaches it to the other arm. */
    if (freezing && active && d->freezing_facing == boss->facing) return;
    int system = -1;
    if (!active) {
        const char *name = omen ? "bs02_jet_omen" : jet ? "bs02_arena_waterjet" : "bs02_arena_freezing";
        system = effects_find(world->lib, name);
        if (system < 0 && !omen) system = effects_find(world->lib, jet ? "bs02_waterjet" : "bs02_freezing");
        if (system < 0) return;
    }
    float at[3], rows[9];
    bs02_effect_frame(boss, freezing, at, rows);
    if (!active) *handle = fx_spawn(world, system, at);
    else fx_move(world, *handle, at);
    fx_set_basis(world, *handle, rows);
    if (freezing) d->freezing_facing = boss->facing;
}

static inline void bs02_hammer_effects(BossBs05 *boss, EffectWorld *world, int landed) {
    Bs02Data *d = &boss->d2;
    const int omen = boss->state == BS02_HAMMER_HERALD && !boss->shots;
    const int shell = bs02_shielded(boss) && d->hammer_damage;
    if (!omen) bs02_stop_fx(world, &d->hammer_omen_fx, boss->state == BS02_RESORPTION || boss->state == BS05_DYING);
    if (!shell) bs02_stop_fx(world, &d->hammer_fx, 1);
    if (!world->lib || !(omen || shell || landed)) return;
    float at[] = {boss->plane_x, boss->y, boss->z + .5f * BS02_HEIGHT};
    float rows[] = {(float)boss->facing, 0, 0, 0, (float)boss->facing, 0, 0, 0, 1};
    float skin[128][12], model[12];
    if (bs02_skin_pose(boss, skin, model))
        character_socket_frame(d->model, "Center", (const float (*)[12])skin, model, at, rows);
    if (omen) {
        if (!fx_active(world, d->hammer_omen_fx))
            d->hammer_omen_fx = fx_spawn(world, effects_find(world->lib, "bs02_icehammer"), at);
        fx_move(world, d->hammer_omen_fx, at);
        fx_set_basis(world, d->hammer_omen_fx, rows);
    }
    if (shell) {
        if (!fx_active(world, d->hammer_fx))
            d->hammer_fx = fx_spawn(world, effects_find(world->lib, "bs02_hammer_shell"), at);
        fx_move(world, d->hammer_fx, at);
        fx_set_basis(world, d->hammer_fx, rows);
        fx_set_scale(world, d->hammer_fx, d->hammer_advanced ? 1.5f : 1);
    }
    if (landed) {
        const int shards = fx_spawn_impact(world, effects_find(world->lib, "bs02_hammer_break"), at);
        fx_set_scale(world, shards, d->hammer_advanced ? 1.5f : 1);
    }
}

static inline void bs02_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer) {
    const int changed = boss->effects_state != boss->state;
    if (changed && mixer) {
        const char *const loops[] = {"bs02_water", "bs02_blizzard"};
        const int before[] = {boss->effects_state == BS02_HOVER || boss->effects_state == BS02_DASH ||
                              boss->effects_state == BS02_DASH_UP,
                              boss->effects_state == BS02_BREATH || boss->effects_state == BS02_BREATH_OMEN};
        const int after[] = {boss->state == BS02_HOVER || boss->state == BS02_DASH || boss->state == BS02_DASH_UP,
                             boss->state == BS02_BREATH || boss->state == BS02_BREATH_OMEN};
        for (int k = 0; k < 2; k++) {
            if (before[k] == after[k]) continue;
            const int cue = audio_find_cue(mixer->cue_bank, loops[k]);
            if (cue < 0) continue;
            if (after[k]) audio_play_bank_cue(mixer, cue, 1);
            else audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
        }
        const char *sound = boss->state == BS02_LAND || boss->state == BS02_HIP_LAND ? "bs02_land" :
                            boss->state == BS02_HAMMER_LAND ? "bs02_hammer" :
                            boss->state == BS02_HOVER_HERALD ? "bs02_voice0" :
                            boss->state == BS02_SHOT_HERALD && boss->action == 0 ? "bs02_voice1" : NULL;
        if (sound) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, sound), 1);
    }
    for (int i = 0; i < boss->d2.reflect_count; i++) {
        if (world->lib) fx_spawn_impact(world, effects_find(world->lib, "shield_reflect"), boss->d2.reflect_pos[i]);
        if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "shield_reflect"), 1);
    }
    boss->d2.reflect_count = 0;
    if (world->lib) bs05_effects(boss, world, mixer);
    bs02_attached_effects(boss, world);
    bs02_hammer_effects(boss, world, changed && boss->state == BS02_HAMMER_LAND);
    boss->effects_state = boss->state;
}

#endif
