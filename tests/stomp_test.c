#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "beck_fx.h"
#include "beck_sfx.h"
#include "stage_start.h"

static void colo_swoop(void) {
    static const float floor[][4] = {{0, 256, 5000, 256}};
    const Level lv = {.plane_x = 12.0f, .spawn_count = 1, .spawns = {{12, 1600, 320}},
                      .segment_count = 1, .segments = floor};
    static const StartFrame frames[249] = {[119] = {.events = START_EV_GO}, [128] = {.events = START_EV_PLAYER_START}};
    static const StartEffect movie = {.frame_count = 249, .fps = 60.0f, .frames = frames};
    const float dt = 1.0f / 60.0f;
    Player p;
    player_init(&p, &lv, NULL, 0);
    StageStart s;
    stage_start_init(&s, NULL, NULL, &movie, 1);
    stage_start_use_colo_swoop(&s);
    assert(stage_start_fade(&s) == 1.0f && stage_start_movie_frame(&s) == -1);
    int spawns = 0, starts = 0, lands = 0, handoffs = 0, at_cap = 0, saw_go = 0, saw_callback_locked = 0;
    float spawn_at = 0.0f;
    for (int f = 0; f < 240; f++) {
        stage_start_update(&s, NULL, &p, lv.plane_x, dt);
        assert(!(s.events & (STAGE_START_EV_CORE_START | STAGE_START_EV_CORE_END | STAGE_START_EV_BECK_APPEAR)));
        float core[3];
        assert(!stage_start_core(&s, core));
        if (s.events & STAGE_START_EV_COLO_SPAWN) {
            spawns++;
            spawn_at = s.t;
            assert(s.t >= 2.0f && s.t < 2.0f + dt);
            player_start_colo_swoop(&p, &lv);
            assert(p.plane_x == lv.plane_x && p.y == 1664.0f && p.z == 1664.0f && !p.grounded);
            assert(p.previous_y == p.y && p.previous_z == p.z);
        }
        assert(stage_start_beck_hidden(&s) == !spawns);
        const int movie_frame = stage_start_movie_frame(&s);
        if (movie_frame == 119) saw_go = 1;
        if (movie_frame == 128) {
            assert(saw_go && stage_start_locks_input(&s) && s.since_player < 0.0f);
            saw_callback_locked = 1;
        }
        if (s.events & STAGE_START_EV_PLAYER_START) {
            assert(s.t >= 3.5f && s.t < 3.5f + dt && p.grounded && p.swoop == SWOOP_NONE);
            handoffs++;
        }
        PlayerInput in = {.dash_pressed = 1, .climb = -1};
        stage_start_input(&s, &in);
        assert(in.dash_pressed == !!handoffs);
        const float before = p.z;
        player_update(&p, &lv, NULL, NULL, dt);
        if (spawns) assert(p.y == 1664.0f && p.z <= before && p.z >= 256.0f);
        if (p.swoop == SWOOP_DIVE) {
            assert(p.vz >= -1800.0f);
            at_cap |= p.vz == -1800.0f;
        }
        for (int i = 0; i < p.event_count; i++) {
            assert(p.events[i].type != PEV_RESPAWN);
            if (p.events[i].type == PEV_SWOOP_START) {
                assert(fabsf(s.t - spawn_at - 0.3f) < 2.0f * dt && p.vz == -1000.0f);
                starts++;
            }
            if (p.events[i].type == PEV_SWOOP_LAND) {
                assert(p.grounded && p.z == 256.0f && p.vz == 0.0f);
                lands++;
            }
        }
    }
    assert(spawns == 1 && starts == 1 && lands == 1 && handoffs == 1 && at_cap && saw_callback_locked);
    assert(p.grounded && p.swoop == SWOOP_NONE && !p.colo_swoop && p.vy == 0.0f && p.vz == 0.0f);
    assert(p.checkpoint[0] == 1600.0f && p.checkpoint[1] == 256.0f);
    stage_start_init(&s, NULL, NULL, &movie, 1);
    stage_start_use_colo_swoop(&s);
    stage_start_skip(&s);
    stage_start_update(&s, NULL, &p, lv.plane_x, dt);
    assert(!s.events && !stage_start_locks_input(&s) && !stage_start_beck_hidden(&s));
    player_free(&p);
    puts("Colosseum swoop: scripted reveal and descent, one impact, Ready/Go handoff without a Core");
}

