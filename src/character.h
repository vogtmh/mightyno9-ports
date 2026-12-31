#ifndef MN9_CHARACTER_H
#define MN9_CHARACTER_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "level.h"

/* Section flags beyond the level's BATCH_* bits: the left hand is swapped for the arm cannon while shooting. */
enum { CHAR_ARM_NORMAL = 16, CHAR_ARM_BUSTER = 32 };
/* MN9Spw09Pawn BodyMeshNormal / BodyMeshDash / BodyMeshSwoop; untagged sections are always drawn. */
enum { CHAR_BODY_NORMAL = 64, CHAR_BODY_DASH = 128, CHAR_BODY_SWOOP = 256 };
enum { CHAR_BODY_MIC = 16384, CHAR_BODY_MIC_TACKLE = 32768 };
#define CHAR_BODY_MASK (CHAR_BODY_NORMAL | CHAR_BODY_DASH | CHAR_BODY_SWOOP | CHAR_BODY_MIC | CHAR_BODY_MIC_TACKLE)
/* Arm meshes; ChangeBodyMeshType(dash/swoop) calls ChangeArmMeshType(0), removing both arms. */
enum { CHAR_ARM = 512 };
enum { CHAR_HAND_FINISH = 2048 };
enum { CHAR_ATTACHED_WEAPON = 4096, CHAR_WEAPON_HIDDEN = 8192 };
/* Special weapon form N (MN9Spw0NPawn meshes in the forms file, tools/export_character.py --forms); a body value with
   CHAR_FORM(n) shows only that form's sections. */
#define CHAR_FORM_SHIFT 16
#define CHAR_FORM_MASK (15u << CHAR_FORM_SHIFT)
#define CHAR_FORM(n) ((uint32_t)(n) << CHAR_FORM_SHIFT)
#define CHAR_STEALTH_GROUP(flags) (((flags) >> 20) & 3u)
/* Body mask only: use Ray's alternate texture slots without enabling Beck's photon shading. */
#define CHAR_RAY_FINISH_LOOK (1u << 21)
#define CHAR_RADIO_SCREEN (1u << 22)
#define CHAR_HOOK_PANEL (1u << 23)
/* On form-tagged Ray sections these two bits identify the arm rather than a stage material. */
#define CHAR_RAY_ARM_LEFT CHAR_RADIO_SCREEN
#define CHAR_RAY_ARM_RIGHT CHAR_HOOK_PANEL
#define CHAR_RAY_ARMS(l, r) (CHAR_RAY_ARM_LEFT | CHAR_FORM(l) | ((uint32_t)(r) << 24))
#define CHAR_MONITOR_DAMAGE (1u << 30)
/* Cooked Base alpha supplies coverage; dash indexes the separate photon mask. */
#define CHAR_PHOTON_MASK (1u << 31)
/* Zk10's flame bar segments (attachments on Parts_{T,D,L,R}1..8): bits 24..29 = direction * 8 + index + 1; a body
   value shows direction d's segments below (body >> 28) when bit 24 + d is set. */
#define CHAR_SEGMENT_SHIFT 24
#define CHAR_SEGMENT(flags) (((flags) >> CHAR_SEGMENT_SHIFT) & 63u)
/* Enemy 'Eye' sections: an expression atlas, ChangeEyePattern(n) samples n rows (Vmove) up. */
enum { CHAR_EYE = 1024 };
/* Bone flags: bones driven by the shot overlay (Spw09_AnimTree blends M_Neck1 and L_shoulder). */
enum { BONE_SHOT = 1, BONE_GM49_LAMP = 1 };  /* Gm49 uses this bit for null_light00. */
/* Physics-driven muffler joints: Brandish M_Muff2..4, playable Ray M_Muff2..3. */
enum { BONE_SCARF = 2 };
/* Call's backpack (MN9Pl02SupportMesh): its own Pl02sp clip plays on these bones. */
enum { BONE_BACKPACK = 4 };
/* Ray's Seismic drills (Pl03_AnimTree LShell / RShell on L_shell / R_shell): moved to the drill shell. */
enum { BONE_DRILL_L = 8, BONE_DRILL_R = 16 };
/* Socket bones carrying separate actors (Brandish's swords): SetBase follows location and rotation, not scale. */
enum { BONE_UNSCALED = 32 };
enum { BONE_AVIATOR_ARM = 64, BONE_AVIATOR_HEAD = 128 };
/* overlay_bones value that replaces every bone (a full-body attack clip). */
#define BONE_ALL 0xFFu
/* Toon shading LUT size (tools/export_character.py SHADE_W/H): u = N.L over -1..1, v = N.V over 0..1. */
enum { CHAR_SHADE_W = 64, CHAR_SHADE_H = 32 };

