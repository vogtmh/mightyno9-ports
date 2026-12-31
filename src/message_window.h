#ifndef MN9_MESSAGE_WINDOW_H
#define MN9_MESSAGE_WINDOW_H
/* The dialogue window: MN9UICokMessage's page sequencing and the CokMessage movie (tools/export_message.py ->
   message.bin). A message is one TMDA array (e.g. TutorialStage.int MS0005); each page shows its whole text when
   its voice starts and ends when the voice does (DispTime 0, SwitchTime 0, no typewriter, no Next prompt).
   The runtime builds view-space quads; textures are premultiplied and drawn like src/start_effect.h:
     pass 1: texture * (mul.rgb * mul.a, mul.a), blend ONE / ONE_MINUS_SRC_ALPHA
     pass 2: silhouette * (add.rgb * mul.a, 0), blend ONE / ONE   (only if add > 0: the window's white flash) */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "file_io.h"
#include "language.h"
#include "level.h"

enum { MSG_WINDOW_CAPTION = 1, MSG_WINDOW_CONNECTION = 2 };               /* EWindowType */
enum { MSG_CHARA_PLAYER, MSG_CHARA_NPC, MSG_CHARA_BOSS, MSG_CHARA_OTHER };  /* ECharaType */

/* One TMDA entry; cue is the voice's audio.bin cue name. */
typedef struct {
    int chara_type, chara_no, window;
    const char *name, *text, *cue;
} MessagePage;

/* CokMessage frame labels per window (index EWindowType - 1): name field placed, 'message' (text + PlayVoice),
   'close', EndWait. 'close2' (StopVoice, SEClose) is the frame after 'close'. Checked against message.bin. */
static const int msg_name_frame[2] = {30, 15}, msg_text_frame[2] = {31, 16}, msg_close_frame[2] = {33, 18},
                 msg_end_frame[2] = {48, 28};
#define MSG_FPS 60.0f
#define MSG_NO_VOICE_TIME 2.8f  /* without audio.bin */

enum { MSG_IDLE, MSG_OPENING, MSG_SHOWING, MSG_CLOSING };

typedef struct {
    const MessagePage *pages;
    const AudioBank *bank;
    const AudioBank *voices;  /* page voices missing from bank (a stage package's; played with audio_play_bank_cue) */
    int last;         /* the message's last page */
    int page;         /* page in the window, -1 = none */
    int next;         /* while closing: the page the window reopens with, -1 = the message ends */
    int state;
    float t;          /* seconds in the state */
    float window_t;   /* seconds since the window opened */
    float voice;      /* the shown page's voice length */
    int close_sound;
    int end_page;     /* 'EndPage<n>' this update: the page that finished, -1 = none */
    int ended;        /* 'EndMessage' this update */
} MessagePlayer;

static inline float message_cue_duration(const AudioBank *bank, int cue) {
    if (!bank || cue < 0 || (uint32_t)cue >= bank->cue_count) return 0.0f;
    const AudioCue *q = &bank->cues[cue];
    float best = 0.0f;
    for (uint32_t v = 0; v < q->variant_count; v++) {
        const AudioVariant *variant = &q->variants[v];
        for (uint32_t l = 0; l < variant->layer_count; l++) {
            const AudioLayer *layer = &variant->layers[l];
            if (layer->wave < 0 || (uint32_t)layer->wave >= bank->wave_count) continue;
            const float pitch = layer->pitch_min > 0.01f ? layer->pitch_min : 1.0f;
            best = fmaxf(best, audio_language_wave(&bank->waves[layer->wave], audio_language_get())->duration / pitch);
        }
    }
    return best;
}

static inline void message_init(MessagePlayer *m, const AudioBank *bank) {
    memset(m, 0, sizeof(*m));
    m->bank = bank;
    m->page = m->next = m->end_page = -1;
}

static inline void msg_play(const MessagePlayer *m, AudioMixer *mixer, const char *cue_name) {
    const int cue = m->bank && cue_name ? audio_find_cue(m->bank, cue_name) : -1;
    if (mixer && cue >= 0) audio_play(mixer, cue, 1.0f);
}

