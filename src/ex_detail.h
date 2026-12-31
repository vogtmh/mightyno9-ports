#ifndef MN9_EX_DETAIL_H
#define MN9_EX_DETAIL_H
/* The challenge info box (the original ChallengeDetail movie, MN9UIChallengeDetail): number, name, conditions, usable
   forms and the record of a solo challenge, under the EX screen's slots and the pause menu of a running challenge.
   Art: ex-detail.bin (asset-importer ex_mode.rs export_detail), one frame per piece; text: ex-text.bin. Positions are
   the movie's own, in stage pixels about the box's origin. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "menu_art.h"
#include "start_effect.h"

#define EX_MAX_CHALLENGES 52
/* ex-detail.bin frames: the box with its title plates, the result's title plate, the two plates of a score and time
   result with either in front, then digits, hyphen, colon and the form symbols. */
enum { EX_DETAIL_BOX, EX_DETAIL_RESULT, EX_DETAIL_SCORE_FRONT, EX_DETAIL_TIME_FRONT, EX_DETAIL_NUMBER,
       EX_DETAIL_DIGIT = EX_DETAIL_NUMBER + 10, EX_DETAIL_HYPHEN = EX_DETAIL_DIGIT + 10, EX_DETAIL_COLON,
       EX_DETAIL_FORM, EX_DETAIL_FRAMES = EX_DETAIL_FORM + 8 };
/* detail_ani's open frame: the origin (view px) and scale, view px per stage pixel. */
#define EX_DETAIL_X 480.0f
#define EX_DETAIL_Y 418.0f
#define EX_DETAIL_SCALE .45f
#define EX_DETAIL_OPEN 9  /* frames of its opening: scale 0.75 -> 0.9, alpha 0 -> 1 */

typedef struct {
    const char *name, *success, *failure, *special;
} ExChallenge;

typedef struct {
    StartEffect art;
    uint8_t *text;
    ExChallenge challenges[EX_MAX_CHALLENGES];
    int loaded, count;
} ExDetail;

/* What the box shows: the challenge (1-based), whether it is open, its record (0: none) and the clock. */
typedef struct {
    int number, open, best_score;
    float best_time, time;
} ExDetailView;

/* ChallengeSingleCD###.ResultType: the score, the best time, or both in turn. */
enum { EX_RESULT_SCORE, EX_RESULT_TIME, EX_RESULT_BOTH };
static inline int ex_detail_result(int number) {
    return number == 15 || number == 17 || number == 21 || number == 23 ? EX_RESULT_SCORE :
           number == 36 ? EX_RESULT_BOTH : EX_RESULT_TIME;
}

/* ChallengeSingleCD###.UsableSpecialWeapon without SPW_No9: bit n = form n (1-8), as ChallengeRules.forms. */
static inline uint32_t ex_detail_forms(int number) {
    return number < 7 ? 0 : number <= 14 ? 1u << (number - 6) : number <= 22 ? 1u << (number - 14) : 0x1feu;
}

static inline const char *ex_string(const uint8_t **cursor, const uint8_t *end) {
    uint32_t length;
    if (end - *cursor < 4) return NULL;
    memcpy(&length, *cursor, 4);
    *cursor += 4;
    if (!length || length > 4096 || (size_t)(end - *cursor) < length || (*cursor)[length - 1]) return NULL;
    const char *text = (const char *)*cursor;
    *cursor += length;
    return text;
}

/* The head of ex-text.bin ("MNEX", version, count) and its challenges; returns the count, *cursor behind them. */
static inline int ex_challenges_read(const uint8_t *text, size_t bytes, const uint8_t **cursor, uint32_t *version,
                                     ExChallenge challenges[EX_MAX_CHALLENGES]) {
    uint32_t header[3] = {0};
    if (!text || bytes < 12) return 0;
    memcpy(header, text, 12);
    if (memcmp(text, "MNEX", 4) || (header[1] != 1 && header[1] != 2) || !header[2] || header[2] > EX_MAX_CHALLENGES)
        return 0;
    const uint8_t *end = text + bytes;
    *cursor = text + 12;
    *version = header[1];
    for (uint32_t k = 0; k < header[2]; k++) {
        ExChallenge *c = &challenges[k];
        if (!(c->name = ex_string(cursor, end)) || !(c->success = ex_string(cursor, end)) ||
            !(c->failure = ex_string(cursor, end)) || !(c->special = ex_string(cursor, end)))
            return 0;
    }
    return (int)header[2];
}

