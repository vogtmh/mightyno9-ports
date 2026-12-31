#ifndef MN9_HELP_INFO_H
#define MN9_HELP_INFO_H
/* Help pop-ups: MN9UICokInfo archetypes (HelpInfoTutorialStage.int) shown by the CokInfo movie
   (tools/export_helpinfo.py -> helpinfo.bin). Per pop-up, as its ActionScript runs at 60 fps:
   - 'open' 0..8 scale the band in; frame 9 lays out the text (RichTextSetText) and StartWait adds it to
     MN9HUD.CokInfoArray; with bTime, setInterval(EndWait, WaitTime ms) -> StartClose (leaves the array, text
     removed, 'close' 10..19) -> EndPlay at 19.
   - info.Close(): before frame 9 (bCloseEnable false) the movie just disappears, else StartClose.
   - SetIndex(index, num): _y = DefaultPosY + DefaultHeight * (index - (num - 1) / 2) for the array's members.
   RichTextSetText: '[Tag]' = a gamepad tag or an action tag (resolved through this build's button layout) becomes
   that button's clip, anything else stays text; the line is centred on the hidden 'text' clip. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "level.h"
#include "message_window.h"

enum { HELP_STAGE_START, HELP_HOLD_OFF_CLIFF, HELP_HOLD_ON_CLIFF00, HELP_FORCED_BATTLE0000, HELP_FORCED_BATTLE0001,
       HELP_FORCED_BATTLE0002, HELP_GRASP_OFF_LADDER, HELP_GRASP_ON_LADDER, HELP_FORCED_BATTLE01, HELP_BIG_JUMP,
       HELP_DOWN_DASH, HELP_COLLISION_JUMP_THROUGH, HELP_HOLD_ON_CLIFF01, HELP_PS_DOWN_DASH, HELP_SEARCH_BS08,
       HELP_BS11_EYE_BREAK, HELP_BS11_EYE_REVIVAL, HELP_GET_CARD_KEY00, HELP_GET_CARD_KEY01, HELP_GET_CARD_KEY02,
       HELP_GET_CARD_KEY03, HELP_GET_CARD_KEY04, HELP_GET_CARD_KEY05, HELP_GET_CARD_KEY06, HELP_GET_CARD_KEY07,
       HELP_ENTRIES };

/* HelpInfoTutorialStage.int / HelpInfoPowerStation.int / HelpInfoWhiteHouse.int / HelpInfoCallStage.int InfoText (INT)
   and WaitTime (-1: bTime false, stays open). TFArray: characters [from, to) drawn in `color` (0xRRGGBB); the
   full-width parentheses of the card notices are single characters there too, written ( ) here. */
typedef struct {
    const char *text;
    int wait_ms;
} HelpEntry;
static const HelpEntry help_entries[HELP_ENTRIES] = {
    {"[DK]/[LS]Move [Jump]Jump [Attack]Attack", 10000},
    {"(Near the ledge) [DKLeftRight]/[LSLeftRight]Grab the ledge", 3000},
    {"[DKUp]/[LSUp]Climb [Jump]Jump", 3000},
    {"Weaken the enemy! ([Attack]Attack)", 3000},
    {"[Dash]AcXelerate towards the enemy!", 3000},
    {"Xel absorbed!", 3000},
    {"(Mid-air) [DKUp]/[LSUp]Grab the Ladder", 3000},
    {"[DKUpDown]/[LSUpDown]Move [Jump]Jump [Attack]Attack", 3000},
    {"Destroy all of the enemies!", 6000},
    {"<Hint> You can also AcXelerate with [Dash] in mid-air", 3000},
    {"<Hint> Try to AcXelerate with [Dash] in the narrow path", 3000},
    {"[DKDown]/[LSDown] + [Jump]Fall through the floor", 3000},
    {"[Jump]Jump", 3000},
    {"<Hint> Use the Crouch Dash", -1},
    {"Search for Countershade!", 3000},
    {"<Hint> Vision camera destroyed!", 3000},
    {"<Hint> Vision camera restored!", 3000},
    {"Got a Security Card! (1/1)", 3000},
    {"Got a Security Card! (1/2)", 3000},
    {"Got a Security Card! (2/2)", 3000},
    {"Got a Security Card! (1/3)", 3000},
    {"Got a Security Card! (2/3)", 3000},
    {"Got a Security Card! (3/3)", 3000},
    {"Got a Security Card! (1/1)", 3000},
    {"Got a Security Card! (1/1)", 3000}};
