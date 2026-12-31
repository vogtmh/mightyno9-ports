#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "file_io.h"
#include "player.h"

void reference_character_skin(const Character *character, const float (*skin)[12], const float model[12],
                              const float *eye, LevelVertex *out);
void reference_character_skin_visible(const Character *character, const float (*skin)[12], const float model[12],
                                      const float *eye, LevelVertex *out, int buster, uint32_t body);

static uint64_t profile_ticks;

static uint64_t test_profile_clock(void) {
    profile_ticks += 10;
    return profile_ticks;
}

static void skin_matches(const LevelVertex *actual, const LevelVertex *reference, uint32_t count, float maximum[2]) {
    for (uint32_t vertex = 0; vertex < count; vertex++) {
        for (int axis = 0; axis < 3; axis++) {
            const float error = fabsf(actual[vertex].pos[axis] - reference[vertex].pos[axis]);
            maximum[0] = fmaxf(maximum[0], error);
            assert(error <= 0.0001f + fabsf(reference[vertex].pos[axis]) * 0.000001f);
        }
        assert(memcmp(actual[vertex].uv0, reference[vertex].uv0, sizeof(actual[vertex].uv0)) == 0);
        for (int axis = 0; axis < 2; axis++) {
            const float error = fabsf(actual[vertex].uv1[axis] - reference[vertex].uv1[axis]);
            maximum[1] = fmaxf(maximum[1], error);
            assert(error <= 0.00002f);
        }
    }
}

static void skin_reference_test(const Character *character) {
    static LevelVertex actual[65536], reference[65536];
    static float pose[128][12];
    assert(character->vertex_count <= 65536 && character->bone_count <= 128 && character->clip_count > 0);
    const float models[4][12] = {
        {1,0,0,0,1,0,0,0,1,0,64000,448},
        {1,0,0,0,-1,0,0,0,1,0,41000,448},
        {0.8f,0.6f,0,-0.6f,0.8f,0,0,0,1,120,0,32},
        {0.5f,0,0,0,1.5f,0,0,0,2,20,30,40}
    };
    const uint32_t bodies[4] = {CHAR_BODY_NORMAL, CHAR_BODY_DASH, CHAR_BODY_SWOOP, CHAR_BODY_NORMAL | CHAR_HAND_FINISH};
    float maximum[2] = {0};
    for (uint32_t clip = 0; clip < character->clip_count; clip++) {
        for (int sample = 0; sample < 4; sample++) {
            const AnimLayer to = {(int)clip, character_clip_length(character, (int)clip) * (float)sample / 3, 0};
            const AnimLayer from = {(int)((clip + 1) % character->clip_count), 0.17f, 1};
            character_pose(character, &from, &to, 0.65f, &to, 0.25f, BONE_SHOT, pose);
            const float eye[3] = {models[sample][9] - 2100, models[sample][10] + 200, models[sample][11] + 100};
            const float *camera = sample == 3 ? NULL : eye;
            for (int visible_only = 0; visible_only < 2; visible_only++) {
                memset(actual, 0, character->vertex_count * sizeof(*actual));
                memset(reference, 0, character->vertex_count * sizeof(*reference));
                if (visible_only) {
                    character_skin_visible(character, (const float (*)[12])pose, models[sample], camera, actual,
                                           sample & 1, bodies[sample]);
                    reference_character_skin_visible(character, (const float (*)[12])pose, models[sample], camera,
                                                     reference, sample & 1, bodies[sample]);
                } else {
                    character_skin(character, (const float (*)[12])pose, models[sample], camera, actual);
                    reference_character_skin(character, (const float (*)[12])pose, models[sample], camera, reference);
                }
                skin_matches(actual, reference, character->vertex_count, maximum);
                CharacterProfile profile = {0};
                const uint64_t before = profile_ticks;
                memset(actual, 0, character->vertex_count * sizeof(*actual));
                character_profile_set(&profile, test_profile_clock);
                character_pose(character, &from, &to, 0.65f, &to, 0.25f, BONE_SHOT, pose);
                if (visible_only)
                    character_skin_visible(character, (const float (*)[12])pose, models[sample], camera, actual,
                                           sample & 1, bodies[sample]);
                else
                    character_skin(character, (const float (*)[12])pose, models[sample], camera, actual);
                character_profile_set(NULL, NULL);
                skin_matches(actual, reference, character->vertex_count, maximum);
                assert(profile.elapsed[CHAR_PROFILE_POSE] == 20);
                assert(profile.elapsed[CHAR_PROFILE_DEFORM] == profile.elapsed[CHAR_PROFILE_LIGHT]);
                assert(profile.elapsed[CHAR_PROFILE_DEFORM] == profile.elapsed[CHAR_PROFILE_COPY]);
                assert(profile_ticks - before == 2 * profile.elapsed[CHAR_PROFILE_POSE] +
                                                   4 * profile.elapsed[CHAR_PROFILE_DEFORM]);
                if (!visible_only) assert(profile.vertices == character->vertex_count);
                else assert(profile.vertices > 0 && profile.vertices <= character->vertex_count);
            }
        }
    }
    printf("scalar comparison: %u clips, %u vertices, max position error %.7g, shading error %.7g\n",
           character->clip_count, character->vertex_count, maximum[0], maximum[1]);
}

