#ifndef MN9_LABORATORY_H
#define MN9_LABORATORY_H

#include "character.h"
#include "message_window.h"
#include "picture_story.h"
#include "story_script.h"
#include "viewer.h"

#define LAB_ACTORS 9
#define LAB_PAGES 20
#define LAB_SCREEN_FEED 2048
#define LAB_SCREEN_MAP 4096
#define LAB_SCREEN_WALL 8192
#define LAB_HUB_ONLY 16384
#define LAB_HUB_CHAIR (LAB_HUB_ONLY | (1u << 23))
#define LAB_STORY_ONLY 32768
#define LAB_SCREEN_DECAL 65536
#define LAB_SCREEN_RING 131072
#define LAB_MAP_FRAMES 36
#define LAB_MAP_STILL (1u << 18)
#define LAB_MAP_ANIMATED_CLEAR (1u << 19)

static inline int lab_map_frame(float time) { return (int)(fmodf(fmaxf(time, 0), 3) * 12) % LAB_MAP_FRAMES; }

static const char *const lab_actor_names[LAB_ACTORS] = {"white", "sanda", "seijiro", "call", "beck",
                                                     "helper0", "helper1", "helper2", "helper3"};

typedef struct {
    uint32_t group, kind, number;
    char name[64], text[512], cue[32];
} LabPage;

#define LAB_STORY_PAGES 128
#define LAB_ENDING_PICTURES 11
#define LAB_CREDITS 30

typedef struct {
    float cameras[8][6], placements[LAB_ACTORS][4], map_placement[4];
    float hub_models[LAB_ACTORS][12];
    LabPage records[LAB_PAGES];
    MessagePage pages[LAB_PAGES];
    MessagePlayer message;
    AudioBank bank;
    AudioBank music;  /* story/NN/music.bin (picture stories): the scene's BGM; may be empty */
    AudioBank tracks[STORY_TRACKS];  /* scripted scenes: their story/music/<cue>.bin files */
    AudioMixer mixer;
    float time, tail, map_time, hub_position, hub_from, hub_elapsed;
    float select_zoom;
    int loaded, started, map_started, hub_view;
    int hub_white_mirrored, hub_call_mirrored; /* Legacy hub assets. */
    int hub_call_patch, hub_call_response;
    float hub_call_since;
    uint32_t cleared;
    MessagePage story_pages[LAB_STORY_PAGES];
    unsigned story_count;
    int story_id, music_carries;  /* the BGM plays on from the previous scene */
    char story_room[64], story_models[LAB_ACTORS][64];
    PictureStory picture;
    PictureStory overlay;  /* SelectEv01: PictureDemo02, held over the room while the script shows it */
    StoryScript script;  /* scene.bin: the scene's own Kismet script drives cameras, actors and messages */
    int scripted;
} Laboratory;

static inline int lab_map_texture_offset(const Laboratory *lab, uint32_t flags, float time) {
    const unsigned stage = (flags >> 20) & 15;
    if (!stage) return 0;
    const int all_mighty = (lab->cleared & 0x1feu) == 0x1feu;
    const int alternate = stage <= 8 ? !!(lab->cleared & (1u << stage)) :
                          stage <= 10 ? all_mighty : all_mighty && !(lab->cleared & 0xe00u);
    const int frame = lab_map_frame(time);
    if (flags & LAB_MAP_STILL) return alternate;
    return alternate ? LAB_MAP_FRAMES + ((flags & LAB_MAP_ANIMATED_CLEAR) ? frame : 0) : frame;
}

static inline void lab_order_map_layers(const LevelBatch *batches, uint32_t *indices, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!(batches[indices[index]].flags & LAB_SCREEN_MAP)) continue;
        uint32_t position = index;
        for (uint32_t previous = index; previous > 0;) {
            previous--;
            if (!(batches[indices[previous]].flags & LAB_SCREEN_MAP)) continue;
            if (batches[indices[previous]].diffuse <= batches[indices[position]].diffuse) break;
            const uint32_t swap = indices[position];
            indices[position] = indices[previous];
            indices[previous] = swap;
            position = previous;
        }
    }
}

