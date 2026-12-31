#ifndef MN9_WWB_TACKLE_H
#define MN9_WWB_TACKLE_H
/* Map05_WWB_Persistent00: SubSeq_CheckBs01Help01, Trigger_0, SkeletalMeshActorMAT_2 and InterpData_5/12.
   No PlayerDemo or camera takeover: MS0005 EndPage0 starts FireDash and Delay_11, then the tackle. */
#include "stage_dialogue.h"
#include "story_script.h"
#include "wwb_pyrogen.h"

#define WWBT_DELAY 0.5f
#define WWBT_MESSAGE6 2.5f
#define WWBT_RUN 6.12f
#define WWBT_DOOR_CLOSE 14.87f
#define WWBT_LENGTH 16.49f
#define WWBT_REMOVE (WWBT_LENGTH + 0.5f)
#define WWBT_GROUPS 7
#define WWBT_LAYERS 4
/* The port uses checkpoint coordinates instead of RestartID. MN9RestartTrigger_22 is centered at Y 42785.039,
   radius 150; Beck's radius 34 can touch its near edge. The next restart points are all farther along. */
#define WWBT_RESTART5_Y (42785.039f - 150.0f - 34.0f)
static const float wwbt_trigger[4] = {36054.219f, -3519.513f, 40.0f, 800.0f};
static const float wwbt_actor[3] = {544.0f, 36575.996f, -4016.0f};
static const float wwbt_door[3] = {2834.0f, 43295.898f, -4119.626f};  /* MN9Gm38Pawn_3, background only */
static const float wwbt_break_at[WWBT_GROUPS] = {0.120f, 0.145f, 0.160f, 0.177f, 0.191f, 0.208f, 0.221f};
/* Event0..6 each set bStory on a stack of four Gm17_IceBlockLeft pawns, 96 units apart vertically. */
static const float wwbt_ice[WWBT_GROUPS][2] = {
    {448.0f, 37035.438f}, {640.0f, 37131.438f}, {736.0f, 37227.438f}, {512.0f, 37323.438f},
    {576.0f, 37419.438f}, {448.0f, 37515.438f}, {608.0f, 37611.438f},
};

/* The movement keys are local to the actor's original yaw of 90 degrees. Omit sub-unit key noise. */
static const StoryKey wwbt_pos[] = {
    {0.0f, {0}, {0}, {0}, 2},
    {0.30f, {1263.965f, 0, 0}, {273.067f, 0, 0}, {0}, 0},
    {WWBT_RUN, {1261.570f, 0, 0}, {0}, {0}, 2},
    {7.99f, {2799.941f, -63.999f, 0}, {369.222f, -48.818f, 0}, {0}, 1},
    {11.73f, {5135.930f, -1599.999f, 0}, {0}, {0}, 1},
    {13.60f, {6476.406f, -2330.758f, 0}, {0}, {0}, 1},
    {WWBT_LENGTH, {7882.152f, -2316.738f, 0}, {0}, {0}, 2},
};
static const StoryKey wwbt_yaw[] = {
    {WWBT_RUN, {0}, {0}, {0}, 2},
    {7.99f, {-39.375f}, {0}, {0}, 1},
    {11.73f, {-33.75f}, {0}, {0}, 1},
    {13.60f, {-28.125f}, {0}, {0}, 1},
    {WWBT_LENGTH, {0}, {0}, {0}, 2},
};

/* OFF: not available in this run; DONE: no actor/ice, including a restart at ID 5+. */
enum { WWBT_OFF, WWBT_READY, WWBT_MESSAGE, WWBT_WINDUP, WWBT_PLAY, WWBT_DONE };
typedef struct {
    int state, initialized, tackle_sound;
    float t, idle_t, door_t;
    unsigned broken, breaks;
} WaterWorksTackle;

static inline void wwbt_reset(WaterWorksTackle *s, int enabled) {
    *s = (WaterWorksTackle){.state = enabled ? WWBT_READY : WWBT_OFF};
}

