#ifndef MN9_ARENA_BOSS_H
#define MN9_ARENA_BOSS_H
/* The bosses that fight in their stage's arena (stage_has_arena_boss): Battalion, Dynatron, Brandish, Cryosphere and
   Countershade share BossBs05; these pick the stage's one. */
#include "boss_bs01.h"
#include "boss_bs02.h"
#include "boss_bs03.h"
#include "boss_bs04.h"
#include "boss_bs06.h"
#include "boss_bs07.h"
#include "boss_bs08.h"
#include "boss_bs11.h"
#include "boss_bs13.h"
#include "boss_bs20.h"
#include "colo_final.h"
#include "stage_dialogue.h"
#include "stage_select.h"
#include "tutorial_boss.h"
#include "viewer.h"

static inline int arena_boss_health(int stage) {
    return stage == STAGE_HIGHWAY ? BS07_HEALTH : stage == STAGE_POWER_PLANT ? BS03_HEALTH :
           stage == STAGE_WATER_WORKS ? BS02_HEALTH : stage == STAGE_CAPITOL ? BS08_HEALTH :
           stage == STAGE_OIL_PLATFORM ? BS01_HEALTH : stage == STAGE_RADIO_TOWER ? BS06_HEALTH :
           stage == STAGE_RAY ? BS20_HEALTH : stage == STAGE_XEL_MINE ? BS04_HEALTH :
           stage == STAGE_PRISON ? BS11_HEALTH : stage == STAGE_COLOSSEUM ? BS13_HEALTH : BS05_HEALTH;
}

static inline const char *arena_boss_name(int stage) {
    return stage == STAGE_HIGHWAY ? "Brandish" : stage == STAGE_POWER_PLANT ? "Dynatron" :
           stage == STAGE_WATER_WORKS ? "Cryosphere" : stage == STAGE_CAPITOL ? "Countershade" :
           stage == STAGE_OIL_PLATFORM ? "Pyrogen" : stage == STAGE_RADIO_TOWER ? "Aviator" :
           stage == STAGE_RAY ? "Ray" : stage == STAGE_XEL_MINE ? "Seismic" : stage == STAGE_PRISON ? "K9" :
           stage == STAGE_COLOSSEUM ? "Trinity" : "Battalion";
}

static inline int arena_boss_can_enter(int stage, const BossBs05 *b, const Player *p) {
    return stage == STAGE_HIGHWAY ? bs07_can_enter(p) : stage == STAGE_POWER_PLANT ? bs03_can_enter(p)
         : stage == STAGE_WATER_WORKS ? bs02_can_enter(p) : stage == STAGE_CAPITOL ? bs08_can_enter(p)
         : stage == STAGE_OIL_PLATFORM ? bs01_can_enter(p)
         : stage == STAGE_RADIO_TOWER ? bs06_can_enter(p) : stage == STAGE_RAY ? bs20_can_enter(b, p)
         : stage == STAGE_XEL_MINE ? bs04_can_enter(p)
         : stage == STAGE_PRISON ? bs11_can_enter(p)
         : stage == STAGE_COLOSSEUM ? bs13_can_enter(p)
         : bs05_can_enter(p);
}

static inline int arena_boss_reset_requested(int stage, const BossBs05 *b, const Player *p) {
    return player_has_event(p, PEV_RESPAWN) ||
           (stage == STAGE_OIL_PLATFORM && bs05_active(b) && p->dead_time > 0);
}

static inline void bs01_intro_dialogue(const BossBs05 *b, int previous, StageDialogueRun *run) {
    if (previous != BS01_INTRO_SETTLE || b->d1.intro_scene != BS01_INTRO_BACK) return;
    stage_dialogue_boss(run);
    /* The three one-second delays are part of the entrance now, not a timer from touching the trigger. */
    const int i = run->data ? dialogue_index(run->data, 16) : -1;
    if (i >= 0 && run->wait[i] >= 0) run->wait[i] = 0;
}

/* Map05_WWB13: MS0010 EndMessage starts the jump. Keep the exported MS0011 follow-up pending
   through the additional landing wait, so it still holds Beck and participates in the normal dialogue skip. */
static inline int bs02_intro_dialogue_hold(BossBs05 *b, StageDialogueRun *run) {
    const int next = run->data ? dialogue_index(run->data, 11) : -1;
    if (next >= 0 && run->data->messages[next].boss) {
        switch (b->d2.intro_step) {
        case BS02_INTRO_SIT:
            if (run->ended_id == 10 && !run->done[next]) {
                bs02_intro_jump(b);
                run->wait[next] = ceilf(b->d2.intro_air_time / BS02_APPEAR_POLL) * BS02_APPEAR_POLL + 1.0f;
                return 1;
            }
            if (stage_dialogue_busy(run, 10)) {
                bs02_intro_place(b, BS02_PERCH_X, BS02_PERCH_Y, BS02_PERCH_Z);
                return 1;
            }
            break;
        case BS02_INTRO_JUMP:
            /* Dialogue can tick while the boss update is paused. Don't let it pass the landing gate. */
            if (run->wait[next] >= 0)
                run->wait[next] = fmaxf(run->wait[next], b->d2.intro_air_time - b->state_t + 1.0f);
            /* fall through */
        case BS02_INTRO_STAY:
            if (stage_dialogue_busy(run, 11)) return 1;
            if (b->d2.intro_step == BS02_INTRO_STAY && run->ended_id == 11) {
                b->d2.intro_step = BS02_INTRO_POSE;
                b->card_t = 0;  /* BattlePose and CamInterp are triggered by the same EndMessage. */
                return 0;
            }
            break;
        case BS02_INTRO_POSE:
            return 0;
        }
    }
    b->d2.intro_step = BS02_INTRO_NONE;
    bs02_intro_land(b);  /* Skipping dialogue still uses the card's landing position. */
    return stage_dialogue_boss_busy(run);
}

static inline int arena_boss_intro_hold(BossBs05 *b, StageDialogueRun *dialogue) {
    if (b->state == BS05_INTRO && b->d2.intro_step && !b->ray_player) return bs02_intro_dialogue_hold(b, dialogue);
    if (b->pyro && b->d1.intro_scene) {
        switch (b->d1.intro_scene) {
        case BS01_INTRO_BACK: return stage_dialogue_busy(dialogue, 16);
        case BS01_INTRO_TURN: return stage_dialogue_busy(dialogue, 17);
        case BS01_INTRO_LAND: return stage_dialogue_busy(dialogue, 18) || stage_dialogue_busy(dialogue, 19);
        default: return 0;
        }
    }
    if (b->countershade) return 0;  /* MS0013/14 gate their own beats; MS0015 never pauses the card. */
    return stage_dialogue_boss_busy(dialogue);
}

static inline int arena_boss_bloom_allowed(int stage, const BossBs05 *b) {
    return !(stage == STAGE_OIL_PLATFORM && b->state == BS05_INTRO &&
             b->intro_t >= b->card_t && b->intro_t < bs05_card_end(b));
}

/* The boss gauge shows (Ray's forced battles have none). */
/* Hidden through the defeat scene after the kill room (its HUD stays off until the result). */
static inline int arena_boss_gauge(int stage, const BossBs05 *b) {
    if (b->bat.end_scene || b->d6.end_scene || b->d7.end_scene) return 0;
    if (b->k9) return b->d11.scene != BS11_SCENE_END;
    if (b->trinity) return !b->d13.final_reveal && b->d13.phase != BS13_PHASE_FINAL &&
        b->d13.phase != BS13_PHASE_SEED_FINISH && b->d13.phase != BS13_PHASE_CLOUD_DEAD &&
        b->d13.phase != BS13_PHASE_WORM_INTRO;
    return stage != STAGE_RAY || bs20_gauge(b);
}

static inline void arena_boss_init_stage(int stage, BossBs05 *b, const CollisionGrid *g, const Level *lv,
                                         const AudioBank *bank, const Player *p) {
    if (stage == STAGE_RAY) bs20_init_stage(b, g, lv, bank, p);
    else if (stage == STAGE_HIGHWAY) bs07_init_stage(b, g, lv, bank);
    else if (stage == STAGE_POWER_PLANT) bs03_init_stage(b, g, lv, bank);
    else if (stage == STAGE_WATER_WORKS) bs02_init_stage(b, g, lv, bank);
    else if (stage == STAGE_CAPITOL) bs08_init_stage(b, g, lv, bank);
    else if (stage == STAGE_OIL_PLATFORM) bs01_init_stage(b, g, lv, bank);
    else if (stage == STAGE_RADIO_TOWER) bs06_init_stage(b, g, lv, bank);
    else if (stage == STAGE_XEL_MINE) bs04_init_stage(b, g, lv, bank);
    else if (stage == STAGE_PRISON) bs11_init_stage(b, g, lv, bank);
    else if (stage == STAGE_COLOSSEUM) bs13_init_stage(b, g, lv, bank);
    else bs05_init_stage(b, g, lv, bank);
    /* the Mighty stages' SeqCond_PlayerType Ray branches (Prison is Call's boss, Bs20 Beck's) */
    b->ray_player = p && p->character == PLAYER_RAY && stage != STAGE_RAY && stage != STAGE_PRISON;
}

static inline int arena_boss_update(int stage, BossBs05 *b, Player *p, Enemies *enemies, AudioMixer *mixer,
                                    const Level *level, int *health, float dt) {
    return stage == STAGE_HIGHWAY ? bs07_update(b, p, &p->grid, level, health, dt)
         : stage == STAGE_POWER_PLANT ? bs03_update(b, p, enemies, mixer, health, dt)
         : stage == STAGE_WATER_WORKS ? bs02_update(b, p, enemies, mixer, health, dt)
         : stage == STAGE_CAPITOL     ? bs08_update(b, p, enemies, mixer, health, dt)
         : stage == STAGE_OIL_PLATFORM ? bs01_update(b, p, enemies, mixer, health, dt)
         : stage == STAGE_RADIO_TOWER ? bs06_update(b, p, enemies, mixer, health, dt)
         : stage == STAGE_RAY ? bs20_update(b, p, enemies, mixer, health, dt)
         : stage == STAGE_XEL_MINE ? bs04_update(b, p, enemies, mixer, health, dt)
         : stage == STAGE_PRISON ? bs11_update(b, p, enemies, mixer, health, dt)
         : stage == STAGE_COLOSSEUM ? bs13_update(b, p, enemies, mixer, health, dt)
                                      : bs05_update(b, p, enemies, mixer, health, dt);
}

