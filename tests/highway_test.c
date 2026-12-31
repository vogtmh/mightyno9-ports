#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "highway.h"
#include "boss_bs07.h"
#include "stage_package.h"
#include "stage_dialogue.h"
#include "viewer.h"
#include "save_game.h"
#include "support_npc.h"

/* MN9Spt01Pawn_Place_3 (bBoss, ExtraCost 5) before the boss: the only robot a first try keeps (SelectPhase 0). It
   drops one item that lands on the road, and a restart from the pre-boss checkpoint finds it gone. After deaths the
   other Place robots come; from five on, the Retry robot of the restart point too. */
static void patch_robot(const char *directory, Level *level) {
    char path[512], error[256];
    Character model = {0};
    snprintf(path, sizeof(path), "%s/items.bin", directory);
    assert(character_load(&model, path, error, sizeof(error)) == 0);
    SupportNpcs npcs;
    support_npcs_init(&npcs, &model);
    int boss = -1, places = 0, retries = 0;
    for (int i = 0; i < npcs.count; i++) {
        places += !npcs.place[i].retry;
        retries += npcs.place[i].retry;
        if (npcs.place[i].boss) boss = i;
    }
    assert(places == 4 && retries == 6 && boss >= 0 && npcs.table_count[0] == 2 && npcs.table_count[10] == 5);
    assert(fabsf(npcs.place[boss].pos[1] - 78304) < .01f && fabsf(npcs.place[boss].pos[2] - 211.7137f) < .01f);
    assert(npcs.place[boss].gone_y < 78048 && npcs.place[boss].gone_y > 77000);
    assert(npcs.kind[0].body == CHAR_BODY_DASH && npcs.kind[2].body == ITEM_BODY_HEALTH_L &&
           npcs.kind[4].body == ITEM_BODY_ATTACK && npcs.kind[6].body == ITEM_BODY_DEFENSE && !npcs.kind[7].body);
    support_npcs_respawn(&npcs, 46554, 0);
    for (int i = 0; i < npcs.count; i++) assert(npcs.state[i] == (i == boss ? SUPPORT_WAIT : SUPPORT_GONE));
    support_npcs_respawn(&npcs, 78048, 1);
    assert(npcs.state[boss] == SUPPORT_GONE && npcs.phase == 1);
    for (int k = 0; k < 4; k++) support_npcs_respawn(&npcs, 46554, 1);
    int coming = 0;
    for (int i = 0; i < npcs.count; i++) coming += npcs.place[i].retry && npcs.state[i] == SUPPORT_HOP;
    assert(npcs.retries == 5 && npcs.phase == 3 && coming == 1);
    support_npcs_respawn(&npcs, 46554, 0);
    Character robot = {0};
    snprintf(path, sizeof(path), "%s/../../support.bin", directory);
    assert(character_load(&robot, path, error, sizeof(error)) == 0);
    Player player;
    player_init(&player, level, NULL, 0);
    Items items = {0};
    const float near[3] = {level->plane_x, 78000, 192};
    int drops = 0;
    for (int frame = 0; frame < 600; frame++) {
        support_npcs_update(&npcs, &robot, near, 1.0f / 60);
        if (npcs.dropped & (1u << boss)) {
            const unsigned roll[3] = {0, 0, 0};
            drops += support_drop(&npcs, boss, &items, level->plane_x, roll);
        }
        items_fall(&items, &player.grid, level, 1.0f / 60);
    }
    assert(drops == 1 && items.count == 1 && !items.it[0].falling);
    assert(items.it[0].pos[2] > 0 && items.it[0].pos[2] < 400 && fabsf(items.it[0].pos[1] - 78304) < 400);
    player_free(&player);
    character_free(&robot);
    character_free(&model);
}

static int support_reference(const Level *level, float y, float feet, float radius) {
    int support = -1;
    float nearest = 4;
    for (uint32_t mover = 0; mover < level->mover_count; mover++) {
        const LevelMoverState *state = &level->mover_state[mover];
        if (state->destroyed) continue;
        for (uint32_t index = 0; index < level->movers[mover].segment_count; index++) {
            const float *segment = level->movers[mover].segments[index];
            const float first = segment[0] + state->offset[1], last = segment[2] + state->offset[1];
            if (fabsf(last - first) < .01f) continue;
            const float slope = (segment[3] - segment[1]) / (last - first);
            if (fabsf(slope) > 1.5f) continue;
            for (int probe = -1; probe <= 1; probe++) {
                const float position = y + probe * radius * .7f;
                if (position < fminf(first, last) || position > fmaxf(first, last)) continue;
                const float height = segment[1] + state->offset[2] + (position - first) * slope;
                const float distance = fabsf(feet - height);
                if (distance < nearest) { nearest = distance; support = (int)mover; }
            }
        }
    }
    return support;
}

static void support_equivalence(const Level *level) {
    for (uint32_t mover = 0; mover < level->mover_count; mover++) {
        const LevelMoverState *state = &level->mover_state[mover];
        for (uint32_t index = 0; index < level->movers[mover].segment_count; index += 7) {
            const float *segment = level->movers[mover].segments[index];
            for (int position = -1; position <= 3; position++) {
                const float amount = position * .5f;
                const float y = segment[0] + (segment[2] - segment[0]) * amount + state->offset[1];
                for (int delta = -5; delta <= 5; delta++) {
                    const float feet = segment[1] + (segment[3] - segment[1]) * amount + state->offset[2] + delta;
                    assert(highway_support_at(level, y, feet, 34) == support_reference(level, y, feet, 34));
                }
            }
        }
    }
}

static void restore_deck(Level *level, Highway *highway, Player *player, Enemies *enemies, Crates *crates) {
    if (highway->scroll.active) return;
    const int stage = STAGE_HIGHWAY;
    TutorialIntro intro = {.finished=1};
    TutorialMonitor monitor = {0};
    TutorialBattle battle = {0};
    TutorialBattle2 battle2 = {0};
    TutorialHelp help = {0};
    TutorialGm11 gm11 = {0};
    TutorialTrain train = {0};
    TutorialCalls calls = {0};
    TutorialBoss boss = {0};
    StageProgress progress = {.cleared=1u << STAGE_XEL_MINE};
    StageDialogueRun dialogue;
    stage_dialogue_reset(&dialogue, NULL, NULL, NULL);
    dialogue.done[3] = 1;
    float elapsed = 10;
    SaveWorld world = {.player=player, .level=level, .enemies=enemies, .crates=crates,
                       .intro=&intro, .monitor=&monitor, .battle=&battle, .battle2=&battle2, .help=&help, .gm11=&gm11,
                       .train=&train, .play_time=&elapsed, .calls=&calls, .boss=&boss, .progress=&progress, .stage=&stage,
                       .highway=highway, .dialogue=&dialogue};
    highway->battle.state = highway->timed.state = 2;
    const unsigned previous_transitions = highway->transition_done;
    highway->transition_done = 3;
    crates->c[0].health = 8;
    SaveGame snapshot;
    save_game_capture(&world, &snapshot);
    assert(save_highway_valid(&snapshot) && save_game_fits(&world, &snapshot));
    const float floor = collide_down(&player->grid, level, player->y, player->z + .25f, player->z - 50);
    highway_reset(highway, level);
    dialogue.done[3] = 0;
    crates->c[0].health = 24;
    crates->c[0].z += 100;
    enemies->e[0].z += 100;
    assert(save_game_apply(&world, &snapshot) == 0);
    for (unsigned index = 0; index < highway->count; index++) {
        const LevelMoverState *live = &level->mover_state[index];
        const SaveMoverState *saved = &snapshot.highway.movers[index];
        assert(live->hidden == saved->hidden && live->destroyed == saved->destroyed);
        assert(live->roll == saved->roll && live->pitch == saved->pitch);
        for (int axis = 0; axis < 3; axis++) assert(live->offset[axis] == saved->offset[axis]);
    }
    assert(crates->c[0].health == 8 && crates->c[0].z == snapshot.highway.crates[0][2]);
    assert(enemies->e[0].z == snapshot.highway.enemies[0][2]);
    assert(highway->battle.state == 2 && highway->timed.state == 2 && dialogue.done[3]);
    assert(highway->transition_done == 3);
    highway->transition_done = previous_transitions;
    player->grid.box_count = 0;
    assert(collide_down(&player->grid, level, player->y, player->z + .25f, player->z - 50) == floor);
}

