#ifndef MN9_HIGHWAY_H
#define MN9_HIGHWAY_H
#include <math.h>
#include <string.h>
#include "file_io.h"
#include "audio.h"
#include "player.h"
#include "enemy.h"
#include "crate.h"
#include "particles.h"
#include "stage_dialogue.h"
#include "viewer.h"

#define HIGHWAY_MAX_MOVERS 128
#define HIGHWAY_CAR_LOOPS 7
#define HIGHWAY_CAR_KEYS 16
#define HIGHWAY_TRAFFIC_LANES 5
#define HIGHWAY_SHAKES 2
#define HIGHWAY_SHAKE_KEYS 16
typedef struct {
    int floating, enabled, limit, link;
    int boss_cut, traffic, scripted;
    int active;
    float area[2];
    float values[12];
    float strength;
} HighwayMotion;

typedef struct {
    float trigger[4];
    float bounds[4];
    float duration, distance;
    float helper_time, cut_time;
    float walls[2][4];
    int has_walls;
    float time;
    int active, finished;
} HighwayScroll;

typedef struct {
    int state, wave, slots[5];
    unsigned spawned;
    float time, elapsed, spawned_at[5];
} HighwayBattle;

#define HIGHWAY_BATTLE_TYPES ((1ull << ENEMY_ZK01) | (1ull << ENEMY_ZK05) | (1ull << ENEMY_ZK06) | \
                             (1ull << ENEMY_DRUM) | (1ull << ENEMY_ZK28) | (1ull << ENEMY_ZK29))

typedef struct {
    int state;
    unsigned pending, spawned, killed;
    int slots[15];
    float time, due[15];
} HighwayTimedBattle;

typedef struct {
    int movers[5], count, current, last;
    unsigned random;
    float wait;
} HighwayTraffic;

/* SubSeq_CallWarningShakeCar: a burning car swerves past after the sunset fade-in, then is destroyed. */
typedef struct {
    int mover, hidden;
    float start, end;
    unsigned count;
    float keys[HIGHWAY_SHAKE_KEYS][7];  /* time, relative position, roll/pitch/yaw degrees */
} HighwayShake;

typedef struct {
    float time, value[3], arrive[3], leave[3];
    uint32_t mode;
} HighwayCarKey;

typedef struct {
    int mover, deck, forced, started;
    float duration, time;
    uint32_t count;
    HighwayCarKey keys[HIGHWAY_CAR_KEYS];
} HighwayCarLoop;

typedef struct {
    char clip[32];
    float start, offset, rate;
    uint32_t loop;
} HighwayDemoAnim;

typedef struct {
    float time;
    uint32_t kind;
} HighwayDemoEvent;

typedef struct {
    float start, end, position[3], rotation[3];
    HighwayCarLoop translation, angles;
    uint32_t animation_count, event_count;
    HighwayDemoAnim animations[16];
    HighwayDemoEvent events[16];
    int cut, cut_done, cut_fx_done;
    unsigned explode_done;  /* bit0 near, bit1 far CarBreakAfterExplode fired */
    unsigned presentation_done;
} HighwayDemoScene;

typedef struct {
    unsigned scene;
    float yaw;
    HighwayCarLoop translation;
} HighwayRide;

typedef struct {
    unsigned scene, asset;
    float start, duration, destroy_time, offset[3], rotation[3];
    HighwayDemoAnim animations[2];
    float explode[2];  /* NearCarExplode / FarCarExplode times in the cut Matinee, -1 none */
} HighwayCut;

static const float highway_timed_walls[2][4] = {
    {8175.5810546875f,-1063.152100f,8431.5810546875f,3936.847900f},
    {10230.46875f,-1058.990356f,10486.46875f,3941.009644f}
};
/* SubSeq_AreaChange trigger cylinders (Y centres, radius 118.125): rain -> tunnel, tunnel -> sunset. */
static const float highway_area_triggers[2] = {33460.0625f, 51622.1640625f};
static const float highway_area_destinations[2] = {33048.0f, 51128.171875f};
enum { HIGHWAY_CHECKPOINT_TUNNEL = -2, HIGHWAY_CHECKPOINT_SUNSET = -3 };
static const float highway_battle_trigger[4] = {47873.37890625f, 109.418457f, 48109.62890625f, 2668.793457f};
/* SubSeq_CarBreakAfterExplode spawn points InterpActor_6 (near lane) and InterpActor_32 (far lane); both ride the
   forced-scroll Volume group, so they move with the scroll walls. */
static const float highway_explode_points[2][3] = {{-676.9999389648438f, 53138.9921875f, 93},
                                                   {667, 52914.9921875f, 93}};

typedef struct {
    unsigned count;
    int support;
    float landing_speed;
    float furthest_y;
    HighwayScroll scroll;
    HighwayBattle battle;
    HighwayTimedBattle timed;
    HighwayTraffic traffic[HIGHWAY_TRAFFIC_LANES];
    int traffic_stopped;
    unsigned car_count;
    HighwayCarLoop cars[HIGHWAY_CAR_LOOPS];
    unsigned demo_count;
    int demo_cancelled;
    unsigned transition_done;
    int transition;
    int checkpoint_pending;
    float transition_time;
    int transition_message, transition_seen, message_busy;
    int message_open;  /* set by the frame loop: stage_dialogue_open */
    int input_lock, dialogue_hold;
    float transition_wait;
    unsigned shake_count;
    int shake_state;
    float shake_time;
    uint32_t shake_fx[HIGHWAY_SHAKES];
    HighwayShake shakes[HIGHWAY_SHAKES];
    int intro_state, intro_message;
    float intro_time, intro_phase_time, intro_exit_time;
    int intro_leaving;
    float intro_departure_time, intro_camera_time;
    int intro_walking;
    float intro_walk_time;
    unsigned reward_events;
    unsigned dialogue_events;
    GameRumbleCue demo_rumble;
    int dialogue_started[2];
    HighwayDemoScene demos[4];
    unsigned ride_count;
    HighwayRide rides[6];
    unsigned cut_count;
    HighwayCut cuts[8];
    unsigned helper_count;
    int helper_enabled, helper_started, helper_second_started, helper_truck;
    unsigned helper_events;
    uint32_t helper_fx[5];
    float helper_trigger[4], helper_time;
    HighwayDemoScene helpers[3];
    int appear_fx;  /* bs07_AppearSlash until SetBossReady (0: none) */
    float player_boxes[CRATE_MAX + CRATE_WALLS + 2][4];
    HighwayMotion motion[HIGHWAY_MAX_MOVERS];
} Highway;

static inline int highway_vehicle_parse(Highway *highway, const Level *level,
                                        const uint8_t *data, size_t size) {
    uint32_t version = 0, count = 0;
    if (!data || size < 12 || memcmp(data, "MN9V", 4)) return -1;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version != 1 || !count || count > HIGHWAY_CAR_LOOPS) return -1;
    HighwayCarLoop tracks[HIGHWAY_CAR_LOOPS] = {0};
    size_t offset = 12;
    for (unsigned index = 0; index < count; index++) {
        if (size - offset < 76) return -1;
        const uint8_t *record = data + offset;
        char mover[33] = {0}, deck[33] = {0};
        memcpy(mover, record, 32);
        memcpy(deck, record + 32, 32);
        HighwayCarLoop *track = &tracks[index];
        track->mover = level_mover_find(level, mover);
        track->deck = level_mover_find(level, deck);
        memcpy(&track->forced, record + 64, 4);
        memcpy(&track->duration, record + 68, 4);
        memcpy(&track->count, record + 72, 4);
        if ((mover[0] && track->mover < 0) || track->deck < 0 || track->mover == track->deck ||
            (track->mover >= 0 && (unsigned)track->mover >= highway->count) ||
            (unsigned)track->deck >= highway->count || !highway->motion[track->deck].floating ||
            (track->mover >= 0 && highway->motion[track->mover].floating) ||
            (track->forced != 0 && track->forced != 1) || !(track->duration > 0 && track->duration <= 3600) ||
            !track->count || track->count > HIGHWAY_CAR_KEYS) return -1;
        for (unsigned previous = 0; previous < index; previous++)
            if ((track->mover >= 0 && tracks[previous].mover == track->mover) ||
                tracks[previous].deck == track->deck) return -1;
        offset += 76;
        if (size - offset < (size_t)track->count * 44) return -1;
        for (unsigned key = 0; key < track->count; key++) {
            HighwayCarKey *point = &track->keys[key];
            memcpy(point, data + offset, 44);
            offset += 44;
            if (!(point->time >= 0 && point->time <= 3600) || point->mode > 2 ||
                (!key && point->time != 0) || (key && point->time <= track->keys[key - 1].time)) return -1;
            for (int axis = 0; axis < 3; axis++)
                if (!(point->value[axis] >= -100000 && point->value[axis] <= 100000 &&
                      point->arrive[axis] >= -100000 && point->arrive[axis] <= 100000 &&
                      point->leave[axis] >= -100000 && point->leave[axis] <= 100000)) return -1;
        }
    }
    if (offset != size) return -1;
    for (unsigned index = 0; index < highway->count; index++) highway->motion[index].scripted = 0;
    memcpy(highway->cars, tracks, sizeof(tracks));
    highway->car_count = count;
    for (unsigned index = 0; index < count; index++)
        highway->motion[tracks[index].mover >= 0 ? tracks[index].mover : tracks[index].deck].scripted = 1;
    return 0;
}

static inline float highway_car_curve(const HighwayCarLoop *track, float time, int axis) {
    unsigned next = 1;
    while (next < track->count && track->keys[next].time <= time) next++;
    const HighwayCarKey *first = &track->keys[next - 1];
    if (next == track->count || first->mode == 0) return first->value[axis];
    const HighwayCarKey *last = &track->keys[next];
    const float duration = last->time - first->time;
    const float fraction = fmaxf(0, fminf(1, (time - first->time) / duration));
    if (first->mode == 1) return first->value[axis] + (last->value[axis] - first->value[axis]) * fraction;
    const float squared = fraction * fraction, cubed = squared * fraction;
    return (2 * cubed - 3 * squared + 1) * first->value[axis] +
           (cubed - 2 * squared + fraction) * duration * first->leave[axis] +
           (-2 * cubed + 3 * squared) * last->value[axis] +
           (cubed - squared) * duration * last->arrive[axis];
}

static inline int highway_ride_parse(Highway *highway, const Level *level, const uint8_t *data, size_t size) {
    uint32_t version = 0, count = 0;
    if (!data || size < 12 || memcmp(data, "MN9R", 4)) return -1;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version != 1 || count != 6 || highway->demo_count != 4) return -1;
    HighwayRide rides[6] = {0};
    size_t offset = 12;
    for (unsigned index = 0; index < count; index++) {
        if (size - offset < 44) return -1;
        HighwayRide *ride = &rides[index];
        HighwayCarLoop *track = &ride->translation;
        char name[33] = {0};
        memcpy(name, data + offset, 32);
        memcpy(&ride->scene, data + offset + 32, 4);
        memcpy(&track->count, data + offset + 36, 4);
        memcpy(&ride->yaw, data + offset + 40, 4);
        track->mover = level_mover_find(level, name);
        if (track->mover < 0 || (unsigned)track->mover >= highway->count ||
            highway->motion[track->mover].floating || highway->motion[track->mover].boss_cut ||
            ride->scene >= highway->demo_count || !track->count || track->count > HIGHWAY_CAR_KEYS ||
            !(ride->yaw >= -6.284f && ride->yaw <= 6.284f)) return -1;
        for (unsigned previous = 0; previous < index; previous++)
            if (rides[previous].translation.mover == track->mover) return -1;
        offset += 44;
        if (size - offset < (size_t)track->count * 44) return -1;
        for (unsigned key = 0; key < track->count; key++) {
            HighwayCarKey *point = &track->keys[key];
            memcpy(point, data + offset, 44);
            offset += 44;
            if (!(point->time >= 0 && point->time <= 90) || point->mode > 2 ||
                (key && point->time <= track->keys[key - 1].time)) return -1;
            for (int axis = 0; axis < 3; axis++)
                if (!(point->value[axis] >= -100000 && point->value[axis] <= 100000 &&
                      point->arrive[axis] >= -100000 && point->arrive[axis] <= 100000 &&
                      point->leave[axis] >= -100000 && point->leave[axis] <= 100000)) return -1;
        }
        track->duration = track->keys[track->count - 1].time;
    }
    if (offset != size) return -1;
    memcpy(highway->rides, rides, sizeof(rides));
    highway->ride_count = count;
    for (unsigned index = 0; index < count; index++)
        highway->motion[rides[index].translation.mover].scripted = 1;
    return 0;
}