static inline void arena_boss_effects(int stage, BossBs05 *b, EffectWorld *world, AudioMixer *mixer,
                                      Enemies *enemies, const Player *p) {
    if (stage == STAGE_HIGHWAY) bs07_effects(b, world, mixer);
    else if (stage == STAGE_POWER_PLANT) bs03_effects(b, world, mixer, enemies, p);
    else if (stage == STAGE_WATER_WORKS) bs02_effects(b, world, mixer);
    else if (stage == STAGE_CAPITOL) bs08_effects(b, world, mixer);
    else if (stage == STAGE_OIL_PLATFORM) bs01_effects(b, world, mixer);
    else if (stage == STAGE_RADIO_TOWER) bs06_effects(b, world, mixer);
    else if (stage == STAGE_XEL_MINE) bs04_effects(b, world, mixer);
    else if (stage == STAGE_PRISON) bs11_effects(b, world, mixer);
    else if (stage == STAGE_COLOSSEUM) bs13_effects(b, world, mixer);
    else if (stage == STAGE_RAY) {
        bs20_effects(b, world, mixer, p);
        bs20_music(b, mixer);
    }
    else bs05_effects(b, world, mixer);
}

static inline int arena_boss_pose(int stage, const BossBs05 *b, const char **clip, float *time, int *loop,
                                  float model[12]) {
    return stage == STAGE_HIGHWAY ? bs07_pose(b, clip, time, loop, model)
         : stage == STAGE_POWER_PLANT ? bs03_pose(b, clip, time, loop, model)
         : stage == STAGE_WATER_WORKS ? bs02_pose(b, clip, time, loop, model)
         : stage == STAGE_CAPITOL     ? bs08_pose(b, clip, time, loop, model)
         : stage == STAGE_OIL_PLATFORM ? bs01_pose(b, clip, time, loop, model)
         : stage == STAGE_RADIO_TOWER ? bs06_pose(b, clip, time, loop, model)
         : stage == STAGE_RAY ? bs20_pose(b, clip, time, loop, model)
         : stage == STAGE_XEL_MINE ? bs04_pose(b, clip, time, loop, model)
         : stage == STAGE_PRISON ? bs11_pose(b, clip, time, loop, model)
         : stage == STAGE_COLOSSEUM ? bs13_pose(b, clip, time, loop, model)
                                      : bs05_pose(b, clip, time, loop, model);
}

/* The boss AnimTrees' AnimNodeMirror: facing left the model turns round and the pose plays mirrored (character_mirror,
   applied by the caller after arena_boss_pose's clip; bs05_skin_pose / bs06_skin_pose mirror their own pose). */
static inline int arena_boss_pose_mirrored(int stage, const BossBs05 *b) {
    return stage == STAGE_HIGHWAY ? bs07_pose_mirrored(b) : stage == STAGE_OIL_PLATFORM ? bs01_mirrored(b)
         : stage == STAGE_RAY ? bs20_mirrored(b) : stage == STAGE_WATER_WORKS ? bs02_mirrored(b)
         : stage == STAGE_POWER_PLANT ? bs03_mirrored(b) : stage == STAGE_XEL_MINE ? bs04_mirrored(b)
         : stage == STAGE_PRISON ? bs11_mirrored(b) : 0;
}

/* The boss model's section mask (Brandish's sword, Cryosphere's arm pair, Aviator's blades in its BattlePose). */
static inline uint32_t arena_boss_body(int stage, const BossBs05 *b) {
    return stage == STAGE_HIGHWAY ? (uint32_t)bs07_body(b) : stage == STAGE_WATER_WORKS ? bs02_body(b)
         : stage == STAGE_XEL_MINE ? bs04_body(b) : stage == STAGE_PRISON ? bs11_body(b)
         : stage == STAGE_COLOSSEUM ? bs13_body(b)
         : stage == STAGE_RADIO_TOWER && b->state == BS05_INTRO ? CHAR_BODY_NORMAL | CHAR_WEAPON_HIDDEN
         : bs05_main_gun_piles(b) ? CHAR_BODY_NORMAL | CHAR_WEAPON_HIDDEN | CHAR_FORM(2) : CHAR_BODY_NORMAL;
}

/* The CHAR_EYE sections' v offset (ChangeEyePattern: Vmove .125 rows up). */
static inline float arena_boss_eye_v(int stage, const BossBs05 *b) {
    /* Pattern 5 from BossAppearing / BattlePose (ChangeEyePattern, Dynatron's SetFacialMaterial) until
       BossReadyBattle sets 0 again; Battalion's and Aviator's port intros start at their BattlePose. */
    const int intro = b->state == BS05_INTRO && b->intro_t >= 0;
    const int pattern = stage == STAGE_HIGHWAY ? bs07_eye_pattern(b)
                      : stage == STAGE_OIL_PLATFORM ? (b->bat.end_scene ? (b->state_t < BS01_DEFEAT_REPAIR_TIME ? 1 : 6)
                          : intro && (b->d1.intro_scene == BS01_INTRO_POSE || b->intro_t >= 3.6f) ? 5 : 0)
                      : stage == STAGE_POWER_PLANT ? (intro && b->intro_t >= 4.0f ? 5 : 0)
                      : stage == STAGE_XEL_MINE ? (intro && b->intro_t >= 1.5667f ? 5 : 0)
                      : stage == STAGE_MILITARY_BASE || stage == STAGE_RADIO_TOWER ? (intro ? 5 : 0) : 0;
    return -.125f * (float)pattern;
}

/* port: the Ray stage's final arena (Bs20, Beck past y 59000) tints its occupants red like the reference video's
   (15-vermillion-destroyer-ray.mp4 420 / 458 s); the baked lightmaps only colour the scenery. */
static inline void arena_room_light(int stage, float player_y, float out[3]) {
    const int red = stage == STAGE_RAY && player_y > 59000.0f;
    out[0] = 1.0f;
    out[1] = red ? .62f : 1.0f;
    out[2] = red ? .58f : 1.0f;
}

static inline int arena_boss_take_fine_play(BossBs05 *boss) {
    if (boss->trinity) {
        const int count = (int)boss->d13.fine_pending;
        boss->d13.fine_pending = 0;
        return count;
    }
    int *pending = boss->ray ? &boss->d20.fine_play : boss->d6.active ? &boss->d6.fine_play
                 : boss->brandish ? &boss->d7.fine_play : boss->k9 ? &boss->d11.fine_play : &boss->bat.fine_play;
    const int count = *pending;
    *pending = 0;
    return count;
}

/* The defeat: kill room, the boss's end scene, EffectClear and the result. Battalion's SubSeq_BossKilled stands
   Beck at Note_32 before BossKilledReturnCamera, then (first clear) MN9Pl01Pawn.StateGetWeapon. */
/* The persistent level's SeqVar_Objects that BossKillRoom's SubSeq_BossKilled reads after the kill room:
   BossKilledFinishedReturnLocation (Beck), BossKilledReturnTeleportBoss and BossKilledReturnCamera (FOV 45). */
typedef struct {
    int stage, weapon;
    float beck_y, boss_y, camera[3];
    float rotation[3];  /* UE pitch, yaw, roll units */
} ArenaDefeatScene;

static inline const ArenaDefeatScene *arena_defeat_scene(int stage) {
    static const ArenaDefeatScene scenes[] = {
        {STAGE_OIL_PLATFORM, PLAYER_WEAPON_PYRO, 78847.328f, 79485.227f,  /* Note_0, Note_17, CameraActor_2 */
         {-690.870f, 79343.945f, 801.490f}, {1004, 2050, 199}},
        {STAGE_WATER_WORKS, PLAYER_WEAPON_CRYO, 55273.961f, 56140.0f,  /* Note_5, Note_3, CameraActor_0 */
         {-461.655f, 56152.055f, -3304.215f}, {768, 0, 0}},
        {STAGE_POWER_PLANT, PLAYER_WEAPON_DYNA, 87366.922f, 88107.391f,  /* Note_3, Note_0, CameraActor_0 */
         {-626.792f, 88116.203f, 5941.969f}, {-576, -169, 1}},
        {STAGE_CAPITOL, PLAYER_WEAPON_COUNTERSHADE, 84216.25f, 85126.383f,  /* Note_1, Note_20, CameraActor_1 */
         {-829.561f, 85008.0f, 1824.0f}, {-980, 1036, -300}},
    };
    for (size_t i = 0; i < sizeof(scenes) / sizeof(scenes[0]); i++)
        if (scenes[i].stage == stage) return &scenes[i];
    return NULL;
}

