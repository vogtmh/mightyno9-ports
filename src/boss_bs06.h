#ifndef MN9_BOSS_BS06_H
#define MN9_BOSS_BS06_H

#include "boss_bs05.h"
#include "oil_platform.h"
#include "tutorial_boss.h"

#define BS06_HEALTH 240
#define BS06_WEAKEN 48.0f
#define BS06_HEAL_WEAKEN 12.0f
#define BS06_BOMB_HEALTH 8

enum { BS06_LOCATION_HUNT, BS06_BOMB_DROP, BS06_FALLING_LEAF, BS06_SWEEP };
enum { BS06_STAY = 900, BS06_HUNT_HERALD, BS06_HUNT_APPEAR, BS06_HUNT_STAY, BS06_HUNT_DIVE,
       BS06_LEAVE, BS06_BOMB_HERALD, BS06_BOMB_MOVE, BS06_BOMB_STAY, BS06_LEAF_HERALD,
       BS06_LEAF_STANDBY, BS06_LEAF_MOVE, BS06_LEAF_STAY, BS06_SWEEP_HERALD, BS06_SWEEP_APPEAR,
       BS06_SWEEP_STAY, BS06_SWEEP_WINDUP, BS06_SWEEP_FOLLOW, BS06_SWEEP_TRACK,
       BS06_KAMIKAZE_HERALD, BS06_KAMIKAZE_TACKLE, BS06_DAMAGE, BS06_ABSORB, BS06_DEFEATED,
       BS06_HUNT_APPEAR_HERALD, BS06_KAMIKAZE_RISE };
/* SubSeq_BossBattleStartScene's MN9Bs06Pawn states before BossBattlePose (BossNotifyState 4). */
enum { BS06_INTRO_NONE, BS06_INTRO_TV, BS06_INTRO_APPEAR, BS06_INTRO_STAY, BS06_INTRO_GOTO, BS06_INTRO_WAIT,
       BS06_INTRO_POSE };
#define BS06_TV_WAIT (59.0f / 60)  /* TVEff frame 59: FSCommand TVEffWait */
/* Map09_RT_Persistent00's BossKilled named variables: BossKilledReturnCamera (CameraActor_2, FOV 45, rotation in
   UE units), BossKilledReturnTeleportBoss (Note_6), BossKilledFinishedReturnLocation (Note_7, feet). */
static const float bs06_return_camera[3] = {-792.5968018f, 4034.166016f, 68385.171875f};
static const float bs06_return_angles[3] = {-1751, 2545, 232};
static const float bs06_return_boss[2] = {4222.758789f, 68150.34375f};
#define BS06_RETURN_BECK_Y 3648.297852f
#define BS06_RETURN_BECK_Z (68000.195313f - 64)

static inline void bs06_init_stage(BossBs05 *boss, const CollisionGrid *grid, const Level *level,
                                   const AudioBank *bank) {
    const float spawn_y = 4250, spawn_z = 68532;
    const float floor = collide_down(grid, level, spawn_y, spawn_z, spawn_z - 2000);
    const float left = collide_side(grid, level, floor + 400, spawn_y, spawn_y - 5000);
    const float right = collide_side(grid, level, floor + 400, spawn_y, spawn_y + 5000);
    const float ceiling = collide_up(grid, level, spawn_y, floor + 600, floor + 5000);
    const float arena[4] = {left, floor, right, ceiling};
    bs05_init(boss, level->plane_x, arena, spawn_y, bank);
    boss->z = spawn_z;
    boss->d6.active = 1;
    /* GetRoomInfo traces below the room centre, not under the spawn on the raised platform. */
    const float camera_floor = collide_down(grid, level, (left + right) * 0.5f, spawn_z, spawn_z - 2000);
    boss->d6.camera_floor = camera_floor > COLLIDE_NO_GROUND * 0.5f ? camera_floor : floor;
    boss->rng = 6;
    boss->level = level;
    boss->grid = (CollisionGrid *)grid;
    boss->d6.hunt_turn_length = 0.46666667f;
    boss->card_t = 0;  /* MS0015 ends: BattlePose and the card camera together */
    boss->d6.camera[0] = level->plane_x;
    boss->d6.camera[1] = spawn_y;
    boss->d6.camera[2] = floor + 300;
}

static inline int bs06_can_enter(const Player *player) {
    return player->y > 2900 && player->y < 5500 && player->z > 67000;
}

/* BossIdling (not bRaceBattle): SetLocation(Default__MN9Bs06Pawn InitialLocation), 250 in front of
   CameraActor_5, playing AppearSeq 0 (Bs06_AppearanceCam). */
static inline void bs06_intro_begin(BossBs05 *boss) {
    Bs06Data *data = &boss->d6;
    data->intro_phase = BS06_INTRO_TV;
    data->tv_on = 1;
    data->tv_t = data->intro_t = data->intro_blend = 0;
    data->intro_events = data->intro_sent = data->intro_ms15 = 0;
    data->intro_yaw = 1.5707963268f;  /* MN9Pawn.UpdateRotation: FaceLR right, yaw 16384 */
    data->x = -2418 - boss->plane_x;
    boss->y = 3675;
    boss->z = 68117;
    /* PostBeginPlay CreateCamera(true): one camera, StartMove(true) -> BossCameraIdling. */
    data->drones[0] = (Bs06Camera){.active = 1, .state = 4, .facing = 1, .intro = 1, .phase = -1};
}

static inline int bs06_intro_scene(const BossBs05 *boss) {
    return boss->state == BS05_INTRO && boss->d6.intro_phase && boss->d6.intro_phase < BS06_INTRO_POSE;
}

/* BossAppearing circles Beck (AppearMoveAngle 270 +150/s, radius from the depth gap -800/s down to 450, Z +100
   over .5 s, yaw 270 - angle); at 540 the Stay action blends in over 1 s, at 720 BossAppearingStay sets
   BossNotifyState 2, sleeps 3.3 s, then BossAppearingGotoStartPoint eases Y/Z to StartLocation (the spawn, Note_0)
   in 2.5 s and waits for BattlePose. */
static inline void bs06_intro_step(BossBs05 *boss, const Player *player, float dt) {
    Bs06Data *data = &boss->d6;
    if (!bs06_intro_scene(boss) || !(dt >= 0) || !isfinite(dt)) return;
    data->tv_t += dt;
    if (data->intro_phase == BS06_INTRO_TV) {
        if (data->tv_t >= BS06_TV_WAIT && !(data->intro_sent & 1)) data->intro_events |= 1, data->intro_sent |= 1;
        return;
    }
    data->intro_t += dt;
    if (data->intro_angle >= 540) data->intro_blend = fminf(1, data->intro_blend + dt);
    if (data->intro_phase != BS06_INTRO_APPEAR) {
        /* Only BossAppearing stubs UpdateRotation: FaceRotation turns back to FaceLR right. */
        const float turn = remainderf(1.5707963268f - data->intro_yaw, 6.2831853072f);
        data->intro_yaw += turn * fminf(1, 4 * dt);
    }
    if (data->intro_phase == BS06_INTRO_APPEAR) {
        const float angle = data->intro_angle * .017453293f;
        data->x = sinf(angle) * data->intro_radius;
        boss->y = player->y + cosf(angle) * data->intro_radius * .5f;
        boss->z = 68117 + 100 * fminf(data->intro_t, .5f) / .5f;
        data->intro_angle += 150 * dt;
        data->intro_radius = fmaxf(450, data->intro_radius - 800 * dt);
        data->intro_yaw = (270 - data->intro_angle) * .017453293f;
        if (data->intro_angle >= 720) {
            data->intro_phase = BS06_INTRO_STAY;
            data->intro_t = 0;
            if (!(data->intro_sent & 2)) data->intro_events |= 2, data->intro_sent |= 2;
        }
    } else if (data->intro_phase == BS06_INTRO_STAY) {
        if (data->intro_t >= 3.3f) {
            data->intro_phase = BS06_INTRO_GOTO;
            data->intro_t = 0;
            data->intro_from[0] = data->x;
            data->intro_from[1] = boss->y;
            data->intro_from[2] = boss->z;
        }
    } else if (data->intro_phase == BS06_INTRO_GOTO) {
        /* FEasingQuadraticInOut(0, 2.5, t, 2.5) drives FEasingSinusoidalOut (Y) and FEasingSinusoidalIn (Z). */
        const float t = fminf(data->intro_t, 2.5f), half = t / 1.25f;
        const float eased = half < 1 ? 1.25f * half * half : -1.25f * ((half - 1) * (half - 3) - 1);
        const float u = eased / 2.5f * 1.5707963268f;
        boss->y = data->intro_from[1] + (4250 - data->intro_from[1]) * sinf(u);
        boss->z = data->intro_from[2] + (68532 - data->intro_from[2]) * (1 - cosf(u));
        if (data->intro_t >= 2.5f) data->intro_phase = BS06_INTRO_WAIT;
    }
    if (data->intro_phase == BS06_INTRO_WAIT && data->intro_ms15) {
        /* BossBattlePose; SetBossReady later teleports it to Bs06_Battle_pos (Note_0). */
        data->intro_phase = BS06_INTRO_POSE;
        data->x = 0;
        boss->y = 4250;
        boss->z = 68532;
        boss->facing = -1;
    }
}

/* MS0013 EndMessage: BossNotifyState 1 starts BossAppearing; GFxAction_CloseMovie closes TVEff. */
static inline void bs06_intro_appear(BossBs05 *boss) {
    Bs06Data *data = &boss->d6;
    if (data->intro_phase != BS06_INTRO_TV) return;
    data->intro_phase = BS06_INTRO_APPEAR;
    data->tv_on = 0;
    data->intro_t = 0;
    data->intro_angle = 270;
    data->intro_radius = fabsf(data->x);
}

/* TVEff (stages/rt/tveff.bin): the turn-on to frame 59, then its 60-frame scanline loop. */
static inline int bs06_tv_frame(const BossBs05 *boss) {
    if (!bs06_intro_scene(boss) || !boss->d6.tv_on) return -1;
    const int frame = (int)(boss->d6.tv_t * 60);
    return frame < 120 ? frame : 60 + (frame - 60) % 60;
}

/* CamInterp_9 cuts to CameraActor_5 (FOV 45); SeqAct_Interp_19 shakes it (InterpData_16) from TVEffWait. */
static inline void bs06_intro_camera(const BossBs05 *boss, Camera *cam) {
    static const OilFoothold shake = {.key_count = 7, .keys = {
        {0, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 2},
        {.629957f, {-4.56508f, 6.43110f, -2.77428f}, {0, 0, 0}, {0, 0, 0}, 2},
        {.938020f, {1.97681f, -3.13232f, 5.38072f}, {24.9001f, -24.0972f, 0}, {24.9001f, -24.0972f, 0}, 2},
        {1.220274f, {4.01797f, -7.96651f, 4.00186f}, {0, 0, -7.70026f}, {0, 0, -7.70026f}, 2},
        {1.831187f, {2.45445f, 10.6337f, -5.72802f}, {13.0002f, 3.56690f, 4.91389f}, {13.0002f, 3.56690f, 4.91389f}, 2},
        {2.308965f, {18.1712f, -4.08325f, 9.35156f}, {0, 0, 0}, {0, 0, 0}, 2},
        {2.753289f, {.00195f, -.00586f, -.0625f}, {0, 0, 0}, {0, 0, 0}, 2}}};
    /* Euler (roll, pitch, yaw) in degrees. */
    static const OilFoothold turn = {.key_count = 7, .keys = {
        {0, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 2},
        {.629957f, {0, 1.0546875f, -1.40625f}, {0, 0, 0}, {0, 0, 0}, 2},
        {.938020f, {0, -.0659180f, -2.04346f}, {0, 0, 0}, {0, 0, 0}, 2},
        {1.220274f, {0, 0, 0}, {0, .395057f, 0}, {0, .395057f, 0}, 2},
        {1.831187f, {0, .703125f, -1.0546875f}, {0, .807305f, -.645844f}, {0, .807305f, -.645844f}, 2},
        {2.308965f, {0, .87890625f, -.703125f}, {0, 0, 1.14379f}, {0, 0, 1.14379f}, 2},
        {2.753289f, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 2}}};
    const float t = fmaxf(0, boss->d6.tv_t - BS06_TV_WAIT);
    const float base[3] = {boss->plane_x - 2668, 3675, 68272};
    for (int axis = 0; axis < 3; axis++) cam->pos[axis] = base[axis] + oil_key_curve(&shake, t, axis);
    cam->pitch = oil_key_curve(&turn, t, 1) * .017453293f;
    cam->yaw = oil_key_curve(&turn, t, 2) * .017453293f;
    cam->roll = 0;
}

