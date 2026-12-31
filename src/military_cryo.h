#ifndef MN9_MILITARY_CRYO_H
#define MN9_MILITARY_CRYO_H
/* Cryosphere (Mighty No. 2) in the Military Base once Water Works is cleared (Map04_MiB_Persistent00 Kismet):
   - MN9SkeletalMeshActorMAT_4 idles (SeqAct_Interp_9, Bs02_Stay) until Trigger_4 opens MS0003 and plays Demo00
     (SeqAct_Interp_5 / InterpData_1, 15 s): she jumps onto the water and hovers along it (WaterBoot: bs02_WaterJet on
     Fire_RIN, WaterEff: bs02_Spray), fires FreezShot_0 / _1 (Bs02_FrozenShotStayDemo00 / 01 at Note_34 / Note_30), each
     followed 0.8 s later by bs02_IceHammer_freeze (Note_33 at DrawScale 4, Note_31 at 5) and 0.5 s after that the ice
     blocks Ice_0..2 / Ice_3..7 appear; at the end she is destroyed.
   - MN9SkeletalMeshActorMAT_0 waits on the background walkway until Trigger_0 opens MS0006: ActorFactory_5
     (Bs02_Freezing at Note_6), then SeqAct_Interp_7 (InterpData_6): a 2 s run, the shot; its Shell event + Delay_10
     (0.5 s) sets bStory on Zk22 _0, _4, _2, _12 0.1 s apart (StateFreezeStory: eff_freeze_Full); after that she waves
     (SeqAct_Interp_4, Bs02_ShakeHand looping with MN9_bs2_Land_Cue at 0.63 / 1.61 s).
   Without Water Works both Cryos and the ice are destroyed. Matinee moves are IMF_RelativeToInitial (offsets from the
   first key in the actor's frame); the AnimTree's SlotA / SlotB are blended by their weight tracks. */
#include <math.h>
#include <string.h>
#include "audio.h"
#include "enemy.h"
#include "particles.h"
#include "player.h"

typedef struct {
    float t, pos[3], yaw;  /* InterpTrackMove PosTrack / EulerTrack.Z (degrees), CIM_CurveAuto */
} CryoKey;

typedef struct {
    float start;
    const char *clip;
    float rate;
    int loop;
} CryoAnim;

typedef struct {
    float t, w;
    int constant;  /* CIM_Constant: holds until the next key */
} CryoWeight;

typedef struct {
    const CryoKey *keys;
    int key_count;
    const CryoAnim *a, *b;  /* SlotA / SlotB */
    int a_count, b_count;
    const CryoWeight *wa, *wb;
    int wa_count, wb_count;
    float length;
} CryoScene;

static const CryoKey cryo_demo_keys[9] = {
    {0.0f, {-0.0f, 102.5f, 0.0f}, 0.0f},        {0.5f, {155.6f, 249.7f, 455.9f}, 0.0f},
    {1.09f, {410.4f, 447.4f, 252.7f}, 0.0f},    {1.52f, {607.2f, 579.9f, 261.3f}, -22.5f},
    {2.5f, {1025.0f, 351.4f, 297.5f}, 10.8f},   {3.45f, {1546.6f, -8.2f, 358.3f}, -16.9f},
    {4.5f, {2110.1f, 91.1f, 364.9f}, -33.6f},   {6.52f, {2885.0f, 626.9f, 360.0f}, 0.0f},
    {10.02f, {4329.0f, 613.1f, 356.5f}, 0.0f}};
static const CryoAnim cryo_demo_a[4] = {{0.0f, "Bs02_JumpStart", 1, 0}, {0.12f, "Bs02_JumpUp", 1, 0},
                                        {0.5f, "Bs02_JumpTop", 1, 0}, {0.7f, "Bs02_JumpDown", 1, 0}};
static const CryoAnim cryo_demo_b[7] = {
    {1.09f, "Bs02_WaterHover", 1, 1},  {2.007f, "Bs02_WaterHoverShotHeraldStart", 1, 0},
    {2.19f, "Bs02_WaterHoverShotHerald", 1, 1}, {2.5f, "Bs02_WaterHoverShot", 1, 0},
    {2.68f, "Bs02_WaterHoverShotHerald", 1, 1}, {4.5f, "Bs02_WaterHoverShot", 1, 0},
    {4.69f, "Bs02_WaterHoverShotHerald", 1, 1}};
