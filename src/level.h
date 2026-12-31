#ifndef MN9_LEVEL_H
#define MN9_LEVEL_H
#include <stddef.h>
#include <stdint.h>

enum { TEX_DXT1 = 1, TEX_DXT5 = 3, TEX_RGBA8 = 8, TEX_RGB565 = 9, TEX_L8 = 10 };
enum { BATCH_ALPHA = 1, BATCH_ADDITIVE = 2, BATCH_TWO_SIDED = 4, BATCH_MASKED = 8 };
/* Runtime-only classification; existing MN9L files need no re-export. */
#define BATCH_SURFACE_OVERLAY 16
#define LEVEL_GLOW_SLOTS 2
#define SURFACE_OVERLAY_DEPTH_UNITS 2
/* Sky material (src/sky.h): diffuse is its zenith-horizon gradient, diffuse + 1 the Sky_Ps4 cloud masks. */
#define BATCH_SKY 32
/* With BATCH_SKY: M_MN_Sky01 (src/sky.h), diffuse is its colour table over (cloud mask, v), diffuse + 1 the L8 cloud
   masks; the sun is drawn per pixel. */
#define BATCH_SKY_LUT 2048
/* Time-animated materials (src/material_fx.h); extra textures follow diffuse. */
#define BATCH_LED 64
#define BATCH_HOLO 128
/* Exported emissive layer on exactly its base surface: gets the surface-overlay depth bias. */
#define BATCH_EMISSIVE_OVERLAY 256
/* Emission scaled by an MN9T flicker curve (index in flag bits 16..23; src/street_lights.h). */
#define BATCH_FLICKER 512
#define BATCH_FLICKER_CURVE(flags) ((int)(((flags) >> 16) & 0xFFu))
/* Non-flickering Colosseum sky variants: BATCH_SKY is the opening dome; otherwise the gameplay backdrop. */
#define BATCH_COLO_SKY_VARIANT (1u << 22)
/* Gm12 big monitor (src/tutorial_monitor.h): diffuse + 0..7 = M_Gm12's textures, uv1 = the mesh's second UV set. */
#define BATCH_MONITOR 1024
/* With only BATCH_ALPHA (+ TWO_SIDED for the sheets): Capitol fountain, diffuse alpha is the panned mask. */
#define BATCH_FOUNTAIN (1u << 23)
/* The same bit on an additive, non-flickering layer: M_CH_BOX00's circuit lines (src/material_fx.h), diffuse = their
   still glow, diffuse + 1 = the mask the pulses run along. */
#define BATCH_CHALLENGE_BOX (1u << 23)
static inline int batch_challenge_box(uint32_t flags) {
    return (flags & (BATCH_ADDITIVE | BATCH_CHALLENGE_BOX | BATCH_FLICKER)) == (BATCH_ADDITIVE | BATCH_CHALLENGE_BOX);
}
#define BATCH_BELT (1u << 24)
/* Exact flags match (belt rate bits also use bit 26): fallback diffuse + live diffuse/reflection/metadata. */
#define BATCH_GM47_HIGHLIGHT (1u << 26)
/* Factory rollers: Periodic(Time * 0.25); rate code 1 reverses it for M_Fact_A_Belt00_2. */
#define BATCH_BELT_QUARTER (1u << 12)
/* Bs12's M_Fact_A_Belt00_01_INST: time is scaled by the guardian's signed Vmove parameter. */
#define BATCH_BELT_DRIVEN (1u << 13)
/* The frozen diffuse is followed by its thawed twin (Water Works, WWB07:Event0308). */
#define BATCH_WWB_ICE (1u << 14)
/* HQ Ray sewer water: mesh UVs in uv1, ripple fallback in uv0, live inputs in MN9R. */
#define BATCH_RAY_REFLECTION (1u << 15)
/* With BATCH_BELT: scroll v instead of u (M_WWB_TankABubble00). */
#define BATCH_BELT_V (1u << 30)
/* Drawn right after the opaque level, before the characters (Water Works water: Beck and enemies stay untinted). */
#define BATCH_UNDER_ACTORS (1u << 31)
/* MN_Fogsheet (src/material_fx.h): diffuse = colour with falloff * opacity alpha, diffuse + 1 = L8 noise;
   tint = (fogcontrast, fogspeed, TextureScaleV), not a colour. */
