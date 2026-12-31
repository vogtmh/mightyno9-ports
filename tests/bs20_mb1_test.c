#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "arena_boss.h"

static const float dt = 1.0f / 60;
static MessagePage pages[] = {
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Call", "MS0000", ""},
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CONNECTION, "Beck", "A predator...?", ""},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Call", "Professor, how should--", ""},
    {MSG_CHARA_BOSS, 3, MSG_WINDOW_CAPTION, "Ray", "SILENCE!", ""},
    {MSG_CHARA_NPC, 1, MSG_WINDOW_CONNECTION, "Call", "[STATIC NOISE]", ""},
    {MSG_CHARA_PLAYER, 1, MSG_WINDOW_CAPTION, "Beck", "I lost my comm link...?", ""},
    {MSG_CHARA_BOSS, 3, MSG_WINDOW_CAPTION, "Ray", "I...am...Ray.", ""},
    {MSG_CHARA_BOSS, 3, MSG_WINDOW_CAPTION, "Ray", "Who are YOU?!", ""},
};

static StageDialogue script(int count) {
    return (StageDialogue){.pages = pages, .page_count = 8, .message_count = 2,
        .messages = {{.id = 0, .count = 1, .kind = DIALOGUE_TOUCH, .delay = 0.1f,
                      .box = {BS20_MB1_BECK_Y - 10, 0, BS20_MB1_BECK_Y + 10, 100}},
                     {.id = 1, .first = 1, .count = count, .kind = DIALOGUE_AFTER, .after = 0, .delay = 0.1f}}};
}

typedef struct {
    BossBs05 boss;
    Player player;
    StageDialogueRun run;
    int health;
} Intro;

static void start(Intro *f, const StageDialogue *data, const AudioBank *bank) {
    memset(f, 0, sizeof(*f));
    static const float floors[][4] = {{0, 0, 10000, 0}, {12000, 0, 13500, 0}};
    static const Level level = {.segments = floors, .segment_count = 2, .spawn_count = 1,
                         .spawns = {{0, BS20_MB1_TRIGGER_Y - 170, 64}}};
    player_init(&f->player, &level, NULL, 0);
    bs20_init_stage(&f->boss, &f->player.grid, &level, NULL, &f->player);
    assert(f->boss.d20.encounter == 1);
    bs05_start(&f->boss, NULL, NULL, &f->player.grid);
    stage_dialogue_reset(&f->run, data, bank, bank);
    f->health = BS20_MB_HEALTH;
}

static void tick(Intro *f, AudioMixer *mixer) {
    static const Character character;
    if (bs20_scripted_walk(&f->boss)) {
        const PlayerInput input = {.move = 1};
        player_update(&f->player, f->boss.level, &character, &input, dt);
    }
    f->boss.hold = bs20_hold(&f->boss, &f->run);
    bs20_update(&f->boss, &f->player, NULL, mixer, &f->health, dt);
    bs20_talk(&f->boss, &f->run);
    stage_dialogue_update(&f->run, mixer, &f->player, 1, dt);
    bs20_mb1_dialogue(&f->boss, &f->run, mixer);
    bs20_mb2_dialogue(&f->boss, &f->run);
    bs20_last_dialogue(&f->boss, &f->run);
    if (mixer) {
        int16_t out[2];
        audio_mix(mixer, out, 1);
    }
}

static int jamming(const AudioMixer *mixer) {
    for (int i = 0; i < AUDIO_VOICES; i++)
        if (mixer->voices[i].pcm && mixer->voices[i].cue == AUDIO_BANK_CUE) return 1;
    return 0;
}

static void intro_with_pages(AudioMixer *mixer, const AudioBank *bank) {
    Intro f;
    const StageDialogue data = script(7);
    start(&f, &data, bank);
    int heralds = 0, returns = 0, howls = 0, was_howling = 0, ended = 0;
    for (int i = 0; i < 2000 && f.boss.state == BS05_INTRO; i++) {
        tick(&f, mixer);
        const Bs20Data *d = &f.boss.d20;
        const int page = stage_dialogue_end_page(&f.run, 1);
        if (page == 1 || page == 5) {
            assert(!strcmp(d->anim, "Bs20_HowlingHerald") && !d->howl);
            assert(f.run.msg.state == (page == 1 ? MSG_CLOSING : MSG_SHOWING));
            if (mixer) assert(jamming(mixer) == (page == 1 && audio_find_cue(bank, "bs20_jamming") >= 0));
            heralds++;
        }
        if (page == 2 || f.run.ended_id == 1) {
            assert(!strcmp(d->anim, "Bs20_Demo_HowlingReturn") && !d->howl);
            returns++;
        }
        if (d->howl && !was_howling) {
            assert(!strcmp(d->anim, "Bs20_Howling") && heralds > howls);
            howls++;
        }
        was_howling = d->howl;
        ended |= f.run.ended_id == 1;
        if (!ended || !strcmp(d->anim, "Bs20_Demo_HowlingReturn"))
            assert(f.boss.state == BS05_INTRO && d->no_hit && d->battle_time == BS20_BATTLE_TIME);
    }
    assert(heralds == 2 && howls == 2 && returns == 2 && ended);
    assert(f.boss.state == BS20_S(6) && !f.boss.d20.howl && !f.boss.d20.no_hit);
    player_free(&f.player);
}

static void skip_intro(AudioMixer *mixer, const AudioBank *bank) {
    const StageDialogue data = script(7);
    for (int moment = 0; moment < 4; moment++) {
        Intro f;
        start(&f, &data, bank);
        for (int i = 0; i < 360 && !stage_dialogue_busy(&f.run, 0); i++) tick(&f, mixer);
        assert(!f.boss.walk_in && stage_dialogue_busy(&f.run, 0));
        for (int i = 0; i < 1200 && ((moment == 1 && f.run.ended_id != 0) ||
                                    (moment == 2 && !jamming(mixer)) ||
                                    (moment == 3 && !f.boss.d20.howl)); i++) tick(&f, mixer);
        if (!moment) assert(f.run.current < 0 && stage_dialogue_busy(&f.run, 0));
        if (moment == 1) assert(f.run.current < 0 && f.boss.d20.scene_step == BS20_MB1_CAM_OUT &&
                                !stage_dialogue_busy(&f.run, 1));
        if (moment == 2) assert(jamming(mixer) && stage_dialogue_busy(&f.run, 1));
        if (moment == 3) assert(f.boss.d20.howl && stage_dialogue_busy(&f.run, 1));
        assert(bs20_mb1_skip(&f.boss, &f.run, mixer));
        tick(&f, mixer);
        assert(f.boss.state == BS20_S(6) && !f.boss.d20.howl && !jamming(mixer));
        assert(!bs20_hold(&f.boss, &f.run) && !stage_dialogue_open(&f.run));
        assert(f.run.ended_id < 0 && stage_dialogue_end_page(&f.run, 1) < 0);
        player_free(&f.player);
    }
}

