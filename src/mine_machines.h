#ifndef MINE_MACHINES_H
#define MINE_MACHINES_H

#include <math.h>
#include <string.h>
#include "audio.h"
#include "crate.h"
#include "enemy.h"
#include "oil_platform.h"
#include "particles.h"
#include "player.h"
#include "viewer.h"

/* Mine's route machinery (persistent Kismet SubSeq_Gm23_Gm25_Move).
   - Gm25 (MN9Gm25Pawn_0, Gm25_NormalMove): MN9HostPlayerTrigger_8 fires the remote event Gm25_Move. SubSeq_Gm25
     enables its loop sound (bSeEnable) and plays InterpData_17: linear +13903.99 Y over 60 s (IMF_RelativeToInitial),
     then SeqAct_Destroy. Gm25_Move also starts the paused Gm01 footholds.
   - The last Gm23 (MN9Gm23Pawn_1, Gm23_RFastMove, following InterpActor_6 "Last_Gm23_Dummy"):
     MN9HostPlayerTrigger_7 starts SubSeq_Last_Gm23_Move: LastGm23MoveMatineeData (InterpData_91) is linear from
     -9680.02 to +727.96 Y over 25 s, relative to the first key (UE3 CalcInitialTransform), then the Wall_Crash cue.
     With Military Base cleared SubSeq_Bs05_Help_1 plays the same matinee until Battalion's main gun stops the drill
     (src/mine_battalion.h, mine_machines_stop_last).
   Both hit with HAP_Kill (MyHitAttack) and are the only damage causers the AT_Bedrock_Gm23_25 rocks accept. The
   meshes sit at the pawn location + the component Translation. Mesh axes in the world (rows), matched against the
   original: Gm25 mesh X along +Y; Gm23 (every drill, the pawns are never turned) mesh X along -X. */

enum { MINE_GM25, MINE_GM23, MINE_MACHINES };
enum { MINE_WAIT, MINE_MOVE, MINE_DONE };

typedef struct {
    float start[3], travel, length;  /* actor location, matinee Y delta and length */
    float mesh_z;                    /* SkeletalMeshComponent Translation Z */
    float half_y, bottom, top;       /* contact box: Y +-half_y, Z bottom..top above the mesh origin (mesh bounds) */
    float trigger[3], radius, half_height;
    float anim_rate;                 /* AnimSpeedRate */
    const char *clip, *loop_cue;
    int hide_when_done;              /* SeqAct_Destroy at the end */
} MineMachineInfo;

static const MineMachineInfo mine_machine_info[MINE_MACHINES] = {
    {{64.0f, 21710.0f, 2776.0f}, 13903.986f, 60.0f, -448.0f, 470.0f, -38.0f, 934.0f,
     {0.0f, 23781.67f, 2801.75f}, 144.7f, 648.4f, 2.0f, "Gm25_Rotation", "gm25_mining", 1},
    {{0.0f, 29992.0f, 754.0f}, 727.961f + 9680.016f, 25.0f, -192.0f, 200.0f, -23.0f, 407.0f,
     {0.0f, 31386.32f, 698.24f}, 558.75f, 125.0f, 4.0f, "Gm23_Rotation", "gm23_mining", 0},
};
static const float mine_machine_rows[MINE_MACHINES][9] = {{0, 1, 0, -1, 0, 0, 0, 0, 1}, {-1, 0, 0, 0, -1, 0, 0, 0, 1}};

/* The patrolling Gm23 drills (SubSeq_Gm23_Move, remote event Gm23_Move: MN9HostPlayerTrigger_6 at the foot of the
   ladder, or StageInit with RestartID 2). Each matinee is relative to the pawn's placed location (x 0).
   - Round_1 / Round_2 drills: two CurveAuto keys (eased), played forward, SeqAct_Delay 1 s, reverse, 1 s, again;
     a delay MoveLength - .8 after each move starts flips MoveDirection, UpdateMoveAnimSpeed then reversing the spin
     over TurnTime 2.5 (the pawn does not turn). Drill 0
     (MN9Gm23Pawn_3) is what chews the riprap tunnel under the ladder open.
   - Two generators of four drills each (bLooping linear matinees started SeqAct_Delay apart), running the long
     corridors one way and restarting from their start. */
#define MINE_PATROLS 14
typedef struct {
    float y, z, travel, length, delay;
    int looping, fast;  /* generator drill; Gm23_?FastMove (AnimSpeedRate 4) or SlowMove (2) */
} MinePatrolInfo;

