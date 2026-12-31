/* Shared pause menu logic: pause buttons, options tabs and rows, confirmation, tip viewer. */
#include <assert.h>
#include <string.h>

#include "menu_art.h"
#include "frame_pacer.h"
#include "retro_hero.h"

static const float DT = 1.0f / 60.0f;

/* One frame of input; a pressed button acts after its 'down' animation, so this runs those frames too. */
static int step(PauseMenu *m, GraphicsSettings *g, PauseInput in) {
    int act = pause_menu_update(m, g, &in, DT);
    while (m->decide_time >= 0.0f && act == PAUSE_ACT_NONE) {
        const PauseInput none = {0};
        act = pause_menu_update(m, g, &none, DT);
    }
    return act;
}

#define UP ((PauseInput){.up = 1})
#define DOWN ((PauseInput){.down = 1})
#define LEFT ((PauseInput){.left = 1})
#define RIGHT ((PauseInput){.right = 1})
#define SELECT ((PauseInput){.select = 1})
#define BACK ((PauseInput){.back = 1})
#define TAB_LEFT ((PauseInput){.tab_left = 1})
#define TAB_RIGHT ((PauseInput){.tab_right = 1})

#ifdef MN9_PORT
enum { RUMBLE_ROWS = 1 };
#else
enum { RUMBLE_ROWS = 0 };
#endif

static void next_checkpoint_test(void) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    pause_menu_open(&m);
    m.can_next_checkpoint = 1;
    assert(pause_main_visible(&m) == 5);
    g.cheats_menu = 1;
    assert(step(&m, &g, UP) == PAUSE_ACT_NONE && pause_main_visible(&m) == 6);
    assert(!strcmp(pause_main_label(&m, m.item), "Next checkpoint"));
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NEXT_CHECKPOINT);
    const PauseHit hit = {PAUSE_HIT_ITEM, pause_main_row(&m, PAUSE_NEXT_CHECKPOINT), 0};
    assert(pause_menu_pointer(&m, &g, hit, 1) == PAUSE_ACT_NONE && m.decide_time >= 0);
    g.cheats_menu = 0;
    assert(pause_menu_update(&m, &g, &(PauseInput){0}, 1) == PAUSE_ACT_NONE);
    assert(pause_menu_pointer(&m, &g, hit, 1) == PAUSE_ACT_NONE && m.decide_time < 0);
    g.cheats_menu = m.cheats_menu = 1;
    m.cinematic = 1;
    assert(pause_main_visible(&m) == 3);
    m.cinematic = 0;
    m.from_title = 1;
    assert(pause_main_visible(&m) == 5);
    pause_menu_open(&m);
    assert(!m.can_next_checkpoint && pause_main_visible(&m) == 5);
}

static void controller_rumble_test(void) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    pause_menu_open_options(&m);
    assert(g.controller_rumble == 0);
    for (int dlc = 0; dlc <= 1; dlc++) {
        m.retro_hero = dlc;
        for (int fps = 0; fps <= 1; fps++) {
            m.fps_limits = fps ? pause_fps_limit_bit(60) : 0;
            const int row = pause_setting_visible_row(&m, GFX_CONTROLLER_RUMBLE);
            assert(row == (RUMBLE_ROWS ? 3 + dlc : -1));
            assert(pause_option_rows(&m) == 4 + dlc + RUMBLE_ROWS);
            assert(pause_setting_visible_row(&m, GFX_FPS_LIMIT) == -1);
        }
    }
    if (!RUMBLE_ROWS) return;

    /* No FPS capability or controller state is needed to configure rumble. */
    m.fps_limits = 0;
    const int row = pause_setting_visible_row(&m, GFX_CONTROLLER_RUMBLE);
    for (int i = 0; i <= row; i++) assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE);
    assert(m.item == row && !m.tab_focus && !strcmp(pause_option_label(&m, row), "Controller Rumble"));
    assert(pause_option_on(&m, &g, row) == 0);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.controller_rumble == 1);
    assert(pause_option_on(&m, &g, row) == 1);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.controller_rumble == 0);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.controller_rumble == 1);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == pause_setting_visible_row(&m, GFX_DIAGNOSTIC_LOG));
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.diagnostic_log == 1 && pause_option_on(&m, &g, m.item) == 1);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == row + 2 + OPT_BACK);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.item == row + 2 + OPT_DEFAULT);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.controller_rumble == 0 && g.diagnostic_log == 0);
}

static void underwater_effect_test(void) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    pause_menu_open_options(&m);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);
    const int rows = pause_option_rows(&m);
    assert(pause_setting_visible_row(&m, GFX_UNDERWATER_EFFECT) == -1);
    m.underwater_effect_available = 1;
    const int row = pause_setting_visible_row(&m, GFX_UNDERWATER_EFFECT);
    assert(pause_option_rows(&m) == rows + 1);
    assert(row == pause_setting_visible_row(&m, GFX_BLOOM) + 1);
    assert(!strcmp(pause_option_label(&m, row), "Underwater effect"));
    assert(pause_option_on(&m, &g, row) == -1);
    assert(g.underwater_effect == UNDERWATER_LOW && !strcmp(pause_underwater_effect_label(g.underwater_effect), "1"));
    assert(!strcmp(pause_underwater_effect_label(UNDERWATER_MODES), "1"));

    m.tab_focus = 0;
    m.item = row;
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.underwater_effect == UNDERWATER_HIGH);
    assert(!strcmp(pause_underwater_effect_label(g.underwater_effect), "2"));
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.underwater_effect == UNDERWATER_OFF);
    assert(!strcmp(pause_underwater_effect_label(g.underwater_effect), "Off"));
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.underwater_effect == UNDERWATER_LOW);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.underwater_effect == UNDERWATER_OFF);
    const PauseHit left = {PAUSE_HIT_VALUE, row, -1}, right = {PAUSE_HIT_VALUE, row, 1};
    assert(pause_menu_pointer(&m, &g, left, 1) == PAUSE_ACT_SETTINGS && g.underwater_effect == UNDERWATER_HIGH);
    assert(pause_menu_pointer(&m, &g, right, 1) == PAUSE_ACT_SETTINGS && g.underwater_effect == UNDERWATER_OFF);
    assert(g.bloom == BLOOM_FULL);

    m.item = pause_option_rows(&m) + OPT_DEFAULT;
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.underwater_effect == UNDERWATER_LOW);
}

static void radiation_beam_test(void) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    pause_menu_open_options(&m);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);
    assert(pause_setting_visible_row(&m, GFX_RADIATION_BEAM) == -1);
    m.radiation_choices = 1u << RADIATION_SQUARES | 1u << RADIATION_CUBES;
    const int row = pause_setting_visible_row(&m, GFX_RADIATION_BEAM);
    assert(row >= 0 && !strcmp(pause_option_label(&m, row), "Radiation beam") && pause_option_on(&m, &g, row) == -1);
    m.item = row;
    m.tab_focus = 0;
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.radiation_beam == RADIATION_SQUARES);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.radiation_beam == RADIATION_CUBES);
    m.radiation_choices = 1u << RADIATION_SQUARES_QUARTER | 1u << RADIATION_SQUARES_HALF | 1u << RADIATION_SQUARES;
    static const int vita[] = {RADIATION_SQUARES_QUARTER, RADIATION_SQUARES_HALF, RADIATION_SQUARES};
    for (int k = 0; k < 6; k++)
        assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.radiation_beam == vita[k % 3]);
    g.radiation_beam = RADIATION_DEFAULT;
    const PauseHit left = {PAUSE_HIT_VALUE, row, -1};
    assert(pause_menu_pointer(&m, &g, left, 1) == PAUSE_ACT_SETTINGS && g.radiation_beam != RADIATION_DEFAULT);
    m.item = pause_option_rows(&m) + OPT_DEFAULT;
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.radiation_beam == RADIATION_DEFAULT);
}

