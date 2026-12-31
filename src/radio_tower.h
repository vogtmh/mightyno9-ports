#ifndef MN9_RADIO_TOWER_H
#define MN9_RADIO_TOWER_H

#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "oil_platform.h"
#include "boss_rates.h"
#include "stage_dialogue.h"
#include "viewer.h"

#define AVIATOR_DEATH_MIN 2.5f
#define AVIATOR_DEATH_FADE 0.5f
#define AVIATOR_DEATH_BLACK 0.5f

static inline int radio_aviator_taunt_busy(const StageDialogueRun *run) {
    return stage_dialogue_busy(run, 20) || stage_dialogue_busy(run, 21);
}

static inline void radio_aviator_death(Player *p, StageDialogueRun *run, unsigned pick) {
    stage_dialogue_defeat(run, pick);
    if (p->dead_time > 0.0f) {
        /* SubSeq_PlayerDie joins the taunt with the minimum wait; SubSeq_Restart then fades and delays. */
        p->death_fade_duration = AVIATOR_DEATH_FADE;
        p->death_black_hold = AVIATOR_DEATH_BLACK;
        p->dead_time = AVIATOR_DEATH_MIN + AVIATOR_DEATH_FADE + AVIATOR_DEATH_BLACK;
    }
}

static inline int radio_aviator_skip_taunt(StageDialogueRun *run, AudioMixer *mixer) {
    if (!run->data || run->current < 0 || run->msg.state != MSG_SHOWING) return 0;
    const int id = run->data->messages[run->current].id;
    if (id != 20 && id != 21) return 0;
    stage_dialogue_close(run, mixer, id);
    return 1;
}

#define RADIO_HOOKS 25
#define RADIO_VOLUMES 128

typedef struct {
    char identity[32];
    float position[3], forward_hold, reverse_hold, clock;
    uint32_t mode, visual;
    int volume, enemy;
    OilFoothold curve;
} RadioHook;

/* MN9H hook banks: the Radio Tower's hooks.bin, and the Prison's (two attach-driven twins, no winds). */
typedef struct {
    unsigned count;
    LevelVolume volumes[RADIO_VOLUMES];
    RadioHook hooks[RADIO_HOOKS];
    LevelWind winds[6];
    float arrival[3], transfer_time, plane_x;
    int transfer, transferred;
    int middle_started, middle_arrived;
    int middle_exit_ready, middle_exiting, middle_exited;
} RadioTower;

typedef struct {
    float camera[3], origin[3][3];
    int textures[6], loaded;
    OilFoothold tracks[3][3][2];
    float clock, switch_time, exit_time, anim_time, previous_time, blend, feed_clock;
    int screen, state, previous_state, phase, active, finished, feed_due;
} RadioMonitor;

typedef struct {
    float position[3], trigger[3], radius, height;
    OilFoothold movement, rotation;
    float pawn_position[3], handoff[3];
    OilFoothold pawn_movement[2];
    int pawn_loaded;
    unsigned deck_count;
    float deck[256][4];
    float deck_world[256][4];
    int deck_mover;
    float battle_camera[3], battle_rotation[3], battle_fov;
    OilFoothold battle_view[2];
    int battle_view_loaded;
    float handoff_player[3], handoff_fallout[3];
    float exit_camera[3], exit_rotation[3], exit_fov;
    OilFoothold exit_view[2];
    int handoff_loaded;
    float boarding_camera[3], boarding_rotation[3], boarding_fov;
    OilFoothold boarding_view[2];
    int boarding_view_loaded;
    unsigned checkpoint_count;
    struct { uint32_t id; float y, z; } checkpoints[8];
    int loaded, started, finished;
    RadioMonitor monitor;
} RadioAirship;

enum {
    RADIO_CORE_GUARD, RADIO_CORE_OPEN, RADIO_CORE_EXPOSE, RADIO_CORE_CLOSE
};

typedef struct {
    int health, maximum, threshold, accumulation, weak, boss;
    float weak_time, heal_time, hit_time;
} RadioPartHealth;

static inline void radio_part_health_init(RadioPartHealth *part, int health, int threshold, int boss) {
    memset(part, 0, sizeof(*part));
    part->health = part->maximum = health;
    part->threshold = threshold;
    part->boss = boss;
}

static inline int radio_part_damage(RadioPartHealth *part, int damage, int allowed) {
    if (!allowed || damage <= 0 || part->health <= 0 || (part->boss && part->weak)) return 0;
    part->hit_time = .08f;
    if (!part->boss) part->health = part->health > damage ? part->health - damage : 0;
    part->accumulation += damage;
    const int threshold = part->boss && part->health < part->threshold ? part->health : part->threshold;
    if (!part->weak && part->accumulation >= threshold) {
        part->weak = 1;
        part->weak_time = 0;
        part->heal_time = 3;
        if (part->boss) part->accumulation = threshold;
    }
    return 1;
}

static inline void radio_part_health_step(RadioPartHealth *part, float dt) {
    if (!(dt >= 0) || !isfinite(dt)) return;
    part->hit_time = fmaxf(0, part->hit_time - dt);
    if (!part->weak || part->health <= 0) return;
    part->weak_time += dt;
    if (!part->boss) return;
    part->heal_time -= dt;
    while (part->heal_time <= 0 && part->weak) {
        part->accumulation = part->accumulation > 4 ? part->accumulation - 4 : 0;
        part->heal_time += 1;
        if (!part->accumulation) part->weak = 0;
    }
}

static inline int radio_part_absorb(RadioPartHealth *part) {
    if (!part->weak || part->health <= 0) return -1;
    const int level = enemy_resorption_level(part->weak_time);
    part->health = part->boss ? part->health - part->accumulation : 0;
    part->accumulation = part->weak = 0;
    return level;
}

typedef struct {
    float position[3], time, angle;
    int state, phase, remaining, facing;
    float shots[3][2];
} RadioCore;

static inline void radio_core_init(RadioCore *core, const float position[3]);
static inline int radio_core_step(RadioCore *core, const Player *player, float dt);

enum {
    RADIO_MIDDLE_WAIT, RADIO_MIDDLE_ENTRANCE, RADIO_MIDDLE_HEAD, RADIO_MIDDLE_BREAK_HEAD,
    RADIO_MIDDLE_BREAK_RIGHT, RADIO_MIDDLE_BREAK_LEFT, RADIO_MIDDLE_AFTER_HEAD1, RADIO_MIDDLE_AFTER_HEAD2,
    RADIO_MIDDLE_BACK, RADIO_MIDDLE_BREAK_BACK, RADIO_MIDDLE_SEPARATE_BACK, RADIO_MIDDLE_PURGE_BACK,
    RADIO_MIDDLE_AFTER_BACK1, RADIO_MIDDLE_AFTER_BACK2, RADIO_MIDDLE_CORE, RADIO_MIDDLE_BREAK_CORE,
    RADIO_MIDDLE_ESCAPE, RADIO_MIDDLE_DEAD
};

typedef struct {
    int state, move_phase, facing, core_dead, core_shots, head_phase, escape_requested;
    unsigned lost_parts;
    int separate_phase;
    unsigned clear_rewards;
    float battle_started_at;
    float head_attack_time;
    int gun_phase[3], gun_shots[3];
    float gun_time[3], gun_angle[3];
    float time, clock, remainder, swing_time, swing_hold, horizon_time;
    AnimLayer body_pose, body_from;
    int body_initialized, body_state;
    float body_clock, body_blend;
    int wing_damaged;
    float wing_damage_at;
    float position[3], direction[3], start[3], head_offset[3];
    RadioPartHealth head, guns[3], health;
    RadioCore core;
} RadioMiddleBoss;

static inline void radio_middle_state(RadioMiddleBoss *boss, int state) {
    boss->state = state;
    boss->time = 0;
    if (state == RADIO_MIDDLE_BREAK_HEAD || state == RADIO_MIDDLE_BREAK_CORE) {
        boss->wing_damaged = 1;
        boss->wing_damage_at = boss->clock;
    }
    memcpy(boss->start, boss->position, sizeof(boss->start));
    if (state == RADIO_MIDDLE_HEAD) boss->battle_started_at = boss->clock;
    if (state == RADIO_MIDDLE_AFTER_HEAD1) {
        boss->direction[0] = -1;
        boss->direction[1] = -0.2f;
        boss->direction[2] = 0;
    }
    if (state == RADIO_MIDDLE_AFTER_HEAD2) boss->facing = -1;
    if (state == RADIO_MIDDLE_AFTER_BACK1) boss->facing = 1;
    if (state == RADIO_MIDDLE_AFTER_BACK2 || state == RADIO_MIDDLE_CORE) boss->facing = -1;
    if (state == RADIO_MIDDLE_CORE) {
        radio_core_init(&boss->core, boss->position);
        boss->horizon_time = 0;
    }
    if (state == RADIO_MIDDLE_BREAK_CORE && !boss->core_dead) {
        boss->core_dead = 1;
        boss->clear_rewards = (boss->clock < 30) + (boss->clock - boss->battle_started_at < 50);
    }
    if (state == RADIO_MIDDLE_BREAK_RIGHT) boss->lost_parts |= (1u << 2) | (1u << 5);
    if (state == RADIO_MIDDLE_BREAK_LEFT) boss->lost_parts |= 1u << 4;
    if (state == RADIO_MIDDLE_PURGE_BACK) boss->lost_parts |= 1u << 1;
    if (state == RADIO_MIDDLE_ESCAPE) boss->facing = -1;
}

static inline void radio_middle_reset(RadioMiddleBoss *boss) {
    memset(boss, 0, sizeof(*boss));
    boss->facing = 1;
    radio_part_health_init(&boss->head, 140, 100, 0);
    for (int gun = 0; gun < 3; gun++) radio_part_health_init(&boss->guns[gun], 100, 60, 0);
    for (int gun = 0; gun < 3; gun++) boss->gun_angle[gun] = 25;
    radio_part_health_init(&boss->health, 60, 60, 1);
}

static inline void radio_middle_start(RadioMiddleBoss *boss) {
    radio_middle_reset(boss);
    boss->position[0] = 3000;
    boss->position[2] = -1000;
    const float length = sqrtf(900 * 900 + 950 * 950 + 1500 * 1500);
    boss->direction[0] = -900 / length;
    boss->direction[1] = 950 / length;
    boss->direction[2] = 1500 / length;
    radio_middle_state(boss, RADIO_MIDDLE_ENTRANCE);
}

static inline void radio_middle_lerp(RadioMiddleBoss *boss, const float target[3], float amount) {
    for (int axis = 0; axis < 3; axis++) boss->position[axis] = boss->start[axis] + (target[axis] - boss->start[axis]) * amount;
}

static inline void radio_middle_step(RadioMiddleBoss *boss, const Player *player, const float ship[3],
                                     float right_length, float left_length, float dt) {
    if (!(dt >= 0) || !isfinite(dt) || player->hidden || player->dead_time > 0 ||
        boss->state == RADIO_MIDDLE_WAIT || boss->state == RADIO_MIDDLE_DEAD) return;
    boss->core_shots = 0;
    boss->time += dt;
    boss->clock += dt;
    radio_part_health_step(&boss->head, dt);
    for (int gun = 0; gun < 3; gun++) radio_part_health_step(&boss->guns[gun], dt);
    radio_part_health_step(&boss->health, dt);
    const int breaking = boss->state == RADIO_MIDDLE_BREAK_HEAD || boss->state == RADIO_MIDDLE_BREAK_RIGHT ||
        boss->state == RADIO_MIDDLE_BREAK_LEFT || boss->state == RADIO_MIDDLE_BREAK_BACK ||
        boss->state == RADIO_MIDDLE_SEPARATE_BACK || boss->state == RADIO_MIDDLE_PURGE_BACK;
    if ((boss->escape_requested || boss->clock >= 120) && !breaking && boss->state < RADIO_MIDDLE_BREAK_CORE)
        radio_middle_state(boss, RADIO_MIDDLE_ESCAPE);
    if (boss->state == RADIO_MIDDLE_ENTRANCE) {
        if (!boss->move_phase) {
            for (int axis = 0; axis < 3; axis++) boss->position[axis] += boss->direction[axis] * 600 * dt;
            if (boss->position[2] >= 500) {
                boss->position[2] = 500;
                boss->move_phase = 1;
            }
        } else {
            boss->position[0] -= 600 * dt;
            if (boss->position[0] + boss->head_offset[0] < 35) radio_middle_state(boss, RADIO_MIDDLE_HEAD);
        }
    } else if (boss->state == RADIO_MIDDLE_HEAD) {
        if (!boss->head.health) radio_middle_state(boss, RADIO_MIDDLE_BREAK_HEAD);
    } else if (boss->state == RADIO_MIDDLE_BREAK_HEAD) {
        if (boss->time >= 3) radio_middle_state(boss, RADIO_MIDDLE_BREAK_RIGHT);
    } else if (boss->state == RADIO_MIDDLE_BREAK_RIGHT) {
        if (boss->time >= right_length) radio_middle_state(boss, RADIO_MIDDLE_BREAK_LEFT);
    } else if (boss->state == RADIO_MIDDLE_BREAK_LEFT) {
        if (boss->time >= left_length) radio_middle_state(boss, RADIO_MIDDLE_AFTER_HEAD1);
    } else if (boss->state == RADIO_MIDDLE_AFTER_HEAD1 && boss->time >= 0.2f) {
        boss->direction[0] = -1;
        boss->direction[1] = -0.2f;
        boss->direction[2] += dt;
        const float length = sqrtf(1.04f + boss->direction[2] * boss->direction[2]);
        const float speed = (1500 + (boss->time - 0.2f) * 1000) * dt;
        for (int axis = 0; axis < 3; axis++) {
            boss->direction[axis] /= length;
            boss->position[axis] += boss->direction[axis] * speed;
        }
        if (boss->position[0] < -1000) {
            const float checkpoint[3] = {1000, -2250, 1200};
            memcpy(boss->position, checkpoint, sizeof(checkpoint));
            radio_middle_state(boss, RADIO_MIDDLE_AFTER_HEAD2);
        }
    } else if (boss->state == RADIO_MIDDLE_AFTER_HEAD2) {
        const float target[3] = {0, 200, 300};
        const float distance = sqrtf(1000 * 1000 + 2450 * 2450 + 900 * 900);
        radio_middle_lerp(boss, target, fminf(1, boss->time * 900 / distance));
        if (boss->time * 900 >= distance) radio_middle_state(boss, RADIO_MIDDLE_BACK);
    } else if (boss->state == RADIO_MIDDLE_BACK) {
        if (!boss->guns[0].health && !boss->guns[1].health && !boss->guns[2].health)
            radio_middle_state(boss, RADIO_MIDDLE_BREAK_BACK);
    } else if (boss->state == RADIO_MIDDLE_BREAK_BACK) {
        if (boss->time >= 2.1f) {
            const float target[3] = {500, 375, 425};
            float direction[3], length = 0;
            for (int axis = 0; axis < 3; axis++) {
                direction[axis] = target[axis] - boss->start[axis];
                length += direction[axis] * direction[axis];
            }
            length = sqrtf(length);
            if (length > 0) for (int axis = 0; axis < 3; axis++) boss->position[axis] += direction[axis] / length * 350 * dt;
        }
        if (boss->time >= 3) radio_middle_state(boss, RADIO_MIDDLE_SEPARATE_BACK);
    } else if (boss->state == RADIO_MIDDLE_SEPARATE_BACK) {
        if (boss->time >= 1.1f) radio_middle_state(boss, RADIO_MIDDLE_PURGE_BACK);
    } else if (boss->state == RADIO_MIDDLE_PURGE_BACK) {
        if (boss->time >= 1.1f) radio_middle_state(boss, RADIO_MIDDLE_AFTER_BACK1);
    } else if (boss->state == RADIO_MIDDLE_AFTER_BACK1 && boss->time >= 0.2f) {
        const float target[3] = {-1000, -1000, 700};
        const float fraction = fminf(1, (boss->time - 0.2f) / 1.5f);
        boss->position[0] = boss->start[0] + (target[0] - boss->start[0]) * fraction;
        boss->position[1] = boss->start[1] + (target[1] - boss->start[1]) * sinf(fraction * 1.570796327f);
        boss->position[2] = boss->start[2] + (target[2] - boss->start[2]) * (1 - cosf(fraction * 1.570796327f));
        if (fraction >= 1) radio_middle_state(boss, RADIO_MIDDLE_AFTER_BACK2);
    } else if (boss->state == RADIO_MIDDLE_AFTER_BACK2) {
        const float target[3] = {50, 950, 550};
        const float fraction = fminf(1, boss->time / 1.5f);
        radio_middle_lerp(boss, target, sinf(fraction * 1.570796327f));
        if (fraction >= 1) radio_middle_state(boss, RADIO_MIDDLE_CORE);
    } else if (boss->state == RADIO_MIDDLE_CORE) {
        if (boss->time >= 0.5f) {
            const float before = boss->horizon_time;
            boss->horizon_time += dt;
            boss->position[1] += -750 * (sinf(boss->horizon_time * 0.5f) - sinf(before * 0.5f));
        }
        for (int axis = 0; axis < 3; axis++) boss->core.position[axis] = ship[axis] + boss->position[axis];
        boss->core_shots = radio_core_step(&boss->core, player, dt);
        if (!boss->health.health) radio_middle_state(boss, RADIO_MIDDLE_BREAK_CORE);
    } else if (boss->state == RADIO_MIDDLE_BREAK_CORE) {
        if (boss->time < 5) {
            const float target[3] = {2000, 1100, -50};
            float direction[3], length = 0;
            for (int axis = 0; axis < 3; axis++) {
                direction[axis] = target[axis] - boss->start[axis];
                length += direction[axis] * direction[axis];
            }
            length = sqrtf(length);
            if (length > .001f) for (int axis = 0; axis < 3; axis++)
                boss->position[axis] += direction[axis] / length * 350 * dt;
        } else if (boss->separate_phase < 9) {
            static const unsigned parts[9] = {7, 10, 11, 12, 4, 5, 6, 8, 9};
            boss->lost_parts |= 1u << parts[boss->separate_phase++];
        }
        if (boss->time >= 5.5f) radio_middle_state(boss, RADIO_MIDDLE_DEAD);
    } else if (boss->state == RADIO_MIDDLE_ESCAPE) {
        boss->position[1] -= 178.885438f * dt;
        boss->position[2] += 89.442719f * dt;
        if (boss->time >= 20) radio_middle_state(boss, RADIO_MIDDLE_DEAD);
    }
    const int battle = boss->state == RADIO_MIDDLE_HEAD || boss->state == RADIO_MIDDLE_BACK || boss->state == RADIO_MIDDLE_CORE;
    if (battle) {
        const float range = boss->state == RADIO_MIDDLE_BACK ? 110 : 200;
        const float rate = boss->state == RADIO_MIDDLE_BACK ? 1.8f : 1.2f;
        const float before = boss->swing_time;
        if (boss->swing_hold > 0) boss->swing_hold = fmaxf(0, boss->swing_hold - dt);
        else {
            boss->swing_time += dt;
            boss->position[2] += range * 0.5f * (sinf(rate * boss->swing_time) - sinf(rate * before));
            if (sinf(rate * boss->swing_time) <= -0.99f) boss->swing_hold = 0.1f;
        }
    } else boss->swing_time = boss->swing_hold = 0;
}

