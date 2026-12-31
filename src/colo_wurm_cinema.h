#ifndef MN9_COLO_WURM_CINEMA_H
#define MN9_COLO_WURM_CINEMA_H

/* Map15_COLO12.Main_Sequence.2ndBossBattle, not the later SubSeq_BossBattleEndScene.
   The actor controller owns core physics, floor emergence, and the bud. This controller owns
   their Kismet gates, dialogue, camera, fades, and the edge signals at the handoff. */
#include "stage_dialogue.h"
#include "story_script.h"

#define COLO_WURM_CAMERA_FILE "wurm-cinema.bin"
#define COLO_WURM_CAM_KEYS 128
#define COLO_WURM_DEG .01745329252f
#define COLO_WURM_FACTORY_Y 53345.9140625f /* Note_18 */
#define COLO_WURM_FACTORY_Z (-690.927490234375f)

enum {
    COLO_WURM_RAY = 1u << 0, COLO_WURM_RUSH = 1u << 1,
    COLO_WURM_COOP = 1u << 2, COLO_WURM_EX = 1u << 3
};
enum {
    COLO_WURM_WAIT, COLO_WURM_START_APPEARING, COLO_WURM_END_APPEARING,
    COLO_WURM_START_POSE = 4, COLO_WURM_END_POSE, COLO_WURM_READY, COLO_WURM_START_BATTLE
};
enum {
    COLO_WURM_CINE_OPEN = 1u << 0,       /* Demo BGM and appearance herald */
    COLO_WURM_CINE_SPAWN = 1u << 1,      /* Factory latches at Note_18 */
    COLO_WURM_CINE_APPEAR = 1u << 2,     /* Start the warning/rise; not yet eligible for damage */
    COLO_WURM_CINE_MS14 = 1u << 3,
    COLO_WURM_CINE_ROAR_ON = 1u << 4,
    COLO_WURM_CINE_ROAR_OFF = 1u << 5,
    COLO_WURM_CINE_POSE = 1u << 6,       /* Request BattlePose, acknowledge with notify 5 */
    COLO_WURM_CINE_BGM = 1u << 7,
    COLO_WURM_CINE_WHITE = 1u << 8,
    COLO_WURM_CINE_WARP = 1u << 9,       /* At full white: ReadyBattle, remove bud, warp to Note_19 */
    COLO_WURM_CINE_BGM_LP = 1u << 10,
    COLO_WURM_CINE_FIGHT = 1u << 11      /* White clear, restore HUD/input and resume Boss Rush clock */
};
enum {
    COLO_WURM_CINE_IDLE, COLO_WURM_CINE_COLORED, COLO_WURM_CINE_CORE, COLO_WURM_CINE_FACTORY,
    COLO_WURM_CINE_APPROACH, COLO_WURM_CINE_TRACK_START, COLO_WURM_CINE_RISE, COLO_WURM_CINE_TALK_DELAY,
    COLO_WURM_CINE_TALK14, COLO_WURM_CINE_TALK15, COLO_WURM_CINE_WAIT_POSE, COLO_WURM_CINE_PULSE_IN,
    COLO_WURM_CINE_PULSE, COLO_WURM_CINE_WHITE_IN, COLO_WURM_CINE_RETURN, COLO_WURM_CINE_WHITE_OUT,
    COLO_WURM_CINE_DONE
};

typedef struct {
    StoryView base;
    float length;
    unsigned first[3], count[3]; /* position, Euler, FOV */
} ColoWurmShot;

typedef struct {
    int loaded;
    ColoWurmShot shot[2];
    StoryKey keys[COLO_WURM_CAM_KEYS];
} ColoWurmCinemaData;

typedef struct {
    unsigned step, route, pending;
    int notify, core_dead, skipped, roar, shot, lock_open, track_playing;
    float t, track_t, pulse_t, blend_open, blend_pulse;
    StoryView open_from;
} ColoWurmCinema;

