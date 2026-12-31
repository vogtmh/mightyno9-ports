#ifndef MN9_EX_MODE_H
#define MN9_EX_MODE_H
/* The EX Mode screen (the original EXMode map's EX.EX movie, MN9UIEX), opened from the hub's EX page: the mode tabs
   over the options wallpaper. Solo challenges show their original slots and rules (the first `playable` start their
   map, src/challenge.h), Boss Rush its panel, Records this save's best scores; Co-op and Race Battle (second player /
   online) are left out.
   Art: ex-mode.bin (asset-importer ex_mode.rs), one frame per piece at its screen position; text: ex-text.bin. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ex_detail.h"
#include "file_io.h"
#include "menu_art.h"
#include "stage_select.h"
#include "start_effect.h"

enum { EX_SOLO, EX_BOSS_RUSH, EX_RECORDS, EX_MODES };
/* ex-mode.bin frames: the tab bar per lit tab, the panels, Boss Rush's button (up, over) and record box, the records
   board, then its rows, the solo slots 'up' and the solo slots 'over' (locked), then the first slot opened (EX_OPEN_*,
   moved to each slot by the game). */
enum { EX_TAB = 0, EX_PANEL_SOLO = EX_MODES, EX_PANEL_BOSS, EX_BOSS_BUTTON, EX_BOSS_RECORD = EX_BOSS_BUTTON + 2,
       EX_PANEL_RECORDS, EX_RECORD_ROW };
enum { EX_OPEN_UP, EX_OPEN_OVER, EX_OPEN_ONES, EX_OPEN_TENS = EX_OPEN_ONES + 10, EX_OPEN_CLEAR = EX_OPEN_TENS + 10,
       EX_OPEN_FRAMES };
/* ex_mode_update: the screen closed / the focused solo challenge (ex->item) starts / Boss Rush starts. */
enum { EX_EV_NONE, EX_EV_CLOSE, EX_EV_START, EX_EV_BOSS_RUSH };

/* A title the game draws in the selected language: cap band centred on y, from x or centred on it; tab -1: the bar. */
typedef struct {
    float x, y, size;
    int32_t tab;
    uint32_t center;
    const char *text;
} ExGameLabel;

#define EX_MAX_LABELS 8

typedef struct {
    StartEffect art;
    uint8_t *text;
    ExChallenge challenges[EX_MAX_CHALLENGES];
    ExGameLabel labels[EX_MAX_LABELS];
    int label_count;
    int loaded, challenge_count, row_count, columns;
    /* The screen: open, lit tab, cursor (solo slot / records scroll), queued steps, clocks. */
    int open, tab, item, scroll, step_x, step_y, step_tab;
    float time, tab_time, notice;
    /* Solo challenges open / cleared (bit per challenge), the first `playable` ported, best clear times (0: none),
       best scores of the score challenges (`scored` bit per challenge). */
    uint64_t unlocked, cleared, scored;
    int playable;
    float best_time[EX_MAX_CHALLENGES];
    int best_score[EX_MAX_CHALLENGES];
    /* Boss Rush: opened (the Battle Colosseum cleared), its best time (0: none). */
    int boss_rush_open;
    float boss_rush_best;
    const ExDetail *detail;  /* the info box; without its file the rules are plain text */
} ExMode;

static inline int ex_slot_frame(const ExMode *ex, int slot, int over) {
    return EX_RECORD_ROW + ex->row_count + (over ? ex->challenge_count : 0) + slot;
}

static inline int ex_open_frame(const ExMode *ex, int piece) {
    return EX_RECORD_ROW + ex->row_count + 2 * ex->challenge_count + piece;
}

