#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "enemy.h"
#include "viewer.h"
#include "highway.h"
#include "form_tray.h"
#include "turbines.h"

static const float flat[][4] = {{-2000, 0, 2000, 0}};
static void fixture(Player *p, Level *lv, const float (*segments)[4], unsigned n, float y, float z) {
    *lv = (Level){0};
    lv->segments = segments;
    lv->segment_count = n;
    lv->spawn_count = 1;
    lv->spawns[0][1] = y;
    lv->spawns[0][2] = z + 64;
    player_init(p, lv, NULL, 0);
    p->respawn_pending = 0;
}
static int event(const Player *p, int type) {
    for (int i = 0; i < p->event_count; i++) if (p->events[i].type == type) return 1;
    return 0;
}

static void highway_platforms(void) {
    {
        Player player;
        Level level;
        fixture(&player, &level, flat, 1, 0, 0);
        const float deck[][4] = {{-100, 100, 100, 100}};
        float live[1][4];
        LevelMover mover = {.segments = deck, .segment_count = 1};
        LevelMoverState state = {0};
        level.movers = &mover;
        level.mover_state = &state;
        level.mover_count = 1;
        level.mover_segments = live;
        level_movers_update(&level);
        player.z = 100;
        player.checkpoint[1] = 100;
        player.grounded = 1;
        const int support = highway_support_mover(&player, &level);
        assert(support == 0);
        const float previous[3] = {0};
        state.offset[1] = 10;
        state.offset[2] = -2;
        level_movers_update(&level);
        highway_carry(&player, &level, support, previous);
        assert(fabsf(player.y - 10) < .001f && fabsf(player.z - 98) < .001f);
        player_update(&player, &level, NULL, &(PlayerInput){0}, 1.0f / 60);
        assert(player.grounded && highway_support_mover(&player, &level) == 0);
        player_update(&player, &level, NULL, &(PlayerInput){.jump_pressed = 1, .jump_held = 1}, 1.0f / 60);
        assert(!player.grounded && highway_support_mover(&player, &level) == -1);
        const float airborne_y = player.y;
        state.offset[1] += 10;
        highway_carry(&player, &level, support, previous);
        assert(player.y == airborne_y);
        player.grounded = 1;
        state.destroyed = 1;
        assert(highway_support_mover(&player, &level) == -1);
        state = (LevelMoverState){0};
        player.y = 0;
        player.z = 100;
        player.vy = player.vz = 0;
        Highway highway = {.count = 1, .support = -1, .landing_speed = 1000};
        highway.motion[0] = (HighwayMotion){.floating = 1, .enabled = 1, .link = -1, .area = {-1e9f, 1e9f},
                                           .values = {0, 0, 0, 0, 0, 40, 5, 12, 5000, 25, 600, 1900}};
        const float camera[3] = {0};
        const float impulse = 5 + 400.0f / 1300 * 25 - (1.0f / 60) / 5000;
        highway_update(&highway, &level, &player, camera, 1.0f / 60);
        assert(fabsf(state.offset[2] + 40 * impulse / 60) < .0001f);
        assert(fabsf(player.z - 100 - state.offset[2]) < .001f);
        for (int frame = 0; frame < 120; frame++) {
            player_update(&player, &level, NULL, &(PlayerInput){0}, 1.0f / 60);
            highway_update(&highway, &level, &player, camera, 1.0f / 60);
            assert(player.grounded && player.z >= 59.99f && player.z <= 100);
        }
        highway.motion[0].strength = 0;
        highway_update(&highway, &level, &player, camera, 1.0f / 60);
        assert(state.offset[2] > -40 && state.offset[2] < -30);
        player_add_event(&player, PEV_RESPAWN, player.y, player.z, 0);
        highway_events(&highway, &level, &player);
        assert(state.offset[2] == 0 && highway.support == -1 && fabsf(player.z - 100) < .001f);
        uint8_t bytes[108] = {'M', 'N', '9', 'H', 1, 0, 0, 0, 1, 0, 0, 0};
        memcpy(mover.name, "flatbed", 8);
        memcpy(bytes + 12, mover.name, 32);
        const int32_t flags[4] = {1, 1, 1, -1};
        memcpy(bytes + 44, flags, sizeof(flags));
        memcpy(bytes + 60, highway.motion[0].values, 48);
        assert(highway_parse(&highway, &level, bytes, sizeof(bytes)) == 0 && highway.count == 1);
        assert(highway_parse(&highway, &level, bytes, sizeof(bytes) - 1) == -1 && !highway.count);
        bytes[44] = 2;
        assert(highway_parse(&highway, &level, bytes, sizeof(bytes)) == -1 && !highway.count);
        player_free(&player);
    }
    {
        LevelMover movers[2] = {0};
        LevelMoverState states[2] = {{0}};
        Level level = {.mover_count = 2, .movers = movers, .mover_state = states};
        Player player = {.ladder = -1};
        Highway highway = {.count = 2, .support = -1};
        for (int index = 0; index < 2; index++) {
            movers[index].location[1] = index * 100;
            highway.motion[index] = (HighwayMotion){.enabled = 1, .limit = 1, .link = 1 - index,
                                                   .area = {-1e9f, 1e9f},
                                                   .values = {0, -60, 0, 150, 100}};
        }
        const float camera[3] = {0};
        for (int frame = 0; frame < 600; frame++) {
            highway_update(&highway, &level, &player, camera, 1.0f / 60);
            const float first = movers[0].location[1] + states[0].offset[1];
            const float last = movers[1].location[1] + states[1].offset[1];
            assert(fabsf(fabsf(first - last) - 100) < .001f);
            assert(first >= -150 && last >= -150 && first <= 100 && last <= 100);
        }
        highway_reset(&highway, &level);
        assert(states[0].offset[1] == 0 && states[1].offset[1] == 0);
    }
}

static void conveyors(void) {
    for (int direction = -1; direction <= 1; direction += 2) {
        Player player;
        Level level;
        fixture(&player, &level, flat, 1, 0, 0);
        LevelMoveFloor floor = {{-1000, -60, 1000, 8}, direction * 150.0f};
        level.move_floors = &floor;
        level.move_floor_count = 1;
        for (int frame = 0; frame < 60; frame++)
            player_update(&player, &level, NULL, &(PlayerInput){0}, 1.0f / 60);
        assert(fabsf(player.y - direction * 150.0f) < 0.1f && player.vy == 0);
        player.y = 0;
        for (int frame = 0; frame < 60; frame++)
            player_update(&player, &level, NULL, &(PlayerInput){.move = 1}, 1.0f / 60);
        /* walking ramps up at AccelRate 2048 (measured on the original) */
        assert(fabsf(player.y - (500 - 500 * 500 / (2 * 2048.0f) + direction * 150)) < 6.0f);
        player.y = 0;
        player.vy = 0;
        player_update(&player, &level, NULL, &(PlayerInput){.jump_pressed = 1, .jump_held = 1}, 1.0f / 60);
        const float airborne_y = player.y;
        for (int frame = 0; frame < 15; frame++)
            player_update(&player, &level, NULL, &(PlayerInput){.jump_held = 1}, 1.0f / 60);
        assert(fabsf(player.y - airborne_y) < 0.01f);
        player_free(&player);
    }
}
static void drop(void) {
    const float seg[][4] = {{-1000,100,1000,100}, {-1000,80,1000,80}, {-1000,-200,1000,-200}};
    Player p; Level lv;
    fixture(&p, &lv, seg, 3, 0, 100);
    const float platforms[][4]={{-1000,80,1000,100}};
    lv.platforms=platforms; lv.platform_count=1;
    for (int f = 0; f < 90; f++) {
        PlayerInput in = {.climb = -1, .jump_pressed = f == 0};
        player_update(&p, &lv, NULL, &in, 1.0f/60);
    }
    assert(p.grounded && fabsf(p.z + 200) < 0.01f);
    player_free(&p);
}
static void solid_drop_denied(void) {
    const float seg[][4]={{-1000,100,1000,100},{-1000,80,1000,80},{-1000,-200,1000,-200}};
    for(int mode=0;mode<3;mode++) {
        Level lv;Player p;fixture(&p,&lv,seg,3,0,100);
        const float platforms[][4]={{200,80,400,100},{-1000,-220,1000,-200}};
        if(mode){lv.platforms=&platforms[mode-1];lv.platform_count=1;}
        for(int f=0;f<120;f++) {
            PlayerInput in={.climb=-1,.jump_pressed=f%30==0};
            player_update(&p,&lv,NULL,&in,1.0f/60);
            assert(p.drop_time==0 && p.z>=100-0.01f);
        }
        player_free(&p);
    }
}
static void platform_edges_and_jump(void) {
    /* the lower floor 250 below the board: within the original's 272 jump */
    const float segments[][4] = {{-100, 100, 100, 100}, {-100, 80, 100, 80}, {-1000,-150,1000,-150}};
    const float platforms[][4] = {{-100,80,100,100}};
    for (int side = -1; side <= 1; side += 2) {
        Player player; Level level;
        fixture(&player, &level, segments, 3, side * 95, 100);
        level.platforms = platforms; level.platform_count = 1;
        for (int frame = 0; frame < 90; frame++) {
            const PlayerInput input = {.climb=-0.7f, .move=side*0.3f, .jump_pressed=frame==0};
            player_update(&player, &level, NULL, &input, 1.0f/60);
        }
        assert(player.grounded && fabsf(player.z + 150) < 0.01f);
        player.y = 0;
        float peak = player.z;
        for (int frame = 0; frame < 120; frame++) {
            const PlayerInput input = {.jump_pressed=frame==0, .jump_held=1};
            player_update(&player, &level, NULL, &input, 1.0f/60);
            peak = fmaxf(peak, player.z);
        }
        assert(peak > 100 && player.grounded && fabsf(player.z - 100) < 0.01f);
        player_free(&player);
    }
}
static void reset(void) {
    const float seg[][4] = {{-1000,0,1000,0}, {-1000,129,1000,129}};
    Player p; Level lv; PlayerInput in = {0};
    fixture(&p, &lv, seg, 2, 0, 0);
    p.jump_buffer = p.dash_buffer = 0.2f;
    player_hurt(&p, 20, 100);
    assert(event(&p, PEV_DEATH) && p.hidden && p.dead_time == PLAYER_DEATH_TIME);
    assert(player_death_fade(&p) == 0.0f);
    for (int f = 0; f < 165; f++) player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.health == 0 && p.hidden && !event(&p, PEV_RESPAWN));
    assert(fabsf(player_death_fade(&p) - 0.5f) < 0.001f);
    for (int f = 0; f < 27; f++) player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(player_death_fade(&p) == 1.0f && p.hidden);
    for (int f = 0; f < 60; f++) player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(player_death_fade(&p) == 0.0f && !p.hidden);
    assert(p.health == 20 && p.grounded && fabsf(p.z) < 0.01f);
    assert(!p.dashing && !p.jump_buffer && !p.dash_buffer);
    player_respawn(&p, &lv, 0);
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(event(&p, PEV_RESPAWN));
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(!event(&p, PEV_RESPAWN));
    player_free(&p);
}
/* Debug unstuck: through a wall and up without gravity, no harm, then normal physics again. */
static void noclip(void) {
    const float seg[][4] = {{-2000, 0, 2000, 0}, {200, 0, 200, 1000}, {-2000, 500, 2000, 500}};
    Player p;
    Level lv;
    fixture(&p, &lv, seg, 3, 0, 0);
    const LevelVolume kill = {.type = VOLUME_KILL, .box = {300, 0, 600, 1000}};
    lv.volumes = &kill;
    lv.volume_count = 1;
    player_start_noclip(&p);
    assert(!player_vulnerable(&p));
    for (int f = 0; f < 60; f++) {
        player_update(&p, &lv, NULL, &(PlayerInput){.move = 1, .climb = f < 30 ? 1 : 0}, 1.0f / 60);
        player_hurt(&p, PLAYER_MAX_HEALTH, p.y + 1);
        player_kill(&p, 0);
    }
    assert(p.y > 450 && fabsf(p.z - 250) < 1 && p.facing == 1 && p.health == PLAYER_MAX_HEALTH && p.dead_time <= 0);
    for (int f = 0; f < 70; f++) player_update(&p, &lv, NULL, &(PlayerInput){0}, 1.0f / 60);
    assert(p.noclip == 0.0f && p.dead_time > 0);  /* collision and the kill volume are back */
    player_free(&p);
    fixture(&p, &lv, seg, 3, 0, 0);
    player_start_noclip(&p);
    p.demo = 1;
    player_update(&p, &lv, NULL, &(PlayerInput){.climb = 1}, 1.0f / 60);
    assert(p.noclip == 0.0f && p.z < 1);
    player_free(&p);
}
static void death_hazards(void) {
    int respawn_frame = -1;
    for (int scenario = 0; scenario < 7; scenario++) {
        const int cheat = scenario >= 4;
        const int cause = cheat ? scenario - 3 : scenario;
        Player player;
        Level level;
        fixture(&player, &level, flat, 1, 0, 0);
        player.unlimited_life = player.no_knockback = cheat;
        const LevelVolume hazard = {.type = cause == 1 ? VOLUME_KILL : VOLUME_FALL_OUT,
                                    .box = {450, -100, 550, 200}};
        const PlayerInput input = {.move = 1, .jump_pressed = 1, .shoot_pressed = 1};
        player.y = 500;
        if (cause == 0) player_hurt(&player, PLAYER_MAX_HEALTH, 500);
        else {
            if (cause == 3) {
                player.z = -7000;
                player.grounded = 0;
            } else {
                level.volumes = &hazard;
                level.volume_count = 1;
            }
            const PlayerInput still = {0};
            player_update(&player, &level, NULL, &still, 1.0f / 60.0f);
        }
        assert(event(&player, PEV_DEATH) && player.hidden);
        assert(player.health == 0);
        assert(player.dead_time == PLAYER_DEATH_TIME && player_death_fade(&player) == 0.0f);
        player_hurt(&player, PLAYER_MAX_HEALTH, 500);
        assert(player.event_count == 1);
        int respawns = 0;
        for (int frame = 0; frame < 230; frame++) {
            if (frame == 100 && cause == 1) player.unlimited_life = !cheat;
            player_update(&player, &level, NULL, &input, 1.0f / 60.0f);
            assert(!event(&player, PEV_WARP) && !event(&player, PEV_DEATH));
            if (frame == 164) assert(fabsf(player_death_fade(&player) - 0.5f) < 0.001f);
            if (frame == 199) assert(player_death_fade(&player) == 1.0f);
            if (player.dead_time > 0.0f) {
                assert(player.health == 0 && player.y == 500 && player.hidden && !player.dashing);
                assert(!event(&player, PEV_SHOT_FIRED));
            }
            if (event(&player, PEV_RESPAWN)) {
                respawns++;
                if (scenario == 0) respawn_frame = frame;
                assert(frame == respawn_frame);
                assert(fabsf(player.y) < 0.01f && fabsf(player.z) < 0.01f);
                assert(player.health == PLAYER_MAX_HEALTH && player.grounded && !player.hidden);
            }
        }
        assert(respawns == 1);
        player_free(&player);
    }
}
static void ladder_ceiling(void) {
    const float segments[][4] = {{-1000,0,1000,0}, {-1000,300,1000,300}};
    const float ladders[][4] = {{-50,0,50,500}};
    Player player; Level level;
    fixture(&player, &level, segments, 2, 0, 0);
    level.ladders = ladders; level.ladder_count = 1;
    for (int frame = 0; frame < 120; frame++) {
        const PlayerInput input = {.climb=1};
        player_update(&player, &level, NULL, &input, 1.0f/60);
        assert(player.z + 128 < 300.01f);
    }
    assert(player.ladder == 0 && player.z > 170);
    const PlayerInput leave = {.climb=-1, .jump_pressed=1};
    player_update(&player, &level, NULL, &leave, 1.0f/60);
    assert(player.ladder < 0);
    player_free(&player);
}
/* A jump-through board (MN9P, bIgnoreCollisionJumpThrough) over a ladder: climbed through, then stood on. */
static void ladder_through_board(void) {
    const float segments[][4] = {{-1000,0,1000,0}, {-200,300,200,300}, {200,300,200,332}, {200,332,-200,332},
                                 {-200,332,-200,300}};
    const float ladders[][4] = {{-50,0,50,460}};
    const float boards[][4] = {{-200,300,200,332}};
    Player player; Level level;
    fixture(&player, &level, segments, 5, 0, 0);
    level.ladders = ladders; level.ladder_count = 1;
    level.platforms = boards; level.platform_count = 1;
    for (int frame = 0; frame < 240; frame++) {
        const PlayerInput input = {.climb=1};
        player_update(&player, &level, NULL, &input, 1.0f/60);
    }
    assert(player.ladder < 0 && player.grounded && fabsf(player.z - 332) < 0.01f);
    player_free(&player);
}
/* Power Plant ladders reach 130 above their board: GetPlatformZ / IsEnableLadderTopClimb stand Beck on it once his
   head passes it, instead of leaving him hanging over the board. */
