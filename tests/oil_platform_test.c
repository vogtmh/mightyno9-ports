#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "oil_platform.h"
#include "stage_package.h"

static Level level;
static OilPlatform oil;
static Player player;

static void mesh_bounds(void) {
    const OilCollapse *c = &oil.collapses[0];
    const int movers[] = {c->chimney, c->timber, c->base};
    /* Native source mesh bounds, with StateTimberSign's 400-unit translation applied to the upper mesh. */
    const float expected_z[][2] = {{0.0f, 2549.1138f}, {392.9907f, 2533.1138f}, {0.0f, 508.7184f}};
    for (unsigned part = 0; part < 3; part++) {
        const LevelMover *m = &level.movers[movers[part]];
        float lo = 1e30f, hi = -1e30f;
        for (unsigned b = 0; b < m->batch_count; b++) {
            const LevelBatch *batch = &level.batches[m->batches[b]];
            for (unsigned v = 0; v < batch->vertex_count; v++) {
                const float z = level.vertices[batch->first_vertex + v].pos[2] - m->location[2];
                lo = fminf(lo, z);
                hi = fmaxf(hi, z);
            }
        }
        assert(fabsf(lo - expected_z[part][0]) < 1.5f && fabsf(hi - expected_z[part][1]) < 1.5f);
    }
}

static void reset_at(int tower) {
    oil_platform_reset(&oil, &level);
    player.y = oil_collapse_defs[tower].y;
    player.z = oil_collapse_defs[tower].z - 64.0f;
    for (int k = 0; k < OIL_COLLAPSES; k++) {
        const OilCollapse *c = &oil.collapses[k];
        assert(c->shake == 0.0f && !level.mover_state[c->chimney].hidden);
        assert(level.mover_state[c->timber].hidden && level.mover_state[c->base].hidden);
        assert(!level.mover_state[c->after].destroyed && level.mover_state[c->after].hidden);
        assert(!level.mover_state[c->before].hidden && !level.mover_state[c->before].destroyed);
    }
}

static void step(float dt) {
    oil.collapse_fx_count = 0;
    oil.collapse_sounds = 0;
    oil_collapses(&oil, &level, &player, dt);
}

