#ifndef MN9_STAGE_RESULT_H
#define MN9_STAGE_RESULT_H
/* The stage result screen: MN9Game ResultBasic.ResultBasic flattened by tools/export_result.py, driven like its
   ActionScript (MN9UIResult InitResult -> AddScoreElements x5, SetStageScore, SetRankFromNum):
   f0-104 window and rows (Decide skips from f26), f104 holds while the five bonuses and the total count up,
   f105-149 rank, f149 holds with the button pulsing until Decide, button 'down', fadeOut f150-169, ResultEnd.
   Values come from the stage (ResultStats, as MN9DataStore collects them) and ResultThresholdData.RTD01TutorialStage. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "enemy.h"
#include "file_io.h"
#include "message_window.h"
#include "player.h"

#define RESULT_MAX_TEXTURES 64
#define RESULT_MAX_QUADS 768
#define RESULT_FPS 60.0f
enum { RESULT_TIME, RESULT_DAMAGE, RESULT_DEFEAT, RESULT_COMBO, RESULT_AVERAGE, RESULT_ELEMENTS };
/* Slot groups in tools/export_result.py GROUPS order: the five values, their bonuses, scoreStage, scoreAll. */
enum { RESULT_GROUP_BONUS = RESULT_ELEMENTS, RESULT_GROUP_STAGE = 2 * RESULT_ELEMENTS, RESULT_GROUP_ALL, RESULT_GROUPS };
static const int result_group_slots[RESULT_GROUPS] = {6, 3, 3, 3, 5, 7, 7, 7, 7, 7, 11, 11};
#define RESULT_SLOT_RANK 77
#define RESULT_SLOT_BUTTON 78
#define RESULT_SLOTS 79
enum { RESULT_DIGIT_PLUS = 10, RESULT_DIGIT_MINUS = 11, RESULT_DIGITS = 12 };
#define RESULT_RANKS 21
#define RESULT_BUTTON_FRAMES 80
/* Root frames and the AS constants. */
#define RESULT_F_INPUT 26
#define RESULT_F_COUNT 104
#define RESULT_F_RANK 105
#define RESULT_F_RANK_END 149
#define RESULT_F_FADE 150
#define RESULT_F_END 169
#define RESULT_WAIT_FIRST 10      /* WaitTime before the first element */
#define RESULT_ADD_TIME 40        /* ADD_STAGE_SCORE_TIME (AddScore uses it too) */
#define RESULT_INTERVAL 10        /* ADD_SCORE_INTERVAL_TIME / ADD_STAGE_SCORE_WAIT_TIME_BEFORE */
#define RESULT_WAIT_RANK 30
#define RESULT_MUSIC_FADE (1.0f / 3.0f)  /* MN9UIResult.StartFadeOut */
static const int result_scoreboard_frames[6] = {34, 42, 50, 58, 66, 74};

typedef struct {
    int32_t texture;  /* ~index: additive */
    float w, h;
    MessageXform xf;
} ResultQuad;

typedef struct {
    uint32_t entries, quad_count;
    const uint32_t *ranges;
    const ResultQuad *quads;
} ResultSet;

/* v2: a label texture, its field (left edge relative to the English text, width; stage units), alignment
   (0 left, 1 right, 2 centre) and English text, for drawing the label in another language. */
#define RESULT_MAX_LABELS 16
typedef struct {
    uint32_t texture;
    float left, width;
    uint32_t align;
    char text[48];
} ResultLabel;

typedef struct {
    uint32_t texture_count, frames;
    float fps;
    LevelTexture textures[RESULT_MAX_TEXTURES];
    ResultSet root;
    const MessageXform *slot_xf;  /* [frames][RESULT_SLOTS] */
    ResultSet digits, ranks, button;
    uint32_t label_count;
    ResultLabel labels[RESULT_MAX_LABELS];
    uint8_t *blob;
} ResultAssets;

