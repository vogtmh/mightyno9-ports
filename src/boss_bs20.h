#ifndef MN9_BOSS_BS20_H
#define MN9_BOSS_BS20_H
/* Ray (MN9Bs20Pawn / MN9Bs20_1Pawn and its _2 / _3 archetypes), the Ray stage's boss, fought three times:
   - encounter 1 (MN9HostPlayerTrigger_0, the warehouse) and 2 (MN9HostPlayerTrigger_1, above the sewage) are forced
     battles (SubSeq_Bs20_MB1/MB2_Battle): no boss gauge, WeakenThreshold 999, HealthMax 100; at BattleTimeMax 60 or
     once the damage reaches Health (StateEscapeByDamage) she leaves (BossBeforeDying). After the first she burns a
     hole into the warehouse floor (BS20Demo1 DestroyGround / JumpToHole) and Beck follows her down (Note_10); after
     the second she dashes off to the right (BS20Demo2 Leave);
   - encounter 3 (the room above the ladder, SubSeq_Bs20_Last_Battle) is the stage boss: Health 400, WeakenThreshold
     100, absorbed while weakened (StateResorption); at half Health ExMode (StartExMode: the provocation demo, the
     Alpha / Beta action lists, counters).
   The state numbers are BS20_1_StateNameTbl's. Actions (BS20_AN_*): 1 Decomposition (howl, vanish, warp to one of
   BS20_1_WarpPosList*), 2 GroundBodyblow (dash), 3 AirBodyblow (jump, roll, dive at Beck), 4 GroundRay, 5 AirRay
   (laser and MN9Shell_Bs20LaserWave shock waves along the floor), 6 Claw (run and MN9Shell_Bs20Claw).
   Difficulty 0 (Normal) entries of every table, the port's difficulty. */
#include "boss_bs05.h"
#include "stage_dialogue.h"

#define BS20_BASE 500
#define BS20_S(n) (BS20_BASE + (n))
#define BS20_HEALTH 400              /* Bs20_3 Health */
#define BS20_MB_HEALTH 100           /* Bs20_1 HealthMax */
#define BS20_WEAKEN 100              /* Bs20_3 WeakenThreshold */
#define BS20_HEAL 20.0f              /* HealWeakenValue per HealWeakenDamageTime 1 after HealWeakenDamageFirstTime 3 */
#define BS20_RADIUS 45.0f            /* CollisionCylinder 45 x 60 */
#define BS20_HEIGHT 120.0f
#define BS20_GRAVITY 1800.0f
#define BS20_DAMAGE 3                /* AttackDamageTbl, the shells' MyHitAttack */
#define BS20_BATTLE_TIME 60.0f       /* BattleTimeMax */
#define BS20_ESCAPE_SLOW_TIME 0.125f /* EscapeByDamage_Start: game speed 0.1 before BossBeforeDying */
#define BS20_DASH_HIT 160.0f         /* DashHitRadius */
#define BS20_MOUTH 100.0f            /* LaserShellAttachData 'Mouth' above the feet */
#define BS20_LASER_LENGTH 3000.0f    /* MN9Shell_Bs20Laser HitLength */
#define BS20_LASER_WIDTH 24.0f
#define BS20_WAVE_RADIUS 80.0f       /* MN9Shell_Bs20LaserWave 80 x 470, HitDuration 0.2, LifeSpan 1 */
#define BS20_WAVE_HEIGHT 470.0f
#define BS20_CLAW_RADIUS 145.0f      /* MN9Shell_Bs20Claw 145 x 165, LifeSpan 0.1, at ClawHitBootPosOffset 95 */
#define BS20_CLAW_HEIGHT 165.0f
#define BS20_FINE_PLAY 3000

/* Ray stage points (Note_* actors). */
#define BS20_MB1_TRIGGER_Y 3112.26f  /* MN9HostPlayerTrigger_0 (radius 179.8) */
#define BS20_MB1_TRIGGER_R 179.8f
#define BS20_MB1_BOSS_Y 4548.0f      /* BossPoint_1 Note_11 */
#define BS20_MB1_BECK_Y 3548.0f      /* PlayerPoint_1 Note_5 */
#define BS20_MB1_GATE_Y 3118.0f      /* Gm38_Left */
#define BS20_MB1_GATE_Z -128.0f      /* MN9Gm38Pawn.SetGround snaps the placed door down to the floor */
#define BS20_MB1_LASER_AIM_Y 4071.0923f  /* BS20Demo1Pos_DestroyGround_LaserAimPoint; X is ignored. */
#define BS20_MB1_LASER_AIM_Z 200.0f
#define BS20_MB1_LASER_Y 4425.9873f    /* BS20Demo1Pos_DestroyGround_Warp */
#define BS20_MB1_LASER_X 660.0f
#define BS20_MB1_LASER_Z 340.0f    /* Warp actor Z 400, less Ray's cylinder half-height. */
#define BS20_MB1_FLOOR_FX_X 941.816f  /* Note_16 */
#define BS20_MB1_FLOOR_FX_Y 4036.848f
#define BS20_MB1_FLOOR_FX_Z -170.765f
#define BS20_MB1_REVEAL_X 700.0f     /* Note_6, where Ray reappears after the floor swap */
#define BS20_MB1_REVEAL_Y 4425.9897f
#define BS20_MB1_REVEAL_HEIGHT 229.69f /* Note_6 Z minus BossPoint_1 Z (both actor centers) */
#define BS20_MB1_HOLE_Y 4071.0923f   /* BS20Demo1Pos_JumpToHole_Hole */
#define BS20_MB1_HOLE_Z (-86.99945f) /* Camera-return mark: Hole actor Z minus Ray's cylinder half-height. */
#define BS20_MB1_DROP_CLEARANCE 120.0f /* Full height of Ray's source collision cylinder. */
#define BS20_MB1_WALL_L 3142.16f     /* GroundRayHitWallEffectPosL */
#define BS20_MB1_EXIT_MARK_Y 3927.16f /* Note_15: Beck's run-up above the hole */
#define BS20_MB1_EXIT_Y 12735.998f   /* Note_12 (fall) and Note_10 (skip) */
#define BS20_MB1_DROP_Z 1267.993f   /* Note_12's actor centre minus Beck's 64-unit origin offset */
#define BS20_MB1_SKIP_Z 14.362f     /* Note_10, already near the floor */
#define BS20_MB2_TRIGGER_Y 38136.54f /* MN9HostPlayerTrigger_1 (radius 194.6) */
#define BS20_MB2_TRIGGER_R 194.6f
#define BS20_MB2_BOSS_Y 39572.28f    /* BossPoint_2 Note_3 */
#define BS20_MB2_BECK_Y 38572.28f    /* PlayerPoint_2 Note_13 */
#define BS20_MB2_WALL_L 38134.047f   /* Note_14 + 128: deployed inside face of L_WallVolume */
#define BS20_MB2_WALL_R 40039.609f   /* Note_4 - 128: deployed inside face of R_WallVolume */
#define BS20_MB2_WATER_Z -167.55f    /* BS20_1_WaterSurfacePos */
#define BS20_MB2_LEAVE_Y 40167.61f   /* BS20Demo2Pos_Leave_End */
#define BS20_LAST_TRIGGER_Y 59779.16f /* Trigger_1 at the ladder's top */
#define BS20_LAST_TRIGGER_Z 1114.58f
#define BS20_LAST_BOSS_Y 65744.91f   /* BossPoint_Last Note_18 */
#define BS20_LAST_BECK_Y 64886.98f   /* PlayerPoint_Last Note_8 */

enum { BS20_SCENE_NONE, BS20_SCENE_MB_INTRO, BS20_SCENE_MB1_OUTRO, BS20_SCENE_MB2_OUTRO, BS20_SCENE_LAST_INTRO };
/* Keep the warehouse entrance steps separate from the shared forced-battle dialogue steps (0–5). */
enum { BS20_MB1_ENTER_WAIT = 6, BS20_MB1_ENTER_WALK, BS20_MB1_CAM_IN, BS20_MB1_TURN_IN, BS20_MB1_TURN_OUT,
       BS20_MB1_FIRST_LINE, BS20_MB1_CAM_OUT };
enum { BS20_MB2_ENTER_WAIT, BS20_MB2_ENTER_WALK, BS20_MB2_TURN_IN, BS20_MB2_TURN_OUT, BS20_MB2_DIALOGUE,
       BS20_MB2_HERALD, BS20_MB2_HOWL, BS20_MB2_RECOVER, BS20_MB2_INTRO_SKIP_FADE, BS20_MB2_INTRO_SKIP_REVEAL };
enum { BS20_MB2_LEAVE_WAIT, BS20_MB2_FADE_OUT, BS20_MB2_RESET, BS20_MB2_BLACK, BS20_MB2_FADE_IN,
       BS20_MB2_REVEAL_WAIT, BS20_MB2_STANDOFF, BS20_MB2_LEAVE_TURN_IN, BS20_MB2_LEAVE_TURN_OUT,
       BS20_MB2_DASH_START, BS20_MB2_DASH_LOOP, BS20_MB2_RELEASE, BS20_MB2_LEAVE_SKIP_FADE, BS20_MB2_LEAVE_SKIP_REVEAL };
enum { BS20_LAST_PLACE, BS20_LAST_REVEAL, BS20_LAST_MONITOR, BS20_LAST_PC_HIT, BS20_LAST_SURPRISE,
       BS20_LAST_PC_TURN, BS20_LAST_DIALOGUE, BS20_LAST_WARP, BS20_LAST_APPEAR, BS20_LAST_CARD };
enum { BS20_BECK_NONE, BS20_BECK_SURPRISE, BS20_BECK_RECOVER, BS20_BECK_NEGATIVE };
enum { BS20_LAST_COLLAPSED, BS20_LAST_STAND_UP, BS20_LAST_HOWL, BS20_LAST_JUMP_START, BS20_LAST_JUMP_WINDUP,
       BS20_LAST_RISE, BS20_LAST_CLEAR_WAIT, BS20_LAST_EXIT_FADE, BS20_LAST_EXIT_REVEAL };
#define BS20_MB1_CAMERA_BLEND 1.0f
enum { BS20_MB1_END_WAIT, BS20_MB1_FADE_OUT, BS20_MB1_RESET, BS20_MB1_BLACK, BS20_MB1_FADE_IN,
       BS20_MB1_STANDOFF, BS20_MB1_VANISH,
       BS20_MB1_LASER_HERALD, BS20_MB1_LASER_OMEN, BS20_MB1_BEAM, BS20_MB1_WHITE_OUT,
       BS20_MB1_REVEAL, BS20_MB1_JUMP, BS20_MB1_EXIT_CAMERA, BS20_MB1_EXIT_WALK, BS20_MB1_EXIT_FADE,
       BS20_MB1_EXIT_BLACK, BS20_MB1_EXIT_REVEAL, BS20_MB1_SKIP_FADE, BS20_MB1_SKIP_REVEAL };
#define BS20_MB1_REVEAL_HOLD 1.5f  /* SeqAct_NotifyStartFade_5 delay */
#define BS20_MB1_FADE_TIME 1.0f     /* SeqAct_NotifyStartFade default */
enum { BS20_AN_STAY, BS20_AN_DECOMPOSITION, BS20_AN_GROUND_DASH, BS20_AN_AIR_DASH, BS20_AN_GROUND_RAY,
       BS20_AN_AIR_RAY, BS20_AN_CLAW };
enum { BS20_AP_A, BS20_AP_B, BS20_AP_C, BS20_AP_D, BS20_AP_ALPHA, BS20_AP_BETA };

/* ActionPatternNormal* of the three archetypes (-1 ends a list). */
static const signed char bs20_patterns[3][6][6] = {
    {{3, 2, 1, -1}, {2, 1, 4, -1}, {2, 3, 2, -1}, {-1}, {-1}, {-1}},
    {{1, 5, 2, 2, -1}, {1, 5, 2, 4, -1}, {1, 3, 4, 4, -1}, {-1}, {-1}, {-1}},
    {{2, 2, -1}, {2, 3, -1}, {3, 6, -1}, {-1}, {1, 4, 4, 2, -1}, {1, 5, 3, -1}},
};
/* BS20_1_FirstActionStateTbl */
static const int bs20_first_state[7] = {6, 9, 17, 23, 34, 39, 46};
/* BS20_1_WarpPosListGround / Air (y) of each archetype. */
static const float bs20_warp_ground[3][7] = {
    {3548, 3881, 4215, 4548}, {0}, {64846, 65012, 65178, 65344, 65510, 65676, 65842}};
static const int bs20_warp_ground_count[3] = {4, 0, 7};
static const float bs20_warp_air[3][7] = {
    {0}, {38572, 38905, 39239, 39572}, {64846, 65012, 65178, 65344, 65510, 65676, 65842}};
static const int bs20_warp_air_count[3] = {0, 4, 7};
static const float bs20_warp_air_z[3] = {0, 256.0f, 326.0f};  /* the lists' Z */
/* ActionVoiceList_*: Jump, Howling, Laser, ClawDash, Provocation, Counter, Resorption, ResorptionOnStartEx,
   Leave1, Leave2, PlDead (MN9_ACV_ray_N). */
static const signed char bs20_voices[11][2] = {{1, 2}, {36, 37}, {38, 39}, {40, 41}, {42, 42}, {43, 44},
                                               {45, 46}, {45, 45}, {47, 47}, {48, 48}, {49, 50}};

static inline void bs20_anim(Bs20Data *d, const char *clip, int loop) {
    if (d->anim != clip) d->anim_t = 0;
    d->anim = clip;
    d->anim_loop = loop;
    d->anim_rate = 1;
}

static inline float bs20_clip_length(const Character *model, const char *clip, float fallback) {
    if (!model) return fallback;
    const int index = character_clip(model, clip);
    return index >= 0 ? character_clip_length(model, index) : fallback;
}

/* FinishAnim: the clip played to its end (at its rate). */
static inline int bs20_anim_done(const BossBs05 *boss, float fallback) {
    const Bs20Data *d = &boss->d20;
    return d->anim_t >= bs20_clip_length(boss->d6.model, d->anim, fallback);
}

static inline int bs20_socket_at(const BossBs05 *boss, float x, const char *name, float out[3]) {
    const Bs20Data *d = &boss->d20;
    const Character *c = boss->d6.model;
    float skin[128][12];
    if (!c || !d->anim || c->bone_count > sizeof(skin) / sizeof(*skin)) return 0;
    const int clip = character_clip(c, d->anim);
    if (clip < 0) return 0;
    const float side = boss->facing < 0 ? -1 : 1;
    const float model[12] = {side, 0, 0, 0, side, 0, 0, 0, 1, x, boss->y, boss->z};
    const AnimLayer anim = {clip, d->anim_t, d->anim_loop};
    character_pose(c, NULL, &anim, 1, NULL, 0, 0, skin);
    if (side < 0) character_mirror(c, skin);
    return character_socket(c, name, (const float (*)[12])skin, model, out);
}

static inline void bs20_se(Bs20Data *d, int number, const BossBs05 *boss) {
    if (d->se_count >= BS20_EVENTS) return;
    static const char *const names[] = {"bs20_se_0", "bs20_se_1", "bs20_se_2", "bs20_se_3", "bs20_se_4",
                                        "bs20_se_5", "bs20_se_6", "bs20_se_7", "bs20_se_8", "bs20_se_9",
                                        "bs20_se_10", "bs20_se_11", "bs20_se_12", "bs20_se_13", "bs20_se_14",
                                        "bs20_se_15", "bs20_se_16", "bs20_floor_break"};
    d->se[d->se_count] = names[number];
    d->se_pos[d->se_count][0] = boss->plane_x;
    d->se_pos[d->se_count][1] = boss->y;
    d->se_pos[d->se_count][2] = boss->z;
    d->se_count++;
}

static inline void bs20_fx(Bs20Data *d, const char *system, float x, float y, float z) {
    if (d->fx_count >= BS20_EVENTS) return;
    d->fx[d->fx_count] = system;
    d->fx_pos[d->fx_count][0] = x;
    d->fx_pos[d->fx_count][1] = y;
    d->fx_pos[d->fx_count][2] = z;
    d->fx_count++;
}

/* PlayVoice(list): one of the list's lines (quiet while a message window is up). */
static inline void bs20_voice(BossBs05 *boss, int list) {
    static const char *const names[51] = {
        NULL, "ray_voice_1", "ray_voice_2", [36] = "ray_voice_36", "ray_voice_37", "ray_voice_38", "ray_voice_39",
        "ray_voice_40", "ray_voice_41", "ray_voice_42", "ray_voice_43", "ray_voice_44", "ray_voice_45", "ray_voice_46",
        "ray_voice_47", "ray_voice_48", "ray_voice_49", "ray_voice_50"};
    if (boss->bat.msg_open) return;
    boss->d20.voice = names[(int)bs20_voices[list][bs05_rand(boss) & 1u]];
}

static inline int bs20_index(const BossBs05 *boss) { return boss->d20.encounter > 0 ? boss->d20.encounter - 1 : 0; }

static inline int bs20_scene(const BossBs05 *boss) {
    return boss->ray && boss->state != BS05_IDLE && boss->d20.scene != BS20_SCENE_NONE;
}

/* The forced battles show no boss gauge (MN9Bs20_1Pawn.SetBossHUD does nothing). */
static inline int bs20_gauge(const BossBs05 *boss) { return boss->d20.encounter == 3; }

/* ---- action lists (MN9Bs20Pawn.SetupActionPatterns / GetNextActionNo) ---- */

