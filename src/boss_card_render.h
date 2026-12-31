#ifndef MN9_BOSS_CARD_RENDER_H
#define MN9_BOSS_CARD_RENDER_H

#include "stage_select.h"

enum { BOSS_POSE_WORLD = 1, BOSS_POSE_CARD = 2 };

static inline unsigned boss_pose_pass(int valid, int foreground, int world_visible) {
    if (!valid) return 0;
    return foreground ? BOSS_POSE_CARD : world_visible ? BOSS_POSE_WORLD : 0;
}

enum { CARD_RENDER_REDUCED_SCENE = 1, CARD_RENDER_SIMPLE_BLOOM = 2, CARD_RENDER_QUARTER_FX = 4 };

static inline unsigned boss_card_render_flags(int vita, int stage, int tick) {
    if (!vita || tick < 0) return 0;
    switch (stage) {
    case STAGE_CITY:
    case STAGE_PRISON: return CARD_RENDER_REDUCED_SCENE | CARD_RENDER_SIMPLE_BLOOM;
    case STAGE_ROBOT_FACTORY: return CARD_RENDER_REDUCED_SCENE;
    case STAGE_MILITARY_BASE: return CARD_RENDER_SIMPLE_BLOOM;
    case STAGE_OIL_PLATFORM: return CARD_RENDER_QUARTER_FX;
    default: return 0;
    }
}

#endif
