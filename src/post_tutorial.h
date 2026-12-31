#ifndef MN9_POST_TUTORIAL_H
#define MN9_POST_TUTORIAL_H

#include <float.h>
#include <stdatomic.h>
#include "challenge.h"
#include "ex_mode.h"
#include "laboratory.h"
#include "menu_art.h"
#include "player_select.h"
#include "stage_select.h"
#include "start_effect.h"

enum { POST_OPTIONS, POST_MAP, POST_EX, POST_STAGES };
/* POST_EV_CHALLENGE: start solo challenge post->challenge (1-based) from the EX screen; POST_EV_BOSS_RUSH: Boss Rush. */
enum { POST_EV_OPTIONS = 10, POST_EV_TIPS, POST_EV_QUIT, POST_EV_SAVE, POST_EV_STAGE_SELECT, POST_EV_STORY,
       POST_EV_CHALLENGE, POST_EV_BOSS_RUSH };
/* post_ex_return's argument after a Boss Rush. */
#define POST_EX_BOSS_RUSH (-1)
enum { POST_CONFIRM_SAVE = 4 };
enum { POST_FRAME = 29, POST_OPTIONS_ART, POST_EX_ART = 34, POST_LEFT_ART = 39, POST_RIGHT_ART,
       POST_CLEAR_ART, POST_SCORE_ART, POST_RANK_ART, POST_DIGIT_ART = POST_RANK_ART + 21,
    POST_GLOW_ART = POST_DIGIT_ART + 10, POST_WARNING_ART, POST_SCAN_ART, POST_SUBMENU_ART,
    POST_SUBMENU_FRAMES = 150, POST_CHARA_BUTTON_ART = POST_SUBMENU_ART + POST_SUBMENU_FRAMES,
    POST_CHARA_ICON_ART = POST_CHARA_BUTTON_ART + 4, POST_STRIP_ART = POST_CHARA_ICON_ART + PLAYER_CHARACTERS,
    POST_START_DIM_ART = POST_STRIP_ART, POST_EXPLAIN_DIM_ART, POST_ADVICE_ART, POST_ADVICE_DIM_ART = POST_ADVICE_ART + 2,
    POST_CHARA_DIM_ART, POST_ART_COUNT = POST_CHARA_DIM_ART + 2, POST_TEXT_ART_COUNT = POST_ART_COUNT + 1,
    POST_LABEL_ART_COUNT = POST_ART_COUNT + 2 };
/* The opaque black pixel (the submenu's dimming rectangle) and the start / Explain buttons (up, over). */
enum { POST_DIM_ART = SELECT_CARD_COUNT * 2 + 4, POST_START_ART = SELECT_CARD_COUNT, POST_EXPLAIN_ART = POST_START_ART + 2 };
/* The EX page's "EX Mode" button (Start!'s artwork): up, over, over at its dimmest, then BaseEx's screen tile;
   centres on the page (the tile where the options page has its own). */
enum { POST_EX_UP_ART = POST_EX_ART, POST_EX_OVER_ART, POST_EX_DIM_ART, POST_EX_TILE_ART };
#define POST_EX_BUTTON_X 426.0f
#define POST_EX_BUTTON_Y 120.0f
#define POST_ADVICE_PAGES 2
#define POST_RAY_EXPLAIN_PAGES 12  /* ExplainBeforeClearBs20 has 9 pages, ExplainAfterClearBs20 3 */
/* The hub's talk (stage-dialogue.bin after the stages): Sanda's map-page lines, then White's EX-page line. */
#define POST_TALK_PAGES 4
#define POST_TALK_SANDA 3
#define POST_TALK_WHITE 1
/* Pieces of the effects texture (512x256 view pixels): scanline, accent, then the character start buttons - the
   Start! background narrowed for three and for two buttons (up, over each) and the icons (Beck, Call, Ray);
   asset-importer CHARA_RECTS. The buttons fill Start!'s 250 px frame: their width is also their spacing. */
#define POST_EFFECTS_SIZE 256.0f
static const float POST_CHARA_RECTS[POST_STRIP_ART - POST_CHARA_BUTTON_ART][4] = {
    {0, 32, 86, 96}, {86, 32, 86, 96}, {172, 32, 129, 96}, {301, 32, 129, 96},
    {0, 152, 56, 56}, {56, 152, 56, 56}, {112, 152, 56, 56}};
/* The button strip (352x576, in the City's empty boss-notice texture): Start! and Explain 'over' with the glow at
   its dimmest, Advice up / over / dimmest, the character start backgrounds (three, two) dimmest; asset-importer
   STRIP_RECTS. */
static const float POST_STRIP_RECTS[POST_ART_COUNT - POST_STRIP_ART][4] = {
    {0, 0, 352, 96}, {0, 96, 352, 96}, {0, 192, 352, 96}, {0, 288, 352, 96}, {0, 384, 352, 96},
    {0, 480, 86, 96}, {86, 480, 129, 96}};

typedef struct {
    StartEffect art;
    SelectStage stages[SELECT_STAGE_COUNT];
    MessagePage pages[SELECT_STAGE_COUNT], advice[SELECT_STAGE_COUNT][POST_ADVICE_PAGES];
    MessagePage talk_pages[POST_TALK_PAGES];
    MessagePlayer talk;
    int talk_count;
    uint32_t talk_rng;
    uint8_t *dialogue;
    AudioBank bank;
    AudioMixer mixer;
    StageSelect select;
    StageProgress progress;
    Laboratory lab;
    atomic_int active, paused, cinematic;
    atomic_uint samples;
    float time;
    int loaded, hub, hub_item, confirmation, choice, save_pending;
    int next_story, story_return_pending, story_return_stage, story_return_character;
    int credits_return_story;
    int credits_title;  /* the staff roll from the title menu: it ends with SELECT_EV_BACK */
    /* Who plays: the platform sets the available characters (bit per PLAYER_*) and the last choice; left/right on
       the start row (chara_step, from post_navigation) picks one, and the stage events leave it here. */
    unsigned characters;
    int character, chara_step, ray_art;
    int hold_x;  /* left/right held this frame (the platform sets it): repeats the card moves */
    int ray_title;  /* dlc/ray/select.bin v5: its card leaves the stage name to post_label_quads */
    /* The Ray stage's card (dlc/ray/select.bin), an extra texture of art; its name; its Explain pages before and after
       the first clear (the strings point into ray_card). */
    uint8_t *ray_card;
    int ray_card_texture;
    char ray_stage_name[64];
    MessagePage ray_explain[2][POST_RAY_EXPLAIN_PAGES];
    int ray_explain_count[2];
    AudioBank ray_voices;  /* dlc/ray/explain-audio.bin, the mixer's cue bank */
    ExMode ex;
    /* challenges.dat (the platform loads it), the challenge POST_EV_CHALLENGE starts. */
    ChallengeRecords records;
    int challenge;
} PostTutorial;

static inline uint32_t post_u32(const uint8_t **cursor) {
    uint32_t value;
    memcpy(&value, *cursor, 4);
    *cursor += 4;
    return value;
}

static inline const char *post_string(const uint8_t **cursor, const uint8_t *end) {
    if (end - *cursor < 4) return NULL;
    const uint32_t length = post_u32(cursor);
    if (!length || length > 4096 || (size_t)(end - *cursor) < length || (*cursor)[length - 1]) return NULL;
    const char *result = (const char *)*cursor;
    *cursor += length;
    return result;
}

/* One stage-dialogue.bin page: chara type, number, window, then speaker, text and cue strings. */
static inline int post_page(MessagePage *page, const uint8_t **cursor, const uint8_t *end) {
    if (end - *cursor < 12) return -1;
    page->chara_type = (int)post_u32(cursor);
    page->chara_no = (int)post_u32(cursor);
    page->window = (int)post_u32(cursor);
    page->name = post_string(cursor, end);
    page->text = page->name ? post_string(cursor, end) : NULL;
    page->cue = page->text ? post_string(cursor, end) : NULL;
    return !page->cue || page->window < 1 || page->window > 2 ? -1 : 0;
}

static inline void post_assets_free(PostTutorial *post) {
    audio_shutdown(&post->mixer);
    audio_free(&post->bank);
    audio_free(&post->ray_voices);
    start_effect_free(&post->art);
    ex_mode_free(&post->ex);
    free(post->dialogue);
    post->dialogue = NULL;
    free(post->ray_card);
    post->ray_card = NULL;
    post->ray_card_texture = -1;
    post->ray_title = 0;
    post->ray_explain_count[0] = post->ray_explain_count[1] = 0;
    post->loaded = 0;
    memset(post->stages, 0, sizeof(post->stages));
    memset(post->pages, 0, sizeof(post->pages));
    memset(post->advice, 0, sizeof(post->advice));
    message_stop(&post->talk);
    post->talk_count = 0;
}