typedef struct {
    float pos[3], uv[2];
    uint8_t bone[4], weight[4];
} CharVertex;

enum { CHAR_TRINITY_BODY = 1, CHAR_TRINITY_EYE, CHAR_TRINITY_BODY_NO_RIM, CHAR_TRINITY_WURM_SPHERE,
       CHAR_TRINITY_FOOT_INNER, CHAR_TRINITY_FOOT_OUTER, CHAR_TRINITY_PETAL };
typedef struct {
    uint32_t kind;
    int32_t maps[7]; /* mask, three noise samplers, grade, sub-mask, sub-grade; petals: PETAL_F's six */
    float alpha;     /* petals: the opening mask's U per texture U */
} CharTrinityLook;

typedef struct {
    uint32_t first, count;
    int32_t diffuse, dash;  /* alternate diffuse, or photon mask for CHAR_PHOTON_MASK */
    uint32_t flags;
    uint32_t vertex_first, vertex_end;  /* computed at load */
    int32_t shade;  /* toon LUT, -1 unlit; <= -2: Ray Xel mask encoded as -2 - id (diffuse = grade, dash = noise) */
    float rim[3];   /* linear Rim_color; for Ray Xel a negative rim[0] encodes the cape noise UV scale */
    float photon[3]; /* v5: linear glow gated by diffuse alpha or CHAR_PHOTON_MASK */
    float pulse[2];  /* v5: glow * (1 + pulse[1] * sin(2pi * pulse[0] * time)) (Base's Flash_Speed) */
    CharTrinityLook trinity; /* MN9T, kind == 0 on standard sections */
    uint32_t trinity_fast;   /* 1 + TRINITY_FAST_* (trinity_shader.h), 0 = only the general program fits */
    uint32_t solid;          /* the section's first indices: triangles whose every texel passes the Trinity cutoff */
} CharSection;

typedef struct {
    char name[16];
    uint32_t bone;
    float pos[3];  /* bind-pose mesh space */
} CharSocket;

typedef struct {
    char name[32];
    uint32_t frames;
    float rate;
    const float *data;  /* frames x bones x (quat xyzw, pos xyz), bone-local */
} CharClip;

typedef struct {
    uint32_t bone_count, vertex_count, index_count, section_count, texture_count, clip_count, socket_count;
    int32_t *parents;
    float (*inv_bind)[12];  /* row-vector 4x3 */
    const CharVertex *vertices;
    const int8_t (*normals)[4];  /* bind-pose normals (v4), NULL otherwise */
    float to_light[3];           /* the level's dominant light (v4) */
    const uint16_t *indices;
    CharSection *sections;
    size_t texture_bytes;  /* the texture records in blob, as stored (prepare_trinity may shrink a texture in place) */
    LevelTexture *textures;
    CharClip *clips;
    CharSocket *sockets;
    const uint8_t *bone_flags;
    uint32_t body_flags;  /* union of CHAR_BODY_* present */
    int unlit;            /* no section samples the toon LUT: skinning skips the uv1 lighting terms */
    const uint8_t *extra; /* optional trailing sections after the MN9C payload (e.g. crates.bin's MN9G) */
    size_t extra_size;
    float (*mirror)[12];          /* MN9m: per-bone mirror factor (character_mirror), NULL without a mirror table */
    const uint8_t *mirror_table;  /* MN9m: (source bone, mirror axis, flip axis, 0) per bone */
    uint8_t *blob;
    size_t blob_size;
} Character;

