//! Mighty stage packages (tools/export_stage.py) without level.bin: stage.bin (MN9X), camera.bin (MN9Z),
//! enemies.bin (MN9Q), crates0..3.bin (MN9C + MN9G), dialogue.bin (MN9D), audio.bin (MN9A), and for the
//! Military Base floors.bin (MN9V) and cryo.bin, for the Power Plant, Military Base and Highway items.bin.

use std::rc::Rc;

use super::audio::{Alternatives, AudioExporter};
use super::character::{export_character, Options, Override, Path};
use super::enemies::static_character;
use super::exporter::{fixed_value, int_array, int_at, name_value, object_value, Exporter};
use super::stage_select::localized;
use super::Context;
use crate::ue3::assets::StaticMesh;
use crate::ue3::package::{props_array, props_struct, Package, Props, Value};

/// Stage select order 1..11 (src/stage_package.h stage_package_name).
pub const STAGES: [(&str, &str); 11] = [
    ("oil", "Map11_OIL_Persistent00"),
    ("wwb", "Map05_WWB_Persistent00"),
    ("egp", "Map06_EGP_Persistent00"),
    ("mine", "Map07_Mine_Persistent00"),
    ("mib", "Map04_MiB_Persistent00"),
    ("rt", "Map09_RT_Persistent00"),
    ("hiw", "Map13_HighWay_Persistent00"),
    ("wh", "Map12_WH_Persistent00"),
    ("prison", "Map08_CallStage_Persistent00"),
    ("factory", "Map14_Factory_Persistent00"),
    ("colo", "Map15_COLO_Persistent00"),
];
#[rustfmt::skip]
pub(super) const COLO_EFFECTS: &[super::effects::System] = &[
    // MN9Gm46Pawn PlayDying / ChangeBlockMesh / StartRecovery.
    ("gm46_break", &["MN9Game.Gm46_Effect.Particle.Gm46_Break"]),
    ("gm46_block", &["MN9Game.Gm46_Effect.Particle.Gm46_metamorphosis"]),
    ("gm46_revival", &["MN9Game.Gm46_Effect.Particle.Gm46_revival"]),
    // MN9Zk40Pawn NoiseEffect at 'Center'; MN9Shell_Zk40Piece ProjFlightTemplate / Zk40ShellBArchetype.
    ("zk40_noise", &["Map15_COLO_Persistent00.Zk40_Effect.Particle.zk40_shadowS"]),
    ("zk40_shell_a", &["Map15_COLO_Persistent00.Zk40_Effect.Particle.zk40_shell_A"]),
    ("zk40_shell_b", &["Map15_COLO_Persistent00.Zk40_Effect.Particle.zk40_shell_B"]),
    // Bs13 (src/boss_bs13.h): xel shells, beam, sign, permeate, emission, barrier, weaken and death effects.
    ("bs13_piece", &["Map15_COLO12.Bs13_Effect.Particle.bs13_piece"]),
    ("bs13_piece_omen", &["Map15_COLO12.Bs13_Effect.Particle.bs13_piece_Omen"]),
    ("bs13_beam", &["Map15_COLO12.Bs13_Effect.Particle.bs13_XellBeam"]),
    ("bs13_permeate", &["Map15_COLO12.Bs13_Effect.Particle.bs13_permeate"]),
    ("bs13_emission", &["Map15_COLO12.Bs13_Effect.Particle.bs13_emission"]),
    ("bs13_panel_release", &["Map15_COLO12.Bs13_Effect.Particle.Bs13_panel_release"]),
    ("bs13_recovery_ring", &["Map15_COLO12.Bs13_Effect.Particle.Bs13_recovery_ring"]),
    ("bs13_recovery_tooth", &["Map15_COLO12.Bs13_Effect.Particle.Bs13_recovery_tooth"]),
    ("bs13_weak", &["Map15_COLO12.Bs13_Effect.Particle.bs13_weak"]),
    ("bs13_death_first", &["Map15_COLO12.Bs13_Effect.Particle.bs13_death_first"]),
    ("bs13_emersion_omen", &["Map15_COLO12.Bs13_Effect.Particle.bs13_emersion_omen"]),
    ("bs13_no_damage", &["Map15_COLO12.Bs13_Effect.Particle.bs13_NODamage"]),
    ("bs13_no_damage_head", &["Map15_COLO12.Bs13_Effect.Particle.bs13_NODamage_head"]),
    ("bs13_scatter", &["Map15_COLO12.Bs13_Effect.Particle.Bs13_scatter"]),
    ("bs13_death_second", &["Map15_COLO12.Bs13_Effect.Particle.bs13_death_second"]),
    ("bs13_eclosion", &["Map15_COLO12.Bs13_Effect.Particle.bs13_eclosion"]),
    // The Cloud's demo core and the Wurm's first appearance (not the combat emersion omen).
    ("bs13_core_chip", &["Map15_COLO12.Bs13_Effect.Particle.bs13_core_chip"]),
    ("bs13_core_tail", &["Map15_COLO12.Bs13_Effect.Particle.bs13_core_tail"]),
    ("bs13_emersion_first_omen", &["Map15_COLO12.Bs13_Effect.Particle.bs13_emersion_first_omen"]),
    ("bs13_emersion_usual_omen", &["Map15_COLO12.Bs13_Effect.Particle.bs13_emersion_usual_omen"]),
    ("bs13_root", &["Map15_COLO12.Bs13_Effect.Particle.bs13_root"]),
    ("bs13_drip", &["Map15_COLO12.Bs13_Effect.Particle.bs13_drip"]),
    ("bs13_blooming", &["Map15_COLO12.Bs13_Effect.Particle.Bs13_blooming"]),
    ("bs13_scream", &["Map15_COLO12.Bs13_Effect.Particle.Bs13_scream"]),
    ("bs13_penetrate", &["Map15_COLO12.Bs13_Effect.Particle.bs13_penetrate"]),
    // MN9Gm47Pawn_1 MovingEffect: active from the end of the move sign to the final stop.
    ("gm47_chip", &["Map15_COLO_Persistent00.Gm47_Effect.Particle.gm47_chip"]),
    // The persistent map's five placed updrafts (two use 1b).
    ("Gm30_antigravity_6b", &["Map15_COLO_Persistent00.Gm30_Effect.Particle.Gm30_antigravity_6b"]),
    ("Gm30_antigravity_3b", &["Map15_COLO_Persistent00.Gm30_Effect.Particle.Gm30_antigravity_3b"]),
    ("Gm30_antigravity_4b", &["Map15_COLO_Persistent00.Gm30_Effect.Particle.Gm30_antigravity_4b"]),
    ("Gm30_antigravity_1b", &["Map15_COLO_Persistent00.Gm30_Effect.Particle.Gm30_antigravity_1b"]),
    // Map15_COLO12's placed Emitter_0 auto-activates with the room, not on a boss cue.
    ("bs13_back", &["Map15_COLO12.Bs13_Effect.Particle.bs13_back"]),
];

/// The Ray DLC's stage (Vermilion Destroyer): exported only with the DLC, through players::ray_context.
pub const RAY_STAGE: (&str, &str) = ("ray", "Map16_RayStage_Persistent00");
/// Its files (the VPK ships them only as a complete set).
pub const RAY_STAGE_FILES: [&str; 21] = [
    "stages/ray/level.bin",
    "stages/ray/audio.bin",
    "stages/ray/camera.bin",
    "stages/ray/crates0.bin",
    "stages/ray/dialogue.bin",
    "stages/ray/enemies.bin",
    "stages/ray/routes.bin",
    "stages/ray/stage.bin",
    "stages/ray/zk50.bin",
    "stages/ray/zk50head.bin",
    "stages/ray/zk51.bin",
    "stages/ray/zk52.bin",
    "stages/ray/effects.bin",
    "stages/ray/crates1.bin",
    "stages/ray/crates2.bin",
    "stages/ray/crates3.bin",
    "stages/ray/items.bin",
    "stages/ray/bs20.bin",
    // boss_gauge.rs / boss_movies.rs
    "stages/ray/bossgauge.bin",
    "stages/ray/encounter.bin",
    "stages/ray/clear.bin",
];

const ENEMY_TYPES: [(&str, &str); 39] = [
    ("MN9Zk01Pawn", "zk01"),
    ("MN9Zk04Pawn", "zk04"),
    ("MN9Zk05Pawn", "zk05"),
    ("MN9Zk06Pawn", "zk06"),
    ("MN9Zk09Pawn", "zk09"),
    ("MN9Zk02Pawn", "zk02"),
    ("MN9Zk03Pawn", "zk03"),
    ("MN9Zk22Pawn", "zk22"),
    ("MN9Zk23Pawn", "zk23"),
    ("MN9Zk24Pawn", "zk24"),
    ("MN9Zk28Pawn", "zk28"),
    ("MN9Zk29Pawn", "zk29"),
    ("MN9Zk30Pawn", "zk30"),
    ("MN9Zk17Pawn", "zk17"),
    ("MN9Zk18Pawn", "zk18"),
    ("MN9Zk16Pawn", "zk16"),
    ("MN9Zk25Pawn", "zk25"),
    ("MN9Zk27Pawn", "zk27"),
    ("MN9Zk26Pawn", "zk26"),
    ("MN9Zk13Pawn", "zk13"),
    ("MN9Zk14Pawn", "zk14"),
    ("MN9Zk15Pawn", "zk15"),
    ("MN9Zk31Pawn", "zk31"),
    ("MN9Zk32Pawn", "zk32"),
    ("MN9Zk32PawnBG", "zk32bg"),
    ("MN9Zk33Pawn", "zk33"),
    ("MN9Zk10Pawn", "zk10"),
    ("MN9Zk11Pawn", "zk11"),
    ("MN9Zk12Pawn", "zk12"),
    ("MN9Zk50Pawn", "zk50"),
    ("MN9Zk51Pawn", "zk51"),
    ("MN9Zk52Pawn", "zk52"),
    ("MN9Zk19Pawn", "zk19"),
    ("MN9Zk20Pawn", "zk20"),
    ("MN9Zk34Pawn", "zk34"),
    ("MN9Gm46Pawn", "gm46"),
    ("MN9Zk40Pawn", "zk40s"),
    ("MN9Zk36Pawn", "zk36"),
    ("MN9Zk43Pawn", "zk43"),
];
const CRATE_KINDS: usize = 2;
const PERSISTENT_LEVEL: &str = "TheWorld.PersistentLevel";

const DIALOGUE_START: i32 = 0;
const DIALOGUE_TOUCH: i32 = 1;
const DIALOGUE_AFTER: i32 = 2;
const DIALOGUE_BOSS: i32 = 3;
const DIALOGUE_COMBAT: i32 = 4;
const DIALOGUE_SCRIPTED: i32 = 5;
const DIALOGUE_DEFEAT: i32 = 6;
const DIALOGUE_DEFEATED: i32 = 7;
/// SeqAct_BsDefeatMessage's MessageArchetype entries (in BossKillRoom) whose stage scene is ported.
const DEFEATED_MESSAGES: [(&str, &str); 8] = [
    ("Map11_OIL_Persistent00", "OilPlant.MS0024"),
    ("Map05_WWB_Persistent00", "WaterWorks.MS0015"),
    ("Map06_EGP_Persistent00", "PowerStation.MS0012"),
    ("Map07_Mine_Persistent00", "Mine.MS0024"),
    ("Map04_MiB_Persistent00", "MilitaryBase.MS0013"),
    ("Map09_RT_Persistent00", "RadioTower.MS0019"),
    ("Map13_HighWay_Persistent00", "HighWay.MS0016"),
    ("Map12_WH_Persistent00", "WhiteHouse.MS0018"),
];
const DIALOGUE_CONDITIONAL: i32 = 1;
const DIALOGUE_WATERWORKS: i32 = 2;
/// Behind a SeqAct_IsStageCleared(StageID_MilitaryBase) True output (Mine's Battalion help).
const DIALOGUE_MILITARYBASE: i32 = 4;
const START_EFFECT_TIME: f64 = 128.0 / 60.0;

const MILITARY_SOUNDS: [(&str, &str); 19] = [
    (
        "bs05_shot",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_SE_bs5_shot_Cue",
    ),
    (
        "bs05_cannon",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_SE_bs5_cannon_Cue",
    ),
    (
        "bs05_charge",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_SE_bs5_charge_LP_Cue",
    ),
    (
        "bs05_explosion",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_SE_bs5_explosion_Cue",
    ),
    (
        "bs05_jump",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_bs5_Jump_Cue",
    ),
    (
        "bs05_land",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_SE_bs5_land_Cue",
    ),
    (
        "bs05_hit",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_bs5_Bullet_Wallhit_Cue",
    ),
    (
        "zk24_regene",
        "Map04_MiB_Persistent00.Zk24_Sound.Cue_ZK24_regene",
    ),
    (
        "bs02_water",
        "Map04_MiB_Persistent00.Bs02_Sound.MN9_bs2_water_LP_Cue",
    ),
    (
        "bs02_shot",
        "Map04_MiB_Persistent00.Bs02_Sound.MN9_SE_bs2_shot_Cue",
    ),
    (
        "bs02_land",
        "Map04_MiB_Persistent00.Bs02_Sound.MN9_bs2_Land_Cue",
    ),
    ("enemy_freeze", "MN9Game.Object_SeCommon.MN9_SE_freeze_Cue"),
    // Bs05_Prototype BS05_SeTbl[3..9]
    (
        "bs05_missile",
        "Map04_MiB_Persistent00.Zk22_Sound.MN9_ZK22_missile_Cue",
    ),
    // Zk22_Archetype.FrontTypeBullet PassSe
    (
        "zk22_pass",
        "Map04_MiB_Persistent00.Zk22_Sound.MN9_ZK22_Shot_Passing_Cue",
    ),
    (
        "bs05_set_arm",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_bs5_Set_Arm_Cue",
    ),
    (
        "bs05_drive_pile",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_bs5_Drive_Pile_Cue",
    ),
    (
        "bs05_transform",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_bs5_Transform_Cue",
    ),
    (
        "bs05_foot",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_bs5_Foot_Cue",
    ),
    (
        "bs05_arm_up",
        "Map04_MiB_Persistent00.Bs05_Sound.MN9_bs5_Arm_Up_Cue",
    ),
];

fn put(out: &mut Vec<u8>, bytes: &[u8]) {
    out.extend_from_slice(bytes);
}

fn fixed_str(text: &str, size: usize) -> Vec<u8> {
    let mut field = vec![0u8; size];
    let bytes = text.as_bytes();
    let n = bytes.len().min(size - 1);
    field[..n].copy_from_slice(&bytes[..n]);
    field
}

fn truthy(props: &Props, key: &str) -> bool {
    match props.get(key) {
        Some(Value::Bool(b)) => *b,
        Some(Value::Int(v)) => *v != 0,
        Some(Value::Byte(v)) => *v != 0,
        Some(Value::Float(v)) => *v != 0.0,
        Some(Value::Object(v)) => *v != 0,
        Some(Value::Fixed(_, v)) => !v.is_empty(),
        Some(Value::Raw(_, v)) => !v.is_empty(),
        Some(Value::Name(s)) | Some(Value::Str(s)) | Some(Value::Enum(s)) => !s.is_empty(),
        Some(Value::Distribution(..)) => true,
        None => false,
    }
}

fn links(pkg: &Package, raw: Option<&[u8]>) -> Vec<Props> {
    raw.and_then(|raw| props_array(&pkg.names, raw).ok())
        .unwrap_or_default()
}

/// Whether a sequence op's output links lead to SeqAct_ActivateRemoteEvent(event_name).
fn kismet_reaches(pkg: &Package, start: i32, event_name: &str) -> Result<bool, String> {
    let mut seen = std::collections::HashSet::new();
    let mut todo = vec![start];
    while let Some(i) = todo.pop() {
        if seen.len() >= 64 {
            break;
        }
        if seen.contains(&i) || i <= 0 {
            continue;
        }
        seen.insert(i);
        let props = pkg.read_object(i)?.0;
        if pkg.class_of(pkg.export(i)) == "SeqAct_ActivateRemoteEvent"
            && name_value(&props, "EventName").as_deref() == Some(event_name)
        {
            return Ok(true);
        }
        for link in links(pkg, props.raw("OutputLinks")) {
            for l in links(pkg, link.raw("Links")) {
                todo.push(object_value(&l, "LinkedOp"));
            }
        }
    }
    Ok(false)
}

/// (y0, z0, y1, z1) of a trigger actor's collision cylinder.
fn trigger_box(pkg: &Package, trigger: i32) -> Result<[f64; 4], String> {
    let props = pkg.read_object(trigger)?.0;
    let component = object_value(&props, "CollisionComponent");
    let cylinder = if component > 0 {
        pkg.read_object(component)?.0
    } else {
        Props::default()
    };
    let r = cylinder.number("CollisionRadius").unwrap_or(40.0);
    let h = cylinder.number("CollisionHeight").unwrap_or(40.0);
    let location = fixed_value(&props, "Location").ok_or("trigger without Location")?;
    let (y, z) = (location[1], location[2]);
    Ok([y - r, z - h, y + r, z + h])
}

/// Classes of the sequence ops a sequence op's output links lead to (at most 64 ops).
fn kismet_classes(pkg: &Package, start: i32) -> Result<Vec<String>, String> {
    let mut seen = std::collections::HashSet::new();
    let mut todo = vec![start];
    let mut classes = Vec::new();
    while let Some(i) = todo.pop() {
        if seen.len() >= 64 || seen.contains(&i) || i <= 0 {
            continue;
        }
        seen.insert(i);
        let props = pkg.read_object(i)?.0;
        if i != start {
            classes.push(pkg.class_of(pkg.export(i)).to_string());
        }
        for link in links(pkg, props.raw("OutputLinks")) {
            for l in links(pkg, link.raw("Links")) {
                todo.push(object_value(&l, "LinkedOp"));
            }
        }
    }
    Ok(classes)
}

/// The touch that starts the boss scene. With `last_touch` (the mission and DLC stages, whose boss starts inside
/// subsequences or by spawning the boss directly) the furthest HostPlayerTouch leading into a subsequence or a
/// boss spawn stands in when no touch reaches BossBattleStartScene.
fn boss_trigger(
    ex: &Exporter,
    persistent: &str,
    last_touch: bool,
) -> Result<Option<[f64; 4]>, String> {
    let mut furthest: Option<[f64; 4]> = None;
    for name in ex.level_packages(persistent)? {
        let pkg = ex.res.package(&name)?;
        for (offset, e) in pkg.exports.iter().enumerate() {
            // Map12_WH08 starts Countershade's fight from a plain SeqEvent_Touch (Trigger_16).
            let class = pkg.class_of(e);
            if class != "SeqEvent_HostPlayerTouch"
                && !(class == "SeqEvent_Touch"
                    && (persistent == super::capitol::PERSISTENT || persistent == "Map09_RT_Persistent00"))
            {
                continue;
            }
            let i = offset as i32 + 1;
            let trigger = object_value(&pkg.read_object(i)?.0, "Originator");
            if trigger <= 0 {
                continue;
            }
            if kismet_reaches(&pkg, i, "BossBattleStartScene")?
                || (persistent == "Map09_RT_Persistent00" && kismet_reaches(&pkg, i, "BossStart")?)
            {
                return trigger_box(&pkg, trigger).map(Some);
            }
            if last_touch
                && kismet_classes(&pkg, i)?
                    .iter()
                    .any(|c| c == "Sequence" || c == "SeqAct_ActorFactoryBoss")
            {
                let b = trigger_box(&pkg, trigger)?;
                if furthest.is_none_or(|f| b[0] > f[0]) {
                    furthest = Some(b);
                }
            }
        }
    }
    Ok(furthest)
}

fn write_stage(ex: &Exporter, name: &str, persistent: &str) -> Result<Vec<u8>, String> {
    let (package, path) = match name {
        "oil" => ("MN9Game", "ResultThresholdData.RTD02OilPlant"),
        "wwb" => ("MN9Game", "ResultThresholdData.RTD03WaterWorksBureau"),
        "egp" => ("MN9Game", "ResultThresholdData.RTD04PowerPlant"),
        "mine" => ("MN9Game", "ResultThresholdData.RTD05XelMine"),
        "mib" => ("MN9Game", "ResultThresholdData.RTD06MilitaryBase"),
        "rt" => ("MN9Game", "ResultThresholdData.RTD07RadioTower"),
        "hiw" => ("MN9Game", "ResultThresholdData.RTD08Highway"),
        "prison" => ("MN9Game", "ResultThresholdData.RTD10Prison"),
        "factory" => ("MN9Game", "ResultThresholdData.RTD11RobotFactory"),
        "colo" => ("MN9Game", "ResultThresholdData.RTD12LastStage"),
        "ray" => ("dlcdatast13_SF", "ResultThresholdDataSt13.RTD13"),
        _ => ("MN9Game", "ResultThresholdData.RTD09OfficialResidence"),
    };
    let result_data = path;
    let goal = boss_trigger(
        ex,
        persistent,
        matches!(name, "prison" | "factory" | "colo" | "ray"),
    )?;
    let pkg = ex.res.package(package)?;
    let props = pkg
        .read_object(
            pkg.lookup(path)
                .ok_or_else(|| format!("{path} not found"))?,
        )?
        .0;
    let mut out = b"MN9X".to_vec();
    put(&mut out, &1u32.to_le_bytes());
    put(&mut out, &u32::from(goal.is_some()).to_le_bytes());
    for v in goal.unwrap_or([0.0; 4]) {
        put(&mut out, &(v as f32).to_le_bytes());
    }
    for table in [
        "TimeThresholdData",
        "DamageThresholdData",
        "KillThresholdData",
        "ComboThresholdData",
        "AverageThresholdData",
        "RankThresholdData",
    ] {
        let raw = props
            .raw(table)
            .ok_or_else(|| format!("{result_data}: no {table}"))?;
        let rows = links(&pkg, props_struct(&pkg.names, raw)?.raw("ThresholdTable"));
        put(&mut out, &(rows.len() as u32).to_le_bytes());
        for row in rows {
            put(
                &mut out,
                &(row.number("Threshold").unwrap_or(0.0) as i32).to_le_bytes(),
            );
            put(
                &mut out,
                &(row.number("Value").unwrap_or(0.0) as i32).to_le_bytes(),
            );
        }
    }
    Ok(out)
}

/// A route's touch: (y0, z0, y1, z1) of the touched TriggerVolume and SeqEvent_Touch MaxTriggerCount.
type RouteTouch = ([f64; 4], i32);

