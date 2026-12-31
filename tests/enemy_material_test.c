#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "enemy_fx.h"

static void bs16_weaken_palette(void) {
    const int types[] = {ENEMY_BS16P, ENEMY_BS16C};
    const float expected_particle_red = powf(240.0f / 255.0f, 1.0f / 2.2f);
    for (int i = 0; i < 2; i++) {
        Enemy e = {.type = types[i], .state = EST_MOVE};
        float tint[3];
        enemy_tint(&e, tint);
        assert(tint[0] == 0.9f && tint[1] == 0.9f && tint[2] == 0.9f);

        /* Bs16 stays in its movement state while weakened. Check both ends of the body pulse. */
        e.weak = 1;
        e.weak_time = 1.5f;
        enemy_tint(&e, tint);
        assert(fabsf(tint[0] - 0.9f * sqrtf(0.3f)) < 1e-5f);
        assert(tint[1] == 0.0f && tint[2] == 0.9f);
        e.weak_time = 0.5f;
        enemy_tint(&e, tint);
        assert(fabsf(tint[0] - 0.9f * sqrtf(0.8f)) < 1e-5f);
        assert(fabsf(tint[1] - 0.9f * sqrtf(0.5f)) < 1e-5f && tint[2] == 0.9f);

        enemy_weaken_effect_color(e.type, tint);
        assert(fabsf(tint[0] - expected_particle_red) < 0.001f);
        assert(tint[1] == 0.0f && tint[2] == 1.0f);
    }
}

int main(int argc, char **argv) {
    bs16_weaken_palette();
    /* Two RGBA pixels stand in for separate mip levels; preserve RGB and only repair Zk07. */
    uint8_t pixels[] = {10,20,30,0,40,50,60,89};
    const uint8_t original[] = {10,20,30,0,40,50,60,89};
    LevelTexture t = {.format=TEX_RGBA8, .size=sizeof(pixels), .data=pixels};
    CharSection section = {.flags=BATCH_MASKED | BATCH_TWO_SIDED};
    Character c = {.textures=&t, .texture_count=1, .sections=&section, .section_count=1};
    enemy_prepare_materials(&c, ENEMY_ZK08);
    assert(memcmp(pixels, original, sizeof(pixels)) == 0);
    assert(section.flags == (BATCH_MASKED | BATCH_TWO_SIDED));
    enemy_prepare_materials(&c, ENEMY_ZK07);
    assert(pixels[3] == 255 && pixels[7] == 255);
    assert(pixels[0] == 10 && pixels[6] == 60);
    assert(section.flags == BATCH_TWO_SIDED);
    enemy_prepare_materials(&c, ENEMY_ZK07); /* idempotent for corrected exports */
    float defense_color[3];
    enemy_weaken_effect_color(ENEMY_ZK06, defense_color);
    assert(defense_color[0] == 1.0f && defense_color[2] == 0.0f);
    assert(fabsf(defense_color[1] - powf(150.0f / 255.0f, 1.0f / 2.2f)) < 0.001f);
    Enemy zk36 = {.type = ENEMY_ZK36, .state = EST_IDLE};
    const Enemy zk07 = {.type = ENEMY_ZK07, .state = EST_WEAK};
    assert(enemy_eye_pattern(&zk36) == 0 && enemy_eye_v(&zk36) == 0.0f);
    zk36.state = EST_DAMAGE;
    assert(enemy_eye_pattern(&zk36) == 1 && enemy_eye_v(&zk36) == -0.25f);
    zk36.state = EST_BACK_STOP;
    assert(enemy_eye_pattern(&zk36) == 2 && enemy_eye_v(&zk36) == -0.5f);
    assert(enemy_eye_v(&zk07) == -0.125f);
    if (argc > 1) {
        /* Photon export (MN9C v5): toon-shaded opaque body whose alpha carries the photon mask (>= 0.5, never
           discarded), unlit translucent glass; the legacy repair leaves it alone. */
        Character model; char error[256];
        assert(character_load(&model, argv[1], error, sizeof(error)) == 0);
        enemy_prepare_materials(&model, ENEMY_ZK07);
        assert(model.section_count == 3);
        const CharSection *body = &model.sections[0], *glass = &model.sections[2];
        assert(body->shade >= 0 && body->photon[2] > 1.0f && body->photon[0] == 0.0f);
        assert(!(body->flags & (BATCH_MASKED | BATCH_BLENDED)));
        assert((glass->flags & BATCH_ALPHA) && glass->shade < 0);
        int glowing = 0;
        const LevelTexture *tex = &model.textures[body->diffuse];
        for (size_t k = 3; k < tex->size; k += 4) {
            assert(tex->data[k] >= 128);
            glowing += tex->data[k] < 255;
        }
        assert(glowing > 0);
        tex = &model.textures[glass->diffuse];
        int clear = 0;
        for (size_t k = 3; k < tex->size; k += 4) clear += tex->data[k] < 128;
        assert(clear > 0);
        for (uint32_t i=0; i<model.section_count; i++)
            assert(!(model.sections[i].flags & BATCH_MASKED));
        character_free(&model);
    }
    const int types[] = {ENEMY_ZK07, ENEMY_ZK08, ENEMY_ZK05, ENEMY_ZK06, ENEMY_ZK01, ENEMY_ZK04, ENEMY_ZK09};
    Character container = {0};
    if (argc > 8) {
        char error[256];
        assert(character_load(&container, argv[8], error, sizeof(error)) == 0);
    }
    for (int argument = 1; argument < argc && argument <= 7; argument++) {
        Character model;
        char error[256];
        assert(character_load(&model, argv[argument], error, sizeof(error)) == 0);
        const int type = types[argument - 1];
        const Character *models[ENEMY_TYPES] = {0};
        models[type] = &model;
        if (container.bone_count) models[ENEMY_BOX] = &container;
        static Enemies enemies;
        Level level = {0};
        Player player = {.health = PLAYER_MAX_HEALTH};
        enemies_init(&enemies, &level, models);
        enemies.count = 0;
        const int index = enemies_spawn_plain(&enemies, type, 100, 300, 1, &player);
        assert(index >= 0);
        enemy_weaken(&enemies, index);
        Enemy *enemy = &enemies.e[index];
        int glowing = 0;
        for (uint32_t section = 0; section < model.section_count; section++) {
            const CharSection *material = &model.sections[section];
            if (material->photon[0] + material->photon[1] + material->photon[2] <= 0.0f) continue;
            assert(material->shade >= 0);
            assert(!(material->flags & (BATCH_MASKED | BATCH_BLENDED)));
            glowing++;
        }
        assert(glowing > 0);
        for (int frame = 0; frame < 120; frame++) {
            enemy->y += 2.0f;
            enemy->to.time += 1.0f / 60.0f;
            enemy->weak_time = frame / 60.0f;
            float actual[3], expected[3], tint[3];
            assert(enemy_socket(&enemies, enemy, "Center", expected));
            enemy_fx_weak_position(&enemies, enemy, actual);
            enemy_tint(enemy, tint);
            for (int axis = 0; axis < 3; axis++) {
                assert(fabsf(actual[axis] - expected[axis]) < 0.01f);
                assert(isfinite(tint[axis]) && tint[axis] >= 0.0f && tint[axis] <= 0.9f);
            }
        }
        printf("enemy %d: photon materials, weak pulse and Center attachment ok\n", type);
        character_free(&model);
    }
    character_free(&container);
    puts("enemy material regression passed");
    return 0;
}