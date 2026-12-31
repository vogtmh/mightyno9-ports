#ifndef MN9_STAGE_ROUTES_H
#define MN9_STAGE_ROUTES_H
/* Fast routes (routes.bin MN9O from the importer's stages job): SeqAct_FastRouteTimer driven by two SeqEvent_Touch
   TriggerVolumes. "Start Route" (re)starts the clock; "Finish Route" of a started route under SecondsToClear calls
   MN9PlayerPawn.PlayFastRouteTimer(true): SPRINTER! (+2000), and stops it either way. Each touch fires on entering its
   volume, at most MaxTriggerCount times (0 = no limit); Kismet keeps all of it across deaths.
   SeqAct_DifficultRoute: "Start" activates it, a "Course Out" volume touched while active spoils it for good
   (CourseOut), "Finish" of an active unspoilt route calls PlayDifficultRoute(false): AMAZING! (+2000). */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "player.h"

#define STAGE_ROUTES_MAX 8

typedef struct {
    int id;
    float seconds;
    float box[2][4];  /* start / finish: (y0, z0, y1, z1) */
    int max[2];       /* MaxTriggerCount */
} StageRoute;

typedef struct {
    int id, outs;
    float box[6][4];  /* start, finish, course out 0..3 */
    int max[6];
} StageDifficultRoute;

typedef struct {
    StageRoute r[STAGE_ROUTES_MAX];
    int count;
    int fired[STAGE_ROUTES_MAX][2], inside[STAGE_ROUTES_MAX][2], active[STAGE_ROUTES_MAX];
    float time[STAGE_ROUTES_MAX];
    int sprinter;  /* PlayFastRouteTimer(true) calls still to show */
    StageDifficultRoute d[STAGE_ROUTES_MAX];
    int difficult_count;
    int d_fired[STAGE_ROUTES_MAX][6], d_inside[STAGE_ROUTES_MAX][6], d_active[STAGE_ROUTES_MAX];
    int d_course_out[STAGE_ROUTES_MAX];
    int amazing;   /* PlayDifficultRoute(false) calls still to show */
} StageRoutes;

static inline void stage_routes_reset(StageRoutes *s) {
    memset(s->fired, 0, sizeof(s->fired));
    memset(s->inside, 0, sizeof(s->inside));
    memset(s->active, 0, sizeof(s->active));
    memset(s->time, 0, sizeof(s->time));
    s->sprinter = 0;
    memset(s->d_fired, 0, sizeof(s->d_fired));
    memset(s->d_inside, 0, sizeof(s->d_inside));
    memset(s->d_active, 0, sizeof(s->d_active));
    memset(s->d_course_out, 0, sizeof(s->d_course_out));
    s->amazing = 0;
}

/* 0 on success; a missing or invalid file leaves no routes. */
static inline int stage_routes_load(StageRoutes *s, const char *path) {
    memset(s, 0, sizeof(*s));
    size_t size = 0;
    uint8_t *d = path ? file_read_all(path, &size) : NULL;
    uint32_t h[4];
    if (!d || size < sizeof(h)) goto fail;
    memcpy(h, d, sizeof(h));
    if (memcmp(d, "MN9O", 4) || h[1] != 2 || h[2] > STAGE_ROUTES_MAX || h[3] > STAGE_ROUTES_MAX ||
        size != sizeof(h) + h[2] * 48u + h[3] * 128u)
        goto fail;
    for (uint32_t i = 0; i < h[2]; i++) {
        const uint8_t *p = d + sizeof(h) + i * 48;
        StageRoute *r = &s->r[i];
        memcpy(&r->id, p, 4);
        memcpy(&r->seconds, p + 4, 4);
        memcpy(r->box, p + 8, 32);
        memcpy(r->max, p + 40, 8);
        if (!(r->seconds > 0.0f) || !(r->box[0][2] >= r->box[0][0]) || !(r->box[1][2] >= r->box[1][0])) goto fail;
    }
    for (uint32_t i = 0; i < h[3]; i++) {
        const uint8_t *p = d + sizeof(h) + h[2] * 48u + i * 128;
        StageDifficultRoute *r = &s->d[i];
        memcpy(&r->id, p, 4);
        memcpy(&r->outs, p + 4, 4);
        memcpy(r->box, p + 8, 96);
        memcpy(r->max, p + 104, 24);
        if (r->outs < 0 || r->outs > 4) goto fail;
        for (int k = 0; k < 2 + r->outs; k++)
            if (!(r->box[k][2] >= r->box[k][0])) goto fail;
    }
    s->count = (int)h[2];
    s->difficult_count = (int)h[3];
    free(d);
    return 0;
fail:
    free(d);
    memset(s, 0, sizeof(*s));
    return -1;
}

/* Beck's collision cylinder (radius 34, height 128 from the feet) against a volume's Y/Z extent. */
static inline int stage_route_touching(const float b[4], const Player *p) {
    return p->y + 34.0f >= b[0] && p->y - 34.0f <= b[2] && p->z + 128.0f >= b[1] && p->z <= b[3];
}

static inline void stage_routes_update(StageRoutes *s, const Player *p, float dt) {
    const int alive = p->dead_time <= 0.0f && !p->hidden;
    for (int i = 0; i < s->count; i++) {
        StageRoute *r = &s->r[i];
        if (s->active[i]) s->time[i] += dt;
        for (int k = 0; k < 2; k++) {
            const int inside = alive && stage_route_touching(r->box[k], p);
            const int touched = inside && !s->inside[i][k] && (r->max[k] <= 0 || s->fired[i][k] < r->max[k]);
            s->inside[i][k] = inside;
            if (!touched) continue;
            s->fired[i][k]++;
            if (k == 0) {
                s->active[i] = 1;
                s->time[i] = 0.0f;
            } else if (s->active[i]) {
                if (s->time[i] < r->seconds) s->sprinter++;
                s->active[i] = 0;
            }
        }
    }
    for (int i = 0; i < s->difficult_count; i++) {
        const StageDifficultRoute *r = &s->d[i];
        for (int k = 0; k < 2 + r->outs; k++) {
            const int inside = alive && stage_route_touching(r->box[k], p);
            const int touched = inside && !s->d_inside[i][k] && (r->max[k] <= 0 || s->d_fired[i][k] < r->max[k]);
            s->d_inside[i][k] = inside;
            if (!touched) continue;
            s->d_fired[i][k]++;
            if (k == 0) {
                s->d_active[i] = 1;
            } else if (k == 1) {
                if (s->d_active[i] && !s->d_course_out[i]) s->amazing++;
                s->d_active[i] = 0;
            } else if (s->d_active[i] && !s->d_course_out[i]) {
                s->d_course_out[i] = 1;
                s->d_active[i] = 0;
            }
        }
    }
}

static inline int stage_routes_take_amazing(StageRoutes *s) {
    const int n = s->amazing;
    s->amazing = 0;
    return n;
}

static inline int stage_routes_take_sprinter(StageRoutes *s) {
    const int n = s->sprinter;
    s->sprinter = 0;
    return n;
}

#endif