static void opening_intro(void) {
    StageDialogue data = {.message_count=4, .messages={{.id=0}, {.id=1}, {.id=2}, {.id=3}}};
    StageDialogueRun run = {.data=&data, .current=-1};
    Highway highway = {0};
    Player player = {.y=2035, .z=128};
    const char *clip;
    float time, model[12];
    int loop;
    for (int index = 0; index < 4; index++) run.wait[index] = -1;
    run.wait[0] = 2.5f;
    /* Systems / Ready: Beck still hidden, Brand not yet jumping and MS0000 held. */
    highway_intro_tick(&highway, &player, &run, 1, 1.5f);
    assert(!highway.intro_state && fabsf(run.wait[0] - HIGHWAY_INTRO_MESSAGE) < .001f);
    highway_intro_tick(&highway, &player, &run, 0, 1.25f);
    assert(highway_intro_active(&highway) && player.demo);
    assert(fabsf(run.wait[0] - (HIGHWAY_INTRO_MESSAGE - 1.25f)) < .001f);
    assert(highway_demo_pose(&highway, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoStay_R") && model[11] == HIGHWAY_INTRO_FALL_TOP);
    highway_intro_tick(&highway, &player, &run, 0, 1);
    assert(highway_demo_pose(&highway, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoJampDown_L") && fabsf(model[11] - (HIGHWAY_INTRO_FALL_TOP - 500)) < .01f);
    run.current = 0;
    highway_intro_tick(&highway, &player, &run, 0, HIGHWAY_INTRO_MESSAGE - 2.25f);
    assert(highway_intro_active(&highway) && player.demo);
    assert(player_visible(&player));
    assert(highway_demo_pose(&highway, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoStay_R") && model[10] == 2536 && model[11] == 128);
    Camera camera = {0};
    assert(fabsf(highway_intro_camera(&highway, &camera) - 2.414213562f) < .001f);
    assert(fabsf(camera.pos[0] + 1269.732666f) < .01f && fabsf(camera.pos[2] - 354.018005f) < .01f);
    run.current = 1;
    highway_intro_tick(&highway, &player, &run, 0, .5f);
    assert(highway_demo_pose(&highway, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoNeckDown") && !loop);
    run.current = -1;
    highway_intro_tick(&highway, &player, &run, 0, .05f);
    assert(highway_demo_pose(&highway, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoTurn") && !loop && model[10] == 2536);
    highway_intro_tick(&highway, &player, &run, 0, .2f);
    assert(highway_demo_pose(&highway, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoRun") && loop && model[10] > 2536);
    run.current = 2;
    highway_intro_tick(&highway, &player, &run, 0, .1f);
    assert(highway.intro_state == 1 && highway.intro_walking && player.y > 2035 && player.y < 2286.166504f);
    assert(!highway_intro_fade(&highway));
    highway_intro_tick(&highway, &player, &run, 0, 1);
    assert(fabsf(player.y - 2286.166504f) < .01f && highway.intro_state == 1);
    run.current = 3;
    highway_intro_tick(&highway, &player, &run, 0, .1f);
    assert(highway.intro_state == 1 && !highway.intro_walking);
    run.current = -1;
    highway_intro_tick(&highway, &player, &run, 0, 1);
    assert(highway_intro_fade(&highway) == 1);
    assert(highway_intro_camera(&highway, &camera) == VIEW_SX);
    highway_intro_tick(&highway, &player, &run, 0, 1);
    assert(!highway_intro_active(&highway) && !player.demo);
    highway_reset(&highway, &(Level){0});
    player.y = 33598;
    highway_intro_tick(&highway, &player, &run, 0, .1f);
    assert(!highway_intro_active(&highway) && !player.demo);
    assert(run.current == -1 && run.done[0] && run.done[1] && run.done[2]);
    assert(run.wait[0] == -1 && run.wait[1] == -1 && run.wait[2] == -1);
    Highway falling = {.intro_state=1, .intro_message=-1, .intro_time=1.25f};
    assert(highway_demo_pose(&falling, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoStay_R") && model[11] == HIGHWAY_INTRO_FALL_TOP);
    falling.intro_time = 2.25f;
    assert(highway_demo_pose(&falling, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoJampDown_L") && loop && fabsf(model[11] - 1152) < .01f);
    falling.intro_time = 2.9f;
    assert(highway_demo_pose(&falling, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_DemoJampLanding_L") && !loop && model[11] == 128);
    Camera before_caption = {0};
    assert(highway_intro_camera(&falling, &before_caption) == VIEW_SX && before_caption.pos[0] == 0);
    stage_dialogue_reset(&run, &data, NULL, NULL);
    run.current = 1;
    run.msg.state = MSG_SHOWING;
    run.wait[2] = .5f;
    player = (Player){.y=2035, .z=128, .demo=1};
    assert(highway_intro_skip(&falling, &player, &run));
    assert(!highway_intro_active(&falling) && !player.demo && !falling.intro_walking);
    assert(fabsf(player.y - 2286.166504f) < .01f && player.z == 128 && player.vy == 0);
    assert(run.current == -1 && !message_active(&run.msg));
    for (int index = 0; index < data.message_count; index++)
        assert(run.done[index] && run.wait[index] == -1);
    highway_intro_tick(&falling, &player, &run, 0, .1f);
    assert(!player.demo && highway_intro_camera(&falling, &before_caption) == VIEW_SX);
    assert(!highway_intro_skip(&falling, &player, &run));
}

static void area_transition(void) {
    Highway highway = {.furthest_y=33460};
    Level level = {0};
    Player player = {.y=33460, .z=576, .ladder=-1, .health=20};
    highway_transition_tick(&highway, &player, &level, .5f);
    assert(highway.transition == 1 && player.demo && highway_hud_hidden(&highway));
    /* SubSeq_AreaChange shows MS0006 first; the fade only starts once the message has closed. */
    assert(highway_transition_fade(&highway) == 0);
    highway.message_busy = 1;
    highway_transition_tick(&highway, &player, &level, 2);
    assert(highway_transition_fade(&highway) == 0 && player.y == 33460);
    highway.message_busy = 0;
    highway_transition_tick(&highway, &player, &level, .5f);
    assert(fabsf(highway_transition_fade(&highway) - .5f) < .001f);
    highway_transition_tick(&highway, &player, &level, .5f);
    assert(player.y == 33048 && fabsf(player.z - 802.009399f) < .01f);
    assert(player_has_event(&player, PEV_WARP) && !player_has_event(&player, PEV_RESPAWN));
    assert(highway_transition_fade(&highway) == 1);
    highway_transition_tick(&highway, &player, &level, 1.5f);
    assert(fabsf(highway_transition_fade(&highway) - .5f) < .001f);
    highway_transition_tick(&highway, &player, &level, .5f);
    assert(!highway.transition && !player.demo && !highway_transition_fade(&highway));
    player.y = 33460;
    highway_transition_tick(&highway, &player, &level, 1);
    assert(!highway.transition);
    player.y = 51622;
    highway_transition_tick(&highway, &player, &level, 1);
    assert(highway.transition == 2 && player.y == 51128.171875f);
    assert(!highway.shake_state && !highway.traffic_stopped);
    highway_transition_tick(&highway, &player, &level, 2);
    assert(!highway.transition && !player.demo && !highway_hud_hidden(&highway));
    assert(highway.shake_state == 1 && highway.traffic_stopped);
    highway.transition_done &= ~2u;
    highway.shake_state = 0;
    player.y = 51622;
    highway_transition_tick(&highway, &player, &level, .1f);
    assert(highway.transition == 2);
    player.dead_time = 1;
    highway_transition_tick(&highway, &player, &level, .1f);
    assert(!highway.transition && !player.demo && !highway.shake_state);
    highway_reset(&highway, &level);
    assert(!highway.transition_done && !highway.shake_state);
}

static void forced_scroll(void) {
    opening_intro();
    area_transition();
    const CameraZone source_zones[] = {
        {.box={51256,-3185,79756,4815}, .flags=CAMERA_ZONE_FRAMING | 4, .speed=4,
         .view={-250,-100,0,-1236}, .limit={51258,171,79758,1451}, .zoom_speed=1.5f, .rotation_speed=1},
        {.box={52784,-1972,55856,3028},
         .flags=15 | CAMERA_ZONE_FRAMING | CAMERA_ZONE_FALLBACK | CAMERA_ZONE_HIGHWAY_SCROLL | CAMERA_ZONE_CENTER_Y,
         .priority=3, .speed=4, .view={0,0,0,-228}, .limit={52980,-110,55668,1170},
         .too_tall=2, .force_zoom=1, .zoom_speed=1.5f, .rotation_speed=1}
    };
    Camera source_camera = {.pos={-2350,53700,540}, .zones=source_zones, .zone_count=2};
    camera_follow(&source_camera, 0, 53300, 576, 1, 1.0f/60);
    assert(source_camera.zone == 1);
    assert(source_camera.distance_to_volume == -2350 + 1236);
    source_camera.pos[0] = -2350;
    source_camera.pos[1] = 53700;
    source_camera.pos[2] = 540;
    source_camera.limit_events = CAMERA_ZONE_HIGHWAY_SCROLL;
    const float source_angle = 47.0f * .017453f / 1.725f / 2;
    const float source_goal_x = (-2350 + 1236 - 228) * 1280 / (2 * tanf(source_angle) * (2350 - 1236));
    camera_follow(&source_camera, 0, 53300, 576, 1, 1.0f/60);
    assert(source_camera.zone == 2);
    assert(fabsf(source_camera.pos[0] - (-2350 + (source_goal_x + 2350) * 1.5f/60)) < .01f);
    assert(fabsf(source_camera.pos[1] - (53700 + (54324 - 53700) * 4.0f/60)) < .01f);
    assert(fabsf(source_camera.pos[2] - (540 + (530 - 540) * 4.0f/60)) < .01f);
    HighwayScroll scroll = {.trigger={53207.125f,109.4185f,53443.375f,2668.7935f},
                            .duration=90, .distance=22267.953125f};
    Player player = {.y=2035, .z=128};
    highway_scroll_tick(&scroll, &player, 60);
    assert(!scroll.active && !scroll.finished && scroll.time == 0);
    player.y = 53325;
    player.z = 3000;
    highway_scroll_tick(&scroll, &player, 1);
    assert(!scroll.active);
    player.z = 128;
    highway_scroll_tick(&scroll, &player, 45);
    assert(scroll.active && fabsf(highway_scroll_offset(&scroll) - 11133.9765625f) < .01f);
    Highway highway = {.scroll=scroll};
    highway.scroll.bounds[0] = 52980;
    highway.scroll.bounds[1] = -110;
    highway.scroll.bounds[2] = 55668;
    highway.scroll.bounds[3] = 1170;
    assert(highway_camera_events(&highway) & CAMERA_ZONE_HIGHWAY_SCROLL);
    player.dead_time = 1;
    highway_scroll_tick(&scroll, &player, 30);
    assert(scroll.time == 45);
    player.dead_time = 0;
    player.demo = 1;
    highway_scroll_tick(&scroll, &player, 30);
    assert(scroll.time == 45);
    player.demo = 0;
    highway_scroll_tick(&scroll, &player, 100);
    assert(!scroll.active && scroll.finished && scroll.time == 90);
    assert(highway_scroll_offset(&scroll) == 22267.953125f);
    highway_scroll_tick(&scroll, &player, 1);
    assert(scroll.time == 90 && !scroll.active);
    highway.scroll = scroll;
    assert(!(highway_camera_events(&highway) & CAMERA_ZONE_HIGHWAY_SCROLL));
}

static void vehicle_curves(void) {
    LevelMover movers[2] = {{.name="car"}, {.name="deck"}};
    LevelMoverState states[2] = {{0}};
    Level level = {.mover_count=2, .movers=movers, .mover_state=states};
    Highway highway = {.count=2};
    highway.motion[1].floating = 1;
    uint8_t data[12 + 76 + 88] = {0};
    memcpy(data, "MN9V", 4);
    const uint32_t one = 1, two = 2;
    memcpy(data + 4, &one, 4);
    memcpy(data + 8, &one, 4);
    memcpy(data + 12, "car", 4);
    memcpy(data + 44, "deck", 5);
    memcpy(data + 76, &one, 4);
    const float duration = 2;
    memcpy(data + 80, &duration, 4);
    memcpy(data + 84, &two, 4);
    const HighwayCarKey keys[2] = {{.time=0, .mode=2}, {.time=3, .value={0,768,12}, .mode=2}};
    memcpy(data + 88, keys, sizeof(keys));
    assert(highway_vehicle_parse(&highway, &level, data, sizeof(data) - 1) < 0);
    assert(!highway.car_count && !highway.motion[0].scripted);
    assert(highway_vehicle_parse(&highway, &level, data, sizeof(data)) == 0);
    assert(highway.car_count == 1 && highway.motion[0].scripted);
    assert(fabsf(highway_car_curve(&highway.cars[0], 1.5f, 1) - 384) < .01f);
    Player player = {0};
    highway_vehicle_tick(&highway, &level, &player, 1);
    assert(!highway.cars[0].started && states[0].offset[1] == 0);
    highway.scroll.time = 1;
    states[1].offset[2] = -12;
    highway_vehicle_tick(&highway, &level, &player, 1);
    assert(highway.cars[0].started && highway.cars[0].time == 1);
    assert(states[1].offset[1] == states[0].offset[1] && states[1].offset[2] == -12);
    player.dead_time = 1;
    highway_vehicle_tick(&highway, &level, &player, 1);
    assert(highway.cars[0].time == 1);
    player.dead_time = 0;
    player.demo = 1;
    highway_vehicle_tick(&highway, &level, &player, 1);
    assert(highway.cars[0].time == 1);
    player.demo = 0;
    highway_vehicle_tick(&highway, &level, &player, 1);
    assert(highway.cars[0].time == 2 && states[0].offset[1] < 768);
    const float peak = states[0].offset[1];
    highway_vehicle_tick(&highway, &level, &player, 1);
    assert(highway.cars[0].time == 3 && states[0].offset[1] < peak);
    highway.cars[0].keys[0].mode = 1;
    assert(highway_car_curve(&highway.cars[0], 1.5f, 1) == 384);
    highway.cars[0].keys[0].mode = 0;
    assert(highway_car_curve(&highway.cars[0], 1.5f, 1) == 0);
}

static void traffic_loop(Level *level, Highway *highway) {
    vehicle_curves();
    highway_reset(highway, level);
    assert(highway->traffic[0].count == 3 && highway->traffic[1].count == 4);
    Player player;
    player_init(&player, level, NULL, 0);
    const float camera[3] = {-2100,5000,600};
    for (int frame = 0; frame < 35; frame++) highway_update(highway, level, &player, camera, .05f);
    assert(highway->traffic[0].current == -1 && highway->traffic[1].current >= 0);
    const int first = highway->traffic[1].current;
    float location = level->movers[first].location[1] + level->mover_state[first].offset[1];
    assert(location > camera[1] + 3000 && location < camera[1] + 4000);
    assert(highway->motion[first].enabled && !level->mover_state[first].hidden);
    for (int frame = 0; frame < 200 && highway->traffic[1].current == first; frame++)
        highway_update(highway, level, &player, camera, .05f);
    assert(highway->traffic[1].current == -1 && level->mover_state[first].destroyed);
    for (int frame = 0; frame < 15; frame++) highway_update(highway, level, &player, camera, .05f);
    assert(highway->traffic[1].current >= 0 && highway->traffic[1].current != first);
    for (int frame = 0; frame < 200 && highway->traffic[0].current < 0; frame++)
        highway_update(highway, level, &player, camera, .05f);
    const int near = highway->traffic[0].current;
    assert(near >= 0);
    location = level->movers[near].location[1] + level->mover_state[near].offset[1];
    assert(location > camera[1] - 3000 && location < camera[1] - 2500);
    highway_reset(highway, level);
    for (int lane = 0; lane < HIGHWAY_TRAFFIC_LANES; lane++) {
        assert(highway->traffic[lane].current == -1);
        for (int choice = 0; choice < highway->traffic[lane].count; choice++) {
            const int mover = highway->traffic[lane].movers[choice];
            assert(!highway->motion[mover].enabled && level->mover_state[mover].destroyed);
        }
    }
    /* SubSeq_Oncoming_Car_0..2: five cars per background lane, the first after 1.5 + .5 s. */
    for (int lane = 2; lane < HIGHWAY_TRAFFIC_LANES; lane++) assert(highway->traffic[lane].count == 5);
    for (int frame = 0; frame < 39; frame++) highway_update(highway, level, &player, camera, .05f);
    for (int lane = 2; lane < HIGHWAY_TRAFFIC_LANES; lane++) assert(highway->traffic[lane].current == -1);
    highway_update(highway, level, &player, camera, .05f);
    highway_update(highway, level, &player, camera, .05f);
    for (int lane = 2; lane < HIGHWAY_TRAFFIC_LANES; lane++) {
        const int car = highway->traffic[lane].current;
        assert(car >= 0 && !level->mover_state[car].hidden && highway->motion[car].values[1] <= -8400);
        location = level->movers[car].location[1] + level->mover_state[car].offset[1];
        assert(location > camera[1] + 3000 && location <= camera[1] + 4000);
    }
    /* Call_ShakeCar stops the near and far lanes; the oncoming lanes keep spawning. */
    highway_reset(highway, level);
    highway->traffic_stopped = 1;
    for (int frame = 0; frame < 400; frame++) highway_update(highway, level, &player, camera, .05f);
    assert(highway->traffic[0].current == -1 && highway->traffic[1].current == -1);
    assert(highway->traffic[2].current >= 0 || highway->traffic[2].wait > 0);
    highway_reset(highway, level);
    assert(!highway->traffic_stopped);
    player_free(&player);
}

static void demo_playback(Level *level, Highway *highway, const char *directory) {
    assert(highway->demo_count == 4);
    char path[512];
    snprintf(path, sizeof(path), "%s/demo.bin", directory);
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    assert(data && highway_demo_parse(highway, level, data, size - 1) < 0);
    assert(highway->demo_count == 4);
    const uint32_t invalid = 3;
    memcpy(data + size - 4, &invalid, 4);
    assert(highway_demo_parse(highway, level, data, size) < 0 && highway->demo_count == 4);
    free(data);
    highway_reset(highway, level);
    Player player;
    player_init(&player, level, NULL, 0);
    const char *clip;
    float time, model[12];
    int loop;
    assert(!highway_demo_pose(highway, &clip, &time, &loop, model));
    highway->scroll.time = highway->scroll.cut_time;
    assert(highway_demo_pose(highway, &clip, &time, &loop, model));
    assert(!strcmp(clip, "Bs07_Stay") && time == 0 && loop == 1);
    for (int axis = 0; axis < 3; axis++) assert(model[9 + axis] == highway->demos[0].position[axis]);
    highway->scroll.time += 1;
    assert(highway_demo_pose(highway, &clip, &time, &loop, model));
    assert(fabsf(time - 1.2f) < .01f && model[10] != highway->demos[0].position[1]);
    for (unsigned phase = 0; phase < 4; phase++) {
        HighwayDemoScene *scene = &highway->demos[phase];
        highway->scroll.time = highway->scroll.cut_time + scene->start + .0001f;
        assert(highway_demo_pose(highway, &clip, &time, &loop, model) == (phase == 0));
        for (unsigned event = 0; event < scene->event_count; event++) {
            const HighwayDemoEvent *key = &scene->events[event];
            highway->scroll.time = highway->scroll.cut_time + scene->start + key->time + .001f;
            if (key->kind < 2)
                assert(highway_demo_pose(highway, &clip, &time, &loop, model) == (int)key->kind);
            else {
                player.hidden = 1;
                highway_demo_tick(highway, level, &player, .01f);
                assert(!scene->cut_done && !level->mover_state[scene->cut].destroyed);
                assert(highway->demo_rumble == RUMBLE_NONE);
                player.hidden = 0;
                highway_demo_tick(highway, level, &player, .01f);
                assert(scene->cut_done && !level->mover_state[scene->cut].destroyed);
                assert(highway->demo_rumble == RUMBLE_HEAVY);
                assert(level->mover_state[scene->cut].hidden);
                for (unsigned other = phase + 1; other < 4; other++)
                    assert(!highway->demos[other].cut_done);
                highway_demo_tick(highway, level, &player, .01f);
                assert(scene->cut_done && highway->demo_rumble == RUMBLE_NONE);
            }
        }
        highway->scroll.time = highway->scroll.cut_time + scene->start + scene->end + .001f;
        assert(!highway_demo_pose(highway, &clip, &time, &loop, model));
    }
    player_add_event(&player, PEV_WARP, player.y, player.z, 0);
    highway_events(highway, level, &player);
    for (unsigned phase = 0; phase < 4; phase++) assert(highway->demos[phase].cut_done);
    highway->scroll.time = highway->scroll.cut_time + 1;
    highway_clear_arena(highway, level);
    assert(!highway_demo_pose(highway, &clip, &time, &loop, model));
    highway_reset(highway, level);
    assert(!highway->demo_cancelled && highway->scroll.time == 0);
    for (unsigned phase = 0; phase < 4; phase++) {
        assert(!highway->demos[phase].cut_done);
        assert(!level->mover_state[highway->demos[phase].cut].destroyed);
    }
    player_free(&player);
}

static void motion_validation(const Level *level, const char *path) {
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    assert(data && size >= 60);
    Highway highway;
    assert(highway_parse(&highway, level, data, size - 1) < 0);
    uint32_t current, records;
    memcpy(&current, data + 4, 4);
    memcpy(&records, data + 8, 4);
    const size_t motion_size = 12 + (size_t)records * 104;
    assert(current == 5 && size > motion_size + 80);
    const uint32_t legacy = 2;
    memcpy(data + 4, &legacy, 4);
    assert(highway_parse(&highway, level, data, motion_size) == 0 && highway.scroll.duration == 0);
    const uint32_t camera_only = 3;
    memcpy(data + 4, &camera_only, 4);
    assert(highway_parse(&highway, level, data, motion_size + 48) == 0 && !highway.scroll.has_walls);
    memcpy(data + 4, &current, 4);
    float footer[12];
    memcpy(footer, data + motion_size, 48);
    const int invalid[] = {0, 4, 8, 9, 10, 11};
    const float values[] = {1e7f, 1e7f, 0, -1, 91, 100};
    for (unsigned index = 0; index < sizeof(invalid) / sizeof(invalid[0]); index++) {
        memcpy(data + motion_size, footer, 48);
        memcpy(data + motion_size + invalid[index] * 4, &values[index], 4);
        assert(highway_parse(&highway, level, data, size) < 0);
        assert(highway.count == 0 && !highway.scroll.active && highway.support == -1);
    }
    memcpy(data + motion_size, footer, 48);
    if (current >= 4) {
        float walls[8];
        memcpy(walls, data + motion_size + 48, sizeof(walls));
        assert(highway_parse(&highway, level, data, size) == 0 && highway.scroll.has_walls);
        assert(fabsf(highway.scroll.walls[0][2] - 53079.9609375f) < .01f);
        assert(fabsf(highway.scroll.walls[1][0] - 55452.08203125f) < .01f);
        const int fields[] = {0,1,2,3,4,5,6,7,0,1,4};
        const float malformed[] = {1e7f,1e7f,1e7f,1e7f,1e7f,1e7f,1e7f,1e7f,
                                  walls[2],walls[3],walls[2]};
        for (unsigned index = 0; index < sizeof(fields) / sizeof(fields[0]); index++) {
            memcpy(data + motion_size + 48, walls, sizeof(walls));
            memcpy(data + motion_size + 48 + fields[index] * 4, &malformed[index], 4);
            assert(highway_parse(&highway, level, data, size) < 0);
            assert(highway.count == 0 && !highway.scroll.has_walls);
        }
        memcpy(data + motion_size + 48, walls, sizeof(walls));
    }
    /* v5 appends SubSeq_CallWarningShakeCar: the hidden burning car and the parked one that joins it. */
    assert(highway_parse(&highway, level, data, size) == 0 && highway.shake_count == 2);
    assert(highway.shakes[0].hidden != highway.shakes[1].hidden);
    for (unsigned index = 0; index < 2; index++) {
        const HighwayShake *shake = &highway.shakes[index];
        assert(shake->count >= 2 && shake->end > shake->start && shake->keys[0][0] == 0);
        assert(highway_shake_value(shake, shake->keys[shake->count - 1][0], 2) < -5000);
    }
    const uint32_t v4 = 4;
    memcpy(data + 4, &v4, 4);
    assert(highway_parse(&highway, level, data, motion_size + 80) == 0 && !highway.shake_count);
    assert(highway_parse(&highway, level, data, size) < 0);
    memcpy(data + 4, &current, 4);
    assert(highway_parse(&highway, level, data, size - 4) < 0);
    const uint32_t too_many = 3;
    uint32_t shakes;
    memcpy(&shakes, data + motion_size + 80, 4);
    memcpy(data + motion_size + 80, &too_many, 4);
    assert(highway_parse(&highway, level, data, size) < 0 && highway.count == 0);
    memcpy(data + motion_size + 80, &shakes, 4);
    free(data);
}

/* Call_ShakeCar on real assets: the hidden car appears, both swerve left on fire, then are destroyed;
   reset restores the parked car and hides the other again. */
static void shake_playback(Level *level, Highway *highway) {
    assert(highway->shake_count == 2);
    highway_reset(highway, level);
    Player player = {.y=51128, .z=802, .ladder=-1, .health=20};
    const float camera[3] = {-2400, 51128, 900};
    highway_update(highway, level, &player, camera, 1.0f / 60);
    for (unsigned index = 0; index < 2; index++) {
        const HighwayShake *shake = &highway->shakes[index];
        assert(level->mover_state[shake->mover].hidden == shake->hidden);
        assert(level->movers[shake->mover].segment_count == 0);
    }
    highway->shake_state = 1;
    highway->shake_time = 0;
    float previous[2] = {0, 0};
    for (int frame = 0; frame < 330; frame++) {
        highway_update(highway, level, &player, camera, 1.0f / 60);
        for (unsigned index = 0; index < 2; index++) {
            const HighwayShake *shake = &highway->shakes[index];
            const LevelMoverState *state = &level->mover_state[shake->mover];
            if (highway->shake_time < shake->start || highway->shake_time >= shake->end) continue;
            assert(!state->hidden && state->offset[1] <= previous[index] + .01f);
            previous[index] = state->offset[1];
        }
    }
    assert(previous[0] < -5000 && previous[1] < -5000);
    for (int frame = 0; frame < 60; frame++) highway_update(highway, level, &player, camera, 1.0f / 60);
    assert(highway->shake_state == 2);
    for (unsigned index = 0; index < 2; index++)
        assert(level->mover_state[highway->shakes[index].mover].destroyed);
    highway_reset(highway, level);
    highway_update(highway, level, &player, camera, 1.0f / 60);
    for (unsigned index = 0; index < 2; index++)
        assert(level->mover_state[highway->shakes[index].mover].hidden == highway->shakes[index].hidden);
    highway->transition_done = 2;
    highway_update(highway, level, &player, camera, 1.0f / 60);
    assert(highway->shake_state == 2 && level->mover_state[highway->shakes[0].mover].destroyed &&
           level->mover_state[highway->shakes[1].mover].destroyed);
    highway_reset(highway, level);
}

static void scroll_walls(void) {
    const float floor[][4] = {{52000,128,80000,128}};
    Level level = {.segments=floor, .segment_count=1, .spawn_count=1};
    level.spawns[0][1] = 53325;
    level.spawns[0][2] = 192;
    Player player;
    player_init(&player, &level, NULL, 0);
    Highway highway = {.scroll={.active=1, .has_walls=1, .duration=90,
        .distance=22267.953125f, .time=5,
        .walls={{52823.9609375f,-1416.22766f,53079.9609375f,3583.77234f},
                {55452.08203125f,-1416.22766f,55708.08203125f,3583.77234f}}}};
    const float offset = highway_scroll_offset(&highway.scroll);
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){0}, 1.0f/60);
    assert(fabsf(player.y - 53079.9609375f - offset - 34) < .01f);
    assert(player.grid.box_count == 0 && player.grid.boxes == NULL);
    player.y = 55452.08203125f + offset - 34;
    for (int frame = 0; frame < 60; frame++)
        highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.move=1}, 1.0f/60);
    assert(player.y <= 55452.08203125f + offset - 34 + .01f);
    highway.scroll.active = 0;
    const float released = player.y;
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.move=1}, 1.0f/60);
    assert(player.y > released);
    player_free(&player);
    const float blocked[][4] = {{52000,128,80000,128},{54000,128,54000,2048}};
    level.segments = blocked;
    level.segment_count = 2;
    highway.scroll.active = 1;
    for (int cheat = 0; cheat < 2; cheat++) {
        player_init(&player, &level, NULL, 0);
        player.unlimited_life = cheat;
        highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){0}, 1.0f/60);
        assert(player.dead_time == PLAYER_DEATH_TIME && player.hidden && player_has_event(&player, PEV_DEATH));
        assert(player.health == 0);
        assert(player.grid.boxes == NULL && player.grid.box_count == 0);
        player_free(&player);
    }
}

static void dialogue_hold(void) {
    const float floor[][4] = {{0,128,80000,128}};
    Level level = {.segments=floor, .segment_count=1, .spawn_count=1};
    level.spawns[0][1] = 20000;
    level.spawns[0][2] = 192;
    Player player;
    player_init(&player, &level, NULL, 0);
    player.respawn_pending = 0;
    for (int frame = 0; frame < 10; frame++) highway_player_update(&(Highway){0}, &player, &level, NULL, &(PlayerInput){0}, 1.0f/60);
    Highway highway = {.message_open=1};
    const float start = player.y;
    for (int frame = 0; frame < 30; frame++) {
        player.demo = 0;  /* the frame loop rebuilds it */
        highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.move=1, .jump_pressed=frame==0}, 1.0f/60);
    }
    assert(player.y == start && player.grounded && player.demo && highway.dialogue_hold && highway.input_lock);
    /* Radio lines during the forced scroll or the timed fight leave Beck in play. */
    highway.scroll.active = 1;
    player.demo = 0;
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.move=1}, 1.0f/60);
    assert(player.y > start && !highway.input_lock);
    highway.scroll.active = 0;
    highway.timed.state = 1;
    player.demo = 0;
    player.y = player.previous_y = 9000;  /* between the timed fight's walls */
    const float moved = player.y;
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.move=1}, 1.0f/60);
    assert(player.y > moved && !highway.input_lock);
    highway.timed.state = 0;
    highway.message_open = 0;
    highway.intro_state = 1;
    player.demo = 0;
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.move=1}, 1.0f/60);
    assert(highway.input_lock && !highway.dialogue_hold && player.demo);
    player_free(&player);
}

static void brandish_bomb(void) {
    const float floor[][4] = {{0, 0, 4000, 0}};
    Level level = {.segments=floor, .segment_count=1, .plane_x=512,
                   .spawn_count=1, .spawns={{512, 100, 64}}};
    Player player;
    Highway highway = {0};
    const float dt = 1.0f / 60;
    player_init(&player, &level, NULL, 0);
    player_set_character(&player, PLAYER_RAY);
    player_set_weapons(&player, 0x1feu);
    assert(player_select_weapon(&player, PLAYER_WEAPON_BRANDISH));
    player.respawn_pending = 0;
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.shoot_pressed=1, .shoot_held=1}, dt);
    for (int f = 0; f < 40; f++)
        highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.shoot_held=1}, dt);
    assert(player.attack.level == 1);
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){0}, dt);
    assert(player.attack.state == ATTACK_BOMB);

    const Camera cam = {.pos={-288, 200, 192}, .yaw=.7853981634f};
    View view;
    camera_view(&cam, &view);
    for (int f = 0; f < 108; f++) {
        player_brandish_set_view(&player, level.plane_x, cam.pos, view.forward);
        highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){0}, dt);
        if (f == 17) {
            assert(player_brandish_bomb_visible(&player));
            assert(player.bomb_center[0] == 512 && fabsf(player.bomb_center[1] - 1000) < .01f &&
                   fabsf(player.bomb_center[2] - 192) < .01f);
        }
    }
    assert(!player.attack.state);
    /* Same projected position, different depths. The third crate's actor origin is in range even though its
       collision bounds start above it, outside the bomb's projected area. */
    const float positions[3][3] = {{1512, 1000, 192}, {1513, 1000, 192}, {512, 1000, 1192}};
    Crates crates;
    crates_setup(&crates, 20, 8, 48, 0, 100, 0, positions, 3);
    crates_step(&crates, &player, &level, dt);
    assert(crates.c[0].health == 64 && crates.c[1].health == 100 && crates.c[2].health == 64);
    player_free(&player);
}

