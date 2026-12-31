#ifndef MN9_PICTURE_STORY_H
#define MN9_PICTURE_STORY_H

#include <math.h>
#include "message_window.h"
#include "start_effect.h"

#define PICTURE_PAGES 128
#define PICTURE_FADES 32
typedef struct { float start, end; char text[512], cue[32]; } PicturePage;
typedef struct { float time; uint32_t operation; char cue[32]; float volume, fade; } PictureEvent;
typedef struct { int active, cue, stop; float time, duration, from, target, volume; } PictureFade;
/* font: bits 0-7 font, 8-9 CREDIT_ALIGN_* (0 centred on x), 16-23 colour (0 white, 1 cyan heading, 2 dim). */
typedef struct { float y, x, width; uint32_t first, count, font; } CreditRow;
enum { CREDIT_ALIGN_LEFT = 1, CREDIT_ALIGN_RIGHT = 2, CREDIT_FONTS = 4 };
typedef struct {
    StartEffect art;
    uint8_t *data;
    const PicturePage *pages;
    const PictureEvent *events;
    MessagePage messages[PICTURE_PAGES];
    PictureFade fades[PICTURE_FADES];
    unsigned page_count, event_count, next_event;
    float duration, time, black, black_from, black_target, black_time, black_duration;
    int skip;
    const CreditRow *credit_rows;
    const uint32_t *credit_units;
    const float *credit_ends, *credit_speeds;  /* speeds: px/s per block, NULL = credit_speed (v1) */
    MessageFont credit_fonts[CREDIT_FONTS];
    unsigned credit_row_count, credit_unit_count, credit_block_count, credit_font_count;
    float credit_speed;
} PictureStory;

static inline int picture_number(float value, float minimum, float maximum) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return (bits & 0x7f800000u) != 0x7f800000u && value >= minimum && value <= maximum;
}

static inline void picture_free(PictureStory *story) {
    start_effect_free(&story->art);
    free(story->data);
    memset(story, 0, sizeof(*story));
}

static inline int picture_credit_metadata(PictureStory *story, size_t size) {
    size_t offset = 4;
    const uint32_t *header = msg_take(story->data, size, &offset, 28);
    if (!header || (header[0] != 1 && header[0] != 2) || !header[1] || header[1] > 400000 || header[2] > 16000000 ||
        (header[0] == 1 ? header[5] != 2 : !header[5] || header[5] > CREDIT_FONTS) || !header[6] || header[6] > 16)
        return -1;
    story->credit_row_count = header[1];
    story->credit_unit_count = header[2];
    story->credit_font_count = header[5];
    story->credit_block_count = header[6];
    memcpy(&story->duration, header + 3, 4);
    memcpy(&story->credit_speed, header + 4, 4);
    if (!picture_number(story->duration, 1, 86400) || !picture_number(story->credit_speed, 1, 1000)) return -1;
    story->credit_rows = msg_take(story->data, size, &offset, (size_t)header[1] * sizeof(CreditRow));
    story->credit_ends = msg_take(story->data, size, &offset, (size_t)header[6] * sizeof(float));
    if (!story->credit_rows || !story->credit_ends) return -1;
    story->credit_speeds = NULL;
    if (header[0] == 2 && !(story->credit_speeds = msg_take(story->data, size, &offset, (size_t)header[6] * sizeof(float))))
        return -1;
    for (unsigned index = 0; index < story->credit_block_count; index++)
        if (!picture_number(story->credit_ends[index], 0, 5000000) ||
            (index && story->credit_ends[index] < story->credit_ends[index - 1]) ||
            (story->credit_speeds && !picture_number(story->credit_speeds[index], 1, 1000))) return -1;
    for (unsigned index = 0; index < story->credit_font_count; index++) {
        MessageFont *font = &story->credit_fonts[index];
        const uint8_t *record = msg_take(story->data, size, &offset, 28);
        if (!record) return -1;
        memcpy(&font->size, record, 12);
        memcpy(&font->cell, record + 12, 4);
        memcpy(&font->texture, record + 16, 4);
        memcpy(&font->first, record + 20, 8);
        if (font->first || !font->count || font->count > 65535 || !font->cell || font->cell > 256 ||
            !picture_number(font->size, 1, 256) || !picture_number(font->pitch, 1, 256) ||
            !picture_number(font->kerning, -256, 256) || font->texture < 0 ||
            (unsigned)font->texture >= story->art.texture_count) return -1;
        font->glyphs = msg_take(story->data, size, &offset, (size_t)font->count * sizeof(MessageGlyph));
        if (!font->glyphs) return -1;
        const LevelTexture *texture = &story->art.textures[font->texture];
        for (unsigned glyph = 0; glyph < font->count; glyph++) {
            const MessageGlyph *value = &font->glyphs[glyph];
            if (value->x + value->w > texture->width || value->y + value->h > texture->height ||
                !picture_number(value->advance, 0, 256)) return -1;
        }
    }
    story->credit_units = msg_take(story->data, size, &offset, (size_t)header[2] * sizeof(uint32_t));
    if (!story->credit_units || offset != size) return -1;
    for (unsigned index = 1; index < story->credit_font_count; index++)
        if (story->credit_fonts[index].count != story->credit_fonts[0].count) return -1;
    for (unsigned index = 0; index < story->credit_unit_count; index++)
        if (story->credit_units[index] >= story->credit_fonts[0].count) return -1;
    for (unsigned index = 0; index < story->credit_row_count; index++) {
        const CreditRow *row = &story->credit_rows[index];
        if (!picture_number(row->y, 0, 5000000) || !picture_number(row->x, 0, 960) ||
            !picture_number(row->width, 1, 960) || (row->font & 0xff) >= story->credit_font_count ||
            ((row->font >> 8) & 0xff) > CREDIT_ALIGN_RIGHT || (row->font >> 16) > 2 || row->first > header[2] ||
            row->count > header[2] - row->first || (index && row->y < story->credit_rows[index - 1].y)) return -1;
    }
    return 0;
}

