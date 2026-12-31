#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include "post_tutorial.h"
#include "perf_hub.h"

static void character_art_test(PostTutorial *post);
static void ex_screen_test(PostTutorial *post);

static int card_point_opaque(const MessageQuad *quads, int n, const float opaque[4], float x, float y) {
    static const int triangles[2][3] = {{0, 1, 2}, {0, 2, 3}};
    for (int i = 0; i < n; i++) {
        const MessageQuad *q = &quads[i];
        const float uv[4][2] = {{q->uv[0], q->uv[1]}, {q->uv[2], q->uv[1]},
                                {q->uv[2], q->uv[3]}, {q->uv[0], q->uv[3]}};
        for (int t = 0; t < 2; t++) {
            const int a = triangles[t][0], b = triangles[t][1], c = triangles[t][2];
            const float *p = q->corners[a], *r = q->corners[b], *s = q->corners[c];
            const float det = (r[0] - p[0]) * (s[1] - p[1]) - (s[0] - p[0]) * (r[1] - p[1]);
            const float v = ((x - p[0]) * (s[1] - p[1]) - (s[0] - p[0]) * (y - p[1])) / det;
            const float w = ((r[0] - p[0]) * (y - p[1]) - (x - p[0]) * (r[1] - p[1])) / det;
            if (v < -.00001f || w < -.00001f || v + w > 1.00001f) continue;
            const float u = uv[a][0] + v * (uv[b][0] - uv[a][0]) + w * (uv[c][0] - uv[a][0]);
            const float tex_v = uv[a][1] + v * (uv[b][1] - uv[a][1]) + w * (uv[c][1] - uv[a][1]);
            if (u >= opaque[0] && u <= opaque[2] && tex_v >= opaque[1] && tex_v <= opaque[3]) return 1;
        }
    }
    return 0;
}

static void card_occluder_test(void) {
    PostTutorial post = {.hub = POST_STAGES, .ray_card_texture = -1};
    float opaque[START_MAX_TEXTURES][4] = {{.08f, .12f, .92f, .88f}};
    unsigned char valid[START_MAX_TEXTURES] = {1};
    MessageQuad quads[POST_CARD_STRIPS];
    int rect[4];
    /* Check real triangle-interpolated UVs throughout the skipped area, including screen-clipped cards. */
    for (int angle = -15; angle <= 15; angle++)
        for (int position = 100; position <= 860; position += 380) {
            quads[0] = (MessageQuad){.texture = 0, .mul = {1, 1, 1, 1}, .uv = {0, 0, 1, 1},
                .corners = {{-192, -140}, {192, -140}, {192, 140}, {-192, 140}}};
            MenuOut out = {quads, 1, POST_CARD_STRIPS, NULL};
            const PostCard card = {position, cosf(angle * .05f), sinf(angle * .05f)};
            post_card_project(&card, &out, 0, POST_CARD_STRIPS);
            assert(post_card_occluder(&post, quads, out.count, opaque, valid, rect));
            assert((rect[2] - rect[0]) * (rect[3] - rect[1]) > 20000);
            assert(rect[0] >= 0 && rect[1] >= 0 && rect[2] <= 960 && rect[3] <= 544);
            for (int y = rect[1]; y <= rect[3]; y += 3)
                for (int x = rect[0]; x <= rect[2]; x += 3)
                    assert(card_point_opaque(quads, out.count, opaque[0], x, y));
            for (int corner = 0; corner < 4; corner++)
                assert(card_point_opaque(quads, out.count, opaque[0],
                                         rect[corner & 1 ? 2 : 0], rect[corner & 2 ? 3 : 1]));
        }
    MessageQuad saved = quads[3];
    quads[3].mul[3] = .9f;
    assert(!post_card_occluder(&post, quads, POST_CARD_STRIPS, opaque, valid, rect));
    quads[3] = saved;
    quads[3].corners[0][0] += 1;
    assert(!post_card_occluder(&post, quads, POST_CARD_STRIPS, opaque, valid, rect));
    quads[3] = saved;
    memmove(quads + 3, quads + 4, (POST_CARD_STRIPS - 4) * sizeof(*quads));
    assert(!post_card_occluder(&post, quads, POST_CARD_STRIPS - 1, opaque, valid, rect));
    valid[0] = 0;
    assert(!post_card_occluder(&post, quads, POST_CARD_STRIPS - 1, opaque, valid, rect));
    valid[0] = 1;
    post.hub = POST_OPTIONS;
    assert(!post_card_occluder(&post, quads, POST_CARD_STRIPS - 1, opaque, valid, rect));
    post.hub = POST_STAGES;
    assert(!post_card_occluder(&post, quads, 0, opaque, valid, rect));
}

static void ex_button_label_test(const char *asset) {
    MessageGlyph glyphs[95];
    for (int glyph = 0; glyph < 95; glyph++) glyphs[glyph] = (MessageGlyph){.w = 8, .h = 12, .advance = 10};
    MenuArt art = {0};
    art.fonts[0] = (MessageFont){.pitch = 12, .first = 32, .count = 95, .glyphs = glyphs};
    LevelTexture texture = {.width = 32, .height = 32};
    art.textures = &texture;
    PostTutorial post = {0};
    post.hub = POST_EX;
    post.lab.hub_position = 1;
    post.art.frame_count = POST_TEXT_ART_COUNT;
    MessageQuad quads[64];
    MenuOut out = {quads, 0, 64, NULL};
    post_ex_button_label(&post, &art, &out);
    assert(out.count == 6);
    for (int quad = 0; quad < out.count; quad++) {
        assert(fabsf(quads[quad].mul[3] - .65f) < .001f);
        for (int vertex = 0; vertex < 4; vertex++) {
            assert(quads[quad].corners[vertex][0] >= POST_EX_BUTTON_X - 150.01f);
            assert(quads[quad].corners[vertex][0] <= POST_EX_BUTTON_X + 150.01f);
            assert(quads[quad].corners[vertex][1] >= POST_EX_BUTTON_Y - 7.51f);
            assert(quads[quad].corners[vertex][1] <= POST_EX_BUTTON_Y + 7.51f);
        }
    }
    out.count = 0;
    post.art.frame_count = POST_ART_COUNT;
    post_ex_button_label(&post, &art, &out);
    assert(out.count == 0);
    post.art.frame_count = POST_TEXT_ART_COUNT;
    language_init(asset);
    const unsigned available = g_language.available;
    for (int language = 0; language < LANGUAGE_COUNT; language++) {
        if (!(available & (1u << language))) continue;
        assert(language_select(language) == language);
        out.count = 0;
        post_ex_button_label(&post, &art, &out);
        assert(out.count > 0);
        if (language >= LANGUAGE_LATIN_COUNT) assert(quads[0].texture >= LANGUAGE_TEXTURE_BASE);
    }
    language_clear();
    language_font_free();
}

static void story_handoff_test(void) {
    PostTutorial post = {0};
    atomic_store(&post.active, 1);
    atomic_store(&post.cinematic, 1);
    post.lab.story_id = 11;
    post.save_pending = 1;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == POST_EV_STORY && post.next_story == 30);
    post.lab.story_id = 30;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == POST_EV_STORY && post.next_story == 8);
    post.lab.story_id = 8;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == POST_EV_STAGE_SELECT);
    post.lab.story_id = 24;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == POST_EV_STORY && post.next_story == 30);
    post.lab.story_id = 30;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == POST_EV_STORY && post.next_story == 25);
    post.lab.story_id = 25;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == POST_EV_STAGE_SELECT && post.save_pending);
    post.lab.story_id = 26;
    post.story_return_pending = 1;
    post.story_return_stage = STAGE_CITY;
    post.story_return_character = PLAYER_RAY;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == SELECT_EV_TUTORIAL);
    assert(!post.story_return_pending && post.character == PLAYER_RAY && post.select.stage == STAGE_CITY);
    post.lab.story_id = 9;
    post.story_return_pending = 1;
    post.story_return_stage = STAGE_COLOSSEUM;
    post.story_return_character = PLAYER_BECK;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == SELECT_EV_STAGE);
    assert(!post.story_return_pending && post.character == PLAYER_BECK && post.select.stage == STAGE_COLOSSEUM);
    uint8_t data = 0;
    post.lab.picture.data = &data;
    post.lab.picture.duration = 10;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == SELECT_EV_NONE);
    const float time = post.lab.picture.time;
    assert(time == .1f);
    assert(post_update(&post, 0, 0, 0, 1, .1f, 0) == SELECT_EV_NONE && post.lab.picture.time == time);
    assert(post_update(&post, 0, 0, 0, 1, .1f, 0) == SELECT_EV_NONE && post.lab.picture.time > time);
    post.lab.picture.skip = 1;
    post.lab.story_id = 20;
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == POST_EV_STAGE_SELECT);
    /* Credits: confirm skips one part at a time, cancel skips them all; from the title they end on the title. */
    const CreditRow row = {0, 480, 100, 0, 0, 0};
    const float ends[3] = {1000, 3000, 4000}, speeds[3] = {100, 200, 200};
    post.lab.picture = (PictureStory){.data = &data, .duration = 60, .credit_rows = &row, .credit_ends = ends,
                                      .credit_speeds = speeds, .credit_row_count = 1, .credit_block_count = 3};
    post.lab.story_id = 30;
    post.credits_return_story = 8;
    assert(post_update(&post, 0, 1, 0, 0, .01f, 0) == SELECT_EV_NONE && fabsf(post.lab.picture.time - 10.01f) < .001f);
    assert(post_update(&post, 0, 1, 0, 0, .01f, 0) == SELECT_EV_NONE && fabsf(post.lab.picture.time - 20.01f) < .001f);
    assert(post_update(&post, 0, 1, 0, 0, .01f, 0) == POST_EV_STORY && post.next_story == 8);
    post.lab.picture.time = 0;
    assert(post_update(&post, 0, 0, 1, 0, .01f, 0) == POST_EV_STORY && post.next_story == 8);
    post.lab.picture.time = 0;
    post.credits_return_story = 25;
    assert(post_update(&post, 0, 0, 1, 0, .01f, 0) == POST_EV_STORY && post.next_story == 25);
    post.lab.picture.time = 0;
    post.credits_title = 1;
    assert(post_update(&post, 0, 0, 1, 0, .01f, 0) == SELECT_EV_BACK);
    assert(!atomic_load(&post.active) && !post.credits_title);
}

/* The challenge info box: every challenge's text stays inside it and each column's lines apart from the next. */
static void ex_detail_layout_test(const ExDetail *detail, const MenuArt *art) {
    if (!detail || !detail->loaded) return;
    MessageQuad quads[512];
    assert(detail->count == 36);
    const float *box = detail->art.quads[detail->art.frames[EX_DETAIL_BOX].first].corners[0];
    const float x0 = box[0], y0 = box[1], x1 = box[4], y1 = box[5];
    for (int number = 1; number <= detail->count; number++) {
        ExDetailView view = {number, 1, 1234567, 83.456f, 1};
        for (int text = 0; text < 2; text++) {
            const int count = text ? ex_detail_text_quads(detail, art, &view, 1, quads, 512) :
                                     ex_detail_quads(detail, &view, 1, quads, 512);
            assert(count > 0 && count < 512);
            for (int quad = 0; quad < count; quad++)
                for (int corner = 0; corner < 4; corner++) {
                    const float *at = quads[quad].corners[corner];
                    assert(at[0] >= x0 - .5f && at[0] <= x1 + .5f && at[1] >= y0 - .5f && at[1] <= y1 + .5f);
                }
        }
    }
    /* Without a record the time shows hyphens; a locked challenge keeps its number, titles and empty time only. */
    ExDetailView view = {1, 1, 0, 0, 0};
    const int open = ex_detail_quads(detail, &view, 1, quads, 512);
    int hyphens = 0;
    for (int quad = 0; quad < open; quad++)
        hyphens += quads[quad].texture == detail->art.quads[detail->art.frames[EX_DETAIL_HYPHEN].first].texture;
    assert(hyphens == 7);  /* and one for "no usable form" */
    const int open_text = ex_detail_text_quads(detail, art, &view, 1, quads, 512);
    view.open = 0;
    assert(ex_detail_quads(detail, &view, 1, quads, 512) == open - 1);
    assert(ex_detail_text_quads(detail, art, &view, 1, quads, 512) < open_text);
    assert(ex_detail_quads(detail, &view, 0, quads, 512) == 0);
}

