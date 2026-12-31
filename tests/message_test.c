/* The dialogue window (src/message_window.h): MN9UICokMessage page flow and the CokMessage timeline.
   Optional argument: message.bin, to check the exported window layout, portraits and font. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "message_window.h"

static int near(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static const MessagePage pages[] = {
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck", "Professor!", NULL},
    {MSG_CHARA_BOSS, 6, MSG_WINDOW_CONNECTION, "Avi", "Hel-looo? Is this thing on?", NULL},
    {MSG_CHARA_BOSS, 6, MSG_WINDOW_CONNECTION, "Avi", "*Ahem* And now, let's go live to our eye in the sky,\nAvi!", NULL},
    {MSG_CHARA_NPC, 5, MSG_WINDOW_CONNECTION, "Mr. Graham", "My fellow Americans", NULL},
};

/* Runs until EndMessage; records when each page's text appeared and ended. */
static float run(MessagePlayer *m, int first, int count, float shown[4], float ended[4], int *frames_seen) {
    const float dt = 1.0f / 60.0f;
    float t = 0.0f;
    message_open(m, NULL, pages, first, count);
    for (int k = 0; k < 4; k++) shown[k] = ended[k] = -1.0f;
    for (int frame = 0; frame < 60 * 30; frame++) {
        message_update(m, NULL, dt);
        t += dt;
        if (m->state == MSG_SHOWING && shown[m->page] < 0.0f) shown[m->page] = t;
        if (m->end_page >= 0) ended[m->end_page] = t;
        if (frames_seen && message_frame(m) >= 0) frames_seen[message_frame(m)]++;
        if (m->ended) return t;
    }
    return -1.0f;
}

static void check_timeline(void) {
    const float tick = 1.0f / 60.0f;
    MessagePlayer m;
    float shown[4], ended[4];
    int frames[64] = {0};
    message_init(&m, NULL);
    assert(!message_active(&m) && message_frame(&m) < 0);

    /* Caption: text (and the voice) at 'message' (frame 31), EndPage when the voice ends, EndWait 15 frames later. */
    float end = run(&m, 0, 1, shown, ended, frames);
    assert(near(shown[0], 31 * tick, 0.5f * tick));
    assert(near(ended[0], shown[0] + MSG_NO_VOICE_TIME, 1.5f * tick));
    assert(near(end, ended[0] + 15 * tick, 1.5f * tick));
    assert(!message_active(&m) && m.page < 0);
    /* Every frame of 'open', the held 'message' frame, 'close' .. EndWait; never 'wait'. */
    for (int f = 1; f <= 47; f++) assert(f == 32 ? !frames[f] : frames[f] > 0);

    /* Same CharaNo, name and window: ENCTYPE_MESSAGE_ONLY, the next text replaces the old one at once. */
    end = run(&m, 1, 2, shown, ended, NULL);
    assert(near(shown[1], 16 * tick, 0.5f * tick));
    assert(near(shown[2], ended[1], 1.5f * tick));
    assert(near(end, ended[2] + 10 * tick, 1.5f * tick));

    /* Another CharaNo: ENCTYPE_REOPEN_WINDOW, close (10 frames), loop to 'open' (1), open again (16). */
    end = run(&m, 2, 2, shown, ended, NULL);
    assert(near(shown[3], ended[2] + (10 + 1 + 16) * tick, 1.5f * tick));
    assert(end > shown[3]);

    /* Window type change reopens too (caption -> portrait window). */
    end = run(&m, 0, 2, shown, ended, NULL);
    assert(near(shown[1], ended[0] + (15 + 1 + 16) * tick, 1.5f * tick));

    /* Skip closes at once. */
    message_open(&m, NULL, pages, 1, 3);
    message_update(&m, NULL, tick);
    message_stop(&m);
    assert(!message_active(&m) && message_frame(&m) < 0);
}

