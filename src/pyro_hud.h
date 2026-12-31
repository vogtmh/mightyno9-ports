#ifndef MN9_PYRO_HUD_H
#define MN9_PYRO_HUD_H

#include "absorb_fx.h"
#include "start_effect.h"

#define PYRO_HUD_FRAMES 241
#define PYRO_HUD_QUADS 32

static inline int pyro_hud_frame(const Player *p) {
    if (p->character != PLAYER_BECK || p->weapon != PLAYER_WEAPON_PYRO ||
        p->hidden || p->dead_time > 0.0f || p->attack.state != ATTACK_CHARGE ||
        p->attack.level < 1 || p->attack.level > 5) return -1;
    const int level = p->attack.level;
    if (level == 5) return 240;
    static const float starts[] = {0, 0.01f, 2, 4, 8};
    static const float durations[] = {0, 1.99f, 2, 4, 1};
    const float progress = (p->attack.charge - starts[level]) / durations[level];
    const int phase = (int)fminf(59, fmaxf(0, floorf(progress * 60)));
    return (level - 1) * 60 + phase;
}

static inline int pyro_hud_quads(const StartEffect *assets, const Player *p, const View *view,
                                 const Camera *camera, MessageQuad *out, int capacity) {
    const int index = pyro_hud_frame(p);
    if (index < 0 || assets->frame_count != PYRO_HUD_FRAMES) return 0;
    /* MN9CokMain.GetFootPos2D: Root socket, 40 world units below Beck's feet. */
    const float position[3] = {p->plane_x, p->y, p->z - 40};
    float screen[2];
    if (!absorb_project(view, camera, position, screen)) return 0;
    const StartFrame *frame = &assets->frames[index];
    int written = 0;
    for (uint32_t i = 0; i < frame->count && written < capacity; i++) {
        const StartQuad *source = &assets->quads[frame->first + i];
        MessageQuad *quad = &out[written++];
        quad->texture = source->additive ? ~source->texture : source->texture;
        memcpy(quad->mul, source->mul, sizeof(quad->mul));
        memcpy(quad->add, source->add, sizeof(quad->add));
        quad->uv[0] = quad->uv[1] = 0;
        quad->uv[2] = quad->uv[3] = 1;
        for (int corner = 0; corner < 4; corner++) {
            quad->corners[corner][0] = source->corners[corner][0] + screen[0];
            quad->corners[corner][1] = source->corners[corner][1] + screen[1] - 2;
        }
    }
    return written;
}

#endif