static const int bs06_normal_actions[4] = {BS06_LOCATION_HUNT, BS06_FALLING_LEAF,
                                          BS06_LOCATION_HUNT, BS06_BOMB_DROP};
static const int bs06_advanced_actions[4][3] = {
    {BS06_SWEEP, BS06_BOMB_DROP, 0}, {BS06_SWEEP, BS06_FALLING_LEAF, 0},
    {BS06_SWEEP, BS06_BOMB_DROP, BS06_FALLING_LEAF},
    {BS06_SWEEP, BS06_FALLING_LEAF, BS06_BOMB_DROP}
};
static const int bs06_advanced_lengths[4] = {2, 2, 3, 3};

static inline void bs06_schedule_tick(BossBs05 *boss, float dt) {
    Bs06Data *data = &boss->d6;
    if (!(dt >= 0) || !isfinite(dt) || data->advanced_timer <= 0) return;
    data->advanced_timer = fmaxf(0, data->advanced_timer - dt);
    if (data->advanced_timer == 0) data->advanced_ready = 1;
}

static inline int bs06_next_action(BossBs05 *boss, int health) {
    Bs06Data *data = &boss->d6;
    if (health <= BS06_HEALTH / 2 && !data->half_health_started) {
        data->half_health_started = 1;
        data->advanced = 1;
    }
    if (data->advanced) {
        const int action = bs06_advanced_actions[data->advanced_table][data->advanced_index++];
        if (data->advanced_index == bs06_advanced_lengths[data->advanced_table]) {
            data->advanced_index = 0;
            data->advanced_table = (data->advanced_table + 1) % 4;
            data->advanced = 0;
        }
        data->normal_index = 0;
        return action;
    }
    if (data->normal_index == 0 && data->half_health_started) data->advanced_timer = 20;
    const int action = bs06_normal_actions[data->normal_index];
    data->normal_index = (data->normal_index + 1) % 4;
    return action;
}

static inline void bs06_hunt_begin(BossBs05 *boss, float floor, float freeze_rate) {
    Bs06Data *data = &boss->d6;
    const int advanced = data->half_health_started;
    data->hunt_phase = 1;
    data->hunt_timer = 0;
    data->hunt_remainder = 0;
    data->hunt_floor = floor;
    data->hunt_direction = boss->facing;
    data->hunt_frozen = freeze_rate < 1;
    data->hunt_freeze_rate = freeze_rate;
    boss->vy = (advanced ? 540 : 300) * boss->facing * freeze_rate;
    if (advanced && data->hunt_frozen) boss->vy *= freeze_rate * 1.1f;
    boss->vz = (advanced ? -1500 : -1150) * freeze_rate;
    data->hunt_accel_y = (advanced ? 1080 : 750) * boss->facing * freeze_rate;
    data->hunt_accel_z = (advanced ? 180 : 100) * freeze_rate * freeze_rate;
}

static inline void bs06_hunt_substep(BossBs05 *boss, float dt) {
    Bs06Data *data = &boss->d6;
    if (!data->hunt_phase || !(dt > 0) || !isfinite(dt)) return;
    const int advanced = data->half_health_started;
    const float rate = data->hunt_freeze_rate;
    data->hunt_timer += dt;
    if (data->hunt_phase == 1) {
        data->hunt_accel_z += (advanced ? 8000 : 3500) * rate * rate * rate * dt;
        if (boss->vz > -100 * rate * rate) {
            data->hunt_phase = 2;
            data->hunt_timer = 0;
            data->hunt_accel_y = (advanced ? 150 : 450) * data->hunt_direction * rate * rate;
            data->hunt_accel_z = (advanced ? 1800 : 1000) * rate * rate;
        }
    } else if (data->hunt_phase == 2) {
        if (data->hunt_timer >= 0.1f) boss->facing = -data->hunt_direction;
        if (data->hunt_timer >= 0.1f + (data->hunt_turn_length > 0 ? data->hunt_turn_length : 0.46666667f)) {
            data->hunt_phase = 3;
            data->hunt_accel_y = (advanced ? -750 : -500) * data->hunt_direction;
            data->hunt_accel_z = advanced ? 4200 : 2500;
        }
    } else if (data->hunt_phase == 3) {
        if (boss->z >= data->hunt_floor + 83 + 384) data->hunt_accel_z = advanced ? -660 : -550;
        if (boss->z >= data->hunt_floor + 83 + 512) {
            data->hunt_phase = 4;
            data->hunt_timer = 0;
            boss->vy = boss->vz = data->hunt_accel_y = data->hunt_accel_z = 0;
        }
    } else {
        if (data->hunt_timer >= 0.3f) data->hunt_phase = 0;
        return;
    }
    boss->vy += data->hunt_accel_y * dt;
    boss->vz += data->hunt_accel_z * dt;
    const float speed = sqrtf(boss->vy * boss->vy + boss->vz * boss->vz);
    const float maximum = (advanced ? 3000 : 2000) * rate;
    if (speed > maximum) boss->vy *= maximum / speed, boss->vz *= maximum / speed;
    boss->y += boss->vy * dt;
    boss->z += boss->vz * dt;
}

static inline void bs06_hunt_step(BossBs05 *boss, float dt) {
    if (!(dt > 0) || !isfinite(dt) || !boss->d6.hunt_phase) return;
    boss->d6.hunt_remainder += fminf(dt, 0.25f);
    while (boss->d6.hunt_remainder >= 1.0f / 120 && boss->d6.hunt_phase) {
        boss->d6.hunt_remainder -= 1.0f / 120;
        bs06_hunt_substep(boss, 1.0f / 120);
    }
}

static inline float bs06_center(const BossBs05 *boss) {
    return (boss->arena[0] + boss->arena[2]) * 0.5f;
}

static inline void bs06_notify_resorption(BossBs05 *boss) {
    int flag = -1;
    if (boss->state == BS06_BOMB_MOVE) flag = 0;
    else if ((boss->state == BS06_LEAF_MOVE || boss->state == BS06_LEAF_STANDBY) && boss->d6.passes > 1) {
        flag = 1;
        memset(boss->d6.drones, 0, sizeof(boss->d6.drones));
    }
    if (flag >= 0 && !(boss->d6.fine_flags & (1u << flag))) {
        boss->d6.fine_flags |= 1u << flag;
        boss->d6.fine_play++;
    }
}

static inline void bs06_create_camera(BossBs05 *boss) {
    for (unsigned index = 0; index < 4; index++) {
        Bs06Camera *camera = &boss->d6.drones[index];
        if (camera->active) continue;
        const int right = boss->y > bs06_center(boss);
        *camera = (Bs06Camera){.active = 1, .facing = right ? -1 : 1,
            .y = bs06_center(boss) + (right ? 936 : -974), .z = boss->arena[1] + 83 + 256 + 2000,
            .yaw = right ? 4.71238898f : 1.57079633f};
        camera->from_y = camera->y;
        camera->from_z = camera->z;
        return;
    }
}

static inline void bs06_camera_leave(Bs06Camera *camera) {
    if (!camera->active || camera->state == 3) return;
    camera->state = 3;
    camera->timer = camera->hit_hold = 0;
    camera->from_z = camera->z;
    camera->sound_events |= 4;
}

static inline void bs06_cameras_step(BossBs05 *boss, float dt) {
    if (!(dt >= 0) || !isfinite(dt)) return;
    for (unsigned index = 0; index < 4; index++) {
        Bs06Camera *camera = &boss->d6.drones[index];
        if (!camera->active || (camera->intro && camera->state != 3)) continue;
        float step = dt;
        if (camera->hit_hold > 0) {
            const float wait = fminf(step, camera->hit_hold);
            camera->hit_hold -= wait;
            camera->hit_t += wait;
            step -= wait;
            if (camera->hit_hold > 0) continue;
        }
        const float previous = camera->timer;
        camera->timer += step;
        camera->pose_t += step;
        if (camera->state == 0) {
            if (camera->timer < .2f) continue;
            camera->timer -= .2f;
            camera->state = 1;
            camera->sound_events |= 1;
        }
        if (camera->state == 1) {
            const float fraction = fminf(1, camera->timer / 2.8f), shifted = fraction - 1;
            const float eased = 1 + 1.5f * shifted * shifted * shifted + .5f * shifted * shifted;
            camera->z = camera->from_z + (boss->arena[1] + 211 - camera->from_z) * eased;
            if (fraction == 1) {
                camera->state = 2;
                camera->timer = 0;
                camera->from_y = camera->y;
            }
        } else if (camera->state == 2) {
            const float leg = boss->d6.difficulty ? 4.0f : 5.0f;
            const float turn_at = .8f * leg;
            const float fraction = fminf(1, camera->timer / leg);
            const float eased = .5f - .5f * cosf(fraction * 3.1415926536f);
            const float end = bs06_center(boss) + (camera->facing > 0 ? 936 : -974);
            camera->y = camera->from_y + (end - camera->from_y) * eased;
            /* StateTurn changes the target yaw, but keeps the same movement endpoints and clock. */
            if (!camera->turning && camera->timer >= turn_at) {
                camera->turning = 1;
                camera->sound_events |= 2;
            }
            const int direction = camera->turning ? -camera->facing : camera->facing;
            const float target = direction > 0 ? 1.57079633f : 4.71238898f;
            const float turning_dt = camera->turning ? camera->timer - fmaxf(previous, turn_at) : step;
            camera->yaw += (target - camera->yaw) * -expm1f(-3 * fmaxf(0, turning_dt));
            if (fraction == 1) {
                camera->facing = -camera->facing;
                camera->turning = 0;
                camera->from_y = camera->y;
                camera->timer = 0;
            }
        } else if (camera->state == 3) {
            const float fraction = fminf(1, camera->timer / 1.5f);
            camera->z = camera->from_z + 2000 * (1 - cosf(fraction * 1.5707963268f));
            if (fraction == 1) camera->active = 0;
        }
    }
}

static inline void bs06_camera_goal(const BossBs05 *boss, float goal[3]) {
    const Bs06Data *data = &boss->d6;
    const float center = bs06_center(boss);
    const int near = boss->state == BS06_KAMIKAZE_HERALD || boss->state == BS06_KAMIKAZE_TACKLE ||
                     boss->state == BS06_KAMIKAZE_RISE;
    const int middle = boss->state >= BS06_SWEEP_STAY && boss->state <= BS06_SWEEP_TRACK;
    goal[0] = boss->plane_x - 2668;
    goal[1] = center + 11;
    goal[2] = data->camera_floor + 335;
    if (!near && !middle) return;
    goal[0] = boss->plane_x - (near ? 1550 : 2100);
    goal[1] = fminf(center + 326, fmaxf(center - 364, (data->camera_target[1] + boss->y) * .5f));
    goal[2] = (near ? (data->camera_target[2] + boss->z) * .5f : data->camera_target[2]) + 300;
    goal[2] = fmaxf(goal[2], data->camera_floor + 463);
}

