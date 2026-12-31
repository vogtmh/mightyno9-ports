#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include "laboratory.h"
#include "material_fx.h"

static void credits_test(const char *root) {
    Laboratory lab = {0};
    assert(lab_campaign_load(&lab, root, 30) == 0);
    PictureStory *story = &lab.picture;
    assert(story->credit_row_count > 100000 && story->credit_block_count == 9 && story->credit_font_count == 3);
    assert(story->credit_speeds && story->credit_fonts[0].count > 95 && audio_find_music(&lab.music, "laboratory") >= 0);
    assert(lab.mixer.music_bank == &lab.music);
    lab_start(&lab);
    assert(story->skip && !lab_update(&lab, 0) && story->time == 0);
    assert(start_effect_release_pixels(&story->art) == 0);
    /* Scroll and time are inverse across the per-block speeds; the roll ends after the last block. */
    for (unsigned block = 0; block < story->credit_block_count; block++) {
        const float end = story->credit_ends[block];
        assert(fabsf(picture_credit_scroll(story, picture_credit_time(story, end - 10)) - (end - 10)) < .5f);
    }
    assert(picture_credit_time(story, story->credit_ends[story->credit_block_count - 1] + 544) < story->duration);
    /* One backer per line: the number right-aligned left of the centre, the name left-aligned right of it. */
    unsigned numbers = 0, names = 0;
    for (unsigned index = 0; index < story->credit_row_count; index++) {
        const CreditRow *row = &story->credit_rows[index];
        const unsigned align = (row->font >> 8) & 0xff;
        if (align == CREDIT_ALIGN_RIGHT) assert(row->x < 480), numbers++;
        if (align == CREDIT_ALIGN_LEFT) assert(row->x > 480), names++;
    }
    assert(numbers > 60000 && names > 60000);
    unsigned total = 0, largest = 0;
    for (unsigned block = 0; block < story->credit_block_count; block++) {
        story->time = picture_credit_time(story, (block ? story->credit_ends[block - 1] : 0) + 300);
        unsigned row = UINT32_MAX, letter = 0, drawn = 0;
        MessageQuad quads[64];
        int count, batches = 0;
        while ((count = picture_credit_quads(story, quads, 64, &row, &letter)) > 0) {
            assert(++batches < 256);
            drawn += (unsigned)count;
            for (int index = 0; index < count; index++) {
                assert(quads[index].texture >= 0 && (unsigned)quads[index].texture < story->art.texture_count);
                for (int corner = 0; corner < 4; corner++) {
                    assert(picture_number(quads[index].corners[corner][0], 0, 960));
                    assert(picture_number(quads[index].corners[corner][1], -256, 800));
                    assert(picture_number(quads[index].uv[corner], 0, 1));
                }
            }
        }
        assert(drawn);
        total += drawn;
        if (drawn > largest) largest = drawn;
    }
    assert(total > 1000 && largest > 256);
    /* Skip to the next part: one block at a time, then the end. */
    story->time = 0;
    unsigned skips = 0;
    while (!picture_credit_next(story)) {
        assert(fabsf(picture_credit_scroll(story, story->time) - story->credit_ends[skips]) < 1);
        assert(++skips < story->credit_block_count);
    }
    assert(skips == story->credit_block_count - 1);
    story->time = story->duration - 1;
    assert(lab_update(&lab, 1));
    uint32_t *units = (uint32_t *)story->credit_units;
    const uint32_t first = units[0];
    size_t size = 0;
    char path[512];
    snprintf(path, sizeof(path), "%s/story/30/scene.bin", root);
    uint8_t *original = file_read_all(path, &size);
    assert(original);
    free(original);
    units[0] = story->credit_fonts[0].count;
    assert(picture_credit_metadata(story, size) < 0);
    units[0] = first;
    assert(picture_credit_metadata(story, size) == 0);
    lab_free(&lab);
    assert(!lab.picture.data && !lab.picture.credit_rows && !lab.picture.art.blob);
}

