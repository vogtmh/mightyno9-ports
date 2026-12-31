#ifndef MN9_PERF_TEST_H
#define MN9_PERF_TEST_H
/* Automated performance tests: measure renderer variants in settled heat zones or time live gameplay windows.
   Results go to the performance trace. The build applies the requests in PerfTestOut; this file holds no engine state. */

#include <stdio.h>
#include <string.h>
#include "perf_log.h"

enum { PERF_TEST_PLACE, PERF_TEST_BOSS, PERF_TEST_FINISH, PERF_TEST_SCENE, PERF_TEST_HUB, PERF_TEST_LIVE };
enum { PERF_LIVE_NONE, PERF_LIVE_MIB_CONVEYORS, PERF_LIVE_BATTALION, PERF_LIVE_WWB_ZK14,
       PERF_LIVE_RAY_ZK52, PERF_LIVE_AVIATOR, PERF_LIVE_MIB_OVERLAY, PERF_LIVE_RESTART,
       PERF_LIVE_RAY_MB2_RIPPLE, PERF_LIVE_RAY_MB2_REFLECTION, PERF_LIVE_RAY_MB2_STOCK_COPY,
       PERF_LIVE_RAY_MB2_STOCK_NO_DEPTH,
       PERF_LIVE_RAY_ROUTE_AREA, PERF_LIVE_RAY_ROUTE_MB1, PERF_LIVE_RAY_ROUTE_DROP, PERF_LIVE_RAY_ROUTE_DOG,
       PERF_LIVE_RAY_ROUTE_MB2, PERF_LIVE_RAY_ROUTE_MB2_EXIT, PERF_LIVE_RAY_ROUTE_LADDER, PERF_LIVE_RAY_ROUTE_FINAL,
       PERF_LIVE_RAY_ROUTE_EX, PERF_LIVE_RAY_ROUTE_CLEAR,
       PERF_LIVE_RAY_EX_STOCK, PERF_LIVE_RAY_EX_STILLS, PERF_LIVE_RAY_EX_NO_DASH, PERF_LIVE_RAY_EX_BOTH,
       PERF_LIVE_RAY_LASER_MB2, PERF_LIVE_RAY_LASER_MB2_HALF, PERF_LIVE_RAY_LASER_MB2_QUARTER,
       PERF_LIVE_RAY_LASER_FINAL, PERF_LIVE_RAY_LASER_FINAL_HALF, PERF_LIVE_RAY_LASER_FINAL_QUARTER,
       PERF_LIVE_RAY_LASER_MB2_BASE, PERF_LIVE_RAY_LASER_MB2_SHELL,
       PERF_LIVE_RAY_LASER_MB2_REFLECTION, PERF_LIVE_RAY_LASER_MB2_BOTH,
       PERF_LIVE_RAY_LASER_FINAL_BASE, PERF_LIVE_RAY_LASER_FINAL_SHELL,
       PERF_LIVE_BEAM_OFF, PERF_LIVE_BEAM_CUBES, PERF_LIVE_BEAM_SQUARES,
       PERF_LIVE_BEAM_SQUARES_HALF, PERF_LIVE_BEAM_SQUARES_QUARTER,
       PERF_LIVE_COLO_INSERTION, PERF_LIVE_COLO_OPENING, PERF_LIVE_COLO_LANDMARK,
       PERF_LIVE_COLO_LIFT_MOVE1, PERF_LIVE_COLO_LIFT_STOP1, PERF_LIVE_COLO_LIFT_MOVE2,
       PERF_LIVE_COLO_LIFT_STOP2, PERF_LIVE_COLO_LIFT_FINAL, PERF_LIVE_COLO_WIND,
       PERF_LIVE_COLO_ARENA_FULL, PERF_LIVE_COLO_ARENA_SIMPLE, PERF_LIVE_COLO_ARENA_OFF,
       PERF_LIVE_COLO_ARENA_TARGET, PERF_LIVE_COLO_ARENA_DIRECT, PERF_LIVE_COLO_ARENA_BATCH_FOG,
       PERF_LIVE_COLO_INTRO, PERF_LIVE_COLO_CARD, PERF_LIVE_COLO_CLOUD, PERF_LIVE_COLO_HANDOFF,
       PERF_LIVE_COLO_WURM, PERF_LIVE_COLO_RADIATION, PERF_LIVE_COLO_FINISH, PERF_LIVE_COLO_REVEAL,
       PERF_LIVE_COLO_CLEAR,
       PERF_LIVE_GAME_LANDMARK, PERF_LIVE_GAME_INTRO, PERF_LIVE_GAME_CARD, PERF_LIVE_GAME_FIGHT, PERF_LIVE_GAME_LATE,
       PERF_LIVE_GAME_FINISH, PERF_LIVE_GAME_DEFEAT, PERF_LIVE_GAME_CLEAR };