#define BATCH_FOG (1u << 27)
/* M_EGP_A_PipeCell00 energy flow (src/material_fx.h), additive emissive overlay: diffuse = glow mask (display-space,
   scaled by tint), diffuse + 1 = energy band, diffuse + 2 = distortion noise. */
#define BATCH_ENERGY (1u << 28)
/* M_EGP_A_PipeCell14_00 glowing pipes (src/material_fx.h), additive emissive overlay: diffuse = glow mask, diffuse + 1
   = energy, diffuse + 2 = alpha pattern. */
#define BATCH_PIPE_GLOW (1u << 29)
#define BATCH_BLENDED (BATCH_ALPHA | BATCH_ADDITIVE)

typedef struct {
    uint32_t format;
    uint16_t width, height, mips;
    uint32_t size;      /* all mip levels, largest first, tightly packed */
    const uint8_t *data;
    uint16_t flags;     /* LEVEL_TEXTURE_* (last: positional initializers leave it 0) */
} LevelTexture;
/* Point sampling, nearest mip (the source texture's TF_Nearest: Retro Beck's pixel art). */
#define LEVEL_TEXTURE_NEAREST 1
/* The first of consecutive textures a stage script switches a material between (src/prison_sanda.h monitor). */
#define LEVEL_TEXTURE_FRAMES 2
/* A live scene capture's screen: the runtime draws the capture over it (src/prison_monitor.h corridor CCTV). */
#define LEVEL_TEXTURE_CAPTURE 4
#define LEVEL_TEXTURE_CLAMP 8
/* Bit 8 was the optional blue spike-glow variant in older level exports. */
/* Bits 4–5: Ray monitor 02/03/04 (1/2/3). The tagged texture is the baked still;
   adjacent slots: picture, scan, then mask (02), wave/mask (03) or wave/noise (04). */
#define LEVEL_TEXTURE_RAY_MONITOR_MASK (3u << 4)
/* Stand/wall emission masks for Trinity's background fog attenuation. */
#define LEVEL_TEXTURE_COLO_ARENA_GLOW (1u << 6)

typedef struct {
    int32_t diffuse, lightmap;
    uint32_t first_vertex, vertex_count, first_index, index_count, flags;
    float center[3], radius;
    float tint[3];
} LevelBatch;

typedef struct {
    float pos[3], uv0[2], uv1[2];
} LevelVertex;

typedef struct {
    float min[3], max[3];
} LevelBounds;

typedef struct {
    float min[3], max[3], velocity[3];
} LevelWind;

/* Runtime culling group: a sphere around its batches' spheres; radius < 0 = always tested (movers, huge batches). */
typedef struct {
    float center[3], radius;
    uint32_t first, count;  /* cluster_batches[first .. first + count) */
} LevelCluster;

/* Per-vertex runtime sun inputs, normalized: sun shadow map UV and saturate(N.L). */
typedef struct {
    uint16_t shadow_uv[2], ndl, pad;
} LevelSunVertex;

enum { SUN_NONE = -1, SUN_UNSHADOWED = -2 };

/* Gameplay volumes on the plane (tools/export_level.py VOLUME_*). */
enum { VOLUME_KILL = 1, VOLUME_FALL_OUT = 2, VOLUME_CHECKPOINT = 3, VOLUME_HANG = 4 /* a hook: box[0..1] = y, z */,
       VOLUME_WATER = 5 /* MN9WaterVolume / MN9LadderWaterVolume */, VOLUME_SLIP = 6 /* bSlipFloor mesh bounds */,
       VOLUME_SLIP_MELT = 7 /* a bSlipFloor the Kismet clears (Water Works: Pyrogen's fire) */ };