static inline void highway_ride_tick(const Highway *highway, Level *level, const Player *player, float dt) {
    if (dt <= 0 || (!highway->demo_cancelled &&
        (player->dead_time > 0 || player->hidden || player->demo))) return;
    for (unsigned index = 0; index < highway->ride_count; index++) {
        const HighwayRide *ride = &highway->rides[index];
        const HighwayCarLoop *track = &ride->translation;
        LevelMoverState *state = &level->mover_state[track->mover];
        const float elapsed = highway->scroll.time - highway->scroll.cut_time - highway->demos[ride->scene].start;
        state->hidden = state->destroyed = highway->demo_cancelled || highway->scroll.time <= 0 ||
                                           elapsed < 0 || elapsed > track->duration;
        if (state->hidden) continue;
        float delta[3];
        for (int axis = 0; axis < 3; axis++)
            delta[axis] = highway_car_curve(track, elapsed, axis) - track->keys[0].value[axis];
        const float cosine = cosf(ride->yaw), sine = sinf(ride->yaw);
        state->offset[0] = delta[0] * cosine - delta[1] * sine;
        state->offset[1] = delta[0] * sine + delta[1] * cosine;
        state->offset[2] = delta[2];
    }
}

static inline int highway_shake_parse(Highway *highway, const Level *level, unsigned movers,
                                      const uint8_t *data, size_t size) {
    uint32_t count = 0;
    if (size < 4) return -1;
    memcpy(&count, data, 4);
    if (count > HIGHWAY_SHAKES) return -1;
    HighwayShake shakes[HIGHWAY_SHAKES] = {0};
    size_t offset = 4;
    for (unsigned index = 0; index < count; index++) {
        if (size - offset < 48) return -1;
        HighwayShake *shake = &shakes[index];
        char name[33] = {0};
        int32_t hidden = 0;
        memcpy(name, data + offset, 32);
        memcpy(&hidden, data + offset + 32, 4);
        memcpy(&shake->start, data + offset + 36, 4);
        memcpy(&shake->end, data + offset + 40, 4);
        memcpy(&shake->count, data + offset + 44, 4);
        shake->mover = level_mover_find(level, name);
        shake->hidden = hidden;
        if (shake->mover < 0 || (unsigned)shake->mover >= movers || (hidden != 0 && hidden != 1) ||
            !(shake->start >= 0 && shake->start <= 60) || !(shake->end > shake->start && shake->end <= 60) ||
            shake->count < 2 || shake->count > HIGHWAY_SHAKE_KEYS) return -1;
        for (unsigned previous = 0; previous < index; previous++)
            if (shakes[previous].mover == shake->mover) return -1;
        offset += 48;
        if (size - offset < (size_t)shake->count * 28) return -1;
        memcpy(shake->keys, data + offset, (size_t)shake->count * 28);
        offset += (size_t)shake->count * 28;
        for (unsigned key = 0; key < shake->count; key++) {
            const float *values = shake->keys[key];
            if ((!key && values[0] != 0) || (key && !(values[0] > shake->keys[key - 1][0])) || values[0] > 60)
                return -1;
            for (int column = 1; column < 7; column++)
                if (!(values[column] >= -100000 && values[column] <= 100000)) return -1;
        }
    }
    if (offset != size) return -1;
    memcpy(highway->shakes, shakes, sizeof(shakes));
    highway->shake_count = count;
    for (unsigned index = 0; index < count; index++) highway->motion[shakes[index].mover].scripted = 1;
    return 0;
}

static inline float highway_shake_value(const HighwayShake *shake, float time, int column) {
    unsigned next = 1;
    while (next < shake->count && shake->keys[next][0] <= time) next++;
    if (next == shake->count) return shake->keys[next - 1][column];
    const float *first = shake->keys[next - 1], *last = shake->keys[next];
    const float fraction = fmaxf(0, fminf(1, (time - first[0]) / (last[0] - first[0])));
    return first[column] + (last[column] - first[column]) * fraction;
}

static inline void highway_shake_tick(Highway *highway, Level *level, float dt) {
    /* A restart beyond the sunset change skips the event (SubSeq_AreaChange teleports without Call_ShakeCar). */
    if (!highway->shake_state && (highway->transition_done & 2) && !highway->transition) {
        highway->shake_state = 2;
        highway->traffic_stopped = 1;
    }
    if (highway->shake_state == 1 && dt > 0) highway->shake_time += dt;
    int running = 0;
    for (unsigned index = 0; index < highway->shake_count; index++) {
        const HighwayShake *shake = &highway->shakes[index];
        LevelMoverState *state = &level->mover_state[shake->mover];
        const float elapsed = highway->shake_time - shake->start;
        if (highway->shake_state == 2 || (highway->shake_state == 1 && highway->shake_time >= shake->end)) {
            state->hidden = state->destroyed = 1;
            continue;
        }
        running = 1;
        if (!highway->shake_state || elapsed < 0) {
            if (shake->hidden) state->hidden = state->destroyed = 1;
            continue;
        }
        state->hidden = state->destroyed = 0;
        for (int axis = 0; axis < 3; axis++)
            state->offset[axis] = highway_shake_value(shake, elapsed, 1 + axis) - shake->keys[0][1 + axis];
        state->roll = .017453293f * (highway_shake_value(shake, elapsed, 4) - shake->keys[0][4]);
        state->pitch = .017453293f * (highway_shake_value(shake, elapsed, 5) - shake->keys[0][5]);
    }
    if (highway->shake_state == 1 && !running) highway->shake_state = 2;
}

static inline void highway_shake_effects(Highway *highway, const Level *level, EffectWorld *world) {
    for (unsigned index = 0; index < highway->shake_count; index++) {
        const HighwayShake *shake = &highway->shakes[index];
        const LevelMoverState *state = &level->mover_state[shake->mover];
        const float elapsed = highway->shake_time - shake->start;
        if (highway->shake_state != 1 || elapsed < 0 || state->hidden) {
            fx_kill(world, highway->shake_fx[index]);
            highway->shake_fx[index] = 0;
            continue;
        }
        float origin[3];
        for (int axis = 0; axis < 3; axis++) origin[axis] = level->movers[shake->mover].location[axis] + state->offset[axis];
        if (!fx_alive(world, highway->shake_fx[index]))
            highway->shake_fx[index] = fx_spawn(world, effects_find(world->lib, "eff_blaze_distant"), origin);
        fx_move(world, highway->shake_fx[index], origin);
    }
}

static inline int highway_demo_parse(Highway *highway, const Level *level, const uint8_t *data, size_t size) {
    uint32_t version = 0, count = 0;
    if (!data || size < 12 || memcmp(data, "MN9D", 4)) return -1;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version != 1 || count != 4) return -1;
    HighwayDemoScene scenes[4] = {0};
    size_t offset = 12;
    for (unsigned index = 0; index < count; index++) {
        if (size - offset < 80) return -1;
        HighwayDemoScene *scene = &scenes[index];
        float values[8];
        uint32_t counts[4];
        char cut[33] = {0};
        memcpy(values, data + offset, 32);
        memcpy(counts, data + offset + 32, 16);
        memcpy(cut, data + offset + 48, 32);
        offset += 80;
        for (int value = 0; value < 8; value++)
            if (!(values[value] >= -1e6f && values[value] <= 1e6f)) return -1;
        scene->start = values[0];
        scene->end = values[1];
        if (scene->start < 0 || scene->end <= 0 || scene->start + scene->end > 90 ||
            (!index && scene->start != 0) ||
            (index && scene->start < scenes[index - 1].start + scenes[index - 1].end)) return -1;
        memcpy(scene->position, values + 2, 12);
        memcpy(scene->rotation, values + 5, 12);
        scene->cut = level_mover_find(level, cut);
        if (scene->cut < 0 || (unsigned)scene->cut >= highway->count || !highway->motion[scene->cut].floating)
            return -1;
        for (unsigned previous = 0; previous < index; previous++)
            if (scene->cut == scenes[previous].cut) return -1;
        for (int field = 0; field < 4; field++) if (!counts[field] || counts[field] > 16) return -1;
        HighwayCarLoop *curves[2] = {&scene->translation, &scene->angles};
        for (int curve = 0; curve < 2; curve++) {
            HighwayCarLoop *track = curves[curve];
            track->count = counts[curve];
            if (size - offset < (size_t)track->count * 44) return -1;
            for (unsigned key = 0; key < track->count; key++) {
                HighwayCarKey *point = &track->keys[key];
                memcpy(point, data + offset, 44);
                offset += 44;
                if (!(point->time >= 0 && point->time <= 90) || point->mode > 2 ||
                    (key && point->time <= track->keys[key - 1].time)) return -1;
                for (int axis = 0; axis < 3; axis++)
                    if (!(point->value[axis] >= -100000 && point->value[axis] <= 100000 &&
                          point->arrive[axis] >= -100000 && point->arrive[axis] <= 100000 &&
                          point->leave[axis] >= -100000 && point->leave[axis] <= 100000)) return -1;
            }
        }
        scene->animation_count = counts[2];
        scene->event_count = counts[3];
        if (size - offset < (size_t)scene->animation_count * 48 + (size_t)scene->event_count * 8) return -1;
        for (unsigned animation = 0; animation < scene->animation_count; animation++) {
            HighwayDemoAnim *entry = &scene->animations[animation];
            memcpy(entry, data + offset, 48);
            offset += 48;
            if (!entry->clip[0] || !memchr(entry->clip, 0, 32) ||
                !(entry->start >= 0 && entry->start <= 90 && entry->offset >= 0 && entry->offset <= 3600 &&
                  entry->rate > 0 && entry->rate <= 100) || entry->loop > 1 ||
                (animation && entry->start < scene->animations[animation - 1].start)) return -1;
        }
        for (unsigned event = 0; event < scene->event_count; event++) {
            HighwayDemoEvent *entry = &scene->events[event];
            memcpy(entry, data + offset, 8);
            offset += 8;
            if (!(entry->time >= 0 && entry->time <= scene->end) || entry->kind > 2 ||
                (event && entry->time < scene->events[event - 1].time)) return -1;
        }
    }
    if (offset != size) return -1;
    memcpy(highway->demos, scenes, sizeof(scenes));
    highway->demo_count = count;
    highway->demo_cancelled = 0;
    return 0;
}

static inline int highway_helper_parse(Highway *highway, const Level *level, const uint8_t *data, size_t size) {
    uint32_t version = 0, count = 0;
    if (!data || size < 60 || memcmp(data, "MN9U", 4)) return -1;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version != 1 || count != 3) return -1;
    float trigger[4];
    char truck[33] = {0};
    memcpy(trigger, data + 12, sizeof(trigger));
    memcpy(truck, data + 28, 32);
    const int mover = level_mover_find(level, truck);
    if (mover < 0 || (unsigned)mover >= highway->count || highway->motion[mover].floating) return -1;
    for (int axis = 0; axis < 4; axis++)
        if (!(trigger[axis] >= -100000 && trigger[axis] <= 100000)) return -1;
    if (!(trigger[0] < trigger[2] && trigger[1] < trigger[3])) return -1;
    HighwayDemoScene scenes[3] = {0};
    size_t offset = 60;
    for (unsigned index = 0; index < count; index++) {
        if (size - offset < 40) return -1;
        HighwayDemoScene *scene = &scenes[index];
        float values[7];
        uint32_t counts[3];
        memcpy(values, data + offset, sizeof(values));
        memcpy(counts, data + offset + 28, sizeof(counts));
        offset += 40;
        for (int field = 0; field < 7; field++)
            if (!(values[field] >= -100000 && values[field] <= 100000)) return -1;
        scene->end = values[0];
        if (!(scene->end > 0 && scene->end <= 90) || counts[2] > 16 ||
            (index < 2 ? !counts[2] : counts[2] != 0)) return -1;
        memcpy(scene->position, values + 1, 12);
        memcpy(scene->rotation, values + 4, 12);
        HighwayCarLoop *curves[2] = {&scene->translation, &scene->angles};
        for (int curve = 0; curve < 2; curve++) {
            HighwayCarLoop *track = curves[curve];
            track->count = counts[curve];
            if (!track->count || track->count > 16 || size - offset < (size_t)track->count * 44) return -1;
            for (unsigned key = 0; key < track->count; key++) {
                HighwayCarKey *point = &track->keys[key];
                memcpy(point, data + offset, 44);
                offset += 44;
                if (!(point->time >= 0 && point->time <= 90) || point->mode > 2 ||
                    (key && point->time <= track->keys[key - 1].time)) return -1;
                for (int axis = 0; axis < 3; axis++)
                    if (!(point->value[axis] >= -100000 && point->value[axis] <= 100000 &&
                          point->arrive[axis] >= -100000 && point->arrive[axis] <= 100000 &&
                          point->leave[axis] >= -100000 && point->leave[axis] <= 100000)) return -1;
            }
        }
        scene->animation_count = counts[2];
        if (size - offset < (size_t)scene->animation_count * 48) return -1;
        for (unsigned animation = 0; animation < scene->animation_count; animation++) {
            HighwayDemoAnim *entry = &scene->animations[animation];
            memcpy(entry, data + offset, 48);
            offset += 48;
            if (!entry->clip[0] || !memchr(entry->clip, 0, 32) || entry->loop > 1 ||
                !(entry->start >= 0 && entry->start < scene->end && entry->offset >= 0 && entry->offset <= 90 &&
                  entry->rate > 0 && entry->rate <= 100) || (!animation && entry->start != 0) ||
                (animation && entry->start < scene->animations[animation - 1].start)) return -1;
        }
    }
    if (offset != size || scenes[1].end != scenes[2].end) return -1;
    memcpy(highway->helpers, scenes, sizeof(scenes));
    memcpy(highway->helper_trigger, trigger, sizeof(trigger));
    highway->helper_truck = mover;
    highway->helper_count = count;
    highway->motion[mover].scripted = 1;
    return 0;
}

