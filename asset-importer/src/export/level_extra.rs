//! Second half of the level exporter: Kismet flicker curves, movable lights, sun (runtime / baked),
//! decals and spinning meshes, batching and the MN9L writer.

use std::collections::HashMap;
use std::rc::Rc;

use super::*;
use crate::draw::polygon_fill;
use crate::export::exporter::{
    fixed_value, int_array, object_value, rotation_matrix, sample_wrap, transform, FLAG_ALPHA, FLAG_TWO_SIDED,
};
use crate::image::Image;
use crate::ue3::assets::SkeletalMesh;
use crate::ue3::package::{props_array, props_struct, Package, Props, Value};

const RAY_REFLECTION_TARGET: &str = "RAY_Water00.Materials.T_RAY_Water00_Ref";

impl RayReflection {
    fn from_package(pkg: &Package) -> Result<Self, String> {
        let target = pkg
            .lookup(RAY_REFLECTION_TARGET)
            .ok_or("missing water render target")?;
        let actor = pkg
            .lookup("TheWorld.PersistentLevel.SceneCaptureReflectActor_0")
            .ok_or("missing water reflection actor")?;
        let actor_props = pkg.read_object(actor)?.0;
        let capture = object_value(&actor_props, "SceneCapture");
        if capture <= 0 || object_value(&pkg.read_object(capture)?.0, "TextureTarget") != target {
            return Err("water reflection actor does not capture the water render target".into());
        }
        let z = fixed_value(&actor_props, "Location")
            .and_then(|p| p.get(2).copied())
            .map(|z| z as f32)
            .filter(|z| z.is_finite())
            .ok_or("missing water reflection plane Z")?;
        let props = pkg.read_object(target)?.0;
        let size = |key| match props.get(key) {
            Some(Value::Int(n)) if *n > 0 => Ok(*n as u32),
            _ => Err(format!("missing water render target {key}")),
        };
        Ok(Self {
            z,
            width: size("SizeX")?,
            height: size("SizeY")?,
            textures: None,
        })
    }
}

pub(super) fn links_of(pkg: &Package, raw: Option<&[u8]>) -> Vec<Props> {
    raw.and_then(|r| props_array(&pkg.names, r).ok())
        .unwrap_or_default()
}

/// Y bucket width of bake_sun's walkable-collision lookup.
const FLOOR_BUCKET: f64 = 512.0;

/// Barycentric weights of lightmap texel (x, y) in triangle t (px: per-vertex texel positions), clamped and
/// renormalised.
fn texel_bary(px: &[[f64; 2]], t: [i64; 3], x: usize, y: usize) -> [f64; 3] {
    let (a, b, c) = (px[t[0] as usize], px[t[1] as usize], px[t[2] as usize]);
    let p = [x as f64, y as f64];
    let v0 = [b[0] - a[0], b[1] - a[1]];
    let v1 = [c[0] - a[0], c[1] - a[1]];
    let v2 = [p[0] - a[0], p[1] - a[1]];
    let mut den = v0[0] * v1[1] - v1[0] * v0[1];
    if den.abs() < 1e-12 {
        den = 1e-12;
    }
    let wb = (v2[0] * v1[1] - v1[0] * v2[1]) / den;
    let wc = (v0[0] * v2[1] - v2[0] * v0[1]) / den;
    let bary = [
        ((1.0 - wb) - wc).clamp(0.0, 1.0),
        wb.clamp(0.0, 1.0),
        wc.clamp(0.0, 1.0),
    ];
    let total = ((0.0 + bary[0]) + bary[1] + bary[2]).max(1e-6);
    bary.map(|v| v / total)
}

pub(super) fn string_value(props: &Props, key: &str) -> Option<String> {
    match props.get(key)? {
        Value::Str(s) | Value::Name(s) | Value::Enum(s) => Some(s.clone()),
        _ => None,
    }
}

pub(super) fn truthy(props: &Props, key: &str) -> bool {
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

fn curve_value(keys: &[(f64, f64)], t: f64) -> f64 {
    if t <= keys[0].0 {
        return keys[0].1;
    }
    for w in keys.windows(2) {
        let ((t0, v0), (t1, v1)) = (w[0], w[1]);
        if t <= t1 {
            return if t1 > t0 {
                v0 + (v1 - v0) * (t - t0) / (t1 - t0)
            } else {
                v1
            };
        }
    }
    keys[keys.len() - 1].1
}

fn cross(a: [f64; 3], b: [f64; 3]) -> [f64; 3] {
    [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]
}

fn norm64(v: [f64; 3]) -> f64 {
    ((v[0] * v[0] + v[1] * v[1]) + v[2] * v[2]).sqrt()
}

fn put(out: &mut Vec<u8>, bytes: &[u8]) {
    out.extend_from_slice(bytes);
}

fn f32s(out: &mut Vec<u8>, values: &[f64]) {
    for v in values {
        out.extend_from_slice(&(*v as f32).to_le_bytes());
    }
}

pub(super) fn padded(text: &str, n: usize) -> Vec<u8> {
    let mut out = text.as_bytes()[..text.len().min(n)].to_vec();
    out.resize(n, 0);
    out
}

const WWB_PASSAGE_ICE: &str = "WWB_A_Passage00.Materials.M_WWB_A_Passage00_INST";

fn wwb_mboss2_frost(sublevel: &str, material: &str, ys: impl Iterator<Item = f32>) -> bool {
    if sublevel != "map05_wwb10_sub02"
        || !matches!(
            material,
            "WWB_WallHoistway00.Materials.M_WWB_WallHoistway01Ice_INST"
                | "WWB_WallHoistway00.Materials.M_WWB_WallHoistway02Ice_INST"
                | "WWB_WallHoistway00.Materials.M_WWB_WallHoistway03Ice_INST"
                | "WWB_WallHoistway00.Materials.M_WWB_WallHoistway04Ice_INST"
                | "WWB_A_Pipe00.Materials.M_WWB_A_PipeCorner00Ice_INST"
                | "WWB_A_Pipe00.Materials.M_WWB_A_Pipe00_INST"
        )
    {
        return false;
    }
    // The sublevel also contains the approach. Use the two authored MBoss2 doors to bound the arena.
    let (lo, hi) = ys.fold((f32::INFINITY, f32::NEG_INFINITY), |(lo, hi), y| {
        (lo.min(y), hi.max(y))
    });
    lo <= 45_248.098 && hi >= 43_391.898
}

pub(super) struct WwbIceMaps {
    coat: Texels,
    normal: Texels,
    specular: Texels,
}

struct WwbIceHighlight<'a> {
    base_normal: &'a Texels,
    ice_normal: &'a Texels,
    specular: &'a Texels,
    ref_opacity: f32,
}

impl WwbIceHighlight<'_> {
    fn sample(&self, u: f32, v: f32, ice_weight: f32) -> [f32; 3] {
        let base = sample_wrap(self.base_normal, u, v);
        let ice = sample_wrap(self.ice_normal, u, v);
        let n: [f64; 3] = std::array::from_fn(|k| {
            2.0 * (base[k] + (ice[k] - base[k]) * f64::from(ice_weight)) - 1.0
        });
        let len = norm64(n).max(1e-8);
        let n = n.map(|c| c / len);
        // Freeze the eye along tangent-space +Z. This is a soft, non-emissive glint in the
        // diffuse texture, not UE3's view-dependent directional lightmap specular.
        let rz = (2.0 * n[2] * n[2] - 1.0).clamp(0.0, 1.0);
        let strength = 0.30 * ice_weight * self.ref_opacity.clamp(0.0, 1.0) * rz.powi(4) as f32;
        let mask = sample_wrap(self.specular, 10.0 * u, 10.0 * v);
        let reflection = sample_wrap(
            self.specular,
            (0.4 * n[2] * n[0]) as f32,
            (0.4 * n[2] * n[1]) as f32,
        );
        std::array::from_fn(|k| strength * (mask[k] * (0.5 + 0.5 * reflection[k])) as f32)
    }
}

fn bake_wwb_ice(
    rgba: &[u8],
    (w, h): (usize, usize),
    coat: &Texels,
    color: &[f64],
    opacity: f32,
    highlight: Option<&WwbIceHighlight<'_>>,
    mboss2: bool,
) -> Vec<[f32; 4]> {
    let ice_weight = 1.0 - opacity.clamp(0.0, 1.0);
    // In MBoss2 the diffuse-only approximation washes out under the baked lights. Fold a stronger
    // cool ice coat into the same texture rather than adding retail's separate reflection term.
    let diffuse_weight = if mboss2 {
        ice_weight * (2.0 - ice_weight)
    } else {
        ice_weight
    };
    let gain = if mboss2 { [0.92, 1.40, 1.55] } else { [1.0; 3] };
    let coat_scale = if highlight.is_some() { 3.0 } else { 1.0 };
    rgba.chunks_exact(4)
        .enumerate()
        .map(|(i, p)| {
            let u = ((i % w) as f32 + 0.5) / w as f32;
            let v = ((i / w) as f32 + 0.5) / h as f32;
            let mut ice = sample_wrap(coat, coat_scale * u, coat_scale * v);
            if mboss2 && coat_scale > 1.0 {
                // Keep the fine retail crack tiling, with some larger detail that survives lower mips.
                let broad = sample_wrap(coat, u, v);
                for k in 0..3 {
                    ice[k] = 0.7 * ice[k] + 0.3 * broad[k];
                }
            }
            let glint = match highlight {
                Some(highlight) if ice_weight > 0.0 => highlight.sample(u, v, ice_weight),
                _ => [0.0; 3],
            };
            let rgb = std::array::from_fn::<_, 3, _>(|k| {
                let base = srgb_decode32(p[k] as f32 / 255.0);
                let frost = (ice[k] * color[k]) as f32 * gain[k];
                let linear = (base + (frost - base) * diffuse_weight + glint[k]).clamp(0.0, 1.0);
                if linear <= 0.0031308 {
                    12.92 * linear
                } else {
                    1.055 * linear.powf(1.0 / 2.4) - 0.055
                }
            });
            [rgb[0], rgb[1], rgb[2], 1.0]
        })
        .collect()
}

#[cfg(test)]
#[test]
fn wwb_ice_bake_preserves_cracks_until_thaw() {
    let dry = [96, 96, 96, 255, 96, 96, 96, 255];
    let coat = (2, 1, vec![[0.25, 0.25, 0.25, 1.0], [1.0; 4]]);
    let frozen = bake_wwb_ice(&dry, (2, 1), &coat, &[0.6; 3], 0.5, None, false);
    assert!(frozen[1][0] > frozen[0][0] + 0.15);
    let thawed = bake_wwb_ice(&dry, (2, 1), &coat, &[0.6; 3], 1.0, None, false);
    assert_eq!(thawed[0], thawed[1]);
    assert!((thawed[0][0] - 96.0 / 255.0).abs() < 1e-6);
}

#[test]
fn wwb_ice_bake_passage_uses_authored_uvs_and_both_normals() {
    let dry = [96, 96, 96, 255].repeat(4);
    let coat = (4, 1, vec![[0.25; 4], [0.5; 4], [0.75; 4], [1.0; 4]]);
    let dark = (1, 1, vec![[0.0; 4]]);
    let mask = (4, 1, vec![[0.0; 4], [0.0; 4], [1.0; 4], [1.0; 4]]);
    let flat = (1, 1, vec![[0.5, 0.5, 1.0, 1.0]]);
    let grazing = (1, 1, vec![[1.0, 0.5, 0.5, 1.0]]);
    let bake = |base_normal, ice_normal, specular, opacity| {
        bake_wwb_ice(
            &dry,
            (4, 1),
            &coat,
            &[0.6; 3],
            opacity,
            Some(&WwbIceHighlight {
                base_normal,
                ice_normal,
                specular,
                ref_opacity: 1.0,
            }),
            false,
        )
    };

    let untiled = bake_wwb_ice(&dry, (4, 1), &coat, &[0.6; 3], 0.5, None, false);
    let tiled = bake(&flat, &flat, &dark, 0.5);
    assert_eq!(tiled, vec![untiled[1], untiled[0], untiled[3], untiled[2]]);
    let lit = bake(&flat, &flat, &mask, 0.5);
    // At 10x the first output sample hits black and the second hits white; at 1x both are black.
    assert_eq!(lit[0], tiled[0]);
    let gain = srgb_decode32(lit[1][0]) - srgb_decode32(tiled[1][0]);
    assert!(gain > 0.02 && gain <= 0.15);
    // Same 10x mask at the second sample, but brighter at the fixed reflected UV (0, 0).
    let brighter_reflection = (4, 1, vec![[1.0; 4], [0.0; 4], [1.0; 4], [1.0; 4]]);
    assert!(bake(&flat, &flat, &brighter_reflection, 0.5)[1][0] > lit[1][0]);
    assert_eq!(bake(&grazing, &flat, &mask, 0.5), tiled);
    assert_eq!(bake(&flat, &grazing, &mask, 0.5), tiled);
    assert_eq!(
        bake(&flat, &flat, &mask, 1.0),
        bake(&flat, &flat, &dark, 1.0)
    );
}

#[test]
fn wwb_ice_bake_mboss2_is_local_and_preserves_thaw() {
    let wall = "WWB_WallHoistway00.Materials.M_WWB_WallHoistway01Ice_INST";
    let pipe = "WWB_A_Pipe00.Materials.M_WWB_A_Pipe00_INST";
    let room = "map05_wwb10_sub02";
    assert!(wwb_mboss2_frost(room, wall, [43_400.0].into_iter()));
    assert!(wwb_mboss2_frost(
        room,
        pipe,
        [43_000.0, 46_000.0].into_iter()
    ));
    assert!(!wwb_mboss2_frost(
        room,
        pipe,
        [41_350.0, 42_750.0].into_iter()
    ));
    assert!(!wwb_mboss2_frost(
        "map05_wwb12",
        pipe,
        [52_000.0].into_iter()
    ));
    assert!(!wwb_mboss2_frost(
        room,
        "M_WWB_A_PipeCover00_INST",
        [44_000.0].into_iter()
    ));

    let dry = [96, 96, 96, 255, 96, 96, 96, 255];
    let coat = (2, 1, vec![[0.25; 4], [0.75; 4]]);
    let bake =
        |opacity, mboss2| bake_wwb_ice(&dry, (2, 1), &coat, &[0.6; 3], opacity, None, mboss2);
    let normal = bake(0.5, false);
    let room = bake(0.5, true);
    assert!(room[1][2] > normal[1][2] + 0.15);
    assert!(room[1][2] - room[0][2] > normal[1][2] - normal[0][2]);
    assert_eq!(bake(1.0, true), bake(1.0, false));
}

impl Level {
    /// Try the authored textures once, using the first visible receiver's material.
    pub(super) fn enable_ray_reflection(&mut self, pkg: &Rc<Package>, reference: i32) -> bool {
        let Some(mut reflection) = self.ray_reflection.take() else {
            return false;
        };
        if reflection.textures.is_none() {
            match self.ray_reflection_textures(pkg, reference) {
                Ok(textures) => reflection.textures = Some(textures),
                Err(error) => {
                    eprintln!("Ray water reflection: {error}; keeping ripple fallback");
                    return false;
                }
            }
        }
        self.ray_reflection = Some(reflection);
        true
    }

