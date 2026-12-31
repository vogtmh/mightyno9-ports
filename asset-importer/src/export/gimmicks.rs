//! Tutorial gimmicks: the breakable crates (tools/export_gimmicks.py) and the health pickups
//! (tools/export_items.py), each an MN9C character followed by placements.

use super::character::{
    export_character, Options, Override, Path, CHAR_BODY_DASH, CHAR_BODY_NORMAL, CHAR_BODY_SWOOP, CHAR_FORM_SHIFT,
};
use super::enemies::static_character;
use super::exporter::{fixed_value, int_at, object_value, Exporter};
use super::Context;
use crate::ue3::assets::StaticMesh;
use crate::ue3::package::{props_array, Value};

const PACKAGE: &str = "Map10_Tutorial_Persistent00";

pub fn run_crates(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(PACKAGE)?;
    let script = ex.res.package("MN9Game")?;
    let find = |path: &str| {
        script
            .lookup(path)
            .ok_or_else(|| format!("{path} not found"))
    };
    let defaults = script.read_object(find("Default__MN9Gm26Pawn")?)?.0;
    let smc_defaults = script
        .read_object(find("Default__MN9Gm26Pawn.MyStaticMeshComponent")?)?
        .0;
    let arch_index = pkg
        .lookup("Gm26_Archetype.Gm26_TypeWood")
        .ok_or("Gm26_TypeWood not found")?;
    let arch = pkg.read_object(arch_index)?.0;
    let comp = pkg.read_object(object_value(&arch, "StaticMesh"))?.0;
    let (mp, mi) = ex.resolve_some(&pkg, object_value(&comp, "StaticMesh"))?;
    let mesh = StaticMesh::read(&mp, mi)?;
    let mesh_z = fixed_value(&smc_defaults, "Translation").map_or(0.0, |t| t[2]);
    let material = int_at(comp.raw("Materials").ok_or("crate without materials")?, 4);
    let (hp, hi) = ex.resolve_some(&pkg, material)?;
    let mc = ex.material_chain(&hp, hi)?;
    let base = mc.base();
    let base_tex = ex.material_textures(&base.package, base.index)?;
    let Some(Some((np, ni))) = base_tex.get("T_MiB_Container00").cloned() else {
        return Err("crate material without T_MiB_Container00".into());
    };
    let (bp, bi) = mc
        .textures
        .get("Broken")
        .cloned()
        .ok_or("crate material without Broken")?;
    let normal = ex.diffuse_texture(&np, ni)?;
    let broken = ex.diffuse_texture(&bp, bi)?;
    let mut crates = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) != "MN9Gm26Pawn" || e.archetype != arch_index {
            continue;
        }
        if let Some(location) = fixed_value(&pkg.read_object(offset as i32 + 1)?.0, "Location") {
            crates.push([location[0] as f32, location[1] as f32, location[2] as f32]);
        }
    }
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
    out.extend_from_slice(b"MN9G");
    out.extend_from_slice(&1u32.to_le_bytes());
    out.extend_from_slice(&(crates.len() as u32).to_le_bytes());
    let half_width = if hi[1] > -lo[1] { hi[1] } else { -lo[1] };
    let z = mesh_z as f32;
    for v in [half_width, lo[2] + z, hi[2] + z, z] {
        out.extend_from_slice(&v.to_le_bytes());
    }
    for key in ["HealthMax", "BreakTexHealth"] {
        out.extend_from_slice(&(defaults.number(key).unwrap_or(8.0) as i32).to_le_bytes());
    }
    for location in crates {
        for v in location {
            out.extend_from_slice(&v.to_le_bytes());
        }
    }
    ctx.write("crates.bin", &out)
}

pub fn run_items(ctx: &Context) -> Result<(), String> {
    let levels: Vec<String> = [
        "Map10_TUT01",
        "Map10_TUT02",
        "Map10_TUT03",
        "Map10_TUT04",
        "Map10_TUT05",
        "Map10_TUT06",
        "Map10_TUT07",
    ]
    .iter()
    .map(|s| s.to_string())
    .collect();
    // The City's robots and restart triggers: the persistent map and its streamed levels.
    let robots = Exporter::new(&ctx.resolver, 256, ctx.quality).level_packages(PACKAGE)?;
    ctx.write("items.bin", &export_items(ctx, &levels, &robots, Some(&robots))?)
}