static inline int highway_cut_parse(Highway *highway, const uint8_t *data, size_t size) {
    uint32_t version = 0, count = 0;
    if (!data || size < 12 || memcmp(data, "MN9K", 4)) return -1;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if (version != 1 && version != 2) return -1;
    const size_t stride = version == 2 ? 152 : 144;
    if (count != 8 || size != 12 + count * stride || highway->demo_count != 4) return -1;
    HighwayCut cuts[8] = {0};
    for (unsigned index = 0; index < count; index++) {
        const uint8_t *record = data + 12 + index * stride;
        HighwayCut *cut = &cuts[index];
        uint32_t animation_count;
        memcpy(&cut->scene, record, 4);
        memcpy(&cut->asset, record + 4, 4);
        memcpy(&cut->start, record + 8, 36);
        memcpy(&animation_count, record + 44, 4);
        cut->explode[0] = cut->explode[1] = -1;
        if (version == 2) memcpy(cut->explode, record + 144, 8);
        for (int side = 0; side < 2; side++)
            if (!(cut->explode[side] == -1 || (cut->explode[side] >= 0 && cut->explode[side] <= cut->duration)))
                return -1;
        if (cut->scene >= 4 || cut->asset >= 4 || animation_count != 2 ||
            cut->asset / 2 != (cut->scene >= 2) ||
            !(cut->start >= 0 && cut->start <= 90 && cut->duration > 0 && cut->duration <= 10 &&
              cut->destroy_time >= 0 && cut->destroy_time <= cut->duration)) return -1;
        for (int axis = 0; axis < 3; axis++)
            if (!(cut->offset[axis] >= -100000 && cut->offset[axis] <= 100000 &&
                  cut->rotation[axis] >= -6.284f && cut->rotation[axis] <= 6.284f)) return -1;
        for (unsigned previous = 0; previous < index; previous++)
            if (cuts[previous].scene == cut->scene && cuts[previous].asset == cut->asset) return -1;
        memcpy(cut->animations, record + 48, 96);
        for (unsigned animation = 0; animation < 2; animation++) {
            const HighwayDemoAnim *entry = &cut->animations[animation];
            if (!entry->clip[0] || !memchr(entry->clip, 0, 32) || entry->loop > 1 ||
                !(entry->start >= 0 && entry->start <= cut->duration && entry->offset >= 0 && entry->offset <= 10 &&
                  entry->rate > 0 && entry->rate <= 10) ||
                (!animation && entry->start != 0) ||
                (animation && entry->start <= cut->animations[animation - 1].start)) return -1;
        }
    }
    memcpy(highway->cuts, cuts, sizeof(cuts));
    highway->cut_count = count;
    return 0;
}

static inline void highway_demo_tick(Highway *highway, Level *level, const Player *player, float dt) {
    highway->dialogue_events = 0;
    highway->demo_rumble = RUMBLE_NONE;
    /* MS0007 belongs to the sunset change itself (its delay counts from the teleport under full black). */
    if (!highway->dialogue_started[0] && highway->transition == 2 && highway->transition_time >= 1) {
        highway->dialogue_started[0] = 1;
        highway->dialogue_events |= 1;
    }
    if (dt <= 0 || highway->demo_cancelled ||
        player->dead_time > 0 || player->hidden || player->demo) return;
    if (highway->scroll.time <= 0) return;
    if (!highway->dialogue_started[1] && highway->scroll.time > 0 && highway->scroll.time >= highway->scroll.cut_time) {
        highway->dialogue_started[1] = 1;
        highway->dialogue_events |= 2;
    }
    for (unsigned index = 0; index < highway->demo_count; index++) {
        HighwayDemoScene *scene = &highway->demos[index];
        if (scene->cut_done) continue;
        const float time = highway->scroll.time - highway->scroll.cut_time - scene->start;
        for (unsigned event = 0; event < scene->event_count; event++)
            if (scene->events[event].kind == 2 && time >= scene->events[event].time) {
                level->mover_state[scene->cut].hidden = 1;
                level->mover_state[scene->cut].destroyed = !highway->cut_count;
                scene->cut_done = 1;
                highway->demo_rumble = RUMBLE_HEAVY;
            }
    }
    for (unsigned index = 0; index < highway->cut_count; index++) {
        const HighwayCut *cut = &highway->cuts[index];
        const HighwayDemoScene *scene = &highway->demos[cut->scene];
        const float elapsed = highway->scroll.time - highway->scroll.cut_time - scene->start - cut->start;
        if (elapsed >= cut->destroy_time) level->mover_state[scene->cut].destroyed = 1;
    }
}

static inline void highway_demo_rotation(const float angles[3], float matrix[9]) {
    const float cosine_roll = cosf(angles[0]), sine_roll = sinf(angles[0]);
    const float cosine_pitch = cosf(angles[1]), sine_pitch = sinf(angles[1]);
    const float cosine_yaw = cosf(angles[2]), sine_yaw = sinf(angles[2]);
    const float rotation[9] = {
        cosine_pitch * cosine_yaw, cosine_pitch * sine_yaw, sine_pitch,
        sine_roll * sine_pitch * cosine_yaw - cosine_roll * sine_yaw,
        sine_roll * sine_pitch * sine_yaw + cosine_roll * cosine_yaw, -sine_roll * cosine_pitch,
        -cosine_roll * sine_pitch * cosine_yaw - sine_roll * sine_yaw,
        sine_roll * cosine_yaw - cosine_roll * sine_pitch * sine_yaw, cosine_roll * cosine_pitch
    };
    memcpy(matrix, rotation, sizeof(rotation));
}

static inline float highway_scroll_offset(const HighwayScroll *scroll);

/* Sequence_27 / _19 / _18 / _17: the last car has a crossed omen and two separate cleanup blasts. */
static const float highway_final_cleanup[2] = {4.223697f, 4.423697f};
static const float highway_final_notes[2][3] = {{-677.47424f,70315.46875f,610.29712f}, {-774.22827f,69966.29688f,551.29059f}};

enum { HIGHWAY_CUT_OMEN = 1, HIGHWAY_CUT_ROOF = 2, HIGHWAY_CUT_CROSS = 4, HIGHWAY_CUT_CLEANUP = 8 };

static inline void highway_demo_explosion(EffectWorld *world, AudioMixer *mixer, const float at[3], float scale) {
    const int handle = fx_spawn(world, effects_find(world->lib, "explode_large"), at);
    if (handle >= 0) fx_set_scale(world, handle, scale);
    if (mixer && mixer->cue_bank) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "gm34_explode"), 1);
}

static inline void highway_demo_effects(Highway *highway, EffectWorld *world, AudioMixer *mixer) {
    if (highway->demo_cancelled || highway->scroll.time <= 0) return;
    static const struct { float omen, roof, pitch, omen_note[3], cut_note[3]; } cues[4] = {
        {5.163574f,6.858784f,19114,{-25.04595f,65677.80469f,298.23819f},{-25.04638f,65749.04688f,106.13315f}},
        {5.471528f,7.150358f,51882,{-25.03570f,67689.375f,298.23819f},{-25.05236f,67688.39844f,106.13341f}},
        {3.871295f,5.541356f,19114,{-25.03033f,68887.14844f,298.23819f},{-25.05602f,68897.30469f,106.13370f}},
        {1.900788f,3.798651f,57344,{-25.05859f,70285.00781f,106.13322f},{-25.05859f,70285.00781f,106.13322f}}
    };
    static const struct { float t; const char *cue; } sounds[4][7] = {
        {{3.99f,"bs07_aura"},{5.16f,"bs07_special_sign"},{5.52f,"bs07_jump"},{5.87f,"bs07_cut_car"},
         {6.19f,"bs07_land"},{6.63f,"bs07_jump"}},
        {{3.20f,"bs07_jump"},{4.24f,"bs07_aura"},{5.47f,"bs07_special_sign"},{5.85f,"bs07_jump"},{6.17f,"bs07_cut_car"}},
        {{2.43f,"bs07_aura"},{3.87f,"bs07_special_sign"},{4.24f,"bs07_jump"},{4.56f,"bs07_cut_car"},
         {4.89f,"bs07_land"},{5.11f,"bs07_jump"}},
        {{1.64f,"bs07_jump"},{1.90f,"bs07_special_sign"},{2.81f,"bs07_cut_car"},{3.68f,"bs07_special_sign"},
         {3.82f,"bs07_special"}}
    };
    const float rotator = 6.2831853f / 65536.0f;
    for (unsigned index = 0; index < highway->demo_count; index++) {
        HighwayDemoScene *scene = &highway->demos[index];
        const float time = highway->scroll.time - highway->scroll.cut_time - scene->start;
        if (time < 0) continue;
        if (!(scene->presentation_done & HIGHWAY_CUT_OMEN) && time >= cues[index].omen) {
            scene->presentation_done |= HIGHWAY_CUT_OMEN;
            const int handle = fx_spawn(world, effects_find(world->lib, "bs07_cut_omen"), cues[index].omen_note);
            fx_set_orientation(world, handle, cues[index].pitch * rotator, 0, 0);
        }
        if (scene->cut_done && !scene->cut_fx_done) {
            scene->cut_fx_done = 1;
            fx_spawn(world, effects_find(world->lib, "hiw_car_cut"), cues[index].cut_note);
        }
        if (!(scene->presentation_done & HIGHWAY_CUT_ROOF) && time >= cues[index].roof) {
            scene->presentation_done |= HIGHWAY_CUT_ROOF;
            highway_demo_explosion(world, mixer, cues[index].cut_note, 1);
        }
        if (index == 3) {
            if (!(scene->presentation_done & HIGHWAY_CUT_CROSS) && time >= 3.680721f) {
                scene->presentation_done |= HIGHWAY_CUT_CROSS;
                const int effect = effects_find(world->lib, "bs07_cut_omen");
                fx_set_orientation(world, fx_spawn(world, effect, highway_final_notes[0]), 10922 * rotator, 16384 * rotator, 0);
                fx_set_orientation(world, fx_spawn(world, effect, highway_final_notes[0]), 54613 * rotator, 16384 * rotator, 0);
            }
            for (int i = 0; i < 2; i++) {
                const unsigned bit = HIGHWAY_CUT_CLEANUP << i;
                if ((scene->presentation_done & bit) || time < highway_final_cleanup[i]) continue;
                scene->presentation_done |= bit;
                highway_demo_explosion(world, mixer, highway_final_notes[i], 1);
            }
        }
        for (unsigned i = 0; i < 7 && sounds[index][i].cue; i++) {
            const unsigned bit = 1u << (5 + i);
            if ((scene->presentation_done & bit) || time < sounds[index][i].t) continue;
            scene->presentation_done |= bit;
            if (mixer && mixer->cue_bank) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, sounds[index][i].cue), 1);
        }
    }
    /* Both halves of a cut share one Matinee: its NearCarExplode/FarCarExplode events fire once per scene. */
    for (unsigned index = 0; index < highway->cut_count; index++) {
        const HighwayCut *cut = &highway->cuts[index];
        HighwayDemoScene *scene = &highway->demos[cut->scene];
        const float elapsed = highway->scroll.time - highway->scroll.cut_time - scene->start - cut->start;
        for (int side = 0; side < 2; side++) {
            if (cut->explode[side] < 0 || elapsed < cut->explode[side] || (scene->explode_done & (1u << side)))
                continue;
            scene->explode_done |= 1u << side;
            float origin[3];
            memcpy(origin, highway_explode_points[side], sizeof(origin));
            origin[1] += highway_scroll_offset(&highway->scroll);
            highway_demo_explosion(world, mixer, origin, 2);
        }
    }
}