static const MinePatrolInfo mine_patrol_info[MINE_PATROLS] = {
    {25024.0f, 9284.0f, -3472.0f, 4.0f, 0.0f, 0, 1},  /* 0_Gm23 (Pawn_3) */
    {25024.0f, 8580.0f, -3472.0f, 4.0f, 0.0f, 0, 1},  /* 1_Gm23 (Pawn_11) */
    {23040.0f, 5568.0f, -896.0f, 2.0f, 0.0f, 0, 0},   /* 10_Gm23 (Pawn_18) */
    {22160.0f, 5104.0f, 912.0f, 2.0f, 0.0f, 0, 0},    /* 11_Gm23 (Pawn_20) */
    {22288.0f, 4672.0f, -288.0f, 2.0f, 0.0f, 0, 0},   /* 12_Gm23 (Pawn_5) */
    {22896.0f, 4672.0f, 288.0f, 2.0f, 0.0f, 0, 0},    /* 13_Gm23 (Pawn_19) */
    {27560.0f, 7796.0f, -9680.0f, 17.0f, 0.0f, 1, 0}, /* generator 0: Pawn_8, 6, 16, 15 */
    {27560.0f, 7796.0f, -9680.0f, 17.0f, 8.5f, 1, 0},
    {27560.0f, 7796.0f, -9680.0f, 17.0f, 14.0f, 1, 0},
    {27560.0f, 7796.0f, -9680.0f, 17.0f, 21.0f, 1, 0},
    {17880.0f, 6912.0f, 9680.0f, 20.0f, 0.0f, 1, 1},  /* generator 1: Pawn_7, 9, 2, 10 */
    {17880.0f, 6912.0f, 9680.0f, 20.0f, 5.0f, 1, 1},
    {17880.0f, 6912.0f, 9680.0f, 20.0f, 10.0f, 1, 1},
    {17880.0f, 6912.0f, 9680.0f, 20.0f, 15.0f, 1, 1},
};
static const float mine_patrol_trigger[4] = {22559.47f - 144.69f, 9632.35f - 60.94f, 22559.47f + 144.69f,
                                             9632.35f + 60.94f};  /* MN9HostPlayerTrigger_6 cylinder as a box */
#define MINE_PATROL_CHECKPOINT_Y 22328.957f
static const float mine_approach_trigger[4] = {21319.70f, 10368.72f, 21499.70f, 10893.72f}; /* Trigger_3 */
static const float mine_approach_volume[4] = {21648, 9440, 23696, 10720}; /* TriggerVolume_25 */
static const float mine_approach_stop[4] = {23283.38f, 8975.18f, 23613.38f, 9628.31f}; /* Trigger_4 */
enum { MINE_QUAKE_WAIT, MINE_QUAKE_ARMED, MINE_QUAKE_DONE };

typedef struct {
    int state[MINE_MACHINES];
    float t[MINE_MACHINES];     /* matinee time */
    float anim[MINE_MACHINES];  /* rotation clip time */
    int loop[MINE_MACHINES];    /* loop cue playing */
    int crash;                  /* Wall_Crash cue pending */
    float player_y, player_z;
    uint64_t rocks_open[(CRATE_MAX + 63) / 64];  /* MN9Zk21Rock crates whose Zk21 have come out */
    /* PlDistanceCameraShake: blend weight, time to the next CameraCheckDelay restart, the offsets (y, z) blended
       from and to, ShakeSoundCue playing */
    float shake, shake_check, shake_from[2], shake_to[2];
    unsigned shake_rng;
    int shake_sound;
    int approach;                     /* Trigger_3 arms the quake; the first drill ends it */
    float approach_t, approach_weight, rumble_wait;
    GameRumbleCue rumble;
    int patrols_on;                    /* Gm23_Move fired */
    float patrol_t;                    /* since Gm23_Move */
    /* Battalion's help (src/mine_battalion.h): 10_Gm23 is destroyed; the last drill is knocked back and stopped
       (InterpData_8 clock), 14_Gm23's rattle roll (degrees). */
    int help;
    int last_stop;
    float last_stop_t;
    float broken_roll;
    /* KillEffect (zk23 / zk25_DeathArea) handles: route machines, patrols, the Seismic intro's drill. */
    int spark[MINE_MACHINES + MINE_PATROLS + 1];
    const EffectLibrary *spark_lib;
    int spark_system[MINE_MACHINES];
} MineMachines;

