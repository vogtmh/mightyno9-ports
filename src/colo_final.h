#ifndef MN9_COLO_FINAL_H
#define MN9_COLO_FINAL_H

#include "colo_final_camera.h"
#include "stage_dialogue.h"
#include "tutorial_boss.h"

#define COLO_FINAL_CUT 1.0f
#define COLO_FINAL_MUSIC 1.5f
#define COLO_FINAL_SKIP 3.5f
#define COLO_FINAL_RISE 4.0f
#define COLO_FINAL_MESSAGE 7.5f
#define COLO_FINAL_RISE_TIME 1.9166666f

enum { COLO_FINAL_WAIT, COLO_FINAL_MS16, COLO_FINAL_MS17, COLO_FINAL_QUAKE, COLO_FINAL_MS18, COLO_FINAL_FADE };
typedef struct {
    int step;
    int music_started;
    float quake_at;
} ColoFinal;

static inline int colo_cleanup_route(int character, int synthetic) {
    return character == PLAYER_BECK && !synthetic;
}

static inline int colo_final_route(int reveal, int non_campaign) {
    return reveal && !non_campaign;
}

/* Older dialogue exports used a touch trigger and an automatic chain. FinalDemo owns all three opens. */
static inline void colo_final_dialogue(StageDialogue *dialogue) {
    for (int i = 0; i < dialogue->message_count; i++) {
        DialogueMessage *m = &dialogue->messages[i];
        if (m->id < 16 || m->id > 18) continue;
        m->kind = DIALOGUE_SCRIPTED;
        m->boss = m->after = 0;
        m->delay = 0;
    }
}

static inline void colo_final_arm(ColoFinal *demo, TutorialBoss *boss) {
    /* The far end is a fallback. EndMessage or KismetSkip replaces it with the native two-second fade. */
    const float fades[] = {COLO_FINAL_CUT, COLO_FINAL_MUSIC, COLO_FINAL_SKIP, 118.0f};
    tutorial_boss_epilogue(boss, 120, fades);
    *demo = (ColoFinal){.quake_at = -1};
}

static inline void colo_final_fade(ColoFinal *demo, TutorialBoss *boss) {
    demo->step = COLO_FINAL_FADE;
    boss->epilogue_fade[3] = boss->step_t;
    boss->epilogue_time = boss->step_t + 2.0f;
}

static inline int colo_final_skip(ColoFinal *demo, TutorialBoss *boss, StageDialogueRun *run, AudioMixer *mixer) {
    if (boss->step != BOSS_EPILOGUE || boss->step_t < COLO_FINAL_SKIP ||
        demo->step == COLO_FINAL_FADE || boss->step_t >= boss->epilogue_fade[3]) return 0;
    for (int id = 16; id <= 18; id++) stage_dialogue_close(run, mixer, id);
    colo_final_fade(demo, boss);
    return 1;
}