static inline void bs20_setup_patterns(BossBs05 *boss, int critical_first) {
    Bs20Data *d = &boss->d20;
    int list[6], n = 0;
    for (int k = 0; k < 6; k++)
        if (!((k == BS20_AP_ALPHA && !d->alpha) || (k == BS20_AP_BETA && !d->beta))) list[n++] = k;
    for (int k = 0; k < n; k++) {  /* SetupActionPatternSelectionList: shuffled */
        const int r = k + (int)(bs05_rand(boss) % (unsigned)(n - k));
        const int t = list[k];
        list[k] = list[r];
        list[r] = t;
    }
    if (critical_first)  /* ChooseCriticalActionPattern: Alpha or Beta first */
        for (int k = 0; k < n; k++)
            if (list[k] == BS20_AP_ALPHA || list[k] == BS20_AP_BETA) {
                const int t = list[0];
                list[0] = list[k];
                list[k] = t;
                break;
            }
    d->data_count = d->data_first = 0;
    for (int k = 0; k < n; k++) {
        const signed char *numbers = bs20_patterns[bs20_index(boss)][list[k]];
        int len = 0;
        while (len < 6 && numbers[len] >= 0) len++;
        if (!len) continue;  /* AddActionData: empty lists are left out */
        memcpy(d->data[d->data_count], numbers, (size_t)len);
        d->data_len[d->data_count++] = len;
    }
}

static inline int bs20_available(const BossBs05 *boss, int action) {
    /* UnavailableActionNoOnWeakenList */
    return !boss->d20.weak || (action != BS20_AN_DECOMPOSITION && action != BS20_AN_AIR_RAY);
}

/* GetNextActionNo(remove): the head of the running list (EndAction clears the counter flags). */
static inline int bs20_next_action(BossBs05 *boss, int remove) {
    Bs20Data *d = &boss->d20;
    int action = 0;
    for (int tries = 0; tries < 10; tries++) {
        while (d->data_first < d->data_count && d->data_len[d->data_first] <= 0) d->data_first++;
        if (d->data_first >= d->data_count) {
            bs20_setup_patterns(boss, 0);
            if (!d->data_count) return 0;
        }
        signed char *list = d->data[d->data_first];
        action = list[0];
        const int ok = bs20_available(boss, action);
        if (ok && !remove) break;
        memmove(list, list + 1, 5);
        d->data_len[d->data_first]--;
        if (ok) break;
    }
    if (remove) d->counter_checked = d->counter_attack = d->enable_counter = 0;
    return action;
}

static inline void bs20_pop_action(BossBs05 *boss) {
    Bs20Data *d = &boss->d20;
    if (d->data_first < d->data_count && d->data_len[d->data_first] > 0) {
        memmove(d->data[d->data_first], d->data[d->data_first] + 1, 5);
        d->data_len[d->data_first]--;
    }
}

/* ---- movement ---- */

static inline float bs20_wall_toward(const Bs20Data *d, int dir) { return dir < 0 ? d->walls[0] : d->walls[1]; }

/* CheckWall(CheckDistance 10, dir) */
static inline int bs20_wall(const BossBs05 *boss, int dir) {
    const Bs20Data *d = &boss->d20;
    return dir < 0 ? boss->y - BS20_RADIUS - 10 <= d->walls[0] : boss->y + BS20_RADIUS + 10 >= d->walls[1];
}

static inline int bs20_wall_moving(const BossBs05 *boss) {
    return boss->vy != 0 && bs20_wall(boss, boss->vy > 0 ? 1 : -1);
}

static inline void bs20_set_accel(Bs20Data *d, int dir, float accel, float speed_max) {
    d->dir_y = (float)dir;
    d->accel = accel;
    d->speed_max = speed_max;
    d->friction = 20;  /* DefaultFrictionRate */
}

/* StopAccelerating(friction) */
static inline void bs20_stop_accel(Bs20Data *d, float friction) {
    d->accel = 0;
    d->friction = friction;
}

static inline void bs20_stop(BossBs05 *boss) {
    bs20_stop_accel(&boss->d20, 20);
    boss->vy = boss->vz = 0;
}

static inline void bs20_walking(BossBs05 *boss) {
    boss->d20.physics = 0;
    boss->d20.gravity_scale = 1;
}

/* SetPhysicsBehaviorToStayAir */
static inline void bs20_stay_air(BossBs05 *boss) {
    boss->d20.physics = 1;
    bs20_stop(boss);
}

static inline int bs20_grounded(const BossBs05 *boss) { return boss->z <= boss->d20.ground + 0.5f; }

/* SetPlayerDirection(bCheckDist): faces Beck (away from a wall right in front). */
static inline void bs20_face_player(BossBs05 *boss, const Player *player, int check_distance) {
    const float distance = player->y - boss->y;
    int dir = distance <= 0 ? -1 : 1;
    if (bs20_wall(boss, dir)) dir = -dir;
    if (check_distance && !(dir * boss->facing < 0 && fabsf(distance) > 50)) return;
    if (dir * boss->facing < 0) boss->facing = dir;
}

enum { BS20_MOVE_LANDED = 1, BS20_MOVE_WALL = 2 };

/* Preserve wall contact for the attack states even when the clamp stops Ray. */
static inline int bs20_move(BossBs05 *boss, float dt) {
    Bs20Data *d = &boss->d20;
    if (d->physics == 2) {  /* UpdateMovementFreeFromGravityAndInertia runs in the state */
        boss->y += boss->vy * dt;
        boss->z += boss->vz * dt;
    } else {
        if (d->accel > 0) {
            boss->vy += d->dir_y * d->accel * dt;
            if (fabsf(boss->vy) > d->speed_max) boss->vy = boss->vy > 0 ? d->speed_max : -d->speed_max;
        } else if (d->physics == 0 && bs20_grounded(boss)) {
            boss->vy -= boss->vy * fminf(1, d->friction * dt);
        }
        if (d->physics == 0) boss->vz -= BS20_GRAVITY * d->gravity_scale * dt;
        boss->y += boss->vy * dt;
        boss->z += boss->vz * dt;
    }
    int result = bs20_wall_moving(boss) ? BS20_MOVE_WALL : 0;
    if (boss->y < d->walls[0] + BS20_RADIUS) boss->y = d->walls[0] + BS20_RADIUS, boss->vy = 0;
    if (boss->y > d->walls[1] - BS20_RADIUS) boss->y = d->walls[1] - BS20_RADIUS, boss->vy = 0;
    if (boss->z <= d->ground && (d->physics != 1)) {
        const int landed = boss->vz < 0 || d->physics == 2;
        boss->z = d->ground;
        if (boss->vz < 0) boss->vz = 0;
        if (landed) result |= BS20_MOVE_LANDED;
    }
    return result;
}

/* StartDamageReaction: knocked up and away (DamageKnockbackInitSpeed 800 along (dir, 2)). */
static inline void bs20_knockback(BossBs05 *boss, int front) {
    Bs20Data *d = &boss->d20;
    const float dir = front ? (float)-boss->facing : (float)boss->facing;
    d->physics = 0;
    d->gravity_scale = 1;
    bs20_stop_accel(d, 20);
    boss->vy = dir * 800 * 0.4472f;
    boss->vz = 800 * 0.8944f;
}

/* ---- effects state ---- */

static inline void bs20_set_reckless(BossBs05 *boss, int on) {
    Bs20Data *d = &boss->d20;
    if (d->encounter < 3 && !on) return;  /* bAlwaysReckless */
    d->reckless = on;
}

/* SetEnableDashEffect: pl03_dash at 'Center', the spin loop, touch damage AttackDamageTbl[1]. */
static inline void bs20_dash_effect(BossBs05 *boss, int on) { boss->d20.dash_fx = on; }

/* StartVanishing / EndVanishing */
static inline void bs20_vanish(BossBs05 *boss) {
    Bs20Data *d = &boss->d20;
    bs20_stay_air(boss);
    bs20_fx(d, "bs20_disappear", boss->plane_x + d->demo_x, boss->y, boss->z + 60);
    bs20_se(d, 6, boss);
    d->hidden = 1;
}

static inline void bs20_appear(BossBs05 *boss, int hit) {
    Bs20Data *d = &boss->d20;
    d->hidden = 0;
    d->no_hit = !hit;
    bs20_fx(d, "bs20_appearance", boss->plane_x + d->demo_x, boss->y, boss->z + 60);
    bs20_se(d, 7, boss);
}

static inline void bs20_stop_laser(BossBs05 *boss) {
    boss->d20.laser = 0;
    boss->d20.ground_laser_fine_pending = 0;
}

static inline void bs20_laser_mouth(const BossBs05 *boss, float mouth[3]) {
    mouth[0] = boss->plane_x;
    mouth[1] = boss->y + boss->facing * 12;
    mouth[2] = boss->z + BS20_MOUTH;
    if (bs20_socket_at(boss, boss->plane_x, "Mouth", mouth)) mouth[2] -= 5;
}

static inline void bs20_laser_origin(BossBs05 *boss) {
    Bs20Data *d = &boss->d20;
    bs20_laser_mouth(boss, d->laser_from);
    d->laser_shot_y = d->laser_from[1];
}

/* The shell stays at its launch point, except for the ground beam's partial Y tracking. */
static inline void bs20_laser_line(BossBs05 *boss) {
    Bs20Data *d = &boss->d20;
    const float a = d->laser_angle * 0.0174533f;
    d->laser_to[0] = d->laser_from[0];
    d->laser_to[1] = d->laser_from[1] + cosf(a) * BS20_LASER_LENGTH;
    d->laser_to[2] = d->laser_from[2] + sinf(a) * BS20_LASER_LENGTH;
    /* clipped at the walls and the floor */
    const float wall = cosf(a) < 0 ? d->walls[0] : d->walls[1];
    if (fabsf(cosf(a)) > 1e-3f) {
        const float u = (wall - d->laser_from[1]) / (cosf(a) * BS20_LASER_LENGTH);
        if (u >= 0 && u < 1) {
            d->laser_to[1] = d->laser_from[1] + cosf(a) * BS20_LASER_LENGTH * u;
            d->laser_to[2] = d->laser_from[2] + sinf(a) * BS20_LASER_LENGTH * u;
        }
    }
    if (sinf(a) < -1e-3f && d->laser_to[2] < d->ground) {
        const float u = (d->ground - d->laser_from[2]) / (d->laser_to[2] - d->laser_from[2]);
        d->laser_to[1] = d->laser_from[1] + (d->laser_to[1] - d->laser_from[1]) * u;
        d->laser_to[2] = d->ground;
    }
}

/* CalcAndGetAirLaserWaveBootPos: where the slanted laser meets the floor. */
static inline float bs20_laser_floor_y(BossBs05 *boss, float floor_z) {
    Bs20Data *d = &boss->d20;
    const float a = d->laser_angle * 0.0174533f;
    const float from_z = d->laser_from[2], from_y = d->laser_from[1];
    if (sinf(a) >= -1e-3f) return from_y;
    return from_y + cosf(a) * (from_z - floor_z) / -sinf(a);
}

/* StartBootAirRayWave: AirRayWaveMaxNum shock waves (one weakened) every AirRayWaveBootPosYInterval 150 along the
   floor, AirRayWaveBootTimeInterval 0.46 apart, up to the wall. */
static inline void bs20_boot_waves(BossBs05 *boss) {
    Bs20Data *d = &boss->d20;
    const int count = d->weak ? 1 : 5;
    const int dir = d->laser_angle >= 90 && d->laser_angle < 270 ? -1 : 1;
    const float start = bs20_laser_floor_y(boss, d->ground);
    d->hit_wall[0] = d->laser_from[0], d->hit_wall[1] = start, d->hit_wall[2] = d->ground;
    d->hit_wall_t = 0.3f * (d->weak ? 0.5f : 1.0f);
    d->wave_pending = 0;
    for (int k = 0; k < count && k < BS20_WAVES; k++) {
        const float y = start + dir * 150.0f * k;
        if ((bs20_wall_toward(d, dir) - y) * dir < 0) break;
        d->wave_boot_y[d->wave_pending] = y;
        d->wave_boot_t[d->wave_pending] = 0.46f * k;
        d->wave_pending++;
    }
}

/* Combat timers stop during the outro and player-defeat sequence. Clear the active slots
   as well as the queue so the effects update stops emission and lets existing particles fade. */
static inline void bs20_clear_ground_attacks(Bs20Data *d) {
    d->wave_pending = 0;
    for (int k = 0; k < BS20_WAVES; k++) d->wave_t[k] = -1;
    d->claw_boot = d->claw_life = d->hit_wall_t = 0;
}

/* ---- states ---- */

static inline void bs20_enter(BossBs05 *boss, const Player *player, int n);

/* BS20_1_ChangeStateToStay */
static inline void bs20_to_stay(BossBs05 *boss, const Player *player, float time) {
    boss->d20.t = time;
    bs20_enter(boss, player, 6);
}

static inline int bs20_finished(const BossBs05 *boss) {
    return boss->state == BS05_DYING || boss->state == BS05_DEAD || boss->d20.scene == BS20_SCENE_MB1_OUTRO ||
           boss->d20.scene == BS20_SCENE_MB2_OUTRO || boss->state == BS20_S(67);
}

static inline int bs20_player_defeated(const BossBs05 *boss) {
    return boss->state >= BS20_S(62) && boss->state <= BS20_S(66);
}

/* CheckBattleEnd: BattleTimeMax ran out (the forced battles). */
static inline int bs20_check_battle_end(BossBs05 *boss, const Player *player) {
    Bs20Data *d = &boss->d20;
    if (d->encounter < 3 && d->battle_time <= 0) {
        bs20_enter(boss, player, 2);
        return 1;
    }
    return 0;
}

static inline void bs20_go_action(BossBs05 *boss, const Player *player, int action) {
    if (bs20_finished(boss)) return;
    bs20_enter(boss, player, bs20_first_state[action]);
}