static inline void lab_audio_free(Laboratory *lab) {
    message_stop(&lab->message);
    audio_shutdown(&lab->mixer);
    audio_free(&lab->bank);
    audio_free(&lab->music);
    for (int k = 0; k < STORY_TRACKS; k++) audio_free(&lab->tracks[k]);
    audio_init(&lab->mixer, &lab->bank);
}

static inline void lab_free(Laboratory *lab) {
    lab_audio_free(lab);
    story_free(&lab->script);
    picture_free(&lab->picture);
    picture_free(&lab->overlay);
    memset(lab, 0, sizeof(*lab));
}

static inline int lab_story_load(Laboratory *lab, const char *path, int story_id) {
    StoryScript loaded;
    if (story_load(&loaded, path)) return -1;
    story_free(&lab->script);
    lab->script = loaded;
    lab->scripted = 1;
    lab->story_count = lab->script.page_count;
    lab->story_id = story_id;
    memcpy(lab->story_room, lab->script.room, sizeof(lab->story_room));
    memcpy(lab->story_models, lab->script.models, sizeof(lab->story_models));
    for (unsigned index = 0; index < lab->story_count; index++) {
        const StoryPage *page = &lab->script.pages[index];
        lab->story_pages[index] = (MessagePage){(int)page->kind, (int)page->number, MSG_WINDOW_CAPTION,
                                               page->name, page->text, page->cue};
    }
    return 0;
}

static inline const char *lab_room_file(const Laboratory *lab) {
    return lab->story_count ? lab->story_room : "laboratory.bin";
}

/* The native lab room (the hub, AfterEv01): its screen, wall and decal materials and the remote feed. */
static inline int lab_native_room(const Laboratory *lab) {
    return !strcmp(lab_room_file(lab), "laboratory.bin");
}

/* Rooms exported with the lab materials (laboratory.bin, the story rooms in Map_DemoLaboratory): wall screens. */
static inline int lab_room_materials(const Level *room) {
    for (uint32_t k = 0; k < room->batch_count; k++) if (room->batches[k].flags & LAB_SCREEN_WALL) return 1;
    return 0;
}

static inline void lab_model_file(const Laboratory *lab, int actor, char *path, size_t size) {
    if (lab->story_count && lab->story_models[actor][0]) snprintf(path, size, "%s", lab->story_models[actor]);
    else snprintf(path, size, "lab-%s.bin", lab_actor_names[actor]);
}

static inline int lab_load(Laboratory *lab, const char *scene_path, const char *audio_path) {
    memset(lab, 0, sizeof(*lab));
    size_t size;
    uint8_t *data = file_read_all(scene_path, &size);
    const uint32_t header[4] = {3, 8, LAB_ACTORS, LAB_PAGES};
    const size_t expected = 20 + sizeof(lab->cameras) + sizeof(lab->placements) + sizeof(lab->map_placement) +
                            sizeof(lab->hub_models) + sizeof(lab->records);
    if (!data) return -1;
    if (size != expected || memcmp(data, "MN9B", 4) || memcmp(data + 4, header, sizeof(header))) {
        free(data);
        return -1;
    }
    size_t offset = 20;
    memcpy(lab->cameras, data + offset, sizeof(lab->cameras));
    offset += sizeof(lab->cameras);
    memcpy(lab->placements, data + offset, sizeof(lab->placements));
    offset += sizeof(lab->placements);
    memcpy(lab->map_placement, data + offset, sizeof(lab->map_placement));
    offset += sizeof(lab->map_placement);
    memcpy(lab->hub_models, data + offset, sizeof(lab->hub_models));
    const float *white = lab->hub_models[0], *call = lab->hub_models[3];
    lab->hub_white_mirrored = white[0] * white[4] - white[1] * white[3] < 0;
    lab->hub_call_mirrored = call[0] * call[4] - call[1] * call[3] < 0;
    offset += sizeof(lab->hub_models);
    memcpy(lab->records, data + offset, sizeof(lab->records));
    free(data);
    for (int page = 0; page < LAB_PAGES; page++) {
        const LabPage *record = &lab->records[page];
        if (record->group > 6 || record->kind > 3 || !memchr(record->name, 0, sizeof(record->name)) ||
            !memchr(record->text, 0, sizeof(record->text)) || !memchr(record->cue, 0, sizeof(record->cue))) return -1;
        lab->pages[page] = (MessagePage){(int)record->kind, (int)record->number, MSG_WINDOW_CAPTION,
                                       record->name, record->text, record->cue};
    }
    char error[256];
    if (audio_path && audio_load(&lab->bank, audio_path, error, sizeof(error))) return -1;
    audio_init(&lab->mixer, &lab->bank);
    lab->loaded = 1;
    return 0;
}