static inline void post_free(PostTutorial *post) {
    lab_free(&post->lab);
    post_assets_free(post);
    memset(post, 0, sizeof(*post));
}

static inline void post_unload(PostTutorial *post) {
    const StageProgress progress = post->progress;
    const ChallengeRecords records = post->records;
    post_free(post);
    post->progress = progress;
    post->records = records;
}

/* The Ray DLC's art (dlc/ray/select.bin: "MN9S", 4, icon 56x56 premultiplied RGBA, the Ray stage's card POST_CARD_W x
   POST_CARD_H, its name in 64 bytes, then its Explain pages before / after the clear as stage-dialogue.bin's): the
   icon into its reserved slot of the effects texture, the card as one more texture; before the textures are uploaded. */
#define POST_CARD_W 440
#define POST_CARD_H 316
static inline int post_add_ray_art(PostTutorial *post, const char *path) {
    static const uint8_t blank[8 * 4 * 4];
    const float *rect = POST_CHARA_RECTS[POST_CHARA_ICON_ART + PLAYER_RAY - POST_CHARA_BUTTON_ART];
    int x = (int)rect[0], y = (int)rect[1], w = (int)rect[2], h = (int)rect[3];
    size_t bytes = 0;
    uint8_t *data = path ? file_read_all(path, &bytes) : NULL;
    const StartQuad *scan = &post->art.quads[post->art.frames[POST_SCAN_ART].first];
    LevelTexture *effects = &post->art.textures[scan->texture], *silhouette = &post->art.silhouettes[scan->texture];
    uint32_t version = 0;
    uint32_t raster = 1;
    size_t pixels = 8;
    if (data && bytes >= 8) memcpy(&version, data + 4, 4);
    if (version == 6 && bytes >= 12) {
        memcpy(&raster, data + 8, 4);
        pixels = 12;
    }
    if (raster < 1 || raster > 2) { free(data); return -1; }
    x *= (int)raster; y *= (int)raster; w *= (int)raster; h *= (int)raster;
    const size_t card = (size_t)POST_CARD_W * POST_CARD_H * 4 * raster * raster;
    const size_t head = pixels + (size_t)w * h * 4 + card + 64;
    if (!data || bytes < head || (version != 4 && version != 5 && version != 6 && !(version == 3 && bytes == head)) || memcmp(data, "MN9S", 4) ||
        !effects->data || effects->width != 512 * raster || post->art.texture_count >= START_MAX_TEXTURES) {
        free(data);
        return -1;
    }
    /* MN9UISelectStage.StartExplain: DLCDataStage.GetExplainMessageArchetype(group, cleared) */
    const uint8_t *cursor = data + head, *end = data + bytes;
    for (int clear = 0; clear < 2 && version >= 4; clear++) {
        const uint32_t count = end - cursor >= 4 ? post_u32(&cursor) : POST_RAY_EXPLAIN_PAGES + 1u;
        int ok = count <= POST_RAY_EXPLAIN_PAGES;
        for (uint32_t page = 0; ok && page < count; page++) ok = !post_page(&post->ray_explain[clear][page], &cursor, end);
        if (!ok) {
            free(data);
            return -1;
        }
        post->ray_explain_count[clear] = (int)count;
    }
    for (int row = 0; row < h; row++) {
        uint8_t *target = (uint8_t *)effects->data + ((size_t)(y + row) * effects->width + x) * 4;
        memcpy(target, data + pixels + (size_t)row * w * 4, (size_t)w * 4);
        if (silhouette->data && silhouette->width == effects->width) {
            uint8_t *mask = (uint8_t *)silhouette->data + ((size_t)(y + row) * effects->width + x) * 4;
            for (int k = 0; k < w; k++) memset(mask + k * 4, target[k * 4 + 3], 4);
        }
    }
    /* The card stays in the file's buffer; the textures point into it. */
    const uint8_t *name = data + pixels + (size_t)w * h * 4 + card;
    memcpy(post->ray_stage_name, name, sizeof(post->ray_stage_name));
    post->ray_stage_name[sizeof(post->ray_stage_name) - 1] = 0;
    post->ray_card = data;
    post->ray_card_texture = (int)post->art.texture_count++;
    post->art.textures[post->ray_card_texture] =
        (LevelTexture){TEX_RGBA8, POST_CARD_W * raster, POST_CARD_H * raster, 1, (uint32_t)card, data + pixels + (size_t)w * h * 4, 0};
    post->art.silhouettes[post->ray_card_texture] = (LevelTexture){TEX_RGBA8, 8, 4, 1, sizeof(blank), blank, 0};
    post->stages[STAGE_RAY].name = post->ray_stage_name;
    post->ray_art = 1;
    post->ray_title = version >= 5;
    return 0;
}

/* The Ray stage's Explain pages: before or after its first clear. */
static inline void post_ray_explain(PostTutorial *post) {
    if (!post->ray_art) return;
    const int clear = !!(post->progress.cleared & (1u << STAGE_RAY));
    post->stages[STAGE_RAY].pages = post->ray_explain[clear];
    post->stages[STAGE_RAY].count = post->ray_explain_count[clear];
}

/* ray_select: dlc/ray/select.bin, or NULL without the Ray DLC; ray_voices: its Explain voices (optional). */
static inline int post_load(PostTutorial *post, const char *art, const char *dialogue, const char *audio,
                            const char *ray_select, const char *ray_voices) {
    if (post->loaded) return 0;
    size_t bytes = 0;
    post->dialogue = file_read_all(dialogue, &bytes);
    if (!post->dialogue || bytes < 8 || memcmp(post->dialogue, "MN9D", 4)) goto fail;
    const uint8_t *cursor = post->dialogue + 4, *end = post->dialogue + bytes;
    if (post_u32(&cursor) != SELECT_CARD_COUNT) goto fail;
    /* MN9D: per stage a 64-byte name, the Explain page (exactly one) and up to POST_ADVICE_PAGES Advice pages. */
    for (int stage = 0; stage < SELECT_CARD_COUNT; stage++) {
        if (end - cursor < 68 || !memchr(cursor, 0, 64)) goto fail;
        post->stages[stage].name = (const char *)cursor;
        cursor += 64;
        if (post_u32(&cursor) != 1 || post_page(&post->pages[stage], &cursor, end)) goto fail;
        post->stages[stage].pages = &post->pages[stage];
        post->stages[stage].count = 1;
        if (end - cursor < 4) goto fail;
        const uint32_t advice = post_u32(&cursor);
        if (advice > POST_ADVICE_PAGES) goto fail;
        for (uint32_t page = 0; page < advice; page++)
            if (post_page(&post->advice[stage][page], &cursor, end)) goto fail;
        post->stages[stage].advice = post->advice[stage];
        post->stages[stage].advice_count = (int)advice;
    }
    if (end - cursor >= 4) {
        const uint32_t talk = post_u32(&cursor);
        if (talk > POST_TALK_PAGES) goto fail;
        for (uint32_t page = 0; page < talk; page++)
            if (post_page(&post->talk_pages[page], &cursor, end)) goto fail;
        post->talk_count = (int)talk;
    }
    if (cursor != end || start_effect_load(&post->art, art) ||
        post->art.frame_count < POST_ART_COUNT || post->art.frame_count > POST_LABEL_ART_COUNT) goto fail;
    post->ray_art = 0;
    post->ray_card_texture = -1;
    post->stages[STAGE_RAY].name = "Ray stage";
    if (ray_select) post_add_ray_art(post, ray_select);
    char error[256];
    if (audio_load(&post->bank, audio, error, sizeof(error))) goto fail;
    audio_init(&post->mixer, &post->bank);
    if (post->ray_art && ray_voices && !audio_load(&post->ray_voices, ray_voices, error, sizeof(error)))
        audio_cue_bank(&post->mixer, &post->ray_voices);
    post->loaded = 1;
    return 0;
fail:
    post_assets_free(post);
    return -1;
}

/* The Ray stage needs its card as well as the platform's STAGE_OPT_RAY; its Explain voices come from their bank. */
static inline void post_stage_options(PostTutorial *post) {
    if (post->ray_card_texture < 0) post->select.options &= ~(unsigned)STAGE_OPT_RAY;
    post->select.message.voices = post->ray_voices.blob ? &post->ray_voices : NULL;
}

static inline void post_talk_stop(PostTutorial *post) {
    if (message_active(&post->talk) && post->talk.page >= 0) {
        const int cue = audio_find_cue(&post->bank, post->talk.pages[post->talk.page].cue);
        if (cue >= 0) audio_stop_cue(&post->mixer, cue);
    }
    message_stop(&post->talk);
}

/* Map_StageSelect Kismet: Message_BaseStage opens one of Sanda's lines at random (SeqAct_RandomSwitch_0, repeats
   allowed), Message_Challenge White's training line. */
