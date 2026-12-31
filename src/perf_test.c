#include "perf_test.h"

const PerfTestZone PERF_TEST_HUB_ZONES[] = {
    {"call_idle", PERF_TEST_HUB, 0, 0, PERF_HUB_CALL, 12},
    {"map_idle", PERF_TEST_HUB, 0, 0, PERF_HUB_MAP, 12},
    {"white_idle", PERF_TEST_HUB, 0, 0, PERF_HUB_WHITE, 12},
    {"cards_idle", PERF_TEST_HUB, 0, 0, PERF_HUB_CARDS, 12},
    {"hub_pan", PERF_TEST_HUB, 0, 0, PERF_HUB_PAN, 6},
    {"cards_scroll", PERF_TEST_HUB, 0, 0, PERF_HUB_SCROLL, 6},
    {"cards_rapid", PERF_TEST_HUB, 0, 0, PERF_HUB_RAPID, 6},
    {"card_actions", PERF_TEST_HUB, 0, 0, PERF_HUB_ACTIONS, 6},
};

/* City heat zones from the 2026-10-25 trace and the user's bloom play report (2026-10-30): the start fires (y 4090),
   buster fire at y 10804, the street fights at y 19400-19700, 22412 (Zk07 shots) and 29000-33200, forced battle 2
   (placed on its trigger, MN9HostPlayerTrigger_7) and the street behind it, the Zk01 shield enemy at y 51888, the
   walk to the boss room, the Bs10 fight (placed on its trigger) and its finisher tunnel. */
const PerfTestZone PERF_TEST_CITY[] = {
    /* user 2026-11-03: shots flying right from y 3086 drop to 48 fps with bloom, 60 without */
    {"stand_3086", PERF_TEST_PLACE, 3086.0f, 0.0f, 0, 0},
    {"fire_3086", PERF_TEST_PLACE, 3086.0f, 0.0f, PERF_PLACE_FIRE, 0},
    {"start_4090", PERF_TEST_PLACE, 4090.0f, 0.0f, 0, 0},
    {"impact_5100", PERF_TEST_PLACE, 5100.0f, 0.0f, PERF_PLACE_FIRE, 0},  /* shots hit the truck at once */
    {"shoot_10804", PERF_TEST_PLACE, 10804.0f, 384.0f, PERF_PLACE_FIRE, 0},
    {"street_19550", PERF_TEST_PLACE, 19550.0f, 384.0f, 0, 0}, {"street_22412", PERF_TEST_PLACE, 22412.0f, 0.0f, 0, 0},
    /* user 2026-11-10: enemy explosions and the flying enemies' shots drop to 30-40 fps */
    {"flyers_19550", PERF_TEST_PLACE, 19550.0f, 384.0f, PERF_PLACE_FLYERS, 0},
    {"kill_19550", PERF_TEST_PLACE, 19550.0f, 384.0f, PERF_PLACE_KILL, 0},
    /* user 2026-11-11: the three road collapses (Bs10's missiles) drop to 40 fps; each restarted with Beck where the
       user stood, held PERF_ROAD_HOLD s in (the road breaks at 3.99 s) */
    {"road0_18791", PERF_TEST_SCENE, 18791.0f, 384.0f, PERF_SCENE_CITY_ROAD0, PERF_ROAD_HOLD},
    {"street_31000", PERF_TEST_PLACE, 31000.0f, 384.0f, 0, 0},
    {"road1_29063", PERF_TEST_SCENE, 29063.0f, 384.0f, PERF_SCENE_CITY_ROAD1, PERF_ROAD_HOLD},
    {"road2_32630", PERF_TEST_SCENE, 32630.0f, 384.0f, PERF_SCENE_CITY_ROAD2, PERF_ROAD_HOLD},
    {"battle2", PERF_TEST_PLACE, 40480.0f, 400.0f, 0, 0},
    {"street_41584", PERF_TEST_PLACE, 41584.0f, 384.0f, 0, 0}, {"shield_51655", PERF_TEST_PLACE, 51655.0f, 385.0f, 0, 0},
    {"shoot_51655", PERF_TEST_PLACE, 51655.0f, 385.0f, PERF_PLACE_FIRE, 0},
    {"approach", PERF_TEST_PLACE, 60400.0f, 450.0f, 0, 0},
    {"arena", PERF_TEST_BOSS, 62971.0f, 450.0f, 0, 0},          {"tunnel", PERF_TEST_FINISH, 0.0f, 0.0f, 0, 0},
};

/* Military Base: the start corridor and the user's enemy shots at y 11037 (2026-11-03: 44 fps with bloom). */
const PerfTestZone PERF_TEST_MIB[] = {
    {"start_935", PERF_TEST_PLACE, 935.0f, 3.0f, 0, 0},
    {"enemy_11037", PERF_TEST_PLACE, 11037.0f, 192.0f, 0, 0},
    {"fire_11037", PERF_TEST_PLACE, 11037.0f, 192.0f, PERF_PLACE_FIRE, 0},
    {"conveyors_63760", PERF_TEST_LIVE, 63760, 0, PERF_LIVE_MIB_CONVEYORS, 12},
    {"conveyors_overlay_63760", PERF_TEST_LIVE, 63760, 0, PERF_LIVE_MIB_OVERLAY, 12},
    {"checkpoint_restart", PERF_TEST_LIVE, 935, 3, PERF_LIVE_RESTART, 8},
    {"battalion_main_gun", PERF_TEST_LIVE, 96082.2188f, -10, PERF_LIVE_BATTALION, 20},
};

/* Radio Tower heat zones from the 2026-10-26 trace (everything else at 60): the middle boss's carrier ride (1000-1250
   draws of tower lattice, 40-55 fps; held 33 s into the ascent, z ~24000), its after-event on the handoff deck (1450
   draws, 52 fps) and the event's crash fire (gpu_wait 11 ms, 41 fps; held 2 s after the crash). */
const PerfTestZone PERF_TEST_RADIO_TOWER[] = {
    {"carrier", PERF_TEST_SCENE, 0, 0, PERF_SCENE_RT_CARRIER, 33.0f},
    {"fight", PERF_TEST_SCENE, 0, 0, PERF_SCENE_RT_FIGHT, 33.0f},  /* the same hold, all nine damage plumes */
    {"event", PERF_TEST_SCENE, 0, 0, PERF_SCENE_RT_EVENT, 8.0f},
    {"fire", PERF_TEST_SCENE, 0, 0, PERF_SCENE_RT_FIRE, 2.0f},
    {"aviator_sweep_kamikaze", PERF_TEST_LIVE, 0, 0, PERF_LIVE_AVIATOR, 35},
};

/* Oil Refinery heat zones from the 2026-10-26 baseline: the pipe deck fight at y 36000-37200 (47-57 fps), the deck at
   y 54800 (45 fps), Pyrogen's card (26 fps for its whole 5 s) and the fight; placed on the arena floor after the
   playable drop from the rim. */
const PerfTestZone PERF_TEST_OIL[] = {
    {"deck_36400", PERF_TEST_PLACE, 36400.0f, 1664.0f, 0, 0}, {"deck_54800", PERF_TEST_PLACE, 54828.0f, 1920.0f, 0, 0},
    {"card", PERF_TEST_BOSS, 78618.05f, 768.0f, PERF_BOSS_CARD, 0},
    {"fight", PERF_TEST_BOSS, 78618.05f, 768.0f, PERF_BOSS_FIGHT, 0},
    {"finish", PERF_TEST_FINISH, 0.0f, 0.0f, 0, 0},
};

/* Power Plant heat zones from the 2026-10-29 manual run with bloom (gpu_wait ~6 ms wherever it dropped; 60 at y 22000-
   27000, 42000-50000 and 54000-59000): the stairs hall at y 20700 (30 fps), the corridors at 29900 and 41200 (39-41,
   effect buffer full at 41000), the bridge at 52600 (124k triangles, 52), the pipe rooms at 61500 / 64400 (41-43), the
   generator room floor at 70700 (33-46 for 40 s, effect buffer full) and its old 72500 spot, the ledge at 74300, the
   climb at 77200 and the top at 78400 (37-47), the shaft platform (40), Dynatron's intro and fight (placed on the arena
   entry) and the kill room (41). Heights: where the run stood, as the build's player_settle leaves Beck. The fire_
   zones repeat two of them with Beck shooting (2026-10-29: the buster's and shield enemies' shot lights cost ~8 fps). */
