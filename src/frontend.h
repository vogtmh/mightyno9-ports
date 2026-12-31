#ifndef MN9_FRONTEND_H
#define MN9_FRONTEND_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file_io.h"
#include "level.h"
#include "message_window.h"

/* frontend.bin (tools/export_frontend.py): title buttons, loading spinner and menu strings in the original font.
   The animated title background is title.bin, a start_effect.h movie. */
enum {
    FRONTEND_BUTTON,
    FRONTEND_BUTTON_SELECTED,
    FRONTEND_SHINE,         /* white silhouette, tinted FRONTEND_SHINE_RGB */
    FRONTEND_LOADING_ICON,
    FRONTEND_LOADING_ARC,
    FRONTEND_CROSS,
    FRONTEND_LABEL_MAIN,    /* title button labels, in TITLE_* order */
    FRONTEND_LABEL_LOAD,
    FRONTEND_LABEL_STAGE_SELECT,
    FRONTEND_LABEL_OPTIONS,
    FRONTEND_LABEL_CREDITS,
    FRONTEND_LABEL_EXIT,
    FRONTEND_LABEL_CONFIRM,
    FRONTEND_LABEL_BACK,
    FRONTEND_GUIDE_MAIN,    /* one guide line per title button, in button order */
    FRONTEND_GUIDE_LOAD,
    FRONTEND_GUIDE_STAGE_SELECT,
    FRONTEND_GUIDE_OPTIONS,
    FRONTEND_GUIDE_CREDITS,
    FRONTEND_GUIDE_EXIT,
    FRONTEND_STORY_PICTURE_0,  /* new-game story (src/opening.h): 960x400 pictures, then subtitles */
    FRONTEND_STORY_PICTURE_1,
    FRONTEND_STORY_TEXT_0,
    FRONTEND_STORY_TEXT_4 = FRONTEND_STORY_TEXT_0 + 4,
    FRONTEND_TEXTURE_COUNT
};

/* Title.swf layout on the 960x544 view (1920x1080 stage at half scale, 2 px letterbox). */
enum { TITLE_NEW_GAME, TITLE_LOAD_GAME, TITLE_OPTIONS, TITLE_CREDITS, TITLE_EXIT, TITLE_ITEMS };
/* frontend.bin keeps the removed STAGE SELECT button's guide line between LOAD and OPTIONS. */
static const int FRONTEND_TITLE_GUIDES[TITLE_ITEMS] = {FRONTEND_GUIDE_MAIN, FRONTEND_GUIDE_LOAD, FRONTEND_GUIDE_OPTIONS,
                                                       FRONTEND_GUIDE_CREDITS, FRONTEND_GUIDE_EXIT};
#define FRONTEND_BUTTON_X 480.0f
#define FRONTEND_BUTTON_Y(i) (316.0f + 27.0f * (float)(i))
#define FRONTEND_SHINE_W 300.0f
#define FRONTEND_SHINE_H 22.0f
static const float FRONTEND_SHINE_RGB[3] = {192 / 255.0f, 63 / 255.0f, 25 / 255.0f};
static const float FRONTEND_GUIDE_RGB[3] = {0.0f, 225 / 255.0f, 0.0f};
/* Loading.swf: 'LoadingAll' at stage (1720,944); the arc bitmap's pixel (7,57) sits on the icon centre. */
#define FRONTEND_LOADING_X 860.0f
#define FRONTEND_LOADING_Y 474.0f
#define FRONTEND_LOADING_PIVOT_X 7.0f
#define FRONTEND_LOADING_PIVOT_Y 57.0f
#define FRONTEND_LOADING_RAD_PER_S 3.14159265f  /* 3 degrees per 60 fps frame */
#define FRONTEND_DECIDE_TICKS 10                 /* button 'down' until EndDecideButton */

typedef struct {
    float scale_x, scale_y, alpha;
} FrontendAnim;

/* Root 'fadeInTitle': black overlay opaque for 5 ticks, then gone after tick 14. */
static inline float frontend_fade(int tick) {
    return tick < 5 ? 1.0f : tick >= 14 ? 0.0f : 1.0f - (float)(tick - 4) / 10.0f;
}

/* Button 'in' (ticks 0..9): scale 0.75 -> 1 while fading in. */
static inline FrontendAnim frontend_button_in(int tick) {
    const float t = tick >= 9 ? 1.0f : tick <= 0 ? 0.0f : (float)tick / 9.0f;
    return (FrontendAnim){0.75f + 0.25f * t, 0.75f + 0.25f * t, t};
}

