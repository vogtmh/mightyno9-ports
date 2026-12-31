#include <assert.h>
#include <stdio.h>

#include "frontend.h"
#include "opening.h"
#include "start_effect.h"

static void text_layout_test(void) {
    const MessageGlyph glyph = {.w = 8, .h = 12, .advance = 10};
    MessageAssets message = {0};
    message.texture_count = message.font_count = 1;
    message.textures[0].width = message.textures[0].height = 32;
    message.fonts[0] = (MessageFont){.size = 24, .pitch = 12, .cell = 12, .first = 'A', .count = 1, .glyphs = &glyph};
    const float tint[4] = {0.2f, 0.4f, 0.8f, 0.5f};
    MessageQuad quads[8];
    assert(frontend_text_quads(&message, "AAAA", 100, 50, 20, 12, 1, 1, tint, quads, 8) == 4);
    assert(fabsf(quads[0].corners[0][0] - 90) < 0.001f);
    assert(fabsf(quads[3].corners[1][0] - 110) < 0.001f);
    assert(quads[0].corners[0][1] >= 44 && quads[0].corners[2][1] <= 56);
    assert(fabsf(quads[0].mul[3] - 0.5f) < 0.001f);
    assert(frontend_text_quads(&message, "AAAA", 100, 50, 20, 12, 0.75f, 0.75f, tint, quads, 8) == 4);
    assert(fabsf(quads[0].corners[0][0] - 92.5f) < 0.001f);
    assert(frontend_text_quads(NULL, "A", 0, 0, 20, 12, 1, 1, tint, quads, 8) == 0);
    uint8_t pixels[32 * 32 * 4] = {0};
    for (int row = 3; row < 9; row++) for (int column = 2; column < 6; column++)
        pixels[(row * 32 + column) * 4 + 3] = 255;
    message.textures[0].format = TEX_RGBA8;
    message.textures[0].data = pixels;
    assert(frontend_text_quads(&message, "A", 100, 50, 100, 12, 1, 1, tint, quads, 8) == 1);
    assert(fabsf(quads[0].corners[0][0] - 96) < .001f);
    assert(fabsf(quads[0].corners[1][0] - 104) < .001f);
    assert(fabsf(quads[0].corners[0][1] - 44) < .001f);
    assert(fabsf(quads[0].corners[2][1] - 56) < .001f);
    assert(fabsf(quads[0].uv[0] - 2.0f / 32) < .001f);
    assert(fabsf(quads[0].uv[3] - 9.0f / 32) < .001f);
    const FrontendAssets frontend = {.label_text = {
        [FRONTEND_LABEL_CONFIRM - FRONTEND_LABEL_MAIN] = "AAAA",
        [FRONTEND_GUIDE_MAIN - FRONTEND_LABEL_MAIN] = "AA"}};
    assert(frontend_footer_quads(&frontend, &message, FRONTEND_LABEL_CONFIRM, FRONTEND_GUIDE_MAIN, quads, 8) == 6);
    assert(fabsf(quads[0].corners[0][0] - 92) < .001f);
    assert(fabsf(quads[4].corners[0][0] - quads[3].corners[1][0] - 18) < .001f);
}