/* Bs06_BattleAnimTree's AnimNodeMirror (CurrentYawLR): facing left plays the clips mirrored (character_mirror). */
static inline int bs06_mirrored(const BossBs05 *boss) {
    return boss->state != BS05_IDLE && boss->facing < 0 && !bs06_intro_scene(boss);
}

static inline int bs06_pose(const BossBs05 *boss, const char **clip, float *time, int *loop, float model[12]) {
    if (boss->state == BS05_IDLE || (boss->state == BS05_DEAD && !boss->d6.end_scene)) return 0;
    if (bs06_intro_scene(boss)) {
        /* AnimActionState 0 (Appear) by AppearSeq: ShakeCam, Rotate; then 1 (Stay). Mesh yaw = actor yaw - 90. */
        const Bs06Data *data = &boss->d6;
        *loop = 1;
        *clip = data->intro_phase == BS06_INTRO_TV ? "Bs06_AppearanceCam"
              : data->intro_blend >= 1 ? "Bs06_Stay" : "Bs06_Appearance1";
        *time = data->intro_phase == BS06_INTRO_TV ? data->tv_t : boss->state_t;
        const float yaw = data->intro_yaw - 1.5707963268f, c = cosf(yaw), s = sinf(yaw);
        const float transform[12] = {c, s, 0, -s, c, 0, 0, 0, 1, boss->plane_x + data->x, boss->y, boss->z + 78};
        memcpy(model, transform, sizeof(transform));
        return 1;
    }
    *time = boss->state_t;
    *loop = 0;
    *clip = "Bs06_Stay";
    if (boss->state == BS06_HUNT_HERALD) *clip = "Bs06_LocahuntHerald";
    else if (boss->state == BS06_HUNT_DIVE) {
        static const char *const clips[] = {"Bs06_Stay", "Bs06_LocahuntFly_In", "Bs06_LocahuntFly_Flat",
                                           "Bs06_LocahuntFly_Rise", "Bs06_LocahuntFly_Stop"};
        *clip = clips[boss->d6.hunt_phase];
        *time = boss->d6.hunt_timer;
    } else if (boss->state == BS06_LEAVE) *clip = "Bs06_OutA_Loop", *loop = 1;
    else if (boss->state == BS06_BOMB_MOVE || boss->state == BS06_BOMB_HERALD || boss->state == BS06_BOMB_STAY)
        *clip = "Bs06_Bombing", *loop = 1;
    else if (boss->state == BS06_LEAF_STANDBY)
        *clip = boss->d6.leaf_direction > 0 ? "Bs06_KonohaShootHerald_Up" : "Bs06_KonohaShootHerald_Down";
    else if (boss->state == BS06_LEAF_MOVE)
        *clip = boss->d6.passes == 1 ? (boss->d6.leaf_direction > 0 ? "Bs06_KonohaUp" : "Bs06_KonohaDown") :
                (boss->d6.leaf_direction > 0 ? "Bs06_KonohaShootUp" : "Bs06_KonohaShootDown");
    else if (boss->state == BS06_ABSORB) *clip = "Bs06_DamageFront";
    else if (boss->state >= BS06_SWEEP_HERALD && boss->state <= BS06_SWEEP_STAY)
        *clip = "Bs06_SPAttackBase", *time = 0;
    else if (boss->state == BS06_SWEEP_WINDUP) *clip = "Bs06_SPAutoshootHerald";
    else if (boss->state == BS06_SWEEP_FOLLOW || boss->state == BS06_SWEEP_TRACK) {
        if (boss->d6.sweep_pose_t < 0) *clip = "Bs06_SPAutoshootHerald", *time = .4f;
        else *clip = "Bs06_SPAutoshootDischarge", *time = boss->d6.sweep_pose_t;
    } else if (boss->state == BS06_KAMIKAZE_HERALD) *clip = "Bs06_SPAttackChange";
    else if (boss->state == BS06_KAMIKAZE_TACKLE || boss->state == BS06_KAMIKAZE_RISE)
        *clip = "Bs06_SPAttackDash", *time = boss->d6.tackle_pose_t;
    else if (boss->state == BS05_DYING || boss->d6.end_scene) *clip = "Bs02_CollapseStay", *loop = 1;
    else if (boss->state == BS05_INTRO) *clip = "Bs06_Appearance2", *time = fmaxf(0, boss->intro_t);  /* BossBattlePose */
    else *loop = 1;
    /* Facing left: turned round and the pose mirrored (bs06_mirrored), like the other bosses. */
    const float side = (float)boss->facing;
    const int tackle = boss->state == BS06_KAMIKAZE_TACKLE || boss->state == BS06_KAMIKAZE_RISE;
    const float c = tackle ? cosf(boss->d6.tackle_yaw) : side;
    const float s = tackle ? sinf(boss->d6.tackle_yaw) : 0;
    const float transform[12] = {c, s, 0, -s, c, 0, 0, 0, 1,
                               boss->plane_x + boss->d6.x, boss->y, boss->z + 78};
    memcpy(model, transform, sizeof(transform));
    return 1;
}

static inline void bs06_skin_pose(const BossBs05 *boss, const Character *character, float (*skin)[12]) {
    const char *name;
    float time, model[12];
    int loop;
    if (!bs06_pose(boss, &name, &time, &loop, model)) return;
    const AnimLayer layer = {character_clip(character, name), time, loop};
    /* BossBattlePose stops the propeller node at SetPosition(.42) and the jet node (StopAnim). */
    const int pose = boss->state == BS05_INTRO && !bs06_intro_scene(boss);
    const AnimLayer overlays[2] = {{character_clip(character, "Bs06_propeller"), pose ? .42f : boss->t, 1},
                                   {character_clip(character, "Bs06_JetRotation"), pose ? 0 : boss->t, 1}};
    const float weights[2] = {1, 1};
    const uint8_t masks[2] = {1, 2};
    const float blend = boss->d6.intro_blend;
    const AnimLayer from = {character_clip(character, "Bs06_Appearance1"), boss->state_t, 1};
    const int blending = bs06_intro_scene(boss) && boss->d6.intro_phase != BS06_INTRO_TV && blend > 0 && blend < 1;
    if (blending) {
        const AnimLayer to = {character_clip(character, "Bs06_Stay"), boss->state_t, 1};
        character_pose_layers(character, &from, &to, blend, overlays, weights, masks, 2, skin);
    } else character_pose_layers(character, NULL, &layer, 1, overlays, weights, masks, 2, skin);
    if (bs06_mirrored(boss)) character_mirror(character, skin);
}

static inline int bs06_bomb_model(const BossBs05 *boss, unsigned index, float model[12]) {
    if (index >= BS06_BOMBS || !boss->d6.bombs[index].active) return 0;
    const Bs06Bomb *bomb = &boss->d6.bombs[index];
    const float side = 2.0f * bomb->facing, c = cosf(bomb->pitch), s = sinf(bomb->pitch);
    /* The mesh's RotOrigin yaw -90 precedes the pawn's yaw 90/270 and falling pitch. */
    const float transform[12] = {side, 0, 0, 0, side * c, 2 * s, 0, -side * s, 2 * c,
                                 boss->plane_x, bomb->y, bomb->z};
    memcpy(model, transform, sizeof(transform));
    return 1;
}

static inline void bs06_fire_position(const BossBs05 *boss, float position[3]) {
    position[0] = boss->plane_x;
    position[1] = boss->y;
    position[2] = boss->z;
    if (!boss->d6.model) return;
    const char *name;
    float time, model[12], skin[128][12];
    int loop;
    if (!bs06_pose(boss, &name, &time, &loop, model)) return;
    const Character *character = boss->d6.model;
    const int clip = character_clip(character, name);
    if (clip < 0) return;
    const AnimLayer layer = {clip, time, loop};
    character_pose(character, NULL, &layer, 1, NULL, 0, 0, skin);
    if (bs06_mirrored(boss)) character_mirror(character, skin);
    const int right = (boss->facing > 0) == (boss->d6.leaf_direction < 0 && boss->d6.passes > 1);
    character_socket(character, right ? "FireR" : "FireL", (const float (*)[12])skin, model, position);
    position[0] = boss->plane_x;
}

/* Aviator's Center socket and its rotation's X axis (UE's GetSocketWorldLocationAndRotation forward) in the world.
   The bone frame comes from the inverse bind times the skin; UE's mesh X is mirrored against ours, which places
   the idle close-up drone behind Aviator's right shoulder as in the original. */
static inline void bs06_center_socket(const BossBs05 *boss, float center[3], float forward[3]) {
    const float yaw = bs06_intro_scene(boss) ? boss->d6.intro_yaw : boss->facing > 0 ? 1.5707963268f : -1.5707963268f;
    center[0] = boss->plane_x + boss->d6.x;
    center[1] = boss->y;
    center[2] = boss->z + 78;
    forward[0] = cosf(yaw);
    forward[1] = sinf(yaw);
    forward[2] = 0;
    const Character *character = boss->d6.model;
    const char *name;
    float time, model[12], skin[128][12];
    int loop;
    if (!character || character->bone_count > 128 || !bs06_pose(boss, &name, &time, &loop, model)) return;
    const int clip = character_clip(character, name);
    if (clip < 0) return;
    const AnimLayer layer = {clip, time, loop};
    character_pose(character, NULL, &layer, 1, NULL, 0, 0, skin);
    if (bs06_mirrored(boss)) character_mirror(character, skin);
    for (uint32_t index = 0; index < character->socket_count; index++) {
        if (strcmp(character->sockets[index].name, "Center")) continue;
        const float *bone = skin[character->sockets[index].bone];
        const float *bind = character->inv_bind[character->sockets[index].bone];
        character_socket(character, "Center", (const float (*)[12])skin, model, center);
        const float axis_x[3] = {
            -(bind[0] * bone[0] + bind[3] * bone[3] + bind[6] * bone[6]),
            bind[0] * bone[1] + bind[3] * bone[4] + bind[6] * bone[7],
            bind[0] * bone[2] + bind[3] * bone[5] + bind[6] * bone[8]};
        float length = 0;
        for (int axis = 0; axis < 3; axis++) {
            forward[axis] = axis_x[0] * model[axis] + axis_x[1] * model[3 + axis] + axis_x[2] * model[6 + axis];
            length += forward[axis] * forward[axis];
        }
        length = sqrtf(length);
        if (length > 1e-6f)
            for (int axis = 0; axis < 3; axis++) forward[axis] /= length;
        return;
    }
}

/* MN9Bs06CameraPawn's Boss* states: the goal is Center plus its forward turned yaw -90 (vector >> rotator) times
   AppearDemoLocationOffset 500, facing Aviator's yaw - 30. Idling snaps there; Appearing flies (AirSpeed 2300,
   AccelRate 11500, stopping within 100) facing its velocity; AppearingStay (600, 9000, snapping within 10) first
   FaceRotation(+360), then turns with TurnRate 2 (FaceRotation lerps the unwrapped yaw); GotoStartPoint stops it;
   BossStartBattle sets it to Center + Normal(1,1,0) * 500 facing yaw 49152. */
