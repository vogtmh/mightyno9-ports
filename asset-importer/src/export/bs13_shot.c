#include "bs13_shot.h"

/* Bakes the shot atlas from an unpacked effects bank. Returns malloc'd RGBA8 pixels or NULL; free with mn9_free. */
uint8_t *mn9_bs13_shot_atlas(const uint8_t *bank, size_t size, int hq, uint32_t *width, uint32_t *height) {
    EffectLibrary library;
    LevelTexture texture;
    char error[256];
    uint8_t *copy = malloc(size), *pixels = NULL;
    if (!copy) return NULL;
    memcpy(copy, bank, size);
    if (effects_load_memory(&library, copy, size, "effects.bin", error, sizeof(error)) == 0) {
        pixels = bs13_shot_atlas(&library, &texture, hq);
        effects_free(&library);
    }
    if (pixels) *width = texture.width, *height = texture.height;
    return pixels;
}

void mn9_free(void *pointer) { free(pointer); }
