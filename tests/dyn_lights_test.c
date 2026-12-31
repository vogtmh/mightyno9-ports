/* Projectile lights (src/dyn_lights.h) and Ray's independent Dynatron bit mesh emissive. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "character.h"
#include "dyn_lights.h"
#include "street_lights.h"
#include "prison_visuals.h"

/* light_sphere_rect contains every projected point of the sphere and is smaller than the box corners' rectangle. */
static void sphere_rect(void) {
    Camera cam = {.pos = {-2100, 0, 400}, .pitch = -0.1f};
    View view;
    camera_view(&cam, &view);
    const float centres[][3] = {{0, 0, 300}, {0, 900, -200}, {300, -1200, 600}, {-400, 400, 0}};
    for (int c = 0; c < 4; c++) {
        const float r = 600.0f;
        int rect[4], box[4];
        const float lo[3] = {centres[c][0] - r, centres[c][1] - r, centres[c][2] - r};
        const float hi[3] = {centres[c][0] + r, centres[c][1] + r, centres[c][2] + r};
        assert(light_sphere_rect(centres[c], r, &view, &cam, rect) && light_box_rect(lo, hi, &view, &cam, box));
        assert((rect[2] - rect[0]) * (rect[3] - rect[1]) < (box[2] - box[0]) * (box[3] - box[1]));
        for (int i = 0; i < 2000; i++) {
            const float u = (i % 50) / 49.0f * 6.2831853f, w = (i / 50) / 39.0f * 3.1415927f - 1.5707963f;
            const float p[3] = {centres[c][0] + r * cosf(w) * cosf(u), centres[c][1] + r * cosf(w) * sinf(u),
                                centres[c][2] + r * sinf(w)};
            const float d[3] = {p[0] - cam.pos[0], p[1] - cam.pos[1], p[2] - cam.pos[2]};
            const float z = d[0] * view.forward[0] + d[1] * view.forward[1] + d[2] * view.forward[2];
            const float x = (d[0] * view.right[0] + d[1] * view.right[1] + d[2] * view.right[2]) * VIEW_SX / z;
            const float y = (d[0] * view.up[0] + d[1] * view.up[1] + d[2] * view.up[2]) * VIEW_SY / z;
            const float px = (x * 0.5f + 0.5f) * VIEW_W, py = (0.5f - y * 0.5f) * VIEW_H;
            if (px < 0 || px > VIEW_W - 1 || py < 0 || py > VIEW_H - 1) continue;
            assert(px >= rect[0] - 1 && px <= rect[2] + 1 && py >= rect[1] - 1 && py <= rect[3] + 1);
        }
    }
    const float behind[3] = {-2500, 0, 400};
    int rect[4];
    assert(!light_sphere_rect(behind, 100.0f, &view, &cam, rect));
    const float around[3] = {-2100, 0, 400};
    assert(light_sphere_rect(around, 600.0f, &view, &cam, rect) && rect[0] == 0 && rect[2] == VIEW_W - 1);
}

/* Screen passes: each light shades every column of its rectangle once (never twice), at most four lights per pass, columns
   on 32-pixel tiles, and a lone screen-wide light is one pass. */
static void check_passes(const DynLights *d, const int rects[][4], const int *on, const DynPass *p, int n) {
    for (int i = 0; i < n; i++)
        assert(p[i].count >= 1 && p[i].count <= DYN_LIGHTS_PER_PASS && p[i].rect[0] <= p[i].rect[2]);
    for (int l = 0; l < d->count; l++)
        for (int x = 0; x < VIEW_W; x++) {
            int hits = 0;
            for (int i = 0; i < n; i++)
                for (int k = 0; k < p[i].count; k++)
                    if (p[i].ids[k] == l && x >= p[i].rect[0] && x <= p[i].rect[2]) {
                        assert(rects[l][1] >= p[i].rect[1] && rects[l][3] <= p[i].rect[3]);
                        hits++;
                    }
            /* Once inside its rectangle; a pass may reach past it (zero light there) but never twice. */
            assert(hits <= 1 && hits >= (on[l] && x >= rects[l][0] && x <= rects[l][2]));
        }
}