static inline void result_assets_free(ResultAssets *a) {
    free(a->blob);
    memset(a, 0, sizeof(*a));
}

static inline int result_set_load(const ResultAssets *a, ResultSet *s, const uint8_t *d, size_t size, size_t *o,
                                  uint32_t entries) {
    const uint32_t *n = msg_take(d, size, o, 4);
    if (!n || !(s->ranges = msg_take(d, size, o, (size_t)entries * 8)) ||
        !(s->quads = msg_take(d, size, o, (size_t)*n * sizeof(ResultQuad))))
        return -1;
    s->entries = entries, s->quad_count = *n;
    for (uint32_t i = 0; i < entries; i++)
        if (s->ranges[i * 2] > *n || s->ranges[i * 2 + 1] > *n - s->ranges[i * 2]) return -1;
    for (uint32_t i = 0; i < *n; i++) {
        const int32_t t = s->quads[i].texture < 0 ? ~s->quads[i].texture : s->quads[i].texture;
        if ((uint32_t)t >= a->texture_count) return -1;
    }
    return 0;
}

static inline int result_assets_load(ResultAssets *a, const char *path) {
    memset(a, 0, sizeof(*a));
    size_t size = 0, o = 0;
    uint8_t *d = file_read_all(path, &size);
    const uint32_t *h = d ? msg_take(d, size, &o, 24) : NULL;
    if (!h || memcmp(d, "MN9R", 4) || h[1] < 1 || h[1] > 2 || !h[2] || h[2] > RESULT_MAX_TEXTURES || h[3] <= RESULT_F_END ||
        h[4] != RESULT_SLOTS)
        goto fail;
    a->blob = d;
    a->texture_count = h[2], a->frames = h[3];
    memcpy(&a->fps, &h[5], 4);
    for (uint32_t i = 0; i < a->texture_count; i++) {
        const uint16_t *wh = msg_take(d, size, &o, 4);
        if (!wh) goto fail;
        const uint32_t bytes = (uint32_t)wh[0] * wh[1] * 4;
        const uint8_t *px = msg_take(d, size, &o, bytes);
        if (!px) goto fail;
        a->textures[i] = (LevelTexture){TEX_RGBA8, wh[0], wh[1], 1, bytes, px, 0};
    }
    if (result_set_load(a, &a->root, d, size, &o, a->frames) ||
        !(a->slot_xf = msg_take(d, size, &o, (size_t)a->frames * RESULT_SLOTS * sizeof(MessageXform))))
        goto fail;
    const uint32_t *n;
    if (!(n = msg_take(d, size, &o, 4)) || *n != RESULT_DIGITS || result_set_load(a, &a->digits, d, size, &o, *n) ||
        !(n = msg_take(d, size, &o, 4)) || *n != RESULT_RANKS || result_set_load(a, &a->ranks, d, size, &o, *n) ||
        !(n = msg_take(d, size, &o, 4)) || *n != RESULT_BUTTON_FRAMES ||
        result_set_load(a, &a->button, d, size, &o, *n))
        goto fail;
    if (h[1] >= 2) {
        if (!(n = msg_take(d, size, &o, 4)) || *n > RESULT_MAX_LABELS) goto fail;
        a->label_count = *n;
        for (uint32_t i = 0; i < a->label_count; i++) {
            ResultLabel *l = &a->labels[i];
            const uint8_t *rec = msg_take(d, size, &o, 20), *text;
            if (!rec) goto fail;
            uint32_t length;
            memcpy(&l->texture, rec, 4);
            memcpy(&l->left, rec + 4, 4);
            memcpy(&l->width, rec + 8, 4);
            memcpy(&l->align, rec + 12, 4);
            memcpy(&length, rec + 16, 4);
            if (l->texture >= a->texture_count || length >= sizeof(l->text) || !(text = msg_take(d, size, &o, length)))
                goto fail;
            memcpy(l->text, text, length);
            l->text[length] = 0;
        }
    }
    return 0;
fail:
    free(d);
    memset(a, 0, sizeof(*a));
    return -1;
}