static inline int radio_core_can_damage(const RadioCore *core) {
    return core->state != RADIO_CORE_GUARD;
}

static inline int radio_part_mount(const Character *parent, const float skin[128][12], const float model[12],
                                    const char *socket, float mounted[12]) {
    char name[32];
    float position[3], aim[3], up[3];
    if (!character_socket(parent, socket, skin, model, position)) return 0;
    snprintf(name, sizeof(name), "%s_Aim", socket);
    if (!character_socket(parent, name, skin, model, aim)) return 0;
    snprintf(name, sizeof(name), "%s_Up", socket);
    if (!character_socket(parent, name, skin, model, up)) return 0;
    float aim_length = 0, up_length = 0;
    for (int axis = 0; axis < 3; axis++) {
        aim[axis] -= position[axis];
        up[axis] -= position[axis];
        aim_length += aim[axis] * aim[axis];
        up_length += up[axis] * up[axis];
    }
    if (!(aim_length > 0.0001f && up_length > 0.0001f)) return 0;
    aim_length = sqrtf(aim_length);
    up_length = sqrtf(up_length);
    for (int axis = 0; axis < 3; axis++) {
        mounted[axis] = aim[axis] / aim_length;
        mounted[6 + axis] = up[axis] / up_length;
        mounted[9 + axis] = position[axis];
    }
    mounted[3] = mounted[7] * mounted[2] - mounted[8] * mounted[1];
    mounted[4] = mounted[8] * mounted[0] - mounted[6] * mounted[2];
    mounted[5] = mounted[6] * mounted[1] - mounted[7] * mounted[0];
    return 1;
}

#define RADIO_MIDDLE_MODELS 11
#define RADIO_MIDDLE_PARTS 16
static const char *const radio_middle_banks[RADIO_MIDDLE_MODELS] = {
    "body", "core", "gun", "back", "head", "lwing", "rwing", "bwing", "cont", "prop", "side"
};
static const unsigned radio_middle_assets[RADIO_MIDDLE_PARTS] = {0, 3, 4, 1, 5, 6, 7, 7, 9, 9, 10, 10, 8, 2, 2, 2};
static const unsigned radio_middle_copies[RADIO_MIDDLE_MODELS] = {1, 1, 3, 1, 1, 1, 1, 2, 1, 2, 2};
static const unsigned radio_middle_copy[RADIO_MIDDLE_PARTS] = {0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 2};
static const char *const radio_middle_mounts[RADIO_MIDDLE_PARTS] = {
    "", "M_Back", "M_Head", "M_Screw", "L_Wing", "R_Wing", "R_BWing", "L_BWing", "M_Fprop", "M_Bprop",
    "L_Side", "R_Side", "M_Cont", "Cent1", "Cent2", "Cent3"
};

static inline const char *radio_middle_body_clip(const RadioMiddleBoss *boss) {
    switch (boss->state) {
    case RADIO_MIDDLE_ENTRANCE: return boss->time >= 2.3f ? "Bs15_Body_Front_rot" : "Bs15_Body_Left_rot";
    case RADIO_MIDDLE_HEAD: return "Bs15_Stay_rotZ";
    case RADIO_MIDDLE_BREAK_HEAD: return "Bs15_Body_Damage01";
    case RADIO_MIDDLE_BREAK_RIGHT: return "Bs15_Body_Damage04";
    case RADIO_MIDDLE_BREAK_LEFT: return "Bs15_Body_Damage05";
    case RADIO_MIDDLE_AFTER_HEAD1: return "Bs15_Body_Left_rot";
    case RADIO_MIDDLE_AFTER_HEAD2: return boss->time < 4 ? "Bs15_Body_Left_rot" : "Bs15_Body_Stay";
    case RADIO_MIDDLE_BACK: return "Bs15_Stay_rotX";
    case RADIO_MIDDLE_BREAK_BACK: return "Bs15_Body_Damage02";
    case RADIO_MIDDLE_PURGE_BACK: return "Bs15_Body_BackPurge";
    case RADIO_MIDDLE_AFTER_BACK1: return boss->time >= .2f ? "Bs15_Body_Left2_rot" : "Bs15_Body_Stay";
    case RADIO_MIDDLE_AFTER_BACK2: return "Bs15_Body_Left_rot";
    case RADIO_MIDDLE_BREAK_CORE: return "Bs15_Body_Damage03";
    default: return "Bs15_Body_Stay";
    }
}

static inline void radio_rotation_basis(const float angles[3], float basis[3][3]);

static inline int radio_middle_native(const Character *model, float matrix[12], int body, int facing) {
    if (!model->extra || model->extra_size != 28 || memcmp(model->extra, "MN9N", 4)) return 0;
    float origin[3], angles[3], native[3][3];
    int32_t units[3];
    memcpy(origin, model->extra + 4, sizeof(origin));
    memcpy(units, model->extra + 16, sizeof(units));
    for (int axis = 0; axis < 3; axis++) {
        if (!isfinite(origin[axis])) return 0;
        angles[axis] = units[axis] * (6.28318530718f / 65536);
    }
    /* MN9Bs15Pawn.UpdateRotation overrides the generic side-facing pawn yaw. */
    if (body) angles[1] += facing > 0 ? 3.14159265359f : body == 2 ? 3.92699081699f : 4.71238898038f;
    radio_rotation_basis(angles, native);
    float mounted[12];
    memcpy(mounted, matrix, sizeof(mounted));
    for (int axis = 0; axis < 3; axis++) {
        for (int row = 0; row < 3; row++) {
            matrix[row * 3 + axis] = 0;
            for (int component = 0; component < 3; component++)
                matrix[row * 3 + axis] += native[row][component] * mounted[component * 3 + axis];
        }
        matrix[9 + axis] = mounted[9 + axis];
        for (int component = 0; component < 3; component++) matrix[9 + axis] += origin[component] * matrix[component * 3 + axis];
    }
    return 1;
}

static inline void radio_middle_bone_rotation(const Character *model, float skin[128][12], unsigned flag,
                                             int axis, float degrees) {
    int root = -1;
    for (unsigned bone = 0; bone < model->bone_count; bone++) {
        const int parent = model->parents[bone];
        if ((model->bone_flags[bone] & flag) && (parent < 0 || parent == (int)bone ||
            !(model->bone_flags[parent] & flag))) { root = (int)bone; break; }
    }
    if (root < 0) return;
    const float *bind = model->inv_bind[root];
    float pivot[3], direction[3] = {bind[axis], bind[3 + axis], bind[6 + axis]};
    const float length = sqrtf(direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2]);
    if (length < .000001f) return;
    for (int k = 0; k < 3; k++) {
        direction[k] /= length;
        pivot[k] = -(bind[9] * bind[k * 3] + bind[10] * bind[k * 3 + 1] + bind[11] * bind[k * 3 + 2]);
    }
    const float x = direction[0], y = direction[1], z = direction[2];
    const float cs = cosf(degrees * .01745329252f), sn = sinf(degrees * .01745329252f), t = 1 - cs;
    const float rotation[3][3] = {{cs+t*x*x,t*x*y+sn*z,t*x*z-sn*y},
        {t*x*y-sn*z,cs+t*y*y,t*y*z+sn*x}, {t*x*z+sn*y,t*y*z-sn*x,cs+t*z*z}};
    float translation[3];
    for (int k = 0; k < 3; k++) translation[k] = pivot[k] -
        (pivot[0] * rotation[0][k] + pivot[1] * rotation[1][k] + pivot[2] * rotation[2][k]);
    for (unsigned bone = 0; bone < model->bone_count; bone++) {
        if (!(model->bone_flags[bone] & flag)) continue;
        float matrix[12];
        memcpy(matrix, skin[bone], sizeof(matrix));
        for (int row = 0; row < 3; row++) for (int col = 0; col < 3; col++)
            skin[bone][row * 3 + col] = rotation[row][0] * matrix[col] +
                rotation[row][1] * matrix[3 + col] + rotation[row][2] * matrix[6 + col];
        for (int col = 0; col < 3; col++) skin[bone][9 + col] = translation[0] * matrix[col] +
            translation[1] * matrix[3 + col] + translation[2] * matrix[6 + col] + matrix[9 + col];
    }
}