/* Whole-game test (perf_game.h): like the Colosseum route, each zone waits for its phase and samples it. */
static inline int perf_live_game(int scene) {
    return scene >= PERF_LIVE_GAME_LANDMARK && scene <= PERF_LIVE_GAME_CLEAR;
}
#define PERF_GAME_SETTLE_S 1.5f  /* after a landmark placement */
static inline int perf_live_colo_route(int scene) {
    return scene >= PERF_LIVE_COLO_INSERTION && scene <= PERF_LIVE_COLO_CLEAR;
}
static inline int perf_colo_arena_replay(int scene) {
    return scene >= PERF_LIVE_COLO_ARENA_FULL && scene <= PERF_LIVE_COLO_ARENA_BATCH_FOG;
}
static inline int perf_colo_places(int scene) {
    return scene == PERF_LIVE_COLO_LANDMARK || scene == PERF_LIVE_COLO_LIFT_MOVE1 ||
           scene == PERF_LIVE_COLO_WIND || perf_colo_arena_replay(scene);
}
/* Colosseum effects test: the phases in which Beck attacks, and the quiet end of a timed one, for effects to finish. */
#define PERF_EFFECTS_QUIET_S 3.0f
static inline int perf_effects_attacks(int scene) {
    return (scene >= PERF_LIVE_COLO_OPENING && scene <= PERF_LIVE_COLO_LIFT_FINAL) ||
           scene == PERF_LIVE_COLO_ARENA_FULL || scene == PERF_LIVE_COLO_CLOUD ||
           scene == PERF_LIVE_COLO_WURM || scene == PERF_LIVE_COLO_RADIATION || scene == PERF_LIVE_RESTART;
}
#define PERF_WWB_ZK14_Y 37377.0f
#define PERF_WWB_ZK14_Z -4352.0f
static inline int perf_live_ray_mb2(int scene) {
    return scene >= PERF_LIVE_RAY_MB2_RIPPLE && scene <= PERF_LIVE_RAY_MB2_STOCK_NO_DEPTH;
}
static inline int perf_live_ray_route(int scene) {
    return scene >= PERF_LIVE_RAY_ROUTE_AREA && scene <= PERF_LIVE_RAY_ROUTE_CLEAR;
}
static inline int perf_live_ray_ex(int scene) {
    return scene >= PERF_LIVE_RAY_EX_STOCK && scene <= PERF_LIVE_RAY_EX_BOTH;
}
static inline int perf_ray_ex_stills(int scene) {
    return scene == PERF_LIVE_RAY_EX_STILLS || scene == PERF_LIVE_RAY_EX_BOTH;
}
static inline int perf_ray_ex_no_dash(int scene) {
    return scene == PERF_LIVE_RAY_EX_NO_DASH || scene == PERF_LIVE_RAY_EX_BOTH;
}
enum { RAY_LASER_BEAM = 1, RAY_LASER_WAVES = 2 };
enum { RAY_LASER_SHELL = 1u << 0, RAY_LASER_REUSE = 1u << 1 };
static inline int perf_ray_laser_encounter(int scene) {
    if ((scene >= PERF_LIVE_RAY_LASER_MB2 && scene <= PERF_LIVE_RAY_LASER_MB2_QUARTER) ||
        (scene >= PERF_LIVE_RAY_LASER_MB2_BASE && scene <= PERF_LIVE_RAY_LASER_MB2_BOTH)) return 2;
    if ((scene >= PERF_LIVE_RAY_LASER_FINAL && scene <= PERF_LIVE_RAY_LASER_FINAL_QUARTER) ||
        (scene >= PERF_LIVE_RAY_LASER_FINAL_BASE && scene <= PERF_LIVE_RAY_LASER_FINAL_SHELL)) return 3;
    return 0;
}
static inline int perf_ray_laser_divisor(int scene) {
    if (scene == PERF_LIVE_RAY_LASER_MB2_HALF || scene == PERF_LIVE_RAY_LASER_FINAL_HALF) return 2;
    if (scene == PERF_LIVE_RAY_LASER_MB2_QUARTER || scene == PERF_LIVE_RAY_LASER_FINAL_QUARTER ||
        (scene >= PERF_LIVE_RAY_LASER_MB2_BASE && scene <= PERF_LIVE_RAY_LASER_FINAL_SHELL)) return 4;
    return 1;
}
static inline unsigned perf_ray_laser_options(int scene) {
    switch (scene) {
    case PERF_LIVE_RAY_LASER_MB2_SHELL:
    case PERF_LIVE_RAY_LASER_FINAL_SHELL: return RAY_LASER_SHELL;
    case PERF_LIVE_RAY_LASER_MB2_REFLECTION: return RAY_LASER_REUSE;
    case PERF_LIVE_RAY_LASER_MB2_BOTH: return RAY_LASER_SHELL | RAY_LASER_REUSE;
    default: return 0;
    }
}
static inline int perf_ray_laser_baseline(int scene) {
    return scene == PERF_LIVE_RAY_LASER_MB2_BASE || scene == PERF_LIVE_RAY_LASER_FINAL_BASE ||
           scene == PERF_LIVE_RAY_LASER_MB2 || scene == PERF_LIVE_RAY_LASER_FINAL;
}
enum { RAY_DIAG_RIPPLE, RAY_DIAG_CAPTURE, RAY_DIAG_RECEIVER, RAY_DIAG_COPY, RAY_DIAG_FULL, RAY_DIAG_COUNT };
enum { RAY_PASS_CAPTURE = 1, RAY_PASS_RECEIVER = 2 };
/* Dedicated MB2 passes override the manual modes; the general Vita sweep uses ripple. */
static inline unsigned perf_ray_water_passes(int vita, int live, int diagnostic) {
    if (live == PERF_LIVE_RAY_MB2_RIPPLE) return 0;
    if (!vita || perf_live_ray_mb2(live)) return RAY_PASS_CAPTURE | RAY_PASS_RECEIVER;
    switch (diagnostic) {
    case RAY_DIAG_CAPTURE: return RAY_PASS_CAPTURE;
    case RAY_DIAG_RECEIVER: return RAY_PASS_RECEIVER;
    case RAY_DIAG_COPY:
    case RAY_DIAG_FULL: return RAY_PASS_CAPTURE | RAY_PASS_RECEIVER;
    default: return 0;
    }
}
static inline int perf_live_beam(int scene) {
    return scene >= PERF_LIVE_BEAM_OFF && scene <= PERF_LIVE_BEAM_SQUARES_QUARTER;
}
/* Convergence Radiation: fixed 60 Hz ticks from the first shell, through the descent, the crossing and most of its
   second volley. Pictures of the sideways and the upward beam; the ticks around them are not timed. */