/* ---- what the stage collected (MN9DataStore SetResult*) ---- */

typedef struct {
    float time;           /* seconds while Beck is controllable (bActiveChangeState) */
    int damage, kills, combo, max_combo;
    float rate_sum;       /* TotalResorptionRate (percent per absorb) */
    int absorbs;          /* ResorptionCount + BossResorptionCount */
    int last_health;
} ResultStats;

static inline void result_stats_reset(ResultStats *s, const Player *p) {
    memset(s, 0, sizeof(*s));
    s->last_health = p->health;
}

/* One absorb: Percent = (10 - TimerLevel) * 10; AddCombo only at TimerLevel 0. */
static inline void result_stats_absorb(ResultStats *s, int level) {
    s->rate_sum += (float)((10 - level) * 10);
    s->absorbs++;
    s->combo = level == 0 ? s->combo + 1 : 0;
    if (s->combo > s->max_combo) s->max_combo = s->combo;
}

/* After enemies_update; controllable: no cutscene holds Beck. */
static inline void result_stats_update(ResultStats *s, const Player *p, const Enemies *e, int controllable, float dt) {
    if (controllable) s->time += dt;
    if (p->health < s->last_health) s->damage += s->last_health - p->health;
    s->last_health = p->health;
    for (int i = 0; i < e->event_count; i++) {
        const EnemyEvent *ev = &e->events[i];
        if ((ev->type == EEV_ABSORB || ev->type == EEV_EXPLODE) && ev->enemy >= 0 && enemy_counts(&e->e[ev->enemy]))
            s->kills++;
        if (ev->type == EEV_ABSORB) result_stats_absorb(s, ev->level);
    }
}

/* ResultThresholdData.RTD01TutorialStage: first matching row wins. */
typedef struct {
    float limit;
    int bonus;
} ResultThreshold;
static const ResultThreshold result_time_bonus[] = {{180, 10000}, {185, 8000}, {190, 7000}, {195, 6000}, {200, 5000},
                                                    {205, 4500},  {210, 4000}, {215, 3500}, {220, 3000}, {225, 2500},
                                                    {230, 2000},  {235, 1500}, {240, 1000}};
static const ResultThreshold result_damage_bonus[] = {{0, 10000}, {5, 8000},  {10, 7000}, {15, 5000},
                                                      {20, 3000}, {25, 2000}, {30, 1000}};
static const ResultThreshold result_kill_bonus[] = {{52, 10000}, {51, 8000}, {50, 7000}, {49, 6000},
                                                    {48, 5000},  {47, 4000}, {46, 3000}, {45, 2000},
                                                    {44, 1500},  {43, 1000}, {42, 500}};
static const ResultThreshold result_combo_bonus[] = {{35, 20000}, {30, 12000}, {25, 6000}, {20, 3000}, {19, 2500},
                                                     {18, 2000},  {17, 1500},  {16, 1000}, {15, 500}};
static const ResultThreshold result_average_bonus[] = {{100, 20000}, {95, 15000}, {90, 10000}, {85, 9000},
                                                       {80, 8000},   {70, 7000},  {60, 1000},  {50, 500}};

/* Values and limits compared as integers * 100 (Time and Average are fractional). */
static inline int result_bonus(const ResultThreshold *t, int n, float value, int high) {
    const long v = lroundf(floorf(value * 100.0f));
    for (int i = 0; i < n; i++) {
        const long l = lroundf(t[i].limit * 100.0f);
        if (high ? v >= l : v <= l) return t[i].bonus;
    }
    return 0;
}

/* Rank table: >= 64500 S, 35250 A, 24250 B, 10500 C, else D (SetRankFromNum numbers 1 / 4 / 7 / 10 / 13). */
static inline int result_rank_number(long score) {
    return score >= 64500 ? 1 : score >= 35250 ? 4 : score >= 24250 ? 7 : score >= 10500 ? 10 : 13;
}

