#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "frontend.h"
#include "help_info.h"
#include "menu_art.h"
#include "picture_story.h"

static void same_quad(const MessageQuad *a, const MessageQuad *b) {
    assert(a->texture == b->texture);
    assert(!memcmp(a->corners, b->corners, sizeof(a->corners)));
    assert(!memcmp(a->uv, b->uv, sizeof(a->uv)));
}

static void same_font(const MessageFont *standard, const MessageFont *high) {
    assert(standard->size == high->size && standard->pitch == high->pitch &&
           standard->kerning == high->kerning && standard->cell == high->cell &&
           standard->first == high->first && standard->count == high->count);
    assert(msg_font_texel_scale(high) == msg_font_texel_scale(standard) * .5f);
    for (unsigned index = 0; index < standard->count; index++) {
        const MessageGlyph *a = &standard->glyphs[index], *b = &high->glyphs[index];
        assert(a->advance == b->advance && a->w * 2 == b->w && a->h * 2 == b->h);
    }
}

static void exported_assets(const char *standard, const char *high) {
    const char *roots[2] = {standard, high};
    FrontendAssets frontend[2];
    static MessageAssets message[2];
    static HelpAssets help[2];
    MenuArt menu[2];
    char path[2048];
    for (int quality = 0; quality < 2; quality++) {
        snprintf(path, sizeof(path), "%s/frontend.bin", roots[quality]);
        assert(!frontend_load(&frontend[quality], path));
        snprintf(path, sizeof(path), "%s/message.bin", roots[quality]);
        assert(!message_assets_load(&message[quality], path));
        snprintf(path, sizeof(path), "%s/helpinfo.bin", roots[quality]);
        assert(!help_assets_load(&help[quality], path));
        snprintf(path, sizeof(path), "%s/menu.bin", roots[quality]);
        assert(!menu_art_load(&menu[quality], path));
    }
    for (int texture = 0; texture < FRONTEND_TEXTURE_COUNT; texture++) {
        assert(frontend_width(&frontend[0], texture) == frontend_width(&frontend[1], texture));
        assert(frontend_height(&frontend[0], texture) == frontend_height(&frontend[1], texture));
    }
    assert(message[0].font_count == message[1].font_count && menu[0].font_count == menu[1].font_count);
    for (unsigned index = 0; index < message[0].font_count; index++)
        same_font(&message[0].fonts[index], &message[1].fonts[index]);
    for (unsigned index = 0; index < menu[0].font_count; index++)
        same_font(&menu[0].fonts[index], &menu[1].fonts[index]);
    same_font(&help[0].font, &help[1].font);
    for (int quality = 0; quality < 2; quality++) {
        frontend_free(&frontend[quality]);
        message_assets_free(&message[quality]);
        help_assets_free(&help[quality]);
        menu_art_free(&menu[quality]);
    }
    const char *movies[] = {"title.bin", "start-effect.bin", "stage-select.bin", "ex-mode.bin"};
    for (unsigned index = 0; index < sizeof(movies) / sizeof(*movies); index++) {
        StartEffect art[2];
        for (int quality = 0; quality < 2; quality++) {
            snprintf(path, sizeof(path), "%s/%s", roots[quality], movies[index]);
            assert(!start_effect_load(&art[quality], path));
        }
        assert(art[0].frame_count == art[1].frame_count && art[0].quad_count == art[1].quad_count &&
               art[0].fps == art[1].fps);
        assert(!memcmp(art[0].frames, art[1].frames, art[0].frame_count * sizeof(StartFrame)));
        assert(!memcmp(art[0].quads, art[1].quads, art[0].quad_count * sizeof(StartQuad)));
        start_effect_free(&art[0]);
        start_effect_free(&art[1]);
    }
}

