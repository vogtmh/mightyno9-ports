#define main game_main
#include "../src/main.c"
#undef main
#include <assert.h>
#include <unistd.h>
#include "../src/port/port_internal.h"

static void bloom_settings(void) {
    char directory[] = "/tmp/mn9-bloom-settings-XXXXXX";
    assert(mkdtemp(directory));
    assert(!setenv("MN9_USER_DIR", directory, 1));
    Settings settings = settings_load();
    assert(settings.bloom == BLOOM_FULL);
    FILE *legacy = fopen(SETTINGS_PATH, "w");
    assert(legacy);
    assert(fputs("flame=50\n", legacy) >= 0);
    assert(!fclose(legacy));
    assert(settings_load().bloom == BLOOM_FULL);
    for (int value = BLOOM_OFF; value < BLOOM_MODES; value++) {
        settings.bloom = value;
        settings_save(&settings);
        assert(settings_load().bloom == value);
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/settings.txt", directory);
    assert(!remove(path));
    assert(!rmdir(directory));
}

static void bloom_pixel(int x, int y, uint8_t pixel[3]) {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glReadPixels(viewport[0] + x * viewport[2] / VIEW_W,
                 viewport[1] + (VIEW_H - 1 - y) * viewport[3] / VIEW_H,
                 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);
}

static void factory_laser_bloom(Scene *scene, SceGxmContext *ctx) {
    const Factory factory = {.net_count = 1, .nets = {{.switch_index = -1, .count = 1,
                                                      .parts = {{-400, 0, 400, 0}}}}};
    const Camera cam = {.pos = {-1800, 0, 0}};
    View view;
    camera_view(&cam, &view);
    enum { CAPACITY = 1024 };
    GpuBlock geometry;
    assert(!gpu_alloc(&geometry, CAPACITY * (sizeof(FxVertex) + sizeof(uint16_t)), "Factory laser test"));
    FxVertex *vertices = geometry.base;
    scene->fx_indices = (uint16_t *)(vertices + CAPACITY);
    for (unsigned i = 0; i < CAPACITY; i++) scene->fx_indices[i] = (uint16_t)i;
    FxDraw draw;
    assert(factory_laser_fx(&factory, 0.0f, &view, &cam, 0.0f, vertices, CAPACITY, &draw) > 0);
    sceGxmShimDirty(geometry.base, CAPACITY * (sizeof(FxVertex) + sizeof(uint16_t)));
    g_grade.force = 1;
    bloom_stage(STAGE_ROBOT_FACTORY, g_bloom.strength);
    uint8_t off[14][3];
    int halo = 0;
    for (int enabled = 0; enabled <= 1; enabled++) {
        g_bloom.enabled = enabled;
        assert(grade_prepare(scene, 1, (float[3]){0, 0, 0}, enabled, 0));
        vita2d_start_drawing();
        sceGxmEndScene(ctx, NULL, NULL);
        assert(!sceGxmBeginScene(ctx, 0, g_grade.target.feed.rt, NULL, NULL, NULL,
                                &g_grade.target.feed.sfc, &g_grade.target.feed.sfd));
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
        vita2d_set_clear_color(RGBA8(32, 32, 32, 0));
        vita2d_clear_screen();
        FrameStats stats = {0};
        draw_particles(scene, ctx, vertices, &draw, 1, view.matrix, &stats, -1);
        grade_composite(scene, ctx, enabled, &g_grade.target);
        sceGxmEndScene(ctx, NULL, NULL);
        port_present();
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        for (int i = 0; i < 14; i++) {
            uint8_t pixel[3];
            bloom_pixel(VIEW_W / 2, VIEW_H / 2 + 13 + i, pixel);
            if (!enabled) memcpy(off[i], pixel, sizeof(pixel));
            else if (off[i][2] == 32 && pixel[2] >= 38) halo = 1;
        }
    }
    assert(halo && glGetError() == GL_NO_ERROR);
    g_grade.force = g_bloom.enabled = 0;
    scene->fx_indices = NULL;
    gpu_free(&geometry);
}

static void colosseum_overlay(Scene *scene, SceGxmContext *ctx) {
    assert(scene->fp_colo_grade);
    for (int bloom = 0; bloom <= 1; bloom++) {
        g_bloom.enabled = bloom;
        bloom_stage(STAGE_COLOSSEUM, g_bloom.strength);
        assert(grade_prepare(scene, STAGE_COLOSSEUM, (float[3]){0, 0, 0}, bloom, 0));
        vita2d_start_drawing();
        sceGxmEndScene(ctx, NULL, NULL);
        assert(!sceGxmBeginScene(ctx, 0, g_grade.target.feed.rt, NULL, NULL, NULL,
                                &g_grade.target.feed.sfc, &g_grade.target.feed.sfd));
        glDisable(GL_SCISSOR_TEST);
        glDepthMask(GL_TRUE);
        glClearColor(96 / 255.0f, 96 / 255.0f, 96 / 255.0f, 0);
        glClearDepth(0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, viewport[2], viewport[3] / 2);
        glClearDepth(VIEW_NEAR / 2000.0);
        glClear(GL_DEPTH_BUFFER_BIT);
        glScissor(0, 0, viewport[2] / 2, viewport[3] / 2);
        glClearDepth(VIEW_NEAR / 1000.0);
        glClear(GL_DEPTH_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        glClearDepth(0);
        grade_composite(scene, ctx, bloom, &g_grade.target);
        assert(g_grade.colo_depth.fbo && !g_grade.colo_depth.color.handle);
        vita2d_draw_rectangle(20, 20, 32, 32, RGBA8(255, 0, 255, 255));
        sceGxmEndScene(ctx, NULL, NULL);
        port_present();
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        uint8_t near[3], threshold[3], far[3], hud[3];
        bloom_pixel(VIEW_W / 4, VIEW_H / 4, near);
        bloom_pixel(3 * VIEW_W / 4, VIEW_H / 4, threshold);
        bloom_pixel(VIEW_W / 2, 3 * VIEW_H / 4, far);
        bloom_pixel(36, 36, hud);
        for (unsigned channel = 0; channel < 3; channel++)
            assert(abs(near[channel] - threshold[channel]) <= 1);
        assert(threshold[0] + 20 < far[0] && threshold[2] + 15 < far[2]);
        assert(hud[0] == 255 && hud[1] == 0 && hud[2] == 255);
        assert(glGetError() == GL_NO_ERROR);
    }
    g_bloom.enabled = 0;
}

int main(int argc, char **argv) {
    bloom_settings();
    const SceGxmMultisampleMode msaa = argc > 1 ? (SceGxmMultisampleMode)atoi(argv[1]) : SCE_GXM_MULTISAMPLE_NONE;
    assert(vita2d_init_advanced_with_msaa(VITA2D_POOL, msaa) >= 0);
    static Scene scene;
    scene.msaa = msaa;
    assert(!create_programs(&scene, NULL));
    assert(!scene_misc_init(&scene));
    assert(scene.fp_grade);
    assert(scene.fp_bloom_extract && scene.fp_bloom_blur && scene.fp_bloom_combine);
    static const uint8_t colors[4][3] = {{43, 90, 150}, {210, 150, 30}, {80, 160, 100}, {230, 220, 240}};
    static const unsigned stages[4] = {0, 5, 9, STAGE_PRISON};
    SceGxmContext *ctx = vita2d_get_context();
    colosseum_overlay(&scene, ctx);
    for (unsigned frame = 0; frame < 8; frame++) {
        assert(grade_prepare(&scene, stages[frame / 2], (float[3]){0, 0, 0}, frame & 1, 0));
        vita2d_start_drawing();
        if (frame & 1) vita2d_pool_malloc(VITA2D_POOL / 2);
        sceGxmEndScene(ctx, NULL, NULL);
        assert(!sceGxmBeginScene(ctx, 0, g_grade.target.feed.rt, NULL, NULL, NULL,
                                &g_grade.target.feed.sfc, &g_grade.target.feed.sfd));
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
        for (unsigned quadrant = 0; quadrant < 4; quadrant++) {
            const uint8_t *color = colors[quadrant];
            vita2d_draw_rectangle((quadrant & 1) * VIEW_W / 2, (quadrant >> 1) * VIEW_H / 2,
                                  VIEW_W / 2, VIEW_H / 2, RGBA8(color[0], color[1], color[2], 255));
        }
        grade_composite(&scene, ctx, frame & 1, &g_grade.target);
        vita2d_draw_rectangle(0, 0, VIEW_W / 8, VIEW_H / 8, RGBA8(255, 0, 255, 255));
        sceGxmEndScene(ctx, NULL, NULL);
        port_present();
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        for (unsigned quadrant = 0; quadrant < 4; quadrant++) {
            uint8_t pixel[3];
            const int x = viewport[0] + viewport[2] * ((quadrant & 1) ? 3 : 1) / 4;
            const int y = viewport[1] + viewport[3] * ((quadrant >> 1) ? 1 : 3) / 4;
            glReadPixels(x, y, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);
            const float input[3] = {colors[quadrant][0] / 255.f, colors[quadrant][1] / 255.f, colors[quadrant][2] / 255.f};
            float expected[3];
            grade_sample((const uint8_t *)g_grade.tables.base + (frame & 1) * GRADE_BYTES, input, expected);
            for (unsigned channel = 0; channel < 3; channel++) {
                const int target = (int)(expected[channel] * 255 + 0.5f);
                if (abs(pixel[channel] - target) > 1)
                    fprintf(stderr, "frame %u quadrant %u channel %u: GPU %u expected %d\n",
                            frame, quadrant, channel, pixel[channel], target);
                assert(abs(pixel[channel] - target) <= 1);
            }
        }
        uint8_t hud[3];
        glReadPixels(viewport[0] + viewport[2] / 16, viewport[1] + viewport[3] * 15 / 16,
                      1, 1, GL_RGB, GL_UNSIGNED_BYTE, hud);
        assert(hud[0] == 255 && hud[1] == 0 && hud[2] == 255);
        assert(glGetError() == GL_NO_ERROR);
    }
    assert(!grade_prepare(&scene, 1, (float[3]){0, 0, 0}, 0, 0));
    g_bloom.enabled = 1;
    bloom_stage(STAGE_CITY, g_bloom.strength);
    for (unsigned frame = 0; frame < 4; frame++) {
        const unsigned stage = frame < 3 ? 1 : 9;
        assert(grade_prepare(&scene, stage, (float[3]){0, 0, 0}, frame & 1, 0));
        assert(g_bloom.active);
        vita2d_start_drawing();
        if (frame & 1) vita2d_pool_malloc(VITA2D_POOL / 2);
        sceGxmEndScene(ctx, NULL, NULL);
        assert(!sceGxmBeginScene(ctx, 0, g_grade.target.feed.rt, NULL, NULL, NULL,
                                &g_grade.target.feed.sfc, &g_grade.target.feed.sfd));
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
        vita2d_draw_rectangle(0, 0, VIEW_W, VIEW_H, RGBA8(32, 32, 32, 255));
        if (frame != 2)
            vita2d_draw_rectangle(frame == 1 ? 680 : 200, frame == 1 ? 360 : 120, 64, 64,
                                  RGBA8(255, 240, 200, 255));
        grade_composite(&scene, ctx, frame & 1, &g_grade.target);
        vita2d_draw_rectangle(20, 20, 32, 32, RGBA8(255, 0, 255, 255));
        sceGxmEndScene(ctx, NULL, NULL);
        port_present();
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        uint8_t halo[3], dark[3], hud[3];
        bloom_pixel(frame == 1 ? 676 : 196, frame == 1 ? 392 : 152, halo);
        bloom_pixel(480, 272, dark);
        bloom_pixel(36, 36, hud);
        float expected[3];
        grade_sample((const uint8_t *)g_grade.tables.base + (frame & 1) * GRADE_BYTES,
                     (float[3]){32 / 255.f, 32 / 255.f, 32 / 255.f}, expected);
        for (unsigned channel = 0; channel < 3; channel++)
            assert(abs(dark[channel] - (int)(expected[channel] * 255 + 0.5f)) <= 1);
        if (frame == 2) assert(halo[0] == 32 && halo[1] == 32 && halo[2] == 32);
        else assert(halo[0] > dark[0] + 5);
        assert(hud[0] == 255 && hud[1] == 0 && hud[2] == 255);
        assert(glGetError() == GL_NO_ERROR);
    }
    assert(grade_prepare(&scene, 1, (float[3]){0, 0, 0}, 0, 0));
    vita2d_start_drawing();
    sceGxmEndScene(ctx, NULL, NULL);
    assert(!sceGxmBeginScene(ctx, 0, g_grade.target.feed.rt, NULL, NULL, NULL,
                            &g_grade.target.feed.sfc, &g_grade.target.feed.sfd));
    set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
    vita2d_draw_rectangle(0, 0, VIEW_W, VIEW_H, RGBA8(32, 32, 32, 255));
    vita2d_draw_rectangle(200, 120, 256, 3, RGBA8(255, 176, 64, 255));
    vita2d_draw_rectangle(200, 280, 180, 40, RGBA8(255, 128, 176, 255));
    vita2d_draw_rectangle(260, 280, 32, 40, RGBA8(32, 32, 32, 255));
    vita2d_draw_rectangle(600, 120, 160, 80, RGBA8(235, 4, 8, 255));  /* Capitol's lit red carpet */
    grade_composite(&scene, ctx, 0, &g_grade.target);
    sceGxmEndScene(ctx, NULL, NULL);
    port_present();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    uint8_t strip_halo[3];
    bloom_pixel(320, 116, strip_halo);
    printf("Thin amber strip halo: %u %u %u\n", strip_halo[0], strip_halo[1], strip_halo[2]);
    assert(strip_halo[0] > 65 && strip_halo[1] > 45);
    assert(strip_halo[0] > strip_halo[1] && strip_halo[1] >= strip_halo[2]);
    uint8_t neon_halo[3], lettering[3], background[3], carpet_edge[3];
    bloom_pixel(196, 300, neon_halo);
    bloom_pixel(276, 300, lettering);
    bloom_pixel(480, 272, background);
    bloom_pixel(596, 160, carpet_edge);
    assert(neon_halo[0] > 65 && neon_halo[2] > 45);
    assert(neon_halo[0] > neon_halo[2] && neon_halo[2] > neon_halo[1]);
    for (unsigned channel = 0; channel < 3; channel++) {
        assert(lettering[channel] < 60);
        assert(background[channel] == 32);
        assert(carpet_edge[channel] == 32);
    }
    assert(glGetError() == GL_NO_ERROR);
    g_bloom.enabled = 0;
    assert(!grade_prepare(&scene, 1, (float[3]){0, 0, 0}, 0, 0));
    assert(!g_bloom.active);
    g_bloom.enabled = 1;
    SceGxmFragmentProgram *extract = scene.fp_bloom_extract, *extract4 = scene.fp_bloom_extract4;
    assert(extract4);
    scene.fp_bloom_extract = NULL;
    assert(grade_prepare(&scene, 1, (float[3]){0, 0, 0}, 0, 0) && g_bloom.active);
    scene.fp_bloom_extract4 = NULL;
    assert(!grade_prepare(&scene, 1, (float[3]){0, 0, 0}, 0, 0));
    assert(!g_bloom.active);
    assert(grade_prepare(&scene, 9, (float[3]){0, 0, 0}, 0, 0));
    scene.fp_bloom_extract = extract;
    scene.fp_bloom_extract4 = extract4;
    g_bloom.enabled = 0;
    factory_laser_bloom(&scene, ctx);
    puts("GPU colour grading: four source LUTs, orientation, frame parity and ungraded HUD passed");
    puts("GPU bloom: Factory laser halo, dark rejection, frame replacement, grading, HUD isolation and disable passed");
    return 0;
}