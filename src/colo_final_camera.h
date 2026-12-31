#ifndef MN9_COLO_FINAL_CAMERA_H
#define MN9_COLO_FINAL_CAMERA_H

#include "tutorial_boss.h"
#include "viewer.h"

#define COLO_CLEANUP_TRACK 11.5f
#define COLO_CLEANUP_RETURN 1.0f

typedef struct {
    float time, value[3];
} ColoCameraKey;

static inline int colo_camera_segment(const ColoCameraKey *keys, int count, float t, float *u) {
    int i = 0;
    while (i + 2 < count && t >= keys[i + 1].time) i++;
    *u = fminf(1, fmaxf(0, (t - keys[i].time) / (keys[i + 1].time - keys[i].time)));
    return i;
}

static inline float colo_camera_lerp(const ColoCameraKey *keys, int i, int axis, float u) {
    const float a = keys[i].value[axis], b = keys[i + 1].value[axis];
    return a + (b - a) * u;
}

static inline float colo_camera_smooth(float u) { return u * u * (3 - 2 * u); }
static inline float colo_camera_sx(float fov) { return 1.0f / tanf(fov * (3.141592654f / 360.0f)); }

/* Map15_COLO12 SubSeq_BossBattleEndScene, InterpData_0 (11.5 s), CameraActor_2. */
static inline float colo_cleanup_camera(float t, Camera *cam) {
    const float w = colo_camera_smooth(fminf(1, fmaxf(0, (t - 7.5f) / 2)));
    const float shot[] = {-1980, 52843 - .015625f * w, -720 - 191.999755859375f * w};
    /* Interp_0 Completed -> CamInterpToCamActor_3 Return. The outgoing shot is locked;
       ReturnToNormalCamera eases to the live side-scroller with BlendExp 2. */
    if (t <= COLO_CLEANUP_TRACK) {
        memcpy(cam->pos, shot, sizeof(shot));
        cam->pitch = cam->yaw = cam->roll = 0;
        return colo_camera_sx(45);
    }
    const float blend = boss_ease((t - COLO_CLEANUP_TRACK) / COLO_CLEANUP_RETURN);
    for (int k = 0; k < 3; k++) cam->pos[k] = shot[k] + blend * (cam->pos[k] - shot[k]);
    cam->pitch *= blend;
    cam->yaw *= blend;
    cam->roll *= blend;
    return colo_camera_sx(45 + 2 * blend);  /* 47 degrees at the gameplay camera. */
}

static inline float colo_camera_axis(const View *initial, const float local[3], int axis) {
    return local[0] * initial->forward[axis] + local[1] * initial->right[axis] + local[2] * initial->up[axis];
}

/* Key(0) is identity, so IMF_RelativeToInitial composes Key(t) * Initial (see story_script.h). */
static inline void colo_camera_turn(Camera *cam, const View *initial, float w) {
    const float deg = 3.141592654f / 180.0f;
    const Camera key = {.pitch = 3.301391602f * deg * w, .yaw = -15.699462891f * deg * w,
                        .roll = 1.246948242f * deg * w};  /* Camera roll is the negative of UE roll. */
    View local;
    camera_view(&key, &local);
    const float x = colo_camera_axis(initial, local.forward, 0), y = colo_camera_axis(initial, local.forward, 1);
    cam->pitch = atan2f(colo_camera_axis(initial, local.forward, 2), sqrtf(x * x + y * y));
    cam->yaw = atan2f(y, x);
    cam->roll = atan2f(colo_camera_axis(initial, local.right, 2), colo_camera_axis(initial, local.up, 2));
}

/* FinalDemo InterpData_48: linear translation (no Euler shake) and FOV on a one-second loop. */
static inline float colo_camera_quake(float t, float pos[3]) {
    static const ColoCameraKey move[] = {
        {0, {0, 0, 0}},
        {.069165f, {-.010762f, -.007202f, 8.36171722f}},
        {.157548f, {.022305f, .007365f, -3.23929405f}},
        {.233028f, {.020394f, -.002805f, 2.86536098f}},
        {.312607f, {-.013979f, .010446f, -6.10279179f}},
        {.398807f, {-.010626f, -.010129f, 4.92847395f}},
        {.452528f, {.015548f, .021997f, -3.37545395f}},
        {.564619f, {.011679f, -.008503f, 3.49451804f}},
        {.679185f, {-.0109f, .013886f, -4.43958378f}},
        {.747653f, {-.006445f, -.005724f, 2.19074106f}},
        {.837347f, {.008207f, .005717f, -7.39268303f}},
        {.914912f, {.005801f, -.004536f, 3.41865802f}},
        {1, {0, 0, 0}},
    };
    /* Both authored t=0 keys are 45; subsequent segments start at the linear one. */
    static const ColoCameraKey fov[] = {
        {0, {45}}, {.036154f, {44.9614410f}}, {.108307f, {45.0410919f}},
        {.186725f, {44.9416046f}}, {.243199f, {45.0260811f}}, {.302854f, {44.9512978f}},
        {.380212f, {45.0378036f}}, {.457914f, {44.9781570f}}, {.546154f, {45.0282440f}},
        {.642928f, {44.9563141f}}, {.733747f, {45.0143051f}}, {.793300f, {44.9610176f}},
        {.882630f, {45.0370522f}}, {.942183f, {44.9673729f}}, {1, {45}},
    };
    t = fmodf(t, 1);
    float u;
    const int i = colo_camera_segment(move, sizeof(move) / sizeof(*move), t, &u);
    for (int axis = 0; axis < 3; axis++) pos[axis] += colo_camera_lerp(move, i, axis, u);
    const int j = colo_camera_segment(fov, sizeof(fov) / sizeof(*fov), t, &u);
    return colo_camera_lerp(fov, j, 0, u);
}

