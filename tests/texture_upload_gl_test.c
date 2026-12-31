#define main game_main
#include "../src/main.c"
#undef main
#include <assert.h>
#include "../src/port/port_internal.h"

static void monitor_texture(Scene *scene, unsigned width, unsigned height, int pot, unsigned format) {
    static const uint8_t colors[4][4] = {
        {180, 60, 90, 255}, {40, 160, 70, 255}, {50, 80, 190, 255}, {210, 170, 40, 255}
    };
    LevelTexture image = {.format = format, .width = width, .height = height, .mips = 6};
    for (unsigned mip = 0; mip < image.mips; mip++)
        image.size += level_mip_size(image.format, width >> mip, height >> mip);
    uint8_t *data = malloc(image.size);
    assert(data);
    image.data = data;
    size_t offset = 0;
    for (unsigned mip = 0; mip < image.mips; mip++) {
        const unsigned w = width >> mip, h = height >> mip;
        if (format == TEX_RGBA8) {
            for (unsigned y = 0; y < h; y++)
                for (unsigned x = 0; x < w; x++)
                    memcpy(data + offset + (y * w + x) * 4, colors[(x >= w / 2) + 2 * (y >= h / 2)], 4);
        } else {
            const unsigned block_bytes = format == TEX_DXT1 ? 8 : 16;
            const unsigned blocks_w = (w + 3) / 4, blocks_h = (h + 3) / 4;
            for (unsigned y = 0; y < blocks_h; y++)
                for (unsigned x = 0; x < blocks_w; x++) {
                    uint8_t *block = data + offset + (y * blocks_w + x) * block_bytes;
                    memset(block, 0, block_bytes);
                    if (format == TEX_DXT5) block[0] = block[1] = 255;
                    uint8_t *color = block + (format == TEX_DXT5 ? 8 : 0);
                    const uint8_t *rgb = colors[(x * 4 >= w / 2) + 2 * (y * 4 >= h / 2)];
                    const uint16_t endpoint = ((rgb[0] >> 3) << 11) | ((rgb[1] >> 2) << 5) | (rgb[2] >> 3);
                    color[0] = (uint8_t)endpoint;
                    color[1] = (uint8_t)(endpoint >> 8);
                }
        }
        offset += level_mip_size(image.format, w, h);
    }
    uint8_t white[8 * 8 * 4];
    memset(white, 255, sizeof(white));
    const LevelTexture textures[2] = {
        image, {.format = TEX_RGBA8, .width = 8, .height = 8, .mips = 1, .size = sizeof(white), .data = white}
    };
    assert(!upload_textures(&scene->airship.tex, textures, 2, NULL, "monitor texture test"));
    assert(scene->airship.tex.valid[0] && scene->airship.tex.valid[1]);
    LevelVertex vertices[4] = {
        {.pos = {-.25f, -.25f, 0}, .uv0 = {0, 0}},
        {.pos = { .25f, -.25f, 0}, .uv0 = {1, 0}},
        {.pos = { .25f,  .25f, 0}, .uv0 = {1, 1}},
        {.pos = {-.25f,  .25f, 0}, .uv0 = {0, 1}}
    };
    uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    GpuBlock geometry;
    assert(!gpu_alloc(&geometry, sizeof(vertices) + sizeof(indices), "monitor test geometry"));
    memcpy(geometry.base, vertices, sizeof(vertices));
    memcpy((uint8_t *)geometry.base + sizeof(vertices), indices, sizeof(indices));
    CharSection section = {.count = 6, .flags = CHAR_RADIO_SCREEN};
    scene->airship.c.section_count = 1;
    scene->airship.c.sections = &section;
    scene->airship.indices = (uint16_t *)((uint8_t *)geometry.base + sizeof(vertices));
    scene->airship.vertices[0] = geometry.base;
    const RadioMonitor monitor = {.loaded = 1, .active = 1, .screen = 2, .textures = {1, 1, 1, 1, 1, 0}};
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    SceGxmContext *ctx = vita2d_get_context();
    vita2d_start_drawing();
    vita2d_clear_screen();
    set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
    sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
    draw_radio_screen(scene, ctx, 0, matrix, &monitor);
    GLint active_unit;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active_unit);
    glActiveTexture(GL_TEXTURE0);
    GLint max_level = -1;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, &max_level);
    if (max_level != (pot ? 5 : 0))
        fprintf(stderr, "%ux%u: GPU max mip %d, expected %d\n", width, height, max_level, pot ? 5 : 0);
    assert(max_level == (pot ? 5 : 0));
    glActiveTexture((GLenum)active_unit);
    sceGxmEndScene(ctx, NULL, NULL);
    port_present();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    for (unsigned quadrant = 0; quadrant < 4; quadrant++) {
        uint8_t pixel[3];
        const int x = viewport[0] + viewport[2] * ((quadrant & 1) ? 9 : 7) / 16;
        const int y = viewport[1] + viewport[3] * ((quadrant & 2) ? 9 : 7) / 16;
        glReadPixels(x, y, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);
        for (unsigned channel = 0; channel < 3; channel++) {
            const unsigned bits = channel == 1 ? 6 : 5;
            const unsigned expected = format == TEX_RGBA8 ? colors[quadrant][channel] :
                (colors[quadrant][channel] >> (8 - bits)) * 255 / ((1u << bits) - 1);
            assert(abs((int)pixel[channel] - (int)expected) <= 1);
        }
    }
    assert(glGetError() == GL_NO_ERROR);
    gpu_free(&geometry);
    texture_set_free(&scene->airship.tex);
    free(data);
}

