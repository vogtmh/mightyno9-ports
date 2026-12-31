//! tutorial.bin + roof.bin: the tutorial level chain. export_level --runtime-sun, then the passes the JS tools
//! applied on top: export_platforms.js (MN9P drop platforms), export_static_emissive.js three times (road/ring,
//! --lab, --boss-sign) and export_roof_test.js (MNRT roof material sidecar bound to the final level).

use std::collections::HashMap;
use std::rc::Rc;

use super::exporter::{fixed_value, int_at, object_value};
use super::Context;
use crate::ue3::assets::{component_lightmap, StaticMesh, Texture};
use crate::ue3::package::{Package, Props, Reader, Value};

pub fn run_tutorial(ctx: &Context) -> Result<(), String> {
    let level = super::level::tutorial_level(ctx)?;
    let level = platforms(ctx, &level)?;
    let level = static_emissive(ctx, &level, Emissive::Road)?;
    let level = static_emissive(ctx, &level, Emissive::Lab)?;
    let level = static_emissive(ctx, &level, Emissive::BossSign)?;
    let roof = roof(ctx, &level)?;
    ctx.write("tutorial.bin", &level)?;
    ctx.write("roof.bin", &roof)
}

fn u32_at(b: &[u8], o: usize) -> u32 {
    u32::from_le_bytes(b[o..o + 4].try_into().unwrap())
}

fn f32_at(b: &[u8], o: usize) -> f32 {
    f32::from_le_bytes(b[o..o + 4].try_into().unwrap())
}

/// Offsets inside an MN9L v5 level.
struct Layout {
    textures: usize,
    batches: usize,
    geometry: usize,
    plane: usize,
    extensions: usize,
}

fn layout(b: &[u8]) -> Result<Layout, String> {
    if &b[..4] != b"MN9L" || u32_at(b, 4) != 5 {
        return Err("expected MN9L v5".into());
    }
    let textures = 52 + u32_at(b, 24) as usize * 12;
    let mut o = textures;
    for _ in 0..u32_at(b, 8) {
        let size = u32_at(b, o + 12) as usize;
        o += 16 + size + (4 - size % 4) % 4;
    }
    let batches = o;
    let geometry = batches + u32_at(b, 12) as usize * 56;
    let indices = u32_at(b, 20) as usize * 2;
    let plane = geometry + u32_at(b, 16) as usize * 28 + indices + (4 - indices % 4) % 4;
    let mut extensions = plane + 4;
    for stride in [16, 16, 20, 24] {
        extensions += 4 + u32_at(b, extensions) as usize * stride;
    }
    if extensions > b.len() {
        return Err("invalid level".into());
    }
    Ok(Layout {
        textures,
        batches,
        geometry,
        plane,
        extensions,
    })
}

fn rotation_is_zero(props: &Props, key: &str) -> bool {
    fixed_value(props, key).is_none_or(|r| r.iter().all(|&v| v == 0.0))
}

