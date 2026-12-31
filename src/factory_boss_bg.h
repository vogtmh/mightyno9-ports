#ifndef MN9_FACTORY_BOSS_BG_H
#define MN9_FACTORY_BOSS_BG_H
/* Bs12's room background (Map14_Factory_page10):
   - MN9Gm51PawnBG_0 / _13 / _5 / _7 / _9: Gm51 robot arms hanging over the assembly lines (PHYS_Flying, DrawScale 1,
     mesh Rotation yaw -16384). StateDefault plays Gm51_Stay (ChangeAnimActionState 0); PostInitAnimTree sets
     Arm_TransrationZ (SkelControlSingleBone on M_Arm4, bAddTranslation, world space) to Z 1000.
   - MN9Bs12BG_Arm_1 / _Head_1 / _Waist_1 (MN9Bs12BG_FlowPartBase, DrawScale 0.8, no AnimTree): PHYS_Falling onto
     MN9MoveFloorVolume_0 (x 3456, top z 896, MoveDir -Y at MoveSpeedTbl[0] 150); Tick puts one back to
     MoveStartPosition's Y (Note_2) once it passes MoveEndPosition (Note_0). MOP_Bottom: the mesh stands on the belt
     with its component Translation.
   Port: one skin per model at the origin, drawn at each actor's matrix (factory_boss_bg_matrix). */
#include <math.h>
#include <string.h>

#include "character.h"

enum { BOSS_BG_GM51, BOSS_BG_ARM, BOSS_BG_HEAD, BOSS_BG_WAIST, BOSS_BG_ICE, BOSS_BG_MODELS };
/* BOSS_BG_ICE: Demo_3's Gm17 ice block under Cryosphere (factory_cameo_ice places it), loaded with these. */
static const char *const boss_bg_files[BOSS_BG_MODELS] = {"gm51bg.bin", "bs12bg_arm.bin", "bs12bg_head.bin",
                                                         "bs12bg_waist.bin", "iceblock.bin"};
#define BOSS_BG_ARMS 5
#define BOSS_BG_PARTS 3
#define BOSS_BG_ARM_BONES 1u        /* asset-importer GM51_ARM_BONES: M_Arm4's branch */
#define BOSS_BG_ARM_LIFT 1000.0f    /* Arm_TransrationZ */
#define BOSS_BG_FLOW_SPEED 150.0f   /* MN9MoveFloorVolume MoveSpeedTbl[0] */
#define BOSS_BG_FLOW_START 60551.35f  /* Note_2 */
#define BOSS_BG_FLOW_END 55002.36f    /* Note_0 */
#define BOSS_BG_BELT_Z 896.0f
#define BOSS_BG_PART_SCALE 0.8f
#define BOSS_BG_ROOM_Y0 54000.0f    /* drawn while the camera is in the boss room */
#define BOSS_BG_ROOM_Y1 61000.0f

/* x y z, mesh yaw (UE units). */
static const float boss_bg_arms[BOSS_BG_ARMS][4] = {
    {1408.0f, 57776.0f, 1664.0f, -16384.0f}, {1760.0f, 57664.0f, 1664.0f, -16384.0f},
    {2064.0f, 58048.0f, 1648.0f, -16384.0f}, {2304.0f, 57280.0f, 1856.0f, -16384.0f},
    {2736.0f, 56192.0f, 1728.0f, -16384.0f}};
/* Location x y, mesh Translation z, mesh yaw, per part (BOSS_BG_ARM .. WAIST). */
static const float boss_bg_parts[BOSS_BG_PARTS][4] = {
    {3472.0f, 55952.0f, 0.0f, -20024.0f}, {3520.0f, 57696.0f, 150.0f, -29127.0f}, {3456.0f, 59568.0f, 70.0f, -20024.0f}};

typedef struct {
    float part_y[BOSS_BG_PARTS];
} FactoryBossBg;

static inline void factory_boss_bg_reset(FactoryBossBg *b) {
    for (int i = 0; i < BOSS_BG_PARTS; i++) b->part_y[i] = boss_bg_parts[i][1];
}