static inline void bs20_enter(BossBs05 *boss, const Player *player, int n) {
    Bs20Data *d = &boss->d20;
    if (bs20_finished(boss) && n != 2 && n != 67) return;
    bs05_state(boss, BS20_S(n));
    const float weak_rate = d->weak ? 1.5f : 1.0f;    /* StayTimeRateOnWeaken */
    const float laser_rate = d->weak ? 0.5f : 1.0f;   /* LaserAttackDurationRateOnWeaken */
    switch (n) {
    case 6:  /* BS20_1_StateStay */
        if (bs20_check_battle_end(boss, player)) return;
        d->counter_attack = 0;
        bs20_set_reckless(boss, 0);
        bs20_anim(d, d->reckless ? "Bs20_RecklessStay" : "Pl03_W00_Stay", 1);
        bs20_walking(boss);
        d->shield = 0;
        break;
    case 9:  /* Decomposition_HowlingHerald */
        bs20_set_reckless(boss, 1);
        bs20_anim(d, "Bs20_HowlingHerald", 0);
        d->shield = 1;  /* DamageHitInfo = HitShield */
        bs20_voice(boss, 1);
        break;
    case 10:  /* Decomposition_Howling: the scream (ReserveBootEffectHowling 0) */
        bs20_anim(d, "Bs20_Howling", 1);
        d->t = 0.5f;  /* HowlingDuration */
        d->howl = 1;
        break;
    case 12: {  /* Decomposition_Disappear */
        d->howl = 0;
        d->shield = 0;
        bs20_vanish(boss);
        d->demo_x = 0;
        d->after_warp = bs20_next_action(boss, 1);
        if (bs20_finished(boss)) return;
        if (d->after_warp != BS20_AN_GROUND_RAY && d->after_warp != BS20_AN_AIR_RAY) bs20_set_reckless(boss, 0);
        const int air = (d->after_warp == BS20_AN_AIR_DASH || d->after_warp == BS20_AN_AIR_RAY) &&
                        bs20_warp_air_count[bs20_index(boss)] > 0;
        bs20_enter(boss, player, air ? 15 : 13);
        return;
    }
    case 13: {  /* Decomposition_GroundStayBeforeAppear */
        const int i = bs20_index(boss), count = bs20_warp_ground_count[i];
        bs20_walking(boss);
        if (count) boss->y = bs20_warp_ground[i][bs05_rand(boss) % (unsigned)count];
        boss->z = d->ground;
        d->t = 1.0f;  /* DecompositionDisappearedDuration */
        break;
    }
    case 14:  /* Decomposition_GroundAppear */
        d->suspend_hit = 0.8f;  /* DecompositionSuspendHitDuration */
        bs20_face_player(boss, player, 0);
        bs20_appear(boss, 1);
        bs20_anim(d, d->reckless ? "Bs20_RecklessStay" : "Pl03_W00_Stay", 1);
        d->t = d->after_warp == BS20_AN_GROUND_DASH ? 0.5f : 0.0f;  /* StayTimeAfterDecompositionGroundDash / Ray */
        break;
    case 15: {  /* Decomposition_AirStayBeforeAppear */
        const int i = bs20_index(boss), count = bs20_warp_air_count[i];
        bs20_stay_air(boss);
        if (count) boss->y = bs20_warp_air[i][bs05_rand(boss) % (unsigned)count];
        boss->z = fmaxf(d->ground + 200, bs20_warp_air_z[i]);
        d->t = 1.0f;
        break;
    }
    case 16:  /* Decomposition_AirAppear */
        d->suspend_hit = 0.8f;
        bs20_face_player(boss, player, 0);
        bs20_appear(boss, 1);
        bs20_anim(d, "Bs20_RecklessStay", 1);
        d->t = 0;  /* StayTimeAfterDecompositionAir */
        break;
    case 17:  /* GroundDash_Loop */
        bs20_anim(d, "Pl03_W00_DashNormalLoop", 1);
        bs20_face_player(boss, player, 0);
        bs20_set_accel(d, boss->facing, 5300, 1500);  /* DashAccelTbl / DashSpeedMaxTbl */
        bs20_dash_effect(boss, 1);
        bs20_se(d, 1, boss);
        break;
    case 18:  /* GroundDash_AfterMissPlayer */
        d->t = 0.02f;  /* DashTimeToStartBrake */
        break;
    case 19:  /* GroundDash_Brake */
        bs20_dash_effect(boss, 0);
        bs20_face_player(boss, player, 0);
        bs20_anim(d, "Bs20_DashNormalbrake", 0);
        bs20_stop_accel(d, 3);  /* DashBrakeFrictionRate */
        d->brake_fx = 1;
        bs20_se(d, 2, boss);
        d->enable_counter = 1;
        break;
    case 20:  /* GroundDash_Stop */
        bs20_dash_effect(boss, 0);
        d->brake_fx = 0;
        bs20_stop(boss);
        bs20_anim(d, "Bs20_DashNormalStop", 0);
        d->anim_rate = 1.3f;  /* DashAnimPlayRateBrakeStopToReturn */
        d->enable_counter = 1;
        break;
    case 21: {  /* GroundDash_StayAfterAct */
        bs20_anim(d, "Bs20_DashNormalLoop", 1);
        d->enable_counter = 1;
        d->t = weak_rate * 0.2f;  /* StayTimeAfterGroundDash */
        /* IsExcuteAdditionalStayAfterDash: once in every three, + DashIncreaseStayTime */
        if (d->dash_stay_index == 0) {
            const int r = (int)(bs05_rand(boss) % 3u);
            for (int k = 0; k < 3; k++) d->dash_stay[k] = k == r;
        }
        if (d->dash_stay[d->dash_stay_index]) d->t += 0.8f;
        d->dash_stay_index = (d->dash_stay_index + 1) % 3;
        break;
    }
    case 22:  /* GroundDash_Return */
        bs20_anim(d, "Bs20_DashNormalReturn", 0);
        d->anim_rate = 1.3f;
        d->enable_counter = 1;
        break;
    case 23:  /* AirDash_JumpStart */
        bs20_anim(d, "Pl03_W00_JumpStart", 0);
        bs20_se(d, 0, boss);
        bs20_voice(boss, 0);
        d->t = 0.07f;  /* JumpStartTimeFromPlayAnimJumpStart */
        break;
    case 24:  /* AirDash_JumpUp: BS20StartJumpByTime(AirDashJumpTimeToReachTop 0.5) */
        bs20_face_player(boss, player, 0);
        bs20_anim(d, "Pl03_W00_JumpUp", 1);
        d->physics = 0;
        d->gravity_scale = 1;
        boss->vz = 2 * 0.5f * BS20_GRAVITY;
        bs20_set_accel(d, boss->facing, 8000, 2500);  /* AirDashJumpHorizontalAccel / SpeedMax */
        d->t = 0.5f;
        break;
    case 25:  /* AirDash_JumpTop */
        bs20_anim(d, "Pl03_W00_JumpTop", 0);
        break;
    case 26:  /* AirDash_AirStartBegin */
        bs20_stay_air(boss);
        bs20_face_player(boss, player, 0);
        d->air_start = 1;
        bs20_enter(boss, player, 27);
        return;
    case 27: {  /* AirDash_TopRoll */
        static const float roll[4] = {0.7f, 0.65f, 0.9f, 0.6f};  /* AirDashTopRollDurationTblNormal */
        bs20_anim(d, "Pl03_W00_DashNormalLoop", 1);
        bs20_stay_air(boss);
        bs20_dash_effect(boss, 1);
        d->t = roll[d->air_start & 3] - 0.3f;  /* - AirDashDashStartTimeFromAimTbl */
        break;
    }
    case 28: {  /* AirDash_AimPlayer: towards Beck, at least AirDashNormalizedZMax -0.45 down */
        if (bs20_check_battle_end(boss, player)) return;
        float dy = player->y - boss->y, dz = player->z + 64 - (boss->z + 60);
        const float len = sqrtf(dy * dy + dz * dz);
        dy = len > 0 ? dy / len : (float)boss->facing;
        dz = len > 0 ? dz / len : -1;
        if (dz > -0.45f) dz = -0.45f;
        const float aim_length = hypotf(dy, dz);
        d->move_dir[0] = dy / aim_length;
        d->move_dir[1] = dz / aim_length;
        bs20_face_player(boss, player, 0);
        d->t = 0.3f;
        break;
    }
    case 29:  /* AirDash_Dash: StartGravityFreeMoving */
        if (bs20_check_battle_end(boss, player)) return;
        d->physics = 2;
        boss->vy = boss->vz = 0;
        bs20_se(d, 1, boss);
        break;
    case 30:  /* AirDash_Falling */
        bs20_anim(d, "Pl03_W00_JumpDown", 1);
        bs20_dash_effect(boss, 0);
        d->physics = 0;
        d->gravity_scale = 1;
        break;
    case 31:  /* AirDash_Landing */
        bs20_dash_effect(boss, 0);
        bs20_face_player(boss, player, 0);
        bs20_anim(d, "Bs20_SwoopLandingStart", 0);
        bs20_stop(boss);
        bs20_walking(boss);
        d->enable_counter = 1;
        break;
    case 32:  /* AirDash_StayAfterAct */
        bs20_anim(d, "Bs20_SwoopLanding", 1);
        d->enable_counter = 1;
        d->t = weak_rate * 0.5f;  /* StayTimeAfterAirDash */
        if (d->dash_stay_index == 0) {
            const int r = (int)(bs05_rand(boss) % 3u);
            for (int k = 0; k < 3; k++) d->dash_stay[k] = k == r;
        }
        if (d->dash_stay[d->dash_stay_index]) d->t += 0.8f;
        d->dash_stay_index = (d->dash_stay_index + 1) % 3;
        break;
    case 33:  /* AirDash_Return */
        bs20_anim(d, "Bs20_SwoopLandingRise", 0);
        d->enable_counter = 1;
        break;
    case 34:  /* GroundRay_Herald */
        bs20_set_reckless(boss, 1);
        bs20_face_player(boss, player, 0);
        bs20_anim(d, "Bs20_GroundRayHerald", 0);
        if (!d->counter_attack) bs20_voice(boss, 2);
        break;
    case 35:  /* GroundRay_Omen */
        bs20_anim(d, "Bs20_GroundRayOmen", 0);
        break;
    case 36:  /* GroundRay_OmenLoop: LaserAngleDegreeTbl 180 / 0 */
        bs20_anim(d, "Bs20_GroundRayOmenLoop", 1);
        d->laser_angle = boss->facing < 0 ? 180.0f : 0.0f;
        d->laser = 1;
        bs20_laser_origin(boss);
        d->t = 0.8f;  /* GroundRayOmenTimeTbl */
        break;
    case 37:  /* GroundRay_Launch */
        d->ground_laser_fine_pending = d->encounter == 3;
        bs20_anim(d, "Bs20_GroundRayLaunch", 0);
        d->laser = 2;
        d->laser_t = laser_rate * 0.25f;  /* GroundRayHitDurationTbl */
        bs20_laser_origin(boss);
        bs20_laser_line(boss);
        memcpy(d->hit_wall, d->laser_to, sizeof(d->hit_wall));  /* CalcAndGetGroundLaserHitWallPos */
        d->hit_wall_t = d->laser_t;
        boss->vy = -boss->facing * 600.0f;  /* GroundRayKnockbackInitVelocityY */
        bs20_stop_accel(d, 3);
        d->brake_fx = 1;
        bs20_se(d, 3, boss);
        bs20_se(d, 2, boss);
        break;
    case 38:  /* GroundRay_Return */
        d->brake_fx = 0;
        bs20_anim(d, "Bs20_GroundRayReturn", 0);
        break;
    case 39:  /* AirRay_Herald */
        bs20_set_reckless(boss, 1);
        bs20_stay_air(boss);
        bs20_face_player(boss, player, 0);
        bs20_anim(d, "Bs20_AirRayHerald", 0);
        bs20_voice(boss, 2);
        break;
    case 40:
        bs20_anim(d, "Bs20_AirRayOmen", 0);
        break;
    case 41:  /* AirRay_OmenLoop: 240 / 300 */
        bs20_anim(d, "Bs20_AirRayOmenLoop", 1);
        d->laser_angle = boss->facing < 0 ? 240.0f : 300.0f;
        d->laser = 1;
        bs20_laser_origin(boss);
        d->t = 0.6f;  /* AirRayOmenTimeTbl */
        break;
    case 42:  /* AirRay_Launch */
        bs20_anim(d, "Bs20_AirRayLaunch", 0);
        d->laser = 2;
        d->laser_t = laser_rate * 0.3f;  /* AirRayHitDurationTbl */
        d->ground_laser_fine_pending = 0;
        bs20_laser_origin(boss);
        bs20_se(d, 3, boss);
        bs20_boot_waves(boss);
        if (d->encounter == 2) {  /* StartBootAirRayWaterSplash: zk52_pop on the water, Water_Splash */
            const float y = bs20_laser_floor_y(boss, d->water_z);
            bs20_fx(d, "zk52_pop", boss->plane_x, y, d->water_z);
            if (d->se_count < BS20_EVENTS) {
                bs20_se(d, 5, boss);
                d->se_pos[d->se_count - 1][1] = y;
            }
        }
        break;
    case 43:
        bs20_anim(d, "Bs20_AirRayReturn", 0);
        break;
    case 44:  /* AirRay_Falling */
        bs20_set_reckless(boss, 0);
        d->physics = 0;
        d->gravity_scale = 1;
        bs20_anim(d, "Pl03_W00_JumpDown", 1);
        break;
    case 45:  /* AirRay_Landing */
        bs20_face_player(boss, player, 0);
        bs20_anim(d, "Pl03_W00_JumpLanding", 0);
        bs20_stop(boss);
        bs20_walking(boss);
        break;
    case 46:  /* Claw_Run */
        bs20_face_player(boss, player, 0);
        bs20_anim(d, "Pl03_W00_Run", 1);
        bs20_walking(boss);
        bs20_set_accel(d, boss->facing, 10000, 1000);  /* ClawRunAccellTbl / ClawRunSpeedMaxTbl */
        d->t = 0.84f;  /* ClawRunDuration */
        if (!d->counter_attack) bs20_voice(boss, 3);
        break;
    case 47:
        d->t = 0.08f;  /* ClawPreAttackTimeTbl */
        break;
    case 48:  /* Claw_Attack: pl03_Claw(_R), MN9Shell_Bs20Claw after ClawStartTimeBootHit */
        bs20_stop(boss);
        bs20_anim(d, "Pl03_W00_AttackNormal", 0);
        d->claw_fx = 1;
        bs20_se(d, 8, boss);
        d->claw_boot = 0.06f;
        d->claw_done = 0;
        break;
    case 49:
        d->claw_fx = 0;
        bs20_anim(d, "Pl03_W00_AttackNormalReturn", 0);
        break;
    case 51:  /* Counter_Disappear */
        bs20_voice(boss, 5);
        bs20_vanish(boss);
        bs20_enter(boss, player, (bs05_rand(boss) & 1u) ? 54 : 52);
        return;
    case 52:
    case 54:
        d->t = 0.4f;  /* CounterDisappearDurationTbl */
        if (n == 54) bs20_stay_air(boss);
        break;
    case 53: {  /* Counter_GroundAppear: CounterGroundDistanceFromPlayer 300 in front of / behind Beck */
        bs20_walking(boss);
        const float left = player->y - 300, right = player->y + 300;
        float y = boss->y;
        const int ok_left = left - BS20_RADIUS > d->walls[0], ok_right = right + BS20_RADIUS < d->walls[1];
        if (player->facing < 0) y = ok_right ? right : ok_left ? left : boss->y;
        else y = ok_left ? left : ok_right ? right : boss->y;
        boss->y = y;
        boss->z = d->ground;
        bs20_face_player(boss, player, 0);
        bs20_appear(boss, 1);
        bs20_anim(d, d->reckless ? "Bs20_RecklessStay" : "Pl03_W00_Stay", 1);
        d->after_warp = BS20_AN_CLAW;  /* Normal: always the claw */
        d->t = 0.6f;  /* StayTimeAfterCounterGroundClaw */
        break;
    }
    case 55:  /* Counter_AirAppear: CounterAirDistanceFromPlayer 500 over Beck */
        boss->y = fmaxf(d->walls[0] + BS20_RADIUS, fminf(d->walls[1] - BS20_RADIUS, player->y));
        boss->z = player->z + 500;
        bs20_face_player(boss, player, 0);
        bs20_appear(boss, 1);
        bs20_anim(d, "Bs20_RecklessStay", 1);
        d->t = 0;  /* StayTimeAfterCounterAir */
        break;
    case 56:  /* ExModeDemo_Disappear */
        d->counter_checked = d->enable_counter = d->counter_attack = 0;
        bs20_vanish(boss);
        bs20_enter(boss, player, 57);
        return;
    case 57:  /* ExModeDemo_StayBeforeAppear: BS20_1_ExModeDemoProvocationPos (deep in the background) */
        d->demo_x = -1200;
        boss->y = 65344.43f;
        boss->z = 115;  /* BS20_1_ExModeDemoProvocationPos.Z - cylinder half height */
        d->t = 1.0f;
        break;
    case 58:  /* ExModeDemo_Appear */
        boss->facing = -1;
        bs20_appear(boss, 0);
        bs20_anim(d, "Bs20_ProvocationOut", 1);
        d->t = 1.0f;  /* ProvocationOutAnimTime */
        break;
    case 59:
        bs20_anim(d, "Bs20_ProvocationOmen", 0);
        bs20_voice(boss, 4);
        break;
    case 60:
        bs20_anim(d, "Bs20_ProvocationLoop", 1);
        d->t = 0.6f;  /* ProvocationLoopAnimTime */
        break;
    case 61:
        bs20_anim(d, "Bs20_ProvocationReturn", 0);
        break;
    case 62:  /* PlayerDead_Disappear */
        d->weak = 0;
        bs20_dash_effect(boss, 0);
        bs20_stop_laser(boss);
        d->brake_fx = d->claw_fx = d->howl = d->shield = 0;
        bs20_clear_ground_attacks(d);
        bs20_vanish(boss);
        bs20_enter(boss, player, 63);
        return;
    case 63:  /* PlayerDead_StayBeforeAppear */
        d->demo_x = 0;
        bs20_walking(boss);
        boss->y = d->spawn[0];
        boss->z = d->spawn[1] + 10;
        d->t = 0.2f;  /* PlayerDeadDisappearDuration */
        break;
    case 64:  /* PlayerDead_Appear */
        boss->facing = -1;
        bs20_set_reckless(boss, 0);
        bs20_appear(boss, 0);
        bs20_anim(d, "Bs20_Demo_HowlingHerald_G", 0);
        break;
    case 66:  /* PlayerDead_Howling */
        bs20_anim(d, "Bs20_Howling", 1);
        d->howl = 1;
        break;
    case 1:  /* StateResorption */
        d->enable_counter = d->counter_checked = d->counter_attack = 0;
        bs20_knockback(boss, d->damage_seq);
        bs20_anim(d, d->damage_seq ? "PL03_W00_DamageFront" : "PL03_W00_DamageBack", 0);
        bs20_voice(boss, d->after_turn ? 7 : 6);  /* ResorptionOnStartEx when ExMode follows */
        bs20_dash_effect(boss, 0);
        bs20_stop_laser(boss);
        d->brake_fx = d->claw_fx = d->howl = 0;
        d->hidden = 0;
        break;
    case 67:  /* EscapeByDamage_Start */
        bs20_knockback(boss, boss->facing * d->hit_back_dir < 0 ? 0 : 1);
        bs20_anim(d, "PL03_W00_DamageFront", 0);
        bs20_voice(boss, d->encounter == 1 ? 8 : 9);  /* PlayVoiceDying */
        bs20_dash_effect(boss, 0);
        bs20_stop_laser(boss);
        d->brake_fx = d->claw_fx = d->howl = d->shield = 0;
        d->hidden = 0;
        boss->slow_t = BS20_ESCAPE_SLOW_TIME;
        break;
    case 2:  /* BossBeforeDying (the forced battles): BeginBattleEnd StartVanishing */
        bs20_dash_effect(boss, 0);
        bs20_stop_laser(boss);
        d->brake_fx = d->claw_fx = d->howl = d->shield = 0;
        bs20_clear_ground_attacks(d);
        d->scene = d->encounter == 1 ? BS20_SCENE_MB1_OUTRO : BS20_SCENE_MB2_OUTRO;
        d->scene_step = 0;
        d->scene_t = 0;
        bs20_vanish(boss);
        break;
    default:
        break;
    }
}

/* MN9Bs20_1Pawn.StartExMode */
static inline void bs20_start_ex(BossBs05 *boss, const Player *player) {
    Bs20Data *d = &boss->d20;
    d->alpha = d->beta = d->ex_flag = 1;
    boss->ex_mode = 1;
    bs20_setup_patterns(boss, 1);
    bs20_enter(boss, player, 56);
}

