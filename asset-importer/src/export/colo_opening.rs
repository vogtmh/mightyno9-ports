//! Common.StartDemo in Map15_COLO_Persistent00. MNCO v1, little endian:
//! magic, u32 version, f32 Matinee length and horizontal FOV, u32 light count;
//! then camera, Aviator, dummy Beck: f32 initial XYZ and pitch/yaw/roll (radians), u32 position/Euler
//! counts, then those two arrays of 44-byte StoryKeys. The camera is absolute, the actors relative
//! to initial. Euler key vectors are UE roll/pitch/yaw in degrees. Finally, each point light is eight
//! f32s: world XYZ, radius, falloff exponent, and linear RGB multiplied by brightness.

use super::exporter::{fixed_value, name_value};
use super::Context;
use crate::ue3::package::{props_array, props_struct, Package, Props, Reader, Value};

pub(super) const OUTPUT: &str = "stages/colo/opening.bin";
pub(super) const CAMEO_OUTPUT: &str = "stages/colo/cameo.bin";
const MAP: &str = "Map15_COLO_Persistent00";
const LEVEL: &str = "TheWorld.PersistentLevel";
const MAX_KEYS: usize = 96;
const MAX_LIGHTS: usize = 8;

fn object(pkg: &Package, path: &str) -> Result<(i32, Props, usize), String> {
    let index = pkg.lookup(path).ok_or_else(|| format!("missing {path}"))?;
    let (props, tail) = pkg.read_object(index)?;
    Ok((index, props, tail))
}

fn refs(props: &Props, field: &str) -> Result<Vec<i32>, String> {
    let raw = props.raw(field).ok_or_else(|| format!("missing {field}"))?;
    let mut r = Reader::new(raw, 0);
    let count = r.count()?;
    if raw.len() - 4 != count.saturating_mul(4) {
        return Err(format!("bad {field} array length"));
    }
    (0..count).map(|_| r.i32()).collect()
}

fn local(pkg: &Package, index: i32) -> Result<(), String> {
    if index <= 0 || index as usize > pkg.exports.len() {
        return Err(format!("expected a local export, got {index}"));
    }
    Ok(())
}

fn vec3(props: &Props, field: &str) -> Result<[f64; 3], String> {
    fixed_value(props, field)
        .and_then(|v| v.try_into().ok())
        .ok_or_else(|| format!("missing or invalid {field}"))
}

fn floats(out: &mut Vec<u8>, values: &[f64]) -> Result<(), String> {
    for &value in values {
        let value = value as f32;
        if !value.is_finite() {
            return Err("non-finite opening data".into());
        }
        out.extend_from_slice(&value.to_le_bytes());
    }
    Ok(())
}

fn curve(
    pkg: &Package,
    track: &Props,
    field: &str,
    length: f32,
) -> Result<(usize, Vec<u8>), String> {
    let raw = track.raw(field).ok_or_else(|| format!("missing {field}"))?;
    let curve = props_struct(&pkg.names, raw)?;
    let raw = curve
        .raw("Points")
        .ok_or_else(|| format!("missing {field}.Points"))?;
    let points = props_array(&pkg.names, raw)?;
    if points.is_empty() || points.len() > MAX_KEYS {
        return Err(format!("invalid {field} key count"));
    }
    let mut out = Vec::with_capacity(points.len() * 44);
    let mut last = -1.0;
    for point in &points {
        let time = point.number("InVal").ok_or("missing key time")? as f32;
        if !time.is_finite() || time < 0.0 || time <= last || time > length {
            return Err(format!("invalid {field} key time {time}"));
        }
        last = time;
        floats(&mut out, &[time as f64])?;
        for member in ["OutVal", "ArriveTangent", "LeaveTangent"] {
            floats(&mut out, &vec3(point, member)?)?;
        }
        let mode = match name_value(point, "InterpMode").as_deref() {
            Some("CIM_Constant") => 0u32,
            Some("CIM_Linear") => 1,
            Some("CIM_CurveAuto" | "CIM_CurveAutoClamped" | "CIM_CurveUser" | "CIM_CurveBreak") => {
                2
            }
            other => return Err(format!("unsupported {field} interpolation {other:?}")),
        };
        out.extend_from_slice(&mode.to_le_bytes());
    }
    Ok((points.len(), out))
}

fn movement(pkg: &Package, group: &Props, frame: &str) -> Result<Props, String> {
    let mut result = None;
    for index in refs(group, "InterpTracks")? {
        local(pkg, index)?;
        match pkg.class_of(pkg.export(index)) {
            "InterpTrackMove" => {
                let (track, _) = pkg.read_object(index)?;
                let move_frame = name_value(&track, "MoveFrame");
                // An absent MoveFrame is the zero enum value (IMF_World).
                if move_frame.as_deref().unwrap_or("IMF_World") != frame || result.is_some() {
                    return Err(format!("expected one {frame} movement track"));
                }
                result = Some(track);
            }
            "InterpTrackFloatProp" if frame == "IMF_World" => {
                let (track, _) = pkg.read_object(index)?;
                if name_value(&track, "PropertyName").as_deref() == Some("FOVAngle") {
                    return Err("unexpected opening FOV track".into());
                }
            }
            _ => {}
        }
    }
    result.ok_or_else(|| format!("missing {frame} movement track"))
}