/// SeqAct_FastRouteTimer (MN9PlayerPawn.PlayFastRouteTimer: SPRINTER!): "Start Route" / "Finish Route" are
/// SeqEvent_Touch outputs of TriggerVolumes; SeqAct_DifficultRoute (PlayDifficultRoute: AMAZING!) adds "Course Out"
/// volumes -> routes.bin (MN9O v2: fast count, difficult count; fast: FastRouteID, SecondsToClear, start box, finish
/// box, start MaxTriggerCount, finish MaxTriggerCount; difficult: DifficultRouteID, course-out count, start, finish
/// and four course-out boxes, their six MaxTriggerCounts).
pub(super) fn write_routes(ex: &Exporter, persistent: &str) -> Result<Vec<u8>, String> {
    let mut routes: Vec<(i32, f64, RouteTouch, RouteTouch)> = Vec::new();
    let mut difficult: Vec<(i32, Vec<RouteTouch>)> = Vec::new();
    for name in ex.level_packages(persistent)? {
        let pkg = ex.res.package(&name)?;
        let timers: Vec<i32> = pkg
            .exports
            .iter()
            .enumerate()
            .filter(|(_, e)| {
                let class = pkg.class_of(e);
                class == "SeqAct_FastRouteTimer" || class == "SeqAct_DifficultRoute"
            })
            .map(|(o, _)| o as i32 + 1)
            .collect();
        if timers.is_empty() {
            continue;
        }
        let mut touches: std::collections::HashMap<(i32, i32), Vec<RouteTouch>> =
            std::collections::HashMap::new();
        for (offset, e) in pkg.exports.iter().enumerate() {
            let class = pkg.class_of(e);
            if !(class.starts_with("Seq") || class.starts_with("MN9Seq"))
                || class.starts_with("SeqVar")
            {
                continue;
            }
            let source = offset as i32 + 1;
            let props = pkg.read_object(source)?.0;
            for link in links(&pkg, props.raw("OutputLinks")) {
                for target in links(&pkg, link.raw("Links")) {
                    let op = object_value(&target, "LinkedOp");
                    if !timers.contains(&op) {
                        continue;
                    }
                    let input = target.number("InputLinkIdx").unwrap_or(0.0) as i32;
                    let originator = object_value(&props, "Originator");
                    if class != "SeqEvent_Touch" || originator <= 0 {
                        return Err(format!("{name}: route timer driven by {class}"));
                    }
                    let volume = pkg.read_object(originator)?.0;
                    let (c, h) = ex
                        .brush_box(&pkg, &volume)?
                        .ok_or_else(|| format!("{name}: route touch without a brush"))?;
                    let count = props.number("MaxTriggerCount").unwrap_or(1.0) as i32;
                    touches
                        .entry((op, input))
                        .or_default()
                        .push(([c[1] - h[1], c[2] - h[2], c[1] + h[1], c[2] + h[2]], count));
                }
            }
        }
        for timer in timers {
            let props = pkg.read_object(timer)?.0;
            if pkg.class_of(pkg.export(timer)) == "SeqAct_DifficultRoute" {
                let get = |input: i32| touches.get(&(timer, input)).cloned().unwrap_or_default();
                let (start, finish, outs) = (get(0), get(1), get(2));
                if start.len() != 1 || finish.len() != 1 || outs.len() > 4 {
                    return Err(format!(
                        "{name}: difficult route with {}/{}/{} touches",
                        start.len(),
                        finish.len(),
                        outs.len()
                    ));
                }
                let mut volumes = vec![start[0], finish[0]];
                volumes.extend(outs);
                difficult.push((
                    props.number("DifficultRouteID").unwrap_or(0.0) as i32,
                    volumes,
                ));
                continue;
            }
            let mut seconds = props.number("SecondsToClear").unwrap_or(20.0);
            for link in links(&pkg, props.raw("VariableLinks")) {
                if name_value(&link, "PropertyName").as_deref() != Some("SecondsToClear") {
                    continue;
                }
                for variable in int_array(link.raw("LinkedVariables").unwrap_or(&[])) {
                    seconds = pkg
                        .read_object(variable)?
                        .0
                        .number("FloatValue")
                        .unwrap_or(0.0);
                }
            }
            let one = |input: i32| -> Result<RouteTouch, String> {
                match touches.get(&(timer, input)).map(Vec::as_slice) {
                    Some([touch]) => Ok(*touch),
                    other => Err(format!(
                        "{name}: route timer input {input} has {} touches",
                        other.map_or(0, <[RouteTouch]>::len)
                    )),
                }
            };
            routes.push((
                props.number("FastRouteID").unwrap_or(0.0) as i32,
                seconds,
                one(0)?,
                one(1)?,
            ));
        }
    }
    routes.sort_by(|a, b| a.0.cmp(&b.0).then(a.1.total_cmp(&b.1)));
    difficult.sort_by_key(|route| route.0);
    let mut out = b"MN9O".to_vec();
    put(&mut out, &2u32.to_le_bytes());
    put(&mut out, &(routes.len() as u32).to_le_bytes());
    put(&mut out, &(difficult.len() as u32).to_le_bytes());
    for (id, seconds, start, finish) in routes {
        put(&mut out, &id.to_le_bytes());
        put(&mut out, &(seconds as f32).to_le_bytes());
        for v in start.0.iter().chain(&finish.0) {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
        put(&mut out, &start.1.to_le_bytes());
        put(&mut out, &finish.1.to_le_bytes());
    }
    for (id, volumes) in difficult {
        put(&mut out, &id.to_le_bytes());
        put(&mut out, &(volumes.len() as i32 - 2).to_le_bytes());
        for k in 0..6 {
            for v in volumes.get(k).map_or([0.0; 4], |volume| volume.0) {
                put(&mut out, &(v as f32).to_le_bytes());
            }
        }
        for k in 0..6 {
            put(
                &mut out,
                &volumes.get(k).map_or(0, |volume| volume.1).to_le_bytes(),
            );
        }
    }
    Ok(out)
}

fn write_camera(ex: &Exporter, persistent: &str) -> Result<Vec<u8>, String> {
    type Zone = (
        f64,
        f64,
        f64,
        f64,
        i32,
        i32,
        f64,
        [f64; 4],
        [f64; 4],
        [i32; 2],
        [f64; 2],
    );
    let framing = true;
    let mut zones: Vec<Zone> = Vec::new();
    let classes: &[&str] = if persistent == "Map13_HighWay_Persistent00" {
        &["MN9CameraLimits", "MN9DynamicCameraLimits"]
    } else {
        &["MN9CameraLimits"]
    };
    for actor in ex.actors(&ex.level_packages(persistent)?, classes)? {
        let props = &actor.props;
        let Some((center, extent)) = ex.brush_box(&actor.package, props)? else {
            continue;
        };
        if truthy(props, "Rotation") {
            continue;
        }
        // MN9CameraLimits.GetLimitBox: the bounds of the referenced CameraLimits actor if set, else its own.
        let linked = object_value(props, "CameraLimits");
        let (lc, le) = if linked > 0 && framing {
            ex.brush_box(&actor.package, &actor.package.read_object(linked)?.0)?
                .unwrap_or((center, extent))
        } else {
            (center, extent)
        };
        let limit = [lc[1] - le[1], lc[2] - le[2], lc[1] + le[1], lc[2] + le[2]];
        let (y, z, hy, hz) = (center[1], center[2], extent[1], extent[2]);
        let flags = i32::from(truthy(props, "bLimitLeft"))
            | if truthy(props, "bLimitRight") { 2 } else { 0 }
            | if props.get("bLimitBottom").is_none() || truthy(props, "bLimitBottom") {
                4
            } else {
                0
            }
            | if truthy(props, "bLimitTop") { 8 } else { 0 };
        let is_factory_laser_shaft = persistent == "Map14_Factory_Persistent00"
            && actor.package.full_path(actor.index).rsplit('.').next() == Some("MN9CameraLimits_25");
        let event_flags = if persistent == "Map13_HighWay_Persistent00" {
            match actor.package.full_path(actor.index).rsplit('.').next() {
                Some("MN9CameraLimits_6") => 64,
                Some("MN9CameraLimits_14") => 128,
                Some("MN9DynamicCameraLimits_0") => 256,
                _ => 0,
            }
        } else if persistent == "Map14_Factory_Persistent00" {
            // BossRoomBeforeCameraDelete (Bs12's start scene) destroys MN9CameraLimits_0.
            match actor.package.full_path(actor.index).rsplit('.').next() {
                Some("MN9CameraLimits_0") => 1024,
                _ => 0,
            }
        } else {
            0
        };
        // UpdateLimits measures the view at the volume's near face (GetLimitBox().Min.X).
        let offset = fixed_value(props, "CameraExtraOffset").unwrap_or(vec![0.0; 3]);
        let pitch = fixed_value(props, "CameraExtraRotation").map_or(0.0, |r| r[0]);
        let view = [
            offset[0],
            offset[2],
            pitch * std::f64::consts::TAU / 65536.0,
            lc[0] - le[0],
        ];
        // ECameraTooTallPriority NoneZ/Center/Bottom/Top (default Bottom), EForceZoom Dont/Vertical/Horizontal.
        let too_tall =
            match enum_tail(props, "CameraTooTallPriority", "Cam_LimitPriorityBottom").as_str() {
                "LimitPriorityNoneZ" => 0,
                "LimitPriorityCenter" => 1,
                "LimitPriorityTop" => 3,
                _ => 2,
            };
        let force_zoom = match enum_tail(props, "ForceZoom", "Cam_DontForceZoom").as_str() {
            "ForceVerticalZoom" => 1,
            "ForceHorizontalZoom" => 2,
            _ => 0,
        };
        let mode = if framing {
            [too_tall, force_zoom]
        } else {
            [0, 0]
        };
        // Default__MN9CameraLimits: ZoomSpeed 1.5, RotationSpeed 1.
        let speeds = [
            props.number("ZoomSpeed").unwrap_or(1.5),
            props.number("RotationSpeed").unwrap_or(1.0),
        ];
        zones.push((
            y - hy,
            z - hz,
            y + hy,
            z + hz,
            flags
                | event_flags
                | if (event_flags == 256 || persistent == "Map15_COLO_Persistent00" || is_factory_laser_shaft)
                    && enum_tail(props, "CameraTooWidePriority", "Cam_LimitPriorityNoneY").ends_with("LimitPriorityMiddle") {
                    512
                } else {
                    0
                }
                | if framing { 16 } else { 0 }
                // bFallbackToLowerPriority (class default true); Water Works only so far.
                | if persistent == "Map05_WWB_Persistent00" || event_flags == 256 { 32 } else { 0 },
            props.number("Priority").unwrap_or(0.0) as i32,
            props.number("MoveSpeed").unwrap_or(4.0),
            if framing { view } else { [0.0; 4] },
            limit,
            mode,
            speeds,
        ));
    }
    zones.sort_by(|a, b| {
        a.0.total_cmp(&b.0)
            .then(a.1.total_cmp(&b.1))
            .then(a.2.total_cmp(&b.2))
            .then(a.3.total_cmp(&b.3))
            .then(a.4.cmp(&b.4))
            .then(a.5.cmp(&b.5))
            .then(a.6.total_cmp(&b.6))
    });
    let mut out = b"MN9Z".to_vec();
    put(&mut out, &4u32.to_le_bytes());
    put(&mut out, &(zones.len() as u32).to_le_bytes());
    for z in zones {
        for v in [z.0, z.1, z.2, z.3] {
            put(&mut out, &(v as f32).to_le_bytes());
        }
        put(&mut out, &z.4.to_le_bytes());
        put(&mut out, &z.5.to_le_bytes());
        put(&mut out, &(z.6 as f32).to_le_bytes());
        for v in z.7.iter().chain(&z.8) {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
        for v in z.9 {
            put(&mut out, &v.to_le_bytes());
        }
        for v in z.10 {
            put(&mut out, &(v as f32).to_le_bytes());
        }
    }
    Ok(out)
}

fn enum_tail(props: &Props, key: &str, default: &str) -> String {
    let value = name_value(props, key).unwrap_or(default.to_owned());
    value.rsplit('_').next().unwrap_or("").to_owned()
}

pub(crate) fn enemy_class_known(class: &str) -> bool {
    ENEMY_TYPES.iter().any(|(c, _)| *c == class)
}

/// A placed (or Kismet-spawned) enemy's enemies.bin fields from its class, archetype path and the merged
/// archetype chain properties: kind name, facing, flags (bit 0 bDontMove, bits 8+ per class), p0, p1.
pub(crate) fn enemy_params(
    ex: &Exporter,
    pkg: &Package,
    props: &Props,
    inherited: &Props,
    class: &str,
    archetype: &str,
) -> Result<(&'static str, i32, u32, f64, f64), String> {
    let inherited = inherited.clone();
    let mut flags = u32::from(truthy(&inherited, "bDontMove"));
    if name_value(&inherited, "SpawnType").as_deref() == Some("ZK09_SpawnTypeUnder") {
        flags |= 2;
    }
    let facing: i32 = match class {
        "MN9Zk04Pawn" => {
            if inherited.number("StartDirH").unwrap_or(0.0) == 0.0 {
                1
            } else {
                -1
            }
        }
        "MN9Zk03Pawn" => {
            if name_value(&inherited, "StartDirH").as_deref() == Some("ZK03_SDH_RIGHT") {
                1
            } else {
                -1
            }
        }
        "MN9Zk25Pawn" => {
            if name_value(&inherited, "StartDirH").as_deref() == Some("ZK25_SDH_RIGHT") {
                1
            } else {
                -1
            }
        }
        "MN9Zk07Pawn" => {
            if name_value(&inherited, "StartDirH").as_deref() == Some("ZK07_SDH_RIGHT") {
                1
            } else {
                -1
            }
        }
        // MN9Zk33Pawn / MN9Zk01Pawn.PostBeginPlay: SetFaceLR(StartDirection).
        "MN9Zk33Pawn" | "MN9Zk01Pawn" => {
            if truthy(&inherited, "StartDirection") {
                1
            } else {
                -1
            }
        }
        // MN9Zk23Pawn.PostBeginPlay: SetFaceLR(bMoveRight, true).
        "MN9Zk23Pawn" => {
            if truthy(&inherited, "bMoveRight") {
                1
            } else {
                -1
            }
        }
        // EZk20CanTurnType (FreeTurn, Left, Right): PostBeginPlay faces Left / Right, FreeTurn turns to Beck.
        "MN9Zk20Pawn" => {
            if name_value(&inherited, "CanTurnType").as_deref() == Some("ZK20_Right") {
                1
            } else {
                -1
            }
        }
        // EZk36SpawnType: PostBeginPlay SetFaceLR(SpawnType == ZK36_SpawnRight).
        "MN9Zk36Pawn" => {
            if name_value(&inherited, "SpawnType").as_deref() == Some("ZK36_SpawnRight") {
                1
            } else {
                -1
            }
        }
        _ => {
            let direction = match inherited.get("MoveDirection") {
                Some(Value::Fixed(_, v)) => v[1],
                Some(_) => inherited.number("MoveDirection").unwrap_or(-1.0).trunc(),
                None => -1.0,
            };
            if direction < 0.0 {
                -1
            } else {
                1
            }
        }
    };
    let (mut p0, mut p1) = (0.0, 0.0);
    match class {
        "MN9Zk02Pawn" => {
            let spot = match enum_tail(&inherited, "SpotType", "ZK02_Floor").as_str() {
                "Ceil" => 1,
                "WallR" => 2,
                "WallL" => 3,
                _ => 0,
            };
            let size = match enum_tail(&inherited, "SizeType", "ZK02_SizeS").as_str() {
                "SizeM" => 1,
                "SizeL" => 2,
                _ => 0,
            };
            flags |= spot << 8 | size << 10;
        }
        "MN9Zk03Pawn" => {
            let set = match name_value(&inherited, "SetType")
                .as_deref()
                .unwrap_or("ZK03_Horizon")
            {
                "ZK03_Fixed" => 0,
                "ZK03_Vertical" => 2,
                _ => 1,
            };
            flags |= set << 8;
            // Every stage's Zk03_Archetype sets MyBullet (ZK03_BulletMissile: eff_Missile, eff_Explosion); outside the
            // Oil Platform the reference is an import (negative index).
            flags |= u32::from(object_value(&inherited, "MyBullet") != 0) << 10;
            p0 = inherited.number("MoveSpeedMax").unwrap_or(300.0);
            p1 = inherited.number("MoveDistance").unwrap_or(500.0);
        }
        "MN9Zk22Pawn" => {
            let missile =
                name_value(&inherited, "WeaponType").as_deref() == Some("Zk22_Weapon_Missile");
            let rotate = inherited.get("bRotateEnabled").is_none()
                || truthy(&inherited, "bRotateEnabled");
            flags |= u32::from(missile) << 8 | u32::from(!rotate) << 9;
            let look = match name_value(&inherited, "LookDirection").as_deref() {
                Some("Left") => 1,
                Some("Right") => 2,
                Some("Front") => 3,
                Some("Back") => 4,
                _ => 0,
            };
            flags |= look << 10;
            // enemy.c update_zk22, every array at Normal (difficulty index 0, a plain key): FireCountCannon bits
            // 13..16, WaitAfterShooting in tenths of a second plus one bits 17..24 (0: the port's defaults).
            let count = inherited.number("FireCountCannon").unwrap_or(0.0).clamp(0.0, 15.0) as u32;
            let after = if missile { "MissileWaitAfterShooting" } else { "CannonWaitAfterShooting" };
            let after = inherited
                .number(after)
                .map_or(0, |t| ((t * 10.0).round() + 1.0).clamp(1.0, 255.0) as u32);
            flags |= count << 13 | after << 17;
            if missile {
                p0 = inherited.number("MissileWaitBeforeShooting").unwrap_or(1.7);
                p1 = inherited.number("FireIntervalMissile").unwrap_or(1.0);
            } else {
                p0 = inherited.number("CannonWaitBeforeShooting").unwrap_or(1.0);
            }
            // Zk22_Front fires without a wait; a zero would mean the port's default.
            p0 = p0.max(0.001);
        }
        // ZK24_RAGDOLL_START / ZK24_WEAKEN_START (enemy.h): the Ray opening inherits bWeakenStart.
        "MN9Zk24Pawn" => {
            flags |= u32::from(archetype.contains("Ragdoll")) << 8
                | u32::from(truthy(&inherited, "bWeakenStart")) << 9;
        }
        // enemy.h ZK06_DRUM.
        "MN9Zk06Pawn" => {
            flags |= u32::from(name_value(&inherited, "CarryType").as_deref() == Some("Zk06_CarryTypeDrum")) << 10;
        }
        "MN9Zk29Pawn" => {
            p0 = inherited.number("StartMoveDistance").unwrap_or(2000.0);
        }
        "MN9Zk30Pawn" => {
            // StateHoming.CheckReturn uses the world Y bounds of its placed parent volume.
            if let Some(raw) = props.raw("RespawnInformation") {
                let parent = object_value(&props_struct(&pkg.names, raw)?, "BaseParent");
                if parent > 0 {
                    let (volume, _) = pkg.read_object(parent)?;
                    if let Some((center, half)) = ex.brush_box(pkg, &volume)? {
                        p0 = center[1] - half[1];
                        p1 = center[1] + half[1];
                    }
                }
            }
        }
        // enemy.h ZK07_NO_SHOOT (!bCanShoot, bit 9) and SearchBox Z (bits 16..); p0 MoveSpeedMax, p1 SearchBox Y
        // (0: the port's defaults).
        "MN9Zk07Pawn" => {
            flags |= u32::from(matches!(inherited.get("bCanShoot"), Some(Value::Bool(false)))) << 9;
            if let Some(search) = fixed_value(&inherited, "SearchBox") {
                flags |= (search[2].clamp(0.0, 65535.0) as u32) << 16;
                p1 = search[1];
            }
            p0 = inherited.number("MoveSpeedMax").unwrap_or(0.0);
        }
        "MN9Zk17Pawn" => {
            // EZk17FirstAngle (Right, Up, Left, Down) and EZk17TurnType (Clockwise, Anticlockwise).
            let first = match enum_tail(&inherited, "FirstAngle", "Zk17_FirstAngleUp").as_str()
            {
                "FirstAngleRight" => 0,
                "FirstAngleLeft" => 2,
                "FirstAngleDown" => 3,
                _ => 1,
            };
            let anticlockwise =
                name_value(&inherited, "TurnType").as_deref() == Some("Zk17_Anticlockwise");
            flags |= first << 8 | u32::from(anticlockwise) << 10;
            p0 = inherited.number("Radius").unwrap_or(200.0);
        }
        // EZk16SetType (Ground, Ceil); bForceBattleType: a forced battle room's sleeping decor robot.
        "MN9Zk16Pawn" => {
            let ceil = enum_tail(&inherited, "SetType", "ZK16_SetTypeGround") == "SetTypeCeil";
            flags |=
                u32::from(ceil) << 8 | u32::from(truthy(&inherited, "bForceBattleType")) << 9;
            // enemy.c update_zk16: CheckPlayerHeight, MaxTraceDistanceTackle (0: the port's defaults).
            p0 = inherited.number("CheckPlayerHeight").unwrap_or(0.0);
            p1 = inherited
                .number("MaxTraceDistanceTackle")
                .or_else(|| inherited.number("MaxTraceDistanceTackle[0]"))
                .unwrap_or(0.0);
        }
        // enemy.c update_zk08: WildyMoveSpeedMax, CheckPlayerDistanceForWildy (0: the port's defaults).
        "MN9Zk08Pawn" => {
            p0 = inherited.number("WildyMoveSpeedMax").unwrap_or(0.0);
            p1 = inherited.number("CheckPlayerDistanceForWildy").unwrap_or(0.0);
        }
        // EZk25SetType: HangCeilling (snaps under the ceiling) or HangGimmic (stays where placed).
        "MN9Zk25Pawn" => {
            flags |= u32::from(
                name_value(&inherited, "SetType").as_deref() == Some("Zk25_HangGimmic"),
            ) << 8;
        }
        "MN9Zk27Pawn" => {
            flags |= u32::from(inherited.number("TriangleSide").unwrap_or(200.0) == 0.0);
        }
        "MN9Zk26Pawn" => {
            flags |= u32::from(name_value(&inherited, "AppearType").as_deref() == Some("ST_DividedLengthwise")) << 8;
            flags |= u32::from(name_value(&inherited, "StartMoveDirectionType").as_deref() == Some("SMDT_DownOrLeft")) << 9;
            flags |= u32::from(name_value(&inherited, "StartSeparateDirectionType").as_deref() == Some("SSDT_DownOrLeft")) << 10;
            p0 = inherited.number("MoveLength").unwrap_or(400.0);
            p1 = inherited.number("MaxSeparateLength").unwrap_or(330.0);
        }
        // EZk31SetType (NoMove, MoveHorizon, MoveVertical), EZk31StartMoveDirection (RightOrUp, LeftOrDown).
        "MN9Zk31Pawn" => {
            let set = match enum_tail(&inherited, "SetType", "Zk31_ST_NoMove").as_str() {
                "MoveHorizon" => 1,
                "MoveVertical" => 2,
                _ => 0,
            };
            let down = name_value(&inherited, "StartMoveDirection").as_deref()
                == Some("Zk31_SMD_LeftOrDown");
            flags |= set << 8 | u32::from(down) << 10;
        }
        // EArchetype: Positive, BigJump, NoMove, Positive_FroceBattle, BigJump_FroceBattle.
        "MN9Zk32Pawn" => {
            let set = match name_value(&inherited, "SetType").as_deref() {
                Some("AT_BigJump") => 1,
                Some("AT_NoMove") => 2,
                Some("AT_Positive_FroceBattle") => 3,
                Some("AT_BigJump_FroceBattle") => 4,
                _ => 0,
            };
            flags |= set << 8;
        }
        // MN9Zk10Pawn: FlameType bits (1 top, 2 down, 4 left, 8 right), EZk10MoveType (None, LeftRight,
        // UpDown), FlameRange segments; p0 SensingBoxRangeX, p1 RotationSpeed (0: the port's default).
        "MN9Zk10Pawn" => {
            let flame = inherited.number("FlameType").unwrap_or(15.0) as u32 & 15;
            let movement = match name_value(&inherited, "MoveType").as_deref() {
                Some("ZK10_MT_LeftRight") => 1,
                Some("ZK10_MT_UpDown") => 2,
                _ => 0,
            };
            let range = (inherited.number("FlameRange").unwrap_or(4.0) as u32).min(8);
            let fixed = matches!(
                inherited.get("bAttackRotation"),
                Some(crate::ue3::package::Value::Bool(false))
            );
            flags |= flame << 8 | movement << 12 | range << 14 | u32::from(fixed) << 18;
            p0 = inherited.number("SensingBoxRangeX").unwrap_or(1000.0);
            p1 = inherited.number("RotationSpeed").unwrap_or(0.0);
        }
        // MN9Zk11Pawn CType ZK11_GimmickType rains fireballs; p0 CAttackRainFieldSize, p1 its up limit. enemy.h
        // ZK11_SHELLS, ZK11_STAY_TENTHS, ZK11_WIDE_RAIN and ZK11_HIGH_SEARCH carry what CDifficultyParameters[0]
        // changes per archetype; the struct itself is raw and needs its own package's names.
        "MN9Zk11Pawn" => {
            let gimmick =
                name_value(&inherited, "CType").as_deref() == Some("ZK11_GimmickType");
            let (shells, stay) = match archetype.rsplit('.').next().unwrap_or("") {
                "ZK11_GimmickType" => (2, 20),
                "ZK11_GimmickType_Flame3" => (3, 20),
                _ => (0, 0),
            };
            let wide = archetype.ends_with("ZK11_Challenge20_GimmickType");
            let high = archetype.ends_with("ZK11_Challenge20_EnemyType");
            flags |= (u32::from(gimmick) | shells << 1 | stay << 4 | u32::from(wide) << 9 | u32::from(high) << 10) << 8;
            p0 = inherited.number("CAttackRainFieldSize").unwrap_or(1000.0);
            p1 = inherited
                .number("CAttackRainFireBallUpLimitOffset")
                .unwrap_or(1000.0);
        }
        // MN9Zk12Pawn SetType: FromRight 0, FromLeft 1, Fall 2, ForceBattle 3.
        "MN9Zk12Pawn" => {
            let set = name_value(&inherited, "SetType").unwrap_or_default();
            let kind = if set.contains("ForceBattle") {
                3
            } else if set.contains("Fall") {
                2
            } else if set.contains("Left") {
                1
            } else {
                0
            };
            flags |= kind << 8;
        }
        // MN9Zk32PawnBG.SelectHeadLots: HeadType.
        "MN9Zk32PawnBG" => {
            flags |= (inherited.number("HeadType").unwrap_or(0.0) as u32 & 3) << 8;
        }
        // EZk50StayType (StickStay_R/L, SWING_R/L, BackGround_A/B/C); background ones keep their
        // BackGroundZkRotator: roll in flags bits 16..31, pitch / yaw in p0 / p1 (UE units).
        "MN9Zk50Pawn" => {
            let stay = match name_value(&inherited, "Zk50StayType").as_deref() {
                Some("ZK50_StayTYPE_StickStay_L") => 1,
                Some("ZK50_StayTYPE_SWING_R") => 2,
                Some("ZK50_StayTYPE_SWING_L") => 3,
                Some("ZK50_BackGround_A") => 4,
                Some("ZK50_BackGround_B") => 5,
                Some("ZK50_BackGround_C") => 6,
                _ => 0,
            };
            flags |= stay << 8 | u32::from(archetype.contains("Short")) << 11;
            if stay >= 4 {
                if let Some(Value::Fixed(_, r)) = inherited.get("BackGroundZkRotator") {
                    p0 = r[0];
                    p1 = r[1];
                    flags |= (r[2] as i32 as u32 & 0xffff) << 16;
                }
            }
        }
        // EnemyType 0 bursts out of the background (MN9Zk51Pawn.StateOutbreak); p0 / p1 the Y extent of its
        // RespawnInformation.BaseParent MN9MoveLimitVolume.
        "MN9Zk51Pawn" => {
            let outbreak = inherited.number("EnemyType").unwrap_or(0.0) == 0.0
                && name_value(&inherited, "EnemyType").is_none_or(|n| n.ends_with('0'));
            flags |= u32::from(outbreak) << 8 | u32::from(truthy(&inherited, "OutbreakMoveInLeft")) << 9;
            if let Some(raw) = props.raw("RespawnInformation") {
                let parent = object_value(&props_struct(&pkg.names, raw)?, "BaseParent");
                if parent > 0 {
                    let (volume, _) = pkg.read_object(parent)?;
                    if let Some((center, half)) = ex.brush_box(pkg, &volume)? {
                        p0 = center[1] - half[1];
                        p1 = center[1] + half[1];
                    }
                }
            }
        }
        // EAppearType (Ground, Sewage) bit 8, EApperaDirectionType (Auto, Left, Right) bits 9..10; p0 / p1 the
        // Zk52HidingOffset.Z / JumpHeightOffset.Z.
        "MN9Zk52Pawn" => {
            let sewage = name_value(&inherited, "AppearType").as_deref() == Some("ZK52_AT_Sewage");
            let direction = match name_value(&inherited, "ApperaDirectionType").as_deref() {
                Some("ZK52_ADT_Left") => 1,
                Some("ZK52_ADT_Right") => 2,
                _ => 0,
            };
            flags |= u32::from(sewage) << 8 | direction << 9;
            p0 = fixed_value(&inherited, "Zk52HidingOffset").map_or(-100.0, |v| v[2]);
            p1 = fixed_value(&inherited, "JumpHeightOffset").map_or(600.0, |v| v[2]);
        }
        // EZk19SetType (StartUp, StartDown) bit 8; p0 the EZk19RangeType's MaxMoveRange (AutoRange: -1, from the
        // level at runtime).
        "MN9Zk19Pawn" => {
            flags |= u32::from(name_value(&inherited, "SetType").as_deref() == Some("Zk19_StartDown")) << 8;
            p0 = match name_value(&inherited, "RangeType").as_deref() {
                Some("Zk19_LongRange") => 1152.0,
                Some("Zk19_ShortRange") => 896.0,
                Some("Zk19_AutoRange") => -1.0,
                _ => 1024.0,
            };
        }
        // EZk20CanTurnType: 0 FreeTurn, 1 Left, 2 Right (bits 8..9).
        "MN9Zk20Pawn" => {
            flags |= match name_value(&inherited, "CanTurnType").as_deref() {
                Some("ZK20_Left") => 1,
                Some("ZK20_Right") => 2,
                _ => 0,
            } << 8;
        }
        // enemy.c update_zk23: TackleRange (the Oil Platform's archetype 2000), MoveRange.
        "MN9Zk23Pawn" => {
            p0 = inherited.number("TackleRange").unwrap_or(600.0);
            p1 = inherited.number("MoveRange").unwrap_or(800.0);
        }
        // EZk34SetType: MoveRight 0, MoveLeft 1 (the class default), NotMoveRight 2, NotMoveLeft 3, the boss
        // battle's faller 4 (bits 8..10); p0 MaxMoveRange.
        "MN9Zk34Pawn" => {
            let set = name_value(&inherited, "SetType").unwrap_or_default();
            flags |= match set.as_str() {
                "Zk34_MoveRight" => 0,
                "Zk34_NotMoveRight" => 2,
                "Zk34_NotMoveLeft" => 3,
                s if s.starts_with("Zk34_") && !s.ends_with("MoveLeft") => 4,
                _ => 1,
            } << 8;
            p0 = inherited.number("MaxMoveRange").unwrap_or(800.0);
        }
        // EZk36Type: ZK36_TypeForceBattle (Kismet's forced battle sentries) bit 8.
        "MN9Zk36Pawn" => {
            flags |= u32::from(name_value(&inherited, "Type").as_deref() == Some("ZK36_TypeForceBattle")) << 8;
        }
        // EZk40MoveType (HeightEight_Upper / _Downner, WidthEight_Upper / _Downner, Homing) bits 8..10,
        // Eight_widthSize / Eight_HeightSize bits 11..13 / 14..16; p0 Eight_Scale, p1 MoveSpeed_Def
        // (the Homing archetypes' step; 0: MoveSpeedRate).
        "MN9Zk40Pawn" => {
            let kind = match name_value(&inherited, "Zk40MoveType").as_deref() {
                Some("Zk40_HeightEight_Downner") => 1,
                Some("Zk40_WidthEight_Upper") => 2,
                Some("Zk40_WidthEight_Downner") => 3,
                Some(s) if s.ends_with("Homing") => 4,
                _ => 0,
            };
            let width = inherited.number("Eight_widthSize").unwrap_or(1.0) as u32 & 7;
            let height = inherited.number("Eight_HeightSize").unwrap_or(1.0) as u32 & 7;
            flags |= kind << 8 | width << 11 | height << 14;
            p0 = inherited.number("Eight_Scale").unwrap_or(200.0);
            p1 = inherited.number("MoveSpeed_Def").unwrap_or(0.0);
        }
        _ => {}
    }
    let kind = match class {
        // Zk40_Archetype.s_size / m_size / l_size: separate meshes (enemies.rs COLO_STAGE_ENEMIES)
        "MN9Zk40Pawn" if archetype.contains(".l_size.") => "zk40l",
        "MN9Zk40Pawn" if archetype.contains(".m_size.") => "zk40m",
        // Kismet-spawned only (placed ones are level.bin's LevelEnemy records).
        "MN9Zk07Pawn" => "zk07",
        "MN9Zk08Pawn" => "zk08",
        _ => ENEMY_TYPES.iter().find(|(c, _)| *c == class).unwrap().1,
    };
    Ok((kind, facing, flags, p0, p1))
}

fn write_enemies(ex: &Exporter, persistent: &str) -> Result<Vec<u8>, String> {
    write_enemies_in(ex, &ex.level_packages(persistent)?, persistent.starts_with("CH_"), &[])
}

/// The Ray DLC's layouts (Ray plays): the stage's MapNN_Ray_Enemy_* streams take the place of its MapNN_Enemy_*
/// ones (the persistent level streams one set or the other by PlayerType).
pub const RAY_LAYOUT_STAGES: [&str; 10] = ["oil", "wwb", "egp", "mine", "mib", "rt", "hiw", "wh", "factory", "colo"];
/// Their outputs (the VPK ships them all or none, with the DLC); the City's sits with its other root files.
pub const RAY_LAYOUT_FILES: [&str; 11] = [
    "stages/oil/enemies_ray.bin",
    "stages/wwb/enemies_ray.bin",
    "stages/egp/enemies_ray.bin",
    "stages/mine/enemies_ray.bin",
    "stages/mib/enemies_ray.bin",
    "stages/rt/enemies_ray.bin",
    "stages/hiw/enemies_ray.bin",
    "stages/wh/enemies_ray.bin",
    "stages/factory/enemies_ray.bin",
    "stages/colo/enemies_ray.bin",
    "enemies_ray.bin",
];

fn write_ray_enemies(ex: &Exporter, persistent: &str) -> Result<Vec<u8>, String> {
    let levels: Vec<String> = ex
        .level_packages(persistent)?
        .into_iter()
        .filter(|name| {
            let lower = name.to_ascii_lowercase();
            lower.contains("_ray_enemy") || !lower.contains("_enemy_")
        })
        .collect();
    write_enemies_in(ex, &levels, false, &[])
}

/// The City's Ray streams (Map10_Ray_Enemy_Level01..07) hold all of her enemies: they replace both the level's
/// Zk07 / Zk08 and the enemy models' MN9N tails, which come from the Map10_Enemy_* streams.
fn write_city_ray_enemies(ex: &Exporter) -> Result<Vec<u8>, String> {
    let levels: Vec<String> = ex
        .level_packages("Map10_Tutorial_Persistent00")?
        .into_iter()
        .filter(|name| name.to_ascii_lowercase().contains("_ray_enemy"))
        .collect();
    write_enemies_in(ex, &levels, false, &["MN9Zk07Pawn", "MN9Zk08Pawn"])
}

/// health: MN9Q v3, each record followed by an i32 Health override (the placed actor's or its archetype chain's,
/// class defaults excluded; 0: the class default). The challenge maps tune their enemies' Health per archetype.
/// `extra`: classes elsewhere kept in level.bin (Zk07 / Zk08).
fn write_enemies_in(ex: &Exporter, levels: &[String], health: bool, extra: &[&str]) -> Result<Vec<u8>, String> {
    let mut classes: Vec<&str> = ENEMY_TYPES.iter().map(|(c, _)| *c).collect();
    classes.extend_from_slice(extra);
    let mut out = Vec::new();
    for actor in ex.actors(levels, &classes)? {
        let pkg = &actor.package;
        let e = pkg.export(actor.index);
        let props = &actor.props;
        let Some(location) = fixed_value(props, "Location") else {
            continue;
        };
        if pkg.full_path(e.outer) != PERSISTENT_LEVEL {
            continue;
        }
        let mut inherited = Props::default();
        let mut archetype = String::new();
        let mut reference = e.archetype;
        let mut owner = pkg.clone();
        let own_health = |p: &Props| p.number("Health").or_else(|| p.number("HealthMax")).unwrap_or(0.0) as i32;
        let mut hp = own_health(props);
        while reference != 0 {
            let Some((pp, pi)) = ex.res.resolve(&owner, reference)? else {
                break;
            };
            if archetype.is_empty() {
                archetype = pp.full_path(pi);
            }
            let aprops = pp.read_object(pi)?.0;
            if hp == 0 && !pp.full_path(pi).contains("Default__") {
                hp = own_health(&aprops);
            }
            for (k, v) in aprops.0 {
                if inherited.get(&k).is_none() {
                    inherited.0.push((k, v));
                }
            }
            reference = pp.export(pi).archetype;
            owner = pp;
        }
        inherited.0.extend(props.0.iter().cloned());
        let (kind, facing, flags, p0, p1) = enemy_params(ex, pkg, props, &inherited, actor.class.as_str(), &archetype)?;
        out.push((kind, location, facing, flags, p0, p1, hp));
    }
    out.sort_by(|a, b| a.1[1].total_cmp(&b.1[1]));
    let mut bytes = b"MN9Q".to_vec();
    put(&mut bytes, &(if health { 3u32 } else { 2 }).to_le_bytes());
    put(&mut bytes, &(out.len() as u32).to_le_bytes());
    for (kind, location, facing, flags, p0, p1, hp) in out {
        put(&mut bytes, &fixed_str(kind, 9)[..8]);
        for v in &location[..3] {
            put(&mut bytes, &(*v as f32).to_le_bytes());
        }
        put(&mut bytes, &facing.to_le_bytes());
        put(&mut bytes, &flags.to_le_bytes());
        put(&mut bytes, &(p0 as f32).to_le_bytes());
        put(&mut bytes, &(p1 as f32).to_le_bytes());
        if health {
            put(&mut bytes, &hp.to_le_bytes());
        }
    }
    Ok(bytes)
}

fn write_floors(ex: &Exporter, persistent: &str) -> Result<Vec<u8>, String> {
    let defaults = ex.res.package("MN9Game")?;
    let props = defaults
        .read_object(
            defaults
                .lookup("Default__MN9MoveFloorVolume")
                .ok_or("MN9MoveFloorVolume defaults")?,
        )?
        .0;
    let mut floors = Vec::new();
    for actor in ex.actors(&ex.level_packages(persistent)?, &["MN9MoveFloorVolume"])? {
        let pkg = &actor.package;
        if pkg.full_path(pkg.export(actor.index).outer) != PERSISTENT_LEVEL {
            continue;
        }
        let Some((center, extent)) = ex.brush_box(pkg, &actor.props)? else {
            continue;
        };
        // The Robot Factory's boss-room assembly line belt (x 3456) is background.
        if center[0].abs() > 1000.0 {
            continue;
        }
        let level_name = name_value(&actor.props, "MoveSpeedLevel").unwrap_or("MFSL_Level0".into());
        // EMoveFloorSpeedLevel: MFSL_Level0..N, MFSL_Stop (the Robot Factory's halted belt) moves nothing.
        let stopped = level_name == "MFSL_Stop";
        let level: i32 = if stopped {
            0
        } else {
            level_name
                .rsplit("Level")
                .next()
                .unwrap_or("0")
                .parse()
                .map_err(|_| "bad level")?
        };
        let key = if level == 0 {
            "MoveSpeedTbl".to_owned()
        } else {
            format!("MoveSpeedTbl[{level}]")
        };
        let speed = if stopped { 0.0 } else { props.number(&key).unwrap_or(0.0) };
        let direction = fixed_value(&actor.props, "MoveDir")
            .or_else(|| fixed_value(&props, "MoveDir"))
            .ok_or("no MoveDir")?;
        let yaw = direction[1];
        floors.push([
            center[1] - extent[1],
            center[2] - extent[2],
            center[1] + extent[1],
            center[2] + extent[2],
            (yaw * std::f64::consts::TAU / 65536.0).sin() * speed,
        ]);
    }
    let mut out = b"MN9V".to_vec();
    put(&mut out, &1u32.to_le_bytes());
    put(&mut out, &(floors.len() as u32).to_le_bytes());
    for floor in floors {
        for v in floor {
            put(&mut out, &(v as f32).to_le_bytes());
        }
    }
    Ok(out)
}

fn write_military_conveyors(ex: &Exporter, persistent: &str) -> Result<Vec<u8>, String> {
    let pkg = ex.res.package(persistent)?;
    let kinds = crate_archetypes(ex, persistent)?;
    let mut ops = Vec::new();
    for (offset, entry) in pkg.exports.iter().enumerate() {
        let class = pkg.class_of(entry);
        if class.starts_with("SeqVar_") || matches!(class, "SeqAct_ActorFactory" | "SeqAct_Delay" |
            "SeqCond_CompareBool" | "SeqCond_CompareInt" | "SeqAct_SetBool" | "SeqEvent_Touch") {
            let index = offset as i32 + 1;
            ops.push((index, class.to_owned(), pkg.read_object(index)?.0));
        }
    }
    let variables = |props: &Props, desc: &str| -> Vec<i32> {
        links(&pkg, props.raw("VariableLinks")).into_iter()
            .filter(|link| name_value(link, "LinkDesc").as_deref() == Some(desc))
            .flat_map(|link| int_array(link.raw("LinkedVariables").unwrap_or(&[]))).collect()
    };
    let resolve = |index: i32| -> Result<(i32, Props), String> {
        let props = pkg.read_object(index)?.0;
        if let Some(name) = name_value(&props, "FindVarName") {
            let (index, _, props) = ops.iter().find(|(_, _, props)|
                name_value(props, "VarName").as_deref() == Some(name.as_str()))
                .ok_or_else(|| format!("Military conveyor: missing named variable {name}"))?;
            Ok((*index, props.clone()))
        } else {
            Ok((index, props))
        }
    };
    let mut records = Vec::new();
    for (index, class, props) in &ops {
        if class != "SeqAct_ActorFactory" || !pkg.full_path(*index).contains(".GenerateContainer") { continue; }
        let parent = object_value(props, "ParentSequence");
        let child = |class: &str| -> Result<&Props, String> {
            ops.iter().find(|(_, c, p)| c == class && object_value(p, "ParentSequence") == parent)
                .map(|(_, _, p)| p).ok_or_else(|| format!("Military conveyor: missing {class}"))
        };
        let value = |props: &Props, link: &str| -> Result<(i32, Props), String> {
            resolve(*variables(props, link).first().ok_or_else(|| format!("Military conveyor: missing {link}"))?)
        };
        let spawn = value(props, "Spawn Point")?.1;
        let point = object_value(&spawn, "ObjValue");
        let position = fixed_value(&pkg.read_object(point)?.0, "Location")
            .ok_or("Military conveyor: spawn note without Location")?;
        let factory = pkg.read_object(object_value(props, "Factory"))?.0;
        let archetype = pkg.object_name(object_value(&factory, "ArchetypeActor"));
        let kind = kinds.iter().position(|k| k.rsplit('.').next() == Some(archetype))
            .ok_or_else(|| format!("Military conveyor: unexported crate {archetype}"))?;
        let interval = value(child("SeqAct_Delay")?, "Duration")?.1.number("FloatValue")
            .ok_or("Military conveyor: delay without FloatValue")?;
        let limit = value(child("SeqCond_CompareInt")?, "B")?.1.number("IntValue")
            .ok_or("Military conveyor: limit without IntValue")?;
        if !interval.is_finite() || interval <= 0.0 || !(1.0..=128.0).contains(&limit) || limit.fract() != 0.0 {
            return Err("Military conveyor: invalid delay or live-object limit".into());
        }
        let area = value(child("SeqCond_CompareBool")?, "Bool")?.0;
        let setter = ops.iter().find(|(_, c, p)| c == "SeqAct_SetBool" &&
            matches!(p.get("DefaultValue"), Some(Value::Bool(true))) && variables(p, "Target").contains(&area))
            .ok_or("Military conveyor: missing area flag setter")?.0;
        let event = ops.iter().find(|(_, c, p)| c == "SeqEvent_Touch" &&
            links(&pkg, p.raw("OutputLinks")).iter().any(|link|
                name_value(link, "LinkDesc").as_deref() == Some("Touched") &&
                links(&pkg, link.raw("Links")).iter().any(|l| object_value(l, "LinkedOp") == setter)))
            .ok_or("Military conveyor: missing area touch event")?;
        let trigger = pkg.read_object(object_value(&event.2, "Originator"))?.0;
        let (center, extent) = ex.brush_box(&pkg, &trigger)?.ok_or("Military conveyor: area without bounds")?;
        let mut record = Vec::new();
        for value in position.into_iter().chain([
            center[1] - extent[1], center[2] - extent[2], center[1] + extent[1], center[2] + extent[2], interval,
        ]) {
            put(&mut record, &(value as f32).to_le_bytes());
        }
        put(&mut record, &(limit as u32).to_le_bytes());
        put(&mut record, &(kind as u32).to_le_bytes());
        records.push(record);
    }
    if records.len() != 9 { return Err(format!("Military conveyor: expected 9 generators, got {}", records.len())); }
    let mut out = b"MN9J".to_vec();
    put(&mut out, &1u32.to_le_bytes());
    put(&mut out, &(records.len() as u32).to_le_bytes());
    for record in records { put(&mut out, &record); }
    Ok(out)
}

fn crate_archetypes(ex: &Exporter, persistent: &str) -> Result<Vec<String>, String> {
    let mut counts: Vec<(String, usize)> = Vec::new();
    for actor in ex.actors(&ex.level_packages(persistent)?, &["MN9Gm26Pawn"])? {
        let e = actor.package.export(actor.index);
        if fixed_value(&actor.props, "Location").is_none() || e.archetype == 0 {
            continue;
        }
        let path = actor.package.full_path(e.archetype);
        let name = path
            .split_once('.')
            .map_or(path.clone(), |(_, rest)| rest.to_owned());
        match counts.iter_mut().find(|(n, _)| *n == name) {
            Some(slot) => slot.1 += 1,
            None => counts.push((name, 1)),
        }
    }
    // Counter.most_common: by count, ties in first-seen order.
    counts.sort_by_key(|c| std::cmp::Reverse(c.1));
    Ok(counts
        .into_iter()
        .take(CRATE_KINDS)
        .map(|(n, _)| n)
        .collect())
}

const CRATE_FIXED: u32 = 1;
/// crate.h CRATE_SHUTTER / CRATE_TANK: MN9Gm60Pawn / MN9Gm61Pawn, CollisionCylinder boxes, BreakHp stages.
const CRATE_SHUTTER: u32 = 32;
const CRATE_TANK: u32 = 64;
/// crate.h CRATE_ENEMY: an enemy comes out when it breaks (the Prison's MN9Zk35Container).
const CRATE_ENEMY: u32 = 128;
/// crate.h CRATE_SWITCH (the Robot Factory's MN9Gm42Pawn: shots switch it on) / CRATE_PROP (drawn, no box, no hits).
const CRATE_SWITCH: u32 = 256;
const CRATE_PROP: u32 = 512;
/// crate.h CRATE_BARREL / CRATE_MINE: an MN9Gm27Pawn barrel / MN9Gm28Pawn land mine outside crates2 / crates3.
const CRATE_BARREL: u32 = 16;
const CRATE_MINE: u32 = 1024;
/// crate.h CRATE_CARRIED: an MN9Zk23Pawn's Gm26_TypeZk23 (spawned on its 'Fire' socket, thrown).
const CRATE_CARRIED: u32 = 2048;
/// MN9Gm17IceBlockPawn.bSlipFloor: no ledge grabs on these actors.
const CRATE_SLIPPERY: u32 = 4096;
const ZK23_CONTAINER: &str = "+Zk23_Archetype.Gm26_TypeZk23";

fn write_crates(
    ctx: &Context,
    persistent: &str,
    archetype: &str,
    class: &str,
    flags: u32,
) -> Result<Option<Vec<u8>>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let script = ex.res.package("MN9Game")?;
    let lookup = |path: String| {
        script
            .lookup(&path)
            .ok_or_else(|| format!("{path} not found"))
    };
    // MN9Zk21Rock extends MN9Gm24Pawn and inherits its health and mesh Translation; MN9Zk35Container's own defaults
    // carry its mesh and Health 24.
    let defaults_class = match class {
        "MN9Zk21Rock" => "MN9Gm24Pawn",
        _ => class,
    };
    let defaults = script.read_object(lookup(format!("Default__{defaults_class}"))?)?.0;
    let smc_defaults = script
        .read_object(lookup(format!("Default__{defaults_class}.MyStaticMeshComponent"))?)?
        .0;
    let gimmick = flags & (CRATE_SHUTTER | CRATE_TANK) != 0;
    let mut mesh_z = fixed_value(&smc_defaults, "Translation").map_or(0.0, |t| t[2]);
    let mut crates = Vec::new();
    let mut arch: Option<(Rc<Package>, i32)> = None;
    for actor in ex.actors(&ex.level_packages(persistent)?, &[class])? {
        let e = actor.package.export(actor.index);
        let Some(location) = fixed_value(&actor.props, "Location") else {
            continue;
        };
        if e.archetype == 0 {
            continue;
        }
        let arch_path = actor.package.full_path(e.archetype);
        let matches = match archetype.strip_suffix('*') {
            // Gm17_IceBlock*: Left / Right / Front / Back only turn the mesh. The persistent level's pile behind the
            // plane (x 448..736) is drawn separately by the first Pyrogen cameo, never registered as gameplay crates.
            Some(prefix) => arch_path.contains(prefix) && location[0].abs() < 100.0,
            None => arch_path.ends_with(archetype),
        };
        if !matches {
            continue;
        }
        crates.push([location[0] as f32, location[1] as f32, location[2] as f32]);
        if arch.is_none() {
            arch = ex.res.resolve(&actor.package, e.archetype)?;
        }
    }
    // "+Group.Archetype": a spawned-only kind (no placements), resolved in the persistent package or a sublevel.
    if let Some(path) = archetype.strip_prefix('+') {
        let mut found = None;
        for name in std::iter::once(persistent.to_owned()).chain(ex.level_packages(persistent)?) {
            let pkg = ex.res.package(&name)?;
            if let Some(index) = pkg.lookup(path) {
                found = Some((pkg, index));
                break;
            }
        }
        arch = Some(found.ok_or_else(|| format!("{path} not found"))?);
    } else if crates.is_empty() {
        return Ok(None);
    }
    let (apkg, aindex) = arch.ok_or("crate archetype unresolved")?;
    let aprops = apkg.read_object(aindex)?.0;
    let comp = apkg.read_object(object_value(&aprops, "StaticMesh"))?.0;
    let (mpkg, mesh_index) = if comp.get("StaticMesh").is_some() {
        ex.resolve_some(&apkg, object_value(&comp, "StaticMesh"))?
    } else {
        ex.resolve_some(&script, object_value(&smc_defaults, "StaticMesh"))?
    };
    let mut mesh = StaticMesh::read(&mpkg, mesh_index)?;
    if gimmick {
        // The archetype component's Translation: x / y go into the mesh, z stays mesh_z.
        if let Some(t) = fixed_value(&comp, "Translation") {
            mesh_z = t[2];
            for p in &mut mesh.positions {
                p[0] += t[0] as f32;
                p[1] += t[1] as f32;
            }
        }
        let overrides: Vec<i32> = comp
            .raw("Materials")
            .map(|raw| (0..int_at(raw, 0).max(0) as usize).map(|k| int_at(raw, 4 + k * 4)).collect())
            .unwrap_or_default();
        let mut sections = Vec::new();
        for (k, section) in mesh.sections.iter().enumerate() {
            let mat = match overrides.get(k) {
                Some(&r) if r != 0 => (apkg.clone(), r),
                _ => (mpkg.clone(), section.material),
            };
            let (diffuse, _) = ex.material(&mat.0, mat.1)?;
            sections.push((section.first, section.faces * 3, diffuse, diffuse, 0u32));
        }
        let cylinder = script.read_object(lookup(format!("Default__{class}.CollisionCylinder"))?)?.0;
        let radius = cylinder.number("CollisionRadius").unwrap_or(96.0) as f32;
        let height = cylinder.number("CollisionHeight").unwrap_or(400.0) as f32;
        let health = aprops.number("HealthMax").or_else(|| defaults.number("HealthMax")).unwrap_or(20.0) as i32;
        // BreakHp[1]: the first crack ('Break' 1); BreakHp[0] (crate.h CRATE_CRACK_HEALTH) the second.
        let half_broken = defaults.number("BreakHp[1]").unwrap_or(40.0) as i32;
        crates.sort_by(|a, b| a[1].total_cmp(&b[1]).then(a[2].total_cmp(&b[2])));
        let mut out = super::enemies::static_sections_character_dash(&mesh, &sections, &ex);
        put(&mut out, b"MN9G");
        put(&mut out, &2u32.to_le_bytes());
        put(&mut out, &(crates.len() as u32).to_le_bytes());
        for v in [radius, -height, height, mesh_z as f32] {
            put(&mut out, &v.to_le_bytes());
        }
        put(&mut out, &health.to_le_bytes());
        put(&mut out, &half_broken.to_le_bytes());
        put(&mut out, &flags.to_le_bytes());
        for location in crates {
            for v in location {
                put(&mut out, &v.to_le_bytes());
            }
        }
        return Ok(Some(out));
    }
    let override_ref = comp
        .raw("Materials")
        .filter(|r| !r.is_empty())
        .map_or(0, |raw| int_at(raw, 4));
    let mat = if override_ref != 0 {
        (apkg.clone(), override_ref)
    } else {
        (mpkg.clone(), mesh.sections[0].material)
    };
    let (normal, _) = ex.material(&mat.0, mat.1)?;
    let (hp, hi) = ex.resolve_some(&mat.0, mat.1)?;
    let mc = ex.material_chain(&hp, hi)?;
    let broken = match mc.textures.get("Broken").cloned() {
        Some((bp, bi)) => ex.diffuse_texture(&bp, bi)?,
        None => normal,
    };
    let number = |key: &str| aprops.number(key);
    let health = number("HealthMax")
        .or_else(|| number("Health"))
        .or_else(|| defaults.number("HealthMax"))
        .unwrap_or(8.0) as i32;
    let broken_health = number("BreakTexHealth")
        .or_else(|| defaults.number("BreakTexHealth"))
        .unwrap_or(8.0) as i32;
    crates.sort_by(|a, b| a[1].total_cmp(&b[1]).then(a[2].total_cmp(&b[2])));
    let mut lo = [f32::INFINITY; 3];
    let mut hi = [f32::NEG_INFINITY; 3];
    for p in &mesh.positions {
        for k in 0..3 {
            lo[k] = lo[k].min(p[k]);
            hi[k] = hi[k].max(p[k]);
        }
    }
    let mut out = static_character(&mesh, normal, broken, 0, &ex);
    put(&mut out, b"MN9G");
    put(&mut out, &(if flags == 0 { 1u32 } else { 2u32 }).to_le_bytes());
    put(&mut out, &(crates.len() as u32).to_le_bytes());
    let half_width = if hi[1] > -lo[1] { hi[1] } else { -lo[1] };
    let z = mesh_z as f32;
    for v in [half_width, lo[2] + z, hi[2] + z, z] {
        put(&mut out, &v.to_le_bytes());
    }
    put(&mut out, &health.to_le_bytes());
    put(&mut out, &broken_health.to_le_bytes());
    if flags != 0 {
        put(&mut out, &flags.to_le_bytes());
    }
    for location in crates {
        for v in location {
            put(&mut out, &v.to_le_bytes());
        }
    }
    Ok(Some(out))
}

fn stage_music(ex: &Exporter, persistent: &str) -> Result<Option<String>, String> {
    // Challenge maps play bgm_challenge from their always-loaded CH_COMMON.
    if persistent.starts_with("CH_") {
        return Ok(Some("bgm_challenge_SF.bgm_challenge.Cue_BGM_Challenge".into()));
    }
    let pkg = ex.res.package(persistent)?;
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) != "SeqAct_PlayMusicTrack" {
            continue;
        }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        let Some(raw) = props.raw("MusicTrack").filter(|r| r.len() >= 28) else {
            continue;
        };
        let reference = int_at(raw, 24);
        let path = if reference != 0 {
            pkg.full_path(reference)
        } else {
            String::new()
        };
        let lower = path.to_lowercase();
        let digits = lower
            .strip_prefix("bgm")
            .map(|rest| rest.chars().take_while(|c| c.is_ascii_digit()).count());
        if let Some(n) = digits.filter(|&n| n > 0) {
            if lower[3 + n..].starts_with('.') {
                let head = path.split('.').next().unwrap_or("");
                // The Ray DLC cooks its BGM13 into the stage's persistent package.
                if ex.res.package(&format!("{head}_SF")).is_err() {
                    return Ok(Some(format!("{persistent}.{path}")));
                }
                return Ok(Some(format!("{head}_SF.{path}")));
            }
        }
    }
    Ok(None)
}