static void area_enemies(void) {
    static Enemies enemies;
    memset(&enemies, 0, sizeof(enemies));
    enemies.count = 4;
    const float spawn[4] = {28464, 33000, 37232, 40000};
    for (int index = 0; index < 4; index++)
        enemies.e[index] = (Enemy){.alive=1, .spawn_y=spawn[index], .y=33100, .spawned=index == 3, .carry=-1};
    Player player = {.y=33048};
    Highway highway = {.transition=1, .transition_message=1};
    highway_area_enemies(&highway, &player, &enemies);
    assert(enemies.e[0].alive && enemies.hold_fire);  /* no teleport this frame, but White's warning is safe */
    player_add_event(&player, PEV_WARP, player.y, 802, 0);
    highway_area_enemies(&highway, &player, &enemies);
    /* Storm placements and Kismet spawns stay behind; the tunnel's own placement remains. */
    assert(!enemies.e[0].alive && !enemies.e[1].alive && enemies.e[2].alive && !enemies.e[3].alive);
    highway.transition = 0;
    enemies.e[2].alive = 1;
    enemies.e[2].spawn_y = 30000;
    highway_area_enemies(&highway, &player, &enemies);
    assert(enemies.e[2].alive && !enemies.hold_fire);  /* a checkpoint warp is not an area change */
}

