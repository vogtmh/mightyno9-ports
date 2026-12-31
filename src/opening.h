#ifndef MN9_OPENING_H
#define MN9_OPENING_H
/* New-game story before the Tutorial (OpDemo_Persistent00): PictureDemo01 driven by UIDemo01_Archetype.
   Times follow the archetype's commands at 60 fps: picture in 0.5 s, message in/out 0.5 s each, then
   DisplayTime/WaitTime; message 4's PictureEnd swaps to the negative picture (white flash, Negative_FX);
   message 5's out starts a 2.5 s white fade. WhiteFadeOutEnd starts the 3D city scene (src/opening_city.h);
   message 5's later commands hide the story (3.5 s) and fade the white in over it (1 s later, 1.5 s). Without
   the city the white fades to black (CameraFade 2 s with audio) and the Tutorial starts. */
#include <math.h>

#include "opening_city.h"

#define OPENING_MESSAGES 5
#define OPENING_TEXT_FADE 0.5f      /* textSub_ani 'in' / 'out', 30 frames */
#define OPENING_PICTURE_IN 0.5f     /* pic '1_in' / '2_in', 30 frames */
#define OPENING_BLACK_IN 3.0f       /* picture 0 FadeIn(3.0) at its InEnd */
#define OPENING_WHITE_TIME 2.5f     /* message 5 FadeOut(2.5) 'WhiteFadeOut' */
#define OPENING_REVEAL_WAIT 4.5f    /* message 5 SetVisible (3.5 s) then FadeIn (1 s), after its FadeOut */
#define OPENING_REVEAL_TIME 1.5f    /* FadeIn(1.5) 'WhiteFadeIn' */
#define OPENING_FADE_TIME 2.0f      /* CameraFade / SkipFadeOutTime */
#define OPENING_PICTURE_Y 42.0f     /* 1920x800 picture at stage y 80, half scale + 2 px letterbox */
#define OPENING_TEXT_Y 459.0f       /* textSub_ani at stage y 912, field inset 2 */

static const float OPENING_DISPLAY[OPENING_MESSAGES] = {3.0f, 7.0f, 7.0f, 6.0f, 4.0f};
static const float OPENING_WAIT[OPENING_MESSAGES] = {1.0f, 1.0f, 1.0f, 0.0f, 0.0f};

enum { OPENING_EV_VOICE0 = 1, OPENING_EV_NEGATIVE = 1 << OPENING_MESSAGES, OPENING_EV_END = 2 << OPENING_MESSAGES,
       OPENING_EV_CITY = 4 << OPENING_MESSAGES };

typedef struct {
    float t, skip_t;  /* skip_t < 0: not skipped */
    int active;
    int city;         /* the 3D scene follows the story */
} Opening;

/* Message k's start; OPENING_MESSAGES gives the picture swap (message 4's out end). */
static inline float opening_message_start(int k) {
    float t = OPENING_PICTURE_IN + 1.0f;  /* MessageStart waits 1 s after picture 0's InEnd */
    for (int i = 0; i < k && i < 3; i++) t += 2.0f * OPENING_TEXT_FADE + OPENING_DISPLAY[i] + OPENING_WAIT[i];
    if (k <= 3) return t;
    const float swap = t + 2.0f * OPENING_TEXT_FADE + OPENING_DISPLAY[3];
    return k == OPENING_MESSAGES ? swap : swap + OPENING_PICTURE_IN + 0.5f;  /* NextMessageStart waits 0.5 s */
}

static inline float opening_white_start(void) {
    return opening_message_start(4) + OPENING_TEXT_FADE + OPENING_DISPLAY[4];
}

/* WhiteFadeOutEnd: the city Matinee starts. */
static inline float opening_city_at(void) { return opening_white_start() + OPENING_WHITE_TIME; }

static inline float opening_end(const Opening *o) {
    if (o->skip_t >= 0.0f) return o->skip_t + OPENING_FADE_TIME;
    return o->city ? opening_city_at() + CITY_END - CITY_START : opening_city_at() + OPENING_FADE_TIME;
}