static inline void arena_boss_finish(int stage, TutorialBoss *boss, const BossBs05 *b, AudioMixer *mixer,
                                     const Player *p, const ResultThresholds *thresholds, int first_clear,
                                     const StartEffect *image, const StartEffect *banner) {
    const float center[3] = {b->plane_x, b->y, b->z + 95};
    const int ray_finale = stage == STAGE_RAY && !boss->challenge && !boss->rush;
    const float camera[3] = {ray_finale ? -613.004f : -2284, ray_finale ? 65727.148f : b->y,
                             ray_finale ? -35.552f : b->z + 182};
    if (stage == STAGE_COLOSSEUM) {  /* The core hit owns the kill room; now hand off to the result. */
        tutorial_boss_start_clear(boss, thresholds);
        boss->hud_hidden = 1;
        return;
    }
    if (stage == STAGE_PRISON) {  /* SubSeq_BossBattleEndScene ran in bs11_update: EffectClear and the result */
        static const float fade[4] = {1.0f, BS11_EPILOGUE_SWAP + .5f, BS11_EPILOGUE_SWAP + 1.5f, BS11_EPILOGUE_STOP + 1.0f};
        tutorial_boss_start_clear(boss, thresholds);
        tutorial_boss_epilogue(boss, BS11_EPILOGUE_TIME, fade);  /* the elevator reaches its door */
        boss->hud_hidden = 1;  /* the HUD stays out from bDieStart */
        return;
    }
    boss->ray = b->ray_player;
    const int battalion = stage == STAGE_MILITARY_BASE;
    const int brandish = stage == STAGE_HIGHWAY;
    const int radio = stage == STAGE_RADIO_TOWER;
    const int seismic = stage == STAGE_XEL_MINE;
    tutorial_boss_start_finish(boss, mixer, p, center,
                              battalion ? bat_return_camera : brandish ? bs07_return_camera
                              : radio ? bs06_return_camera : seismic ? bs04_return_camera : camera, thresholds);
    const float unit = 6.283185307f / 65536;
    if (brandish) {
        boss->finish_angles[0] = -576 * unit;
        boss->finish_angles[1] = -169 * unit;
        boss->finish_angles[2] = unit;
        tutorial_boss_defeat_scene(boss, BS07_BECK_Y, b->arena[1]);
        if (first_clear) tutorial_boss_get_weapon(boss, PLAYER_WEAPON_BRANDISH, image, banner);
        return;
    }
    if (radio) {
        boss->finish_angles[0] = bs06_return_angles[0] * unit;
        boss->finish_angles[1] = bs06_return_angles[1] * unit;
        boss->finish_angles[2] = -bs06_return_angles[2] * unit;  /* UE roll tips the right axis down */
        tutorial_boss_defeat_scene(boss, BS06_RETURN_BECK_Y, BS06_RETURN_BECK_Z);
        if (first_clear) tutorial_boss_get_weapon(boss, PLAYER_WEAPON_AVIATOR, image, banner);
        return;
    }
    if (seismic) {
        boss->finish_angles[0] = bs04_return_angles[0] * unit;
        boss->finish_angles[1] = bs04_return_angles[1] * unit;
        boss->finish_angles[2] = -bs04_return_angles[2] * unit;
        const float center_z = boss->ray ? BS04_RETURN_RAY_Z : BS04_RETURN_BECK_Z;
        float feet = center_z - 64.0f;
        if (b->level) {
            /* Beck's teleport marker overlaps the floor with his cylinder; place his feet above it. */
            const float floor = collide_down(&p->grid, b->level, BS04_RETURN_PLAYER_Y, center_z, feet);
            feet = fmaxf(feet, floor);
        }
        tutorial_boss_defeat_scene(boss, BS04_RETURN_PLAYER_Y, feet);
        if (first_clear) tutorial_boss_get_weapon(boss, PLAYER_WEAPON_MIC, image, banner);
        return;
    }
    if (ray_finale) {
        /* BossKilledFinished -> MS0010 -> EffectClear/ResultBasic -> GetWeapon -> MS0011 -> GoBack. */
        const float fade[] = {0, 0, 0, 0};
        tutorial_boss_defeat_scene(boss, 64900.988f, b->arena[1]);  /* Note_7 */
        tutorial_boss_epilogue(boss, 2.0f, fade);
        return;
    }
    if (battalion) {
        tutorial_boss_defeat_scene(boss, BAT_BECK_Y, b->arena[1]);
        if (first_clear) tutorial_boss_get_weapon(boss, PLAYER_WEAPON_BATTALION, image, banner);
        return;
    }
    const ArenaDefeatScene *scene = arena_defeat_scene(stage);
    if (!scene) return;
    tutorial_boss_start_finish(boss, mixer, p, center, scene->camera, thresholds);
    boss->finish_angles[0] = scene->rotation[0] * unit;
    boss->finish_angles[1] = scene->rotation[1] * unit;
    boss->finish_angles[2] = -scene->rotation[2] * unit;  /* UE roll tips the right axis down */
    tutorial_boss_defeat_scene(boss, scene->beck_y, b->arena[1]);
    if (stage == STAGE_CAPITOL || (stage == STAGE_POWER_PLANT && !boss->ray)) boss->defeat_delay = BOSS_DEFEAT_FADE;
    if (first_clear) tutorial_boss_get_weapon(boss, scene->weapon, image, banner);
}

static inline int arena_boss_ray_finale(int stage, const TutorialBoss *boss) {
    return stage == STAGE_RAY && boss->defeat_scene && boss->step >= BOSS_DEFEAT && boss->step <= BOSS_EPILOGUE;
}

static inline float arena_boss_ray_finale_camera(const TutorialBoss *boss, Camera *cam) {
    memcpy(cam->pos, boss->finish_camera, sizeof(boss->finish_camera));
    cam->pitch = cam->yaw = cam->roll = 0;
    return 1 / tanf(22.5f * .01745329252f);
}

static inline void arena_ray_last_stand(BossBs05 *b) {
    if (b->d20.scene_step != BS20_LAST_COLLAPSED) return;
    bs20_anim(&b->d20, "Bs20_Demo_StandUp", 0);
    bs20_mb1_step(&b->d20, BS20_LAST_STAND_UP);
}

static inline void arena_ray_last_dialogue(const TutorialBoss *boss, BossBs05 *b, const StageDialogueRun *run) {
    if (!b->ray || boss->step != BOSS_DEFEAT || boss->defeat_message != 2) return;
    if (stage_dialogue_end_page(run, 10) == 1) arena_ray_last_stand(b);
}

static inline int arena_ray_last_skip(const TutorialBoss *boss, BossBs05 *b, StageDialogueRun *run, AudioMixer *mixer) {
    if (!b->ray || boss->step != BOSS_DEFEAT || boss->defeat_message != 2 || b->d20.scene_step > BS20_LAST_HOWL) return 0;
    stage_dialogue_close(run, mixer, 10);
    b->d20.howl = 0;
    bs20_mb1_step(&b->d20, BS20_LAST_EXIT_FADE);
    return 1;
}

static inline float arena_ray_last_black(const BossBs05 *b) {
    if (!b->ray || b->state != BS05_DEAD || !b->bat.end_scene) return 0;
    if (b->d20.scene_step == BS20_LAST_EXIT_FADE) return fminf(1, b->d20.scene_t);
    if (b->d20.scene_step == BS20_LAST_EXIT_REVEAL) return fmaxf(0, 1 - b->d20.scene_t);
    return 0;
}

static inline void arena_ray_last_update(TutorialBoss *boss, BossBs05 *b, const StageDialogueRun *run) {
    Bs20Data *d = &b->d20;
    const float dt = fmaxf(0, boss->step_t - b->state_t);
    b->state_t = boss->step_t;
    d->scene_t += dt;
    d->anim_t += dt;
    const int talking = stage_dialogue_busy(run, 10);
    switch (d->scene_step) {
    case BS20_LAST_COLLAPSED:
        if (!talking) arena_ray_last_stand(b);
        break;
    case BS20_LAST_STAND_UP:
        if (!bs20_anim_done(b, .55f)) break;
        bs20_anim(d, "Bs20_Howling", 1);
        d->howl = 1;
        bs20_mb1_step(d, BS20_LAST_HOWL);
        break;
    case BS20_LAST_HOWL:
        if (talking) break;
        d->howl = 0;
        bs20_anim(d, "Pl03_W00_JumpHerald", 0);
        bs20_mb1_step(d, BS20_LAST_JUMP_START);
        break;
    case BS20_LAST_JUMP_START:
        if (!bs20_anim_done(b, .4f)) break;
        bs20_anim(d, "Pl03_W00_JumpUp", 1);
        bs20_mb1_step(d, BS20_LAST_JUMP_WINDUP);
        break;
    case BS20_LAST_JUMP_WINDUP:
        if (d->scene_t < .07f) break;
        bs20_se(d, 0, b);
        bs20_mb1_step(d, BS20_LAST_RISE);
        break;
    case BS20_LAST_RISE: {
        const float t = fminf(1, d->scene_t);
        b->z = b->arena[1] + BS20_GRAVITY * t * (2 - .5f * t);
        if (t >= 1) {
            d->hidden = 1;
            bs20_mb1_step(d, BS20_LAST_CLEAR_WAIT);
        }
        break;
    }
    case BS20_LAST_EXIT_FADE:
        if (d->scene_t < 1) break;
        d->hidden = 1;
        bs20_mb1_step(d, BS20_LAST_EXIT_REVEAL);
        break;
    case BS20_LAST_EXIT_REVEAL: case BS20_LAST_CLEAR_WAIT:
        if (d->scene_t >= 1) boss->defeat_message = 3;
        break;
    }
}

/* Each frame of the finish: Battalion into its BossSpecialResorption at the defeat scene, SeqAct_BsDefeatMessage. */
static inline void arena_boss_finish_update(int stage, TutorialBoss *boss, BossBs05 *b, Enemies *enemies,
                                            StageDialogueRun *run) {
    if (stage == STAGE_OIL_PLATFORM && boss->step == BOSS_DEFEAT_OUT) {
        /* BS05_DEAD hands off to the kill room, but Pyrogen is still visible until the white peaks. */
        const float delta = fmaxf(0, boss->step_t - b->state_t);
        bs01_defeat_fall(b, delta);
        b->d1.anim_t += delta;
        b->state_t = boss->step_t;
    }
    if (!boss->defeat_scene) return;
    if (stage == STAGE_RAY && boss->step == BOSS_EPILOGUE) {
        stage_dialogue_trigger(run, 11);
        if (stage_dialogue_busy(run, 11)) boss->step_t = 0.0f;
        return;
    }
    if (boss->step == BOSS_DEFEAT && b->brandish && !b->d7.end_scene) {
        b->y = BS07_DEFEAT_Y;
        b->z = b->arena[1];
        b->facing = -1;
        b->brandish_weak = b->runaway = b->d7.special_setup = 0;
        b->d7.end_scene = 1;
        bs05_state(b, BS07_DEFEATED);
        boss->pos[1] = b->y;
        boss->pos[2] = b->z + 75;
    } else if (boss->step == BOSS_DEFEAT && b->d6.active && !b->d6.end_scene) {
        b->d6.end_scene = 1;
        b->d6.x = 0;
        b->d6.weak = 0;
        b->y = bs06_return_boss[0];
        b->z = bs06_return_boss[1];
        b->facing = -1;  /* BossSpecialResorption: SetFaceLR(false) */
        bs05_state(b, BS06_DEFEATED);
        boss->pos[1] = b->y;
        boss->pos[2] = b->z + 78;
    } else if (boss->step == BOSS_DEFEAT && b->seismic && !b->d4.end_scene) {
        b->d4.end_scene = 1;
        bs04_reset_parts(b);
        b->y = BS04_RETURN_BOSS_Y;
        b->z = BS04_RETURN_BOSS_Z - BS04_HEIGHT * 0.5f;
        b->vy = b->vz = 0;
        b->facing = -1;
        bs05_state(b, BS05_DEAD);
        boss->pos[1] = b->y;
        boss->pos[2] = BS04_RETURN_BOSS_Z;
    } else if (boss->step == BOSS_DEFEAT && b->ray && !b->bat.end_scene) {
        b->bat.end_scene = 1;
        b->y = 65732.969f;  /* Note_9 */
        b->z = b->arena[1];
        b->facing = -1;
        b->state_t = boss->step_t;
        b->d20.hidden = b->d20.howl = 0;
        bs20_mb1_step(&b->d20, BS20_LAST_COLLAPSED);
        bs20_anim(&b->d20, "Bs20_CollapseStay", 1);
        boss->pos[1] = b->y;
        boss->pos[2] = b->z + 60;  /* SpecialResorption at 'Center' */
    } else if (boss->step == BOSS_DEFEAT && !b->brandish && !b->d6.active && !b->seismic && !b->bat.end_scene) {
        const ArenaDefeatScene *scene = arena_defeat_scene(stage);
        if (scene) {  /* SubSeq_BossKilled: SeqAct_Teleport to BossKilledReturnTeleportBoss, facing Beck */
            b->bat.end_scene = 1;
            b->y = scene->boss_y;
            b->z = stage == STAGE_POWER_PLANT ? BS03_RETURN_Z : b->arena[1];
            b->vy = b->vz = 0;
            b->facing = -1;
            if (stage == STAGE_OIL_PLATFORM) b->d1.x = 0.0f;
            if (stage == STAGE_POWER_PLANT) b->d3.x = 0.0f;  /* the Note is on the plane */
            if (stage == STAGE_CAPITOL) b->d8.x = b->plane_x;
            bs05_state(b, BS05_DEAD);
        } else bs05_defeat_scene(b, enemies);
        boss->pos[1] = b->y;
        boss->pos[2] = b->z + (stage == STAGE_POWER_PLANT ? -10.0f : 120.0f);  /* fallback for 'Center' */
    }
    if (boss->step == BOSS_DEFEAT) {
        if (stage == STAGE_OIL_PLATFORM) bs01_defeat_pose(b, boss->step_t);
        if (stage == STAGE_POWER_PLANT || stage == STAGE_CAPITOL) b->state_t = boss->step_t - boss->defeat_delay;
    }
    if (boss->defeat_message == 1) {
        if (stage == STAGE_RAY) stage_dialogue_trigger(run, 10);
        else stage_dialogue_defeated(run);
        boss->defeat_message = 2;
    } else if (boss->defeat_message == 2) {
        if (stage == STAGE_RAY && boss->step == BOSS_DEFEAT) arena_ray_last_update(boss, b, run);
        else if (!stage_dialogue_defeated_busy(run)) boss->defeat_message = 3;
    }
}