static inline void highway_add_cut_shake(float time, float scale, float out[3]) {
    if (time < 0 || time >= 1) return;
    const float weight = scale * fminf(1, fminf(time / .1f, (1 - time) / .2f));
    static const float amplitude[3] = {150, 75, 150}, frequency[3] = {40, 30, 60};
    for (int i = 0; i < 3; i++)
        out[i] += weight * amplitude[i] * sinf(time * frequency[i]) * (6.2831853f / 65536.0f);
}

static inline void highway_demo_camera_shake(const Highway *highway, float out[3]) {
    if (highway->demo_cancelled || highway->scroll.time <= 0) return;
    for (unsigned index = 0; index < highway->demo_count; index++) {
        const HighwayDemoScene *scene = &highway->demos[index];
        if (!scene->cut_done) continue;
        const float time = highway->scroll.time - highway->scroll.cut_time - scene->start;
        for (unsigned event = 0; event < scene->event_count; event++)
            if (scene->events[event].kind == 2) highway_add_cut_shake(time - scene->events[event].time, .4f, out);
        if (index == 3) highway_add_cut_shake(time - highway_final_cleanup[0], 1, out);
    }
}

static inline int highway_cut_pose(const Highway *highway, const Level *level, unsigned asset,
                                   const char **clip, float *time, float model[12]) {
    if (highway->demo_cancelled || highway->scroll.time <= 0) return 0;
    for (unsigned index = 0; index < highway->cut_count; index++) {
        const HighwayCut *cut = &highway->cuts[index];
        if (cut->asset != asset) continue;
        const HighwayDemoScene *scene = &highway->demos[cut->scene];
        const float elapsed = highway->scroll.time - highway->scroll.cut_time - scene->start - cut->start;
        if (elapsed < 0 || elapsed >= cut->duration) continue;
        if (cut->scene == 3 && elapsed >= highway_final_cleanup[1] - cut->start) continue;
        const HighwayDemoAnim *animation = &cut->animations[elapsed >= cut->animations[1].start];
        *clip = animation->clip;
        *time = animation->offset + (elapsed - animation->start) * animation->rate;
        highway_demo_rotation(cut->rotation, model);
        for (int axis = 0; axis < 3; axis++)
            model[9 + axis] = level->movers[scene->cut].location[axis] +
                             level->mover_state[scene->cut].offset[axis] + cut->offset[axis];
        return 1;
    }
    return 0;
}

static inline int highway_intro_active(const Highway *highway) {
    return highway->intro_state == 1 || highway->intro_state == 2;
}

static inline int highway_intro_skip(Highway *highway, Player *player, StageDialogueRun *run) {
    if (!highway_intro_active(highway) || !run->data) return 0;
    for (int index = 0; index < run->data->message_count; index++) {
        if (run->data->messages[index].id > 4) continue;
        run->done[index] = 1;
        run->wait[index] = -1;
        if (run->current == index) {
            message_stop(&run->msg);
            run->current = -1;
        }
    }
    highway->intro_state = 3;
    highway->intro_walking = 0;
    player->y = 2286.166504f;
    player->vy = 0;
    player->facing = 1;
    player->demo = 0;
    return 1;
}

/* SubSeq_Bs07StartDemo, counted from PlayerAppearing: Delay_6 2 s, then InterpData_0 sets EnableDemoMove
   (Brand jumps) and lasts .998 s, Delay_3 .5 s, then MS0000 and the camera blend. */
#define HIGHWAY_INTRO_JUMP 2.0f
#define HIGHWAY_INTRO_MESSAGE (HIGHWAY_INTRO_JUMP + .9981857f + .5f)
/* Bs07_DemoType_HighWay_Demo1: JumpSpeedZ -2000 with CustomGravityScalingRate 0, from Z 1652 onto the deck. */
#define HIGHWAY_INTRO_FALL_SPEED 2000.0f
#define HIGHWAY_INTRO_FALL_TOP 1652.0f
#define HIGHWAY_INTRO_FALL_FLOOR 128.0f

/* beck_hidden: the stage start has not unhidden Beck yet (PlayerAppearing comes after the Core). */
static inline void highway_intro_tick(Highway *highway, Player *player, StageDialogueRun *run, int beck_hidden,
                                      float dt) {
    if (dt <= 0 || !run->data) return;
    const int first = dialogue_index(run->data, 0), chase = dialogue_index(run->data, 2);
    if (first < 0 || chase < 0) return;
    if (!highway->intro_state && !run->done[first] && run->wait[first] >= 0) run->wait[first] = HIGHWAY_INTRO_MESSAGE;
    if (!highway->intro_state) {
        if (player->y > 2700) {
            for (int index = 0; index < run->data->message_count; index++) {
                if (run->data->messages[index].id > 4) continue;
                run->done[index] = 1;
                run->wait[index] = -1;
                if (run->current == index) {
                    message_stop(&run->msg);
                    run->current = -1;
                }
            }
        }
        if (player->y > 2700 || run->done[chase]) highway->intro_state = 3;
        else if (!beck_hidden && !player->hidden && player->dead_time <= 0) highway->intro_state = 1;
    }
    if (!highway_intro_active(highway)) return;
    if (player->dead_time > 0 || player_has_event(player, PEV_RESPAWN)) {
        highway->intro_state = 3;
        player->demo = 0;
        return;
    }
    const int message = run->current >= 0 ? run->data->messages[run->current].id : -1;
    const int white_finished = highway->intro_message == 3 && message != 3;
    if (message != highway->intro_message) {
        if (highway->intro_message == 1) {
            highway->intro_leaving = 1;
            highway->intro_departure_time = 0;
        }
        highway->intro_message = message;
        highway->intro_phase_time = 0;
    }
    highway->intro_time += dt;
    if (highway->intro_state == 1 && !run->done[first] && run->wait[first] >= 0)
        run->wait[first] = fmaxf(0, HIGHWAY_INTRO_MESSAGE - highway->intro_time);
    highway->intro_phase_time += dt;
    if (highway->intro_leaving) highway->intro_departure_time += dt;
    if (message == 0 || message == 1 || highway->intro_camera_time > 0) highway->intro_camera_time += dt;
    player->demo = 1;
    player->vy = 0;
    highway->intro_walking = message == 2 && player->y < 2286.166504f;
    if (highway->intro_walking) {
        highway->intro_walk_time += dt;
        player->y = fminf(2286.166504f, player->y + 550 * dt);
        player->facing = 1;
    }
    if (highway->intro_state == 1 && white_finished) {
        highway->intro_state = 2;
        highway->intro_exit_time = 0;
    }
    if (highway->intro_state == 2) {
        highway->intro_exit_time += dt;
        if (highway->intro_exit_time >= 2) {
            highway->intro_state = 3;
            player->demo = 0;
        }
    }
}

static inline float highway_intro_fade(const Highway *highway) {
    if (highway->intro_state != 2) return 0;
    const float amount = fmaxf(0, fminf(highway->intro_exit_time, 2 - highway->intro_exit_time));
    return amount * amount * (3 - 2 * amount);
}

static inline int highway_intro_beck_pose(const Highway *highway, const Character *character, const Player *player,
                                         AnimLayer *from, AnimLayer *to, float *blend) {
    if (!highway_intro_active(highway) || !highway->intro_walking) return 0;
    const int clip = character_clip(character, "Pl01_Run");
    if (clip < 0) return 0;
    *from = player->to;
    *to = (AnimLayer){clip, highway->intro_walk_time, 1};
    *blend = fminf(1, highway->intro_walk_time * 10);
    return 1;
}

static inline float highway_intro_camera(const Highway *highway, Camera *camera) {
    if (!highway_intro_active(highway) || (highway->intro_state == 2 && highway->intro_exit_time >= 1)) return VIEW_SX;
    const float target[3] = {-1269.732666f, 2315.136475f, 354.018005f};
    const float amount = fminf(1, highway->intro_camera_time);
    const float blend = amount * amount * (3 - 2 * amount);
    for (int axis = 0; axis < 3; axis++) camera->pos[axis] += (target[axis] - camera->pos[axis]) * blend;
    camera->yaw += (-.016202671f - camera->yaw) * blend;
    camera->pitch += (-.055223308f - camera->pitch) * blend;
    return VIEW_SX + (2.414213562f - VIEW_SX) * blend;
}

static inline int highway_demo_pose(const Highway *highway, const char **clip, float *time,
                                    int *loop, float model[12]) {
    if (highway_intro_active(highway) && !(highway->intro_state == 2 && highway->intro_exit_time >= 1)) {
        *clip = highway->intro_message == 1 ? "Bs07_DemoNeckDown" : "Bs07_DemoStay_R";
        *time = highway->intro_phase_time;
        *loop = highway->intro_message != 1;
        const float angles[3] = {0, 0, 0};
        highway_demo_rotation(angles, model);
        model[9] = 0;
        model[10] = 2536;
        const float fall_time = fmaxf(0, highway->intro_time - HIGHWAY_INTRO_JUMP);
        const float landing_time = (HIGHWAY_INTRO_FALL_TOP - HIGHWAY_INTRO_FALL_FLOOR) / HIGHWAY_INTRO_FALL_SPEED;
        model[11] = fmaxf(HIGHWAY_INTRO_FALL_FLOOR, HIGHWAY_INTRO_FALL_TOP - HIGHWAY_INTRO_FALL_SPEED * fall_time);
        if (highway->intro_time < HIGHWAY_INTRO_JUMP) return 1;  /* BossIdlingDemo: standing above the screen */
        if (model[11] > HIGHWAY_INTRO_FALL_FLOOR) { *clip = "Bs07_DemoJampDown_L"; *loop = 1; *time = fall_time; }
        else if (fall_time < landing_time + .2f) {
            *clip = "Bs07_DemoJampLanding_L";
            *loop = 0;
            *time = fall_time - landing_time;
        } else if (highway->intro_leaving) {
            const float turn_time = .116666667f;
            const float elapsed = highway->intro_departure_time;
            *clip = elapsed < turn_time ? "Bs07_DemoTurn" : "Bs07_DemoRun";
            *loop = elapsed >= turn_time;
            *time = elapsed < turn_time ? elapsed : elapsed - turn_time;
            if (elapsed >= turn_time) {
                const float run_time = fminf(3, elapsed - turn_time);
                model[10] += 1500 * run_time + 2500 * run_time * run_time;
            }
        }
        return 1;
    }
    if (highway->demo_cancelled || highway->scroll.time <= 0) return 0;
    for (unsigned index = 0; index < highway->demo_count; index++) {
        const HighwayDemoScene *scene = &highway->demos[index];
        const float elapsed = highway->scroll.time - highway->scroll.cut_time - scene->start;
        if (elapsed < 0 || elapsed >= scene->end) continue;
        int visible = 0;
        for (unsigned event = 0; event < scene->event_count && scene->events[event].time <= elapsed; event++)
            if (scene->events[event].kind < 2) visible = (int)scene->events[event].kind;
        if (!visible) return 0;
        unsigned animation = 0;
        while (animation + 1 < scene->animation_count && scene->animations[animation + 1].start <= elapsed)
            animation++;
        const HighwayDemoAnim *entry = &scene->animations[animation];
        *clip = entry->clip;
        *time = entry->offset + fmaxf(0, elapsed - entry->start) * entry->rate;
        *loop = (int)entry->loop;
        float position[3], angles[3], initial[9];
        highway_demo_rotation(scene->rotation, initial);
        for (int axis = 0; axis < 3; axis++) {
            position[axis] = highway_car_curve(&scene->translation, elapsed, axis) -
                             scene->translation.keys[0].value[axis];
            angles[axis] = scene->rotation[axis] + .017453293f *
                          (highway_car_curve(&scene->angles, elapsed, axis) - scene->angles.keys[0].value[axis]);
        }
        highway_demo_rotation(angles, model);
        for (int axis = 0; axis < 3; axis++)
            model[9 + axis] = scene->position[axis] + position[0] * initial[axis] +
                             position[1] * initial[3 + axis] + position[2] * initial[6 + axis];
        return 1;
    }
    return 0;
}

static inline void highway_helper_model(const HighwayDemoScene *scene, float elapsed, float model[12]) {
    float position[3], angles[3], initial[9];
    highway_demo_rotation(scene->rotation, initial);
    for (int axis = 0; axis < 3; axis++) {
        position[axis] = highway_car_curve(&scene->translation, elapsed, axis) - scene->translation.keys[0].value[axis];
        angles[axis] = scene->rotation[axis] + .017453293f *
                      (highway_car_curve(&scene->angles, elapsed, axis) - scene->angles.keys[0].value[axis]);
    }
    highway_demo_rotation(angles, model);
    for (int axis = 0; axis < 3; axis++)
        model[9 + axis] = scene->position[axis] + position[0] * initial[axis] +
                         position[1] * initial[3 + axis] + position[2] * initial[6 + axis];
}