static void translated_views_test(const PostTutorial *source, const char *path) {
    char menu_path[512];
    const char *slash = strrchr(path, '/');
    snprintf(menu_path, sizeof(menu_path), "%.*smenu.bin", slash ? (int)(slash - path + 1) : 0, path);
    MenuArt art;
    assert(menu_art_load(&art, menu_path) == 0);
    PostTutorial *preview = malloc(sizeof(*preview));
    assert(preview);
    static MessageQuad quads[MENU_MAX_QUADS];
    language_init(path);
    const unsigned available = g_language.available;
    for (int language = 0; language < LANGUAGE_COUNT; language++) {
        if (!(available & (1u << language))) continue;
        assert(language_select(language) == language);
        *preview = *source;
        atomic_store(&preview->cinematic, 0);
        preview->ex.open = 0;
        const int hubs[] = {POST_MAP, POST_OPTIONS, POST_EX, POST_STAGES};
        for (unsigned hub = 0; hub < sizeof(hubs) / sizeof(hubs[0]); hub++) {
            preview->hub = hubs[hub];
            preview->lab.hub_position = preview->hub == POST_STAGES ? 0 : -1;
            preview->confirmation = 0;
            if (preview->hub != POST_STAGES) {
                MenuOut measure = {0};
                const float label_x = post_hub_guide(preview, &art, &measure);
                const float right = art.spots[MS_GUIDE_TEXT].x + post_files_guide(&art, &measure, label_x);
                assert(right <= 960 && post_files_hit(preview, &art, right - 3, 520));
                assert(!post_files_hit(preview, &art, right - 3, 440));
            } else {
                for (int x = 0; x <= 960; x += 16) assert(!post_files_hit(preview, &art, x, 520));
            }
            for (int confirmation = 0; confirmation <= 3; confirmation++) {
                preview->confirmation = confirmation;
                for (int choice = 0; choice < 2; choice++) {
                    preview->choice = choice;
                    const int count = post_guide_quads(preview, &art, quads, MENU_MAX_QUADS);
                    assert(count > 0 && count < MENU_MAX_QUADS);
                }
            }
        }
        preview->confirmation = 0;
        preview->hub = POST_STAGES;
        preview->lab.hub_position = 0;
        for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++) {
            preview->select.stage = stage;
            for (int mode = SELECT_BROWSE; mode <= SELECT_ACTION; mode++) {
                preview->select.mode = mode;
                const int count = post_guide_quads(preview, &art, quads, MENU_MAX_QUADS);
                assert(count > 0 && count < MENU_MAX_QUADS);
                for (int quad = 0; quad < count; quad++)
                    for (int vertex = 0; vertex < 4; vertex++)
                        assert(isfinite(quads[quad].corners[vertex][0]) && isfinite(quads[quad].corners[vertex][1]));
            }
        }
        if (preview->ex.loaded) {
            /* The hub's EX page shows the Boss Rush record, clear of its label. */
            static MessageQuad row[64];
            char best[32];
            preview->records.boss_rush_best = 4530.25f;
            preview->lab.hub_position = 1;
            ex_boss_rush_time(best, sizeof(best), preview->records.boss_rush_best);
            assert(!strcmp(best, "1:15:30.25"));
            MenuOut stats = {quads, 0, MENU_MAX_QUADS, NULL}, value = {row, 0, 64, NULL};
            post_ex_stats(preview, &art, &stats);
            ex_label(&art, &value, MS_GUIDE_TEXT, POST_EX_BUTTON_X + 164, 244, 1, best, (float[3]){1, 1, 1}, 1);
            int at = 0;
            while (at + value.count <= stats.count &&
                   memcmp(&quads[at], row, (size_t)value.count * sizeof(*row))) at++;
            assert(value.count == 10 && at + value.count <= stats.count);
            const float height = art.fonts[art.spots[MS_GUIDE_TEXT].font].pitch;
            for (int quad = 0; quad < at; quad++)
                assert(fabsf(quads[quad].corners[0][1] - row[0].corners[0][1]) >= height * .5f ||
                       quads[quad].corners[1][0] <= row[0].corners[0][0]);
            preview->records.boss_rush_best = 0;
            ex_detail_layout_test(preview->ex.detail, &art);
            ex_mode_open(&preview->ex, UINT64_MAX);
            preview->ex.time = preview->ex.tab_time = .3f;
            for (int tab = 0; tab < EX_MODES; tab++) {
                preview->ex.tab = tab;
                const int items = tab == EX_SOLO ? preview->ex.challenge_count : 1;
                for (int item = 0; item < items; item++) {
                    preview->ex.item = item;
                    const int count = post_ex_text_quads(preview, &art, quads, MENU_MAX_QUADS);
                    assert(count > 0 && count < MENU_MAX_QUADS);
                    for (int quad = 0; quad < count; quad++) {
                        assert(quads[quad].mul[3] >= 0 && quads[quad].mul[3] <= 1);
                        for (int vertex = 0; vertex < 4; vertex++)
                            assert(isfinite(quads[quad].corners[vertex][0]) && isfinite(quads[quad].corners[vertex][1]));
                    }
                }
            }
        }
    }
    language_clear();
    language_font_free();
    menu_art_free(&art);
    free(preview);
}