static void older_or_suppressed_dialogue(void) {
    const StageDialogue old = script(3), full = script(7);
    for (int mode = 0; mode < 3; mode++) {
        Intro f;
        start(&f, mode == 0 ? NULL : mode == 1 ? &old : &full, NULL);
        if (mode == 2) f.run.conditions = DIALOGUE_RAY_PLAYER;
        int howl_frames = 0;
        for (int i = 0; i < 2000 && f.boss.state == BS05_INTRO; i++) {
            tick(&f, NULL);
            howl_frames += f.boss.d20.howl;
            if (mode == 2) assert(strcmp(f.boss.d20.anim, "Bs20_Demo_HowlingReturn"));
        }
        assert(f.boss.state == BS20_S(6));
        assert(mode == 2 ? !howl_frames : howl_frames >= 72 && howl_frames <= 73);
        player_free(&f.player);
    }
}

static void warehouse_door(void) {
    BossBs05 boss = {0};
    float t, model[12];
    bs20_mb1_door_pose(&boss, 0, 0.6f, &t, model);
    assert(t == 0 && model[10] == BS20_MB1_GATE_Y && model[11] == BS20_MB1_GATE_Z);
    boss.state = BS05_INTRO;
    boss.d20.encounter = 1;
    boss.walk_in = 1;
    bs20_mb1_door_update(&boss, NULL, 0.6f, 0.6f);
    assert(boss.d20.mb1_door_open && boss.d20.mb1_door_t == 0.6f);
    boss.state = BS20_S(6);
    bs20_mb1_door_update(&boss, NULL, 0.6f, 0.3f);
    assert(!boss.d20.mb1_door_open && boss.d20.mb1_door_t == 0.3f);
    bs20_mb1_door_update(&boss, NULL, 0.6f, 0.3f);
    assert(boss.d20.mb1_door_t == 0);
}

static void warehouse_entrance(void) {
    Intro f;
    const StageDialogue data = script(7);
    start(&f, &data, NULL);
    const float from = f.player.y;
    assert(f.boss.walk_in && f.boss.d20.hidden && !bs20_mb1_skip(&f.boss, &f.run, NULL));
    int walked = 0;
    for (int i = 0; i < 240 && f.boss.walk_in; i++) {
        const int walking = bs20_scripted_walk(&f.boss);
        const float y = f.player.y;
        tick(&f, NULL);
        assert(!player_has_event(&f.player, PEV_WARP));
        if (!walking) assert(f.player.y == y && y == from);
        else {
            assert(f.player.y >= y && f.player.y - y < 10);
            walked += f.player.y > y;
        }
    }
    assert(walked > 60 && !f.boss.walk_in && f.player.y >= BS20_MB1_BECK_Y && f.player.y < BS20_MB1_BECK_Y + 10);
    assert(!f.boss.d20.hidden && f.player.vy == 0);
    assert(f.boss.d20.scene_step == BS20_MB1_CAM_IN && f.boss.facing == 1);
    const Camera follow = {.pos = {-1500, 3900, 10}, .yaw = .1f};
    Camera cam = follow;
    arena_boss_mb1_camera_capture(&f.boss, &cam);
    cam.pos[1] += 10;
    const float base = arena_boss_card_camera(STAGE_RAY, &f.boss, &cam);
    assert(cam.pos[1] == follow.pos[1]);
    int turn_in = 0, turn_out = 0;
    for (int i = 0; i < 180 && !stage_dialogue_busy(&f.run, 0); i++) {
        tick(&f, NULL);
        if (f.boss.d20.scene_step == BS20_MB1_TURN_IN) {
            assert(!strcmp(f.boss.d20.anim, "Bs20_Demo_TurnIn") && f.boss.facing == 1);
            cam = follow;
            assert(arena_boss_card_camera(STAGE_RAY, &f.boss, &cam) > 2.4f);
            assert(fabsf(cam.pos[1] - 4527.157f) < .01f && cam.yaw == 0);
            turn_in++;
        } else if (f.boss.d20.scene_step == BS20_MB1_TURN_OUT) {
            assert(!strcmp(f.boss.d20.anim, "Bs20_Demo_TurnOut") && f.boss.facing == -1);
            turn_out++;
        }
    }
    assert(turn_in >= 17 && turn_out > 15 && !strcmp(f.boss.d20.anim, "Bs20_RecklessStay") && f.boss.facing == -1);
    assert(stage_dialogue_busy(&f.run, 0) && f.run.current < 0);
    for (int i = 0; i < 500 && f.boss.d20.scene_step != BS20_MB1_CAM_OUT; i++) tick(&f, NULL);
    assert(f.boss.d20.scene_step == BS20_MB1_CAM_OUT && f.run.ended_id == 0);
    int returning = 0;
    while (f.boss.d20.scene_step == BS20_MB1_CAM_OUT && returning < 100) {
        assert(!stage_dialogue_busy(&f.run, 1) && f.boss.state == BS05_INTRO);
        cam = follow;
        const float sx = arena_boss_card_camera(STAGE_RAY, &f.boss, &cam);
        if (++returning == 31) assert(sx > base && sx < 2.414f && fabsf(cam.pos[1] - 4213.58f) < .02f);
        tick(&f, NULL);
    }
    assert(returning >= 60 && returning <= 61 && stage_dialogue_busy(&f.run, 1));
    player_free(&f.player);
}

