#define main game_main
#include "../src/main.c"
#undef main
#include <assert.h>
#include "../src/port/port_internal.h"

static LevelFog backdrop_fog(const char *path) {
    Level level;
    char error[256];
    if (level_load(&level, path, error, sizeof(error)) != 0) {
        fprintf(stderr, "%s\n", error);
        exit(1);
    }
    unsigned count = 0;
    const float retail_eye[3] = {-1980, 52843, -720};
    for (uint32_t i = 0; i < level.batch_count; i++) {
        if (!level_colo_backdrop_fog(&level, i)) continue;
        count++;
        assert(fabsf(level.batch_bounds[i].max[0] - 5640.0f) < 1);
        float uniform[4];
        level_fog_uniform(&level, retail_eye, (int)i, uniform);
        assert(uniform[3] == 1);  /* Both batches would have no fog with the old nearest-bounds rule. */
        level.has_colo_battle_barrier = 0;
        assert(!level_colo_backdrop_fog(&level, i));
        level.has_colo_battle_barrier = 1;
    }
    assert(count == 2 && level.fog.start_distance == 1000);
    unsigned walls = 0, arena_glows = 0, earlier_stands = 0, clear_pulses = 0;
    for (uint32_t i = 0; i < level.batch_count; i++) {
        const LevelBatch *b = &level.batches[i];
        const float scale = level_colo_arena_glow_scale(&level, i, retail_eye);
        if (scale < 1) {
            assert(scale > .65f && scale < .85f);
            const int32_t base = level.colo_wall_pair[i];
            if (base >= 0) {
                assert(level.colo_wall_pair[base] == (int32_t)i && level.batches[base].lightmap >= 0);
                assert(level.batches[base].index_count >= b->index_count);
                walls++;
            }
            arena_glows++;
        } else if (b->diffuse >= 0 && (level.textures[b->diffuse].flags & LEVEL_TEXTURE_COLO_ARENA_GLOW)) {
            assert(level.batch_bounds[i].max[1] <= level.colo_battle_barrier[0]);
            earlier_stands++;
        } else if ((b->flags & BATCH_FLICKER) && b->center[1] > level.colo_battle_barrier[0] &&
                   b->center[1] < level.colo_battle_barrier[2]) {
            clear_pulses++;
        }
    }
    assert(walls == 5 && arena_glows == 7 && earlier_stands > 0 && clear_pulses > 0);
    const LevelFog fog = level.fog;
    level_free(&level);
    return fog;
}

static void blended_arena_glow(Scene *scene, SceGxmContext *ctx, const float wvp[16]) {
    const LevelFog *fog = &scene->level.fog;
    const float eye[3] = {0, 0, fog->height};
    const float distance = 4000;
    LevelBatch batch = {.diffuse = 0, .lightmap = -1, .index_count = 6, .tint = {.8f, .4f, .6f},
                        .center = {distance, 0, fog->height},
                        .flags = BATCH_ADDITIVE | BATCH_EMISSIVE_OVERLAY | BATCH_FLICKER};
    LevelBounds bounds = {{0, -1, fog->height}, {8000, 1, fog->height}};
    LevelTexture texture = {0};
    uint8_t missing_texture = 0;  /* Use the white fallback so pixels directly report the submitted tint. */
    LevelCurve curve = {.key_count = 2};
    const float keys[][2] = {{0, .5f}, {1, 0}};
    scene->level.has_colo_battle_barrier = scene->level.has_fog = scene->level.fog_rays = 1;
    scene->level.plane_x = -1;
    scene->level.colo_battle_barrier[0] = -1;
    scene->level.colo_battle_barrier[2] = 1;
    scene->level.batch_count = scene->level.texture_count = scene->level.curve_count = 1;
    scene->level.batches = &batch;
    scene->level.batch_bounds = &bounds;
    scene->level.textures = &texture;
    scene->level_tex.valid = &missing_texture;
    scene->level.curves = &curve;
    scene->level.curve_keys = keys;
    const float transmittance = exp2f(-0.001f * fog->density * (distance - fog->start_distance));
    for (int frame = 0; frame < 4; frame++) {
        scene->fog_on = frame != 1;
        texture.flags = frame == 0 ? 0 : LEVEL_TEXTURE_COLO_ARENA_GLOW;
        vita2d_start_drawing();
        vita2d_set_clear_color(RGBA8(0, 0, 0, 255));
        vita2d_clear_screen();
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
        SceGxmCullMode cull = SCE_GXM_CULL_NONE;
        sceGxmSetCullMode(ctx, cull);
        sceGxmSetVertexProgram(ctx, scene->vp_uv0);
        FrameStats st = {0};
        draw_blended_level_batch(scene, ctx, 0, wvp, eye, frame == 3 ? 1 : 0, 0, cull, &cull, &st, NULL);
        assert(st.draws == (unsigned)(frame != 3));
        assert(batch.tint[0] == .8f && batch.tint[1] == .4f && batch.tint[2] == .6f);
        sceGxmEndScene(ctx, NULL, NULL);
        port_present();
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        uint8_t pixel[4];
        glReadPixels(viewport[0] + viewport[2] / 2, viewport[1] + viewport[3] / 2, 1, 1, GL_RGBA,
                     GL_UNSIGNED_BYTE, pixel);
        const float gain = frame == 3 ? 0 : powf(.5f, 1.0f / 2.2f) * (frame == 2 ? transmittance : 1);
        for (int c = 0; c < 3; c++) assert(abs(pixel[c] - (int)lroundf(255 * gain * batch.tint[c])) <= 2);
        assert(glGetError() == GL_NO_ERROR);
    }
}

