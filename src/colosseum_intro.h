#ifndef MN9_COLOSSEUM_INTRO_H
#define MN9_COLOSSEUM_INTRO_H

#include "colo_opening.h"
#include "stage_dialogue.h"
#include "stage_flight.h"
#include "particles.h"

typedef struct {
    int active, message, photon, sound, trail;
    float time, flyby, skip_time;
} ColoIntro;

/* Map15_COLO_Persistent00, Common.StartDemo, InterpData_20. */
static const StageFlightKey colo_intro_camera_keys[] = {
    {.001f, 3620, 5286, 3947, 26.08f, 4.86f},
    {.997f, 3620, 5286, 3947, 26.08f, 4.86f},
    {2.152f, 2751, 3038, 4075, 16.79f, 9.16f},
    {2.986f, 1265, 1083, 3682, 22.04f, -16.00f},
    {3.749f, 124, -134, 3076, 30.98f, -16.26f},
    {4.180f, -237, -935, 2684, 36.45f, -14.96f},
    {5.009f, -985, -2294, 2037, 43.42f, -12.30f},
    {5.585f, -1092, -1361, 2307, 43.92f, -12.11f},
    {6.116f, -451, 1248, 2632, 43.42f, -12.30f},
    {6.378f, -359, 1657, 2520, 45, -12.68f},
    {6.649f, -354, 1768, 2093, 50.80f, -13.54f},
    {7.000f, -354, 1781, 1951, 46.93f, -13.18f},
};
static const StageFlightKey colo_intro_aviator_keys[] = {
    {.100f, 4864, 7888, 2672, 0, 0}, {.750f, 4864, 7888, 2672, 0, -90},
    {5.002f, -512, -6096, 2512, 0, -90}, {5.499f, 640, -6096, 2256, 19.12f, -245.72f},
    {6.499f, -176, 5968, 2384, 19.12f, -245.72f},
};
static const StageFlightKey colo_intro_beck_keys[] = {
    {5.499f, 640, -6096, 2256, 0, -292.50f},
    {6.082f, 165, 926, 2340, 0, -264.38f},
    {6.294f, 110, 1525, 2107, 0, -264.38f},
    {6.449f, 95, 1750, 1716, 0, -264.38f},
    {6.539f, 95, 1814, 1468, 0, -264.38f},
    {6.999f, 95, 1830, 459, 0, -264.38f},
    {7.475f, 95, 1766, -245, 0, -264.38f},
};
/* StartForceBattle.MAP12_01_01DEMO, InterpData_5, beginning at MS0000 EndMessage. */
static const StageFlightKey colo_intro_flyby_keys[] = {
    {0, 0, 0, 0, 0, 0}, {.1f, -576, 0, 0, 0, 0},
    {1.179f, -128, -2924, -2546, 0, 0}, {2.074f, -138, -4802, -2491, 0, 7.36f},
    {2.795f, -192, -8656, -2214, 0, 45}, {3.051f, -192, -8656, -2470, 0, 45},
    {3.543f, -160, -6384, -2544, 0, 90}, {4.091f, -176, -4191, -2382, 0, 90},
    {7, -96, -2965, -2545, 0, 0}, {7.36f, 0, -2832, -2576, 0, 0},
    {10.62f, 0, -2832, -2576, 0, 0}, {10.85f, 0, -2832, -2576, 0, -22.5f}, {11.42f, -352, -3998, -2265, 0, -90},
    {13.02f, -1440, -8080, 176, 0, -90},
};

#define COLO_CAMEO_BODY (CHAR_BODY_NORMAL | CHAR_FORM(1))
#define COLO_INTRO_SOUND 6.420000f
#define COLO_INTRO_PHOTON 6.454040f
#define COLO_INTRO_FADE 6.614391f
#define COLO_INTRO_END (COLO_INTRO_FADE + 1.1f)

static inline ColoIntro colo_intro_begin(int enabled) {
    return (ColoIntro){.active = enabled, .message = enabled ? 0 : -1, .trail = -1, .flyby = -1, .skip_time = -1};
}

static inline void colo_intro_clear_trail(ColoIntro *s, EffectWorld *fx) {
    if (s->trail >= 0) fx_kill(fx, s->trail);
    s->trail = -1;
}