static void render_resolution_test(void) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    pause_menu_open_options(&m);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);
    assert(pause_setting_visible_row(&m, GFX_RESOLUTION) == -1 && pause_setting_item(&m, 0) == GFX_FLAMES);
    m.retro_hero = m.underwater_effect_available = 1;
    m.fps_limits = pause_fps_limit_bit(60);
    strcpy(m.render_resolution, "2560x1440");
    const int row = pause_setting_visible_row(&m, GFX_RESOLUTION);
    const int rows = pause_option_rows(&m);
    assert(rows == 6 && row == 0);
    assert(pause_setting_item(&m, 1) == GFX_FLAMES);
    assert(pause_setting_item(&m, rows - 2) == GFX_UNDERWATER_EFFECT);
    assert(pause_setting_item(&m, rows - 1) == GFX_FPS_LIMIT);
    assert(pause_setting_visible_row(&m, GFX_RETRO_HERO) == -1);
    assert(pause_setting_visible_row(&m, GFX_CONTROLLER_RUMBLE) == -1);
    assert(pause_setting_visible_row(&m, GFX_WINDOW_MODE) == -1);
    assert(!menu_value_arrow(&m, &g, row, -1) && !menu_value_arrow(&m, &g, row, 1));
    assert(!strcmp(pause_option_label(&m, row), "Render resolution"));
    assert(pause_option_on(&m, &g, row) == -1);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && !m.tab_focus && m.item == row);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_NONE && m.sound == PAUSE_SOUND_NONE);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.sound == PAUSE_SOUND_NONE);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.decide_time < 0 && m.sound == PAUSE_SOUND_NONE);
    assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, row, 0}, 1) == PAUSE_ACT_NONE);
    assert(m.item == row && !strcmp(m.render_resolution, "2560x1440"));
    for (int i = 0; i < rows; i++) assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE);
    assert(m.item == rows + OPT_BACK);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.item == rows + OPT_DEFAULT);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && !strcmp(m.render_resolution, "2560x1440"));
}

static void desktop_display_test(void) {
    PauseMenu m = {.desktop_limit = {2304, 1296}, .desktop_default_resolution = 720, .desktop_default_fullscreen = 1};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    pause_menu_open_options(&m);
    assert(pause_setting_visible_row(&m, GFX_RESOLUTION) == -1);
    assert(pause_setting_visible_row(&m, GFX_WINDOW_MODE) == -1);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);
    const int resolution = pause_setting_visible_row(&m, GFX_RESOLUTION);
    const int mode = pause_setting_visible_row(&m, GFX_WINDOW_MODE);
    assert(pause_option_rows(&m) == 5 && resolution == 0 && mode == 1 && pause_setting_item(&m, 2) == GFX_FLAMES);
    assert(pause_option_on(&m, &g, resolution) == -1 && pause_option_on(&m, &g, mode) == -1);
    strcpy(m.render_resolution, "2304x1296");
    char text[64];
    menu_option_text(text, sizeof(text), &m, &g, resolution);
    assert(!strcmp(text, "Render resolution: 2304x1296"));
    menu_option_text(text, sizeof(text), &m, &g, mode);
    assert(!strcmp(text, "Display mode: Windowed"));

    assert(menu_value_arrow(&m, &g, resolution, -1) && menu_value_arrow(&m, &g, resolution, 1));
    const int prev = port_desktop_resolution_choice(m.desktop_limit, 0, -1);
    const int next = port_desktop_resolution_choice(m.desktop_limit, 0, 1);
    assert(prev > 0 && prev <= m.desktop_limit.h && next > 0 && next <= m.desktop_limit.h && prev != next);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == resolution);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.desktop_resolution == prev);
    assert(m.desktop_changes == PAUSE_DESKTOP_RESOLUTION);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.desktop_resolution == 0);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.desktop_resolution == next && m.decide_time < 0);
    const PauseHit res_left = {PAUSE_HIT_VALUE, resolution, -1};
    const PauseHit res_click = {PAUSE_HIT_ITEM, resolution, 0};
    assert(pause_menu_pointer(&m, &g, res_left, 0) == PAUSE_ACT_NONE && g.desktop_resolution == next);
    assert(pause_menu_pointer(&m, &g, res_left, 1) == PAUSE_ACT_SETTINGS && g.desktop_resolution == 0);
    assert(pause_menu_pointer(&m, &g, res_click, 1) == PAUSE_ACT_SETTINGS && g.desktop_resolution == next);
    assert(!g.desktop_fullscreen && !strcmp(m.render_resolution, "2304x1296"));

    assert(menu_value_arrow(&m, &g, mode, -1) && menu_value_arrow(&m, &g, mode, 1));
    m.desktop_changes = 0;
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == mode);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.desktop_fullscreen == 1);
    assert(m.desktop_changes == PAUSE_DESKTOP_FULLSCREEN);
    menu_option_text(text, sizeof(text), &m, &g, mode);
    assert(!strcmp(text, "Display mode: Fullscreen"));
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.desktop_fullscreen == 0);
    const PauseHit mode_right = {PAUSE_HIT_VALUE, mode, 1};
    const PauseHit mode_click = {PAUSE_HIT_ITEM, mode, 0};
    assert(pause_menu_pointer(&m, &g, mode_right, 1) == PAUSE_ACT_SETTINGS && g.desktop_fullscreen == 1);
    assert(pause_menu_pointer(&m, &g, mode_click, 1) == PAUSE_ACT_SETTINGS && g.desktop_fullscreen == 0);
    assert(g.desktop_resolution == next);

    g.desktop_resolution = 0;
    m.desktop_changes = 0;
    assert(step(&m, &g, TAB_LEFT) == PAUSE_ACT_NONE && m.tab == OPT_GENERAL);
    m.tab_focus = 0;
    m.item = pause_option_rows(&m) + OPT_DEFAULT;
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.desktop_resolution == 0 && g.desktop_fullscreen == 0);
    assert(!m.desktop_changes);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);
    m.tab_focus = 0;
    m.item = pause_option_rows(&m) + OPT_DEFAULT;
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.desktop_resolution == 720 && g.desktop_fullscreen == 1);
    assert(m.desktop_changes == (PAUSE_DESKTOP_RESOLUTION | PAUSE_DESKTOP_FULLSCREEN));

    /* A display too small for any preset can still switch between fullscreen and windowed. */
    m.desktop_limit = (PortRenderSize){320, 240};
    g.desktop_resolution = 0;
    m.item = resolution;
    assert(!menu_value_arrow(&m, &g, resolution, -1) && !menu_value_arrow(&m, &g, resolution, 1));
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.sound == PAUSE_SOUND_NONE);
    assert(pause_menu_pointer(&m, &g, res_left, 1) == PAUSE_ACT_NONE);
    assert(pause_menu_pointer(&m, &g, res_click, 1) == PAUSE_ACT_NONE && g.desktop_resolution == 0);
    assert(pause_menu_pointer(&m, &g, mode_click, 1) == PAUSE_ACT_SETTINGS && g.desktop_fullscreen == 0);
}