/// export_platforms.js: the three jump-through MN_A_StepOnBoard00 boards as MN9P boxes.
fn platforms(ctx: &Context, level: &[u8]) -> Result<Vec<u8>, String> {
    let l = layout(level)?;
    let mut at = l.extensions;
    while at < level.len() {
        match &level[at..at + 4] {
            b"MN9S" | b"MN9F" | b"MN9T" | b"MN9Y" | b"MN9M" => at += 12 + u32_at(level, at + 8) as usize,
            _ => return Err("unexpected level extension before the platform pass".into()),
        }
    }
    let plane = f32_at(level, l.plane) as f64;
    let mut boxes = Vec::new();
    for k in 1..=7 {
        let pkg = ctx.resolver.package(&format!("map10_tut0{k}"))?;
        for (offset, export) in pkg.exports.iter().enumerate() {
            if pkg.class_of(export) != "MN9StaticMeshActor" {
                continue;
            }
            let (actor, _) = pkg.read_object(offset as i32 + 1)?;
            let component = object_value(&actor, "StaticMeshComponent");
            let Some(location) = fixed_value(&actor, "Location") else {
                continue;
            };
            if !matches!(
                actor.get("bIgnoreCollisionJumpThrough"),
                Some(Value::Bool(true))
            ) || component == 0
            {
                continue;
            }
            let (comp, _) = pkg.read_object(component)?;
            let mesh = object_value(&comp, "StaticMesh");
            if mesh == 0 || !pkg.full_path(mesh).ends_with("MN_A_StepOnBoard00") {
                continue;
            }
            if !rotation_is_zero(&actor, "Rotation")
                || !rotation_is_zero(&comp, "Rotation")
                || !rotation_is_zero(&comp, "Translation")
            {
                return Err("unsupported platform transform".into());
            }
            if mesh <= 0 {
                return Err("platform mesh must be local".into());
            }
            if comp.get("Scale").is_some() || comp.get("Scale3D").is_some() {
                return Err("unsupported component scale".into());
            }
            let (_, tail) = pkg.read_object(mesh)?;
            let bounds: Vec<f64> = (0..6)
                .map(|j| f32_at(&pkg.data, tail + j * 4) as f64)
                .collect();
            let scale = fixed_value(&actor, "DrawScale3D").unwrap_or(vec![1.0; 3]);
            let draw = match actor.number("DrawScale") {
                Some(v) if v != 0.0 => v,
                _ => 1.0,
            };
            let center: Vec<f64> = (0..3)
                .map(|j| location[j] + bounds[j] * scale[j] * draw)
                .collect();
            let half: Vec<f64> = (0..3)
                .map(|j| (bounds[3 + j] * scale[j] * draw).abs())
                .collect();
            if (center[0] - plane).abs() > half[0] {
                continue;
            }
            boxes.push([
                center[1] - half[1],
                center[2] - half[2],
                center[1] + half[1],
                center[2] + half[2],
            ]);
        }
    }
    if boxes.len() != 3 {
        return Err(format!(
            "expected 3 tutorial platforms, found {}",
            boxes.len()
        ));
    }
    let mut out = level.to_vec();
    out.extend_from_slice(b"MN9P");
    out.extend_from_slice(&1u32.to_le_bytes());
    out.extend_from_slice(&(boxes.len() as u32).to_le_bytes());
    for b in boxes {
        for v in b {
            out.extend_from_slice(&(v as f32).to_le_bytes());
        }
    }
    Ok(out)
}

/// Format code and raw cooked mip chain, selected the way the JS tools did.
type RawMips = (u32, Vec<(u32, u32, Vec<u8>)>, Texture);

fn raw_mips(
    ctx: &Context,
    pkg: &Package,
    index: i32,
    cap: u32,
    min_four: bool,
) -> Result<RawMips, String> {
    let cap = ctx.texture_limit(cap);
    let texture = Texture::read(pkg, index, ctx.resolver.cooked())?;
    let format = match texture.format.as_str() {
        "PF_DXT1" => 1,
        "PF_DXT5" => 3,
        "PF_G8" => 10,
        other => return Err(format!("{}: unsupported format {other}", texture.name)),
    };
    let mut mips: Vec<(u32, u32, Vec<u8>)> = Vec::new();
    for (w, h, bulk) in &texture.mips {
        let (w, h) = (*w, *h);
        if w.max(h) > cap || bulk.flags & 32 != 0 || (min_four && w.min(h) < 4) {
            continue;
        }
        if let Some(last) = mips.last() {
            if w * 2 != last.0 || (min_four && h * 2 != last.1) {
                break;
            }
        }
        let data = bulk
            .data(&pkg.data, texture.cache.as_deref())?
            .ok_or_else(|| format!("{}: missing mip", texture.name))?;
        let expected = if format == 10 {
            (w * h) as usize
        } else {
            (w.div_ceil(4) * h.div_ceil(4) * if format == 1 { 8 } else { 16 }) as usize
        };
        if data.len() != expected {
            return Err(format!("{}: mip size mismatch", texture.name));
        }
        mips.push((w, h, data));
        if ctx.quality == super::Quality::High && (!w.is_power_of_two() || !h.is_power_of_two()) {
            break;
        }
    }
    if mips.is_empty() {
        return Err(format!("{}: no usable mips", texture.name));
    }
    Ok((format, mips, texture))
}

