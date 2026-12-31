//! Levels (tools/export_level.py `Exporter.export`): streamed map geometry with lightmaps, baked or runtime
//! sun, emissive overlays, coplanar lifting, collision segments, volumes, lights, movers -> MN9L v5.
// The loops mirror numpy's element order on purpose; tuple types mirror the Python records.
#![allow(
    clippy::type_complexity,
    clippy::needless_range_loop,
    clippy::neg_cmp_op_on_partial_ord
)]

use std::collections::HashMap;
use std::rc::Rc;

use super::character::{matmul4, rows_matmul4};
use super::exporter::{
    array, fixed_value, int_array, name_value, object_value, sample_wrap, transform, Exporter, FLAG_ADDITIVE,
    FLAG_ALPHA, FLAG_BELT_DRIVEN, FLAG_BELT_QUARTER, FLAG_BELT_V, FLAG_FOG, FLAG_TWO_SIDED,
    FLAG_UNDER_ACTORS, FMT_DXT1, FMT_DXT5, FMT_RGBA8, TEXTURE_CAPTURE,
    TEXTURE_FRAMES, TEXTURE_RAY_MONITOR_MASK, Ref, Texels,
};
use super::stage_select::inv3;
use super::Context;
use crate::image::{Filter, Image};
use crate::ue3::assets::{component_lightmap, LightMap, StaticMesh, Texture};
use crate::ue3::dxt::decode_dxt;
use crate::ue3::package::{Package, Props, Reader, Value};

#[path = "level_extra.rs"]
mod extra;
#[path = "level_glows.rs"]
mod glows;
#[path = "highway_level.rs"]
mod highway;
#[path = "lab_level.rs"]
mod lab;
#[path = "level_lights.rs"]
mod lights;
#[path = "level_shaft.rs"]
mod shaft;
pub use lab::run_laboratory;
pub use shaft::run_color_grading;

/// Per-vertex s.x of the light beam texture for a camera straight in front (-X), v clamped off the wrap.
/// M_WWB_TankAlpha00: u = |world N.x| (facing the camera), v = (N.z + 1) / 2 into the baked Fresnel table; with an eye,
/// u = |N.V| towards it (glass seen at an angle, e.g. a room's side walls).
fn glass_uv(
    uv0: &mut [[f32; 2]],
    tris: &[[i64; 3]],
    mesh: &StaticMesh,
    world: &[[f64; 4]; 4],
    pos: &[[f32; 3]],
    eye: Option<[f64; 3]>,
) {
    let rot: [[f64; 3]; 3] = std::array::from_fn(|i| std::array::from_fn(|j| world[i][j]));
    let inv = inv3(rot);
    let mut used: Vec<i64> = tris.iter().flatten().copied().collect();
    used.sort_unstable();
    used.dedup();
    for v in used {
        let v = v as usize;
        let n0 = [0, 1, 2].map(|k| mesh.normals[v][k] as f64 / 127.5 - 1.0);
        let n: [f64; 3] = std::array::from_fn(|j| (0..3).map(|k| n0[k] * inv[j][k]).sum());
        let len = (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt().max(1e-6);
        let n = n.map(|c| c / len);
        let facing = match eye {
            Some(e) => {
                let d: [f64; 3] = std::array::from_fn(|k| e[k] - pos[v][k] as f64);
                let dl = (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]).sqrt().max(1e-6);
                ((n[0] * d[0] + n[1] * d[1] + n[2] * d[2]) / dl).abs().min(1.0)
            }
            None => n[0].abs(),
        };
        uv0[v] = [facing as f32, ((n[2] + 1.0) * 0.5) as f32];
    }
}

fn beam_uv(uv0: &mut [[f32; 2]], tris: &[[i64; 3]], mesh: &StaticMesh, world: &[[f64; 4]; 4]) {
    let mut used: Vec<i64> = tris.iter().flatten().copied().collect();
    used.sort_unstable();
    used.dedup();
    let rot: [[f64; 3]; 3] = std::array::from_fn(|i| std::array::from_fn(|j| world[i][j]));
    let inv = inv3(rot);
    let lo = 0.5 / 128.0;
    for v in used {
        let v = v as usize;
        let n0 = [0, 1, 2].map(|k| mesh.normals[v][k] as f64 / 127.5 - 1.0);
        let t0 = [0, 1, 2].map(|k| mesh.tangents[v][k] as f64 / 127.5 - 1.0);
        let mut n: [f64; 3] = std::array::from_fn(|j| {
            let mut s = 0.0;
            for k in 0..3 {
                s = n0[k].mul_add(inv[j][k], s);
            }
            s
        });
        let mut t: [f64; 3] = std::array::from_fn(|j| {
            let mut s = 0.0;
            for k in 0..3 {
                s = t0[k].mul_add(rot[k][j], s);
            }
            s
        });
        let len = ((n[0] * n[0] + n[1] * n[1]) + n[2] * n[2]).sqrt().max(1e-6);
        n = n.map(|c| c / len);
        let dot = (t[0] * n[0] + t[1] * n[1]) + t[2] * n[2];
        t = std::array::from_fn(|k| t[k] - n[k] * dot);
        let len = ((t[0] * t[0] + t[1] * t[1]) + t[2] * t[2]).sqrt().max(1e-6);
        t = t.map(|c| c / len);
        // Dot products with the view direction (-1, 0, 0), in numpy's order.
        let tz = (-n[0] + n[1] * 0.0) + n[2] * 0.0;
        let tv = (-t[0] + t[1] * 0.0) + t[2] * 0.0;
        let s = -tv / (0.9 * (tz + 9.0)).sqrt() + 0.5;
        uv0[v][0] = s.clamp(lo, 1.0 - lo) as f32;
        uv0[v][1] = uv0[v][1].clamp(lo as f32, (1.0 - lo) as f32);
    }
}

#[test]
fn quality_preserves_source_lightmaps_without_changing_standard_shrink() {
    let fixture = super::quality_tests::Fixture::new();
    for quality in [super::Quality::Standard, super::Quality::High] {
        let ctx = Context {
            source: super::Source {
                root: fixture.0.clone(),
                cooked: fixture.0.clone(),
                platform: super::Platform::Linux,
                dlc: Vec::new(),
            },
            resolver: crate::ue3::resolver::Resolver::new(&fixture.0).unwrap(),
            out: fixture.0.clone(),
            languages: Default::default(),
            quality,
            ray_reflection: false,
            report: super::console_report(true),
            span: [std::sync::atomic::AtomicU32::new(0), std::sync::atomic::AtomicU32::new(0)],
        };
        let level = Level::new(&ctx, Options { lightmap_max: 8, ..Options::default() });
        let light = level.shrink(Img3 { w: 16, h: 8, data: vec![[0.25, 0.5, 0.75]; 16 * 8] });
        assert_eq!((light.w, light.h), if quality == super::Quality::High { (16, 8) } else { (8, 4) });
        assert!(light.data.iter().all(|p| *p == [0.25, 0.5, 0.75]));
    }
}

fn set_emissive_bloom_alpha(rgba: &mut [u8], tint: [f64; 3]) {
    // The additive draw leaves RGB independent of alpha. Match the bloom extract's squared display-space
    // response so an opaque black emission texel no longer lets bright diffuse light into bloom.
    for px in rgba.chunks_exact_mut(4) {
        let peak = (0..3)
            .map(|k| f64::from(px[k]) * tint[k])
            .fold(0.0, f64::max);
        px[3] = (peak * peak / 255.0).round().min(255.0) as u8;
    }
}

#[test]
fn emissive_bloom_alpha_tracks_tinted_emission_without_changing_rgb() {
    let mut rgba = [
        0, 0, 0, 255, 0, 128, 0, 255, 255, 0, 0, 255, 255, 255, 255, 255,
    ];
    set_emissive_bloom_alpha(&mut rgba, [0.533, 1.086, 0.696]);
    assert_eq!(
        rgba,
        [0, 0, 0, 0, 0, 128, 0, 76, 255, 0, 0, 72, 255, 255, 255, 255]
    );
}

/// stages/<name>/level.bin: sun baked into the lightmaps, the opening spawn first.
pub fn run_stage_levels(ctx: &Context) -> Result<(), String> {
    let mut failures = Vec::new();
    let stages = super::stages::STAGES;
    // Development: MN9_STAGES=wwb,egp limits the job to those stages.
    let only = std::env::var("MN9_STAGES").ok();
    let wanted = |name: &str| {
        !only
            .as_deref()
            .is_some_and(|o| !o.split(',').any(|s| s == name))
    };
    let export = |ctx: &Context, name: &str, persistent: &str, failures: &mut Vec<String>| {
        let mut level = Level::new(
            ctx,
            Options {
                // 512 for every stage: 1024 (e.g. the Power Plant's walls) looked the same on the Vita screen at
                // +22 MB per level.
                diffuse_max: 512,
                opening_spawn_first: true,
                ..Options::default()
            },
        );
        match level.export(persistent) {
            Ok(bytes) => {
                ctx.write(&format!("stages/{name}/level.bin"), &bytes)?;
                for (file, data) in &level.files {
                    ctx.write(&format!("stages/{name}/{file}"), data)?;
                }
                if name == "wh" {
                    super::effects::export(
                        ctx,
                        &[("eff_fountain", &["Map12_WH08.Effect.Particle.eff_fountain"])],
                        "stages/wh/effects.bin",
                    )?;
                }
            }
            Err(error) => failures.push(format!("{name}: {error}")),
        }
        Ok::<(), String>(())
    };
    for (index, (name, persistent)) in stages.into_iter().enumerate() {
        ctx.step(index as f32 / (stages.len() + 1) as f32);
        if wanted(name) {
            export(ctx, name, persistent, &mut failures)?;
        }
    }
    let (name, persistent) = super::stages::RAY_STAGE;
    if wanted(name) {
        match super::players::ray_context(ctx)? {
            Some(ray) => export(&ray, name, persistent, &mut failures)?,
            None => super::stages::remove_stage(ctx, name)?,
        }
    }
    if failures.is_empty() {
        Ok(())
    } else {
        Err(failures.join("; "))
    }
}

/// tutorial.bin chain, step 1: the tutorial with the runtime sun (export_level --diffuse 512 --runtime-sun).
pub fn tutorial_level(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut level = Level::new(
        ctx,
        Options {
            diffuse_max: 512,
            runtime: true,
            ..Options::default()
        },
    );
    level.export("Map10_Tutorial_Persistent00")
}

/// opdemo.bin: the new-game city scene, batched in large cells (seen whole).
pub fn run_opdemo(ctx: &Context) -> Result<(), String> {
    let mut level = Level::new(
        ctx,
        Options {
            cell: 65536.0,
            ..Options::default()
        },
    );
    level.opening = true;
    let bytes = level.export("OpDemo_Persistent00")?;
    ctx.write("opdemo.bin", &bytes)
}

const FLAG_SKY: u32 = 32;
const FLAG_LED: u32 = 64;
const FLAG_HOLO: u32 = 128;
const FLAG_EMISSIVE_OVERLAY: u32 = 256;
const FLAG_FLICKER: u32 = 512;
const FLICKER_CURVE_SHIFT: u32 = 16;
const FLAG_MONITOR: u32 = 1024;
const TEXTURE_COLO_ARENA_GLOW: u32 = 1 << 6;
/// Map15 only, on non-flickering dome batches: FLAG_SKY selects the intro variant, otherwise gameplay grey.
const FLAG_COLO_SKY_VARIANT: u32 = 1 << 22;
/// Water Works Event0308: diffuse is frozen, diffuse + 1 is the same surface thawed.
const FLAG_WWB_ICE: u32 = 1 << 14;
/// Ray water reflection receiver: UV0 pans the fallback texture; UV1 maps the live material's normal.
const FLAG_RAY_REFLECTION: u32 = 1u32 << 15;
const FLAG_BELT: u32 = 1 << 24;
const FLAG_UV_SPIN: u32 = FLAG_BELT | 3 << 25;
/// Exact flags value for the opaque Colosseum lift, not a bit test: belts also use bit 26 in their rate code.
const FLAG_GM47_HIGHLIGHT: u32 = 1 << 26;
/// M_EGP_A_PipeCell00 energy flow (src/material_fx.h): diffuse = glow mask, + 1 = energy, + 2 = distortion.
const FLAG_ENERGY: u32 = 1 << 28;
/// M_EGP_A_PipeCell14_00 glowing pipes (src/material_fx.h): diffuse = glow mask, + 1 = energy, + 2 = alpha pattern.
const FLAG_PIPE_GLOW: u32 = 1 << 29;
/// With FLAG_ADDITIVE and without FLAG_FLICKER, M_CH_BOX00's pulses (src/material_fx.h): diffuse = the glow with the
/// pulses at their mean, + 1 = the mask they run along.
const FLAG_CHALLENGE_BOX: u32 = 1 << 23;
const GLOW_FALLOFF: f64 = 0.75;
const SPINNING_TINT: [f64; 3] = [0.5, 0.5, 0.5];
const TURBINE_TINT: [f64; 3] = [0.65, 0.65, 0.65];
const CELL: f64 = 4096.0;
const SUN_LIGHT_SOURCE_ANGLE: f64 = 0.2;
const SUN_SHADOW_EXPONENT: f64 = 2.0;
const SUN_TINT_STEPS: [f64; 7] = [1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0];
const SKY_ROWS: usize = 256;
const VOLUME_KILL: u32 = 1;
const VOLUME_FALL_OUT: u32 = 2;
const VOLUME_CHECKPOINT: u32 = 3;
/// MN9HangableActor (Gm29 propeller hook): a point, its Location.
const VOLUME_HANG: u32 = 4;
/// MN9WaterVolume / MN9LadderWaterVolume brush box (GravityZ -300, TerminalVelocity 700).
const VOLUME_WATER: u32 = 5;
/// A bSlipFloor actor's mesh bounds (MN9PlayerPawn.BaseChange: CustomFriction 1.2, AccelRate 1024).
const VOLUME_SLIP: u32 = 6;
/// A VOLUME_SLIP whose bSlipFloor Kismet clears (Water Works: Pyrogen's fire, WWB07:Event0308).
const VOLUME_SLIP_MELT: u32 = 7;
const PERSISTENT_LEVEL: &str = "TheWorld.PersistentLevel";

const MONITOR_TEXTURES: [(&str, usize, usize); 8] = [
    ("T_Gm12_Model00_02", 1024, 512),
    ("T_Gm12_Model00_00", 1024, 512),
    ("T_Gm12_Model00_05_Flash", 512, 256),
    ("T_Gm12_Model00_04_Telop", 1024, 512),
    ("T_Gm12_Model00_01", 1024, 512),
    ("T_Gm12_Model00_04", 1024, 512),
    ("Base_zk29Mon1", 64, 64),
    ("T_Gm12_Model00_03", 1024, 512),
];

fn display_emissive(name: &str) -> Option<(&'static str, [f64; 3], Option<&'static str>)> {
    Some(match name {
        "M_Tut_SignDisplay00" => (
            "T_Tut_SignDisplay00_E",
            [2.0, 0.0, 0.1],
            Some("Change_Emissive_Light"),
        ),
        "M_Tut_SandaDisplay00" => ("T_Tut_SandaDisplay00_E", [2.0, 0.2, 0.2], None),
        "M_Tut_SignSanda00" => ("T_Tut_SignSanda00_E", [2.0, 0.3, 0.25], None),
        "M_Tut_SignSanda01" => ("Tut_SignSanda01_E", [3.0, 0.3, 0.25], None),
        "M_Tut_Billboard00" => ("T_Tut_Billboard00_E", [0.5, 0.5, 0.5], None),
        "M_Tut_A_VendingMachine00" => ("T_Tut_A_VendingMachine00_E", [0.1, 0.1, 1.5], None),
        "M_Tut_StreetPorl00" => (
            "T_Tut_StreetPorl00_E",
            [1.5, 2.0, 0.5],
            Some("Change_Emissive_Light"),
        ),
        "M_Tut_SandaLight00" => (
            "T_Tut_SandaLight00_E",
            [1.5, 1.5, 3.0],
            Some("Change_Emissive_Light"),
        ),
        // Water Works: emissive = the material's "_E" texture (the instance's parameter if it swaps it) * constant.
        "M_WWB_A_Ceiling00" | "M_WWB_A_Ceiling01" => (EMISSIVE_E, [0.5, 0.5, 2.0], None),
        "M_WWB_Stage00" => (EMISSIVE_E, [0.5, 1.0, 1.5], None),
        "M_WWB_Gate00" | "M_WWB_Gate01" => (EMISSIVE_E, [2.0, 0.0, 0.0], None),
        // Capitol: emissive = E * constant (compiled shaders).
        "M_WH_A_PassagePillar00" => ("T_WH_A_PassagePillar00_E", [0.3, 1.5, 0.0], None),
        "M_WH_WaitingGlass00" | "M_WH_EntranceGlass00" => ("T_WH_WaitingWindow00_E", [1.2, 1.2, 1.2], None),
        "M_WH_OvalRoomDesk00" => ("T_WH_A_OvalRoomDesk00_E", [0.25, 1.2, 0.45], None),
        "M_WH_OvalRoomRoof00" => ("T_WH_A_OvalRoomRoof00_E", [0.35, 0.5, 1.0], None),
        // Ray warehouse (compiled shaders): emissive = E * constant.
        "M_RAY_DemoWall00" => (EMISSIVE_E, [0.0, 0.2, 2.0], None),
        "M_Fact_Machine01" => (EMISSIVE_E, [0.0, 3.0, 0.0], None),
        "M_Fact_A_Gate00" | "M_Fact_Cover00" => (EMISSIVE_E, [0.0, 2.0, 2.0], None),
        "M_RAY_Computer00" => (EMISSIVE_E, [1.0, 1.0, 1.0], None),
        "M_RAY_TankDevice00" => (EMISSIVE_E, [1.5, 0.1, 0.0], None),
        "M_RAY_Bridge00" => (EMISSIVE_E, [0.0, 0.4, 1.5], None),
        "M_Fact_A_Belt00" | "M_Fact_A_Belt00_01" | "M_Fact_A_Belt00_2" | "M_Fact_Arm00" | "M_Fact_Door00" | "M_Fact_Light01" => (EMISSIVE_E, [1.0; 3], None),
        "M_Ray_Base_BossRoom00" => ("T_RAY_Base_BossRoom00_E", [2.0, 0.1, 0.0], None),
        // Prison elevator lamps: E * (1, 1, 0.3).
        "M_Call_A_Elevator01" => ("T_Call_A_Elevator01_E", [1.0, 1.0, 0.3], None),
        _ => return None,
    })
}

const EMISSIVE_E: &str = "*_E";

/// E * constant of the stages' compiled shaders (Oil Platform, Mine, Prison, Radio Tower, Robot Factory, Colosseum,
/// City). Animated multipliers are taken at their time average.
fn stage_emissive(name: &str) -> Option<(&'static str, [f64; 3], Option<&'static str>)> {
    Some(match name {
        "M_OIL_Tanku00" | "M_OIL_A_Platform02" => (EMISSIVE_E, [2.0, 0.0, 0.0], None),
        "M_Gm16_Model00" => (EMISSIVE_E, [2.0, 0.1, 0.0], None),
        "M_Gm15_Model" => (EMISSIVE_E, [2.0; 3], None),
        "M_OIL_A_Passage00" => (EMISSIVE_E, [1.5, 0.3, 0.05], None),
        "M_OIL_souko00_01" | "M_OIL_souko00_02" | "M_OIL_souko01_08" | "M_OIL_souko01_09" | "M_OIL_souko02_04"
        | "M_OIL_A_House00_01" => (EMISSIVE_E, [2.0, 0.8, 0.6], None),
        // Blinks with 1 + sin(0.4 pi t).
        "M_Mine_Redlight00" => (EMISSIVE_E, [4.0, 0.0, 0.0], None),
        "M_Mine_A_Machine01" | "M_Mine_A_Machine00_01" => (EMISSIVE_E, [8.0, 0.0, 0.0], None),
        // (4, 2, 0) while clamp(floor(sin 4 pi t + sin 6.67 pi t + |cos pi t|)) is 1: 36% of the time.
        "M_Mine_Frame00_01" => (EMISSIVE_E, [1.44, 0.72, 0.0], None),
        "M_Call_Light01_01" | "M_Call_A_Gate00_03" => (EMISSIVE_E, [0.0, 2.0, 4.0], None),
        "M_Call_Light02" | "M_Call_Light03" => (EMISSIVE_E, [3.0, 0.0, 0.0], None),
        "M_Call_Machine00_01" | "M_Fact_Machine02" => (EMISSIVE_E, [0.0, 2.0, 3.0], None),
        "M_Call_Prison00" => (EMISSIVE_E, [0.5; 3], None),
        "M_RaT_Transmission00" => (EMISSIVE_E, [0.4; 3], None),
        "M_Gm01_Model01" => ("T_Gm01_ModelE01", [0.0, 0.5, 2.0], None),
        "M_Fact_Machine03" => (EMISSIVE_E, [0.0, 2.0, 2.0], None),
        "M_Fact_A_Machine00" | "M_Fact_A_Machine01" => (EMISSIVE_E, [0.0, 1.0, 1.0], None),
        // M_Fact_Glass00_02 pulses with 1 + sin(2 pi t).
        "Fact_Elevator00" | "M_Fact_Screen00" | "M_Fact_Glass00_02" => (EMISSIVE_E, [1.0; 3], None),
        "M_Colo_Wall00" => (EMISSIVE_E, [0.500509, 0.108562, 0.701632], None),
        // * (1 + sin(k t)) * 0.8 / 1.4 / 1.5 / 10.
        "M_Colo_Wall02" => (EMISSIVE_E, [0.464071, 0.025012, 0.032658], None),
        "M_Colo_Wall03" => (EMISSIVE_E, [0.56, 0.7, 1.12], None),
        "M_Colo_Wall04" => (EMISSIVE_E, [0.18, 0.27, 1.245], None),
        "M_Colo_A_Wall05" => (EMISSIVE_E, [7.9555, 2.52983, 2.25012], None),
        "M_Colo_A_Passage00" => ("T_Colo_A_Passage00_E00", [4.13, 0.5, 5.35], None),
        "M_Colo_Wall01" => (EMISSIVE_E, [0.8, 0.4, 0.1], None),
        "M_Tut_RingWindow00" => (EMISSIVE_E, [2.0, 0.0, 0.0], None),
        "M_Tut_EscalatorBelt00" => (EMISSIVE_E, [0.5, 2.0, 0.5], None),
        // City cars (the Highway bakes its own); the screen-space reflection terms are left out.
        "M_Gm32_Model00_00" => (EMISSIVE_E, [3.0; 3], None),
        "M_Gm33_Model00_00" | "M_Gm34_Model00_00" | "M_Gm34_Model01" | "M_Gm34_Model" => (EMISSIVE_E, [2.0; 3], None),
        "Gm33_Model00_01" => ("T_Gm33_Model00_01_E", [0.5, 0.0, 0.0], None),
        "M_Gm34_Model02" => ("T_Gm34_Model02_00_E", [1.0; 3], None),
        "M_Gm34_Model02_01" => (EMISSIVE_E, [3.0, 1.0, 0.5], None),
        _ => return None,
    })
}

/// Emissive texture * a colour parameter's rgb * a (the instance's, else the expression default).
fn param_emissive(name: &str) -> Option<(&'static str, &'static str, [f64; 4])> {
    Some(match name {
        "M_OIL_A_House00_02" => (EMISSIVE_E, "EmissiveColor", [2.0, 1.0, 0.1, 1.0]),
        "M_WH_OvalRoomStand00" => ("T_WH_A_OvalRoomStand00_Mask", "Emissive", [0.0, 0.0, 0.0, 1.0]),
        "M_WH_A_GrahamRoomWall00" => ("T_WH_A_GrahamRoomWall00_Mask", "Emissive", [0.0, 0.0, 0.0, 1.0]),
        _ => return None,
    })
}

/// The opening city's road strips and rings (the City adds its own in tutorial::static_emissive).
fn opening_emissive(name: &str) -> Option<(&'static str, &'static str, [f64; 4])> {
    Some(match name {
        "M_Tut_A_RoadCover00" => ("T_Tut_A_RoadCover00_E", "None", [3.0, 1.0, 0.5, 1.0]),
        "M_Tut_Ring00" => ("T_Tut_Ring00_E", "None", [1.0, 2.5, 1.0, 1.0]),
        _ => return None,
    })
}

/// All three colour channels of a mixed emissive layer.
const RGB: usize = 3;

/// Triangles whose UV bounds (wrapped into a 2x2 tiling of the w x h texture) cover a counted texel of the
/// summed-area table `area`, or span a whole tile.
fn select_triangles(area: &[i64], w: usize, h: usize, tris: &[[i64; 3]], uv0: &[[f32; 2]]) -> Vec<bool> {
    let tw = 2 * w;
    let at = |y: usize, x: usize| area[y * (tw + 1) + x];
    let mut select = Vec::with_capacity(tris.len());
    for t in tris {
        let uvs: Vec<[f64; 2]> = t.iter().map(|&v| uv0[v as usize].map(|c| c as f64)).collect();
        let lo: [f64; 2] = std::array::from_fn(|k| uvs[0][k].min(uvs[1][k]).min(uvs[2][k]));
        let hi: [f64; 2] = std::array::from_fn(|k| uvs[0][k].max(uvs[1][k]).max(uvs[2][k]));
        let shift = lo.map(f64::floor);
        let lo = [lo[0] - shift[0], lo[1] - shift[1]];
        let hi = [hi[0] - shift[0], hi[1] - shift[1]];
        let x0 = ((lo[0] * w as f64).floor() as i64).clamp(0, 2 * w as i64 - 1);
        let y0 = ((lo[1] * h as f64).floor() as i64).clamp(0, 2 * h as i64 - 1);
        let x1 = ((hi[0] * w as f64).ceil() as i64).clamp(x0 + 1, 2 * w as i64);
        let y1 = ((hi[1] * h as f64).ceil() as i64).clamp(y0 + 1, 2 * h as i64);
        let (x0, y0, x1, y1) = (x0 as usize, y0 as usize, x1 as usize, y1 as usize);
        let covered = at(y1, x1) - at(y0, x1) - at(y1, x0) + at(y0, x0);
        select.push(covered > 0 || hi[0] - lo[0] >= 1.0 || hi[1] - lo[1] >= 1.0);
    }
    select
}

const COLO_FLOOR_DIFFUSE: &str = "Colosseum Gm45 shaded floor";
const COLO_BOSS_FLOOR_DIFFUSE: &str = "Colosseum Trinity floor";
/// ChangeUV shifts each block's material by a random quarter. These are the quarters of the reference recording, by Y.
const COLO_BOSS_FLOOR_UV: [f32; 7] = [0.5, 0.5, 0.75, 0.75, 0.25, 0.75, 0.75];
const GM47_DIFFUSE: &str = "Colosseum Gm47 lit diffuse";
const GM47_LIVE_DIFFUSE: &str = "Colosseum Gm47 diffuse without specular";
const GM47_REFLECTION: &str = "Colosseum Gm47 reflection direction";
const GM47_SPECULAR_RGB: &str = "Colosseum Gm47 specular RGB";
const GM47_SPECULAR_GAIN: f64 = 0.18;

// The lift has only tiled UV0. Repack its vertex-connected UV islands without changing geometry;
// the two animated passes still use the original coordinates. The gutter protects the nearby mips.
fn colo_atlas_uvs(
    uv: &[[f32; 2]],
    tris: &[[i64; 3]],
    size: usize,
) -> Result<Vec<[f32; 2]>, String> {
    const PAD: usize = 5;
    fn root(parent: &mut [usize], mut v: usize) -> usize {
        while parent[v] != v {
            parent[v] = parent[parent[v]];
            v = parent[v];
        }
        v
    }
    let mut parent: Vec<_> = (0..uv.len()).collect();
    for tri in tris {
        let [a, b, c] = tri.map(|v| root(&mut parent, v as usize));
        parent[b] = a;
        parent[c] = a;
    }
    let mut islands: HashMap<_, Vec<_>> = HashMap::new();
    for v in 0..uv.len() {
        islands.entry(root(&mut parent, v)).or_default().push(v);
    }
    let mut charts: Vec<_> = islands
        .into_iter()
        .map(|(id, verts)| {
            let lo: [f32; 2] = std::array::from_fn(|k| {
                verts
                    .iter()
                    .map(|&v| uv[v][k])
                    .fold(f32::INFINITY, f32::min)
            });
            let hi: [f32; 2] = std::array::from_fn(|k| {
                verts
                    .iter()
                    .map(|&v| uv[v][k])
                    .fold(f32::NEG_INFINITY, f32::max)
            });
            (
                id,
                verts,
                lo,
                std::array::from_fn::<_, 2, _>(|k| hi[k] - lo[k]),
            )
        })
        .collect();
    charts.sort_unstable_by(|a, b| b.3[1].total_cmp(&a.3[1]).then(a.0.cmp(&b.0)));
    let mut atlas = vec![[0.0; 2]; uv.len()];
    let mut density = size as f32;
    while density >= 1.0 {
        let (mut x, mut y, mut shelf) = (0, 0, 0);
        let mut fits = true;
        for (_, verts, lo, extent) in &charts {
            let [w, h] = extent.map(|e| (e * density).ceil().max(2.0) as usize + 2 * PAD);
            if x + w > size {
                x = 0;
                y += shelf;
                shelf = 0;
            }
            if w > size || y + h > size {
                fits = false;
                break;
            }
            for &v in verts {
                atlas[v] = std::array::from_fn(|k| {
                    let d = if extent[k] > 0.0 {
                        (uv[v][k] - lo[k]) * (density.max(2.0 / extent[k]))
                    } else {
                        0.0
                    };
                    ([x + PAD, y + PAD][k] as f32 + d) / size as f32
                });
            }
            x += w;
            shelf = shelf.max(h);
        }
        if fits {
            return Ok(atlas);
        }
        density *= 0.85;
    }
    Err("Colosseum mesh UV islands do not fit the lighting atlas".into())
}

