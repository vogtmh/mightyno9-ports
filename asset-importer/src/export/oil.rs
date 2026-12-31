//! The Oil Platform (Map11_OIL) -> stages/oil/oil.bin (MN9o): its scripted gimmicks.
//!
//! v1: the moving footholds (MN9Gm01Pawn, PHYS_Interpolating). Gm01MoveEvent (SeqEvent_LevelLoaded) plays one
//! SeqAct_Interp per foothold; its Completed / Reversed outputs (ActivateDelay) reverse / replay it, so each foothold
//! ping-pongs along its IMF_RelativeToInitial track (one loops). u32 count; per foothold: char[32] mover name (the
//! actor's), u32 looping, f32 length (InterpLength), f32 hold (the outputs' ActivateDelay), u32 key count, keys of
//! 44 bytes (f32 time, f32 x3 value relative to the first key, f32 x3 arrive, f32 x3 leave, u32 mode 0 constant,
//! 1 linear, 2 curve).
//!
//! v2 appends the oil puddles (MN9Gm14Pawn, ignited by HE_Fire shells): u32 count, then f32 y, f32 z each (by y).
//! v4 retains v3's initial pause flags and appends the MN9Gm16Volume impact boxes:
//! u32 count, then f32 center[3], half_extent[3] per box.

use super::exporter::{fixed_value, int_array, name_value, object_value, Exporter};
use crate::ue3::package::{props_array, props_struct, Package, Props};

pub const PERSISTENT: &str = "Map11_OIL_Persistent00";

fn links(pkg: &Package, raw: Option<&[u8]>) -> Vec<Props> {
    raw.and_then(|raw| props_array(&pkg.names, raw).ok())
        .unwrap_or_default()
}

fn put(out: &mut Vec<u8>, bytes: &[u8]) {
    out.extend_from_slice(bytes);
}

fn variables(pkg: &Package, props: &Props, desc: &str) -> Vec<i32> {
    links(pkg, props.raw("VariableLinks"))
        .into_iter()
        .filter(|link| name_value(link, "LinkDesc").as_deref() == Some(desc))
        .flat_map(|link| int_array(link.raw("LinkedVariables").unwrap_or(&[])))
        .collect()
}

fn padded(text: &str, size: usize) -> Vec<u8> {
    let mut out = text.as_bytes().to_vec();
    out.resize(size, 0);
    out
}

/// The Matinee-moved footholds: (actor name, looping, length, hold, keys).
fn footholds(pkg: &Package, binding: &str) -> Result<Vec<(String, bool, f64, f64, Vec<Props>)>, String> {
    let mut out = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) != "SeqAct_Interp" {
            continue;
        }
        let index = offset as i32 + 1;
        let props = pkg.read_object(index)?.0;
        let mut actors = Vec::new();
        for actor_var in variables(pkg, &props, binding) {
            let actor = object_value(&pkg.read_object(actor_var)?.0, "ObjValue");
            if actor > 0 && pkg.class_of(pkg.export(actor)) == "MN9Gm01Pawn" {
                actors.push(actor);
            }
        }
        if actors.is_empty() {
            continue;
        }
        let Some(&data) = variables(pkg, &props, "Data").first() else {
            return Err("oil: foothold Matinee without data".into());
        };
        let data_props = pkg.read_object(data)?.0;
        let length = data_props.number("InterpLength").unwrap_or(5.0);
        let looping = matches!(props.get("bLooping"), Some(crate::ue3::package::Value::Bool(true)));
        let hold = links(pkg, props.raw("OutputLinks"))
            .iter()
            .find(|l| name_value(l, "LinkDesc").as_deref() == Some("Completed"))
            .and_then(|l| l.number("ActivateDelay"))
            .unwrap_or(0.0);
        let mut keys = None;
        for group in int_array(data_props.raw("InterpGroups").unwrap_or(&[])) {
            for track in int_array(pkg.read_object(group)?.0.raw("InterpTracks").unwrap_or(&[])) {
                if pkg.class_of(pkg.export(track)) != "InterpTrackMove" {
                    continue;
                }
                let tprops = pkg.read_object(track)?.0;
                if name_value(&tprops, "MoveFrame").as_deref() != Some("IMF_RelativeToInitial") {
                    return Err("oil: foothold track not relative to initial".into());
                }
                let curve = props_struct(&pkg.names, tprops.raw("PosTrack").ok_or("oil: no PosTrack")?)?;
                keys = Some(links(pkg, curve.raw("Points")));
            }
        }
        let keys = keys.ok_or("oil: foothold Matinee without a move track")?;
        if keys.is_empty() {
            return Err("oil: empty foothold track".into());
        }
        for actor in actors {
            out.push((pkg.object_name(actor).to_owned(), looping, length, hold, keys.clone()));
        }
    }
    out.sort_by(|a, b| a.0.cmp(&b.0));
    Ok(out)
}