#define PERF_BEAM_TICKS 560
#define PERF_BEAM_SHOT_TICKS 10
static inline int perf_beam_shot(int tick) {
    return tick >= 72 && tick < 72 + PERF_BEAM_SHOT_TICKS ? 1 : tick >= 500 && tick < 500 + PERF_BEAM_SHOT_TICKS ? 2 : 0;
}
#define PERF_BEAM_HEADER "# R\tzone\tframes\tgpu_ms\tbeam_build_ms\tupload_kib\tbeam_tris\tbeam_tris_max\tbeam_draws\n"
static inline int perf_live_waits_for_fight(int scene) {
    return scene == PERF_LIVE_BATTALION || scene == PERF_LIVE_AVIATOR || perf_live_ray_mb2(scene) ||
           perf_live_ray_ex(scene) || perf_ray_laser_encounter(scene) || perf_live_beam(scene);
}
static inline int perf_live_ends_at_event(int scene) {
    return scene == PERF_LIVE_AVIATOR;
}
#define PERF_RAY_ZK52_Y 17872.0f
#define PERF_LIVE_HEADER "# L\tzone\tframes\tp95_interval_ms\tp99_interval_ms\tmax_interval_ms\tover_17.5ms_pct\n"
#define PERF_COLO_ARENA_WAIT_S 2.0f
#define PERF_COLO_FIGHT_DT (1.0f / 60.0f)
#define PERF_COLO_CLOUD_FRAMES (12 * 60)
#define PERF_COLO_PARTS_WARMUP 0.5f
enum { PERF_COLO_FX_BASE, PERF_COLO_FX_DETAIL, PERF_TEST_COLO_FX_ZONES };
enum { PERF_COLO_INSTANCING_BASE, PERF_COLO_INSTANCING_ON, PERF_TEST_COLO_INSTANCING_ZONES };
/* The worm's bubbles as cubes, as squares, undrawn (the most a cheaper way of drawing them can save); then cubes again. */
enum { PERF_COLO_BUBBLES_FULL, PERF_COLO_BUBBLES_REDUCED, PERF_COLO_BUBBLES_NONE, PERF_COLO_BUBBLES_REPEAT,
       PERF_TEST_COLO_BUBBLES_ZONES };
