/* Standalone regression for the Colosseum's shared kill-room entry and map handoff. */
#include <assert.h>
#include <stdio.h>

#include "boss_rush_stage.h"

#define DT (1.0f / 60.0f)

static EffectWorld world;

static void tick(TutorialBoss *boss, AudioMixer *mixer, Player *beck) {
    if (boss->stage_finish)
        tutorial_boss_update(boss, mixer, beck, NULL, NULL, &world, 0, 0, DT);
    else
        tutorial_boss_end_update(boss, mixer, 0, DT);
    int16_t pcm[2];
    audio_mix(mixer, pcm, 1);
}

static int audible(const AudioMixer *mixer, int cue) {
    for (int i = 0; i < AUDIO_VOICES; i++)
        if (mixer->voices[i].pcm && mixer->voices[i].cue == cue) return 1;
    return 0;
}

static void seed_finish(int skip, int rush, int challenge) {
    FxSystem systems[] = {{.name = "boss_space"}, {.name = "boss_xell"}, {.name = "unrelated"}};
    EffectLibrary library = {.system_count = 3, .systems = systems};
    CharClip clip = {.name = "Pl01_BossDead", .frames = 151, .rate = 30};
    Character model = {.clips = &clip, .clip_count = 1};
    int16_t sample = 100;
    AudioWave wave = {.duration = 9, .pcm = &sample, .frames = 1, .channels = 1, .rate = 48000};
    AudioVariant variant = {.weight = 1, .layer_count = 1, .layers = {{0, 1, 1, 1, 1}}};
    AudioCue cue = {.name = "boss_finish_voice", .variant_count = 1, .variants = &variant};
    AudioMusic music[] = {{.name = "boss", .eight_bit = -1}, {.name = "boss_defeat", .eight_bit = -1},
                          {.name = "menu", .eight_bit = -1}, {.name = "result", .eight_bit = -1}};
    AudioBank bank = {.waves = &wave, .wave_count = 1, .cues = &cue, .cue_count = 1,
                      .music = music, .music_count = 4};
    AudioMusic wurm = {.name = "bs13_battle_lp", .eight_bit = -1};
    const AudioBank stage = {.music = &wurm, .music_count = 1};
    AudioMixer mixer;
    Player beck = {.character = PLAYER_BECK, .y = 52800, .z = -700, .dashing = 1};
    BossBs05 trinity = {.state = BS05_DYING, .trinity = 1,
                       .d13 = {.phase = BS13_PHASE_SEED_FINISH, .final_reveal = 1, .ground = BS13_GROUND,
                               .trinity_origin = {0, 52864, -700}}};
    TutorialBoss boss;
    fx_world_init(&world, &library);
    const int unrelated = fx_spawn(&world, 2, trinity.d13.trinity_origin);
    audio_init(&mixer, &bank);
    const float full = mixer.music_volume;
    audio_play_music_from(&mixer, &stage, 0);  /* the Wurm's music leaves the mixer on the stage bank */
    tutorial_boss_init(&boss, &bank, &library, &model, NULL, NULL, NULL, NULL, &beck);
    boss.rush = rush;
    boss.challenge = challenge;
    trinity_start_seed_finish(&boss, &trinity, &mixer, &beck);
    assert(boss.step == BOSS_DEFEAT_OUT && boss.stage_finish && boss.hud_hidden && beck.demo);
    assert(!tutorial_boss_can_skip(&boss) && !arena_boss_gauge(STAGE_COLOSSEUM, &trinity));

    /* A hard cut: the next frame is the tunnel, without white. */
    tick(&boss, &mixer, &beck);
    assert(boss.step == BOSS_FINISH && boss.white == 0 && boss.black == 0 && tutorial_boss_can_skip(&boss));
    assert(boss.beck_clip_k == BB_FINISH && boss.beck_clips[BB_FINISH] == 0 && mixer.music_playing == 1 &&
           mixer.music_bank == &bank);
    const int space = boss.finish_fx[0], xell = boss.finish_fx[1];
    assert(fx_alive(&world, space) && fx_alive(&world, xell));
    for (int i = 0; i < 40; i++) tick(&boss, &mixer, &beck);
    assert(audible(&mixer, 0));
    if (skip) tutorial_boss_skip(&boss, &mixer);
    for (int i = 0; i < 300 && boss.step == BOSS_FINISH; i++) tick(&boss, &mixer, &beck);
    assert(boss.step == BOSS_FINISH_OUT && (skip ? boss.beck_t < 1 : boss.beck_t >= 5));
    for (int i = 0; i < 40 && boss.step == BOSS_FINISH_OUT; i++) tick(&boss, &mixer, &beck);
    assert(boss.step == BOSS_FINISH_RETURN && boss.white == 1 && !boss.stage_finish && !boss.finish_return_to_stage);
    assert(tutorial_boss_locks_input(&boss) && !tutorial_boss_outro(&boss) && !tutorial_boss_finished(&boss));
    assert(!tutorial_boss_result(&boss) && !tutorial_boss_message(&boss) && boss.beck_clip_k == -1);
    assert(!fx_alive(&world, space) && !fx_alive(&world, xell) && fx_alive(&world, unrelated));
    assert(!audible(&mixer, 0) && mixer.music_playing == -1);
    assert(beck.y == 52800 && beck.z == -700);

    /* Model the map handling BossKilledFinished and subsequently finishing cleanup. */
    trinity_return_seed_finish(&trinity, &beck);
    assert(trinity.d13.phase == BS13_PHASE_FINAL && trinity.d13.phase_t == 0);
    assert(beck.y == BS13_BECK_RETURN_Y && beck.z == BS13_GROUND && !beck.dashing);
    Camera cam = {0};
    const float sx = arena_boss_card_camera(STAGE_COLOSSEUM, &trinity, &cam);
    assert(sx == colo_camera_sx(45) && cam.pos[0] == -1980);
    tick(&boss, &mixer, &beck);
    assert(boss.white < 1 && boss.white > 0);
    for (int i = 0; i < 13 * 60 && !bs05_defeated(&trinity); i++) {
        const float before = trinity.d13.phase_t;
        trinity.d13.phase_t += DT;
        bs13_final_update(&trinity, before);
        tick(&boss, &mixer, &beck);
        if (boss.step_t < 1.45f) assert(mixer.music_playing == -1);
        if (boss.step_t > 1.55f) assert(mixer.music_playing == 2 && mixer.music_bank == &bank);
    }
    assert(mixer.music_volume == full);
    assert(bs05_defeated(&trinity) && boss.step == BOSS_FINISH_RETURN && boss.white == 0 && boss.clear_frame == -1);
    if (rush) {
        boss_rush_finish(STAGE_COLOSSEUM, &boss, &trinity, &mixer, &beck, NULL);
        assert(tutorial_boss_finished(&boss) && boss.epilogue_time == 0);
    } else {
        arena_boss_finish(STAGE_COLOSSEUM, &boss, &trinity, &mixer, &beck, NULL, 0, NULL, NULL);
        assert(boss.step == BOSS_CLEAR && boss.epilogue_time == 0);
        ColoFinal demo;
        if (colo_final_route(trinity.d13.final_reveal, challenge != 0)) colo_final_arm(&demo, &boss);
        int saw_results = 0;
        for (int i = 0; i < 30 * 60 && boss.step != BOSS_EPILOGUE && !tutorial_boss_finished(&boss); i++) {
            const int before = boss.step;
            tick(&boss, &mixer, &beck);
            if (boss.step == BOSS_RESULT && before != BOSS_RESULT) {
                saw_results = 1;
                assert(mixer.music_playing == 3 && mixer.music_bank == &bank && mixer.music_volume == full);
            }
            tutorial_boss_end_update(&boss, &mixer, 1, 0);
        }
        assert(saw_results == (challenge != 1));
        assert(boss.step == (challenge ? BOSS_FINISHED : BOSS_EPILOGUE));
    }
}

