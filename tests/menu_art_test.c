/* menu.bin (tools/export_menu.py): loads, every page of the menu builds quads inside the view, tips are complete. */
#include <assert.h>
#include <stdio.h>

#include "menu_art.h"

static const char *const TOKENS[MENU_TOKENS] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j",
                                                "k", "l", "m", "n", "o", "p", "q", "r", "s", "t"};

static int language_quads;

static int build(const MenuArt *a, const PauseMenu *m, const GraphicsSettings *g) {
    static MessageQuad quads[MENU_MAX_QUADS];
    const int n = menu_art_quads(a, m, g, TOKENS, "hint", quads, MENU_MAX_QUADS);
    assert(n > 0 && n < MENU_MAX_QUADS);
    language_quads = 0;
    for (int i = 0; i < n; i++) {
        if (quads[i].texture >= LANGUAGE_TEXTURE_BASE) {
            assert((uint32_t)(quads[i].texture - LANGUAGE_TEXTURE_BASE) < g_language_font.texture_count);
            language_quads++;
        } else
            /* texture_count: the tip picture slot */
            assert(quads[i].texture >= 0 && (uint32_t)quads[i].texture <= a->texture_count);
        for (int k = 0; k < 4; k++)
            assert(quads[i].corners[k][0] > -200 && quads[i].corners[k][0] < 1160 && quads[i].corners[k][1] > -200 &&
                   quads[i].corners[k][1] < 744);
    }
    return n;
}

static PauseHit hit_piece(const MenuArt *a, const PauseMenu *m, const GraphicsSettings *g, int piece,
                          float x, float y, int kind, int item, int direction) {
    float b[4];
    assert(menu_piece_bounds(a, piece, b));
    const PauseHit hit = menu_art_hit_test(a, m, g, x + .5f * (b[0] + b[2]), y + .5f * (b[1] + b[3]));
    if (hit.kind != kind || (kind && (hit.item != item || hit.direction != direction)))
        fprintf(stderr, "page %d piece %d: hit %d/%d/%d expected %d/%d/%d\n", m->page, piece,
                hit.kind, hit.item, hit.direction, kind, item, direction);
    assert(hit.kind == kind);
    if (kind) assert(hit.item == item && hit.direction == direction);
    return hit;
}

static float tab_center(MenuTabStrip strip, int tab) {
    return strip.center + tab * strip.pitch - strip.offset;
}

static PauseHit tab_hit_at(const MenuArt *a, const PauseMenu *m, const GraphicsSettings *g, float x) {
    const MenuSpot *window = &a->spots[MS_OPT_WINDOW];
    return menu_art_hit_test(a, m, g, window->x + x, window->y + 12);
}

static PauseHit hit_visible_tab(const MenuArt *a, const PauseMenu *m, const GraphicsSettings *g, int tab) {
    const MenuTabStrip strip = menu_tab_strip(a, m);
    const float center = tab_center(strip, tab);
    const float left = fmaxf(strip.left, center - .5f * strip.pitch);
    const float right = fminf(strip.right, center + .5f * strip.pitch);
    assert(left < right);
    const PauseHit hit = tab_hit_at(a, m, g, .5f * (left + right));
    assert(hit.kind == PAUSE_HIT_TAB && hit.item == tab && hit.direction == 0);
    return hit;
}

static int advance_tab_strip(PauseMenu *m, GraphicsSettings *g) {
    int sliding = 0;
    for (int i = 0; i < 60; i++) {
        assert(pause_menu_update(m, g, &(PauseInput){0}, 1.0f / 60) == PAUSE_ACT_NONE);
        sliding |= m->tab_scroll > 0 && m->tab_scroll < 1;
    }
    return sliding;
}

static int setting_row(const PauseMenu *m, int item) {
    const int row = pause_setting_visible_row(m, item);
    assert(row >= 0 && row < pause_setting_rows(m));
    assert(pause_setting_item(m, row) == item);
    return row;
}