static inline void wwbt_update(WaterWorksTackle *s, StageDialogueRun *dialogue, AudioMixer *mixer,
                              const Player *p, int can_trigger, float door_len, float dt) {
    s->breaks = s->tackle_sound = 0;
    if (s->state == WWBT_OFF) return;
    const int past = p->checkpoint[0] >= WWBT_RESTART5_Y;
    if (player_has_event(p, PEV_RESPAWN)) {
        stage_dialogue_rearm(dialogue, mixer, 5);
        stage_dialogue_rearm(dialogue, mixer, 6);
        wwbt_reset(s, 1);
    }
    if (!s->initialized) {
        s->initialized = 1;
        if (past) s->state = WWBT_DONE;
    }
    if (s->state == WWBT_READY || s->state == WWBT_MESSAGE)
        s->idle_t = fmodf(s->idle_t + dt, 5.0f);  /* InterpData_5 loops until EndPage0 stops it */
    if (s->state == WWBT_READY && can_trigger && !past && p->dead_time <= 0.0f && !p->hidden &&
        fabsf(p->y - wwbt_trigger[0]) <= wwbt_trigger[2] + 34.0f &&
        fabsf(p->z + 64.0f - wwbt_trigger[1]) <= wwbt_trigger[3] + 64.0f) {
        stage_dialogue_trigger(dialogue, 5);
        s->state = WWBT_MESSAGE;
    } else if (s->state == WWBT_MESSAGE) {
        const int ms5 = dialogue->data ? dialogue_index(dialogue->data, 5) : -1;
        /* EndPage0, not EndMessage: MS0005's second page plays while Pyrogen tackles. With old imports or
           skipped/disabled dialogue there is no EndPage0, but the background action still runs. */
        if ((ms5 >= 0 && dialogue->current == ms5 && dialogue->msg.end_page == dialogue->data->messages[ms5].first) ||
            !stage_dialogue_busy(dialogue, 5)) {
            s->state = WWBT_WINDUP;
            s->t = 0;
        }
    } else if (s->state == WWBT_WINDUP) {
        s->t += dt;
        if (s->t >= WWBT_DELAY) {
            s->state = WWBT_PLAY;
            s->t -= WWBT_DELAY;
            s->tackle_sound = 1;
        }
    } else if (s->state == WWBT_PLAY) {
        s->t += dt;
    }
    if (s->state == WWBT_PLAY) {
        for (int k = 0; k < WWBT_GROUPS; k++)
            if (!(s->broken & (1u << k)) && s->t >= wwbt_break_at[k]) s->breaks |= 1u << k;
        s->broken |= s->breaks;
        if (s->t - dt < WWBT_MESSAGE6 && s->t >= WWBT_MESSAGE6)
            stage_dialogue_trigger(dialogue, 6);
        if (s->t >= WWBT_REMOVE) s->state = WWBT_DONE;
    }
    const int door_open = s->state == WWBT_MESSAGE || s->state == WWBT_WINDUP ||
                          (s->state == WWBT_PLAY && s->t < WWBT_DOOR_CLOSE);
    s->door_t = door_open ? fminf(s->door_t + dt, door_len) : fmaxf(s->door_t - dt, 0.0f);
}

static inline int wwbt_pose(const WaterWorksTackle *s, float camera_y, const char **from, float *from_t,
                            int *from_loop, const char **to, float *to_t, int *to_loop, float *blend,
                            float model[12]) {
    if (s->state == WWBT_OFF || s->state == WWBT_DONE) return 0;
    const int play = s->state == WWBT_PLAY;
    const float t = play ? fminf(s->t, WWBT_LENGTH) : 0.0f;
    float offset[3], yaw;
    story_curve(wwbt_pos, sizeof(wwbt_pos) / sizeof(*wwbt_pos), t, 3, offset);
    story_curve(wwbt_yaw, sizeof(wwbt_yaw) / sizeof(*wwbt_yaw), t, 1, &yaw);
    if (fabsf(wwbt_actor[1] + offset[0] - camera_y) > 4000.0f) return 0;
    yaw *= 0.017453293f;
    const float c = cosf(yaw), n = sinf(yaw);
    const float m[12] = {c, n, 0, -n, c, 0, 0, 0, 1,
                         wwbt_actor[0] - offset[1], wwbt_actor[1] + offset[0], wwbt_actor[2] + offset[2]};
    memcpy(model, m, sizeof(m));
    *from_loop = *to_loop = 0;
    *blend = 1.0f;
    if (!play) {
        *from = *to = "Bs01_LariatHerald";
        *from_t = *to_t = s->idle_t;
        *from_loop = *to_loop = 1;
    } else if (t < 0.30f) {
        *from = "Bs01_Tackle";
        *from_t = fmaxf(0.0f, t - 0.15f);
        *to = "Bs01_TackleStart";
        *to_t = t;
        const float u = fminf(t / 0.15f, 1.0f);
        *blend = 1.0f - u * u * (3.0f - 2.0f * u);
    } else if (t < 0.57f) {
        *from = *to = "Bs01_LariatAttackReturnFront";
        *from_t = *to_t = t - 0.30f;
    } else if (t < WWBT_RUN) {
        *from = "Bs01_StayFront";
        *from_t = t - 0.57f;
        *from_loop = 1;
        *to = "Bs01_LariatAttackReturnFront";
        *to_t = t - 0.30f;
        /* The 0.57 key holds SlotB at 0 (CIM_Constant) until the 4.62 key makes it 1. */
        *blend = t >= 4.62f;
    } else {
        *from = *to = "Bs01_Run";
        *from_t = *to_t = t - WWBT_RUN;
        *from_loop = *to_loop = 1;
    }
    return 1;
}