#define MINE_PATROL_GONE 2  /* 10_Gm23: Help_0's Init destroys it */
static inline int mine_patrol_present(const MineMachines *m, int i) { return !(m->help && i == MINE_PATROL_GONE); }

/* A patrol drill's Y, MoveDirection (+-1) and current movement direction (0 holding). */
static inline float mine_patrol_y(const MineMachines *m, int i, int *facing, int *moving) {
    const MinePatrolInfo *info = &mine_patrol_info[i];
    const int sign = info->travel > 0.0f ? 1 : -1;
    /* Keep the surviving Round_2 drills moving with help too; frozen lower drills seal the passage. */
    const float t = m->patrols_on ? m->patrol_t - info->delay : -1.0f, l = info->length;
    *facing = sign;
    *moving = 0;
    if (t < 0.0f) return info->y;
    if (info->looping) {
        *moving = sign;
        return info->y + info->travel * fmodf(t, l) / l;
    }
    const float u = fmodf(t, 2.0f * l + 2.0f);
    if (u >= l - .8f && u < 2.0f * l + 1.0f - .8f) *facing = -sign;
    float s;
    if (u < l) s = u / l, *moving = sign;
    else if (u < l + 1.0f) s = 1.0f;
    else if (u < 2.0f * l + 1.0f) s = 1.0f - (u - l - 1.0f) / l, *moving = -sign;
    else s = 0.0f;
    return info->y + info->travel * s * s * (3.0f - 2.0f * s);
}

static inline void mine_patrol_box(const MineMachines *m, int i, float box[4]) {
    const MineMachineInfo *shape = &mine_machine_info[MINE_GM23];
    int facing, moving;
    const float y = mine_patrol_y(m, i, &facing, &moving), z = mine_patrol_info[i].z + shape->mesh_z;
    box[0] = y - shape->half_y;
    box[1] = z + shape->bottom;
    box[2] = y + shape->half_y;
    box[3] = z + shape->top;
}

static inline void mine_machines_reset(MineMachines *m) {
    for (int k = 0; k < MINE_MACHINES; k++) {
        m->state[k] = MINE_WAIT;
        m->t[k] = m->anim[k] = 0.0f;
    }
    m->crash = 0;
    m->patrols_on = 0;
    m->patrol_t = 0.0f;
    m->approach = MINE_QUAKE_WAIT;
    m->approach_t = m->approach_weight = m->rumble_wait = 0.0f;
    m->rumble = RUMBLE_NONE;
    m->last_stop = 0;
    m->last_stop_t = 0.0f;
    m->broken_roll = 0.0f;
}

static inline void mine_machines_init(MineMachines *m) {
    memset(m, 0, sizeof(*m));
    for (int i = 0; i < MINE_MACHINES + MINE_PATROLS + 1; i++) m->spark[i] = -1;
    mine_machines_reset(m);
}

static inline void mine_machines_load_checkpoint(MineMachines *m, const Level *level, const Player *p) {
    if (p->checkpoint_volume < 0 || (unsigned)p->checkpoint_volume >= level->volume_count) return;
    const LevelVolume *volume = &level->volumes[p->checkpoint_volume];
    /* StageInit fires Gm23_Move at RestartID 2 (MN9RestartTrigger_4); the level export stores its box, not its ID. */
    if (volume->type == VOLUME_CHECKPOINT &&
        fabsf((volume->box[0] + volume->box[2]) * 0.5f - MINE_PATROL_CHECKPOINT_Y) < 1.0f &&
        fabsf((volume->box[1] + volume->box[3]) * 0.5f - 10129.864f) < 1.0f) {
        m->patrols_on = 1;
        m->patrol_t = 0.0f;
    }
}

static inline void mine_machines_checkpoint(MineMachines *m, const Player *p) {
    /* Crates respawn, so replay the solo chase from its upstream checkpoint. Battalion's script owns its gate. */
    if (m->help || p->checkpoint[0] >= mine_machine_info[MINE_GM23].trigger[1] +
                                      mine_machine_info[MINE_GM23].radius ||
        !player_has_event(p, PEV_RESPAWN)) return;
    m->state[MINE_GM23] = MINE_WAIT;
    m->t[MINE_GM23] = m->anim[MINE_GM23] = 0.0f;
    m->crash = 0;
}

/* Bs05_Gm23_Break's Gm23_Break (InterpData_8 on Last_Gm23_Dummy, relative to its first key): knocked back and down,
   rolled up and back. */
