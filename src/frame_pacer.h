#ifndef MN9_FRAME_PACER_H
#define MN9_FRAME_PACER_H

#include <stdint.h>

static inline uint64_t frame_pacer_wait(uint64_t *deadline, uint64_t now, unsigned fps) {
    if (!fps) {
        *deadline = 0;
        return 0;
    }
    const uint64_t period = (1000000u + fps / 2) / fps;
    if (!*deadline || (now >= *deadline && now - *deadline >= period)) *deadline = now;
    const uint64_t wait = now < *deadline ? *deadline - now : 0;
    *deadline += period;
    return wait;
}

#endif