static inline uint32_t colo_wurm_u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline float colo_wurm_f32(const uint8_t *p) {
    const uint32_t bits = colo_wurm_u32(p);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

/* MNWC v1. Decode fields instead of relying on the host's alignment or byte order. */
static inline int colo_wurm_cinema_parse(ColoWurmCinemaData *d, const uint8_t *data, size_t size) {
    d->loaded = 0;
    if (!data || size < 12 || memcmp(data, "MNWC", 4) || colo_wurm_u32(data + 4) != 1 ||
        colo_wurm_u32(data + 8) != 2) return -1;
    size_t off = 12;
    unsigned total = 0;
    for (unsigned n = 0; n < 2; n++) {
        if (size - off < 44) return -1;
        ColoWurmShot *s = &d->shot[n];
        for (int i = 0; i < 3; i++) {
            s->base.pos[i] = colo_wurm_f32(data + off + 4 * i);
            s->base.rot[i] = colo_wurm_f32(data + off + 12 + 4 * i);
            if (!isfinite(s->base.pos[i]) || !isfinite(s->base.rot[i])) return -1;
        }
        s->base.fov = colo_wurm_f32(data + off + 24);
        s->length = colo_wurm_f32(data + off + 28);
        if (!(s->base.fov > 0 && s->base.fov < 180) || !isfinite(s->length) || s->length <= 0) return -1;
        for (unsigned i = 0; i < 3; i++) s->count[i] = colo_wurm_u32(data + off + 32 + 4 * i);
        off += 44;
        for (unsigned i = 0; i < 3; i++) {
            if (s->count[i] > COLO_WURM_CAM_KEYS - total || s->count[i] > (size - off) / 44 ||
                (!s->count[i] && (i < 2 || n == 1))) return -1;
            s->first[i] = total;
            float last = -1;
            for (unsigned k = 0; k < s->count[i]; k++, off += 44) {
                StoryKey *key = &d->keys[total++];
                key->time = colo_wurm_f32(data + off);
                if (!isfinite(key->time) || key->time < 0 || key->time < last || key->time > s->length) return -1;
                last = key->time;
                for (int a = 0; a < 3; a++) {
                    key->value[a] = colo_wurm_f32(data + off + 4 + 4 * a);
                    key->arrive[a] = colo_wurm_f32(data + off + 16 + 4 * a);
                    key->leave[a] = colo_wurm_f32(data + off + 28 + 4 * a);
                    if (!isfinite(key->value[a]) || !isfinite(key->arrive[a]) || !isfinite(key->leave[a])) return -1;
                }
                key->mode = colo_wurm_u32(data + off + 40);
                if (key->mode > 2 || (i == 2 && !(key->value[0] > 0 && key->value[0] < 180))) return -1;
            }
        }
    }
    if (off != size) return -1;
    d->loaded = 1;
    return 0;
}

static inline int colo_wurm_cinema_load(ColoWurmCinemaData *d, const char *path) {
    size_t size = 0;
    uint8_t *bytes = path ? file_read_all(path, &size) : NULL;
    const int result = colo_wurm_cinema_parse(d, bytes, size);
    free(bytes);
    return result;
}

static inline StoryView colo_wurm_cinema_shot(const ColoWurmCinemaData *d, unsigned index, float t) {
    static const StoryView base[] = {
        {{-2431, 53002, -785}, {0, 0, 0}, 45},
        {{-437.769287f, 52032.839844f, -817.817871f},
         {2440 * (6.28318530718f / 65536), 13336 * (6.28318530718f / 65536), -40 * (6.28318530718f / 65536)}, 45}
    };
    const unsigned n = index == 1;
    /* Old packs still get the scene and both framings. */
    if (!d || !d->loaded) return base[n];
    const ColoWurmShot *s = &d->shot[n];
    StoryView v = s->base;
    const StoryKey *kp = d->keys + s->first[0], *ke = d->keys + s->first[1];
    float p[3], e[3], m[3][3], zero[3][3], inv[3][3], initial[3][3], offset[3][3], world[3][3];
    t = fminf(t, s->length);
    story_curve(kp, s->count[0], t, 3, p);
    story_curve(ke, s->count[1], t, 3, e);
    story_curve(d->keys + s->first[2], s->count[2], t, 1, &v.fov);
    story_rotation((float[3]){e[1] * COLO_WURM_DEG, e[2] * COLO_WURM_DEG, e[0] * COLO_WURM_DEG}, m);
    const float *e0 = ke->value;
    story_rotation((float[3]){e0[1] * COLO_WURM_DEG, e0[2] * COLO_WURM_DEG, e0[0] * COLO_WURM_DEG}, zero);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) inv[i][j] = zero[j][i];
    story_rotation(s->base.rot, initial);
    story_mul3(inv, initial, offset);
    story_mul3(m, offset, world);
    story_rotator(world, v.rot);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) v.pos[i] += (p[j] - kp->value[j]) * offset[j][i];
    return v;
}

static inline int colo_wurm_cinema_active(const ColoWurmCinema *c) {
    return c->step > COLO_WURM_CINE_IDLE && c->step < COLO_WURM_CINE_DONE;
}

static inline int colo_wurm_cinema_rush_holds(const ColoWurmCinema *c) {
    return (c->route & COLO_WURM_RUSH) && c->core_dead && colo_wurm_cinema_active(c);
}

