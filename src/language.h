#ifndef MN9_LANGUAGE_H
#define MN9_LANGUAGE_H
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "file_io.h"

enum { LANGUAGE_COUNT = 11, LANGUAGE_LATIN_COUNT = 6 };
enum { LANGUAGE_MAX_TEXTURES = 64, LANGUAGE_TEXTURE_BASE = 1024 };
typedef struct {
    uint16_t width, height;
    const uint8_t *data;
} LanguageTexture;
typedef struct {
    uint32_t code, texture;
    uint16_t x, y, width, height;
    float advance;
} LanguageGlyph;
typedef struct {
    uint8_t *blob;
    uint32_t texture_count, glyph_count;
    float pitch;
    float texel_scale;
    LanguageTexture textures[LANGUAGE_MAX_TEXTURES];
    const LanguageGlyph *glyphs;
    unsigned generation;
} LanguageFont;
static LanguageFont g_language_font;
static const char *const language_codes[LANGUAGE_COUNT] = {
    "en", "fr", "es", "it", "de", "pt", "ru", "ja", "ko", "zh-Hans", "zh-Hant"};
static const char *const language_names[LANGUAGE_COUNT] = {
    "English", "French", "Spanish", "Italian", "German", "Portuguese", "Russian", "Japanese", "Korean",
    "Chinese (Simplified)", "Chinese (Traditional)"};

typedef struct {
    char *key, *text;
    size_t length;
} LanguageEntry;

typedef struct {
    char root[512];
    unsigned available;
    int selected;
    LanguageEntry *entries;
    uint32_t count;
    char *storage;
} LanguageState;

static LanguageState g_language = {.available = 1};

static inline uint32_t language_next(const char **text, const char *end) {
    if (*text >= end) return 0;
    uint32_t code = (unsigned char)*(*text)++;
    if (code < 128) return code;
    unsigned extra;
    if (code >= 0xc2 && code <= 0xdf) { code &= 31; extra = 1; }
    else if (code >= 0xe0 && code <= 0xef) { code &= 15; extra = 2; }
    else if (code >= 0xf0 && code <= 0xf4) { code &= 7; extra = 3; }
    else return 0;
    if ((size_t)(end - *text) < extra) return 0;
    for (unsigned index = 0; index < extra; index++) {
        const unsigned byte = (unsigned char)*(*text)++;
        if ((byte & 0xc0) != 0x80) return 0;
        code = (code << 6) | (byte & 63);
    }
    if ((extra == 1 && code < 128) || (extra == 2 && code < 2048) || (extra == 3 && code < 65536) ||
        code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)) return 0;
    return code;
}

static inline void language_font_free(void) {
    const unsigned generation = g_language_font.generation + 1;
    free(g_language_font.blob);
    memset(&g_language_font, 0, sizeof(g_language_font));
    g_language_font.generation = generation;
}

static inline int language_font_load(const char *path) {
    size_t size = 0, offset = 20;
    uint8_t *bytes = file_read_all(path, &size);
    uint32_t version = 0;
    if (!bytes || size < 20 || size > 64u * 1024 * 1024 || memcmp(bytes, "MNLG", 4)) goto fail;
    memcpy(&version, bytes + 4, 4);
    if (version < 1 || version > 2) goto fail;
    LanguageFont font = {0};
    font.texel_scale = 1;
    if (version >= 2) {
        if (size - offset < 4) goto fail;
        memcpy(&font.texel_scale, bytes + offset, 4);
        offset += 4;
        if (!isfinite(font.texel_scale) || font.texel_scale <= 0 || font.texel_scale > 1) goto fail;
    }
    memcpy(&font.texture_count, bytes + 8, 4);
    memcpy(&font.glyph_count, bytes + 12, 4);
    memcpy(&font.pitch, bytes + 16, 4);
    if (!font.texture_count || font.texture_count > LANGUAGE_MAX_TEXTURES || !font.glyph_count ||
        font.glyph_count > 8192 || !isfinite(font.pitch) || font.pitch <= 0) goto fail;
    for (uint32_t index = 0; index < font.texture_count; index++) {
        if (size - offset < 4) goto fail;
        LanguageTexture *texture = &font.textures[index];
        memcpy(&texture->width, bytes + offset, 2);
        memcpy(&texture->height, bytes + offset + 2, 2);
        offset += 4;
        const size_t length = (size_t)texture->width * texture->height * 4;
        if (!texture->width || !texture->height || texture->width > 2048 || texture->height > 2048 || length > size - offset)
            goto fail;
        texture->data = bytes + offset;
        offset += length;
    }
    if ((size_t)font.glyph_count * 20 != size - offset || sizeof(LanguageGlyph) != 20) goto fail;
    font.glyphs = (const LanguageGlyph *)(bytes + offset);
    for (uint32_t index = 0; index < font.glyph_count; index++) {
        const LanguageGlyph *glyph = &font.glyphs[index];
        if (!glyph->code || glyph->code > 0x10ffff || (glyph->code >= 0xd800 && glyph->code <= 0xdfff) ||
            (index && glyph->code <= font.glyphs[index - 1].code) || glyph->texture >= font.texture_count ||
            !isfinite(glyph->advance) || glyph->advance < 0) goto fail;
        const LanguageTexture *texture = &font.textures[glyph->texture];
        if ((uint32_t)glyph->x + glyph->width > texture->width || (uint32_t)glyph->y + glyph->height > texture->height)
            goto fail;
    }
    language_font_free();
    font.blob = bytes;
    font.generation = g_language_font.generation;
    g_language_font = font;
    return 0;
fail:
    free(bytes);
    return -1;
}