static inline void bs06_intro_drone(BossBs05 *boss, float dt) {
    Bs06Camera *camera = &boss->d6.drones[0];
    if (!camera->active || camera->state == 3 || !camera->intro || camera->intro == 3 || !(dt >= 0) || !isfinite(dt)) return;
    const Bs06Data *data = &boss->d6;
    float center[3], forward[3];
    bs06_center_socket(boss, center, forward);
    const float target_yaw = data->intro_yaw - .523598776f;
    if (!bs06_intro_scene(boss)) {
        if (camera->phase != BS06_INTRO_POSE) camera->phase = BS06_INTRO_POSE, camera->pose_t = 0;
        camera->pose_t += dt;
        if (boss->state == BS05_INTRO && boss->intro_t < bs05_card_white(boss)) return;
        camera->intro = 3;
        camera->x = center[0] + 353.553391f - boss->plane_x;
        camera->y = center[1] + 353.553391f;
        camera->z = center[2];
        camera->vx = camera->vy = camera->vz = 0;
        camera->yaw = -1.5707963268f;
        return;
    }
    camera->pose_t += dt;
    const int phase = data->intro_phase;
    const float goal[3] = {center[0] + forward[1] * 500 - boss->plane_x, center[1] - forward[0] * 500, center[2] + forward[2] * 500};
    if (phase == BS06_INTRO_TV || camera->phase < 0) {
        camera->x = goal[0];
        camera->y = goal[1];
        camera->z = goal[2];
        camera->yaw = target_yaw;
    }
    if (phase == BS06_INTRO_STAY && camera->phase != BS06_INTRO_STAY) camera->yaw += 6.2831853072f;
    camera->phase = phase;
    if (phase == BS06_INTRO_APPEAR || phase == BS06_INTRO_STAY) {
        const int stay = phase == BS06_INTRO_STAY;
        const float speed = stay ? 600 : 2300, accel = stay ? 9000 : 11500;
        const float d[3] = {goal[0] - camera->x, goal[1] - camera->y, goal[2] - camera->z};
        const float distance = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (distance > (stay ? 10 : 100)) {
            camera->vx += d[0] / distance * accel * dt;
            camera->vy += d[1] / distance * accel * dt;
            camera->vz += d[2] / distance * accel * dt;
            const float v = sqrtf(camera->vx * camera->vx + camera->vy * camera->vy + camera->vz * camera->vz);
            if (v > speed) camera->vx *= speed / v, camera->vy *= speed / v, camera->vz *= speed / v;
        } else {
            camera->vx = camera->vy = camera->vz = 0;
            if (stay) camera->x = goal[0], camera->y = goal[1], camera->z = goal[2];
        }
        camera->x += camera->vx * dt;
        camera->y += camera->vy * dt;
        camera->z += camera->vz * dt;
        if (!stay) camera->yaw = atan2f(camera->vy, camera->vx);
        else camera->yaw += (target_yaw - camera->yaw) * fminf(1, 2 * dt);
    } else if (phase == BS06_INTRO_GOTO) {
        camera->vx = camera->vy = camera->vz = 0;
        camera->intro = 2;
    } else if (phase == BS06_INTRO_WAIT) camera->yaw = target_yaw;
}

static inline void bs06_spawn_bomb(BossBs05 *boss, float y) {
    for (unsigned index = 0; index < BS06_BOMBS; index++) {
        Bs06Bomb *bomb = &boss->d6.bombs[index];
        if (bomb->active) continue;
        *bomb = (Bs06Bomb){.active = 1, .facing = boss->facing, .y = y,
                           .z = boss->arena[1] + 83 + 512, .timer = 1};
        return;
    }
}

static inline void bs06_bombs_update(BossBs05 *boss, Player *player, float dt) {
    float bounds[4];
    player_box(player, bounds);
    for (unsigned index = 0; index < BS06_BOMBS; index++) {
        Bs06Bomb *bomb = &boss->d6.bombs[index];
        if (!bomb->active) continue;
        const float old_z = bomb->z;
        bomb->timer -= dt;
        /* StateFalling.UpdateRotation approaches 180 degrees from the release pitch of 360. */
        bomb->pitch = fmaxf(-3.14159265f, bomb->pitch - .523598776f * dt);
        /* MN9Bs06MissilePawn: PHYS_Falling, CustomGravityScaling .4 of the game's measured 3600 fall (Beck's jumps,
           the freeze shell), MN9Pawn.TerminalVelocity 1300: from MoveHeightHigh it lands (Landed: Bomb) before its
           Lifetime 1 runs out. */
        bomb->vz = fmaxf(bomb->vz - 0.4f * 3600.0f * dt, -1300.0f);
        bomb->z += bomb->vz * dt;
        if (boss->level && boss->grid) {
            const float floor = collide_down(boss->grid, boss->level, bomb->y, old_z, bomb->z);
            if (floor > COLLIDE_NO_GROUND * 0.5f) bomb->z = floor, bomb->timer = 0;
        }
        const int touching = bomb->y > bounds[0] - 30 && bomb->y < bounds[2] + 30 &&
                             bomb->z > bounds[1] - 30 && bomb->z < bounds[3] + 30;
        if (touching) bomb->timer = 0;
        if (bomb->timer <= 0) {
            /* HurtRadius(3, 160) reaches Beck's collision, not his centre */
            const float dy = bomb->y - fminf(fmaxf(bomb->y, bounds[0]), bounds[2]);
            const float dz = bomb->z - fminf(fmaxf(bomb->z, bounds[1]), bounds[3]);
            if (dy * dy + dz * dz < 160.0f * 160.0f) player_hurt_combat(player, 3, bomb->y);
            if (boss->d6.explosion_count < 16) {
                float *position = boss->d6.explosions[boss->d6.explosion_count++];
                position[0] = boss->plane_x;
                position[1] = bomb->y;
                position[2] = bomb->z;
            }
            bomb->active = 0;
        }
    }
}

static inline void bs06_hunt_appear(BossBs05 *boss) {
    const int side = bs05_rand(boss) & 1;
    boss->facing = side ? -1 : 1;
    boss->y = bs06_center(boss) + (side ? 586 : -584);
    boss->z = boss->arena[1] + 83 + 512 + 2000;
    boss->d6.x = 0;
    boss->d6.from_z = boss->z;
    boss->d6.hunt_dives = 0;
    bs05_state(boss, BS06_HUNT_APPEAR);
}

static inline void bs06_leave(BossBs05 *boss, int powered_hunt_exit) {
    boss->d6.powered_hunt_exit = powered_hunt_exit;
    for (unsigned index = 0; index < 4; index++) bs06_camera_leave(&boss->d6.drones[index]);
    boss->vy = boss->vz = 0;
    boss->d6.from_y = boss->y;
    boss->d6.from_z = boss->z;
    boss->d6.from_x = boss->d6.x;
    bs05_state(boss, BS06_LEAVE);
}

static inline int bs06_hunt_update(BossBs05 *boss, float dt) {
    Bs06Data *data = &boss->d6;
    if (!(dt >= 0) || !isfinite(dt)) return 0;
    boss->state_t += dt;
    if (boss->state == BS06_HUNT_STAY || boss->state == BS06_HUNT_HERALD ||
        boss->state == BS06_HUNT_DIVE)
        data->hunt_remaining = fmaxf(0, data->hunt_remaining - dt);
    switch (boss->state) {
    case BS06_HUNT_APPEAR: {
        const float fraction = fminf(1, boss->state_t / 2);
        const float shifted = fraction - 1;
        const float eased = 1 + 2 * shifted * shifted * shifted + shifted * shifted;
        boss->z = data->from_z - 2000 * eased;
        if (fraction == 1) {
            data->hunt_remaining = 8;
            bs05_state(boss, BS06_HUNT_STAY);
        }
        break;
    }
    case BS06_HUNT_STAY:
        if (boss->state_t >= (data->weak ? 1 : 0.7f)) {
            if (data->hunt_remaining <= 0) bs06_leave(boss, 1);
            else bs05_state(boss, BS06_HUNT_HERALD);
        }
        break;
    case BS06_HUNT_HERALD:
        if (boss->state_t >= 0.25f) {
            bs06_hunt_begin(boss, boss->arena[1], data->freeze > 0 ? 0.7f : 1);
            data->hunt_dives++;
            bs05_state(boss, BS06_HUNT_DIVE);
        }
        break;
    case BS06_HUNT_DIVE:
        bs06_hunt_step(boss, dt);
        if (!data->hunt_phase) bs05_state(boss, BS06_HUNT_STAY);
        break;
    case BS06_LEAVE: {
        const float fraction = fminf(1, boss->state_t / 2);
        const float remaining = 1 - fraction;
        data->x = data->from_x + 1000 * (1 - remaining * remaining * remaining);
        boss->y = data->from_y;
        boss->z = data->from_z + 2500 * fraction * fraction * fraction;
        if (fraction == 1) {
            bs05_state(boss, BS06_STAY);
            return 1;
        }
        break;
    }
    default:
        boss->state_t -= dt;
        break;
    }
    return 0;
}

static inline void bs06_shuffle(BossBs05 *boss, int *bag, int count) {
    for (int index = 0; index < count; index++) bag[index] = index;
    for (int index = count - 1; index > 0; index--) {
        const int other = (int)(bs05_rand(boss) % (unsigned)(index + 1));
        const int value = bag[index];
        bag[index] = bag[other];
        bag[other] = value;
    }
}

static inline void bs06_bomb_pass(BossBs05 *boss) {
    Bs06Data *data = &boss->d6;
    const float center = bs06_center(boss);
    boss->facing = boss->y > center ? -1 : 1;
    boss->y = center - boss->facing * 1200;
    boss->z = boss->arena[1] + 83 + ((data->passes & 1) ? 384 : 512);
    boss->vy = 0;
    data->x = 0;
    data->bomb_line = boss->facing > 0 ? 0 : (data->passes & 1) ? 4 : 5;
    bs05_state(boss, BS06_BOMB_MOVE);
}

static inline void bs06_leaf_pass(BossBs05 *boss) {
    Bs06Data *data = &boss->d6;
    static const float origins[2][3] = {{-334, 366, -1034}, {306, -394, 1006}};
    const float center_v = boss->arena[1] + 83 + 256 - 50;
    boss->y = bs06_center(boss) + origins[data->leaf_type & 1][data->passes];
    data->leaf_direction = boss->z > center_v ? -1 : 1;
    boss->z = center_v + (data->leaf_direction > 0 ? -970 : 880);
    boss->facing = boss->y > bs06_center(boss) ? -1 : 1;
    data->x = 0;
    data->from_z = boss->z;
    data->leaf_shot = 0;
    if (!data->passes) {
        data->to_z = boss->z + 1800 * data->leaf_direction;
        data->duration = 1;
        data->passes++;
        bs05_state(boss, BS06_LEAF_MOVE);
    } else {
        data->to_z = boss->z + 420 * data->leaf_direction;
        data->duration = 0.8f;
        bs05_state(boss, BS06_LEAF_STANDBY);
    }
}

static inline void bs06_begin_action(BossBs05 *boss, int action) {
    Bs06Data *data = &boss->d6;
    boss->action = action;
    boss->vy = boss->vz = 0;
    data->passes = 0;
    if (action == BS06_LOCATION_HUNT) {
        data->drone_created = 0;
        bs05_state(boss, BS06_HUNT_APPEAR_HERALD);
    }
    else if (action == BS06_BOMB_DROP) {
        if (!data->bomb_bag_ready || data->bomb_index == 3) {
            bs06_shuffle(boss, data->bomb_bag, 3);
            data->bomb_index = 0;
            data->bomb_bag_ready = 1;
        }
        data->bomb_pattern = data->bomb_bag[data->bomb_index++];
        data->bomb_variant = bs05_rand(boss) & 1;
        bs05_state(boss, BS06_BOMB_HERALD);
    } else if (action == BS06_FALLING_LEAF) {
        if (!data->leaf_bag_ready || data->leaf_index == 4) {
            bs06_shuffle(boss, data->leaf_bag, 4);
            data->leaf_index = 0;
            data->leaf_bag_ready = 1;
        }
        data->leaf_type = data->leaf_bag[data->leaf_index++];
        boss->z = boss->arena[1] + 83 + 256 - 50 + (data->leaf_type < 2 ? 880 : -970);
        bs05_state(boss, BS06_LEAF_HERALD);
    } else {
        data->freeze = 0;
        data->x = 1000;
        data->sweep_speed = data->sweep_remainder = 0;
        data->sweep_pose_t = -1;
        boss->y = bs06_center(boss) + 53;
        boss->z = boss->arena[1] + 83 + 256 + 1200;
        data->from_z = boss->z;
        boss->facing = 1;
        boss->bat.ex_flag = 1;  /* StateSweepHerald.InitLocation sets ExModeFlag: Kismet opens MS0017 */
        bs05_state(boss, BS06_SWEEP_HERALD);
    }
}