/* Init: Connection() plays SEOpen (PlaySEOpenConnection); Caption()'s PlaySEOpen is empty. */
static inline void msg_open_window(MessagePlayer *m, AudioMixer *mixer, int page) {
    m->page = page;
    m->next = -1;
    m->state = MSG_OPENING;
    m->t = m->window_t = 0.0f;
    m->close_sound = 0;
    if (m->pages[page].window == MSG_WINDOW_CONNECTION) msg_play(m, mixer, "message_open");
}

/* 'message': the whole text at once and PlayVoice; WaitVoice ends the page with the voice. */
static inline void msg_show(MessagePlayer *m, AudioMixer *mixer, int page) {
    const char *name = m->pages[page].cue;
    const AudioBank *from = m->bank;
    int cue = from && name ? audio_find_cue(from, name) : -1;
    if (cue < 0 && m->voices && name) cue = audio_find_cue(from = m->voices, name);
    const float voice = message_cue_duration(from, cue);
    m->page = page;
    m->state = MSG_SHOWING;
    m->voice = voice > 0.0f ? voice : MSG_NO_VOICE_TIME;
    if (mixer && cue >= 0) {
        if (from == m->bank) audio_play(mixer, cue, 1.0f);
        else audio_play_bank_cue(mixer, cue, 1.0f);
    }
}

/* MN9UICokMessage.NextMessage (bNotCloseForCharaNo/Name unset): another CharaNo, name or window type reopens. */
static inline int msg_reopens(const MessagePage *a, const MessagePage *b) {
    return a->chara_no != b->chara_no || strcmp(a->name, b->name) != 0 || a->window != b->window;
}

/* GFxAction_OpenMovieArchetype: pages[first .. first + count - 1]. */
static inline void message_open(MessagePlayer *m, AudioMixer *mixer, const MessagePage *pages, int first, int count) {
    m->pages = pages;
    m->last = first + count - 1;
    msg_open_window(m, mixer, first);
}

/* Closed at once (skipped cutscene). */
static inline void message_stop(MessagePlayer *m) {
    m->state = MSG_IDLE;
    m->page = m->next = -1;
}

static inline int message_active(const MessagePlayer *m) { return m->state != MSG_IDLE; }

/* An optional hold keeps the current page visible after its voice, only between pages. */
static inline void message_update_with_hold(MessagePlayer *m, AudioMixer *mixer, float dt, float page_hold) {
    m->end_page = -1;
    m->ended = 0;
    if (m->state == MSG_IDLE) return;
    m->t += dt;
    m->window_t += dt;
    const float tick = 1.0f / MSG_FPS;
    if (m->state == MSG_OPENING) {
        const float at = msg_text_frame[m->pages[m->page].window - 1] * tick;
        if (m->t >= at) {
            m->t -= at;
            msg_show(m, mixer, m->page);
        }
    }
    const float page_end = m->voice + (m->page < m->last ? page_hold : 0.0f);
    if (m->state == MSG_SHOWING && m->t >= page_end) {
        /* EndDispMessage: 'EndPage<n>', then GotoNext. */
        m->t -= page_end;
        m->end_page = m->page;
        if (m->page < m->last && !msg_reopens(&m->pages[m->page], &m->pages[m->page + 1])) {
            msg_show(m, mixer, m->page + 1);  /* ENCTYPE_MESSAGE_ONLY: 'message' again */
        } else {
            m->state = MSG_CLOSING;           /* ENCTYPE_REOPEN_WINDOW / ENCTYPE_END: 'close' */
            m->next = m->page < m->last ? m->page + 1 : -1;
        }
    }
    if (m->state == MSG_CLOSING) {
        const int w = m->pages[m->page].window - 1;
        const float end = (msg_end_frame[w] - msg_close_frame[w]) * tick;
        if (!m->close_sound && m->t >= tick) {
            m->close_sound = 1;
            msg_play(m, mixer, "message_close");
        }
        if (m->next < 0 && m->t >= end) {
            m->ended = 1;  /* EndWait: 'EndMessage' */
            message_stop(m);
        } else if (m->next >= 0 && m->t >= end + tick) {
            /* EndWait with SwitchTime 0 plays on: the movie loops to 'open' with the next page. */
            const float carry = m->t - end - tick;
            msg_open_window(m, mixer, m->next);
            m->t = m->window_t = carry;
        }
    }
}