static inline void mine_last_knock(const MineMachines *m, float off[2], float *roll) {
    off[0] = off[1] = *roll = 0.0f;
    if (!m->last_stop) return;
    const float t = fminf(m->last_stop_t, .3f);
    if (t < .15f) {
        const float u = t / .15f;
        off[0] = -48.051f * u, off[1] = 15.997f * u, *roll = 11.25f * u;
    } else {
        const float u = (t - .15f) / .15f;
        off[0] = -48.051f - .023f * u, off[1] = 15.997f - 47.998f * u, *roll = 11.25f * (1.0f - u);
    }
}

static inline float mine_machine_y(const MineMachines *m, int k) {
    const MineMachineInfo *info = &mine_machine_info[k];
    float off[2], roll;
    mine_last_knock(m, off, &roll);
    return info->start[1] + info->travel * fminf(m->t[k] / info->length, 1.0f) + (k == MINE_GM23 ? off[0] : 0.0f);
}

/* The last drill's pawn location (Last_Gm23_Break_Pos). */
static inline void mine_machines_last_location(const MineMachines *m, float out[3]) {
    float off[2], roll;
    mine_last_knock(m, off, &roll);
    out[0] = mine_machine_info[MINE_GM23].start[0];
    out[1] = mine_machine_y(m, MINE_GM23);
    out[2] = mine_machine_info[MINE_GM23].start[2] + off[1];
}

/* SubSeq_Bs05MainGunShot_0 hits the moving last drill: Gm23_Move stops, Gm23_Break plays, then MoveDirection /
   AnimSpeedRate 0 and HitAttack None (it burns, harmless). */
static inline void mine_machines_stop_last(MineMachines *m) {
    if (m->state[MINE_GM23] != MINE_MOVE) return;
    m->state[MINE_GM23] = MINE_DONE;
    m->last_stop = 1;
    m->last_stop_t = 0.0f;
}

static inline int mine_machine_present(const MineMachines *m, int k) {
    return !(m->state[k] == MINE_DONE && mine_machine_info[k].hide_when_done);
}

/* Contact box (y0, z0, y1, z1) of a present machine. */
static inline void mine_machine_box(const MineMachines *m, int k, float box[4]) {
    const MineMachineInfo *info = &mine_machine_info[k];
    float off[2], roll;
    mine_last_knock(m, off, &roll);
    const float y = mine_machine_y(m, k), z = info->start[2] + info->mesh_z + (k == MINE_GM23 ? off[1] : 0.0f);
    box[0] = y - info->half_y;
    box[1] = z + info->bottom;
    box[2] = y + info->half_y;
    box[3] = z + info->top;
}

static inline int mine_boxes_overlap(const float a[4], const float b[4]) {
    return a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3];
}

#define MINE_MACHINE_DAMAGE 4  /* port choice: the drills' HAP_Kill hurts instead, throwing Beck ahead */

/* MN9Gm23Pawn.PlDistanceCameraShake (Gm25 inherits it): every CameraCheckDelay .1 a machine within CameraRadius 960
   of Beck restarts its MN9CameraShake (CameraDuration .15, LocOscillation Y / Z Amplitude 10, Frequency 10 rad/s,
   a random initial offset each Play), blending in over .1 and out over .2 (CameraShake defaults). The restarts are
   modelled as a new random offset every check, blended towards. The port uses smaller offsets so the machines
   don't overwhelm the separate ladder quake. The finished last Gm23 no longer shakes. */
#define MINE_SHAKE_RADIUS 960.0f
#define MINE_SHAKE_CHECK .1f
#define MINE_SHAKE_AMPLITUDE 6.0f
static inline float mine_shake_rand(MineMachines *m) {
    m->shake_rng = m->shake_rng * 1103515245u + 12345u;
    return (float)((m->shake_rng >> 8) & 0xffffu) / 65536.0f;
}

static inline int mine_machines_near(const MineMachines *m, const Player *p) {
    for (int k = 0; k < MINE_MACHINES; k++) {
        const MineMachineInfo *info = &mine_machine_info[k];
        if (!mine_machine_present(m, k) || m->state[k] == MINE_DONE) continue;
        const float dx = info->start[0], dy = mine_machine_y(m, k) - p->y, dz = info->start[2] - (p->z + 64.0f);
        if (dx * dx + dy * dy + dz * dz <= MINE_SHAKE_RADIUS * MINE_SHAKE_RADIUS) return 1;
    }
    for (int i = 0; m->patrols_on && i < MINE_PATROLS; i++) {
        int facing, moving;
        if (!mine_patrol_present(m, i)) continue;
        const float dy = mine_patrol_y(m, i, &facing, &moving) - p->y,
                    dz = mine_patrol_info[i].z - (p->z + 64.0f);
        if (dy * dy + dz * dz <= MINE_SHAKE_RADIUS * MINE_SHAKE_RADIUS) return 1;
    }
    return 0;
}