/* City time, or < 0 before the scene (or without it). */
static inline float opening_city_time(const Opening *o) {
    return o->city && o->t >= opening_city_at() ? o->t - opening_city_at() : -1.0f;
}

static inline void opening_start(Opening *o, int city) {
    o->t = 0.0f;
    o->skip_t = -1.0f;
    o->active = 1;
    o->city = city;
}

/* Skipping is enabled by picture 0's SetSkipEnable, right after its fade-in starts. */
static inline void opening_skip(Opening *o) {
    if (o->active && o->skip_t < 0.0f && o->t >= OPENING_PICTURE_IN) o->skip_t = o->t;
}

/* Advances the story; returns OPENING_EV_* crossed during this step. */
static inline unsigned opening_update(Opening *o, float dt) {
    if (!o->active) return 0;
    const float prev = o->t;
    o->t += dt;
    unsigned events = 0;
    for (int k = 0; k < OPENING_MESSAGES && o->skip_t < 0.0f; k++) {
        const float at = opening_message_start(k);
        if (prev < at && o->t >= at) events |= OPENING_EV_VOICE0 << k;
    }
    const float swap = opening_message_start(OPENING_MESSAGES);
    if (o->skip_t < 0.0f && prev < swap && o->t >= swap) events |= OPENING_EV_NEGATIVE;
    const float city = opening_city_at();
    if (o->city && o->skip_t < 0.0f && prev < city && o->t >= city) events |= OPENING_EV_CITY;
    if (o->t >= opening_end(o)) {
        o->active = 0;
        events |= OPENING_EV_END;
    }
    return events;
}

static inline int opening_picture(const Opening *o) {
    return o->t >= opening_message_start(OPENING_MESSAGES) ? 1 : 0;
}

/* White added over the negative picture as it comes in ('2_in' colour add 255 -> 0). */
static inline float opening_flash(const Opening *o) {
    const float u = o->t - opening_message_start(OPENING_MESSAGES);
    return u < 0.0f || u >= OPENING_PICTURE_IN ? 0.0f : 1.0f - u / OPENING_PICTURE_IN;
}

/* Subtitle shown now (-1: none) and its alpha. */
static inline int opening_text(const Opening *o, float *alpha) {
    for (int k = 0; k < OPENING_MESSAGES; k++) {
        const float u = o->t - opening_message_start(k), show = OPENING_DISPLAY[k];
        if (u < 0.0f || u >= show + 2.0f * OPENING_TEXT_FADE) continue;
        *alpha = u < OPENING_TEXT_FADE ? u / OPENING_TEXT_FADE
                 : u < OPENING_TEXT_FADE + show ? 1.0f : 1.0f - (u - OPENING_TEXT_FADE - show) / OPENING_TEXT_FADE;
        return k;
    }
    *alpha = 0.0f;
    return -1;
}

static inline float opening_white(const Opening *o) {
    const float u = o->t - opening_white_start();
    if (o->skip_t >= 0.0f || u <= 0.0f) return 0.0f;
    if (u < OPENING_WHITE_TIME) return u / OPENING_WHITE_TIME;
    if (!o->city) return 1.0f;
    const float r = u - OPENING_REVEAL_WAIT;
    return r <= 0.0f ? 1.0f : r >= OPENING_REVEAL_TIME ? 0.0f : 1.0f - r / OPENING_REVEAL_TIME;
}

/* Black over everything: the opening fade-in, then the fade out to the Tutorial. */
static inline float opening_black(const Opening *o) {
    const float out_at = opening_end(o) - OPENING_FADE_TIME;
    if (o->t >= out_at) return fminf(1.0f, (o->t - out_at) / OPENING_FADE_TIME);
    if (o->t < OPENING_PICTURE_IN) return 1.0f;
    return fmaxf(0.0f, 1.0f - (o->t - OPENING_PICTURE_IN) / OPENING_BLACK_IN);
}

/* Music follows the closing fade (bFadeAudio / FadeMasterVolume). */
static inline float opening_music_gain(const Opening *o) {
    const float out_at = opening_end(o) - OPENING_FADE_TIME;
    return o->t <= out_at ? 1.0f : fmaxf(0.0f, 1.0f - (o->t - out_at) / OPENING_FADE_TIME);
}

#endif