fn write_footholds(
    pkg: &Package,
    binding: &str,
    expected: usize,
    version: u32,
    initially_active: Option<&[&str]>,
) -> Result<Vec<u8>, String> {
    let mut out = b"MN9o".to_vec();
    put(&mut out, &version.to_le_bytes());
    let holds = footholds(pkg, binding)?;
    if holds.len() != expected {
        return Err(format!("{binding}: {} footholds, expected {expected}", holds.len()));
    }
    put(&mut out, &(holds.len() as u32).to_le_bytes());
    for (name, looping, length, hold, keys) in &holds {
        put(&mut out, &padded(name, 32));
        put(&mut out, &u32::from(*looping).to_le_bytes());
        put(&mut out, &(*length as f32).to_le_bytes());
        put(&mut out, &(*hold as f32).to_le_bytes());
        put(&mut out, &(keys.len() as u32).to_le_bytes());
        let first = fixed_value(&keys[0], "OutVal").ok_or("oil: key without OutVal")?;
        for key in keys {
            let mode = match name_value(key, "InterpMode").as_deref() {
                Some("CIM_Constant") => 0u32,
                Some("CIM_Linear") => 1,
                _ => 2,
            };
            put(&mut out, &(key.number("InVal").unwrap_or(0.0) as f32).to_le_bytes());
            let value = fixed_value(key, "OutVal").ok_or("oil: key without OutVal")?;
            for c in 0..3 {
                put(&mut out, &((value[c] - first[c]) as f32).to_le_bytes());
            }
            for field in ["ArriveTangent", "LeaveTangent"] {
                let v = fixed_value(key, field).unwrap_or(vec![0.0; 3]);
                for c in &v[..3] {
                    put(&mut out, &(*c as f32).to_le_bytes());
                }
            }
            put(&mut out, &mode.to_le_bytes());
        }
        if version >= 3 {
            let paused = initially_active.is_some_and(|names| !names.contains(&name.as_str()));
            put(&mut out, &u32::from(paused).to_le_bytes());
        }
    }
    Ok(out)
}

pub fn write_mine_footholds(ex: &Exporter) -> Result<Vec<u8>, String> {
    let pkg = ex.res.package("Map07_Mine_Persistent00")?;
    let mut out = write_footholds(&pkg, "Gm01", 7, 3, Some(&["MN9Gm01Pawn_9", "MN9Gm01Pawn_14"]))?;
    put(&mut out, &0u32.to_le_bytes());
    Ok(out)
}

/// The Robot Factory's two Gimmicks.MoveLift_* footholds (bound as Gm15Move, ping-ponging from level load).
pub fn write_factory_footholds(ex: &Exporter) -> Result<Vec<u8>, String> {
    let pkg = ex.res.package("Map14_Factory_Persistent00")?;
    let mut out = write_footholds(&pkg, "Gm15Move", 2, 3, None)?;
    put(&mut out, &0u32.to_le_bytes());
    Ok(out)
}

/// A challenge map's Gm01 footholds (CH_SINGLE_04: one, bound as Gm15Move, the Factory's ping-pong template).
pub fn write_challenge_footholds(ex: &Exporter, map: &str, expected: usize) -> Result<Vec<u8>, String> {
    let pkg = ex.res.package(map)?;
    let mut out = write_footholds(&pkg, "Gm15Move", expected, 3, None)?;
    put_puddles(ex, map, &mut out)?;
    Ok(out)
}

/// The MN9Gm14Pawn oil puddles (u32 count, f32 y z each, by y).
fn put_puddles(ex: &Exporter, persistent: &str, out: &mut Vec<u8>) -> Result<(), String> {
    let levels = ex.level_packages(persistent)?;
    let mut puddles: Vec<[f64; 2]> = ex
        .actors(&levels, &["MN9Gm14Pawn"])?
        .iter()
        .filter_map(|a| fixed_value(&a.props, "Location").map(|l| [l[1], l[2]]))
        .collect();
    puddles.sort_by(|a, b| a[0].total_cmp(&b[0]));
    put(out, &(puddles.len() as u32).to_le_bytes());
    for p in &puddles {
        put(out, &(p[0] as f32).to_le_bytes());
        put(out, &(p[1] as f32).to_le_bytes());
    }
    Ok(())
}

pub fn write(ex: &Exporter) -> Result<Vec<u8>, String> {
    let pkg = ex.res.package(PERSISTENT)?;
    let mut out = write_footholds(&pkg, "Gm15Move", 13, 4, None)?;
    put_puddles(ex, PERSISTENT, &mut out)?;
    let mut boxes = Vec::new();
    for actor in ex.actors(&[PERSISTENT.to_owned()], &["MN9Gm16Volume"])? {
        let bounds = ex
            .brush_box(&actor.package, &actor.props)?
            .ok_or_else(|| format!("oil: {} without impact bounds", actor.package.full_path(actor.index)))?;
        boxes.push(bounds);
    }
    if boxes.is_empty() {
        return Err("oil: no chimney impact volumes".into());
    }
    put(&mut out, &(boxes.len() as u32).to_le_bytes());
    for (center, half) in boxes {
        for value in center.into_iter().chain(half) {
            put(&mut out, &(value as f32).to_le_bytes());
        }
    }
    Ok(out)
}