static void assets_test(int argc, char **paths) {
    story_handoff_test();
    StageProgress story = {0};
    assert(stage_progress_story(&story, 0, 0) == 1);
    story.cleared = story.ray_cleared = 1;
    static const int events[8] = {2, 0, 3, 0, 4, 0, 5, 6};
    for (int stage = 1; stage <= 8; stage++) {
        assert(stage_progress_story(&story, stage, 0) == events[stage - 1]);
        assert(stage_progress_story(&story, stage, 1) == 0);
        assert(stage_progress_story(&story, stage, 2) == (stage == 4 ? 21 : stage == 8 ? 22 : 0));
        story.cleared |= 1u << stage;
        story.ray_cleared |= 1u << stage;
        assert(stage_progress_story(&story, stage, 0) == 0);
    }
    /* Ray's scenes follow her own clears: stages Beck cleared still play hers. */
    StageProgress beck_only = {.cleared = 0x1ff};
    assert(stage_progress_story(&beck_only, STAGE_CITY, PLAYER_RAY) == 20 &&
           stage_progress_story(&beck_only, STAGE_CITY, PLAYER_BECK) == 0);
    stage_progress_complete(&beck_only, 1, 100, 1);
    stage_progress_cleared_by(&beck_only, 1, PLAYER_RAY);
    stage_progress_cleared_by(&beck_only, 2, PLAYER_BECK);
    assert(beck_only.ray_cleared == 2u);
    assert(stage_progress_weapons(&beck_only, PLAYER_BECK) == 0x1feu &&
           stage_progress_weapons(&beck_only, PLAYER_RAY) == 2u &&
           stage_progress_weapons(&beck_only, PLAYER_CALL) == 0x1feu);
    assert(stage_progress_story(&story, 9, 0) == 0);
    story.cleared |= 1u << 9;
    assert(stage_progress_story(&story, 10, 0) == 7);
    assert(stage_progress_story(&story, 11, 0) == 11);
    assert(stage_progress_story(&story, 12, 0) == 0);
    assert(stage_progress_story(&story, -1, 0) == 0);
    assert(stage_progress_story(&story, SELECT_STAGE_COUNT, 0) == 0);
    assert(stage_progress_story(&(StageProgress){0}, STAGE_CITY, PLAYER_RAY) == 20);
    assert(stage_progress_story(&story, STAGE_ROBOT_FACTORY, PLAYER_RAY) == 23);
    assert(stage_progress_story(&story, STAGE_COLOSSEUM, PLAYER_RAY) == 24);
    const StageProgress colo_replay = {.cleared = 1u << STAGE_COLOSSEUM, .ray_cleared = 1u << STAGE_COLOSSEUM};
    assert(stage_progress_story(&colo_replay, STAGE_COLOSSEUM, PLAYER_BECK) == 11);
    assert(stage_progress_story(&colo_replay, STAGE_COLOSSEUM, PLAYER_RAY) == 0);
    assert(stage_progress_before_story(&story, STAGE_COLOSSEUM, PLAYER_BECK) == 9);
    assert(stage_progress_before_story(&story, STAGE_COLOSSEUM, PLAYER_RAY) == 0);
    assert(stage_progress_before_story(&(StageProgress){0}, STAGE_CITY, PLAYER_RAY) == 26);
    assert(stage_progress_before_story(&story, STAGE_CITY, PLAYER_RAY) == 0);
    PostTutorial navigation = {0};
    atomic_store(&navigation.active, 1);
    navigation.hub = POST_MAP;
    assert(post_navigation(&navigation, -1, 0, 0) == 0 && navigation.hub == POST_OPTIONS);
    assert(post_navigation(&navigation, 0, 0, 1) == 0 && navigation.hub == POST_MAP);
    assert(post_navigation(&navigation, 1, 0, 1) == 0 && navigation.hub == POST_EX);
    assert(post_navigation(&navigation, 0, 0, -1) == 0 && navigation.hub == POST_MAP);
    navigation.confirmation = POST_CONFIRM_SAVE;
    assert(post_navigation(&navigation, -1, 0, 0) == -1 && navigation.hub == POST_MAP);
    navigation.confirmation = 0;
    navigation.hub = POST_STAGES;
    navigation.select.mode = SELECT_BROWSE;
    assert(post_navigation(&navigation, 1, 0, 0) == 1 && navigation.hub == POST_STAGES);
    navigation.hub = POST_MAP;
    atomic_store(&navigation.paused, 1);
    post_navigation(&navigation, -1, 0, 0);
    assert(navigation.hub == POST_MAP);
    atomic_store(&navigation.paused, 0);
    atomic_store(&navigation.cinematic, 1);
    post_navigation(&navigation, -1, 0, 0);
    assert(navigation.hub == POST_MAP);
    PostTutorial post = {0};
    char scene[512];
    snprintf(scene, sizeof(scene), "%s/lab-scene.bin", paths[4]);
    assert(lab_load(&post.lab, scene, NULL) == 0);
    assert(post.lab.loaded && !post.lab.bank.blob && !post.loaded);
    lab_free(&post.lab);
    assert(lab_campaign_load(&post.lab, paths[4], 1) == 0 && post.lab.scripted);
    post.progress.cleared = 1;
    post_open(&post, 1);
    assert(atomic_load(&post.active) && atomic_load(&post.cinematic) && !post.loaded);
    assert(post_art_quads(&post, (MessageQuad[1]){0}, 1) == 0);
    assert(post_update(&post, 0, 1, 0, 0, .1f, 0) == POST_EV_STAGE_SELECT);
    assert(post_load(&post, paths[1], "/missing/stage-dialogue.bin", paths[3], NULL, NULL) != 0);
    assert(post.lab.loaded && post.lab.bank.blob && post.progress.cleared == 1 && !post.loaded);
    /* Like the platforms: the hub reloads the lab without a story after the cinematic. */
    lab_free(&post.lab);
    assert(lab_campaign_load(&post.lab, paths[4], 0) == 0 && !post.lab.scripted);
    const char *ray_select = argc > 6 ? paths[6] : NULL;
    char ray_voices[512] = {0};
    if (ray_select)
        snprintf(ray_voices, sizeof(ray_voices), "%.*s/explain-audio.bin", (int)(strrchr(ray_select, '/') - ray_select),
                 ray_select);
    assert(post_load(&post, paths[1], paths[2], paths[3], ray_select, ray_select ? ray_voices : NULL) == 0);
    assert(post.ray_art == (ray_select != NULL));
    /* Every Ray Explain page has its voice. */
    for (int clear = 0; ray_select && clear < 2; clear++)
        for (int page = 0; page < post.ray_explain_count[clear]; page++)
            assert(audio_find_cue(&post.ray_voices, post.ray_explain[clear][page].cue) >= 0);
    static ExDetail ex_detail;
    {
        char ex_art[512], ex_text[512];
        const int dir = (int)(strrchr(paths[1], '/') - paths[1]);
        snprintf(ex_art, sizeof(ex_art), "%.*s/ex-mode.bin", dir, paths[1]);
        snprintf(ex_text, sizeof(ex_text), "%.*s/ex-text.bin", dir, paths[1]);
        assert(ex_mode_load(&post.ex, "/missing/ex-mode.bin", ex_text) != 0 && !post.ex.loaded);
        FILE *art_file = fopen(ex_art, "rb");
        if (art_file) {
            fclose(art_file);
            assert(ex_mode_load(&post.ex, ex_art, ex_text) == 0 && post.ex.loaded);
            snprintf(ex_art, sizeof(ex_art), "%.*s/ex-detail.bin", dir, paths[1]);
            if (ex_detail_load(&ex_detail, ex_art, ex_text) == 0) post.ex.detail = &ex_detail;
        }
    }
    character_art_test(&post);
    assert(post.lab.loaded && !post.lab.bank.blob && post.progress.cleared == 1);
    post_select(&post);
    assert(!atomic_load(&post.cinematic) && atomic_load(&post.active));
    MessageAssets message;
    assert(message_assets_load(&message, paths[5]) == 0);
    translated_views_test(&post, paths[1]);
    post.ex.detail = NULL;
    ex_detail_free(&ex_detail);
    assert(post.art.texture_count <= START_MAX_TEXTURES);
    const LevelTexture *dim = &post.art.textures[post.art.quads[post.art.frames[POST_DIM_ART].first].texture];
    const unsigned raster = dim->width;
    assert(raster == 1 || raster == 2);
    assert(dim->height == raster && dim->data[3] == 255 && !dim->data[0]);
    for (int frame = POST_STRIP_ART; frame < POST_ART_COUNT; frame++) {
        const StartQuad *quad = &post.art.quads[post.art.frames[frame].first];
        const LevelTexture *strip = &post.art.textures[quad->texture];
        assert(quad->texture == SELECT_CARD_COUNT + 4 && strip->width == 352 * raster && strip->height == 576 * raster);
        const float *rect = POST_STRIP_RECTS[frame - POST_STRIP_ART];
        assert(quad->corners[1][0] - quad->corners[0][0] == rect[2]);
        const uint8_t *row = strip->data + ((size_t)(rect[1] + 48) * raster * strip->width + (size_t)rect[0] * raster) * 4;
        int opaque = 0;
        for (int column = 0; column < (int)rect[2] * (int)raster; column++) opaque += row[column * 4 + 3] > 200;
        if (opaque < 2) fprintf(stderr, "button strip frame %d, raster %u: %d opaque texels\n", frame, raster, opaque);
        assert(opaque >= 2);
    }
    for (int stage = 1; stage <= 8; stage++) {
        const StartFrame *frame = &post.art.frames[SELECT_CARD_COUNT + 4 + stage];
        const LevelTexture *texture = &post.art.textures[post.art.quads[frame->first].texture];
        assert(texture->width == 384 * raster && texture->height == 128 * raster && texture->size == 384 * 128 * 4 * raster * raster);
        int text_pixels = 0, border_pixels = 0;
        for (int row = 68; row < 108; row++)
            for (int column = 155; column < 384; column++) {
                const uint8_t *pixel = texture->data + (row * raster * texture->width + column * raster) * 4;
                if (pixel[0] > 96 && pixel[1] < 64 && pixel[2] < 64 && pixel[3] > 96) {
                    if (column < 374) text_pixels++;
                    if (column >= 378) border_pixels++;
                }
            }
        assert(text_pixels > 80 && border_pixels > 20);
    }
    MessageQuad before[512], after[512];
    const int before_count = post_art_quads(&post, before, 512);
    assert(start_effect_release_pixels(&post.art) == 0);
    assert(!post.art.textures[0].data && !post.art.silhouette_data);
    assert(post_art_quads(&post, after, 512) == before_count);
    assert(!memcmp(before, after, (size_t)before_count * sizeof(*before)));
    assert(start_effect_release_pixels(&post.art) == 0);
    assert(audio_find_music(&post.bank, "stage_select") >= 0);
    assert(audio_find_music(&post.bank, "post_tutorial") < 0);
    stage_progress_complete(&post.progress, 0, 21600, 10);
    stage_progress_complete(&post.progress, 7, 22000, 10);
    post_open(&post, 0);
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(post.select.stage == 1 && post.select.count == 9);
    assert(post.select.order[0] == 0 && post.select.order[1] == 7 && post.select.order[2] == 1);
    for (int offset = -24; offset <= 24; offset++) assert(stage_select_at(&post.select, offset) <= 8);
    post.select.stage = 0;
    const int recorded_quads = post_art_quads(&post, before, 512);
    assert(recorded_quads > 20);
    /* One check per character who cleared the City, tinted Beck / Call / Ray. */
    for (int character = 0; character < PLAYER_CHARACTERS; character++)
        stage_progress_cleared_by(&post.progress, STAGE_CITY, character);
    const int marked_quads = post_art_quads(&post, after, 512);
    assert(marked_quads == recorded_quads + 2 * (int)post.art.frames[POST_CLEAR_ART].count);
    int tinted[PLAYER_CHARACTERS] = {0};
    for (int index = 0; index < marked_quads; index++) {
        const float *mul = after[index].mul;
        tinted[0] += mul[2] > .9f && mul[0] < .3f;
        tinted[1] += mul[0] > .9f && mul[2] > .6f && mul[2] < .8f;
        tinted[2] += mul[0] > .7f && mul[0] < .85f && mul[1] < .2f;
    }
    assert(tinted[0] >= 1 && tinted[1] >= 1 && tinted[2] >= 1);
    post.progress.beck_cleared = post.progress.call_cleared = post.progress.ray_cleared = 0;
    post_update(&post, 0, 0, 1, 0, 0, 0);
    assert(post.hub == POST_MAP);
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(post.select.stage == 1);
    post.progress = (StageProgress){.cleared = 1};
    post_open(&post, 0);
    Camera wide = {0}, close = {0};
    lab_camera(&post.lab, &wide);
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(post.lab.select_zoom == 0);
    post_update(&post, 0, 0, 0, 0, .175f, 0);
    lab_camera(&post.lab, &close);
    assert(fabsf(close.pos[0] - wide.pos[0] - 80) < .001f);
    assert(post_update(&post, 0, 0, 0, 1, .175f, 0) == SELECT_EV_NONE && atomic_load(&post.paused));
    assert(fabsf(post.lab.select_zoom - .5f) < .001f);
    post_update(&post, 0, 0, 0, 1, .175f, 0);
    lab_camera(&post.lab, &close);
    assert(fabsf(close.pos[0] - wide.pos[0] - 160) < .001f);
    assert(close.pos[1] == wide.pos[1] && fabsf(close.pos[2] - wide.pos[2] - 55) < .001f);
    post_update(&post, 0, 0, 1, 0, 0, 0);
    post_update(&post, 0, 0, 0, 0, .35f, 0);
    lab_camera(&post.lab, &close);
    assert(post.lab.select_zoom == 0 && close.pos[0] == wide.pos[0] && close.pos[2] == wide.pos[2]);
    post_update(&post, 0, 1, 0, 0, 0, 0);
    post_update(&post, 0, 0, 0, 0, .25f, 0);
    post_update(&post, 1, 0, 0, 0, 0, 0);
    post_update(&post, 0, 0, 0, 0, .06f, 0);
    int transition_count = post_art_quads(&post, before, 512);
    for (int stage = 1; stage <= 2; stage++) {
        const MessageQuad *notice = NULL;
        float left = 1e9f, right = -1e9f, left_height = 0, right_height = 0;
        int strips = 0;
        for (int index = 0; index < transition_count; index++) {
            const MessageQuad *quad = &before[index];
            if (quad->texture == SELECT_CARD_COUNT + 4 + stage) notice = quad;
            if (quad->texture != stage) continue;
            strips++;
            if (quad->corners[0][0] < left)
                left = quad->corners[0][0], left_height = quad->corners[3][1] - quad->corners[0][1];
            if (quad->corners[1][0] > right)
                right = quad->corners[1][0], right_height = quad->corners[2][1] - quad->corners[1][1];
        }
        assert(strips == POST_CARD_STRIPS && notice && notice->mul[3] > 0 && notice->mul[3] < 1);
        float notice_x = 0;
        for (int corner = 0; corner < 4; corner++) notice_x += notice->corners[corner][0] * .25f;
        assert(notice_x > left && notice_x < right && fabsf(notice_x - 480) > 10);
        /* a perspective trapezoid (a shear keeps both edges equal): stage 1 turns away to the left, its left edge
           nearer; stage 2 comes in from the right */
        assert(stage == 1 ? left_height > right_height + 1 : right_height > left_height + 1);
    }
    /* The original's move: 10 frames, x and turn eased by sin(pi/2 t), each card from where it was. */
    {
        StageSelect select = post.select;
        select.move_time = STAGE_SELECT_MOVE_TIME;
        float x, rot, from_x, from_rot;
        stage_select_card(&select, select.stage, 0, &from_x, &from_rot);
        assert(from_x == 480 && from_rot == 0);
        stage_select_card_rest(1, &x, &rot);
        assert(x == 747 && fabsf(rot - 1.5707963f) < 1e-6f);
        stage_select_card_rest(-2, &x, &rot);
        assert(x == 143 && fabsf(rot + 1.5707963f) < 1e-6f);
        const int previous = select.stage, next = stage_select_at(&select, 1);
        stage_select_update(&select, post.stages, NULL, 1, 0, 0, 0);
        assert(select.stage == next && stage_select_moving(&select));
        stage_select_update(&select, post.stages, NULL, 0, 0, 0, 5.0f / 60);
        stage_select_card(&select, previous, -1, &x, &rot);
        assert(fabsf(x - (480 - 267 * .70710678f)) < .01f && fabsf(rot + 1.5707963f * .70710678f) < 1e-4f);
        const float half_x = x;
        stage_select_update(&select, post.stages, NULL, -1, 0, 0, 0);
        assert(select.stage == previous);
        stage_select_card(&select, previous, 0, &x, &rot);
        assert(fabsf(x - half_x) < .001f);
        stage_select_update(&select, post.stages, NULL, 0, 0, 0, 10.0f / 60);
        assert(!stage_select_moving(&select));
        stage_select_card(&select, previous, 0, &x, &rot);
        assert(x == 480 && rot == 0);
    }
    /* A side card at rest: a third of the card's width, its outer edge the taller one. */
    post_update(&post, 0, 0, 0, 0, .25f, 0);
    transition_count = post_art_quads(&post, before, 512);
    {
        const int side = stage_select_at(&post.select, 1);
        float left = 1e9f, right = -1e9f;
        for (int index = 0; index < transition_count; index++)
            if (before[index].texture == side) {
                left = fminf(left, before[index].corners[0][0]);
                right = fmaxf(right, before[index].corners[1][0]);
            }
        assert(right - left > 120 && right - left < 150 && fabsf((left + right) * .5f - 762) < 6);
    }
    transition_count = post_art_quads(&post, before, 512);
    for (int index = 0; index < transition_count; index++) assert(before[index].texture != 17);
    for (int endpoint = 0; endpoint <= 8; endpoint += 8) {
        post.select.stage = endpoint;
        post.select.move_time = STAGE_SELECT_MOVE_TIME;
        post_update(&post, 0, 0, 0, 0, .25f, 0);
        const int endpoint_count = post_art_quads(&post, before, 512);
        int panels = 0, warnings = 0;
        for (int index = 0; index < endpoint_count; index++) {
            const int stage = before[index].texture;
            if (stage == ~29) warnings++;
            if (stage < 0 || stage >= SELECT_CARD_COUNT) continue;
            panels++;
            assert(endpoint == 0 ? stage <= 4 : stage >= 4 && stage <= 8);
        }
        assert(panels == 5 * POST_CARD_STRIPS);
        assert(warnings == (endpoint == 0 ? 4 : 5));
    }
    float glow_alpha[2] = {0};
    for (int phase = 0; phase < 2; phase++) {
        post.select.glow_prev = -1;
        post.select.glow_time = phase ? 40.0f / 60 : 8.0f / 60;
        const int count = post_art_quads(&post, before, 512);
        int glow_count = 0;
        for (int index = 0; index < count; index++) {
            if (before[index].texture != ~(int)post.art.quads[post.art.frames[POST_GLOW_ART].first].texture) continue;
            glow_count++;
            assert(~before[index].texture == (int)post.art.quads[post.art.frames[POST_GLOW_ART].first].texture);
            assert(index + 1 < count && before[index + 1].texture == post.select.stage);
            assert(before[index].uv[0] == 0 && before[index].uv[2] == 1);
            glow_alpha[phase] = before[index].mul[3];
        }
        assert(glow_count == 1);
    }
    assert(glow_alpha[0] > .99f && glow_alpha[1] > .24f && glow_alpha[1] < .26f);
    const int effect_texture = post.art.quads[post.art.frames[POST_SCAN_ART].first].texture;
    assert(post.art.texture_count == 32u + (post.ray_card_texture >= 0));
    post.select.stage = 0;
    post.select.move_time = STAGE_SELECT_MOVE_TIME;
    float scan_top[3] = {0};
    for (int phase = 0; phase < 3; phase++) {
        post.select.time = phase == 2 ? 2.9f : .5f + phase * .25f;
        const int count = post_art_quads(&post, before, 512);
        int scans = 0;
        for (int index = 0; index < count; index++) {
            const MessageQuad *quad = &before[index];
            if (quad->texture != effect_texture) continue;
            scans++;
            assert(quad->uv[2] == .75f && quad->uv[3] <= 24.0f / POST_EFFECTS_SIZE);
            assert(quad->corners[0][0] == 288 && quad->corners[1][0] == 672);
            assert(quad->corners[0][1] >= 176 && quad->corners[2][1] <= 392);
            scan_top[phase] = quad->corners[0][1];
        }
        assert(scans == 1);
    }
    assert(fabsf(scan_top[0] - scan_top[1] - 20) < .001f && scan_top[2] == 176);
    for (int phase = 0; phase < 2; phase++) {
        post.select.time = phase ? 5.9f : 3.5f;
        const int count = post_art_quads(&post, before, 512);
        for (int index = 0; index < count; index++) assert(before[index].texture != effect_texture);
    }
    post.select.time = 6.5f;
    const int repeat_count = post_art_quads(&post, before, 512);
    int repeated_scans = 0;
    for (int index = 0; index < repeat_count; index++) {
        if (before[index].texture != effect_texture) continue;
        repeated_scans++;
        assert(before[index].corners[0][1] == scan_top[0]);
    }
    assert(repeated_scans == 1);
    post.select.time = .5f;
    post.select.action_time = 4;
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(post.select.mode == SELECT_ACTION && post.select.action_time == 0);
    post_update(&post, 0, 0, 0, 0, .75f, 0);
    const int accent_count = post_art_quads(&post, before, 512);
    int accents = 0;
    for (int index = 0; index < accent_count; index++) {
        const MessageQuad *quad = &before[index];
        if (quad->texture != effect_texture) continue;
        assert(quad->uv[1] == 24.0f / POST_EFFECTS_SIZE);
        accents++;
        assert(quad->uv[3] == 28.0f / POST_EFFECTS_SIZE && quad->mul[3] > 0 && quad->mul[3] <= 1);
        assert(quad->corners[0][0] >= 288 && quad->corners[1][0] <= 672);
        assert(quad->corners[0][1] >= 176 && quad->corners[2][1] <= 392);
    }
    assert(accents >= 4);
    post.select.mode = SELECT_EXPLAIN;
    const int explain_count = post_art_quads(&post, after, 512);
    for (int index = 0; index < explain_count; index++)
        assert(after[index].texture != effect_texture || after[index].uv[1] == 24.0f / POST_EFFECTS_SIZE);
    post.select.mode = SELECT_ACTION;
    post.select.action_time = 2.5f;
    assert(post_art_quads(&post, after, 512) == accent_count);
    assert(!memcmp(before, after, (size_t)accent_count * sizeof(*before)));
    post.select.action_time = 1.1f;
    const int moved_count = post_art_quads(&post, after, 512);
    assert(moved_count != accent_count || memcmp(before, after, (size_t)accent_count * sizeof(*before)));
    post_update(&post, 0, 0, 0, 1, .5f, 0);
    assert(post.select.action_time == 1.1f);
    assert(post_art_quads(&post, before, 512) == moved_count);
    assert(!memcmp(before, after, (size_t)moved_count * sizeof(*before)));
    post_update(&post, 0, 0, 0, 1, 0, 0);
    post_update(&post, 0, 0, 1, 0, 0, 0);
    assert(post.select.mode == SELECT_BROWSE);
    const int browse_count = post_art_quads(&post, before, 512);
    for (int index = 0; index < browse_count; index++)
        assert(before[index].texture != effect_texture || before[index].uv[1] != .75f);
    assert(post_art_quads(&post, before, 1) == 1);
    post.progress = (StageProgress){.cleared = 0xfff};
    for (int stage = 0; stage < SELECT_CARD_COUNT; stage++) {
        const MessagePage *page = post.stages[stage].pages;
        assert(post.stages[stage].count == 1 && strlen(page->text) > 10);
        assert(message_face_texture(&message, page) >= 0);
        assert(message_cue_duration(&post.bank, audio_find_cue(&post.bank, page->cue)) > 1);
        post_open(&post, 0);
        assert(post.hub == POST_MAP);
        assert(post.lab.message.bank == &post.lab.bank);
        post_update(&post, 0, 1, 0, 0, 0, 0);
        assert(post.hub == POST_STAGES);
        post.select.stage = stage;
        post_update(&post, 0, 1, 0, 0, 0, 0);
        post.select.action = 1;
        post_update(&post, 0, 1, 0, 0, 0, 0);
        assert(post.select.mode == SELECT_EXPLAIN);
        post_update(&post, 0, 0, 0, 0, .5f, 0);
        MessageQuad quads[MSG_MAX_QUADS];
        assert(post_guide_quads(&post, NULL, quads, MSG_MAX_QUADS) == 0);
        assert(message_quads(&message, &post.select.message, quads, MSG_MAX_QUADS) > 20);
        post_update(&post, 0, 1, 0, 0, 0, 0);
        assert(post.select.mode == SELECT_ACTION);
        assert(stage ? post.stages[stage].advice_count >= 1 && post.stages[stage].advice_count <= POST_ADVICE_PAGES :
                       post.stages[stage].advice_count == 0);
        for (int index = 0; index < post.stages[stage].advice_count; index++) {
            const MessagePage *advice = &post.stages[stage].advice[index];
            assert(strlen(advice->text) > 10 && message_face_texture(&message, advice) >= 0);
            assert(message_cue_duration(&post.bank, audio_find_cue(&post.bank, advice->cue)) > 1);
        }
        assert(stage_select_advice(&post.select, post.stages) == (stage != 0));
        if (stage) {
            post_update(&post, 0, 0, 0, 0, .5f, 0);
            const int count = post_art_quads(&post, before, 512);
            int dims = 0, advice_buttons = 0;
            for (int index = 0; index < count; index++) {
                const MessageQuad *quad = &before[index];
                if (quad->texture == POST_DIM_ART) {
                    dims++;
                    assert(quad->mul[3] > .65f && quad->mul[3] < .67f);
                    assert(quad->corners[0][0] == 289 && quad->corners[1][0] == 671);
                    assert(quad->corners[0][1] == 176 && quad->corners[2][1] == 392);
                }
                if (quad->texture == SELECT_CARD_COUNT + 4 && quad->uv[1] == 192.0f / 576) {
                    advice_buttons++;
                    assert(fabsf((quad->corners[0][1] + quad->corners[2][1]) / 2 - 344) < .01f);
                }
            }
            assert(dims == 1 && advice_buttons == 1);
            post_update(&post, 1, 0, 0, 0, 0, 0);
            assert(post.select.action == 2);
            post_update(&post, 0, 1, 0, 0, 0, 0);
            assert(post.select.mode == SELECT_EXPLAIN && post.select.message.pages == post.stages[stage].advice);
            post_update(&post, 0, 0, 1, 0, 0, 0);
            assert(post.select.mode == SELECT_ACTION);
        }
        audio_mix(&post.mixer, (int16_t[2048]){0}, 1024);
    }
    /* The Ray DLC's stage: its own card texture, last in the selection once the City is cleared. */
    if (ray_select) {
        assert(post.ray_card_texture == 32 && !strcmp(post.stages[STAGE_RAY].name, "Vermilion Destroyer"));
        post.progress = (StageProgress){.cleared = 1};
        post_open(&post, 0);
        post.select.options = STAGE_OPT_RAY;
        post_update(&post, 0, 1, 0, 0, 0, 0);
        assert(post.hub == POST_STAGES && post.select.order[post.select.count - 1] == STAGE_RAY);
        post.select.stage = STAGE_RAY;
        post.select.move_time = STAGE_SELECT_MOVE_TIME;
        const int count = post_art_quads(&post, before, 512);
        int cards = 0;
        for (int index = 0; index < count; index++) cards += before[index].texture == post.ray_card_texture;
        assert(cards == POST_CARD_STRIPS);
        assert(!post.progress.ray_briefing_seen && post.select.mode == SELECT_BROWSE);
        post.characters = (1u << PLAYER_BECK) | (1u << PLAYER_RAY);
        post.character = PLAYER_RAY;
        assert(!post_update(&post, 0, 1, 0, 0, 0, 0));
        assert(post.select.mode == SELECT_ACTION && !post.progress.ray_briefing_seen);
        post_update(&post, 0, 0, 1, 0, 0, 0);
        post.character = PLAYER_BECK;
        assert(!post_update(&post, 0, 1, 0, 0, 0, 0));
        assert(post.select.mode == SELECT_BRIEFING && post.progress.ray_briefing_seen);
        assert(post.select.message.pages == post.ray_explain[0] && post.select.message.last == 8);
        const int brief_count = post_art_quads(&post, after, 512);
        assert(brief_count > 0 && brief_count <= count);
        const MessagePlayer *briefing = &post.select.message;
        for (int frame = 0; frame < 60 && briefing->state != MSG_SHOWING; frame++)
            assert(!post_update(&post, 0, 0, 0, 0, 1.0f / 60, 0));
        assert(briefing->state == MSG_SHOWING && briefing->page == 0 && briefing->t < briefing->voice);
        assert(!post_update(&post, 0, 0, 1, 0, 0, 0));
        assert(post.select.mode == SELECT_BRIEFING && briefing->state == MSG_SHOWING && briefing->page == 0);
        for (int during_hold = 0; during_hold <= 1; during_hold++) {
            StageSelect skipped = post.select;
            if (during_hold) {
                const float dt = briefing->voice - briefing->t + .25f;
                assert(stage_select_update(&skipped, post.stages, NULL, 0, 0, 0, dt) == SELECT_EV_NONE);
                assert(skipped.message.state == MSG_SHOWING && skipped.message.page == 0);
            }
            assert(stage_select_update(&skipped, post.stages, NULL, 0, 1, 0, 0) == SELECT_EV_NONE);
            assert(skipped.mode == SELECT_BRIEFING && skipped.message.end_page == 0);
            assert(skipped.message.page == 1 || skipped.message.next == 1);
        }

        int last_shown = 0;
        const float step = 1.0f / 60;
        for (int frame = 0; frame < 120 * 60 && post.select.mode == SELECT_BRIEFING; frame++) {
            const float after_voice = briefing->t + step - briefing->voice;
            assert(!post_update(&post, 0, 0, 0, 0, step, 0));
            if (briefing->end_page >= 0) {
                const float hold = briefing->end_page < briefing->last ? .6f : 0.0f;
                assert(after_voice >= hold - .001f && after_voice <= hold + step + .001f);
            }
            if (briefing->state == MSG_SHOWING && briefing->page != last_shown) {
                assert(briefing->page == last_shown + 1);
                last_shown = briefing->page;
            }
        }
        assert(last_shown == 8);
        assert(post.select.mode == SELECT_ACTION && post.select.action == 0 && post.select.action_time == 0);
        assert(post_art_quads(&post, after, 512) > brief_count);
        post_update(&post, 0, 0, 1, 0, 0, 0);
        post_update(&post, 0, 1, 0, 0, 0, 0);
        assert(post.select.mode == SELECT_ACTION);
        post_update(&post, 1, 1, 0, 0, 0, 0);
        assert(post.select.mode == SELECT_EXPLAIN && post.select.message.last == 8);
        post_update(&post, 0, 0, 0, 0, .5f, 0);
        assert(post.select.message.state == MSG_SHOWING);
        post_update(&post, 0, 0, 0, 0, post.select.message.voice + 1, 0);
        assert(post.select.mode == SELECT_EXPLAIN && post.select.message.state == MSG_SHOWING &&
               post.select.message.page == 0);
        post_update(&post, 0, 1, 0, 0, 0, 0);
        assert(post.select.mode == SELECT_EXPLAIN && (post.select.message.page == 1 || post.select.message.next == 1));
        post_update(&post, 0, 0, 1, 0, 0, 0);
        assert(post.select.mode == SELECT_ACTION && post.select.action == 1);
        assert(post_update(&post, -1, 1, 0, 0, 0, 0) == SELECT_EV_STAGE);
    }
    lab_free(&post.lab);
    assert(lab_campaign_load(&post.lab, paths[4], 1) == 0);
    post_open(&post, 1);
    assert(atomic_load(&post.cinematic));
    assert(post_art_quads(&post, before, 512) == 1);
    assert(before[0].texture == 29 && before[0].uv[3] <= 1);
    int16_t output[2048];
    post_mix(&post, NULL, output, 1024);
    assert(atomic_load(&post.samples) == 1024);
    post_update(&post, 0, 0, 0, 1, .1f, 1);
    post_mix(&post, NULL, output, 1024);
    assert(atomic_load(&post.samples) == 1024);
    for (int sample = 0; sample < 2048; sample++) assert(output[sample] == 0);
    post_update(&post, 0, 0, 0, 1, .1f, 1);
    assert(post.lab.time > 0);
    assert(post_update(&post, 0, 1, 0, 0, .1f, 1) == POST_EV_STAGE_SELECT);
    post_select(&post);
    assert(!atomic_load(&post.cinematic) && post.select.mode == SELECT_BROWSE);
    post_open(&post, 1);
    for (int frame = 0; frame < 18000 && atomic_load(&post.cinematic); frame++) {
        if (post_update(&post, 0, 0, 0, 0, 1.0f / 60.0f, 0) == POST_EV_STAGE_SELECT) post_select(&post);
        post_mix(&post, NULL, output, 800);
    }
    assert(!atomic_load(&post.cinematic) && atomic_load(&post.active));
    lab_free(&post.lab);
    assert(lab_campaign_load(&post.lab, paths[4], 0) == 0);
    post_open(&post, 0);
    assert(post.hub == POST_MAP);
    post_update(&post, 0, 0, 0, 0, 30, 0);
    assert(post.hub == POST_MAP);
    message_stop(&post.lab.message);
    assert(lab_page(&post.lab) == LAB_PAGES - 1);
    post_turn(&post, -1);
    assert(post.hub == POST_OPTIONS);
    assert(post.lab.hub_view == 1 && lab_actor_visible(&post.lab, 3) && lab_actor_visible(&post.lab, 5));
    assert(post.lab.hub_position == 0);
    post_update(&post, 0, 0, 0, 0, .2f, 0);
    assert(fabsf(post.lab.hub_position + .5f) < .001f);
    Camera halfway = {0};
    lab_camera(&post.lab, &halfway);
    assert(fabsf(halfway.pos[0] - post.lab.cameras[7][0] - 165) < .001f);
    assert(fabsf(halfway.pos[1] + 350) < .001f);
    assert(fabsf(halfway.pos[2] - post.lab.cameras[7][2] + 12.5f) < .001f);
    assert(post_update(&post, 0, 0, 0, 1, .2f, 0) == POST_EV_SAVE);
    assert(fabsf(post.lab.hub_position + .5f) < .001f);
    post_update(&post, 0, 0, 0, 0, .2f, 0);
    assert(post.lab.hub_position == -1);
    assert(post_update(&post, 0, 1, 0, 0, 0, 0) == POST_EV_OPTIONS);
    post_update(&post, 1, 1, 0, 0, 0, 0);
    assert(post.confirmation == 2 && post.choice == 1);
    for (int confirmation = 2; confirmation <= 3; confirmation++) {
        post.confirmation = confirmation;
        assert(post_movement(&post, 0, 1) == 0);
        post_update(&post, post_movement(&post, 0, -1), 0, 0, 0, 0, 0);
        assert(post.choice == 1);
        const unsigned sounds = post.mixer.head;
        post_update(&post, post_movement(&post, -1, 0), 0, 0, 0, 0, 0);
        assert(post.mixer.head != sounds);
        assert(post.choice == 0);
        post_update(&post, post_movement(&post, 1, 0), 0, 0, 0, 0, 0);
        assert(post.choice == 1);
    }
    post.confirmation = 2;
    post_turn(&post, 1);
    assert(post.hub == POST_OPTIONS);
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(!post.confirmation && atomic_load(&post.active));
    post_turn(&post, -1);
    assert(post.hub == POST_OPTIONS);
    post_turn(&post, 1);
    post_turn(&post, 1);
    assert(post.hub == POST_EX);
    post_update(&post, 1, 0, 0, 0, 0, 0);
    assert(post.hub == POST_EX && post.hub_item == 0 && !post.ex.open && atomic_load(&post.active));
    post_update(&post, 0, 0, 0, 0, .4f, 0);
    Camera ex_camera = {0};
    lab_camera(&post.lab, &ex_camera);
    assert(fabsf(ex_camera.pos[1] - post.lab.cameras[7][1] - 700) < .001f);
    assert(fabsf(ex_camera.pos[0] - post.lab.cameras[7][0] - 225) < .001f);
    assert(post_art_quads(&post, after, 512) >= 4);
    /* after the off-screen options panel: the screen tile where the options page has its own, the button on it */
    for (int corner = 0; corner < 4; corner++) {
        assert(after[1].corners[corner][0] > 160 && after[1].corners[corner][0] < 692);
        assert(after[2].corners[corner][0] > 240 && after[2].corners[corner][0] < 612);
    }
    if (post.ex.loaded) ex_screen_test(&post);
    post_turn(&post, 1);
    assert(post.hub == POST_EX);
    post_turn(&post, -1);
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(post.hub == POST_STAGES);
    post_turn(&post, -1);
    assert(post.hub == POST_STAGES);
    post_update(&post, 0, 0, 1, 0, 0, 0);
    assert(post.hub == POST_MAP && atomic_load(&post.active));
    const int file_pages[] = {POST_OPTIONS, POST_MAP, POST_EX};
    for (unsigned i = 0; i < sizeof(file_pages) / sizeof(file_pages[0]); i++) {
        post.hub = file_pages[i];
        assert(post_update(&post, 0, 0, 0, 1, 0, 0) == POST_EV_SAVE);
        assert(post.hub == file_pages[i] && !atomic_load(&post.paused));
        post_turn(&post, POST_MAP - post.hub);
        assert(post.hub == POST_MAP && post.lab.hub_view == 0);
    }
    post_turn(&post, -1);
    post.hub_item = 1;
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(post_update(&post, 1, 1, 0, 0, 0, 0) == SELECT_EV_BACK);
    assert(!atomic_load(&post.active));
    post_open(&post, 0);
    assert(!post.save_pending && !post.confirmation);
    post_open(&post, 1);
    post.save_pending = 1;
    assert(post_update(&post, 0, 1, 0, 0, 0, 0) == POST_EV_STAGE_SELECT);
    post_select(&post);
    assert(!atomic_load(&post.cinematic) && post.save_pending);
    post_update(&post, 0, 0, 0, 0, 0, 0);
    assert(post.confirmation == POST_CONFIRM_SAVE && !post.save_pending && post.choice == 1);
    assert(post_update(&post, -1, 1, 0, 0, 0, 0) == POST_EV_SAVE);
    assert(atomic_load(&post.active) && !post.confirmation);
    post_update(&post, 0, 0, 0, 0, 1, 0);
    assert(!post.confirmation);
    post.save_pending = 1;
    post_update(&post, 0, 0, 0, 0, 0, 0);
    assert(post_update(&post, 0, 1, 0, 0, 0, 0) == SELECT_EV_NONE && !post.confirmation);
    post_update(&post, 0, 0, 0, 0, 1, 0);
    assert(!post.confirmation && !post.save_pending);
    post.save_pending = 1;
    post_open(&post, 0);
    post_update(&post, 0, 0, 0, 0, 0, 0);
    assert(!post.save_pending && !post.confirmation);
    post_turn(&post, -1);
    post.hub_item = 2;
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(post_update(&post, 1, 1, 0, 0, 0, 0) == POST_EV_QUIT);
    assert(!atomic_load(&post.active));
    const float camera_position = post.lab.cameras[7][0];
    lab_audio_free(&post.lab);
    assert(post.lab.loaded && !post.lab.bank.blob && post.lab.cameras[7][0] == camera_position);
    lab_free(&post.lab);
    post_open(&post, 1);
    assert(!atomic_load(&post.cinematic));
    const StageProgress saved_progress = post.progress;
    for (int cycle = 0; cycle < 3; cycle++) {
        post_unload(&post);
        assert(!post.loaded && !post.lab.loaded && !post.dialogue && !post.bank.blob && !post.art.frames);
        assert(!atomic_load(&post.active));
        assert(!memcmp(&post.progress, &saved_progress, sizeof(saved_progress)));
        post_unload(&post);
        assert(post_load(&post, paths[1], paths[2], paths[3], NULL, NULL) == 0);
        post_open(&post, 0);
        assert(atomic_load(&post.active));
    }
    /* Without the cinematic's voice bank: Sanda's random line on the map page, White's on the EX page. */
    assert(post.talk_count == 4);
    for (int page = 0; page < post.talk_count; page++) {
        const MessagePage *talk = &post.talk_pages[page];
        assert(talk->chara_type == 1 && talk->chara_no == (page < 3 ? POST_TALK_SANDA : POST_TALK_WHITE));
        assert(strlen(talk->text) > 10 && message_face_texture(&message, talk) >= 0);
        assert(message_cue_duration(&post.bank, audio_find_cue(&post.bank, talk->cue)) > 1);
    }
    assert(strstr(post.talk_pages[3].text, "VR training"));
    unsigned sanda_lines = 0;
    for (int visit = 0; visit < 64; visit++) {
        post_update(&post, 0, 0, 0, 0, visit / 61.0f, 0);
        post_open(&post, 0);
        assert(message_active(&post.talk) && post.talk.pages[post.talk.page].chara_no == POST_TALK_SANDA);
        sanda_lines |= 1u << post.talk.page;
    }
    assert(sanda_lines == 7);
    for (int frame = 0; frame < 60 && post.talk.state != MSG_SHOWING; frame++)
        post_update(&post, 0, 0, 0, 0, 1.0f / 60.0f, 0);
    assert(post.talk.state == MSG_SHOWING);
    post_turn(&post, 1);
    assert(post.hub == POST_EX && post.talk.page == 3);
    post_turn(&post, -1);
    post_turn(&post, -1);
    assert(post.hub == POST_OPTIONS && !message_active(&post.talk));
    post_turn(&post, 1);
    assert(message_active(&post.talk) && post.talk.page < 3);
    post_update(&post, 0, 1, 0, 0, 0, 0);
    assert(post.hub == POST_STAGES && !message_active(&post.talk));
    post_free(&post);
    message_assets_free(&message);
}