static void tip_pictures(Scene *scene) {
    int render_width, render_height;
    port_render_size(&render_width, &render_height);
    assert(!load_menu(scene, "app0:data/menu.bin"));
    scene->has_menu = 1;
    PauseMenu menu = {0};
    menu_art_tips(&scene->menu, &menu);
    uint8_t pixels[2][64 * 64 * 3];
    for (int tip = 0; tip < 2; tip++) {
        pause_open_tip(&menu, tip);
        menu_tip_picture_vita(scene, &menu);
        assert(scene->tip_tex.count == 1 && scene->tip_tex.valid[0]);
        for (int pass = 0; pass < 2; pass++) {
            MessageQuad quad;
            MenuOut out = {&quad, 0, 1, NULL};
            menu_quad(&out, pass ? (int)scene->menu.texture_count : 0, 0, 0,
                      64.f * VIEW_W / render_width, 64.f * VIEW_H / render_height, 1);
            assert(out.count == 1);
            vita2d_start_drawing();
            vita2d_clear_screen();
            SceGxmContext *ctx = vita2d_get_context();
            set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
            sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
            draw_quads_vita(scene, ctx, &quad, 1, pass ? &scene->menu_tex : &scene->tip_tex,
                            &scene->menu_silhouettes);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, render_height - 64, 64, 64, GL_RGB, GL_UNSIGNED_BYTE, pixels[pass]);
            assert(glGetError() == GL_NO_ERROR);
            vita2d_end_drawing();
            port_present();
        }
        unsigned visible = 0;
        for (unsigned i = 0; i < sizeof(pixels[0]); i++) visible += pixels[0][i] > 0;
        assert(visible > 0);
        assert(!memcmp(pixels[0], pixels[1], sizeof(pixels[0])));
    }
    pause_menu_open_options(&menu);
    menu_tip_picture_vita(scene, &menu);
    assert(!scene->tip_tex.count && !scene->menu_tex.valid[scene->menu.texture_count]);
    texture_set_free(&scene->menu_tex);
    texture_set_free(&scene->menu_silhouettes);
    menu_art_free(&scene->menu);
    scene->has_menu = 0;
}

static void city_monitor_textures(Scene *scene, const char *capture) {
    Level level;
    char error[256];
    if (level_load(&level, "app0:data/tutorial.bin", error, sizeof(error)) < 0) {
        fprintf(stderr, "City monitor source: %s\n", error);
        abort();
    }
    int first = -1;
    for (uint32_t i = 0; i < level.batch_count; i++)
        if (level.batches[i].flags & BATCH_MONITOR) {
            first = level.batches[i].diffuse;
            break;
        }
    assert(first >= 0 && (uint32_t)first + 7 < level.texture_count);
    assert(!upload_textures(&scene->level_tex, level.textures + first, 8, NULL, "City monitor source"));
    for (unsigned i = 0; i < 8; i++) {
        const LevelTexture *texture = &level.textures[first + i];
        printf("City monitor texture %u: %ux%u format %u, uploaded %d\n",
               i, texture->width, texture->height, texture->format, scene->level_tex.valid[i]);
        assert(scene->level_tex.valid[i]);
    }
    const LevelVertex vertices[4] = {
        {.pos = {-1, -1, 0}, .uv0 = {0, 1}, .uv1 = {0, 1}},
        {.pos = { 1, -1, 0}, .uv0 = {1, 1}, .uv1 = {1, 1}},
        {.pos = { 1,  1, 0}, .uv0 = {1, 0}, .uv1 = {1, 0}},
        {.pos = {-1,  1, 0}, .uv0 = {0, 0}, .uv1 = {0, 0}}
    };
    const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    assert(!gpu_alloc(&scene->geometry, sizeof(vertices) + sizeof(indices), "City monitor test geometry"));
    memcpy(scene->geometry.base, vertices, sizeof(vertices));
    memcpy((uint8_t *)scene->geometry.base + sizeof(vertices), indices, sizeof(indices));
    scene->level.vertex_count = 4;
    scene->level.texture_count = 8;
    const LevelBatch batch = {.index_count = 6, .diffuse = 0};
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    MonitorMaterial material;
    monitor_material_init(&material, 0);
    SceGxmContext *ctx = vita2d_get_context();
    vita2d_start_drawing();
    vita2d_clear_screen();
    set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
    sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
    draw_monitor_batch(scene, ctx, &batch, matrix, &material, NULL);
    int width, height;
    port_render_size(&width, &height);
    const size_t count = (size_t)width * height;
    uint8_t *pixels = malloc(count * 3);
    assert(pixels);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    assert(glGetError() == GL_NO_ERROR);
    size_t nonwhite = 0;
    for (size_t i = 0; i < count; i++)
        nonwhite += pixels[i * 3] < 224 || pixels[i * 3 + 1] < 224 || pixels[i * 3 + 2] < 224;
    free(pixels);
    sceGxmEndScene(ctx, NULL, NULL);
    if (capture) port_request_screenshot(capture);
    port_present();
    assert(nonwhite > count / 4);
    gpu_free(&scene->geometry);
    scene->level.vertex_count = scene->level.texture_count = 0;
    texture_set_free(&scene->level_tex);
    level_free(&level);
}

