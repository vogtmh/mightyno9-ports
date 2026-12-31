#ifndef MN9_WEAPON_TEXTURE_H
#define MN9_WEAPON_TEXTURE_H
#include "character.h"
#define WEAPON_TEXTURE_FRAMES 8
#define WEAPON_TEXTURE_SECTIONS 64
typedef struct {
    LevelTexture *textures;
    unsigned count;
    int section[WEAPON_TEXTURE_SECTIONS]; /* first animation texture, or -1 */
} WeaponTextures;
/* Optional original Shot_B RGBA8 (128x8). Failure leaves normal rendering available. */
int weapon_textures_load(WeaponTextures *w, const Character *c, const char *path);
void weapon_textures_free(WeaponTextures *w);
int weapon_texture_index(const WeaponTextures *w, unsigned section, int photon, int buster, float shot_time);
#endif