/* ChkCanExcuteCounter / ExcuteCounter (TakeDamage, ExMode only) */
static inline void bs20_counter_check(BossBs05 *boss, const Player *player) {
    Bs20Data *d = &boss->d20;
    if (!d->ex_flag || !d->enable_counter || d->counter_checked || d->weak) return;
    d->counter_checked = 1;
    if ((int)(bs05_rand(boss) % 100u) >= 40) return;  /* CounterExcutePercentageTbl */
    int slot = -1;
    for (int k = 0; k < 2; k++)
        if (!d->counter_history[k]) { slot = k; break; }
    if (slot < 0) {
        d->counter_history[0] = d->counter_history[1] = 0;
        return;
    }
    d->counter_history[d->counter_index] = 1;
    d->counter_index = (d->counter_index + 1) % 2;
    d->counter_checked = d->enable_counter = 0;
    d->counter_attack = 1;
    bs20_set_reckless(boss, 0);
    bs20_enter(boss, player, 51);
}

/* ---- damage ---- */

static inline int bs20_hittable_with_combo(const BossBs05 *boss, int followup) {
    const Bs20Data *d = &boss->d20;
    return boss->state != BS05_INTRO && boss->state != BS05_DYING && boss->state != BS05_DEAD && !d->hidden &&
           !d->no_hit && d->scene == BS20_SCENE_NONE && boss->state != BS20_S(67) && boss->state != BS20_S(1) &&
           (boss->invincible <= 0 || followup);
}

static inline int bs20_hittable(const BossBs05 *boss) {
    return bs20_hittable_with_combo(boss, 0);
}

static inline void bs20_box(const BossBs05 *boss, float box[4]) {
    box[0] = boss->y - BS20_RADIUS - 10;
    box[1] = boss->z;
    box[2] = boss->y + BS20_RADIUS + 10;
    box[3] = boss->z + BS20_HEIGHT + 10;
}

/* TakeDamage: AttackKindDamageRate (boss_rates.h, applied by the callers) into WeakenAccumulationDamage; the forced battles end once it reaches
   Health (StateEscapeByDamage); at WeakenThreshold the stage boss is weakened. */
static inline void bs20_damage(BossBs05 *boss, const Player *player, float amount, float from_y, int health, int followup) {
    Bs20Data *d = &boss->d20;
    if (!bs20_hittable_with_combo(boss, followup) || d->shield) return;
    d->hit_back_dir = from_y - boss->y < 0 ? 1 : -1;
    boss->flash = .08f;
    boss->invincible = 0.3f;  /* HitController.SetDamageInvincible */
    if (d->weak) return;
    boss->weaken += amount;
    const float threshold = d->encounter < 3 ? 999.0f : BS20_WEAKEN;
    if (boss->weaken >= threshold || boss->weaken >= health) {
        boss->weaken = fminf(boss->weaken, fminf(threshold, (float)health));
        if (d->encounter < 3) {
            bs20_enter(boss, player, 67);
            return;
        }
        d->weak = 1;
        boss->weak_t = 0;
        d->heal_t = 3.0f;  /* HealWeakenDamageFirstTime */
        return;
    }
    if (d->encounter == 3) bs20_counter_check(boss, player);
}

static inline void bs20_shots(BossBs05 *boss, Player *player, int health) {
    Bs20Data *d = &boss->d20;
    float box[4];
    bs20_box(boss, box);
    if (bs20_hittable(boss) && !d->shield) player_add_ray_boss_target(player, PLAYER_TARGET_BOSS, box);
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        Shot *shot = &player->shots[index];
        if (!player_shot_can_contact(shot)) { boss->shot_hits &= ~(UINT64_C(1) << index); continue; }
        if (d->hidden || boss->state == BS05_INTRO || d->scene != BS20_SCENE_NONE) continue;
        if (shot->kind != SHOT_BUSTER) {
            const int damage = player_shot_boss_part(player, index, box, 20.0f, PLAYER_TARGET_BOSS, !d->shield);
            if (damage) bs20_damage(boss, player, boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS20, player, shot)),
                                    shot->pos[1], health, shot->blast_followup == PLAYER_TARGET_BOSS);
            continue;
        }
        if (!shot->swept || (boss->shot_hits >> index & 1u) || !player_shot_before_wall(shot, box)) continue;
        if (fmaxf(shot->previous_y, shot->pos[1]) < box[0] - 20 || fminf(shot->previous_y, shot->pos[1]) > box[2] + 20 ||
            shot->pos[2] < box[1] - 20 || shot->pos[2] > box[3] + 20) continue;
        const float entry = shot->dir > 0 ? box[0] : box[2];
        if (shot->powered && !d->shield) {
            boss->shot_hits |= UINT64_C(1) << index;
            player_shot_impact(player, index, entry, shot->pos[2]);
        } else {
            shot->pos[1] = entry;
            player_shot_hit(player, index);
        }
        bs20_damage(boss, player, boss_scaled_damage(player_shot_damage(shot), boss_shot_rate(&BOSS_RATES_BS20, player, shot)),
                    shot->pos[1], health, 0);
    }
    float attack[4];
    if (!player->attack.boss_hit && player_attack_box(player, attack) && attack[0] <= box[2] && attack[2] >= box[0] &&
        attack[1] <= box[3] && attack[3] >= box[1] && bs20_hittable(boss)) {
        player->attack.boss_hit = 1;
        bs20_damage(boss, player, boss_scaled_damage(player_attack_damage(player), boss_attack_rate(&BOSS_RATES_BS20, player)),
                    player->y, health, 0);
        if (!d->shield) player_boss_attack_struck(player, PLAYER_TARGET_BOSS, box);
        if (!d->weak && boss->state != BS20_S(67)) player_ray_tackle_bump(player);
    }
}

/* ---- the stage ---- */

static inline uint64_t bs20_camera_touch_zones(const Camera *cam) {
    /* The deployed walls let Beck's centre move just outside MN9CameraLimits_1;
       his cylinder still touches it until he leaves the arena. */
    for (unsigned i = 0; i < cam->zone_count && i < 64; i++) {
        const float *box = cam->zones[i].box;
        if (fabsf(box[0] - 38184) < 1 && fabsf(box[2] - 39976) < 1) return UINT64_C(1) << i;
    }
    return 0;
}

static inline void bs20_walls(BossBs05 *boss, const CollisionGrid *grid, const Level *level, float from_y,
                              float left, float right) {
    Bs20Data *d = &boss->d20;
    const float z = d->ground + 60;
    const float l = collide_side(grid, level, z, from_y, left - 400);
    const float r = collide_side(grid, level, z, from_y, right + 400);
    d->walls[0] = l > left - 399 ? fmaxf(l, left) : left;
    d->walls[1] = r < right + 399 ? fminf(r, right) : right;
}

static inline int bs20_encounter_at(const Player *player, int progress) {
    const float feet = player->z;
    if (!(progress & 1) && fabsf(player->y - BS20_MB1_TRIGGER_Y) <= BS20_MB1_TRIGGER_R + 34 && feet < 300) return 1;
    if (!(progress & 2) && fabsf(player->y - BS20_MB2_TRIGGER_Y) <= BS20_MB2_TRIGGER_R + 34 && feet < 400) return 2;
    if (fabsf(player->y - BS20_LAST_TRIGGER_Y) <= 120 && feet > BS20_LAST_TRIGGER_Z - 200)
        return 3;
    return 0;
}

static inline int bs20_can_enter(const BossBs05 *boss, const Player *player) {
    return bs20_encounter_at(player, boss->d20.progress) != 0;
}

static inline void bs20_mb1_door_update(BossBs05 *boss, AudioMixer *mixer, float length, float dt) {
    Bs20Data *d = &boss->d20;
    if (boss->state == BS05_IDLE || d->encounter != 1) {
        d->mb1_door_t = 0;
        d->mb1_door_open = 0;
        return;
    }
    const int open = boss->state == BS05_INTRO && boss->walk_in;
    if (open != d->mb1_door_open) {
        if (mixer && !(d->mb1_door_t > 0 && d->mb1_door_t < length))
            audio_play(mixer, audio_find_cue(mixer->bank, open ? "door_move" : "door_close"), 1);
        d->mb1_door_open = open;
    }
    d->mb1_door_t = fminf(length, fmaxf(0, d->mb1_door_t + (open ? dt : -dt)));
}

static inline int bs20_scripted_walk(const BossBs05 *boss) {
    const Bs20Data *d = &boss->d20;
    return (boss->state == BS05_INTRO && d->scene == BS20_SCENE_MB_INTRO &&
            d->scene_step == (d->encounter == 1 ? BS20_MB1_ENTER_WALK : BS20_MB2_ENTER_WALK)) ||
           (d->scene == BS20_SCENE_MB1_OUTRO && d->scene_step == BS20_MB1_EXIT_WALK);
}

static inline void bs20_mb1_door_pose(const BossBs05 *boss, float plane_x, float length, float *t, float model[12]) {
    *t = fminf(boss->d20.mb1_door_t, fmaxf(0, length - 1e-4f));
    const float at[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, plane_x, BS20_MB1_GATE_Y, BS20_MB1_GATE_Z};
    memcpy(model, at, sizeof(at));
}

static inline void bs20_init_stage(BossBs05 *boss, const CollisionGrid *grid, const Level *level,
                                   const AudioBank *bank, const Player *player) {
    const int progress = boss->d20.progress;
    const int encounter = bs20_encounter_at(player, progress);
    static const float spawn[3] = {BS20_MB1_BOSS_Y, BS20_MB2_BOSS_Y, BS20_LAST_BOSS_Y};
    const float y = spawn[encounter ? encounter - 1 : 0];
    float ground = collide_down(grid, level, y, 400.0f, -600.0f);
    if (!COLLIDE_HIT_GROUND(ground)) ground = encounter == 2 ? -90.0f : -126.0f;
    const float arena[4] = {encounter == 1 ? BS20_MB1_GATE_Y : encounter == 2 ? BS20_MB2_WALL_L : 64700.0f, ground,
                            encounter == 1 ? 4900.0f : encounter == 2 ? BS20_MB2_WALL_R : 66000.0f, ground + 1400};
    bs05_init(boss, level->plane_x, arena, y, bank);
    boss->ray = 1;
    boss->level = level;
    Bs20Data *d = &boss->d20;
    d->progress = progress;
    d->encounter = encounter ? encounter : 3;
    d->ground = d->ground_start = ground;
    d->water_z = BS20_MB2_WATER_Z;
    d->spawn[0] = y;
    d->spawn[1] = ground;
    if (d->encounter == 1) bs20_walls(boss, grid, level, y, BS20_MB1_WALL_L, 4900.0f);
    else if (d->encounter == 2) d->walls[0] = BS20_MB2_WALL_L, d->walls[1] = BS20_MB2_WALL_R;
    else bs20_walls(boss, grid, level, y, 64700.0f, 66000.0f);
    boss->arena[0] = d->walls[0];
    boss->arena[2] = d->walls[1];
    d->battle_time = BS20_BATTLE_TIME;
    d->reckless = d->encounter < 3;  /* bReckless / bAlwaysReckless */
    d->voice = NULL;
    d->runaway_fx = d->dash_fx_h = d->brake_fx_h = d->scream_fx_h = d->laser_fx_h = d->omen_fx_h = -1;
    d->hit_wall_fx_h = d->claw_fx_h = d->demo_beam_fx = d->demo_floor_fx = d->demo_xel_fx = -1;
    for (int k = 0; k < BS20_WAVES; k++) d->wave_fx[k] = -1, d->wave_t[k] = -1;
    d->music_track = -1;
    boss->music = -1;  /* bs20_music picks the tracks */
    d->anim = d->encounter == 3 ? "Bs20_Demo_PCControl" : "Bs20_Demo_Stay";
    d->anim_loop = 1;
    d->anim_rate = 1;
    d->gravity_scale = 1;
    boss->facing = d->encounter == 3 ? 1 : -1;
    d->scene = d->encounter == 3 ? BS20_SCENE_LAST_INTRO : BS20_SCENE_MB_INTRO;
    if (d->encounter == 1) {
        d->anim = "Bs20_RecklessStay";
        boss->facing = 1;
        d->scene_step = BS20_MB1_ENTER_WAIT;
        d->hidden = d->no_hit = 1;
        boss->walk_in = 1;
    } else if (d->encounter == 2) {
        d->anim = "Bs20_RecklessStay";
        boss->facing = 1;
        d->hidden = d->no_hit = 1;
        d->scene_step = BS20_MB2_ENTER_WAIT;
    }
    boss->card_t = 0;  /* Appearance2 starts with the card camera (CamInterp_4) */
    bs20_setup_patterns(boss, 0);
}

/* --boss-fight: straight into the battle of the encounter Beck stands at (walls closed, no scene). */
static inline void bs20_warp(BossBs05 *boss, Player *player, float y, float z);
static inline void bs20_debug_fight(BossBs05 *boss, Player *player, Crates *crates, CollisionGrid *grid) {
    Bs20Data *d = &boss->d20;
    bs20_warp(boss, player,
              d->encounter == 1   ? BS20_MB1_BECK_Y
              : d->encounter == 2 ? BS20_MB2_BECK_Y
                                  : BS20_LAST_BECK_Y,
              d->ground);
    d->scene = BS20_SCENE_NONE;
    d->hidden = d->no_hit = 0;
    boss->walk_in = 0;
    if (d->encounter == 1) boss->facing = -1;
    boss->y = d->spawn[0];
    boss->z = d->ground;
    boss->state = BS20_S(5);
    d->t = 0.5f;
    boss->crates = crates;
    boss->grid = grid;
    if (crates) {
        const float walls[2][4] = {{d->walls[0] - 64, d->ground - 400, d->walls[0], d->ground + 2000},
                                   {d->walls[1], d->ground - 400, d->walls[1] + 64, d->ground + 2000}};
        crates_set_walls(crates, grid, walls, 2);
    }
}

/* The shell traces its full length; the wall/floor clipping is for the impact effects. */
static inline int bs20_laser_touches(const Bs20Data *d, const float box[4]) {
    const float a = d->laser_angle * 0.0174533f;
    const float y = d->laser_from[1], z = d->laser_from[2];
    const float expanded[4] = {box[0] - BS20_LASER_WIDTH, box[1] - BS20_LASER_WIDTH,
                               box[2] + BS20_LASER_WIDTH, box[3] + BS20_LASER_WIDTH};
    return boss_segment_hit(y, z, y + cosf(a) * BS20_LASER_LENGTH, z + sinf(a) * BS20_LASER_LENGTH, expanded);
}

/* Hits on Beck: touching her, the laser, shock waves, the claw. */
static inline void bs20_hurt(BossBs05 *boss, Player *player, float dt) {
    Bs20Data *d = &boss->d20;
    float pb[4];
    player_box(player, pb);
    const int vulnerable = player_vulnerable(player);
    if (d->laser == 2) {
        bs20_laser_line(boss);
        const int touches = player->dead_time <= 0 && bs20_laser_touches(d, pb);
        if (d->ground_laser_fine_pending &&
            (touches || player->dead_time > 0 || (player->y - boss->y) * boss->facing >= 0 ||
             (pb[1] + pb[3]) * 0.5f - d->ground > 100))
            d->ground_laser_fine_pending = 0;
        if ((d->laser_t -= dt) <= 0) {
            if (d->ground_laser_fine_pending) d->fine_play++;
            bs20_stop_laser(boss);
        }
        if (touches && vulnerable) {
            player_hurt_combat(player, BS20_DAMAGE, boss->y);
            return;
        }
    }
    if (!vulnerable) return;
    for (int k = 0; k < BS20_WAVES; k++)
        if (d->wave_t[k] >= 0 && d->wave_t[k] < 0.2f && !d->wave_hit[k] && pb[0] < d->wave_y[k] + BS20_WAVE_RADIUS &&
            pb[2] > d->wave_y[k] - BS20_WAVE_RADIUS && pb[1] < d->ground + BS20_WAVE_HEIGHT) {
            d->wave_hit[k] = 1;
            player_hurt_combat(player, BS20_DAMAGE, d->wave_y[k]);
            return;
        }
    if (d->claw_life > 0 && pb[0] < d->claw_pos[0] + BS20_CLAW_RADIUS && pb[2] > d->claw_pos[0] - BS20_CLAW_RADIUS &&
        pb[1] < d->claw_pos[1] + BS20_CLAW_HEIGHT && pb[3] > d->claw_pos[1] - BS20_CLAW_HEIGHT) {
        player_hurt_combat(player, BS20_DAMAGE, boss->y);
        return;
    }
    if (d->hidden || d->no_hit || d->suspend_hit > 0 || d->scene != BS20_SCENE_NONE || boss->state == BS05_INTRO ||
        boss->state == BS05_DYING || boss->state == BS05_DEAD || d->weak || boss->state == BS20_S(1) ||
        boss->state == BS20_S(67))
        return;
    /* the dash's CheckHitPlayerSphere(DashHitRadius) or the body */
    const int air_dash = boss->state >= BS20_S(27) && boss->state <= BS20_S(29);
    if (air_dash) {
        const float dy = (pb[0] + pb[2]) * 0.5f - boss->y, dz = (pb[1] + pb[3]) * 0.5f - (boss->z + 30);
        if (dy * dy + dz * dz <= (BS20_DASH_HIT + 34) * (BS20_DASH_HIT + 34)) player_hurt_combat(player, BS20_DAMAGE, boss->y);
        return;
    }
    float box[4];
    bs20_box(boss, box);
    if (pb[0] < box[2] - 10 && pb[2] > box[0] + 10 && pb[1] < box[3] - 10 && pb[3] > box[1])
        player_hurt_combat(player, BS20_DAMAGE, boss->y);
}

static inline void bs20_begin_defeat(BossBs05 *boss, int *health) {
    Bs20Data *d = &boss->d20;
    *health = 0;
    boss->xel_life = 0;
    boss->weaken = 0;
    bs20_dash_effect(boss, 0);
    bs20_stop_laser(boss);
    d->brake_fx = d->claw_fx = d->howl = d->shield = d->weak = 0;
    d->reckless = 0;
    bs20_knockback(boss, d->damage_seq);
    bs20_anim(d, d->damage_seq ? "PL03_W00_DamageFront" : "PL03_W00_DamageBack", 0);
    bs05_state(boss, BS05_DYING);
}