#[test]
#[ignore = "requires MN9_TEST_SOURCE pointing to a game installation"]
fn tutorial_quality_raw_mips_matches_source_resolution() {
    let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
    let fixture = super::quality_tests::Fixture::new();
    let source = super::Source::open(std::path::Path::new(&root), super::DlcMode::None).unwrap();
    let resolver = crate::ue3::resolver::Resolver::new(&source.cooked).unwrap();
    let mut ctx = Context {
        source,
        resolver,
        out: fixture.0.clone(),
        languages: Default::default(),
        quality: super::Quality::Standard,
        ray_reflection: false,
        report: super::console_report(true),
        span: [std::sync::atomic::AtomicU32::new(0), std::sync::atomic::AtomicU32::new(0)],
    };
    let package = ctx.resolver.package("Map10_Tutorial_Persistent00").unwrap();
    let index = package.lookup("Tut_Ring00.Materials.T_Tut_Ring00").unwrap();
    let (_, standard, _) = raw_mips(&ctx, &package, index, 512, true).unwrap();
    ctx.quality = super::Quality::High;
    let (_, high, source) = raw_mips(&ctx, &package, index, 512, true).unwrap();
    assert!(standard[0].0.max(standard[0].1) <= 512);
    assert!(high[0].0.max(high[0].1) > standard[0].0.max(standard[0].1));
    assert_eq!((high[0].0, high[0].1), (source.mips[0].0, source.mips[0].1));
}

#[derive(Clone, Copy)]
enum Emissive {
    Road,
    Lab,
    BossSign,
}

/// (diffuse texture, emissive texture, display tint)
type EmissiveTarget = (&'static str, &'static str, [f64; 3]);

