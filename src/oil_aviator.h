#ifndef MN9_OIL_AVIATOR_H
#define MN9_OIL_AVIATOR_H

#include "stage_dialogue.h"
#include "stage_flight.h"

typedef struct {
    float time[5];
    int enabled, second_trigger, departure_trigger;
} OilAviator;

/* Map11_OIL_Persistent00: SubSeq_Bs06_Demo_0 and SubSeq_Gm16_plural_1.Sequence_5. */
static const StageFlightKey oil_aviator_first[] = {
    {0, 0, 0, 0, 0, -90}, {2.9f, 5792, 0, 0, 0, -90},
};
static const StageFlightKey oil_aviator_second[] = {
    {0, 0, 368, 0, 0, -56.25f}, {.555f, 561, -33, -414, -22.52f, -40.43f},
    {.834f, 902, -319, -560, -11.07f, -44.80f}, {1.138f, 1158, -677, -568, -4.75f, -184.53f},
    {1.482f, 1144, -849, -576, 0, -337.50f}, {1.792f, 1031, -758, -608, 0, -343.13f},
    {2.461f, 1004, -741, -576, 0, -354.38f}, {2.708f, 1044, -767, -512, 0, -348.75f},
    {2.937f, 1112, -860, -397, 0, -344.31f}, {3.283f, 1242, -1205, -77, 0, -333.06f},
    {3.7f, 1447, -1748, 368, 0, -331.88f},
};
static const StageFlightKey oil_aviator_third[] = {
    {0, 0, 368, 0, 0, -56.25f}, {.15f, 99, 154, 99, -1.38f, -145.57f},
    {4, 6498, -10622, 1947, -1.38f, -146.38f},
};
static const StageFlightKey oil_aviator_strike[] = {
    {0, 0, 0, 0, 0, -90}, {2.4f, 9892, 0, 0, 0, -90},
};
static const StageFlightKey oil_aviator_leave[] = {
    {0, 0, 0, 0, 0, 0}, {.457f, -139, 357, -334, 0, -24.32f},
    {.850f, -198, 970, -406, 0, -31.66f}, {1.151f, -221, 1468, -342, 0, -40.47f},
    {1.681f, -246, 2407, -170, 0, -46.12f}, {2.026f, -261, 2904, -228, 0, -60.16f},
    {2.338f, -194, 2880, -408, 0, -60.16f}, {3.860f, -288, 1362, -256, 0, -60.16f},
    {4.530f, -324, 843, -230, 0, -60.16f}, {5.300f, -365, 103, -288, 0, -60.16f},
    {6.260f, -372, 99, -288, 0, -60.16f}, {7.760f, -388, 90, 3242, 0, -60.16f},
};

static inline OilAviator oil_aviator_begin(int enabled) {
    return (OilAviator){.time = {-1, -1, -1, -1, -1}, .enabled = enabled};
}

static inline int oil_aviator_touch(const Player *p, float y, float z, float half) {
    return fabsf(p->y - y) < 153.6875f && fabsf(p->z + 64 - z) < half + 64;
}

