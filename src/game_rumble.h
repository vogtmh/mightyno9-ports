#ifndef MN9_GAME_RUMBLE_H
#define MN9_GAME_RUMBLE_H

#include <stdint.h>

/* Ordered by strength and priority. A weaker cue must not cut off one already playing. */
typedef enum {
    RUMBLE_NONE, RUMBLE_TICK, RUMBLE_LIGHT, RUMBLE_HIT, RUMBLE_THUD, RUMBLE_HEAVY, RUMBLE_DAMAGE
} GameRumbleCue;

typedef struct { unsigned low, high, ms; } GameRumblePulse;
typedef struct { GameRumbleCue active; uint64_t until_us; } GameRumble;

static inline void game_rumble_offer(GameRumbleCue *strongest, GameRumbleCue cue) {
    if (cue > *strongest) *strongest = cue;
}

static inline GameRumblePulse game_rumble_begin(GameRumble *r, GameRumbleCue cue, uint64_t now_us) {
    static const GameRumblePulse pulses[] = {
        [RUMBLE_TICK]   = {65535 / 16, 65535 / 5,  45},
        [RUMBLE_LIGHT]  = {65535 / 8, 65535 / 4,   65},
        [RUMBLE_HIT]    = {65535 / 3, 65535 / 3,   90},
        [RUMBLE_THUD]   = {65535 / 2, 65535 / 4,  125},
        [RUMBLE_HEAVY]  = {65535 * 3 / 4, 65535 * 2 / 5, 175},
        /* ForceFeedbackWaveformDamage: steady approximation of the noisy left motor. */
        [RUMBLE_DAMAGE] = {65535 / 2, 65535 * 2 / 5, 500},
    };
    if (cue == RUMBLE_NONE || (now_us < r->until_us && cue <= r->active && cue != RUMBLE_DAMAGE))
        return (GameRumblePulse){0};
    const GameRumblePulse pulse = pulses[cue];
    *r = (GameRumble){cue, now_us + (uint64_t)pulse.ms * 1000};
    return pulse;
}

#endif