/* The solo challenges a save has opened (MN9ContentsOpenManager: stage clears open them, never other challenges). */
static inline uint64_t ex_challenges_unlocked(const StageProgress *progress) {
    const uint32_t cleared = progress->cleared;
    uint64_t open = 0;
    if (cleared & 1u) open |= 0x3full;  /* City: 1-6 */
    for (int stage = 1; stage <= 8; stage++)  /* each Mighty No.: its form's targets and its form challenge */
        if (cleared & (1u << stage)) open |= 1ull << (5 + stage) | 1ull << (13 + stage);
    if ((cleared & 0x1feu) == 0x1feu) open |= 0x1ffull << 23;  /* all eight: time attacks City..Capitol */
    if (cleared & (1u << 9)) open |= 1ull << 32;
    if (cleared & (1u << 10)) open |= 1ull << 33;
    if ((cleared & 0x600u) == 0x600u) open |= 1ull << 22;  /* Prison and Robot Factory: 23 */
    if (cleared & (1u << 11)) open |= 3ull << 34;
    return open;
}

/* MN9ContentsOpenManager.ColosseumStageClear also opens Boss Rush. */
static inline int ex_boss_rush_unlocked(const StageProgress *progress) {
    return (progress->cleared & (1u << STAGE_COLOSSEUM)) != 0;
}

static inline void ex_mode_free(ExMode *ex) {
    start_effect_free(&ex->art);
    free(ex->text);
    memset(ex, 0, sizeof(*ex));
}

/* First quad's top-left corner of a frame (view px). */
static inline void ex_frame_origin(const ExMode *ex, int frame, float *x, float *y) {
    const StartQuad *quad = &ex->art.quads[ex->art.frames[frame].first];
    *x = quad->corners[0][0];
    *y = quad->corners[0][1];
}

/* ex-text.bin: "MNEX", version, count, then per challenge name, success, failure and special rule strings; version 2
   adds the game-drawn titles (count, then x, y, size, tab, centred, text each), which v1 art has baked. */
static inline int ex_mode_load(ExMode *ex, const char *art, const char *text) {
    memset(ex, 0, sizeof(*ex));
    size_t bytes = 0;
    ex->text = file_read_all(text, &bytes);
    const uint8_t *cursor = NULL, *end = ex->text + bytes;
    uint32_t version = 0;
    if (!(ex->challenge_count = ex_challenges_read(ex->text, bytes, &cursor, &version, ex->challenges))) goto fail;
    if (version == 2) {
        uint32_t count;
        if (end - cursor < 4) goto fail;
        memcpy(&count, cursor, 4);
        cursor += 4;
        if (count > EX_MAX_LABELS) goto fail;
        for (uint32_t k = 0; k < count; k++) {
            ExGameLabel *l = &ex->labels[k];
            if (end - cursor < 20) goto fail;
            memcpy(&l->x, cursor, 4);
            memcpy(&l->y, cursor + 4, 4);
            memcpy(&l->size, cursor + 8, 4);
            memcpy(&l->tab, cursor + 12, 4);
            memcpy(&l->center, cursor + 16, 4);
            cursor += 20;
            if (!(l->text = ex_string(&cursor, end))) goto fail;
        }
        ex->label_count = (int)count;
    }
    if (cursor != end) goto fail;
    if (start_effect_load(&ex->art, art)) goto fail;
    ex->row_count = (int)ex->art.frame_count - EX_RECORD_ROW - 2 * ex->challenge_count - EX_OPEN_FRAMES;
    if (ex->row_count < 1) goto fail;
    for (uint32_t frame = 0; frame < ex->art.frame_count; frame++)
        if (ex->art.frames[frame].count != 1) goto fail;
    /* The grid's columns: the slots on the first slot's row. */
    float x0, y0;
    ex_frame_origin(ex, ex_slot_frame(ex, 0, 0), &x0, &y0);
    for (ex->columns = 1; ex->columns < ex->challenge_count; ex->columns++) {
        float x, y;
        ex_frame_origin(ex, ex_slot_frame(ex, ex->columns, 0), &x, &y);
        if (fabsf(y - y0) > 1) break;
    }
    ex->loaded = 1;
    return 0;
fail:
    ex_mode_free(ex);
    return -1;
}

static inline void ex_mode_open(ExMode *ex, uint64_t unlocked) {
    ex->open = 1;
    ex->tab = EX_SOLO;
    ex->item = ex->scroll = 0;
    ex->step_x = ex->step_y = ex->step_tab = 0;
    ex->time = ex->tab_time = ex->notice = 0;
    ex->unlocked = unlocked;
}