static void pointer_geometry(const MenuArt *a) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    menu_art_tips(a, &m);
    pause_menu_open(&m);
    const float bx = a->spots[MS_PAUSE_MENU].x + a->spots[MS_PAUSE_BUTTON].x;
    const float by = a->spots[MS_PAUSE_MENU].y + a->spots[MS_PAUSE_BUTTON].y;
    hit_piece(a, &m, &g, MP_PAUSE_BUTTON, bx, by, PAUSE_HIT_NONE, 0, 0);
    m.time = 1;
    for (int cinematic = 0; cinematic <= 1; cinematic++) {
        m.cinematic = cinematic;
        const int rows = pause_main_visible(&m);
        for (int r = 0; r < rows; r++)
            hit_piece(a, &m, &g, MP_PAUSE_BUTTON, bx,
                      by + (.5f * (5 - rows) + r) * a->spots[MS_PAUSE_BUTTON_PITCH].y, PAUSE_HIT_ITEM, r, 0);
    }
    /* A challenge's smaller window: taps follow its drawn buttons. */
    m.cinematic = 0;
    m.challenge = 1;
    static MessageQuad drawn[MENU_MAX_QUADS];
    MenuOut window = {drawn, 0, MENU_MAX_QUADS, TOKENS};
    menu_pause_page(a, &window, &m, 0, 1);
    const int rows = pause_main_visible(&m);
    assert(rows == 5 && !strcmp(pause_main_label(&m, PAUSE_RESTART), "Restart"));
    for (int r = 0, at = 0; r < rows; at++) {
        assert(at < window.count);
        if (drawn[at].texture != a->quads[a->pieces[r ? MP_PAUSE_BUTTON : MP_PAUSE_BUTTON_OVER].first].texture) continue;
        const float (*c)[2] = drawn[at].corners;
        const PauseHit hit = menu_art_hit_test(a, &m, &g, .5f * (c[0][0] + c[2][0]), .5f * (c[0][1] + c[2][1]));
        assert(hit.kind == PAUSE_HIT_ITEM && hit.item == r++ && c[2][1] < 357);
    }
    m.challenge = 0;
    m.cheats_menu = g.cheats_menu = m.can_next_checkpoint = 1;
    assert(pause_main_visible(&m) == 6);
    float button[4];
    assert(menu_piece_bounds(a, MP_PAUSE_BUTTON, button));
    for (int r = 0; r < 6; r++) {
        const float y = by + (r - .5f) * a->spots[MS_PAUSE_BUTTON_PITCH].y;
        assert(y + button[1] >= 0 && y + button[3] <= 544);
        PauseHit hit = hit_piece(a, &m, &g, MP_PAUSE_BUTTON, bx, y, PAUSE_HIT_ITEM, r, 0);
        if (r == 5) {
            build(a, &m, &g);
            assert(pause_menu_pointer(&m, &g, hit, 1) == PAUSE_ACT_NONE);
            assert(pause_menu_update(&m, &g, &(PauseInput){0}, 1) == PAUSE_ACT_NEXT_CHECKPOINT);
        }
    }
    g.cheats_menu = m.cheats_menu = 0;
    pause_menu_open_options(&m);
    m.time = 1;
    assert(m.tab == OPT_GENERAL);
    hit_piece(a, &m, &g, MP_OPT_L, a->spots[MS_OPT_WINDOW].x, a->spots[MS_OPT_WINDOW].y,
              PAUSE_HIT_TAB, OPT_TIPS, 0);
    m.cheats_menu = g.cheats_menu = 1;
    for (int tab = 0; tab < OPT_TABS; tab++) {
        pause_set_tab(&m, tab);
        advance_tab_strip(&m, &g);
        for (int k = 0; k < OPT_TABS; k++) hit_visible_tab(a, &m, &g, k);
        hit_piece(a, &m, &g, MP_OPT_L, a->spots[MS_OPT_WINDOW].x, a->spots[MS_OPT_WINDOW].y,
                  PAUSE_HIT_TAB, (tab + OPT_TABS - 1) % OPT_TABS, 0);
        hit_piece(a, &m, &g, MP_OPT_R, a->spots[MS_OPT_WINDOW].x, a->spots[MS_OPT_WINDOW].y,
                  PAUSE_HIT_TAB, (tab + 1) % OPT_TABS, 0);
        hit_piece(a, &m, &g, MP_OPT_BACK, a->spots[MS_OPT_BACK].x, a->spots[MS_OPT_BACK].y,
                  PAUSE_HIT_ITEM, pause_option_rows(&m) + OPT_BACK, 0);
        if (pause_option_buttons(&m) > 1)
            hit_piece(a, &m, &g, MP_OPT_DEFAULT, a->spots[MS_OPT_DEFAULT].x, a->spots[MS_OPT_DEFAULT].y,
                      PAUSE_HIT_ITEM, pause_option_rows(&m) + OPT_DEFAULT, 0);
        for (int r = 0; r < pause_option_rows(&m); r++) {
            if (tab == OPT_TIPS)
                hit_piece(a, &m, &g, MP_OPT_TIP, a->spots[MS_OPT_TIP].x + r % TIP_COLUMNS * a->spots[MS_OPT_TIP_PITCH].x,
                          a->spots[MS_OPT_TIP].y + r / TIP_COLUMNS * a->spots[MS_OPT_TIP_PITCH].y, PAUSE_HIT_ITEM, r, 0);
            else
                hit_piece(a, &m, &g, MP_OPT_ROW, a->spots[MS_OPT_ROW].x,
                          a->spots[MS_OPT_ROW].y + r * menu_option_pitch(a, &m), PAUSE_HIT_ITEM, r, 0);
        }
    }
    pause_set_tab(&m, OPT_CONTROLS);
    const MenuSpot *swap = &a->spots[MS_OPT_DEFAULT];
    hit_piece(a, &m, &g, MP_OPT_DEFAULT, swap->x, swap->y, PAUSE_HIT_NONE, 0, 0);
    m.controls_swap_available = 1;
    const PauseHit swap_hit = hit_piece(a, &m, &g, MP_OPT_DEFAULT, swap->x, swap->y, PAUSE_HIT_ITEM, OPT_SWAP, 0);
    assert(pause_menu_pointer(&m, &g, swap_hit, 0) == PAUSE_ACT_NONE && m.item == OPT_SWAP && !m.controls_swapped);
    assert(pause_menu_pointer(&m, &g, swap_hit, 1) == PAUSE_ACT_NONE);
    assert(pause_menu_update(&m, &g, &(PauseInput){0}, 1) == PAUSE_ACT_SWAP_CONTROLS && m.controls_swapped);
    hit_piece(a, &m, &g, MP_OPT_BACK, a->spots[MS_OPT_BACK].x, a->spots[MS_OPT_BACK].y, PAUSE_HIT_ITEM, OPT_BACK, 0);
    m.controls_swap_available = 0;
    pause_set_tab(&m, OPT_CHEATS);
    m.performance_tests = PAUSE_TEST_ROOT;
    m.item = m.tab_focus = 0;
    MenuScrollbar bar;
    assert(!menu_option_scrollbar(a, &m, &bar));
    m.performance_tests = PAUSE_TEST_STAGES;
    assert(menu_option_scrollbar(a, &m, &bar));
    float body_bounds[4], play_bounds[4], row_bounds[4], back_bounds[4];
    assert(menu_piece_bounds(a, MP_OPT_BODY, body_bounds));
    assert(menu_piece_bounds(a, MP_OPT_CHOICE, play_bounds));
    assert(menu_piece_bounds(a, MP_OPT_ROW, row_bounds));
    assert(menu_piece_bounds(a, MP_OPT_BACK, back_bounds));
    assert(bar.x > 0 && bar.x + MENU_SCROLLBAR_WIDTH < 960 && bar.y > 0 &&
           bar.y + bar.height < a->spots[MS_OPT_BACK].y);
    const float body_right = a->spots[MS_OPT_WINDOW].x + body_bounds[2];
    assert(body_right - (bar.x + MENU_SCROLLBAR_WIDTH) < 30 && bar.x + MENU_SCROLLBAR_WIDTH < body_right);
    assert(bar.x - 6 > a->spots[MS_OPT_SETTING].x + play_bounds[2]);
    assert(bar.thumb_y == bar.y && bar.thumb_height < bar.height);
    const PauseOptionWindow initial = pause_option_window(&m);
    const float pitch = a->spots[MS_OPT_ROW_PITCH].y;
    const float limit = fminf(a->spots[MS_OPT_WINDOW].y + body_bounds[3], a->spots[MS_OPT_BACK].y + back_bounds[1]);
    const float last_bottom = a->spots[MS_OPT_ROW].y + row_bounds[3] + (initial.count - 1) * pitch;
    assert(menu_option_pitch(a, &m) == pitch && last_bottom <= limit && last_bottom + pitch > limit);
    const float track_x = bar.x + MENU_SCROLLBAR_WIDTH * .5f;
    const PauseHit bottom = menu_art_hit_test(a, &m, &g, track_x, bar.y + bar.height - 1);
    assert(bottom.kind == PAUSE_HIT_SCROLL && bottom.item == pause_option_rows(&m) - 1);
    assert(pause_menu_pointer(&m, &g, bottom, 0) == PAUSE_ACT_NONE && m.item == 0);
    assert(pause_menu_pointer(&m, &g, bottom, 1) == PAUSE_ACT_NONE && m.item == bottom.item && m.decide_time < 0);
    assert(menu_option_scrollbar(a, &m, &bar));
    assert(fabsf((bar.thumb_y + bar.thumb_height) - (bar.y + bar.height)) < .01f);
    build(a, &m, &g);
    const PauseOptionWindow end = pause_option_window(&m);
    assert(end.first > initial.first && end.first + end.count == pause_option_rows(&m));
    for (int i = 0; i < end.count; i++) {
        const int r = end.first + i;
        const float y = i * menu_option_pitch(a, &m);
        hit_piece(a, &m, &g, MP_OPT_ROW, a->spots[MS_OPT_ROW].x, a->spots[MS_OPT_ROW].y + y,
                  PAUSE_HIT_ITEM, r, 0);
        hit_piece(a, &m, &g, MP_OPT_CHOICE, a->spots[MS_OPT_SETTING].x, a->spots[MS_OPT_SETTING].y + y,
                  PAUSE_HIT_ITEM, r, 0);
    }
    hit_piece(a, &m, &g, MP_OPT_BACK, a->spots[MS_OPT_BACK].x, a->spots[MS_OPT_BACK].y,
              PAUSE_HIT_ITEM, pause_option_rows(&m) + OPT_BACK, 0);
    pause_set_tab(&m, OPT_GENERAL);
    advance_tab_strip(&m, &g);