/* Start! splits into one portrait button per available character inside Start!'s own frame (x 355..605 plus the
   glow), each the narrowed Start! background with the icon centred; the chosen one is 'over' and the other icons
   dimmed. Beck alone keeps Start!. Ray's DLC icon fills her slot of the effects texture. */
/* The EX Mode screen from the hub's EX page: tabs, the solo grid, the records board, closing. */
static void ex_screen_step(PostTutorial *post, int horizontal, int vertical, int shoulder, int confirm, int cancel) {
    assert(post_navigation(post, horizontal, vertical, shoulder) == 0 || !post->ex.open);
    post_update(post, 0, confirm, cancel, 0, .05f, 0);
}

static void ex_screen_test(PostTutorial *post) {
    MessageQuad quads[512];
    ExMode *ex = &post->ex;
    assert(ex->challenge_count == 36 && ex->columns == 13 && ex->row_count >= 10);
    ex_screen_step(post, 0, 0, 0, 1, 0);
    assert(ex->open && ex->tab == EX_SOLO && ex->item == 0 && post_art_quads(post, quads, 512) == 0);
    assert(ex_mode_quads(ex, quads, 512) == 0);  /* fading in from nothing */
    post_update(post, 0, 0, 0, 0, .3f, 0);
    /* an open slot adds its two digits */
    assert(ex_mode_quads(ex, quads, 512) == ex->challenge_count + 3 + 2 * __builtin_popcountll(ex->unlocked));
    float open_x, open_y, slot_x, slot_y;
    ex_frame_origin(ex, ex_open_frame(ex, EX_OPEN_UP), &open_x, &open_y);
    ex_frame_origin(ex, ex_slot_frame(ex, 0, 0), &slot_x, &slot_y);
    assert(fabsf(open_x - slot_x) <= 2 && fabsf(open_y - slot_y) <= 2);
    const uint64_t unlocked = ex->unlocked;
    ex->unlocked = 0x3f;
    assert(ex_mode_quads(ex, quads, 512) == ex->challenge_count + 3 + 12);
    ex->unlocked = unlocked;
    for (int slot = 0; slot < ex->challenge_count; slot++) {
        const StartQuad *quad = &ex->art.quads[ex->art.frames[ex_slot_frame(ex, slot, 0)].first];
        assert(quad->corners[0][0] >= 0 && quad->corners[1][0] <= 960 && quad->corners[2][1] <= 544);
    }
    ex_screen_step(post, 1, 0, 0, 0, 0);
    assert(ex->item == 1 && post->hub == POST_EX);
    ex_screen_step(post, -1, 0, 0, 0, 0);
    ex_screen_step(post, -1, 0, 0, 0, 0);
    assert(ex->item == 12);
    ex_screen_step(post, 0, 1, 0, 0, 0);
    assert(ex->item == 25);
    ex_screen_step(post, 0, 1, 0, 0, 0);  /* the last row is short: wraps to the top */
    assert(ex->item == 12);
    ex_screen_step(post, 0, 0, 0, 1, 0);
    assert(ex->open && ex->notice > 0);
    ex_screen_step(post, 0, 0, 1, 0, 0);
    assert(ex->tab == EX_BOSS_RUSH && ex->item == 0);
    post_update(post, 0, 0, 0, 0, .3f, 0);
    assert(ex_mode_quads(ex, quads, 512) == 5);
    ex_screen_step(post, 1, 0, 0, 0, 0);
    assert(ex->tab == EX_RECORDS);
    ex_screen_step(post, 0, 0, 1, 0, 0);
    ex_screen_step(post, 0, 0, -1, 0, 0);
    assert(ex->tab == EX_RECORDS);
    float tab_left, tab_width;
    ex_tab_strip(ex, &tab_left, &tab_width);
    const float (*bar)[2] = ex->art.quads[ex->art.frames[EX_TAB].first].corners;
    const float tab_y = .5f * (bar[0][1] + bar[2][1]);
    for (int tab = 0; tab < EX_MODES; tab++) assert(ex_tab_at(ex, tab_left + tab_width * (tab + .5f), tab_y) == tab);
    assert(ex_tab_at(ex, tab_left - 1, tab_y) < 0 && ex_tab_at(ex, tab_left + tab_width * EX_MODES, tab_y) < 0);
    assert(ex_tab_at(ex, 480, bar[0][1] - 1) < 0 && ex_tab_at(ex, 480, bar[2][1] + 1) < 0);
    /* The bar fits the screen and stays above the panels. */
    assert(bar[0][0] >= 0 && bar[1][0] <= 960 && bar[0][1] >= 0);
    for (int panel = EX_PANEL_SOLO; panel <= EX_PANEL_BOSS; panel++)
        assert(bar[2][1] < ex->art.quads[ex->art.frames[panel].first].corners[0][1]);
    post_update(post, 0, 0, 0, 0, .3f, 0);
    assert(ex_mode_quads(ex, quads, 512) == 2 + ex->row_count);
    const int lines = ex_record_lines(post->ray_card_texture >= 0);
    ex_screen_step(post, 0, 1, 0, 0, 0);
    assert(ex->scroll == (lines > ex->row_count ? 1 : 0));
    post_ex_tab(post, EX_SOLO);
    assert(ex->tab == EX_SOLO && ex->scroll == 0);
    const StageProgress saved = post->progress;
    post->progress.recorded = post->progress.cleared = 3;
    post->progress.score[0] = 70000, post->progress.rank[0] = 1;
    post->progress.score[1] = 20000, post->progress.rank[1] = 10;
    const ExCampaign campaign = ex_campaign(&post->progress, 0);
    assert(campaign.cleared == 2 && campaign.total == 90000 && campaign.s_ranks == 1 && campaign.stages == 12);
    post->progress = saved;
    ex_screen_step(post, 0, 0, 0, 0, 1);
    assert(!ex->open && post->hub == POST_EX && atomic_load(&post->active));
    assert(post_art_quads(post, quads, 512) >= 3);
}