/// export_static_emissive.js: original emissive mip chains as additive draws over their diffuse batches.
fn static_emissive(ctx: &Context, level: &[u8], variant: Emissive) -> Result<Vec<u8>, String> {
    let gamma = |c: [f64; 3]| c.map(|v| v.powf(1.0 / 2.2));
    let (package, targets): (&str, Vec<EmissiveTarget>) = match variant {
        Emissive::BossSign => (
            "Map10_TUT07",
            vec![(
                "Tut_Syakun00.Materials.T_Tut_Syakun00",
                "Tut_Syakun00.Materials.T_Tut_Syakun00_E",
                gamma([4.0, 0.5, 0.75]),
            )],
        ),
        Emissive::Lab => (
            "Map10_TUT05",
            vec![
                (
                    "Tut_A_Floor00.Materials.T_Tut_A_Floor00",
                    "Tut_A_Floor00.Materials.T_Tut_A_Floor00_E",
                    gamma([1.5, 4.0, 0.5]),
                ),
                (
                    "Tut_A_Floor01.Materials.T_Tut_A_Floor01",
                    "Tut_A_Floor00.Materials.T_Tut_A_Floor01_E",
                    gamma([1.5, 4.0, 0.5]),
                ),
                (
                    "Tut_A_Floor02.Materials.T_Tut_A_Floor02",
                    "Tut_A_Floor02.Materials.T_Tut_A_Floor02_E",
                    gamma([1.5, 4.0, 0.5]),
                ),
                (
                    "Tut_Wall00.Materials.T_Tut_Wall00",
                    "Tut_Wall00.Materials.T_Tut_Wall00_E",
                    gamma([1.0, 2.0, 0.8]),
                ),
            ],
        ),
        Emissive::Road => (
            "Map10_Tutorial_Persistent00",
            vec![
                (
                    "Tut_Ring00.Materials.T_Tut_Ring00",
                    "Tut_Ring00.Materials.T_Tut_Ring00_E",
                    [1.0, 2.5, 1.0],
                ),
                (
                    "Tut_A_RoadCover00.Materials.T_Tut_A_RoadCover00_00",
                    "Tut_A_RoadCover00.Materials.T_Tut_A_RoadCover00_E",
                    [3.0, 1.0, 0.5],
                ),
            ],
        ),
    };
    let pkg = ctx.resolver.package(package)?;
    let l = layout(level)?;
    let (nt, nb) = (u32_at(level, 8) as usize, u32_at(level, 12) as usize);
    let mut textures = Vec::with_capacity(nt);
    let mut o = l.textures;
    for _ in 0..nt {
        let size = u32_at(level, o + 12) as usize;
        let header = (
            u32_at(level, o),
            u16::from_le_bytes([level[o + 4], level[o + 5]]) as u32,
            u16::from_le_bytes([level[o + 6], level[o + 7]]) as u32,
        );
        textures.push((header, &level[o + 16..o + 16 + size]));
        o += 16 + size + (4 - size % 4) % 4;
    }
    let lookup = |name: &str| {
        pkg.lookup(name)
            .ok_or_else(|| format!("{package}: missing {name}"))
    };
    let (mut added_textures, mut added_batches) = (Vec::new(), Vec::new());
    for (base_name, emissive_name, tint) in targets {
        let (format, base, _) = raw_mips(ctx, &pkg, lookup(base_name)?, 512, true)?;
        let bytes: Vec<u8> = base.iter().flat_map(|m| m.2.iter().copied()).collect();
        let matches: Vec<usize> = textures
            .iter()
            .enumerate()
            .filter(|(_, (h, data))| {
                *h == (format, base[0].0, base[0].1) && *data == bytes.as_slice()
            })
            .map(|(i, _)| i)
            .collect();
        // the first exact match: later identical copies (the unlit M_Tut_Ring00_INST rings) stay dark
        let Some(&diffuse) = matches.first() else {
            return Err(format!(
                "require exact original diffuse mip-chain match: {base_name}"
            ));
        };
        let diffuse = diffuse as i32;
        let (eformat, mips, _) = raw_mips(ctx, &pkg, lookup(emissive_name)?, 512, true)?;
        let data: Vec<u8> = mips.iter().flat_map(|m| m.2.iter().copied()).collect();
        if textures
            .iter()
            .any(|(h, d)| h.0 == eformat && *d == data.as_slice())
        {
            return Err("input already includes this emissive map".into());
        }
        let mut record = Vec::with_capacity(16 + data.len() + 3);
        record.extend_from_slice(&eformat.to_le_bytes());
        record.extend_from_slice(&(mips[0].0 as u16).to_le_bytes());
        record.extend_from_slice(&(mips[0].1 as u16).to_le_bytes());
        record.extend_from_slice(&(mips.len() as u16).to_le_bytes());
        record.extend_from_slice(&0u16.to_le_bytes());
        record.extend_from_slice(&(data.len() as u32).to_le_bytes());
        record.extend_from_slice(&data);
        record.resize(record.len() + (4 - data.len() % 4) % 4, 0);
        let emission = (nt + added_textures.len()) as i32;
        added_textures.push(record);
        let mut affected = 0;
        for i in 0..nb {
            let original = &level[l.batches + i * 56..l.batches + (i + 1) * 56];
            if int_at(original, 0) != diffuse {
                continue;
            }
            let flags = u32_at(original, 24);
            if flags & 3 != 0 {
                return Err("emissive target must be opaque".into());
            }
            let mut draw = original.to_vec();
            draw[0..4].copy_from_slice(&emission.to_le_bytes());
            draw[4..8].copy_from_slice(&(-1i32).to_le_bytes());
            draw[24..28].copy_from_slice(&(2 | (flags & 4)).to_le_bytes());
            for (k, v) in tint.iter().enumerate() {
                draw[44 + k * 4..48 + k * 4].copy_from_slice(&(*v as f32).to_le_bytes());
            }
            added_batches.push(draw);
            affected += 1;
        }
        if affected == 0 {
            return Err(format!("no batches use {base_name}"));
        }
    }
    let mut out = level[..l.textures].to_vec();
    out[8..12].copy_from_slice(&((nt + added_textures.len()) as u32).to_le_bytes());
    out[12..16].copy_from_slice(&((nb + added_batches.len()) as u32).to_le_bytes());
    out.extend_from_slice(&level[l.textures..l.batches]);
    out.extend(added_textures.concat());
    out.extend_from_slice(&level[l.batches..l.geometry]);
    out.extend(added_batches.concat());
    out.extend_from_slice(&level[l.geometry..]);
    Ok(out)
}