static void ray_seed_finish(int skip) {
    FxSystem systems[] = {{.name = "boss_space"}, {.name = "boss_xell"}, {.name = "unrelated"},
                         {.name = "ray_finish_space"}, {.name = "ray_finish_flame"}, {.name = "ray_finish_vanish"},
                         {.name = "ray_finish_laser"}, {.name = "ray_finish_final"}};
    EffectLibrary library = {.system_count = sizeof(systems) / sizeof(systems[0]), .systems = systems};
    CharClip clip = {.name = "Pl01_BossDead", .frames = 221, .rate = 30};
    Character model = {.clips = &clip, .clip_count = 1};
    int16_t pcm[2], sample = 100;
    AudioWave wave = {.duration = 9, .pcm = &sample, .frames = 1, .channels = 1, .rate = 48000};
    AudioVariant variant = {.weight = 1, .layer_count = 1, .layers = {{0, 1, 1, 1, 1}}};
    AudioCue cues[] = {{.name = "boss_finish_voice", .variant_count = 1, .variants = &variant},
                       {.name = "ray_finish_stance", .variant_count = 1, .variants = &variant},
                       {.name = "ray_finish_final", .variant_count = 1, .variants = &variant}};
    AudioMusic music[] = {{.name = "boss", .eight_bit = -1}, {.name = "ray_boss_defeat", .eight_bit = -1},
                          {.name = "result", .eight_bit = -1}};
    AudioBank bank = {.waves = &wave, .wave_count = 1, .cues = cues, .cue_count = 3, .music = music, .music_count = 3};
    AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_play_music(&mixer, 0);
    audio_mix(&mixer, pcm, 1);
    const float music_gain = mixer.music_volume;
    const float core_y = 52864, ground = BS13_GROUND;
    Player ray = {.character = PLAYER_RAY, .previous_y = core_y - 400, .y = core_y + 400,
                  .previous_z = ground + BS13_CORE_REST_Z - 64, .z = ground + BS13_CORE_REST_Z - 64, .swept_dash = 1};
    BossBs05 trinity = {.state = BS05_DYING, .trinity = 1,
                       .d13 = {.phase = BS13_PHASE_CORE, .wstate = BS13_W_CORE, .ground = ground,
                               .center_y = core_y, .worm_center = {12, core_y, ground + 500}, .ceil = ground + 900,
                               .wgoal = 1.0f}};
    trinity.d13.phase_t = bs13_core_land_time(&trinity.d13);
    /* Ray EX, Rush and synthetic paths keep the short fallback; neither starts Beck's cleanup. */
    for (int mode = 1; mode <= 2; mode++) {
        BossBs05 other = trinity;
        trinity_seed_routes(&other, PLAYER_RAY, mode == 1, mode == 2);
        bs13_update(&other, &ray, NULL, NULL, NULL, DT);
        for (int i = 0; i < 40 && other.d13.phase == BS13_PHASE_CORE; i++)
            bs13_update(&other, &ray, NULL, NULL, NULL, DT);
        assert(other.d13.phase == BS13_PHASE_FINAL && !other.d13.final_reveal && other.d13.fx_count == 1);
    }
    trinity_seed_routes(&trinity, PLAYER_RAY, 0, 0);
    bs13_update(&trinity, &ray, NULL, NULL, NULL, DT);
    assert(trinity.d13.core_hit);
    for (int i = 0; i < 40 && trinity.d13.phase == BS13_PHASE_CORE; i++)
        bs13_update(&trinity, &ray, NULL, NULL, NULL, DT);
    assert(trinity.d13.phase == BS13_PHASE_SEED_FINISH && !trinity.d13.final_reveal && !trinity.d13.fx_count);
    assert(trinity.d13.trinity_origin[0] == 12 && trinity.d13.trinity_origin[1] == core_y &&
           trinity.d13.trinity_origin[2] == ground + BS13_CORE_REST_Z);

    TutorialBoss boss;
    fx_world_init(&world, &library);
    const int unrelated = fx_spawn(&world, 2, trinity.d13.trinity_origin);
    tutorial_boss_init(&boss, &bank, &library, &model, NULL, NULL, NULL, NULL, &ray);
    trinity_start_seed_finish(&boss, &trinity, &mixer, &ray);
    assert(boss.step == BOSS_DEFEAT_OUT && boss.stage_finish && boss.hud_hidden && ray.demo);
    assert(!arena_boss_gauge(STAGE_COLOSSEUM, &trinity));
    tick(&boss, &mixer, &ray);
    tick(&boss, &mixer, &ray);
    assert(boss.step == BOSS_FINISH && boss.white == 0 && boss.black > .9f && tutorial_boss_can_skip(&boss));
    assert(boss.beck_clip_k == BB_FINISH && boss.beck_clips[BB_FINISH] == 0 && mixer.music_playing == 1);
    const int space = boss.finish_fx[0];
    assert(fx_alive(&world, space) && boss.finish_fx[1] == -1 && !tutorial_boss_message(&boss));
    const float matrix[12] = {1,0,0,0,1,0,0,0,1,0,-15008,16.1f};
    int stance = 0, changed = 0;
    for (int i = 0; i < 450 && boss.step == BOSS_FINISH; i++) {
        tick(&boss, &mixer, &ray);
        tutorial_boss_finish_effects(&boss, &world, &model, NULL, matrix, &mixer);
        if (boss.step != BOSS_FINISH) break;
        const uint32_t body = tutorial_boss_beck_body(&boss, &ray, &model);
        assert((body & ~CHAR_RAY_FINISH_LOOK) ==
               (CHAR_BODY_NORMAL | CHAR_RAY_ARMS(PLAYER_RAY_HAND_FORM, PLAYER_RAY_CLAW_FORM)));
        assert(!tutorial_boss_beck_photon(&boss, &ray));
        if (body & CHAR_RAY_FINISH_LOOK) changed = 1;
        else if (fx_alive(&world, boss.finish_fx[2])) stance = 1;
        if (skip && changed) tutorial_boss_skip(&boss, &mixer);
    }
    assert(boss.step == BOSS_FINISH_OUT && stance && changed);
    const int flame = boss.finish_fx[2];
    assert(fx_alive(&world, flame) && !audible(&mixer, 0) && audible(&mixer, 1));
    int vanishes = 0, shots = 0, final = 0;
    for (int i = 0; i < FX_MAX_INSTANCES; i++) if (world.inst[i].alive) {
        vanishes += world.inst[i].system == 5;
        shots += world.inst[i].system == 6;
        final += world.inst[i].system == 7;
        assert(world.inst[i].system != 0 && world.inst[i].system != 1);
    }
    assert(vanishes == (skip ? 0 : 9) && shots == (skip ? 0 : 7) && final == !skip);
    assert(audible(&mixer, 2) == !skip);
    const float pose = boss.beck_t;
    int fade = 0;
    while (boss.step == BOSS_FINISH_OUT && fade++ < 200) {
        tick(&boss, &mixer, &ray);
        assert(boss.beck_t == pose && boss.hud_hidden && !tutorial_boss_can_skip(&boss));
    }
    assert(abs(fade - 180) <= 1 && boss.step == BOSS_FINISH_RETURN && boss.white == 1);
    assert(!fx_alive(&world, space) && !fx_alive(&world, flame) && fx_alive(&world, unrelated));
    assert(!bs05_defeated(&trinity) && mixer.music_playing == 1);

    trinity_return_seed_finish(&trinity, &ray);
    assert(bs05_defeated(&trinity) && ray.y == core_y + 400 && ray.z == ground + BS13_CORE_REST_Z - 64);
    assert(!colo_final_route(trinity.d13.final_reveal, 0));
    arena_boss_finish(STAGE_COLOSSEUM, &boss, &trinity, &mixer, &ray, NULL, !skip, NULL, NULL);
    assert(boss.step == BOSS_CLEAR_DELAY && boss.clear_frame == -1);
    int delay = 0;
    while (boss.step == BOSS_CLEAR_DELAY && delay++ < 70) tick(&boss, &mixer, &ray);
    assert(abs(delay - 60) <= 1 && boss.step == BOSS_VOLUME && boss.white == 0);
    for (int i = 0; i < 15; i++) tick(&boss, &mixer, &ray);
    assert(boss.step == BOSS_VOLUME && fabsf(mixer.music_volume - music_gain * .5f) < .001f);
    int results = 0;
    for (int i = 0; i < 600 && !tutorial_boss_finished(&boss); i++) {
        const int before = boss.step;
        tutorial_boss_end_update(&boss, &mixer, 1, DT);
        audio_mix(&mixer, pcm, 1);
        assert(boss.clear_frame == -1 && boss.step != BOSS_EPILOGUE);
        if (boss.step == BOSS_RESULT && before != BOSS_RESULT) {
            results++;
            assert(boss.result.active && mixer.music_playing == 2 && mixer.music_volume == music_gain);
        }
    }
    assert(results == 1 && tutorial_boss_finished(&boss));
}