/* AfterEv08: the staff roll's BGM starts with the pictures and plays on into the credits. */
static void ending_music_test(const char *root) {
    Laboratory lab = {0}, credits = {0};
    static int16_t pcm[1600];
    assert(lab_campaign_load(&lab, root, LAB_ENDING_PICTURES) == 0);
    lab_start(&lab);
    audio_mix(&lab.mixer, pcm, 800);
    const int music = lab.mixer.music_playing;
    assert(music >= 0 && lab.mixer.streams[0].active);
    for (int frame = 0; frame < 300; frame++) audio_mix(&lab.mixer, pcm, 800);
    const double played = lab.mixer.music_time;
    assert(played > 0);
    assert(lab_credits_follow(&lab, root) == 0 && lab.story_id == LAB_CREDITS && lab.picture.credit_rows);
    lab_start(&lab);
    audio_mix(&lab.mixer, pcm, 800);
    assert(lab.mixer.music_playing == music && lab.mixer.music_time > played);
    /* Only that handover carries it: a later start plays from the beginning, as do the title menu's credits. */
    lab_start(&lab);
    audio_mix(&lab.mixer, pcm, 800);
    assert(lab.mixer.music_time < played);
    assert(lab_credits_follow(&lab, root) < 0);
    lab_free(&lab);
    assert(lab_campaign_load(&credits, root, LAB_CREDITS) == 0);
    lab_start(&credits);
    audio_mix(&credits.mixer, pcm, 800);
    assert(credits.mixer.music_playing >= 0);
    lab_free(&credits);
}

static void picture_test(const char *root) {
    char path[512];
    const int events[] = {10, 11, 20, 21, 22, 23, 24, 25, 26};
    snprintf(path, sizeof(path), "%s/dlc/ray/ray.bin", root);
    const int ray = access(path, R_OK) == 0;
    for (unsigned index = 0; index < sizeof(events) / sizeof(events[0]); index++) {
        if (events[index] >= 20 && !ray) continue;
        Laboratory lab = {0};
        assert(lab_campaign_load(&lab, root, events[index]) == 0);
        PictureStory *picture = &lab.picture;
        assert(picture->art.frame_count && picture->art.quad_count && picture->art.texture_count);
        assert(picture->page_count < 32);
        int music = 0;
        for (unsigned event = 0; event < picture->event_count; event++) {
            const PictureEvent *item = &picture->events[event];
            if (item->operation >= 2) continue;
            if (!strcmp(item->cue, "laboratory")) music = 1;
            else assert(audio_find_cue(&lab.bank, item->cue) >= 0);
        }
        /* Ray picture stories: the BGM is music, intro then loop, from the music bank. */
        assert(music == (events[index] >= 20));
        if (music) assert(audio_find_music(&lab.music, "laboratory") >= 0 && lab.music.music[0].track_count >= 2);
        lab_start(&lab);
        assert(!lab_update(&lab, 0) && picture->time == 0);
        int finished = 0;
        unsigned seen = 0, drawn = 0;
        const int maximum = events[index] == 10 ? 120 : 54000;
        for (int frame = 0; frame < maximum && !finished; frame++) {
            finished = lab_update(&lab, 1.0f / 60.0f);
            audio_mix(&lab.mixer, (int16_t[1600]){0}, 800);
            assert(picture_number(lab_fade(&lab), 0, 1));
            assert(!lab_feed_active(&lab));  /* no actors are loaded to draw into it */
            MessageQuad quads[64];
            const int count = picture_quads(picture, quads, 64);
            drawn += count > 0;
            for (int quad = 0; quad < count; quad++)
                assert(quads[quad].texture >= 0 && (unsigned)quads[quad].texture < picture->art.texture_count);
            if (message_active(&lab.message)) {
                assert(lab.message.page >= 0 && (unsigned)lab.message.page < picture->page_count);
                seen |= 1u << lab.message.page;
            }
        }
        assert(drawn && seen == (1u << picture->page_count) - 1);
        assert(events[index] == 10 ? !finished && picture->duration == 0 : finished);
        lab_free(&lab);
        assert(!lab.picture.data && !lab.picture.art.blob);
    }
}