#ifdef MN9_PORT
    const int rumble_row = setting_row(&m, GFX_CONTROLLER_RUMBLE);
    const float rumble_dy = rumble_row * menu_option_pitch(a, &m);
    const float rumble_y = a->spots[MS_OPT_ROW].y + rumble_dy;
    assert(rumble_y + row_bounds[3] < a->spots[MS_OPT_BACK].y + back_bounds[1]);
    hit_piece(a, &m, &g, MP_OPT_ROW, a->spots[MS_OPT_ROW].x, rumble_y, PAUSE_HIT_ITEM, rumble_row, 0);
    for (int on = 0; on <= 1; on++) {
        assert(g.controller_rumble == on);
        build(a, &m, &g);
        const PauseHit hit = hit_piece(a, &m, &g, on ? MP_OPT_TOGGLE_ON : MP_OPT_TOGGLE_OFF,
                                      a->spots[MS_OPT_SETTING].x, a->spots[MS_OPT_SETTING].y + rumble_dy,
                                      PAUSE_HIT_ITEM, rumble_row, 0);
        assert(pause_menu_pointer(&m, &g, hit, 0) == PAUSE_ACT_NONE && g.controller_rumble == on);
        assert(pause_menu_pointer(&m, &g, hit, 1) == PAUSE_ACT_SETTINGS && g.controller_rumble == !on);
    }