/// gm29.bin: the propeller hook Beck hangs from (MN9HangableActor, Default__MN9HangableActor.MyMesh) with its
/// spinning propeller clip.
pub fn run_hook(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let script = ex.res.package("MN9Game")?;
    let out = export_character(
        &mut ex,
        &script,
        &[Path::main("Gm29_Model.Mesh.G_MN_DriftHang00")],
        &[(Path::main("Gm29_Motion.A_G_MN_DriftHang00"), Vec::new())],
        &[],
        &Options {
            base_alpha: true,
            photon: Some(vec![1.0; 3]),
            ..Options::default()
        },
    )?;
    ctx.write("gm29.bin", &out)?;
    for (file, mesh, animation) in [
        ("gm29twin.bin", "G_MN_DriftHangTwin00", "Gm29_DriftHang00Twin_AnimSet"),
        ("gm29event.bin", "G_MN_DriftHangEvent00", "Gm29_DriftHang00Event_AnimSet"),
    ] {
        let package = "Map09_RT_Persistent00";
        let out = export_character(
            &mut ex,
            &script,
            &[Path::other(package, format!("Gm29_Model.Mesh.{mesh}"))],
            &[(Path::other(package, format!("Gm29_Motion.{animation}")), Vec::new())],
            &[],
            &Options {
                base_alpha: true,
                conjugate_bind: false,
                photon: Some(vec![1.0; 3]),
                ..Options::default()
            },
        )?;
        ctx.write(file, &out)?;
    }
    Ok(())
}

const ONE_UP_BODY: u32 = 5 << CHAR_FORM_SHIFT; // Particle only; no character mesh section.