static void skin_cache_test(const Character *character) {
    static LevelVertex output[2][65536], reference[65536];
    float pose[128][12];
    CharacterSkinCache cache[2] = {0};
    AnimLayer layer = {0, 0, 0};
    float model[12] = {1,0,0,0,1,0,0,0,1,0,64000,448};
    float eye[3] = {-2100, 64000, 600};
    const float *camera = eye;
    for (int frame = 0; frame < 16; frame++) {
        if (frame == 4) layer.time = 0.3f;
        if (frame == 6) model[10] += 200;
        if (frame == 8) eye[1] += 300;
        if (frame == 10) layer.loop = 1;
        if (frame == 12) camera = NULL;
        if (frame == 14) camera = eye;
        const int rebuilt = character_skin_cached(&cache[frame & 1], character, &layer, model, camera, output[frame & 1]);
        /* Without a toon section the eye does not affect the output, so it does not invalidate the cache. */
        const int eye_only = character->unlit && (frame == 8 || frame == 9 || frame >= 12);
        assert(rebuilt == (frame < 2 || (frame >= 4 && !eye_only)));
        character_pose(character, NULL, &layer, 1.0f, NULL, 0.0f, 0, pose);
        character_skin(character, (const float (*)[12])pose, model, camera, reference);
        assert(memcmp(output[frame & 1], reference, character->vertex_count * sizeof(*reference)) == 0);
    }
    CharacterProfile profile = {0};
    const uint64_t before = profile_ticks;
    character_profile_set(&profile, test_profile_clock);
    assert(character_skin_cached(&cache[0], character, &layer, model, eye, output[0]) == 0);
    character_profile_set(NULL, NULL);
    assert(profile_ticks == before && profile.vertices == 0);
    cache[0] = (CharacterSkinCache){0};
    assert(character_skin_cached(&cache[0], character, &layer, model, eye, output[0]) == 1);
    assert(character_skin_cached(&cache[0], character, &layer, model, eye, output[1]) == 1);
    Character changed = *character;
    assert(character_skin_cached(&cache[0], &changed, &layer, model, eye, output[1]) == 1);
    changed.to_light[0] += 0.5f;
    assert(character_skin_cached(&cache[0], &changed, &layer, model, eye, output[1]) == 1);
    character_skin(&changed, (const float (*)[12])pose, model, eye, reference);
    assert(memcmp(output[1], reference, character->vertex_count * sizeof(*reference)) == 0);
    if (character->clip_count > 1) {
        layer.clip = 1;
        assert(character_skin_cached(&cache[0], &changed, &layer, model, eye, output[1]) == 1);
    }
}