enum { COLO_PART_KEEP, COLO_PART_BACKGROUND, COLO_PART_FOREGROUND, COLO_PART_PLAYGROUND,
       COLO_PART_BODY, COLO_PART_FX_DRAW, COLO_PART_FX_BUILD, COLO_PART_BUBBLES_DRAW, COLO_PART_BUBBLES_BUILD };
enum { PERF_COLO_FIGHT_FULL, PERF_COLO_FIGHT_SIMPLE, PERF_COLO_FIGHT_OFF,
       PERF_COLO_FIGHT_REDUCED_OFF, PERF_COLO_FIGHT_SIMPLE_OLD, PERF_COLO_FIGHT_MODES };
static inline int perf_colo_fight_mode(int zone) { return zone / 2; }
#define PERF_COLO_INTERVAL_HEADER "# L\tzone\tframes\tp95_interval_ms\tp99_interval_ms\tmax_interval_ms\tover_17.5ms_pct\tp50_interval_ms\n"
#define PERF_RESTART_HEADER "# Q\tzone\trequest_to_controllable_present_ms\n"
#define PERF_RAY_WATER_HEADER "# W\tzone\tframes\treflection_frames\n"
#define PERF_RAY_EX_HEADER "# X\tzone\tinterval_fps\tmonitor_draws\tdash_batches_built\tdash_batches_kept\n"
#define PERF_RAY_EX_DT (1.0f / 60.0f)
#define PERF_RAY_EX_FRAMES (15 * 60)
#define PERF_RAY_LASER_FRAMES 156  /* 2.6 s, through the last authored wave and its fade. */
#define PERF_RAY_LASER_HEADER "# A\tzone\ttick\tinterval_ms\tgpu_wait_ms\tskin_cull_ms\tbeam_verts\twave_verts" \
                               "\twave_divisor\treduced_wave_verts\tshell\treuse\tcapture\treceiver\n" \
                               "# K\tzone\tframes\tcapture_frames\n"
/* SCENE zones: the build starts a scripted scene and holds it once it reaches the zone's hold time. */
enum { PERF_SCENE_NONE, PERF_SCENE_RT_CARRIER, PERF_SCENE_RT_EVENT, PERF_SCENE_RT_FIRE, PERF_SCENE_MINE_DRILL,
       PERF_SCENE_MINE_ROCKS, PERF_SCENE_RT_FIGHT, PERF_SCENE_CITY_ROAD0, PERF_SCENE_CITY_ROAD1, PERF_SCENE_CITY_ROAD2,
       PERF_SCENE_TUNNEL, PERF_SCENE_MINE_PATROLS, PERF_SCENE_MINE_ELECTRIC, PERF_SCENE_MINE_WEAK, PERF_SCENE_MINE_BUDGET,
       PERF_SCENE_FACTORY_VISUAL, PERF_SCENE_FACTORY_BENCH,
       PERF_SCENE_FACTORY_BG, PERF_SCENE_FACTORY_CARD };
/* BOSS zones' `scene`: the fight (City: its intro skipped), or an arena boss's intro / card held once it shows. */
enum { PERF_BOSS_FIGHT, PERF_BOSS_INTRO, PERF_BOSS_CARD };
/* PLACE zones' `scene`: Beck stands, or fires the buster as fast as it reloads; FLYERS: Zk07s fly and shoot in front of
   him (PERF_FLYERS kept alive); KILL: both, so the Zk07s explode. */