static inline void post_talk(PostTutorial *post, int chara_no) {
    post_talk_stop(post);
    int lines[POST_TALK_PAGES], count = 0;
    for (int page = 0; page < post->talk_count; page++)
        if (post->talk_pages[page].chara_no == chara_no) lines[count++] = page;
    if (!count) return;
    post->talk_rng = post->talk_rng * 1103515245u + 12345u;
    message_init(&post->talk, &post->bank);
    message_open(&post->talk, &post->mixer, post->talk_pages, lines[(post->talk_rng >> 16) % (unsigned)count], 1);
}

/* MN9_SaveData.CheckAbsenceBase: the pair of late stages are in progress. */
static inline int post_lab_call_absent(uint32_t cleared) {
    const uint32_t mighty = 0x1feu, prison = 1u << STAGE_PRISON, factory = 1u << STAGE_ROBOT_FACTORY;
    const uint32_t late = cleared & (prison | factory);
    return (cleared & mighty) == mighty && (late == prison || late == factory);
}

static inline void post_select(PostTutorial *post) {
    post->lab.cleared = post->progress.cleared;
    post->hub = POST_MAP;
    post->lab.hub_view = 0;
    post->lab.hub_position = post->lab.hub_from = 0;
    post->lab.hub_elapsed = .4f;
    post->lab.hub_call_response = 0;
    post->lab.hub_call_since = 0;
    post->lab.select_zoom = 0;
    post->hub_item = 0;
    post->confirmation = 0;
    post->ex.open = 0;
    atomic_store(&post->cinematic, 0);
    message_stop(&post->lab.message);
    post->lab.message.page = LAB_PAGES - 1;
    post->lab.map_time = post->lab.tail = 0;
    post->lab.map_started = 1;
    audio_stop_sfx(&post->lab.mixer);
    audio_play_music(&post->lab.mixer, -1);
    post_talk_stop(post);
    if (post->lab.loaded) {
        message_init(&post->lab.message, &post->lab.bank);
        /* Straight from the cinematic its last line (MS_Sanda_0001) carries on, else the hub picks one. */
        if (post->lab.bank.blob) message_open(&post->lab.message, &post->lab.mixer, post->lab.pages, LAB_PAGES - 1, 1);
    }
    stage_select_open(&post->select, &post->bank);
    post_stage_options(post);
    stage_select_progress(&post->select, &post->progress);
    audio_stop_sfx(&post->mixer);
    audio_music_gain(&post->mixer, 1);
    audio_play_music(&post->mixer, audio_find_music(&post->bank, "stage_select"));
    if (!post->lab.bank.blob) post_talk(post, POST_TALK_SANDA);
}

static inline void post_open(PostTutorial *post, int cinematic) {
    if (!(cinematic && post->lab.loaded) && !post->loaded) return;
    post->time = 0;
    post->save_pending = 0;
    atomic_store(&post->paused, 0);
    atomic_store(&post->samples, 0);
    if (cinematic && post->lab.loaded) {
        atomic_store(&post->cinematic, 1);
        audio_stop_sfx(&post->mixer);
        lab_start(&post->lab);
    } else post_select(post);
    atomic_store(&post->active, 1);
}

static inline void post_mix(PostTutorial *post, AudioMixer *game, int16_t *output, int frames) {
    if (!atomic_load(&post->active)) audio_mix(game, output, frames);
    else if (atomic_load(&post->paused)) memset(output, 0, (size_t)frames * 4);
    else {
        audio_mix(atomic_load(&post->cinematic) ? &post->lab.mixer : &post->mixer, output, frames);
        if (atomic_load(&post->cinematic)) atomic_fetch_add(&post->samples, (unsigned)frames);
        else if (post->lab.loaded) {
            int16_t voice[512];
            for (int offset = 0; offset < frames; offset += 256) {
                const int count = frames - offset < 256 ? frames - offset : 256;
                audio_mix(&post->lab.mixer, voice, count);
                for (int sample = 0; sample < count * 2; sample++) {
                    const int value = output[offset * 2 + sample] + voice[sample];
                    output[offset * 2 + sample] = (int16_t)(value < -32768 ? -32768 : value > 32767 ? 32767 : value);
                }
            }
        }
    }
}

static inline void post_turn(PostTutorial *post, int direction) {
    if (!atomic_load(&post->active) || atomic_load(&post->cinematic) || atomic_load(&post->paused) ||
        post->hub == POST_STAGES || post->confirmation || !direction) return;
    const int page = post->hub + (direction > 0 ? 1 : -1);
    if (page < POST_OPTIONS || page > POST_EX) return;
    post->hub = page;
    post->lab.hub_from = post->lab.hub_position;
    post->lab.hub_elapsed = 0;
    post->lab.hub_view = page == POST_OPTIONS ? 1 : page == POST_EX ? 2 : 0;
    post->hub_item = 0;
    message_stop(&post->lab.message);
    audio_stop_sfx(&post->lab.mixer);
    audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_cursor"), 1);
    if (page == POST_MAP) post_talk(post, POST_TALK_SANDA);
    else if (page == POST_EX) post_talk(post, POST_TALK_WHITE);
    else post_talk_stop(post);
}

static inline int post_movement(const PostTutorial *post, int horizontal, int vertical) {
    return post->confirmation || (post->hub == POST_STAGES && post->select.mode == SELECT_BROWSE) ?
           horizontal : vertical;
}

/* Opens what a save file's stage clears open, for every save file (MN9ContentsOpenManager writes to MN9_SystemData,
   not to the save). Returns 1 when something is new: challenges.dat needs writing. */
static inline int post_ex_unlock(ChallengeRecords *records, const StageProgress *progress) {
    const uint64_t opened = records->opened | ex_challenges_unlocked(progress);
    const uint32_t boss_rush = records->boss_rush_open || ex_boss_rush_unlocked(progress);
    const int changed = opened != records->opened || boss_rush != records->boss_rush_open;
    records->opened = opened;
    records->boss_rush_open = boss_rush;
    return changed;
}

/* The EX screen with the challenges opened by any save file and the records, its music. */
static inline void post_ex_open(PostTutorial *post) {
    ex_mode_open(&post->ex, post->records.opened | ex_challenges_unlocked(&post->progress));
    post->ex.cleared = post->records.cleared;
    post->ex.scored = post->records.scored;
    post->ex.playable = CHALLENGE_RECORDS;  /* 1-23 the CH maps, 24-36 the story stages (src/time_attack.h) */
    for (int k = 0; k < EX_MAX_CHALLENGES; k++) {
        post->ex.best_time[k] = k < CHALLENGE_RECORDS ? post->records.best_time[k] : 0;
        post->ex.best_score[k] = k < CHALLENGE_RECORDS ? post->records.best_score[k] : 0;
    }
    post->ex.boss_rush_open = post->records.boss_rush_open || ex_boss_rush_unlocked(&post->progress);
    post->ex.boss_rush_best = post->records.boss_rush_best;
    const int music = audio_find_music(&post->bank, "ex_mode");
    if (music >= 0) audio_play_music(&post->mixer, music);
}

/* Back from a challenge (after post_open): the hub turned to its EX page, the screen open on that challenge (or on
   Boss Rush: POST_EX_BOSS_RUSH). */
static inline void post_ex_return(PostTutorial *post, int challenge) {
    if (!atomic_load(&post->active) || atomic_load(&post->cinematic)) return;
    post->hub = POST_EX;
    post->lab.hub_view = 2;
    post->lab.hub_position = post->lab.hub_from = 1;
    post->lab.hub_elapsed = .4f;
    message_stop(&post->lab.message);
    audio_stop_sfx(&post->lab.mixer);
    post_talk_stop(post);
    if (!post->ex.loaded) return;
    post_ex_open(post);
    if (challenge >= 1 && challenge <= post->ex.challenge_count) post->ex.item = challenge - 1;
    if (challenge == POST_EX_BOSS_RUSH) ex_mode_tab(&post->ex, EX_BOSS_RUSH);
}

static inline int post_navigation(PostTutorial *post, int horizontal, int vertical, int shoulder) {
    if (post->ex.open) {
        post->ex.step_x = horizontal;
        post->ex.step_y = vertical;
        post->ex.step_tab = shoulder;
        return 0;
    }
    const int previous = post->hub;
    post_turn(post, shoulder ? shoulder : horizontal);
    post->chara_step = post->hub == POST_STAGES && post->select.mode == SELECT_ACTION ? horizontal : 0;
    return previous != post->hub ? 0 : post_movement(post, horizontal, vertical);
}

/* A tapped EX Mode tab. */
static inline void post_ex_tab(PostTutorial *post, int tab) {
    if (!post->ex.open || tab < 0 || tab >= EX_MODES || tab == post->ex.tab) return;
    ex_mode_tab(&post->ex, tab);
    audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_cursor"), 1);
}