/* Welding at load: every index still addresses the file's vertex data and normal, used by the same sections. */
static void weld_test(const Character *c, const char *path) {
    size_t size = 0;
    uint8_t *raw = file_read_all(path, &size);
    assert(raw && size >= 36);
    uint32_t h[9];
    memcpy(h, raw, sizeof(h));
    const uint32_t vertices = h[3], indices = h[4];
    const uint8_t *vb = raw + 36 + (size_t)h[2] * 52, *ib = vb + (size_t)vertices * sizeof(CharVertex);
    const uint8_t *nb = h[1] >= 4 ? ib + (size_t)indices * 2 + (indices * 2) % 4 + (size_t)h[5] * 20 : NULL;
    assert(c->index_count == indices && c->vertex_count <= vertices && (nb != NULL) == (c->normals != NULL));
    static uint32_t raw_mask[65536], welded_mask[65536];
    memset(raw_mask, 0, sizeof(raw_mask));
    memset(welded_mask, 0, sizeof(welded_mask));
    for (uint32_t s = 0; s < c->section_count && c->section_count <= 32; s++)
        for (uint32_t i = c->sections[s].first; i < c->sections[s].first + c->sections[s].count; i++) {
            uint16_t source;
            memcpy(&source, ib + (size_t)i * 2, 2);
            raw_mask[source] |= 1u << s;
            welded_mask[c->indices[i]] |= 1u << s;
            assert(c->indices[i] >= c->sections[s].vertex_first && c->indices[i] < c->sections[s].vertex_end);
        }
    for (uint32_t i = 0; i < indices; i++) {
        uint16_t source;
        memcpy(&source, ib + (size_t)i * 2, 2);
        const uint32_t welded = c->indices[i];
        assert(welded < c->vertex_count);
        assert(memcmp(&c->vertices[welded], vb + (size_t)source * sizeof(CharVertex), sizeof(CharVertex)) == 0);
        if (nb) assert(memcmp(c->normals[welded], nb + (size_t)source * 4, 4) == 0);
        assert(raw_mask[source] == welded_mask[welded]);
    }
    printf("welded %u -> %u vertices\n", vertices, c->vertex_count);
    free(raw);
}

/* Deferred jobs, run in reverse order, write exactly what the direct calls write. */
static void skin_jobs_test(const Character *character) {
    static LevelVertex direct[65536], deferred[65536];
    static float pose[128][12], bones[128][12];
    static CharacterSkinJob jobs[256];
    const float model[12] = {0.8f,0.6f,0,-0.6f,0.8f,0,0,0,1,120,41000,448};
    const float eye[3] = {-2000, 41200, 600};
    const uint32_t bodies[3] = {CHAR_BODY_NORMAL, CHAR_BODY_DASH, CHAR_BODY_SWOOP};
    for (uint32_t clip = 0; clip < character->clip_count; clip += 3) {
        const AnimLayer layer = {(int)clip, 0.37f, 1};
        character_pose(character, NULL, &layer, 1.0f, NULL, 0.0f, 0, pose);
        for (int mode = 0; mode < 8; mode++) {
            const int visible_only = mode & 1, buster = (mode >> 1) & 1;
            const float *camera = mode & 4 ? NULL : eye;
            const uint32_t body = bodies[mode % 3];
            memset(direct, 0x7f, character->vertex_count * sizeof(*direct));
            memset(deferred, 0x7f, character->vertex_count * sizeof(*deferred));
            if (visible_only) character_skin_visible(character, (const float (*)[12])pose, model, camera, direct, buster, body);
            else character_skin(character, (const float (*)[12])pose, model, camera, direct);
            const uint32_t count = character_skin_jobs(character, (const float (*)[12])pose, model, camera, deferred,
                                                       visible_only, buster, body, bones, jobs, 256);
            assert(count > 0 || character->vertex_count == 0);
            assert(character_skin_jobs(character, (const float (*)[12])pose, model, camera, deferred, visible_only,
                                       buster, body, bones, jobs, count - 1) == 0 || count == 0);
            for (uint32_t k = count; k-- > 0;) {
                assert(jobs[k].end - jobs[k].first <= CHARACTER_SKIN_JOB_VERTICES);
                character_skin_job_run(&jobs[k]);
            }
            assert(memcmp(direct, deferred, character->vertex_count * sizeof(*direct)) == 0);
        }
    }
}