static void character_art_test(PostTutorial *post) {
    const StartQuad *scan = &post->art.quads[post->art.frames[POST_SCAN_ART].first];
    const LevelTexture *effects = &post->art.textures[scan->texture];
    const unsigned raster = effects->width / 512;
    assert(raster == 1 || raster == 2);
    assert(effects->width == 512 * raster && effects->height == (uint32_t)POST_EFFECTS_SIZE * raster);
    for (int character = 0; character < PLAYER_CHARACTERS; character++) {
        const float *rect = POST_CHARA_RECTS[POST_CHARA_ICON_ART + character - POST_CHARA_BUTTON_ART];
        const uint8_t *center = effects->data + ((size_t)(rect[1] + 28) * raster * effects->width + (size_t)(rect[0] + 28) * raster) * 4;
        assert((center[3] > 0) == (character != PLAYER_RAY || post->ray_art));
    }
    static MessageQuad quads[512];
    post->hub = POST_STAGES;
    post->select.mode = SELECT_ACTION;
    post->select.action = 0;
    post->characters = 7u;
    post->character = PLAYER_CALL;
    const int cinematic = atomic_load(&post->cinematic);
    atomic_store(&post->cinematic, 0);
    const int count = post_art_quads(post, quads, 512);
    const int buttons_total = 2 + post->ray_art;
    const float *up = POST_CHARA_RECTS[buttons_total == 3 ? 0 : 2], *lit = POST_CHARA_RECTS[buttons_total == 3 ? 1 : 3];
    int buttons = 0, over = 0, icons = 0;
    for (int index = 0; index < count; index++) {
        const MessageQuad *quad = &quads[index];
        assert(quad->texture != SELECT_CARD_COUNT && quad->texture != SELECT_CARD_COUNT + 1);
        if (quad->texture != scan->texture) continue;
        const float x = (quad->corners[0][0] + quad->corners[1][0]) / 2;
        if (quad->uv[1] == 32 / POST_EFFECTS_SIZE) {
            assert(quad->uv[0] == up[0] / 512 || quad->uv[0] == lit[0] / 512);
            assert(quad->corners[0][0] >= 351 && quad->corners[1][0] <= 609);
            buttons++;
            if (quad->uv[0] == lit[0] / 512) over++, assert(x == 480 + up[2] * (1 - (buttons_total - 1) * .5f));
        }
        for (int character = 0; character < PLAYER_CHARACTERS; character++) {
            const float *icon = POST_CHARA_RECTS[POST_CHARA_ICON_ART + character - POST_CHARA_BUTTON_ART];
            const float center = 480 + up[2] * (character - (buttons_total - 1) * .5f);
            if (quad->uv[0] == icon[0] / 512 && quad->uv[1] == icon[1] / POST_EFFECTS_SIZE)
                icons++, assert(x == center && quad->mul[0] == (character == PLAYER_CALL ? 1 : .75f));
        }
    }
    assert(buttons == buttons_total && over == 1 && icons == buttons_total);
    post->characters = 1u;
    const int start_count = post_art_quads(post, quads, 512);
    int starts = 0;
    for (int index = 0; index < start_count; index++) {
        starts += quads[index].texture == SELECT_CARD_COUNT + 1;
        assert(quads[index].texture != scan->texture || quads[index].uv[1] != 32 / POST_EFFECTS_SIZE);
    }
    assert(starts == 1);
    atomic_store(&post->cinematic, cinematic);
    post->select.mode = SELECT_BROWSE;
}