static inline void colo_wurm_cinema_step(ColoWurmCinema *c, unsigned step) {
    c->step = step;
    c->t = 0;
}

static inline void colo_wurm_cinema_begin(ColoWurmCinema *c, unsigned route) {
    *c = (ColoWurmCinema){.step = COLO_WURM_CINE_COLORED, .route = route, .pending = COLO_WURM_CINE_OPEN, .shot = -1};
}

/* Only the two actor acknowledgments are external; requests 1/4/6/7 come from the scene. */
static inline void colo_wurm_cinema_notify(ColoWurmCinema *c, int notify) {
    if ((notify == COLO_WURM_END_APPEARING && c->notify == COLO_WURM_START_APPEARING) ||
        (notify == COLO_WURM_END_POSE && c->notify == COLO_WURM_START_POSE)) c->notify = notify;
}

static inline void colo_wurm_cinema_white(ColoWurmCinema *c, int skipped) {
    c->skipped = skipped;
    c->pending |= COLO_WURM_CINE_WHITE;
    colo_wurm_cinema_step(c, COLO_WURM_CINE_WHITE_IN);
}

static inline int colo_wurm_cinema_can_skip(const ColoWurmCinema *c) {
    /* Kismet enables Skip in the same post-factory branch as the camera approach. */
    return !c->route && c->step >= COLO_WURM_CINE_APPROACH && c->step < COLO_WURM_CINE_WHITE_IN;
}

/* Consume part of this frame at the current Kismet node so overshoot reaches the next one. */
static inline int colo_wurm_cinema_wait(ColoWurmCinema *c, float *dt, float until) {
    const float use = fminf(*dt, fmaxf(0, until - c->t));
    c->t += use;
    *dt -= use;
    if (c->step >= COLO_WURM_CINE_TRACK_START && c->step <= COLO_WURM_CINE_WAIT_POSE) c->track_t += use;
    return c->t >= until - .000001f;
}

/* core_dead is the Bs131stDeath latch, not health zero. Message arguments are post-dialogue-update state.
   Missing message entries have busy=0 and therefore never strand the return. */
