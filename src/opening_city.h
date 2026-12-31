#ifndef MN9_OPENING_CITY_H
#define MN9_OPENING_CITY_H
/* OpDemo_Persistent00's 3D scene after the story's white fade (WhiteFadeOutEnd -> FadeOutEnd remote event):
   InterpData_0 (13 s) moves CameraActor_0; its PlWark event sends Beck from PlayerStart_1 to Note_1
   (SeqAct_AIMoveToActor, normal walking). Interp Completed -> Delay 1.5 s -> PlayerDemoAnim EPDA_Pl01_OpJumpHerald;
   at its End Anim Beck is hidden, ActorFactoryEmitter_2 spawns pl01_FirstJump and CELLWarp plays. The same
   delay's 2 s follow-up starts CameraFade (2 s, with audio) and SwitchLevel to the Tutorial. */
#include <math.h>
#include <string.h>

#include "player.h"
#include "viewer.h"

#define CITY_RUN_AT 3.1022379f     /* InterpTrackEvent 'PlWark' */
/* The clock starts here, so Beck is already running when the white starts clearing (2 s in). */
#define CITY_START (CITY_RUN_AT - 1.5f)
#define CITY_NOTE1_Y -2669.8865f   /* SeqAct_AIMoveToActor destination Note_1 */
#define CITY_MATINEE 13.0f         /* InterpData_0.InterpLength */
#define CITY_JUMP_AT (CITY_MATINEE + 1.5f)   /* SeqAct_Delay_1 */
#define CITY_FADE_AT (CITY_JUMP_AT + 2.0f)   /* SeqAct_Delay_0, then SeqAct_CameraFade_1 */
#define CITY_FADE_TIME 2.0f
#define CITY_END (CITY_FADE_AT + CITY_FADE_TIME)
#define CITY_SX 1.0f               /* CameraActor default FOVAngle 90 (horizontal): 1/tan(45 deg) */

/* CameraActor_0 (rotation 0) and InterpData_0's InterpTrackMove, IMF_RelativeToInitial: (time, dx, dy, dz, pitch,
   yaw) in degrees. Keys are linear except a 10 ms CurveAuto step at 8.394 s, taken as linear. Roll (-0.8) dropped. */
static const float city_camera_origin[3] = {-927.99988f, -5296.0f, 2736.0f};
static const float city_camera_keys[][6] = {
    {3.1026919f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {8.3939772f, 0.0f, 2626.0044f, 0.0f, 0.0f, 0.0f},
    {8.4039764f, 0.0f, 2624.0073f, 0.0f, 0.0f, 0.0f},
    {9.5009203f, 0.0f, 2628.0059f, 0.0f, 0.0f, 0.0f},
    {13.0f, 533.92493f, 2429.3562f, -156.93774f, 2.5048828f, 52.624512f}};
#define CITY_CAMERA_KEYS ((int)(sizeof(city_camera_keys) / sizeof(city_camera_keys[0])))

enum { CITY_EV_JUMP = 1, CITY_EV_WARP = 2, CITY_EV_FADE = 4 };

typedef struct {
    float t;           /* since the Matinee started */
    float jump_len;    /* Pl01_OpJumpHerald length */
    int running, hidden;
} OpeningCity;

static inline void opening_city_start(OpeningCity *c, float jump_len) {
    c->t = CITY_START;
    c->jump_len = jump_len;
    c->running = c->hidden = 0;
}

static inline void opening_city_camera(const OpeningCity *c, Camera *cam) {
    float k[5];
    const float t = c->t;
    const float (*keys)[6] = city_camera_keys;
    if (t <= keys[0][0]) {
        for (int j = 0; j < 5; j++) k[j] = keys[0][j + 1];
    } else if (t >= keys[CITY_CAMERA_KEYS - 1][0]) {
        for (int j = 0; j < 5; j++) k[j] = keys[CITY_CAMERA_KEYS - 1][j + 1];
    } else {
        int i = 0;
        while (t > keys[i + 1][0]) i++;
        const float u = (t - keys[i][0]) / (keys[i + 1][0] - keys[i][0]);
        for (int j = 0; j < 5; j++) k[j] = keys[i][j + 1] + (keys[i + 1][j + 1] - keys[i][j + 1]) * u;
    }
    for (int j = 0; j < 3; j++) cam->pos[j] = city_camera_origin[j] + k[j];
    cam->pitch = k[3] * 3.14159265f / 180.0f;
    cam->yaw = k[4] * 3.14159265f / 180.0f;
    cam->draw_distance = 0.0f;
    cam->tutorial_limits = 0;
    cam->zone = 0;
}

/* AIMoveToActor: walk towards +Y from the PlWark event until Note_1 is reached. */
static inline void opening_city_input(OpeningCity *c, const Player *p, PlayerInput *in) {
    memset(in, 0, sizeof(*in));
    if (c->t >= CITY_RUN_AT && p->y < CITY_NOTE1_Y) {
        in->move = 1.0f;
        c->running = 1;
    } else {
        c->running = 0;
    }
}

static inline unsigned opening_city_update(OpeningCity *c, float dt) {
    const float prev = c->t;
    c->t += dt;
    unsigned events = 0;
    if (prev < CITY_JUMP_AT && c->t >= CITY_JUMP_AT) events |= CITY_EV_JUMP;
    const float warp = CITY_JUMP_AT + c->jump_len;
    if (prev < warp && c->t >= warp) {
        events |= CITY_EV_WARP;
        c->hidden = 1;
    }
    if (prev < CITY_FADE_AT && c->t >= CITY_FADE_AT) events |= CITY_EV_FADE;
    return events;
}

/* Time into Pl01_OpJumpHerald, or < 0 while it is not playing. */
static inline float opening_city_jump_time(const OpeningCity *c) {
    const float u = c->t - CITY_JUMP_AT;
    return u < 0.0f || c->hidden ? -1.0f : fminf(u, c->jump_len);
}

#endif
