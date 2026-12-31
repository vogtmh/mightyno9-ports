#ifndef MN9_ROOF_MATERIAL_H
#define MN9_ROOF_MATERIAL_H
#include <stddef.h>
#include <stdint.h>

#include "level.h"

/* Painted-roof material sidecar (tools/export_roof_test.js, MNRT v5), bound to one level file by checksum.
   Textures: 5 material maps (base, paint, normal, reflection, reflection mask), lightmap pairs (average,
   directional), then L8 shadow maps. Records replace whole level batches; frames are per-vertex tangent,
   bitangent and normal (3 x float3, 36 bytes). */
enum { ROOF_MATERIAL_MAPS = 5, ROOF_FRAME_BYTES = 36 };

typedef struct {
    uint32_t texture_count, record_count, batch_count;
    uint32_t *samplers;          /* bit 0 sRGB; bits 8-9 / 16-17 U / V address: repeat, clamp, mirror */
    LevelTexture *textures;
    uint32_t *offsets;           /* per level batch: frame byte offset, UINT32_MAX = not a roof batch */
    uint32_t *pairs, *shadows;   /* per level batch: lightmap pair, shadow texture index */
    float (*params)[13];         /* lightmap scales[6], shadow UV transform[4], shadow bias/scale/exponent[3] */
    const uint8_t *frames;
    size_t frames_size;
    uint8_t *data;
} RoofMaterial;

/* 0 on success; -1 if missing, corrupt or built for another level. */
int roof_material_load(RoofMaterial *r, const char *path, const Level *level);
void roof_material_free(RoofMaterial *r);
uint32_t roof_material_checksum(const uint8_t *p, size_t n);

#endif