static inline const LanguageGlyph *language_glyph(uint32_t code) {
    uint32_t first = 0, last = g_language_font.glyph_count;
    while (first < last) {
        const uint32_t middle = first + (last - first) / 2;
        if (g_language_font.glyphs[middle].code < code) first = middle + 1;
        else last = middle;
    }
    return first < g_language_font.glyph_count && g_language_font.glyphs[first].code == code ? &g_language_font.glyphs[first] : NULL;
}

static inline int language_cycle(unsigned mask, int current, int direction, int count) {
    if (!(mask & 1)) mask |= 1;
    if (current < 0 || current >= count || !(mask & (1u << current))) current = 0;
    for (int step = 0; step < count; step++) {
        current = (current + (direction < 0 ? count - 1 : 1)) % count;
        if (mask & (1u << current)) return current;
    }
    return 0;
}

static inline int language_latin(const uint8_t *source, size_t length, char *destination) {
    static const uint16_t high[32] = {
        0x20ac,0,0x201a,0x0192,0x201e,0x2026,0x2020,0x2021,0x02c6,0x2030,0x0160,0x2039,0x0152,0,0x017d,0,
        0,0x2018,0x2019,0x201c,0x201d,0x2022,0x2013,0x2014,0x02dc,0x2122,0x0161,0x203a,0x0153,0,0x017e,0x0178};
    size_t output = 0;
    for (size_t offset = 0; offset < length;) {
        unsigned code = source[offset++];
        if (code >= 0x80) {
            unsigned extra;
            if (code >= 0xc2 && code <= 0xdf) { code &= 31; extra = 1; }
            else if (code >= 0xe0 && code <= 0xef) { code &= 15; extra = 2; }
            else return -1;
            if (extra > length - offset) return -1;
            for (unsigned index = 0; index < extra; index++) {
                const unsigned byte = source[offset++];
                if ((byte & 0xc0) != 0x80) return -1;
                code = (code << 6) | (byte & 63);
            }
            if ((extra == 1 && code < 0x80) || (extra == 2 && code < 0x800)) return -1;
        }
        if (!code) return -1;
        if (code > 255 || (code >= 0x80 && code < 0xa0)) {
            unsigned index = 0;
            while (index < 32 && high[index] != code) index++;
            if (index == 32) return -1;
            code = index + 0x80;
        }
        destination[output++] = (char)code;
    }
    destination[output] = 0;
    return (int)output;
}

static inline int language_entry_compare(const void *left, const void *right) {
    return strcmp(((const LanguageEntry *)left)->key, ((const LanguageEntry *)right)->key);
}

static inline void language_clear(void) {
    free(g_language.entries);
    free(g_language.storage);
    g_language.entries = NULL;
    g_language.storage = NULL;
    g_language.count = 0;
    g_language.selected = 0;
}