#endif
    assert(pause_setting_visible_row(&m, GFX_FLAMES) < 0);
    pause_set_tab(&m, OPT_GRAPHICS);
    assert(pause_setting_visible_row(&m, GFX_CONTROLLER_RUMBLE) < 0);
    for (int extras = 0; extras <= 1; extras++) {
        m.underwater_effect_available = extras;
        m.radiation_choices = extras ? RADIATION_CHOICES : 0;
        if (extras) {
            m.fps_limits = pause_fps_limit_bit(30) | pause_fps_limit_bit(60) | pause_fps_limit_bit(120) | pause_fps_limit_bit(0);
            strcpy(m.render_resolution, "2560x1440");
        }
        const int bloom_row = setting_row(&m, GFX_BLOOM);
        const float bloom_y = a->spots[MS_OPT_ROW].y + bloom_row * menu_option_pitch(a, &m);
        assert(bloom_y + row_bounds[3] < a->spots[MS_OPT_BACK].y + back_bounds[1]);
        hit_piece(a, &m, &g, MP_OPT_ROW, a->spots[MS_OPT_ROW].x, bloom_y, PAUSE_HIT_ITEM, bloom_row, 0);
        for (int setting = 0; setting < 2; setting++) {
            const int r = setting_row(&m, setting ? GFX_OVERLAY : GFX_FLAMES);
            const float x = a->spots[MS_OPT_SETTING].x, y = a->spots[MS_OPT_SETTING].y + r * menu_option_pitch(a, &m);
            for (int value = 0; value < (setting ? 3 : 5); value++) {
                if (setting) g.overlay = value;
                else g.flame_opacity = value * 25;
                build(a, &m, &g);
                for (int dir = -1; dir <= 1; dir += 2)
                    hit_piece(a, &m, &g, dir < 0 ? MP_OPT_CHOICE_LEFT : MP_OPT_CHOICE_RIGHT, x, y,
                              menu_value_arrow(&m, &g, r, dir) ? PAUSE_HIT_VALUE : PAUSE_HIT_NONE, r, dir);
                hit_piece(a, &m, &g, MP_OPT_CHOICE, x, y, PAUSE_HIT_ITEM, r, 0);
            }
        }
        if (!extras) continue;
        g.fps_limit = 0;
        const int fps_row = setting_row(&m, GFX_FPS_LIMIT);
        const float fps_y = a->spots[MS_OPT_SETTING].y + fps_row * menu_option_pitch(a, &m);
        hit_piece(a, &m, &g, MP_OPT_CHOICE_RIGHT, a->spots[MS_OPT_SETTING].x, fps_y, PAUSE_HIT_VALUE, fps_row, 1);

        const int water_row = setting_row(&m, GFX_UNDERWATER_EFFECT);
        const float water_x = a->spots[MS_OPT_SETTING].x;
        const float water_y = a->spots[MS_OPT_SETTING].y + water_row * menu_option_pitch(a, &m);
        for (int mode = UNDERWATER_OFF; mode < UNDERWATER_MODES; mode++) {
            g.underwater_effect = mode;
            build(a, &m, &g);
            const PauseHit left = hit_piece(a, &m, &g, MP_OPT_CHOICE_LEFT, water_x, water_y, PAUSE_HIT_VALUE, water_row, -1);
            const PauseHit right = hit_piece(a, &m, &g, MP_OPT_CHOICE_RIGHT, water_x, water_y, PAUSE_HIT_VALUE, water_row, 1);
            assert(pause_menu_pointer(&m, &g, right, 1) == PAUSE_ACT_SETTINGS &&
                   g.underwater_effect == (mode + 1) % UNDERWATER_MODES);
            assert(pause_menu_pointer(&m, &g, left, 1) == PAUSE_ACT_SETTINGS && g.underwater_effect == mode);
        }
        const int resolution_row = setting_row(&m, GFX_RESOLUTION);
        const float dy = resolution_row * menu_option_pitch(a, &m);
        const float x = a->spots[MS_OPT_SETTING].x, y = a->spots[MS_OPT_SETTING].y + dy;
        assert(resolution_row == 0);
        assert(a->spots[MS_OPT_ROW].y + (pause_option_rows(&m) - 1) * menu_option_pitch(a, &m) + row_bounds[3] <
               a->spots[MS_OPT_BACK].y + back_bounds[1]);
        assert(!menu_value_arrow(&m, &g, resolution_row, -1) && !menu_value_arrow(&m, &g, resolution_row, 1));
        hit_piece(a, &m, &g, MP_OPT_CHOICE, x, y, PAUSE_HIT_ITEM, resolution_row, 0);
        build(a, &m, &g);
        hit_piece(a, &m, &g, MP_OPT_DEFAULT, a->spots[MS_OPT_DEFAULT].x, a->spots[MS_OPT_DEFAULT].y,
                  PAUSE_HIT_ITEM, pause_option_rows(&m) + OPT_DEFAULT, 0);
    }
    /* The actual emitted long label stops before the left arrow, even for the widest label. */
    MessageQuad quads[128];
    MenuOut out = {quads, 0, 128, TOKENS};
    float bounds[4];
    assert(menu_piece_bounds(a, MP_OPT_CHOICE_LEFT, bounds));
    const float value_left = a->spots[MS_OPT_SETTING].x + bounds[0];
    menu_option_label(a, &out, a->spots[MS_OPT_ROW].x, a->spots[MS_OPT_ROW].y,
                      "Performance overlay", value_left, 1);
    assert(out.count > 0);
    for (int i = 0; i < out.count; i++)
        for (int k = 0; k < 4; k++) assert(quads[i].corners[k][0] <= value_left - 7.99f);
    for (int save_only = 0; save_only <= 1; save_only++) {
        pause_menu_open_files(&m);
        m.save_only = save_only;
        m.time = 1;
        for (int k = 0; k < pause_file_count(&m); k++) {
            m.slot[k].used = 1;
            const float x = a->spots[MS_FILES_SLOT].x;
            const float y = a->spots[MS_FILES_SLOT].y - (save_only ? 0 : a->spots[MS_FILES_SLOT_PITCH].y - 16) +
                            k * a->spots[MS_FILES_SLOT_PITCH].y;
            hit_piece(a, &m, &g, MP_FILES_SLOT, x, y, PAUSE_HIT_ITEM, k, 0);
            if (k < PAUSE_MANUAL_SLOTS)
                hit_piece(a, &m, &g, MP_FILES_TRASH, x + a->spots[MS_FILES_TRASH].x, y + a->spots[MS_FILES_TRASH].y,
                          PAUSE_HIT_TRASH, k, 0);
        }
        hit_piece(a, &m, &g, MP_FILES_BACK, a->spots[MS_FILES_BACK].x, a->spots[MS_FILES_BACK].y,
                  PAUSE_HIT_ITEM, PAUSE_SLOTS, 0);
    }
    const int dialogs[] = {PAUSE_PAGE_CONFIRM, PAUSE_PAGE_FILE_CONFIRM, PAUSE_PAGE_FILE_DELETE, PAUSE_PAGE_FILE_ERROR};
    for (unsigned d = 0; d < sizeof(dialogs) / sizeof(dialogs[0]); d++) {
        pause_menu_page(&m, dialogs[d], 0, 0);
        const int error = m.page == PAUSE_PAGE_FILE_ERROR;
        for (int k = 0; k < (error ? 1 : 2); k++) {
            const MenuSpot *s = &a->spots[k ? MS_POPUP_NO : MS_POPUP_YES];
            hit_piece(a, &m, &g, MP_POPUP_BUTTON, a->spots[MS_POPUP].x +
                      (error ? .5f * (a->spots[MS_POPUP_YES].x + a->spots[MS_POPUP_NO].x) : s->x),
                      a->spots[MS_POPUP].y + s->y, PAUSE_HIT_ITEM, k, 0);
        }
        /* Backdrop file/pause buttons must never be click-through. */
        hit_piece(a, &m, &g, MP_FILES_BACK, a->spots[MS_FILES_BACK].x, a->spots[MS_FILES_BACK].y, PAUSE_HIT_NONE, 0, 0);
    }
    for (int tip = 0; tip < m.tip_count; tip++) {
        pause_open_tip(&m, tip);
        m.time = 1;
        const float x = a->spots[MS_TIP].x, y = a->spots[MS_TIP].y;
        const int pages = m.tip_pages[tip];
        hit_piece(a, &m, &g, MP_TIP_BUTTON, x + a->spots[MS_TIP_BUTTON].x, y + a->spots[MS_TIP_BUTTON].y,
                  PAUSE_HIT_ITEM, pages, 0);
        for (int k = 0; pages > 1 && k < pages; k++)
            hit_piece(a, &m, &g, MP_TIP_DOT,
                      x + a->spots[MS_TIP_DOT0].x + (pages - 1 - k) * a->spots[MS_TIP_DOT_PITCH].x,
                      y + a->spots[MS_TIP_DOT0].y, PAUSE_HIT_ITEM, k, 0);
    }
    assert(menu_art_hit_test(a, &m, &g, -1, 100).kind == PAUSE_HIT_NONE);
    assert(menu_art_hit_test(a, &m, &g, 100, 545).kind == PAUSE_HIT_NONE);
    m.decide_time = m.time;
    hit_piece(a, &m, &g, MP_TIP_BUTTON, a->spots[MS_TIP].x + a->spots[MS_TIP_BUTTON].x,
              a->spots[MS_TIP].y + a->spots[MS_TIP_BUTTON].y, PAUSE_HIT_NONE, 0, 0);
}