enum { PERF_PLACE_STAND, PERF_PLACE_FIRE, PERF_PLACE_FLYERS, PERF_PLACE_KILL };
#define PERF_FLYERS 2
#define PERF_ROAD_HOLD 4.5f
/* The road collapses also split their effect fill: flames off, explosions off, everything but flames off. */
#define PERF_ROAD_VARIANTS (1u << PERF_VAR_NO_FLAME | 1u << PERF_VAR_NO_EXPLODE | 1u << PERF_VAR_SMOKE_OFF)
/* NO_BLOOM: g_bloom off; NO_FX / QUARTER: the DIAG_NO_FX / DIAG_QUARTER renderer bits (centre quarter of the screen
   only: what fill rate costs); NO_AMBIENT: the level's own emitters (background fires, smoke) not drawn; NO_LAMPS:
   street and boss-room lamps off; NO_DYN: projectile/explosion lights off; NO_LEVEL: no level batches but the sky;
   NO_FAR: no level batches centred beyond PERF_TEST_FAR (the distant terrain: many triangles, few pixels).
   NO_FLAME: no FLAME sprites; NO_SMOKE: no other low-res effect sprites; FLAME75: each FLAME draw's first 3/4 only.
   NO_GLOW: bloom on, but the electric effects are not redrawn into its extract target. TARGET_ONLY: no bloom, but the
   scene still renders into the full-screen target and is composited (the colour grading path, identity off-grade).
   NO_BLUR: bloom without its blur pass (the combine reads the extract target). DYN_PASS: the projectile lights
   drawn by their additive pass alone (the base pass does not shade them). REAL_FAR: the City's far blocks drawn as
   geometry instead of the background picture. SMOKE_OFF: no effect sprites but the FLAME ones. NO_EXPLODE: no
   EXPLOSION sprites. Hub-only NO_CHARS / NO_UI omit the lab actors / hub artwork; NO_LEVEL omits the lab room.
   NO_DYN2: the Prison's two-light groups use the padded four-light shader (same lights, passes and depth).
   SIX_LIGHTS: the Prison elevator uses its six original lamps instead of the broad replacement.
   BROAD_PASS: the single broad elevator lamp uses its original separate additive pass.
   PIXEL_LIGHT: the broad elevator lamp uses the previous per-pixel base-pass lighting.
   FULL_BLOOM: the lowered elevator uses the original 16-tap extract and 25-fetch blur.
   NO_COMBAT_FX: Factory bloom off with gameplay particle draws omitted; simulation, FX buffers and ambient stay on.
   On the Factory card, NO_UI omits only the card movie's draws.
   MSAA needs a restart, so it is not a variant. */
enum { PERF_VAR_BASE, PERF_VAR_NO_BLOOM, PERF_VAR_NO_FX, PERF_VAR_NO_AMBIENT, PERF_VAR_NO_LAMPS, PERF_VAR_NO_DYN,
       PERF_VAR_NO_LEVEL, PERF_VAR_NO_FAR, PERF_VAR_QUARTER, PERF_VAR_NO_FLAME, PERF_VAR_NO_SMOKE, PERF_VAR_FLAME75,
       PERF_VAR_NO_GLOW, PERF_VAR_TARGET_ONLY, PERF_VAR_NO_BLUR, PERF_VAR_DYN_PASS, PERF_VAR_REAL_FAR, PERF_VAR_SMOKE_OFF,
       PERF_VAR_NO_EXPLODE, PERF_VAR_NO_CHARS, PERF_VAR_NO_UI, PERF_VAR_NO_DYN2, PERF_VAR_SIX_LIGHTS,
       PERF_VAR_BROAD_PASS, PERF_VAR_PIXEL_LIGHT, PERF_VAR_FULL_BLOOM, PERF_VAR_SIMPLE_BLOOM,
       PERF_VAR_NO_COMBAT_FX, PERF_VAR_FACTORY_FAST, PERF_VAR_FACTORY_FAST_EXHAUST,
       PERF_VAR_FACTORY_FAST_NO_PROPS, PERF_VAR_FACTORY_FAST_REPEAT, PERF_VARIANTS };
#define PERF_VARIANTS_HUB (1u << PERF_VAR_BASE | 1u << PERF_VAR_NO_CHARS | 1u << PERF_VAR_NO_LEVEL | \
                           1u << PERF_VAR_NO_UI | 1u << PERF_VAR_QUARTER)
enum { PERF_HUB_CALL, PERF_HUB_MAP, PERF_HUB_WHITE, PERF_HUB_CARDS, PERF_HUB_PAN, PERF_HUB_SCROLL,
       PERF_HUB_RAPID, PERF_HUB_ACTIONS };
#define PERF_VARIANTS_CITY 0x1c12fu        /* base, no_bloom, no_fx, no_ambient, no_dyn, quarter, no_blur, dyn_pass,
                                              real_far */
#define PERF_VARIANTS_RADIO_TOWER 0xfc7u   /* base, no_bloom, no_fx, no_level, no_far, quarter, no_flame, no_smoke,
                                              flame75 */