/* The card camera of each stage's SubSeq_BossBattleStartScene: MN9SeqActCamInterpToCamActor to a CameraActor
   (EaseInOut over its BlendTime from the gameplay view), the Matinee's NewCameraGroup moving it
   IMF_RelativeToInitial between two auto-clamped keys (key0 .. .2 s: a smoothstep) and its FOVAngle track. */
typedef struct {
    float base[3], move[3];
    float from[2];       /* the CameraActor's own pitch / yaw (degrees) */
    float to[3];         /* pitch, yaw, UE roll at the last key (degrees) */
    float key0, blend;
} BossCardShot;

static inline const BossCardShot *arena_boss_card_shot(int stage) {
    static const BossCardShot oil = {{-2242.8701171875f, 79247.9453125f, 1089.48999f},  /* Map11_OIL12_13 CameraActor_0 */
                                     {1949.8470458984375f, 606.28125f, -324.9483642578125f}, {0, 0},
                                     {21.15966796875f, -15.9521484375f, 1.8017578125f}, .001725f, .2f};
    static const BossCardShot wwb = {{-2443, 55750, -2985},  /* Map05_WWB13 CameraActor_3 */
                                     {2168.09521484375f, 576.9609375f, -292.942138671875f}, {0, 0},
                                     {14.30419921875f, -15.05126953125f, 1.8017578125f}, .001725f, .2f};
    static const BossCardShot egp = {{-2169, 87802, 6155},  /* Map06_EGP13 CameraActor_3 */
                                     {1853.29638671875f, 499.0625f, -124.833984375f}, {0, 0},
                                     {10.43701171875f, .24169921875f, 1.8017578125f}, .001725f, .2f};
    static const BossCardShot mib = {{-2284, 96535, 261},  /* Map04_MiB15 CameraActor_0 */
                                     {1945, 444, -220}, {0, 0},
                                     {10.08544921875f, -11.35986328125f, 1.8017578125f}, .0017253757f, .2f};
    static const BossCardShot rt = {{-1751.9998779296875f, 3656, 68024},  /* Map09_RAT12 CameraActor_0 */
                                    {1471.7392578125f, 559.000732421875f, 593.609375f}, {0, 0},
                                    {-.46142578125f, -10.43701171875f, 1.5380859375f}, .001725f, .2f};
    static const BossCardShot hiw = {{-2723.110107f, 80271.90625f, 686.090027f},  /* Map13_HIW09 CameraActor_0 */
                                     {2502.580566f, 575.960938f, -500.815918f}, {0, 0},
                                     {3.2080078f, .7470703f, 1.7578125f}, .001725f, .2f};
    /* Map12_WH08 CameraActor_0 is turned (pitch 160, yaw 192): its relative move is given in world space here. */
    static const BossCardShot wh = {{-1157.1015625f, 84712.0859375f, 1881.0313720703125f},
                                    {814.83858f, 339.25134f, -107.29082f}, {.87890625f, 1.0546875f},
                                    {-1.231017f, -10.239755f, .854979f}, 0, 0};
    static const BossCardShot ray = {{-2885.00390625f, 65071.1484375f, 428.4474792480469f},  /* Map16 CameraActor_8 */
                                     {2647.24975586f, 515.49609375f, -497.37554932f}, {0, 0},
                                     {1.9775390625f, 18.30322265625f, 1.7578125f}, 0, .2f};
    static const BossCardShot mine = {{-2242.8701f, 43919.9453f, 929.49f},  /* Map07_Mine08 CameraActor_4 */
                                      {1843.8228759765625f, 656.7421875f, -317.96575927734375f}, {0, 0},
                                      {12.54638671875f, -11.0302734375f, 1.8017578125f}, 0, .2f};
    static const BossCardShot prison = {{-1334.741455078125f, 35785.625f, -3729.1171875f},  /* Map08_CallStage06b CameraActor_1 */
                                        {786.9354248046875f, -442.90234375f, -264.1015625f}, {0, 0},
                                        {8.67919921875f, 24.1259765625f, 1.8017578125f}, .001725f, 0};

    return stage == STAGE_OIL_PLATFORM ? &oil : stage == STAGE_WATER_WORKS ? &wwb : stage == STAGE_POWER_PLANT ? &egp
         : stage == STAGE_MILITARY_BASE ? &mib : stage == STAGE_RADIO_TOWER ? &rt : stage == STAGE_HIGHWAY ? &hiw
         : stage == STAGE_CAPITOL ? &wh : stage == STAGE_RAY ? &ray : stage == STAGE_XEL_MINE ? &mine
         : stage == STAGE_PRISON ? &prison : NULL;
}

/* Map07_Mine08 CamInterp_1: CameraActor_1 (FOV 45, BlendTime .5 EaseInOut) for the drill catch, back with MS0017. */
static inline float bs04_scene_camera(const BossBs05 *b, Camera *cam) {
    const float s = b->d4.scene_t;
    const float a = boss_ease((s - BS04_SCENE_CAMERA) / BS04_CAMERA_IN) *
                    (1 - boss_ease((s - BS04_SCENE_TURN) / BS04_CAMERA_OUT));
    if (a <= 0) return VIEW_SX;
    static const float at[3] = {-1986.8701f, 44767.9453f, 881.49f};
    for (int axis = 0; axis < 3; axis++) cam->pos[axis] += (at[axis] - cam->pos[axis]) * a;
    cam->yaw -= cam->yaw * a;
    cam->pitch -= cam->pitch * a;
    cam->roll -= cam->roll * a;
    return VIEW_SX + (1 / tanf(22.5f * .017453293f) - VIEW_SX) * a;
}

/* Map08_CallStage06b InterpData_8 on CameraActor_4 (IMF_RelativeToInitial) from BossNotifyState 1: keys 0 / .7
   (linear) / 1.18 (CurveAuto) / 1.45; position, Euler (roll, pitch, yaw degrees) and the last key's arrive tangents. */
static inline void bs11_drop_camera(float t, float pos[3], float euler[3]) {
    static const float p1[3] = {.004395f, 0, .005127f}, p2[3] = {52.956299f, -1.1484375f, .012451f};
    static const float m2[3] = {398.84055f, -8.192081f, .046663f};
    static const float e1[3] = {-.68115234f, 33.222656f, -.94482422f}, e2[3] = {-.68115234f, 10.898438f, -1.4721680f};
    if (t < .7f) {
        const float u = fmaxf(t, 0) / .7f;
        for (int k = 0; k < 3; k++) pos[k] = p1[k] * u, euler[k] = e1[k] * u;
        return;
    }
    if (t < 1.18f) {
        memcpy(pos, p1, sizeof(p1));
        memcpy(euler, e1, sizeof(e1));
        return;
    }
    const float span = 1.45f - 1.18f, s = fminf(1, (t - 1.18f) / span), s2 = s * s, s3 = s2 * s;
    const float h00 = 2 * s3 - 3 * s2 + 1, h01 = -2 * s3 + 3 * s2, h11 = s3 - s2;
    for (int k = 0; k < 3; k++) {
        pos[k] = h00 * p1[k] + h01 * p2[k] + h11 * span * m2[k];
        euler[k] = h00 * e1[k] + h01 * e2[k];
    }
}

/* Map08_CallStage06b's cameras (all rotation 0). Start scene: CamInterp_3 to CameraActor_0 (blend .2 EaseInOut) with
   InterpData_7 (1 s: the relative move, FOV 45 -> 65) while Call walks; after the teleport CamInterp_6 cuts to
   CameraActor_4 (FOV 65); K9's drop tilts it (InterpData_8), then CamInterp_0 cuts to CameraActor_1 (InterpData_11:
   FOV 65) until the card. At the white peak, Return To Normal restores the 47-degree side-scrolling camera and
   MN9CameraLimits_32's shaft bounds. End scene: CamInterp_3 to CameraActor_3 (FOVAngle 45),
   blend 1 s EaseInOut. Then the MN9CameraShake shakes (.5 s): StartCameraShake (wall) Y 5 @ 100, Z 1 @ 20;
   StartCameraShake2 (landing) Y 2 @ 20, Z 5 @ 100 (rad/s). Returns the view's sx. */
