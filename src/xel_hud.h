#ifndef MN9_XEL_HUD_H
#define MN9_XEL_HUD_H

#include "absorb_fx.h"
#include "start_effect.h"

#define XEL_HUD_QUADS 64

static inline int xel_hud_frame(const Player *player, int kind) {
    int elapsed = (int)((1.0f - player->xel_time[kind] / ACXEL_DURATION) * 600.0f) - 1;
    if (elapsed < 0) elapsed = 0;
    if (elapsed > 599) elapsed = 599;
    return kind * 600 + elapsed;
}

static inline int xel_hud_quads(const StartEffect *assets, const Player *player, const View *view,
                               const Camera *camera, MessageQuad *out, int capacity) {
    if (assets->frame_count != 1802 || player->hidden || player->dead_time > 0.0f) return 0;
    const float position[3] = {player->plane_x, player->y, player->z + BECK_GAUGE_HEIGHT + 20.0f};
    float screen[2] = {0};
    const int visible = absorb_project(view, camera, position, screen);
    int kinds[3], count = 0, written = 0;
    for (int kind = 0; kind < 3; kind++) {
        if (!visible || player->xel_time[kind] <= 0.0f) continue;
        int slot = count++;
        while (slot > 0 && player->xel_order[kinds[slot - 1]] > player->xel_order[kind]) {
            kinds[slot] = kinds[slot - 1];
            slot--;
        }
        kinds[slot] = kind;
    }
    for (int slot = 0; slot < count; slot++) {
        const int kind = kinds[slot];
        const float origin_x = screen[0] + (slot - (count - 1) * 0.5f) * 30.0f, origin_y = screen[1];
        const StartFrame *frame = &assets->frames[xel_hud_frame(player, kind)];
        for (uint32_t index = 0; index < frame->count && written < capacity; index++) {
            const StartQuad *source = &assets->quads[frame->first + index];
            MessageQuad *quad = &out[written++];
            quad->texture = source->additive ? ~source->texture : source->texture;
            memcpy(quad->mul, source->mul, sizeof(quad->mul));
            memcpy(quad->add, source->add, sizeof(quad->add));
            quad->uv[0] = quad->uv[1] = 0.0f;
            quad->uv[2] = quad->uv[3] = 1.0f;
            for (int corner = 0; corner < 4; corner++) {
                quad->corners[corner][0] = source->corners[corner][0] + origin_x;
                quad->corners[corner][1] = source->corners[corner][1] + origin_y - 2.0f;
            }
        }
    }
    return written;
}

#endif