static inline int highway_helper_pose(const Highway *highway, const char **clip, float *time,
                                      int *loop, float model[12]) {
    if (!highway->helper_count || !highway->helper_enabled || highway->demo_cancelled) return 0;
    for (unsigned index = 0; index < 2; index++) {
        const HighwayDemoScene *scene = &highway->helpers[index];
        const float elapsed = index ? highway->scroll.time - highway->scroll.helper_time : highway->helper_time;
        if ((!index && !highway->helper_started) || (index && highway->scroll.time <= 0) ||
            elapsed < 0 || elapsed >= scene->end) continue;
        unsigned animation = 0;
        while (animation + 1 < scene->animation_count && scene->animations[animation + 1].start <= elapsed) animation++;
        const HighwayDemoAnim *entry = &scene->animations[animation];
        *clip = entry->clip;
        *time = entry->offset + fmaxf(0, elapsed - entry->start) * entry->rate;
        *loop = (int)entry->loop;
        highway_helper_model(scene, elapsed, model);
        return 1;
    }
    return 0;
}

static inline void highway_helper_tick(Highway *highway, Level *level, const Player *player, float dt) {
    highway->helper_events = 0;
    if (!highway->helper_count) return;
    const float *trigger = highway->helper_trigger;
    const int playing = highway->helper_enabled && !highway->demo_cancelled;
    const int advancing = playing && dt > 0 && !player->hidden && !player->demo && player->dead_time <= 0;
    if (advancing && !highway->helper_started && player->y + 34 >= trigger[0] && player->y - 34 <= trigger[2] &&
        player->z + 128 >= trigger[1] && player->z <= trigger[3]) {
        highway->helper_started = 1;
        highway->helper_events |= 1;
    }
    if (advancing && highway->helper_started)
        highway->helper_time = fminf(highway->helpers[0].end, highway->helper_time + dt);
    const float elapsed = highway->scroll.time - highway->scroll.helper_time;
    if (advancing && !highway->helper_second_started && highway->scroll.time > 0 &&
        elapsed >= 0 && elapsed < highway->helpers[1].end) {
        highway->helper_second_started = 1;
        highway->helper_events |= 2;
    }
    LevelMoverState *state = &level->mover_state[highway->helper_truck];
    state->hidden = state->destroyed = !(playing && highway->scroll.time > 0 && elapsed >= 0 &&
                                        elapsed < highway->helpers[2].end);
    if (!state->hidden) {
        float model[12];
        highway_helper_model(&highway->helpers[2], elapsed, model);
        for (int axis = 0; axis < 3; axis++)
            state->offset[axis] = model[9 + axis] - level->movers[highway->helper_truck].location[axis];
        const HighwayDemoScene *scene = &highway->helpers[2];
        state->roll = .017453293f * (highway_car_curve(&scene->angles, elapsed, 0) - scene->angles.keys[0].value[0]);
        state->pitch = .017453293f * (highway_car_curve(&scene->angles, elapsed, 1) - scene->angles.keys[0].value[1]);
    }
}

static inline void highway_helper_effects(Highway *highway, const Level *level, EffectWorld *world) {
    const char *clip;
    float time, model[12];
    int loop;
    const int visible = highway_helper_pose(highway, &clip, &time, &loop, model);
    const int second = visible && highway->scroll.time >= highway->scroll.helper_time && highway->scroll.time > 0;
    static const float fire_points[3][3] = {
        {109, 843.9921875f, 157}, {-84, -868.0078125f, 93}, {222, -2.0078125f, 165}
    };
    for (unsigned index = 0; index < 5; index++) {
        const int active = index ? second && !level->mover_state[highway->helper_truck].hidden : visible;
        if (!active) {
            fx_kill(world, highway->helper_fx[index]);
            highway->helper_fx[index] = 0;
            continue;
        }
        float origin[3] = {model[9], model[10], model[11]};
        if (index) {
            const LevelMover *truck = &level->movers[highway->helper_truck];
            const LevelMoverState *state = &level->mover_state[highway->helper_truck];
            for (int axis = 0; axis < 3; axis++) origin[axis] = truck->location[axis] + state->offset[axis];
            if (index >= 2) {
                for (int axis = 0; axis < 3; axis++)
                    origin[axis] += fire_points[index - 2][axis];
            }
        }
        if (!fx_alive(world, highway->helper_fx[index]))
            highway->helper_fx[index] = fx_spawn(world, effects_find(world->lib, index >= 2 ? "eff_blaze_distant" :
                                                     !index && second ? "hiw_mic_dash" : "hiw_mic_rain"), origin);
        fx_move(world, highway->helper_fx[index], origin);
        fx_set_rotation(world, highway->helper_fx[index], 0, index ? 0 : 1.57079633f);
    }
    highway_shake_effects(highway, level, world);
}

static inline void highway_vehicle_tick(Highway *highway, Level *level, const Player *player, float dt) {
    if (dt <= 0 || player->dead_time > 0 || player->hidden || player->demo) return;
    for (unsigned index = 0; index < highway->car_count; index++) {
        HighwayCarLoop *track = &highway->cars[index];
        if (!track->started && track->forced && highway->scroll.time <= 0) continue;
        track->started = 1;
        track->time = fmodf(track->time + dt, 2 * track->duration);
        const float time = track->time <= track->duration ? track->time : 2 * track->duration - track->time;
        LevelMoverState *deck = &level->mover_state[track->deck];
        if (track->mover < 0) {
            for (int axis = 0; axis < 2; axis++)
                deck->offset[axis] = highway_car_curve(track, time, axis) - track->keys[0].value[axis];
            continue;
        }
        LevelMoverState *car = &level->mover_state[track->mover];
        for (int axis = 0; axis < 3; axis++)
            car->offset[axis] = highway_car_curve(track, time, axis) - track->keys[0].value[axis];
        for (int axis = 0; axis < 2; axis++)
            deck->offset[axis] = level->movers[track->mover].location[axis] + car->offset[axis] -
                                 level->movers[track->deck].location[axis];
    }
}

/* SubSeq_NearCar / SubSeq_FarCar and the three SubSeq_Oncoming_Car lanes: one random, non-repeating car at a time. */
static const float highway_traffic_first_wait[HIGHWAY_TRAFFIC_LANES] = {10, 1.6f, 2.01f, 2.01f, 2.01f};
static const float highway_traffic_next_wait[HIGHWAY_TRAFFIC_LANES] = {10, .6f, .51f, .51f, .51f};

static inline void highway_traffic_init(Highway *highway, const Level *level) {
    static const char *names[HIGHWAY_TRAFFIC_LANES][5] = {
        {"map13_highway_persistent00:3865", "map13_highway_persistent00:3866",
         "map13_highway_persistent00:3867", NULL},
        {"map13_highway_persistent00:3869", "map13_highway_persistent00:3870",
         "map13_highway_persistent00:3871", "map13_highway_persistent00:3868", NULL},
        {"map13_highway_persistent00:3851", "map13_highway_persistent00:3852", "map13_highway_persistent00:3853",
         "map13_highway_persistent00:3854", "map13_highway_persistent00:3850"},
        {"map13_highway_persistent00:3857", "map13_highway_persistent00:3858", "map13_highway_persistent00:3856",
         "map13_highway_persistent00:3859", "map13_highway_persistent00:3855"},
        {"map13_highway_persistent00:3863", "map13_highway_persistent00:3862", "map13_highway_persistent00:3860",
         "map13_highway_persistent00:3864", "map13_highway_persistent00:3861"}
    };
    memset(highway->traffic, 0, sizeof(highway->traffic));
    highway->traffic_stopped = 0;
    for (int lane = 0; lane < HIGHWAY_TRAFFIC_LANES; lane++) {
        HighwayTraffic *traffic = &highway->traffic[lane];
        traffic->current = -1;
        traffic->wait = highway_traffic_first_wait[lane];
        traffic->random = (unsigned)lane + 1;
        for (int choice = 0; choice < 5 && names[lane][choice]; choice++) {
            const int mover = level_mover_find(level, names[lane][choice]);
            if (mover < 0 || (unsigned)mover >= highway->count) continue;
            traffic->movers[traffic->count++] = mover;
            highway->motion[mover].traffic = 1;
            highway->motion[mover].limit = lane == 0 ? 0 : 1;
            highway->motion[mover].enabled = 0;
        }
    }
}

static inline void highway_traffic_tick(Highway *highway, Level *level, const Player *player,
                                        const float camera[3], float dt) {
    if (player->dead_time > 0 || player->hidden || player->demo) return;
    for (int lane = 0; lane < HIGHWAY_TRAFFIC_LANES; lane++) {
        HighwayTraffic *traffic = &highway->traffic[lane];
        if (traffic->count < 2) continue;
        if (traffic->current >= 0) {
            if (!level->mover_state[traffic->current].destroyed) continue;
            highway->motion[traffic->current].enabled = 0;
            traffic->current = -1;
            traffic->wait = highway_traffic_next_wait[lane];
        }
        /* Call_ShakeCar raises NearCarStopFlag / FarCarStopFlag; the oncoming lanes keep running. */
        if (lane < 2 && highway->traffic_stopped) continue;
        traffic->wait -= dt;
        if (traffic->wait > 0) continue;
        traffic->random = traffic->random * 1664525u + 1013904223u;
        int choice = (int)((traffic->random >> 8) % (unsigned)(traffic->count - 1));
        if (choice >= traffic->last) choice++;
        traffic->last = choice;
        traffic->current = traffic->movers[choice];
        HighwayMotion *motion = &highway->motion[traffic->current];
        LevelMoverState *state = &level->mover_state[traffic->current];
        memset(state, 0, sizeof(*state));
        motion->enabled = 1;
        const int axis = motion->limit < 2 ? 1 : 2;
        const float direction = motion->limit & 1 ? -1 : 1;
        state->offset[axis] = camera[axis] - direction * motion->values[3] -
                              level->movers[traffic->current].location[axis];
    }
}

static inline unsigned highway_take_rewards(Highway *highway) {
    const unsigned rewards = highway->reward_events;
    highway->reward_events = 0;
    return rewards;
}

/* Port: while an area change holds Beck (White's warning included), enemies move but cannot attack and their shots
   vanish; retail lets homing missiles fly on. The teleport under full black leaves the old area's actors (placed
   before the trigger, or spawned) behind instead of around Beck in the new scenery. */
static inline void highway_area_enemies(const Highway *highway, const Player *player, Enemies *enemies) {
    enemies->hold_fire = highway->transition != 0;
    if (!highway->transition || !player_has_event(player, PEV_WARP)) return;
    const float trigger = highway_area_triggers[highway->transition - 1] - 118.125f;
    for (int index = 0; index < enemies->count; index++) {
        Enemy *enemy = &enemies->e[index];
        if (enemy->alive && (enemy->spawned || enemy->spawn_y < trigger)) enemy->alive = 0;
    }
}