fn encode_track(
    out: &mut Vec<u8>,
    pkg: &Package,
    group: &Props,
    actor: &Props,
    frame: &str,
    length: f32,
) -> Result<usize, String> {
    let track = movement(pkg, group, frame)?;
    let (pos_count, pos) = curve(pkg, &track, "PosTrack", length)?;
    let (euler_count, euler) = curve(pkg, &track, "EulerTrack", length)?;
    let base_angles = if actor.get("Rotation").is_some() {
        vec3(actor, "Rotation")?
    } else {
        [0.0; 3]
    };
    floats(out, &vec3(actor, "Location")?)?;
    floats(out, &base_angles.map(|v| v * (std::f64::consts::TAU / 65536.0)))?;
    out.extend_from_slice(&(pos_count as u32).to_le_bytes());
    out.extend_from_slice(&(euler_count as u32).to_le_bytes());
    out.extend_from_slice(&pos);
    out.extend_from_slice(&euler);
    Ok(pos_count + euler_count)
}

/// The collection's enabled point lights on a channel: world XYZ, radius, falloff exponent, linear RGB * brightness.
pub(super) fn point_lights(
    pkg: &Package,
    engine: &Package,
    collection: &str,
    channel: &str,
) -> Result<Vec<[f64; 8]>, String> {
    let (collection, props, tail) = object(pkg, &format!("{LEVEL}.{collection}"))?;
    let components = refs(&props, "LightComponents")?;
    let export = pkg.export(collection);
    let matrices = pkg
        .data
        .get(tail..export.offset + export.size)
        .ok_or("bad light collection range")?;
    if matrices.len() != components.len() * 64 {
        return Err("expected one FMatrix per light collection component".into());
    }
    let point_defaults = object(engine, "Default__PointLightComponent")?.1;
    let component_defaults = object(engine, "Default__LightComponent")?.1;
    let mut out = Vec::new();
    for (index, matrix) in components.into_iter().zip(matrices.chunks_exact(64)) {
        local(pkg, index)?;
        if pkg.class_of(pkg.export(index)) != "PointLightComponent" {
            continue;
        }
        let (light, _) = pkg.read_object(index)?;
        let Some(channels) = light.raw("LightingChannels") else {
            continue;
        };
        let channels = props_struct(&pkg.names, channels)?;
        if !matches!(channels.get(channel), Some(Value::Bool(true)))
            || matches!(light.get("bEnabled"), Some(Value::Bool(false)))
        {
            continue;
        }
        // These placed components use the PointLight template, whose override is for channels,
        // not photometric defaults. Use the collection's world transform, not CachedParentToWorld.
        let number = |name| {
            light
                .number(name)
                .or_else(|| point_defaults.number(name))
                .or_else(|| component_defaults.number(name))
                .ok_or_else(|| format!("missing light {name}"))
        };
        let radius = number("Radius")?;
        let falloff = number("FalloffExponent")?;
        let brightness = number("Brightness")?;
        if radius <= 0.0 || falloff <= 0.0 || brightness < 0.0 {
            return Err("invalid Colosseum point light".into());
        }
        let color = fixed_value(&light, "LightColor")
            .or_else(|| fixed_value(&component_defaults, "LightColor"))
            .ok_or("missing point light color")?;
        let [b, g, r, _]: [f64; 4] = color.try_into().map_err(|_| "invalid point light color")?;
        let rgb = [r, g, b].map(|v| (v / 255.0).powf(2.2) * brightness);
        let mut matrix = Reader::new(matrix, 48);
        let pos = [
            matrix.f32()? as f64,
            matrix.f32()? as f64,
            matrix.f32()? as f64,
        ];
        out.push([pos[0], pos[1], pos[2], radius, falloff, rgb[0], rgb[1], rgb[2]]);
    }
    Ok(out)
}

fn lights(pkg: &Package, engine: &Package) -> Result<(usize, Vec<u8>), String> {
    let lights = point_lights(pkg, engine, "StaticLightCollectionActor_223", "Dynamic")?;
    let count = lights.len();
    let mut out = Vec::new();
    for light in &lights {
        floats(&mut out, light)?;
    }
    if count == 0 || count > MAX_LIGHTS {
        return Err(format!("invalid opening light count {count}"));
    }
    Ok((count, out))
}