static inline void colo_intro_abort(ColoIntro *s, EffectWorld *fx) {
    colo_intro_clear_trail(s, fx);
    *s = colo_intro_begin(0);
}

static inline int colo_intro_skip(ColoIntro *s) {
    if (!s->active || s->time < 1.5f || s->skip_time >= 0 || s->time >= COLO_INTRO_FADE) return 0;
    s->skip_time = 0;
    return 1;
}

static inline void colo_intro_update(ColoIntro *s, StageDialogueRun *run, float since_player, float dt) {
    s->sound = 0;
    if (s->active) {
        if (s->skip_time >= 0) {
            s->skip_time += dt;
            if (s->skip_time >= 1.1f) s->active = 0;
        } else {
            const float previous = s->time;
            s->time += dt;
            s->sound = previous < COLO_INTRO_SOUND && s->time >= COLO_INTRO_SOUND;
            if (s->time >= COLO_INTRO_PHOTON) s->photon = 1;
            if (s->time >= COLO_INTRO_END) s->active = 0;
        }
        if (!s->active) s->photon = 0;
        return;
    }
    if (s->flyby >= 0) s->flyby += dt;
    if (s->message < 0) return;
    if (s->message == 0) {
        /* StartForceBattle: Delay_49 (1 s), then Beck's Delay_8 (0.1 s). */
        if (since_player < 1.1f) return;
        stage_dialogue_trigger(run, 0);
        s->message = 1;
    } else if (!stage_dialogue_busy(run, s->message - 1)) {
        if (s->message == 1) s->flyby = 0;
        if (s->message <= 2) stage_dialogue_trigger(run, s->message++);
        else s->message = -1;
    }
}

static inline float colo_intro_camera(const ColoIntro *s, Camera *cam) {
    const float t = s->time;
    const StageFlightKey k = STAGE_FLIGHT_SAMPLE(colo_intro_camera_keys, t);
    const StageFlightKey focus = t < 5.499f ? STAGE_FLIGHT_SAMPLE(colo_intro_aviator_keys, t) :
                                            STAGE_FLIGHT_SAMPLE(colo_intro_beck_keys, t);
    cam->pos[0] = k.x; cam->pos[1] = k.y; cam->pos[2] = k.z;
    /* Keep the baked tracks framed after sampling them into the port's camera. */
    const float x = focus.x - k.x, y = focus.y - 150 - k.y, z = focus.z + 1540 - k.z;
    const float size = sqrtf(x * x + y * y + z * z);
    const float pullback = fmaxf(0, 1400 / fmaxf(size, 1) - 1);
    cam->pos[0] -= x * pullback;
    cam->pos[1] -= y * pullback;
    cam->pos[2] -= z * pullback;
    cam->pitch = atan2f(z, hypotf(x, y));
    cam->yaw = atan2f(y, x);
    cam->roll = 0;
    return 1 / tanf(22.5f * STAGE_FLIGHT_DEG);
}

static inline float colo_intro_fade(const ColoIntro *s) {
    if (!s->active) return 0;
    if (s->skip_time >= 0) return fminf(1, s->skip_time);
    return fmaxf(fminf(1, 1.5f - s->time), fminf(1, fmaxf(0, s->time - COLO_INTRO_FADE)));
}

static inline float colo_intro_aviator_roll(float time) {
    const float rolls[] = {0, -22.5f, -22.5f, -21.02783f, -22.5f};
    unsigned i = 0;
    while (i + 2 < sizeof(rolls) / sizeof(rolls[0]) && time >= colo_intro_aviator_keys[i + 1].time) i++;
    const float a = colo_intro_aviator_keys[i].time, b = colo_intro_aviator_keys[i + 1].time;
    const float u = fminf(1, fmaxf(0, (time - a) / (b - a)));
    return rolls[i] + (rolls[i + 1] - rolls[i]) * u;
}

static inline float colo_intro_cameo_reveal(const ColoCameoData *d) {
    return d && d->loaded ? d->reveal : .102945998f;
}

static inline int colo_intro_cameo_model(const ColoIntro *s, const ColoCameoData *d, float model[12]) {
    const float end = d && d->loaded ? d->length : 20.0f;
    if (s->active || !(s->flyby >= colo_intro_cameo_reveal(d) && s->flyby < end)) return 0;
    if (d && d->loaded) {
        colo_opening_relative(d->keys, &d->track, s->flyby, 1, model);
    } else {
        const float arena[] = {-332, 5000, 3200};
        stage_flight_model(STAGE_FLIGHT_SAMPLE(colo_intro_flyby_keys, s->flyby), arena, 0, model);
        float world[3][3];
        memcpy(world, model, sizeof(world));
        colo_opening_mesh(world, 1, model);
    }
    return 1;
}