/* Apply a confirmed absorb. StateResorption leads to EX at half health. */
static inline void bs20_resorb(BossBs05 *boss, const Player *player, int *health) {
    Bs20Data *d = &boss->d20;
    boss->absorb_level = enemy_resorption_level(boss->weak_t);
    boss->absorb_pos[0] = boss->plane_x;
    boss->absorb_pos[1] = boss->y;
    boss->absorb_pos[2] = boss->z + 60;
    boss->slow_delay = .01f;
    if (d->dash_fx && boss->vy != 0) d->fine_play++;  /* NotifyResorption: absorbed mid-dash, AcquireFinePlay(1) */
    d->weak = 0;
    d->damage_seq = player->vy * boss->facing > 0 ? 0 : 1;  /* IsKnockbackDirectionFront */
    if (*health - (int)boss->weaken > 0) {
        *health -= (int)boss->weaken;
        d->after_turn = !d->ex_flag && *health <= BS20_HEALTH / 2;
        memcpy(boss->xel_pos, boss->absorb_pos, sizeof(boss->xel_pos));
        boss->xel_life = 3;
        boss->xel_speed = 0;
        boss->weaken = 0;
        boss->invincible = 0.5f;
        bs20_enter(boss, player, 1);
    } else bs20_begin_defeat(boss, health);
}

static inline int bs20_absorb(BossBs05 *boss, Player *player, int *health) {
    const Bs20Data *d = &boss->d20;
    if (!d->weak || d->hidden || boss->state == BS05_DYING || player->dead_time > 0) return 0;
    float pb[4], box[4];
    player_box(player, pb);
    bs20_box(boss, box);
    if (!(player->dashing || player->swept_dash || player->swoop == SWOOP_DIVE) || pb[1] >= box[3] || pb[3] <= box[1] ||
        pb[0] >= box[2] + 200 || pb[2] <= box[0] - 200)
        return 0;
    bs20_resorb(boss, player, health);
    return 1;
}

/* The streamed Map16_Warehouse_Before / _After levels (level movers): the intact floor until MB1 burns the hole. */
static inline void bs20_warehouse(Level *level, int broken) {
    const int before = level_mover_find(level, "Warehouse_Before"), after = level_mover_find(level, "Warehouse_After");
    if (before < 0 || after < 0 || (level->mover_state[before].destroyed == broken && level->mover_state[after].hidden == !broken))
        return;
    level->mover_state[before].destroyed = broken;
    level->mover_state[after].hidden = !broken;
    level_movers_update(level);
}

/* The scenes' SeqAct_Teleport to a named mark. */
static inline void bs20_warp(BossBs05 *boss, Player *player, float y, float z) {
    player->y = player->previous_y = y;
    player->z = player->previous_z = z;
    player->vy = player->vz = 0;
    player->dashing = player->swoop = player->hang = 0;
    player->ladder = -1;
    player->facing = boss->d20.spawn[0] >= y ? 1 : -1;
    memset(&player->attack, 0, sizeof(player->attack));
    player_add_event(player, PEV_WARP, player->y, player->z, boss->plane_x);
}

static inline int bs20_mb1_outro(const BossBs05 *boss) {
    return boss->ray && boss->d20.scene == BS20_SCENE_MB1_OUTRO && boss->state != BS05_IDLE;
}

static inline int bs20_mb1_beam(const BossBs05 *boss) {
    const int step = boss->d20.scene_step;
    return bs20_mb1_outro(boss) && (step == BS20_MB1_BEAM || step == BS20_MB1_WHITE_OUT);
}

static inline int bs20_mb2_outro(const BossBs05 *boss) {
    return boss->ray && boss->d20.scene == BS20_SCENE_MB2_OUTRO && boss->state != BS05_IDLE;
}

static inline void bs20_mb1_step(Bs20Data *d, int step) {
    d->scene_step = step;
    d->scene_t = 0;
}

static inline float bs20_mb1_fade(const BossBs05 *boss, int white) {
    if (!bs20_mb1_outro(boss)) return 0;
    const Bs20Data *d = &boss->d20;
    const float t = fminf(1, d->scene_t / BS20_MB1_FADE_TIME);
    if (white) {
        switch (d->scene_step) {
        case BS20_MB1_WHITE_OUT: case BS20_MB1_SKIP_FADE: return t;
        case BS20_MB1_REVEAL: case BS20_MB1_SKIP_REVEAL: {
            const float hold = d->scene_step == BS20_MB1_REVEAL ? BS20_MB1_REVEAL_HOLD : .5f;
            return 1 - fminf(1, fmaxf(0, d->scene_t - hold) / BS20_MB1_FADE_TIME);
        }
        default: return 0;
        }
    }
    switch (d->scene_step) {
    case BS20_MB1_FADE_OUT: case BS20_MB1_EXIT_FADE: return t;
    case BS20_MB1_RESET: case BS20_MB1_BLACK: case BS20_MB1_EXIT_BLACK: return 1;
    case BS20_MB1_FADE_IN: case BS20_MB1_EXIT_REVEAL: return 1 - t;
    default: return 0;
    }
}

static inline int bs20_mb1_outro_skip(BossBs05 *boss) {
    Bs20Data *d = &boss->d20;
    if (!bs20_mb1_outro(boss)) return 0;
    const int before_break = d->scene_step >= BS20_MB1_STANDOFF && d->scene_step < BS20_MB1_WHITE_OUT;
    const int after_break = (d->scene_step == BS20_MB1_REVEAL && d->scene_t >= 3) ||
                            (d->scene_step >= BS20_MB1_JUMP && d->scene_step <= BS20_MB1_EXIT_WALK);
    if (!before_break && !after_break) return 0;
    d->howl = 0;
    bs20_mb1_step(d, BS20_MB1_SKIP_FADE);
    return 1;
}

static inline void bs20_mb1_transfer(BossBs05 *boss, Player *player, float z) {
    bs20_warp(boss, player, BS20_MB1_EXIT_Y, z);
    player->facing = 1;
    player->grounded = 0;
    if (boss->crates) crates_set_walls(boss->crates, boss->grid, NULL, 0);
}

/* Sequence_13: reset under black, break the floor under white, then return Beck to the route below. */
static inline float bs20_mb1_model_x(const BossBs05 *boss);

static inline void bs20_mb1_outro_update(BossBs05 *boss, Player *player, AudioMixer *mixer, float dt) {
    Bs20Data *d = &boss->d20;
    switch (d->scene_step) {
    case BS20_MB1_END_WAIT:
        if (d->scene_t >= 1) bs20_mb1_step(d, BS20_MB1_FADE_OUT);
        break;
    case BS20_MB1_FADE_OUT:
        if (d->scene_t < BS20_MB1_FADE_TIME) break;
        player_clear_projectiles(player);
        bs20_mb1_step(d, BS20_MB1_RESET);
        break;
    case BS20_MB1_RESET:
        if (d->scene_t < .5f) break;
        bs20_warp(boss, player, BS20_MB1_BECK_Y, d->ground);
        bs20_stay_air(boss);
        boss->y = BS20_MB1_BOSS_Y;
        boss->z = d->ground;
        boss->facing = -1;
        d->no_hit = 1;
        bs20_anim(d, "Bs20_RecklessStay", 1);
        bs20_mb1_step(d, BS20_MB1_BLACK);
        break;
    case BS20_MB1_BLACK:
        if (d->scene_t >= .5f) bs20_mb1_step(d, BS20_MB1_FADE_IN);
        break;
    case BS20_MB1_FADE_IN:
        if (d->scene_t < BS20_MB1_FADE_TIME) break;
        bs20_appear(boss, 0);
        bs20_mb1_step(d, BS20_MB1_STANDOFF);
        break;
    case BS20_MB1_STANDOFF:
        if (d->scene_t >= 2.0f) {
            bs20_vanish(boss);
            boss->y = BS20_MB1_LASER_Y;
            boss->z = BS20_MB1_LASER_Z;
            bs20_mb1_step(d, BS20_MB1_VANISH);
        }
        break;
    case BS20_MB1_VANISH:
        if (d->scene_t < 1.0f) break; /* BS20Demo1_DestroyGround_DisappearDuration */
        d->hidden = 0;
        bs20_fx(d, "bs20_appearance", boss->plane_x + BS20_MB1_LASER_X, boss->y, boss->z + 60);
        bs20_se(d, 7, boss);
        bs20_anim(d, "Bs20_AirRayHerald", 0);
        bs20_mb1_step(d, BS20_MB1_LASER_HERALD);
        break;
    case BS20_MB1_LASER_HERALD:
        if (!bs20_anim_done(boss, .167f)) break;
        bs20_anim(d, "Bs20_AirRayOmen", 0);
        bs20_mb1_step(d, BS20_MB1_LASER_OMEN);
        break;
    case BS20_MB1_LASER_OMEN: {
        if (!bs20_anim_done(boss, .267f)) break;
        bs20_anim(d, "Bs20_AirRayOmenLoop", 1);
        bs20_se(d, 15, boss);
        const float x = boss->plane_x + BS20_MB1_LASER_X;
        float mouth[3] = {x, boss->y, boss->z + 60};
        if (boss->d6.model) {
            bs20_socket_at(boss, x, "Mouth", mouth);
            mouth[2] -= 5;
        }
        /* The shell samples the OmenLoop mouth once; it is not attached to the animated socket. */
        bs20_fx(d, "bs20_laser_demo", mouth[0], mouth[1], mouth[2]);
        bs20_mb1_step(d, BS20_MB1_BEAM);
        break;
    }
    case BS20_MB1_BEAM:
        if (d->scene_t < 1.0f) break; /* BS20Demo1_DestroyGround_AirRayOmenLoop_Duration */
        if (mixer) audio_play(mixer, audio_find_cue(mixer->bank, "white_fade"), 1);
        bs20_mb1_step(d, BS20_MB1_WHITE_OUT);
        break;
    case BS20_MB1_WHITE_OUT:
        if (d->scene_t < BS20_MB1_FADE_TIME) break;
        d->progress |= 1; /* SeqAct_NotifyStartFade_10.Finished -> LevelVisibility */
        boss->y = BS20_MB1_REVEAL_Y;
        boss->z = d->ground + BS20_MB1_REVEAL_HEIGHT;
        bs20_anim(d, "Bs20_Demo_Stay", 1);
        bs20_fx(d, "floor_destruction", boss->plane_x + BS20_MB1_FLOOR_FX_X, BS20_MB1_FLOOR_FX_Y, BS20_MB1_FLOOR_FX_Z);
        bs20_se(d, 17, boss);
        bs20_mb1_step(d, BS20_MB1_REVEAL);
        break;
    case BS20_MB1_REVEAL:
        if (d->scene_t - dt < 3.5f && d->scene_t >= 3.5f) {
            bs20_anim(d, "Bs20_Demo_HowlingHerald", 0);
            bs20_voice(boss, 1);
        }
        if (d->scene_t >= 3.5f && !d->howl && bs20_anim_done(boss, .8167f)) {
            bs20_anim(d, "Bs20_Demo_Howling", 1);
            d->howl = 1;
        }
        if (d->scene_t - dt < 4.5f && d->scene_t >= 4.5f && d->se_count < BS20_EVENTS) {
            const int k = d->se_count++;
            d->se[k] = "bs20_demo_absorb";
            d->se_pos[k][0] = bs20_mb1_model_x(boss) + d->demo_x;
            d->se_pos[k][1] = boss->y;
            d->se_pos[k][2] = boss->z + 60;
        }
        if (d->scene_t < 7.5f) break;
        d->howl = 0;
        bs20_stop(boss);
        bs20_anim(d, "Pl03_W00_JumpStart", 0);
        bs20_se(d, 0, boss);
        bs20_voice(boss, 0);
        bs20_mb1_step(d, BS20_MB1_JUMP);
        break;
    case BS20_MB1_JUMP: {
        const float t = d->scene_t - .07f;
        if (t <= 0) break;
        const float from_z = d->ground + BS20_MB1_REVEAL_HEIGHT, launch_vz = 1440.f;
        /* Fit the horizontal travel to the hole marker at the descending Z crossing. Reusing the
           original speed on this approximation of the vertical arc carries Ray too far left. */
        const float drop = fmaxf(0, from_z - BS20_MB1_HOLE_Z);
        const float flight = (launch_vz + sqrtf(launch_vz * launch_vz + 2 * BS20_GRAVITY * drop)) / BS20_GRAVITY;
        const float ramp = 400.f / 8000.f;
        const float travel = t < ramp ? .5f * t * t / ramp : t - .5f * ramp;
        const float u = fminf(1, travel / (flight - .5f * ramp));
        boss->y = BS20_MB1_REVEAL_Y + (BS20_MB1_HOLE_Y - BS20_MB1_REVEAL_Y) * u;
        boss->z = from_z + (launch_vz - .5f * BS20_GRAVITY * t) * t;
        if (t < .8f) bs20_anim(d, "Pl03_W00_JumpUp", 1);
        else if (t < .8f + .4167f) bs20_anim(d, "Pl03_W00_JumpTop", 0);
        else bs20_anim(d, "Pl03_W00_JumpDown", 1);
        if (t >= .8f + .4167f && boss->z <= BS20_MB1_HOLE_Z) {
            /* JumpDown signals Kismet to return the camera; it does not hide the falling pawn. */
            boss->vz = launch_vz - BS20_GRAVITY * t;
            bs20_mb1_step(d, BS20_MB1_EXIT_CAMERA);
        }
        break;
    }
    case BS20_MB1_EXIT_CAMERA:
        if (!d->hidden) {
            boss->z += (boss->vz - .5f * BS20_GRAVITY * dt) * dt;
            boss->vz -= BS20_GRAVITY * dt;
            if (boss->z + BS20_MB1_DROP_CLEARANCE <= d->ground) d->hidden = 1;
        }
        if (d->scene_t >= BS20_MB1_CAMERA_BLEND) bs20_mb1_step(d, BS20_MB1_EXIT_WALK);
        break;
    case BS20_MB1_EXIT_WALK:
        if (player->y < BS20_MB1_EXIT_MARK_Y) break;
        player->vy = 0;
        bs20_mb1_step(d, BS20_MB1_EXIT_FADE);
        break;
    case BS20_MB1_EXIT_FADE:
        if (d->scene_t >= BS20_MB1_FADE_TIME) bs20_mb1_step(d, BS20_MB1_EXIT_BLACK);
        break;
    case BS20_MB1_EXIT_BLACK:
        if (mixer && d->scene_t - dt < .5f && d->scene_t >= .5f)
            audio_play(mixer, audio_find_cue(mixer->bank, "jump"), 1);
        if (d->scene_t < 2.5f) break;  /* jump cue after .5, then Teleport_1 after 2 */
        bs20_mb1_transfer(boss, player, BS20_MB1_DROP_Z);
        bs20_mb1_step(d, BS20_MB1_EXIT_REVEAL);
        break;
    case BS20_MB1_SKIP_FADE:
        if (d->scene_t < BS20_MB1_FADE_TIME) break;
        d->progress |= 1;
        d->hidden = 1;
        bs20_mb1_transfer(boss, player, BS20_MB1_SKIP_Z);
        bs20_mb1_step(d, BS20_MB1_SKIP_REVEAL);
        break;
    case BS20_MB1_EXIT_REVEAL: case BS20_MB1_SKIP_REVEAL:
        if (d->scene_t < (d->scene_step == BS20_MB1_EXIT_REVEAL ? 2.0f : .5f + BS20_MB1_FADE_TIME)) break;
        d->scene = BS20_SCENE_NONE;
        boss->state = BS05_IDLE;
        break;
    }
}

static inline void bs20_mb2_start_battle(BossBs05 *boss, const Player *player) {
    Bs20Data *d = &boss->d20;
    d->scene = BS20_SCENE_NONE;
    d->no_hit = d->howl = 0;
    bs05_arena_walls(boss);
    bs20_to_stay(boss, player, .5f);
}

static inline void bs20_mb2_intro_update(BossBs05 *boss, Player *player) {
    Bs20Data *d = &boss->d20;
    switch (d->scene_step) {
    case BS20_MB2_ENTER_WAIT:
        if (d->scene_t < 1) break;
        player_clear_projectiles(player);
        d->hidden = 0;
        bs20_mb1_step(d, BS20_MB2_ENTER_WALK);
        break;
    case BS20_MB2_ENTER_WALK:
        if (player->y < BS20_MB2_BECK_Y) break;
        player->vy = 0;
        bs20_anim(d, "Bs20_Demo_TurnIn", 0);
        bs20_mb1_step(d, BS20_MB2_TURN_IN);
        break;
    case BS20_MB2_TURN_IN:
        if (!bs20_anim_done(boss, .3f)) break;
        boss->facing = -1;
        bs20_anim(d, "Bs20_Demo_TurnOut", 0);
        bs20_mb1_step(d, BS20_MB2_TURN_OUT);
        break;
    case BS20_MB2_TURN_OUT:
        if (!bs20_anim_done(boss, .35f)) break;
        bs20_anim(d, "Bs20_RecklessStay", 1);
        d->talk = 1;  /* MS0002's exported delay is the wait after the turn. */
        bs20_mb1_step(d, BS20_MB2_DIALOGUE);
        break;
    case BS20_MB2_DIALOGUE: case BS20_MB2_HERALD: case BS20_MB2_HOWL:
        if (!boss->hold && d->scene_t > .05f) {
            bs20_anim(d, "Bs20_HowlingAfter", 0);
            bs20_mb1_step(d, BS20_MB2_RECOVER);
        } else if (d->scene_step == BS20_MB2_HERALD && bs20_anim_done(boss, 1.0667f)) {
            bs20_anim(d, "Bs20_Howling", 1);
            d->howl = 1;
            bs20_mb1_step(d, BS20_MB2_HOWL);
        }
        break;
    case BS20_MB2_RECOVER:
        if (d->scene_t >= .07f) d->howl = 0;
        if (bs20_anim_done(boss, 1.5167f)) bs20_mb2_start_battle(boss, player);
        break;
    case BS20_MB2_INTRO_SKIP_FADE:
        if (d->scene_t < 1) break;
        boss->facing = -1;
        d->howl = 0;
        bs20_anim(d, "Bs20_RecklessStay", 1);
        bs20_mb1_step(d, BS20_MB2_INTRO_SKIP_REVEAL);
        break;
    case BS20_MB2_INTRO_SKIP_REVEAL:
        if (d->scene_t >= 1.5f) bs20_mb2_start_battle(boss, player);
        break;
    }
}