static inline unsigned radio_middle_prepare(RadioMiddleBoss *boss, const Character *const models[RADIO_MIDDLE_MODELS],
                                             const float ship[3], float skins[RADIO_MIDDLE_PARTS][128][12],
                                             float matrices[RADIO_MIDDLE_PARTS][12]) {
    if (boss->state == RADIO_MIDDLE_WAIT || boss->state == RADIO_MIDDLE_DEAD) return 0;
    const Character *body = models[0];
    if (!body) return 0;
    const int body_clip = character_clip(body, radio_middle_body_clip(boss));
    if (body_clip < 0) return 0;
    AnimLayer body_pose = {body_clip, boss->time, boss->state != RADIO_MIDDLE_BREAK_RIGHT &&
        boss->state != RADIO_MIDDLE_BREAK_LEFT && boss->state != RADIO_MIDDLE_PURGE_BACK && boss->state != RADIO_MIDDLE_BREAK_CORE};
    if (boss->state == RADIO_MIDDLE_ENTRANCE && boss->time >= 2.3f) body_pose.time -= 2.3f;
    if (boss->state == RADIO_MIDDLE_AFTER_BACK1 && boss->time >= .2f) body_pose.time -= .2f;
    const float elapsed = fmaxf(0, boss->clock - boss->body_clock);
    if (!boss->body_initialized || boss->clock < boss->body_clock) {
        boss->body_from = body_pose;
        boss->body_blend = 1;
        boss->body_initialized = 1;
    } else if (boss->body_state != boss->state || boss->body_pose.clip != body_pose.clip) {
        boss->body_from = boss->body_pose;
        boss->body_from.time += elapsed;
        boss->body_blend = 0;
    } else {
        boss->body_from.time += elapsed;
        boss->body_blend = fminf(1, boss->body_blend + elapsed);
    }
    boss->body_pose = body_pose;
    boss->body_clock = boss->clock;
    boss->body_state = boss->state;
    character_pose(body, &boss->body_from, &body_pose, boss->body_blend, NULL, 0, 0, skins[0]);
    const float identity[12] = {1,0,0, 0,1,0, 0,0,1, 0,0,0};
    memcpy(matrices[0], identity, sizeof(identity));
    for (int axis = 0; axis < 3; axis++) matrices[0][9 + axis] = ship[axis] + boss->position[axis];
    const int core_rotation = boss->state == RADIO_MIDDLE_AFTER_BACK1 || boss->state == RADIO_MIDDLE_AFTER_BACK2 ||
        boss->state == RADIO_MIDDLE_CORE || boss->state == RADIO_MIDDLE_BREAK_CORE;
    if (!radio_middle_native(body, matrices[0], core_rotation ? 2 : 1, boss->facing)) return 0;
    unsigned visible = 1;
    for (unsigned part = 1; part < RADIO_MIDDLE_PARTS; part++) {
        const unsigned asset = radio_middle_assets[part], parent = part >= 13 ? 1 : 0;
        const Character *model = models[asset];
        if (!model || !(visible & (1u << parent))) continue;
            if (boss->lost_parts & (1u << part)) continue;
        if (part >= 13 && !boss->guns[part - 13].health) continue;
        if (!radio_part_mount(models[radio_middle_assets[parent]], skins[parent], matrices[parent],
                              radio_middle_mounts[part], matrices[part])) continue;
        if (part >= 13) {
            const float angles[3] = {-1.57079632679f, 1.57079632679f, 0};
            float actor[3][3];
            radio_rotation_basis(angles, actor);
            for (int axis = 0; axis < 3; axis++) {
                matrices[part][axis] = -actor[2][axis];
                matrices[part][3 + axis] = actor[1][axis];
                matrices[part][6 + axis] = actor[0][axis];
                matrices[part][9 + axis] += 30 * actor[0][axis];
            }
        }
        if (!radio_middle_native(model, matrices[part], 0, boss->facing)) continue;
        const char *clip = NULL;
        float time = boss->time;
        int loop = 1;
        if (part == 1) {
            const int damaged = boss->state == RADIO_MIDDLE_BREAK_BACK || boss->state == RADIO_MIDDLE_SEPARATE_BACK;
            clip = damaged ? "Bs15_Back_Damage" : "Bs15_Back_Stay";
            if (boss->state == RADIO_MIDDLE_SEPARATE_BACK) time += 3;
            loop = !damaged;
        }
        if (part == 4 || part == 5) {
            const int damaged = boss->wing_damaged;
            clip = part == 4 ? (damaged ? "Bs15_LWing_Damage" : "Bs15_LWing_Stay") :
                              (damaged ? "Bs15_RWing_Damage" : "Bs15_RWing_Stay");
            if (damaged) time = fmaxf(boss->time, boss->clock - boss->wing_damage_at);
            loop = !damaged;
        }
        if (part == 2) {
            const int entry = character_clip(model, "BS15_Head_Entry");
            clip = boss->state == RADIO_MIDDLE_HEAD && boss->time < .4f + character_clip_length(model, entry) ? "BS15_Head_Entry" :
                   boss->state == RADIO_MIDDLE_BREAK_HEAD ? "Bs15_Head_Damage" : "Bs15_Head_Stay";
                 if (boss->state == RADIO_MIDDLE_BREAK_HEAD) loop = 0;
            if (clip && !strcmp(clip, "BS15_Head_Entry")) {
                time = fmaxf(0, boss->time - .4f);
                loop = 0;
            }
            if (boss->state == RADIO_MIDDLE_HEAD && boss->head_phase == 3) {
                clip = "Bs15_Head_Attack_Herald";
                time = boss->head_attack_time;
                loop = 0;
            } else if (boss->state == RADIO_MIDDLE_HEAD && boss->head_phase == 4) {
                clip = "Bs15_Head_Attack";
                time = boss->head_attack_time;
                loop = 0;
            }
        }
        if (part == 3) {
            clip = "Bs15_Screw_Stay";
            if (boss->state == RADIO_MIDDLE_CORE) {
                time = boss->core.time;
                loop = 0;
                clip = boss->core.state == RADIO_CORE_OPEN ? "Bs15_Screw_Appearance" :
                       boss->core.state == RADIO_CORE_CLOSE ? "Bs15_Screw_Exit" :
                       boss->core.state == RADIO_CORE_EXPOSE ? "Bs15_Screw_Stay_AP" : "Bs15_Screw_Stay";
                loop = boss->core.state == RADIO_CORE_GUARD || boss->core.state == RADIO_CORE_EXPOSE;
                if (boss->core.state == RADIO_CORE_EXPOSE && boss->core.phase == 2) clip = "Bs15_Screw_Attack_Herald";
                if (boss->core.state == RADIO_CORE_EXPOSE && boss->core.phase == 3) clip = "Bs15_Screw_Attack";
                if (boss->core.state == RADIO_CORE_EXPOSE && (boss->core.phase == 2 || boss->core.phase == 3)) loop = 0;
            }
        }
        if (part >= 13) {
            const unsigned gun = part - 13;
            clip = boss->gun_phase[gun] == 1 ? "Zk22_CannonAttackHerald" : boss->gun_phase[gun] == 2 ?
                "Zk22_CannonAttack" : "Zk22_Stay";
            time = boss->gun_time[gun];
            loop = boss->gun_phase[gun] == 0;
        }
        if (clip) {
            const int index = character_clip(model, clip);
            if (index < 0) continue;
            const AnimLayer pose = {index, time, loop};
            character_pose(model, &pose, &pose, 0, NULL, 0, 0, skins[part]);
        } else if (model->clip_count) {
            const AnimLayer pose = {0, boss->clock, 1};
            character_pose(model, &pose, &pose, 0, NULL, 0, 0, skins[part]);
        } else {
            for (unsigned bone = 0; bone < model->bone_count; bone++) memcpy(skins[part][bone], identity, sizeof(identity));
        }
        if (part == 3) radio_middle_bone_rotation(model, skins[part], 1, 1,
            boss->state == RADIO_MIDDLE_CORE ? boss->core.angle : 45);
        if (part >= 13) radio_middle_bone_rotation(model, skins[part], 1, 1, boss->gun_angle[part - 13]);
        if (part == 8 || part == 9) {
            radio_middle_bone_rotation(model, skins[part], 1, 1, fmodf(boss->clock * 1000, 360));
            radio_middle_bone_rotation(model, skins[part], 2, 1, fmodf(boss->clock * 30, 360));
        }
        visible |= 1u << part;
    }
    if (visible & (1u << 2)) for (int axis = 0; axis < 3; axis++)
        boss->head_offset[axis] = matrices[2][9 + axis] - matrices[0][9 + axis];
    return visible;
}

static inline void radio_core_init(RadioCore *core, const float position[3]) {
    memset(core, 0, sizeof(*core));
    memcpy(core->position, position, sizeof(core->position));
    core->angle = 45;
    core->facing = 1;
}

static inline int radio_core_search(const RadioCore *core, const Player *player) {
    return !player->hidden && player->dead_time <= 0 &&
        fabsf(player->y - core->position[1]) <= 1500 &&
        fabsf(player->z + 64 - core->position[2]) <= 800;
}

static inline int radio_core_step(RadioCore *core, const Player *player, float dt) {
    if (!(dt >= 0) || !isfinite(dt)) return 0;
    core->time += dt;
    if (core->state == RADIO_CORE_GUARD) {
        if (core->time >= 0.5f) {
            core->state = RADIO_CORE_OPEN;
            core->time = 0;
            core->remaining = 3;
            if (radio_core_search(core, player)) {
                core->facing = player->y > core->position[1] ? 1 : -1;
                core->angle = core->facing > 0 ? 125 : -35;
            }
        }
    } else if (core->state == RADIO_CORE_OPEN) {
        if (core->time >= 0.41666667f) {
            core->state = RADIO_CORE_EXPOSE;
            core->phase = 0;
            core->time = 0;
        }
    } else if (core->state == RADIO_CORE_EXPOSE) {
        if (core->phase == 0) {
            if (radio_core_search(core, player)) {
                core->facing = player->y > core->position[1] ? 1 : -1;
                core->phase = 1;
            } else {
                core->remaining = 0;
                core->phase = 4;
                core->time = 0;
            }
        } else if (core->phase == 1) {
            const float limit = core->facing > 0 ? 125 : -35;
            const float next = core->angle + core->facing * 400 * dt;
            if ((core->facing > 0 && next >= limit) || (core->facing < 0 && next <= limit)) {
                core->angle = limit;
                core->phase = 2;
                core->time = 0;
            } else core->angle = next;
        } else if (core->phase == 2 && core->time >= 0.4f) {
            const float angles[3] = {20, 40, 0};
            for (int shot = 0; shot < 3; shot++) {
                const float radians = angles[shot] * 0.017453f;
                core->shots[shot][0] = core->facing * 800 * cosf(radians);
                core->shots[shot][1] = -800 * sinf(radians);
            }
            core->remaining--;
            core->phase = 3;
            core->time = 0;
            return 3;
        } else if (core->phase == 3 && core->time >= 0.1f) {
            core->phase = 4;
            core->time = 0;
        } else if (core->phase == 4 && core->time >= 2.5f) {
            if (core->remaining > 0) core->phase = 0;
            else core->state = RADIO_CORE_CLOSE;
            core->time = 0;
        }
    } else if (core->state == RADIO_CORE_CLOSE && core->time >= 0.41666667f) {
        core->state = RADIO_CORE_GUARD;
        core->time = 0;
    }
    return 0;
}

static inline void radio_airship_reset(RadioAirship *airship, int restart_id) {
    airship->movement.time = airship->rotation.time = 0;
    airship->started = 0;
    airship->finished = restart_id >= 2;
    RadioMonitor *monitor = &airship->monitor;
    monitor->clock = monitor->anim_time = monitor->previous_time = monitor->feed_clock = 0;
    monitor->switch_time = monitor->exit_time = -1;
    monitor->screen = monitor->state = monitor->previous_state = monitor->phase = 0;
    monitor->active = monitor->feed_due = 0;
    monitor->blend = 1;
    monitor->finished = restart_id >= 2;
}

static inline int radio_airship_parse_curve(OilFoothold *track, const uint8_t *data, size_t size, size_t *at) {
    if (*at > size || size - *at < 4 || !(track->length > 0 && track->length < 600)) return 0;
    memcpy(&track->key_count, data + *at, 4);
    *at += 4;
    if (!track->key_count || track->key_count > OIL_KEYS || size - *at < track->key_count * sizeof(OilKey)) return 0;
    memcpy(track->keys, data + *at, track->key_count * sizeof(OilKey));
    *at += track->key_count * sizeof(OilKey);
    for (unsigned key = 0; key < track->key_count; key++) {
        const OilKey *point = &track->keys[key];
        if (!isfinite(point->time) || point->time < 0 || point->time > track->length || point->mode > 2 ||
            (key && point->time <= track->keys[key - 1].time)) return 0;
        for (int axis = 0; axis < 3; axis++)
            if (!isfinite(point->value[axis]) || !isfinite(point->arrive[axis]) || !isfinite(point->leave[axis])) return 0;
    }
    return 1;
}

static inline int radio_airship_parse(RadioAirship *airship, const Character *model) {
    memset(airship, 0, sizeof(*airship));
    airship->deck_mover = -1;
    const uint8_t *data = model->extra;
    size_t size = model->extra_size, at = 44;
    uint32_t version;
    if (!data || size < at || memcmp(data, "MN9A", 4)) return 0;
    memcpy(&version, data + 4, 4);
    if (version < 1 || version > 7) return 0;
    memcpy(airship->position, data + 8, 12);
    memcpy(airship->trigger, data + 20, 12);
    memcpy(&airship->radius, data + 32, 4);
    memcpy(&airship->height, data + 36, 4);
    memcpy(&airship->movement.length, data + 40, 4);
    airship->rotation.length = airship->movement.length;
    for (int axis = 0; axis < 3; axis++)
        if (!isfinite(airship->position[axis]) || !isfinite(airship->trigger[axis])) return 0;
    if (!(airship->radius > 0 && airship->radius < 2000) || !(airship->height > 0 && airship->height < 2000) ||
        !(airship->movement.length > 0 && airship->movement.length < 600)) return 0;
    for (int curve = 0; curve < 2; curve++) {
        OilFoothold *track = curve ? &airship->rotation : &airship->movement;
        if (!radio_airship_parse_curve(track, data, size, &at)) return 0;
    }
    if (size - at < 4) return 0;
    memcpy(&airship->checkpoint_count, data + at, 4);
    at += 4;
    if (airship->checkpoint_count != 8 || size - at < airship->checkpoint_count * 12) return 0;
    memcpy(airship->checkpoints, data + at, airship->checkpoint_count * 12);
    at += airship->checkpoint_count * 12;
    for (unsigned checkpoint = 0; checkpoint < airship->checkpoint_count; checkpoint++)
        if (airship->checkpoints[checkpoint].id >= 8 || !isfinite(airship->checkpoints[checkpoint].y) ||
            !isfinite(airship->checkpoints[checkpoint].z)) return 0;
    if (version >= 2) {
        if (size - at < 24) return 0;
        memcpy(airship->pawn_position, data + at, 12);
        memcpy(airship->handoff, data + at + 12, 12);
        at += 24;
        for (int axis = 0; axis < 3; axis++)
            if (!isfinite(airship->pawn_position[axis]) || !isfinite(airship->handoff[axis])) return 0;
        for (int curve = 0; curve < 2; curve++) {
            if (size - at < 4) return 0;
            memcpy(&airship->pawn_movement[curve].length, data + at, 4);
            at += 4;
            if (!radio_airship_parse_curve(&airship->pawn_movement[curve], data, size, &at)) return 0;
        }
        airship->pawn_loaded = 1;
    }
    if (version >= 3) {
        RadioMonitor *monitor = &airship->monitor;
        uint32_t monitor_version;
        if (size - at < 80 || memcmp(data + at, "MN9R", 4)) return 0;
        memcpy(&monitor_version, data + at + 4, 4);
        if (monitor_version != 1) return 0;
        memcpy(monitor->camera, data + at + 8, 12);
        memcpy(monitor->origin, data + at + 20, 36);
        memcpy(monitor->textures, data + at + 56, 24);
        at += 80;
        for (int axis = 0; axis < 3; axis++) {
            if (!isfinite(monitor->camera[axis])) return 0;
            for (int actor = 0; actor < 3; actor++)
                if (!isfinite(monitor->origin[actor][axis])) return 0;
        }
        for (int texture = 0; texture < 6; texture++)
            if (monitor->textures[texture] < 0 || (unsigned)monitor->textures[texture] >= model->texture_count) return 0;
        for (int phase = 0; phase < 3; phase++) {
            float length;
            if (size - at < 4) return 0;
            memcpy(&length, data + at, 4);
            at += 4;
            for (int actor = 0; actor < 3; actor++) for (int curve = 0; curve < 2; curve++) {
                OilFoothold *track = &monitor->tracks[phase][actor][curve];
                track->length = length;
                if (!radio_airship_parse_curve(track, data, size, &at)) return 0;
            }
        }
        monitor->loaded = 1;
    }
    if (version >= 4) {
        if (size - at < 8 || memcmp(data + at, "MN9D", 4)) return 0;
        memcpy(&airship->deck_count, data + at + 4, 4);
        at += 8;
        if (!airship->deck_count || airship->deck_count > 256 || size - at < airship->deck_count * 16) return 0;
        memcpy(airship->deck, data + at, airship->deck_count * 16);
        at += airship->deck_count * 16;
        for (unsigned segment = 0; segment < airship->deck_count; segment++)
            for (int coordinate = 0; coordinate < 4; coordinate++)
                if (!isfinite(airship->deck[segment][coordinate])) return 0;
    }
    if (version >= 5) {
        if (size - at < 32 || memcmp(data + at, "MN9V", 4)) return 0;
        memcpy(airship->battle_camera, data + at + 4, 12);
        memcpy(airship->battle_rotation, data + at + 16, 12);
        memcpy(&airship->battle_fov, data + at + 28, 4);
        at += 32;
        for (int axis = 0; axis < 3; axis++)
            if (!isfinite(airship->battle_camera[axis]) || !isfinite(airship->battle_rotation[axis])) return 0;
        if (!(airship->battle_fov > 1 && airship->battle_fov < 179)) return 0;
        for (int curve = 0; curve < 2; curve++) {
            airship->battle_view[curve].length = airship->pawn_movement[1].length;
            if (!radio_airship_parse_curve(&airship->battle_view[curve], data, size, &at)) return 0;
        }
        airship->battle_view_loaded = 1;
    }
    if (version >= 6) {
        if (size - at < 60 || memcmp(data + at, "MN9F", 4)) return 0;
        memcpy(airship->handoff_player, data + at + 4, 12);
        memcpy(airship->handoff_fallout, data + at + 16, 12);
        memcpy(&airship->exit_view[0].length, data + at + 28, 4);
        memcpy(airship->exit_camera, data + at + 32, 12);
        memcpy(airship->exit_rotation, data + at + 44, 12);
        memcpy(&airship->exit_fov, data + at + 56, 4);
        at += 60;
        for (int axis = 0; axis < 3; axis++)
            if (!isfinite(airship->handoff_player[axis]) || !isfinite(airship->handoff_fallout[axis]) ||
                !isfinite(airship->exit_camera[axis]) || !isfinite(airship->exit_rotation[axis])) return 0;
        if (!(airship->exit_view[0].length > 0 && airship->exit_view[0].length < 600) ||
            !(airship->exit_fov > 1 && airship->exit_fov < 179)) return 0;
        airship->exit_view[1].length = airship->exit_view[0].length;
        for (int curve = 0; curve < 2; curve++)
            if (!radio_airship_parse_curve(&airship->exit_view[curve], data, size, &at)) return 0;
        airship->handoff_loaded = 1;
    }
    if (version >= 7) {
        if (size - at < 32 || memcmp(data + at, "MN9B", 4)) return 0;
        memcpy(airship->boarding_camera, data + at + 4, 12);
        memcpy(airship->boarding_rotation, data + at + 16, 12);
        memcpy(&airship->boarding_fov, data + at + 28, 4);
        at += 32;
        for (int axis = 0; axis < 3; axis++)
            if (!isfinite(airship->boarding_camera[axis]) || !isfinite(airship->boarding_rotation[axis])) return 0;
        if (!(airship->boarding_fov > 1 && airship->boarding_fov < 179)) return 0;
        for (int curve = 0; curve < 2; curve++) {
            airship->boarding_view[curve].length = 5;
            if (!radio_airship_parse_curve(&airship->boarding_view[curve], data, size, &at)) return 0;
        }
        airship->boarding_view_loaded = 1;
    }
    if (at != size) return 0;
    airship->loaded = 1;
    radio_airship_reset(airship, 0);
    return 1;
}