static void frame_rate_limit_test(void) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    pause_menu_open_options(&m);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);
    assert(pause_setting_visible_row(&m, GFX_FPS_LIMIT) == -1);
    m.fps_limits = pause_fps_limit_bit(30) | pause_fps_limit_bit(60) | pause_fps_limit_bit(120) | pause_fps_limit_bit(0);
    const int row = pause_setting_visible_row(&m, GFX_FPS_LIMIT);
    assert(row == pause_option_rows(&m) - 1 && g.fps_limit == 60);
    m.item = row;
    m.tab_focus = 0;
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.fps_limit == 30);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.fps_limit == 0);
    assert(!strcmp(pause_fps_limit_label(g.fps_limit), "Uncapped"));
    const PauseHit right = {PAUSE_HIT_VALUE, row, 1};
    assert(pause_menu_pointer(&m, &g, right, 1) == PAUSE_ACT_SETTINGS && g.fps_limit == 30);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.fps_limit == 60);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.fps_limit == 120);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.fps_limit == 60);
    assert(pause_fps_limit_resolve(m.fps_limits, 90) == 60);
    m.fps_limits = pause_fps_limit_bit(30) | pause_fps_limit_bit(90) | pause_fps_limit_bit(0);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.fps_limit == 90);
    m.item = pause_option_rows(&m) + OPT_DEFAULT;
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.fps_limit == 30);
    m.fps_limits = pause_fps_limit_bit(0);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.fps_limit == 0);
    m.item = row;
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && g.fps_limit == 0);

    for (unsigned fps = 30; fps <= 120; fps += 30) {
        uint64_t deadline = 0, now = 1000000, start = now;
        assert(frame_pacer_wait(&deadline, now, fps) == 0);
        for (unsigned frame = 0; frame < fps; frame++) {
            now += 2000 + frame % 2 * 3000;
            const uint64_t wait = frame_pacer_wait(&deadline, now, fps);
            assert(wait > 0);
            now += wait;
        }
        assert(now >= start + 999950 && now <= start + 1000050);
        now += 1000000;
        assert(frame_pacer_wait(&deadline, now, fps) == 0);
        assert(frame_pacer_wait(&deadline, now + 2000, fps) > 0);
        assert(frame_pacer_wait(&deadline, now + 2000, 0) == 0 && deadline == 0);
    }
}

static void page_defaults_test(void) {
    GraphicsSettings changed = GRAPHICS_DEFAULTS;
    changed.text_language = 4;
    changed.audio_language = 2;
    changed.retro_bgm = changed.retro_hero = changed.controller_rumble = changed.diagnostic_log = 1;
    changed.flame_opacity = 100;
    changed.overlay = PAUSE_PERF_GRAPH;
    changed.bloom = BLOOM_SIMPLE;
    changed.underwater_effect = UNDERWATER_HIGH;
    changed.fps_limit = 30;
    changed.msaa = changed.shadows = changed.animations = changed.lamps = changed.absorb_effects = 0;
    changed.unlimited_life = changed.no_knockback = changed.unlimited_ammo = changed.all_weapons =
        changed.unlock_stages = changed.unlock_ray = changed.cheats_menu = 1;

    for (int reset_graphics = 0; reset_graphics <= 1; reset_graphics++) {
        PauseMenu m = {0};
        GraphicsSettings g = changed;
        pause_menu_open_options(&m);
        assert(m.tab == OPT_GENERAL && m.tab_focus);
        m.retro_hero = m.underwater_effect_available = 1;
        m.text_languages = (1u << 0) | (1u << 4);
        m.audio_languages = 7;
        m.fps_limits = pause_fps_limit_bit(30) | pause_fps_limit_bit(60);
        if (reset_graphics) assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);

        const int rows = pause_option_rows(&m);
        for (int i = 0; i <= rows; i++) assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE);
        assert(m.item == rows + OPT_BACK);
        assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.item == rows + OPT_DEFAULT);
        assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS);

        const GraphicsSettings general = reset_graphics ? changed : GRAPHICS_DEFAULTS;
        const GraphicsSettings graphics = reset_graphics ? GRAPHICS_DEFAULTS : changed;
        assert(g.text_language == general.text_language && g.audio_language == general.audio_language);
        assert(g.retro_bgm == general.retro_bgm && g.retro_hero == general.retro_hero);
        assert(g.diagnostic_log == general.diagnostic_log);
        if (reset_graphics || RUMBLE_ROWS) assert(g.controller_rumble == general.controller_rumble);
        assert(g.flame_opacity == graphics.flame_opacity && g.overlay == graphics.overlay && g.bloom == graphics.bloom);
        assert(g.underwater_effect == graphics.underwater_effect && g.fps_limit == graphics.fps_limit);
        assert(g.msaa == graphics.msaa && g.shadows == graphics.shadows && g.animations == graphics.animations &&
               g.lamps == graphics.lamps && g.absorb_effects == graphics.absorb_effects);
        assert(g.unlimited_life && g.no_knockback && g.unlimited_ammo && g.all_weapons &&
               g.unlock_stages && g.unlock_ray && g.cheats_menu);
    }
}