/* With someone besides Beck available, left/right on the start row picks the character (no wrap) and Start goes
   straight to the stage; Ray needs her icon, and her stage cleared or the Unlock Ray cheat. */
static void character_menu_test(void) {
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    assert(player_characters(&g, 1, 0, 0) == 3u && player_characters(&g, 0, 1, 1) == 5u);
    assert(player_characters(&g, 0, 1, 0) == 1u && player_characters(&g, 0, 0, 1) == 1u);
    g.unlock_ray = 1;
    assert(player_characters(&g, 0, 1, 0) == 5u && player_characters(&g, 0, 0, 0) == 1u);
    assert(player_stage_options(&g, 0) == 0 && player_stage_options(&g, 1) == STAGE_OPT_RAY);
    g.unlock_stages = 1;
    assert(player_stage_options(&g, 1) == (STAGE_OPT_RAY | STAGE_OPT_ALL));
    static PostTutorial post;
    memset(&post, 0, sizeof(post));
    atomic_store(&post.active, 1);
    post.hub = POST_STAGES;
    post.select.active = 1;
    post.select.mode = SELECT_ACTION;
    post.select.stage = 3;
    post.characters = 7u;
    post.ray_art = 1;
    post.character = PLAYER_BECK;
    const int steps[] = {1, 1, 1, -1}, expect[] = {PLAYER_CALL, PLAYER_RAY, PLAYER_RAY, PLAYER_CALL};
    for (int index = 0; index < 4; index++) {
        assert(post_navigation(&post, steps[index], 0, 0) == 0);
        assert(post_update(&post, 0, 0, 0, 0, 0, 0) == SELECT_EV_NONE && post.character == expect[index]);
    }
    /* on Explain left/right do nothing */
    post_update(&post, post_navigation(&post, 0, 1, 0), 0, 0, 0, 0, 0);
    assert(post.select.action == 1);
    post_update(&post, post_navigation(&post, 1, 0, 0), 0, 0, 0, 0, 0);
    assert(post.character == PLAYER_CALL);
    post_update(&post, post_navigation(&post, 0, -1, 0), 0, 0, 0, 0, 0);
    assert(post.select.action == 0);
    /* Start! starts at once (port choice: no "Are you sure ?") */
    assert(post_update(&post, 0, 1, 0, 0, 0, 0) == SELECT_EV_STAGE && !post.confirmation);
    assert(!atomic_load(&post.active) && post.character == PLAYER_CALL);
    /* Without her icon Ray is left out; a remembered character that is gone falls back to Beck. */
    atomic_store(&post.active, 1);
    post.ray_art = 0;
    post.character = PLAYER_RAY;
    post_update(&post, 0, 0, 0, 0, 0, 0);
    assert(post.character == PLAYER_BECK);
    for (int index = 0; index < 2; index++) post_update(&post, post_navigation(&post, 1, 0, 0), 0, 0, 0, 0, 0);
    assert(post.character == PLAYER_CALL);
    post.select.stage = 0;
    post.characters = 5u;
    assert(post_update(&post, 0, 1, 0, 0, 0, 0) == SELECT_EV_TUTORIAL && post.character == PLAYER_BECK);
}

