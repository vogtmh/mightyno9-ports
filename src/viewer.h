#ifndef MN9_VIEWER_H
#define MN9_VIEWER_H
/* Shared camera, culling and controls. World space is UE3's: X forward, Y right, Z up (left-handed).
   Matrices are row-vector (v*M) and memory-compatible with both glLoadMatrixf and vita2d's wvp. */
#include <math.h>
#include <string.h>

#include "level.h"
#include "tutorial_camera_zones.h"

#define VIEW_W 960
#define VIEW_H 544
#define VIEW_NEAR 16.0f
#define VIEW_SX 2.2998425f /* 1/tan(47deg/2): MN9_GameSystem camera horizontal FOV */
#define VIEW_SY (VIEW_SX * VIEW_W / VIEW_H)
#define PLAY_CAMERA_DISTANCE 2100.0f /* authored base distance; matches fixed scenery better without guessed extra depth */
#define PLAY_BOSS_CAMERA_DISTANCE 2500.0f
#define PLAY_CAMERA_HEIGHT 390.0f   /* calibrated against road/panel landmarks, not cinematic Beck position */
#define PLAY_CAMERA_LOOKAHEAD 150.0f /* calibrated follow offset; entrance clamp fixes the initial composition */
#define PLAY_CAMERA_PITCH -0.0523471f /* start zone CameraExtraRotation.Pitch=-546 */
#define PLAY_CAMERA_MAX_SPEED 1500.0f /* MN9_CameraProperties.CameraSpeedY */
#define TUTORIAL_CAMERA_LEFT 3615.0f /* fixed scenery calibration against cropped 1280x720 Deck viewport */
#define PLAY_CAMERA_LOOK_HORIZONTAL 450.0f
#define PLAY_CAMERA_LOOK_VERTICAL 260.0f
#define PLAY_CAMERA_LOOK_DEADZONE 0.15f
#define CAMERA_ZONE_MAX 255
#define CAMERA_TOUCH_MAX 32
#define CAMERA_PAWN_RADIUS 34.0f      /* Default__MN9PlayerPawn.OriginRadius */
#define CAMERA_PAWN_HALF_HEIGHT 64.0f /* Default__MN9PlayerPawn.OriginHeight */

typedef struct {
    float pos[3];
    float yaw, pitch;   /* radians; yaw 0 looks along +X */
    float draw_distance;
    int tutorial_limits;
    int zone;          /* selected authored zone + 1, zero = none */
    uint64_t unlimited;  /* bit i: Kismet cleared zone i's bLimitLeft/bLimitRight */
    uint64_t released_zones;  /* bit i: Kismet also reset the zone's priority to zero */
    float roll;          /* radians about the view direction (camera shakes) */
    const CameraZone *zones;  /* the stage's MN9CameraLimits (camera.bin; the City's too); NULL = tutorial table */
    unsigned zone_count;
    float follow_distance;  /* > 0 overrides the distance */
    int limit_events;
    float zone_offset_y;
    float distance_to_volume;
    int distance_to_volume_valid;
    const CameraZone *touch_zones;  /* the touched volumes in touch order and the current one (camera.bin zones) */
    unsigned char touch[CAMERA_TOUCH_MAX];
    int touch_count, touch_current;
    uint64_t held_zones, removed_zones;  /* scripted camera touches and destroyed camera volumes */
    uint64_t pawn_touch_zones;  /* opted-in volumes use retail pawn-cylinder Touch/UnTouch */
} Camera;

static inline int camera_zone_priority(const Camera *c, unsigned index) {
    return index < 64 && (c->released_zones >> index & 1) ? 0 : c->zones[index].priority;
}

typedef struct {
    float right[3], up[3], forward[3];
    float matrix[16];
    float sx, sy;  /* projection scale: 1/tan(horizontal FOV/2), and the same for vertical */
} View;