static void pointer_input(void) {
       PauseMenu m = {0};
       GraphicsSettings g = GRAPHICS_DEFAULTS;
       g.cheats_menu = 1;
       g.msaa = g.shadows = g.animations = g.lamps = g.absorb_effects = 0;
       g.retro_bgm = 1;
       pause_graphics_enforce(&g);
       assert(g.msaa && g.shadows && g.animations && g.lamps && g.absorb_effects && g.retro_bgm);
       pause_menu_open_options(&m);
       assert(m.tab == OPT_GENERAL && m.tab_focus);
       m.text_languages = (1u << 0) | (1u << 4);
       const PauseHit language = {PAUSE_HIT_VALUE, pause_setting_visible_row(&m, GFX_TEXT_LANGUAGE), 1};
       assert(pause_menu_pointer(&m, &g, language, 1) == PAUSE_ACT_SETTINGS && g.text_language == 4);
       const PauseHit graphics = {PAUSE_HIT_TAB, OPT_GRAPHICS, 0};
       assert(pause_menu_pointer(&m, &g, graphics, 0) == PAUSE_ACT_NONE && m.tab == OPT_GENERAL);
       assert(pause_menu_pointer(&m, &g, graphics, 1) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS && m.tab_focus);
       const PauseHit flame = {PAUSE_HIT_VALUE, pause_setting_visible_row(&m, GFX_FLAMES), -1};
       const PauseHit perf = {PAUSE_HIT_VALUE, pause_setting_visible_row(&m, GFX_OVERLAY), 1};
       assert(pause_menu_pointer(&m, &g, flame, 0) == PAUSE_ACT_NONE && !m.tab_focus && m.item == flame.item);
       assert(g.flame_opacity == 50 && m.sound == PAUSE_SOUND_CURSOR);
       assert(pause_menu_pointer(&m, &g, flame, 1) == PAUSE_ACT_SETTINGS && g.flame_opacity == 25);
       assert(pause_menu_pointer(&m, &g, perf, 1) == PAUSE_ACT_SETTINGS && g.overlay == PAUSE_PERF_FPS);
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, perf.item, 0}, 1) == PAUSE_ACT_SETTINGS && g.overlay == PAUSE_PERF_GRAPH);
       const PauseHit bloom = {PAUSE_HIT_ITEM, pause_setting_visible_row(&m, GFX_BLOOM), 0};
       assert(pause_menu_pointer(&m, &g, bloom, 1) == PAUSE_ACT_SETTINGS && g.bloom == BLOOM_OFF);
       assert(pause_menu_pointer(&m, &g, bloom, 1) == PAUSE_ACT_SETTINGS && g.bloom == BLOOM_SIMPLE);
       const PauseHit bloom_left = {PAUSE_HIT_VALUE, bloom.item, -1};
       assert(pause_menu_pointer(&m, &g, bloom_left, 1) == PAUSE_ACT_SETTINGS && g.bloom == BLOOM_OFF);
       assert(pause_menu_pointer(&m, &g, bloom_left, 1) == PAUSE_ACT_SETTINGS && g.bloom == BLOOM_FULL);
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_TAB, OPT_CHEATS, 0}, 0) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_TAB, OPT_CHEATS, 0}, 1);
       assert(m.tab == OPT_CHEATS && m.tab_focus);
       assert(pause_menu_pointer(&m, &g, perf, 1) == PAUSE_ACT_NONE && m.tab_focus);
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, -1, 0}, 1) == PAUSE_ACT_NONE);
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, 99, 0}, 1) == PAUSE_ACT_NONE);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, CHEAT_TESTS, 0}, 1);
       assert(m.decide_time >= 0);
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_NONE && m.performance_tests == PAUSE_TEST_ROOT);
       const PauseHit overall = {PAUSE_HIT_ITEM, 0, 0};
       assert(pause_menu_pointer(&m, &g, overall, 0) == PAUSE_ACT_NONE && m.decide_time < 0);
       assert(pause_menu_pointer(&m, &g, overall, 1) == PAUSE_ACT_NONE && m.decide_time >= 0);
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_NONE && m.performance_tests == PAUSE_TEST_OVERALL);
       const PauseHit hub = {PAUSE_HIT_ITEM, 4, 0};
       assert(pause_menu_pointer(&m, &g, hub, 0) == PAUSE_ACT_NONE && m.item == hub.item && m.decide_time < 0);
       assert(pause_menu_pointer(&m, &g, hub, 1) == PAUSE_ACT_PERF_TEST);
       assert(pause_cheat_item(&m, m.item) == CHEAT_PERF_HUB);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, pause_option_rows(&m) + OPT_BACK, 0}, 1);
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_NONE && m.performance_tests == PAUSE_TEST_ROOT && m.item == 0);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, 1, 0}, 1);
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_NONE && m.performance_tests == PAUSE_TEST_STAGES);
       const int last_row = pause_option_rows(&m) - 1;
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_SCROLL, last_row, 0}, 1) == PAUSE_ACT_NONE);
       assert(m.item == last_row && pause_option_window(&m).first == last_row - PAUSE_TEST_VISIBLE_ROWS + 1);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, pause_option_rows(&m) + OPT_BACK, 0}, 1);
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_NONE && m.performance_tests == PAUSE_TEST_ROOT && m.item == 1);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, 2, 0}, 1);
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_NONE && m.performance_tests == PAUSE_TEST_STAGE_SPECIFIC);
       const int colo_row = pause_option_rows(&m) - 1;
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, colo_row, 0}, 1) == PAUSE_ACT_NONE);
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_NONE && m.performance_tests == PAUSE_TEST_COLO);
       const PauseHit bubbles = {PAUSE_HIT_ITEM, pause_option_rows(&m) - 1, 0};
       assert(pause_menu_pointer(&m, &g, bubbles, 1) == PAUSE_ACT_PERF_TEST);
       assert(m.item == bubbles.item && pause_cheat_item(&m, m.item) == CHEAT_PERF_TRINITY_BUBBLES);
       for (int i = 0; i < 3; i++) {
           assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, pause_option_rows(&m) + OPT_BACK, 0}, 1) ==
                  PAUSE_ACT_NONE && m.decide_time >= 0);
           assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_NONE);
       }
       assert(!m.performance_tests && m.item == CHEAT_TESTS);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, CHEAT_MENU_ITEMS + OPT_BACK, 0}, 1);
       assert(m.decide_time >= 0);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_TAB, OPT_GENERAL, 0}, 1);
       assert(m.tab == OPT_CHEATS); /* pending decisions cannot be redirected */
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_CLOSE);
       pause_menu_open_files(&m);
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_TRASH, 0, 0}, 1) == PAUSE_ACT_NONE && !m.file_delete);
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, 0, 0}, 1) == PAUSE_ACT_NONE && m.sound == PAUSE_SOUND_CANCEL);
       m.slot[0].used = 1;
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_TRASH, 0, 0}, 1);
       step(&m, &g, (PauseInput){0});
       assert(m.page == PAUSE_PAGE_FILE_DELETE && m.item == 1);
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, 0, 0}, 1);
       assert(step(&m, &g, (PauseInput){0}) == PAUSE_ACT_DELETE);
       pause_menu_open_save(&m);
       assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, PAUSE_AUTOSAVE_SLOT, 0}, 1) == PAUSE_ACT_NONE && m.item == 0);
       pause_menu_open(&m);
       m.cinematic = 1;
       pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, 2, 0}, 1);
       step(&m, &g, (PauseInput){0});
       assert(m.page == PAUSE_PAGE_CONFIRM && m.item == 1);
}

static void cheats_visibility(void) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    g.unlimited_life = g.no_knockback = g.unlimited_ammo = g.all_weapons = g.unlock_stages = g.unlock_ray = 1;
    pause_menu_open_options(&m);
    step(&m, &g, LEFT);
    assert(m.tab == OPT_TIPS);
    step(&m, &g, TAB_RIGHT);
    assert(m.tab == OPT_GENERAL);
    pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_TAB, OPT_CHEATS, 0}, 1);
    assert(m.tab == OPT_GENERAL);

    pause_menu_page(&m, PAUSE_PAGE_ABOUT, 0, 0);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.cheats_menu);
    assert(m.page == PAUSE_PAGE_ABOUT);
    assert(step(&m, &g, BACK) == PAUSE_ACT_CLOSE);
    pause_menu_open_options(&m);
    step(&m, &g, LEFT);
    assert(m.tab == OPT_CHEATS);
    pause_menu_page(&m, PAUSE_PAGE_ABOUT, 0, 0);
    assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, 0, 0}, 1) == PAUSE_ACT_SETTINGS && !g.cheats_menu);
    assert(g.unlimited_life && g.no_knockback && g.unlimited_ammo && g.all_weapons && g.unlock_stages && g.unlock_ray);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.cheats_menu);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && !g.cheats_menu);
    step(&m, &g, DOWN);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_CLOSE);
    pause_menu_open_options(&m);
    step(&m, &g, LEFT);
    assert(m.tab == OPT_TIPS);
}

static void performance_leaves(PauseMenu *m, GraphicsSettings *g, const int *leaves, int rows) {
    assert(pause_option_rows(m) == rows && pause_option_buttons(m) == 1);
    assert(pause_option_window(m).first == 0);
    assert(pause_option_window(m).count == (rows < PAUSE_TEST_VISIBLE_ROWS ? rows : PAUSE_TEST_VISIBLE_ROWS));
    assert(pause_cheat_item(m, -1) == -1 && pause_cheat_item(m, rows + OPT_BACK) == -1);
    for (int row = 0; row < rows; row++) {
        if (row) assert(step(m, g, DOWN) == PAUSE_ACT_NONE);
        assert(m->item == row && pause_option_on(m, g, row) == -1);
        assert(pause_cheat_item(m, row) == leaves[row]);
        assert(step(m, g, LEFT) == PAUSE_ACT_NONE && step(m, g, RIGHT) == PAUSE_ACT_NONE);
        assert(step(m, g, SELECT) == PAUSE_ACT_PERF_TEST && m->sound == PAUSE_SOUND_SELECT && m->item == row);
        assert(pause_cheat_item(m, m->item) == leaves[row]);
    }
}