static unsigned folded_glows;

/* The game's opaque and blended level passes. */
static unsigned level_picture(Scene *s, SceGxmContext *ctx, const FeedTarget *t, const View *view, const Camera *cam,
                              float time, const DynLights *lights, int off, uint8_t *pixels) {
    static uint32_t visible[8192];
    uint32_t count = 0;
    const SceGxmCullMode cull = CULL_MODES[1];
    SceGxmCullMode current = SCE_GXM_CULL_NONE;
    FrameStats st = {0};
    int on[DYN_LIGHTS_MAX];
    for (int k = 0; k < DYN_LIGHTS_MAX; k++) on[k] = k < lights->count;
    s->colo_glow_off = off;
    s->fog_on = 1;
    s->dyn_chunks.stamp++;
    memcpy(s->eye, cam->pos, sizeof(s->eye));
    assert(sceGxmBeginScene(ctx, 0, t->rt, NULL, NULL, NULL, &t->sfc, &t->sfd) >= 0);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    clear_depth_reverse_z(s, ctx);
    set_depth(ctx, SCE_GXM_DEPTH_FUNC_GREATER_EQUAL, 1);
    sceGxmSetCullMode(ctx, current);
    for (uint32_t i = 0; i < s->level.batch_count; i++)
        if (!level_batch_hidden(&s->level, i, NULL) && view_batch_visible(view, cam, &s->level, i)) visible[count++] = i;
    for (uint32_t v = 0; v < count; v++) {
        const uint32_t i = visible[v];
        const LevelBatch *b = &s->level.batches[i];
        const int masked = !!(b->flags & BATCH_MASKED);
        if ((b->flags & (BATCH_BLENDED | BATCH_SKY | BATCH_MONITOR)) || batch_kind(s, i) != DRAW_LIT) continue;
        const SceGxmCullMode want = b->flags & BATCH_TWO_SIDED ? SCE_GXM_CULL_NONE : cull;
        if (want != current) sceGxmSetCullMode(ctx, current = want);
        const int32_t wall = colo_wall_emission(s, i);
        if (wall >= 0 || level_colo_backdrop_fog(&s->level, i)) {
            draw_colo_fog_batch(s, ctx, b, view->matrix, cam->pos, wall);
            st.draws++;
            continue;
        }
        const int glows = colo_glow_begin(s, i, cam->pos, time);
        level_fog_uniform(&s->level, cam->pos, (int)i, s->fog);
        s->fog_on = s->fog[3] < 1;
        SceGxmFragmentProgram *const plain = s->glow.plain = s->fog_on ? masked ? s->fp_lit_fog_masked : s->fp_lit_fog : masked ? s->fp_lit_masked : s->fp_lit;
        sceGxmSetVertexProgram(ctx, s->vp_lit);
        sceGxmSetFragmentProgram(ctx, plain);
        LevelBatch lit_mover;
        b = mover_lit_batch(s, i, &lit_mover);
        const int folded = draw_lit_dyn_batch(s, ctx, i, view->matrix, masked, 0, lights, on, plain);
        if (folded) st.draws += (unsigned)folded, folded_glows += glows;
        else if (glows) st.draws += (unsigned)draw_glow_range(s, ctx, b, view->matrix, b->first_index, b->index_count);
        else draw_lit_batch(s, ctx, b, view->matrix, -1), st.draws++;
        s->glow.count = NULL;
        s->fog_on = 1;
    }
    set_depth(ctx, SCE_GXM_DEPTH_FUNC_GREATER_EQUAL, 0);
    sceGxmSetVertexProgram(ctx, s->vp_uv0);
    for (uint32_t v = 0; v < count; v++)
        if (s->level.batches[visible[v]].flags & BATCH_EMISSIVE_OVERLAY)
            draw_blended_level_batch(s, ctx, visible[v], view->matrix, cam->pos, time, 1, cull, &current, &st, NULL);
    glReadPixels(0, 0, VIEW_W, VIEW_H, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    sceGxmEndScene(ctx, NULL, NULL);
    assert(glGetError() == GL_NO_ERROR);
    return st.draws;
}

/* What the bloom extract takes from a pixel at threshold .5. */
static float bloom_source(const uint8_t *p) {
    float peak = 0;
    for (int k = 0; k < 3; k++) peak = fmaxf(peak, p[k] * p[k] / 65025.0f);
    return fmaxf(peak - .5f, 0) * p[3] / 255.0f;
}

/* Glows drawn by their bases against the separate overlays, over the whole stage. */
static void merged_glows(Scene *s, const char *path) {
    SceGxmShaderPatcher *patcher = vita2d_get_shader_patcher();
    SceGxmContext *ctx = vita2d_get_context();
    assert(!create_programs(s, NULL) && !load_scene(s, path, 1));
    create_sun_programs(s, patcher);
    s->level.twin_count = 1;  /* as after a stage with lights of its own, whose programs stay */
    create_spot_programs(s, patcher);
    s->level.twin_count = 0;
    create_colo_fog_program(s, patcher);
    create_colo_glow_programs(s, patcher);
    const Level *lv = &s->level;
    assert(s->fp_colo_wall && s->fp_lit_glow[1][1] && lv->glow_slot && lv->glow_merged);
    unsigned merged = 0, separate = 0, bases = 0;
    for (uint32_t i = 0; i < lv->batch_count; i++) {
        if (lv->batches[i].flags & BATCH_EMISSIVE_OVERLAY) merged += lv->glow_merged[i], separate += !lv->glow_merged[i];
        for (int k = 0; k < LEVEL_GLOW_SLOTS; k++)
            assert(lv->glow_slot[i][k] < 0 || lv->glow_merged[lv->glow_slot[i][k]]);
        bases += lv->glow_slot[i][0] >= 0;
    }
    assert(merged > 200 && separate < 25 && bases > 500);
    FeedTarget target = {0};
    assert(feed_target_create(&target, s->msaa, VIEW_W, VIEW_H) >= 0);
    static uint8_t before[VIEW_W * VIEW_H * 4], after[VIEW_W * VIEW_H * 4];
    unsigned base = 0, shots = 0;
    for (uint32_t i = 0; i <= lv->batch_count; i++) {
        const int arena = i == lv->batch_count;
        if (!arena && (lv->glow_slot[i][0] < 0 || base++ % 19)) continue;
        const float *at = arena ? (const float[3]){0, 52759.7f, -758.47f} : lv->batches[i].center;
        const Camera cam = {.pos = {arena ? -2600 : fminf(at[0] - 1500, -1500), at[1], at[2]}, .draw_distance = 60000};
        View view;
        camera_view_fov(&cam, &view, arena ? 2.29984f : VIEW_SX);
        for (int lit = 0; lit < 2; lit++) {
            DynLights lights = {.count = lit, .projectiles = lit};
            lights.lights[0] = (DynLight){{at[0] - 60, at[1], at[2]}, 700, {2, 1.5f, 1}};
            const float time = .37f * shots;
            const unsigned old = level_picture(s, ctx, &target, &view, &cam, time, &lights, 1, before);
            const unsigned now = level_picture(s, ctx, &target, &view, &cam, time, &lights, 0, after);
            unsigned wrong = 0, worst = 0;
            double sum = 0, bloom[2] = {0}, moved = 0;
            for (unsigned p = 0; p < VIEW_W * VIEW_H; p++) {
                unsigned d = 0;
                for (int k = 0; k < 3; k++) {
                    const unsigned c = (unsigned)abs(before[4 * p + k] - after[4 * p + k]);
                    d = c > d ? c : d;
                }
                wrong += d > 3;
                worst = d > worst ? d : worst;
                sum += d;
                const float a = bloom_source(before + 4 * p), b = bloom_source(after + 4 * p);
                bloom[0] += a, bloom[1] += b, moved += fabsf(a - b);
            }
            const double pixels = VIEW_W * VIEW_H;
            printf("%s y %.0f%s: %u off by > 3 (worst %u, mean %.3f), bloom %.0f -> %.0f (moved %.0f), draws %u -> %u\n",
                   arena ? "arena" : "base", at[1], lit ? " lit" : "", wrong, worst, sum / pixels, bloom[0], bloom[1],
                   moved, old, now);
            if (getenv("MN9_GLOW_REPORT")) continue;
            assert(wrong * 1000 <= pixels && sum <= .5 * pixels && moved <= .02 * bloom[0] + 100);
        }
        shots++;
    }
    assert(shots > 25 && folded_glows > 5);
}

int main(int argc, char **argv) {
    const LevelFog fog = backdrop_fog(argc > 1 ? argv[1] : MN9_ASSET_DIR "/stages/colo/level.bin");
    assert(vita2d_init_advanced_with_msaa(VITA2D_POOL, SCE_GXM_MULTISAMPLE_NONE) >= 0);
    static Scene scene;
    assert(!create_programs(&scene, NULL));
    assert(!scene_misc_init(&scene));
    create_colo_fog_program(&scene, vita2d_get_shader_patcher());
    assert(scene.fp_colo_fog);

    /* One batch; world X runs from 0 to 8000 across the viewport, all at the fog height. */
    const LevelVertex quad[4] = {{{0, -1, fog.height}, {0, 0}, {0, 0}}, {{8000, -1, fog.height}, {1, 0}, {1, 0}},
                                 {{0, 1, fog.height}, {0, 1}, {0, 1}}, {{8000, 1, fog.height}, {1, 1}, {1, 1}}};
    const uint16_t indices[6] = {0, 1, 2, 1, 3, 2};
    assert(sizeof(quad) % 16 == 0);
    assert(!gpu_alloc(&scene.geometry, sizeof(quad) + sizeof(indices), "Colosseum fog test"));
    memcpy(scene.geometry.base, quad, sizeof(quad));
    memcpy((uint8_t *)scene.geometry.base + sizeof(quad), indices, sizeof(indices));
    sceGxmShimDirty(scene.geometry.base, sizeof(quad) + sizeof(indices));
    scene.level = (Level){.vertex_count = 4, .fog = fog};
    const LevelBatch batch = {.diffuse = -1, .lightmap = -1, .index_count = 6, .tint = {0.8f, 0.8f, 0.8f}};
    const float wvp[16] = {1.0f / 4000, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, -1, 0, 0.5f, 1};
    SceGxmContext *ctx = vita2d_get_context();
    LevelBatch walls[] = {batch, {.flags = BATCH_ADDITIVE | BATCH_EMISSIVE_OVERLAY, .diffuse = 0,
                                  .tint = {.5f, .3f, .1f}}};
    int32_t pair[] = {1, 0};
    uint8_t valid = 1;
    scene.level.batches = walls;
    scene.level.colo_wall_pair = pair;
    scene.level_tex.valid = &valid;
    scene.level_tex.tex = &scene.white;
    assert(scene.fp_colo_wall && !emission_merged(&scene, 1));
    scene.fog_on = 1;
    assert(emission_merged(&scene, 1));
    for (int frame = 0; frame < 4; frame++) {  /* 2: the general program's walls, 3: the walls' own */
        scene.colo_glow_off = frame == 2;
        const float eye[3] = {frame ? 6500 : 0, 0, fog.height};
        vita2d_start_drawing();
        vita2d_set_clear_color(RGBA8(0, 0, 0, 255));
        vita2d_clear_screen();
        set_depth(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS, 0);
        sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
        draw_colo_fog_batch(&scene, ctx, &batch, wvp, eye, frame >= 2 ? colo_wall_emission(&scene, 0) : -1);
        sceGxmEndScene(ctx, NULL, NULL);
        port_present();
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        const int fractions[] = {1, 8, 14};
        for (unsigned i = 0; i < sizeof(fractions) / sizeof(*fractions); i++) {
            uint8_t pixel[4];
            glReadPixels(viewport[0] + viewport[2] * fractions[i] / 16, viewport[1] + viewport[3] / 2,
                         1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            const float distance = fabsf(500.0f * fractions[i] - eye[0]);
            /* Level with the eye the general program's (1 - 2^-h) / h is cut to 1; the walls' own keeps its limit. */
            const float shape = frame == 3 ? logf(2) : 1;
            const float amount = fminf(1 - exp2f(-0.001f * fog.density * shape * fmaxf(0, distance - fog.start_distance)),
                                       fog.max_opacity);
            for (int c = 0; c < 3; c++) {
                const float linear = powf(.8f, 2.2f) + powf(walls[1].tint[c], 2.2f);
                const float expected = frame >= 2 ? powf(linear * (1 - amount) + fog.color[c] * amount, 1 / 2.2f) :
                    sqrtf(0.64f * (1 - amount) + powf(fog.color[c], 1.0f / 1.1f) * amount);
                assert(abs(pixel[c] - (int)lroundf(255 * expected)) <= 2);
            }
        }
        assert(glGetError() == GL_NO_ERROR);
    }
    scene.level.colo_wall_pair = NULL;
    blended_arena_glow(&scene, ctx, wvp);
    gpu_free(&scene.geometry);
    static Scene stage;
    merged_glows(&stage, argc > 1 ? argv[1] : MN9_ASSET_DIR "/stages/colo/level.bin");
    puts("Colosseum backdrop: ray fog, linear wall emission, blended stand glow and merged glows passed");
    return 0;
}