/* One animation layer; the pose blends from `from` to `to` by `blend` (0..1). */
typedef struct {
    int clip;
    float time;
    int loop;
} AnimLayer;

typedef struct {
    const Character *character;
    LevelVertex *output;
    AnimLayer layer;
    float model[12], eye[3], light[3];
    int has_eye;
} CharacterSkinCache;

enum { CHAR_PROFILE_POSE, CHAR_PROFILE_DEFORM, CHAR_PROFILE_LIGHT, CHAR_PROFILE_COPY, CHAR_PROFILE_COUNT };
typedef struct {
    uint64_t elapsed[CHAR_PROFILE_COUNT];
    uint32_t vertices;
} CharacterProfile;
typedef uint64_t (*CharacterProfileClock)(void);

void character_profile_set(CharacterProfile *profile, CharacterProfileClock clock);
int character_load(Character *c, const char *path, char *error, size_t error_size);
/* After the GPU upload: drops the texture data from the blob (texture data becomes NULL). Returns -1 when out of
   memory (the character stays as it was). */
int character_release_textures(Character *c);
void character_free(Character *c);
int character_clip(const Character *c, const char *name);
float character_clip_length(const Character *c, int clip);
/* Skin matrices (row-vector 4x3) for a blended pose; an optional overlay replaces the bones carrying overlay_bones
   flags, weighted by overlay_weight. */
void character_pose(const Character *c, const AnimLayer *from, const AnimLayer *to, float blend, const AnimLayer *overlay,
                    float overlay_weight, uint8_t overlay_bones, float (*skin)[12]);
/* As character_pose with overlay_count overlays applied in order. */
void character_pose_layers(const Character *c, const AnimLayer *from, const AnimLayer *to, float blend,
                           const AnimLayer *overlays, const float *weights, const uint8_t *overlay_bones, int overlay_count,
                           float (*skin)[12]);
void character_pose_layers_aviator(const Character *c, const AnimLayer *from, const AnimLayer *to, float blend,
                                   const AnimLayer *overlays, const float *weights, const uint8_t *overlay_bones,
                                   int overlay_count, float arm_roll, float head_roll, float (*skin)[12]);
/* UE3 AnimNodeMirror over a posed skeleton (the skeleton's SkelMirrorTable): swaps left/right bones and mirrors them in
   mesh space, keeping proper rotations (socket-bound parts are not reflected). Returns 0 without a mirror table. */
int character_mirror(const Character *c, float (*skin)[12]);
/* Rebase an exported attachment branch onto a different body bone, preserving its independent pose. */
int character_reattach_branch(const Character *c, float (*skin)[12], uint8_t mask, int opposite,
                              const float socket[12], float root_position[3]);
/* Skinned, model-transformed vertices in the level's vertex layout. With normals and a camera position, uv1 holds the
   toon LUT coordinate (N.L, N.V); otherwise uv1 is 0.5. */
void character_skin(const Character *c, const float (*skin)[12], const float model[12], const float *eye,
                    LevelVertex *out);
int character_skin_cached(CharacterSkinCache *cache, const Character *character, const AnimLayer *layer,
                          const float model[12], const float *eye, LevelVertex *out);
/* Skins only vertices of sections visible for this arm/body state; hidden vertices keep stale data. */
void character_skin_visible(const Character *c, const float (*skin)[12], const float model[12], const float *eye,
                            LevelVertex *out, int buster, uint32_t body);