static const CryoWeight cryo_demo_wa[2] = {{0.7f, 1, 0}, {1.03f, 0, 0}};
static const CryoWeight cryo_demo_wb[2] = {{0.7f, 0, 0}, {1.03f, 1, 0}};
static const CryoScene cryo_demo = {cryo_demo_keys, 9, cryo_demo_a, cryo_demo_b, 4, 7,
                                    cryo_demo_wa, cryo_demo_wb, 2, 2, 15.0f};

static const CryoKey cryo_story_keys[2] = {{0.0f, {0, 0, 0}, 0}, {2.0f, {1035.9f, 0, 0}, 0}};  /* CIM_Linear */
static const CryoAnim cryo_story_a[3] = {{0.0f, "Bs02_Run", 1.5f, 1}, {2.0f, "Bs02_ShotHerald", 1, 0},
                                         {2.5f, "Bs02_Shot", 1, 1}};
static const CryoAnim cryo_story_b[2] = {{1.5f, "Bs02_Stay", 1, 1}, {5.0f, "Bs02_Stay", 1, 1}};
static const CryoWeight cryo_story_wa[5] = {{2.0f, 1, 0}, {2.2f, 0, 1}, {2.5f, 1, 1}, {5.0f, 1, 0}, {5.5f, 0, 0}};
static const CryoWeight cryo_story_wb[6] = {{0.0f, 0, 0}, {2.0f, 0, 0}, {2.2f, 1, 1},
                                            {2.5f, 0, 1}, {5.0f, 0, 0}, {5.5f, 1, 0}};
static const CryoScene cryo_story = {cryo_story_keys, 2, cryo_story_a, cryo_story_b, 3, 2,
                                     cryo_story_wa, cryo_story_wb, 5, 6, 6.009364f};

/* MN9SkeletalMeshActorMAT _4 / _0: Location, both Rotation yaw 16384 (+Y), OriginZ -54. */
static const float cryo_actor_pos[2][3] = {{1024.597f, 29694.484f, 55.467f}, {2272.0f, 51687.777f, 1066.787f}};
#define CRYO_ORIGIN_Z -54.0f
#define CRYO_WAVE_LENGTH 1.8207946f  /* InterpData_4 */
/* Trigger cylinders (y, z, radius, half height): Trigger_4 (MS0003), Trigger_0 (MS0006). */
static const float cryo_trigger_demo[4] = {29408.016f, 323.180f, 128.0f, 192.0f};
static const float cryo_trigger_story[4] = {52094.594f, 1209.195f, 128.0f, 192.0f};
/* FreezShot_0 / _1: shell spawn (Note_34 / Note_30), ice hammer (Note_33 / Note_31, DrawScale 4 / 5). */
static const float cryo_shot_from[2][3] = {{756.297f, 30819.811f, 340.703f}, {1071.465f, 31898.211f, 393.384f}};
static const float cryo_shot_to[2][3] = {{678.951f, 31600.492f, 138.983f}, {1127.382f, 32688.727f, 142.424f}};
static const float cryo_shot_scale[2] = {4.0f, 5.0f};
static const float cryo_freezing_pos[3] = {2269.284f, 52824.770f, 1068.058f};  /* Note_6 */
#define CRYO_SHOT_TIME 0.8f   /* Delay_7 / Delay_5 */
#define CRYO_ICE_DELAY 0.5f   /* Delay_11 / Delay_8 */
#define CRYO_FREEZE_DELAY 0.5f /* Delay_10 after the Shell event */
#define CRYO_FREEZE_STEP 0.1f  /* Delay_3 / _4 / _15 */
/* The Zk22 frozen in order (MN9Zk22Pawn _0, _4, _2, _12), by placement Y. */
static const float cryo_story_zk22_y[4] = {53051.035f, 53251.359f, 53468.465f, 53646.387f};