typedef struct {
    int from, to;
    uint32_t color;
} HelpHighlight;
static const HelpHighlight help_highlights[HELP_ENTRIES] = {
    [HELP_GET_CARD_KEY00] = {21, 26, 0xff9600}, [HELP_GET_CARD_KEY02] = {21, 26, 0xff9600},
    [HELP_GET_CARD_KEY05] = {21, 26, 0xff9600}, [HELP_GET_CARD_KEY06] = {21, 26, 0xff9600},
    [HELP_GET_CARD_KEY07] = {21, 26, 0xff9600}};

/* RichTextGamepadTagArray / RichTextActionTagArray, in their AS2 order (the index is the gamepad / action id). */
#define HELP_GAMEPAD_TAGS 31
static const char *const help_gamepad_tags[HELP_GAMEPAD_TAGS] = {
    "[DK]", "[DKLeft]", "[DKRight]", "[DKLeftRight]", "[DKUp]", "[DKDown]", "[DKUpDown]", "[A]", "[B]", "[X]",
    "[Y]", "[LB]", "[LT]", "[RB]", "[RT]", "[Start]", "[Back]", "[LS]", "[LSB]", "[LSLeft]", "[LSRight]",
    "[LSLeftRight]", "[LSUp]", "[LSDown]", "[LSUpDown]", "[RS]", "[RSB]", "[RSLeft]", "[RSRight]", "[RSUp]",
    "[RSDown]"};
#define HELP_ACTION_TAGS 14
static const char *const help_action_tags[HELP_ACTION_TAGS] = {
    "[Decide]", "[Cancel]", "[Attack]", "[Jump]", "[Dash]", "[ActionShift]", "[ChangeForm]", "[SelectFormUp]",
    "[SelectFormDown]", "[DirectChange1]", "[DirectChange2]", "[DirectChange3]", "[UseLifeStock]", "[Barrier]"};
/* Icons past the gamepad clips: the Vita face buttons drawn by the exporter. */
enum { HELP_ICON_A = 7, HELP_ICON_B = 8, HELP_ICON_X = 9, HELP_ICON_RB = 13, HELP_ICON_VITA_CROSS = 31,
       HELP_ICON_VITA_CIRCLE, HELP_ICON_VITA_SQUARE, HELP_ICONS };
/* ActionGamepadIDArray: this build's buttons (the pad layouts of main.c); -1 = none. */
#if defined(__vita__) || defined(MN9_VITA_PROMPTS)
static const int help_action_icons[HELP_ACTION_TAGS] = {
    HELP_ICON_VITA_CROSS, HELP_ICON_VITA_CIRCLE, HELP_ICON_VITA_SQUARE, HELP_ICON_VITA_CROSS, HELP_ICON_VITA_CIRCLE,
    -1, -1, -1, -1, -1, -1, -1, -1, -1};
#else
static const int help_action_icons[HELP_ACTION_TAGS] = {
    HELP_ICON_A, HELP_ICON_B, HELP_ICON_X, HELP_ICON_A, HELP_ICON_B, HELP_ICON_RB, -1, -1, -1, -1, -1, -1, -1, -1};
#endif

/* ---- helpinfo.bin ---- */