static inline float bs11_camera(const BossBs05 *b, Camera *cam) {
    const Bs11Data *d = &b->d11;
    static const float actor1[3] = {-1334.741f, 35785.625f, BS11_CAMERA_Z};
    static const float actor3[3] = {-2566.741f, 35433.625f, BS11_CAMERA_Z};
    static const float actor4[3] = {-1926.741f, 35433.625f, BS11_CAMERA_Z};
    if (!b->k9 || b->state == BS05_IDLE || (b->state == BS05_INTRO && d->scene == BS11_SCENE_WAIT)) return VIEW_SX;
    float at[3], euler[3] = {0, 0, 0}, a = 0, sx = VIEW_SX;
    memcpy(at, cam->pos, sizeof(at));
    if (b->state == BS05_INTRO && b->intro_t < bs05_card_white(b)) {
        float fov = 65;
        a = 1;
        memcpy(at, actor4, sizeof(at));
        if (!d->warped) {
            static const float base[3] = {-2198.485f, 35193.156f, 1036.102f}, move[3] = {266.794f, 237.082f, 93.430f};
            const float t = b->state_t - 1.0f;  /* from the end of Delay 1 */
            const float u = boss_smooth((t - .001725f) / (1 - .001725f));
            for (int axis = 0; axis < 3; axis++) at[axis] = base[axis] + move[axis] * u;
            fov = 45 + 20 * u;
            a = boss_ease(t / .2f);
        } else if (d->drop_t >= 0) {
            if (d->drop_t < BS11_DROP_CAMERA) {
                float offset[3];
                bs11_drop_camera(d->drop_t, offset, euler);
                for (int axis = 0; axis < 3; axis++) at[axis] += offset[axis];
            } else memcpy(at, actor1, sizeof(at));
        }
        sx += (1 / tanf(fov * .017453293f * .5f) - VIEW_SX) * a;
    } else if (d->scene == BS11_SCENE_END && (b->state == BS05_DYING || b->state == BS05_DEAD)) {
        a = boss_ease(d->death_t - BS11_END_CAMERA);
        memcpy(at, actor3, sizeof(at));
        sx = 1 / tanf((47 - 2 * a) * .017453293f * .5f);
    }
    const float radians = .017453293f;
    for (int axis = 0; axis < 3; axis++) cam->pos[axis] += (at[axis] - cam->pos[axis]) * a;
    cam->yaw += (euler[2] * radians - cam->yaw) * a;
    cam->pitch += (euler[1] * radians - cam->pitch) * a;
    cam->roll += (-euler[0] * radians - cam->roll) * a;  /* UE3 positive roll tips the right axis down */
    if (d->shake > 0.0f) {
        const float fade = fminf(1.0f, d->shake * 2.0f);
        const int wall = d->shake_kind == 1;
        cam->pos[1] += fade * (wall ? 5.0f * sinf(b->t * 100.0f) : 2.0f * sinf(b->t * 20.0f));
        cam->pos[2] += fade * (wall ? 1.0f * sinf(b->t * 20.0f) : 5.0f * sinf(b->t * 100.0f));
    }
    return sx;
}

/* Map06_EGP13 SubSeq_BossBattleStartScene: after Delay_6 (with the walk and MS0007) CamInterp_3 blends to CameraActor_1
   (FOV 45, rotation 0; BlendTime .3 EaseInOut) while Interp_2 (InterpData_0, 3.524 s, CurveAutoClamped keys with zero
   tangents, IMF_RelativeToInitial) lowers it; Interp_2's Completed returns the view (ReturnBlendTime 1 s, the class
   default). Returns the view's sx. */
static inline float bs03_intro_camera(const BossBs05 *b, Camera *cam) {
    static const float actor[3] = {-420.0f, 87818.0f, 6302.0f}, move[3] = {0.0f, -0.023f, -226.627f};
    const float length = 3.524f, s = b->state_t - BS03_WALK_DELAY;
    if (s <= 0 || s >= length + 1) return VIEW_SX;
    const float a = s < length ? boss_ease(s / .3f) : 1 - boss_ease(s - length), u = boss_smooth(s / length);
    for (int axis = 0; axis < 3; axis++) cam->pos[axis] += (actor[axis] + move[axis] * u - cam->pos[axis]) * a;
    cam->yaw -= cam->yaw * a;
    cam->pitch -= cam->pitch * a;
    cam->roll -= cam->roll * a;
    return VIEW_SX + (1 / tanf(22.5f * .017453293f) - VIEW_SX) * a;
}

static inline void bs08_intro_camera_capture(BossBs05 *b, const Camera *cam) {
    Bs08Data *d = &b->d8;
    if (b->state != BS05_INTRO || d->intro_step != BS08_INTRO_SHOT || d->intro_camera_locked) return;
    memcpy(d->intro_camera_from, cam->pos, sizeof(cam->pos));
    d->intro_camera_from[3] = cam->yaw;
    d->intro_camera_from[4] = cam->pitch;
    d->intro_camera_from[5] = cam->roll;
    d->intro_camera_locked = 1;
}

/* Map12_WH08 CamInterp_44 uses EaseIn (BlendExp 2, bLockOutgoing), with InterpData_14 on CameraActor_6.
   RelativeToInitial subtracts the first movement key; both keys have zero tangents. Hold until the card cut. */
static inline float bs08_intro_camera(const BossBs05 *b, Camera *cam) {
    const Bs08Data *d = &b->d8;
    static const float pos[3] = {-1556.980957f, 84679.0234375f, 1894.1663818f};
    static const float move[3] = {400.0028076f, 31.7421875f, -16.0019531f};
    const float s = d->intro_step == BS08_INTRO_SHOT ? fminf(1, d->intro_beat / BS08_CAMERA_MOVE) : 1;
    const float blend = s * s, key = boss_smooth(s);
    if (d->intro_camera_locked && blend < 1) {
        memcpy(cam->pos, d->intro_camera_from, sizeof(cam->pos));
        cam->yaw = d->intro_camera_from[3];
        cam->pitch = d->intro_camera_from[4];
        cam->roll = d->intro_camera_from[5];
    }
    for (int i = 0; i < 3; i++) cam->pos[i] += (pos[i] + move[i] * key - cam->pos[i]) * blend;
    cam->yaw *= 1 - blend;
    cam->pitch *= 1 - blend;
    cam->roll *= 1 - blend;
    const float fov = 47 + ((45 + 10 * key) - 47) * blend;
    return 1 / tanf(fov * (.017453293f * .5f));
}

static inline void arena_boss_mb1_camera_capture(BossBs05 *b, const Camera *cam) {
    Bs20Data *d = &b->d20;
    if (b->state != BS05_INTRO || d->scene != BS20_SCENE_MB_INTRO ||
        d->scene_step != BS20_MB1_CAM_IN || d->mb1_camera_locked) return;
    memcpy(d->mb1_camera_from, cam->pos, sizeof(cam->pos));
    d->mb1_camera_from[3] = cam->yaw;
    d->mb1_camera_from[4] = cam->pitch;
    d->mb1_camera_from[5] = cam->roll;
    d->mb1_camera_locked = 1;
}

static inline float arena_boss_mb1_shot(Camera *cam, const float at[3], float weight) {
    for (int axis = 0; axis < 3; axis++) cam->pos[axis] += (at[axis] - cam->pos[axis]) * weight;
    cam->yaw *= 1 - weight;
    cam->pitch *= 1 - weight;
    cam->roll *= 1 - weight;
    return 1 / tanf((47 - 2 * weight) * (.017453293f * .5f));
}

/* Overrides the gameplay camera while a scripted shot is active; returns the view's sx. */
/* Map15_COLO12: CameraActor_7 (rush), CameraActor_8 (back-jump and pose), CameraActor_3 (Zoom). */
static inline float trinity_intro_camera(const BossBs05 *b, Camera *cam) {
    const Bs13Data *d = &b->d13;
    if (b->state != BS05_INTRO || d->intro_step == BS13_INTRO_RISE || d->intro_return || b->d7.card_skipped)
        return VIEW_SX;
    const float rad = .01745329252f;
    cam->roll = cam->pitch = 0;
    float fov;
    if (d->intro_step == BS13_INTRO_BITE && d->intro_clock < BS13_BITE_JUMP) {
        const float u = boss_smooth((d->intro_clock - .197143f) / (.600f - .197143f));
        cam->pos[0] = -2439 + 496.54f * u;
        cam->pos[1] = 53013;
        cam->pos[2] = -918;
        cam->yaw = 0;
        fov = 45;
    } else if (d->intro_step != BS13_INTRO_CARD) {
        const float pos[] = {-617.1287f, 51979.2148f, -1024};
        memcpy(cam->pos, pos, sizeof(pos));
        cam->yaw = 39.375f * rad;
        fov = 70;
    } else {
        /* InterpData_3 starts on notify 5. The tracks settle before the board opens at BOSS_CARD_ZOOM. */
        const float t = b->intro_t - b->card_t, u = boss_smooth(t / .19f);
        cam->pos[0] = -368.8667f + 198.5213f * u;
        cam->pos[1] = 52115.1797f + 99.0334f * u;
        cam->pos[2] = -1024 + 17.8408f * u;
        cam->pitch = 8.085938f * u * rad;
        cam->yaw = (39.375f + (61.699219f - 39.375f) * u) * rad;
        fov = t < .19f ? 45 + 22 * u : 67 - 2 * boss_smooth((t - .19f) / .01f);
    }
    return 1 / tanf(.5f * fov * rad);
}