static inline void message_update(MessagePlayer *m, AudioMixer *mixer, float dt) {
    message_update_with_hold(m, mixer, dt, 0.0f);
}

/* Movie frame of the window on screen, -1 = none. */
static inline int message_frame(const MessagePlayer *m) {
    if (m->state == MSG_IDLE || m->page < 0) return -1;
    const int w = m->pages[m->page].window - 1, tick = (int)(m->t * MSG_FPS);
    if (m->state == MSG_OPENING) return tick < msg_text_frame[w] - 1 ? tick : msg_text_frame[w] - 1;
    if (m->state == MSG_SHOWING) return msg_text_frame[w];
    return msg_close_frame[w] + tick < msg_end_frame[w] ? msg_close_frame[w] + tick : msg_end_frame[w];
}

/* ---- message.bin ---- */

#define MSG_MAX_TEXTURES 48
#define MSG_MAX_PARTS 8
#define MSG_MAX_FONTS 4
#define MSG_MAX_QUADS 320

typedef struct {
    float m[6], mul[4], add[3];
} MessageXform;

typedef struct {
    int32_t texture;  /* -1 = the page's portrait */
    float w, h;
    uint32_t frames;
    const MessageXform *xf;
} MessagePart;

typedef struct {
    float x, y, width;
    int32_t align, font;
} MessageField;

typedef struct {
    uint32_t frames, part_count;
    const MessageXform *xf;
    MessagePart parts[MSG_MAX_PARTS];
    MessageField name, text;
    uint32_t name_frame, text_frame, close_frame, end_frame;
} MessageWindow;

typedef struct {
    uint16_t x, y, w, h; /* Atlas texels. */
    float advance;      /* Logical view pixels. */
} MessageGlyph;

typedef struct {
    float size, pitch, kerning;
    uint32_t cell;      /* Logical height; glyph cells may contain more raster texels. */
    int32_t texture;
    uint32_t first, count;
    const MessageGlyph *glyphs;
} MessageFont;

typedef struct {
    char label[16];
    int32_t texture;
} MessageFace;

typedef struct {
    uint32_t texture_count, face_count, font_count;
    LevelTexture textures[MSG_MAX_TEXTURES], silhouettes[MSG_MAX_TEXTURES];
    const MessageFace *faces;
    MessageWindow windows[2];
    MessageFont fonts[MSG_MAX_FONTS];
    uint8_t *blob, *silhouette_data;
} MessageAssets;

static inline void message_assets_free(MessageAssets *a) {
    free(a->blob);
    free(a->silhouette_data);
    memset(a, 0, sizeof(*a));
}

static inline const void *msg_take(const uint8_t *d, size_t size, size_t *o, size_t n) {
    if (*o + n > size) return NULL;
    const void *p = d + *o;
    *o += n;
    return p;
}