const PerfTestZone PERF_TEST_POWER_PLANT[] = {
    {"shield_15835", PERF_TEST_PLACE, 15835.0f, 512.0f, 0, 0},  /* user 2026-11-03: Zk01 bursts, 40 fps */
    {"hall_20700", PERF_TEST_PLACE, 20686.0f, 688.0f, 0, 0},     {"corridor_29900", PERF_TEST_PLACE, 29936.0f, -192.0f, 0, 0},
    {"fire_29900", PERF_TEST_PLACE, 29936.0f, -192.0f, PERF_PLACE_FIRE, 0},
    {"corridor_41200", PERF_TEST_PLACE, 41239.0f, -192.0f, 0, 0}, {"bridge_52600", PERF_TEST_PLACE, 52645.0f, 832.0f, 0, 0},
    {"pipes_61500", PERF_TEST_PLACE, 61539.0f, 704.0f, 0, 0},    {"pipes_64400", PERF_TEST_PLACE, 64444.0f, 320.0f, 0, 0},
    [PERF_POWER_PLANT_GENERATOR] = {"generator_70700", PERF_TEST_PLACE, 70709.0f, 384.0f, PERF_PLACE_STAND, 0},
    {"fire_70700", PERF_TEST_PLACE, 70709.0f, 384.0f, PERF_PLACE_FIRE, 0},
    {"generator", PERF_TEST_PLACE, 72500.0f, -192.0f, 0, 0},
    {"ledge_74300", PERF_TEST_PLACE, 74327.0f, 1150.0f, 0, 0},   {"climb_77200", PERF_TEST_PLACE, 77158.0f, 1792.0f, 0, 0},
    {"top_78400", PERF_TEST_PLACE, 78399.0f, 4736.0f, 0, 0},     {"shaft", PERF_TEST_PLACE, 79576.0f, 1407.0f, 0, 0},
    {"intro", PERF_TEST_BOSS, 87042.0f, 5824.0f, PERF_BOSS_INTRO, 0},
    {"fight", PERF_TEST_BOSS, 87042.0f, 5824.0f, PERF_BOSS_FIGHT, 0},
    {"finish", PERF_TEST_FINISH, 0.0f, 0.0f, 0, 0},
};

/* Mine: the reported missing patrol-drill electricity (2026-11-16), held beside the pipe gap with effects running.
   Heat zones from the 2026-10-27 baseline (60 elsewhere): Battalion's help at the last drill (y 37900-38300,
   30-45 ms frames, effect buffer full; the scene starts just before the main gun stops the drill, Beck at y 37950, and
   everything incl. effects freezes .1 s after the shot at the drill / at the rocks, the shell in flight), the fight
   and the kill room after it (the baseline's 48-54 fps with the boss dead). */
const PerfTestZone PERF_TEST_MINE[] = {
    {"drill_electric_22560", PERF_TEST_SCENE, 22560.0f, 9528.0f, PERF_SCENE_MINE_ELECTRIC, 2.3f},
    {"zk20_weak_23008", PERF_TEST_SCENE, 23008.0f, 6528.0f, PERF_SCENE_MINE_WEAK, 0},
    {"drill_budget_21570", PERF_TEST_SCENE, 21570.0f, 6784.0f, PERF_SCENE_MINE_BUDGET, 16.0f},
    {"patrol_drill", PERF_TEST_SCENE, 23428.0f, 7680.0f, PERF_SCENE_MINE_PATROLS, 6.5f},
    {"help_drill", PERF_TEST_SCENE, 37950.0f, 576.0f, PERF_SCENE_MINE_DRILL, .1f},
    {"help_rocks", PERF_TEST_SCENE, 37950.0f, 576.0f, PERF_SCENE_MINE_ROCKS, .1f},
    {"fight", PERF_TEST_BOSS, 42991.0f, 600.0f, PERF_BOSS_FIGHT, 0},
    {"finish", PERF_TEST_FINISH, 0.0f, 0.0f, 0, 0},
};

/* Water Works: the enemies firing at y 7805 (big drops even without bloom, 2026-10-29); Cryosphere's fight, placed in
   its trigger (water_works.h wwb_boss_trigger: y 54856 +-195, z -3041 +-566), and the kill room. */
const PerfTestZone PERF_TEST_WATER_WORKS[] = {
    {"enemies_7805", PERF_TEST_PLACE, 7805.0f, -2241.0f, 0, 0},
    {"zk14_ice_37377", PERF_TEST_LIVE, PERF_WWB_ZK14_Y + 240, PERF_WWB_ZK14_Z, PERF_LIVE_WWB_ZK14, 8},
    {"fight", PERF_TEST_BOSS, 55000.0f, -3328.0f, PERF_BOSS_FIGHT, 0},
    {"finish", PERF_TEST_FINISH, 0.0f, 0.0f, 0, 0},
};

/* Highway: the restart points on the road, in the tunnel and at the sunset (regular stutters with bloom, 2026-10-29),
   Brandish's fight, placed on the boss trigger, and the kill room after it (46-50 fps with the boss dead). */
const PerfTestZone PERF_TEST_HIGHWAY[] = {
    {"road_23658", PERF_TEST_PLACE, 23658.0f, 128.0f, 0, 0},   {"tunnel_33598", PERF_TEST_PLACE, 33598.0f, 576.0f, 0, 0},
    {"tunnel_46554", PERF_TEST_PLACE, 46554.0f, 128.0f, 0, 0}, {"sunset_51738", PERF_TEST_PLACE, 51738.0f, 576.0f, 0, 0},
    {"fight", PERF_TEST_BOSS, 79811.0f, 127.0f, PERF_BOSS_FIGHT, 0},
    {"finish", PERF_TEST_FINISH, 0.0f, 0.0f, 0, 0},
};

/* Prison: enter through the top-floor boss trigger, not the captured shaft floor (z -4064). K9's start scene
   requires z > 0 and takes the player down to the live fight before measurements begin. */
const PerfTestZone PERF_TEST_PRISON[] = {
    {"fight", PERF_TEST_BOSS, 34366.76f, 640.0f, PERF_BOSS_FIGHT, 0},
};

const PerfTestZone PERF_TEST_FACTORY[] = {
    {"bs12_visual", PERF_TEST_SCENE, 0, 0, PERF_SCENE_FACTORY_VISUAL, 0},
    {"bs12_bloom", PERF_TEST_SCENE, 0, 0, PERF_SCENE_FACTORY_BENCH, 0},
    {"bs12_card", PERF_TEST_SCENE, 0, 0, PERF_SCENE_FACTORY_CARD, 0},
};
const PerfTestZone PERF_TEST_FACTORY_BG[] = {
    {"bs12_background", PERF_TEST_SCENE, 0, 0, PERF_SCENE_FACTORY_BG, 0},
};

const PerfTestZone PERF_TEST_RAY[] = {
    {"ray_mb2_ripple", PERF_TEST_LIVE, 38136.54f, 0, PERF_LIVE_RAY_MB2_RIPPLE, 8},
    {"ray_mb2_reflection", PERF_TEST_LIVE, 38136.54f, 0, PERF_LIVE_RAY_MB2_REFLECTION, 8},
    {"ray_mb2_stock_copy", PERF_TEST_LIVE, 38136.54f, 0, PERF_LIVE_RAY_MB2_STOCK_COPY, 2},
    {"ray_mb2_stock_no_depth", PERF_TEST_LIVE, 38136.54f, 0, PERF_LIVE_RAY_MB2_STOCK_NO_DEPTH, 2},
};

