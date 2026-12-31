#ifndef MN9_PLAYER_SELECT_H
#define MN9_PLAYER_SELECT_H
/* Who plays a stage: Beck, Call (call.bin, base game) or Ray (the Ray DLC's files, only when imported). The stage
   select asks after Start whenever more than Beck is available. Paths are relative to the data folder. */
#include "pause_menu.h"
#include "player.h"
#include "stage_select.h"

#define CALL_MODEL "call.bin"
#define CALL_AUDIO "call-audio.bin"
#define RAY_MODEL "dlc/ray/ray.bin"
#define RAY_AUDIO "dlc/ray/audio.bin"
#define RAY_EFFECTS "dlc/ray/effects.bin"
#define RAY_SELECT "dlc/ray/select.bin"
#define RAY_EXPLAIN_AUDIO "dlc/ray/explain-audio.bin"
#define RAY_BIT "dlc/ray/bit.bin"
#define RAY_TRAY "dlc/ray/formtray.bin"  /* CokRay's frameFace: her code icons (src/form_tray.h) */
#define RAY_STAGE_LEVEL "stages/ray/level.bin"
static const char *const PLAYER_CHARACTER_NAMES[PLAYER_CHARACTERS] = {"Beck", "Call", "Ray"};

/* Placeholder for the later Options switch that offers Call: on until that row exists. */
static inline int call_selection_enabled(const GraphicsSettings *g) {
    (void)g;
    return 1;
}

/* Bit n: character n can be chosen. call_files / ray_files: all of that character's files exist; ray_cleared: her
   stage is cleared (MN9DLCData_Pl opens Ray with it), else the Unlock Ray cheat lets her in. */
static inline unsigned player_characters(const GraphicsSettings *g, int call_files, int ray_files, int ray_cleared) {
    return 1u | (call_files && call_selection_enabled(g) ? 1u << PLAYER_CALL : 0u) |
           (ray_files && (ray_cleared || g->unlock_ray) ? 1u << PLAYER_RAY : 0u);
}

/* StageSelect.options: the Ray stage only with its files, every stage with the Unlock all stages cheat. */
static inline unsigned player_stage_options(const GraphicsSettings *g, int ray_stage_files) {
    return (ray_stage_files ? STAGE_OPT_RAY : 0u) | (g->unlock_stages ? STAGE_OPT_ALL : 0u);
}

#endif