/* Which voice an event or a new state calls for, and that a new one ends the last. */
static void ray_action_voices(void) {
    static const char *const names[] = {"voice_ray_jump", "voice_ray_claw", "voice_ray_bump", "voice_ray_flip_jump",
                                        "voice_ray_back_jump", "voice_ray_roll", "voice_ray_hurt",
                                        "voice_ray_w07_bomb0", "voice_ray_w07_bomb1", "voice_ray_w07_bomb2"};
    AudioCue cues[10] = {0};
    for (int i = 0; i < 10; i++) snprintf(cues[i].name, sizeof(cues[i].name), "%s", names[i]);
    AudioCue main_cue = {.name = "foot"};
    const AudioBank bank = {.cue_count = 1, .cues = &main_cue}, skin = {.cue_count = 10, .cues = cues};
    static AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_skin_bank(&mixer, &skin);
    static const struct { Player p; int voice; } cases[] = {
        {{.character = PLAYER_RAY, .event_count = 1, .events = {{.type = PEV_DASH_JUMP}}}, 0},
        {{.character = PLAYER_RAY, .attack = {.state = ATTACK_CLAW, .level = 1}}, -1},
        {{.character = PLAYER_RAY, .attack = {.state = ATTACK_CLAW, .level = 2}}, 1},
        {{.character = PLAYER_RAY, .attack = {.state = TACKLE_BUMP}}, 2},
        {{.character = PLAYER_RAY, .shift = SHIFT_REVERSE, .event_count = 1, .events = {{.type = PEV_SHIFT_JUMP}}}, 3},
        {{.character = PLAYER_RAY, .shift = SHIFT_BACK, .event_count = 1, .events = {{.type = PEV_SHIFT_JUMP}}}, 4},
        {{.character = PLAYER_RAY, .hang = HANG_ROLL}, 5},
        {{.character = PLAYER_RAY, .event_count = 1, .events = {{.type = PEV_HURT}}}, 6},
        {{.character = PLAYER_RAY, .attack = {.state = ATTACK_BOMB}, .combo = 19}, 7},
        {{.character = PLAYER_RAY, .attack = {.state = ATTACK_BOMB}, .combo = 20}, 8},
        {{.character = PLAYER_RAY, .attack = {.state = ATTACK_BOMB}, .combo = 40}, 9},
        {{.character = PLAYER_BECK, .event_count = 1, .events = {{.type = PEV_HURT}}}, -1},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
        BeckSfx sfx;
        beck_sfx_init(&sfx, &bank, &skin);
        for (int msg = 1; msg >= 0; msg--) {
            sfx.voice_attack = sfx.voice_hang = 0;
            const unsigned before = mixer.head;
            ray_voices(&sfx, &mixer, &cases[i].p, msg);
            assert(mixer.head == before + (!msg && cases[i].voice >= 0));
            if (mixer.head != before) assert(mixer.queue[before % 64].index == cases[i].voice);
        }
        if (cases[i].voice < 0) continue;
        const unsigned before = mixer.head;
        ray_voice(&sfx, &mixer, RAY_VOICE_HURT);
        assert(mixer.head == before + 2 && mixer.queue[(before + 1) % 64].index == 6);  /* stop, then play */
    }
    audio_shutdown(&mixer);
}

static void ray_cloak_voice(void) {
    enum { ON, OFF, VOICE };
    AudioCue cues[] = {{.name = "ray_w08_on"}, {.name = "ray_w08_off"}, {.name = "voice_ray_w08_start"}};
    const AudioBank bank = {0};
    AudioBank skin = {.cue_count = 3, .cues = cues};
    static AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_skin_bank(&mixer, &skin);
    BeckSfx sfx;
    beck_sfx_init(&sfx, &bank, &skin);
    assert(sfx.voice[RAY_VOICE_STEALTH] == AUDIO_SKIN_CUE + VOICE);

    const Character c = {0};
    Player p = {.character = PLAYER_RAY, .weapon = PLAYER_WEAPON_COUNTERSHADE, .event_count = 1};
    const struct { int type, shot, msg_open, voice, effect; } cases[] = {
        {PEV_STEALTH, STEALTH_FRESH,  0, 1, ON},
        {PEV_STEALTH, STEALTH_FRESH,  1, 0, ON},
        {PEV_STEALTH, STEALTH_RESUME, 0, 0, ON},
        {PEV_STEALTH, STEALTH_RESUME, 1, 0, ON},
        {PEV_STEALTH_END, -1,         0, 0, OFF},
        {PEV_STEALTH_END, -1,         1, 0, OFF},
    };
    audio_language_set(1);
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
        p.events[0] = (PlayerEvent){.type = cases[i].type, .shot = cases[i].shot};
        const unsigned before = mixer.head;
        beck_sfx_update_with_message(&sfx, &mixer, &bank, &p, &c, 1.0f / 60, cases[i].msg_open);
        assert(mixer.head == before + 1 + cases[i].voice);
        assert(mixer.queue[before % 64].index == cases[i].effect);
        if (cases[i].voice) {
            assert(mixer.queue[(before + 1) % 64].index == VOICE);
            assert(mixer.queue[(before + 1) % 64].language == 1);
        }
    }
    audio_language_set(0);

    /* Older Ray banks have both cloak effects but no voice. */
    skin.cue_count = VOICE;
    beck_sfx_init(&sfx, &bank, &skin);
    assert(sfx.voice[RAY_VOICE_STEALTH] < 0);
    p.events[0] = (PlayerEvent){.type = PEV_STEALTH, .shot = STEALTH_FRESH};
    const unsigned before = mixer.head;
    beck_sfx_update(&sfx, &mixer, &bank, &p, &c, 1.0f / 60);
    assert(mixer.head == before + 1 && mixer.queue[before % 64].index == ON);
    audio_shutdown(&mixer);
    puts("Ray cloak voice: fresh only, quiet during messages, cloak sounds preserved on old and new banks");
}