typedef struct {
    uint32_t type;
    float box[4];  /* y0, z0, y1, z1 */
} LevelVolume;

typedef struct {
    float box[4];
    float speed;
} LevelMoveFloor;

typedef struct {
    char type[8];  /* "zk07", "zk08": the enemy's character file name */
    float pos[3];  /* collision cylinder centre */
    int32_t direction;
} LevelEnemy;

/* A placed Emitter actor: particle system template name (effects library system), location, DrawScale. */
typedef struct {
    char system[32];
    float pos[3], scale;
} LevelEmitter;

/* MN9T: a looping Matinee Brightness track, keys (time, value) in curve_keys. */
typedef struct {
    float length;
    uint32_t first_key, key_count;
} LevelCurve;

/* Movable spot light (UE3 SpotLightComponent), lit at runtime on the batches in its draw list. */
typedef struct {
    float pos[3], radius;
    float dir[3], cos_outer;
    float color[3], brightness;    /* linear colour; brightness unless a curve sets it */
    float falloff, cos_inner;
    int32_t curve;                 /* flicker curve index, -1 = steady */
    float box_min[3], box_max[3];  /* bounds of the lit cone */
    uint32_t first_draw, draw_count;
} LevelLight;

/* Triangles of one batch inside a light's cone: batch-relative indices light_indices[first .. first + count). */
typedef struct {
    uint32_t batch, first, count;
} LevelLightDraw;

/* MN9Y: batch's lightmap/tint while its flicker curve is at brightness level (a light baked as lightmap twins);
   one record per lit level, a batch's records adjacent and ascending. Level 0 = the batch's own lightmap/tint. */
typedef struct {
    uint32_t batch;
    int32_t curve;
    float level;
    int32_t lightmap;
    float tint[3];
} LevelTwin;

/* The batch lightmap/tint at curve level 0, filled by level_load for each batch's first LevelTwin. */
typedef struct {
    int32_t lightmap;
    float tint[3];
} LevelTwinBase;

/* MN9W: an MN9MapLightsVolume (src/map_lights.h) cycling its light area while Beck is inside. */
#define LEVEL_LIGHT_AREAS 5
typedef struct {
    uint32_t area;
    float time_on, time_off;
    float box[4];  /* y0, z0, y1, z1 */
} LevelLightVolume;

/* MN9H: the stage's ExponentialHeightFog. color = linear inscattering colour (opposite / inscattering mix). */
typedef struct {
    float density, falloff, height, max_opacity, start_distance;
    float color[3];
} LevelFog;

typedef struct {
    int32_t lightmap;  /* the lightmap light[0] belongs to; light[1]: lightmap + 1 */
    float light[2];
} LevelBatchLight;

/* MN9M: an actor Kismet hides, moves or destroys, with its own batches and collision (world space, unmoved). */
typedef struct {
    char name[32];  /* the Kismet variable name, e.g. "Gm11_0" */
    float location[3];
    uint32_t batch_count, segment_count;
    const uint32_t *batches;
    const float (*segments)[4];
    int bounded;          /* level_load filled y_min/y_max: the unmoved Y extent of segments */
    float y_min, y_max;
} LevelMover;

/* Runtime state of a mover: SetHidden only stops drawing; Destroy also removes the collision. roll / pitch (radians)
   turn the drawing about the X / Y axis through its location (collision keeps only the offset). */
typedef struct {
    int hidden, destroyed;
    float offset[3];
    float roll, pitch;
    int use_rotation;
    float rotation[9];  /* optional row-vector rotation, for authored rigid animation */
    float light;        /* linear strength of the mover's own colour: its overlays exported with a zero tint */
} LevelMoverState;

/* MN9Q: an opaque batch that draws the glow overlays lying on it. */
typedef struct {
    uint32_t batch;
    int32_t slot[LEVEL_GLOW_SLOTS];
    uint32_t count[1 << LEVEL_GLOW_SLOTS];
} LevelGlowBase;