/* Horizontal clipping keeps the texture, vertical UVs and window-relative Y of the source plate. */
static int matches_tab_plate(const MessageQuad *q, const MessageQuad *source, float wy) {
    if (q->texture != source->texture || fabsf(q->uv[1] - source->uv[1]) > .0001f ||
        fabsf(q->uv[3] - source->uv[3]) > .0001f) return 0;
    for (int k = 0; k < 4; k++)
        if (fabsf(q->corners[k][1] - (wy + source->corners[k][1])) > .001f) return 0;
    return 1;
}

static void check_tab_plates(const MenuArt *a, PauseMenu m, const GraphicsSettings *g) {
    static MessageQuad quads[MENU_MAX_QUADS];
    const MenuSpot *window = &a->spots[MS_OPT_WINDOW];
    const MenuTabStrip strip = menu_tab_strip(a, &m);
    const int tabs = pause_option_tabs(&m);
    const float epsilon = .01f;
    for (m.tab_focus = 0; m.tab_focus <= 1; m.tab_focus++) {
        const MenuPiece *piece = &a->pieces[m.tab_focus ? MP_OPT_TABS1_OVER : MP_OPT_TABS1];
        assert(piece->count >= 2);
        const MessageQuad *plates = &a->quads[piece->first];
        const int n = menu_art_quads(a, &m, g, TOKENS, NULL, quads, MENU_MAX_QUADS);
        int count = 0;
        for (int i = 0; i < n; i++)
            count += matches_tab_plate(&quads[i], &plates[0], window->y) || matches_tab_plate(&quads[i], &plates[1], window->y);
        assert(count == tabs);
        for (int tab = 0; tab < tabs; tab++) {
            const int inactive = tab != m.tab;
            const MessageQuad *source = &plates[inactive];
            const float dx = (tab - inactive) * strip.pitch - strip.offset;
            const float x0 = source->corners[0][0] + dx, x1 = source->corners[1][0] + dx;
            const float left = fmaxf(x0, strip.left), right = fminf(x1, strip.right);
            assert(left < right);
            int seen = 0;
            for (int i = 0; i < n; i++) {
                const MessageQuad *q = &quads[i];
                if (!matches_tab_plate(q, source, window->y) ||
                    fabsf(q->corners[0][0] - window->x - left) > epsilon ||
                    fabsf(q->corners[1][0] - window->x - right) > epsilon) continue;
                const float scale = (source->uv[2] - source->uv[0]) / (x1 - x0);
                assert(fabsf(q->uv[0] - source->uv[0] - (left - x0) * scale) < .001f);
                assert(fabsf(q->uv[2] - source->uv[0] - (right - x0) * scale) < .001f);
                seen++;
            }
            assert(seen == 1);
        }
    }
}