static void campaign_test(const char *root) {
    char path[512], error[256];
    for (int event = 1; event <= 9; event++) {
        Laboratory story = {0};
        assert(lab_campaign_load(&story, root, event) == 0);
        assert(story.story_id == event && story.story_count && story.story_count <= LAB_STORY_PAGES);
        assert(story.scripted && audio_find_music(&story.tracks[0], "laboratory") == 0);
        assert(audio_find_music(&story.bank, "laboratory") < 0);
        /* AfterEv01 plays in the native lab room, the others in their own scene rooms. */
        assert(lab_native_room(&story) == (event == 1));
        assert(!lab_remote(&story));
        snprintf(path, sizeof(path), "%s/%s", root, lab_room_file(&story));
        Level room;
        assert(level_load(&room, path, error, sizeof(error)) == 0);
        assert(room.vertex_count && room.batch_count);
        /* Every mesh prop the script hides or destroys is a mover of the room. */
        for (uint32_t prop = 0; prop < story.script.prop_count; prop++)
            if (story.script.props[prop].kind == 0 && event != 1) assert(level_mover_find(&room, story.script.props[prop].name) >= 0);
        lab_start(&story);
        for (int actor = 0; actor < LAB_ACTORS; actor++) {
            if (!story.script.defs[actor].present) continue;
            char name[64];
            lab_model_file(&story, actor, name, sizeof(name));
            snprintf(path, sizeof(path), "%s/%s", root, name);
            Character character;
            assert(character_load(&character, path, error, sizeof(error)) == 0);
            LevelVertex *vertices = malloc(character.vertex_count * sizeof(*vertices));
            assert(vertices);
            const StoryActorDef *def = &story.script.defs[actor];
            for (uint32_t k = 0; k < def->action_count; k++) {
                const StoryAction *action = &story.script.actions[def->action_first + k];
                for (uint32_t s = 0; s < action->seg_count; s++)
                    assert(character_clip(&character, story.script.segs[action->seg_first + s].clip) >= 0);
            }
            Camera camera = {0};
            View view;
            camera_view_fov(&camera, &view, lab_camera(&story, &camera));
            for (int entry = 0; entry < 16; entry++) assert(isfinite(view.matrix[entry]));
            lab_actor_pose(&story, actor, &character, camera.pos, vertices);
            for (uint32_t vertex = 0; vertex < character.vertex_count; vertex++)
                for (int axis = 0; axis < 3; axis++) assert(isfinite(vertices[vertex].pos[axis]));
            free(vertices);
            character_free(&character);
        }
        if (event == 2) {
            size_t size = 0;
            snprintf(path, sizeof(path), "%s/story/02/scene.bin", root);
            uint8_t *data = file_read_all(path, &size);
            assert(data);
            char temporary[] = "/tmp/mn9-story-testXXXXXX";
            int descriptor = mkstemp(temporary);
            assert(descriptor >= 0);
            FILE *file = fdopen(descriptor, "wb");
            assert(file);
            data[8] = '/';
            assert(fwrite(data, 1, size, file) == size);
            assert(fclose(file) == 0);
            const uint8_t *previous_script = story.script.data;
            assert(lab_story_load(&story, temporary, 3) < 0);
            assert(story.script.data == previous_script && story.story_id == 2);
            assert(unlink(temporary) == 0);
            free(data);
        }
        lab_start(&story);
        unsigned seen = 0, feed = 0, overlay = 0, overlay_talk = 0, props_hidden = 0;
        int finished = 0, track_bgm = 0, destroyed = 0;
        for (int frame = 0; frame < 36000 && !finished; frame++) {
            finished = lab_update(&story, 1.0f / 60.0f);
            audio_mix(&story.mixer, (int16_t[1600]){0}, 800);
            for (int k = 0; k < STORY_TRACKS; k++)
                track_bgm |= story.mixer.music_bank == &story.tracks[k] && story.mixer.streams[0].active;
            feed |= 1u << lab_feed_active(&story);
            overlay |= 1u << lab_overlay_active(&story);
            overlay_talk |= lab_overlay_active(&story) && message_active(&story.message);
            assert(picture_number(lab_fade(&story), 0, 1));
            for (uint32_t prop = 0; prop < story.script.prop_count; prop++) {
                props_hidden |= !story_prop_shown(&story.script, (int)prop);
                destroyed |= story.script.prop_destroyed[prop];
            }
            if (!message_active(&story.message)) continue;
            const int page = story.message.page;
            assert(page >= 0 && (unsigned)page < story.story_count);
            seen |= 1u << page;
            assert(message_cue_duration(&story.bank, audio_find_cue(&story.bank, story.story_pages[page].cue)) > 0);
        }
        assert(story.story_count < 32 && finished && seen == (1u << story.story_count) - 1);
        assert(track_bgm && !story.map_started);
        /* AfterEv01: Seijiro's feed only while the remote screen is shown, which SubSeq_SetTark2 destroys;
           AfterEv06: Graham's on the big screen. */
        assert(feed == (event == 1 || event == 6 ? 3u : 1u));
        if (event == 1) assert(destroyed && story.script.defs[7].present);
        /* AfterEv04 hides its papers, AfterEv06 its big screen; SelectEv01 holds PictureDemo02 before the talk. */
        if (event == 4 || event == 6) assert(props_hidden);
        assert(overlay == (event == 9 ? 3u : 1u) && !overlay_talk);
        lab_free(&story);
        assert(!story.scripted && !story.story_count);
    }
}