static void timed_camera_release(void) {
    const CameraZone zones[] = {
        {{-3600,-1745,16400,3255}, 5, 0, 4, {0}, {0}, 0, 0, 0, 0},
        {{8466.799805f,-1744,10169.200195f,3256}, 15, 1, 4, {0}, {0}, 0, 0, 0, 0}
    };
    Camera camera = {.zones=zones, .zone_count=2};
    Highway highway = {.timed={.state=1}};
    highway_battle_camera(&highway, &camera);
    assert(!camera.removed_zones);
    camera_snap(&camera, 0, 9900, 576, 1);
    const float locked = camera.pos[1];
    assert(camera.zone == 2 && fabsf(locked - 9318) < .01f);
    highway.timed.state = 2;
    highway_battle_camera(&highway, &camera);
    assert(camera.removed_zones == 2);
    camera_follow(&camera, 0, 9900, 576, 1, 1);
    assert(camera.zone == 1 && camera.pos[1] > locked + 500);
    highway.timed.state = 0;
    highway_battle_camera(&highway, &camera);
    assert(!camera.removed_zones);
}

static void timed_flight(const Level *level, const Character *model) {
    timed_camera_release();
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK29]=model};
    static Enemies enemies;
    enemies_init_stage(&enemies, level, models, NULL, 0);
    Player player;
    player_init(&player, level, NULL, 0);
    player.y = 8769.70703125f;
    player.z = 576;
    player.respawn_pending = 0;
    player.invincible = 100;
    Highway highway = {0};
    for (int frame = 0; frame < 1500; frame++) {
        highway_timed_update(&highway, &player, &enemies, 1.0f / 60);
        enemies_update(&enemies, &player, level, &player.grid, 1.0f / 60);
        for (int index = 0; index < enemies.count; index++) {
            const Enemy *enemy = &enemies.e[index];
            assert(enemy->parallel_flight && enemy->facing == -1);
            assert(fabsf(enemy->z - enemy->spawn_z) < .01f);
            assert(enemy->vy >= -1000 && enemy->vy <= 0 && enemy->vz == 0);
        }
    }
    assert(highway.timed.state == 2 && highway.timed.spawned == 32767 && !highway.timed.pending);
    assert(!player.dead_time && !highway.timed.killed && !enemies.score);
    player_free(&player);

    const float wall[][4] = {{9000, 0, 9000, 2000}};
    Level blocked = {.segments=wall, .segment_count=1};
    enemies_init_stage(&enemies, &blocked, models, NULL, 0);
    player_init(&player, &blocked, NULL, 0);
    player.y = 8769;
    player.z = 576;
    const int slot = enemies_spawn_plain(&enemies, ENEMY_ZK29, 9500, 688, -1, &player);
    assert(slot >= 0);
    enemies.e[slot].parallel_flight = 1;
    enemies.e[slot].state = EST_MOVE;
    enemies.e[slot].ay = -1;
    int exploded = 0;
    for (int frame = 0; frame < 120; frame++) {
        enemies_update(&enemies, &player, &blocked, &player.grid, 1.0f / 60);
        assert(enemies.e[slot].y >= 9050);
        for (int event = 0; event < enemies.event_count; event++)
            exploded |= enemies.events[event].type == EEV_ZK29_CRASH;
    }
    assert(!enemies.e[slot].alive && exploded && !enemies.score);
    player_free(&player);
}

static void placed_flight(const Character *model) {
    const float segments[][4] = {{0,0,12000,0}, {3000,0,3000,2000}};
    Level level = {.segments=segments, .segment_count=2};
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK29]=model};
    static Enemies enemies;
    Player player;
    player_init(&player, &level, NULL, 0);
    player.respawn_pending = 0;
    player.z = player.previous_z = 4000;
    for (int long_range = 0; long_range < 2; long_range++) {
        const float range = long_range ? 2600 : 2000;
        EnemyPlacement placement = {.type="zk29", .pos={0,4100,800}, .facing=1, .param={long_range ? range : 0,0}};
        enemies_init_stage(&enemies, &level, models, &placement, 1);
        assert(enemies.count == 1);
        Enemy *flyer = &enemies.e[0];
        player.y = player.previous_y = flyer->y + range;
        enemies_update(&enemies, &player, &level, &player.grid, .01f);
        assert(flyer->state == EST_IDLE && !flyer->active);
        player.y -= 1;
        enemies_update(&enemies, &player, &level, &player.grid, .01f);
        assert(flyer->state == EST_MOVE && flyer->facing == -1 && flyer->y < 4100 && flyer->z == 800);
        player.y = player.previous_y = 12000;
        enemies_update(&enemies, &player, &level, &player.grid, .1f);
        const float before = flyer->y;
        assert(flyer->active && before < 4090 && flyer->z == 800 && flyer->vy == -1000);
        enemy_weaken(&enemies, 0);
        enemies_update(&enemies, &player, &level, &player.grid, .5f);
        assert(flyer->y == before && flyer->z == 800 && flyer->vy == 0 && enemy_weakened(flyer));
        int crashes = 0, tumbled = 0;
        for (int frame = 0; frame < 180; frame++) {
            enemies_update(&enemies, &player, &level, &player.grid, .01f);
            if (flyer->state == EST_MOVE) assert(flyer->z == 800 && flyer->vy >= -700);
            if (flyer->alive && flyer->state == EST_ZK29_CRASH && flyer->z > 800) tumbled = 1;
            for (int event = 0; event < enemies.event_count; event++) crashes += enemies.events[event].type == EEV_ZK29_CRASH;
        }
        assert(tumbled && !flyer->alive && crashes == 1 && !enemies.score);
    }
    player_free(&player);
}

static void timed_battle(const Character *model) {
    const float floor[][4] = {{0,512,12000,512}};
    Level level = {.segments=floor, .segment_count=1, .spawn_count=1};
    level.spawns[0][1] = 8769.70703125f;
    level.spawns[0][2] = 576;
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK29]=model};
    static Enemies enemies;
    enemies_init_stage(&enemies, &level, models, NULL, 0);
    Player player;
    player_init(&player, &level, NULL, 0);
    Highway highway = {0};
    player.z = 4000;
    highway_timed_update(&highway, &player, &enemies, 1);
    assert(!highway.timed.state && !enemies.count);
    player.z = 512;
    highway_timed_update(&highway, &player, &enemies, .5f);
    assert(highway.timed.state == 1 && highway.timed.spawned == 1 && enemies.count == 1);
    assert(fabsf(enemies.e[0].y - 10453.431640625f) < .01f);
    assert(!enemies.e[0].appear && !enemies.e[0].announce && enemies.e[0].facing == -1);
    assert(fabsf(highway.timed.due[1] - 3) < .001f);
    player.demo = 1;
    highway_timed_update(&highway, &player, &enemies, 10);
    assert(highway.timed.time == .5f && enemies.count == 1);
    player.demo = 0;
    for (int frame = 0; frame < 38; frame++)
        highway_timed_update(&highway, &player, &enemies, .5f);
    assert(highway.timed.time == 19.5f && highway.timed.spawned == 32767 && enemies.count == 15);
    assert(highway.timed.state == 1 && !highway.timed.pending);
    player.y = highway_timed_walls[1][0] - 34;
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.move=1}, 1.0f/60);
    assert(player.y <= highway_timed_walls[1][0] - 34 + .01f && !player.dead_time);
    assert(player.grid.box_count == 0 && player.grid.boxes == NULL);
    highway_timed_update(&highway, &player, &enemies, 3.5f);
    assert(highway.timed.state == 2 && highway.timed.time == 23 && enemies.count == 15);
    assert(enemies.score == 0 && !highway.timed.killed);
    for (int index = 0; index < 15; index++) assert(enemies.e[index].alive);
    const float released = player.y;
    highway_player_update(&highway, &player, &level, NULL, &(PlayerInput){.move=1}, 1.0f/60);
    assert(player.y > released);
    player.events[0].type = PEV_RESPAWN;
    player.event_count = 1;
    highway_timed_update(&highway, &player, &enemies, .5f);
    assert(!highway.timed.state && !highway.timed.spawned && !highway.timed.pending);
    player.event_count = 0;
    player.y = level.spawns[0][1];
    enemies.count = ENEMY_MAX;
    for (int index = 0; index < ENEMY_MAX; index++) enemies.e[index].alive = 1;
    highway_timed_update(&highway, &player, &enemies, .5f);
    assert(highway.timed.state == 1 && highway.timed.pending == 1 && !highway.timed.spawned);
    enemies.e[0].spawned = 1;
    enemies.e[0].alive = 0;
    highway_timed_update(&highway, &player, &enemies, .5f);
    assert(highway.timed.spawned == 1 && highway.timed.due[1] == 3.5f);
    player.events[0].type = PEV_WARP;
    player.event_count = 1;
    highway_timed_update(&highway, &player, &enemies, .5f);
    assert(highway.timed.state == 1 && highway.timed.spawned == 1);
    player.event_count = 0;
    highway_timed_update(&highway, &player, &enemies, 23);
    assert(highway.timed.state == 2 && !highway.timed.pending);
    highway_reset(&highway, &level);
    assert(!highway.timed.state && !highway.timed.spawned && !highway.timed.time);
    for (int trial = 0; trial < 2; trial++) {
        highway.timed = (HighwayTimedBattle){.state=1, .spawned=32767, .time=20};
        enemies.score = 200;
        enemies.event_count = 12 + trial;
        for (int index = 0; index < 15; index++) highway.timed.slots[index] = index;
        for (int index = 0; index < 9 + trial; index++)
            enemies.events[index] = (EnemyEvent){.type=index & 1 ? EEV_ABSORB : EEV_EXPLODE, .enemy=index};
        enemies.events[9 + trial] = (EnemyEvent){.type=EEV_EXPLODE, .enemy=0};
        enemies.events[10 + trial] = (EnemyEvent){.type=EEV_ABSORB, .enemy=ENEMY_MAX - 1};
        enemies.events[11 + trial] = (EnemyEvent){.type=EEV_ZK29_CRASH, .enemy=9 + trial};
        highway_timed_update(&highway, &player, &enemies, .01f);
        assert(highway.timed.killed == (1u << (9 + trial)) - 1 && enemies.score == 200);
        highway_timed_update(&highway, &player, &enemies, 3);
        assert(highway.timed.state == 2 && enemies.score == 200u);
        assert(highway_take_rewards(&highway) == (trial ? 2u : 0u));
        assert(!highway_take_rewards(&highway));
        highway_timed_update(&highway, &player, &enemies, 1);
        assert(enemies.score == 200u);
        assert(!highway_take_rewards(&highway));
    }
    highway_reset(&highway, &level);
    assert(!highway.timed.killed && !highway_take_rewards(&highway));
    player_free(&player);
}

static void zk28_terrain(const Character *model) {
    const float segments[][4] = {{0,0,500,0}, {0,0,0,1500}};
    Level level = {.segments=segments, .segment_count=2};
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK28]=model};
    static Enemies enemies;
    Player player;
    player_init(&player, &level, NULL, 0);
    player.respawn_pending = 0;
    player.y = player.previous_y = 5000;
    enemies_init_stage(&enemies, &level, models, NULL, 0);
    const int slot = enemies_spawn_plain(&enemies, ENEMY_ZK28, 430, 72, 1, &player);
    assert(slot >= 0);
    Enemy *tire = &enemies.e[slot];
    tire->state = EST_MOVE;
    enemies_update(&enemies, &player, &level, &player.grid, .01f);
    assert(tire->state == EST_HERALD && tire->z == 72);
    enemies_update(&enemies, &player, &level, &player.grid, .24f);
    assert(tire->state == EST_HERALD && tire->z == 72);
    enemies_update(&enemies, &player, &level, &player.grid, .02f);
    assert(tire->state == EST_FALL && tire->vy == 800 && tire->vz > 1400 && tire->vz < 1500);
    for (int airborne = 0; airborne < 2; airborne++) {
        tire->y = 81;
        tire->z = airborne ? 400 : 72;
        tire->vz = airborne ? -100 : 0;
        tire->vy = -800;
        tire->facing = -1;
        tire->grounded = !airborne;
        tire->state = airborne ? EST_FALL : EST_MOVE;
        enemies_update(&enemies, &player, &level, &player.grid, .01f);
        assert(tire->state == EST_TURN && tire->facing == -1);
        enemies_update(&enemies, &player, &level, &player.grid, .034f);
        assert(tire->state == EST_FALL && tire->facing == 1);
        if (airborne) assert(tire->vy == 800 && tire->vz < 0);
        else assert(tire->vy == 0 && tire->vz > 680 && tire->vz < 750);
    }
    player_free(&player);
}

static void zk30_pursuit_bounds(const Character *model) {
    const float ground[][4] = {{0,0,5000,0}};
    Level level = {.segments=ground, .segment_count=1};
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK30]=model};
    static Enemies enemies;
    Player player;
    player_init(&player, &level, NULL, 0);
    player.respawn_pending = 0;
    player.z = player.previous_z = 0;
    for (int direction = -1; direction <= 1; direction += 2) {
        EnemyPlacement placement = {.type="zk30", .pos={0,2300 + direction * 200,600}, .facing=direction,
                                    .param={2100,2500}};
        player.y = player.previous_y = placement.pos[1] + direction * 1000;
        enemies_init_stage(&enemies, &level, models, &placement, 1);
        Enemy *flyer = &enemies.e[0];
        flyer->state = EST_MOVE;
        enemies_update(&enemies, &player, &level, &player.grid, .01f);
        assert(flyer->state == EST_ZK30_RETREAT && flyer->x == 0 && flyer->z == 600);
        for (int frame = 0; frame < 60; frame++) enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
        assert(flyer->state == EST_ZK30_RETREAT && flyer->x < -900 && flyer->z == 600);
        assert(!enemies.bullets[0].active);
        placement.param[0] = placement.param[1] = 0;
        enemies_init_stage(&enemies, &level, models, &placement, 1);
        flyer->state = EST_MOVE;
        enemies_update(&enemies, &player, &level, &player.grid, .01f);
        assert(flyer->state == EST_MOVE && flyer->x == 0);
    }
    player_free(&player);
}