static void real_towers(void) {
    const int rates[] = {30, 60, 120};
    int floor_contacts = 0, slope_contacts = 0;
    for (unsigned r = 0; r < sizeof(rates) / sizeof(*rates); r++) {
        const float dt = 1.0f / rates[r];
        for (int k = 0; k < OIL_COLLAPSES; k++) {
            reset_at(k);
            OilCollapse *c = &oil.collapses[k];
            assert(level.movers[c->chimney].batch_count && level.movers[c->timber].batch_count &&
                   level.movers[c->base].batch_count);
            assert(!level.movers[c->chimney].segment_count && !level.movers[c->timber].segment_count &&
                   !level.movers[c->base].segment_count);
            float first_contact[OIL_BLOCKS] = {0};
            int split = 0, impacts = 0;
            float impact_time = 0.0f;
            for (int f = 1; f <= rates[r] * 8; f++) {
                const int previous = c->state;
                step(dt);
                const float time = f * dt;
                if (time < 0.09f) assert(!level.mover_state[c->before].hidden);
                if (time > 0.12f) assert(level.mover_state[c->before].destroyed &&
                                         !level.mover_state[c->after].hidden);
                if (c->state == GM16_SIGN) {
                    split = 1;
                    assert(level.mover_state[c->chimney].hidden);
                    assert(!level.mover_state[c->base].hidden && !level.mover_state[c->timber].hidden);
                }
                for (unsigned b = 0; b < oil.block_count; b++) {
                    const OilBlock *blk = &oil.blocks[b];
                    if (blk->tower_wait > 0.0f && !first_contact[b]) {
                        first_contact[b] = time;
                        floor_contacts++;
                        const LevelMover *m = &level.movers[blk->mover];
                        for (unsigned s = 0; s < m->segment_count; s++)
                            if (fabsf(m->segments[s][2] - m->segments[s][0]) > 1.0f &&
                                fabsf(m->segments[s][3] - m->segments[s][1]) > 1.0f) {
                                slope_contacts++;
                                break;
                            }
                    }
                    if (first_contact[b]) {
                        if (time - first_contact[b] < 0.19f) assert(blk->state < GM15_FALL);
                        if (time - first_contact[b] > 0.21f) assert(blk->state == GM15_FALL);
                    } else {
                        assert(blk->state == GM15_STAY);
                    }
                }
                if (c->state == GM16_BREAK && previous != GM16_BREAK) {
                    impacts++;
                    impact_time = time;
                    assert(time > 0.8f && time < 1.6f);
                    assert(c->pitch > 70.0f && c->pitch <= 105.0f);
                    assert(oil.collapse_sounds & 2);
                    assert(oil.collapse_fx_count == 1 && oil.collapse_fx_kind[0] == 1);
                    assert(oil.collapse_fx[0][0] == level.plane_x);
                    assert(fabsf(oil.collapse_fx[0][2] - (player.z + 64.0f)) > 1.0f);
                    printf("tower %d at %d Hz: impact %.3f s, pitch %.2f\n", k, rates[r], time, c->pitch);
                }
                if (!impact_time || time - impact_time > 1.0f + dt) assert(c->shake == 0.0f);
                else assert(fabsf(c->shake - (1.0f - (time - impact_time))) < dt + .001f);
                if (impact_time && time - impact_time > .2f && time - impact_time < .21f + dt) {
                    float pos[3] = {5, 0, 0};
                    oil_collapse_camera(&oil, pos);
                    assert(pos[0] == 5 && fabsf(pos[1]) <= 10 && fabsf(pos[2]) <= 60);
                    assert(fabsf(pos[1]) + fabsf(pos[2]) > 1);
                }
                if (impact_time && time - impact_time < 4.9f)
                    assert(!level.mover_state[c->timber].hidden);
                if (impact_time && time - impact_time > 5.1f)
                    assert(c->state == GM16_GONE && level.mover_state[c->timber].destroyed);
                if (split) {
                    const LevelMoverState *base = &level.mover_state[c->base];
                    assert(!base->hidden && !base->destroyed && base->pitch == 0.0f);
                    assert(base->offset[0] == 0.0f && base->offset[1] == 0.0f && base->offset[2] == 0.0f);
                }
                if (c->state == GM16_TIMBER || c->state == GM16_FALL)
                    assert(level.mover_state[c->timber].offset[2] == 0.0f);
            }
            assert(split && impacts == 1 && c->state == GM16_GONE);
        }
    }
    assert(floor_contacts > 0 && slope_contacts > 0);
    reset_at(0);
}

static void no_contact(void) {
    reset_at(0);
    const unsigned volumes = oil.impact_count, blocks = oil.block_count;
    oil.impact_count = oil.block_count = 0;
    OilCollapse *c = &oil.collapses[0];
    for (int frame = 0; frame < 6 * 60; frame++) step(1.0f / 60);
    assert(c->state == GM16_FALL && fabsf(c->pitch - 105.0f) < 0.001f);
    assert(level.mover_state[c->timber].offset[2] == 0.0f);
    assert(!level.mover_state[c->timber].hidden);
    for (int frame = 0; frame < 60; frame++) step(1.0f / 60);
    assert(c->state == GM16_GONE && level.mover_state[c->timber].hidden);
    assert(!level.mover_state[c->base].hidden);
    oil.impact_count = volumes;
    oil.block_count = blocks;
    reset_at(0);
}

