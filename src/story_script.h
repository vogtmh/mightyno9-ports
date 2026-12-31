#ifndef MN9_STORY_SCRIPT_H
#define MN9_STORY_SCRIPT_H

/* Native story scenes (scene.bin MN9E v3, asset-importer story_script.rs): the scene's Kismet graph as ops, the
   MN9DemoPawn DemoActionTbl state machine of each cast member, CameraActors moved by their Matinee tracks, the
   clips' AnimNotify_PawnMaterialParam facial keys, the level props the script shows, hides or destroys (level movers
   of the same name) and a held picture's command steps (SelectEv01's PictureDemo02). */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "character.h"
#include "file_io.h"
#include "message_window.h"
#include "viewer.h"

#define STORY_ACTORS 9
#define STORY_TRACKS 4  /* BGM files per scene: music op a, story/music/<op name>.bin */
#define STORY_QUEUE 256
#define STORY_PENDING 128
enum { CHAR_MOUTH = 1u << 30 };

enum { STORY_WAIT, STORY_ANIM_WAIT, STORY_WALK, STORY_REVERSAL };
enum {
    STORY_OP_NOP, STORY_OP_LOADED, STORY_OP_SEQ_EVENT, STORY_OP_SEQUENCE, STORY_OP_FINISH, STORY_OP_COMMAND,
    STORY_OP_OPEN_MESSAGE, STORY_OP_CLOSE_MESSAGE, STORY_OP_MODIFY, STORY_OP_CAM_INTERP, STORY_OP_INTERP, STORY_OP_FADE,
    STORY_OP_DELAY, STORY_OP_SOUND, STORY_OP_MUSIC, STORY_OP_DESTROY, STORY_OP_TELEPORT, STORY_OP_SET_BOOL,
    STORY_OP_COMPARE_BOOL, STORY_OP_SET_INT, STORY_OP_ADD_INT, STORY_OP_COMPARE_INT, STORY_OP_INVOKE_END,
    STORY_OP_FINISH_SCENE, STORY_OP_REMOTE_EVENT, STORY_OP_MOVIE, STORY_OP_TOGGLE_HIDDEN, STORY_OP_TOGGLE,
    STORY_OP_SET_OBJECT, STORY_OP_VOLUME, STORY_OP_PICTURE_COMMAND, STORY_OP_COUNT
};
#define STORY_FIRE_INPUT 255
#define STORY_PROP_BASE 16  /* object ids: cast slots 0..8, props STORY_PROP_BASE + index, -1 none */
#define STORY_SOUND_CLASSES 6  /* MN9SoundClassManager: BGM, Ambient, SystemSE, ActionSE, SystemVoice, ActionVoice */
enum { STORY_STEP_BLACK, STORY_STEP_VISIBLE, STORY_STEP_COMMAND = 4 };

typedef struct {
    uint32_t present, flags;  /* flags: 1 mirrored by DirLR, 2 DirLR (facing right), 4 initial bKismetNextFlag */
    float pos[3], yaw, scale, height, eye_vmove, mouth_vmove, blend;
    uint32_t action_first, action_count, facial_first, facial_count;
} StoryActorDef;
typedef struct {
    uint32_t kind, kismet;
    float time, blend, target[3];
    uint32_t absolute, seg_first, seg_count;
    float check;
    uint32_t seg2_first, seg2_count;
    float check2;
    uint32_t stay_first, stay_count;
} StoryAction;
typedef struct { char clip[32]; float rate; uint32_t loop; } StorySeg;
typedef struct { char clip[32]; float time; uint32_t kind; float value; uint32_t pad; } StoryFacial;
typedef struct { float pos[3], rot[3], fov; uint32_t pad; } StoryCamera;
typedef struct {
    float length, rate;
    uint32_t loop, camera, relative, pos_first, pos_count, euler_first, euler_count, fov_first, fov_count, pad;
} StoryInterp;
typedef struct { float time, value[3], arrive[3], leave[3]; uint32_t mode; } StoryKey;
typedef struct {
    uint32_t type; int32_t a, b, c, d; float f[4]; char name[32];
    uint32_t link_first, link_count, target_first, target_count;  /* targets: object variables */
} StoryOp;
typedef struct { uint16_t op; uint8_t output, input; float delay; } StoryLink;
typedef struct { uint32_t group, kind, number; char name[64], text[512], cue[32]; } StoryPage;
typedef struct { char name[32]; uint32_t kind, off; } StoryProp;  /* kind 0 mesh (level mover), 1 emitter */
typedef struct { float time; uint32_t kind; float value, duration; char name[32]; } StoryStep;
_Static_assert(sizeof(StoryActorDef) == 60 && sizeof(StoryAction) == 64 && sizeof(StorySeg) == 40 &&
               sizeof(StoryFacial) == 48 && sizeof(StoryCamera) == 32 && sizeof(StoryInterp) == 48 &&
               sizeof(StoryKey) == 44 && sizeof(StoryOp) == 84 && sizeof(StoryLink) == 8 && sizeof(StoryPage) == 620 &&
               sizeof(StoryProp) == 40 && sizeof(StoryStep) == 48, "scene.bin v3 record layout");

typedef struct { uint32_t first, count; float start; } StoryFlow;
typedef struct { uint16_t op; uint8_t input; float delay; } StoryPending;
typedef struct { float value, from, to, start, time; } StoryRamp;

typedef struct {
    int action, phase, finished, visible, destroyed, right, flag, change_lr;
    float state_time, pos[3], walk_from[3], walk_to[3];
    StoryFlow flow, previous;
    float blend_start, blend_time;
    float eye, mouth;
    int facial_seg, facial_iteration;
    float facial_local;
} StoryActor;

typedef struct {
    float pos[3], rot[3], fov;
} StoryView;

typedef struct {
    uint8_t *data;
    char room[64], models[STORY_ACTORS][64];
    const StoryActorDef *defs;
    const StoryPage *pages;
    const StoryAction *actions;
    const StorySeg *segs;
    const StoryFacial *facials;
    const StoryCamera *cameras;
    const StoryInterp *interps;
    const StoryKey *keys;
    const int32_t *initial_vars;
    const StoryOp *ops;
    const StoryLink *links;
    const uint32_t *targets;
    const StoryProp *props;
    const StoryStep *steps;
    uint32_t page_count, action_count, seg_count, facial_count, camera_count, interp_count, key_count, var_count,
        op_count, link_count, target_count, prop_count, step_count;
    /* runtime */
    int32_t *vars;
    uint8_t *prop_hidden, *prop_destroyed;
    float *op_time, *op_limit;
    uint8_t *op_active;
    int *seg_clip;
    StoryView *camera_live;
    float *interp_time;
    uint8_t *interp_playing;
    StoryView *interp_initial;
    StoryActor actor[STORY_ACTORS];
    StoryPending pending[STORY_PENDING];
    int pending_count;
    uint16_t queue_op[STORY_QUEUE];
    uint8_t queue_input[STORY_QUEUE];
    int queue_head, queue_tail;
    int view_camera;
    StoryView view_from;
    float view_elapsed, view_blend;
    float fade, fade_from, fade_to, fade_time, fade_elapsed;
    int fade_audio;  /* the last CameraFade had bFadeAudio: everything follows 1 - fade */
    StoryRamp volume[STORY_SOUND_CLASSES + 1];  /* the sound classes, then the master volume */
    float music_gain;  /* last gain sent to the mixer */
    float sound_scale[STORY_SOUND_CLASSES + 1];  /* last factor sent to each class's sounds (last: no class) */
    /* The held picture: shown, its own black (GFx FadeIn/FadeOut) and the running command steps. */
    int picture_visible;
    float picture_open;
    StoryRamp picture_black;
    uint32_t run_first, run_count, run_next;
    float run_start;
    int message_group, message_first, started, finished;
    float time, end_timer, idle;
} StoryScript;