/* Called after the dialogue player so EndMessage can drive the next Kismet link. A missing cue does not stall. */
static inline void colo_final_update(ColoFinal *demo, TutorialBoss *boss, StageDialogueRun *run,
                                     AudioMixer *mixer, const AudioBank *stage_audio) {
    /* The last fade tick changes step before this update. Retire the looping cue at black. */
    if (boss->step == BOSS_FINISHED && boss->epilogue_time > 0 && demo->quake_at >= 0 && mixer && stage_audio) {
        const int cue = audio_find_cue(stage_audio, "colo_quake");
        if (cue >= 0) audio_stop_cue(mixer, AUDIO_BANK_CUE + cue);
    }
    if (boss->step != BOSS_EPILOGUE) return;
    const float t = boss->step_t;
    if (t >= COLO_FINAL_MUSIC && !demo->music_started) {
        demo->music_started = 1;
        if (mixer && stage_audio) {
            const int track = audio_find_music(stage_audio, "colo_ending");
            if (track >= 0) {
                audio_music_gain(mixer, 0);
                audio_play_music_from(mixer, stage_audio, track);
            }
        }
    }
    if (mixer && t >= COLO_FINAL_MUSIC && t <= COLO_FINAL_SKIP)
        audio_music_gain(mixer, (t - COLO_FINAL_MUSIC) / (COLO_FINAL_SKIP - COLO_FINAL_MUSIC));
    switch (demo->step) {
    case COLO_FINAL_WAIT:
        if (t < COLO_FINAL_MESSAGE) break;
        stage_dialogue_open_id(run, 16);
        demo->step = COLO_FINAL_MS16;
        break;
    case COLO_FINAL_MS16:
        if (stage_dialogue_busy(run, 16)) break;
        stage_dialogue_open_id(run, 17);
        demo->step = COLO_FINAL_MS17;
        break;
    case COLO_FINAL_MS17:
        if (stage_dialogue_busy(run, 17)) break;
        demo->quake_at = t;
        demo->step = COLO_FINAL_QUAKE;
        if (mixer && stage_audio) audio_play_bank_cue(mixer, audio_find_cue(stage_audio, "colo_quake"), 1);
        break;
    case COLO_FINAL_QUAKE:
        if (t < demo->quake_at + 1.5f) break;
        stage_dialogue_open_id(run, 18);
        demo->step = COLO_FINAL_MS18;
        break;
    case COLO_FINAL_MS18:
        if (!stage_dialogue_busy(run, 18)) colo_final_fade(demo, boss);
        break;
    default: break;
    }
    if (mixer && stage_audio && demo->quake_at >= 0 && t >= boss->epilogue_fade[3]) {
        const int cue = audio_find_cue(stage_audio, "colo_quake");
        if (cue >= 0) audio_cue_volume(mixer, AUDIO_BANK_CUE + cue, 1.0f - boss->black);
    }
}

static inline void colo_final_trinity_pose(const TutorialBoss *boss, const char **clip, float *time, int *loop, float model[12]) {
    if (boss->step != BOSS_EPILOGUE || boss->step_t < COLO_FINAL_RISE) return;
    const float rise = boss->step_t - COLO_FINAL_RISE;
    *loop = rise >= COLO_FINAL_RISE_TIME;
    *clip = *loop ? "BS13C_Stay" : "BS13C_Rise";
    *time = *loop ? rise - COLO_FINAL_RISE_TIME : rise;
    /* Standing, her feet meet the floor on their own: ease the kneeling lift out. */
    model[11] -= BS13_TRINITY_KNEEL_LIFT * colo_camera_smooth(fminf(1, rise / COLO_FINAL_RISE_TIME));
}

/* The baked socket directions include RelativeRotation. The raw Bud mesh adds a -90 degree yaw. */
static inline int colo_bud_model(const Character *body, const float (*skin)[12], const float parent[12], float model[12]) {
    float x[3], z[3], *at = model + 9;
    if (!character_socket(body, "Bud", skin, parent, at) || !character_socket(body, "Bud_Aim", skin, parent, x) ||
        !character_socket(body, "Bud_Up", skin, parent, z)) return 0;
    float xx = 0, zz = 0;
    for (int k = 0; k < 3; k++) {
        x[k] -= at[k]; z[k] -= at[k];
        xx += x[k] * x[k]; zz += z[k] * z[k];
    }
    if (xx < 1e-6f || zz < 1e-6f) return 0;
    const float dx = sqrtf(xx), dz = sqrtf(zz);
    for (int k = 0; k < 3; k++) {
        model[3 + k] = x[k] /= dx;
        model[6 + k] = z[k] /= dz;
    }
    model[0] = x[1] * z[2] - x[2] * z[1];
    model[1] = x[2] * z[0] - x[0] * z[2];
    model[2] = x[0] * z[1] - x[1] * z[0];
    return 1;
}

static inline int colo_final_beck_pose(const ColoFinal *demo, const TutorialBoss *boss, const Character *beck,
                                       AnimLayer *pose) {
    if (boss->step != BOSS_EPILOGUE || boss->step_t < COLO_FINAL_CUT) return 0;
    const float reaction = demo->quake_at >= 0 ? boss->step_t - demo->quake_at - .5f : -1;
    const float length = 3.9833333f;
    const char *clip = reaction < 0 ? "Pl01_DemoStay" : reaction < length ? "Pl01_Restlessly" : "Pl01_RestlesslyStay";
    *pose = (AnimLayer){character_clip(beck, clip), reaction < 0 ? boss->step_t - COLO_FINAL_CUT :
                        reaction < length ? reaction : reaction - length, reaction < 0 || reaction >= length};
    return pose->clip >= 0;
}

#endif
