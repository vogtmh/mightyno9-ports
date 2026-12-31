#ifndef MN9_PAUSE_MENU_H
#define MN9_PAUSE_MENU_H
#include "language.h"
#include "port/render_size.h"
/* Pause menu and game options shared by the Vita and desktop builds: the logic of the original Pause, GameOption,
   PopUp, Tips and FileSelect movies (src/menu_art.h draws them). Pages: the pause buttons, the tabbed options screen
    (General / Graphics / Controls / Tips / Cheats, also opened from the title), the "Leave the stage?" confirmation, the tip viewer, the
   three save files and their "Load / Overwrite" question. */

typedef struct {
    int msaa, shadows, animations;  /* animations: level emitters (fires, smoke) */
    int flame_opacity;              /* percent, FLAME_OPACITY_STEP steps; 0 = glow only */
    int overlay;                    /* PAUSE_PERF_* (persisted with overlay_version=2, see pause_perf_migrate) */
    int lamps;                      /* street lamp light on the scene (the lamps glow either way) */
    int unlimited_life, all_weapons; /* Cheats tab */
    int retro_hero;                 /* Beck's Retro Hero look and sounds (only while the DLC files exist) */
    int retro_bgm;                  /* the music's 8-bit arrangements (the original's Audio option "Retro BGM") */
    int absorb_effects;             /* absorb percents, combos and the HUD counter (the original's "bDispAbsorbEff") */
    int unlock_stages, unlock_ray;  /* Cheats tab: every stage in the selection; Ray without clearing her stage */
    int text_language, audio_language;
    int bloom;                      /* BLOOM_OFF / BLOOM_SIMPLE (cheap extract, no blur) / BLOOM_FULL */
    int cheats_menu;                /* visibility only; saved cheats remain active */
    int unlimited_ammo;             /* Cheats tab: no weapon energy or challenge bullets spent */
    int fps_limit;
    int controller_rumble;
    int no_knockback;               /* Cheats tab */
    int underwater_effect;         /* UNDERWATER_*: Water Works refraction only */
    int radiation_beam;             /* RADIATION_*: how Trinity's Convergence Radiation is drawn */
    int desktop_resolution, desktop_fullscreen; /* preset height (0 = display maximum), fullscreen boolean */
    int diagnostic_log;             /* full log.txt and the overlay's perf/ files; off, only errors are logged */
} GraphicsSettings;

#ifdef __ANDROID__
#define PAUSE_ABOUT_CREDIT "Android port by Maximilian Vogt"
#elif defined(MN9_MACOS_GAME)
#define PAUSE_ABOUT_CREDIT "macOS port by Maximilian Vogt"
#elif defined(MN9_PORTABLE_DESKTOP) && defined(_WIN32)
#define PAUSE_ABOUT_CREDIT "Windows port by Maximilian Vogt"
#elif defined(MN9_PORTABLE_DESKTOP)
#define PAUSE_ABOUT_CREDIT "Linux port by Maximilian Vogt"
#else
#define PAUSE_ABOUT_CREDIT "PS Vita port by Maximilian Vogt"
#endif
#define PAUSE_ABOUT_URL "https://github.com/vogtmh/mightyno9-ports"

#define FLAME_OPACITY_DEFAULT 50
#define FLAME_OPACITY_STEP 25
enum { BLOOM_OFF, BLOOM_SIMPLE, BLOOM_FULL, BLOOM_MODES };
enum { UNDERWATER_OFF, UNDERWATER_LOW, UNDERWATER_HIGH, UNDERWATER_MODES };
#define UNDERWATER_DEFAULT UNDERWATER_LOW
/* Saved values. The percentages draw that part of the squares, enlarged to cover the same area. */
enum { RADIATION_SQUARES, RADIATION_CUBES, RADIATION_SQUARES_HALF, RADIATION_SQUARES_QUARTER, RADIATION_MODES };
#ifdef __vita__
#define RADIATION_DEFAULT RADIATION_SQUARES_HALF
/* No Cubes: up to 415,000 triangles a frame. */
#define RADIATION_CHOICES (1u << RADIATION_SQUARES_QUARTER | 1u << RADIATION_SQUARES_HALF | 1u << RADIATION_SQUARES)
#else
#define RADIATION_DEFAULT RADIATION_CUBES
#define RADIATION_CHOICES (1u << RADIATION_SQUARES | 1u << RADIATION_CUBES)
#endif
/* The next offered mode, cheapest first. */
static inline int radiation_cycle(unsigned choices, int mode, int direction) {
    static const int order[RADIATION_MODES] = {RADIATION_SQUARES_QUARTER, RADIATION_SQUARES_HALF, RADIATION_SQUARES,
                                               RADIATION_CUBES};
    int at = 0;
    while (at < RADIATION_MODES - 1 && order[at] != mode) at++;
    for (int k = 0; k < RADIATION_MODES; k++) {
        at = (at + direction + RADIATION_MODES) % RADIATION_MODES;
        if (choices >> order[at] & 1u) return order[at];
    }
    return mode;
}
static inline float radiation_density(int mode) {
    return mode == RADIATION_SQUARES_HALF ? .5f : mode == RADIATION_SQUARES_QUARTER ? .25f : 1.0f;
}
#define FPS_LIMIT_DEFAULT 60
static const int FPS_LIMITS[] = {30, 60, 90, 120, 0};
enum { FPS_LIMIT_COUNT = sizeof(FPS_LIMITS) / sizeof(*FPS_LIMITS) };

static inline int pause_fps_limit_index(int fps) {
    for (int i = 0; i < FPS_LIMIT_COUNT; i++)
        if (FPS_LIMITS[i] == fps) return i;
    return -1;
}

static inline const char *pause_fps_limit_label(int fps) {
    static const char *const labels[FPS_LIMIT_COUNT] = {"30", "60", "90", "120", "Uncapped"};
    const int i = pause_fps_limit_index(fps);
    return labels[i < 0 ? pause_fps_limit_index(FPS_LIMIT_DEFAULT) : i];
}

static inline unsigned pause_fps_limit_bit(int fps) {
    const int i = pause_fps_limit_index(fps);
    return i < 0 ? 0 : 1u << i;
}

static inline int pause_fps_limit_resolve(unsigned available, int fps) {
    if (!available || (available & pause_fps_limit_bit(fps))) return fps;
    if (available & pause_fps_limit_bit(FPS_LIMIT_DEFAULT)) return FPS_LIMIT_DEFAULT;
    for (int i = 0; i < FPS_LIMIT_COUNT; i++)
        if (available & (1u << i)) return FPS_LIMITS[i];
    return FPS_LIMIT_DEFAULT;
}

static const GraphicsSettings GRAPHICS_DEFAULTS = {1, 1, 1, FLAME_OPACITY_DEFAULT, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0,
                                                   BLOOM_FULL, 0, 0, FPS_LIMIT_DEFAULT, 0, 0, UNDERWATER_DEFAULT,
                                                   RADIATION_DEFAULT, 0, 0, 0};

enum { PAUSE_PAGE_MAIN, PAUSE_PAGE_OPTIONS, PAUSE_PAGE_CONFIRM, PAUSE_PAGE_TIP, PAUSE_PAGE_FILES, PAUSE_PAGE_FILE_CONFIRM,
       PAUSE_PAGE_FILE_DELETE, PAUSE_PAGE_FILE_ERROR, PAUSE_PAGE_ABOUT };
