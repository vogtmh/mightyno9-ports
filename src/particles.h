#ifndef MN9_PARTICLES_H
#define MN9_PARTICLES_H
/* Cascade particle systems exported by tools/export_effects.py (a subset of UE3's modules). */
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "viewer.h"

/* Distribution slots; must match tools/export_effects.py. */
enum {
    FXD_LIFETIME, FXD_SIZE, FXD_VELOCITY, FXD_COLOR, FXD_ALPHA, FXD_SIZE_LIFE, FXD_LOCATION, FXD_SPHERE_RADIUS,
    FXD_SPHERE_VEL, FXD_CYL_RADIUS, FXD_CYL_HEIGHT, FXD_CYL_VEL, FXD_ROTATION, FXD_ROTATION_RATE, FXD_MESH_ROTATION,
    FXD_MESH_ROTATION_RATE, FXD_CAMERA_OFFSET, FXD_VEL_LIFE, FXD_ACCEL, FXD_SPAWN_RATE, FXD_START_COLOR,
    FXD_START_ALPHA, FXD_DYNAMIC, FXD_COUNT
};
enum { FXO_OFFSET, FXO_PHASE, FXO_RATE, FXO_COUNT };
enum {
    FXF_LOCAL = 1, FXF_VELOCITY_ALIGN = 2, FXF_KILL_ON_DEACTIVATE = 4, FXF_VELOCITY_WORLD = 8, FXF_SPHERE_SURFACE = 16,
    FXF_CYL_SURFACE = 32, FXF_CYL_RADIAL = 64, FXF_SPHERE_VELOCITY = 128, FXF_CYL_VELOCITY = 256, FXF_SIZE_LIFE_X = 512,
    FXF_SIZE_LIFE_Y = 1024, FXF_SIZE_LIFE_Z = 2048, FXF_VEL_LIFE_ABSOLUTE = 4096, FXF_COLOR_FADE = 8192,
    FXF_RIBBON = 16384,  /* TypeDataRibbon: one strip through the particles by age, ending at the source */
    FXF_UV_TILE_12 = 32768,
    FXF_UV_SCROLL_V = 65536,  /* mesh UV v += scroll * dynamic parameter 1 (eff_slash_m) */
    FXF_UV_SPIN = 131072,     /* mesh UV (u + frac(2t), 2v + frac(6t) + scroll * dynamic parameter 2) (spw07_spin_m) */
    FXF_ROUND = 262144,       /* sprite drawn as an octagon around a round texture (port: less transparent fill) */
    FXF_FIRE = 524288,        /* fire / explosion fireball: drawn at the flame opacity (FxDraw.fire) */
    FXF_SPAWN_PER_UNIT = 1048576, /* SpawnPerUnit: scroll = particles per unit the origin moves, along its path */
    FXF_TRIM_U = 2097152,         /* smoke sprite cut to u 1/16..7/8 (its texture is empty outside; port: less fill) */
    FXF_LOWRES = 4194304,         /* port: drawn into the half-resolution effects target (FxDraw.lowres) */
    FXF_DELAY_FIRST_LOOP = 8388608, /* bDelayFirstLoopOnly: otherwise every loop starts with the emitter delay */
    FXF_AVIATOR_WIND = 16777216,   /* source spw07_spin_m permutation for Aviator: (u, 2v + scroll*t) */
    FXF_MESH_LOD = 33554432,      /* small puffs always use the simplified sphere */
    FXF_LIVE_SCALE = 67108864,    /* apply the current component scale to sizes, not the spawn-time scale */
    FXF_UV_WORLD_TIME = 134217728, /* use the shared material clock for FXF_UV_SPIN */
    FXF_SHELL_FRESNEL = 268435456, /* eff_shell_m: N.V indexes the baked core/rim colour ramp */
    FXF_SIZE_LIFE_SECONDS = 1u << 29, /* SizeScaleByTime samples age rather than normalized lifetime */
    FXF_SPHERE_UPPER = 1u << 30       /* LocationPrimitiveSphere with Negative_Z disabled */
};
enum { FX_BLEND_TRANSLUCENT, FX_BLEND_ADDITIVE, FX_BLEND_MASKED, FX_BLEND_OPAQUE };
/* Materials ported from their compiled GLSL (tools/export_effects.py MATERIAL_KINDS):
   FLAME (Gm31_flame_m): eroded where tex.r * alpha < 1/3, rgb = tex.rgb * color + color2; soft edge and the Graphics
   menu's flame opacity as coverage (the original is opaque and reads as flat cut-outs).
   SMOKE (eff_LongSmoke_m): smoke, noise and edge textures scrolled by the draw's scroll value.
   EXPLOSION (eff_Explosion3_m): cut out where texture.r <= dynamic parameter 1 (color2.r, 0..1) or tex2(uv * 2).r *
   alpha <= 1/3; rgb = tex2.rgb * color, flame opacity as coverage. */
