#ifndef MN9_FACTORY_INTRO_H
#define MN9_FACTORY_INTRO_H

#include "boss_bs06.h"
#include "stage_dialogue.h"
#include "viewer.h"

/* Map14_Factory_Persistent00.Main_Sequence.StartDemo: InterpData_1, InterpData_16 and CameraActor_1. */
enum { FACTORY_INTRO_SCREEN, FACTORY_INTRO_DRONE, FACTORY_INTRO_PROPS };
typedef struct {
    float time, fade_time, fade_length;
    int active, fading, jets[4];
} FactoryIntro;

static inline void factory_intro_reset(FactoryIntro *s, int fresh) {
    *s = (FactoryIntro){.time = -1.0f, .active = fresh, .jets = {-1, -1, -1, -1}};
}

static inline float factory_intro_unit(float t) { return fminf(1.0f, fmaxf(0.0f, t)); }

static inline float factory_intro_ease(float t) {
    t = factory_intro_unit(t);
    return t * t * (3.0f - 2.0f * t);
}

static inline int factory_intro_skip(FactoryIntro *s, StageDialogueRun *dialogue, AudioMixer *mixer) {
    if (!s->active || s->fading) return 0;
    stage_dialogue_close(dialogue, mixer, 0);
    s->fading = 1;
    s->fade_length = 0.3f;
    return 1;
}

static inline void factory_intro_update(FactoryIntro *s, float since_player, StageDialogueRun *dialogue,
                                        AudioMixer *mixer, float dt) {
    if (!s->active) return;
    const float previous_fade = s->fade_time;
    if (!s->fading && since_player >= 0.0f) {
        const float previous = s->time;
        s->time = since_player;
        if (previous < 1.0f && s->time >= 1.0f) stage_dialogue_trigger(dialogue, 0);
        if (s->time >= 8.5f) {
            s->fading = 1;
            s->fade_length = 1.0f;
            s->fade_time = s->time - 8.5f;
        }
    } else if (s->fading) {
        if (s->fade_length == 1.0f) s->time += dt;
        s->fade_time += dt;
    }
    if (!s->fading) return;
    if (previous_fade < s->fade_length && s->fade_time >= s->fade_length) stage_dialogue_close(dialogue, mixer, 0);
    if (s->fade_time >= s->fade_length + 1.1f) s->active = 0;
}

static inline int factory_intro_actors(const FactoryIntro *s) {
    return s->active && (!s->fading || s->fade_time < s->fade_length);
}

static inline float factory_intro_fade(const FactoryIntro *s) {
    if (!s->active || !s->fading) return 0.0f;
    if (s->fade_time < s->fade_length) return s->fade_time / s->fade_length;
    return 1.0f - factory_intro_unit(s->fade_time - s->fade_length - 0.1f);
}

static inline float factory_intro_camera(const FactoryIntro *s, Camera *cam, float sx) {
    if (!s->active) return sx;
    float mix = factory_intro_ease(s->time);
    if (s->fading) mix *= 1.0f - factory_intro_unit((s->fade_time - s->fade_length) / 0.1f);
    const float pos[3] = {-898.0f, 3680.0015f, 880.0f};
    for (int k = 0; k < 3; k++) cam->pos[k] += (pos[k] - cam->pos[k]) * mix;
    cam->yaw += (0.2945243f - cam->yaw) * mix;
    cam->pitch *= 1.0f - mix;
    cam->roll *= 1.0f - mix;
    return sx + (2.41421356f - sx) * mix;
}

static inline void factory_intro_model(float x, float y, float z, float yaw, float scale, float model[12]) {
    const float c = cosf(yaw) * scale, sn = sinf(yaw) * scale;
    const float m[12] = {c, sn, 0, -sn, c, 0, 0, 0, scale, x, y, z};
    memcpy(model, m, sizeof(m));
}