/* Lines on the records board: the stages of the campaign, the Ray stage with its files. */
static inline int ex_record_lines(int ray) {
    return ray ? SELECT_STAGE_COUNT : SELECT_CARD_COUNT;
}

static inline void ex_mode_tab(ExMode *ex, int tab) {
    ex->tab = tab;
    ex->item = ex->scroll = 0;
    ex->tab_time = ex->notice = 0;
}

/* The tabs' strip (view px): the first tab's left edge and their width, from the bar's own titles (v1 art has them
   baked at the original's size). */
static inline void ex_tab_strip(const ExMode *ex, float *left, float *width) {
    float first = 0, last = 0;
    int count = 0;
    for (int k = 0; k < ex->label_count; k++) {
        if (ex->labels[k].tab >= 0) continue;
        last = ex->labels[k].x;
        if (!count++) first = last;
    }
    *width = count == EX_MODES ? (last - first) / (EX_MODES - 1) : 148.0f;
    *left = count == EX_MODES ? first - *width * .5f : 262.0f;
}

/* The tab under a touch, or -1. */
static inline int ex_tab_at(const ExMode *ex, float x, float y) {
    if (!ex->loaded) return -1;
    float left, width;
    ex_tab_strip(ex, &left, &width);
    const StartQuad *bar = &ex->art.quads[ex->art.frames[EX_TAB].first];
    if (y < bar->corners[0][1] || y > bar->corners[2][1] || x < left || x >= left + width * EX_MODES) return -1;
    return (int)((x - left) / width);
}

/* One step of the screen (EX_EV_*). *sound gets a sys_* cue name to play (or NULL). */
static inline int ex_mode_update(ExMode *ex, int confirm, int cancel, int ray, float dt, const char **sound) {
    *sound = NULL;
    ex->time += dt;
    ex->tab_time += dt;
    ex->notice = fmaxf(0, ex->notice - dt);
    const int tab_step = ex->step_tab ? ex->step_tab : ex->tab == EX_BOSS_RUSH ? ex->step_x : 0;
    const int step_x = ex->step_x, step_y = ex->step_y;
    ex->step_x = ex->step_y = ex->step_tab = 0;
    if (cancel) {
        ex->open = 0;
        *sound = "sys_cancel";
        return EX_EV_CLOSE;
    }
    if (tab_step) {
        ex_mode_tab(ex, (ex->tab + (tab_step > 0 ? 1 : EX_MODES - 1)) % EX_MODES);
        *sound = "sys_cursor";
        return 0;
    }
    if (ex->tab == EX_SOLO && (step_x || step_y)) {
        const int column = ex->item % ex->columns, row = ex->item / ex->columns;
        const int rows = (ex->challenge_count + ex->columns - 1) / ex->columns;
        int next = ex->item;
        if (step_x) next = row * ex->columns + (column + (step_x > 0 ? 1 : ex->columns - 1)) % ex->columns;
        if (step_y) next = (row + (step_y > 0 ? 1 : rows - 1)) % rows * ex->columns + column;
        if (next >= ex->challenge_count) next = step_y ? column : row * ex->columns;
        if (next != ex->item) {
            ex->item = next;
            ex->notice = 0;
            *sound = "sys_cursor";
        }
    }
    if (ex->tab == EX_RECORDS && step_y) {
        const int last = ex_record_lines(ray) - ex->row_count;
        const int next = ex->scroll + (step_y > 0 ? 1 : -1);
        if (last > 0 && next >= 0 && next <= last) {
            ex->scroll = next;
            *sound = "sys_cursor";
        }
    }
    if (confirm && ex->tab == EX_SOLO && ex->item < ex->playable && (ex->unlocked >> ex->item & 1)) {
        *sound = "sys_select";
        return EX_EV_START;
    }
    if (confirm && ex->tab == EX_BOSS_RUSH && ex->boss_rush_open) {
        *sound = "sys_select";
        return EX_EV_BOSS_RUSH;
    }
    if (confirm && ex->tab != EX_RECORDS) {
        ex->notice = 2.5f;
        *sound = "sys_cancel";
    }
    return EX_EV_NONE;
}