static inline float arena_boss_card_camera(int stage, const BossBs05 *b, Camera *cam) {
    if (stage == STAGE_COLOSSEUM) {
        if (b->d13.phase == BS13_PHASE_FINAL && b->d13.final_reveal && b->state == BS05_DYING)
            return colo_cleanup_camera(b->d13.phase_t, cam);
        return trinity_intro_camera(b, cam);
    }
    if (stage == STAGE_RAY && bs20_last_intro(b)) {
        const Bs20Data *d = &b->d20;
        if (d->scene_step <= BS20_LAST_PC_HIT) {
            const int close = d->scene_step == BS20_LAST_PC_HIT && d->scene_t >= .5f;
            const float t = d->scene_step == BS20_LAST_MONITOR ? boss_smooth((d->scene_t - 1) / 6) : 0;
            cam->pos[0] = close ? 366.996f : -141.004f;
            cam->pos[1] = close ? 65743.148f : 65403.148f - .015625f * t;
            cam->pos[2] = close ? 156.447f : 124.447f - 128 * t;
            cam->yaw = cam->pitch = cam->roll = 0;
            return 2.41421356f;
        }
    }
    if (stage == STAGE_RAY && b->state == BS05_INTRO && b->d20.encounter == 1 &&
        b->d20.scene == BS20_SCENE_MB_INTRO && b->d20.scene_step >= BS20_MB1_CAM_IN) {
        static const float camera_1[3] = {-1173.004f, 4527.157f, -3.5525f};  /* CameraActor_7, InterpData_0 */
        const Bs20Data *d = &b->d20;
        const float u = boss_ease(d->scene_t / BS20_MB1_CAMERA_BLEND);
        if (d->scene_step == BS20_MB1_CAM_IN && d->mb1_camera_locked) {
            memcpy(cam->pos, d->mb1_camera_from, sizeof(cam->pos));
            cam->yaw = d->mb1_camera_from[3];
            cam->pitch = d->mb1_camera_from[4];
            cam->roll = d->mb1_camera_from[5];
        }
        return arena_boss_mb1_shot(cam, camera_1,
            d->scene_step == BS20_MB1_CAM_IN ? u : d->scene_step == BS20_MB1_CAM_OUT ? 1 - u : 1);
    }
    if (stage == STAGE_RAY && bs20_mb1_outro(b)) {
        const int step = b->d20.scene_step;
        if ((step == BS20_MB1_VANISH && b->d20.scene_t >= .5f) ||
            (step >= BS20_MB1_LASER_HERALD && step <= BS20_MB1_WHITE_OUT)) {
            /* Camera_Laser (CameraActor_6), Sequence_13.InterpData_6 fixes FOV to 45. */
            cam->pos[0] = 170.996f;
            cam->pos[1] = 4111.157f;
            cam->pos[2] = 236.447f;
            cam->yaw = 5461.0f * (6.2831853f / 65536.0f);
            cam->pitch = 2730.0f * (6.2831853f / 65536.0f);
            cam->roll = 0;
            return 2.41421356f;
        }
        if (step == BS20_MB1_REVEAL || step == BS20_MB1_JUMP || step == BS20_MB1_EXIT_CAMERA) {
            static const float camera_2[3] = {-917.004f, 4351.157f, 140.447f};
            const float weight = step == BS20_MB1_EXIT_CAMERA ? 1 - boss_ease(b->d20.scene_t / BS20_MB1_CAMERA_BLEND) : 1;
            return arena_boss_mb1_shot(cam, camera_2, weight);
        }
        return VIEW_SX;
    }
    if (stage == STAGE_CAPITOL && b->state == BS05_INTRO && !b->ray_player &&
        b->d8.intro_step != BS08_INTRO_APPROACH && b->intro_t < b->card_t) return bs08_intro_camera(b, cam);
    if (stage == STAGE_XEL_MINE && b->state == BS05_INTRO && b->intro_t < 0) return bs04_scene_camera(b, cam);
    if (stage == STAGE_POWER_PLANT && b->state == BS05_INTRO && b->intro_t < b->card_t) return bs03_intro_camera(b, cam);

    if (stage == STAGE_PRISON && (b->d7.card_skipped || (!bs05_showing_encounter(b) &&
        !(b->state == BS05_INTRO && b->intro_t >= b->card_t && b->intro_t < bs05_card_white(b)))))
        return bs11_camera(b, cam);
    const BossCardShot *s = arena_boss_card_shot(stage);
    if (!s || b->state != BS05_INTRO || b->d7.card_skipped || b->intro_t < b->card_t || b->intro_t >= bs05_card_white(b)) {
        /* MN9CameraBattleBs06.SetBoss forces 45°, but does not affect the scripted intro shots. */
        if (stage == STAGE_RADIO_TOWER && bs05_active(b) && !bs06_intro_scene(b)) return 2.41421356f;
        return VIEW_SX;
    }
    const float t = b->intro_t - b->card_t;
    const float u = boss_smooth((t - s->key0) / (.2f - s->key0));
    const float a = s->blend > 0 ? boss_ease(t / s->blend) : 1, radians = .017453293f;
    for (int axis = 0; axis < 3; axis++) cam->pos[axis] += (s->base[axis] + s->move[axis] * u - cam->pos[axis]) * a;
    cam->pitch += ((s->from[0] + (s->to[0] - s->from[0]) * u) * radians - cam->pitch) * a;
    cam->yaw += ((s->from[1] + (s->to[1] - s->from[1]) * u) * radians - cam->yaw) * a;
    /* UE3 positive roll tips the camera's right axis down; the port's tips it up. */
    cam->roll += (-s->to[2] * radians * u - cam->roll) * a;
    const float fov = t < .19f ? 45 + 22 * boss_smooth(t / .19f) : 67 - 2 * boss_smooth((t - .19f) / .01f);
    return VIEW_SX + (1 / tanf(fov * radians * .5f) - VIEW_SX) * a;
}

/* NotifyStartFade to white after the card's Delay 5, the camera cut under it, and the fade back. */
static inline float arena_boss_white(const BossBs05 *b) {
    if (bs20_mb1_outro(b)) return bs20_mb1_fade(b, 1);
    if (bs20_mb2_outro(b)) return bs20_mb2_outro_fade(b, 1);
    if (b->ray && b->d20.encounter == 2 && b->d20.scene == BS20_SCENE_MB_INTRO) return bs20_mb2_intro_white(b);
    if (b->trinity && b->d13.phase == BS13_PHASE_FINAL && !b->d13.final_reveal) {
        return fmaxf(0, 1 - b->d13.phase_t / BS13_FINAL_WHITE);
    }
    if (b->trinity && b->state == BS05_INTRO && b->intro_t >= 0) {
        const float t = b->intro_t - bs05_card_white(b);
        return fmaxf(0, t < 0 ? 1 + t : t <= .5f ? 1 : 1.5f - t);
    }
    if (b->k9 && b->d11.scene == BS11_SCENE_END && (b->state == BS05_DYING || b->state == BS05_DEAD)) {
        /* SubSeq_Fade: white over 2 s from 5, held .5 + .5, back over 2 s from 8 */
        const float t = b->d11.death_t;
        return t < BS11_END_WHITE ? 0 : t < BS11_END_GONE ? (t - BS11_END_WHITE) / 2
             : t < BS11_END_BACK ? 1 : fmaxf(0, 1 - (t - BS11_END_BACK) / 2);
    }
    const float white = bs05_card_white(b), fade = bs05_card_fade(b);
    if (b->state != BS05_INTRO || b->intro_t < white - fade) return 0;
    return fmaxf(0, 1 - fabsf(b->intro_t - white) / fade);
}

/* K9's start scene: NotifyStartFade 1.5 s to black after the walk, the teleports under it, Delay 1, fade in 1.5 s. */
static inline float arena_boss_black(const BossBs05 *b) {
    if (bs20_mb1_outro(b)) return bs20_mb1_fade(b, 0);
    if (bs20_mb2_outro(b)) return bs20_mb2_outro_fade(b, 0);
    if (bs20_last_intro(b) && b->d20.scene_step <= BS20_LAST_REVEAL)
        return fminf(1, fmaxf(0, 2 - b->d20.scene_t));
    if (b->ray && b->state == BS05_DEAD) return arena_ray_last_black(b);
    if (!b->k9 || b->state != BS05_INTRO || b->intro_t >= 0) return 0;
    const Bs11Data *d = &b->d11;
    if (d->scene == BS11_SCENE_BLACK) return fminf(1, d->scene_t / 1.5f);
    if (d->scene == BS11_SCENE_SHAFT) return d->scene_t < 1 ? 1 : fmaxf(0, 1 - (d->scene_t - 1) / 1.5f);
    return 0;
}

static inline int highway_boss_skip(BossBs05 *b, StageDialogueRun *dialogue, AudioMixer *mixer) {
    if (b->state != BS05_INTRO || b->d7.card_skipped || b->intro_t >= 6.194338f) return 0;
    stage_dialogue_skip(dialogue, mixer, 1);
    for (int i = 0; dialogue->data && i < dialogue->data->message_count; i++) {
        const int id = dialogue->data->messages[i].id;
        if (id >= 11 && id <= 13) {
            dialogue->done[i] = 1;
            dialogue->wait[i] = -1;
        }
    }
    b->d7.card_skipped = 1;
    b->card_frame = -3;
    if (mixer) audio_stop_cue(mixer, audio_find_cue(mixer->bank, "boss_encounter"));
    b->d7.appearing = 5;
    b->d7.appearance_message = b->d7.appearance_cut = 0;
    b->hold = 0;
    b->intro_t = 6.194338f;
    return 1;
}

/* Map09_RAT12 SubSeq_BossBattleStartScene: BossStart spawns Aviator and opens TVEff; at TVEffWait MS0013 (its end
   starts BossAppearing), MS0014 when BossNotifyState reaches 2 (EndAppearing), MS0015 after it; its end sets
   BossNotifyState 4 with the card camera. Its messages replay with every boss start. */
static inline void radio_boss_intro_begin(BossBs05 *b, StageDialogueRun *dialogue) {
    bs06_intro_begin(b);
    for (int i = 0; dialogue->data && i < dialogue->data->message_count; i++) {
        const int id = dialogue->data->messages[i].id;
        if (id >= 13 && id <= 16) dialogue->done[i] = 0, dialogue->wait[i] = -1;
    }
}

static inline void radio_boss_intro_dialogue(BossBs05 *b, StageDialogueRun *dialogue) {
    Bs06Data *data = &b->d6;
    if (!bs06_intro_scene(b)) return;
    if (data->intro_events & 1) {
        stage_dialogue_trigger(dialogue, 13);
        if (!stage_dialogue_busy(dialogue, 13)) bs06_intro_appear(b);
    }
    if (data->intro_events & 2) {
        stage_dialogue_trigger(dialogue, 14);
        if (!stage_dialogue_busy(dialogue, 14)) data->intro_ms15 = 1;
    }
    data->intro_events = 0;
    if (dialogue->ended_id == 13) bs06_intro_appear(b);
    const int last = dialogue->data && dialogue_index(dialogue->data, 15) >= 0 ? 15 : 14;
    if (dialogue->ended_id == last) data->intro_ms15 = 1;
}

/* MN9SeqEventKismetSkip (enabled from TVEffWait until the white fade): HasSkipped closes TVEff and the messages,
   the scene goes on with the white fade. */