static inline int bs06_bomb_enabled(const BossBs05 *boss, int line) {
    static const unsigned masks[3][2][2] = {
        {{63, 14}, {63, 14}}, {{7, 15}, {7, 15}}, {{45, 25}, {45, 25}}
    };
    static const unsigned advanced[3][2][2] = {
        {{63, 15}, {63, 30}}, {{7, 30}, {56, 15}}, {{45, 25}, {45, 19}}
    };
    const Bs06Data *data = &boss->d6;
    const unsigned mask = data->half_health_started ? advanced[data->bomb_pattern][data->bomb_variant][data->passes & 1]
                                                   : masks[data->bomb_pattern][data->bomb_variant][data->passes & 1];
    return (mask >> line) & 1;
}

static inline void bs06_bomb_releases(BossBs05 *boss) {
    static const float lines[2][6] = {{-944, -584, -364, 326, 586, 1006}, {-634, -140, -3, 127, 636, 0}};
    Bs06Data *data = &boss->d6;
    const int row = data->passes & 1;
    while (data->bomb_line >= 0 && data->bomb_line < (row ? 5 : 6)) {
        const float line = bs06_center(boss) + lines[row][data->bomb_line];
        if ((boss->y - line) * boss->facing < 0) break;
        if (bs06_bomb_enabled(boss, data->bomb_line) && !(data->weak && data->passes == 1))
            bs06_spawn_bomb(boss, line);
        data->bomb_line += boss->facing;
    }
}

static inline float bs06_leaf_height(const BossBs05 *boss, int index) {
    const int up = boss->d6.leaf_direction > 0;
    if (boss->d6.half_health_started) {
        static const float up_prefix[3] = {-110, -95, -55}, down_prefix[3] = {730, 715, 675};
        return boss->arena[1] + 18 + (index < 3 ? (up ? up_prefix[index] : down_prefix[index]) :
                                                       (up ? (index - 3) * 80 : (11 - index) * 80));
    }
    static const float up_prefix[2] = {-192, -96}, down_prefix[2] = {668, 616};
    return boss->arena[1] + 78 + (index < 2 ? (up ? up_prefix[index] : down_prefix[index]) :
                                                   (up ? (index - 2) * 130 : (6 - index) * 130));
}

static inline void bs06_leaf_fire(BossBs05 *boss, Enemies *enemies) {
    Bs06Data *data = &boss->d6;
    if (data->passes <= 1 || (data->leaf_direction > 0 && boss->state_t <= 0.1f)) return;
    float fire[3];
    bs06_fire_position(boss, fire);
    const int count = data->half_health_started ? (data->leaf_direction > 0 ? 16 : 15) :
                                                 (data->leaf_direction > 0 ? 9 : 10);
    while (data->leaf_shot < count - 1) {
        const float height = bs06_leaf_height(boss, data->leaf_shot);
        if ((fire[2] - height) * data->leaf_direction < 0) break;
        data->leaf_shot++;
        if (!data->weak || !(data->leaf_shot & 1)) {
            enemies_fire(enemies, fire[1], height, boss->facing * 2000, 0, 3, 0, 0, 2);
            data->shots_pending++;
        }
    }
}

static inline void bs06_normal_update(BossBs05 *boss, Enemies *enemies, int health, float dt) {
    if (!(dt >= 0) || !isfinite(dt)) return;
    if (boss->state >= BS06_HUNT_HERALD && boss->state <= BS06_LEAVE) {
        bs06_hunt_update(boss, dt);
        return;
    }
    Bs06Data *data = &boss->d6;
    boss->state_t += dt;
    const float rate = data->freeze > 0 ? 0.7f : 1;
    switch (boss->state) {
    case BS06_STAY:
        if (boss->state_t >= 0.2f) {
            if (data->damaged_stay) {
                data->damaged_stay = 0;
                bs06_leave(boss, 0);
            } else bs06_begin_action(boss, bs06_next_action(boss, health));
        }
        break;
    case BS06_HUNT_APPEAR_HERALD:
        if (!data->drone_created && boss->state_t >= .5f) {
            bs06_create_camera(boss);
            data->drone_created = 1;
        }
        if (boss->state_t >= 1.7f) bs06_hunt_appear(boss);
        break;
    case BS06_BOMB_HERALD:
        if (boss->state_t >= 0.5f) bs06_bomb_pass(boss);
        break;
    case BS06_BOMB_MOVE:
        boss->vy = fminf(2500 * rate, fabsf(boss->vy) + 2500 * 8196 * dt) * boss->facing;
        boss->y += boss->vy * dt;
        bs06_bomb_releases(boss);
        if (boss->state_t >= (data->freeze > 0 ? 2.4f : 1.2f)) {
            data->passes++;
            boss->vy = 0;
            bs05_state(boss, BS06_BOMB_STAY);
        }
        break;
    case BS06_BOMB_STAY:
        if (boss->state_t >= 0.6f) {
            if (data->passes >= 2) bs05_state(boss, BS06_STAY);
            else bs06_bomb_pass(boss);
        }
        break;
    case BS06_LEAF_HERALD:
        if (boss->state_t >= 0.5f) bs06_leaf_pass(boss);
        break;
    case BS06_LEAF_STANDBY: {
        const float fraction = fminf(1, boss->state_t * rate / data->duration);
        boss->z = data->from_z + (data->to_z - data->from_z) * sinf(fraction * 1.570796327f);
        if (fraction == 1) {
            data->from_z = boss->z;
            data->to_z = boss->z + 1330 * data->leaf_direction;
            data->duration = 2.3f;
            data->passes++;
            bs05_state(boss, BS06_LEAF_MOVE);
        }
        break;
    }
    case BS06_LEAF_MOVE: {
        const float fraction = fminf(1, boss->state_t * rate / data->duration);
        const float eased = data->passes > 1 ? fraction * fraction * (1.4f * fraction - 0.4f) : fraction;
        boss->z = data->from_z + (data->to_z - data->from_z) * eased;
        bs06_leaf_fire(boss, enemies);
        if (fraction == 1) bs05_state(boss, BS06_LEAF_STAY);
        break;
    }
    case BS06_LEAF_STAY:
        if (boss->state_t >= 0.4f) {
            if (data->passes >= 3) bs05_state(boss, BS06_STAY);
            else bs06_leaf_pass(boss);
        }
        break;
    default:
        boss->state_t -= dt;
        break;
    }
}

static inline void bs06_box(const BossBs05 *boss, float box[4]) {
    box[0] = boss->y - 83;
    box[1] = boss->z + 78 - 83;
    box[2] = boss->y + 83;
    box[3] = boss->z + 78 + 83;
}

static inline int bs06_contact_box(const BossBs05 *boss, float box[4]) {
    const float *previous = boss->d6.previous;
    const float dx = boss->d6.x - previous[0];
    if (fabsf(dx) < .00001f) {
        bs06_box(boss, box);
        return fabsf(boss->d6.x) <= 32;
    }
    const float first = (-32 - previous[0]) / dx, last = (32 - previous[0]) / dx;
    const float enter = fmaxf(0, fminf(first, last)), leave = fminf(1, fmaxf(first, last));
    if (enter > leave) return 0;
    const float dy = boss->y - previous[1], dz = boss->z - previous[2];
    const float from_y = previous[1] + dy * enter, to_y = previous[1] + dy * leave;
    const float from_z = previous[2] + dz * enter, to_z = previous[2] + dz * leave;
    box[0] = fminf(from_y, to_y) - 83;
    box[1] = fminf(from_z, to_z) + 78 - 83;
    box[2] = fmaxf(from_y, to_y) + 83;
    box[3] = fmaxf(from_z, to_z) + 78 + 83;
    return 1;
}

static inline int bs06_shot_hit(Player *player, int index, const float box[4], uint64_t *hits, int target, int attachable) {
    Shot *shot = &player->shots[index];
    if (!player_shot_can_contact(shot)) {
        *hits &= ~(UINT64_C(1) << index);
        return 0;
    }
    if (shot->stuck || shot->kind == SHOT_BLAST || shot->kind == SHOT_PROPELLER ||
        (shot->kind == SHOT_FREEZE && shot->ray))
        return player_shot_boss_part(player, index, box, 20, target, attachable);
    if (shot->kind != SHOT_BUSTER) {
        /* One hit per contact: a ricochet that left the pawn's box (Touch ended) may strike it again later. */
        if (*hits >> index & 1) {
            if (shot->kind != SHOT_RICOCHET || (shot->pos[1] >= box[0] - 20 && shot->pos[1] <= box[2] + 20 &&
                                                shot->pos[2] >= box[1] - 20 && shot->pos[2] <= box[3] + 20))
                return 0;
            *hits &= ~(UINT64_C(1) << index);
        }
        const int damage = player_shot_boss_part(player, index, box, 20, target, attachable);
        if (damage) *hits |= UINT64_C(1) << index;
        return damage;
    }
    if (!shot->swept || (*hits >> index & 1) || !player_shot_before_wall(shot, box) ||
        fmaxf(shot->previous_y, shot->pos[1]) < box[0] - 20 ||
        fminf(shot->previous_y, shot->pos[1]) > box[2] + 20 ||
        fmaxf(shot->previous_z, shot->pos[2]) < box[1] - 20 ||
        fminf(shot->previous_z, shot->pos[2]) > box[3] + 20) return 0;
    const int damage = player_shot_damage(shot);
    const float entry = shot->dir > 0 ? box[0] : box[2];
    if (shot->powered) {
        *hits |= UINT64_C(1) << index;
        player_shot_impact(player, index, entry, shot->pos[2]);
    } else {
        shot->pos[1] = entry;
        player_shot_hit(player, index);
    }
    return damage;
}

static inline int bs06_boss_hittable(const BossBs05 *boss) {
    return fabsf(boss->d6.x) <= 32 && boss->state != BS05_INTRO && boss->state != BS05_DYING &&
           boss->state != BS06_ABSORB && boss->state != BS05_DEAD && boss->state != BS05_IDLE;
}

static inline int bs06_camera_hittable(const Bs06Camera *camera) {
    return camera->active && camera->state != 3 && fabsf(camera->x) <= 100;
}

/* Ricochet target ids of Aviator's MN9EnemyPawns: itself, its camera drones, its missiles (bombs). */
#define BS06_TARGET_BOSS PLAYER_TARGET_BOSS
#define BS06_TARGET_CAMERA (PLAYER_TARGET_BOSS + 1)
#define BS06_TARGET_BOMB (PLAYER_TARGET_BOSS + 5)

/* Spw08Ricochet.GetNextTarget candidates this frame: hittable, within ArrowDepthLength (10) of Beck's plane. */
static inline void bs06_ricochet_targets(const BossBs05 *boss, Player *player) {
    if (bs06_boss_hittable(boss) && fabsf(boss->d6.x) < 10) {
        float box[4];
        bs06_box(boss, box);
        player_add_boss_target(player, BS06_TARGET_BOSS, (box[0] + box[2]) * .5f, (box[1] + box[3]) * .5f);
    }
    for (int index = 0; index < 4; index++) {
        const Bs06Camera *camera = &boss->d6.drones[index];
        if (bs06_camera_hittable(camera) && fabsf(camera->x) < 10)
            player_add_boss_target(player, BS06_TARGET_CAMERA + index, camera->y, camera->z);
    }
    for (int index = 0; index < BS06_BOMBS; index++)
        if (boss->d6.bombs[index].active)
            player_add_boss_target(player, BS06_TARGET_BOMB + index, boss->d6.bombs[index].y, boss->d6.bombs[index].z);
}