static void warehouse_outro(int skip) {
    Intro f;
    start(&f, NULL, NULL);
    f.boss.state = BS20_S(6);
    f.boss.y = 3900;
    f.player.y = 4300;
    bs20_enter(&f.boss, &f.player, 2);
    assert(bs20_mb1_outro(&f.boss) && f.boss.d20.hidden && !bs20_mb1_outro_skip(&f.boss));
    unsigned effects = 0;
    int standoff = 0, cut = 0, white = 0, swapped = 0, jumped = 0, top_pose = 0, reveal_howl = 0;
    int return_frames = 0, walk_frames = 0, black_frames = 0, warped = 0, landed = 0, fell_inside = 0;
    float last_jump_y = 4425.9897f, last_drop_z = 0;
    static const Character character;
    for (int frame = 0; frame < 60 * 30 && bs20_mb1_outro(&f.boss); frame++) {
        const int walking = bs20_scripted_walk(&f.boss);
        f.player.demo = !walking;
        const PlayerInput input = {.move = walking};
        player_update(&f.player, f.boss.level, &character, &input, dt);
        if (warped && player_has_event(&f.player, PEV_LAND)) landed++;
        bs20_update(&f.boss, &f.player, NULL, NULL, &f.health, dt);
        Bs20Data *d = &f.boss.d20;
        if (d->scene_step == BS20_MB1_BLACK) {
            assert(arena_boss_black(&f.boss) == 1);
            assert(f.player.y == BS20_MB1_BECK_Y && f.boss.y == BS20_MB1_BOSS_Y && d->hidden);
        }
        if (d->scene_step == BS20_MB1_STANDOFF) {
            standoff = 1;
            assert(!(d->progress & 1) && !d->hidden && !d->howl && effects == 0);
            if (skip == 1) assert(bs20_mb1_outro_skip(&f.boss));
        }
        if (d->scene_step == BS20_MB1_VANISH && d->scene_t >= .5f) {
            assert(d->hidden);
            Camera cam = {0};
            assert(arena_boss_card_camera(STAGE_RAY, &f.boss, &cam) > 2.4f);
            assert(cam.pos[0] > 170 && cam.yaw > .5f && cam.pitch > .25f);
            cut = 1;
        }
        assert(bs20_mb1_beam(&f.boss) == (d->scene_step == BS20_MB1_BEAM || d->scene_step == BS20_MB1_WHITE_OUT));
        if (d->scene_step == BS20_MB1_WHITE_OUT) {
            assert(!(d->progress & 1) && !bs20_mb1_outro_skip(&f.boss));
            assert(!strcmp(d->anim, "Bs20_AirRayOmenLoop"));
            white |= arena_boss_white(&f.boss) > .95f;
        }
        if ((d->progress & 1) && !swapped) {
            assert(skip == 1 ? d->scene_step == BS20_MB1_SKIP_REVEAL && arena_boss_white(&f.boss) == 1
                        : d->scene_step == BS20_MB1_REVEAL && arena_boss_white(&f.boss) == 1);
            swapped = 1;
        }
        for (int k = 0; k < d->fx_count; k++) {
            if (!strcmp(d->fx[k], "bs20_laser_demo")) {
                assert(cut && !(d->progress & 1) && !(effects & 1));
                assert(d->fx_pos[k][0] == BS20_MB1_LASER_X && d->fx_pos[k][2] > BS20_MB1_LASER_Z);
                effects |= 1;
            } else if (!strcmp(d->fx[k], "floor_destruction")) {
                assert(white && swapped && effects == 1);
                effects |= 2;
            }
        }
        d->fx_count = d->se_count = 0;
        if (d->scene_step == BS20_MB1_REVEAL && d->howl) {
            reveal_howl = 1;
            if (skip == 2) assert(bs20_mb1_outro_skip(&f.boss));
        }
        if (d->scene_step == BS20_MB1_JUMP) {
            jumped |= f.boss.z > d->ground + BS20_MB1_REVEAL_HEIGHT + 100;
            top_pose |= !strcmp(d->anim, "Pl03_W00_JumpTop");
            assert(f.boss.y <= last_jump_y && f.boss.y >= 4071.0923f);
            last_jump_y = f.boss.y;
        }
        if (d->scene_step == BS20_MB1_EXIT_CAMERA) {
            Camera cam = {.pos = {-1500, 3900, 0}};
            const float sx = arena_boss_card_camera(STAGE_RAY, &f.boss, &cam);
            assert(fabsf(f.boss.y - 4071.0923f) < .02f);
            if (++return_frames == 1) {
                assert(!d->hidden && f.boss.z <= BS20_MB1_HOLE_Z && f.boss.vz < 0);
                assert(fabsf(last_jump_y - 4071.0923f) < 5.0f);
            } else if (!d->hidden) {
                assert(f.boss.z < last_drop_z);
                fell_inside = 1;
            } else assert(f.boss.z + BS20_MB1_DROP_CLEARANCE <= d->ground);
            last_drop_z = f.boss.z;
            if (return_frames == 31) assert(d->hidden && sx < 2.414f && fabsf(cam.pos[1] - 4125.5785f) < .02f);
            assert(f.player.y == BS20_MB1_BECK_Y);
        }
        if (walking) {
            assert(return_frames >= 60 && !warped);
            if (f.player.y > BS20_MB1_BECK_Y) walk_frames++;
        }
        if (d->scene_step == BS20_MB1_EXIT_BLACK) {
            assert(f.player.y >= BS20_MB1_EXIT_MARK_Y && f.player.y < BS20_MB1_EXIT_MARK_Y + 10);
            assert(walk_frames > 40 && arena_boss_black(&f.boss) == 1);
            black_frames++;
        }
        if (player_has_event(&f.player, PEV_WARP)) {
            if (d->scene_step != BS20_MB1_BLACK) {
                assert(f.player.y == BS20_MB1_EXIT_Y && !f.player.grounded && ++warped == 1);
                assert(f.player.facing == 1);
                assert(skip ? f.player.z == BS20_MB1_SKIP_Z : f.player.z == BS20_MB1_DROP_Z);
                assert(skip ? !black_frames : black_frames >= 150 && arena_boss_black(&f.boss) == 1);
            }
        }
    }
    assert(standoff && swapped);
    assert(skip == 1 ? effects == 0 && !cut && !reveal_howl : effects == 3 && cut && white && reveal_howl);
    assert(skip ? !jumped && !top_pose && !fell_inside : jumped && top_pose && fell_inside);
    assert(f.boss.state == BS05_IDLE && !bs20_can_enter(&f.boss, &f.player));
    assert(warped == 1 && landed == 1 && f.player.grounded);
    assert(f.player.y == BS20_MB1_EXIT_Y && f.player.z == 0 && f.player.facing == 1);
    if (skip) assert(!return_frames && !walk_frames);
    player_free(&f.player);
}