/// FNV-1a over 32-bit little-endian words in 4 interleaved lanes, tail bytes into lane 0.
fn checksum(bytes: &[u8]) -> u32 {
    let mut lanes = [2_166_136_261u32; 4];
    let words = bytes.len() / 4;
    for i in 0..words {
        lanes[i & 3] = (lanes[i & 3] ^ u32_at(bytes, i * 4)).wrapping_mul(16_777_619);
    }
    for &byte in &bytes[words * 4..] {
        lanes[0] = (lanes[0] ^ byte as u32).wrapping_mul(16_777_619);
    }
    let mut value = lanes[0];
    for lane in &lanes[1..] {
        value = (value ^ lane).wrapping_mul(16_777_619);
    }
    value
}

const ROOF_PACKAGES: [&str; 3] = ["Map10_Bills", "Map10_TUT01", "Map10_TUT04"];
const PAINTED: &str = "Tut_Bill00.Materials.M_Tut_Bill00_01";

/// One roof texture record: sampler word, MN9L-style header, mip chain.
fn roof_texture(ctx: &Context, pkg: &Package, index: i32, cap: u32) -> Result<Vec<u8>, String> {
    let (format, mips, texture) = raw_mips(ctx, pkg, index, cap, false)?;
    let data: Vec<u8> = mips.iter().flat_map(|m| m.2.iter().copied()).collect();
    let address = |key: &str| -> Result<u32, String> {
        match texture.props.get(key) {
            None => Ok(0),
            Some(Value::Enum(v)) | Some(Value::Name(v)) => match v.as_str() {
                "TA_Wrap" => Ok(0),
                "TA_Clamp" => Ok(1),
                "TA_Mirror" => Ok(2),
                other => Err(format!("unsupported address mode {other}")),
            },
            _ => Err("unsupported address property".into()),
        }
    };
    let srgb = !matches!(texture.props.get("SRGB"), Some(Value::Bool(false)));
    let sampler = srgb as u32 | address("AddressX")? << 8 | address("AddressY")? << 16;
    let mut out = Vec::with_capacity(20 + data.len() + 3);
    out.extend_from_slice(&sampler.to_le_bytes());
    out.extend_from_slice(&format.to_le_bytes());
    out.extend_from_slice(&(mips[0].0 as u16).to_le_bytes());
    out.extend_from_slice(&(mips[0].1 as u16).to_le_bytes());
    out.extend_from_slice(&(mips.len() as u16).to_le_bytes());
    out.extend_from_slice(&0u16.to_le_bytes());
    out.extend_from_slice(&(data.len() as u32).to_le_bytes());
    out.extend_from_slice(&data);
    out.resize(out.len() + (4 - data.len() % 4) % 4, 0);
    Ok(out)
}

fn cross(a: [f64; 3], b: [f64; 3]) -> [f64; 3] {
    [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]
}

/// roof_material_math.sourceFrame: tangent basis from the packed tangent and normal bytes.
fn source_frame(tangent: [u8; 4], normal: [u8; 4]) -> [[f64; 3]; 3] {
    let unpack = |x: u8| x as f64 * 2.0 / 255.0 - 1.0;
    let t = [0, 1, 2].map(|k| unpack(tangent[k]));
    let n = [0, 1, 2].map(|k| unpack(normal[k]));
    let sign = unpack(normal[3]);
    let b = cross(n, t).map(|x| x * sign);
    [cross(b, n).map(|x| x * sign), b, n]
}