fn colo_atlas_raster(
    atlas: &[[f32; 2]],
    tris: &[[i64; 3]],
    size: usize,
    degenerate_error: Option<&str>,
    mut shade: impl FnMut(usize, [usize; 3], [f64; 3]),
) -> Result<Vec<bool>, String> {
    let mut distance = vec![f64::INFINITY; size * size];
    for tri in tris {
        let ids = tri.map(|v| v as usize);
        let [a, b, c] = ids.map(|v| atlas[v].map(|u| f64::from(u) * size as f64));
        let ab = [b[0] - a[0], b[1] - a[1]];
        let ac = [c[0] - a[0], c[1] - a[1]];
        let det = ab[0] * ac[1] - ab[1] * ac[0];
        if det.abs() < 1e-10 {
            if let Some(error) = degenerate_error {
                return Err(error.into());
            }
            continue;
        }
        // Sample thin islands even when only their gutters reach texel centres.
        let lo = |k: usize| (a[k].min(b[k]).min(c[k]).floor() as usize).saturating_sub(1);
        let hi = |k: usize| (a[k].max(b[k]).max(c[k]).ceil() as usize + 1).min(size);
        for y in lo(1)..hi(1) {
            for x in lo(0)..hi(0) {
                let p = [x as f64 + 0.5 - a[0], y as f64 + 0.5 - a[1]];
                let u = (p[0] * ac[1] - p[1] * ac[0]) / det;
                let v = (ab[0] * p[1] - ab[1] * p[0]) / det;
                let mut w = [1.0 - u - v, u, v];
                let error = if w.iter().any(|&c| c < 0.0) {
                    w = w.map(|c| c.max(0.0));
                    let sum = w.iter().sum::<f64>();
                    w = w.map(|c| c / sum);
                    let dx = p[0] - w[1] * ab[0] - w[2] * ac[0];
                    let dy = p[1] - w[1] * ab[1] - w[2] * ac[1];
                    dx * dx + dy * dy
                } else {
                    0.0
                };
                let at = y * size + x;
                if error < distance[at] && error <= 2.0 {
                    distance[at] = error;
                    shade(at, ids, w);
                }
            }
        }
    }
    Ok(distance.iter().map(|d| d.is_finite()).collect())
}

fn gm47_dot(a: [f64; 3], b: [f64; 3]) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

fn gm47_unit(v: [f64; 3]) -> [f64; 3] {
    let len = gm47_dot(v, v).sqrt().max(1e-8);
    v.map(|c| c / len)
}

fn gm47_cross(a: [f64; 3], b: [f64; 3]) -> [f64; 3] {
    std::array::from_fn(|k| a[(k + 1) % 3] * b[(k + 2) % 3] - a[(k + 2) % 3] * b[(k + 1) % 3])
}

fn gm47_reflection(n: [f64; 3], l: [f64; 3], world_to_tangent: [[f64; 3]; 3]) -> [f64; 3] {
    // dot(reflect(-V, N), L) = dot(V, reflect(-L, N)). Fold the tangent-space dot
    // into a world-space direction so the runtime needs neither a normal nor the TBN.
    let nl = gm47_dot(n, l);
    let reflected = std::array::from_fn(|k| 2.0 * nl * n[k] - l[k]);
    gm47_unit(std::array::from_fn(|k| {
        gm47_dot(reflected, world_to_tangent.map(|axis| axis[k]))
    }))
}

fn colo_blue_frame(name: &str) -> bool {
    matches!(name, "M_Colo_A_Wall00" | "M_Colo_A_Wall02" | "M_Colo_A_Wall03")
}

fn colo_wall_color(name: &str) -> Option<[f64; 3]> {
    Some(match name {
        _ if colo_blue_frame(name) || name == "M_Gm47_Model" => [2.15089, 7.9555, 5.31908],
        "M_Colo_A_Wall01" => [7.9555, 3.05846, 7.04192],
        "M_Colo_A_Wall04" => [7.9555, 5.22552, 1.19914],
        _ => return None,
    })
}

/// Emissive = sum of (texture channel (0..2, RGB) * colour) layers, baked into one texture; with an opacity
/// channel the material is a translucent screen that the bake replaces. Time-animated factors at their average.
#[allow(clippy::type_complexity)]
fn mixed_emissive(name: &str) -> Option<(&'static [(&'static str, usize, [f64; 3])], Option<usize>)> {
    Some(match name {
        "M_OIL_Takurori00_02" => (&[(EMISSIVE_E, 1, [1.8, 0.05, 0.0]), (EMISSIVE_E, 2, [5.0, 0.0, 0.0])], None),
        "M_OIL_Takurori00_01" => (&[(EMISSIVE_E, 0, [1.0, 0.609101, 0.393258])], None),
        "M_OIL_souko02_05" => (&[(EMISSIVE_E, 0, [2.0, 0.8, 0.6])], None),
        "M_OIL_souko02_06" => (&[(EMISSIVE_E, 1, [2.0, 0.8, 0.6])], None),
        "M_OIL_souko02_07" => (&[(EMISSIVE_E, 2, [2.0, 0.8, 0.6])], None),
        "M_Colo_Stand00" => (
            &[
                ("T_Colo_Stand00_E02", RGB, [0.392251, 0.050766, 0.350954]),
                ("T_Colo_Stand00_E03", RGB, [0.392251, 0.305312, 0.048456]),
                ("T_Colo_Stand00_E01", RGB, [0.025629, 0.48617, 0.4628]),
                ("T_Colo_Stand00_E00", RGB, [0.657434, 0.023873, 0.017736]),
            ],
            None,
        ),
        "M_Fact_Display01" => (&[(EMISSIVE_E, 0, [10.0, 0.0, 0.0]), (EMISSIVE_E, 1, [0.0, 3.0, 0.0])], Some(2)),
        "M_Gm33_Model00_03" => (&[(EMISSIVE_E, 0, [0.3, 1.0, 1.0])], None),
        _ => return None,
    })
}

#[derive(Clone, Copy)]
enum Layer {
    Texel,
    /// A scrolling / distorting layer: its mean colour.
    Mean,
    /// 1 - texel.
    Inverse,
    /// The texel's red channel as the opacity (the colour untouched).
    OpacityRed,
}

/// Runtime slots after the fallback: picture, scan, then mask (02), wave/mask (03) or wave/noise (04).
fn ray_monitor_layers(
    name: &str,
    still: &[(&'static str, Layer)],
) -> Option<(u32, Vec<&'static str>)> {
    const SCAN: &str = "T_MiB_BossCompute01";
    const WAVE: &str = "T_RAY_WaveEffect00";
    Some(match name {
        "M_RAY_BossMonitor02_00" => (1 << 4, vec![still[0].0, SCAN, still[2].0]),
        "M_RAY_BossMonitor03_00_E" => (2 << 4, vec![still[0].0, SCAN, WAVE, still[1].0]),
        "M_RAY_BossMonitor04_00_E" => (3 << 4, vec![still[0].0, SCAN, WAVE, "Base_zk29Mon1"]),
        _ => return None,
    })
}

/// Materials baked as a product of their textures (compiled shaders): (layers, scale).
/// Fallback stills for Ray's unlit monitors: use the average scan band and omit the moving UV distortion.
fn baked_material(name: &str) -> Option<(&'static [(&'static str, Layer)], [f32; 3])> {
    Some(match name {
        "M_RAY_BossMonitor02_00" => (
            &[
                ("T_RAY_BossMonitor02_00_E", Layer::Texel),
                ("T_MiB_BossCompute01", Layer::Mean),
                ("T_RAY_BossMonitor02_01_E", Layer::Texel),
            ],
            [1.5; 3],
        ),
        "M_RAY_BossMonitor03_00_E" => (
            &[
                ("T_RAY_BossMonitor03_01_E", Layer::Texel),
                ("T_RAY_BossMonitor03_00_E", Layer::Texel),
                ("T_MiB_BossCompute01", Layer::Mean),
            ],
            [1.5; 3],
        ),
        "M_RAY_BossMonitor04_00_E" => (
            &[("T_RAY_BossMonitor04_00_E", Layer::Texel), ("T_MiB_BossCompute01", Layer::Mean)],
            [1.5; 3],
        ),
        // Cryosphere's room: emissive = T_MiB_BossCompute01 (scrolling) * (0.51, 1.5, 0.41), the small green screens.
        "MN_Monitor01" => (&[("T_MiB_BossCompute01", Layer::Texel)], [0.510505, 1.5, 0.411199]),
        // Diffuse = lerp(D, 0.2 * the floor's reflection capture, M); the capture (a dark room) taken as black.
        "M_Ray_Base_BossRoom00" => (
            &[("T_Ray_Base_BossRoom00", Layer::Texel), ("T_RAY_Base_BossRoom00_M", Layer::Inverse)],
            [1.0; 3],
        ),
        // Decals: diffuse = texel * (0.1, 0, 0) (oil) or black (scars), opacity = texel.r; lit by the dark boss
        // rooms, so the colour is taken at ~0.4 of it.
        "RAY_OilBlood00" => (
            &[("T_RAY_OilBlood", Layer::Texel), ("T_RAY_OilBlood", Layer::OpacityRed)],
            [0.04, 0.0, 0.0],
        ),
        "D_RAY_Scar00" => (&[("T_RAY_Scar00", Layer::OpacityRed)], [0.0; 3]),
        "M_RAY_Sludge00" => (&[("T_WWB_Sand00", Layer::Texel)], [0.04, 0.08, 0.08]),
        // Translucent screens: emissive = A * (0, 3, 0), opacity = A.r (the dim lit diffuse left out).
        "M_Fact_Display00" => (
            &[("T_Fact_Display00_A", Layer::Texel), ("T_Fact_Display00_A", Layer::OpacityRed)],
            [0.0, 3.0, 0.0],
        ),
        // Tank liquid: emissive = E * D * 2 (an additive overlay).
        "M_RAY_TankSurface00" => (
            &[("T_RAY_TankSurface00_E", Layer::Texel), ("T_RAY_TankSurface00", Layer::Texel)],
            [2.0; 3],
        ),
        _ => return None,
    })
}

fn animated_material(name: &str) -> Option<(u32, &'static [&'static str])> {
    match name {
        "M_MN_A_StepOnBoard00" => Some((
            FLAG_LED | FLAG_ADDITIVE,
            &[
                "T_MN_A_StepOnBoard00_E00",
                "T_MN_A_StepOnBoard00_E01",
                "T_MN_A_StepOnBoard00",
            ],
        )),
        "M_Tut_Poster00" => Some((
            FLAG_HOLO | FLAG_ALPHA,
            &["T_Tut_Poster00_00", "T_Tut_Poster00_01"],
        )),
        _ => None,
    }
}

enum GlowMask {
    Alpha,
    /// alpha^4 * blue (M_EGP_A_PipeCell14_00).
    AlphaPow4Blue,
    Blue,
    /// (1 - red) * mean(emission): the emission texture scrolls across the mask, so its time average.
    InvRedScrolled,
    /// red * mean(emission).
    RedScrolled,
    Red,
    /// (1 - alpha) * mean(emission) (a reflection lookup).
    InvAlphaMean,
    InvAlpha,
    /// The whole surface (the texture only sizes the glow mask).
    One,
    Texture,
    Vertex(usize),
    /// The vertex colour (its hue averaged into the tint).
    VertexRgb,
}

struct GlowSpec {
    mask: GlowMask,
    texture: &'static str,
    emission: Option<&'static str>,
    extra: Option<&'static str>,
    color: [f64; 3],
    /// Vector parameter of the instance that replaces `color`.
    color_param: Option<&'static str>,
    uv_flags: u32,
    /// Two textures appended after the glow mask and the batch flag that animates them.
    energy: Option<(&'static str, &'static str, u32)>,
    /// The overlay tint's y / x (src/material_fx.h energy_params: 4 = the Prison's quarter-strength energy, 8 = the
    /// generator's flow up the lamp).
    tint_y: f64,
}

/// Texture parameter of the material instance (each PipeCell instance swaps the diffuse, so its glow mask).
const DIFFUSE_PARAM: &str = "MaterialExpressionTextureSampleParameter2D_0";

fn material_glow_spec(name: &str) -> Option<GlowSpec> {
    let alpha = |texture, color, extra| GlowSpec {
        mask: GlowMask::Alpha,
        texture,
        emission: None,
        extra,
        color,
        color_param: None,
        uv_flags: 0,
        energy: None,
        tint_y: 1.0,
    };
    let vertex = |channel| GlowSpec {
        mask: GlowMask::Vertex(channel),
        texture: "",
        emission: None,
        extra: None,
        color: [GLOW_FALLOFF; 3],
        color_param: None,
        uv_flags: 0,
        energy: None,
        tint_y: 1.0,
    };
    let green = [0.4, 1.2, 0.16];
    Some(match name {
        "M_MiB_A_CeilingCover00" => alpha(
            "T_MiB_A_CeilingCover00",
            green,
            Some("T_MiB_A_CeilingCover00_S"),
        ),
        // Only falloff(screen x) * _S glows: its diffuse alpha blends two diffuse textures (compiled shader).
        "M_MiB_A_CeilingCover01" => alpha(
            "T_MiB_A_CeilingCover01",
            [0.0; 3],
            Some("T_MiB_A_CeilingCover01_S"),
        ),
        "M_MiB_A_Passage00" => alpha("T_MiB_A_Passage00", green, Some("T_MiB_A_Passage00_S")),
        // The cooked belt shader adds LocalConst6 times the scrolled diffuse alpha.
        "M_MiB_A_Belt00" => alpha("T_MiB_A_Belt00", [2.381458, 0.810117, 0.633904], None),
        "M_MiB_WallPost01" => alpha("T_MiB_WallPost01", [0.2, 0.6, 1.1], None),
        "M_MiB_WallPost00" => alpha("T_MiB_WallPost00", [1.925466, 1.4441, 1.4441], None),
        "M_ReT_Light00" => alpha("T_Ret_Light00_00", [1.05, 1.05, 1.05], None),
        "M_MiB_A_Toge00" => GlowSpec {
            uv_flags: FLAG_UV_SPIN,
            ..alpha("T_MiB_A_Toge00", [4.0, 0.0, 0.5], None)
        },
        "M_MiB_Gate00" => GlowSpec {
            mask: GlowMask::Texture,
            texture: "T_MiB_Gate00",
            emission: Some("T_MiB_Gate00_E"),
            extra: None,
            color: [1.5, 1.5, 1.5],
            color_param: None,
            uv_flags: 0,
            energy: None,
            tint_y: 1.0,
        },
        "M_MiB_BossCompute00" => GlowSpec {
            emission: Some("T_MiB_BossCompute01"),
            ..alpha("T_MiB_BossCompute00", [0.510505, 1.3, 0.411199], None)
        },
        "M_MiB_A_IronFrame00" | "M_MiB_A_BossFloor00" => vertex(2),
        "MN_WallCement00_01" => vertex(0),
        // Emissive = diffuse alpha * (energy * ([3] - a K) + a K), [3] = (0.009757, 0.5023, 1.2) * 4 (ScalarParameter).
        "M_EGP_A_PipeCell00" => GlowSpec {
            energy: Some(("T_EGP_PipeEff01", "T_EGP_GeneratorEff00", FLAG_ENERGY)),
            ..alpha(DIFFUSE_PARAM, [0.039028, 2.0092, 4.8], None)
        },
        // Emissive = 10 * [2] * [4] * E(uv + [1]) * E(1.5 uv + [3]) * A(uv (0.5, 1) + [3]) * A(uv (1, 0.1) + [3])
        // * diffuse.b * diffuse.a^4; [2] = EmissiveColor02, [4] = EmissiveColor.
        "M_EGP_A_PipeCell14_00" => GlowSpec {
            mask: GlowMask::AlphaPow4Blue,
            energy: Some(("T_EGP_PipeEff00", "T_EGP_PipeEffAlpha00", FLAG_PIPE_GLOW)),
            ..alpha(DIFFUSE_PARAM, [10.0, 2.58605, 0.297347], None)
        },
        // Capitol lamps: emissive = MaskTex.b * EmissiveColor (both instance parameters).
        "M_WH_Light00" => GlowSpec {
            mask: GlowMask::Blue,
            color_param: Some("EmissiveColor"),
            ..alpha("MaskTex", [0.0; 3], None)
        },
        // Capitol hall frieze: (1 - mask.r) * gradation(uv + frac(0.3 t), v) * (0.5, 1.1, 0).
        "M_WH_Wall00" => GlowSpec {
            mask: GlowMask::InvRedScrolled,
            emission: Some("T_WH_GradationMask00"),
            ..alpha("T_WH_Wall00_Mask", [0.5, 1.1, 0.0], None)
        },
        "M_WH_A_Chandelier00" => alpha("T_WH_A_Chandelier00", [2.0, 0.8, 0.2], None),
        // Ray warehouse canisters: emissive = diffuse alpha * (1, 0, 0).
        "M_RAY_DemoChr00" => alpha("T_RAY_DemoChr00", [1.0, 0.0, 0.0], None),
        // Prison shaft strips: PipeCell00's energy flow with [3] = (0.01, 0.5, 1.2), the distortion panned along v;
        // M_Call_Light00 over the whole strip, M_Call_Tube01 where its _E alpha is set (mix(E, flow, E.a)).
        "M_Call_Light00" => GlowSpec {
            mask: GlowMask::One,
            energy: Some(("T_EGP_PipeEff01", "T_EGP_GeneratorEff00", FLAG_ENERGY)),
            tint_y: 4.0,
            ..alpha("T_Call_Light00", [0.01, 0.5, 1.2], None)
        },
        // Dynatron's generator lamps (unlit): emissive = e * ([3] - a K) + a K over the whole lamp, [3] = (0.039,
        // 2.009, 4.8); its own flow runs up the lamp: e = GeneratorEff01(uv + (0, frac(0.5 t)) + d), d =
        // GeneratorEff00((uv + (0, frac(t))) * Panner 2).rg (tint_y 8, src/material_fx.h energy_params).
        "M_EGP_Generator01" => GlowSpec {
            mask: GlowMask::One,
            energy: Some(("T_EGP_GeneratorEff01", "T_EGP_GeneratorEff00", FLAG_ENERGY)),
            tint_y: 8.0,
            ..alpha("T_EGP_GeneratorEff01", [0.039028, 2.0092, 4.8], None)
        },
        "M_Call_Tube01" => GlowSpec {
            energy: Some(("T_EGP_PipeEff01", "T_EGP_GeneratorEff00", FLAG_ENERGY)),
            tint_y: 4.0,
            ..alpha("T_Call_Tube00_E", [0.01, 0.5, 1.2], None)
        },
        // Diffuse alpha * constant (compiled shaders, opaque).
        "M_MN_BarbWire00" => alpha("T_MN_BardWire00", [2.0, 0.1, 0.8], None),
        "M_WWB_Toge01" => alpha("T_WWB_Toge01", [2.0, 0.0, 0.3], None),
        "M_RaT_CableHolder00" => alpha("T_RaT_CableHolder00", [0.0, 1.5, 0.0], None),
        "M_RaT_FlameAntenna00" => alpha("T_RaT_FlameAntenna00", [0.009757, 1.2, 0.2], None),
        "M_MN_Board00_01" => alpha("T_MN_Board00_01", [1.5, 0.0, 0.0], None),
        "M_MiB_Bridge00" => alpha("T_MiB_Bridge00", [0.4, 1.4, 2.0], None),
        "M_MiB_Ceiling00" => alpha("T_MiB_Ceiling00", [2.0; 3], None),
        // Battalion's room: falloff(screen x) * vertex colour; the falloff taken at GLOW_FALLOFF.
        "M_MiB_A_BossCeiling00" => GlowSpec { mask: GlowMask::VertexRgb, ..vertex(0) },
        // Watari glass: reflection lookup * (1 - diffuse alpha) * constant.
        "M_EGP_WatariGlass00" => GlowSpec {
            mask: GlowMask::InvAlphaMean,
            emission: Some("T_EGP_WatariGlass01"),
            ..alpha("T_EGP_WatariGlass00", [0.032326, 0.362962, 0.453022], None)
        },
        // Capitol: pictures self-lit at 0.15; East Room step = mask.r * 1.3 diffuse (+ the small mask.r (1 - mask.r)
        // term left out); East Room wall = mask.r * gradation(uv + frac(0.2 t)) * (0.3, 0.5, 0).
        "M_WH_Picture00" => GlowSpec { mask: GlowMask::Texture, ..alpha(DIFFUSE_PARAM, [0.15; 3], None) },
        "M_WH_EastRoomStep00" => GlowSpec {
            mask: GlowMask::Red,
            emission: Some("T_WH_EastRoomStep00"),
            ..alpha("T_WH_EastRoomStep00_Mask", [1.3; 3], None)
        },
        "M_WH_EastRoomWall00" => GlowSpec {
            mask: GlowMask::RedScrolled,
            emission: Some("T_WH_GradationMask00"),
            ..alpha("T_WH_EastRoomWall00_Mask", [0.3, 0.5, 0.0], None)
        },
        // Graham's office window: mask * window * Emissive (the instance's 4).
        "M_WH_A_GrahamRoomWindow00" => GlowSpec {
            mask: GlowMask::Texture,
            emission: Some("T_WH_A_GrahamRoomWindow00"),
            ..alpha("T_WH_A_GrahamRoomWindow00_Mask", [4.0; 3], None)
        },
        "M_Lab_PC00" => GlowSpec { emission: Some("T_Lab_PC00"), ..alpha("T_Lab_PC00", [1.0; 3], None) },
        // Support robots placed as props: photon (1 - Base_mask.a) * ph_color (1, .2, 0) * Ph_power 10 * flash .225.
        "Ph_Base" => GlowSpec { mask: GlowMask::InvAlpha, ..alpha("Base_mask", [2.25, 0.45, 0.0], None) },
        _ => return None,
    })
}

/// numpy's pairwise summation of a contiguous 1-D array (float32 or float64 inner loop).
fn pairwise<T: Copy + std::ops::Add<Output = T> + Default>(a: &[T]) -> T {
    let n = a.len();
    if n < 8 {
        let mut res = T::default();
        for &v in a {
            res = res + v;
        }
        return res;
    }
    if n <= 128 {
        let mut r = [T::default(); 8];
        r.copy_from_slice(&a[..8]);
        let mut i = 8;
        while i < n - n % 8 {
            for j in 0..8 {
                r[j] = r[j] + a[i + j];
            }
            i += 8;
        }
        let mut res = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
        while i < n {
            res = res + a[i];
            i += 1;
        }
        return res;
    }
    let mut n2 = n / 2;
    n2 -= n2 % 8;
    pairwise(&a[..n2]) + pairwise(&a[n2..])
}

/// Python round(x, digits) as a float.
fn py_round(x: f64, digits: usize) -> f64 {
    format!("{x:.digits$}").parse().unwrap()
}

/// M_MN_Water00 picks its colour/opacity per vertex: blue lerps Color1 -> Color2 (deep -> shallow), red marks the
/// lit surface strips. Triangles grouped by their mean vertex colour: bit 0 = blue, bit 1 = red.
fn water_groups(tris: &[[i64; 3]], colors: Option<&[[u8; 4]]>) -> Vec<(u32, Vec<[i64; 3]>)> {
    let mut groups: Vec<(u32, Vec<[i64; 3]>)> = Vec::new();
    for t in tris {
        // FColor is stored B, G, R, A.
        let mean = |k: usize| {
            t.iter()
                .map(|&v| {
                    colors
                        .and_then(|c| c.get(v as usize))
                        .map_or(0, |c| c[k] as u32)
                })
                .sum::<u32>()
                / 3
        };
        let group = u32::from(mean(0) >= 128) | u32::from(mean(2) >= 128) << 1;
        match groups.iter_mut().find(|g| g.0 == group) {
            Some(g) => g.1.push(*t),
            None => groups.push((group, vec![*t])),
        }
    }
    groups
}

/// The Mine's cliff/dune materials blend three textures by vertex colour (R, then G). Triangles grouped by their
/// mean (R, G) in halves (0, 1, 2); G = 2 hides R.
fn vertex_blend_groups(tris: &[[i64; 3]], colors: Option<&[[u8; 4]]>) -> Vec<([u8; 2], Vec<[i64; 3]>)> {
    let mut groups: Vec<([u8; 2], Vec<[i64; 3]>)> = Vec::new();
    for t in tris {
        // FColor is stored B, G, R, A.
        let half = |k: usize| {
            let sum: u32 = t
                .iter()
                .map(|&v| colors.and_then(|c| c.get(v as usize)).map_or(0, |c| c[k] as u32))
                .sum();
            ((sum * 2 + 3 * 255 / 2) / (3 * 255)) as u8
        };
        let (r, g) = (half(2), half(1));
        let key = [if g == 2 { 0 } else { r }, g];
        match groups.iter_mut().find(|grp| grp.0 == key) {
            Some(grp) => grp.1.push(*t),
            None => groups.push((key, vec![*t])),
        }
    }
    groups
}

fn srgb_decode32(x: f32) -> f32 {
    if x <= 0.04045 {
        x / 12.92
    } else {
        ((x + 0.055) / 1.055).powf(2.4)
    }
}

fn sun_shadow_decode() -> (f64, f64, f64) {
    let p = 1.0 * (SUN_LIGHT_SOURCE_ANGLE / 3.0).clamp(0.001, 1.0);
    let (bias, scale) = if p <= 1.0 {
        (0.5 * p - 0.5, 1.0 / p)
    } else {
        (0.0, 1.0)
    };
    (bias, scale, SUN_SHADOW_EXPONENT)
}

fn decode_sun_shadow(distance: f64) -> f64 {
    let (bias, scale, _) = sun_shadow_decode();
    let v = ((distance + bias) * scale).clamp(0.0, 1.0);
    v * v
}

fn tint_key(t: [f64; 3]) -> [u64; 3] {
    t.map(|v| (v + 0.0).to_bits())
}

/// (h, w) float32 image with 3 channels.
#[derive(Clone)]
struct Img3 {
    w: usize,
    h: usize,
    data: Vec<[f32; 3]>,
}

impl Img3 {
    fn half(&self) -> Img3 {
        let (w, h) = (self.w / 2, self.h / 2);
        let mut data = Vec::with_capacity(w * h);
        for y in 0..h {
            for x in 0..w {
                let at = |yy: usize, xx: usize| self.data[yy * self.w + xx];
                let (a, b, c, d) = (
                    at(2 * y, 2 * x),
                    at(2 * y, 2 * x + 1),
                    at(2 * y + 1, 2 * x),
                    at(2 * y + 1, 2 * x + 1),
                );
                data.push(std::array::from_fn(|k| {
                    (((a[k] + b[k]) + c[k]) + d[k]) / 4.0
                }));
            }
        }
        Img3 { w, h, data }
    }

    fn flat(&self) -> Vec<f32> {
        self.data.iter().flat_map(|p| *p).collect()
    }
}

struct Field {
    w: usize,
    h: usize,
    data: Vec<f32>,
}

fn sample_field(field: &Field, u: f64, v: f64) -> f64 {
    let (w, h) = (field.w, field.h);
    let x = (u * w as f64 - 0.5).clamp(0.0, (w - 1) as f64);
    let y = (v * h as f64 - 0.5).clamp(0.0, (h - 1) as f64);
    let (x0, y0) = (x.floor() as usize, y.floor() as usize);
    let (x1, y1) = ((x0 + 1).min(w - 1), (y0 + 1).min(h - 1));
    let (fx, fy) = (x - x0 as f64, y - y0 as f64);
    let f = |yy: usize, xx: usize| field.data[yy * w + xx] as f64;
    let top = f(y0, x0) * (1.0 - fx) + f(y0, x1) * fx;
    let bottom = f(y1, x0) * (1.0 - fx) + f(y1, x1) * fx;
    top * (1.0 - fy) + bottom * fy
}

/// Extend texels into untouched gutters (np.roll neighbours, 4 directions).
fn dilate<const C: usize>(
    img: &mut [[f32; C]],
    filled: &mut [bool],
    w: usize,
    h: usize,
    passes: usize,
) {
    for _ in 0..passes {
        let mut acc = vec![[0.0f32; C]; w * h];
        let mut cnt = vec![0.0f32; w * h];
        for (dy, dx) in [(-1i64, 0i64), (1, 0), (0, -1), (0, 1)] {
            for y in 0..h {
                let sy = (y as i64 - dy).rem_euclid(h as i64) as usize;
                for x in 0..w {
                    let sx = (x as i64 - dx).rem_euclid(w as i64) as usize;
                    let s = sy * w + sx;
                    let src = if filled[s] { 1.0f32 } else { 0.0 };
                    let at = y * w + x;
                    for c in 0..C {
                        acc[at][c] += img[s][c] * src;
                    }
                    cnt[at] += src;
                }
            }
        }
        let grow: Vec<bool> = (0..w * h).map(|i| !filled[i] && cnt[i] > 0.0).collect();
        for i in 0..w * h {
            if grow[i] {
                for c in 0..C {
                    img[i][c] = acc[i][c] / cnt[i];
                }
                filled[i] = true;
            }
        }
    }
}

/// numpy percentile(q=99, 'linear') of a column.
fn percentile99(values: &mut [f64]) -> f64 {
    values.sort_by(|a, b| a.total_cmp(b));
    let n = values.len();
    let virtual_index = (n - 1) as f64 * (99.0 / 100.0);
    let previous = virtual_index.floor();
    let gamma = virtual_index - previous;
    let (a, b) = if virtual_index >= (n - 1) as f64 {
        (values[n - 1], values[n - 1])
    } else {
        (values[previous as usize], values[previous as usize + 1])
    };
    let diff = b - a;
    if gamma >= 0.5 {
        b - diff * (1.0 - gamma)
    } else {
        a + diff * gamma
    }
}