enum { FX_MAT_DEFAULT, FX_MAT_FLAME, FX_MAT_SMOKE, FX_MAT_EXPLOSION, FX_MAT_BEAM, FX_MAT_ELECTRIC, FX_MAT_XELL_SPACE,
       FX_MAT_WEAK_LATTICE, FX_MAT_WEAK_BURST,
       FX_MAT_STRAND,   /* eff_slash_m as masked (red * alpha >= 1/3), additive with a soft glow below the clip */
    FX_MAT_CUTOUT,
    FX_MAT_PYRO_WALL, FX_MAT_DIFFUSION, FX_MAT_RAY_WAVE, FX_MAT_RAY_ICE, FX_MAT_RAY_CLOAK_FLASH,
    FX_MAT_UPDRAFT, FX_MAT_TRINITY_XEL, FX_MAT_BS02_GROUND_ICE, FX_MAT_BS16_PUCK,
    FX_MAT_RAY_SPACE,   /* pl03_BSend_m: two scrolling fire layers (texture) times a gradation (tex2) */
    FX_MAT_RAY_BEAM };  /* bs20_laser_m in Ray's finisher: core (1, dynamic G, 0) to the particle colour at the rim */

static inline void fx_ray_cloak_flash_offsets(float time, float uv[4]) {
    uv[0] = -0.30f * time;
    uv[1] =  0.10f * time;
    uv[2] =  0.10f * time;
    uv[3] = -0.20f * time;
}

static inline float fx_pattern_mode(uint32_t material) {
    return material >= FX_MAT_WEAK_LATTICE ? (float)(material - FX_MAT_WEAK_LATTICE + 4) :
           material == FX_MAT_XELL_SPACE ? 3.0f : material == FX_MAT_BEAM ? 2.0f : 1.0f;
}
#define FX_MAX_BURSTS 4
#define FX_MAX_PARTICLES 96
#define FX_MAX_EMITTERS 10  /* pl01_FirstJump (OpDemo warp) has 10 */
#define FX_MAX_INSTANCES 48  /* the Colosseum lift: flames, bombs and pillars of its enemies + Beck's attacks */
/* Vertex colours hold 0..FX_COLOR_RANGE (Cascade colours are HDR); shaders scale them back up. Default-material
   colours and textures are premultiplied by alpha: blend ONE / ONE_MINUS_SRC_ALPHA (translucent) or ONE / ONE
    (additive). FLAME and SMOKE colours are not premultiplied; their shaders apply the alpha. ELECTRIC square-root
    encodes colour * alpha up to FX_ELECTRIC_RANGE. */
#define FX_COLOR_RANGE 4.0f
#define FX_ELECTRIC_RANGE 32.0f

typedef struct {
    uint32_t offset;
    uint16_t count;
    uint8_t dims, random;
    float scale, start;
} FxDist;

typedef struct {
    int32_t texture, mesh;
    uint32_t flags, blend;
    float duration, delay;
    int32_t loops;
    uint32_t burst_count;
    float burst_time[FX_MAX_BURSTS];
    uint32_t burst_particles[FX_MAX_BURSTS];
    FxDist dists[FXD_COUNT];
    uint16_t sub_h, sub_v;  /* SubUV flipbook grid (1 x 1: none), played at sub_rate frames per second */
    float sub_rate;
    uint32_t material;      /* FX_MAT_* */
    int32_t tex2, tex3;     /* further material textures in sampler order, -1 = none */
    float scroll;           /* SMOKE: texture scroll speed (dynamic parameter 4) */
    FxDist orbit[FXO_COUNT]; /* MN9E v5 suffix; zero counts in v3/v4 */
} FxEmitter;