/* World position of a named socket for a posed character; returns 0 if the socket does not exist. */
int character_socket(const Character *c, const char *name, const float (*skin)[12], const float model[12], float out[3]);
/* Socket position and normalized animated bone axes in UE's unreflected local coordinates.
   Apply the socket's RelativeRotation to rows before attaching an effect. */
int character_socket_frame(const Character *c, const char *name, const float (*skin)[12], const float model[12],
                           float position[3], float rows[9]);

/* One independent vertex range of a deferred character_skin / character_skin_visible; safe to run on any thread. */
typedef struct {
    const Character *character;
    const float (*bones)[12];
    float eye[3];
    int has_eye;
    uint32_t first, end;
    LevelVertex *out;
} CharacterSkinJob;
#define CHARACTER_SKIN_JOB_VERTICES 1024
/* Fills bones (skin * model, bone_count entries; must outlive the jobs) and the jobs covering exactly the vertices
   character_skin (visible_only 0) or character_skin_visible would write. The eye is copied. Returns the job count,
   or 0 (nothing written) if max_jobs is too small. */
uint32_t character_skin_jobs(const Character *c, const float (*skin)[12], const float model[12], const float *eye,
                             LevelVertex *out, int visible_only, int buster, uint32_t body, float (*bones)[12],
                             CharacterSkinJob *jobs, uint32_t max_jobs);
void character_skin_job_run(const CharacterSkinJob *job);

static inline uint32_t character_body(const Character *c, uint32_t want) {
    return (c->body_flags & want) ? want : CHAR_BODY_NORMAL;
}

static inline int character_has_flag(const Character *c, uint32_t flag) {
    for (uint32_t s = 0; s < c->section_count; s++)
        if (c->sections[s].flags & flag) return 1;
    return 0;
}

static inline int character_section_visible(const CharSection *s, int buster, uint32_t body) {
    if ((s->flags & CHAR_ATTACHED_WEAPON) && (body & CHAR_WEAPON_HIDDEN)) return 0;
    if (s->flags & CHAR_FORM_MASK) {
        uint32_t form = body & CHAR_FORM_MASK;
        if ((s->flags & CHAR_RAY_ARM_RIGHT) && (body & CHAR_RAY_ARM_LEFT)) form = CHAR_FORM((body >> 24) & 15u);
        if ((s->flags & CHAR_FORM_MASK) != form) return 0;
    }
    if (CHAR_SEGMENT(s->flags)) {
        const uint32_t segment = CHAR_SEGMENT(s->flags) - 1u;
        if (!((body >> (CHAR_SEGMENT_SHIFT + segment / 8u)) & 1u) || segment % 8u >= (body >> 28)) return 0;
    }
    if ((s->flags & CHAR_BODY_MASK) && !(s->flags & body)) return 0;
    if (s->flags & CHAR_ARM) {
        if ((body & CHAR_BODY_MASK) != CHAR_BODY_NORMAL) return 0;
        if ((s->flags & CHAR_HAND_FINISH) != (body & CHAR_HAND_FINISH)) return 0;
    }
    return !((s->flags & CHAR_ARM_NORMAL) && buster) && !((s->flags & CHAR_ARM_BUSTER) && !buster);
}

/* The section's photon glow at material time `time`. */
static inline void character_photon(const CharSection *s, float time, float out[3]) {
    const float k = 1.0f + s->pulse[1] * sinf(6.2831853f * s->pulse[0] * time);
    for (int i = 0; i < 3; i++) out[i] = s->photon[i] * k;
}

/* Shifts uv0.v of the skinned vertices of every section carrying `flag`. */
static inline void character_offset_v(const Character *c, LevelVertex *out, uint32_t flag, float dv) {
    for (uint32_t s = 0; s < c->section_count; s++)
        if (c->sections[s].flags & flag)
            for (uint32_t v = c->sections[s].vertex_first; v < c->sections[s].vertex_end; v++) out[v].uv0[1] += dv;
}

#endif