static inline void highway_timed_update(Highway *highway, const Player *player, Enemies *enemies, float dt) {
    HighwayTimedBattle *timed = &highway->timed;
    if (player_has_event(player, PEV_RESPAWN)) {
        memset(timed, 0, sizeof(*timed));
        highway->reward_events = 0;
        return;
    }
    if (dt <= 0 || player->dead_time > 0 || player->hidden || player->demo) return;
    if (!timed->state && player->y + 34 >= 8651.58203125f && player->y - 34 <= 8887.83203125f &&
        player->z < 3056.460938f && player->z + 128 > 497.085938f) {
        timed->state = 1;
        timed->pending = 1;
        timed->due[0] = .5f;
    }
    if (timed->state != 1) return;
    for (int event = 0; event < enemies->event_count; event++) {
        const EnemyEvent *death = &enemies->events[event];
        const int by_player = death->type == EEV_ABSORB || death->type == EEV_EXPLODE;
        if ((!by_player && death->type != EEV_ZK29_CRASH) || death->enemy < 0) continue;
        for (int index = 0; index < 15; index++) {
            const unsigned bit = 1u << index;
            if ((timed->spawned & bit) && timed->slots[index] == death->enemy) {
                timed->slots[index] = -1;
                if (by_player) timed->killed |= bit;
                break;
            }
        }
    }
    timed->time = fminf(23, timed->time + dt);
    if (timed->time >= 23) {
        timed->state = 2;
        timed->pending = 0;
        int kills = 0;
        for (unsigned bits = timed->killed; bits; bits >>= 1) kills += bits & 1u;
        if (kills >= 10) highway->reward_events |= 2;  /* NICE CLEAR: +5000 when its overlay ends */
        return;
    }
    static const float spawns[15][3] = {
        {10453.431640625f,830.571350f,.5f}, {10452.2529296875f,687.848877f,2.5f},
        {10451.947265625f,975.380127f,2.5f}, {10452.6201171875f,886.623840f,2.5f},
        {10452.2841796875f,576,2.5f}, {10453.689453125f,863.322144f,1.5f},
        {10452.466796875f,688.548096f,1.5f}, {10453.6201171875f,925.060364f,2.5f},
        {10454.353515625f,764.336060f,2.5f}, {10450.408203125f,1011.558716f,2.5f},
        {10451.140625f,666.949219f,2.5f}, {10453.75390625f,574.530090f,2.5f},
        {10449.9013671875f,1014.306396f,2.5f}, {10453.0771484375f,838.120117f,2.5f},
        {10456.998046875f,667.885986f,2.5f}
    };
    static const int parents[15] = {-1,0,1,2,3,4,4,6,6,8,8,8,11,11,11};
    for (int index = 0; index < 15; index++) {
        const unsigned bit = 1u << index;
        if (!(timed->pending & bit) || timed->time < timed->due[index]) continue;
        const float *spawn = spawns[index];
        const int slot = enemies_spawn_plain(enemies, ENEMY_ZK29, spawn[0], spawn[1], -1, player);
        if (slot < 0) continue;
        enemies->e[slot].parallel_flight = 1;
        for (int previous = 0; previous < 15; previous++)
            if ((timed->spawned & (1u << previous)) && timed->slots[previous] == slot)
                timed->slots[previous] = -1;
        timed->slots[index] = slot;
        timed->pending &= ~bit;
        timed->spawned |= bit;
        for (int child = index + 1; child < 15; child++) {
            if (parents[child] != index) continue;
            timed->pending |= 1u << child;
            timed->due[child] = timed->time + spawns[child][2];
        }
    }
}

static inline void highway_battle_update(Highway *highway, const Player *player, Enemies *enemies,
                                        Crates *crates, CollisionGrid *grid, float dt) {
    HighwayBattle *battle = &highway->battle;
    if (player_has_event(player, PEV_RESPAWN)) {
        memset(battle, 0, sizeof(*battle));
        highway->reward_events = 0;
        crates_set_walls(crates, grid, NULL, 0);
        return;
    }
    if (dt <= 0 || player->dead_time > 0 || player->hidden || player->demo) return;
    if (!battle->state && player->y + 34 >= highway_battle_trigger[0] &&
        player->y - 34 <= highway_battle_trigger[2] &&
        player->z < highway_battle_trigger[3] && player->z + 128 > highway_battle_trigger[1]) {
        static const float walls[2][4] = {{47506.6953125f,-1416.227661f,47762.6953125f,3583.772339f},
                                         {49701.1953125f,-1416.227661f,49957.1953125f,3583.772339f}};
        battle->state = 1;
        crates_set_walls(crates, grid, walls, 2);
    }
    if (battle->state != 1) return;
    /* SubSeq_ForcedBattle, sets 0, 1, 3, 2. ActorAdded arms each child factory's own delay. */
    typedef struct { float y, z, delay; int type, parent; } TunnelSpawn;
    static const TunnelSpawn waves[4][5] = {
        {{49173.8828125f,732.661438f,1,ENEMY_ZK28,-1}, {47923.65234375f,735.005432f,1.5f,ENEMY_ZK28,0},
         {49504.2421875f,733.615540f,1.5f,ENEMY_ZK28,1}, {48344.30078125f,734.533264f,1.5f,ENEMY_ZK28,2},
         {47925.01953125f,735.133484f,0,ENEMY_ZK28,3}},
        {{47957.84765625f,451.931030f,1,ENEMY_ZK05,-1}, {48821.8125f,562.968384f,1,ENEMY_ZK28,0},
         {49024,560.625916f,0,ENEMY_ZK28,1}, {49236.2734375f,559.037354f,0,ENEMY_ZK28,2}},
        {{48192.31640625f,224.313599f,1,ENEMY_ZK01,-1}, {49260.71484375f,222.910828f,1,ENEMY_ZK01,-1},
         {47940.49609375f,605.691040f,3,ENEMY_ZK06,1}, {49510.921875f,608.367371f,3,ENEMY_ZK06,1}},
        {{48725.6484375f,231.933060f,1,ENEMY_ZK28,-1}, {48469.67578125f,234.220078f,.5f,ENEMY_ZK28,0},
         {48974.77734375f,229.646027f,.5f,ENEMY_ZK28,0}, {49242.2265625f,225.348267f,.5f,ENEMY_ZK28,2},
         {48211.34375f,231.969559f,.5f,ENEMY_ZK28,2}}
    };
    static const int counts[4] = {5,4,4,5};
    const TunnelSpawn *wave = waves[battle->wave];
    const int count = counts[battle->wave];
    battle->time += dt;
    battle->elapsed += dt;
    for (int index = 0; index < count; index++) {
        const unsigned bit = 1u << index;
        if (battle->spawned & bit) continue;
        const TunnelSpawn *spawn = &wave[index];
        float due = spawn->delay;
        if (spawn->parent >= 0) {
            if (!(battle->spawned & (1u << spawn->parent))) continue;
            due += battle->spawned_at[spawn->parent];
        }
        if (battle->time < due) continue;
        /* MN9SeqAct_ActorFactoryForceBattle: turned to Beck, then StateForceBattle's appear effect. Both carriers are
           Zk06_Normal_Drum, which start where they appear instead of flying in. */
        const int slot = enemies_spawn_variant(enemies, spawn->type, spawn->y, spawn->z, player->y > spawn->y ? 1 : -1,
                                               spawn->type == ENEMY_ZK06 ? ZK06_DRUM : 0, 0, 0);
        if (slot < 0) continue;
        if (spawn->type == ENEMY_ZK01) enemies->e[slot].dont_move = 1;
        battle->slots[index] = slot;
        battle->spawned_at[index] = battle->time;
        battle->spawned |= bit;
    }
    if (battle->spawned != (1u << count) - 1) return;
    for (int index = 0; index < count; index++) {
        const Enemy *enemy = &enemies->e[battle->slots[index]];
        if (enemy->alive && enemy->type == wave[index].type && enemy->spawn_y == wave[index].y) return;
    }
    battle->wave++;
    battle->spawned = 0;
    battle->time = 0;
    if (battle->wave == 4) {
        battle->state = 2;
        if (battle->elapsed < 35) highway->reward_events |= 1;  /* QUICK CLEAR: +5000 when its overlay ends */
        crates_set_walls(crates, grid, NULL, 0);
    }
}

static inline void highway_scroll_tick(HighwayScroll *scroll, const Player *player, float dt) {
    if (scroll->duration <= 0 || dt <= 0 || player->dead_time > 0 || player->hidden) return;
    if (!scroll->active && !scroll->finished && player->y >= scroll->trigger[0] &&
        player->y <= scroll->trigger[2] && player->z + 128 >= scroll->trigger[1] &&
        player->z <= scroll->trigger[3]) scroll->active = 1;
    if (!scroll->active || player->demo) return;
    scroll->time = fminf(scroll->duration, scroll->time + dt);
    if (scroll->time >= scroll->duration) {
        scroll->active = 0;
        scroll->finished = 1;
    }
}

static inline float highway_scroll_offset(const HighwayScroll *scroll) {
    return scroll->duration > 0 ? scroll->distance * scroll->time / scroll->duration : 0;
}

static inline float highway_transition_fade(const Highway *highway) {
    if (!highway->transition) return 0;
    const float time = highway->transition_time;
    const float amount = time < 1 ? time : time < 2 ? 1 : fmaxf(0, 3 - time);
    return amount * amount * (3 - 2 * amount);
}

static inline void highway_transition_tick(Highway *highway, Player *player, const Level *level, float dt) {
    if (dt <= 0) return;
    if (player->dead_time > 0 || player_has_event(player, PEV_RESPAWN)) {
        if (highway->transition) player->demo = 0;
        highway->transition = 0;
        highway->transition_time = 0;
        return;
    }
    const float *triggers = highway_area_triggers;
    if (!highway->transition && !player->demo && !player->hidden) {
        for (unsigned index = 0; index < 2; index++) {
            const unsigned bit = 1u << index;
            if (player->y > triggers[index] + 118.125f ||
                (highway->furthest_y >= triggers[index] - 118.125f && player->y < triggers[index] - 152.125f))
                highway->transition_done |= bit;
            /* Cylinder overlap (Beck radius 34), the same touch that opens MS0006 at the tunnel. */
            if ((highway->transition_done & bit) || player->y + 34 < triggers[index] - 118.125f ||
                player->y - 34 > triggers[index] + 118.125f ||
                player->z + 128 <= (index ? 109.418457f : 497.081177f) ||
                player->z >= (index ? 2668.793457f : 3056.456177f)) continue;
            highway->transition = (int)index + 1;
            highway->transition_done |= bit;
            highway->transition_time = 0;
            /* The tunnel change first stops Beck for White's MS0006 warning; the fade waits for it to close. */
            highway->transition_message = !index;
            highway->transition_seen = 0;
            highway->transition_wait = 0;
            player->demo = 1;
            break;
        }
    }
    if (!highway->transition) return;
    if (highway->transition_message) {
        if (highway->message_busy) highway->transition_seen = 1;
        else if (highway->transition_seen || highway->transition_wait >= .5f) highway->transition_message = 0;
        highway->transition_wait += dt;
        if (highway->transition_message) return;
    }
    const float previous = highway->transition_time;
    highway->transition_time += dt;
    if (previous < 1 && highway->transition_time >= 1) {
        player->y = player->previous_y = highway_area_destinations[highway->transition - 1];
        player->z = player->previous_z = 802.009399f;
        player->vy = player->vz = 0;
        player->grounded = player->dashing = player->swoop = player->hang = 0;
        player->ladder = -1;
        player->facing = 1;
        memset(&player->attack, 0, sizeof(player->attack));
        player_add_event(player, PEV_WARP, player->y, player->z, level->plane_x);
    }
    if (highway->transition_time >= 3) {
        highway->checkpoint_pending = highway->transition;
        /* SubSeq_AreaChange fires Call_ShakeCar once the sunset fade-in finishes. */
        if (highway->transition == 2 && !highway->shake_state) {
            highway->shake_state = 1;
            highway->shake_time = 0;
            highway->traffic_stopped = 1;
        }
        highway->transition = 0;
        player->demo = 0;
    }
}

/* The area change holds Beck and hides the HUD from the trigger until the fade-in ends. */
static inline int highway_hud_hidden(const Highway *highway) {
    return highway->transition != 0;
}

/* Opening, area changes and stage messages hold Beck; lines during the forced scroll or the timed fight do not, as
   standing still there would get him crushed or shot. */
static inline int highway_dialogue_hold(const Highway *highway) {
    return highway->message_open && !highway->scroll.active && highway->timed.state != 1;
}

static inline int highway_input_locked(const Highway *highway) {
    return highway->transition || highway_intro_active(highway) || highway_dialogue_hold(highway);
}

static inline void highway_player_update(Highway *highway, Player *player, const Level *level,
                                         const Character *character, const PlayerInput *input, float dt) {
    const HighwayScroll *scroll = &highway->scroll;
    const float (*previous_boxes)[4] = player->grid.boxes;
    const int previous_count = player->grid.box_count;
    const int capacity = CRATE_MAX + CRATE_WALLS;
    const float (*walls)[4] = scroll->active && scroll->has_walls ? scroll->walls :
                              highway->timed.state == 1 ? highway_timed_walls : NULL;
    int crushed = 0;
    static const PlayerInput no_input;
    /* The frame loop rebuilds player->demo from the tutorial systems, so keep the hold here. */
    highway->dialogue_hold = player->dead_time <= 0 && highway_dialogue_hold(highway);
    highway->input_lock = player->dead_time <= 0 && highway_input_locked(highway);
    if (highway->input_lock) {
        player->demo = 1;
        input = &no_input;
    }
    if (walls && !player->hidden && !player->demo &&
        player->dead_time <= 0 && dt > 0 && previous_count >= 0 && previous_count <= capacity) {
        const float offset = walls == scroll->walls ? highway_scroll_offset(scroll) : 0;
        const float height = player->crouch ? 60 : 128;
        for (int wall = 0; wall < 2; wall++) {
            const float *bounds = walls[wall];
            if (player->z >= bounds[3] || player->z + height <= bounds[1]) continue;
            const float boundary = (wall ? bounds[0] - 34 : bounds[2] + 34) + offset;
            if (wall ? player->y <= boundary : player->y >= boundary) continue;
            const float direction = wall ? -1 : 1;
            const float edge = player->y + direction * 34;
            player->y += collide_sweep(&player->grid, level, player->z + 36, player->z + height - 1,
                                       edge, boundary + direction * 34) - edge;
            if ((boundary - player->y) * direction > .01f) crushed = 1;
            player->vy = wall ? fminf(0, player->vy) : fmaxf(0, player->vy);
        }
        if (previous_count) memcpy(highway->player_boxes, previous_boxes, (size_t)previous_count * sizeof(float[4]));
        for (int wall = 0; wall < 2; wall++) {
            float *bounds = highway->player_boxes[previous_count + wall];
            memcpy(bounds, walls[wall], sizeof(float[4]));
            bounds[0] += offset;
            bounds[2] += offset;
        }
        player->grid.boxes = (const float (*)[4])highway->player_boxes;
        player->grid.box_count = previous_count + 2;
    }
    player_update(player, level, character, input, dt);
    if (crushed) player_kill(player, level->plane_x);
    player->grid.boxes = previous_boxes;
    player->grid.box_count = previous_count;
    highway_transition_tick(highway, player, level, dt);
}