int main(int argc, char **argv) {
    assert(argc == 3 || argc == 4);
    text_layout_test();
    FrontendAssets frontend;
    assert(frontend_load(&frontend, argv[1]) == 0);
    assert(frontend_width(&frontend, FRONTEND_BUTTON) == 264);
    assert(frontend_height(&frontend, FRONTEND_BUTTON) == 26);
    const unsigned raster = frontend.textures[FRONTEND_BUTTON].width / 264;
    assert(raster == 1 || raster == 2);
    assert(frontend.textures[FRONTEND_BUTTON].height == 26 * raster);
    assert(frontend.textures[FRONTEND_LOADING_ICON].width == 128);
    assert(frontend.textures[FRONTEND_LOADING_ARC].width == 64);
    /* Button labels at Title.swf's 28 px text: about a 10 px capital height on the 960-wide view. */
    assert(frontend_height(&frontend, FRONTEND_LABEL_MAIN) >= 9 && frontend_height(&frontend, FRONTEND_LABEL_MAIN) <= 12);
    assert(frontend_width(&frontend, FRONTEND_LABEL_OPTIONS) < frontend_width(&frontend, FRONTEND_BUTTON) - 40);
    assert(frontend_width(&frontend, FRONTEND_LABEL_STAGE_SELECT) > 50);
    assert(frontend.textures[FRONTEND_LABEL_MAIN].height == frontend_height(&frontend, FRONTEND_LABEL_MAIN) * raster);
    assert(TITLE_ITEMS == 5 && TITLE_OPTIONS == 2);
    if (frontend.label_text[0]) {
        assert(strcmp(frontend.label_text[FRONTEND_LABEL_MAIN - FRONTEND_LABEL_MAIN], "NEW GAME") == 0);
        assert(strcmp(frontend.label_text[FRONTEND_GUIDE_LOAD - FRONTEND_LABEL_MAIN], "Continue from a save file.") == 0);
    }
    if (argc == 4) {
        MessageAssets message;
        assert(message_assets_load(&message, argv[3]) == 0);
        language_init(argv[1]);
        const unsigned available = g_language.available;
        const float tint[4] = {1, 1, 1, 0.5f};
        MessageQuad quads[MSG_MAX_QUADS], kept_quads[MSG_MAX_QUADS];
        /* Vita and Android free the blob after boot and draw the title and opening from this copy. */
        static FrontendAssets kept;
        static FrontendTextStorage kept_text;
        FrontendAssets source;
        assert(frontend_load(&source, argv[1]) == 0);
        frontend_keep_metadata(&kept, &kept_text, &source);
        frontend_free(&source);
        for (int texture = 0; texture < FRONTEND_TEXTURE_COUNT; texture++) {
            assert(kept.textures[texture].width == frontend.textures[texture].width && !kept.textures[texture].data);
            assert(kept.textures[texture].height == frontend.textures[texture].height);
            assert(frontend_width(&kept, texture) == frontend_width(&frontend, texture));
            assert(frontend_height(&kept, texture) == frontend_height(&frontend, texture));
        }
        for (int language = 0; language < LANGUAGE_COUNT; language++) {
            if (!(available & (1u << language))) continue;
            assert(language_select(language) == language);
            for (int caption = 0; caption < OPENING_MESSAGES; caption++) {
                const int texture = FRONTEND_STORY_TEXT_0 + caption;
                assert(frontend_width(&kept, texture) > 0 && frontend_height(&kept, texture) > 0);
                assert(frontend_caption_quads(&kept, NULL, caption, OPENING_TEXT_Y, 0.5f, kept_quads, MSG_MAX_QUADS) == 0);
                if (!frontend.story_text[caption]) {
                    assert(!kept.story_text[caption]);
                    continue;
                }
                assert(kept.story_text[caption] && !strcmp(kept.story_text[caption], frontend.story_text[caption]));
                const int count = frontend_caption_quads(&frontend, &message, caption, OPENING_TEXT_Y, 0.5f,
                                                         quads, MSG_MAX_QUADS);
                assert(frontend_caption_quads(&kept, &message, caption, OPENING_TEXT_Y, 0.5f,
                                              kept_quads, MSG_MAX_QUADS) == count);
                assert(!count || !memcmp(quads, kept_quads, sizeof(*quads) * count));
            }
            for (int label = FRONTEND_LABEL_MAIN; label <= FRONTEND_GUIDE_EXIT; label++) {
                const float cap = frontend_label_cap(label), width = label <= FRONTEND_LABEL_EXIT ? 224 : 820;
                const int count = frontend_label_quads(&frontend, &message, label, 480, 329, width, cap,
                                                        1, 1, tint, quads, MSG_MAX_QUADS);
                assert(frontend_label_quads(&kept, &message, label, 480, 329, width, cap, 1, 1, tint, kept_quads,
                                            MSG_MAX_QUADS) == count);
                assert(!count || !memcmp(quads, kept_quads, sizeof(*quads) * count));
                if (language == 0) {
                    assert(count == 0);
                    assert(frontend_footer_quads(&kept, &message, FRONTEND_LABEL_CONFIRM,
                                                FRONTEND_GUIDE_MAIN, quads, MSG_MAX_QUADS) == 0);
                    assert(frontend_footer_quads(&frontend, &message, FRONTEND_LABEL_CONFIRM,
                                                FRONTEND_GUIDE_MAIN, quads, MSG_MAX_QUADS) == 0);
                    continue;
                }
                assert(count > 0);
                if (language >= LANGUAGE_LATIN_COUNT && label == FRONTEND_GUIDE_MAIN)
                    assert(quads[0].texture >= LANGUAGE_TEXTURE_BASE);
                /* Same font size as the English artwork: the tallest glyph reaches about the capital height. */
                float tallest = 0;
                for (int quad = 0; quad < count; quad++) {
                    assert(fabsf(quads[quad].mul[3] - 0.5f) < 0.001f);
                    tallest = fmaxf(tallest, quads[quad].corners[2][1] - quads[quad].corners[0][1]);
                    for (int vertex = 0; vertex < 4; vertex++) {
                        assert(fabsf(quads[quad].corners[vertex][0] - 480) <= width * .5f + .01f);
                        assert(quads[quad].corners[vertex][1] >= 329 - cap && quads[quad].corners[vertex][1] <= 329 + cap);
                    }
                }
                if (tallest < cap * 0.85f || tallest > cap * 2)
                    fprintf(stderr, "language %d label %d: tallest glyph %.1f for capital height %.0f\n", language, label,
                            tallest, cap);
                assert(tallest >= cap * 0.85f && tallest <= cap * 2);
            }
            MessageAssets unavailable = {0};
            FrontendAssets legacy = frontend;
            memset(legacy.label_text, 0, sizeof(legacy.label_text));
            assert(frontend_label_quads(&frontend, &unavailable, FRONTEND_LABEL_MAIN, 480, 329, 224, 12,
                                       1, 1, tint, quads, MSG_MAX_QUADS) == 0);
            assert(frontend_label_quads(&legacy, &message, FRONTEND_LABEL_MAIN, 480, 329, 224, 12,
                                       1, 1, tint, quads, MSG_MAX_QUADS) == 0);
        }
        language_clear();
        language_font_free();
        message_assets_free(&message);
    }
    assert(FRONTEND_BUTTON_Y(TITLE_ITEMS - 1) + 13 < 477);
    for (int i = FRONTEND_GUIDE_MAIN; i <= FRONTEND_GUIDE_EXIT; i++) assert(frontend.textures[i].width > 0);
    assert(frontend_width(&frontend, FRONTEND_STORY_PICTURE_0) == 960 && frontend_height(&frontend, FRONTEND_STORY_PICTURE_1) == 400);
    assert(frontend.textures[FRONTEND_STORY_PICTURE_0].width == 960 * raster);
    /* Messages 2-4 wrap onto two lines. */
    assert(frontend.textures[FRONTEND_STORY_TEXT_0 + 1].height > frontend.textures[FRONTEND_STORY_TEXT_0].height * 3 / 2);
    frontend_free(&frontend);

    StartEffect title;
    assert(start_effect_load(&title, argv[2]) == 0);
    assert(title.frame_count == 160 && title.fps == 60.0f);
    for (uint32_t i = 0; i < title.frame_count; i++) assert(title.frames[i].count > 0);
    /* Full silhouettes exactly for the textures a quad adds colour through; alpha copied into every channel. */
    int adds[START_MAX_TEXTURES] = {0};
    for (uint32_t i = 0; i < title.quad_count; i++) {
        const StartQuad *q = &title.quads[i];
        if (q->add[0] + q->add[1] + q->add[2] > 0.0f) adds[q->texture] = 1;
    }
    for (uint32_t i = 0; i < title.texture_count; i++) {
        const LevelTexture *t = &title.textures[i], *s = &title.silhouettes[i];
        if (!adds[i]) {
            assert(s->width == 8 && s->height == 4 && s->size == 8 * 4 * 4);
            continue;
        }
        assert(s->width == t->width && s->height == t->height && s->size == t->size);
        const uint8_t *src = t->data, *sil = s->data;
        for (uint32_t k = 0; k < t->size; k += 4) assert(sil[k] == src[k + 3] && sil[k + 3] == src[k + 3]);
    }
    start_effect_free(&title);
    for (int cycle = 0; cycle < 3; cycle++) {
        frontend_free(&frontend);
        start_effect_free(&title);
        assert(!frontend.blob && !title.frames && !title.texture_count);
        assert(frontend_load(&frontend, argv[1]) == 0);
        assert(start_effect_load(&title, argv[2]) == 0);
        assert(frontend_width(&frontend, FRONTEND_STORY_PICTURE_0) == 960 && title.frame_count == 160);
        frontend_free(&frontend);
        start_effect_free(&title);
    }

    /* Title.swf timelines. */
    assert(frontend_fade(0) == 1.0f && frontend_fade(14) == 0.0f && frontend_fade(9) > 0.4f && frontend_fade(9) < 0.6f);
    assert(frontend_button_in(0).alpha == 0.0f && frontend_button_in(0).scale_x == 0.75f);
    assert(frontend_button_in(9).alpha == 1.0f && frontend_button_in(20).scale_x == 1.0f);
    assert(frontend_shine_alpha(0) == 0.5f && frontend_shine_alpha(29) < 0.11f && frontend_shine_alpha(59) == 0.5f);
    assert(frontend_shine_alpha(60) == frontend_shine_alpha(0));
    assert(frontend_decide(0).alpha == 1.0f && frontend_decide(9).alpha == 0.0f && frontend_decide(9).scale_x == 1.5f);

    /* OpDemo story: messages at 1.5, 6.5, 15.5, 24.5, 32.5 s; negative picture at 31.5 s; white from 37 s. */
    const float starts[OPENING_MESSAGES + 1] = {1.5f, 6.5f, 15.5f, 24.5f, 32.5f, 31.5f};
    for (int k = 0; k <= OPENING_MESSAGES; k++) assert(fabsf(opening_message_start(k) - starts[k]) < 1e-4f);
    assert(fabsf(opening_white_start() - 37.0f) < 1e-4f);
    Opening o;
    opening_start(&o, 0);
    unsigned all = 0;
    float alpha;
    int ticks = 0;
    while (o.active && ticks < 60 * 60) {
        all |= opening_update(&o, 1.0f / 60.0f);
        ticks++;
        if (ticks == 60 * 10) assert(opening_text(&o, &alpha) == 1 && alpha == 1.0f && opening_picture(&o) == 0);
        if (ticks == 60 * 34) assert(opening_text(&o, &alpha) == 4 && opening_picture(&o) == 1);
    }
    assert(all == ((OPENING_EV_VOICE0 << OPENING_MESSAGES) - 1 | OPENING_EV_NEGATIVE | OPENING_EV_END));
    assert(ticks >= 60 * 41 && ticks <= 60 * 42 && opening_black(&o) == 1.0f && opening_music_gain(&o) == 0.0f);
    opening_start(&o, 0);
    opening_update(&o, 5.0f);
    opening_skip(&o);
    all = opening_update(&o, 1.0f);
    assert(o.active && !(all & (OPENING_EV_VOICE0 << 1)) && opening_music_gain(&o) < 0.6f);
    assert(opening_update(&o, 1.0f) & OPENING_EV_END);

    /* With the city: WhiteFadeOutEnd at 39.5 s starts it (1.6 s into its Matinee), the white clears 41.5..43 s,
       the Tutorial follows CameraFade at 39.5 + 18.5 - 1.6 s. */
    opening_start(&o, 1);
    all = 0;
    ticks = 0;
    while (o.active && ticks < 90 * 60) {
        all |= opening_update(&o, 1.0f / 60.0f);
        ticks++;
        if (ticks == 60 * 41) assert(opening_white(&o) == 1.0f && opening_city_time(&o) > 1.4f);
        if (ticks == 60 * 45) assert(opening_white(&o) == 0.0f && opening_black(&o) == 0.0f);
    }
    assert(all & OPENING_EV_CITY);
    assert(ticks >= 60 * 56.4f - 1 && ticks <= 60 * 56.4f + 1);

    /* City camera: still until PlWark, pans 2626 along Y with Beck, swings 52.6 degrees by 13 s. */
    OpeningCity c;
    Camera cam;
    opening_city_start(&c, 0.4375f);
    opening_city_camera(&c, &cam);
    assert(cam.pos[1] == -5296.0f && cam.yaw == 0.0f);
    unsigned city = 0;
    for (int i = 0; i < 60 * 17; i++) city |= opening_city_update(&c, 1.0f / 60.0f);
    opening_city_camera(&c, &cam);
    assert(fabsf(cam.yaw * 180.0f / 3.14159265f - 52.62f) < 0.01f && fabsf(cam.pos[0] - (-394.075f)) < 0.01f);
    assert(city == (CITY_EV_JUMP | CITY_EV_WARP | CITY_EV_FADE) && c.hidden);
    puts("frontend_test: ok");
    return 0;
}