static void check_assets(const char *path) {
    static MessageAssets a;
    assert(message_assets_load(&a, path) == 0);
    assert(a.face_count >= 20 && a.font_count == 2);
    assert(near(a.fonts[0].size, 24.0f, 0.01f) && near(a.fonts[1].size, 26.0f, 0.01f));
    /* Rodin at 26 stage px on the half-size view: 16 px lines. */
    assert(near(a.fonts[1].pitch, 16.0f, 0.1f) && a.fonts[1].cell == 16);
    for (int w = 0; w < 2; w++) assert(a.windows[w].part_count >= 1 && a.windows[w].text.font == 1);
    assert(a.windows[1].part_count == 5 && a.windows[1].name.align == 2 && a.windows[1].text.align == 0);
    /* Message text at stage (594, 904) inside windowAll, (478, 886) inside caption. */
    assert(near(a.windows[1].text.x, 297.0f, 0.01f) && near(a.windows[1].text.y, 454.0f, 0.01f));
    assert(near(a.windows[0].text.x, 239.0f, 0.01f) && near(a.windows[0].text.y, 445.0f, 0.01f));

    MessagePlayer m;
    MessageQuad q[MSG_MAX_QUADS];
    message_init(&m, NULL);
    message_open(&m, NULL, pages, 1, 1);
    assert(message_face_texture(&a, &pages[1]) >= 0 && message_face_texture(&a, &pages[3]) >= 0);
    assert(message_face_texture(&a, &pages[0]) >= 0);  /* Pl01 exists even though the caption shows none */
    /* Frame 0: the window is a white, transparent sliver; nothing is drawn until it becomes visible. */
    int n = message_quads(&a, &m, q, MSG_MAX_QUADS);
    assert(n == 0);
    for (int k = 0; k < 20; k++) message_update(&m, NULL, 1.0f / 60.0f);
    assert(m.state == MSG_SHOWING);
    n = message_quads(&a, &m, q, MSG_MAX_QUADS);
    int glyphs = 3;
    for (const char *c = pages[1].text; *c; c++) glyphs += *c != ' ';
    assert(n == 5 + glyphs);
    /* The box (1344x176 at stage (288, 828)) in view pixels, full colour. */
    assert(near(q[0].corners[0][0], 144.0f, 0.01f) && near(q[0].corners[0][1], 416.0f, 0.01f));
    assert(near(q[0].corners[2][0], 816.0f, 0.01f) && near(q[0].corners[2][1], 504.0f, 0.01f));
    assert(q[0].mul[3] == 1.0f && q[0].add[0] == 0.0f);
    for (int k = 5; k < n; k++) {
        assert(q[k].texture == a.fonts[0].texture);
        assert(q[k].corners[0][0] == floorf(q[k].corners[0][0]) && q[k].uv[2] <= 1.0f && q[k].uv[3] <= 1.0f);
    }
    /* "Avi" is centred on the name field; the message starts at the field's left edge. */
    const float name_mid = (q[5].corners[0][0] + q[7].corners[1][0]) * 0.5f;
    assert(near(name_mid, a.windows[1].name.x + a.windows[1].name.width * 0.5f, 2.0f));
    assert(near(q[8].corners[0][0], a.windows[1].text.x, 1.0f));
    /* The opening flash: frame 1 is scaled and whitened. */
    message_open(&m, NULL, pages, 1, 1);
    message_update(&m, NULL, 1.0f / 60.0f);
    n = message_quads(&a, &m, q, MSG_MAX_QUADS);
    assert(n > 0 && q[0].add[0] > 0.5f && q[0].mul[3] < 0.5f);
    printf("message.bin: %u textures, %u portraits, %u fonts\n", a.texture_count, a.face_count, a.font_count);
    message_assets_free(&a);
}

static void check_language_fallbacks(const uint8_t *catalog, size_t size) {
    char directory[] = "/tmp/mn9-language-fallback-XXXXXX";
    assert(mkdtemp(directory));
    char asset[512], path[512];
    snprintf(asset, sizeof(asset), "%s/message.bin", directory);
    language_init(asset);
    assert(g_language.available == 1 && language_select(7) == 0);
    assert(!strcmp(language_text("Missing key"), "Missing key"));
    const char *folders[] = {"languages", "languages/fr", "languages/ja"};
    for (unsigned folder = 0; folder < sizeof(folders) / sizeof(folders[0]); folder++) {
        snprintf(path, sizeof(path), "%s/%s", directory, folders[folder]);
        assert(mkdir(path, 0700) == 0);
    }
    const char *codes[] = {"fr", "ja"};
    for (unsigned code = 0; code < sizeof(codes) / sizeof(codes[0]); code++) {
        snprintf(path, sizeof(path), "%s/languages/%s/text.bin", directory, codes[code]);
        FILE *file = fopen(path, "wb");
        assert(file && fwrite(catalog, 1, size, file) == size);
        assert(fclose(file) == 0);
    }
    language_init(asset);
    assert(g_language.available == 3 && language_select(7) == 0);
    assert(language_select(1) == 1 && !strcmp(language_text("Hello"), "Salut"));
    assert(!strcmp(language_text("Missing key"), "Missing key"));
    assert(language_select(LANGUAGE_COUNT) == 0);
    snprintf(path, sizeof(path), "%s/languages/ja/font.bin", directory);
    FILE *font = fopen(path, "wb");
    assert(font && fwrite("broken", 1, 6, font) == 6);
    assert(fclose(font) == 0);
    language_init(asset);
    assert(g_language.available == 3 && language_select(7) == 0);
    assert(unlink(path) == 0);
    for (unsigned code = 0; code < sizeof(codes) / sizeof(codes[0]); code++) {
        snprintf(path, sizeof(path), "%s/languages/%s/text.bin", directory, codes[code]);
        assert(unlink(path) == 0);
    }
    for (int folder = 2; folder >= 0; folder--) {
        snprintf(path, sizeof(path), "%s/%s", directory, folders[folder]);
        assert(rmdir(path) == 0);
    }
    assert(rmdir(directory) == 0);
    language_clear();
    language_font_free();
}