static void ladder_overhang(void) {
    const float segments[][4] = {{-1000,0,1000,0}, {-200,600,200,600}, {200,600,200,632}, {200,632,-200,632},
                                 {-200,632,-200,600}};
    const float ladders[][4] = {{-50,0,50,762}};
    const float boards[][4] = {{-200,600,200,632}};
    Player player; Level level;
    fixture(&player, &level, segments, 5, 0, 0);
    level.ladders = ladders; level.ladder_count = 1;
    level.platforms = boards; level.platform_count = 1;
    for (int frame = 0; frame < 240; frame++) {
        const PlayerInput input = {.climb=1};
        player_update(&player, &level, NULL, &input, 1.0f/60);
    }
    assert(player.ladder < 0 && player.grounded && fabsf(player.z - 632) < 0.01f);
    player_free(&player);
}
/* MN9Turbine wings: spun about X, radius from the mover's batch bounds; touching one kills. */
static void turbines(void) {
    Player player; Level level;
    fixture(&player, &level, flat, 1, 0, 0);
    LevelBatch batch = {0};
    LevelBounds bounds = {{-50, 500, -100}, {50, 1500, 900}};
    const uint32_t batches[1] = {0};
    LevelMover mover = {.name = "EGP_Turbine_0", .location = {0, 1000, 400}, .batch_count = 1, .batches = batches};
    LevelMoverState state = {0};
    level.batches = &batch; level.batch_count = 1; level.batch_bounds = &bounds;
    level.movers = &mover; level.mover_state = &state; level.mover_count = 1;
    Turbines t = {0};
    assert(!turbines_update(&t, &level, &player, 0.5f));
    assert(t.count == 1 && t.radius[0] == 500 && fabsf(state.roll - 0.5f * TURBINE_SPEED) < 1e-4f);
    player.y = 450;  /* box corner ~550 from the hub: outside the 425 touch radius */
    assert(!turbines_update(&t, &level, &player, 1.0f) && player.health == PLAYER_MAX_HEALTH);
    player.y = 800;
    assert(turbines_update(&t, &level, &player, 1.0f) && event(&player, PEV_DEATH));
    player_free(&player);
}
static void damage_cheats(void) {
    for (int mode = 0; mode < 4; mode++) {
        Player p; Level lv;
        fixture(&p, &lv, flat, 1, 0, 0);
        p.unlimited_life = mode & 1;
        p.no_knockback = (mode & 2) != 0;
        p.health = p.unlimited_life ? 1 : PLAYER_MAX_HEALTH;
        p.dashing = 1;
        p.vy = 400.0f;
        player_give_acxel(&p, ACXEL_ARMOR, 1.0f);
        player_hurt(&p, 4, p.y + 100.0f);
        const int health = p.unlimited_life ? 1 : PLAYER_MAX_HEALTH - 2;
        assert(p.health == health);
        if (p.no_knockback) {
            assert(p.grounded && p.dashing && !p.hurt_time && p.vy == 400.0f && p.vz == 0.0f);
        } else {
            assert(!p.grounded && !p.dashing && p.hurt_time > 0.0f && p.vy < 0.0f && p.vz > 0.0f);
        }
        if (p.unlimited_life && p.no_knockback) {
            assert(!event(&p, PEV_HURT) && !p.invincible);
        } else {
            assert(event(&p, PEV_HURT) && p.invincible > 0.0f);
            p.event_count = 0;
            player_hurt(&p, 2 * PLAYER_MAX_HEALTH, p.y - 100.0f);
            assert(p.health == health && p.event_count == 0);
        }
        if (p.unlimited_life) {
            player_update(&p, &lv, NULL, &(PlayerInput){0}, 1.0f / 60);
            assert(p.health == PLAYER_MAX_HEALTH);
        } else if (p.no_knockback) {
            p.invincible = 0.0f;
            player_hurt(&p, 2 * PLAYER_MAX_HEALTH, p.y + 100.0f);
            assert(p.health == 0 && p.dead_time == PLAYER_DEATH_TIME && event(&p, PEV_DEATH));
        }
        player_free(&p);
    }
}
static void ledges(void) {
    const float seg[][4] = {{0,-500,0,80}, {0,80,1000,80}};
    Player p; Level lv;
    fixture(&p, &lv, seg, 2, -40, 0);
    p.grounded = 0;
    PlayerInput in = {.move=1, .dash_pressed=1, .dash_held=1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_ROLL);
    for (int f = 0; f < 20; f++) {
        in = (PlayerInput){0};
        player_update(&p, &lv, NULL, &in, 1.0f/60);
    }
    assert(p.grounded && p.y > 0 && fabsf(p.z-80) < 0.01f);
    player_free(&p);
    const float high[][4] = {{0,-500,0,140}, {0,140,1000,140}};
    fixture(&p, &lv, high, 2, -40, 0);
    p.grounded = 0;
    in = (PlayerInput){.move=1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_HOLD);
    /* PlayerLedgeHanging.ActiveChangeState: only IsEnableFall (Jump + Down) lets go; stick alone keeps hanging. */
    in = (PlayerInput){.climb=-1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    in = (PlayerInput){.move=-1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_HOLD);
    in = (PlayerInput){.climb=-1, .jump_pressed=1, .jump_held=1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_NONE && p.ledge_ignore > 0 && p.vz <= 0.0f);
    player_free(&p);
    /* Jump + away: a real jump off the ledge, steering away from the wall. */
    fixture(&p, &lv, high, 2, -40, 0);
    p.grounded = 0;
    in = (PlayerInput){.move=1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_HOLD);
    const float hang_z = p.z, hang_y = p.y;
    in = (PlayerInput){.move=-1, .jump_pressed=1, .jump_held=1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_NONE && p.vz > 0.0f && p.z > hang_z);
    for (int f = 0; f < 10; f++) {
        in = (PlayerInput){.move=-1, .jump_held=1};
        player_update(&p, &lv, NULL, &in, 1.0f/60);
    }
    assert(p.z > hang_z + 50.0f && p.y < hang_y - 50.0f && p.facing == -1);
    player_free(&p);
}
static void slippery_ledges(void) {
    static const float segments[][4] = {{0, -500, 0, 140}, {0, 140, 400, 140}};
    static const float ice_box[][4] = {{0, -500, 400, 140}};
    static const uint8_t slippery[] = {1};
    for (int c = PLAYER_BECK; c <= PLAYER_RAY; c++) {
        for (int kind = 0; kind < 4; kind++) {
            Player p;
            Level lv;
            fixture(&p, &lv, segments, 2, -40, 0);
            player_set_character(&p, c);
            LevelVolume slip = {.type = kind == 2 ? VOLUME_SLIP_MELT : VOLUME_SLIP};
            slip.box[0] = kind == 3 ? -400 : 0;
            slip.box[1] = kind == 3 ? 0 : 139;
            slip.box[2] = kind == 3 ? -1 : 400;
            slip.box[3] = kind == 3 ? 1 : 141;
            lv.volumes = &slip;
            lv.volume_count = kind != 1;
            if (kind == 1) {
                p.grid.boxes = ice_box;
                p.grid.box_count = 1;
                p.grid.box_slippery = slippery;
            }
            p.grounded = 0;
            p.slip_melted = kind == 2;
            player_update(&p, &lv, NULL, &(PlayerInput){.move = 1}, 1.0f / 60);
            assert(p.hang == (kind < 2 ? HANG_NONE : HANG_HOLD));
            player_free(&p);
        }
    }
}

static Character dummy;
static int inside_box(const Player *p, float y0, float z0, float y1, float z1) {
    return p->y + 34 > y0 + 1 && p->y - 34 < y1 - 1 && p->z < z1 - 1 && p->z + 128 > z0 + 1;
}
/* Power Plant generator room traps: never end up inside solid outlines. */
static void wall_traps(void) {
    Player p; Level lv;
    /* A lower crate's top is also the overhanging upper crate's underside, not a climbable ledge. */
    for (int dynamic = 0; dynamic < 2; dynamic++)
    for (int rate = 30; rate <= 120; rate *= 2) {
        const float block[][4] = {{-2000, 0, 2000, 0}, {0, 196, 203, 196}, {203, 196, 203, 393},
                                  {203, 393, 0, 393}, {0, 393, 0, 196},
                                  {80, 0, 80, 196}, {80, 196, 284, 196}, {284, 196, 284, 0}};
        const float boxes[][4] = {{0, 196, 203, 393}, {80, 0, 284, 196}};
        fixture(&p, &lv, block, dynamic ? 1 : 8, -120, 0);
        if (dynamic) p.grid.boxes = boxes, p.grid.box_count = 2;
        for (int frame = 0; frame < 3 * rate; frame++) {
            player_update(&p, &lv, NULL,
                          &(PlayerInput){.move = 1, .climb = 1, .jump_pressed = frame == 0, .jump_held = 1}, 1.0f / rate);
            const int inside = p.y > 0 && p.y < 203 && p.z < 392 && p.z + 128 > 197;
            assert(p.hang != HANG_NONE || !inside);
        }
        player_free(&p);
    }
    /* An air dash with the feet 38 under a floating block's top (EGP13 y79300): blocked, not slid into. */
    const float box[][4] = {{-2000, 0, 2000, 0}, {300, 200, 700, 200}, {700, 200, 700, 238}, {700, 238, 300, 238},
                            {300, 238, 300, 200}};
    fixture(&p, &lv, box, 5, 0, 0);
    p.z = 200;
    p.grounded = 0;
    for (int f = 0; f < 60; f++) {
        player_update(&p, &lv, NULL, &(PlayerInput){.move = 1, .dash_pressed = f == 0, .dash_held = 1}, 1.0f/60);
        assert(p.hang != HANG_NONE || !inside_box(&p, 300, 200, 700, 238));  /* a ledge hang reaches over the lip */
    }
    player_free(&p);
    /* A face already inside the body (a board's end) stops Beck instead of pushing him back through a wall. */
    const float push[][4] = {{-2000, 0, 2000, 0}, {200, 0, 200, 1000}, {260, 50, 260, 80}};
    fixture(&p, &lv, push, 3, 240, 0);
    for (int f = 0; f < 30; f++) {
        player_update(&p, &lv, NULL, &(PlayerInput){.move = 1}, 1.0f/60);
        assert(p.y - 34 >= 200 - 0.01f);
    }
    player_free(&p);
    /* A ceiling touching the head: the jump stays below it. */
    const float low[][4] = {{-2000, 0, 2000, 0}, {-2000, 128.004f, 2000, 128.004f}};
    fixture(&p, &lv, low, 2, 0, 0);
    p.z = 0.003f;
    for (int f = 0; f < 30; f++) {
        player_update(&p, &lv, NULL, &(PlayerInput){.jump_pressed = f == 0, .jump_held = 1}, 1.0f/60);
        assert(p.z + 128 <= 128.01f);
    }
    player_free(&p);
    /* An air dash with the feet 37.5 under a bevelled step top (EGP y6656): landed on, not slid under. */
    const float bevel[][4] = {{-2000, -128, 296, -128}, {296, -128, 296, -4}, {296, -4, 300, 0}, {300, 0, 2000, 0}};
    fixture(&p, &lv, bevel, 4, 0, -128);
    p.z = -37.5f;
    p.grounded = 0;
    for (int f = 0; f < 60; f++) {
        player_update(&p, &lv, NULL, &(PlayerInput){.move = 1, .dash_pressed = f == 0, .dash_held = 1}, 1.0f/60);
        assert(p.y - 34 < 300 || p.z >= -0.01f);
    }
    assert(p.y > 400 && fabsf(p.z) < 0.01f);
    player_free(&p);
}
/* MN9HangableActor (Gm29 propeller hook): caught falling, hung HangHeadDistance under, Jump jumps off, and the
   hook just let go can't be caught again for ClearHangedTriggerTimer. */
static void hooks(void) {
    Player p; Level lv;
    fixture(&p, &lv, flat, 1, 0, 0);
    const LevelVolume hook = {.type = VOLUME_HANG, .box = {0, 600, 0, 600}};
    lv.volumes = &hook;
    lv.volume_count = 1;
    assert(level_has_hooks(&lv));
    p.z = 470;  /* the cylinders (Beck's 128 tall, the hook's 560..688) must touch too */
    p.grounded = 0;
    p.vz = -100;
    PlayerInput in = {0};
    p.hook_busy = 1;  /* a Zk25 still hangs from it */
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_NONE);
    p.hook_busy = 0;
    p.z = 470;
    p.vz = -100;
    p.grounded = 0;
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_HOOK && p.hook == 0 && event(&p, PEV_HOOK));
    float bob_min = 0;
    for (int f = 0; f < 40; f++) {
        player_update(&p, &lv, NULL, &in, 1.0f/60);
        bob_min = fminf(bob_min, p.z - (600 - 144));
    }
    assert(p.hang == HANG_HOOK && fabsf(p.z - (600 - 144)) < 0.01f && bob_min < -5.0f && bob_min >= -10.0f);
    float origin[3];
    player_hook_origin(&p, &lv, 0, origin);
    assert(origin[0] == 64.0f && origin[1] == 0.0f && fabsf(origin[2] - 608.0f) < 0.01f);
    in = (PlayerInput){.move = -1, .shoot_pressed = 1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_HOOK && p.facing == -1 && event(&p, PEV_SHOT_FIRED));
    in = (PlayerInput){.jump_pressed = 1, .jump_held = 1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_NONE && p.vz > 0.0f);
    in = (PlayerInput){.jump_held = 1};
    for (int f = 0; f < 11; f++) {
        player_update(&p, &lv, NULL, &in, 1.0f/60);
        assert(p.hang == HANG_NONE);
    }
    int caught = 0;
    for (int f = 0; f < 120 && !caught; f++) {
        player_update(&p, &lv, NULL, &(PlayerInput){0}, 1.0f/60);
        caught = p.hang == HANG_HOOK;
    }
    assert(caught);
    /* Down + Jump lets go (IsEnableFall). */
    in = (PlayerInput){.climb = -1, .jump_pressed = 1, .jump_held = 1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.hang == HANG_NONE && p.vz <= 0.0f);
    for (int f = 0; f < 120; f++) player_update(&p, &lv, NULL, &(PlayerInput){0}, 1.0f/60);
    assert(p.grounded && p.hang == HANG_NONE);
    player_free(&p);
}
/* PlayerLadderHanging.ActiveChangeState: Jump jumps off (IsEnableJump), Down + Jump lets go (IsEnableFall). */
static void ladder_jump(void) {
    static const float ladder[][4] = {{-50, 0, 50, 1000}};
    for (int down = 0; down <= 1; down++) {
        Player p; Level lv;
        fixture(&p, &lv, flat, 1, 0, 0);
        lv.ladders = ladder;
        lv.ladder_count = 1;
        PlayerInput in = {.climb = 1};
        for (int f = 0; f < 30; f++) player_update(&p, &lv, NULL, &in, 1.0f/60);
        assert(p.ladder == 0 && p.z > 150.0f);
        const float z = p.z;
        in = (PlayerInput){.climb = down ? -1.0f : 0.0f, .jump_pressed = 1, .jump_held = 1};
        player_update(&p, &lv, NULL, &in, 1.0f/60);
        assert(p.ladder < 0);
        in = (PlayerInput){.jump_held = 1};
        for (int f = 0; f < 10; f++) player_update(&p, &lv, NULL, &in, 1.0f/60);
        printf("ladder %s: z %.1f -> %.1f\n", down ? "down+jump" : "jump", z, p.z);
        assert(down ? p.z < z : p.z > z + 50.0f);
        player_free(&p);
    }
}
/* Walk right until blocked, then jump holding right. */
static void wall_jump(Player *p, const Level *lv) {
    for (int f = 0; f < 240; f++) {
        PlayerInput in = {.move = 1};
        player_update(p, lv, NULL, &in, 1.0f/60);
    }
    for (int f = 0; f < 90; f++) {
        PlayerInput in = {.move = 1, .jump_pressed = f == 0, .jump_held = 1};
        player_update(p, lv, NULL, &in, 1.0f/60);
    }
}
/* Jump (held for `held` frames; 0 = no jump) while pushing `move`, for `frames` frames. */
static void hop(Player *p, const Level *lv, float move, int held, int frames) {
    for (int f = 0; f < frames; f++) {
        PlayerInput in = {.move = move, .jump_pressed = held && f == 0, .jump_held = f < held};
        player_update(p, lv, NULL, &in, 1.0f/60);
    }
}
/* Sliced render meshes have jagged sides: a bumper further in than ribs of almost walkable slope, or a top lip
   overhanging the wall. Beck must stop at the outermost point and not catch his head when jumping up. */