static inline int message_assets_load(MessageAssets *a, const char *path) {
    language_init(path);
    memset(a, 0, sizeof(*a));
    size_t size = 0, o = 0;
    uint8_t *d = file_read_all(path, &size);
    const uint32_t *h = d ? msg_take(d, size, &o, 20) : NULL;
    if (!h || memcmp(d, "MN9M", 4) || h[1] != 1 || h[2] > MSG_MAX_TEXTURES || !h[3] || !h[4] || h[4] > MSG_MAX_FONTS)
        goto fail;
    a->blob = d;
    a->texture_count = h[2], a->face_count = h[3], a->font_count = h[4];
    size_t silhouette_bytes = 0;
    for (uint32_t i = 0; i < a->texture_count; i++) {
        const uint16_t *wh = msg_take(d, size, &o, 4);
        if (!wh) goto fail;
        const uint32_t bytes = (uint32_t)wh[0] * wh[1] * 4;
        const uint8_t *px = msg_take(d, size, &o, bytes);
        if (!px) goto fail;
        a->textures[i] = (LevelTexture){TEX_RGBA8, wh[0], wh[1], 1, bytes, px, 0};
        silhouette_bytes += bytes;
    }
    if (!(a->faces = msg_take(d, size, &o, (size_t)a->face_count * sizeof(MessageFace)))) goto fail;
    for (uint32_t i = 0; i < a->face_count; i++)
        if (a->faces[i].texture < 0 || (uint32_t)a->faces[i].texture >= a->texture_count) goto fail;
    for (int w = 0; w < 2; w++) {
        MessageWindow *win = &a->windows[w];
        const uint32_t *n = msg_take(d, size, &o, 4);
        if (!n || !*n || !(win->xf = msg_take(d, size, &o, (size_t)*n * sizeof(MessageXform)))) goto fail;
        win->frames = *n;
        if (!(n = msg_take(d, size, &o, 4)) || *n > MSG_MAX_PARTS) goto fail;
        win->part_count = *n;
        for (uint32_t p = 0; p < win->part_count; p++) {
            MessagePart *part = &win->parts[p];
            const uint8_t *rec = msg_take(d, size, &o, 16);
            if (!rec) goto fail;
            memcpy(&part->texture, rec, 4);
            memcpy(&part->w, rec + 4, 4);
            memcpy(&part->h, rec + 8, 4);
            memcpy(&part->frames, rec + 12, 4);
            if (!part->frames || part->texture >= (int32_t)a->texture_count || part->texture < -1 ||
                !(part->xf = msg_take(d, size, &o, (size_t)part->frames * sizeof(MessageXform))))
                goto fail;
        }
        const MessageField *f = msg_take(d, size, &o, 2 * sizeof(MessageField));
        const uint32_t *frames = msg_take(d, size, &o, 16);
        if (!f || !frames) goto fail;
        win->name = f[0];
        win->text = f[1];
        win->name_frame = frames[0], win->text_frame = frames[1], win->close_frame = frames[2], win->end_frame = frames[3];
        if ((int)win->name_frame != msg_name_frame[w] || (int)win->text_frame != msg_text_frame[w] ||
            (int)win->close_frame != msg_close_frame[w] || (int)win->end_frame != msg_end_frame[w] ||
            win->frames != win->end_frame + 1 || (uint32_t)win->name.font >= a->font_count ||
            (uint32_t)win->text.font >= a->font_count)
            goto fail;
    }
    for (uint32_t i = 0; i < a->font_count; i++) {
        MessageFont *f = &a->fonts[i];
        const uint8_t *rec = msg_take(d, size, &o, 28);
        if (!rec) goto fail;
        memcpy(&f->size, rec, 12);
        memcpy(&f->cell, rec + 12, 4);
        memcpy(&f->texture, rec + 16, 4);
        memcpy(&f->first, rec + 20, 8);
        if (f->texture < 0 || (uint32_t)f->texture >= a->texture_count ||
            !(f->glyphs = msg_take(d, size, &o, (size_t)f->count * sizeof(MessageGlyph))))
            goto fail;
    }
    if (!(a->silhouette_data = malloc(silhouette_bytes ? silhouette_bytes : 1))) goto fail;
    for (uint32_t i = 0, at = 0; i < a->texture_count; i++) {
        const LevelTexture *t = &a->textures[i];
        uint8_t *out = a->silhouette_data + at;
        for (uint32_t k = 0; k < t->size; k += 4) out[k] = out[k + 1] = out[k + 2] = out[k + 3] = t->data[k + 3];
        a->silhouettes[i] = *t;
        a->silhouettes[i].data = out;
        at += t->size;
    }
    return 0;
fail:
    free(d);
    memset(a, 0, sizeof(*a));
    return -1;
}

/* faceChara label (SetFace: Pl/Npc/Bs/Other + two-digit CharaNo) -> texture, -1 = none. */
static inline int message_face_texture(const MessageAssets *a, const MessagePage *p) {
    static const char *const prefix[4] = {"Pl", "Npc", "Bs", "Other"};
    char label[16];
    if (p->chara_type < 0 || p->chara_type > 3) return -1;
    snprintf(label, sizeof(label), "%s%02d", prefix[p->chara_type], p->chara_no % 100);
    for (uint32_t i = 0; i < a->face_count; i++)
        if (!strncmp(a->faces[i].label, label, sizeof(label))) return a->faces[i].texture;
    return -1;
}

