/* Renders Trinity's real models through draw_character_rgb with the dedicated material programs and with the general
   one they replace, and compares the pictures. Also checks the solid-first draw order against the depth-only pass. */
#define main game_main
#include "../src/main.c"
#undef main
#include <assert.h>
#include "../src/port/port_internal.h"

enum { W = 480, H = 480 };

typedef struct { unsigned covered, edge, wrong, worst; double sum; } Difference;

static void picture(Scene *s, SceneModel *m, const char *clip, float time, const float eye[3], const float *matrix,
                    int fast, uint32_t body, uint8_t *pixels, FrameStats *st) {
    static float skin[128][12];
    static const float model[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    const AnimLayer layer = {character_clip(&m->c, clip), .4f, 1};
    assert(layer.clip >= 0);
    SceGxmContext *ctx = vita2d_get_context();
    skin_begin();
    g_gpu_skin = 1;
    character_pose(&m->c, NULL, &layer, 1, NULL, 0, 0, skin);
    skin_queue(&m->c, (const float (*)[12])skin, model, eye, m->vertices[0], 0, 0, 0);
    assert(gpu_skin_find(&m->c, m->vertices[0]));
    vita2d_start_drawing();
    vita2d_set_clear_color(RGBA8(255, 0, 255, 255));
    vita2d_clear_screen();
    clear_depth_reverse_z(s, ctx);
    set_depth(ctx, SCE_GXM_DEPTH_FUNC_GREATER_EQUAL, 1);
    sceGxmSetCullMode(ctx, SCE_GXM_CULL_NONE);
    s->trinity_fast_off = !fast;
    s->character_material_time = time;
    draw_character_rgb(s, ctx, &m->c, &m->tex, m->indices, m->vertices[0], matrix, 0, 0, body,
                       (const float[3]){.9f, .8f, .7f}, st, 0);
    sceGxmEndScene(ctx, NULL, NULL);
    port_present();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glReadPixels(viewport[0] + (viewport[2] - W) / 2, viewport[1] + (viewport[3] - H) / 2, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    assert(glGetError() == GL_NO_ERROR);
}

static int background(const uint8_t *p) { return p[0] == 255 && !p[1] && p[2] == 255; }

static Difference compare(const uint8_t *a, const uint8_t *b) {
    Difference d = {0};
    for (unsigned i = 0; i < W * H; i++) {
        const uint8_t *p = a + 4 * i, *q = b + 4 * i;
        if (background(p) && background(q)) continue;
        d.covered++;
        if (background(p) != background(q)) { d.edge++; continue; }
        unsigned worst = 0;
        for (int k = 0; k < 3; k++) worst = (unsigned)abs(p[k] - q[k]) > worst ? (unsigned)abs(p[k] - q[k]) : worst;
        d.wrong += worst > 3;
        d.worst = worst > d.worst ? worst : d.worst;
        d.sum += worst;
    }
    return d;
}

static void check_model(Scene *s, SceneModel *slot, const char *file, const char *clip, uint32_t body) {
    char path[512];
    snprintf(path, sizeof(path), "%s/stages/colo/%s", MN9_ASSET_DIR, file);
    assert(!load_model(slot, path, "Trinity shader test"));
    /* Every section with a Trinity material has a dedicated program in the shipped models. */
    for (uint32_t k = 0; k < slot->c.section_count; k++) {
        const CharSection *cs = &slot->c.sections[k];
        assert(!cs->trinity.kind == !cs->trinity_fast && cs->solid <= cs->count && cs->solid % 3 == 0);
        if (cs->trinity.kind) assert(s->fp_trinity_fast[cs->trinity_fast - 1]);
    }
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (uint32_t v = 0; v < slot->c.vertex_count; v++)
        for (int k = 0; k < 3; k++) lo[k] = fminf(lo[k], slot->c.vertices[v].pos[k]), hi[k] = fmaxf(hi[k], slot->c.vertices[v].pos[k]);
    float center[3], radius = 0;
    for (int k = 0; k < 3; k++) center[k] = (lo[k] + hi[k]) / 2, radius = fmaxf(radius, (hi[k] - lo[k]) / 2);
    static uint8_t general[W * H * 4], fast[W * H * 4];
    for (int angle = 0; angle < 4; angle++) {
        const float a = .3f + angle * 1.5707963f, ca = cosf(a), sa = sinf(a), k = .8f / radius;
        const float eye[3] = {center[0] - 4 * radius * ca, center[1] - 4 * radius * sa, center[2]};
        /* Orthographic, row vectors, reverse Z: the nearest point has the largest depth. */
        const float x[3] = {-sa * k * H / VIEW_W, ca * k * H / VIEW_W, 0}, y[3] = {0, 0, k * H / VIEW_H};
        const float z[3] = {-ca * k * .4f, -sa * k * .4f, 0};
        float m[16] = {0};
        for (int i = 0; i < 3; i++) {
            m[i * 4] = x[i], m[i * 4 + 1] = y[i], m[i * 4 + 2] = z[i];
            m[12] -= center[i] * x[i], m[13] -= center[i] * y[i], m[14] -= center[i] * z[i];
        }
        m[14] += .5f;
        m[15] = 1;
        const float time = 3.7f + 41.3f * angle;
        FrameStats old = {0}, now = {0};
        picture(s, slot, clip, time, eye, m, 0, body, general, &old);
        picture(s, slot, clip, time, eye, m, 1, body, fast, &now);
        const Difference d = compare(general, fast);
        printf("%s view %d: %u pixels, %u edge, %u off by > 3 (worst %u, mean %.3f), draws %u -> %u\n", file, angle, d.covered,
               d.edge, d.wrong, d.worst, d.sum / (d.covered ? d.covered : 1), old.draws, now.draws);
        assert(old.triangles == now.triangles && now.draws >= old.draws);
        assert(d.covered > W * H / 50);
        assert(d.edge * 500 <= d.covered && d.wrong * 200 <= d.covered && d.sum <= .5 * d.covered);
    }
}

/* Trinity's flowers: solid while closed, dissolving as they open, and gone at the end. */
static void check_petals(Scene *s, SceneModel *slot, const char *file, const char *clip) {
    char path[512];
    snprintf(path, sizeof(path), "%s/stages/colo/%s", MN9_ASSET_DIR, file);
    assert(!load_model(slot, path, "Trinity petal test"));
    if (slot->c.sections[0].trinity.kind != CHAR_TRINITY_PETAL) {
        printf("%s: exported before the petal material, skipped\n", file);
        return;
    }
    static uint8_t pixels[W * H * 4];
    static BossBs05 boss;
    boss.trinity = 1;
    s->trinity_material_boss = &boss;
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, center[3], radius = 0;
    for (uint32_t v = 0; v < slot->c.vertex_count; v++)
        for (int k = 0; k < 3; k++) lo[k] = fminf(lo[k], slot->c.vertices[v].pos[k]), hi[k] = fmaxf(hi[k], slot->c.vertices[v].pos[k]);
    for (int k = 0; k < 3; k++) center[k] = (lo[k] + hi[k]) / 2, radius = fmaxf(radius, (hi[k] - lo[k]) / 2);
    const float eye[3] = {center[0] - 4 * radius, center[1], center[2]}, k = .8f / radius;
    const float m[16] = {0, 0, -k * .4f, 0, k * H / VIEW_W, 0, 0, 0, 0, k * H / VIEW_H, 0, 0,
                         -center[1] * k * H / VIEW_W, -center[2] * k * H / VIEW_H, .5f + center[0] * k * .4f, 1};
    unsigned covered[5];
    for (int stage = 0; stage < 5; stage++) {
        boss.d13.worm_appearance_t = stage * .25f * BS13_WORM_BUD_TIME;
        boss.d13.phase_t = BS13_TRINITY_OPEN + stage * .25f * BS13_TRINITY_OPEN_TIME;
        FrameStats st = {0};
        picture(s, slot, clip, 3.7f, eye, m, 1, CHAR_BODY_NORMAL, pixels, &st);
        double sum[3] = {0};
        covered[stage] = 0;
        for (unsigned i = 0; i < W * H; i++) {
            if (background(pixels + 4 * i)) continue;
            covered[stage]++;
            for (int c = 0; c < 3; c++) sum[c] += pixels[4 * i + c];
        }
        const double n = covered[stage] ? covered[stage] : 1;
        printf("%s %d%% open: %u pixels, average %.0f %.0f %.0f\n", file, stage * 25, covered[stage], sum[0] / n, sum[1] / n,
               sum[2] / n);
        if (!stage) assert(sum[0] > 1.3 * sum[1] && sum[0] > sum[2]);
    }
    assert(covered[0] > W * H / 50 && covered[2] < covered[0] && covered[3] <= covered[2] && !covered[4]);
    s->trinity_material_boss = NULL;
}

int main(void) {
    assert(vita2d_init_advanced_with_msaa(VITA2D_POOL, SCE_GXM_MULTISAMPLE_NONE) >= 0);
    static Scene scene;
    assert(!create_programs(&scene, NULL));
    assert(!scene_misc_init(&scene));
    assert(scene.vp_skin && scene.fp_trinity[1][0]);
    create_trinity_fast_programs(&scene, vita2d_get_shader_patcher());
    assert(scene.vp_trinity && scene.skin_fp_char_solid);
    for (int k = 0; k < TRINITY_FAST_PROGRAMS; k++) assert(scene.fp_trinity_fast[k]);
    check_model(&scene, &scene.bs10, "bs13a.bin", "Bs13A_Stay", CHAR_BODY_NORMAL);
    check_model(&scene, &scene.highway_cuts[0], "bs13b.bin", "F_Bs13B_Stay5_F", CHAR_BODY_NORMAL | 31u << CHAR_SEGMENT_SHIFT | 1u << 28);
    create_trinity_material(&scene, vita2d_get_shader_patcher(), scene.shaders.petal_fragment, &scene.petal_params,
                            &scene.petal_tint, scene.fp_petal);
    assert(scene.fp_petal[0][0] && scene.fp_petal[0][1] && scene.fp_petal[1][0] && scene.fp_petal[1][1]);
    check_petals(&scene, &scene.highway_cuts[3], "bs13bud.bin", "Bs13C_BudClose");
    check_petals(&scene, &scene.highway_cuts[5], "bs13wbud.bin", "Bs13B_BudClose");
    puts("Trinity's dedicated materials match the general program");
    return 0;
}