static inline void camera_at_spawn(Camera *c, const Level *level, unsigned spawn) {
    const float *s = level->spawn_count ? level->spawns[spawn % level->spawn_count] : level->bounds_min;
    /* Side-on like the game: the stage runs along +Y, so look along +X from in front of it. */
    c->pos[0] = s[0] - 1400.0f;
    c->pos[1] = s[1];
    c->pos[2] = s[2] + 250.0f;
    c->yaw = 0.0f;
    c->pitch = -0.08f;
}

/* sx = 1/tan(horizontal FOV / 2). */
static inline void camera_view_fov(const Camera *c, View *v, float sx) {
    const float sy = sx * VIEW_W / VIEW_H;
    const float cy = cosf(c->yaw), sy_ = sinf(c->yaw), cp = cosf(c->pitch), sp = sinf(c->pitch);
    const float f[3] = {cp * cy, cp * sy_, sp};
    float r[3] = {-sy_, cy, 0.0f};
    float u[3] = {f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]};
    if (c->roll != 0.0f) {
        const float cr = cosf(c->roll), sr = sinf(c->roll);
        for (int k = 0; k < 3; k++) {
            const float rk = r[k], uk = u[k];
            r[k] = rk * cr + uk * sr;
            u[k] = uk * cr - rk * sr;
        }
    }
    memcpy(v->right, r, sizeof(r));
    memcpy(v->up, u, sizeof(u));
    memcpy(v->forward, f, sizeof(f));
    v->sx = sx;
    v->sy = sy;
    const float *p = c->pos;
    const float pr = p[0] * r[0] + p[1] * r[1] + p[2] * r[2];
    const float pu = p[0] * u[0] + p[1] * u[1] + p[2] * u[2];
    const float pf = p[0] * f[0] + p[1] * f[1] + p[2] * f[2];
    /* Reverse Z (depth = near / distance): floating-point depth keeps its precision far away. */
    const float m[16] = {
        r[0] * sx, u[0] * sy, 0, f[0],
        r[1] * sx, u[1] * sy, 0, f[1],
        r[2] * sx, u[2] * sy, 0, f[2],
        -pr * sx, -pu * sy, VIEW_NEAR, -pf};
    memcpy(v->matrix, m, sizeof(m));
}

static inline void camera_view(const Camera *c, View *v) { camera_view_fov(c, v, VIEW_SX); }

/* A horizontal mirror keeps the finalized main view's projection, including roll and aspect.
   Tilt the reverse-Z near plane to clip exactly at the mirror, without changing clip X, Y or W. */
static inline int view_planar_reflection(const View *view, const Camera *camera, float plane_z,
                                         View *reflected, Camera *eye) {
    if (camera->pos[2] <= plane_z + 1) return 0;
    *eye = *camera;
    *reflected = *view;
    eye->pos[2] = 2 * plane_z - camera->pos[2];
    reflected->right[2] = -view->right[2];
    reflected->up[2] = -view->up[2];
    reflected->forward[2] = -view->forward[2];
    const float top_ray = reflected->forward[2] + fabsf(reflected->right[2]) / view->sx +
                          fabsf(reflected->up[2]) / view->sy;
    if (top_ray <= .001f) return 0;
    const float k = 1 / top_ray;
    float *m = reflected->matrix;
    for (int i = 0; i < 4; i++) {
        m[12 + i] += 2 * plane_z * m[8 + i];
        m[8 + i] = -m[8 + i];
    }
    /* depth numerator = W - k*(world Z - plane). At the highest frustum ray, depth tends to zero at infinity. */
    for (int i = 0; i < 4; i++) m[i * 4 + 2] = m[i * 4 + 3];
    m[10] -= k;
    m[14] += k * plane_z;
    return 1;
}