static void skin_blocks_test(void) {
    enum { VERTICES = 263, FIRST = 7, END = 260 };
    CharVertex vertices[VERTICES] = {0};
    int8_t normals[VERTICES][4] = {0};
    LevelVertex output[VERTICES], untouched[VERTICES];
    const float identity[12] = {1,0,0,0,1,0,0,0,1,0,0,0};
    const float bones[2][12] = {{1,0,0,0,1,0,0,0,1,0,0,0}, {1,0,0,0,1,0,0,0,1,3,4,5}};
    const float eye[3] = {0,0,0};
    CharSection sections[2] = {
        {.flags = CHAR_BODY_NORMAL, .vertex_first = FIRST, .vertex_end = END},
        {.flags = CHAR_BODY_DASH, .vertex_first = 0, .vertex_end = VERTICES}
    };
    Character character = {.bone_count = 2, .vertex_count = VERTICES, .vertices = vertices,
                           .normals = (const int8_t (*)[4])normals, .to_light = {1,0,0},
                           .sections = sections, .section_count = 2};
    for (unsigned vertex = 0; vertex < VERTICES; vertex++) {
        vertices[vertex].pos[0] = -(float)vertex;
        vertices[vertex].uv[0] = (float)vertex / VERTICES;
        vertices[vertex].uv[1] = 0.75f;
        vertices[vertex].weight[0] = vertex % 2 ? 128 : 255;
        vertices[vertex].weight[1] = vertex % 2 ? 127 : 0;
        vertices[vertex].bone[1] = 1;
        normals[vertex][0] = vertex == FIRST ? 0 : 127;
    }
    memset(untouched, 0x5a, sizeof(untouched));
    for (int mode = 0; mode < 8; mode++) {
        const int visible_only = mode % 4 == 0;
        const int lit = mode % 4 < 2;
        character.normals = mode % 4 == 3 ? NULL : (const int8_t (*)[4])normals;
        memcpy(output, untouched, sizeof(output));
        CharacterProfile profile = {0};
        character_profile_set(mode >= 4 ? &profile : NULL, test_profile_clock);
        const uint64_t before = profile_ticks;
        if (visible_only)
            character_skin_visible(&character, bones, identity, eye, output, 0, CHAR_BODY_NORMAL);
        else
            character_skin(&character, bones, identity, mode % 4 == 2 ? NULL : eye, output);
        character_profile_set(NULL, NULL);
        if (mode < 4) assert(profile_ticks == before);
        else assert(profile.vertices == (visible_only ? END - FIRST : VERTICES));
        for (unsigned vertex = 0; vertex < VERTICES; vertex++) {
            if (visible_only && (vertex < FIRST || vertex >= END)) {
                assert(memcmp(&output[vertex], &untouched[vertex], sizeof(output[vertex])) == 0);
                continue;
            }
            const float weight = vertex % 2 ? 127.0f / 255.0f : 0.0f;
            const float expected[3] = {-(float)vertex + 3 * weight, 4 * weight, 5 * weight};
            for (int axis = 0; axis < 3; axis++) assert(fabsf(output[vertex].pos[axis] - expected[axis]) < 0.0001f);
            assert(memcmp(output[vertex].uv0, vertices[vertex].uv, sizeof(vertices[vertex].uv)) == 0);
            float shade_u = 0.5f, shade_v = 0.5f;
            if (lit) {
                const float distance = sqrtf(expected[0] * expected[0] + expected[1] * expected[1] + expected[2] * expected[2]);
                const float facing = distance > 0 && vertex != FIRST ? fmaxf(0, -expected[0] / distance) : 0;
                shade_u = vertex == FIRST ? 0.5f : 1.0f - 0.5f / CHAR_SHADE_W;
                shade_v = 0.5f / CHAR_SHADE_H + facing * (1.0f - 1.0f / CHAR_SHADE_H);
            }
            assert(fabsf(output[vertex].uv1[0] - shade_u) < 0.00001f);
            assert(fabsf(output[vertex].uv1[1] - shade_v) < 0.00001f);
        }
    }
    sections[0].vertex_end = FIRST;
    memcpy(output, untouched, sizeof(output));
    character_skin_visible(&character, bones, identity, eye, output, 0, CHAR_BODY_NORMAL);
    assert(memcmp(output, untouched, sizeof(output)) == 0);
    const uint8_t weights[][4] = {{255,0,0,0}, {128,127,0,0}, {100,80,75,0}, {70,60,80,45},
                                 {0,128,127,0}, {128,0,127,0}, {127,0,0,0}, {255,128,0,0}, {255,0,127,0}};
    for (unsigned vertex = 0; vertex < VERTICES; vertex++) {
        memcpy(vertices[vertex].weight, weights[vertex % (sizeof(weights) / sizeof(*weights))], sizeof(vertices[vertex].weight));
        vertices[vertex].bone[0] = vertex % 3 ? 0 : 255;
        vertices[vertex].bone[2] = 1;
        vertices[vertex].bone[3] = 255;
    }
    character.normals = (const int8_t (*)[4])normals;
    character_skin(&character, bones, identity, eye, output);
    reference_character_skin(&character, bones, identity, eye, untouched);
    float maximum[2] = {0};
    skin_matches(output, untouched, VERTICES, maximum);
    CharacterProfile profile = {0};
    character_profile_set(&profile, test_profile_clock);
    character_skin(&character, bones, identity, eye, output);
    character_profile_set(NULL, NULL);
    skin_matches(output, untouched, VERTICES, maximum);
}