static inline int lab_campaign_load(Laboratory *lab, const char *root, int event) {
    char metadata[512], audio[512], story[512];
    snprintf(metadata, sizeof(metadata), "%s/lab-scene.bin", root);
    snprintf(audio, sizeof(audio), "%s/story/%02d/audio.bin", root, event);
    if (lab_load(lab, metadata, event ? audio : NULL)) return -1;
    if (event >= 10) {
        char art[512];
        snprintf(story, sizeof(story), "%s/story/%02d/scene.bin", root, event);
        snprintf(art, sizeof(art), "%s/story/%02d/art.bin", root, event);
        if (picture_load(&lab->picture, story, art)) { lab_free(lab); return -1; }
    } else if (event > 0) {
        snprintf(story, sizeof(story), "%s/story/%02d/scene.bin", root, event);
        if (lab_story_load(lab, story, event)) { lab_free(lab); return -1; }
        if (event == 9) {
            char art[512];
            snprintf(story, sizeof(story), "%s/story/10/scene.bin", root);
            snprintf(art, sizeof(art), "%s/story/10/art.bin", root);
            if (picture_load(&lab->overlay, story, art)) { lab_free(lab); return -1; }
        }
    }
    if (event > 0) {
        char error[256];
        for (uint32_t k = 0; lab->scripted && k < lab->script.op_count; k++) {
            const StoryOp *op = &lab->script.ops[k];
            if (op->type != STORY_OP_MUSIC || lab->tracks[op->a].music_count) continue;
            snprintf(audio, sizeof(audio), "%s/story/music/%s.bin", root, op->name);
            if (audio_load(&lab->tracks[op->a], audio, error, sizeof(error))) { lab_free(lab); return -1; }
        }
        /* AfterEv08 starts the staff roll's BGM with its pictures, not with the credits. */
        snprintf(audio, sizeof(audio), "%s/story/%02d/music.bin", root, event == LAB_ENDING_PICTURES ? LAB_CREDITS : event);
        if (!lab->scripted && audio_load(&lab->music, audio, error, sizeof(error)) == 0)
            audio_music_bank(&lab->mixer, &lab->music);
    }
    lab->story_id = event;
    return 0;
}

/* The credits after the ending pictures: MN9GFxMoviePlayer.PlayBGM leaves the BGM alone when it already plays. Only the
   picture changes, so the mixer thread keeps playing while this loads. On failure the caller loads the scene afresh. */
static inline int lab_credits_follow(Laboratory *lab, const char *root) {
    if (!lab->loaded || lab->story_id != LAB_ENDING_PICTURES || !lab->music.blob) return -1;
    char story[512], art[512];
    snprintf(story, sizeof(story), "%s/story/%02d/scene.bin", root, LAB_CREDITS);
    snprintf(art, sizeof(art), "%s/story/%02d/art.bin", root, LAB_CREDITS);
    picture_free(&lab->picture);
    if (picture_load(&lab->picture, story, art)) return -1;
    lab->story_id = LAB_CREDITS;
    lab->music_carries = 1;
    return 0;
}

static inline void lab_start(Laboratory *lab) {
    lab->time = lab->tail = lab->map_time = 0;
    lab->started = lab->map_started = 0;
    lab->hub_view = 0;
    lab->hub_position = lab->hub_from = 0;
    lab->hub_elapsed = .4f;
    lab->select_zoom = 0;
    message_init(&lab->message, &lab->bank);
    audio_stop_sfx(&lab->mixer);
    if (lab->scripted) {
        story_start(&lab->script);
        return;
    }
    /* Picture stories start their BGM from their own sound events. */
    if (lab->music_carries) lab->music_carries = 0;
    else if (!lab->picture.data || lab->picture.credit_rows || lab->story_id == LAB_ENDING_PICTURES)
        audio_play_music(&lab->mixer, audio_find_music(lab->mixer.music_bank ? lab->mixer.music_bank : &lab->bank,
                                                       "laboratory"));
    if (lab->picture.data) picture_start(&lab->picture, &lab->message, &lab->bank);
}