static inline int radio_boss_skip(BossBs05 *b, StageDialogueRun *dialogue, AudioMixer *mixer) {
    if (b->state != BS05_INTRO || !b->d6.intro_phase || b->d7.card_skipped || b->d6.tv_t < BS06_TV_WAIT) return 0;
    const float white = bs05_card_start(b) + BOSS_CARD_HOLD;
    if (!bs06_intro_scene(b) && b->intro_t >= white) return 0;
    stage_dialogue_skip(dialogue, mixer, 1);
    for (int i = 0; dialogue->data && i < dialogue->data->message_count; i++) {
        const int id = dialogue->data->messages[i].id;
        if (id >= 13 && id <= 16) dialogue->done[i] = 1, dialogue->wait[i] = -1;
    }
    if (bs06_intro_scene(b)) {
        b->d6.tv_on = 0;
        b->d6.intro_phase = BS06_INTRO_WAIT;
        b->d6.intro_ms15 = 1;
        bs06_intro_step(b, NULL, 0);
    }
    b->d7.card_skipped = 1;
    b->card_frame = -3;
    if (mixer) audio_stop_cue(mixer, audio_find_cue(mixer->bank, "boss_encounter"));
    b->hold = 0;
    b->intro_t = white;
    return 1;
}

/* Seismic's timers and EndMessage gates share the scene clock. Override the exported dialogue's generic
   delays and follow-ups at runtime so older Mine exports follow the same sequence. */
static inline void bs04_intro_dialogue_begin(StageDialogueRun *run, AudioMixer *mixer) {
    stage_dialogue_boss(run);
    for (int id = 17; id <= 21; id++) {
        stage_dialogue_rearm(run, mixer, id);
        stage_dialogue_manual(run, id);
    }
}

static inline void arena_boss_intro_message_now(StageDialogueRun *run, int id) {
    const int i = run->data ? dialogue_index(run->data, id) : -1;
    if (i < 0) return;
    stage_dialogue_open_id(run, id);
    if (run->wait[i] >= 0) run->wait[i] = 0;
}

/* Map12_WH08: Delay_50 opens MS0013; its EndMessage starts the recliner exit and MS0014.
   MS0014 EndMessage starts BattlePose. Override the exported dialogue's generic boss delay. */
static inline void bs08_intro_dialogue_begin(StageDialogueRun *run, AudioMixer *mixer) {
    stage_dialogue_boss(run);
    for (int id = 13; id <= 15; id++) {
        stage_dialogue_rearm(run, mixer, id);
        stage_dialogue_manual(run, id);
    }
}

static inline void bs08_intro_dialogue(BossBs05 *b, StageDialogueRun *run) {
    if (b->state != BS05_INTRO || b->hold) return;
    Bs08Data *d = &b->d8;
    if (d->intro_step == BS08_INTRO_SHOT && d->intro_beat >= BS08_INTRO_MESSAGE) {
        d->intro_step = BS08_INTRO_TALK13;
        d->intro_beat = 0;
        arena_boss_intro_message_now(run, 13);
    } else if (d->intro_step == BS08_INTRO_TALK13 && !stage_dialogue_busy(run, 13)) {
        d->intro_step = BS08_INTRO_TALK14;
        d->intro_beat = 0;
        arena_boss_intro_message_now(run, 14);
    } else if (d->intro_step == BS08_INTRO_TALK14 && !stage_dialogue_busy(run, 14)) {
        bs08_intro_battle_pose(b);
    }
}

/* Map12_WH08 opens MS0016 for Beck when Countershade's absorption recovery sets ExModeFlag. */
static inline void bs08_ex_dialogue(const BossBs05 *boss, StageDialogueRun *run, const Player *player, int story) {
    if (story && boss->ex_mode && bs05_active(boss) && player->character == PLAYER_BECK && player->dead_time <= 0)
        stage_dialogue_combat(run);
}

static inline void bs04_intro_dialogue(BossBs05 *b, StageDialogueRun *run) {
    if (b->state != BS05_INTRO || b->intro_t >= 0) return;
    Bs04Data *d = &b->d4;
    switch (d->scene_talk) {
    case BS04_TALK_NONE:
        if (d->scene_t >= BS04_SCENE_TURN) d->scene_talk = BS04_TALK_17, arena_boss_intro_message_now(run, 17);
        break;
    case BS04_TALK_17:
        if (!stage_dialogue_busy(run, 17)) d->scene_talk = BS04_TALK_18, arena_boss_intro_message_now(run, 18);
        break;
    case BS04_TALK_18:
        if (!stage_dialogue_busy(run, 18)) {
            d->beat_t = 0;
            d->scene_talk = BS04_TALK_19;
            arena_boss_intro_message_now(run, 19);
        }
        break;
    case BS04_TALK_19:
        if (d->beat_t >= BS04_BEAT_MS20 && !stage_dialogue_busy(run, 19))
            d->scene_talk = BS04_TALK_20, arena_boss_intro_message_now(run, 20);
        break;
    case BS04_TALK_20:
        if (!stage_dialogue_busy(run, 20)) d->scene_talk = BS04_TALK_READY;
        break;
    }
}

/* KismetSkip (also used by the Ray and non-story branches): SetBossReady under white. */
static inline void bs04_intro_cut(BossBs05 *b, Player *p, StageDialogueRun *run, AudioMixer *mixer) {
    for (int id = 17; id <= 21; id++) stage_dialogue_close(run, mixer, id);
    if (mixer) audio_stop_cue(mixer, audio_find_cue(mixer->bank, "boss_encounter"));
    b->d7.card_skipped = 1;
    b->card_frame = -3;
    b->hold = 0;
    b->intro_t = bs05_card_white(b);
    b->y = BS04_SPAWN_Y;
    b->z = b->arena[1];
    b->vy = b->vz = 0;
    b->facing = -1;
    bs04_place_beck(b, p);
    bs04_close_entrance(b);
}

static inline int bs04_intro_skip(BossBs05 *b, Player *p, StageDialogueRun *run, AudioMixer *mixer) {
    if (b->state != BS05_INTRO || b->d7.card_skipped || b->d4.scene_t < BS04_SCENE_BECK ||
        b->intro_t >= bs05_card_white(b) - bs05_card_fade(b)) return 0;
    bs04_intro_cut(b, p, run, mixer);
    return 1;
}

/* The message SubSeq_BossBattleStartScene opens with the card (ShowBossBackground), -1 = none. */
static inline int arena_boss_card_message(int stage) {
    switch (stage) {
    case STAGE_OIL_PLATFORM: return 20;
    case STAGE_WATER_WORKS: return 12;
    case STAGE_POWER_PLANT: return 9;
    case STAGE_XEL_MINE: return 21;
    case STAGE_MILITARY_BASE: return 10;
    case STAGE_RADIO_TOWER: return 16;
    case STAGE_CAPITOL: return 15;
    case STAGE_COLOSSEUM: return 13;
    case STAGE_RAY: return 7;
    default: return -1;
    }
}

/* The card's sounds: MN9_BossApp_ZoomIn_Cue with the camera, bgm_boss_appear and the BossEncounter movie's
   PlaySE events while it shows, BGM_BOSS once the intro ends (Ray's music follows its scenes: bs20_music). */
static inline void arena_boss_card(int stage, BossBs05 *b, TutorialBoss *fx, AudioMixer *mixer, const StartEffect *movie,
                                   StageDialogueRun *dialogue) {
    const int music = stage != STAGE_RAY && !b->ray_player;

    if (b->state != BS05_INTRO) {
        if (b->card_frame != -1) {
            boss_stop(fx, mixer, BOSS_CUE_ENCOUNTER);
            if (music && b->state != BS05_IDLE) boss_music(fx, mixer, "boss");
            b->card_frame = -1;
        }
        return;
    }
    if (b->ray_player) {  /* the Ray branch: no card or its sounds, straight into the white fade */
        if (b->intro_t >= b->card_t && b->intro_t < bs05_card_white(b) && !(b->pyro && b->d1.intro_scene))
            b->intro_t = bs05_card_white(b);
        return;
    }
    const float t = b->intro_t;
    if (b->d7.card_skipped) return;
    if (b->brandish && b->d7.appearing >= 5 && t >= 0 && !b->d7.card_twirl) {
        if (mixer && mixer->cue_bank) audio_play_bank_cue(mixer, audio_find_cue(mixer->cue_bank, "bs07_twirl"), 1);
        b->d7.card_twirl = 1;
    }
    if (t >= b->card_t && b->card_frame == -1) {
        boss_play(fx, mixer, BOSS_CUE_ZOOM);
        b->card_frame = -2;
    }
    if (!bs05_showing_encounter(b)) {
        if (t >= bs05_card_white(b) && b->card_frame >= 0) {
            boss_stop(fx, mixer, BOSS_CUE_ENCOUNTER);
            b->card_frame = -3;
        }
        return;
    }
    if (b->card_frame < 0) {
        if (music) boss_music(fx, mixer, "boss_appear");
        /* the card's message opens with ShowBossBackground, again after every retry */
        const int id = b->brandish ? 13 : arena_boss_card_message(stage);
        const int index = id >= 0 && dialogue && dialogue->data ? dialogue_index(dialogue->data, id) : -1;
        if (index >= 0) {
            dialogue->done[index] = 0;
            stage_dialogue_trigger(dialogue, id);
        }
    }
    const int frame = (int)((t - bs05_card_start(b)) * (movie && movie->fps > 0 ? movie->fps : 60));
    if (movie) for (int f = b->card_frame < 0 ? 0 : b->card_frame + 1;
                   f <= frame && f < (int)movie->frame_count; f++) {
        const unsigned events = movie->frames[f].events;
        for (int k = 0; k < 4; k++) if (events & (1u << k)) boss_play(fx, mixer, BOSS_CUE_ENCOUNTER + k);
    }
    b->card_frame = frame;
}

static inline void bs01_camera_limits(const BossBs05 *b, const Player *p, Camera *cam) {
    cam->held_zones = cam->removed_zones = 0;
    if (!b->d1.intro_scene || b->state == BS05_IDLE) return;
    /* Persistent MN9CameraLimits_20 (upper deck) and _10 (chimney). Hold the deck framing until
       Beck goes over the lip; Bs01BattleCameraSet destroys both as the card returns to gameplay. */
    const int on_deck = b->state == BS05_INTRO && b->d1.intro_scene <= BS01_INTRO_WALK &&
                           p->y <= BS01_DECK_LIP && p->z > 1600.0f;
    const int battle = b->intro_t >= bs05_card_white(b) || b->state != BS05_INTRO;
    for (unsigned i = 0; i < cam->zone_count && i < 64; i++) {
        const float *box = cam->zones[i].box;
        const int deck = fabsf(box[0] - 75520.0f) < 1 && fabsf(box[2] - 78208.0f) < 1;
        const int room = fabsf(box[0] - 78208.0f) < 1 && fabsf(box[2] - 80256.0f) < 1;
        if (deck && on_deck) cam->held_zones |= 1ull << i;
        if (battle && (deck || room)) cam->removed_zones |= 1ull << i;
    }
}