/* view preceded by a row-vector 4x3 model matrix. */
static inline void model_view_matrix(const float model[12], const float view[16], float out[16]) {
    for (int r = 0; r < 4; r++) {
        const float a = model[r * 3], b = model[r * 3 + 1], c = model[r * 3 + 2], w = r == 3 ? 1.0f : 0.0f;
        for (int k = 0; k < 4; k++) out[r * 4 + k] = a * view[k] + b * view[4 + k] + c * view[8 + k] + w * view[12 + k];
    }
}

/* Horizontal framing requested by a zone for a given follow target. */
static inline float camera_zone_target_flags(const CameraZone *q, int flags, float target) {
    const float half_width=PLAY_CAMERA_DISTANCE/VIEW_SX;
    float lo=q->box[0]+half_width, hi=q->box[2]-half_width;
    /* The two nested start-area volumes mark the playable left boundary, not a
       screen-edge coordinate on the foreground ring. Adding half the view width
       here forces the ring out of frame. Keep the start wall clamp without that margin. */
    if(q==&tutorial_camera_zones[0] || q==&tutorial_camera_zones[30]) lo=q->box[0];
    if(q==&tutorial_camera_zones[31] || q==&tutorial_camera_zones[14]) hi=63163.6f-half_width;
    if((flags&3)==3 && lo>hi) lo=hi=(q->box[0]+q->box[2])*0.5f;
    if(flags&1)target=fmaxf(target,lo);
    if(flags&2)target=fminf(target,hi);
    return target;
}

static inline float camera_zone_target(const CameraZone *q, float target) {
    return camera_zone_target_flags(q, q->flags, target);
}

/* Side-on game camera following a point on the gameplay plane. */
static inline float camera_look_axis(float axis) {
    const float magnitude = fminf(fabsf(axis), 1.0f);
    if (magnitude <= PLAY_CAMERA_LOOK_DEADZONE) return 0.0f;
    return copysignf((magnitude - PLAY_CAMERA_LOOK_DEADZONE) / (1.0f - PLAY_CAMERA_LOOK_DEADZONE), axis);
}