/* Another stage's ResultThresholdData (stage.bin): time, damage, kill, combo, average, rank tables. */
enum { RESULT_TABLE_RANK = RESULT_ELEMENTS, RESULT_TABLES };
#define RESULT_TABLE_ROWS 16
typedef struct {
    int count;
    ResultThreshold row[RESULT_TABLE_ROWS];
} ResultTable;
typedef struct {
    ResultTable table[RESULT_TABLES];
} ResultThresholds;

/* Time and Damage reward low values, the rest high ones (the Tutorial tables above). */
static inline int result_table_bonus(const ResultThresholds *t, int table, float value) {
    return result_bonus(t->table[table].row, t->table[table].count, value,
                        table != RESULT_TIME && table != RESULT_DAMAGE);
}

static inline int result_table_rank(const ResultThresholds *t, long score) {
    const ResultTable *r = &t->table[RESULT_TABLE_RANK];
    for (int i = 0; i < r->count; i++)
        if (score >= (long)r->row[i].limit) return r->row[i].bonus;
    return 13;
}

/* ---- the screen ---- */

enum { RESULT_STATE_OPEN, RESULT_STATE_SKIPPABLE, RESULT_STATE_NEXT, RESULT_STATE_DOWN, RESULT_STATE_FADE,
       RESULT_STATE_DONE };
enum { RESULT_COUNT_WAIT, RESULT_COUNT_ADD, RESULT_COUNT_STAGE, RESULT_COUNT_RANK_WAIT, RESULT_COUNT_DONE };

typedef struct {
    int active, state;
    float value[RESULT_ELEMENTS];
    int bonus[RESULT_ELEMENTS], stage_score, total_bonus, rank;
    int shown_bonus[RESULT_ELEMENTS], shown_stage;
    int frame, button_frame;   /* root frame, buttonNext frame */
    int count_phase, count_index, count_tick, count_time;
    float tick_accum, music_gain;
    const AudioBank *bank;
    int cue_scoreboard, cue_counter, cue_rank, cue_decide;
} ResultScreen;