static inline void mine_machines_shake_update(MineMachines *m, const Player *p, float dt) {
    const int near = p->dead_time <= 0.0f && mine_machines_near(m, p);
    m->shake = near ? fminf(1.0f, m->shake + dt / .1f) : fmaxf(0.0f, m->shake - dt / .2f);
    if ((m->shake_check -= dt) > 0.0f) return;
    m->shake_check = MINE_SHAKE_CHECK;
    for (int axis = 0; axis < 2; axis++) {
        m->shake_from[axis] = m->shake_to[axis];
        m->shake_to[axis] = MINE_SHAKE_AMPLITUDE * sinf(6.2831853f * mine_shake_rand(m));
    }
}

/* The brief Shake0 pulses are retriggered while the volume is occupied. Keep the angular oscillation
   continuous between refreshes, separately from the machines' position shake. */
static inline void mine_approach_update(MineMachines *m, const Player *p, float dt) {
    float box[4];
    player_box(p, box);
    const int live = p->character == PLAYER_BECK && p->dead_time <= 0.0f && !p->hidden;
    if (m->approach == MINE_QUAKE_WAIT && live && p->checkpoint[0] < mine_approach_volume[0] &&
        mine_boxes_overlap(box, mine_approach_trigger))
        m->approach = MINE_QUAKE_ARMED;
    const int inside = live && m->approach == MINE_QUAKE_ARMED && mine_boxes_overlap(box, mine_approach_volume);
    if (inside && m->approach_weight == 0.0f) game_rumble_offer(&m->rumble, RUMBLE_LIGHT);
    m->approach_weight = inside ? fminf(1, m->approach_weight + dt / .1f)
                                : fmaxf(0, m->approach_weight - dt / .2f);
    if (m->approach_weight > 0) m->approach_t += dt;
    else m->approach_t = 0;
}

static inline void mine_machines_camera(const MineMachines *m, Camera *cam) {
    const float u = 1.0f - fmaxf(0.0f, m->shake_check) / MINE_SHAKE_CHECK;
    cam->pos[1] += m->shake * (m->shake_from[0] + (m->shake_to[0] - m->shake_from[0]) * u);
    cam->pos[2] += m->shake * (m->shake_from[1] + (m->shake_to[1] - m->shake_from[1]) * u);
    const float t = m->approach_t, a = m->approach_weight * (0.4f * 6.283185307f / 65536.0f);
    cam->pitch += a * 150 * sinf(40 * t);
    cam->yaw += a * 75 * sinf(30 * t);
    cam->roll += a * 150 * sinf(60 * t);
}