/* Selected button 'over' loop (60 ticks): shine alpha 0.5, dips to 0.1 and back. */
static inline float frontend_shine_alpha(int tick) {
    const int t = tick % 60;
    if (t <= 14) return 0.5f;
    if (t <= 28) return 0.5f - 0.4f * (float)(t - 14) / 14.0f;
    if (t == 29) return 0.1f;
    if (t <= 45) return 0.1f + 0.4f * (float)(t - 29) / 16.0f;
    return 0.5f;
}

/* Button 'down' (confirm): the shine flashes to full and swells out. */
static inline FrontendAnim frontend_decide(int tick) {
    const float t = tick >= 9 ? 1.0f : tick <= 0 ? 0.0f : (float)tick / 9.0f;
    return (FrontendAnim){1.0f + 0.5f * t, 1.0f + 0.25f * t, 1.0f - t};
}

typedef struct {
    LevelTexture textures[FRONTEND_TEXTURE_COUNT];
    uint32_t logical_width[FRONTEND_TEXTURE_COUNT], logical_height[FRONTEND_TEXTURE_COUNT];
    const char *story_text[5];
    const char *label_text[FRONTEND_GUIDE_EXIT - FRONTEND_LABEL_MAIN + 1];
    uint8_t *blob;
} FrontendAssets;

static inline float frontend_width(const FrontendAssets *a, int texture) {
    return a->logical_width[texture] ? a->logical_width[texture] : a->textures[texture].width;
}

static inline float frontend_height(const FrontendAssets *a, int texture) {
    return a->logical_height[texture] ? a->logical_height[texture] : a->textures[texture].height;
}

static inline void frontend_free(FrontendAssets *frontend) {
    free(frontend->blob);
    memset(frontend, 0, sizeof(*frontend));
}

enum { FRONTEND_TEXT_MAX = 2048 };

typedef struct {
    char labels[FRONTEND_GUIDE_EXIT - FRONTEND_LABEL_MAIN + 1][FRONTEND_TEXT_MAX];
    char captions[5][FRONTEND_TEXT_MAX];
} FrontendTextStorage;

/* Keep title and opening metadata after the uploaded pixels are freed. */
static inline void frontend_keep_metadata(FrontendAssets *out, FrontendTextStorage *text, const FrontendAssets *in) {
    memset(out, 0, sizeof(*out));
    for (int texture = 0; texture < FRONTEND_TEXTURE_COUNT; texture++) {
        out->textures[texture].width = in->textures[texture].width;
        out->textures[texture].height = in->textures[texture].height;
        out->logical_width[texture] = in->logical_width[texture];
        out->logical_height[texture] = in->logical_height[texture];
    }
    for (int label = 0; label <= FRONTEND_GUIDE_EXIT - FRONTEND_LABEL_MAIN; label++) {
        if (!in->label_text[label]) continue;
        memcpy(text->labels[label], in->label_text[label], strlen(in->label_text[label]) + 1);
        out->label_text[label] = text->labels[label];
    }
    for (int caption = 0; caption < 5; caption++) {
        if (!in->story_text[caption]) continue;
        memcpy(text->captions[caption], in->story_text[caption], strlen(in->story_text[caption]) + 1);
        out->story_text[caption] = text->captions[caption];
    }
}

static inline int frontend_load(FrontendAssets *frontend, const char *path) {
    size_t size = 0, offset = 12;
    uint8_t *data = file_read_all(path, &size);
    uint32_t version, count;
    memset(frontend, 0, sizeof(*frontend));
    if (!data || size < offset || memcmp(data, "MN9T", 4)) goto fail;
    memcpy(&version, data + 4, 4);
    memcpy(&count, data + 8, 4);
    if ((version < 5 || version > 8) || count != FRONTEND_TEXTURE_COUNT) goto fail;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t width, height, bytes;
        if (offset + 44 > size) goto fail;
        memcpy(&width, data + offset + 32, 4);
        memcpy(&height, data + offset + 36, 4);
        memcpy(&bytes, data + offset + 40, 4);
        offset += 44;
        uint32_t logical_width = width, logical_height = height;
        if (version >= 8) {
            if (size - offset < 8) goto fail;
            memcpy(&logical_width, data + offset, 4);
            memcpy(&logical_height, data + offset + 4, 4);
            offset += 8;
        }
        if (!width || !height || width > 4096 || height > 4096 || !logical_width || !logical_height ||
            logical_width > width || logical_height > height || bytes != (size_t)width * height * 4 || offset + bytes > size)
            goto fail;
        frontend->logical_width[i] = logical_width;
        frontend->logical_height[i] = logical_height;
        frontend->textures[i] = (LevelTexture){TEX_RGBA8, width, height, 1, bytes, data + offset, 0};
        offset += bytes;
    }
    const int text_count = version >= 6 ? 5 + (version >= 7 ? FRONTEND_GUIDE_EXIT - FRONTEND_LABEL_MAIN + 1 : 0) : 0;
    for (int index = 0; index < text_count; index++) {
        uint32_t length;
        if (size - offset < 4) goto fail;
        memcpy(&length, data + offset, 4);
        offset += 4;
        if (!length || length > FRONTEND_TEXT_MAX || length > size - offset || data[offset + length - 1] ||
            memchr(data + offset, 0, length - 1)) goto fail;
        if (index < 5) frontend->story_text[index] = (const char *)data + offset;
        else frontend->label_text[index - 5] = (const char *)data + offset;
        offset += length;
    }
    if (offset != size) goto fail;
    frontend->blob = data;
    return 0;
