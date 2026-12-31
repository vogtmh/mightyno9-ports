#ifndef MN9_HEALTH_BAR_H
#define MN9_HEALTH_BAR_H
/* Port: three health tiers instead of stocks (docs/port-design-choices.md G11).
   The Aurora material spans the whole bar; the segments only mask its filled area. */
#include <math.h>
#include "player.h"

static inline float health_bar_fraction(float health) {
    const float m = (float)PLAYER_MAX_HEALTH;
    const float h = fminf(fmaxf(health, 0.0f), (float)PLAYER_BOOST_HEALTH);
    return h <= m ? 0.5f * h / m : 0.5f + 0.25f * (h - m) / m;
}

#define HEALTH_BAR_WIDTH 192.0f
#define HEALTH_BAR_GAP 5.0f
#define HEALTH_BAR_LENGTH (HEALTH_BAR_WIDTH - 2.0f * HEALTH_BAR_GAP)
#define HEALTH_BAR_OVERLAP 12.0f
static const float health_bar_borders[4] = {0.0f, 0.5f, 0.75f, 1.0f};
static inline float health_bar_segment_start(int k) {
    return HEALTH_BAR_LENGTH * health_bar_borders[k] + (float)k * HEALTH_BAR_GAP;
}
static inline float health_bar_segment_end(int k) {
    return HEALTH_BAR_LENGTH * health_bar_borders[k + 1] + (float)k * HEALTH_BAR_GAP;
}
static inline float health_bar_end(float health) {
    const float f = health_bar_fraction(health) * HEALTH_BAR_LENGTH;
    return f + (f > HEALTH_BAR_LENGTH * 0.75f ? 2.0f : f > HEALTH_BAR_LENGTH * 0.5f ? 1.0f : 0.0f) * HEALTH_BAR_GAP;
}

typedef struct {
    int health, tier;
    float time, change; /* animation clock; seconds since a tier gain, -1 = none */
    float from, previous, age; /* gain starts here; damage echo; seconds since a health change */
    float alert; /* original low-health warning timeline, -1 = neutral */
} HealthBarFx;

#define HEALTH_ALERT_FRAMES 34.0f

static inline void health_bar_reset(HealthBarFx *f) {
    *f = (HealthBarFx){.health = -1, .change = -1.0f, .age = 10.0f, .alert = -1.0f};
}

static inline float health_bar_displayed(const HealthBarFx *f) {
    const float remaining = 1.0f - fminf(1.0f, f->age / 0.55f);
    return f->health > f->from ? f->health + (f->from - f->health) * remaining * remaining * remaining : f->health;
}

/* Drops caused by damage are immediate with a fading echo. Resets/respawns snap without an echo. */
static inline void health_bar_update(HealthBarFx *f, const Player *p, float dt) {
    const int tier = player_health_tier(p->health);
    f->time += dt;
    f->age += dt;
    if (f->change >= 0.0f) f->change += dt;
    if (p->health != f->health) {
        const int reset = f->health <= 0 || player_has_event(p, PEV_RESPAWN) || player_has_event(p, PEV_WARP) ||
                          (p->health < f->health && p->hurt_time <= 0.0f && !player_has_event(p, PEV_HURT));
        const float displayed = health_bar_displayed(f);
        f->previous = reset ? (float)p->health : (float)f->health;
        f->from = reset || p->health < f->health ? (float)p->health : displayed;
        f->age = reset ? 10.0f : 0.0f;
        if (reset) f->change = -1.0f;
        else if (tier > f->tier) f->change = 0.0f;
        else if (tier < f->tier) f->change = -1.0f;
    }
    f->health = p->health;
    f->tier = tier;
    /* frameHpBase 'alert': frames 5..39; frame 17 stops there once dead. */
    if (!p->moribund) f->alert = -1.0f;
    else if (f->alert < 0.0f) f->alert = 0.0f;
    else {
        const float next = f->alert + dt * 60.0f;
        f->alert = p->health <= 0 && f->alert <= 12.0f && next >= 12.0f ? 12.0f : fmodf(next, HEALTH_ALERT_FRAMES);
    }
}

static inline float health_bar_alert(const HealthBarFx *f) {
    if (f->alert < 0.0f) return -1.0f;
    return f->alert < 12.0f ? f->alert / 12.0f : f->alert < 22.0f ? 1.0f : (HEALTH_ALERT_FRAMES - f->alert) / 12.0f;
}

static inline float health_bar_flash(const HealthBarFx *f) {
    return f->change < 0.0f ? 0.0f : 0.2f * fmaxf(0.0f, 1.0f - f->change / 0.5f);
}

static inline float health_bar_echo(const HealthBarFx *f) {
    return f->previous > f->health ? 0.4f * fmaxf(0.0f, 1.0f - f->age / 0.7f) : 0.0f;
}

#endif