static void hub_culling_test(Laboratory *lab, const Character actors[LAB_ACTORS]) {
    unsigned visible = 0, culled = 0;
    for (int actor = 0; actor < LAB_ACTORS; actor++) {
        if (!lab_actor_visible(lab, actor)) continue;
        const Character *character = &actors[actor];
        float lower[3] = {INFINITY, INFINITY, INFINITY}, upper[3] = {-INFINITY, -INFINITY, -INFINITY};
        for (uint32_t vertex = 0; vertex < character->vertex_count; vertex++)
            for (int axis = 0; axis < 3; axis++) {
                lower[axis] = fminf(lower[axis], character->vertices[vertex].pos[axis]);
                upper[axis] = fmaxf(upper[axis], character->vertices[vertex].pos[axis]);
            }
        float sphere[4];
        for (int axis = 0; axis < 3; axis++) sphere[axis] = .5f * (lower[axis] + upper[axis]);
        sphere[3] = hypotf(hypotf(upper[0] - lower[0], upper[1] - lower[1]), upper[2] - lower[2]);
        for (int step = -4; step <= 4; step++)
            for (int zoom = 0; zoom <= 1; zoom++) {
                lab->hub_position = step * .25f;
                lab->select_zoom = (float)zoom;
                Camera camera = {0};
                View view;
                camera_view_fov(&camera, &view, lab_camera(lab, &camera));
                float expected_skin[256][12], expected_model[12], expected_face[2];
                assert(lab_actor_skin(lab, actor, character, expected_skin, expected_model, expected_face));
                assert(!memcmp(expected_model, lab->hub_models[actor], sizeof(expected_model)));
                float center[3];
                const float *m = expected_model;
                for (int axis = 0; axis < 3; axis++)
                    center[axis] = sphere[0] * m[axis] + sphere[1] * m[3 + axis] +
                                   sphere[2] * m[6 + axis] + m[9 + axis];
                const float scale = fmaxf(fmaxf(hypotf(hypotf(m[0], m[1]), m[2]),
                                              hypotf(hypotf(m[3], m[4]), m[5])),
                                         hypotf(hypotf(m[6], m[7]), m[8]));
                const int expected = view_visible(&view, &camera, center, sphere[3] * scale);
                float skin[256][12], model[12], face[2];
                skin[0][0] = 12345;
                assert(lab_actor_skin_visible(lab, actor, character, sphere, &view, &camera, skin, model, face) == expected);
                if (expected) {
                    visible++;
                    assert(!memcmp(skin, expected_skin, character->bone_count * sizeof(*skin)));
                    assert(!memcmp(model, expected_model, sizeof(model)) && !memcmp(face, expected_face, sizeof(face)));
                } else {
                    culled++;
                    assert(skin[0][0] == 12345);
                }
            }
    }
    assert(visible && culled);
    lab->hub_position = lab->select_zoom = 0;
    /* Outside the hub, even an off-screen actor must still be posed. */
    lab->map_started = 0;
    Camera camera = {0};
    View view;
    camera_view_fov(&camera, &view, lab_camera(lab, &camera));
    float expected_skin[256][12], expected_model[12], expected_face[2];
    assert(lab_actor_skin(lab, 0, &actors[0], expected_skin, expected_model, expected_face));
    for (int axis = 0; axis < 3; axis++)
        camera.pos[axis] = expected_model[9 + axis] + view.forward[axis] * 10000;
    float skin[256][12], model[12], face[2];
    assert(!lab_actor_skin_visible(lab, 0, &actors[0], (const float[4]){0}, &view, &camera, skin, model, face));
    assert(!memcmp(skin, expected_skin, actors[0].bone_count * sizeof(*skin)));
    assert(!memcmp(model, expected_model, sizeof(model)) && !memcmp(face, expected_face, sizeof(face)));
    lab->map_started = 1;
}

