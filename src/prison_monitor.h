#ifndef MN9_PRISON_MONITOR_H
#define MN9_PRISON_MONITOR_H
#include "prison_sanda.h"
#include "prison_visuals.h"
#include "tutorial_monitor.h"

/* TextureNum 0 = T_Call_Monitor00_09, written by Map08_SceneCapture_Lv05 SceneCapture2DActor_2: Location
   (-270,22436,975), Rotation (-5410,-6030,-363), FieldOfView 80 (SceneCapture2DComponent default), FarPlane 5000,
   FrameRate 30 (SceneCaptureComponent default). TextureNum 2 = T_Call_Monitor00_09_Bs06, persistent
   SceneCapture2DActor_0: no rotation, FieldOfView 20, FrameRate 15. Both targets are 360x180.
   The six corridor screens (Call_Monitor00_NN, prison_visuals.h captures) show their own SceneCapture2DActors the
   same way. One target serves them all: the screen nearest the camera (within PRISON_CAPTURE_RANGE) is captured,
   the others show black. */
#define PRISON_ROOM_CAPTURE_SX 1.1917536f  /* 1/tan(40 deg) */
#define PRISON_ROOM_CAPTURE_FAR 5000.0f
#define PRISON_ROOM_CAPTURE_INTERVAL (1.0f / 30.0f)
#define PRISON_CAPTURE_ASPECT 2.0f
#define PRISON_UE_ANGLE(r) ((float)(r) * 9.5873799e-5f)  /* UE rotator units to radians */
#define PRISON_ROOM_SCREEN_Y 22288.0f   /* Map08_CallStage04 MN9StaticMeshActor_13 (M_Call_Monitor00_09_INST) */
#define PRISON_CAPTURE_RANGE 1600.0f    /* screen to camera along Y: in the gameplay view or just beside it */
#define PRISON_SCREEN_MATCH 400.0f      /* a flagged batch belongs to the capture whose screen actor is this near */
#define PRISON_SCREENS 16
#define PRISON_FEED_ENEMIES 4
#define WWB_CAPTURES 2
enum { PRISON_SOURCE_NONE = -2, PRISON_SOURCE_ROOM = -1 };

typedef struct {
    TutorialMonitor actor;
    float time, clock;
    int page, due, valid, previous_room, previous_msg;
    /* what the shared target holds: PRISON_SOURCE_* or a capture index */
    int source;
    const PrisonCapture *captures;
    int capture_count, screen_count;
    uint32_t screen_batch[PRISON_SCREENS];
    int screen_capture[PRISON_SCREENS];
    /* Cryosphere's room (captures.bin): separate persistent targets rather than one shared source. */
    float aspect[PRISON_CAPTURES];
    int live;
    unsigned live_near, live_valid;
    double live_left[WWB_CAPTURES];
} PrisonMonitor;

static inline void prison_monitor_init(PrisonMonitor *m, const Character *avi, const Character *drone) {
    memset(m, 0, sizeof(*m));
    tutorial_monitor_init(&m->actor, NULL);
    tutorial_monitor_feed_init(&m->actor, avi, drone);
    m->page = -1;
    m->source = PRISON_SOURCE_NONE;
}

/* The corridor captures and the level batches showing them (diffuse flagged LEVEL_TEXTURE_CAPTURE). */
static inline void prison_monitor_bind(PrisonMonitor *m, const PrisonVisuals *v, const Level *lv) {
    m->captures = v && v->ready ? v->captures : NULL;
    m->capture_count = m->captures ? v->capture_count : 0;
    m->screen_count = 0;
    m->source = PRISON_SOURCE_NONE;
    m->valid = 0;
    for (uint32_t i = 0; lv && i < lv->batch_count && m->screen_count < PRISON_SCREENS; i++) {
        const LevelBatch *b = &lv->batches[i];
        if (b->diffuse < 0 || (uint32_t)b->diffuse >= lv->texture_count ||
            !(lv->textures[b->diffuse].flags & LEVEL_TEXTURE_CAPTURE)) continue;
        int best = -1;
        float nearest = PRISON_SCREEN_MATCH;
        for (int k = 0; k < m->capture_count; k++) {
            float d = 0;
            for (int a = 0; a < 3; a++) d += (b->center[a] - m->captures[k].screen[a]) * (b->center[a] - m->captures[k].screen[a]);
            if (sqrtf(d) < nearest) nearest = sqrtf(d), best = k;
        }
        if (best < 0) continue;
        m->screen_batch[m->screen_count] = i;
        m->screen_capture[m->screen_count++] = best;
    }
}

