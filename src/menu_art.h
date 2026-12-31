#ifndef MN9_MENU_ART_H
#define MN9_MENU_ART_H
/* The pause menu, game options, confirmation, tip viewer and save files in the original artwork (tools/export_menu.py ->
   menu.bin). Each frame builds view-space quads for the PauseMenu state (src/pause_menu.h); textures are premultiplied
   and drawn like src/message_window.h:
     pass 1: texture * (mul.rgb * mul.a, mul.a), blend ONE / ONE_MINUS_SRC_ALPHA
     pass 2: silhouette * (add.rgb * mul.a, 0), blend ONE / ONE   (only if add > 0: the selection shines)
   The options screen, tip viewer and save files sit on Wallpaper (wallpaper.bin, a src/start_effect.h movie) which each
   build draws first; on the Controls tab each build draws its controls diagram over the window. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "frontend.h"
#include "level.h"
#include "message_window.h"
#include "pause_menu.h"

/* Piece and spot names in menu.bin. Buttons are (plate, plate when selected, shine). */
#define MENU_PIECES(X)                                                                                                 \
    X(PAUSE_FRAME5, "pause_frame5") X(PAUSE_FRAME4, "pause_frame4") X(PAUSE_FRAME3, "pause_frame3")                    \
    X(PAUSE_BUTTON, "pause_button") X(PAUSE_BUTTON_OVER, "pause_button_over") X(PAUSE_BUTTON_SHINE, "pause_button_shine") \
    X(POPUP_BLACK, "popup_black") X(POPUP_WINDOW, "popup_window")                                                      \
    X(POPUP_BUTTON, "popup_button") X(POPUP_BUTTON_OVER, "popup_button_over") X(POPUP_BUTTON_SHINE, "popup_button_shine") \
    X(OPT_BACKDROP, "options_backdrop") X(OPT_BODY, "options_body") X(OPT_L, "options_l") X(OPT_R, "options_r")        \
    X(OPT_TABS1, "options_tabs1") X(OPT_TABS2, "options_tabs2") X(OPT_TABS3, "options_tabs3")                          \
    X(OPT_TABS4, "options_tabs4") X(OPT_TABS1_OVER, "options_tabs1_over") X(OPT_TABS2_OVER, "options_tabs2_over")      \
    X(OPT_TABS3_OVER, "options_tabs3_over") X(OPT_TABS4_OVER, "options_tabs4_over")                                    \
    X(OPT_TAB1_FOCUS, "options_tab1_focus") X(OPT_TAB2_FOCUS, "options_tab2_focus")                                    \
    X(OPT_TAB3_FOCUS, "options_tab3_focus") X(OPT_TAB4_FOCUS, "options_tab4_focus")                                    \
    X(OPT_BACK, "options_back") X(OPT_BACK_OVER, "options_back_over") X(OPT_BACK_SHINE, "options_back_shine")          \
    X(OPT_DEFAULT, "options_default") X(OPT_DEFAULT_OVER, "options_default_over")                                      \
    X(OPT_DEFAULT_SHINE, "options_default_shine")                                                                      \
    X(OPT_ROW, "options_row") X(OPT_ROW_OVER, "options_row_over") X(OPT_ROW_SHINE, "options_row_shine")                \
    X(OPT_TOGGLE_ON, "options_toggle_on") X(OPT_TOGGLE_OFF, "options_toggle_off")                                      \
    X(OPT_TOGGLE_ON_OVER, "options_toggle_on_over") X(OPT_TOGGLE_OFF_OVER, "options_toggle_off_over")                  \
    X(OPT_CHOICE, "options_choice") X(OPT_CHOICE_OVER, "options_choice_over")                                          \
    X(OPT_CHOICE_LEFT, "options_choice_left") X(OPT_CHOICE_RIGHT, "options_choice_right")                              \
    X(OPT_TIP, "options_tip") X(OPT_TIP_OVER, "options_tip_over") X(OPT_TIP_SHINE, "options_tip_shine")                \
    X(TIP_BACKDROP, "tip_backdrop") X(TIP_FRAME, "tip_frame") X(TIP_IMAGE_FRAME, "tip_image_frame")                    \
    X(TIP_BUTTON, "tip_button") X(TIP_BUTTON_OVER, "tip_button_over") X(TIP_BUTTON_SHINE, "tip_button_shine")          \
    X(TIP_DOT, "tip_dot") X(TIP_DOT_OVER, "tip_dot_over")                                                              \
    X(FILES_BACKDROP, "files_backdrop") X(FILES_SLOT, "files_slot") X(FILES_SLOT_OVER, "files_slot_over")            \
    X(FILES_SLOT_SHINE, "files_slot_shine") X(FILES_ICON, "files_icon") X(FILES_NUM1, "files_num1")                  \
    X(FILES_NUM2, "files_num2") X(FILES_NUM3, "files_num3") X(FILES_DIGIT0, "files_digit0")                          \
    X(FILES_DIGIT1, "files_digit1") X(FILES_DIGIT2, "files_digit2") X(FILES_DIGIT3, "files_digit3")                  \
    X(FILES_DIGIT4, "files_digit4") X(FILES_DIGIT5, "files_digit5") X(FILES_DIGIT6, "files_digit6")                  \
    X(FILES_DIGIT7, "files_digit7") X(FILES_DIGIT8, "files_digit8") X(FILES_DIGIT9, "files_digit9")                  \
    X(FILES_COLONS, "files_colons") X(FILES_BACK, "files_back") X(FILES_BACK_OVER, "files_back_over")                \
    X(FILES_BACK_SHINE, "files_back_shine")                                                                            \
    X(FILES_TRASH, "files_trash") X(FILES_TRASH_OVER, "files_trash_over") X(FILES_TRASH_DOWN, "files_trash_down")       \
    X(GUIDE_BAND, "guide_band") X(GUIDE_CROSS, "guide_cross") X(GUIDE_CIRCLE, "guide_circle")                           \
    X(FILES_FORM1, "files_form1") X(FILES_FORM2, "files_form2") X(FILES_FORM3, "files_form3")                        \
    X(FILES_FORM4, "files_form4") X(FILES_FORM5, "files_form5") X(FILES_FORM6, "files_form6")                        \
    X(FILES_FORM7, "files_form7") X(FILES_FORM8, "files_form8")

/* Spots: '@' names in the exporter are absolute view positions, the others offsets or text fields relative to the
   piece they label. */
#define MENU_SPOTS(X)                                                                                                  \
    X(PAUSE_MENU, "pause_menu") X(PAUSE_BUTTON, "pause_button") X(PAUSE_BUTTON_PITCH, "pause_button_pitch")            \
    X(PAUSE_BUTTON_TEXT, "pause_button_text")                                                                          \
    X(POPUP, "popup") X(POPUP_YES, "popup_yes") X(POPUP_NO, "popup_no") X(POPUP_BUTTON_TEXT, "popup_button_text")      \
    X(POPUP_QUESTION, "popup_question")                                                                                \
    X(OPT_BACKDROP, "options_backdrop") X(OPT_WINDOW, "options_window") X(OPT_TAB_TEXT, "options_tab_text")            \
    X(OPT_TAB_PITCH, "options_tab_pitch") X(OPT_BACK, "options_back") X(OPT_BACK_TEXT, "options_back_text")            \
    X(OPT_DEFAULT, "options_default") X(OPT_DEFAULT_TEXT, "options_default_text") X(OPT_ROW, "options_row")            \
    X(OPT_ROW_TEXT, "options_row_text") X(OPT_SETTING, "options_setting") X(OPT_ROW_PITCH, "options_row_pitch")        \
    X(OPT_TOGGLE_ON, "options_toggle_on") X(OPT_TOGGLE_OFF, "options_toggle_off")                                      \
    X(OPT_CHOICE_TEXT, "options_choice_text") X(OPT_TIP, "options_tip") X(OPT_TIP_TEXT, "options_tip_text")            \
    X(OPT_TIP_PITCH, "options_tip_pitch")                                                                              \
    X(TIP, "tip") X(TIP_IMAGE, "tip_image") X(TIP_BUTTON, "tip_button") X(TIP_BUTTON_TEXT, "tip_button_text")          \
    X(TIP_DOT0, "tip_dot0") X(TIP_DOT_PITCH, "tip_dot_pitch") X(TIP_TITLE, "tip_title") X(TIP_TEXT, "tip_text")        \
    X(FILES_BACKDROP, "files_backdrop") X(FILES_SLOT, "files_slot") X(FILES_SLOT_PITCH, "files_slot_pitch")          \
    X(FILES_SLOT_TEXT, "files_slot_text") X(FILES_DIFFICULTY, "files_difficulty") X(FILES_SCORE, "files_score")      \
    X(FILES_SCORE_PITCH, "files_score_pitch") X(FILES_TIME0, "files_time0") X(FILES_TIME1, "files_time1")            \
    X(FILES_TIME2, "files_time2") X(FILES_TIME3, "files_time3") X(FILES_TIME4, "files_time4")                        \
    X(FILES_TIME5, "files_time5") X(FILES_BACK, "files_back") X(FILES_BACK_TEXT, "files_back_text")                  \
    X(GUIDE_BAND, "guide_band") X(GUIDE_TEXT, "guide_text") X(FILES_TRASH, "files_trash")                            \
    X(FILES_FORM1, "files_form1") X(FILES_FORM2, "files_form2") X(FILES_FORM3, "files_form3")                        \
    X(FILES_FORM4, "files_form4") X(FILES_FORM5, "files_form5") X(FILES_FORM6, "files_form6")                        \
    X(FILES_FORM7, "files_form7") X(FILES_FORM8, "files_form8")

#define MENU_ENUM_P(id, name) MP_##id,
#define MENU_ENUM_S(id, name) MS_##id,
#define MENU_NAME(id, name) name,
enum { MENU_PIECES(MENU_ENUM_P) MENU_PIECE_COUNT };
enum { MENU_SPOTS(MENU_ENUM_S) MENU_SPOT_COUNT };