static inline void mine_machines_update(MineMachines *m, Player *p, Crates *crates, CollisionGrid *grid,
                                        OilPlatform *footholds, float dt) {
    float pbox[4];
    player_box(p, pbox);
    m->player_y = p->y;
    m->player_z = p->z;
    m->rumble = RUMBLE_NONE;
    m->rumble_wait = fmaxf(0, m->rumble_wait - dt);
    if (m->last_stop) m->last_stop_t += dt;
    for (int k = 0; k < MINE_MACHINES; k++) {
        const MineMachineInfo *info = &mine_machine_info[k];
        if (m->state[k] == MINE_WAIT && p->dead_time <= 0.0f && !p->hidden) {
            const float trig[4] = {info->trigger[1] - info->radius, info->trigger[2] - info->half_height,
                                   info->trigger[1] + info->radius, info->trigger[2] + info->half_height};
            if (mine_boxes_overlap(pbox, trig)) {
                m->state[k] = MINE_MOVE;
                /* Gm25_Move: the paused Gm01 footholds start with it */
                if (k == MINE_GM25 && footholds)
                    for (unsigned i = 0; i < footholds->foothold_count; i++) footholds->footholds[i].paused = 0;
            }
        }
        if (m->state[k] == MINE_MOVE) {
            m->t[k] += dt;
            m->anim[k] += dt * info->anim_rate;
            if (m->t[k] >= info->length) {
                m->t[k] = info->length;
                m->state[k] = MINE_DONE;
                if (k == MINE_GM23) m->crash = 1;
            }
        }
        if (!mine_machine_present(m, k)) continue;
        float box[4];
        mine_machine_box(m, k, box);
        if (crates && m->state[k] == MINE_MOVE)
            for (int i = 0; i < crates->count; i++) {
                const Crate *c = &crates->c[i];
                if (!c->alive || c->held || fabsf(c->x - info->start[0]) > 300.0f) continue;
                const CrateKind *kind = &crates->kinds[c->kind];
                if (kind->flags & CRATE_BEDROCK) continue;  /* only Battalion's Bs05 breaks these */
                float cbox[4];
                crate_collision_box(c, kind, cbox);
                if (mine_boxes_overlap(box, cbox)) crates_break(crates, grid, i);
            }
        /* port: a hit throwing Beck ahead instead of HAP_Kill; caught against a wall it still wears him down */
        if (p->dead_time <= 0.0f && !p->demo && !p->hidden && !(k == MINE_GM23 && m->last_stop) &&
            mine_boxes_overlap(box, pbox))
            player_hurt(p, MINE_MACHINE_DAMAGE, box[0]);
    }
    if (!m->patrols_on && p->dead_time <= 0.0f && !p->hidden && mine_boxes_overlap(pbox, mine_patrol_trigger))
        m->patrols_on = 1;
    if (m->patrols_on) m->patrol_t += dt;
    for (int i = 0; i < MINE_PATROLS; i++) {
        int facing, moving;
        float box[4];
        if (!mine_patrol_present(m, i)) continue;
        mine_patrol_y(m, i, &facing, &moving);
        mine_patrol_box(m, i, box);
        if (i == 0 && m->patrols_on && m->approach == MINE_QUAKE_ARMED && mine_boxes_overlap(box, mine_approach_stop))
            m->approach = MINE_QUAKE_DONE;
        if (fabsf(box[0] - p->y) > 4000.0f) continue;
        for (int c = 0; crates && m->patrols_on && c < crates->count; c++) {
            const Crate *crate = &crates->c[c];
            if (!crate->alive || crate->held || fabsf(crate->x) > 300.0f ||
                (crates->kinds[crate->kind].flags & CRATE_BEDROCK)) continue;
            const CrateKind *kind = &crates->kinds[crate->kind];
            const float cbox[4] = {crate->y - kind->half_width, crate->z + kind->bottom, crate->y + kind->half_width,
                                   crate->z + kind->top};
            if (!mine_boxes_overlap(box, cbox)) continue;
            crates_break(crates, grid, c);
            const float dy = crate->y - p->y, dz = crate->z - (p->z + 64.0f);
            if (i == 0 && !crate->alive && (kind->flags & CRATE_ROCK) && m->rumble_wait == 0 &&
                dy * dy + dz * dz <= MINE_SHAKE_RADIUS * MINE_SHAKE_RADIUS) {
                game_rumble_offer(&m->rumble, RUMBLE_THUD);
                m->rumble_wait = .20f;
            }
        }
        /* thrown the way it drills (back from its nose while it holds) */
        if (p->dead_time <= 0.0f && !p->demo && !p->hidden && mine_boxes_overlap(box, pbox))
            player_hurt(p, MINE_MACHINE_DAMAGE, p->y - (float)(moving ? moving : -facing) * 1000.0f);
    }
    mine_machines_shake_update(m, p, dt);
}

/* Model matrix of a patrol drill (0: destroyed). */
static inline int mine_patrol_model(const MineMachines *m, int i, float model[12]) {
    if (i < 0 || i >= MINE_PATROLS || !mine_patrol_present(m, i)) return 0;
    int facing, moving;
    memcpy(model, mine_machine_rows[MINE_GM23], 9 * sizeof(float));
    model[9] = 0.0f;
    model[10] = mine_patrol_y(m, i, &facing, &moving);
    model[11] = mine_patrol_info[i].z + mine_machine_info[MINE_GM23].mesh_z;
    return 1;
}