fn encode(pkg: &Package, engine: &Package) -> Result<Vec<u8>, String> {
    let (_, data, _) = object(
        pkg,
        &format!("{LEVEL}.Main_Sequence.Common.StartDemo.InterpData_20"),
    )?;
    let length = data
        .number("InterpLength")
        .ok_or("missing opening Matinee length")? as f32;
    if !length.is_finite() || length <= 0.0 {
        return Err("invalid opening Matinee length".into());
    }
    let mut groups = Vec::new();
    for index in refs(&data, "InterpGroups")? {
        local(pkg, index)?;
        let (group, _) = pkg.read_object(index)?;
        let name = name_value(&group, "GroupName").ok_or("missing opening group name")?;
        groups.push((name, group));
    }
    let camera = object(pkg, &format!("{LEVEL}.CameraActor_1"))?.1;
    let fov = camera
        .number("FOVAngle")
        .or(object(engine, "Default__CameraActor")?.1.number("FOVAngle"))
        .ok_or("missing opening camera FOV")?;
    if !(0.0 < fov && fov < 180.0) {
        return Err("invalid opening camera FOV".into());
    }
    let (light_count, light_bytes) = lights(pkg, engine)?;
    let mut out = b"MNCO".to_vec();
    out.extend_from_slice(&1u32.to_le_bytes());
    floats(&mut out, &[length as f64, fov])?;
    out.extend_from_slice(&(light_count as u32).to_le_bytes());

    let actors = [
        ("Camera", camera, "IMF_World"),
        (
            "Bs06",
            object(pkg, &format!("{LEVEL}.MN9Bs06PawnDemo_2"))?.1,
            "IMF_RelativeToInitial",
        ),
        (
            "Player",
            object(pkg, &format!("{LEVEL}.Spw09SkeletalMeshActorMAT_0"))?.1,
            "IMF_RelativeToInitial",
        ),
    ];
    let mut keys = 0;
    for (name, actor, frame) in actors {
        let (_, group) = groups
            .iter()
            .find(|(group, _)| group == name)
            .ok_or_else(|| format!("missing opening {name} group"))?;
        keys += encode_track(&mut out, pkg, group, &actor, frame, length)?;
        if keys > MAX_KEYS {
            return Err("too many opening keys".into());
        }
    }
    out.extend_from_slice(&light_bytes);
    Ok(out)
}

// MNCA v1: f32 Matinee length and EnableDemoMove time, then one relative track in MNCO layout.
fn encode_cameo(pkg: &Package) -> Result<Vec<u8>, String> {
    let (_, data, _) = object(
        pkg,
        &format!("{LEVEL}.Main_Sequence.StartForceBattle.MAP12_01_01DEMO.InterpData_5"),
    )?;
    let length = data.number("InterpLength").ok_or("missing cameo length")? as f32;
    let groups = refs(&data, "InterpGroups")?;
    let [index] = groups[..] else { return Err("expected one cameo group".into()) };
    local(pkg, index)?;
    let (group, _) = pkg.read_object(index)?;
    if name_value(&group, "GroupName").as_deref() != Some("Bs06Pawn") {
        return Err("missing Bs06Pawn group".into());
    }
    let mut reveal = None;
    for index in refs(&group, "InterpTracks")? {
        local(pkg, index)?;
        if pkg.class_of(pkg.export(index)) != "InterpTrackBoolProp" {
            continue;
        }
        let (track, _) = pkg.read_object(index)?;
        if name_value(&track, "PropertyName").as_deref() != Some("EnableDemoMove") {
            continue;
        }
        let raw = track.raw("BoolTrack").ok_or("missing EnableDemoMove keys")?;
        let points = props_array(&pkg.names, raw)?;
        let [key] = &points[..] else { return Err("expected one EnableDemoMove key".into()) };
        if reveal.is_some() || !matches!(key.get("Value"), Some(Value::Bool(true))) {
            return Err("expected one EnableDemoMove true key".into());
        }
        reveal = Some(key.number("Time").ok_or("missing EnableDemoMove time")? as f32);
    }
    let reveal = reveal.ok_or("missing EnableDemoMove track")?;
    if !length.is_finite() || !(0.0 <= reveal && reveal < length) {
        return Err("invalid cameo timing".into());
    }
    let actor = object(pkg, &format!("{LEVEL}.MN9Bs06PawnDemo_1"))?.1;
    let mut out = b"MNCA".to_vec();
    out.extend_from_slice(&1u32.to_le_bytes());
    floats(&mut out, &[length as f64, reveal as f64])?;
    if encode_track(&mut out, pkg, &group, &actor, "IMF_RelativeToInitial", length)? > MAX_KEYS {
        return Err("too many cameo keys".into());
    }
    Ok(out)
}

pub(super) fn write(ctx: &Context) -> Result<(), String> {
    let pkg = ctx.resolver.package(MAP)?;
    let engine = ctx.resolver.package("Engine")?;
    let out = encode(&pkg, &engine).map_err(|error| format!("{MAP} opening: {error}"))?;
    ctx.write(OUTPUT, &out)?;
    let cameo = encode_cameo(&pkg).map_err(|error| format!("{MAP} Aviator cameo: {error}"))?;
    ctx.write(CAMEO_OUTPUT, &cameo)
}