static void countershade_feedback(const char *character_path, const char *effects_path, const char *audio_path) {
    char error[256];
    Character c;
    EffectLibrary lib;
    AudioBank bank;
    assert(!character_load(&c, character_path, error, sizeof(error)));
    assert(!effects_load(&lib, effects_path, error, sizeof(error)));
    assert(!audio_load(&bank, audio_path, error, sizeof(error)));
    static EffectWorld w;
    fx_world_init(&w, &lib);
    const char *const burst[] = {"bs08_appear", "bs08_appear_fake", "bs08_blurring"};
    for (unsigned k = 0; k < sizeof(burst) / sizeof(*burst); k++) {
        const int system = effects_find(&lib, burst[k]);
        assert(system >= 0 && lib.systems[system].count);
        assert(fx_spawn(&w, system, (const float[3]){0, 0, 72}) >= 0);
    }

    const int cue = audio_find_cue(&bank, "player_confuse");
    assert(cue >= 0 && bank.cues[cue].variant_count == 1);
    const AudioVariant *variant = bank.cues[cue].variants;
    assert(variant->layer_count == 1 && variant->layers[0].loop);
    assert(fabsf(variant->layers[0].volume - .4875f) < 1e-5f);  /* The export folds all authored gains into one layer. */
    assert(fabsf(bank.waves[variant->layers[0].wave].duration - 1.486281f) < 1e-4f);
    AudioMixer mixer;
    audio_init(&mixer, &bank);
    int playing = 0;

    BeckFx fx;
    beck_fx_init(&fx, &lib);
    assert(fx.sys_confuse >= 0 && lib.systems[fx.sys_confuse].count);
    const Level lv = {.spawn_count = 1, .spawns = {{12, 1600, 320}}};
    Player p;
    player_init(&p, &lv, &c, 0);
    p.hidden = 0;
    p.confused = 10;
    float skin[128][12], model[12], center[3];
    character_pose(&c, &p.from, &p.to, p.blend, NULL, 0, 0, skin);
    player_model(&p, &lv, model);
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    const int handle = fx.confuse;
    assert(fx_active(&w, handle));
    const FxInstance *confuse = &w.inst[handle & 0xff];
    for (int frame = 0; frame < 600; frame++) {
        model[10] += 2;
        assert(character_socket(&c, "Center", (const float (*)[12])skin, model, center));
        beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
        assert(fx.confuse == handle && fx_active(&w, handle));
        assert(!memcmp(center, confuse->origin, sizeof(center)));
        fx_update(&w, 1.0f / 60);
        beck_confuse_sound(&mixer, &playing, 1);
    }
    assert(mixer.head == 1 && playing == cue + 1);
    unsigned particles = 0;
    for (unsigned k = 0; k < lib.systems[fx.sys_confuse].count; k++) particles += confuse->em[k].count;
    assert(particles > 0);
    static int16_t pcm[2 * AUDIO_RATE];
    for (int k = 0; k < 2; k++) audio_mix(&mixer, pcm, AUDIO_RATE);
    int voices = 0;
    for (int k = 0; k < AUDIO_VOICES; k++) if (mixer.voices[k].pcm || mixer.voices[k].stream) {
        assert(mixer.voices[k].cue == cue && mixer.voices[k].loop);
        voices++;
    }
    assert(voices == 1);  /* The clip is shorter than two seconds; only the loop can survive. */
    p.confused = 0;
    beck_fx_update(&fx, &w, &p, &c, (const float (*)[12])skin, model);
    assert(fx.confuse == -1 && !fx_active(&w, handle));
    beck_confuse_sound(&mixer, &playing, 0);
    beck_confuse_sound(&mixer, &playing, 0);
    assert(mixer.head == 2 && !playing);
    audio_mix(&mixer, pcm, 1);
    assert(!pcm[0] && !pcm[1]);
    for (int frame = 0; frame < 180; frame++) fx_update(&w, 1.0f / 60);
    assert(!fx_alive(&w, handle));
    audio_shutdown(&mixer);
    audio_free(&bank);
    player_free(&p);
    effects_free(&lib);
    character_free(&c);
    puts("Countershade feedback: retail effects, persistent Beck Center attachment and one confusion loop");
}