static void rotated_contact(void) {
    reset_at(0);
    const int mover = oil.collapses[0].timber;
    level.mover_state[mover].pitch = 0.785398163f;
    const OilTimberBounds t = oil_timber_bounds(&level, mover);
    OilImpactVolume box = {.half = {10, 10, 10}};
    memcpy(box.center, t.center, sizeof(box.center));
    assert(oil_timber_hits_volume(&t, &box));
    box.center[0] += 850.0f;
    box.center[2] += 850.0f;
    assert(!oil_timber_hits_volume(&t, &box));
}

static void aviator_strike(void) {
    reset_at(2);
    oil.aviator = oil_aviator_begin(1);
    StageDialogue data = {.message_count = 2,
                          .messages = {{.id = 14, .kind = DIALOGUE_SCRIPTED, .count = 1},
                                       {.id = 15, .kind = DIALOGUE_SCRIPTED, .count = 1}}};
    StageDialogueRun run;
    stage_dialogue_reset(&run, &data, NULL, NULL);
    oil_aviator_stage(&oil, &player, &run, .01f);
    step(.01f);
    assert(stage_dialogue_busy(&run, 14) && !oil.collapses[2].touched && oil.collapses[2].tank_started);

    player.y = 60069.13f;
    player.z = 2698.85f - 64;
    const float earliest[] = {1.10f, 1.36f, 1.63f, 1.91f, 2.19f};
    int hit = 0, explosion[5] = {0};
    const unsigned starting_impacts = oil.collapse_impacts;
    for (int frame = 1; frame <= 460; frame++) {
        oil_aviator_stage(&oil, &player, &run, .01f);
        while (hit < 5 && oil.collapses[2 + hit].touched) {
            assert(frame * .01f >= earliest[hit] && frame * .01f < earliest[hit] + .03f);
            hit++;
        }
        for (int i = hit; i < 5; i++) assert(!oil.collapses[2 + i].touched);
        step(.01f);
        for (int i = 0; i < 5; i++) {
            const OilCollapse *c = &oil.collapses[2 + i];
            if (c->state != GM16_AVIATOR_REST) assert(c->shake == 0.0f);
            else {
                if (!explosion[i]) {
                    explosion[i] = frame;
                    assert(frame * .01f >= earliest[i] + 1.24f && frame * .01f < earliest[i] + 1.29f);
                }
                assert(fabsf(c->shake - fmaxf(0, 1.0f - (frame - explosion[i]) * .01f)) < .001f);
            }
        }
    }
    assert(hit == 5 && !oil.collapses[0].touched && !oil.collapses[1].touched);
    assert(oil.collapse_impacts - starting_impacts == 5);
    assert(!stage_dialogue_busy(&run, 15));
    run.wait[0] = -1;
    run.done[0] = 1;
    oil_aviator_stage(&oil, &player, &run, .01f);
    assert(stage_dialogue_busy(&run, 15));
    for (int frame = 0; frame < 600; frame++) {
        oil_aviator_stage(&oil, &player, &run, .01f);
        step(.01f);
    }
    for (int i = 2; i < 7; i++) {
        const OilCollapse *c = &oil.collapses[i];
        assert(c->state == GM16_AVIATOR_REST && c->shake == 0.0f);
        assert(level.mover_state[c->before].destroyed && !level.mover_state[c->timber].hidden);
        const float *origin = level.movers[c->timber].location;
        const float root[] = {origin[0], origin[1], origin[2] + 400}, top[] = {origin[0], origin[1], origin[2] + 1400};
        float a[3], b[3];
        level_mover_point(&level, c->timber, root, a);
        level_mover_point(&level, c->timber, top, b);
        assert(fabsf(a[2] - origin[2] - (400 - 907.035f)) < .1f);
        assert(fabsf((b[0] - a[0]) - 830.024f) < .1f && fabsf((b[1] - a[1]) - 488.870f) < .1f);
        assert(b[2] < a[2]);  /* down and away, not towards Beck */
    }
    for (unsigned i = 0; i < oil.block_count; i++) assert(oil.blocks[i].state == GM15_STAY);
    oil.aviator = oil_aviator_begin(0);
    reset_at(2);
    step(.01f);
    assert(oil.collapses[2].touched);
}