/// {op: [(source op, output link name)]} over every sequence object of a package.
fn kismet_reverse(
    pkg: &Package,
) -> Result<std::collections::HashMap<i32, Vec<(i32, String)>>, String> {
    let mut rev: std::collections::HashMap<i32, Vec<(i32, String)>> =
        std::collections::HashMap::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        let class = pkg.class_of(e);
        if !(class.starts_with("Seq") || class.starts_with("GFx") || class.starts_with("MN9Seq"))
            || class.starts_with("SeqVar")
        {
            continue;
        }
        let i = offset as i32 + 1;
        let props = pkg.read_object(i)?.0;
        for link in links(pkg, props.raw("OutputLinks")) {
            let desc = match link.get("LinkDesc") {
                Some(Value::Str(s)) | Some(Value::Name(s)) => s.clone(),
                _ => String::new(),
            };
            for target in links(pkg, link.raw("Links")) {
                let op = object_value(&target, "LinkedOp");
                if op > 0 {
                    rev.entry(op).or_default().push((i, desc.clone()));
                }
            }
        }
    }
    Ok(rev)
}

/// (kind, after message, delay, flags, box)
type Trigger = (i32, i32, f64, i32, Option<[f64; 4]>);
/// (audio.bin cue name, alternatives)
type NamedCue = (String, Alternatives);