static void warehouse_beam(void) {
    static FxSystem system = {.name = "bs20_laser_demo", .count = 1};
    static FxEmitter emitter = {.flags = FXF_LOCAL | FXF_KILL_ON_DEACTIVATE};
    static const EffectLibrary library = {.system_count = 1, .systems = &system, .emitters = &emitter};
    static EffectWorld world;
    int32_t parent = -1;
    float inv_bind[1][12] = {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
    const float frames[] = {0, 0, 0, 1, 5, 6, 7, 0, 0, 0, 1, 25, 30, 35};
    CharClip clip = {.name = "Bs20_AirRayOmenLoop", .frames = 2, .rate = 1, .data = frames};
    CharSocket socket = {.name = "Mouth", .pos = {11, 12, 100}};
    Character model = {.bone_count = 1, .parents = &parent, .inv_bind = inv_bind, .clips = &clip,
                       .clip_count = 1, .sockets = &socket};
    for (int kind = 0; kind < 3; kind++) {
        Intro f;
        start(&f, NULL, NULL);
        f.boss.state = BS20_S(6);
        bs20_enter(&f.boss, &f.player, 2);
        f.boss.d6.model = kind ? &model : NULL;
        model.socket_count = kind == 2;
        f.boss.facing = -1;
        f.boss.y = BS20_MB1_LASER_Y;
        f.boss.z = BS20_MB1_LASER_Z;
        Bs20Data *d = &f.boss.d20;
        bs20_mb1_step(d, BS20_MB1_LASER_OMEN);
        d->anim_t = .3f;
        fx_world_init(&world, &library);
        bs20_mb1_outro_update(&f.boss, &f.player, NULL, dt);
        bs20_effects(&f.boss, &world, NULL, &f.player);
        const int beam = d->demo_beam_fx;
        assert(d->scene_step == BS20_MB1_BEAM && fx_alive(&world, beam));
        FxInstance *in = &world.inst[beam & 255];
        const float origin[3] = {f.boss.plane_x + BS20_MB1_LASER_X - (kind == 2 ? 16 : 0),
                                 f.boss.y - (kind == 2 ? 18 : 0),
                                 f.boss.z + (kind == 2 ? 102 : kind == 1 ? 55 : 60)};
        for (int i = 0; i < 3; i++) assert(fabsf(in->origin[i] - origin[i]) < .001f);
        const float dy = BS20_MB1_LASER_AIM_Y - origin[1], dz = BS20_MB1_LASER_AIM_Z - origin[2];
        const float len = hypotf(dy, dz);
        assert(fabsf(in->rot[1] - dy / len) < .0001f && fabsf(in->rot[2] - dz / len) < .0001f);
        assert(in->rot[3] < -.999f); /* Authored yaw, not the equivalent forward with a 180-degree roll. */
        d->anim_t = 1;
        f.boss.y += 40;
        bs20_mb1_step(d, BS20_MB1_WHITE_OUT);
        bs20_effects(&f.boss, &world, NULL, &f.player);
        assert(d->demo_beam_fx == beam && in->active);
        for (int i = 0; i < 3; i++) assert(fabsf(in->origin[i] - origin[i]) < .001f);
        bs20_mb1_step(d, BS20_MB1_REVEAL);
        bs20_effects(&f.boss, &world, NULL, &f.player);
        assert(d->demo_beam_fx == -1 && !in->active);
        player_free(&f.player);
    }
}

static void mb2_start(Intro *f, Crates *crates, const StageDialogue *data) {
    memset(f, 0, sizeof(*f));
    memset(crates, 0, sizeof(*crates));
    static const float floors[][4] = {{37000, 0, 41000, 0}};
    static const Level level = {.segments = floors, .segment_count = 1, .spawn_count = 1,
                                .spawns = {{0, BS20_MB2_TRIGGER_Y - 70, 64}}};
    player_init(&f->player, &level, NULL, 0);
    f->boss.d20.progress = 1;
    bs20_init_stage(&f->boss, &f->player.grid, &level, NULL, &f->player);
    assert(f->boss.d20.encounter == 2);
    bs05_start(&f->boss, NULL, crates, &f->player.grid);
    stage_dialogue_reset(&f->run, data, NULL, NULL);
    f->health = BS20_MB_HEALTH;
}

static void mb2_intro(int skip) {
    Intro f;
    static Crates crates;
    const StageDialogue data = {.pages = pages, .page_count = 8, .message_count = 1,
        .messages = {{.id = 2, .first = 3, .count = 4, .kind = DIALOGUE_TOUCH, .delay = 1}}};
    mb2_start(&f, &crates, &data);
    assert(f.boss.d20.hidden && f.boss.facing == 1 && crates.wall_count == 0);
    int turned = 0, herald = 0, recovered = 0;
    float white = 0;
    for (int i = 0; i < 1600 && f.boss.state == BS05_INTRO; i++) {
        assert(crates.wall_count == 0);
        tick(&f, NULL);
        assert(!player_has_event(&f.player, PEV_WARP));
        if (f.boss.d20.scene_step == BS20_MB2_TURN_OUT) {
            turned = 1;
            assert(f.player.y >= BS20_MB2_BECK_Y && f.boss.facing == -1);
        }
        if (stage_dialogue_end_page(&f.run, 2) == 2) {
            herald++;
            assert(f.boss.d20.scene_step == BS20_MB2_HERALD);
            if (skip) assert(bs20_mb2_intro_skip(&f.boss, &f.run, NULL));
        }
        if (f.boss.d20.scene_step == BS20_MB2_RECOVER) recovered = 1;
        white = fmaxf(white, arena_boss_white(&f.boss));
    }
    assert(turned && herald == 1 && recovered == !skip && white == (float)skip);
    assert(f.boss.state == BS20_S(6) && crates.wall_count == 2 && !f.boss.d20.no_hit);
    assert(f.boss.d20.battle_time == 60);
    player_free(&f.player);
}

static void mb2_outro(int skip) {
    Intro f;
    static Crates crates;
    mb2_start(&f, &crates, NULL);
    bs20_debug_fight(&f.boss, &f.player, &crates, &f.player.grid);
    f.boss.y = 38900;
    f.player.y = 39100;
    if (skip) {
        f.boss.d20.battle_time = 0;
        assert(bs20_check_battle_end(&f.boss, &f.player));
    } else {
        bs20_damage(&f.boss, &f.player, 100, f.player.y, f.health, 0);
        assert(f.boss.state == BS20_S(67));
        for (int i = 0; i < 10 && !bs20_mb2_outro(&f.boss); i++) tick(&f, NULL);
    }
    assert(bs20_mb2_outro(&f.boss) && f.boss.d20.hidden);
    assert(!bs20_mb2_outro_skip(&f.boss, NULL));
    int reset = 0, standoff = 0, dashed = 0, release_frames = 0;
    float white = 0;
    for (int i = 0; i < 900 && bs20_mb2_outro(&f.boss); i++) {
        assert(crates.wall_count == 2);
        f.player.event_count = 0;
        tick(&f, NULL);
        if (player_has_event(&f.player, PEV_WARP)) {
            reset++;
            assert(arena_boss_black(&f.boss) == 1 && f.boss.d20.hidden);
            assert(f.player.y == BS20_MB2_BECK_Y && f.boss.y == BS20_MB2_BOSS_Y);
        }
        if (f.boss.d20.scene_step == BS20_MB2_STANDOFF) {
            standoff++;
            assert(!f.boss.d20.hidden && f.boss.facing == -1);
            if (skip) assert(bs20_mb2_outro_skip(&f.boss, NULL));
        }
        if (f.boss.d20.scene_step == BS20_MB2_DASH_START && f.boss.y > BS20_MB2_BOSS_Y) dashed++;
        if (f.boss.d20.scene_step == BS20_MB2_RELEASE) {
            release_frames++;
            assert(f.boss.y >= BS20_MB2_LEAVE_Y);
        }
        white = fmaxf(white, arena_boss_white(&f.boss));
    }
    assert(reset == 1 && white == (float)skip);
    assert(skip ? standoff == 1 && !dashed && !release_frames : standoff >= 120 && dashed > 0 && release_frames >= 60);
    assert(f.boss.state == BS05_IDLE && f.boss.d20.progress == 3 && !crates.wall_count);
    assert(f.player.y == BS20_MB2_BECK_Y);
    player_free(&f.player);
}

static void mb2_interrupted_floor_effects(const EffectLibrary *library) {
    static FxSystem systems[] = {{.name = "bs20_shockwave", .count = 1}, {.name = "bs20_laser_hit", .count = 1}};
    static FxEmitter emitter = {.duration = .1f, .burst_count = 1, .burst_particles = {1}};
    static const EffectLibrary fixture = {.system_count = 2, .emitter_count = 1, .systems = systems, .emitters = &emitter};
    if (!library) library = &fixture;
    static EffectWorld world;
    static Crates crates;
    for (int timeout = 0; timeout < 2; timeout++) {
        Intro f;
        mb2_start(&f, &crates, NULL);
        bs20_debug_fight(&f.boss, &f.player, &crates, &f.player.grid);
        Bs20Data *d = &f.boss.d20;
        f.boss.z = d->ground + 280;
        f.player.invincible = 9999;
        bs20_enter(&f.boss, &f.player, 41);
        bs20_enter(&f.boss, &f.player, 42);
        fx_world_init(&world, library);
        for (int i = 0; i < 4; i++) {
            tick(&f, NULL);
            bs20_effects(&f.boss, &world, NULL, &f.player);
            fx_update(&world, dt);
        }
        const int impact = d->hit_wall_fx_h, wave = d->wave_fx[0];
        assert(fx_alive(&world, impact) && fx_alive(&world, wave) && d->wave_pending > 0);
        if (timeout) {
            d->battle_time = 0;
            assert(bs20_check_battle_end(&f.boss, &f.player));
        } else {
            bs20_damage(&f.boss, &f.player, f.health, f.player.y, f.health, 0);
            assert(f.boss.state == BS20_S(67));
            for (int i = 0; i < 60 && !bs20_mb2_outro(&f.boss); i++) tick(&f, NULL);
        }
        assert(bs20_mb2_outro(&f.boss));
        bs20_effects(&f.boss, &world, NULL, &f.player);
        assert(!d->wave_pending && !d->hit_wall_t && d->hit_wall_fx_h == -1);
        for (int k = 0; k < BS20_WAVES; k++) assert(d->wave_t[k] < 0 && d->wave_fx[k] == -1);
        assert(!world.inst[impact & 255].active && !world.inst[wave & 255].active);
        for (int i = 0; i < 120; i++) {
            tick(&f, NULL);
            bs20_effects(&f.boss, &world, NULL, &f.player);
            fx_update(&world, dt);
        }
        assert(!fx_alive(&world, impact) && !fx_alive(&world, wave));
        player_free(&f.player);
    }
}

static void final_start(Intro *f) {
    memset(f, 0, sizeof(*f));
    static const float floors[][4] = {{64000, 0, 67000, 0}};
    static const Level level = {.segments = floors, .segment_count = 1, .spawn_count = 1,
                                .spawns = {{0, BS20_LAST_TRIGGER_Y, BS20_LAST_TRIGGER_Z + 64}}};
    player_init(&f->player, &level, NULL, 0);
    bs20_init_stage(&f->boss, &f->player.grid, &level, NULL, &f->player);
    assert(f->boss.d20.encounter == 3);
    bs20_debug_fight(&f->boss, &f->player, NULL, &f->player.grid);
    f->health = BS20_HEALTH;
    f->player.invincible = 9999;
}

static void final_ex_resorption(void) {
    Intro f;
    final_start(&f);
    bs20_enter(&f.boss, &f.player, 17);
    Bs20Data *d = &f.boss.d20;
    assert(d->dash_fx && !d->ex_flag);
    f.boss.weaken = BS20_HEALTH - BS20_HEALTH / 2;
    bs20_resorb(&f.boss, &f.player, &f.health);
    assert(f.health == BS20_HEALTH / 2 && f.boss.state == BS20_S(1) && d->after_turn);
    assert(!d->dash_fx && !d->ex_flag);
    for (int i = 0; i < 180 && !d->ex_flag; i++)
        bs20_update(&f.boss, &f.player, NULL, NULL, &f.health, dt);
    assert(d->ex_flag && f.boss.state == BS20_S(57) && !d->dash_fx);
    for (int i = 0; i < 480 && f.boss.state >= BS20_S(57); i++) {
        bs20_update(&f.boss, &f.player, NULL, NULL, &f.health, dt);
        assert(!d->dash_fx);
    }
    assert(f.boss.state < BS20_S(56));
    player_free(&f.player);
}

static void final_shallow_dive(void) {
    Intro f;
    final_start(&f);
    f.boss.y = 65000;
    f.boss.z = 375;
    f.player.y = 65900;
    f.player.z = 365;
    f.player.invincible = 9999;
    bs20_enter(&f.boss, &f.player, 28);
    bs20_enter(&f.boss, &f.player, 29);
    float peak = 0;
    for (int i = 0; i < 60 && f.boss.state == BS20_S(29); i++) {
        bs20_update(&f.boss, &f.player, NULL, NULL, &f.health, dt);
        peak = fmaxf(peak, hypotf(f.boss.vy, f.boss.vz));
    }
    assert(fabsf(peak - 3300) < .01f);
    player_free(&f.player);
}

static void final_combat_cues(void) {
    Intro f;
    final_start(&f);
    f.boss.facing = -1;
    bs20_enter(&f.boss, &f.player, 37);
    const float shot_y = f.boss.d20.laser_shot_y;
    for (int i = 0; i < 10; i++) {
        const float mouth_y = f.boss.y - 12;
        bs20_update(&f.boss, &f.player, NULL, NULL, &f.health, dt);
        assert(f.boss.d20.laser_shot_y == shot_y);
        assert(fabsf(f.boss.d20.laser_from[1] - (.75f * mouth_y + .25f * shot_y)) < .01f);
    }
    bs20_stop_laser(&f.boss);
    bs20_start_ex(&f.boss, &f.player);
    int appeared = 0, screams = 0, ended = 0;
    for (int i = 0; i < 400 && f.boss.state >= BS20_S(57) && f.boss.state <= BS20_S(61); i++) {
        f.boss.d20.fx_count = 0;
        bs20_update(&f.boss, &f.player, NULL, NULL, &f.health, dt);
        Bs20Data *d = &f.boss.d20;
        if (d->fx_count && !strcmp(d->fx[0], "bs20_appearance")) {
            assert(d->fx_pos[0][0] == -1200 && d->fx_pos[0][2] == 175);
            appeared++;
        }
        if (f.boss.state == BS20_S(59)) {
            assert(d->howl == (f.boss.state_t >= 1));
            screams += d->howl;
        }
        if (f.boss.state == BS20_S(61)) {
            assert(d->howl == (f.boss.state_t < .76f));
            ended += !d->howl;
        }
    }
    assert(appeared == 1 && screams > 0 && ended > 0 && !f.boss.d20.demo_x);
    player_free(&f.player);
}

static void final_shockwave_audio(void) {
    int16_t pcm[32];
    for (unsigned i = 0; i < sizeof(pcm) / sizeof(*pcm); i++) pcm[i] = 12000;
    AudioWave wave = {.pcm = pcm, .frames = 32, .channels = 1, .rate = AUDIO_RATE};
    AudioVariant variant = {.weight = 1, .layer_count = 1,
                            .layers = {{.wave = 0, .volume = 1, .pitch_min = 1, .pitch_max = 1}}};
    AudioCue cue = {.name = "bs20_se_4", .variant_count = 1, .variants = &variant};
    AudioBank bank = {.wave_count = 1, .waves = &wave, .cue_count = 1, .cues = &cue};
    static const EffectLibrary library;
    static EffectWorld world;
    fx_world_init(&world, &library);
    const float offsets[] = {-500, 500, 2150, 2400};
    for (unsigned i = 0; i < sizeof(offsets) / sizeof(*offsets); i++) {
        Intro f;
        final_start(&f);
        bs20_enter(&f.boss, &f.player, 37);
        Bs20Data *d = &f.boss.d20;
        f.player.z = d->ground;
        const float y = f.player.y + offsets[i];
        d->se_count = 0;
        d->wave_pending = 1;
        d->wave_boot_y[0] = y;
        d->wave_boot_t[0] = 0;
        bs20_update(&f.boss, &f.player, NULL, NULL, &f.health, dt);
        assert(d->se_count == 1 && d->se_pos[0][1] == y && d->se_pos[0][2] == d->ground);
        AudioMixer mixer;
        audio_init(&mixer, &bank);
        audio_cue_bank(&mixer, &bank);
        bs20_effects(&f.boss, &world, &mixer, &f.player);
        int16_t out[2];
        audio_mix(&mixer, out, 1);
        if (i == 0) assert(out[0] == 12000 && out[1] > 0 && out[1] < out[0]);
        if (i == 1) assert(out[1] == 12000 && out[0] > 0 && out[0] < out[1]);
        if (i == 2) assert(out[1] > 5500 && out[1] < 6500 && out[0] < out[1]);
        if (i == 3) assert(!out[0] && !out[1]);
        audio_shutdown(&mixer);
        player_free(&f.player);
    }
}

static void final_intro(int skip) {
    Intro f;
    final_start(&f);
    f.player.y = BS20_LAST_TRIGGER_Y;
    f.player.z = BS20_LAST_TRIGGER_Z;
    bs20_init_stage(&f.boss, &f.player.grid, f.boss.level, NULL, &f.player);
    bs05_start(&f.boss, NULL, NULL, &f.player.grid);
    const StageDialogue data = {.pages = pages, .page_count = 8, .message_count = 4,
        .messages = {{.id = 3, .count = 1, .kind = DIALOGUE_BOSS}, {.id = 4, .count = 1, .kind = DIALOGUE_BOSS},
                     {.id = 5, .count = 1, .kind = DIALOGUE_BOSS},
                     {.id = 6, .first = 3, .count = 4, .kind = DIALOGUE_AFTER, .after = 5}}};
    stage_dialogue_reset(&f.run, &data, NULL, NULL);
    assert(!bs20_last_monitor(&f.boss).picture);
    int monitor = 0, close = 0, warped = 0, surprise = 0, negative = 0, white = 0, strikes = 0;
    for (int i = 0; i < 3000 && bs20_last_intro(&f.boss); i++) {
        tick(&f, NULL);
        Camera cam = {0};
        arena_boss_card_camera(STAGE_RAY, &f.boss, &cam);
        Bs20Data *d = &f.boss.d20;
        for (int k = 0; k < d->se_count; k++) {
            if (strcmp(d->se[k], "bs20_se_16")) continue;
            assert(d->scene_step == BS20_LAST_PC_HIT && d->scene_t >= .45f && d->scene_t < .45f + dt);
            assert(!bs20_last_monitor(&f.boss).picture);
            ++strikes;
        }
        d->se_count = 0;
        if (d->scene_step == BS20_LAST_MONITOR && d->scene_t > .1f && !monitor) {
            assert(d->demo_x == 550 && cam.pos[0] == -141.004f);
            monitor = 1;
            if (skip) {
                assert(bs20_last_intro_skip(&f.boss, &f.run, NULL));
                const Bs20Monitor screen = bs20_last_monitor(&f.boss);
                assert(screen.picture && screen.v_scale == 1 && screen.speed == 0);
            }
        }
        close |= fabsf(cam.pos[0] - 366.996f) < .001f;
        warped |= d->scene_step == BS20_LAST_WARP && d->hidden && d->demo_x == 0;
        surprise |= d->beck_gesture == BS20_BECK_SURPRISE;
        negative |= d->beck_gesture == BS20_BECK_NEGATIVE;
        white |= arena_boss_white(&f.boss) > .95f;
    }
    if (!monitor || !white)
        fprintf(stderr, "final intro skip=%d state=%d step=%d t=%f card=%f message=%d hold=%d monitor=%d\n",
                skip, f.boss.state, f.boss.d20.scene_step, f.boss.d20.scene_t, f.boss.intro_t,
                f.run.current, f.boss.hold, monitor);
    assert(monitor && white);
    assert(strikes == !skip);
    assert(close == !skip && warped == !skip && surprise == !skip && negative == !skip);
    assert(f.boss.state == BS20_S(6) && !f.boss.d20.no_hit && !f.boss.d20.demo_x);
    player_free(&f.player);
}

static void final_monitor_cue(void) {
    BossBs05 boss = {.ray = 1, .state = BS05_INTRO,
        .d20 = {.encounter = 3, .scene = BS20_SCENE_LAST_INTRO, .scene_step = BS20_LAST_PC_HIT}};
    static const struct { float t, speed, scale; int picture; } keys[] = {
        {.499f, 1, 1, 0}, {.5f, 1, 1, 1}, {.599f, 1, 1, 1}, {.6f, 1, 3, 1},
        {.725f, .84375f, 2.5625f, 1}, {.85f, .5f, 1.6f, 1}, {1.1f, 0, .2f, 1},
        {1.125f, 0, 1.55f, 1}, {1.15f, 0, 3, 1}, {1.175f, 0, 2.05f, 1}, {1.2f, 0, 1, 1},
    };
    for (unsigned i = 0; i < sizeof(keys) / sizeof(*keys); i++) {
        boss.d20.scene_t = keys[i].t;
        const Bs20Monitor m = bs20_last_monitor(&boss);
        assert(m.picture == keys[i].picture && fabsf(m.speed - keys[i].speed) < .0001f &&
               fabsf(m.v_scale - keys[i].scale) < .0001f);
    }
    boss.d20.scene_step = BS20_LAST_SURPRISE;
    boss.d20.last_pc_hit_duration = 1.105f; /* transition does not reset or stall the Matinee */
    boss.d20.scene_t = .07f;
    assert(fabsf(bs20_last_monitor(&boss).v_scale - 2.05f) < .0001f);
    boss.state = BS20_S(6);
    assert(bs20_last_monitor(&boss).picture && bs20_last_monitor(&boss).speed == 0);
    boss.state = BS05_INTRO;
    boss.d20.scene_step = BS20_LAST_PLACE;
    assert(!bs20_last_monitor(&boss).picture);
}

static void final_departure(int skip, int legacy) {
    BossBs05 ray = {.ray = 1, .state = BS05_DEAD};
    TutorialBoss finish = {0};
    StageDialogueRun run;
    Player player = {0};
    const StageDialogue data = {.pages = pages, .page_count = 8, .message_count = 2,
                                .messages = {{.id = 10, .first = 3, .count = 3, .kind = DIALOGUE_SCRIPTED},
                                             {.id = 11, .first = 2, .count = 1, .kind = DIALOGUE_SCRIPTED}}};
    stage_dialogue_reset(&run, legacy ? NULL : &data, NULL, NULL);
    arena_boss_finish(STAGE_RAY, &finish, &ray, NULL, &player, NULL, 1, NULL, NULL);
    boss_step(&finish, BOSS_DEFEAT);
    finish.defeat_message = 1;
    int stood = 0, howled = 0, rose = 0;
    float black = 0;
    for (int i = 0; i < 1600 && finish.step == BOSS_DEFEAT; i++) {
        arena_boss_finish_update(STAGE_RAY, &finish, &ray, NULL, &run);
        tutorial_boss_update(&finish, NULL, &player, NULL, NULL, NULL, 0, 0, dt);
        stage_dialogue_update(&run, NULL, &player, arena_boss_ray_finale(STAGE_RAY, &finish), dt);
        arena_ray_last_dialogue(&finish, &ray, &run);
        if (ray.d20.scene_step == BS20_LAST_STAND_UP && !stood) {
            stood = 1;
            assert(stage_dialogue_busy(&run, 10) == !legacy);
            if (skip) assert(arena_ray_last_skip(&finish, &ray, &run, NULL));
        }
        howled |= ray.d20.howl;
        rose |= ray.d20.scene_step == BS20_LAST_RISE && ray.z > 1000;
        black = fmaxf(black, arena_boss_black(&ray));
    }
    assert(stood && howled == !skip && rose == !skip && black == (float)skip);
    assert(ray.d20.hidden && finish.step == BOSS_CLEAR && !stage_dialogue_busy(&run, 10));

    boss_step(&finish, BOSS_RESULT);
    finish.result.state = RESULT_STATE_DONE;
    boss_end_steps(&finish, NULL, 0, dt);
    assert(finish.step == BOSS_EPILOGUE);
    int epilogue_played = 0;
    for (int i = 0; i < 600 && !tutorial_boss_finished(&finish); i++) {
        arena_boss_finish_update(STAGE_RAY, &finish, &ray, NULL, &run);
        tutorial_boss_update(&finish, NULL, &player, NULL, NULL, NULL, 0, 0, dt);
        stage_dialogue_update(&run, NULL, &player, arena_boss_ray_finale(STAGE_RAY, &finish), dt);
        epilogue_played |= stage_dialogue_busy(&run, 11);
    }
    assert(epilogue_played == !legacy && tutorial_boss_finished(&finish) && !stage_dialogue_busy(&run, 11));
}

static void warehouse_outro_on_level(Level *level, const Character *beck, const Character *ray, int skip, int damage) {
    BossBs05 boss = {0};
    Crates crates = {0};
    Player player;
    const int before = level_mover_find(level, "Warehouse_Before");
    const int after = level_mover_find(level, "Warehouse_After");
    assert(before >= 0 && after >= 0);
    bs20_warehouse(level, 0);
    player_init(&player, level, beck, 0);
    player.y = BS20_MB1_TRIGGER_Y - 170;
    player.z = 100;
    player_settle(&player, level);
    bs20_init_stage(&boss, &player.grid, level, NULL, &player);
    assert(boss.d20.encounter == 1);
    bs20_debug_fight(&boss, &player, &crates, &player.grid);
    boss.d6.model = ray;
    int health = BS20_MB_HEALTH;
    if (damage) {
        bs20_damage(&boss, &player, (float)health, player.y, health, 0);
        assert(boss.state == BS20_S(67));
    } else boss.d20.battle_time = 0;

    int walked = 0, warped = 0, landed = 0;
    for (int frame = 0; frame < 60 * 35 && boss.state != BS05_IDLE; frame++) {
        if (skip && bs20_mb1_outro(&boss) && boss.d20.scene_step == BS20_MB1_STANDOFF)
            assert(bs20_mb1_outro_skip(&boss));
        const int walking = bs20_scripted_walk(&boss);
        const float y = player.y;
        player.demo = bs20_scene(&boss) && !walking;
        const PlayerInput input = {.move = walking};
        player_update(&player, level, beck, &input, dt);
        walked |= walking && player.y > y;
        landed |= warped && player_has_event(&player, PEV_LAND);
        arena_boss_update(STAGE_RAY, &boss, &player, NULL, NULL, level, &health, dt);
        boss.d20.fx_count = boss.d20.se_count = 0;
        bs20_warehouse(level, boss.d20.progress & 1);
        if (player_has_event(&player, PEV_WARP) && player.y == BS20_MB1_EXIT_Y) {
            assert(player.z == (skip ? BS20_MB1_SKIP_Z : BS20_MB1_DROP_Z) && !player.grounded);
            warped++;
        }
        assert(!player.dead_time);
    }
    if (boss.state != BS05_IDLE || warped != 1 || !landed)
        fprintf(stderr, "Ray MB1: skip=%d damage=%d step=%d Beck at (%.3f, %.3f), transfers=%d landed=%d\n",
                skip, damage, boss.d20.scene_step, player.y, player.z, warped, landed);
    assert(boss.state == BS05_IDLE && (boss.d20.progress & 1));
    assert(level->mover_state[before].destroyed && !level->mover_state[after].hidden);
    assert(walked == !skip && warped == 1 && landed && player.grounded);
    assert(player.y == BS20_MB1_EXIT_Y && fabsf(player.z) < .01f && player.facing == 1 && !crates.wall_count);
    player_free(&player);
}

int main(int argc, char **argv) {
    if (argc == 5 && !strcmp(argv[1], "--warehouse-level")) {
        Level level;
        Character beck, ray;
        char error[256];
        if (level_load(&level, argv[2], error, sizeof(error)) ||
            character_load(&beck, argv[3], error, sizeof(error)) ||
            character_load(&ray, argv[4], error, sizeof(error))) {
            fprintf(stderr, "%s\n", error);
            return 1;
        }
        for (int damage = 0; damage <= 1; damage++)
            for (int skip = 0; skip <= 1; skip++)
                warehouse_outro_on_level(&level, &beck, &ray, skip, damage);
        character_free(&ray);
        character_free(&beck);
        level_free(&level);
        puts("Ray: MB1 reached the sewer on exported collision (damage, timeout, normal and skipped)");
        return 0;
    }
    if (argc == 2) {
        EffectLibrary library;
        char error[256];
        if (effects_load(&library, argv[1], error, sizeof(error))) {
            fprintf(stderr, "%s\n", error);
            return 1;
        }
        mb2_interrupted_floor_effects(&library);
        effects_free(&library);
        puts("Ray: MB2 floor effects stopped with exported assets");
        return 0;
    }
    int16_t pcm[32] = {0};
    AudioWave wave = {.pcm = pcm, .frames = 32, .channels = 1, .rate = AUDIO_RATE};
    AudioVariant variant = {.weight = 1, .layer_count = 1,
                            .layers = {{.wave = 0, .volume = 1, .pitch_min = 1, .pitch_max = 1}}};
    AudioCue cue = {.name = "bs20_jamming", .variant_count = 1, .variants = &variant};
    AudioBank bank = {.wave_count = 1, .waves = &wave, .cue_count = 1, .cues = &cue};
    AudioMixer mixer;
    audio_init(&mixer, &bank);
    audio_cue_bank(&mixer, &bank);
    intro_with_pages(&mixer, &bank);
    skip_intro(&mixer, &bank);
    audio_shutdown(&mixer);
    AudioBank older_bank = {0};
    audio_init(&mixer, &older_bank);
    audio_cue_bank(&mixer, &older_bank);
    intro_with_pages(&mixer, &older_bank);
    audio_shutdown(&mixer);
    older_or_suppressed_dialogue();
    warehouse_door();
    warehouse_entrance();
    warehouse_outro(0);
    warehouse_outro(1);
    warehouse_outro(2);
    warehouse_beam();
    mb2_intro(0);
    mb2_intro(1);
    mb2_outro(0);
    mb2_outro(1);
    mb2_interrupted_floor_effects(NULL);
    final_ex_resorption();
    final_shallow_dive();
    final_combat_cues();
    final_shockwave_audio();
    final_monitor_cue();
    final_intro(0);
    final_intro(1);
    final_departure(0, 0);
    final_departure(1, 0);
    final_departure(0, 1);
    puts("Ray: MB1, MB2, final encounter and departure passed");
}