static void jagged_walls(void) {
    const float ribs[][4] = {{-2000,0,2000,0}, {0,0,0,60}, {0,60,0,200}, {-11,84,0,100}, {-11,124,0,140},
                             {-11,164,0,180}, {-12,200,2000,200}};
    Player p; Level lv;
    fixture(&p, &lv, ribs, 7, -300, 0);
    for (int f = 0; f < 120; f++) {
        PlayerInput in = {.move = 1};
        player_update(&p, &lv, NULL, &in, 1.0f/60);
    }
    assert(fabsf(p.y - (-11 - 34)) < 0.01f);  /* stopped by the ribs, not the bumper behind them */
    wall_jump(&p, &lv);
    assert(fabsf(p.z - 200) < 0.01f && p.y > 0);
    player_free(&p);
    const float lip[][4] = {{-2000,0,2000,0}, {0,0,0,385}, {0,385,2000,385}, {-11,355,0,355}, {-11,355,-11,392},
                            {-11,392,0,392}, {0,385,0,392}};
    fixture(&p, &lv, lip, 7, -300, 0);
    wall_jump(&p, &lv);
    assert(fabsf(p.z - 385) < 0.01f && p.y > 0);  /* corner correction lets the ledge grab + climb happen */
    player_free(&p);
}
static void setup_enemy(Enemies *s, float y, int state) {
    *s = (Enemies){0};
    s->models[0] = &dummy;
    s->count = 1;
    s->e[0] = (Enemy){.type=ENEMY_ZK07, .alive=1, .health=80, .state=state,
        .y=y, .z=64, .spawn_y=y, .spawn_z=64, .facing=-1, .anim=EA_WEAK};
}
static void ray_cryo_rebound_exclusions(void) {
    const float room[][4] = {{-2000, 0, 2000, 0}, {440, 0, 440, 240}, {-200, 240, 440, 240}};
    const float boxes[][4] = {{100, 40, 130, 100}, {320, 40, 350, 100}};
    const float cluster[][4] = {{220, 0, 220, 240}, {-20, 120, 20, 120}};
    float live[2][4];
    LevelMover mover = {.name = "colo03:Gm46Pawn_0", .segment_count = 2, .segments = cluster};
    LevelMoverState state = {0};
    LevelMoverSpan span[1];
    Player p;
    Level lv;
    fixture(&p, &lv, room, 3, -500, 0);
    lv.movers = &mover;
    lv.mover_state = &state;
    lv.mover_count = 1;
    lv.mover_segments = live;
    lv.mover_spans = span;
    level_movers_update(&lv);
    const uint8_t pass[] = {1};  /* like a tagged crate followed by an untagged stage wall */
    p.grid.boxes = boxes;
    p.grid.box_count = 2;
    p.grid.box_cryo_pass = pass;
    p.grid.box_cryo_pass_count = 1;
    assert(collide_side(&p.grid, &lv, 64, 0, 500) == 100);  /* still solid to the player */
    Shot *s = &p.shots[0];
    const Shot horizontal = {.active = 1, .kind = SHOT_FREEZE, .ray = PLAYER_WEAPON_CRYO, .pos = {0, 0, 64},
                             .dir = 1, .vel = {5000, 0}, .life = 1};
    for (int powered = 0; powered < 2; powered++) {
        *s = horizontal;
        s->powered = powered;
        player_update(&p, &lv, NULL, &(PlayerInput){0}, 0.1f);
        assert(s->active && s->cryo_swept && s->swept == SHOT_SWEEP_WORLD && s->pos[1] == 319);
        assert(s->bound_time > 0 && s->bound_vel[0] == -4000 && s->next_bounce_hits);
        assert(player_shot_box_entry(s, boxes[0]) < 1 && player_shot_box_entry(s, boxes[1]) == 1);
    }
    p.grid.box_count = 1;
    *s = horizontal;
    player_update(&p, &lv, NULL, &(PlayerInput){0}, 0.1f);
    assert(s->active && s->pos[1] == 439 && s->bound_vel[0] == -4000);  /* genuine static wall */
    *s = horizontal;
    s->ray = 0;
    player_update(&p, &lv, NULL, &(PlayerInput){0}, 0.1f);
    assert(!s->active && s->pos[1] == 100 && !s->bound_time);  /* Beck still stops at the crate */

    const float vertical_box[][4] = {{-20, 70, 20, 95}};
    const float wreck[][4] = {{-20, 150, 20, 150}};
    p.grid.boxes = vertical_box;
    p.grid.walk_surfaces = wreck;
    p.grid.walk_surface_count = p.grid.cryo_pass_walk_surfaces = 1;
    for (int up = 0; up < 2; up++) {
        *s = horizontal;
        s->pos[2] = up ? 30.0f : 200.0f;
        s->vel[0] = 0;
        s->vel[1] = up ? 2500.0f : -2500.0f;
        player_update(&p, &lv, NULL, &(PlayerInput){0}, 0.1f);
        assert(s->active && s->swept == SHOT_SWEEP_WORLD && s->bound_time > 0);
        assert(s->pos[2] == (up ? 239 : 1) && s->bound_vel[1] == (up ? -1200 : 1200));
        assert(player_shot_box_entry(s, vertical_box[0]) < 1);
    }
    player_free(&p);
}

static void ray_cryo_cluster_contacts(void) {
    Player p;
    Level lv;
    Enemies s;
    fixture(&p, &lv, flat, 1, -500, 0);
    /* The blocking enemy is first in storage, between two Gm46 actors along the sweep. */
    for (int powered = 0; powered < 2; powered++) {
        setup_enemy(&s, 260, EST_IDLE);
        s.e[0].health = 200;
        s.e[1] = (Enemy){.type = ENEMY_GM46, .alive = 1, .health = 50, .state = EST_IDLE, .y = 120, .z = 64};
        s.e[2] = s.e[1];
        s.e[2].y = 400;
        s.count = 3;
        Shot *shot = &p.shots[0];
        *shot = (Shot){.active = 1, .swept = 1, .kind = SHOT_FREEZE, .ray = PLAYER_WEAPON_CRYO, .powered = powered,
                       .pos = {0, 500, 64}, .previous_z = 64, .dir = 1, .vel = {800, 0}, .life = 1};
        enemies_update(&s, &p, &lv, &p.grid, 0);
        const int damage = powered ? 36 : 24;
        assert(s.e[1].health == 50 - damage && s.e[1].state == EST_BACK && s.e[1].freeze == 10);
        assert(s.e[0].health == 200 - damage && s.e[0].freeze == 10);
        assert(s.e[2].health == 50 && !s.e[2].freeze);
        assert(shot->active && shot->bound_time > 0 && shot->bound_vel[0] == -640 && shot->pos[1] < 260);
        assert((shot->enemy_hits[0] & 7) == 3);
    }
    player_free(&p);
}

static void bullets(void) {
    const float seg[][4] = {{60,0,60,300}};
    Player p; Level lv; Enemies s = {0};
    fixture(&p, &lv, seg, 1, 120, 0);
    s.bullets[0] = (EnemyBullet){.active=1,.dir=1,.pos={0,0,64},.speed=1600,.life=1};
    enemies_update(&s, &p, &lv, &p.grid, 0.1f);
    assert(p.health == 20 && !s.bullets[0].active);
    p.y = 0;
    s.bullets[0] = (EnemyBullet){.active=1,.dir=1,.pos={0,-100,64},.speed=1600,.life=1};
    enemies_update(&s, &p, &lv, &p.grid, 0.1f);
    assert(p.health == 18);
    player_free(&p);
}
/* Special weapon projectiles against enemies: freeze, sticking bits / bullets, blast areas, ricochet retargeting,
   slashes deflecting bullets. */
static void weapon_combat(void) {
    Player p; Level lv; Enemies s;
    fixture(&p, &lv, flat, 1, -500, 0);
    setup_enemy(&s, 80, EST_IDLE);
    s.e[0].health = 200;
    /* freeze bullet: 12 damage, then FreezeDmage 4 every second at half speed */
    p.shots[0] = (Shot){.active=1,.swept=1,.kind=SHOT_FREEZE,.pos={0,80,64},.previous_y=0,.previous_z=64,.dir=1,
                        .vel={1200,0},.life=1};
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 188 && s.e[0].freeze == 10 && !p.shots[0].active);
    assert(p.weapon_rumble == RUMBLE_TICK);
    for (int k = 0; k < 21; k++) enemies_update(&s, &p, &lv, &p.grid, 0.1f);
    assert(s.e[0].health == 180);
    float tint[3];
    s.e[0].flash = 0;
    enemy_tint(&s.e[0], tint);
    assert(tint[2] > tint[0]);
    /* a bit sticks without damage, follows its enemy and zaps on its ticks */
    setup_enemy(&s, 80, EST_IDLE);
    s.e[0].health = 200;
    p.shots[0] = (Shot){.active=1,.swept=1,.kind=SHOT_BIT,.pos={0,80,64},.previous_y=0,.previous_z=64,.dir=1,
                        .vel={1600,0},.life=1};
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 200 && p.shots[0].stuck == 1 && p.shots[0].active);
    const float stuck_at = p.shots[0].pos[1];
    s.e[0].y = 90;
    p.shots[0].retarget = 1;  /* a tick */
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 196 && fabsf(p.shots[0].pos[1] - stuck_at - 10) < .01f);
    s.e[0].alive = 0;
    p.shots[0].retarget = 0;
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(!p.shots[0].active);
    float boss_box[4] = {60, 0, 100, 128};
    p.shots[0] = (Shot){.active=1,.swept=1,.kind=SHOT_BIT,.pos={0,80,64},.previous_y=0,.previous_z=64,
                        .dir=1,.vel={1600,0},.life=1};
    assert(player_shot_boss(&p, 0, boss_box, 20) == 0);
    assert(p.shots[0].active && p.shots[0].stuck);
    const float boss_stuck_at = p.shots[0].pos[1];
    boss_box[0] += 30;
    boss_box[2] += 30;
    p.shots[0].retarget = 1;
    assert(player_shot_boss(&p, 0, boss_box, 20) == 4);
    assert(fabsf(p.shots[0].pos[1] - boss_stuck_at - 30) < .01f);
    assert(player_shot_boss(&p, 0, boss_box, 20) == 0);
    memset(p.shots, 0, sizeof(p.shots));
    const PlayerInput idle = {0};
    for (int rate = 30; rate <= 120; rate *= 2) {
        for (int variant = 0; variant < 4; variant++) {
            const int powered = variant & 1, ray = variant >= 2;
            float moving_box[4] = {60, 0, 100, 128};
            p.shots[0] = (Shot){.active=1,.swept=1,.kind=SHOT_BIT,.pos={0,80,64},.previous_y=0,.previous_z=64,
                .dir=1,.vel={1600,0},.life=1,.powered=powered,.ray=ray ? PLAYER_WEAPON_DYNA : 0};
            assert(player_shot_boss_part(&p, 0, moving_box, 20, PLAYER_TARGET_BOSS + 1, 1) == 0);
            assert(p.shots[0].active && p.shots[0].stuck < -1);
            int pulses = 0;
            for (int frame = 0; frame < rate * 2; frame++) {
                player_update(&p, &lv, NULL, &idle, 1.0f / rate);
                moving_box[0] += 100.0f / rate;
                moving_box[2] += 100.0f / rate;
                const float before = p.shots[0].pos[1];
                assert(player_shot_boss_part(&p, 0, (float[4]){500, 0, 540, 128}, 20, PLAYER_TARGET_BOSS + 2, 1) == 0);
                assert(p.shots[0].pos[1] == before);
                const int damage = player_shot_boss_part(&p, 0, moving_box, 20, PLAYER_TARGET_BOSS + 1, 1);
                assert(p.shots[0].active && fabsf(p.shots[0].pos[1] - 80 - (frame + 1) * 100.0f / rate) < .02f);
                if (damage) {
                    assert(damage == (ray ? powered ? 36 : 24 : powered ? 6 : 4));
                    pulses++;
                }
                assert(player_shot_boss_part(&p, 0, moving_box, 20, PLAYER_TARGET_BOSS + 1, 1) == 0);
            }
            assert(pulses >= 6 && pulses <= 7);
            player_update(&p, &lv, NULL, &idle, 1.0f / rate);
            player_update(&p, &lv, NULL, &idle, 1.0f / rate);
            assert(!p.shots[0].active);
        }
    }
    p.shots[0] = (Shot){.active=1,.swept=1,.kind=SHOT_BIT,.pos={0,110,64},.previous_y=0,.previous_z=64,.dir=1};
    assert(player_shot_boss_part(&p, 0, boss_box, 20, PLAYER_TARGET_BOSS, 0) == 0);
    assert(!p.shots[0].active);
    p.shots[0] = (Shot){.active=1,.swept=1,.kind=SHOT_STICKY,.pos={0,110,64},.previous_y=0,.previous_z=64,.dir=1};
    assert(player_shot_boss(&p, 0, boss_box, 20) == 0 && p.shots[0].stuck < -1);
    boss_box[0] += 100;
    boss_box[2] += 100;
    assert(player_shot_boss(&p, 0, boss_box, 20) == 0 && fabsf(p.shots[0].pos[1] - 210) < .01f);
    player_update(&p, &lv, NULL, &idle, 1.0f / 60);
    player_update(&p, &lv, NULL, &idle, 1.0f / 60);
    assert(p.shots[0].active && p.shots[0].kind == SHOT_BLAST && !p.shots[0].stuck);
    assert(player_shot_boss(&p, 0, boss_box, 20) == 8);
    memset(p.shots, 0, sizeof(p.shots));
    /* blast areas hit once per pulse */
    setup_enemy(&s, 80, EST_IDLE);
    s.e[0].health = 200;
    p.shots[0] = (Shot){.active=1,.kind=SHOT_BLAST,.pos={0,0,64},.extent={300,300},.pulse=1};
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 192);
    /* ricochet: damage, keeps flying, turns to the next enemy */
    setup_enemy(&s, 80, EST_IDLE);
    s.count = 2;
    s.e[1] = s.e[0];
    s.e[1].y = s.e[1].spawn_y = -300;
    s.e[0].health = s.e[1].health = 200;
    p.shots[0] = (Shot){.active=1,.swept=1,.kind=SHOT_RICOCHET,.pos={0,80,64},.previous_y=0,.previous_z=64,.dir=1,
                        .vel={2400,0},.life=2};
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 180 && p.shots[0].active && p.shots[0].vel[0] < 0 && !p.shots[0].retarget);
    /* Brandish's slash deflects a bullet */
    p.hurt_time = p.invincible = 0;  /* the Zk07 shot at Beck meanwhile */
    p.health = PLAYER_MAX_HEALTH;
    memset(s.bullets, 0, sizeof(s.bullets));
    s.count = 0;
    player_set_weapons(&p, ~0u);
    assert(player_select_weapon(&p, PLAYER_WEAPON_BRANDISH));
    p.y = 0;
    p.attack = (PlayerWeaponAttack){.state = ATTACK_SLASH};
    s.bullets[0] = (EnemyBullet){.active=1,.dir=-1,.pos={0,150,64},.speed=1600,.life=1};
    enemies_update(&s, &p, &lv, &p.grid, 0.01f);
    assert(!s.bullets[0].active && p.health == PLAYER_MAX_HEALTH);
    player_free(&p);

    fixture(&p, &lv, flat, 1, 0, 0);
    player_set_character(&p, PLAYER_RAY);
    player_set_weapons(&p, ~0u);
    assert(player_select_weapon(&p, PLAYER_WEAPON_COUNTERSHADE));
    player_update(&p, &lv, NULL, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1.0f / 60);
    assert(p.stealth);
    setup_enemy(&s, 300, EST_IDLE);
    enemies_update(&s, &p, &lv, &p.grid, 1.0f / 60);
    assert(s.e[0].state == EST_MOVE && s.e[0].active);
    s.count = 0;
    s.bullets[0] = (EnemyBullet){.active = 1, .dir = -1, .pos = {0, 10, 64}, .speed = 1600, .life = 1};
    enemies_update(&s, &p, &lv, &p.grid, 1.0f / 60);
    assert(p.health == PLAYER_MAX_HEALTH && p.stealth);
    player_update(&p, &lv, NULL, &(PlayerInput){0}, 1.0f / 60);
    assert(!p.stealth);
    s.bullets[0] = (EnemyBullet){.active = 1, .dir = -1, .pos = {0, 10, 64}, .speed = 1600, .life = 1};
    enemies_update(&s, &p, &lv, &p.grid, 1.0f / 60);
    assert(p.health < PLAYER_MAX_HEALTH);
    player_free(&p);
}

static void ray_aviator_targeting(void) {
    const float room[][4] = {{-2000, 0, 2000, 0}, {300, 0, 300, 600}};
    Player p; Level lv; Enemies s;
    fixture(&p, &lv, room, 2, 0, 0);
    player_set_character(&p, PLAYER_RAY);
    player_set_weapons(&p, 1u << PLAYER_WEAPON_AVIATOR);
    assert(player_select_weapon(&p, PLAYER_WEAPON_AVIATOR));
    player_update(&p, &lv, NULL, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1.0f / 60);
    assert(p.search);
    setup_enemy(&s, 400, EST_IDLE);
    s.count = 2;
    s.e[1] = s.e[0];
    s.e[1].y = -450;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 2);  /* ahead is nearer, but behind the wall */
    s.e[0].y = 140;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 2);  /* a valid lock survives a visible front candidate */
    p.y = 335;
    s.e[1].y = 240;
    s.e[0].y = 500;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 2);  /* the same lock survives losing LOS */
    s.e[1].alive = 0;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 1);
    player_free(&p);
}