static inline void radio_monitor_state(RadioMonitor *monitor, int state) {
    if (monitor->state == state) return;
    monitor->previous_state = monitor->state;
    monitor->previous_time = monitor->anim_time;
    monitor->state = state;
    monitor->anim_time = monitor->blend = 0;
}

static inline void radio_monitor_update(RadioAirship *airship, StageDialogueRun *dialogue, AudioMixer *mixer,
                                        const Player *player, float dt) {
    RadioMonitor *monitor = &airship->monitor;
    if (!monitor->loaded || !(dt >= 0) || !isfinite(dt)) return;
    monitor->feed_due = 0;
    if (dialogue && dialogue->data && player_has_event(player, PEV_RESPAWN)) {
        if (dialogue->current >= 0) {
            const int id = dialogue->data->messages[dialogue->current].id;
            if (id >= 1 && id <= 3) stage_dialogue_skip(dialogue, mixer, 1);
        }
        for (int id = 1; id <= 3; id++) {
            const int index = dialogue_index(dialogue->data, id);
            if (index < 0) continue;
            dialogue->done[index] = airship->finished;
            dialogue->wait[index] = -1;
        }
        dialogue->ended_id = -1;
    }
    if (monitor->finished || player->dead_time > 0 || player->hidden) return;
    if (!monitor->active && airship->started && airship->movement.time >= 0.5f) {
        monitor->active = 1;
        radio_monitor_state(monitor, 1);
    }
    if (!monitor->active) return;
    monitor->clock += dt;
    monitor->anim_time += dt;
    monitor->previous_time += dt;
    monitor->blend = fminf(1, monitor->blend + dt * 10);
    if (monitor->phase == 0) {
        if (monitor->clock >= 3.205174f && monitor->state < 2) radio_monitor_state(monitor, 2);
        if (monitor->clock >= monitor->tracks[0][0][0].length) {
            monitor->phase = 1;
            radio_monitor_state(monitor, 3);
        }
    }
    if (monitor->exit_time >= 0) monitor->exit_time += dt;
    if (monitor->switch_time >= 0) {
        monitor->switch_time += dt;
        if (monitor->switch_time >= 0.3f) {
            monitor->screen = monitor->state == 4 ? 0 : 2;
            monitor->switch_time = -1;
            if (monitor->state == 4) monitor->exit_time = 0;
            if (mixer && dialogue && dialogue->msg.bank)
                audio_play(mixer, audio_find_cue(dialogue->msg.bank, "gm12_screen_change"), 1);
        }
    }
    if (monitor->exit_time >= 0) {
        if (monitor->exit_time >= 2 && monitor->phase != 2) {
            monitor->phase = 2;
            radio_monitor_state(monitor, 5);
        }
        if (monitor->exit_time >= 2 + 1.382214f && monitor->state == 5) radio_monitor_state(monitor, 6);
        if (monitor->exit_time >= 2 + monitor->tracks[2][0][0].length + 5) {
            monitor->active = 0;
            monitor->finished = 1;
        }
    }
    if (dialogue && (dialogue->ended_id == 1 || dialogue->ended_id == 2)) {
        monitor->screen = 1;
        monitor->switch_time = 0;
        if (dialogue->ended_id == 2) radio_monitor_state(monitor, 4);
        if (mixer && dialogue->msg.bank) {
            audio_play(mixer, audio_find_cue(dialogue->msg.bank, "gm12_screen_change"), 1);
            if (dialogue->ended_id == 1) audio_play(mixer, audio_find_cue(dialogue->msg.bank, "gm12_noise"), 1);
        }
    }
    if ((monitor->feed_clock -= dt) <= 0) {
        monitor->feed_clock = fmaxf(0, monitor->feed_clock + 1.0f / 15);
        monitor->feed_due = monitor->active;
    }
}

static inline void radio_monitor_model(const RadioMonitor *monitor, int actor, float model[12]) {
    float position[3], yaw = -180;
    memcpy(position, monitor->origin[actor], sizeof(position));
    const OilFoothold *entry = monitor->tracks[0][actor];
    const float entry_time = fminf(monitor->clock, entry[0].length);
    for (int axis = 0; axis < 3; axis++) position[axis] += oil_key_curve(&entry[0], entry_time, axis);
    const float entry_yaw = oil_key_curve(&entry[1], entry_time, 2);
    yaw += entry_yaw;
    if (monitor->phase) {
        const OilFoothold *motion = monitor->tracks[monitor->phase][actor];
        const float time = monitor->phase == 2 ? fminf(fmaxf(0, monitor->exit_time - 2), motion[0].length)
            : fmodf(fmaxf(0, monitor->clock - entry[0].length), motion[0].length);
        const float radians = entry_yaw * 0.017453293f;
        const float offset_x = oil_key_curve(&motion[0], time, 0), offset_y = oil_key_curve(&motion[0], time, 1);
        position[0] += offset_x * cosf(radians) - offset_y * sinf(radians);
        position[1] += offset_x * sinf(radians) + offset_y * cosf(radians);
        position[2] += oil_key_curve(&motion[0], time, 2);
        yaw += oil_key_curve(&motion[1], time, 2);
    }
    const float radians = yaw * 0.017453293f, scale = actor ? 1.25f : 1;
    const float matrix[12] = {cosf(radians)*scale, sinf(radians)*scale, 0,
        -sinf(radians)*scale, cosf(radians)*scale, 0, 0, 0, scale,
        position[0], position[1], position[2] + (actor ? 0 : 78)};
    memcpy(model, matrix, sizeof(matrix));
    if (!actor && monitor->state >= 3)
        for (int axis = 0; axis < 3; axis++) model[axis] = -model[axis];
}

static inline int radio_monitor_pose(const RadioMonitor *monitor, const Character *model, int actor, float skin[128][12]) {
    const char *names[] = {"Bs06_Stay", "Bs06_FlyMove2", "Bs06_Zoom", "Bs06_Zoom", "Bs06_StayHand", "Bs06_FlyMove2", "Bs06_FlyMove"};
    const int clip = character_clip(model, actor ? "Bs06_Camera_DemoStay" : names[monitor->state]);
    if (clip < 0) return 0;
    const AnimLayer to = {clip, monitor->anim_time, 1};
    const int previous = actor ? clip : character_clip(model, names[monitor->previous_state]);
    const AnimLayer from = {previous >= 0 ? previous : clip, monitor->previous_time, 1};
    if (actor) character_pose(model, &from, &to, monitor->blend, NULL, 0, 0, skin);
    else {
        const AnimLayer overlays[2] = {{character_clip(model, "Bs06_propeller"), monitor->clock, 1},
                                       {character_clip(model, "Bs06_JetRotation"), monitor->clock, 1}};
        const float weights[2] = {1, 1};
        const uint8_t masks[2] = {1, 2};
        if (overlays[0].clip < 0 || overlays[1].clip < 0) return 0;
        character_pose_layers(model, &from, &to, monitor->blend, overlays, weights, masks, 2, skin);
    }
    return 1;
}

static inline int radio_monitor_params(const RadioMonitor *monitor, float uv[4], float scroll[4], float flash[4]) {
    memset(uv, 0, 4 * sizeof(float));
    memset(scroll, 0, 4 * sizeof(float));
    memset(flash, 0, 4 * sizeof(float));
    uv[0] = uv[1] = 1;
    scroll[0] = scroll[1] = fmodf(monitor->clock * 0.2f, 1);
    flash[3] = (float)monitor->screen + 1;
    if (monitor->screen == 2) return monitor->textures[5];
    if (monitor->screen == 1) {
        const int frame = (int)floorf(fmodf(monitor->clock * 3, 3));
        flash[0] = 0.5f * (1 + sinf(monitor->clock * 2.513274f));
        return monitor->textures[2 + frame];
    }
    return -1;
}

static inline int radio_airship_deck_attach(RadioAirship *airship, Level *level) {
    if (!airship->pawn_loaded || !airship->deck_count) return 0;
    if (airship->deck_mover >= 0) return 1;
    const unsigned count = level->mover_count;
    unsigned segments = airship->deck_count;
    for (unsigned mover = 0; mover < count; mover++) segments += level->movers[mover].segment_count;
    LevelMover *movers = calloc(count + 1, sizeof(*movers));
    LevelMoverState *states = calloc(count + 1, sizeof(*states));
    float (*collision)[4] = malloc(segments * sizeof(*collision));
    LevelMoverSpan *spans = calloc(count + 1, sizeof(*spans));
    if (!movers || !states || !collision || !spans) {
        free(movers); free(states); free(collision); free(spans);
        return 0;
    }
    if (count) {
        memcpy(movers, level->movers, count * sizeof(*movers));
        memcpy(states, level->mover_state, count * sizeof(*states));
    }
    LevelMover *deck = &movers[count];
    memcpy(deck->name, "RadioDeck", 10);
    memcpy(deck->location, airship->pawn_position, sizeof(deck->location));
    deck->segment_count = airship->deck_count;
    deck->segments = (const float (*)[4])airship->deck_world;
    deck->bounded = 1;
    deck->y_min = 1e30f;
    deck->y_max = -1e30f;
    for (unsigned segment = 0; segment < airship->deck_count; segment++) {
        for (int coordinate = 0; coordinate < 4; coordinate++) {
            const float value = airship->deck[segment][coordinate] + airship->pawn_position[coordinate % 2 + 1];
            airship->deck_world[segment][coordinate] = value;
            if (!(coordinate & 1)) {
                deck->y_min = fminf(deck->y_min, value);
                deck->y_max = fmaxf(deck->y_max, value);
            }
        }
    }
    states[count].destroyed = 1;
    free(level->movers); free(level->mover_state); free(level->mover_segments); free(level->mover_spans);
    level->movers = movers;
    level->mover_state = states;
    level->mover_segments = collision;
    level->mover_spans = spans;
    level->mover_count = count + 1;
    airship->deck_mover = count;
    level_movers_update(level);
    return 1;
}

static inline void radio_airship_deck_move(const RadioAirship *airship, Level *level, const float position[3], int active) {
    if (airship->deck_mover < 0 || (unsigned)airship->deck_mover >= level->mover_count) return;
    LevelMoverState *deck = &level->mover_state[airship->deck_mover];
    deck->destroyed = !active;
    for (int axis = 0; axis < 3; axis++) deck->offset[axis] = position[axis] - airship->pawn_position[axis];
    level_movers_update(level);
}

static inline int radio_airship_restart_id(const RadioAirship *airship, const Level *level, const Player *player) {
    if (player->checkpoint_volume < 0 || (unsigned)player->checkpoint_volume >= level->volume_count) return 0;
    const LevelVolume *volume = &level->volumes[player->checkpoint_volume];
    const float y = 0.5f * (volume->box[0] + volume->box[2]), z = 0.5f * (volume->box[1] + volume->box[3]);
    for (unsigned checkpoint = 0; checkpoint < airship->checkpoint_count; checkpoint++)
        if (fabsf(y - airship->checkpoints[checkpoint].y) < 1 && fabsf(z - airship->checkpoints[checkpoint].z) < 1)
            return (int)airship->checkpoints[checkpoint].id;
    return 0;
}

static inline void radio_airship_update(RadioAirship *airship, const Player *player, int restart_id, float dt) {
    if (!airship->loaded || !(dt >= 0) || !isfinite(dt)) return;
    for (int event = 0; event < player->event_count; event++)
        if (player->events[event].type == PEV_RESPAWN) radio_airship_reset(airship, restart_id);
    if (airship->finished || player->dead_time > 0 || player->hidden) return;
    if (!airship->started && fabsf(player->y - airship->trigger[1]) <= airship->radius + 34 &&
        fabsf(player->z + 64 - airship->trigger[2]) <= airship->height + 64) airship->started = 1;
    if (!airship->started) return;
    airship->movement.time = fminf(airship->movement.length, airship->movement.time + dt);
    airship->rotation.time = airship->movement.time;
    if (airship->movement.time >= airship->movement.length) airship->finished = 1;
}

static inline int radio_airship_model(const RadioAirship *airship, float model[12]) {
    if (!airship->loaded || airship->finished) return 0;
    const float roll = oil_key_curve(&airship->rotation, airship->rotation.time, 0) * 0.017453293f;
    const float pitch = oil_key_curve(&airship->rotation, airship->rotation.time, 1) * 0.017453293f;
    const float yaw = (oil_key_curve(&airship->rotation, airship->rotation.time, 2) - 180) * 0.017453293f;
    const float cr = cosf(roll), sr = sinf(roll), cp = cosf(pitch), sp = sinf(pitch), cy = cosf(yaw), sy = sinf(yaw);
    const float matrix[9] = {cp*cy, cp*sy, sp, sr*sp*cy-cr*sy, sr*sp*sy+cr*cy, -sr*cp,
                            -(cr*sp*cy+sr*sy), cy*sr-cr*sp*sy, cr*cp};
    memcpy(model, matrix, sizeof(matrix));
    for (int axis = 0; axis < 3; axis++)
        model[9 + axis] = airship->position[axis] + oil_key_curve(&airship->movement, airship->movement.time, axis);
    return 1;
}

/* Map09_RT_Persistent00 MN9SeqEventHangableAttach_21 (Hangable14, the TYPE_BS hook): SeqAct_Interp_14 plays
   InterpData_16 (RelativeToInitial, zero rotations) on the hook and CameraActor_3; after Delay .5
   MN9SeqActCamInterpToCamActor_1 blends there (default BlendTime 2, EaseIn); NotifyStartFade 1.35 after the default
   Delay 1, Delay .5, then Teleport (Note_33) stops the Matinee. Delay 1 later BossStart; the fade back (.5) after
   another Delay .5. */
#define RADIO_TRANSFER_TELEPORT 2.85f
#define RADIO_TRANSFER_BOSS 3.85f
#define RADIO_TRANSFER_END 4.85f
static const OilFoothold radio_transfer_hook = {.key_count = 3, .keys = {
    {0, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 2},
    {2.5f, {-530.353271f, -.00415039f, 554.175781f}, {-138.502975f, -.00073242f, 248.508591f},
     {-138.502975f, -.00073242f, 248.508591f}, 2},
    {5, {-692.514832f, -.00366211f, 1242.54297f}, {0, 0, 0}, {0, 0, 0}, 2}}};
static const OilFoothold radio_transfer_view = {.key_count = 3, .keys = {
    {0, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 2},
    {2.5f, {-535.997986f, -144.005859f, 671.9375f}, {-131.199402f, -38.4015617f, 271.984375f},
     {-131.199402f, -38.4015617f, 271.984375f}, 2},
    {5, {-655.997009f, -192.007813f, 1359.92188f}, {0, 0, 0}, {0, 0, 0}, 2}}};
static const float radio_transfer_camera_actor[3] = {-902.359863f, 3934.70264f, 55093.3242f};

static inline void radio_transfer_offset(const RadioTower *radio, float offset[3]) {
    for (int axis = 0; axis < 3; axis++)
        offset[axis] = radio->transfer ? oil_key_curve(&radio_transfer_hook, radio->transfer_time, axis) : 0;
}