enum {
    CRYO_EV_WATER_BOOT = 1, CRYO_EV_WATER_EFF = 2, CRYO_EV_SHOT0 = 4, CRYO_EV_SHOT1 = 8, CRYO_EV_HAMMER0 = 16,
    CRYO_EV_HAMMER1 = 32, CRYO_EV_DEMO_END = 64, CRYO_EV_STORY = 128, CRYO_EV_LAND = 256, CRYO_EV_FREEZE = 512
};

typedef struct {
    int enabled;          /* Water Works cleared */
    int demo, story;      /* 0 waiting, 1 playing, 2 done (demo: gone; story: waving) */
    float demo_t, story_t, idle_t, wave_t;
    int ice;              /* bit 0: Ice_0..2 shown, bit 1: Ice_3..7 */
    int frozen;           /* Zk22 frozen so far (0..4) */
    unsigned events;      /* CRYO_EV_* this update */
    int freeze_enemy[4];  /* enemy index of each CRYO_EV_FREEZE this update, -1 none */
    float fire[3];        /* the drawn Cryo's Fire_RIN socket (set by the renderer) */
    int fire_valid;
} MilitaryCryo;

static inline void military_cryo_reset(MilitaryCryo *c, int waterworks) {
    memset(c, 0, sizeof(*c));
    c->enabled = waterworks;
    for (int k = 0; k < 4; k++) c->freeze_enemy[k] = -1;
}

/* Hermite with CIM_CurveAuto tangents (central differences, flat at the ends). */
static inline void cryo_curve(const CryoKey *keys, int n, float t, float out[4]) {
    if (t <= keys[0].t || n == 1) {
        for (int c = 0; c < 3; c++) out[c] = keys[0].pos[c];
        out[3] = keys[0].yaw;
        return;
    }
    if (t >= keys[n - 1].t) {
        for (int c = 0; c < 3; c++) out[c] = keys[n - 1].pos[c];
        out[3] = keys[n - 1].yaw;
        return;
    }
    int i = 0;
    while (i + 1 < n - 1 && t >= keys[i + 1].t) i++;
    const CryoKey *k0 = &keys[i], *k1 = &keys[i + 1];
    const float dt = k1->t - k0->t, u = (t - k0->t) / dt;
    const float h00 = 2 * u * u * u - 3 * u * u + 1, h10 = u * u * u - 2 * u * u + u;
    const float h01 = -2 * u * u * u + 3 * u * u, h11 = u * u * u - u * u;
    for (int c = 0; c < 4; c++) {
        const float p0 = c < 3 ? k0->pos[c] : k0->yaw, p1 = c < 3 ? k1->pos[c] : k1->yaw;
        float m0 = 0.0f, m1 = 0.0f;
        if (n > 2 && i > 0) {
            const CryoKey *a = &keys[i - 1];
            m0 = (p1 - (c < 3 ? a->pos[c] : a->yaw)) / (k1->t - a->t);
        }
        if (n > 2 && i + 2 < n) {
            const CryoKey *b = &keys[i + 2];
            m1 = ((c < 3 ? b->pos[c] : b->yaw) - p0) / (b->t - k0->t);
        }
        if (n == 2) m0 = m1 = (p1 - p0) / dt;  /* InterpData_6: CIM_Linear */
        out[c] = h00 * p0 + h10 * dt * m0 + h01 * p1 + h11 * dt * m1;
    }
}

/* A slot's weight track: CIM_CurveAutoClamped eases between keys, CIM_Constant holds. */
static inline float cryo_weight(const CryoWeight *w, int n, float t) {
    if (t <= w[0].t) return w[0].w;
    for (int i = 0; i + 1 < n; i++) {
        if (t >= w[i + 1].t) continue;
        if (w[i].constant) return w[i].w;
        const float u = (t - w[i].t) / (w[i + 1].t - w[i].t);
        return w[i].w + (w[i + 1].w - w[i].w) * u * u * (3 - 2 * u);
    }
    return w[n - 1].w;
}