#define HELP_MAX_TEXTURES 32
#define HELP_MAX_PARTS 4
#define HELP_FRAMES 20
#define HELP_FPS 60.0f
#define HELP_MAX 4
#define HELP_MAX_QUADS 512

typedef struct {
    int32_t texture;
    float w, h;
    MessageXform xf;
} HelpPart;

typedef struct {
    int32_t texture;  /* -1 = the movie lacks this clip */
    float width, w, h;
    float m[6];
} HelpIcon;

typedef struct {
    float info_x, info_y, row_height, text_x, text_y, text_width, glyph_x, glyph_y, line_height;
    uint32_t align, text_frame, close_frame;
} HelpLayout;

typedef struct {
    uint32_t texture_count, frame_count, part_count, icon_count;
    LevelTexture textures[HELP_MAX_TEXTURES];
    HelpLayout layout;
    const MessageXform *frames;
    const HelpPart *parts;
    const HelpIcon *icons;
    MessageFont font;
    uint8_t *blob;
} HelpAssets;

static inline void help_assets_free(HelpAssets *a) {
    free(a->blob);
    memset(a, 0, sizeof(*a));
}

static inline int help_assets_load(HelpAssets *a, const char *path) {
    memset(a, 0, sizeof(*a));
    size_t size = 0, o = 0;
    uint8_t *d = file_read_all(path, &size);
    const uint32_t *h = d ? msg_take(d, size, &o, 24) : NULL;
    if (!h || memcmp(d, "MN9H", 4) || h[1] != 1 || !h[2] || h[2] > HELP_MAX_TEXTURES || h[3] != HELP_FRAMES ||
        h[4] > HELP_MAX_PARTS || h[5] != HELP_ICONS)
        goto fail;
    a->blob = d;
    a->texture_count = h[2], a->frame_count = h[3], a->part_count = h[4], a->icon_count = h[5];
    for (uint32_t i = 0; i < a->texture_count; i++) {
        const uint16_t *wh = msg_take(d, size, &o, 4);
        if (!wh) goto fail;
        const uint32_t bytes = (uint32_t)wh[0] * wh[1] * 4;
        const uint8_t *px = msg_take(d, size, &o, bytes);
        if (!px) goto fail;
        a->textures[i] = (LevelTexture){TEX_RGBA8, wh[0], wh[1], 1, bytes, px, 0};
    }
    const HelpLayout *l = msg_take(d, size, &o, sizeof(HelpLayout));
    if (!l || l->text_frame >= HELP_FRAMES || l->close_frame != l->text_frame + 1 || l->align > 2) goto fail;
    a->layout = *l;
    if (!(a->frames = msg_take(d, size, &o, (size_t)a->frame_count * sizeof(MessageXform))) ||
        !(a->parts = msg_take(d, size, &o, (size_t)a->part_count * sizeof(HelpPart))) ||
        !(a->icons = msg_take(d, size, &o, (size_t)a->icon_count * sizeof(HelpIcon))))
        goto fail;
    for (uint32_t i = 0; i < a->part_count; i++)
        if (a->parts[i].texture < 0 || (uint32_t)a->parts[i].texture >= a->texture_count) goto fail;
    for (uint32_t i = 0; i < a->icon_count; i++)
        if (a->icons[i].texture >= (int32_t)a->texture_count) goto fail;
    const uint8_t *rec = msg_take(d, size, &o, 28);
    if (!rec) goto fail;
    memcpy(&a->font.size, rec, 12);
    memcpy(&a->font.cell, rec + 12, 4);
    memcpy(&a->font.texture, rec + 16, 4);
    memcpy(&a->font.first, rec + 20, 8);
    if (a->font.texture < 0 || (uint32_t)a->font.texture >= a->texture_count ||
        !(a->font.glyphs = msg_take(d, size, &o, (size_t)a->font.count * sizeof(MessageGlyph))))
        goto fail;
    return 0;
fail:
    free(d);
    memset(a, 0, sizeof(*a));
    return -1;
}

