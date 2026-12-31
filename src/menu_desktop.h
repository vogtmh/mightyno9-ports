#ifndef MN9_MENU_DESKTOP_H
#define MN9_MENU_DESKTOP_H
/* Desktop 5x7 pixel font: the plain-text pause menu (without menu.bin), the Controls tab and message overlays. */
#include "pause_menu.h"
#include "control_menu.h"
#include "menu_art.h"
#include "perf_overlay.h"

typedef struct { char c; unsigned char rows[7]; } MenuGlyph;

static const MenuGlyph menu_glyphs[] = {
    {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}}, {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},
    {'D', {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}}, {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},
    {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}}, {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}}, {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}},
    {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}}, {'N', {0x11,0x11,0x19,0x15,0x13,0x11,0x11}},
    {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}}, {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}}, {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'.', {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}},
    {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}}, {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'W', {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}}, {':', {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}},
    {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}}, {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}}, {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},
    {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}}, {'2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}},
    {'3', {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}}, {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}},
    {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}}, {'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}},
    {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}}, {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},
    {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}}, {'%', {0x18,0x19,0x02,0x04,0x08,0x13,0x03}},
    {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}}, {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}}, {'/', {0x01,0x01,0x02,0x04,0x08,0x10,0x10}},
    {'+', {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}}, {'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
    {'(', {0x02,0x04,0x08,0x08,0x08,0x04,0x02}}, {')', {0x08,0x04,0x02,0x02,0x02,0x04,0x08}},
    {',', {0x00,0x00,0x00,0x00,0x0C,0x04,0x08}},
    {'!', {0x04,0x04,0x04,0x04,0x04,0x00,0x04}}, {'?', {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}},
    {'\'', {0x04,0x04,0x08,0x00,0x00,0x00,0x00}},
};

/* Glyphs are upper case; the shared menu labels are not. */
static char menu_upper(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }

static void menu_rect(float x, float y, float w, float h, int r, int g, int b, int a) {
    glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)b, (GLubyte)a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

static void menu_draw_scrollbar(const MenuArt *art, const PauseMenu *m) {
    MenuScrollbar bar;
    if (!menu_option_scrollbar(art, m, &bar)) return;
    const float alpha = art ? menu_ramp(m, MENU_OPEN_OPTIONS) : 1.0f;
    const float offset = art ? 16.0f * (1.0f - alpha) : 0.0f;
    menu_rect(bar.x, bar.y + offset, MENU_SCROLLBAR_WIDTH, bar.height, 17, 47, 66, (int)(210 * alpha));
    menu_rect(bar.x, bar.thumb_y + offset, MENU_SCROLLBAR_WIDTH, bar.thumb_height, 100, 230, 255, (int)(255 * alpha));
}

/* A w px wide line between two view points. */
static void menu_segment(const float a[2], const float b[2], float w, int r, int g, int bl, int al) {
    const float dx = b[0] - a[0], dy = b[1] - a[1], len = sqrtf(dx * dx + dy * dy);
    if (len < 0.5f) return;
    const float nx = -dy / len * w * 0.5f, ny = dx / len * w * 0.5f;
    glColor4ub((GLubyte)r, (GLubyte)g, (GLubyte)bl, (GLubyte)al);
    glBegin(GL_QUADS);
    glVertex2f(a[0] + nx, a[1] + ny); glVertex2f(b[0] + nx, b[1] + ny);
    glVertex2f(b[0] - nx, b[1] - ny); glVertex2f(a[0] - nx, a[1] - ny);
    glEnd();
}

static int menu_text_alpha = 255;
static int (*menu_text_hook)(const char *, float, float, float, int, int, int, float);

/* y is the text baseline, as with vita2d_pgf_draw_text. */
static void menu_text_fit(const char *s, float x, float y, float px, int r, int g, int b, float max_width) {
    if (menu_text_hook && menu_text_hook(s, x, y, px, r, g, b, max_width)) return;
    y -= 7 * px;
    for (; *s; s++, x += 6 * px) {
        for (size_t i = 0; i < sizeof(menu_glyphs) / sizeof(menu_glyphs[0]); i++) {
            if (menu_glyphs[i].c != menu_upper(*s)) continue;
            for (int row = 0; row < 7; row++)
                for (int col = 0; col < 5; col++)
                    if (menu_glyphs[i].rows[row] & (0x10 >> col))
                        menu_rect(x + col * px, y + row * px, px, px, r, g, b, menu_text_alpha);
            break;
        }
    }
}