fn string_value(props: &Props, key: &str) -> Option<String> {
    match props.get(key)? {
        Value::Str(s) | Value::Name(s) | Value::Enum(s) => Some(s.clone()),
        _ => None,
    }
}

/// DIALOGUE_MILITARYBASE when a sequence enclosing `op` is entered only through
/// SeqAct_IsStageCleared(StageID_MilitaryBase) True outputs (Mine's SubSeq_Bs05_Help_0/1, whose touch events
/// sit inside the gated sequence).
fn military_gate(
    pkg: &Package,
    rev: &std::collections::HashMap<i32, Vec<(i32, String)>>,
    op: i32,
) -> Result<i32, String> {
    let mut outer = pkg.export(op).outer;
    while outer > 0 {
        if let Some(entries) = rev.get(&outer).filter(|e| !e.is_empty()) {
            let mut gated = true;
            for (src, desc) in entries {
                let props = pkg.read_object(*src)?.0;
                gated &= pkg.class_of(pkg.export(*src)) == "SeqAct_IsStageCleared"
                    && desc == "True"
                    && name_value(&props, "StageID").as_deref() == Some("StageID_MilitaryBase");
            }
            if gated {
                return Ok(DIALOGUE_MILITARYBASE);
            }
        }
        outer = pkg.export(outer).outer;
    }
    Ok(0)
}

fn dialogue_trigger(
    pkg: &Package,
    rev: &std::collections::HashMap<i32, Vec<(i32, String)>>,
    start: i32,
) -> Result<Option<Trigger>, String> {
    let gate = military_gate(pkg, rev, start)?;
    Ok(dialogue_trigger_inner(pkg, rev, start)?.map(|(kind, after, delay, flags, b)| (kind, after, delay, flags | gate, b)))
}

fn dialogue_trigger_inner(
    pkg: &Package,
    rev: &std::collections::HashMap<i32, Vec<(i32, String)>>,
    start: i32,
) -> Result<Option<Trigger>, String> {
    let mut todo = std::collections::VecDeque::from([(start, 0.0f64, 0i32)]);
    let mut seen = std::collections::HashSet::from([start]);
    while let Some((op, delay, flags)) = todo.pop_front() {
        for (src, desc) in rev.get(&op).map(Vec::as_slice).unwrap_or(&[]) {
            let src = *src;
            if seen.contains(&src) {
                continue;
            }
            seen.insert(src);
            let class = pkg.class_of(pkg.export(src)).to_owned();
            let props = pkg.read_object(src)?.0;
            let conditional = class == "SeqCond_CompareBool" && desc == "True";
            let mut f = flags | if conditional { DIALOGUE_CONDITIONAL } else { 0 };
            if class == "SeqAct_IsStageCleared"
                && desc == "True"
                && name_value(&props, "StageID").as_deref() == Some("StageID_MilitaryBase")
            {
                f |= DIALOGUE_MILITARYBASE;
            }
            if conditional {
                for link in links(pkg, props.raw("VariableLinks")) {
                    for variable in int_array(link.raw("LinkedVariables").unwrap_or(&[])) {
                        let value = pkg.read_object(variable)?.0;
                        let name = string_value(&value, "FindVarName")
                            .or_else(|| string_value(&value, "VarName"));
                        if name.as_deref() == Some("WaterWorksCleared") {
                            f |= DIALOGUE_WATERWORKS;
                        }
                    }
                }
            }
            if class == "GFxEvent_FSCommand" {
                let command = string_value(&props, "FSCommand").unwrap_or_default();
                if let Some(rest) = command.strip_prefix("MS") {
                    let digits: String = rest.chars().take_while(|c| c.is_ascii_digit()).collect();
                    if !digits.is_empty() && rest[digits.len()..].starts_with(" EndMessage") {
                        return Ok(Some((
                            DIALOGUE_AFTER,
                            digits.parse().unwrap(),
                            delay,
                            f,
                            None,
                        )));
                    }
                }
                if command == "EffectStart PlayerStart" {
                    return Ok(Some((
                        DIALOGUE_START,
                        -1,
                        delay + START_EFFECT_TIME,
                        f,
                        None,
                    )));
                }
                continue;
            }
            if class == "SeqEvent_SequenceActivated" {
                let parent = object_value(&props, "ParentSequence");
                if parent > 0 && !seen.contains(&parent) {
                    seen.insert(parent);
                    todo.push_back((parent, delay, f));
                }
                continue;
            }
            if (class == "SeqEvent_Touch" || class == "SeqEvent_HostPlayerTouch")
                && object_value(&props, "Originator") > 0
            {
                if kismet_reaches(pkg, src, "BossBattleStartScene")? {
                    return Ok(Some((DIALOGUE_BOSS, -1, delay, f, None)));
                }
                let b = trigger_box(pkg, object_value(&props, "Originator"))?;
                return Ok(Some((DIALOGUE_TOUCH, -1, delay, f, Some(b))));
            }
            if class == "SeqEvent_LevelLoaded" {
                return Ok(Some((DIALOGUE_START, -1, delay, f, None)));
            }
            if class == "SeqEvent_RemoteEvent"
                && name_value(&props, "EventName").as_deref() == Some("BossBattleStartScene")
            {
                return Ok(Some((DIALOGUE_BOSS, -1, delay, f, None)));
            }
            let extra = if class == "SeqAct_Delay" {
                props.number("Duration").unwrap_or(1.0)
            } else {
                0.0
            };
            todo.push_back((src, delay + extra, f));
        }
    }
    Ok(None)
}

fn voice_cue(
    audio: &mut AudioExporter,
    apkg: &Package,
    reference: i32,
) -> Result<Option<Alternatives>, String> {
    let path = apkg.full_path(reference);
    let stem = apkg.name().to_owned();
    for owner in [stem.clone(), format!("{stem}_LOC_INT")] {
        match audio.cue(&[format!("{owner}.{path}")]) {
            Ok(alternatives) => return Ok(Some(alternatives)),
            Err(error) if error.contains("not found") => continue,
            Err(error) => return Err(error),
        }
    }
    Ok(None)
}

fn write_dialogue(
    ex: &Exporter,
    audio: &mut AudioExporter,
    persistent: &str,
) -> Result<(Vec<u8>, Vec<NamedCue>), String> {
    let mut found: std::collections::BTreeMap<i32, (Trigger, Rc<Package>, i32)> =
        std::collections::BTreeMap::new();
    for name in ex.level_packages(persistent)? {
        let pkg = ex.res.package(&name)?;
        let actions: Vec<i32> = pkg
            .exports
            .iter()
            .enumerate()
            .filter(|(_, e)| pkg.class_of(e) == "GFxAction_OpenMovieArchetype")
            .map(|(o, _)| o as i32 + 1)
            .collect();
        let mut rev = None;
        for i in actions {
            let props = pkg.read_object(i)?.0;
            let reference = object_value(&props, "MoviePlayerArchetype");
            if reference == 0 {
                continue;
            }
            let full = pkg.full_path(reference);
            let Some(tail) = full.rsplit_once(".MS").map(|(_, t)| t) else {
                continue;
            };
            if tail.is_empty() || !tail.chars().all(|c| c.is_ascii_digit()) {
                continue;
            }
            let msg: i32 = tail.parse().unwrap();
            if found.contains_key(&msg) {
                continue;
            }
            if rev.is_none() {
                rev = Some(kismet_reverse(&pkg)?);
            }
            let mut trigger = dialogue_trigger(&pkg, rev.as_ref().unwrap(), i)?;
            if persistent == "Map13_HighWay_Persistent00" && msg == 14 {
                trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None));
            }
            if persistent == "Map13_HighWay_Persistent00" && msg == 13 {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            if trigger.is_none() && persistent == "Map04_MiB_Persistent00" && msg == 11 {
                trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None));
            }
            // SubSeq_ForcedBattle opens MS0010 after the battle-start delays and MS0011 from GenerateEnemy.Out.
            if persistent == "Map11_OIL_Persistent00" && matches!(msg, 10 | 11) {
                trigger = Some((DIALOGUE_SCRIPTED, -1, if msg == 10 { 3.5 } else { 0.0 }, 0, None));
            }
            // Map11_OIL12_13 polls Pyrogen's ExModeFlag (CheckTurnHellfire) for MS0021, MS0022 follows it;
            // Map05_WWB12 polls Cryosphere's (the breath at half health) for MS0013.
            if persistent == "Map11_OIL_Persistent00" && msg == 21 {
                trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None));
            }
            if persistent == "Map11_OIL_Persistent00" && msg == 22 {
                trigger = Some((DIALOGUE_AFTER, 21, 0.0, 0, None));
            }
            // Map11_OIL12_13's SubSeq_BossBattleStartScene: MS0019 once MS0018 has closed (SeqVar_Bool_7, set by its
            // EndMessage, is a wait loop rather than a story flag); MS0020 with the card (src/arena_boss.h).
            if persistent == "Map11_OIL_Persistent00" && msg == 19 {
                trigger = Some((DIALOGUE_AFTER, 18, 0.0, 0, None));
            }
            if persistent == "Map11_OIL_Persistent00" && msg == 20 {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            // The card's message: SubSeq_BossBattleStartScene opens it with ShowBossBackground once the card camera's
            // CamInterp completes (src/arena_boss.h arena_boss_card), not after the message before it.
            let card_message = match persistent {
                "Map04_MiB_Persistent00" => 10,
                "Map05_WWB_Persistent00" => 12,
                "Map06_EGP_Persistent00" => 9,
                "Map12_WH_Persistent00" => 15,
                "Map16_RayStage_Persistent00" => 7,
                _ => -1,
            };
            if msg == card_message {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            if persistent == "Map05_WWB_Persistent00" && msg == 13 {
                trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None));
            }
            // Trigger_0 and InterpData_12 open these from src/wwb_tackle.h (which owns the Oil Platform/restart gate).
            if persistent == "Map05_WWB_Persistent00" && matches!(msg, 5 | 6) {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            // Trigger_1 (Oil Platform cleared) opens MS0008 from src/wwb_pyrogen.h; its EndMessage opens MS0009.
            if persistent == "Map05_WWB_Persistent00" && msg == 8 {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            if persistent == "Map05_WWB_Persistent00" && msg == 9 {
                trigger = Some((DIALOGUE_AFTER, 8, 0.0, 0, None));
            }
            // Map06_EGP13 polls Dynatron's ExModeFlag (its barrier move) for MS0010.
            if persistent == "Map06_EGP_Persistent00" && msg == 10 {
                trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None));
            }
            // The Power Plant's forced battle rooms open these during their demo (src/power_plant.h), Brandish's
            // cameo (Highway cleared) the others (src/power_plant_cameo.h).
            if persistent == "Map06_EGP_Persistent00" && [1, 2, 3, 4, 6].contains(&msg) {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            // Map12_WH08 polls Countershade's ExModeFlag after absorption recovery (src/arena_boss.h).
            if persistent == super::capitol::PERSISTENT && msg == 16 {
                trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None));
            }
            // Countershade's hunt through the Capitol's rooms (src/capitol.h).
            if persistent == super::capitol::PERSISTENT
                && (1..=12).contains(&msg)
                && !matches!(trigger, Some((DIALOGUE_AFTER, ..)))
            {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            // The middle-boss hook ride and the demo after it (src/radio_event.h) open these.
            if persistent == "Map09_RT_Persistent00" && (5..=12).contains(&msg) {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            // Map09_RAT12's SubSeq_BossBattleStartScene (src/boss_bs06.h bs06_intro_dialogue): MS0013 at TVEffWait,
            // MS0014 once Aviator's appearance sets BossNotifyState 2, MS0016 with the card; MS0015 follows MS0014.
            // MS0017 waits for ExModeFlag (the first Sweep).
            if persistent == "Map09_RT_Persistent00" && [13, 14, 16].contains(&msg) {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            if persistent == "Map09_RT_Persistent00" && msg == 17 {
                trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None));
            }
            // Seismic's runtime sequence (arena_boss.h) drives MS0017..21 directly, overriding these exported
            // delays and follow-ups for compatibility with existing dialogue.bin files. MS0022 polls ExModeFlag.
            // Battalion's help (MS0009..MS0011 in SubSeq_Bs05_Help_0, MS0014..MS0016 in SubSeq_Bs05_Help_1) is
            // opened by src/mine_battalion.h; their CompareBools are the Kismet's wait loops, only the Military Base
            // gate stays.
            if persistent == "Map07_Mine_Persistent00" {
                let gate = trigger.map_or(0, |t| t.3 & DIALOGUE_MILITARYBASE);
                match msg {
                    9..=11 | 14..=16 => trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, gate, None)),
                    17 => trigger = Some((DIALOGUE_BOSS, -1, 6.8, 0, None)),
                    20 => trigger = Some((DIALOGUE_AFTER, 18, 3.6, 0, None)),
                    21 => trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None)),
                    22 => trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None)),
                    _ => {}
                }
            }
            // Map08_CallStage_Persistent00: SubSeq_StartDemo (MS0000/MS0001), SubSeq_CallPathDemo (MS0002/MS0003) and
            // SubSeq_ForcedBattle / ForcedBattleAfterDemo0 (MS0004..MS0014) open their messages from src/prison_sanda.h.
            // Map08_CallStage06b: MS0015 when K9's fight starts (BossNotifyState 7, src/boss_bs11.h), MS0016 after it.
            if persistent == "Map08_CallStage_Persistent00" {
                match msg {
                    0..=14 => trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None)),
                    15 => trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None)),
                    16 => trigger = Some((DIALOGUE_AFTER, 15, 0.0, 0, None)),
                    _ => {}
                }
            }
            if persistent == "Map15_COLO_Persistent00" {
                // The bite opens 10, BattlePose opens the card's 13, and FinalDemo has its own cues.
                // 2ndBossBattle opens 14 after EndAppearing; its EndMessage opens 15.
                match msg {
                    0..=2 | 9 | 10 | 13 | 14 | 16..=18 => {
                        trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None))
                    }
                    11 | 12 | 15 => trigger = Some((DIALOGUE_AFTER, msg - 1, 0.0, 0, None)),
                    _ => {}
                }
            }
            if persistent == "Map11_OIL_Persistent00" && matches!(msg, 1..=3 | 14..=15) {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            if persistent == RAY_STAGE.1 && matches!(msg, 10 | 11) {
                trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None));
            }
            // SubSeq_BossExMessage polls ExModeFlag for Beck in the final encounter.
            if persistent == RAY_STAGE.1 && msg == 12 {
                trigger = Some((DIALOGUE_COMBAT, -1, 0.0, 0, None));
            }
            // Map14_Factory_page10 BossBattleDemo_Begin (src/factory_bs12.h): MS0018 once Bs12's guardian has landed
            // (BossNotifyState 2), MS0019 after it; BossBattleDemo_End's MS0020 after the result. Demo_3's Sequence_24
            // (src/factory.h): MS0009 at Interp_9's Finish, MS0010 after the zoom, MS0011 at Game Restart, MS0012
            // after MS0011, MS0013 after MS0012 (the Interp_1 copies of the chain make the trace ambiguous).
            if persistent == "Map14_Factory_Persistent00" {
                match msg {
                    // Common.Start Game invokes StartDemo, which opens MS0000 on its normal mission branch.
                    0 => trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None)),
                    9..=11 | 18 | 20 => trigger = Some((DIALOGUE_SCRIPTED, -1, 0.0, 0, None)),
                    12 => trigger = Some((DIALOGUE_AFTER, 11, 0.0, 0, None)),
                    13 => trigger = Some((DIALOGUE_AFTER, 12, 0.0, 0, None)),
                    19 => trigger = Some((DIALOGUE_AFTER, 18, 0.0, 0, None)),
                    _ => {}
                }
            }
            if trigger.is_none()
                && persistent == "Map13_HighWay_Persistent00"
                && [5, 7, 8, 9].contains(&msg)
            {
                let delay = match msg {
                    7 => 2.2,
                    9 => 1.0,
                    _ => 0.0,
                };
                trigger = Some((5, -1, delay, 0, None));
            }
            let Some(trigger) = trigger else { continue };
            let (ap, ai) = ex.resolve_some(&pkg, reference)?;
            found.insert(msg, (trigger, ap, ai));
        }
        // SubSeq_PlayerDie: Beck dying in a boss battle opens SeqAct_BsWinMessage's MessageArchetype_A or _B.
        for (offset, e) in pkg.exports.iter().enumerate() {
            if pkg.class_of(e) != "SeqAct_BsWinMessage" {
                continue;
            }
            let props = pkg.read_object(offset as i32 + 1)?.0;
            for key in ["MessageArchetype_A", "MessageArchetype_B"] {
                let reference = object_value(&props, key);
                if reference == 0 {
                    continue;
                }
                let full = pkg.full_path(reference);
                let Some(Ok(msg)) = full.rsplit_once(".MS").map(|(_, t)| t.parse::<i32>()) else {
                    continue;
                };
                if found.contains_key(&msg) {
                    continue;
                }
                let (ap, ai) = ex.resolve_some(&pkg, reference)?;
                found.insert(msg, ((DIALOGUE_DEFEAT, -1, 0.0, 0, None), ap, ai));
            }
        }
    }
    // BossKillRoom's SeqAct_BsDefeatMessage opens the stage's entry of its MessageArchetype list after the kill room
    // (src/tutorial_boss.h tutorial_boss_defeat_scene, arena_boss.h).
    for (stage, path) in DEFEATED_MESSAGES {
        if persistent != stage {
            continue;
        }
        let pkg = ex.res.package("BossKillRoom")?;
        let index = pkg
            .lookup(path)
            .ok_or_else(|| format!("BossKillRoom: no {path}"))?;
        let msg: i32 = path
            .rsplit_once(".MS")
            .map_or(Ok(0), |(_, t)| t.parse())
            .map_err(|e| format!("{e}"))?;
        found.insert(
            msg,
            ((DIALOGUE_DEFEATED, -1, 0.0, 0, None), pkg.clone(), index),
        );
    }
    loop {
        let orphans: Vec<i32> = found
            .iter()
            .filter(|(k, (t, _, _))| {
                t.0 == DIALOGUE_AFTER && (!found.contains_key(&t.1) || t.1 == **k)
            })
            .map(|(k, _)| *k)
            .collect();
        if orphans.is_empty() {
            break;
        }
        for k in orphans {
            found.remove(&k);
        }
    }
    let mut pages = Vec::new();
    let mut messages = Vec::new();
    let mut cues = Vec::new();
    // Append newly ported records: SaveGame.dialogue_done uses record indices, and voice_N uses page indices.
    let appended = match persistent {
        "Map05_WWB_Persistent00" => Some(6),
        super::capitol::PERSISTENT => Some(16),
        _ => None,
    }
    .and_then(|id| found.remove_entry(&id));
    for (msg, (trigger, apkg, aindex)) in found
        .iter()
        .chain(appended.iter().map(|(id, entry)| (id, entry)))
    {
        let first = pages.len();
        let props = apkg.read_object(*aindex)?.0;
        for page in links(apkg, props.raw("TMDA")) {
            let mut cue = String::new();
            let voice = object_value(&page, "Voice");
            if voice != 0 {
                if let Some(alternatives) = voice_cue(audio, apkg, voice)? {
                    cue = format!("voice_{}", pages.len());
                    cues.push((cue.clone(), alternatives));
                }
            }
            let chara_type: i32 = match name_value(&page, "CharaType").as_deref() {
                Some("ECharaType_Player") => 0,
                Some("ECharaType_NPC") => 1,
                Some("ECharaType_Boss") => 2,
                Some("ECharaType_Other") => 3,
                other => return Err(format!("unknown CharaType {other:?}")),
            };
            let window: i32 =
                if name_value(&page, "WindowType").as_deref() == Some("EWindowType_Connection") {
                    2
                } else {
                    1
                };
            let who = localized(page.raw("Name").ok_or("page without Name")?)?;
            let text = localized(page.raw("Message").ok_or("page without Message")?)?;
            pages.push((
                chara_type,
                page.number("CharaNo").unwrap_or(0.0) as i32,
                window,
                who,
                text,
                cue,
            ));
        }
        messages.push((*msg, first as i32, (pages.len() - first) as i32, *trigger));
    }
    let mut out = b"MN9D".to_vec();
    put(&mut out, &1u32.to_le_bytes());
    put(&mut out, &(pages.len() as u32).to_le_bytes());
    put(&mut out, &(messages.len() as u32).to_le_bytes());
    for (chara_type, chara_no, window, who, text, cue) in &pages {
        put(&mut out, &chara_type.to_le_bytes());
        put(&mut out, &chara_no.to_le_bytes());
        put(&mut out, &window.to_le_bytes());
        put(&mut out, &super::message::message_field(who, 32)?);
        put(&mut out, &super::message::message_field(text, 256)?);
        let mut field = [0u8; 32];
        let n = cue.len().min(32);
        field[..n].copy_from_slice(&cue.as_bytes()[..n]);
        put(&mut out, &field);
    }
    for (msg, first, count, (kind, after, delay, flags, b)) in &messages {
        for v in [*msg, *first, *count, *kind, *after, *flags] {
            put(&mut out, &v.to_le_bytes());
        }
        put(&mut out, &(*delay as f32).to_le_bytes());
        for v in b.unwrap_or([0.0; 4]) {
            put(&mut out, &(v as f32).to_le_bytes());
        }
    }
    Ok((out, cues))
}