/* MN9Shell_Spw08Ricochet.CalcReflection after HitTouch: the shot struck pawn `id`, so it turns to the nearest
   other target (Shade's shot off a camera drone flies on into Aviator) or mirrors off it. */
static inline void bs06_ricochet_struck(Player *player, int index, int id) {
    if (player->shots[index].kind != SHOT_RICOCHET) return;
    player_shot_target(player, index, id);
    player_ricochet_resolve(player);
}

static inline void bs06_cameras_damage(BossBs05 *boss, Player *player) {
    for (unsigned index = 0; index < 4; index++) {
        Bs06Camera *camera = &boss->d6.drones[index];
        if (!bs06_camera_hittable(camera)) continue;
        const float box[4] = {camera->y - 50, camera->z - 50, camera->y + 50, camera->z + 50};
        for (int shot = 0; shot < PLAYER_MAX_SHOTS; shot++) {
            const int damage = bs06_shot_hit(player, shot, box, &camera->shot_hits, BS06_TARGET_CAMERA + (int)index, 1);
            camera->accumulation += damage;
            if (damage) {
                bs06_ricochet_struck(player, shot, BS06_TARGET_CAMERA + (int)index);
                if (!camera->intro && camera->state == 2 && camera->hit_hold <= 0) {
                    camera->hit_t = 0;
                    camera->hit_hold = (boss->d6.difficulty ? .3f : 1.0f) + .2f;
                }
            }
        }
        if (camera->accumulation >= 120) bs06_camera_leave(camera);
    }
}

static inline AnimLayer bs06_camera_pose(const Character *model, const Bs06Camera *camera) {
    if (camera->intro && camera->phase < BS06_INTRO_POSE)
        return (AnimLayer){character_clip(model, "Bs06_Camera_DemoStay"), camera->pose_t, 1};
    if (camera->hit_hold > .2f) {
        const int damage = character_clip(model, "Bs06_Camera_Damage");
        const float length = character_clip_length(model, damage);
        if (length > camera->hit_t) return (AnimLayer){damage, camera->hit_t, 0};
        return (AnimLayer){character_clip(model, "Bs06_Camera_Staggers"), camera->hit_t - length, 1};
    }
    return (AnimLayer){character_clip(model, "Bs06_Camera_Stay"), camera->pose_t, 1};
}

static inline void bs06_camera_skin(const Character *model, const Bs06Camera *camera, float skin[128][12]) {
    const AnimLayer pose = bs06_camera_pose(model, camera);
    character_pose(model, &pose, &pose, 0, NULL, 0, 0, skin);
}

static inline int bs06_camera_model(const BossBs05 *boss, unsigned index, float model[12]) {
    if (index >= 4 || !boss->d6.drones[index].active) return 0;
    const Bs06Camera *camera = &boss->d6.drones[index];
    /* Mirror UE's X axis when converting the yaw, not the mesh when it changes direction. */
    const float yaw = 3.14159265f - camera->yaw;
    const float c = cosf(yaw) * 1.25f, s = sinf(yaw) * 1.25f;
    const float transform[12] = {c, s, 0, -s, c, 0, 0, 0, 1.25f, boss->plane_x + camera->x, camera->y, camera->z};
    memcpy(model, transform, sizeof(transform));
    return 1;
}

/* SweepHerald installs HitShield; KamikazeRise.EndState restores the normal hit info. */
static inline int bs06_shielded(const BossBs05 *boss) {
    return (boss->state >= BS06_SWEEP_HERALD && boss->state <= BS06_KAMIKAZE_TACKLE) ||
           boss->state == BS06_KAMIKAZE_RISE;
}

/* MissilePawn.StartWeaken is empty. PlayDying cancels Bomb and plays the missile-break effect instead. */
static inline void bs06_break_bomb(BossBs05 *boss, Player *player, unsigned index) {
    Bs06Data *data = &boss->d6;
    Bs06Bomb *bomb = &data->bombs[index];
    bomb->active = 0;
    if (data->bomb_break_count < BS06_BOMBS) {
        float *pos = data->bomb_breaks[data->bomb_break_count++];
        pos[0] = boss->plane_x;
        pos[1] = bomb->y;
        pos[2] = bomb->z;
    }
    for (int i = 0; i < player->boss_target_count; i++) {
        if (player->boss_targets[i].id != BS06_TARGET_BOMB + (int)index) continue;
        memmove(&player->boss_targets[i], &player->boss_targets[i + 1],
                (size_t)(--player->boss_target_count - i) * sizeof(player->boss_targets[0]));
        break;
    }
}

static inline void bs06_combat_damage(BossBs05 *boss, Player *player) {
    float box[4];
    bs06_box(boss, box);
    if (bs06_boss_hittable(boss)) {
        const int shield = bs06_shielded(boss);
        if (!shield) player_add_ray_boss_target(player, BS06_TARGET_BOSS, box);
        for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
            if (shield) {
                Shot *shot = &player->shots[index];
                if (!shot->swept || !player_shot_can_contact(shot) || !player_shot_before_wall(shot, box) ||
                    !boss_segment_hit(shot->previous_y, shot->previous_z, shot->pos[1], shot->pos[2], box)) continue;
                const float y = shot->pos[1];
                shot->pos[1] = shot->dir > 0 ? box[0] : box[2];
                if (player_shot_shield(player, index, boss->y)) {
                    if (boss->d6.reflect_count < 4) {
                        float *at = boss->d6.reflect_pos[boss->d6.reflect_count++];
                        at[0] = boss->plane_x;
                        at[1] = shot->pos[1];
                        at[2] = shot->pos[2];
                    }
                } else shot->pos[1] = y;
                continue;
            }
            const float rate = boss_shot_rate(&BOSS_RATES_BS06, player, &player->shots[index]);
            const int damage = bs06_shot_hit(player, index, box, &boss->shot_hits, BS06_TARGET_BOSS, 1);
            if (damage) bs06_ricochet_struck(player, index, BS06_TARGET_BOSS);
            if (!damage || boss->d6.weak ||
                (boss->invincible > 0 && player->shots[index].blast_followup != BS06_TARGET_BOSS)) continue;
            boss->weaken += boss_scaled_damage(damage, rate);
            boss->flash = .08f;
            boss->invincible = .1f;
            if (player->shots[index].kind == SHOT_FREEZE) boss->d6.freeze = 10;
        }
        float attack[4];
        if (!player->attack.boss_hit && player_attack_box(player, attack) &&
            attack[0] < box[2] && attack[2] > box[0] && attack[1] < box[3] && attack[3] > box[1]) {
            player->attack.boss_hit = 1;
            const int zone = player_attack_zone(player) &&
                             (player->character == PLAYER_RAY || player->weapon != PLAYER_WEAPON_PYRO);
            if (shield && !zone) player_tackle_bump(player);
            if ((!shield || zone) && !boss->d6.weak && boss->invincible <= 0) {
                const float rate = boss_attack_rate(&BOSS_RATES_BS06, player);
                boss->weaken += boss_scaled_damage(player_attack_damage(player), rate);
                boss->flash = .08f;
                boss->invincible = .1f;
                player_boss_attack_struck(player, BS06_TARGET_BOSS, box);
                player_ray_tackle_bump(player);
            }
        }
    }
    float attack[4];
    const int melee = player_attack_box(player, attack) ? player_attack_damage(player) : 0;
    for (unsigned bomb_index = 0; bomb_index < BS06_BOMBS; bomb_index++) {
        Bs06Bomb *bomb = &boss->d6.bombs[bomb_index];
        if (!bomb->active) continue;
        const float bounds[4] = {bomb->y - 30, bomb->z - 30, bomb->y + 30, bomb->z + 30};
        if (melee >= BS06_BOMB_HEALTH && attack[0] < bounds[2] && attack[2] > bounds[0] &&
            attack[1] < bounds[3] && attack[3] > bounds[1]) {
            bs06_break_bomb(boss, player, bomb_index);
            continue;
        }
        const int target = BS06_TARGET_BOMB + (int)bomb_index;
        for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
            const int hit = bs06_shot_hit(player, index, bounds, &bomb->shot_hits, target, 1);
            if (!hit) continue;
            bomb->damage += hit;
            if (bomb->damage >= BS06_BOMB_HEALTH) {
                bs06_break_bomb(boss, player, bomb_index);
                /* CalcReflection may redirect after a kill, but never mirrors off a dead pawn. */
                Shot *shot = &player->shots[index];
                if (shot->kind == SHOT_RICOCHET) shot->retarget = 1, shot->boss_hit = 0;
            }
            bs06_ricochet_struck(player, index, target);
            if (!bomb->active) break;
        }
    }
}

static inline int bs06_combat(BossBs05 *boss, Player *player, int *health, float dt) {
    Bs06Data *data = &boss->d6;
    boss->flash = fmaxf(0, boss->flash - dt);
    boss->invincible = fmaxf(0, boss->invincible - dt);
    data->freeze = fmaxf(0, data->freeze - dt);
    bs06_schedule_tick(boss, dt);
    bs06_combat_damage(boss, player);
    if (data->weak) {
        boss->weak_t += dt;
        data->heal_timer -= dt;
        while (data->heal_timer <= 0 && data->weak) {
            boss->weaken = fmaxf(0, boss->weaken - BS06_HEAL_WEAKEN);
            data->heal_timer += 1;
            if (boss->weaken == 0) data->weak = 0;
        }
    } else if (*health > 0 && boss->weaken >= fminf(BS06_WEAKEN, *health)) {
        boss->weaken = fminf(BS06_WEAKEN, *health);
        data->weak = 1;
        player->tackle_bump = 0;
        data->heal_timer = 3;
        boss->weak_t = 0;
    }
    float body[4], bounds[4];
    const int at_plane = bs06_contact_box(boss, body);
    if (!at_plane) return 0;
    player_box(player, bounds);
    const int vertical = bounds[1] < body[3] && bounds[3] > body[1];
    const int dash = player->dashing || player->swept_dash || player->swoop == SWOOP_DIVE;
    if (data->weak && !bs06_shielded(boss) && dash && vertical && player->dead_time <= 0 &&
        boss->state != BS06_ABSORB && bounds[0] < body[2] + 200 && bounds[2] > body[0] - 200) {
        bs06_notify_resorption(boss);
        *health = (int)fmaxf(0, *health - boss->weaken);
        boss->absorb_level = enemy_resorption_level(boss->weak_t);
        boss->absorb_pos[0] = boss->plane_x;
        boss->absorb_pos[1] = boss->y;
        boss->absorb_pos[2] = boss->z + 78;
        memcpy(boss->xel_pos, boss->absorb_pos, sizeof(boss->xel_pos));
        boss->xel_speed = 0;
        boss->xel_life = *health > 0 ? 3 : 0;
        boss->slow_delay = .01f;
        boss->weaken = 0;
        data->weak = 0;
        data->hunt_phase = 0;
        data->damage_direction = player->vy * boss->facing > 0 ? boss->facing : -boss->facing;
        boss->vy = 0;
        boss->vz = 750;
        if (data->advanced_ready) {
            data->advanced_ready = 0;
            data->advanced_timer = 0;
            data->advanced = 1;
        }
        if (*health <= 0)
            memset(data->drones, 0, sizeof(data->drones));
        bs05_state(boss, *health > 0 ? BS06_ABSORB : BS05_DYING);
        return 1;
    }
    if (!data->weak && vertical && bounds[0] < body[2] && bounds[2] > body[0] &&
        boss->state != BS05_INTRO && boss->state != BS06_ABSORB && boss->state != BS05_DYING &&
        boss->state != BS05_IDLE && boss->state != BS05_DEAD && player->dead_time <= 0)
        player_hurt_combat(player, boss->state == BS06_KAMIKAZE_TACKLE ? 8 : 4, boss->y);
    return 0;
}