static void screen_passes(void) {
    DynLights d = {.count = 1};
    d.lights[0] = (DynLight){{0, 0, 0}, 1024, {1, 1, 1}};
    int rects[DYN_LIGHTS_MAX][4] = {{0, 0, VIEW_W - 1, VIEW_H - 1}}, on[DYN_LIGHTS_MAX] = {1};
    DynPass p[DYN_PASSES_MAX];
    int n = dyn_lights_passes(&d, (const int (*)[4])rects, on, VIEW_W, p);
    assert(n == 1 && p[0].count == 1 && p[0].rect[0] == 0 && p[0].rect[2] == VIEW_W - 1);
    check_passes(&d, (const int (*)[4])rects, on, p, n);
    /* Zk18's marble over the whole screen plus seven small lights spread along it: 8 lights used to mean two
       screen-wide passes; now every column has one pass with the marble and its local lights. */
    d.count = 8;
    for (int i = 1; i < 8; i++) {
        d.lights[i] = (DynLight){{0, -900.0f + 260.0f * (float)i, 0}, 300, {0.1f, 0.1f, 0.1f}};
        const int cx = 40 + 130 * (i - 1);
        rects[i][0] = cx - 60, rects[i][1] = 200, rects[i][2] = cx + 60, rects[i][3] = 400;
        on[i] = 1;
    }
    n = dyn_lights_passes(&d, (const int (*)[4])rects, on, VIEW_W, p);
    check_passes(&d, (const int (*)[4])rects, on, p, n);
    long area = 0;
    for (int i = 0; i < n; i++) area += (long)(p[i].rect[2] - p[i].rect[0] + 1) * (p[i].rect[3] - p[i].rect[1] + 1);
    assert(area == (long)VIEW_W * VIEW_H);
    /* Pseudo-random rectangles (some off screen) keep the exactly-once rule. */
    unsigned seed = 12345;
    for (int t = 0; t < 200; t++) {
        d.count = 1 + (int)(seed % DYN_LIGHTS_MAX);
        for (int i = 0; i < d.count; i++) {
            d.lights[i] = (DynLight){{0, (float)((seed = seed * 1103515245u + 12345u) >> 16) * 0.1f, 0}, 300, {1, 1, 1}};
            const int a = (int)((seed = seed * 1103515245u + 12345u) >> 16) % VIEW_W;
            const int b = (int)((seed = seed * 1103515245u + 12345u) >> 16) % VIEW_W;
            rects[i][0] = a < b ? a : b, rects[i][2] = a < b ? b : a, rects[i][1] = 0, rects[i][3] = VIEW_H - 1;
            on[i] = (seed >> 20) % 5 != 0;
        }
        n = dyn_lights_passes(&d, (const int (*)[4])rects, on, VIEW_W, p);
        assert(n <= DYN_PASSES_MAX);
        check_passes(&d, (const int (*)[4])rects, on, p, n);
    }
}