/// items.bin: the health pickup meshes (and the AcXel speed pickup's, if `levels` place one) plus an MN9I tail of the
/// placements in `levels`; with `robots` (the levels to search), the patch support robots' drop meshes and an MN9S
/// section (see `support_robots`). A record's body selects its mesh and its kind (src/items.h), its heal is the
/// archetype's ItemToGive1. `one_up_levels` includes the persistent and streamed maps; City keeps its original
/// narrower search for legacy pickups so their population and ordinals don't change.
pub(super) fn export_items(
    ctx: &Context,
    levels: &[String],
    one_up_levels: &[String],
    robots: Option<&[String]>,
) -> Result<Vec<u8>, String> {
    // (archetype, section flag, mesh, mesh copy): the robots' drops Item_HealthL / Stock2 / Attack / Defense take a
    // form bit (no body bit), Attack and Defense further copies of Item_Speed's mesh with their own material.
    const KINDS: [(&str, u32, &str, u8); 7] = [
        ("PickupItem.Item_HealthM", CHAR_BODY_NORMAL, "Itm_model.Mesh.Item_XelM", 0),
        ("PickupItem.Item_HealthS", CHAR_BODY_DASH, "Itm_model.Mesh.Item_XelS", 0),
        // ItemType Item_Speed: GiveTo -> StartResorptionEffect(1, ItemToGive1).
        ("PickupItem.Item_Speed", CHAR_BODY_SWOOP, "Itm_model.Mesh.Item_Xel", 0),
        ("PickupItem.Item_HealthL", 1 << CHAR_FORM_SHIFT, "Itm_model.Mesh.Item_XelL", 0),
        ("PickupItem.Item_Stock2", 2 << CHAR_FORM_SHIFT, "Itm_model.Mesh.Item_Stock", 0),
        ("PickupItem.Item_Attack", 3 << CHAR_FORM_SHIFT, "Itm_model.Mesh.Item_Xel", 1),
        ("PickupItem.Item_Defense", 4 << CHAR_FORM_SHIFT, "Itm_model.Mesh.Item_Xel", 2),
    ];
    let mesh_path = |k: usize| Path::main_copy(KINDS[k].2, KINDS[k].3);
    const CYLINDER_RADIUS: f64 = 22.0;
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let script = ex.res.package("MN9Game")?;
    struct Kind {
        body: u32,
        heal: i32,
        scale: f64,
        yaw: f64,
        radius: f64,
        height: f64,
        material: i32,
        lift: f64,
    }
    let mut kinds = Vec::new();
    for (name, body, _, _) in KINDS {
        let arch = script
            .read_object(
                script
                    .lookup(name)
                    .ok_or_else(|| format!("{name} not found"))?,
            )?
            .0;
        let comp = script.read_object(object_value(&arch, "Mesh"))?.0;
        let cyl = script
            .read_object(object_value(&arch, "CollisionComponent"))?
            .0;
        kinds.push((
            name,
            Kind {
                body,
                heal: arch.number("ItemToGive1").unwrap_or(0.0) as i32,
                scale: comp.number("Scale").unwrap_or(1.0),
                yaw: fixed_value(&comp, "Rotation").map_or(0.0, |r| r[1]),
                radius: cyl.number("CollisionRadius").unwrap_or(CYLINDER_RADIUS),
                height: cyl.number("CollisionHeight").unwrap_or(CYLINDER_RADIUS),
                material: comp.raw("Materials").map_or(0, |raw| int_at(raw, 4)),
                lift: fixed_value(&comp, "Translation").map_or(0.0, |t| t[2]),
            },
        ));
    }
    let mut items = Vec::new();
    for level in levels {
        let pkg = ex.res.package(level)?;
        for (offset, e) in pkg.exports.iter().enumerate() {
            if pkg.class_of(e) != "MN9PickupItem" || e.archetype == 0 {
                continue;
            }
            let (ap, ai) = ex.resolve_some(&pkg, e.archetype)?;
            let arch = ap.full_path(ai);
            let props = pkg.read_object(offset as i32 + 1)?.0;
            let Some(kind) = kinds.iter().position(|(name, _)| *name == arch) else {
                continue;
            };
            let Some(location) = fixed_value(&props, "Location") else {
                continue;
            };
            let yaw = fixed_value(&props, "Rotation").map_or(0.0, |r| r[1]);
            items.push((kind, location, yaw));
        }
    }
    items.sort_by(|a, b| a.1[1].total_cmp(&b.1[1]));
    // The health meshes always, the robots' drops with robots, the others only where placed.
    let used: Vec<usize> = (0..KINDS.len())
        .filter(|&k| k < 2 || robots.is_some() || items.iter().any(|item| item.0 == k))
        .collect();
    let meshes: Vec<Path> = used.iter().map(|&k| mesh_path(k)).collect();
    let options = Options {
        arm_flags: used.iter().map(|&k| (mesh_path(k), KINDS[k].1)).collect(),
        mesh_material_overrides: used
            .iter()
            .filter(|&&k| k >= 2 && kinds[k].1.material != 0)
            .map(|&k| (mesh_path(k), 0, Override::Ref(script.clone(), kinds[k].1.material)))
            .collect(),
        ..Options::default()
    };
    let mut out = export_character(
        &mut ex,
        &script,
        &meshes,
        &[(Path::main("Itm_Motion.Itm_AnimSet"), Vec::new())],
        &[],
        &options,
    )?;
    out.extend_from_slice(b"MN9I");
    out.extend_from_slice(&1u32.to_le_bytes());
    let one_ups = placed_one_ups(&ex, one_up_levels)?;
    out.extend_from_slice(&((items.len() + one_ups.len()) as u32).to_le_bytes());
    let mut record = |body: u32, heal: i32, values: [f64; 7]| {
        out.extend_from_slice(&body.to_le_bytes());
        out.extend_from_slice(&heal.to_le_bytes());
        for v in values {
            out.extend_from_slice(&(v as f32).to_le_bytes());
        }
    };
    for (kind, location, yaw) in items {
        let k = &kinds[kind].1;
        let angle = (yaw + k.yaw) / 65536.0 * std::f64::consts::TAU;
        record(k.body, k.heal, [
            location[0],
            location[1],
            location[2] + k.lift,
            k.radius,
            k.height,
            k.scale,
            angle,
        ]);
    }
    // Append rather than interleave: leave every legacy placement ordinal intact for saved stage state.
    for (pos, radius, height) in one_ups {
        record(ONE_UP_BODY, 0, [pos[0], pos[1], pos[2], radius, height, 1.0, 0.0]);
    }
    if let Some(robot_levels) = robots {
        let kinds: Vec<(&str, u32, i32, [f64; 4])> = kinds
            .iter()
            .map(|(name, k)| {
                let yaw = k.yaw / 65536.0 * std::f64::consts::TAU;
                (*name, k.body, k.heal, [k.radius, k.height, k.scale, yaw])
            })
            .collect();
        support_robots(&mut ex, robot_levels, &kinds, &mut out)?;
    }
    Ok(out)
}

type OneUpPlacement = ([f64; 3], f64, f64);