static inline void ex_frame_quad(const ExMode *ex, MenuOut *out, int frame, float dx, float dy, float alpha) {
    if (frame < 0 || (uint32_t)frame >= ex->art.frame_count || alpha <= 0) return;
    const StartFrame *source = &ex->art.frames[frame];
    for (uint32_t k = 0; k < source->count && out->count < out->max; k++) {
        const StartQuad *quad = &ex->art.quads[source->first + k];
        MessageQuad *dest = &out->quads[out->count++];
        *dest = (MessageQuad){.texture = quad->texture, .uv = {0, 0, 1, 1}, .mul = {1, 1, 1, alpha * quad->mul[3]}};
        for (int corner = 0; corner < 4; corner++) {
            dest->corners[corner][0] = quad->corners[corner][0] + dx;
            dest->corners[corner][1] = quad->corners[corner][1] + dy;
        }
    }
}

/* The focused button's glow (buttonLsize 'over'): the full 'over' fading in and out over the 'up' state. */
static inline float ex_pulse(float time) {
    return .7f + .3f * cosf(time * 6.2831853f);
}

static inline int ex_mode_quads(const ExMode *ex, MessageQuad *quads, int max) {
    MenuOut out = {quads, 0, max, NULL};
    if (!ex->loaded || !ex->open) return 0;
    const float alpha = fminf(1, ex->time / .2f), panel = fminf(1, ex->tab_time / .15f) * alpha;
    const float rise = 8 * (1 - fminf(1, ex->tab_time / .15f));
    ex_frame_quad(ex, &out, EX_TAB + ex->tab, 0, 0, alpha);
    switch (ex->tab) {
    case EX_SOLO: {
        ex_frame_quad(ex, &out, EX_PANEL_SOLO, 0, rise, panel);
        float x0, y0;
        ex_frame_origin(ex, ex_slot_frame(ex, 0, 0), &x0, &y0);
        for (int slot = 0; slot < ex->challenge_count; slot++) {
            const float pulse = slot == ex->item ? panel : 0;
            if (!(ex->unlocked >> slot & 1)) {
                ex_frame_quad(ex, &out, ex_slot_frame(ex, slot, 0), 0, rise, panel);
                ex_frame_quad(ex, &out, ex_slot_frame(ex, slot, 1), 0, rise, pulse);
                continue;
            }
            float x, y;
            ex_frame_origin(ex, ex_slot_frame(ex, slot, 0), &x, &y);
            const float dx = x - x0, dy = y - y0 + rise;
            ex_frame_quad(ex, &out, ex_open_frame(ex, EX_OPEN_UP), dx, dy, panel);
            ex_frame_quad(ex, &out, ex_open_frame(ex, EX_OPEN_OVER), dx, dy, pulse);
            ex_frame_quad(ex, &out, ex_open_frame(ex, EX_OPEN_TENS + (slot + 1) / 10 % 10), dx, dy, panel);
            ex_frame_quad(ex, &out, ex_open_frame(ex, EX_OPEN_ONES + (slot + 1) % 10), dx, dy, panel);
            if (ex->cleared >> slot & 1) ex_frame_quad(ex, &out, ex_open_frame(ex, EX_OPEN_CLEAR), dx, dy, panel);
        }
        break;
    }
    case EX_BOSS_RUSH:
        ex_frame_quad(ex, &out, EX_PANEL_BOSS, 0, rise, panel);
        ex_frame_quad(ex, &out, EX_BOSS_RECORD, 0, rise, panel);
        ex_frame_quad(ex, &out, EX_BOSS_BUTTON, 0, rise, panel);
        ex_frame_quad(ex, &out, EX_BOSS_BUTTON + 1, 0, rise, panel * ex_pulse(ex->time));
        break;
    case EX_RECORDS:
        ex_frame_quad(ex, &out, EX_PANEL_RECORDS, 0, rise, panel);
        for (int row = 0; row < ex->row_count; row++) ex_frame_quad(ex, &out, EX_RECORD_ROW + row, 0, rise, panel);
        break;
    }
    return out.count;
}