static void performance_hierarchy(PauseMenu *m, GraphicsSettings *g) {
    static const char *const groups[] = {"Overall game", "Stages", "Stage-specific"};
    assert(m->performance_tests == PAUSE_TEST_ROOT && pause_option_rows(m) == 3);
    for (int row = 0; row < 3; row++) {
        assert(!strcmp(pause_option_label(m, row), groups[row]));
        assert(pause_cheat_item(m, row) == -1 && pause_option_on(m, g, row) == -1);
    }
    assert(step(m, g, LEFT) == PAUSE_ACT_NONE && step(m, g, RIGHT) == PAUSE_ACT_NONE);
    assert(m->performance_tests == PAUSE_TEST_ROOT && m->item == 0);
    assert(step(m, g, SELECT) == PAUSE_ACT_NONE && m->performance_tests == PAUSE_TEST_OVERALL);
    performance_leaves(m, g, (const int[]){CHEAT_PERF_GAME, CHEAT_PERF_SWEEP, CHEAT_PERF_TUNNEL, CHEAT_PERF_BOSS_CARDS,
                                           CHEAT_PERF_HUB, CHEAT_STAGE_TIMES, CHEAT_STAGE_LOAD, CHEAT_PERF_AUTOSAVE}, 8);
    assert(step(m, g, BACK) == PAUSE_ACT_NONE && m->performance_tests == PAUSE_TEST_ROOT && m->item == 0);

    assert(step(m, g, DOWN) == PAUSE_ACT_NONE && m->item == 1);
    assert(step(m, g, SELECT) == PAUSE_ACT_NONE && m->performance_tests == PAUSE_TEST_STAGES);
    static const char *const stage_labels[] = {
        "Ray whole-stage performance test", "Colosseum whole-stage performance test", "Colosseum effects test",
        "City hotspot test", "Radio Tower hotspot test", "Oil Refinery hotspot test", "Power Plant hotspot test",
        "Mine hotspot test", "Water Works hotspot test", "Highway hotspot test", "Military Base hotspot test"};
    const int stage_tests = sizeof(stage_labels) / sizeof(*stage_labels);
    for (int row = 0; row < stage_tests; row++) assert(!strcmp(pause_option_label(m, row), stage_labels[row]));
    performance_leaves(m, g, (const int[]){CHEAT_PERF_RAY_ROUTE, CHEAT_PERF_COLO_ROUTE, CHEAT_PERF_COLO_EFFECTS,
                                           CHEAT_PERF_CITY, CHEAT_PERF_RT, CHEAT_PERF_OIL, CHEAT_PERF_EGP, CHEAT_PERF_MINE,
                                           CHEAT_PERF_WWB, CHEAT_PERF_HIW, CHEAT_PERF_MIB}, stage_tests);
    /* The list is longer than the window: it scrolls with the selection only. */
    const int last_window = pause_option_window(m).first;
    assert(last_window == stage_tests - PAUSE_TEST_VISIBLE_ROWS && last_window > 0);
    assert(step(m, g, DOWN) == PAUSE_ACT_NONE && m->item == stage_tests + OPT_BACK);
    assert(step(m, g, UP) == PAUSE_ACT_NONE && m->item == stage_tests - 1);
    while (m->item > last_window) step(m, g, UP);
    assert(pause_option_window(m).first == last_window);
    assert(step(m, g, UP) == PAUSE_ACT_NONE && pause_option_window(m).first == last_window - 1);
    assert(step(m, g, BACK) == PAUSE_ACT_NONE && m->performance_tests == PAUSE_TEST_ROOT && m->item == 1);

    assert(step(m, g, DOWN) == PAUSE_ACT_NONE && m->item == 2);
    assert(step(m, g, SELECT) == PAUSE_ACT_NONE && m->performance_tests == PAUSE_TEST_STAGE_SPECIFIC);
    static const struct { const char *name; int count, leaves[8]; } stages[] = {
        {"Power Plant", 1, {CHEAT_PERF_EGP_BLOOM}},
        {"Prison", 1, {CHEAT_PERF_PRISON}},
        {"Robot Factory", 2, {CHEAT_PERF_FACTORY, CHEAT_PERF_FACTORY_BG}},
        {"Ray", 3, {CHEAT_PERF_RAY, CHEAT_PERF_RAY_EX_STOCK, CHEAT_PERF_RAY_LASER}},
        {"Colosseum", 8, {CHEAT_PERF_TRINITY_CARD, CHEAT_PERF_TRINITY_FIGHT, CHEAT_PERF_COLO_ARENA, CHEAT_PERF_BEAM,
                          CHEAT_PERF_TRINITY_PARTS, CHEAT_PERF_TRINITY_CLOUD_FX, CHEAT_PERF_TRINITY_CLOUD_INSTANCING,
                          CHEAT_PERF_TRINITY_BUBBLES}},
    };
    const int stage_count = sizeof(stages) / sizeof(*stages);
    assert(pause_option_rows(m) == stage_count);
    for (int row = 0; row < stage_count; row++) {
        if (row) assert(step(m, g, DOWN) == PAUSE_ACT_NONE);
        assert(m->item == row && !strcmp(pause_option_label(m, row), stages[row].name));
        assert(pause_cheat_item(m, row) == -1 && pause_option_on(m, g, row) == -1);
        assert(step(m, g, SELECT) == PAUSE_ACT_NONE && m->item == 0);
        performance_leaves(m, g, stages[row].leaves, stages[row].count);
        if (m->performance_tests == PAUSE_TEST_COLO) {
            static const char *const labels[] = {"Trinity card comparison", "Trinity fight comparison",
                                                 "Colosseum arena comparison", "Trinity beam comparison",
                                                 "Trinity workload comparison", "Trinity Cloud FX profile",
                                                 "Trinity Cloud instancing comparison", "Trinity worm bubble comparison"};
            assert(stages[row].count == (int)(sizeof(labels) / sizeof(*labels)));
            for (int i = 0; i < stages[row].count; i++) assert(!strcmp(pause_option_label(m, i), labels[i]));
        }
        assert(step(m, g, BACK) == PAUSE_ACT_NONE && m->performance_tests == PAUSE_TEST_STAGE_SPECIFIC && m->item == row);
    }
    assert(step(m, g, BACK) == PAUSE_ACT_NONE && m->performance_tests == PAUSE_TEST_ROOT && m->item == 2);
    assert(step(m, g, BACK) == PAUSE_ACT_NONE && !m->performance_tests && m->item == CHEAT_TESTS && !m->tab_focus);
}