/* Tip text bytes (tools/export_menu.py): 10 line break, 11 / 12 highlight on / off, 0xE0 + i a button token. */
enum { MENU_TOKEN_ATTACK, MENU_TOKEN_JUMP, MENU_TOKEN_DASH, MENU_TOKEN_ACTION_SHIFT, MENU_TOKEN_DK, MENU_TOKEN_DK_UP,
       MENU_TOKEN_DK_DOWN, MENU_TOKEN_DK_LEFT_RIGHT, MENU_TOKEN_LS, MENU_TOKEN_LS_UP, MENU_TOKEN_LS_DOWN,
       MENU_TOKEN_LS_LEFT_RIGHT, MENU_TOKEN_LT, MENU_TOKEN_RT, MENU_TOKEN_SELECT_FORM_UP, MENU_TOKEN_SELECT_FORM_DOWN,
       MENU_TOKEN_CHANGE_FORM, MENU_TOKEN_USE_LIFE_STOCK, MENU_TOKEN_BARRIER, MENU_TOKEN_START, MENU_TOKENS };
static const float MENU_HIGHLIGHT_RGB[3] = {1.0f, 150 / 255.0f, 0.0f};  /* TextFormatDataArray 0xff9600 */
static const float MENU_GREY_RGB[3] = {153 / 255.0f, 153 / 255.0f, 153 / 255.0f};  /* cx add 153: inactive text */

#define MENU_MAX_FONTS 8
#define MENU_MAX_PAGES 10  /* Tips page0..page9 */
#define MENU_MAX_QUADS 1536
/* Opening timelines (60 fps frames): Pause openBasic, PopUp open, GameOption open, Tips in, FileSelectAll in. */
#define MENU_OPEN_PAUSE 14
#define MENU_OPEN_POPUP 9
#define MENU_OPEN_OPTIONS 9
#define MENU_OPEN_TIP 9
#define MENU_OPEN_FILE 9    /* each file: scale 0.75 -> 1 and alpha 0 -> 1 over frames 0..9 ... */
#define MENU_FILE_STAGGER 5 /* ... starting 5 frames after the one above it */

typedef struct {
    uint32_t first, count;
} MenuPiece;

typedef struct {
    float x, y, width;
    int32_t align, font;
} MenuSpot;

typedef struct {
    int32_t texture;  /* picture in tip-pictures.dxt, -1 = none */
    uint32_t length;
    const char *text;
} MenuTipPage;

typedef struct {
    char title[48];
    int pages;
    MenuTipPage page[MENU_MAX_PAGES];
} MenuTip;

typedef struct {
    uint32_t texture_count, quad_count, font_count, tip_count;
    LevelTexture *textures, *silhouettes;
    MenuPiece pieces[MENU_PIECE_COUNT];
    MenuSpot spots[MENU_SPOT_COUNT];
    MessageFont fonts[MENU_MAX_FONTS];
    MenuTip tips[PAUSE_MAX_TIPS];
    const MessageQuad *quads;
    uint8_t *blob, *meta, *silhouette_data;
} MenuArt;

static inline void menu_art_free(MenuArt *a) {
    free(a->blob);
    free(a->meta);
    free(a->silhouette_data);
    free(a->textures);
    free(a->silhouettes);
    memset(a, 0, sizeof(*a));
}

/* After the textures were uploaded: the pixel data is no longer needed. */
static inline void menu_art_drop_pixels(MenuArt *a) {
    free(a->blob);
    free(a->silhouette_data);
    a->blob = a->silhouette_data = NULL;
    for (uint32_t i = 0; i < a->texture_count; i++) a->textures[i].data = a->silhouettes[i].data = NULL;
}

static inline const void *menu_take(const uint8_t *d, size_t size, size_t *o, size_t n) {
    if (*o + n > size) return NULL;
    const void *p = d + *o;
    *o += n;
    return p;
}

static inline int menu_art_load(MenuArt *a, const char *path) {
    static const char *const piece_names[MENU_PIECE_COUNT] = {MENU_PIECES(MENU_NAME)};
    static const char *const spot_names[MENU_SPOT_COUNT] = {MENU_SPOTS(MENU_NAME)};
    static const uint8_t blank[8 * 4 * 4];
    memset(a, 0, sizeof(*a));
    size_t size = 0, o = 0;
    uint8_t *d = file_read_all(path, &size);
    const uint32_t *h = d ? menu_take(d, size, &o, 32) : NULL;
    if (!h || memcmp(d, "MN9P", 4) || h[1] != 2 || !h[2] || h[2] > 1024 || h[6] > MENU_MAX_FONTS || h[7] > PAUSE_MAX_TIPS)
        goto fail;
    a->blob = d;
    a->texture_count = h[2];
    const uint32_t piece_count = h[3], quad_count = h[4], spot_count = h[5];
    a->font_count = h[6];
    a->tip_count = h[7];
    if (!(a->textures = calloc(a->texture_count, sizeof(LevelTexture))) ||
        !(a->silhouettes = calloc(a->texture_count, sizeof(LevelTexture))))
        goto fail;
    for (uint32_t i = 0; i < a->texture_count; i++) {
        const uint8_t *rec = menu_take(d, size, &o, 12);
        uint16_t wh[2];
        uint32_t format, bytes;
        if (!rec) goto fail;
        memcpy(wh, rec, 4);
        memcpy(&format, rec + 4, 4);
        memcpy(&bytes, rec + 8, 4);
        const size_t expect = format == TEX_RGBA8 ? (size_t)wh[0] * wh[1] * 4 : (size_t)wh[0] * wh[1] / 2;
        const uint8_t *px = menu_take(d, size, &o, bytes);
        if (!px || (format != TEX_RGBA8 && format != TEX_DXT1) || bytes != expect || !wh[0] || !wh[1]) goto fail;
        a->textures[i] = (LevelTexture){format, wh[0], wh[1], 1, bytes, px, 0};
    }
    /* Everything after the pixels is kept in its own block (menu_art_drop_pixels frees the file). */
    if (!(a->meta = malloc(size - o + 1))) goto fail;
    memcpy(a->meta, d + o, size - o);
    const uint8_t *m = a->meta;
    const size_t msize = size - o;
    o = 0;
    for (int k = 0; k < MENU_PIECE_COUNT; k++) a->pieces[k].count = 0;
    int found_pieces = 0, found_spots = 0, form_pieces = 0, form_spots = 0;
    for (uint32_t i = 0; i < piece_count; i++) {
        const uint8_t *rec = menu_take(m, msize, &o, 32);
        if (!rec) goto fail;
        for (int k = 0; k < MENU_PIECE_COUNT; k++)
            if (!strncmp((const char *)rec, piece_names[k], 24)) {
                memcpy(&a->pieces[k], rec + 24, 8);
                if (k < MP_FILES_FORM1) found_pieces++;
                else form_pieces++;
            }
    }
    a->quad_count = quad_count;
    if (!(a->quads = menu_take(m, msize, &o, (size_t)quad_count * sizeof(MessageQuad)))) goto fail;
    for (uint32_t i = 0; i < spot_count; i++) {
        const uint8_t *rec = menu_take(m, msize, &o, 44);
        if (!rec) goto fail;
        for (int k = 0; k < MENU_SPOT_COUNT; k++)
            if (!strncmp((const char *)rec, spot_names[k], 24)) {
                memcpy(&a->spots[k], rec + 24, sizeof(MenuSpot));
                if (k < MS_FILES_FORM1) found_spots++;
                else form_spots++;
            }
    }
    /* Older v2 banks have no form icons, but the rest of the menu still works. */
    if (found_pieces != MP_FILES_FORM1 || found_spots != MS_FILES_FORM1 ||
        ((form_pieces || form_spots) && (form_pieces != PAUSE_FILE_FORMS || form_spots != PAUSE_FILE_FORMS))) goto fail;
    for (int k = 0; k < found_pieces + form_pieces; k++)
        if (!a->pieces[k].count || a->pieces[k].first + a->pieces[k].count > quad_count) goto fail;
    for (uint32_t i = 0; i < quad_count; i++)
        if (a->quads[i].texture < 0 || (uint32_t)a->quads[i].texture >= a->texture_count) goto fail;
    for (int k = 0; k < MENU_SPOT_COUNT; k++)
        if (a->spots[k].font >= (int32_t)a->font_count) goto fail;
    for (uint32_t i = 0; i < a->font_count; i++) {
        MessageFont *f = &a->fonts[i];
        const uint8_t *rec = menu_take(m, msize, &o, 28);
        if (!rec) goto fail;
        memcpy(&f->size, rec, 12);
        memcpy(&f->cell, rec + 12, 4);
        memcpy(&f->texture, rec + 16, 4);
        memcpy(&f->first, rec + 20, 8);
        if (f->texture < 0 || (uint32_t)f->texture >= a->texture_count || a->textures[f->texture].format != TEX_RGBA8 ||
            !(f->glyphs = menu_take(m, msize, &o, (size_t)f->count * sizeof(MessageGlyph))))
            goto fail;
    }
    for (uint32_t i = 0; i < a->tip_count; i++) {
        MenuTip *t = &a->tips[i];
        const uint8_t *rec = menu_take(m, msize, &o, 52);
        uint32_t pages;
        if (!rec) goto fail;
        memcpy(t->title, rec, 48);
        t->title[47] = 0;
        memcpy(&pages, rec + 48, 4);
        if (!pages || pages > MENU_MAX_PAGES) goto fail;
        t->pages = (int)pages;
        for (uint32_t p = 0; p < pages; p++) {
            const uint8_t *page = menu_take(m, msize, &o, 8);
            if (!page) goto fail;
            memcpy(&t->page[p].texture, page, 4);
            memcpy(&t->page[p].length, page + 4, 4);
            if (t->page[p].texture < -1 ||
                !(t->page[p].text = menu_take(m, msize, &o, t->page[p].length)))
                goto fail;
        }
    }
    if (o != msize) goto fail;
    /* Silhouettes (the Flash added colour) only for textures a quad adds colour through: the shines. */
    size_t silhouette_bytes = 0;
    for (uint32_t i = 0; i < quad_count; i++) {
        const MessageQuad *q = &a->quads[i];
        if (q->add[0] + q->add[1] + q->add[2] > 0.0f && !a->silhouettes[q->texture].size) {
            a->silhouettes[q->texture].size = 1;
            silhouette_bytes += a->textures[q->texture].size;
        }
    }
    if (!(a->silhouette_data = malloc(silhouette_bytes ? silhouette_bytes : 1))) goto fail;
    for (uint32_t i = 0, at = 0; i < a->texture_count; i++) {
        const LevelTexture *t = &a->textures[i];
        if (!a->silhouettes[i].size) {
            a->silhouettes[i] = (LevelTexture){TEX_RGBA8, 8, 4, 1, sizeof(blank), blank, 0};
            continue;
        }
        uint8_t *out = a->silhouette_data + at;
        for (uint32_t k = 0; k < t->size; k += 4) out[k] = out[k + 1] = out[k + 2] = out[k + 3] = t->data[k + 3];
        a->silhouettes[i] = *t;
        a->silhouettes[i].data = out;
        at += t->size;
    }
    return 0;
fail:
    if (!a->blob) free(d);
    menu_art_free(a);
    return -1;
}