static inline void story_free(StoryScript *s) {
    free(s->data);
    free(s->vars);
    free(s->prop_hidden);
    free(s->prop_destroyed);
    free(s->op_time);
    free(s->op_limit);
    free(s->op_active);
    free(s->seg_clip);
    free(s->camera_live);
    free(s->interp_time);
    free(s->interp_playing);
    free(s->interp_initial);
    memset(s, 0, sizeof(*s));
}

static inline int story_name_ok(const char *text, size_t size) {
    return memchr(text, 0, size) && text[0] != '/' && !strstr(text, "..") && !strchr(text, '\\');
}

/* Returns 0 or -1 on a bad or older file. */
static inline int story_load(StoryScript *s, const char *path) {
    memset(s, 0, sizeof(*s));
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    enum { PARTS = 13 };
    const size_t head = 8 + 64 * (1 + STORY_ACTORS) + PARTS * 4;
    uint32_t version = 0, counts[PARTS];
    if (!data || size < 8 || memcmp(data, "MN9E", 4)) goto fail;
    memcpy(&version, data + 4, 4);
    if (version != 3 || size < head + STORY_ACTORS * sizeof(StoryActorDef)) goto fail;
    memcpy(counts, data + head - sizeof(counts), sizeof(counts));
    const size_t sizes[PARTS] = {sizeof(StoryPage), sizeof(StoryAction), sizeof(StorySeg), sizeof(StoryFacial),
                                 sizeof(StoryCamera), sizeof(StoryInterp), sizeof(StoryKey), 4, sizeof(StoryOp),
                                 sizeof(StoryLink), 4, sizeof(StoryProp), sizeof(StoryStep)};
    size_t offset = head + STORY_ACTORS * sizeof(StoryActorDef);
    const uint8_t *parts[PARTS];
    for (int k = 0; k < PARTS; k++) {
        if (counts[k] > 65535 || (size - offset) / sizes[k] < counts[k]) goto fail;
        parts[k] = data + offset;
        offset += counts[k] * sizes[k];
    }
    if (offset != size || !counts[0] || counts[0] > 128 || !counts[8]) goto fail;
    s->data = data;
    memcpy(s->room, data + 8, 64);
    memcpy(s->models, data + 72, sizeof(s->models));
    if (!story_name_ok(s->room, 64)) goto bad;
    for (int a = 0; a < STORY_ACTORS; a++) if (!story_name_ok(s->models[a], 64) && s->models[a][0]) goto bad;
    s->defs = (const StoryActorDef *)(data + head);
    s->pages = (const StoryPage *)parts[0];
    s->actions = (const StoryAction *)parts[1];
    s->segs = (const StorySeg *)parts[2];
    s->facials = (const StoryFacial *)parts[3];
    s->cameras = (const StoryCamera *)parts[4];
    s->interps = (const StoryInterp *)parts[5];
    s->keys = (const StoryKey *)parts[6];
    s->initial_vars = (const int32_t *)parts[7];
    s->ops = (const StoryOp *)parts[8];
    s->links = (const StoryLink *)parts[9];
    s->targets = (const uint32_t *)parts[10];
    s->props = (const StoryProp *)parts[11];
    s->steps = (const StoryStep *)parts[12];
    s->page_count = counts[0]; s->action_count = counts[1]; s->seg_count = counts[2]; s->facial_count = counts[3];
    s->camera_count = counts[4]; s->interp_count = counts[5]; s->key_count = counts[6]; s->var_count = counts[7];
    s->op_count = counts[8]; s->link_count = counts[9]; s->target_count = counts[10]; s->prop_count = counts[11];
    s->step_count = counts[12];
    for (uint32_t p = 0; p < s->page_count; p++) {
        const StoryPage *page = &s->pages[p];
        if (page->kind > 3 || page->number > 32 || !memchr(page->name, 0, 64) || !memchr(page->text, 0, 512) ||
            !memchr(page->cue, 0, 32)) goto bad;
    }
    for (int a = 0; a < STORY_ACTORS; a++) {
        const StoryActorDef *d = &s->defs[a];
        if (d->present && (d->action_first > s->action_count || d->action_count > s->action_count - d->action_first ||
                           d->facial_first > s->facial_count || d->facial_count > s->facial_count - d->facial_first))
            goto bad;
    }
    for (uint32_t k = 0; k < s->action_count; k++) {
        const StoryAction *x = &s->actions[k];
        const uint32_t ranges[3][2] = {{x->seg_first, x->seg_count}, {x->seg2_first, x->seg2_count},
                                       {x->stay_first, x->stay_count}};
        if (x->kind > STORY_REVERSAL) goto bad;
        for (int r = 0; r < 3; r++) if (ranges[r][0] > s->seg_count || ranges[r][1] > s->seg_count - ranges[r][0]) goto bad;
    }
    for (uint32_t k = 0; k < s->seg_count; k++) if (!memchr(s->segs[k].clip, 0, 32)) goto bad;
    for (uint32_t k = 0; k < s->facial_count; k++) if (!memchr(s->facials[k].clip, 0, 32) || s->facials[k].kind > 1) goto bad;
    for (uint32_t k = 0; k < s->interp_count; k++) {
        const StoryInterp *x = &s->interps[k];
        const uint32_t ranges[3][2] = {{x->pos_first, x->pos_count}, {x->euler_first, x->euler_count},
                                       {x->fov_first, x->fov_count}};
        if (x->camera >= s->camera_count) goto bad;
        for (int r = 0; r < 3; r++) if (ranges[r][0] > s->key_count || ranges[r][1] > s->key_count - ranges[r][0]) goto bad;
    }
    for (uint32_t k = 0; k < s->link_count; k++) if (s->links[k].op >= s->op_count) goto bad;
    for (uint32_t k = 0; k < s->target_count; k++) if (s->targets[k] >= s->var_count) goto bad;
    for (uint32_t k = 0; k < s->prop_count; k++) if (!memchr(s->props[k].name, 0, 32) || s->props[k].kind > 1) goto bad;
    for (uint32_t k = 0; k < s->step_count; k++) {
        const StoryStep *x = &s->steps[k];
        if (!memchr(x->name, 0, 32) || (x->kind > STORY_STEP_VISIBLE && x->kind != STORY_STEP_COMMAND) ||
            !(x->time >= 0 && x->time < 600) || !(x->duration >= 0 && x->duration < 600)) goto bad;
    }
    for (uint32_t k = 0; k < s->op_count; k++) {
        const StoryOp *op = &s->ops[k];
        if (op->type >= STORY_OP_COUNT || op->link_first > s->link_count || op->link_count > s->link_count - op->link_first ||
            op->target_first > s->target_count || op->target_count > s->target_count - op->target_first ||
            !memchr(op->name, 0, 32)) goto bad;
        const int var_a = op->type >= STORY_OP_SET_BOOL && op->type <= STORY_OP_COMPARE_INT;
        const int var_b = op->type >= STORY_OP_SET_INT && op->type <= STORY_OP_COMPARE_INT;
        if (var_a && (op->a < -1 || op->a >= (int)s->var_count)) goto bad;
        if (var_b && (op->b < -1 || op->b >= (int)s->var_count)) goto bad;
        if (op->type == STORY_OP_ADD_INT && (op->c < -1 || op->c >= (int)s->var_count)) goto bad;
        if (op->type == STORY_OP_CAM_INTERP && op->a >= (int)s->camera_count) goto bad;
        if (op->type == STORY_OP_INTERP && (op->a < 0 || op->b < 0 || (uint32_t)op->a + (uint32_t)op->b > s->interp_count))
            goto bad;
        if ((op->type == STORY_OP_SEQ_EVENT || op->type == STORY_OP_FINISH) && op->a >= (int)s->op_count) goto bad;
        if (op->type == STORY_OP_MUSIC && (op->a < 0 || op->a >= STORY_TRACKS || !op->name[0] || strchr(op->name, '/') ||
                                           strchr(op->name, '\\') || strstr(op->name, ".."))) goto bad;
        if (op->type == STORY_OP_SET_OBJECT && (op->b < -1 || op->b >= (int)s->var_count)) goto bad;
        if (op->type == STORY_OP_VOLUME && (op->a < -1 || op->a >= STORY_SOUND_CLASSES)) goto bad;
        if (op->type == STORY_OP_PICTURE_COMMAND &&
            (op->a < 0 || op->b < 0 || (uint32_t)op->a + (uint32_t)op->b > s->step_count)) goto bad;
    }
    s->vars = calloc(s->var_count + 1, sizeof(*s->vars));
    s->prop_hidden = calloc(s->prop_count + 1, 1);
    s->prop_destroyed = calloc(s->prop_count + 1, 1);
    s->op_time = calloc(s->op_count, sizeof(*s->op_time));
    s->op_limit = calloc(s->op_count, sizeof(*s->op_limit));
    s->op_active = calloc(s->op_count, 1);
    s->seg_clip = malloc((s->seg_count + 1) * sizeof(*s->seg_clip));
    s->camera_live = calloc(s->camera_count + 1, sizeof(*s->camera_live));
    s->interp_time = calloc(s->interp_count + 1, sizeof(*s->interp_time));
    s->interp_playing = calloc(s->interp_count + 1, 1);
    s->interp_initial = calloc(s->interp_count + 1, sizeof(*s->interp_initial));
    if (!s->vars || !s->prop_hidden || !s->prop_destroyed || !s->op_time || !s->op_limit || !s->op_active ||
        !s->seg_clip || !s->camera_live || !s->interp_time || !s->interp_playing || !s->interp_initial) goto bad;
    for (uint32_t k = 0; k < s->seg_count; k++) s->seg_clip[k] = -2;
    return 0;
bad:
    story_free(s);
    return -1;
fail:
    free(data);
    return -1;
}