static void ray_finish_assets(const char *path) {
    Character ray;
    char error[256];
    const int loaded = character_load(&ray, path, error, sizeof(error));
    if (loaded) fprintf(stderr, "%s\n", error);
    assert(!loaded);
    const int clip = character_clip(&ray, "Pl01_BossDead");
    assert(clip >= 0 && character_clip_length(&ray, clip) >= 7.3f);
    Player player = {.character = PLAYER_RAY};
    const TutorialBoss boss = {.ray = 1, .step = BOSS_FINISH, .beck_t = 1.505f};
    const uint32_t body = tutorial_boss_beck_body(&boss, &player, &ray);
    int body_slots = 0, hand = 0, claw = 0;
    for (uint32_t i = 0; i < ray.section_count; i++) {
        const CharSection *s = &ray.sections[i];
        if (!character_section_visible(s, 0, body)) continue;
        assert(s->dash >= 0 && (uint32_t)s->dash < ray.texture_count && s->dash != s->diffuse);
        if (s->flags & CHAR_RAY_ARM_LEFT) hand++;
        else if (s->flags & CHAR_RAY_ARM_RIGHT) claw++;
        else body_slots++;
    }
    assert(body_slots == 9 && hand == 1 && claw == 1);
    character_free(&ray);
}

int main(int argc, char **argv) {
    if (argc == 2) {
        ray_finish_assets(argv[1]);
        puts("trinity_seed_finish_test: Ray finisher assets ok");
        return 0;
    }
    seed_finish(0, 0, 0);
    seed_finish(1, 0, 0);
    seed_finish(1, 1, 0);
    seed_finish(1, 0, 1);
    seed_finish(1, 0, 2);
    ray_seed_finish(0);
    ray_seed_finish(1);
    assert(!colo_cleanup_route(PLAYER_RAY, 0) && !colo_cleanup_route(PLAYER_BECK, 1));
    TutorialBoss boss = {0};
    const BossBs05 trinity = {.state = BS05_DEAD, .trinity = 1};
    const Player ray = {.character = PLAYER_RAY};
    arena_boss_finish(STAGE_COLOSSEUM, &boss, &trinity, NULL, &ray, NULL, 0, NULL, NULL);
    assert(boss.step == BOSS_CLEAR && !boss.stage_finish && !colo_final_route(trinity.d13.final_reveal, 0));
    puts("trinity_seed_finish_test: ok");
    return 0;
}