static inline void result_play(AudioMixer *mixer, int cue) {
    if (mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

/* PlaySECounter / StopSECounter (a loop). */
static inline void result_counter(const ResultScreen *r, AudioMixer *mixer, int on) {
    if (!mixer || r->cue_counter < 0) return;
    if (on) audio_play(mixer, r->cue_counter, 1.0f);
    else audio_stop_cue(mixer, r->cue_counter);
}

/* InitResult: values, bonuses, rank; PlayBGMResult. thresholds NULL: the Tutorial's. */
static inline void result_open(ResultScreen *r, const AudioBank *bank, AudioMixer *mixer, const ResultStats *s,
                               int stage_score, const ResultThresholds *thresholds) {
    memset(r, 0, sizeof(*r));
    r->active = 1;
    r->bank = bank;
    r->cue_scoreboard = bank ? audio_find_cue(bank, "result_scoreboard") : -1;
    r->cue_counter = bank ? audio_find_cue(bank, "result_counter") : -1;
    r->cue_rank = bank ? audio_find_cue(bank, "result_rank") : -1;
    r->cue_decide = bank ? audio_find_cue(bank, "sys_select") : -1;
    r->value[RESULT_TIME] = s->time;
    r->value[RESULT_DAMAGE] = (float)s->damage;
    r->value[RESULT_DEFEAT] = (float)s->kills;
    r->value[RESULT_COMBO] = (float)s->max_combo;
    r->value[RESULT_AVERAGE] = s->absorbs ? s->rate_sum / (float)s->absorbs : 0.0f;
    r->bonus[RESULT_TIME] = result_bonus(result_time_bonus, 13, s->time, 0);
    r->bonus[RESULT_DAMAGE] = result_bonus(result_damage_bonus, 7, (float)s->damage, 0);
    r->bonus[RESULT_DEFEAT] = result_bonus(result_kill_bonus, 11, (float)s->kills, 1);
    r->bonus[RESULT_COMBO] = result_bonus(result_combo_bonus, 9, (float)s->max_combo, 1);
    r->bonus[RESULT_AVERAGE] = result_bonus(result_average_bonus, 8, r->value[RESULT_AVERAGE], 1);
    if (thresholds)
        for (int i = 0; i < RESULT_ELEMENTS; i++) r->bonus[i] = result_table_bonus(thresholds, i, r->value[i]);
    r->stage_score = stage_score < 0 ? 0 : stage_score > 99999 ? 99999 : stage_score;
    for (int i = 0; i < RESULT_ELEMENTS; i++) r->total_bonus += r->bonus[i];
    r->rank = thresholds ? result_table_rank(thresholds, (long)r->stage_score + r->total_bonus)
                         : result_rank_number((long)r->stage_score + r->total_bonus);
    r->count_time = RESULT_WAIT_FIRST;
    r->music_gain = 1.0f;
    if (mixer && bank) {
        audio_music_gain(mixer, 1.0f);
        audio_play_music_from(mixer, bank, audio_find_music(bank, "result"));
    }
}

static inline int result_done(const ResultScreen *r) { return r->state == RESULT_STATE_DONE; }

/* Skip: SetAllScore + gotoAndStop("rankEnd"); the f149 script hands over to the button. */
static inline void result_finish_count(ResultScreen *r, AudioMixer *mixer) {
    for (int i = 0; i < RESULT_ELEMENTS; i++) r->shown_bonus[i] = r->bonus[i];
    r->shown_stage = r->stage_score + r->total_bonus;
    r->count_phase = RESULT_COUNT_DONE;
    r->frame = RESULT_F_RANK_END;
    result_counter(r, mixer, 0);
}

/* One 60 fps tick of UpdateResult (WaitTime / AddScore / AddStageScore) while the root holds f104. */
static inline void result_count_tick(ResultScreen *r, AudioMixer *mixer) {
    r->count_tick++;
    switch (r->count_phase) {
    case RESULT_COUNT_WAIT:
        if (r->count_tick < r->count_time) return;
        r->count_tick = 0;
        if (r->count_index < RESULT_ELEMENTS) {
            if (r->bonus[r->count_index] > 0) result_counter(r, mixer, 1);
            r->count_phase = RESULT_COUNT_ADD, r->count_time = RESULT_ADD_TIME;
        } else {
            if (r->total_bonus > 0) result_counter(r, mixer, 1);
            r->count_phase = RESULT_COUNT_STAGE, r->count_time = RESULT_ADD_TIME;
        }
        return;
    case RESULT_COUNT_ADD: {
        const int i = r->count_index, b = r->bonus[i];
        if (r->count_tick < r->count_time) {
            r->shown_bonus[i] = (int)floorf((float)b * (float)r->count_tick / (float)r->count_time);
            return;
        }
        result_counter(r, mixer, 0);
        r->shown_bonus[i] = b;
        r->count_index++;
        r->count_phase = RESULT_COUNT_WAIT, r->count_time = RESULT_INTERVAL, r->count_tick = 0;
        return;
    }
    case RESULT_COUNT_STAGE:
        if (r->count_tick < r->count_time) {
            r->shown_stage = r->stage_score + (int)floorf((float)r->total_bonus * (float)r->count_tick / r->count_time);
            return;
        }
        result_counter(r, mixer, 0);
        r->shown_stage = r->stage_score + r->total_bonus;
        r->count_phase = RESULT_COUNT_RANK_WAIT, r->count_time = RESULT_WAIT_RANK, r->count_tick = 0;
        return;
    case RESULT_COUNT_RANK_WAIT:
        if (r->count_tick < r->count_time) return;
        r->count_phase = RESULT_COUNT_DONE;
        r->frame = RESULT_F_RANK;
        result_play(mixer, r->cue_rank);
        return;
    default:
        return;
    }
}

static inline void result_tick(ResultScreen *r, AudioMixer *mixer) {
    switch (r->state) {
    case RESULT_STATE_OPEN:
    case RESULT_STATE_SKIPPABLE:
        if (r->button_frame < 9) r->button_frame++;  /* 'disabled' plays once and stops on frame 9 */
        if (r->frame < RESULT_F_COUNT) {
            r->frame++;
            for (int k = 0; k < 6; k++)
                if (r->frame == result_scoreboard_frames[k]) result_play(mixer, r->cue_scoreboard);
            if (r->frame == RESULT_F_INPUT) r->state = RESULT_STATE_SKIPPABLE;
        } else if (r->frame == RESULT_F_COUNT && r->count_phase != RESULT_COUNT_DONE) {
            result_count_tick(r, mixer);
        } else if (r->frame < RESULT_F_RANK_END) {
            r->frame++;
        }
        if (r->frame == RESULT_F_RANK_END) {  /* RequestStartPopUpRank -> NotifyEndPopUpRank -> NextEnable */
            r->state = RESULT_STATE_NEXT;
            r->button_frame = 10;
        }
        break;
    case RESULT_STATE_NEXT:
        r->button_frame = r->button_frame >= 68 ? 10 : r->button_frame + 1;
        break;
    case RESULT_STATE_DOWN:
        if (++r->button_frame >= 79) {  /* FSCommand StartFadeout, root gotoAndPlay("fadeOut") */
            r->state = RESULT_STATE_FADE;
            r->frame = RESULT_F_FADE;
        }
        break;
    case RESULT_STATE_FADE:
        r->music_gain = fmaxf(0.0f, r->music_gain - 1.0f / (RESULT_FPS * RESULT_MUSIC_FADE));
        if (mixer) audio_music_gain(mixer, r->music_gain);
        if (++r->frame >= RESULT_F_END) r->state = RESULT_STATE_DONE;  /* ResultEnd -> GoBack */
        break;
    default:
        break;
    }
}

/* decide: this frame's Decide press (EBK_ButtonB / Enter). */
static inline void result_update(ResultScreen *r, AudioMixer *mixer, int decide, float dt) {
    if (!r->active || r->state == RESULT_STATE_DONE) return;
    if (decide && r->state == RESULT_STATE_SKIPPABLE) {
        result_finish_count(r, mixer);
        result_play(mixer, r->cue_decide);
        r->state = RESULT_STATE_NEXT;
        r->button_frame = 10;
    } else if (decide && r->state == RESULT_STATE_NEXT) {
        r->state = RESULT_STATE_DOWN;
        r->button_frame = 70;
        result_play(mixer, r->cue_decide);
    }
    for (r->tick_accum += dt; r->tick_accum >= 1.0f / RESULT_FPS; r->tick_accum -= 1.0f / RESULT_FPS)
        result_tick(r, mixer);
}

/* ---- quads ---- */

static inline int result_emit(const ResultQuad *q, const MessageXform *parent, MessageQuad *out) {
    MessageXform x;
    msg_xform_mul(parent, &q->xf, &x);
    if (x.mul[3] <= 0.0f) return 0;
    const float c[4][2] = {{0, 0}, {q->w, 0}, {q->w, q->h}, {0, q->h}};
    out->texture = q->texture;
    for (int k = 0; k < 4; k++) {
        out->corners[k][0] = x.m[0] * c[k][0] + x.m[2] * c[k][1] + x.m[4];
        out->corners[k][1] = x.m[1] * c[k][0] + x.m[3] * c[k][1] + x.m[5];
    }
    out->uv[0] = out->uv[1] = 0.0f;
    out->uv[2] = out->uv[3] = 1.0f;
    for (int k = 0; k < 4; k++) out->mul[k] = fminf(fmaxf(x.mul[k], 0.0f), 1.0f);
    for (int k = 0; k < 3; k++) out->add[k] = fminf(fmaxf(x.add[k], 0.0f), 1.0f);
    return 1;
}

/* The label drawn by texture `texture`, when the selected language translates it. */
static inline const ResultLabel *result_label(const ResultAssets *a, int32_t texture) {
    if (!g_language.selected || texture < 0) return NULL;
    for (uint32_t i = 0; i < a->label_count; i++)
        if (a->labels[i].texture == (uint32_t)texture && language_lookup(a->labels[i].text, strlen(a->labels[i].text), NULL))
            return &a->labels[i];
    return NULL;
}

static inline int result_set_quads(const ResultAssets *a, const ResultSet *s, uint32_t entry, const MessageXform *parent,
                                   MessageQuad *out, int n, int max) {
    if (entry >= s->entries) return n;
    const uint32_t *r = &s->ranges[entry * 2];
    for (uint32_t q = 0; q < r[1] && n < max; q++)
        if (!result_label(a, s->quads[r[0] + q].texture)) n += result_emit(&s->quads[r[0] + q], parent, &out[n]);
    return n;
}

/* A translated label in the message font, laid out in its field and moved like the English label quad q. */
static inline int result_label_emit(const MessageAssets *m, const ResultLabel *l, const ResultQuad *q,
                                    const MessageXform *parent, MessageQuad *out, int max) {
    MessageXform x;
    msg_xform_mul(parent, &q->xf, &x);
    if (x.mul[3] <= 0.0f || max <= 0) return 0;
    const MessageField field = {0, 0, 100000, 0, 0};
    const int count = msg_text_quads(m, &field, l->text, out, 0, max);
    float width = 0.0f;
    for (int i = 0; i < count; i++) width = fmaxf(width, out[i].corners[1][0]);
    if (!count || width <= 0.0f || !m->fonts[0].cell) return 0;
    const float k = q->h / (float)m->fonts[0].cell;  /* stage units per glyph pixel: the English label's line height */
    const float squeeze = l->width > 0.0f && width * k > l->width ? l->width / (width * k) : 1.0f;
    const float drawn = width * k * squeeze;
    const float left = l->left + (l->align == 2 ? (l->width - drawn) * 0.5f : l->align == 1 ? l->width - drawn : 0.0f);
    for (int i = 0; i < count; i++) {
        for (int c = 0; c < 4; c++) {
            const float lx = left + out[i].corners[c][0] * k * squeeze, ly = out[i].corners[c][1] * k;
            out[i].corners[c][0] = x.m[0] * lx + x.m[2] * ly + x.m[4];
            out[i].corners[c][1] = x.m[1] * lx + x.m[3] * ly + x.m[5];
        }
        for (int c = 0; c < 4; c++) out[i].mul[c] *= fminf(fmaxf(x.mul[c], 0.0f), 1.0f);
        for (int c = 0; c < 3; c++) out[i].add[c] = fminf(fmaxf(x.add[c], 0.0f), 1.0f);
    }
    return count;
}

static inline int result_label_set(const ResultAssets *a, const ResultSet *s, uint32_t entry, const MessageXform *parent,
                                   const MessageAssets *m, MessageQuad *out, int n, int max) {
    if (entry >= s->entries) return n;
    const uint32_t *r = &s->ranges[entry * 2];
    for (uint32_t q = 0; q < r[1] && n < max; q++) {
        const ResultLabel *l = result_label(a, s->quads[r[0] + q].texture);
        if (l) n += result_label_emit(m, l, &s->quads[r[0] + q], parent, &out[n], max - n);
    }
    return n;
}

/* The labels result_quads leaves out because the selected language translates them; draw with the message textures. */
static inline int result_label_quads(const ResultAssets *a, const ResultScreen *r, const MessageAssets *m,
                                     MessageQuad *out, int max) {
    if (!r->active || !a->frames || !m || !m->font_count || !a->label_count || !g_language.selected) return 0;
    const uint32_t f = (uint32_t)r->frame < a->frames ? (uint32_t)r->frame : a->frames - 1;
    static const MessageXform identity = {{1, 0, 0, 1, 0, 0}, {1, 1, 1, 1}, {0, 0, 0}};
    const int n = result_label_set(a, &a->root, f, &identity, m, out, 0, max);
    return result_label_set(a, &a->button, (uint32_t)r->button_frame, &a->slot_xf[f * RESULT_SLOTS + RESULT_SLOT_BUTTON],
                            m, out, n, max);
}

/* SetNumToScoreClass: digit per slot (slot 0 = scoreCount01, the ones), -1 = hidden. */
static inline void result_number(int value, int slots, int fill, int *digits) {
    unsigned v = value < 0 ? 0u : (unsigned)value;
    for (int i = 0; i < slots; i++, v /= 10) digits[i] = (i == 0 || v > 0 || fill) ? (int)(v % 10) : -1;
}

/* SetNumToTimeClass(t, true): MM:SS:cc, every slot shown. */
static inline void result_time_digits(float t, int *digits) {
    int cs = (int)floorf(t * 100.0f) % 100, s = (int)fmodf(floorf(t), 60.0f), m = (int)floorf(t / 60.0f);
    if (m > 59) m = 59, s = 59, cs = 99;
    const int v[6] = {cs % 10, cs / 10, s % 10, s / 10, m % 10, m / 10};
    memcpy(digits, v, sizeof(v));
}

static inline int result_quads(const ResultAssets *a, const ResultScreen *r, MessageQuad *out, int max) {
    if (!r->active || !a->frames) return 0;
    const uint32_t f = (uint32_t)r->frame < a->frames ? (uint32_t)r->frame : a->frames - 1;
    static const MessageXform identity = {{1, 0, 0, 1, 0, 0}, {1, 1, 1, 1}, {0, 0, 0}};
    int n = result_set_quads(a, &a->root, f, &identity, out, 0, max);
    const MessageXform *xf = &a->slot_xf[f * RESULT_SLOTS];
    for (int g = 0, slot = 0; g < RESULT_GROUPS; slot += result_group_slots[g++]) {
        int d[11];
        const int slots = result_group_slots[g];
        if (g == RESULT_TIME) {
            result_time_digits(r->value[g], d);
        } else if (g == RESULT_AVERAGE) {  /* SetNumFloatToScoreClass(v, 2): slots 2 and 3 always shown */
            result_number((int)floorf(r->value[g] * 100.0f), slots, 0, d);
            for (int i = 1; i <= 2; i++)
                if (d[i] < 0) d[i] = 0;
        } else if (g < RESULT_GROUP_BONUS) {
            result_number((int)r->value[g], slots, 0, d);
        } else if (g < RESULT_GROUP_STAGE) {  /* SetAddNumToScoreClass(v, false, false): '+' left of the digits */
            const int v = r->shown_bonus[g - RESULT_GROUP_BONUS];
            result_number(v, slots, 0, d);
            int k = 0;
            while (k < slots && d[k] >= 0) k++;
            if (v != 0 && k < slots) d[k] = RESULT_DIGIT_PLUS;
        } else {
            result_number(g == RESULT_GROUP_STAGE ? r->shown_stage : r->stage_score, slots, 0, d);
        }
        for (int i = 0; i < slots; i++)
            if (d[i] >= 0) n = result_set_quads(a, &a->digits, (uint32_t)d[i], &xf[slot + i], out, n, max);
    }
    /* SetRankFromNum: label block (n / 3) * 3 + ((n % 3) + 2) % 3. */
    n = result_set_quads(a, &a->ranks, (uint32_t)((r->rank / 3) * 3 + ((r->rank % 3) + 2) % 3), &xf[RESULT_SLOT_RANK],
                         out, n, max);
    return result_set_quads(a, &a->button, (uint32_t)r->button_frame, &xf[RESULT_SLOT_BUTTON], out, n, max);
}

#endif