fn placed_one_ups(ex: &Exporter, levels: &[String]) -> Result<Vec<OneUpPlacement>, String> {
    let mut items = Vec::new();
    for level in levels {
        let pkg = ex.res.package(level)?;
        for (offset, e) in pkg.exports.iter().enumerate() {
            if pkg.class_of(e) != "MN9PickupItem" || e.archetype == 0 {
                continue;
            }
            let (ap, ai) = ex.resolve_some(&pkg, e.archetype)?;
            if ap.full_path(ai) != "PickupItem.Item_1Up" {
                continue;
            }
            let props = pkg.read_object(offset as i32 + 1)?.0;
            let Some(pos) = fixed_value(&props, "Location").and_then(|v| <[f64; 3]>::try_from(v).ok()) else {
                continue;
            };
            let arch = ap.read_object(ai)?.0;
            let (cp, ci) = ex.resolve_some(&ap, object_value(&arch, "CollisionComponent"))?;
            let cyl = cp.read_object(ci)?.0;
            let local = ex.resolve(&pkg, object_value(&props, "CollisionComponent"))?
                .map(|(p, i)| p.read_object(i).map(|(props, _)| props)).transpose()?;
            let extent = |key| {
                local.as_ref().and_then(|p| p.number(key)).or_else(|| cyl.number(key)).unwrap_or(60.0)
            };
            items.push((pos, extent("CollisionRadius"), extent("CollisionHeight")));
        }
    }
    items.sort_by(|a, b| a.0[1].total_cmp(&b.0[1]));
    Ok(items)
}