/* Advice (MN9UISelectStage.GetAdviceEnable): opens with the stage of the Mighty Number who calls; up/down then cycles
   through three buttons and Advice plays its own pages. */
static void advice_test(void) {
    enum { ALWAYS = 99 };
    const int after[SELECT_STAGE_COUNT] = {-1, 6, 1, 7, 5, 2, 8, 4, 3, ALWAYS, ALWAYS, ALWAYS, -1};
    for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++) {
        const StageProgress none = {.cleared = 1}, all = {.cleared = 0x1fff};
        assert(stage_advice_available(&all, stage) == (after[stage] >= 0));
        assert(stage_advice_available(&none, stage) == (after[stage] == ALWAYS));
        if (after[stage] >= 0 && after[stage] < ALWAYS) {
            const StageProgress one = {.cleared = 1u | 1u << after[stage]};
            assert(stage_advice_available(&one, stage));
        }
    }
    assert(!stage_advice_available(&(StageProgress){.cleared = 0xfff}, -1));
    assert(!stage_advice_available(&(StageProgress){.cleared = 0xfff}, SELECT_STAGE_COUNT));
    const MessagePage explain = {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CONNECTION, "Beck", "Explain", NULL};
    const MessagePage advice[2] = {{MSG_CHARA_BOSS, 6, MSG_WINDOW_CONNECTION, "Avi", "Advice 1", NULL},
                                   {MSG_CHARA_BOSS, 6, MSG_WINDOW_CONNECTION, "Avi", "Advice 2", NULL}};
    SelectStage stages[SELECT_STAGE_COUNT];
    for (int index = 0; index < SELECT_STAGE_COUNT; index++)
        stages[index] = (SelectStage){"Stage", &explain, 1, advice, 2};
    StageSelect select = {0};
    stage_select_open(&select, NULL);
    stage_select_progress(&select, &(StageProgress){.cleared = 1u | 1u << 6});
    assert(select.advice == (1u << 1 | 7u << 9));
    select.stage = 2;
    stage_select_update(&select, stages, NULL, 0, 1, 0, 0);
    assert(select.mode == SELECT_ACTION && !stage_select_advice(&select, stages));
    stage_select_update(&select, stages, NULL, -1, 0, 0, 0);
    assert(select.action == 1);
    stage_select_update(&select, stages, NULL, 0, 0, 1, 0);
    select.stage = 1;
    stage_select_update(&select, stages, NULL, 0, 1, 0, .5f);
    assert(select.mode == SELECT_ACTION && select.action == 0 && select.focus_time == 0);
    assert(stage_select_advice(&select, stages));
    stage_select_update(&select, stages, NULL, 0, 0, 0, .5f);
    assert(select.focus_time == .5f);
    stage_select_update(&select, stages, NULL, -1, 0, 0, 0);
    assert(select.action == 2 && select.focus_time == 0);
    stage_select_update(&select, stages, NULL, 1, 0, 0, 0);
    assert(select.action == 0);
    stage_select_update(&select, stages, NULL, 1, 0, 0, 0);
    stage_select_update(&select, stages, NULL, 1, 0, 0, 0);
    assert(select.action == 2);
    stage_select_update(&select, stages, NULL, 0, 1, 0, 0);
    assert(select.mode == SELECT_EXPLAIN && select.message.pages == advice && select.message.last == 1);
    stage_select_update(&select, stages, NULL, 0, 0, 1, 0);
    assert(select.mode == SELECT_ACTION && select.action == 2);
    stages[1].advice_count = 0;
    assert(!stage_select_advice(&select, stages));
    /* The glow pulses .5 -> .1 -> .5 once a second. */
    assert(post_button_pulse(0) == 1 && post_button_pulse(.2f) == 1 && post_button_pulse(.99f) == 1);
    assert(post_button_pulse(28.5f / 60) == 0 && fabsf(post_button_pulse(21.0f / 60) - .5f) < .01f);
    assert(fabsf(post_button_pulse(1 + 37.0f / 60) - .5f) < .01f);
}

/* Holding a direction repeats after 30 frames, then every 15; the glow follows StartSelectEff. */
static void repeat_glow_test(void) {
    StageSelect select = {0};
    stage_select_open(&select, NULL);
    const float frame = 1.0f / 60;
    assert(stage_select_repeat(&select, 1, 1, frame) == 1);
    int moves = 0, at[8] = {0};
    for (int tick = 1; tick <= 75; tick++)
        if (stage_select_repeat(&select, 0, 1, frame)) at[moves++] = tick;
    assert(moves == 4 && at[0] == 30 && at[1] == 45 && at[2] == 60 && at[3] == 75);
    assert(stage_select_repeat(&select, 0, -1, frame) == 0);
    for (int tick = 1; tick < 30; tick++) assert(!stage_select_repeat(&select, 0, -1, frame));
    assert(stage_select_repeat(&select, 0, -1, frame) == -1);
    assert(stage_select_repeat(&select, 0, 0, frame) == 0 && select.hold_time == 0);
    /* A new press restarts the 30-frame wait. */
    assert(stage_select_repeat(&select, -1, -1, frame) == -1);
    for (int tick = 1; tick < 30; tick++) assert(!stage_select_repeat(&select, 0, -1, frame));

    stage_select_progress(&select, &(StageProgress){.cleared = 0x1f});
    select.glow_time = 0;
    const int first = select.stage;
    assert(stage_select_glow(&select, first) == 0);
    select.glow_time = 2.5f / 60;
    assert(fabsf(stage_select_glow(&select, first) - .5f) < .001f);
    select.glow_time = 8.0f / 60;
    assert(stage_select_glow(&select, first) == 1);
    select.glow_time = 25.0f / 60;
    assert(fabsf(stage_select_glow(&select, first) - .625f) < .001f);
    select.glow_time = 40.0f / 60;
    assert(fabsf(stage_select_glow(&select, first) - .25f) < .001f);
    select.glow_time = 70.0f / 60 + 5.0f / 60;
    assert(stage_select_glow(&select, first) == 1);
    select.glow_time = 25.0f / 60;
    const int next = stage_select_at(&select, 1);
    assert(next >= 0 && stage_select_glow(&select, next) == 0);
    stage_select_move(&select, next);
    assert(select.glow_prev == first && fabsf(select.glow_from - .625f) < .001f);
    select.glow_time = 2.5f / 60;
    assert(fabsf(stage_select_glow(&select, first) - .3125f) < .001f);
    assert(fabsf(stage_select_glow(&select, next) - .5f) < .001f);
    select.glow_time = 5.0f / 60;
    assert(stage_select_glow(&select, first) == 0);
}