typedef struct {
    uint32_t vertex_count, index_count;
    const float *vertices;  /* pos xyz, uv */
    const uint16_t *indices;
    const uint8_t (*basis)[8]; /* optional MN9E v4 tangent X and tangent Z (W = handedness) */
    uint16_t *reuse;
    /* Port: a smooth latitude-longitude sphere also has a 36-triangle index list over its own vertices, drawn for
       particles at most FX_SPHERE_LOD_WIDTH units across (jet streaks); NULL for other meshes. */
    uint16_t *lod, *lod_reuse;
    uint32_t lod_count;
    float radius;  /* the vertices' bound around the mesh origin */
    /* Port: a mesh of equal axis-aligned cubes (the debris of shot_vanish and weak) is drawn as one camera-facing
       square per cube centre; NULL for other meshes. */
    float (*specks)[3];
    uint32_t speck_count;
    float speck_half;  /* half the cube edge */
} FxMesh;

#define FX_SPHERE_LOD_WIDTH 24.0f
#define FX_FLAME_STEPS 16

typedef struct {
    char name[32];
    uint32_t first, count;
    float radius;  /* bound of its particles around the origin at scale 1 */
} FxSystem;

enum { FX_SPARE_TEXTURES = 2 };  /* free descriptors after a library's textures, for the atlases baked at load */
enum { FX_EXTRA_BANKS = 2 };  /* Ray's own effects and the stage's */

typedef struct {
    uint32_t texture_count, mesh_count, system_count, emitter_count;
    LevelTexture *textures;
    FxMesh *meshes;
    FxSystem *systems;
    FxEmitter *emitters;
    const float *pool;
    uint8_t *blob;
    uint8_t *extra_blob[FX_EXTRA_BANKS];  /* effects_append's banks (textures and meshes point into them) */
    float *merged_pool;   /* all banks' pools after effects_append */
    /* Port: per texture, the octagon and square half-extents of FLAME's visible texels for cut-out threshold step k
       (tex.r^2.2 >= 1/3 + k/24); negative = none visible, >= 1 = draw the full sprite. */
    float (*flame_extent)[FX_FLAME_STEPS][2];
} EffectLibrary;

typedef struct {
    float pos[3], vel[3], base_vel[3], accel[3], size[3], rot[3], rot_rate[3], color[4];
    float rel, inv_life, camera_offset, age;
    float orbit_offset[3], orbit_phase[3], orbit_rate[3];
} FxParticle;

typedef struct {
    float time, spawn_frac, unit_frac;
    int loop, finished;
    uint32_t bursts_done, count;
    FxParticle p[FX_MAX_PARTICLES];
} FxEmitterState;

typedef struct {
    int system, active, alive;
    int priority; /* 3=cinematic, 2=projectile, 1=impact, 0=cosmetic */
    uint32_t generation;
    unsigned group;           /* captured from EffectWorld.spawn_group at spawn */
    float origin[3], rot[9];  /* component transform; rot is row-vector, identity for AbsoluteRotation */
    float last_origin[3];     /* origin at the previous fx_update (spawn-per-unit emitters) */
    float scale;              /* component scale (level emitters' DrawScale); also in rot */
    float continuous_rate;
    float age;                /* seconds alive; keeps running after the emitters finish spawning */
    float tint[3];
    float cull_radius;        /* optional bound around the origin at scale 1 */
    int foreground;           /* drawn over the boss card (fx_set_foreground) */
    int hidden;               /* still simulates and follows attachments */
    int paused;               /* attached particles still follow the component transform */
    int dense_trail;          /* the one sprite emitter borrows the unused emitter slots for particle storage */
    uint8_t next_page[FX_MAX_EMITTERS];  /* the borrowed slot that continues a slot's particles, 0 = none */
    FxEmitterState em[FX_MAX_EMITTERS];
} FxInstance;

typedef struct EffectWorld EffectWorld;
typedef void (*FxBuildObserver)(const EffectWorld *, int slot, uint32_t written,
                                uint32_t vertex_limited, uint32_t draw_limited);

typedef struct {
    uint64_t (*clock_us)(void);
    void (*record)(void *, unsigned system, int mesh, unsigned vertices, unsigned limited, unsigned us);
    void *data;
    unsigned group;
} FxBuildProfile;

typedef struct {
    float row[3][4], eye[4], rim[2]; /* affine rows, mesh-space eye xyz + scale, unquantized rim RG */
    uint8_t color[4], color2[4];    /* stock colours; color2 alpha holds rim B */
} FxXelInstance;