/* The tip page counts the menu logic navigates by. */
static inline void menu_art_tips(const MenuArt *a, PauseMenu *m) {
    m->tip_count = (int)a->tip_count;
    for (uint32_t i = 0; i < a->tip_count; i++) m->tip_pages[i] = a->tips[i].pages;
}

/* The picture the tip viewer shows (-1: none). Builds put it in texture slot texture_count (menu_tip_page's quad). */
static inline int menu_art_tip_picture(const MenuArt *a, const PauseMenu *m) {
    if (m->page != PAUSE_PAGE_TIP || m->tip < 0 || (uint32_t)m->tip >= a->tip_count) return -1;
    return a->tips[m->tip].page[pause_tip_page(m)].texture;
}

/* One picture of tip-pictures.dxt ("MN9J", 1, count, u16 width, height, DXT1 pictures); free(out->data) after use. */
static inline int menu_tip_picture_read(const char *path, int index, LevelTexture *out) {
    FioFile f;
    if (index < 0 || fio_open(&f, path) != 0) return -1;
    uint8_t h[16] = {0};
    uint32_t version = 0, count = 0;
    uint16_t wh[2] = {0, 0};
    uint8_t *data = NULL;
    if (f.size >= sizeof(h) && fio_read(&f, h, sizeof(h)) == 0) {
        memcpy(&version, h + 4, 4);
        memcpy(&count, h + 8, 4);
        memcpy(wh, h + 12, 4);
    }
    const size_t bytes = (size_t)wh[0] * wh[1] / 2;
    if (!memcmp(h, "MN9J", 4) && version == 1 && (uint32_t)index < count && bytes &&
        f.size >= sizeof(h) + (size_t)count * bytes && (data = malloc(bytes)) &&
        (fio_seek(&f, sizeof(h) + (size_t)index * bytes) != 0 || fio_read(&f, data, bytes) != 0)) {
        free(data);
        data = NULL;
    }
    fio_close(&f);
    if (!data) return -1;
    *out = (LevelTexture){TEX_DXT1, wh[0], wh[1], 1, (uint32_t)bytes, data, 0};
    return 0;
}

/* ---- quads ---- */

typedef struct {
    MessageQuad *quads;
    int count, max;
    const char *const *tokens;  /* MENU_TOKENS button names of this build */
} MenuOut;

static inline float menu_ramp(const PauseMenu *m, int frames) {
    const float t = m->time * 60.0f / (float)frames;
    return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
}

/* A piece at (x, y), scaled about its bounding-box centre. */
static inline void menu_piece_quads(const MenuArt *a, MenuOut *o, const MenuPiece *p, float x, float y,
                                    float sx, float sy, float alpha) {
    float cx = 0.0f, cy = 0.0f;
    if (sx != 1.0f || sy != 1.0f) {
        float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
        for (uint32_t i = 0; i < p->count; i++)
            for (int k = 0; k < 4; k++) {
                const float *c = a->quads[p->first + i].corners[k];
                x0 = fminf(x0, c[0]), x1 = fmaxf(x1, c[0]), y0 = fminf(y0, c[1]), y1 = fmaxf(y1, c[1]);
            }
        cx = 0.5f * (x0 + x1), cy = 0.5f * (y0 + y1);
    }
    for (uint32_t i = 0; i < p->count && o->count < o->max; i++) {
        const MessageQuad *q = &a->quads[p->first + i];
        if (q->mul[3] * alpha <= 0.0f) continue;
        MessageQuad *r = &o->quads[o->count++];
        *r = *q;
        for (int k = 0; k < 4; k++) {
            r->corners[k][0] = x + cx + (q->corners[k][0] - cx) * sx;
            r->corners[k][1] = y + cy + (q->corners[k][1] - cy) * sy;
        }
        r->mul[3] = fminf(q->mul[3] * alpha, 1.0f);
        for (int k = 0; k < 3; k++) r->mul[k] = fminf(r->mul[k], 1.0f);
    }
}

static inline void menu_piece(const MenuArt *a, MenuOut *o, int piece, float x, float y, float sx, float sy, float alpha) {
    menu_piece_quads(a, o, &a->pieces[piece], x, y, sx, sy, alpha);
}

/* A piece scaled by s about its own origin, which sits at (x, y). */
static inline void menu_piece_origin(const MenuArt *a, MenuOut *o, int piece, float x, float y, float s, float alpha) {
    const MenuPiece *p = &a->pieces[piece];
    for (uint32_t i = 0; i < p->count && o->count < o->max; i++) {
        const MessageQuad *q = &a->quads[p->first + i];
        if (q->mul[3] * alpha <= 0.0f) continue;
        MessageQuad *r = &o->quads[o->count++];
        *r = *q;
        for (int k = 0; k < 4; k++) {
            r->corners[k][0] = x + q->corners[k][0] * s;
            r->corners[k][1] = y + q->corners[k][1] * s;
        }
        r->mul[3] = fminf(q->mul[3] * alpha, 1.0f);
        for (int k = 0; k < 3; k++) r->mul[k] = fminf(r->mul[k], 1.0f);
    }
}