/* Replay from the final encounter trigger so every rendering comparison starts with the same boss RNG. */
const PerfTestZone PERF_TEST_RAY_EX[] = {
    {"ray_ex_stock",        PERF_TEST_LIVE, 59779.16f, 1114.58f, PERF_LIVE_RAY_EX_STOCK,   0},
    {"ray_ex_stills",       PERF_TEST_LIVE, 59779.16f, 1114.58f, PERF_LIVE_RAY_EX_STILLS,  0},
    {"ray_ex_no_dash",      PERF_TEST_LIVE, 59779.16f, 1114.58f, PERF_LIVE_RAY_EX_NO_DASH, 0},
    {"ray_ex_stills_no_dash", PERF_TEST_LIVE, 59779.16f, 1114.58f, PERF_LIVE_RAY_EX_BOTH,   0},
};

const PerfTestZone PERF_TEST_RAY_LASER[] = {
    {"ray_laser_mb2_base",       PERF_TEST_LIVE, 38136.54f,    0,     PERF_LIVE_RAY_LASER_MB2_BASE, 0},
    {"ray_laser_mb2_shell",      PERF_TEST_LIVE, 38136.54f,    0,     PERF_LIVE_RAY_LASER_MB2_SHELL, 0},
    {"ray_laser_mb2_reflection", PERF_TEST_LIVE, 38136.54f,    0,     PERF_LIVE_RAY_LASER_MB2_REFLECTION, 0},
    {"ray_laser_mb2_both",       PERF_TEST_LIVE, 38136.54f,    0,     PERF_LIVE_RAY_LASER_MB2_BOTH, 0},
    {"ray_laser_final_base",     PERF_TEST_LIVE, 59779.16f, 1114.58f, PERF_LIVE_RAY_LASER_FINAL_BASE, 0},
    {"ray_laser_final_shell",    PERF_TEST_LIVE, 59779.16f, 1114.58f, PERF_LIVE_RAY_LASER_FINAL_SHELL, 0},
};

const PerfTestZone PERF_TEST_RAY_LASER_RESOLUTION[] = {
    {"ray_laser_mb2_full",      PERF_TEST_LIVE, 38136.54f,    0,       PERF_LIVE_RAY_LASER_MB2, 0},
    {"ray_laser_mb2_half",      PERF_TEST_LIVE, 38136.54f,    0,       PERF_LIVE_RAY_LASER_MB2_HALF, 0},
    {"ray_laser_mb2_quarter",   PERF_TEST_LIVE, 38136.54f,    0,       PERF_LIVE_RAY_LASER_MB2_QUARTER, 0},
    {"ray_laser_final_full",    PERF_TEST_LIVE, 59779.16f, 1114.58f,   PERF_LIVE_RAY_LASER_FINAL, 0},
    {"ray_laser_final_half",    PERF_TEST_LIVE, 59779.16f, 1114.58f,   PERF_LIVE_RAY_LASER_FINAL_HALF, 0},
    {"ray_laser_final_quarter", PERF_TEST_LIVE, 59779.16f, 1114.58f,   PERF_LIVE_RAY_LASER_FINAL_QUARTER, 0},
};
/* Forwards, then backwards: a warming device must not favour the first modes. Vita runs Cubes once and last, as they
   may not fit its parameter buffer; every earlier result is on the card by then. */
const PerfTestZone PERF_TEST_BEAM[] = {
    {"beam_off", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_OFF, 0},
#ifndef __vita__
    {"beam_cubes", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_CUBES, 0},
#endif
    {"beam_squares", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_SQUARES, 0},
    {"beam_squares50", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_SQUARES_HALF, 0},
    {"beam_squares25", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_SQUARES_QUARTER, 0},
    {"beam_squares25_2", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_SQUARES_QUARTER, 0},
    {"beam_squares50_2", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_SQUARES_HALF, 0},
    {"beam_squares_2", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_SQUARES, 0},
#ifndef __vita__
    {"beam_cubes_2", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_CUBES, 0},
#endif
    {"beam_off_2", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_OFF, 0},
#ifdef __vita__
    {"beam_cubes", PERF_TEST_LIVE, 0, 0, PERF_LIVE_BEAM_CUBES, 0},
#endif
};
_Static_assert(sizeof(PERF_TEST_BEAM) / sizeof(*PERF_TEST_BEAM) == PERF_TEST_BEAM_ZONES, "Trinity beam zones");
_Static_assert(sizeof(PERF_TEST_RAY_LASER) / sizeof(*PERF_TEST_RAY_LASER) == PERF_TEST_RAY_LASER_ZONES, "Ray laser zones");
_Static_assert(sizeof(PERF_TEST_RAY_LASER_RESOLUTION) / sizeof(*PERF_TEST_RAY_LASER_RESOLUTION) == PERF_TEST_RAY_LASER_ZONES,
               "Ray laser resolution zones");
_Static_assert(PERF_RAY_LASER_FRAMES <= PERF_LOG_CAPACITY, "Ray laser timings must fit in the interval buffer");

/* 300 s of live sampling, with a window for every streamed level and for the scene transitions.
   Patrol anchors are on flat stretches of the exported collision; (0, 0) in a continuation is ignored. */
const PerfTestZone PERF_TEST_RAY_ROUTE[] = {
    {"ray_opening",       PERF_TEST_LIVE, -2810,                -128,      PERF_LIVE_RAY_ROUTE_AREA,      8},
    {"ray_mb1_warehouse", PERF_TEST_LIVE, 3112.264f,            -128,      PERF_LIVE_RAY_ROUTE_MB1,      44},
    {"ray_mb1_drop",      PERF_TEST_LIVE, 0,                        0,     PERF_LIVE_RAY_ROUTE_DROP,     24},
    {"ray_lv00",          PERF_TEST_LIVE, 11350,                    0,     PERF_LIVE_RAY_ROUTE_AREA,      7},
    {"ray_lv01",          PERF_TEST_LIVE, 13600,                    0,     PERF_LIVE_RAY_ROUTE_AREA,      8},
    {"ray_lv02_dog",      PERF_TEST_LIVE, PERF_RAY_ZK52_Y - 70,     67,     PERF_LIVE_RAY_ROUTE_DOG,      10},
    {"ray_lv03",          PERF_TEST_LIVE, 21440,                  128,     PERF_LIVE_RAY_ROUTE_AREA,      8},
    {"ray_lv04",          PERF_TEST_LIVE, 26560,                  192,     PERF_LIVE_RAY_ROUTE_AREA,      8},
    {"ray_lv05",          PERF_TEST_LIVE, 30740,                    0,     PERF_LIVE_RAY_ROUTE_AREA,      8},
    {"ray_lv06",          PERF_TEST_LIVE, 35490,                  192,     PERF_LIVE_RAY_ROUTE_AREA,     12},
    {"ray_lv07_mb2",      PERF_TEST_LIVE, 38136.54f,                 0,     PERF_LIVE_RAY_ROUTE_MB2,      25},
    {"ray_mb2_exit",      PERF_TEST_LIVE, 0,                        0,     PERF_LIVE_RAY_ROUTE_MB2_EXIT, 10},
    {"ray_lv08",          PERF_TEST_LIVE, 42040,                  128,     PERF_LIVE_RAY_ROUTE_AREA,      9},
    {"ray_lv09",          PERF_TEST_LIVE, 48600,                  -64,     PERF_LIVE_RAY_ROUTE_AREA,      9},
    {"ray_lv10",          PERF_TEST_LIVE, 51200,                  576,     PERF_LIVE_RAY_ROUTE_AREA,     12},
    {"ray_lv11",          PERF_TEST_LIVE, 56200,                    0,     PERF_LIVE_RAY_ROUTE_AREA,      8},
    {"ray_lv12_ladder",   PERF_TEST_LIVE, 59178,                    0,     PERF_LIVE_RAY_ROUTE_LADDER,   10},
    {"ray_lv13_final",    PERF_TEST_LIVE, 59779.16f,             1114.58f, PERF_LIVE_RAY_ROUTE_FINAL,    35},
    {"ray_final_ex",      PERF_TEST_LIVE, 0,                        0,     PERF_LIVE_RAY_ROUTE_EX,       15},
    {"ray_clear",         PERF_TEST_LIVE, 0,                        0,     PERF_LIVE_RAY_ROUTE_CLEAR,    30},
};