/* port: the authored quake moves the camera by a few units, which hardly shows on the far walls. Jolts turn it by up to
   half a degree on top, and the controller rumbles with them. Returns the seconds since the last jolt. */
static inline float colo_quake_jolt(float t) {
    static const float jolts[] = {0, 1.7f, 2.9f, 4.6f};
    t = fmodf(fmaxf(0, t), 6.1f);
    int i = sizeof(jolts) / sizeof(*jolts) - 1;
    while (t < jolts[i]) i--;
    return t - jolts[i];
}

static inline void colo_quake_turn(float t, Camera *cam) {
    const float since = colo_quake_jolt(t);
    const float degrees = .12f + .38f * fminf(1, since / .08f) * expf(-2.5f * since), size = degrees * .017453293f;
    cam->pitch += size * (.65f * sinf(t * 53) + .35f * sinf(t * 31));
    cam->yaw += size * .6f * (.6f * sinf(t * 41) + .4f * sinf(t * 67));
    cam->roll += size * .7f * sinf(t * 37);
}

static inline GameRumbleCue colo_quake_rumble(float t, float dt) {
    const float since = colo_quake_jolt(t);
    return t < 0 ? RUMBLE_NONE : since < dt ? RUMBLE_HEAVY : since < .7f ? RUMBLE_HIT : RUMBLE_LIGHT;
}

/* FinalDemo cuts to CameraActor_5 at t=1, then plays InterpData_1 from t=1.5. */
static inline float colo_final_camera(float t, float quake_t, Camera *cam) {
    static const ColoCameraKey move[] = {
        {0, {0, 0, 0}}, {2.191053152f, {0, 0, 0}}, {4.5f, {0, -.0859375f, 40}},
        {6, {.000732421875f, -.015625f, 40}}, {10, {-404.134765625f, 64.375f, -74.60595703125f}},
    };
    /* The only nonzero arrive/leave tangent, in offset units per second. */
    static const float tangent_y[] = {0, 0, 0, .0851125717163f, 0};
    const float unit = 6.283185307f / 65536.0f;
    cam->pos[0] = -459.2506713867f;
    cam->pos[1] = 52585.82421875f;
    cam->pos[2] = -970.5372924805f;
    cam->pitch = -1026 * unit;
    cam->yaw = 7161 * unit;
    cam->roll = 11 * unit;

    float u, pos[3];
    const int i = colo_camera_segment(move, sizeof(move) / sizeof(*move), t - 1.5f, &u);
    const float w = colo_camera_smooth(u), span = move[i + 1].time - move[i].time;
    for (int axis = 0; axis < 3; axis++) pos[axis] = colo_camera_lerp(move, i, axis, w);
    pos[1] += span * u * (u - 1) * ((u - 1) * tangent_y[i] + u * tangent_y[i + 1]);
    View initial;
    camera_view(cam, &initial);
    for (int axis = 0; axis < 3; axis++) cam->pos[axis] += colo_camera_axis(&initial, pos, axis);
    if (i == 3 && w > 0) colo_camera_turn(cam, &initial, w);
    if (quake_t < 0) return colo_camera_sx(45);

    /* InterpData_48 is a separate RelativeToInitial track on CameraActor_5, started
       by MS0017 EndMessage after InterpData_1 has turned the camera. */
    float shake[3] = {0};
    const float fov = colo_camera_quake(quake_t, shake);
    camera_view(cam, &initial);
    for (int axis = 0; axis < 3; axis++) cam->pos[axis] += colo_camera_axis(&initial, shake, axis);
    colo_quake_turn(quake_t, cam);
    return colo_camera_sx(fov);
}

#endif