#define PERF_VARIANTS_ARENA 0x416fu        /* base, no_bloom, no_fx, no_ambient, no_dyn, no_level, quarter, no_blur */
#define PERF_VARIANTS_PRISON (PERF_VARIANTS_ARENA | 1u << PERF_VAR_SIX_LIGHTS | 1u << PERF_VAR_BROAD_PASS | \
                             1u << PERF_VAR_PIXEL_LIGHT | 1u << PERF_VAR_FULL_BLOOM)
#define PERF_VARIANTS_POWER_PLANT 0x8127u  /* base, no_bloom, no_fx, no_dyn, quarter, dyn_pass */
#define PERF_VARIANTS_POWER_PLANT_BLOOM (1u << PERF_VAR_BASE | 1u << PERF_VAR_TARGET_ONLY | \
                                        1u << PERF_VAR_FULL_BLOOM | 1u << PERF_VAR_SIMPLE_BLOOM)
#define PERF_VARIANTS_FACTORY (1u << PERF_VAR_BASE | 1u << PERF_VAR_NO_BLOOM | 1u << PERF_VAR_TARGET_ONLY | \
                               1u << PERF_VAR_SIMPLE_BLOOM | 1u << PERF_VAR_NO_COMBAT_FX)
#define PERF_VARIANTS_FACTORY_BG (1u << PERF_VAR_BASE | 1u << PERF_VAR_FACTORY_FAST | \
                                  1u << PERF_VAR_FACTORY_FAST_EXHAUST | 1u << PERF_VAR_FACTORY_FAST_NO_PROPS | \
                                  1u << PERF_VAR_FACTORY_FAST_REPEAT)
/* What the slowest whole-game scenes cost without effects, bloom or dynamic lights, and at a quarter of the pixels. */
#define PERF_VARIANTS_COMPARE (1u << PERF_VAR_BASE | 1u << PERF_VAR_NO_BLOOM | 1u << PERF_VAR_NO_FX | \
                               1u << PERF_VAR_NO_DYN | 1u << PERF_VAR_QUARTER)
#define PERF_FACTORY_DT (1.0f / 60.0f)
#define PERF_FACTORY_SECONDS 8.0f
static inline int perf_factory_scene(int scene) {
    return scene == PERF_SCENE_FACTORY_VISUAL || scene == PERF_SCENE_FACTORY_BENCH ||
           scene == PERF_SCENE_FACTORY_BG || scene == PERF_SCENE_FACTORY_CARD;
}
static inline int perf_mine_fx_scene(int scene) {
    return scene == PERF_SCENE_MINE_ELECTRIC || scene == PERF_SCENE_MINE_WEAK;
}
#define PERF_TEST_FAR 20000.0f
enum { PERF_PHASE_ENTER, PERF_PHASE_WAIT, PERF_PHASE_SETTLE, PERF_PHASE_RAY_PROBE, PERF_PHASE_GAP,
       PERF_PHASE_MEASURE, PERF_PHASE_DONE };

#define PERF_TEST_SETTLE_S 3.0f     /* after a placement: camera, enemies and effects come in */
#define PERF_TEST_VARIANT_S 1.0f    /* after a variant switch, before the screenshot */
#define PERF_TEST_GAP_S 0.3f        /* the screenshot's card write is not measured */
#define PERF_RAY_MB2_SHOT_S 1.0f     /* capture after the intro fade, before the timed fight sample */
#define PERF_TEST_MEASURE_S 4.0f
#define PERF_TEST_WAIT_S 60.0f      /* the boss intro or the finisher did not come: skip the zone */
#define PERF_TEST_SCENE_WAIT_S 90.0f
#define PERF_TEST_SLOW_MS 17.5f
/* FINISH zones: the kill room stands still at this finisher time (tutorial_boss.h BOSS_FINISH, 5 s long), its camera
   and effects included: the Xel cloud's fill peaks near its end. */
#define PERF_TEST_FINISH_HOLD 4.5f

typedef struct {
    const char *name;
    int kind;
    float y, z;  /* Placement at Beck's feet (ignored in live continuation windows); SCENE (0, 0): no placement */
    int scene;   /* SCENE: PERF_SCENE_*; BOSS: PERF_BOSS_*; HUB: PERF_HUB_*; LIVE: PERF_LIVE_* */
    float hold;  /* SCENE: hold time; HUB / LIVE: measurement duration; COLO / GAME+0: until the observed event ends */
} PerfTestZone;