enum { FX_XEL_SYSTEMS = 16 };
typedef struct {
    FxXelInstance *instances;
    unsigned source[FX_XEL_SYSTEMS], emitter_mask[FX_XEL_SYSTEMS]; /* system ID + 1 in this world, and bits by authored
                                                                      emitter ordinal */
    unsigned count, capacity;     /* builds append; the caller resets count */
    unsigned index_budget;        /* mesh indices for all instances of a build; 0 = the CPU path's vertex budget, so that
                                     both paths draw the same particles */
    unsigned shared;              /* bits by source: these systems split what the others leave of index_budget */
} FxXelBatch;

/* Ordinary meshes (default material, translucent or additive) drawn as instances instead of expanded vertices. */
typedef struct {
    float row[3][4], uv[4]; /* mesh to world; uv scale, then offset */
    uint8_t color[4];
} FxMeshRecord;

typedef struct {
    FxMeshRecord *records;
    const uint8_t *ready;     /* per library mesh: uploaded for instancing */
    unsigned count, capacity; /* builds append; the caller resets count */
} FxMeshBatch;

#if defined(MN9_PORT) && defined(__APPLE__)
enum { RAY_PROBE_BASE = 0, RAY_PROBE_SHELL, RAY_PROBE_MATERIAL, RAY_PROBE_TAILS, RAY_PROBE_REFLECTION };
#endif

struct EffectWorld {
    const EffectLibrary *lib;
    FxInstance inst[FX_MAX_INSTANCES];
    uint32_t rng;
    float time; /* shared simulation clock for materials driven by UE3 Time */
    int only_foreground;  /* fx_build: just the foreground instances (while the boss card shows) */
    unsigned spawn_group;      /* caller-set tag for new instances; zero is ungrouped */
    unsigned skip_build_group; /* omit matching instances from rendering only; zero disables */
    FxBuildObserver build_observer;
    const FxBuildProfile *build_profile;  /* times visited emitters without changing the build budget */
    FxXelBatch *xel_batch; /* optional; NULL keeps ordinary vertex expansion */
    FxMeshBatch *mesh_batch; /* likewise */
    struct { unsigned source; int texture; } shot_sprite; /* bs13_piece's system ID + 1 and atlas; zero draws its cubes */
    int reserve_updraft;
    unsigned ray_wave_shell_source; /* one rendered shell per wave; library system index + 1, zero disables */
#if defined(MN9_PORT) && defined(__APPLE__)
    int ray_probe;
    unsigned ray_probe_source; /* bs20_shockwave library system index + 1; zero disables the probe */
#endif
};

typedef struct {
    float pos[3], uv[2];
    uint8_t color[4], color2[4];  /* color2: FLAME's added colour, or Ray wave/ice tangent-space eye xyz (wave: dynamic G in w) */
} FxVertex;

typedef struct {
    int32_t texture, tex2, tex3;
    uint32_t blend, material, first, count;
    float scroll;  /* SMOKE: system age * speed; RAY_WAVE: shared time * DynamicParameter.a */
    float updraft[3];  /* eff_antigravity_m: Cascade U, V, Param3 */
    uint32_t fire; /* FXF_FIRE emitter: drawn at the Graphics menu flame opacity */
    uint32_t lowres; /* FXF_LOWRES emitter */
    uint32_t source_system; /* library system index + 1; zero for procedural draws */
    unsigned source_group;  /* instance's spawn group; zero for procedural draws */
    float lo[3], hi[3];  /* lowres: world bound of its sprites (lo > hi: none) */
#if defined(MN9_PORT) && defined(__APPLE__)
    int ray_probe_baked;
#endif
    unsigned instance_first, instance_count; /* range in the instance batch; zero count for normal draws */
    unsigned source_emitter; /* ordinal in source_system (not a library mesh index) */
} FxDraw;

/* Per-sprite opacity for fire draws: fireballs stack ~2.5 layers (measured), so 1 - (1 - k)^0.4 composites to k. */
static inline float fx_fire_opacity(float flame_opacity) {
    return 1.0f - powf(1.0f - (flame_opacity < 0 ? 0 : flame_opacity > 1 ? 1 : flame_opacity), 0.4f);
}