int main(int argc,char **argv) {
    if (argc == 5 && !strcmp(argv[1], "--countershade-feedback")) {
        countershade_feedback(argv[2], argv[3], argv[4]);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--ray-cloak-voice")) {
        ray_cloak_voice();
        ray_action_voices();
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--colo-swoop")) {
        colo_swoop();
        return 0;
    }
    assert(argc==4);Character c;EffectLibrary lib;char error[256];
    assert(!character_load(&c,argv[1],error,sizeof(error)));
    assert(!effects_load(&lib,argv[2],error,sizeof(error)));
    AudioBank bank;assert(!audio_load(&bank,argv[3],error,sizeof(error)));
    static AudioMixer mixer;audio_init(&mixer,&bank);
    BeckSfx sfx;beck_sfx_init(&sfx,&bank,NULL);assert(sfx.stomp>=0);
    static EffectWorld w;fx_world_init(&w,&lib);BeckFx fx;beck_fx_init(&fx,&lib);
    const float floor[][4]={{-5000,0,5000,0}};
    Level lv={.spawn_count=1,.segment_count=1,.segments=floor};lv.spawns[0][2]=64;
    Player p;player_init(&p,&lv,&c,0);p.respawn_pending=0;
    int lands=0;float skin[128][12],model[12];
    for(int f=0;f<100;f++) {
        PlayerInput in={.jump_pressed=f==0,.jump_held=f<15,.dash_pressed=f==15,.climb=f>=15?-1:0};
        player_update(&p,&lv,&c,&in,1.0f/60);
        player_model(&p,&lv,model);
        character_pose(&c,&p.from,&p.to,p.blend,&p.shot_anim,player_shot_weight(&p),BONE_SHOT,skin);
        beck_fx_update(&fx,&w,&p,&c,(const float (*)[12])skin,model);fx_update(&w,1.0f/60);
        for(int j=0;j<p.event_count;j++)if(p.events[j].type==PEV_SWOOP_LAND){
            lands++;printf("impact frame %d at %.1f\n",f,p.z);
            const unsigned before=mixer.head;
            beck_sfx_update(&sfx,&mixer,&bank,&p,&c,1.0f/60);
            assert(mixer.head==before+1);
            assert(mixer.queue[before%64].index==sfx.stomp);
            int found=0;
            for(int k=0;k<FX_MAX_INSTANCES;k++)if(w.inst[k].alive&&w.inst[k].system==fx.sys_swoop_smoke){
                assert(w.inst[k].priority==1 && w.inst[k].origin[2]>=p.z+8);
                found++;
            }
            assert(found==1);
        }
    }
    assert(lands==1);
    int sys=effects_find(&lib,"swoop_smoke");assert(sys>=0);
    fx_world_init(&w,&lib);
    float pos[3]={0,0,8};
    for(int i=0;i<FX_MAX_INSTANCES;i++)assert(fx_spawn(&w,fx.sys_vanish,pos)>=0);
    assert(fx_spawn_impact(&w,sys,pos)>=0);
    fx_update(&w,1.0f/60);
    fx_update(&w,1.0f/60); /* authored smoke emitters start after 0.03 seconds */
    static FxVertex verts[16384];FxDraw draws[128];uint32_t nv=0;
    const float cam[3]={-2100,0,390},right[3]={0,1,0},up[3]={0,0,1};
    assert(fx_build(&w,cam,right,up,verts,16384,draws,128,&nv)>0);
    /* The first draw must be the smoke sprite emitter, not the mesh spark burst. */
    assert(draws[0].texture==lib.emitters[lib.systems[sys].first+1].texture);
    unsigned above=0;for(unsigned i=0;i<draws[0].count;i++)if(verts[i].pos[2]>0&&verts[i].color[3])above++;
    assert(above>0);
    static int16_t pcm[48000*2];audio_mix(&mixer,pcm,48000);
    unsigned audible=0;for(unsigned i=0;i<96000;i++)if(pcm[i])audible++;
    assert(audible>0);
    puts("stomp: one impact cue, audible PCM, smoke above floor and ahead of mesh debris");
    audio_shutdown(&mixer);audio_free(&bank);
    player_free(&p);character_free(&c);effects_free(&lib);
}