enum {
    PERF_TEST_HUB_ZONE_COUNT = 8,
    PERF_TEST_CITY_ZONES = 20,
    PERF_TEST_MIB_ZONES = 7,
    PERF_TEST_RADIO_TOWER_ZONES = 5,
    PERF_TEST_OIL_ZONES = 5,
    PERF_TEST_POWER_PLANT_ZONES = 18,
    PERF_TEST_MINE_ZONES = 8,
    PERF_TEST_WATER_WORKS_ZONES = 4,
    PERF_TEST_HIGHWAY_ZONES = 6,
    PERF_TEST_PRISON_ZONES = 1,
    PERF_TEST_FACTORY_ZONES = 3,
    PERF_TEST_FACTORY_BG_ZONES = 1,
    PERF_TEST_RAY_ZONES = 4,
    PERF_TEST_RAY_PORT_ZONES = 2,
    PERF_TEST_RAY_ROUTE_ZONES = 20,
    PERF_TEST_COLO_ROUTE_ZONES = 28,
    PERF_TEST_COLO_EFFECTS_ZONES = 28,
    PERF_TEST_COLO_ARENA_ZONES = 4,
    PERF_TEST_COLO_FIGHT_ZONES = PERF_COLO_FIGHT_MODES * 2,
    PERF_TEST_COLO_PARTS_ZONES = 15,
    PERF_TEST_RAY_EX_ZONES = 4,
    PERF_TEST_RAY_LASER_ZONES = 6,
#ifdef __vita__
    PERF_TEST_BEAM_ZONES = 9,
#else
    PERF_TEST_BEAM_ZONES = 10,
#endif
    PERF_POWER_PLANT_GENERATOR = 8, PERF_TEST_POWER_PLANT_BLOOM_ZONES = 2,
};

extern const PerfTestZone PERF_TEST_HUB_ZONES[];
extern const PerfTestZone PERF_TEST_CITY[];
extern const PerfTestZone PERF_TEST_MIB[];
extern const PerfTestZone PERF_TEST_RADIO_TOWER[];
extern const PerfTestZone PERF_TEST_OIL[];
extern const PerfTestZone PERF_TEST_POWER_PLANT[];
extern const PerfTestZone PERF_TEST_MINE[];
extern const PerfTestZone PERF_TEST_WATER_WORKS[];
extern const PerfTestZone PERF_TEST_HIGHWAY[];
extern const PerfTestZone PERF_TEST_PRISON[];
extern const PerfTestZone PERF_TEST_FACTORY[];
extern const PerfTestZone PERF_TEST_FACTORY_BG[];
extern const PerfTestZone PERF_TEST_RAY[];
extern const PerfTestZone PERF_TEST_RAY_ROUTE[];
extern const PerfTestZone PERF_TEST_COLO_ROUTE[];
extern const PerfTestZone PERF_TEST_COLO_EFFECTS[];
extern const PerfTestZone PERF_TEST_COLO_ARENA[];
extern const PerfTestZone PERF_TEST_COLO_FIGHT[];
extern const PerfTestZone PERF_TEST_COLO_PARTS[];
extern const PerfTestZone PERF_TEST_COLO_CLOUD_FX[PERF_TEST_COLO_FX_ZONES];
extern const PerfTestZone PERF_TEST_COLO_CLOUD_INSTANCING[PERF_TEST_COLO_INSTANCING_ZONES];
extern const PerfTestZone PERF_TEST_COLO_BUBBLES[PERF_TEST_COLO_BUBBLES_ZONES];
extern const uint8_t PERF_COLO_PARTS_OMIT[PERF_TEST_COLO_PARTS_ZONES];
extern const PerfTestZone PERF_TEST_RAY_EX[];
extern const PerfTestZone PERF_TEST_RAY_LASER[];
extern const PerfTestZone PERF_TEST_RAY_LASER_RESOLUTION[];
extern const PerfTestZone PERF_TEST_BEAM[];

#define PERF_TEST_POWER_PLANT_BLOOM (&PERF_TEST_POWER_PLANT[PERF_POWER_PLANT_GENERATOR])
#define PERF_RAY_PROBE_SHOT_TICK 4
#define PERF_RAY_PROBE_END_TICK (PERF_RAY_PROBE_SHOT_TICK + 1)