static void check_languages(void) {
    static const uint8_t catalog[] = {
        'M','N','L','C',1,0,0,0,1,0,0,0,
        5,0,0,0,'H','e','l','l','o',
        5,0,0,0,'S','a','l','u','t'};
    for (size_t length = 0; length < sizeof(catalog); length++) assert(language_catalog(catalog, length) != 0);
    assert(language_catalog(catalog, sizeof(catalog)) == 0);
    size_t length = 0;
    const char *translated = language_lookup("Hello", 5, &length);
    assert(translated && length == 5 && !strcmp(translated, "Salut"));
    assert(!language_lookup("Hell", 4, NULL) && !language_lookup("Hello!", 6, NULL));
    char encoded[16];
    assert(language_latin((const uint8_t *)"caf\xc3\xa9", 5, encoded) == 4 && !strcmp(encoded, "caf\xe9"));
    assert(language_latin((const uint8_t *)"\xe2\x80\x99", 3, encoded) == 1 && (unsigned char)encoded[0] == 0x92);
    assert(language_latin((const uint8_t *)"\xe6\x97\xa5", 3, encoded) < 0);
    assert(language_latin((const uint8_t *)"\xc0\xaf", 2, encoded) < 0);
    assert(language_latin((const uint8_t *)"\xc3", 1, encoded) < 0);
    language_clear();
    check_language_fallbacks(catalog, sizeof(catalog));
    AudioWave localized = {.duration = 5}, english = {.duration = 2, .localized = {&localized, NULL}};
    AudioVariant variant = {.layer_count = 1, .layers = {{.wave = 0, .pitch_min = 1}}};
    AudioCue cue = {.variant_count = 1, .variants = &variant};
    AudioBank bank = {.wave_count = 1, .cue_count = 1, .waves = &english, .cues = &cue};
    audio_language_set(1);
    assert(message_cue_duration(&bank, 0) == 5);
    audio_language_set(2);
    assert(message_cue_duration(&bank, 0) == 2);
    audio_language_set(0);
    assert(message_cue_duration(&bank, 0) == 2);
    assert(audio_language_mask(&bank) == 3);
}

int main(int argc, char **argv) {
    check_languages();
    check_timeline();
    if (argc > 1) check_assets(argv[1]);
    if (argc > 2) {
        language_init(argv[2]);
        assert(language_select(1) == 1 && g_language.count > 0);
        const char *translated = language_lookup("*Tch* Lost him again...\nI'm moving to get a better angle. Shade out.",
            strlen("*Tch* Lost him again...\nI'm moving to get a better angle. Shade out."), NULL);
        assert(translated && strstr(translated, "Shade"));
        MessageAssets assets;
        assert(message_assets_load(&assets, argv[1]) == 0);
        language_init(argv[2]);
        const unsigned available = g_language.available;
        MessageQuad quads[MSG_MAX_QUADS];
        const MessageField field = {.x = 12, .y = 24, .width = 400, .font = 0};
        for (int index = 1; index < LANGUAGE_COUNT; index++) {
            if (!(available & (1u << index))) continue;
            assert(language_select(index) == index);
            if (index >= LANGUAGE_LATIN_COUNT) assert(g_language_font.glyph_count);
            for (uint32_t entry = 0; entry < g_language.count; entry++) {
                const char *cursor = g_language.entries[entry].text;
                const char *end = cursor + g_language.entries[entry].length;
                while (index >= LANGUAGE_LATIN_COUNT && cursor < end) {
                    const uint32_t code = language_next(&cursor, end);
                    assert(code && (code < 32 || language_glyph(code)));
                }
                const int count = msg_text_quads(&assets, &field, g_language.entries[entry].key, quads, 0, MSG_MAX_QUADS);
                for (int quad = 0; quad < count; quad++) {
                    if (index >= LANGUAGE_LATIN_COUNT) {
                        assert(quads[quad].texture >= LANGUAGE_TEXTURE_BASE);
                        assert((unsigned)(quads[quad].texture - LANGUAGE_TEXTURE_BASE) < g_language_font.texture_count);
                    } else assert(quads[quad].texture >= 0 && (unsigned)quads[quad].texture < assets.texture_count);
                    assert(quads[quad].uv[0] >= 0 && quads[quad].uv[1] >= 0 && quads[quad].uv[2] <= 1 && quads[quad].uv[3] <= 1);
                    assert(quads[quad].corners[0][0] >= field.x - 1 && quads[quad].corners[1][0] <= field.x + field.width + 2);
                }
            }
            printf("%s: %u translated entries, %u glyphs, %u atlas pages\n", language_codes[index], g_language.count,
                   g_language_font.glyph_count, g_language_font.texture_count);
        }
        message_assets_free(&assets);
        language_clear();
        language_font_free();
    }
    puts("message_window: ok");
    return 0;
}