static inline int lab_update(Laboratory *lab, float dt) {
    if (lab->picture.data) return picture_update(&lab->picture, &lab->message, &lab->mixer, dt);
    if (!lab->loaded || !lab->scripted) return 1;
    lab->time += dt;
    message_update(&lab->message, &lab->mixer, dt);
    const StoryContext context = {&lab->message, &lab->mixer, &lab->bank, lab->tracks, lab->story_pages};
    story_update(&lab->script, &context, dt);
    lab->overlay.time = lab->script.time - lab->script.picture_open;
    return lab->script.finished;
}

static inline int lab_page(const Laboratory *lab) {
    if (lab->map_started) return LAB_PAGES - 1;
    return lab->message.page >= 0 && lab->message.page < LAB_PAGES ? lab->message.page : 0;
}

static inline int lab_overlay_active(const Laboratory *lab) {
    return lab->overlay.data && lab->scripted && lab->script.picture_visible;
}

static inline int lab_remote(const Laboratory *lab) {
    if (lab->story_count) return 0;
    const int group = (int)lab->records[lab_page(lab)].group;
    return group == 1 || group == 3;
}

/* A call's live feed on its screen: the scene's SceneCapture while its screen prop is shown (AfterEv01's Seijiro,
   AfterEv06's Graham). */
static inline int lab_feed_active(const Laboratory *lab) {
    if (lab->picture.data) return 0;  /* no room or actors; its pages are not lab->records */
    if (lab->scripted) {
        int prop;
        if (story_capture(&lab->script, &prop) < 0) return 0;
        if (prop < 0 && lab_native_room(lab)) prop = story_prop_find(&lab->script, "screen");
        return prop < 0 || story_prop_shown(&lab->script, prop);
    }
    if (lab->story_count) return 0;
    const int group = (int)lab->records[lab_page(lab)].group;
    return group >= 1 && group <= 4;
}

static inline float lab_camera_at(const Laboratory *lab, int shot, Camera *camera) {
    const float *source = lab->cameras[shot];
    memcpy(camera->pos, source, sizeof(camera->pos));
    camera->pitch = source[3];
    camera->yaw = source[4];
    camera->tutorial_limits = 0;
    camera->draw_distance = 0;
    return 1.0f / tanf(source[5] * 3.14159265f / 360.0f);
}

/* The feed's capture camera: the scene's SceneCapture, else the native lab's camera 6. */
static inline float lab_capture_camera(const Laboratory *lab, Camera *camera) {
    int prop;
    const int capture = lab->scripted ? story_capture(&lab->script, &prop) : -1;
    return capture >= 0 ? story_capture_camera(&lab->script, capture, camera) : lab_camera_at(lab, 6, camera);
}

/* Actors drawn into the feed: Seijiro alone in the native lab, the visible cast in a story room. */
static inline int lab_capture_actor(const Laboratory *lab, int actor) {
    return lab_native_room(lab) ? actor == 2 : lab->scripted && story_actor_visible(&lab->script, actor);
}

static inline float lab_camera(const Laboratory *lab, Camera *camera) {
    if (lab->scripted) {
        float projection;
        *camera = story_camera(&lab->script, &projection);
        return projection;
    }
    if (lab->map_started) {
        const float fov = lab_camera_at(lab, 7, camera);
        const float zoom = lab->select_zoom * lab->select_zoom * (3 - 2 * lab->select_zoom);
        camera->pos[0] += 125 + 160 * zoom + 100 * fmaxf(0, lab->hub_position);
        camera->pos[2] += 55 * zoom;
        camera->pos[1] += lab->hub_position * 700;
        const float options = fmaxf(0, -lab->hub_position);
        camera->pos[0] += options * 80;
        camera->pos[2] -= options * 25;
        return fov;
    }
    const int page = lab_page(lab), group = (int)lab->records[page].group;
    const int shot = group == 6 ? 7 : group == 5 ? 1 : page >= 15 ? 0 : group > 0 ? 5 :
                     page >= 3 ? 3 : page > 0 ? 4 : 2;
    return lab_camera_at(lab, shot, camera);
}