/* Boss Rush's best time, h:mm:ss.cc (0: none). */
static inline void ex_boss_rush_time(char *out, size_t size, float seconds) {
    const int centis = (int)(seconds * 100.0f + .5f);
    if (seconds > 0) snprintf(out, size, "%d:%02d:%02d.%02d", centis / 360000, centis / 6000 % 60, centis / 100 % 60,
                              centis % 100);
    else snprintf(out, size, "--:--:--.--");
}

/* The info box under the solo slots. */
static inline ExDetailView ex_mode_detail(const ExMode *ex) {
    return (ExDetailView){ex->loaded && ex->open && ex->tab == EX_SOLO ? ex->item + 1 : 0,
                          (int)(ex->unlocked >> ex->item & 1), ex->best_score[ex->item], ex->best_time[ex->item], ex->time};
}

static inline float ex_mode_detail_in(const ExMode *ex) {
    return fminf(1, fminf(ex->time, ex->tab_time) * 60.0f / EX_DETAIL_OPEN);
}

/* Text left / right / centre aligned regardless of the spot's own alignment; translated when the catalogue has the
   whole string, otherwise drawn as given (callers compose translated parts with language_text). */
static inline void ex_label(const MenuArt *art, MenuOut *out, int spot, float x, float y, int align, const char *text,
                            const float rgb[3], float alpha) {
    const MessageFont *font = &art->fonts[art->spots[spot].font < 0 ? 0 : art->spots[spot].font];
    text = language_text(text);
    int lit = 0;
    const float width = menu_language_line(art, out, font, text, strlen(text), 0, 0, rgb, alpha, &lit, 0);
    const float left = align == 1 ? x - width : align == 2 ? x - width * .5f : x;
    lit = 0;
    menu_language_line(art, out, font, text, strlen(text), left, y, rgb, alpha, &lit, 1);
}

/* Rank letter of a stored result rank (SetRankFromNum numbers: S 1..3, A 4..6, B 7..9, C 10..12, D 13..). */
static inline char ex_rank_letter(uint32_t rank) {
    return rank < 1 ? '-' : rank <= 3 ? 'S' : rank <= 6 ? 'A' : rank <= 9 ? 'B' : rank <= 12 ? 'C' : 'D';
}

typedef struct {
    int cleared, stages, s_ranks;
    uint64_t total;
} ExCampaign;

static inline ExCampaign ex_campaign(const StageProgress *progress, int ray) {
    ExCampaign c = {0, ex_record_lines(ray), 0, 0};
    for (int stage = 0; stage < c.stages; stage++) {
        if (progress->cleared & (1u << stage)) c.cleared++;
        if (!(progress->recorded & (1u << stage))) continue;
        c.total += progress->score[stage];
        if (ex_rank_letter(progress->rank[stage]) == 'S') c.s_ranks++;
    }
    return c;
}

/* Values and descriptions over the pieces, then the guide bar; challenge rules break at the original's "/n". */
static inline void ex_game_label(const ExGameLabel *l, const MenuArt *art, MenuOut *out, float max_width, float dy,
                                 float alpha) {
    static const float white[3] = {1, 1, 1};
    if (!art->font_count || alpha <= 0) return;
    /* The largest menu font; the export's label size is a stage size, drawn 0.92 as large like the stage cards. */
    const MessageFont *f = &art->fonts[art->font_count - 1];
    const char *text = language_text(l->text);
    const int first = out->count;
    int lit = 0;
    const float width = menu_language_line(art, out, f, text, strlen(text), 0, 0, white, alpha, &lit, 1);
    const float k = l->size * .92f / f->size, squeeze = width * k > max_width ? max_width / (width * k) : 1;
    const float left = l->center ? l->x - width * k * squeeze * .5f : l->x, cap = .8f * f->cell - .35f * f->size;
    for (int quad = first; quad < out->count; quad++) for (int vertex = 0; vertex < 4; vertex++) {
        float *corner = out->quads[quad].corners[vertex];
        corner[0] = left + corner[0] * k * squeeze;
        corner[1] = l->y + dy + (corner[1] - cap) * k;
    }
}