static inline void camera_follow_look(Camera *c, float plane_x, float y, float z, int facing,
                                      float horizontal, float vertical, float dt) {
     int selected = -1;
    int selected_priority = 0, selected_event = 0;
     float area = 1e30f;
     const int table = c->tutorial_limits && !c->zones;
     const CameraZone *zones = table ? tutorial_camera_zones : c->zones;
     unsigned zone_count = table ? sizeof(tutorial_camera_zones) / sizeof(tutorial_camera_zones[0]) :
                           c->zones ? c->zone_count : 0;
    if (zone_count > CAMERA_ZONE_MAX) zone_count = CAMERA_ZONE_MAX;
    unsigned char touched[CAMERA_ZONE_MAX];
    int keys[CAMERA_ZONE_MAX];
    float areas[CAMERA_ZONE_MAX];
    const float centre_z = z + CAMERA_PAWN_HALF_HEIGHT;
     for (unsigned i=0;i<zone_count;i++) {
          const CameraZone *q=&zones[i];
        touched[i] = 0;
        if (i < 64 && (c->removed_zones >> i & 1)) continue;
        const int moving = !!(q->flags & CAMERA_ZONE_HIGHWAY_SCROLL);
        if (moving && !(c->limit_events & CAMERA_ZONE_HIGHWAY_SCROLL)) continue;
        if (q->flags & c->limit_events & CAMERA_ZONE_REMOVABLE) continue;
        const float offset_y = moving ? c->zone_offset_y : 0;
          const int event = !!(q->flags & c->limit_events & CAMERA_ZONE_HIGHWAY_EVENTS);
          const float entry_y = event ? y + PLAY_CAMERA_LOOKAHEAD * (float)facing : y;
        const int pawn_touch = i < 64 && (c->pawn_touch_zones >> i & 1);
        const float radius = pawn_touch ? CAMERA_PAWN_RADIUS : 0.0f;
        const float half_height = pawn_touch ? CAMERA_PAWN_HALF_HEIGHT : 0.0f;
        const float left = q->box[0] + offset_y - radius;
        if (!(i < 64 && (c->held_zones >> i & 1)) &&
            ((y < left && entry_y < left) || y - radius > q->box[2] + offset_y ||
             centre_z + half_height < q->box[1] || centre_z - half_height > q->box[3])) continue;
          const int priority = event && (q->flags & CAMERA_ZONE_HIGHWAY_TUNNEL) ? 1 :
                               table ? q->priority : camera_zone_priority(c, i);
          const float a=(q->box[2]-q->box[0])*(q->box[3]-q->box[1]);
        touched[i] = 1, keys[i] = priority * 2 + event, areas[i] = a;
          if(selected<0 || priority>selected_priority ||
              (priority==selected_priority && (event>selected_event || (event==selected_event && a<area)))) {
              selected=(int)i;area=a;selected_priority=priority;selected_event=event;
          }
     }
    if (!table) {
        /* MN9PlayerPawn Add/RemoveCameraLimits: a touched volume only takes over with a higher priority; leaving any
           volume falls back to the last one touched (then the highest priority wins). Equal priorities keep the
           current volume, whatever its size. */
        if (c->touch_zones != zones || dt >= 10) c->touch_zones = zones, c->touch_count = 0, c->touch_current = -1;
        int removed = 0;
        for (int k = 0; k < c->touch_count;)
            if (c->touch[k] >= zone_count || !touched[c->touch[k]]) {
                memmove(c->touch + k, c->touch + k + 1, (size_t)(c->touch_count - k - 1) * sizeof(c->touch[0]));
                c->touch_count--, removed = 1;
            } else k++;
        if (removed) c->touch_current = c->touch_count ? c->touch[c->touch_count - 1] : -1;
        for (;;) {  /* newly touched volumes, the best first when several arrive at once */
            int best = -1;
            for (unsigned i = 0; i < zone_count; i++) {
                if (!touched[i]) continue;
                int listed = 0;
                for (int k = 0; k < c->touch_count && !listed; k++) listed = c->touch[k] == i;
                if (!listed && (best < 0 || keys[i] > keys[best] || (keys[i] == keys[best] && areas[i] < areas[best])))
                    best = (int)i;
            }
            if (best < 0 || c->touch_count >= CAMERA_TOUCH_MAX) break;
            c->touch[c->touch_count++] = (unsigned char)best;
            if (c->touch_count == 1 || c->touch_current < 0) c->touch_current = best;
        }
        for (int k = 0; k < c->touch_count; k++)
            if (keys[c->touch[k]] > keys[c->touch_current]) c->touch_current = c->touch[k], k = -1;
        selected = c->touch_count ? c->touch_current : -1;
        selected_event = selected >= 0 && (keys[selected] & 1);
    }
    /* MN9CameraSideScrolling: the pawn centre + CameraOffset (-2100, 0, 0) + the zone's CameraExtraOffset, looking
       along the zone's CameraExtraRotation (none outside zones). */
    const int framing = !table && zone_count && (zones[0].flags & CAMERA_ZONE_FRAMING);
    const int moving = selected >= 0 && (zones[selected].flags & CAMERA_ZONE_HIGHWAY_SCROLL);
    const float *view = framing && selected >= 0 ? zones[selected].view : NULL;
    const float distance = c->follow_distance > 0 ? c->follow_distance :
                           PLAY_CAMERA_DISTANCE - (view ? view[0] : 0.0f);
    const float height = framing ? 64.0f + (view ? view[1] : 0.0f) : PLAY_CAMERA_HEIGHT;
    const float pitch = framing ? (view ? view[2] : 0.0f) : PLAY_CAMERA_PITCH;
    float target[3] = {plane_x - distance,
                       y + PLAY_CAMERA_LOOKAHEAD * (float)facing + camera_look_axis(horizontal) * PLAY_CAMERA_LOOK_HORIZONTAL,
                       z + height + camera_look_axis(vertical) * PLAY_CAMERA_LOOK_VERTICAL};
    const float follow_height = z + height;
     float speed=6;
    /* MN9CameraSideScrolling rates: distance ZoomSpeed (2 outside volumes), height MoveSpeed while a limit or pin
       holds it else CameraRateZ 5, pitch RotationSpeed (1 outside volumes); limited moves at most SpeedClamp 55/frame. */
    float zoom_rate = framing ? 2.0f : 4.2f, height_rate = framing ? 5.0f : 4.2f, pitch_rate = framing ? 1.0f : 4.2f;
    float clamp_z = 1e30f;
     if(selected>=0) {
          const CameraZone *q=&zones[selected];
        if(table && selected==1)target[0]=plane_x-PLAY_BOSS_CAMERA_DISTANCE;
          const float follow_target=target[1];
          int flags = q->flags | (selected_event ? 1 : 0);
          if (selected<64&&((c->unlimited | c->released_zones)>>selected&1)) flags &= ~3;
          float limit[4] = {q->limit[0], q->limit[1], q->limit[2], q->limit[3]};
          if (moving) limit[0] += c->zone_offset_y, limit[2] += c->zone_offset_y;
          const int fallback = framing && (q->flags & CAMERA_ZONE_FALLBACK);
          /* AddLowerPriorityLimitsToCurrentLimits (the original keeps the borrowed limits on the volume) */
          for (unsigned i = 0; fallback && i < zone_count; i++) {
              const CameraZone *o = &zones[i];
              if (i < 64 && (c->removed_zones >> i & 1)) continue;
              if (o == q || camera_zone_priority(c, i) + 1 != camera_zone_priority(c, selected) ||
                  (o->flags & c->limit_events & CAMERA_ZONE_REMOVABLE) ||
                  y < o->box[0] || y > o->box[2] || z + 64 < o->box[1] || z + 64 > o->box[3]) continue;
              const int of = (i < 64 && ((c->unlimited | c->released_zones) >> i & 1)) ? o->flags & ~3 : o->flags;
              static const int bit[4] = {1, 4, 2, 8};  /* limit[] order: left, bottom, right, top */
              for (int k = 0; k < 4; k++)
                  if ((of & bit[k]) && !(flags & bit[k])) flags |= bit[k], limit[k] = o->limit[k];
          }
          const float half_height = (plane_x - target[0]) / VIEW_SY;
          if (framing) {
              /* UpdateLimits / UpdateCameraGoal: the view edges at the volume's near face, VTestAngle = FOV / 1.725 / 2
                 tilted by the pitch, HTestAngle = FOV / 2; the right and top limits are checked first. */
              const float vtest = 47.0f * 0.017453f / 1.725f / 2.0f;
              /* ForceZoom: the camera backs off until the view spans the limit box at its near face. */
              const int zoom_y = q->force_zoom == 2 && (flags & 3) == 3, zoom_z = q->force_zoom == 1 && (flags & 12) == 12;
              if (zoom_y) target[0] = q->view[3] - (limit[2] - limit[0]) * VIEW_SX * 0.5f;
              else if (zoom_z && moving) {
                  const float distance_to_volume = c->distance_to_volume_valid ? c->distance_to_volume : c->pos[0] - q->view[3];
                  const float span = fabsf(tanf(vtest + pitch) * distance_to_volume) +
                                     fabsf(tanf(vtest - pitch) * distance_to_volume);
                  if (span > 1) target[0] = (distance_to_volume + q->view[3]) * (limit[3] - limit[1]) / span;
              } else if (zoom_z)
                  target[0] = q->view[3] - (limit[3] - limit[1]) / (tanf(vtest + pitch) + tanf(vtest - pitch));
              c->distance_to_volume = c->pos[0] - q->view[3];
              c->distance_to_volume_valid = 1;
              /* UpdateLimits: DistanceToVolume from CameraLocationOld, the test angles tilted by CameraRotationOld */
              const float from_x = fallback ? c->pos[0] : target[0], tilt = fallback ? c->pitch : pitch;
              const float d = q->view[3] - from_x > 1.0f ? q->view[3] - from_x : plane_x - from_x;
              const float max_y = limit[2] - d / VIEW_SX, min_y = limit[0] + d / VIEW_SX;
              if (zoom_y || ((flags & CAMERA_ZONE_CENTER_Y) && (moving || min_y > max_y)))
                  target[1] = (max_y + min_y) * 0.5f;
              else if ((flags & 2) && target[1] >= max_y) target[1] = max_y;
              else if ((flags & 1) && target[1] <= min_y) target[1] = min_y;
              if (selected_event && y < limit[0]) target[1] = fminf(target[1], follow_target);
              const float max_z = limit[3] - d * tanf(vtest + tilt), min_z = limit[1] + d * tanf(vtest - tilt);
              const float free_z = target[2];
              /* CameraTooTallPriority pins the height (whatever the limit flags) unless NoneZ. */
              if (zoom_z || q->too_tall == 1) target[2] = (max_z + min_z) * 0.5f;
              else if (q->too_tall == 2) target[2] = min_z;
              else if (q->too_tall == 3) target[2] = max_z;
              else if ((flags & 8) && target[2] >= max_z) target[2] = max_z;
              else if ((flags & 4) && target[2] <= min_z) target[2] = min_z;
              if (q->zoom_speed > 0) zoom_rate = q->zoom_speed;
              if (q->rotation_speed > 0) pitch_rate = q->rotation_speed;
              if (target[2] != free_z) height_rate = q->speed, clamp_z = 55.0f * 60.0f;
          } else {
              target[1]=camera_zone_target_flags(q,flags,follow_target);
              if (q->flags & 4) target[2] = fmaxf(target[2], fminf(follow_height, q->box[1] + half_height));
              if (q->flags & 8) target[2] = fminf(target[2], fmaxf(follow_height, q->box[3] - half_height));
          }
          speed=q->speed;
             /* A camera-limit volume is a framing constraint, not an authored cut.
                 Never write the camera position just because the selected zone changed. */
     }
      /* The entrance is a level boundary, not a temporary zone override. Turning
          around or leaving the high-priority start volume must not expose behind it.
          Clamp the target, not the current position, to preserve smooth re-entry. */
      if(table)target[1]=fmaxf(target[1],TUTORIAL_CAMERA_LEFT);
      c->zone=selected+1;
    const float k = moving ? fminf(1, fmaxf(0, dt * speed)) : 1.0f - expf(-dt * speed);
    const float rate_k[3] = {moving ? fminf(1, fmaxf(0, dt * zoom_rate)) : 1.0f - expf(-dt * zoom_rate), k,
                            moving ? fminf(1, fmaxf(0, dt * height_rate)) : 1.0f - expf(-dt * height_rate)};
    const float max_step[3] = {1e30f, moving ? 55.0f : (framing ? 55.0f * 60.0f : PLAY_CAMERA_MAX_SPEED) * fmaxf(dt, 0),
                               moving ? 55.0f : clamp_z * fmaxf(dt, 0)};
    for (int i = 0; i < 3; i++) {
        float step = (target[i] - c->pos[i]) * rate_k[i];
        /* Also bound catch-up when a narrow/overlapping volume changes the target
           by a large amount. The explicit dt=10 initialization still reaches it. */
        if (dt < 10) step = fmaxf(-max_step[i], fminf(max_step[i], step));
        c->pos[i]+=step;
    }
    c->yaw = 0.0f;
    c->pitch = framing ? c->pitch + (pitch - c->pitch) *
        (moving ? fminf(1, fmaxf(0, dt * pitch_rate)) : dt >= 10 ? 1.0f : 1.0f - expf(-dt * pitch_rate)) : pitch;
}