static void ray_aviator_stick_targets(void) {
    const float room[][4] = {{-2000, 0, 2000, 0}, {300, 0, 300, 600}};
    Player p; Level lv; Enemies s;
    fixture(&p, &lv, room, 2, 0, 0);
    player_set_character(&p, PLAYER_RAY);
    player_set_weapons(&p, 1u << PLAYER_WEAPON_AVIATOR);
    assert(player_select_weapon(&p, PLAYER_WEAPON_AVIATOR));
    player_update(&p, &lv, NULL, &(PlayerInput){.shoot_pressed = 1, .shoot_held = 1}, 1.0f / 60);
    assert(p.search);
    p.facing = 1;
    setup_enemy(&s, 220, EST_IDLE);
    const Enemy pawn = (Enemy){.type = ENEMY_ZK07, .alive = 1, .hold = 1, .health = 80, .z = 64, .carry = -1};
    const struct { int type, state, phase; } no_stick[] = {
        {ENEMY_BOX, EST_IDLE, 0}, {ENEMY_BS03BIT, EST_IDLE, 1}, {ENEMY_BS03BARRIER, EST_IDLE, 2},
        {ENEMY_ZK32BG, EST_IDLE, 0}, {ENEMY_ZK36, EST_IDLE, 0}, {ENEMY_ZK24, EST_WEAK, 0},
        {ENEMY_ZK24, EST_APPEAR_UP, 0}, {ENEMY_ZK52, EST_WILD, 0},
    };
    for (unsigned i = 0; i < sizeof(no_stick) / sizeof(*no_stick); i++) {
        s.e[0] = pawn;
        s.e[0].y = 220;
        p.target = 0;
        enemies_update(&s, &p, &lv, &p.grid, 0);
        assert(p.target == 1);
        s.e[0].type = no_stick[i].type;
        s.e[0].state = no_stick[i].state;
        s.e[0].phase = no_stick[i].phase;
        enemies_update(&s, &p, &lv, &p.grid, 0);
        assert(p.target == 0);  /* Losing a stick component invalidates an existing lock. */
        enemies_update(&s, &p, &lv, &p.grid, 0);
        assert(p.target == 0);  /* It also can't be acquired. */
    }

    /* 360² + 384² + 288² == 600²: changing depth alone crosses the strict boundary. */
    s.e[0] = pawn;
    s.e[0].y = -384;
    s.e[0].z = 64 + 288;
    s.e[0].x = 360;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 0);
    s.e[0].x = 359;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 1 && p.target_marker[0] == 359);
    s.e[0].x = 360;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 0);

    /* When exported, GetCenterLocation is the Center socket, not the collision centre. */
    CharSocket center = {.name = "Center", .pos = {100, 0, 0}};
    const Character model = {.bone_count = 1, .socket_count = 1, .sockets = &center};
    s.e[0] = pawn;
    s.e[0].y = -599;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 1);
    s.models[ENEMY_ZK07] = &model;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 0);
    s.models[ENEMY_ZK07] = &dummy;

    s.count = 3;
    s.e[0] = s.e[1] = s.e[2] = pawn;
    s.e[0].y = -230;
    s.e[1].y = 280;
    s.e[2].y = 180;
    s.e[2].type = ENEMY_GM46;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 2);  /* Front enemy over nearer rear enemy or front gimmick. */
    s.e[1].alive = 0;
    const float beyond_wall[4] = {390, 44, 430, 84};
    player_add_ray_boss_target(&p, PLAYER_TARGET_BOSS, beyond_wall);
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 1);  /* The occluded boss doesn't outrank a visible enemy. */
    p.target = 0;
    player_add_ray_boss_target(&p, PLAYER_TARGET_SHUTTER, beyond_wall);
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == PLAYER_TARGET_SHUTTER + 1);  /* AllActors, still in the front enemy bucket. */
    p.tick += 2;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 1);  /* The shutter was not republished. */

    s.e[0].type = ENEMY_GM46;
    p.target = 0;
    s.e[2].state = EST_GENERATE;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 1);  /* A broken front gimmick can't be acquired. */
    s.e[2].state = EST_IDLE;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 3);  /* A front gimmick can replace a rear gimmick. */
    s.e[0].type = ENEMY_ZK07;
    enemies_update(&s, &p, &lv, &p.grid, 0);
    assert(p.target == 1);  /* A rear enemy can replace even a front gimmick. */
    player_free(&p);
}

/* Spw08Ricochet.CalcReflection: GetNextTarget after every reflection (walls too), the last three struck actors
   excluded, IsExistWallForward unless powered, ArrowDepthLength 10, MirrorVectorByNormal off a living pawn. */
static void ricochet_bounce_wall(Player *p, Level *lv, Enemies *s) {
    p->shots[0] = (Shot){.active = 1, .kind = SHOT_RICOCHET, .pos = {0, 260, 64}, .vel = {2400, 0}, .life = 4,
                         .dir = 1, .powered = p->shots[0].powered, .recent_count = p->shots[0].recent_count,
                         .recent = {p->shots[0].recent[0], p->shots[0].recent[1], p->shots[0].recent[2]}};
    player_update(p, lv, NULL, &(PlayerInput){0}, 1.0f / 60);
    assert(p->shots[0].active && p->shots[0].retarget == 1);
    assert(fabsf(p->shots[0].vel[0] + 1697.06f) < .1f && fabsf(p->shots[0].vel[1] - 1697.06f) < .1f);
    enemies_update(s, p, lv, &p->grid, 0.0f);
    assert(!p->shots[0].retarget);
}
static void ricochet_targeting(void) {
    const float room[][4] = {{-2000, 0, 2000, 0}, {300, 0, 300, 600}};
    Player p; Level lv; Enemies s;
    fixture(&p, &lv, room, 2, -500, 0);
    setup_enemy(&s, 0, EST_IDLE);
    s.e[0].health = 200;
    /* wall -> the enemy */
    ricochet_bounce_wall(&p, &lv, &s);
    assert(p.shots[0].vel[0] < -2399 && fabsf(p.shots[0].vel[1]) < 1);
    /* hit -> mirrored off its side */
    p.shots[0].swept = 1;
    p.shots[0].previous_y = 80;
    p.shots[0].previous_z = p.shots[0].pos[2] = 64;
    p.shots[0].pos[1] = 30;
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 180 && p.shots[0].active && p.shots[0].vel[0] > 2399 && p.shots[0].dir == 1);
    assert(p.shots[0].recent_count == 2 && p.shots[0].recent[1] == 0);
    /* the wall again: the enemy is one of the last three, so the head-on 45 degrees stand -- twice */
    ricochet_bounce_wall(&p, &lv, &s);
    assert(p.shots[0].vel[1] > 1697);
    ricochet_bounce_wall(&p, &lv, &s);
    assert(p.shots[0].vel[1] > 1697);
    /* the third wall pushes it out of the memory */
    ricochet_bounce_wall(&p, &lv, &s);
    assert(p.shots[0].vel[0] < -2399);
    /* out of Beck's plane: no target */
    p.shots[0].recent_count = 0;
    s.e[0].x = 20;
    ricochet_bounce_wall(&p, &lv, &s);
    assert(p.shots[0].vel[1] > 1697);
    s.e[0].x = 0;
    /* a killed pawn lets it fly straight on */
    s.e[0].health = 20;
    p.shots[0] = (Shot){.active = 1, .swept = 1, .kind = SHOT_RICOCHET, .pos = {0, 30, 64}, .previous_y = 80,
                        .previous_z = 64, .vel = {-2400, 0}, .life = 2, .dir = -1};
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health <= 0 && p.shots[0].active && p.shots[0].vel[0] < -2399);
    /* the top of a pawn mirrors it upwards */
    setup_enemy(&s, 0, EST_IDLE);
    s.e[0].health = 200;
    p.shots[0] = (Shot){.active = 1, .swept = 1, .kind = SHOT_RICOCHET, .pos = {0, 0, 90}, .previous_y = 0,
                        .previous_z = 150, .vel = {0, -2400}, .life = 2, .dir = 1};
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 180 && p.shots[0].vel[1] > 2399);
    player_free(&p);

    /* a wall between: no target unless powered */
    const float blocked[][4] = {{-2000, 0, 2000, 0}, {300, 0, 300, 600}, {150, 0, 150, 600}};
    fixture(&p, &lv, blocked, 3, -500, 0);
    setup_enemy(&s, 0, EST_IDLE);
    ricochet_bounce_wall(&p, &lv, &s);
    assert(p.shots[0].vel[1] > 1697);
    p.shots[0].recent_count = 0;
    p.shots[0].powered = 1;
    ricochet_bounce_wall(&p, &lv, &s);
    assert(p.shots[0].vel[0] < -2399);
    player_free(&p);
}

static void combat(void) {
    const float seg[][4] = {{150,0,150,300}};
    Player p; Level lv; Enemies s; PlayerInput in = {0};
    fixture(&p, &lv, seg, 1, -500, 0);
    setup_enemy(&s, 80, EST_IDLE);
    p.shots[0] = (Shot){.active=1,.pos={0,0,64},.speed=2000,.life=1,.dir=1};
    player_update(&p, &lv, NULL, &in, 0.1f);
    enemies_update(&s, &p, &lv, &p.grid, 0.1f);
    assert(s.e[0].health == 72 && !p.shots[0].active);
    assert(p.shots[0].pos[1] < 150);
    assert(!enemy_weakened(&s.e[0]));
    p.shots[0] = (Shot){.active=1,.swept=1,.pos={0,s.e[0].y,s.e[0].z},
        .previous_y=s.e[0].y-50,.previous_z=s.e[0].z,.dir=1};
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 64 && enemy_weakened(&s.e[0]));
    setup_enemy(&s, 80, EST_IDLE);
    s.count = 2;
    s.e[1] = s.e[0];
    s.e[1].y = s.e[1].spawn_y = 130;
    p.shots[0] = (Shot){.active=1,.swept=1,.powered=1,.pos={0,145,64},.previous_y=0,.previous_z=64,.dir=1};
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 68 && s.e[1].health == 68 && p.shots[0].active);
    assert(enemy_weakened(&s.e[0]) && enemy_weakened(&s.e[1]));
    enemies_update(&s, &p, &lv, &p.grid, 0.0f);
    assert(s.e[0].health == 68 && s.e[1].health == 68);
    player_free(&p);
    fixture(&p, &lv, flat, 1, 0, 0);
    setup_enemy(&s, 90, EST_WEAK);
    in = (PlayerInput){.dash_pressed=1,.dash_held=1,.move=1};
    player_update(&p, &lv, NULL, &in, 0.1f);
    enemies_update(&s, &p, &lv, &p.grid, 0.1f);
    assert(!s.e[0].alive);
    player_free(&p);
}

static void ray_opening_zk24(void) {
    static const EnemyPlacement placed[] = {
        {.type = "zk24", .pos = {0, 96, 80}, .flags = ZK24_WEAKEN_START << 8},
        {.type = "zk24", .pos = {-220, 96, 80}, .flags = ZK24_WEAKEN_START << 8},
        {.type = "zk24", .pos = {240, 96, 80}, .flags = ZK24_WEAKEN_START << 8},
        {.type = "zk24", .pos = {0, 1800, 80}},
        {.type = "zk24", .pos = {0, 1900, 80}, .flags = ZK24_RAGDOLL_START << 8},
    };
    const Character *models[ENEMY_TYPES] = {[ENEMY_ZK24] = &dummy};
    Enemies enemies;
    Player player;
    Level level;
    fixture(&player, &level, flat, 1, 0, 0);
    enemies_init_stage(&enemies, &level, models, placed, 5);
    assert(enemies.count == 5);
    for (int i = 0; i < 3; i++) {
        const Enemy *e = &enemies.e[i];
        assert(e->alive && e->state == EST_WEAK && enemy_weakened(e) && e->anim == EA_STAY && e->ragdoll == 0);
    }
    assert(enemies.e[3].state == EST_IDLE && !enemy_weakened(&enemies.e[3]));
    assert(enemies.e[4].state == EST_GENERATE && !enemy_weakened(&enemies.e[4]) && enemies.e[4].ragdoll == 1);

    /* No wake-up after the ordinary collapse/recovery window. The off-plane robots still render in place. */
    for (int frame = 0; frame < 240; frame++) enemies_update(&enemies, &player, &level, &player.grid, 1.0f / 60);
    for (int i = 0; i < 3; i++) {
        const Enemy *e = &enemies.e[i];
        assert(e->active && enemy_drawn(e) && e->state == EST_WEAK && e->anim == EA_STAY);
        assert(e->x == placed[i].pos[0] && e->y == placed[i].pos[1] && e->weak_time > 3.9f);
    }

    const int hp = enemies.e[0].health;
    player.shots[0] = (Shot){.active = 1, .swept = 1, .dir = 1, .previous_y = 0, .previous_z = 80, .pos = {0, 150, 80}};
    enemies_update(&enemies, &player, &level, &player.grid, 0);
    assert(player.shots[0].active && enemies.e[0].health == hp);  /* HitDefendThrough */

    player.y = player.previous_y = 96;
    enemies_update(&enemies, &player, &level, &player.grid, 0);
    assert(player.health == PLAYER_MAX_HEALTH && enemies.e[0].alive);
    player.dashing = 1;
    enemies_update(&enemies, &player, &level, &player.grid, 0);
    assert(!enemies.e[0].alive && enemies.e[1].alive && enemies.e[2].alive);  /* only the play-plane actor is absorbable */
    enemies_reset(&enemies);
    assert(enemies.e[0].alive && enemy_weakened(&enemies.e[0]) && enemies.e[0].weak_time == 0);
    player_free(&player);
}

static void xel_combat(void) {
    /* Zk02 weakens on its first hit (TakeDamage on its head bones). */
    static const int thresholds[ENEMY_TYPES] = {12, 24, 24, 12, 8, 0, 24, 8, 8, 8, 12, 36, 24, 8, 8, 30, 12, 36};
    for (int type = 0; type < ENEMY_TYPES; type++) {
        if (type == ENEMY_BOX) continue;
        for (int powered = 0; powered <= 1; powered++) {
            Player player; Level level; Enemies enemies;
            fixture(&player, &level, flat, 1, -500, 0);
            setup_enemy(&enemies, 80, EST_IDLE);
            enemies.models[type] = &dummy;
            Enemy *enemy = &enemies.e[0];
            enemy->type = type;
            enemy->health = type == ENEMY_ZK01 || type == ENEMY_ZK09 || type == ENEMY_ZK03 ||
                            type == ENEMY_ZK28 || type == ENEMY_ZK29 || type == ENEMY_ZK30 ? 64 :
                            type == ENEMY_ZK02 || type == ENEMY_ZK23 || type == ENEMY_ZK18 ? 96 :
                            type == ENEMY_ZK24 ? 1000 : 80;
            enemy->carry = -1;
            enemy->settled = enemy->attached = 1;
            if (type == ENEMY_ZK02) {  /* out of its floor spot (hidden it takes no shots) */
                enemy->state = EST_RETURN;
                enemy->base_y = enemy->y, enemy->base_z = enemy->z, enemy->up_z = 1.0f;
            }
            const int damage = powered ? 12 : 8;
            const int hits = (thresholds[type] + damage - 1) / damage;
            const int health = enemy->health;
            for (int hit = 0; hit < hits; hit++) {
                enemy->shield_z = -10000;
                enemy->barrier = 0;
                player.shots[0] = (Shot){.active=1, .swept=1, .powered=powered, .dir=1,
                    .previous_y=enemy->y-50, .previous_z=enemy->z, .pos={0, enemy->y, enemy->z}};
                enemies_update(&enemies, &player, &level, &player.grid, 0.0f);
                assert(enemy->health == health - (hit + 1) * damage);
                assert(!!enemy_weakened(enemy) == (hit == hits - 1));
            }
            player_free(&player);
        }
    }
    Player player; Level level; Enemies enemies = {0};
    fixture(&player, &level, flat, 1, 0, 0);
    int stock = 0;
    for (int type = 0; type < ENEMY_TYPES; type++) {
        if (type == ENEMY_BOX) continue;
        stock += enemy_xel_kind(type) == XEL_STOCK ? PLAYER_XEL_BOOST : 0;
        enemies.xels[0] = (EnemyXel){.active=1, .type=type, .life=1, .pos={0, player.y, player.z+64}};
        enemies_update(&enemies, &player, &level, &player.grid, 0.001f);
        assert(!enemies.xels[0].active);
    }
    /* Stock xels (Zk07 / Zk08 / Zk04 / Zk02 / Zk03 / Zk24 ...) add 2 HP of boost each, up to 300%. */
    assert(player.health == (PLAYER_MAX_HEALTH + stock < PLAYER_BOOST_HEALTH ? PLAYER_MAX_HEALTH + stock :
                             PLAYER_BOOST_HEALTH));
    player.health = 30;  /* the boost the patch checks below were written for */
    for (int kind = 0; kind < 3; kind++) assert(player.xel_time[kind] == ACXEL_DURATION);
    player.demo = 1;
    player_update(&player, &level, NULL, &(PlayerInput){0}, 0.1f);
    assert(player.xel_time[0] == ACXEL_DURATION);
    player.demo = 0;
    for (int frame = 0; frame < 601; frame++) player_update(&player, &level, NULL, &(PlayerInput){0}, 1.0f/60);
    for (int kind = 0; kind < 3; kind++) assert(player.xel_time[kind] == 0.0f);
    player.event_count = 0;
    player_give_xel(&player, ACXEL_RECOVERY_PATCH);
    assert(player.health == 50 && player_has_event(&player, PEV_XEL_READY));
    player_give_xel(&player, ACXEL_RECOVERY_PATCH);
    assert(player.health == PLAYER_BOOST_HEALTH);
    player_free(&player);
    const float wall[][4] = {{100, 0, 100, 300}};
    for (int powered = 0; powered <= 1; powered++) {
        fixture(&player, &level, wall, 1, -500, 0);
        player.shots[0] = (Shot){.active=1, .powered=powered, .dir=1, .pos={0, 0, 64}, .speed=2000, .life=1};
        player_update(&player, &level, NULL, &(PlayerInput){0}, 0.1f);
        assert(!!player.shots[0].active == powered);
        assert(powered ? player.shots[0].pos[1] > 100 : player.shots[0].pos[1] <= 100);
        player_free(&player);
    }
}