/* Characters in the selection, Beck first; Ray only with her icon. */
static inline unsigned post_character_set(const PostTutorial *post) {
    return (post->characters | 1u) & (post->ray_art ? ~0u : ~(1u << PLAYER_RAY));
}

/* Order of a character among the available ones (the button slot). */
static inline int post_character_slot(const PostTutorial *post, int character) {
    int slot = 0;
    for (int other = 0; other < character; other++) slot += (post_character_set(post) >> other) & 1;
    return slot;
}

/* The available character next to the chosen one in direction step, or -1 at the end of the row. */
static inline int post_character_neighbour(const PostTutorial *post, int step) {
    for (int other = post->character + step; other >= 0 && other < PLAYER_CHARACTERS; other += step)
        if (post_character_set(post) & (1u << other)) return other;
    return -1;
}

static inline int post_hub_files_available(const PostTutorial *post) {
    return post->hub != POST_STAGES &&
           !post->ex.open && !post->confirmation && !post->save_pending &&
           !atomic_load(&post->cinematic) && !atomic_load(&post->paused);
}

static inline int post_update(PostTutorial *post, int move, int confirm, int cancel, int pause, float dt, int live_audio) {
    if (!atomic_load(&post->active)) return SELECT_EV_NONE;
    if (pause && post_hub_files_available(post)) {
        audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_select"), 1);
        return POST_EV_SAVE;
    }
    if (pause) atomic_store(&post->paused, !atomic_load(&post->paused));
    if (atomic_load(&post->paused)) return SELECT_EV_NONE;
    if (atomic_load(&post->cinematic)) {
        (void)live_audio;
        post->time += dt;
        const PictureStory *picture = &post->lab.picture;
        /* Credits: confirm skips to the next part, cancel skips them all (the original's Skip / Skip all). */
        const int skip = picture->credit_rows ? cancel || (confirm && picture_credit_next(&post->lab.picture)) :
                         confirm && (!picture->data || picture->skip || picture->duration == 0);
        if (skip || lab_update(&post->lab, dt) || post->lab.map_started) {
            const int story = post->lab.story_id;
            if (story == 30 && post->credits_title) {
                post->credits_title = 0;
                audio_stop_sfx(&post->lab.mixer);
                audio_play_music(&post->lab.mixer, -1);
                atomic_store(&post->active, 0);
                return SELECT_EV_BACK;
            }
            if (story == 11 || story == 24) post->credits_return_story = story == 24 ? 25 : 8;
            post->next_story = story == 11 || story == 24 ? 30 : story == 30 ? post->credits_return_story : 0;
            if (post->next_story) return POST_EV_STORY;
            if (post->story_return_pending) {
                post->select.stage = post->story_return_stage;
                post->character = post->story_return_character;
                post->story_return_pending = 0;
                return post->select.stage == STAGE_CITY ? SELECT_EV_TUTORIAL : SELECT_EV_STAGE;
            }
            return POST_EV_STAGE_SELECT;
        }
        return SELECT_EV_NONE;
    }
    post->time += dt;
    post->lab.time += dt;
    post->lab.cleared = post->progress.cleared;
    post->lab.map_time += dt;
    post->lab.select_zoom = fminf(1, fmaxf(0, post->lab.select_zoom + (post->hub == POST_STAGES ? dt : -dt) / .35f));
    if (post->lab.hub_elapsed < .4f) {
        post->lab.hub_elapsed = fminf(.4f, post->lab.hub_elapsed + dt);
        if (post->lab.hub_elapsed >= .4f && !post->lab.hub_call_patch && !post->lab.hub_call_mirrored) {
            /* B to A and its reverse set NPC_Left.StayType only at the end of the pan. */
            const int response = post->lab.hub_view == 1;
            if (response != post->lab.hub_call_response) {
                post->lab.hub_call_response = response;
                post->lab.hub_call_since = post->lab.map_time;
            }
        }
    }
    const float progress = post->lab.hub_elapsed / .4f;
    const float eased = progress * progress * (3 - 2 * progress);
    const float target = post->lab.hub_view == 1 ? -1 : post->lab.hub_view == 2 ? 1 : 0;
    post->lab.hub_position = post->lab.hub_from + (target - post->lab.hub_from) * eased;
    if (post->lab.loaded) message_update(&post->lab.message, &post->lab.mixer, dt);
    post->talk_rng += (uint32_t)(dt * 1e6f);
    message_update(&post->talk, &post->mixer, dt);
    if (post->save_pending) {
        post->save_pending = 0;
        post->confirmation = POST_CONFIRM_SAVE;
        post->choice = 1;
        return SELECT_EV_NONE;
    }
    if (post->confirmation) {
        if (move) {
            post->choice = !post->choice;
            audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_cursor"), 1);
        }
        if (cancel || (confirm && post->choice)) {
            post->confirmation = 0;
            audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_cancel"), 1);
        }
        else if (confirm) {
            if (post->confirmation == POST_CONFIRM_SAVE) {
                post->confirmation = 0;
                audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_select"), 1);
                return POST_EV_SAVE;
            }
            const int event = post->confirmation == 2 ? SELECT_EV_BACK : POST_EV_QUIT;
            post->confirmation = 0;
            audio_stop_sfx(&post->mixer);
            audio_stop_sfx(&post->lab.mixer);
            audio_play_music(&post->mixer, -1);
            atomic_store(&post->active, 0);
            return event;
        }
        return SELECT_EV_NONE;
    }
    if (post->ex.open) {
        const char *sound;
        const int ex_event = ex_mode_update(&post->ex, confirm, cancel, post->ray_card_texture >= 0, dt, &sound);
        if (sound) audio_play(&post->mixer, audio_find_cue(&post->bank, sound), 1);
        if (ex_event == EX_EV_CLOSE) audio_play_music(&post->mixer, audio_find_music(&post->bank, "stage_select"));
        if (ex_event == EX_EV_START || ex_event == EX_EV_BOSS_RUSH) {
            post->challenge = ex_event == EX_EV_START ? post->ex.item + 1 : 0;
            audio_stop_sfx(&post->lab.mixer);
            audio_play_music(&post->mixer, -1);
            atomic_store(&post->active, 0);
            return ex_event == EX_EV_START ? POST_EV_CHALLENGE : POST_EV_BOSS_RUSH;
        }
        return SELECT_EV_NONE;
    }
    if (post->hub != POST_STAGES) {
        if (move && post->hub == POST_OPTIONS) {
            post->hub_item = (post->hub_item + (move > 0 ? 1 : 2)) % 3;
            audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_cursor"), 1);
        }
        if (confirm && post->hub == POST_OPTIONS) {
            audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_select"), 1);
            if (!post->hub_item) return POST_EV_OPTIONS;
            post->confirmation = post->hub_item + 1;
            post->choice = 1;
        }
        if (confirm && post->hub == POST_EX) {
            if (post->ex.loaded) {
                post_ex_open(post);
                message_stop(&post->lab.message);
                audio_stop_sfx(&post->lab.mixer);
                post_talk_stop(post);
            }
            audio_play(&post->mixer, audio_find_cue(&post->bank, post->ex.loaded ? "sys_select" : "sys_cancel"), 1);
        }
        if (confirm && post->hub == POST_MAP) {
            post->hub = POST_STAGES;
            message_stop(&post->lab.message);
            audio_stop_sfx(&post->lab.mixer);
            post_talk_stop(post);
            stage_select_open(&post->select, &post->bank);
            post_stage_options(post);
            stage_select_progress(&post->select, &post->progress);
            audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_select"), 1);
        }
        return SELECT_EV_NONE;
    }
    if (cancel && post->select.mode == SELECT_BROWSE) {
        post->hub = POST_MAP;
        audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_cancel"), 1);
        return SELECT_EV_NONE;
    }
    if (!(post_character_set(post) & (1u << post->character))) post->character = PLAYER_BECK;
    const int step = post->chara_step;
    post->chara_step = 0;
    if (step && post->select.mode == SELECT_ACTION && post->select.action == 0 && stage_playable(post->select.stage)) {
        const int next = post_character_neighbour(post, step > 0 ? 1 : -1);
        if (next >= 0) {
            post->character = next;
            post->select.focus_time = 0;
            audio_play(&post->mixer, audio_find_cue(&post->bank, "sys_cursor"), 1);
        }
    }
    const int previous_mode = post->select.mode, previous_stage = post->select.stage, pressed = move;
    post_ray_explain(post);
    if (post->select.mode == SELECT_BROWSE) move = stage_select_repeat(&post->select, move, post->hold_x, dt);
    const int event = stage_select_update(&post->select, post->stages, &post->mixer, move, confirm, cancel, dt);
    if (previous_mode == SELECT_BROWSE && post->select.mode == SELECT_ACTION && post->select.stage == STAGE_RAY &&
        post->character == PLAYER_BECK && !post->progress.ray_briefing_seen && post->ray_explain_count[0] > 0) {
        /* EndDecideEff starts the briefing before EndSelectMessage opens the card's action menu. */
        post->progress.ray_briefing_seen = 1;
        message_open(&post->select.message, &post->mixer, post->ray_explain[0], 0, post->ray_explain_count[0]);
        post->select.mode = SELECT_BRIEFING;
    }
    const int moved = pressed || (move && post->select.stage != previous_stage);
    const char *sound = cancel ? "sys_cancel" : confirm ? "sys_select" : moved ? "sys_cursor" : NULL;
    if (sound && ((previous_mode != SELECT_EXPLAIN && previous_mode != SELECT_BRIEFING) || !stage_select_message(&post->select)))
        audio_play(&post->mixer, audio_find_cue(&post->bank, sound), 1);
    if (event == SELECT_EV_TUTORIAL || event == SELECT_EV_STAGE) {
        /* Port choice: Start! starts at once, without MN9UISelectStage's "Are you sure ?". */
        const int stage = event == SELECT_EV_TUTORIAL ? STAGE_CITY : post->select.stage;
        const int story = stage_progress_before_story(&post->progress, stage, post->character);
        if (story) {
            post->next_story = story;
            post->story_return_pending = 1;
            post->story_return_stage = stage;
            post->story_return_character = post->character;
            return POST_EV_STORY;
        }
        audio_stop_sfx(&post->lab.mixer);
    }
    if (event) {
        audio_stop_sfx(&post->mixer);
        audio_play_music(&post->mixer, -1);
        atomic_store(&post->active, 0);
    }
    return event;
}