/* Landmarks from the Vita playthrough; the lift's start and Trinity's trigger are resolved at runtime. */
const PerfTestZone PERF_TEST_COLO_ROUTE[] = {
    {"colo_insertion",      PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_INSERTION, 0},
    {"colo_opening_battle", PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_OPENING, 0},
    {"colo_blocks_early",   PERF_TEST_LIVE,  4314, -1088, PERF_LIVE_COLO_LANDMARK, 6},
    {"colo_blocks_mid",     PERF_TEST_LIVE, 14503,  -832, PERF_LIVE_COLO_LANDMARK, 6},
    {"colo_blocks_late",    PERF_TEST_LIVE, 23519,  -937, PERF_LIVE_COLO_LANDMARK, 6},
    {"colo_lift_approach",  PERF_TEST_LIVE, 30337,   704, PERF_LIVE_COLO_LANDMARK, 6},
    {"colo_lift_descent1",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_MOVE1, 0},
    {"colo_lift_stop1",     PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_STOP1, 0},
    {"colo_lift_descent2",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_MOVE2, 0},
    {"colo_lift_stop2",     PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_STOP2, 0},
    {"colo_lift_final",     PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_FINAL, 0},
    {"colo_shaft_exit",     PERF_TEST_LIVE, 34632, -1088, PERF_LIVE_COLO_LANDMARK, 6},
    {"colo_wind_lower",     PERF_TEST_LIVE, 36104,  -190, PERF_LIVE_COLO_WIND, 0},
    {"colo_wind_middle",    PERF_TEST_LIVE, 39629,  -589, PERF_LIVE_COLO_WIND, 0},
    {"colo_wind_upper",     PERF_TEST_LIVE, 44288,  -580, PERF_LIVE_COLO_WIND, 0},
    {"colo_upper_approach", PERF_TEST_LIVE, 50693,   768, PERF_LIVE_COLO_LANDMARK, 6},
    {"colo_arena_full",     PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_ARENA_FULL, 6},
    {"colo_arena_simple",   PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_ARENA_SIMPLE, 6},
    {"colo_arena_off",      PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_ARENA_OFF, 6},
    {"colo_trinity_intro",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_INTRO, 0},
    {"colo_trinity_card",   PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_CARD, 0},
    {"colo_trinity_cloud",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_CLOUD, 12},
    {"colo_trinity_handoff", PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_HANDOFF, 0},
    {"colo_trinity_wurm",   PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_WURM, 12},
    {"colo_trinity_beam",   PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_RADIATION, 0},
    {"colo_trinity_finish", PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_FINISH, 0},
    {"colo_trinity_reveal", PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_REVEAL, 0},
    {"colo_mission_clear",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_CLEAR, 0},
};
_Static_assert(sizeof(PERF_TEST_COLO_ROUTE) / sizeof(*PERF_TEST_COLO_ROUTE) == PERF_TEST_COLO_ROUTE_ZONES,
               "PERF_TEST_COLO_ROUTE size");

/* The same route with Beck attacking: effect slots, not timings. Timed zones end with PERF_EFFECTS_QUIET_S of rest. */
const PerfTestZone PERF_TEST_COLO_EFFECTS[] = {
    {"fx_insertion",      PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_INSERTION, 0},
    {"fx_opening_battle", PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_OPENING, 0},
    {"fx_blocks_early",   PERF_TEST_LIVE,  4314, -1088, PERF_LIVE_COLO_LANDMARK, 18},
    {"fx_blocks_mid",     PERF_TEST_LIVE, 14503,  -832, PERF_LIVE_COLO_LANDMARK, 18},
    {"fx_blocks_late",    PERF_TEST_LIVE, 23519,  -937, PERF_LIVE_COLO_LANDMARK, 18},
    {"fx_lift_approach",  PERF_TEST_LIVE, 30337,   704, PERF_LIVE_COLO_LANDMARK, 18},
    {"fx_lift_descent1",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_MOVE1, 0},
    {"fx_lift_stop1",     PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_STOP1, 0},
    {"fx_lift_descent2",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_MOVE2, 0},
    {"fx_lift_stop2",     PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_STOP2, 0},
    {"fx_lift_final",     PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_LIFT_FINAL, 0},
    {"fx_shaft_exit",     PERF_TEST_LIVE, 34632, -1088, PERF_LIVE_COLO_LANDMARK, 18},
    {"fx_wind_lower",     PERF_TEST_LIVE, 36104,  -190, PERF_LIVE_COLO_WIND, 0},
    {"fx_wind_middle",    PERF_TEST_LIVE, 39629,  -589, PERF_LIVE_COLO_WIND, 0},
    {"fx_wind_upper",     PERF_TEST_LIVE, 44288,  -580, PERF_LIVE_COLO_WIND, 0},
    {"fx_upper_49298",    PERF_TEST_LIVE, 49298,   768, PERF_LIVE_COLO_LANDMARK, 18},
    {"fx_retry_49298",    PERF_TEST_LIVE, 49298,   768, PERF_LIVE_RESTART, 20},
    {"fx_after_retry",    PERF_TEST_LIVE, 50693,   768, PERF_LIVE_COLO_LANDMARK, 18},
    {"fx_arena",          PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_ARENA_FULL, 18},
    {"fx_trinity_intro",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_INTRO, 0},
    {"fx_trinity_card",   PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_CARD, 0},
    {"fx_trinity_cloud",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_CLOUD, 30},
    {"fx_trinity_handoff", PERF_TEST_LIVE,    0,     0, PERF_LIVE_COLO_HANDOFF, 0},
    {"fx_trinity_wurm",   PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_WURM, 30},
    {"fx_trinity_beam",   PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_RADIATION, 0},
    {"fx_trinity_finish", PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_FINISH, 0},
    {"fx_trinity_reveal", PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_REVEAL, 0},
    {"fx_mission_clear",  PERF_TEST_LIVE,     0,     0, PERF_LIVE_COLO_CLEAR, 0},
};
_Static_assert(sizeof(PERF_TEST_COLO_EFFECTS) / sizeof(*PERF_TEST_COLO_EFFECTS) == PERF_TEST_COLO_EFFECTS_ZONES,
               "PERF_TEST_COLO_EFFECTS size");

/* Arena replays use the same runtime placement as the whole-stage bloom passes. */
const PerfTestZone PERF_TEST_COLO_ARENA[] = {
    {"colo_arena_target_start",  PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_ARENA_TARGET,    6},
    {"colo_arena_direct",        PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_ARENA_DIRECT,    6},
    {"colo_arena_batch_fog",     PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_ARENA_BATCH_FOG, 6},
    {"colo_arena_target_repeat", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_ARENA_TARGET,    6},
};
_Static_assert(sizeof(PERF_TEST_COLO_ARENA) / sizeof(*PERF_TEST_COLO_ARENA) == PERF_TEST_COLO_ARENA_ZONES,
               "PERF_TEST_COLO_ARENA size");

/* Each pass starts fresh in Cloud; handoff continues from the end of those same simulation ticks. */
#define COLO_FIGHT_PAIR(mode) \
    {"colo_cloud_" mode,   PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_CLOUD,   12}, \
    {"colo_handoff_" mode, PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_HANDOFF, 0}
const PerfTestZone PERF_TEST_COLO_FIGHT[] = {
    COLO_FIGHT_PAIR("full"),
    COLO_FIGHT_PAIR("simple"),
    COLO_FIGHT_PAIR("off"),
    COLO_FIGHT_PAIR("reduced_off"),
    COLO_FIGHT_PAIR("simple_old"),
};
#undef COLO_FIGHT_PAIR
_Static_assert(sizeof(PERF_TEST_COLO_FIGHT) / sizeof(*PERF_TEST_COLO_FIGHT) == PERF_TEST_COLO_FIGHT_ZONES,
               "PERF_TEST_COLO_FIGHT size");