    fn ray_reflection_textures(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
    ) -> Result<[u32; 2], String> {
        let (mp, mi) = self.ex.resolve_some(pkg, reference)?;
        let mc = self.ex.material_chain(&mp, mi)?;
        let base = mc.base();
        let textures = self.ex.material_textures_of(
            &base.package,
            base.index,
            &["Texture2D", "TextureRenderTarget2D"],
        )?;
        let get = |name: &str| {
            textures
                .get(name)
                .and_then(Option::as_ref)
                .ok_or_else(|| format!("missing water material texture {name}"))
        };
        let (tp, ti) = get("T_RAY_Water00_Ref")?;
        if tp.full_path(*ti) != RAY_REFLECTION_TARGET {
            return Err("unexpected water material render target".into());
        }
        let load = |name| {
            let (tp, ti) = get(name)?;
            let texture = self.ex.texture(tp, *ti)?;
            if texture.format != "PF_DXT1" {
                return Err(format!(
                    "{}: unsupported reflection data format {}",
                    texture.name, texture.format
                ));
            }
            // These sampling textures use the same native BC1 data in both presets.
            let mut mips = texture.chain(tp, u32::MAX, 4)?;
            let first = mips
                .first()
                .ok_or_else(|| format!("{}: no mips", texture.name))?;
            let (w, h) = (first.width, first.height);
            if !w.is_power_of_two() || !h.is_power_of_two() {
                // Match the HQ base-only layout for NPOT textures, even in a Standard bank.
                mips.truncate(1);
                mips[0].data.truncate(w.div_ceil(4) as usize * h.div_ceil(4) as usize * 8);
            }
            let count = mips.len() as u32;
            let data = mips.into_iter().flat_map(|m| m.data).collect::<Vec<_>>();
            Ok((w, h, count, data))
        };
        // Keep cooked BC1 bytes and mips as linear data. The shader uses normal RG (wrap)
        // for its three panners and mask R (clamp) to attenuate the screen-space offset.
        let normal = load("T_MN_Water00_N")?;
        let mask = load("T_RAY_WaterMask00")?;
        Ok([
            ("Ray reflection normal", normal),
            ("Ray reflection mask", mask),
        ]
        .map(|(key, (w, h, count, data))| {
            self.ex.add_texture(key, FMT_DXT1, w, h, data, count) as u32
        }))
    }

    /// Enabled Kismet operations reached from this package's WWB07:Event0308 receivers. The persistent
    /// receiver drives material instances; each streamed receiver clears the slip flag on local actors.
    fn ice_event_ops(pkg: &Package) -> Result<Vec<(i32, Props)>, String> {
        let mut todo = Vec::new();
        for (offset, e) in pkg.exports.iter().enumerate() {
            if pkg.class_of(e) == "SeqEvent_RemoteEvent" {
                let index = offset as i32 + 1;
                if string_value(&pkg.read_object(index)?.0, "EventName").as_deref()
                    == Some("WWB07:Event0308")
                {
                    todo.push(index);
                }
            }
        }
        let mut seen = std::collections::HashSet::new();
        let mut ops = Vec::new();
        while let Some(index) = todo.pop() {
            if index <= 0 || !seen.insert(index) {
                continue;
            }
            let props = pkg.read_object(index)?.0;
            for output in links_of(pkg, props.raw("OutputLinks")) {
                if !truthy(&output, "bDisabled") {
                    todo.extend(
                        links_of(pkg, output.raw("Links"))
                            .iter()
                            .map(|l| object_value(l, "LinkedOp")),
                    );
                }
            }
            ops.push((index, props));
        }
        Ok(ops)
    }

    /// Actors whose bSlipFloor Event0308 clears, as (package stem, actor export).
    fn slip_floor_switches(
        &self,
        levels: &[String],
    ) -> Result<std::collections::HashSet<(String, i32)>, String> {
        let mut out = std::collections::HashSet::new();
        for name in levels {
            let pkg = self.ex.res.package(name)?;
            let stem = pkg.name().to_lowercase();
            for (index, props) in Self::ice_event_ops(&pkg)? {
                if pkg.class_of(pkg.export(index)) != "SeqAct_ModifyProperty" {
                    continue;
                }
                let clears = links_of(&pkg, props.raw("Properties")).iter().any(|p| {
                    string_value(p, "PropertyName").as_deref() == Some("bSlipFloor")
                        && truthy(p, "bModifyProperty")
                        && string_value(p, "PropertyValue").as_deref() == Some("0")
                });
                if !clears {
                    continue;
                }
                for link in links_of(&pkg, props.raw("VariableLinks")) {
                    for var in link
                        .raw("LinkedVariables")
                        .map(int_array)
                        .unwrap_or_default()
                    {
                        if var <= 0 {
                            continue;
                        }
                        let actor = object_value(&pkg.read_object(var)?.0, "ObjValue");
                        if actor > 0 {
                            out.insert((stem.clone(), actor));
                        }
                    }
                }
            }
        }
        Ok(out)
    }

    fn ice_material_switches(pkg: &Package) -> Result<HashMap<String, f32>, String> {
        let mut targets = HashMap::new();
        for (index, props) in Self::ice_event_ops(pkg)? {
            if pkg.class_of(pkg.export(index)) == "SeqAct_SetMatInstScalarParam"
                && string_value(&props, "ParamName").as_deref() == Some("IceOpacity")
            {
                let mat = object_value(&props, "MatInst");
                if mat != 0 {
                    targets.insert(
                        pkg.full_path(mat),
                        props.number("ScalarValue").unwrap_or(0.0) as f32,
                    );
                }
            }
        }
        Ok(targets)
    }

    pub(super) fn ice_texture(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
        diffuse: i32,
        sublevel: &str,
        section_ys: impl Iterator<Item = f32>,
    ) -> Result<Option<i32>, String> {
        if self.ice_melt.is_empty() || reference == 0 || diffuse < 0 {
            return Ok(None);
        }
        let path = pkg.full_path(reference);
        let Some(&thawed) = self.ice_melt.get(&path) else {
            return Ok(None);
        };
        let mboss2 = wwb_mboss2_frost(sublevel, &path, section_ys);
        let variant = if mboss2 { " MBoss2" } else { "" };
        let key = format!("WWB ice {path} {diffuse}{variant}");
        if let Some(id) = self.ex.id(&key) {
            return Ok(Some(id));
        }
        let (mp, mi) = self
            .ex
            .resolve(pkg, reference)?
            .ok_or_else(|| format!("missing ice material {path}"))?;
        let mc = self.ex.material_chain(&mp, mi)?;
        let scalar = |name| {
            mc.chain
                .iter()
                .flat_map(|link| array(&link.package, &link.props, "ScalarParameterValues"))
                .find(|p| name_value(p, "ParameterName").as_deref() == Some(name))
        };
        let frozen = scalar("IceOpacity")
            .ok_or_else(|| format!("missing IceOpacity on {path}"))?
            .number("ParameterValue")
            .unwrap_or(0.0) as f32;
        let color = mc
            .vectors
            .get("IceColor")
            .ok_or_else(|| format!("missing IceColor on {path}"))?;
        let maps = self
            .ice_maps
            .as_ref()
            .ok_or("missing Water Works ice maps")?;
        // The Event0308 target list also includes other shader families. The 3x coat and
        // this highlight approximation are for the ice-enabled Passage chain only.
        let passage = mc
            .chain
            .iter()
            .any(|link| link.package.full_path(link.index) == WWB_PASSAGE_ICE);
        let base_normal = if passage {
            let (np, ni) = mc
                .textures
                .get("MaterialExpressionTextureSampleParameter2D_1")
                .ok_or_else(|| format!("missing Water Works base normal parameter on {path}"))?;
            let (np, ni) = self
                .ex
                .resolve(np, *ni)?
                .ok_or_else(|| format!("missing Water Works base normal on {path}"))?;
            Some(
                self.linear_texels(&np, ni, false, None)?
                    .ok_or_else(|| format!("unsupported Water Works base normal on {path}"))?,
            )
        } else {
            None
        };
        let highlight = base_normal.as_ref().map(|base_normal| WwbIceHighlight {
            base_normal,
            ice_normal: &maps.normal,
            specular: &maps.specular,
            ref_opacity: scalar("RefOpacity")
                .and_then(|p| p.number("ParameterValue"))
                .unwrap_or(1.0) as f32,
        });
        let dry = &self.ex.textures[diffuse as usize];
        let (w, h) = (dry.width as usize, dry.height as usize);
        let rgba = match dry.format {
            FMT_DXT1 => decode_dxt(&dry.data, w, h, "PF_DXT1"),
            FMT_DXT5 => decode_dxt(&dry.data, w, h, "PF_DXT5"),
            FMT_RGBA8 => dry.data[..w * h * 4].to_vec(),
            _ => return Err(format!("unsupported ice diffuse format on {path}")),
        };
        let frozen = bake_wwb_ice(
            &rgba,
            (w, h),
            &maps.coat,
            color,
            frozen,
            highlight.as_ref(),
            mboss2,
        );
        let thawed_key = format!("{key} thawed");
        let frozen_id = if thawed == 1.0 {
            // Keep the original format and mips byte-for-byte when the ice is gone.
            let (format, mips, bytes) = (dry.format, dry.mips, dry.data.clone());
            let id = self.add_float_texture(&key, w, h, frozen, false);
            self.ex
                .add_texture(&thawed_key, format, w as u32, h as u32, bytes, mips);
            id
        } else {
            let dry = bake_wwb_ice(
                &rgba,
                (w, h),
                &maps.coat,
                color,
                thawed,
                highlight.as_ref(),
                false,
            );
            let id = self.add_float_texture(&key, w, h, frozen, false);
            self.add_float_texture(&thawed_key, w, h, dry, false);
            id
        };
        Ok(Some(frozen_id))
    }

    fn flicker_sequences(
        &mut self,
        levels: &[String],
    ) -> Result<HashMap<(String, i32), i32>, String> {
        let mut driven = HashMap::new();
        for actor in self.ex.actors(levels, &["SeqAct_Interp"])? {
            let pkg = actor.package.clone();
            let props = &actor.props;
            let mut links: Vec<(String, Vec<i32>)> = Vec::new();
            for el in links_of(&pkg, props.raw("VariableLinks")) {
                let desc = string_value(&el, "LinkDesc").unwrap_or_default();
                let vars = el.raw("LinkedVariables").map(int_array).unwrap_or_default();
                match links.iter_mut().find(|(d, _)| *d == desc) {
                    Some(slot) => slot.1 = vars,
                    None => links.push((desc, vars)),
                }
            }
            let link = |name: &str| {
                links
                    .iter()
                    .find(|(d, _)| d == name)
                    .map(|(_, v)| v.clone())
                    .unwrap_or_default()
            };
            if !truthy(props, "bLooping") || link("Data").is_empty() {
                continue;
            }
            let data = pkg.read_object(link("Data")[0])?.0;
            for g in int_array(data.raw("InterpGroups").unwrap_or(&[])) {
                let group = pkg.read_object(g)?.0;
                let mut tracks: Vec<(String, Props)> = Vec::new();
                for t in int_array(group.raw("InterpTracks").unwrap_or(&[])) {
                    let class = pkg.class_of(pkg.export(t)).to_owned();
                    let p = pkg.read_object(t)?.0;
                    match tracks.iter_mut().find(|(c, _)| *c == class) {
                        Some(slot) => slot.1 = p,
                        None => tracks.push((class, p)),
                    }
                }
                let track_of = |c: &str| tracks.iter().find(|(k, _)| k == c).map(|(_, p)| p);
                let Some(track) = track_of("InterpTrackFloatProp") else {
                    continue;
                };
                if string_value(track, "PropertyName").as_deref() != Some("Brightness") {
                    continue;
                }
                let float_track =
                    props_struct(&pkg.names, track.raw("FloatTrack").ok_or("no FloatTrack")?)?;
                let keys: Vec<(f64, f64)> = links_of(&pkg, float_track.raw("Points"))
                    .iter()
                    .map(|k| {
                        (
                            k.number("InVal").unwrap_or(0.0),
                            k.number("OutVal").unwrap_or(0.0),
                        )
                    })
                    .collect();
                let curve = self.curves.len() as i32;
                self.curves.push((
                    data.number("InterpLength").ok_or("no InterpLength")?,
                    keys.clone(),
                ));
                for v in link(&string_value(&group, "GroupName").unwrap_or_default()) {
                    let obj = object_value(&pkg.read_object(v)?.0, "ObjValue");
                    if obj != 0 {
                        driven.insert((pkg.name().to_owned(), obj), curve);
                    }
                }
                let mut events: Vec<(String, f64)> = Vec::new();
                if let Some(event_track) = track_of("InterpTrackEvent") {
                    for k in links_of(&pkg, event_track.raw("EventTrack")) {
                        let name = string_value(&k, "EventName").unwrap_or_default();
                        let time = k.number("Time").unwrap_or(0.0);
                        match events.iter_mut().find(|(n, _)| *n == name) {
                            Some(slot) => slot.1 = time,
                            None => events.push((name, time)),
                        }
                    }
                }
                for out in links_of(&pkg, props.raw("OutputLinks")) {
                    for l in links_of(&pkg, out.raw("Links")) {
                        let op = object_value(&l, "LinkedOp");
                        if op == 0 || pkg.class_of(pkg.export(op)) != "SeqAct_SetMatInstScalarParam"
                        {
                            continue;
                        }
                        let act = pkg.read_object(op)?.0;
                        let var = links_of(&pkg, act.raw("VariableLinks"))
                            .into_iter()
                            .find(|el| {
                                string_value(el, "PropertyName").as_deref() == Some("ScalarValue")
                            })
                            .map(|el| el.raw("LinkedVariables").map(int_array).unwrap_or_default())
                            .unwrap_or_default();
                        let value = match var.first() {
                            Some(&v) => pkg.read_object(v)?.0.number("FloatValue").unwrap_or(0.0),
                            None => act.number("ScalarValue").unwrap_or(0.0),
                        };
                        let desc = string_value(&out, "LinkDesc").unwrap_or_default();
                        let at = events.iter().find(|(n, _)| *n == desc).map(|(_, t)| *t);
                        match at {
                            Some(at) if (curve_value(&keys, at + 0.002) - value).abs() <= 1e-4 => {}
                            _ => {
                                return Err(format!(
                                    "material flicker {desc} = {value} differs from the curve"
                                ))
                            }
                        }
                        let mat_inst = pkg.full_path(object_value(&act, "MatInst")).to_lowercase();
                        let param = string_value(&act, "ParamName").unwrap_or_default();
                        self.flicker_mics.insert(mat_inst, (curve, param));
                    }
                }
            }
        }
        Ok(driven)
    }

    pub(super) fn engine_defaults(&self, path: &str) -> Result<Vec<Props>, String> {
        let eng = self.ex.res.package("Engine")?;
        let mut out = Vec::new();
        let mut i = eng.lookup(path).unwrap_or(0);
        while i > 0 {
            out.push(eng.read_object(i)?.0);
            i = eng.export(i).archetype;
        }
        Ok(out)
    }