static inline void post_art_quad(const PostTutorial *post, MenuOut *out, int frame, float x, float y,
                                 float scale_x, float scale_y, float skew, float alpha) {
    const StartFrame *source = &post->art.frames[frame];
    for (uint32_t index = 0; index < source->count && out->count < out->max; index++) {
        const StartQuad *quad = &post->art.quads[source->first + index];
        MessageQuad *dest = &out->quads[out->count++];
        *dest = (MessageQuad){.texture = quad->texture, .uv = {0, 0, 1, 1}, .mul = {1, 1, 1, alpha}};
        if (frame >= POST_STRIP_ART) {
            const float *rect = POST_STRIP_RECTS[frame - POST_STRIP_ART];
            dest->uv[0] = rect[0] / 352; dest->uv[1] = rect[1] / 576;
            dest->uv[2] = (rect[0] + rect[2]) / 352; dest->uv[3] = (rect[1] + rect[3]) / 576;
        } else if (frame >= POST_CHARA_BUTTON_ART) {
            const float *rect = POST_CHARA_RECTS[frame - POST_CHARA_BUTTON_ART];
            dest->uv[0] = rect[0] / 512; dest->uv[1] = rect[1] / POST_EFFECTS_SIZE;
            dest->uv[2] = (rect[0] + rect[2]) / 512; dest->uv[3] = (rect[1] + rect[3]) / POST_EFFECTS_SIZE;
        } else if (frame >= POST_SCAN_ART) {
            for (int channel = 0; channel < 4; channel++) dest->mul[channel] *= quad->mul[channel];
            memcpy(dest->add, quad->add, sizeof(dest->add));
            dest->uv[1] = frame == POST_SCAN_ART ? 0 : 24.0f / POST_EFFECTS_SIZE;
            dest->uv[2] = frame == POST_SCAN_ART ? 384.0f / 512 : 1;
            dest->uv[3] = frame == POST_SCAN_ART ? 24.0f / POST_EFFECTS_SIZE : 28.0f / POST_EFFECTS_SIZE;
        } else if (frame == POST_WARNING_ART) {
            dest->texture = ~dest->texture;
            dest->uv[0] = 960.0f / 2048; dest->uv[1] = 944.0f / 1024;
            dest->uv[2] = 1280.0f / 2048; dest->uv[3] = 1008.0f / 1024;
        } else if (frame == POST_GLOW_ART) {
            dest->texture = ~dest->texture;
        } else if (frame >= POST_CLEAR_ART) {
            const float left = 960 + (frame - POST_CLEAR_ART) % 8 * 128;
            const float top = 600 + (frame - POST_CLEAR_ART) / 8 * 64;
            const float width = frame == POST_CLEAR_ART ? 40 : frame == POST_SCORE_ART ? 128 : 64;
            const float height = frame == POST_CLEAR_ART ? 32 : frame == POST_SCORE_ART ? 40 : 64;
            dest->uv[0] = left / 2048; dest->uv[1] = top / 1024;
            dest->uv[2] = (left + width) / 2048; dest->uv[3] = (top + height) / 1024;
        } else if (frame >= POST_EX_ART && frame <= POST_EX_DIM_ART) {
            const float top = (frame - POST_EX_ART) * 96.0f;
            dest->uv[0] = 1600.0f / 2048; dest->uv[1] = top / 1024;
            dest->uv[2] = 1952.0f / 2048; dest->uv[3] = (top + 96) / 1024;
        } else if (frame >= POST_FRAME) {
            const int column = (frame - POST_OPTIONS_ART) % 5, row = (frame - POST_OPTIONS_ART) / 5;
            const float left = frame == POST_FRAME ? 0 : frame < POST_LEFT_ART ? column * 400 : 720 + (frame - POST_LEFT_ART) * 96;
            const float top = frame == POST_FRAME || frame >= POST_LEFT_ART ? 600 : row * 300;
            const float width = frame == POST_FRAME ? 720 : frame < POST_LEFT_ART ? 400 : 96;
            const float height = frame == POST_FRAME ? 408 : frame < POST_LEFT_ART ? 300 : 128;
            dest->uv[0] = left / 2048; dest->uv[1] = top / 1024;
            dest->uv[2] = (left + width) / 2048; dest->uv[3] = (top + height) / 1024;
        }
        for (int corner = 0; corner < 4; corner++) {
            const float local_x = quad->corners[corner][0], local_y = quad->corners[corner][1] - 2;
            dest->corners[corner][0] = x + local_x * scale_x;
            dest->corners[corner][1] = y + local_y * scale_y + local_x * skew;
        }
    }
}

static inline void post_scan_quads(const PostTutorial *post, MenuOut *out) {
    const float center = 132 - fmodf(post->select.time, 6) * 80;
    const float top = fmaxf(-96, center - 12), bottom = fminf(120, center + 12);
    if (top >= bottom || out->count >= out->max) return;
    const int first = out->count;
    post_art_quad(post, out, POST_SCAN_ART, 0, center, 1, 1, 0, .75f);
    if (out->count == first) return;
    MessageQuad *quad = &out->quads[first];
    quad->uv[1] = (top - center + 12) / POST_EFFECTS_SIZE;
    quad->uv[3] = (bottom - center + 12) / POST_EFFECTS_SIZE;
    for (int corner = 0; corner < 4; corner++) quad->corners[corner][1] = corner < 2 ? top : bottom;
}

/* Card-local (origin at the card's centre, view row 272). */
static inline void post_record_quads(const PostTutorial *post, MenuOut *out, int stage) {
    /* Port addition: one check per character who cleared the stage, in Beck / Call / Ray colours, right-aligned. */
    static const float tints[PLAYER_CHARACTERS][3] = {{.27f, .65f, 1}, {1, .37f, .73f}, {.78f, .14f, .17f}};
    const StageProgress *progress = &post->progress;
    const uint32_t bit = 1u << stage;
    if (!(progress->cleared & bit)) return;
    unsigned marks = (progress->beck_cleared & bit ? 1u : 0) | (progress->call_cleared & bit ? 2u : 0) |
                     (progress->ray_cleared & bit ? 4u : 0);
    if (!marks) marks = 1;
    const int count = (int)(marks & 1) + (int)(marks >> 1 & 1) + (int)(marks >> 2 & 1);
    for (int character = 0, slot = 0; character < PLAYER_CHARACTERS; character++) {
        if (!(marks & (1u << character))) continue;
        const float local_x = 160 - 36.0f * (count - 1 - slot++);
        const int first = out->count;
        post_art_quad(post, out, POST_CLEAR_ART, local_x, -114, 1, 1, 0, 1);
        for (int index = first; index < out->count; index++)
            for (int channel = 0; channel < 3; channel++) out->quads[index].mul[channel] *= tints[character][channel];
    }
    if (!(progress->recorded & (1u << stage))) return;
    post_art_quad(post, out, POST_SCORE_ART, 108, 134, 1, 1, 0, 1);
    const int rank = (int)progress->rank[stage];
    if (rank >= 1 && rank <= 21) post_art_quad(post, out, POST_RANK_ART + rank - 1, 160, 136, 1, 1, 0, 1);
    uint32_t score = progress->score[stage];
    for (int digit = 0; digit < 7; digit++) {
        post_art_quad(post, out, POST_DIGIT_ART + score % 10, 124 - digit * 10, 137, .66f, .66f, 0, 1);
        score /= 10;
        if (!score) break;
    }
}