static inline unsigned colo_wurm_cinema_advance(ColoWurmCinema *c, float dt, int core_dead, int ended,
                                               int busy14, int busy15) {
    dt = isfinite(dt) ? fmaxf(0, dt) : 0;
    if (colo_wurm_cinema_active(c)) c->core_dead |= !!core_dead;
    for (;;) {
        switch (c->step) {
        case COLO_WURM_CINE_COLORED:
            if (!colo_wurm_cinema_wait(c, &dt, 1)) goto done;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_CORE);
            break;
        case COLO_WURM_CINE_CORE:
            if (!c->core_dead) goto done;
            c->pending |= COLO_WURM_CINE_SPAWN;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_FACTORY);
            break;
        case COLO_WURM_CINE_FACTORY:
            if (!colo_wurm_cinema_wait(c, &dt, .1f)) goto done;
            if (!(c->route & (COLO_WURM_RAY | COLO_WURM_COOP))) c->shot = 0;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_APPROACH);
            break;
        case COLO_WURM_CINE_APPROACH: {
            const int arrived = colo_wurm_cinema_wait(c, &dt, 1.5f + .5f);
            c->blend_open = fminf(1, c->t / 1.5f);
            if (!arrived) goto done;
            if (c->route & COLO_WURM_COOP) colo_wurm_cinema_white(c, 1);
            else {
                c->track_playing = 1;
                colo_wurm_cinema_step(c, COLO_WURM_CINE_TRACK_START);
            }
            break;
        }
        case COLO_WURM_CINE_TRACK_START:
            if (!colo_wurm_cinema_wait(c, &dt, .491071f)) goto done;
            c->notify = COLO_WURM_START_APPEARING;
            c->pending |= COLO_WURM_CINE_APPEAR;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_RISE);
            break;
        case COLO_WURM_CINE_RISE:
            if (c->route & COLO_WURM_RUSH) {
                if (!colo_wurm_cinema_wait(c, &dt, 4.32f - .491071f)) goto done;
                c->track_playing = 0; /* Boss2ndAppEnd explicitly stops Matinee in Rush. */
                colo_wurm_cinema_white(c, 0);
            } else if (c->notify >= COLO_WURM_END_APPEARING) {
                colo_wurm_cinema_step(c, COLO_WURM_CINE_TALK_DELAY);
            } else {
                c->track_t += dt;
                goto done;
            }
            break;
        case COLO_WURM_CINE_TALK_DELAY:
            if (!colo_wurm_cinema_wait(c, &dt, 1)) goto done;
            if (c->route) colo_wurm_cinema_white(c, 1);
            else {
                c->roar = 1;
                c->pending |= COLO_WURM_CINE_MS14 | COLO_WURM_CINE_ROAR_ON;
                colo_wurm_cinema_step(c, COLO_WURM_CINE_TALK14);
                c->track_t += dt;
                goto done; /* let the dialogue consumer queue MS0014 before reading back busy */
            }
            break;
        case COLO_WURM_CINE_TALK14:
            if (ended != 14 && busy14) { c->track_t += dt; c->t += dt; goto done; }  /* t: how long she roars */
            c->roar = 0;
            c->pending |= COLO_WURM_CINE_ROAR_OFF;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_TALK15);
            break;
        case COLO_WURM_CINE_TALK15:
            if (ended != 15 && busy15) { c->track_t += dt; goto done; }
            c->notify = COLO_WURM_START_POSE;
            c->pending |= COLO_WURM_CINE_POSE;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_WAIT_POSE);
            break;
        case COLO_WURM_CINE_WAIT_POSE:
            if (c->notify < COLO_WURM_END_POSE) { c->track_t += dt; goto done; }
            c->shot = 1;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_PULSE_IN);
            break;
        case COLO_WURM_CINE_PULSE_IN: {
            const int arrived = colo_wurm_cinema_wait(c, &dt, .1f);
            c->blend_pulse = fminf(1, c->t / .1f);
            if (!arrived) goto done;
            c->pending |= COLO_WURM_CINE_BGM;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_PULSE);
            break;
        }
        case COLO_WURM_CINE_PULSE: {
            const int played = colo_wurm_cinema_wait(c, &dt, 5);
            c->pulse_t = c->t;
            if (!played) goto done;
            colo_wurm_cinema_white(c, 0);
            break;
        }
        case COLO_WURM_CINE_WHITE_IN: {
            const float before = dt;
            const int opaque = colo_wurm_cinema_wait(c, &dt, 1);
            if (c->shot == 0 && c->track_playing) c->track_t += before - dt;
            if (c->shot == 1 && c->blend_pulse >= 1) c->pulse_t += before - dt;
            if (!opaque) goto done;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_RETURN);
            break;
        }
        case COLO_WURM_CINE_RETURN:
            if (!colo_wurm_cinema_wait(c, &dt, .1f)) goto done;
            c->notify = COLO_WURM_READY;
            c->pending |= COLO_WURM_CINE_WARP;
            if (c->roar) c->pending |= COLO_WURM_CINE_ROAR_OFF;
            c->roar = c->track_playing = 0;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_WHITE_OUT);
            break;
        case COLO_WURM_CINE_WHITE_OUT:
            if (!colo_wurm_cinema_wait(c, &dt, 1)) goto done;
            c->notify = COLO_WURM_START_BATTLE;
            c->pending |= COLO_WURM_CINE_FIGHT;
            if (c->skipped) c->pending |= COLO_WURM_CINE_BGM_LP;
            colo_wurm_cinema_step(c, COLO_WURM_CINE_DONE);
            break;
        default:
            goto done;
        }
    }
done:;
    const unsigned signals = c->pending;
    c->pending = 0;
    return signals;
}

/* Also normalizes old packs: MS14 marked conditional/touch otherwise never opens by script. */
static inline void colo_wurm_cinema_dialogue_prepare(StageDialogue *d) {
    if (!d) return;
    for (int i = 0; i < d->message_count; i++) {
        DialogueMessage *m = &d->messages[i];
        if (m->id != 14 && m->id != 15) continue;
        m->kind = m->id == 14 ? DIALOGUE_SCRIPTED : DIALOGUE_AFTER;
        m->after = m->id == 14 ? -1 : 14;
        m->flags = 0;
        m->delay = 0;
        m->boss = 1;
    }
}

static inline int colo_wurm_cinema_skip(ColoWurmCinema *c, StageDialogueRun *run, AudioMixer *m) {
    if (!colo_wurm_cinema_can_skip(c)) return 0;
    if (run) {
        stage_dialogue_close(run, m, 14);
        stage_dialogue_close(run, m, 15);
    }
    colo_wurm_cinema_white(c, 1);
    return 1;
}