static inline float bs20_mb2_intro_white(const BossBs05 *boss) {
    const Bs20Data *d = &boss->d20;
    if (!boss->ray || d->encounter != 2 || d->scene != BS20_SCENE_MB_INTRO) return 0;
    if (d->scene_step == BS20_MB2_INTRO_SKIP_FADE) return fminf(1, d->scene_t);
    if (d->scene_step == BS20_MB2_INTRO_SKIP_REVEAL) return 1 - fminf(1, fmaxf(0, d->scene_t - .5f));
    return 0;
}

static inline float bs20_mb2_outro_fade(const BossBs05 *boss, int white) {
    const Bs20Data *d = &boss->d20;
    if (!bs20_mb2_outro(boss)) return 0;
    if (white) {
        if (d->scene_step == BS20_MB2_LEAVE_SKIP_FADE) return fminf(1, d->scene_t);
        if (d->scene_step == BS20_MB2_LEAVE_SKIP_REVEAL) return 1 - fminf(1, fmaxf(0, d->scene_t - .5f));
    } else {
        if (d->scene_step == BS20_MB2_FADE_OUT) return fminf(1, d->scene_t);
        if (d->scene_step == BS20_MB2_RESET || d->scene_step == BS20_MB2_BLACK) return 1;
        if (d->scene_step == BS20_MB2_FADE_IN) return fmaxf(0, 1 - d->scene_t);
    }
    return 0;
}

static inline int bs20_mb2_outro_skip(BossBs05 *boss, AudioMixer *mixer) {
    Bs20Data *d = &boss->d20;
    if (!bs20_mb2_outro(boss) || d->scene_step < BS20_MB2_STANDOFF || d->scene_step > BS20_MB2_RELEASE) return 0;
    if (mixer) audio_play(mixer, audio_find_cue(mixer->bank, "white_fade"), 1);
    bs20_mb1_step(d, BS20_MB2_LEAVE_SKIP_FADE);
    return 1;
}

static inline void bs20_mb2_release(BossBs05 *boss) {
    Bs20Data *d = &boss->d20;
    d->progress |= 2;
    d->hidden = 1;
    d->scene = BS20_SCENE_NONE;
    boss->state = BS05_IDLE;
    if (boss->crates) crates_set_walls(boss->crates, boss->grid, NULL, 0);
}

static inline void bs20_mb2_outro_update(BossBs05 *boss, Player *player, float dt) {
    Bs20Data *d = &boss->d20;
    if (d->scene_step >= BS20_MB2_DASH_START && d->scene_step <= BS20_MB2_RELEASE) {
        /* DemoState2_Leave has no world collision, even while Beck's walls are still up. */
        boss->vy = fminf(8000, boss->vy + 80000 * dt);
        boss->y += boss->vy * dt;
    }
    switch (d->scene_step) {
    case BS20_MB2_LEAVE_WAIT:
        if (d->scene_t >= 1) bs20_mb1_step(d, BS20_MB2_FADE_OUT);
        break;
    case BS20_MB2_FADE_OUT:
        if (d->scene_t < 1) break;
        player_clear_projectiles(player);
        bs20_mb1_step(d, BS20_MB2_RESET);
        break;
    case BS20_MB2_RESET:
        if (d->scene_t < .5f) break;
        bs20_warp(boss, player, BS20_MB2_BECK_Y, d->ground);
        boss->y = d->spawn[0];
        boss->z = d->ground;
        boss->facing = -1;
        bs20_anim(d, "Bs20_RecklessStay", 1);
        bs20_mb1_step(d, BS20_MB2_BLACK);
        break;
    case BS20_MB2_BLACK:
        if (d->scene_t >= .5f) bs20_mb1_step(d, BS20_MB2_FADE_IN);
        break;
    case BS20_MB2_FADE_IN:
        if (d->scene_t >= 1) bs20_mb1_step(d, BS20_MB2_REVEAL_WAIT);
        break;
    case BS20_MB2_REVEAL_WAIT:
        if (d->scene_t < 1) break;
        bs20_appear(boss, 0);
        bs20_mb1_step(d, BS20_MB2_STANDOFF);
        break;
    case BS20_MB2_STANDOFF:
        if (d->scene_t < 2) break;
        bs20_anim(d, "Bs20_Demo_TurnIn", 0);
        bs20_mb1_step(d, BS20_MB2_LEAVE_TURN_IN);
        break;
    case BS20_MB2_LEAVE_TURN_IN:
        if (!bs20_anim_done(boss, .3f)) break;
        boss->facing = 1;
        bs20_anim(d, "Bs20_Demo_TurnOut", 0);
        bs20_mb1_step(d, BS20_MB2_LEAVE_TURN_OUT);
        break;
    case BS20_MB2_LEAVE_TURN_OUT:
        if (!bs20_anim_done(boss, .35f)) break;
        bs20_stop(boss);
        bs20_anim(d, "Bs20_Demo_DashStart", 0);
        bs20_se(d, 0, boss);
        bs20_mb1_step(d, BS20_MB2_DASH_START);
        break;
    case BS20_MB2_DASH_START:
        if (!bs20_anim_done(boss, .2167f)) break;
        bs20_anim(d, "Bs20_Demo_DashLoop", 1);
        bs20_mb1_step(d, BS20_MB2_DASH_LOOP);
        /* The launch can pass the marker before the first DashLoop frame. */
        /* fall through */
    case BS20_MB2_DASH_LOOP:
        if (boss->y >= BS20_MB2_LEAVE_Y) bs20_mb1_step(d, BS20_MB2_RELEASE);
        break;
    case BS20_MB2_RELEASE:
        if (d->scene_t >= 1) bs20_mb2_release(boss);
        break;
    case BS20_MB2_LEAVE_SKIP_FADE:
        if (d->scene_t < 1) break;
        d->hidden = 1;
        bs20_mb1_step(d, BS20_MB2_LEAVE_SKIP_REVEAL);
        break;
    case BS20_MB2_LEAVE_SKIP_REVEAL:
        if (d->scene_t >= 1.5f) bs20_mb2_release(boss);
        break;
    }
}

static inline int bs20_last_intro(const BossBs05 *boss) {
    return boss->ray && boss->state == BS05_INTRO && boss->d20.scene == BS20_SCENE_LAST_INTRO;
}

typedef struct {
    int picture;
    float speed, v_scale;
} Bs20Monitor;

static inline float bs20_monitor_cubic(float a, float b, float leave, float arrive, float span, float t) {
    const float u = t / span, w = 1.0f - u;
    return a * (1.0f + 2.0f * u) * w * w + b * (3.0f - 2.0f * u) * u * u +
        span * u * w * (leave * w - arrive * u);
}

/* The property switch fires at hit + .5; its .1-second output delay precedes InterpData_1. */
static inline Bs20Monitor bs20_last_monitor(const BossBs05 *boss) {
    const Bs20Data *d = &boss->d20;
    const Bs20Monitor noise = {0, 1, 1}, settled = {1, 0, 1};
    if (!boss->ray || d->encounter != 3) return noise;
    if (!bs20_last_intro(boss)) return settled; /* restart straight into combat */
    if (d->scene_step < BS20_LAST_PC_HIT) return noise;
    float t = d->scene_t;
    if (d->scene_step == BS20_LAST_SURPRISE) t += d->last_pc_hit_duration;
    else if (d->scene_step != BS20_LAST_PC_HIT) return settled; /* includes the intro skip */
    if (t < .5f) return noise;
    if (t < .6f) return (Bs20Monitor){1, 1, 1};
    /* InterpData_1, CIM_CurveAutoClamped. Tangents are scaled by each segment's duration. */
    const float peak_tangent = 7.9999981f;
    if (t < 1.1f) return (Bs20Monitor){1, bs20_monitor_cubic(1, 0, 0, 0, .5f, t - .6f),
                                       bs20_monitor_cubic(3, .2f, 0, 0, .5f, t - .6f)};
    if (t < 1.15f) return (Bs20Monitor){1, 0, bs20_monitor_cubic(.2f, 3, 0, peak_tangent, .05f, t - 1.1f)};
    if (t < 1.2f) return (Bs20Monitor){1, 0, bs20_monitor_cubic(3, 1, peak_tangent, 0, .05f, t - 1.15f)};
    return settled;
}

static inline void bs20_last_intro_update(BossBs05 *boss, Player *player, float dt) {
    Bs20Data *d = &boss->d20;
    switch (d->scene_step) {
    case BS20_LAST_PLACE:
        bs20_warp(boss, player, BS20_LAST_BECK_Y, d->ground);
        bs20_stay_air(boss);
        d->demo_x = 550;
        boss->y = 65350;
        boss->z = -110.10f;
        boss->facing = 1;
        d->no_hit = 1;
        boss->intro_t = -1;
        bs20_anim(d, "Bs20_Demo_PCControl", 1);
        bs20_mb1_step(d, BS20_LAST_REVEAL);
        break;
    case BS20_LAST_REVEAL:
        if (d->scene_t < 3) break;
        d->talk = 3;
        bs20_mb1_step(d, BS20_LAST_MONITOR);
        break;
    case BS20_LAST_MONITOR:
        if (boss->hold || d->scene_t < 7) break;
        d->talk = 4;
        bs20_anim(d, "Bs20_Demo_PCHit", 0);
        bs20_mb1_step(d, BS20_LAST_PC_HIT);
        break;
    case BS20_LAST_PC_HIT:
        /* DemoStateDemoPCHit: PlaySE(16) after BS20Demo_PCHitSeStartTime. */
        if (d->scene_t >= .45f && d->scene_t - dt < .45f) bs20_se(d, 16, boss);
        if (bs20_anim_done(boss, .6333f)) bs20_anim(d, "Bs20_Demo_PCStay", 1);
        if (boss->hold || d->scene_t < 1.1f) break;
        d->last_pc_hit_duration = d->scene_t;
        d->talk = 5;
        d->beck_gesture = BS20_BECK_SURPRISE;
        d->beck_gesture_t = 0;
        bs20_mb1_step(d, BS20_LAST_SURPRISE);
        break;
    case BS20_LAST_SURPRISE:
        if (boss->hold || d->scene_t < .3167f) break;
        bs20_anim(d, "Bs20_Demo_PCTurn", 0);
        bs20_mb1_step(d, BS20_LAST_PC_TURN);
        break;
    case BS20_LAST_PC_TURN:
        if (!bs20_anim_done(boss, .6333f)) break;
        d->talk = 6;
        bs20_mb1_step(d, BS20_LAST_DIALOGUE);
        break;
    case BS20_LAST_DIALOGUE:
        if (boss->hold || d->scene_t < .1f) break;
        d->beck_gesture = BS20_BECK_NONE;
        bs20_vanish(boss);
        d->demo_x = 0;
        boss->y = d->spawn[0];
        boss->z = d->ground + 10;
        boss->facing = -1;
        bs20_mb1_step(d, BS20_LAST_WARP);
        break;
    case BS20_LAST_WARP:
        if (d->scene_t < 1) break;
        bs20_appear(boss, 0);
        bs20_anim(d, "Bs20_Appearance1", 0);
        bs20_mb1_step(d, BS20_LAST_APPEAR);
        break;
    case BS20_LAST_APPEAR:
        if (!bs20_anim_done(boss, .55f)) break;
        bs20_anim(d, "Bs20_Appearance2", 0);
        boss->intro_t = 0;
        bs20_mb1_step(d, BS20_LAST_CARD);
        break;
    case BS20_LAST_CARD:
        if (boss->intro_t >= bs05_card_white(boss) && (d->demo_x || !bs20_grounded(boss) || d->hidden)) {
            d->demo_x = 0;
            d->hidden = 0;
            boss->y = d->spawn[0];
            boss->z = d->ground;
            boss->facing = -1;
            bs20_anim(d, "Pl03_W00_Stay", 1);
            bs20_walking(boss);
        }
        if (boss->intro_t >= bs05_card_end(boss)) {
            d->scene = BS20_SCENE_NONE;
            d->no_hit = 0;
            bs20_to_stay(boss, player, .5f);
        }
        break;
    }
}

/* One step of the scenes around the fights. */
static inline void bs20_scene_update(BossBs05 *boss, Player *player, AudioMixer *mixer, float dt) {
    Bs20Data *d = &boss->d20;
    d->scene_t += dt;
    switch (d->scene) {
    case BS20_SCENE_MB_INTRO:
        if (d->encounter == 2) {
            bs20_mb2_intro_update(boss, player);
            break;
        }
        if (d->scene_step == BS20_MB1_ENTER_WAIT) {
            /* Delay_19 opens the door before spawning Ray and sending Beck through. */
            player->dashing = player->swoop = player->hang = 0;
            player->vy = 0;
            if (d->scene_t >= 1.0f) {
                d->hidden = 0;
                bs20_mb1_step(d, BS20_MB1_ENTER_WALK);
            }
            break;
        }
        if (d->scene_step == BS20_MB1_ENTER_WALK) {
            if (player->y < BS20_MB1_BECK_Y) break;
            player->vy = 0;
            boss->walk_in = 0;
            bs05_arena_walls(boss);
            bs20_mb1_step(d, BS20_MB1_CAM_IN);
            break;
        }
        if (d->scene_step == BS20_MB1_CAM_IN) {
            if (d->scene_t < BS20_MB1_CAMERA_BLEND) break;
            bs20_anim(d, "Bs20_Demo_TurnIn", 0);
            bs20_mb1_step(d, BS20_MB1_TURN_IN);
            break;
        }
        if (d->scene_step == BS20_MB1_TURN_IN) {
            if (bs20_anim_done(boss, .3f)) {
                boss->facing = -1;
                bs20_anim(d, "Bs20_Demo_TurnOut", 0);
                bs20_mb1_step(d, BS20_MB1_TURN_OUT);
            }
            break;
        }
        if (d->scene_step == BS20_MB1_TURN_OUT) {
            if (bs20_anim_done(boss, .35f)) {
                bs20_anim(d, "Bs20_RecklessStay", 1);
                d->talk = 1;
                bs20_mb1_step(d, BS20_MB1_FIRST_LINE);
            }
            break;
        }
        if (d->scene_step == BS20_MB1_FIRST_LINE) break;
        if (d->scene_step == BS20_MB1_CAM_OUT) {
            if (d->scene_t >= BS20_MB1_CAMERA_BLEND) {
                d->talk = 2;
                bs20_mb1_step(d, 1);
            }
            break;
        }
        /* MB1's page events drive the herald and return; older dialogue assets use the timed howl. */
        if (d->scene_step == 1 && !d->mb1_page_events && d->scene_t > 0.6f) {
            bs20_anim(d, "Bs20_Demo_HowlingHerald", 0);
            d->scene_step = 2;
        } else if ((d->mb1_page_events && !boss->hold && (d->scene_step == 2 || d->scene_step == 3)) ||
                   (!d->mb1_page_events && d->scene_step == 3 && d->scene_t > 1.2f)) {
            d->howl = 0;
            bs20_anim(d, "Bs20_Demo_HowlingReturn", 0);
            d->scene_step = 4;
        } else if (d->scene_step == 2 && bs20_anim_done(boss, d->mb1_page_events ? 0.333f : 0.82f)) {
            bs20_anim(d, d->mb1_page_events ? "Bs20_Howling" : "Bs20_Demo_Howling", 1);
            d->howl = 1;
            d->scene_step = 3;
            d->scene_t = 0;
        } else if (d->scene_step == 4 && bs20_anim_done(boss, 0.58f)) {
            bs20_anim(d, d->encounter == 1 ? "Bs20_RecklessStay" : "Bs20_Demo_Stay", 1);
            d->scene_step = d->mb1_page_events && boss->hold ? 1 : 5;
        } else if (!boss->hold && (d->scene_step == 5 || (d->mb1_page_events && d->scene_step == 1))) {
            d->scene = BS20_SCENE_NONE;
            d->no_hit = 0;
            boss->state = BS20_S(5);
            d->t = 0.5f;  /* StayTimeOnBeginning */
            bs20_enter(boss, player, 6);
        }
        break;
    case BS20_SCENE_LAST_INTRO:
        d->beck_gesture_t += dt;
        if (d->scene_step == BS20_LAST_CARD) boss->intro_t += dt;
        bs20_last_intro_update(boss, player, dt);
        break;
    case BS20_SCENE_MB1_OUTRO:
        bs20_mb1_outro_update(boss, player, mixer, dt);
        break;
    case BS20_SCENE_MB2_OUTRO:
        bs20_mb2_outro_update(boss, player, dt);
        break;
    default:
        break;
    }
}