static inline void ex_detail_free(ExDetail *d) {
    start_effect_free(&d->art);
    free(d->text);
    memset(d, 0, sizeof(*d));
}

static inline int ex_detail_load(ExDetail *d, const char *art, const char *text) {
    memset(d, 0, sizeof(*d));
    size_t bytes = 0;
    const uint8_t *cursor = NULL;
    uint32_t version = 0;
    d->text = file_read_all(text, &bytes);
    d->count = ex_challenges_read(d->text, bytes, &cursor, &version, d->challenges);
    int ok = d->count && start_effect_load(&d->art, art) == 0 && d->art.frame_count == EX_DETAIL_FRAMES;
    for (uint32_t frame = 0; ok && frame < d->art.frame_count; frame++) ok = d->art.frames[frame].count == 1;
    if (!ok) {
        ex_detail_free(d);
        return -1;
    }
    d->loaded = 1;
    return 0;
}

/* A piece whose origin sits at (x, y) in the box, scaled by s about it. */
static inline void ex_detail_piece(const ExDetail *d, MenuOut *out, int frame, float x, float y, float s, float alpha) {
    if (alpha <= 0 || out->count >= out->max) return;
    const StartQuad *quad = &d->art.quads[d->art.frames[frame].first];
    MessageQuad *dest = &out->quads[out->count++];
    *dest = (MessageQuad){.texture = quad->texture, .uv = {0, 0, 1, 1}, .mul = {1, 1, 1, alpha * quad->mul[3]}};
    for (int corner = 0; corner < 4; corner++) {
        dest->corners[corner][0] = EX_DETAIL_X + x * EX_DETAIL_SCALE + (quad->corners[corner][0] - EX_DETAIL_X) * s;
        dest->corners[corner][1] = EX_DETAIL_Y + y * EX_DETAIL_SCALE + (quad->corners[corner][1] - EX_DETAIL_Y) * s;
    }
}

/* SetScoreChallengeDetail: seven digits from the right, without leading zeros. */
static inline void ex_detail_score(const ExDetail *d, MenuOut *out, float right, int score, float alpha) {
    for (int k = 0; k < 7 && (!k || score > 0); k++, score /= 10)
        ex_detail_piece(d, out, EX_DETAIL_DIGIT + score % 10, right - 28.0f * (float)k, -92, 1, alpha);
}

/* SetTimeChallengeDetail: MM:SS:hundredths (smaller), hyphens without a record or from 100 minutes. */
static inline void ex_detail_time(const ExDetail *d, MenuOut *out, float right, float seconds, float alpha) {
    static const float at[6] = {0, -24, -68, -100, -148, -180};
    const int centis = seconds > 0 && seconds < 6000 ? (int)(seconds * 100.0f + .5f) : 0;
    const int known = centis > 0 && centis < 600000;
    const int digits[6] = {centis % 10, centis / 10 % 10, centis / 100 % 10, centis / 1000 % 6, centis / 6000 % 10,
                           centis / 60000};
    for (int k = 0; k < 6; k++)
        ex_detail_piece(d, out, known ? EX_DETAIL_DIGIT + digits[k] : EX_DETAIL_HYPHEN, right + at[k], -92,
                        k < 2 ? .75f : 1, alpha);
    ex_detail_piece(d, out, EX_DETAIL_COLON, right - 287, -105.5f, .75f, alpha);
    ex_detail_piece(d, out, EX_DETAIL_COLON, right - 448, -110, 1, alpha);
}

static inline float ex_detail_ramp(float frame, float from, float to) {
    return fminf(1, fmaxf(0, (frame - from) / (to - from)));
}