static void sun_conveyor(Scene *scene) {
    uint8_t diffuse[8 * 8 * 4], lightmap[8 * 8 * 4];
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            const uint8_t color[4] = {x < 4 ? 200 : 0, x < 4 ? 0 : 200, 0, 255};
            memcpy(diffuse + (y * 8 + x) * 4, color, 4);
            memset(lightmap + (y * 8 + x) * 4, x < 4 ? 255 : 128, 4);
        }
    const LevelTexture textures[2] = {
        {.format = TEX_RGBA8, .width = 8, .height = 8, .mips = 1, .size = sizeof(diffuse), .data = diffuse},
        {.format = TEX_RGBA8, .width = 8, .height = 8, .mips = 1, .size = sizeof(lightmap), .data = lightmap}
    };
    assert(!upload_textures(&scene->level_tex, textures, 2, NULL, "sun conveyor test"));
    const LevelVertex vertices[4] = {
        {.pos = {-.5f, -.5f, 0}, .uv0 = {0, 0}, .uv1 = {0, 0}},
        {.pos = { .5f, -.5f, 0}, .uv0 = {1, 0}, .uv1 = {1, 0}},
        {.pos = { .5f,  .5f, 0}, .uv0 = {1, 1}, .uv1 = {1, 1}},
        {.pos = {-.5f,  .5f, 0}, .uv0 = {0, 1}, .uv1 = {0, 1}}
    };
    const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    assert(!gpu_alloc(&scene->geometry, sizeof(vertices) + sizeof(indices), "sun conveyor geometry"));
    memcpy(scene->geometry.base, vertices, sizeof(vertices));
    memcpy((uint8_t *)scene->geometry.base + sizeof(vertices), indices, sizeof(indices));
    assert(!gpu_alloc(&scene->sun_mem, 4 * sizeof(LevelSunVertex), "sun conveyor lighting"));
    memset(scene->sun_mem.base, 0, 4 * sizeof(LevelSunVertex));
    create_sun_programs(scene, vita2d_get_shader_patcher());
    assert(scene->sun && scene->vp_sun && scene->fp_sun[0]);
    LevelBatch batch = {.diffuse = 0, .lightmap = 1, .vertex_count = 4, .index_count = 6, .tint = {1, 1, 1}};
    int32_t shadow = SUN_UNSHADOWED;
    scene->level.vertex_count = 4;
    scene->level.batch_count = 1;
    scene->level.batches = &batch;
    scene->level.batch_shadow = &shadow;
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    SceGxmContext *ctx = vita2d_get_context();
    const struct { uint32_t flags; float time, driven_time; int green; } cases[] = {
        {BATCH_BELT | (2u << 25), 0, 0, 0},
        {BATCH_BELT | (2u << 25), 1, 0, 1},
        {0, 0, 0, 0}, {0, 1, 0, 0},
        {BATCH_BELT | BATCH_BELT_QUARTER, 0, 0, 0},
        {BATCH_BELT | BATCH_BELT_QUARTER, 2, 0, 1},
        {BATCH_BELT | BATCH_BELT_QUARTER | (1u << 25), 2, 0, 1},
        {BATCH_BELT | BATCH_BELT_QUARTER | BATCH_BELT_DRIVEN, 2, 0, 0},
        {BATCH_BELT | BATCH_BELT_QUARTER | BATCH_BELT_DRIVEN, 0, 2, 1},
    };
    for (int sun = 0; sun < 2; sun++) for (unsigned pass = 0; pass < sizeof(cases) / sizeof(*cases); pass++) {
        batch.flags = cases[pass].flags;
        scene->belt_time = cases[pass].time;
        scene->belt_driven_time = cases[pass].driven_time;
        vita2d_start_drawing();
        vita2d_clear_screen();
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
        sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
        sceGxmSetVertexProgram(ctx, sun ? scene->vp_sun : scene->vp_lit);
        sceGxmSetFragmentProgram(ctx, sun ? scene->fp_sun[0] : scene->fp_lit);
        if (sun) draw_sun_batch(scene, ctx, 0, 0, matrix, -1);
        else draw_lit_batch(scene, ctx, &batch, matrix, -1);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        uint8_t pixel[3];
        glReadPixels(viewport[2] * 3 / 8, viewport[3] / 2, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);
        const uint8_t expected[3] = {cases[pass].green ? 0 : 200, cases[pass].green ? 200 : 0, 0};
        for (int channel = 0; channel < 3; channel++) assert(abs(pixel[channel] - expected[channel]) <= 1);
        assert(glGetError() == GL_NO_ERROR);
        vita2d_end_drawing();
        port_present();
    }
    gpu_free(&scene->geometry);
    gpu_free(&scene->sun_mem);
    texture_set_free(&scene->level_tex);
    scene->level.batches = NULL;
    scene->level.batch_shadow = NULL;
    scene->level.vertex_count = scene->level.batch_count = 0;
}

