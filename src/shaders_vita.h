#ifndef MN9_SHADERS_VITA_H
#define MN9_SHADERS_VITA_H
#include <psp2/gxm.h>
#include "trinity_shader.h"

/* Runtime-compiled shaders. Lit: diffuse(TEXUNIT0) * lightmap(TEXUNIT1) * uTint. tint_masked: texture * uTint with
   alpha test (pairs with vita2d's texture_v). particle_v/f: position, texcoord, U8N colour; premultiplied output.
   sun_v/f: lit plus the per-pixel sun (MN9S; shadow map TEXUNIT2, stream 1 U16N shadow UV + N.L).
   roof_v/roof_f: painted-roof material (8 textures; stream 2 tangent frames).
   fx_flame_v/f, fx_smoke_v/f: ported particle materials (FxVertex; smoke scroll is a vertex uniform).
   sky_v/f: sky material with scrolling clouds (LevelVertex position + uv0; scroll is a vertex uniform).
   led_f, holo_f: LED board and hologram poster materials (src/material_fx.h; pair with lit_v).
   spot_v/f: street light pass (src/street_lights.h; LevelVertex stream, additive).
   char_photon_f: character toon shading with colour tint and photon glow (diffuse TEXUNIT0, shade LUT TEXUNIT1 at
   uv1; pairs with lit_v).
   monitor_v, monitor_news_f, monitor_plain_f: Gm12 big monitor (src/tutorial_monitor.h; LevelVertex stream). */