/* ScoreAndTime's 260-frame loop: how far the score plate is in front, the score's and the time's alpha. */
static inline void ex_detail_turn(float time, float *front, float *score, float *best) {
    const float frame = fmodf(time * 60.0f, 260.0f);
    *front = frame < 119 ? .5f + .5f * ex_detail_ramp(frame, 0, 9) :
             frame < 200 ? 1 - ex_detail_ramp(frame, 119, 139) : .5f * ex_detail_ramp(frame, 249, 260);
    *score = ex_detail_ramp(frame, 0, 19) - ex_detail_ramp(frame, 110, 129);
    *best = ex_detail_ramp(frame, 130, 149) - ex_detail_ramp(frame, 240, 259);
}

/* The box opening: everything scaled about its origin. */
static inline void ex_detail_opening(MenuOut *out, float in) {
    const float s = (.75f + .15f * in) / .9f;
    for (int k = 0; in < 1 && k < out->count; k++)
        for (int corner = 0; corner < 4; corner++) {
            float *at = out->quads[k].corners[corner];
            at[0] = EX_DETAIL_X + (at[0] - EX_DETAIL_X) * s;
            at[1] = EX_DETAIL_Y + (at[1] - EX_DETAIL_Y) * s;
        }
}

static inline int ex_detail_visible(const ExDetail *d, const ExDetailView *v) {
    return d && d->loaded && v->number >= 1 && v->number <= d->count;
}

/* The box's art (ex-detail.bin textures); in: 0..1 while it opens. */
static inline int ex_detail_quads(const ExDetail *d, const ExDetailView *v, float in, MessageQuad *quads, int max) {
    MenuOut out = {quads, 0, max, NULL};
    if (!ex_detail_visible(d, v) || in <= 0) return 0;
    const ExChallenge *c = &d->challenges[v->number - 1];
    ex_detail_piece(d, &out, EX_DETAIL_BOX, 0, 0, 1, in);
    ex_detail_piece(d, &out, EX_DETAIL_NUMBER + v->number / 10 % 10, -902, -92, 1, in);
    ex_detail_piece(d, &out, EX_DETAIL_NUMBER + v->number % 10, -874, -92, 1, in);
    /* A locked challenge shows an empty time (SetDrawScoreAndTime(ETime)). */
    const int result = v->open ? ex_detail_result(v->number) : EX_RESULT_TIME;
    if (result == EX_RESULT_BOTH) {
        float front, score, best;
        ex_detail_turn(v->time, &front, &score, &best);
        ex_detail_piece(d, &out, EX_DETAIL_SCORE_FRONT, 300, -110, 1, in * front);
        ex_detail_piece(d, &out, EX_DETAIL_TIME_FRONT, 300, -110, 1, in * (1 - front));
        ex_detail_score(d, &out, 748, v->best_score, in * score);
        ex_detail_time(d, &out, 748, v->best_time, in * best);
    } else {
        ex_detail_piece(d, &out, EX_DETAIL_RESULT, 288, -110, 1, in);
        if (result == EX_RESULT_SCORE) ex_detail_score(d, &out, 748, v->best_score, in);
        else ex_detail_time(d, &out, 748, v->open ? v->best_time : 0, in);
    }
    if (v->open) {
        /* "No special condition" and "no form" are the same dash. */
        const uint32_t forms = ex_detail_forms(v->number);
        if (!strcmp(c->special, "-")) ex_detail_piece(d, &out, EX_DETAIL_HYPHEN, 328, -34, 1, in);
        if (!forms) ex_detail_piece(d, &out, EX_DETAIL_HYPHEN, 328, 62, 1, in);
        for (int form = 1, at = 0; form <= 8; form++)
            if (forms >> form & 1u)
                ex_detail_piece(d, &out, EX_DETAIL_FORM + form - 1, 336 + 56.0f * (float)at++, 72, 1, in);
    }
    ex_detail_opening(&out, in);
    return out.count;
}