static inline int highway_camera_events(const Highway *highway) {
    int events = highway->scroll.active ? CAMERA_ZONE_HIGHWAY_SCROLL : 0;
    for (int index = 0; index < 2; index++)
        if ((highway->transition_done & (1u << index)) &&
            !(highway->transition == index + 1 && highway->transition_time < 1))
            events |= index ? CAMERA_ZONE_HIGHWAY_SUNSET : CAMERA_ZONE_HIGHWAY_TUNNEL;
    return events;
}

static inline void highway_battle_camera(const Highway *highway, Camera *camera) {
    camera->held_zones = camera->removed_zones = 0;
    for (unsigned index = 0; index < camera->zone_count && index < 64; index++) {
        const CameraZone *zone = &camera->zones[index];
        if ((zone->flags & 3) != 3) continue;
        if (highway->timed.state == 2 && zone->box[0] <= 8769.70703125f && zone->box[2] >= 8769.70703125f &&
            zone->box[1] <= 640 && zone->box[3] >= 640)
            camera->removed_zones |= UINT64_C(1) << index;
        if (zone->box[0] > highway_battle_trigger[0] || zone->box[2] < highway_battle_trigger[2]) continue;
        /* The walls allow Beck's centre just outside the touch brush. Hold the arena until Kismet destroys it. */
        if (highway->battle.state == 1) camera->held_zones |= UINT64_C(1) << index;
        if (highway->battle.state == 2) camera->removed_zones |= UINT64_C(1) << index;
    }
}

static inline int highway_parse(Highway *highway, const Level *level, const uint8_t *data, size_t size) {
    memset(highway, 0, sizeof(*highway));
    highway->support = -1;
    uint32_t version = 0, count = 0;
    if (!data || size < 12 || memcmp(data, "MN9H", 4)) return -1;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    const size_t record_size = version == 1 ? 96 : 104;
    const size_t motion_size = 12 + (size_t)count * record_size;
    const size_t footer = version >= 4 ? 80 : version == 3 ? 48 : 0;
    if ((version < 1 || version > 5) || !count || count > HIGHWAY_MAX_MOVERS || count != level->mover_count ||
        size < motion_size + footer || (version < 5 && size != motion_size + footer)) return -1;
    for (uint32_t index = 0; index < count; index++) {
        const uint8_t *record = data + 12 + (size_t)index * record_size;
        char name[33] = {0};
        memcpy(name, record, 32);
        int32_t flags[4];
        memcpy(flags, record + 32, 16);
        HighwayMotion *motion = &highway->motion[index];
        if (level_mover_find(level, name) != (int)index || flags[0] < 0 || flags[0] > 2 ||
            (flags[0] == 2 && version < 2) ||
            flags[1] < 0 || flags[1] > 1 || flags[2] < 0 || flags[2] > 3 || flags[3] < -1 ||
            flags[3] >= (int)count) goto fail;
        motion->floating = flags[0] == 1;
        motion->boss_cut = flags[0] == 2;
        motion->enabled = flags[1];
        motion->limit = flags[2];
        motion->link = flags[3];
        memcpy(motion->values, record + 48, 48);
        for (int value = 0; value < 12; value++)
            if (!(motion->values[value] >= -100000 && motion->values[value] <= 100000)) goto fail;
        motion->area[0] = -1e9f;
        motion->area[1] = 1e9f;
        if (version >= 2) memcpy(motion->area, record + 96, 8);
        if (!(motion->area[0] >= -1e9f && motion->area[1] <= 1e9f && motion->area[1] > motion->area[0])) goto fail;
        if (motion->values[3] < 0 || motion->values[4] < 0 || motion->values[5] < 0 ||
            motion->values[6] < 0 || motion->values[7] < 0 || motion->values[8] <= 0 ||
            motion->values[9] < 0 || motion->values[10] < 0 || motion->values[11] <= motion->values[10]) goto fail;
    }
    if (version >= 3) {
        float values[12];
        memcpy(values, data + motion_size, sizeof(values));
        for (int index = 0; index < 12; index++)
            if (!(values[index] >= -1e6f && values[index] <= 1e6f)) goto fail;
        if (values[0] >= values[2] || values[1] >= values[3] || values[4] >= values[6] ||
            values[5] >= values[7] || values[8] <= 0 || values[9] <= 0 ||
            values[10] < 0 || values[10] > values[8] || values[11] < values[10] || values[11] > values[8]) goto fail;
        memcpy(highway->scroll.trigger, values, 16);
        memcpy(highway->scroll.bounds, values + 4, 16);
        highway->scroll.duration = values[8];
        highway->scroll.distance = values[9];
        highway->scroll.helper_time = values[10];
        highway->scroll.cut_time = values[11];
    }
    if (version >= 4) {
        memcpy(highway->scroll.walls, data + motion_size + 48, 32);
        for (int wall = 0; wall < 2; wall++) {
            const float *bounds = highway->scroll.walls[wall];
            for (int value = 0; value < 4; value++)
                if (!(bounds[value] >= -1e6f && bounds[value] <= 1e6f)) goto fail;
            if (bounds[0] >= bounds[2] || bounds[1] >= bounds[3]) goto fail;
        }
        if (highway->scroll.walls[0][2] >= highway->scroll.walls[1][0]) goto fail;
        highway->scroll.has_walls = 1;
    }
    if (version == 5 && highway_shake_parse(highway, level, count, data + motion_size + footer,
                                            size - motion_size - footer) != 0) goto fail;
    highway->count = count;
    highway->furthest_y = -1e9f;
    highway_traffic_init(highway, level);
    return 0;
fail:
    memset(highway, 0, sizeof(*highway));
    highway->support = -1;
    return -1;
}

static inline int highway_load(Highway *highway, const Level *level, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    const int result = highway_parse(highway, level, data, size);
    free(data);
    if (result == 0) {
        char sibling[512];
        const char *slash = strrchr(path, '/');
        const size_t prefix = slash ? (size_t)(slash - path + 1) : 0;
        if (prefix + sizeof("cutscene.bin") <= sizeof(sibling)) {
            memcpy(sibling, path, prefix);
            memcpy(sibling + prefix, "vehicle.bin", sizeof("vehicle.bin"));
            data = file_read_all(sibling, &size);
            if (data) {
                const int vehicle_result = highway_vehicle_parse(highway, level, data, size);
                free(data);
                if (vehicle_result != 0) return -1;
            }
            memcpy(sibling + prefix, "demo.bin", sizeof("demo.bin"));
            data = file_read_all(sibling, &size);
            if (data) {
                const int demo_result = highway_demo_parse(highway, level, data, size);
                free(data);
                if (demo_result != 0) return -1;
            }
            memcpy(sibling + prefix, "ride.bin", sizeof("ride.bin"));
            data = file_read_all(sibling, &size);
            if (data) {
                const int ride_result = highway_ride_parse(highway, level, data, size);
                free(data);
                if (ride_result != 0) return -1;
            }
            memcpy(sibling + prefix, "cutscene.bin", sizeof("cutscene.bin"));
            data = file_read_all(sibling, &size);
            if (data) {
                const int cut_result = highway_cut_parse(highway, data, size);
                free(data);
                if (cut_result != 0) return -1;
            }
            memcpy(sibling + prefix, "support.bin", sizeof("support.bin"));
            data = file_read_all(sibling, &size);
            if (data) {
                const int helper_result = highway_helper_parse(highway, level, data, size);
                free(data);
                if (helper_result != 0) return -1;
            }
        }
        /* vehicle.bin resets the scripted marks; the shake cars from motion.bin keep theirs. */
        for (unsigned index = 0; index < highway->shake_count; index++)
            highway->motion[highway->shakes[index].mover].scripted = 1;
    }
    return result;
}

static inline void highway_reset(Highway *highway, Level *level) {
    for (unsigned index = 0; index < highway->count; index++) {
        memset(&level->mover_state[index], 0, sizeof(LevelMoverState));
        highway->motion[index].strength = 0;
        highway->motion[index].active = 0;
        if (highway->motion[index].traffic) {
            highway->motion[index].enabled = 0;
            level->mover_state[index].hidden = level->mover_state[index].destroyed = 1;
        }
    }
    highway->support = -1;
    highway->landing_speed = 0;
    highway->helper_started = 0;
    highway->helper_second_started = 0;
    highway->helper_events = 0;
    highway->helper_time = 0;
    if (highway->helper_count)
        level->mover_state[highway->helper_truck].hidden = level->mover_state[highway->helper_truck].destroyed = 1;
    for (unsigned index = 0; index < highway->ride_count; index++) {
        LevelMoverState *state = &level->mover_state[highway->rides[index].translation.mover];
        state->hidden = state->destroyed = 1;
    }
    highway->furthest_y = -1e9f;
    highway->scroll.time = 0;
    highway->scroll.active = highway->scroll.finished = 0;
    memset(&highway->battle, 0, sizeof(highway->battle));
    memset(&highway->timed, 0, sizeof(highway->timed));
    for (unsigned index = 0; index < highway->car_count; index++) {
        highway->cars[index].time = 0;
        highway->cars[index].started = 0;
    }
    for (unsigned index = 0; index < highway->demo_count; index++) {
        highway->demos[index].cut_done = highway->demos[index].cut_fx_done = 0;
        highway->demos[index].explode_done = highway->demos[index].presentation_done = 0;
    }
    highway->demo_cancelled = 0;
    highway->transition_done = 0;
    highway->transition = 0;
    highway->checkpoint_pending = 0;
    highway->transition_time = 0;
    highway->transition_message = highway->transition_seen = 0;
    highway->transition_wait = 0;
    highway->shake_state = 0;
    highway->shake_time = 0;
    highway->intro_state = 0;
    highway->intro_message = -1;
    highway->intro_time = highway->intro_phase_time = highway->intro_exit_time = 0;
    highway->intro_leaving = 0;
    highway->intro_departure_time = highway->intro_camera_time = 0;
    highway->intro_walking = 0;
    highway->intro_walk_time = 0;
    highway->reward_events = 0;
    highway->dialogue_events = 0;
    highway->demo_rumble = RUMBLE_NONE;
    memset(highway->dialogue_started, 0, sizeof(highway->dialogue_started));
    highway_traffic_init(highway, level);
    level_movers_update(level);
}

static inline int highway_support_at(const Level *level, float y, float feet, float radius) {
    int support = -1;
    float nearest = 4.0f;
    for (uint32_t mover = 0; mover < level->mover_count; mover++) {
        const LevelMoverState *state = &level->mover_state[mover];
        if (state->destroyed) continue;
        const LevelMover *source = &level->movers[mover];
        if (source->bounded && (y + radius * .7f < source->y_min + state->offset[1] ||
                                y - radius * .7f > source->y_max + state->offset[1])) continue;
        for (uint32_t index = 0; index < level->movers[mover].segment_count; index++) {
            const float *segment = level->movers[mover].segments[index];
            const float first = segment[0] + state->offset[1], last = segment[2] + state->offset[1];
            const float left = fminf(first, last), right = fmaxf(first, last);
            if (y + radius * .7f < left || y - radius * .7f > right) continue;
            const float bottom = fminf(segment[1], segment[3]) + state->offset[2];
            const float top = fmaxf(segment[1], segment[3]) + state->offset[2];
            if (feet + nearest < bottom || feet - nearest > top) continue;
            if (fabsf(last - first) < 0.01f) continue;
            const float slope = (segment[3] - segment[1]) / (last - first);
            if (fabsf(slope) > 1.5f) continue;
            for (int probe = -1; probe <= 1; probe++) {
                const float position = y + probe * radius * .7f;
                if (position < left || position > right) continue;
                const float height = segment[1] + state->offset[2] + (position - first) * slope;
                const float distance = fabsf(feet - height);
                if (distance < nearest) { nearest = distance; support = (int)mover; }
            }
        }
    }
    return support;
}