static void dynamic_lights(Scene *scene) {
    LevelMover mover = {.name = "CallElevator"};
    LevelMoverState state = {0};
    int16_t batch_mover = 0;
    int8_t light_area = -1;
    /* Point-light programs can be initialized before the Prison is loaded. */
    scene->level.batch_light_area = &light_area;
    create_spot_programs(scene, vita2d_get_shader_patcher());
    scene->level.movers = &mover;
    scene->level.mover_count = 1;
    scene->level.mover_state = &state;
    scene->level.batch_mover = &batch_mover;
    assert(scene->fp_dyn4 && scene->fp_dyn1 && scene->fp_dyn4_opaque && scene->fp_dyn1_opaque);
    assert(scene->fp_dyn2[0] && scene->fp_dyn2[1]);
    assert(scene->fp_lit_dyn1[0] && scene->fp_lit_dyn1[1]);
    assert(scene->vp_prison && scene->fp_prison[0] && scene->fp_prison[1]);
    const LevelVertex vertices[4] = {
        {.pos = {0, -120, -120}, .uv0 = {0, 0}, .uv1 = {0, 0}},
        {.pos = {0,  120, -120}, .uv0 = {1, 0}, .uv1 = {1, 0}},
        {.pos = {0,  120,  120}, .uv0 = {1, 1}, .uv1 = {1, 1}},
        {.pos = {0, -120,  120}, .uv0 = {0, 1}, .uv1 = {0, 1}}
    };
    const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    assert(!gpu_alloc(&scene->geometry, sizeof(vertices) + sizeof(indices), "dynamic light geometry"));
    memcpy(scene->geometry.base, vertices, sizeof(vertices));
    memcpy((uint8_t *)scene->geometry.base + sizeof(vertices), indices, sizeof(indices));
    LevelBatch batch = {.diffuse = 0, .lightmap = 1, .vertex_count = 4, .index_count = 6, .tint = {1, 1, 1},
                         .radius = 180};
    scene->level.vertices = vertices;
    scene->level.vertex_count = 4;
    scene->level.indices = indices;
    scene->level.index_count = 6;
    scene->level.batches = &batch;
    scene->level.batch_count = 1;
    assert(!load_prison_normals(scene) && scene->prison_normals.base);
    Camera camera = {.pos = {-600, 0, 0}};
    View view;
    camera_view(&camera, &view);
    SceGxmContext *ctx = vita2d_get_context();
    SceGxmFragmentProgram *opaque4 = scene->fp_dyn4_opaque, *opaque1 = scene->fp_dyn1_opaque;
    uint32_t lit_stamp = 0;
    scene->dyn_chunks = (DynChunks){.lit = &lit_stamp};
    static uint8_t images[5][VIEW_W * VIEW_H * 3];
    const int alphas[] = {0, 127, 128, 255}, counts[] = {1, 2, 4, 6, 7, 2, 1, 2};
    const int projectiles[] = {0, 0, 0, 0, 1, 1, 0, 1};
    const LevelMoverState poses[] = {{0}, {.offset = {37, 150, -1500}, .roll = .2f, .pitch = .13f},
                                     {.offset = {0, 35433, -4710}}, {.offset = {0, 35433, -4710}}};
    const char *const mover_names[] = {"CallElevator", "CallElevator", "CallScroll_0", "OtherMover"};
    for (unsigned pose = 0; pose < sizeof(poses) / sizeof(*poses); pose++) {
        state = poses[pose];
        strcpy(mover.name, mover_names[pose]);
        camera = (Camera){.pos = {-600 + state.offset[0], state.offset[1], state.offset[2]}};
        camera_view(&camera, &view);
        memcpy(scene->eye, camera.pos, sizeof(camera.pos));
        float matrix[16];
        level_mover_view(&scene->level, 0, view.matrix, matrix);
        for (unsigned mode = 0; mode < sizeof(counts) / sizeof(*counts); mode++)
            for (int masked = 0; masked < 2; masked++)
                for (unsigned alpha = 0; alpha < sizeof(alphas) / sizeof(*alphas); alpha++) {
                    uint8_t diffuse[8 * 8 * 4], lightmap[8 * 8 * 4];
                    for (int pixel = 0; pixel < 64; pixel++) {
                        memset(diffuse + pixel * 4, 128, 3);
                        diffuse[pixel * 4 + 3] = (uint8_t)alphas[alpha];
                        memset(lightmap + pixel * 4, 64, 4);
                    }
                    const LevelTexture textures[2] = {
                        {.format = TEX_RGBA8, .width = 8, .height = 8, .mips = 1, .size = sizeof(diffuse), .data = diffuse},
                        {.format = TEX_RGBA8, .width = 8, .height = 8, .mips = 1, .size = sizeof(lightmap), .data = lightmap}
                    };
                    assert(!upload_textures(&scene->level_tex, textures, 2, NULL, "dynamic light textures"));
                    DynLights lights = {.count = counts[mode], .projectiles = projectiles[mode]};
                    for (int light = 0; light < lights.count; light++) {
                        lights.lights[light] = (DynLight){{-80, -60 + light * 20.0f, 0}, 400, {.2f, .3f, .1f}};
                        if (mode >= 6 && light >= lights.projectiles)
                            lights.lights[light] = (DynLight){{-1000, -60, 0}, 2200, {.2f, .3f, .1f}};
                        if (pose == 1 && counts[mode] >= 6 && light == lights.projectiles)
                            lights.lights[light].pos[1] = -500;
                        float pos[3];
                        level_mover_point(&scene->level, 0, lights.lights[light].pos, pos);
                        memcpy(lights.lights[light].pos, pos, sizeof(pos));
                    }
                    int on[DYN_LIGHTS_MAX] = {0};
                    for (int light = 0; light < lights.count; light++) on[light] = 1;
                    const int foldable = pose != 3 && lights.count - lights.projectiles == 1;
                    unsigned draws[5];
                    for (int reference = 0; reference < (mode >= 6 ? 5 : 4); reference++) {
                        scene->dyn2_off = reference != 0;
                        scene->prison_light_fold = reference >= 3;
                        scene->prison_vertex_off = reference != 4;
                        scene->dyn_chunks.stamp++;
                        scene->fp_dyn4_opaque = reference == 2 ? NULL : opaque4;
                        scene->fp_dyn1_opaque = reference == 2 ? NULL : opaque1;
                        batch.flags = BATCH_TWO_SIDED | (masked ? BATCH_MASKED : 0);
                        vita2d_start_drawing();
                        vita2d_clear_screen();
                        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 1);
                        sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
                        sceGxmSetVertexProgram(ctx, scene->vp_lit);
                        SceGxmFragmentProgram *plain = masked ? scene->fp_lit_masked : scene->fp_lit;
                        sceGxmSetFragmentProgram(ctx, plain);
                        const int folded = reference >= 3 ?
                            draw_lit_dyn_batch(scene, ctx, 0, matrix, masked, 0, &lights, on, plain) : 0;
                        assert(folded == (reference >= 3 && foldable));
                        if (!folded) draw_lit_batch(scene, ctx, &batch, matrix, -1);
                        SceGxmCullMode cull = SCE_GXM_CULL_NONE;
                        FrameStats stats = {.draws = folded ? (unsigned)folded : 1};
                        const uint32_t visible = 0;
                        draw_dyn_lights(scene, ctx, &lights, &visible, 1, &view, &camera, cull, &cull, &stats);
                        assert(folded ? stats.draws == 1 : stats.draws >= 2);
                        draws[reference] = stats.draws;
                        glPixelStorei(GL_PACK_ALIGNMENT, 1);
                        glReadPixels(0, 0, VIEW_W, VIEW_H, GL_RGB, GL_UNSIGNED_BYTE, images[reference]);
                        assert(glGetError() == GL_NO_ERROR);
                        const uint8_t *center = images[reference] + ((VIEW_H / 2) * VIEW_W + VIEW_W / 2) * 3;
                        if (masked && alphas[alpha] < 128) assert(center[0] == 0);
                        else assert(center[0] > 45);
                        vita2d_end_drawing();
                        port_present();
                    }
                    assert(draws[0] == draws[1] && draws[1] == draws[2]);
                    assert(draws[3] == (foldable ? 1 : draws[1]));
                    for (size_t byte = 0; byte < sizeof(images[0]); byte++)
                        assert(abs(images[3][byte] - images[1][byte]) <= 2);
                    if (mode >= 6) {
                        assert(draws[4] == draws[3]);
                        if (foldable && (!masked || alphas[alpha] >= 128))
                            assert(memcmp(images[4], images[3], sizeof(images[0])) != 0);
                        if (!foldable) assert(!memcmp(images[4], images[3], sizeof(images[0])));
                        for (size_t byte = 0; byte < sizeof(images[0]); byte++)
                            assert(abs(images[4][byte] - images[3][byte]) <= 3);
                    }
                    for (size_t byte = 0; byte < sizeof(images[0]); byte++)
                        assert(abs(images[0][byte] - images[1][byte]) <= 1);
                    if (memcmp(images[1], images[2], sizeof(images[1]))) {
                        int max_diff = 0;
                        for (size_t byte = 0; byte < sizeof(images[0]); byte++) {
                            const int diff = abs(images[1][byte] - images[2][byte]);
                            if (diff > max_diff) max_diff = diff;
                        }
                        const int tolerance = (pose || counts[mode] == 2 || counts[mode] == 7) ? 1 : 0;
                        if (max_diff > tolerance)
                            fprintf(stderr, "opaque/reference pose=%u lights=%d masked=%d alpha=%d max=%d\n",
                                    pose, counts[mode], masked, alphas[alpha], max_diff);
                        assert(max_diff <= tolerance);
                    }
                    texture_set_free(&scene->level_tex);
                }
    }
    scene->fp_dyn4_opaque = opaque4;
    scene->fp_dyn1_opaque = opaque1;
    scene->dyn2_off = 0;
    scene->prison_light_fold = 0;
    scene->prison_vertex_off = 0;
    gpu_free(&scene->prison_normals);
    gpu_free(&scene->geometry);
    scene->level = (Level){0};
    scene->dyn_chunks = (DynChunks){0};
    puts("GPU dynamic lights: original 1/4/6 fixture pixel-identical; moved/projectile cases within 1/255; cutouts preserved");
    puts("GPU Prison lights: two active slots match padded four-light passes within 1/255; draws, transforms and cutouts preserved");
    puts("GPU Prison broad light: one base draw matches separate pass within 2/255; movers, cutouts and projectile exclusion preserved");
    puts("GPU Prison vertex light: broad fixture within 3/255 of per-pixel, transforms/cutouts/projectile exclusion preserved");
}