int main(int argc, char **argv) {
    assert(fabsf(belt_scroll(1, BATCH_BELT) - .333f) < .00001f);
    assert(fabsf(belt_scroll(1, BATCH_BELT | (1u << 25)) - .1f) < .00001f);
    assert(fabsf(belt_scroll(1, BATCH_BELT | (2u << 25)) - .5f) < .00001f);
    assert(fabsf(belt_scroll(12.5f, BATCH_BELT | (1u << 25)) - .25f) < .00001f);
    assert(belt_scroll(2, BATCH_BELT | (2u << 25)) == 0);
    if (argc != 2 && argc != 3) return 0;
    credits_test(argv[1]);
    ending_music_test(argv[1]);
    picture_test(argv[1]);
    campaign_test(argv[1]);
    char scene[512], path[512], error[256];
    snprintf(scene, sizeof(scene), "%s/lab-scene.bin", argv[1]);
    Laboratory lab;
    assert(lab_load(&lab, scene, NULL) == 0);
    Level room;
    snprintf(path, sizeof(path), "%s/laboratory.bin", argv[1]);
    assert(level_load(&room, path, error, sizeof(error)) == 0);
    if (argc == 3) {
        Level standard;
        snprintf(path, sizeof(path), "%s/laboratory.bin", argv[2]);
        assert(level_load(&standard, path, error, sizeof(error)) == 0);
        assert(standard.batch_count == room.batch_count);
        for (uint32_t batch = 0; batch < room.batch_count; batch++) {
            const LevelBatch *a = &standard.batches[batch], *b = &room.batches[batch];
            if (!(a->flags & LAB_SCREEN_MAP)) continue;
            assert(a->flags == b->flags && a->vertex_count == b->vertex_count);
            assert(!memcmp(standard.vertices + a->first_vertex, room.vertices + b->first_vertex,
                           (size_t)a->vertex_count * sizeof(LevelVertex)));
        }
        level_free(&standard);
    }
    for (uint32_t index = 0; index < room.texture_count; index++) {
        const LevelTexture *texture = &room.textures[index];
        if (texture->format != TEX_DXT1 && texture->format != TEX_DXT5) continue;
        assert(texture->width >= 4 && !(texture->width & (texture->width - 1)));
        assert(texture->height >= 4 && !(texture->height & (texture->height - 1)));
    }
    unsigned feed_count = 0, map_count = 0, wall_count = 0, decal_count = 0, chair_batches = 0, other_hub_batches = 0;
    for (uint32_t batch = 0; batch < room.batch_count; batch++) {
        const LevelBatch *item = &room.batches[batch];
        lab.hub_call_patch = 1;
        if (lab_hub_chair_hidden(&lab, item->flags)) chair_batches++;
        else if (item->flags & LAB_HUB_ONLY) other_hub_batches++;
        lab.hub_call_patch = 0;
        feed_count += !!(item->flags & LAB_SCREEN_FEED);
        map_count += !!(item->flags & LAB_SCREEN_MAP);
        wall_count += !!(item->flags & LAB_SCREEN_WALL);
        decal_count += !!(item->flags & LAB_SCREEN_DECAL);
        if (item->flags & LAB_SCREEN_MAP) {
            const unsigned stage = (item->flags >> 20) & 15;
            for (unsigned cleared = 0; cleared < 4096; cleared++) {
                lab.cleared = cleared;
                const int offset = lab_map_texture_offset(&lab, item->flags, .75f);
                assert((uint32_t)item->diffuse + offset < room.texture_count);
                if (stage >= 1 && stage <= 8)
                    assert((offset == (item->flags & LAB_MAP_STILL ? 1 : LAB_MAP_FRAMES)) == !!(cleared & (1u << stage)));
            }
        }
        if (item->flags & (LAB_SCREEN_FEED | LAB_SCREEN_WALL | LAB_SCREEN_DECAL))
            assert(item->diffuse >= 0 && (uint32_t)item->diffuse + 2 < room.texture_count);
        if (item->flags & LAB_SCREEN_DECAL) {
            assert(!(item->flags & BATCH_BLENDED));
            float span = 0;
            const LevelVertex *origin = &room.vertices[item->first_vertex];
            for (uint32_t vertex = 0; vertex < item->vertex_count; vertex++)
                for (int axis = 0; axis < 2; axis++)
                    span += fabsf(room.vertices[item->first_vertex + vertex].uv1[axis] - origin->uv1[axis]);
            assert(span > .01f);
        }
        if (!(item->flags & LAB_SCREEN_FEED)) continue;
        assert(item->diffuse >= 0 && (uint32_t)item->diffuse < room.texture_count);
        float lower[2] = {INFINITY, INFINITY}, upper[2] = {-INFINITY, -INFINITY};
        for (uint32_t vertex = 0; vertex < item->vertex_count; vertex++)
            for (int axis = 0; axis < 2; axis++) {
                const float coordinate = room.vertices[item->first_vertex + vertex].uv1[axis];
                lower[axis] = fminf(lower[axis], coordinate);
                upper[axis] = fmaxf(upper[axis], coordinate);
            }
        assert(upper[0] - lower[0] > .5f && upper[1] - lower[1] > .5f);
        for (uint32_t other = 0; other < room.batch_count; other++)
            assert(room.batches[other].diffuse != item->diffuse || (room.batches[other].flags & LAB_SCREEN_FEED));
    }
    assert(feed_count && map_count == 20 && wall_count && decal_count);
    uint32_t *order = malloc(room.batch_count * sizeof(*order));
    assert(order);
    for (uint32_t index = 0; index < room.batch_count; index++) order[index] = room.batch_count - index - 1;
    lab_order_map_layers(room.batches, order, room.batch_count);
    int previous_diffuse = -1;
    for (uint32_t index = 0; index < room.batch_count; index++) {
        const LevelBatch *item = &room.batches[order[index]];
        if (!(item->flags & LAB_SCREEN_MAP)) {
            assert(order[index] == room.batch_count - index - 1);
            continue;
        }
        assert(item->diffuse > previous_diffuse);
        previous_diffuse = item->diffuse;
    }
    free(order);
    lab.cleared = 0;
    float first[4], later[4], repeat[4];
    lab_material_params(0, 0, first);
    lab_material_params(1, 0, later);
    lab_material_params(5, 0, repeat);
    assert(first[0] != later[0] && first[0] == repeat[0]);
    lab_material_params(0, 2, first);
    lab_material_params(2, 2, later);
    lab_material_params(4, 2, repeat);
    assert(first[2] > later[2] && fabsf(first[2] - repeat[2]) < .00001f);
    level_free(&room);
    assert(strstr(lab.pages[0].text, "Sanda, are you alright?"));
    assert(lab.cameras[6][5] == 20);
    assert(strstr(lab.pages[LAB_PAGES - 1].text, "choose your next target"));
    const int shots[LAB_PAGES] = {2, 4, 4, 3, 3, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 0, 0, 1, 1, 7};
    Character actors[LAB_ACTORS];
    for (int actor = 0; actor < LAB_ACTORS; actor++) {
        snprintf(path, sizeof(path), "%s/lab-%s.bin", argv[1], lab_actor_names[actor]);
        assert(character_load(&actors[actor], path, error, sizeof(error)) == 0);
    }
    /* The hub: the stage-select map page of the native room. */
    lab_start(&lab);
    lab.map_started = 1;
    hub_culling_test(&lab, actors);
    {
        const int page = lab_page(&lab);
        assert(page == LAB_PAGES - 1 && !lab_feed_active(&lab) && !lab_remote(&lab) && lab_native_room(&lab));
        Camera camera = {0};
        View view;
        camera_view_fov(&camera, &view, lab_camera(&lab, &camera));
        for (int axis = 0; axis < 3; axis++)
            assert(camera.pos[axis] == lab.cameras[shots[page]][axis] + (axis == 0 ? 125 : 0));
        for (int entry = 0; entry < 16; entry++) assert(isfinite(view.matrix[entry]));
        for (int actor = 0; actor < LAB_ACTORS; actor++) {
            assert(lab_actor_visible(&lab, actor) == (actor == 0 || actor == 1 || actor == 3 || actor >= 5));
            const Character *character = &actors[actor];
            LevelVertex *vertices = malloc(character->vertex_count * sizeof(*vertices));
            lab_actor_pose(&lab, actor, character, camera.pos, vertices);
            if (actor == 1) {
                float lower[3] = {INFINITY, INFINITY, INFINITY}, upper[3] = {-INFINITY, -INFINITY, -INFINITY};
                for (uint32_t vertex = 0; vertex < character->vertex_count; vertex++)
                    for (int axis = 0; axis < 3; axis++) {
                        lower[axis] = fminf(lower[axis], vertices[vertex].pos[axis]);
                        upper[axis] = fmaxf(upper[axis], vertices[vertex].pos[axis]);
                    }
                float center[3];
                for (int axis = 0; axis < 3; axis++) center[axis] = (lower[axis] + upper[axis]) * .5f;
                assert(view_visible(&view, &camera, center, 80));
            }
            for (uint32_t vertex = 0; vertex < character->vertex_count; vertex++)
                for (int axis = 0; axis < 3; axis++) assert(isfinite(vertices[vertex].pos[axis]));
            free(vertices);
        }
    }
    const Character *call = &actors[3];
    const int response = character_clip(call, "Pl02_LabResponse");
    assert(lab_actor_mirrored(&lab, 3) == (response < 0));
    if (response >= 0) {
        const float *model = lab.hub_models[3];
        const float yaw = (-20940 - 16384) * (6.2831853f / 65536);
        assert(fabsf(model[9] - 350.000244f) < .001f && fabsf(model[10] + 537.462769f) < .001f);
        assert(fabsf(model[11]) < .001f && fabsf(model[0] - cosf(yaw)) < .00001f);
        assert(fabsf(model[1] - sinf(yaw)) < .00001f && fabsf(model[4] - model[0]) < .00001f);
        lab.map_time = .73f;
        lab.hub_call_since = .25f;
        lab.hub_call_response = 1;
        float skin[256][12], expected[256][12], posed[12], face[2];
        const AnimLayer pose = {response, lab.map_time - lab.hub_call_since, 1};
        character_pose(call, &pose, &pose, 1, NULL, 0, 0, expected);
        assert(lab_actor_skin(&lab, 3, call, skin, posed, face));
        assert(!memcmp(skin, expected, call->bone_count * sizeof(*skin)));
        assert(!memcmp(posed, model, sizeof(posed)));
        lab.hub_call_response = 0;
        lab.hub_call_since = lab.map_time = 0;
    }
    if (chair_batches) {
        assert(other_hub_batches);
        Character patch;
        snprintf(path, sizeof(path), "%s/lab-patch-left.bin", argv[1]);
        assert(character_load(&patch, path, error, sizeof(error)) == 0);
        assert(character_clip(&patch, "Spt01_Stay") >= 0);
        const float *model = lab.hub_models[2];
        assert(fabsf(model[9] - 350.002136f) < .001f && fabsf(model[10] + 537.462769f) < .001f);
        assert(fabsf(model[11] + 5.6f) < .001f && fabsf(model[8] - .8f) < .00001f);
        assert(fabsf(model[0] + .5656854f) < .00001f && fabsf(model[1] - .5656854f) < .00001f);
        character_free(&patch);
    }
    const Character *white = &actors[0];
    const int sitting = character_clip(white, "Npc01_Sitting");
    const int stage = character_clip(white, "Npc01_StageSelect");
    assert(stage >= 0);
    const float *white_model = lab.hub_models[0];
    const float white_det = white_model[0] * white_model[4] - white_model[1] * white_model[3];
    assert(lab_actor_mirrored(&lab, 0) == (sitting < 0));
    if (sitting < 0) {
        assert(white_det < 0); /* Legacy export. */
    } else {
        assert(fabsf(white_det - 1) < .00001f);
        assert(fabsf(white_model[9] - 320.464386f) < .001f);
        assert(fabsf(white_model[10] - 834.857361f) < .001f);
        assert(fabsf(white_model[11] - 4.393219f) < .001f);
        const float yaw = (-14156 - 16384) * (6.2831853f / 65536);
        assert(fabsf(white_model[0] - cosf(yaw)) < .00001f);
        assert(fabsf(white_model[1] - sinf(yaw)) < .00001f);
        /* B, B->C, C, C->B, B: Kismet switches White's loop when the camera settles. */
        const int views[] = {0, 2, 2, 0, 0};
        const float from[] = {0, 0, 0, 1, 1};
        const float elapsed[] = {.4f, .2f, .4f, .2f, .4f};
        const int clips[] = {sitting, sitting, stage, stage, sitting};
        lab.map_time = .73f;
        for (int k = 0; k < 5; k++) {
            lab.hub_view = views[k];
            lab.hub_from = from[k];
            lab.hub_elapsed = elapsed[k];
            float skin[256][12], expected[256][12], model[12], face[2];
            const AnimLayer pose = {clips[k], lab.map_time, 1};
            character_pose(white, &pose, &pose, 1, NULL, 0, 0, expected);
            assert(lab_actor_skin(&lab, 0, white, skin, model, face));
            assert(!memcmp(skin, expected, white->bone_count * sizeof(*skin)));
        }
        lab.hub_from = lab.map_time = 0;
    }
    const Character *sanda = &actors[1];
    LevelVertex *first_pose = malloc(sanda->vertex_count * sizeof(*first_pose));
    LevelVertex *later_pose = malloc(sanda->vertex_count * sizeof(*later_pose));
    lab.map_time = 20;
    lab_actor_pose(&lab, 1, sanda, lab.cameras[7], first_pose);
    lab.map_time = 20.5f;
    lab_actor_pose(&lab, 1, sanda, lab.cameras[7], later_pose);
    float movement = 0;
    for (uint32_t vertex = 0; vertex < sanda->vertex_count; vertex++)
        for (int axis = 0; axis < 3; axis++)
            movement += fabsf(first_pose[vertex].pos[axis] - later_pose[vertex].pos[axis]);
    assert(movement > 1);
    free(first_pose);
    free(later_pose);
    for (int actor = 3; actor < LAB_ACTORS; actor++) {
        if (actor == 4) continue;
        const Character *character = &actors[actor];
        LevelVertex *open = malloc(character->vertex_count * sizeof(*open));
        LevelVertex *blink = malloc(character->vertex_count * sizeof(*blink));
        lab.map_time = 4;
        lab_actor_pose(&lab, actor, character, lab.cameras[7], open);
        lab.map_time = 4.2f;
        lab_actor_pose(&lab, actor, character, lab.cameras[7], blink);
        unsigned eyes = 0;
        float motion = 0;
        for (uint32_t section = 0; section < character->section_count; section++) {
            const CharSection *item = &character->sections[section];
            if (item->flags & CHAR_EYE) {
                eyes++;
                if (actor >= 5) {
                    assert(item->shade >= 0);
                    const LevelTexture *screen = &character->textures[item->diffuse];
                    assert(screen->format == TEX_RGBA8);
                    unsigned alpha_min = 255, alpha_max = 0;
                    unsigned colored = 0;
                    for (unsigned pixel = 0; pixel < (unsigned)screen->width * screen->height; pixel++) {
                        const unsigned alpha = screen->data[pixel * 4 + 3];
                        if (alpha < alpha_min) alpha_min = alpha;
                        if (alpha > alpha_max) alpha_max = alpha;
                        if (alpha < 160) {
                            const uint8_t *rgb = screen->data + pixel * 4;
                            const int absent = actor == 8 ? 2 : 0;
                            assert(rgb[absent] < rgb[1]);
                            colored++;
                        }
                    }
                    assert(alpha_min == 128 && alpha_max == 255 && colored > 0);
                    for (int channel = 0; channel < 3; channel++) assert(item->rim[channel] <= .10001f);
                    float dim[3], bright[3];
                    character_photon(item, 1.5f, dim);
                    character_photon(item, .5f, bright);
                    assert(bright[0] + bright[1] + bright[2] > dim[0] + dim[1] + dim[2]);
                }
            }
            for (uint32_t index = item->first; index < item->first + item->count; index++) {
                const uint32_t vertex = character->indices[index];
                const float change = actor == 3 && (item->flags & CHAR_EYE) ? -.125f : 0;
                assert(fabsf(blink[vertex].uv0[1] - open[vertex].uv0[1] - change) < .00001f);
                for (int axis = 0; axis < 3; axis++) motion += fabsf(blink[vertex].pos[axis] - open[vertex].pos[axis]);
            }
        }
        assert(eyes == 1);
        assert(actor >= 5 ? motion == 0 : motion > .01f);
        free(open);
        free(blink);
    }
    for (int actor = 0; actor < LAB_ACTORS; actor++) character_free(&actors[actor]);
    lab_free(&lab);
    assert(lab_load(&lab, "/nonexistent/lab", NULL) == -1);
    puts("laboratory: native cameras, poses, scripted scenes and the hub passed");
    return 0;
}