static inline int highway_support_mover(const Player *player, const Level *level) {
    if (!player->grounded || player->dead_time > 0 || player->hidden || player->hang || player->ladder >= 0)
        return -1;
    return highway_support_at(level, player->y, player->z, 34);
}

static inline void highway_clear_arena(Highway *highway, Level *level) {
    highway->demo_cancelled = 1;
    highway->scroll.active = 0;
    highway->scroll.finished = 1;
    for (unsigned index = 0; index < highway->count; index++) {
        if (!highway->motion[index].boss_cut) continue;
        highway->motion[index].active = 1;
        level->mover_state[index].hidden = level->mover_state[index].destroyed = 1;
    }
    level_movers_update(level);
}

/* SubSeq_BossBattleStartScene, 1.5 s after the trigger: ActorFactory_8 spawns bs07_AppearSlash at Note_3 (the cut
   cars' halves fly apart, burning), Destroy_1 removes the cars and PlaySound_5 plays MN9_Gm34_Explo_Cue. */
static inline void highway_clear_arena_effects(Highway *highway, Level *level, EffectWorld *world, AudioMixer *mixer) {
    static const float note[3] = {-277.948914f, 80880.273438f, 439.746979f};
    highway_clear_arena(highway, level);
    fx_kill(world, highway->appear_fx);
    highway->appear_fx = fx_spawn_impact(world, effects_find(world->lib, "bs07_appear_slash"), note);
    if (highway->appear_fx < 0) highway->appear_fx = 0;
    if (mixer && mixer->cue_bank)
        audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "gm34_explode"), 1);
}

/* SetBossReady: Destroy_13 removes the spawned emitter. */
static inline void highway_boss_ready(Highway *highway, EffectWorld *world) {
    if (!highway->appear_fx) return;
    fx_kill(world, highway->appear_fx);
    highway->appear_fx = 0;
}

static inline void highway_carry(Player *player, const Level *level, int support, const float previous[3]) {
    if (support < 0 || (uint32_t)support >= level->mover_count || !player->grounded || player->dead_time > 0)
        return;
    const LevelMoverState *state = &level->mover_state[support];
    if (state->destroyed) return;
    const float sideways = state->offset[1] - previous[1], vertical = state->offset[2] - previous[2];
    const float height = player->crouch ? 60.0f : 128.0f;
    if (sideways != 0) {
        const float direction = sideways < 0 ? -1.0f : 1.0f;
        const float edge = player->y + direction * 34.0f;
        const float wall = collide_sweep(&player->grid, level, player->z + 36.0f, player->z + height - 1.0f,
                                         edge, edge + sideways);
        player->y += wall - edge;
    }
    if (vertical > 0) {
        float ceiling = COLLIDE_NO_CEILING;
        for (int probe = -1; probe <= 1; probe++)
            ceiling = fminf(ceiling, collide_up(&player->grid, level, player->y + probe * 33.0f,
                                               player->z + height, player->z + height + vertical));
        if (COLLIDE_HIT_CEILING(ceiling)) {
            player->z += fmaxf(0, ceiling - player->z - height);
            player_kill(player, level->plane_x);
        } else player->z += vertical;
    } else player->z += vertical;
}

static inline void highway_stream_area(Highway *highway, Level *level) {
    /* Area sublevels stream in under full black: keep the old area until the area change teleports Beck. A finished
       change shows the new area even though Beck only touched the trigger's edge (radius 34). */
    float area_y = highway->furthest_y;
    for (unsigned index = 0; index < 2; index++) {
        if (!(highway->transition_done & (1u << index)) ||
            (highway->transition == (int)index + 1 && highway->transition_time < 1)) {
            area_y = fminf(area_y, highway_area_triggers[index] - 118.125f - 1);
            break;
        }
        area_y = fmaxf(area_y, highway_area_triggers[index] - 118.125f);
    }
    for (unsigned index = 0; index < highway->count; index++) {
        HighwayMotion *motion = &highway->motion[index];
        LevelMoverState *state = &level->mover_state[index];
        const int active = area_y >= motion->area[0] && area_y < motion->area[1];
        if (!active) state->hidden = state->destroyed = 1;
        else if (!motion->active) memset(state, 0, sizeof(*state));
        motion->active = active;
        if (motion->traffic && !motion->enabled) state->hidden = state->destroyed = 1;
    }
}

static inline void highway_update(Highway *highway, Level *level, Player *player, const float camera[3], float dt) {
    if (!highway->count || dt <= 0) {
        highway->demo_rumble = RUMBLE_NONE;
        return;
    }
    highway_scroll_tick(&highway->scroll, player, dt);
    highway->furthest_y = fmaxf(highway->furthest_y, player->y);
    highway_stream_area(highway, level);
    highway_shake_tick(highway, level, dt);
    highway_traffic_tick(highway, level, player, camera, dt);
    const int support = highway_support_mover(player, level);
    float previous[3] = {0};
    if (support >= 0) memcpy(previous, level->mover_state[support].offset, sizeof(previous));
    for (unsigned index = 0; index < highway->count; index++) {
        HighwayMotion *motion = &highway->motion[index];
        LevelMoverState *state = &level->mover_state[index];
        const float *values = motion->values;
        if (!motion->active || !motion->enabled || state->destroyed) continue;
        if (motion->floating) {
            if (support == (int)index && highway->support != support) {
                const float speed = fminf(values[11], fmaxf(values[10], highway->landing_speed));
                motion->strength = values[6] + (speed - values[10]) / (values[11] - values[10]) * values[9];
            }
            motion->strength = fmaxf(0, motion->strength - dt / values[8]);
            const float target = motion->strength > 0 ? -values[5] : 0;
            const float rate = motion->strength > 0 ? motion->strength : values[7];
            const float distance = target - state->offset[2];
            state->offset[2] = distance * distance < .0001f ? target :
                               state->offset[2] + distance * fminf(1, dt * rate);
        } else {
            for (int axis = 0; axis < 3; axis++) state->offset[axis] += values[axis] * dt;
        }
    }
    for (unsigned index = 0; index < highway->count; index++) {
        const HighwayMotion *motion = &highway->motion[index];
        LevelMoverState *state = &level->mover_state[index];
        if (!motion->active || !motion->enabled || motion->floating || state->destroyed) continue;
        const int axis = motion->limit < 2 ? 1 : 2;
        const float direction = motion->limit & 1 ? -1.0f : 1.0f;
        const float location = level->movers[index].location[axis] + state->offset[axis];
        if ((location - camera[axis]) * direction <= motion->values[3]) continue;
        if (motion->link < 0) { state->hidden = state->destroyed = 1; continue; }
        const int link = motion->link;
        for (int component = 0; component < 3; component++)
            state->offset[component] = level->movers[link].location[component] +
                                      level->mover_state[link].offset[component] - level->movers[index].location[component];
        state->offset[axis] -= direction * highway->motion[link].values[4];
    }
    highway_vehicle_tick(highway, level, player, dt);
    highway_demo_tick(highway, level, player, dt);
    highway_ride_tick(highway, level, player, dt);
    highway_helper_tick(highway, level, player, dt);
    level_movers_update(level);
    if (support >= 0 && highway->motion[support].floating) highway_carry(player, level, support, previous);
    highway->support = support;
    highway->landing_speed = player->grounded ? 0 : fabsf(player->vz);
}

static inline void highway_update_actors(Highway *highway, Level *level, Player *player, Enemies *enemies,
                                       Crates *crates, const float camera[3], float dt) {
    int enemy_support[ENEMY_MAX], crate_support[CRATE_MAX];
    float previous[HIGHWAY_MAX_MOVERS][3];
    for (unsigned index = 0; index < highway->count; index++)
        memcpy(previous[index], level->mover_state[index].offset, sizeof(previous[index]));
    for (int index = 0; index < enemies->count; index++) {
        const Enemy *enemy = &enemies->e[index];
        float bounds[4];
        enemy_collision_box(enemy, bounds);
        enemy_support[index] = enemy->alive && enemy->grounded && enemy->carry < 0 ?
            highway_support_at(level, enemy->y, bounds[1], (bounds[2] - bounds[0]) * .5f) : -1;
    }
    for (int index = 0; index < crates->count; index++) {
        const Crate *crate = &crates->c[index];
        const CrateKind *kind = &crates->kinds[crate->kind];
        crate_support[index] = crate->alive && crate->grounded ?
            highway_support_at(level, crate->y, crate->z + kind->bottom, kind->half_width) : -1;
    }
    for (int pass = 0; pass < crates->count; pass++) {
        int changed = 0;
        for (int index = 0; index < crates->count; index++) {
            const Crate *crate = &crates->c[index];
            if (crate_support[index] >= 0 || !crate->alive || !crate->grounded) continue;
            const CrateKind *kind = &crates->kinds[crate->kind];
            for (int parent = 0; parent < crates->count; parent++) {
                const Crate *base = &crates->c[parent];
                const CrateKind *base_kind = &crates->kinds[base->kind];
                if (parent == index || !base->alive || crate_support[parent] < 0 ||
                    fabsf(base->y - crate->y) >= base_kind->half_width + kind->half_width ||
                    fabsf(base->z + base_kind->top - crate->z - kind->bottom) > 4) continue;
                crate_support[index] = crate_support[parent];
                changed = 1;
                break;
            }
        }
        if (!changed) break;
    }
    highway_update(highway, level, player, camera, dt);
    for (int index = 0; index < enemies->count; index++) {
        const int support = enemy_support[index];
        if (support < 0 || !highway->motion[support].floating || level->mover_state[support].destroyed) continue;
        Enemy *enemy = &enemies->e[index];
        const float sideways = level->mover_state[support].offset[1] - previous[support][1];
        const float vertical = level->mover_state[support].offset[2] - previous[support][2];
        enemy->y += sideways;
        enemy->z += vertical;
        enemy->base_y += sideways;
        enemy->base_z += vertical;
    }
    for (int index = 0; index < crates->count; index++) {
        const int support = crate_support[index];
        if (support < 0 || !highway->motion[support].floating || level->mover_state[support].destroyed) continue;
        crates->c[index].y += level->mover_state[support].offset[1] - previous[support][1];
        crates->c[index].z += level->mover_state[support].offset[2] - previous[support][2];
    }
    crates_refresh(crates, &player->grid);
}

static inline unsigned highway_checkpoint_areas(const Player *p) {
    unsigned areas = 0;
    for (unsigned index = 0; index < 2; index++)
        if (p->y >= highway_area_triggers[index] - 118.125f) areas |= 1u << index;
    if (p->checkpoint_volume == HIGHWAY_CHECKPOINT_TUNNEL) areas |= 1;
    if (p->checkpoint_volume == HIGHWAY_CHECKPOINT_SUNSET) areas |= 3;
    return areas;
}

static inline void highway_events(Highway *highway, Level *level, Player *player) {
    if (highway->count && highway->checkpoint_pending && !highway->transition && player->grounded &&
        !player->demo && !player->hidden && player->dead_time <= 0 &&
        !player_has_event(player, PEV_RESPAWN) && !player_has_event(player, PEV_WARP)) {
        player->checkpoint[0] = player->y;
        player->checkpoint[1] = player->z;
        player->checkpoint_volume = highway->checkpoint_pending == 1 ?
                                    HIGHWAY_CHECKPOINT_TUNNEL : HIGHWAY_CHECKPOINT_SUNSET;
        highway->checkpoint_pending = 0;
        player_add_event(player, PEV_CHECKPOINT, player->y, player->z, level->plane_x);
    }
    if (highway->count && player_has_event(player, PEV_CHECKPOINT)) {
        const int support = highway_support_mover(player, level);
        if (support >= 0) {
            player->checkpoint[0] -= level->mover_state[support].offset[1];
            player->checkpoint[1] -= level->mover_state[support].offset[2];
        }
    }
    if (highway->count && player_has_event(player, PEV_RESPAWN)) {
        highway_reset(highway, level);
        /* A restart beyond an area trigger: SubSeq_AreaChange teleports straight there (no fade, no Call_ShakeCar). */
        highway->transition_done |= highway_checkpoint_areas(player);
        float ground = COLLIDE_NO_GROUND;
        for (int probe = -1; probe <= 1; probe++)
            ground = fmaxf(ground, collide_down(&player->grid, level, player->y + probe * 34.0f * .5f,
                                               player->checkpoint[1] + 64.0f, player->checkpoint[1] - 400.0f));
        if (COLLIDE_HIT_GROUND(ground)) {
            player->z = player->previous_z = ground;
            player->grounded = 1;
        }
    }
}
#endif