static void manual_fire(void) {
    Player p; Level lv;
    fixture(&p, &lv, flat, 1, 0, 0);
    player_give_xel(&p, ACXEL_POWER);
    player_give_xel(&p, ACXEL_SPEED);
    player_give_xel(&p, ACXEL_ARMOR);
    for (int step = 0; step < 4; step++) player_update(&p, &lv, NULL, &(PlayerInput){.move=1}, 0.1f);
    assert(fabsf(p.xel_time[ACXEL_POWER] - 9.6f) < 0.001f && fabsf(p.vy - 750.0f) < 0.01f);
    player_give_xel(&p, ACXEL_POWER);
    assert(p.xel_time[ACXEL_POWER] == ACXEL_DURATION);
    player_hurt(&p, 3, p.y + 100);
    assert(p.health == PLAYER_MAX_HEALTH - 1);
    /* Boost: stock Xels heal 2 HP each, then fill boost; pickups never go past 100% nor take boost away. */
    p.event_count = 0;
    player_give_xel(&p, ACXEL_RECOVERY);
    assert(p.health == PLAYER_MAX_HEALTH + 1 && player_has_event(&p, PEV_XEL_READY));
    for (int pickup = 0; pickup < 40; pickup++) player_give_xel(&p, ACXEL_RECOVERY);
    assert(p.health == PLAYER_BOOST_HEALTH);
    player_heal(&p, 8);
    assert(p.health == PLAYER_BOOST_HEALTH);
    p.health = 10;
    player_heal(&p, 100);
    assert(p.health == PLAYER_MAX_HEALTH);
    p.health = 45;
    p.unlimited_life = 1;
    player_update(&p, &lv, NULL, &(PlayerInput){0}, 1.0f / 60);
    assert(p.health == 45);
    p.unlimited_life = 0;
    p.no_boost = 1;  /* EX challenges without bHealthStock */
    p.health = 19;
    player_give_xel(&p, ACXEL_RECOVERY_PATCH);
    assert(p.health == PLAYER_MAX_HEALTH);
    p.no_boost = 0;
    p.health = 50;
    player_respawn(&p, &lv, 0);
    assert(p.health == PLAYER_MAX_HEALTH);
    assert(p.xel_time[0] == 0 && p.xel_time[1] == 0 && p.xel_time[2] == 0);
    int fired = 0;
    for (int f=0; f<90; f++) {
        PlayerInput in = {.shoot_pressed=f==0, .shoot_held=1};
        player_update(&p,&lv,NULL,&in,1.0f/60);
        fired += event(&p,PEV_SHOT_FIRED);
    }
    assert(fired == 1); /* holding through expiry must not fire again */
    player_respawn(&p,&lv,0);
    fired=0;
    for (int f=0; f<8; f++) {
        PlayerInput in = {.shoot_pressed=f%2==0, .shoot_held=f%2==0};
        player_update(&p,&lv,NULL,&in,1.0f/60);
        fired += event(&p,PEV_SHOT_FIRED);
    }
    assert(fired == 3); /* fast taps accepted; fourth blocked by three-shot cap */
    player_free(&p);
}

static float dash_duration(int held) {
    Player p; Level lv;
    fixture(&p,&lv,flat,1,0,2000);
    p.grounded=0;
    float duration=0;
    float active_distance=0;
    for (int f=0; f<40; f++) {
        PlayerInput in={.dash_pressed=f==0,.dash_held=held || f==0};
        const float y=p.y;
        player_update(&p,&lv,NULL,&in,1.0f/60);
        if(p.dashing) { duration+=1.0f/60; active_distance+=p.y-y; }
    }
    assert(active_distance>0 && active_distance<=duration*1800.0f+0.1f);
    /* afterwards the original drifts on, the air speed fading at 4.3/s without input */
    assert(p.y-active_distance>0 && p.y-active_distance<1800.0f/4.3f);
    player_free(&p);
    return duration;
}

static void repeated_air_dashes(void) {
    const float held=dash_duration(1),tap=dash_duration(0);
    assert(fabsf(held-0.4f)<=1.0f/60);
    assert(fabsf(tap-0.1f)<=1.0f/60);
    assert(held>tap*2);
    Player p; Level lv;
    fixture(&p,&lv,flat,1,0,4000);
    p.grounded=0;
    int starts=0;
    float last_dash_z=p.z+8;
    for(int f=0;f<120;f++) {
        PlayerInput in={.dash_pressed=f%12==0,.dash_held=f%12==0};
        player_update(&p,&lv,NULL,&in,1.0f/60);
        starts+=p.dash_started;
        if(p.dash_started) { assert(last_dash_z-p.z>=7.99f);last_dash_z=p.z; }
        assert(!p.grounded);
    }
    assert(starts>1 && starts<10); /* repeat without landing, but not at a constant altitude */
    player_free(&p);
    fixture(&p,&lv,flat,1,0,4000);
    p.grounded=0; starts=0;
    for(int f=0;f<90;f++) {
        PlayerInput in={.dash_pressed=f==0,.dash_held=1};
        player_update(&p,&lv,NULL,&in,1.0f/60);
        starts+=p.dash_started;
    }
    assert(starts==1); /* holding extends one dash, not auto-repeat */
    player_free(&p);
    Camera cam={0};
    camera_follow(&cam,0,0,0,1,10);
    assert(fabsf(cam.pos[0]+PLAY_CAMERA_DISTANCE)<0.1f);
    View v; camera_view(&cam,&v);
    assert(view_visible(&v,&cam,(float[]){0,0,64},64));
    cam=(Camera){.tutorial_limits=1};
    camera_follow(&cam,0,15000,384,1,10);
    const float hold=cam.pos[1];
    camera_follow(&cam,0,15200,384,1,10);
    assert(fabsf(cam.pos[1]-hold)<0.1f); /* authored right edge holds */
    camera_follow(&cam,0,15800,384,1,1.0f/60);
    assert(cam.pos[1]>hold && cam.pos[1]<=hold+PLAY_CAMERA_MAX_SPEED/60+0.01f);
    for(int f=0;f<120;f++)camera_follow(&cam,0,15800,384,1,1.0f/60);
    assert(cam.pos[1]>hold+500); /* eventually reaches the next bounded view, without a cut */
    cam=(Camera){.tutorial_limits=1};
    camera_follow(&cam,0,3400,0,1,10);
    assert(fabsf(cam.pos[0]+PLAY_CAMERA_DISTANCE)<0.1f);
    assert(fabsf(cam.pos[2]-PLAY_CAMERA_HEIGHT)<0.1f && fabsf(cam.pitch-PLAY_CAMERA_PITCH)<0.001f);
    p=(Player){0};
    assert(!player_photon(&p));
    p.dashing=1; assert(player_photon(&p));
    p.dashing=0; p.swoop=SWOOP_DIVE; assert(player_photon(&p));
}
/* MN9PlayerController.PlayerWalking.ActiveChangeState: IsEnableJump before IsEnableDash, and a ground or rising dash
   press is not buffered. Dash+Jump together is a plain jump; Dash first, Jump next frame is the dash jump. */