/* The slot's current clip at time t (before its first key: that key's clip at its start). */
static inline const CryoAnim *cryo_slot(const CryoAnim *a, int n, float t, float *time) {
    int i = 0;
    while (i + 1 < n && t >= a[i + 1].start) i++;
    *time = fmaxf(t - a[i].start, 0.0f) * a[i].rate;
    return &a[i];
}

static inline int cryo_touching(const float g[4], const Player *p) {
    return fabsf(p->y - g[0]) < g[2] + 34.0f && fabsf(p->z + 64.0f - g[1]) < g[3] + 64.0f;
}

static inline int cryo_crossed(float before, float now, float t) { return before < t && now >= t; }

/* The same on a looping clock that may have wrapped from before to now. */
static inline int cryo_crossed_loop(float before, float now, float t) {
    return now >= before ? cryo_crossed(before, now, t) : before < t || now >= t;
}

static inline void military_cryo_update(MilitaryCryo *c, const Player *p, Enemies *enemies, float dt) {
    c->events = 0;
    for (int k = 0; k < 4; k++) c->freeze_enemy[k] = -1;
    if (!c->enabled) return;
    c->idle_t += dt;
    if (p->dead_time <= 0.0f && !p->hidden) {
        if (c->demo == 0 && cryo_touching(cryo_trigger_demo, p)) c->demo = 1, c->demo_t = 0.0f;
        if (c->story == 0 && cryo_touching(cryo_trigger_story, p)) {
            c->story = 1, c->story_t = 0.0f;
            c->events |= CRYO_EV_STORY;
        }
    }
    if (c->demo == 1) {
        const float a = c->demo_t, b = c->demo_t += dt;
        if (cryo_crossed(a, b, 1.09f)) c->events |= CRYO_EV_WATER_BOOT;
        if (cryo_crossed(a, b, 1.29f)) c->events |= CRYO_EV_WATER_EFF;
        if (cryo_crossed(a, b, 2.5f)) c->events |= CRYO_EV_SHOT0;
        if (cryo_crossed(a, b, 4.5f)) c->events |= CRYO_EV_SHOT1;
        if (cryo_crossed(a, b, 2.5f + CRYO_SHOT_TIME)) c->events |= CRYO_EV_HAMMER0;
        if (cryo_crossed(a, b, 4.5f + CRYO_SHOT_TIME)) c->events |= CRYO_EV_HAMMER1;
        if (cryo_crossed(a, b, 2.5f + CRYO_SHOT_TIME + CRYO_ICE_DELAY)) c->ice |= 1;
        if (cryo_crossed(a, b, 4.5f + CRYO_SHOT_TIME + CRYO_ICE_DELAY)) c->ice |= 2;
        if (b >= cryo_demo.length) {
            c->demo = 2;
            c->ice = 3;
            c->events |= CRYO_EV_DEMO_END;
        }
    }
    if (c->story == 1) {
        const float a = c->story_t, b = c->story_t += dt;
        for (int k = c->frozen; k < 4; k++)
            if (cryo_crossed(a, b, 3.0f + CRYO_FREEZE_DELAY + CRYO_FREEZE_STEP * (float)k)) c->frozen = k + 1;
        if (b >= cryo_story.length) c->story = 2, c->wave_t = 0.0f;
    } else if (c->story == 2) {
        const float a = c->wave_t, b = c->wave_t = fmodf(c->wave_t + dt, CRYO_WAVE_LENGTH);
        if (cryo_crossed_loop(a, b, 0.63f) || cryo_crossed_loop(a, b, 1.61f)) c->events |= CRYO_EV_LAND;
    }
    /* StateFreezeStory (kept through restarts: the Kismet does not undo bStory): the cannons stop shooting. */
    int frozen = 0;
    for (int i = 0; enemies && i < enemies->count && frozen < 4; i++) {
        Enemy *e = &enemies->e[i];
        if (!e->story || e->type != ENEMY_ZK22) continue;
        for (int k = 0; k < c->frozen; k++)
            if (fabsf(e->spawn_y - cryo_story_zk22_y[k]) < 1.0f && (e->story == 1 || e->story == 3)) {
                e->story = 2;
                e->state = EST_IDLE;
                c->events |= CRYO_EV_FREEZE;
                c->freeze_enemy[frozen++] = i;
            }
    }
}