/* Loop sounds while a machine runs near Beck, and the last drill's crash. */
static inline void mine_machines_effects(MineMachines *m, AudioMixer *mixer) {
    if (!mixer || !mixer->cue_bank) return;
    for (int k = 0; k < MINE_MACHINES; k++) {
        const MineMachineInfo *info = &mine_machine_info[k];
        int near = m->state[k] == MINE_MOVE && fabsf(mine_machine_y(m, k) - m->player_y) < 3000.0f &&
                   fabsf(info->start[2] - m->player_z) < 1500.0f;
        for (int i = 0; k == MINE_GM23 && m->patrols_on && !near && i < MINE_PATROLS; i++) {
            int facing, moving;
            if (!mine_patrol_present(m, i)) continue;
            near = fabsf(mine_patrol_y(m, i, &facing, &moving) - m->player_y) < 3000.0f &&
                   fabsf(mine_patrol_info[i].z - m->player_z) < 1500.0f;
        }
        if (near != m->loop[k]) {
            const int cue = audio_find_cue(mixer->cue_bank, info->loop_cue);
            if (near) audio_play_bank_cue(mixer, cue, 1);
            else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
            m->loop[k] = near;
        }
    }
    if (m->crash) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "gm23_wall_crash"), 1);
    m->crash = 0;
    const int shaking = m->shake > 0.0f || m->approach_weight > 0.0f;  /* both use Amb_Earthquake2_LP */
    if (shaking != m->shake_sound) {
        const int cue = audio_find_cue(mixer->cue_bank, "gm23_shake");
        if (shaking) audio_play_bank_cue(mixer, cue, 1);
        else if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
        m->shake_sound = shaking;
    }
}

/* 14_Gm23 (MN9Gm23Pawn_0, Gm23_InitBreak: no HitAttack, AnimSpeedRate 0), placed tilted: the Gm23 mesh rows turned
   by its Rotation (and Help_0's rattle roll), the component Translation turned with it. */