static inline void radio_tower_place(RadioTower *radio, Level *level) {
    if (level->volumes != radio->volumes) return;
    float lift[3];
    radio_transfer_offset(radio, lift);
    for (unsigned index = 0; index < radio->count; index++) {
        RadioHook *hook = &radio->hooks[index];
        LevelVolume *volume = &radio->volumes[hook->volume];
        const float rise = hook->mode & 4 ? 1 : 0;
        const float depth = hook->position[0] + lift[0] * rise +
                            (hook->curve.key_count ? oil_key_curve(&hook->curve, hook->curve.time, 0) : 0);
        volume->type = (!(hook->mode & 16) || radio->middle_exit_ready) && fabsf(depth - level->plane_x) <= 128 ? VOLUME_HANG : 0;
        for (int axis = 1; axis < 3; axis++) {
            const float offset = hook->curve.key_count ? oil_key_curve(&hook->curve, hook->curve.time, axis) : 0;
            volume->box[axis - 1] = volume->box[axis + 1] = hook->position[axis] + offset + lift[axis] * rise;
        }
    }
}

static inline int radio_tower_hook_origin(const RadioTower *radio, const Player *player, const Level *level,
                                          unsigned volume, float position[3]) {
    float lift[3];
    radio_transfer_offset(radio, lift);
    for (unsigned index = 0; index < radio->count; index++) {
        const RadioHook *hook = &radio->hooks[index];
        if ((unsigned)hook->volume != volume) continue;
        player_hook_origin(player, level, (int)volume, position);
        position[0] = hook->position[0] + 64 + (hook->mode & 4 ? lift[0] : 0) +
                      (hook->curve.key_count ? oil_key_curve(&hook->curve, hook->curve.time, 0) : 0);
        return 1;
    }
    return 0;
}

static inline unsigned radio_tower_hook_visual(const RadioTower *radio, unsigned volume) {
    for (unsigned index = 0; index < radio->count; index++)
        if ((unsigned)radio->hooks[index].volume == volume) return radio->hooks[index].visual;
    return 0;
}

static inline int radio_tower_hook_lit(const RadioTower *radio, const Player *player, unsigned volume) {
    return radio_tower_hook_visual(radio, volume) != 2 ||
        (player->hang == HANG_HOOK && player->hook == (int)volume);
}

enum { RADIO_HOOK_LEFT, RADIO_HOOK_UP, RADIO_HOOK_RIGHT, RADIO_HOOK_DOWN };

static inline unsigned radio_tower_hook_arrow(const RadioTower *radio, unsigned volume) {
    for (unsigned index = 0; index < radio->count; index++) {
        const RadioHook *hook = &radio->hooks[index];
        if ((unsigned)hook->volume != volume || hook->visual != 1) continue;
        const OilFoothold *curve = &hook->curve;
        if (curve->key_count < 2) break;
        const float before = fmaxf(0, curve->time - .02f);
        const float after = fminf(curve->length, curve->time + .02f);
        float side = oil_key_curve(curve, after, 1) - oil_key_curve(curve, before, 1);
        float vertical = oil_key_curve(curve, after, 2) - oil_key_curve(curve, before, 2);
        for (unsigned key = 1; fabsf(side) + fabsf(vertical) < .001f && key < curve->key_count; key++) {
            side = curve->keys[key].value[1] - curve->keys[key - 1].value[1];
            vertical = curve->keys[key].value[2] - curve->keys[key - 1].value[2];
        }
        const int reverse = curve->time > 0 && curve->reverse;
        if (reverse) { side = -side; vertical = -vertical; }
        if (fabsf(vertical) > fabsf(side)) return vertical > 0 ? RADIO_HOOK_UP : RADIO_HOOK_DOWN;
        return side > 0 ? RADIO_HOOK_RIGHT : RADIO_HOOK_LEFT;
    }
    return RADIO_HOOK_LEFT;
}

static inline void radio_tower_reset(RadioTower *radio, Level *level) {
    radio->middle_started = radio->middle_arrived = 0;
    radio->middle_exit_ready = radio->middle_exiting = radio->middle_exited = 0;
    level->plane_x = radio->plane_x;
    radio->transfer = radio->transferred = 0;
    radio->transfer_time = 0;
    for (unsigned index = 0; index < radio->count; index++) {
        RadioHook *hook = &radio->hooks[index];
        hook->clock = hook->curve.time = 0;
        hook->curve.reverse = 0;
        hook->enemy = -1;
    }
    radio_tower_place(radio, level);
}

static inline int radio_tower_parse(RadioTower *radio, Level *level, const uint8_t *data, size_t size) {
    if (level && level->volumes == radio->volumes && radio->count) return 0;
    uint32_t version = 0, count = 0;
    memset(radio, 0, sizeof(*radio));
    if (!data || size < 12 || !level || memcmp(data, "MN9H", 4)) return 0;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if ((version < 1 || version > 6) || !count || count > RADIO_HOOKS || level->volume_count > RADIO_VOLUMES - count ||
        level->volume_count + count > 64) return 0;
    size_t at = 12;
    for (unsigned index = 0; index < count; index++) {
        RadioHook *hook = &radio->hooks[index];
        OilFoothold *curve = &hook->curve;
        if (size - at < 64) return 0;
        memcpy(hook->identity, data + at, 32);
        memcpy(hook->position, data + at + 32, 12);
        memcpy(&hook->mode, data + at + 44, 4);
        memcpy(&curve->length, data + at + 48, 4);
        memcpy(&hook->forward_hold, data + at + 52, 4);
        memcpy(&hook->reverse_hold, data + at + 56, 4);
        memcpy(&curve->key_count, data + at + 60, 4);
        at += 64;
        const unsigned motion = hook->mode & 3;
        if (!memchr(hook->identity, 0, 32) || hook->mode > (version >= 4 ? 18u : version >= 3 ? 10u : 6u) || motion > 2 || curve->key_count > OIL_KEYS ||
            size - at < (size_t)curve->key_count * sizeof(OilKey) ||
            (motion && (!curve->key_count || !(curve->length > 0 && curve->length < 600))) ||
            (!motion && curve->key_count) || !isfinite(curve->length) ||
            !(hook->forward_hold >= 0 && hook->forward_hold < 60) ||
            !(hook->reverse_hold >= 0 && hook->reverse_hold < 60)) return 0;
        for (int axis = 0; axis < 3; axis++) if (!isfinite(hook->position[axis])) return 0;
        memcpy(curve->keys, data + at, curve->key_count * sizeof(OilKey));
        at += curve->key_count * sizeof(OilKey);
        for (unsigned key = 0; key < curve->key_count; key++) {
            const OilKey *point = &curve->keys[key];
            if (!isfinite(point->time) || point->time < 0 || point->time > curve->length || point->mode > 2 ||
                (key && point->time <= curve->keys[key - 1].time)) return 0;
            for (int axis = 0; axis < 3; axis++)
                if (!isfinite(point->value[axis]) || !isfinite(point->arrive[axis]) || !isfinite(point->leave[axis])) return 0;
        }
        hook->volume = (int)level->volume_count + (int)index;
        hook->enemy = -1;
    }
    if (version >= 2) {
        if (size - at < sizeof(radio->arrival)) return 0;
        memcpy(radio->arrival, data + at, sizeof(radio->arrival));
        for (unsigned axis = 0; axis < 3; axis++) if (!isfinite(radio->arrival[axis])) return 0;
        at += sizeof(radio->arrival);
    }
    uint32_t wind_count = 0;
    if (version >= 5) {
        if (size - at < 8 || memcmp(data + at, "MN9W", 4)) return 0;
        memcpy(&wind_count, data + at + 4, 4);
        at += 8;
        if (wind_count > sizeof(radio->winds) / sizeof(radio->winds[0]) ||
            size - at < wind_count * sizeof(LevelWind)) return 0;
        memcpy(radio->winds, data + at, wind_count * sizeof(LevelWind));
        at += wind_count * sizeof(LevelWind);
        for (unsigned index = 0; index < wind_count; index++) for (int axis = 0; axis < 3; axis++) {
            const LevelWind *wind = &radio->winds[index];
            if (!isfinite(wind->min[axis]) || !isfinite(wind->max[axis]) ||
                !isfinite(wind->velocity[axis]) || wind->min[axis] >= wind->max[axis]) return 0;
        }
    }
    if (version >= 6) {
        if (size - at < count * sizeof(uint32_t)) return 0;
        for (unsigned index = 0; index < count; index++, at += 4) {
            memcpy(&radio->hooks[index].visual, data + at, 4);
            if (radio->hooks[index].visual > 2) return 0;
        }
    }
    if (at != size) return 0;
    if (level->volume_count) memcpy(radio->volumes, level->volumes, level->volume_count * sizeof(LevelVolume));
    radio->count = count;
    radio->plane_x = level->plane_x;
    level->volumes = radio->volumes;
    level->winds = radio->winds;
    level->wind_count = wind_count;
    level->volume_count += count;
    radio_tower_reset(radio, level);
    return 1;
}

static inline int radio_tower_load(RadioTower *radio, Level *level, const char *path) {
    size_t size = 0;
    uint8_t *data = path ? file_read_all(path, &size) : NULL;
    const int loaded = radio_tower_parse(radio, level, data, size);
    free(data);
    return loaded;
}

/* How many Gm29 hook models (base, twin, event) the loaded hooks need; 1 for static level hooks only. */
static inline unsigned radio_tower_visuals(const RadioTower *radio) {
    unsigned count = 1;
    for (unsigned index = 0; index < radio->count; index++)
        if (radio->hooks[index].visual + 1 > count) count = radio->hooks[index].visual + 1;
    return count;
}

static inline void radio_tower_update(RadioTower *radio, Level *level, Player *player, Enemies *enemies, float dt) {
    if (!(dt >= 0) || !isfinite(dt)) return;
    for (int event = 0; event < player->event_count; event++)
        if (player->events[event].type == PEV_RESPAWN) radio_tower_reset(radio, level);
    for (unsigned index = 0; index < radio->count; index++) {
        RadioHook *hook = &radio->hooks[index];
        if (hook->enemy < 0 && enemies) {
            float nearest = 1e30f;
            for (int slot = 0; slot < enemies->count; slot++) {
                const Enemy *enemy = &enemies->e[slot];
                if (enemy->type != ENEMY_ZK25 || !(enemy->variant & 1)) continue;
                const float dy = hook->position[1] - enemy->spawn_y, dz = hook->position[2] - enemy->spawn_z;
                if (fabsf(dy) >= 64 || dz <= 0 || dz >= 300) continue;
                const float distance = dy * dy + (dz - 185) * (dz - 185);
                if (distance < nearest) { nearest = distance; hook->enemy = slot; }
            }
        }
        const int occupied = player->hang == HANG_HOOK && player->hook == hook->volume;
        OilFoothold *curve = &hook->curve;
        if (hook->mode & 16) {
            if (!radio->middle_exit_ready) { curve->time = 0; continue; }
            if (occupied) radio->middle_exiting = 1;
            curve->reverse = radio->middle_exiting;
            curve->time = fminf(curve->length, fmaxf(0, curve->time + (curve->reverse ? -dt : dt)));
            continue;
        }
        if (hook->mode & 8) {
            if (occupied) radio->middle_started = 1;
            if (radio->middle_arrived) hook->clock += dt;
            curve->reverse = radio->middle_arrived && hook->clock >= .5f;
            if (radio->middle_started) curve->time = curve->reverse ? fmaxf(0, curve->time - dt) :
                fminf(curve->length, curve->time + dt);
            continue;
        }
        if ((hook->mode & 3) == 1) {
            const float period = 2 * curve->length + hook->forward_hold + hook->reverse_hold;
            hook->clock = fmodf(hook->clock + dt, period);
            const float reverse_start = curve->length + hook->forward_hold;
            curve->reverse = hook->clock >= reverse_start;
            curve->time = curve->reverse ? fmaxf(0, curve->length - (hook->clock - reverse_start))
                                         : fminf(curve->length, hook->clock);
        } else if ((hook->mode & 3) == 2) {
            curve->reverse = !occupied;
            curve->time = fminf(curve->length, fmaxf(0, curve->time + (occupied ? dt : -dt)));
        }
    }
    radio_tower_place(radio, level);
    for (unsigned index = 0; enemies && index < radio->count; index++) {
        const RadioHook *hook = &radio->hooks[index];
        if (hook->enemy < 0 || hook->enemy >= enemies->count) continue;
        Enemy *enemy = &enemies->e[hook->enemy];
        if (!enemy->alive) continue;
        const LevelVolume *volume = &level->volumes[hook->volume];
        enemy->y = volume->box[0] + enemy->spawn_y - hook->position[1];
        enemy->z = volume->box[1] + enemy->spawn_z - hook->position[2] + 40;
        enemy->settled = 1;
    }
}

static inline int radio_middle_arrival(RadioTower *radio, Player *player, Level *level) {
    if (!radio->middle_started || radio->middle_arrived) return 0;
    for (unsigned index = 0; index < radio->count; index++) {
        const RadioHook *hook = &radio->hooks[index];
        if (!(hook->mode & 8)) continue;
        player->plane_x = hook->position[0] + oil_key_curve(&hook->curve, hook->curve.time, 0);
        level->plane_x = player->plane_x;
        player->demo = 1;
        if (hook->curve.time < hook->curve.length) return 0;
        player->hang = HANG_NONE;
        player->hook = -1;
        player->hook_last = hook->volume;
        player->hook_lock = 1;
        player->demo = 0;
        player->vy = player->vz = 0;
        player->grounded = 0;
        radio->middle_arrived = 1;
        return 1;
    }
    return 0;
}

typedef struct {
    float matrix[12], direction[3], age;
    unsigned rotation;
    int active;
} RadioMiddleDebris;

typedef struct {
    RadioMiddleBoss boss;
    const Character *models[RADIO_MIDDLE_MODELS];
    float skin[RADIO_MIDDLE_PARTS][128][12], matrix[RADIO_MIDDLE_PARTS][12];
    float ship[3], ship_delta[3], clock;
    unsigned visible;
    int active;
    uint64_t shot_hits[5];
    float shot_time[PLAYER_MAX_SHOTS];
    int shot_pulse[PLAYER_MAX_SHOTS];
    unsigned melee_hits, absorbed;
    int absorb_level[5];
    float absorb_at[5][3];
    float head_angle, head_roll, head_direction[2];
    int route, event_request, event_done, descend;
    float route_time, descent_time, fade;
    int weak_fx[5], rotor_on;
    unsigned shot_sounds, missile_sounds;
    EnemyXel reward[5];
    int reward_fx[5];
    unsigned reward_pickups;
    RadioMiddleDebris debris[RADIO_MIDDLE_PARTS];
    unsigned debris_started;
    float blast_positions[24][3], blast_scales[24];
    unsigned blast_count, wing_sounds;
    GameRumbleCue rumble;
    float explosion_time, shake_time;
    int presentation_state;
    int smoke_fx[9], spark_phase;
    unsigned smoke_mask, sparks;
} RadioMiddleScene;

static inline int radio_middle_suppress_ambient(const RadioMiddleScene *scene, const RadioTower *radio) {
    return scene->active && !radio->middle_exiting && !radio->middle_exited;
}

static inline int radio_middle_exit(RadioTower *radio, Player *player, Level *level) {
    if (!radio->middle_exiting || radio->middle_exited) return 0;
    for (unsigned index = 0; index < radio->count; index++) {
        const RadioHook *hook = &radio->hooks[index];
        if (!(hook->mode & 16)) continue;
        player->demo = 1;
        player->plane_x = level->plane_x = hook->position[0] + oil_key_curve(&hook->curve, hook->curve.time, 0);
        player->y = hook->position[1] + oil_key_curve(&hook->curve, hook->curve.time, 1);
        player->z = hook->position[2] + oil_key_curve(&hook->curve, hook->curve.time, 2) - 185;
        player->previous_y = player->y;
        player->previous_z = player->z;
        player->vy = player->vz = 0;
        radio_tower_place(radio, level);
        if (hook->curve.time > 0) return 0;
        player->hang = HANG_NONE;
        player->hook = -1;
        player->hook_last = hook->volume;
        player->hook_lock = 1;
        player->demo = 0;
        player->grounded = 0;
        player->plane_x = level->plane_x = radio->plane_x;
        radio->middle_exited = 1;
        return 1;
    }
    return 0;
}