/* The capture a level batch shows, or -1. */
static inline int prison_monitor_screen(const PrisonMonitor *m, uint32_t batch) {
    for (int k = 0; m && k < m->screen_count; k++)
        if (m->screen_batch[k] == batch) return m->screen_capture[k];
    return -1;
}

static inline void prison_monitor_update(PrisonMonitor *m, const PrisonSanda *s, float camera_y, float dt) {
    m->time += dt;
    if (s->room != PSD_ROOM_AFTER) {
        m->actor.camera_state = 0;
        m->actor.capture = 0;
    } else {
        if (m->previous_room != PSD_ROOM_AFTER) monitor_set_bs06(&m->actor, 2);
        if (s->msg >= 10 && m->previous_msg < 10) {
            monitor_set_bs06(&m->actor, 2);
            m->actor.camera_state = 1;
            m->actor.drone_t = 0;
        }
        if (s->msg >= 11 && m->previous_msg < 11) monitor_set_bs06(&m->actor, 3);
        if (s->msg >= 13 && m->previous_msg < 13) monitor_set_bs06(&m->actor, 4);
        m->actor.capture = s->msg >= 10 && s->msg <= 13 && !s->skipping;
    }
    m->previous_room = s->room;
    m->previous_msg = s->msg;
    m->actor.anim_t += dt;
    m->actor.prev_t += dt;
    m->actor.overlay_t += dt;
    m->actor.drone_t += dt;
    m->actor.anim_blend = fminf(1, m->actor.anim_blend + dt / FEED_ANIM_BLEND);
    if (m->page != s->monitor) { m->clock = 0; m->valid = 0; }
    m->page = s->monitor;
    m->due = 0;
    int source = PRISON_SOURCE_NONE;
    float best = PRISON_CAPTURE_RANGE;
    if ((m->page == 0 || (m->page == 2 && m->actor.capture)) && fabsf(PRISON_ROOM_SCREEN_Y - camera_y) < best) {
        source = PRISON_SOURCE_ROOM;
        best = fabsf(PRISON_ROOM_SCREEN_Y - camera_y);
    }
    for (int k = 0; k < m->screen_count; k++) {
        const int c = m->screen_capture[k];
        const float d = fabsf(m->captures[c].screen[1] - camera_y);
        if (d < best) best = d, source = c;
    }
    if (source != m->source) { m->source = source; m->clock = 0; m->valid = 0; }
    if (source != PRISON_SOURCE_NONE && (m->clock -= dt) <= 0) {
        m->clock = source >= 0 ? 1.0f / m->captures[source].rate :
                   m->page == 0 ? PRISON_ROOM_CAPTURE_INTERVAL : FEED_INTERVAL;
        m->due = 1;
    }
}

/* The target renders level geometry and actors (the room page 0 or a corridor capture), not Bs06's feed. */
static inline int prison_monitor_level_view(const PrisonMonitor *m) {
    return m->source >= 0 || (m->source == PRISON_SOURCE_ROOM && m->page == 0);
}

/* The capture camera of the current source; returns 1/tan(horizontal FOV / 2). */
static inline float prison_monitor_camera(const PrisonMonitor *m, Camera *cam) {
    memset(cam, 0, sizeof(*cam));
    if (m->source >= 0) {
        const PrisonCapture *c = &m->captures[m->source];
        memcpy(cam->pos, c->pos, sizeof(cam->pos));
        cam->pitch = PRISON_UE_ANGLE(c->rot[0]);
        cam->yaw = PRISON_UE_ANGLE(c->rot[1]);
        cam->roll = -PRISON_UE_ANGLE(c->rot[2]);
        cam->draw_distance = c->far;
        return 1.0f / tanf(c->fov * 0.00872664626f);
    }
    static const float room[3] = {-270, 22436, 975};
    static const float avi[3] = {-57673.91016f, -36504.99609f, 8237.57715f};
    memcpy(cam->pos, m->page == 0 ? room : avi, sizeof(cam->pos));
    if (m->page != 0) return FEED_SX;
    cam->pitch = PRISON_UE_ANGLE(-5410);
    cam->yaw = PRISON_UE_ANGLE(-6030);
    cam->roll = -PRISON_UE_ANGLE(-363);  /* UE roll tips the right axis down, the viewer's up */
    cam->draw_distance = PRISON_ROOM_CAPTURE_FAR;
    return PRISON_ROOM_CAPTURE_SX;
}