/* One live mover's run in mover_segments and its moved Y extent. */
typedef struct {
    uint32_t mover, first, count;
    float y0, y1;
} LevelMoverSpan;

typedef struct {
    uint32_t texture_count, batch_count, vertex_count, index_count, spawn_count;
    float bounds_min[3], bounds_max[3];
    float spawns[32][3];
    LevelTexture *textures;
    LevelBatch *batches;
    LevelBounds *batch_bounds;
    const LevelVertex *vertices;
    const uint16_t *indices;
    float plane_x;                 /* gameplay plane (world X) */
    uint32_t segment_count;
    const float (*segments)[4];    /* collision on the plane: y0, z0, y1, z1 */
    uint32_t wire_floor_count;    /* optional MN9G: indices of static wire mesh floors */
    const uint32_t *wire_floor_segments;
    uint32_t ladder_count;
    const float (*ladders)[4];     /* MN9LadderVolume boxes on the plane: y0, z0, y1, z1 */
    uint32_t move_floor_count;
    LevelMoveFloor *move_floors;
    uint32_t wind_count;
    const LevelWind *winds;
    uint32_t volume_count, enemy_count;
    const LevelVolume *volumes;
    const LevelEnemy *enemies;
    uint32_t platform_count;
    const float (*platforms)[4];  /* explicit drop-through boxes: y0, bottom, y1, top; absent = solid */
    uint8_t *segment_through;     /* per segment: 1 = inside a platform box (level_load); NULL = test the boxes */
    /* Optional MN9S runtime sun (export_level.py --runtime-sun); sun_vertices is NULL when absent. */
    float sun_color[3];            /* linear colour * brightness */
    float sun_decode[3];           /* engine SDF decode: bias, scale, exponent */
    uint32_t shadow_count, sun_batch_count;
    LevelTexture *shadows;         /* TEX_L8 distance fields */
    const int32_t *batch_shadow;   /* first sun_batch_count batches: shadow index, SUN_NONE or SUN_UNSHADOWED */
    const LevelSunVertex *sun_vertices;
    uint32_t emitter_count;        /* optional MN9F section */
    const LevelEmitter *emitters;
    const float (*emitter_rotation)[3];
    /* Optional MN9T section: flicker curves and movable street lights. */
    uint32_t curve_count, curve_key_count, light_count, light_draw_count, light_index_count;
    const LevelCurve *curves;
    const float (*curve_keys)[2];
    const LevelLight *lights;
    const LevelLightDraw *light_draws;
    const uint16_t *light_indices;
    uint32_t twin_count;           /* optional MN9Y section */
    const LevelTwin *twins;
    LevelTwinBase *twin_base;      /* per twin (first of each batch's run used) */
    /* Optional MN9W section (baked dynamic lighting): batch_light_area[i] >= 0 = batch i's lightmap has a
       "lights off" twin at lightmap + 1, used while that area's lights are out. */
    uint32_t light_volume_count;
    const LevelLightVolume *light_volumes;
    const int8_t *batch_light_area;
    /* Per batch: the linear luminance of its baked light (lightmap x tint, squared) averaged over its vertices, for
       its lightmap and the lights-off twin at lightmap + 1; NULL without lightmaps. */
    LevelBatchLight *batch_light;
    /* Optional MN9R trailer; zero width means use the ripple fallback. */
    struct { float z; uint32_t width, height; int32_t normal, mask; } ray_reflection;
    /* Optional MN9H section; has_fog = 0 when absent. */
    int has_fog;
    LevelFog fog;
    int fog_rays;  /* MN9H v2/v3: fog by each batch's distance from the camera (level_fog_uniform) */
    float fog_clear_distance;  /* rays: nearer batches stay clear (v3 stores it; v2 = the Mine's 23000) */
    /* Optional MN9M section. batch_mover[i]: the mover drawing batch i (also its emissive copies), -1 = none. */
    uint32_t mover_count;
    LevelMover *movers;
    LevelMoverState *mover_state;
    int16_t *batch_mover;
    /* Plain additive emission copy <-> its opaque base (both directions), -1 = none; NULL if not allocated. */
    int32_t *batch_pair;
    int32_t *colo_wall_pair; /* Sparse arena emission ↔ opaque wall, -1 if unmatched. */
    /* Colosseum: glow overlays lying exactly on opaque batches (MN9Q, level_glows.rs). NULL if none. */
    int32_t (*glow_slot)[LEVEL_GLOW_SLOTS];  /* per base: overlays supplying texture, tint and flicker, -1 = none */
    uint8_t *glow_merged;                    /* per overlay: its bases carry all of it */
    /* per base: indices by the slots their triangles carry, stored in the order 3 (both), 2, 1, 0 */
    uint32_t (*glow_count)[1 << LEVEL_GLOW_SLOTS];
    uint32_t mover_segment_count;  /* live collision of the movers that are not destroyed, moved */
    float (*mover_segments)[4];
    uint32_t mover_span_count;     /* NULL mover_spans: collision queries scan every live mover segment */
    LevelMoverSpan *mover_spans;
    uint32_t cluster_count;        /* NULL clusters: no pre-culling */
    LevelCluster *clusters;
    uint32_t *cluster_batches;
    uint32_t *cluster_bits;        /* per-frame scratch: one bit per batch */
    uint32_t *cluster_inside;      /* per-frame scratch: batches whose cluster sphere is wholly in view */
    uint8_t *blob;                 /* the file; NULL after level_release_geometry */
    size_t blob_size;
    uint8_t *tail;                 /* LEVEL_RUNTIME_ARRAYS and mover arrays, copied out of the blob */
    float bottom_z;  /* water stages: 2000 under the lowest collision segment, else 0 (level_load) */
    /* MN9O: level and mover segments run so their right-hand normal (dz, -dy) is the front face; only those facing
       up (y1 < y0) are floors. */
    int one_sided;
    int wwb_ice_thawed;
    int has_colo_battle_barrier, colo_battle_barrier_on;
    float colo_battle_barrier[4];  /* MN9B: player-only bounds, initially disabled */
} Level;