static inline void radio_middle_scene_reset(RadioMiddleScene *scene) {
    radio_middle_reset(&scene->boss);
    scene->active = 0;
    scene->visible = 0;
    scene->clock = 0;
    memset(scene->ship_delta, 0, sizeof(scene->ship_delta));
    memset(scene->shot_hits, 0, sizeof(scene->shot_hits));
    memset(scene->shot_time, 0, sizeof(scene->shot_time));
    memset(scene->shot_pulse, 0, sizeof(scene->shot_pulse));
    scene->melee_hits = scene->absorbed = 0;
    scene->head_angle = scene->head_roll = 0;
    scene->route = scene->event_request = scene->event_done = scene->descend = 0;
    scene->route_time = scene->descent_time = scene->fade = 0;
    memset(scene->weak_fx, 0, sizeof(scene->weak_fx));
    scene->rotor_on = 0;
    scene->shot_sounds = scene->missile_sounds = 0;
    memset(scene->reward, 0, sizeof(scene->reward));
    memset(scene->reward_fx, 0, sizeof(scene->reward_fx));
    scene->reward_pickups = 0;
    memset(scene->debris, 0, sizeof(scene->debris));
    scene->debris_started = scene->blast_count = scene->wing_sounds = 0;
    scene->explosion_time = scene->shake_time = 0;
    scene->presentation_state = RADIO_MIDDLE_WAIT;
    memset(scene->smoke_fx, 0, sizeof(scene->smoke_fx));
    scene->spark_phase = 0;
    scene->smoke_mask = scene->sparks = 0;
    memset(scene->head_direction, 0, sizeof(scene->head_direction));
}