static inline void camera_follow(Camera *c, float plane_x, float y, float z, int facing, float dt) {
    camera_follow_look(c, plane_x, y, z, facing, 0.0f, 0.0f, dt);
}

/* Tutorial scripts name zones by their tutorial_camera_zones index; map such a mask onto the loaded zones (the same
   MN9CameraLimits volume = the same box). */
static inline uint64_t camera_tutorial_mask(const Camera *c, uint64_t mask) {
    if (!c->zones) return mask;
    uint64_t out = 0;
    for (unsigned i = 0; i < sizeof(tutorial_camera_zones) / sizeof(tutorial_camera_zones[0]) && i < 64; i++) {
        if (!(mask >> i & 1)) continue;
        const float *b = tutorial_camera_zones[i].box;
        for (unsigned j = 0; j < c->zone_count && j < 64; j++) {
            const float *z = c->zones[j].box;
            if (fabsf(z[0] - b[0]) < 1 && fabsf(z[1] - b[1]) < 1 && fabsf(z[2] - b[2]) < 1 && fabsf(z[3] - b[3]) < 1)
                out |= 1ull << j;
        }
    }
    return out;
}

/* Cut straight to the follow position (respawn at a checkpoint): no speed limit, no easing. */
static inline void camera_snap(Camera *c, float plane_x, float y, float z, int facing) {
    camera_follow(c, plane_x, y, z, facing, 1000.0f);
}