    fn movable_lights(
        &mut self,
        levels: &[String],
        driven: &HashMap<(String, i32), i32>,
    ) -> Result<(), String> {
        for actor in self
            .ex
            .actors(levels, &["SpotLightMovable", "PointLightMovable"])?
        {
            let pkg = actor.package.clone();
            let props = &actor.props;
            let comp = object_value(props, "LightComponent");
            if comp <= 0 || fixed_value(props, "Location").is_none() {
                continue;
            }
            let ce = pkg.export(comp).clone();
            let arch = if ce.archetype != 0 {
                let full = pkg.full_path(ce.archetype);
                full.split_once('.')
                    .map_or(full.clone(), |(_, r)| r.to_owned())
            } else {
                String::new()
            };
            let mut c = Props::default();
            let mut sources = vec![pkg.read_object(comp)?.0];
            sources.extend(self.engine_defaults(&arch)?);
            sources.extend(self.engine_defaults(&format!("Default__{}", pkg.class_of(&ce)))?);
            for d in sources {
                for (k, v) in d.0 {
                    if c.get(&k).is_none() {
                        c.0.push((k, v));
                    }
                }
            }
            if c.get("bEnabled").is_some() && !truthy(&c, "bEnabled") {
                continue;
            }
            let bgra = fixed_value(&c, "LightColor").ok_or("light without LightColor")?;
            let point = actor.class == "PointLightMovable";
            let key = (pkg.name().to_owned(), actor.index);
            if point && !driven.contains_key(&key) {
                continue;
            }
            let outer = if point {
                180.0
            } else {
                c.number("OuterConeAngle")
                    .unwrap_or(44.0)
                    .clamp(0.001, 89.0)
            };
            let inner = if point {
                0.0
            } else {
                c.number("InnerConeAngle")
                    .unwrap_or(0.0)
                    .max(0.0)
                    .min(outer - 0.001)
            };
            let direction =
                rotation_matrix(&fixed_value(props, "Rotation").unwrap_or(vec![0.0; 3]))[0];
            let length = norm64(direction);
            let location = fixed_value(props, "Location").unwrap();
            self.lights.push(Light {
                pos: [location[0], location[1], location[2]],
                dir: direction.map(|d| d / length),
                radius: c.number("Radius").ok_or("light without Radius")?,
                falloff: c
                    .number("FalloffExponent")
                    .ok_or("light without FalloffExponent")?,
                outer: outer.to_radians(),
                inner: inner.to_radians(),
                rgb: [bgra[2], bgra[1], bgra[0]].map(|v| (v / 255.0).powf(2.2)),
                brightness: c.number("Brightness").unwrap_or(1.0),
                curve: driven.get(&key).copied().unwrap_or(-1),
                point,
                baked: false,
                draws: Vec::new(),
                bbox: ([0.0; 3], [0.0; 3]),
            });
        }
        for light in &mut self.lights {
            if light.point {
                light.bbox = (
                    light.pos.map(|p| p - light.radius),
                    light.pos.map(|p| p + light.radius),
                );
                continue;
            }
            let d = light.dir;
            let mut u = cross(
                d,
                if d[2].abs() < 0.9 {
                    [0.0, 0.0, 1.0]
                } else {
                    [1.0, 0.0, 0.0]
                },
            );
            let n = norm64(u);
            u = u.map(|c| c / n);
            let v = cross(d, u);
            let step = 2.0 * std::f64::consts::PI / 32.0;
            let (co, so) = (light.outer.cos(), light.outer.sin());
            let mut pts: Vec<[f64; 3]> = (0..32)
                .map(|k| {
                    let t = k as f64 * step + 0.0;
                    let (ct, st) = (t.cos(), t.sin());
                    std::array::from_fn(|i| d[i] * co + (u[i] * ct + v[i] * st) * so)
                })
                .collect();
            pts.push(d);
            pts.push([0.0; 3]);
            let pts: Vec<[f64; 3]> = pts
                .iter()
                .map(|p| std::array::from_fn(|i| light.pos[i] + p[i] * light.radius))
                .collect();
            let pad = 0.05 * light.radius;
            let lo: [f64; 3] = std::array::from_fn(|i| {
                pts.iter().map(|p| p[i]).fold(f64::INFINITY, f64::min) - pad
            });
            let hi: [f64; 3] = std::array::from_fn(|i| {
                pts.iter().map(|p| p[i]).fold(f64::NEG_INFINITY, f64::max) + pad
            });
            light.bbox = (lo, hi);
        }
        Ok(())
    }

    fn spawns(&self, pkg: &Package) -> Result<(Vec<[f64; 3]>, Vec<i64>), String> {
        let mut spawns = Vec::new();
        let mut costs = Vec::new();
        for (offset, e) in pkg.exports.iter().enumerate() {
            if pkg.class_of(e) == "PlayerStart" {
                let props = pkg.read_object(offset as i32 + 1)?.0;
                let l = fixed_value(&props, "Location").unwrap_or(vec![0.0; 3]);
                spawns.push([l[0], l[1], l[2]]);
                costs.push(props.number("ExtraCost").unwrap_or(0.0) as i64);
            }
        }
        Ok((spawns, costs))
    }

    // --- sun ---------------------------------------------------------------------

    fn draw_triangles(w: usize, h: usize, px: &[[f64; 2]], tris: &[[i64; 3]], ids: bool) -> Image {
        let mut img = if ids {
            Image {
                width: w,
                height: h,
                channels: 4,
                data: [0xffu8; 4].repeat(w * h),
            }
        } else {
            Image::new(w, h, 1)
        };
        for (k, t) in tris.iter().enumerate() {
            let pts: Vec<(i32, i32)> = t
                .iter()
                .map(|&v| (px[v as usize][0] as i32, px[v as usize][1] as i32))
                .collect();
            if ids {
                polygon_fill(&mut img, &pts, &(k as i32).to_le_bytes());
            } else {
                polygon_fill(&mut img, &pts, &[255]);
            }
        }
        img
    }

    fn fill_shadow_gutters(&mut self, records: &[Record]) {
        let mut masks: Vec<(usize, Image)> = Vec::new();
        for rec in records {
            let RecSun::Shadow { field, scale, bias } = &rec.sun else {
                continue;
            };
            let (w, h) = (self.fields[*field].w, self.fields[*field].h);
            let lm_uv = rec.lm_uv.as_ref().unwrap();
            let px: Vec<[f64; 2]> = lm_uv
                .iter()
                .map(|u| {
                    [
                        (u[0] as f64 * scale[0] + bias[0]) * w as f64 - 0.5,
                        (u[1] as f64 * scale[1] + bias[1]) * h as f64 - 0.5,
                    ]
                })
                .collect();
            let slot = match masks.iter().position(|(f, _)| f == field) {
                Some(s) => s,
                None => {
                    masks.push((*field, Image::new(w, h, 1)));
                    masks.len() - 1
                }
            };
            for s in &rec.sections {
                for t in &s.tris {
                    let pts: Vec<(i32, i32)> = t
                        .iter()
                        .map(|&v| (px[v as usize][0] as i32, px[v as usize][1] as i32))
                        .collect();
                    polygon_fill(&mut masks[slot].1, &pts, &[255]);
                }
            }
        }
        for (field, mask) in masks {
            let f = &mut self.fields[field];
            let mut filled: Vec<bool> = mask.data.iter().map(|&v| v > 0).collect();
            let mut img: Vec<[f32; 1]> = f.data.iter().map(|&v| [v]).collect();
            dilate(&mut img, &mut filled, f.w, f.h, 4);
            f.data = img.iter().map(|v| v[0]).collect();
        }
    }

    fn runtime_sun(&mut self, records: &mut [Record]) {
        self.fill_shadow_gutters(records);
        let sun = self.sun.as_ref().unwrap();
        let to_light = sun.to_light;
        for rec in records.iter_mut() {
            let n = rec.pos.len();
            rec.sun_v = vec![[0; 4]; n];
            rec.shadow = -1;
            rec.sun_lit = None;
            if matches!(rec.sun, RecSun::None) {
                continue;
            }
            let normals = rec.normals.as_ref().unwrap();
            let mut ndl = Vec::with_capacity(n);
            for (i, nv) in normals.iter().enumerate() {
                let len = norm64(*nv).max(1e-6);
                let u = nv.map(|c| c / len);
                let d = ((u[0] * to_light[0] + u[1] * to_light[1]) + u[2] * to_light[2])
                    .clamp(0.0, 1.0);
                rec.sun_v[i][2] = (d * 65535.0).round_ties_even() as u16;
                ndl.push(d);
            }
            let mut shadow = vec![1.0; n];
            rec.shadow = -2;
            if let RecSun::Shadow { field, scale, bias } = &rec.sun {
                let lm_uv = rec.lm_uv.as_ref().unwrap();
                for (i, u) in lm_uv.iter().enumerate() {
                    let suv = [
                        u[0] as f64 * scale[0] + bias[0],
                        u[1] as f64 * scale[1] + bias[1],
                    ];
                    rec.sun_v[i][0] = (suv[0].clamp(0.0, 1.0) * 65535.0).round_ties_even() as u16;
                    rec.sun_v[i][1] = (suv[1].clamp(0.0, 1.0) * 65535.0).round_ties_even() as u16;
                    shadow[i] =
                        decode_sun_shadow(sample_field(&self.fields[*field], suv[0], suv[1]));
                }
                rec.shadow = match self.shadow_maps.iter().position(|f| f == field) {
                    Some(i) => i as i32,
                    None => {
                        self.shadow_maps.push(*field);
                        self.shadow_maps.len() as i32 - 1
                    }
                };
            }
            rec.sun_lit = Some(ndl.iter().zip(&shadow).map(|(d, s)| d * s).collect());
        }
    }

    #[allow(clippy::too_many_arguments)]
    fn sun_term(
        &self,
        rec: &Record,
        tris: &[[i64; 3]],
        ids: &[i32],
        w: usize,
        texels: &[(usize, usize)],
        px: &[[f64; 2]],
        sun_rgb: [f32; 3],
        to_light: [f64; 3],
    ) -> Vec<[f64; 3]> {
        let normals = rec.normals.as_ref().unwrap();
        texels
            .iter()
            .map(|&(y, x)| {
                let t = tris[ids[y * w + x] as usize];
                let bary = texel_bary(px, t, x, y);
                let mut n = [0.0; 3];
                for k in 0..3 {
                    n[k] = ((0.0 + normals[t[0] as usize][k] * bary[0])
                        + normals[t[1] as usize][k] * bary[1])
                        + normals[t[2] as usize][k] * bary[2];
                }
                let len = norm64(n).max(1e-6);
                n = n.map(|c| c / len);
                let ndl = ((n[0] * to_light[0] + n[1] * to_light[1]) + n[2] * to_light[2])
                    .clamp(0.0, 1.0);
                let mut shadow = 1.0f64;
                if let RecSun::Shadow { field, scale, bias } = &rec.sun {
                    let lm = rec.lm_uv.as_ref().unwrap();
                    let mut suv = [0.0; 2];
                    for k in 0..2 {
                        suv[k] = (((0.0 + lm[t[0] as usize][k] as f64 * bary[0])
                            + lm[t[1] as usize][k] as f64 * bary[1])
                            + lm[t[2] as usize][k] as f64 * bary[2])
                            * scale[k]
                            + bias[k];
                    }
                    shadow = decode_sun_shadow(sample_field(&self.fields[*field], suv[0], suv[1]));
                }
                let lit = ndl * shadow;
                sun_rgb.map(|c| c as f64 * lit)
            })
            .collect()
    }

    /// Baked lights (Light::baked) on `curve` per texel as street_lights.h shades them: colour * brightness
    /// * pow(saturate(1 - d^2/R^2), falloff) * cone^2 * N.L, with the face normal turned to the play camera.
    /// Flickering lights (curve >= 0) at brightness 1. Only on lit triangles (`lit`: opaque or masked,
    /// lightmapped), the batches the runtime pass draws.
    #[allow(clippy::too_many_arguments)]
    fn lamp_term(
        &self,
        rec: &Record,
        tris: &[[i64; 3]],
        lit: &[bool],
        ids: &[i32],
        w: usize,
        texels: &[(usize, usize)],
        px: &[[f64; 2]],
        curve: i32,
        floors: &HashMap<i64, Vec<[f64; 4]>>,
    ) -> Vec<[f64; 3]> {
        let dot = |a: [f64; 3], b: [f64; 3]| (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2];
        let sub = |a: [f64; 3], b: [f64; 3]| -> [f64; 3] { std::array::from_fn(|k| a[k] - b[k]) };
        let eye_x = self.plane_x - 2100.0;
        // Highest walkable collision at y no higher than z (+8): where the player and so the camera would be.
        let floor_under = |y: f64, z: f64| -> Option<f64> {
            let mut best: Option<f64> = None;
            for s in floors.get(&((y / FLOOR_BUCKET).floor() as i64)).into_iter().flatten() {
                let (y0, z0, y1, z1) = (s[0], s[1], s[2], s[3]);
                if y < y0.min(y1) || y > y0.max(y1) || (y1 - y0).abs() < 1e-6 {
                    continue;
                }
                let at = z0 + (z1 - z0) * (y - y0) / (y1 - y0);
                if at <= z + 8.0 && best.is_none_or(|b| at > b) {
                    best = Some(at);
                }
            }
            best
        };
        texels
            .iter()
            .map(|&(y, x)| {
                let mut add = [0.0; 3];
                let ti = ids[y * w + x] as usize;
                if !lit[ti] {
                    return add;
                }
                let t = tris[ti];
                let bary = texel_bary(px, t, x, y);
                let v: [[f64; 3]; 3] = std::array::from_fn(|i| rec.pos[t[i] as usize].map(|c| c as f64));
                let p: [f64; 3] =
                    std::array::from_fn(|k| (v[0][k] * bary[0] + v[1][k] * bary[1]) + v[2][k] * bary[2]);
                let n = cross(sub(v[1], v[0]), sub(v[2], v[0]));
                let len = norm64(n);
                if len < 1e-12 {
                    return add;
                }
                // The camera sits 2100 in front of the plane, 390 above the floor under the texel: faces turn to it;
                // surfaces seen edge-on from there (side walls) take whichever face the light is on.
                let eye_z = floor_under(p[1], p[2]).map_or(p[2], |f| f) + 390.0;
                let eye = [eye_x - p[0], 0.0, eye_z - p[2]];
                let facing = dot(n, eye) / (len * norm64(eye));
                let n = n.map(|c| c / len * if facing < 0.0 { -1.0 } else { 1.0 });
                for light in self.lights.iter().filter(|l| l.baked && l.curve == curve) {
                    let l = sub(light.pos, p);
                    let d2 = dot(l, l);
                    if d2 >= light.radius * light.radius {
                        continue;
                    }
                    let r = 1.0 / d2.max(1e-12).sqrt();
                    let att = (1.0 - d2 / (light.radius * light.radius)).max(1e-4).powf(light.falloff);
                    let s = if light.point {
                        1.0
                    } else {
                        let cone = 1.0 / (light.inner.cos() - light.outer.cos()).max(1e-4);
                        ((-dot(l, light.dir) * r - light.outer.cos()) * cone).clamp(0.0, 1.0)
                    };
                    let nl = dot(n, l) * r;
                    let nl = if facing.abs() < 0.05 { nl.abs() } else { nl.clamp(0.0, 1.0) };
                    let brightness = if curve < 0 { light.brightness } else { 1.0 };
                    let k = brightness * att * s * s * nl;
                    for c in 0..3 {
                        add[c] += light.rgb[c] * k;
                    }
                }
                add
            })
            .collect()
    }