/// MN9S v2: the patch support robots (MN9Spt01Pawn_Place / _Retry) and their drop tables; the runtime picks the
/// phase (src/support_npc.h: SelectPhase at the port's Normal, the original's lowest difficulty, with SupportForClear
/// on). Layout: version 2; the eight ESptDropItem slots (ItemArchetype[n]: body (0 = not ported: Item_1UpFromSpt01),
/// heal, radius, height, scale, yaw); the eleven tables (Place Phase1Boss, Phase2..5 Normal / Boss, Retry Phase4,
/// Phase5: count, then slot and DropRate); the robots (Location, yaw, PlayerSearchRadius, TargetOffsetZ, the Y from
/// which a restart finds a Place robot gone (RestartID >= ExtraCost: its restart trigger's near edge), the Y range of
/// restarts a Retry robot comes on (RestartID == ExtraCost), flags: 1 bBoss, 2 Retry).
fn support_robots(
    ex: &mut Exporter,
    levels: &[String],
    kinds: &[(&str, u32, i32, [f64; 4])],
    out: &mut Vec<u8>,
) -> Result<(), String> {
    const SLOTS: usize = 8;  // ESptDropItem SDI_HealthS .. SDI_1Up
    const DROP_ITEMS: [&str; SLOTS] = [
        "SDI_HealthS",
        "SDI_HealthL",
        "SDI_HealthFull",
        "SDI_Stock",
        "SDI_Power",
        "SDI_Speed",
        "SDI_Shield",
        "SDI_1Up",
    ];
    const TABLES: [(&str, &str); 11] = [
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase1Boss"),
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase2Normal"),
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase2Boss"),
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase3Normal"),
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase3Boss"),
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase4Normal"),
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase4Boss"),
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase5Normal"),
        ("Default__MN9Spt01Pawn_Place", "DropTable_Phase5Boss"),
        ("Default__MN9Spt01Pawn_Retry", "DropTable_Phase4"),
        ("Default__MN9Spt01Pawn_Retry", "DropTable_Phase5"),
    ];
    let script = ex.res.package("MN9Game")?;
    let read = |path: &str| -> Result<_, String> {
        let index = script
            .lookup(path)
            .ok_or_else(|| format!("{path} not found"))?;
        Ok(script.read_object(index)?.0)
    };
    let pawn = read("Default__MN9Spt01Pawn")?;
    let place = read("Default__MN9Spt01Pawn_Place")?;
    let retry = read("Default__MN9Spt01Pawn_Retry")?;
    out.extend_from_slice(b"MN9S");
    out.extend_from_slice(&2u32.to_le_bytes());
    out.extend_from_slice(&(SLOTS as u32).to_le_bytes());
    for slot in 0..SLOTS {
        let key = if slot == 0 {
            "ItemArchetype".to_string()
        } else {
            format!("ItemArchetype[{slot}]")
        };
        let archetype = object_value(&pawn, &key);
        let path = if archetype != 0 {
            let (ap, ai) = ex.resolve_some(&script, archetype)?;
            ap.full_path(ai)
        } else {
            String::new()
        };
        let (body, heal, v) = kinds
            .iter()
            .find(|k| k.0 == path)
            .map_or((0, 0, [0.0; 4]), |k| (k.1, k.2, k.3));
        out.extend_from_slice(&body.to_le_bytes());
        out.extend_from_slice(&heal.to_le_bytes());
        for x in v {
            out.extend_from_slice(&(x as f32).to_le_bytes());
        }
    }
    out.extend_from_slice(&(TABLES.len() as u32).to_le_bytes());
    for (owner, name) in TABLES {
        let props = if owner.ends_with("_Retry") { &retry } else { &place };
        let raw = props.raw(name).ok_or_else(|| format!("{owner} has no {name}"))?;
        let entries = props_array(&script.names, raw)?;
        out.extend_from_slice(&(entries.len() as u32).to_le_bytes());
        for entry in entries {
            let item = match entry.get("DropItem") {
                Some(Value::Enum(name)) | Some(Value::Name(name)) => name.clone(),
                _ => DROP_ITEMS[0].to_string(),
            };
            let slot = DROP_ITEMS
                .iter()
                .position(|n| *n == item)
                .ok_or_else(|| format!("unknown drop item {item}"))?;
            out.extend_from_slice(&(slot as u32).to_le_bytes());
            out.extend_from_slice(&(entry.number("DropRate").unwrap_or(0.0) as f32).to_le_bytes());
        }
    }
    let default_yaw = fixed_value(&pawn, "Rotation").map_or(0.0, |r| r[1]);
    let search = place.number("PlayerSearchRadius").unwrap_or(900.0);
    let place_z = place.number("TargetOffsetZ").unwrap_or(0.0);
    let retry_z = retry.number("TargetOffsetZ").unwrap_or(0.0);
    let mut triggers = Vec::new();
    let mut found = Vec::new();
    for level in levels {
        let pkg = ex.res.package(level)?;
        for (offset, e) in pkg.exports.iter().enumerate() {
            let class = pkg.class_of(e);
            if !matches!(
                class,
                "MN9Spt01Pawn_Place" | "MN9Spt01Pawn_Retry" | "MN9RestartTrigger" | "PlayerStart"
            ) {
                continue;
            }
            let props = pkg.read_object(offset as i32 + 1)?.0;
            let Some(location) = fixed_value(&props, "Location") else {
                continue;
            };
            let cost = props.number("ExtraCost").unwrap_or(0.0);
            if class == "PlayerStart" {
                // The restart point of RestartID ExtraCost (Kismet sets some without a trigger); 100+ are boss starts.
                if cost < 100.0 {
                    triggers.push((cost, location[1] - 64.0));
                }
            } else if class == "MN9RestartTrigger" {
                let mut cylinder = object_value(&props, "CylinderComponent");
                if cylinder == 0 {
                    cylinder = object_value(&props, "CollisionComponent");
                }
                let radius = if cylinder > 0 {
                    pkg.read_object(cylinder)?
                        .0
                        .number("CollisionRadius")
                        .unwrap_or(64.0)
                } else {
                    64.0
                };
                triggers.push((cost, location[1] - radius));
            } else {
                let yaw = fixed_value(&props, "Rotation").map_or(default_yaw, |r| r[1]);
                let boss = matches!(props.get("bBoss"), Some(Value::Bool(true)));
                found.push((location, yaw, cost, boss, class == "MN9Spt01Pawn_Retry"));
            }
        }
    }
    // The nearest restart trigger with at least this ExtraCost (a restart there has RestartID >= cost).
    let first_at = |cost: f64| {
        triggers
            .iter()
            .filter(|(c, _)| *c >= cost)
            .map(|(_, y)| *y)
            .fold(f64::INFINITY, f64::min)
    };
    found.sort_by(|a, b| a.0[1].total_cmp(&b.0[1]));
    out.extend_from_slice(&(found.len() as u32).to_le_bytes());
    let finite = |y: f64, otherwise: f64| if y.is_finite() { y } else { otherwise };
    for (location, yaw, cost, boss, is_retry) in found {
        let angle = yaw / 65536.0 * std::f64::consts::TAU;
        let gone = finite(first_at(cost), 1e30);
        let (from, until) = if is_retry {
            (if cost <= 0.0 { -1e30 } else { gone }, finite(first_at(cost + 0.5), 1e30))
        } else {
            (0.0, 0.0)
        };
        for x in [
            location[0],
            location[1],
            location[2],
            angle,
            search,
            if is_retry { retry_z } else { place_z },
            if is_retry { 1e30 } else { gone },
            from,
            until,
        ] {
            out.extend_from_slice(&(x as f32).to_le_bytes());
        }
        out.extend_from_slice(&(u32::from(boss) | (u32::from(is_retry) << 1)).to_le_bytes());
    }
    Ok(())
}