int main(void) {
    controller_rumble_test();
    next_checkpoint_test();
    underwater_effect_test();
    radiation_beam_test();
    render_resolution_test();
    desktop_display_test();
    frame_rate_limit_test();
    page_defaults_test();
       cheats_visibility();
       pointer_input();
       int held[2] = {0};
       PauseInput stick = {0};
       pause_menu_stick(&stick, held, 0.2f, -0.2f);
       assert(!stick.left && !stick.right && !stick.up && !stick.down);
       pause_menu_stick(&stick, held, -0.8f, 0.8f);
       assert(stick.left && stick.down && !stick.right && !stick.up);
       stick = (PauseInput){0};
       pause_menu_stick(&stick, held, -0.4f, 0.4f);
       assert(!stick.left && !stick.down);
       pause_menu_stick(&stick, held, -0.9f, 0.9f);
       assert(!stick.left && !stick.down);
       pause_menu_stick(&stick, held, 0, 0);
       pause_menu_stick(&stick, held, 0.8f, -0.8f);
       assert(stick.right && stick.up && !stick.left && !stick.down);
       stick = (PauseInput){.select = 1, .down = 1, .tab_left = 1};
       pause_menu_stick(&stick, held, -0.8f, 0.8f);
       assert(stick.select && stick.down && stick.tab_left && stick.left);
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    g.cheats_menu = 1;
    m.tip_count = 5;
    for (int i = 0; i < 5; i++) m.tip_pages[i] = i == 0 ? 1 : 3;
    pause_menu_open(&m);
    assert(!strcmp(pause_main_label(&m, 0), "Back to game") && !strcmp(pause_main_label(&m, 2), "Load / Save") &&
           !strcmp(pause_main_label(&m, 4), "Retire"));

    /* A pressed button waits for its 'down' frames. */
    const PauseInput select = SELECT, none = {0};
    assert(pause_menu_update(&m, &g, &select, DT) == PAUSE_ACT_NONE && m.sound == PAUSE_SOUND_SELECT);
    for (int k = 1; k < PAUSE_DECIDE_TICKS - 1; k++) assert(pause_menu_update(&m, &g, &none, DT) == PAUSE_ACT_NONE);
    assert(step(&m, &g, none) == PAUSE_ACT_RESUME);

    /* Game options: tab bar first, L/R or left/right switch tabs, down enters the page. */
    pause_menu_open(&m);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == PAUSE_OPTIONS && m.sound == PAUSE_SOUND_CURSOR);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_OPTIONS && m.tab == OPT_GENERAL && m.tab_focus);
    assert(!strcmp(pause_tab_label(OPT_GENERAL), "General"));
    const int general[] = {GFX_TEXT_LANGUAGE, GFX_AUDIO_LANGUAGE, GFX_RETRO_BGM,
#ifdef MN9_PORT
                           GFX_CONTROLLER_RUMBLE,
#endif
                           GFX_DIAGNOSTIC_LOG};
    assert(pause_option_rows(&m) == 4 + RUMBLE_ROWS && pause_setting_rows(&m) == pause_option_rows(&m));
    for (int r = 0; r < pause_setting_rows(&m); r++) {
        assert(pause_setting_item(&m, r) == general[r]);
        assert(pause_setting_visible_row(&m, general[r]) == r);
    }
    assert(pause_setting_item(&m, -1) == -1 && pause_setting_item(&m, pause_setting_rows(&m)) == -1);
    assert(pause_setting_visible_row(&m, GFX_FLAMES) == -1 && pause_setting_visible_row(&m, GFX_RETRO_HERO) == -1);
       assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && !m.tab_focus && m.item == 0);
       assert(!strcmp(pause_option_label(&m, 0), "Text language"));
       m.text_languages = (1u << 0) | (1u << 4);
       m.audio_languages = 7;
       assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.text_language == 4 && !g.audio_language);
       assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.text_language == 0);
       step(&m, &g, DOWN);
       assert(!strcmp(pause_option_label(&m, 1), "Audio language"));
       assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.audio_language == 2 && !g.text_language);
       assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.audio_language == 0);
       step(&m, &g, DOWN);
       assert(!strcmp(pause_option_label(&m, m.item), "Retro BGM"));
       assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.retro_bgm);

    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS && m.tab_focus);
    assert(step(&m, &g, TAB_LEFT) == PAUSE_ACT_NONE && m.tab == OPT_GENERAL && m.tab_focus);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS && m.tab_focus);
    assert(!strcmp(pause_tab_label(OPT_GRAPHICS), "Graphics") && FLAME_OPACITY_DEFAULT == 50);
    const int graphics[] = {GFX_FLAMES, GFX_OVERLAY, GFX_BLOOM};
    assert(pause_option_rows(&m) == 3 && pause_setting_rows(&m) == pause_option_rows(&m));
    for (int r = 0; r < pause_setting_rows(&m); r++) {
        assert(pause_setting_item(&m, r) == graphics[r]);
        assert(pause_setting_visible_row(&m, graphics[r]) == r);
    }
    assert(pause_setting_item(&m, -1) == -1 && pause_setting_item(&m, pause_setting_rows(&m)) == -1);
    const int hidden[] = {GFX_MSAA, GFX_SHADOWS, GFX_ANIMATIONS, GFX_LAMPS, GFX_ABSORB,
                          GFX_TEXT_LANGUAGE, GFX_AUDIO_LANGUAGE, GFX_RETRO_BGM, GFX_RETRO_HERO, GFX_CONTROLLER_RUMBLE};
    for (unsigned i = 0; i < sizeof(hidden) / sizeof(hidden[0]); i++)
        assert(pause_setting_visible_row(&m, hidden[i]) == -1);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && !m.tab_focus && m.item == 0);
    assert(!strcmp(pause_option_label(&m, m.item), "Flame opacity") && pause_option_on(&m, &g, m.item) == -1);
       assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.flame_opacity == 75);
       assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.flame_opacity == 100);
       assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.flame_opacity == 100);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.flame_opacity == 0);
       assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.flame_opacity == 0);
       assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == 1);
       assert(!strcmp(pause_option_label(&m, m.item), "Performance overlay"));
       assert(pause_option_on(&m, &g, m.item) == -1);
       assert(PAUSE_PERF_OFF == 0 && PAUSE_PERF_FPS == 1 && PAUSE_PERF_GRAPH == 2 && PAUSE_PERF_DETAILS == 3 &&
              PAUSE_PERF_LOG == 4 && PAUSE_PERF_DEBUG == 5 && PAUSE_PERF_PERFORMANCE == 6 && PAUSE_PERF_MODES == 7);
       static const char *const perf_labels[PAUSE_PERF_MODES] = {"Off", "FPS", "Graph", "Details", "Log", "Debug", "Performance"};
       for (int mode = 0; mode < PAUSE_PERF_MODES; mode++) assert(!strcmp(pause_performance_label(mode), perf_labels[mode]));
       /* Without the diagnostic log, Log is skipped both ways and a saved Log only shows the FPS. */
       assert(!g.diagnostic_log);
       for (int mode = 1; mode <= PAUSE_PERF_MODES; mode++)
              if (mode != PAUSE_PERF_LOG) assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.overlay == mode % PAUSE_PERF_MODES);
       for (int mode = PAUSE_PERF_MODES - 1; mode >= 0; mode--)
              if (mode != PAUSE_PERF_LOG) assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.overlay == mode);
       g.overlay = PAUSE_PERF_LOG;
       assert(pause_perf_mode(&g) == PAUSE_PERF_FPS);
       g.diagnostic_log = 1;
       assert(pause_perf_mode(&g) == PAUSE_PERF_LOG);
       g.overlay = PAUSE_PERF_OFF;
       for (int mode = 1; mode <= PAUSE_PERF_MODES; mode++)
              assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.overlay == mode % PAUSE_PERF_MODES);
       assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.overlay == PAUSE_PERF_PERFORMANCE);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.overlay == PAUSE_PERF_OFF);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.overlay == PAUSE_PERF_FPS);
       /* settings.txt of older builds: overlay_version 0 (1 Full, 2 Log) and 1 (1 Log, 2 Full, fps= separate). */
       assert(pause_perf_migrate(0, 1, 0) == PAUSE_PERF_DEBUG && pause_perf_migrate(0, 2, 0) == PAUSE_PERF_LOG);
       assert(pause_perf_migrate(1, 1, 1) == PAUSE_PERF_LOG && pause_perf_migrate(1, 2, 0) == PAUSE_PERF_DEBUG);
       assert(pause_perf_migrate(1, 0, 1) == PAUSE_PERF_FPS && pause_perf_migrate(1, 0, 0) == PAUSE_PERF_OFF);
       for (int mode = 0; mode < PAUSE_PERF_MODES; mode++) assert(pause_perf_migrate(2, mode, 0) == mode);
       assert(pause_perf_migrate(2, 9, 0) == PAUSE_PERF_OFF);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && pause_setting_item(&m, m.item) == GFX_BLOOM);
    assert(!strcmp(pause_option_label(&m, m.item), "Bloom"));
    assert(pause_option_on(&m, &g, m.item) == -1 && g.bloom == BLOOM_FULL && !strcmp(pause_bloom_label(g.bloom), "2"));
    assert(pause_setting_row(&m, &g, &select) == PAUSE_ACT_SETTINGS && g.bloom == BLOOM_OFF);
    assert(!strcmp(pause_bloom_label(g.bloom), "0"));
    assert(pause_setting_row(&m, &g, &select) == PAUSE_ACT_SETTINGS && g.bloom == BLOOM_SIMPLE);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.bloom == BLOOM_OFF);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == pause_option_rows(&m) + OPT_BACK);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.item == pause_option_rows(&m) + OPT_DEFAULT);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.flame_opacity == FLAME_OPACITY_DEFAULT &&
           g.bloom == BLOOM_FULL && g.overlay == PAUSE_PERF_OFF && g.retro_bgm);
    const int graphics_rows = pause_option_rows(&m);
    assert(step(&m, &g, UP) == PAUSE_ACT_NONE && m.item == graphics_rows - 1);
    for (int k = 0; k < graphics_rows; k++) step(&m, &g, UP);
    assert(m.tab_focus);

    /* Controls: only "Go Back"; Tips: three columns, the viewer, back to the same tip. */
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_CONTROLS && m.tab_focus);
    assert(pause_option_rows(&m) == 0 && pause_option_buttons(&m) == 1);
    assert(pause_setting_rows(&m) == 0 && pause_setting_item(&m, 0) == -1);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == OPT_BACK && !m.tab_focus);
    assert(step(&m, &g, UP) == PAUSE_ACT_NONE && m.tab_focus);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_TIPS);
    assert(pause_setting_rows(&m) == 0 && pause_option_rows(&m) == m.tip_count);
    step(&m, &g, DOWN);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.item == 1);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == 4);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.item == 4);  /* tip 5 is the last one */
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == pause_option_rows(&m) + OPT_BACK);
    assert(step(&m, &g, UP) == PAUSE_ACT_NONE && m.item == 3);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_TIP && m.tip == 3 && m.item == 0);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_TIP);  /* Decide only on the close button */
    assert(step(&m, &g, LEFT) == PAUSE_ACT_NONE && m.item == 0);
    for (int k = 0; k < 4; k++) step(&m, &g, RIGHT);
    assert(m.item == 3 && pause_tip_page(&m) == 2);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_OPTIONS && m.item == 3 && !m.tab_focus);
    step(&m, &g, UP);
    step(&m, &g, LEFT);
    assert(m.item == 0 && step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_TIP && m.item == 1);
    assert(step(&m, &g, BACK) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_OPTIONS && m.item == 0);
    assert(step(&m, &g, BACK) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_MAIN && m.item == PAUSE_OPTIONS &&
           m.sound == PAUSE_SOUND_CANCEL);

    /* Cheats (left of General, wrapping): General's "Default this page" keeps the cheat toggles. */
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_OPTIONS && m.tab == OPT_GENERAL && m.tab_focus);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_NONE && m.tab == OPT_CHEATS && !strcmp(pause_tab_label(m.tab), "Cheats"));
    assert(pause_option_rows(&m) == CHEAT_MENU_ITEMS && pause_option_buttons(&m) == 1);
    assert(pause_setting_rows(&m) == 0 && pause_setting_visible_row(&m, GFX_RETRO_BGM) == -1);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == CHEAT_LIFE && !pause_option_on(&m, &g, CHEAT_LIFE));
    assert(!strcmp(pause_option_label(&m, CHEAT_LIFE), "Unlimited Life"));
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.unlimited_life && pause_option_on(&m, &g, CHEAT_LIFE) == 1);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && !g.unlimited_life);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.unlimited_life);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == CHEAT_NO_KNOCKBACK);
    assert(!pause_option_on(&m, &g, CHEAT_NO_KNOCKBACK) && !strcmp(pause_option_label(&m, CHEAT_NO_KNOCKBACK), "No Knockback"));
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.no_knockback && g.unlimited_life);
    assert(pause_option_on(&m, &g, CHEAT_NO_KNOCKBACK) == 1);
    assert(pause_menu_pointer(&m, &g, (PauseHit){PAUSE_HIT_ITEM, CHEAT_LIFE, 0}, 1) == PAUSE_ACT_SETTINGS);
    assert(!g.unlimited_life && g.no_knockback);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.unlimited_life);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == CHEAT_NO_KNOCKBACK);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == CHEAT_AMMO && !pause_option_on(&m, &g, CHEAT_AMMO));
    assert(!strcmp(pause_option_label(&m, CHEAT_AMMO), "Unlimited Ammo"));
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.unlimited_ammo && pause_option_on(&m, &g, CHEAT_AMMO) == 1);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && !g.unlimited_ammo);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_SETTINGS && g.unlimited_ammo);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == CHEAT_WEAPONS && !pause_option_on(&m, &g, CHEAT_WEAPONS));
    assert(!strcmp(pause_option_label(&m, CHEAT_WEAPONS), "All Weapons"));
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.all_weapons && g.unlimited_life);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == CHEAT_STAGES && !pause_option_on(&m, &g, CHEAT_STAGES));
    assert(!strcmp(pause_option_label(&m, CHEAT_STAGES), "Unlock all stages"));
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.unlock_stages);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == CHEAT_RAY && !pause_option_on(&m, &g, CHEAT_RAY));
    assert(!strcmp(pause_option_label(&m, CHEAT_RAY), "Unlock Ray"));
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_SETTINGS && g.unlock_ray);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == CHEAT_TESTS);
    assert(!strcmp(pause_option_label(&m, m.item), "Performance tests"));
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && !m.performance_tests);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.performance_tests && m.item == 0 && !m.tab_focus);
    performance_hierarchy(&m, &g);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.performance_tests);
    assert(pause_option_window(&m).first == 0 && m.item == 0);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GENERAL && m.tab_focus && !m.performance_tests);
    for (int k = 0; k <= pause_option_rows(&m); k++) step(&m, &g, DOWN);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.item == pause_option_rows(&m) + OPT_DEFAULT);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SETTINGS && g.unlimited_life && g.no_knockback && g.unlimited_ammo &&
           g.all_weapons && g.unlock_stages && g.unlock_ray && g.cheats_menu);
    assert(step(&m, &g, BACK) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_MAIN && m.item == PAUSE_OPTIONS);

    /* Retire asks first; No is preselected. */
    step(&m, &g, DOWN);
    step(&m, &g, DOWN);
    step(&m, &g, DOWN);
    assert(m.item == PAUSE_RETIRE && step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_CONFIRM && m.item == 1);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_MAIN && m.item == PAUSE_RETIRE);
    step(&m, &g, SELECT);
    assert(step(&m, &g, BACK) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_MAIN);
    step(&m, &g, SELECT);
    assert(step(&m, &g, LEFT) == PAUSE_ACT_NONE && m.item == 0 && step(&m, &g, SELECT) == PAUSE_ACT_RETIRE);

    /* Cinematics drop "Load / Save" and "Restart checkpoint". */
    pause_menu_open(&m);
    m.cinematic = 1;
    assert(pause_main_visible(&m) == 3 && !strcmp(pause_main_label(&m, 2), "Retire"));
    step(&m, &g, UP);
    assert(m.item == 2 && step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_CONFIRM);
    assert(step(&m, &g, BACK) == PAUSE_ACT_NONE && m.item == 2);
    pause_menu_open(&m);
    step(&m, &g, UP);
    step(&m, &g, UP);
    assert(m.item == PAUSE_RESTART && step(&m, &g, SELECT) == PAUSE_ACT_RESTART);
    pause_menu_open(&m);
    assert(step(&m, &g, BACK) == PAUSE_ACT_RESUME);

    /* Load / Save: an empty file is saved to at once, a used one asks Load / Overwrite. */
    pause_menu_open(&m);
    m.can_save = 1;
    m.slot[1].used = 1;
    step(&m, &g, DOWN);
    step(&m, &g, DOWN);
    assert(m.item == PAUSE_FILES && step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_FILES && m.item == 0);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_SAVE && m.file == 0 && m.page == PAUSE_PAGE_FILES);
    step(&m, &g, DOWN);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_FILE_CONFIRM && m.item == 0 && m.file == 1);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_LOAD && m.file == 1 && m.page == PAUSE_PAGE_FILES && m.item == 1);
    step(&m, &g, SELECT);
    assert(step(&m, &g, RIGHT) == PAUSE_ACT_NONE && m.item == 1 && step(&m, &g, SELECT) == PAUSE_ACT_SAVE);
    step(&m, &g, SELECT);
    assert(step(&m, &g, BACK) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_FILES && m.item == 1 &&
           m.sound == PAUSE_SOUND_CANCEL);
    /* Without saving an empty file only buzzes and a used one can only be loaded. */
    m.can_save = 0;
    step(&m, &g, DOWN);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.sound == PAUSE_SOUND_CANCEL && m.page == PAUSE_PAGE_FILES);
    step(&m, &g, UP);
    step(&m, &g, SELECT);
    step(&m, &g, RIGHT);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_FILES);
    /* Back (below file 3, wrapping) and Circle return to the pause buttons. */
    step(&m, &g, DOWN);
    step(&m, &g, DOWN);
       step(&m, &g, DOWN);
    assert(m.item == PAUSE_SLOTS && step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_MAIN &&
           m.item == PAUSE_FILES);
    step(&m, &g, SELECT);
    assert(m.item == 1 && step(&m, &g, UP) == PAUSE_ACT_NONE && step(&m, &g, UP) == PAUSE_ACT_NONE && m.item == PAUSE_SLOTS);
    assert(step(&m, &g, BACK) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_MAIN && m.item == PAUSE_FILES);

    /* The title's Load game: load only; Back and Circle close it. */
    pause_menu_open_files(&m);
    assert(m.page == PAUSE_PAGE_FILES && m.from_title && !m.can_save && m.item == m.file && m.slot[m.file].used);
    step(&m, &g, SELECT);
    assert(m.page == PAUSE_PAGE_FILE_CONFIRM && step(&m, &g, SELECT) == PAUSE_ACT_LOAD);
    assert(step(&m, &g, BACK) == PAUSE_ACT_CLOSE);
    pause_menu_open_files(&m);
    step(&m, &g, UP);
    step(&m, &g, UP);
    assert(m.item == PAUSE_SLOTS && step(&m, &g, SELECT) == PAUSE_ACT_CLOSE);

       pause_menu_open_files(&m);
       m.slot[0].used = 1;
       m.slot[1].used = 0;
       m.item = 0;
       step(&m, &g, RIGHT);
       assert(m.file_delete && m.sound == PAUSE_SOUND_CURSOR);
       step(&m, &g, SELECT);
       assert(m.page == PAUSE_PAGE_FILE_DELETE && m.item == 1 && m.file == 0);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_FILES);
       step(&m, &g, RIGHT);
       step(&m, &g, SELECT);
       step(&m, &g, LEFT);
       assert(m.item == 0 && m.sound == PAUSE_SOUND_CURSOR);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_DELETE && m.file == 0 && m.page == PAUSE_PAGE_FILES);
       step(&m, &g, RIGHT);
       assert(step(&m, &g, BACK) == PAUSE_ACT_NONE && !m.file_delete);
       step(&m, &g, DOWN);
       step(&m, &g, RIGHT);
       assert(!m.file_delete && m.sound == PAUSE_SOUND_NONE);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.sound == PAUSE_SOUND_CANCEL);

       pause_menu_open_save(&m);
       m.item = 0;
       step(&m, &g, SELECT);
       assert(m.save_only && m.page == PAUSE_PAGE_FILE_CONFIRM && m.item == 1);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE);
       step(&m, &g, SELECT);
       step(&m, &g, LEFT);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_SAVE);
       step(&m, &g, DOWN);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_SAVE && m.file == 1);
       pause_file_failed(&m, "Unable to save progress.");
       assert(m.page == PAUSE_PAGE_FILE_ERROR);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.page == PAUSE_PAGE_FILES && m.item == 1);

       pause_menu_open(&m);
       m.can_save = 1;
       pause_menu_page(&m, PAUSE_PAGE_FILES, PAUSE_AUTOSAVE_SLOT, 0);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE && m.sound == PAUSE_SOUND_CANCEL);
       m.slot[PAUSE_AUTOSAVE_SLOT].used = 1;
       step(&m, &g, RIGHT);
       assert(!m.file_delete);
       step(&m, &g, SELECT);
       assert(m.page == PAUSE_PAGE_FILE_CONFIRM && m.file == PAUSE_AUTOSAVE_SLOT);
       step(&m, &g, RIGHT);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_NONE);
       step(&m, &g, SELECT);
       assert(step(&m, &g, SELECT) == PAUSE_ACT_LOAD);
       pause_menu_open_files(&m);
       assert(m.item == PAUSE_AUTOSAVE_SLOT);
       step(&m, &g, DOWN);
       assert(m.item == PAUSE_SLOTS);
       step(&m, &g, DOWN);
       assert(m.item == 0);
       pause_menu_open_save(&m);
       assert(m.item == 0 && m.file == 0 && pause_file_count(&m) == PAUSE_MANUAL_SLOTS);
       step(&m, &g, UP);
       assert(m.item == PAUSE_SLOTS);
       step(&m, &g, UP);
       assert(m.item == PAUSE_MANUAL_SLOTS - 1);

    /* Retro Hero is a General row only while the DLC is available; losing it turns the look off. */
    {
        PauseMenu r = {0};
        GraphicsSettings rg = GRAPHICS_DEFAULTS;
        assert(!rg.retro_hero && retro_hero_check(&r, &rg, 0) == 0);
        pause_menu_open_options(&r);
        assert(pause_option_rows(&r) == 4 + RUMBLE_ROWS);
        assert(retro_hero_check(&r, &rg, 1) == 0 && pause_option_rows(&r) == 5 + RUMBLE_ROWS);
        assert(pause_setting_item(&r, 2) == GFX_RETRO_BGM && pause_setting_item(&r, 3) == GFX_RETRO_HERO);
        assert(pause_setting_item(&r, 4) == (RUMBLE_ROWS ? GFX_CONTROLLER_RUMBLE : GFX_DIAGNOSTIC_LOG));
        assert(!strcmp(pause_option_label(&r, 3), "Retro Hero") && pause_option_on(&r, &rg, 3) == 0);
        step(&r, &rg, DOWN);
        step(&r, &rg, DOWN);
        step(&r, &rg, DOWN);
        step(&r, &rg, DOWN);
        assert(r.item == 3 && step(&r, &rg, SELECT) == PAUSE_ACT_SETTINGS && rg.retro_hero);
        assert(retro_hero_check(&r, &rg, 1) == 1);
        for (int row = r.item; row < pause_option_rows(&r); row++) step(&r, &rg, DOWN);
        assert(r.item == pause_option_rows(&r) + OPT_BACK);
        step(&r, &rg, RIGHT);
        assert(step(&r, &rg, SELECT) == PAUSE_ACT_SETTINGS && !rg.retro_hero);  /* "Default this page" */
        rg.retro_hero = 1;
        assert(retro_hero_check(&r, &rg, 0) == 0 && !rg.retro_hero && !r.retro_hero);
        assert(pause_option_rows(&r) == 4 + RUMBLE_ROWS);
    }

    /* From the title the options close by backing out or with "Go Back". */
    pause_menu_open_options(&m);
    assert(m.page == PAUSE_PAGE_OPTIONS && m.from_title && m.tab == OPT_GENERAL && m.tab_focus);
    assert(step(&m, &g, BACK) == PAUSE_ACT_CLOSE);
    pause_menu_open_options(&m);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_GRAPHICS);
    assert(step(&m, &g, TAB_RIGHT) == PAUSE_ACT_NONE && m.tab == OPT_CONTROLS);
    assert(step(&m, &g, DOWN) == PAUSE_ACT_NONE && m.item == OPT_BACK);
    assert(step(&m, &g, SELECT) == PAUSE_ACT_CLOSE);
    return 0;
}