static void prison_elevator(void) {
    PrisonVisuals v = {.ready = 1};
    for (int i = 0; i < 12; i++)
        v.lights[i] = i < 6
            ? (PrisonLight){{0, 1000 + i * 50.0f, 500}, 300, 5, {255, 0, 0}}
            : (PrisonLight){{200 + (i - 6) * 80.0f, 34600 + (i - 6) * 300.0f, 1105},
                            1100, .5f, {201, 209, 177}};
    LevelMover mover = {.name = "CallElevator", .location = {0, 35000, 640}};
    LevelMoverState state = {.offset = {0, 0, -4710}};
    Level level = {.movers = &mover, .mover_count = 1, .mover_state = &state};
    const float cam[3] = {-1900, 35350, -3700};
    DynLights seed = {.count = 1, .projectiles = 1};
    seed.lights[0] = dyn_light_at(cam, &DYN_BUSTER, 1);
    for (int rotated = 0; rotated < 2; rotated++) {
        state.roll = rotated ? .13f : 0;
        state.pitch = rotated ? .15f : 0;
        DynLights native = seed, broad = seed;
        prison_visuals_lights(&v, &native, &level, 0, cam, 0);
        prison_visuals_lights(&v, &broad, &level, 0, cam, 1);
        assert(native.count == 7 && broad.count == 2 && broad.projectiles == 1);
        assert(!memcmp(&broad.lights[0], &seed.lights[0], sizeof(DynLight)));
        for (int k = 0; k < 3; k++) {
            float mean = 0, energy = 0;
            for (int i = 1; i < native.count; i++) {
                mean += native.lights[i].pos[k] / 6;
                energy += native.lights[i].color[k];
            }
            assert(fabsf(broad.lights[1].pos[k] - mean) < .05f);
            assert(broad.lights[1].color[k] > 0 && broad.lights[1].color[k] < energy);
        }
        assert(broad.lights[1].color[1] > broad.lights[1].color[0] &&
               broad.lights[1].color[0] > broad.lights[1].color[2]);
        const float floor[3] = {0, 35350, -4070};
        float distance2 = 0;
        for (int k = 0; k < 3; k++) {
            const float delta = floor[k] - broad.lights[1].pos[k];
            distance2 += delta * delta;
        }
        assert(distance2 < broad.lights[1].radius * broad.lights[1].radius);
        const int rects[DYN_LIGHTS_MAX][4] = {{0}, {0, 0, VIEW_W - 1, VIEW_H - 1}};
        const int on[DYN_LIGHTS_MAX] = {0, 1};
        DynPass passes[DYN_PASSES_MAX];
        assert(dyn_lights_passes(&broad, rects, on, VIEW_W, passes) == 1 && passes[0].count == 1);
    }
    state = (LevelMoverState){0};
    DynLights native = seed, broad = seed;
    prison_visuals_lights(&v, &native, &level, 1, cam, 0);
    prison_visuals_lights(&v, &broad, &level, 1, cam, 1);
    assert(native.count == 7 && broad.count == 2 && prison_elevator_near(&level, cam));  /* also before it is lowered */
    const float hall[3] = {-1900, 30000, 800};
    assert(!prison_elevator_near(&level, hall));
    state.offset[2] = -4710;
    const float corridor[3] = {-1000, 1100, 500};
    native = seed;
    broad = seed;
    prison_visuals_lights(&v, &native, &level, 1, corridor, 0);
    prison_visuals_lights(&v, &broad, &level, 1, corridor, 1);
    assert(native.count == 7 && broad.count == native.count);
    assert(!memcmp(native.lights, broad.lights, native.count * sizeof(DynLight)));
}

static int ray_bit_mask_varies(const LevelTexture *mask) {
    assert(mask->format == TEX_DXT5 && mask->width == 256 && mask->height == 256);
    const size_t bytes = level_mip_size(mask->format, mask->width, mask->height);
    assert(mask->size >= bytes);
    int first = -1;
    for (size_t block = 0; block < bytes; block += 16) {
        const uint8_t *p = mask->data + block;
        const int a = p[0], b = p[1];
        int alpha[8] = {a, b, 0, 0, 0, 0, 0, 255};
        const int steps = a > b ? 7 : 5;
        for (int j = 1; j < steps; j++) alpha[j + 1] = ((steps - j) * a + j * b) / steps;
        uint64_t selectors = 0;
        for (int j = 0; j < 6; j++) selectors |= (uint64_t)p[2 + j] << (8 * j);
        for (int texel = 0; texel < 16; texel++, selectors >>= 3) {
            const int value = alpha[selectors & 7];
            if (first < 0) first = value;
            if (first != value) return 1;
        }
    }
    return 0;
}