static inline int lab_actor_visible(const Laboratory *lab, int actor) {
    if (lab->scripted) return story_actor_visible(&lab->script, actor);
    if (lab->map_started) return actor == 0 || actor == 1 || actor == 3 || actor >= 5;
    return actor < 5 && actor != 2;
}

static inline int lab_hub_chair_hidden(const Laboratory *lab, uint32_t flags) {
    return lab->hub_call_patch && (flags & LAB_HUB_CHAIR) == LAB_HUB_CHAIR;
}

static inline int lab_actor_mirrored(const Laboratory *lab, int actor) {
    if (lab->scripted) return story_actor_mirrored(&lab->script, actor);
    if (lab->map_started) return actor == 0 ? lab->hub_white_mirrored : actor == 1 || (actor == 3 && lab->hub_call_mirrored);
    if (actor == 3 && lab->records[lab_page(lab)].group > 0) return 0;
    return actor != 2 && lab->records[lab_page(lab)].group != 6 && (lab->placements[actor][3] > 1 ||
                         (lab->records[lab_page(lab)].group > 0 && (actor == 0 || actor == 4)));
}

/* Bone palette, model matrix and v offsets (face[0] CHAR_EYE, face[1] CHAR_MOUTH) of a lab or story actor, for CPU
   or GPU skinning. 0: skeletons over 256 bones. */
static inline int lab_actor_skin(const Laboratory *lab, int actor, const Character *character, float skin[256][12],
                                 float model[12], float face[2]) {
    face[0] = face[1] = 0;
    /* Posing advances the facial keys and the clip cache, render-side state of the script. */
    if (lab->scripted) return story_actor_skin((StoryScript *)&lab->script, actor, character, skin, model, face);
    if (character->bone_count > 256) return 0;
    if (actor == 3 && lab->map_started) {
        memcpy(model, lab->hub_models[3], 12 * sizeof(float));
        const int response = lab->hub_call_response && !lab->hub_call_patch && !lab->hub_call_mirrored;
        int clip = character_clip(character, lab->hub_call_patch ? "Spt01_Stay" :
                                  response ? "Pl02_LabResponse" : "Pl02_LabStay");
        if (clip < 0 && response) clip = character_clip(character, "Pl02_LabStay");
        const AnimLayer pose = {clip, lab->map_time - lab->hub_call_since, 1};
        character_pose(character, &pose, &pose, 1, NULL, 0, 0, skin);
        if (!lab->hub_call_patch && fmodf(lab->map_time, 4.3f) > 4.16f) face[0] = -.125f;
        return 1;
    }
    const int page = lab_page(lab), group = lab->hub_view == 1 ? 1 : lab->hub_view == 2 ? 5 : (int)lab->records[page].group;
    const int speaker = (int)lab->records[page].number;
    const int talking = lab->message.state == MSG_SHOWING;
    const char *clip = actor >= 5 ? "Spt01_Stay" : actor == 0 && lab->map_started ?
                       /* Kismet switches White's StayType at the end of the map/EX camera move. */
                       (lab->hub_white_mirrored || (lab->hub_elapsed < .4f ? lab->hub_from == 1 : lab->hub_view == 2) ?
                        "Npc01_StageSelect" : "Npc01_Sitting") :
                       actor == 0 ? (talking && speaker == 1 && lab->records[page].kind == MSG_CHARA_NPC ?
                                    (group == 5 ? "Npc01_TalkingWithBeck" : "Npc01_Talking") : "Npc01_Stay") :
                       actor == 1 ? (lab->map_started || group == 6 ? "Npc03_StageSelect" : talking && speaker == 3 ? "Npc03_Talk" : "Npc03_Stay") :
                       actor == 2 ? (lab_remote(lab) ? "Npc03_Talk" : "Npc03_Stay") :
                       actor == 3 ? (group > 0 ? "Pl02_DemoStay" : "Pl02_LabMaintenance") :
                       page == 12 ? "Pl01_SurpriseStay" : group > 0 && group < 5 ? "Pl01_LookUp" : "Pl01_Stay";
    float position[3];
    memcpy(position, lab->placements[actor], sizeof(position));
    float yaw = lab->placements[actor][3];
    if (group > 0 && actor == 3) {
        position[0] = 280.1187f; position[1] = -208.4443f; position[2] = -1;
    }
    if (group > 0 && actor == 0) {
        position[0] = 245.6467f; position[1] = 170.0380f; position[2] = -3.7948f;
        yaw = 3.14159265f;
    }
    if (group > 0 && actor == 1) {
        position[0] = 129.8040f; position[1] = -343.2134f; position[2] = -3.7951f;
    }
    if (group > 0 && actor == 4) {
        position[0] = 190.7476f; position[1] = 295.2064f; position[2] = -3.9999f;
        yaw = 3.14159265f;
    }
    const float cosine = cosf(yaw), sine = sinf(yaw);
    const float placed[12] = {cosine, sine, 0, -sine, cosine, 0, 0, 0, 1,
                              position[0], position[1], position[2]};
    memcpy(model, placed, sizeof(placed));
    if (actor != 2) {
        model[0] = 1; model[1] = model[3] = 0;
        model[4] = lab_actor_mirrored(lab, actor) ? -1 : 1;
    }
    if (group == 6 && actor == 1) {
        const float angle = lab->map_placement[3];
        model[0] = model[4] = cosf(angle);
        model[1] = sinf(angle); model[3] = -sinf(angle);
        memcpy(model + 9, lab->map_placement, 3 * sizeof(float));
    }
    if (lab->map_started || actor >= 5) memcpy(model, lab->hub_models[actor], 12 * sizeof(float));
    const float pose_time = actor >= 5 ? 0 : lab->map_started || group == 6 ? lab->map_time : lab->time;
    const AnimLayer pose = {character_clip(character, clip), pose_time, 1};
    character_pose(character, &pose, &pose, 1, NULL, 0, 0, skin);
    if (actor >= 5) {
        static const int patterns[4] = {3, 4, 2, 0};
        face[0] = -.125f * patterns[actor - 5];
    }
    return 1;
}