static inline void menu_quad(MenuOut *o, int texture, float x, float y, float w, float h, float alpha) {
    if (texture < 0 || o->count >= o->max || alpha <= 0.0f) return;
    o->quads[o->count++] = (MessageQuad){texture, {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, {0, 0, 1, 1},
                                         {1, 1, 1, alpha}, {0, 0, 0}};
}

/* One line of text bytes: measured (emit = 0) or emitted at (x, y). Updates the highlight state. */
static inline float menu_line_impl(const MenuArt *a, MenuOut *o, const MessageFont *f, const char *s, size_t n, float x, float y,
                              const float rgb[3], float alpha, int *lit, int tokens, int emit) {
    const LevelTexture *atlas = &a->textures[f->texture];
    float w = 0.0f;
    for (size_t i = 0; i < n; i++) {
        unsigned c = (unsigned char)s[i];
        if (c == 11 || c == 12) {
            *lit = c == 11;
            continue;
        }
        if (tokens && c >= 0xE0) {
            const unsigned token = c - 0xE0;
            const char *name = o->tokens && token < MENU_TOKENS ? o->tokens[token] : "?";
            w += menu_line_impl(a, o, f, name, strlen(name), x + w, y, rgb, alpha, lit, 0, emit);
            continue;
        }
        /* Catalogue tips (language.rs catalogue_tip_text): 2 + 'A' + i a button token, 1 + 'A' + i extra glyph i. */
        if (!tokens && (c == 1 || c == 2) && i + 1 < n) {
            const unsigned index = (unsigned char)s[++i] - 'A';
            if (c == 2) {
                const char *name = o->tokens && index < MENU_TOKENS ? o->tokens[index] : "?";
                w += menu_line_impl(a, o, f, name, strlen(name), x + w, y, rgb, alpha, lit, 0, emit);
                continue;
            }
            c = 128 + index;
        } else if (!tokens && c >= 0x80 && c < 0xA0) {
            /* Without tokens the bytes are a Windows-1252 catalogue string: 0x80..0x9F live at atlas slots 256..287. */
            c += 0x80;
        }
        if (c < f->first || c >= f->first + f->count) continue;
        const MessageGlyph *g = &f->glyphs[c - f->first];
        const float raster = msg_font_texel_scale(f);
        if (emit && c != ' ' && g->w > 0 && o->count < o->max) {
            const float gx = floorf(x + w + 0.5f), gy = floorf(y + 0.5f);
            const float *col = *lit ? MENU_HIGHLIGHT_RGB : rgb;
            o->quads[o->count++] = (MessageQuad){
                f->texture,
                {{gx, gy}, {gx + g->w * raster, gy}, {gx + g->w * raster, gy + g->h * raster}, {gx, gy + g->h * raster}},
                {(float)g->x / atlas->width, (float)g->y / atlas->height, (float)(g->x + g->w) / atlas->width,
                 (float)(g->y + g->h) / atlas->height},
                {col[0], col[1], col[2], alpha},
                {0, 0, 0}};
        }
        w += g->advance;
    }
    return w;
}

static inline float menu_line(const MenuArt *a, MenuOut *o, const MessageFont *f, const char *s, size_t n, float x, float y,
                              const float rgb[3], float alpha, int *lit, int emit) {
    return menu_line_impl(a, o, f, s, n, x, y, rgb, alpha, lit, 1, emit);
}

/* A UTF-8 line from the selected language's font, scaled to the menu font like dialogue (msg_unicode_quads);
   ASCII the language font lacks (digits, Latin names) comes from the menu font. */
static inline float menu_unicode_line(const MenuArt *a, MenuOut *o, const MessageFont *f, const char *s, size_t n,
                                      float x, float y, const float rgb[3], float alpha, int *lit, int emit) {
    const float scale = f->pitch / g_language_font.pitch;
    const char *cursor = s, *end = s + n;
    float w = 0.0f;
    while (cursor < end) {
        const char *at = cursor;
        const uint32_t code = language_next(&cursor, end);
        if (code == 11 || code == 12) {
            *lit = code == 11;
            continue;
        }
        if ((code == 1 || code == 2) && cursor < end) {
            w += menu_line_impl(a, o, f, at, 2, x + w, y, rgb, alpha, lit, 0, emit);
            cursor++;
            continue;
        }
        const LanguageGlyph *g = language_glyph(code);
        if (!g) {
            if (code >= 32 && code < 127) w += menu_line_impl(a, o, f, at, 1, x + w, y, rgb, alpha, lit, 0, emit);
            continue;
        }
        if (emit && code != ' ' && g->width > 0 && o->count < o->max && g->texture < g_language_font.texture_count) {
            const float raster = g_language_font.texel_scale > 0 ? g_language_font.texel_scale : 1;
            const LanguageTexture *page = &g_language_font.textures[g->texture];
            const float gx = floorf(x + w + 0.5f), gy = floorf(y + 0.5f);
            const float *col = *lit ? MENU_HIGHLIGHT_RGB : rgb;
            o->quads[o->count++] = (MessageQuad){
                LANGUAGE_TEXTURE_BASE + (int)g->texture,
                {{gx, gy}, {gx + g->width * scale * raster, gy}, {gx + g->width * scale * raster, gy + g->height * scale * raster},
                 {gx, gy + g->height * scale * raster}},
                {(float)g->x / page->width, (float)g->y / page->height, (float)(g->x + g->width) / page->width,
                 (float)(g->y + g->height) / page->height},
                {col[0], col[1], col[2], alpha},
                {0, 0, 0}};
        }
        w += g->advance * scale;
    }
    return w;
}

/* One line already in the selected language's encoding: UTF-8 for Unicode fonts, Windows-1252 otherwise. */
static inline float menu_language_line(const MenuArt *a, MenuOut *o, const MessageFont *f, const char *s, size_t n,
                                       float x, float y, const float rgb[3], float alpha, int *lit, int emit) {
    if (language_unicode()) return menu_unicode_line(a, o, f, s, n, x, y, rgb, alpha, lit, emit);
    const float w = menu_line_impl(a, o, f, s, n, x, y, rgb, alpha, lit, 0, emit);
    return n ? w - f->kerning : w;
}

/* Text in a spot's field, offset by (dx, dy); lines break at '\n'. Returns the width of the last line.
   Leading line breaks only position the text, so "\n\n\nQuestion?" still finds its translation. */
static inline float menu_art_text(const MenuArt *a, MenuOut *o, int spot, float dx, float dy, const char *text, size_t n,
                              const float rgb[3], float alpha) {
    const MenuSpot *s = &a->spots[spot];
    const MessageFont *f = &a->fonts[s->font < 0 ? 0 : s->font];
    size_t lead = 0;
    while (lead < n && text[lead] == '\n') lead++;
    size_t length = n - lead;
    const char *translated = g_language.selected < LANGUAGE_LATIN_COUNT || language_unicode()
                                 ? language_lookup(text + lead, n - lead, &length) : NULL;
    float y = s->y + dy, w = 0.0f;
    if (translated) {
        text = translated;
        n = length;
        y += (float)lead * f->pitch;
    }
    int lit = 0;
    for (size_t start = 0; start <= n && alpha > 0.0f; y += f->pitch) {
        size_t end = start;
        while (end < n && text[end] != '\n') end++;
        int measure_lit = lit;
        if (translated) w = menu_language_line(a, o, f, text + start, end - start, 0, 0, rgb, alpha, &measure_lit, 0);
        else {
            w = menu_line_impl(a, o, f, text + start, end - start, 0, 0, rgb, alpha, &measure_lit, 1, 0);
            if (end > start) w -= f->kerning;
        }
        float x = s->x + dx;
        if (s->align == 2) x += (s->width - w) * 0.5f;
        else if (s->align == 1) x += s->width - w;
        if (translated) menu_language_line(a, o, f, text + start, end - start, x, y, rgb, alpha, &lit, 1);
        else menu_line_impl(a, o, f, text + start, end - start, x, y, rgb, alpha, &lit, 1, 1);
        start = end + 1;
    }
    return w;
}

static inline void menu_label(const MenuArt *a, MenuOut *o, int spot, float dx, float dy, const char *text,
                              const float rgb[3], float alpha) {
    menu_art_text(a, o, spot, dx, dy, text, strlen(text), rgb, alpha);
}

/* One translated line in the guide font, `pitch` px high with its baseline at y (like vita2d_pgf_draw_text),
   squeezed horizontally to max_width when that is > 0. emit 0 only measures; returns the width. */
static inline float menu_free_text(const MenuArt *a, MenuOut *o, float x, float baseline, float pitch, float max_width,
                                   const char *text, const float rgb[3], float alpha, int emit) {
    const int index = a->spots[MS_GUIDE_TEXT].font;
    const MessageFont *f = &a->fonts[index < 0 ? 0 : index];
    text = language_text(text);
    const float scale = pitch / f->pitch, top = baseline - 0.8f * f->cell * scale;
    const int first = o->count;
    int lit = 0;
    float width = menu_language_line(a, o, f, text, strlen(text), 0, 0, rgb, alpha, &lit, emit);
    for (int quad = first; quad < o->count; quad++)
        for (int vertex = 0; vertex < 4; vertex++)
            width = fmaxf(width, o->quads[quad].corners[vertex][0]);
    const float squeeze = max_width > 0 && width * scale > max_width ? max_width / (width * scale) : 1;
    for (int quad = first; quad < o->count; quad++) for (int vertex = 0; vertex < 4; vertex++) {
        o->quads[quad].corners[vertex][0] = x + o->quads[quad].corners[vertex][0] * scale * squeeze;
        o->quads[quad].corners[vertex][1] = top + o->quads[quad].corners[vertex][1] * scale;
    }
    return width * scale * squeeze;
}

static inline int menu_piece_bounds(const MenuArt *a, int piece, float b[4]);

/* A Flash button (plate, plate when selected, shine) with its label: the shine loops while selected ('over') and
   swells out once pressed ('down'). */
static inline void menu_button(const MenuArt *a, MenuOut *o, const PauseMenu *m, int piece, float x, float y, int text_spot,
                               const char *label, int selected, int animate, float alpha) {
    static const float white[3] = {1, 1, 1};
    menu_piece(a, o, piece + (selected ? 1 : 0), x, y, 1, 1, alpha);
    if (selected) {
        float sx = 1.0f, sy = 1.0f, shine = 0.5f;
        if (animate && m->decide_time >= 0.0f) {
            const FrontendAnim d = frontend_decide((int)((m->time - m->decide_time) * 60.0f));
            sx = d.scale_x, sy = d.scale_y, shine = d.alpha;
        } else if (animate) {
            shine = frontend_shine_alpha((int)((m->time - m->select_time) * 60.0f));
        }
        menu_piece(a, o, piece + 2, x, y, sx, sy, shine * alpha);
    }
    const int first = o->count;
    menu_label(a, o, text_spot, x, y, label, white, alpha);
    if (piece == MP_OPT_DEFAULT && m->tab == OPT_CONTROLS && o->count > first) {
        /* The reused plate was sized for General; the translated Swap label can be wider. */
        float b[4], min_x = o->quads[first].corners[0][0], max_x = min_x;
        if (!menu_piece_bounds(a, piece, b)) return;
        for (int q = first; q < o->count; q++) for (int v = 0; v < 4; v++) {
            min_x = fminf(min_x, o->quads[q].corners[v][0]);
            max_x = fmaxf(max_x, o->quads[q].corners[v][0]);
        }
        const float left = x + b[0] + 8, right = x + b[2] - 8, width = max_x - min_x;
        if (width <= 0 || right <= left || (min_x >= left && max_x <= right)) return;
        const float scale = fminf(1, (right - left) / width);
        const float dest = fminf(fmaxf(min_x, left), right - width * scale);
        for (int q = first; q < o->count; q++) for (int v = 0; v < 4; v++)
            o->quads[q].corners[v][0] = dest + (o->quads[q].corners[v][0] - min_x) * scale;
    }
}

static inline float menu_pause_row_y(const MenuArt *a, int rows, int row) {
    return a->spots[MS_PAUSE_MENU].y + a->spots[MS_PAUSE_BUTTON].y +
           (row + 0.5f * (5 - rows)) * a->spots[MS_PAUSE_BUTTON_PITCH].y;
}

/* Pause's menuChallengeSingle: scale 0.9, its centre moved up to make room for the info box. */
#define MENU_CHALLENGE_SCALE .9f
#define MENU_CHALLENGE_Y 240.4f

static inline void menu_pause_page(const MenuArt *a, MenuOut *o, const PauseMenu *m, int row, int animate) {
    const float t = animate ? menu_ramp(m, MENU_OPEN_PAUSE) : 1.0f;
    const int rows = pause_main_visible(m);
    const float pitch = a->spots[MS_PAUSE_BUTTON_PITCH].y;
    const float x = a->spots[MS_PAUSE_MENU].x, y = a->spots[MS_PAUSE_MENU].y;
    const int first = o->count;
    /* The original has at most five rows. Grow that frame around its centre without stretching the buttons. */
    const float slide = 8.0f * (1.0f - t);
    const int frame = rows >= 5 ? MP_PAUSE_FRAME5 : rows == 4 ? MP_PAUSE_FRAME4 : MP_PAUSE_FRAME3;
    float b[4], scale = 1.0f;
    if (rows > 5 && menu_piece_bounds(a, frame, b) && b[3] > b[1]) scale += pitch / (b[3] - b[1]);
    menu_piece(a, o, frame, x, y + slide + 0.5f * pitch * (rows < 5 ? 5 - rows : 0), 1, scale, t);
    for (int r = 0; r < rows; r++)
        menu_button(a, o, m, MP_PAUSE_BUTTON, x + a->spots[MS_PAUSE_BUTTON].x, menu_pause_row_y(a, rows, r) + slide,
                    MS_PAUSE_BUTTON_TEXT, pause_main_label(m, r), r == row, animate, t);
    const float middle = menu_pause_row_y(a, 5, 2);
    for (int q = first; m->challenge && q < o->count; q++) for (int k = 0; k < 4; k++) {
        float *corner = o->quads[q].corners[k];
        corner[0] = 480 + (corner[0] - 480) * MENU_CHALLENGE_SCALE;
        corner[1] = MENU_CHALLENGE_Y + (corner[1] - middle) * MENU_CHALLENGE_SCALE;
    }
}

/* The reconfirm window; question starts with PopUp's three leading line breaks. */
static inline void menu_popup(const MenuArt *a, MenuOut *o, const PauseMenu *m, const char *question, const char *yes,
                              const char *no) {
    static const float white[3] = {1, 1, 1};
    const float t = menu_ramp(m, MENU_OPEN_POPUP);
    const float x = a->spots[MS_POPUP].x, y = a->spots[MS_POPUP].y;
    menu_piece(a, o, MP_POPUP_BLACK, x, y, 1, 1, t);
    const float wy = y + 16.0f * (1.0f - t);  /* reconfirmBase: 32 stage pixels up while fading in */
    menu_piece(a, o, MP_POPUP_WINDOW, x, wy, 1, 1, t);
    const float yes_x = no ? a->spots[MS_POPUP_YES].x : .5f * (a->spots[MS_POPUP_YES].x + a->spots[MS_POPUP_NO].x);
    menu_button(a, o, m, MP_POPUP_BUTTON, x + yes_x, wy + a->spots[MS_POPUP_YES].y,
                MS_POPUP_BUTTON_TEXT, yes, m->item == 0, 1, t);
    if (no) menu_button(a, o, m, MP_POPUP_BUTTON, x + a->spots[MS_POPUP_NO].x, wy + a->spots[MS_POPUP_NO].y,
                        MS_POPUP_BUTTON_TEXT, no, m->item == 1, 1, t);
    menu_label(a, o, MS_POPUP_QUESTION, x, wy, question, white, t);
}

/* Digit d of FileSelect's c49 number clip, its origin at (x, y), scaled by s about that origin. */
static inline void menu_digit(const MenuArt *a, MenuOut *o, int d, float x, float y, float s, float alpha) {
    menu_piece_origin(a, o, MP_FILES_DIGIT0 + d, x, y, s, alpha);
}

/* The save files (FileSelectAll): an empty file says NO DATA; a used one shows difficulty, score, play time and
   earned forms (InitSaveDataInfo; no clear rank yet). animate: this is the page in front. */
static inline void menu_files_page(const MenuArt *a, MenuOut *o, const PauseMenu *m, int item, int animate) {
    static const float white[3] = {1, 1, 1};
    const float frame = animate ? m->time * 60.0f : 1e6f;
    menu_piece(a, o, MP_FILES_BACKDROP, a->spots[MS_FILES_BACKDROP].x, a->spots[MS_FILES_BACKDROP].y, 1, 1, 1);
    const MenuSpot *slot = &a->spots[MS_FILES_SLOT];
    const float layout_scale = 1.0f;
    for (int k = 0; k < pause_file_count(m); k++) {
        const int first_quad = o->count;
        const float u = fminf(fmaxf((frame - (float)(k * MENU_FILE_STAGGER)) / MENU_OPEN_FILE, 0.0f), 1.0f);
        const float s = 0.75f + 0.25f * u;
        const float x = slot->x, y = slot->y - (m->save_only ? 0.0f : a->spots[MS_FILES_SLOT_PITCH].y - 16.0f) +
                                    k * a->spots[MS_FILES_SLOT_PITCH].y * layout_scale;
        const PauseSlot *f = &m->slot[k];
        menu_piece(a, o, item == k ? MP_FILES_SLOT_OVER : MP_FILES_SLOT, x, y, s, s, u);
        if (item == k) {
            float shine = 0.5f, sx = s, sy = s;
            if (animate && !m->file_delete && m->decide_time >= 0.0f) {
                const FrontendAnim d = frontend_decide((int)((m->time - m->decide_time) * 60.0f));
                sx *= d.scale_x, sy *= d.scale_y, shine = d.alpha;
            } else if (animate) {
                shine = frontend_shine_alpha((int)((m->time - m->select_time) * 60.0f));
            }
            menu_piece(a, o, MP_FILES_SLOT_SHINE, x, y, sx, sy, shine * u);
        }
        /* Children scale about the file's origin like the Flash sprite. */
#define FILE_AT(px, py) x + (px) * s, y + (py) * s
        if (k < PAUSE_MANUAL_SLOTS) menu_piece_origin(a, o, MP_FILES_NUM1 + k, x, y, s, u);
        if (!f->used) {
            if (u >= 1.0f && k == PAUSE_AUTOSAVE_SLOT)
                menu_label(a, o, MS_FILES_DIFFICULTY, x, y, "AUTOSAVE", white, u);
            if (u >= 1.0f) menu_label(a, o, MS_FILES_SLOT_TEXT, x, y, "NO DATA", white, u);
        } else {
            const int trash = animate && m->file_delete && item == k;
            const int trash_piece = trash ? (m->decide_time >= 0 ? MP_FILES_TRASH_DOWN : MP_FILES_TRASH_OVER) : MP_FILES_TRASH;
            if (k < PAUSE_MANUAL_SLOTS)
                menu_piece(a, o, trash_piece, FILE_AT(a->spots[MS_FILES_TRASH].x, a->spots[MS_FILES_TRASH].y), s, s, u);
            menu_piece_origin(a, o, MP_FILES_ICON, x, y, s, u);
            if (u >= 1.0f) menu_label(a, o, MS_FILES_DIFFICULTY, x, y,
                                      k == PAUSE_AUTOSAVE_SLOT ? "AUTOSAVE" : "NORMAL", white, u);
            /* SetScore(TotalScore, 7 digits, no leading zeros); SetTime(PlayTime) HH:MM:SS, zero filled. */
            unsigned score = f->score > 9999999u ? 9999999u : f->score;
            for (int d = 0; d < 7 && (d == 0 || score > 0); d++, score /= 10)
                menu_digit(a, o, (int)(score % 10), FILE_AT(a->spots[MS_FILES_SCORE].x - d * a->spots[MS_FILES_SCORE_PITCH].x,
                                                        a->spots[MS_FILES_SCORE].y), s, u);
            const unsigned t = f->seconds > 356399u ? 356399u : f->seconds;
            const unsigned parts[6] = {t % 10, t % 60 / 10, t / 60 % 10, t / 60 % 60 / 10, t / 3600 % 10, t / 36000};
            for (int d = 0; d < 6; d++)
                menu_digit(a, o, (int)parts[d], FILE_AT(a->spots[MS_FILES_TIME0 + d].x, a->spots[MS_FILES_TIME0 + d].y), s, u);
            menu_piece_origin(a, o, MP_FILES_COLONS, x, y, s, u);
            for (int form = 0, pos = 0; form < PAUSE_FILE_FORMS; form++) {
                if (!(f->forms & (1u << form))) continue;
                const MenuSpot *at = &a->spots[MS_FILES_FORM1 + pos++];
                menu_piece_origin(a, o, MP_FILES_FORM1 + form, FILE_AT(at->x, at->y), s, u);
            }
        }
#undef FILE_AT
        for (int index = first_quad; index < o->count; index++)
            for (int corner = 0; corner < 4; corner++) {
                o->quads[index].corners[corner][0] = x + (o->quads[index].corners[corner][0] - x) * layout_scale;
                o->quads[index].corners[corner][1] = y + (o->quads[index].corners[corner][1] - y) * layout_scale;
            }
    }
    const float u = fminf(fmaxf(frame / MENU_OPEN_FILE, 0.0f), 1.0f);  /* Back fades in with file1 */
    menu_button(a, o, m, MP_FILES_BACK, a->spots[MS_FILES_BACK].x, a->spots[MS_FILES_BACK].y, MS_FILES_BACK_TEXT, "Back",
                item == PAUSE_SLOTS, animate, u);
}

/* Bounds of a piece's artwork, excluding fully transparent quads. Registration-point space. */
static inline int menu_piece_bounds(const MenuArt *a, int piece, float b[4]) {
    const MenuPiece *p = &a->pieces[piece];
    int found = 0;
    for (uint32_t i = 0; i < p->count; i++) {
        const MessageQuad *q = &a->quads[p->first + i];
        if (q->mul[3] <= 0) continue;
        for (int k = 0; k < 4; k++) {
            const float x = q->corners[k][0], y = q->corners[k][1];
            if (!found) { b[0] = b[2] = x; b[1] = b[3] = y; found = 1; }
            b[0] = fminf(b[0], x); b[1] = fminf(b[1], y);
            b[2] = fmaxf(b[2], x); b[3] = fmaxf(b[3], y);
        }
    }
    return found;
}

static inline int menu_value_arrow(const PauseMenu *m, const GraphicsSettings *g, int row, int direction) {
    const int item = pause_setting_item(m, row);
    return item == GFX_OVERLAY || item == GFX_BLOOM || item == GFX_UNDERWATER_EFFECT || item == GFX_WINDOW_MODE ||
            item == GFX_RADIATION_BEAM ||
            (item == GFX_RESOLUTION && pause_resolution_can_cycle(m)) ||
            (item == GFX_FPS_LIMIT && (m->fps_limits & (m->fps_limits - 1))) ||
            (item == GFX_TEXT_LANGUAGE && (m->text_languages & ~1u)) ||
            (item == GFX_AUDIO_LANGUAGE && (m->audio_languages & ~1u)) ||
            (item == GFX_FLAMES && (direction < 0 ? g->flame_opacity > 0 : g->flame_opacity < 100));
}

static inline const char *menu_setting_value(const PauseMenu *m, const GraphicsSettings *g, int item, char flame[8]) {
    static const char *const audio_names[] = {"English", "French", "Japanese"};
    if (item == GFX_FLAMES) {
        snprintf(flame, 8, "%d%%", g->flame_opacity);
        return flame;
    }
    if (item == GFX_TEXT_LANGUAGE)
        return language_names[g->text_language >= 0 && g->text_language < LANGUAGE_COUNT ? g->text_language : 0];
    if (item == GFX_AUDIO_LANGUAGE)
        return audio_names[g->audio_language >= 0 && g->audio_language < 3 ? g->audio_language : 0];
    if (item == GFX_OVERLAY) return pause_performance_label(pause_perf_mode(g));
    if (item == GFX_BLOOM) return pause_bloom_label(g->bloom);
    if (item == GFX_UNDERWATER_EFFECT) return pause_underwater_effect_label(g->underwater_effect);
    if (item == GFX_RADIATION_BEAM) return pause_radiation_beam_label(g->radiation_beam);
    if (item == GFX_FPS_LIMIT) return pause_fps_limit_label(g->fps_limit);
    if (item == GFX_RESOLUTION) return m->render_resolution;
    if (item == GFX_WINDOW_MODE) return g->desktop_fullscreen ? "Fullscreen" : "Windowed";
    return "";
}

static inline void menu_option_text(char *line, size_t size, const PauseMenu *m, const GraphicsSettings *g, int row) {
    if (!pause_settings_tab(m->tab) && m->tab != OPT_CHEATS) {
        snprintf(line, size, "Tip %d", row + 1);
        return;
    }
    const char *label = pause_option_label(m, row);
    const int on = pause_option_on(m, g, row);
    char flame[8];
    if (on >= 0) snprintf(line, size, "%s: %s", label, on ? "On" : "Off");
    else if (m->tab == OPT_CHEATS) snprintf(line, size, "%s", label);
    else snprintf(line, size, "%s: %s", label, menu_setting_value(m, g, pause_setting_item(m, row), flame));
}

/* Shared flame / enum selector: the same plate, arrows and text field. */
static inline void menu_value_choice(const MenuArt *a, MenuOut *o, const PauseMenu *m, const GraphicsSettings *g,
                                     int row, float x, float y, int over, float alpha) {
    static const float white[3] = {1, 1, 1};
    char flame[8];
    const char *value = m->tab == OPT_CHEATS ? (m->performance_tests && pause_cheat_item(m, row) >= 0 ? "Play" : "Open") :
                        menu_setting_value(m, g, pause_setting_item(m, row), flame);
    menu_piece(a, o, over ? MP_OPT_CHOICE_OVER : MP_OPT_CHOICE, x, y, 1, 1, alpha);
    if (menu_value_arrow(m, g, row, -1)) menu_piece(a, o, MP_OPT_CHOICE_LEFT, x, y, 1, 1, alpha);
    if (menu_value_arrow(m, g, row, 1)) menu_piece(a, o, MP_OPT_CHOICE_RIGHT, x, y, 1, 1, alpha);
    menu_label(a, o, MS_OPT_CHOICE_TEXT, x, y, value, white, alpha);
}

/* Fit long row labels to their artwork field AND leave a gap before the value artwork. */
static inline void menu_option_label(const MenuArt *a, MenuOut *o, float x, float y, const char *label,
                                     float value_left, float alpha) {
    static const float white[3] = {1, 1, 1};
    const MenuSpot *s = &a->spots[MS_OPT_ROW_TEXT];
    const float left = x + s->x, right = fminf(left + s->width, value_left - 8);
    const int start = o->count;
    menu_label(a, o, MS_OPT_ROW_TEXT, x, y, label, white, alpha);
    float extent = left;
    for (int i = start; i < o->count; i++)
        for (int k = 0; k < 4; k++) extent = fmaxf(extent, o->quads[i].corners[k][0]);
    if (extent > right && right > left)
        for (int i = start; i < o->count; i++)
            for (int k = 0; k < 4; k++)
                o->quads[i].corners[k][0] = left + (o->quads[i].corners[k][0] - left) * (right - left) / (extent - left);
}

static inline float menu_option_pitch(const MenuArt *a, const PauseMenu *m) {
    const float pitch = a->spots[MS_OPT_ROW_PITCH].y;
    if (m->performance_tests) return pitch;
    const int rows = pause_option_rows(m);
    const float footer = fminf(a->spots[MS_OPT_BACK].y, a->spots[MS_OPT_DEFAULT].y);
    return rows > 5 && (pause_settings_tab(m->tab) || m->tab == OPT_CHEATS) ?
        fminf(pitch, (footer - a->spots[MS_OPT_ROW].y - 40) / (rows - 1)) : pitch;
}

typedef struct { float x, y, height, thumb_y, thumb_height; } MenuScrollbar;
enum { MENU_SCROLLBAR_WIDTH = 5 };

static inline int menu_option_scrollbar(const MenuArt *a, const PauseMenu *m, MenuScrollbar *bar) {
    const PauseOptionWindow window = pause_option_window(m);
    const int rows = pause_option_rows(m);
    if (m->page != PAUSE_PAGE_OPTIONS || window.count >= rows) return 0;
    float x = 820, y = 110, height = window.count * 28;
    if (a) {
        float row[4], body[4];
        if (!menu_piece_bounds(a, MP_OPT_ROW, row) || !menu_piece_bounds(a, MP_OPT_BODY, body)) return 0;
        x = a->spots[MS_OPT_WINDOW].x + body[2] - 18 - MENU_SCROLLBAR_WIDTH;
        y = a->spots[MS_OPT_ROW].y + row[1];
        height = (window.count - 1) * menu_option_pitch(a, m) + row[3] - row[1];
    }
    const float step = height / rows;
    *bar = (MenuScrollbar){x, y, height, y + window.first * step, window.count * step};
    return 1;
}

static inline void menu_toggle(const MenuArt *a, MenuOut *o, float x, float y, int on, int over, float alpha) {
    static const float white[3] = {1, 1, 1};
    menu_piece(a, o, on ? (over ? MP_OPT_TOGGLE_ON_OVER : MP_OPT_TOGGLE_ON) :
                         (over ? MP_OPT_TOGGLE_OFF_OVER : MP_OPT_TOGGLE_OFF), x, y, 1, 1, alpha);
    menu_label(a, o, MS_OPT_TOGGLE_ON, x, y, "On", on ? white : MENU_GREY_RGB, alpha);
    menu_label(a, o, MS_OPT_TOGGLE_OFF, x, y, "Off", on ? MENU_GREY_RGB : white, alpha);
}

#define MENU_ABOUT_ROW_Y 285.0f

static inline void menu_about_page(const MenuArt *a, MenuOut *o, const PauseMenu *m, const GraphicsSettings *g) {
    PauseMenu back = *m;
    back.item = m->item == 1 ? 0 : -1;
    menu_popup(a, o, &back, "\n" PAUSE_ABOUT_CREDIT "\n" PAUSE_ABOUT_URL, "Back", NULL);
    const float t = menu_ramp(m, MENU_OPEN_POPUP), y = MENU_ABOUT_ROW_Y + 16 * (1 - t);
    const float x = a->spots[MS_OPT_ROW].x, set_x = a->spots[MS_OPT_SETTING].x;
    float bounds[4] = {0};
    menu_piece_bounds(a, MP_OPT_TOGGLE_ON, bounds);
    menu_button(a, o, m, MP_OPT_ROW, x, y, MS_OPT_ROW_TEXT, "", m->item == 0, 1, t);
    menu_option_label(a, o, x, y, "Cheats menu", set_x + bounds[0], t);
    menu_toggle(a, o, set_x, y, g->cheats_menu, m->item == 0, t);
}

typedef struct { float left, right, center, pitch, offset; } MenuTabStrip;

/* The focus artwork overhangs its slot: fit it at the start and end without moving the tab centers. */
static inline MenuTabStrip menu_tab_strip(const MenuArt *a, const PauseMenu *m) {
    const MenuSpot *text = &a->spots[MS_OPT_TAB_TEXT];
    const float center = text->x + 0.5f * text->width, pitch = a->spots[MS_OPT_TAB_PITCH].x;
    float left = center - 0.5f * pitch, end = center + 0.5f * pitch, bounds[4];
    if (menu_piece_bounds(a, MP_OPT_TAB1_FOCUS, bounds)) {
        left = fminf(left, bounds[0]);
        end = fmaxf(end, bounds[2]);
    }
    end += (pause_option_tabs(m) - 1) * pitch;
    const float right = menu_piece_bounds(a, MP_OPT_R, bounds) ? bounds[0] : end;
    const float t = m->cheats_menu ? m->tab_scroll : 0.0f;
    return (MenuTabStrip){left, right, center, pitch, fmaxf(0.0f, end - right) * t * t * (3.0f - 2.0f * t)};
}

/* Tab art and glyphs are axis-aligned. Crop positions and U together so partial tabs don't stretch. */
static inline void menu_clip_tab_quads(MenuOut *o, int first, float left, float right) {
    int count = first;
    for (int i = first; i < o->count; i++) {
        MessageQuad q = o->quads[i];
        const float x0 = q.corners[0][0], x1 = q.corners[1][0];
        if (fmaxf(x0, x1) <= left || fminf(x0, x1) >= right || x0 == x1) continue;
        const float a = fminf(right, fmaxf(left, x0)), b = fminf(right, fmaxf(left, x1));
        const float u0 = q.uv[0], k = (q.uv[2] - u0) / (x1 - x0);
        q.uv[0] = u0 + (a - x0) * k;
        q.uv[2] = u0 + (b - x0) * k;
        q.corners[0][0] = q.corners[3][0] = a;
        q.corners[1][0] = q.corners[2][0] = b;
        o->quads[count++] = q;
    }
    o->count = count;
}

static inline void menu_options_tabs(const MenuArt *a, MenuOut *o, const PauseMenu *m,
                                    float wx, float wy, int focus, float alpha) {
    static const float white[3] = {1, 1, 1};
    const MenuTabStrip strip = menu_tab_strip(a, m);
    const int start = o->count, tabs = pause_option_tabs(m);
    const MenuPiece plate = a->pieces[focus ? MP_OPT_TABS1_OVER : MP_OPT_TABS1];
    /* The first two exported quads supply the selected and unselected plates at successive slots. */
    if (plate.count >= 2)
        for (int tab = 0; tab < tabs; tab++) {
            const int inactive = tab != m->tab;
            const MenuPiece piece = {plate.first + inactive, 1};
            const float dx = (tab - inactive) * strip.pitch - strip.offset;
            menu_piece_quads(a, o, &piece, wx + dx, wy, 1, 1, alpha);
        }
    if (focus) menu_piece(a, o, MP_OPT_TAB1_FOCUS, wx + m->tab * strip.pitch - strip.offset, wy, 1, 1, alpha);
    for (int tab = 0; tab < tabs; tab++)
        menu_label(a, o, MS_OPT_TAB_TEXT, wx + tab * strip.pitch - strip.offset, wy, pause_tab_label(tab),
                   tab == m->tab ? white : MENU_GREY_RGB, alpha);
    menu_clip_tab_quads(o, start, wx + strip.left, wx + strip.right);
    menu_piece(a, o, MP_OPT_L, wx, wy, 1, 1, alpha);
    menu_piece(a, o, MP_OPT_R, wx, wy, 1, 1, alpha);
}

/* The options window; item / tab_focus are the selection to show (animate: this is the page in front). */
static inline void menu_options_page(const MenuArt *a, MenuOut *o, const PauseMenu *m, const GraphicsSettings *g,
                                     int item, int animate) {
    const float t = animate ? menu_ramp(m, MENU_OPEN_OPTIONS) : 1.0f;
    const int focus = m->page == PAUSE_PAGE_OPTIONS && m->tab_focus, rows = pause_option_rows(m);
    const float oy = 16.0f * (1.0f - t);  /* the window: 32 stage pixels up while fading in */
    menu_piece(a, o, MP_OPT_BACKDROP, a->spots[MS_OPT_BACKDROP].x, a->spots[MS_OPT_BACKDROP].y, 1, 1, 1);
    const float wx = a->spots[MS_OPT_WINDOW].x, wy = a->spots[MS_OPT_WINDOW].y + oy;
    menu_piece(a, o, MP_OPT_BODY, wx, wy, 1, 1, t);
    menu_options_tabs(a, o, m, wx, wy, focus, t);
    const int selected = focus ? -1 : item;
    if (pause_settings_tab(m->tab) || m->tab == OPT_CHEATS) {
        const MenuSpot *row = &a->spots[MS_OPT_ROW], *set = &a->spots[MS_OPT_SETTING];
        const float pitch = menu_option_pitch(a, m);
        const PauseOptionWindow window = pause_option_window(m);
        for (int r = window.first; r < window.first + window.count; r++) {
            const int over = r == selected;
            const float y = (r - window.first) * pitch + oy;
            const int on = pause_option_on(m, g, r);
            float bounds[4] = {0};
            menu_piece_bounds(a, on >= 0 ? MP_OPT_TOGGLE_ON : MP_OPT_CHOICE_LEFT, bounds);
            menu_button(a, o, m, MP_OPT_ROW, row->x, row->y + y, MS_OPT_ROW_TEXT, "", over, animate, t);
            menu_option_label(a, o, row->x, row->y + y, pause_option_label(m, r), set->x + bounds[0], t);
            if (on >= 0) {
                menu_toggle(a, o, set->x, set->y + y, on, over, t);
            } else {
                menu_value_choice(a, o, m, g, r, set->x, set->y + y, over, t);
            }
        }
    } else if (m->tab == OPT_TIPS) {
        const MenuSpot *tip = &a->spots[MS_OPT_TIP], *pitch = &a->spots[MS_OPT_TIP_PITCH];
        for (int i = 0; i < rows; i++)
            menu_button(a, o, m, MP_OPT_TIP, tip->x + (i % TIP_COLUMNS) * pitch->x, tip->y + (i / TIP_COLUMNS) * pitch->y + oy,
                        MS_OPT_TIP_TEXT, a->tips[i].title, i == selected, animate, t);
    }
    menu_button(a, o, m, MP_OPT_BACK, a->spots[MS_OPT_BACK].x, a->spots[MS_OPT_BACK].y + oy, MS_OPT_BACK_TEXT,
                pause_button_label(m, OPT_BACK), selected == rows + OPT_BACK, animate, t);
    if (pause_option_buttons(m) > 1)
        menu_button(a, o, m, MP_OPT_DEFAULT, a->spots[MS_OPT_DEFAULT].x, a->spots[MS_OPT_DEFAULT].y + oy,
                    MS_OPT_DEFAULT_TEXT, pause_button_label(m, OPT_DEFAULT), selected == rows + OPT_DEFAULT, animate, t);
}

static inline void menu_tip_page(const MenuArt *a, MenuOut *o, const PauseMenu *m) {
    static const float white[3] = {1, 1, 1};
    const MenuTip *tip = &a->tips[m->tip];
    const MenuTipPage *page = &tip->page[pause_tip_page(m)];
    const float t = menu_ramp(m, MENU_OPEN_TIP);
    const float x = a->spots[MS_TIP].x, y0 = a->spots[MS_TIP].y, y = y0 + 16.0f * (1.0f - t);
    menu_piece(a, o, MP_TIP_BACKDROP, x, y0, 1, 1, t);
    menu_piece(a, o, MP_TIP_FRAME, x, y, 1, 1, t);
    menu_piece(a, o, MP_TIP_IMAGE_FRAME, x, y, 1, 1, t);
    const MenuSpot *image = &a->spots[MS_TIP_IMAGE];
    menu_quad(o, page->texture >= 0 ? (int)a->texture_count : -1, x + image->x, y + image->y, image->width,
              image->width * 288.0f / 512.0f, t);
    menu_label(a, o, MS_TIP_TITLE, x, y, tip->title, white, t);
    /* Translated pages are catalogued under "Tip:<English title>:<page>" (language.rs record_tip_translations). */
    char key[80];
    const int length = snprintf(key, sizeof(key), "Tip:%s:%d", tip->title, pause_tip_page(m));
    if (length > 0 && (size_t)length < sizeof(key) && language_lookup(key, (size_t)length, NULL))
        menu_art_text(a, o, MS_TIP_TEXT, x, y, key, (size_t)length, white, t);
    else
        menu_art_text(a, o, MS_TIP_TEXT, x, y, page->text, page->length, white, t);
    if (tip->pages > 1)
        for (int k = 0; k < tip->pages; k++)  /* page0 is the leftmost dot: 'page' + (PageLength - index - 1) */
            menu_piece(a, o, k == m->item ? MP_TIP_DOT_OVER : MP_TIP_DOT,
                       x + a->spots[MS_TIP_DOT0].x + (tip->pages - 1 - k) * a->spots[MS_TIP_DOT_PITCH].x,
                       y + a->spots[MS_TIP_DOT0].y, 1, 1, t);
    menu_button(a, o, m, MP_TIP_BUTTON, x + a->spots[MS_TIP_BUTTON].x, y + a->spots[MS_TIP_BUTTON].y, MS_TIP_BUTTON_TEXT,
                "OK", m->item == tip->pages, 1, t);
}

/* Guide bar: Cross "Confirm", Circle back ("Back", FileSelectGuideData "Cancel"), then an optional hint. */
static inline void menu_guide(const MenuArt *a, MenuOut *o, const char *back, const char *hint) {
    static const float white[3] = {1, 1, 1};
    const MenuSpot *s = &a->spots[MS_GUIDE_TEXT];
    const float icon = 21.0f, mid = s->y + 0.5f * a->fonts[s->font].cell;
    float x = 0.0f;
    menu_piece(a, o, MP_GUIDE_BAND, a->spots[MS_GUIDE_BAND].x, a->spots[MS_GUIDE_BAND].y, 1, 1, 1);
    menu_piece(a, o, MP_GUIDE_CROSS, s->x + x, mid, 1, 1, 1);
    x += icon + 3.0f;
    x += menu_art_text(a, o, MS_GUIDE_TEXT, x, 0, "Confirm", 7, white, 1) + 14.0f;
    menu_piece(a, o, MP_GUIDE_CIRCLE, s->x + x, mid, 1, 1, 1);
    x += icon + 3.0f;
    x += menu_art_text(a, o, MS_GUIDE_TEXT, x, 0, back, strlen(back), white, 1) + 24.0f;
    if (hint) menu_art_text(a, o, MS_GUIDE_TEXT, x, 0, hint, strlen(hint), MENU_GREY_RGB, 1);
}

/* The menu's backdrop: Wallpaper under the options screen, tip viewer and save files. */
static inline int menu_art_wallpaper(const PauseMenu *m) {
    return m->page == PAUSE_PAGE_OPTIONS || m->page == PAUSE_PAGE_TIP || m->page == PAUSE_PAGE_FILES ||
           m->page == PAUSE_PAGE_FILE_CONFIRM || m->page == PAUSE_PAGE_FILE_DELETE || m->page == PAUSE_PAGE_FILE_ERROR;
}

/* The Controls tab: each build draws its diagram over the window with this alpha (0 = not shown). */
static inline float menu_art_controls(const PauseMenu *m) {
    return m->page == PAUSE_PAGE_OPTIONS && m->tab == OPT_CONTROLS ? menu_ramp(m, MENU_OPEN_OPTIONS) : 0.0f;
}

/* Artwork hit boxes are the union bounds, not alpha-pixel tests; animated shines are excluded. */
static inline int menu_piece_hit(const MenuArt *a, int piece, float x, float y, float px, float py) {
    float b[4];
    return menu_piece_bounds(a, piece, b) && px >= x + b[0] && px <= x + b[2] &&
           py >= y + b[1] && py <= y + b[3];
}

/* Pure hit test in the menu's 960 x 544 view coordinates (caller removes viewport/letterbox scaling).
   Only the foreground page is interactive. Opening pages and pending decisions reject hits so a
   click cannot activate invisible/sliding art. Controls content is intentionally owned by the build;
   this API covers its tabs/footer, not bindings. Value arrows win over the surrounding row. */
static inline PauseHit menu_art_hit_test(const MenuArt *a, const PauseMenu *m, const GraphicsSettings *g,
                                         float px, float py) {
    const PauseHit none = {PAUSE_HIT_NONE, 0, 0};
    if (!a || !a->quads || !(px >= 0 && px <= 960 && py >= 0 && py <= 544) || m->decide_time >= 0)
        return none;
    int ticks = MENU_OPEN_POPUP;
    if (m->page == PAUSE_PAGE_MAIN) ticks = MENU_OPEN_PAUSE;
    else if (m->page == PAUSE_PAGE_OPTIONS) ticks = MENU_OPEN_OPTIONS;
    else if (m->page == PAUSE_PAGE_TIP) ticks = MENU_OPEN_TIP;
    else if (m->page == PAUSE_PAGE_FILES) ticks = MENU_OPEN_FILE + (pause_file_count(m) - 1) * MENU_FILE_STAGGER;
    if (m->time * 60 < ticks) return none;
#define MENU_HIT(piece, x, y) menu_piece_hit(a, piece, x, y, px, py)
    switch (m->page) {
    case PAUSE_PAGE_MAIN: {
        const int rows = pause_main_visible(m);
        const float x = a->spots[MS_PAUSE_MENU].x + a->spots[MS_PAUSE_BUTTON].x;
        if (m->challenge) {
            px = 480 + (px - 480) / MENU_CHALLENGE_SCALE;
            py = menu_pause_row_y(a, 5, 2) + (py - MENU_CHALLENGE_Y) / MENU_CHALLENGE_SCALE;
        }
        for (int r = 0; r < rows; r++)
            if (MENU_HIT(MP_PAUSE_BUTTON, x, menu_pause_row_y(a, rows, r)))
                return (PauseHit){PAUSE_HIT_ITEM, r, 0};
        break;
    }
    case PAUSE_PAGE_OPTIONS: {
        const float wx = a->spots[MS_OPT_WINDOW].x, wy = a->spots[MS_OPT_WINDOW].y;
        const int tabs = pause_option_tabs(m);
        if (MENU_HIT(MP_OPT_L, wx, wy)) return (PauseHit){PAUSE_HIT_TAB, (m->tab + tabs - 1) % tabs, 0};
        if (MENU_HIT(MP_OPT_R, wx, wy)) return (PauseHit){PAUSE_HIT_TAB, (m->tab + 1) % tabs, 0};
        const MenuTabStrip strip = menu_tab_strip(a, m);
        const float tx = px - wx;
        float tab_bounds[4];
        if (strip.pitch > 0 && tx >= strip.left && tx < strip.right &&
            menu_piece_bounds(a, MP_OPT_TABS1, tab_bounds) && py >= wy + tab_bounds[1] && py <= wy + tab_bounds[3]) {
            const float slot_left = strip.center - 0.5f * strip.pitch;
            const int tab = (int)fmaxf(0.0f, (tx - slot_left + strip.offset) / strip.pitch);
            if (tab < tabs) return (PauseHit){PAUSE_HIT_TAB, tab, 0};
        }
        const int rows = pause_option_rows(m);
        if (MENU_HIT(MP_OPT_BACK, a->spots[MS_OPT_BACK].x, a->spots[MS_OPT_BACK].y))
            return (PauseHit){PAUSE_HIT_ITEM, rows + OPT_BACK, 0};
        if (pause_option_buttons(m) > 1 && MENU_HIT(MP_OPT_DEFAULT, a->spots[MS_OPT_DEFAULT].x, a->spots[MS_OPT_DEFAULT].y))
            return (PauseHit){PAUSE_HIT_ITEM, rows + OPT_DEFAULT, 0};
        MenuScrollbar bar;
        if (menu_option_scrollbar(a, m, &bar) && px >= bar.x - 6 && px <= bar.x + MENU_SCROLLBAR_WIDTH + 10 &&
            py >= bar.y && py < bar.y + bar.height)
            return (PauseHit){PAUSE_HIT_SCROLL, (int)((py - bar.y) * rows / bar.height), 0};
        const PauseOptionWindow window = pause_option_window(m);
        for (int r = window.first; r < window.first + window.count; r++) {
            if (m->tab == OPT_TIPS) {
                if (MENU_HIT(MP_OPT_TIP, a->spots[MS_OPT_TIP].x + r % TIP_COLUMNS * a->spots[MS_OPT_TIP_PITCH].x,
                             a->spots[MS_OPT_TIP].y + r / TIP_COLUMNS * a->spots[MS_OPT_TIP_PITCH].y))
                    return (PauseHit){PAUSE_HIT_ITEM, r, 0};
            } else if (pause_settings_tab(m->tab) || m->tab == OPT_CHEATS) {
                const float dy = (r - window.first) * menu_option_pitch(a, m);
                const float x = a->spots[MS_OPT_SETTING].x, y = a->spots[MS_OPT_SETTING].y + dy;
                const int choice = pause_option_on(m, g, r) < 0;
                if (choice) {
                    for (int dir = -1; dir <= 1; dir += 2)
                        if (MENU_HIT(dir < 0 ? MP_OPT_CHOICE_LEFT : MP_OPT_CHOICE_RIGHT, x, y))
                            return menu_value_arrow(m, g, r, dir) ? (PauseHit){PAUSE_HIT_VALUE, r, dir} : none;
                }
                if (MENU_HIT(MP_OPT_ROW, a->spots[MS_OPT_ROW].x, a->spots[MS_OPT_ROW].y + dy) ||
                    MENU_HIT(choice ? MP_OPT_CHOICE : MP_OPT_TOGGLE_ON, x, y) ||
                    (!choice && MENU_HIT(MP_OPT_TOGGLE_OFF, x, y)))
                    return (PauseHit){PAUSE_HIT_ITEM, r, 0};
            }
        }
        break;
    }
    case PAUSE_PAGE_FILES: {
        const float x = a->spots[MS_FILES_SLOT].x;
        for (int k = 0; k < pause_file_count(m); k++) {
            const float y = a->spots[MS_FILES_SLOT].y - (m->save_only ? 0 : a->spots[MS_FILES_SLOT_PITCH].y - 16) +
                            k * a->spots[MS_FILES_SLOT_PITCH].y;
            if (k < PAUSE_MANUAL_SLOTS && m->slot[k].used &&
                MENU_HIT(MP_FILES_TRASH, x + a->spots[MS_FILES_TRASH].x, y + a->spots[MS_FILES_TRASH].y))
                return (PauseHit){PAUSE_HIT_TRASH, k, 0};
            if (MENU_HIT(MP_FILES_SLOT, x, y)) return (PauseHit){PAUSE_HIT_ITEM, k, 0};
        }
        if (MENU_HIT(MP_FILES_BACK, a->spots[MS_FILES_BACK].x, a->spots[MS_FILES_BACK].y))
            return (PauseHit){PAUSE_HIT_ITEM, PAUSE_SLOTS, 0};
        break;
    }
    case PAUSE_PAGE_ABOUT: {
        const float x = a->spots[MS_OPT_SETTING].x;
        if (MENU_HIT(MP_OPT_ROW, a->spots[MS_OPT_ROW].x, MENU_ABOUT_ROW_Y) ||
            MENU_HIT(MP_OPT_TOGGLE_ON, x, MENU_ABOUT_ROW_Y) ||
            MENU_HIT(MP_OPT_TOGGLE_OFF, x, MENU_ABOUT_ROW_Y))
            return (PauseHit){PAUSE_HIT_ITEM, 0, 0};
        const float back_x = a->spots[MS_POPUP].x + .5f * (a->spots[MS_POPUP_YES].x + a->spots[MS_POPUP_NO].x);
        if (MENU_HIT(MP_POPUP_BUTTON, back_x, a->spots[MS_POPUP].y + a->spots[MS_POPUP_YES].y))
            return (PauseHit){PAUSE_HIT_ITEM, 1, 0};
        break;
    }
    case PAUSE_PAGE_CONFIRM: case PAUSE_PAGE_FILE_CONFIRM: case PAUSE_PAGE_FILE_DELETE: case PAUSE_PAGE_FILE_ERROR: {
        const int error = m->page == PAUSE_PAGE_FILE_ERROR;
        for (int k = 0; k < (error ? 1 : 2); k++) {
            const MenuSpot *s = &a->spots[k ? MS_POPUP_NO : MS_POPUP_YES];
            const float x = error ? .5f * (a->spots[MS_POPUP_YES].x + a->spots[MS_POPUP_NO].x) : s->x;
            if (MENU_HIT(MP_POPUP_BUTTON, a->spots[MS_POPUP].x + x, a->spots[MS_POPUP].y + s->y))
                return (PauseHit){PAUSE_HIT_ITEM, k, 0};
        }
        break;
    }
    case PAUSE_PAGE_TIP: {
        const float x = a->spots[MS_TIP].x, y = a->spots[MS_TIP].y;
        const int pages = m->tip_pages[m->tip];
        if (MENU_HIT(MP_TIP_BUTTON, x + a->spots[MS_TIP_BUTTON].x, y + a->spots[MS_TIP_BUTTON].y))
            return (PauseHit){PAUSE_HIT_ITEM, pages, 0};
        for (int k = 0; pages > 1 && k < pages; k++)
            if (MENU_HIT(MP_TIP_DOT, x + a->spots[MS_TIP_DOT0].x + (pages - 1 - k) * a->spots[MS_TIP_DOT_PITCH].x,
                         y + a->spots[MS_TIP_DOT0].y)) return (PauseHit){PAUSE_HIT_ITEM, k, 0};
        break;
    }
    default: break;
    }
#undef MENU_HIT
    return none;
}

/* All quads of the menu's current state; hint (or NULL) extends the guide bar. Returns the quad count. */
static inline int menu_art_quads(const MenuArt *a, const PauseMenu *m, const GraphicsSettings *g,
                                 const char *const *tokens, const char *hint, MessageQuad *out, int max) {
    MenuOut o = {out, 0, max, tokens};
    switch (m->page) {
    case PAUSE_PAGE_ABOUT:
        menu_about_page(a, &o, m, g);
        break;
    case PAUSE_PAGE_MAIN: menu_pause_page(a, &o, m, m->item, 1); break;
    case PAUSE_PAGE_CONFIRM:
        menu_pause_page(a, &o, m, pause_main_row(m, PAUSE_RETIRE), 0);
        menu_popup(a, &o, m, "\n\n\nLeave the stage?", "Yes", "No");  /* PopUpPauseRetire */
        break;
    case PAUSE_PAGE_OPTIONS: menu_options_page(a, &o, m, g, m->item, 1); break;
    case PAUSE_PAGE_FILES:
        menu_files_page(a, &o, m, m->item, 1);
        if (!m->can_save && !m->from_title) hint = "Saving is not possible right now.";
        break;
    case PAUSE_PAGE_FILE_CONFIRM:
        menu_files_page(a, &o, m, m->file, 0);
        if (m->save_only) menu_popup(a, &o, m, "\n\n\nOverwrite this save file?", "Yes", "No");
        else if (pause_file_can_save(m, m->file))
            menu_popup(a, &o, m, "\n\n\nLoad this save file or overwrite it?", "Load", "Overwrite");
        else menu_popup(a, &o, m, "\n\n\nLoad this save file?", "Yes", "No");
        break;
    case PAUSE_PAGE_FILE_DELETE:
        menu_files_page(a, &o, m, m->file, 0);
        menu_popup(a, &o, m, "\n\n\nDelete this save file?", "Yes", "No");
        break;
    case PAUSE_PAGE_FILE_ERROR:
        menu_files_page(a, &o, m, m->file, 0);
        menu_popup(a, &o, m, m->file_error, "OK", NULL);
        break;
    default:
        menu_options_page(a, &o, m, g, m->tip, 0);
        menu_tip_page(a, &o, m);
        break;
    }
    const int files = m->page == PAUSE_PAGE_FILES || m->page == PAUSE_PAGE_FILE_CONFIRM ||
                      m->page == PAUSE_PAGE_FILE_DELETE || m->page == PAUSE_PAGE_FILE_ERROR;
    menu_guide(a, &o, files ? "Cancel" : "Back", hint);
    return o.count;
}

#endif