static void aviator_approach(void) {
    OilAviator aviator = oil_aviator_begin(1);
    StageDialogue data = {.message_count = 3,
                          .messages = {{.id = 1, .kind = DIALOGUE_SCRIPTED},
                                       {.id = 2, .kind = DIALOGUE_SCRIPTED},
                                       {.id = 3, .kind = DIALOGUE_SCRIPTED}}};
    StageDialogueRun run;
    stage_dialogue_reset(&run, &data, NULL, NULL);
    Player beck = {.y = 13647.03f, .z = 1973.18f - 64};
    assert(!oil_aviator_update(&aviator, &beck, &run, .01f));
    assert(stage_dialogue_busy(&run, 1));
    beck.y = 14764.08f;
    beck.z = 2503.21f - 64;
    assert(!oil_aviator_update(&aviator, &beck, &run, 3));
    assert(!stage_dialogue_busy(&run, 2));
    run.wait[0] = -1;
    assert(!oil_aviator_update(&aviator, &beck, &run, .01f));
    assert(stage_dialogue_busy(&run, 2) && !stage_dialogue_busy(&run, 3));
    run.wait[1] = -1;
    assert(!oil_aviator_update(&aviator, &beck, &run, 4.3f));
    assert(stage_dialogue_busy(&run, 3));
}

static void final_bridge_restart(void) {
    reset_at(OIL_FINAL_COLLAPSE);
    oil.battle.state = OB_CLEARED;
    oil.aviator.time[3] = 12.0f;
    oil.collapses[6].state = GM16_AVIATOR_REST;
    for (int k = OIL_FINAL_COLLAPSE; k < OIL_COLLAPSES; k++) {
        player.y = oil_collapse_defs[k].y;
        player.z = oil_collapse_defs[k].z - 64.0f;
        for (int f = 0; f < 120; f++) step(1.0f / 60);
        assert(oil.collapses[k].state == GM16_BREAK);
    }
    unsigned final_blocks = 0, contacts = 0;
    for (unsigned i = 0; i < oil.block_count; i++) {
        OilBlock *b = &oil.blocks[i];
        if (!oil_final_bridge(&level.movers[b->mover])) continue;
        final_blocks++;
        contacts += b->state == GM15_FALL;
        b->state = GM15_GONE;
        LevelMoverState *s = &level.mover_state[b->mover];
        s->hidden = s->destroyed = 1;
        s->offset[2] = -2500;
    }
    assert(final_blocks == 17 && contacts > 0);

    player.y = player.checkpoint[0] = 65789.0f;
    oil_final_bridge_restart(&oil, &level, &player);
    assert(!oil.final_triggers_disabled && oil.battle.state == OB_CLEARED);
    assert(oil.aviator.time[3] == 12.0f && oil.collapses[6].state == GM16_AVIATOR_REST);
    for (unsigned i = 0; i < oil.block_count; i++) {
        const OilBlock *b = &oil.blocks[i];
        const LevelMover *m = &level.movers[b->mover];
        if (!oil_final_bridge(m)) continue;
        const LevelMoverState *s = &level.mover_state[b->mover];
        assert(b->state == GM15_STAY && !b->tower_wait && b->at[2] == m->location[2]);
        assert(!s->hidden && !s->destroyed && s->offset[2] == 0.0f);
    }
    for (int k = OIL_FINAL_COLLAPSE; k < OIL_COLLAPSES; k++) {
        const OilCollapse *c = &oil.collapses[k];
        assert(c->state == GM16_STAND && !c->touched && !c->shake);
        assert(!level.mover_state[c->chimney].hidden && level.mover_state[c->timber].hidden);
        player.y = oil_collapse_defs[k].y;
        player.z = oil_collapse_defs[k].z - 64.0f;
        for (int f = 0; f < 120; f++) step(1.0f / 60);
        assert(c->state == GM16_BREAK);
    }
    unsigned replayed = 0;
    for (unsigned i = 0; i < oil.block_count; i++) replayed += oil.blocks[i].state == GM15_FALL;
    assert(replayed == contacts);

    player.y = player.checkpoint[0] = 76504.0f;
    oil_final_bridge_restart(&oil, &level, &player);
    assert(oil.final_triggers_disabled);
    for (int k = OIL_COLLAPSES - 1; k >= OIL_FINAL_COLLAPSE; k--) {
        player.y = oil_collapse_defs[k].y;
        player.z = oil_collapse_defs[k].z - 64.0f;
        step(1.0f);
        assert(!oil.collapses[k].touched && oil.collapses[k].state == GM16_STAND);
    }
    for (unsigned i = 0; i < oil.block_count; i++) assert(oil.blocks[i].state == GM15_STAY);
    reset_at(0);
}