struct Component {
    pair: usize,
    scales: [f32; 6],
    shadow: usize,
    shadow_xform: [f64; 4],
}

struct RoofVertex {
    component: usize,
    pos: [f64; 3],
    uv: [f64; 2],
    lm: [f64; 2],
    frame: [f64; 9],
}

/// roof_material_math.sunShadowDecode(1.0) for the tutorial sun (LightSourceAngle 0.2, exponent 2).
fn sun_shadow_decode() -> [f64; 3] {
    let p = (0.2f64 / 3.0).clamp(0.001, 1.0);
    [0.5 * p - 0.5, 1.0 / p, 2.0]
}

/// export_roof_test.js: MNRT v5 sidecar for the five painted Tut_Bill00 roof instances.
fn roof(ctx: &Context, level: &[u8]) -> Result<Vec<u8>, String> {
    let packages: Vec<Rc<Package>> = ROOF_PACKAGES
        .iter()
        .map(|name| ctx.resolver.package(name))
        .collect::<Result<_, _>>()?;
    let bills = &packages[0];
    let find = |name: &str| {
        bills
            .lookup(name)
            .ok_or_else(|| format!("Map10_Bills: missing {name}"))
    };
    let l = layout(level)?;
    let (nb, nv) = (u32_at(level, 12) as usize, u32_at(level, 16) as usize);
    let mesh = StaticMesh::read(bills, find("Tut_Bill00.Mesh.Tut_Bill00")?)?;
    let lightmap_channel = mesh.lightmap_uv.max(0) as usize;
    let mut components: Vec<Component> = Vec::new();
    let mut pairs: HashMap<String, usize> = HashMap::new();
    let mut shadow_ids: HashMap<String, usize> = HashMap::new();
    let (mut lightmaps, mut shadow_maps) = (Vec::new(), Vec::new());
    let mut vertices: Vec<RoofVertex> = Vec::new();
    let mut grid: HashMap<[i64; 3], Vec<usize>> = HashMap::new();
    for (pi, pkg) in packages.iter().enumerate() {
        for (offset, export) in pkg.exports.iter().enumerate() {
            if pkg.class_of(export) != "StaticMeshComponent" {
                continue;
            }
            let (props, tail) = pkg.read_object(offset as i32 + 1)?;
            let mesh_ref = object_value(&props, "StaticMesh");
            if mesh_ref == 0 || pkg.full_path(mesh_ref) != "Tut_Bill00.Mesh.Tut_Bill00" {
                continue;
            }
            let Some(materials) = props.raw("Materials") else {
                continue;
            };
            if materials.len() < 8 || pkg.full_path(int_at(materials, 4)) != PAINTED {
                continue;
            }
            let actor = if export.outer > 0 {
                pkg.read_object(export.outer)?.0
            } else {
                Props::default()
            };
            for (p, key) in [
                (&props, "Scale3D"),
                (&props, "Scale"),
                (&actor, "DrawScale3D"),
                (&actor, "DrawScale"),
            ] {
                if p.get(key).is_some() {
                    return Err("unsupported roof component scale".into());
                }
            }
            let mut transforms = Vec::new();
            for (p, rot, trans) in [
                (&props, "Rotation", "Translation"),
                (&actor, "Rotation", "Location"),
            ] {
                let r = fixed_value(p, rot).unwrap_or(vec![0.0; 3]);
                let t = fixed_value(p, trans).unwrap_or(vec![0.0; 3]);
                if r[0] != 0.0 || r[2] != 0.0 {
                    return Err("unsupported roof pitch/roll".into());
                }
                let yaw = r[1] * std::f64::consts::PI / 32768.0;
                transforms.push((yaw.cos(), yaw.sin(), [t[0], t[1], t[2]]));
            }
            let rotate = |v: [f64; 3]| {
                transforms.iter().fold(v, |q, &(c, s, _)| {
                    [q[0] * c - q[1] * s, q[0] * s + q[1] * c, q[2]]
                })
            };
            let place = |v: [f64; 3]| {
                transforms.iter().fold(v, |q, &(c, s, t)| {
                    [
                        q[0] * c - q[1] * s + t[0],
                        q[0] * s + q[1] * c + t[1],
                        q[2] + t[2],
                    ]
                })
            };
            let mut r = Reader::new(&pkg.data, tail);
            let end = export.offset + export.size;
            let lm = component_lightmap(&mut r, end)?
                .ok_or("painted roof component without a lightmap")?;
            if lm.kind != 2 {
                return Err("painted roof lightmap is not LightMap_2D".into());
            }
            let (avg, dir) = (lm.coefficients[0].0, lm.coefficients[1].0);
            if avg <= 0
                || !pkg.full_path(avg).starts_with("NormalizedAverageColor")
                || dir <= 0
                || !pkg.full_path(dir).starts_with("DirectionalMaxComponent")
            {
                return Err("unexpected roof lightmap coefficients".into());
            }
            let key = format!("{}:{avg}:{dir}", ROOF_PACKAGES[pi]);
            if !pairs.contains_key(&key) {
                pairs.insert(key.clone(), pairs.len());
                lightmaps.push(roof_texture(ctx, pkg, avg, 1024)?);
                lightmaps.push(roof_texture(ctx, pkg, dir, 1024)?);
            }
            let mut sun = Vec::new();
            for &s in &lm.shadow_maps {
                let (sp, _) = pkg.read_object(s)?;
                let texture = object_value(&sp, "Texture");
                let factor = matches!(sp.get("bIsShadowFactorTexture"), Some(Value::Bool(true)));
                if texture > 0 && !factor {
                    sun.push((texture, sp));
                }
            }
            if sun.len() != 1 {
                return Err("expected one sun distance-field shadow map".into());
            }
            let (shadow_tex, sp) = &sun[0];
            let shadow_key = format!("{}:{shadow_tex}", ROOF_PACKAGES[pi]);
            if !shadow_ids.contains_key(&shadow_key) {
                shadow_ids.insert(shadow_key.clone(), shadow_ids.len());
                shadow_maps.push(roof_texture(ctx, pkg, *shadow_tex, 1024)?);
            }
            let ss = fixed_value(sp, "CoordinateScale").ok_or("shadow map without scale")?;
            let sb = fixed_value(sp, "CoordinateBias").ok_or("shadow map without bias")?;
            let (scale, bias) = (lm.scale.map(|v| v as f64), lm.bias.map(|v| v as f64));
            let ci = components.len();
            let c = &lm.coefficients;
            components.push(Component {
                pair: pairs[&key],
                scales: [
                    c[0].1[0], c[0].1[1], c[0].1[2], c[1].1[0], c[1].1[1], c[1].1[2],
                ],
                shadow: shadow_ids[&shadow_key],
                shadow_xform: [
                    ss[0] / scale[0],
                    ss[1] / scale[1],
                    sb[0] - bias[0] * ss[0] / scale[0],
                    sb[1] - bias[1] * ss[1] / scale[1],
                ],
            });
            for i in 0..mesh.positions.len() {
                let pos = place(mesh.positions[i].map(|v| v as f64));
                let [t, b, n] = source_frame(mesh.tangents[i], mesh.normals[i]);
                let (t, b, n) = (rotate(t), rotate(b), rotate(n));
                let uv = mesh.uvs[i][0].map(|v| v as f64);
                let raw_lm = mesh.uvs[i][lightmap_channel];
                let lm = [0, 1].map(|j| raw_lm[j] as f64 * scale[j] + bias[j]);
                let cell = pos.map(|x| x.floor() as i64);
                grid.entry(cell).or_default().push(vertices.len());
                vertices.push(RoofVertex {
                    component: ci,
                    pos,
                    uv,
                    lm,
                    frame: [t[0], t[1], t[2], b[0], b[1], b[2], n[0], n[1], n[2]],
                });
            }
        }
    }
    if components.len() != 5 {
        return Err(format!(
            "expected 5 painted Bill00 instances, found {}",
            components.len()
        ));
    }
    let near = |v: &[f64; 7]| -> Option<usize> {
        let base = [
            v[0].floor() as i64,
            v[1].floor() as i64,
            v[2].floor() as i64,
        ];
        for dx in -1..=1 {
            for dy in -1..=1 {
                for dz in -1..=1 {
                    let Some(list) = grid.get(&[base[0] + dx, base[1] + dy, base[2] + dz]) else {
                        continue;
                    };
                    for &q in list {
                        let c = &vertices[q];
                        if (0..3).all(|k| (c.pos[k] - v[k]).abs() < 0.15)
                            && (0..2).all(|k| (c.uv[k] - v[3 + k]).abs() < 1e-5)
                            && (0..2).all(|k| (c.lm[k] - v[5 + k]).abs() < 1e-5)
                        {
                            return Some(q);
                        }
                    }
                }
            }
        }
        None
    };
    let lightmap_base = 5;
    let shadow_base = lightmap_base + lightmaps.len();
    let decode = sun_shadow_decode();
    let mut records = Vec::new();
    let mut matched = vec![false; components.len()];
    for i in 0..nb {
        let b = l.batches + i * 56;
        let (first, count) = (
            u32_at(level, b + 8) as usize,
            u32_at(level, b + 12) as usize,
        );
        let mut matches = Vec::new();
        for j in 0..count {
            let o = l.geometry + (first + j) * 28;
            let v: [f64; 7] = std::array::from_fn(|k| f32_at(level, o + k * 4) as f64);
            if let Some(q) = near(&v) {
                matches.push(q);
            }
        }
        if matches.is_empty() {
            continue;
        }
        if matches.len() != count {
            return Err(format!("partially matched roof batch {i}"));
        }
        let component = vertices[matches[0]].component;
        if matches.iter().any(|&q| vertices[q].component != component) {
            return Err(format!("roof batch {i} spans components"));
        }
        matched[component] = true;
        let c = &components[component];
        let mut record = Vec::with_capacity(68 + count * 36);
        for v in [i, count, c.pair, shadow_base + c.shadow] {
            record.extend_from_slice(&(v as u32).to_le_bytes());
        }
        for v in c.scales {
            record.extend_from_slice(&v.to_le_bytes());
        }
        for v in c.shadow_xform.iter().chain(decode.iter()) {
            record.extend_from_slice(&(*v as f32).to_le_bytes());
        }
        for &q in &matches {
            for v in vertices[q].frame {
                record.extend_from_slice(&(v as f32).to_le_bytes());
            }
        }
        records.push(record);
    }
    if matched.iter().any(|&m| !m) {
        return Err("every painted roof component needs a level batch".into());
    }
    let mut textures = Vec::new();
    for (name, cap) in [
        ("Tut_Bill00.Materials.T_Tut_Bill00", 1024),
        ("Tut_Bill00.Materials.T_Tut_Bill00_M", 256),
        ("Tut_Bill00.Materials.T_Tut_Bill00_N", 1024),
        (
            "Tut_MonitorBuilding00.Materials.T_Tut_MonitorBuilding00_R",
            512,
        ),
        ("Tut_Bill00.Materials.T_Tut_Bill00_R", 512),
    ] {
        textures.push(roof_texture(ctx, bills, find(name)?, cap)?);
    }
    textures.extend(lightmaps);
    textures.extend(shadow_maps);
    let mut out = b"MNRT".to_vec();
    for v in [
        5,
        checksum(level),
        nb as u32,
        nv as u32,
        textures.len() as u32,
        records.len() as u32,
        level.len() as u32,
    ] {
        out.extend_from_slice(&v.to_le_bytes());
    }
    out.extend(textures.concat());
    out.extend(records.concat());
    Ok(out)
}