fn encode_chain_dxt1(light: &Img3, ex: &Exporter) -> Vec<u8> {
    let mut out = Vec::new();
    let mut level = light.clone();
    loop {
        out.extend(ex.encode_dxt1(&level.flat(), level.w, level.h));
        if level.w.min(level.h) < 8 {
            break;
        }
        level = level.half();
    }
    out
}

fn mip_count(w: usize, h: usize) -> u32 {
    let (mut n, mut s) = (1, w.min(h));
    while s >= 8 {
        n += 1;
        s /= 2;
    }
    n
}

#[derive(Clone)]
enum RecSun {
    None,
    Unshadowed,
    Shadow {
        field: usize,
        scale: [f64; 2],
        bias: [f64; 2],
    },
}

#[derive(Clone)]
struct Section {
    tris: Vec<[i64; 3]>,
    diffuse: i32,
    flags: u32,
    tint: Option<[f64; 3]>,
    glow_uv: bool,
}

/// (base section, diffuse, flags, tint, triangle mask, uses glow UVs)
type Emissive = (usize, i32, u32, [f64; 3], Option<Vec<bool>>, bool);

struct Record {
    pos: Vec<[f32; 3]>,
    uv0: Vec<[f32; 2]>,
    uv1: Vec<[f64; 2]>,
    lightmap: i32,
    tint: [f64; 3],
    sections: Vec<Section>,
    uv0_glow: Option<Vec<[f32; 2]>>,
    ray_reflection_uv: Option<Vec<[f32; 2]>>,
    sun: RecSun,
    /// Index into Level.room_suns when shadowed by a sublevel's own dominant light.
    room_sun: Option<usize>,
    normals: Option<Vec<[f64; 3]>>,
    emissive: Vec<Emissive>,
    /// (section, specular strength) for the dynamic-light bake.
    specular: Vec<(usize, f64)>,
    mover: i32,
    lm_uv: Option<Vec<[f32; 2]>>,
    keep_authored_depth: bool,
    remap: HashMap<usize, HashMap<i64, i64>>,
    sun_v: Vec<[u16; 4]>,
    shadow: i32,
    sun_lit: Option<Vec<f64>>,
    /// Highway region the component was baked for (haze).
    region: Option<String>,
    /// Highway lamp / sign glow sources: (kind, lit triangles).
    glow: Vec<(&'static str, Vec<[i64; 3]>)>,
    /// Flickering lights baked as lightmap twins: (curve, [(brightness, lightmap, tint)]).
    twin: Option<(i32, Vec<(f64, i32, [f64; 3])>)>,
}

impl Record {
    fn scenery(pos: Vec<[f32; 3]>, uv0: Vec<[f32; 2]>, sections: Vec<Section>, mover: i32) -> Self {
        let n = uv0.len();
        Record {
            pos,
            uv0,
            uv1: vec![[0.5, 0.5]; n],
            lightmap: -1,
            tint: [1.0; 3],
            sections,
            uv0_glow: None,
            ray_reflection_uv: None,
            sun: RecSun::None,
            room_sun: None,
            normals: None,
            emissive: Vec::new(),
            specular: Vec::new(),
            mover,
            lm_uv: None,
            keep_authored_depth: false,
            remap: HashMap::new(),
            sun_v: Vec::new(),
            shadow: -1,
            sun_lit: None,
            region: None,
            glow: Vec::new(),
            twin: None,
        }
    }
}

#[derive(Clone, PartialEq, Eq, Hash)]
enum Cell {
    Grid(i64, i64, i64),
    Mover(i32),
}

#[derive(Clone, PartialEq, Eq, Hash)]
struct GroupKey {
    cell: Cell,
    diffuse: i32,
    lightmap: i32,
    flags: u32,
    tint: [u64; 3],
    shadow: i32,
    split: u32,
    /// (curve, brightness bits, lightmap, tint) of the lightmap twins; empty = none.
    twin: Vec<(i32, u64, i32, [u64; 3])>,
}

#[derive(Default)]
struct Group {
    pos: Vec<[f32; 3]>,
    uv0: Vec<[f32; 2]>,
    uv1: Vec<[f64; 2]>,
    sun: Vec<[u16; 4]>,
    idx: Vec<u16>,
    count: usize,
}

struct Mover {
    name: String,
    location: [f64; 3],
    segments: Vec<[f64; 4]>,
    batches: Vec<u32>,
    index: i32,
}

struct Light {
    pos: [f64; 3],
    dir: [f64; 3],
    radius: f64,
    falloff: f64,
    outer: f64,
    inner: f64,
    rgb: [f64; 3],
    brightness: f64,
    curve: i32,
    point: bool,
    /// Steady spot baked into the lightmaps (bake_sun): drawn at runtime on mover batches only.
    baked: bool,
    draws: Vec<(u32, Vec<u16>)>,
    bbox: ([f64; 3], [f64; 3]),
}

pub struct Options {
    pub diffuse_max: u32,
    pub lightmap_max: usize,
    pub bake: bool,
    pub runtime: bool,
    pub cell: f64,
    pub opening_spawn_first: bool,
    /// Bake the persistent level's colour grading LUT into the covered textures (story rooms).
    pub grade: bool,
}

impl Default for Options {
    fn default() -> Self {
        Self {
            diffuse_max: 256,
            lightmap_max: 512,
            bake: true,
            runtime: false,
            cell: CELL,
            opening_spawn_first: false,
            grade: false,
        }
    }
}

struct RayReflection {
    z: f32,
    width: u32,
    height: u32,
    /// Both textures must be available before any receivers are tagged.
    textures: Option<[u32; 2]>,
}

pub struct Level {
    pub ex: Exporter,
    options: Options,
    sun: Option<super::exporter::Sun>,
    /// (LightGuid, light) of the Capitol's per-room DominantDirectionalLights (the persistent level has none).
    room_suns: Vec<([u8; 16], super::exporter::Sun)>,
    /// Linear factor on the baked lightmaps (bake_sun).
    light_scale: f64,
    plane_x: f64,
    segments: Vec<[f64; 4]>,
    colo_battle_barrier: Option<[f64; 4]>,
    wire_floor_segments: Vec<u32>,
    lightmap_base: HashMap<i32, Img3>,
    lightmap_pixels: HashMap<i32, Img3>,
    shadow_cache: HashMap<(String, i32), usize>,
    fields: Vec<Field>,
    emission_cache: HashMap<(String, i32), (Vec<(i32, u32, [f64; 3])>, Option<(i32, u32)>)>,
    /// Materials whose emissive overlays (stage_emissive, param_emissive, mixed_emissive) copy only lit triangles.
    keeps_tint: std::collections::HashSet<(String, i32)>,
    /// emissive_select's summed-area tables per (overlay texture, tint).
    emissive_areas: HashMap<(i32, [u64; 3]), (Vec<i64>, usize, usize)>,
    base_name_cache: HashMap<(String, i32), String>,
    glow_cache: HashMap<String, Option<(i32, [f64; 3], Vec<i64>, usize, usize)>>,
    glow_ramp: Option<i32>,
    flicker_mics: HashMap<String, (i32, String)>,
    curves: Vec<(f64, Vec<(f64, f64)>)>,
    colo_wall_curves: Option<[u8; 2]>,
    lights: Vec<Light>,
    /// MN9Y: (batch, curve, brightness, lightmap, tint) per lightmap twin.
    twins: Vec<(u32, i32, f64, i32, [f64; 3])>,
    movers: Vec<(String, Mover)>,
    mover_names: Vec<(String, String)>,
    /// ("<package>:<actor>", display name) of story-scene props their Kismet hides, shows or destroys.
    pub story_movers: Vec<(String, String)>,
    /// (Emitter actor name, display name) of story-scene emitters their Kismet toggles, drawn as mesh movers.
    pub story_emitters: Vec<(String, String)>,
    /// Static pawns drawn as level geometry: actor short name -> MN9Game mesh path (the Oil Platform's Gm14 oil).
    pawn_meshes: Vec<(String, String)>,
    mesh_cache: HashMap<(String, i32), Option<(Rc<Package>, Rc<StaticMesh>)>>,
    shadow_maps: Vec<usize>,
    pub lab: bool,
    /// The new-game city scene (opening_emissive).
    pub opening: bool,
    lab_cache: HashMap<String, (i32, u32)>,
    lab_screen: Option<i32>,
    lab_decals: usize,
    /// Spelling of the package currently being walked (Python's Resolver cached packages case-sensitively).
    spelling: Option<String>,
    highway_motion: Vec<(String, (Rc<Package>, String, Props))>,
    highway_hidden: std::collections::HashSet<(String, i32)>,
    highway_shakes: Vec<highway::Shake>,
    highway_sun_baked: bool,
    glow_masks: HashMap<(String, i32), (usize, usize, Vec<bool>)>,
    /// Sidecar files written next to level.bin (Highway motion, vehicles, demo scenes, ...).
    pub files: Vec<(&'static str, Vec<u8>)>,
    /// Lit only by movable lights (no lightmaps in the packages): baked by level_lights.rs.
    dynamic_lit: bool,
    dyn_lights: Vec<lights::BakeLight>,
    light_volumes: Vec<lights::LightVolume>,
    /// The stage's ExponentialHeightFog (MN9H): density, falloff, height, max opacity, start distance, linear rgb.
    height_fog: Option<[f64; 8]>,
    /// MN9H v2: the runtime fogs each batch by its distance (outdoor views; UE3's per-pixel fog pass).
    fog_rays: bool,
    /// MN9H v3: batches nearer than this stay clear (None = v2, the runtime's Mine default).
    fog_clear: Option<f64>,
    /// Baked "lights on" atlas texture -> the light area its "lights off" twin (texture + 1) belongs to.
    lit_atlas_area: HashMap<i32, i32>,
    /// MN9StaticMeshActor bIgnoreCollisionJumpThrough boards on the plane (y0, z0, y1, z1) -> MN9P.
    jump_through: Vec<[f64; 4]>,
    /// (y0, z0, y1, z1) of bSlipFloor actors' meshes on the plane (exported as VOLUME_SLIP), and whether a
    /// SeqAct_ModifyProperty clears that bSlipFloor (VOLUME_SLIP_MELT).
    slip_floors: Vec<([f64; 4], bool)>,
    /// (package stem, actor export) targets of SeqAct_ModifyProperty bSlipFloor 0.
    slip_melt: std::collections::HashSet<(String, i32)>,
    /// Full MIC paths and their post-Event0308 IceOpacity. Shared base materials are not switches.
    ice_melt: HashMap<String, f32>,
    ice_maps: Option<extra::WwbIceMaps>,
    export_ray_reflection: bool,
    ray_reflection: Option<RayReflection>,
    /// Prison shaft diffuse texture -> its material's compiled diffuse multiplier (level_shaft.rs).
    shaft_scale: HashMap<i32, f32>,
    /// MN9O: segments run so their right-hand normal (dz, -dy) is the triangle's front face; only surfaces facing
    /// up are floors (UE3 per-poly collision is one-sided, so tunnel ceilings carry nothing). The Mine only so far.
    pub one_sided: bool,
}

impl Level {
    pub fn new(ctx: &Context, mut options: Options) -> Self {
        let ex = Exporter::new(&ctx.resolver, options.diffuse_max, ctx.quality);
        options.lightmap_max = ctx.texture_limit(options.lightmap_max as u32) as usize;
        Level {
            ex,
            options,
            sun: None,
            room_suns: Vec::new(),
            light_scale: 1.0,
            plane_x: 0.0,
            segments: Vec::new(),
            colo_battle_barrier: None,
            wire_floor_segments: Vec::new(),
            lightmap_base: HashMap::new(),
            lightmap_pixels: HashMap::new(),
            shadow_cache: HashMap::new(),
            fields: Vec::new(),
            emission_cache: HashMap::new(),
            keeps_tint: Default::default(),
            emissive_areas: HashMap::new(),
            base_name_cache: HashMap::new(),
            glow_cache: HashMap::new(),
            glow_ramp: None,
            flicker_mics: HashMap::new(),
            curves: Vec::new(),
            colo_wall_curves: None,
            lights: Vec::new(),
            twins: Vec::new(),
            movers: Vec::new(),
            mover_names: Vec::new(),
            story_movers: Vec::new(),
            story_emitters: Vec::new(),
            pawn_meshes: Vec::new(),
            mesh_cache: HashMap::new(),
            shadow_maps: Vec::new(),
            lab: false,
            opening: false,
            lab_cache: HashMap::new(),
            lab_screen: None,
            lab_decals: 0,
            spelling: None,
            highway_motion: Vec::new(),
            highway_hidden: Default::default(),
            highway_shakes: Vec::new(),
            highway_sun_baked: false,
            glow_masks: HashMap::new(),
            files: Vec::new(),
            dynamic_lit: false,
            dyn_lights: Vec::new(),
            light_volumes: Vec::new(),
            height_fog: None,
            fog_rays: false,
            fog_clear: None,
            lit_atlas_area: HashMap::new(),
            jump_through: Vec::new(),
            slip_floors: Vec::new(),
            slip_melt: Default::default(),
            ice_melt: HashMap::new(),
            ice_maps: None,
            export_ray_reflection: ctx.ray_reflection || ctx.quality == super::Quality::High,
            ray_reflection: None,
            shaft_scale: HashMap::new(),
            one_sided: false,
        }
    }

    fn mover_index(&self, name: &str) -> Option<usize> {
        self.movers.iter().position(|(n, _)| n == name)
    }

    /// Actors sharing a display name share one mover (and so its draw batches).
    fn mover(&mut self, name: &str, aprops: &Props) -> usize {
        if let Some(i) = self.mover_index(name) {
            return i;
        }
        let display = self
            .mover_names
            .iter()
            .find(|(k, _)| k == name)
            .unwrap()
            .1
            .clone();
        if let Some(i) = self.movers.iter().position(|(_, m)| m.name == display) {
            return i;
        }
        let location = fixed_value(aprops, "Location").unwrap_or(vec![0.0; 3]);
        let index = self.movers.len() as i32;
        self.movers.push((
            name.to_owned(),
            Mover {
                name: display,
                location: [location[0], location[1], location[2]],
                segments: Vec::new(),
                batches: Vec::new(),
                index,
            },
        ));
        self.movers.len() - 1
    }

    fn static_mesh(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
    ) -> Result<Option<(Rc<Package>, Rc<StaticMesh>)>, String> {
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok(None);
        };
        let key = (hp.name().to_owned(), hi);
        if let Some(cached) = self.mesh_cache.get(&key) {
            return Ok(cached.clone());
        }
        let mesh = StaticMesh::read(&hp, hi)
            .ok()
            .map(|m| (hp.clone(), Rc::new(m)));
        self.mesh_cache.insert(key, mesh.clone());
        Ok(mesh)
    }

    /// World-space triangles of a static mesh's BodySetup convex hulls; None without hulls or with
    /// UseSimpleBoxCollision off (the pawn then sweeps the per-poly collision).
    fn simple_collision(
        &mut self,
        owner: &Rc<Package>,
        reference: i32,
        mpkg: &Rc<Package>,
        mesh: &StaticMesh,
        world: &[[f64; 4]; 4],
    ) -> Result<Option<(Vec<[f32; 3]>, Vec<u16>)>, String> {
        if let Some((hp, hi)) = self.ex.resolve(owner, reference)? {
            if matches!(hp.read_object(hi)?.0.get("UseSimpleBoxCollision"), Some(Value::Bool(false))) {
                return Ok(None);
            }
        }
        let body = mpkg.read_object(mesh.body_setup)?.0;
        let Some(raw) = body.raw("AggGeom") else {
            return Ok(None);
        };
        let geometry = crate::ue3::package::props_struct(&mpkg.names, raw)?;
        let (mut pos, mut idx) = (Vec::new(), Vec::new());
        for hull in array(mpkg, &geometry, "ConvexElems") {
            let (Some(vertices), Some(faces)) = (hull.raw("VertexData"), hull.raw("FaceTriData")) else {
                continue;
            };
            let base = pos.len();
            for v in vertices.get(4..).unwrap_or_default().chunks_exact(12) {
                let p = [0, 1, 2].map(|a| f32::from_le_bytes(v[a * 4..a * 4 + 4].try_into().unwrap()) as f64);
                let o = rows_matmul4([p[0], p[1], p[2], 1.0], world, 1);
                pos.push([o[0] as f32, o[1] as f32, o[2] as f32]);
            }
            let faces = int_array(faces);
            if faces.len() % 3 != 0 ||
                faces.iter().any(|&f| f < 0 || base + f as usize >= pos.len() || base + f as usize > u16::MAX as usize) {
                return Err(format!("{}: invalid convex hull faces", mpkg.full_path(mesh.body_setup)));
            }
            if faces.is_empty() { continue; }
            let center: [f32; 3] = std::array::from_fn(|k|
                pos[base..].iter().map(|p| p[k]).sum::<f32>() / (pos.len() - base) as f32);
            for face in faces.chunks_exact(3) {
                let [a, b, c] = [0, 1, 2].map(|k| pos[base + face[k] as usize]);
                let ab: [f32; 3] = std::array::from_fn(|k| b[k] - a[k]);
                let ac: [f32; 3] = std::array::from_fn(|k| c[k] - a[k]);
                let normal = [ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2],
                              ab[0] * ac[1] - ab[1] * ac[0]];
                // PhysX hull faces need UE3's outward -cross winding, including mirrored world transforms.
                let outward = (0..3).map(|k| normal[k] * (a[k] - center[k])).sum::<f32>() > 0.0;
                let order = if outward { [0, 2, 1] } else { [0, 1, 2] };
                idx.extend(order.map(|k| (base + face[k] as usize) as u16));
            }
        }
        Ok((!idx.is_empty()).then_some((pos, idx)))
    }

    // --- materials -------------------------------------------------------