static const float mine_broken_pos[3] = {6.985f, 23696.115f, 5561.506f};
static const float mine_broken_rot[3] = {-1489.0f, -8111.0f, -1465.0f};  /* pitch, yaw, roll */
static inline void mine_broken_model(const MineMachines *m, float model[12]) {
    const float unit = 3.14159265f / 32768.0f;
    const float P = mine_broken_rot[0] * unit, Y = mine_broken_rot[1] * unit,
                R = mine_broken_rot[2] * unit + m->broken_roll * 0.017453293f;
    const float cp = cosf(P), sp = sinf(P), cy = cosf(Y), sy = sinf(Y), cr = cosf(R), sr = sinf(R);
    const float axes[3][3] = {{cp * cy, cp * sy, sp},
                              {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp},
                              {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
    const float *rows = mine_machine_rows[MINE_GM23];
    for (int i = 0; i < 3; i++)
        for (int a = 0; a < 3; a++)
            model[i * 3 + a] = rows[i * 3] * axes[0][a] + rows[i * 3 + 1] * axes[1][a] + rows[i * 3 + 2] * axes[2][a];
    for (int a = 0; a < 3; a++) model[9 + a] = mine_broken_pos[a] + mine_machine_info[MINE_GM23].mesh_z * axes[2][a];
}

/* Reuse the distant last drill's render slot for the two parked Gm23s. The Mine02 cave drill
   (MN9Gm23Pawn_1, Gm23_InitBreak) is present independently of Battalion's route. */
static inline int mine_machine_pose(const MineMachines *m, int k, const char **clip, float *time, int *loop,
                                    float model[12]) {
    if (k < 0 || k >= MINE_MACHINES || !mine_machine_present(m, k)) return 0;
    const MineMachineInfo *info = &mine_machine_info[k];
    if (k == MINE_GM23 && fabsf(m->player_y - 6400.0f) < 5000.0f) {
        memcpy(model, mine_machine_rows[k], 9 * sizeof(float));
        model[9] = 0.0f;
        model[10] = 6400.0f;
        model[11] = 15668.0f + info->mesh_z;
        *clip = info->clip;
        *time = 0.0f;
        *loop = 0;
        return 1;
    }
    if (k == MINE_GM23 && m->help && fabsf(mine_machine_y(m, k) - m->player_y) > 5000.0f &&
        fabsf(mine_broken_pos[1] - m->player_y) < 5000.0f) {
        mine_broken_model(m, model);
        *clip = info->clip;
        *time = 0.0f;
        *loop = 0;
        return 1;
    }
    float off[2], roll;
    mine_last_knock(m, off, &roll);
    memcpy(model, mine_machine_rows[k], 9 * sizeof(float));
    if (k == MINE_GM23 && roll != 0.0f) {  /* Gm23_Break's roll about the depth axis tips the nose */
        const float c = cosf(roll * 0.017453293f), s = sinf(roll * 0.017453293f);
        for (int i = 0; i < 3; i++) {
            const float y = model[i * 3 + 1], z = model[i * 3 + 2];
            model[i * 3 + 1] = y * c + z * s;
            model[i * 3 + 2] = -y * s + z * c;
        }
    }
    model[9] = info->start[0];
    model[10] = mine_machine_y(m, k);
    model[11] = info->start[2] + info->mesh_z + (k == MINE_GM23 ? off[1] : 0.0f);
    *clip = info->clip;
    *time = m->anim[k];
    *loop = 1;
    return 1;
}

/* MN9Gm23Pawn.PostBeginPlay attaches the auto-activating KillEffect to the mesh's Root socket. Matched against the
   original: centred on the pawn, its X along mesh Y, Y along mesh -X. Kept alive for the machines near Beck;
   model = the machine's mesh matrix (NULL: gone). */
#define MINE_SPARK_RANGE_Y 3000.0f
#define MINE_SPARK_RANGE_Z 1500.0f
static inline void mine_spark_set(MineMachines *m, EffectWorld *world, int slot, int kind, const float *model) {
    int *h = &m->spark[slot];
    const float lift = -mine_machine_info[kind].mesh_z;
    const float pos[3] = {model ? model[9] + lift * model[6] : 0, model ? model[10] + lift * model[7] : 0,
                          model ? model[11] + lift * model[8] : 0};
    const int want = model && m->spark_system[kind] >= 0 && fabsf(pos[1] - m->player_y) < MINE_SPARK_RANGE_Y &&
                     fabsf(pos[2] - m->player_z) < MINE_SPARK_RANGE_Z;
    const int alive = *h >= 0 && fx_alive(world, *h);
    if (!want) {
        if (alive) fx_kill(world, *h);
        *h = -1;
        return;
    }
    if (!alive) {
        *h = fx_spawn(world, m->spark_system[kind], pos);
        if (*h < 0) return;
    }
    const float rows[9] = {model[3], model[4], model[5], -model[0], -model[1], -model[2], model[6], model[7], model[8]};
    fx_move(world, *h, pos);
    fx_set_basis(world, *h, rows);
}

static inline void mine_machines_sparks(MineMachines *m, EffectWorld *world, const float *demo_drill) {
    if (!world) return;
    if (m->spark_lib != world->lib) {
        m->spark_lib = world->lib;
        m->spark_system[MINE_GM25] = effects_find(world->lib, "gm25_kill_area");
        m->spark_system[MINE_GM23] = effects_find(world->lib, "gm23_kill_area");
    }
    for (int k = 0; k < MINE_MACHINES; k++) {
        const char *clip;
        float time, model[12];
        int loop;
        const int posed = mine_machine_pose(m, k, &clip, &time, &loop, model);
        mine_spark_set(m, world, k, k, posed && !(k == MINE_GM23 && loop == 0) ? model : NULL);
    }
    for (int i = 0; i < MINE_PATROLS; i++) {
        float model[12];
        mine_spark_set(m, world, MINE_MACHINES + i, MINE_GM23, mine_patrol_model(m, i, model) ? model : NULL);
    }
    mine_spark_set(m, world, MINE_MACHINES + MINE_PATROLS, MINE_GM23, demo_drill);
}

/* Riprap bursts can fill the shared geometry buffer during 0_Gm23's first inward pass. */
static inline int mine_entrance_fx_reserve(const MineMachines *m) {
    return m->patrols_on && m->patrol_t < mine_patrol_info[0].length && m->spark[MINE_MACHINES] >= 0
        ? m->spark_system[MINE_GM23] + 1 : 0;
}

/* MN9Zk21Rock (crate kinds 5..7: MaxEnemy 1..3): however it breaks (shots, a machine), CreateEnemy lets its Zk21 out
   once. */
#define MINE_ZK21_ROCK_KIND 5
static inline void mine_rock_enemies(MineMachines *m, const Crates *crates, Enemies *enemies, const Player *player) {
    for (int i = 0; i < crates->count && i < CRATE_MAX; i++) {
        const Crate *c = &crates->c[i];
        const uint64_t bit = UINT64_C(1) << (i & 63);
        if (c->alive) {  /* standing again after a respawn: it may let them out again */
            m->rocks_open[i >> 6] &= ~bit;
            continue;
        }
        if (c->kind < MINE_ZK21_ROCK_KIND || c->kind > MINE_ZK21_ROCK_KIND + 2 || (m->rocks_open[i >> 6] & bit)) continue;
        m->rocks_open[i >> 6] |= bit;
        enemies_zk21_rock(enemies, c->y, c->z, c->kind - MINE_ZK21_ROCK_KIND + 1, player);
    }
}

#endif
