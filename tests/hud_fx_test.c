/* Health gauge damage animations (src/hud_fx.h) with the exported hudfx.bin. */
#include <assert.h>
#include <stdio.h>

#include "hud_fx.h"
#include "xel_hud.h"
#include "pyro_hud.h"

#define DT (1.0f / 60.0f)

int main(int argc, char **argv) {
    static HudFxAssets a;
    if (argc < 2 || hud_fx_assets_load(&a, argv[1]) != 0) {
        fprintf(stderr, "usage: hud_fx_test hudfx.bin\n");
        return 1;
    }
    assert(a.frames > 20 && a.shake_frames > 20 && a.fps == 60.0f);
    HudFx s;
    MessageQuad q[HUD_FX_MAX_QUADS];
    float shake[2];
    hud_fx_reset(&s);
    hud_fx_update(&s, &a, 20, DT);
    assert(hud_fx_quads(&s, &a, q, HUD_FX_MAX_QUADS) == 0);
    /* A hit: the scatter starts at the repositioned bar end and the gauge shakes. */
    hud_fx_update(&s, &a, 18, DT);
    const int n = hud_fx_quads(&s, &a, q, HUD_FX_MAX_QUADS);
    assert(n > 10);
    float min_x = 1e9f, max_x = -1e9f;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 4; k++) {
            min_x = q[i].corners[k][0] < min_x ? q[i].corners[k][0] : min_x;
            max_x = q[i].corners[k][0] > max_x ? q[i].corners[k][0] : max_x;
            assert(q[i].corners[k][1] > 32.0f && q[i].corners[k][1] < 92.0f);
        }
    assert(min_x > 112.0f + health_bar_end(18) - 6.0f && max_x < 112.0f + health_bar_end(18) + 40.0f);
    int moved = 0, scattered = 0;
    for (int f = 0; f < 120; f++) {
        hud_fx_update(&s, &a, 18, DT);
        hud_fx_shake(&s, &a, shake);
        moved |= shake[0] != 0.0f || shake[1] != 0.0f;
        scattered |= hud_fx_quads(&s, &a, q, HUD_FX_MAX_QUADS) > 0;
    }
    assert(moved && scattered);
    assert(hud_fx_quads(&s, &a, q, HUD_FX_MAX_QUADS) == 0);
    hud_fx_shake(&s, &a, shake);
    assert(shake[0] == 0.0f && shake[1] == 0.0f);
    /* Healing (respawn) plays nothing. */
    hud_fx_update(&s, &a, 20, DT);
    assert(s.scatter_t < 0.0f && s.shake_t < 0.0f);
    hud_fx_assets_free(&a);
    Player pyro = {.character=PLAYER_BECK, .weapon=PLAYER_WEAPON_PYRO,
                   .attack={.state=ATTACK_CHARGE, .level=1, .charge=.01f}};
    assert(pyro_hud_frame(&pyro) == 0);
    const float starts[] = {.01f, 2, 4, 8, 10};
    const float middle[] = {1.005f, 3, 6, 8.5f};
    for (int level = 1; level <= 5; level++) {
        pyro.attack.level = level;
        pyro.attack.charge = starts[level - 1];
        assert(pyro_hud_frame(&pyro) == (level - 1) * 60);
        if (level < 5) {
            pyro.attack.charge = middle[level - 1];
            assert(pyro_hud_frame(&pyro) == (level - 1) * 60 + 30);
        }
    }
    pyro.attack.state = ATTACK_BLAST;
    assert(pyro_hud_frame(&pyro) == -1);
    pyro.attack.state = ATTACK_OVERHEAT;
    assert(pyro_hud_frame(&pyro) == -1);
    pyro.attack.state = ATTACK_CHARGE;
    pyro.character = PLAYER_RAY;
    assert(pyro_hud_frame(&pyro) == -1);
    pyro.character = PLAYER_BECK;
    pyro.weapon = PLAYER_WEAPON_BRANDISH;
    assert(pyro_hud_frame(&pyro) == -1);
    pyro.weapon = PLAYER_WEAPON_PYRO;
    pyro.hidden = 1;
    assert(pyro_hud_frame(&pyro) == -1);
    pyro.hidden = 0;
    if (argc > 2) {
        StartEffect xel;
        assert(start_effect_load(&xel, argv[2]) == 0 && xel.frame_count == 1802);
        Player player = {.xel_time={10, 5, 0}, .xel_order={1, 2, 0, 0, 0}};
        Camera camera = {.pos={-2100, 0, 100}};
        View view = {.right={0, 1, 0}, .up={0, 0, 1}, .forward={1, 0, 0}, .sx=1, .sy=1};
        MessageQuad quads[XEL_HUD_QUADS];
        assert(xel_hud_frame(&player, ACXEL_POWER) == 0);
        assert(xel_hud_frame(&player, ACXEL_SPEED) == 899);
        const int count = xel_hud_quads(&xel, &player, &view, &camera, quads, XEL_HUD_QUADS);
        assert(count > 5);
        player.xel_time[0] = player.xel_time[1] = 0;
        assert(xel_hud_quads(&xel, &player, &view, &camera, quads, XEL_HUD_QUADS) == 0);
        start_effect_free(&xel);
    }
    if (argc > 3) {
        StartEffect assets;
        assert(start_effect_load(&assets, argv[3]) == 0 && assets.frame_count == PYRO_HUD_FRAMES);
        for (uint32_t i = 0; i < assets.frame_count; i++)
            assert(assets.frames[i].count > 0 && assets.frames[i].count <= PYRO_HUD_QUADS);
        /* The warning phase retains the full third segment, rather than restarting its fill. */
        for (int i = 180; i < 240; i++) {
            const StartFrame *frame = &assets.frames[i];
            int full = 0;
            for (uint32_t j = 0; j < frame->count; j++) {
                const StartQuad *quad = &assets.quads[frame->first+j];
                full |= quad->corners[0][0] == -36 && quad->corners[1][0] == 36 &&
                        quad->corners[0][1] == -2 && quad->mul[3] > 0;
            }
            assert(full);
        }
        Camera camera = {.pos={-2100, 0, 100}};
        View view = {.right={0, 1, 0}, .up={0, 0, 1}, .forward={1, 0, 0}, .sx=1, .sy=1};
        MessageQuad first[PYRO_HUD_QUADS], moved[PYRO_HUD_QUADS];
        pyro.attack.level = 2;
        pyro.attack.charge = 3;
        const int count = pyro_hud_quads(&assets, &pyro, &view, &camera, first, PYRO_HUD_QUADS);
        assert(count > 0);
        pyro.y += 100;
        assert(pyro_hud_quads(&assets, &pyro, &view, &camera, moved, PYRO_HUD_QUADS) == count);
        for (int i = 0; i < count; i++)
            for (int corner = 0; corner < 4; corner++) {
                assert(moved[i].corners[corner][0] > first[i].corners[corner][0]);
                assert(moved[i].corners[corner][1] == first[i].corners[corner][1]);
            }
        assert(pyro_hud_quads(&assets, &pyro, &view, &camera, moved, 1) == 1);
        pyro.dead_time = 1;
        assert(pyro_hud_quads(&assets, &pyro, &view, &camera, moved, PYRO_HUD_QUADS) == 0);
        start_effect_free(&assets);
    }
    puts("hud fx ok");
    return 0;
}