static inline void factory_boss_bg_update(FactoryBossBg *b, float dt) {
    for (int i = 0; i < BOSS_BG_PARTS; i++)
        if ((b->part_y[i] -= BOSS_BG_FLOW_SPEED * dt) < BOSS_BG_FLOW_END) b->part_y[i] = BOSS_BG_FLOW_START;
}

static inline int factory_boss_bg_visible(float camera_y) {
    return camera_y > BOSS_BG_ROOM_Y0 && camera_y < BOSS_BG_ROOM_Y1;
}

#define FACTORY_BG_LOD_SECTIONS 6
static inline int factory_boss_bg_lod(const Character *c, CharSection out[FACTORY_BG_LOD_SECTIONS]) {
    if (!c->section_count || c->section_count > FACTORY_BG_LOD_SECTIONS ||
        c->extra_size != 4 + 4 * c->section_count || memcmp(c->extra, "MN9L", 4)) return 0;
    uint32_t full_end = 0;
    for (uint32_t i = 0; i < c->section_count; i++) {
        const CharSection *s = &c->sections[i];
        if (s->first != full_end || s->count > c->index_count - full_end) return 0;
        full_end += s->count;
    }
    if (full_end == c->index_count ||
        (uint64_t)(c->index_count - full_end) * 4 > (uint64_t)full_end * 3) return 0;
    uint32_t first = full_end;
    for (uint32_t i = 0; i < c->section_count; i++) {
        uint32_t count;
        memcpy(&count, c->extra + 4 + 4 * i, sizeof(count));
        if (count % 3 || count > c->sections[i].count || count > c->index_count - first ||
            (!count && c->sections[i].count)) return 0;
        out[i] = c->sections[i];
        out[i].first = first;
        out[i].count = count;
        first += count;
    }
    if (first != c->index_count) return 0;
    return 1;
}

/* Model k's instance i: Gm51 arm i (model BOSS_BG_GM51) or the part of model k (i 0). */
static inline int factory_boss_bg_matrix(const FactoryBossBg *b, int k, int i, float out[12]) {
    const float *a;
    float pos[3], scale;
    if (k == BOSS_BG_GM51) {
        if (i >= BOSS_BG_ARMS) return 0;
        a = boss_bg_arms[i];
        pos[0] = a[0], pos[1] = a[1], pos[2] = a[2], scale = 1.0f;
    } else {
        if (i != 0 || k >= BOSS_BG_ICE) return 0;
        a = boss_bg_parts[k - 1];
        pos[0] = a[0], pos[1] = b->part_y[k - 1], pos[2] = BOSS_BG_BELT_Z + BOSS_BG_PART_SCALE * a[2];
        scale = BOSS_BG_PART_SCALE;
    }
    const float yaw = a[3] * 6.2831853f / 65536.0f, c = cosf(yaw) * scale, s = sinf(yaw) * scale;
    const float m[12] = {c, s, 0, -s, c, 0, 0, 0, scale, pos[0], pos[1], pos[2]};
    memcpy(out, m, sizeof(m));
    return 1;
}

/* The shared skin: Gm51_Stay (or clip at time, held at its end: factory_bs12_robot_arm_clip) with M_Arm4's branch
   lifted, the parts in their bind pose. */
static inline void factory_boss_bg_pose(const Character *c, int k, const char *clip_name, float time, float (*skin)[12]) {
    static const float identity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    int clip = k == BOSS_BG_GM51 && c->clip_count && clip_name ? character_clip(c, clip_name) : -1;
    if (clip < 0) clip = k == BOSS_BG_GM51 && c->clip_count ? character_clip(c, "Gm51_Stay") : -1, time = 0.0f;
    if (clip < 0) {
        for (uint32_t bone = 0; bone < c->bone_count; bone++) memcpy(skin[bone], identity, sizeof(identity));
        return;
    }
    const AnimLayer layer = {clip, fminf(fmaxf(time, 0.0f), character_clip_length(c, clip) - 1e-3f), 0};
    character_pose(c, NULL, &layer, 1.0f, NULL, 0.0f, 0, skin);
    for (uint32_t bone = 0; c->bone_flags && bone < c->bone_count; bone++)
        if (c->bone_flags[bone] & BOSS_BG_ARM_BONES) skin[bone][11] += BOSS_BG_ARM_LIFT;
}

#endif