int effects_load(EffectLibrary *lib, const char *path, char *error, size_t error_size);
/* The same from an unpacked bank in malloc'd memory, which the library takes over (also on failure). */
int effects_load_memory(EffectLibrary *lib, uint8_t *blob, size_t size, const char *path, char *error,
                        size_t error_size);
/* Rebuilds an RGBA8 texture's mips as 2x2 averages of level 0 (effects_load does this for every texture). */
void fx_rebuild_mips(LevelTexture *t);
/* main.c's FX_SMOKE_F only: smoke textures hold x^1.1 (squared, not pow 2.2), the noise sampled with the smoke moves
   into the smoke texture's green, noise and edge become L8. Smoke emitters whose textures don't fit turn default. */
void effects_pack_smoke(EffectLibrary *lib);
/* Multiplies one emitter's colour- and alpha-over-life curves (system name, emitter index within the system). */
void effects_scale_emitter(EffectLibrary *lib, const char *system, uint32_t emitter, float color_scale,
                           float alpha_scale);
void effects_free(EffectLibrary *lib);
/* Adds another bank's systems (the Ray DLC's effects.bin) to a loaded library, before its textures are uploaded. */
/* Whether emitter e can draw its mesh through FxMeshBatch. */
int fx_mesh_plain(const EffectLibrary *lib, const FxEmitter *e);
int effects_append(EffectLibrary *lib, const char *path, char *error, size_t error_size);
int effects_find(const EffectLibrary *lib, const char *name);

void fx_world_init(EffectWorld *w, const EffectLibrary *lib);
/* Starts a system at pos; returns a handle (or -1). Handles of finished systems become invalid. */
int fx_spawn(EffectWorld *w, int system, const float pos[3]);
/* Failed fx_spawn calls: no library, invalid system, all instances busy (diagnostics). */
extern unsigned fx_spawn_failures[3];
/* Full pools in which a prioritised effect replaced another one: fx_spawn_failures[2] less these were dropped. */
extern unsigned fx_spawn_replaced;
typedef struct {
    int handle, system, active, priority;
    float age, origin[3];
} FxPoolEntry;
/* What held the pool when a spawn first found it full, before any replacement. The reader sets world to NULL to
   record the next one. */