static void ray_bit_emissive(const char *path) {
    Character bit;
    char error[256];
    const int loaded = character_load(&bit, path, error, sizeof(error));
    if (loaded) fprintf(stderr, "%s\n", error);
    assert(loaded == 0 && !bit.unlit);
    unsigned emissive = 0;
    for (uint32_t i = 0; i < bit.section_count; i++) {
        const CharSection *s = &bit.sections[i];
        if (!(s->flags & CHAR_PHOTON_MASK)) continue;
        assert(s->count && character_section_visible(s, 0, CHAR_BODY_NORMAL));
        assert(!(s->flags & (BATCH_MASKED | BATCH_BLENDED)));
        assert((uint32_t)s->diffuse < bit.texture_count && (uint32_t)s->dash < bit.texture_count &&
               (uint32_t)s->shade < bit.texture_count);
        assert(s->diffuse != s->dash && s->diffuse != s->shade && s->dash != s->shade);
        const LevelTexture *base = &bit.textures[s->diffuse], *mask = &bit.textures[s->dash];
        assert(base->format == TEX_RGBA8 && base->width == 256 && base->height == 256);
        const size_t base_bytes = level_mip_size(base->format, base->width, base->height);
        assert(base->size >= base_bytes);
        for (size_t p = 3; p < base_bytes; p += 4) assert(base->data[p] == 255);
        assert(ray_bit_mask_varies(mask));
        const LevelTexture *shade = &bit.textures[s->shade];
        assert(shade->format == TEX_RGBA8 && shade->width == 1 && shade->height == 1 && shade->size == 4);
        assert(!memcmp(shade->data, (const uint8_t[]){128, 128, 128, 0}, 4));
        assert(s->rim[0] == 0 && s->rim[1] == 0 && s->rim[2] == 0);
        assert(fabsf(s->pulse[0] - 0.5f) < 1e-5f && fabsf(s->pulse[1] - 5.0f / 9.0f) < 1e-5f);
        /* Cooked ph_color multiplied by Ph_power * Flash_Power * Ph_Min/Max (mean, peak, trough). */
        const float color[3] = {0.0449877977f, 0.8012942076f, 1};
        const float time[] = {0, 0.5f, 1.5f}, gain[] = {2.25f, 3.5f, 1.0f};
        for (int j = 0; j < 3; j++) {
            float rgb[3];
            character_photon(s, time[j], rgb);
            for (int k = 0; k < 3; k++) assert(fabsf(rgb[k] - color[k] * gain[j]) < 1e-5f);
        }
        emissive++;
    }
    assert(emissive != 0);
    character_free(&bit);
}

static void ray_battalion_no_buster_lighting(void) {
    Player p = {.character = PLAYER_RAY, .weapon = PLAYER_WEAPON_BUSTER}; /* Switched after firing. */
    const float camera[3] = {-600.0f, 0, 0};
    DynLights d;
    dyn_lights_reset(&d);
    p.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .ray = PLAYER_WEAPON_BATTALION};
    dyn_lights_update(&d, &p, NULL, camera, 1.0f / 60);
    assert(!d.count && !d.flash_count);
    p.shots[0].active = 0;
    p.event_count = 2;
    p.events[0] = (PlayerEvent){PEV_SHOT_HIT, 0, {0, 0, 0}};
    p.events[1] = (PlayerEvent){PEV_SHOT_PIERCE, 0, {0, 400, 0}};
    dyn_lights_update(&d, &p, NULL, camera, 1.0f / 60);
    assert(!d.count && !d.flash_count);
}