static void zk30_missiles(const Character *model) {
    const float ground[][4] = {{-20000,0,20000,0}};
    Level level = {.segments=ground, .segment_count=1};
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK30]=model};
    const EnemyPlacement placement = {.type="zk30", .pos={0,1450,900}, .facing=-1};
    static Enemies enemies;
    Player player;
    player_init(&player, &level, NULL, 0);
    player.respawn_pending = 0;
    player.y = player.previous_y = 1000;
    player.z = player.previous_z = 0;
    enemies_init_stage(&enemies, &level, models, &placement, 1);
    int fired = 0;
    unsigned phases = 0;
    EnemyBullet missile = {0};
    float previous_launch = -10;
    for (int frame = 0; frame < 60 * 4; frame++) {
        enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
        int live = 0;
        for (int index = 0; index < ENEMY_MAX_BULLETS; index++) {
            const EnemyBullet *b = &enemies.bullets[index];
            if (!b->active || b->missile_phase == ZK30_MISSILE_BLAST) continue;
            assert(b->fx_kind == BULLET_FX_ZK30 && b->missile_owner == 0);
            live++;
            if (index != 0) continue;
            const float age = 5 - b->life;
            phases |= 1u << b->missile_phase;
            if (b->missile_phase == ZK30_MISSILE_DROP) assert(age <= .301f && b->vz < 0 && b->vy == 0);
            if (b->missile_phase == ZK30_MISSILE_RISE) assert(age >= .299f && age <= .701f && b->vz > 0);
            if (b->missile_phase == ZK30_MISSILE_HANG) assert(age >= .699f && age <= 1.201f && b->vz == 0);
            if (b->missile_phase == ZK30_MISSILE_HOME && missile.active == 0 && b->missile_sample >= .15f) missile = *b;
        }
        assert(live <= 1);
        for (int index = 0; index < enemies.event_count; index++) if (enemies.events[index].type == EEV_FIRE) {
            const float time = frame / 60.0f;
            assert(time - previous_launch > 1.5f);
            previous_launch = time;
            fired++;
        }
    }
    assert(phases == 15 && fired == 1 && missile.active);
    memset(enemies.bullets, 0, sizeof(enemies.bullets));
    enemies.e[0].hold = 1;
    enemies.e[0].y = -10000;
    enemies.bullets[0] = missile;
    player.y = player.previous_y = 10000;
    enemies_update(&enemies, &player, &level, &player.grid, .1f);
    assert(enemies.bullets[0].missile_target == missile.missile_target);
    enemies_update(&enemies, &player, &level, &player.grid, .15f);
    assert(enemies.bullets[0].missile_target != missile.missile_target);

    /* A shot breaks it while nearby without starting a delayed blast. */
    enemies.bullets[0] = missile;
    player.health = 20;
    player.y = player.previous_y = missile.pos[1] + 58;
    player.z = player.previous_z = missile.pos[2] - 64;
    player.shots[0] = (Shot){.active=1,.swept=1,.dir=-1,.previous_y=player.y,.pos={0,missile.pos[1],missile.pos[2]}};
    enemies_update(&enemies, &player, &level, &player.grid, .016f);
    assert(!enemies.bullets[0].active && player.health == 20 && enemies.events[0].type == EEV_ZK30_BREAK);

    /* Natural expiry shuts down, then does one radial damage check after .1 s. */
    enemies.bullets[0] = missile;
    enemies.bullets[0].life = .01f;
    enemies_update(&enemies, &player, &level, &player.grid, .01f);
    assert(enemies.bullets[0].missile_phase == ZK30_MISSILE_BLAST && player.health == 20);
    assert(enemies.events[0].type == EEV_BULLET_HIT);
    enemies_update(&enemies, &player, &level, &player.grid, .11f);
    assert(!enemies.bullets[0].active && player.health == 18);

    const float wall[][4] = {{1200,0,1200,2000}};
    Level blocked = {.segments=wall, .segment_count=1};
    Player target;
    player_init(&target, &blocked, NULL, 0);
    target.respawn_pending = 0;
    target.y = target.previous_y = 1000;
    target.z = target.previous_z = missile.pos[2] - 64;
    target.health = 20;
    enemies.bullets[0] = missile;
    enemies.bullets[0].pos[1] = 1230;
    enemies.bullets[0].speed = 400;
    enemies.bullets[0].missile_heading = enemies.bullets[0].missile_target = 3.14159265f;
    enemies_update(&enemies, &target, &blocked, &target.grid, .14f);
    assert(!enemies.bullets[0].active && target.health == 20 && enemies.events[0].type == EEV_BULLET_HIT);
    assert(fabsf(enemies.bullets[0].pos[1] - 1225) < .01f);
    player_free(&target);

    for (int cancel = 0; cancel < 2; cancel++) {
        enemies.bullets[0] = missile;
        if (cancel) enemies.hold_fire = 1;
        else enemies.e[0].alive = 0;
        enemies_update(&enemies, &player, &level, &player.grid, .2f);
        assert(!enemies.bullets[0].active && player.health == 18);
        assert(enemies.events[0].type == (cancel ? EEV_BULLET_VANISH : EEV_ZK30_BREAK));
    }

    /* Held by the area change, the chaser keeps its distance to Beck without firing; it attacks again afterwards. */
    enemies_init_stage(&enemies, &level, models, &placement, 1);
    player.y = player.previous_y = 1000;
    for (int held = 1; held >= 0; held--) {
        enemies.hold_fire = held;
        fired = 0;
        for (int frame = 0; frame < 60 * 4; frame++) {
            enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
            for (int index = 0; index < enemies.event_count; index++) fired += enemies.events[index].type == EEV_FIRE;
            if (held) assert(enemies.e[0].state != EST_ATTACK && !enemies.bullets[0].active);
        }
        assert(enemies.e[0].alive && enemies.e[0].active && (held ? !fired : fired >= 1));
        if (held) player.y = player.previous_y = 2500;
    }
    assert(enemies.e[0].y > 1900);
    player_free(&player);
}

static void forced_battle(const Level *level, const Character *const models[ENEMY_TYPES]) {
    static Enemies enemies;
    enemies_init_stage(&enemies, level, models, NULL, 0);
    Crates crates = {0};
    Highway highway = {0};
    Player player;
    player_init(&player, level, NULL, 0);
    player.y = 47991.50390625f;
    player.z = 3000;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, 10);
    assert(!highway.battle.state && !crates.wall_count);
    player.z = 128;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .125f);
    assert(highway.battle.state == 1 && !highway.battle.spawned && crates.wall_count == 2);
    assert(player.grid.box_count == 2 && player.grid.boxes == (const float (*)[4])crates.boxes);
    player.demo = 1;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, 10);
    assert(highway.battle.time == .125f && highway.battle.elapsed == .125f && !highway.battle.spawned);
    player.demo = 0;
    const int counts[] = {5,4,4,5};
    const float times[4][5] = {{1,2.5f,4,5.5f,5.5f}, {1,2,2,2}, {1,1,4,4}, {1,1.5f,1.5f,2,2}};
    const float first_y[] = {49173.8828125f,47957.84765625f,48192.31640625f,48725.6484375f};
    const int types[4][5] = {{ENEMY_ZK28,ENEMY_ZK28,ENEMY_ZK28,ENEMY_ZK28,ENEMY_ZK28},
                           {ENEMY_ZK05,ENEMY_ZK28,ENEMY_ZK28,ENEMY_ZK28}, {ENEMY_ZK01,ENEMY_ZK01,ENEMY_ZK06,ENEMY_ZK06},
                           {ENEMY_ZK28,ENEMY_ZK28,ENEMY_ZK28,ENEMY_ZK28,ENEMY_ZK28}};
    for (int wave = 0; wave < 4; wave++) {
        while (highway.battle.time < times[wave][counts[wave] - 1]) {
            highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .125f);
            unsigned expected = 0;
            for (int index = 0; index < counts[wave]; index++)
                if (highway.battle.time >= times[wave][index]) expected |= 1u << index;
            assert(highway.battle.spawned == expected);
        }
        assert(highway.battle.wave == wave && crates.wall_count == 2);
        for (int index = 0; index < counts[wave]; index++) {
            Enemy *enemy = &enemies.e[highway.battle.slots[index]];
            assert(enemy->type == types[wave][index] && enemy->spawned && enemy->alive);
            if (!index) assert(enemy->spawn_y == first_y[wave]);
            assert(enemy->appear > 0 && enemy->facing == (player.y > enemy->spawn_y ? 1 : -1));
            if (enemy->type == ENEMY_ZK01) assert(enemy->dont_move);
            if (enemy->type == ENEMY_ZK06) assert(enemy->carry >= 0 && enemies.e[enemy->carry].type == ENEMY_DRUM);
            enemy->alive = 0;
        }
        highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .125f);
        assert(highway.battle.wave == wave + 1);
    }
    assert(highway.battle.state == 2 && !crates.wall_count && !player.grid.box_count);
    assert(enemies.score == 0 && highway.battle.elapsed == 14);
    assert(highway_take_rewards(&highway) == 1 && !highway_take_rewards(&highway));
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, 10);
    assert(highway.battle.wave == 4 && highway.battle.state == 2 && enemies.score == 0);
    assert(!highway_take_rewards(&highway));
    player.events[0].type = PEV_RESPAWN;
    player.event_count = 1;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .01f);
    assert(!highway.battle.state && !highway.battle.spawned && !highway.battle.elapsed && !crates.wall_count);
    player.event_count = 0;
    enemies.count = ENEMY_MAX;
    for (int index = 0; index < ENEMY_MAX; index++) enemies.e[index].alive = 1;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, 5);
    assert(highway.battle.state == 1 && !highway.battle.spawned);
    enemies.e[0].spawned = 1;
    enemies.e[0].alive = 0;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .125f);
    assert(highway.battle.spawned == 1 && highway.battle.spawned_at[0] == 5.125f);
    enemies.e[0].alive = 0;  /* the next factory can reuse this slot, but still has its own delay */
    player.events[0].type = PEV_WARP;
    player.event_count = 1;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, 1.375f);
    assert(highway.battle.state == 1 && highway.battle.spawned == 1 && crates.wall_count == 2);
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .125f);
    assert(highway.battle.spawned == 3 && highway.battle.slots[0] == highway.battle.slots[1]);
    player.events[0].type = PEV_RESPAWN;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .01f);
    assert(!highway.battle.state && !crates.wall_count && !player.grid.box_count);
    player.event_count = 0;
    for (int trial = 0; trial < 3; trial++) {
        highway.battle = (HighwayBattle){.state=1, .wave=3, .spawned=31, .elapsed=34.75f + .25f * trial};
        enemies.score = 200;
        highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .25f);
        assert(highway.battle.state == 2 && enemies.score == 200);
        assert(!highway_take_rewards(&highway));
    }
    highway.battle = (HighwayBattle){.state=1, .wave=3, .spawned=31, .elapsed=34.5f};
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .25f);
    assert(highway.battle.state == 2 && enemies.score == 200);
    assert(highway_take_rewards(&highway) == 1);
    highway.reward_events = 3;
    player.event_count = 1;
    player.events[0].type = PEV_RESPAWN;
    highway_battle_update(&highway, &player, &enemies, &crates, &player.grid, .01f);
    assert(!highway_take_rewards(&highway));
    player_free(&player);
}