static inline void story_flow(StoryScript *s, StoryActor *a, uint32_t first, uint32_t count, float blend) {
    a->previous = a->flow;
    a->flow = (StoryFlow){first, count, s->time};
    a->blend_start = s->time;
    a->blend_time = a->previous.count ? blend : 0;
    a->facial_seg = -1;
}

static inline void story_begin_action(StoryScript *s, int index) {
    StoryActor *a = &s->actor[index];
    const StoryActorDef *d = &s->defs[index];
    a->flag = 0;
    /* Leaving DemoIdling (the auto state, hidden by its BeginState) shows the pawn; later actions keep Kismet's hiding. */
    if (a->action < 0) a->visible = 1;
    a->action++;
    a->state_time = 0;
    a->phase = 0;
    if (a->action >= (int)d->action_count) {
        a->finished = 1;
        return;
    }
    const StoryAction *x = &s->actions[d->action_first + a->action];
    story_flow(s, a, x->seg_first, x->seg_count, x->blend);
    if (x->kind == STORY_WALK) {
        memcpy(a->walk_from, a->pos, sizeof(a->pos));
        for (int k = 0; k < 2; k++) a->walk_to[k] = x->absolute ? x->target[k] : a->pos[k] + x->target[k];
        a->walk_to[2] = a->pos[2];
    }
}

static inline void story_actors_update(StoryScript *s, float dt) {
    for (int i = 0; i < STORY_ACTORS; i++) {
        const StoryActorDef *d = &s->defs[i];
        StoryActor *a = &s->actor[i];
        if (!d->present || a->destroyed) continue;
        if (a->change_lr) { a->right = !a->right; a->change_lr = 0; }
        if (a->action < 0) {
            if (a->flag) story_begin_action(s, i);
            continue;
        }
        if (a->finished) continue;
        const StoryAction *x = &s->actions[d->action_first + a->action];
        a->state_time += dt;
        float wait = x->time;
        if (x->kind == STORY_WALK) {
            const float span = x->time > 0 ? x->time : 1;
            const float u = fminf(a->state_time / span, 1);
            for (int k = 0; k < 3; k++) a->pos[k] = a->walk_from[k] + (a->walk_to[k] - a->walk_from[k]) * u;
            if (a->state_time >= span) story_begin_action(s, i);
            continue;
        }
        if (x->kind == STORY_REVERSAL && a->phase < 2) {
            /* ReversalBefore, flip with no blend, ReversalAfter, then StateNameTbl[0] waits on this entry. */
            if (a->state_time < (a->phase ? x->check2 : x->check)) continue;
            a->state_time = 0;
            if (a->phase++ == 0) {
                a->right = !a->right;
                story_flow(s, a, x->seg2_first, x->seg2_count, 0);
            } else {
                story_flow(s, a, x->stay_first, x->stay_count, x->blend);
            }
            continue;
        }
        if (x->kind == STORY_ANIM_WAIT) wait += fmaxf(.01f, x->check);
        if (a->state_time < wait) continue;
        if (!x->kismet || a->flag) story_begin_action(s, i);
    }
}