/* One presented frame. */
typedef struct {
    float frame_ms, logic_ms, wait_ms, skin_ms, draw_ms, y, z;
    unsigned draws, triangles, fx_vertices;
    int enemies;
    int fight, finish;  /* the boss is in its fight / its finisher */
    int held;           /* the requested scene reached its hold time / the requested boss part shows */
    float pre_ms, present_ms, hub_room_ms, hub_actors_ms, hub_ui_ms;
    unsigned bg_draws, bg_tris, bg_poses, bg_simple_draws;
    uint64_t interval_us, restart_us;
    int live_event;     /* Ray route: handoff ready; Colosseum / whole game: this frame belongs to the requested phase. */
    int ray_reflection, ray_capture, ray_ex_transform;
    unsigned ray_monitor_draws, ray_dash_built, ray_dash_kept;
} PerfTestFrame;

/* What the build does after this frame. */
typedef struct {
    int place;           /* put Beck at y, z (feet) and snap the camera */
    float y, z;
    int skip_boss;       /* skip the boss intro scenes as X would */
    int boss_hold;       /* PERF_BOSS_INTRO / CARD: freeze the arena boss's intro once that part shows */
    int kill_boss;       /* the boss dies (BossBeforeDying) */
    int hold_finish;     /* hold the finisher at PERF_TEST_FINISH_HOLD */
    int scene_start;     /* start `scene` this frame */
    int scene;           /* PERF_SCENE_*: hold it once it reaches `hold` */
    int live;            /* PERF_LIVE_* for the next frame, set on ENTER even when not placing */
    float hold;
    int variant;         /* PERF_VAR_*: renderer state for the next frame */
    int fire;            /* PERF_PLACE_FIRE / KILL zone: Beck shoots */
    int flyers;          /* PERF_PLACE_FLYERS / KILL zone: keep this many Zk07s in front of Beck */
    char shot[48];       /* screenshot name suffix, "" = none */
    int ray_capture_shot; /* also save the raw reflection target */
    const char *line;    /* a T line for the trace, NULL = none */
    int done;            /* finished: restore the settings and leave the stage */
} PerfTestOut;

typedef struct {
    int active, baseline_only, report_intervals;
    int comparisons;  /* whole-game test: perf_test_comparison zones also run its variants, despite baseline_only */
    int p50_rows;  /* every L row ends with its median, as the Colosseum's do */
    const PerfTestZone *zones;
    int zone_count, zone, variant, phase;
    unsigned variants;  /* bit per PERF_VAR_*; base is always measured */
    float t;
    unsigned frames, slow;
    double sum_frame, sum_logic, sum_wait, sum_skin, sum_draw, sum_draws, sum_tris, sum_fx, sum_enemies;
    float max_ms;
    unsigned max_fx;
    double sum_pre, sum_present, sum_hub_room, sum_hub_actors, sum_hub_ui;
    unsigned sum_bg_draws, sum_bg_tris, sum_bg_poses, sum_bg_simple_draws;
    PerfLog timing;
    unsigned over_60hz, ray_reflection_frames, ray_capture_frames;
    unsigned ray_monitor_draws, ray_dash_built, ray_dash_kept;
    int live_seen, ray_probe_frames, intervals_clipped, beam_tick;
    size_t ray_ex_report_size;
    char line[768];  /* Both EX phase summaries are written together, after timing. */
} PerfTest;

/* Pyrogen's defeat scene and the City's third road collapse: both stand still long enough to compare. */
static inline int perf_test_comparison(const PerfTestZone *z) {
    return (z->kind == PERF_TEST_LIVE && z->scene == PERF_LIVE_GAME_DEFEAT) ||
           (z->kind == PERF_TEST_SCENE && z->scene == PERF_SCENE_CITY_ROAD2);
}

const char *perf_test_variant_name(int variant);
void perf_test_start(PerfTest *t, const PerfTestZone *zones, int count, unsigned variants);
unsigned perf_test_variants_at(const PerfTest *t, int zone);
int perf_test_variants_count(unsigned variants);
int perf_test_variant_count(const PerfTest *t);
int perf_test_variant_index(const PerfTest *t);
int perf_test_shot_soon(const PerfTest *t);
const char *perf_test_header(int factory);
void perf_test_frame(PerfTest *t, const PerfTestFrame *f, float dt, PerfTestOut *out);

static inline int perf_test_ray_probe(const PerfTest *t) {
    return t->active && t->phase == PERF_PHASE_RAY_PROBE && t->ray_probe_frames > 0;
}

#endif