static inline int lab_actor_skin_visible(const Laboratory *lab, int actor, const Character *character,
                                         const float sphere[4], const View *view, const Camera *camera,
                                         float skin[256][12], float model[12], float face[2]) {
    const int hub = lab->map_started && !lab->scripted;
    /* Hub transforms are pose-independent; scripted poses must still advance their render-side state. */
    if (hub) memcpy(model, lab->hub_models[actor], 12 * sizeof(float));
    else if (!lab_actor_skin(lab, actor, character, skin, model, face)) return 0;
    float center[3];
    for (int k = 0; k < 3; k++)
        center[k] = sphere[0] * model[k] + sphere[1] * model[3 + k] + sphere[2] * model[6 + k] + model[9 + k];
    const float scale = fmaxf(fmaxf(hypotf(hypotf(model[0], model[1]), model[2]),
                                  hypotf(hypotf(model[3], model[4]), model[5])),
                             hypotf(hypotf(model[6], model[7]), model[8]));
    if (!view_visible(view, camera, center, sphere[3] * scale)) return 0;
    return !hub || lab_actor_skin(lab, actor, character, skin, model, face);
}

static inline void lab_actor_pose(const Laboratory *lab, int actor, const Character *character,
                                  const float *eye, LevelVertex *vertices) {
    float skin[256][12], model[12], face[2];
    if (!lab_actor_skin(lab, actor, character, skin, model, face)) return;
    character_skin(character, (const float (*)[12])skin, model, eye, vertices);
    if (face[0]) character_offset_v(character, vertices, CHAR_EYE, face[0]);
    if (face[1]) character_offset_v(character, vertices, CHAR_MOUTH, face[1]);
}

static inline float lab_fade(const Laboratory *lab) {
    if (lab->picture.data) return lab->picture.black;
    /* Black until the script's first update has run its LevelLoaded fades (the frame the scene opens draws first). */
    if (lab->scripted) return lab->script.started ? fminf(fmaxf(fmaxf(lab->script.fade, lab->script.picture_black.value), 0), 1) : 1;
    return fmaxf(fmaxf(0, 1 - (lab->map_started ? lab->map_time : lab->time)), fminf(lab->tail, 1));
}

#endif