typedef struct {
    const SceGxmProgram *vertex, *fragment, *fragment_masked, *tint_masked, *particle_vertex, *particle_fragment;
    const SceGxmProgram *sun_vertex, *sun_fragment, *sun_fragment_masked, *roof_vertex, *roof_fragment;
    const SceGxmProgram *flame_vertex, *flame_fragment, *smoke_fragment, *sky_fragment, *led_fragment, *holo_fragment;
    const SceGxmProgram *spot_vertex, *spot_fragment, *sky_vertex, *smoke_vertex, *char_fragment;
    const SceGxmProgram *monitor_vertex, *monitor_news, *monitor_plain;
    const SceGxmProgram *explosion_fragment;  /* fx_explosion_sqv_f: eff_Explosion3_m (pairs with fx_flame_v) */
    /* sun_emissive_f / lit_emissive_f: sun_f / lit_f plus emission (TEXUNIT3 / TEXUNIT2 at uv0) * uEmissive. */
    const SceGxmProgram *sun_emissive, *lit_emissive;
   const SceGxmProgram *beam_fragment;
      const SceGxmProgram *lab_fragment;
    const SceGxmProgram *spot2_fragment, *spot2_vertex;  /* two point lights in one street light pass */
   const SceGxmProgram *belt_vertex;
    const SceGxmProgram *char_glass;  /* char_glass_f: char_photon_f for blended ph_Glass sections */
    /* sky01_v / sky01_disc_f: M_MN_Sky01 colour table, scrolling cloud masks and the per-pixel sun (src/sky.h). */
    const SceGxmProgram *sky01_vertex, *sky01_fragment;
    const SceGxmProgram *fog_fragment;  /* fog_sheet_f: MN_Fogsheet's panning noise (src/material_fx.h; pairs with lit_v) */
    const SceGxmProgram *dyn4_fragment; /* dyn4_f: four projectile point lights per pass (pairs with spot_v) */
    const SceGxmProgram *energy_fragment; /* energy_flow3_f: BATCH_ENERGY (pairs with lit_v) */
    const SceGxmProgram *pipe_glow_fragment; /* pipe_glow_f: BATCH_PIPE_GLOW (pairs with lit_v) */
    const SceGxmProgram *challenge_box_fragment; /* challenge_box_f: BATCH_CHALLENGE_BOX (pairs with lit_v) */
    const SceGxmProgram *fountain_fragment; /* fountain_f: BATCH_FOUNTAIN (pairs with lit_v) */
    const SceGxmProgram *dyn1_fragment; /* dyn1_f: dyn4_f for a pass with one light (pairs with spot_v) */
    const SceGxmProgram *fire_fragment; /* fx_fire_f: particle_f with flame opacity (pairs with particle_v) */
    const SceGxmProgram *char_skin_vertex; /* char_skin_v: GPU character skinning (lit_v's outputs) */
    /* lit_fog_f / lit_fog_masked_f / lit_fog_emissive_f: the lit programs under the level's height fog (uFog). */
    const SceGxmProgram *lit_fog, *lit_fog_masked, *lit_fog_emissive;
    const SceGxmProgram *colo_fog_fragment; /* camera-relative height fog on the Trinity backdrop; pairs with spot_vertex */
    const SceGxmProgram *fog_vertex; /* fog_sheet_v: lit_v plus the view ray for fog_sheet_f's falloff */
   const SceGxmProgram *grade_fragment;
      const SceGxmProgram *bloom_extract, *bloom_blur, *bloom_combine;
    const SceGxmProgram *bloom_plain; /* bloom_combine without the grading LUT (ungraded stages) */
    const SceGxmProgram *bloom_extract4; /* the 4-tap extract: fallback for bloom_extract */
    const SceGxmProgram *xell_fragment, *xell_vertex; /* FX_MAT_XELL_SPACE, the finisher tunnel */
    const SceGxmProgram *ray_space_fragment, *ray_space_vertex; /* FX_MAT_RAY_SPACE, Ray's (TEXUNIT1: gradation) */
    const SceGxmProgram *ray_beam_fragment; /* FX_MAT_RAY_BEAM (pairs with flame_vertex) */
    const SceGxmProgram *electric_vertex, *electric_fragment; /* FX_MAT_ELECTRIC (TEXUNIT1: LOD-biased pattern) */
    const SceGxmProgram *pyro_vertex, *pyro_fragment; /* FX_MAT_PYRO_WALL (TEXUNIT1: detail mask) */
    const SceGxmProgram *electric_glow; /* FX_MAT_ELECTRIC's HDR radiance into the bloom target */
    /* lit_dyn4_f / lit_dyn1_f (+ _masked): lit_f with up to four / one projectile lights (pair with spot_v) */
    const SceGxmProgram *lit_dyn4, *lit_dyn4_masked, *lit_dyn1, *lit_dyn1_masked;
    /* sun_f with the projectile lights folded in (runtime-sun batches); sun_spot_v adds vWorld to sun_split_v. */
    const SceGxmProgram *sun_spot_vertex, *sun_dyn4, *sun_dyn4_masked, *sun_dyn1, *sun_dyn1_masked;
    const SceGxmProgram *hud_aurora; /* continuous HUD charge field, pairs with vita2d's texture_v */
    const SceGxmProgram *dyn4_opaque, *dyn1_opaque; /* no discard: opaque light passes retain early depth rejection */
    const SceGxmProgram *dyn2_opaque, *dyn2_masked; /* two active lights, without the four-light pass's idle slots */
    const SceGxmProgram *prison_vertex, *prison_fragment, *prison_masked;
    const SceGxmProgram *bloom_prison;
#ifdef MN9_PORT
    const SceGxmProgram *ray_water_vertex, *ray_water_fragment; /* HQ water material; Vita uses the stock texture program. */
    const SceGxmProgram *wwb_refract_fragment; /* scene colour and depth, drawn on the reservoir sheets */
#endif
    const SceGxmProgram *ray_wave_fragment; /* bs20_ShockWave_m, pairs with flame_vertex */
    const SceGxmProgram *ray_monitor_fragment;
    const SceGxmProgram *ray_helmet_fragment; /* Pl03_Eff1 animated cutout, pairs with texture_v or char_skin_v */
    const SceGxmProgram *ray_cloak_fragment; /* W08 foreground, pairs with lit_v or char_skin_v */
    const SceGxmProgram *ray_ice_fragment; /* Ray's playable bs02_ice_m, pairs with flame_vertex */
    const SceGxmProgram *bs16_puck_fragment; /* Bs10_Gimmick, pairs with flame_vertex */
    const SceGxmProgram *ray_cloak_flash_fragment; /* eff_stUp_m, pairs with flame_vertex */
    const SceGxmProgram *trinity_xel_fragment; /* bs13_piece_m, pairs with flame_vertex or trinity_xel_instance_vertex */
    const SceGxmProgram *trinity_xel_instance_vertex; /* optional; aEye = mesh-space eye xyz + legacy scale */
    const SceGxmProgram *trinity_fragment; /* every BS13 material kind, CPU or GPU skin: the fallback for trinity_fast */
    const SceGxmProgram *petal_fragment; /* the flowers Trinity comes out of; pairs with lit_v or char_skin_v */
    const SceGxmProgram *trinity_skin_vertex, *trinity_fast[TRINITY_FAST_PROGRAMS]; /* trinity_shader.h, GPU skin only */
    const SceGxmProgram *colo_wall; /* colo_fog_fragment's glowing walls alone, with a cheaper gamma */
    const SceGxmProgram *lit_glow[2][2]; /* [fogged][glows - 1]: lit_f / lit_fog_f plus Level.glow_slot's overlays */
    const SceGxmProgram *fx_mesh_vertex; /* particle_vertex for FxMeshRecord instances, pairs with particle_fragment */
    const SceGxmProgram *char_solid; /* char_fragment without the cutoff, pairs with char_skin_v */
    const SceGxmProgram *updraft_fragment; /* eff_antigravity_m, pairs with particle_vertex */
    /* Convergence Radiation, instanced (bs13_stream.h); the trail and squares pair with particle_fragment. */
    const SceGxmProgram *beam_box_vertex, *beam_trail_vertex, *beam_square_vertex, *beam_box_fragment, *beam_square_fragment;
#ifdef MN9_PORT
    const SceGxmProgram *colo_grade_fragment; /* MN_OverlayColo00_INST, requires a sampleable depth surface */
#endif
   char status[320];
} LitShaders;

/* Loads the cached .gxp files from ux0:data/mn9vita/shaders, or compiles them with libshacccg.suprx and caches them.
   Returns 0 when lighting programs are available; otherwise status says why.
   Individual particle/masked slots remain usable even when lighting is unavailable. */
int lit_shaders_load(LitShaders *s);

#if defined(MN9_PORT) && defined(__APPLE__)
/* Standalone Ray wave diagnostic: pairs with flame_vertex, atlas on unit 0, stock uWave uniform. */
const SceGxmProgram *mn9_ray_wave_baked_fragment(void);
#endif

#ifdef __vita__
/* Only reports when compiling cache misses: 0 before the loop, then one update per compile attempt. */
typedef void (*ShaderLoadProgress)(void *user, unsigned done, unsigned total);
int lit_shaders_load_with_progress(LitShaders *s, ShaderLoadProgress report, void *user);
#endif

#endif