enum { PAUSE_RESUME, PAUSE_OPTIONS, PAUSE_FILES, PAUSE_RESTART, PAUSE_RETIRE, PAUSE_NEXT_CHECKPOINT, PAUSE_MAIN_ITEMS };
enum { OPT_GENERAL, OPT_GRAPHICS, OPT_CONTROLS, OPT_TIPS, OPT_CHEATS, OPT_TABS };
/* Stable setting IDs, NOT visible row numbers. Hidden renderer settings keep their IDs and fields. */
enum { PAUSE_DESKTOP_RESOLUTION = 1, PAUSE_DESKTOP_FULLSCREEN = 2 };
enum { GFX_MSAA, GFX_SHADOWS, GFX_ANIMATIONS, GFX_FLAMES, GFX_LAMPS, GFX_OVERLAY, GFX_RETRO_BGM, GFX_ABSORB,
    GFX_RETRO_HERO, GFX_TEXT_LANGUAGE, GFX_AUDIO_LANGUAGE, GFX_BLOOM, GFX_FPS_LIMIT, GFX_CONTROLLER_RUMBLE,
    GFX_RESOLUTION, GFX_UNDERWATER_EFFECT, GFX_WINDOW_MODE, GFX_RADIATION_BEAM, GFX_DIAGNOSTIC_LOG,
    GFX_ITEMS };
static inline int pause_settings_tab(int tab) { return tab == OPT_GENERAL || tab == OPT_GRAPHICS; }
/* Saved mode IDs: append new modes to keep existing settings. LOG adds per-window summaries to the log file;
   DEBUG shows the developer panel with the L+Select renderer toggles. Other modes use src/perf_overlay.h. */
enum { PAUSE_PERF_OFF, PAUSE_PERF_FPS, PAUSE_PERF_GRAPH, PAUSE_PERF_DETAILS, PAUSE_PERF_LOG, PAUSE_PERF_DEBUG,
       PAUSE_PERF_PERFORMANCE, PAUSE_PERF_MODES };

/* settings.txt overlay value of an older overlay_version: 0 (1 Full, 2 Log) and 1 (1 Log, 2 Full, "fps" separate). */
static inline int pause_perf_migrate(int version, int overlay, int show_fps) {
    if (version >= 2) return overlay >= 0 && overlay < PAUSE_PERF_MODES ? overlay : PAUSE_PERF_OFF;
    if (version < 1 && (overlay == 1 || overlay == 2)) overlay = 3 - overlay;
    return overlay == 1 ? PAUSE_PERF_LOG : overlay == 2 ? PAUSE_PERF_DEBUG : show_fps ? PAUSE_PERF_FPS : PAUSE_PERF_OFF;
}
/* The mode in effect: without the diagnostic log there is nothing for LOG to record, so it only shows the FPS. */
static inline int pause_perf_mode(const GraphicsSettings *g) {
    return g->overlay == PAUSE_PERF_LOG && !g->diagnostic_log ? PAUSE_PERF_FPS : g->overlay;
}
/* Performance test entries are buttons, not toggles. Some load a stage; diagnostics can run in place. */
enum { CHEAT_LIFE, CHEAT_NO_KNOCKBACK, CHEAT_AMMO, CHEAT_WEAPONS, CHEAT_STAGES, CHEAT_RAY,
       CHEAT_PERF_CITY, CHEAT_PERF_RT, CHEAT_PERF_OIL, CHEAT_PERF_EGP, CHEAT_PERF_EGP_BLOOM, CHEAT_PERF_MINE, CHEAT_PERF_WWB,
       CHEAT_PERF_HIW, CHEAT_PERF_MIB, CHEAT_PERF_PRISON, CHEAT_PERF_TUNNEL,
       CHEAT_PERF_HUB, CHEAT_STAGE_LOAD, CHEAT_PERF_FACTORY, CHEAT_PERF_FACTORY_BG, CHEAT_PERF_BOSS_CARDS,
       CHEAT_PERF_AUTOSAVE, CHEAT_PERF_RAY, CHEAT_PERF_RAY_ROUTE, CHEAT_PERF_RAY_EX_STOCK, CHEAT_PERF_RAY_LASER,
       CHEAT_PERF_COLO_ROUTE, CHEAT_PERF_TRINITY_CARD, CHEAT_PERF_COLO_ARENA, CHEAT_PERF_TRINITY_FIGHT,
       CHEAT_PERF_BEAM, CHEAT_PERF_SWEEP, CHEAT_PERF_TRINITY_PARTS, CHEAT_PERF_TRINITY_CLOUD_FX,
       CHEAT_PERF_TRINITY_CLOUD_INSTANCING, CHEAT_PERF_TRINITY_BUBBLES, CHEAT_PERF_COLO_EFFECTS, CHEAT_STAGE_TIMES,
       CHEAT_PERF_GAME, CHEAT_ITEMS };
enum { CHEAT_TESTS = CHEAT_RAY + 1, CHEAT_MENU_ITEMS };
enum { PAUSE_TEST_ROOT = CHEAT_ITEMS, PAUSE_TEST_OVERALL, PAUSE_TEST_STAGES, PAUSE_TEST_STAGE_SPECIFIC,
       PAUSE_TEST_EGP, PAUSE_TEST_PRISON, PAUSE_TEST_FACTORY, PAUSE_TEST_RAY, PAUSE_TEST_COLO };
enum { OPT_BACK, OPT_DEFAULT, OPT_SWAP = OPT_DEFAULT };  /* the second footer slot depends on the tab */
enum { PAUSE_ACT_NONE, PAUSE_ACT_RESUME, PAUSE_ACT_RESTART, PAUSE_ACT_RETIRE, PAUSE_ACT_SETTINGS, PAUSE_ACT_CLOSE,
    PAUSE_ACT_SAVE, PAUSE_ACT_LOAD, PAUSE_ACT_DELETE, PAUSE_ACT_PERF_TEST, PAUSE_ACT_NEXT_CHECKPOINT,
    PAUSE_ACT_SWAP_CONTROLS };
enum { PAUSE_SOUND_NONE, PAUSE_SOUND_CURSOR, PAUSE_SOUND_SELECT, PAUSE_SOUND_CANCEL };
#define TIP_COLUMNS 3          /* GameOption tipsAll: tips1, tips2, tips3 on the first row */
#define PAUSE_DECIDE_TICKS 10  /* a button's 'down' frames 70..79 run before its action */
#define PAUSE_MAX_TIPS 64
#define PAUSE_MANUAL_SLOTS 3
#define PAUSE_AUTOSAVE_SLOT PAUSE_MANUAL_SLOTS
#define PAUSE_SLOTS (PAUSE_MANUAL_SLOTS + 1)
#define PAUSE_FILE_FORMS 8

/* What a save file shows (FileSelectStart.InitSaveDataInfo). */
typedef struct {
    int used;
    unsigned seconds, score;
    unsigned forms;  /* SPWGetFlagArray: bit 0 is No1. */
} PauseSlot;

/* One frame of menu input (button edges). tab_left / tab_right: the shoulder buttons. */
typedef struct {
    int up, down, left, right, select, back, tab_left, tab_right;
} PauseInput;

static inline int pause_stick_axis(float value, int held) {
    if (value <= -0.5f) return -1;
    if (value >= 0.5f) return 1;
    if (held < 0 && value < -0.3f) return -1;
    if (held > 0 && value > 0.3f) return 1;
    return 0;
}

static inline void pause_menu_stick(PauseInput *input, int held[2], float horizontal, float vertical) {
    const int next_horizontal = pause_stick_axis(horizontal, held[0]);
    const int next_vertical = pause_stick_axis(vertical, held[1]);
    input->left |= next_horizontal < 0 && next_horizontal != held[0];
    input->right |= next_horizontal > 0 && next_horizontal != held[0];
    input->up |= next_vertical < 0 && next_vertical != held[1];
    input->down |= next_vertical > 0 && next_vertical != held[1];
    held[0] = next_horizontal;
    held[1] = next_vertical;
}