static void prison_bloom(Scene *scene) {
    assert(scene->fp_bloom_prison && scene->fp_bloom_extract4);
    if (!scene->misc.base) assert(!scene_misc_init(scene));
    g_bloom.enabled = g_bloom.blur = 1;
    assert(bloom_prepare(scene));
    GpuBlock geometry = {0};
    assert(!gpu_alloc(&geometry, 4 * sizeof(LevelVertex), "bloom test quad"));
    LevelVertex *quad = geometry.base;
    for (unsigned i = 0; i < 4; i++) {
        const float right = (float)(i & 1), top = (float)(i >> 1);
        quad[i] = (LevelVertex){{right * 2 - 1, top * 2 - 1, 0}, {right, 1 - top}, {0, 0}};
    }
    uint8_t *source = calloc(VIEW_W * VIEW_H, 4);
    assert(source);
    static uint8_t images[4][VIEW_W * VIEW_H * 3];
    SceGxmFragmentProgram *fast = scene->fp_bloom_prison;
    SceGxmContext *ctx = vita2d_get_context();
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (int mask = 0; mask < 2; mask++)
        for (int shift = 0; shift < 8; shift += 2) {
            memset(source, 0, VIEW_W * VIEW_H * 4);
            for (int y = 128; y < 416; y++)
                for (int x = 400 + shift; x < 408 + shift; x++) {
                    uint8_t *p = source + (y * VIEW_W + x) * 4;
                    p[0] = p[1] = p[2] = 255;
                    p[3] = mask ? 255 : 0;
                    uint8_t *cyan = p + 80 * 4;
                    cyan[1] = cyan[2] = 255;
                    cyan[3] = p[3];
                }
            const LevelTexture image = {.format = TEX_RGBA8, .width = VIEW_W, .height = VIEW_H, .mips = 1,
                .size = VIEW_W * VIEW_H * 4, .data = source};
            const unsigned char flags = TEXF_CLAMP | TEXF_BILINEAR;
            TextureSet texture = {0};
            assert(!upload_textures(&texture, &image, 1, &flags, "bloom test source"));
            g_grade.target.feed_texture = texture.tex[0];
            for (int route = 0; route < 4; route++) {
                g_bloom.prison = route != 0;
                g_bloom.blur = route != 2;
                scene->fp_bloom_prison = route == 3 ? NULL : fast;
                assert(bloom_passes(scene, ctx, quad));
                vita2d_start_drawing();
                vita2d_clear_screen();
                set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
                sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
                sceGxmSetVertexProgram(ctx, scene->vp_uv0);
                sceGxmSetFragmentProgram(ctx, scene->fp_opaque);
                set_wvp(scene, ctx, identity);
                sceGxmSetFragmentTexture(ctx, 0, &g_bloom.targets[g_bloom.blur ? 1 : 0].feed_texture);
                sceGxmSetVertexStream(ctx, 0, quad);
                sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, SCE_GXM_INDEX_FORMAT_U16, scene->strip, 4);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadPixels(0, 0, VIEW_W, VIEW_H, GL_RGB, GL_UNSIGNED_BYTE, images[route]);
                assert(glGetError() == GL_NO_ERROR);
                vita2d_end_drawing();
                port_present();
            }
            assert(!memcmp(images[0], images[3], sizeof(images[0])));
            double energy[2] = {0}, halo[2] = {0};
            for (size_t byte = 0; byte < sizeof(images[0]); byte++)
                for (int route = 0; route < 2; route++)
                    energy[route] += images[route][byte] * images[route][byte];
            if (!mask) assert(energy[0] == 0 && energy[1] == 0);
            else {
                const double ratio = energy[1] / energy[0];
                if (ratio < .6 || ratio > 1.4) fprintf(stderr, "bloom shift %d energy ratio %.3f\n", shift, ratio);
                assert(energy[0] > 0 && ratio >= .6 && ratio <= 1.4);
                for (int y = 200; y < 300; y++)
                    for (int x = 418 + shift; x < 426 + shift; x++)
                        for (int c = 0; c < 3; c++)
                            for (int route = 0; route < 2; route++)
                                halo[route] += images[route + 1][(y * VIEW_W + x) * 3 + c];
                assert(halo[0] > halo[1] && halo[0] > 0);
            }
            texture_set_free(&texture);
        }
    scene->fp_bloom_prison = fast;
    memset(&g_grade.target.feed_texture, 0, sizeof(g_grade.target.feed_texture));
    sceGxmFinish(ctx);
    for (int i = 0; i < 2; i++) {
        sceGxmDestroyRenderTarget(g_bloom.targets[i].feed_rt);
        g_bloom.targets[i].feed_rt = NULL;
        gpu_free(&g_bloom.targets[i].feed_color);
        gpu_free(&g_bloom.targets[i].feed_depth);
    }
    g_bloom.enabled = g_bloom.ready = g_bloom.prison = 0;
    g_bloom.blur = 1;
    gpu_free(&geometry);
    free(source);
    puts("GPU Prison bloom: emitter mask, shifted white/cyan halos, retained energy and original-path fallback passed");
}