/* A view-space quad: corners TL TR BR BL, uv = u0 v0 u1 v1. */
typedef struct {
    int texture;
    float corners[4][2], uv[4];
    float mul[4], add[3];
} MessageQuad;

static inline void msg_xform_mul(const MessageXform *p, const MessageXform *c, MessageXform *out) {
    const float *a = p->m, *b = c->m;
    MessageXform r;
    r.m[0] = a[0] * b[0] + a[2] * b[1];
    r.m[1] = a[1] * b[0] + a[3] * b[1];
    r.m[2] = a[0] * b[2] + a[2] * b[3];
    r.m[3] = a[1] * b[2] + a[3] * b[3];
    r.m[4] = a[0] * b[4] + a[2] * b[5] + a[4];
    r.m[5] = a[1] * b[4] + a[3] * b[5] + a[5];
    for (int i = 0; i < 4; i++) r.mul[i] = p->mul[i] * c->mul[i];
    for (int i = 0; i < 3; i++) r.add[i] = c->add[i] * p->mul[i] + p->add[i];
    *out = r;
}

static inline float msg_font_texel_scale(const MessageFont *f) {
    return f->cell && f->count && f->glyphs[0].h ? (float)f->cell / f->glyphs[0].h : 1.0f;
}

static inline float msg_text_width(const MessageFont *f, const char *s, size_t n) {
    float w = 0.0f;
    for (size_t i = 0; i < n; i++) {
        const unsigned c = (unsigned char)s[i];
        if (c >= f->first && c < f->first + f->count) w += f->glyphs[c - f->first].advance;
    }
    return n ? w - f->kerning : 0.0f;
}

static inline int msg_unicode_quads(const MessageFont *font, const MessageField *field, const char *text,
                                     MessageQuad *out, int count, int maximum) {
    const float base = font->pitch / g_language_font.pitch;
    float top = field->y;
    for (const char *line = text; line && count < maximum; top += font->pitch) {
        const char *end = strchr(line, '\n');
        if (!end) end = line + strlen(line);
        float width = 0;
        for (const char *cursor = line; cursor < end;) {
            const LanguageGlyph *glyph = language_glyph(language_next(&cursor, end));
            if (glyph) width += glyph->advance * base;
        }
        const float fit = field->width > 0 && width > field->width ? field->width / width : 1;
        const float scale = base * fit;
        float left = field->x + (field->align == 2 ? (field->width - width * fit) * 0.5f : 0);
        for (const char *cursor = line; cursor < end && count < maximum;) {
            const uint32_t code = language_next(&cursor, end);
            const LanguageGlyph *glyph = language_glyph(code);
            if (!glyph) continue;
            const LanguageTexture *texture = &g_language_font.textures[glyph->texture];
            const float x = floorf(left + 0.5f), y = floorf(top + 0.5f);
            left += glyph->advance * scale;
            if (code == ' ') continue;
            const float raster = g_language_font.texel_scale > 0 ? g_language_font.texel_scale : 1;
            const float width_px = glyph->width * scale * raster, height_px = glyph->height * scale * raster;
            out[count++] = (MessageQuad){LANGUAGE_TEXTURE_BASE + (int)glyph->texture,
                {{x,y},{x+width_px,y},{x+width_px,y+height_px},{x,y+height_px}},
                {(float)glyph->x/texture->width, (float)glyph->y/texture->height,
                 (float)(glyph->x+glyph->width)/texture->width, (float)(glyph->y+glyph->height)/texture->height},
                {1,1,1,1},{0,0,0}};
        }
        line = *end ? end + 1 : NULL;
    }
    return count;
}