static inline int bs20_update(BossBs05 *boss, Player *player, Enemies *enemies, AudioMixer *mixer, int *health,
                              float dt) {
    (void)enemies;
    Bs20Data *d = &boss->d20;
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
    if (boss->state == BS05_INTRO && d->encounter < 3 && *health > BS20_MB_HEALTH) *health = BS20_MB_HEALTH;
    boss->t += dt;
    boss->state_t += dt;
    const float anim_prev = d->anim_t;
    d->anim_t += dt * d->anim_rate;
    if (d->encounter == 3 && (boss->state == BS20_S(46) || boss->state == BS20_S(47))) {
        const float period = bs20_clip_length(boss->d6.model, "Pl03_W00_Run", .5333f);
        if (period > .32f)
            for (int k = 0; k < 2; k++) {
                const float mark = k == 0 ? .06f : .32f;
                if (floorf((anim_prev - mark) / period) < floorf((d->anim_t - mark) / period)) bs20_se(d, 11, boss);
            }
    }
    boss->flash = fmaxf(0, boss->flash - dt);
    boss->invincible = fmaxf(0, boss->invincible - dt);
    d->suspend_hit = fmaxf(0, d->suspend_hit - dt);
    if (d->scene != BS20_SCENE_NONE) {
        const int custom_motion = bs20_mb1_outro(boss) || bs20_mb2_outro(boss);
        bs20_scene_update(boss, player, mixer, dt);
        if (boss->state == BS05_INTRO && d->scene == BS20_SCENE_NONE) boss->state = BS20_S(6);
        if (!custom_motion) bs20_move(boss, dt);
        return 0;
    }
    if (player->dead_time > 0 && !bs20_finished(boss) && !bs20_player_defeated(boss)) {
        bs20_enter(boss, player, 62);
        return 0;
    }
    if (bs20_player_defeated(boss)) {
        bs20_move(boss, dt);
        if (boss->state == BS20_S(63) && (d->t -= dt) <= 0) bs20_enter(boss, player, 64);
        else if (boss->state == BS20_S(64) && bs20_anim_done(boss, 0.82f)) bs20_enter(boss, player, 66);
        return 0;
    }
    if (boss->state != BS05_INTRO && boss->state != BS05_DYING) boss->fight_t += dt;
    if (d->encounter < 3 && !bs20_finished(boss)) d->battle_time -= dt;
    bs20_shots(boss, player, *health);
    /* HealWeaken: 20 a second after 3 s */
    if (d->weak) {
        boss->weak_t += dt;
        if ((d->heal_t -= dt) <= 0) {
            boss->weaken -= BS20_HEAL;
            d->heal_t += 1.0f;
            if (boss->weaken <= 0) boss->weaken = 0, d->weak = 0;
        }
    }
    /* the laser, its hit-wall glow, shock waves and the claw shell */
    if (d->laser == 1) bs20_laser_line(boss);
    if (d->laser == 2 && boss->state == BS20_S(37)) {
        float mouth[3];
        bs20_laser_mouth(boss, mouth);
        d->laser_from[1] = .75f * mouth[1] + .25f * d->laser_shot_y;
    }
    d->hit_wall_t = fmaxf(0, d->hit_wall_t - dt);
    for (int k = 0; k < d->wave_pending; k++) d->wave_boot_t[k] -= dt;
    while (d->wave_pending > 0 && d->wave_boot_t[0] <= 0) {
        for (int k = 0; k < BS20_WAVES; k++)
            if (d->wave_t[k] < 0) {
                d->wave_t[k] = 0;
                d->wave_y[k] = d->wave_boot_y[0];
                d->wave_hit[k] = 0;
                if (d->se_count < BS20_EVENTS) {
                    bs20_se(d, 4, boss);
                    d->se_pos[d->se_count - 1][1] = d->wave_y[k];
                    d->se_pos[d->se_count - 1][2] = d->ground;
                }
                break;
            }
        memmove(d->wave_boot_t, d->wave_boot_t + 1, sizeof(float) * (BS20_WAVES - 1));
        memmove(d->wave_boot_y, d->wave_boot_y + 1, sizeof(float) * (BS20_WAVES - 1));
        d->wave_pending--;
    }
    for (int k = 0; k < BS20_WAVES; k++)
        if (d->wave_t[k] >= 0 && (d->wave_t[k] += dt) >= 1.0f) d->wave_t[k] = -1;
    if (d->claw_boot > 0 && (d->claw_boot -= dt) <= 0) {  /* BootClawHit */
        d->claw_pos[0] = boss->y + 95.0f * boss->facing;
        d->claw_pos[1] = boss->z;
        d->claw_life = 0.1f;
    }
    d->claw_life = fmaxf(0, d->claw_life - dt);
    if (d->howl) {
        d->howl_boot += dt;
    } else d->howl_boot = 0;
    const int was_airborne = !bs20_grounded(boss);
    const int movement = bs20_move(boss, dt);
    const int landed = movement & BS20_MOVE_LANDED;
    if (d->encounter == 3 && was_airborne && landed) bs20_se(d, 14, boss);
    const int at_wall = movement & BS20_MOVE_WALL;
    switch (boss->state) {
    case BS20_S(5):
    case BS20_S(6):  /* Stay */
        if ((d->t -= dt) <= 0) bs20_go_action(boss, player, bs20_next_action(boss, 1));
        break;
    case BS20_S(9):
        if (bs20_anim_done(boss, 0.333f)) bs20_enter(boss, player, 10);
        break;
    case BS20_S(10):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 12);
        break;
    case BS20_S(13):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 14);
        break;
    case BS20_S(14):
        if ((d->t -= dt) <= 0) bs20_go_action(boss, player, d->after_warp);
        break;
    case BS20_S(15):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 16);
        break;
    case BS20_S(16):
        if ((d->t -= dt) <= 0) {
            if (d->after_warp == BS20_AN_AIR_DASH) bs20_enter(boss, player, 26);
            else bs20_go_action(boss, player, d->after_warp);
        }
        break;
    case BS20_S(17):  /* GroundDash_Loop */
        if (at_wall) {
            bs20_stop(boss);
            bs20_enter(boss, player, 20);
        } else if ((player->y >= boss->y) != (boss->facing > 0)) {
            bs20_enter(boss, player, 18);  /* CheckTurn: Beck is behind */
        }
        break;
    case BS20_S(18):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 19);
        break;
    case BS20_S(19):
        if (bs20_anim_done(boss, 0.5f)) bs20_enter(boss, player, 20);
        break;
    case BS20_S(20):
        if (bs20_anim_done(boss, 0.43f)) bs20_enter(boss, player, 21);
        break;
    case BS20_S(21):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 22);
        break;
    case BS20_S(22):
        if (bs20_anim_done(boss, 0.42f)) bs20_to_stay(boss, player, 0);
        break;
    case BS20_S(23):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 24);
        break;
    case BS20_S(24):
        if (landed) bs20_enter(boss, player, 31);
        else if ((d->t -= dt) <= 0.4167f) bs20_enter(boss, player, 25);  /* AnimPlaybackLengthJumpTop */
        break;
    case BS20_S(25):
        if (landed) bs20_enter(boss, player, 31);
        else if ((d->t -= dt) <= 0) {
            d->air_start = 0;
            bs20_enter(boss, player, 27);
        }
        break;
    case BS20_S(27):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 28);
        break;
    case BS20_S(28):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 29);
        break;
    case BS20_S(29): {  /* AirDash_Dash: AirDashAccel 9000 up to 3300 along the aim (no homing on Normal) */
        if (boss->z - d->ground <= 68 && boss->vz <= 0) {  /* CheckGround(AirDashCheckGroundDistance) */
            ++d->air_dash_landings;
            if (d->encounter == 3 && !landed) bs20_se(d, 14, boss);
            bs20_fx(d, "bs20_landing", boss->plane_x, boss->y + 9 * boss->facing, d->ground + 3);
            boss->z = d->ground;
            bs20_enter(boss, player, 31);
            break;
        }
        if (at_wall) {
            bs20_stop(boss);
            bs20_enter(boss, player, 30);
            break;
        }
        float speed = sqrtf(boss->vy * boss->vy + boss->vz * boss->vz) + 9000 * dt;
        if (speed > 3300) speed = 3300;
        boss->vy = d->move_dir[0] * speed;
        boss->vz = d->move_dir[1] * speed;
        break;
    }
    case BS20_S(30):
        if (landed) bs20_enter(boss, player, 31);
        break;
    case BS20_S(31):
        if (bs20_anim_done(boss, 0.4f)) bs20_enter(boss, player, 32);
        break;
    case BS20_S(32):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 33);
        break;
    case BS20_S(33):
        if (bs20_anim_done(boss, 0.18f)) bs20_to_stay(boss, player, 0);
        break;
    case BS20_S(34):
        if (bs20_anim_done(boss, 0.167f)) bs20_enter(boss, player, 35);
        break;
    case BS20_S(35):
        if (bs20_anim_done(boss, 0.233f)) bs20_enter(boss, player, 36);
        break;
    case BS20_S(36):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 37);
        break;
    case BS20_S(37):
        if (bs20_anim_done(boss, 0.233f)) {
            if (bs20_next_action(boss, 0) == BS20_AN_GROUND_RAY) {
                bs20_pop_action(boss);
                d->brake_fx = 0;
                bs20_face_player(boss, player, 0);
                bs20_enter(boss, player, 35);
            } else bs20_enter(boss, player, 38);
        }
        break;
    case BS20_S(38):
        if (bs20_anim_done(boss, 1.05f)) bs20_to_stay(boss, player, 0.3f);  /* StayTimeAfterGroundRay */
        break;
    case BS20_S(39):
        if (landed) bs20_enter(boss, player, 45);
        else if (bs20_anim_done(boss, 0.167f)) bs20_enter(boss, player, 40);
        break;
    case BS20_S(40):
        if (bs20_anim_done(boss, 0.267f)) bs20_enter(boss, player, 41);
        break;
    case BS20_S(41):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 42);
        break;
    case BS20_S(42):
        if (bs20_anim_done(boss, 0.317f)) {
            if (bs20_next_action(boss, 0) == BS20_AN_AIR_DASH) {
                bs20_pop_action(boss);
                bs20_face_player(boss, player, 0);
                d->air_start = 2;
                bs20_enter(boss, player, 27);
            } else bs20_enter(boss, player, 43);
        }
        break;
    case BS20_S(43):
        if (bs20_anim_done(boss, 0.383f)) bs20_enter(boss, player, 44);
        break;
    case BS20_S(44):
        if (landed || bs20_grounded(boss)) bs20_enter(boss, player, 45);
        break;
    case BS20_S(45):
        if (bs20_anim_done(boss, 0.3f)) bs20_to_stay(boss, player, 0.3f);  /* StayTimeAfterAirRay */
        break;
    case BS20_S(46): {  /* Claw_Run */
        d->anim_rate = fmaxf(0.3f, fabsf(boss->vy) / 1000.0f);  /* SetRunAnimPlayRateByMoveSpeed */
        const float front = boss->y + 350.0f * boss->facing;  /* ClawSearchDistanceFrontTbl */
        if ((player->y - front) * boss->facing <= 0 && player->z - (boss->z + 1500) <= 0) {
            bs20_enter(boss, player, 47);
        } else if ((d->t -= dt) <= 0 || at_wall) {
            bs20_stop(boss);
            bs20_to_stay(boss, player, 0.6f);  /* StayTimeAfterClawRun */
        }
        break;
    }
    case BS20_S(47):
        if ((d->t -= dt) <= 0 || at_wall) bs20_enter(boss, player, 48);
        break;
    case BS20_S(48):
        if (bs20_anim_done(boss, 0.3f)) bs20_enter(boss, player, 49);
        break;
    case BS20_S(49):
        if (bs20_anim_done(boss, 0.35f)) {
            bs20_check_battle_end(boss, player);
            if (!bs20_finished(boss)) bs20_to_stay(boss, player, 0.6f);  /* StayTimeAfterClawAttack */
        }
        break;
    case BS20_S(52):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 53);
        break;
    case BS20_S(53):
        if ((d->t -= dt) <= 0) bs20_go_action(boss, player, d->after_warp);
        break;
    case BS20_S(54):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 55);
        break;
    case BS20_S(55):
        if ((d->t -= dt) <= 0) {
            d->air_start = 3;
            bs20_enter(boss, player, 27);
        }
        break;
    case BS20_S(57):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 58);
        break;
    case BS20_S(58):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 59);
        break;
    case BS20_S(59):
        if (boss->state_t >= 1) d->howl = 1;
        if (bs20_anim_done(boss, 1.567f)) bs20_enter(boss, player, 60);
        break;
    case BS20_S(60):
        if ((d->t -= dt) <= 0) bs20_enter(boss, player, 61);
        break;
    case BS20_S(61):
        if (boss->state_t >= .76f) d->howl = 0;
        if (bs20_anim_done(boss, 1.133f)) {
            if (bs20_next_action(boss, 0) == BS20_AN_DECOMPOSITION) bs20_pop_action(boss);
            bs20_set_reckless(boss, 1);
            d->howl = 0;
            bs20_enter(boss, player, 12);
        }
        break;
    case BS20_S(1):  /* Resorption: knocked back, then ExMode at half Health or a stay */
        if ((landed || bs20_grounded(boss)) && boss->state_t > 0.2f && bs20_anim_done(boss, 0.5f)) {
            bs20_stop(boss);
            if (!d->ex_flag && *health <= BS20_HEALTH / 2) bs20_start_ex(boss, player);
            else bs20_to_stay(boss, player, 1.0f);  /* StayTimeAfterResorption */
        }
        break;
    case BS20_S(67):  /* EscapeByDamage_Start */
        if (boss->slow_t <= 0) {
            bs20_stop(boss);
            bs20_enter(boss, player, 2);
        }
        break;
    case BS05_DYING:
        if (boss->state_t >= BS05_DYING_TIME) bs05_state(boss, BS05_DEAD);
        break;
    case BS05_DEAD:
        bs20_anim(d, "Bs20_CollapseStay", 1);
        break;
    default:
        break;
    }
    if (bs20_absorb(boss, player, health)) return 1;
    bs20_hurt(boss, player, dt);
    return 0;
}

/* Before the fight, Beck may only climb on / stand: the start scenes hold him; the stage dialogue's messages for
   the encounter (MS0000 / MS0001, MS0002, MS0003..MS0007) hold the transition to battle. */
/* The encounter's messages: MS0000 (MS0001 follows), MS0002 at the forced battles (their touch triggers sit where
   Beck is moved off), the start scene's MS0003..MS0007 after the encounter splash. */
static inline void bs20_talk(BossBs05 *boss, StageDialogueRun *run) {
    /* The turn and the return camera, not the exported touch/after triggers, open these two messages. */
    stage_dialogue_manual(run, 0);
    stage_dialogue_manual(run, 1);
    stage_dialogue_manual(run, 2);
    for (int id = 3; id <= 6; id++) stage_dialogue_manual(run, id);
    Bs20Data *d = &boss->d20;
    const int talk = d->talk;
    if (!talk) return;
    d->talk = 0;
    if (d->encounter == 1) {
        if (talk == 2) {
            stage_dialogue_open_id(run, 1);
            return;
        }
        const int ms1 = run->data ? dialogue_index(run->data, 1) : -1;
        if (ms1 >= 0) {
            const DialogueMessage *m = &run->data->messages[ms1];
            d->mb1_page_events = m->count >= 7 && m->kind == DIALOGUE_AFTER && m->after == 0;
        }
        stage_dialogue_open_id(run, 0);
    } else if (d->encounter == 2) stage_dialogue_open_id(run, 2);
    else if (run->data) {
        const int index = dialogue_index(run->data, talk);
        if (index >= 0) {
            run->done[index] = 0;
            stage_dialogue_open_id(run, talk);
            if (run->wait[index] >= 0) run->wait[index] = 0;
        }
    }
}

/* Run after stage_dialogue_update, including when a page changes speaker and the window is reopening. */
static inline void bs20_mb1_dialogue(BossBs05 *boss, const StageDialogueRun *run, AudioMixer *mixer) {
    Bs20Data *d = &boss->d20;
    if (boss->state != BS05_INTRO || d->scene != BS20_SCENE_MB_INTRO || d->encounter != 1) return;
    if (d->scene_step == BS20_MB1_FIRST_LINE) {
        if (!stage_dialogue_busy(run, 0)) bs20_mb1_step(d, BS20_MB1_CAM_OUT);
        return;
    }
    if (!d->mb1_page_events || d->scene_step < 1 || d->scene_step > 4) return;
    const int page = stage_dialogue_end_page(run, 1);
    if ((run->msg.ended && run->ended_id == 1) || page == 2) {
        d->howl = 0;
        bs20_anim(d, "Bs20_Demo_HowlingReturn", 0);  /* BS20NotifyStateNo 42 */
        d->scene_step = 4;
    } else if (page == 1 || page == 5) {
        d->howl = 0;
        bs20_anim(d, "Bs20_HowlingHerald", 0);  /* BS20NotifyStateNo 11 advances to 12 */
        d->scene_step = 2;
        if (page == 1 && mixer && mixer->cue_bank)
            audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs20_jamming"), 1);
    }
}