static inline int factory_intro_white(const FactoryIntro *s, const Character *c, AnimLayer *from, AnimLayer *to,
                                      float *blend, float model[12]) {
    if (!factory_intro_actors(s)) return 0;
    const float t = fmaxf(s->time, 0.0f), walk = fmaxf(t - 7.5f, 0.0f);
    const int stay = character_clip(c, "Npc01_Stay"), shake = character_clip(c, "Npc01_ShakeNeck");
    *from = *to = (AnimLayer){stay, t, 1};
    *blend = 1.0f;
    if (t >= 7.5f) {
        *to = (AnimLayer){character_clip(c, "Npc01_Walk"), walk, 1};
        *blend = factory_intro_unit(walk / 0.1f);
    } else if (t >= 1.5f && t < 3.4833f) {
        *to = (AnimLayer){shake, t - 1.5f, 0};
        *blend = factory_intro_unit((t - 1.5f) / 0.1f);
    }
    if (to->clip < 0) *to = *from;
    factory_intro_model(0, fminf(4576.0f, 3976.0f + walk * 300.0f), 710.0f, 0, 1, model);
    return to->clip >= 0;
}

static inline int factory_intro_prop(const FactoryIntro *s, int prop, const Character *c, AnimLayer *layer,
                                     float model[12]) {
    if (!factory_intro_actors(s)) return 0;
    const float t = s->time;
    if (prop == FACTORY_INTRO_SCREEN) {
        if (t >= 4.99f + 1.0f / 3.0f) return 0;
        *layer = t >= 4.99f ? (AnimLayer){character_clip(c, "Gm52_Close"), t - 4.99f, 0}
                            : (AnimLayer){character_clip(c, "Gm52_Stay"), 0, 0};
        /* Fit the projected Gm52 quad to the original close-up: its right edge is closer to the camera. */
        factory_intro_model(-8.955921f, 4173.0f, 850.587585f, 0.85f, 1, model);
        /* Gm52_Close's child-bone scale keys; MN9C retains translation and rotation only. */
        const float close = factory_intro_unit((t - 4.99f) * 3.0f);
        model[3] *= 0.8f * (1.0f - 0.95f * close);
        model[4] *= 0.8f * (1.0f - 0.95f * close);
        model[8] *= 1.0f - 0.9f * close;
    } else {
        const float flight = t - 5.49f;
        if (flight >= 3.407285f) return 0;
        const float u = factory_intro_ease((flight - 0.75f) / (3.407285f - 0.75f));
        const float turn = 3.043418f * factory_intro_unit(flight / 0.5f) + 0.0981748f * u;
        *layer = (AnimLayer){character_clip(c, "Bs06_Camera_DemoStay"), fmaxf(t, 0.0f), 1};
        /* DemoStay's exported lens points at +110 degrees in mesh space. Actor yaw -90 faces the monitor;
           the negative Matinee yaw keys bring the lens past the viewer before it faces down the road. */
        factory_intro_model(-58.32077f * u, 4226.0f + 2479.9985f * u, 850.0f + 708.70947f * u,
                            2.7925268f - turn, 1.25f, model);
    }
    return layer->clip >= 0;
}

static inline void factory_intro_jets(FactoryIntro *s, EffectWorld *fx, const Character *c) {
    if (!fx->lib) return;
    static const char *const sockets[] = {"L_DFire", "L_UFire", "R_DFire", "R_UFire"};
    static float skin[128][12];
    float model[12], position[3], rows[9];
    AnimLayer layer;
    const int posed = c && c->bone_count <= 128 && factory_intro_prop(s, FACTORY_INTRO_DRONE, c, &layer, model);
    if (posed) character_pose(c, NULL, &layer, 1, NULL, 0, 0, skin);
    for (int i = 0; i < 4; i++) {
        const int tracked = posed && bs06_socket_frame(c, (const float (*)[12])skin, model, sockets[i], position, rows);
        bs06_socket_fx(fx, &s->jets[i], "bs06_drone_jet", tracked, tracked, position, rows);
    }
}

#endif