    fn bake_sun(&mut self, records: &mut [Record], sun: bool) -> Result<(), String> {
        let mut atlases: Vec<(i32, Vec<usize>)> = Vec::new();
        for (ri, rec) in records.iter().enumerate() {
            if rec.lightmap >= 0 {
                match atlases.iter_mut().find(|(t, _)| *t == rec.lightmap) {
                    Some(slot) => slot.1.push(ri),
                    None => atlases.push((rec.lightmap, vec![ri])),
                }
            }
        }
        if sun {
            self.fill_shadow_gutters(records);
        }
        let (sun_rgb, to_light) = match (&self.sun, sun) {
            (Some(s), true) => (s.rgb.map(|c| c * s.brightness as f32), s.to_light),
            _ => ([0.0; 3], [0.0; 3]),
        };
        let lamps = self.lights.iter().any(|l| l.baked);
        // Each flicker curve's distinct lit brightness keys: one lightmap twin each (constant-interpolated tracks).
        let mut twin_levels: Vec<(i32, Vec<f64>)> = Vec::new();
        for light in self.lights.iter().filter(|l| l.baked && l.curve >= 0) {
            if twin_levels.iter().any(|(c, _)| *c == light.curve) {
                continue;
            }
            let mut levels: Vec<f64> = self.curves[light.curve as usize]
                .1
                .iter()
                .map(|&(_, v)| v)
                .filter(|&v| v > 0.0)
                .collect();
            levels.sort_by(f64::total_cmp);
            levels.dedup();
            twin_levels.push((light.curve, levels));
        }
        // Walkable plane collision (slopes up to 45 degrees) by Y bucket, for lamp_term's camera height.
        let mut floors: HashMap<i64, Vec<[f64; 4]>> = HashMap::new();
        for s in self.segments.iter().filter(|s| lamps && (s[3] - s[1]).abs() <= (s[2] - s[0]).abs()) {
            let (a, b) = (s[0].min(s[2]), s[0].max(s[2]));
            for k in (a / FLOOR_BUCKET).floor() as i64..=(b / FLOOR_BUCKET).floor() as i64 {
                floors.entry(k).or_default().push(*s);
            }
        }
        for (tid, recs) in atlases {
            let hub_only = self.lab && recs.iter().all(|&ri| {
                records[ri].sections.iter().all(|s| s.flags & lab::FLAG_HUB_ONLY != 0)
            });
            let base = self.lightmap_base[&tid].clone();
            let (w, h) = (base.w, base.h);
            let mut out = base.data.clone();
            let mut filled = vec![false; w * h];
            type Fit = ([f64; 3], Vec<[f32; 3]>);
            // (record, texels, base fit, (curve, per level: brightness and fit))
            let mut results: Vec<(usize, Vec<(usize, usize)>, Fit, Option<(i32, Vec<(f64, Fit)>)>)> = Vec::new();
            for ri in recs {
                let rec = &records[ri];
                let tris: Vec<[i64; 3]> = rec
                    .sections
                    .iter()
                    .flat_map(|s| s.tris.iter().copied())
                    .collect();
                let px: Vec<[f64; 2]> = rec
                    .uv1
                    .iter()
                    .map(|u| [u[0] * w as f64 - 0.5, u[1] * h as f64 - 0.5])
                    .collect();
                let img = Self::draw_triangles(w, h, &px, &tris, true);
                let ids: Vec<i32> = img
                    .data
                    .chunks_exact(4)
                    .map(|b| i32::from_le_bytes([b[0], b[1], b[2], b[3]]))
                    .collect();
                let texels: Vec<(usize, usize)> = (0..h)
                    .flat_map(|y| (0..w).map(move |x| (y, x)))
                    .filter(|&(y, x)| ids[y * w + x] >= 0)
                    .collect();
                if texels.is_empty() {
                    continue;
                }
                for &(y, x) in &texels {
                    filled[y * w + x] = true;
                }
                let mut total: Vec<[f64; 3]> = texels
                    .iter()
                    .map(|&(y, x)| {
                        std::array::from_fn(|k| base.data[y * w + x][k] as f64 * rec.tint[k])
                    })
                    .collect();
                if sun && !matches!(rec.sun, RecSun::None) {
                    let (sun_rgb, to_light) = match rec.room_sun {
                        Some(i) => {
                            let s = &self.room_suns[i].1;
                            (s.rgb.map(|c| c * s.brightness as f32), s.to_light)
                        }
                        None => (sun_rgb, to_light),
                    };
                    let term = self.sun_term(rec, &tris, &ids, w, &texels, &px, sun_rgb, to_light);
                    for (t, s) in total.iter_mut().zip(term) {
                        for k in 0..3 {
                            t[k] += s[k];
                        }
                    }
                }
                for t in &mut total {
                    *t = t.map(|v| (v * self.light_scale).powf(1.0 / 2.2));
                }
                let mut flicker: Option<(i32, Vec<[f64; 3]>)> = None;
                if lamps && rec.mover < 0 {
                    let lit: Vec<bool> = rec
                        .sections
                        .iter()
                        .flat_map(|s| {
                            let ok = s.tint.is_none() && s.flags & (FLAG_ALPHA | FLAG_ADDITIVE | FLAG_SKY) == 0;
                            s.tris.iter().map(move |_| ok)
                        })
                        .collect();
                    // The runtime adds the spot to the squared display lightmap: sqrt(m^2 + light).
                    let term = self.lamp_term(rec, &tris, &lit, &ids, w, &texels, &px, -1, &floors);
                    for (t, a) in total.iter_mut().zip(term) {
                        *t = std::array::from_fn(|k| (t[k] * t[k] + a[k]).sqrt());
                    }
                    for (curve, _) in &twin_levels {
                        let term = self.lamp_term(rec, &tris, &lit, &ids, w, &texels, &px, *curve, &floors);
                        if !term.iter().any(|a| a.iter().any(|&v| v > 1e-4)) {
                            continue;
                        }
                        if flicker.is_some() {
                            return Err("a lightmap reached by two flicker curves".into());
                        }
                        flicker = Some((*curve, term));
                    }
                }
                let fit = |total: &[[f64; 3]]| -> Fit {
                    let peak: [f64; 3] = std::array::from_fn(|k| {
                        let mut column: Vec<f64> = total.iter().map(|t| t[k]).collect();
                        percentile99(&mut column)
                    });
                    let tint = rec.tint.map(|v| v.powf(1.0 / 2.2));
                    // Lamp pools in dark rooms reach far past the sun bake's x8 limit.
                    let steps = SUN_TINT_STEPS.iter().chain(if lamps { &[12.0, 16.0, 24.0, 32.0, 48.0, 64.0][..] } else { &[] });
                    let boost = steps
                        .copied()
                        .find(|&k| (0..3).all(|i| peak[i] <= tint[i] * k + 1e-6))
                        .unwrap_or(if lamps { 64.0 } else { SUN_TINT_STEPS[SUN_TINT_STEPS.len() - 1] });
                    let new_tint = tint.map(|v| py_round(v * boost, 2));
                    let values = total
                        .iter()
                        .map(|t| std::array::from_fn(|k| (t[k] / new_tint[k].max(1e-3)).clamp(0.0, 1.0) as f32))
                        .collect();
                    (new_tint, values)
                };
                let twin = flicker.map(|(curve, term)| {
                    let levels = &twin_levels.iter().find(|(c, _)| *c == curve).unwrap().1;
                    let fits = levels
                        .iter()
                        .map(|&b| {
                            let lit: Vec<[f64; 3]> = total
                                .iter()
                                .zip(&term)
                                .map(|(t, a)| std::array::from_fn(|k| (t[k] * t[k] + b * a[k]).sqrt()))
                                .collect();
                            (b, fit(&lit))
                        })
                        .collect();
                    (curve, fits)
                });
                results.push((ri, texels, fit(&total), twin));
            }
            // The four hub papers share a lightmap. Fold their per-chart tint into it
            // so they use one batch without losing their individual baked lighting.
            let hub_tint = (hub_only && results.len() > 1 && results.iter().all(|r| r.3.is_none()))
                .then(|| {
                    std::array::from_fn(|k| {
                        results.iter().map(|(_, _, (tint, _), _)| tint[k]).fold(1.0, f64::max)
                    })
                });
            for (ri, texels, (tint, values), _) in &results {
                records[*ri].tint = hub_tint.unwrap_or(*tint);
                for (&(y, x), v) in texels.iter().zip(values) {
                    out[y * w + x] = match hub_tint {
                        Some(common) => std::array::from_fn(|k| v[k] * (tint[k] / common[k]) as f32),
                        None => *v,
                    };
                }
            }
            let mut twin_textures: Vec<((i32, usize), i32)> = Vec::new();
            for (_, _, _, twin) in &results {
                let Some((curve, fits)) = twin else { continue };
                for k in 0..fits.len() {
                    if twin_textures.iter().any(|(key, _)| *key == (*curve, k)) {
                        continue;
                    }
                    let mut img = out.clone();
                    for (_, texels, _, other) in &results {
                        if let Some((c, fits)) = other {
                            if c == curve {
                                for (&(y, x), v) in texels.iter().zip(&fits[k].1 .1) {
                                    img[y * w + x] = *v;
                                }
                            }
                        }
                    }
                    let mut f = filled.clone();
                    dilate(&mut img, &mut f, w, h, 8);
                    let small = self.shrink(Img3 { w, h, data: img });
                    let chain = encode_chain_dxt1(&small, &self.ex);
                    let id = self.ex.add_texture(
                        &format!("lightmap twin {tid} {curve} {k}"),
                        FMT_DXT1,
                        small.w as u32,
                        small.h as u32,
                        chain,
                        mip_count(small.w, small.h),
                    );
                    twin_textures.push(((*curve, k), id));
                }
            }
            for (ri, _, _, twin) in results {
                if let Some((curve, fits)) = twin {
                    let levels = fits
                        .into_iter()
                        .enumerate()
                        .map(|(k, (b, (tint, _)))| {
                            let id = twin_textures.iter().find(|(key, _)| *key == (curve, k)).unwrap().1;
                            (b, id, tint)
                        })
                        .collect();
                    records[ri].twin = Some((curve, levels));
                }
            }
            dilate(&mut out, &mut filled, w, h, 8);
            let small = self.shrink(Img3 { w, h, data: out });
            let chain = encode_chain_dxt1(&small, &self.ex);
            self.lightmap_pixels.insert(tid, small);
            self.ex.textures[tid as usize].data = chain;
        }
        Ok(())
    }

    fn sun_section(&self, batch_shadows: &[i32], sun_vertices: &[[u16; 4]]) -> Vec<u8> {
        let sun = self.sun.as_ref().unwrap();
        let (bias, scale, exponent) = sun_shadow_decode();
        let mut body = Vec::new();
        for c in sun.rgb {
            put(&mut body, &(c * sun.brightness as f32).to_le_bytes());
        }
        f32s(&mut body, &[bias, scale, exponent]);
        put(&mut body, &(self.shadow_maps.len() as u32).to_le_bytes());
        put(&mut body, &(batch_shadows.len() as u32).to_le_bytes());
        for &field in &self.shadow_maps {
            let f = &self.fields[field];
            let (mut w, mut h, mut level) = (f.w, f.h, f.data.clone());
            let mut data = Vec::new();
            let mut mips = 0u16;
            loop {
                data.extend(
                    level
                        .iter()
                        .map(|v| (v.clamp(0.0, 1.0) * 255.0).round_ties_even() as u8),
                );
                mips += 1;
                if w.min(h) < 2 {
                    break;
                }
                let (nw, nh) = (w / 2, h / 2);
                let mut next = Vec::with_capacity(nw * nh);
                for y in 0..nh {
                    for x in 0..nw {
                        let at = |yy: usize, xx: usize| level[yy * w + xx];
                        // numpy 2-D reshape(h, 2, w, 2).mean((1, 3)): row pairs first.
                        next.push(
                            ((at(2 * y, 2 * x) + at(2 * y, 2 * x + 1))
                                + (at(2 * y + 1, 2 * x) + at(2 * y + 1, 2 * x + 1)))
                                / 4.0,
                        );
                    }
                }
                level = next;
                w = nw;
                h = nh;
            }
            put(&mut body, &10u32.to_le_bytes());
            put(&mut body, &(f.w as u16).to_le_bytes());
            put(&mut body, &(f.h as u16).to_le_bytes());
            put(&mut body, &mips.to_le_bytes());
            put(&mut body, &0u16.to_le_bytes());
            put(&mut body, &(data.len() as u32).to_le_bytes());
            let pad = (4 - data.len() % 4) % 4;
            body.extend(data);
            body.resize(body.len() + pad, 0);
        }
        for s in batch_shadows {
            put(&mut body, &s.to_le_bytes());
        }
        put(&mut body, &(sun_vertices.len() as u32).to_le_bytes());
        for v in sun_vertices {
            for c in v {
                put(&mut body, &c.to_le_bytes());
            }
        }
        let mut out = b"MN9S".to_vec();
        put(&mut out, &1u32.to_le_bytes());
        put(&mut out, &(body.len() as u32).to_le_bytes());
        out.extend(body);
        out
    }

    // --- extra records ----------------------------------------------------------------

    fn decal_records(&mut self, levels: &[String]) -> Result<Vec<Record>, String> {
        let mut out = Vec::new();
        for actor in self
            .ex
            .actors(levels, &["DecalActorMovable", "DecalActor"])?
        {
            let pkg = actor.package.clone();
            let comp = object_value(&actor.props, "Decal");
            if comp <= 0 || truthy(&actor.props, "bHidden") {
                continue;
            }
            let cp = pkg.read_object(comp)?.0;
            let material = object_value(&cp, "DecalMaterial");
            let Some(hit) = fixed_value(&cp, "HitLocation") else {
                continue;
            };
            if material == 0 {
                continue;
            }
            self.spelling = Some(actor.level.clone());
            let (diffuse, flags) = match self.baked_texture(&pkg, material)? {
                Some(id) => (id, FLAG_ALPHA),
                None => self.material(&pkg, material)?,
            };
            if diffuse < 0 {
                continue;
            }
            let normal = fixed_value(&cp, "HitNormal").unwrap_or(vec![-1.0, 0.0, 0.0]);
            // The Ray stage projects its stains onto pipes and machine sides, which a flat quad cannot follow (it
            // floats over the boss room's monitors): only the floor ones stay.
            if actor.level.to_lowercase().starts_with("map16_") && normal[2] < 0.9 {
                continue;
            }
            let tangent = fixed_value(&cp, "HitTangent").unwrap_or(vec![0.0, -1.0, 0.0]);
            let binormal = fixed_value(&cp, "HitBinormal").unwrap_or(vec![0.0, 0.0, 1.0]);
            let width = cp.number("Width").unwrap_or(200.0);
            let height = cp.number("Height").unwrap_or(200.0);
            let uv: Vec<[f32; 2]> = vec![[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]];
            let pos = uv
                .iter()
                .map(|&[u, v]| {
                    std::array::from_fn(|k| {
                        (((hit[k] + normal[k]) + tangent[k] * (0.5 - u as f64) * width)
                            + binormal[k] * (0.5 - v as f64) * height)
                            as f32
                    })
                })
                .collect();
            let flags = (if flags != 0 { flags } else { FLAG_ALPHA }) | FLAG_TWO_SIDED;
            out.push(Record::scenery(
                pos,
                uv,
                vec![Section {
                    tris: vec![[0, 1, 2], [0, 2, 3]],
                    diffuse,
                    flags,
                    tint: None,
                    glow_uv: false,
                }],
                -1,
            ));
        }
        Ok(out)
    }

    fn spinning_records(&mut self, levels: &[String]) -> Result<Vec<Record>, String> {
        let mut out = Vec::new();
        let mut meshes: HashMap<(String, i32), Rc<SkeletalMesh>> = HashMap::new();
        for actor in self.ex.actors(levels, &["SkeletalMeshActor"])? {
            let pkg = actor.package.clone();
            let props = &actor.props;
            let comp = object_value(props, "SkeletalMeshComponent");
            let Some(location) = fixed_value(props, "Location") else {
                continue;
            };
            if comp <= 0 {
                continue;
            }
            let cp = pkg.read_object(comp)?.0;
            let reference = object_value(&cp, "SkeletalMesh");
            if reference == 0 {
                continue;
            }
            let full = pkg.full_path(reference);
            if full.rsplit('.').next() != Some("MiB_AiRFan00") {
                continue;
            }
            let prefix = "MiB_Fan_";
            let (hp, hi) = self.ex.resolve_some(&pkg, reference)?;
            let key = (hp.name().to_owned(), hi);
            let mesh = match meshes.get(&key) {
                Some(m) => m.clone(),
                None => {
                    let m = Rc::new(SkeletalMesh::read(&hp, hi)?);
                    meshes.insert(key, m.clone());
                    m
                }
            };
            let draw_scale = props.number("DrawScale").unwrap_or(1.0);
            let scale: Vec<f64> = fixed_value(props, "DrawScale3D")
                .unwrap_or(vec![1.0; 3])
                .iter()
                .map(|s| s * draw_scale)
                .collect();
            let world = transform(
                &location,
                &fixed_value(props, "Rotation").unwrap_or(vec![0.0; 3]),
                &scale,
            );
            let rows = mesh.positions.len();
            let pos = mesh
                .positions
                .iter()
                .map(|p| {
                    let o =
                        rows_matmul4([p[0] as f64, p[1] as f64, p[2] as f64, 1.0], &world, rows);
                    [o[0] as f32, o[1] as f32, o[2] as f32]
                })
                .collect();
            let mut sections = Vec::new();
            for sec in &mesh.sections {
                let (diffuse, flags) = self.material(&hp, mesh.materials[sec.material as usize])?;
                let first = sec.first as usize;
                let tris = mesh.indices[first..first + sec.tris as usize * 3]
                    .chunks_exact(3)
                    .map(|t| [t[0] as i64, t[1] as i64, t[2] as i64])
                    .collect();
                sections.push(Section {
                    tris,
                    diffuse,
                    flags: flags | FLAG_TWO_SIDED,
                    tint: Some(SPINNING_TINT),
                    glow_uv: false,
                });
            }
            let count = self
                .movers
                .iter()
                .filter(|(_, m)| m.name.starts_with(prefix))
                .count();
            let name = format!("{prefix}{count}");
            let index = self.movers.len() as i32;
            self.movers.push((
                name.clone(),
                Mover {
                    name,
                    location: [location[0], location[1], location[2]],
                    segments: Vec::new(),
                    batches: Vec::new(),
                    index,
                },
            ));
            out.push(Record::scenery(pos, mesh.uvs.clone(), sections, index));
        }
        Ok(out)
    }