/* FInterpCurve sample (stored tangents per second; constant, linear or cubic Hermite segments). */
static inline void story_curve(const StoryKey *keys, uint32_t count, float t, int dims, float *out) {
    if (!count) return;
    if (t <= keys[0].time || count == 1) { memcpy(out, keys[0].value, dims * sizeof(float)); return; }
    if (t >= keys[count - 1].time) { memcpy(out, keys[count - 1].value, dims * sizeof(float)); return; }
    uint32_t k = 0;
    while (k + 2 < count && t >= keys[k + 1].time) k++;
    const StoryKey *p = &keys[k], *q = &keys[k + 1];
    const float span = q->time - p->time, u = span > 0 ? (t - p->time) / span : 1;
    for (int c = 0; c < dims; c++) {
        if (p->mode == 0) out[c] = p->value[c];
        else if (p->mode == 1) out[c] = p->value[c] + (q->value[c] - p->value[c]) * u;
        else {
            const float u2 = u * u, u3 = u2 * u;
            out[c] = (2 * u3 - 3 * u2 + 1) * p->value[c] + (u3 - 2 * u2 + u) * span * p->leave[c] +
                     (-2 * u3 + 3 * u2) * q->value[c] + (u3 - u2) * span * q->arrive[c];
        }
    }
}

/* FRotationMatrix rows (X, Y, Z axes) of a rotator in radians: pitch, yaw, roll. */
static inline void story_rotation(const float rot[3], float m[3][3]) {
    const float sp = sinf(rot[0]), cp = cosf(rot[0]), sy = sinf(rot[1]), cy = cosf(rot[1]);
    const float sr = sinf(rot[2]), cr = cosf(rot[2]);
    m[0][0] = cp * cy; m[0][1] = cp * sy; m[0][2] = sp;
    m[1][0] = sr * sp * cy - cr * sy; m[1][1] = sr * sp * sy + cr * cy; m[1][2] = -sr * cp;
    m[2][0] = -(cr * sp * cy + sr * sy); m[2][1] = cy * sr - cr * sp * sy; m[2][2] = cr * cp;
}

static inline void story_rotator(const float m[3][3], float rot[3]) {
    rot[0] = atan2f(m[0][2], sqrtf(m[0][0] * m[0][0] + m[0][1] * m[0][1]));
    rot[1] = atan2f(m[0][1], m[0][0]);
    const float y0[3] = {-sinf(rot[1]), cosf(rot[1]), 0};
    rot[2] = atan2f(m[2][0] * y0[0] + m[2][1] * y0[1], m[1][0] * y0[0] + m[1][1] * y0[1]);
}

static inline void story_mul3(const float a[3][3], const float b[3][3], float out[3][3]) {
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c];
}

static inline void story_interp_apply(StoryScript *s, uint32_t index) {
    const StoryInterp *x = &s->interps[index];
    StoryView *camera = &s->camera_live[x->camera];
    const float t = fminf(s->interp_time[index], x->length);
    if (x->fov_count) story_curve(s->keys + x->fov_first, x->fov_count, t, 1, &camera->fov);
    if (!x->pos_count && !x->euler_count) return;
    float pos[3] = {0}, euler[3] = {0}, pos0[3] = {0}, euler0[3] = {0};
    story_curve(s->keys + x->pos_first, x->pos_count, t, 3, pos);
    story_curve(s->keys + x->euler_first, x->euler_count, t, 3, euler);
    const float d2r = 3.14159265f / 180.0f;
    const float key_rot[3] = {euler[1] * d2r, euler[2] * d2r, euler[0] * d2r};
    float key[3][3];
    story_rotation(key_rot, key);
    if (!x->relative) {
        memcpy(camera->pos, pos, sizeof(pos));
        story_rotator(key, camera->rot);
        return;
    }
    /* IMF_RelativeToInitial: Key(t) * inverse(Key(0)) * the camera's transform when the Matinee started. */
    if (x->pos_count) memcpy(pos0, s->keys[x->pos_first].value, sizeof(pos0));
    if (x->euler_count) memcpy(euler0, s->keys[x->euler_first].value, sizeof(euler0));
    const float key0_rot[3] = {euler0[1] * d2r, euler0[2] * d2r, euler0[0] * d2r};
    float key0[3][3], key0_inv[3][3], initial[3][3], tmp[3][3], world[3][3];
    story_rotation(key0_rot, key0);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) key0_inv[r][c] = key0[c][r];
    story_rotation(s->interp_initial[index].rot, initial);
    story_mul3(key, key0_inv, tmp);
    story_mul3(tmp, initial, world);
    story_rotator(world, camera->rot);
    float delta[3], local[3];
    for (int k = 0; k < 3; k++) delta[k] = pos[k] - pos0[k];
    for (int c = 0; c < 3; c++) local[c] = delta[0] * key0_inv[0][c] + delta[1] * key0_inv[1][c] + delta[2] * key0_inv[2][c];
    for (int c = 0; c < 3; c++)
        camera->pos[c] = s->interp_initial[index].pos[c] + local[0] * initial[0][c] + local[1] * initial[1][c] +
                         local[2] * initial[2][c];
}

static inline void story_push(StoryScript *s, uint16_t op, uint8_t input) {
    const int next = (s->queue_tail + 1) % STORY_QUEUE;
    if (next == s->queue_head) return;
    s->queue_op[s->queue_tail] = op;
    s->queue_input[s->queue_tail] = input;
    s->queue_tail = next;
}

static inline void story_fire(StoryScript *s, uint32_t op, uint32_t output) {
    const StoryOp *o = &s->ops[op];
    for (uint32_t k = 0; k < o->link_count; k++) {
        const StoryLink *link = &s->links[o->link_first + k];
        if (link->output != output) continue;
        if (link->delay > 0 && s->pending_count < STORY_PENDING)
            s->pending[s->pending_count++] = (StoryPending){link->op, link->input, link->delay};
        else story_push(s, link->op, link->input);
    }
}

static inline void story_fire_type(StoryScript *s, uint32_t type, int a, int b, int c) {
    for (uint32_t k = 0; k < s->op_count; k++) {
        const StoryOp *o = &s->ops[k];
        if (o->type == type && o->a == a && o->b == b && o->c == c) story_fire(s, k, 0);
    }
}

static inline StoryView story_current_view(const StoryScript *s) {
    const int camera = s->view_camera >= 0 ? s->view_camera : 0;
    StoryView live = s->camera_count ? s->camera_live[camera] : (StoryView){{0}, {0}, 90};
    if (s->view_blend <= 0 || s->view_elapsed >= s->view_blend) return live;
    /* VTBlend_EaseInOut with the default exponent 2. */
    const float u = s->view_elapsed / s->view_blend;
    const float w = u < .5f ? 2 * u * u : 1 - 2 * (1 - u) * (1 - u);
    StoryView out;
    for (int k = 0; k < 3; k++) {
        out.pos[k] = s->view_from.pos[k] + (live.pos[k] - s->view_from.pos[k]) * w;
        float d = fmodf(live.rot[k] - s->view_from.rot[k], 6.2831853f);
        if (d > 3.14159265f) d -= 6.2831853f;
        if (d < -3.14159265f) d += 6.2831853f;
        out.rot[k] = s->view_from.rot[k] + d * w;
    }
    out.fov = s->view_from.fov + (live.fov - s->view_from.fov) * w;
    return out;
}