static inline int ex_mode_text_quads(const ExMode *ex, const MenuArt *art, const StageProgress *progress,
                                     const char *const *stage_names, int ray, MessageQuad *quads, int max) {
    static const float white[3] = {1, 1, 1}, cyan[3] = {.55f, .95f, 1}, orange[3] = {1, 150 / 255.0f, 0};
    MenuOut out = {quads, 0, max, NULL};
    if (!ex->loaded || !ex->open) return 0;
    const float alpha = fminf(1, ex->tab_time / .15f) * fminf(1, ex->time / .2f);
    const float rise = 8 * (1 - fminf(1, ex->tab_time / .15f));
    char line[256];
    float tab_left, tab_width;
    ex_tab_strip(ex, &tab_left, &tab_width);
    for (int k = 0; k < ex->label_count; k++) {
        const ExGameLabel *l = &ex->labels[k];
        if (l->tab < 0) ex_game_label(l, art, &out, tab_width - 16, 0, fminf(1, ex->time / .2f));
        else if (l->tab == ex->tab) ex_game_label(l, art, &out, l->center ? 200 : 400, rise, alpha);
    }
    const ExDetailView detail = ex_mode_detail(ex);
    if (ex_detail_visible(ex->detail, &detail)) {
        out.count += ex_detail_text_quads(ex->detail, art, &detail, ex_mode_detail_in(ex), quads + out.count,
                                          max - out.count);
    } else if (ex->tab == EX_SOLO) {
        const ExChallenge *c = &ex->challenges[ex->item];
        const int open = (int)(ex->unlocked >> ex->item & 1);
        const StartQuad *panel = &ex->art.quads[ex->art.frames[EX_PANEL_SOLO].first];
        const float left = panel->corners[0][0] + 8, top = panel->corners[2][1] + 14 + rise;
        /* MN9UIChallengeDetail: a locked challenge shows its number and the rule titles only */
        if (open) snprintf(line, sizeof(line), "%s %d: %s", language_text("Challenge"), ex->item + 1, language_text(c->name));
        else snprintf(line, sizeof(line), "%s %d", language_text("Challenge"), ex->item + 1);
        ex_label(art, &out, MS_FILES_SLOT_TEXT, left, top, 0, line, orange, alpha);
        const char *labels[3] = {"Goal", "Failure", "Rules"};
        const char *values[3] = {open ? language_text(c->success) : "", open ? language_text(c->failure) : "",
                                 open ? language_text(c->special) : ""};
        float y = top + 30;
        for (int k = 0; k < 3; k++) {
            ex_label(art, &out, MS_TIP_TEXT, left, y, 0, labels[k], cyan, alpha);
            const MessageFont *font = &art->fonts[art->spots[MS_TIP_TEXT].font];
            if (!*values[k]) y += font->pitch;
            for (const char *value = values[k]; *value;) {
                const char *stop = strchr(value, '\n');
                const size_t n = stop ? (size_t)(stop - value) : strlen(value);
                snprintf(line, sizeof(line), "%.*s", (int)n, value);
                ex_label(art, &out, MS_TIP_TEXT, left + 90, y, 0, line, white, alpha);
                y += font->pitch;
                value += n + (stop ? 1 : 0);
            }
            y += 4;
        }
        if (!open) ex_label(art, &out, MS_TIP_TEXT, panel->corners[1][0] - 8, top + 4, 1, "Locked", MENU_GREY_RGB, alpha);
        else if (ex->notice > 0)
            ex_label(art, &out, MS_TIP_TEXT, panel->corners[1][0] - 8, top + 4, 1, "Not playable in this version yet",
                     white, alpha);
        else if (ex->item < ex->playable) {
            const float best = ex->best_time[ex->item];
            const int centis = (int)(best * 100.0f + .5f);
            if (ex->scored >> ex->item & 1u)
                snprintf(line, sizeof(line), "%s %d", language_text("Best score"), ex->best_score[ex->item]);
            else if (best > 0) snprintf(line, sizeof(line), "%s %d:%02d.%02d", language_text("Best time"), centis / 6000,
                                        centis / 100 % 60, centis % 100);
            else snprintf(line, sizeof(line), "No record yet");
            ex_label(art, &out, MS_TIP_TEXT, panel->corners[1][0] - 8, top + 4, 1, line, white, alpha);
        }
    } else if (ex->tab == EX_BOSS_RUSH) {
        const StartQuad *record = &ex->art.quads[ex->art.frames[EX_BOSS_RECORD].first];
        const float x0 = record->corners[0][0], x1 = record->corners[1][0];
        const float y0 = record->corners[0][1] + rise, y1 = record->corners[2][1] + rise;
        ex_label(art, &out, MS_TIP_TEXT, x0 + 14, y0 + 14, 0, "Best time", cyan, alpha);
        ex_boss_rush_time(line, sizeof(line), ex->boss_rush_best);
        ex_label(art, &out, MS_FILES_SLOT_TEXT, x1 - 14, y1 - 46, 1, line, white, alpha);
        ex_label(art, &out, MS_GUIDE_TEXT, 480, 424 + rise, 2,
                 !ex->boss_rush_open ? "Clear the Battle Colosseum to open Boss Rush." :
                                       "Defeat every boss in a row as fast as you can.",
                 !ex->boss_rush_open ? MENU_GREY_RGB : white, alpha);
    } else if (ex->tab == EX_RECORDS) {
        const ExCampaign c = ex_campaign(progress, ray);
        const StartQuad *board = &ex->art.quads[ex->art.frames[EX_PANEL_RECORDS].first];
        const float left = 70, top = board->corners[0][1] + 60 + rise;
        const char *labels[3] = {"Stages cleared", "Total best score", "S ranks"};
        char values[3][32];
        snprintf(values[0], sizeof(values[0]), "%d / %d", c.cleared, c.stages);
        snprintf(values[1], sizeof(values[1]), "%llu", (unsigned long long)c.total);
        snprintf(values[2], sizeof(values[2]), "%d / %d", c.s_ranks, c.stages);
        for (int k = 0; k < 3; k++) {
            ex_label(art, &out, MS_GUIDE_TEXT, left, top + k * 36, 0, labels[k], cyan, alpha);
            ex_label(art, &out, MS_GUIDE_TEXT, 360, top + k * 36, 1, values[k], white, alpha);
        }
        for (int row = 0; row < ex->row_count; row++) {
            const int stage = ex->scroll + row;
            if (stage >= c.stages) break;
            const StartQuad *plate = &ex->art.quads[ex->art.frames[EX_RECORD_ROW + row].first];
            const float x0 = plate->corners[0][0], x1 = plate->corners[1][0];
            const float y = (plate->corners[0][1] + plate->corners[2][1]) * .5f - 8 + rise;
            const int known = !!(progress->recorded & (1u << stage));
            ex_label(art, &out, MS_TIP_TEXT, x0 + 44, y, 0, stage_names[stage] ? stage_names[stage] : "", white, alpha);
            snprintf(line, sizeof(line), "%c", known ? ex_rank_letter(progress->rank[stage]) : '-');
            ex_label(art, &out, MS_TIP_TEXT, x1 - 130, y, 2, line, orange, alpha);
            if (known) snprintf(line, sizeof(line), "%07u", (unsigned)progress->score[stage]);
            else snprintf(line, sizeof(line), "%s", progress->cleared & (1u << stage) ? "Cleared" : "-------");
            ex_label(art, &out, MS_TIP_TEXT, x1 - 14, y, 1, line, white, alpha);
        }
    }
    menu_guide(art, &out, "Back", "L / R: Mode");
    return out.count;
}

#endif