/* The focus artwork extends beyond the clickable slot at both ends of the strip. */
static void check_tab_focus(const MenuArt *a, const PauseMenu *m, const GraphicsSettings *g) {
    static MessageQuad quads[MENU_MAX_QUADS];
    const MenuSpot *window = &a->spots[MS_OPT_WINDOW];
    const MenuPiece focus = a->pieces[MP_OPT_TAB1_FOCUS];
    const MenuTabStrip strip = menu_tab_strip(a, m);
    const float x = window->x + m->tab * strip.pitch - strip.offset;
    assert(m->tab_focus);
    const int n = menu_art_quads(a, m, g, TOKENS, NULL, quads, MENU_MAX_QUADS);
    for (uint32_t j = 0; j < focus.count; j++) {
        const MessageQuad *source = &a->quads[focus.first + j];
        if (source->mul[3] <= 0.0f) continue;
        int found = 0;
        for (int i = 0; i < n; i++) {
            const MessageQuad *q = &quads[i];
            if (!matches_tab_plate(q, source, window->y)) continue;
            int match = fabsf(q->uv[0] - source->uv[0]) < .001f && fabsf(q->uv[2] - source->uv[2]) < .001f;
            for (int k = 0; k < 4; k++) match &= fabsf(q->corners[k][0] - (x + source->corners[k][0])) < .001f;
            found |= match;
        }
        assert(found);
    }
}

static void cheats_tab_art(const MenuArt *a) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    assert(OPT_GENERAL == 0 && OPT_GRAPHICS == 1 && OPT_CONTROLS == 2 && OPT_TIPS == 3 && OPT_CHEATS == 4 && OPT_TABS == 5);
    m.cheats_menu = g.cheats_menu = 1;
    pause_menu_open_options(&m);
    m.time = 1;
    assert(m.tab == OPT_GENERAL && m.tab_scroll == 0);
    const MenuTabStrip start = menu_tab_strip(a, &m);
    assert(start.left < start.right && start.pitch > 0);
    const float cheats_center = tab_center(start, OPT_CHEATS);
    assert(cheats_center - .5f * start.pitch < start.right && cheats_center + .5f * start.pitch > start.right);
    check_tab_plates(a, m, &g);
    check_tab_focus(a, &m, &g);
    const PauseHit past_right = tab_hit_at(a, &m, &g, start.right + 1);
    assert(past_right.kind != PAUSE_HIT_TAB || past_right.item != OPT_CHEATS);
    const PauseHit cheats = hit_visible_tab(a, &m, &g, OPT_CHEATS);
    assert(pause_menu_pointer(&m, &g, cheats, 0) == PAUSE_ACT_NONE && m.tab == OPT_GENERAL);
    assert(pause_menu_pointer(&m, &g, cheats, 1) == PAUSE_ACT_NONE && m.tab == OPT_CHEATS && m.tab_focus);
    assert(advance_tab_strip(&m, &g) && fabsf(m.tab_scroll - 1) < .001f);

    const MenuTabStrip end = menu_tab_strip(a, &m);
    const float selected_center = tab_center(end, OPT_CHEATS), general_center = tab_center(end, OPT_GENERAL);
    assert(end.offset > start.offset);
    assert(selected_center - .5f * end.pitch >= end.left - .01f && selected_center + .5f * end.pitch <= end.right + .01f);
    assert(general_center - .5f * end.pitch < end.left && general_center + .5f * end.pitch > end.left);
    hit_visible_tab(a, &m, &g, OPT_CHEATS);
    check_tab_plates(a, m, &g);
    check_tab_focus(a, &m, &g);
    const PauseHit past_left = tab_hit_at(a, &m, &g, end.left - 1);
    assert(past_left.kind != PAUSE_HIT_TAB || past_left.item != OPT_GENERAL);
    const PauseHit general = hit_visible_tab(a, &m, &g, OPT_GENERAL);
    assert(pause_menu_pointer(&m, &g, general, 0) == PAUSE_ACT_NONE && m.tab == OPT_CHEATS);
    assert(pause_menu_pointer(&m, &g, general, 1) == PAUSE_ACT_NONE && m.tab == OPT_GENERAL && m.tab_focus);
    assert(advance_tab_strip(&m, &g) && fabsf(m.tab_scroll) < .001f);
    assert(fabsf(menu_tab_strip(a, &m).offset - start.offset) < .01f);

    g.cheats_menu = 0;
    advance_tab_strip(&m, &g);
    assert(m.tab == OPT_GENERAL && pause_option_tabs(&m) == OPT_CHEATS);
    check_tab_plates(a, m, &g);
    check_tab_focus(a, &m, &g);
    for (int tab = OPT_GENERAL; tab <= OPT_TIPS; tab++) hit_visible_tab(a, &m, &g, tab);
    const float peek_x = .5f * (fmaxf(start.left, cheats_center - .5f * start.pitch) + start.right);
    const PauseHit disabled = tab_hit_at(a, &m, &g, peek_x);
    assert(disabled.kind != PAUSE_HIT_TAB || disabled.item != OPT_CHEATS);
    assert(pause_menu_pointer(&m, &g, cheats, 1) == PAUSE_ACT_NONE && m.tab == OPT_GENERAL);
}