typedef struct {
    MessagePlayer *message;
    AudioMixer *mixer;
    const AudioBank *bank;
    const AudioBank *tracks;  /* STORY_TRACKS banks, the music ops' files */
    const MessagePage *pages;
} StoryContext;

static inline void story_ramp_start(StoryRamp *r, float now, float to, float time) {
    r->from = r->value;
    r->to = to;
    r->start = now;
    r->time = time;
    if (time <= 0) r->value = to;
}

static inline void story_ramp_update(StoryRamp *r, float now) {
    const float u = r->time > 0 ? fminf(fmaxf((now - r->start) / r->time, 0), 1) : 1;
    r->value = r->from + (r->to - r->from) * u;
}

/* The object an object variable holds: a cast slot, STORY_PROP_BASE + prop, or -1. */
static inline int story_target(const StoryScript *s, const StoryOp *o, uint32_t k) {
    return s->vars[s->targets[o->target_first + k]];
}

/* Volume factor of a sound class (-1: none) with the master volume and an audio camera fade. */
static inline float story_audio_scale(const StoryScript *s, int sound_class) {
    float scale = s->volume[STORY_SOUND_CLASSES].value * (s->fade_audio ? 1 - fminf(fmaxf(s->fade, 0), 1) : 1);
    if (sound_class >= 0 && sound_class < STORY_SOUND_CLASSES) scale *= s->volume[sound_class].value;
    return scale;
}

/* Sends changed volumes: the BGM class to the music gain, the others to the scene's sounds. */
static inline void story_audio_apply(StoryScript *s, const StoryContext *ctx, int force) {
    const float gain = story_audio_scale(s, 0);
    if (force || fabsf(gain - s->music_gain) > 1e-3f) {
        audio_music_gain(ctx->mixer, gain);
        s->music_gain = gain;
    }
    for (int sound_class = -1; sound_class < STORY_SOUND_CLASSES; sound_class++) {
        const float scale = story_audio_scale(s, sound_class);
        float *applied = &s->sound_scale[sound_class < 0 ? STORY_SOUND_CLASSES : sound_class];
        if (fabsf(scale - *applied) <= 1e-3f) continue;
        *applied = scale;
        for (uint32_t k = 0; k < s->op_count; k++) {
            const StoryOp *o = &s->ops[k];
            if (o->type != STORY_OP_SOUND || !o->name[0] || o->c != sound_class) continue;
            audio_cue_volume(ctx->mixer, audio_find_cue(ctx->bank, o->name), (o->f[2] > 0 ? o->f[2] : 1) * scale);
        }
    }
}