/* ---- the open pop-ups ---- */

enum { HELP_FREE, HELP_OPENING, HELP_SHOWN, HELP_CLOSING };

typedef struct {
    int entry, state;
    float t;        /* since the movie opened / since StartClose */
    float offset;   /* SetIndex: from DefaultPosY, view pixels */
    unsigned seq;   /* CokInfoArray order (StartWait) */
} HelpPopup;

typedef struct {
    HelpPopup p[HELP_MAX];  /* in opening order */
    int count;
    unsigned next_seq;
    float row_height, text_time;
} HelpPopups;

static inline void help_popups_init(HelpPopups *h, const HelpAssets *a) {
    memset(h, 0, sizeof(*h));
    h->row_height = a && a->blob ? a->layout.row_height : 32.0f;
    h->text_time = (a && a->blob ? (float)a->layout.text_frame : 9.0f) / HELP_FPS;
}

static inline HelpPopup *help_find(HelpPopups *h, int entry) {
    for (int i = h->count - 1; i >= 0; i--)
        if (h->p[i].entry == entry) return &h->p[i];
    return NULL;
}

/* GFxAction_OpenMovieArchetype; a pop-up of the same entry that is still up is kept. */
static inline void help_open(HelpPopups *h, int entry) {
    const HelpPopup *old = help_find(h, entry);
    if (old && old->state != HELP_CLOSING) return;
    if (h->count == HELP_MAX) {
        memmove(&h->p[0], &h->p[1], sizeof(h->p[0]) * (HELP_MAX - 1));
        h->count--;
    }
    h->p[h->count++] = (HelpPopup){entry, HELP_OPENING, 0.0f, 0.0f, 0};
}

static inline void help_start_close(HelpPopup *p) {
    p->state = HELP_CLOSING;
    p->t = 0.0f;
}

/* GFxAction_Invoke 'info.Close'. */
static inline void help_close(HelpPopups *h, int entry) {
    for (int i = 0; i < h->count; i++) {
        HelpPopup *p = &h->p[i];
        if (p->entry != entry) continue;
        if (p->state == HELP_OPENING) p->state = HELP_FREE;
        else if (p->state == HELP_SHOWN) help_start_close(p);
    }
}

/* MN9HUD.EndAllCokInfo (PlayerDied). */
static inline void help_close_all(HelpPopups *h) {
    for (int i = 0; i < h->count; i++) help_close(h, h->p[i].entry);
}

static inline void help_update(HelpPopups *h, float dt) {
    for (int i = 0; i < h->count; i++) {
        HelpPopup *p = &h->p[i];
        p->t += dt;
        if (p->state == HELP_OPENING && p->t >= h->text_time) {
            p->state = HELP_SHOWN;
            p->t -= h->text_time;
            p->seq = ++h->next_seq;
        } else if (p->state == HELP_SHOWN && help_entries[p->entry].wait_ms >= 0 &&
                   p->t * 1000.0f >= (float)help_entries[p->entry].wait_ms) {
            help_start_close(p);
        } else if (p->state == HELP_CLOSING && p->t >= (HELP_FRAMES - 1 - (h->text_time * HELP_FPS + 1)) / HELP_FPS) {
            p->state = HELP_FREE;  /* EndPlay */
        }
    }
    int n = 0;
    for (int i = 0; i < h->count; i++)
        if (h->p[i].state != HELP_FREE) h->p[n++] = h->p[i];
    h->count = n;
    int members = 0;
    for (int i = 0; i < n; i++) members += h->p[i].state == HELP_SHOWN;
    for (int i = 0; i < n; i++) {
        HelpPopup *p = &h->p[i];
        if (p->state != HELP_SHOWN) continue;
        int index = 0;
        for (int k = 0; k < n; k++) index += h->p[k].state == HELP_SHOWN && h->p[k].seq < p->seq;
        p->offset = h->row_height * ((float)index - (float)(members - 1) * 0.5f);
    }
}