static inline int picture_load(PictureStory *story, const char *metadata, const char *art) {
    memset(story, 0, sizeof(*story));
    size_t size = 0;
    story->data = file_read_all(metadata, &size);
    if (story->data && size >= 32 && !memcmp(story->data, "MN9R", 4)) {
        if (start_effect_load(&story->art, art) || picture_credit_metadata(story, size)) goto fail;
        return 0;
    }
    if (!story->data || size < 20 || memcmp(story->data, "MN9P", 4)) goto fail;
    uint32_t header[3];
    memcpy(header, story->data + 4, sizeof(header));
    memcpy(&story->duration, story->data + 16, sizeof(float));
    if (header[0] != 1 || header[1] > PICTURE_PAGES || header[2] > 1024 ||
        !picture_number(story->duration, 0, 900) ||
        size != 20 + header[1] * sizeof(PicturePage) + header[2] * sizeof(PictureEvent)) goto fail;
    story->page_count = header[1];
    story->event_count = header[2];
    story->pages = (const PicturePage *)(story->data + 20);
    story->events = (const PictureEvent *)(story->pages + story->page_count);
    for (unsigned index = 0; index < story->page_count; index++) {
        const PicturePage *page = &story->pages[index];
        if (!picture_number(page->start, 0, story->duration) || !picture_number(page->end, page->start, 900) ||
            !memchr(page->text, 0, sizeof(page->text)) || !memchr(page->cue, 0, sizeof(page->cue)) ||
            (index && page->start < story->pages[index - 1].start)) goto fail;
        story->messages[index] = (MessagePage){MSG_CHARA_OTHER, 0, MSG_WINDOW_CAPTION, "", page->text, page->cue};
    }
    for (unsigned index = 0; index < story->event_count; index++) {
        const PictureEvent *event = &story->events[index];
        if (event->operation > 3 || !picture_number(event->time, 0, 900) ||
            !picture_number(event->volume, 0, 1) || !picture_number(event->fade, 0, 30) ||
            !memchr(event->cue, 0, sizeof(event->cue)) ||
            (index && event->time < story->events[index - 1].time)) goto fail;
    }
    if (start_effect_load(&story->art, art)) goto fail;
    return 0;
fail:
    picture_free(story);
    return -1;
}

static inline void picture_start(PictureStory *story, MessagePlayer *message, const AudioBank *bank) {
    story->next_event = 0;
    story->time = story->black = story->black_from = story->black_target = story->black_time = story->black_duration = 0;
    story->skip = story->credit_rows != NULL;
    memset(story->fades, 0, sizeof(story->fades));
    message_init(message, bank);
    message->pages = story->messages;
    message->last = (int)story->page_count - 1;
}

static inline float picture_blend(float time, float start, float duration) {
    return duration > 0 ? fminf(1, fmaxf(0, (time - start) / duration)) : 1;
}