static void menu_text(const char *s, float x, float y, float px, int r, int g, int b) {
    menu_text_fit(s, x, y, px, r, g, b, VIEW_W - x - 16);
}

static void menu_begin_overlay(void) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, VIEW_W, VIEW_H, 0, -1, 1);
    for (int unit = 1; unit >= 0; unit--) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glDisable(GL_TEXTURE_2D);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

static void menu_end_overlay(void) {
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glColor4f(1, 1, 1, 1);
}

/* Same action-grid geometry/controller as the production renderer. The device
   switch changes the displayed column; capture accepts either physical device. */
static void menu_draw_controls(float alpha, const InputBindings *bindings, const ControlMenu *c, int device) {
    menu_text_alpha = (int)(alpha * 255.0f);
    const char *msg = c->capture.active ? (c->capture.armed ? "Press a key or gameplay button. Start/Esc cancels."
        : "Release all buttons, keys and touch...") : c->message ? c->message :
        "Select an action, then press a key/button. Back: tabs. Sticks: move/look.";
    menu_text_fit(msg, 130, 142, 1.35f, 210, 230, 255, 700);
    for (int i = 0; i < IB_ACTIONS; i++) {
        const float x = 130 + (i / 8) * 360, y = 174 + (i % 8) * 32;
        const int selected = c->focus && c->selected == i;
        if (selected) menu_rect(x - 4, y - 21, 350, 29, 18, 53, 75, menu_text_alpha);
        const char *binding = device == IB_KEYBOARD ?
            (bindings->key[i] ? SDL_GetScancodeName((SDL_Scancode)bindings->key[i]) : "--") :
            input_pad_name(bindings->pad[i], 0);
        if (!*binding) binding = "Unknown key";
        const float size = strlen(binding) > 20 ? 180.0f / (6 * strlen(binding)) : 1.5f;
        menu_text_fit(input_action_name(i), x, y, 1.5f, 255, selected ? 210 : 255, selected ? 80 : 255, 136);
        menu_text_fit(binding, x + 155, y, size, 100, 230, 255, 180);
    }
    if (c->capture.pending) {
        menu_text_fit("Swap assignments", 130, 436, 1.8f, 255, !c->conflict_choice ? 210 : 255, !c->conflict_choice ? 80 : 255, 340);
        menu_text_fit("Cancel", 490, 436, 1.8f, 255, c->conflict_choice ? 210 : 255, c->conflict_choice ? 80 : 255, 200);
    } else {
        menu_text_fit("Restore defaults", 130, 436, 1.8f, 255,
                  c->focus && c->selected == IB_ACTIONS ? 210 : 255,
              c->focus && c->selected == IB_ACTIONS ? 80 : 255, 340);
        menu_text_fit(device == IB_KEYBOARD ? "Keyboard (Tab)" : "Gamepad (Tab)", 490, 436, 1.5f, 100, 230, 255, 200);
    }
    if (c->capture.active) menu_text_fit("Cancel capture", 710, 436, 1.5f, 255, 210, 80, 200);
    menu_text_alpha = 255;
}