static void dash_and_jump(void) {
    const struct { int jump_frame, dash_held_frames, forward; float distance, tolerance; } cases[] = {
        {0, 60, 1, 382, 3},   /* Same frame: no dash starts. */
        {1, 60, 1, 890, 20},
        {1, 60, 0, 333, 15},
        {6, 1, 1, 890, 20},   /* Jump on the update that would otherwise end a released dash. */
    };
    for (unsigned mode = 0; mode < sizeof(cases) / sizeof(cases[0]); mode++) {
        Player p; Level lv;
        fixture(&p, &lv, flat, 1, 0, 0);
        const int jump_frame = cases[mode].jump_frame;
        int dashed = 0, landed = 0;
        float launch = 0;
        for (int f = 0; f < 60; f++) {
            if (f == jump_frame) launch = p.y;
            PlayerInput in = {.move=cases[mode].forward, .dash_pressed=f==0,
                .dash_held=f<cases[mode].dash_held_frames, .jump_pressed=f==jump_frame, .jump_held=f>=jump_frame};
            player_update(&p, &lv, NULL, &in, 1.0f/60);
            dashed |= p.dashing;
            if (f == jump_frame) {
                assert(!p.grounded && p.anim_state >= 3 && p.anim_state <= 5); /* A_JUMPSTART..A_JUMPTOP */
                assert(event(&p, PEV_DASH_JUMP) == (jump_frame > 0));
                assert(event(&p, PEV_JUMP) == (jump_frame == 0));
            } else if (f > jump_frame && p.grounded) {
                landed = 1;
                break;
            }
        }
        assert(dashed == (jump_frame > 0) && landed);
        assert(fabsf(p.y - launch - cases[mode].distance) < cases[mode].tolerance);
        player_free(&p);
    }
}
/* Action Shift: +Jump turns around and jumps away (invincible until the apex), +Attack jumps back firing 3 shots. */
static void action_shift(void) {
    for (int back = 0; back < 2; back++) {
        Player p; Level lv;
        fixture(&p, &lv, flat, 1, 0, 0);
        int shots = 0, sign_frames = 0, apex = -1, normal_jump = 0, floor_hits = 0;
        float peak = 0;
        for (int f = 0; f < 90; f++) {
            PlayerInput in = {.move=1, .shift_held=f < 3, .jump_pressed=!back && f == 0, .jump_held=0,
                              .shoot_pressed=back && f == 0, .shoot_held=back && f == 0};
            player_update(&p, &lv, NULL, &in, 1.0f/60);
            shots += event(&p, PEV_SHOT_FIRED);
            for (int k = 0; k < p.event_count; k++)
                if (p.events[k].type == PEV_SHOT_HIT && fabsf(p.events[k].pos[2]) < 0.01f) floor_hits++;
            normal_jump |= event(&p, PEV_JUMP);
            if (p.shift == SHIFT_REVERSE_SIGN || p.shift == SHIFT_BACK_SIGN) {
                sign_frames++;
                assert(p.grounded && p.vy == 0);
            }
            if (p.shift == SHIFT_REVERSE || p.shift == SHIFT_BACK) {
                assert(p.vy == -800);  /* back: away from facing +1; reverse: facing flipped to -1 */
                assert(p.facing == (back ? 1 : -1));
                assert(player_vulnerable(&p) == back);
            }
            if (apex < 0 && f > 10 && p.shift == SHIFT_NONE && !p.grounded) apex = f;
            peak = fmaxf(peak, p.z);
        }
        assert(sign_frames == 9);  /* 0.15 s: the jump starts on the 10th frame */
        assert(!normal_jump && apex > 30 && peak > 265);  /* full height (272) although Jump was released at once */
        assert(shots == (back ? 3 : 0));
        assert(floor_hits == (back ? 3 : 0));  /* GetShellAim: pitched down into the floor in front */
        assert(p.grounded && p.shift == SHIFT_NONE && player_vulnerable(&p));
        player_free(&p);
    }
    /* A shift dash-cancel: Shift + Jump during a ground dash starts the reverse jump; no shift in the air. */
    Player p; Level lv;
    fixture(&p, &lv, flat, 1, 0, 0);
    PlayerInput in = {.dash_pressed=1, .dash_held=1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    in = (PlayerInput){.dash_held=1, .shift_held=1, .jump_pressed=1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(!p.dashing && p.shift == SHIFT_REVERSE_SIGN);
    player_free(&p);
    fixture(&p, &lv, flat, 1, 0, 500);
    p.grounded = 0;
    in = (PlayerInput){.shift_held=1, .shoot_pressed=1};
    player_update(&p, &lv, NULL, &in, 1.0f/60);
    assert(p.shift == SHIFT_NONE && event(&p, PEV_SHOT_FIRED));
    player_free(&p);
}
static int shots_of(const Player *p, int kind) {
    int n = 0;
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++) n += p->shots[i].active && p->shots[i].kind == kind;
    return n;
}

static int shot_of(const Player *p, int kind) {
    for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
        if (p->shots[i].active && p->shots[i].kind == kind) return i;
    return -1;
}

static void step(Player *p, const Level *lv, PlayerInput in, float time) {
    for (float t = 0; t < time - 1e-4f; t += 1.0f / 60.0f) {
        player_update(p, lv, NULL, &in, 1.0f / 60.0f);
        in.shoot_pressed = in.jump_pressed = in.dash_pressed = in.form_select = in.form_apply = 0;
    }
}

static void pyro_charge_knockback(void) {
    const float dt = 1.0f / 60.0f;
    const PlayerInput hold = {.shoot_held = 1}, release = {0};
    for (int released = 0; released <= 1; released++) {
        Player p;
        Level lv;
        fixture(&p, &lv, flat, 1, 0, 0);
        player_set_weapons(&p, ~0u);
        assert(player_select_weapon(&p, PLAYER_WEAPON_PYRO));
        step(&p, &lv, hold, 2.1f);
        assert(p.attack.state == ATTACK_CHARGE && p.attack.level == 2);
        const float charge = p.attack.charge;

        player_hurt(&p, 1, p.y + 100.0f);
        assert(p.hurt_time > 0);
        const PlayerInput *in = released ? &release : &hold;
        for (int frame = 0; frame < 60 && p.hurt_time > 0; frame++) {
            player_update(&p, &lv, NULL, in, dt);
            assert(p.attack.state == ATTACK_CHARGE && p.attack.level == 2 && p.attack.charge == charge);
            assert(!event(&p, PEV_BLAST) && p.weapon_energy[PLAYER_WEAPON_PYRO] == 100);
        }
        assert(p.hurt_time == 0);

        player_update(&p, &lv, NULL, in, dt);
        if (!released) {
            assert(p.attack.state == ATTACK_CHARGE && p.attack.level == 2 && p.attack.charge == charge + dt);
            assert(!event(&p, PEV_BLAST));
            player_update(&p, &lv, NULL, &release, dt);
        }
        assert(event(&p, PEV_BLAST) && p.attack.state == ATTACK_BLAST && p.attack.level == 2);
        assert(p.weapon_energy[PLAYER_WEAPON_PYRO] == 80);
        player_free(&p);
    }
}

static void special_weapons(void) {
    static const float room[][4] = {{-2000, 0, 2000, 0}, {1500, 0, 1500, 2000}};
    Player p;
    Level lv;
    float box[4];
    const PlayerInput hold = {.shoot_held = 1}, press = {.shoot_pressed = 1, .shoot_held = 1}, none = {0};
    fixture(&p, &lv, room, 2, 0, 0);
    player_set_weapons(&p, ~0u);

    /* Pyro: charge levels by ChargeLevelTime, energy and blast at release, 0.3 s hover, level 5 overheats. */
    assert(player_select_weapon(&p, PLAYER_WEAPON_PYRO) && player_form(&p) == PLAYER_WEAPON_PYRO);
    step(&p, &lv, press, 1.0f / 60.0f);
    step(&p, &lv, hold, 2.1f);
    assert(p.attack.state == ATTACK_CHARGE && p.attack.level == 2 && p.weapon_energy[PLAYER_WEAPON_PYRO] == 100);
    assert(p.weapon_rumble == RUMBLE_NONE);
    step(&p, &lv, none, 1.0f / 60.0f);
    assert(p.attack.state == ATTACK_BLAST && p.weapon_energy[PLAYER_WEAPON_PYRO] == 80);
    assert(p.weapon_rumble == RUMBLE_THUD);
    assert(player_attack_box(&p, box) && box[2] - box[0] == 640 && player_attack_damage(&p) == 40);
    step(&p, &lv, none, 0.35f);
    assert(!p.attack.state && !player_attack_box(&p, box));
    p.weapon_energy[PLAYER_WEAPON_PYRO] = 100;
    step(&p, &lv, press, 1.0f / 60.0f);
    step(&p, &lv, hold, 10.1f);
    assert(p.attack.level == 5);
    step(&p, &lv, none, 0.4f);
    assert(p.attack.state == ATTACK_OVERHEAT && p.weapon_energy[PLAYER_WEAPON_PYRO] == 60);
    const float y = p.y;
    step(&p, &lv, (PlayerInput){.move = 1}, 1.0f);
    assert(p.y == y && !player_select_weapon(&p, PLAYER_WEAPON_BUSTER));
    step(&p, &lv, none, 2.0f);
    assert(!p.attack.state);

    /* Cryo: three bullets at most, 5 energy each, straight for 0.2 s then falling. */
    assert(player_select_weapon(&p, PLAYER_WEAPON_CRYO));
    for (int k = 0; k < 4; k++) step(&p, &lv, press, 1.0f / 60.0f);
    assert(shots_of(&p, SHOT_FREEZE) == 3 && p.weapon_energy[PLAYER_WEAPON_CRYO] == 85 && p.buster);
    const int cryo = shot_of(&p, SHOT_FREEZE);
    assert(p.shots[cryo].vel[1] == 0);
    step(&p, &lv, none, 0.3f);
    assert(p.shots[cryo].active && p.shots[cryo].vel[1] < 0 && player_shot_damage(&p.shots[cryo]) == 12);
    step(&p, &lv, none, 1.0f);
    assert(!shots_of(&p, SHOT_FREEZE));

    /* Dyna: a five bit volley for 20 energy; a new volley breaks the old one. */
    assert(player_select_weapon(&p, PLAYER_WEAPON_DYNA));
    step(&p, &lv, press, 1.0f / 60.0f);
    assert(shots_of(&p, SHOT_BIT) == 5 && p.weapon_energy[PLAYER_WEAPON_DYNA] == 80);
    step(&p, &lv, press, 1.0f / 60.0f);
    assert(shots_of(&p, SHOT_BIT) == 5 && p.weapon_energy[PLAYER_WEAPON_DYNA] == 60 && event(&p, PEV_SHOT_VANISH));
    const int bit = shot_of(&p, SHOT_BIT);
    assert(player_shot_strike(&p, bit, 3, p.shots[bit].pos[1], p.shots[bit].pos[2]) == 0 && p.shots[bit].stuck == 4);
    assert(p.weapon_rumble == RUMBLE_TICK && !p.dyna_rumble_armed);
    int zaps = 0;
    for (int frame = 0; frame < 240 && p.shots[bit].active; frame++) {
        step(&p, &lv, none, 1.0f / 60.0f);
        player_shot_follow(&p, bit, 1, 300, 64);
        zaps += player_shot_zap(&p.shots[bit]);
    }
    assert(zaps == 10 && !p.shots[bit].active);

    /* Battalion: the bullet sticks to the wall, a second press detonates five blasts of BlastRadius 300. */
    assert(player_select_weapon(&p, PLAYER_WEAPON_BATTALION));
    p.y = 1000;
    step(&p, &lv, press, 1.0f / 60.0f);
    const int bullet = shot_of(&p, SHOT_STICKY);
    assert(bullet >= 0 && p.weapon_energy[PLAYER_WEAPON_BATTALION] == 90);
    step(&p, &lv, none, 0.4f);
    assert(p.shots[bullet].stuck == -1 && fabsf(p.shots[bullet].pos[1] - 1499) < 1);
    /* The boss synchronizes this flag for its attached rocket; ProjectileFire refuses a normal press. */
    p.shots[bullet].sticky_cloaked = 1;
    step(&p, &lv, press, 1.0f / 60.0f);
    assert(shots_of(&p, SHOT_STICKY) == 1 && !shots_of(&p, SHOT_BLAST) && p.weapon_energy[PLAYER_WEAPON_BATTALION] == 90);
    p.shots[bullet].sticky_cloaked = 0;
    step(&p, &lv, none, 1.0f / 60.0f);
    step(&p, &lv, press, 1.0f / 60.0f);
    assert(p.shots[bullet].kind == SHOT_BLAST && player_shot_area(&p.shots[bullet], box) && box[2] - box[0] == 600);
    assert(player_shot_damage(&p.shots[bullet]) == 8 && p.shots[bullet].pulse == 1);
    assert(p.weapon_rumble == RUMBLE_THUD);
    step(&p, &lv, none, 0.65f);
    assert(p.shots[bullet].pulse == 5 && p.weapon_rumble == RUMBLE_NONE);
    step(&p, &lv, none, 0.6f);
    assert(!shots_of(&p, SHOT_BLAST));
    step(&p, &lv, press, 1.0f / 60.0f);
    step(&p, &lv, hold, 0.25f);
    step(&p, &lv, none, 1.0f / 60.0f);
    assert(shots_of(&p, SHOT_BLAST) == 1);  /* held past EnableReleaseExplosionTime: the release detonates */
    step(&p, &lv, none, 1.2f);

    /* Aviator: holding hovers (slow fall), the release throws the propeller, a press recalls it. */
    assert(player_select_weapon(&p, PLAYER_WEAPON_AVIATOR));
    p.y = 0;
    p.z = 1000;
    p.grounded = 0;
    step(&p, &lv, press, 1.0f / 60.0f);
    step(&p, &lv, hold, 1.0f);
    assert(p.attack.state == ATTACK_HOVER && p.vz < 0 && p.vz > -250 && p.weapon_energy[PLAYER_WEAPON_AVIATOR] < 97);
    assert(player_attack_box(&p, box) && player_attack_damage(&p) == 32);
    step(&p, &lv, none, 1.0f / 60.0f);
    const int propeller = shot_of(&p, SHOT_PROPELLER);
    assert(!p.attack.state && propeller >= 0 && player_shot_area(&p.shots[propeller], box));
    assert(p.weapon_rumble == RUMBLE_TICK);
    step(&p, &lv, none, 0.5f);
    /* held at its spawn for 0.14 s, out ~200 and on its way back after half a second (the original's trace) */
    assert(p.shots[propeller].pulse == 2 && p.shots[propeller].pos[1] > 100 && p.shots[propeller].pos[1] < 260);
    step(&p, &lv, press, 1.0f / 60.0f);
    assert(p.shots[propeller].retarget && !player_shot_area(&p.shots[propeller], box));
    step(&p, &lv, none, 0.6f);
    assert(!shots_of(&p, SHOT_PROPELLER));

    /* Brandish: tap slash, charged spin then dizzy, fall slash from the air with Down. */
    step(&p, &lv, none, 2.0f);
    assert(p.grounded && player_select_weapon(&p, PLAYER_WEAPON_BRANDISH));
    step(&p, &lv, press, 1.0f / 60.0f);
    assert(p.attack.state == ATTACK_SLASH && player_attack_box(&p, box) && box[0] == p.y && player_attack_reflects(&p));
    step(&p, &lv, none, 0.6f);
    step(&p, &lv, press, 1.0f / 60.0f);
    step(&p, &lv, hold, 0.4f);
    assert(p.attack.level == 1 && !p.attack.state);
    step(&p, &lv, none, 1.0f / 60.0f);
    assert(p.attack.state == ATTACK_SPIN && p.weapon_energy[PLAYER_WEAPON_BRANDISH] == 80 && player_attack_damage(&p) == 8);
    step(&p, &lv, none, 1.05f);
    assert(p.attack.state == ATTACK_DIZZY);
    step(&p, &lv, none, 1.0f);
    assert(!p.attack.state);
    p.z = 800;
    p.grounded = 0;
    step(&p, &lv, press, 1.0f / 60.0f);
    step(&p, &lv, (PlayerInput){.shoot_held = 1, .climb = -1}, 0.3f);
    step(&p, &lv, (PlayerInput){.climb = -1}, 1.0f / 60.0f);
    assert(p.attack.state == ATTACK_FALL_HERALD);
    step(&p, &lv, none, 0.15f);
    assert(p.attack.state == ATTACK_FALL && player_attack_damage(&p) == 56);
    for (int frame = 0; frame < 60 && p.attack.state == ATTACK_FALL; frame++)
        step(&p, &lv, none, 1.0f / 60.0f);
    assert(p.attack.state == ATTACK_FALL_LAND && p.grounded);
    assert(p.weapon_rumble == RUMBLE_THUD);
    step(&p, &lv, none, 1.1f);
    assert(!p.attack.state);
    /* Standing attacks drive the whole body (Spw07_AnimTree StartFire); walking keeps the upper-body overlay. The
       muffler hangs at its 50 / 30 degree swing limits and trails in the wind while running. */
    assert(p.scarf_ready && fabsf(p.scarf[0] - 0.8727f) < 0.01f && fabsf(p.scarf[1] - 0.5236f) < 0.01f &&
           fabsf(p.scarf[2] - 0.1745f) < 0.05f && player_shot_bones(&p) == BONE_SHOT);
    step(&p, &lv, press, 1.0f / 60.0f);
    assert(p.attack.state == ATTACK_SLASH && player_shot_bones(&p) == BONE_ALL);
    step(&p, &lv, none, 0.6f);
    step(&p, &lv, (PlayerInput){.move = 1}, 0.3f);
    assert(p.vy > 1 && p.scarf[0] + p.scarf[1] < 1.0f);
    step(&p, &lv, (PlayerInput){.move = 1, .shoot_pressed = 1, .shoot_held = 1}, 1.0f / 60.0f);
    assert(p.attack.state == ATTACK_SLASH && player_shot_bones(&p) == BONE_SHOT);
    step(&p, &lv, none, 0.6f);

    /* Countershade: 30 energy, at most two shells, reflects off the wall. */
    assert(player_select_weapon(&p, PLAYER_WEAPON_COUNTERSHADE));
    p.y = 1000;
    for (int k = 0; k < 3; k++) step(&p, &lv, press, 1.0f / 60.0f);
    assert(shots_of(&p, SHOT_RICOCHET) == 2 && p.weapon_energy[PLAYER_WEAPON_COUNTERSHADE] == 10);
    const int ricochet = shot_of(&p, SHOT_RICOCHET);
    step(&p, &lv, none, 0.3f);
    assert(p.shots[ricochet].pulse == 1 && p.shots[ricochet].vel[0] < 0 && p.shots[ricochet].vel[1] > 0);
    assert(p.weapon_rumble == RUMBLE_NONE);  /* wall bounces are silent */
    assert(player_shot_damage(&p.shots[ricochet]) == 20);
    memset(p.shots, 0, sizeof(p.shots));
    p.shots[0] = (Shot){.active = 1, .kind = SHOT_RICOCHET, .pos = {0, 1000, 40},
                       .vel = {0, -2400}, .life = 2, .dir = 1};
    step(&p, &lv, none, 1.0f / 30.0f);
    assert(p.shots[0].pulse == 1 && p.shots[0].vel[1] > 0);
    assert(fabsf(fabsf(p.shots[0].vel[0]) - 2400 * 0.70710678f) < 0.1f);
    assert(fabsf(p.shots[0].vel[1] - 2400 * 0.70710678f) < 0.1f);
    player_free(&p);
    const struct {
        float surface[4], position[2], velocity[2], reflected[2];
    } reflections[] = {
        {{100, 0, 100, 300}, {60, 150}, {2400, 600}, {-1749.2856f, 1749.2856f}},
        {{-100, 0, -100, 300}, {-60, 150}, {-2400, 600}, {1749.2856f, 1749.2856f}},
        {{-200, 200, 200, 200}, {0, 160}, {0, 2400}, {1697.0563f, -1697.0563f}},
        {{-100, 0, 100, 200}, {0, 150}, {0, -2400}, {-2400, 0}},
        {{100, 200, -100, 0}, {0, 150}, {0, -2400}, {-2400, 0}},
        {{100, 170, 100, 190}, {60, 140}, {2400, 2400}, {-2400, 2400}}
    };
    for (unsigned check = 0; check < sizeof(reflections) / sizeof(reflections[0]); check++) {
        const float surfaces[][4] = {{-2000, -500, 2000, -500},
            {reflections[check].surface[0], reflections[check].surface[1],
             reflections[check].surface[2], reflections[check].surface[3]}};
        fixture(&p, &lv, surfaces, 2, -500, -500);
        p.shots[0] = (Shot){.active = 1, .kind = SHOT_RICOCHET,
            .pos = {0, reflections[check].position[0], reflections[check].position[1]},
            .vel = {reflections[check].velocity[0], reflections[check].velocity[1]}, .life = 2, .dir = 1};
        player_update(&p, &lv, NULL, &none, 1.0f / 60);
        assert(p.shots[0].active && p.shots[0].pulse == 1 && event(&p, PEV_SHOT_BOUNCE));
        assert(fabsf(p.shots[0].vel[0] - reflections[check].reflected[0]) < 0.1f);
        assert(fabsf(p.shots[0].vel[1] - reflections[check].reflected[1]) < 0.1f);
        assert(fabsf(hypotf(p.shots[0].vel[0], p.shots[0].vel[1]) -
                     hypotf(reflections[check].velocity[0], reflections[check].velocity[1])) < 0.1f);
        player_update(&p, &lv, NULL, &none, 1.0f / 60);
        assert(p.shots[0].pulse == 1);
        player_free(&p);
    }
}

static void unlimited_ammo(void) {
    static const float floor[][4] = {{-100000, 0, 100000, 0}};
    const float dt = 1.0f / 60.0f;
    for (int character = PLAYER_BECK; character <= PLAYER_RAY; character += PLAYER_RAY - PLAYER_BECK)
        for (int weapon = PLAYER_WEAPON_PYRO; weapon < PLAYER_WEAPON_COUNT; weapon++)
            for (int cheat = 0; cheat <= 1; cheat++) {
                Player p;
                Level lv;
                fixture(&p, &lv, floor, 1, 0, 0);
                player_set_character(&p, character);
                player_set_weapons(&p, ~0u);
                assert(player_select_weapon(&p, weapon));
                step(&p, &lv, (PlayerInput){0}, 0.6f);
                p.unlimited_ammo = cheat;
                if (weapon == PLAYER_WEAPON_AVIATOR && character == PLAYER_BECK) p.z = 1000, p.grounded = 0;
                if (cheat)
                    for (int w = 0; w < PLAYER_WEAPON_COUNT; w++) p.weapon_energy[w] = 0;
                int attacked = 0;
                for (int frame = 0; frame < 190; frame++) {
                    PlayerInput in = {.shoot_pressed = frame == 0, .shoot_held = frame < 130};
                    if (character == PLAYER_RAY && weapon == PLAYER_WEAPON_AVIATOR && frame == 1) {
                        p.target = 1;
                        p.target_pos[0] = p.y + 300;
                        p.target_pos[1] = p.z + 64;
                        in.dash_pressed = in.dash_held = 1;
                    }
                    player_update(&p, &lv, NULL, &in, dt);
                    if (character == PLAYER_RAY && weapon == PLAYER_WEAPON_PYRO && frame == 0)
                        player_attack_struck(&p, p.y + 120, p.z + 64);
                    attacked |= p.attack.state || p.search || p.stealth || event(&p, PEV_SHOT_FIRED);
                    if (cheat)
                        for (int w = 0; w < PLAYER_WEAPON_COUNT; w++)
                            assert(p.weapon_energy[w] == PLAYER_WEAPON_ENERGY);
                }
                assert(attacked);
                if (!cheat) assert(p.weapon_energy[weapon] < PLAYER_WEAPON_ENERGY);
                player_free(&p);
            }

    Player p;
    Level lv;
    fixture(&p, &lv, floor, 1, 0, 0);
    player_set_character(&p, PLAYER_CALL);
    p.unlimited_ammo = 1;
    p.weapon_energy[0] = 0;
    for (int frame = 0; frame < 1200; frame++) {
        player_update(&p, &lv, NULL, &(PlayerInput){.shift_held = 1}, dt);
        assert(p.barrier && p.weapon_energy[0] == PLAYER_WEAPON_ENERGY);
    }
    p.unlimited_ammo = 0;
    player_update(&p, &lv, NULL, &(PlayerInput){.shift_held = 1}, dt);
    assert(p.barrier && p.weapon_energy[0] < PLAYER_WEAPON_ENERGY);
    player_free(&p);

    const int weapons[] = {PLAYER_WEAPON_BUSTER, PLAYER_WEAPON_CRYO};
    for (unsigned w = 0; w < sizeof(weapons) / sizeof(*weapons); w++)
        for (int cheat = 0; cheat <= 1; cheat++)
            for (int bullets = 0; bullets <= 2; bullets += 2) {
                fixture(&p, &lv, floor, 1, 0, 0);
                player_set_weapons(&p, ~0u);
                assert(player_select_weapon(&p, weapons[w]));
                p.unlimited_ammo = cheat;
                p.bullets_limited = 1;
                p.bullets = bullets;
                player_update(&p, &lv, NULL, &(PlayerInput){.shoot_pressed = 1}, dt);
                assert(event(&p, PEV_SHOT_FIRED) == (cheat || bullets > 0));
                assert(p.bullets == bullets - (!cheat && bullets > 0));
                player_free(&p);
            }
}

static void weapon_selection(void) {
    Player player;
    Level level;
    fixture(&player, &level, flat, 1, 0, 0);
    assert(player.weapon == PLAYER_WEAPON_BUSTER);
    assert(!player_select_weapon(&player, PLAYER_WEAPON_MIC));
    assert(!player_select_weapon(&player, -1));
    assert(!player_select_weapon(&player, PLAYER_WEAPON_COUNT));
    assert(player_cycle_weapon(&player, 1) && player.weapon == PLAYER_WEAPON_BUSTER);
    player_set_weapons(&player, ~0u);
    assert(player.weapons == PLAYER_SUPPORTED_WEAPONS);
    for (int weapon = 1; weapon < PLAYER_WEAPON_COUNT; weapon++)
        assert(player_cycle_weapon(&player, 1) && player.weapon == weapon);
    assert(player_cycle_weapon(&player, 1) && player.weapon == PLAYER_WEAPON_BUSTER);
    assert(player_cycle_weapon(&player, -1) && player.weapon == PLAYER_WEAPON_COUNTERSHADE);
    player_set_weapons(&player, 1u << PLAYER_WEAPON_MIC);
    assert(player.weapon == PLAYER_WEAPON_BUSTER);
    assert(player_cycle_weapon(&player, 1) && player.weapon == PLAYER_WEAPON_MIC);
    assert(player_cycle_weapon(&player, 1) && player.weapon == PLAYER_WEAPON_BUSTER);
    assert(player_cycle_weapon(&player, -1) && player.weapon == PLAYER_WEAPON_MIC);
    player.demo = 1;
    assert(!player_cycle_weapon(&player, 1));
    player.demo = 0;
    player.hurt_time = 1;
    assert(!player_select_weapon(&player, PLAYER_WEAPON_BUSTER));
    player_set_weapons(&player, 0);
    assert(player.weapon == PLAYER_WEAPON_BUSTER && player.weapons == 1u);
    player.all_weapons = 1;
    player_set_weapons(&player, 0);
    assert(player.weapons == PLAYER_SUPPORTED_WEAPONS);
    player.all_weapons = 0;
    player_set_weapons(&player, 0);
    assert(player.weapons == 1u);
    player_free(&player);
}

static void change_through(Player *p, const Level *lv, float dt, int weapon) {
    const PlayerInput mash = {.move = 1, .climb = -1, .jump_pressed = 1, .jump_held = 1, .dash_pressed = 1,
                              .dash_held = 1, .shoot_pressed = 1, .shoot_held = 1, .form_select = 1, .form_apply = 1};
    const float y = p->y, z = p->z, duration = 1.0833334f / 4.0f;
    float t = 0;
    int swapped = 0;
    assert(p->change == CHANGE_BEGIN);
    while (p->change) {
        player_update(p, lv, NULL, &mash, dt);
        t += dt;
        for (int i = 0; i < p->event_count; i++)
            if (p->events[i].type == PEV_TRANSFORM) {
                assert(!swapped && p->events[i].shot == 1 && t == dt);
                swapped = 1;
            }
        assert(p->weapon == (swapped ? weapon : p->weapon) && p->y == y && p->z == z && p->vy == 0);
        assert(!p->change || (player_time_stop(p) && !player_vulnerable(p)));
        assert(!event(p, PEV_SHOT_FIRED) && !event(p, PEV_JUMP) && !event(p, PEV_TRAY_CURSOR) && t < 1);
    }
    assert(swapped && p->weapon == weapon && t >= duration - 1e-4f && t < duration + dt + 1e-4f);
    assert(p->vz == 0 && p->tray_time == 0 && !player_time_stop(p) && player_vulnerable(p));
}

static void form_change(void) {
    const float rates[3] = {30, 60, 120};
    for (int r = 0; r < 3; r++)
        for (int airborne = 0; airborne < 2; airborne++) {
            const float dt = 1.0f / rates[r];
            Player p;
            Level lv;
            fixture(&p, &lv, flat, 1, 0, airborne ? 500 : 0);
            player_set_weapons(&p, 1u << PLAYER_WEAPON_DYNA);
            p.vz = airborne ? 300 : 0;
            player_update(&p, &lv, NULL, &(PlayerInput){.form_apply = 1}, dt);
            assert(p.change == CHANGE_BEGIN && p.weapon == PLAYER_WEAPON_BUSTER && p.vz == 0 && p.z == (airborne ? 500 : 0));
            assert(event(&p, PEV_TRANSFORM) && event(&p, PEV_WEAPON_CHANGE) && p.events[1].shot == 0);
            change_through(&p, &lv, dt, PLAYER_WEAPON_DYNA);
            player_update(&p, &lv, NULL, &(PlayerInput){0}, dt);
            assert(airborne ? p.z < 500 && p.vz < 0 : p.grounded && p.z == 0);
            /* a respawn drops a change in progress */
            player_update(&p, &lv, NULL, &(PlayerInput){.form_apply = 1}, dt);
            assert(p.change == CHANGE_BEGIN);
            player_respawn(&p, &lv, 0);
            assert(!p.change && p.weapon == PLAYER_WEAPON_DYNA);
            player_free(&p);
        }
}

/* Pl03Pawn.StartChange: the code changes at once, ChangeBegining (0.2167 s) + ChangeRigidTime (0.05 s), then
   StartChangeEndAnim and ChangeEnding (0.0667 s). No bPlayersOnly, but SetHit(false) until EndChange. */
static void ray_code_change(void) {
    const float dt = 1.0f / 60.0f;
    Player p;
    Level lv;
    fixture(&p, &lv, flat, 1, 0, 500);
    player_set_character(&p, PLAYER_RAY);
    player_set_weapons(&p, 1u << PLAYER_WEAPON_DYNA);
    p.vz = 300;
    player_update(&p, &lv, NULL, &(PlayerInput){.form_apply = 1}, dt);
    assert(p.change == CHANGE_BEGIN && p.weapon == PLAYER_WEAPON_DYNA && p.vz == 0 && p.z == 500);
    assert(event(&p, PEV_TRANSFORM) && event(&p, PEV_WEAPON_CHANGE));
    float t = 0, ended = -1;
    while (p.change) {
        assert(!player_time_stop(&p) && !player_vulnerable(&p) && p.z == 500 && t < 1);
        player_update(&p, &lv, NULL, &(PlayerInput){0}, dt);
        t += dt;
        for (int i = 0; i < p.event_count; i++)
            if (p.events[i].type == PEV_TRANSFORM) {
                assert(p.events[i].shot == 1 && ended < 0);
                ended = t;
            }
    }
    assert(fabsf(ended - 0.26666667f) < dt + 1e-4f && fabsf(t - 0.33333334f) < dt + 1e-4f);
    assert(p.vz == 0 && player_vulnerable(&p));
    player_free(&p);
}

/* SwitchReserveSpecialWeapon / DecideSpecialWeapon and the HUD's UpdatePl01TransformWindow. */
static void form_tray(void) {
    Player p;
    Level lv;
    const PlayerInput select = {.form_select = 1}, back = {.form_select = -1}, apply = {.form_apply = 1}, none = {0};
    fixture(&p, &lv, flat, 1, 0, 0);
    FormTray tray;
    form_tray_reset(&tray, &p);
    step(&p, &lv, select, 1.0f / 60.0f);
    assert(p.tray_time == 0.0f && !player_has_event(&p, PEV_TRAY_OPEN));  /* nothing unlocked: no tray */
    step(&p, &lv, apply, 1.0f / 60.0f);
    assert(p.weapon == PLAYER_WEAPON_BUSTER);
    player_set_weapons(&p, 1u << PLAYER_WEAPON_PYRO | 1u << PLAYER_WEAPON_MIC | 1u << PLAYER_WEAPON_BRANDISH);
    int forms[PLAYER_WEAPON_COUNT];
    assert(player_forms(&p, forms) == 3 && forms[0] == PLAYER_WEAPON_PYRO && forms[2] == PLAYER_WEAPON_BRANDISH);

    step(&p, &lv, select, 1.0f / 60.0f);
    assert(player_has_event(&p, PEV_TRAY_OPEN) && p.tray_index == 0 && p.tray_time > 1.9f);
    form_tray_update(&tray, &p, 1.0f / 60.0f);
    assert(tray.displayed && tray.frame == TRAY_WIN_OPEN + 1);
    step(&p, &lv, select, 1.0f / 60.0f);
    step(&p, &lv, select, 1.0f / 60.0f);
    assert(player_has_event(&p, PEV_TRAY_CURSOR) && p.tray_index == 2 && p.weapon == PLAYER_WEAPON_BUSTER);
    step(&p, &lv, select, 1.0f / 60.0f);
    assert(p.tray_index == 0);
    step(&p, &lv, back, 1.0f / 60.0f);
    assert(p.tray_index == 2);
    form_tray_update(&tray, &p, 0.5f);
    assert(tray.displayed && tray.frame == TRAY_WIN_OPEN_END);
    step(&p, &lv, apply, 1.0f / 60.0f);
    assert(p.weapon == PLAYER_WEAPON_BUSTER && p.tray_time > 0.0f);
    change_through(&p, &lv, 1.0f / 60.0f, PLAYER_WEAPON_BRANDISH);
    assert(p.weapon == PLAYER_WEAPON_BRANDISH && p.tray_time == 0.0f && player_form(&p) == PLAYER_WEAPON_BRANDISH);
    form_tray_update(&tray, &p, 1.0f / 60.0f);
    assert(!tray.displayed && tray.frame == TRAY_TRANSFORM01 + 1);
    form_tray_update(&tray, &p, 1.0f);
    assert(tray.frame <= TRAY_NEUTRAL_END);

    /* the reserve is kept; applying the current form returns to Beck, without the tray open (transform02) */
    step(&p, &lv, apply, 1.0f / 60.0f);
    change_through(&p, &lv, 1.0f / 60.0f, PLAYER_WEAPON_BUSTER);
    assert(p.weapon == PLAYER_WEAPON_BUSTER && p.tray_index == 2);
    form_tray_update(&tray, &p, 1.0f / 60.0f);
    assert(!tray.displayed && tray.frame == TRAY_TRANSFORM02 + 1);
    form_tray_update(&tray, &p, 1.0f);

    /* WeaponTrayOpenTime: the tray closes 2 s after the last press; the next press only reopens it */
    step(&p, &lv, select, 1.0f / 60.0f);
    form_tray_update(&tray, &p, 1.0f / 60.0f);
    step(&p, &lv, none, 2.1f);
    assert(p.tray_time == 0.0f && p.tray_index == 2);
    form_tray_update(&tray, &p, 1.0f / 60.0f);
    assert(!tray.displayed && tray.frame == TRAY_WIN_CLOSE + 1);
    step(&p, &lv, select, 1.0f / 60.0f);
    assert(p.tray_index == 2 && player_has_event(&p, PEV_TRAY_OPEN));

    /* no selection while hurt; losing the reserve's form wraps it back to the first */
    p.hurt_time = 1;
    step(&p, &lv, select, 1.0f / 60.0f);
    assert(p.tray_index == 2);
    p.hurt_time = 0;
    player_set_weapons(&p, 1u << PLAYER_WEAPON_PYRO);
    step(&p, &lv, none, 1.0f / 60.0f);
    assert(p.tray_index == 0);
    player_free(&p);
}

static void mic_tackle(void) {
    Player player;
    Level level;
    fixture(&player, &level, flat, 1, 0, 0);
    player_set_weapons(&player, 1u << PLAYER_WEAPON_MIC);
    assert(player_select_weapon(&player, PLAYER_WEAPON_MIC));
    PlayerInput input = {.shoot_pressed = 1, .shoot_held = 1};
    player_update(&player, &level, NULL, &input, .05f);
    assert(player.attack.state == TACKLE_HERALD && player.y == 0);
    assert(player.weapon_energy[PLAYER_WEAPON_MIC] == 90 && !event(&player, PEV_SHOT_FIRED));
    input.shoot_pressed = 0;
    player_update(&player, &level, NULL, &input, .05f);
    /* the drive ramps up at AccelRate 2048 towards SPW04_TACKLE_SPEED */
    assert(player.attack.state == TACKLE_DRIVE && fabsf(player.vy - 102.4f) < .01f && fabsf(player.y - 5.12f) < .01f);
    float box[4];
    assert(player_attack_box(&player, box) && box[0] == 70 && fabsf(box[2] - 95.12f) < .01f);
    assert(player_attack_damage(&player) == 40 && !player.buster);
    player_hurt_combat(&player, 3, player.y + 100);
    assert(player.health == PLAYER_MAX_HEALTH);
    player_hurt_combat(&player, 3, player.y - 100);
    assert(player.health == PLAYER_MAX_HEALTH - 3);
    player.health = PLAYER_MAX_HEALTH;
    player.hurt_time = player.invincible = 0;
    player_update(&player, &level, NULL, &input, .2f);
    assert(fabsf(player.weapon_energy[PLAYER_WEAPON_MIC] - 89.4f) < .001f);
    input.shoot_held = 0;
    player_update(&player, &level, NULL, &input, .01f);
    assert(!player.attack.state && !player_attack_box(&player, box));
    player.weapon_energy[PLAYER_WEAPON_MIC] = 4;
    input.shoot_held = 1;
    player_update(&player, &level, NULL, &input, .01f);
    assert(!player.attack.state && player.weapon_energy[PLAYER_WEAPON_MIC] == 4);
    player.weapon_energy[PLAYER_WEAPON_MIC] = 100;
    player.xel_time[ACXEL_POWER] = 1;
    player_update(&player, &level, NULL, &input, .1f);
    assert(player.attack.state == TACKLE_DRIVE && player_attack_damage(&player) == 60);
    assert(player.weapon_energy[PLAYER_WEAPON_MIC] == 95);
    input.form_apply = 1;
    player_update(&player, &level, NULL, &input, .01f);
    assert(player.weapon == PLAYER_WEAPON_MIC && !player.attack.state);
    change_through(&player, &level, .01f, PLAYER_WEAPON_BUSTER);
    assert(player.weapon == PLAYER_WEAPON_BUSTER && !player.attack.state);
    assert(player.weapon_energy[PLAYER_WEAPON_MIC] == 95);
    assert(player_select_weapon(&player, PLAYER_WEAPON_MIC));
    player.weapon_energy[PLAYER_WEAPON_MIC] = .01f;
    player.attack.state = TACKLE_DRIVE;
    player.attack.time = .3f;
    input.form_apply = 0;
    player_update(&player, &level, NULL, &input, .01f);
    assert(!player.attack.state && player.weapon_energy[PLAYER_WEAPON_MIC] == 0);
    input.shoot_held = 0;
    player.energy_time = 3.99f;
    player_update(&player, &level, NULL, &input, .02f);
    assert(player.weapon_energy[PLAYER_WEAPON_MIC] == 10);  /* Spw04_Archetype WeaponEnergyAutoRecoveryValue */
    player_respawn(&player, &level, 0);
    assert(!player.attack.state && player.weapon_energy[PLAYER_WEAPON_MIC] == PLAYER_WEAPON_ENERGY);
    player.respawn_pending = 0;
    player.invincible = 1;
    player.attack.state = TACKLE_DRIVE;
    player.attack.front = 1;
    Enemies enemies;
    setup_enemy(&enemies, 80, EST_IDLE);
    enemies_update(&enemies, &player, &level, &player.grid, 0);
    assert(enemies.e[0].health == 40 && player.attack.enemy_hits[0] == 1);
    enemies_update(&enemies, &player, &level, &player.grid, 0);
    assert(enemies.e[0].health == 40);
    player.attack.enemy_hits[0] = 0;
    player.attack.powered = 1;
    enemies.e[0].y = 110;  /* ahead of the TackleFront (y + 80): blown on away from Beck */
    enemies_update(&enemies, &player, &level, &player.grid, 0);
    /* CheckBlow 2: the weakened Zk07 the tackle would finish goes flying (SetBlowStop), Beck hit-stops */
    assert(enemies.e[0].alive && enemies.e[0].blown && enemies.e[0].health == 40 && enemies.e[0].blow_lr == 1);
    assert(enemies.e[0].blow_damage == 84 && player.attack.hitstop == .2f && event(&player, PEV_MIC_BLOW));
    assert(player.weapon_rumble == RUMBLE_THUD);
    assert(!player_vulnerable(&player) && !player_attack_box(&player, box));
    {
        const float y0 = enemies.e[0].y, z0 = enemies.e[0].z;
        enemies_update(&enemies, &player, &level, &player.grid, .1f);
        const float dy = enemies.e[0].y - y0, dz = enemies.e[0].z - z0;
        assert(enemies.e[0].alive && dy > 150 && fabsf(dy - dz) < .01f && enemies.e[0].blow_angle > 0);
        for (int frame = 0; frame < 20 && enemies.e[0].alive; frame++)
            enemies_update(&enemies, &player, &level, &player.grid, .05f);
        assert(!enemies.e[0].alive);  /* KilledBy after BlowLifeSpan */
    }
    player_free(&player);
    const float wall[][4] = {{-2000, 0, 2000, 0}, {100, 0, 100, 2000}};
    for (int airborne = 0; airborne < 2; airborne++) {
        fixture(&player, &level, wall, 2, 0, airborne ? 500 : 0);
        player_set_weapons(&player, 1u << PLAYER_WEAPON_MIC);
        assert(player_select_weapon(&player, PLAYER_WEAPON_MIC));
        /* in the air the tackle doesn't drive: only momentum it already had carries Beck into the wall */
        if (airborne) {
            player.vy = 1400;
            player.attack.state = TACKLE_DRIVE;
            player.attack.time = .2f;
        }
        input = (PlayerInput){.shoot_held = 1, .jump_held = 1};
        for (int frame = 0; frame < 40 && player.attack.state != TACKLE_BUMP; frame++)
            player_update(&player, &level, NULL, &input, .025f);
        assert(player.attack.state == TACKLE_BUMP && !player.grounded);
        assert(!player_select_weapon(&player, PLAYER_WEAPON_BUSTER));
        assert(fabsf(player.vy + (airborne ? 715 : 550)) < .001f);
        assert(player.vz == (airborne ? 0 : 900));
        assert(!player_attack_box(&player, box) && player.health == PLAYER_MAX_HEALTH);
        const float rebound_y = player.y;
        input = (PlayerInput){.move = 1, .jump_pressed = 1, .form_apply = 1};
        player_update(&player, &level, NULL, &input, .1f);
        assert(player.attack.state == TACKLE_BUMP && player.y < rebound_y);
        assert(player.weapon == PLAYER_WEAPON_MIC && player.vy < -230 && player.vy > (airborne ? -715 : -550));
        player_update(&player, &level, NULL, &(PlayerInput){0}, .4f);
        /* control returns; without input the rebound speed fades (air control) or brakes (ground) */
        assert(!player.attack.state && fabsf(player.vy) < (airborne ? 715 : 550) * .25f);
        player_free(&player);
    }
}

static void mic_turn(void) {
    const float floor[][4] = {{-10000, 0, 10000, 0}};
    const float steps[] = {1.0f / 30.0f, 1.0f / 60.0f, 1.0f / 120.0f};
    for (unsigned rate = 0; rate < sizeof(steps) / sizeof(steps[0]); rate++) {
        for (int fast = 0; fast < 2; fast++) {
            Player player;
            Level level;
            fixture(&player, &level, floor, 1, 0, 0);
            player_set_weapons(&player, 1u << PLAYER_WEAPON_MIC);
            assert(player_select_weapon(&player, PLAYER_WEAPON_MIC));
            PlayerInput input = {.shoot_held = 1};
            for (float elapsed = 0; elapsed < (fast ? 0.85f : 0.1f); elapsed += steps[rate])
                player_update(&player, &level, NULL, &input, steps[rate]);
            input.move = -1;
            float elapsed = 0;
            int spins = 0, second = 0;
            do {
                player_update(&player, &level, NULL, &input, steps[rate]);
                elapsed += steps[rate];
                assert(player.attack.state == TACKLE_DRIVE);
                assert(player.attack.turn_fast == fast);
                if (player.attack.turn == 1) assert(player.facing == 1);
                else assert(player.facing == -1);
                second |= player.attack.turn == 2;
                spins += event(&player, PEV_MIC_SPIN);
                assert(elapsed < 0.6f);
            } while (player.attack.turn);
            const float duration = fast ? 0.46666667f : 0.38333333f;
            assert(elapsed >= duration - 1e-5f && elapsed < duration + steps[rate] + 1e-5f);
            assert(second && spins == fast && player.facing == -1);
            assert(fabsf(player.weapon_energy[PLAYER_WEAPON_MIC] -
                         (90.0f - 6.0f * (player.attack.time - 0.2f))) < 0.001f);
            input.move = 1;
            player_update(&player, &level, NULL, &input, steps[rate]);
            assert(player.attack.turn == 1);
            input.shoot_held = 0;
            player_update(&player, &level, NULL, &input, steps[rate]);
            assert(!player.attack.state && !player.attack.turn);
            player_free(&player);
        }
    }
}

/* The forms' ProjectileFire spawn points (GetShellStartLocation): Location + 17 up and 100 ahead on the plane; Dynatron
   reads them before setting SpawnRotation, so its bits start without the forward offset. The original-game traces
   sampled each shell one tick after its spawn (about 20 units on at 1200 / s, 39 at 2400 / s). */
static void form_shot_origins(void) {
    static const int forms[] = {PLAYER_WEAPON_CRYO, PLAYER_WEAPON_DYNA, PLAYER_WEAPON_BATTALION, PLAYER_WEAPON_COUNTERSHADE};
    for (unsigned k = 0; k < sizeof(forms) / sizeof(forms[0]); k++)
        for (int facing = -1; facing <= 1; facing += 2) {
            Player player;
            Level level;
            fixture(&player, &level, flat, 1, 0, 0);
            player.facing = facing;
            player_set_weapons(&player, ~0u);
            assert(player_select_weapon(&player, forms[k]));
            const PlayerInput input = {.shoot_pressed = 1, .shoot_held = 1};
            player_update(&player, &level, NULL, &input, .001f);
            int fired = 0;
            for (int i = 0; i < PLAYER_MAX_SHOTS; i++) {
                const Shot *s = &player.shots[i];
                if (!s->active) continue;
                const float ahead = forms[k] == PLAYER_WEAPON_DYNA ? 0.0f : 100.0f * (float)facing;
                assert(s->pos[0] == level.plane_x && fabsf(s->previous_y - (player.y + ahead)) < 2.0f);
                assert(fabsf(s->previous_z - (player.z + 64 + 17)) < .01f);
                fired++;
            }
            assert(fired == (forms[k] == PLAYER_WEAPON_DYNA ? 5 : 1));
            player_free(&player);
        }
}

/* MN9Spw04Pawn's tackle volumes and guards (TackleFront / TackleBottom / TackleBack), the blow from below with
   StartStamp, and the blown enemy's MN9Shell_Spw04Blowed striking another enemy. */
static void mic_volumes(void) {
    Player player;
    Level level;
    float boxes[3][4];
    int dirs[3];
    fixture(&player, &level, flat, 1, 0, 0);
    player_set_weapons(&player, 1u << PLAYER_WEAPON_MIC);
    assert(player_select_weapon(&player, PLAYER_WEAPON_MIC));
    PlayerInput input = {.shoot_held = 1};
    for (int frame = 0; frame < 10; frame++) player_update(&player, &level, NULL, &input, .02f);
    assert(player.attack.state == TACKLE_DRIVE && player.attack.front && !player.attack.bottom);
    assert(player_attack_boxes(&player, boxes, dirs) == 1 && dirs[0] == 0);
    /* in the air: the front stays, a bottom volume once falling; it guards against hits from below */
    player.grounded = 0;
    player.z = player.previous_z = 300;
    player.vz = -10;
    player_update(&player, &level, NULL, &input, .001f);
    assert(player.attack.front && player.attack.bottom);
    assert(player_attack_boxes(&player, boxes, dirs) == 2 && dirs[1] == 1);
    assert(boxes[1][1] < player.z && boxes[1][3] < player.z + 64);
    player_hurt_combat_at(&player, 3, player.y - 50, player.z + 10);
    assert(player.health == PLAYER_MAX_HEALTH);
    player_hurt_combat_at(&player, 3, player.y - 50, player.z + 100);
    assert(player.health == PLAYER_MAX_HEALTH - 3);
    player.health = PLAYER_MAX_HEALTH;
    player.hurt_time = player.invincible = 0;
    /* a blow from below: the hit stop, then StartStamp (JumpHeight with the jump held, 800 without) */
    for (int held = 0; held < 2; held++) {
        player.attack.state = TACKLE_DRIVE;
        player.attack.hitstop = 0;
        player.attack.bottom = 1;
        player.vz = -300;
        player_tackle_blow(&player, 1, player.y, player.z - 30);
        assert(player.attack.hitstop > 0 && !player.attack.bottom && event(&player, PEV_MIC_BLOW));
        input.jump_held = held;
        player_update(&player, &level, NULL, &input, .1999f);
        assert(player.vz == 0 && player.vy == 0 && player.attack.hitstop > 0);
        player_update(&player, &level, NULL, &input, .002f);
        assert(player.attack.hitstop == 0 && player.vz > (held ? 1300 : 700) && player.vz <= (held ? 1400 : 800));
    }
    input.jump_held = 0;
    player_free(&player);
    /* a top-speed turn adds TackleBack where the turn began heading */
    fixture(&player, &level, flat, 1, 0, 0);
    player_set_weapons(&player, 1u << PLAYER_WEAPON_MIC);
    assert(player_select_weapon(&player, PLAYER_WEAPON_MIC));
    for (float t = 0; t < .85f; t += .02f) player_update(&player, &level, NULL, &input, .02f);
    input.move = -1;
    player_update(&player, &level, NULL, &input, .02f);
    assert(player.attack.turn && player.attack.turn_fast && player.attack.turn_dir == 1);
    assert(player_attack_boxes(&player, boxes, dirs) == 2);
    assert(boxes[1][0] < player.y - 80 && boxes[1][2] < player.y - 60 && boxes[0][2] > player.y + 80);
    player_free(&player);
    /* the blown enemy's shell strikes the next one once */
    fixture(&player, &level, flat, 1, 0, 0);
    Enemies enemies = {0};
    enemies.models[ENEMY_ZK07] = &dummy;
    enemies.count = 2;
    for (int k = 0; k < 2; k++)
        enemies.e[k] = (Enemy){.type=ENEMY_ZK07, .alive=1, .active=1, .health=80, .y=500 + 100 * k, .z=600,
                               .spawn_y=500 + 100 * k, .spawn_z=600, .facing=-1, .anim=EA_STAY, .spawned=1};
    enemies.e[0].blown = 1;
    enemies.e[0].blow_lr = 1;
    enemies.e[0].blow_damage = 56;
    enemies.e[0].blow_hits[0] = 1;
    enemies_update(&enemies, &player, &level, &player.grid, .02f);
    assert(enemies.e[1].health == 24 && (enemies.e[0].blow_hits[0] & 2));
    enemies_update(&enemies, &player, &level, &player.grid, .02f);
    assert(enemies.e[1].health == 24);
    player_free(&player);
}

static void rumble_priority(void) {
    GameRumble state = {0};
    GameRumbleCue cue = RUMBLE_NONE;
    game_rumble_offer(&cue, RUMBLE_THUD);
    game_rumble_offer(&cue, RUMBLE_TICK);
    assert(cue == RUMBLE_THUD && game_rumble_begin(&state, cue, 0).ms == 125);
    assert(game_rumble_begin(&state, RUMBLE_LIGHT, 1000).ms == 0);
    assert(game_rumble_begin(&state, RUMBLE_DAMAGE, 1000).ms == 500);
    assert(game_rumble_begin(&state, RUMBLE_HEAVY, 500000).ms == 0);
    assert(game_rumble_begin(&state, RUMBLE_TICK, 501000).ms == 45);
}

int main(int argc, char **argv) {
    rumble_priority();
    mic_turn();
    mic_volumes();
    form_shot_origins();
    weapon_selection();
    special_weapons();
    pyro_charge_knockback();
    unlimited_ammo();
    form_tray();
    form_change();
    ray_code_change();
    ray_aviator_targeting();
    ray_aviator_stick_targets();
    weapon_combat();
    ray_cryo_rebound_exclusions();
    ray_cryo_cluster_contacts();
    ricochet_targeting();
    mic_tackle();
    highway_platforms();
    conveyors();
    drop(); solid_drop_denied(); platform_edges_and_jump(); ladder_ceiling(); ladder_through_board(); ladder_overhang(); turbines(); reset(); death_hazards(); noclip(); damage_cheats(); ledges(); slippery_ledges(); hooks(); wall_traps(); ladder_jump(); bullets(); combat(); xel_combat(); manual_fire(); repeated_air_dashes();
    ray_opening_zk24();
    dash_and_jump(); action_shift(); jagged_walls();
    puts("gameplay regression tests passed");
    if (argc > 1) {
        Level lv; Player p; char error[256];
        assert(level_load(&lv, argv[1], error, sizeof(error)) == 0);
        /* Starting floor and previously misclassified truck scenery must never drop. */
        for(int location=0;location<2;location++) {
            player_init(&p,&lv,NULL,0);
            if(location){p.y=6344;p.z=384;}
            const float minimum=p.z-2;
            for(int f=0;f<180;f++) {
                PlayerInput in={.climb=-1,.jump_pressed=f%30==10};
                player_update(&p,&lv,NULL,&in,1.0f/60);
                assert(p.drop_time==0 && p.z>=minimum);
            }
            player_free(&p);
        }
        /* Both trucks of the first area: walk against the rear, jump, end up on top. */
        const float trucks[][2] = {{5300, 300}, {7900, 380}};
        for (int t = 0; t < 2; t++) {
            player_init(&p,&lv,NULL,0);
            p.respawn_pending=0; p.y=trucks[t][0]; p.z=0;
            wall_jump(&p,&lv);
            printf("truck %d: y %.2f z %.2f\n",t,p.y,p.z);
            assert(p.z>trucks[t][1]);
            player_free(&p);
        }
        /* The rear hinge on this truck must not hold Beck beside its blocking wall. */
        for (int rate = 30; rate <= 120; rate *= 2) {
            player_init(&p, &lv, NULL, 0);
            p.respawn_pending = 0;
            p.y = 8069;
            p.z = 160;
            p.vy = p.vz = 0;
            p.grounded = 0;
            for (int f = 0; f < rate * 2; f++)
                player_update(&p, &lv, NULL, &(PlayerInput){0}, 1.0f / rate);
            printf("truck hinge at %d Hz: z %.2f\n", rate, p.z);
            assert(p.grounded && fabsf(p.z) < .1f);
            player_free(&p);
        }
        /* Keep the cargo roofs of all four placements solid, including the mirrored trucks. */
        const float cargo[][2] = {{5840, 0}, {8625, 1}, {14744, 392}, {25264, 0}};
        for (unsigned t = 0; t < sizeof(cargo) / sizeof(cargo[0]); t++) {
            player_init(&p, &lv, NULL, 0);
            p.respawn_pending = 0;
            p.y = cargo[t][0];
            p.z = cargo[t][1] + 600;
            p.vy = p.vz = 0;
            p.grounded = 0;
            for (int f = 0; f < 120; f++)
                player_update(&p, &lv, NULL, &(PlayerInput){0}, 1.0f / 60);
            assert(p.grounded && p.z > cargo[t][1] + 350 && p.z < cargo[t][1] + 410);
            player_free(&p);
        }
        /* Shaft by Trigger_13 (HoldCliff01): two recessed ledges without room to climb, then the platform on the left. */
        player_init(&p,&lv,NULL,0);
        p.respawn_pending=0; p.y=57120; p.z=-500;
        hop(&p,&lv,0,0,60);
        const float recess[2]={-201,55};
        for(int k=0;k<2;k++) {
            hop(&p,&lv,1,90,90);
            printf("shaft ledge %d: hang %d at z %.1f\n",k,p.hang,p.ledge_z);
            assert(p.hang==HANG_HOLD && fabsf(p.ledge_z-recess[k])<10);
        }
        hop(&p,&lv,-1,90,120);
        printf("shaft exit: y %.1f z %.1f\n",p.y,p.z);
        assert(p.grounded && p.y<56900 && fabsf(p.z-64)<1);
        player_free(&p);
        /* The box at y 17600 (screenshots/grab-box): a short hop grabs its edge, holding on climbs up. */
        player_init(&p,&lv,NULL,0);
        p.respawn_pending=0; p.y=17400; p.z=390;
        hop(&p,&lv,1,0,60);
        hop(&p,&lv,1,6,70);
        printf("box: y %.1f z %.1f\n",p.y,p.z);
        assert(p.grounded && p.z>570 && p.y<17900);
        player_free(&p);
        if(lv.platform_count) {
            assert(lv.platform_count==3);
            /* Upper/lower marked boards, away from the ladder at the first board. */
            for(uint32_t i=1;i<lv.platform_count;i++) {
                const float *b=lv.platforms[i];
                player_init(&p,&lv,NULL,0);p.y=(b[0]+b[2])*0.5f;p.z=b[3];
                PlayerInput idle={0};
                for(int f=0;f<5;f++)player_update(&p,&lv,NULL,&idle,1.0f/60);
                printf("platform %u support %.3f expected %.3f\n",i,p.z,b[3]);
                PlayerInput in={.climb=-1,.jump_pressed=1};
                player_update(&p,&lv,NULL,&in,1.0f/60);
                assert(p.drop_time>0 && !p.grounded);
                for(int f=0;f<45;f++)player_update(&p,&lv,NULL,&idle,1.0f/60);
                assert(p.z<b[1] && p.drop_time==0);
                float peak=p.z;
                for(int f=0;f<90;f++) {
                    PlayerInput jump={.jump_pressed=f==0,.jump_held=f<60};
                    player_update(&p,&lv,NULL,&jump,1.0f/60);
                    peak=fmaxf(peak,p.z);
                }
                printf("platform %u return peak %.2f, landed %.2f\n",i,peak,p.z);
                if(i==1) assert(peak>b[3] && p.grounded && fabsf(p.z-b[3])<1);
                else assert(p.grounded && b[3]-p.z>600 && peak<b[1]);
                player_free(&p);
            }
        }
        player_init(&p,&lv,NULL,0);
        p.respawn_pending=0;p.y=56704;p.z=64;
        int climbed=0;
        for(int f=0;f<360;f++) {
            PlayerInput climb={.climb=1,.jump_pressed=f==0,.jump_held=f<60};
            player_update(&p,&lv,NULL,&climb,1.0f/60);
            climbed|=p.ladder>=0;
            const float roof=collide_up(&p.grid,&lv,p.y,p.z+1,p.z+128);
            assert(!COLLIDE_HIT_CEILING(roof));
        }
        printf("lab ladder exit: y %.2f z %.2f ladder %d grounded %d\n",p.y,p.z,p.ladder,p.grounded);
        assert(climbed && p.z>700);
        PlayerInput leave={.climb=-1,.jump_pressed=1};
        player_update(&p,&lv,NULL,&leave,1.0f/60);
        assert(p.ladder<0);
        player_free(&p);
        puts("Tutorial solid-floor and marked-platform regressions passed");
        level_free(&lv);
    }
    return 0;
}