static inline void story_activate(StoryScript *s, const StoryContext *ctx, uint32_t index, int input) {
    const StoryOp *o = &s->ops[index];
    switch (o->type) {
    case STORY_OP_SEQUENCE:
        for (uint32_t k = 0; k < s->op_count; k++)
            if (s->ops[k].type == STORY_OP_SEQ_EVENT && s->ops[k].a == (int)index) story_fire(s, k, 0);
        return;
    case STORY_OP_FINISH:
        if (o->a >= 0 && o->b >= 0) story_fire(s, (uint32_t)o->a, (uint32_t)o->b);
        return;
    case STORY_OP_LOADED: case STORY_OP_SEQ_EVENT: case STORY_OP_COMMAND:
        return;
    case STORY_OP_OPEN_MESSAGE: {
        int first = -1, count = 0;
        for (uint32_t p = 0; p < s->page_count; p++)
            if ((int)s->pages[p].group == o->a) { if (first < 0) first = (int)p; count++; }
        if (first >= 0) {
            message_open(ctx->message, ctx->mixer, ctx->pages, first, count);
            s->message_group = o->a;
            s->message_first = first;
        }
        break;
    }
    case STORY_OP_CLOSE_MESSAGE:
        if (o->a >= 0 && o->a == s->message_group && message_active(ctx->message)) message_stop(ctx->message);
        break;
    case STORY_OP_MODIFY:
        for (uint32_t k = 0; k < o->target_count; k++) {
            const int a = story_target(s, o, k);
            if (a < 0 || a >= STORY_ACTORS) continue;
            if (o->b == 1) s->actor[a].flag = 1;
            if (o->b == 2) s->actor[a].change_lr = 1;
        }
        break;
    case STORY_OP_CAM_INTERP:
        if (input != 0) break;
        s->view_from = story_current_view(s);
        if (s->view_camera < 0) s->view_from = s->camera_live[o->a >= 0 ? o->a : 0];
        if (o->a >= 0) s->view_camera = o->a;
        s->view_blend = o->f[0];
        s->view_elapsed = 0;
        s->op_active[index] = 1;
        s->op_time[index] = 0;
        story_fire(s, index, 0);
        return;
    case STORY_OP_INTERP:
        for (int k = o->a; k < o->a + o->b; k++) {
            if (input == 0) {
                if (s->interp_time[k] >= s->interps[k].length) s->interp_time[k] = 0;
                if (!s->interp_playing[k]) s->interp_initial[k] = s->camera_live[s->interps[k].camera];
                s->interp_playing[k] = 1;
            } else if (input == 2 || input == 3) {
                s->interp_playing[k] = 0;
            }
        }
        s->op_active[index] = input == 0 && o->b > 0;
        return;
    case STORY_OP_FADE:
        s->fade_from = s->fade;
        s->fade_to = o->f[0];
        s->fade_time = o->f[1];
        s->fade_elapsed = 0;
        s->fade_audio = o->c;
        s->op_active[index] = 1;
        s->op_time[index] = 0;
        break;
    case STORY_OP_DELAY:
        if (input == 1) { s->op_active[index] = 0; return; }
        if (input == 2) { s->op_active[index] = !s->op_active[index] ? 0 : 2; return; }
        if (s->op_active[index] != 2) s->op_time[index] = 0;
        s->op_active[index] = 1;
        return;
    case STORY_OP_SOUND: {
        const int cue = o->name[0] ? audio_find_cue(ctx->bank, o->name) : -1;
        if (input == 1) {
            if (cue >= 0) audio_stop_cue(ctx->mixer, cue);
            s->op_active[index] = 0;
            story_fire(s, index, 2);
            return;
        }
        /* 'Finished' follows the cue's longest layer; looping cues never finish. */
        float length = 0;
        int looping = 0;
        if (cue >= 0) {
            audio_play(ctx->mixer, cue, (o->f[2] > 0 ? o->f[2] : 1) * story_audio_scale(s, o->c));
            const AudioCue *c = &ctx->bank->cues[cue];
            for (uint32_t v = 0; v < c->variant_count && v < 1; v++)
                for (uint32_t l = 0; l < c->variants[v].layer_count; l++) {
                    const AudioLayer *layer = &c->variants[v].layers[l];
                    looping |= layer->loop != 0;
                    if (layer->wave >= 0 && (uint32_t)layer->wave < ctx->bank->wave_count)
                        length = fmaxf(length, audio_language_wave(&ctx->bank->waves[layer->wave], audio_language_get())->duration /
                                                   fmaxf(layer->pitch_min, .1f));
                }
        }
        story_fire(s, index, 0);
        if (!looping) {
            s->op_active[index] = 1;
            s->op_time[index] = 0;
            s->op_limit[index] = length;
        }
        return;
    }
    case STORY_OP_MUSIC: {
        const AudioBank *track = ctx->tracks ? &ctx->tracks[o->a] : NULL;
        if (track && track->music_count) audio_play_music_from(ctx->mixer, track, 0);
        break;
    }
    case STORY_OP_DESTROY:
        for (uint32_t k = 0; k < o->target_count; k++) {
            const int a = story_target(s, o, k);
            if (a >= 0 && a < STORY_ACTORS) s->actor[a].destroyed = 1;
            else if (a >= STORY_PROP_BASE && a < STORY_PROP_BASE + (int)s->prop_count) s->prop_destroyed[a - STORY_PROP_BASE] = 1;
        }
        break;
    case STORY_OP_TELEPORT:
        for (uint32_t k = 0; k < o->target_count; k++) {
            const int a = story_target(s, o, k);
            if (a < 0 || a >= STORY_ACTORS) continue;
            s->actor[a].pos[0] = o->f[0];
            s->actor[a].pos[1] = o->f[1];
            s->actor[a].pos[2] = o->f[2] - s->defs[a].height;
        }
        break;
    case STORY_OP_TOGGLE_HIDDEN: case STORY_OP_TOGGLE:
        /* ToggleHidden inputs hide / show / toggle; Toggle (emitters) turn on / off / toggle. */
        for (uint32_t k = 0; k < o->target_count; k++) {
            const int a = story_target(s, o, k);
            int *shown = NULL, prop_shown = 0;
            if (a >= 0 && a < STORY_ACTORS && o->type == STORY_OP_TOGGLE_HIDDEN) shown = &s->actor[a].visible;
            else if (a >= STORY_PROP_BASE && a < STORY_PROP_BASE + (int)s->prop_count) {
                prop_shown = !s->prop_hidden[a - STORY_PROP_BASE];
                shown = &prop_shown;
            }
            if (!shown) continue;
            const int show = o->type == STORY_OP_TOGGLE_HIDDEN ? input == 1 : input == 0;
            *shown = input == 2 ? !*shown : show;
            if (shown == &prop_shown) s->prop_hidden[a - STORY_PROP_BASE] = (uint8_t)!prop_shown;
        }
        break;
    case STORY_OP_SET_OBJECT:
        for (uint32_t k = 0; k < o->target_count; k++)
            s->vars[s->targets[o->target_first + k]] = o->b >= 0 ? s->vars[o->b] : o->c;
        break;
    case STORY_OP_VOLUME:
        story_ramp_start(&s->volume[o->a < 0 ? STORY_SOUND_CLASSES : o->a], s->time, o->f[1], o->f[0]);
        break;
    case STORY_OP_PICTURE_COMMAND:
        s->run_first = (uint32_t)o->a;
        s->run_count = (uint32_t)o->b;
        s->run_next = 0;
        s->run_start = s->time;
        break;
    case STORY_OP_SET_BOOL:
        if (o->a >= 0) s->vars[o->a] = o->b;
        break;
    case STORY_OP_COMPARE_BOOL:
        story_fire(s, index, o->a >= 0 && s->vars[o->a] ? 0 : 1);
        return;
    case STORY_OP_SET_INT:
        if (o->a >= 0) s->vars[o->a] = o->b >= 0 ? s->vars[o->b] : 0;
        break;
    case STORY_OP_ADD_INT:
        if (o->c >= 0) s->vars[o->c] = (o->a >= 0 ? s->vars[o->a] : 0) + (o->b >= 0 ? s->vars[o->b] : 0);
        break;
    case STORY_OP_COMPARE_INT: {
        const int32_t a = o->a >= 0 ? s->vars[o->a] : 0, b = o->b >= 0 ? s->vars[o->b] : 0;
        const int holds[5] = {a <= b, a > b, a == b, a < b, a >= b};
        for (int code = 0; code < 5; code++) if (holds[code]) story_fire(s, index, (uint32_t)code);
        return;
    }
    case STORY_OP_INVOKE_END:
        /* DemoFrame's 'End' plays its out animation, then fires DemoFrameOutEnd. */
        s->end_timer = .5f;
        break;
    case STORY_OP_FINISH_SCENE:
        s->finished = 1;
        break;
    case STORY_OP_MOVIE:
        if (o->c == 1) {
            /* The held picture: shown until its own commands hide it. */
            s->picture_visible = 1;
            s->picture_open = s->time;
            break;
        }
        for (uint32_t k = 0; k < s->op_count && s->pending_count < STORY_PENDING; k++)
            if (s->ops[k].type == STORY_OP_COMMAND && s->ops[k].c == 3)
                s->pending[s->pending_count++] = (StoryPending){(uint16_t)k, STORY_FIRE_INPUT, .5f};
        break;
    default:
        break;
    }
    story_fire(s, index, 0);
}

static inline void story_drain(StoryScript *s, const StoryContext *ctx) {
    for (int guard = 0; s->queue_head != s->queue_tail && guard < 4096; guard++) {
        const uint16_t op = s->queue_op[s->queue_head];
        const uint8_t input = s->queue_input[s->queue_head];
        s->queue_head = (s->queue_head + 1) % STORY_QUEUE;
        story_activate(s, ctx, op, input);
    }
}