static inline int colo_intro_aviator(const ColoIntro *s, const ColoCameoData *d, const Character *c,
                                     AnimLayer *layer, float model[12]) {
    const int airborne = s->active && s->time < 6.499f;
    if (airborne) {
        const float air[] = {0, -150, 1500};
        stage_flight_model(STAGE_FLIGHT_SAMPLE(colo_intro_aviator_keys, s->time), air,
                           colo_intro_aviator_roll(s->time), model);
    } else if (!colo_intro_cameo_model(s, d, model)) return 0;
    const float time = airborne ? s->time : s->flyby - colo_intro_cameo_reveal(d);
    /* Stage15 requests Fly2 (child 14), outside its 12-child battle tree. Its active
       child is BombDrop, with Bs06_Bombing parked on the final, folded frame. */
    int clip = character_clip(c, airborne ? "Bs06_Bombing" : "Bs06_Stay");
    const int folded = airborne && clip >= 0;
    if (clip < 0 && airborne) clip = character_clip(c, "Bs06_FlyMove2");
    if (clip < 0) clip = character_clip(c, "Bs06_FlyMove");
    *layer = (AnimLayer){clip, folded ? character_clip_length(c, clip) : time, !folded};
    return clip >= 0;
}

typedef struct {
    int cue, playing;
    float gain;
} ColoCameoRotor;

static inline void colo_intro_rotor(ColoCameoRotor *r, AudioMixer *m, const float *source, const float *listener) {
    if (r->cue < 0) return;
    const int id = AUDIO_BANK_CUE + r->cue;
    float gain = 0;
    if (source && listener) {
        const float x = source[0] - listener[0], y = source[1] - listener[1], z = source[2] - listener[2];
        const float d = sqrtf(x * x + y * y + z * z);
        const float u = fminf(1, fmaxf(0, (4000 - d) / (4000 - 2400)));
        /* Approximate UE3's logarithmic falloff; the stage mixer has no distance low-pass. */
        gain = log1pf(9 * u) / logf(10);
    }
    if (gain <= 0) {
        if (r->playing) audio_stop_cue(m, id);
        r->playing = 0;
    } else if (!r->playing) {
        audio_play_bank_cue(m, r->cue, gain);
        r->playing = 1;
        r->gain = gain;
    } else if (fabsf(gain - r->gain) >= .001f) {
        audio_cue_volume(m, id, gain);
        r->gain = gain;
    }
}

/* The audio checkpoint owns the restored voice; stop it before resuming the paused scene. */
static inline void colo_intro_rotor_reset(ColoCameoRotor *r, AudioMixer *m) {
    if (r->cue >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + r->cue);
    r->playing = 0;
}

static inline int colo_intro_beck(const ColoIntro *s, const Character *c, AnimLayer *layer, float model[12]) {
    if (!s->active) return 0;
    const float t = s->time;
    StageFlightKey k = t < 5.499f ? STAGE_FLIGHT_SAMPLE(colo_intro_aviator_keys, t) :
                                   STAGE_FLIGHT_SAMPLE(colo_intro_beck_keys, t);
    if (t < 5.499f) { k.yaw -= 45; k.pitch = 0; }
    const float carry = fminf(1, fmaxf(0, (6.086f - t) / (6.086f - 5.499f)));
    const float origin[] = {0, -150, 1512 - 220 * carry};
    stage_flight_model(k, origin, 0, model);
    static const char *const clips[] = {"Pl01_HangLoop", "Pl01_JumpDown", "Pl01_DashFallHerald",
                                        "Pl01_DashFallStart", "Pl01_DashFallLoop"};
    static const float times[] = {0, 6.085891f, 6.453107f, 6.620148f, 6.803106f};
    int i = 0;
    while (i < 4 && t >= times[i + 1]) i++;
    *layer = (AnimLayer){character_clip(c, clips[i]), t - times[i], i == 0 || i == 4};
    return layer->clip >= 0;
}

#endif