static void prison_player_forms(Scene *scene) {
    uint8_t red[4] = {220, 30, 20, 255}, green[4] = {20, 220, 30, 255};
    const LevelTexture normal = {.format = TEX_RGBA8, .width = 1, .height = 1, .mips = 1, .size = 4, .data = red};
    const LevelTexture form = {.format = TEX_RGBA8, .width = 1, .height = 1, .mips = 1, .size = 4, .data = green};
    assert(!upload_textures(&scene->char_tex, &normal, 1, NULL, "Prison normal player"));
    assert(!upload_textures(&scene->forms.tex, &form, 1, NULL, "Prison player form"));
    CharSection sections[2] = {
        {.count = 6, .shade = -1, .flags = CHAR_BODY_NORMAL},
        {.count = 6, .shade = -1, .flags = CHAR_FORM(7)}
    };
    const LevelVertex quad[4] = {
        {.pos = {-.5f, -.5f, 0}}, {.pos = {.5f, -.5f, 0}},
        {.pos = {.5f, .5f, 0}}, {.pos = {-.5f, .5f, 0}}
    };
    const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    GpuBlock geometry;
    assert(!gpu_alloc(&geometry, 2 * sizeof(quad) + sizeof(indices), "Prison feed player"));
    memcpy(geometry.base, quad, sizeof(quad));
    memcpy((uint8_t *)geometry.base + sizeof(quad), quad, sizeof(quad));
    uint16_t *idx = (uint16_t *)((uint8_t *)geometry.base + 2 * sizeof(quad));
    memcpy(idx, indices, sizeof(indices));
    scene->beck = (Character){.section_count = 1, .sections = &sections[0], .unlit = 1};
    scene->forms.c = (Character){.section_count = 1, .sections = &sections[1], .unlit = 1};
    scene->char_indices = scene->forms.indices = idx;
    scene->skin_buffers[1] = geometry.base;
    scene->forms.vertices[1] = (LevelVertex *)((uint8_t *)geometry.base + sizeof(quad));
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const Player player = {0};
    const TutorialBoss boss = {0};
    for (int pass = 0; pass < 3; pass++) {
        const FeedActor actor = prison_player_feed(scene, 1, pass == 1 ? 7 : 0, &player, &boss);
        FrameStats stats = {0};
        vita2d_start_drawing();
        vita2d_clear_screen();
        SceGxmContext *ctx = vita2d_get_context();
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
        sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
        draw_character(scene, ctx, actor.c, actor.tex, actor.indices, actor.vertices, matrix, 0,
                       actor.buster, actor.body, actor.tint, &stats);
        GLint viewport[4];
        uint8_t pixel[3];
        glGetIntegerv(GL_VIEWPORT, viewport);
        glReadPixels(viewport[2] / 2, viewport[3] / 2, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);
        assert(glGetError() == GL_NO_ERROR);
        assert(pixel[pass == 1 ? 1 : 0] > 150 && pixel[pass == 1 ? 0 : 1] < 60);
        vita2d_end_drawing();
        port_present();
    }
    texture_set_free(&scene->char_tex);
    texture_set_free(&scene->forms.tex);
    scene->beck = (Character){0};
    scene->forms = (SceneModel){0};
    scene->char_indices = NULL;
    scene->skin_buffers[1] = NULL;
    gpu_free(&geometry);
    puts("Prison CCTV player: normal, Brandish and back use the active mesh, texture, frame and section mask");
}