fail:
    free(data);
    memset(frontend, 0, sizeof(*frontend));
    return -1;
}

static inline void frontend_trim_glyph(const MessageAssets *message, MessageQuad *quad) {
    const uint8_t *pixels = NULL;
    int width = 0, height = 0;
    if (quad->texture >= LANGUAGE_TEXTURE_BASE) {
        const unsigned page = (unsigned)(quad->texture - LANGUAGE_TEXTURE_BASE);
        if (page >= g_language_font.texture_count) return;
        const LanguageTexture *texture = &g_language_font.textures[page];
        pixels = texture->data;
        width = texture->width;
        height = texture->height;
    } else if (quad->texture >= 0 && (unsigned)quad->texture < message->texture_count) {
        const LevelTexture *texture = &message->textures[quad->texture];
        if (texture->format != TEX_RGBA8) return;
        pixels = texture->data;
        width = texture->width;
        height = texture->height;
    }
    if (!pixels || width <= 0 || height <= 0) return;
    const int start_x = (int)lroundf(quad->uv[0] * width), start_y = (int)lroundf(quad->uv[1] * height);
    const int end_x = (int)lroundf(quad->uv[2] * width), end_y = (int)lroundf(quad->uv[3] * height);
    if (start_x < 0 || start_y < 0 || end_x > width || end_y > height || end_x <= start_x || end_y <= start_y) return;
    int left = end_x, right = start_x, top = end_y, bottom = start_y;
    for (int row = start_y; row < end_y; row++) for (int column = start_x; column < end_x; column++) {
        /* Glyph cells carry faint padding rows; only count visible ink. */
        if (pixels[((size_t)row * width + column) * 4 + 3] < 64) continue;
        if (column < left) left = column;
        if (column + 1 > right) right = column + 1;
        if (row < top) top = row;
        if (row + 1 > bottom) bottom = row + 1;
    }
    if (right <= left || bottom <= top) return;
    const float x = quad->corners[0][0], y = quad->corners[0][1];
    const float scale_x = (quad->corners[1][0] - x) / (end_x - start_x);
    const float scale_y = (quad->corners[3][1] - y) / (end_y - start_y);
    for (int vertex = 0; vertex < 4; vertex++) {
        quad->corners[vertex][0] = x + ((vertex == 1 || vertex == 2 ? right : left) - start_x) * scale_x;
        quad->corners[vertex][1] = y + ((vertex >= 2 ? bottom : top) - start_y) * scale_y;
    }
    quad->uv[0] = (float)left / width;
    quad->uv[1] = (float)top / height;
    quad->uv[2] = (float)right / width;
    quad->uv[3] = (float)bottom / height;
}

/* Capital heights of the English label artwork on the 960-wide view (Title.swf's 28 px text). */
enum { FRONTEND_BUTTON_CAP = 11, FRONTEND_TEXT_CAP = 10 };

static inline float frontend_label_cap(int label) {
    return label <= FRONTEND_LABEL_EXIT ? FRONTEND_BUTTON_CAP : FRONTEND_TEXT_CAP;
}