fn export_cryo(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("Map04_MiB_Persistent00")?;
    let clips = [
        "Bs02_Stay",
        "Bs02_ShakeHand",
        "Bs02_JumpStart",
        "Bs02_JumpUp",
        "Bs02_JumpTop",
        "Bs02_JumpDown",
        "Bs02_WaterHover",
        "Bs02_WaterHoverShotHeraldStart",
        "Bs02_WaterHoverShotHerald",
        "Bs02_WaterHoverShot",
        "Bs02_Run",
        "Bs02_ShotHerald",
        "Bs02_Shot",
    ];
    let meshes = [
        Path::main("Bs02_model.Mesh.Bs02_Body1"),
        Path::main("Bs02_model.Mesh.Bs02_LExport"),
        Path::main("Bs02_model.Mesh.Bs02_RImport"),
    ];
    let options = Options {
        conjugate_bind: false,
        ..Options::default()
    };
    export_character(
        &mut ex,
        &pkg,
        &meshes,
        &[(
            Path::main("Bs02_Motion.Bs02_AnimSet"),
            clips.iter().map(|c| c.to_string()).collect(),
        )],
        &["Fire_RIN", "Center"],
        &options,
    )
}

/// Mine's route machines: the rolling Gm25 (cut0.bin) and the Gm23 drill (cut1.bin), each with its one rotation
/// loop.
/// The Prison's security doors (MN9Gm39Pawn, Gm39_Model with Gm39_DoorOpen; every placement is the keylocked
/// Gm39_TypeNormal: one card each), the card keys (MN9PickupItem PickupItem.Item_CardKey) and the MN9Spt02Pawn patch
/// supports. Tail MN9D v3: door, card and support counts each followed by their Locations, then each card's
/// GroupNumber (the SubSeq_HelpInfoMessage notice it raises; src/prison.h).
fn export_prison_doors(ctx: &Context, persistent: &str) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let script = ex.res.package("MN9Game")?;
    let mut out = export_character(
        &mut ex,
        &script,
        &[Path::main("Gm39_Model.Mesh.Gm39_Model")],
        &[(Path::main("Gm39_Motion.Gm39_AnimSet"), Vec::new())],
        &[],
        &Options::default(),
    )?;
    let mut doors = Vec::new();
    let mut cards = Vec::new();
    let mut supports = Vec::new();
    for level in ex.level_packages(persistent)? {
        let pkg = ex.res.package(&level)?;
        for (offset, e) in pkg.exports.iter().enumerate() {
            let class = pkg.class_of(e);
            if class != "MN9Gm39Pawn" && class != "MN9PickupItem" && class != "MN9Spt02Pawn" {
                continue;
            }
            if !pkg.full_path(offset as i32 + 1).starts_with(PERSISTENT_LEVEL) || e.archetype == 0 {
                continue;
            }
            let (ap, ai) = ex.resolve_some(&pkg, e.archetype)?;
            let arch = ap.full_path(ai);
            let props = pkg.read_object(offset as i32 + 1)?.0;
            let Some(location) = fixed_value(&props, "Location") else {
                continue;
            };
            if class == "MN9Gm39Pawn" {
                doors.push(location);
            } else if class == "MN9Spt02Pawn" {
                supports.push(location);
            } else if arch.ends_with("Item_CardKey") {
                let group = props.number("GroupNumber").unwrap_or(0.0);
                cards.push(vec![location[0], location[1], location[2], group]);
            }
        }
    }
    doors.sort_by(|a, b| a[1].total_cmp(&b[1]));
    cards.sort_by(|a, b| a[1].total_cmp(&b[1]));
    supports.sort_by(|a, b| a[1].total_cmp(&b[1]));
    out.extend_from_slice(b"MN9D");
    out.extend_from_slice(&3u32.to_le_bytes());
    for list in [&doors, &cards, &supports] {
        out.extend_from_slice(&(list.len() as u32).to_le_bytes());
        for location in list.iter() {
            for v in &location[..3] {
                out.extend_from_slice(&(*v as f32).to_le_bytes());
            }
        }
    }
    for card in &cards {
        out.extend_from_slice(&(card[3] as i32).to_le_bytes());
    }
    Ok(out)
}

/// The Prison's patch supports (MN9Spt02Pawn: Pl02sp_modelB under Spt02_AnimTree, Pl02setSP_Stay looping until
/// Call takes it, Pl02setSP_Exchange; MN9Pl02SupportEject's Pl02setSP_ExchangeFlight is the old pack flying off).
/// The animations scale the root (the authored mesh is several times the size it shows): MN9s tracks.
fn export_prison_supports(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let script = ex.res.package("MN9Game")?;
    let mut out = export_character(
        &mut ex,
        &script,
        &[Path::main("Pl02sp_model.Mesh.Pl02sp_modelB")],
        &[(Path::main("Pl02_Motion.Pl02setSP_AnimSet"), Vec::new())],
        &["Center"],
        &Options::default(),
    )?;
    let mesh = script.lookup("Pl02sp_model.Mesh.Pl02sp_modelB").ok_or("Pl02sp_modelB not found")?;
    let set = script.lookup("Pl02_Motion.Pl02setSP_AnimSet").ok_or("Pl02setSP_AnimSet not found")?;
    super::character::append_bs07_scales(&script, mesh, set, &mut out)?;
    Ok(out)
}

/// Dr. Sanda (MN9Npc03Pawn) with her Prison DemoActionTbl states (Npc03_AnimTree AnimActionState; src/prison_sanda.h)
/// and K9's Npc03_Stay (src/boss_bs11.h).
fn export_prison_sanda(ctx: &Context, persistent: &str) -> Result<Vec<u8>, String> {
    const CLIPS: [&str; 14] = [
        "Npc03_Stay",
        "Npc03_Reversal01",
        "Npc03_Reversal02",
        "Npc03_Think_Start",
        "Npc03_Think",
        "Npc03_Think_Return",
        "Npc03_FingerSnap",
        "Npc03_UseKeyBoardStart",
        "Npc03_UseKeyBoard",
        "Npc03_WhileWarningStay",
        "Npc03_Stay_LookOver",
        "Npc03_StageSelect",
        "Npc03_Surprised_Start",
        "Npc03_Surprised",
    ];
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(persistent)?;
    export_character(
        &mut ex,
        &pkg,
        &[Path::main("Npc03_Model.Mesh.Npc03_Body1")],
        &[(Path::main("Npc03_Motion.Npc03_AnimSet"), CLIPS.iter().map(|c| c.to_string()).collect())],
        &[],
        &Options::default(),
    )
}

/// The Colosseum's MN9Gm45Pawn blocks (movers in level.bin under their actor names): MN9K v2, per block the name
/// (32 bytes), flags (1 bEnableMove, 2 Gm45_MoveType_Loop), Location, MoveValue, MoveTime, IntervalTime,
/// LightSwitchTime and MoveDirection (Default__MN9Gm45Pawn: 1, 1, 0.5, 1); then the stage's Kismet (colo.rs).
fn export_colo_blocks(ex: &Exporter, persistent: &str) -> Result<Vec<u8>, String> {
    let mut blocks = Vec::new();
    for actor in ex.actors(&ex.level_packages(persistent)?, &["MN9Gm45Pawn"])? {
        if actor.level != persistent {
            continue;
        }
        let Some(location) = fixed_value(&actor.props, "Location") else {
            continue;
        };
        let full = actor.package.full_path(actor.index);
        let name = full.rsplit('.').next().unwrap_or("").to_owned();
        let flags = u32::from(truthy(&actor.props, "bEnableMove"))
            | u32::from(name_value(&actor.props, "MoveType").as_deref() == Some("Gm45_MoveType_Loop")) << 1;
        let movement = fixed_value(&actor.props, "MoveValue").unwrap_or(vec![0.0; 3]);
        let times = [
            actor.props.number("MoveTime").unwrap_or(1.0),
            actor.props.number("IntervalTime").unwrap_or(1.0),
            actor.props.number("LightSwitchTime").unwrap_or(0.5),
            actor.props.number("MoveDirection").unwrap_or(1.0),
        ];
        blocks.push((name, flags, location, movement, times));
    }
    let mut out = b"MN9K".to_vec();
    out.extend_from_slice(&2u32.to_le_bytes());
    out.extend_from_slice(&(blocks.len() as u32).to_le_bytes());
    let names: Vec<String> = blocks.iter().map(|b| b.0.clone()).collect();
    for (name, flags, location, movement, times) in blocks {
        let mut field = [0u8; 32];
        let bytes = name.as_bytes();
        field[..bytes.len().min(31)].copy_from_slice(&bytes[..bytes.len().min(31)]);
        out.extend_from_slice(&field);
        out.extend_from_slice(&flags.to_le_bytes());
        for v in location.iter().chain(movement.iter()).chain(times.iter()) {
            out.extend_from_slice(&(*v as f32).to_le_bytes());
        }
    }
    out.extend(super::colo::kismet(ex, &names)?);
    Ok(out)
}

fn export_mine_machine(ctx: &Context, name: &str) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("Map07_Mine_Persistent00")?;
    let options = Options {
        conjugate_bind: false,
        ..Options::default()
    };
    export_character(
        &mut ex,
        &pkg,
        &[Path::main(&format!("{name}_Model.Mesh.{name}_Body1"))],
        &[(
            Path::main(&format!("{name}_Motion.{name}_AnimSet")),
            vec![format!("{name}_Rotation")],
        )],
        &[],
        &options,
    )
}

/// Seismic's foreground pillars inherit the mesh materials; _8, _10, _11 and _12 share a component override.
fn export_mine_pillar(ctx: &Context, deep: bool) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("Map07_Mine08")?;
    let mut options = Options {
        conjugate_bind: false,
        bone_flags: &[("null_light00", 1)], // BONE_GM49_LAMP, the only bone in the RotationLight overlay
        ..Options::default()
    };
    if deep {
        let pawn = pkg
            .lookup("TheWorld.PersistentLevel.MN9Gm49Pawn_8")
            .ok_or("Map07_Mine08 lacks the deep Gm49 pillar")?;
        let (props, _) = pkg.read_object(pawn)?;
        let mesh = object_value(&props, "Mesh");
        if mesh <= 0 {
            return Err("Deep Gm49 pillar has no local Mesh component".into());
        }
        let (component, _) = pkg.read_object(mesh)?;
        let materials = int_array(component.raw("Materials").unwrap_or(&[]));
        if materials.len() != 3 || materials.contains(&0) {
            return Err("Deep Gm49 pillar has an incomplete Materials override".into());
        }
        options.material_overrides = materials
            .into_iter()
            .enumerate()
            .map(|(slot, reference)| (slot, Override::Ref(pkg.clone(), reference)))
            .collect();
    }
    export_character(
        &mut ex,
        &pkg,
        &[Path::main("Gm49_Model.Mesh.Gm49_Model")],
        &[(
            Path::main("Gm49_Motion.Gm49_AnimSet"),
            vec!["Gm49_Rotation".to_owned(), "Gm49_RotationLight".to_owned()],
        )],
        &[],
        &options,
    )
}

/// Every stage file except level.bin.
pub fn run(ctx: &Context) -> Result<(), String> {
    // Development: MN9_STAGES=wwb,egp limits the job to those stages.
    let only = std::env::var("MN9_STAGES").ok();
    let wanted = |name: &str| {
        !only
            .as_deref()
            .is_some_and(|o| !o.split(',').any(|s| s == name))
    };
    for (index, (name, persistent)) in STAGES.into_iter().enumerate() {
        ctx.step(index as f32 / (STAGES.len() + 1) as f32);
        if wanted(name) {
            export_stage(ctx, name, persistent)?;
        }
    }
    match super::players::ray_context(ctx)? {
        Some(ray) => {
            if wanted(RAY_STAGE.0) {
                export_stage(&ray, RAY_STAGE.0, RAY_STAGE.1)?;
            }
            let ex = Exporter::new(&ray.resolver, 256, ray.quality);
            for (name, persistent) in STAGES {
                if RAY_LAYOUT_STAGES.contains(&name) && wanted(name) {
                    ray.write(&format!("stages/{name}/enemies_ray.bin"), &write_ray_enemies(&ex, persistent)?)?;
                }
            }
            if wanted("city") {
                ray.write("enemies_ray.bin", &write_city_ray_enemies(&ex)?)?;
            }
        }
        None => {
            remove_stage(ctx, RAY_STAGE.0)?;
            for name in RAY_LAYOUT_FILES {
                let _ = std::fs::remove_file(ctx.out.join(name));
            }
        }
    }
    let ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    ctx.write(
        "routes.bin",
        &write_routes(&ex, "Map10_Tutorial_Persistent00")?,
    )?;
    ctx.write(
        "camera.bin",
        &write_camera(&ex, "Map10_Tutorial_Persistent00")?,
    )?;
    Ok(())
}

/// Removes a stage folder's files (the DLC stage without the DLC).
pub(super) fn remove_stage(ctx: &Context, name: &str) -> Result<(), String> {
    let dir = ctx.out.join("stages").join(name);
    if dir.exists() {
        std::fs::remove_dir_all(&dir).map_err(|error| format!("{}: {error}", dir.display()))?;
    }
    Ok(())
}