static void sky_depth(Scene *scene) {
    uint8_t white[8 * 8 * 4], black[8 * 8 * 4] = {0};
    memset(white, 255, sizeof(white));
    const LevelTexture textures[2] = {
        {.format = TEX_RGBA8, .width = 8, .height = 8, .mips = 1, .size = sizeof(white), .data = white},
        {.format = TEX_RGBA8, .width = 8, .height = 8, .mips = 1, .size = sizeof(black), .data = black}
    };
    assert(!upload_textures(&scene->level_tex, textures, 2, NULL, "sky depth test"));
    const LevelVertex vertices[4] = {
        {.pos = {-1, -1, .9f}, .uv0 = {0, 0}}, {.pos = {1, -1, .9f}, .uv0 = {1, 0}},
        {.pos = {1, 1, .9f}, .uv0 = {1, 1}}, {.pos = {-1, 1, .9f}, .uv0 = {0, 1}}
    };
    const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    assert(!gpu_alloc(&scene->geometry, sizeof(vertices) + sizeof(indices), "sky depth geometry"));
    memcpy(scene->geometry.base, vertices, sizeof(vertices));
    memcpy((uint8_t *)scene->geometry.base + sizeof(vertices), indices, sizeof(indices));
    scene->level.vertex_count = 4;
    scene->level.texture_count = 2;
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const float eye[3] = {-1, 0, 0};
    SceGxmContext *ctx = vita2d_get_context();
    assert(scene->vp_sky && scene->fp_sky && scene->vp_sky01 && scene->fp_sky01);
    for (int lut = 0; lut < 2; lut++) for (int occluded = 0; occluded < 2; occluded++) {
        const LevelBatch batch = {.index_count = 6, .diffuse = 0, .flags = BATCH_SKY | (lut ? BATCH_SKY_LUT : 0)};
        vita2d_start_drawing();
        vita2d_clear_screen();
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 1);
        glClearColor(.25f, .125f, .0625f, 1);
        glClearDepth(occluded ? .5 : 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_GREATER_EQUAL, 1);
        sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
        sceGxmSetVertexProgram(ctx, scene->vp_sky);
        sceGxmSetFragmentProgram(ctx, scene->fp_sky);
        draw_sky_batch(scene, ctx, &batch, matrix, 0, eye);
        int width, height;
        port_render_size(&width, &height);
        uint8_t pixel[3];
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(width / 2, height / 2, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);
        for (int channel = 0; channel < 3; channel++)
            assert(abs((int)pixel[channel] - (occluded ? 64 >> channel : 255)) <= 1);
        sceGxmEndScene(ctx, NULL, NULL);
        port_present();
    }
    assert(glGetError() == GL_NO_ERROR);
    glClearColor(0, 0, 0, 0);
    glClearDepth(0);
    gpu_free(&scene->geometry);
    texture_set_free(&scene->level_tex);
    scene->level = (Level){0};
    puts("GPU sky depth: both sky materials render behind foreground geometry, including outside the dome.");
}