static inline int language_catalog_mode(const uint8_t *bytes, size_t size, int unicode) {
    if (size < 12 || memcmp(bytes, "MNLC\x01\0\0\0", 8)) return -1;
    uint32_t count;
    memcpy(&count, bytes + 8, 4);
    if (count > 100000 || count > (size - 12) / 8) return -1;
    LanguageEntry *entries = calloc((size_t)count + 1, sizeof(*entries));
    char *storage = malloc(size);
    if (!entries || !storage) { free(entries); free(storage); return -1; }
    size_t offset = 12, used = 0;
    uint32_t written = 0;
    for (uint32_t index = 0; index < count; index++) {
        LanguageEntry entry = {0};
        int valid = 1;
        for (int side = 0; side < 2; side++) {
            uint32_t length;
            if (size - offset < 4) goto fail;
            memcpy(&length, bytes + offset, 4);
            offset += 4;
            if (length > size - offset || used + (size_t)length + 1 > size) goto fail;
            char *text = storage + used;
            int encoded;
            if (side && unicode) {
                const char *cursor = (const char *)bytes + offset, *end = cursor + length;
                encoded = (int)length;
                while (cursor < end) if (!language_next(&cursor, end)) { encoded = -1; break; }
                memcpy(text, bytes + offset, length);
                text[length] = 0;
            } else encoded = language_latin(bytes + offset, length, text);
            if (encoded < 0) valid = 0;
            if (!side) entry.key = text;
            else { entry.text = text; entry.length = encoded >= 0 ? (size_t)encoded : 0; }
            used += (size_t)length + 1;
            offset += length;
        }
        if (valid) entries[written++] = entry;
    }
    if (offset != size) goto fail;
    qsort(entries, written, sizeof(*entries), language_entry_compare);
    language_clear();
    g_language.entries = entries;
    g_language.storage = storage;
    g_language.count = written;
    return 0;
fail:
    free(entries);
    free(storage);
    return -1;
}

static inline int language_catalog(const uint8_t *bytes, size_t size) { return language_catalog_mode(bytes, size, 0); }

static inline void language_init(const char *asset) {
    const char *slash = strrchr(asset, '/');
    const size_t length = slash ? (size_t)(slash - asset + 1) : 0;
    language_clear();
    language_font_free();
    g_language.available = 1;
    if (length >= sizeof(g_language.root)) { g_language.root[0] = 0; return; }
    memcpy(g_language.root, asset, length);
    g_language.root[length] = 0;
    for (int index = 1; index < LANGUAGE_COUNT; index++) {
        char path[576];
        snprintf(path, sizeof(path), "%slanguages/%s/text.bin", g_language.root, language_codes[index]);
        size_t size = 0;
        uint8_t *bytes = file_read_all(path, &size);
        uint32_t count = 0;
        if (bytes && size >= 12) memcpy(&count, bytes + 8, 4);
        const int catalog = bytes && size >= 12 && count && !memcmp(bytes, "MNLC\x01\0\0\0", 8);
        free(bytes);
        if (!catalog) continue;
        if (index >= LANGUAGE_LATIN_COUNT) {
            snprintf(path, sizeof(path), "%slanguages/%s/font.bin", g_language.root, language_codes[index]);
            if (language_font_load(path)) continue;
            language_font_free();
        }
        g_language.available |= 1u << index;
    }
}

static inline int language_select(int index) {
    if (index < 0 || index >= LANGUAGE_COUNT || !(g_language.available & (1u << index))) index = 0;
    if (index == g_language.selected) return index;
    if (!index) { language_clear(); language_font_free(); return 0; }
    char path[576];
    language_font_free();
    if (index >= LANGUAGE_LATIN_COUNT) {
        snprintf(path, sizeof(path), "%slanguages/%s/font.bin", g_language.root, language_codes[index]);
        if (language_font_load(path)) { language_clear(); g_language.available &= ~(1u << index); return 0; }
    }
    snprintf(path, sizeof(path), "%slanguages/%s/text.bin", g_language.root, language_codes[index]);
    size_t size = 0;
    uint8_t *bytes = file_read_all(path, &size);
    const int result = bytes && size <= 16u * 1024 * 1024 ? language_catalog_mode(bytes, size, index >= LANGUAGE_LATIN_COUNT) : -1;
    free(bytes);
    if (result) { language_clear(); language_font_free(); g_language.available &= ~(1u << index); return 0; }
    g_language.selected = index;
    return index;
}

static inline const char *language_lookup(const char *text, size_t length, size_t *translated_length) {
    if (!text || !g_language.count) return NULL;
    size_t first = 0, last = g_language.count;
    while (first < last) {
        const size_t middle = first + (last - first) / 2;
        const LanguageEntry *entry = &g_language.entries[middle];
        const size_t key_length = strlen(entry->key), common = key_length < length ? key_length : length;
        int comparison = memcmp(text, entry->key, common);
        if (!comparison) comparison = length < key_length ? -1 : length > key_length;
        if (comparison < 0) last = middle;
        else if (comparison > 0) first = middle + 1;
        else { if (translated_length) *translated_length = entry->length; return entry->text; }
    }
    return NULL;
}

/* The selected language draws through its own Unicode font (Russian, Japanese, Korean, Chinese). */
static inline int language_unicode(void) {
    return g_language.selected >= LANGUAGE_LATIN_COUNT && g_language_font.glyph_count && g_language_font.pitch > 0;
}

static inline const char *language_text(const char *english) {
    const char *translated = language_lookup(english, strlen(english), NULL);
    return translated ? translated : english;
}
#endif