/* Fixed-length combat replays; the cinematic and the separate radiation probe are not part of this test. */
#define COLO_PARTS(X) \
    X(cloud, CLOUD, base, KEEP) \
    X(cloud, CLOUD, no_background, BACKGROUND) \
    X(cloud, CLOUD, no_foreground, FOREGROUND) \
    X(cloud, CLOUD, no_playground, PLAYGROUND) \
    X(cloud, CLOUD, no_body_draw, BODY) \
    X(cloud, CLOUD, no_fx_draw, FX_DRAW) \
    X(cloud, CLOUD, no_fx_build, FX_BUILD) \
    X(cloud, CLOUD, no_bubbles_draw, BUBBLES_DRAW) \
    X(cloud, CLOUD, no_bubbles_build, BUBBLES_BUILD) \
    X(wurm, WURM, base, KEEP) \
    X(wurm, WURM, no_body_draw, BODY) \
    X(wurm, WURM, no_fx_draw, FX_DRAW) \
    X(wurm, WURM, no_fx_build, FX_BUILD) \
    X(wurm, WURM, no_bubbles_draw, BUBBLES_DRAW) \
    X(wurm, WURM, no_bubbles_build, BUBBLES_BUILD)
#define COLO_PART_ZONE(boss, scene, variant, omit) \
    {"colo_" #boss "_" #variant, PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_##scene, 12},
const PerfTestZone PERF_TEST_COLO_PARTS[] = { COLO_PARTS(COLO_PART_ZONE) };
#undef COLO_PART_ZONE
#define COLO_PART_OMIT(boss, scene, variant, omit) COLO_PART_##omit,
const uint8_t PERF_COLO_PARTS_OMIT[] = { COLO_PARTS(COLO_PART_OMIT) };
#undef COLO_PART_OMIT
#undef COLO_PARTS
_Static_assert(sizeof(PERF_TEST_COLO_PARTS) / sizeof(*PERF_TEST_COLO_PARTS) == PERF_TEST_COLO_PARTS_ZONES,
               "PERF_TEST_COLO_PARTS size");

const PerfTestZone PERF_TEST_COLO_CLOUD_FX[PERF_TEST_COLO_FX_ZONES] = {
    [PERF_COLO_FX_BASE] = {"colo_cloud_fx_base", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_CLOUD, 12},
    [PERF_COLO_FX_DETAIL] = {"colo_cloud_fx_profile", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_CLOUD, 12},
};

const PerfTestZone PERF_TEST_COLO_CLOUD_INSTANCING[PERF_TEST_COLO_INSTANCING_ZONES] = {
    [PERF_COLO_INSTANCING_BASE] = {"colo_cloud_instances_base", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_CLOUD, 12},
    [PERF_COLO_INSTANCING_ON] = {"colo_cloud_instances_on", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_CLOUD, 12},
};

const PerfTestZone PERF_TEST_COLO_BUBBLES[PERF_TEST_COLO_BUBBLES_ZONES] = {
    [PERF_COLO_BUBBLES_FULL] = {"colo_wurm_bubbles_full", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_WURM, 12},
    [PERF_COLO_BUBBLES_REDUCED] = {"colo_wurm_bubbles_reduced", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_WURM, 12},
    [PERF_COLO_BUBBLES_NONE] = {"colo_wurm_bubbles_none", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_WURM, 12},
    [PERF_COLO_BUBBLES_REPEAT] = {"colo_wurm_bubbles_repeat", PERF_TEST_LIVE, 0, 0, PERF_LIVE_COLO_WURM, 12},
};

static float ray_route_event_grace(int scene) {
    switch (scene) {
    case PERF_LIVE_RAY_ROUTE_CLEAR: return 45;
    case PERF_LIVE_RAY_ROUTE_MB1: case PERF_LIVE_RAY_ROUTE_MB2: case PERF_LIVE_RAY_ROUTE_FINAL: return 24;
    case PERF_LIVE_RAY_ROUTE_DROP: return 16;
    default: return 8;
    }
}

static int ray_route_continues(int scene) {
    return scene == PERF_LIVE_RAY_ROUTE_DROP || scene == PERF_LIVE_RAY_ROUTE_MB2_EXIT ||
           scene == PERF_LIVE_RAY_ROUTE_EX || scene == PERF_LIVE_RAY_ROUTE_CLEAR;
}

_Static_assert(sizeof(PERF_TEST_HUB_ZONES) / sizeof(*PERF_TEST_HUB_ZONES) == PERF_TEST_HUB_ZONE_COUNT, "PERF_TEST_HUB_ZONES size");
_Static_assert(sizeof(PERF_TEST_CITY) / sizeof(*PERF_TEST_CITY) == PERF_TEST_CITY_ZONES, "PERF_TEST_CITY size");
_Static_assert(sizeof(PERF_TEST_MIB) / sizeof(*PERF_TEST_MIB) == PERF_TEST_MIB_ZONES, "PERF_TEST_MIB size");
_Static_assert(sizeof(PERF_TEST_RADIO_TOWER) / sizeof(*PERF_TEST_RADIO_TOWER) == PERF_TEST_RADIO_TOWER_ZONES, "PERF_TEST_RADIO_TOWER size");
_Static_assert(sizeof(PERF_TEST_OIL) / sizeof(*PERF_TEST_OIL) == PERF_TEST_OIL_ZONES, "PERF_TEST_OIL size");
_Static_assert(sizeof(PERF_TEST_POWER_PLANT) / sizeof(*PERF_TEST_POWER_PLANT) == PERF_TEST_POWER_PLANT_ZONES, "PERF_TEST_POWER_PLANT size");
_Static_assert(sizeof(PERF_TEST_MINE) / sizeof(*PERF_TEST_MINE) == PERF_TEST_MINE_ZONES, "PERF_TEST_MINE size");
_Static_assert(sizeof(PERF_TEST_WATER_WORKS) / sizeof(*PERF_TEST_WATER_WORKS) == PERF_TEST_WATER_WORKS_ZONES, "PERF_TEST_WATER_WORKS size");
_Static_assert(sizeof(PERF_TEST_HIGHWAY) / sizeof(*PERF_TEST_HIGHWAY) == PERF_TEST_HIGHWAY_ZONES, "PERF_TEST_HIGHWAY size");
_Static_assert(sizeof(PERF_TEST_PRISON) / sizeof(*PERF_TEST_PRISON) == PERF_TEST_PRISON_ZONES, "PERF_TEST_PRISON size");
_Static_assert(sizeof(PERF_TEST_FACTORY) / sizeof(*PERF_TEST_FACTORY) == PERF_TEST_FACTORY_ZONES, "PERF_TEST_FACTORY size");
_Static_assert(sizeof(PERF_TEST_FACTORY_BG) / sizeof(*PERF_TEST_FACTORY_BG) == PERF_TEST_FACTORY_BG_ZONES, "PERF_TEST_FACTORY_BG size");
_Static_assert(sizeof(PERF_TEST_RAY) / sizeof(*PERF_TEST_RAY) == PERF_TEST_RAY_ZONES, "PERF_TEST_RAY size");
_Static_assert(sizeof(PERF_TEST_RAY_ROUTE) / sizeof(*PERF_TEST_RAY_ROUTE) == PERF_TEST_RAY_ROUTE_ZONES, "PERF_TEST_RAY_ROUTE size");
_Static_assert(sizeof(PERF_TEST_RAY_EX) / sizeof(*PERF_TEST_RAY_EX) == PERF_TEST_RAY_EX_ZONES, "PERF_TEST_RAY_EX size");
_Static_assert(PERF_RAY_EX_FRAMES <= PERF_LOG_CAPACITY, "EX timings must fit in the interval buffer");

const char *perf_test_variant_name(int variant) {
    static const char *const names[PERF_VARIANTS] = {"base",   "no_bloom", "no_fx",    "no_ambient", "no_lamps", "no_dyn",
                                                     "no_level", "no_far", "quarter", "no_flame",   "no_smoke", "flame75",
                                                     "no_glow",  "target_only", "no_blur", "dyn_pass", "real_far",
                                                     "smoke_off", "no_explode", "no_chars", "no_ui", "no_dyn2", "six_lights",
                                                     "broad_pass", "pixel_light", "full_bloom", "simple_bloom",
                                                     "no_combat_fx", "fast", "fast_thin_exhaust", "fast_no_props",
                                                     "fast_thin_repeat"};
    return variant >= 0 && variant < PERF_VARIANTS ? names[variant] : "?";
}

void perf_test_start(PerfTest *t, const PerfTestZone *zones, int count, unsigned variants) {
    memset(t, 0, sizeof(*t));
    t->active = 1;
    t->zones = zones;
    t->zone_count = count;
    t->variants = variants | 1u;
}

/* Variants per zone (the road collapses add PERF_ROAD_VARIANTS), and the current one's position among them. */
unsigned perf_test_variants_at(const PerfTest *t, int zone) {
    const PerfTestZone *z = zone < t->zone_count ? &t->zones[zone] : NULL;
    if (t->comparisons && z && perf_test_comparison(z)) return PERF_VARIANTS_COMPARE;
    if (t->baseline_only || (z && z->kind == PERF_TEST_LIVE)) return 1u;
    if (z && z->kind == PERF_TEST_SCENE && perf_mine_fx_scene(z->scene)) return 1u | 1u << PERF_VAR_TARGET_ONLY;
    if (z && z->kind == PERF_TEST_SCENE && z->scene == PERF_SCENE_MINE_BUDGET) return 1u;
    if (z && z->kind == PERF_TEST_SCENE && z->scene == PERF_SCENE_FACTORY_VISUAL) return 1u;
    if (z && z->kind == PERF_TEST_SCENE && z->scene == PERF_SCENE_FACTORY_CARD) return 1u | 1u << PERF_VAR_NO_UI;
    const int road = z && z->kind == PERF_TEST_SCENE && z->scene >= PERF_SCENE_CITY_ROAD0 &&
                     z->scene <= PERF_SCENE_CITY_ROAD2;
    return t->variants | (road ? PERF_ROAD_VARIANTS : 0u);
}

static unsigned perf_test_zone_variants(const PerfTest *t) {
    return perf_test_variants_at(t, t->zone);
}

int perf_test_variants_count(unsigned variants) {
    int n = 0;
    for (; variants; variants &= variants - 1) n++;
    return n;
}

int perf_test_variant_count(const PerfTest *t) {
    return perf_test_variants_count(perf_test_zone_variants(t));
}

int perf_test_variant_index(const PerfTest *t) {
    int n = 0;
    for (int v = 0; v < t->variant && v < PERF_VARIANTS; v++) n += perf_test_zone_variants(t) >> v & 1u;
    return n;
}

/* A screenshot is due within ~0.2 s or was just requested (the port reads the next frame): progress stays out of it. */
static float perf_test_settle_time(const PerfTest *t) {
    const PerfTestZone *zone = &t->zones[t->zone];
    if (zone->kind == PERF_TEST_LIVE && perf_live_ray_mb2(zone->scene)) return PERF_RAY_MB2_SHOT_S;
    return t->variant == PERF_VAR_BASE || zone->kind == PERF_TEST_HUB ||
           (zone->kind == PERF_TEST_SCENE && perf_factory_scene(zone->scene)) ? PERF_TEST_SETTLE_S : PERF_TEST_VARIANT_S;
}

int perf_test_shot_soon(const PerfTest *t) {
    return !t->baseline_only && (t->phase == PERF_PHASE_GAP || t->phase == PERF_PHASE_RAY_PROBE ||
           (t->phase == PERF_PHASE_SETTLE && t->t >= perf_test_settle_time(t) - 0.2f));
}

static void perf_test_reset_sums(PerfTest *t) {
    t->frames = t->slow = 0;
    t->over_60hz = t->ray_reflection_frames = t->ray_capture_frames = 0;
    t->ray_monitor_draws = t->ray_dash_built = t->ray_dash_kept = 0;
    t->live_seen = t->intervals_clipped = 0;
    perf_log_reset(&t->timing, 0);
    t->sum_frame = t->sum_logic = t->sum_wait = t->sum_skin = t->sum_draw = 0;
    t->sum_draws = t->sum_tris = t->sum_fx = t->sum_enemies = 0;
    t->max_ms = 0;
    t->max_fx = 0;
    t->sum_pre = t->sum_present = t->sum_hub_room = t->sum_hub_actors = t->sum_hub_ui = 0;
    t->sum_bg_draws = t->sum_bg_tris = t->sum_bg_poses = t->sum_bg_simple_draws = 0;
}

static void perf_test_next_zone(PerfTest *t) {
    t->zone++;
    t->ray_ex_report_size = 0;
    t->variant = PERF_VAR_BASE;
    t->phase = t->zone < t->zone_count ? PERF_PHASE_ENTER : PERF_PHASE_DONE;
    t->t = 0;
}

/* Header of the T lines (written once per run). */
const char *perf_test_header(int factory) {
#define PERF_TEST_COLUMNS "# T\tzone\tvariant\tframes\tfps\tmean_ms\tmax_ms\tslow\tlogic\tgpu_wait\tskin_cull\tdraw\t" \
                          "draws\ttris\tfx_verts\tfx_max\tenemies\ty\tz\tpre\tpresent\thub_room\thub_actors\thub_ui"
    return factory ? PERF_TEST_COLUMNS "\tp50_ms\tp95_ms\tover_60hz_pct\n" : PERF_TEST_COLUMNS "\n";
#undef PERF_TEST_COLUMNS
}

/* Records the frame just presented (dt: its game time) and decides the next frame's requests. */
void perf_test_frame(PerfTest *t, const PerfTestFrame *f, float dt, PerfTestOut *out) {
    memset(out, 0, sizeof(*out));
    if (!t->active) return;
    const PerfTestZone *zone = t->zone < t->zone_count ? &t->zones[t->zone] : NULL;
    const int factory = zone && zone->kind == PERF_TEST_SCENE && perf_factory_scene(zone->scene);
    const int factory_bg = factory && zone->scene == PERF_SCENE_FACTORY_BG;
    const int factory_card = factory && zone->scene == PERF_SCENE_FACTORY_CARD;
    const int live = zone && zone->kind == PERF_TEST_LIVE;
    const int ray_mb2 = live && perf_live_ray_mb2(zone->scene);
    const int ray_route = live && perf_live_ray_route(zone->scene);
    const int colo = live && perf_live_colo_route(zone->scene);
    const int game = live && perf_live_game(zone->scene);
    const int phased = colo || game;  /* the zone waits for its phase, then samples it */
    const int colo_fight = colo && t->zones == PERF_TEST_COLO_FIGHT;
    const int colo_replay = colo && (t->zones == PERF_TEST_COLO_PARTS || t->zones == PERF_TEST_COLO_CLOUD_FX ||
                                    t->zones == PERF_TEST_COLO_CLOUD_INSTANCING || t->zones == PERF_TEST_COLO_BUBBLES);
    const int colo_fixed_replay = colo_replay || (colo_fight && zone->scene == PERF_LIVE_COLO_CLOUD);
    const int colo_arena_compare = colo && zone->scene >= PERF_LIVE_COLO_ARENA_TARGET &&
                                   zone->scene <= PERF_LIVE_COLO_ARENA_BATCH_FOG;
    const int ray_ex = live && perf_live_ray_ex(zone->scene);
    const int ray_laser = live && perf_ray_laser_encounter(zone->scene);
    const int beam = live && perf_live_beam(zone->scene);
    const int intervals = live || t->baseline_only || t->report_intervals;
    if (intervals && f->interval_us) dt = f->interval_us / 1e6f;
    if (factory) dt = PERF_FACTORY_DT;
    if (colo_replay || (colo_fight && t->phase == PERF_PHASE_MEASURE)) dt = PERF_COLO_FIGHT_DT;
    t->t += dt;
    if (t->phase == PERF_PHASE_WAIT && ((factory_card && f->held) || (ray_ex && f->ray_ex_transform) ||
                                       (phased && f->live_event && f->interval_us &&
                                        (!colo_arena_compare || t->t >= PERF_COLO_ARENA_WAIT_S) &&
                                        (!colo_replay || t->t >= PERF_COLO_PARTS_WARMUP)) ||
                                       ((ray_laser || beam) && f->live_event))) {
        perf_test_reset_sums(t);
        t->beam_tick = 0;
        t->phase = PERF_PHASE_MEASURE;
        t->t = 0;
    }
    switch (t->phase) {
    case PERF_PHASE_ENTER:
        t->t = 0;
        t->variant = PERF_VAR_BASE;
        if (zone->kind == PERF_TEST_FINISH) {
            out->kill_boss = 1;
            t->phase = PERF_PHASE_WAIT;
        } else if (zone->kind == PERF_TEST_SCENE) {
            out->scene_start = 1;
            if (zone->y != 0 || zone->z != 0) out->place = 1, out->y = zone->y, out->z = zone->z;
            t->phase = PERF_PHASE_WAIT;
        } else if (zone->kind == PERF_TEST_HUB) {
            t->phase = PERF_PHASE_SETTLE;
        } else {
            if (game ? zone->scene <= PERF_LIVE_GAME_INTRO :
                colo ? colo_fixed_replay || perf_colo_places(zone->scene) : !ray_route || !ray_route_continues(zone->scene)) {
                out->place = 1;
                out->y = zone->y;
                out->z = zone->z;
            }
            if (live) {
                perf_test_reset_sums(t);
                t->phase = phased || perf_live_waits_for_fight(zone->scene) ? PERF_PHASE_WAIT : PERF_PHASE_MEASURE;
            } else t->phase = zone->kind == PERF_TEST_BOSS ? PERF_PHASE_WAIT : PERF_PHASE_SETTLE;
        }
        break;
    case PERF_PHASE_WAIT:
        if (ray_ex && f->fight) {
            snprintf(t->line, sizeof(t->line), "T\t%s_transform\tevent_not_seen\n", zone->name);
            out->line = t->line;
            perf_test_next_zone(t);
        } else if (zone->kind == PERF_TEST_FINISH ? f->finish
                   : zone->kind == PERF_TEST_SCENE || (zone->kind == PERF_TEST_BOSS && zone->scene) ? f->held :
                     !phased && !ray_laser && !beam && f->fight) {
            t->phase = live && (!ray_mb2 || t->baseline_only) ? PERF_PHASE_MEASURE : PERF_PHASE_SETTLE;
            t->t = 0;
        } else if (t->t >= (zone->kind == PERF_TEST_SCENE ? PERF_TEST_SCENE_WAIT_S : PERF_TEST_WAIT_S)) {
            snprintf(t->line, sizeof(t->line), "T\t%s\ttimeout\n", zone->name);
            out->line = t->line;
            perf_test_next_zone(t);
        } else if (zone->kind == PERF_TEST_FINISH) {
            out->kill_boss = 1;  /* until the fight state allows it */
        }
        break;
    case PERF_PHASE_SETTLE:
        if (t->t >= perf_test_settle_time(t)) {
            if (t->baseline_only) {
                perf_test_reset_sums(t);
                t->phase = PERF_PHASE_MEASURE;
            } else {
                /* the quarter clip leaves stale pixels outside, so no picture */
                if (ray_mb2) snprintf(out->shot, sizeof(out->shot), "%s", zone->name);
                else if (t->variant != PERF_VAR_QUARTER)
                    snprintf(out->shot, sizeof(out->shot), "%s_%s", zone->name, perf_test_variant_name(t->variant));
                out->ray_capture_shot = live && zone->scene == PERF_LIVE_RAY_MB2_REFLECTION;
                t->phase = out->ray_capture_shot ? PERF_PHASE_RAY_PROBE : PERF_PHASE_GAP;
                t->ray_probe_frames = 0;
            }
            t->t = 0;
        }
        break;
    case PERF_PHASE_RAY_PROBE:
        /* Allow the queued normal screenshot to present, then keep the marker across the probe capture. */
        if (++t->ray_probe_frames == PERF_RAY_PROBE_SHOT_TICK)
            snprintf(out->shot, sizeof(out->shot), "ray_mb2_receiver");
        if (t->ray_probe_frames == PERF_RAY_PROBE_END_TICK) {
            t->phase = PERF_PHASE_GAP;
            t->t = 0;
        }
        break;
    case PERF_PHASE_GAP:
        if (t->t >= PERF_TEST_GAP_S) {
            perf_test_reset_sums(t);
            t->phase = PERF_PHASE_MEASURE;
            t->t = 0;
        }
        break;
    case PERF_PHASE_MEASURE: {
        if (live && zone->scene == PERF_LIVE_RESTART) {
            if (f->restart_us || t->t >= zone->hold) {
                if (f->restart_us)
                    snprintf(t->line, sizeof(t->line), "Q\t%s\t%.3f\n", zone->name, f->restart_us / 1000.0);
                else snprintf(t->line, sizeof(t->line), "T\t%s\ttimeout\n", zone->name);
                out->line = t->line;
                perf_test_next_zone(t);
            }
            break;
        }
        const int beam_shot = beam ? perf_beam_shot(t->beam_tick) : 0;
        if (beam && beam_shot != (t->beam_tick ? perf_beam_shot(t->beam_tick - 1) : 0) && beam_shot)
            snprintf(out->shot, sizeof(out->shot), "%s_%s", zone->name, beam_shot == 1 ? "side" : "up");
        if (beam) t->beam_tick++;
        if (beam_shot) break;
        const int ray_transform = ray_ex && !t->ray_ex_report_size;
        const int ray_handoff = ray_transform && f->fight;
        if (ray_ex && !(ray_transform ? f->ray_ex_transform || ray_handoff : f->fight)) {
            snprintf(t->line, sizeof(t->line), "T\t%s%s\tevent_not_seen\n", zone->name, ray_transform ? "_transform" : "");
            out->line = t->line;
            perf_test_next_zone(t);
            break;
        }
        if (!ray_handoff && (!factory_card || f->held) && (!phased || f->live_event)) {
            t->frames++;
            if (ray_ex) {
                t->ray_monitor_draws += f->ray_monitor_draws;
                t->ray_dash_built += f->ray_dash_built;
                t->ray_dash_kept += f->ray_dash_kept;
            }
            t->ray_reflection_frames += !!f->ray_reflection;
            t->ray_capture_frames += !!f->ray_capture;
            t->slow += f->frame_ms > PERF_TEST_SLOW_MS;
            if (intervals && !factory) {
                if (f->interval_us && t->timing.count < PERF_LOG_CAPACITY) {
                    perf_log_record(&t->timing, 0, 1, &(PerfLogSample){.frame_us = f->interval_us});
                    t->over_60hz += f->interval_us > (unsigned)(PERF_TEST_SLOW_MS * 1000);
                } else if (f->interval_us) t->intervals_clipped = 1;
                t->live_seen |= f->live_event;
            }
            if (factory) {
                const uint64_t frame_us = (uint64_t)(f->frame_ms * 1000.0f + 0.5f);
                perf_log_record(&t->timing, 0, 1, &(PerfLogSample){.frame_us = frame_us});
                t->over_60hz += frame_us > 16667;
            }
            t->sum_frame += f->frame_ms;
            t->sum_logic += f->logic_ms;
            t->sum_wait += f->wait_ms;
            t->sum_skin += f->skin_ms;
            t->sum_draw += f->draw_ms;
            t->sum_draws += f->draws;
            t->sum_tris += f->triangles;
            t->sum_fx += f->fx_vertices;
            t->sum_enemies += f->enemies;
            t->sum_pre += f->pre_ms;
            t->sum_present += f->present_ms;
            t->sum_hub_room += f->hub_room_ms;
            t->sum_hub_actors += f->hub_actors_ms;
            t->sum_hub_ui += f->hub_ui_ms;
            if (factory_bg) {
                t->sum_bg_draws += f->bg_draws;
                t->sum_bg_tris += f->bg_tris;
                t->sum_bg_poses += f->bg_poses;
                t->sum_bg_simple_draws += f->bg_simple_draws;
            }
            if (f->frame_ms > t->max_ms) t->max_ms = f->frame_ms;
            if (f->fx_vertices > t->max_fx) t->max_fx = f->fx_vertices;
        }
        /* Scene handoffs must still be ready when the window closes; the dog event is a one-frame pulse. */
        const int event_missing = phased ? t->frames < 2 || (zone->hold > 0 && !f->live_event) :
            ray_transform ? !ray_handoff : ray_route && zone->scene != PERF_LIVE_RAY_ROUTE_DOG ?
            !f->live_event : live && !ray_ex && !t->live_seen;
        const float window = zone->kind == PERF_TEST_HUB || live ? zone->hold : PERF_TEST_MEASURE_S;
        const float phase_timeout = game || (zone->scene == PERF_LIVE_COLO_OPENING ||
            zone->scene == PERF_LIVE_COLO_LIFT_MOVE1 || zone->scene == PERF_LIVE_COLO_HANDOFF) ?
            PERF_TEST_SCENE_WAIT_S : PERF_TEST_WAIT_S;
        const float extra = ray_route && event_missing ? ray_route_event_grace(zone->scene) : 0;
        if ((live && perf_live_ends_at_event(zone->scene) && t->live_seen) ||
            (factory_card ? !f->held : factory ? t->frames >= (unsigned)(PERF_FACTORY_SECONDS * 60) :
             ray_transform ? ray_handoff || t->t >= PERF_TEST_WAIT_S :
             ray_ex ? t->frames >= PERF_RAY_EX_FRAMES : ray_laser ? t->frames >= PERF_RAY_LASER_FRAMES :
             beam ? t->beam_tick >= PERF_BEAM_TICKS :
             colo_fixed_replay ? !f->live_event || t->frames >= PERF_COLO_CLOUD_FRAMES :
             phased ? !f->live_event || t->t >= (zone->hold > 0 ? zone->hold : phase_timeout) :
             t->t >= window + extra)) {
            char transform_name[64];
            const char *name = zone->name;
            if (ray_transform) {
                snprintf(transform_name, sizeof(transform_name), "%s_transform", name);
                name = transform_name;
            }
            char interval_name[96];  /* the T row names its variant in a column, the L row in the zone */
            if (t->comparisons && t->variant != PERF_VAR_BASE)
                snprintf(interval_name, sizeof(interval_name), "%s_%s", name, perf_test_variant_name(t->variant));
            else snprintf(interval_name, sizeof(interval_name), "%s", name);
            const int event_timeout = phased && zone->hold <= 0 && f->live_event;
            if (event_missing || event_timeout || (intervals && !t->timing.count) ||
                ((ray_ex || ray_laser || colo_fight || colo_replay || (phased && !t->intervals_clipped)) && t->timing.count != t->frames)) {
                snprintf(t->line, sizeof(t->line), "T\t%s\t%s\n", name,
                         event_timeout ? "timeout" : event_missing ? "event_not_seen" : "no_interval_samples");
                out->line = t->line;
                perf_test_next_zone(t);
                break;
            }
            const double n = t->frames ? t->frames : 1;
            char *line = t->line + t->ray_ex_report_size;
            const size_t room = sizeof(t->line) - t->ray_ex_report_size;
            snprintf(line, room,
                     "T\t%s\t%s\t%u\t%.1f\t%.2f\t%.1f\t%u\t%.2f\t%.2f\t%.2f\t%.2f\t%.0f\t%.0f\t%.0f\t%u\t%.1f\t%.0f\t%.0f"
                     "\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f",
                     name, perf_test_variant_name(t->variant), t->frames,
                     t->sum_frame > 0 ? t->frames * 1000.0 / t->sum_frame : 0.0, t->sum_frame / n, t->max_ms, t->slow,
                     t->sum_logic / n, t->sum_wait / n, t->sum_skin / n, t->sum_draw / n, t->sum_draws / n,
                     t->sum_tris / n, t->sum_fx / n, t->max_fx, t->sum_enemies / n, f->y, f->z,
                     t->sum_pre / n, t->sum_present / n, t->sum_hub_room / n, t->sum_hub_actors / n, t->sum_hub_ui / n);
            const size_t used = strlen(line);
            if (factory) {
                const PerfLogSummary timing = perf_log_summary(&t->timing);
                snprintf(line + used, room - used, "\t%.2f\t%.2f\t%.2f\n",
                         timing.p50_ms, timing.p95_ms, 100.0 * t->over_60hz / n);
            } else snprintf(line + used, room - used, "\n");
            if (intervals && !factory) {
                const PerfLogSummary timing = perf_log_summary(&t->timing);
                snprintf(line + used, room - used, "\nL\t%s\t%u\t%.3f\t%.3f\t%.3f\t%.1f",
                         interval_name, timing.frames, timing.p95_ms, timing.p99_ms, timing.max_ms,
                         100.0 * t->over_60hz / timing.frames);
                const size_t end = strlen(line);
                if (phased || t->p50_rows) snprintf(line + end, room - end, "\t%.3f\n", timing.p50_ms);
                else snprintf(line + end, room - end, "\n");
                if (ray_ex) {
                    const size_t end = strlen(line);
                    snprintf(line + end, room - end, "X\t%s\t%.2f\t%u\t%u\t%u\n",
                             name, timing.fps, t->ray_monitor_draws, t->ray_dash_built, t->ray_dash_kept);
                }
            }
            if (ray_handoff) {
                /* Don't write or flush reports between the two timed phases. */
                t->ray_ex_report_size = strlen(t->line);
                perf_test_reset_sums(t);
                t->t = 0;
                break;
            }
            if (ray_mb2 || ray_route || ray_laser) {
                const size_t end = strlen(t->line);
                snprintf(t->line + end, sizeof(t->line) - end, "W\t%s\t%u\t%u\n",
                         zone->name, t->frames, t->ray_reflection_frames);
            }
            if (ray_laser) {
                const size_t end = strlen(t->line);
                snprintf(t->line + end, sizeof(t->line) - end, "K\t%s\t%u\t%u\n",
                         zone->name, t->frames, t->ray_capture_frames);
            }
            if ((ray_route || phased) && t->intervals_clipped) {
                const size_t end = strlen(t->line);
                snprintf(t->line + end, sizeof(t->line) - end, "# L %s: capped at %u intervals\n",
                         zone->name, t->timing.count);
            }
            if (factory_bg) {
                const size_t end = strlen(t->line);
                snprintf(t->line + end, sizeof(t->line) - end, "B\t%s\t%u\t%u\t%u\t%u\t%u\n",
                         perf_test_variant_name(t->variant), t->frames, t->sum_bg_draws, t->sum_bg_tris,
                         t->sum_bg_poses, t->sum_bg_simple_draws);
            }
            out->line = t->line;
            do t->variant++;
            while (t->variant < PERF_VARIANTS && !(perf_test_zone_variants(t) >> t->variant & 1u));
            if (t->variant < PERF_VARIANTS) {
                t->phase = factory ? PERF_PHASE_WAIT : PERF_PHASE_SETTLE;
                out->scene_start = factory;
                t->t = 0;
            } else perf_test_next_zone(t);
        }
        break;
    }
    default:
        break;
    }
    zone = t->zone < t->zone_count ? &t->zones[t->zone] : NULL;
    if (t->phase == PERF_PHASE_DONE) {
        t->active = 0;
        out->done = 1;
        return;
    }
    out->variant = t->phase == PERF_PHASE_ENTER || (!factory && t->phase == PERF_PHASE_WAIT) ? PERF_VAR_BASE : t->variant;
    out->skip_boss = zone->kind == PERF_TEST_BOSS && !zone->scene && t->phase == PERF_PHASE_WAIT;
    if (zone->kind == PERF_TEST_LIVE && t->phase != PERF_PHASE_ENTER) out->live = zone->scene;
    if (out->live == PERF_LIVE_GAME_FINISH) out->kill_boss = t->phase == PERF_PHASE_WAIT;
    out->boss_hold = zone->kind == PERF_TEST_BOSS ? zone->scene : PERF_BOSS_FIGHT;
    out->hold_finish = zone->kind == PERF_TEST_FINISH;
    const int place = zone->kind == PERF_TEST_PLACE && t->phase != PERF_PHASE_ENTER;
    out->fire = place && (zone->scene == PERF_PLACE_FIRE || zone->scene == PERF_PLACE_KILL);
    out->flyers = place && (zone->scene == PERF_PLACE_FLYERS || zone->scene == PERF_PLACE_KILL) ? PERF_FLYERS : 0;
    if (zone->kind == PERF_TEST_SCENE) {
        out->scene = zone->scene;
        out->hold = zone->hold;
    }
}