/* Glyphs sit on whole view pixels, as the atlas was scaled for them. */
static inline int msg_text_quads(const MessageAssets *a, const MessageField *field, const char *text, MessageQuad *out,
                                 int n, int max) {
    const char *translated = text ? language_lookup(text, strlen(text), NULL) : NULL;
    if (translated) text = translated;
    const MessageFont *f = &a->fonts[field->font];
    if (translated && g_language.selected >= LANGUAGE_LATIN_COUNT && g_language_font.glyph_count)
        return msg_unicode_quads(f, field, text, out, n, max);
    const LevelTexture *atlas = &a->textures[f->texture];
    float y = field->y;
    for (const char *line = text; line && n < max; y += f->pitch) {
        const char *end = strchr(line, '\n');
        const size_t len = end ? (size_t)(end - line) : strlen(line);
        const float width = msg_text_width(f, line, len);
        const float scale = translated && field->width > 0 && width > field->width ? field->width / width : 1;
        float x = field->x;
        if (field->align == 2) x += (field->width - width * scale) * 0.5f;
        for (size_t i = 0; i < len && n < max; i++) {
            const unsigned c = (unsigned char)line[i];
            if (c < f->first || c >= f->first + f->count) continue;
            const MessageGlyph *g = &f->glyphs[c - f->first];
            const float raster = msg_font_texel_scale(f);
            const float gx = floorf(x + 0.5f), gy = floorf(y + 0.5f);
            x += g->advance * scale;
            if (c == ' ') continue;
            MessageQuad *q = &out[n++];
            *q = (MessageQuad){f->texture, {{gx, gy}, {gx + g->w * raster * scale, gy}, {gx + g->w * raster * scale, gy + g->h * raster}, {gx, gy + g->h * raster}},
                               {(float)g->x / atlas->width, (float)g->y / atlas->height,
                                (float)(g->x + g->w) / atlas->width, (float)(g->y + g->h) / atlas->height},
                               {1, 1, 1, 1}, {0, 0, 0}};
        }
        line = end ? end + 1 : NULL;
    }
    return n;
}

/* The window, portrait and text of the player's current frame; returns the quad count. */
static inline int message_quads(const MessageAssets *a, const MessagePlayer *m, MessageQuad *out, int max) {
    const int frame = message_frame(m);
    if (frame < 0) return 0;
    const MessagePage *page = &m->pages[m->page];
    const MessageWindow *w = &a->windows[page->window - 1];
    const MessageXform *outer = &w->xf[frame < (int)w->frames ? frame : (int)w->frames - 1];
    const int window_tick = (int)(m->window_t * MSG_FPS);
    int n = 0;
    for (uint32_t p = 0; p < w->part_count && n < max; p++) {
        const MessagePart *part = &w->parts[p];
        const int texture = part->texture >= 0 ? part->texture : message_face_texture(a, page);
        if (texture < 0) continue;
        MessageXform x;
        msg_xform_mul(outer, &part->xf[part->frames > 1 ? (uint32_t)window_tick % part->frames : 0], &x);
        if (x.mul[3] <= 0.0f) continue;
        MessageQuad *q = &out[n++];
        const float c[4][2] = {{0, 0}, {part->w, 0}, {part->w, part->h}, {0, part->h}};
        q->texture = texture;
        for (int k = 0; k < 4; k++) {
            q->corners[k][0] = x.m[0] * c[k][0] + x.m[2] * c[k][1] + x.m[4];
            q->corners[k][1] = x.m[1] * c[k][0] + x.m[3] * c[k][1] + x.m[5];
        }
        q->uv[0] = q->uv[1] = 0.0f;
        q->uv[2] = q->uv[3] = 1.0f;
        for (int k = 0; k < 4; k++) q->mul[k] = fminf(fmaxf(x.mul[k], 0.0f), 1.0f);
        for (int k = 0; k < 3; k++) q->add[k] = fminf(fmaxf(x.add[k], 0.0f), 1.0f);
    }
    if (frame >= (int)w->name_frame && frame < (int)w->close_frame) n = msg_text_quads(a, &w->name, page->name, out, n, max);
    if (m->state == MSG_SHOWING) n = msg_text_quads(a, &w->text, page->text, out, n, max);
    return n;
}

#endif