static inline void picture_stop(AudioMixer *mixer, int cue) {
    if (cue >= 0) audio_stop_cue(mixer, cue);
    else audio_play_music(mixer, -1);
}

static inline int picture_update(PictureStory *story, MessagePlayer *message, AudioMixer *mixer, float dt) {
    if (dt <= 0) return 0;
    story->time += dt;
    if (story->credit_rows) {
        message->state = MSG_IDLE;
        message->page = -1;
        story->black = fmaxf(0, 1 - story->time);
        return story->time >= story->duration;
    }
    while (story->next_event < story->event_count && story->events[story->next_event].time <= story->time) {
        const PictureEvent *event = &story->events[story->next_event++];
        if (event->operation == 3) { story->skip = event->volume > .5f; continue; }
        if (event->operation == 2) {
            const float alpha = picture_blend(event->time, story->black_time, story->black_duration);
            story->black_from += (story->black_target - story->black_from) * alpha;
            story->black_target = event->volume;
            story->black_time = event->time;
            story->black_duration = event->fade;
            continue;
        }
        /* A name the cues lack is the music bank's BGM; its fades key on -2 - music. */
        int cue = audio_find_cue(mixer->bank, event->cue);
        const int music = cue < 0 ? audio_find_music(mixer->music_bank ? mixer->music_bank : mixer->bank, event->cue) : -1;
        if (cue < 0 && music < 0) continue;
        if (cue < 0) cue = -2 - music;
        PictureFade *fade = NULL;
        for (unsigned index = 0; index < PICTURE_FADES; index++)
            if (story->fades[index].active && story->fades[index].cue == cue) { fade = &story->fades[index]; break; }
        if (!fade) for (unsigned index = 0; index < PICTURE_FADES; index++)
            if (!story->fades[index].active) { fade = &story->fades[index]; break; }
        if (event->operation == 0) {
            if (music >= 0) {
                audio_music_gain(mixer, event->fade > 0 ? 0 : event->volume);
                audio_play_music(mixer, music);
            } else audio_play(mixer, cue, event->fade > 0 ? 0 : event->volume);
            if (fade) *fade = (PictureFade){1, cue, 0, event->time, event->fade, 0, event->volume, 0};
        } else if (event->fade > 0 && fade) {
            *fade = (PictureFade){1, cue, 1, event->time, event->fade, 1, 0, 1};
        } else picture_stop(mixer, cue);
    }
    for (unsigned index = 0; index < PICTURE_FADES; index++) {
        PictureFade *fade = &story->fades[index];
        if (!fade->active) continue;
        const float alpha = picture_blend(story->time, fade->time, fade->duration);
        fade->volume = fade->from + (fade->target - fade->from) * alpha;
        if (fade->cue >= 0) audio_cue_volume(mixer, fade->cue, fade->volume);
        else audio_music_gain(mixer, fade->volume);
        if (alpha >= 1) { if (fade->stop) picture_stop(mixer, fade->cue); fade->active = 0; }
    }
    const float alpha = picture_blend(story->time, story->black_time, story->black_duration);
    story->black = story->black_from + (story->black_target - story->black_from) * alpha;
    message->state = MSG_IDLE;
    message->page = -1;
    for (unsigned index = 0; index < story->page_count; index++) {
        const PicturePage *page = &story->pages[index];
        if (story->time < page->start || story->time >= page->end) continue;
        message->page = (int)index;
        message->state = MSG_SHOWING;
        message->t = story->time - page->start;
        message->window_t = message->t + .5f;
        message->voice = page->end - page->start;
    }
    return story->duration > 0 && story->time >= story->duration;
}

static inline int picture_quads(const PictureStory *story, MessageQuad *quads, int maximum) {
    if (!story->art.frame_count) return 0;
    unsigned frame = (unsigned)(story->time * story->art.fps);
    if (frame >= story->art.frame_count) frame = story->art.frame_count - 1;
    const StartFrame *source = &story->art.frames[frame];
    const int count = (int)source->count < maximum ? (int)source->count : maximum;
    for (int index = 0; index < count; index++) {
        const StartQuad *quad = &story->art.quads[source->first + index];
        MessageQuad *output = &quads[index];
        *output = (MessageQuad){.texture = quad->texture, .uv = {0, 0, 1, 1}};
        memcpy(output->corners, quad->corners, sizeof(output->corners));
        memcpy(output->mul, quad->mul, sizeof(output->mul));
        memcpy(output->add, quad->add, sizeof(output->add));
    }
    return count;
}