static void save_form_art(const MenuArt *a) {
    PauseMenu m = {0};
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    static MessageQuad quads[MENU_MAX_QUADS];
    pause_menu_open_files(&m);
    m.time = 1;
    m.slot[0].used = 1;
    const int base = menu_art_quads(a, &m, &g, TOKENS, NULL, quads, MENU_MAX_QUADS);
    /* Sparse unlocks use the first two positions; an empty file doesn't display icons. */
    m.slot[0].forms = (1u << 1) | (1u << 7);
    m.slot[1].forms = 0xffu;
    const int n = menu_art_quads(a, &m, &g, TOKENS, NULL, quads, MENU_MAX_QUADS);
    const float x = a->spots[MS_FILES_SLOT].x;
    const float y = a->spots[MS_FILES_SLOT].y - a->spots[MS_FILES_SLOT_PITCH].y + 16;
    const int forms[] = {MP_FILES_FORM2, MP_FILES_FORM8};
    int search = 0, emitted = 0;
    for (int k = 0; k < 2; k++) {
        const MenuPiece *piece = &a->pieces[forms[k]];
        const MenuSpot *at = &a->spots[MS_FILES_FORM1 + k];
        assert(piece->count > 0);
        for (uint32_t j = 0; j < piece->count; j++) {
            const MessageQuad *q = &a->quads[piece->first + j];
            if (q->mul[3] <= 0) continue;
            for (; search < n; search++) {
                const MessageQuad *r = &quads[search];
                int matches = r->texture == q->texture;
                for (int corner = 0; corner < 4; corner++)
                    matches &= fabsf(r->corners[corner][0] - (x + at->x + q->corners[corner][0])) < .001f &&
                               fabsf(r->corners[corner][1] - (y + at->y + q->corners[corner][1])) < .001f;
                if (matches) break;
            }
            assert(search++ < n);
            emitted++;
        }
    }
    assert(emitted > 0 && n == base + emitted);
}