typedef struct {
    const EffectWorld *world;
    int wanted, count;
    FxPoolEntry entry[FX_MAX_INSTANCES];
} FxPoolFull;
extern FxPoolFull fx_pool_full;
/* Lists the live instances; returns their number. */
int fx_pool_census(const EffectWorld *w, FxPoolEntry out[FX_MAX_INSTANCES]);
/* Live bullets may reclaim a cosmetic instance when the pool is full. */
int fx_spawn_projectile(EffectWorld *w, int system, const float pos[3]);
/* Gameplay trails build before impacts and debris, but never displace live projectiles. */
int fx_spawn_projectile_trail(EffectWorld *w, int system, const float pos[3]);
/* Landing impacts outrank cosmetic debris but never displace live projectiles. */
int fx_spawn_impact(EffectWorld *w, int system, const float pos[3]);
/* Entrance effects and Aviator's held wind must spawn and draw even when gameplay particles fill the pool. */
int fx_spawn_cinematic(EffectWorld *w, int system, const float pos[3]);
void fx_move(EffectWorld *w, int handle, const float pos[3]);
void fx_set_hidden(EffectWorld *w, int handle, int hidden);
/* Aviator's boss contrails only: keep the authored distance rate without expanding the world's particle budget. */
void fx_enable_dense_trail(EffectWorld *w, int handle);
/* Hands the system's unused emitter slots to its mesh bursts larger than FX_MAX_PARTICLES (Trinity's death effects). */
void fx_enable_overflow(EffectWorld *w, int handle);
/* After a scripted teleport, start measuring distance from the new origin; live puffs are left in place. */
void fx_reset_trail_origin(EffectWorld *w, int handle);
/* Turns the system about Z (yaw 0 = +X, pi/2 = +Y), like a component attached to a rotating actor. */
void fx_set_yaw(EffectWorld *w, int handle, float yaw);
/* UE3 rotator (radians): pitch about Y (positive = up), then yaw about Z. */
void fx_set_rotation(EffectWorld *w, int handle, float pitch, float yaw);
void fx_set_orientation(EffectWorld *w, int handle, float pitch, float yaw, float roll);
/* Keep a mesh emitter's rotation phase across particle respawns. */
/* Roll (radians) about the depth axis: a turn in the screen plane. */
void fx_set_roll(EffectWorld *w, int handle, float roll);
/* Rows = the world images of the effect's local X, Y, Z (a component attached to a socket). */
void fx_set_basis(EffectWorld *w, int handle, const float rows[9]);
void fx_set_beam(EffectWorld *w, int handle, const float from[3], const float to[3], float reference_length);
/* A beam authored along local +Z: pitched 90 degrees onto the target, only Z scaled (MN9Shell_Bs03SparkBeam). */
void fx_set_beam_z(EffectWorld *w, int handle, const float from[3], const float to[3], float reference_length);
int fx_alive(EffectWorld *w, int handle);
/* Alive and still spawning (not deactivated). */
int fx_active(EffectWorld *w, int handle);
void fx_set_tint(EffectWorld *w, int handle, float r, float g, float b);
/* The instance stays visible over the boss card (EffectWorld.only_foreground): the boss's own fire. */
void fx_set_foreground(EffectWorld *w, int handle, int on);
/* Uniform component scale: spawn offsets, velocities and particle sizes (live sizes for FXF_LIVE_SCALE). */
void fx_set_scale(EffectWorld *w, int handle, float scale);
/* Opt into per-view culling before geometry consumes the scene budget. Use only for bounded effects. */
void fx_set_cull_radius(EffectWorld *w, int handle, float radius);
void fx_set_continuous_rate(EffectWorld *w, int handle, float rate);
void fx_set_paused(EffectWorld *w, int handle, int paused);
/* Simulates one system ahead (a level emitter that has been burning before it came into view). */
void fx_warm(EffectWorld *w, int handle, float seconds);
/* Stops spawning; the system frees itself once its particles have died. */
void fx_deactivate(EffectWorld *w, int handle);
/* Removes the system and its particles at once (its owner was destroyed). */
void fx_kill(EffectWorld *w, int handle);
void fx_stop_emitters(EffectWorld *w, int handle, uint32_t flags);
/* Let trailing particles expire without stopping the attached projectile body. */
void fx_stop_worldspace_emission(EffectWorld *w, int handle);
void fx_update(EffectWorld *w, float dt);
/* Camera-facing geometry as a triangle list; returns the number of draws written.
   With mesh_batch, or xel_batch without index_budget, draw first/count and vertex_count remain virtual; instanced spans are left unwritten in out. */
uint32_t fx_build(const EffectWorld *w, const float cam_pos[3], const float right[3], const float up[3], FxVertex *out,
                  uint32_t max_vertices, FxDraw *draws, uint32_t max_draws, uint32_t *vertex_count);
/* An instance its owner stores outside an EffectWorld's pool. update borrows the context world's library and runs its
   generator on *rng; it returns 0 once the instance has ended. */
void fx_instance_start(FxInstance *in, const EffectLibrary *lib, int system, const float pos[3], float roll);
int fx_instance_update(EffectWorld *context, uint32_t *rng, FxInstance *in, float dt);
/* One live particle of a mesh emitter, for renderers that instance the mesh instead of expanding it. */
typedef struct {
    float pos[3], axes[9];  /* world position; world images of the mesh's X, Y and Z, scaled by the particle size */
    float color[4], dynamic[3];
} FxMeshInstance;
/* in: the owner's transform (its particles are not read). Covers local and world-space emitters; velocity alignment
   and camera offsets are fx_build's alone. */
void fx_mesh_instances(const EffectLibrary *lib, const FxInstance *in, uint32_t emitter, const FxParticle *particles,
                       uint32_t count, FxMeshInstance *out);
/* Reserve specific ambient/scripted systems (ID + 1, zero for none), then prefer scripted geometry during finishers.
   Draw order stays ambient -> scripted -> gameplay. Optionally report the size of the gameplay draw suffix.
   Instanced draws leave unwritten spans just as in fx_build. */
uint32_t fx_build_scene(const EffectWorld *gameplay, const EffectWorld *scripted, const EffectWorld *ambient,
                       int prioritize_scripted, int reserved_ambient_system, int reserved_scripted_system,
                       int reserved_scripted_alternate,
                       const Camera *camera, const View *view, FxVertex *vertices,
                       uint32_t capacity, FxDraw *draws, uint32_t draw_capacity, uint32_t *vertex_count,
                       uint32_t *gameplay_draws);

#endif