/* Scaleform's default perspective (_perspfov 55) about the view's centre: 480 / tan(27.5 degrees). */
#define POST_CARD_FOCAL 922.0644f
/* Vertical strips per card picture, so its texture follows the perspective. */
#define POST_CARD_STRIPS 8

/* A stage card's place: x of its centre, its turn about the vertical axis (StageSelectStageWindow _x, _yrotation). */
typedef struct { float x, cos, sin; } PostCard;

static inline PostCard post_card(const PostTutorial *post, int stage, int offset) {
    float x, rot;
    stage_select_card(&post->select, stage, offset, &x, &rot);
    return (PostCard){x, cosf(rot), sinf(rot)};
}

/* Card-local quads [first, out->count) turned and projected like Scaleform's _yrotation (Z = -X*sin), optionally split
   into vertical strips. */
static inline void post_card_project(const PostCard *card, MenuOut *out, int first, int strips) {
    const int count = out->count - first;
    if (count <= 0) return;
    if (strips > 1 && count <= 4) {
        MessageQuad source[4];
        memcpy(source, out->quads + first, (size_t)count * sizeof(*source));
        out->count = first;
        for (int index = 0; index < count; index++)
            for (int strip = 0; strip < strips && out->count < out->max; strip++) {
                const MessageQuad *from = &source[index];
                MessageQuad *quad = &out->quads[out->count++];
                const float t0 = (float)strip / strips, t1 = (float)(strip + 1) / strips, t[4] = {t0, t1, t1, t0};
                *quad = *from;
                for (int corner = 0; corner < 4; corner++) {
                    const float *a = from->corners[corner < 2 ? 0 : 3], *b = from->corners[corner < 2 ? 1 : 2];
                    quad->corners[corner][0] = a[0] + (b[0] - a[0]) * t[corner];
                    quad->corners[corner][1] = a[1] + (b[1] - a[1]) * t[corner];
                }
                quad->uv[0] = from->uv[0] + (from->uv[2] - from->uv[0]) * t0;
                quad->uv[2] = from->uv[0] + (from->uv[2] - from->uv[0]) * t1;
            }
    }
    for (int index = first; index < out->count; index++)
        for (int corner = 0; corner < 4; corner++) {
            float *point = out->quads[index].corners[corner];
            const float k = POST_CARD_FOCAL / (POST_CARD_FOCAL - point[0] * card->sin);
            point[1] = 272 + point[1] * k;
            point[0] = 480 + (card->x + point[0] * card->cos - 480) * k;
        }
}

/* A conservative screen rectangle inside the front card's opaque UVs, including its perspective strips. */
static inline int post_card_occluder(const PostTutorial *post, const MessageQuad *quads, int n,
                                     const float opaque[START_MAX_TEXTURES][4],
                                     const unsigned char valid[START_MAX_TEXTURES], int rect[4]) {
    if (post->hub != POST_STAGES) return 0;
    int last = n - 1;
    while (last >= 0) {
        const int texture = quads[last].texture;
        if (texture >= 0 && (texture < SELECT_CARD_COUNT || texture == post->ray_card_texture)) break;
        last--;
    }
    if (last < 0) return 0;
    const int texture = quads[last].texture;
    if (texture >= START_MAX_TEXTURES || !valid[texture]) return 0;
    int first = last;
    while (first > 0 && quads[first - 1].texture == texture) first--;
    const float *o = opaque[texture];
    float left = 0, right = 0, top = -FLT_MAX, bottom = FLT_MAX;
    int found = 0;
    for (int i = first; i <= last; i++) {
        const MessageQuad *q = &quads[i];
        const float (*c)[2] = q->corners;
        if (q->mul[3] < 1 || q->uv[2] <= q->uv[0] || q->uv[3] <= q->uv[1] ||
            c[0][0] != c[3][0] || c[1][0] != c[2][0] || c[1][0] <= c[0][0] ||
            c[3][1] <= c[0][1] || c[2][1] <= c[1][1]) return 0;
        const float u0 = fmaxf(o[0], q->uv[0]), u1 = fminf(o[2], q->uv[2]);
        if (u0 >= u1) continue;
        const float v0 = (fmaxf(o[1], q->uv[1]) - q->uv[1]) / (q->uv[3] - q->uv[1]);
        const float v1 = (fminf(o[3], q->uv[3]) - q->uv[1]) / (q->uv[3] - q->uv[1]);
        if (v0 >= v1) return 0;
        const float width = c[1][0] - c[0][0], du = q->uv[2] - q->uv[0];
        const float x0 = u0 == q->uv[0] ? c[0][0] : c[0][0] + width * ((u0 - q->uv[0]) / du);
        const float x1 = u1 == q->uv[2] ? c[1][0] : c[0][0] + width * ((u1 - q->uv[0]) / du);
        if (found && x0 > right) return 0;
        if (!found) left = x0;
        right = x1;
        found = 1;
        /* UV interpolation is affine on triangles 0,1,2 and 0,2,3, not bilinear across the quad.
           Bound both vertical edges AND their shared diagonal at each opaque V boundary. */
        static const int edges[3][2] = {{0, 3}, {1, 2}, {0, 2}};
        for (int edge = 0; edge < 3; edge++) {
            const float a = c[edges[edge][0]][1], b = c[edges[edge][1]][1];
            top = fmaxf(top, a + (b - a) * v0);
            bottom = fminf(bottom, a + (b - a) * v1);
        }
    }
    if (!found) return 0;
    rect[0] = (int)fmaxf(0, ceilf(left + 2)), rect[1] = (int)fmaxf(0, ceilf(top + 2));
    rect[2] = (int)fminf(960, floorf(right - 2)), rect[3] = (int)fminf(544, floorf(bottom - 2));
    return rect[2] - rect[0] > 16 && rect[3] - rect[1] > 16;
}

/* The focused button's 'over' glow (buttonLarge / button1 frames 10..69, looping): alpha .5, down to .1 over frames
   24..38, back up over 39..55; as the share of the full 'over' drawn over its dimmest copy. */
static inline float post_button_pulse(float focus_time) {
    const float tick = fmodf(focus_time * 60, 60);
    const float glow = tick < 14 ? .5f : tick < 28 ? .5f - .4f * (tick - 14) / 14 : tick < 29 ? .1f :
                       tick < 45 ? .1f + .4f * (tick - 29) / 16 : .5f;
    return (glow - .1f) / .4f;
}

/* A menu button: up, or - focused - its dimmest 'over' with the full 'over' faded in by the pulse. */
static inline void post_button(const PostTutorial *post, MenuOut *out, int up, int dim, int focused, float y,
                               float alpha) {
    if (!focused) {
        post_art_quad(post, out, up, 480, y, 1, 1, 0, alpha);
        return;
    }
    post_art_quad(post, out, dim, 480, y, 1, 1, 0, alpha);
    post_art_quad(post, out, up + 1, 480, y, 1, 1, 0, alpha * post_button_pulse(post->select.focus_time));
}

/* Start! split into two or three portrait buttons inside its own frame (the Start! background narrowed, with the
   CharacterSelect icon): the chosen one is 'over' (pulsing) while the start row has the focus; the other icons are
   dimmed. */
static inline void post_character_buttons(const PostTutorial *post, MenuOut *out, float y, float alpha) {
    const unsigned set = post_character_set(post);
    const int count = (int)(set & 1) + (int)(set >> 1 & 1) + (int)(set >> 2 & 1);
    const int button = POST_CHARA_BUTTON_ART + (count == 3 ? 0 : 2);
    const float spacing = POST_CHARA_RECTS[button - POST_CHARA_BUTTON_ART][2];
    for (int character = 0; character < PLAYER_CHARACTERS; character++) {
        if (!(set & (1u << character))) continue;
        const int chosen = character == post->character;
        const float x = 480 + spacing * (post_character_slot(post, character) - (count - 1) * .5f);
        if (chosen && post->select.action == 0) {
            post_art_quad(post, out, POST_CHARA_DIM_ART + (count == 3 ? 0 : 1), x, y, 1, 1, 0, alpha);
            post_art_quad(post, out, button + 1, x, y, 1, 1, 0, alpha * post_button_pulse(post->select.focus_time));
        } else post_art_quad(post, out, button, x, y, 1, 1, 0, alpha);
        const int first = out->count;
        post_art_quad(post, out, POST_CHARA_ICON_ART + character, x, y, 1, 1, 0, alpha);
        if (!chosen && out->count > first)
            for (int channel = 0; channel < 3; channel++) out->quads[first].mul[channel] = .75f;
    }
}