int main(int argc, char **argv) {
    if (argc < 2) return 0;
    static MenuArt a;
    assert(menu_art_load(&a, argv[1]) == 0);
    pointer_geometry(&a);
    cheats_tab_art(&a);
    save_form_art(&a);
    assert(a.tip_count == 31 && !strcmp(a.tips[0].title, "Screen Display 1"));
    /* Translated Latin text: Latin-1 letters at their own codes, Windows-1252 punctuation from slot 256. */
    for (uint32_t i = 0; i < a.font_count; i++) {
        const MessageFont *f = &a.fonts[i];
        assert(f->first == 32 && f->first + f->count >= 288);
        assert(f->glyphs[0xE4 - f->first].w > 0 && f->glyphs[0xDF - f->first].w > 0 && f->glyphs[0xE9 - f->first].w > 0);
        assert(f->glyphs[0x92 + 0x80 - f->first].w > 0);
    }
    int pictures = 0;
    for (uint32_t i = 0; i < a.tip_count; i++)
        for (int p = 0; p < a.tips[i].pages; p++) {
            const int picture = a.tips[i].page[p].texture;
            assert(picture >= 0);
            if (picture + 1 > pictures) pictures = picture + 1;
            if (argc < 3) continue;
            LevelTexture t;
            assert(menu_tip_picture_read(argv[2], picture, &t) == 0);
            const unsigned raster = t.width / 512;
            assert(raster == 1 || raster == 2);
            assert(t.format == TEX_DXT1 && t.width == 512 * raster && t.height == 256 * raster &&
                   t.size == 512 * 256 * raster * raster / 2);
            free((void *)t.data);
        }
    if (argc >= 3) {
        LevelTexture t;
        assert(menu_tip_picture_read(argv[2], pictures, &t) != 0 && menu_tip_picture_read(argv[2], -1, &t) != 0);
        assert(menu_tip_picture_read(argv[1], 0, &t) != 0);
    }
    static PauseMenu m;
    GraphicsSettings g = GRAPHICS_DEFAULTS;
    m.cheats_menu = g.cheats_menu = 1;
    menu_art_tips(&a, &m);
    pause_menu_open(&m);
    assert(build(&a, &m, &g) < 40);  /* the first frame of openBasic: only the guide bar is visible */
    m.time = 1.0f;
    const int main_quads = build(&a, &m, &g);
    m.cinematic = 1;
    assert(build(&a, &m, &g) < main_quads);
    m.cinematic = 0;
    pause_menu_page(&m, PAUSE_PAGE_CONFIRM, 1, 0);
    assert(build(&a, &m, &g) > main_quads);
    pause_menu_page(&m, PAUSE_PAGE_ABOUT, 0, 0);
    build(&a, &m, &g);
    hit_piece(&a, &m, &g, MP_OPT_ROW, a.spots[MS_OPT_ROW].x, MENU_ABOUT_ROW_Y, PAUSE_HIT_ITEM, 0, 0);
    hit_piece(&a, &m, &g, MP_OPT_TOGGLE_ON, a.spots[MS_OPT_SETTING].x, MENU_ABOUT_ROW_Y, PAUSE_HIT_ITEM, 0, 0);
    hit_piece(&a, &m, &g, MP_OPT_TOGGLE_OFF, a.spots[MS_OPT_SETTING].x, MENU_ABOUT_ROW_Y, PAUSE_HIT_ITEM, 0, 0);
    hit_piece(&a, &m, &g, MP_POPUP_BUTTON,
              a.spots[MS_POPUP].x + .5f * (a.spots[MS_POPUP_YES].x + a.spots[MS_POPUP_NO].x),
              a.spots[MS_POPUP].y + a.spots[MS_POPUP_YES].y, PAUSE_HIT_ITEM, 1, 0);
    pause_menu_open(&m);
    m.time = 1;
    pause_select(&m, pause_main_row(&m, PAUSE_OPTIONS));
    assert(pause_menu_update(&m, &g, &(PauseInput){.select = 1}, 0) == PAUSE_ACT_NONE);
    advance_tab_strip(&m, &g);
    assert(m.page == PAUSE_PAGE_OPTIONS && m.tab == OPT_GENERAL);
    for (int tab = 0; tab < OPT_TABS; tab++) {
        pause_set_tab(&m, tab);
        advance_tab_strip(&m, &g);
        for (int focus = 0; focus < 2; focus++) {
            m.tab_focus = focus;
            build(&a, &m, &g);
        }
        assert(menu_art_wallpaper(&m) && (menu_art_controls(&m) > 0.0f) == (tab == OPT_CONTROLS));
    }
    g.flame_opacity = 0;
    pause_set_tab(&m, OPT_GRAPHICS);
    build(&a, &m, &g);
    pause_set_tab(&m, OPT_TIPS);
    int longest = 0;
    for (int tip = 0; tip < m.tip_count; tip++) {
        pause_open_tip(&m, tip);
        m.time = 1.0f;
        for (m.item = 0; m.item <= m.tip_pages[tip]; m.item++) {
            assert(menu_art_tip_picture(&a, &m) == a.tips[tip].page[pause_tip_page(&m)].texture);
            const int n = build(&a, &m, &g);
            if (n > longest) longest = n;
        }
    }
    pause_menu_open_files(&m);
    assert(menu_art_tip_picture(&a, &m) == -1);
    m.time = 1;
    m.slot[0] = (PauseSlot){1, 340, 26450, 0x41u};
    m.item = 0;
    build(&a, &m, &g);
    m.slot[PAUSE_AUTOSAVE_SLOT] = (PauseSlot){1, 356399, 9999999, 0xffu};
    m.item = PAUSE_AUTOSAVE_SLOT;
    build(&a, &m, &g);
    m.item = 0;
    m.file_delete = 1;
    build(&a, &m, &g);
    m.decide_time = m.time;
    build(&a, &m, &g);
    pause_menu_page(&m, PAUSE_PAGE_FILE_DELETE, 1, 0);
    assert(menu_art_wallpaper(&m));
    build(&a, &m, &g);
    pause_menu_open_save(&m);
    pause_menu_page(&m, PAUSE_PAGE_FILE_CONFIRM, 1, 0);
    build(&a, &m, &g);
    pause_file_failed(&m, "\n\n\nUnable to save progress.");
    m.time = 1;
    assert(menu_art_wallpaper(&m));
    build(&a, &m, &g);
    /* Every imported language draws the options page; non-Latin scripts through their own font. */
    language_init(argv[1]);
    for (int language = 0; language < LANGUAGE_COUNT; language++) {
        if (!(g_language.available & (1u << language))) continue;
        assert(language_select(language) == language);
        pause_menu_open_options(&m);
        pause_set_tab(&m, OPT_GRAPHICS);
        m.time = 1;
        for (int mode = 0; mode < PAUSE_PERF_MODES; mode++) {
            g.overlay = mode;
            build(&a, &m, &g);
            assert((language >= LANGUAGE_LATIN_COUNT) == (language_quads > 0));
        }
        MessageQuad label_quads[128];
        MenuOut label_out = {label_quads, 0, 128, TOKENS};
        float choice_bounds[4];
        assert(menu_piece_bounds(&a, MP_OPT_CHOICE_LEFT, choice_bounds));
        const float value_left = a.spots[MS_OPT_SETTING].x + choice_bounds[0];
        menu_option_label(&a, &label_out, a.spots[MS_OPT_ROW].x, a.spots[MS_OPT_ROW].y,
                          "Performance overlay", value_left, 1);
        assert(label_out.count > 0 && label_out.count < label_out.max);
        for (int quad = 0; quad < label_out.count; quad++)
            for (int vertex = 0; vertex < 4; vertex++)
                assert(label_quads[quad].corners[vertex][0] <= value_left - 7.99f);
        const MenuSpot *swap = &a.spots[MS_OPT_DEFAULT];
        float swap_bounds[4];
        assert(menu_piece_bounds(&a, MP_OPT_DEFAULT, swap_bounds));
        label_out.count = 0;
        menu_piece(&a, &label_out, MP_OPT_DEFAULT, swap->x, swap->y, 1, 1, 1);
        const int first_swap_glyph = label_out.count;
        pause_set_tab(&m, OPT_CONTROLS);
        for (int on = 0; on <= 1; on++) {
            m.controls_swapped = on;
            label_out.count = 0;
            menu_button(&a, &label_out, &m, MP_OPT_DEFAULT, swap->x, swap->y, MS_OPT_DEFAULT_TEXT,
                        pause_button_label(&m, OPT_SWAP), 0, 0, 1);
            assert(label_out.count > first_swap_glyph && label_out.count < label_out.max);
            for (int q = first_swap_glyph; q < label_out.count; q++)
                for (int v = 0; v < 4; v++) {
                    const float x = label_quads[q].corners[v][0];
                    assert(x >= swap->x + swap_bounds[0] && x <= swap->x + swap_bounds[2]);
                }
        }
        pause_menu_open(&m);
        m.time = 1;
        build(&a, &m, &g);
        pause_menu_open_options(&m);
        for (int tab = 0; tab < pause_option_tabs(&m); tab++) {
            pause_set_tab(&m, tab);
            advance_tab_strip(&m, &g);
            build(&a, &m, &g);
        }
        for (int tip = 0; tip < m.tip_count; tip++) {
            pause_open_tip(&m, tip);
            m.time = 1;
            for (m.item = 0; m.item <= m.tip_pages[tip]; m.item++) build(&a, &m, &g);
        }
        pause_menu_open_files(&m);
        m.time = 1;
        m.slot[0] = (PauseSlot){1, 356399, 9999999, 0xffu};
        build(&a, &m, &g);
        pause_menu_page(&m, PAUSE_PAGE_FILE_DELETE, 1, 0);
        m.time = 1;
        build(&a, &m, &g);
    }
    language_select(0);
    printf("menu.bin: %u textures, %u quads, %u tips; quads per frame: pause %d, longest tip page %d\n", a.texture_count,
           a.quad_count, a.tip_count, main_quads, longest);
    menu_art_drop_pixels(&a);
    menu_art_free(&a);
    return 0;
}