typedef struct {
    int page;
    /* main: visible row; options: page row, then the bottom buttons; confirm: 0 Yes, 1 No;
       tip: page dot, tip_pages[tip] = the close button; files: file, PAUSE_SLOTS = Back; file confirm: 0 Load, 1 the
       other button */
    int item;
    int challenge;   /* the running EX challenge: the window makes room for its info box (src/ex_detail.h) */
    int cinematic;   /* opened during a cutscene: no "Load / Save" or "Restart checkpoint" */
    int from_title;  /* options opened from the title: backing out closes the menu */
    int can_next_checkpoint;  /* set by the build for a safe, later campaign checkpoint */
    int tab, tab_focus;
    int tab_scroll_right;
    float tab_scroll;  /* 0..1: from the start to the end of the tab strip */
    int controls_swap_available, controls_swapped;  /* Android with a physical controller */
    int cheats_menu;
    int performance_tests;  /* current PAUSE_TEST_* folder, or zero on the Cheats tab itself */
    int test_first_row;
    int tip, tip_count;
    int tip_pages[PAUSE_MAX_TIPS];
    PauseSlot slot[PAUSE_SLOTS];  /* filled in by the build */
    int can_save;                 /* the game may be saved now (else files can only be loaded) */
    int file;                     /* the file chosen last */
    int save_only, file_delete;
    int retro_hero;               /* the Retro Hero DLC files exist: show its General row (set by the build) */
    unsigned fps_limits;          /* Android-supported FPS_LIMITS, zero hides the row */
    int underwater_effect_available; /* show the refraction selector on Mac */
    unsigned radiation_choices;   /* RADIATION_* bits offered for Convergence Radiation, zero hides the row */
    char render_resolution[24];   /* actual render target (WIDTHxHEIGHT), filled in by the build */
    PortRenderSize desktop_limit; /* both dimensions positive to enable desktop display controls */
    int desktop_default_resolution, desktop_default_fullscreen;
    unsigned desktop_changes;     /* explicit selections, independent of session launch overrides */
    unsigned text_languages, audio_languages;
    const char *file_error;
    /* seconds since the page opened / the selection moved / a button was pressed (< 0: none) */
    float time, select_time, decide_time;
    int sound;  /* PAUSE_SOUND_* to play for this update */
} PauseMenu;

static inline int pause_main_hidden(const PauseMenu *m, int action) {
    if (action == PAUSE_NEXT_CHECKPOINT)
        return !m->cheats_menu || !m->can_next_checkpoint || m->cinematic || m->from_title;
    return m->cinematic && (action == PAUSE_FILES || action == PAUSE_RESTART);
}

static inline int pause_main_visible(const PauseMenu *m) {
    int n = 0;
    for (int a = 0; a < PAUSE_MAIN_ITEMS; a++) n += !pause_main_hidden(m, a);
    return n;
}

/* Visible main row -> PAUSE_* item, skipping the buttons a cinematic hides; and back. */
static inline int pause_main_action(const PauseMenu *m, int row) {
    for (int a = 0; a < PAUSE_MAIN_ITEMS; a++)
        if (!pause_main_hidden(m, a) && row-- == 0) return a;
    return PAUSE_RESUME;
}

static inline int pause_main_row(const PauseMenu *m, int action) {
    int row = 0;
    for (int a = 0; a < action; a++) row += !pause_main_hidden(m, a);
    return row;
}

static const int PAUSE_GENERAL_ORDER[] = {GFX_TEXT_LANGUAGE, GFX_AUDIO_LANGUAGE, GFX_RETRO_BGM, GFX_RETRO_HERO,
#ifdef MN9_PORT
                                          GFX_CONTROLLER_RUMBLE,
#endif
                                          GFX_DIAGNOSTIC_LOG, -1};
static const int PAUSE_GRAPHICS_ORDER[] = {GFX_RESOLUTION, GFX_WINDOW_MODE, GFX_FLAMES, GFX_OVERLAY, GFX_BLOOM,
                                           GFX_UNDERWATER_EFFECT, GFX_RADIATION_BEAM, GFX_FPS_LIMIT, -1};

static inline const int *pause_setting_order(int tab) {
    return tab == OPT_GENERAL ? PAUSE_GENERAL_ORDER : tab == OPT_GRAPHICS ? PAUSE_GRAPHICS_ORDER : NULL;
}

static inline int pause_desktop_display_available(const PauseMenu *m) {
    return m->desktop_limit.w > 0 && m->desktop_limit.h > 0;
}

static inline int pause_resolution_can_cycle(const PauseMenu *m) {
    return pause_desktop_display_available(m) && port_desktop_resolution_count(m->desktop_limit) > 1;
}

static inline int pause_setting_hidden(const PauseMenu *m, int item) {
    return (item == GFX_RETRO_HERO && !m->retro_hero) ||
           (item == GFX_FPS_LIMIT && !m->fps_limits) ||
           (item == GFX_RESOLUTION && !m->render_resolution[0] && !pause_desktop_display_available(m)) ||
           (item == GFX_WINDOW_MODE && !pause_desktop_display_available(m)) ||
           (item == GFX_UNDERWATER_EFFECT && !m->underwater_effect_available) ||
           (item == GFX_RADIATION_BEAM && !m->radiation_choices);
}

static inline int pause_setting_rows(const PauseMenu *m) {
    int n = 0;
    for (const int *item = pause_setting_order(m->tab); item && *item >= 0; item++) n += !pause_setting_hidden(m, *item);
    return n;
}

/* Visible row on this tab -> stable GFX_* ID. */
static inline int pause_setting_item(const PauseMenu *m, int row) {
    if (row < 0) return -1;
    for (const int *item = pause_setting_order(m->tab); item && *item >= 0; item++)
        if (!pause_setting_hidden(m, *item) && row-- == 0) return *item;
    return -1;
}

/* Stable setting ID -> visible row on this tab, or -1 if absent. */
static inline int pause_setting_visible_row(const PauseMenu *m, int setting) {
    int row = 0;
    for (const int *item = pause_setting_order(m->tab); item && *item >= 0; item++)
        if (!pause_setting_hidden(m, *item)) {
            if (*item == setting) return row;
            row++;
        }
    return -1;
}

/* Call after loading legacy settings as well as when restoring Graphics defaults. */
static inline void pause_graphics_enforce(GraphicsSettings *g) {
    g->msaa = g->shadows = g->animations = g->lamps = g->absorb_effects = 1;
}

typedef struct {
    int parent, item;  /* item is a PAUSE_TEST_* folder or a stable CHEAT_* dispatch ID */
    const char *label;
} PauseTestEntry;