/* The current capture's target width / height. */
static inline float prison_monitor_aspect(const PrisonMonitor *m) {
    return m->source >= 0 && m->aspect[m->source] > 0 ? m->aspect[m->source] : PRISON_CAPTURE_ASPECT;
}

/* Independent capture clocks. Keep the last image when out of range or paused; refresh on re-entry. */
static inline unsigned wwb_monitor_update(PrisonMonitor *m, float camera_y, float dt) {
    if (dt <= 0) return 0;
    m->time += dt;
    unsigned near = 0, due = 0;
    for (int i = 0; i < m->screen_count; i++) {
        const int c = m->screen_capture[i];
        if (c < WWB_CAPTURES && fabsf(m->captures[c].screen[1] - camera_y) < PRISON_CAPTURE_RANGE)
            near |= 1u << c;
    }
    for (int c = 0; c < WWB_CAPTURES; c++) {
        const unsigned bit = 1u << c;
        if (!(near & bit)) continue;
        const double interval = 1.0 / m->captures[c].rate;
        if (!(m->live_near & bit)) {
            m->live_left[c] = interval;
            due |= bit;
        } else if ((m->live_left[c] -= dt) <= 0) {
            m->live_left[c] = interval - fmod(-m->live_left[c], interval);
            due |= bit;
        }
    }
    m->live_near = near;
    return due;
}

/* A sphere inside the current capture's view. */
static inline int prison_monitor_sees(const PrisonMonitor *m, const float center[3], float radius) {
    Camera cam;
    View view;
    const float sx = prison_monitor_camera(m, &cam);
    camera_view_fov(&cam, &view, sx);
    view.sy *= prison_monitor_aspect(m) / ((float)VIEW_W / VIEW_H);
    return view_visible(&view, &cam, center, radius);
}

/* A corridor screen's capture image is the shared target this frame. */
static inline int prison_monitor_capture_shown(const PrisonMonitor *m, int capture) {
    return m->valid && capture >= 0 && m->source == capture;
}

/* The room monitor's page 0 / 2 image is the shared target this frame. */
static inline int prison_monitor_room_shown(const PrisonMonitor *m) {
    return m->valid && m->source == PRISON_SOURCE_ROOM;
}

/* A corridor screen: M_Call_Monitor00_NN = page 0's formula (luminance * (.28,.76,1) * (scan + .6)). */
static inline void prison_capture_params(const PrisonMonitor *m, float uv[4], float scroll[4], float flash[4]) {
    memset(uv, 0, sizeof(float) * 4);
    memset(scroll, 0, sizeof(float) * 4);
    memset(flash, 0, sizeof(float) * 4);
    uv[0] = uv[1] = 1;
    scroll[0] = scroll[1] = monitor_frac(m->time * .2f);
    flash[3] = m->live ? 8 : 4;
}

static inline void prison_monitor_model(int actor, float model[12]) {
    static const float positions[3][3] = {
        {-56807.99609f, -36511.99609f, 8104}, {-56480, -36591.99609f, 8232}, {-56472, -36399.99609f, 8200}};
    const float *old = actor ? feed_drone_pos[actor - 1] : feed_bs06_pos;
    for (int k = 0; k < 3; k++) model[9 + k] += positions[actor][k] - old[k];
}

static inline int prison_monitor_batch(const PrisonSanda *s, const LevelBatch *b) {
    return s->monitor_first >= 0 && b->diffuse >= s->monitor_first && b->diffuse < s->monitor_first + 5;
}

static inline int prison_monitor_params(const PrisonMonitor *m, float uv[4], float scroll[4], float flash[4]) {
    memset(uv, 0, sizeof(float) * 4);
    memset(scroll, 0, sizeof(float) * 4);
    memset(flash, 0, sizeof(float) * 4);
    uv[0] = uv[1] = 1;
    /* M_Call_Monitor00_09 samples every texture at UV0 (IN[1]); scroll.w stays 0 */
    scroll[0] = scroll[1] = monitor_frac(m->time * .2f);
    flash[3] = m->page == 0 ? 4 : m->page >= 3 ? 5 : 6;
    if (m->page != 1) return m->page;
    const int frame = (int)floorf(monitor_frac(m->time * 3) * 3);
    flash[0] = (sinf(m->time * 8.97598f) + 1) * .1f;
    flash[3] = 7;
    return frame < 2 ? 1 : 7;
}
#endif