static inline void wwbt_ice_position(int group, int layer, float at[3]) {
    at[0] = wwbt_ice[group][0];
    at[1] = wwbt_ice[group][1];
    at[2] = -4047.769f + 96.0f * layer;
}

static inline int wwbt_ice_model(const WaterWorksTackle *s, int group, int layer, float model[12]) {
    if (s->state == WWBT_OFF || s->state == WWBT_DONE || (s->broken & (1u << group))) return 0;
    /* Gm17_IceBlockLeft.MyStaticMeshComponent yaw is 49152 (-90 degrees). */
    const float basis[9] = {0, -1, 0, 1, 0, 0, 0, 0, 1};
    memcpy(model, basis, sizeof(basis));
    wwbt_ice_position(group, layer, model + 9);
    return 1;
}

enum { WWBT_FIRE_DASH = 11, WWBT_ATTACHMENTS };
typedef struct { int attached[WWBT_ATTACHMENTS]; } WaterWorksTackleFx;

static inline void wwbt_fx_init(WaterWorksTackleFx *f) {
    for (int k = 0; k < WWBT_ATTACHMENTS; k++) f->attached[k] = -1;
}

/* Boot_No_0 and ActorFactory_13 attach to the same pose drawn this frame. */
static inline void wwbt_effects(WaterWorksTackleFx *f, const WaterWorksTackle *s, EffectWorld *w, AudioMixer *mixer,
                                const Character *c, const float (*skin)[12], const float *model) {
    static const char *const sockets[WWBT_ATTACHMENTS] = {
        "F_Head", "F_Spine2", "F_Hip", "F_LShoulder", "F_RShoulder", "F_LArm", "F_RArm",
        "F_LHand", "F_RHand", "F_LLeg", "F_RLeg", "Center",
    };
    static const char *const systems[WWBT_ATTACHMENTS] = {
        "bs01_bodyfire_head", "bs01_bodyfire_chest_demo", "bs01_bodyfire_hip", "bs01_bodyfire_arm",
        "bs01_bodyfire_arm", "bs01_bodyfire_arm", "bs01_bodyfire_arm", "bs01_bodyfire_hand", "bs01_bodyfire_hand",
        "bs01_bodyfire_leg", "bs01_bodyfire_leg", "bs01_firedash",
    };
    for (int k = 0; k < WWBT_ATTACHMENTS; k++) {
        float at[3], basis[9];
        const int on = model && (k != WWBT_FIRE_DASH || s->state == WWBT_WINDUP ||
                                (s->state == WWBT_PLAY && s->t < WWBT_MESSAGE6)) &&
                       character_socket_frame(c, sockets[k], skin, model, at, basis);
        const char *system = k == 1 && effects_find(w->lib, systems[k]) < 0 ? "bs01_bodyfire_chest" : systems[k];
        wwbp_attached(w, &f->attached[k], system, on, at);
        if (on) {
            /* RelativeRotation roll 180 on the spine, head and right shoulder/arm/hand, both legs and left hand. */
            if (k == 0 || k == 1 || k == 4 || k == 6 || (k >= 7 && k <= 10))
                for (int i = 3; i < 9; i++) basis[i] = -basis[i];
            fx_set_basis(w, f->attached[k], basis);
        }
    }
    if (s->tackle_sound) wwbp_cue(mixer, "bs01_tackle", 1);
    if (!s->breaks) return;
    const int ice = effects_find(w->lib, "ice_break");
    for (int k = 0; k < WWBT_GROUPS; k++) {
        if (!(s->breaks & (1u << k))) continue;
        for (int i = 0; i < WWBT_LAYERS; i++) {
            float at[3];
            wwbt_ice_position(k, i, at);
            fx_spawn_impact(w, ice, at);
        }
        /* All four blocks share Gm17_IceBlockSoundUnifyActor; don't stack four identical cues. */
        wwbp_cue(mixer, "ice_break", 1);
    }
}

#endif