static inline void bs06_sweep_fire(BossBs05 *boss, Enemies *enemies) {
    const Character *character = boss->d6.model;
    float skin[128][12], model[12], time;
    const char *name;
    int loop;
    const int posed = character && character->bone_count <= 128 && bs06_pose(boss, &name, &time, &loop, model);
    if (posed) bs06_skin_pose(boss, character, skin);
    for (int gun = 0; gun < 2; gun++) {
        float from[3] = {boss->plane_x + boss->d6.x, boss->y, boss->z + 78};
        if (posed) character_socket(character, gun ? "FireR" : "FireL", (const float (*)[12])skin, model, from);
        const float y_angle = bs05_rand(boss) * (6.28318531f / 32768.0f);
        const float z_angle = bs05_rand(boss) * (6.28318531f / 32768.0f);
        const float direction[3] = {-1, cosf(y_angle) * .025f, sinf(z_angle) * .025f};
        float waypoint[3], target[3];
        for (int axis = 0; axis < 3; axis++) {
            waypoint[axis] = from[axis] + direction[axis] * 100;
            target[axis] = from[axis] + direction[axis] * 10000;
        }
        const int index = enemies_fire_depth(enemies, from, waypoint, target, 4000, 2);
        if (index >= 0) {
            EnemyBullet *bullet = &enemies->bullets[index];
            bullet->depth_leg = 2;
            bullet->radius = 3;
            bullet->fx_kind = BULLET_FX_BS06_SWEEP;
            /* Retire offscreen (-3000 is behind the arena camera), before the 20 shots/s fill the pool. */
            bullet->life = (from[0] - boss->plane_x + 3000) / -bullet->vx;
            boss->d6.shots_pending++;
        }
    }
    boss->d6.sweep_pose_t = 0;  /* FireSweep samples both sockets, then restarts AnimActionState 7. */
}

static inline void bs06_sweep_advance(BossBs05 *boss, const Player *player, float dt) {
    Bs06Data *data = &boss->d6;
    if (data->sweep_pose_t >= 0) data->sweep_pose_t += dt;
    if (boss->state != BS06_SWEEP_TRACK) return;
    data->sweep_remainder += dt;
    while (data->sweep_remainder >= 1.0f / 60) {
        data->sweep_remainder -= 1.0f / 60;
        const float dy = player->y - boss->y, dz = player->z + 64 - boss->z;
        const float distance = hypotf(dy, dz);
        data->sweep_speed = fminf(distance, data->sweep_speed + 10.0f / 60);
        if (distance > 0) {
            boss->y += dy * data->sweep_speed / distance;
            boss->z += dz * data->sweep_speed / distance;
        }
    }
}

static inline void bs06_advanced_update(BossBs05 *boss, Player *player, Enemies *enemies, float dt) {
    Bs06Data *data = &boss->d6;
    data->previous[0] = data->x;
    data->previous[1] = boss->y;
    data->previous[2] = boss->z;
    const float previous_t = boss->state_t;
    boss->state_t += dt;
    switch (boss->state) {
    case BS06_SWEEP_HERALD:
        if (boss->state_t >= .2f) bs05_state(boss, BS06_SWEEP_APPEAR);
        break;
    case BS06_SWEEP_APPEAR: {
        const float fraction = fminf(1, boss->state_t / 2), shifted = fraction - 1;
        boss->z = data->from_z - 1200 * (1 + 2.3f * shifted * shifted * shifted + 1.3f * shifted * shifted);
        if (fraction == 1) bs05_state(boss, BS06_SWEEP_STAY);
        break;
    }
    case BS06_SWEEP_STAY:
        if (boss->state_t >= 1.0f - 1e-5f) bs05_state(boss, BS06_SWEEP_WINDUP);
        break;
    case BS06_SWEEP_WINDUP:
        if (boss->state_t >= .4f - 1e-5f) bs05_state(boss, BS06_SWEEP_FOLLOW);
        break;
    case BS06_SWEEP_FOLLOW:
    case BS06_SWEEP_TRACK: {
        const int stationary = boss->state == BS06_SWEEP_FOLLOW;
        const int volleys = stationary ? 10 : 30;
        const float duration = stationary ? 1 : 3;
        float elapsed = previous_t;
        while (boss->shots < volleys) {
            const float fire_at = .1f * (boss->shots + 1);
            if (boss->state_t + 1e-5f < fire_at) break;
            bs06_sweep_advance(boss, player, fmaxf(0, fire_at - elapsed));
            bs06_sweep_fire(boss, enemies);
            elapsed = fire_at;
            boss->shots++;
        }
        bs06_sweep_advance(boss, player, fmaxf(0, fminf(boss->state_t, duration) - elapsed));
        /* The two FireSweep timers are separate: StateSweepFollowHerald has a zero-second wait. */
        if (boss->state_t + 1e-5f >= duration)
            bs05_state(boss, stationary ? BS06_SWEEP_TRACK : BS06_KAMIKAZE_HERALD);
        break;
    }
    case BS06_KAMIKAZE_HERALD:
        if (boss->state_t >= .95f) {
            const float vector[3] = {-data->x, data->camera[1] - boss->y, data->camera[2] - 350 - boss->z};
            const float length = sqrtf(vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2]);
            for (int axis = 0; axis < 3; axis++)
                data->tackle_base[axis] = data->tackle_direction[axis] = vector[axis] / fmaxf(1, length);
            /* InitRot faces along -X, minus 90 degrees; the mesh RotOrigin is another -90. */
            data->tackle_yaw = data->tackle_pose_t = 0;
            bs05_state(boss, BS06_KAMIKAZE_TACKLE);
        }
        break;
    case BS06_KAMIKAZE_TACKLE: {
        float direction[3] = {-data->x, player->y - boss->y, player->z + 84 - boss->z};
        const float length = sqrtf(direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2]);
        float dot = 0;
        for (int axis = 0; axis < 3; axis++) {
            direction[axis] /= fmaxf(1, length);
            dot += direction[axis] * data->tackle_base[axis];
        }
        const float cone = (data->difficulty == 1 ? 10 : 5) * .0174532925f;
        const float cosine = cosf(cone), sine = sinf(cone);
        if (dot < cosine) {
            float tangent[3], tangent_length = 0;
            for (int axis = 0; axis < 3; axis++) {
                tangent[axis] = direction[axis] - dot * data->tackle_base[axis];
                tangent_length += tangent[axis] * tangent[axis];
            }
            tangent_length = sqrtf(tangent_length);
            for (int axis = 0; axis < 3; axis++)
                direction[axis] = data->tackle_base[axis] * cosine + tangent[axis] / fmaxf(.00001f, tangent_length) * sine;
        }
        memcpy(data->tackle_direction, direction, sizeof(direction));
        const float yaw = atan2f(-direction[1], -direction[0]);
        const float turn = .523598776f * dt;  /* UpdateRotParam caps the turn at 0.5 degrees per 60 Hz tick. */
        data->tackle_yaw += fmaxf(-turn, fminf(turn, yaw - data->tackle_yaw));
        data->tackle_pose_t += dt;
        const float fraction = fminf(1, boss->state_t / .5f);
        data->tackle_speed = 10000 * fraction * fraction;
        data->x += direction[0] * data->tackle_speed * dt;
        boss->y += direction[1] * data->tackle_speed * dt;
        boss->z += direction[2] * data->tackle_speed * dt;
        if (data->x < 0) bs05_state(boss, BS06_KAMIKAZE_RISE);
        break;
    }
    case BS06_KAMIKAZE_RISE:
        data->tackle_pose_t += dt;
        data->tackle_direction[0] -= 2 * dt;
        data->tackle_direction[2] += 1.5f * dt;
        data->x += data->tackle_direction[0] * data->tackle_speed * dt;
        boss->y += data->tackle_direction[1] * data->tackle_speed * dt;
        boss->z += data->tackle_direction[2] * data->tackle_speed * dt;
        if (boss->z > boss->arena[1] + 83 + 256 - 50 + 750) bs05_state(boss, BS06_STAY);
        break;
    default:
        boss->state_t -= dt;
        break;
    }
}

static inline void bs06_audio(BossBs05 *boss, AudioMixer *mixer) {
    unsigned camera_events = 0;
    int cameras_moving = 0;
    for (unsigned index = 0; index < 4; index++) {
        Bs06Camera *camera = &boss->d6.drones[index];
        camera_events |= camera->sound_events;
        camera->sound_events = 0;
        cameras_moving |= camera->active && ((camera->state == 2 && !camera->turning && camera->hit_hold <= 0) ||
                                             (camera->intro && bs06_intro_scene(boss)));
    }
    cameras_moving &= boss->d6.active && !boss->d6.end_scene && boss->state != BS05_IDLE &&
        boss->state != BS05_DYING && boss->state != BS05_DEAD;
    if (!mixer) {
        boss->d6.audio_state = boss->state;
        boss->d6.shots_pending = 0;
        return;
    }
    static const char *const camera_cues[3] = {"bs06_camera_fall", "bs06_camera_turn", "bs06_camera_up"};
    for (unsigned index = 0; index < 3; index++) if (camera_events & (1u << index))
        audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, camera_cues[index]), 1);
    const int camera_loop = audio_find_cue(mixer->cue_bank, "bs06_camera_move");
    if (camera_loop >= 0 && cameras_moving != boss->d6.camera_loop_on) {
        if (cameras_moving) audio_play_bank_cue(mixer, camera_loop, 1);
        else audio_stop_cue(mixer, AUDIO_BANK_CUE + camera_loop);
        boss->d6.camera_loop_on = cameras_moving;
    }
    const int changed = boss->d6.audio_state != boss->state;
    const int previous_state = boss->d6.audio_state;
    boss->d6.audio_state = boss->state;
    if (changed) {
        int voice = 0;
        switch (boss->state) {
        case BS06_HUNT_APPEAR_HERALD: voice = 1; break;
        case BS06_HUNT_APPEAR: voice = 2; break;
        case BS06_BOMB_MOVE: if (previous_state == BS06_BOMB_HERALD) voice = 3; break;
        case BS06_LEAF_MOVE:
            if (previous_state == BS06_LEAF_STANDBY) voice = boss->d6.passes == 1 ? 4 : 5;
            break;
        case BS06_SWEEP_FOLLOW: voice = 6; break;
        case BS06_KAMIKAZE_HERALD: voice = 7; break;
        case BS06_KAMIKAZE_TACKLE: voice = 8; break;
        case BS06_ABSORB: voice = 9 + (int)(bs05_rand(boss) & 1u); break;
        }
        if (voice && !boss->hold && !boss->bat.msg_open) {
            char name[32];
            snprintf(name, sizeof(name), "voice_avi_%d", voice);
            if (boss->d6.voice_cue) audio_stop_cue(mixer, AUDIO_BANK_CUE + boss->d6.voice_cue - 1);
            const int cue = audio_find_cue(mixer->cue_bank, name);
            boss->d6.voice_cue = cue + 1;
            if (cue >= 0) audio_play_bank_cue(mixer, cue, 1);
        }
        if ((boss->state == BS05_IDLE || boss->state == BS05_DYING || boss->state == BS05_DEAD) && boss->d6.voice_cue) {
            audio_stop_cue(mixer, AUDIO_BANK_CUE + boss->d6.voice_cue - 1);
            boss->d6.voice_cue = 0;
        }
        const char *name = NULL;
        switch (boss->state) {
        case BS06_HUNT_APPEAR: case BS06_HUNT_DIVE: case BS06_LEAVE:
        case BS06_LEAF_MOVE: case BS06_SWEEP_APPEAR: case BS06_KAMIKAZE_HERALD:
            name = "bs06_move";
            break;
        case BS06_BOMB_MOVE: case BS06_KAMIKAZE_TACKLE:
            name = "bs06_dash";
            break;
        }
        if (name) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, name), 1.0f);
    }
    const int shot = audio_find_cue(mixer->cue_bank, "bs06_shot");
    for (unsigned event = 0; event < boss->d6.shots_pending; event++)
        audio_play_bank_cue(mixer, shot, 1.0f);
    boss->d6.shots_pending = 0;
    const int cue = audio_find_cue(mixer->cue_bank, "bs06_rotor");
    if (cue < 0) return;
    const int playing = boss->d6.active && !boss->d6.end_scene &&
        boss->state != BS05_IDLE && boss->state != BS05_DYING && boss->state != BS05_DEAD;
    if (playing && !boss->d6.rotor_on) {
        audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
        audio_play_bank_cue(mixer, cue, 1.0f);
        boss->d6.rotor_on = 1;
    } else if (!playing && boss->d6.rotor_on) {
        audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
        boss->d6.rotor_on = 0;
    }
}

