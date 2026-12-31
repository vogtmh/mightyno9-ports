#ifndef MN9_RETRO_HERO_H
#define MN9_RETRO_HERO_H
/* The optional Retro Hero DLC (asset-importer export/retro_hero.rs): Beck's 8-bit standard form for gameplay and
   cinematics plus his retro sounds. The original switched to it on Maniac difficulty; here it is a Graphics option,
   offered only while every file exists. The files share beck.bin's skeleton, clips and sockets, so the game swaps
   them in place. Paths are relative to the data folder. */
#include "pause_menu.h"

#define RETRO_HERO_BECK "dlc/retrohero/beck.bin"
#define RETRO_HERO_LAB_BECK "dlc/retrohero/lab-beck.bin"
#define RETRO_HERO_AUDIO "dlc/retrohero/audio.bin"
#define RETRO_HERO_FILE_COUNT 3
static const char *const RETRO_HERO_FILES[RETRO_HERO_FILE_COUNT] = {RETRO_HERO_BECK, RETRO_HERO_LAB_BECK,
                                                                    RETRO_HERO_AUDIO};

/* After an availability check: the Graphics row exists only while the DLC does, and without it the look is off.
   Returns the look to use. */
static inline int retro_hero_check(PauseMenu *m, GraphicsSettings *g, int available) {
    m->retro_hero = available;
    if (!available) g->retro_hero = 0;
    return g->retro_hero;
}

#endif