/* Sphere against the view frustum (and draw distance). Nonzero if visible. */
static inline int view_visible(const View *v, const Camera *c, const float center[3], float radius) {
    const float d[3] = {center[0] - c->pos[0], center[1] - c->pos[1], center[2] - c->pos[2]};
    const float x = d[0] * v->right[0] + d[1] * v->right[1] + d[2] * v->right[2];
    const float y = d[0] * v->up[0] + d[1] * v->up[1] + d[2] * v->up[2];
    const float z = d[0] * v->forward[0] + d[1] * v->forward[1] + d[2] * v->forward[2];
    if (z < VIEW_NEAR - radius) return 0;
    if (c->draw_distance > 0 && z - radius > c->draw_distance) return 0;
    if (fabsf(x) * v->sx - z > radius * sqrtf(1.0f + v->sx * v->sx)) return 0;
    if (fabsf(y) * v->sy - z > radius * sqrtf(1.0f + v->sy * v->sy)) return 0;
    return 1;
}

static inline int view_bounds_visible(const View *view, const Camera *camera, const LevelBounds *bounds) {
    for (int plane = 0; plane < 6; plane++) {
        if (plane == 5 && camera->draw_distance <= 0.0f) continue;
        float distance = plane == 4 ? -VIEW_NEAR : plane == 5 ? camera->draw_distance : 0.0f;
        for (int axis = 0; axis < 3; axis++) {
            float normal = view->forward[axis];
            if (plane < 2) normal += (plane ? -1.0f : 1.0f) * view->sx * view->right[axis];
            else if (plane < 4) normal += (plane == 3 ? -1.0f : 1.0f) * view->sy * view->up[axis];
            else if (plane == 5) normal = -normal;
            distance += normal * ((normal >= 0.0f ? bounds->max[axis] : bounds->min[axis]) - camera->pos[axis]);
        }
        if (distance < -0.1f) return 0;
    }
    return 1;
}