static void encounters(Level *level, Highway *highway, const char *directory, char **model_paths) {
    char path[512], error[256];
    int count = 0;
    snprintf(path, sizeof(path), "%s/enemies.bin", directory);
    EnemyPlacement *placed = stage_enemies_load(path, &count);
    assert(placed && count == 44);
    unsigned types[ENEMY_TYPES] = {0};
    for (int index = 0; index < count; index++) {
        const int type = enemy_type_named(placed[index].type);
        assert(type >= 0 && type < ENEMY_TYPES);
        types[type]++;
    }
    assert(types[ENEMY_ZK28] == 6 && types[ENEMY_ZK29] == 20 && types[ENEMY_ZK30] == 5);
    const int model_types[] = {ENEMY_ZK28,ENEMY_ZK29,ENEMY_ZK30,ENEMY_ZK01,ENEMY_ZK05,ENEMY_ZK06,ENEMY_DRUM};
    Character characters[sizeof(model_types) / sizeof(model_types[0])];
    const Character *models[ENEMY_TYPES] = {0};
    for (unsigned index = 0; index < sizeof(model_types) / sizeof(model_types[0]); index++) {
        assert(character_load(&characters[index], model_paths[index], error, sizeof(error)) == 0);
        models[model_types[index]] = &characters[index];
    }
    forced_battle(level, models);
    zk28_terrain(&characters[0]);
    for (unsigned index = 3; index < sizeof(model_types) / sizeof(model_types[0]); index++)
        models[model_types[index]] = NULL;
    timed_flight(level, &characters[1]);
    placed_flight(&characters[1]);
    timed_battle(&characters[1]);
    zk30_missiles(&characters[2]);
    zk30_pursuit_bounds(&characters[2]);
    static Enemies enemies;
    enemies_init_stage(&enemies, level, models, placed, count);
    assert(enemies.count == 31);
    for (int type = ENEMY_ZK28; type <= ENEMY_ZK30; type++) {
        assert(enemies.clips[type][EA_STAY] >= 0 && enemies.clips[type][EA_MOVE] >= 0 &&
               enemies.clips[type][EA_DAMAGE] >= 0);
        enemies_reset(&enemies);
        int target = -1;
        for (int index = 0; index < enemies.count; index++) {
            if (enemies.e[index].type == type && target < 0) target = index;
            else enemies.e[index].alive = 0;
        }
        assert(target >= 0);
        Enemy *enemy = &enemies.e[target];
        assert(enemy->health == 64);
        Player player;
        player_init(&player, level, NULL, 0);
        player.respawn_pending = 0;
        player.y = enemy->y - (type == ENEMY_ZK30 ? 1000 : 400);
        const float ground = collide_down(&player.grid, level, player.y, enemy->z + 100, enemy->z - 1500);
        player.z = COLLIDE_HIT_GROUND(ground) ? ground : enemy->z - 200;
        player.invincible = 100;
        enemy->spawned = 1;
        int fired = 0, moved = 0;
        float peak_roll = 0;
        const float start_z = enemy->z;
        for (int frame = 0; frame < 600; frame++) {
            /* Beck hops: Zk30 must not follow him up (MoveDirection is Y only). */
            if (type == ENEMY_ZK30) player.z = (COLLIDE_HIT_GROUND(ground) ? ground : start_z - 200) + (frame % 60 < 30 ? 300 : 0);
            enemies_update(&enemies, &player, level, &player.grid, 1.0f / 60);
            moved |= fabsf(enemy->y - enemy->spawn_y) > 10 || fabsf(enemy->z - enemy->spawn_z) > 10;
            peak_roll = fmaxf(peak_roll, enemy->roll_speed);
            for (int index = 0; index < enemies.event_count; index++) fired += enemies.events[index].type == EEV_FIRE;
            assert(enemy->y > -1e6f && enemy->y < 1e6f && enemy->z > -1e6f && enemy->z < 1e6f);
            if (type == ENEMY_ZK30 && enemy->alive && !enemy_weakened(enemy)) assert(fabsf(enemy->z - start_z) < .01f);
        }
        assert(moved);
        if (type == ENEMY_ZK28) assert(peak_roll > 460 && peak_roll <= 480);
        if (type == ENEMY_ZK30) assert(fired >= 2);
        player_free(&player);
    }
    for (unsigned index = 0; index < sizeof(model_types) / sizeof(model_types[0]); index++)
        character_free(&characters[index]);
    free(placed);
    Player player;
    player_init(&player, level, NULL, 0);
    highway_reset(highway, level);
    player.y = BS07_SPAWN_Y - 600;
    const float camera[3] = {-2100, player.y, 328};
    highway_update(highway, level, &player, camera, 1.0f / 60);
    highway->scroll.active = 1;
    highway->scroll.time = 42;
    highway_clear_arena(highway, level);
    assert(!highway->scroll.active && highway->scroll.finished);
    highway_update(highway, level, &player, camera, 1.0f / 60);
    for (unsigned index = 0; index < highway->count; index++)
        if (highway->motion[index].boss_cut) assert(level->mover_state[index].hidden && level->mover_state[index].destroyed);
    BossBs05 boss;
    bs07_init_stage(&boss, &player.grid, level, NULL);
        const float boss_floor = collide_down(&player.grid, level, BS07_SPAWN_Y, 403.4573f, -196.5427f);
        assert(boss.brandish && bs07_can_enter(&player) && COLLIDE_HIT_GROUND(boss_floor) &&
            boss_floor > 80 && boss_floor < 300 && fabsf(boss.z - boss_floor) < .01f);
    boss.state = BS05_WAIT;
    bs07_ground(&boss, &player.grid, level);
    assert(fabsf(boss.z - boss_floor) < .01f);
    assert(boss.arena[1] == boss.z);
    boss.state = BS07_JUMP;
    boss.z += 512;
    const float airborne = boss.z;
    bs07_ground(&boss, &player.grid, level);
    assert(boss.z == airborne);
    const int rates[3] = {30, 60, 120};
    for (int index = 0; index < 3; index++) {
        bs07_init_stage(&boss, &player.grid, level, NULL);
        bs05_state(&boss, BS05_WAIT);
        player.z = boss.z;
        player.invincible = 10000;
        int health = BS07_HEALTH, grounded_frames = 0, special = 0, landed_after_special = 0;
        for (int frame = 0; frame < rates[index] * 32; frame++) {
            if (frame == rates[index] * 8) boss.weaken = 100;
            if (frame == rates[index] * 16) health = BS07_HEALTH / 2;
            bs07_ground(&boss, &player.grid, level);
            bs07_update(&boss, &player, NULL, NULL, &health, 1.0f / rates[index]);
            special |= boss.state == BS07_SPECIAL;
            if (boss.state == BS05_WAIT || boss.state == BS07_MOVE || boss.state == BS07_CUT ||
                boss.state == BS07_SLIDE || boss.state == BS07_RECOVER) {
                grounded_frames++;
                if (special) landed_after_special = 1;
                assert(fabsf(boss.z - boss.arena[1]) < 4);
                assert(boss.arena[1] > 80 && boss.arena[1] < 300);
            }
        }
        if (grounded_frames <= rates[index] * 5 || !special || !landed_after_special)
            fprintf(stderr, "Brandish %d Hz: grounded=%d special=%d landed=%d state=%d y=%f z=%f floor=%f\n",
                rates[index], grounded_frames, special, landed_after_special, boss.state, boss.y, boss.z, boss.arena[1]);
        assert(grounded_frames > rates[index] * 5 && special && landed_after_special);
    }
    highway_reset(highway, level);
    assert(!highway->scroll.active && !highway->scroll.finished && highway->scroll.time == 0);
    assert(highway->scroll.duration == 90);
    for (unsigned index = 0; index < highway->count; index++)
        if (highway->motion[index].boss_cut) assert(!level->mover_state[index].hidden && !level->mover_state[index].destroyed);
    player_free(&player);
}

static void helper_playback(Level *level, Highway *highway, const char *directory) {
    assert(highway->helper_count == 3 && highway->helpers[0].end == 9 && highway->helpers[1].end == 45);
    char path[512], error[256];
    StageDialogue dialogue;
    snprintf(path, sizeof(path), "%s/dialogue.bin", directory);
    assert(stage_dialogue_load(&dialogue, path) == 0 && dialogue.message_count == 18);
    StageDialogueRun run = {.data = &dialogue};
    for (int index = 0; index < DIALOGUE_MAX; index++) run.wait[index] = -1;
    const int messages[] = {5, 7, 8, 9};
    for (unsigned index = 0; index < sizeof(messages) / sizeof(messages[0]); index++) {
        const int slot = dialogue_index(&dialogue, messages[index]);
        assert(slot >= 0 && dialogue.messages[slot].kind == DIALOGUE_SCRIPTED);
        stage_dialogue_trigger(&run, messages[index]);
        assert(run.wait[slot] == dialogue.messages[slot].delay);
        run.done[slot] = 1;
        run.wait[slot] = -1;
        stage_dialogue_trigger(&run, messages[index]);
        assert(run.wait[slot] == -1);
    }
    const int ex_mode = dialogue_index(&dialogue, 14);
    assert(ex_mode >= 0 && dialogue.messages[ex_mode].kind == DIALOGUE_COMBAT && dialogue.messages[ex_mode].count == 2);
    assert(run.wait[ex_mode] < 0);
    stage_dialogue_combat(&run);
    assert(run.wait[ex_mode] == 0);
    run.done[ex_mode] = 1;
    run.wait[ex_mode] = -1;
    stage_dialogue_combat(&run);
    assert(run.wait[ex_mode] < 0);
    stage_dialogue_boss(&run);
    assert(!run.done[ex_mode] && run.wait[ex_mode] < 0);
    stage_dialogue_free(&dialogue);
    snprintf(path, sizeof(path), "%s/support.bin", directory);
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    assert(data && highway_helper_parse(highway, level, data, size - 1) < 0 && highway->helper_count == 3);
    const uint32_t invalid = 17;
    memcpy(data + 88, &invalid, 4);
    assert(highway_helper_parse(highway, level, data, size) < 0 && highway->helper_count == 3);
    free(data);
    Character helper = {0};
    snprintf(path, sizeof(path), "%s/helper.bin", directory);
    assert(character_load(&helper, path, error, sizeof(error)) == 0 && helper.bone_count == 90 && helper.clip_count == 6);
    Player player = {.y = 16520, .z = 600};
    const char *clip;
    float time, model[12];
    int loop;
    highway_reset(highway, level);
    highway->helper_enabled = 0;
    highway_helper_tick(highway, level, &player, .01f);
    assert(!highway->helper_started && !highway_helper_pose(highway, &clip, &time, &loop, model));
    assert(level->mover_state[highway->helper_truck].hidden);
    highway->helper_enabled = 1;
    highway_helper_tick(highway, level, &player, .01f);
    assert(highway->helper_started && highway_helper_pose(highway, &clip, &time, &loop, model));
    const float before = highway->helper_time;
    player.dead_time = 1;
    highway_helper_tick(highway, level, &player, 1);
    assert(highway->helper_time == before);
    player.dead_time = 0;
    for (unsigned scene = 0; scene < 2; scene++) {
        for (unsigned animation = 0; animation < highway->helpers[scene].animation_count; animation++) {
            const HighwayDemoAnim *entry = &highway->helpers[scene].animations[animation];
            if (scene) highway->scroll.time = highway->scroll.helper_time + entry->start + .001f;
            else highway->helper_time = entry->start + .001f;
            assert(highway_helper_pose(highway, &clip, &time, &loop, model));
            assert(!strcmp(clip, entry->clip) && character_clip(&helper, clip) >= 0);
            assert(fabsf(time - entry->offset - .001f * entry->rate) < .001f && loop == (int)entry->loop);
        }
        highway->helper_time = highway->helpers[0].end;
    }
    highway_helper_tick(highway, level, &player, .01f);
    assert(!level->mover_state[highway->helper_truck].hidden);
    highway->helper_enabled = 0;
    highway_helper_tick(highway, level, &player, .01f);
    assert(level->mover_state[highway->helper_truck].hidden && !highway_helper_pose(highway, &clip, &time, &loop, model));
    highway->helper_enabled = 1;
    highway->scroll.time = highway->scroll.helper_time + 45;
    highway_helper_tick(highway, level, &player, .01f);
    assert(level->mover_state[highway->helper_truck].hidden && !highway_helper_pose(highway, &clip, &time, &loop, model));
    highway->scroll.time = highway->scroll.helper_time + 1;
    highway->demo_cancelled = 1;
    highway_helper_tick(highway, level, &player, .01f);
    assert(level->mover_state[highway->helper_truck].hidden && !highway_helper_pose(highway, &clip, &time, &loop, model));
    highway_reset(highway, level);
    assert(!highway->helper_started && highway->helper_time == 0 && highway->helper_enabled);
    highway->helper_enabled = 0;
    player.dead_time = 0;
    const int sunset = level_mover_find(level, "map13_stage03:13");
    assert(sunset >= 0);
    highway->furthest_y = highway->motion[sunset].area[0];
    highway_demo_tick(highway, level, &player, .01f);
    assert(highway->dialogue_events == 0);
    /* MS0007 waits for the sunset change's teleport, not for reaching the trigger. */
    highway->transition = 2;
    highway->transition_time = 1;
    highway_demo_tick(highway, level, &player, .01f);
    assert(highway->dialogue_events == 1);
    highway->transition = 0;
    highway_demo_tick(highway, level, &player, .01f);
    assert(highway->dialogue_events == 0);
    highway->scroll.time = highway->scroll.cut_time + .01f;
    highway_demo_tick(highway, level, &player, .01f);
    assert(highway->dialogue_events == 2);
    highway_demo_tick(highway, level, &player, .01f);
    assert(highway->dialogue_events == 0);
    highway_reset(highway, level);
    character_free(&helper);
}

static void cut_playback(Level *level, Highway *highway, const char *directory) {
    assert(highway->cut_count == 8);
    char path[512], error[256];
    snprintf(path, sizeof(path), "%s/cutscene.bin", directory);
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    assert(data && highway_cut_parse(highway, data, size - 1) < 0 && highway->cut_count == 8);
    const unsigned invalid = 4;
    memcpy(data + 16, &invalid, 4);
    assert(highway_cut_parse(highway, data, size) < 0 && highway->cut_count == 8);
    free(data);
    Character models[4] = {0};
    for (unsigned asset = 0; asset < 4; asset++) {
        snprintf(path, sizeof(path), "%s/cut%u.bin", directory, asset);
        assert(character_load(&models[asset], path, error, sizeof(error)) == 0);
        assert(models[asset].bone_count == 4);
        assert(models[asset].unlit);
        for (uint32_t section = 0; section < models[asset].section_count; section++) {
            const CharSection *material = &models[asset].sections[section];
            assert(material->shade == -1 && material->diffuse >= 0);
            assert((uint32_t)material->diffuse < models[asset].texture_count);
        }
    }
    Player player = {0};
    for (unsigned index = 0; index < highway->cut_count; index++) {
        const HighwayCut *cut = &highway->cuts[index];
        const HighwayDemoScene *scene = &highway->demos[cut->scene];
        const char *clip;
        float time, model[12];
        highway_reset(highway, level);
        assert(!highway_cut_pose(highway, level, cut->asset, &clip, &time, model));
        highway->scroll.time = highway->scroll.cut_time + scene->start + cut->start + .001f;
        highway_demo_tick(highway, level, &player, .01f);
        assert(level->mover_state[scene->cut].hidden && !level->mover_state[scene->cut].destroyed);
        assert(highway_cut_pose(highway, level, cut->asset, &clip, &time, model));
        assert(!strcmp(clip, cut->animations[0].clip) && character_clip(&models[cut->asset], clip) >= 0);
        assert(fabsf(time - .0012f) < .001f);
        assert(model[9] == level->movers[scene->cut].location[0] + cut->offset[0]);
        highway->scroll.time += cut->animations[1].start;
        highway_demo_tick(highway, level, &player, .01f);
        assert(highway_cut_pose(highway, level, cut->asset, &clip, &time, model));
        assert(!strcmp(clip, cut->animations[1].clip) && character_clip(&models[cut->asset], clip) >= 0);
        highway->scroll.time = highway->scroll.cut_time + scene->start + cut->start + cut->destroy_time + .001f;
        highway_demo_tick(highway, level, &player, .01f);
        assert(level->mover_state[scene->cut].destroyed);
        highway->scroll.time = highway->scroll.cut_time + scene->start + cut->start + cut->duration + .001f;
        assert(!highway_cut_pose(highway, level, cut->asset, &clip, &time, model));
        highway->demo_cancelled = 1;
        assert(!highway_cut_pose(highway, level, cut->asset, &clip, &time, model));
    }
    /* Fixed roof cuts and moving lane explosions run on separate event tracks. */
    static const EffectLibrary empty_library = {0};
    static EffectWorld world;
    fx_world_init(&world, &empty_library);
    for (unsigned index = 0; index < highway->cut_count; index++) {
        const HighwayCut *cut = &highway->cuts[index];
        HighwayDemoScene *scene = &highway->demos[cut->scene];
        if (cut->scene == 3) {
            assert(cut->explode[0] == -1 && cut->explode[1] == -1);
            highway_reset(highway, level);
            const float start = highway->scroll.cut_time + scene->start;
            highway->scroll.time = start + 3.67f;
            highway_demo_tick(highway, level, &player, .01f);
            highway_demo_effects(highway, &world, NULL);
            assert((scene->presentation_done & 31u) == HIGHWAY_CUT_OMEN && scene->cut_fx_done);
            highway->scroll.time = start + 4.27f;
            highway_demo_tick(highway, level, &player, .01f);
            highway_demo_effects(highway, &world, NULL);
            assert((scene->presentation_done & 31u) == 15u);
            float shake[3] = {0};
            highway_demo_camera_shake(highway, shake);
            assert(fabsf(shake[0]) > .001f);
            const char *clip;
            float time, model[12];
            assert(highway_cut_pose(highway, level, cut->asset, &clip, &time, model));
            highway->scroll.time = start + 4.43f;
            highway_demo_effects(highway, &world, NULL);
            assert((scene->presentation_done & 31u) == 31u);
            assert(!highway_cut_pose(highway, level, cut->asset, &clip, &time, model));
            continue;
        }
        assert(cut->destroy_time < cut->explode[0] && cut->explode[0] < cut->explode[1] &&
               cut->explode[1] < cut->duration);
        highway_reset(highway, level);
        highway->scroll.time = highway->scroll.cut_time + scene->start + cut->start + cut->explode[0] - .01f;
        highway_demo_effects(highway, &world, NULL);
        assert(!scene->explode_done && (scene->presentation_done & 31u) == (HIGHWAY_CUT_OMEN | HIGHWAY_CUT_ROOF));
        highway->scroll.time += .02f;
        highway_demo_effects(highway, &world, NULL);
        assert(scene->explode_done == 1);
        highway->scroll.time = highway->scroll.cut_time + scene->start + cut->start + cut->explode[1] + .01f;
        highway_demo_effects(highway, &world, NULL);
        assert(scene->explode_done == 3);
        highway->demo_cancelled = 1;
        scene->explode_done = 0;
        highway_demo_effects(highway, &world, NULL);
        assert(!scene->explode_done);
    }
    for (unsigned asset = 0; asset < 4; asset++) character_free(&models[asset]);
    highway_reset(highway, level);
}