/* KismetSkip closes both windows without running their FSCommands, and goes straight to battle. */
static inline int bs20_mb1_skip(BossBs05 *boss, StageDialogueRun *run, AudioMixer *mixer) {
    Bs20Data *d = &boss->d20;
    if (boss->state != BS05_INTRO || d->scene != BS20_SCENE_MB_INTRO || d->encounter != 1 || boss->walk_in)
        return 0;
    for (int id = 0; run->data && id <= 1; id++) {
        const int index = dialogue_index(run->data, id);
        if (index < 0) continue;
        stage_dialogue_close(run, mixer, id);
        run->done[index] = 1;  /* MS0000's touch trigger must not reopen it if skipped during its delay. */
    }
    if (mixer && mixer->cue_bank) {
        const int cue = audio_find_cue(mixer->cue_bank, "bs20_jamming");
        if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
    }
    d->talk = 0;
    d->howl = 0;
    boss->facing = -1;
    d->scene_step = 5;
    return 1;
}

static inline void bs20_mb2_dialogue(BossBs05 *boss, const StageDialogueRun *run) {
    Bs20Data *d = &boss->d20;
    if (d->encounter != 2 || d->scene != BS20_SCENE_MB_INTRO || d->scene_step != BS20_MB2_DIALOGUE) return;
    if (stage_dialogue_end_page(run, 2) != 2) return;
    bs20_anim(d, "Bs20_Demo_HowlingHerald_G", 0);
    bs20_mb1_step(d, BS20_MB2_HERALD);
}

static inline int bs20_mb2_intro_skip(BossBs05 *boss, StageDialogueRun *run, AudioMixer *mixer) {
    Bs20Data *d = &boss->d20;
    if (d->encounter != 2 || d->scene != BS20_SCENE_MB_INTRO || d->scene_step < BS20_MB2_TURN_IN ||
        d->scene_step > BS20_MB2_RECOVER) return 0;
    stage_dialogue_close(run, mixer, 2);
    const int index = run->data ? dialogue_index(run->data, 2) : -1;
    if (index >= 0) run->done[index] = 1;
    d->talk = 0;
    if (mixer) audio_play(mixer, audio_find_cue(mixer->bank, "white_fade"), 1);
    bs20_mb1_step(d, BS20_MB2_INTRO_SKIP_FADE);
    return 1;
}

static inline int bs20_last_intro_skip(BossBs05 *boss, StageDialogueRun *run, AudioMixer *mixer) {
    Bs20Data *d = &boss->d20;
    if (!bs20_last_intro(boss) || d->scene_step < BS20_LAST_MONITOR ||
        boss->intro_t >= bs05_card_white(boss) - bs05_card_fade(boss)) return 0;
    for (int id = 3; id <= 7; id++) stage_dialogue_close(run, mixer, id);
    if (mixer) audio_play(mixer, audio_find_cue(mixer->bank, "white_fade"), 1);
    d->talk = 0;
    d->beck_gesture = BS20_BECK_NONE;
    boss->d7.card_skipped = 1;
    boss->intro_t = bs05_card_white(boss) - bs05_card_fade(boss);
    bs20_mb1_step(d, BS20_LAST_CARD);
    return 1;
}

static inline void bs20_last_dialogue(BossBs05 *boss, const StageDialogueRun *run) {
    Bs20Data *d = &boss->d20;
    if (!bs20_last_intro(boss) || d->scene_step != BS20_LAST_DIALOGUE) return;
    const int page = stage_dialogue_end_page(run, 6);
    if (page == 0 || page == 1) {
        d->beck_gesture = page == 0 ? BS20_BECK_RECOVER : BS20_BECK_NEGATIVE;
        d->beck_gesture_t = 0;
    }
}

static inline int bs20_last_beck_pose(const BossBs05 *boss, const Character *model, AnimLayer *layer) {
    const Bs20Data *d = &boss->d20;
    if (!bs20_last_intro(boss) || !d->beck_gesture) return 0;
    const float t = d->beck_gesture_t;
    const int stay = d->beck_gesture == BS20_BECK_SURPRISE && t >= .3167f;
    const char *name = d->beck_gesture == BS20_BECK_RECOVER ? "Pl01_SurpriseReturn" :
                       d->beck_gesture == BS20_BECK_NEGATIVE ? "Pl01_Negative" :
                       stay ? "Pl01_SurpriseStay" : "Pl01_Surprise";
    const int clip = character_clip(model, name);
    if (clip < 0 || (!stay && t >= character_clip_length(model, clip))) return 0;
    *layer = (AnimLayer){clip, stay ? t - .3167f : t, stay};
    return 1;
}

static inline void bs20_ex_dialogue(const BossBs05 *boss, StageDialogueRun *run, const Player *player, int mission) {
    if (mission && boss->d20.ex_flag && bs05_active(boss) && player->character == PLAYER_BECK && player->dead_time <= 0)
        stage_dialogue_combat(run);
}

static inline int bs20_hold(const BossBs05 *boss, const StageDialogueRun *run) {
    if (boss->d20.encounter == 1) return stage_dialogue_busy(run, 0) || stage_dialogue_busy(run, 1);
    if (boss->d20.encounter == 2) return stage_dialogue_busy(run, 2);
    switch (boss->d20.scene_step) {
    case BS20_LAST_MONITOR: return stage_dialogue_busy(run, 3);
    case BS20_LAST_PC_HIT: return stage_dialogue_busy(run, 4);
    case BS20_LAST_SURPRISE: return stage_dialogue_busy(run, 5);
    case BS20_LAST_DIALOGUE: return stage_dialogue_busy(run, 6);
    default: return 0;
    }
}

static inline float bs20_mb1_model_x(const BossBs05 *boss) {
    const int step = boss->d20.scene_step;
    if (!bs20_mb1_outro(boss) || step < BS20_MB1_LASER_HERALD) return boss->plane_x;
    return boss->plane_x + (step < BS20_MB1_REVEAL ? BS20_MB1_LASER_X : BS20_MB1_REVEAL_X);
}

static inline int bs20_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]) {
    const Bs20Data *d = &boss->d20;
    if (boss->state == BS05_IDLE || d->hidden) return 0;
    *clip = d->anim ? d->anim : "Pl03_W00_Stay";
    *time = d->anim_t;
    *loop = d->anim_loop;
    /* Facing left: turned round, the pose mirrored (bs20_mirrored, AnimNodeMirror). */
    const float side = boss->facing > 0 ? 1.0f : -1.0f;
    const float x = bs20_mb1_model_x(boss) + d->demo_x;
    const float m[12] = {side, 0, 0, 0, side, 0, 0, 0, 1, x, boss->y, boss->z};
    memcpy(model, m, sizeof(m));
    return 1;
}

/* SwitchBodyMaterial: the runaway materials (the model's dash texture slot) while reckless. */
static inline int bs20_dash_look(const BossBs05 *boss) {
    return boss->ray && boss->d20.reckless && boss->state != BS05_DYING && boss->state != BS05_DEAD;
}

static inline int bs20_mirrored(const BossBs05 *boss) { return boss->state != BS05_IDLE && boss->facing < 0; }

static inline void bs20_attached(EffectWorld *world, int *handle, const char *system, int on, const float at[3]) {
    if (!on) {
        if (*handle >= 0) fx_deactivate(world, *handle);
        *handle = -1;
        return;
    }
    if (!fx_alive(world, *handle)) *handle = fx_spawn_projectile(world, effects_find(world->lib, system), at);
    fx_move(world, *handle, at);
}

static inline void bs20_loop(AudioMixer *mixer, int *state, int on, const char *cue) {
    if (!mixer || !mixer->cue_bank || on == *state) return;
    const int index = audio_find_cue(mixer->cue_bank, cue);
    if (on) audio_play_bank_cue(mixer, index, 1);
    else if (index >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + index);
    *state = on;
}

/* Shock_Wave, Xel_LP and Absorb use the same 2000–2300 unit attenuation. */
static inline float bs20_spatial(const Player *listener, const float at[3], float *pan) {
    *pan = 0;
    if (!listener) return 1;
    const float dx = at[0] - listener->plane_x;
    const float dy = at[1] - listener->y;
    const float dz = at[2] - (listener->z + 64);
    const float distance = sqrtf(dx * dx + dy * dy + dz * dz);
    *pan = dy / fmaxf(1000, distance);
    return fminf(1, fmaxf(0, (2300 - distance) / 300));
}

static inline void bs20_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer, const Player *listener) {
    Bs20Data *d = &boss->d20;
    if (mixer && mixer->cue_bank) {
        for (int k = 0; k < d->se_count; k++) {
            const int cue = audio_find_cue(mixer->cue_bank, d->se[k]);
            if (!strcmp(d->se[k], "bs20_se_4") || !strcmp(d->se[k], "bs20_demo_absorb")) {
                float pan;
                const float gain = bs20_spatial(listener, d->se_pos[k], &pan);
                if (gain > 0) audio_play_bank_cue_panned(mixer, cue, gain, pan);
            } else audio_play_bank_cue(mixer, cue, 1);
        }
        if (d->voice) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, d->voice), 1);
    }
    d->se_count = 0;
    d->voice = NULL;
    for (int k = 0; k < d->fx_count; k++) {
        const int system = effects_find(world->lib, d->fx[k]);
        if (!strcmp(d->fx[k], "bs20_laser_demo")) {
            const float dy = BS20_MB1_LASER_AIM_Y - d->fx_pos[k][1];
            const float dz = BS20_MB1_LASER_AIM_Z - d->fx_pos[k][2];
            /* Fixed UE yaw 16384, pitch from the Y/Z direction. Keeping the authored yaw
               also preserves the lateral orientation of the asymmetric mesh emitters. */
            const float angle = atan2f(dz, dy);
            const float wrapped = angle < 0 ? angle + 6.283185307f : angle;
            const float unit = 6.283185307f / 65536.0f;
            const float pitch = (int)(wrapped / unit) * unit;
            d->demo_beam_fx = fx_spawn_cinematic(world, system, d->fx_pos[k]);
            fx_set_rotation(world, d->demo_beam_fx, pitch, 1.570796327f);
        } else if (!strcmp(d->fx[k], "floor_destruction")) {
            d->demo_floor_fx = fx_spawn_cinematic(world, system, d->fx_pos[k]);
        } else fx_spawn(world, system, d->fx_pos[k]);
    }
    d->fx_count = 0;
    const int mb1 = bs20_mb1_outro(boss);
    if (d->demo_beam_fx >= 0 && !bs20_mb1_beam(boss)) {
        fx_deactivate(world, d->demo_beam_fx);
        d->demo_beam_fx = -1;
    }
    if (!mb1 && d->demo_floor_fx >= 0) {
        fx_kill(world, d->demo_floor_fx);
        d->demo_floor_fx = -1;
    }
    const float hole[3] = {boss->plane_x + BS20_MB1_FLOOR_FX_X, BS20_MB1_FLOOR_FX_Y, BS20_MB1_FLOOR_FX_Z};
    const int xel = mb1 && d->scene_step == BS20_MB1_REVEAL && d->scene_t >= BS20_MB1_REVEAL_HOLD;
    const int fading = mb1 && d->scene_step == BS20_MB1_SKIP_FADE;
    if (xel) {
        if (d->demo_xel_fx < 0)
            d->demo_xel_fx = fx_spawn_cinematic(world, effects_find(world->lib, "bs20_demo_xel"), hole);
        const float t = fminf(1, fmaxf(0, d->scene_t - 3.5f));
        const float u = t * t * (3 - 2 * t);
        const float xel_at[3] = {hole[0] - 240.001f * u, hole[1] + 383.996f * u, hole[2] + 368 * u};
        fx_move(world, d->demo_xel_fx, xel_at);
    } else if (!fading && d->demo_xel_fx >= 0) {
        // Normal exit lets the finite system finish naturally. A skip cuts emission on teleport.
        if (mb1 && d->scene_step == BS20_MB1_SKIP_REVEAL) fx_deactivate(world, d->demo_xel_fx);
        d->demo_xel_fx = -1;
    }
    if (mixer && mixer->cue_bank && (xel || d->demo_xel_sound)) {
        const int cue = audio_find_cue(mixer->cue_bank, "bs20_demo_xel_loop");
        if (cue >= 0) {
            float pan;
            const float gain = bs20_spatial(listener, hole, &pan);
            if (xel && !d->demo_xel_sound) {
                audio_play_bank_cue_panned(mixer, cue, gain, pan);
                d->demo_xel_sound = 1;
            } else if (!xel && !fading) {
                audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
                d->demo_xel_sound = 0;
            } else audio_cue_volume(mixer, AUDIO_BANK_CUE + cue, gain);
        }
    }
    bs05_effects(boss, world, mixer);
    const int active = bs05_active(boss) && !d->hidden;
    const float x = bs20_mb1_model_x(boss) + d->demo_x;
    const float center[3] = {x, boss->y, boss->z + 60};
    const float root[3] = {x, boss->y, boss->z};
    const float behind[3] = {x + 60, boss->y, boss->z + 60};  /* the aura flares behind her */
    bs20_attached(world, &d->runaway_fx, "bs20_runaway", active && d->reckless && boss->state != BS05_DYING &&
                  boss->state != BS05_DEAD, behind);
    bs20_attached(world, &d->dash_fx_h, "bs20_dash", active && d->dash_fx, center);
    bs20_attached(world, &d->brake_fx_h, "bs20_brake", active && d->brake_fx, root);
    const int scream_2d = boss->state >= BS20_S(59) && boss->state <= BS20_S(61);
    float howl_at[3] = {x, boss->y + 21 * boss->facing, boss->z + 108};
    if (scream_2d) {
        if (!bs20_socket_at(boss, x, "Root", howl_at)) {
            howl_at[0] = x;
            howl_at[1] = boss->y;
            howl_at[2] = boss->z;
        }
        howl_at[1] += 4 * boss->facing;
        howl_at[2] += 84.5f;
    }
    const int howling = (active || (boss->state == BS05_DEAD && boss->bat.end_scene && !d->hidden)) && d->howl;
    bs20_attached(world, &d->scream_fx_h, "bs20_scream", howling, howl_at);
    const float slash[3] = {boss->plane_x, boss->y + 60 * boss->facing, boss->z + 60};
    bs20_attached(world, &d->claw_fx_h, boss->facing < 0 ? "bs20_claw_l" : "bs20_claw_r", active && d->claw_fx, slash);
    bs20_attached(world, &d->omen_fx_h, "bs20_laser_omen", active && d->laser == 1, d->laser_from);
    if (d->omen_fx_h >= 0) fx_set_rotation(world, d->omen_fx_h, d->laser_angle * 0.0174533f, 1.5707963f);
    bs20_attached(world, &d->laser_fx_h, "bs20_laser", bs05_active(boss) && d->laser == 2, d->laser_from);
    if (d->laser_fx_h >= 0) fx_set_rotation(world, d->laser_fx_h, d->laser_angle * 0.0174533f, 1.5707963f);
    bs20_attached(world, &d->hit_wall_fx_h, "bs20_laser_hit", bs05_active(boss) && d->hit_wall_t > 0, d->hit_wall);
    for (int k = 0; k < BS20_WAVES; k++) {
        const float at[3] = {boss->plane_x, d->wave_y[k], d->ground};
        if (d->wave_t[k] >= 0 && d->wave_fx[k] < 0)
            d->wave_fx[k] = fx_spawn(world, effects_find(world->lib, "bs20_shockwave"), at);
        else if (d->wave_t[k] < 0 && d->wave_fx[k] >= 0) {
            fx_deactivate(world, d->wave_fx[k]);
            d->wave_fx[k] = -1;
        }
    }
    bs20_loop(mixer, &d->spin_sound, active && d->dash_fx, "bs20_spin");
    bs20_loop(mixer, &d->herald_sound, active && d->laser == 1, "bs20_beam_herald");
    bs20_loop(mixer, &d->scream_sound, howling, scream_2d ? "bs20_scream_2d" : "bs20_scream");
}

/* The music: BGM_RAY_THEME through the forced battles' start, BGM_RAY_BOSS in them (the stage package's bank), the
   stage's BGM13 after them; bgm_boss_appear then BGM_BOSS for the stage boss (the main bank: bs20_main_music). */
static inline int bs20_main_music(const BossBs05 *boss) { return boss->d20.encounter == 3; }

static inline void bs20_music(BossBs05 *boss, AudioMixer *mixer) {
    Bs20Data *d = &boss->d20;
    if (!mixer) return;
    const AudioBank *bank = mixer->music_bank ? mixer->music_bank : mixer->bank;
    const char *want = NULL;
    if (bs20_mb1_outro(boss)) {
        if (d->scene_step == BS20_MB1_END_WAIT) return;
        if (d->scene_step < BS20_MB1_FADE_IN) {
            if (d->music_track >= 0) audio_play_music(mixer, -1);
            d->music_track = -1;
            return;
        }
        want = "stage";
    } else if (bs20_mb2_outro(boss)) {
        if (d->scene_step == BS20_MB2_LEAVE_WAIT) return;
        if (d->scene_step < BS20_MB2_FADE_IN) {
            if (d->music_track >= 0) audio_play_music(mixer, -1);
            d->music_track = -1;
            return;
        }
        want = "stage";
    } else if (boss->state == BS05_IDLE) want = d->music_track >= 0 ? "stage" : NULL;
    else if (d->encounter < 3) {
        if (d->encounter == 2 && d->scene == BS20_SCENE_MB_INTRO && d->scene_step < BS20_MB2_TURN_IN) return;
        want = d->scene == BS20_SCENE_MB_INTRO ? "ray_theme" : "ray_boss";
    }
    else want = d->scene == BS20_SCENE_LAST_INTRO ? "boss_appear" : "boss";  /* the main bank (bs20_main_music) */
    if (!want) return;
    const int track = audio_find_music(bank, want);
    if (track < 0) return;
    if (track != d->music_track) audio_play_music(mixer, track);
    d->music_track = boss->state == BS05_IDLE ? -1 : track;
}

#endif