static void skin_lighting_lengths_test(void) {
    const float lengths[] = {0, 1e-12f, 1e-6f, 1, 1e3f, 1e6f, 1e12f};
    const int8_t normals[][4] = {{0,0,0,0}, {127,0,0,0}, {17,-61,107,0}};
    const CharVertex vertex = {.weight = {255,0,0,0}, .uv = {0.25f,0.75f}};
    const float identity[12] = {1,0,0,0,1,0,0,0,1,0,0,0};
    Character character = {.bone_count = 1, .vertex_count = 1, .vertices = &vertex,
                           .to_light = {0.6f,-0.8f,0}};
    float maximum[2] = {0};
    for (unsigned normal = 0; normal < sizeof(normals) / sizeof(*normals); normal++) {
        character.normals = &normals[normal];
        for (unsigned scale = 0; scale < sizeof(lengths) / sizeof(*lengths); scale++) {
            const float bones[1][12] = {{lengths[scale],0,0,0,lengths[scale],0,0,0,lengths[scale],0,0,0}};
            for (unsigned distance = 0; distance < sizeof(lengths) / sizeof(*lengths); distance++) {
                const float eye[3] = {lengths[distance] * 0.6f, lengths[distance] * -0.8f, lengths[distance] * 0.1f};
                LevelVertex reference, actual;
                reference_character_skin(&character, bones, identity, eye, &reference);
                for (int profiled = 0; profiled < 2; profiled++) {
                    CharacterProfile profile = {0};
                    character_profile_set(profiled ? &profile : NULL, test_profile_clock);
                    character_skin(&character, bones, identity, eye, &actual);
                    character_profile_set(NULL, NULL);
                    assert(memcmp(actual.pos, reference.pos, sizeof(actual.pos)) == 0);
                    for (int axis = 0; axis < 2; axis++) {
                        uint32_t bits;
                        memcpy(&bits, &actual.uv1[axis], sizeof(bits));
                        assert((bits & UINT32_C(0x7f800000)) != UINT32_C(0x7f800000));
                    }
                    skin_matches(&actual, &reference, 1, maximum);
                }
            }
        }
    }
    printf("lighting length extremes: max shading error %.7g\n", maximum[1]);
}

static float extent(const Character *c, const LevelVertex *v, uint32_t body) {
    float lo = 1e30f, hi = -1e30f;
    for (uint32_t s = 0; s < c->section_count; s++) {
        const CharSection *cs = &c->sections[s];
        if (!(cs->flags & body)) continue;
        for (uint32_t i = cs->vertex_first; i < cs->vertex_end; i++) {
            lo = fminf(lo, v[i].pos[0]);
            hi = fmaxf(hi, v[i].pos[0]);
        }
    }
    return hi - lo;
}