/* The arena bosses' overrides for the gameplay camera. */
static inline void arena_boss_camera(int stage, BossBs05 *b, float dt, Camera *cam) {
    if (stage == STAGE_RADIO_TOWER && bs05_active(b)) {
        if (bs06_intro_scene(b)) {
            bs06_intro_camera(b, cam);
            memcpy(b->d6.camera, cam->pos, sizeof(b->d6.camera));
            b->d6.camera_active = 1;
            return;
        }
        float goal[3];
        bs06_camera_goal(b, goal);
        if (!b->d6.camera_active) {
            memcpy(b->d6.camera, cam->pos, sizeof(b->d6.camera));
            b->d6.camera_active = 1;
        }
        for (unsigned axis = 0; axis < 3; axis++) {
            const float distance = goal[axis] - b->d6.camera[axis];
            const float limit = axis ? 99 : 63, rate = axis ? 3 : 5;
            const float delta = distance * fminf(1, fmaxf(0, dt) * rate);
            b->d6.camera[axis] += fminf(limit, fmaxf(-limit, delta));
        }
        memcpy(cam->pos, b->d6.camera, sizeof(cam->pos));
        /* UpdateCameraRotation: mode 0 FInterpTo 0, mode 1 to 5 (rate 5), mode 2 keeps the angle */
        const int mode = b->state == BS06_KAMIKAZE_HERALD || b->state == BS06_KAMIKAZE_TACKLE ||
                                 b->state == BS06_KAMIKAZE_RISE ? 2
                         : b->state >= BS06_SWEEP_STAY && b->state <= BS06_SWEEP_TRACK ? 1 : 0;
        if (mode != 2) {
            const float target = mode ? 5.0f : 0.0f;
            b->d6.camera_pitch += (target - b->d6.camera_pitch) * fminf(1, fmaxf(0, dt) * 5);
            b->d6.camera_pitch = mode ? fminf(b->d6.camera_pitch, 5.0f) : fmaxf(b->d6.camera_pitch, 0.0f);
        }
        cam->yaw = cam->roll = 0;
        cam->pitch = -b->d6.camera_pitch * 0.017453293f;
        return;
    }
    if (stage == STAGE_OIL_PLATFORM && b->state != BS05_IDLE) {
        /* Bs01BattleCameraSet: CameraActor_0 over the whole chimney; StartCameraShake (LocOscillation Y/Z, 100 Hz) */
        const float amplitude = b->d1.shake > 0.0f ? (b->d1.shake > 0.6f ? 100.0f : 50.0f) * fminf(1.0f, b->d1.shake * 3.0f) : 0.0f;
        if (!b->d1.intro_scene || b->state != BS05_INTRO || b->intro_t >= bs05_card_white(b)) {
            cam->pos[0] = -2242.87f;
            cam->pos[1] = 79247.95f;
            cam->pos[2] = 1089.49f;
            cam->yaw = cam->pitch = 0.0f;
        }
        /* Until the card camera blends in, keep the stage camera following Beck. */
        cam->pos[1] += amplitude * sinf(b->t * 628.3f);
        cam->pos[2] += amplitude * cosf(b->t * 628.3f * 1.1f);
        return;
    }
    if (stage == STAGE_WATER_WORKS && b->d2.hammer_shake > 0) {
        /* MN9CameraShake.SetCameraShakeVerticalBig */
        const float fade = fminf(1, b->d2.hammer_shake * 4);
        cam->pos[1] += fade * sinf(b->t * 20);
        cam->pos[2] += 50 * fade * sinf(b->t * 100);
        return;
    }
    if (stage == STAGE_XEL_MINE && b->d4.shake > 0.0f) {
        /* MN9CameraShake SetCameraShakeVerticalBig / Small */
        const float amplitude = (b->d4.shake > 0.25f ? 40.0f : 15.0f) * fminf(1.0f, b->d4.shake * 4.0f);
        cam->pos[2] += amplitude * sinf(b->t * 157.0f);
        return;
    }
    if (stage != STAGE_MILITARY_BASE) return;
    const float cy = cosf(cam->yaw), sy = sinf(cam->yaw), cp = cosf(cam->pitch), sp = sinf(cam->pitch);
    float pos[3], at[3];
    memcpy(pos, cam->pos, sizeof(pos));
    const float forward[3] = {cp * cy, cp * sy, sp};
    for (int k = 0; k < 3; k++) at[k] = pos[k] + 1000.0f * forward[k];
    if (!bs05_camera(b, dt, pos, at)) return;
    memcpy(cam->pos, pos, sizeof(pos));
    const float d[3] = {at[0] - pos[0], at[1] - pos[1], at[2] - pos[2]};
    cam->yaw = atan2f(d[1], d[0]);
    cam->pitch = atan2f(d[2], sqrtf(d[0] * d[0] + d[1] * d[1]));
}

/* Ray's campaign uses the shared kill room without changing who gets StartCleanup. */
static inline void trinity_seed_routes(BossBs05 *b, int character, int non_campaign, int synthetic) {
    b->d13.cleanup_beck = colo_cleanup_route(character, synthetic);
    b->d13.finish_ray = character == PLAYER_RAY && !non_campaign && !synthetic;
}

static inline void trinity_start_seed_finish(TutorialBoss *boss, const BossBs05 *b, AudioMixer *mixer, Player *p) {
    boss->ray = p->character == PLAYER_RAY;
    p->demo = 1;
    boss->finish_cut = 1;
    tutorial_boss_start_finish(boss, mixer, p, b->d13.trinity_origin, NULL, NULL);
    boss->finish_return_to_stage = 1;
    boss->finish_ray_last_stage = boss->ray;
}

/* BossKillRoom returns Beck to Note_13 / Note_16 before StartCleanup, not after Results. */
static inline void trinity_return_beck(const BossBs05 *b, Player *p) {
    p->demo = 1;
    bs11_warp(p, BS13_BECK_RETURN_Y, bs13_floor_at(&b->d13, BS13_BECK_RETURN_Y), 1);
}

/* BossKilledFinished returns to the map, but only Beck starts the reveal. */
static inline void trinity_return_seed_finish(BossBs05 *b, Player *p) {
    if (b->d13.phase != BS13_PHASE_SEED_FINISH) return;
    bs13_resume_final(b);
    if (b->d13.final_reveal) {
        trinity_return_beck(b, p);
    } else {
        /* Finish immediately without replaying the short fallback's wait or flash. */
        b->d13.phase_t = BS13_FINAL_SHORT_TIME;
        bs05_state(b, BS05_DEAD);
    }
}

/* The fight's messages (MS0009..MS0013 at the start, MS0014/15 with the Wurm), Beck's warp and the boss floor.
   FinalDemo's dialogue belongs to the post-result scene. */
static inline int trinity_intro_skip(BossBs05 *b, StageDialogueRun *run, AudioMixer *mixer) {
    if (b->state != BS05_INTRO || b->d7.card_skipped || b->intro_t >= bs05_card_white(b) - 1) return 0;
    for (int id = 9; id <= 13; id++) stage_dialogue_close(run, mixer, id);
    bs13_anim(&b->d13, "Bs13A_Appearance2", 0);
    b->d13.intro_step = BS13_INTRO_CARD;
    b->d13.intro_line = 0;
    b->d7.card_skipped = 1;
    b->card_frame = -3;
    b->intro_t = bs05_card_white(b);
    return 1;
}

static inline void trinity_barrier(const BossBs05 *b, Level *level) {
    /* The room's player-only brush enables at the return cut under white. */
    if (level && level->has_colo_battle_barrier)
        level->colo_battle_barrier_on = b->trinity && b->state != BS05_IDLE &&
            (b->state != BS05_INTRO || b->d13.intro_return);
}

static inline void trinity_wurm_cinema(BossBs05 *b, Player *p, int *health, unsigned route, StageDialogueRun *run,
                                        AudioMixer *mixer, const AudioBank *stage_audio, float dt) {
    Bs13Data *d = &b->d13;
    if (!b->trinity) return;
    ColoWurmCinema *c = &d->wurm_cine;
    if (c->step == COLO_WURM_CINE_IDLE && d->phase == BS13_PHASE_CLOUD_DEAD && d->wurm_walk_step == 4)
        colo_wurm_cinema_begin(c, route);
    if (!colo_wurm_cinema_active(c)) return;
    const unsigned events = colo_wurm_cinema_update(c, dt, d->core_stage == BS13_DEMO_CORE_GONE, run, mixer);
    colo_wurm_cinema_audio(events, mixer, stage_audio);
    if (events & COLO_WURM_CINE_SPAWN) bs13_worm_spawn(b, health);
    if (events & COLO_WURM_CINE_APPEAR) bs13_worm_appearance(b);
    if (events & COLO_WURM_CINE_POSE) colo_wurm_cinema_notify(c, COLO_WURM_END_POSE);
    if (events & COLO_WURM_CINE_WARP) {
        bs13_worm_ready(b);
        bs11_warp(p, BS13_BECK_Y, bs13_floor_at(d, BS13_BECK_Y), 1);
    }
}

static inline void trinity_stage(BossBs05 *b, StageDialogueRun *run, Level *level, Player *p) {
    Bs13Data *d = &b->d13;
    trinity_barrier(b, level);
    if (!b->trinity) return;
    if (d->talk == 1 && b->state == BS05_INTRO) {
        for (int id = 9; id <= 13; id++) stage_dialogue_rearm(run, NULL, id);
        stage_dialogue_manual(run, 9);
        stage_dialogue_manual(run, 10);
        stage_dialogue_manual(run, 13);
        d->talk = 0;
    }
    if (b->state == BS05_INTRO) {
        d->intro_bite_ready |= run->ended_id == 9 || !run->data || dialogue_index(run->data, 9) < 0;
        d->intro_pose_ready |= run->ended_id == 12 || !run->data || dialogue_index(run->data, 12) < 0;
        if (d->intro_line) {
            stage_dialogue_open_id(run, d->intro_line);
            d->intro_line = 0;
        }
    }
    if (d->warp_beck) {
        bs11_warp(p, BS13_BECK_Y, d->ground, 1);
        d->warp_beck = 0;
    }
    int hold = 0;
    for (int id = 9; id <= 15; id++) hold |= stage_dialogue_busy(run, id);
    b->hold = hold;
    bs13_floor(b, level);
}

#endif