static inline int view_batch_visible(const View *view, const Camera *camera, const Level *level, uint32_t batch) {
    const LevelBatch *draw = &level->batches[batch];
    if (!view_visible(view, camera, draw->center, draw->radius)) return 0;
    if (!level->batch_bounds || !draw->vertex_count || (level->batch_mover && level->batch_mover[batch] >= 0)) return 1;
    return view_bounds_visible(view, camera, &level->batch_bounds[batch]);
}

/* Nonzero if the whole sphere is inside the view frustum (and draw distance). */
static inline int view_inside(const View *v, const Camera *c, const float center[3], float radius) {
    const float d[3] = {center[0] - c->pos[0], center[1] - c->pos[1], center[2] - c->pos[2]};
    const float x = d[0] * v->right[0] + d[1] * v->right[1] + d[2] * v->right[2];
    const float y = d[0] * v->up[0] + d[1] * v->up[1] + d[2] * v->up[2];
    const float z = d[0] * v->forward[0] + d[1] * v->forward[1] + d[2] * v->forward[2];
    if (z - radius < VIEW_NEAR) return 0;
    if (c->draw_distance > 0 && z + radius > c->draw_distance) return 0;
    if (fabsf(x) * v->sx - z > -radius * sqrtf(1.0f + v->sx * v->sx)) return 0;
    if (fabsf(y) * v->sy - z > -radius * sqrtf(1.0f + v->sy * v->sy)) return 0;
    return 1;
}