static inline int level_ray_monitor(const Level *level, const LevelBatch *batch) {
    if (batch->diffuse < 0 || (uint32_t)batch->diffuse >= level->texture_count ||
        (batch->flags & (BATCH_BLENDED | BATCH_MONITOR))) return 0;
    const unsigned tag = (level->textures[batch->diffuse].flags & LEVEL_TEXTURE_RAY_MONITOR_MASK) >> 4;
    return tag && (uint32_t)batch->diffuse + (tag == 1 ? 3 : 4) < level->texture_count ? (int)tag + 1 : 0;
}

/* File arrays the game reads after loading (plus each mover's batches and segments): level_load copies them to tail. */
#define LEVEL_RUNTIME_ARRAYS(X, l)                                         \
    X(segments, (size_t)(l)->segment_count * 16)                           \
    X(wire_floor_segments, (size_t)(l)->wire_floor_count * 4)              \
    X(ladders, (size_t)(l)->ladder_count * 16)                             \
    X(volumes, (size_t)(l)->volume_count * sizeof(LevelVolume))            \
    X(enemies, (size_t)(l)->enemy_count * sizeof(LevelEnemy))              \
    X(platforms, (size_t)(l)->platform_count * 16)                         \
    X(batch_shadow, (size_t)(l)->sun_batch_count * 4)                      \
    X(emitters, (size_t)(l)->emitter_count * sizeof(LevelEmitter))         \
    X(emitter_rotation, (size_t)(l)->emitter_count * 12)                   \
    X(curves, (size_t)(l)->curve_count * sizeof(LevelCurve))               \
    X(curve_keys, (size_t)(l)->curve_key_count * 8)                        \
    X(lights, (size_t)(l)->light_count * sizeof(LevelLight))               \
    X(light_draws, (size_t)(l)->light_draw_count * sizeof(LevelLightDraw)) \
    X(twins, (size_t)(l)->twin_count * sizeof(LevelTwin))                  \
    X(light_volumes, (size_t)(l)->light_volume_count * sizeof(LevelLightVolume)) \
    X(batch_light_area, (size_t)(l)->batch_count)