/* The movie frame of a pop-up. */
static inline int help_frame(const HelpPopups *h, const HelpPopup *p) {
    const int text = (int)(h->text_time * HELP_FPS + 0.5f);
    if (p->state == HELP_OPENING) {
        const int f = (int)(p->t * HELP_FPS);
        return f < text ? f : text - 1;
    }
    if (p->state == HELP_SHOWN) return text;
    const int f = text + 1 + (int)(p->t * HELP_FPS);
    return f < HELP_FRAMES ? f : HELP_FRAMES - 1;
}

/* ---- RichTextSetText ---- */

/* Optional per-translation-unit resolver: action index -> effective icon.
    Legacy callers retain the defaults until they register their binding model. */
static int (*help_binding_icon)(int action);
static inline void help_set_binding_icon(int (*resolve)(int)) { help_binding_icon = resolve; }

/* Button of a '[' at s: GetButtonID, else GetActionID -> GetButtonIDFromActionID; sets the tag length. */
static inline int help_tag_icon(const char *s, size_t *len) {
    for (int i = 0; i < HELP_GAMEPAD_TAGS; i++)
        if (!strncmp(s, help_gamepad_tags[i], strlen(help_gamepad_tags[i]))) {
            *len = strlen(help_gamepad_tags[i]);
            return i;
        }
    for (int i = 0; i < HELP_ACTION_TAGS; i++)
        if (!strncmp(s, help_action_tags[i], strlen(help_action_tags[i]))) {
            *len = strlen(help_action_tags[i]);
            return help_binding_icon ? help_binding_icon(i) : help_action_icons[i];
        }
    return -1;
}

typedef struct {
    int icon;           /* -1 = text */
    const char *s;
    size_t n;
    float x;
} HelpRun;

#define HELP_MAX_RUNS 32

/* A text run's width: Windows-1252 bytes in the pop-up font, or UTF-8 through the selected language's font scaled to
   it (ASCII it lacks comes from the pop-up font). Highlight markers 11/12 have no width. */
static inline float help_text_width(const MessageFont *f, const char *s, size_t n, int unicode) {
    if (!unicode) return msg_text_width(f, s, n);
    const float scale = f->pitch / g_language_font.pitch;
    float w = 0.0f;
    for (const char *c = s, *end = s + n; c < end;) {
        const uint32_t code = language_next(&c, end);
        const LanguageGlyph *g = language_glyph(code);
        if (g) w += g->advance * scale;
        else if (code >= f->first && code < f->first + f->count && code < 127) w += f->glyphs[code - f->first].advance;
    }
    return w;
}

/* AddTextMC / AddButtonMC for one line: x advances by each text clip's textWidth and each button clip's _width. */
static inline int help_layout_line(const HelpAssets *a, const char *line, size_t len, int unicode, HelpRun *runs,
                                   float *right) {
    const HelpLayout *l = &a->layout;
    int n = 0;
    float x = l->text_x, end = l->text_x;
    size_t at = 0, from = 0;
    while (n < HELP_MAX_RUNS - 2) {
        const char *open = memchr(line + from, '[', len - from);
        if (!open) {
            if (at < len) {
                runs[n++] = (HelpRun){-1, line + at, len - at, x};
                end = x + help_text_width(&a->font, line + at, len - at, unicode);
            }
            break;
        }
        size_t tag = 0;
        const int icon = help_tag_icon(open, &tag);
        if (icon < 0 || open + tag > line + len || (uint32_t)icon >= a->icon_count || a->icons[icon].texture < 0) {
            from = (size_t)(open - line) + 1;
            continue;
        }
        const size_t before = (size_t)(open - line) - at;
        runs[n++] = (HelpRun){-1, line + at, before, x};
        x += help_text_width(&a->font, line + at, before, unicode);
        runs[n++] = (HelpRun){icon, NULL, 0, x};
        x += a->icons[icon].width;
        end = x;
        at = from = (size_t)(open - line) + tag;
    }
    *right = end;
    return n;
}

