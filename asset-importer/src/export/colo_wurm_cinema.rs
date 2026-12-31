//! The two first-form → Wurm shots from Map15_COLO12.Main_Sequence.2ndBossBattle.
//! MNWC v1 (little endian): magic, u32 version, u32 shot count. For each shot, in order:
//! f32 pos[3], rot[3] (pitch/yaw/roll radians), FOV (degrees), duration (s), then u32 key counts for
//! position, Euler, and FOV, then those three arrays of 44-byte StoryKey records (src/story_script.h).
//! Position/Euler are relative to the initial transform; Euler keys retain UE's roll/pitch/yaw degrees.

use super::exporter::{fixed_value, int_array, name_value};
use super::Context;
use crate::ue3::package::{props_array, props_struct, Package, Props};

pub(super) const OUTPUT: &str = "stages/colo/wurm-cinema.bin";
const ROOM: &str = "Map15_COLO12";
const LEVEL: &str = "TheWorld.PersistentLevel";
const SHOTS: [(&str, &str, bool); 2] = [
    ("CameraActor_6", "InterpData_47", false),
    ("CameraActor_4", "InterpData_3", true),
];

fn object(pkg: &Package, path: &str) -> Result<Props, String> {
    let index = pkg.lookup(path).ok_or_else(|| format!("missing {path}"))?;
    Ok(pkg.read_object(index)?.0)
}

fn vec3(props: &Props, name: &str) -> Option<[f64; 3]> {
    fixed_value(props, name)?.try_into().ok()
}

fn floats(out: &mut Vec<u8>, values: &[f64]) {
    for &value in values {
        out.extend_from_slice(&(value as f32).to_le_bytes());
    }
}

fn keys(pkg: &Package, track: &Props, field: &str, scalar: bool) -> Result<(u32, Vec<u8>), String> {
    let raw = track.raw(field).ok_or_else(|| format!("missing {field}"))?;
    let curve = props_struct(&pkg.names, raw)?;
    let raw = curve
        .raw("Points")
        .ok_or_else(|| format!("missing {field}.Points"))?;
    let points = props_array(&pkg.names, raw)?;
    if points.is_empty() {
        return Err(format!("empty {field}"));
    }
    let mut out = Vec::with_capacity(points.len() * 44);
    for point in &points {
        floats(&mut out, &[point.number("InVal").unwrap_or(0.0)]);
        for member in ["OutVal", "ArriveTangent", "LeaveTangent"] {
            let value = if scalar {
                [point.number(member).unwrap_or(0.0), 0.0, 0.0]
            } else {
                vec3(point, member).unwrap_or([0.0; 3])
            };
            floats(&mut out, &value);
        }
        let mode = match name_value(point, "InterpMode").as_deref() {
            Some("CIM_Constant") => 0u32,
            Some("CIM_Linear") => 1,
            _ => 2,
        };
        out.extend_from_slice(&mode.to_le_bytes());
    }
    Ok((points.len() as u32, out))
}

fn shot(
    pkg: &Package,
    camera: &str,
    data: &str,
    has_fov: bool,
    out: &mut Vec<u8>,
) -> Result<(), String> {
    let camera = object(pkg, &format!("{LEVEL}.{camera}"))?;
    let data = object(pkg, &format!("{LEVEL}.Main_Sequence.2ndBossBattle.{data}"))?;
    let groups = int_array(data.raw("InterpGroups").unwrap_or(&[]));
    let [group] = groups.as_slice() else {
        return Err("expected one camera group".into());
    };
    let group = pkg.read_object(*group)?.0;
    let mut transform = None;
    let mut lens = None;
    for track in int_array(group.raw("InterpTracks").unwrap_or(&[])) {
        match pkg.class_of(pkg.export(track)) {
            "InterpTrackMove" => transform = Some(pkg.read_object(track)?.0),
            "InterpTrackFloatProp" => {
                let props = pkg.read_object(track)?.0;
                if name_value(&props, "PropertyName").as_deref() == Some("FOVAngle") {
                    lens = Some(props);
                }
            }
            _ => {}
        }
    }
    let transform = transform.ok_or("missing movement track")?;
    if name_value(&transform, "MoveFrame").as_deref() != Some("IMF_RelativeToInitial") {
        return Err("expected relative-to-initial movement".into());
    }
    if lens.is_some() != has_fov {
        return Err("unexpected FOV track binding".into());
    }

    floats(
        out,
        &vec3(&camera, "Location").ok_or("missing camera location")?,
    );
    let radians = std::f64::consts::TAU / 65536.0;
    floats(
        out,
        &vec3(&camera, "Rotation")
            .unwrap_or([0.0; 3])
            .map(|v| v * radians),
    );
    floats(
        out,
        &[
            camera.number("FOVAngle").ok_or("missing camera FOV")?,
            data.number("InterpLength").unwrap_or(5.0), // Engine.Default__InterpData
        ],
    );
    let pos = keys(pkg, &transform, "PosTrack", false)?;
    let euler = keys(pkg, &transform, "EulerTrack", false)?;
    let fov = match lens {
        Some(track) => keys(pkg, &track, "FloatTrack", true)?,
        None => (0, Vec::new()),
    };
    let curves = [pos, euler, fov];
    for (count, _) in &curves {
        out.extend_from_slice(&count.to_le_bytes());
    }
    for (_, bytes) in curves {
        out.extend_from_slice(&bytes);
    }
    Ok(())
}

pub(super) fn write(ctx: &Context) -> Result<(), String> {
    let pkg = ctx.resolver.package(ROOM)?;
    let mut out = b"MNWC".to_vec();
    out.extend_from_slice(&1u32.to_le_bytes());
    out.extend_from_slice(&(SHOTS.len() as u32).to_le_bytes());
    for (camera, data, has_fov) in SHOTS {
        shot(&pkg, camera, data, has_fov, &mut out)
            .map_err(|error| format!("{ROOM} Wurm cinema {camera}/{data}: {error}"))?;
    }
    ctx.write(OUTPUT, &out)
}