/* One line in a spot's font (unscaled, so it stays sharp), its top at y; centred on x or from it; squeezed to width. */
static inline void ex_detail_line(const MenuArt *art, MenuOut *out, int spot, float x, float y, int center, float width,
                                  const char *text, size_t length, const float rgb[3], float alpha) {
    if (alpha <= 0) return;
    const MessageFont *font = &art->fonts[art->spots[spot].font < 0 ? 0 : art->spots[spot].font];
    x = EX_DETAIL_X + x * EX_DETAIL_SCALE;
    y = EX_DETAIL_Y + y * EX_DETAIL_SCALE;
    width *= EX_DETAIL_SCALE;
    int lit = 0;
    const float w = menu_language_line(art, out, font, text, length, 0, 0, rgb, alpha, &lit, 0);
    const float squeeze = w > width ? width / w : 1, left = center ? floorf(x - w * squeeze * .5f + .5f) : x;
    const int first = out->count;
    lit = 0;
    menu_language_line(art, out, font, text, length, squeeze < 1 ? 0 : left, y, rgb, alpha, &lit, 1);
    for (int quad = first; squeeze < 1 && quad < out->count; quad++)
        for (int corner = 0; corner < 4; corner++)
            out->quads[quad].corners[corner][0] = left + out->quads[quad].corners[corner][0] * squeeze;
}

/* A title centred on its plate (textDetailTitle*). */
static inline void ex_detail_title(const MenuArt *art, MenuOut *out, float x, float y, const char *title, float alpha) {
    static const float white[3] = {1, 1, 1};
    title = language_text(title);
    ex_detail_line(art, out, MS_OPT_TIP_TEXT, x + 256, y, 1, 250, title, strlen(title), white, alpha);
}

/* The box's text (menu.bin fonts), over ex_detail_quads. */
static inline int ex_detail_text_quads(const ExDetail *d, const MenuArt *art, const ExDetailView *v, float in,
                                       MessageQuad *quads, int max) {
    static const float white[3] = {1, 1, 1}, yellow[3] = {1, 1, 0};
    MenuOut out = {quads, 0, max, NULL};
    if (!ex_detail_visible(d, v) || in <= 0) return 0;
    const ExChallenge *c = &d->challenges[v->number - 1];
    ex_detail_title(art, &out, -1040, -47, language_text("Success Condition"), in);
    ex_detail_title(art, &out, -1040, 49, language_text("Failure Condition"), in);
    ex_detail_title(art, &out, -108, -47, language_text("Special Condition"), in);
    ex_detail_title(art, &out, -108, 49, language_text("Usable Form"), in);
    const int result = v->open ? ex_detail_result(v->number) : EX_RESULT_TIME;
    if (result == EX_RESULT_BOTH) {
        float front, score, best;
        ex_detail_turn(v->time, &front, &score, &best);
        ex_detail_title(art, &out, 136, -107, language_text("High Score"), in * score);
        ex_detail_title(art, &out, 114, -107, language_text("Best Time"), in * best);
    } else if (result == EX_RESULT_SCORE) ex_detail_title(art, &out, 124, -107, language_text("High Score"), in);
    else ex_detail_title(art, &out, 124, -107, language_text("Best Time"), in);
    if (v->open) {
        const char *name = language_text(c->name);
        ex_detail_line(art, &out, MS_FILES_DIFFICULTY, -834, -111, 0, 1050, name, strlen(name), yellow, in);
        const struct { const char *text; float x, y, width; } fields[3] = {
            {c->success, -618, -50, 600}, {c->failure, -618, 46, 600}, {c->special, 314, -50, 630}};
        for (int k = 0; k < 3; k++) {
            if (!strcmp(fields[k].text, "-")) continue;
            float y = fields[k].y;
            for (const char *line = language_text(fields[k].text); *line; y += 32) {
                const size_t length = strcspn(line, "\n");
                ex_detail_line(art, &out, MS_OPT_TAB_TEXT, fields[k].x, y, 0, fields[k].width, line, length, white, in);
                line += length + (line[length] == '\n');
            }
        }
    }
    ex_detail_opening(&out, in);
    return out.count;
}

#endif
