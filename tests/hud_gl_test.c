#define main game_main
#include "../src/main.c"
#undef main
#include <assert.h>
#include "../src/port/port_internal.h"

#define CAPTURE_W 420
#define CAPTURE_H 120
static uint8_t frames[2][CAPTURE_W * CAPTURE_H * 3];

static uint8_t touch_frames[2][VIEW_W * VIEW_H * 3];
static void pyro_charge_gauge(Scene *scene) {
    StartEffect assets;
    TextureSet textures = {0}, silhouettes = {0};
    assert(!load_movie(&assets, &textures, &silhouettes, "app0:data/pyrocharge.bin"));
    const Camera camera = {.pos={-480, 0, 0}};
    const View view = {.right={0, 1, 0}, .up={0, 0, 1}, .forward={1, 0, 0}, .sx=1, .sy=480.0f/272};
    static const float starts[] = {.01f, 2, 4, 8, 10};
    static const float durations[] = {1.99f, 2, 4, 1, 0};
    uint32_t hashes[5][3] = {{0}};
    vita2d_start_drawing();
    vita2d_clear_screen();
    for (int level = 1; level <= 5; level++) {
        for (int phase = 0; phase < 3; phase++) {
            Player player = {.character=PLAYER_BECK, .weapon=PLAYER_WEAPON_PYRO,
                .y=-320+(level-1)*160, .z=132-phase*90,
                .attack={.state=ATTACK_CHARGE, .level=level,
                         .charge=starts[level-1]+durations[level-1]*(.2f+.35f*phase)}};
            MessageQuad quads[PYRO_HUD_QUADS];
            const int count = pyro_hud_quads(&assets, &player, &view, &camera, quads, PYRO_HUD_QUADS);
            assert(count > 0);
            draw_quads_vita(scene, vita2d_get_context(), quads, count, &textures, &silhouettes);
        }
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, VIEW_W, VIEW_H, GL_RGB, GL_UNSIGNED_BYTE, touch_frames[0]);
    assert(glGetError() == GL_NO_ERROR);
    for (int level = 0; level < 5; level++)
        for (int phase = 0; phase < 3; phase++) {
            uint32_t hash = 2166136261u;
            unsigned visible = 0;
            for (int y = 172+phase*90; y < 188+phase*90; y++)
                for (int x = 96+level*160; x < 224+level*160; x++)
                    for (int c = 0; c < 3; c++) {
                        const uint8_t value = touch_frames[0][((VIEW_H-1-y)*VIEW_W+x)*3+c];
                        visible += value > 0;
                        hash = (hash ^ value) * 16777619u;
                    }
            assert(visible > 100);
            hashes[level][phase] = hash;
        }
    for (int level = 0; level < 3; level++)
        assert(hashes[level][0] != hashes[level][1] && hashes[level][1] != hashes[level][2]);
    assert(hashes[3][2] != hashes[4][2]);
    const char *screenshot = getenv("MN9_PYRO_SCREENSHOT");
    if (screenshot) port_request_screenshot(screenshot);
    vita2d_end_drawing();
    port_present();
    texture_set_free(&textures);
    texture_set_free(&silhouettes);
    start_effect_free(&assets);
}
static const uint8_t *touch_pixel(int frame, int x, int y) {
    return touch_frames[frame] + ((VIEW_H-1-y)*VIEW_W+x)*3;
}
static void touch_overlay(void) {
    vita2d_pgf *font = vita2d_load_default_pgf();
    assert(font);
    for (int frame = 0; frame < 2; frame++) {
        TouchPad pad = {.active=1,.menu=1,.pending=frame ? 1u<<IB_PAD_UP : 0};
        vita2d_start_drawing();
        vita2d_clear_screen();
        controls_touch_draw(font,&pad);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(0,0,VIEW_W,VIEW_H,GL_RGB,GL_UNSIGNED_BYTE,touch_frames[frame]);
        assert(glGetError() == GL_NO_ERROR);
        vita2d_end_drawing();
        port_present();
    }
    assert(touch_pixel(0,135,410)[2] > 0); /* joined cross, including the neutral center */
    assert(!touch_pixel(0,65,340)[2]); /* no rectangular panel behind the cross */
    for (int x = 400; x <= 510; x += 110) {
        assert(touch_pixel(0,x,0)[2] > 0); /* flush to the screen edge */
        assert(!memcmp(touch_pixel(0,x,0),touch_pixel(0,x,3),3)); /* no top outline */
        assert(touch_pixel(0,x,29)[2] > touch_pixel(0,x,3)[2]); /* bottom outline */
        assert(!touch_pixel(0,x-15,29)[2]); /* rounded bottom-left corner */
    }
    unsigned changed = 0;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            if (!memcmp(touch_pixel(0,x,y),touch_pixel(1,x,y),3)) continue;
            assert(x >= 107 && x <= 163 && y >= 330 && y <= 386);
            changed++;
        }
    assert(changed > 100);
}
static void android_control_diagrams(Scene *scene) {
    ControlsArt art = {.pad=hud_texture("controller-outline-menu")};
    assert(art.pad);
    vita2d_pgf *font = vita2d_load_default_pgf();
    assert(font);
    input_bindings_defaults(&g_bindings);
    for (int physical = 0; physical < 2; physical++) {
        vita2d_start_drawing();
        vita2d_clear_screen();
        draw_android_controls(NULL,NULL,font,&art,1,physical);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(0,0,VIEW_W,VIEW_H,GL_RGB,GL_UNSIGNED_BYTE,touch_frames[physical]);
        if (!physical) {
            for (int y = 150; y < 350; y++)
                for (int x = 260; x < 570; x++)
                    assert(!touch_pixel(0,x,y)[2]); /* no duplicate touch diagram */
            for (int x = 220; x < 284; x++)
                assert(touch_pixel(0,x,409)[2] || touch_pixel(0,x,410)[2]);
            for (int x = 770; x < 793; x++)
                assert(touch_pixel(0,x,479)[2] || touch_pixel(0,x,480)[2]); /* A's left edge */
            g_bindings.android_swap = 1;
            vita2d_clear_screen();
            draw_android_controls(NULL,NULL,font,&art,1,0);
            glReadPixels(0,0,VIEW_W,VIEW_H,GL_RGB,GL_UNSIGNED_BYTE,touch_frames[1]);
            assert(!memcmp(touch_frames[0],touch_frames[1],sizeof(touch_frames[0])));
            g_bindings.android_swap = 0;
            const TouchPad pad = {.active=1,.menu=1};
            controls_touch_draw(font,&pad);
            glReadPixels(0,0,VIEW_W,VIEW_H,GL_RGB,GL_UNSIGNED_BYTE,touch_frames[1]);
            static const int labels[][4] = {
                {20,30,190,49},{770,30,950,49},{270,1,375,26},{585,1,740,26},
                {298,394,500,425},{540,250,666,442}
            };
            for (unsigned i = 0; i < sizeof(labels)/sizeof(*labels); i++) {
                unsigned visible = 0;
                for (int y = labels[i][1]; y < labels[i][3]; y++)
                    for (int x = labels[i][0]; x < labels[i][2]; x++) {
                        assert(!memcmp(touch_pixel(0,x,y),touch_pixel(1,x,y),3));
                        visible += touch_pixel(0,x,y)[2] > 0;
                    }
                assert(visible > 20);
            }
        }
        assert(glGetError() == GL_NO_ERROR);
        vita2d_end_drawing();
        port_present();
        unsigned visible = 0;
        for (int y = 160; y < 410; y++)
            for (int x = 260; x < 700; x++) visible += touch_pixel(physical,x,y)[2] > 0;
        assert(visible > (physical ? 1000 : 100));
    }
    unsigned changed = 0;
    for (int y = 160; y < 410; y++)
        for (int x = 260; x < 700; x++) changed += memcmp(touch_pixel(0,x,y),touch_pixel(1,x,y),3) != 0;
    assert(changed > 1000);
    assert(!load_menu(scene,"app0:data/menu.bin"));
    scene->has_menu = 1;
    for (int physical = 0; physical < 2; physical++) {
        const PauseMenu menu = {.page=PAUSE_PAGE_OPTIONS,.tab=OPT_CONTROLS,.tab_focus=1,.time=1};
        const GraphicsSettings graphics = {0};
        static MessageQuad quads[MENU_MAX_QUADS];
        SceGxmContext *ctx = vita2d_get_context();
        vita2d_start_drawing();
        vita2d_clear_screen();
        set_depth(ctx,SCE_GXM_DEPTH_FUNC_ALWAYS,0);
        sceGxmSetCullMode(ctx,SCE_GXM_CULL_NONE);
        draw_quads_vita(scene,ctx,quads,menu_art_quads(&scene->menu,&menu,&graphics,
            controls_tip_tokens(),NULL,quads,MENU_MAX_QUADS),&scene->menu_tex,&scene->menu_silhouettes);
        draw_android_controls(scene,ctx,font,&art,1,physical);
        if (!physical) {
            const TouchPad pad = {.active=1,.menu=1};
            controls_touch_draw(font,&pad);
            const char *screenshot = getenv("MN9_CONTROLS_SCREENSHOT");
            if (screenshot) port_request_screenshot(screenshot);
        }
        assert(glGetError() == GL_NO_ERROR);
        vita2d_end_drawing();
        port_present();
    }
    vita2d_free_texture(art.pad);
}
static void capture_hud(GameHud *hud, int health, float time, uint8_t *pixels) {
    hud->health_fx.time = time;
    vita2d_start_drawing();
    vita2d_clear_screen();
    hud_draw(hud, NULL, health, 0, 0, 0);
    Scene *scene = hud->energy_user;
    if (hud->native_face) {
        FormTray tray = {.frame = TRAY_NEUTRAL_END};
        const Player player = {.health = health, .character = hud->character};
        MessageQuad quads[FORM_TRAY_MAX_QUADS];
        const int count = form_tray_quads(&tray, &scene->tray, &player, 0, 0, quads, FORM_TRAY_MAX_QUADS);
        assert(count > 0);
        for (int i = 0; i < count; i++)
            for (int corner = 0; corner < 4; corner++)
                assert(quads[i].corners[corner][0] >= 0 && quads[i].corners[corner][0] < VIEW_W);
        const uint32_t *range = scene->tray.frames[TRAY_NEUTRAL_END * 10 + 8];
        assert(count == (int)range[1]);
        for (int i = 0; i < count; i++)
            for (int corner = 0; corner < 4; corner++) {
                const float *original = scene->tray.quads[range[0] + i].corners[corner];
                assert(quads[i].corners[corner][0] == original[0] - 64);
                assert(quads[i].corners[corner][1] == original[1]);
            }
        draw_quads_vita(scene, vita2d_get_context(), quads, count, &scene->tray_tex, &scene->tray_sil);
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, VIEW_H - CAPTURE_H, CAPTURE_W, CAPTURE_H, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    assert(glGetError() == GL_NO_ERROR);
    vita2d_end_drawing();
    port_present();
}

int main(void) {
    assert(!setenv("MN9_BACKGROUND", "1", 1));
    assert(vita2d_init_advanced_with_msaa(VITA2D_POOL, SCE_GXM_MULTISAMPLE_NONE) >= 0);
    touch_overlay();
    static Scene scene;
    assert(!create_programs(&scene) && !scene_misc_init(&scene));
    pyro_charge_gauge(&scene);
    android_control_diagrams(&scene);
    assert(scene.fp_hud_aurora && scene.hud_aurora_uniform);
    GameHud hud = hud_load();
    hud.draw_energy = draw_hud_aurora;
    hud.energy_user = &scene;
    uint32_t portrait_hashes[3] = {0};
    for (int character = PLAYER_BECK; character <= PLAYER_RAY; character++) {
        hud.character = character;
        const char *tray_path = character == PLAYER_RAY ? "app0:data/" RAY_TRAY : "app0:data/formtray.bin";
        hud.native_face = character != PLAYER_CALL && file_exists(tray_path);
        if (hud.native_face) {
            assert(!load_form_tray(&scene, tray_path));
            scene.tray.character = character;
        }
        const int values[] = {0, 1, 5, 20, 30, 40, 50, 60};
        for (unsigned state = 0; state < sizeof(values) / sizeof(values[0]); state++) {
            const int health = values[state];
            Player player = {.health = health, .character = character};
            health_bar_reset(&hud.health_fx);
            health_bar_update(&hud.health_fx, &player, 0);
            capture_hud(&hud, health, 2, frames[0]);
            capture_hud(&hud, health, 2.4f, frames[1]);
            unsigned moving = 0;
            for (int y = 0; y < CAPTURE_H; y++)
                for (int x = 0; x < CAPTURE_W; x++) {
                    const unsigned at = ((CAPTURE_H - 1 - y) * CAPTURE_W + x) * 3;
                    if (!memcmp(frames[0] + at, frames[1] + at, 3)) continue;
                    int inside = 0;
                    for (int segment = 0; segment < 3; segment++) {
                        const float start = health_bar_segment_start(segment);
                        const float filled = fminf(health_bar_segment_end(segment) - start,
                                                   fmaxf(0, health_bar_end(health) - start));
                        const float left = 112 + start - (segment ? 0 : HEALTH_BAR_OVERLAP);
                        inside |= filled > 0 && x + 1 > left && x < 112 + start + filled && y >= 49 && y < 71;
                    }
                    if (!inside) fprintf(stderr, "HUD animation spill: character %d HP %d at %d,%d\n",
                                         character, health, x, y);
                    assert(inside);
                    moving++;
                }
            assert(health ? moving > 0 : moving == 0);
            if (health == 20) {
                uint32_t hash = 2166136261u;
                for (int y = 32; y < 84; y++)
                    for (int x = 36; x < 76; x++)
                        for (int channel = 0; channel < 3; channel++)
                            hash = (hash ^ frames[0][((CAPTURE_H - 1 - y) * CAPTURE_W + x) * 3 + channel]) * 16777619u;
                portrait_hashes[character] = hash;
            }
        }
        texture_set_free(&scene.tray_tex);
        texture_set_free(&scene.tray_sil);
        form_tray_assets_free(&scene.tray);
    }
    assert(portrait_hashes[0] != portrait_hashes[1] && portrait_hashes[0] != portrait_hashes[2] &&
           portrait_hashes[1] != portrait_hashes[2]);
    hud_free(&hud);
    puts("Aurora GPU: Beck, Call and Ray portraits; animated tiers; empty tracks, gaps and portrait masking passed");
    return 0;
}