/* Without menu.bin: the same menu as plain text. */
static void menu_draw_fallback(const PauseMenu *m, const GraphicsSettings *g,
                               const InputBindings *bindings, const ControlMenu *controls, int device) {
    char line[64];
    menu_rect(0, 0, VIEW_W, VIEW_H, 0, 8, 20, 200);
    if (m->page == PAUSE_PAGE_OPTIONS || m->page == PAUSE_PAGE_TIP) {
        const int rows = pause_option_rows(m), selected = m->tab_focus ? -1 : m->item;
        snprintf(line, sizeof(line), "< %s >", pause_tab_label(m->tab));
        menu_text(line, 380, 80, 3.5f, m->tab_focus ? 100 : 255, m->tab_focus ? 230 : 255, 255);
        if (m->tab == OPT_CONTROLS) menu_draw_controls(1.0f, bindings, controls, device);
        const PauseOptionWindow window = pause_option_window(m);
        for (int i = 0; i < window.count && i < 12; i++) {
            const int r = window.first + i;
            menu_option_text(line, sizeof(line), m, g, r);
            menu_text(line, 300, 140 + i * 26, 2.5f, r == selected ? 100 : 255, r == selected ? 230 : 255, 255);
        }
        menu_draw_scrollbar(NULL, m);
        for (int b = 0; b < pause_option_buttons(m); b++)
            menu_text(pause_button_label(m, b), 300 + b * 220, 480, 2.5f, selected == rows + b ? 100 : 255,
                      selected == rows + b ? 230 : 255, 255);
        return;
    }
    if (m->page == PAUSE_PAGE_CONFIRM) {
        menu_text("Leave the stage?", 380, 240, 3, 255, 255, 255);
        menu_text("Yes", 400, 300, 3, m->item == 0 ? 100 : 255, m->item == 0 ? 230 : 255, 255);
        menu_text("No", 520, 300, 3, m->item == 1 ? 100 : 255, m->item == 1 ? 230 : 255, 255);
        return;
    }
    if (m->page == PAUSE_PAGE_FILES || m->page == PAUSE_PAGE_FILE_CONFIRM) {
        const int selected = m->page == PAUSE_PAGE_FILES ? m->item : m->file;
        for (int row = 0; row <= pause_file_count(m); row++) {
            const int k = row == pause_file_count(m) ? PAUSE_SLOTS : row;
            const PauseSlot *f = &m->slot[k < PAUSE_SLOTS ? k : 0];
            if (k == PAUSE_SLOTS) snprintf(line, sizeof(line), "Back");
            else if (k == PAUSE_AUTOSAVE_SLOT) snprintf(line, sizeof(line), "Autosave  %s", f->used ? "Load" : "NO DATA");
            else if (!f->used) snprintf(line, sizeof(line), "%d  NO DATA", k + 1);
            else snprintf(line, sizeof(line), "%d  %02u:%02u:%02u  %u", k + 1, f->seconds / 3600, f->seconds / 60 % 60,
                          f->seconds % 60, f->score);
            menu_text(line, 300, 160 + row * 50, 3, k == selected ? 100 : 255, k == selected ? 230 : 255, 255);
        }
        if (m->page == PAUSE_PAGE_FILE_CONFIRM) {
            const int writable = pause_file_can_save(m, m->file);
            menu_text(writable && !m->save_only ? "Load" : "Yes", 400, 420, 3, m->item == 0 ? 100 : 255, m->item == 0 ? 230 : 255, 255);
            menu_text(writable && !m->save_only ? "Overwrite" : "No", 520, 420, 3, m->item == 1 ? 100 : 255,
                      m->item == 1 ? 230 : 255, 255);
        }
        return;
    }
    for (int r = 0; r < pause_main_visible(m); r++)
        menu_text(pause_main_label(m, r), 360, 200 + r * 40, 3, r == m->item ? 100 : 255, r == m->item ? 230 : 255, 255);
}

/* Graphics menu "Performance overlay": frame rate and draw statistics, top left. */
static void menu_draw_overlay(float frame_ms, unsigned batches, unsigned draws, unsigned triangles) {
    char line[96];
    snprintf(line, sizeof(line), "%.1f FPS  %.1f MS  BATCHES %u  DRAWS %u  TRIS %u", 1000.0f / frame_ms, frame_ms,
             batches, draws, triangles);
    menu_rect(0, 0, VIEW_W, 30, 0, 0, 0, 150);
    menu_text(line, 10, 22, 2, 255, 255, 255);
}

/* src/perf_overlay.h's bar (after menu_begin_overlay). */
static void draw_perf_overlay_desktop(const PerfOverlay *overlay, int mode) {
    static PerfOverlayQuad quads[PERF_OVERLAY_MAX_QUADS];
    const int count = perf_overlay_quads(overlay, mode, quads, PERF_OVERLAY_MAX_QUADS);
    glBegin(GL_QUADS);
    for (int index = 0; index < count; index++) {
        const PerfOverlayQuad *q = &quads[index];
        glColor4ub((GLubyte)q->color, (GLubyte)(q->color >> 8), (GLubyte)(q->color >> 16), (GLubyte)(q->color >> 24));
        glVertex2f(q->x + q->slant, q->y); glVertex2f(q->x + q->w + q->slant, q->y);
        glVertex2f(q->x + q->w, q->y + q->h); glVertex2f(q->x, q->y + q->h);
    }
    glEnd();
}
#endif