/* Tick immediately after stage_dialogue_update, using the same unpaused simulation dt as the boss. */
static inline unsigned colo_wurm_cinema_update(ColoWurmCinema *c, float dt, int core_dead,
                                              StageDialogueRun *run, AudioMixer *m) {
    const unsigned s = colo_wurm_cinema_advance(c, dt, core_dead, run ? run->ended_id : -1,
        run && stage_dialogue_busy(run, 14), run && stage_dialogue_busy(run, 15));
    if (run && (s & COLO_WURM_CINE_OPEN)) {
        stage_dialogue_rearm(run, m, 14);
        stage_dialogue_rearm(run, m, 15);
    }
    if (run && (s & COLO_WURM_CINE_MS14)) stage_dialogue_open_id(run, 14);
    return s;
}

static inline void colo_wurm_cinema_audio(unsigned s, AudioMixer *m, const AudioBank *stage) {
    if (!m || !s) return;
    const char *music = s & COLO_WURM_CINE_BGM_LP ? "bs13_battle_lp" : s & COLO_WURM_CINE_BGM ? "bs13_battle" :
                        s & COLO_WURM_CINE_OPEN ? "bs13_demo" : NULL;
    if (music && stage && stage->blob) {
        const int track = audio_find_music(stage, music);
        if (track >= 0) audio_play_music_from(m, stage, track);
    }
    if (m->bank && (s & COLO_WURM_CINE_WHITE)) audio_play(m, audio_find_cue(m->bank, "white_fade"), 1);
    if (!stage || !stage->blob || stage != m->cue_bank) return;
    if (s & COLO_WURM_CINE_OPEN) audio_play_bank_cue(m, audio_find_cue(stage, "bs13b_appear_herald"), 1);
    if (s & (COLO_WURM_CINE_ROAR_ON | COLO_WURM_CINE_ROAR_OFF)) {
        const int roar = audio_find_cue(stage, "bs13b_aura");
        if (s & COLO_WURM_CINE_ROAR_OFF) {
            if (roar >= 0) audio_stop_cue(m, AUDIO_BANK_CUE + roar);
        } else {
            audio_play_bank_cue(m, audio_find_cue(stage, "bs13b_roar_start"), 1);
            audio_play_bank_cue(m, roar, 1);
        }
    }
}

static inline StoryView colo_wurm_view_blend(StoryView from, StoryView to, float w) {
    for (int i = 0; i < 3; i++) {
        from.pos[i] += (to.pos[i] - from.pos[i]) * w;
        from.rot[i] += remainderf(to.rot[i] - from.rot[i], 6.28318530718f) * w;
    }
    from.fov += (to.fov - from.fov) * w;
    return from;
}

/* Apply after the ordinary camera, to a render copy and its sx (not to the gameplay follow camera). */
static inline float colo_wurm_cinema_camera(ColoWurmCinema *c, const ColoWurmCinemaData *d, Camera *cam, float sx) {
    if (!colo_wurm_cinema_active(c) || c->shot < 0 || c->step == COLO_WURM_CINE_WHITE_OUT) return sx;
    const StoryView normal = {{cam->pos[0], cam->pos[1], cam->pos[2]}, {cam->pitch, cam->yaw, cam->roll},
                              2 * atanf(1 / sx) / COLO_WURM_DEG};
    if (!c->lock_open) c->open_from = normal, c->lock_open = 1;
    StoryView v = colo_wurm_cinema_shot(d, 0, c->track_t);
    if (c->blend_open < 1) v = colo_wurm_view_blend(c->open_from, v, c->blend_open);
    if (c->shot == 1) v = colo_wurm_view_blend(v, colo_wurm_cinema_shot(d, 1, c->pulse_t), c->blend_pulse);
    if (c->step == COLO_WURM_CINE_RETURN) v = colo_wurm_view_blend(v, normal, c->t / .1f);
    memcpy(cam->pos, v.pos, sizeof(cam->pos));
    cam->pitch = v.rot[0];
    cam->yaw = v.rot[1];
    cam->roll = v.rot[2];
    return 1 / tanf(.5f * fminf(179, fmaxf(1, v.fov)) * COLO_WURM_DEG);
}

/* RGB plus fade opacity. Put it at the same draw layer as arena_boss_white, below HUD/dialogue. */
static inline float colo_wurm_cinema_fade(const ColoWurmCinema *c, int rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = 255;
    switch (c->step) {
    case COLO_WURM_CINE_COLORED:
        rgb[0] = 187; rgb[1] = 0; rgb[2] = 192;
        return c->t < .5f ? 2 * c->t : 2 * (1 - c->t);
    case COLO_WURM_CINE_WHITE_IN: return c->t;
    case COLO_WURM_CINE_RETURN: return 1;
    case COLO_WURM_CINE_WHITE_OUT: return 1 - c->t;
    default: return 0;
    }
}

#endif