static inline void help_xform_point(const float m[6], float x, float y, float out[2]) {
    out[0] = m[0] * x + m[2] * y + m[4];
    out[1] = m[1] * x + m[3] * y + m[5];
}

static inline int help_box_quad(const MessageXform *x, int texture, float w, float h, MessageQuad *q) {
    const float c[4][2] = {{0, 0}, {w, 0}, {w, h}, {0, h}};
    q->texture = texture;
    for (int k = 0; k < 4; k++) help_xform_point(x->m, c[k][0], c[k][1], q->corners[k]);
    q->uv[0] = q->uv[1] = 0.0f;
    q->uv[2] = q->uv[3] = 1.0f;
    for (int k = 0; k < 4; k++) q->mul[k] = fminf(fmaxf(x->mul[k], 0.0f), 1.0f);
    for (int k = 0; k < 3; k++) q->add[k] = fminf(fmaxf(x->add[k], 0.0f), 1.0f);
    return 1;
}

/* One glyph of the pop-up font at (x, y), or false if it has none for c. */
static inline int help_glyph_quad(const HelpAssets *a, unsigned c, float x, float y, const float rgb[3], float *advance,
                                  MessageQuad *q) {
    const MessageFont *f = &a->font;
    if (c < f->first || c >= f->first + f->count) return 0;
    const MessageGlyph *g = &f->glyphs[c - f->first];
    const float raster = msg_font_texel_scale(f);
    const LevelTexture *atlas = &a->textures[f->texture];
    *advance = g->advance;
    if (c == ' ') return 0;
    const float gx = floorf(x + 0.5f), gy = floorf(y + 0.5f);
    *q = (MessageQuad){f->texture, {{gx, gy}, {gx + g->w * raster, gy}, {gx + g->w * raster, gy + g->h * raster}, {gx, gy + g->h * raster}},
                       {(float)g->x / atlas->width, (float)g->y / atlas->height,
                        (float)(g->x + g->w) / atlas->width, (float)(g->y + g->h) / atlas->height},
                       {rgb[0], rgb[1], rgb[2], 1}, {0, 0, 0}};
    return 1;
}

/* A translation's highlight (TFArray) colour; the native table keeps its own ranges for English. */
#define HELP_TRANSLATED_HIGHLIGHT 0xff9600u