static inline int post_art_quads(const PostTutorial *post, MessageQuad *quads, int max) {
    if (!post->loaded || post->ex.open) return 0;
    MenuOut out = {quads, 0, max, NULL};
    if (atomic_load(&post->cinematic)) {
        if (!post->lab.map_started) post_art_quad(post, &out, POST_FRAME, 480, 272, 1, 1, 0, 1);
        return out.count;
    }
    if (post->hub != POST_STAGES) {
        const float pulse = sinf(post->time * 6.2831853f);
        post_art_quad(post, &out, POST_OPTIONS_ART + (post->hub == POST_OPTIONS ? post->hub_item : 0),
                      426 + (-1 - post->lab.hub_position) * 960, 210, .8f, .8f, 0, 1);
        const float ex_x = POST_EX_BUTTON_X + (1 - post->lab.hub_position) * 960;
        post_art_quad(post, &out, POST_EX_TILE_ART, ex_x, 210, .8f, .8f, 0, 1);
        if (post->hub == POST_EX && post->ex.loaded) {
            post_art_quad(post, &out, POST_EX_DIM_ART, ex_x, POST_EX_BUTTON_Y, 1, 1, 0, 1);
            post_art_quad(post, &out, POST_EX_OVER_ART, ex_x, POST_EX_BUTTON_Y, 1, 1, 0, post_button_pulse(post->time));
        } else post_art_quad(post, &out, POST_EX_UP_ART, ex_x, POST_EX_BUTTON_Y, 1, 1, 0, post->ex.loaded ? 1 : .65f);
        if (post->hub > POST_OPTIONS) post_art_quad(post, &out, POST_LEFT_ART, 92 - pulse * 4, 192, 1, 1, 0, .85f + .15f * pulse);
        if (post->hub < POST_EX) post_art_quad(post, &out, POST_RIGHT_ART, 868 + pulse * 4, 192, 1, 1, 0, .85f + .15f * pulse);
        return out.count;
    }
    for (int distance = 4; distance >= 0; distance--) {
        for (int side = -1; side <= 1; side += 2) {
            if (!distance && side == 1) continue;
            const int stage = stage_select_at(&post->select, side * distance);
            if (stage < 0) continue;
            const PostCard card = post_card(post, stage, side * distance);
            const float glow = stage_select_glow(&post->select, stage);
            if (glow > 0) {
                const int first = out.count;
                post_art_quad(post, &out, POST_GLOW_ART, 0, 0, 1, 1, 0, glow);
                post_card_project(&card, &out, first, 1);
            }
            int first = out.count;
            post_art_quad(post, &out, stage == STAGE_RAY ? STAGE_CITY : stage, 0, 0, 1, 1, 0, 1);
            if (stage == STAGE_RAY)
                for (int quad = first; quad < out.count; quad++) out.quads[quad].texture = post->ray_card_texture;
            post_card_project(&card, &out, first, POST_CARD_STRIPS);
            first = out.count;
            if (!distance && post->select.mode == SELECT_BROWSE) post_scan_quads(post, &out);
            if (stage >= 1 && stage <= 8 && !(post->progress.cleared & (1u << stage)))
                post_art_quad(post, &out, POST_WARNING_ART, 0, -112, 1, 1, 0, 1);
            if (stage >= 1 && stage <= 8 && !(post->progress.cleared & (1u << stage)) &&
                post->select.info_alpha[stage] > 0)
                post_art_quad(post, &out, SELECT_CARD_COUNT + 4 + stage, 0, -37, 1, 1, 0,
                              post->select.info_alpha[stage]);
            post_record_quads(post, &out, stage);
            post_card_project(&card, &out, first, 1);
        }
    }
    /* The submenu (sprite 174 in the card, 12 px down): a black rectangle over the card's screen fading in to .66
       over 9 ticks, the accent, then buttonLarge (Start!) and button1/button2 (Explain, Advice) - spread over three
       rows with Advice, over two (the Layout2 placements) without. */
    if (post->select.mode == SELECT_ACTION || post->select.mode == SELECT_EXPLAIN) {
        const float ticks = post->select.action_time * 60;
        post_art_quad(post, &out, POST_DIM_ART, 480, 284, 382, 216, 0, .66f * fminf(1, ticks / 9));
        const int accent_frame = ticks < POST_SUBMENU_FRAMES ? (int)ticks : 45 + (int)fmodf(ticks - 45, 105);
        post_art_quad(post, &out, POST_SUBMENU_ART + accent_frame, 480, 284, .87f, 1, 0, 1);
        const int advice = stage_select_advice(&post->select, post->stages), action = post->select.action;
        const float start_y = advice ? 244 : 264, explain_y = advice ? 304 : 324;
        const float start_alpha = stage_playable(post->select.stage) ? 1 : .65f;
        if (post_character_set(post) & ~1u) post_character_buttons(post, &out, start_y, start_alpha);
        else post_button(post, &out, POST_START_ART, POST_START_DIM_ART, action == 0, start_y, start_alpha);
        post_button(post, &out, POST_EXPLAIN_ART, POST_EXPLAIN_DIM_ART, action == 1, explain_y,
                    post->stages[post->select.stage].count > 0 ? 1 : .65f);
        if (advice) post_button(post, &out, POST_ADVICE_ART, POST_ADVICE_DIM_ART, action == 2, 344, 1);
    }
    return out.count;
}

/* The EX page's progress summary under its button, sliding with the page. */
static inline void post_ex_stats(const PostTutorial *post, const MenuArt *art, MenuOut *out) {
    static const float white[3] = {1, 1, 1}, cyan[3] = {.55f, .95f, 1};
    const float x = POST_EX_BUTTON_X + (1 - post->lab.hub_position) * 960;
    if (x < -200 || x > 1160) return;
    const ExCampaign c = ex_campaign(&post->progress, post->ray_card_texture >= 0);
    char values[5][32];
    int completed = 0;
    for (int k = 0; k < post->ex.challenge_count && k < CHALLENGE_RECORDS; k++)
        completed += (int)(post->records.cleared >> k & 1);
    snprintf(values[0], sizeof(values[0]), "%d / %d", completed, post->ex.challenge_count);
    ex_boss_rush_time(values[1], sizeof(values[1]), post->records.boss_rush_best);
    snprintf(values[2], sizeof(values[2]), "%d / %d", c.cleared, c.stages);
    snprintf(values[3], sizeof(values[3]), "%llu", (unsigned long long)c.total);
    snprintf(values[4], sizeof(values[4]), "%d / %d", c.s_ranks, c.stages);
    const char *labels[5] = {"Challenges completed", "Boss Rush best time", "Stages cleared", "Total best score",
                             "S ranks"};
    for (int k = 0; k < 5; k++) {
        if (!post->ex.loaded && k < 2) continue;
        const float y = 214 + k * 30;
        ex_label(art, out, MS_GUIDE_TEXT, x - 164, y, 0, labels[k], cyan, 1);
        ex_label(art, out, MS_GUIDE_TEXT, x + 164, y, 1, values[k], white, 1);
    }
}

/* The EX Mode screen's values and guide (its art comes from ex_mode_quads with the ex-mode.bin textures). */
static inline int post_ex_text_quads(const PostTutorial *post, const MenuArt *art, MessageQuad *quads, int max) {
    const char *names[SELECT_STAGE_COUNT];
    for (int stage = 0; stage < SELECT_STAGE_COUNT; stage++) names[stage] = post->stages[stage].name;
    return ex_mode_text_quads(&post->ex, art, &post->progress, names, post->ray_card_texture >= 0, quads, max);
}

/* A shoulder button's icon (a menu piece placed elsewhere, moved and scaled to the guide's 30 px) and its label at x
   (relative to the guide text); returns where the next entry starts. */
static inline float post_guide_shoulder(const MenuArt *art, MenuOut *out, int piece, float x, const char *label) {
    const MenuSpot *spot = &art->spots[MS_GUIDE_TEXT];
    const float mid = spot->y + .5f * art->fonts[spot->font].cell;
    float b[4];
    if (menu_piece_bounds(art, piece, b) && b[3] > b[1]) {
        const float scale = 30.0f / (b[3] - b[1]), width = (b[2] - b[0]) * scale;
        menu_piece(art, out, piece, spot->x + x + .5f * width - .5f * (b[0] + b[2]), mid - .5f * (b[1] + b[3]), scale,
                   scale, 1);
        x += width + 6.0f;
    }
    return x + menu_art_text(art, out, MS_GUIDE_TEXT, x, 0, label, strlen(label), (float[3]){1, 1, 1}, 1) + 28.0f;
}

static inline float post_files_guide(const MenuArt *art, MenuOut *out, float x) {
    const float white[3] = {1, 1, 1};
    x += menu_art_text(art, out, MS_GUIDE_TEXT, x, 0, "[START]", 7, white, 1) + 6.0f;
    return x + menu_art_text(art, out, MS_GUIDE_TEXT, x, 0, "Save Progress", 13, white, 1);
}