static void hub_performance_test(void) {
    const StageProgress saved = {.cleared = 3, .beck_cleared = 1, .call_cleared = 2, .score = {123, 456}};
    for (int rate = 30; rate <= 120; rate *= 2) {
        PostTutorial post = {.loaded = 1, .progress = saved, .character = PLAYER_CALL, .characters = 7};
        post.select.options = STAGE_OPT_RAY;
        atomic_store(&post.active, 1);
        PerfHub hub;
        PerfTest test;
        perf_hub_start(&hub, &test, &post);
        unsigned views = 0, cards = 0;
        int reversals = 0, previous_direction = 0, action = 0, lines = 0;
        for (int tick = 0; tick < rate * 700 && test.active; tick++) {
            const int scene = test.zones[test.zone].scene;
            const int previous_stage = post.select.stage;
            const float previous_time = post.lab.map_time;
            const int same_variant = hub.zone == test.zone && hub.variant == test.variant;
            assert(perf_hub_update(&hub, &test, &post, 1.0f / rate, 0) == SELECT_EV_NONE);
            assert(atomic_load(&post.active) && !atomic_load(&post.cinematic) && !atomic_load(&post.paused));
            assert(post.select.count == 12 && !(post.select.options & STAGE_OPT_RAY));
            assert(!post.save_pending && !post.confirmation && !post.ex.open);
            if (same_variant) assert(post.lab.map_time > previous_time);
            if (scene == PERF_HUB_CALL) assert(post.hub == POST_OPTIONS && post.lab.hub_position == -1);
            if (scene == PERF_HUB_MAP) assert(post.hub == POST_MAP && post.lab.hub_position == 0);
            if (scene == PERF_HUB_WHITE) assert(post.hub == POST_EX && post.lab.hub_position == 1);
            if (scene == PERF_HUB_PAN) views |= 1u << post.hub;
            if (scene == PERF_HUB_SCROLL) cards |= 1u << post.select.stage;
            if (scene == PERF_HUB_RAPID && same_variant && previous_stage != post.select.stage) {
                const int direction = post.select.stage > previous_stage ? 1 : -1;
                reversals += previous_direction && direction != previous_direction;
                previous_direction = direction;
                assert(stage_select_moving(&post.select));
            }
            if (scene == PERF_HUB_ACTIONS) action |= 1 << post.select.mode;
            PerfTestOut out;
            perf_test_frame(&test, &(PerfTestFrame){.frame_ms = 1000.0f / rate}, 1.0f / rate, &out);
            lines += out.line != NULL;
        }
        assert(!test.active && lines == 40 && views == 7 && cards == 0xfff && reversals > 100 && action == 3);
        perf_hub_restore(&hub, &post);
        assert(!memcmp(&post.progress, &saved, sizeof(saved)));
        assert(post.select.options == STAGE_OPT_RAY && post.characters == 7 && post.character == PLAYER_CALL);
        assert(post.hub == POST_MAP);
        /* An early abort restores the same state, not the benchmark's completed-card fixture. */
        perf_hub_start(&hub, &test, &post);
        assert(perf_hub_update(&hub, &test, &post, .1f, 0) == SELECT_EV_NONE);
        perf_hub_restore(&hub, &post);
        assert(!memcmp(&post.progress, &saved, sizeof(saved)) && post.select.options == STAGE_OPT_RAY);
    }
}

static void call_hub_test(void) {
    const uint32_t mighty = 0x1feu, prison = 1u << STAGE_PRISON, factory = 1u << STAGE_ROBOT_FACTORY;
    assert(!post_lab_call_absent(mighty));
    assert(!post_lab_call_absent((mighty ^ 2u) | prison));
    assert(post_lab_call_absent(mighty | prison) && post_lab_call_absent(mighty | factory));
    assert(!post_lab_call_absent(mighty | prison | factory));
    PostTutorial post = {.hub = POST_MAP, .lab.hub_elapsed = .4f};
    atomic_store(&post.active, 1);
    post_turn(&post, -1);
    assert(post.hub == POST_OPTIONS && !post.lab.hub_call_response);
    post_update(&post, 0, 0, 0, 0, .2f, 0);
    assert(!post.lab.hub_call_response);
    post_update(&post, 0, 0, 0, 0, .21f, 0);
    assert(post.lab.hub_call_response && post.lab.hub_call_since == post.lab.map_time);
    post_turn(&post, 1);
    post_update(&post, 0, 0, 0, 0, .2f, 0);
    assert(post.lab.hub_call_response);
    post_update(&post, 0, 0, 0, 0, .21f, 0);
    assert(!post.lab.hub_call_response && post.lab.hub_call_since == post.lab.map_time);
}

int main(int argc, char **argv) {
    assert(argc > 1);
    call_hub_test();
    card_occluder_test();
    hub_performance_test();
    ex_button_label_test(argv[1]);
    character_menu_test();
    repeat_glow_test();
    /* Solo challenges open with stage clears (MN9ContentsOpenManager). */
    assert(ex_challenges_unlocked(&(StageProgress){0}) == 0);
    assert(ex_challenges_unlocked(&(StageProgress){.cleared = 1}) == 0x3f);
    assert(ex_challenges_unlocked(&(StageProgress){.cleared = 2}) == (1ull << 6 | 1ull << 14));
    assert(ex_challenges_unlocked(&(StageProgress){.cleared = 0x100}) == (1ull << 13 | 1ull << 21));
    assert(ex_challenges_unlocked(&(StageProgress){.cleared = 0x1fe}) == (0xffull << 6 | 0xffull << 14 | 0x1ffull << 23));
    assert(ex_challenges_unlocked(&(StageProgress){.cleared = 0x200}) == 1ull << 32);
    assert(ex_challenges_unlocked(&(StageProgress){.cleared = 0x600}) == (1ull << 22 | 3ull << 32));
    assert(ex_challenges_unlocked(&(StageProgress){.cleared = 0x800}) == 3ull << 34);
    assert(ex_challenges_unlocked(&(StageProgress){.cleared = 0xfff}) == (1ull << 36) - 1);
    /* Unlocks add up over the save files and stay; what a file opens needs its own clears (two half-finished files
       don't open the time attacks). */
    {
        ChallengeRecords shared = {0};
        assert(post_ex_unlock(&shared, &(StageProgress){.cleared = 0x1f}) && !post_ex_unlock(&shared, &(StageProgress){.cleared = 1}));
        assert(post_ex_unlock(&shared, &(StageProgress){.cleared = 0x1e1}));
        assert(shared.opened == (0x3full | 0xffull << 6 | 0xffull << 14) && !shared.boss_rush_open);
        assert(post_ex_unlock(&shared, &(StageProgress){.cleared = 0xfff}) && shared.boss_rush_open);
        assert(!post_ex_unlock(&shared, &(StageProgress){0}) && shared.opened == (1ull << 36) - 1);
    }
    StageProgress progress = {0};
    assert(stage_progress_next(&progress, 0) == 0);
    assert(!stage_progress_available(&progress, STAGE_RAY, STAGE_OPT_RAY));
    stage_progress_complete(&progress, 0, 21600, 10);
    assert(stage_progress_next(&progress, 0) == 1);
    assert(!stage_progress_available(&progress, 9, 0));
    assert(!stage_progress_available(&progress, 10, 0));
    assert(!stage_progress_available(&progress, 11, 0));
    /* The Ray stage opens with the City, only with its files; the cheat opens everything else. */
    assert(!stage_progress_available(&progress, STAGE_RAY, 0));
    assert(stage_progress_available(&progress, STAGE_RAY, STAGE_OPT_RAY));
    for (int stage = 0; stage < SELECT_CARD_COUNT; stage++)
        assert(stage_progress_available(&(StageProgress){0}, stage, STAGE_OPT_ALL));
    assert(!stage_progress_available(&(StageProgress){0}, STAGE_RAY, STAGE_OPT_ALL));
    assert(stage_progress_available(&(StageProgress){0}, STAGE_RAY, STAGE_OPT_ALL | STAGE_OPT_RAY));
    stage_progress_complete(&progress, 0, 100, 13);
    assert(progress.score[0] == 21600 && progress.rank[0] == 10);
    for (int stage = 1; stage <= 8; stage++) stage_progress_complete(&progress, stage, 1000, 13);
    assert(stage_progress_available(&progress, 9, 0) && stage_progress_available(&progress, 10, 0));
    assert(!stage_progress_available(&progress, 11, 0));
    stage_progress_complete(&progress, 9, 2000, 13);
    assert(!stage_progress_available(&progress, 11, 0));
    stage_progress_complete(&progress, 10, 2000, 13);
    assert(stage_progress_available(&progress, 11, 0) && stage_progress_next(&progress, 0) == 11);
    stage_progress_complete(&progress, STAGE_RAY, 3000, 5);
    assert(progress.score[STAGE_RAY] == 3000 && progress.rank[STAGE_RAY] == 5);
    const MessagePage page = {MSG_CHARA_PLAYER, 2, MSG_WINDOW_CONNECTION, "Call", "Highway briefing", NULL};
    SelectStage stages[SELECT_STAGE_COUNT];
    for (int index = 0; index < SELECT_STAGE_COUNT; index++) stages[index] = (SelectStage){"Stage", &page, 1, NULL, 0};
    StageSelect select = {0};
    stage_select_open(&select, NULL);
    assert(select.stage == 1 && select.count == 9);
    select.stage = 0;
    stage_select_update(&select, stages, NULL, -1, 0, 0, 0);
        assert(select.stage == 0 && !stage_select_moving(&select));
        assert(stage_select_at(&select, -1) == -1);
        select.stage = 8;
    stage_select_update(&select, stages, NULL, 1, 0, 0, 0);
        assert(select.stage == 8 && !stage_select_moving(&select));
        assert(stage_select_at(&select, 1) == -1);
        select.stage = 1;
        stage_select_update(&select, stages, NULL, 0, 0, 0, .25f);
        assert(select.info_alpha[1] == 1);
        stage_select_update(&select, stages, NULL, 1, 0, 0, .1f);
        assert(select.stage == 2 && fabsf(select.info_alpha[1] - .6f) < .001f &&
            fabsf(select.info_alpha[2] - .4f) < .001f);
        stage_select_update(&select, stages, NULL, 0, 0, 0, .25f);
        assert(select.info_alpha[1] == 0 && select.info_alpha[2] == 1);
        stage_select_open(&select, NULL);
        select.stage = 0;
    stage_select_update(&select, stages, NULL, 1, 1, 0, 0);
    assert(select.stage == 1 && select.mode == SELECT_ACTION && select.action == 0);
    stage_select_update(&select, stages, NULL, 1, 1, 0, 0);  /* Start -> Explain */
    assert(select.mode == SELECT_EXPLAIN);
    stage_select_update(&select, stages, NULL, 1, 1, 0, 0.5f);
    assert(select.stage == 1 && message_active(&select.message));
    for (int frame = 0; frame < 240; frame++) stage_select_update(&select, stages, NULL, 0, 0, 0, 1.0f / 60.0f);
    assert(select.mode == SELECT_EXPLAIN);
    stage_select_update(&select, stages, NULL, 0, 1, 0, 0);
    assert(select.mode == SELECT_ACTION && select.stage == 1);
    stage_select_update(&select, stages, NULL, 0, 1, 0, 0);
    stage_select_update(&select, stages, NULL, 0, 0, 1, 0);
    assert(select.mode == SELECT_ACTION && !message_active(&select.message));
    stage_select_update(&select, stages, NULL, 1, 0, 0, 0);
    /* Every Mighty stage has a package now: Start on the Oil Platform starts it. */
    assert(stage_select_update(&select, stages, NULL, 0, 1, 0, 0) == SELECT_EV_STAGE && select.stage == 1);
    stage_select_update(&select, stages, NULL, 0, 0, 1, 0);
    stage_select_update(&select, stages, NULL, -1, 1, 0, 0);
    assert(stage_select_update(&select, stages, NULL, 0, 1, 0, 0) == SELECT_EV_TUTORIAL);
    /* Military Base starts as its own stage; Start is preselected for it. */
    stage_select_progress(&select, &(StageProgress){.cleared = 1});
    select.mode = SELECT_BROWSE;
    select.stage = STAGE_MILITARY_BASE;
    stage_select_update(&select, stages, NULL, 0, 1, 0, 0);
    assert(select.mode == SELECT_ACTION && select.action == 0);
    assert(stage_select_update(&select, stages, NULL, 0, 1, 0, 0) == SELECT_EV_STAGE &&
           select.stage == STAGE_MILITARY_BASE);
    advice_test();
    if (argc >= 6) assets_test(argc, argv);
    puts("stage_select: ok");
    return 0;
}