/* Draws text at one font size for every language: cap_height sets the height of 'H', width only shrinks overlong text. */
static inline int frontend_text_quads(const MessageAssets *message, const char *text, float center_x, float center_y,
                                      float width, float cap_height, float scale_x, float scale_y, const float tint[4],
                                      MessageQuad *quads, int maximum) {
    if (!message || !message->font_count || !text || width <= 0 || cap_height <= 0 || scale_x <= 0 || scale_y <= 0 ||
        tint[3] <= 0 || maximum <= 0) return 0;
    const MessageField field = {.width = 100000, .font = 0};
    const int count = msg_text_quads(message, &field, text, quads, 0, maximum);
    if (!count) return 0;
    for (int quad = 0; quad < count; quad++) frontend_trim_glyph(message, &quads[quad]);
    float left = quads[0].corners[0][0], right = left, top = quads[0].corners[0][1], bottom = top;
    for (int quad = 0; quad < count; quad++) for (int vertex = 0; vertex < 4; vertex++) {
        left = fminf(left, quads[quad].corners[vertex][0]);
        right = fmaxf(right, quads[quad].corners[vertex][0]);
        top = fminf(top, quads[quad].corners[vertex][1]);
        bottom = fmaxf(bottom, quads[quad].corners[vertex][1]);
    }
    if (right <= left || bottom <= top) return 0;
    /* Unicode glyphs are already scaled to the message font, so the Latin 'H' sets the size for every script. */
    MessageQuad reference;
    if (msg_text_quads(message, &field, "H", &reference, 0, 1) == 1) {
        frontend_trim_glyph(message, &reference);
        if (reference.corners[2][1] > reference.corners[0][1]) {
            top = reference.corners[0][1];
            bottom = reference.corners[2][1];
        }
    }
    const float fit = fminf(width / (right - left), cap_height / (bottom - top));
    for (int quad = 0; quad < count; quad++) {
        for (int vertex = 0; vertex < 4; vertex++) {
            quads[quad].corners[vertex][0] = center_x + (quads[quad].corners[vertex][0] - (left + right) * 0.5f) * fit * scale_x;
            quads[quad].corners[vertex][1] = center_y + (quads[quad].corners[vertex][1] - (top + bottom) * 0.5f) * fit * scale_y;
        }
        for (int channel = 0; channel < 4; channel++) quads[quad].mul[channel] *= tint[channel];
    }
    return count;
}

static inline int frontend_label_quads(const FrontendAssets *frontend, const MessageAssets *message, int label,
                                       float center_x, float center_y, float width, float height,
                                       float scale_x, float scale_y, const float tint[4], MessageQuad *quads, int maximum) {
    if (!frontend || label < FRONTEND_LABEL_MAIN || label > FRONTEND_GUIDE_EXIT) return 0;
    if (g_language.selected == 0 && frontend->textures[label].width) return 0;
    return frontend_text_quads(message, frontend->label_text[label - FRONTEND_LABEL_MAIN], center_x, center_y,
                                width, height, scale_x, scale_y, tint, quads, maximum);
}

static inline int frontend_footer_quads(const FrontendAssets *frontend, const MessageAssets *message, int caption,
                                        int guide, MessageQuad *quads, int maximum) {
    if (frontend && g_language.selected == 0 && frontend->textures[caption].width) return 0;
    const float colors[2][4] = {{1, 1, 1, 1},
        {FRONTEND_GUIDE_RGB[0], FRONTEND_GUIDE_RGB[1], FRONTEND_GUIDE_RGB[2], 1}};
    float x = 92;
    int total = 0;
    for (int entry = 0; entry < 2; entry++) {
        if (entry && guide < 0) break;
        const int count = frontend_label_quads(frontend, message, entry ? guide : caption, 0, 490,
            entry ? 912 - x : 96, FRONTEND_TEXT_CAP, 1, 1, colors[entry], quads + total, maximum - total);
        if (!count) return total;
        float left = quads[total].corners[0][0], right = left;
        for (int quad = total; quad < total + count; quad++) {
            left = fminf(left, quads[quad].corners[0][0]);
            right = fmaxf(right, quads[quad].corners[1][0]);
        }
        for (int quad = total; quad < total + count; quad++) for (int vertex = 0; vertex < 4; vertex++)
            quads[quad].corners[vertex][0] += x - left;
        x += right - left + 18;
        total += count;
    }
    return total;
}

static inline int frontend_caption_quads(const FrontendAssets *frontend, const MessageAssets *message, int index,
                                          float top, float alpha, MessageQuad *quads, int maximum) {
    if (!message || !message->font_count || index < 0 || index >= 5 || !frontend->story_text[index] ||
        !language_lookup(frontend->story_text[index], strlen(frontend->story_text[index]), NULL)) return 0;
    const MessageField field = {.x = 48, .y = top, .width = 864, .align = 2, .font = 0};
    const int count = msg_text_quads(message, &field, frontend->story_text[index], quads, 0, maximum);
    for (int quad = 0; quad < count; quad++) quads[quad].mul[3] = alpha;
    return count;
}
#endif