/* A socket's world position and frame: its bone's animated axes (UE's mirrored mesh X, as for Center) turned by the
   socket's RelativeRotation pitch -16384, which every Bs06 jet, wing and drone fire socket uses. */
static inline int bs06_socket_frame(const Character *character, const float (*skin)[12], const float model[12],
                                    const char *name, float position[3], float rows[9]) {
    float axes[9];
    if (!character_socket_frame(character, name, skin, model, position, axes)) return 0;
    for (int j = 0; j < 3; j++) rows[j] = -axes[6 + j], rows[3 + j] = axes[3 + j], rows[6 + j] = axes[j];
    return 1;
}

/* StateLocationHuntingLeave sleeps .25 s before StartJetEffect and StartWindEffect on its powered branch.
   Generic StateLeave starts both halfway through its two-second move. */
static inline int bs06_jets_on(const BossBs05 *boss, int wind) {
    if (boss->d6.end_scene) return 0;
    switch (boss->state) {
    case BS06_LEAVE: return boss->state_t >= (boss->d6.powered_hunt_exit ? .25f : 1.0f);
    case BS06_BOMB_HERALD: case BS06_BOMB_MOVE: case BS06_BOMB_STAY: return 1;
    case BS06_KAMIKAZE_HERALD: return wind;
    case BS06_KAMIKAZE_TACKLE: case BS06_KAMIKAZE_RISE: return 1;
    default: return 0;
    }
}

/* MN9Bs06CameraPawn.StartBoost: BossCameraIdling until BossCameraAppearingEnd, and StateMove until leave/damage. */
static inline int bs06_drone_boost(const Bs06Camera *camera) {
    return camera->active && camera->state != 3 &&
           (camera->intro == 1 || camera->intro == 2 || (camera->state == 2 && camera->hit_hold <= 0));
}

/* A component attached to a socket: deactivated, its last particles fade out still following the socket (local
   space), instead of hanging where the jet was switched off. `tracked` = position / rows are valid this frame. */
static inline void bs06_socket_fx(EffectWorld *world, int *handle, const char *system, int on, int tracked,
                                  const float position[3], const float rows[9]) {
    if (!tracked) {
        if (fx_alive(world, *handle)) fx_kill(world, *handle);
        *handle = -1;
        return;
    }
    if (on && !fx_active(world, *handle)) {
        if (fx_alive(world, *handle)) fx_kill(world, *handle);
        *handle = fx_spawn(world, effects_find(world->lib, system), position);
    } else if (!on) {
        if (!fx_alive(world, *handle)) {
            *handle = -1;
            return;
        }
        fx_deactivate(world, *handle);
    }
    fx_move(world, *handle, position);
    fx_set_basis(world, *handle, rows);
}

static inline void bs06_jet_effects(BossBs05 *boss, EffectWorld *world) {
    Bs06Data *data = &boss->d6;
    const int jets = bs06_jets_on(boss, 0), wind = bs06_jets_on(boss, 1);
    static float skin[128][12];
    float model[12], position[3], rows[9];
    const char *name;
    float time;
    int loop, fading = 0;
    for (int index = 0; index < 6; index++) fading |= fx_alive(world, data->jet_fx[index]);
    const int posed = (jets || wind || fading) && data->model && data->model->bone_count <= 128 &&
                      bs06_pose(boss, &name, &time, &loop, model);
    if (posed) bs06_skin_pose(boss, data->model, skin);
    static const char *const sockets[6] = {"L_Jet", "R_Jet", "L_Jet", "R_Jet", "L_Wing", "R_Wing"};
    static const char *const systems[3] = {"bs06_jet", "bs06_contrail", "bs06_remiges"};
    for (int index = 0; index < 6; index++) {
        const int tracked =
            posed && bs06_socket_frame(data->model, (const float (*)[12])skin, model, sockets[index], position, rows);
        bs06_socket_fx(world, &data->jet_fx[index], systems[index / 2], index < 4 ? jets : wind, tracked, position,
                       rows);
        if (index == 2 || index == 3) {
            fx_enable_dense_trail(world, data->jet_fx[index]);
            /* BombDropMove.InitLocation jumps to the start of each pass, not along the flight path. */
            if (boss->state == BS06_BOMB_MOVE && boss->state_t == 0)
                fx_reset_trail_origin(world, data->jet_fx[index]);
        }
    }
    const Character *camera_model = data->camera_model;
    static float camera_skin[128][12];
    static const char *const fires[4] = {"L_DFire", "L_UFire", "R_DFire", "R_UFire"};
    for (unsigned index = 0; index < 4; index++) {
        const Bs06Camera *camera = &data->drones[index];
        const int placed = camera_model && camera_model->bone_count <= 128 && bs06_camera_model(boss, index, model);
        const int boost = placed && bs06_drone_boost(camera);
        const int paused = camera->intro && camera->phase == BS06_INTRO_POSE && boss->state == BS05_INTRO &&
                           boss->intro_t < bs05_card_white(boss);
        if (placed) bs06_camera_skin(camera_model, camera, camera_skin);
        for (int jet = 0; jet < 4; jet++) {
            const int tracked = placed && bs06_socket_frame(camera_model, (const float (*)[12])camera_skin, model,
                                                            fires[jet], position, rows);
            bs06_socket_fx(world, &data->drone_fx[index][jet], "bs06_drone_jet", boost, tracked, position, rows);
            fx_set_paused(world, data->drone_fx[index][jet], paused);
        }
    }
}

static inline void bs06_effects(BossBs05 *boss, EffectWorld *world, AudioMixer *mixer) {
    bs06_audio(boss, mixer);
    bs05_effects(boss, world, mixer);
    if (world && world->lib) bs06_jet_effects(boss, world);
    for (int index = 0; index < boss->d6.reflect_count; index++) {
        if (world && world->lib)
            fx_spawn_impact(world, effects_find(world->lib, "shield_reflect"), boss->d6.reflect_pos[index]);
        if (mixer) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "shield_reflect"), 1);
    }
    boss->d6.reflect_count = 0;
    if (world && world->lib && (boss->d6.explosion_count || boss->d6.bomb_break_count)) {
        /* Bomb() uses the large detonation at scale 0.75; a shot-down missile breaks without a blast. */
        const int explosion = effects_find(world->lib, "bs06_explosion_large");
        const int broken = effects_find(world->lib, "bs06_missile_break");
        for (int index = 0; index < boss->d6.explosion_count; index++)
            fx_set_scale(world, fx_spawn_impact(world, explosion, boss->d6.explosions[index]), .75f);
        for (int index = 0; index < boss->d6.bomb_break_count; index++)
            fx_spawn_impact(world, broken, boss->d6.bomb_breaks[index]);
    }
    boss->d6.explosion_count = boss->d6.bomb_break_count = 0;
}

static inline int bs06_update(BossBs05 *boss, Player *player, Enemies *enemies, AudioMixer *mixer,
                              int *health, float dt) {
    (void)mixer;
    if (!(dt >= 0) || !isfinite(dt)) return 0;
    boss->d6.camera_target[0] = boss->plane_x;
    boss->d6.camera_target[1] = player->y;
    boss->d6.camera_target[2] = player->z + 64;
    bs06_cameras_step(boss, dt);
    bs06_ricochet_targets(boss, player);
    bs06_cameras_damage(boss, player);
    boss->absorb_level = -1;
    boss->slow_t = fmaxf(0, boss->slow_t - dt);
    if (boss->slow_delay > 0 && (boss->slow_delay -= dt) <= 0) boss->slow_t = .01f;
    if (boss->xel_life > 0) {
        boss->xel_life = fmaxf(0, boss->xel_life - dt);
        boss->xel_speed += 4000 * dt;
        const float dy = player->y - boss->xel_pos[1], dz = player->z + 64 - boss->xel_pos[2];
        const float distance = hypotf(dy, dz), fraction = distance > 0 ? fminf(1, boss->xel_speed * dt / distance) : 1;
        boss->xel_pos[1] += dy * fraction;
        boss->xel_pos[2] += dz * fraction;
        if (fraction == 1) boss->xel_life = 0, boss->slow_delay = .01f;
    }
    if (!bs05_active(boss)) return 0;
    boss->d6.previous[0] = boss->d6.x;
    boss->d6.previous[1] = boss->y;
    boss->d6.previous[2] = boss->z;
    boss->t += dt;
    if (boss->state == BS05_INTRO) {
        boss->state_t += dt;
        bs06_intro_step(boss, player, dt);
        if (bs06_intro_scene(boss)) boss->hold = 1;
        if (!boss->hold) {
            if (boss->intro_t < 0) boss->intro_t = 0;
            boss->intro_t += dt;
            if (boss->intro_t >= bs05_card_end(boss)) bs05_state(boss, BS06_STAY);
        }
        bs06_intro_drone(boss, dt);
        return 0;
    }
    boss->fight_t += dt;
    /* StateInit waits .5 s, then schedules LeaveCameras after .5 s. SetLeave waits another .2 s. */
    if (boss->fight_t >= 1.2f)
        for (unsigned index = 0; index < 4; index++)
            if (boss->d6.drones[index].intro) bs06_camera_leave(&boss->d6.drones[index]);
    if (boss->state == BS05_WAIT || boss->state == BS05_WEAK) {
        if (boss->state == BS05_WEAK) boss->d6.weak = 1, boss->d6.heal_timer = 3;
        bs05_state(boss, BS06_STAY);
    }
    bs06_bombs_update(boss, player, dt);
    if (boss->state == BS06_ABSORB) {
        boss->state_t += dt;
        boss->vy = boss->d6.damage_direction * 1000;
        boss->y += boss->vy * dt;
        boss->z += boss->vz * dt;
        boss->vz -= 1800 * dt;
        if (boss->state_t >= .4f) {
            boss->vy = boss->vz = 0;
            boss->d6.damaged_stay = 1;
            bs05_state(boss, BS06_STAY);
        }
    } else if (boss->state == BS05_DYING) {
        boss->state_t += dt;
        if (boss->state_t >= BS05_DYING_TIME) bs05_state(boss, BS05_DEAD);
    } else if ((boss->state >= BS06_SWEEP_HERALD && boss->state <= BS06_KAMIKAZE_TACKLE) ||
               boss->state == BS06_KAMIKAZE_RISE)
        bs06_advanced_update(boss, player, enemies, dt);
    else bs06_normal_update(boss, enemies, *health, dt);
    return bs06_combat(boss, player, health, dt);
}

#endif