static inline void story_start(StoryScript *s) {
    s->time = s->end_timer = s->idle = 0;
    s->started = s->finished = 0;
    s->queue_head = s->queue_tail = s->pending_count = 0;
    s->view_camera = -1;
    s->view_blend = s->view_elapsed = 0;
    s->fade = s->fade_from = s->fade_to = 0;
    s->fade_time = s->fade_elapsed = 0;
    s->fade_audio = 0;
    for (int k = 0; k <= STORY_SOUND_CLASSES; k++) {
        s->volume[k] = (StoryRamp){1, 1, 1, 0, 0};
        s->sound_scale[k] = 1;
    }
    s->music_gain = -1;
    s->picture_visible = 0;
    s->picture_open = 0;
    s->picture_black = (StoryRamp){0};
    s->run_first = s->run_count = s->run_next = 0;
    s->run_start = 0;
    for (uint32_t k = 0; k < s->prop_count; k++) {
        s->prop_hidden[k] = (uint8_t)!!s->props[k].off;
        s->prop_destroyed[k] = 0;
    }
    s->message_group = s->message_first = -1;
    memcpy(s->vars, s->initial_vars, s->var_count * sizeof(*s->vars));
    memset(s->op_active, 0, s->op_count);
    memset(s->interp_playing, 0, s->interp_count);
    for (uint32_t k = 0; k < s->interp_count; k++) s->interp_time[k] = 0;
    for (uint32_t c = 0; c < s->camera_count; c++) {
        memcpy(s->camera_live[c].pos, s->cameras[c].pos, sizeof(s->camera_live[c].pos));
        memcpy(s->camera_live[c].rot, s->cameras[c].rot, sizeof(s->camera_live[c].rot));
        s->camera_live[c].fov = s->cameras[c].fov;
    }
    for (int a = 0; a < STORY_ACTORS; a++) {
        StoryActor *actor = &s->actor[a];
        const StoryActorDef *d = &s->defs[a];
        memset(actor, 0, sizeof(*actor));
        memcpy(actor->pos, d->pos, sizeof(actor->pos));
        actor->action = -1;
        actor->right = !!(d->flags & 2);
        actor->flag = !!(d->flags & 4);
        actor->facial_seg = -1;
        if (d->present && d->action_count) {
            const StoryAction *x = &s->actions[d->action_first];
            actor->flow = (StoryFlow){x->seg_first, x->seg_count, 0};
        }
    }
}

/* One frame: message events from the caller's message_update, delays, latent actions, demo pawns, cameras. */
static inline void story_update(StoryScript *s, const StoryContext *ctx, float dt) {
    if (!s->started) {
        s->started = 1;
        for (uint32_t k = 0; k < s->op_count; k++) if (s->ops[k].type == STORY_OP_LOADED) story_fire(s, k, 0);
    }
    s->time += dt;
    if (ctx->message->end_page >= 0 && s->message_group >= 0)
        story_fire_type(s, STORY_OP_COMMAND, s->message_group, ctx->message->end_page - s->message_first, 0);
    if (ctx->message->ended && s->message_group >= 0) story_fire_type(s, STORY_OP_COMMAND, s->message_group, -1, 0);
    for (int k = 0; k < s->pending_count;) {
        s->pending[k].delay -= dt;
        if (s->pending[k].delay > 0) { k++; continue; }
        if (s->pending[k].input == STORY_FIRE_INPUT) story_fire(s, s->pending[k].op, 0);
        else story_push(s, s->pending[k].op, s->pending[k].input);
        s->pending[k] = s->pending[--s->pending_count];
    }
    if (s->end_timer > 0 && (s->end_timer -= dt) <= 0) {
        for (uint32_t k = 0; k < s->op_count; k++)
            if (s->ops[k].type == STORY_OP_COMMAND && s->ops[k].c == 1) story_fire(s, k, 0);
    }
    /* The held picture's command steps: its black fades, visibility and the FS commands they send. */
    while (s->run_next < s->run_count && s->steps[s->run_first + s->run_next].time <= s->time - s->run_start) {
        const StoryStep *step = &s->steps[s->run_first + s->run_next++];
        if (step->kind == STORY_STEP_BLACK)
            story_ramp_start(&s->picture_black, s->run_start + step->time, step->value, step->duration);
        else if (step->kind == STORY_STEP_VISIBLE) s->picture_visible = step->value != 0;
        else
            for (uint32_t k = 0; k < s->op_count; k++)
                if (s->ops[k].type == STORY_OP_COMMAND && s->ops[k].c == 4 && !strcmp(s->ops[k].name, step->name))
                    story_fire(s, k, 0);
    }
    story_ramp_update(&s->picture_black, s->time);
    for (int k = 0; k <= STORY_SOUND_CLASSES; k++) story_ramp_update(&s->volume[k], s->time);
    story_audio_apply(s, ctx, s->music_gain < 0);
    s->view_elapsed += dt;
    for (uint32_t k = 0; k < s->interp_count; k++) {
        if (!s->interp_playing[k]) continue;
        const StoryInterp *x = &s->interps[k];
        s->interp_time[k] += dt * (x->rate > 0 ? x->rate : 1);
        if (s->interp_time[k] >= x->length && x->loop) s->interp_time[k] = fmodf(s->interp_time[k], fmaxf(x->length, 1e-3f));
        story_interp_apply(s, k);
        if (s->interp_time[k] >= x->length) s->interp_playing[k] = 0;
    }
    int busy = s->pending_count > 0 || s->end_timer > 0 || message_active(ctx->message) || s->run_next < s->run_count;
    for (uint32_t k = 0; k < s->op_count; k++) {
        if (s->op_active[k] != 1) continue;
        const StoryOp *o = &s->ops[k];
        s->op_time[k] += dt;
        busy = 1;
        if (o->type == STORY_OP_DELAY && s->op_time[k] >= o->f[0]) {
            s->op_active[k] = 0;
            story_fire(s, k, 0);
        } else if (o->type == STORY_OP_FADE && s->op_time[k] >= o->f[1]) {
            s->op_active[k] = 0;
            story_fire(s, k, 1);
        } else if (o->type == STORY_OP_CAM_INTERP && s->op_time[k] >= o->f[0]) {
            s->op_active[k] = 0;
            story_fire(s, k, 1);
        } else if (o->type == STORY_OP_SOUND && s->op_time[k] >= s->op_limit[k]) {
            s->op_active[k] = 0;
            story_fire(s, k, 1);
        } else if (o->type == STORY_OP_INTERP) {
            int playing = 0;
            for (int i = o->a; i < o->a + o->b; i++) playing |= s->interp_playing[i];
            if (!playing) { s->op_active[k] = 0; story_fire(s, k, 0); }
        }
    }
    story_drain(s, ctx);
    /* After this frame's Kismet, as UE3's camera fade: LevelLoaded's 1 ms cut to black covers the first frame. */
    if (s->fade_elapsed < s->fade_time) {
        s->fade_elapsed += dt;
        const float u = fminf(s->fade_elapsed / s->fade_time, 1);
        s->fade = s->fade_from + (s->fade_to - s->fade_from) * u;
    } else {
        s->fade = s->fade_to;
    }
    story_actors_update(s, dt);
    /* A graph that stops without reaching its ConsoleCommand still ends once nothing is left to run. */
    s->idle = busy || s->queue_head != s->queue_tail ? 0 : s->idle + dt;
    if (s->idle > 3 || s->time > 900) s->finished = 1;
}

static inline Camera story_camera(const StoryScript *s, float *projection) {
    const StoryView view = story_current_view(s);
    Camera camera;
    memset(&camera, 0, sizeof(camera));
    memcpy(camera.pos, view.pos, sizeof(camera.pos));
    camera.pitch = view.rot[0];
    camera.yaw = view.rot[1];
    camera.roll = -view.rot[2];
    *projection = 1.0f / tanf(fmaxf(view.fov, 1) * 3.14159265f / 360.0f);
    return camera;
}