static inline float picture_credit_block_speed(const PictureStory *story, unsigned block) {
    return story->credit_speeds ? story->credit_speeds[block] : story->credit_speed;
}

/* Scroll (credit y entering at the bottom edge) after time seconds; a block's speed holds while its rows enter. */
static inline float picture_credit_scroll(const PictureStory *story, float time) {
    float start = 0, elapsed = 0;
    for (unsigned block = 0; block + 1 < story->credit_block_count; block++) {
        const float speed = picture_credit_block_speed(story, block), span = (story->credit_ends[block] - start) / speed;
        if (time < elapsed + span) return start + (time - elapsed) * speed;
        elapsed += span;
        start = story->credit_ends[block];
    }
    return start + (time - elapsed) * picture_credit_block_speed(story, story->credit_block_count - 1);
}

static inline float picture_credit_time(const PictureStory *story, float scroll) {
    float start = 0, elapsed = 0;
    unsigned block = 0;
    for (; block + 1 < story->credit_block_count && scroll > story->credit_ends[block]; block++) {
        elapsed += (story->credit_ends[block] - start) / picture_credit_block_speed(story, block);
        start = story->credit_ends[block];
    }
    return elapsed + (scroll - start) / picture_credit_block_speed(story, block);
}

/* The original's "Skip to the next part?": jumps to the next block's first line; 1 when none is left. */
static inline int picture_credit_next(PictureStory *story) {
    const float scroll = picture_credit_scroll(story, story->time);
    for (unsigned block = 0; block + 1 < story->credit_block_count; block++)
        if (scroll + 1 < story->credit_ends[block]) {
            story->time = fmaxf(story->time, picture_credit_time(story, story->credit_ends[block]));
            return 0;
        }
    return 1;
}

static inline int picture_credit_quads(const PictureStory *story, MessageQuad *quads, int maximum,
                                       unsigned *row_index, unsigned *letter) {
    static const float colours[3][4] = {{1, 1, 1, 1}, {.3f, .95f, .95f, 1}, {.72f, .72f, .72f, 1}};
    const float scroll = picture_credit_scroll(story, story->time);
    if (*row_index == UINT32_MAX) {
        unsigned low = 0, high = story->credit_row_count;
        while (low < high) {
            const unsigned middle = low + (high - low) / 2;
            if (544 + story->credit_rows[middle].y - scroll < -256) low = middle + 1;
            else high = middle;
        }
        *row_index = low;
        *letter = 0;
    }
    int count = 0;
    while (*row_index < story->credit_row_count && count < maximum) {
        const CreditRow *row = &story->credit_rows[*row_index];
        const float top = 544 + row->y - scroll;
        if (top >= 544) break;
        const MessageFont *font = &story->credit_fonts[row->font & 0xff];
        const float raster = msg_font_texel_scale(font);
        const LevelTexture *texture = &story->art.textures[font->texture];
        const unsigned align = (row->font >> 8) & 0xff;
        const float *colour = colours[row->font >> 16];
        float width = 0, before = 0;
        for (unsigned index = 0; index < row->count; index++) {
            const float advance = font->glyphs[story->credit_units[row->first + index]].advance;
            width += advance;
            if (index < *letter) before += advance;
        }
        const float scale = width > row->width ? row->width / width : 1;
        const float left = align == CREDIT_ALIGN_LEFT ? row->x : align == CREDIT_ALIGN_RIGHT ? row->x - width * scale :
                           row->x - width * scale * .5f;
        float x = left + before * scale;
        while (*letter < row->count && count < maximum) {
            const MessageGlyph *glyph = &font->glyphs[story->credit_units[row->first + (*letter)++]];
            if (top + glyph->h * raster * scale > 0 && glyph->advance > 0) {
                const float right = x + glyph->w * raster * scale, bottom = top + glyph->h * raster * scale;
                quads[count++] = (MessageQuad){.texture = font->texture, .corners = {{x, top}, {right, top}, {right, bottom}, {x, bottom}},
                    .uv = {(float)glyph->x / texture->width, (float)glyph->y / texture->height,
                           (float)(glyph->x + glyph->w) / texture->width, (float)(glyph->y + glyph->h) / texture->height},
                    .mul = {colour[0], colour[1], colour[2], colour[3]}};
            }
            x += glyph->advance * scale;
        }
        if (*letter == row->count) { (*row_index)++; *letter = 0; }
    }
    return count;
}

#endif