/* Returns a mask of the five Gm16 AtkBreak events crossed this frame. */
static inline unsigned oil_aviator_update(OilAviator *s, const Player *p, StageDialogueRun *run, float dt) {
    if (!s->enabled || p->dead_time > 0) return 0;
    const float prev = s->time[3];
    for (int i = 0; i < 5; i++) if (s->time[i] >= 0) s->time[i] += dt;
    if (s->time[0] < 0 && oil_aviator_touch(p, 13647.03f, 1973.18f, 1089.06f)) {
        s->time[0] = 0;
        stage_dialogue_trigger(run, 1);
    }
    if (oil_aviator_touch(p, 14764.08f, 2503.21f, 200)) s->second_trigger = 1;
    if (s->time[1] < 0 && s->time[0] >= 2.9f && s->second_trigger && !stage_dialogue_busy(run, 1)) {
        s->time[1] = 0;
        stage_dialogue_trigger(run, 2);
    }
    if (s->time[2] < 0 && s->time[1] >= 4.2f && !stage_dialogue_busy(run, 2)) {
        s->time[2] = 0;
        stage_dialogue_trigger(run, 3);
    }
    if (s->time[3] < 0 && oil_aviator_touch(p, 58493.14f, 2278.13f, 1089.06f)) {
        s->time[3] = 0;
        stage_dialogue_trigger(run, 14);
    }
    if (oil_aviator_touch(p, 60069.13f, 2698.85f, 1089.06f)) s->departure_trigger = 1;
    if (s->time[4] < 0 && s->time[3] >= 2.4f && !stage_dialogue_busy(run, 14) && s->departure_trigger) {
        s->time[4] = 0;
        stage_dialogue_trigger(run, 15);
    }
    static const float times[] = {1.107657f, 1.37f, 1.639971f, 1.916964f, 2.194512f};
    unsigned hits = 0;
    for (int i = 0; i < 5; i++) if (prev < times[i] && s->time[3] >= times[i]) hits |= 1u << i;
    return hits;
}

static inline int oil_aviator_pose(const OilAviator *s, const Character *c, AnimLayer *layer, float model[12]) {
    if (!s->enabled) return 0;
    static const float origin[][3] = {{438.36f, 12140.9f, 2400}, {-825.64f, 17836.9f, 2736}, {-825.64f, 13922.9f, 1040},
                                      {1184, 54404.48f, 2712}, {400, 64244.48f, 2802}};
    static const float durations[] = {2.9f, 3.7f, 4, 2.4f, 7.76f};
    static const float yaw[] = {90, 270, 90, 90, 180};
    for (int i = 4; i >= 0; i--) {
        const float t = s->time[i];
        if (t < 0 || t >= durations[i]) continue;
        const char *clip = "Bs06_SPAttackDash";
        float anim = t;
        StageFlightKey k;
        if (i == 0) k = STAGE_FLIGHT_SAMPLE(oil_aviator_first, t);
        else if (i == 1) {
            k = STAGE_FLIGHT_SAMPLE(oil_aviator_second, t);
            static const char *const clips[] = {"Bs06_LocahuntFly_In", "Bs06_LocahuntFly_Flat", "Bs06_LocahuntFly_Rise",
                                               "Bs06_LocahuntFly_Stop", "Bs06_Stay"};
            static const float at[] = {0, .915f, 1.382f, 1.749f, 2.462f};
            int j = 0;
            while (j < 4 && t >= at[j + 1]) j++;
            clip = clips[j];
            anim = t - at[j];
        } else if (i == 2) k = STAGE_FLIGHT_SAMPLE(oil_aviator_third, t);
        else if (i == 3) k = STAGE_FLIGHT_SAMPLE(oil_aviator_strike, t);
        else {
            k = STAGE_FLIGHT_SAMPLE(oil_aviator_leave, t);
            clip = t < 2.026f ? "Bs06_Fly_in" : t < 6.26f ? "Bs06_Fly_out" : "Bs06_OutC_Loop";
            anim = t - (t < 2.026f ? 0 : t < 6.26f ? 2.026f : 6.26f);
        }
        const float cs = cosf(yaw[i] * STAGE_FLIGHT_DEG), sn = sinf(yaw[i] * STAGE_FLIGHT_DEG);
        const float x = k.x;
        k.x = x * cs - k.y * sn;
        k.y = x * sn + k.y * cs;
        k.yaw += yaw[i] - 90;
        const float roll = i == 3 ? 360 * fminf(1, fmaxf(0, (t - .6f) / 1.6f)) : 0;
        stage_flight_model(k, origin[i], roll, model);
        *layer = (AnimLayer){character_clip(c, clip), anim, 1};
        if (layer->clip < 0) layer->clip = character_clip(c, "Bs06_FlyMove");
        return layer->clip >= 0;
    }
    return 0;
}

#endif