/* The band, buttons and text of every open pop-up (older ones first); returns the quad count. */
static inline int help_quads(const HelpAssets *a, const HelpPopups *h, MessageQuad *out, int max) {
    if (!a->blob) return 0;
    const HelpLayout *l = &a->layout;
    const MessageFont *f = &a->font;
    const float unicode_scale = g_language_font.pitch > 0 ? f->pitch / g_language_font.pitch : 1.0f;
    int n = 0;
    for (int i = 0; i < h->count; i++) {
        const HelpPopup *p = &h->p[i];
        const float ox = l->info_x, oy = l->info_y + p->offset;
        const MessageXform origin = {{1, 0, 0, 1, ox, oy}, {1, 1, 1, 1}, {0, 0, 0}};
        MessageXform band;
        msg_xform_mul(&origin, &a->frames[help_frame(h, p)], &band);
        for (uint32_t k = 0; k < a->part_count && n < max; k++) {
            MessageXform x;
            msg_xform_mul(&band, &a->parts[k].xf, &x);
            n += help_box_quad(&x, a->parts[k].texture, a->parts[k].w, a->parts[k].h, &out[n]);
        }
        if (p->state != HELP_SHOWN) continue;
        const HelpEntry *entry = &help_entries[p->entry];
        const HelpHighlight *mark = &help_highlights[p->entry];
        const char *translated = language_lookup(entry->text, strlen(entry->text), NULL);
        const int unicode = translated && language_unicode();
        const uint32_t color = translated ? HELP_TRANSLATED_HIGHLIGHT : mark->color;
        const float white[3] = {1, 1, 1}, lit[3] = {(float)(color >> 16 & 255) / 255.0f,
                                                    (float)(color >> 8 & 255) / 255.0f, (float)(color & 255) / 255.0f};
        const char *text = translated ? translated : entry->text;
        int marked = 0;
        for (int row = 0; text && n < max; row++) {
            const char *nl = strchr(text, '\n');
            const size_t len = nl ? (size_t)(nl - text) : strlen(text);
            HelpRun runs[HELP_MAX_RUNS];
            float right;
            const int count = help_layout_line(a, text, len, unicode, runs, &right);
            float shift = l->align ? l->text_x + l->text_width - right : 0.0f;
            if (l->align == 1) shift *= 0.5f;
            const float y = oy + l->text_y + l->line_height * (float)row;
            for (int r = 0; r < count && n < max; r++) {
                const float x = ox + runs[r].x + shift;
                if (runs[r].icon >= 0) {
                    const HelpIcon *icon = &a->icons[runs[r].icon];
                    const MessageXform xf = {{icon->m[0], icon->m[1], icon->m[2], icon->m[3], icon->m[4] + x, icon->m[5] + y},
                                             {1, 1, 1, 1}, {0, 0, 0}};
                    n += help_box_quad(&xf, icon->texture, icon->w, icon->h, &out[n]);
                    continue;
                }
                float gx0 = x + l->glyph_x;
                const float gy = y + l->glyph_y;
                if (unicode) {
                    for (const char *c = runs[r].s, *end = c + runs[r].n; c < end && n < max;) {
                        const uint32_t code = language_next(&c, end);
                        if (code == 11 || code == 12) { marked = code == 11; continue; }
                        const float *rgb = marked ? lit : white;
                        const LanguageGlyph *g = language_glyph(code);
                        float advance = 0.0f;
                        if (!g) {
                            if (code < 127) n += help_glyph_quad(a, code, gx0, gy, rgb, &advance, &out[n]);
                            gx0 += advance;
                            continue;
                        }
                        const float x0 = floorf(gx0 + 0.5f), y0 = floorf(gy + 0.5f);
                        const float raster = g_language_font.texel_scale > 0 ? g_language_font.texel_scale : 1;
                        const float w = g->width * unicode_scale * raster, gh = g->height * unicode_scale * raster;
                        gx0 += g->advance * unicode_scale;
                        if (code == ' ' || g->texture >= g_language_font.texture_count) continue;
                        const LanguageTexture *page = &g_language_font.textures[g->texture];
                        out[n++] = (MessageQuad){LANGUAGE_TEXTURE_BASE + (int)g->texture,
                                                 {{x0, y0}, {x0 + w, y0}, {x0 + w, y0 + gh}, {x0, y0 + gh}},
                                                 {(float)g->x / page->width, (float)g->y / page->height,
                                                  (float)(g->x + g->width) / page->width,
                                                  (float)(g->y + g->height) / page->height},
                                                 {rgb[0], rgb[1], rgb[2], 1}, {0, 0, 0}};
                    }
                    continue;
                }
                for (size_t c = 0; c < runs[r].n && n < max; c++) {
                    const unsigned ch = (unsigned char)runs[r].s[c];
                    if (ch == 11 || ch == 12) { marked = ch == 11; continue; }
                    const ptrdiff_t at = runs[r].s + c - entry->text;
                    const int colored = translated ? marked : at >= mark->from && at < mark->to;
                    float advance = 0.0f;
                    n += help_glyph_quad(a, ch, gx0, gy, colored ? lit : white, &advance, &out[n]);
                    gx0 += advance;
                }
            }
            text = nl ? nl + 1 : NULL;
        }
    }
    return n;
}

#endif
