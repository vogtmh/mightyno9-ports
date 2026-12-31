#define main game_main
#include "../src/main.c"
#undef main
#include <assert.h>
#include <unistd.h>
#include "../src/port/port_internal.h"

static void pixel(int x, int y, const uint8_t expected[3], int width, int height) {
    uint8_t rgb[3];
    glReadPixels(x * width / VIEW_W, height - 1 - y * height / VIEW_H, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    if (memcmp(rgb, expected, sizeof(rgb)))
        fprintf(stderr, "pixel %d,%d: %u,%u,%u; expected %u,%u,%u\n", x, y,
                rgb[0], rgb[1], rgb[2], expected[0], expected[1], expected[2]);
    assert(!memcmp(rgb, expected, sizeof(rgb)));
}

int main(int argc, char **argv) {
    const int high = argc > 1 && !strcmp(argv[1], "hq");
    const int invalid = argc > 1 && !strcmp(argv[1], "invalid");
    const int msaa = argc > 2 ? atoi(argv[2]) : 0;
    char directory[] = "/tmp/mn9-resolution-XXXXXX", path[256];
    assert(mkdtemp(directory));
    assert(!setenv("MN9_ASSET_DIR", directory, 1));
    assert(!setenv("MN9_USER_DIR", directory, 1));
    assert(!setenv("MN9_BACKGROUND", "1", 1));
    snprintf(path, sizeof(path), "%s/quality.bin", directory);
    if (high || invalid) {
        FILE *file = fopen(path, "wb");
        assert(file);
        assert(fwrite(high ? "MN9HQ001" : "MN9HQ002", 1, 8, file) == 8);
        assert(!fclose(file));
    }
    const int initialized = vita2d_init_advanced_with_msaa(VITA2D_POOL, msaa);
    if (high || invalid) assert(!remove(path));
    if (invalid) {
        assert(!rmdir(directory));
        assert(initialized < 0);
        return 0;
    }
    assert(initialized >= 0);
    assert(mn9_high_quality() == high);
    int width, height;
    port_render_size(&width, &height);
    assert(width == (high ? 1920 : 960) && height == (high ? 1080 : 544));
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    assert(viewport[2] == width && viewport[3] == height);

    static Scene scene;
    assert(!create_programs(&scene));
    uint8_t white[8 * 8 * 4];
    memset(white, 255, sizeof(white));
    const LevelTexture texture = {
        .format = TEX_RGBA8, .width = 8, .height = 8, .mips = 1, .size = sizeof(white), .data = white
    };
    TextureSet textures = {0}, silhouettes = {0};
    assert(!upload_textures(&textures, &texture, 1, NULL, "resolution test"));
    const MessageQuad quad = {
        .texture = 0, .corners = {{0, 0}, {960, 0}, {960, 544}, {0, 544}},
        .uv = {0, 0, 1, 1}, .mul = {1, 0, 0, 1}
    };
    SceGxmContext *ctx = vita2d_get_context();
    vita2d_start_drawing();
    vita2d_set_clear_color(RGBA8(0, 0, 0, 255));
    vita2d_clear_screen();
    set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
    sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
    sceGxmSetRegionClip(ctx, SCE_GXM_REGION_CLIP_OUTSIDE, 120, 80, 239, 159);
    draw_quads_vita(&scene, ctx, &quad, 1, &textures, &silhouettes);
    GLint scissor[4];
    glGetIntegerv(GL_SCISSOR_BOX, scissor);
    assert(scissor[0] == 120 * width / VIEW_W && scissor[2] == 120 * width / VIEW_W);
    sceGxmSetRegionClip(ctx, SCE_GXM_REGION_CLIP_NONE, 0, 0, 0, 0);
    vita2d_draw_rectangle(480, 272, 120, 80, RGBA8(0, 255, 0, 255));
    draw_title_quality_vita(&scene, ctx, NULL, 850, 160);
    draw_title_quality_vita(&scene, ctx, NULL, 750, 0);
    /* Resolve MSAA into a temporary single-sample target for exact readback. */
    GLint source;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &source);
    GLuint fbo, color;
    glGenRenderbuffers(1, &color);
    glBindRenderbuffer(GL_RENDERBUFFER, color);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
    glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
    assert(glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)source);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    pixel(180, 120, (uint8_t[]){255, 0, 0}, width, height);
    pixel(110, 120, (uint8_t[]){0, 0, 0}, width, height);
    pixel(180, 170, (uint8_t[]){0, 0, 0}, width, height);
    pixel(540, 310, (uint8_t[]){0, 255, 0}, width, height);
    pixel(820, 525, high ? (uint8_t[]){2, 14, 25} : (uint8_t[]){0, 0, 0}, width, height);
    pixel(720, 525, (uint8_t[]){0, 0, 0}, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)source);
    glDeleteFramebuffers(1, &fbo);
    glDeleteRenderbuffers(1, &color);
    glEnable(GL_SCISSOR_TEST);

    assert(!feed_target_init(&scene, VIEW_W, VIEW_H));
    assert(!sceGxmBeginScene(ctx, 0, scene.feed_rt, NULL, NULL, NULL, &scene.feed_sfc, &scene.feed_sfd));
    glGetIntegerv(GL_VIEWPORT, viewport);
    assert(viewport[2] == width && viewport[3] == height);
    GLint bound;
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &bound);
    port_scratch_unit();
    glBindTexture(GL_TEXTURE_2D, (GLuint)bound);
    GLint tex_width, tex_height;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tex_width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &tex_height);
    assert(tex_width == width && tex_height == height);
    vita2d_clear_screen();
    vita2d_draw_rectangle(480, 272, 120, 80, RGBA8(0, 0, 255, 255));
    pixel(540, VIEW_H - 1 - 310, (uint8_t[]){0, 0, 255}, width, height);
    sceGxmEndScene(ctx, NULL, NULL);
    glGetIntegerv(GL_VIEWPORT, viewport);
    assert(viewport[2] == width && viewport[3] == height);
    assert(glGetError() == GL_NO_ERROR);
    snprintf(path, sizeof(path), "%s/scene.bmp", directory);
    port_request_screenshot(path);
    port_present();
    FILE *capture = fopen(path, "rb");
    assert(capture);
    uint8_t header[54];
    assert(fread(header, 1, sizeof(header), capture) == sizeof(header));
    assert(header[0] == 'B' && header[1] == 'M');
    uint32_t saved_width, saved_height;
    memcpy(&saved_width, header + 18, sizeof(saved_width));
    memcpy(&saved_height, header + 22, sizeof(saved_height));
    assert(saved_width == (unsigned)width && saved_height == (unsigned)height);
    assert(!fclose(capture));
    assert(!remove(path));
    snprintf(path, sizeof(path), "%s/log.txt", directory);
    assert(!remove(path));
    assert(!rmdir(directory));
    puts("render resolution: logical layout, scaled clipping and full-resolution offscreen targets passed");
    return 0;
}