/* Stages: tests that sample a whole stage or its hotspots. Stage-specific: one situation, boss or comparison. */
static const PauseTestEntry PAUSE_TEST_ENTRIES[] = {
    {PAUSE_TEST_ROOT, PAUSE_TEST_OVERALL, "Overall game"},
    {PAUSE_TEST_ROOT, PAUSE_TEST_STAGES, "Stages"},
    {PAUSE_TEST_ROOT, PAUSE_TEST_STAGE_SPECIFIC, "Stage-specific"},

    {PAUSE_TEST_OVERALL, CHEAT_PERF_GAME, "Whole-game performance test"},
    {PAUSE_TEST_OVERALL, CHEAT_PERF_SWEEP, "Full performance sweep"},
    {PAUSE_TEST_OVERALL, CHEAT_PERF_TUNNEL, "All-stage tunnel test"},
    {PAUSE_TEST_OVERALL, CHEAT_PERF_BOSS_CARDS, "All-stage boss card test"},
    {PAUSE_TEST_OVERALL, CHEAT_PERF_HUB, "Stage select performance test"},
    {PAUSE_TEST_OVERALL, CHEAT_STAGE_TIMES, "Stage loading time test"},
    {PAUSE_TEST_OVERALL, CHEAT_STAGE_LOAD, "Stage load stress test"},
    {PAUSE_TEST_OVERALL, CHEAT_PERF_AUTOSAVE, "Autosave recovery test"},

    {PAUSE_TEST_STAGES, CHEAT_PERF_RAY_ROUTE, "Ray whole-stage performance test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_COLO_ROUTE, "Colosseum whole-stage performance test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_COLO_EFFECTS, "Colosseum effects test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_CITY, "City hotspot test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_RT, "Radio Tower hotspot test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_OIL, "Oil Refinery hotspot test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_EGP, "Power Plant hotspot test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_MINE, "Mine hotspot test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_WWB, "Water Works hotspot test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_HIW, "Highway hotspot test"},
    {PAUSE_TEST_STAGES, CHEAT_PERF_MIB, "Military Base hotspot test"},

    {PAUSE_TEST_STAGE_SPECIFIC, PAUSE_TEST_EGP, "Power Plant"},
    {PAUSE_TEST_STAGE_SPECIFIC, PAUSE_TEST_PRISON, "Prison"},
    {PAUSE_TEST_STAGE_SPECIFIC, PAUSE_TEST_FACTORY, "Robot Factory"},
    {PAUSE_TEST_STAGE_SPECIFIC, PAUSE_TEST_RAY, "Ray"},
    {PAUSE_TEST_STAGE_SPECIFIC, PAUSE_TEST_COLO, "Colosseum"},

    {PAUSE_TEST_EGP, CHEAT_PERF_EGP_BLOOM, "Power Plant bloom test"},
    {PAUSE_TEST_PRISON, CHEAT_PERF_PRISON, "Prison boss test"},
    {PAUSE_TEST_FACTORY, CHEAT_PERF_FACTORY, "Robot Factory boss test"},
    {PAUSE_TEST_FACTORY, CHEAT_PERF_FACTORY_BG, "Robot Factory background test"},
    {PAUSE_TEST_RAY, CHEAT_PERF_RAY, "Ray sewer water comparison"},
    {PAUSE_TEST_RAY, CHEAT_PERF_RAY_EX_STOCK, "Ray Final EX stock test"},
    {PAUSE_TEST_RAY, CHEAT_PERF_RAY_LASER, "Ray floor laser comparison"},
    {PAUSE_TEST_COLO, CHEAT_PERF_TRINITY_CARD, "Trinity card comparison"},
    {PAUSE_TEST_COLO, CHEAT_PERF_TRINITY_FIGHT, "Trinity fight comparison"},
    {PAUSE_TEST_COLO, CHEAT_PERF_COLO_ARENA, "Colosseum arena comparison"},
    {PAUSE_TEST_COLO, CHEAT_PERF_BEAM, "Trinity beam comparison"},
    {PAUSE_TEST_COLO, CHEAT_PERF_TRINITY_PARTS, "Trinity workload comparison"},
    {PAUSE_TEST_COLO, CHEAT_PERF_TRINITY_CLOUD_FX, "Trinity Cloud FX profile"},
    {PAUSE_TEST_COLO, CHEAT_PERF_TRINITY_CLOUD_INSTANCING, "Trinity Cloud instancing comparison"},
    {PAUSE_TEST_COLO, CHEAT_PERF_TRINITY_BUBBLES, "Trinity worm bubble comparison"},
    {0, 0, NULL}
};

static inline const PauseTestEntry *pause_test_entry(const PauseMenu *m, int row) {
    if (row < 0) return NULL;
    for (const PauseTestEntry *e = PAUSE_TEST_ENTRIES; e->parent; e++)
        if (e->parent == m->performance_tests && row-- == 0) return e;
    return NULL;
}

static inline int pause_option_rows(const PauseMenu *m) {
    if (m->tab == OPT_CHEATS) {
        if (!m->performance_tests) return CHEAT_MENU_ITEMS;
        int rows = 0;
        for (const PauseTestEntry *e = PAUSE_TEST_ENTRIES; e->parent; e++) rows += e->parent == m->performance_tests;
        return rows;
    }
    return pause_settings_tab(m->tab) ? pause_setting_rows(m) : m->tab == OPT_TIPS ? m->tip_count : 0;
}

enum { PAUSE_TEST_VISIBLE_ROWS = 10 };
typedef struct { int first, count; } PauseOptionWindow;

static inline PauseOptionWindow pause_option_window(const PauseMenu *m) {
    const int rows = pause_option_rows(m);
    if (!m->performance_tests || m->tab != OPT_CHEATS || rows <= PAUSE_TEST_VISIBLE_ROWS)
        return (PauseOptionWindow){0, rows};
    return (PauseOptionWindow){m->test_first_row, PAUSE_TEST_VISIBLE_ROWS};
}

/* Visible Cheats row -> stable toggle or test ID; folders and footer buttons have no ID. */
static inline int pause_cheat_item(const PauseMenu *m, int row) {
    if (!m->performance_tests) return row >= 0 && row < CHEAT_TESTS ? row : -1;
    const PauseTestEntry *entry = pause_test_entry(m, row);
    return entry && entry->item < CHEAT_ITEMS ? entry->item : -1;
}

static inline int pause_option_buttons(const PauseMenu *m) {
    return pause_settings_tab(m->tab) || (m->tab == OPT_CONTROLS && m->controls_swap_available) ? 2 : 1;
}

static inline void pause_menu_page(PauseMenu *m, int page, int item, int animate) {
    m->page = page;
    m->item = item;
    m->test_first_row = 0;
    m->file_delete = 0;
    m->time = animate ? 0.0f : 1.0f;
    m->select_time = m->time;
    m->decide_time = -1.0f;
}

static inline void pause_menu_open(PauseMenu *m) {
    m->cinematic = m->from_title = m->can_next_checkpoint = m->challenge = 0;
    m->save_only = 0;
    m->file_error = NULL;
    m->tab = OPT_GENERAL;
    m->tab_scroll_right = 0;
    m->tab_scroll = 0.0f;
    m->performance_tests = 0;
    m->tab_focus = 1;
    pause_menu_page(m, PAUSE_PAGE_MAIN, PAUSE_RESUME, 1);
}

/* The title's "General Options": the same options screen, closed by backing out. */
static inline void pause_menu_open_options(PauseMenu *m) {
    pause_menu_open(m);
    m->from_title = 1;
    pause_menu_page(m, PAUSE_PAGE_OPTIONS, 0, 1);
}

/* The title's "Load game": the save files, load only, closed by backing out. */
static inline void pause_menu_open_files(PauseMenu *m) {
    pause_menu_open(m);
    m->from_title = 1;
    m->can_save = 0;
    pause_menu_page(m, PAUSE_PAGE_FILES, m->file, 1);
}

static inline void pause_menu_open_save(PauseMenu *m) {
    pause_menu_open_files(m);
    m->can_save = m->save_only = 1;
    if (m->file >= PAUSE_MANUAL_SLOTS) m->file = m->item = 0;
}

static inline int pause_file_count(const PauseMenu *m) {
    return m->save_only ? PAUSE_MANUAL_SLOTS : PAUSE_SLOTS;
}

static inline int pause_file_can_save(const PauseMenu *m, int file) {
    return m->can_save && file >= 0 && file < PAUSE_MANUAL_SLOTS;
}

static inline void pause_file_failed(PauseMenu *m, const char *message) {
    m->file_error = message;
    m->sound = PAUSE_SOUND_CANCEL;
    pause_menu_page(m, PAUSE_PAGE_FILE_ERROR, 0, 1);
}

static inline void pause_select(PauseMenu *m, int item) {
    if (item == m->item) return;
    m->item = item;
    if (m->page == PAUSE_PAGE_OPTIONS && m->tab == OPT_CHEATS && m->performance_tests) {
        const PauseOptionWindow window = pause_option_window(m);
        const int rows = pause_option_rows(m);
        const int row = item < rows ? item : rows - 1;
        if (row < window.first) m->test_first_row = row;
        else if (row >= window.first + window.count) m->test_first_row = row - window.count + 1;
    }
    m->select_time = m->time;
    m->sound = PAUSE_SOUND_CURSOR;
}

static inline void pause_focus_tabs(PauseMenu *m) {
    m->tab_focus = 1;
    m->test_first_row = 0;
    m->select_time = m->time;
    m->sound = PAUSE_SOUND_CURSOR;
}

static inline void pause_decide(PauseMenu *m) {
    m->decide_time = m->time;
    m->sound = PAUSE_SOUND_SELECT;
}

static inline int pause_option_tabs(const PauseMenu *m) { return OPT_TABS - !m->cheats_menu; }

static inline void pause_set_tab(PauseMenu *m, int tab) {
    const int tabs = pause_option_tabs(m);
    m->tab = (tab + tabs) % tabs;
    if (m->tab == OPT_CHEATS) m->tab_scroll_right = 1;
    else if (m->tab == OPT_GENERAL) m->tab_scroll_right = 0;
    m->performance_tests = 0;
    m->item = 0;
    pause_focus_tabs(m);
}

static inline void pause_test_menu(PauseMenu *m, int folder, int row, int animate) {
    m->performance_tests = folder;
    pause_menu_page(m, PAUSE_PAGE_OPTIONS, row, animate);
    m->tab_focus = 0;
    if (folder && row >= PAUSE_TEST_VISIBLE_ROWS) m->test_first_row = row - PAUSE_TEST_VISIBLE_ROWS + 1;
}

static inline void pause_test_back(PauseMenu *m) {
    for (const PauseTestEntry *e = PAUSE_TEST_ENTRIES; e->parent; e++) {
        if (e->item != m->performance_tests) continue;
        int row = 0;
        for (const PauseTestEntry *sibling = PAUSE_TEST_ENTRIES; sibling != e; sibling++)
            row += sibling->parent == e->parent;
        pause_test_menu(m, e->parent, row, 0);
        return;
    }
    pause_test_menu(m, 0, CHEAT_TESTS, 0);
}

/* Leaving the current folder or options screen: back to the parent, or close the title options. */
static inline int pause_close_options(PauseMenu *m) {
    m->sound = PAUSE_SOUND_CANCEL;
    if (m->performance_tests) {
        pause_test_back(m);
        return PAUSE_ACT_NONE;
    }
    if (m->from_title) return PAUSE_ACT_CLOSE;
    pause_menu_page(m, PAUSE_PAGE_MAIN, pause_main_row(m, PAUSE_OPTIONS), 0);
    return PAUSE_ACT_NONE;
}

static inline void pause_close_tip(PauseMenu *m) {
    pause_menu_page(m, PAUSE_PAGE_OPTIONS, m->tip, 0);
    m->tab_focus = 0;
}

static inline void pause_close_files(PauseMenu *m) { pause_menu_page(m, PAUSE_PAGE_MAIN, pause_main_row(m, PAUSE_FILES), 0); }

static inline void pause_close_file_confirm(PauseMenu *m) { pause_menu_page(m, PAUSE_PAGE_FILES, m->file, 0); }

/* The tip viewer starts on the first page; a single page selects the close button at once (Tips InitPage). */
static inline void pause_open_tip(PauseMenu *m, int tip) {
    m->tip = tip;
    pause_menu_page(m, PAUSE_PAGE_TIP, m->tip_pages[tip] > 1 ? 0 : m->tip_pages[tip], 1);
}

/* The pressed button's action after its 'down' animation. */
static inline int pause_decided(PauseMenu *m, GraphicsSettings *g) {
    switch (m->page) {
    case PAUSE_PAGE_ABOUT:
        return PAUSE_ACT_CLOSE;
    case PAUSE_PAGE_MAIN:
        if (m->item >= pause_main_visible(m)) return PAUSE_ACT_NONE;
        switch (pause_main_action(m, m->item)) {
        case PAUSE_RESUME: return PAUSE_ACT_RESUME;
        case PAUSE_OPTIONS:
            m->tab = OPT_GENERAL;
            m->tab_scroll_right = 0;
            m->tab_scroll = 0.0f;
            m->tab_focus = 1;
            pause_menu_page(m, PAUSE_PAGE_OPTIONS, 0, 1);
            return PAUSE_ACT_NONE;
        case PAUSE_RESTART: return PAUSE_ACT_RESTART;
        case PAUSE_NEXT_CHECKPOINT: return PAUSE_ACT_NEXT_CHECKPOINT;
        case PAUSE_FILES: pause_menu_page(m, PAUSE_PAGE_FILES, m->file, 1); return PAUSE_ACT_NONE;
        default: pause_menu_page(m, PAUSE_PAGE_CONFIRM, 1, 1); return PAUSE_ACT_NONE;  /* DefaultSelectIndex=1: No */
        }
    case PAUSE_PAGE_CONFIRM:
        if (m->item == 0) return PAUSE_ACT_RETIRE;
        pause_menu_page(m, PAUSE_PAGE_MAIN, pause_main_row(m, PAUSE_RETIRE), 0);
        return PAUSE_ACT_NONE;
    case PAUSE_PAGE_FILES:
        if (m->item == PAUSE_SLOTS) {
            if (m->from_title) return PAUSE_ACT_CLOSE;
            pause_close_files(m);
            return PAUSE_ACT_NONE;
        }
        m->file = m->item;
        if (m->file < 0 || m->file >= pause_file_count(m)) return PAUSE_ACT_NONE;
        if (m->file_delete) {
            if (m->file >= PAUSE_MANUAL_SLOTS) return PAUSE_ACT_NONE;
            pause_menu_page(m, PAUSE_PAGE_FILE_DELETE, 1, 1);
            return PAUSE_ACT_NONE;
        }
        if (!m->slot[m->item].used) return pause_file_can_save(m, m->file) ? PAUSE_ACT_SAVE : PAUSE_ACT_NONE;
        pause_menu_page(m, PAUSE_PAGE_FILE_CONFIRM, m->save_only ? 1 : 0, 1);
        return PAUSE_ACT_NONE;
    case PAUSE_PAGE_FILE_CONFIRM: {
        const int writable = pause_file_can_save(m, m->file);
        const int act = m->save_only ? (m->item == 0 && writable ? PAUSE_ACT_SAVE : PAUSE_ACT_NONE) :
                       m->item == 0 ? PAUSE_ACT_LOAD : writable ? PAUSE_ACT_SAVE : PAUSE_ACT_NONE;
        pause_close_file_confirm(m);
        return act;
    }
    case PAUSE_PAGE_FILE_DELETE: {
        const int act = m->item == 0 && m->file < PAUSE_MANUAL_SLOTS ? PAUSE_ACT_DELETE : PAUSE_ACT_NONE;
        pause_close_file_confirm(m);
        return act;
    }
    case PAUSE_PAGE_FILE_ERROR:
        pause_close_file_confirm(m);
        return PAUSE_ACT_NONE;
    case PAUSE_PAGE_OPTIONS: {
        const int rows = pause_option_rows(m);
        if (m->item < rows) {
            if (m->tab == OPT_CHEATS) {
                if (!m->performance_tests && m->item == CHEAT_TESTS) pause_test_menu(m, PAUSE_TEST_ROOT, 0, 1);
                else {
                    const PauseTestEntry *entry = pause_test_entry(m, m->item);
                    if (entry && entry->item >= CHEAT_ITEMS) pause_test_menu(m, entry->item, 0, 1);
                }
                return PAUSE_ACT_NONE;
            }
            pause_open_tip(m, m->item);
            return PAUSE_ACT_NONE;
        }
        if (m->item - rows == OPT_DEFAULT) {
            if (m->tab == OPT_CONTROLS && m->controls_swap_available) {
                m->controls_swapped = !m->controls_swapped;
                return PAUSE_ACT_SWAP_CONTROLS;
            }
            if (m->tab == OPT_GENERAL) {
                g->text_language = GRAPHICS_DEFAULTS.text_language;
                g->audio_language = GRAPHICS_DEFAULTS.audio_language;
                g->retro_bgm = GRAPHICS_DEFAULTS.retro_bgm;
                g->retro_hero = GRAPHICS_DEFAULTS.retro_hero;
                g->controller_rumble = GRAPHICS_DEFAULTS.controller_rumble;
                g->diagnostic_log = GRAPHICS_DEFAULTS.diagnostic_log;
                return PAUSE_ACT_SETTINGS;
            }
            if (m->tab == OPT_GRAPHICS) {
                pause_graphics_enforce(g);
                g->flame_opacity = GRAPHICS_DEFAULTS.flame_opacity;
                g->overlay = GRAPHICS_DEFAULTS.overlay;
                g->bloom = GRAPHICS_DEFAULTS.bloom;
                g->underwater_effect = GRAPHICS_DEFAULTS.underwater_effect;
                g->radiation_beam = GRAPHICS_DEFAULTS.radiation_beam;
                g->fps_limit = pause_fps_limit_resolve(m->fps_limits, GRAPHICS_DEFAULTS.fps_limit);
                if (pause_desktop_display_available(m)) {
                    g->desktop_resolution = m->desktop_default_resolution;
                    g->desktop_fullscreen = !!m->desktop_default_fullscreen;
                    m->desktop_changes |= PAUSE_DESKTOP_RESOLUTION | PAUSE_DESKTOP_FULLSCREEN;
                }
                return PAUSE_ACT_SETTINGS;
            }
            return PAUSE_ACT_NONE;
        }
        const int act = pause_close_options(m);
        m->sound = PAUSE_SOUND_NONE;  /* the button already played its select sound */
        return act;
    }
    default:
        pause_close_tip(m);
        return PAUSE_ACT_NONE;
    }
}

/* Settings row: flame left/right clamp, confirm wraps; performance cycles in both directions. */
static inline int pause_setting_row(PauseMenu *m, GraphicsSettings *g, const PauseInput *in) {
    if (!in->left && !in->right && !in->select) return PAUSE_ACT_NONE;
    const int item = pause_setting_item(m, m->item);
    if (item < 0 || (item == GFX_RESOLUTION && !pause_resolution_can_cycle(m))) return PAUSE_ACT_NONE;
    m->sound = in->select ? PAUSE_SOUND_SELECT : PAUSE_SOUND_CURSOR;
    if (item == GFX_RESOLUTION) {
        g->desktop_resolution = port_desktop_resolution_choice(m->desktop_limit, g->desktop_resolution, in->left ? -1 : 1);
        m->desktop_changes |= PAUSE_DESKTOP_RESOLUTION;
        return PAUSE_ACT_SETTINGS;
    }
    if (item == GFX_WINDOW_MODE) {
        g->desktop_fullscreen = !g->desktop_fullscreen;
        m->desktop_changes |= PAUSE_DESKTOP_FULLSCREEN;
        return PAUSE_ACT_SETTINGS;
    }
    if (item == GFX_TEXT_LANGUAGE || item == GFX_AUDIO_LANGUAGE) {
        int *value = item == GFX_TEXT_LANGUAGE ? &g->text_language : &g->audio_language;
        *value = language_cycle(item == GFX_TEXT_LANGUAGE ? m->text_languages : m->audio_languages,
                                *value, in->left ? -1 : 1, item == GFX_TEXT_LANGUAGE ? LANGUAGE_COUNT : 3);
        return PAUSE_ACT_SETTINGS;
    }
    if (item == GFX_FLAMES) {
        int v = g->flame_opacity + (in->left ? -FLAME_OPACITY_STEP : FLAME_OPACITY_STEP);
        if (in->select && v > 100) v = 0;
        g->flame_opacity = v < 0 ? 0 : v > 100 ? 100 : v;
        return PAUSE_ACT_SETTINGS;
    }
    if (item == GFX_OVERLAY) {
        const int current = g->overlay >= 0 && g->overlay < PAUSE_PERF_MODES ? pause_perf_mode(g) : PAUSE_PERF_OFF;
        const int step = in->left ? PAUSE_PERF_MODES - 1 : 1;
        g->overlay = (current + step) % PAUSE_PERF_MODES;
        if (g->overlay == PAUSE_PERF_LOG && !g->diagnostic_log) g->overlay = (g->overlay + step) % PAUSE_PERF_MODES;
        return PAUSE_ACT_SETTINGS;
    }
    if (item == GFX_BLOOM) {
        const int current = g->bloom >= 0 && g->bloom < BLOOM_MODES ? g->bloom : BLOOM_FULL;
        g->bloom = (current + (in->left ? BLOOM_MODES - 1 : 1)) % BLOOM_MODES;
        return PAUSE_ACT_SETTINGS;
    }
    if (item == GFX_UNDERWATER_EFFECT) {
        const int mode = g->underwater_effect;
        const int current = mode >= UNDERWATER_OFF && mode < UNDERWATER_MODES ? mode : UNDERWATER_DEFAULT;
        g->underwater_effect = (current + (in->left ? UNDERWATER_MODES - 1 : 1)) % UNDERWATER_MODES;
        return PAUSE_ACT_SETTINGS;
    }
    if (item == GFX_RADIATION_BEAM) {
        g->radiation_beam = radiation_cycle(m->radiation_choices, g->radiation_beam, in->left ? -1 : 1);
        return PAUSE_ACT_SETTINGS;
    }
    if (item == GFX_FPS_LIMIT) {
        const int start = pause_fps_limit_index(pause_fps_limit_resolve(m->fps_limits, g->fps_limit));
        const int direction = in->left ? FPS_LIMIT_COUNT - 1 : 1;
        for (int step = 1; step < FPS_LIMIT_COUNT; step++) {
            const int next = (start + step * direction) % FPS_LIMIT_COUNT;
            if (m->fps_limits & (1u << next)) {
                g->fps_limit = FPS_LIMITS[next];
                return PAUSE_ACT_SETTINGS;
            }
        }
        return PAUSE_ACT_NONE;
    }
    int *const values[GFX_ITEMS] = {&g->msaa, &g->shadows, &g->animations, NULL, &g->lamps, &g->overlay,
                                    &g->retro_bgm, &g->absorb_effects, &g->retro_hero, NULL, NULL, NULL, NULL,
                                    &g->controller_rumble, [GFX_DIAGNOSTIC_LOG] = &g->diagnostic_log};
    *values[item] = !*values[item];
    return PAUSE_ACT_SETTINGS;
}

static inline int pause_cheat_row(PauseMenu *m, GraphicsSettings *g, const PauseInput *in) {
    if (m->performance_tests) {
        if (!in->select) return PAUSE_ACT_NONE;
        const PauseTestEntry *entry = pause_test_entry(m, m->item);
        if (!entry) return PAUSE_ACT_NONE;
        if (entry->item >= CHEAT_ITEMS) {
            pause_decide(m);
            return PAUSE_ACT_NONE;
        }
        m->sound = PAUSE_SOUND_SELECT;
        return PAUSE_ACT_PERF_TEST;
    }
    if (m->item == CHEAT_TESTS) {
        if (in->select) pause_decide(m);
        return PAUSE_ACT_NONE;
    }
    if (!in->left && !in->right && !in->select) return PAUSE_ACT_NONE;
    m->sound = in->select ? PAUSE_SOUND_SELECT : PAUSE_SOUND_CURSOR;
    int *const values[CHEAT_TESTS] = {&g->unlimited_life, &g->no_knockback, &g->unlimited_ammo,
                                     &g->all_weapons, &g->unlock_stages, &g->unlock_ray};
    *values[m->item] = !*values[m->item];
    return PAUSE_ACT_SETTINGS;
}

static inline int pause_options_input(PauseMenu *m, GraphicsSettings *g, const PauseInput *in) {
    const int rows = pause_option_rows(m), buttons = pause_option_buttons(m);
    if (in->tab_left || in->tab_right) {
        pause_set_tab(m, m->tab + (in->tab_right ? 1 : -1));
        return PAUSE_ACT_NONE;
    }
    if (in->back) return pause_close_options(m);
    if (m->tab_focus) {
        if (in->left || in->right) pause_set_tab(m, m->tab + (in->right ? 1 : -1));
        else if (in->down || in->select) {
            m->tab_focus = 0;
            m->item = 0;
            m->select_time = m->time;
            m->sound = PAUSE_SOUND_CURSOR;
        }
        return PAUSE_ACT_NONE;
    }
    if (m->item >= rows) {  /* bottom buttons */
        const int b = m->item - rows;
        if (in->select) pause_decide(m);
        else if ((in->left || in->right) && buttons > 1) pause_select(m, rows + (b + 1) % buttons);
        else if (in->up && rows == 0) pause_focus_tabs(m);
        else if (in->up) pause_select(m, m->tab == OPT_TIPS ? rows - 1 - (rows - 1) % TIP_COLUMNS : rows - 1);
        return PAUSE_ACT_NONE;
    }
    if (m->tab == OPT_TIPS) {
        const int col = m->item % TIP_COLUMNS;
        if (in->select) pause_decide(m);
        else if (in->up && m->item < TIP_COLUMNS) pause_focus_tabs(m);
        else if (in->up) pause_select(m, m->item - TIP_COLUMNS);
        else if (in->down) pause_select(m, m->item + TIP_COLUMNS < rows ? m->item + TIP_COLUMNS : rows);
        else if (in->left && col > 0) pause_select(m, m->item - 1);
        else if (in->right && col < TIP_COLUMNS - 1 && m->item + 1 < rows) pause_select(m, m->item + 1);
        return PAUSE_ACT_NONE;
    }
    if (in->up && m->item == 0) pause_focus_tabs(m);
    else if (in->up) pause_select(m, m->item - 1);
    else if (in->down) pause_select(m, m->item + 1);
    else if (m->tab == OPT_CHEATS) return pause_cheat_row(m, g, in);
    else return pause_setting_row(m, g, in);
    return PAUSE_ACT_NONE;
}

/* One frame: input (ignored while a pressed button animates), then that button's action once it finished. */
static inline int pause_menu_update(PauseMenu *m, GraphicsSettings *g, const PauseInput *in, float dt) {
    m->cheats_menu = g->cheats_menu;
    if (!m->cheats_menu) {
        if (m->tab == OPT_CHEATS) pause_set_tab(m, OPT_GENERAL);
        m->tab_scroll_right = 0;
        m->tab_scroll = 0.0f;
    } else if (m->tab_scroll_right) {
        m->tab_scroll += dt * 8.0f;
        if (m->tab_scroll > 1.0f) m->tab_scroll = 1.0f;
    } else {
        m->tab_scroll -= dt * 8.0f;
        if (m->tab_scroll < 0.0f) m->tab_scroll = 0.0f;
    }
    m->sound = PAUSE_SOUND_NONE;
    m->time += dt;
    if (m->decide_time >= 0.0f) {
        if ((m->time - m->decide_time) * 60.0f < PAUSE_DECIDE_TICKS) return PAUSE_ACT_NONE;
        m->decide_time = -1.0f;
        return pause_decided(m, g);
    }
    switch (m->page) {
    case PAUSE_PAGE_ABOUT:
        if (in->back) {
            m->sound = PAUSE_SOUND_CANCEL;
            return PAUSE_ACT_CLOSE;
        }
        if (m->item == 0 && (in->select || in->left || in->right)) {
            m->cheats_menu = g->cheats_menu = !g->cheats_menu;
            m->sound = in->select ? PAUSE_SOUND_SELECT : PAUSE_SOUND_CURSOR;
            return PAUSE_ACT_SETTINGS;
        }
        if (in->select) pause_decide(m);
        else if (in->up || in->down) pause_select(m, !m->item);
        return PAUSE_ACT_NONE;
    case PAUSE_PAGE_MAIN: {
        const int n = pause_main_visible(m);
        if (m->item >= n) pause_select(m, 0);
        if (in->back) {
            m->sound = PAUSE_SOUND_CANCEL;
            return PAUSE_ACT_RESUME;
        }
        if (in->select) pause_decide(m);
        else if (in->up) pause_select(m, (m->item + n - 1) % n);
        else if (in->down) pause_select(m, (m->item + 1) % n);
        return PAUSE_ACT_NONE;
    }
    case PAUSE_PAGE_CONFIRM:
        if (in->back) {
            m->sound = PAUSE_SOUND_CANCEL;
            pause_menu_page(m, PAUSE_PAGE_MAIN, pause_main_row(m, PAUSE_RETIRE), 0);
        } else if (in->select) pause_decide(m);
        else if (in->left || in->right) pause_select(m, !m->item);
        return PAUSE_ACT_NONE;
    case PAUSE_PAGE_OPTIONS: return pause_options_input(m, g, in);
    case PAUSE_PAGE_FILES:
        if (in->back) {
            m->sound = PAUSE_SOUND_CANCEL;
            if (m->file_delete) {
                m->file_delete = 0;
                return PAUSE_ACT_NONE;
            }
            if (m->from_title) return PAUSE_ACT_CLOSE;
            pause_close_files(m);
        } else if (in->select) {
            if (m->item < PAUSE_SLOTS && !m->slot[m->item].used && !pause_file_can_save(m, m->item))
                m->sound = PAUSE_SOUND_CANCEL;
            else pause_decide(m);
        } else if (in->up || in->down) {
            m->file_delete = 0;
            const int count = pause_file_count(m);
            const int row = m->item == PAUSE_SLOTS ? count : m->item;
            const int next = (row + (in->up ? count : 1)) % (count + 1);
            pause_select(m, next == count ? PAUSE_SLOTS : next);
        } else if (in->left || in->right) {
            const int focus = in->right && m->item < PAUSE_MANUAL_SLOTS && m->slot[m->item].used;
            if (focus != m->file_delete) {
                m->file_delete = focus;
                m->select_time = m->time;
                m->sound = PAUSE_SOUND_CURSOR;
            }
        }
        return PAUSE_ACT_NONE;
    case PAUSE_PAGE_FILE_CONFIRM:
    case PAUSE_PAGE_FILE_DELETE:
        if (in->back) {
            m->sound = PAUSE_SOUND_CANCEL;
            pause_close_file_confirm(m);
        } else if (in->select) pause_decide(m);
        else if (in->left || in->right) pause_select(m, !m->item);
        return PAUSE_ACT_NONE;
    case PAUSE_PAGE_FILE_ERROR:
        if (in->back || in->select) {
            m->sound = in->back ? PAUSE_SOUND_CANCEL : PAUSE_SOUND_SELECT;
            pause_close_file_confirm(m);
        }
        return PAUSE_ACT_NONE;
    default: {
        const int pages = m->tip_pages[m->tip];
        if (in->back) {
            m->sound = PAUSE_SOUND_CANCEL;
            pause_close_tip(m);
        } else if (in->select && m->item == pages) pause_decide(m);
        else if (in->left && pages > 1 && m->item > 0) pause_select(m, m->item - 1);
        else if (in->right && pages > 1 && m->item < pages) pause_select(m, m->item + 1);
        return PAUSE_ACT_NONE;
    }
    }
}

static inline const char *pause_main_label(const PauseMenu *m, int row) {
    static const char *const labels[PAUSE_MAIN_ITEMS] = {"Back to game", "Game options", "Load / Save",
                                                         "Restart checkpoint", "Retire", "Next checkpoint"};
    const int action = pause_main_action(m, row);
    return m->challenge && action == PAUSE_RESTART ? "Restart" : labels[action];
}

/* Hit-test result from menu_art_hit_test. item is a visible row (including footer rows), or tab ID.
   VALUE direction is -1 / +1. NONE is safe for misses, including points outside the view. */
enum { PAUSE_HIT_NONE, PAUSE_HIT_ITEM, PAUSE_HIT_TAB, PAUSE_HIT_VALUE, PAUSE_HIT_TRASH, PAUSE_HIT_SCROLL };
typedef struct { int kind, item, direction; } PauseHit;

/* Pointer move/press, without advancing time. Call only on movement or a primary-button press edge,
   not every frame (otherwise a stationary pointer steals keyboard focus). activate=0 only focuses;
   activate=1 uses the normal input/action path, including delayed decisions and save guards.
   Continue calling pause_menu_update once per frame for clocks/pending actions; collect sound after
   each call. Tab hover does not switch pages; a tab click selects that tab and its tab-bar focus. */
static inline int pause_menu_pointer(PauseMenu *m, GraphicsSettings *g, PauseHit hit, int activate) {
    m->cheats_menu = g->cheats_menu;
    m->sound = PAUSE_SOUND_NONE;
    if (m->decide_time >= 0 || hit.kind == PAUSE_HIT_NONE) return PAUSE_ACT_NONE;
    if (hit.kind == PAUSE_HIT_TAB) {
        if (m->page == PAUSE_PAGE_OPTIONS && hit.item >= 0 && hit.item < pause_option_tabs(m) && activate)
            pause_set_tab(m, hit.item);
        return PAUSE_ACT_NONE;
    }
    if (hit.kind == PAUSE_HIT_SCROLL) {
        if (activate && m->page == PAUSE_PAGE_OPTIONS && m->tab == OPT_CHEATS && m->performance_tests && hit.item >= 0 &&
            hit.item < pause_option_rows(m)) {
            pause_select(m, hit.item);
            m->tab_focus = 0;
        }
        return PAUSE_ACT_NONE;
    }
    if (hit.kind != PAUSE_HIT_ITEM && hit.kind != PAUSE_HIT_VALUE && hit.kind != PAUSE_HIT_TRASH)
        return PAUSE_ACT_NONE;
    int count = 0;
    switch (m->page) {
    case PAUSE_PAGE_MAIN: count = pause_main_visible(m); break;
    case PAUSE_PAGE_OPTIONS: count = pause_option_rows(m) + pause_option_buttons(m); break;
    case PAUSE_PAGE_FILES:
        count = PAUSE_SLOTS + 1;
        if (hit.item != PAUSE_SLOTS && hit.item >= pause_file_count(m)) return PAUSE_ACT_NONE;
        break;
    case PAUSE_PAGE_ABOUT:
    case PAUSE_PAGE_CONFIRM: case PAUSE_PAGE_FILE_CONFIRM: case PAUSE_PAGE_FILE_DELETE: count = 2; break;
    case PAUSE_PAGE_FILE_ERROR: count = 1; break;
    case PAUSE_PAGE_TIP: count = m->tip_pages[m->tip] + 1; break;
    default: return PAUSE_ACT_NONE;
    }
    if (hit.item < 0 || hit.item >= count) return PAUSE_ACT_NONE;
    if (hit.kind == PAUSE_HIT_VALUE) {
        if (m->page != PAUSE_PAGE_OPTIONS || !pause_settings_tab(m->tab) || (hit.direction != -1 && hit.direction != 1))
            return PAUSE_ACT_NONE;
        const int item = pause_setting_item(m, hit.item);
        if (item != GFX_FLAMES && item != GFX_OVERLAY && item != GFX_BLOOM && item != GFX_UNDERWATER_EFFECT &&
            item != GFX_RADIATION_BEAM && item != GFX_FPS_LIMIT && item != GFX_TEXT_LANGUAGE && item != GFX_AUDIO_LANGUAGE &&
            item != GFX_WINDOW_MODE && !(item == GFX_RESOLUTION && pause_resolution_can_cycle(m)))
            return PAUSE_ACT_NONE;
    }
    if (hit.kind == PAUSE_HIT_TRASH &&
        (m->page != PAUSE_PAGE_FILES || hit.item >= PAUSE_MANUAL_SLOTS || !m->slot[hit.item].used))
        return PAUSE_ACT_NONE;
    const int focus_changed = (m->page == PAUSE_PAGE_OPTIONS && m->tab_focus) ||
                             (m->page == PAUSE_PAGE_FILES && m->file_delete != (hit.kind == PAUSE_HIT_TRASH));
    pause_select(m, hit.item);
    if (m->page == PAUSE_PAGE_OPTIONS) m->tab_focus = 0;
    if (m->page == PAUSE_PAGE_FILES) m->file_delete = hit.kind == PAUSE_HIT_TRASH;
    if (focus_changed) {
        m->select_time = m->time;
        m->sound = PAUSE_SOUND_CURSOR;
    }
    if (!activate) return PAUSE_ACT_NONE;
    PauseInput in = {0};
    if (hit.kind == PAUSE_HIT_VALUE) {
        in.left = hit.direction < 0;
        in.right = hit.direction > 0;
    } else in.select = 1;
    return pause_menu_update(m, g, &in, 0);
}

static inline const char *pause_tab_label(int tab) {
    static const char *const labels[OPT_TABS] = {"General", "Graphics", "Controls", "Tips", "Cheats"};
    return labels[tab];
}

static inline const char *pause_cheat_label(int row) {
    static const char *const labels[CHEAT_MENU_ITEMS] = {"Unlimited Life", "No Knockback", "Unlimited Ammo", "All Weapons",
                                                         "Unlock all stages", "Unlock Ray", "Performance tests"};
    return row >= 0 && row < CHEAT_MENU_ITEMS ? labels[row] : "";
}

static inline int pause_cheat_on(const GraphicsSettings *g, int row) {
    const int values[CHEAT_TESTS] = {g->unlimited_life, g->no_knockback, g->unlimited_ammo,
                                     g->all_weapons, g->unlock_stages, g->unlock_ray};
    return row >= 0 && row < CHEAT_TESTS ? values[row] : -1;
}

static inline const char *pause_setting_label(int row) {
    static const char *const labels[GFX_ITEMS] = {"MSAA", "Shadows", "Animations", "Flame opacity", "Lamp light",
                                                  "Performance overlay", "Retro BGM", "Absorb effects", "Retro Hero",
                                                  "Text language", "Audio language", "Bloom", "Frame rate limit",
                                                  "Controller Rumble", "Render resolution", "Underwater effect",
                                                  "Display mode", "Radiation beam", "Diagnostic log"};
    return labels[row];
}

static inline const char *pause_button_label(const PauseMenu *m, int button) {
    if (button == OPT_BACK) return "Go Back";
    if (m->tab == OPT_CONTROLS) return m->controls_swapped ? "Swap A/B + X/Y: On" : "Swap A/B + X/Y: Off";
    return "Default this page";
}

static inline const char *pause_performance_label(int value) {
    static const char *const labels[PAUSE_PERF_MODES] = {"Off", "FPS", "Graph", "Details", "Log", "Debug", "Performance"};
    return labels[value >= 0 && value < PAUSE_PERF_MODES ? value : PAUSE_PERF_OFF];
}

/* The bloom setting is shown as its settings.txt value. */
static inline const char *pause_bloom_label(int value) {
    static const char *const labels[BLOOM_MODES] = {"0", "1", "2"};
    return labels[value >= 0 && value < BLOOM_MODES ? value : BLOOM_FULL];
}

static inline const char *pause_underwater_effect_label(int value) {
    static const char *const labels[UNDERWATER_MODES] = {"Off", "1", "2"};
    return labels[value >= UNDERWATER_OFF && value < UNDERWATER_MODES ? value : UNDERWATER_DEFAULT];
}

static inline const char *pause_radiation_beam_label(int value) {
    static const char *const labels[RADIATION_MODES] = {"Squares", "Cubes", "Squares 50%", "Squares 25%"};
    return labels[value >= 0 && value < RADIATION_MODES ? value : RADIATION_DEFAULT];
}

/* A stable GFX_* ID's toggle state (1 on), or -1 for a value selector. */
static inline int pause_setting_on(const GraphicsSettings *g, int row) {
    const int values[GFX_ITEMS] = {g->msaa, g->shadows, g->animations, -1, g->lamps, -1, g->retro_bgm,
                                   g->absorb_effects, g->retro_hero, -1, -1, -1, -1, !!g->controller_rumble, -1, -1, -1, -1,
                                   !!g->diagnostic_log};
    return values[row];
}

/* Visible settings / Cheats row: label and state (1 on, 0 off, -1 value selector). */
static inline const char *pause_option_label(const PauseMenu *m, int row) {
    if (m->tab == OPT_CHEATS) {
        if (!m->performance_tests) return pause_cheat_label(row);
        const PauseTestEntry *entry = pause_test_entry(m, row);
        return entry ? entry->label : "";
    }
    const int item = pause_setting_item(m, row);
    return item >= 0 ? pause_setting_label(item) : "";
}

static inline int pause_option_on(const PauseMenu *m, const GraphicsSettings *g, int row) {
    const int item = pause_setting_item(m, row);
    return m->tab == OPT_CHEATS ? pause_cheat_on(g, pause_cheat_item(m, row)) :
           item >= 0 ? pause_setting_on(g, item) : -1;
}

/* The page shown in the tip viewer: the close button keeps the last page. */
static inline int pause_tip_page(const PauseMenu *m) {
    const int pages = m->tip_pages[m->tip];
    return m->item < pages ? m->item : pages - 1;
}
#endif