    fn base_material_name(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
    ) -> Result<Option<String>, String> {
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok(None);
        };
        let key = (hp.name().to_owned(), hi);
        if let Some(name) = self.base_name_cache.get(&key) {
            return Ok(Some(name.clone()));
        }
        let name = self.ex.material_chain(&hp, hi)?.base_name().to_owned();
        self.base_name_cache.insert(key, name.clone());
        Ok(Some(name))
    }

    fn linear_texels(
        &self,
        pkg: &Package,
        index: i32,
        decode: bool,
        size: Option<u32>,
    ) -> Result<Option<(usize, usize, Vec<[f32; 4]>)>, String> {
        self.ex.linear_texels(pkg, index, decode, size)
    }

    fn add_float_texture(
        &mut self,
        key: &str,
        w: usize,
        h: usize,
        image: Vec<[f32; 4]>,
        masked: bool,
    ) -> i32 {
        self.ex.add_float_texture(key, w, h, image, masked)
    }

    fn material(&mut self, pkg: &Rc<Package>, reference: i32) -> Result<(i32, u32), String> {
        if self.lab {
            if let Some(result) = self.lab_material(pkg, reference)? {
                return Ok(result);
            }
        }
        match self.base_material_name(pkg, reference)?.as_deref() {
            // A story room's call screen (AfterEv06's Big_screen): the runtime draws the scene's SceneCapture over its
            // own placeholder (LAB_SCREEN_FEED).
            Some(name) if name.starts_with("M_Lab_ScreenUI00_Npc") => {
                let key = "story feed";
                let id = match self.ex.id(key) {
                    Some(id) => id,
                    None => self.ex.add_texture(key, FMT_RGBA8, 8, 8, vec![255; 256], 1),
                };
                return Ok((id, FLAG_ALPHA | FLAG_TWO_SIDED | super::exporter::FLAG_SKY_LUT));
            }
            Some("M_Tut_Ring00") => {
                // TUT01-04's broken rings use M_Tut_Ring00_INST, EmissiveColor (0,0,0): a copy of the diffuse keeps
                // them out of tutorial::static_emissive, which lights the intact rings by their diffuse texture.
                let instance = self.ex.resolve(pkg, reference)?;
                if instance.is_some_and(|(p, i)| p.object_name(i) == "M_Tut_Ring00_INST") {
                    let (diffuse, flags) = self.ex.material(pkg, reference)?;
                    let key = "T_Tut_Ring00 unlit";
                    let id = match self.ex.id(key) {
                        Some(id) => id,
                        None => {
                            let t = &self.ex.textures[diffuse as usize];
                            let (f, w, h, d, m) = (t.format, t.width, t.height, t.data.clone(), t.mips);
                            self.ex.add_texture(key, f, w, h, d, m)
                        }
                    };
                    return Ok((id, flags));
                }
            }
            Some("M_Ray_Base_BossRoom00" | "M_RAY_Sludge00") => {
                if let Some(id) = self.baked_texture(pkg, reference)? {
                    return Ok((id, 0));
                }
            }
            // Untextured: diffuse 0.01 (compiled shader).
            Some("M_RAY_Cable00") => return Ok((self.ex.color_texture(&[0.01; 3], 1.0), 0)),
            // The challenge blocks (compiled shader): diffuse (0, 0.02, 0.05), the circuit lines are emissive
            // (challenge_box_glow).
            Some("M_CH_BOX00") => return Ok((self.ex.color_texture(&[0.0, 0.02, 0.05], 1.0), 0)),
            Some(name) if name == "M_Colo_Stand00" || colo_blue_frame(name) => {
                let key = format!("Colosseum shaded diffuse {name}");
                if let Some(id) = self.ex.id(&key) {
                    return Ok((id, 0));
                }
                let (hp, hi) = self.ex.resolve(pkg, reference)?.ok_or("missing Colosseum scenery material")?;
                let mc = self.ex.material_chain(&hp, hi)?;
                let base = mc.base();
                let textures = self.ex.material_textures(&base.package, base.index)?;
                let texture = format!("T_{}", &name[2..]);
                let (tp, ti) = textures.get(&texture).cloned().flatten()
                    .ok_or_else(|| format!("{name}: missing diffuse {texture}"))?;
                let (w, h, mut pixels) = self.linear_texels(&tp, ti, false, None)?
                    .ok_or_else(|| format!("{name}: unsupported diffuse format"))?;
                // Stand diffuse halves in linear space. For the frame, match the shaded teal
                // faces without applying the original post-process to gameplay or HUD colors.
                let scale = if colo_blue_frame(name) { [1.0, 0.68, 0.61] } else { [0.5_f32.powf(1.0 / 2.2); 3] };
                for px in &mut pixels {
                    for (c, gain) in px[..3].iter_mut().zip(scale) {
                        *c *= gain;
                    }
                }
                return Ok((self.add_float_texture(&key, w, h, pixels, false), 0));
            }
            // CH_COMMON's sky dome: unlit, emissive SelectionColor only (black); a trace of its height fog's
            // inscattering colour.
            Some("CH_Sky00") => return Ok((self.ex.color_texture(&[0.004, 0.008, 0.012], 1.0), 0)),
            // Under per-pixel height fog at full opacity the dome is pure fog colour (the Mine's clear pale sky).
            Some("M_MN_Sky00") if self.fog_rays && self.height_fog.is_some_and(|f| f[3] >= 1.0) => {
                let fog = self.height_fog.unwrap();
                return Ok((self.ex.color_texture(&fog[5..8], 1.0), 0));
            }
            Some("M_RAY_DemoPassage00_01") => {
                if let Some((diffuse, _)) = self.broken_floor(pkg, reference)? {
                    return Ok((diffuse, 0));
                }
            }
            _ => {}
        }
        self.ex.material(pkg, reference)
    }

    #[allow(clippy::too_many_arguments)]
    fn gm45_lit_texture(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
        mesh_key: (&str, i32),
        mesh: &StaticMesh,
        tris: &[[i64; 3]],
        uv: &[[f32; 2]],
        world: &[[f64; 4]; 4],
    ) -> Result<(i32, Vec<[f32; 2]>), String> {
        let (hp, hi) = self
            .ex
            .resolve(pkg, reference)?
            .ok_or("missing Gm45 material")?;
        let mc = self.ex.material_chain(&hp, hi)?;
        let sun = self
            .sun
            .as_ref()
            .ok_or("M_Gm45_Model00: missing stage directional light")?;
        let light_rgb = sun.rgb.map(|c| f64::from(c) * sun.brightness);
        let inv = inv3(std::array::from_fn(|i| {
            std::array::from_fn(|j| world[i][j])
        }));
        let light: [f64; 3] =
            std::array::from_fn(|j| gm47_dot(sun.to_light, [inv[0][j], inv[1][j], inv[2][j]]));
        // Translating blocks with the same mesh, material and orientation share the bake.
        let key = format!("Gm45 lit {} {} {mesh_key:?} {light:.6?}", hp.name(), hi);
        let size = 256 * self.ex.quality.artwork_scale() as usize;
        let atlas = colo_atlas_uvs(uv, tris, size)?;
        if let Some(id) = self.ex.id(&key) {
            return Ok((id, atlas));
        }
        let base = mc.base();
        let textures = self.ex.material_textures(&base.package, base.index)?;
        let load = |name, decode| -> Result<Texels, String> {
            let (tp, ti) = textures
                .get(name)
                .cloned()
                .flatten()
                .ok_or_else(|| format!("M_Gm45_Model00: missing {name}"))?;
            self.linear_texels(&tp, ti, decode, Some(size as u32))?
                .ok_or_else(|| format!("M_Gm45_Model00: unsupported {name}"))
        };
        let albedo = load("T_Gm45_Model00", true)?;
        let normal = load("T_Colo_A_Passage00_N", false)?;
        let tint = match mc.vectors.get("Diffuse_coller").map(Vec::as_slice) {
            Some([r, g, b, ..]) => [*r, *g, *b],
            _ => return Err("M_Gm45_Model00_01INST: missing diffuse tint".into()),
        };
        let unpack = |p: [u8; 4]| [p[0], p[1], p[2]].map(|c| f64::from(c) / 127.5 - 1.0);
        let tangents: Vec<_> = mesh
            .normals
            .iter()
            .zip(&mesh.tangents)
            .map(|(&normal, &tangent)| {
                let n = unpack(normal);
                let t = unpack(tangent);
                let sign = f64::from(normal[3]) / 127.5 - 1.0;
                let b = gm47_cross(n, t).map(|v| v * sign);
                [t, b, n].map(|axis| gm47_dot(axis, light))
            })
            .collect();
        let mut pixels = vec![[0.0; 4]; size * size];
        let mut filled = colo_atlas_raster(&atlas, tris, size, None, |at, ids, w| {
            let interp = |f: &dyn Fn(usize) -> f64| (0..3).map(|j| w[j] * f(ids[j])).sum::<f64>();
            let [u, v] = [0, 1].map(|k| interp(&|i| f64::from(uv[i][k])) as f32);
            let a = sample_wrap(&albedo, u, v);
            let [nx, ny, nz, _] = sample_wrap(&normal, u, v);
            let n = gm47_unit([nx, ny, nz].map(|v| 2.0 * v - 1.0));
            let l = gm47_unit([0, 1, 2].map(|k| interp(&|i| tangents[i][k])));
            let ndl = gm47_dot(n, l).max(0.0);
            pixels[at] = [0, 1, 2, 3].map(|k| {
                if k == 3 {
                    1.0
                } else {
                    // As with the Gm47 lift, approximate indirect light with a small fill.
                    let linear = a[k] * tint[k] * (0.12 + light_rgb[k] * ndl);
                    linear.clamp(0.0, 1.0).powf(1.0 / 2.2) as f32
                }
            });
        })?;
        dilate(&mut pixels, &mut filled, size, size, 4);
        let id = self.add_float_texture(&key, size, size, pixels, false);
        Ok((id, atlas))
    }

    /// Trinity's floor blocks: the tinted stone, shared by the seven, and each block's light from the arena's point
    /// lights as a lightmap. Their light environment is off, so nothing else reaches them. The lights stand still:
    /// a raised block keeps the light of its resting place.
    #[allow(clippy::too_many_arguments)]
    fn boss_floor_material(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
        component: i32,
        mesh: &StaticMesh,
        tris: &[[i64; 3]],
        uv: &[[f32; 2]],
        pos: &[[f32; 3]],
        rotation: &[[f64; 3]; 3],
    ) -> Result<(i32, i32, Vec<[f32; 2]>), String> {
        const SIZE: usize = 256;
        let (hp, hi) = self.ex.resolve(pkg, reference)?.ok_or("missing Trinity floor material")?;
        let mc = self.ex.material_chain(&hp, hi)?;
        let base = mc.base();
        let textures = self.ex.material_textures(&base.package, base.index)?;
        let load = |name: &str, decode, size| -> Result<Texels, String> {
            let (tp, ti) = textures
                .get(name)
                .cloned()
                .flatten()
                .ok_or_else(|| format!("Trinity floor: missing {name}"))?;
            self.linear_texels(&tp, ti, decode, size)?
                .ok_or_else(|| format!("Trinity floor: unsupported {name}"))
        };
        let normal = load("T_Colo_A_Passage00_N", false, None)?;
        let stone = load("T_Gm45_Model00", true, None)?;
        let diffuse = if let Some(id) = self.ex.id(COLO_BOSS_FLOOR_DIFFUSE) {
            id
        } else {
            let tint = match mc.vectors.get("Diffuse_coller").map(Vec::as_slice) {
                Some([r, g, b, ..]) => [*r, *g, *b],
                _ => return Err("Trinity floor: missing diffuse tint".into()),
            };
            let (w, h, texels) = stone;
            let image = texels
                .into_iter()
                .map(|t| {
                    std::array::from_fn(|k| {
                        if k == 3 { 1.0 } else { (f64::from(t[k]) * tint[k]).powf(1.0 / 2.2) as f32 }
                    })
                })
                .collect();
            self.ex.add_float_texture(COLO_BOSS_FLOOR_DIFFUSE, w, h, image, false)
        };
        let engine = self.ex.res.package("Engine")?;
        let lights =
            super::colo_opening::point_lights(pkg, &engine, "StaticLightCollectionActor_234", "Unnamed_1")?;
        if lights.is_empty() {
            return Err("Trinity floor: no point light".into());
        }
        // Only the tops are lit in view at rest, so they get most of the atlas.
        let mut top = vec![false; uv.len()];
        for t in tris {
            let up = t.iter().all(|&v| mesh.normals[v as usize][2] > 250);
            t.iter().for_each(|&v| top[v as usize] |= up);
        }
        loop {
            let grown: Vec<_> = tris
                .iter()
                .filter(|t| t.iter().any(|&v| top[v as usize]) && !t.iter().all(|&v| top[v as usize]))
                .copied()
                .collect();
            if grown.is_empty() {
                break;
            }
            grown.iter().flatten().for_each(|&v| top[v as usize] = true);
        }
        let scaled: Vec<[f32; 2]> =
            uv.iter().zip(&top).map(|(u, &top)| if top { *u } else { u.map(|c| c * 0.12) }).collect();
        let atlas = colo_atlas_uvs(&scaled, tris, SIZE)?;
        let unpack = |p: [u8; 4]| [p[0], p[1], p[2]].map(|c| f64::from(c) / 127.5 - 1.0);
        let turn = |v: [f64; 3]| -> [f64; 3] {
            gm47_unit(std::array::from_fn(|j| (0..3).map(|i| v[i] * rotation[i][j]).sum()))
        };
        let frames: Vec<[[f64; 3]; 3]> = mesh
            .normals
            .iter()
            .zip(&mesh.tangents)
            .map(|(&normal, &tangent)| {
                let (n, t) = (unpack(normal), unpack(tangent));
                let sign = f64::from(normal[3]) / 127.5 - 1.0;
                [t, gm47_cross(n, t).map(|v| v * sign), n].map(turn)
            })
            .collect();
        let mut data = vec![[0.0f32; 3]; SIZE * SIZE];
        colo_atlas_raster(&atlas, tris, SIZE, None, |at, ids, w| {
            let interp = |f: &dyn Fn(usize) -> f64| (0..3).map(|j| w[j] * f(ids[j])).sum::<f64>();
            let [u, v] = [0, 1].map(|k| interp(&|i| f64::from(uv[i][k])) as f32);
            let point: [f64; 3] = std::array::from_fn(|k| interp(&|i| f64::from(pos[i][k])));
            let [nx, ny, nz, _] = sample_wrap(&normal, u, v);
            let bump = [nx, ny, nz].map(|c| 2.0 * c - 1.0);
            let n = gm47_unit(std::array::from_fn(|k| {
                (0..3).map(|a| bump[a] * interp(&|i| frames[i][a][k])).sum()
            }));
            let mut light = [0.0; 3];
            for l in &lights {
                let to: [f64; 3] = std::array::from_fn(|k| l[k] - point[k]);
                let reach = (1.0 - gm47_dot(to, to) / (l[3] * l[3])).max(0.0).powf(l[4]);
                let amount = reach * gm47_dot(n, gm47_unit(to)).max(0.0);
                (0..3).for_each(|k| light[k] += l[5 + k] * amount);
            }
            data[at] = light.map(|c| c as f32);
        })?;
        // bake_sun fits the range, fills the gutters and encodes it like the other lightmaps.
        let image = Img3 { w: SIZE, h: SIZE, data };
        let id = self.ex.textures.len() as i32;
        self.lightmap_base.insert(id, image.clone());
        let chain = encode_chain_dxt1(&image, &self.ex);
        self.lightmap_pixels.insert(id, image);
        let key = format!("Trinity floor light {} {component}", pkg.name());
        let size = SIZE as u32;
        let lightmap = self.ex.add_texture(&key, FMT_DXT1, size, size, chain, mip_count(SIZE, SIZE));
        Ok((diffuse, lightmap, atlas))
    }

    #[allow(clippy::too_many_arguments)]
    fn gm47_lit_texture(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
        mesh: &StaticMesh,
        tris: &[[i64; 3]],
        uv: &[[f32; 2]],
        world: &[[f64; 4]; 4],
    ) -> Result<(i32, Vec<[f32; 2]>), String> {
        let (hp, hi) = self
            .ex
            .resolve(pkg, reference)?
            .ok_or("missing Gm47 material")?;
        let mc = self.ex.material_chain(&hp, hi)?;
        let base = mc.base();
        let textures = self.ex.material_textures(&base.package, base.index)?;
        let size = 512 * self.ex.quality.artwork_scale() as usize;
        let load = |name, decode| -> Result<Texels, String> {
            let (tp, ti) = textures
                .get(name)
                .cloned()
                .flatten()
                .ok_or_else(|| format!("M_Gm47_Model: missing {name}"))?;
            self.linear_texels(&tp, ti, decode, Some(size as u32 / 2))?
                .ok_or_else(|| format!("M_Gm47_Model: unsupported {name}"))
        };
        let wall04 = load("T_Colo_A_Wall04", true)?;
        let wall00 = load("T_Colo_A_Wall00", true)?;
        let normal = load("T_Colo_A_Wall00_N", false)?;
        let colors = mesh
            .colors
            .as_deref()
            .ok_or("M_Gm47_Model: missing vertex colors")?;
        let sun = self
            .sun
            .as_ref()
            .ok_or("M_Gm47_Model: missing stage directional light")?;
        let light_rgb = sun.rgb.map(|c| f64::from(c) * sun.brightness);
        let inv = inv3(std::array::from_fn(|i| {
            std::array::from_fn(|j| world[i][j])
        }));
        let local = |v| std::array::from_fn(|j| gm47_dot(v, [inv[0][j], inv[1][j], inv[2][j]]));
        let light = local(sun.to_light);
        // Freeze the specular view at a lift-relative side-scrolling eye. Moving the lift vertically
        // does not change the directional light, but the live camera can frame it differently.
        let eye = local([-2100.0, 0.0, 150.0]);
        let unpack = |p: [u8; 4]| [p[0], p[1], p[2]].map(|c| f64::from(c) / 127.5 - 1.0);
        let varyings: Vec<_> = (0..uv.len())
            .map(|v| {
                let n = unpack(mesh.normals[v]);
                let sign = f64::from(mesh.normals[v][3]) / 127.5 - 1.0;
                let b = gm47_cross(n, unpack(mesh.tangents[v])).map(|c| sign * c);
                let t = gm47_cross(b, n).map(|c| sign * c);
                let view = std::array::from_fn(|k| eye[k] - f64::from(mesh.positions[v][k]));
                let basis = [t, b, n];
                (
                    basis.map(|axis| gm47_dot(axis, light)),
                    basis.map(|axis| gm47_dot(axis, view)),
                    basis.map(|axis| inv.map(|row| gm47_dot(row, axis))),
                )
            })
            .collect();
        let atlas = colo_atlas_uvs(uv, tris, size)?;
        let mut pixels = vec![[0.0; 4]; size * size];
        let mut live_diffuse = vec![[0.0; 4]; size * size];
        let mut reflection = vec![[0.5, 0.5, 0.5, 1.0]; size * size];
        let filled = colo_atlas_raster(
            &atlas,
            tris,
            size,
            Some("M_Gm47_Model: degenerate atlas triangle"),
            |at, ids, w| {
                let interp =
                    |f: &dyn Fn(usize) -> f64| (0..3).map(|j| w[j] * f(ids[j])).sum::<f64>();
                let uv0 = [0, 1].map(|k| interp(&|i| f64::from(uv[i][k])) as f32);
                let sample = |tex| sample_wrap(tex, uv0[0], uv0[1]);
                // Base PSampler2/3/4 bind texture parameters _2/_0/_1. The first two
                // both bind Wall04, so the red lerp cancels. Green is byte 1 of UE3 BGRA.
                let g = interp(&|i| f64::from(colors[i][1])) / 255.0;
                let from = sample(&wall04);
                let to = sample(&wall00);
                let [nx, ny, nz, _] = sample(&normal);
                let n = gm47_unit([nx, ny, nz].map(|c| 2.0 * c - 1.0));
                let l = gm47_unit([0, 1, 2].map(|k| interp(&|i| varyings[i].0[k])));
                let v = gm47_unit([0, 1, 2].map(|k| interp(&|i| varyings[i].1[k])));
                let diffuse = gm47_dot(n, l).max(0.0);
                let nv = gm47_dot(n, v);
                let reflected = std::array::from_fn(|k| 2.0 * nv * n[k] - v[k]);
                let specular = gm47_dot(reflected, l).max(0.0).powi(15);
                let display = |linear: f64| linear.clamp(0.0, 1.0).powf(1.0 / 2.2) as f32;
                for k in 0..3 {
                    // Modest neutral fill for ambient/indirect light omitted by this single-light bake.
                    let albedo = from[k] + (to[k] - from[k]) * g;
                    let linear = albedo * (0.12 + light_rgb[k] * diffuse);
                    live_diffuse[at][k] = display(linear);
                    pixels[at][k] =
                        display(linear + GM47_SPECULAR_GAIN * light_rgb[k] * specular);
                }
                pixels[at][3] = 1.0;
                live_diffuse[at][3] = 1.0;
                let world_to_tangent = std::array::from_fn(|axis| {
                    std::array::from_fn(|k| interp(&|i| varyings[i].2[axis][k]))
                });
                let r = gm47_reflection(n, l, world_to_tangent);
                reflection[at] = [
                    r[0] as f32 * 0.5 + 0.5,
                    r[1] as f32 * 0.5 + 0.5,
                    r[2] as f32 * 0.5 + 0.5,
                    1.0,
                ];
            },
        )?;
        for image in [&mut pixels, &mut live_diffuse, &mut reflection] {
            dilate(image, &mut filled.clone(), size, size, 4);
        }
        // Consecutive MN9L texture IDs, all on the same atlas UV0 except the CPU-only
        // light metadata. Keep D unchanged for old renderers and unsupported GPUs.
        let id = self.add_float_texture(GM47_DIFFUSE, size, size, pixels, false);
        self.add_float_texture(GM47_LIVE_DIFFUSE, size, size, live_diffuse, false);
        self.add_float_texture(GM47_REFLECTION, size, size, reflection, false);
        // D+3: RGBA8 container, not a color sample. Cache the three little-endian floats
        // at load time (before the level texture payload is released).
        let mut spec_rgb = b"GM47".to_vec();
        spec_rgb.extend(
            light_rgb
                .iter()
                .flat_map(|&c| ((GM47_SPECULAR_GAIN * c) as f32).to_le_bytes()),
        );
        self.ex
            .add_texture(GM47_SPECULAR_RGB, FMT_RGBA8, 4, 1, spec_rgb, 1);
        Ok((id, atlas))
    }

    /// M_RAY_DemoPassage00_01, the warehouse floor after Ray's laser, in its damage mask M's UVs (set 1):
    /// glow G = (clamp((0.7, 0.5, 0) * tube^2 * M.g^0.3) + C) * M.g^0.85 (the scrolling T_EGP_TubeEff00 at its mean;
    /// C, a uniform, matched to the reference's red-hot edges);
    /// diffuse = M.b * lerp(lerp(floor, rubble, M.r), G, M.g), the floor untextured like the intact one (white)
    /// and the tiled rubble at its mean. (diffuse, additive glow overlay).
    fn broken_floor(&mut self, pkg: &Rc<Package>, reference: i32) -> Result<Option<(i32, i32)>, String> {
        let key = "broken floor";
        if let (Some(diffuse), Some(glow)) = (self.ex.id(key), self.ex.id("broken floor glow")) {
            return Ok(Some((diffuse, glow)));
        }
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok(None);
        };
        let mc = self.ex.material_chain(&hp, hi)?;
        let base = mc.base();
        let (base_pkg, base_idx) = (base.package.clone(), base.index);
        let textures =
            self.ex
                .material_textures_of(&base_pkg, base_idx, &["Texture2D", "TextureRenderTarget2D"])?;
        let load = |name: &str, decode: bool| -> Result<(usize, usize, Vec<[f32; 4]>), String> {
            let Some(Some((tp, ti))) = textures.get(name).cloned() else {
                return Err(format!("M_RAY_DemoPassage00_01: no {name}"));
            };
            self.linear_texels(&tp, ti, decode, None)?.ok_or_else(|| format!("{name}: format"))
        };
        let (w, h, mask) = load("T_RAY_DemoPassageDam00_M", false)?;
        let mean = |px: &[[f32; 4]]| -> [f32; 3] {
            let n = px.len().max(1) as f32;
            std::array::from_fn(|k| px.iter().map(|p| p[k]).sum::<f32>() / n)
        };
        let tube = mean(&load("T_EGP_TubeEff00", true)?.2);
        let rubble = mean(&load("T_RAY_DemoPassageDam00", true)?.2);
        let hot = [0.7, 0.5, 0.0];
        let edge = [1.0, 0.1, 0.2];
        let mut diffuse = Vec::with_capacity(w * h);
        let mut glow = Vec::with_capacity(w * h);
        for m in &mask {
            let g: [f32; 3] = std::array::from_fn(|k| {
                if m[1] <= 0.0 {
                    0.0
                } else {
                    ((hot[k] * tube[k] * tube[k] * m[1].powf(0.3)).clamp(0.0, 1.0) + edge[k]) * m[1].powf(0.85)
                }
            });
            let d: [f32; 3] = std::array::from_fn(|k| {
                let ground = 1.0 + (rubble[k] - 1.0) * m[0];
                m[2] * (ground + (g[k] - ground) * m[1])
            });
            let enc = |c: [f32; 3]| {
                let e = c.map(|v| v.clamp(0.0, 1.0).powf(1.0 / 2.2));
                [e[0], e[1], e[2], 1.0]
            };
            diffuse.push(enc(d));
            glow.push(enc(g));
        }
        let diffuse_id = self.add_float_texture(key, w, h, diffuse, false);
        let glow_id = self.add_float_texture("broken floor glow", w, h, glow, false);
        Ok(Some((diffuse_id, glow_id)))
    }

    /// M_CH_BOX00's emissive (compiled shader) from its mask M = T_CH_BOX00: M.a * (0, 0.5, 1.2) plus two pulses
    /// panning M.g along the lines, (1.25 M.b g' + 1.3 M.r g'') * (M.b * (0, 0.5, 2) + M.r * (0, 0.1, 0.3)), with
    /// the pulses at the mean of M.g; the mask itself follows it, for the runtime to pan (FLAG_CHALLENGE_BOX).
    fn challenge_box_glow(&mut self, base_pkg: &Rc<Package>, base_idx: i32) -> Result<Option<i32>, String> {
        let key = "challenge box glow";
        if let Some(id) = self.ex.id(key) {
            return Ok(Some(id));
        }
        let textures = self.ex.material_textures_of(base_pkg, base_idx, &["Texture2D"])?;
        let Some(Some((tp, ti))) = textures.get("T_CH_BOX00").cloned() else {
            return Ok(None);
        };
        let Some((w, h, mask)) = self.linear_texels(&tp, ti, true, None)? else {
            return Ok(None);
        };
        let g = mask.iter().map(|m| m[1]).sum::<f32>() / mask.len().max(1) as f32;
        let glow = mask
            .iter()
            .map(|m| {
                let pulse = 1.25 * m[2] * g + 1.3 * m[0] * g;
                let lines = [0.0, 0.5 * m[2] + 0.1 * m[0], 2.0 * m[2] + 0.3 * m[0]];
                let c: [f32; 3] = std::array::from_fn(|k| pulse * lines[k] + m[3] * [0.0, 0.5, 1.2][k]);
                let e = c.map(|v| v.clamp(0.0, 1.0).powf(1.0 / 2.2));
                [e[0], e[1], e[2], 1.0]
            })
            .collect();
        let id = self.add_float_texture(key, w, h, glow, false);
        if self.ex.diffuse_texture_keyed(&tp, ti, "challenge box mask")? != id + 1 {
            return Err("M_CH_BOX00: mask not after its glow".into());
        }
        Ok(Some(id))
    }

    /// mixed_emissive baked at the first layer's size (the others sampled nearest): (texture, scale). Additive
    /// bakes are divided by their largest colour component `scale` (the overlay tint scale^(1/2.2) restores it);
    /// a translucent screen keeps its clamped colour and takes the opacity channel of the first layer.
    #[allow(clippy::type_complexity)]
    fn colo_wall_pulse_curves(&mut self) -> Result<[u8; 2], String> {
        if let Some(ids) = self.colo_wall_curves {
            return Ok(ids);
        }
        let first = self.curves.len();
        let end = u8::try_from(first + 1).map_err(|_| "Colosseum wall pulse curve index overflow")?;
        // E uses 10 * (1 + sin(pi * t / 3)); E01 uses 10 * (1 + sin(t)). The tint includes the 10.
        for period in [6.0, std::f64::consts::TAU] {
            let keys = (0..=64).map(|k| {
                let phase = f64::from(k) / 64.0;
                (period * phase, 1.0 + (std::f64::consts::TAU * phase).sin())
            }).collect();
            self.curves.push((period, keys));
        }
        let ids = [end - 1, end];
        self.colo_wall_curves = Some(ids);
        Ok(ids)
    }

    fn emissive_bloom_texture(
        &mut self,
        package: &Package,
        index: i32,
        tint: [f64; 3],
    ) -> Result<i32, String> {
        let key = format!("emissive bloom {} {tint:?}", package.full_path(index));
        if let Some(id) = self.ex.id(&key) {
            return Ok(id);
        }
        let texture = self.ex.texture(package, index)?;
        let mips = texture.chain(package, self.ex.diffuse_max, 4)?;
        let Some(top) = mips.first() else {
            return Ok(-1);
        };
        if !matches!(texture.format.as_str(), "PF_DXT1" | "PF_DXT5") {
            return Err(format!(
                "{}: unsupported emissive bloom format {}",
                texture.name, texture.format
            ));
        }
        let data = mips
            .iter()
            .flat_map(|mip| {
                let mut rgba = decode_dxt(
                    &mip.data,
                    mip.width as usize,
                    mip.height as usize,
                    &texture.format,
                );
                set_emissive_bloom_alpha(&mut rgba, tint);
                rgba
            })
            .collect();
        Ok(self.ex.add_texture(
            &key,
            FMT_RGBA8,
            top.width,
            top.height,
            data,
            mips.len() as u32,
        ))
    }

    fn mixed_emissive_texture(
        &mut self,
        mc: &super::exporter::MaterialChain,
        name: &str,
        layers: &[(&str, usize, [f64; 3])],
        alpha: Option<usize>,
    ) -> Result<Option<(i32, f64)>, String> {
        let base = mc.base();
        let textures =
            self.ex
                .material_textures_of(&base.package, base.index, &["Texture2D", "TextureRenderTarget2D"])?;
        let is_e = |p: &Rc<Package>, i: i32| p.object_name(i).ends_with("_E");
        let mut refs = Vec::new();
        for (tex, _, _) in layers {
            let source = if *tex == EMISSIVE_E {
                mc.textures.0.iter().map(|(_, t)| t.clone()).find(|(p, i)| is_e(p, *i)).or_else(|| {
                    textures.0.iter().filter_map(|(_, t)| t.clone()).find(|(p, i)| is_e(p, *i))
                })
            } else {
                textures.get(tex).cloned().flatten()
            };
            let Some(source) = source else { return Ok(None) };
            refs.push(source);
        }
        let key = format!(
            "mixed emissive {name} {}",
            refs.iter().map(|(p, i)| p.full_path(*i)).collect::<Vec<_>>().join(" ")
        );
        let scale = if alpha.is_some() {
            1.0
        } else {
            layers.iter().flat_map(|l| l.2).fold(0.0f64, f64::max).max(1e-6)
        };
        if let Some(id) = self.ex.id(&key) {
            return Ok(Some((id, scale)));
        }
        let mut texels = Vec::new();
        for (p, i) in &refs {
            let Some(t) = self.linear_texels(p, *i, true, None)? else { return Ok(None) };
            texels.push(t);
        }
        let (w, h) = (texels[0].0, texels[0].1);
        let mut image = Vec::with_capacity(w * h);
        for y in 0..h {
            for x in 0..w {
                let mut sum = [0.0f64; 3];
                for ((_, channel, color), t) in layers.iter().zip(&texels) {
                    let px = t.2[(y * t.1 / h) * t.0 + x * t.0 / w];
                    for k in 0..3 {
                        let v = if *channel == RGB { px[k] } else { px[*channel] };
                        sum[k] += v as f64 * color[k];
                    }
                }
                let c = sum.map(|v| ((v / scale).clamp(0.0, 1.0) as f32).powf(1.0 / 2.2));
                let a = alpha.map_or(1.0, |ch| texels[0].2[y * w + x][ch]);
                image.push([c[0], c[1], c[2], a]);
            }
        }
        let id = self.add_float_texture(&key, w, h, image, alpha.is_some());
        Ok(Some((id, scale)))
    }

    /// M_Call_Monitor00_09 image pages followed by scan, noise and the third flipbook image.
    fn call_monitor_frames(&mut self, base_pkg: &Rc<Package>, base_idx: i32) -> Result<Option<i32>, String> {
        if let Some(id) = self.ex.id("call monitor 0") {
            return Ok(Some(id));
        }
        let textures =
            self.ex
                .material_textures_of(base_pkg, base_idx, &["Texture2D", "TextureRenderTarget2D"])?;
        let load = |name: &str| -> Result<(usize, usize, Vec<[f32; 4]>), String> {
            let Some(Some((tp, ti))) = textures.get(name).cloned() else {
                return Err(format!("M_Call_Monitor00_09: no {name}"));
            };
            self.linear_texels(&tp, ti, true, Some(self.ex.texture_limit(256)))?.ok_or_else(|| format!("{name}: format"))
        };
        let (w, h, plans0) = load("T_Call_Monitor_Bs11Plans00")?;
        let (w1, h1, plans1) = load("T_Call_Monitor_Bs11Plans01")?;
        let (mw, mh, mon) = load("Base_zk29Mon1")?;
        let (sw, sh, scan) = load("T_Call_Monitor00_E")?;
        let (nw, nh, noise) = load("Base_zk29Noiz1")?;
        let (fw, fh, flip) = load("Base_zk29Mon3")?;
        if (w1, h1) != (w, h) {
            return Err("M_Call_Monitor00_09: plans of different sizes".into());
        }
        let planes: Vec<Vec<f32>> = (0..3)
            .map(|c| {
                let plane: Vec<f32> = mon.iter().map(|p| p[c]).collect();
                crate::image::resize_f32(&plane, mw, mh, w, h, Filter::Bilinear)
            })
            .collect();
        let enc = |c: [f32; 3]| {
            let e = c.map(|v| v.clamp(0.0, 1.0).powf(1.0 / 2.2));
            [e[0], e[1], e[2], 1.0]
        };
        let frames: [Vec<[f32; 4]>; 5] = [
            plans0.iter().map(|p| enc([p[0], p[1], p[2]])).collect(),
            (0..w * h).map(|i| enc([planes[0][i], planes[1][i], planes[2][i]])).collect(),
            plans1.iter().map(|p| enc([p[0], p[1], p[2]])).collect(),
            plans0.iter().map(|p| enc([p[0], p[1], p[2]])).collect(),
            plans1.iter().map(|p| enc([p[0], p[1], p[2]])).collect(),
        ];
        let mut ids = Vec::new();
        for (k, image) in frames.into_iter().enumerate() {
            ids.push(self.add_float_texture(&format!("call monitor {k}"), w, h, image, false));
        }
        for (name, w, h, image) in [("scan", sw, sh, scan), ("noise", nw, nh, noise), ("flip", fw, fh, flip)] {
            let image = image.iter().map(|p| enc([p[0], p[1], p[2]])).collect();
            ids.push(self.add_float_texture(&format!("call monitor {name}"), w, h, image, false));
        }
        if ids.iter().enumerate().any(|(k, &id)| id != ids[0] + k as i32) {
            return Err("M_Call_Monitor00_09: frames not consecutive".into());
        }
        self.ex.textures[ids[0] as usize].flags |= TEXTURE_FRAMES;
        Ok(Some(ids[0]))
    }

    /// M_Gm01_Model00_01, a foothold's direction panel (compiled unlit shader): emissive = PSampler0 (the arrows,
    /// rotated about the centre by Direction / 4 rad) or, with Check, PSampler1 (u mirrored with ClockwiseRotation),
    /// times (0, .5, 2), over its lit (.1, .15, .2) diffuse, taken as the Oil Platform's measured (.076, .085, .223).
    /// Six frames, MN9Gm01Pawn's ScalarStateValueList: 0 up, 1 down, 2 left, 3 right, 4 check, 5 check clockwise.
    fn gm01_panel_frames(&mut self, base_pkg: &Rc<Package>, base_idx: i32) -> Result<Option<i32>, String> {
        if let Some(id) = self.ex.id("gm01 panel 0") {
            return Ok(Some(id));
        }
        let textures = self.ex.material_textures(base_pkg, base_idx)?;
        let mut sources = Vec::new();
        for (_, source) in textures.0.iter().take(2) {
            let Some((tp, ti)) = source.clone() else {
                return Ok(None);
            };
            match self.ex.linear_texels(&tp, ti, true, Some(self.ex.texture_limit(128)))? {
                Some(t) => sources.push(t),
                None => return Ok(None),
            }
        }
        if sources.len() != 2 {
            return Ok(None);
        }
        const BACK: [f32; 3] = [0.076, 0.085, 0.223];
        const GLOW: [f32; 3] = [0.0, 0.5, 2.0];
        let mut ids = Vec::new();
        for frame in 0..6 {
            let (w, h, texels) = &sources[usize::from(frame >= 4)];
            let (w, h) = (*w, *h);
            let angle = [-std::f32::consts::FRAC_PI_2, std::f32::consts::FRAC_PI_2, std::f32::consts::PI, 0.0, 0.0, 0.0]
                [frame];
            let (s, c) = (angle.sin().round(), angle.cos().round());
            let mut image = Vec::with_capacity(w * h);
            for y in 0..h {
                for x in 0..w {
                    let (u, v) = ((x as f32 + 0.5) / w as f32 - 0.5, (y as f32 + 0.5) / h as f32 - 0.5);
                    let (mut u, v) = (c * u - s * v + 0.5, s * u + c * v + 0.5);
                    if frame == 5 {
                        u = 1.0 - u;
                    }
                    let sx = ((u * w as f32).floor() as isize).rem_euclid(w as isize) as usize;
                    let sy = ((v * h as f32).floor() as isize).rem_euclid(h as isize) as usize;
                    let p = texels[sy * w + sx];
                    let e: [f32; 3] = std::array::from_fn(|k| (p[k] * GLOW[k] + BACK[k]).clamp(0.0, 1.0).powf(1.0 / 2.2));
                    image.push([e[0], e[1], e[2], 1.0]);
                }
            }
            ids.push(self.add_float_texture(&format!("gm01 panel {frame}"), w, h, image, false));
        }
        if ids.iter().enumerate().any(|(k, &id)| id != ids[0] + k as i32) {
            return Err("M_Gm01_Model00_01: frames not consecutive".into());
        }
        self.ex.textures[ids[0] as usize].flags |= TEXTURE_FRAMES;
        Ok(Some(ids[0]))
    }

    /// A Prison corridor CCTV screen (M_Call_Monitor00_NN, NN != 09): RT luminance * colour * (scan + .6), drawn by
    /// the runtime over its T_Call_Monitor00_E scan, kept as the batch's flagged diffuse.
    fn call_capture_screen(&mut self, base_pkg: &Rc<Package>, base_idx: i32) -> Result<Option<i32>, String> {
        if let Some(id) = self.ex.id("call capture scan") {
            return Ok(Some(id));
        }
        let textures =
            self.ex
                .material_textures_of(base_pkg, base_idx, &["Texture2D", "TextureRenderTarget2D"])?;
        let Some(Some((tp, ti))) = textures.get("T_Call_Monitor00_E").cloned() else {
            return Ok(None);
        };
        let Some((w, h, scan)) = self.linear_texels(&tp, ti, true, Some(self.ex.texture_limit(256)))? else {
            return Ok(None);
        };
        let image = scan
            .iter()
            .map(|p| {
                let e = [p[0], p[1], p[2]].map(|v| v.clamp(0.0, 1.0).powf(1.0 / 2.2));
                [e[0], e[1], e[2], 1.0]
            })
            .collect();
        let id = self.add_float_texture("call capture scan", w, h, image, false);
        self.ex.textures[id as usize].flags |= TEXTURE_CAPTURE;
        Ok(Some(id))
    }

    /// Cryosphere's CCTV screen (M_MN_Monitor00): luminance(RT) * Color * saturate(T_MiB_BossCompute01 + .6), drawn
    /// by the runtime with the capture over this scan * Color, kept as the batch's flagged diffuse.
    fn wwb_capture_screen(&mut self, base_pkg: &Rc<Package>, base_idx: i32, color: [f64; 3]) -> Result<Option<i32>, String> {
        let key = format!("wwb capture scan {color:?}");
        if let Some(id) = self.ex.id(&key) {
            return Ok(Some(id));
        }
        let textures = self.ex.material_textures_of(base_pkg, base_idx, &["Texture2D", "TextureRenderTarget2D"])?;
        let Some(Some((tp, ti))) = textures.get("T_MiB_BossCompute01").cloned() else {
            return Ok(None);
        };
        let Some((w, h, scan)) = self.linear_texels(&tp, ti, true, Some(self.ex.texture_limit(256)))? else {
            return Ok(None);
        };
        let image = scan
            .iter()
            .map(|p| {
                let e: [f32; 3] =
                    std::array::from_fn(|c| ((p[c] + 0.6).clamp(0.0, 1.0) * color[c] as f32).clamp(0.0, 1.0).powf(1.0 / 2.2));
                [e[0], e[1], e[2], 1.0]
            })
            .collect();
        let id = self.add_float_texture(&key, w, h, image, false);
        self.ex.textures[id as usize].flags |= TEXTURE_CAPTURE;
        Ok(Some(id))
    }

    /// M_Call_Tube01's static emission T_Call_Tube00_E * (1 - its alpha): (display texture over its peak, tint).
    fn call_tube_glow(&mut self, base_pkg: &Rc<Package>, base_idx: i32) -> Result<Option<(i32, [f64; 3])>, String> {
        let textures =
            self.ex
                .material_textures_of(base_pkg, base_idx, &["Texture2D", "TextureRenderTarget2D"])?;
        let Some(Some((tp, ti))) = textures.get("T_Call_Tube00_E").cloned() else {
            return Ok(None);
        };
        let Some((w, h, texels)) = self.linear_texels(&tp, ti, true, None)? else {
            return Ok(None);
        };
        let glow: Vec<[f32; 3]> = texels.iter().map(|p| [p[0], p[1], p[2]].map(|v| v * (1.0 - p[3]))).collect();
        let peak = glow.iter().flatten().fold(0.0f32, |a, &b| a.max(b));
        if peak <= 1.0 / 255.0 {
            return Ok(None);
        }
        let image = glow
            .iter()
            .map(|c| {
                let d = c.map(|v| (v / peak).clamp(0.0, 1.0).powf(1.0 / 2.2));
                [d[0], d[1], d[2], 1.0]
            })
            .collect();
        let id = self.add_float_texture("call tube glow", w, h, image, false);
        Ok(Some((id, [py_round((peak as f64).powf(1.0 / 2.2), 3); 3])))
    }

    /// M_EGP_TubeEff00 (translucent, unlit) on the boss room's wall tubes: emissive = T(uv (-1, 2) + (0, frac(0.3 t)))
    /// Color2 + T(uv + (0, frac(0.5 t))) Color1, opacity = emissive.r; M_EGP_TubeEff00_INST: Color1 = (0.4002, 0,
    /// 1.3), Color2 = (0.01298, 0.8408, 1.4). Port: (the Color1 layer blended by its own opacity, the Color2 layer
    /// added with its opacity over the Color1 layer's mean); belt_uv scrolls both.
    fn tube_eff_layers(&mut self, base_pkg: &Rc<Package>, base_idx: i32) -> Result<Option<(i32, i32)>, String> {
        const COLOR1: [f32; 3] = [0.4002, 0.0, 1.3];
        const COLOR2: [f32; 3] = [0.01298, 0.8408, 1.4];
        let textures = self.ex.material_textures(base_pkg, base_idx)?;
        let Some(Some((tp, ti))) = textures.get("T_EGP_TubeEff00").cloned() else {
            return Ok(None);
        };
        let Some((w, h, texels)) = self.linear_texels(&tp, ti, true, None)? else {
            return Ok(None);
        };
        let mean = texels.iter().map(|p| p[0]).sum::<f32>() / texels.len().max(1) as f32;
        let display = |v: f32| v.clamp(0.0, 1.0).powf(1.0 / 2.2);
        let blend = texels
            .iter()
            .map(|p| {
                let c = COLOR1.map(|k| display(k * p[0]));
                [c[0], c[1], c[2], COLOR1[0] * p[0]]
            })
            .collect();
        let add = texels
            .iter()
            .map(|p| {
                let opacity = COLOR1[0] * mean + COLOR2[0] * p[0];
                let c = COLOR2.map(|k| display(k * p[0] * opacity));
                [c[0], c[1], c[2], 1.0]
            })
            .collect();
        let blend = self.add_float_texture("tube_eff blend", w, h, blend, true);
        let add = self.add_float_texture("tube_eff add", w, h, add, false);
        Ok(Some((blend, add)))
    }

    /// baked_material's product of the material's textures, at the first layer's size.
    fn baked_texture(&mut self, pkg: &Rc<Package>, reference: i32) -> Result<Option<i32>, String> {
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok(None);
        };
        let mc = self.ex.material_chain(&hp, hi)?;
        let name = mc.base_name().to_owned();
        let Some((layers, scale)) = baked_material(&name) else {
            return Ok(None);
        };
        let key = format!("baked {name}");
        if let Some(id) = self.ex.id(&key) {
            return Ok(Some(id));
        }
        let base = mc.base();
        let (base_pkg, base_idx) = (base.package.clone(), base.index);
        let textures =
            self.ex
                .material_textures_of(&base_pkg, base_idx, &["Texture2D", "TextureRenderTarget2D"])?;
        let mut image: Option<(usize, usize, Vec<[f32; 3]>)> = None;
        let mut alpha: Option<Vec<f32>> = None;
        for &(texture, layer) in layers {
            let Some(Some((tp, ti))) = textures.get(texture).cloned() else {
                return Err(format!("{name}: no {texture}"));
            };
            let decode = !matches!(layer, Layer::OpacityRed);
            let (tw, th, texels) =
                self.linear_texels(&tp, ti, decode, None)?.ok_or("baked texture format")?;
            let (w, h, out) = image.get_or_insert_with(|| (tw, th, vec![scale; tw * th]));
            let rgb: Vec<[f32; 3]> = match layer {
                Layer::Mean => {
                    let n = texels.len().max(1) as f32;
                    vec![std::array::from_fn(|k| texels.iter().map(|p| p[k]).sum::<f32>() / n); 1]
                }
                _ if (tw, th) != (*w, *h) => {
                    let planes: Vec<Vec<f32>> = (0..3)
                        .map(|c| {
                            let plane: Vec<f32> = texels.iter().map(|p| p[c]).collect();
                            crate::image::resize_f32(&plane, tw, th, *w, *h, Filter::Bilinear)
                        })
                        .collect();
                    (0..*w * *h).map(|i| [planes[0][i], planes[1][i], planes[2][i]]).collect()
                }
                _ => texels.iter().map(|p| [p[0], p[1], p[2]]).collect(),
            };
            if matches!(layer, Layer::OpacityRed) {
                alpha = Some(rgb.iter().map(|t| t[0]).collect());
                continue;
            }
            for (i, o) in out.iter_mut().enumerate() {
                let t = rgb[if rgb.len() == 1 { 0 } else { i }];
                for k in 0..3 {
                    o[k] *= match layer {
                        Layer::Inverse => 1.0 - t[k],
                        _ => t[k],
                    };
                }
            }
        }
        let (w, h, out) = image.ok_or("baked material without layers")?;
        let display = out
            .iter()
            .enumerate()
            .map(|(i, p)| {
                let d = p.map(|v| v.clamp(0.0, 1.0).powf(1.0 / 2.2));
                [d[0], d[1], d[2], alpha.as_ref().map_or(1.0, |a| a[i])]
            })
            .collect();
        let still = self.add_float_texture(&key, w, h, display, alpha.is_some());
        if let Some((tag, names)) = ray_monitor_layers(&name, layers) {
            // Collect first so an incomplete material leaves the untagged fallback intact.
            let load = |name| {
                let (tp, ti) = textures
                    .get(name)
                    .and_then(Option::as_ref)
                    .ok_or_else(|| format!("missing {name}"))?;
                let texture = self.ex.texture(tp, *ti)?;
                let format = match texture.format.as_str() {
                    "PF_DXT1" => FMT_DXT1,
                    "PF_DXT5" => FMT_DXT5,
                    _ => return Err(format!("unsupported {name} format {}", texture.format)),
                };
                let mips = texture.chain(tp, self.ex.diffuse_max, 4)?;
                let first = mips.first().ok_or_else(|| format!("no mips for {name}"))?;
                Ok((
                    format,
                    first.width,
                    first.height,
                    mips.len() as u32,
                    mips.into_iter()
                        .flat_map(|mip| mip.data)
                        .collect::<Vec<_>>(),
                ))
            };
            match names
                .iter()
                .map(|&name| load(name))
                .collect::<Result<Vec<_>, _>>()
            {
                Ok(inputs) => {
                    for (layer, (format, w, h, count, data)) in names.into_iter().zip(inputs) {
                        self.ex.add_texture(
                            &format!("{key} input {layer}"),
                            format,
                            w,
                            h,
                            data,
                            count,
                        );
                    }
                    self.ex.textures[still as usize].flags |= tag;
                }
                Err(error) => eprintln!("{name}: {error}; keeping monitor still"),
            }
        }
        Ok(Some(still))
    }

    fn monitor_texture(
        &mut self,
        pkg: &Package,
        index: i32,
        w: usize,
        h: usize,
    ) -> Result<i32, String> {
        let key = format!("monitor {}", pkg.full_path(index));
        if let Some(id) = self.ex.id(&key) {
            return Ok(id);
        }
        let t = Texture::read(pkg, index, self.ex.res.cooked())?;
        let mip = t.mip(pkg, self.ex.texture_limit(4096))?.ok_or("monitor texture without data")?;
        let (sw, sh) = (mip.width as usize, mip.height as usize);
        let (w, h) = if self.ex.quality == super::Quality::High { (sw, sh) } else { (w, h) };
        let rgba = decode_dxt(&mip.data, sw, sh, &t.format);
        let mut rgb = Image {
            width: sw,
            height: sh,
            channels: 3,
            data: rgba
                .chunks_exact(4)
                .flat_map(|p| [p[0], p[1], p[2]])
                .collect(),
        };
        let mut alpha = super::exporter::channel(sw, sh, &rgba, 3);
        if (sw, sh) != (w, h) {
            rgb = rgb.resize(w, h, Filter::Lanczos);
            alpha = alpha.resize(w, h, Filter::Lanczos);
        }
        let dxt5 = t.format == "PF_DXT5";
        let mut levels = Vec::new();
        let mut count = 0;
        loop {
            let (lw, lh) = (rgb.width, rgb.height);
            if dxt5 {
                let px: Vec<f32> = rgb
                    .data
                    .chunks_exact(3)
                    .zip(&alpha.data)
                    .flat_map(|(p, &a)| [p[0], p[1], p[2], a].map(|v| v as f32 / 255.0))
                    .collect();
                levels.extend(self.ex.encode_dxt5(&px, lw, lh));
            } else {
                let px: Vec<f32> = rgb.data.iter().map(|&v| v as f32 / 255.0).collect();
                levels.extend(self.ex.encode_dxt1(&px, lw, lh));
            }
            count += 1;
            if lw.min(lh) < 8 {
                break;
            }
            rgb = rgb.resize(lw / 2, lh / 2, Filter::Box);
            alpha = alpha.resize(lw / 2, lh / 2, Filter::Box);
        }
        Ok(self.ex.add_texture(
            &key,
            if dxt5 { FMT_DXT5 } else { FMT_DXT1 },
            w as u32,
            h as u32,
            levels,
            count,
        ))
    }

    /// One vertex_blend_groups group of M_Mine_A_Cliff00(_01): mix(mix(S5, S6, R), S7, G) of the compiled samplers
    /// (texture list entries 3..5, after the three normal maps). Pure groups keep the source texture.
    fn vertex_blend_texture(&mut self, pkg: &Rc<Package>, reference: i32, blend: [u8; 2]) -> Result<i32, String> {
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok(-1);
        };
        let mc = self.ex.material_chain(&hp, hi)?;
        let (bp, bi) = (mc.base().package.clone(), mc.base().index);
        let list: Vec<Option<Ref>> = self.ex.material_textures(&bp, bi)?.0.into_iter().map(|(_, t)| t).collect();
        if list.len() != 6 || list[3..].iter().any(|t| t.is_none()) {
            return Ok(-1);
        }
        let layers: Vec<Ref> = list[3..].iter().map(|t| t.clone().unwrap()).collect();
        let (r, g) = (blend[0] as f32 / 2.0, blend[1] as f32 / 2.0);
        let weights = [(1.0 - r) * (1.0 - g), r * (1.0 - g), g];
        if let Some(k) = weights.iter().position(|&w| w == 1.0) {
            return self.ex.diffuse_texture(&layers[k].0, layers[k].1);
        }
        let key = format!("vertex blend {} {bi} {blend:?}", bp.name());
        if let Some(id) = self.ex.id(&key) {
            return Ok(id);
        }
        let mut texels = Vec::new();
        for (p, i) in &layers {
            match self.linear_texels(p, *i, true, None)? {
                Some(t) => texels.push(t),
                None => return Ok(-1),
            }
        }
        let (w, h) = texels.iter().fold((0, 0), |(w, h), t| (w.max(t.0), h.max(t.1)));
        let sample = |t: &(usize, usize, Vec<[f32; 4]>), x: usize, y: usize| t.2[(y * t.1 / h) * t.0 + x * t.0 / w];
        let encode = |x: f32| {
            if x <= 0.0031308 {
                x * 12.92
            } else {
                1.055 * x.powf(1.0 / 2.4) - 0.055
            }
        };
        let image = (0..w * h)
            .map(|n| {
                let (x, y) = (n % w, n / w);
                let px: Vec<[f32; 4]> = texels.iter().map(|t| sample(t, x, y)).collect();
                std::array::from_fn(|c| {
                    let v = px[0][c] * weights[0] + px[1][c] * weights[1] + px[2][c] * weights[2];
                    if c < 3 { encode(v) } else { 1.0 }
                })
            })
            .collect();
        Ok(self.add_float_texture(&key, w, h, image, false))
    }

    /// Flat 8x8 RGBA8 for one water_groups group. The compiled shader ends at mix(scene, Color, depth fade) blended
    /// with mix(Opacity0, Opacity1, blue); the fade is clamped to >= ClampMin (0.985), so it is the colour itself.
    /// Opacity is a port choice matched to the reference murk (~12 % of the scene through the shallow green).
    fn ray_water_ripples(&mut self, pkg: &Rc<Package>, reference: i32) -> Result<Option<i32>, String> {
        let key = "RAY_Water00 ripples";
        if let Some(id) = self.ex.id(key) {
            return Ok(Some(id));
        }
        let (hp, hi) = self.ex.resolve_some(pkg, reference)?;
        let mc = self.ex.material_chain(&hp, hi)?;
        let base = mc.base();
        let textures = self.ex.material_textures(&base.package, base.index)?;
        let mask_ref = textures.get("T_RAY_WaterMask00").cloned().flatten().or_else(|| {
            // Some cooked copies omit the vertex-stage mask from the compiled texture list.
            let path = base.package.full_path(base.index);
            let (group, _) = path.rsplit_once('.')?;
            let index = base.package.lookup(&format!("{group}.T_RAY_WaterMask00"))?;
            Some((base.package.clone(), index))
        });
        let Some((tp, ti)) = mask_ref else { return Ok(None) };
        let Some((w, h, mask)) = self.linear_texels(&tp, ti, false, Some(32))? else {
            return Ok(None);
        };
        let hq = self.ex.quality == super::Quality::High;
        // The source is clamped. Mirror it both ways so the world-space pan wraps without a seam.
        let mirror = |x: usize, n: usize| { let x = x % (2 * n); x.min(2 * n - 1 - x) };
        let at = |x, y| mask[mirror(y, h) * w + mirror(x, w)][0];
        let mut image = Vec::with_capacity(4 * w * h);
        for y in 0..2 * h {
            for x in 0..2 * w {
                let m = at(x, y);
                let mut rgb = [0.085 + 0.12 * m, 0.10 + 0.14 * m, 0.125 + 0.15 * m];
                // HQ bakes a cool specular glint into the same sample, not a reflection of the current scene.
                if hq {
                    let slope = (at(x, y + 1) - at(x, y + 2 * h - 1)).abs();
                    let glint = m * (slope * 3.0).min(1.0);
                    for (c, light) in rgb.iter_mut().zip([0.11, 0.19, 0.24]) {
                        *c += light * glint;
                    }
                }
                image.push([rgb[0], rgb[1], rgb[2], 0.49 + 0.16 * m]);
            }
        }
        Ok(Some(self.add_float_texture(key, 2 * w, 2 * h, image, true)))
    }

    fn water_texture(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
        group: u32,
    ) -> Result<i32, String> {
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok(-1);
        };
        let key = format!("water {} {hi} {group}", hp.name());
        if let Some(id) = self.ex.id(&key) {
            return Ok(id);
        }
        let mc = self.ex.material_chain(&hp, hi)?;
        let color = |name: &str, fallback: [f64; 3]| {
            mc.vectors
                .get(name)
                .map(|v| [v[0], v[1], v[2]])
                .unwrap_or(fallback)
        };
        let deep = color("Color1", [0.0092, 0.0136, 0.0331]);
        let shallow = color("Color2", [0.58, 0.075, 0.0]);
        let (c, alpha) = match group {
            0 => (deep, 0.78),
            1 => (shallow, 0.88),
            // Surface strips: the lit term brightens them.
            2 => (deep.map(|x| x * 4.0), 0.5),
            _ => (shallow.map(|x| x * 4.0), 0.5),
        };
        let mut px = c.map(|x| (x.clamp(0.0, 1.0).powf(1.0 / 2.2) * 255.0).round() as u8);
        let mut alpha = alpha;
        // Port choice (user request): Water Works' murky olive / navy sheets hid Beck and the enemies swimming behind
        // them. Light, mostly clear blue keeps the characters readable and still tints the reservoirs.
        if hp.name().starts_with("Map05_") {
            (px, alpha) = match group {
                0 => ([40, 120, 200], 0.50),
                1 => ([70, 165, 225], 0.42),
                2 => ([160, 220, 250], 0.55),
                _ => ([190, 235, 255], 0.55),
            };
        }
        let data: Vec<u8> = (0..64)
            .flat_map(|_| [px[0], px[1], px[2], (alpha * 255.0f64).round() as u8])
            .collect();
        Ok(self.ex.add_texture(&key, FMT_RGBA8, 8, 8, data, 1))
    }

    /// ([(diffuse, flags, tint)] additive overlays, replacing (diffuse, flags)) for ported emissive materials.
    #[allow(clippy::type_complexity)]
    fn emission(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
    ) -> Result<(Vec<(i32, u32, [f64; 3])>, Option<(i32, u32)>), String> {
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok((Vec::new(), None));
        };
        let key = (hp.name().to_owned(), hi);
        if let Some(cached) = self.emission_cache.get(&key) {
            return Ok(cached.clone());
        }
        let mc = self.ex.material_chain(&hp, hi)?;
        let base = mc.base();
        let (base_pkg, base_idx) = (base.package.clone(), base.index);
        let name = mc.base_name().to_owned();
        let mut result = (Vec::new(), None);
        if name == "M_CH_BOX00" {
            if let Some(id) = self.challenge_box_glow(&base_pkg, base_idx)? {
                result = (vec![(id, FLAG_ADDITIVE | FLAG_CHALLENGE_BOX, [1.0; 3])], None);
            }
            self.emission_cache.insert(key, result.clone());
            return Ok(result);
        }
        if name == "M_Gm45_Model00" {
            // Gm45's visible circuit term uses Light * 10 * (1 + sin(t)), not Diffuse_coller.
            let color = match mc.vectors.get("Light").map(Vec::as_slice) {
                Some([r, g, b, ..]) => [*r, *g, *b],
                Some(_) => return Err("invalid Gm45 Light color".into()),
                None => [0.2, 1.0, 1.0],
            };
            let textures = self.ex.material_textures(&base_pkg, base_idx)?;
            let (tp, ti) = textures.get("T_Gm45_Model00_E").cloned().flatten()
                .ok_or("missing Gm45 floor emission mask")?;
            let id = self.ex.diffuse_texture(&tp, ti)?;
            if id < 0 {
                return Err("unsupported Gm45 floor emission mask".into());
            }
            let curve = self.colo_wall_pulse_curves()?[1];
            let flags = FLAG_ADDITIVE | FLAG_FLICKER | u32::from(curve) << FLICKER_CURVE_SHIFT;
            result.0.push((id, flags, color.map(|c| py_round((10.0 * c).powf(1.0 / 2.2), 3))));
            // BaseColler_Multiply zeros one term, but the original still shades the stone texture.
            let multiply = mc.chain.iter()
                .flat_map(|link| array(&link.package, &link.props, "ScalarParameterValues"))
                .find(|el| name_value(el, "ParameterName").as_deref() == Some("BaseColler_Multiply"))
                .map(|el| el.number("ParameterValue").unwrap_or(0.0)); // zero is not serialized
            if multiply == Some(0.0) {
                let base = if let Some(id) = self.ex.id(COLO_FLOOR_DIFFUSE) {
                    id
                } else {
                    let (tp, ti) = textures.get("T_Gm45_Model00").cloned().flatten()
                        .ok_or("missing Gm45 floor diffuse")?;
                    let (w, h, pixels) = self.linear_texels(&tp, ti, false, Some(256))?
                        .ok_or("unsupported Gm45 floor diffuse format")?;
                    let data = pixels.into_iter().flat_map(|[r, g, b, _]| {
                        let shade = 0.2126 * r + 0.7152 * g + 0.0722 * b;
                        [2.0 + 16.0 * shade, 10.0 + 36.0 * shade, 11.0 + 38.0 * shade, 255.0].map(|c: f32| c.round() as u8)
                    }).collect();
                    let mut image = Image::from_rgba(w, h, data);
                    let mut levels = Vec::new();
                    let mut count = 0;
                    loop {
                        levels.extend_from_slice(&image.data);
                        count += 1;
                        if image.width.min(image.height) <= 8 {
                            break;
                        }
                        image = image.resize(image.width / 2, image.height / 2, Filter::Box);
                    }
                    self.ex.add_texture(COLO_FLOOR_DIFFUSE, FMT_RGBA8, w as u32, h as u32, levels, count)
                };
                result.1 = Some((base, 0));
            }
            self.emission_cache.insert(key, result.clone());
            return Ok(result);
        }
        let highway = self.ex.highway_materials;
        if highway && highway::highway_skips_emission(&name) {
            self.emission_cache.insert(key, result.clone());
            return Ok(result);
        }
        let tower_lamp = mc.chain.iter().any(|link| link.package.object_name(link.index) == "M_RAT_Light00_INST");
        let display = if tower_lamp {
            let color = mc.chain.iter()
                .flat_map(|link| array(&link.package, &link.props, "VectorParameterValues"))
                .find(|value| name_value(value, "ParameterName").as_deref() == Some("EmissiveColor"))
                .and_then(|value| fixed_value(&value, "ParameterValue"))
                .ok_or("Radio Tower lamp without EmissiveColor")?;
            Some((EMISSIVE_E, [color[0] * color[3], color[1] * color[3], color[2] * color[3]], None))
        } else if highway {
            highway::highway_emissive(&name).or_else(|| display_emissive(&name))
        } else {
            let param = param_emissive(&name).or_else(|| if self.opening { opening_emissive(&name) } else { None });
            if display_emissive(&name).is_none() && (stage_emissive(&name).is_some() || param.is_some()) {
                self.keeps_tint.insert(key.clone());
            }
            display_emissive(&name).or_else(|| stage_emissive(&name)).or_else(|| {
                param.map(|(tex, param, default)| {
                    let c = mc.vectors.get(param).cloned().unwrap_or_else(|| default.to_vec());
                    (tex, [c[0] * c[3], c[1] * c[3], c[2] * c[3]], None)
                })
            })
        };
        if let Some((tex, mut color, scalar)) = display {
            let instance = mc.chain[0]
                .package
                .full_path(mc.chain[0].index)
                .to_lowercase();
            let driven = self.flicker_mics.get(&instance).cloned();
            let flicker = matches!((&scalar, &driven), (Some(s), Some((_, p))) if p == s);
            let mut gain = if flicker {
                1.0
            } else {
                mc.chain
                    .iter()
                    .flat_map(|link| array(&link.package, &link.props, "ScalarParameterValues"))
                    .find(|el| {
                        scalar.is_some() && name_value(el, "ParameterName").as_deref() == scalar
                    })
                    .map(|el| el.number("ParameterValue").unwrap_or(1.0))
                    .unwrap_or(1.0)
            };
            if highway
                && name == "M_Tut_StreetPorl00"
                && mc.chain[0]
                    .package
                    .full_path(mc.chain[0].index)
                    .starts_with("HiW_A_Road00.")
            {
                if hp.name().eq_ignore_ascii_case("Map13_Stage01")
                    || hp.name().eq_ignore_ascii_case("Map13_Stage03")
                {
                    // Both open-road maps use this tint in the no-lightmap shader. The off instance uses the
                    // regular pole shader and sets Change_Emissive_Light to zero.
                    color = [4.0, 6.0, 0.75];
                    if gain <= 0.0 {
                        self.emission_cache.insert(key, result.clone());
                        return Ok(result);
                    }
                } else {
                    gain = highway::LAMP_GAIN;
                }
            }
            let mut textures = self.ex.material_textures(&base_pkg, base_idx)?;
            if textures.0.is_empty() {
                // A reflection capture in the list (M_Ray_Base_BossRoom00).
                textures = self.ex.material_textures_of(
                    &base_pkg,
                    base_idx,
                    &["Texture2D", "TextureRenderTarget2D"],
                )?;
            }
            let source = if tex == EMISSIVE_E {
                let is_e = |p: &Rc<Package>, i: i32| p.object_name(i).ends_with("_E");
                mc.textures
                    .0
                    .iter()
                    .map(|(_, t)| t.clone())
                    .find(|(p, i)| is_e(p, *i))
                    .or_else(|| {
                        textures
                            .0
                            .iter()
                            .filter_map(|(_, t)| t.clone())
                            .find(|(p, i)| is_e(p, *i))
                    })
            } else {
                textures.get(tex).cloned().flatten()
            };
            let tint = color.map(|c| py_round((c * gain).powf(1.0 / 2.2), 3));
            let diffuse = match source {
                Some((tp, ti)) if name == "M_WH_OvalRoomDesk00" => {
                    self.emissive_bloom_texture(&tp, ti, tint)?
                }
                Some((tp, ti)) => self.ex.diffuse_texture(&tp, ti)?,
                None => -1,
            };
            if diffuse >= 0 && color.iter().any(|&c| c > 0.0) {
                let flags = FLAG_ADDITIVE
                    | if flicker {
                        FLAG_FLICKER | (driven.unwrap().0 as u32) << FLICKER_CURVE_SHIFT
                    } else {
                        0
                    };
                result = (vec![(diffuse, flags, tint)], None);
            }
        } else if let Some(color) = colo_wall_color(&name) {
            self.keeps_tint.insert(key.clone());
            let curves = self.colo_wall_pulse_curves()?;
            // Compensate for adding the gamma-encoded overlays rather than summing in linear light.
            let lift = name == "M_Gm47_Model";
            let gain = if lift || colo_blue_frame(&name) { 0.365 } else { 1.0 };
            // The lift shares Wall00's mask sources and pulse uniforms; reuse the overlay textures.
            let mask_key = if lift { "M_Colo_A_Wall00" } else { &name };
            for (texture, curve) in ["Colo_A_Wall00_E", "Colo_A_Wall00_E01"].into_iter().zip(curves) {
                let (id, scale) = self.mixed_emissive_texture(&mc, mask_key, &[(texture, RGB, color)], None)?
                    .ok_or_else(|| format!("{name}: missing or unsupported emission mask {texture}"))?;
                let flags = FLAG_ADDITIVE | FLAG_FLICKER | u32::from(curve) << FLICKER_CURVE_SHIFT;
                result.0.push((id, flags, [py_round(gain * scale.powf(1.0 / 2.2), 3); 3]));
            }
        } else if let Some((layers, alpha)) = mixed_emissive(&name) {
            self.keeps_tint.insert(key.clone());
            if let Some((id, scale)) = self.mixed_emissive_texture(&mc, &name, layers, alpha)? {
                result = match alpha {
                    Some(_) => (Vec::new(), Some((id, FLAG_ALPHA))),
                    None => (vec![(id, FLAG_ADDITIVE, [py_round(scale.powf(1.0 / 2.2), 3); 3])], None),
                };
            }
        } else if let Some((flags, names)) = animated_material(&name) {
            let textures = self.ex.material_textures(&base_pkg, base_idx)?;
            let mut ids = Vec::new();
            for n in names {
                ids.push(match textures.get(n).cloned().flatten() {
                    Some((tp, ti)) => {
                        self.ex
                            .diffuse_texture_keyed(&tp, ti, &format!("animated {name} {n}"))?
                    }
                    None => -1,
                });
            }
            if ids[0] >= 0
                && ids
                    .iter()
                    .enumerate()
                    .all(|(k, &id)| id == ids[0] + k as i32)
            {
                result = if flags & FLAG_HOLO != 0 {
                    (Vec::new(), Some((ids[0], flags)))
                } else {
                    (vec![(ids[0], flags, [1.0; 3])], None)
                };
            }
        } else if name == "M_Gm12" {
            let textures = self.ex.material_textures_of(
                &base_pkg,
                base_idx,
                &["Texture2D", "TextureRenderTarget2D"],
            )?;
            let mut ids = Vec::new();
            for (n, w, h) in MONITOR_TEXTURES {
                ids.push(match textures.get(n).cloned().flatten() {
                    Some((tp, ti)) => self.monitor_texture(&tp, ti, w, h)?,
                    None => -1,
                });
            }
            if ids[0] >= 0
                && ids
                    .iter()
                    .enumerate()
                    .all(|(k, &id)| id == ids[0] + k as i32)
            {
                result = (Vec::new(), Some((ids[0], FLAG_MONITOR)));
            }
        } else if name == "M_Call_Monitor00_09" {
            if let Some(first) = self.call_monitor_frames(&base_pkg, base_idx)? {
                let tn = mc
                    .chain
                    .iter()
                    .flat_map(|link| array(&link.package, &link.props, "ScalarParameterValues"))
                    .find(|el| name_value(el, "ParameterName").as_deref() == Some("TextureNum"))
                    .and_then(|el| el.number("ParameterValue"))
                    .unwrap_or(0.0);
                result = (Vec::new(), Some((first + tn.clamp(0.0, 4.0) as i32, 0)));
            }
        } else if name == "M_Gm01_Model00_01" {
            if let Some(first) = self.gm01_panel_frames(&base_pkg, base_idx)? {
                let scalar = |param: &str| {
                    mc.chain
                        .iter()
                        .flat_map(|link| array(&link.package, &link.props, "ScalarParameterValues"))
                        .find(|el| name_value(el, "ParameterName").as_deref() == Some(param))
                        .and_then(|el| el.number("ParameterValue"))
                        .unwrap_or(0.0)
                };
                let direction = scalar("Direction");
                let frame = if scalar("Check") > 0.0 {
                    4 + i32::from(scalar("ClockwiseRotation") > 0.0)
                } else if direction < -3.0 {
                    0
                } else if direction > 9.0 {
                    2
                } else if direction > 3.0 {
                    1
                } else {
                    3
                };
                result = (Vec::new(), Some((first + frame, 0)));
            }
        } else if name == "M_MN_Monitor00" {
            let color = mc.chain.iter()
                .flat_map(|link| array(&link.package, &link.props, "VectorParameterValues"))
                .find(|value| name_value(value, "ParameterName").as_deref() == Some("Color"))
                .and_then(|value| fixed_value(&value, "ParameterValue"))
                .map_or([1.0; 3], |c| [c[0], c[1], c[2]]);
            if let Some(id) = self.wwb_capture_screen(&base_pkg, base_idx, color)? {
                result = (Vec::new(), Some((id, 0)));
            }
        } else if name.strip_prefix("M_Call_Monitor00_").is_some_and(|n| n.len() == 2 && n != "09") {
            if let Some(id) = self.call_capture_screen(&base_pkg, base_idx)? {
                result = (Vec::new(), Some((id, 0)));
            }
        } else if (name.starts_with("M_RAY_BossMonitor") || name == "M_Fact_Display00" || name == "MN_Monitor01")
            && baked_material(&name).is_some()
        {
            if let Some(id) = self.baked_texture(pkg, reference)? {
                let alpha = name == "M_Fact_Display00";
                result = (Vec::new(), Some((id, if alpha { FLAG_ALPHA } else { 0 })));
            }
        } else if name == "M_RAY_DemoPassage00_01" {
            if let Some((_, glow)) = self.broken_floor(pkg, reference)? {
                result = (vec![(glow, FLAG_ADDITIVE, [1.0; 3])], None);
            }
        } else if name == "M_RAY_TankSurface00" {
            if let Some(id) = self.baked_texture(pkg, reference)? {
                result = (vec![(id, FLAG_ADDITIVE, [1.0; 3])], None);
            }
        } else if name == "M_EGP_TubeEff00" {
            if let Some((blend, add)) = self.tube_eff_layers(&base_pkg, base_idx)? {
                result = (
                    vec![(add, FLAG_ADDITIVE | FLAG_BELT | 3 << 25 | FLAG_BELT_V, [1.0; 3])],
                    Some((blend, FLAG_ALPHA | FLAG_BELT | 2 << 25 | FLAG_BELT_V)),
                );
            }
        } else if name == "M_Call_Tube01" {
            // Emissive = mix(E, flow, E.a): the static part E * (1 - E.a); the flow is material_glow's energy overlay.
            if let Some((id, tint)) = self.call_tube_glow(&base_pkg, base_idx)? {
                result = (vec![(id, FLAG_ADDITIVE, tint)], None);
            }
        } else if name == "M_Fact_Screen01" {
            // Translucent, untextured: colour * Fresnel^k as diffuse and emissive, opacity Fresnel * 0.5;
            // the Fresnel term flattened to the camera angle.
            let flat = self.ex.color_texture(&[0.0, 1.0, 0.25], 0.55);
            result = (Vec::new(), Some((flat, FLAG_ALPHA)));
        } else if name == "M_Fact_Glass00" {
            // Emissive (0.659, 1.125, 1.3) * F, opacity 0.5 F, F = (1 - N.V)^0.4. The cases' normals are smoothed
            // (|N.x| 0.5..1), so F is baked over the camera-facing normal (u = |N.x|, glass_uv) for a camera
            // straight in front; the lightmapped diffuse term is left out.
            let (w, h) = (32usize, 4usize);
            let mut image = Vec::with_capacity(w * h);
            for _ in 0..h {
                for i in 0..w {
                    let d = (i as f32 + 0.5) / w as f32;
                    let f = (1.0 - d).powf(0.4);
                    let rgb = [0.659f32, 1.125, 1.3].map(|c| (c * f).clamp(0.0, 1.0).powf(1.0 / 2.2));
                    image.push([rgb[0], rgb[1], rgb[2], 0.5 * f]);
                }
            }
            let id = self.ex.add_float_texture("fact_glass fresnel", w, h, image, true);
            result = (Vec::new(), Some((id, FLAG_ALPHA)));
        } else if name == "M_RAY_Water00" {
            // Depth-faded towards its water colour over the scene (refracted): taken as a dark film over the sludge.
            let flat = self.ex.color_texture(&[0.02, 0.03, 0.035], 0.6);
            result = (Vec::new(), Some((flat, FLAG_ALPHA)));
        } else if name == "M_EGP_Generator01" {
            // Unlit, emissive only (material_glow's energy flow): a black base.
            let black = self.ex.color_texture(&[0.0; 3], 1.0);
            result = (Vec::new(), Some((black, 0)));
        }
        // These arena materials emit inside the retail opaque pass, before height fog.
        if matches!(name.as_str(), "M_Colo_Stand00" | "M_Colo_Wall00" | "M_Colo_Wall01" |
                                   "M_Colo_Wall02" | "M_Colo_Wall03" | "M_Colo_Wall04") {
            for &(id, _, _) in &result.0 {
                self.ex.textures[id as usize].flags |= TEXTURE_COLO_ARENA_GLOW;
            }
        }
        self.emission_cache.insert(key, result.clone());
        Ok(result)
    }

    /// (texture, tint, summed-area table over a 2x2 tiling, w, h) for a texture-masked glow.
    fn glow_texture(
        &mut self,
        name: &str,
        spec: &GlowSpec,
        pkg: &Rc<Package>,
        reference: i32,
    ) -> Result<Option<(i32, [f64; 3], Vec<i64>, usize, usize)>, String> {
        let (hp, hi) = self.ex.resolve_some(pkg, reference)?;
        let mc = self.ex.material_chain(&hp, hi)?;
        let base = mc.base();
        let textures = self
            .ex
            .material_textures(&base.package.clone(), base.index)?;
        let mut param = mc.textures.get(spec.texture).cloned();
        if param.is_none() && spec.texture.starts_with("MaterialExpression") {
            // The base material's own sections use the parameter expression's default texture.
            let path = format!("{}.{}", base.package.full_path(base.index), spec.texture);
            if let Some(expr) = base.package.lookup(&path) {
                let t = object_value(&base.package.read_object(expr)?.0, "Texture");
                if t != 0 {
                    param = self.ex.resolve(&base.package, t)?;
                }
            }
        }
        let Some((bp, bi)) = param.or_else(|| textures.get(spec.texture).cloned().flatten()) else {
            return Ok(None);
        };
        // The belt has a single 1024² DXT5 mip, even in the Standard export.
        let belt_mip = (spec.texture == "T_MiB_A_Belt00").then_some(1024);
        let Some((w, h, tex)) = self.linear_texels(&bp, bi, true, belt_mip)? else {
            return Ok(None);
        };
        let mut color = spec.color.map(|c| c as f32);
        if let Some(param) = spec.color_param {
            if let Some(v) = mc
                .chain
                .iter()
                .flat_map(|link| array(&link.package, &link.props, "VectorParameterValues"))
                .find(|el| name_value(el, "ParameterName").as_deref() == Some(param))
                .and_then(|el| fixed_value(&el, "ParameterValue"))
            {
                color = [v[0] as f32, v[1] as f32, v[2] as f32];
            }
        }
        let mut light: Vec<[f32; 3]> = tex
            .iter()
            .map(|p| match spec.mask {
                GlowMask::Alpha => color.map(|c| p[3] * c),
                GlowMask::AlphaPow4Blue => color.map(|c| p[3].powi(4) * p[2] * c),
                GlowMask::Blue => color.map(|c| p[2] * c),
                GlowMask::InvRedScrolled => color.map(|c| (1.0 - p[0]) * c),
                GlowMask::Red | GlowMask::RedScrolled => color.map(|c| p[0] * c),
                GlowMask::InvAlpha | GlowMask::InvAlphaMean => color.map(|c| (1.0 - p[3]) * c),
                GlowMask::One => color,
                _ => std::array::from_fn(|k| p[k] * color[k]),
            })
            .collect();
        for (texture, gain, emission) in [
            (spec.emission, 1.0f32, true),
            (spec.extra, GLOW_FALLOFF as f32, false),
        ] {
            let Some(texture) = texture else { continue };
            let Some(Some((op, oi))) = textures.get(texture).cloned() else {
                continue;
            };
            let Some((ow, oh, mut other)) = self.linear_texels(&op, oi, true, None)? else {
                continue;
            };
            if matches!(spec.mask, GlowMask::InvRedScrolled | GlowMask::RedScrolled | GlowMask::InvAlphaMean) && emission {
                let n = other.len().max(1) as f32;
                let mean: [f32; 3] =
                    std::array::from_fn(|k| other.iter().map(|p| p[k]).sum::<f32>() / n);
                for l in light.iter_mut() {
                    for k in 0..3 {
                        l[k] *= mean[k];
                    }
                }
                continue;
            }
            if (ow, oh) != (w, h) {
                // Pillow mode F bilinear resize per channel.
                let planes: Vec<Vec<f32>> = (0..3)
                    .map(|c| {
                        let plane: Vec<f32> = other.iter().map(|p| p[c]).collect();
                        crate::image::resize_f32(
                            &plane,
                            ow,
                            oh,
                            w,
                            h,
                            crate::image::Filter::Bilinear,
                        )
                    })
                    .collect();
                other = (0..w * h)
                    .map(|i| [planes[0][i], planes[1][i], planes[2][i], 0.0])
                    .collect();
            }
            for (l, o) in light.iter_mut().zip(other.iter_mut()) {
                for k in 0..3 {
                    l[k] = if emission {
                        l[k] * o[k]
                    } else {
                        l[k] + o[k] * gain
                    };
                }
            }
        }
        let peak = light
            .iter()
            .flat_map(|p| *p)
            .fold(f32::NEG_INFINITY, f32::max) as f64;
        if peak <= 1.0 / 255.0 {
            return Ok(None);
        }
        let peak32 = peak as f32;
        let display: Vec<[f32; 4]> = light
            .iter()
            .map(|p| {
                let d = p.map(|v| (v / peak32).clamp(0.0, 1.0).powf((1.0 / 2.2) as f32));
                [d[0], d[1], d[2], 1.0]
            })
            .collect();
        let glowing: Vec<i64> = display
            .iter()
            .map(|d| i64::from(d[0].max(d[1]).max(d[2]) > 4.0 / 255.0))
            .collect();
        let rgb_only: Vec<[f32; 4]> = display.clone();
        let diffuse = self.add_float_texture_rgb(&format!("glow {name}"), w, h, rgb_only);
        if let Some(names) = spec.energy {
            let mut next = diffuse;
            for (k, texture) in [names.0, names.1].into_iter().enumerate() {
                let Some(Some((tp, ti))) = textures.get(texture).cloned() else {
                    return Ok(None);
                };
                let id =
                    self.ex
                        .diffuse_texture_keyed(&tp, ti, &format!("glow {name} energy {k}"))?;
                if id != next + 1 {
                    return Err(format!("{name}: energy textures not after its glow mask"));
                }
                next = id;
            }
        }
        let (tw, th) = (2 * w, 2 * h);
        let mut area = vec![0i64; (tw + 1) * (th + 1)];
        for y in 0..th {
            let mut row = 0;
            for x in 0..tw {
                row += glowing[(y % h) * w + x % w];
                area[(y + 1) * (tw + 1) + x + 1] = area[y * (tw + 1) + x + 1] + row;
            }
        }
        let tint = py_round(peak.powf(1.0 / 2.2), 3);
        Ok(Some((diffuse, [tint, tint * spec.tint_y, tint], area, tw, th)))
    }

    fn add_float_texture_rgb(
        &mut self,
        key: &str,
        w: usize,
        h: usize,
        image: Vec<[f32; 4]>,
    ) -> i32 {
        self.add_float_texture(key, w, h, image, false)
    }

    /// (texture, tint, triangle mask, per-vertex glow UVs) of a MATERIAL_GLOW section, or None.
    #[allow(clippy::type_complexity, clippy::too_many_arguments)]
    fn material_glow(
        &mut self,
        spec: &GlowSpec,
        pkg: &Rc<Package>,
        reference: i32,
        tris: &[[i64; 3]],
        uv0: &[[f32; 2]],
        colors: Option<&Vec<[u8; 4]>>,
    ) -> Result<Option<(i32, [f64; 3], Vec<bool>, Option<Vec<[f32; 2]>>)>, String> {
        let vertex_channel = match spec.mask {
            GlowMask::Vertex(channel) => Some(Some(channel)),
            GlowMask::VertexRgb => Some(None),
            _ => None,
        };
        if let Some(channel) = vertex_channel {
            let Some(colors) = colors else {
                return Ok(None);
            };
            if self.glow_ramp.is_none() {
                let ramp: Vec<[f32; 4]> = (0..4)
                    .flat_map(|_| {
                        (0..64).map(|x| {
                            let v = (x as f32 / 63.0).powf((1.0 / 2.2) as f32);
                            [v, v, v, 1.0]
                        })
                    })
                    .collect();
                self.glow_ramp = Some(self.add_float_texture("glow_ramp", 64, 4, ramp, false));
            }
            let m: Vec<f32> = colors
                .iter()
                .map(|c| match channel {
                    Some(k) => c[k],
                    None => c[0].max(c[1]).max(c[2]),
                } as f32 / 255.0)
                .collect();
            let select: Vec<bool> = tris
                .iter()
                .map(|t| m[t[0] as usize].max(m[t[1] as usize]).max(m[t[2] as usize]) > 0.0)
                .collect();
            if !select.iter().any(|&s| s) {
                return Ok(None);
            }
            let mut color = spec.color;
            if channel.is_none() {
                let mut hue = [0.0f64; 3];
                let mut n = 0.0;
                for t in tris.iter().flatten() {
                    let c = colors[*t as usize];
                    let peak = c[0].max(c[1]).max(c[2]) as f64;
                    if peak > 0.0 {
                        // FColor is B, G, R, A.
                        for k in 0..3 {
                            hue[k] += c[2 - k] as f64 / peak;
                        }
                        n += 1.0;
                    }
                }
                color = std::array::from_fn(|k| color[k] * hue[k] / n);
            }
            let tint = color.map(|c| py_round(c.powf(1.0 / 2.2), 3));
            let uv = m.iter().map(|&v| [(0.5 + v * 63.0) / 64.0, 0.5]).collect();
            return Ok(Some((self.glow_ramp.unwrap(), tint, select, Some(uv))));
        }
        let mut name = self.base_material_name(pkg, reference)?.unwrap_or_default();
        if spec.texture == DIFFUSE_PARAM || spec.color_param.is_some() {
            name = format!("{name} {}", pkg.full_path(reference));
        }
        if !self.glow_cache.contains_key(&name) {
            let cached = self.glow_texture(&name, spec, pkg, reference)?;
            self.glow_cache.insert(name.clone(), cached);
        }
        let Some((diffuse, tint, area, tw, th)) = self.glow_cache.get(&name).cloned().flatten()
        else {
            return Ok(None);
        };
        let (w, h) = (tw / 2, th / 2);
        let select = if spec.texture == "T_MiB_A_Belt00" {
            vec![true; tris.len()] // Every tread can scroll into the lit part of the mask.
        } else {
            select_triangles(&area, w, h, tris, uv0)
        };
        if !select.iter().any(|&s| s) {
            return Ok(None);
        }
        Ok(Some((diffuse, tint, select, None)))
    }

    /// Triangles of an emissive overlay whose UV footprint reaches a lit texel of its texture (times the tint).
    fn emissive_select(
        &mut self,
        texture: i32,
        tint: [f64; 3],
        tris: &[[i64; 3]],
        uv0: &[[f32; 2]],
    ) -> Vec<bool> {
        let key = (texture, tint.map(f64::to_bits));
        if !self.emissive_areas.contains_key(&key) {
            let t = &self.ex.textures[texture as usize];
            let (w, h) = (t.width as usize, t.height as usize);
            let rgba: Vec<u8> = match t.format {
                FMT_DXT1 => decode_dxt(&t.data, w, h, "PF_DXT1"),
                FMT_DXT5 => decode_dxt(&t.data, w, h, "PF_DXT5"),
                _ => t.data[..w * h * 4].to_vec(),
            };
            let glowing: Vec<i64> = rgba
                .chunks_exact(4)
                .map(|p| i64::from((0..3).any(|k| p[k] as f64 * tint[k] > 4.0)))
                .collect();
            let (tw, th) = (2 * w, 2 * h);
            let mut area = vec![0i64; (tw + 1) * (th + 1)];
            for y in 0..th {
                let mut row = 0;
                for x in 0..tw {
                    row += glowing[(y % h) * w + x % w];
                    area[(y + 1) * (tw + 1) + x + 1] = area[y * (tw + 1) + x + 1] + row;
                }
            }
            self.emissive_areas.insert(key, (area, w, h));
        }
        let (area, w, h) = &self.emissive_areas[&key];
        select_triangles(area, *w, *h, tris, uv0)
    }

    // --- lightmaps --------------------------------------------------------

    fn shrink(&self, mut light: Img3) -> Img3 {
        while light.w.max(light.h) > self.options.lightmap_max {
            light = light.half();
        }
        light
    }

    /// LightMap_1D (the Ray stage's single-UV meshes): the mean of the per-vertex samples, decoded as
    /// lightmap_texture does, as a flat lightmap (the record samples its centre).
    fn vertex_lightmap(&mut self, pkg: &Package, index: i32, lm: &LightMap) -> Result<(i32, [f64; 3]), String> {
        if lm.vertex_samples.is_empty() {
            return Ok((-1, [1.0; 3]));
        }
        let (avg, max) = (lm.coefficients[0].1, lm.coefficients[1].1);
        let mean = ((0.0 + max[0] as f64) + max[1] as f64 + max[2] as f64) / 3.0;
        let tint = avg.map(|a| py_round(a as f64 * mean, 2));
        let key = format!("vertex lightmap {} {index}", pkg.name());
        if let Some(id) = self.ex.id(&key) {
            return Ok((id, tint));
        }
        let mut sum = [0.0f32; 3];
        for [a, m] in &lm.vertex_samples {
            // FColor B, G, R, A.
            let rgb = |c: &[u8; 4]| [c[2], c[1], c[0]].map(|v| srgb_decode32(v as f32 / 255.0));
            let (a, m) = (rgb(a), rgb(m));
            let mean = ((0.0 + m[0]) + m[1] + m[2]) / 3.0;
            for k in 0..3 {
                sum[k] += (a[k] * mean).clamp(0.0, 1.0);
            }
        }
        let n = lm.vertex_samples.len() as f32;
        let light = Img3 {
            w: 4,
            h: 4,
            data: vec![sum.map(|v| v / n); 16],
        };
        let id = self.ex.textures.len() as i32;
        self.lightmap_base.insert(id, light.clone());
        let chain = encode_chain_dxt1(&light, &self.ex);
        self.lightmap_pixels.insert(id, light);
        Ok((self.ex.add_texture(&key, FMT_DXT1, 4, 4, chain, mip_count(4, 4)), tint))
    }

    fn lightmap_texture(
        &mut self,
        pkg: &Package,
        lm: &LightMap,
    ) -> Result<(i32, [f64; 3]), String> {
        let mut avg = None;
        let mut max = None;
        for (tex, scale) in &lm.coefficients {
            if *tex != 0 {
                let entry = (*tex, scale.map(|s| s as f64));
                if pkg.object_name(*tex).starts_with("NormalizedAverageColor") {
                    avg = Some(entry);
                } else {
                    max = Some(entry);
                }
            }
        }
        let (Some(avg), Some(max)) = (avg, max) else {
            return Ok((-1, [1.0; 3]));
        };
        let mean = ((0.0 + max.1[0]) + max.1[1] + max.1[2]) / 3.0;
        let tint = avg.1.map(|a| py_round(a * mean, 2));
        let key = format!("lightmap {} {} {}", pkg.name(), avg.0, max.0);
        if let Some(id) = self.ex.id(&key) {
            return Ok((id, tint));
        }
        let decode = |tex: i32| -> Result<Img3, String> {
            let t = Texture::read(pkg, tex, self.ex.res.cooked())?;
            let mip = t.mip(pkg, self.ex.texture_limit(4096))?.ok_or("lightmap without data")?;
            let (w, h) = (mip.width as usize, mip.height as usize);
            let rgba = decode_dxt(&mip.data, w, h, &t.format);
            Ok(Img3 {
                w,
                h,
                data: rgba
                    .chunks_exact(4)
                    .map(|p| [0, 1, 2].map(|k| srgb_decode32(p[k] as f32 / 255.0)))
                    .collect(),
            })
        };
        let a = decode(avg.0)?;
        let m = decode(max.0)?;
        let light = Img3 {
            w: a.w,
            h: a.h,
            data: a
                .data
                .iter()
                .zip(&m.data)
                .map(|(p, q)| {
                    let mean = ((0.0 + q[0]) + q[1] + q[2]) / 3.0;
                    p.map(|v| (v * mean).clamp(0.0, 1.0))
                })
                .collect(),
        };
        let id = self.ex.textures.len() as i32;
        self.lightmap_base.insert(id, light.clone());
        let small = self.shrink(light);
        let (w, h) = (small.w, small.h);
        let chain = encode_chain_dxt1(&small, &self.ex);
        let mips = mip_count(w, h);
        self.lightmap_pixels.insert(id, small);
        Ok((
            self.ex
                .add_texture(&key, FMT_DXT1, w as u32, h as u32, chain, mips),
            tint,
        ))
    }

    fn shadow_atlas(&mut self, pkg: &Package, reference: i32) -> Result<Option<RecSun>, String> {
        let (props, _) = pkg.read_object(reference)?;
        let tex = object_value(&props, "Texture");
        if tex == 0 || matches!(props.get("bIsShadowFactorTexture"), Some(Value::Bool(true))) {
            return Ok(None);
        }
        let key = (pkg.name().to_owned(), tex);
        let field = match self.shadow_cache.get(&key) {
            Some(&f) => f,
            None => {
                let t = Texture::read(pkg, tex, self.ex.res.cooked())?;
                let mip = t.mip(pkg, self.ex.texture_limit(4096))?.ok_or("shadow map without data")?;
                let (w, h) = (mip.width as usize, mip.height as usize);
                let data = mip.data[..w * h]
                    .iter()
                    .map(|&v| v as f32 / 255.0)
                    .collect();
                self.fields.push(Field { w, h, data });
                self.shadow_cache.insert(key, self.fields.len() - 1);
                self.fields.len() - 1
            }
        };
        let s = fixed_value(&props, "CoordinateScale").ok_or("shadow map without scale")?;
        let b = fixed_value(&props, "CoordinateBias").ok_or("shadow map without bias")?;
        Ok(Some(RecSun::Shadow {
            field,
            scale: [s[0], s[1]],
            bias: [b[0], b[1]],
        }))
    }

    // --- collision ----------------------------------------------------------

    fn is_wire_material(&self, pkg: &Rc<Package>, reference: i32) -> Result<bool, String> {
        let Some((pkg, index)) = self.ex.resolve(pkg, reference)? else {
            return Ok(false);
        };
        let chain = self.ex.material_chain(&pkg, index)?;
        for link in &chain.chain {
            let phys = object_value(&link.props, "PhysMaterial");
            if phys == 0 {
                continue;
            }
            let Some((pkg, index)) = self.ex.resolve(&link.package, phys)? else {
                return Ok(false);
            };
            let property = object_value(&pkg.read_object(index)?.0, "PhysicalMaterialProperty");
            let Some((pkg, index)) = self.ex.resolve(&pkg, property)? else {
                return Ok(false);
            };
            return Ok(
                name_value(&pkg.read_object(index)?.0, "MaterialType").as_deref()
                    == Some("Wire_Mesh"),
            );
        }
        Ok(false)
    }

    /// mirrored: the mesh transform flips handedness (the triangles' winding no longer gives the front face).
    fn slice_collision(&mut self, pos: &[[f32; 3]], indices: &[u16], mover: Option<usize>, mirrored: bool) {
        let plane = self.plane_x as f32;
        let mut found = Vec::new();
        for t in indices.chunks_exact(3) {
            let tri = [pos[t[0] as usize], pos[t[1] as usize], pos[t[2] as usize]];
            let d = tri.map(|p| p[0] - plane);
            if !(d[0].min(d[1]).min(d[2]) < 0.0 && d[0].max(d[1]).max(d[2]) > 0.0) {
                continue;
            }
            let mut seg = Vec::new();
            for (a, b) in [(0, 1), (1, 2), (2, 0)] {
                let (da, db) = (d[a], d[b]);
                if (da < 0.0) != (db < 0.0) {
                    let t = da / (da - db);
                    let p = [1, 2].map(|k| tri[a][k] + (tri[b][k] - tri[a][k]) * t);
                    if !p[0].is_nan() {
                        seg.push(p);
                    }
                }
            }
            if seg.len() == 2 && (seg[1][0] - seg[0][0]).hypot(seg[1][1] - seg[0][1]) > 0.5 {
                if self.one_sided {
                    // the front face's normal is -(b - a) x (c - a), reversed by a mirror
                    let e1 = [1, 2].map(|k| tri[1][k] - tri[0][k]);
                    let e2 = [1, 2].map(|k| tri[2][k] - tri[0][k]);
                    let ex = [tri[1][0] - tri[0][0], tri[2][0] - tri[0][0]];
                    let mut front = [ex[0] * e2[1] - ex[1] * e1[1], ex[1] * e1[0] - ex[0] * e2[0]];
                    if mirrored {
                        front = [-front[0], -front[1]];
                    }
                    let (dy, dz) = (seg[1][0] - seg[0][0], seg[1][1] - seg[0][1]);
                    if dz * front[0] - dy * front[1] < 0.0 {
                        seg.swap(0, 1);
                    }
                }
                found.push([
                    seg[0][0] as f64,
                    seg[0][1] as f64,
                    seg[1][0] as f64,
                    seg[1][1] as f64,
                ]);
            }
        }
        match mover {
            Some(m) => self.movers[m].1.segments.extend(found),
            None => self.segments.extend(found),
        }
    }

    // --- components ------------------------------------------------------------

    fn add_component(
        &mut self,
        pkg: &Rc<Package>,
        index: i32,
        chimney_part: Option<(&str, &str)>,
        render_only: bool,
    ) -> Result<Option<Record>, String> {
        let e = pkg.export(index).clone();
        let outer = e.outer;
        if outer <= 0 {
            return Ok(None);
        }
        let actor_outer = pkg.export(outer).outer;
        if pkg.full_path(actor_outer) != PERSISTENT_LEVEL {
            return Ok(None);
        }
        let stem = pkg.name().to_lowercase();
        if self.highway_hidden.contains(&(stem.clone(), outer)) {
            return Ok(None);
        }
        let (mut aprops, _) = pkg.read_object(outer)?;
        let (mut props, r) = pkg.read_object(index)?;
        let full = pkg.full_path(outer);
        let mut short = full.rsplit('.').next().unwrap_or("").to_owned();
        // Movers named per sublevel (the Colosseum's Gm46 share actor names across its sublevels).
        let qualified = format!("{stem}:{short}");
        if self.mover_names.iter().any(|(k, _)| *k == qualified) {
            short = qualified;
        }
        let class = pkg.class_of(pkg.export(outer)).to_owned();
        let template = if e.archetype != 0 {
            pkg.full_path(e.archetype).rsplit('.').next().unwrap_or("").to_owned()
        } else {
            String::new()
        };
        let (mut mesh_owner, mut material_owner) = (pkg.clone(), pkg.clone());
        let zk50_bg_root = stem == "map16_raystage_lv07"
            && class == "MN9Zk50Pawn"
            && object_value(&aprops, "RootMeshComponent") == index;
        if zk50_bg_root {
            // The six BG collars inherit Zk50_Base1 and Base_INST from the cooked component templates.
            // ST_Begin unhides the roots after FinishedInit enters ST_BackGround.
            let (root_template, _) = pkg.read_object(e.archetype)?;
            for (key, value) in root_template.0 {
                if props.get(&key).is_none() {
                    props.0.push((key, value));
                }
            }
        }
        if !self.highway_motion.is_empty() {
            short = format!("{stem}:{outer}");
            if let Some(inherited) = self.highway_motion_props(&short) {
                aprops = inherited.clone();
                (mesh_owner, material_owner) =
                    self.highway_component_props(pkg, e.archetype, &mut props)?;
            }
        }
        // MN9Gm14Pawn.SetRandMesh: one of three oil meshes (picked by name here).
        if let Some((_, path)) = self.pawn_meshes.iter().find(|(k, _)| *k == short) {
            let defaults = self.ex.res.package("MN9Game")?;
            let mesh = defaults.lookup(path).ok_or_else(|| format!("{path} not found"))?;
            props.0.retain(|(k, _)| k != "StaticMesh" && k != "CollideActors");
            props.0.push(("StaticMesh".to_owned(), Value::Object(mesh)));
            // Default__MN9Gm14Pawn.MyStaticMeshComponent collides with nothing: the pawn's flat CollisionCylinder
            // carries Beck (level_extra.rs).
            props.0.push(("CollideActors".to_owned(), Value::Bool(false)));
            mesh_owner = defaults.clone();
            material_owner = defaults;
        }
        // Pawn-owned meshes (the Oil Platform's footholds) inherit StaticMesh/Materials from their templates.
        if self.highway_motion.is_empty()
            && props.get("StaticMesh").is_none()
            && self.mover_names.iter().any(|(k, _)| *k == short)
        {
            (mesh_owner, material_owner) = self.highway_component_props(pkg, e.archetype, &mut props)?;
            // Cooked component templates do not link back to the class default (Default__MN9Gm01Pawn's mesh).
            if props.get("StaticMesh").is_none() {
                let defaults = self.ex.res.package("MN9Game")?;
                let named = defaults.lookup(&format!("Default__{class}.{template}"));
                if let Some(d) = named.or_else(|| defaults.lookup(&format!("Default__{class}.StaticMeshComponent0"))) {
                    let dprops = defaults.read_object(d)?.0;
                    if let Some(v) = dprops.get("StaticMesh") {
                        props.0.push(("StaticMesh".to_owned(), v.clone()));
                        mesh_owner = defaults.clone();
                    }
                    // MN9Gm46Pawn's CollisionMeshComponent: its Translation / Scale3D / HiddenGame live there.
                    if named.is_some() && class == "MN9Gm46Pawn" {
                        for (key, value) in dprops.0.iter() {
                            if key != "StaticMesh" && props.get(key).is_none() {
                                props.0.push((key.clone(), value.clone()));
                            }
                        }
                    }
                }
            }
        }
        if class == "MN9Gm16Pawn" {
            // StateTimberSign swaps the upper mesh, translates it by 400, and spawns a stationary base.
            props.0.retain(|(k, _)| k != "CollideActors");
            props.0.push(("CollideActors".to_owned(), Value::Bool(false)));
            if let Some((suffix, mesh)) = chimney_part {
                let path = format!("Gm16_Model.Mesh.{mesh}");
                let reference = pkg.lookup(&path).ok_or_else(|| format!("{path} not found"))?;
                props.0.retain(|(k, _)| k != "StaticMesh" && k != "Translation");
                props.0.push(("StaticMesh".to_owned(), Value::Object(reference)));
                if suffix == "Timber" {
                    props.0.push(("Translation".to_owned(), Value::Fixed("Vector".to_owned(), vec![0.0, 0.0, 400.0])));
                }
                mesh_owner = pkg.clone();
                short = format!("{short}_{suffix}");
            }
        }
        let flag = |p: &Props, k: &str, default: bool| match p.get(k) {
            Some(Value::Bool(b)) => *b,
            Some(_) => true,
            None => default,
        };
        let blocks = !render_only
            && !zk50_bg_root
            && flag(&props, "CollideActors", true)
            && flag(&props, "BlockActors", true);
        let mesh_ref = object_value(&props, "StaticMesh");
        // The Capitol's *_Sub levels hold WH_BakeTestModel00 front walls (between camera and hall) that only shade
        // the lightmaps; the camera sees their back faces, which UE3 culls.
        let hidden = flag(&props, "HiddenGame", false)
            || flag(&aprops, "bHidden", false)
            || (mesh_ref != 0 && mesh_owner.full_path(mesh_ref).ends_with(".WH_BakeTestModel00"));
        // MN9Gm46Pawn's block (MyStaticMeshComponent, shown by ChangeBlockMesh): drawn by its mover, which
        // src/colosseum.h hides while the virus cluster stands.
        let hidden = hidden && !(class == "MN9Gm46Pawn" && template == "MyStaticMeshComponent");
        if mesh_ref == 0 || (hidden && !blocks) {
            return Ok(None);
        }
        let Some((mpkg, mesh)) = self.static_mesh(&mesh_owner, mesh_ref)? else {
            return Ok(None);
        };
        // Whole sublevels the runtime swaps (the Ray warehouse before / after its floor breaks) share one mover.
        let mover_key = if self.mover_names.iter().any(|(k, _)| *k == stem) {
            stem.clone()
        } else {
            short.clone()
        };
        let mover = if self.mover_names.iter().any(|(k, _)| *k == mover_key) {
            Some(self.mover(&mover_key, &aprops))
        } else {
            None
        };
        let v3 = |p: &Props, k: &str, d: f64| fixed_value(p, k).unwrap_or(vec![d; 3]);
        let mut component_rotation = v3(&props, "Rotation", 0.0);
        let actor_rotation = if zk50_bg_root {
            // InitSpot randomizes local yaw before SetRotation(BackGroundZkRotator). Use the actor's
            // instance number for a stable yaw, stepping by the golden ratio's conjugate of one turn.
            let instance = pkg
                .object_name(outer)
                .rsplit_once('_')
                .and_then(|(_, n)| n.parse::<u16>().ok())
                .unwrap_or_default();
            component_rotation[1] = f64::from(instance.wrapping_mul(40503));
            fixed_value(&aprops, "BackGroundZkRotator")
                .ok_or_else(|| format!("{full}: missing BackGroundZkRotator"))?
        } else {
            v3(&aprops, "Rotation", 0.0)
        };
        let scale = props.number("Scale").unwrap_or(1.0);
        let comp = transform(
            &v3(&props, "Translation", 0.0),
            &component_rotation,
            &v3(&props, "Scale3D", 1.0)
                .iter()
                .map(|s| s * scale)
                .collect::<Vec<_>>(),
        );
        let draw_scale = aprops.number("DrawScale").unwrap_or(1.0);
        let act = transform(
            &v3(&aprops, "Location", 0.0),
            &actor_rotation,
            &v3(&aprops, "DrawScale3D", 1.0)
                .iter()
                .map(|s| s * draw_scale)
                .collect::<Vec<_>>(),
        );
        let world = matmul4(&comp, &act);
        let rows = mesh.positions.len();
        let mut pos: Vec<[f32; 3]> = mesh
            .positions
            .iter()
            .map(|p| {
                let o = rows_matmul4([p[0] as f64, p[1] as f64, p[2] as f64, 1.0], &world, rows);
                [o[0] as f32, o[1] as f32, o[2] as f32]
            })
            .collect();
        if self.ex.highway_materials {
            let ys: Vec<f32> = pos.iter().map(|p| p[1]).collect();
            let center_y = (pairwise(&ys) / ys.len() as f32) as f64;
            self.ex.highway_region = highway::area_region(&stem)
                .unwrap_or(if center_y < 33048.0 {
                    "storm"
                } else if center_y < 51128.0 {
                    "tunnel"
                } else {
                    "sunset"
                })
                .to_owned();
        }
        // WWB water/wires, Ray's decorative light beams and the Colosseum sky dome have no source collision.
        // Other stages keep their existing collision until their proxies have been checked.
        let mesh_path = mesh_owner.full_path(mesh_ref);
        let colo_sky = stem == "map15_colo_persistent00" && mesh_path == "MN_Sky00.Mesh.MN_Sky00";
        let colo_intro_dome = colo_sky && full == "TheWorld.PersistentLevel.InterpActor_0";
        let collides = mesh.body_setup != 0
            || !mesh.collision_indices.is_empty()
            || !(colo_sky || stem.starts_with("map05_") || stem.starts_with("map07_") || stem.starts_with("map14_")
                || stem.starts_with("map16_"));
        if blocks && collides {
            let first_segment = self.segments.len();
            let w = &world;
            let det = w[0][0] * (w[1][1] * w[2][2] - w[1][2] * w[2][1])
                - w[0][1] * (w[1][0] * w[2][2] - w[1][2] * w[2][0])
                + w[0][2] * (w[1][0] * w[2][1] - w[1][1] * w[2][0]);
            // UE3 sweeps pawns against a mesh's simple collision (BodySetup convex hulls) when it has one
            // (UseSimpleBoxCollision), else its per-poly kDOP. The Oil Platform:
            // OIL_A_Barrier00_01's 127 hulls are the stage's collision proxy, and the original walks through the
            // static scenery meshes themselves (pillar caps, girders, the tank).
            let oil = stem.starts_with("map11_");
            let pipe_trim = stem.starts_with("map05_")
                && matches!(
                    mesh_path.rsplit('.').next(),
                    Some("WWB_A_PipeCorner01" | "WWB_A_PipeHookup00")
                );
            // Military Base's perforated boards and frames have continuous authored collision surfaces.
            let mib_platform = stem.starts_with("map04_")
                && matches!(mesh_path.rsplit('.').next(), Some("MiB_A_IronBoard00" | "MiB_A_IronFrame00"));
            let source_collision = stem.starts_with("map05_") || stem.starts_with("map07_") || stem.starts_with("map10_")
                || stem.starts_with("map14_") || mib_platform;
            // The updraft pins Beck against the decorative ribs on these two platforms if we slice LOD0.
            let radio_updraft_platform = stem == "map09_rat09"
                && mesh_path == "Gm15_Model.Mesh.Gm15_Model00"
                && matches!(short.as_str(), "MN9StaticMeshActor_80" | "MN9StaticMeshActor_81");
            let hulls = if (oil || source_collision || radio_updraft_platform) && mesh.body_setup != 0 {
                self.simple_collision(&mesh_owner, mesh_ref, &mpkg, &mesh, &world)?
            } else {
                None
            };
            match &hulls {
                Some((hpos, hidx)) => self.slice_collision(hpos, hidx, mover, false),
                None if oil && mover.is_none() => {}
                None if source_collision && !mesh.collision_indices.is_empty() => {
                    if mesh.collision_indices.iter().any(|&i| i as usize >= pos.len()) {
                        return Err(format!("{mesh_path}: kDOP vertex outside LOD0"));
                    }
                    self.slice_collision(&pos, &mesh.collision_indices, mover, det < 0.0);
                }
                None => self.slice_collision(&pos, &mesh.indices, mover, det < 0.0),
            }
            let range = |k: usize| {
                pos.iter().fold((f64::MAX, f64::MIN), |(lo, hi), p| {
                    (lo.min(p[k] as f64), hi.max(p[k] as f64))
                })
            };
            let (x, y, z) = (range(0), range(1), range(2));
            let on_plane = x.0 <= self.plane_x && x.1 >= self.plane_x && y.0 < y.1 && z.0 < z.1;
            // Make the Prison's U-shaped crossbeam solid in 2D rather than letting the player enter its
            // recessed centre. The proxy follows the transformed mesh bounds, not a particular placement.
            if mover.is_none() && on_plane && stem.starts_with("map08_")
                && mesh_path.ends_with(".Call_A_Pipe00_01")
            {
                self.segments.truncate(first_segment);
                self.segments.extend([
                    [y.0, z.0, y.1, z.0], [y.1, z.0, y.1, z.1],
                    [y.1, z.1, y.0, z.1], [y.0, z.1, y.0, z.0],
                ]);
            }
            if mover.is_none() && on_plane && flag(&aprops, "bIgnoreCollisionJumpThrough", false) {
                self.jump_through.push([y.0, z.0, y.1, z.1]);
            }
            // Water Works only so far: new volumes would invalidate other stages' saves (save_level_check).
            // The mesh's walkable collision slices (slope <= 1) become the slip boxes.
            if mover.is_none() && stem.starts_with("map05_") && flag(&aprops, "bSlipFloor", false) {
                let melts = self.slip_melt.contains(&(stem.clone(), outer));
                for s in self.segments[first_segment..].to_vec() {
                    if (s[3] - s[1]).abs() <= (s[2] - s[0]).abs() {
                        self.slip_floors.push((
                            [
                                s[0].min(s[2]),
                                s[1].min(s[3]) - 2.0,
                                s[0].max(s[2]),
                                s[1].max(s[3]) + 2.0,
                            ],
                            melts,
                        ));
                    }
                }
            }
            if pipe_trim && hulls.is_none() && mover.is_none() {
                self.segments.truncate(first_segment);
            }
            // Lv10's single-section grates have the same floor in kDOP and LOD0. Annotate the existing
            // slices, not the render bounds or new collision; the instance inherits its physical material.
            if stem == "map16_raystage_lv10"
                && mover.is_none()
                && mesh.body_setup == 0
                && !mesh.collision_indices.is_empty()
                && object_value(&props, "PhysMaterialOverride") == 0
                && matches!(
                    mesh_path.as_str(),
                    "RAY_WireSheet00.Mesh.RAY_WireSheet00"
                        | "RAY_WireSheet00.Mesh.RAY_WireSheet00_01"
                )
                && mesh.sections.len() == 1
            {
                let overrides = int_array(props.raw("Materials").unwrap_or(&[]));
                let (owner, material) = match overrides.first().copied().filter(|&m| m != 0) {
                    Some(m) => (&material_owner, m),
                    None => (&mpkg, mesh.sections[0].material),
                };
                if self.is_wire_material(owner, material)? {
                    for (i, s) in self.segments[first_segment..].iter().enumerate() {
                        if s[1] == s[3] && (s[2] - s[0]).abs() >= 1e-3 {
                            self.wire_floor_segments.push((first_segment + i) as u32);
                        }
                    }
                }
            }
        }
        if hidden && !short.starts_with("map08_callstage06b:MN9ScrollMoveMesh") {
            return Ok(None);
        }
        let mut reader = Reader::new(&pkg.data, r);
        let lm = component_lightmap(&mut reader, e.offset + e.size)?;
        let (mut lightmap, mut tint) = match &lm {
            Some(lm) if lm.kind == 2 => self.lightmap_texture(pkg, lm)?,
            // Vertex lightmaps: the Ray stage only so far (other stages keep their verified look).
            Some(lm) if lm.kind == 1 && stem.starts_with("map16_") => {
                self.vertex_lightmap(pkg, index, lm)?
            }
            _ => (-1, [1.0; 3]),
        };
        let mut uv0: Vec<[f32; 2]> = mesh.uvs.iter().map(|u| u[0]).collect();
        let sets = mesh.uvs.first().map_or(0, |u| u.len());
        let mut uv1: Vec<[f64; 2]> = match &lm {
            Some(lm) if lm.kind == 2 && sets > mesh.lightmap_uv as usize => mesh
                .uvs
                .iter()
                .map(|u| {
                    let c = u[mesh.lightmap_uv as usize];
                    [
                        c[0] as f64 * lm.scale[0] as f64 + lm.bias[0] as f64,
                        c[1] as f64 * lm.scale[1] as f64 + lm.bias[1] as f64,
                    ]
                })
                .collect(),
            _ => vec![[0.5, 0.5]; rows],
        };
        let overrides = int_array(props.raw("Materials").unwrap_or(&[]));
        let r3: [[f64; 3]; 3] = std::array::from_fn(|i| std::array::from_fn(|j| world[i][j]));
        let det = r3[0][0] * (r3[1][1] * r3[2][2] - r3[1][2] * r3[2][1])
            - r3[0][1] * (r3[1][0] * r3[2][2] - r3[1][2] * r3[2][0])
            + r3[0][2] * (r3[1][0] * r3[2][1] - r3[1][1] * r3[2][0]);
        let mirrored = det < 0.0;
        let mut sun = RecSun::None;
        let mut has_sun = false;
        let mut room_sun = None;
        if lightmap >= 0 && self.sun.is_none() && !self.room_suns.is_empty() {
            if let Some(&first) = lm.as_ref().unwrap().shadow_maps.first() {
                let (sprops, _) = pkg.read_object(first)?;
                room_sun = sprops
                    .raw("LightGuid")
                    .and_then(|g| self.room_suns.iter().position(|(guid, _)| guid[..] == *g));
                if room_sun.is_some() {
                    if let Some(s) = self.shadow_atlas(pkg, first)? {
                        sun = s;
                        has_sun = true;
                    }
                }
            }
        }
        if lightmap >= 0 && self.sun.is_some() {
            let irrelevant = props
                .raw("IrrelevantLights")
                .is_some_and(|raw| raw.len() >= 4 && super::exporter::int_at(raw, 0) != 0);
            if !irrelevant {
                let lm = lm.as_ref().unwrap();
                if let Some(&first) = lm.shadow_maps.first() {
                    if let Some(s) = self.shadow_atlas(pkg, first)? {
                        sun = s;
                        has_sun = true;
                    }
                } else {
                    sun = RecSun::Unshadowed;
                    has_sun = true;
                }
            }
        }
        let normals = if has_sun || self.dynamic_lit {
            let inv = inv3(r3);
            Some(
                mesh.normals
                    .iter()
                    .map(|n| {
                        let v = [0, 1, 2].map(|k| n[k] as f64 / 127.5 - 1.0);
                        std::array::from_fn(|j| {
                            let mut s = 0.0;
                            for k in 0..3 {
                                s = v[k].mul_add(inv[j][k], s);
                            }
                            s
                        })
                    })
                    .collect(),
            )
        } else {
            None
        };
        let mut sections = Vec::new();
        let mut specular = Vec::new();
        let mut emissive = Vec::new();
        let mut glow_uv = None;
        let mut ray_reflection_uv = None;
        let mut glow = Vec::new();
        let mut sun_dome: Option<Vec<[i64; 3]>> = None;
        let highway = self.ex.highway_materials;
        // ChangeMaterial: regular blocks use bIsLatter; Trinity's floor always uses MaterialInstance[1].
        let gm45_material = match class.as_str() {
            "MN9Gm45PawnBoss" => object_value(&aprops, "MaterialInstance[1]"),
            "MN9Gm45Pawn" if flag(&aprops, "bIsLatter", false) => object_value(&aprops, "MaterialInstance[1]"),
            "MN9Gm45Pawn" => object_value(&aprops, "MaterialInstance"),
            _ => 0,
        };
        for (s_i, sec) in mesh.sections.iter().enumerate() {
            let mref = overrides.get(s_i).copied().filter(|&m| m != 0);
            let (mat_pkg, mat_ref) = match mref {
                _ if s_i == 0 && gm45_material != 0 => (pkg.clone(), gm45_material),
                Some(m) => (material_owner.clone(), m),
                None => (mpkg.clone(), sec.material),
            };
            let first = sec.first as usize;
            let mut tris: Vec<[i64; 3]> = mesh.indices[first..first + sec.faces as usize * 3]
                .chunks_exact(3)
                .map(|t| [t[0] as i64, t[1] as i64, t[2] as i64])
                .collect();
            if mirrored {
                for t in &mut tris {
                    t.swap(1, 2);
                }
            }
            if class == "MN9Gm45PawnBoss" {
                let y = pos.iter().map(|p| f64::from(p[1])).sum::<f64>() / pos.len() as f64;
                let block = ((y - 52096.0) / 256.0).round().clamp(0.0, 6.0) as usize;
                uv0.iter_mut().for_each(|uv| uv[0] += COLO_BOSS_FLOOR_UV[block]);
                let (diffuse, light, atlas) =
                    self.boss_floor_material(&mat_pkg, mat_ref, index, &mesh, &tris, &uv0, &pos, &r3)?;
                lightmap = light;
                uv1 = atlas.iter().map(|uv| uv.map(f64::from)).collect();
                for (id, flags, tint) in self.emission(&mat_pkg, mat_ref)?.0 {
                    emissive.push((sections.len(), id, flags | FLAG_EMISSIVE_OVERLAY, tint, None, false));
                }
                // The block's own colour, which the runtime fades in while it moves (bs13_floor).
                emissive.push((sections.len(), diffuse, FLAG_ADDITIVE | FLAG_EMISSIVE_OVERLAY, [0.0; 3], None, false));
                sections.push(Section { tris, diffuse, flags: 0, tint: None, glow_uv: false });
                continue;
            }
            if stem == "map15_colo_persistent00"
                && class == "MN9Gm45Pawn"
                && flag(&aprops, "bIsLatter", false)
                && mover.is_some()
                && lightmap < 0
                && mesh.sections.len() == 1
                && gm45_material != 0
            {
                let (diffuse, atlas) = self.gm45_lit_texture(
                    &mat_pkg,
                    mat_ref,
                    (mesh_owner.name(), mesh_ref),
                    &mesh,
                    &tris,
                    &uv0,
                    &world,
                )?;
                let (overlays, _) = self.emission(&mat_pkg, mat_ref)?;
                for (id, flags, tint) in overlays {
                    emissive.push((
                        sections.len(),
                        id,
                        flags | FLAG_EMISSIVE_OVERLAY,
                        tint,
                        None,
                        true,
                    ));
                }
                glow_uv = Some(std::mem::replace(&mut uv0, atlas));
                sections.push(Section {
                    tris,
                    diffuse,
                    flags: 0,
                    tint: Some([1.0; 3]),
                    glow_uv: false,
                });
                continue;
            }
            if stem == "map15_colo_persistent00"
                && class == "MN9Gm47Pawn"
                && mover.is_some()
                && lightmap < 0
                && mesh.sections.len() == 1
                && self.base_material_name(&mat_pkg, mat_ref)?.as_deref() == Some("M_Gm47_Model")
            {
                let (diffuse, atlas) =
                    self.gm47_lit_texture(&mat_pkg, mat_ref, &mesh, &tris, &uv0, &world)?;
                let (overlays, _) = self.emission(&mat_pkg, mat_ref)?;
                for (id, flags, tint) in overlays {
                    let select = self.emissive_select(id, tint, &tris, &uv0);
                    if select.iter().any(|&s| s) {
                        emissive.push((
                            sections.len(),
                            id,
                            flags | FLAG_EMISSIVE_OVERLAY,
                            tint,
                            Some(select),
                            true,
                        ));
                    }
                }
                glow_uv = Some(std::mem::replace(&mut uv0, atlas));
                sections.push(Section {
                    tris,
                    diffuse,
                    flags: FLAG_GM47_HIGHLIGHT,
                    tint: Some([1.0; 3]),
                    glow_uv: false,
                });
                continue;
            }
            let (diffuse, flags) = self.material(&mat_pkg, mat_ref)?;
            let glass = flags & FLAG_ALPHA != 0
                && matches!(
                    self.base_material_name(&mat_pkg, mat_ref)?.as_deref(),
                    Some("M_WWB_TankAlpha00" | "M_EGP_Tube01" | "M_Fact_Glass00")
                );
            let (overlays, replace) = self.emission(&mat_pkg, mat_ref)?;
            let audit_handled = !overlays.is_empty() || replace.is_some();
            // UVs the compiled shader scales (expressions stripped in the cook).
            let base_name = self.base_material_name(&mat_pkg, mat_ref)?;
            if short.starts_with("map08_callstage06b:") {
                if let Some(s) = base_name.as_deref().and_then(shaft::diffuse_scale) {
                    self.shaft_scale.insert(diffuse, s);
                }
            }
            let uv_scale = match base_name.as_deref() {
                Some("M_RAY_Wall_BossRoom00") => Some(2.0),
                Some("M_Mine_A_Cliff00") => Some(10.0),
                _ => None,
            };
            // The broken floor's textures are baked in its damage mask's UVs (set 1).
            let mask_uv = base_name.as_deref() == Some("M_RAY_DemoPassage00_01") && sets > 1;
            if uv_scale.is_some() || mask_uv {
                let mut used: Vec<i64> = tris.iter().flatten().copied().collect();
                used.sort_unstable();
                used.dedup();
                for v in used {
                    let v = v as usize;
                    uv0[v] = match uv_scale {
                        Some(s) => uv0[v].map(|c| c * s),
                        None => mesh.uvs[v][1],
                    };
                }
            }
            if glass {
                // The boss room's tubes line its side walls: Fresnel towards the fight camera (CameraOffset -2100).
                let eye = (base_name.as_deref() == Some("M_EGP_Tube01")).then_some([-2100.0, 87800.0, 6250.0]);
                glass_uv(&mut uv0, &tris, &mesh, &world, &pos, eye);
            }
            if highway {
                if let Some(source) = self.highway_glow_triangles(&mat_pkg, mat_ref, &tris, &uv0, !overlays.is_empty())? {
                    glow.push(source);
                }
            }
            if flags & FLAG_ALPHA != 0
                && self.base_material_name(&mat_pkg, mat_ref)?.as_deref() == Some("M_MN_Water00")
            {
                for (group, group_tris) in water_groups(&tris, mesh.colors.as_deref()) {
                    let diffuse = self.water_texture(&mat_pkg, mat_ref, group)?;
                    // Port choice for Water Works: the water tints the scenery only, Beck and the enemies stay clear.
                    let under = if stem.starts_with("map05_") {
                        FLAG_UNDER_ACTORS
                    } else {
                        0
                    };
                    sections.push(Section {
                        tris: group_tris,
                        diffuse,
                        flags: FLAG_ALPHA | under | (flags & FLAG_TWO_SIDED),
                        tint: Some([1.0; 3]),
                        glow_uv: false,
                    });
                }
                continue;
            }
            if matches!(base_name.as_deref(), Some("M_Mine_A_Cliff00" | "M_Mine_A_Cliff00_01")) && mesh.colors.is_some() {
                for (blend, group_tris) in vertex_blend_groups(&tris, mesh.colors.as_deref()) {
                    let diffuse = match self.vertex_blend_texture(&mat_pkg, mat_ref, blend)? {
                        -1 => diffuse,
                        id => id,
                    };
                    sections.push(Section {
                        tris: group_tris,
                        diffuse,
                        flags,
                        tint: None,
                        glow_uv: false,
                    });
                }
                continue;
            }
            let mut replace = replace;
            // Keep the water treatment continuous across the adjoining sheets, including under the bridge.
            if base_name.as_deref() == Some("M_RAY_Water00") && !tris.is_empty() {
                if let Some(id) = self.ray_water_ripples(&mat_pkg, mat_ref)? {
                    for &v in tris.iter().flatten() {
                        let v = v as usize;
                        uv0[v] = [pos[v][1] / 1024.0, pos[v][0] / 512.0];
                    }
                    let mut flags = FLAG_ALPHA | FLAG_BELT | 1 << 25;
                    if self.enable_ray_reflection(&mat_pkg, mat_ref) {
                        flags |= FLAG_RAY_REFLECTION;
                        ray_reflection_uv.get_or_insert_with(|| {
                            // Match the authored foreground phase while keeping the normals continuous across rotated sheets.
                            pos.iter().map(|p| [(p[0] + 320.0) / 1024.0, (p[1] - 704.0) / 1024.0]).collect()
                        });
                    }
                    replace = Some((id, flags));
                }
            }
            match replace {
                Some((d, f)) => sections.push(Section {
                    tris: tris.clone(),
                    diffuse: d,
                    flags: f | (flags & FLAG_TWO_SIDED),
                    tint: Some([1.0; 3]),
                    glow_uv: false,
                }),
                None => {
                    sections.push(Section {
                        tris: tris.clone(),
                        diffuse,
                        flags,
                        tint: None,
                        glow_uv: false,
                    });
                    if highway
                        && lightmap < 0
                        && !self.ex.gradient_ids.contains(&diffuse)
                        && !self.ex.highway_sky_ids.contains(&diffuse)
                        && flags & (FLAG_ALPHA | FLAG_ADDITIVE | FLAG_SKY) == 0
                    {
                        if let Some((hp, hi)) = self.ex.resolve(&mat_pkg, mat_ref)? {
                            let mc = self.ex.material_chain(&hp, hi)?;
                            let unlit = name_value(&mc.base().props, "LightingModel").as_deref()
                                == Some("MLM_Unlit");
                            if !highway::highway_baked(mc.base_name()) && !unlit {
                                sections.last_mut().unwrap().tint =
                                    Some(super::exporter::highway::profile(
                                        &self.ex.highway_region,
                                        "scenery",
                                    ));
                            }
                        }
                    }
                }
            }
            let base_section = sections.last_mut().unwrap();
            if base_section.flags & (FLAG_ALPHA | FLAG_ADDITIVE) == 0 {
                if let Some(ice) = self.ice_texture(
                    &mat_pkg,
                    mat_ref,
                    base_section.diffuse,
                    &stem,
                    base_section
                        .tris
                        .iter()
                        .flatten()
                        .map(|&v| pos[v as usize][1]),
                )? {
                    base_section.diffuse = ice;
                    base_section.flags |= FLAG_WWB_ICE;
                }
            }
            if self.dynamic_lit && sections.last().unwrap().tint.is_none() {
                let unlit = flags & FLAG_SKY != 0
                    || match self.ex.resolve(&mat_pkg, mat_ref)? {
                        Some((hp, hi)) => {
                            name_value(
                                &self.ex.material_chain(&hp, hi)?.base().props,
                                "LightingModel",
                            )
                            .as_deref()
                                == Some("MLM_Unlit")
                        }
                        None => false,
                    };
                if unlit {
                    sections.last_mut().unwrap().tint = Some([1.0; 3]);
                }
            }
            if glass {
                sections.last_mut().unwrap().tint = Some([1.0; 3]);
            }
            if flags & FLAG_FOG != 0 {
                if let Some(&params) = self.ex.fog_params.get(&diffuse) {
                    sections.last_mut().unwrap().tint = Some(params);
                }
            }
            // Cryosphere's crystals: M_WWB_IceGate00 lerps the ice towards IceColor by IceTextureOpacity.
            if base_name.as_deref() == Some("M_WWB_IceGate00") && sections.last().unwrap().tint.is_none() {
                if let Some((hp, hi)) = self.ex.resolve(&mat_pkg, mat_ref)? {
                    let mc = self.ex.material_chain(&hp, hi)?;
                    let params = |key: &str| mc.chain.iter().flat_map(|link| array(&link.package, &link.props, key)).collect::<Vec<_>>();
                    let ice = params("VectorParameterValues").into_iter()
                        .find(|value| name_value(value, "ParameterName").as_deref() == Some("IceColor"))
                        .and_then(|value| fixed_value(&value, "ParameterValue"));
                    let amount = params("ScalarParameterValues").into_iter()
                        .find(|value| name_value(value, "ParameterName").as_deref() == Some("IceTextureOpacity"))
                        .and_then(|value| value.number("ParameterValue"));
                    if let (Some(ice), Some(amount)) = (ice, amount) {
                        // The whole record: a section tint would draw it unlit.
                        tint = std::array::from_fn(|c| py_round(tint[c] * (1.0 + (ice[c].max(0.0).powf(1.0 / 2.2) - 1.0) * amount), 3));
                    }
                }
            }
            let keeps_tint = match self.ex.resolve(&mat_pkg, mat_ref)? {
                Some((hp, hi)) => self.keeps_tint.contains(&(hp.name().to_owned(), hi)),
                None => false,
            };
            // The orange belt stripes follow the roller UVs even when drawn in a separate pass.
            let belt_overlay = if flags & FLAG_BELT_QUARTER != 0 {
                flags & (FLAG_BELT | FLAG_BELT_QUARTER | FLAG_BELT_DRIVEN | (3 << 25))
            } else {
                0
            };
            for (e_diffuse, e_flags, overlay_tint) in overlays {
                // The newer stage tables only copy the triangles that reach a lit texel.
                let select = if keeps_tint {
                    let select = self.emissive_select(e_diffuse, overlay_tint, &tris, &uv0);
                    if !select.iter().any(|&s| s) {
                        continue;
                    }
                    Some(select)
                } else {
                    None
                };
                emissive.push((
                    sections.len() - 1,
                    e_diffuse,
                    e_flags | belt_overlay | FLAG_EMISSIVE_OVERLAY | (flags & FLAG_TWO_SIDED),
                    overlay_tint,
                    select,
                    false,
                ));
            }
            let base_name = self.base_material_name(&mat_pkg, mat_ref)?;
            if self.dynamic_lit && sections.last().unwrap().tint.is_none() {
                if let Some(k) = base_name.as_deref().and_then(lights::specular_strength) {
                    specular.push((sections.len() - 1, k));
                }
            }
            if let Some(spec) = base_name.as_deref().and_then(material_glow_spec) {
                sections.last_mut().unwrap().flags |= spec.uv_flags;
                if let Some((e_diffuse, glow_tint, select, vertex_uv)) =
                    self.material_glow(&spec, &mat_pkg, mat_ref, &tris, &uv0, mesh.colors.as_ref())?
                {
                    let uses_uv = vertex_uv.is_some();
                    if let Some(uv) = vertex_uv {
                        glow_uv = Some(uv);
                    }
                    emissive.push((
                        sections.len() - 1,
                        e_diffuse,
                        FLAG_ADDITIVE
                            | FLAG_EMISSIVE_OVERLAY
                            | spec.uv_flags
                            | spec.energy.map_or(0, |e| e.2)
                            | (flags & FLAG_TWO_SIDED)
                            | if flags & FLAG_BELT != 0 { flags & (FLAG_BELT | FLAG_BELT_V | (3 << 25)) } else { 0 },
                        glow_tint,
                        Some(select),
                        uses_uv,
                    ));
                }
            }
            if self.ex.beam_ids.contains(&diffuse) {
                beam_uv(&mut uv0, &tris, &mesh, &world);
            }
            if std::env::var_os("MN9_EMISSIVE_AUDIT").is_some() {
                if let Some((hp, hi)) = self.ex.resolve(&mat_pkg, mat_ref)? {
                    let mc = self.ex.material_chain(&hp, hi)?;
                    let base = mc.base();
                    let (bp, bi) = (base.package.clone(), base.index);
                    let mut order = Vec::new();
                    for (k, _) in self.ex.material_textures_of(&bp, bi, &["Texture2D", "TextureRenderTarget2D"])?.0.iter() {
                        order.push(k.clone());
                    }
                    let mut params = Vec::new();
                    for link in &mc.chain {
                        for el in array(&link.package, &link.props, "VectorParameterValues") {
                            params.push(format!("{}={:?}", name_value(&el, "ParameterName").unwrap_or_default(), fixed_value(&el, "ParameterValue")));
                        }
                    }
                    let unlit = name_value(&base.props, "LightingModel").unwrap_or_default();
                    let handled = audit_handled || base_name.as_deref().and_then(material_glow_spec).is_some();
                    eprintln!(
                        "EMAUDIT\t{stem}\t{}\t{}\t{}\t{unlit}\t{}\t{}\t{}",
                        handled as u8,
                        mc.base_name(),
                        mc.chain[0].package.full_path(mc.chain[0].index),
                        tris.len(),
                        params.join(" "),
                        order.join(","),
                    );
                }
            }
            if colo_intro_dome || self.ex.gradient_ids.contains(&diffuse) {
                let mut used: Vec<i64> = tris.iter().flatten().copied().collect();
                used.sort_unstable();
                used.dedup();
                for v in used {
                    let u = &mut uv0[v as usize];
                    u[1] = (0.5 + u[1].clamp(0.0, 1.0) * (SKY_ROWS - 1) as f32) / SKY_ROWS as f32;
                }
            } else if self.ex.sky01_ids.contains(&diffuse)
                || self.ex.highway_sky_ids.contains(&diffuse)
            {
                let sky01 = self.ex.sky01_ids.contains(&diffuse);
                if sky01 {
                    // Custom-lit sky: its own colour, no lightmap.
                    sections.last_mut().unwrap().tint = Some([1.0; 3]);
                }
                // The dome reaches v=1 at the horizon; repeat filtering there would blend in the zenith row.
                let mut used: Vec<i64> = tris.iter().flatten().copied().collect();
                used.sort_unstable();
                used.dedup();
                let rows = if sky01 { 0.5 } else { 16.0 };
                let margin = (rows / self.ex.textures[diffuse as usize].height as f64) as f32;
                for v in used {
                    let u = &mut uv0[v as usize];
                    u[1] = u[1].clamp(margin, 1.0 - margin);
                }
                if diffuse == self.ex.highway_sunset_sky && !self.highway_sun_baked {
                    sun_dome = Some(tris.clone());
                }
            }
            if colo_intro_dome {
                // StartDemo switches off height fog, so bypass Level::material's fog-colour bake for this variant.
                let (sky, sky_flags) = self.ex.material(&mat_pkg, mat_ref)?;
                if sky_flags & FLAG_SKY == 0 || !self.ex.gradient_ids.contains(&sky) {
                    return Err(format!("{full}: expected Colosseum sky gradient with adjacent cloud masks"));
                }
                sections.last_mut().unwrap().flags |= FLAG_COLO_SKY_VARIANT;
                sections.push(Section {
                    tris,
                    diffuse: sky,
                    flags: sky_flags | FLAG_COLO_SKY_VARIANT,
                    tint: Some([1.0; 3]),
                    glow_uv: false,
                });
            }
        }
        if let Some(dome) = sun_dome {
            self.add_highway_sun(&mut pos, &mut uv0, &mut uv1, &dome, &mut sections)?;
        }
        if sections.iter().any(|s| s.flags & FLAG_MONITOR != 0) && lightmap < 0 && sets > 1 {
            uv1 = mesh
                .uvs
                .iter()
                .map(|u| [u[1][0] as f64, u[1][1] as f64])
                .collect();
        }
        let lm_uv = if has_sun
            || (self.dynamic_lit && mesh.lightmap_uv > 0 && sets > mesh.lightmap_uv as usize)
        {
            Some(
                mesh.uvs
                    .iter()
                    .map(|u| u[mesh.lightmap_uv as usize])
                    .collect(),
            )
        } else {
            None
        };
        let mut record = Record::scenery(
            pos,
            uv0,
            sections,
            mover.map_or(-1, |m| self.movers[m].1.index),
        );
        record.keep_authored_depth = lab::keep_paper_depth(&stem, &mesh_path);
        record.ray_reflection_uv = ray_reflection_uv;
        let unlit = !record.sections.is_empty()
            && record
                .sections
                .iter()
                .all(|s| self.ex.beam_unlit_ids.contains(&s.diffuse));
        if unlit {
            record.sun = RecSun::None;
            record.normals = normals;
            record.lm_uv = None;
            return Ok(Some(record));
        }
        record.uv1 = uv1;
        record.lightmap = lightmap;
        record.tint = tint;
        record.uv0_glow = glow_uv;
        record.sun = sun;
        record.room_sun = room_sun;
        record.normals = normals;
        record.emissive = emissive;
        record.specular = specular;
        record.lm_uv = lm_uv;
        if highway {
            record.region = Some(self.ex.highway_region.clone());
            record.glow = glow;
        }
        Ok(Some(record))
    }

    // --- coplanar ----------------------------------------------------------------

    /// Vertex ids of section si, duplicating any that other sections share so only this section moves.
    fn own_vertices(rec: &mut Record, si: usize, vids: &[i64]) -> Vec<i64> {
        let done = rec.remap.entry(si).or_default().clone();
        let vids: Vec<i64> = vids.iter().map(|v| *done.get(v).unwrap_or(v)).collect();
        let mut others: Vec<i64> = rec
            .sections
            .iter()
            .enumerate()
            .filter(|(k, _)| *k != si)
            .flat_map(|(_, s)| s.tris.iter().flatten().copied())
            .collect();
        others.sort_unstable();
        others.dedup();
        let mut shared: Vec<i64> = vids
            .iter()
            .copied()
            .filter(|v| others.binary_search(v).is_ok())
            .collect();
        shared.sort_unstable();
        shared.dedup();
        if shared.is_empty() {
            return vids;
        }
        let base = rec.pos.len() as i64;
        let remap: HashMap<i64, i64> = shared
            .iter()
            .enumerate()
            .map(|(k, &v)| (v, base + k as i64))
            .collect();
        rec.remap
            .get_mut(&si)
            .unwrap()
            .extend(remap.iter().map(|(a, b)| (*a, *b)));
        for &v in &shared {
            let v = v as usize;
            rec.pos.push(rec.pos[v]);
            rec.uv0.push(rec.uv0[v]);
            rec.uv1.push(rec.uv1[v]);
            if let Some(uv) = &mut rec.ray_reflection_uv {
                uv.push(uv[v]);
            }
            if let Some(n) = &mut rec.normals {
                n.push(n[v]);
            }
            if let Some(l) = &mut rec.lm_uv {
                l.push(l[v]);
            }
            if let Some(g) = &mut rec.uv0_glow {
                g.push(g[v]);
            }
        }
        for t in &mut rec.sections[si].tris {
            for v in t.iter_mut() {
                if let Some(&m) = remap.get(v) {
                    *v = m;
                }
            }
        }
        vids.iter().map(|v| *remap.get(v).unwrap_or(v)).collect()
    }

    fn resolve_coplanar(records: &mut [Record], lift: f64, plane_x: f64, highway_skies: &[i32]) {
        struct Item {
            order: (bool, f64, usize, usize),
            ri: usize,
            si: usize,
            lo: [f32; 3],
            hi: [f32; 3],
            normal: [f32; 3],
            vids: Vec<i64>,
        }
        let mut plane_keys: Vec<[i64; 4]> = Vec::new();
        let mut planes: HashMap<[i64; 4], Vec<Item>> = HashMap::new();
        for (ri, rec) in records.iter().enumerate() {
            for (si, sec) in rec.sections.iter().enumerate() {
                // Alternate sky domes are never drawn together. Lifting their faces opens horizon seams.
                if highway_skies.contains(&sec.diffuse)
                    || sec.flags & (FLAG_COLO_SKY_VARIANT | FLAG_SKY) == (FLAG_COLO_SKY_VARIANT | FLAG_SKY)
                {
                    continue;
                }
                let mut entries: Vec<([i64; 4], [[f32; 3]; 3], [f32; 3], f32, [i64; 3])> =
                    Vec::new();
                for t in &sec.tris {
                    let p = t.map(|v| rec.pos[v as usize]);
                    let a: [f32; 3] = std::array::from_fn(|k| p[1][k] - p[0][k]);
                    let b: [f32; 3] = std::array::from_fn(|k| p[2][k] - p[0][k]);
                    let n = [
                        a[1] * b[2] - a[2] * b[1],
                        a[2] * b[0] - a[0] * b[2],
                        a[0] * b[1] - a[1] * b[0],
                    ];
                    let area = ((n[0] * n[0] + n[1] * n[1]) + n[2] * n[2]).sqrt();
                    if !(area > 1.0) {
                        continue;
                    }
                    let n = n.map(|c| c / area);
                    let dot = (p[0][0] * n[0] + p[0][1] * n[1]) + p[0][2] * n[2];
                    let key = [
                        (n[0] * 20.0).round_ties_even() as i64,
                        (n[1] * 20.0).round_ties_even() as i64,
                        (n[2] * 20.0).round_ties_even() as i64,
                        dot.round_ties_even() as i64,
                    ];
                    entries.push((key, p, n, area / 2.0, *t));
                }
                let mut uniq: Vec<[i64; 4]> = entries.iter().map(|e| e.0).collect();
                uniq.sort_unstable();
                uniq.dedup();
                let blended = sec.flags & (FLAG_ALPHA | FLAG_ADDITIVE) != 0;
                for key in uniq {
                    let sel: Vec<&([i64; 4], [[f32; 3]; 3], [f32; 3], f32, [i64; 3])> =
                        entries.iter().filter(|e| e.0 == key).collect();
                    let mut lo = [f32::INFINITY; 3];
                    let mut hi = [f32::NEG_INFINITY; 3];
                    for e in &sel {
                        for p in &e.1 {
                            for k in 0..3 {
                                lo[k] = lo[k].min(p[k]);
                                hi[k] = hi[k].max(p[k]);
                            }
                        }
                    }
                    let areas: Vec<f32> = sel.iter().map(|e| e.3).collect();
                    let total = pairwise(&areas) as f64;
                    let mut sum = [0.0f32; 3];
                    for e in &sel {
                        for k in 0..3 {
                            sum[k] += e.2[k];
                        }
                    }
                    let normal = sum.map(|s| s / sel.len() as f32);
                    let mut vids: Vec<i64> = sel.iter().flat_map(|e| e.4).collect();
                    vids.sort_unstable();
                    vids.dedup();
                    if !planes.contains_key(&key) {
                        plane_keys.push(key);
                    }
                    planes.entry(key).or_default().push(Item {
                        order: (blended, -total, ri, si),
                        ri,
                        si,
                        lo,
                        hi,
                        normal,
                        vids,
                    });
                }
            }
        }
        let cmp = |a: &(bool, f64, usize, usize), b: &(bool, f64, usize, usize)| {
            a.0.cmp(&b.0)
                .then(a.1.total_cmp(&b.1))
                .then(a.2.cmp(&b.2))
                .then(a.3.cmp(&b.3))
        };
        let mut layers: HashMap<([i64; 4], usize, usize), i64> = HashMap::new();
        let camera_x = plane_x - 760.0;
        for key in &plane_keys {
            let items = &planes[key];
            let mut near: Vec<&Item> = items.iter().collect();
            for dk in [-1, 1] {
                let other = [key[0], key[1], key[2], key[3] + dk];
                if let Some(list) = planes.get(&other) {
                    near.extend(list.iter());
                }
            }
            let mut distinct: Vec<(usize, usize)> = near.iter().map(|it| (it.ri, it.si)).collect();
            distinct.sort_unstable();
            distinct.dedup();
            if distinct.len() < 2 {
                continue;
            }
            let mut sorted: Vec<&Item> = items.iter().collect();
            sorted.sort_by(|a, b| cmp(&a.order, &b.order));
            for it in sorted {
                let in_plane: [bool; 3] = std::array::from_fn(|k| it.hi[k] - it.lo[k] > 1.0);
                let mut below = Vec::new();
                for o in &near {
                    if (o.ri, o.si) == (it.ri, it.si)
                        || cmp(&o.order, &it.order) != std::cmp::Ordering::Less
                    {
                        continue;
                    }
                    let overlaps = (0..3).all(|k| {
                        let v = if in_plane[k] {
                            o.hi[k].min(it.hi[k]) - o.lo[k].max(it.lo[k])
                        } else {
                            2.0
                        };
                        v > 1.0
                    });
                    if !overlaps {
                        continue;
                    }
                    let lookup = |k3: i64| {
                        layers
                            .get(&([key[0], key[1], key[2], k3], o.ri, o.si))
                            .copied()
                    };
                    below.push(
                        lookup(key[3])
                            .or_else(|| lookup(key[3] - 1))
                            .or_else(|| lookup(key[3] + 1))
                            .unwrap_or(0),
                    );
                }
                if below.is_empty() {
                    continue;
                }
                let layer = below.iter().copied().max().unwrap() + 1;
                layers.insert((*key, it.ri, it.si), layer);
                // Keep the existing layer order for other surfaces, but do not bury the paper.
                if records[it.ri].keep_authored_depth {
                    continue;
                }
                let x = (it.lo[0] + it.hi[0]) / 2.0 - camera_x as f32;
                let step32: Option<f32> = if x > 0.0 {
                    let s = 1.5e-8f32 * x * x;
                    if s > lift as f32 {
                        Some(s)
                    } else {
                        None
                    }
                } else {
                    let s = 0.0f64;
                    if s > lift {
                        Some(s as f32)
                    } else {
                        None
                    }
                };
                let step = step32.unwrap_or(lift as f32);
                let vids = Self::own_vertices(&mut records[it.ri], it.si, &it.vids);
                let delta = it.normal.map(|n| n * step * layer as f32);
                let pos = &mut records[it.ri].pos;
                for v in vids {
                    for k in 0..3 {
                        pos[v as usize][k] += delta[k];
                    }
                }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn gm47_atlas_packs_overlapping_source_islands_separately() {
        let uv = [[-1.0, 0.0], [-0.5, 0.0], [-1.0, 0.5]].repeat(2);
        let tris = [[0, 1, 2], [3, 4, 5]];
        let atlas = colo_atlas_uvs(&uv, &tris, 64).unwrap();
        assert_eq!(atlas, colo_atlas_uvs(&uv, &tris, 64).unwrap());
        assert!(atlas.iter().flatten().all(|&u| 0.0 < u && u < 1.0));
        let delta = |a: usize, b: usize, k| atlas[a][k] - atlas[b][k];
        assert!((delta(1, 0, 0) - delta(4, 3, 0)).abs() < 1e-6);
        assert!((delta(2, 0, 1) - delta(5, 3, 1)).abs() < 1e-6);
        assert!(atlas[1][0] < atlas[3][0] || atlas[2][1] < atlas[3][1]);
    }

    #[test]
    fn gm47_world_reflection_matches_tangent_space_lobe() {
        let n = [0.6, 0.0, 0.8];
        let l = [0.0, 0.6, 0.8];
        let world_to_tangent = [[0.0, 0.5, 0.0], [-0.5, 0.0, 0.0], [0.0, 0.0, 0.5]];
        let r = gm47_reflection(n, l, world_to_tangent);
        for view in [[0.6, 0.75, 0.3], [-0.6, -0.75, -0.3]] {
            let v = gm47_unit(world_to_tangent.map(|axis| gm47_dot(axis, view)));
            let nv = gm47_dot(n, v);
            let reflected_view = std::array::from_fn(|k| 2.0 * nv * n[k] - v[k]);
            let baked = gm47_dot(reflected_view, l).max(0.0).powi(15);
            let live = gm47_dot(gm47_unit(view), r).max(0.0).powi(15);
            assert!((baked - live).abs() < 1e-12);
        }
    }

    #[test]
    #[ignore = "requires MN9_TEST_SOURCE pointing to a game installation"]
    fn gm47_lift_imports_lit_atlas_and_source_uv_pulses() {
        use crate::export::{console_report, DlcMode, Quality, Source};
        use crate::ue3::resolver::Resolver;

        let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
        let source = Source::open(std::path::Path::new(&root), DlcMode::Auto).unwrap();
        let mut ctx = Context {
            resolver: Resolver::new(&source.cooked).unwrap(),
            source,
            out: Default::default(),
            languages: Default::default(),
            quality: Quality::Standard,
            ray_reflection: false,
            report: console_report(true),
            span: Default::default(),
        };
        for (quality, size) in [(Quality::Standard, 512), (Quality::High, 1024)] {
            ctx.quality = quality;
            let mut level = Level::new(
                &ctx,
                Options {
                    diffuse_max: 512,
                    ..Options::default()
                },
            );
            let pkg = level.ex.res.package("Map15_COLO_Persistent00").unwrap();
            level.sun = level.ex.sun(&pkg).unwrap();
            let actor = "MN9Gm47Pawn_1";
            level.mover_names.push((actor.into(), actor.into()));
            let index = pkg
                .lookup(&format!(
                    "TheWorld.PersistentLevel.{actor}.StaticMeshComponent_69"
                ))
                .unwrap();
            let rec = level
                .add_component(&pkg, index, None, false)
                .unwrap()
                .unwrap();
            assert_eq!(level.movers[rec.mover as usize].1.name, actor);
            assert_eq!(rec.lightmap, -1);
            assert_eq!(rec.sections.len(), 1);
            assert_eq!(rec.sections[0].tris.len(), 1226);
            assert_eq!(rec.sections[0].tint, Some([1.0; 3]));
            let id = level.ex.id(GM47_DIFFUSE).unwrap();
            assert_eq!(rec.sections[0].diffuse, id);
            assert_eq!(rec.sections[0].flags, FLAG_GM47_HIGHLIGHT);
            for (offset, key) in [GM47_DIFFUSE, GM47_LIVE_DIFFUSE, GM47_REFLECTION]
                .into_iter().enumerate()
            {
                let slot = id + offset as i32;
                assert_eq!(level.ex.id(key), Some(slot));
                let atlas = &level.ex.textures[slot as usize];
                assert_eq!((atlas.format, atlas.width, atlas.height), (FMT_DXT1, size, size));
                assert_eq!(atlas.mips, size.ilog2() - 1);
                assert!(atlas.data.len() < (size * size) as usize);
                assert_eq!(atlas.flags, 0);
            }
            assert_eq!(level.ex.id(GM47_SPECULAR_RGB), Some(id + 3));
            let gain = &level.ex.textures[(id + 3) as usize];
            assert_eq!((gain.format, gain.width, gain.height, gain.mips), (FMT_RGBA8, 4, 1, 1));
            assert_eq!(gain.data.len(), 16);
            assert_eq!(&gain.data[..4], b"GM47");
            let sun = level.sun.as_ref().unwrap();
            for (k, bytes) in gain.data[4..].chunks_exact(4).enumerate() {
                assert_eq!(f32::from_le_bytes(bytes.try_into().unwrap()),
                           (GM47_SPECULAR_GAIN * (f64::from(sun.rgb[k]) * sun.brightness)) as f32);
            }
            assert!(rec.uv0.iter().flatten().all(|&v| 0.0 < v && v < 1.0));
            let original_uv = rec.uv0_glow.as_ref().unwrap();
            assert!(original_uv.iter().flatten().any(|&v| v < 0.0));
            assert_eq!(rec.emissive.len(), 2);
            for (layer, (_, id, flags, _, select, use_source_uv)) in rec.emissive.iter().enumerate()
            {
                assert!(*use_source_uv);
                let expected = FLAG_ADDITIVE | FLAG_FLICKER | FLAG_EMISSIVE_OVERLAY;
                assert_eq!(flags & expected, expected);
                assert_eq!(
                    (flags >> FLICKER_CURVE_SHIFT) & 255,
                    u32::from(level.colo_wall_curves.unwrap()[layer])
                );
                assert!(select.as_ref().unwrap().iter().any(|&selected| selected));
                assert_ne!(*id, rec.sections[0].diffuse);
            }
        }
    }

    #[test]
    #[ignore = "requires MN9_TEST_SOURCE pointing to a game installation with the Ray DLC"]
    fn ray_background_zk50_collars_export_as_static_scenery() {
        use crate::export::{console_report, players, DlcMode, Quality, Source};
        use crate::ue3::resolver::Resolver;

        let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
        let source = Source::open(std::path::Path::new(&root), DlcMode::Auto).unwrap();
        let ctx = Context {
            resolver: Resolver::new(&source.cooked).unwrap(),
            source,
            out: Default::default(),
            languages: Default::default(),
            quality: Quality::Standard,
            ray_reflection: false,
            report: console_report(true),
            span: Default::default(),
        };
        let ray = players::ray_context(&ctx).unwrap().expect("Ray DLC");
        let mut level = Level::new(&ray, Options::default());
        let pkg = level.ex.res.package("Map16_RayStage_Lv07").unwrap();
        let mesh_ref = pkg.lookup("Zk50_model.Mesh.Zk50_Base1").unwrap();
        let (_, mesh) = level.static_mesh(&pkg, mesh_ref).unwrap().unwrap();
        let mut count = 0;
        for (i, entry) in pkg.exports.iter().enumerate() {
            if pkg.class_of(entry) != "StaticMeshComponent"
                || entry.outer <= 0
                || pkg.class_of(pkg.export(entry.outer)) != "MN9Zk50Pawn"
            {
                continue;
            }
            let index = i as i32 + 1;
            let actor = pkg.read_object(entry.outer).unwrap().0;
            let location = fixed_value(&actor, "Location");
            if let Some(origin) = &location {
                level.plane_x = origin[0];
            }
            let Some(record) = level.add_component(&pkg, index, None, false).unwrap() else {
                continue;
            };
            count += 1;
            assert_eq!(object_value(&actor, "RootMeshComponent"), index);
            assert_eq!(record.mover, -1);
            assert_eq!(record.sections.len(), 1);
            assert_eq!(
                Some(record.sections[0].diffuse),
                level.ex.id("dpath Zk50_model.Textures.Base_zk50base1")
            );
            let origin = location.unwrap();
            let rotation = fixed_value(&actor, "BackGroundZkRotator").unwrap();
            let axis = transform(&[0.0; 3], &rotation, &[1.0; 3])[2];
            // Local yaw must leave heights along the pawn's rotated root axis unchanged.
            assert_eq!(record.pos.len(), mesh.positions.len());
            for (p, local) in record.pos.iter().zip(&mesh.positions) {
                let height: f64 = (0..3).map(|k| (f64::from(p[k]) - origin[k]) * axis[k]).sum();
                assert!((height - f64::from(local[2])).abs() < 0.01);
            }
        }
        assert_eq!(count, 6);
        assert!(level.segments.is_empty());
    }

    #[test]
    #[ignore = "requires MN9_TEST_SOURCE pointing to a game installation with the Ray DLC"]
    fn ray_wire_floors_tag_existing_collision_slices() {
        use crate::export::{console_report, players, DlcMode, Quality, Source};
        use crate::ue3::resolver::Resolver;

        let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
        let source = Source::open(std::path::Path::new(&root), DlcMode::Auto).unwrap();
        let ctx = Context {
            resolver: Resolver::new(&source.cooked).unwrap(),
            source,
            out: Default::default(),
            languages: Default::default(),
            quality: Quality::Standard,
            ray_reflection: false,
            report: console_report(true),
            span: Default::default(),
        };
        let ray = players::ray_context(&ctx).unwrap().expect("Ray DLC");
        let mut level = Level::new(&ray, Options::default());
        level.plane_x = 0.01;
        let pkg = level.ex.res.package("Map16_RayStage_Lv10").unwrap();
        for (i, entry) in pkg.exports.iter().enumerate() {
            if pkg.class_of(entry) != "StaticMeshComponent" {
                continue;
            }
            let index = i as i32 + 1;
            let props = pkg.read_object(index).unwrap().0;
            if pkg
                .full_path(object_value(&props, "StaticMesh"))
                .starts_with("RAY_WireSheet00.Mesh.")
            {
                level.add_component(&pkg, index, None, false).unwrap();
            }
        }
        assert_eq!(level.wire_floor_segments.len(), 20);
        assert_eq!(level.segments.len(), 20);
        for y in [49420.0, 49662.0, 50848.0] {
            // Lv10 Zk52 placements above the lower grates
            assert!(level.wire_floor_segments.iter().any(|&i| {
                let [y0, z, y1, _] = level.segments[i as usize];
                y >= y0.min(y1) && y <= y0.max(y1) && z > -64.0 && z < -63.99
            }));
        }
    }

    #[test]
    fn coplanar_lab_paper_keeps_authored_height_without_reordering_other_surfaces() {
        let surface = |size, z| {
            Record::scenery(
                vec![[0.0, 0.0, z], [0.0, size, z], [size, 0.0, z]],
                vec![[0.0; 2]; 3],
                vec![Section {
                    tris: vec![[0, 1, 2]],
                    diffuse: 0,
                    flags: 0,
                    tint: None,
                    glow_uv: false,
                }],
                -1,
            )
        };
        let test_scene = || {
            [
                surface(10.0, 57.60),
                surface(4.0, 58.59),
                surface(2.0, 58.59),
            ]
        };
        let mut baseline = test_scene();
        Level::resolve_coplanar(&mut baseline, 0.6, 0.0, &[]);
        assert!(baseline[1].pos[0][2] < 58.59);
        assert!(baseline[2].pos[0][2] < 57.60);

        let mut fixed = test_scene();
        fixed[1].keep_authored_depth =
            lab::keep_paper_depth("map_demolaboratory", "Lab_Paper00.Mesh.Lab_Paper00");
        Level::resolve_coplanar(&mut fixed, 0.6, 0.0, &[]);
        assert_eq!(fixed[1].pos, test_scene()[1].pos);
        assert_eq!(fixed[0].pos, baseline[0].pos);
        assert_eq!(fixed[2].pos, baseline[2].pos);
    }

    #[test]
    fn coplanar_highway_skies_keep_authored_vertices() {
        let pos = vec![[0.0, 0.0, 0.0], [0.0, 4.0, 0.0], [4.0, 0.0, 0.0]];
        let surface = |diffuse| {
            Record::scenery(
                pos.clone(),
                vec![[0.0; 2]; 3],
                vec![Section {
                    tris: vec![[0, 1, 2]],
                    diffuse,
                    flags: 0,
                    tint: None,
                    glow_uv: false,
                }],
                -1,
            )
        };
        let mut records = [surface(0), surface(1), surface(2), surface(3)];
        Level::resolve_coplanar(&mut records, 0.6, 0.0, &[0, 1]);
        assert_eq!(records[0].pos, pos);
        assert_eq!(records[1].pos, pos);
        assert_eq!(records[2].pos, pos);
        assert_eq!(records[3].pos[0][2], -0.6);
    }
}