static inline int story_actor_visible(const StoryScript *s, int index) {
    const StoryActor *a = &s->actor[index];
    return s->defs[index].present && a->visible && !a->destroyed;
}

/* The SceneCapture camera (exported after the CameraActors, pad = 1 + screen prop + 1) or -1; *prop = its screen. */
static inline int story_capture(const StoryScript *s, int *prop) {
    for (uint32_t k = 0; k < s->camera_count; k++) {
        if (!s->cameras[k].pad) continue;
        *prop = s->cameras[k].pad >= 2 ? (int)s->cameras[k].pad - 2 : -1;
        return (int)k;
    }
    *prop = -1;
    return -1;
}

static inline float story_capture_camera(const StoryScript *s, int index, Camera *camera) {
    const StoryCamera *c = &s->cameras[index];
    memset(camera, 0, sizeof(*camera));
    memcpy(camera->pos, c->pos, sizeof(camera->pos));
    camera->pitch = c->rot[0];
    camera->yaw = c->rot[1];
    camera->roll = -c->rot[2];
    return 1.0f / tanf(fmaxf(c->fov, 1) * 3.14159265f / 360.0f);
}

static inline int story_actor_mirrored(const StoryScript *s, int index) {
    return (s->defs[index].flags & 1) && !s->actor[index].right;
}

/* The prop with that Kismet variable name, -1 = none. */
static inline int story_prop_find(const StoryScript *s, const char *name) {
    for (uint32_t k = 0; k < s->prop_count; k++) if (!strcmp(s->props[k].name, name)) return (int)k;
    return -1;
}

static inline int story_prop_shown(const StoryScript *s, int prop) {
    return prop >= 0 && (uint32_t)prop < s->prop_count && !s->prop_hidden[prop] && !s->prop_destroyed[prop];
}

/* Hides the room's movers named like the props the script hides, turns off or destroyed (toggled emitters are
   exported as their mesh). */
static inline void story_props_apply(const StoryScript *s, Level *room) {
    if (!room->mover_state) return;
    for (uint32_t k = 0; k < s->prop_count; k++) {
        const int mover = level_mover_find(room, s->props[k].name);
        if (mover >= 0) room->mover_state[mover].hidden = !story_prop_shown(s, (int)k);
    }
}

static inline int story_seg_clip(const StoryScript *s, const Character *c, uint32_t seg) {
    if (s->seg_clip[seg] == -2) s->seg_clip[seg] = character_clip(c, s->segs[seg].clip);
    return s->seg_clip[seg];
}

/* The flow's clip at `t` seconds after it started: segments play in order, the last one loops or holds. */
static inline int story_flow_layer(const StoryScript *s, const Character *c, const StoryFlow *flow, float t,
                                   AnimLayer *layer, int *seg_out, int *iteration) {
    *seg_out = -1;
    *iteration = 0;
    for (uint32_t k = 0; k < flow->count; k++) {
        const uint32_t seg = flow->first + k;
        const int clip = story_seg_clip(s, c, seg);
        if (clip < 0) continue;
        const float rate = s->segs[seg].rate > 0 ? s->segs[seg].rate : 1;
        const float length = character_clip_length(c, clip);
        const int last = k + 1 == flow->count;
        const float local = t * rate;
        if (s->segs[seg].loop || last || local < length) {
            layer->clip = clip;
            layer->loop = (int)s->segs[seg].loop;
            if (s->segs[seg].loop && length > 0) {
                *iteration = (int)(local / length);
                layer->time = local - *iteration * length;
            } else {
                layer->time = fminf(local, length);
            }
            *seg_out = (int)seg;
            return 1;
        }
        t -= length / rate;
    }
    return 0;
}

static inline void story_facial_keys(StoryScript *s, int index, uint32_t seg, float from, float to, int inclusive) {
    const StoryActorDef *d = &s->defs[index];
    for (uint32_t k = 0; k < d->facial_count; k++) {
        const StoryFacial *f = &s->facials[d->facial_first + k];
        if (strcmp(f->clip, s->segs[seg].clip)) continue;
        if (!(f->time > from || (inclusive && f->time >= from)) || f->time > to) continue;
        if (f->kind) s->actor[index].mouth = f->value;
        else s->actor[index].eye = f->value;
    }
}

/* Bone palette, model matrix and v offsets (face[0] CHAR_EYE, face[1] CHAR_MOUTH) of a demo pawn; 0 over 256 bones.
   Advances its facial keys: calling it twice at one script time is harmless. */
static inline int story_actor_skin(StoryScript *s, int index, const Character *c, float skin[256][12], float model[12],
                                   float face[2]) {
    StoryActor *a = &s->actor[index];
    const StoryActorDef *d = &s->defs[index];
    face[0] = face[1] = 0;
    if (c->bone_count > 256) return 0;
    AnimLayer to = {-1, 0, 1}, from;
    int seg = -1, iteration = 0, from_seg, from_iteration;
    if (!story_flow_layer(s, c, &a->flow, s->time - a->flow.start, &to, &seg, &iteration)) to.clip = 0;
    from = to;
    float blend = 1;
    if (a->blend_time > 0 && s->time - a->blend_start < a->blend_time &&
        story_flow_layer(s, c, &a->previous, s->time - a->previous.start, &from, &from_seg, &from_iteration))
        blend = (s->time - a->blend_start) / a->blend_time;
    if (seg >= 0) {
        if (seg != a->facial_seg || iteration != a->facial_iteration) {
            if (a->facial_seg >= 0) story_facial_keys(s, index, (uint32_t)a->facial_seg, a->facial_local, 1e9f, 0);
            story_facial_keys(s, index, (uint32_t)seg, 0, to.time, 1);
        } else {
            story_facial_keys(s, index, (uint32_t)seg, a->facial_local, to.time, 0);
        }
        a->facial_seg = seg;
        a->facial_iteration = iteration;
        a->facial_local = to.time;
    }
    character_pose(c, &from, &to, blend, NULL, 0, 0, skin);
    memset(model, 0, 12 * sizeof(float));
    if (d->flags & 1) {
        model[0] = model[8] = d->scale;
        model[4] = a->right ? d->scale : -d->scale;
    } else {
        /* MN9Pawn.Tick -> UpdateRotation: yaw 16384 facing right, 49152 left; the placed Rotation is overridden. */
        const float yaw = a->right ? 0.0f : (float)M_PI;
        const float cosine = cosf(yaw) * d->scale, sine = sinf(yaw) * d->scale;
        model[0] = cosine; model[1] = sine; model[3] = -sine; model[4] = cosine; model[8] = d->scale;
    }
    memcpy(model + 9, a->pos, 3 * sizeof(float));
    face[0] = -d->eye_vmove * a->eye;
    face[1] = -d->mouth_vmove * a->mouth;
    return 1;
}

#endif