static inline float post_hub_guide(const PostTutorial *post, const MenuArt *art, MenuOut *out) {
    const MenuSpot *spot = &art->spots[MS_GUIDE_TEXT];
    menu_piece(art, out, MP_GUIDE_BAND, art->spots[MS_GUIDE_BAND].x, art->spots[MS_GUIDE_BAND].y, 1, 1, 1);
    menu_piece(art, out, MP_GUIDE_CROSS, spot->x, spot->y + .5f * art->fonts[spot->font].cell, 1, 1, 1);
    menu_label(art, out, MS_GUIDE_TEXT, 24, 0, "Confirm", (float[3]){1, 1, 1}, 1);
    float x = 210;
    if (post->hub != POST_OPTIONS)
        x = post_guide_shoulder(art, out, MP_OPT_L, x, post->hub == POST_EX ? "Stage Select" : "Options");
    if (post->hub != POST_EX)
        x = post_guide_shoulder(art, out, MP_OPT_R, x, post->hub == POST_OPTIONS ? "Stage Select" : "EX Mode");
    return x;
}

enum { POST_TOUCH_FILES = 32 };

static inline int post_files_hit(const PostTutorial *post, const MenuArt *art, float x, float y) {
    if (!art || y < 498 || !post_hub_files_available(post)) return 0;
    MenuOut measure = {0};
    const float left = post_hub_guide(post, art, &measure);
    const float right = post_files_guide(art, &measure, left);
    x -= art->spots[MS_GUIDE_TEXT].x;
    return x >= left - 6 && x <= right + 6;
}

static inline void post_ex_button_label(const PostTutorial *post, const MenuArt *art, MenuOut *out) {
    if (!art || post->hub == POST_STAGES || post->art.frame_count < POST_TEXT_ART_COUNT ||
        atomic_load(&post->cinematic)) return;
    const int first = out->count;
    const float alpha = post->ex.loaded ? 1 : .65f;
    const int font_index = art->spots[MS_GUIDE_TEXT].font;
    const MessageFont *font = &art->fonts[font_index < 0 ? 0 : font_index];
    const char *text = language_lookup("EX Mode", 7, NULL);
    if (text && g_language.selected >= LANGUAGE_LATIN_COUNT && g_language_font.pitch > 0) {
        const MessageField field = {.width = 100000};
        out->count = msg_unicode_quads(font, &field, text, out->quads, out->count, out->max);
        for (int quad = first; quad < out->count; quad++) out->quads[quad].mul[3] = alpha;
    } else menu_art_text(art, out, MS_GUIDE_TEXT, 0, 0, "EX Mode", 7, (float[3]){1, 1, 1}, alpha);
    if (out->count == first) return;
    float left = out->quads[first].corners[0][0], right = left;
    float top = out->quads[first].corners[0][1], bottom = top;
    for (int quad = first; quad < out->count; quad++) for (int vertex = 0; vertex < 4; vertex++) {
        left = fminf(left, out->quads[quad].corners[vertex][0]);
        right = fmaxf(right, out->quads[quad].corners[vertex][0]);
        top = fminf(top, out->quads[quad].corners[vertex][1]);
        bottom = fmaxf(bottom, out->quads[quad].corners[vertex][1]);
    }
    if (right <= left || bottom <= top) return;
    const float scale = fminf(300 / (right - left), 15 / (bottom - top));
    const float x = POST_EX_BUTTON_X + (1 - post->lab.hub_position) * 960;
    for (int quad = first; quad < out->count; quad++) for (int vertex = 0; vertex < 4; vertex++) {
        out->quads[quad].corners[vertex][0] = x + (out->quads[quad].corners[vertex][0] - (left + right) * .5f) * scale;
        out->quads[quad].corners[vertex][1] = POST_EX_BUTTON_Y +
            (out->quads[quad].corners[vertex][1] - (top + bottom) * .5f) * scale;
    }
}

/* A translated label in the menu's largest font at `size` stage pixels, centred on (local_x, local_y) of art drawn like
   post_art_quad at (x, y) with scale and skew; squeezed horizontally to max_width (local pixels) when needed. */
static inline void post_text(const MenuArt *art, MenuOut *out, const char *english, float local_x, float local_y,
                             float size, float max_width, float x, float y, float sx, float sy, float skew,
                             const float rgb[3], float alpha) {
    if (!art->font_count || alpha <= 0) return;
    const MessageFont *f = &art->fonts[art->font_count - 1];
    const char *text = language_text(english);
    const int first = out->count;
    int lit = 0;
    const float width = menu_language_line(art, out, f, text, strlen(text), 0, 0, rgb, alpha, &lit, 1);
    const float k = size / f->size, squeeze = width * k > max_width ? max_width / (width * k) : 1;
    for (int quad = first; quad < out->count; quad++) for (int vertex = 0; vertex < 4; vertex++) {
        float *corner = out->quads[quad].corners[vertex];
        const float lx = local_x + (corner[0] - width * .5f) * k * squeeze;
        const float ly = local_y + (corner[1] - .5f * f->cell) * k;
        corner[0] = x + lx * sx;
        corner[1] = y + (ly - 2) * sy + lx * skew;
    }
}

/* Stage titles, the submenu's button captions and the options panel's labels, which new exports leave to the game. */
static inline void post_label_quads(const PostTutorial *post, const MenuArt *art, MenuOut *out) {
    static const float white[3] = {1, 1, 1}, cyan[3] = {0, 1, 1};
    if (!art || post->art.frame_count != POST_LABEL_ART_COUNT || atomic_load(&post->cinematic)) return;
    if (post->hub != POST_STAGES) {
        static const char *const labels[3] = {"Options", "Back to Title", "Exit Game"};
        const float x = 426 + (-1 - post->lab.hub_position) * 960;
        for (int k = 0; k < 3; k++)
            post_text(art, out, labels[k], 45, (k - 1) * 100.0f, 36.8f, 330, x, 210, .8f, .8f, 0, white, 1);
        return;
    }
    /* Drawn over every card, so only the centre card's and its neighbours' (until halfway on to the next place): the
       titles further out are behind nearer cards. */
    for (int distance = 2; distance >= 0; distance--) {
        for (int side = -1; side <= 1; side += 2) {
            if (!distance && side == 1) continue;
            const int stage = stage_select_at(&post->select, side * distance);
            if (stage < 0 || (stage == STAGE_RAY && !post->ray_title) || !post->stages[stage].name) continue;
            const PostCard card = post_card(post, stage, side * distance);
            if (fabsf(card.x - 480) > 302) continue;
            const int first = out->count;
            /* stageName: centred in its field around card x 150 of 440, its top 17 px down */
            post_text(art, out, post->stages[stage].name, -70, -132, 30, 300, 0, 0, 1, 1, 0, cyan, 1);
            post_card_project(&card, out, first, 1);
        }
    }
    if (post->select.mode == SELECT_BROWSE || post->select.mode == SELECT_BRIEFING) return;
    const int advice = stage_select_advice(&post->select, post->stages);
    const float start_y = advice ? 244 : 264, explain_y = advice ? 304 : 324;
    if (!(post_character_set(post) & ~1u))
        post_text(art, out, "Start!", 0, 0, 22, 230, 480, start_y, 1, 1, 0, white,
                  stage_playable(post->select.stage) ? 1 : .65f);
    post_text(art, out, "Explain", 0, 0, 22, 230, 480, explain_y, 1, 1, 0, white,
              post->stages[post->select.stage].count > 0 ? 1 : .65f);
    if (advice) post_text(art, out, "Advice", 0, 0, 22, 230, 480, 344, 1, 1, 0, white, 1);
}

static inline int post_guide_quads(const PostTutorial *post, const MenuArt *art, MessageQuad *quads, int max) {
    MenuOut out = {quads, 0, max, NULL};
    if (!post->ex.open) post_label_quads(post, art, &out);
    if (post->hub == POST_STAGES && stage_select_message(&post->select)) return out.count;
    if (post->ex.open) return post_ex_text_quads(post, art, quads, max);
    post_ex_button_label(post, art, &out);
    if (post->hub != POST_STAGES && !post->confirmation) post_ex_stats(post, art, &out);
    if (post->confirmation) {
        PauseMenu popup = {.time = 1, .select_time = 0, .decide_time = -1, .item = post->choice};
        const char *question = post->confirmation == POST_CONFIRM_SAVE ? "\n\n\nSave your progress?" :
                       post->confirmation == 2 ? "\n\n\nReturn to the title screen?" : "\n\n\nExit game?";
        menu_popup(art, &out, &popup, question, "Yes", "No");
    }
    if (post->hub == POST_STAGES || post->confirmation) menu_guide(art, &out, "Cancel", NULL);
    else {
        const float guide_x = post_hub_guide(post, art, &out);
        if (post_hub_files_available(post)) post_files_guide(art, &out, guide_x);
    }
    return out.count;
}

#endif