/* Sets level->cluster_bits for every batch whose cluster sphere may be in view (a superset of the visible batches)
   and level->cluster_inside for those whose cluster sphere is wholly in view (visible without a batch test).
   Returns 0 when the level has no clusters. */
static inline int view_mark_clusters(const View *view, const Camera *camera, const Level *level) {
    if (!level->clusters) return 0;
    memset(level->cluster_bits, 0, (level->batch_count + 31) / 32 * sizeof(*level->cluster_bits));
    memset(level->cluster_inside, 0, (level->batch_count + 31) / 32 * sizeof(*level->cluster_inside));
    for (uint32_t k = 0; k < level->cluster_count; k++) {
        const LevelCluster *cluster = &level->clusters[k];
        if (cluster->radius >= 0.0f && !view_visible(view, camera, cluster->center, cluster->radius)) continue;
        const int inside = cluster->radius >= 0.0f && view_inside(view, camera, cluster->center, cluster->radius);
        for (uint32_t i = cluster->first; i < cluster->first + cluster->count; i++) {
            const uint32_t batch = level->cluster_batches[i];
            level->cluster_bits[batch >> 5] |= 1u << (batch & 31);
            if (inside) level->cluster_inside[batch >> 5] |= 1u << (batch & 31);
        }
    }
    return 1;
}

/* Blended batches write no depth, so they must draw far to near (insertion sort: short, mostly ordered lists). */
static inline void sort_far_to_near(const LevelBatch *batches, const View *v, const Camera *c, uint32_t *idx, uint32_t n) {
    for (uint32_t i = 1; i < n; i++) {
        const uint32_t k = idx[i];
        const float *p = batches[k].center;
        const float d = (p[0] - c->pos[0]) * v->forward[0] + (p[1] - c->pos[1]) * v->forward[1] +
                        (p[2] - c->pos[2]) * v->forward[2];
        uint32_t j = i;
        for (; j > 0; j--) {
            const float *q = batches[idx[j - 1]].center;
            if ((q[0] - c->pos[0]) * v->forward[0] + (q[1] - c->pos[1]) * v->forward[1] +
                (q[2] - c->pos[2]) * v->forward[2] >= d) break;
            idx[j] = idx[j - 1];
        }
        idx[j] = k;
    }
}
static inline void camera_update(Camera *c, const float move[3], const float look[2], float speed, float dt) {
    c->yaw += look[0] * 1.8f * dt;
    c->pitch += look[1] * 1.4f * dt;
    if (c->pitch > 1.5f) c->pitch = 1.5f;
    if (c->pitch < -1.5f) c->pitch = -1.5f;
    const float cy = cosf(c->yaw), sy = sinf(c->yaw), cp = cosf(c->pitch), sp = sinf(c->pitch);
    const float f[3] = {cp * cy, cp * sy, sp}, r[3] = {-sy, cy, 0.0f};
    for (int k = 0; k < 3; k++)
        c->pos[k] += (f[k] * move[0] + r[k] * move[1] + (k == 2 ? move[2] : 0.0f)) * speed * dt;
}

typedef struct {
    unsigned draws, batches, triangles;
} FrameStats;

#endif