static void ride_playback(Level *level, Highway *highway, const char *directory) {
    assert(highway->ride_count == 6);
    char path[512];
    snprintf(path, sizeof(path), "%s/ride.bin", directory);
    size_t size = 0;
    uint8_t *data = file_read_all(path, &size);
    assert(data && highway_ride_parse(highway, level, data, size - 1) < 0);
    assert(highway->ride_count == 6);
    uint32_t invalid = 3;
    memcpy(data + size - 4, &invalid, 4);
    assert(highway_ride_parse(highway, level, data, size) < 0 && highway->ride_count == 6);
    free(data);
    Player player = {0};
    highway_reset(highway, level);
    for (unsigned index = 0; index < highway->ride_count; index++) {
        const LevelMoverState *state = &level->mover_state[highway->rides[index].translation.mover];
        assert(state->hidden && state->destroyed);
    }
    for (unsigned index = 0; index < highway->ride_count; index++) {
        const HighwayRide *ride = &highway->rides[index];
        const HighwayCarLoop *track = &ride->translation;
        LevelMoverState *state = &level->mover_state[track->mover];
        /* Just after the first key: the sum may round to a time before the scene. The cars do up to 2600 units/s. */
        highway->scroll.time = highway->scroll.cut_time + highway->demos[ride->scene].start + track->keys[0].time + 1e-5f;
        highway_ride_tick(highway, level, &player, 1.0f / 60);
        assert(!state->hidden && !state->destroyed);
        assert(fabsf(state->offset[0]) < .01f && fabsf(state->offset[1]) < .05f && fabsf(state->offset[2]) < .01f);
        highway->scroll.time += 1;
        highway_ride_tick(highway, level, &player, 1.0f / 60);
        const float offset = state->offset[1];
        player.dead_time = 1;
        highway->scroll.time += 1;
        highway_ride_tick(highway, level, &player, 1.0f / 60);
        assert(state->offset[1] == offset);
        player.dead_time = 0;
    }
    highway->demo_cancelled = 1;
    highway_ride_tick(highway, level, &player, 1.0f / 60);
    for (unsigned index = 0; index < highway->ride_count; index++)
        assert(level->mover_state[highway->rides[index].translation.mover].hidden);
    highway_reset(highway, level);
    assert(!highway->demo_cancelled);
}

static void respawn_audit(Level *level, Highway *highway, int cheat) {
    for (unsigned spawn = 0; spawn < level->spawn_count; spawn++) {
        highway_reset(highway, level);
        Player player;
        player_init(&player, level, NULL, spawn);
        player.unlimited_life = cheat;
        fprintf(stderr, "Highway respawn %u cheat %d: authored %.3f %.3f, feet %.3f %.3f\n",
            spawn, cheat, level->spawns[spawn][1], level->spawns[spawn][2], player.y, player.z);
        for (int cycle = 0; cycle < 4; cycle++) {
            if (cycle) {
            highway->scroll.active = 1;
            highway->scroll.time = 40;
                player_kill(&player, level->plane_x);
            highway_player_update(highway, &player, level, NULL, &(PlayerInput){0}, 5);
            assert(player_has_event(&player, PEV_RESPAWN) && !player_has_event(&player, PEV_WARP));
                highway_events(highway, level, &player);
            assert(!highway->scroll.active && highway->scroll.time == 0);
            assert(player.unlimited_life == cheat);
            }
            for (int frame = 0; frame < 240; frame++) {
                const float camera[3] = {level->plane_x - 2100, player.y, player.z + 390};
                highway_update(highway, level, &player, camera, 1.0f / 60);
                highway_player_update(highway, &player, level, NULL, &(PlayerInput){0}, 1.0f / 60);
                highway_events(highway, level, &player);
                if (player.dead_time > 0 || player.health != PLAYER_MAX_HEALTH)
                    fprintf(stderr, "Unsafe Highway respawn %u cycle %d frame %d: %.3f %.3f\n",
                            spawn, cycle, frame, player.y, player.z);
                assert(!player.dead_time && player.health == PLAYER_MAX_HEALTH);
                if (frame == 239) assert(player.grounded);
            }
        }
        player_free(&player);
    }
    highway_reset(highway, level);
}

static void area_checkpoints(Level *level, Highway *highway) {
    const int stage = STAGE_HIGHWAY;
    const int rates[] = {30, 60, 120};
    const int checkpoints[] = {HIGHWAY_CHECKPOINT_TUNNEL, HIGHWAY_CHECKPOINT_SUNSET};
    TutorialIntro intro = {.finished=1};
    TutorialMonitor monitor = {0};
    TutorialBattle battle = {0};
    TutorialBattle2 battle2 = {0};
    TutorialHelp help = {0};
    TutorialGm11 gm11 = {0};
    TutorialTrain train = {0};
    TutorialCalls calls = {0};
    TutorialBoss boss = {0};
    static Enemies enemies;
    Crates crates = {0};
    Player player;
    float elapsed = 10;
    SaveWorld world = {.player=&player, .level=level, .enemies=&enemies, .crates=&crates,
        .intro=&intro, .monitor=&monitor, .battle=&battle, .battle2=&battle2, .help=&help,
        .gm11=&gm11, .train=&train, .play_time=&elapsed, .calls=&calls, .boss=&boss,
        .stage=&stage, .highway=highway};
    for (int rate = 0; rate < 3; rate++) {
        const float dt = 1.0f / rates[rate];
        for (int area = 0; area < 2; area++) {
            highway_reset(highway, level);
            player_init(&player, level, NULL, 0);
            player.y = highway_area_triggers[area];
            player.z = area ? 128 : 576;
            highway->transition_done = area ? 1 : 0;
            AutoSave autosave;
            save_autosave_reset(&autosave, &player);
            SaveGame saved;
            int reached = 0, warped = 0;
            for (int frame = 0; frame < rates[rate] * 8 && !reached; frame++) {
                const float camera[3] = {-2350, player.y, 640};
                highway_update(highway, level, &player, camera, dt);
                highway_player_update(highway, &player, level, NULL, &(PlayerInput){0}, dt);
                warped |= player_has_event(&player, PEV_WARP);
                highway_events(highway, level, &player);
                reached = player_has_event(&player, PEV_CHECKPOINT);
                if (reached) {
                    assert(warped && !highway->transition && player.grounded && !player.demo);
                    assert(player.checkpoint_volume == checkpoints[area]);
                    assert(fabsf(player.y - highway_area_destinations[area]) < 100);
                    assert(save_autosave_due(&autosave, &world, &saved));
                } else {
                    assert(player.checkpoint_volume == -1);
                    assert(!save_autosave_due(&autosave, &world, &saved));
                }
                assert(!player.dead_time);
            }
            assert(reached && save_game_fits(&world, &saved));
            const float checkpoint_y = player.checkpoint[0], checkpoint_z = player.checkpoint[1];
            highway_reset(highway, level);
            assert(save_game_apply(&world, &saved) == 0);
            assert(player.checkpoint_volume == checkpoints[area]);
            assert(highway->transition_done == (area ? 3u : 1u));
            for (int retry = 0; retry < 3; retry++) {
                player.event_count = 0;
                player.y += 200;
                if (retry == 1) {
                    /* The pause menu preserves both the coordinates and the scripted checkpoint ID. */
                    const int checkpoint_volume = player.checkpoint_volume;
                    player_respawn(&player, level, player.spawn);
                    player.y = player.checkpoint[0] = checkpoint_y;
                    player.z = player.checkpoint[1] = checkpoint_z;
                    player.checkpoint_volume = checkpoint_volume;
                    highway_player_update(highway, &player, level, NULL, &(PlayerInput){0}, dt);
                } else {
                    player.unlimited_life = retry == 2;
                    player_kill(&player, level->plane_x);
                    highway_player_update(highway, &player, level, NULL, &(PlayerInput){0}, 5);
                }
                assert(player_has_event(&player, PEV_RESPAWN));
                highway_events(highway, level, &player);
                assert(highway->transition_done == (area ? 3u : 1u));
                assert(!highway->checkpoint_pending);
                for (int frame = 0; frame < rates[rate] * 2; frame++) {
                    const float camera[3] = {-2350, player.y, 640};
                    highway_update(highway, level, &player, camera, dt);
                    highway_player_update(highway, &player, level, NULL, &(PlayerInput){0}, dt);
                    highway_events(highway, level, &player);
                    assert(!highway->transition && !player.dead_time);
                    assert(!player_has_event(&player, PEV_CHECKPOINT));
                    assert(player.checkpoint_volume == checkpoints[area]);
                }
                assert(player.grounded && fabsf(player.y - checkpoint_y) < 100);
            }
            player_free(&player);
        }
    }
    highway_reset(highway, level);
}

static void tunnel_battle_camera(const CameraZone *zones, unsigned count) {
    const int rates[] = {30, 60, 120};
    const float edges[] = {47762.6953125f + 34, 49701.1953125f - 34};
    for (int rate = 0; rate < 3; rate++) {
        const float dt = 1.0f / rates[rate];
        for (int edge = 0; edge < 2; edge++) {
            Highway highway = {.transition_done=1, .battle={.state=1}};
            Camera camera = {.zones=zones, .zone_count=count, .limit_events=highway_camera_events(&highway)};
            highway_battle_camera(&highway, &camera);
            camera_snap(&camera, 0, 48736, 128, 1);
            const int arena_zone = camera.zone;
            const float center = camera.pos[1], distance = camera.pos[0], height = camera.pos[2];
            assert(arena_zone && zones[arena_zone - 1].force_zoom == 2);
            for (int wave = 0; wave < 4; wave++) {
                highway.battle.wave = wave;
                highway_battle_camera(&highway, &camera);
                for (int frame = 0; frame < rates[rate] * 2; frame++) {
                    camera_follow_look(&camera, 0, edges[edge], wave & 1 ? 700 : 128,
                                       edge ? 1 : -1, edge ? 1 : -1, 1, dt);
                    assert(camera.zone == arena_zone);
                    assert(fabsf(camera.pos[1] - center) < .02f);
                    assert(fabsf(camera.pos[0] - distance) < .02f);
                    assert(fabsf(camera.pos[2] - height) < .02f);
                }
            }
            highway.battle.state = 2;
            highway_battle_camera(&highway, &camera);
            for (int frame = 0; frame < rates[rate] * 5; frame++)
                camera_follow(&camera, 0, edges[edge], 128, edge ? 1 : -1, dt);
            assert(camera.zone != arena_zone);
            assert(fabsf(camera.pos[0] + 2350) < .2f);
            assert(edge ? camera.pos[1] > center + 200 : camera.pos[1] < center - 200);
            highway.battle.state = 0;
            highway_battle_camera(&highway, &camera);
            camera_snap(&camera, 0, 48736, 128, 1);
            assert(camera.zone == arena_zone);
        }
    }
}