int main(int argc, char **argv) {
    assert(argc >= 2);
    skin_blocks_test();
    skin_lighting_lengths_test();
    static Character c;
    char error[256];
    assert(character_load(&c, argv[1], error, sizeof(error)) == 0);
    weld_test(&c, argv[1]);
    skin_jobs_test(&c);
    skin_reference_test(&c);
    skin_cache_test(&c);
    assert(c.body_flags == CHAR_BODY_MASK);
    static float skin[128][12];
    static LevelVertex v[65536];
    const float identity[12] = {1,0,0,0,1,0,0,0,1,0,0,0};
    for (uint32_t b = 0; b < c.bone_count; b++) memcpy(skin[b], identity, sizeof(identity));
    const uint32_t bodies[3] = {CHAR_BODY_NORMAL, CHAR_BODY_DASH, CHAR_BODY_SWOOP};
    for (int b = 0; b < 3; b++) {
        unsigned drawn = 0;
        for (uint32_t s = 0; s < c.section_count; s++) {
            const CharSection *cs = &c.sections[s];
            const int visible = character_section_visible(cs, 0, bodies[b]);
            if (cs->flags & CHAR_BODY_MASK) assert(visible == !!(cs->flags & bodies[b]));
            drawn += visible && (cs->flags & bodies[b]);
        }
        assert(drawn == 4 || drawn == 5);
        unsigned arms = 0;
        for (uint32_t s = 0; s < c.section_count; s++)
            if (c.sections[s].flags & CHAR_ARM) {
                arms++;
                assert(character_section_visible(&c.sections[s], 0, bodies[b]) ==
                      (b == 0 && !(c.sections[s].flags & (CHAR_ARM_BUSTER | CHAR_HAND_FINISH))));
            }
        assert(arms > 0);
        /* Hidden bodies must not be skinned: they keep the sentinel. */
        memset(v, 0x7f, sizeof(v));
        character_skin_visible(&c, (const float (*)[12])skin, identity, NULL, v, 0, bodies[b]);
        for (uint32_t s = 0; s < c.section_count; s++) {
            const CharSection *cs = &c.sections[s];
            const int hidden = !character_section_visible(cs, 0, bodies[b]);
            for (uint32_t i = cs->vertex_first; i < cs->vertex_end; i++) {
                const int stale = v[i].pos[0] > 1e37f;
                int shared = 0;
                for (uint32_t k = 0; k < c.section_count && hidden; k++)
                    shared |= character_section_visible(&c.sections[k], 0, bodies[b]) &&
                              i >= c.sections[k].vertex_first && i < c.sections[k].vertex_end;
                assert(hidden ? stale || shared : !stale);
            }
        }
    }
    character_skin(&c, (const float (*)[12])skin, identity, NULL, v);
    /* Body2's blade feet reach 100 units in bind pose; Body1 is 29. */
    assert(extent(&c, v, CHAR_BODY_DASH) > 190 && extent(&c, v, CHAR_BODY_NORMAL) < 60);
    Player p = {0};
    assert(player_body(&p, &c) == CHAR_BODY_NORMAL);
    p.dashing = 1; assert(player_body(&p, &c) == CHAR_BODY_DASH);
    p.crouch = 1; assert(player_body(&p, &c) == CHAR_BODY_DASH);
    p.dashing = 0; p.swoop = SWOOP_HERALD; assert(player_body(&p, &c) == CHAR_BODY_NORMAL);
    p.swoop = SWOOP_DIVE; assert(player_body(&p, &c) == CHAR_BODY_SWOOP);
    /* Older single-body assets fall back to their untagged mesh. */
    const uint32_t flags = c.body_flags;
    c.body_flags = 0;
    assert(player_body(&p, &c) == CHAR_BODY_NORMAL);
    c.body_flags = flags;
    CharSection untagged = {0};
    assert(character_section_visible(&untagged, 0, CHAR_BODY_DASH));
    unsigned finish_hands = 0;
    for (uint32_t section = 0; section < c.section_count; section++) {
        const CharSection *part = &c.sections[section];
        if (!(part->flags & CHAR_ARM)) continue;
        const int cinematic = !!(part->flags & CHAR_HAND_FINISH);
        finish_hands += cinematic;
        assert(character_section_visible(part, 0, CHAR_BODY_NORMAL | CHAR_HAND_FINISH) == cinematic);
        assert(!character_section_visible(part, 0, CHAR_BODY_DASH | CHAR_HAND_FINISH));
    }
    assert(finish_hands == 2);
    character_free(&c);
    for (int asset = 2; asset < argc; asset++) {
        assert(character_load(&c, argv[asset], error, sizeof(error)) == 0);
        weld_test(&c, argv[asset]);
        skin_jobs_test(&c);
        skin_reference_test(&c);
        skin_cache_test(&c);
        character_free(&c);
    }
    puts("original normal/dash/swoop bodies selected and skinned independently");
    return 0;
}
