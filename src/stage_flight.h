#ifndef MN9_STAGE_FLIGHT_H
#define MN9_STAGE_FLIGHT_H

#include "highway.h"

typedef struct {
    float time, x, y, z, pitch, yaw;
} StageFlightKey;

#define STAGE_FLIGHT_DEG (.01745329252f)

static inline StageFlightKey stage_flight_sample(const StageFlightKey *keys, unsigned count, float t) {
    unsigned i = 0;
    while (i + 2 < count && t >= keys[i + 1].time) i++;
    const StageFlightKey a = keys[i], b = keys[i + 1];
    const float u = fminf(1, fmaxf(0, (t - a.time) / (b.time - a.time)));
    return (StageFlightKey){t, a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u,
                            a.pitch + (b.pitch - a.pitch) * u, a.yaw + (b.yaw - a.yaw) * u};
}

#define STAGE_FLIGHT_SAMPLE(keys, time) stage_flight_sample(keys, sizeof(keys) / sizeof((keys)[0]), time)

static inline void stage_flight_model(StageFlightKey k, const float origin[3], float roll, float model[12]) {
    const float angles[] = {roll * STAGE_FLIGHT_DEG, k.pitch * STAGE_FLIGHT_DEG, k.yaw * STAGE_FLIGHT_DEG};
    highway_demo_rotation(angles, model);
    model[9] = origin[0] + k.x;
    model[10] = origin[1] + k.y;
    model[11] = origin[2] + k.z;
}

static inline void stage_aviator_skin(const Character *c, const AnimLayer *layer, float overlay_time, float skin[][12]) {
    const AnimLayer overlays[] = {{character_clip(c, "Bs06_propeller"), overlay_time, 1},
                                  {character_clip(c, "Bs06_JetRotation"), overlay_time, 1}};
    const float weights[] = {1, 1};
    const uint8_t masks[] = {1, 2};
    character_pose_layers(c, NULL, layer, 1, overlays, weights, masks, 2, skin);
}

#endif