    /// Power Plant MN9Turbine wings (mesh from the component's archetype): movers "EGP_Turbine_N" the runtime spins
    /// about X (src/turbines.h). Not collision: touching one kills (MN9Turbine.Touch).
    /// Story emitters the script toggles (`story_emitters`: actor name, mover name) whose single mesh particle
    /// stands still (AfterEv07's BlackPrisonScreen00/01): their first emitter's mesh at its start size / rotation /
    /// location, unlit, as a mover the script hides and shows.
    fn story_emitter_records(&mut self, levels: &[String]) -> Result<Vec<Record>, String> {
        let mut out = Vec::new();
        if self.story_emitters.is_empty() {
            return Ok(out);
        }
        let mut found = Vec::new();
        let archetypes = crate::ue3::archetypes::Archetypes::new(&self.ex.res);
        for actor in self.ex.actors(levels, &["Emitter"])? {
            let object = actor.package.object_name(actor.index).to_owned();
            let Some(name) = self.story_emitters.iter().find(|(a, _)| *a == object).map(|(_, n)| n.clone()) else {
                continue;
            };
            let props = &actor.props;
            let location = fixed_value(props, "Location").unwrap_or(vec![0.0; 3]);
            let comp = object_value(props, "ParticleSystemComponent");
            if comp <= 0 {
                continue;
            }
            let pkg = archetypes.package(&actor.level)?;
            let template = object_value(&actor.package.read_object(comp)?.0, "Template");
            let (spkg, system) = archetypes.locate(&pkg, template)?;
            let emitter = int_array(archetypes.props(&spkg, system)?.raw("Emitters").unwrap_or(&[]))
                .first().copied().unwrap_or(0);
            if emitter == 0 {
                continue;
            }
            let (epkg, emitter) = archetypes.locate(&spkg, emitter)?;
            let lod = int_array(archetypes.props(&epkg, emitter)?.raw("LODLevels").unwrap_or(&[]))
                .first().copied().unwrap_or(0);
            let (lpkg, lod) = archetypes.locate(&epkg, lod)?;
            let lod_props = archetypes.props(&lpkg, lod)?;
            let mut modules = int_array(lod_props.raw("Modules").unwrap_or(&[]));
            modules.push(object_value(&lod_props, "RequiredModule"));
            modules.push(object_value(&lod_props, "TypeDataModule"));
            let (mut mesh_ref, mut material) = (None, None);
            let (mut size, mut rotation, mut offset) = (vec![1.0; 3], vec![0.0; 3], vec![0.0; 3]);
            for module in modules.into_iter().filter(|&m| m != 0) {
                let (mpkg, mi) = archetypes.locate(&lpkg, module)?;
                let mp = archetypes.props(&mpkg, mi)?;
                let value = |key: &str| super::super::effects::Distribution::of(mp.get(key)).map(|d| d.value(0.0));
                match mpkg.package.class_of(mpkg.package.export(mi)) {
                    "ParticleModuleTypeDataMesh" => mesh_ref = Some((mpkg.package.clone(), object_value(&mp, "Mesh"))),
                    "ParticleModuleRequired" => material = Some((mpkg.package.clone(), object_value(&mp, "Material"))),
                    "ParticleModuleSize" => size = value("StartSize").unwrap_or(size),
                    "ParticleModuleMeshRotation" => rotation = value("StartRotation").unwrap_or(rotation),
                    "ParticleModuleLocation" => offset = value("StartLocation").unwrap_or(offset),
                    _ => {}
                }
            }
            let Some((mesh_pkg, mesh_ref)) = mesh_ref else { continue };
            let draw_scale = props.number("DrawScale").unwrap_or(1.0);
            let actor_rotation = fixed_value(props, "Rotation").unwrap_or(vec![0.0; 3]);
            found.push((name, location, actor_rotation, draw_scale, mesh_pkg, mesh_ref, material, size, rotation, offset));
        }
        drop(archetypes);
        for (name, location, actor_rotation, draw_scale, mesh_pkg, mesh_ref, material, size, rotation, offset) in found {
            let Some((mpkg, mesh)) = self.static_mesh(&mesh_pkg, mesh_ref)? else { continue };
            // Mesh rotation in turns: (roll, pitch, yaw) as UE3's mesh emitter builds its rotator.
            let turns = |t: f64| t * 65536.0;
            let particle = transform(&offset, &[turns(rotation[1]), turns(rotation[2]), turns(rotation[0])], &size);
            let act = transform(&location, &actor_rotation, &[draw_scale; 3]);
            let world = matmul4(&particle, &act);
            let rows = mesh.positions.len();
            let pos = mesh.positions.iter().map(|p| {
                let o = rows_matmul4([p[0] as f64, p[1] as f64, p[2] as f64, 1.0], &world, rows);
                [o[0] as f32, o[1] as f32, o[2] as f32]
            }).collect();
            let uv0: Vec<[f32; 2]> = mesh.uvs.iter().map(|u| u[0]).collect();
            let mut sections = Vec::new();
            for sec in &mesh.sections {
                let (mat_pkg, mat_ref) = match &material {
                    Some((p, m)) if *m != 0 => (p.clone(), *m),
                    _ => (mpkg.clone(), sec.material),
                };
                let (diffuse, flags) = self.material(&mat_pkg, mat_ref)?;
                let first = sec.first as usize;
                let tris = mesh.indices[first..first + sec.faces as usize * 3]
                    .chunks_exact(3)
                    .map(|t| [t[0] as i64, t[1] as i64, t[2] as i64])
                    .collect();
                sections.push(Section { tris, diffuse, flags: flags | FLAG_TWO_SIDED, tint: Some([1.0; 3]), glow_uv: false });
            }
            let index = self.movers.len() as i32;
            self.movers.push((
                name.clone(),
                Mover { name, location: [location[0], location[1], location[2]], segments: Vec::new(), batches: Vec::new(), index },
            ));
            out.push(Record::scenery(pos, uv0, sections, index));
        }
        Ok(out)
    }

    fn turbine_records(&mut self, levels: &[String]) -> Result<Vec<Record>, String> {
        let mut out = Vec::new();
        for actor in self.ex.actors(levels, &["MN9Turbine"])? {
            let pkg = actor.package.clone();
            let props = &actor.props;
            let comp = object_value(props, "StaticMeshComponent");
            let Some(location) = fixed_value(props, "Location") else {
                continue;
            };
            if comp <= 0 || truthy(props, "bHidden") {
                continue;
            }
            let mut cprops = pkg.read_object(comp)?.0;
            let mut owner = pkg.clone();
            let mut mat_owner = pkg.clone();
            let mut arch = pkg.export(comp).archetype;
            let mut arch_pkg = pkg.clone();
            while object_value(&cprops, "StaticMesh") == 0 && arch != 0 {
                let Some((hp, hi)) = self.ex.res.resolve(&arch_pkg, arch)? else {
                    break;
                };
                let (ap, _) = hp.read_object(hi)?;
                if cprops.get("Materials").is_none() && ap.get("Materials").is_some() {
                    mat_owner = hp.clone();
                }
                for (k, v) in ap.0 {
                    if cprops.get(&k).is_none() {
                        cprops.0.push((k, v));
                    }
                }
                owner = hp.clone();
                arch = hp.export(hi).archetype;
                arch_pkg = hp;
            }
            let mesh_ref = object_value(&cprops, "StaticMesh");
            if mesh_ref == 0 {
                continue;
            }
            let Some((mpkg, mesh)) = self.static_mesh(&owner, mesh_ref)? else {
                continue;
            };
            let v3 = |p: &Props, k: &str, d: f64| fixed_value(p, k).unwrap_or(vec![d; 3]);
            let scale = cprops.number("Scale").unwrap_or(1.0);
            let comp_m = transform(
                &v3(&cprops, "Translation", 0.0),
                &v3(&cprops, "Rotation", 0.0),
                &v3(&cprops, "Scale3D", 1.0)
                    .iter()
                    .map(|s| s * scale)
                    .collect::<Vec<_>>(),
            );
            let draw_scale = props.number("DrawScale").unwrap_or(1.0);
            let act = transform(
                &location,
                &v3(props, "Rotation", 0.0),
                &v3(props, "DrawScale3D", 1.0)
                    .iter()
                    .map(|s| s * draw_scale)
                    .collect::<Vec<_>>(),
            );
            let world = matmul4(&comp_m, &act);
            let rows = mesh.positions.len();
            let pos = mesh
                .positions
                .iter()
                .map(|p| {
                    let o =
                        rows_matmul4([p[0] as f64, p[1] as f64, p[2] as f64, 1.0], &world, rows);
                    [o[0] as f32, o[1] as f32, o[2] as f32]
                })
                .collect();
            let uv0: Vec<[f32; 2]> = mesh.uvs.iter().map(|u| u[0]).collect();
            let overrides = int_array(cprops.raw("Materials").unwrap_or(&[]));
            let mut sections = Vec::new();
            for (s_i, sec) in mesh.sections.iter().enumerate() {
                let (mat_pkg, mat_ref) = match overrides.get(s_i).copied().filter(|&m| m != 0) {
                    Some(m) => (mat_owner.clone(), m),
                    None => (mpkg.clone(), sec.material),
                };
                let (diffuse, flags) = self.material(&mat_pkg, mat_ref)?;
                let first = sec.first as usize;
                let tris = mesh.indices[first..first + sec.faces as usize * 3]
                    .chunks_exact(3)
                    .map(|t| [t[0] as i64, t[1] as i64, t[2] as i64])
                    .collect();
                sections.push(Section {
                    tris,
                    diffuse,
                    flags: flags | FLAG_TWO_SIDED,
                    tint: Some(TURBINE_TINT),
                    glow_uv: false,
                });
            }
            let prefix = "EGP_Turbine_";
            let count = self
                .movers
                .iter()
                .filter(|(_, m)| m.name.starts_with(prefix))
                .count();
            let name = format!("{prefix}{count}");
            let index = self.movers.len() as i32;
            self.movers.push((
                name.clone(),
                Mover {
                    name,
                    location: [location[0], location[1], location[2]],
                    segments: Vec::new(),
                    batches: Vec::new(),
                    index,
                },
            ));
            out.push(Record::scenery(pos, uv0, sections, index));
        }
        Ok(out)
    }

    // --- volumes -------------------------------------------------------------------

    fn ladders(&self, levels: &[String]) -> Result<Vec<[f64; 4]>, String> {
        let mut out = Vec::new();
        // MN9LadderWaterVolume: a climbable water column (water physics too, see volumes()).
        for actor in self
            .ex
            .actors(levels, &["MN9LadderVolume", "MN9LadderWaterVolume"])?
        {
            if let Some((c, h)) = self.ex.brush_box(&actor.package, &actor.props)? {
                out.push([c[1] - h[1], c[2] - h[2], c[1] + h[1], c[2] + h[2]]);
            }
        }
        Ok(out)
    }

    fn blocking_volumes(&mut self, levels: &[String]) -> Result<(), String> {
        for actor in self
            .ex
            .actors(levels, &["BlockingVolume", "MN9PlayerOnlyVolume"])?
        {
            let Some((c, h)) = self.ex.brush_box(&actor.package, &actor.props)? else {
                continue;
            };
            if truthy(&actor.props, "Rotation") || (c[0] - self.plane_x).abs() > h[0] {
                continue;
            }
            let (y, z, hy, hz) = (c[1], c[2], h[1], h[2]);
            if actor.class == "MN9PlayerOnlyVolume" && matches!(actor.props.get("bEnabled"), Some(Value::Bool(false))) {
                // Bs13_StartBattleColVol turns on this volume, not the other initially disabled brushes.
                if actor.level == "Map15_COLO_Persistent00"
                    && actor.package.object_name(actor.index) == "MN9PlayerOnlyVolume_7"
                {
                    self.colo_battle_barrier = Some([y - hy, z - hz, y + hy, z + hz]);
                }
                continue;
            }
            let corners = [
                (y - hy, z - hz),
                (y + hy, z - hz),
                (y + hy, z + hz),
                (y - hy, z + hz),
            ];
            for k in 0..4 {
                let (a, b) = (corners[k], corners[(k + 1) % 4]);
                self.segments.push([a.0, a.1, b.0, b.1]);
            }
        }
        Ok(())
    }

    /// SubSeq_WatariGlassBreak_Set: the panes InterpActor_102..115 are destroyed when Brandish's slash breaks them;
    /// the shards InterpActor_52..101 (near, SubSeq_Near_Glass_Break) and _2..51 (far) stay hidden until then and fly
    /// off on one IMF_RelativeToInitial track each, which turns with the shard's Rotation. Shards with the same
    /// rotation share a mover named "WatariNear|WatariFar <pitch> <yaw> <roll>" (rotator units).
    fn watari_glass_movers(&mut self, levels: &[String]) -> Result<(), String> {
        for actor in self.ex.actors(levels, &["InterpActor"])? {
            let full = actor.package.full_path(actor.index);
            if full.rsplit_once('.').map(|(outer, _)| outer) != Some("TheWorld.PersistentLevel") {
                continue;
            }
            let name = full.rsplit('.').next().unwrap_or("").to_owned();
            let Some(n) = name
                .strip_prefix("InterpActor_")
                .and_then(|n| n.parse::<u32>().ok())
            else {
                continue;
            };
            let display = match n {
                102..=115 => "WatariGlass".to_owned(),
                2..=101 => {
                    let r = fixed_value(&actor.props, "Rotation").unwrap_or(vec![0.0; 3]);
                    let group = if n >= 52 { "WatariNear" } else { "WatariFar" };
                    format!("{group} {} {} {}", r[0] as i32, r[1] as i32, r[2] as i32)
                }
                _ => continue,
            };
            self.mover_names.push((name, display));
        }
        Ok(())
    }

    fn mover_volumes(&mut self, levels: &[String]) -> Result<(), String> {
        for actor in self.ex.actors(levels, &["DynamicBlockingVolume"])? {
            let full = actor.package.full_path(actor.index);
            let name = full.rsplit('.').next().unwrap_or("").to_owned();
            if !self.mover_names.iter().any(|(k, _)| *k == name) {
                continue;
            }
            let Some((c, h)) = self.ex.brush_box(&actor.package, &actor.props)? else {
                continue;
            };
            let (y, z, hy, hz) = (c[1], c[2], h[1], h[2]);
            let corners = [
                (y - hy, z - hz),
                (y + hy, z - hz),
                (y + hy, z + hz),
                (y - hy, z + hz),
            ];
            let m = self.mover(&name, &actor.props);
            for k in 0..4 {
                let (a, b) = (corners[k], corners[(k + 1) % 4]);
                self.movers[m].1.segments.push([a.0, a.1, b.0, b.1]);
            }
        }
        Ok(())
    }