int main(int argc, char **argv) {
    assert(argc == 1 || argc == 2);
    if (argc == 2) {
        ray_bit_emissive(argv[1]);
        puts("ray dynatron bit emissive: ok");
        return 0;
    }
    ray_battalion_no_buster_lighting();
    sphere_rect();
    screen_passes();
    prison_elevator();
    static Player p;
    static Enemies s;
    static DynLights d;
    const float cam[3] = {-2000, 0, 300};
    dyn_lights_reset(&d);
    /* A flying buster shot: (255,200,0), widened/brightened from the original Radius 600 / Brightness 0.1. */
    p.shots[0] = (Shot){.active = 1, .kind = SHOT_BUSTER, .pos = {0, 100, 50}};
    p.shots[1] = (Shot){.active = 1, .kind = SHOT_BLAST, .pos = {0, 200, 50}};
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    assert(d.count == 1 && d.lights[0].radius == 750.0f && d.lights[0].pos[1] == 100.0f);
    assert(fabsf(d.lights[0].color[0] - 0.14f) < 1e-5f && fabsf(d.lights[0].color[1] - 0.14f * powf(200 / 255.0f, 2.2f)) < 1e-5f);
    assert(d.lights[0].color[2] == 0.0f);
    /* Rapid fire: every buster shot carries its light; the DYN_PROJECTILE_LIGHTS nearest to the camera stay. */
    p.shots[0].life = 0.7f;
    p.shots[4] = (Shot){.active = 1, .kind = SHOT_BUSTER, .pos = {0, 500, 50}, .life = 0.5f};
    p.shots[5] = (Shot){.active = 1, .kind = SHOT_BUSTER, .pos = {0, 900, 50}, .life = 0.3f};
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    assert(d.count == 1 && d.projectiles == 1 && d.lights[0].pos[1] == 100.0f);
    p.shots[0].active = 0;
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    assert(d.count == 1 && d.lights[0].pos[1] == 500.0f);
    p.shots[0].active = 1;
    p.shots[4].active = p.shots[5].active = 0;
    /* Battalion's bullet: MN9Shell_Spw05Buster_Light (155,255,155) at 0.2; exploding flashes like a missile. */
    p.shots[2] = (Shot){.active = 1, .kind = SHOT_STICKY, .pos = {0, 1500, 50}};
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    assert(d.count == 1 && d.lights[0].pos[1] == 100.0f);
    p.shots[0].active = 0;
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    assert(d.count == 1 && fabsf(d.lights[0].color[1] - 0.2f) < 1e-5f && d.lights[0].pos[1] == 1500.0f);
    p.shots[2].sticky_cloaked = 1;
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    assert(d.count == 0);
    p.shots[2].sticky_cloaked = 0;
    p.shots[0].active = 1;
    p.shots[2].kind = SHOT_BLAST;
    p.event_count = 1;
    p.events[0] = (PlayerEvent){PEV_SHOT_EXPLODE, 2, {0, 150, 50}};
    dyn_lights_update(&d, &p, &s, cam, 0.0f);
    p.event_count = 0;
    p.shots[2].active = 0;
    dyn_lights_update(&d, &p, &s, cam, 0.1f);
    /* The flash burns 50 from the flying buster shot: the shot's own light is dropped while it lasts. */
    assert(d.count == 1 && fabsf(d.lights[0].radius - 1000.0f) < 1e-2f);
    p.shots[0].pos[1] = 1200.0f;
    dyn_lights_update(&d, &p, &s, cam, 0.0f);
    assert(d.count == 1 && fabsf(d.lights[0].radius - 1000.0f) < 1e-2f);
    p.shots[0].pos[1] = 100.0f;
    dyn_lights_update(&d, &p, &s, cam, 0.2f);
    assert(d.count == 1 && d.flash_count == 0);
    /* It hits: MN9ExplosionLight_Normal peaks at 0.1 s (Radius 800, Brightness 0.2) and is gone after 0.26 s. */
    p.shots[0].active = 0;
    p.event_count = 1;
    p.events[0] = (PlayerEvent){PEV_SHOT_HIT, 0, {0, 300, 50}};
    dyn_lights_update(&d, &p, &s, cam, 0.0f);
    p.event_count = 0;
    assert(d.flash_count == 1 && d.count == 1 && fabsf(d.lights[0].radius - 600.0f) < 1e-3f);
    dyn_lights_update(&d, &p, &s, cam, 0.1f);
    assert(d.count == 1 && fabsf(d.lights[0].radius - 800.0f) < 1e-2f && fabsf(d.lights[0].color[0] - 0.2f) < 1e-4f);
    /* The next shot hits close by: the burning flash restarts there instead of stacking a second light. */
    p.event_count = 1;
    p.events[0] = (PlayerEvent){PEV_SHOT_HIT, 0, {0, 400, 80}};
    dyn_lights_update(&d, &p, &s, cam, 0.0f);
    p.event_count = 0;
    assert(d.flash_count == 1 && d.count == 1 && d.lights[0].pos[1] == 400.0f && fabsf(d.lights[0].radius - 600.0f) < 1e-3f);
    dyn_lights_update(&d, &p, &s, cam, 0.1f);
    dyn_lights_update(&d, &p, &s, cam, 0.13f);
    assert(d.count == 1 && d.lights[0].radius < 600.0f);
    dyn_lights_update(&d, &p, &s, cam, 0.05f);
    assert(d.count == 0 && d.flash_count == 0);
    /* Enemy shots: normal bullets yellow, homing missiles MN9Shell_Missile_Light (Brightness 0.3); Zk18 sparks dark. */
    for (int i = 0; i < 12; i++) {
        EnemyBullet *b = &s.bullets[i];
        *b = (EnemyBullet){.active = 1, .pos = {0, 1000.0f + 1000.0f * i, 0}};
        if (i == 0) b->homing = 2.0f;
        if (i == 1) b->fx_kind = BULLET_FX_ZK18;
    }
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    /* Only the DYN_PROJECTILE_LIGHTS nearest to the camera along the stage. */
    assert(d.count == DYN_PROJECTILE_LIGHTS);
    float farthest = 0.0f;
    int missile = 0, spark = 0;
    for (int i = 0; i < d.count; i++) {
        farthest = fmaxf(farthest, d.lights[i].pos[1]);
        missile |= fabsf(d.lights[i].color[2] - 0.3f * powf(255 / 255.0f, 2.2f)) < 1e-4f;
        spark |= d.lights[i].pos[1] == 2000.0f;
    }
    assert(farthest == 1000.0f && missile && !spark);
    /* A missile hit flashes with MN9ExplosionLight_Missile (Radius 1000 at 0.1 s). */
    s.bullets[0].active = 0;
    s.event_count = 1;
    s.events[0] = (EnemyEvent){EEV_BULLET_HIT, -1, 0, {0, 900, 0}, 0, s.bullets[0].fx_kind, {0, 0}};
    memset(s.bullets + 1, 0, sizeof(s.bullets) - sizeof(s.bullets[0]));
    dyn_lights_update(&d, &p, &s, cam, 0.0f);
    s.event_count = 0;
    dyn_lights_update(&d, &p, &s, cam, 0.1f);
    assert(d.count == 1 && fabsf(d.lights[0].radius - 1000.0f) < 1e-2f);
    /* Normal bullets near the burning flash go dark; one farther away keeps its light. */
    s.bullets[1] = (EnemyBullet){.active = 1, .pos = {0, 1500, 0}};
    s.bullets[2] = (EnemyBullet){.active = 1, .pos = {0, 2500, 0}};
    dyn_lights_update(&d, &p, &s, cam, 0.0f);
    assert(d.count == 1 && fabsf(d.lights[0].radius - 1000.0f) < 1e-2f);
    s.bullets[1].active = s.bullets[2].active = 0;
    dyn_lights_update(&d, &p, &s, cam, 0.2f);
    /* A Zk01 burst (five bullets 120 apart): lights within half a radius merge, the total light is kept. */
    for (int i = 0; i < 5; i++) s.bullets[i] = (EnemyBullet){.active = 1, .pos = {0, 3000.0f + 120.0f * i, 0}};
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    {
        float total = 0.0f, lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < d.count; i++) {
            total += d.lights[i].color[0];
            lo = fminf(lo, d.lights[i].pos[1]);
            hi = fmaxf(hi, d.lights[i].pos[1]);
        }
        assert(d.count == 1 && total > 0.4f - 1e-4f && lo >= 3000.0f && hi <= 3480.0f);
        /* The stage's own lights (Prison) come after the projectile lights and do not merge with them. */
        const int projectiles = d.projectiles;
        dyn_lights_offer(&d, (DynLight){{0, 3000, 0}, 500, {1, 1, 1}}, cam);
        assert(projectiles == d.count - 1 && d.lights[projectiles].color[0] == 1.0f);
    }
    memset(s.bullets, 0, sizeof(s.bullets));
    /* Dynatron's bit: dark in flight and when it sticks; once the host is weakened, its WeakenEffectColor at 0.2. */
    p.shots[3] = (Shot){.active = 1, .kind = SHOT_BIT, .pos = {0, 400, 50}};
    dyn_lights_update(&d, &p, &s, cam, 0.2f);
    assert(d.count == 0 && d.flash_count == 0);
    s.count = 1;
    s.e[0] = (Enemy){.alive = 1, .active = 1, .type = ENEMY_ZK01};
    p.shots[3].stuck = 1;
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    assert(d.count == 0);
    s.e[0].weak = 1;
    dyn_lights_update(&d, &p, &s, cam, 1.0f / 60);
    float weak[3];
    enemy_weaken_effect_color(ENEMY_ZK01, weak);
    assert(d.count == 1 && d.lights[0].radius == 600.0f);
    for (int k = 0; k < 3; k++)
        assert(fabsf(d.lights[0].color[k] - 0.2f * powf(roundf(weak[k] * 255.0f) / 255.0f, 2.2f)) < 1e-5f);
    /* Ray's bit lights up when it opens, goes dark on a wall or an unweakened host, then uses the host's color. */
    p.shots[3].ray = PLAYER_WEAPON_DYNA;
    p.shots[3].stuck = 0;
    p.shots[3].time = PLAYER_RAY_BIT_OPEN_DELAY - 0.001f;
    dyn_lights_update(&d, &p, &s, cam, 0);
    assert(d.count == 0);
    p.shots[3].time = PLAYER_RAY_BIT_OPEN_DELAY;
    dyn_lights_update(&d, &p, &s, cam, 0);
    assert(d.count == 1 && d.lights[0].radius == 600.0f && d.lights[0].pos[1] == 400.0f);
    assert(fabsf(d.lights[0].color[2] - 0.1f) < 1e-5f && d.lights[0].color[0] == d.lights[0].color[1]);
    p.shots[3].stuck = -1;
    dyn_lights_update(&d, &p, &s, cam, 0);
    assert(d.count == 0);
    p.shots[3].stuck = 1;
    s.e[0].weak = 0;
    dyn_lights_update(&d, &p, &s, cam, 0);
    assert(d.count == 0);
    s.e[0].weak = 1;
    dyn_lights_update(&d, &p, &s, cam, 0);
    assert(d.count == 1 && fabsf(d.lights[0].color[0] - 0.2f * dyn_srgb(roundf(weak[0] * 255.0f))) < 1e-5f);
    /* One pass: up to four lights ordered along the stage, relative to the first, unused slots black. */
    DynLights g = {.count = 3};
    g.lights[0] = (DynLight){{0, 900, 10}, 600, {1, 0, 0}};
    g.lights[1] = (DynLight){{0, 100, 20}, 500, {0, 1, 0}};
    g.lights[2] = (DynLight){{0, 400, 30}, 800, {0, 0, 1}};
    int order[DYN_LIGHTS_MAX];
    dyn_lights_order(&g, order);
    assert(order[0] == 1 && order[1] == 2 && order[2] == 0);
    float origin[3], light[DYN_LIGHTS_PER_PASS][4], color[DYN_LIGHTS_PER_PASS][4];
    dyn_light_group(&g, order, 3, origin, light, color);
    assert(origin[1] == 100.0f && light[0][1] == 0.0f && light[1][1] == 300.0f && light[2][2] == -10.0f);
    assert(fabsf(light[2][3] - 1.0f / 360000.0f) < 1e-12f && color[1][2] == 1.0f && color[3][0] == 0.0f);
    /* Chunks: a 200-triangle batch strung along Y in reversed order. Its full 64-triangle chunks are sorted along Y with
       their triangles in the authored order (vertex cache), the 8-triangle tail stays last; drawn only near a light. */
    {
        static LevelVertex verts[600];
        static uint16_t idx[600];
        LevelBatch batch = {.lightmap = 0, .vertex_count = 600, .index_count = 600};
        for (int t = 0; t < 200; t++)
            for (int j = 0; j < 3; j++) {
                verts[3 * t + j].pos[1] = (float)(199 - t) * 100.0f + (float)j * 10.0f;
                idx[3 * t + j] = (uint16_t)(3 * t + j);
            }
        Level lv = {.batch_count = 1, .batches = &batch, .vertices = verts, .index_count = 600};
        DynChunks c;
        assert(dyn_chunks_build(&c, &lv, idx) == 0 && c.first[1] == 4);
        /* Chunk order 128-191 (Y 7100..800), 64-127, 0-63, 192-199 (Y 700..0). */
        for (int t = 0; t < 200; t++) {
            const int authored = t < 64 ? 128 + t : t < 128 ? t : t < 192 ? t - 128 : t;
            for (int j = 0; j < 3; j++) assert(idx[3 * t + j] == 3 * authored + j);
        }
        DynLights l = {.count = 1};
        const int ids[1] = {0};
        DynRun r[DYN_RUNS_MAX];
        l.lights[0] = (DynLight){{0, 10000, 0}, 50, {1, 1, 1}};  /* the second chunk only */
        assert(dyn_chunk_runs(&c, &lv, 0, &l, ids, 1, r) == 1 && r[0].first == 64 * 3 && r[0].count == 64 * 3);
        l.lights[0] = (DynLight){{0, 9500, 0}, 3500, {1, 1, 1}};
        assert(dyn_chunk_runs(&c, &lv, 0, &l, ids, 1, r) == 1 && r[0].first == 0 && r[0].count == 128 * 3);
        l.lights[0] = (DynLight){{0, 300, 0}, 100, {1, 1, 1}};
        assert(dyn_chunk_runs(&c, &lv, 0, &l, ids, 1, r) == 1 && r[0].first == 192 * 3 && r[0].count == 8 * 3);
        l.lights[0] = (DynLight){{0, -500, 0}, 400, {1, 1, 1}};
        assert(dyn_chunk_runs(&c, &lv, 0, &l, ids, 1, r) == 0);
        /* A wall 2000 behind the plane (authored triangles 0-63) is its own band, sorted after the near chunks: a light
           on the plane in front of it skips it. */
        for (int t = 0; t < 200; t++)
            for (int j = 0; j < 3; j++) verts[3 * t + j].pos[0] = t < 64 ? 2000.0f : 0.0f;
        for (int t = 0; t < 600; t++) idx[t] = (uint16_t)t;
        dyn_chunks_free(&c);
        assert(dyn_chunks_build(&c, &lv, idx) == 0 && c.first[1] == 4);
        for (int t = 0; t < 200; t++) assert(verts[idx[3 * t]].pos[0] == (t >= 128 && t < 192 ? 2000.0f : 0.0f));
        l.lights[0] = (DynLight){{0, 15000, 0}, 300, {1, 1, 1}};
        assert(dyn_chunk_runs(&c, &lv, 0, &l, ids, 1, r) == 0);
        /* Lit chunks 0 and 2 with a one-chunk gap share one draw; no chunks = the whole batch. */
        DynLights two = {.count = 2};
        two.lights[0] = (DynLight){{0, 4000, 0}, 200, {1, 1, 1}};
        two.lights[1] = (DynLight){{2000, 15000, 0}, 200, {1, 1, 1}};
        const int both[2] = {0, 1};
        assert(dyn_chunk_runs(&c, &lv, 0, &two, both, 1, r) == 1 && r[0].first == 0 && r[0].count == 64 * 3);
        assert(dyn_chunk_runs(&c, &lv, 0, &two, both + 1, 1, r) == 1 && r[0].first == 128 * 3 && r[0].count == 64 * 3);
        assert(dyn_chunk_runs(&c, &lv, 0, &two, both, 2, r) == 1 && r[0].first == 0 && r[0].count == 192 * 3);
        dyn_chunks_free(&c);
        assert(dyn_chunk_runs(&c, &lv, 0, &l, ids, 1, r) == 1 && r[0].first == 0 && r[0].count == 600);
    }
    /* Visibility: a light skips a surface whose baked light is over 1/DYN_VISIBLE_RATIO times its peak. */
    {
        static Level bright;
        LevelBatch batch = {.lightmap = 0};
        LevelBatchLight baked = {0, {0.5f, 0.0f}};
        bright.batch_count = 1, bright.batches = &batch, bright.batch_light = &baked;
        const DynLight dim = {{0, 0, 0}, 600, {0.14f, 0.08f, 0.0f}}, strong = {{0, 0, 0}, 600, {0.8f, 0.8f, 0.8f}};
        assert(!dyn_light_shows(&bright, 0, &dim) && dyn_light_shows(&bright, 0, &strong));
        baked.light[0] = 0.05f;
        assert(dyn_light_shows(&bright, 0, &dim));
        baked.light[0] = -1.0f;
        assert(dyn_light_shows(&bright, 0, &dim));
    }
    printf("dyn lights ok\n");
    return 0;
}