/* Reads a level.bin written by tools/export_level.py. Returns 0 on success, else sets error. */
int level_load(Level *level, const char *path, char *error, size_t error_size);
/* After the GPU upload (and the roof checksum): frees the file; texture data, vertices, indices, sun vertices and
   light indices become NULL. */
void level_release_geometry(Level *level);
void level_free(Level *level);
/* Mark additive draws sharing exact geometry/bounds with an opaque base; fills batch_pair when allocated. */
void level_classify_overlays(Level *level);
/* Bytes of one tightly packed mip level. */
/* Baked light (linear luminance) where batch i's current lightmap shades it; -1 = unknown. */
float level_batch_light(const Level *level, uint32_t batch);
size_t level_mip_size(uint32_t format, uint32_t width, uint32_t height);
/* Parses one texture record (shared with character files); returns bytes consumed or 0. */
size_t level_read_texture(LevelTexture *t, const uint8_t *p, size_t avail);
/* Index of the mover with that Kismet name, -1 = none. */
int level_mover_find(const Level *level, const char *name);
void level_wwb_ice(Level *level, int thawed);
/* After changing mover_state: rebuild mover_segments. */
void level_movers_update(Level *level);
/* Batch i is not drawn (its mover is hidden or destroyed). *moved (may be NULL): its mover if moved/rolled, else -1. */
int level_batch_hidden(const Level *level, uint32_t batch, int *moved);
/* view (row-vector) preceded by the mover's transform. */
void level_mover_view(const Level *level, int mover, const float view[16], float out[16]);
/* A world point of the unmoved mover where its transform puts it now. */
void level_mover_point(const Level *level, int mover, const float in[3], float out[3]);
void level_mover_inverse_point(const Level *level, int mover, const float in[3], float out[3]);
/* Segment s lies inside one of the level's jump-through boards (ceilings there are ignored while climbing). */
int level_segment_in_platform(const Level *level, const float s[4]);
/* Wire material at the exact y and hit Z returned by collide_down; false without an MN9G extension. */
int level_wire_floor_at(const Level *level, float y, float floor_z);
/* UE3 exponential height fog opacity for a camera at eye looking at the stage's back walls (|eye.x - plane| + 640):
   1 - 2^-(density/1000 * 2^(-falloff/1000 * (eye.z - height)) * distance), capped at max_opacity. 0 without fog. */
float level_fog_amount(const Level *level, const float eye[3]);
/* The fog uniform of level batch i (out = linear colour * opacity, 1 - opacity): per batch along the ray from eye to
   the nearest point of its bounds when fog_rays (UE3's per-pixel fog pass, outdoor stages), else level_fog_amount for
   every batch. batch < 0 = the per-frame value. */
void level_fog_uniform(const Level *level, const float eye[3], int batch, float out[4]);
/* Camera-relative height fog: ray = (origin density, falloff, start, clear), fog = (RGB, max opacity). */
void level_fog_ray_params(const Level *level, const float eye[3], float ray[4], float fog[4]);
/* The two opaque far-background meshes that span from in front of Trinity's arena to well behind it. */
int level_colo_backdrop_fog(const Level *level, uint32_t batch);
/* Trinity's floor blocks shine in their own colour while they move. Whether batch i is that overlay; its display tint. */
int level_mover_light(const Level *level, uint32_t batch, float tint[3]);
/* The gameplay sky dome only shows at the start of the stage; its far side stands across the path at Y 22150. */
int level_colo_dome_passed(const LevelBatch *dome, float camera_y);
float level_colo_arena_glow_scale(const Level *level, uint32_t batch, const float eye[3]);
int level_gm47_highlight(const Level *level, const LevelBatch *batch, float specular[3]);

#endif