int main(int argc, char **argv) {
    const int lights_only = argc > 1 && !strcmp(argv[1], "--lights");
    const int sky_only = argc > 1 && !strcmp(argv[1], "--sky");
    const int belts_only = argc > 1 && !strcmp(argv[1], "--belts");
    if (argc > 1 && !lights_only && !sky_only && !belts_only) assert(!setenv("MN9_ASSET_DIR", argv[1], 1));
    assert(vita2d_init_advanced_with_msaa(VITA2D_POOL, SCE_GXM_MULTISAMPLE_NONE) >= 0);
    static Scene scene;
    assert(!create_programs(&scene));
    if (belts_only) {
        sun_conveyor(&scene);
        return 0;
    }
    if (sky_only) {
        sky_depth(&scene);
        return 0;
    }
    if (lights_only) {
        dynamic_lights(&scene);
        prison_bloom(&scene);
        return 0;
    }
    assert(scene.vp_monitor && scene.fp_monitor[1]);
    monitor_texture(&scene, 480, 270, 0, TEX_RGBA8);
    monitor_texture(&scene, 478, 270, 0, TEX_RGBA8);
    monitor_texture(&scene, 512, 256, 1, TEX_RGBA8);
    monitor_texture(&scene, 1280, 720, 0, TEX_DXT1);
    monitor_texture(&scene, 1280, 720, 0, TEX_DXT5);
    if (argc > 1) city_monitor_textures(&scene, argc > 2 ? argv[2] : NULL);
    tip_pictures(&scene);
    sun_conveyor(&scene);
    prison_player_forms(&scene);
    puts("GPU monitor textures: NPOT base images, padded rows and POT mip chains passed");
    puts("GPU tip pictures: reserved menu slot rendering, switching and closing passed");
    puts("GPU sun conveyors: animated diffuse, fixed lightmap and ordinary-material UV reset passed");
    return 0;
}