static void transition_camera(const char *directory) {
    char path[512];
    unsigned count = 0;
    snprintf(path, sizeof(path), "%s/camera.bin", directory);
    CameraZone *zones = stage_camera_load(path, &count);
    assert(zones && count);
    tunnel_battle_camera(zones, count);
    const float destinations[2] = {33048, 51128.171875f};
    const int rates[3] = {30, 60, 120};
    for (int rate = 0; rate < 3; rate++) {
    for (int index = 0; index < 2; index++) {
        Camera camera = {.pos={-2100, highway_area_triggers[index], 640}, .zones=zones, .zone_count=count};
        Highway highway = {.transition_done=(1u << (index + 1)) - 1, .transition=index+1};
        assert(!(highway_camera_events(&highway) & (index ? CAMERA_ZONE_HIGHWAY_SUNSET : CAMERA_ZONE_HIGHWAY_TUNNEL)));
        highway.transition_time = 1;
        camera.limit_events = highway_camera_events(&highway);
        camera_snap(&camera, 0, destinations[index], 802.009399f, 1);
        for (int frame = 0; frame < rates[rate] * 3; frame++)
            camera_follow(&camera, 0, destinations[index], 576, 1, 1.0f / rates[rate]);
        assert(camera.pos[1] > destinations[index]);
        assert(camera.pos[1] - destinations[index] < -camera.pos[0] / VIEW_SX - 34);
        assert(zones[camera.zone - 1].flags & (index ? CAMERA_ZONE_HIGHWAY_SUNSET : CAMERA_ZONE_HIGHWAY_TUNNEL));
    }
    }
    unsigned moving_count = 0;
    const CameraZone *moving_zone = NULL;
    for (unsigned index = 0; index < count; index++) {
        if (!(zones[index].flags & CAMERA_ZONE_HIGHWAY_SCROLL)) continue;
        moving_zone = &zones[index];
        moving_count++;
    }
    assert(moving_count == 1 && moving_zone);
    assert(moving_zone->priority == 3 && moving_zone->force_zoom == 1);
    assert((moving_zone->flags & (15 | CAMERA_ZONE_CENTER_Y)) == (15 | CAMERA_ZONE_CENTER_Y));
    assert(moving_zone->view[3] == -228 && moving_zone->limit[1] == -110 && moving_zone->limit[3] == 1170);
    assert(moving_zone->box[0] == 52784 && moving_zone->box[2] == 55856);
    assert(moving_zone->zoom_speed == 1.5f && moving_zone->speed == 4);
    for (int rate = 0; rate < 3; rate++) {
        const float dt = 1.0f / rates[rate];
        Highway highway = {.transition_done=3, .scroll={.active=1, .duration=90, .distance=22267.953125f}};
        Camera camera = {.pos={-2350,53700,540}, .zones=zones, .zone_count=count};
        float old_distance = camera.pos[0] - moving_zone->view[3];
        for (int frame = 0; frame < rates[rate] * 90; frame++) {
            highway.scroll.time = (float)(frame + 1) / rates[rate];
            camera.limit_events = highway_camera_events(&highway);
            camera.zone_offset_y = highway_scroll_offset(&highway.scroll);
            const float center_y = (moving_zone->limit[0] + moving_zone->limit[2]) * .5f + camera.zone_offset_y;
            const float previous_y = camera.pos[1];
            const float step_y = fmaxf(-55, fminf(55, (center_y - previous_y) * moving_zone->speed * dt));
            const float previous_x = camera.pos[0];
            const float angle = 47.0f * .017453f / 1.725f / 2;
            const float goal_x = (old_distance + moving_zone->view[3]) * 1280 / fabsf(2 * tanf(angle) * old_distance);
            const float step_x = (goal_x - previous_x) * moving_zone->zoom_speed * dt;
            camera_follow_look(&camera, 0, center_y - 900, 576, 1, 1, 1, dt);
            assert(&zones[camera.zone - 1] == moving_zone);
            assert(fabsf(camera.pos[0] - previous_x - step_x) < .01f);
            old_distance = previous_x - moving_zone->view[3];
            assert(fabsf(camera.pos[1] - previous_y - step_y) < .02f);
            assert(fabsf(camera.pos[1] - (center_y - 900)) < -camera.pos[0] / VIEW_SX - 34);
            if (frame >= rates[rate] * 10) {
                const float original_x = moving_zone->view[3] - 1280 / (2 * tanf(angle));
                assert(fabsf(camera.pos[0] - original_x) < .02f);
                assert(fabsf(camera.pos[2] - 530) < .02f);
            }
        }
        highway.scroll.active = 0;
        camera.limit_events = highway_camera_events(&highway);
        const float end_y = 54324 + highway_scroll_offset(&highway.scroll) - 900;
        for (int frame = 0; frame < rates[rate] * 10; frame++)
            camera_follow(&camera, 0, end_y, 576, 1, dt);
        assert(!(zones[camera.zone - 1].flags & CAMERA_ZONE_HIGHWAY_SCROLL));
        assert(fabsf(camera.pos[0] + 2350) < .02f);
        assert(fabsf(camera.pos[2] - 540) < .02f);
    }
    free(zones);
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--brandish-bomb")) {
        brandish_bomb();
        return 0;
    }
    assert(argc == 9);
    transition_camera(argv[1]);
    forced_scroll();
    scroll_walls();
    dialogue_hold();
    area_enemies();
    char path[512], error[256];
    Level level;
    Highway highway;
    snprintf(path, sizeof(path), "%s/level.bin", argv[1]);
    assert(level_load(&level, path, error, sizeof(error)) == 0);
    support_equivalence(&level);
    patch_robot(argv[1], &level);
    snprintf(path, sizeof(path), "%s/motion.bin", argv[1]);
    assert(highway_load(&highway, &level, path) == 0 && highway.count > 40);
    assert(highway.car_count == HIGHWAY_CAR_LOOPS);
    area_checkpoints(&level, &highway);
    motion_validation(&level, path);
    traffic_loop(&level, &highway);
    demo_playback(&level, &highway, argv[1]);
    ride_playback(&level, &highway, argv[1]);
    cut_playback(&level, &highway, argv[1]);
    helper_playback(&level, &highway, argv[1]);
    assert(highway.scroll.duration == 90 && highway.scroll.distance == 22267.953125f);
    assert(fabsf(highway.scroll.trigger[0] - 53207.125f) < .01f);
    assert(highway.scroll.bounds[0] == 52980 && highway.scroll.bounds[2] == 55668);
    assert(highway.scroll.helper_time == 3.5f && fabsf(highway.scroll.cut_time - 39.6f) < .001f);
    assert(level.spawn_count == 8 && fabsf(level.spawns[0][1] - 2034.789f) < .01f);
    respawn_audit(&level, &highway, 0);
    respawn_audit(&level, &highway, 1);
    unsigned roads = 0, platforms = 0, linked = 0, cut_props = 0, skies = 0;
    for (unsigned index = 0; index < highway.count; index++) {
        const HighwayMotion *motion = &highway.motion[index];
        const LevelMover *mover = &level.movers[index];
        assert(mover->batch_count > 0);
        for (unsigned batch = 0; batch < mover->batch_count; batch++)
            assert(level.batch_mover[mover->batches[batch]] == (int)index);
        if (motion->boss_cut) { cut_props++; assert(!motion->enabled); continue; }
        if (!strcmp(mover->name, "map13_stage01:12") || !strcmp(mover->name, "map13_stage03:13")) {
            skies++;
            assert(!motion->floating && !motion->enabled && motion->link < 0);
            assert(motion->values[0] == 0 && motion->values[1] == 0 && motion->values[2] == 0);
            continue;
        }
        if (!motion->floating) {
            roads++;
            linked += motion->link >= 0;
            if (strstr(mover->name, "map13_stage")) {
                assert(motion->limit == 1 && motion->enabled == (motion->link >= 0));
                assert(motion->values[1] == -5400);
                assert(motion->values[3] >= motion->values[4] && motion->values[4] > 0);
            } else assert(!motion->enabled);
            continue;
        }
        platforms++;
        assert(mover->segment_count > 0);
        highway_reset(&highway, &level);
        Player player;
        player_init(&player, &level, NULL, 0);
        player.z = COLLIDE_NO_GROUND;
        float width_max = 0;
        for (unsigned segment = 0; segment < mover->segment_count; segment++) {
            const float *edge = mover->segments[segment];
            const float width = edge[2] - edge[0];
            if (fabsf(width) < 80 || fabsf(edge[3] - edge[1]) > .01f || edge[1] < player.z ||
                (edge[1] == player.z && fabsf(width) <= width_max)) continue;
            player.y = (edge[0] + edge[2]) * .5f;
            player.z = edge[1];
            width_max = fabsf(width);
        }
        assert(COLLIDE_HIT_GROUND(player.z));
        player.grounded = 1;
        player.vy = player.vz = 0;
        for (int frame = 0; frame < 30; frame++)
            player_update(&player, &level, NULL, &(PlayerInput){0}, 1.0f / 60);
        const float top = player.z;
        assert(highway_support_mover(&player, &level) == (int)index);
        const float camera[3] = {-2100, player.y, player.z + 200};
        const float carried_top = collide_down(&player.grid, &level, player.y, top + 36, top - 50);
        assert(COLLIDE_HIT_GROUND(carried_top));
        BossBs05 deck_boss = {.state=BS05_WAIT, .y=player.y, .z=carried_top,
                     .arena={0,carried_top,1e6f,carried_top+2048}};
        Enemies actors = {.count=2};
        actors.e[0] = (Enemy){.type=ENEMY_ZK28, .alive=1, .grounded=1, .carry=-1,
                     .y=player.y, .z=carried_top+72, .spawn_z=carried_top+72};
        actors.e[1] = actors.e[0];
        actors.e[1].grounded = 0;
        Crates carried;
        const float positions[2][3] = {{0,player.y,carried_top+20},{0,player.y,carried_top+60}};
        crates_setup(&carried, 20, -20, 20, 0, 24, 8, positions, 2);
        carried.c[0].grounded = carried.c[1].grounded = 1;
        for (int frame = 0; frame < 180; frame++) {
            highway_update_actors(&highway, &level, &player, &actors, &carried, camera, 1.0f / 60);
            const float displacement = level.mover_state[index].offset[2];
            const float sideways = level.mover_state[index].offset[1];
            assert(fabsf(actors.e[0].y - camera[1] - sideways) < .05f);
            assert(fabsf(carried.c[0].y - camera[1] - sideways) < .05f);
            assert(fabsf(carried.c[1].y - camera[1] - sideways) < .05f);
            assert(fabsf(actors.e[0].z - carried_top - 72 - displacement) < .05f);
            assert(actors.e[0].spawn_z == carried_top + 72 && actors.e[1].z == carried_top + 72);
            assert(fabsf(carried.c[0].z - carried_top - 20 - displacement) < .05f);
            assert(fabsf(carried.c[1].z - carried_top - 60 - displacement) < .05f);
            assert(carried.c[0].spawn[2] == carried_top + 20);
            assert(player.grid.box_count == 2);
            assert(fabsf(player.grid.boxes[0][1] - carried_top - displacement) < .05f);
            player.grid.box_count = 0;
            deck_boss.y = actors.e[0].y;
            bs07_ground(&deck_boss, &player.grid, &level);
            assert(fabsf(deck_boss.z - carried_top - displacement) < .05f);
            assert(fabsf(player.y - camera[1] - sideways) < .05f);
            assert(fabsf(player.z - top - level.mover_state[index].offset[2]) < .05f);
            player_update(&player, &level, NULL, &(PlayerInput){0}, 1.0f / 60);
            assert(player.grounded && !player.dead_time);
            if (fabsf(player.z - top - level.mover_state[index].offset[2]) >= .05f)
                fprintf(stderr, "%s frame %d top %.3f player %.3f offset %.3f support %d y %.3f -> %.3f vz %.3f\n",
                    mover->name, frame, top, player.z, level.mover_state[index].offset[2], highway.support,
                    camera[1], player.y, player.vz);
            assert(fabsf(player.z - top - level.mover_state[index].offset[2]) < .05f);
        }
        assert(level.mover_state[index].offset[2] < -35);
        const float ghost = collide_down(&player.grid, &level, player.y, top + 1, top - 1);
        assert(!COLLIDE_HIT_GROUND(ghost));
        const float point[3] = {0, player.y, top};
        float moved[3];
        level_mover_point(&level, (int)index, point, moved);
        assert(fabsf(moved[2] - player.z) < .05f);
        player.checkpoint[0] = player.y;
        player.checkpoint[1] = player.z;
        player_add_event(&player, PEV_CHECKPOINT, player.y, player.z, 0);
        highway_events(&highway, &level, &player);
        assert(fabsf(player.checkpoint[0] - camera[1]) < .05f);
        assert(fabsf(player.checkpoint[1] - top) < .05f);
        player.event_count = 0;
        restore_deck(&level, &highway, &player, &actors, &carried);
        player_add_event(&player, PEV_WARP, player.y, player.z, 0);
        const float offset = level.mover_state[index].offset[2];
        highway_events(&highway, &level, &player);
        assert(level.mover_state[index].offset[2] == offset);
        player.y = camera[1];
        player.z = top - 200;
        player_add_event(&player, PEV_RESPAWN, player.y, player.z, 0);
        highway_events(&highway, &level, &player);
        assert(level.mover_state[index].offset[2] == 0 && fabsf(player.z - top) < .05f);
        player_free(&player);
    }
    assert(roads == 71 && platforms == 25 && linked == 38 && cut_props == 11 && skies == 2);
    shake_playback(&level, &highway);
    highway_reset(&highway, &level);
    Player player;
    player_init(&player, &level, NULL, 0);
    const float camera[3] = {-2100, 2035, 328};
    for (int frame = 0; frame < 3600; frame++) {
        highway_update(&highway, &level, &player, camera, 1.0f / 60);
        player_update(&player, &level, NULL, &(PlayerInput){0}, 1.0f / 60);
        assert(player.grounded && player.health == PLAYER_MAX_HEALTH && fabsf(player.z - 128) < .05f);
        for (unsigned index = 0; index < highway.count; index++) {
            const HighwayMotion *motion = &highway.motion[index];
            if (motion->floating) continue;
            if (motion->scripted) continue;
            if (motion->traffic) {
                if (!motion->enabled)
                    assert(level.mover_state[index].destroyed && level.mover_state[index].hidden);
                continue;
            }
            if (!motion->active) {
                assert(level.mover_state[index].destroyed && level.mover_state[index].hidden);
                continue;
            }
            if (!motion->enabled) {
                assert(level.mover_state[index].offset[1] == 0 && !level.mover_state[index].hidden);
                continue;
            }
            const LevelMover *mover = &level.movers[index];
            const float location = mover->location[1] + level.mover_state[index].offset[1];
            if (motion->link >= 0)
                assert(!level.mover_state[index].destroyed && location >= camera[1] - motion->values[3] - .1f);
            else if (location < camera[1] - motion->values[3])
                assert(level.mover_state[index].destroyed && level.mover_state[index].hidden);
        }
    }
    player_free(&player);
    for (int area = 0; area < 3; area++) {
        player_init(&player, &level, NULL, 0);
        highway_reset(&highway, &level);
        player.y = area == 0 ? 2035 : area == 1 ? 40560 : 65506;
        highway.transition_done = area == 0 ? 0 : area == 1 ? 1 : 3;
        const float area_camera[3] = {-2100, player.y, 328};
        for (int frame = 0; frame < 600; frame++) highway_update(&highway, &level, &player, area_camera, 1.0f / 60);
        for (unsigned index = 0; index < highway.count; index++) {
            const HighwayMotion *motion = &highway.motion[index];
            const LevelMoverState *state = &level.mover_state[index];
            const int active = player.y >= motion->area[0] && player.y < motion->area[1];
            assert(motion->active == active);
            if (!active) assert(state->hidden && state->destroyed && state->offset[1] == 0);
            else if (motion->enabled && !motion->floating) {
                assert(!state->hidden && !state->destroyed && state->offset[1] != 0);
                assert(level.movers[index].location[1] + state->offset[1] >=
                       area_camera[1] - motion->values[3] - .1f);
            }
        }
        player_free(&player);
    }
    encounters(&level, &highway, argv[1], argv + 2);
    level_free(&level);
    puts("Highway: three scenery areas, 25 floating platforms, carry/collision/reset and 60-second opening passed");
    return 0;
}