static void battle_camera(const char *path) {
    Camera cam = {0};
    CameraZone *zones = stage_camera_load(path, &cam.zone_count);
    assert(zones);
    cam.zones = zones;
    const float y = 37252, z = 1664;
    oil.battle.state = OB_BATTLE;
    assert(!oil_battle_released_zones(&oil, &cam, 35000));
    camera_snap(&cam, level.plane_x, y, z, 1);
    assert(cam.pos[1] < y - 100);
    oil.battle.state = OB_CLEARED;
    cam.released_zones = oil_battle_released_zones(&oil, &cam, 35000);
    assert(cam.released_zones);
    for (int i = 0; i < 120; i++) camera_follow(&cam, level.plane_x, y, z, 1, 1.0f / 60);
    assert(cam.pos[1] > y && cam.pos[1] < y + 200);
    oil.battle.state = OB_ARMED;
    assert(oil_battle_released_zones(&oil, &cam, 38500) == cam.released_zones);
    assert(!oil_battle_released_zones(&oil, &cam, 35000));
    free(zones);
}

static void battle_dialogue(const char *path) {
    StageDialogue data;
    assert(stage_dialogue_load(&data, path) == 0);
    oil_battle_dialogue_setup(&data);
    const int during = dialogue_index(&data, 10), after = dialogue_index(&data, 11);
    assert(during >= 0 && after >= 0);
    assert(data.messages[during].kind == DIALOGUE_SCRIPTED && data.messages[after].kind == DIALOGUE_SCRIPTED);
    StageDialogueRun run;
    stage_dialogue_reset(&run, &data, NULL, NULL);
    OilBattle battle = {.state = OB_BATTLE};
    oil_battle_dialogue(&battle, OB_WALK, PLAYER_BECK, &run);
    assert(run.wait[during] == 3.5f && run.wait[after] < 0);
    oil_battle_dialogue(&battle, OB_BATTLE, PLAYER_BECK, &run);
    assert(run.wait[after] < 0);
    battle.state = OB_CLEARED;
    oil_battle_dialogue(&battle, OB_BATTLE, PLAYER_RAY, &run);
    assert(run.wait[after] < 0);
    oil_battle_dialogue(&battle, OB_BATTLE, PLAYER_BECK, &run);
    assert(run.wait[after] == 0);
    stage_dialogue_free(&data);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    char path[1024], error[256];
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    if (level_load(&level, path, error, sizeof(error))) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    snprintf(path, sizeof(path), "%s/oil.bin", argv[1]);
    assert(oil_platform_load(&oil, &level, path));
    mesh_bounds();
    real_towers();
    no_contact();
    rotated_contact();
    aviator_approach();
    aviator_strike();
    final_bridge_restart();
    snprintf(path, sizeof(path), "%s/camera.bin", argv[1]);
    battle_camera(path);
    snprintf(path, sizeof(path), "%s/dialogue.bin", argv[1]);
    battle_dialogue(path);
    level_free(&level);
    puts("Oil Platform towers passed");
    return 0;
}