pub(super) fn export_stage(ctx: &Context, name: &str, persistent: &str) -> Result<(), String> {
    {
        let dir = format!("stages/{name}");
        let ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        if name == "ray" {
            super::enemies::run_ray_stage(ctx, &dir)?;
        }
        if name == "rt" {
            ctx.write(&format!("{dir}/hooks.bin"), &super::radio_tower::write_hooks(&ex)?)?;
            ctx.write(&format!("{dir}/gm31.bin"), &super::radio_tower::write_airship(ctx)?)?;
            super::radio_tower::write_middle_boss(ctx)?;
            super::radio_tower::write_event(ctx)?;
        }
        let story = STAGES.iter().any(|(stage, _)| *stage == name);
        if story || name == "ray" || name.starts_with("ch") {
            let levels = ex.level_packages(persistent)?;
            ctx.write(
                &format!("{dir}/items.bin"),
                &super::gimmicks::export_items(ctx, &levels, &levels, story.then_some(levels.as_slice()))?,
            )?;
        }
        if name == "hiw" {
            super::enemies::write_zk30_missile(ctx, &dir)?;
        }
        if name == "mib" {
            ctx.write(&format!("{dir}/conveyors.bin"), &write_military_conveyors(&ex, persistent)?)?;
            ctx.write(
                &format!("{dir}/floors.bin"),
                &write_floors(&ex, persistent)?,
            )?;
            ctx.write(&format!("{dir}/cryo.bin"), &export_cryo(ctx)?)?;
        }
        if name == "wwb" {
            super::prison::write_wwb_captures(ctx, &dir)?;
        }
        // Challenge 23's belts (MN9MoveFloorVolume).
        if name.starts_with("ch") {
            let floors = write_floors(&ex, persistent)?;
            if floors[8..12] != [0; 4] {
                ctx.write(&format!("{dir}/floors.bin"), &floors)?;
            }
        }
        if name == "mine" {
            ctx.write(&format!("{dir}/cut0.bin"), &export_mine_machine(ctx, "Gm25")?)?;
            ctx.write(&format!("{dir}/cut1.bin"), &export_mine_machine(ctx, "Gm23")?)?;
            ctx.write(&format!("{dir}/cut2.bin"), &export_mine_pillar(ctx, false)?)?;
            ctx.write(&format!("{dir}/cut4.bin"), &export_mine_pillar(ctx, true)?)?;
            super::bosses::run_mine_battalion(ctx)?;
            super::enemies::run_mine_stage(ctx, &dir)?;
        }
        if name == "prison" {
            super::prison::write_visuals(ctx, &dir)?;
            super::enemies::run_prison_stage(ctx, &dir)?;
            super::bosses::write_bs11(ctx, &dir)?;
            ctx.write(&format!("{dir}/doors.bin"), &export_prison_doors(ctx, persistent)?)?;
            ctx.write(&format!("{dir}/cut0.bin"), &export_prison_supports(ctx)?)?;
            ctx.write(&format!("{dir}/sanda.bin"), &export_prison_sanda(ctx, persistent)?)?;
            ctx.write(&format!("{dir}/hooks.bin"), &super::radio_tower::write_prison_hooks(&ex)?)?;
        }
        if name == "colo" {
            ctx.write(&format!("{dir}/blocks.bin"), &export_colo_blocks(&ex, persistent)?)?;
            super::enemies::run_colo_stage(ctx, &dir)?;
            super::colo_opening::write(ctx)?;
            super::colo_wurm_cinema::write(ctx)?;
            super::bosses::write_colo_aviator(ctx, &dir)?;
            super::bosses::write_bs13(ctx, &dir)?;
        }
        if name == "wh" {
            ctx.write(&format!("{dir}/capitol.bin"), &super::capitol::write(&ex)?)?;
        }
        if name == "factory" {
            ctx.write(&format!("{dir}/factory.bin"), &super::factory::write(&ex)?)?;
            ctx.write(&format!("{dir}/gm52.bin"), &super::factory::write_intro_screen(ctx)?)?;
            ctx.write(&format!("{dir}/gm53a.bin"), &super::factory::write_door(ctx, 0)?)?;
            ctx.write(&format!("{dir}/gm53b.bin"), &super::factory::write_door(ctx, 1)?)?;
            ctx.write(&format!("{dir}/floors.bin"), &write_floors(&ex, persistent)?)?;
            ctx.write(&format!("{dir}/footholds.bin"), &super::oil::write_factory_footholds(&ex)?)?;
            // crates1..3 after the generic kinds: the Gm42 switches (OnePush, TimeOut) and the Gm37 laser parts.
            ctx.write(&format!("{dir}/crates1.bin"), &super::factory::write_switch_crates(ctx, false, CRATE_FIXED | CRATE_SWITCH)?)?;
            ctx.write(&format!("{dir}/crates2.bin"), &super::factory::write_switch_crates(ctx, true, CRATE_FIXED | CRATE_SWITCH)?)?;
            ctx.write(&format!("{dir}/crates3.bin"), &super::factory::write_part_crates(ctx, CRATE_FIXED | CRATE_PROP)?)?;
            super::bosses::write_bs18(ctx, &dir)?;
            super::bosses::write_bs19(ctx, &dir)?;
            super::bosses::write_bs12(ctx, &dir)?;
            super::bosses::write_bs12_guardian(ctx, &dir)?;
            super::bosses::write_bs12_missiles(ctx, &dir)?;
            super::bosses::write_boss_room_background(ctx, &dir)?;
            super::bosses::write_factory_ice_block(ctx, &dir)?;
        }
        if name == "oil" {
            ctx.write(&format!("{dir}/oil.bin"), &super::oil::write(&ex)?)?;
        }
        if name == "mine" {
            ctx.write(&format!("{dir}/footholds.bin"), &super::oil::write_mine_footholds(&ex)?)?;
        }
        ctx.write(
            &format!("{dir}/stage.bin"),
            &write_stage(&ex, name, persistent)?,
        )?;
        ctx.write(
            &format!("{dir}/camera.bin"),
            &write_camera(&ex, persistent)?,
        )?;
        ctx.write(
            &format!("{dir}/routes.bin"),
            &write_routes(&ex, persistent)?,
        )?;
        ctx.write(
            &format!("{dir}/enemies.bin"),
            &write_enemies(&ex, persistent)?,
        )?;
        let archetypes = crate_archetypes(&ex, persistent)?;
        let has_zk23 = !ex.actors(&ex.level_packages(persistent)?, &["MN9Zk23Pawn"])?.is_empty();
        let mut crate_files = Vec::new();
        for kind in 0..CRATE_KINDS {
            // Water Works has no Gm26 crates: its MN9Gm17IceBlockPawn blocks take the first slot.
            let (archetype, class) = if name == "wwb" && kind == 0 {
                (Some("Gm17_IceBlock*".to_owned()), "MN9Gm17IceBlockPawn")
            } else {
                (archetypes.get(kind).cloned(), "MN9Gm26Pawn")
            };
            crate_files.push((format!("{dir}/crates{kind}.bin"), archetype, class));
        }
        crate_files.push((
            format!("{dir}/crates2.bin"),
            Some("Gm27_ExplosiveBarrelArchetype".into()),
            "MN9Gm27Pawn",
        ));
        crate_files.push((
            format!("{dir}/crates3.bin"),
            Some("Gm28_LandMineArchetype".into()),
            "MN9Gm28Pawn",
        ));
        let crate_files: Vec<_> = if name == "ray" {
            // Gm26 iron containers, then the MN9GimmickPawn breakables: Gm60 shutters, Gm61 tanks (both sides).
            let mut files = vec![(format!("{dir}/crates0.bin"), archetypes.first().cloned(), "MN9Gm26Pawn", 0)];
            for (slot, (archetype, class, flags)) in [
                ("Gm60_Type00", "MN9Gm60Pawn", CRATE_FIXED | CRATE_SHUTTER),
                ("Gm61_Type00", "MN9Gm61Pawn", CRATE_FIXED | CRATE_TANK),
                ("Gm61Type01", "MN9Gm61Type01Pawn", CRATE_FIXED | CRATE_TANK),
            ]
            .into_iter()
            .enumerate()
            {
                files.push((format!("{dir}/crates{}.bin", slot + 1), Some(archetype.to_owned()), class, flags));
            }
            files
        } else if name == "mine" {
            [
                ("Gm24Rocklump_Riprap", "MN9Gm24Pawn", 1u32 | 8),
                ("Gm24Rocklump_Bedrock_Big", "MN9Gm24Pawn", 1 | 2 | 8),
                ("Gm24Rocklump_Bedrock_Gm23_25", "MN9Gm24Pawn", 1 | 4 | 8),
                ("Gm27_ExplosiveBarrelArchetype", "MN9Gm27Pawn", 16),
                // Gm50Pawn.CreateBlock spawns Gm24_Bs04 blocks in Seismic's arena (falling; only Seismic, his
                // shells and the pillars break them: machine-only4, rock8)
                ("+Gm24_Archetype.Gm24_Bs04", "MN9Gm24Pawn", 4 | 8),
                // MN9Zk21Rock (a Gm24 rubble rock) releases MaxEnemy 1 / 2 / 3 Zk21 when it breaks
                ("Zk21_1EnemyInRock", "MN9Zk21Rock", 1 | 8),
                ("Zk21_2EnemiesInRock", "MN9Zk21Rock", 1 | 8),
                ("Zk21_3EnemiesInRock", "MN9Zk21Rock", 1 | 8),
            ]
            .into_iter()
            .enumerate()
            .map(|(slot, (archetype, class, flags))| {
                (format!("{dir}/crates{slot}.bin"), Some(archetype.to_owned()), class, flags)
            })
            .collect()
        } else if name == "factory" {
            // No placed Gm26: crates0 is the iron container Gimmicks.ContainerGenerator_* drop (spawned only).
            vec![(format!("{dir}/crates0.bin"), Some("+Gm26_Archetype.Gm26_TypeIron".to_owned()), "MN9Gm26Pawn", 0)]
        } else if name == "prison" {
            // The two Gm26 archetypes, then the three MN9Zk35Container (Zk35_Archetype.Zk35_Container, Health 24): a
            // Zk35 jumps out of each when it breaks.
            let mut files: Vec<_> = crate_files
                .into_iter()
                .take(CRATE_KINDS)
                .map(|(path, archetype, class)| (path, archetype, class, 0))
                .collect();
            files.push((format!("{dir}/crates2.bin"), Some("Zk35_Container".to_owned()), "MN9Zk35Container", CRATE_ENEMY));
            files
        } else if name.starts_with("ch") {
            // Challenge maps: only the kinds placed, packed from crates0 on (the others load only after it): Gm26
            // crates, the Mine's bedrock (Battalion breaks it), barrels and land mines (their flags pick the blast).
            let mut kinds: Vec<(String, &str, u32)> =
                archetypes.iter().take(CRATE_KINDS).map(|a| (a.clone(), "MN9Gm26Pawn", 0)).collect();
            kinds.push(("Gm24Rocklump_Bedrock_Big".into(), "MN9Gm24Pawn", CRATE_FIXED | 2 | 8));
            kinds.push(("Gm27_ExplosiveBarrelArchetype".into(), "MN9Gm27Pawn", CRATE_BARREL));
            kinds.push(("Gm28_LandMineArchetype".into(), "MN9Gm28Pawn", CRATE_MINE));
            if has_zk23 {
                kinds.push((ZK23_CONTAINER.into(), "MN9Gm26Pawn", CRATE_CARRIED));
            }
            let mut slot = 0;
            for (archetype, class, flags) in kinds {
                if let Some(bytes) = write_crates(ctx, persistent, &archetype, class, flags)? {
                    ctx.write(&format!("{dir}/crates{slot}.bin"), &bytes)?;
                    slot += 1;
                }
            }
            for unused in slot..8 {
                let _ = std::fs::remove_file(ctx.out.join(format!("{dir}/crates{unused}.bin")));
            }
            Vec::new()
        } else {
            crate_files.into_iter().map(|(path, archetype, class)| {
                let flags = if class == "MN9Gm17IceBlockPawn" { CRATE_SLIPPERY } else { 0 };
                (path, archetype, class, flags)
            }).collect()
        };
        let mut crate_files = crate_files;
        if has_zk23 && !name.starts_with("ch") {
            // the Mine fills crates0..7 with its rocks
            let slot = if name == "mine" { 8 } else { 7 };
            crate_files.push((format!("{dir}/crates{slot}.bin"), Some(ZK23_CONTAINER.to_owned()), "MN9Gm26Pawn", CRATE_CARRIED));
        }
        for (path, archetype, class, flags) in crate_files {
            let bytes = match archetype {
                Some(archetype) => write_crates(ctx, persistent, &archetype, class, flags)?,
                None => None,
            };
            match bytes {
                Some(bytes) => ctx.write(&path, &bytes)?,
                None => {
                    let _ = std::fs::remove_file(ctx.out.join(&path));
                }
            }
        }
        let music = stage_music(&ex, persistent)?;
        let mut audio = AudioExporter::new(ctx);
        let (dialogue, mut cues) = write_dialogue(&ex, &mut audio, persistent)?;
        ctx.write(&format!("{dir}/dialogue.bin"), &dialogue)?;
        // Challenge maps: the story stages' enemy / gimmick cues and effects their own package cooks.
        if persistent.starts_with("CH_") {
            for (key, path) in super::challenges::stage_cues(&ex, persistent)? {
                if !cues.iter().any(|(k, _)| *k == key) {
                    cues.push((key, audio.cue(&[path])?));
                }
            }
            let systems = super::challenges::stage_effects(&ex, persistent)?;
            let path = format!("{dir}/effects.bin");
            if systems.is_empty() {
                let _ = std::fs::remove_file(ctx.out.join(&path));
            } else {
                super::effects::export(ctx, &systems, &path)?;
            }
        }
        if name == "rt" {
            for voice in 1..=14 {
                cues.push((format!("voice_avi_{voice}"),
                    audio.cue(&[format!("{persistent}.Bs06_ACVoice_Cue.MN9_ACV_avi_{voice}_Cue")])?));
            }
            for (key, value) in [
                ("bs06_rotor", "MN9_bs6_MainRotor_LP_Cue"),
                ("bs06_move", "MN9_bs6_Move_Cue"),
                ("bs06_dash", "MN9_bs6_dash_Cue"),
                ("bs06_shot", "MN9_bs6_Shot_Cue"),
                ("bs06_bomb_fall", "MN9_bs6_Bomb_Fall_Cue"),
                ("bs06_camera_fall", "MN9_bs6_Camera_Fall_Cue"),
                ("bs06_camera_move", "MN9_bs6_Camera_Move_LP_Cue"),
                ("bs06_camera_turn", "MN9_bs6_Camera_Turn_Cue"),
                ("bs06_camera_up", "MN9_bs6_Camera_Up_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("{persistent}.Bs06_Sound.{value}")])?));
            }
            for (key, value) in [
                ("bs15_rotor", "Bs15_Sound.MN9_bs15_MainRotor_LP_Cue"),
                ("bs15_shot", "Bs15_Sound.MN9_bs15_3wayShot_Cue"),
                ("bs15_explosion", "Bs15_Sound.MN9_bs15_Explosion_Cue"),
                ("bs15_wing_break", "Bs15_Sound.MN9_bs15_Wing_Break_Cue"),
                ("bs08_shot", "Bs08_Sound.MN9_bs8_shot_Cue"),
                ("bs08_reflect", "Bs08_Sound.MN9_bs8_bit_reflect_Cue"),
                ("bs08_line", "Bs08_Sound.MN9_bs8_make_line_LP_Cue"),
                ("bs08_spread", "Bs08_Sound.MN9_bs8_bit_spread_Cue"),
                ("gm31_flames", "Gm31_Sound.MN9_Gm31_Flames_Ship_LP_Cue"),
                ("zk03_missile", "Zk_Sound.MN9_zako_missile_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("{persistent}.{value}")])?));
            }
            cues.push(("gm01_move".to_owned(), audio.cue(&["MN9Game.Gm01_Sound.MN9_Gm01_Foothold_Move_LP_Cue".to_owned()])?));
            for (key, value) in [
                ("zk26_ready", "MN9_ZK26_ready_Cue"),
                ("zk26_separate", "MN9_ZK26_separate_Cue"),
                ("zk26_combine", "MN9_ZK26_combine_Cue"),
                ("zk26_laser", "MN9_ZK26_laser_LP_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("Map09_Enemy_Lv01.Zk26_Sound.{value}")])?));
            }
            for (key, value) in [
                ("zk27_move", "MN9_ZK27_Move_Cue"),
                ("zk27_herald", "MN9_ZK27_Attack_Herald_Cue"),
                ("zk27_throw", "MN9_ZK27_Shield_Throw_Cue"),
                ("zk27_return", "MN9_ZK27_Shield_Back_Cue"),
                ("zk27_catch", "MN9_ZK27_Shield_Putaway_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("Map09_Enemy_Lv01.Zk27_Sound.{value}")])?));
            }
        }
        // MN9Zk23Pawn SoundCue_Move / MoveHighSe / SoundCue_Slip, the arm notify of its throw / tackle clips.
        if has_zk23 && !cues.iter().any(|(k, _)| k == "zk23_move") {
            let mut owner = None;
            for package in std::iter::once(persistent.to_owned()).chain(ex.level_packages(persistent)?) {
                if ex.res.package(&package)?.lookup("Zk23_Sound.MN9_ZK23_move_low_Cue").is_some() {
                    owner = Some(package);
                    break;
                }
            }
            if let Some(owner) = owner {
                for (key, value) in [
                    ("zk23_move", "MN9_ZK23_move_low_Cue"),
                    ("zk23_dash", "MN9_ZK23_move_high_Cue"),
                    ("zk23_slip", "MN9_ZK23_slip_Cue"),
                    ("zk23_arm", "MN9_ZK23_arm_Cue"),
                ] {
                    cues.push((key.to_owned(), audio.cue(&[format!("{owner}.Zk23_Sound.{value}")])?));
                }
            }
        }
        if persistent == "Map04_MiB_Persistent00" {
            for (key, value) in MILITARY_SOUNDS {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
            // BS05_VoiceTbl (MN9Bs05Pawn.PlayVoice)
            for n in 1..=19 {
                cues.push((
                    format!("bat_{n}"),
                    audio.cue(&[format!("{persistent}.Bs05_ACVoice_Cue.MN9_ACV_bat_{n}_Cue")])?,
                ));
            }
        }
        if name == "ray" {
            // Zk50Se / SeTable / Zk52Se, SelfDestructionExprode / BreakOffEffect, EffBite, SplashEffect / BubbleEffect.
            const ENEMIES: &str = "Map16_Enemy_Lv10";
            super::effects::export(ctx, &[
                ("zk50_debris", &["Map16_Enemy_Lv10.Zk50_Effect.Particle.zk50_debris"]),
                ("zk51_bite", &["Map16_Enemy_Lv10.Zk51_Effect.Particle.zk51_bite"]),
                ("zk52_pop", &["Map16_RayStage_Persistent00.Zk52_Effect.Particle.zk52_pop"]),
                ("zk52_pop_omen", &["Map16_Enemy_Lv10.Zk52_Effect.Particle.zk52_pop_Omen"]),
                // MN9Gm60Pawn / MN9Gm61Pawn BreakEffect
                ("gm60_break", &["MN9Game.Gm60_Effect.Particle.Gm60_WallBreak"]),
                ("gm61_break", &["MN9Game.Gm61_Effect.Particle.Gm61_TankBreak"]),
                // MN9Bs20Pawn: Appear/DisappearEffect, EffectComponentTbl, the shells', AirDashLandingEffect, the demos'
                ("bs20_appearance", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_appearance"]),
                ("bs20_disappear", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_disappear"]),
                ("bs20_brake", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_brake"]),
                ("bs20_laser", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_laser"]),
                ("bs20_laser_demo", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_laser_demo"]),
                ("bs20_laser_hit", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_laser_hit"]),
                ("bs20_laser_omen", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_laser_Omen"]),
                ("bs20_runaway", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_runaway"]),
                ("bs20_scream", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.Bs20_scream_loop"]),
                ("bs20_shockwave", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.bs20_ShockWave"]),
                ("bs20_demo_xel", &["Map16_RayStage_Persistent00.Bs20_Effect.Particle.Bs20_demo_xell"]),
                ("bs20_dash", &["Map16_RayStage_Persistent00.Pl03_Effect.Particle.pl03_dash"]),
                ("bs20_claw_l", &["Map16_RayStage_Persistent00.Pl03_Effect.Particle.pl03_Claw"]),
                ("bs20_claw_r", &["Map16_RayStage_Persistent00.Pl03_Effect.Particle.pl03_Claw_R"]),
                ("bs20_landing", &["MN9Game.Pl01_Effect.Particle.pl01_fallsmoke"]),
                ("floor_destruction", &["Map16_RayStage_Persistent00.Effect.Particle.eff_FloorDestruction"]),
            ], &format!("{dir}/effects.bin"))?;
            for (key, value) in [
                ("zk50_head_appear", "Zk50_Sound.MN9_ZK50_Head_Appear_Cue"),
                ("zk50_swing", "Zk50_Sound.MN9_ZK50_Swing_Cue"),
                ("zk50_bomb", "Zk50_Sound.MN9_ZK50_Bomb_Cue"),
                ("zk50_bound", "Zk50_Sound.MN9_ZK50_Bound_Cue"),
                ("zk51_find", "Zk51_Sound.MN9_ZK51_Find_Cue"),
                ("zk51_fly", "Zk51_Sound.MN9_ZK51_Fly_Cue"),
                ("zk51_cling", "Zk51_Sound.MN9_ZK51_Cling_LP_Cue"),
                ("zk51_knock", "Zk51_Sound.MN9_ZK51_Knock_Back_Cue"),
                ("zk52_water_out", "Zk52_Sound.MN9_ZK52_Water_Out_Cue"),
                ("zk52_foot1", "Zk52_Sound.MN9_ZK52_Foot1_Cue"),
                ("zk52_foot2", "Zk52_Sound.MN9_ZK52_Foot2_Cue"),
                ("zk52_foot3", "Zk52_Sound.MN9_ZK52_Foot3_Cue"),
                ("zk52_foot4", "Zk52_Sound.MN9_ZK52_Foot4_Cue"),
                ("zk52_foot1_wire", "Zk52_Sound.MN9_ZK52_Foot1_Wire_Mesh_Cue"),
                ("zk52_foot2_wire", "Zk52_Sound.MN9_ZK52_Foot2_Wire_Mesh_Cue"),
                ("zk52_foot3_wire", "Zk52_Sound.MN9_ZK52_Foot3_Wire_Mesh_Cue"),
                ("zk52_foot4_wire", "Zk52_Sound.MN9_ZK52_Foot4_Wire_Mesh_Cue"),
                ("zk52_land", "Zk52_Sound.MN9_ZK52_Land_Cue"),
                ("zk52_land_wire", "Zk52_Sound.MN9_ZK52_Land_Wire_Mesh_Cue"),
                ("zk52_down", "Zk52_Sound.MN9_ZK52_Down_Cue"),
                ("zk52_down_wire", "Zk52_Sound.MN9_ZK52_Down_Wire_Mesh_Cue"),
                ("zk52_bubble", "Zk52_Sound.MN9_ZK52_Bubble_LP_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("{ENEMIES}.{value}")])?));
            }
            // SeTable[0] break, [1] half broken
            for (key, value) in [
                ("gm60_break", "Gm60_Sound.MN9_Gm60_Break_Cue"),
                ("gm60_half", "Gm60_Sound.MN9_Gm60_Half_Broken_Cue"),
                ("gm61_break", "Gm61_Sound.MN9_Gm61_Break_Cue"),
                ("gm61_half", "Gm61_Sound.MN9_Gm61_Half_Broken_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("{persistent}.{value}")])?));
            }
            // MN9Bs20Pawn BS20SeSoundCueTbl (bs20_se_N), its loops (Scream / DashEffect / LaserOmen audio components)
            // and ActionVoiceList_* (MN9_ACV_ray_N).
            const BS20_SE: [&str; 17] = [
                "Jump", "Dash", "Brake", "Beam", "Shock_Wave", "Water_Splash", "Teleport_Vanish", "Teleport_Appear",
                "Claw", "Foot1", "Foot2", "Foot3", "Land1", "Land2", "Land3", "DM_Beam", "Thrash",
            ];
            for (n, name) in BS20_SE.iter().enumerate() {
                cues.push((format!("bs20_se_{n}"), audio.cue(&[format!("{persistent}.Bs20_Sound.MN9_bs20_{name}_Cue")])?));
            }
            for (key, name) in [
                ("bs20_scream", "Scream_LP"),
                ("bs20_scream_2d", "DM_Scream_LP"),
                ("bs20_jamming", "Jamming"), // MB1 MS0001 EndPage1, separate from the howl loop
                ("bs20_spin", "Spin_LP"),
                ("bs20_beam_herald", "Beam_Herald_LP"),
                ("bs20_demo_xel_loop", "Xel_LP"),
                ("bs20_demo_absorb", "Absorb"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("{persistent}.Bs20_Sound.MN9_bs20_{name}_Cue")])?));
            }
            cues.push(("bs20_floor_break".to_owned(),
                audio.cue(&[format!("{persistent}.Map16_RayStage_Sound.MN9_Map16_Floor_Break_Cue")])?));
            for n in [1, 2].into_iter().chain(36..=50) {
                cues.push((format!("ray_voice_{n}"), audio.cue(&[format!("{persistent}.Bs20_ACV_Cue.MN9_ACV_ray_{n}_Cue")])?));
            }
        }
        if name == "hiw" {
            let sounds = [
                ("bs07_cut", "MN9_bs7_Rolling_Slash_LP_Cue"),
                ("bs07_cut_car", "MN9_bs7_Cut_Car_Cue"),
                ("bs07_slide", "MN9_bs7_Sliding_Cue"),
                ("bs07_jump", "MN9_bs7_Jump_Cue"),
                ("bs07_fall", "MN9_bs7_Falling_Slash_Cue"),
                ("bs07_kick", "MN9_bs7_Kick_Cue"),
                ("bs07_special", "MN9_bs7_EX_Slash_Cue"),
                ("bs07_special_sign", "MN9_bs7_EX_Slash_Sign_Cue"),
                ("bs07_aura", "MN9_bs7_Burst_Aura_Cue"),
                ("bs07_land", "MN9_bs7_Land_Cue"),
                ("bs07_cut_end", "MN9_bs7_Rolling_Slash_End_Cue"),
                ("bs07_slash_land", "MN9_bs7_Slash_Land_Cue"),
                ("bs07_posture", "MN9_bs7_Sword_Posture_Cue"),
                ("bs07_repair", "MN9_bs7_Sword_Rebirth_Cue"),
                ("bs07_twirl", "MN9_bs7_Sword_Twirl_Cue"),
            ];
            for (key, value) in sounds {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("{persistent}.Bs07_Sound.{value}")])?,
                ));
            }
            for voice in 1..=17 {
                cues.push((
                    format!("brand_{voice}"),
                    audio.cue(&[format!("{persistent}.Bs07_ACVoice_Cue.MN9_ACV_brand_{voice}_Cue")])?,
                ));
            }
            for (key, value) in super::challenges::DRUM_CUES {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
            cues.push((
                "gm34_explode".to_owned(),
                audio.cue(&[format!("{persistent}.Gm34_Sound.MN9_Gm34_Explo_Cue")])?,
            ));
            cues.push((
                "shield_reflect".to_owned(),
                audio.cue(&["MN9Game.Object_SeCommon.MN9_SE_reflect_Cue".to_owned()])?,
            ));
        }
        if name == "mine" {
            super::effects::export(ctx, &[
                ("rock_break", &["Map07_Mine_Persistent00.Gm24_Effect.Particle.Gm24_RockBreak"]),
                ("rock_break_small", &["Map07_Mine_Persistent00.Gm24_Effect.Particle.Gm24_RockBreak_small"]),
                ("rock_break_hard", &["Map07_Mine_Persistent00.Gm24_Effect.Particle.Gm24_RockBreak_hard"]),
                // Seismic (Bs04_Archetype ImpactEffect / LandingEffect / Bs04Effect[0..4]), the falling blocks'
                // herald (Gm50 BlockFallHeraldEffect) and the pillars' landing (Gm49 LandingEffect)
                ("bs04_impact", &["Map07_Mine_Persistent00.Bs04_Effect.Particle.bs04_impact"]),
                ("bs04_landing", &["Map07_Mine_Persistent00.Bs04_Effect.Particle.bs04_landing"]),
                ("bs04_dash", &["Map07_Mine_Persistent00.Bs04_Effect.Particle.bs04_dash"]),
                ("bs04_transformation", &["Map07_Mine_Persistent00.Bs04_Effect.Particle.bs04_transformation"]),
                ("bs04_shield", &["Map07_Mine_Persistent00.Bs04_Effect.Particle.bs04_shield"]),
                ("bs04_spark", &["Map07_Mine_Persistent00.Bs04_Effect.Particle.bs04_spark"]),
                ("bs04_rockfall_omen", &["Map07_Mine_Persistent00.Bs04_Effect.Particle.bs04_RockFall_Omen"]),
                ("bs04_excavator_landing", &["Map07_Mine_Persistent00.Bs04_Effect.Particle.bs04_excavator_landing"]),
                ("bs04_excavator_omen", &["Map07_Mine08.Bs04_Effect.Particle.bs04_excavator_Omen"]),
                // Zk19 DigTemplate, Zk20 MuzzleFlash / Shell_Zk20Stone (TrashEffectComponent, ProjExplosionTemplate),
                // Zk21 ExplosionTemplate / OmenEffect
                ("zk19_dig", &["Map07_Enemy_Level02.Zk19_Effect.Particle.zk19_dig"]),
                ("zk20_muzzle", &["Map07_Enemy_Persistent.Zk20_Effect.Particle.zk20_MuzzleFlash"]),
                ("zk20_stone", &["Map07_Enemy_Persistent.Zk20_Effect.Particle.zk20_StoneBall"]),
                ("zk20_stone_break", &["Map07_Enemy_Persistent.Zk20_Effect.Particle.zk20_StoneBreak"]),
                ("zk21_explosion", &["Map07_Mine_Persistent00.Zk21_Effect.Particle.zk21_Explosion"]),
                ("zk21_omen", &["Map07_Mine_Persistent00.Zk21_Effect.Particle.zk21_Explosion_Omen"]),
                // MN9Gm23Pawn KillEffect (Gm25 inherits it), on the mesh's Root socket
                ("gm23_kill_area", &["Map07_Mine_Persistent00.Gm23_Effect.Particle.zk23_DeathArea"]),
                ("gm25_kill_area", &["Map07_Mine_Persistent00.Gm25_Effect.Particle.zk25_DeathArea"]),
            ], &format!("{dir}/effects.bin"))?;
            for (key, value) in [
                ("rock_gravel_break", "MN9_Gm24_Gravel_Break_Cue"),
                ("rock_block_break", "MN9_Gm24_Block_Break_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("MN9Game.Gm24_Sound.{value}")])?));
            }
            // MN9Bs04Pawn Se[0..14] / SeLoop (Bs04_Archetype), the Gm50 manager's earthquake and the Gm49 pillars
            for (key, value) in [
                ("bs04_jump", "Bs04_Sound.MN9_bs4_Jump_Cue"),
                ("bs04_turn", "Bs04_Sound.MN9_bs4_Turn_Cue"),
                ("bs04_fall_attack", "Bs04_Sound.MN9_bs4_Fall_Attack_Cue"),
                ("bs04_grasp", "Bs04_Sound.MN9_bs4_Block_Grasp_Cue"),
                ("bs04_throw", "Bs04_Sound.MN9_bs4_Block_Throw_Cue"),
                ("bs04_drill_ready", "Bs04_Sound.MN9_bs4_Drill_Ready_Cue"),
                ("bs04_drill_shoot", "Bs04_Sound.MN9_bs4_Drill_Shoot_Cue"),
                ("bs04_drill_stick", "Bs04_Sound.MN9_bs4_Drill_Stick_Cue"),
                ("bs04_drill_back", "Bs04_Sound.MN9_bs4_Drill_Back_Cue"),
                ("bs04_arms_raise", "Bs04_Sound.MN9_bs4_Arms_Raise_Cue"),
                ("bs04_arms_rolling", "Bs04_Sound.MN9_bs4_Arms_Rolling_Cue"),
                ("bs04_arm_click", "Bs04_Sound.MN9_bs4_Arm_Click_Cue"),
                ("bs04_land", "Bs04_Sound.MN9_bs4_Land_Cue"),
                ("bs04_foot", "Bs04_Sound.MN9_bs4_Foot_Cue"),
                ("bs04_ground_beat", "Bs04_Sound.MN9_bs4_Fall_Attack_DM_Cue"),
                ("bs04_move", "Bs04_Sound.MN9_bs4_Move_LP_Cue"),
                ("bs04_earthquake", "Bs04_Sound.MN9_bs4_Earthquake_LP_Cue"),
                ("gm49_fall", "Gm49_Sound.Gm49_Pillar_Fall_Cue"),
                ("gm49_falling", "Gm49_Sound.MN9_Gm49_Pillar_Falling_Cue"),
                // the route machines' LoopSe (Gm23_RFastMove MyLoopSe0, Gm25_NormalMove MyLoopSe1) and
                // SubSeq_Last_Gm23_Move's crash
                ("gm23_mining", "Gm23_Sound.MN9_Gm23_Mining_LP_Cue"),
                ("gm25_mining", "Gm25_Sound.MN9_Gm25_Mining_Big_LP_Cue"),
                ("gm23_wall_crash", "Gm23_Sound.MN9_Gm23_Wall_Crash_Cue"),
                ("gm23_explode", "Gm23_Sound.MN9_Gm23_Explo_Cue"),
                ("zk21_move", "Zk21_Sound.MN9_ZK21_Move_Cue"),
                ("zk21_herald", "Zk21_Sound.MN9_ZK21_Explo_Herald_LP_Cue"),
                // Battalion's help (src/mine_battalion.h): the Matinees' sound tracks / PlaySound and the demo
                // shells' ShotCue (Bs05_GatlingDemo, Bs05_FootMissileDemo, Bs05_MainGunDemo_L / _R)
                ("bs05_shot", "Bs05_Sound.MN9_SE_bs5_shot_Cue"),
                ("bs05_cannon", "Bs05_Sound.MN9_SE_bs5_cannon_Cue"),
                ("bs05_charge", "Bs05_Sound.MN9_SE_bs5_charge_LP_Cue"),
                ("bs05_jump", "Bs05_Sound.MN9_bs5_Jump_Cue"),
                ("bs05_land", "Bs05_Sound.MN9_SE_bs5_land_Cue"),
                ("bs05_set_arm", "Bs05_Sound.MN9_bs5_Set_Arm_Cue"),
                ("bs05_transform", "Bs05_Sound.MN9_bs5_Transform_Cue"),
                ("bs05_missile", "Zk22_Sound.MN9_ZK22_missile_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("{persistent}.{value}")])?));
            }
            // Zk19 ZK19_LoopSeInGround / ZK19_SeDigOut, Zk20 SoundCueSeLid / SoundCueShot / the stone's ExplosionSound
            for (key, value) in [
                ("zk19_dig", "Map07_Enemy_Level02.Zk19_Sound.MN9_ZK19_Drill_Move_LP_Cue"),
                ("zk19_out", "Map07_Enemy_Level02.Zk19_Sound.MN9_ZK19_Ground_Out_Cue"),
                ("zk20_herald", "Map07_Enemy_Persistent.Zk20_Sound.MN9_ZK20_Shot_Herald_Cue"),
                ("zk20_shot", "Map07_Enemy_Persistent.Zk20_Sound.MN9_ZK20_Shot_Cue"),
                ("zk20_break", "Map07_Enemy_Persistent.Zk20_Sound.MN9_ZK20_Shot_Break_Cue"),
                ("zk21_bomb", "MN9Game.Object_SeCommon.MN9_SE_bomb_Cue"),
                // MN9Gm23Pawn ShakeSoundCue (PlDistanceCameraShake); the start scene's cutter stopping
                ("gm23_shake", "MN9Game.Map07_Sound.Amb_Earthquake2_LP_Cue"),
                ("gm23_cutter_stop", "Map07_Mine08.Gm23_Sound.MN9_Gm23_Cutter_Stoping_LP_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
            for voice in 1..=17 {
                cues.push((
                    format!("bs04_voice{voice}"),
                    audio.cue(&[format!("{persistent}.Bs04_ACVoice_Cue.MN9_ACV_mic_{voice}_Cue")])?,
                ));
            }
        }
        if name == "prison" {
            // Zk34: Shell_Zk34SearchLight's SearchLightComponent, RepairEffectComponent
            super::effects::export(ctx, &[
                ("zk34_search", &["Map08_CallStage_Persistent00.Zk34_Effect.Particle.Zk34_Search"]),
                ("zk34_repair", &["Map08_CallStage_Persistent00.Zk34_Effect.Particle.zk34_restoration"]),
                // Item_CardKey's ParticleSystemComponent0
                ("card_key", &["Map08_CallStage_Persistent00.Itm_Effect.Particle.Itm09_pass"]),
                // MN9Pl02Pawn ExchangeEffectComponent; Pl02setSP_Exchange's PlayParticleEffect at 'Center'
                ("call_union", &["MN9Game.Pl02_Effect.Particle.pl02_union"]),
                ("spt02_reduction", &["MN9Game.Spt01_Effect.Particle.spt01_reduction"]),
                // MN9Zk36Pawn: Shell_Zk36SearchLight's particle, DeathEffect; the tomahawk's ProjEffects
                ("zk36_search", &["Map08_CallStage_Persistent00.Zk36_Effect.Particle.zk36_search"]),
                ("zk36_hit", &["Map08_CallStage_Persistent00.Zk36_Effect.Particle.zk36_hit"]),
                ("zk36_rotary", &["Map08_CallStage_Persistent00.Zk36_Effect.Particle.zk36_rotary"]),
                // MN9Zk35Pawn ExplosionTemplate; MN9Shell_Zk35Bomb OmenEffect
                ("zk35_explosion", &["Map08_CallStage_Persistent00.Zk35_Effect.Particle.zk35_Explosion"]),
                ("zk35_omen", &["Map08_CallStage_Persistent00.Zk35_Effect.Particle.zk35_Explosion_Omen"]),
                // MN9Bs11Pawn HowlingComponent, BrokenEyeComponent, PreyDamageEffect, CreateEffect (new eyes)
                ("bs11_howling", &["Map08_CallStage06b.Bs11_Effect.Particle.Bs11_Howling"]),
                ("bs11_eye_damage", &["Map08_CallStage06b.Bs11_Effect.Particle.bs11_EyeDamage"]),
                ("bs11_damage", &["Map08_CallStage06b.Bs11_Effect.Particle.Bs11_Damage"]),
                ("bs11_create", &["Map08_CallStage06b.Bs11_Effect.Particle.bs11_renaturation"]),
            ], &format!("{dir}/effects.bin"))?;
            // MN9Zk34Pawn ZK34_SeTbl[0..4], SearchLoopSe / RepairLoopSe
            for (key, value) in [
                ("zk34_dash", "Zk34_Sound.MN9_ZK34_attack_Cue"),
                ("zk34_open", "Zk34_Sound.MN9_ZK34_muzzle_open_Cue"),
                ("zk34_close", "Zk34_Sound.MN9_ZK34_muzzle_close_Cue"),
                ("zk34_back", "Zk34_Sound.MN9_ZK34_muzzle_back_Cue"),
                ("zk34_sight", "Zk34_Sound.MN9_ZK34_Enemy_Sight_Cue"),
                ("zk34_search", "Zk34_Sound.MN9_ZK34_Search_LP_Cue"),
                ("zk34_repair", "Zk34_Sound.MN9_ZK34_repair_LP_Cue"),
                // MN9Zk36Pawn SoundCueTbl / SensorLoopSe, MN9Shell_Zk36Tomahawk FlyingLoopSe
                ("zk36_detect", "Zk36_Sound.MN9_ZK36_Sensor_Detect_Cue"),
                ("zk36_ready", "Zk36_Sound.MN9_ZK36_Axe_Ready_Cue"),
                ("zk36_rolling", "Zk36_Sound.MN9_ZK36_Axe_Rolling_Cue"),
                ("zk36_throw", "Zk36_Sound.MN9_ZK36_Axe_Throw_Cue"),
                ("zk36_back", "Zk36_Sound.MN9_ZK36_Axe_back_Cue"),
                ("zk36_hit", "Zk36_Sound.MN9_ZK36_Hit_Axe_Cue"),
                ("zk36_sensor", "Zk36_Sound.MN9_ZK36_Sensor_LP_Cue"),
                ("zk36_fly", "Zk36_Sound.MN9_ZK36_Axe_Fly_LP_Cue"),
                // MN9Zk35Pawn ZK35_SeTbl[0..1]; MN9Shell_Zk35Bomb OmenLoopSe
                ("zk35_ready", "Zk35_Sound.MN9_ZK35_bite_ready_Cue"),
                ("zk35_bite", "Zk35_Sound.MN9_ZK35_bite_Cue"),
                ("zk35_omen", "Zk26_Sound.MN9_ZK26_laser_LP_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("{persistent}.{value}")])?));
            }
            // MN9Bs11Pawn BS11_SeTbl and its three loops (Gear / Call / Electric)
            for (key, value) in [
                ("bs11_foot", "Foot"),
                ("bs11_jump", "Jump"),
                ("bs11_land", "Land"),
                ("bs11_stick_wall", "Stick_Wall"),
                ("bs11_mouth_open", "Mouth_Open"),
                ("bs11_set_arm", "Set_Arm"),
                ("bs11_bite", "Bite"),
                ("bs11_eye_break", "Eye_Break"),
                ("bs11_eye_repair", "Eye_Repair"),
                ("bs11_bomb", "Bomb"),
                ("bs11_down", "Down"),
                ("bs11_stumble", "Stumble"),
                ("bs11_eat", "Eat"),
                ("bs11_gear", "Gear_LP"),
                ("bs11_call", "Call_LP"),
                ("bs11_electric", "Electric_LP"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("Map08_CallStage06b.Bs11_Sound.MN9_bs11_{value}_Cue")])?));
            }
            cues.push((
                "shield_reflect".to_owned(),
                audio.cue(&["MN9Game.Object_SeCommon.MN9_SE_reflect_Cue".to_owned()])?,
            ));
            // SubSeq_BossBattleEndScene: the elevator reaching its door (Map08_Sound cooked with the room or the map)
            let elevator = ["Map08_CallStage06b", persistent]
                .iter()
                .find_map(|p| audio.cue(&[format!("{p}.Map08_Sound.MN9_SE_Elevator_Stop_Cue")]).ok())
                .ok_or("MN9_SE_Elevator_Stop_Cue not found")?;
            cues.push(("elevator_stop".to_owned(), elevator));
            // SubSeq_ForcedBattle RedLightOn (alarm loop), MN9Npc03Pawn Keyboad_LP_Se, the after demo's monitor
            for (key, value) in [
                ("alert", "Map_Sound.MN9_Amb_Alert_LP_Cue"),
                ("npc03_keyboard", "Npc03_Sound.MN9_Npc03_Keyboad_LP_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("{persistent}.{value}")])?));
            }
            let monitor = [persistent, "Map08_CallStage06b"]
                .iter()
                .find_map(|p| audio.cue(&[format!("{p}.Map08_Sound.MN9_Monitor_Change_Cue")]).ok())
                .ok_or("MN9_Monitor_Change_Cue not found")?;
            cues.push(("monitor_change".to_owned(), monitor));
            // MN9Gm39Pawn SEUnLock / SEOpen
            for (key, value) in [
                ("gm39_unlock", "MN9Game.Gm39_Sound.MN9_Gm39_Unlock_Cue"),
                ("gm39_open", "MN9Game.Gm39_Sound.MN9_Gm39_Shutter_Open_Cue"),
                // MN9Pl02Pawn ReplaceSoundCue (PlayExchangeEffect); MN9Spt02Pawn SEExit (VernierOn)
                ("call_charge", "MN9Game.Pl02_Sound.MN9_PL2_Charge_Cue"),
                ("spt02_exit", "MN9Game.Spt01_Sound.MN9_Spt01_Fly_Away_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
        }
        if name == "factory" {
            // MN9Gm42Pawn SESwitchOn; MN9Gm53Pawn SEOpen / SEClose (factory.h)
            for (key, value) in [
                ("gm42_switch", "MN9Game.Gm42_Sound.MN9_Gm42_Switch_On_Cue"),
                ("gm53_open", "MN9Game.Gm53_Sound.MN9_Gm53_Shutter_Open_Cue"),
                ("gm53_close", "MN9Game.Gm53_Sound.MN9_Gm53_Shutter_Close_Cue"),
                // MN9Bs19Pawn SEOpen / SEClose / SeBomb, Bs19Battle's white fade (factory.h)
                ("bs19_open", "Map14_Factory_Persistent00.Bs19_Sound.MN9_bs19_Shutter_Open_Cue"),
                ("bs19_close", "Map14_Factory_Persistent00.Bs19_Sound.MN9_bs19_Shutter_Close_Cue"),
                ("bs19_bomb", "MN9Game.Object_SeCommon.MN9_SE_bomb_Cue"),
                ("white_fade", "Map14_Factory_Persistent00.GameSound.MN9_White_Fade_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
            // The cameos' SeTbl / SeTable entries their demo states play (src/factory_cameos.h)
            for (key, value) in [
                ("bs01_tackle", "Bs01_Sound.MN9_bs1_Tackle_Cue"),
                ("bs02_jump", "Bs02_Sound.MN9_bs2_Jump_Cue"),
                ("bs02_land", "Bs02_Sound.MN9_bs2_Land_Cue"),
                ("bs02_shot", "Bs02_Sound.MN9_SE_bs2_shot_Cue"),
                ("bs02_bound", "Bs02_Sound.MN9_bs2_bound_Cue"),
                ("bs03_bit_open", "Bs03_Sound.bs3_Bit_Deploy_Cue"),
                ("bs03_bit_erase", "Bs03_Sound.bs3_Bit_Erase_Cue"),
                ("bs03_charge", "Bs03_Sound.bs3_Charge_Cue"),
                ("bs04_drill_ready", "Bs04_Sound.MN9_bs4_Drill_Ready_Cue"),
                ("bs04_drill_shoot", "Bs04_Sound.MN9_bs4_Drill_Shoot_Cue"),
                ("bs04_drill_stick", "Bs04_Sound.MN9_bs4_Drill_Stick_Cue"),
                ("bs04_drill_back", "Bs04_Sound.MN9_bs4_Drill_Back_Cue"),
                ("bs05_land", "Bs05_Sound.MN9_SE_bs5_land_Cue"),
                ("bs05_shot", "Bs05_Sound.MN9_SE_bs5_shot_Cue"),
                ("bs05_missile", "Zk22_Sound.MN9_ZK22_missile_Cue"),
                ("bs05_jump", "Bs05_Sound.MN9_bs5_Jump_Cue"),
                ("bs06_move", "Bs06_Sound.MN9_bs6_Move_Cue"),
                ("bs07_fall", "Bs07_Sound.MN9_bs7_Falling_Slash_Cue"),
                ("bs07_slash_land", "Bs07_Sound.MN9_bs7_Slash_Land_Cue"),
                ("bs07_jump", "Bs07_Sound.MN9_bs7_Jump_Cue"),
                ("bs07_roll_end", "Bs07_Sound.MN9_bs7_Rolling_Slash_End_Cue"),
                ("bs07_land", "Bs07_Sound.MN9_bs7_Land_Cue"),
                ("bs08_set_arm", "Bs08_Sound.MN9_bs8_set_arm_Cue"),
                ("bs08_shot", "Bs08_Sound.MN9_bs8_shot_Cue"),
                ("bs08_bit_spread", "Bs08_Sound.MN9_bs8_bit_spread_Cue"),
                ("bs08_bit_reflect", "Bs08_Sound.MN9_bs8_bit_reflect_Cue"),
                ("bs18_explo", "Bs18_Sound.MN9_bs18_explo_Cue"),
                // SeDischargeLp, SeWaterLp, TurnCutLoopSe
                ("bs03_discharge", "Bs03_Sound.bs3_Discharge_LP_Cue"),
                ("bs02_water", "Bs02_Sound.MN9_bs2_water_LP_Cue"),
                ("bs07_roll", "Bs07_Sound.MN9_bs7_Rolling_Slash_LP_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("Map14_Factory_Persistent00.{value}")])?));
            }
            cues.push(("bs02_freeze".to_owned(), audio.cue(&["MN9Game.Object_SeCommon.MN9_SE_freeze_Cue".to_owned()])?));
            // Bs12 (factory_bs12.h): the guardian's BS12_GW_SeTbl / arm / head cues and loops, the system's
            // shutter and alarm, the missiles' blast.
            for (key, value) in [
                ("bs12_land", "MN9_bs12_Land_Cue"),
                ("bs12_tackle_herald", "MN9_bs12_Tackle_Herald_Cue"),
                ("bs12_tackle_herald2", "MN9_bs12_Tackle_Herald2_Cue"),
                ("bs12_wall_crash", "MN9_bs12_Gurd_Wall_Crash_Cue"),
                ("bs12_arm_up", "MN9_bs12_Arm_Up_Cue"),
                ("bs12_both_arm_down", "MN9_bs12_Both_Arm_Down_Cue"),
                ("bs12_both_arm_up", "MN9_bs12_Both_Arm_Up_Cue"),
                ("bs12_arm_docking", "MN9_bs12_Arm_Docking_Cue"),
                ("bs12_arm_attack", "MN9_bs12_Arm_Attack_Cue"),
                ("bs12_arm_herald", "MN9_bs12_Arm_Attack_Herald_Cue"),
                ("bs12_arm_loop", "MN9_bs12_Arm_Attack_LP_Cue"),
                ("bs12_arm_shock", "MN9_bs12_Arm_Shock_Wave_Cue"),
                ("bs12_arm_wall", "MN9_bs12_Arm_Wall_Crash_Cue"),
                ("bs12_arm_back", "MN9_bs12_Arm_Back_Cue"),
                ("bs12_arm_open", "MN9_bs12_Arm_Open_Cue"),
                ("bs12_missile_open", "MN9_bs12_Missile_Open_Cue"),
                ("bs12_missile_shot", "MN9_bs12_Missile_Shot_Cue"),
                ("bs12_missile_close", "MN9_bs12_Missile_Close_Cue"),
                ("bs12_disappear", "MN9_bs12_Disappear_Cue"),
                ("bs12_eye_open", "MN9_bs12_Eye_Shutter_Open_Cue"),
                ("bs12_eye_close", "MN9_bs12_Eye_Shutter_Close_Cue"),
                ("bs12_spark", "MN9_bs12_EF_Spark_LP_Cue"),
                ("bs12_electric", "MN9_bs12_EF_Electric_LP_Cue"),
                ("bs12_move_slow", "MN9_bs12_Move_Slow_LP_Cue"),
                ("bs12_move_fast", "MN9_bs12_Move_Fast_LP_Cue"),
                ("bs12_belt_slow", "MN9_bs12_Conveyer_Slow_LP_Cue"),
                ("bs12_belt_normal", "MN9_bs12_Conveyer_Normal_LP_Cue"),
                ("bs12_belt_fast", "MN9_bs12_Conveyer_Fast_LP_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[format!("Map14_Factory_page10.Bs12_Sound.{value}")])?));
            }
            for (key, value) in [
                ("bs12_alarm", "Bs19_Sound.MN9_bs19_Warning_Alarm_LP_Cue"),
                ("bs12_shutter_open", "Bs19_Sound.MN9_bs19_Shutter_Open_Cue"),
                ("bs12_shutter_close", "Bs19_Sound.MN9_bs19_Shutter_Close_Cue"),
            ] {
                let cue = ["Map14_Factory_page10", "Map14_Factory_Persistent00"]
                    .iter()
                    .find_map(|p| audio.cue(&[format!("{p}.{value}")]).ok())
                    .ok_or_else(|| format!("{value} not found"))?;
                cues.push((key.to_owned(), cue));
            }
            super::effects::export(ctx, &[
                // MN9Bs12Pawn WindowComponent / WindowWarningComponent / WindowDamageComponent ('screen'),
                // WeakPointComponent ('Eye')
                // WeakPointComponent's Bs12_Eye has a texture without mips (not exported)
                ("bs12_window", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_window"]),
                ("bs12_window_warning", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_window_warning"]),
                ("bs12_window_damage", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_window_damage"]),
                ("bs12_warning_damage", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_warning_damage"]),
                // MN9Bs12GroundWork RushComponent ('Center'), CanotActiveComponent ('West_Parts'), LandingEffect,
                // ExplosionEffect; the body's and arms' ExplosionEffect, MuzzleEffect; the arms' impacts
                ("bs12_dash", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_dash"]),
                ("bs12_stoppage", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_stoppage"]),
                ("bs12_stamp", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_stamp"]),
                ("bs12_break_leg", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_Gbreak_leg"]),
                ("bs12_break_bust", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_Gbreak_bust"]),
                ("bs12_break_arm", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_Gbreak_arm"]),
                ("bs12_muzzle", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_MuzzleFlash"]),
                ("bs12_knock", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_knock"]),
                ("bs12_impact", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_impact"]),
                ("bs12_jet", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_jet"]),
                ("bs12_light", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_light"]),
                ("bs12_light_damage", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_light_damage"]),
                ("bs12_smoke", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_smoke_M"]),
                ("bs12_missile_break", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs_Missile_break"]),
                // MN9Shell_Bs12BG_Panel (Bs12_BG_Panel's ProjFlightTemplate): the boss room's level emitters
                ("bs12_BackMonitor", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_BackMonitor"]),
                // Bs19_BattleThird_L / _R PillarDamageEffect[0..3] (Demo_3's damage steps, src/factory.h)
                ("bs12_pillar_damage", &["Map14_Factory_Persistent00.Bs12_Effect.Particle.bs12_pillar_damage"]),
                // MN9Bs07PawnDemo SpecialAttackParticleTemplate (Demo_3's EndDemo, src/factory_cameos.h)
                ("bs07_help_slash", &["Map14_Factory_Persistent00.Bs07_Effect.Particle.bs07_HelpSlash"]),
                ("bs02_factory_shell", &["Map14_Factory_Persistent00.bs02_Effect.Particle.bs02_shell"]),
                // MN9Bs04PawnDemoStage14 SparkL / SparkREffectComponent; Npc08Pawn's stay, damage and explosion
                ("bs04_spark", &["Map14_Factory_Persistent00.Bs04_Effect.Particle.bs04_spark"]),
                ("bs18_weaken", &["Map14_Factory_Persistent00.Bs18_Effect.Particle.bs18_weaken"]),
                ("bs18_cutting", &["Map14_Factory_Persistent00.Bs18_Effect.Particle.bs18_cutting"]),
                ("bs18_death", &["Map14_Factory_Persistent00.Bs18_Effect.Particle.bs18_death"]),
            ], &format!("{dir}/effects.bin"))?;
        }
        if name == "colo" {
            let (updraft, cue) = super::colo::updraft(&ex, &mut audio)?;
            ctx.write(&format!("{dir}/updraft.bin"), &updraft)?;
            cues.push((super::colo::UPDRAFT_CUE.to_owned(), cue));
            super::effects::export_colosseum(ctx, COLO_EFFECTS, &format!("{dir}/effects.bin"))?;
            for (key, value) in [
                ("gm46_transform", "MN9Game.Gm46_Sound.MN9_Gm46_Transform_Cue"),
                ("gm46_regenerate", "MN9Game.Gm46_Sound.MN9_Gm46_Regenerate_Cue"),
                // MN9Shell_Zk40Piece FireSound / TranceSound / ExplosionSound
                ("zk40_piece_fire", "Map15_COLO_Persistent00.Zk40_Sound.MN9_ZK40_Debris_Attack_Cue"),
                ("zk40_piece_homing", "Map15_COLO_Persistent00.Zk40_Sound.MN9_ZK40_Debris_Homing_Cue"),
                ("zk40_piece_explode", "Map15_COLO_Persistent00.Zk40_Sound.MN9_ZK40_Shot_Explosion_Cue"),
                // MN9Bs13CloudPawn SeTable / loops, the worm's cues, the boss floor (MN9Gm45PawnBase SeTable)
                ("bs13_move_start", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Move_Start_Cue"),
                ("bs13_turn", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Turn_Cue"),
                ("bs13_mouth_open", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Mouth_Open_Cue"),
                ("bs13_xel_shot", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Xel_Parts_Shot_Cue"),
                ("bs13_xel_come_off", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Xel_Come_Off_Cue"),
                ("bs13_xel_wear", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Xel_Wear_Cue"),
                ("bs13_xel_wall", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Xel_Parts_Wall_Inout_Cue"),
                ("bs13_rush", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Rush_Cue"),
                ("bs13_bite", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Bite_Cue"),
                ("bs13_out", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Out_Cue"),
                ("bs13_discharge", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Xel_Discharge_LP_Cue"),
                ("bs13_absorb", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Absorb_Attack_LP_Cue"),
                ("bs13_floor_in", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Floor_In_Cue"),
                ("bs13_move_floor", "Map15_COLO12.Bs13A_Sound.MN9_bs13A_Move_Floor_Cue"),
                ("bs13b_appear_herald", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Appear_Herald_Cue"),
                ("bs13b_floor_apr_herald", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Floor_Apr_Herald_LP_Cue"),
                ("bs13b_roar_start", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_EF_Aura_Cue"),
                ("bs13b_floor_apr", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Floor_Apr_Cue"),
                ("bs13b_move", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Move_LP_Cue"),
                ("bs13b_wall_in", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Wall_In_Cue"),
                ("bs13b_herald", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Xel_Discharge_Herald_Cue"),
                ("bs13b_discharge", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Xel_Discharge_Cue"),
                ("bs13b_beam", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Big_Xel_Discharge_LP_Cue"),
                ("bs13b_open", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Xel_Open_Cue"),
                ("bs13b_close", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Xel_Close_Cue"),
                ("bs13b_out", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Out_Cue"),
                ("bs13b_sphere", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Sphere_Make_Cue"),
                ("bs13b_aura", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_EF_Aura2_LP_Cue"),
                ("bs13b_drop", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Trinity_Drop_Cue"),
                // The worm's CoreAppearLoopSe and DemoTrinity's OpenBudSe (the source spells it Punify).
                ("bs13b_core_loop", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Core_Apr_LP_Cue"),
                ("bs13b_purify", "Map15_COLO12.Bs13B_Sound.MN9_bs13B_Xel_Punify_Cue"),
                ("colo_quake", "Map15_COLO12.Map15_COLO_Sound.Amb_Earthquake_LP_Cue"),
                ("gm45_move_start", "MN9Game.Gm45_Sound.MN9_Gm45_Block_Move_St_Cue"),
                ("gm45_move_end", "MN9Game.Gm45_Sound.MN9_Gm45_Block_Move_End_Cue"),
                ("shield_reflect", "MN9Game.Object_SeCommon.MN9_SE_reflect_Cue"),
                // ElevatorBattle's SeqAct_PlaySound on the MN9Gm47Pawn elevator (src/colosseum.h)
                ("gm47_descent", "Map15_COLO_Persistent00.Map15_COLO_Sound.Amb_Descent_Floor_LP"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
        }
        if name == "wwb" {
            for (key, value) in [
                ("enemy_freeze", "MN9Game.Object_SeCommon.MN9_SE_freeze_Cue"),
                ("player_thaw", "MN9Game.Player_SeCommon.MN9_PL_Freeze_Out_Cue"),
                ("shield_reflect", "MN9Game.Object_SeCommon.MN9_SE_reflect_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
            // MN9Gm17IceBlockPawn BreakSoundCue / LandSoundCue
            for (key, value) in [
                ("ice_break", "Gm17_Sound.MN9_Gm17_Ice_Break_Cue"),
                ("ice_land", "Gm17_Sound.MN9_Gm17_Ice_Fall_Cue"),
                // First Pyrogen cameo (InterpData_12's Sound track).
                ("bs01_tackle", "Bs01_Sound.MN9_bs1_Tackle_Cue"),
                // Pyrogen's fire melting the ice (InterpData_1's InterpTrackSound, src/wwb_pyrogen.h)
                ("bs01_fire_blast", "Bs01_Sound.MN9_bs1_FireBlast_Cue"),
            ] {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("{persistent}.{value}")])?,
                ));
            }
            // MN9Shell_Bs16Ball PlayHitWallSe / the smash, Bs16 deaths (sublevel Map05_WWB09)
            for (key, value) in [
                ("bs16_hit", "Bs16_sound.MN9_bs16_Hit_Nut_Cue"),
                ("bs16_roll", "Bs16_sound.MN9_bs16_Rolling_Cue"),
                ("bs16_explode", "Bs16_sound.MN9_bs16_explo_Cue"),
            ] {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("Map05_WWB09.{value}")])?,
                ));
            }
            cues.push((
                "bs02_jump".to_owned(),
                audio.cue(&["Map05_WWB10_Sub02.Bs02_Sound.MN9_bs2_Jump_Cue".to_owned()])?,
            ));
            // MN9Bs02Pawn SeTable / voices (sublevel Map05_WWB13)
            for (key, value) in [
                ("bs02_shot", "Bs02_Sound.MN9_SE_bs2_shot_Cue"),
                ("bs02_land", "Bs02_Sound.MN9_bs2_Land_Cue"),
                ("bs02_bound", "Bs02_Sound.MN9_bs2_bound_Cue"),
                ("bs02_hammer", "Bs02_Sound.MN9_bs2_Fall_Fammer_Cue"),
                ("bs02_hammer_voice_a", "Bs02_ACVoice_cue.MN9_ACV_cryo_5_Cue"),
                ("bs02_hammer_voice_b", "Bs02_ACVoice_cue.MN9_ACV_cryo_6_Cue"),
                ("bs02_water", "Bs02_Sound.MN9_bs2_water_LP_Cue"),
                ("bs02_blizzard", "Bs02_Sound.bs2_blizzard_LP_Cue"),
                ("bs02_voice0", "Bs02_ACVoice_cue.MN9_ACV_cryo_1_Cue"),
                ("bs02_voice1", "Bs02_ACVoice_cue.MN9_ACV_cryo_2_Cue"),
                ("bs02_voice2", "Bs02_ACVoice_cue.MN9_ACV_cryo_3_Cue"),
                ("bs02_resorption_a", "Bs02_ACVoice_cue.MN9_ACV_cryo_10_Cue"),
                ("bs02_resorption_b", "Bs02_ACVoice_cue.MN9_ACV_cryo_11_Cue"),
            ] {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("Map05_WWB13.{value}")])?,
                ));
            }
            // Zk13 SeTable (fly out, head open, tackle), Zk14 spout, Zk15 floc grow / lost
            for (key, value) in [
                (
                    "zk13_fly",
                    "Map05_Enemy_Level02.Zk13_Sound.MN9_ZK13_Fly_Out_Cue",
                ),
                (
                    "zk13_open",
                    "Map05_Enemy_Level02.Zk13_Sound.MN9_ZK13_Head_Open_LP_Cue",
                ),
                (
                    "zk13_tackle",
                    "Map05_Enemy_Level02.Zk13_Sound.MN9_ZK13_Tackle_Cue",
                ),
                (
                    "zk14_spout",
                    "Map05_Enemy_Level10.Zk14_Sound.ZK14_waterspout_Cue",
                ),
                (
                    "zk15_grow",
                    "Map05_Enemy_Level02.Zk15_Sound.ZK15_floc_grow_Cue",
                ),
                (
                    "zk15_lost",
                    "Map05_Enemy_Level02.Zk15_Sound.ZK15_floc_lost_Cue",
                ),
            ] {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
        }
        if name == "egp" {
            // Map06_Lights: MapLightOffPlaySound on every area's lights-off.
            cues.push((
                "power_cut".to_owned(),
                audio.cue(&["Map06_Lights.Gm20_Sound.MN9_Gm20_Power_Cut_Cue".to_owned()])?,
            ));
            // The stage's own enemies (Map06_Enemy_Level03 cooks both).
            let sounds = [
                ("zk17_shot", "Zk17_Sound.ZK17_Shot_Cue"),
                ("zk17_electric", "Zk17_Sound.MN9_ZK17_Electric_LP_Cue"),
                ("zk18_open", "Zk18_Sound.ZK18_Open_Cue"),
                ("zk18_close", "Zk18_Sound.ZK18_Close_Cue"),
                ("zk18_discharge", "Zk18_Sound.ZK18_Discharge_Cue"),
                ("zk18_charge", "Zk18_Sound.ZK18_Charge_Cue"),
            ];
            for (key, value) in sounds {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("Map06_Enemy_Level03.{value}")])?,
                ));
            }
            // Zk16 (forced battle rooms) and the rooms' alarm (Map_Sound, SeqAct_PlaySound_9).
            let sounds = [
                ("zk16_land", "Zk16_Sound.ZK16_land_Cue"),
                ("zk16_move", "Zk16_Sound.MN9_ZK16_Move_Cue"),
                ("zk16_turn", "Zk16_Sound.MN9_ZK16_Turn_Cue"),
                // The foreground Zk16 swarm (MN9Gm22Pawn) and Brandish's cameo (SeqAct_Interp_4 / _17 / _1).
                ("gm22_herd", "Gm22_Sound.MN9_Gm22_Zk16_Herd_LP_Cue"),
                ("bs07_land", "Bs07_Sound.MN9_bs7_Land_Cue"),
                ("bs07_jump", "Bs07_Sound.MN9_bs7_Jump_Cue"),
                ("bs07_slash_loop", "Bs07_Sound.MN9_bs7_Rolling_Slash_LP_Cue"),
                ("bs07_slash_end", "Bs07_Sound.MN9_bs7_Rolling_Slash_End_Cue"),
            ];
            for (key, value) in sounds {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("{persistent}.{value}")])?,
                ));
            }
            cues.push((
                "alert".to_owned(),
                audio.cue(&["Map06_EGP06.Map_Sound.MN9_Amb_Alert_LP_Cue".to_owned()])?,
            ));
            // Dynatron (Map06_EGP13 cooks Bs03_Sound and its voices).
            let sounds = [
                ("bs03_bit_open", "Bs03_Sound.bs3_Bit_Deploy_Cue"),
                ("bs03_bit_set", "Bs03_Sound.bs3_Bit_Set_Cue"),
                ("bs03_bit_erase", "Bs03_Sound.bs3_Bit_Erase_Cue"),
                ("bs03_charge", "Bs03_Sound.bs3_Charge_Cue"),
                ("bs03_discharge", "Bs03_Sound.bs3_Discharge_LP_Cue"),
                ("bs03_center_move", "Bs03_Sound.bs3_Center_Move_Cue"),
                ("bs03_voice_shoot", "Bs03_ACVoice_cue.MN9_ACV_dyna_5_Cue"),
                ("bs03_voice_alert", "Bs03_ACVoice_cue.MN9_ACV_dyna_6_Cue"),
                (
                    "bs03_voice_discharge",
                    "Bs03_ACVoice_cue.MN9_ACV_dyna_8_Cue",
                ),
                ("bs03_voice_absorb", "Bs03_ACVoice_cue.MN9_ACV_dyna_12_Cue"),
                // The barrier move (StateBarrierMoveHerald / StateOpenBarrierBit / MN9Shell_Bs03Barrier).
                ("bs03_turn", "Bs03_Sound.bs3_Turn_LP_Cue"),
                ("bs03_barrier_loop", "Bs03_Sound.bs3_Barrier_LP_Cue"),
                ("bs03_barrier_hit", "Bs03_Sound.bs3_Barrier_Hit_Cue"),
                ("bs03_voice_barrier", "Bs03_ACVoice_cue.MN9_ACV_dyna_10_Cue"),
                ("bs03_voice_break", "Bs03_ACVoice_cue.MN9_ACV_dyna_11_Cue"),
            ];
            for (key, value) in sounds {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("Map06_EGP13.{value}")])?,
                ));
            }
        }
        // Every Zk03 archetype's FireSound (ZK03_BulletMissile); placed or spawned by a battle in any stage.
        cues.push((
            "zk03_fire".to_owned(),
            audio.cue(&["Map11_Enemy_Level02.Zk22_Sound.MN9_ZK22_missile_Cue".to_owned()])?,
        ));
        // The Oil Platform's gimmicks (src/oil_platform.h).
        if name == "oil" {
            let sounds = [
                ("gm15_shake", "MN9Game.Gm15_Sound.MN9_Gm15_Shake_Cue"),
                ("gm15_break", "MN9Game.Gm15_Sound.MN9_Gm15_Break_Cue"),
                (
                    "gm14_burning",
                    "MN9Game.Gm14_Sound.MN9_Gm14_Oil_Burning_LP_Cue",
                ),
                (
                    "gm16_fall",
                    "Map11_OIL_Persistent00.Gm16_Sound.Gm16_Chimney_Fall_Cue",
                ),
                (
                    "gm16_break",
                    "Map11_OIL_Persistent00.Gm16_Sound.MN9_Gm16_Chimney_Break_Cue",
                ),
                (
                    "gm48_explosion",
                    "Map11_OIL_Persistent00.Gm48_Sound.MN9_Gm48_Tank_Explosion_Cue",
                ),
                (
                    "zk10_flame",
                    "Map11_OIL_Persistent00.Zk10_Sound.MN9_ZK10_flame_LP_Cue",
                ),
                (
                    "zk11_bomb",
                    "Map11_OIL_Persistent00.Zk11_Sound.MN9_SE_ZK11_Bomb_Cue",
                ),
                (
                    "zk11_shot",
                    "Map11_OIL_Persistent00.Zk11_Sound.MN9_SE_ZK11_FireShot_Cue",
                ),
                (
                    "zk11_jump",
                    "Map11_OIL_Persistent00.Zk11_Sound.MN9_SE_ZK11_Jumpturn_Cue",
                ),
                (
                    "zk12_bomb",
                    "Map11_OIL_Persistent00.Zk12_Sound.MN9_ZK12_Bomb_Explo_Cue",
                ),
                (
                    "zk12_shot",
                    "Map11_OIL_Persistent00.Zk12_Sound.MN9_ZK12_Bomb_Shot_Cue",
                ),
                (
                    "zk12_roll",
                    "Map11_OIL_Persistent00.Zk12_Sound.MN9_ZK12_Bumup_Turn_Cue",
                ),
                (
                    "zk12_jump",
                    "Map11_OIL_Persistent00.Zk12_Sound.MN9_ZK12_Jump_Cue",
                ),
                (
                    "zk12_move",
                    "Map11_OIL_Persistent00.Zk12_Sound.MN9_ZK12_Move_LP_Cue",
                ),
                (
                    "zk12_tackle",
                    "Map11_OIL_Persistent00.Zk12_Sound.MN9_ZK12_Tackle_Cue",
                ),
                (
                    "zk12_turn",
                    "Map11_OIL_Persistent00.Zk12_Sound.MN9_ZK12_Turn_Cue",
                ),
                (
                    "zk12_bump",
                    "Map11_OIL_Persistent00.Zk12_Sound.MN9_ZK12_Wall_Crash_Cue",
                ),
                // MN9Bs01Pawn SeTable (Bs01_Battle), its shells' sounds, the fire walls' loop, AvType* voices
                (
                    "bs01_foot",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs1_Foot_Cue",
                ),
                (
                    "bs01_jump",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs1_Jump_Cue",
                ),
                (
                    "bs01_explosion_herald",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs01_Explosion_Herald_Cue",
                ),
                (
                    "bs01_explosion_run",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs01_Explosion_Herald_Run_Cue",
                ),
                (
                    "bs01_ground_beat",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs01_Ground_Beat_Cue",
                ),
                (
                    "bs01_tackle",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs1_Tackle_Cue",
                ),
                (
                    "bs01_aerial_herald",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs01_Aerial_Attack_Herald_Cue",
                ),
                (
                    "bs01_aerial_jump",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs01_Aerial_Attack_Jump_Cue",
                ),
                (
                    "bs01_aerial_land",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs01_Aerial_Attack_Land_Cue",
                ),
                (
                    "bs01_charge",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs01_Flamea_Charge2_Cue",
                ),
                (
                    "bs01_catch",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs1_Beck_Catch_Cue",
                ),
                (
                    "bs01_hellfire",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs1_HellFire_Cue",
                ),
                (
                    "bs01_land",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs1_Land_Cue",
                ),
                (
                    "bs01_lariat",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs1_Tackle_Attack_Cue",
                ),
                (
                    "bs01_blast",
                    "Map11_OIL_Persistent00.Bs01_Sound.MN9_bs1_FireBlast_Cue",
                ),
                (
                    "bs01_firewall",
                    "Map11_OIL_Persistent00.Map11_Sound.Amb_Flame_Pillar_LP_Cue",
                ),
                (
                    "bs01_voice1",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_1_Cue",
                ),
                (
                    "bs01_voice2",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_2_Cue",
                ),
                (
                    "bs01_voice3",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_3_Cue",
                ),
                (
                    "bs01_voice4",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_4_Cue",
                ),
                (
                    "bs01_voice5",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_5_Cue",
                ),
                (
                    "bs01_voice6",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_6_Cue",
                ),
                (
                    "bs01_voice7",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_7_Cue",
                ),
                (
                    "bs01_voice8",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_8_Cue",
                ),
                (
                    "bs01_voice9",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_9_Cue",
                ),
                (
                    "bs01_voice10",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_10_Cue",
                ),
                (
                    "bs01_voice11",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_11_Cue",
                ),
                (
                    "bs01_voice14",
                    "Map11_OIL_Persistent00.Bs01_ACVoice_cue.MN9_ACV_pyro_14_Cue",
                ),
            ];
            for (key, value) in sounds {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
        }
        // Countershade's room hunt and Oval Office (MN9Gm36Pawn and MN9Bs08Pawn).
        if name == "wh" {
            let sounds = [
                ("bs08_jump", "Bs08_Sound.MN9_bs8_Jump_Cue"),
                ("bs08_land", "Bs08_Sound.MN9_bs8_Land_Cue"),
                ("bs08_hide", "Bs08_Sound.MN9_bs8_Stealth_hide_Cue"),
                ("bs08_appear", "Bs08_Sound.MN9_bs8_Stealth_appear_Cue"),
                ("bs08_set_arm", "Bs08_Sound.MN9_bs8_set_arm_Cue"),
                ("bs08_shot", "Bs08_Sound.MN9_bs8_shot_Cue"),
                ("bs08_bit_spread", "Bs08_Sound.MN9_bs8_bit_spread_Cue"),
                ("bs08_bit_reflect", "Bs08_Sound.MN9_bs8_bit_reflect_Cue"),
                ("bs08_assault_reflect", "Bs08_Sound.MN9_bs8_EX_bit_reflect_Cue"),
                ("bs08_assault_loop", "Bs08_Sound.MN9_bs8_EX_bit_LP_Cue"),
                ("bs08_line", "Bs08_Sound.MN9_bs8_make_line_LP_Cue"),
                ("zk32_appear", "Zk32_Sound.MN9_SE_ZK32_Appear_Cue"),
                ("zk32_broken", "Zk32_Sound.MN9_SE_ZK32_Broken_Cue"),
                ("zk32_land", "Zk32_Sound.MN9_SE_ZK32_Land_Cue"),
                ("zk32_jump", "Zk32_Sound.MN9_ZK32_Jump_Cue"),
            ];
            for (key, value) in sounds {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("{persistent}.{value}")])?,
                ));
            }
            // MN9Gm37Parent GM37_LoopSeTbl: the laser nets' omen and death-line loops (src/capitol.h).
            for (key, value) in [
                ("gm37_ready", "MN9Game.Gm37_Sound.MN9_Gm37_Killnet_Ready_LP_Cue"),
                ("gm37_killnet", "MN9Game.Gm37_Sound.MN9_Gm37_Killnet_LP_Cue"),
            ] {
                cues.push((key.to_owned(), audio.cue(&[value.to_owned()])?));
            }
            // MN9Zk31Pawn Zk31_SeTbl / Zk31_LoopSeTbl.
            let zk31 = [
                ("zk31_appear", "Zk31_Sound.MN9_ZK31_Apr_Cue"),
                ("zk31_antenna_out", "Zk31_Sound.MN9_ZK31_Antenna_Out_Cue"),
                ("zk31_antenna_in", "Zk31_Sound.MN9_ZK31_Antenna_In_Cue"),
                ("zk31_hide", "Zk31_Sound.MN9_ZK31_Hide_Cue"),
                ("zk31_attack", "Zk31_Sound.MN9_ZK31_Electro_Attack_LP_Cue"),
            ];
            for (key, value) in zk31 {
                cues.push((
                    key.to_owned(),
                    audio.cue(&[format!("Map12_Enemy_Level03.{value}")])?,
                ));
            }
        }
        let mut music_tracks = match &music {
            Some(path) => audio.music_entries("stage", path)?,
            None => Vec::new(),
        };
        if name == "colo" {
            // The unnumbered cue uses this wave at .45 gain, without the numbered cues' pitch modulator.
            let intro_dash = audio.cue(&[format!("{persistent}.Pl01_Sound.MN9_dash_que")])
                .or_else(|_| audio.wave_cue("MN9Game.Pl01_Sound.MN9_dash", 0.45))?;
            cues.push(("colo_intro_dash".to_owned(), intro_dash));
            cues.push((
                "colo_cameo_rotor".to_owned(),
                audio.cue(&[format!("{persistent}.Bs06_Sound.MN9_bs6_MainRotor_LP_Cue")])?,
            ));
            music_tracks.extend(audio.music_entries("colo_ending", "Map15_COLO12.bgm_ending.Cue_BGM_Ending")?);
            for (key, cue) in [("bs13_demo", "Cue_BGM_LASTBOSSDEMO"), ("bs13_battle", "Cue_BGM_LASTBOSS"),
                               ("bs13_battle_lp", "Cue_BGM_LASTBOSS_LP")] {
                let path = format!("Map15_COLO12.bgm_lastboss.{cue}");
                music_tracks.extend(audio.music_entries(key, &path)?);
            }
        }
        if name == "ray" {
            // The forced battles' SeqAct_PlayMusicTrack cues (src/boss_bs20.h bs20_music); the stage boss plays the
            // main bank's boss_appear / boss.
            for (key, path) in [
                ("ray_theme", format!("{persistent}.BGM_RAY_THEME.Cue_BGM_RAY_THEME")),
                ("ray_boss", format!("{persistent}.BGM_RAY_BOSS.Cue_BGM_RAY_BOSS")),
            ] {
                music_tracks.extend(audio.music_entries(key, &path)?);
            }
        }
        ctx.write(
            &format!("{dir}/audio.bin"),
            &audio.write(&cues, &music_tracks, &[]),
        )?;
    }
    Ok(())
}