/* Whether actor k (0: MAT_4, 1: MAT_0) is present, and its world location / yaw (degrees, from +X). */
static inline int military_cryo_actor(const MilitaryCryo *c, int k, float pos[3], float *yaw) {
    if (!c->enabled || (k == 0 && c->demo == 2)) return 0;
    float off[4] = {0, 0, 0, 0};
    if (k == 0 && c->demo == 1) {
        float first[4];
        cryo_curve(cryo_demo.keys, cryo_demo.key_count, 0.0f, first);
        cryo_curve(cryo_demo.keys, cryo_demo.key_count, c->demo_t, off);
        for (int i = 0; i < 4; i++) off[i] -= first[i];
    } else if (k == 1 && c->story >= 1) {
        cryo_curve(cryo_story.keys, cryo_story.key_count, c->story == 1 ? c->story_t : cryo_story.length, off);
    }
    /* Rotation yaw 16384: local X -> world +Y, local Y -> world -X. */
    pos[0] = cryo_actor_pos[k][0] - off[1];
    pos[1] = cryo_actor_pos[k][1] + off[0];
    pos[2] = cryo_actor_pos[k][2] + off[2];
    *yaw = 90.0f + off[3];
    return 1;
}

/* The Cryo to draw nearest the camera: pose clips (from = SlotA, to = SlotB, blend = SlotB's share) and the model
   matrix (RotOrigin yaw -16384: model yaw = actor yaw - 90, OriginZ). Returns 0 when none is near. */
static inline int military_cryo_pose(const MilitaryCryo *c, float camera_y, const char **from, float *from_t,
                                     int *from_loop, const char **to, float *to_t, int *to_loop, float *blend,
                                     float model[12]) {
    for (int k = 0; k < 2; k++) {
        float pos[3], yaw;
        if (!military_cryo_actor(c, k, pos, &yaw) || fabsf(pos[1] - camera_y) > 4000.0f) continue;
        const CryoScene *scene = k == 0 ? &cryo_demo : &cryo_story;
        const int playing = k == 0 ? c->demo == 1 : c->story == 1;
        const float t = k == 0 ? c->demo_t : c->story_t;
        if (playing) {
            const CryoAnim *a = cryo_slot(scene->a, scene->a_count, t, from_t);
            const CryoAnim *b = cryo_slot(scene->b, scene->b_count, t, to_t);
            const float wa = cryo_weight(scene->wa, scene->wa_count, t), wb = cryo_weight(scene->wb, scene->wb_count, t);
            *from = a->clip, *from_loop = a->loop, *to = b->clip, *to_loop = b->loop;
            *blend = wa + wb > 1e-4f ? wb / (wa + wb) : 1.0f;
            if (wa + wb <= 1e-4f) *to = "Bs02_Stay", *to_t = c->idle_t, *to_loop = 1;
        } else {
            const int waving = k == 1 && c->story == 2;
            *from = *to = waving ? "Bs02_ShakeHand" : "Bs02_Stay";
            *from_t = *to_t = waving ? c->wave_t : c->idle_t;
            *from_loop = *to_loop = 1;
            *blend = 1.0f;
        }
        const float r = (yaw - 90.0f) * 0.017453293f, cs = cosf(r), sn = sinf(r);
        const float m[12] = {cs, sn, 0, -sn, cs, 0, 0, 0, 1, pos[0], pos[1], pos[2] + CRYO_ORIGIN_Z};
        memcpy(model, m, sizeof(m));
        return 1;
    }
    return 0;
}

/* Particles and sounds of the Kismet's ActorFactories and InterpTrackSounds. */
enum { CRYO_FX_JET, CRYO_FX_SPRAY, CRYO_FX_SHELL, CRYO_FX_HAMMER, CRYO_FX_FREEZING, CRYO_FX_ICE, CRYO_FX_COUNT };

typedef struct {
    int sys[CRYO_FX_COUNT];
    int jet, spray, shell[2], freezing;
    int water;  /* bs02_water loop playing */
} CryoFx;