static inline void radio_rotation_basis(const float angles[3], float basis[3][3]) {
    const float pitch = angles[0], yaw = angles[1], roll = angles[2];
    const float cp = cosf(pitch), sp = sinf(pitch), cy = cosf(yaw), sy = sinf(yaw), cr = cosf(roll), sr = sinf(roll);
    const float rows[3][3] = {{cp * cy, cp * sy, sp},
        {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp},
        {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
    memcpy(basis, rows, sizeof(rows));
}

static inline float radio_track_camera(const float position[3], const float angles[3],
                                       const OilFoothold view[2], float time, float fov, Camera *camera) {
    float initial[3], relative[3], origin[3][3], rotation[3][3], basis[3][3];
    for (int axis = 0; axis < 3; axis++) initial[axis] = angles[axis] * (6.28318530718f / 65536);
    radio_rotation_basis(initial, origin);
    relative[0] = oil_key_curve(&view[1], time, 1) * .01745329252f;
    relative[1] = oil_key_curve(&view[1], time, 2) * .01745329252f;
    relative[2] = oil_key_curve(&view[1], time, 0) * .01745329252f;
    radio_rotation_basis(relative, rotation);
    for (int axis = 0; axis < 3; axis++) {
        camera->pos[axis] = position[axis];
        for (int component = 0; component < 3; component++) camera->pos[axis] += origin[component][axis] *
            (oil_key_curve(&view[0], time, component) - oil_key_curve(&view[0], 0, component));
        for (int row = 0; row < 3; row++) {
            basis[row][axis] = 0;
            for (int component = 0; component < 3; component++) basis[row][axis] += rotation[row][component] * origin[component][axis];
        }
    }
    camera->yaw = atan2f(basis[0][1], basis[0][0]);
    camera->pitch = asinf(fmaxf(-1, fminf(1, basis[0][2])));
    camera->roll = atan2f(-basis[1][2], basis[2][2]);
    return 1 / tanf(fov * .00872664626f);
}

static inline float radio_boarding_camera(const RadioTower *radio, const RadioAirship *airship, Camera *camera) {
    if (!radio->middle_started || radio->middle_arrived || !airship->boarding_view_loaded) return VIEW_SX;
    for (unsigned hook = 0; hook < radio->count; hook++) if (radio->hooks[hook].mode & 8)
        return radio_track_camera(airship->boarding_camera, airship->boarding_rotation, airship->boarding_view,
            radio->hooks[hook].curve.time, airship->boarding_fov, camera);
    return VIEW_SX;
}

static inline float radio_middle_camera(const RadioMiddleScene *scene, const RadioAirship *airship, Camera *camera) {
    if (!scene->active || !airship->battle_view_loaded) return VIEW_SX;
    const int exit = (scene->route == 2 || scene->route >= 4) && airship->handoff_loaded;
    const OilFoothold *view = exit ? airship->exit_view : airship->battle_view;
    const float sx = radio_track_camera(exit ? airship->exit_camera : airship->battle_camera,
        exit ? airship->exit_rotation : airship->battle_rotation, view,
        exit ? fmodf(scene->route_time, view[0].length) : fminf(scene->clock, view[0].length),
        exit ? airship->exit_fov : airship->battle_fov, camera);
    if (!exit && scene->shake_time > 0) {
        camera->pos[1] += 5 * sinf(scene->boss.clock * 100);
        camera->pos[2] += sinf(scene->boss.clock * 20);
    }
    return sx;
}

static inline int radio_return_camera(const RadioTower *radio, const Player *player, Camera *camera) {
    if (!radio->middle_exiting || radio->middle_exited) return 0;
    camera->pos[0] = player->plane_x - PLAY_CAMERA_DISTANCE;
    camera->pos[1] = player->y + PLAY_CAMERA_LOOKAHEAD * player->facing;
    camera->pos[2] = player->z + PLAY_CAMERA_HEIGHT;
    camera->yaw = camera->roll = 0;
    camera->pitch = PLAY_CAMERA_PITCH;
    return 1;
}

static inline RadioPartHealth *radio_middle_health(RadioMiddleScene *scene, unsigned target) {
    return target == 0 ? &scene->boss.head : target == 4 ? &scene->boss.health : &scene->boss.guns[target - 1];
}

static inline int radio_middle_gauge(const RadioMiddleScene *scene) {
    return scene->active && !scene->route && scene->boss.state == RADIO_MIDDLE_CORE;
}

static inline unsigned radio_middle_take_rewards(RadioMiddleScene *scene) {
    const unsigned rewards = scene->boss.clear_rewards;
    scene->boss.clear_rewards = 0;
    return rewards;
}

static inline void radio_middle_tint(const RadioMiddleScene *scene, unsigned part, float rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = 1;
    const RadioPartHealth *health = part == 2 ? &scene->boss.head : part == 3 ? &scene->boss.health :
        part >= 13 && part < 16 ? &scene->boss.guns[part - 13] : NULL;
    if (!health || health->hit_time > 0 || !health->weak || health->health <= 0) return;
    const float pulse = .25f * (1 + sinf(health->weak_time * 3.14159265359f));
    const float color[3] = {part == 3 ? .3f : 1, 0, part == 3 ? 1 : 0};
    for (int axis = 0; axis < 3; axis++) rgb[axis] = sqrtf(fminf(1, color[axis] + pulse));
}

static inline int radio_middle_white(const RadioMiddleScene *scene, unsigned part) {
    const RadioPartHealth *health = part == 2 ? &scene->boss.head : part == 3 ? &scene->boss.health :
        part >= 13 && part < 16 ? &scene->boss.guns[part - 13] : NULL;
    return health && health->hit_time > 0;
}

static inline void radio_middle_stop_feedback(RadioMiddleScene *scene, EffectWorld *world, AudioMixer *mixer) {
    for (int index = 0; index < 9; index++) {
        if (world && scene->smoke_fx[index]) fx_deactivate(world, scene->smoke_fx[index] - 1);
        scene->smoke_fx[index] = 0;
    }
    for (int target = 0; target < 5; target++) {
        if (world && scene->weak_fx[target]) fx_kill(world, scene->weak_fx[target] - 1);
        scene->weak_fx[target] = 0;
        if (world && scene->reward_fx[target]) fx_kill(world, scene->reward_fx[target] - 1);
        scene->reward_fx[target] = 0;
        scene->reward[target].active = 0;
    }
    if (mixer && mixer->cue_bank && scene->rotor_on) {
        const int cue = audio_find_cue(mixer->cue_bank, "bs15_rotor");
        if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
    }
    scene->rotor_on = 0;
    scene->shot_sounds = scene->missile_sounds = 0;
    scene->reward_pickups = 0;
}

static inline int radio_middle_box(const RadioMiddleScene *scene, unsigned target, float box[4], float position[3]) {
    static const unsigned parts[5] = {2, 13, 14, 15, 3};
    if (target >= 5 || !(scene->visible & (1u << parts[target]))) return 0;
    const unsigned part = parts[target];
    const Character *model = scene->models[radio_middle_assets[part]];
    const float *matrix = scene->matrix[part];
    memcpy(position, matrix + 9, 12);
    float actor[3][3];
    for (int row = 0; row < 3; row++) memcpy(actor[row], matrix + row * 3, 12);
    if (model && model->extra && model->extra_size == 28 && !memcmp(model->extra, "MN9N", 4)) {
        float origin[3], angles[3], native[3][3];
        int32_t units[3];
        memcpy(origin, model->extra + 4, 12);
        memcpy(units, model->extra + 16, 12);
        for (int axis = 0; axis < 3; axis++) angles[axis] = units[axis] * (6.28318530718f / 65536);
        radio_rotation_basis(angles, native);
        for (int axis = 0; axis < 3; axis++) {
            for (int row = 0; row < 3; row++) {
                actor[row][axis] = 0;
                for (int component = 0; component < 3; component++)
                    actor[row][axis] += native[component][row] * matrix[component * 3 + axis];
                position[axis] -= origin[row] * matrix[row * 3 + axis];
            }
        }
    }
    const float vertical = target == 0 ? -100 : target == 4 ?
        (scene->boss.core.state == RADIO_CORE_GUARD || scene->boss.core.state == RADIO_CORE_OPEN ||
         scene->boss.core.state == RADIO_CORE_CLOSE ? 55 : -75) : 0;
    for (int axis = 0; axis < 3; axis++) position[axis] += actor[2][axis] * vertical +
        (target > 0 && target < 4 ? actor[0][axis] * 30 : 0);
    const float radius = target == 0 ? 80 : target == 4 ? 65 : 50;
    const float height = target == 0 ? 90 : target == 4 ? 72 : 60;
    box[0] = position[1] - radius; box[2] = position[1] + radius;
    box[1] = position[2] - height; box[3] = position[2] + height;
    return 1;
}

static inline void radio_middle_feedback(RadioMiddleScene *scene, const Player *player, EffectWorld *world,
                                         AudioMixer *mixer) {
    if (mixer && mixer->bank && scene->reward_pickups)
        audio_play(mixer, audio_find_cue(mixer->bank, "xel_pickup"), 1);
    scene->reward_pickups = 0;
    for (int target = 0; world && target < 5; target++) {
        const EnemyXel *reward = &scene->reward[target];
        int handle = scene->reward_fx[target] - 1;
        if (reward->active) {
            if (!fx_alive(world, handle)) handle = fx_spawn_projectile(world,
                effects_find(world->lib, target == 4 ? "xel_boss" : "xel_power"), reward->pos);
            scene->reward_fx[target] = handle + 1;
            fx_move(world, handle, reward->pos);
        } else if (scene->reward_fx[target]) {
            fx_kill(world, handle);
            scene->reward_fx[target] = 0;
        }
    }
    for (unsigned index = 0; index < scene->blast_count; index++) {
        if (world) {
            const int handle = fx_spawn_impact(world, effects_find(world->lib, "explode_large"), scene->blast_positions[index]);
            fx_set_scale(world, handle, scene->blast_scales[index]);
        }
        if (mixer && mixer->cue_bank) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs15_explosion"), 1);
    }
    if (mixer && mixer->cue_bank) for (unsigned i = 0; i < scene->wing_sounds; i++)
        audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs15_wing_break"), 1);
    scene->blast_count = scene->wing_sounds = 0;
    if (!scene->active || scene->route || scene->boss.state == RADIO_MIDDLE_DEAD || player->dead_time > 0) {
        radio_middle_stop_feedback(scene, world, mixer);
        return;
    }
    const Character *body = scene->models[0];
    static const char *const smoke_sockets[9] = {"M_Head", "R_Wing", "L_Wing", "Smoke1", "Smoke2", "Smoke3",
                                                "Smoke4", "Smoke5", "Smoke6"};
    for (int index = 0; world && body && index < 9; index++) {
        if (!(scene->smoke_mask & (1u << index))) continue;
        float position[3];
        if (!character_socket(body, smoke_sockets[index], scene->skin[0], scene->matrix[0], position)) continue;
        int handle = scene->smoke_fx[index] - 1;
        /* impact priority: the breakup's blasts must not evict and restart the loops every frame (flicker) */
        if (!fx_alive(world, handle)) handle = fx_spawn_impact(world, effects_find(world->lib, "bs15_smoke"), position);
        scene->smoke_fx[index] = handle + 1;
        fx_move(world, handle, position);
    }
    for (unsigned phase = 0; phase < 12; phase++) {
        if (!(scene->sparks & (1u << phase)) || !body) continue;
        float position[3];
        if (!character_socket(body, "M_Back", scene->skin[0], scene->matrix[0], position)) continue;
        position[0] -= 100;
        if (phase < 6) position[2] += -250 + 250.0f / 6 * phase;
        else position[1] += 350.0f / 6 * (phase - 5);
        if (world) fx_spawn_impact(world, effects_find(world->lib, "shot_hit"), position);
        if (mixer && mixer->cue_bank) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs15_wing_break"), 1);
    }
    scene->sparks = 0;
    if (mixer && mixer->cue_bank) {
        const int rotor = audio_find_cue(mixer->cue_bank, "bs15_rotor");
        if (!scene->rotor_on && rotor >= 0) {
            audio_play_bank_cue(mixer, rotor, 1);
            scene->rotor_on = 1;
        }
        const int shot = audio_find_cue(mixer->cue_bank, "bs15_shot");
        const int missile = audio_find_cue(mixer->cue_bank, "zk03_missile");
        for (unsigned i = 0; shot >= 0 && i < scene->shot_sounds; i++) audio_play_bank_cue(mixer, shot, 1);
        for (unsigned i = 0; missile >= 0 && i < scene->missile_sounds; i++) audio_play_bank_cue(mixer, missile, 1);
    }
    scene->shot_sounds = scene->missile_sounds = 0;
    for (unsigned target = 0; world && target < 5; target++) {
        const RadioPartHealth *health = radio_middle_health(scene, target);
        float box[4], position[3];
        if (health->weak && health->health > 0 && radio_middle_box(scene, target, box, position)) {
            int handle = scene->weak_fx[target] - 1;
            if (!fx_alive(world, handle)) handle = fx_spawn(world, effects_find(world->lib, "weak"), position);
            scene->weak_fx[target] = handle + 1;
            fx_set_tint(world, handle, target == 4 ? .58f : 1, 0, target == 4 ? 1 : 0);
            fx_set_scale(world, handle, target > 0 && target < 4 ? 1.5f : 1);
            fx_move(world, handle, position);
        } else if (scene->weak_fx[target]) {
            fx_deactivate(world, scene->weak_fx[target] - 1);
            scene->weak_fx[target] = 0;
        }
    }
}

static inline int radio_middle_shot_hit(Player *player, int index, const float box[4], uint64_t *hits,
                                        int target, int attachable) {
    Shot *shot = &player->shots[index];
    const uint64_t bit = UINT64_C(1) << index;
    if (!player_shot_can_contact(shot)) { *hits &= ~bit; return 0; }
    if (shot->stuck || shot->kind == SHOT_BLAST || shot->kind == SHOT_PROPELLER ||
        (shot->kind == SHOT_FREEZE && shot->ray))
        return player_shot_boss_part(player, index, box, 20, PLAYER_TARGET_BOSS + target, attachable);
    if (*hits & bit) return 0;
    if (shot->kind != SHOT_BUSTER) {
        const int previous_hit = shot->boss_hit;
        shot->boss_hit = 0;
        const int damage = player_shot_boss_part(player, index, box, 20, PLAYER_TARGET_BOSS + target, attachable);
        if (shot->boss_hit) *hits |= bit;
        shot->boss_hit = previous_hit;
        return damage;
    }
    if (!shot->swept || !player_shot_before_wall(shot, box) || fmaxf(shot->previous_y, shot->pos[1]) < box[0] - 20 ||
        fminf(shot->previous_y, shot->pos[1]) > box[2] + 20 ||
        fmaxf(shot->previous_z, shot->pos[2]) < box[1] - 20 ||
        fminf(shot->previous_z, shot->pos[2]) > box[3] + 20) return 0;
    const int damage = player_shot_damage(shot);
    const float entry = shot->dir > 0 ? box[0] : box[2];
    if (shot->powered) {
        *hits |= bit;
        player_shot_impact(player, index, entry, shot->pos[2]);
    } else {
        shot->pos[1] = entry;
        player_shot_hit(player, index);
    }
    return damage;
}

static inline void radio_middle_scene_combat(RadioMiddleScene *scene, Player *player) {
    scene->absorbed = 0;
    if (!scene->active || player->hidden || player->dead_time > 0) return;
    for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
        const Shot *shot = &player->shots[index];
        if (!shot->active || shot->time < scene->shot_time[index] || shot->pulse != scene->shot_pulse[index])
            for (int target = 0; target < 5; target++) scene->shot_hits[target] &= ~(UINT64_C(1) << index);
        scene->shot_time[index] = shot->time;
        scene->shot_pulse[index] = shot->pulse;
    }
    if (!player->attack.boss_hit) scene->melee_hits = 0;
    for (unsigned target = 0; target < 5; target++) {
        RadioPartHealth *health = radio_middle_health(scene, target);
        if (health->health <= 0) continue;
        float box[4], position[3];
        if (!radio_middle_box(scene, target, box, position)) continue;
        const float radius = target == 0 ? 80 : target == 4 ? 65 : 50;
        if (fabsf(position[0] - player->plane_x) > radius + 32) continue;
        int allowed = target == 4 ? scene->boss.state == RADIO_MIDDLE_CORE && radio_core_can_damage(&scene->boss.core) :
            target == 0 ? scene->boss.state == RADIO_MIDDLE_HEAD : scene->boss.state == RADIO_MIDDLE_BACK;
        if (target == 0 && scene->models[4]) {
            const int entry = character_clip(scene->models[4], "BS15_Head_Entry");
            if (scene->boss.time < .4f + character_clip_length(scene->models[4], entry)) allowed = 0;
        }
        if (allowed) player_add_ray_boss_target(player, PLAYER_TARGET_BOSS + target, box);
        for (int shot = 0; shot < PLAYER_MAX_SHOTS; shot++) {
            if (fabsf(player->shots[shot].pos[0] - position[0]) > radius + 20) continue;
            const int damage = radio_middle_shot_hit(player, shot, box, &scene->shot_hits[target], (int)target, allowed);
            if (damage > 0) radio_part_damage(health, target == 4 ?
                boss_scaled_damage(damage, boss_shot_rate(&BOSS_RATES_BS15, player, &player->shots[shot])) : damage, allowed);
        }
        float attack[4];
        if (!(scene->melee_hits & (1u << target)) && player_attack_box(player, attack) &&
            attack[0] < box[2] && attack[2] > box[0] && attack[1] < box[3] && attack[3] > box[1]) {
            scene->melee_hits |= 1u << target;
            player->attack.boss_hit = 1;
            const int damage = player_attack_damage(player);
            if (damage > 0) {
                const int struck = radio_part_damage(health, target == 4 ?
                    boss_scaled_damage(damage, boss_attack_rate(&BOSS_RATES_BS15, player)) : damage, allowed);
                /* MN9Bs15CoreShield refracts while the core guards */
                const int guarded = target == 4 && !health->weak && scene->boss.state == RADIO_MIDDLE_CORE && !allowed;
                if (guarded || (struck && health->health > 0 && !health->weak)) player_ray_tackle_bump(player);
                player_attack_struck(player, position[1], position[2]);
            }
        }
        float bounds[4];
        player_box(player, bounds);
        const int vertical = bounds[1] < box[3] && bounds[3] > box[1];
        const int dash = player->dashing || player->swept_dash || player->swoop == SWOOP_DIVE;
        const float left = fminf(player->previous_y, player->y) - 32, right = fmaxf(player->previous_y, player->y) + 32;
        if (health->weak && allowed && dash && vertical && left < box[2] + 200 && right > box[0] - 200) {
            scene->absorb_level[target] = radio_part_absorb(health);
            memcpy(scene->absorb_at[target], position, 12);
            scene->absorbed |= 1u << target;
            EnemyXel *reward = &scene->reward[target];
            *reward = (EnemyXel){.active = 1, .life = 1,
                .grade = enemy_resorption_grade(scene->absorb_level[target]), .rate = player_tackle_recovery(player)};
            memcpy(reward->pos, position, sizeof(reward->pos));
            player_add_event(player, PEV_ABSORB, position[1], position[2], position[0]);
        } else if (!health->weak && allowed && vertical && bounds[0] < box[2] && bounds[2] > box[0]) {
            player_hurt_combat(player, target == 4 ? 4 : 2, position[1]);
        }
    }
}

static inline int radio_middle_shell(Enemies *enemies, const float muzzle[3], float vy, float vz,
                                     float delay, float homing) {
    const int index = enemies_fire(enemies, muzzle[1], muzzle[2], vy, vz, 5, delay, homing, 0);
    if (index >= 0) {
        enemies->bullets[index].pos[0] = muzzle[0];
        enemies->bullets[index].fx_kind = homing > 0 ? BULLET_FX_BS15_MISSILE : BULLET_FX_BS15;
        for (int event = enemies->event_count - 1; event >= 0; event--) {
            EnemyEvent *fired = &enemies->events[event];
            if (fired->type == EEV_FIRE && fired->bullet == index) {
                memcpy(fired->pos, muzzle, sizeof(fired->pos));
                break;
            }
        }
    }
    return index;
}

static inline void radio_middle_projectiles(const RadioMiddleScene *scene, Enemies *enemies) {
    if (!scene->active || scene->route) return;
    for (int index = 0; index < ENEMY_MAX_BULLETS; index++) {
        EnemyBullet *bullet = &enemies->bullets[index];
        if (!bullet->active || (bullet->fx_kind != BULLET_FX_BS15 && bullet->fx_kind != BULLET_FX_BS15_MISSILE)) continue;
        for (int axis = 0; axis < 3; axis++) bullet->pos[axis] += scene->ship_delta[axis];
    }
}

static inline void radio_middle_core_fire(RadioMiddleScene *scene, Enemies *enemies) {
    if (!scene->boss.core_shots || !(scene->visible & (1u << 3)) || !scene->models[1]) return;
    float muzzle[3];
    if (!character_socket(scene->models[1], "Fire_Mouth", scene->skin[3], scene->matrix[3], muzzle)) return;
    for (int shot = 0; shot < scene->boss.core_shots && shot < 3; shot++) {
        radio_middle_shell(enemies, muzzle, scene->boss.core.shots[shot][0], scene->boss.core.shots[shot][1], 0, 0);
    }
    scene->shot_sounds++;
    scene->boss.core_shots = 0;
}

static inline void radio_middle_scene_fire(RadioMiddleScene *scene, Enemies *enemies, const Player *player, float dt) {
    if (!scene->active || player->dead_time > 0 || player->hidden || !(dt > 0) || !isfinite(dt)) return;
    radio_middle_core_fire(scene, enemies);
    RadioMiddleBoss *boss = &scene->boss;
    if (boss->state == RADIO_MIDDLE_HEAD && boss->head.health > 0 && scene->models[4]) {
        const int entry = character_clip(scene->models[4], "BS15_Head_Entry");
        if (boss->time < .4f + character_clip_length(scene->models[4], entry)) return;
        boss->head_attack_time += dt;
        float muzzle[3];
        if (!character_socket(scene->models[4], "Fire", scene->skin[2], scene->matrix[2], muzzle)) return;
        const float dy = player->y - muzzle[1], dz = player->z + 64 - muzzle[2];
        const int seen = fabsf(dy) <= 1500 && fabsf(dz) <= 800;
        if (boss->head_phase == 0 && boss->head_attack_time >= .2f) {
            boss->head_phase = 1;
            boss->head_attack_time = 0;
        } else if (boss->head_phase == 1) {
            scene->head_roll = fmaxf(-15, scene->head_roll - 50 * dt);
            if (scene->head_roll <= -15) {
                boss->head_phase = 2;
                boss->head_attack_time = 0;
            }
        } else if (boss->head_phase == 2 && boss->head_attack_time >= .2f && seen) {
            const float desired = fmaxf(-70, fminf(70, atan2f(-dy, -dz) * 57.2957795131f));
            scene->head_angle += fmaxf(-100 * dt, fminf(100 * dt, desired - scene->head_angle));
            if (fabsf(scene->head_angle - desired) < .01f) {
                const float angle = scene->head_angle * .01745329252f;
                scene->head_direction[0] = -sinf(angle);
                scene->head_direction[1] = -cosf(angle);
                boss->head_phase = 3;
                boss->head_attack_time = 0;
            }
        } else if (boss->head_phase == 3 && boss->head_attack_time >= .4f) {
            for (int shot = 0; shot < 3; shot++) {
                const float angle = (shot == 0 ? 0 : shot == 1 ? -10 : 10) * .01745329252f;
                const float vy = (scene->head_direction[0] * cosf(angle) - scene->head_direction[1] * sinf(angle)) * 800;
                const float vz = (scene->head_direction[0] * sinf(angle) + scene->head_direction[1] * cosf(angle)) * 800;
                const int index = radio_middle_shell(enemies, muzzle, vy, vz, 0, 0);
                if (index >= 0) {
                    enemies->bullets[index].accel = 30000;
                }
            }
            boss->head_phase = 4;
            boss->head_attack_time = 0;
            scene->shot_sounds++;
        } else if (boss->head_phase == 4 && boss->head_attack_time >= (boss->head.weak ? 5.0f : 2.5f)) {
            boss->head_phase = 2;
            boss->head_attack_time = .2f;
        }
    }
    if (boss->state != RADIO_MIDDLE_BACK) return;
    for (unsigned gun = 0; gun < 3; gun++) {
        if (boss->guns[gun].health <= 0 || boss->guns[gun].weak || !scene->models[2] || !(scene->visible & (1u << (13 + gun)))) continue;
        float muzzle[3];
        if (!character_socket(scene->models[2], "Fire1", scene->skin[13 + gun], scene->matrix[13 + gun], muzzle)) continue;
        boss->gun_time[gun] += dt;
        const float dy = player->y - muzzle[1], dz = player->z + 64 - muzzle[2];
        const float target_angle = player->y > scene->matrix[13 + gun][10] ? 205 : 25;
        if (boss->gun_phase[gun] == 0) boss->gun_angle[gun] +=
            fmaxf(-480 * dt, fminf(480 * dt, target_angle - boss->gun_angle[gun]));
        if (boss->gun_phase[gun] == 0 && fabsf(boss->gun_angle[gun] - target_angle) < .01f &&
            boss->gun_time[gun] >= 1.7f && fabsf(dy) < 1200 && fabsf(dz) < 600) {
            boss->gun_phase[gun] = 1;
            boss->gun_time[gun] = 0;
        } else if (boss->gun_phase[gun] == 1 && boss->gun_time[gun] >= .5f) {  /* BeforeShootTimerCannon */
            boss->gun_phase[gun] = 2;
            boss->gun_time[gun] = 0;
            boss->gun_shots[gun] = 0;
        } else if (boss->gun_phase[gun] == 2) {
            if (!boss->gun_shots[gun]) {
                float front[3], back[3];
                if (!character_socket(scene->models[2], "Fire1", scene->skin[13 + gun], scene->matrix[13 + gun], front) ||
                    !character_socket(scene->models[2], "Fire1_back", scene->skin[13 + gun], scene->matrix[13 + gun], back)) continue;
                const float launch_y = front[1] - back[1], launch_z = front[2] - back[2];
                const float length = hypotf(launch_y, launch_z);
                if (length < .001f) continue;
                radio_middle_shell(enemies, muzzle, 600 * launch_y / length, 600 * launch_z / length, .4f, 2.7f);
                scene->missile_sounds++;
                boss->gun_shots[gun]++;
            }
            if (boss->gun_shots[gun] && boss->gun_time[gun] >= .2f) {  /* CannonWaitAfterShooting */
                boss->gun_phase[gun] = 0;
                boss->gun_time[gun] = 0;
            }
        }
    }
}

/* SeqAct_MN9HUD_4 hides the HUD from the teleport (or Event00Base_NotDeath_In) until Delay_12 shows it again. */
static inline int radio_middle_hud_hidden(const RadioMiddleScene *scene) {
    return scene->active && (scene->route == 2 || scene->route == 5 || (scene->route == 3 && scene->route_time > 0));
}

/* SubSequenceHangable after the middle boss. route: 1 fade out (core destroyed), 2 fade in on the carrier's handoff
   deck, 3 the carrier still flies to it (the boss escaped), 4 waiting for the demo, 5 demo (src/radio_event.h owns
   it: event_request starts it, event_done ends it), 6 Beck plays again and the exit hook comes down. */
static inline void radio_middle_scene_after(RadioMiddleScene *scene, RadioTower *radio, RadioAirship *airship,
                                            Level *level, Player *player, float dt) {
    if (!scene->active || !airship->handoff_loaded || player->dead_time > 0 || player->hidden ||
        !(dt > 0) || !isfinite(dt)) return;
    if (!scene->route) {
        const int carrier_finished = !scene->boss.core_dead && scene->clock >= airship->pawn_movement[1].length;
        if (scene->boss.state != RADIO_MIDDLE_DEAD && !carrier_finished) return;
        scene->route = scene->boss.core_dead ? 1 : 3;
        scene->route_time = 0;
        memset(scene->debris, 0, sizeof(scene->debris));
        if (scene->route == 1) player->demo = 1;
    }
    scene->route_time += dt;
    if (scene->route == 1) {
        /* SeqAct_NotifyStartFade_60 (1 s), then Destroy Bs15, Teleport Gm31 -> Note_14 and Beck -> Note_15. */
        scene->fade = fminf(1, scene->route_time);
        if (scene->route_time >= 1.01f) {
            memcpy(scene->ship, airship->handoff, sizeof(scene->ship));
            player->plane_x = level->plane_x = airship->handoff_player[0];
            player->y = player->previous_y = airship->handoff_player[1];
            player->z = player->previous_z = airship->handoff_player[2] - 64;
            player->vy = player->vz = 0;
            player->hang = HANG_NONE;
            player->hook = -1;
            player->grounded = 0;
            scene->visible = 0;
            scene->route = 2;
            scene->route_time = 0;
            radio_airship_deck_move(airship, level, scene->ship, 1);
        }
    } else if (scene->route == 2) {
        /* NotifyStartFade_62 (1 s) -> Event00Base_Death_In -> BossGauge -> Delay_6 0.5 s. */
        scene->fade = fmaxf(0, 1 - scene->route_time);
        if (scene->route_time >= 1.5f) {
            scene->route = 5;
            scene->route_time = 0;
            scene->event_request = 1;
        }
    } else if (scene->route == 3) {
        /* SeqAct_Interp_10 Completed with bCoreDead false -> Event00Base_NotDeath_In -> PlayerDemo -> Delay_2 1 s. */
        if (scene->clock < airship->pawn_movement[1].length) scene->route_time = 0;
        else {
            player->demo = 1;
            if (scene->route_time >= 1) {
                scene->route = 5;
                scene->route_time = 0;
                scene->event_request = 1;
            }
        }
        scene->visible = 0;
    } else if (scene->route == 5 && scene->event_done) {
        scene->route = 6;
        scene->route_time = 0;
        scene->fade = 0;
        player->demo = 0;
        radio->middle_exit_ready = 1;
    }
}

static inline void radio_middle_blast(RadioMiddleScene *scene, const float position[3], float scale) {
    if (scene->blast_count >= 24) return;
    memcpy(scene->blast_positions[scene->blast_count], position, 12);
    scene->blast_scales[scene->blast_count++] = scale;
}

static inline void radio_middle_breakup(RadioMiddleScene *scene, unsigned previous_visible, float dt) {
    RadioMiddleBoss *boss = &scene->boss;
    const int state = boss->state;
    scene->shake_time = fmaxf(0, scene->shake_time - dt);
    if (state != scene->presentation_state) {
        scene->explosion_time = .1f;
        if (state == RADIO_MIDDLE_BREAK_HEAD) scene->smoke_mask |= 1;
        if (state == RADIO_MIDDLE_BREAK_RIGHT || state == RADIO_MIDDLE_BREAK_LEFT) {
            const unsigned part = state == RADIO_MIDDLE_BREAK_RIGHT ? 5 : 4;
            scene->smoke_mask |= 1u << (state == RADIO_MIDDLE_BREAK_RIGHT ? 1 : 2);
            radio_middle_blast(scene, scene->matrix[part] + 9, 1);
            scene->wing_sounds++;
            game_rumble_offer(&scene->rumble, RUMBLE_HIT);
        }
        scene->presentation_state = state;
    }
    if (state == RADIO_MIDDLE_SEPARATE_BACK || state == RADIO_MIDDLE_PURGE_BACK) {
        while (scene->spark_phase < 12 && (state == RADIO_MIDDLE_PURGE_BACK || boss->time + .0001f >= scene->spark_phase * .1f)) {
            const unsigned phase = (unsigned)scene->spark_phase++;
            scene->sparks |= 1u << phase;
            if (phase & 1) scene->smoke_mask |= 1u << (3 + phase / 2);
        }
    }
    if (state == RADIO_MIDDLE_BREAK_HEAD || state == RADIO_MIDDLE_BREAK_BACK || state == RADIO_MIDDLE_BREAK_CORE) {
        scene->explosion_time -= dt;
        if (scene->explosion_time <= 0) {
            float position[3];
            const unsigned tick = (unsigned)(boss->clock * 1000);
            for (int axis = 0; axis < 3; axis++) position[axis] = scene->ship[axis] + boss->position[axis];
            position[0] += state == RADIO_MIDDLE_BREAK_HEAD ? 600 : (float)(tick % 300) - 450;
            position[1] -= 100;
            position[2] += (float)(tick % 200) - 100;
            radio_middle_blast(scene, position, .3f);
            scene->explosion_time += .1f + (tick % 40) * .01f;
        }
        if (state == RADIO_MIDDLE_BREAK_CORE && boss->time >= 5 && boss->time - dt < 5) {
            float position[3];
            for (int axis = 0; axis < 3; axis++) position[axis] = scene->ship[axis] + boss->position[axis];
            radio_middle_blast(scene, position, 3);
            scene->shake_time = 2.5f;
            game_rumble_offer(&scene->rumble, RUMBLE_HEAVY);
        }
    }
    const unsigned detached = boss->lost_parts & ~scene->debris_started & previous_visible & ~((1u << 2) | (7u << 13));
    for (unsigned part = 1; part < RADIO_MIDDLE_PARTS; part++) {
        RadioMiddleDebris *debris = &scene->debris[part];
        if (detached & (1u << part)) {
            memcpy(debris->matrix, scene->matrix[part], sizeof(debris->matrix));
            float length = 0;
            for (int axis = 0; axis < 3; axis++) {
                debris->direction[axis] = debris->matrix[9 + axis] - scene->ship[axis] - boss->position[axis];
                length += debris->direction[axis] * debris->direction[axis];
            }
            length = sqrtf(fmaxf(length, .001f));
            for (int axis = 0; axis < 3; axis++) debris->direction[axis] /= length;
            if (part != 1) {
                debris->direction[0] -= .5f;
                debris->direction[1] *= 5;
                debris->direction[2] += 10;
            }
            length = sqrtf(debris->direction[0] * debris->direction[0] + debris->direction[1] * debris->direction[1] +
                           debris->direction[2] * debris->direction[2]);
            for (int axis = 0; axis < 3; axis++) debris->direction[axis] /= fmaxf(length, .001f);
            debris->rotation = part % 7 + 1;
            debris->active = 1;
            debris->age = 0;
            scene->debris_started |= 1u << part;
        }
        if (!debris->active) continue;
        debris->age += dt;
        if (debris->age >= (part == 1 ? .7f : 5)) {
            if (part == 1) {
                float position[3];
                memcpy(position, scene->matrix[part] + 9, sizeof(position));
                position[1] += 100;
                position[2] -= 50;
                radio_middle_blast(scene, position, 1);
            }
            debris->active = 0;
            scene->visible &= ~(1u << part);
            continue;
        }
        float *matrix = scene->matrix[part];
        memcpy(matrix, debris->matrix, sizeof(debris->matrix));
        const float t = debris->age;
        const float acceleration = part == 1 ? 400 : 3000;
        const float speed = part == 1 ? 400 : 5000;
        const float accelerate_time = fminf(t, (10000 - speed) / acceleration);
        const float distance = speed * accelerate_time + .5f * acceleration * accelerate_time * accelerate_time +
            10000 * (t - accelerate_time);
        for (int axis = 0; axis < 3; axis++) matrix[9 + axis] += debris->direction[axis] * distance;
        if (part != 1) {
            float angles[3], basis[3][3];
            for (int axis = 0; axis < 3; axis++) angles[axis] = (debris->rotation & (1u << axis)) ?
                t * 8.72664626f * (part & 1 ? 1 : -1) : 0;
            radio_rotation_basis(angles, basis);
            for (int row = 0; row < 3; row++) for (int axis = 0; axis < 3; axis++) {
                matrix[row * 3 + axis] = 0;
                for (int k = 0; k < 3; k++) matrix[row * 3 + axis] += debris->matrix[row * 3 + k] * basis[k][axis];
            }
        } else {
            const Character *back = scene->models[3];
            const int clip = back ? character_clip(back, "Bs15_Back_Fall") : -1;
            if (clip >= 0) {
                const AnimLayer pose = {clip, t, 0};
                character_pose(back, &pose, &pose, 0, NULL, 0, 0, scene->skin[part]);
            }
        }
        scene->visible |= 1u << part;
    }
}

static inline void radio_middle_scene_update(RadioMiddleScene *scene, RadioTower *radio, RadioAirship *airship,
                                            Level *level, Player *player, float dt) {
    scene->rumble = RUMBLE_NONE;
    memset(scene->ship_delta, 0, sizeof(scene->ship_delta));
    if (!(dt >= 0) || !isfinite(dt) || player->dead_time > 0 || player->hidden || !airship->pawn_loaded) return;
    for (unsigned target = 0; target < 5; target++) {
        EnemyXel *reward = &scene->reward[target];
        if (!reward->active) continue;
        reward->life -= dt;
        if (reward->life <= 0) { reward->active = 0; continue; }
        reward->speed += 4000 * dt;
        const float destination[3] = {player->plane_x, player->y, player->z + 64};
        float distance = 0;
        for (int axis = 0; axis < 3; axis++) {
            const float delta = destination[axis] - reward->pos[axis];
            distance += delta * delta;
        }
        distance = sqrtf(distance);
        const float fraction = distance > 0 ? fminf(1, reward->speed * dt / distance) : 1;
        for (int axis = 0; axis < 3; axis++) reward->pos[axis] += (destination[axis] - reward->pos[axis]) * fraction;
        if (fraction == 1) {
            reward->active = 0;
            if (target < 4) player_give_xel(player, ACXEL_POWER);
            player_xel_energy(player, reward->grade, reward->rate);
            scene->reward_pickups++;
        }
    }
    player->grid.plane_x = radio->plane_x;
    if (!radio->middle_started) {
        radio_middle_scene_reset(scene);
        player->plane_x = level->plane_x;
        memcpy(scene->ship, airship->pawn_position, sizeof(scene->ship));
        radio_airship_deck_move(airship, level, scene->ship, 0);
        return;
    }
    if (radio_middle_exit(radio, player, level) || radio->middle_exited) {
        scene->active = 0;
        scene->visible = 0;
        scene->fade = 0;
        radio_airship_deck_move(airship, level, scene->ship, 0);
        return;
    }
    if (!scene->active) {
        memcpy(scene->ship, airship->pawn_position, sizeof(scene->ship));
        if (radio_middle_arrival(radio, player, level)) {
            radio_middle_start(&scene->boss);
            scene->active = 1;
        }
    }
    if (scene->active) {
        float previous[3];
        memcpy(previous, scene->ship, sizeof(previous));
        if (scene->route < 2 || scene->route == 3) {
            scene->clock += dt;
            const OilFoothold *movement = &airship->pawn_movement[1];
            for (int axis = 0; axis < 3; axis++) scene->ship[axis] = airship->pawn_position[axis] +
                oil_key_curve(movement, fminf(scene->clock, movement->length), axis) - oil_key_curve(movement, 0, axis);
        }
        for (int axis = 0; axis < 3; axis++) scene->ship_delta[axis] = scene->ship[axis] - previous[axis];
        if ((player->grounded || (!scene->route && player->z >= previous[2] - 200)) &&
            fabsf(player->plane_x - scene->ship[0]) < 100 && airship->deck_mover >= 0) {
            const LevelMover *deck = &level->movers[airship->deck_mover];
            if (player->y >= deck->y_min + previous[1] - airship->pawn_position[1] &&
                player->y <= deck->y_max + previous[1] - airship->pawn_position[1]) {
                player->y += scene->ship[1] - previous[1];
                if (player->grounded) player->z += scene->ship[2] - previous[2];
            }
        }
        /* Gm31.Tick bases nearby shells on the carrier, not on the stationary tower. */
        for (int index = 0; index < PLAYER_MAX_SHOTS; index++) {
            Shot *shot = &player->shots[index];
            if (!shot->active || fabsf(shot->pos[0] - scene->ship[0]) >= 100) continue;
            shot->pos[1] += scene->ship[1] - previous[1];
            shot->pos[2] += scene->ship[2] - previous[2];
        }
        const Character *body = scene->models[0];
        /* InterpData_17 Event0 asks Bs15 to leave before the carrier reaches the exit. */
        if (scene->clock >= 91.62801361f) scene->boss.escape_requested = 1;
        const int right = body ? character_clip(body, "Bs15_Body_Damage04") : -1;
        const int left = body ? character_clip(body, "Bs15_Body_Damage05") : -1;
        const unsigned previous_visible = scene->visible;
        radio_middle_step(&scene->boss, player, scene->ship,
                          right >= 0 ? character_clip_length(body, right) : 0,
                          left >= 0 ? character_clip_length(body, left) : 0, dt);
        scene->visible = radio_middle_prepare(&scene->boss, scene->models, scene->ship, scene->skin, scene->matrix);
        if ((scene->visible & (1u << 2)) && scene->boss.state == RADIO_MIDDLE_HEAD) {
            radio_middle_bone_rotation(scene->models[4], scene->skin[2], 1, 2, scene->head_angle);
            radio_middle_bone_rotation(scene->models[4], scene->skin[2], 1, 0, scene->head_roll);
        }
        if (!scene->route) radio_middle_breakup(scene, previous_visible, dt);
    }
    radio_airship_deck_move(airship, level, scene->ship, 1);
}

static inline int radio_tower_arena_ready(const RadioTower *radio, const Player *player) {
    if (radio->transfer) return 0;
    if (radio->transferred) return radio->transfer_time >= RADIO_TRANSFER_BOSS;
    return radio->arrival[2] > 67000 &&
        fabsf(player->y - radio->arrival[1]) < 512 && fabsf(player->z - radio->arrival[2]) < 512;
}

/* The transfer holds Beck from the grab until the boss start scene takes over. */
static inline int radio_tower_scene(const RadioTower *radio) {
    return radio->transfer || (radio->transferred && radio->transfer_time < RADIO_TRANSFER_BOSS);
}

/* NotifyStartFade to black (1.35 s) under the ride, black through the teleport and BossStart, then back (.5 s). */
static inline float radio_tower_fade(const RadioTower *radio) {
    if (!radio->transfer && !radio->transferred) return 0;
    const float t = radio->transfer_time;
    if (t < 1) return 0;
    if (t < 2.35f) return (t - 1) / 1.35f;
    if (t < RADIO_TRANSFER_END - .5f) return 1;
    return fmaxf(0, (RADIO_TRANSFER_END - t) / .5f);
}

/* CameraActor_3 (default FOVAngle 90, zero rotation) plus its InterpData_16 group, blended in from Delay .5 over the
   default BlendTime 2 with VTBlend_EaseIn; the teleport returns with ReturnBlendTime 0. Returns the view's sx, 0 when
   the gameplay camera stays. */
static inline float radio_transfer_camera(const RadioTower *radio, Camera *cam) {
    if (!radio->transfer || radio->transfer_time < .5f) return 0;
    const float t = radio->transfer_time, blend = fminf(1, (t - .5f) / 2), a = blend * blend;
    for (int axis = 0; axis < 3; axis++) {
        const float goal = radio_transfer_camera_actor[axis] + oil_key_curve(&radio_transfer_view, t, axis);
        cam->pos[axis] += (goal - cam->pos[axis]) * a;
    }
    cam->yaw -= cam->yaw * a;
    cam->pitch -= cam->pitch * a;
    cam->roll -= cam->roll * a;
    const float from = 2 * atanf(1 / VIEW_SX), fov = from + (1.5707963268f - from) * a;
    return 1 / tanf(fov * .5f);
}

static inline int radio_tower_transfer(RadioTower *radio, Player *player, Level *level, float dt) {
    if (!radio->transfer && !radio->transferred && player->hang == HANG_HOOK) {
        for (unsigned index = 0; index < radio->count; index++)
            if ((radio->hooks[index].mode & 4) && player->hook == radio->hooks[index].volume)
                radio->transfer = 1;
    }
    if (radio->transferred && radio->transfer_time < RADIO_TRANSFER_END) radio->transfer_time += fmaxf(0, dt);
    if (!radio->transfer) return 0;
    player->demo = 1;
    radio->transfer_time = fminf(RADIO_TRANSFER_TELEPORT, radio->transfer_time + fmaxf(0, dt));
    float lift[3];
    radio_transfer_offset(radio, lift);
    level->plane_x = player->plane_x = radio->plane_x + lift[0];
    radio_tower_place(radio, level);
    if (radio->transfer_time < RADIO_TRANSFER_TELEPORT) return 0;
    level->plane_x = player->plane_x = radio->plane_x;
    player->hang = HANG_NONE;
    player->hook = player->hook_last = -1;
    player->y = player->previous_y = radio->arrival[1];
    player->z = player->previous_z = radio->arrival[2];
    player->vy = player->vz = 0;
    player->grounded = player->dashing = player->swept_dash = 0;
    float nearest = 1e30f;
    for (unsigned index = 0; index < level->spawn_count; index++) {
        const float distance = hypotf(level->spawns[index][1] - player->y, level->spawns[index][2] - player->z);
        if (distance < nearest) { nearest = distance; player->spawn = index; }
    }
    radio->transfer = 0;
    radio->transferred = 1;
    radio_tower_place(radio, level);
    return 1;
}

#endif