static void exported_unicode(const char *root) {
    const char *codes[] = {"ru", "ja", "ko", "zh-Hans", "zh-Hant"};
    for (unsigned index = 0; index < sizeof(codes) / sizeof(*codes); index++) {
        char path[2048];
        snprintf(path, sizeof(path), "%s/languages/%s/font.bin", root, codes[index]);
        assert(!language_font_load(path));
        assert(g_language_font.texel_scale == .5f && g_language_font.glyph_count > 100);
        const LanguageGlyph *glyph = NULL;
        for (unsigned slot = 0; slot < g_language_font.glyph_count; slot++)
            if (g_language_font.glyphs[slot].code >= (index ? 0x3000u : 0x400u) &&
                g_language_font.glyphs[slot].advance > 0) {
                glyph = &g_language_font.glyphs[slot];
                break;
            }
        assert(glyph && glyph->code < 0x10000);
        const unsigned code = glyph->code;
        char text[4] = {0};
        if (code < 0x800) {
            text[0] = (char)(0xc0 | (code >> 6));
            text[1] = (char)(0x80 | (code & 63));
        } else {
            text[0] = (char)(0xe0 | (code >> 12));
            text[1] = (char)(0x80 | ((code >> 6) & 63));
            text[2] = (char)(0x80 | (code & 63));
        }
        const MessageFont font = {.pitch = 12};
        const MessageField field = {.x = 10, .y = 20, .width = 1000};
        MessageQuad quad;
        assert(msg_unicode_quads(&font, &field, text, &quad, 0, 1) == 1);
        const float width = glyph->width * .5f * font.pitch / g_language_font.pitch;
        const float height = glyph->height * .5f * font.pitch / g_language_font.pitch;
        assert(fabsf(quad.corners[1][0] - quad.corners[0][0] - width) < .001f);
        assert(fabsf(quad.corners[3][1] - quad.corners[0][1] - height) < .001f);
        for (int uv = 0; uv < 4; uv++) assert(quad.uv[uv] >= 0 && quad.uv[uv] <= 1);
        printf("%s: loaded HQ Unicode v2, %u glyphs\n", codes[index], g_language_font.glyph_count);
        language_font_free();
    }
}

int main(int argc, char **argv) {
    MessageGlyph glyphs[2][2] = {
        {{0, 0, 4, 12, 4}, {8, 0, 8, 12, 10}},
        {{0, 0, 8, 24, 4}, {16, 0, 16, 24, 10}}
    };
    MessageQuad dialogue[2][4], menu[2][4], help[2], credits[2][4], unicode[2][4];
    const float rgb[3] = {1, 1, 1};
    for (int quality = 0; quality < 2; quality++) {
        const int raster = quality + 1;
        const MessageFont font = {.pitch = 12, .cell = 12, .first = 32, .count = 2,
                                  .glyphs = glyphs[quality]};
        MessageAssets message = {0};
        message.font_count = message.texture_count = 1;
        message.fonts[0] = font;
        message.textures[0].width = message.textures[0].height = 32 * raster;
        const MessageField field = {.x = 10, .y = 20, .width = 100};
        assert(msg_text_quads(&message, &field, "! !", dialogue[quality], 0, 4) == 2);
        assert(msg_text_width(&font, "! !", 3) == 24);
        MenuArt art = {.textures = message.textures};
        MenuOut out = {.quads = menu[quality], .max = 4};
        int lit = 0;
        assert(menu_line(&art, &out, &font, "! !", 3, 10, 20, rgb, 1, &lit, 1) == 24);
        assert(out.count == 2);
        HelpAssets info = {0};
        info.font = font;
        info.textures[0] = message.textures[0];
        float advance = 0;
        assert(help_glyph_quad(&info, '!', 10, 20, rgb, &advance, &help[quality]));
        assert(advance == 10);
        PictureStory story = {0};
        const CreditRow row = {.x = 10, .y = -524, .width = 100, .count = 2,
                               .font = CREDIT_ALIGN_LEFT << 8};
        const uint32_t units[2] = {1, 1};
        story.credit_rows = &row;
        story.credit_units = units;
        story.credit_row_count = 1;
        story.credit_fonts[0] = font;
        story.art.textures[0] = message.textures[0];
        unsigned row_index = 0, letter = 0;
        assert(picture_credit_quads(&story, credits[quality], 4, &row_index, &letter) == 2);
        const LanguageGlyph glyph = {.code = '!', .x = 8 * raster, .width = 8 * raster,
                                     .height = 12 * raster, .advance = 10};
        g_language_font = (LanguageFont){.pitch = 12, .texel_scale = 1.0f / raster,
                                         .texture_count = 1, .glyph_count = 1, .glyphs = &glyph};
        g_language_font.textures[0] = (LanguageTexture){32 * raster, 32 * raster, NULL};
        assert(msg_unicode_quads(&font, &field, "!!", unicode[quality], 0, 4) == 2);
    }
    for (int index = 0; index < 2; index++) {
        same_quad(&dialogue[0][index], &dialogue[1][index]);
        same_quad(&menu[0][index], &menu[1][index]);
        same_quad(&credits[0][index], &credits[1][index]);
        same_quad(&unicode[0][index], &unicode[1][index]);
    }
    same_quad(&help[0], &help[1]);
    memset(&g_language_font, 0, sizeof(g_language_font));
    if (argc == 3) exported_assets(argv[1], argv[2]);
    else if (argc == 2) exported_unicode(argv[1]);
    else assert(argc == 1);
    return 0;
}