static inline void cryo_fx_init(CryoFx *f, const EffectLibrary *lib) {
    static const char *const names[CRYO_FX_COUNT] = {"bs02_waterjet", "bs02_spray", "bs02_shell",
                                                     "bs02_icehammer", "bs02_freezing", "enemy_freeze_full"};
    for (int k = 0; k < CRYO_FX_COUNT; k++) f->sys[k] = lib ? effects_find(lib, names[k]) : -1;
    f->jet = f->spray = f->shell[0] = f->shell[1] = f->freezing = -1;
    f->water = 0;
}

static inline void cryo_sound(AudioMixer *m, const char *name) {
    if (m && m->cue_bank) audio_play_bank_cue(m, audio_find_cue(m->cue_bank, name), 1.0f);
}

static inline void military_cryo_effects(CryoFx *f, const MilitaryCryo *c, EffectWorld *w, AudioMixer *m,
                                         const Player *p, const Enemies *enemies) {
    const unsigned ev = c->events;
    const float spray[3] = {c->fire[0], c->fire[1], c->fire[2] - 250.0f};
    if (ev & CRYO_EV_WATER_BOOT) {
        f->jet = fx_spawn(w, f->sys[CRYO_FX_JET], c->fire);
        fx_set_rotation(w, f->jet, -1.5707963f, 1.5707963f);  /* SetLocation RotationValue (-16384, 0, 0) */
        cryo_sound(m, "bs02_water");
        f->water = 1;
    }
    if (ev & CRYO_EV_WATER_EFF) f->spray = fx_spawn(w, f->sys[CRYO_FX_SPRAY], spray);
    if (c->demo == 1 && c->fire_valid) {
        fx_move(w, f->jet, c->fire);
        fx_move(w, f->spray, spray);
    }
    for (int k = 0; k < 2; k++) {
        if (ev & (k ? CRYO_EV_SHOT1 : CRYO_EV_SHOT0)) {
            f->shell[k] = fx_spawn_projectile(w, f->sys[CRYO_FX_SHELL], cryo_shot_from[k]);
            cryo_sound(m, "bs02_shot");
        }
        const float u = (c->demo_t - (k ? 4.5f : 2.5f)) / CRYO_SHOT_TIME;
        if (f->shell[k] >= 0 && u >= 0.0f && u < 1.0f) {
            float at[3];
            for (int i = 0; i < 3; i++) at[i] = cryo_shot_from[k][i] + (cryo_shot_to[k][i] - cryo_shot_from[k][i]) * u;
            fx_move(w, f->shell[k], at);
        }
        if (ev & (k ? CRYO_EV_HAMMER1 : CRYO_EV_HAMMER0)) {
            fx_kill(w, f->shell[k]);  /* Destroy_4 / Destroy_6 */
            f->shell[k] = -1;
            const int hammer = fx_spawn_impact(w, f->sys[CRYO_FX_HAMMER], cryo_shot_to[k]);
            fx_set_scale(w, hammer, cryo_shot_scale[k]);
        }
    }
    if ((ev & CRYO_EV_DEMO_END) || (!c->enabled && f->jet >= 0)) {
        fx_deactivate(w, f->jet);
        fx_deactivate(w, f->spray);
        f->jet = f->spray = -1;
        if (m && m->cue_bank && f->water) {
            const int cue = audio_find_cue(m->cue_bank, "bs02_water");
            if (cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + cue);
        }
        f->water = 0;
    }
    if (ev & CRYO_EV_STORY) f->freezing = fx_spawn(w, f->sys[CRYO_FX_FREEZING], cryo_freezing_pos);
    if ((ev & CRYO_EV_LAND) && fabsf(p->y - cryo_actor_pos[1][1]) < 2500.0f) cryo_sound(m, "bs02_land");
    for (int k = 0; (ev & CRYO_EV_FREEZE) && k < 4 && c->freeze_enemy[k] >= 0; k++) {
        const Enemy *e = &enemies->e[c->freeze_enemy[k]];
        const float at[3] = {enemies->plane_x + e->x, e->y, e->z};
        fx_spawn(w, f->sys[CRYO_FX_ICE], at);
        if (k == 0) cryo_sound(m, "enemy_freeze");
    }
}

#endif