    fn volumes(&self, levels: &[String]) -> Result<Vec<(u32, f64, f64, f64, f64)>, String> {
        let mut out = Vec::new();
        for actor in self.ex.actors(
            levels,
            &[
                "MN9KillVolume",
                "MN9FallOutVolume",
                "MN9RestartTrigger",
                "MN9HangableActor",
                "MN9WaterVolume",
                "MN9LadderWaterVolume",
            ],
        )? {
            let props = &actor.props;
            if actor.class == "MN9HangableActor" {
                // Only the Power Plant's, Water Works', the Mine's, Factory's and challenge maps' fixed Gm29 hooks: other
                // stages ride theirs on movers or use other types. EGP12_ORB repeats EGP12's hooks: keep one per spot.
                // Mine07's and Factory's hooks are PHYS_Interpolating but no Matinee moves them.
                let level = actor.level.to_ascii_lowercase();
                let mine = level.starts_with("map07_mine");
                let factory = level.starts_with("map14_factory");
                if !(level.starts_with("map06_egp") || level.starts_with("map05_wwb") || level.starts_with("ch_single")
                    || mine || factory)
                    || (props.get("Physics").is_some() && !mine && !factory)
                    || props.get("HangableType").is_some()
                {
                    continue;
                }
                if let Some(loc) = fixed_value(props, "Location") {
                    let hook = (VOLUME_HANG, loc[1], loc[2], loc[1], loc[2]);
                    if !out.contains(&hook) {
                        out.push(hook);
                    }
                }
                continue;
            }
            if actor.class == "MN9RestartTrigger" {
                let mut cyl = object_value(props, "CylinderComponent");
                if cyl == 0 {
                    cyl = object_value(props, "CollisionComponent");
                }
                if cyl <= 0 {
                    continue;
                }
                let cp = actor.package.read_object(cyl)?.0;
                let loc = fixed_value(props, "Location").unwrap_or(vec![0.0; 3]);
                let r = cp.number("CollisionRadius").unwrap_or(64.0);
                let h = cp.number("CollisionHeight").unwrap_or(64.0);
                out.push((
                    VOLUME_CHECKPOINT,
                    loc[1] - r,
                    loc[2] - h,
                    loc[1] + r,
                    loc[2] + h,
                ));
                continue;
            }
            if let Some((c, h)) = self.ex.brush_box(&actor.package, props)? {
                let kind = match actor.class.as_str() {
                    "MN9KillVolume" => VOLUME_KILL,
                    "MN9WaterVolume" | "MN9LadderWaterVolume" => VOLUME_WATER,
                    _ => VOLUME_FALL_OUT,
                };
                let record = (kind, c[1] - h[1], c[2] - h[2], c[1] + h[1], c[2] + h[2]);
                if kind != VOLUME_WATER || !out.contains(&record) {
                    out.push(record);
                }
            }
        }
        // Merge touching slip boxes whose heights overlap (one floor is many triangle slices); floors whose
        // bSlipFloor the Kismet clears merge only among themselves.
        for melts in [false, true] {
            let mut slips: Vec<[f64; 4]> =
                self.slip_floors.iter().filter(|(_, m)| *m == melts).map(|(b, _)| *b).collect();
            slips.sort_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])));
            let mut merged: Vec<[f64; 4]> = Vec::new();
            for b in slips {
                match merged
                    .iter_mut()
                    .rev()
                    .find(|m| b[0] <= m[2] + 1.0 && b[1] <= m[3] && b[3] >= m[1])
                {
                    Some(m) => {
                        m[1] = m[1].min(b[1]);
                        m[2] = m[2].max(b[2]);
                        m[3] = m[3].max(b[3]);
                    }
                    None => merged.push(b),
                }
            }
            for b in &merged {
                out.push((if melts { VOLUME_SLIP_MELT } else { VOLUME_SLIP }, b[0], b[1], b[2], b[3]));
            }
        }
        out.sort_by(|a, b| {
            a.0.cmp(&b.0)
                .then(a.1.total_cmp(&b.1))
                .then(a.2.total_cmp(&b.2))
                .then(a.3.total_cmp(&b.3))
                .then(a.4.total_cmp(&b.4))
        });
        Ok(out)
    }

    fn emitters(&self, levels: &[String]) -> Result<Vec<(String, [f64; 3], f64, [f64; 3])>, String> {
        let mut out = Vec::new();
        for actor in self.ex.actors(levels, &["Emitter"])? {
            let props = &actor.props;
            let comp = object_value(props, "ParticleSystemComponent");
            let Some(location) = fixed_value(props, "Location") else {
                continue;
            };
            if comp <= 0 || truthy(props, "bHidden") {
                continue;
            }
            let template = object_value(&actor.package.read_object(comp)?.0, "Template");
            if template == 0 {
                continue;
            }
            // Equal X/Y DrawScale3D is a uniform scale in the emitter's plane (the Power Plant's turbine discs,
            // pitched to face the camera); other non-uniform scales stay ignored.
            let plane = match fixed_value(props, "DrawScale3D") {
                Some(s) if s.len() == 3 && s[0] == s[1] => s[0],
                _ => 1.0,
            };
            let rotation = fixed_value(props, "Rotation").unwrap_or(vec![0.0; 3]);
            out.push((
                actor.package.object_name(template).to_owned(),
                [location[0], location[1], location[2]],
                props.number("DrawScale").unwrap_or(1.0) * plane,
                std::array::from_fn(|axis| rotation[axis] * std::f64::consts::TAU / 65536.0),
            ));
        }
        // The Robot Factory boss room's holo monitors: placed MN9Shell_Bs12BG_Panel shells, flying their archetype's
        // ProjFlightTemplate (bs12_BackMonitor) in place.
        for actor in self.ex.actors(levels, &["MN9Shell_Bs12BG_Panel"])? {
            let Some(location) = fixed_value(&actor.props, "Location") else {
                continue;
            };
            let archetype = actor.package.export(actor.index).archetype;
            if archetype == 0 {
                continue;
            }
            let Some((hp, hi)) = self.ex.res.resolve(&actor.package, archetype)? else {
                continue;
            };
            let template = object_value(&hp.read_object(hi)?.0, "ProjFlightTemplate");
            if template == 0 {
                continue;
            }
            out.push((
                hp.object_name(template).to_owned(),
                [location[0], location[1], location[2]],
                1.0,
                [0.0; 3],
            ));
        }
        out.sort_by(|a, b| a.1[1].total_cmp(&b.1[1]));
        Ok(out)
    }

    fn enemies(&self, levels: &[String]) -> Result<Vec<(&'static str, [f64; 3], i32)>, String> {
        let mut out = Vec::new();
        for actor in self.ex.actors(levels, &["MN9Zk07Pawn", "MN9Zk08Pawn"])? {
            let Some(location) = fixed_value(&actor.props, "Location") else {
                continue;
            };
            let mut direction = actor.props.number("MoveDirection");
            let archetype = actor.package.export(actor.index).archetype;
            if direction.is_none() && archetype != 0 {
                if let Some((hp, hi)) = self.ex.res.resolve(&actor.package, archetype)? {
                    direction = hp.read_object(hi)?.0.number("MoveDirection");
                }
            }
            let kind = if actor.class == "MN9Zk07Pawn" {
                "zk07"
            } else {
                "zk08"
            };
            out.push((
                kind,
                [location[0], location[1], location[2]],
                direction.map_or(-1, |d| d as i32),
            ));
        }
        out.sort_by(|a, b| a.1[1].total_cmp(&b.1[1]));
        Ok(out)
    }

    // --- batching and writing ----------------------------------------------------------

    pub(super) fn average_light(
        &self,
        lightmap: i32,
        uvs: &[[f64; 2]],
        tint: [f64; 3],
        sun_lit: Option<Vec<f64>>,
    ) -> [f64; 3] {
        let Some(light) = self.lightmap_pixels.get(&lightmap) else {
            return [1.0; 3];
        };
        let (w, h) = (light.w, light.h);
        let mut sum = [0.0f32; 3];
        for u in uvs {
            let y = ((u[1] * h as f64) as i64).clamp(0, h as i64 - 1) as usize;
            let x = ((u[0] * w as f64) as i64).clamp(0, w as i64 - 1) as usize;
            let p = light.data[y * w + x];
            for k in 0..3 {
                sum[k] += p[k];
            }
        }
        let mean = sum.map(|s| s / uvs.len() as f32);
        let mut avg: [f64; 3] = std::array::from_fn(|k| mean[k] as f64 * tint[k]);
        if let Some(lit) = sun_lit {
            let sun = self.sun.as_ref().unwrap();
            let lit_mean = pairwise(&lit) / lit.len() as f64;
            avg = std::array::from_fn(|k| {
                let rgb = (sun.rgb[k] * sun.brightness as f32) as f64;
                (avg[k].max(0.0).powf(2.2) + rgb * lit_mean).powf(1.0 / 2.2)
            });
        }
        avg.map(|c| py_round(c.clamp(0.0, 1.0), 1))
    }

    fn group_record(&self, rec: &Record, groups: &mut Vec<(GroupKey, Group)>) {
        for sec in &rec.sections {
            let mut used: Vec<i64> = sec.tris.iter().flatten().copied().collect();
            used.sort_unstable();
            used.dedup();
            let cell = if rec.mover < 0 {
                let mut sum = [0.0f32; 3];
                for &v in &used {
                    for k in 0..3 {
                        sum[k] += rec.pos[v as usize][k];
                    }
                }
                let cell = self.options.cell as f32;
                let c = sum.map(|s| ((s / used.len() as f32) / cell).floor() as i64);
                Cell::Grid(c[0], c[1], c[2])
            } else {
                Cell::Mover(rec.mover)
            };
            let flags = sec.flags;
            let (lightmap, tint, shadow) = if let Some(t) = sec.tint {
                (-1, t, -1)
            } else if flags & (FLAG_ALPHA | FLAG_ADDITIVE) != 0 {
                let uvs: Vec<[f64; 2]> = used.iter().map(|&v| rec.uv1[v as usize]).collect();
                let lit = rec
                    .sun_lit
                    .as_ref()
                    .map(|l| used.iter().map(|&v| l[v as usize]).collect());
                (
                    -1,
                    self.average_light(rec.lightmap, &uvs, rec.tint, lit),
                    -1,
                )
            } else {
                (
                    rec.lightmap,
                    if rec.lightmap >= 0 {
                        rec.tint
                    } else {
                        [1.0; 3]
                    },
                    rec.shadow,
                )
            };
            let twin = match &rec.twin {
                Some((curve, levels)) if lightmap >= 0 && flags & FLAG_SKY == 0 => levels
                    .iter()
                    .map(|&(b, tex, t)| (*curve, b.to_bits(), tex, tint_key(t)))
                    .collect(),
                _ => Vec::new(),
            };
            let key = GroupKey {
                cell,
                diffuse: sec.diffuse,
                lightmap,
                flags,
                tint: tint_key(tint),
                shadow,
                split: 0,
                twin,
            };
            let mut slot = groups.iter().position(|(k, _)| *k == key);
            if let Some(s) = slot {
                if groups[s].1.count + used.len() > 65535 {
                    let mut n = 1;
                    while groups.iter().any(|(k, _)| {
                        *k == GroupKey {
                            split: n,
                            ..key.clone()
                        }
                    }) {
                        n += 1;
                    }
                    let (_, old) = groups.remove(s);
                    groups.push((
                        GroupKey {
                            split: n,
                            ..key.clone()
                        },
                        old,
                    ));
                    slot = None;
                }
            }
            let s = match slot {
                Some(s) => s,
                None => {
                    groups.push((key.clone(), Group::default()));
                    groups.len() - 1
                }
            };
            let g = &mut groups[s].1;
            let uv0 = if sec.glow_uv {
                rec.uv0_glow.as_ref().unwrap()
            } else {
                &rec.uv0
            };
            // Laboratory batches reuse this bit for story-only scenery.
            let reflection_uv = rec.ray_reflection_uv.as_ref().filter(|_| flags & FLAG_RAY_REFLECTION != 0);
            let mut remap = HashMap::new();
            for (k, &v) in used.iter().enumerate() {
                remap.insert(v, k);
                g.pos.push(rec.pos[v as usize]);
                g.uv0.push(uv0[v as usize]);
                g.uv1.push(reflection_uv.map_or_else(|| rec.uv1[v as usize], |uv| uv[v as usize].map(f64::from)));
                if self.options.runtime {
                    g.sun.push(if shadow != -1 {
                        rec.sun_v[v as usize]
                    } else {
                        [0; 4]
                    });
                }
            }
            for t in &sec.tris {
                for v in t {
                    g.idx.push((remap[v] + g.count) as u16);
                }
            }
            g.count += used.len();
        }
    }

    fn light_triangles(&mut self, batch: u32, pos: &[[f32; 3]], idx: &[u16], mover: bool) {
        if self.lights.is_empty() {
            return;
        }
        let tris: Vec<[[f64; 3]; 3]> = idx
            .chunks_exact(3)
            .map(|t| [t[0], t[1], t[2]].map(|v| pos[v as usize].map(|c| c as f64)))
            .collect();
        let centers: Vec<[f64; 3]> = tris
            .iter()
            .map(|t| std::array::from_fn(|k| (((0.0 + t[0][k]) + t[1][k]) + t[2][k]) / 3.0))
            .collect();
        let radii: Vec<f64> = tris
            .iter()
            .zip(&centers)
            .map(|(t, c)| {
                t.iter()
                    .map(|p| norm64([p[0] - c[0], p[1] - c[1], p[2] - c[2]]))
                    .fold(f64::NEG_INFINITY, f64::max)
            })
            .collect();
        for light in &mut self.lights {
            if light.baked && !mover {
                continue;
            }
            let mut ok = Vec::with_capacity(tris.len());
            for (c, &r) in centers.iter().zip(&radii) {
                let v = [
                    c[0] - light.pos[0],
                    c[1] - light.pos[1],
                    c[2] - light.pos[2],
                ];
                let d = norm64(v);
                let mut hit = d < light.radius + r;
                if hit {
                    let dot = (v[0] * light.dir[0] + v[1] * light.dir[1]) + v[2] * light.dir[2];
                    let ang = (dot / d.max(1e-6)).clamp(-1.0, 1.0).acos();
                    hit = d <= r || ang - (r / d.max(1e-6)).clamp(0.0, 1.0).asin() <= light.outer;
                }
                ok.push(hit);
            }
            if ok.iter().any(|&h| h) {
                let ids: Vec<u16> = idx
                    .chunks_exact(3)
                    .zip(&ok)
                    .filter(|(_, &h)| h)
                    .flat_map(|(t, _)| t.iter().copied())
                    .collect();
                light.draws.push((batch, ids));
            }
        }
    }

    fn lights_section(&self) -> Vec<u8> {
        let keys: Vec<(f64, f64)> = self
            .curves
            .iter()
            .flat_map(|(_, k)| k.iter().copied())
            .collect();
        let mut body_curves = Vec::new();
        let mut first_key = 0u32;
        for (length, ks) in &self.curves {
            f32s(&mut body_curves, &[*length]);
            put(&mut body_curves, &first_key.to_le_bytes());
            put(&mut body_curves, &(ks.len() as u32).to_le_bytes());
            first_key += ks.len() as u32;
        }
        let lights: Vec<&Light> = self
            .lights
            .iter()
            .filter(|l| !(l.baked && l.draws.is_empty()))
            .collect();
        let mut draws: Vec<(u32, u32, u32)> = Vec::new();
        let mut indices: Vec<u16> = Vec::new();
        let mut body_lights = Vec::new();
        for light in &lights {
            let first_draw = draws.len();
            for (batch, ids) in &light.draws {
                draws.push((*batch, indices.len() as u32, ids.len() as u32));
                indices.extend(ids);
            }
            let (cos_outer, cos_inner) = if light.point {
                (-2.0, -1.0)
            } else {
                (light.outer.cos(), light.inner.cos())
            };
            f32s(&mut body_lights, &light.pos);
            f32s(&mut body_lights, &[light.radius]);
            f32s(&mut body_lights, &light.dir);
            f32s(&mut body_lights, &[cos_outer]);
            f32s(&mut body_lights, &light.rgb);
            f32s(
                &mut body_lights,
                &[light.brightness, light.falloff, cos_inner],
            );
            put(&mut body_lights, &light.curve.to_le_bytes());
            f32s(&mut body_lights, &light.bbox.0);
            f32s(&mut body_lights, &light.bbox.1);
            put(&mut body_lights, &(first_draw as u32).to_le_bytes());
            put(
                &mut body_lights,
                &((draws.len() - first_draw) as u32).to_le_bytes(),
            );
        }
        let mut body = Vec::new();
        for v in [
            self.curves.len(),
            keys.len(),
            lights.len(),
            draws.len(),
            indices.len(),
        ] {
            put(&mut body, &(v as u32).to_le_bytes());
        }
        body.extend(body_curves);
        for (t, v) in &keys {
            f32s(&mut body, &[*t, *v]);
        }
        body.extend(body_lights);
        for (a, b, c) in &draws {
            for v in [a, b, c] {
                put(&mut body, &v.to_le_bytes());
            }
        }
        for i in &indices {
            put(&mut body, &i.to_le_bytes());
        }
        body.resize(body.len() + indices.len() * 2 % 4, 0);
        let mut out = b"MN9T".to_vec();
        put(&mut out, &1u32.to_le_bytes());
        put(&mut out, &(body.len() as u32).to_le_bytes());
        out.extend(body);
        out
    }

    fn movers_section(&self) -> Vec<u8> {
        let mut body = Vec::new();
        put(&mut body, &(self.movers.len() as u32).to_le_bytes());
        let mut movers: Vec<&Mover> = self.movers.iter().map(|(_, m)| m).collect();
        movers.sort_by_key(|m| m.index);
        for m in movers {
            put(&mut body, &padded(&m.name, 32));
            f32s(&mut body, &m.location);
            put(&mut body, &(m.batches.len() as u32).to_le_bytes());
            put(&mut body, &(m.segments.len() as u32).to_le_bytes());
            for b in &m.batches {
                put(&mut body, &b.to_le_bytes());
            }
            for s in &m.segments {
                f32s(&mut body, s);
            }
        }
        let mut out = b"MN9M".to_vec();
        put(&mut out, &1u32.to_le_bytes());
        put(&mut out, &(body.len() as u32).to_le_bytes());
        out.extend(body);
        out
    }

    /// The whole level file for a persistent map.
    pub fn export(&mut self, persistent: &str) -> Result<Vec<u8>, String> {
        self.mover_names = match persistent {
            "Map10_Tutorial_Persistent00" => [
                ("InterpActor_24", "Gm11_Undisp_0"),
                ("InterpActor_23", "Gm11_Undisp_1"),
                ("InterpActor_1", "Gm11_Undisp_2"),
                ("InterpActor_26", "L_RoadParts_0"),
                ("InterpActor_29", "R_RoadParts_0"),
                ("InterpActor_27", "L_RoadParts_1"),
                ("InterpActor_30", "R_RoadParts_1"),
                ("InterpActor_25", "L_RoadParts_2"),
                ("InterpActor_28", "R_RoadParts_2"),
                ("InterpActor_ForCinematic_3", "Gm11_0"),
                ("InterpActor_ForCinematic_2", "Gm11_1"),
                ("InterpActor_ForCinematic_0", "Gm11_2"),
                ("InterpActor_0", "Fall_RingWindow_2"),
                ("DynamicBlockingVolume_5", "BlockingVolume_0"),
                ("DynamicBlockingVolume_7", "BlockingVolume_1"),
                ("DynamicBlockingVolume_6", "BlockingVolume_2"),
                ("InterpActor_2", "InterpActor_2"),
                ("InterpActor_4", "InterpActor_4"),
            ]
            .iter()
            .map(|(a, b)| (a.to_string(), b.to_string()))
            .collect(),
            "Map04_MiB_Persistent00" => (2..10)
                .map(|n| (format!("InterpActor_{n}"), format!("MiB_Ice_{n}")))
                .collect(),
            "Map16_RayStage_Persistent00" => vec![
                ("map16_warehouse_before".to_owned(), "Warehouse_Before".to_owned()),
                ("map16_warehouse_after".to_owned(), "Warehouse_After".to_owned()),
            ],
            // K9's room (src/boss_bs11.h): the elevator floor and its light ring ride down together, the 15
            // MN9ScrollMoveMesh shaft walls scroll past it.
            "Map08_CallStage_Persistent00" => ["InterpActor_0", "InterpActor_1"]
                .iter()
                .map(|n| (format!("map08_callstage06b:{n}"), "CallElevator".to_owned()))
                .chain((0..17).map(|n| {
                    (format!("map08_callstage06b:MN9ScrollMoveMesh_{n}"), format!("CallScroll_{n}"))
                }))
                .collect(),
            _ => Vec::new(),
        };
        self.mover_names.extend(self.story_movers.iter().cloned());
        self.ex.highway_materials = persistent == highway::HIGHWAY;
        let levels = self.ex.level_packages(persistent)?;
        if persistent == "Map06_EGP_Persistent00" {
            self.watari_glass_movers(&levels)?;
        }
        if persistent == "Map07_Mine_Persistent00"
            || persistent == "Map14_Factory_Persistent00"
            || persistent.starts_with("CH_")
        {
            for actor in self.ex.actors(&levels, &["MN9Gm01Pawn"])? {
                let name = actor.package.object_name(actor.index).to_owned();
                self.mover_names.push((name.clone(), name));
            }
        }
        // The Colosseum's MN9Gm45Pawn blocks move as movers (src/colosseum.h); they keep their actor names.
        if persistent == "Map15_COLO_Persistent00" {
            for actor in self.ex.actors(&levels, &["MN9Gm45Pawn"])? {
                if actor.level != persistent {
                    continue;
                }
                let full = actor.package.full_path(actor.index);
                let name = full.rsplit('.').next().unwrap_or("").to_owned();
                self.mover_names.push((name.clone(), name));
            }
            // The MN9Gm47Pawn elevator ElevatorBattle lowers (src/colosseum.h).
            for actor in self.ex.actors(&levels, &["MN9Gm47Pawn"])? {
                let full = actor.package.full_path(actor.index);
                let name = full.rsplit('.').next().unwrap_or("").to_owned();
                self.mover_names.push((name.clone(), name));
            }
            // MN9Gm46Pawn virus clusters: their block mesh and collision as movers keyed per sublevel.
            for actor in self.ex.actors(&levels, &["MN9Gm46Pawn"])? {
                let full = actor.package.full_path(actor.index);
                let name = full.rsplit('.').next().unwrap_or("").to_owned();
                let stem = actor.level.to_lowercase();
                let display = format!(
                    "{}:{}",
                    stem.trim_start_matches("map15_"),
                    name.trim_start_matches("MN9")
                );
                self.mover_names.push((format!("{stem}:{name}"), display));
            }
            // Trinity's seven MN9Gm45PawnBoss floor blocks in Map15_COLO12 (src/boss_bs13.h raises them).
            for actor in self.ex.actors(&levels, &["MN9Gm45PawnBoss"])? {
                let full = actor.package.full_path(actor.index);
                let name = full.rsplit('.').next().unwrap_or("").to_owned();
                let stem = actor.level.to_lowercase();
                let display = format!("{}:{}", stem.trim_start_matches("map15_"), name.trim_start_matches("MN9"));
                self.mover_names.push((format!("{stem}:{name}"), display));
            }
        }
        // The Oil Platform's moving footholds (MN9Gm01Pawn, src/oil_platform.h) keep their actor names.
        if persistent == "Map11_OIL_Persistent00" {
            for actor in self
                .ex
                .actors(&levels, &["MN9Gm01Pawn", "MN9Gm15Actor", "MN9Gm16Pawn"])?
            {
                let full = actor.package.full_path(actor.index);
                let name = full.rsplit('.').next().unwrap_or("").to_owned();
                self.mover_names.push((name.clone(), name.clone()));
                if actor.class == "MN9Gm16Pawn" {
                    for suffix in ["Timber", "Base"] {
                        let part = format!("{name}_{suffix}");
                        self.mover_names.push((part.clone(), part));
                    }
                }
            }
            // The tanks SubSeq_Gm16_plural_* swap for their broken twins (src/oil_platform.h oil_collapses).
            for actor in self.ex.actors(&levels, &["InterpActor"])? {
                let full = actor.package.full_path(actor.index);
                let name = full.rsplit('.').next().unwrap_or("").to_owned();
                const TANKS: [u32; 22] = [
                    0, 1, 2, 3, 4, 5, 16, 17, 18, 19, 20, 22, 26, 27, 29, 30, 46, 47, 48, 49, 52,
                    53,
                ];
                let tank = name
                    .strip_prefix("InterpActor_")
                    .and_then(|n| n.parse::<u32>().ok());
                if actor.level == persistent && tank.is_some_and(|n| TANKS.contains(&n)) {
                    self.mover_names.push((name.clone(), name));
                }
            }
        }
        // MN9Gm14Pawn oil puddles: static meshes, bSlipFloor (CollisionCylinder radius 130); challenge 23 has them too.
        if persistent == "Map11_OIL_Persistent00" || persistent.starts_with("CH_") {
            for actor in self.ex.actors(&levels, &["MN9Gm14Pawn"])? {
                let full = actor.package.full_path(actor.index);
                let name = full.rsplit('.').next().unwrap_or("").to_owned();
                let pick = name.bytes().map(|b| b as u32).sum::<u32>() % 3;
                self.pawn_meshes
                    .push((name, format!("Gm14_Model.Mesh.OIL_A_Oil0{pick}")));
            }
        }
        if self.ex.highway_materials {
            self.highway_movers(&levels)?;
        }
        let persistent_pkg = self.ex.res.package(persistent)?;
        self.ray_reflection = None;
        if persistent == super::super::stages::RAY_STAGE.1 && self.export_ray_reflection {
            match RayReflection::from_package(&persistent_pkg) {
                Ok(reflection) => self.ray_reflection = Some(reflection),
                Err(error) => eprintln!("Ray water reflection: {error}; keeping ripple fallback"),
            }
        }
        let (mut spawns, costs) = self.spawns(&persistent_pkg)?;
        self.sun = self.ex.sun(&persistent_pkg)?;
        // Challenge maps take their DominantDirectionalLight from the always-loaded CH_COMMON.
        if persistent.starts_with("CH_") && self.sun.is_none() {
            for name in &levels[1..] {
                let pkg = self.ex.res.package(name)?;
                if let Some(sun) = self.ex.sun(&pkg)? {
                    self.sun = Some(sun);
                    break;
                }
            }
        }
        // Port calibration vs the original (linear): Capitol entrance stairs, Military Base start walls (y 935, graded).
        self.light_scale = match persistent {
            "Map12_WH_Persistent00" => 0.8,
            "Map04_MiB_Persistent00" => 0.5,
            _ => 1.0,
        };
        self.ex.sky_grade = None;
        if let Some((_, lut)) = self.grading_regions(persistent)?.into_iter().find(|(bounds, _)| bounds.is_none()) {
            let mib = persistent == "Map04_MiB_Persistent00";
            self.ex.sky_grade = Some(Box::new(move |c| {
                let g = lut.apply(c);
                // main.c grade_prepare folds MN_OverlayFil00 into the Military Base LUT after it.
                if !mib {
                    return g;
                }
                let (color, opacity) = ([0.266f32, 0.220, 0.191], 0.8f32);
                std::array::from_fn(|k| {
                    let (base, c) = (g[k], color[k]);
                    let over = if base < 0.5 { 2.0 * base * c } else { 1.0 - 2.0 * (1.0 - base) * (1.0 - c) };
                    base + (over - base) * opacity
                })
            }));
        }
        if persistent == "Map12_WH_Persistent00" && self.sun.is_none() {
            for name in &levels {
                let pkg = self.ex.res.package(name)?;
                if let Some(sun) = self.ex.sun(&pkg)? {
                    if let Some(guid) = sun.guid {
                        self.room_suns.push((guid, sun));
                    }
                }
            }
        }
        if self.options.opening_spawn_first {
            let mut order: Vec<usize> = (0..spawns.len()).collect();
            order.sort_by_key(|&i| costs[i]);
            spawns = order.iter().map(|&i| spawns[i]).collect();
        }
        self.plane_x = if spawns.is_empty() {
            0.01
        } else {
            let mut xs: Vec<f64> = spawns.iter().map(|s| s[0]).collect();
            xs.sort_by(|a, b| a.total_cmp(b));
            let n = xs.len();
            let median = if n % 2 == 1 {
                xs[n / 2]
            } else {
                (xs[n / 2 - 1] + xs[n / 2]) / 2.0
            };
            median + 0.01
        };
        self.segments.clear();
        self.wire_floor_segments.clear();
        self.jump_through.clear();
        self.slip_floors.clear();
        self.slip_melt.clear();
        self.ice_melt.clear();
        self.ice_maps = None;
        if persistent == "Map11_OIL_Persistent00" || persistent.starts_with("CH_") {
            for actor in self.ex.actors(&levels, &["MN9Gm14Pawn"])? {
                if let Some(at) = fixed_value(&actor.props, "Location") {
                    self.slip_floors
                        .push(([at[1] - 130.0, at[2] - 2.0, at[1] + 130.0, at[2] + 2.0], false));
                    // Its blocking CollisionCylinder (radius 130, height 1) is what Beck stands on.
                    let (y0, y1, z0, z1) = (at[1] - 130.0, at[1] + 130.0, at[2] - 1.0, at[2] + 1.0);
                    self.segments.extend([[y1, z1, y0, z1], [y0, z1, y0, z0], [y0, z0, y1, z0], [y1, z0, y1, z1]]);
                }
            }
        }
        if persistent == "Map05_WWB_Persistent00" {
            self.slip_melt = self.slip_floor_switches(&levels)?;
            self.ice_melt = Self::ice_material_switches(&persistent_pkg)?;
            if !self.ice_melt.is_empty() {
                let load = |name, srgb, size| {
                    let path = format!("WWB_A_Ice00.Materials.{name}");
                    let index = persistent_pkg
                        .lookup(&path)
                        .ok_or_else(|| format!("missing {path}"))?;
                    self.linear_texels(&persistent_pkg, index, srgb, size)?
                        .ok_or_else(|| format!("unsupported {path} format"))
                };
                self.ice_maps = Some(WwbIceMaps {
                    coat: load("T_WWB_A_Ice00", true, None)?,
                    normal: load("T_WWB_A_Ice00_N", false, None)?,
                    // The 10x mask needs a smaller mip to avoid baking high-frequency aliasing into UV0.
                    specular: load("T_WWB_A_Ice00_S", true, Some(32))?,
                });
            }
        }
        let driven = self.flicker_sequences(&levels)?;
        self.one_sided = persistent.starts_with("Map07_Mine") || persistent.starts_with("Map14_Factory");
        self.dynamic_lit = lights::DYNAMIC_LIT.contains(&persistent);
        if self.dynamic_lit {
            self.dynamic_light_setup(&levels)?;
        } else {
            self.movable_lights(&levels, &driven)?;
        }
        // The Mine opens on the desert: its far mesas sit in the height fog.
        if persistent.starts_with("Map07_Mine") {
            self.height_fog = self.height_fog_setup(&levels, lights::FOG_INSCATTERING_WEIGHT)?;
            self.fog_rays = true;
        }
        // The Oil Platform's haze: the original fogs even the gameplay plane by the plain integral.
        if persistent.starts_with("Map11_OIL") {
            self.height_fog = self.height_fog_setup(&levels, lights::FOG_OPPOSITE_ONLY)?;
            self.fog_rays = true;
            self.fog_clear = Some(0.0);
        }
        if persistent == "Map15_COLO_Persistent00" {
            self.height_fog = self.height_fog_setup(&levels, lights::FOG_OPPOSITE_ONLY)?;
            self.fog_rays = true;
            self.fog_clear = Some(0.0);
        }
        let mut records = Vec::new();
        for name in &levels {
            let pkg = self.ex.res.package(name)?;
            for (offset, e) in pkg.exports.iter().enumerate() {
                let class = pkg.class_of(e);
                if class != "StaticMeshComponent" && class != "MN9StaticMeshComponent" {
                    continue;
                }
                self.spelling = Some(name.clone());
                let chimney = e.outer > 0 && pkg.class_of(pkg.export(e.outer)) == "MN9Gm16Pawn";
                let parts: &[Option<(&str, &str)>] = if chimney {
                    &[None, Some(("Timber", "Gm16_Model02")), Some(("Base", "Gm16_Model03"))]
                } else {
                    &[None]
                };
                for &part in parts {
                    if let Some(mut rec) = self.add_component(&pkg, offset as i32 + 1, part, false)? {
                        if self.lab {
                            self.lab_component(&pkg, offset as i32 + 1, &mut rec)?;
                        }
                        records.push(rec);
                    }
                }
            }
        }
        if self.lab {
            self.add_hub_chair(&mut records)?;
        }
        if persistent == "Map10_Tutorial_Persistent00" {
            self.jump_through.clear();
        }
        Self::resolve_coplanar(&mut records, 0.6, self.plane_x, &self.ex.highway_sky_ids);
        if self.lab {
            if persistent == "AfterEv01_Persistent00" {
                self.add_hub_papers(&mut records)?;
            }
            self.lab_after_coplanar(&mut records)?;
        }
        let colo_floor = self.ex.id(COLO_FLOOR_DIFFUSE);
        for rec in &mut records {
            for (si, diffuse, flags, tint, select, glow_uv) in std::mem::take(&mut rec.emissive) {
                let base = &rec.sections[si].tris;
                let tris = match &select {
                    Some(mask) => base
                        .iter()
                        .zip(mask)
                        .filter(|(_, &m)| m)
                        .map(|(t, _)| *t)
                        .collect(),
                    None => base.clone(),
                };
                rec.sections.push(Section {
                    tris,
                    diffuse,
                    flags,
                    tint: Some(tint),
                    glow_uv,
                });
            }
            if colo_floor.is_some() {
                let mut lit_tops = Vec::new();
                for sec in &mut rec.sections {
                    if Some(sec.diffuse) != colo_floor {
                        continue;
                    }
                    let tint = Some([0.65, 1.9, 2.5]);
                    // Exported triangles are clockwise. Split the tops after copying the
                    // glow geometry so its mask and animation still cover the whole block.
                    let (top, sides): (Vec<_>, Vec<_>) =
                        std::mem::take(&mut sec.tris).into_iter().partition(|t| {
                            let [a, b, c] = t.map(|i| rec.pos[i as usize].map(f64::from));
                            let n = cross(
                                std::array::from_fn(|i| b[i] - a[i]),
                                std::array::from_fn(|i| c[i] - a[i]),
                            );
                            -n[2] > 4.0 * n[0].hypot(n[1])
                        });
                    if top.is_empty() {
                        sec.tris = sides;
                    } else if sides.is_empty() {
                        sec.tris = top;
                        sec.tint = tint;
                    } else {
                        sec.tris = sides;
                        lit_tops.push(Section {
                            tris: top,
                            diffuse: sec.diffuse,
                            flags: sec.flags,
                            tint,
                            glow_uv: sec.glow_uv,
                        });
                    }
                }
                rec.sections.extend(lit_tops);
            }
        }
        if persistent == "Map08_CallStage_Persistent00" {
            self.light_shaft(&mut records)?;
        }
        records.extend(self.story_emitter_records(&levels)?);
        if self.options.grade {
            self.grade_records(&mut records, persistent)?;
        }
        self.options.runtime = self.options.runtime && self.sun.is_some() && self.options.bake;
        if self.options.runtime {
            self.runtime_sun(&mut records);
        }
        // The City's lights all go into the lightmaps: steady lamps once, each flicker curve as lightmap twins the
        // runtime swaps (MN9Y); only mover batches keep the runtime light passes.
        if persistent == "Map10_Tutorial_Persistent00" && self.options.bake {
            for light in &mut self.lights {
                light.baked = true;
            }
        }
        let bake = (self.sun.is_some() || !self.room_suns.is_empty())
            && self.options.bake
            && !self.options.runtime;
        self.bake_sun(&mut records, bake)?;
        if self.dynamic_lit {
            self.bake_dynamic_lights(&mut records);
        }
        if self.ex.highway_materials {
            self.bake_highway_roof_specular(&mut records);
            self.bake_highway_haze(&mut records)?;
            self.add_highway_glow(&mut records);
        }
        // The laboratory projects its own clipped wall decals (lab_level.rs); the City's burnt decals have no
        // receiver in front of the stage, so as flat quads they float in the air (the original shows nothing there).
        if !self.lab && persistent != "Map10_Tutorial_Persistent00" {
            records.extend(self.decal_records(&levels)?);
        }
        records.extend(self.spinning_records(&levels)?);
        records.extend(self.turbine_records(&levels)?);
        let mut groups: Vec<(GroupKey, Group)> = Vec::new();
        for rec in &records {
            self.group_record(rec, &mut groups);
        }
        let ladders = self.ladders(&levels)?;
        self.blocking_volumes(&levels)?;
        self.mover_volumes(&levels)?;
        let volumes = self.volumes(&levels)?;
        let enemies = self.enemies(&levels)?;
        let emitters = self.emitters(&levels)?;
        let bytes = self.write(groups, spawns, ladders, volumes, enemies, emitters)?;
        if !self.highway_motion.is_empty() {
            self.files = self.highway_files()?;
        }
        Ok(bytes)
    }

    #[allow(clippy::too_many_arguments)]
    fn write(
        &mut self,
        mut groups: Vec<(GroupKey, Group)>,
        spawns: Vec<[f64; 3]>,
        ladders: Vec<[f64; 4]>,
        volumes: Vec<(u32, f64, f64, f64, f64)>,
        enemies: Vec<(&'static str, [f64; 3], i32)>,
        emitters: Vec<(String, [f64; 3], f64, [f64; 3])>,
    ) -> Result<Vec<u8>, String> {
        let mut order: Vec<usize> = (0..groups.len()).collect();
        order.sort_by(|&a, &b| {
            let (ka, kb) = (&groups[a].0, &groups[b].0);
            ka.flags
                .cmp(&kb.flags)
                .then(ka.diffuse.cmp(&kb.diffuse))
                .then(ka.lightmap.cmp(&kb.lightmap))
        });
        order.retain(|&i| groups[i].1.count > 0);
        let glows = self.match_glows(&order, &mut groups);
        let mut batches = Vec::new();
        let mut batch_areas: Vec<i32> = Vec::new();
        let mut verts: Vec<u8> = Vec::new();
        let mut inds: Vec<u8> = Vec::new();
        let mut batch_shadows = Vec::new();
        let mut sun_vertices = Vec::new();
        let (mut vbase, mut ibase) = (0usize, 0usize);
        let mut lo_all = [f32::INFINITY; 3];
        let mut hi_all = [f32::NEG_INFINITY; 3];
        for i in order {
            let (key, g) = &groups[i];
            if self.options.runtime {
                sun_vertices.extend(g.sun.iter().copied());
                batch_shadows.push(key.shadow);
            }
            if key.lightmap >= 0 && key.flags & (FLAG_ALPHA | FLAG_ADDITIVE | FLAG_SKY) == 0 {
                self.light_triangles(
                    batches.len() as u32,
                    &g.pos,
                    &g.idx,
                    matches!(key.cell, Cell::Mover(_)),
                );
            }
            for &(curve, bits, tex, tint) in &key.twin {
                let tint = tint.map(f64::from_bits);
                self.twins.push((batches.len() as u32, curve, f64::from_bits(bits), tex, tint));
            }
            let mut lo = [f32::INFINITY; 3];
            let mut hi = [f32::NEG_INFINITY; 3];
            for p in &g.pos {
                for k in 0..3 {
                    lo[k] = lo[k].min(p[k]);
                    hi[k] = hi[k].max(p[k]);
                }
            }
            for k in 0..3 {
                lo_all[k] = lo_all[k].min(lo[k]);
                hi_all[k] = hi_all[k].max(hi[k]);
            }
            let center: [f32; 3] = std::array::from_fn(|k| (lo[k] + hi[k]) / 2.0);
            let d: [f32; 3] = std::array::from_fn(|k| hi[k] - lo[k]);
            let radius = ((d[0] * d[0] + d[2] * d[2]) + d[1] * d[1]).sqrt() / 2.0;
            if let Cell::Mover(m) = key.cell {
                let batch = batches.len() as u32;
                self.movers
                    .iter_mut()
                    .find(|(_, mv)| mv.index == m)
                    .unwrap()
                    .1
                    .batches
                    .push(batch);
            }
            let mut b = Vec::new();
            put(&mut b, &key.diffuse.to_le_bytes());
            put(&mut b, &key.lightmap.to_le_bytes());
            for v in [vbase, g.count, ibase, g.idx.len()] {
                put(&mut b, &(v as u32).to_le_bytes());
            }
            put(&mut b, &key.flags.to_le_bytes());
            for v in center {
                put(&mut b, &v.to_le_bytes());
            }
            put(&mut b, &radius.to_le_bytes());
            for t in key.tint {
                put(&mut b, &(f64::from_bits(t) as f32).to_le_bytes());
            }
            batches.push(b);
            batch_areas.push(
                self.lit_atlas_area
                    .get(&key.lightmap)
                    .copied()
                    .unwrap_or(-1),
            );
            for ((p, u0), u1) in g.pos.iter().zip(&g.uv0).zip(&g.uv1) {
                for v in p.iter().chain(u0) {
                    put(&mut verts, &v.to_le_bytes());
                }
                f32s(&mut verts, u1);
            }
            for i in &g.idx {
                put(&mut inds, &i.to_le_bytes());
            }
            vbase += g.count;
            ibase += g.idx.len();
        }
        let mut spawns: Vec<[f64; 3]> = spawns.into_iter().take(32).collect();
        if spawns.is_empty() {
            spawns.push(std::array::from_fn(|k| {
                ((lo_all[k] + hi_all[k]) / 2.0) as f64
            }));
        }
        let mut out = b"MN9L".to_vec();
        for v in [
            5,
            self.ex.textures.len(),
            batches.len(),
            vbase,
            ibase,
            spawns.len(),
        ] {
            put(&mut out, &(v as u32).to_le_bytes());
        }
        for v in lo_all.iter().chain(&hi_all) {
            put(&mut out, &v.to_le_bytes());
        }
        for s in &spawns {
            f32s(&mut out, s);
        }
        for t in &self.ex.textures {
            put(&mut out, &t.format.to_le_bytes());
            put(&mut out, &(t.width as u16).to_le_bytes());
            put(&mut out, &(t.height as u16).to_le_bytes());
            put(&mut out, &(t.mips as u16).to_le_bytes());
            let flags = t.flags & (super::TEXTURE_FRAMES | super::TEXTURE_CAPTURE |
                                   super::TEXTURE_RAY_MONITOR_MASK | super::TEXTURE_COLO_ARENA_GLOW);
            put(&mut out, &(flags as u16).to_le_bytes());
            put(&mut out, &(t.data.len() as u32).to_le_bytes());
            put(&mut out, &t.data);
            out.resize(out.len() + (4 - t.data.len() % 4) % 4, 0);
        }
        for b in &batches {
            put(&mut out, b);
        }
        put(&mut out, &verts);
        put(&mut out, &inds);
        out.resize(out.len() + ibase * 2 % 4, 0);
        f32s(&mut out, &[self.plane_x]);
        put(&mut out, &(self.segments.len() as u32).to_le_bytes());
        for s in &self.segments {
            f32s(&mut out, s);
        }
        put(&mut out, &(ladders.len() as u32).to_le_bytes());
        for l in &ladders {
            f32s(&mut out, l);
        }
        put(&mut out, &(volumes.len() as u32).to_le_bytes());
        for (kind, y0, z0, y1, z1) in &volumes {
            put(&mut out, &kind.to_le_bytes());
            f32s(&mut out, &[*y0, *z0, *y1, *z1]);
        }
        put(&mut out, &(enemies.len() as u32).to_le_bytes());
        for (kind, loc, direction) in &enemies {
            put(&mut out, &padded(kind, 8));
            f32s(&mut out, loc);
            put(&mut out, &direction.to_le_bytes());
        }
        if self.options.runtime {
            put(&mut out, &self.sun_section(&batch_shadows, &sun_vertices));
        }
        if !emitters.is_empty() {
            let mut body = Vec::new();
            put(&mut body, &(emitters.len() as u32).to_le_bytes());
            for (name, loc, scale, _) in &emitters {
                put(&mut body, &padded(&name[..name.len().min(31)], 32));
                f32s(&mut body, loc);
                f32s(&mut body, &[*scale]);
            }
            for (_, _, _, rotation) in &emitters {
                f32s(&mut body, rotation);
            }
            put(&mut out, b"MN9F");
            put(&mut out, &2u32.to_le_bytes());
            put(&mut out, &(body.len() as u32).to_le_bytes());
            put(&mut out, &body);
        }
        if !self.lights.is_empty() || !self.curves.is_empty() {
            put(&mut out, &self.lights_section());
        }
        if !self.twins.is_empty() {
            let mut body = Vec::new();
            put(&mut body, &(self.twins.len() as u32).to_le_bytes());
            for &(batch, curve, level, lightmap, tint) in &self.twins {
                put(&mut body, &batch.to_le_bytes());
                put(&mut body, &curve.to_le_bytes());
                f32s(&mut body, &[level]);
                put(&mut body, &lightmap.to_le_bytes());
                f32s(&mut body, &tint);
            }
            put(&mut out, b"MN9Y");
            put(&mut out, &1u32.to_le_bytes());
            put(&mut out, &(body.len() as u32).to_le_bytes());
            put(&mut out, &body);
        }
        if !self.movers.is_empty() {
            put(&mut out, &self.movers_section());
        }
        if self.dynamic_lit {
            put(&mut out, &self.light_switch_section(&batch_areas));
        }
        if let Some(fog) = self.height_fog {
            put(&mut out, &lights::height_fog_section(fog, self.fog_rays, self.fog_clear));
        }
        if self.one_sided {
            put(&mut out, b"MN9O");
            put(&mut out, &1u32.to_le_bytes());
        }
        // The tutorial's boards come from its own platform pass (tutorial.rs).
        if !self.jump_through.is_empty() {
            put(&mut out, b"MN9P");
            put(&mut out, &1u32.to_le_bytes());
            put(&mut out, &(self.jump_through.len() as u32).to_le_bytes());
            for b in &self.jump_through {
                f32s(&mut out, b);
            }
        }
        if !self.wire_floor_segments.is_empty() {
            put(&mut out, b"MN9G");
            put(&mut out, &1u32.to_le_bytes());
            put(&mut out, &(self.wire_floor_segments.len() as u32).to_le_bytes());
            for i in &self.wire_floor_segments {
                put(&mut out, &i.to_le_bytes());
            }
        }
        if let Some(bounds) = self.colo_battle_barrier {
            put(&mut out, b"MN9B");
            put(&mut out, &1u32.to_le_bytes());
            f32s(&mut out, &bounds);
        }
        if let Some(section) = glows {
            put(&mut out, &section);
        }
        // Fixed-size footer, located from EOF rather than in the optional section stream.
        if let Some(RayReflection {
            z,
            width,
            height,
            textures: Some([normal, mask]),
        }) = &self.ray_reflection
        {
            put(&mut out, b"MN9R");
            put(&mut out, &1u32.to_le_bytes());
            put(&mut out, &z.to_le_bytes());
            for value in [*width, *height, *normal, *mask, 0] {
                put(&mut out, &value.to_le_bytes());
            }
        }
        Ok(out)
    }
}
