//! The material and texture side of tools/export_level.py's `Exporter`, shared by the mesh exporters
//! (characters, enemies, bosses, gimmicks, levels). Texture ids, cache keys and arithmetic follow the
//! Python exporter so the outputs stay byte-identical.

use std::collections::HashMap;
use std::rc::Rc;

use crate::image::{Filter, Image};
use crate::ue3::assets::Texture;
use crate::ue3::dxt::decode_dxt;
use crate::ue3::package::{props_array, props_struct, Package, Props, Reader, Value};
use crate::ue3::resolver::Resolver;

#[path = "highway_materials.rs"]
pub mod highway;

pub const FMT_DXT1: u32 = 1;
pub const FMT_DXT5: u32 = 3;
pub const FMT_RGBA8: u32 = 8;

pub const FLAG_ALPHA: u32 = 1;
pub const FLAG_ADDITIVE: u32 = 2;
pub const FLAG_TWO_SIDED: u32 = 4;
pub const FLAG_MASKED: u32 = 8;
pub const FLAG_BELT: u32 = 1 << 24;
pub const FLAG_BELT_QUARTER: u32 = 1 << 12;
pub const FLAG_BELT_DRIVEN: u32 = 1 << 13;
/// With FLAG_BELT: scroll v instead of u (src/level.h BATCH_BELT_V).
pub const FLAG_BELT_V: u32 = 1 << 30;
/// Drawn before the characters (src/level.h BATCH_UNDER_ACTORS).
pub const FLAG_UNDER_ACTORS: u32 = 1 << 31;
pub const FLAG_SKY: u32 = 32;
/// M_MN_Sky01: diffuse is a colour table over (cloud mask, v), diffuse + 1 the L8 cloud masks.
pub const FLAG_SKY_LUT: u32 = 1 << 11;
/// MN_Fogsheet: diffuse = colour with falloff * opacity alpha, diffuse + 1 the L8 noise; the batch tint carries
/// (fogcontrast, fogspeed, TextureScaleV) for the runtime's panning noise.
pub const FLAG_FOG: u32 = 1 << 27;
const FLAG_FOUNTAIN: u32 = 1 << 23;
/// Exporter::paint_mask modes.
const PAINT_REPLACE: u8 = 0;
const PAINT_MULTIPLY: u8 = 1;
const PAINT_INVERSE: u8 = 2;
const FMT_L8: u32 = 10;
const SKY01_LUT_SIZE: usize = 64;
const SKY01_CLOUD_SIZE: u32 = 2048;
/// Sky colours through the Military Base windows at luminance percentiles (PORT CHOICE, see export_level.py).
const SKY01_REFERENCE_RAMP: [(f64, [f64; 3]); 9] = [
    (0.01, [129.0, 128.0, 96.0]),
    (0.05, [132.0, 130.0, 98.0]),
    (0.15, [136.0, 134.0, 100.0]),
    (0.30, [149.0, 141.0, 104.0]),
    (0.50, [179.0, 163.0, 114.0]),
    (0.70, [204.0, 183.0, 123.0]),
    (0.85, [223.0, 206.0, 134.0]),
    (0.95, [237.0, 228.0, 143.0]),
    (0.99, [242.0, 235.0, 148.0]),
];

pub type Ref = (Rc<Package>, i32);

/// The input colour whose graded output is nearest `target` (grid search, then a shrinking neighbourhood search).
fn invert_grade(grade: &dyn Fn([f32; 3]) -> [f32; 3], target: [f32; 3]) -> [f32; 3] {
    let error = |c: [f32; 3]| {
        let g = grade(c);
        (0..3).map(|k| (g[k] - target[k]) * (g[k] - target[k])).sum::<f32>()
    };
    const GRID: usize = 24;
    let mut best = ([0.0f32; 3], f32::MAX);
    for i in 0..GRID * GRID * GRID {
        let c = [i % GRID, i / GRID % GRID, i / (GRID * GRID)].map(|v| v as f32 / (GRID - 1) as f32);
        let e = error(c);
        if e < best.1 {
            best = (c, e);
        }
    }
    let mut step = 1.0 / (GRID - 1) as f32;
    for _ in 0..8 {
        for _ in 0..4 {
            let start = best.1;
            for i in 0..27 {
                let c: [f32; 3] = std::array::from_fn(|k| {
                    (best.0[k] + step * ([i % 3, i / 3 % 3, i / 9][k] as f32 - 1.0)).clamp(0.0, 1.0)
                });
                let e = error(c);
                if e < best.1 {
                    best = (c, e);
                }
            }
            if best.1 >= start {
                break;
            }
        }
        step *= 0.5;
    }
    best.0
}

/// Python dict semantics: insertion order, assignment keeps the first position.
#[derive(Clone)]
pub struct Dict<V>(pub Vec<(String, V)>);

impl<V> Default for Dict<V> {
    fn default() -> Self {
        Self(Vec::new())
    }
}

impl<V> Dict<V> {
    pub fn get(&self, key: &str) -> Option<&V> {
        self.0.iter().find(|(k, _)| k == key).map(|(_, v)| v)
    }

    pub fn contains(&self, key: &str) -> bool {
        self.get(key).is_some()
    }

    pub fn set(&mut self, key: &str, value: V) {
        match self.0.iter_mut().find(|(k, _)| k == key) {
            Some(slot) => slot.1 = value,
            None => self.0.push((key.to_owned(), value)),
        }
    }

    pub fn setdefault(&mut self, key: &str, value: V) {
        if !self.contains(key) {
            self.0.push((key.to_owned(), value));
        }
    }
}

pub struct TextureRecord {
    pub format: u32,
    pub width: u32,
    pub height: u32,
    pub data: Vec<u8>,
    pub mips: u32,
    /// TEXTURE_* bits (MN9C texture records; levels write 0).
    pub flags: u32,
}

/// Point sampling (the source Texture2D's Filter=TF_Nearest).
pub const TEXTURE_NEAREST: u32 = 1;
/// The first of consecutive level textures a runtime state machine switches between (levels write only this bit).
pub const TEXTURE_FRAMES: u32 = 2;
/// Material tag on the baked fallback followed by Ray monitor 02/03/04's local texture inputs.
pub const TEXTURE_RAY_MONITOR_MASK: u32 = 3 << 4;
/// The screen of a live scene capture: the runtime draws a SceneCapture2DActor's view over it (levels write this bit).
pub const TEXTURE_CAPTURE: u32 = 4;

pub struct ChainLink {
    pub package: Rc<Package>,
    pub index: i32,
    pub props: Props,
}

pub struct MaterialChain {
    pub chain: Vec<ChainLink>,
    pub textures: Dict<Ref>,
    pub vectors: Dict<Vec<f64>>,
}

impl MaterialChain {
    pub fn base(&self) -> &ChainLink {
        self.chain.last().unwrap()
    }

    pub fn base_name(&self) -> &str {
        let base = self.base();
        base.package.object_name(base.index)
    }
}

/// (center, half extent) of a volume brush.
pub type BrushBox = ([f64; 3], [f64; 3]);

pub struct Actor {
    pub package: Rc<Package>,
    /// Package name as listed by the level (Python keyed packages by this spelling).
    pub level: String,
    pub index: i32,
    pub class: String,
    pub props: Props,
}

pub struct Sun {
    pub rgb: [f32; 3],
    pub brightness: f64,
    pub to_light: [f64; 3],
    /// LightComponent.LightGuid: the ShadowMap2D textures cast by this light carry it.
    pub guid: Option<[u8; 16]>,
}

#[derive(Clone)]
enum Eval {
    Tex(Rc<Package>, i32),
    Color([f64; 3]),
    /// zenith, horizon, cloud mask texture
    Gradient([f64; 3], [f64; 3], Option<Ref>),
}

pub fn name_value(props: &Props, key: &str) -> Option<String> {
    match props.get(key)? {
        Value::Name(name) => Some(name.clone()),
        Value::Str(name) => Some(name.clone()),
        Value::Enum(name) => Some(name.clone()),
        _ => None,
    }
}

pub fn object_value(props: &Props, key: &str) -> i32 {
    match props.get(key) {
        Some(Value::Object(index)) => *index,
        _ => 0,
    }
}

pub fn fixed_value(props: &Props, key: &str) -> Option<Vec<f64>> {
    match props.get(key)? {
        Value::Fixed(_, values) => Some(values.clone()),
        _ => None,
    }
}

/// Local (center, half extent) of a volume's convex collision hulls (BrushComponent.BrushAggGeom).
fn hull_box(pkg: &Package, props: &Props) -> Result<Option<[f64; 6]>, String> {
    let component = object_value(props, "BrushComponent");
    if component <= 0 {
        return Ok(None);
    }
    let (component, _) = pkg.read_object(component)?;
    let Some(geometry) = component.raw("BrushAggGeom") else {
        return Ok(None);
    };
    let geometry = props_struct(&pkg.names, geometry)?;
    let (mut min, mut max) = ([f64::INFINITY; 3], [f64::NEG_INFINITY; 3]);
    for hull in array(pkg, &geometry, "ConvexElems") {
        let Some(vertices) = hull.raw("VertexData") else {
            continue;
        };
        for vertex in vertices.get(4..).unwrap_or_default().chunks_exact(12) {
            for k in 0..3 {
                let v = f32::from_le_bytes(vertex[4 * k..4 * k + 4].try_into().unwrap()) as f64;
                min[k] = min[k].min(v);
                max[k] = max[k].max(v);
            }
        }
    }
    if min[0] > max[0] {
        return Ok(None);
    }
    Ok(Some(std::array::from_fn(|k| {
        if k < 3 {
            (min[k] + max[k]) / 2.0
        } else {
            (max[k - 3] - min[k - 3]) / 2.0
        }
    })))
}

pub fn array(package: &Package, props: &Props, key: &str) -> Vec<Props> {
    props
        .raw(key)
        .and_then(|raw| props_array(&package.names, raw).ok())
        .unwrap_or_default()
}

pub fn int_at(data: &[u8], offset: usize) -> i32 {
    i32::from_le_bytes(data[offset..offset + 4].try_into().unwrap())
}

/// Ints of a serialized TArray<int> property.
pub fn int_array(raw: &[u8]) -> Vec<i32> {
    if raw.len() < 4 {
        return Vec::new();
    }
    let count = int_at(raw, 0).max(0) as usize;
    (0..count).map(|k| int_at(raw, 4 + 4 * k)).collect()
}

pub fn class_name(package: &Package, index: i32) -> &str {
    if index > 0 {
        package.class_of(package.export(index))
    } else if index < 0 {
        &package.imports[(-index - 1) as usize].class
    } else {
        ""
    }
}

/// RGBA8 bytes of a texture's first mip through the exporter's DXT decoder.
pub fn first_mip_rgba(
    texture: &Texture,
    package: &Package,
) -> Result<(usize, usize, Vec<u8>), String> {
    let (width, height, bulk) = texture
        .mips
        .first()
        .ok_or_else(|| format!("{}: no mips", texture.name))?;
    let data = bulk
        .data(&package.data, texture.cache.as_deref())?
        .ok_or_else(|| format!("{}: no data", texture.name))?;
    let (w, h) = (*width as usize, *height as usize);
    Ok((w, h, decode_dxt(&data, w, h, &texture.format)))
}

/// One channel of an RGBA buffer as an L image.
pub fn channel(width: usize, height: usize, rgba: &[u8], index: usize) -> Image {
    Image {
        width,
        height,
        channels: 1,
        data: rgba.chunks_exact(4).map(|p| p[index]).collect(),
    }
}

/// UE3 FRotationMatrix (row vectors); rotation in 65536ths of a turn.
pub fn rotation_matrix(rotation: &[f64]) -> [[f64; 3]; 3] {
    let unit = 2.0 * std::f64::consts::PI / 65536.0;
    let (p, y, r) = (rotation[0] * unit, rotation[1] * unit, rotation[2] * unit);
    let (sp, cp, sy, cy, sr, cr) = (p.sin(), p.cos(), y.sin(), y.cos(), r.sin(), r.cos());
    [
        [cp * cy, cp * sy, sp],
        [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp],
        [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp],
    ]
}

/// (width, height, RGBA float texels).
pub type Texels = (usize, usize, Vec<[f32; 4]>);

/// sample_wrap with float64 UVs.
fn sample_wrap64(tex: &Texels, u: f64, v: f64) -> [f64; 4] {
    sample_at(tex, u * tex.0 as f64 - 0.5, v * tex.1 as f64 - 0.5)
}

/// np.interp as compiled for arm64 (the slope step is a fused multiply-add).
fn np_interp(x: f64, xp: &[f64], fp: &[f64]) -> f64 {
    if x < xp[0] {
        return fp[0];
    }
    if x >= xp[xp.len() - 1] {
        return fp[fp.len() - 1];
    }
    let j = xp.partition_point(|&v| v <= x) - 1;
    let slope = (fp[j + 1] - fp[j]) / (xp[j + 1] - xp[j]);
    slope.mul_add(x - xp[j], fp[j])
}

/// Bilinear, repeating sample of float texels (export_level.sample_wrap with float32 UVs).
pub fn sample_wrap(tex: &Texels, u: f32, v: f32) -> [f64; 4] {
    let x = u * tex.0 as f32 - 0.5;
    let y = v * tex.1 as f32 - 0.5;
    sample_at(tex, x as f64, y as f64)
}

fn sample_at(tex: &Texels, x: f64, y: f64) -> [f64; 4] {
    let (w, h, data) = (tex.0, tex.1, &tex.2);
    let (x0, y0) = (x.floor() as i64, y.floor() as i64);
    let (fx, fy) = (x - x0 as f64, y - y0 as f64);
    let (xa, ya) = (
        x0.rem_euclid(w as i64) as usize,
        y0.rem_euclid(h as i64) as usize,
    );
    let (xb, yb) = (
        (x0 + 1).rem_euclid(w as i64) as usize,
        (y0 + 1).rem_euclid(h as i64) as usize,
    );
    let at = |yy: usize, xx: usize, k: usize| data[yy * w + xx][k] as f64;
    std::array::from_fn(|k| {
        let top = at(ya, xa, k) * (1.0 - fx) + at(ya, xb, k) * fx;
        let bottom = at(yb, xa, k) * (1.0 - fx) + at(yb, xb, k) * fx;
        top * (1.0 - fy) + bottom * fy
    })
}

/// export_level.transform: diag(scale) @ rotation (numpy's 3x3 product: sequential fma from 0) plus translation.
pub fn transform(location: &[f64], rotation: &[f64], scale: &[f64]) -> [[f64; 4]; 4] {
    let r = rotation_matrix(rotation);
    let mut m = [[0.0; 4]; 4];
    for i in 0..3 {
        for j in 0..3 {
            let mut s = 0.0;
            for (k, row) in r.iter().enumerate() {
                let d = if i == k { scale[i] } else { 0.0 };
                s = d.mul_add(row[j], s);
            }
            m[i][j] = s;
        }
    }
    m[3] = [location[0], location[1], location[2], 1.0];
    m
}

const COLOR_INPUTS: [&str; 3] = ["DiffuseColor", "EmissiveColor", "CustomLighting"];
const SKIP_INPUTS: [&str; 7] = [
    "Coordinates",
    "UVs",
    "Time",
    "Period",
    "Normal",
    "Exponent",
    "Alpha",
];

pub struct Exporter {
    pub res: Resolver,
    pub diffuse_max: u32,
    pub quality: super::Quality,
    pub textures: Vec<TextureRecord>,
    pub texture_ids: HashMap<String, i32>,
    /// Sky gradient textures (their UVs get remapped onto the texel centres).
    pub gradient_ids: Vec<i32>,
    /// Light beam textures (their UVs come from the view direction, level beam_uv).
    pub beam_ids: Vec<i32>,
    /// Beams whose emissive LightColor * A saturates: the lightmap term no longer shows (drawn unlit).
    pub beam_unlit_ids: Vec<i32>,
    /// M_MN_Sky01 colour tables (custom-lit sky; level clamps their v).
    pub sky01_ids: Vec<i32>,
    /// FLAG_FOG base textures -> (fogcontrast, fogspeed, TextureScaleV).
    pub fog_params: HashMap<i32, [f64; 3]>,
    pub highway_materials: bool,
    /// storm / tunnel / sunset: picks the vehicle profile and is part of the material cache key.
    pub highway_region: String,
    pub highway_sky_ids: Vec<i32>,
    pub highway_sunset_sky: i32,
    pub highway_specular_bakes: HashMap<i32, highway::SpecularLevels>,
    /// The runtime's display grading of the level (LUT, overlay), if any: SKY01_REFERENCE_RAMP is its output.
    pub sky_grade: Option<Box<dyn Fn([f32; 3]) -> [f32; 3]>>,
    material_cache: HashMap<(String, i32), (i32, u32)>,
}

impl Exporter {
    /// A fresh exporter, like each Python script's `Exporter(...)`: its own package load order.
    pub fn new(resolver: &Resolver, diffuse_max: u32, quality: super::Quality) -> Self {
        Self {
            res: resolver.fresh(),
            diffuse_max: quality.texture_limit(diffuse_max),
            quality,
            textures: Vec::new(),
            texture_ids: HashMap::new(),
            gradient_ids: Vec::new(),
            beam_ids: Vec::new(),
            beam_unlit_ids: Vec::new(),
            sky01_ids: Vec::new(),
            fog_params: HashMap::new(),
            highway_materials: false,
            highway_region: "storm".into(),
            highway_sky_ids: Vec::new(),
            highway_sunset_sky: -1,
            highway_specular_bakes: HashMap::new(),
            sky_grade: None,
            material_cache: HashMap::new(),
        }
    }

    pub fn texture_limit(&self, standard: u32) -> u32 {
        self.quality.texture_limit(standard)
    }

    pub fn encode_dxt1<T: crate::ue3::dxt::Float>(&self, rgb: &[T], width: usize, height: usize) -> Vec<u8> {
        if self.quality == super::Quality::High {
            crate::ue3::dxt::encode_dxt1_padded(rgb, width, height)
        } else {
            crate::ue3::dxt::encode_dxt1(rgb, width, height)
        }
    }

    pub fn encode_dxt5<T: crate::ue3::dxt::Float>(&self, rgba: &[T], width: usize, height: usize) -> Vec<u8> {
        if self.quality == super::Quality::High {
            crate::ue3::dxt::encode_dxt5_padded(rgba, width, height)
        } else {
            crate::ue3::dxt::encode_dxt5(rgba, width, height)
        }
    }

    /// The persistent map and its existing streamed levels (LevelStreaming PackageName), first-seen order.
    pub fn level_packages(&self, persistent: &str) -> Result<Vec<String>, String> {
        let p = self.res.package(persistent)?;
        let mut names = vec![persistent.to_owned()];
        for (offset, e) in p.exports.iter().enumerate() {
            if !p.class_of(e).starts_with("LevelStreaming") {
                continue;
            }
            let (props, _) = p.read_object(offset as i32 + 1)?;
            if let Some(name) = name_value(&props, "PackageName") {
                if name != "None" && !names.contains(&name) && self.res.has_package(&name) {
                    names.push(name);
                }
            }
        }
        Ok(names)
    }

    /// (package, export index, class, properties) of every export of the given classes in the levels.
    pub fn actors(&self, levels: &[String], classes: &[&str]) -> Result<Vec<Actor>, String> {
        let mut out = Vec::new();
        for name in levels {
            let pkg = self.res.package(name)?;
            for (offset, e) in pkg.exports.iter().enumerate() {
                let class = pkg.class_of(e);
                if classes.contains(&class) {
                    let class = class.to_owned();
                    let props = pkg.read_object(offset as i32 + 1)?.0;
                    out.push(Actor {
                        package: pkg.clone(),
                        level: name.clone(),
                        index: offset as i32 + 1,
                        class,
                        props,
                    });
                }
            }
        }
        Ok(out)
    }

    /// (center, half extent) of a volume's brush; the brush Model starts with its bounds after the properties.
    pub fn brush_box(&self, pkg: &Package, props: &Props) -> Result<Option<BrushBox>, String> {
        let brush = object_value(props, "Brush");
        let local = if brush > 0 {
            let (_, r) = pkg.read_object(brush)?;
            let f = |k: usize| {
                f32::from_le_bytes(pkg.data[r + 4 * k..r + 4 * k + 4].try_into().unwrap()) as f64
            };
            std::array::from_fn(f)
        } else {
            // The Windows cook strips the Model of collision-only volumes; the component's convex
            // collision hulls keep the same local box.
            match hull_box(pkg, props)? {
                Some(local) => local,
                None => return Ok(None),
            }
        };
        let f = |k: usize| local[k];
        let draw_scale = props.number("DrawScale").unwrap_or(1.0);
        let scale3d = fixed_value(props, "DrawScale3D").unwrap_or(vec![1.0; 3]);
        let location = fixed_value(props, "Location").unwrap_or(vec![0.0; 3]);
        let scale: [f64; 3] = std::array::from_fn(|k| scale3d[k] * draw_scale);
        Ok(Some((
            std::array::from_fn(|k| location[k] + f(k) * scale[k]),
            std::array::from_fn(|k| f(3 + k) * scale[k].abs()),
        )))
    }

    /// Largest exported mip (at most `size`, default diffuse_max) as floats; sRGB colour decoded if asked.
    pub fn linear_texels(
        &self,
        pkg: &Package,
        index: i32,
        decode: bool,
        size: Option<u32>,
    ) -> Result<Option<Texels>, String> {
        let t = self.texture(pkg, index)?;
        let Some(mip) = t.mip(pkg, size.unwrap_or(self.diffuse_max))? else {
            return Err(format!("{}: no mip", t.name));
        };
        let (w, h) = (mip.width as usize, mip.height as usize);
        let px: Vec<u8> = match t.format.as_str() {
            "PF_DXT1" | "PF_DXT5" => decode_dxt(&mip.data, w, h, &t.format),
            "PF_A8R8G8B8" => mip.data[..w * h * 4]
                .chunks_exact(4)
                .flat_map(|p| [p[2], p[1], p[0], p[3]])
                .collect(),
            "PF_G8" => mip.data[..w * h].iter().flat_map(|&v| [v; 4]).collect(),
            _ => return Ok(None),
        };
        let decode_one = |x: f32| {
            if x <= 0.04045 {
                x / 12.92
            } else {
                ((x + 0.055) / 1.055).powf(2.4)
            }
        };
        let out = px
            .chunks_exact(4)
            .map(|p| {
                let f: [f32; 4] = std::array::from_fn(|k| p[k] as f32 / 255.0);
                if decode {
                    [decode_one(f[0]), decode_one(f[1]), decode_one(f[2]), f[3]]
                } else {
                    f
                }
            })
            .collect();
        Ok(Some((w, h, out)))
    }

    /// Display-space floats -> DXT1 (DXT5 when masked) with a box-filtered mip chain.
    pub fn add_float_texture(
        &mut self,
        key: &str,
        w: usize,
        h: usize,
        image: Vec<[f32; 4]>,
        masked: bool,
    ) -> i32 {
        let mut levels = Vec::new();
        let mut count = 0;
        let (mut lw, mut lh, mut level) = (w, h, image);
        loop {
            if masked {
                let flat: Vec<f32> = level.iter().flat_map(|p| *p).collect();
                levels.extend(self.encode_dxt5(&flat, lw, lh));
            } else {
                let flat: Vec<f32> = level.iter().flat_map(|p| [p[0], p[1], p[2]]).collect();
                levels.extend(self.encode_dxt1(&flat, lw, lh));
            }
            count += 1;
            if lw.min(lh) <= 4 {
                break;
            }
            let (nw, nh) = (lw / 2, lh / 2);
            let mut next = Vec::with_capacity(nw * nh);
            for y in 0..nh {
                for x in 0..nw {
                    let at = |yy: usize, xx: usize| level[yy * lw + xx];
                    let (a, b, c, d) = (
                        at(2 * y, 2 * x),
                        at(2 * y, 2 * x + 1),
                        at(2 * y + 1, 2 * x),
                        at(2 * y + 1, 2 * x + 1),
                    );
                    next.push(std::array::from_fn(|k| {
                        (((a[k] + b[k]) + c[k]) + d[k]) / 4.0
                    }));
                }
            }
            level = next;
            lw = nw;
            lh = nh;
        }
        self.add_texture(
            key,
            if masked { FMT_DXT5 } else { FMT_DXT1 },
            w as u32,
            h as u32,
            levels,
            count,
        )
    }

    /// M_MN_LightBeamEff00 baked over (s.x, v) with s.y at the centre.
    fn beam_texture(&mut self, refs: &[Ref], color: &[f64], opacity: f64) -> Result<i32, String> {
        let key = format!(
            "beam {:?} {:?} {}",
            refs.iter()
                .map(|(p, i)| p.full_path(*i))
                .collect::<Vec<_>>(),
            color.iter().map(|c| py_round(*c, 4)).collect::<Vec<_>>(),
            py_round(opacity, 4)
        );
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let trap = self
            .linear_texels(&refs[0].0, refs[0].1, true, None)?
            .ok_or("beam falloff format")?;
        let blob = self
            .linear_texels(&refs[1].0, refs[1].1, true, None)?
            .ok_or("beam falloff format")?;
        let size = 128;
        let x: Vec<f32> = (0..size).map(|i| (i as f32 + 0.5) / size as f32).collect();
        let rgb: [f32; 3] = std::array::from_fn(|k| {
            ((color[k] as f32) * color[3] as f32)
                .clamp(0.0, 1.0)
                .powf((1.0 / 2.2) as f32)
        });
        let mut image = Vec::with_capacity(size * size);
        for &yy in &x {
            for &xx in &x {
                let a = sample_wrap(&trap, xx, yy)[0] * sample_wrap(&blob, xx, 0.5)[0];
                image.push([rgb[0], rgb[1], rgb[2], (a * opacity).clamp(0.0, 1.0) as f32]);
            }
        }
        let id = self.add_float_texture(&key, size, size, image, true);
        self.beam_ids.push(id);
        if color[..3].iter().all(|c| c * color[3] >= 1.0) {
            self.beam_unlit_ids.push(id);
        }
        Ok(id)
    }

    /// MN_Fogsheet viewed head-on: emissive colour with alpha falloff * opacity, then the linear L8 noise that the
    /// runtime pans (two layers, contrast) as the compiled shader does.
    fn fogsheet_texture(
        &mut self,
        refs: &[Ref],
        color: &[f64],
        scalars: [f64; 2],
    ) -> Result<i32, String> {
        let key = format!(
            "fogsheet {:?} {:?} {:?}",
            refs.iter()
                .map(|(p, i)| p.full_path(*i))
                .collect::<Vec<_>>(),
            color.iter().map(|c| py_round(*c, 4)).collect::<Vec<_>>(),
            scalars.map(|v| py_round(v, 4))
        );
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let mut loaded = Vec::new();
        for (p, i) in refs {
            loaded.push(
                self.linear_texels(p, *i, true, None)?
                    .ok_or("fog sheet texture format")?,
            );
        }
        let (emissive, noise, falloff) = (&loaded[0], &loaded[1], &loaded[2]);
        if (emissive.0, emissive.1) != (noise.0, noise.1)
            || (falloff.0, falloff.1) != (noise.0, noise.1)
        {
            return Err(
                "fog sheet textures of different sizes need a float resize (not ported)".into(),
            );
        }
        let [bias, opacity] = scalars.map(|v| v as f32);
        let tint: [f32; 3] = std::array::from_fn(|k| color[k] as f32);
        let strength = color[3] as f32;
        let image = (0..noise.2.len())
            .map(|i| {
                let e = emissive.2[i];
                let rgb: [f32; 3] = std::array::from_fn(|k| {
                    ((e[k] + bias) * tint[k] * strength)
                        .clamp(0.0, 1.0)
                        .powf((1.0 / 2.2) as f32)
                });
                [
                    rgb[0],
                    rgb[1],
                    rgb[2],
                    (falloff.2[i][0] * opacity).clamp(0.0, 1.0),
                ]
            })
            .collect();
        let id = self.add_float_texture(&key, noise.0, noise.1, image, true);
        let (mut w, mut h) = (noise.0, noise.1);
        let mut level: Vec<f32> = noise.2.iter().map(|p| p[0]).collect();
        let (mut data, mut count) = (Vec::new(), 0);
        loop {
            data.extend(
                level
                    .iter()
                    .map(|&c| (c.clamp(0.0, 1.0) * 255.0 + 0.5) as u8),
            );
            count += 1;
            if w.min(h) <= 4 {
                break;
            }
            let (nw, nh) = (w / 2, h / 2);
            level = (0..nw * nh)
                .map(|i| {
                    let (y, x) = (i / nw, i % nw);
                    let at = |yy: usize, xx: usize| level[yy * w + xx];
                    (at(2 * y, 2 * x)
                        + at(2 * y, 2 * x + 1)
                        + at(2 * y + 1, 2 * x)
                        + at(2 * y + 1, 2 * x + 1))
                        / 4.0
                })
                .collect();
            (w, h) = (nw, nh);
        }
        self.add_texture(
            &format!("{key} noise"),
            FMT_L8,
            noise.0 as u32,
            noise.1 as u32,
            data,
            count,
        );
        Ok(id)
    }

    /// export_level.sky01_texture: histogram-matched colour table over (r, v), the L8 cloud masks at id + 1.
    fn sky01_texture(&mut self, pkg: &Package, index: i32) -> Result<Option<i32>, String> {
        let key = format!("sky01 {}", pkg.full_path(index));
        if let Some(id) = self.id(&key) {
            return Ok(Some(id));
        }
        let Some(tex) = self.linear_texels(pkg, index, true, Some(SKY01_CLOUD_SIZE))? else {
            return Ok(None);
        };
        let mut rng = super::np_random::Generator::new(0);
        let n = 200_000;
        let v = rng.uniform(0.9, 0.995, n);
        let mut channel = || -> Vec<f64> {
            let u = rng.uniform(0.0, 1.0, n);
            (0..n).map(|i| sample_wrap64(&tex, u[i], v[i])[0]).collect()
        };
        let (c1, c2, c3) = (channel(), channel(), channel());
        let mut samples: Vec<f64> = (0..n)
            .map(|i| ((c2[i] * 0.5 + c1[i]) * 0.5 * (1.0 + c3[i])).clamp(0.0, 1.0))
            .collect();
        samples.sort_by(|a, b| a.total_cmp(b));
        let size = SKY01_LUT_SIZE;
        let anchors: Vec<f64> = SKY01_REFERENCE_RAMP.iter().map(|p| p.0).collect();
        let mut row = vec![[0u8; 4]; size];
        for (k, slot) in row.iter_mut().enumerate() {
            let r = k as f64 / (size - 1) as f64;
            let left = samples.partition_point(|&s| s < r);
            let right = samples.partition_point(|&s| s <= r);
            let q = (left + right) as f64 / (2 * n) as f64;
            let mut target = [0.0f32; 3];
            for (c, out) in target.iter_mut().enumerate() {
                let colours: Vec<f64> = SKY01_REFERENCE_RAMP.iter().map(|p| p.1[c]).collect();
                *out = (np_interp(q, &anchors, &colours) / 255.0) as f32;
            }
            if let Some(grade) = &self.sky_grade {
                target = invert_grade(grade.as_ref(), target);
            }
            for (out, value) in slot.iter_mut().zip(target) {
                *out = (value * 255.0).round_ties_even().clamp(0.0, 255.0) as u8;
            }
            slot[3] = 255;
        }
        let lut: Vec<u8> = row
            .iter()
            .flatten()
            .copied()
            .collect::<Vec<u8>>()
            .repeat(size);
        let lut_id = self.add_texture(&key, FMT_RGBA8, size as u32, size as u32, lut, 1);
        let (mut w, mut h) = (tex.0, tex.1);
        let mut level: Vec<f32> = tex.2.iter().map(|p| p[0]).collect();
        let mut data = Vec::new();
        let mut count = 0;
        loop {
            data.extend(
                level
                    .iter()
                    .map(|&c| (c.clamp(0.0, 1.0) * 255.0 + 0.5) as u8),
            );
            count += 1;
            if w.min(h) <= 16 {
                break;
            }
            let (nw, nh) = (w / 2, h / 2);
            level = (0..nw * nh)
                .map(|i| {
                    let (y, x) = (i / nw, i % nw);
                    let at = |yy: usize, xx: usize| level[yy * w + xx];
                    // numpy 2-D reshape(h, 2, w, 2).mean((1, 3)): row pairs first.
                    ((at(2 * y, 2 * x) + at(2 * y, 2 * x + 1))
                        + (at(2 * y + 1, 2 * x) + at(2 * y + 1, 2 * x + 1)))
                        / 4.0
                })
                .collect();
            (w, h) = (nw, nh);
        }
        self.add_texture(
            &format!("{key} clouds"),
            FMT_L8,
            tex.0 as u32,
            tex.1 as u32,
            data,
            count,
        );
        Ok(Some(lut_id))
    }

    /// Scalar parameters over the chain, the instance winning (Python: reversed chain into a dict).
    fn chain_scalars(mc: &MaterialChain) -> Dict<f64> {
        let mut out = Dict::default();
        for link in mc.chain.iter().rev() {
            for el in array(&link.package, &link.props, "ScalarParameterValues") {
                out.set(
                    &name_value(&el, "ParameterName").unwrap_or_default(),
                    el.number("ParameterValue").unwrap_or(0.0),
                );
            }
        }
        out
    }

    /// Ported special materials of the level exporter, or None for the generic path.
    fn special_material(
        &mut self,
        mc: &MaterialChain,
        name: &str,
    ) -> Result<Option<(i32, u32)>, String> {
        let base = mc.base();
        let (base_pkg, base_idx) = (base.package.clone(), base.index);
        // Both Capitol fountain materials multiply two panned samples of the same opacity mask.
        // Bake the instance colour as a flat approximation of retail lighting and use alpha for either mask channel.
        if matches!(name, "WH_GardenWater00_00" | "M_WH_GardenWater00_01") {
            let basin = name == "WH_GardenWater00_00";
            let source = if basin {
                "T_MN_Water01"
            } else {
                "T_WH_GardenWater00"
            };
            let textures = self.material_textures(&base_pkg, base_idx)?;
            let (tp, ti) = textures
                .get(source)
                .and_then(|t| t.as_ref())
                .ok_or(source)?;
            let (w, h, texels) = self
                .linear_texels(tp, *ti, basin, Some(256))?
                .ok_or(source)?;
            let color = mc.vectors.get("Color").ok_or("fountain water Color")?;
            let rgb =
                std::array::from_fn::<_, 3, _>(|i| color[i].clamp(0.0, 1.0).powf(1.0 / 2.2) as f32);
            let image = texels
                .into_iter()
                .map(|p| [rgb[0], rgb[1], rgb[2], p[if basin { 0 } else { 3 }]])
                .collect();
            let id =
                self.add_float_texture(&format!("{name} water mask {rgb:?}"), w, h, image, true);
            return Ok(Some((
                id,
                FLAG_ALPHA | FLAG_FOUNTAIN | if basin { 0 } else { FLAG_TWO_SIDED },
            )));
        }
        // The Capitol's oval room windows (translucent, compiled shader): colour lerp(frame, glass * GlassColor +
        // GlassColor, E.r), opacity sat(5 E.r) * (OpacityScale * glass.r - 1) + 1: nearly clear panes in the frame.
        if name == "M_WH_OvalRoomWindow00" {
            let textures = self.material_textures(&base_pkg, base_idx)?;
            let get = |k: &str| textures.get(k).cloned().flatten();
            let (Some((fp, fi)), Some((gp, gi)), Some((ep, ei))) =
                (get("T_WH_A_OvalRoomWindow00"), get("T_MiB_GlassWindow00"), get("T_WH_A_OvalRoomWindow00_E"))
            else {
                return Ok(None);
            };
            let glass_color = mc.vectors.get("GlassColor").cloned().unwrap_or(vec![1.0; 3]);
            let opacity = Self::chain_scalars(mc).get("OpacityScale").copied().unwrap_or(1.0) as f32;
            let key = format!("oval window {:?} {opacity}", glass_color.iter().map(|c| py_round(*c, 4)).collect::<Vec<_>>());
            if let Some(id) = self.id(&key) {
                return Ok(Some((id, FLAG_ALPHA | FLAG_TWO_SIDED)));
            }
            let (Some(frame), Some(glass), Some(mask)) = (
                self.linear_texels(&fp, fi, true, None)?,
                self.linear_texels(&gp, gi, true, None)?,
                self.linear_texels(&ep, ei, false, None)?,
            ) else {
                return Ok(None);
            };
            let (w, h) = (frame.0, frame.1);
            let at = |t: &Texels, x: usize, y: usize| t.2[(y * t.1 / h) * t.0 + x * t.0 / w];
            let mut image = Vec::with_capacity(w * h);
            for y in 0..h {
                for x in 0..w {
                    let (f, g, m) = (at(&frame, x, y), at(&glass, x, y), at(&mask, x, y)[0]);
                    let c: [f32; 3] = std::array::from_fn(|k| {
                        let pane = g[k] * glass_color[k] as f32 + glass_color[k] as f32;
                        (f[k] + (pane - f[k]) * m).clamp(0.0, 1.0).powf(1.0 / 2.2)
                    });
                    let a = (m * 5.0).clamp(0.0, 1.0) * (opacity * g[0] - 1.0) + 1.0;
                    image.push([c[0], c[1], c[2], a.clamp(0.0, 1.0)]);
                }
            }
            let id = self.add_float_texture(&key, w, h, image, true);
            return Ok(Some((id, FLAG_ALPHA | FLAG_TWO_SIDED)));
        }
        if name == "M_MN_Sky01" && mc.vectors.contains("horizon") && mc.vectors.contains("RimColor")
        {
            let textures = self.material_textures(&base_pkg, base_idx)?;
            if let Some(Some((cp, ci))) = textures.get("T_MN_Sky00_01").cloned() {
                if let Some(id) = self.sky01_texture(&cp, ci)? {
                    if !self.sky01_ids.contains(&id) {
                        self.sky01_ids.push(id);
                    }
                    return Ok(Some((id, FLAG_SKY | FLAG_SKY_LUT)));
                }
            }
            return Ok(None);
        }
        // Aquarium bubbles: colour sat(1.5 T) * (T + (0, 1.2, 2)), opacity sat(2 T.r) * (1 - T(uv).a); the bubbles pan
        // along V at Periodic(Time * 0.5). The static top fade (1 - T.a) cannot pan with them: its lower plateau is kept.
        if name == "M_WWB_TankABubble00" {
            let textures = self.material_textures(&base_pkg, base_idx)?;
            if let Some(Some((tp, ti))) = textures.get("T_WWB_TankBubble00").cloned() {
                let (w, h, tex) = self
                    .linear_texels(&tp, ti, true, None)?
                    .ok_or("bubble texture format")?;
                let plateau = (0..w).map(|x| 1.0 - tex[(h - 1) * w + x][3]).sum::<f32>() / w as f32;
                let tint = [0.0, 1.2, 2.0];
                let image = tex
                    .iter()
                    .map(|p| {
                        let c: [f32; 3] = std::array::from_fn(|k| {
                            ((p[k] * 1.5).clamp(0.0, 1.0) * (p[k] + tint[k])).clamp(0.0, 1.0)
                        });
                        [
                            c[0].powf(1.0 / 2.2),
                            c[1].powf(1.0 / 2.2),
                            c[2].powf(1.0 / 2.2),
                            (p[0] * 2.0).clamp(0.0, 1.0) * plateau,
                        ]
                    })
                    .collect();
                let key = format!("tank_bubble {}", tp.full_path(ti));
                return Ok(Some((
                    self.add_float_texture(&key, w, h, image, true),
                    FLAG_ALPHA | FLAG_BELT | 2 << 25 | FLAG_BELT_V,
                )));
            }
        }
        // Aquarium glass: colour F * cube(reflect) * (0, 1.2, 1.3), opacity 0.75 F, F = (1 - N.V)^0.3. Baked over
        // the camera-facing normal (u = |N.x|, v = N.z) for the Water Works start view (pitch -0.07); level.rs
        // writes those UVs (glass_uv). The unported directional-lightmap terms are left out. The Power Plant boss
        // room's wall tubes (M_EGP_Tube01) compile to the same shader with the same cube map.
        if name == "M_WWB_TankAlpha00" || name == "M_EGP_Tube01" {
            let mut faces = Vec::new();
            for face in 0..6 {
                let path = format!("WWB_Tank00.Materials.T_WWB_Tank00_Ref_Tex.CubemapFace{face}");
                let Some(index) = base_pkg.lookup(&path) else {
                    break;
                };
                let Some(texels) = self.linear_texels(&base_pkg, index, true, Some(64))? else {
                    break;
                };
                faces.push(texels);
            }
            if faces.len() == 6 {
                let cube = |r: [f32; 3]| -> [f32; 3] {
                    let a = r.map(f32::abs);
                    let (face, sc, tc, ma) = if a[0] >= a[1] && a[0] >= a[2] {
                        if r[0] > 0.0 {
                            (0, -r[2], -r[1], a[0])
                        } else {
                            (1, r[2], -r[1], a[0])
                        }
                    } else if a[1] >= a[2] {
                        if r[1] > 0.0 {
                            (2, r[0], r[2], a[1])
                        } else {
                            (3, r[0], -r[2], a[1])
                        }
                    } else if r[2] > 0.0 {
                        (4, r[0], -r[1], a[2])
                    } else {
                        (5, -r[0], -r[1], a[2])
                    };
                    let (w, h, tex) = &faces[face];
                    let x = (((sc / ma + 1.0) * 0.5 * *w as f32) as usize).min(w - 1);
                    let y = (((tc / ma + 1.0) * 0.5 * *h as f32) as usize).min(h - 1);
                    let p = tex[y * w + x];
                    [p[0], p[1], p[2]]
                };
                let pitch = -0.07f32;
                let view = [-pitch.cos(), 0.0, -pitch.sin()];
                let (w, h) = (32usize, 16usize);
                let mut image = Vec::with_capacity(w * h);
                for j in 0..h {
                    for i in 0..w {
                        let nx = (i as f32 + 0.5) / w as f32;
                        let nz = (j as f32 + 0.5) / h as f32 * 2.0 - 1.0;
                        let ny = (1.0 - nx * nx - nz * nz).max(0.0).sqrt();
                        let mut rgb = [0.0f32; 3];
                        let mut alpha = 0.0;
                        for side in [-1.0f32, 1.0] {
                            let n = [-nx, ny * side, nz];
                            let len = (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt().max(1e-6);
                            let n = n.map(|c| c / len);
                            let d = n[0] * view[0] + n[1] * view[1] + n[2] * view[2];
                            let f = if d >= 0.0 {
                                (1.0 - d).abs().powf(0.3)
                            } else {
                                1.0
                            };
                            let c = cube(std::array::from_fn(|k| 2.0 * d * n[k] - view[k]));
                            let tint = [0.0, 1.2, 1.3];
                            for k in 0..3 {
                                rgb[k] += 0.5 * f * c[k] * tint[k];
                            }
                            alpha += 0.5 * 0.75 * f;
                        }
                        let d = rgb.map(|v| v.clamp(0.0, 1.0).powf(1.0 / 2.2));
                        image.push([d[0], d[1], d[2], alpha]);
                    }
                }
                return Ok(Some((
                    self.add_float_texture("tank_glass fresnel", w, h, image, true),
                    // The tubes' energy (M_EGP_TubeEff00, the next section) draws over their glass.
                    if name == "M_EGP_Tube01" { FLAG_ALPHA | FLAG_UNDER_ACTORS } else { FLAG_ALPHA },
                )));
            }
        }
        if name == "M_Call_Glass00" {
            // Compiled shader: opacity 0.6 * (1 - N.V)^0.3, emission (1 - N.V) * (0.5, 1.1, 1.3); at the cameras'
            // near head-on angles (1 - N.V ~ 0.05) a faint dark cyan pane.
            let key = "call_glass constant";
            let id = match self.id(key) {
                Some(id) => id,
                None => self.add_float_texture(key, 8, 8, vec![[0.19, 0.27, 0.29, 0.25]; 64], true),
            };
            return Ok(Some((id, FLAG_ALPHA)));
        }
        if name == "M_MiB_GlassWindow00" {
            let textures = self.material_textures(&base_pkg, base_idx)?;
            if let Some(Some((tp, ti))) = textures.get("T_MiB_GlassWindow00").cloned() {
                let scalars = Self::chain_scalars(mc);
                let (w, h, tex) = self
                    .linear_texels(&tp, ti, true, None)?
                    .ok_or("glass texture format")?;
                let c = mc
                    .vectors
                    .get("GlassColor")
                    .cloned()
                    .unwrap_or(vec![0.278, 0.293, 0.178, 1.0]);
                let color: [f32; 3] = [c[0] as f32, c[1] as f32, c[2] as f32];
                let opacity = scalars.get("OpacityScale").copied().unwrap_or(0.2) as f32;
                let rgb = color.map(|v| v.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32));
                let image = tex
                    .iter()
                    .map(|p| {
                        [
                            rgb[0],
                            rgb[1],
                            rgb[2],
                            (p[0] * opacity * 0.5).clamp(0.0, 1.0),
                        ]
                    })
                    .collect();
                let round4 = |v: f32| (v * 10000.0).round_ties_even() / 10000.0;
                let key = format!("glass_window {} {:?}", tp.full_path(ti), color.map(round4));
                return Ok(Some((
                    self.add_float_texture(&key, w, h, image, true),
                    FLAG_ALPHA,
                )));
            }
        }
        if name == "M_MN_LightBeamEff00" {
            // Instances that override no texture (the Capitol's) sample the base material's defaults.
            let mut falloffs = Vec::new();
            for n in ["Falloff00", "falloff01"] {
                let mut found = mc.textures.get(n).cloned();
                if found.is_none() {
                    let (props, _) = base_pkg.read_object(base_idx)?;
                    for ei in int_array(props.raw("Expressions").unwrap_or(&[])) {
                        if ei <= 0
                            || base_pkg.class_of(base_pkg.export(ei))
                                != "MaterialExpressionTextureSampleParameter2D"
                        {
                            continue;
                        }
                        let (eprops, _) = base_pkg.read_object(ei)?;
                        let texture = object_value(&eprops, "Texture");
                        if name_value(&eprops, "ParameterName").as_deref() == Some(n) && texture != 0 {
                            found = Some((base_pkg.clone(), texture));
                        }
                    }
                }
                falloffs.extend(found);
            }
            let scalars = Self::chain_scalars(mc);
            let mut refs = Vec::new();
            for (p, v) in falloffs {
                if let Some(r) = self.resolve(&p, v)? {
                    refs.push(r);
                }
            }
            if refs.len() == 2 {
                let color = mc
                    .vectors
                    .get("LightColor")
                    .cloned()
                    .unwrap_or(vec![1.0, 0.908, 0.788, 0.634]);
                let diffuse = self.beam_texture(
                    &refs,
                    &color,
                    scalars.get("Opacity").copied().unwrap_or(0.25),
                )?;
                return Ok(Some((diffuse, FLAG_ALPHA)));
            }
        }
        if name == "MN_Fogsheet" {
            let textures = self.material_textures(&base_pkg, base_idx)?;
            let names = [
                "T_MN_FogsheetEmissive00",
                "T_MN_Fogsheet00",
                "T_MN_FogsheetFalloff00",
            ];
            let refs: Vec<Ref> = names
                .iter()
                .filter_map(|n| textures.get(n).cloned().flatten())
                .collect();
            if refs.len() == 3 {
                let scalars = Self::chain_scalars(mc);
                let s = |k: &str, d: f64| scalars.get(k).copied().unwrap_or(d);
                let color = mc.vectors.get("FogColor").cloned().unwrap_or(vec![1.0; 4]);
                let diffuse = self.fogsheet_texture(
                    &refs,
                    &color,
                    [s("EmissiveBias", 0.2), s("Opacity", 1.0)],
                )?;
                self.fog_params.insert(
                    diffuse,
                    [
                        s("fogcontrast", 1.0),
                        s("fogspeed", 0.2),
                        // src/material_fx.h fog_params: TextureScaleV (< 8) + 8 * the view Falloff exponent.
                        s("TextureScaleV", 1.0) + 8.0 * s("Falloff", 0.0).max(0.0).round(),
                    ],
                );
                return Ok(Some((diffuse, FLAG_ALPHA | FLAG_TWO_SIDED | FLAG_FOG)));
            }
        }
        Ok(None)
    }

    pub fn texture(&self, package: &Package, index: i32) -> Result<Texture, String> {
        Texture::read(package, index, self.res.cooked())
    }

    pub fn resolve(&self, package: &Rc<Package>, reference: i32) -> Result<Option<Ref>, String> {
        self.res.resolve(package, reference)
    }

    pub fn resolve_some(&self, package: &Rc<Package>, reference: i32) -> Result<Ref, String> {
        self.resolve(package, reference)?
            .ok_or_else(|| format!("unresolved {}", package.full_path(reference)))
    }

    pub fn id(&self, key: &str) -> Option<i32> {
        self.texture_ids.get(key).copied()
    }

    pub fn add_texture(
        &mut self,
        key: &str,
        format: u32,
        width: u32,
        height: u32,
        mut data: Vec<u8>,
        mut mips: u32,
    ) -> i32 {
        // The GL port samples NPOT images at level zero. UE3's rounded NPOT chains and
        // generated fractional edge blocks must not masquerade as shifted GL mip levels.
        if self.quality == super::Quality::High && (!width.is_power_of_two() || !height.is_power_of_two()) {
            let size = match format {
                FMT_DXT1 => width.div_ceil(4) as usize * height.div_ceil(4) as usize * 8,
                FMT_DXT5 => width.div_ceil(4) as usize * height.div_ceil(4) as usize * 16,
                FMT_RGBA8 => width as usize * height as usize * 4,
                FMT_L8 => width as usize * height as usize,
                _ => data.len(),
            };
            data.truncate(size);
            mips = 1;
        }
        let id = self.textures.len() as i32;
        self.texture_ids.insert(key.to_owned(), id);
        self.textures.push(TextureRecord {
            format,
            width,
            height,
            data,
            mips,
            flags: 0,
        });
        id
    }

    pub fn color_texture(&mut self, rgb: &[f64], alpha: f64) -> i32 {
        let byte = |c: f64| (c.clamp(0.0, 1.0).powf(1.0 / 2.2) * 255.0 + 0.5) as u8;
        let rgba = [
            byte(rgb[0]),
            byte(rgb[1]),
            byte(rgb[2]),
            (alpha.clamp(0.0, 1.0) * 255.0 + 0.5) as u8,
        ];
        let key = format!("color {rgba:?}");
        if let Some(id) = self.id(&key) {
            return id;
        }
        self.add_texture(&key, FMT_RGBA8, 8, 8, rgba.repeat(64), 1)
    }

    pub fn diffuse_texture(&mut self, package: &Package, index: i32) -> Result<i32, String> {
        let key = format!("dpath {}", package.full_path(index));
        self.diffuse_texture_keyed(package, index, &key)
    }

    pub fn diffuse_texture_keyed(
        &mut self,
        package: &Package,
        index: i32,
        key: &str,
    ) -> Result<i32, String> {
        let key = key.to_owned();
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let t = self.texture(package, index)?;
        let dxt = t.format == "PF_DXT1" || t.format == "PF_DXT5";
        let chain = t.chain(package, self.diffuse_max, if dxt { 4 } else { 8 })?;
        if chain.is_empty() && dxt && !t.mips.is_empty() {
            return self.resampled_texture(&key, &t, package);
        }
        if chain.is_empty() {
            return Ok(-1);
        }
        let (w, h) = (chain[0].width, chain[0].height);
        let (format, data): (u32, Vec<u8>) = match t.format.as_str() {
            "PF_DXT1" => (
                FMT_DXT1,
                chain.iter().flat_map(|m| m.data.iter().copied()).collect(),
            ),
            "PF_DXT5" => (
                FMT_DXT5,
                chain.iter().flat_map(|m| m.data.iter().copied()).collect(),
            ),
            "PF_A8R8G8B8" => (
                FMT_RGBA8,
                chain
                    .iter()
                    .flat_map(|m| {
                        m.data
                            .chunks_exact(4)
                            .flat_map(|p| [p[2], p[1], p[0], p[3]])
                    })
                    .collect(),
            ),
            "PF_G8" => (
                FMT_RGBA8,
                chain
                    .iter()
                    .flat_map(|m| m.data.iter().flat_map(|&v| [v; 4]))
                    .collect(),
            ),
            _ => return Ok(-1),
        };
        Ok(self.add_texture(&key, format, w, h, data, chain.len() as u32))
    }

    /// Textures cooked without mips: shrink and build RGBA mips.
    fn resampled_texture(
        &mut self,
        key: &str,
        t: &Texture,
        package: &Package,
    ) -> Result<i32, String> {
        let (width, height, bulk) = &t.mips[0];
        let data = match bulk.data(&package.data, t.cache.as_deref())? {
            Some(data) if !data.is_empty() => data,
            _ => return Ok(-1),
        };
        let (w, h) = (*width as usize, *height as usize);
        let img = Image::from_rgba(w, h, decode_dxt(&data, w, h, &t.format));
        let scale = 1.max(w.max(h).div_ceil(self.diffuse_max as usize));
        let size = ((w / scale).max(8), (h / scale).max(8));
        let mut img = img.resize(size.0, size.1, Filter::Lanczos);
        let mut levels = Vec::new();
        let mut count = 0;
        loop {
            levels.extend_from_slice(&img.data);
            count += 1;
            if img.width.min(img.height) <= 8 {
                break;
            }
            img = img.resize(img.width / 2, img.height / 2, Filter::Box);
        }
        Ok(self.add_texture(key, FMT_RGBA8, size.0 as u32, size.1 as u32, levels, count))
    }

    pub fn material_chain(
        &self,
        package: &Rc<Package>,
        index: i32,
    ) -> Result<MaterialChain, String> {
        let mut out = MaterialChain {
            chain: Vec::new(),
            textures: Dict::default(),
            vectors: Dict::default(),
        };
        let mut cur = (package.clone(), index);
        for _ in 0..8 {
            let (p, i) = cur.clone();
            let (props, _) = p.read_object(i)?;
            for el in array(&p, &props, "TextureParameterValues") {
                let value = object_value(&el, "ParameterValue");
                if value != 0 {
                    out.textures.setdefault(
                        &name_value(&el, "ParameterName").unwrap_or_default(),
                        (p.clone(), value),
                    );
                }
            }
            for el in array(&p, &props, "VectorParameterValues") {
                if let Some(value) = fixed_value(&el, "ParameterValue") {
                    out.vectors
                        .setdefault(&name_value(&el, "ParameterName").unwrap_or_default(), value);
                }
            }
            let parent = object_value(&props, "Parent");
            out.chain.push(ChainLink {
                package: p.clone(),
                index: i,
                props,
            });
            let next = if parent != 0 {
                self.resolve(&p, parent)?
            } else {
                None
            };
            match next {
                Some(next) => cur = next,
                None => break,
            }
        }
        Ok(out)
    }

    fn eval_expression(
        &self,
        p: &Rc<Package>,
        idx: i32,
        mc: &MaterialChain,
        depth: u32,
    ) -> Option<Eval> {
        if idx <= 0 || depth > 12 {
            return None;
        }
        let cls = p.class_of(p.export(idx)).to_owned();
        let (props, _) = p.read_object(idx).ok()?;
        match cls.as_str() {
            "MaterialExpressionTextureSampleParameter2D" | "MaterialExpressionTextureSample" => {
                if let Some(name) = name_value(&props, "ParameterName") {
                    if let Some((tp, tv)) = mc.textures.get(&name) {
                        return Some(Eval::Tex(tp.clone(), *tv));
                    }
                }
                let texture = object_value(&props, "Texture");
                return (texture != 0).then(|| Eval::Tex(p.clone(), texture));
            }
            "MaterialExpressionVectorParameter" => {
                let name = name_value(&props, "ParameterName").unwrap_or_default();
                let v = mc
                    .vectors
                    .get(&name)
                    .cloned()
                    .or_else(|| fixed_value(&props, "DefaultValue"))?;
                return Some(Eval::Color([v[0], v[1], v[2]]));
            }
            "MaterialExpressionConstant3Vector" | "MaterialExpressionConstant4Vector" => {
                let c = |k: &str| props.number(k).unwrap_or(0.0);
                return Some(Eval::Color([c("R"), c("G"), c("B")]));
            }
            "MaterialExpressionConstant" => {
                let r = props.number("R").unwrap_or(0.0);
                return Some(Eval::Color([r; 3]));
            }
            _ => {}
        }
        let mut found = Vec::new();
        for (key, value) in &props.0 {
            let Value::Raw(_, raw) = value else { continue };
            if SKIP_INPUTS.contains(&key.as_str()) || raw.len() < 8 {
                continue;
            }
            let Ok(sub) = props_struct(&p.names, raw) else {
                continue;
            };
            let Some(Value::Object(sub)) = sub.get("Expression") else {
                continue;
            };
            if let Some(result) = self.eval_expression(p, *sub, mc, depth + 1) {
                found.push(result);
            }
        }
        found
            .iter()
            .find(|f| matches!(f, Eval::Tex(..)))
            .cloned()
            .or_else(|| found.first().cloned())
    }

    pub fn texture_looks_like_normal_map(
        &self,
        package: &Rc<Package>,
        reference: i32,
    ) -> Result<bool, String> {
        let Some((p, i)) = self.resolve(package, reference)? else {
            return Ok(true);
        };
        if class_name(&p, i) != "Texture2D" {
            return Ok(true);
        }
        let Ok(t) = self.texture(&p, i) else {
            return Ok(true);
        };
        if name_value(&t.props, "CompressionSettings")
            .is_some_and(|s| s.starts_with("TC_Normalmap"))
        {
            return Ok(true);
        }
        let small = t.mip(&p, 64)?;
        let Some(small) = small else { return Ok(false) };
        if t.format != "PF_DXT1" && t.format != "PF_DXT5" {
            return Ok(false);
        }
        let rgba = decode_dxt(
            &small.data,
            small.width as usize,
            small.height as usize,
            &t.format,
        );
        let n = (rgba.len() / 4) as f64;
        let mut sum = [0.0f64; 3];
        for p in rgba.chunks_exact(4) {
            for k in 0..3 {
                sum[k] += p[k] as f64;
            }
        }
        let mean = sum.map(|s| s / n);
        Ok(mean[2] > 200.0
            && 100.0 < mean[0]
            && mean[0] < 160.0
            && 100.0 < mean[1]
            && mean[1] < 160.0)
    }

    /// Scans a material's native data for its compiled texture list: (offset, refs) of the first int array
    /// of 1..16 references that all satisfy `accept`.
    fn texture_list(
        package: &Package,
        index: i32,
        accept: impl Fn(i32) -> bool,
    ) -> Result<Option<Vec<i32>>, String> {
        let (_, start) = package.read_object(index)?;
        let e = package.export(index);
        let end = e.offset + e.size;
        let data = &package.data;
        let mut o = start;
        while o + 8 < end {
            let n = int_at(data, o);
            if (1..=16).contains(&n) && o + 4 + 4 * n as usize <= end {
                let refs: Vec<i32> = (0..n as usize)
                    .map(|k| int_at(data, o + 4 + 4 * k))
                    .collect();
                if refs.iter().all(|&v| accept(v)) {
                    return Ok(Some(refs));
                }
            }
            o += 4;
        }
        Ok(None)
    }

    /// {name: (pkg, export)} from a base material's compiled texture list.
    pub fn material_textures(
        &self,
        package: &Rc<Package>,
        index: i32,
    ) -> Result<Dict<Option<Ref>>, String> {
        self.material_textures_of(package, index, &["Texture2D"])
    }

    pub fn material_textures_of(
        &self,
        package: &Rc<Package>,
        index: i32,
        classes: &[&str],
    ) -> Result<Dict<Option<Ref>>, String> {
        let exports = package.exports.len() as i32;
        let imports = package.imports.len() as i32;
        let is_texture = |v: i32| {
            (0 < v && v <= exports && classes.contains(&package.class_of(package.export(v))))
                || (0 < -v
                    && -v <= imports
                    && classes.contains(&package.imports[(-v - 1) as usize].class.as_str()))
        };
        let mut out = Dict::default();
        if let Some(refs) = Self::texture_list(package, index, is_texture)? {
            for v in refs {
                out.set(package.object_name(v), self.resolve(package, v)?);
            }
        }
        Ok(out)
    }

    /// (mask, colour, mode) of a material painting its diffuse with one VectorParameter through a mask texture:
    /// PAINT_REPLACE lerp(D, colour, mask) (`_M`). The Capitol's (compiled shaders): M_WH_Chair00 PAINT_MULTIPLY
    /// D * lerp(1, colour, mask), M_WH_Chair01 PAINT_INVERSE lerp(colour, D, mask) (both `_Mask`), M_WH_Flag00 replace
    /// through `_S`. Capitol (M_WH_*) materials take the instance's colour (its sofas are red, its flags pink / blue);
    /// the others keep the expression default.
    fn paint_mask(
        &self,
        package: &Rc<Package>,
        index: i32,
        mc: &MaterialChain,
        name: &str,
    ) -> Result<Option<(Ref, [f64; 3], u8)>, String> {
        let (props, _) = package.read_object(index)?;
        let Some(raw) = props.raw("Expressions") else {
            return Ok(None);
        };
        let mut colors = Vec::new();
        for ei in int_array(raw) {
            if ei > 0 && package.class_of(package.export(ei)) == "MaterialExpressionVectorParameter"
            {
                let expr = package.read_object(ei)?.0;
                colors.push((fixed_value(&expr, "DefaultValue"), name_value(&expr, "ParameterName")));
            }
        }
        if colors.len() != 1 {
            return Ok(None);
        }
        let capitol = name.starts_with("M_WH_");
        let (default, param) = colors.pop().unwrap();
        let instance = capitol
            .then(|| mc.vectors.get(param.as_deref().unwrap_or("None")).cloned())
            .flatten();
        let Some(color) = instance.or(default) else {
            return Ok(None);
        };
        let (suffix, mode) = match name {
            "M_WH_Chair00" => ("_Mask", PAINT_MULTIPLY),
            "M_WH_Chair01" => ("_Mask", PAINT_INVERSE),
            "M_WH_Flag00" => ("_S", PAINT_REPLACE),
            _ => ("_M", PAINT_REPLACE),
        };
        let exports = package.exports.len() as i32;
        let is_texture =
            |v: i32| 0 < v && v <= exports && package.class_of(package.export(v)) == "Texture2D";
        let Some(refs) = Self::texture_list(package, index, is_texture)? else {
            return Ok(None);
        };
        let masks: Vec<i32> = refs
            .into_iter()
            .filter(|&v| package.object_name(v).ends_with(suffix))
            .collect();
        Ok((masks.len() == 1)
            .then(|| ((package.clone(), masks[0]), [color[0], color[1], color[2]], mode)))
    }

    fn painted_texture(&mut self, base: &Ref, paint: &(Ref, [f64; 3], u8)) -> Result<i32, String> {
        let ((mpkg, mref), color, mode) = paint;
        let key = format!(
            "paint {} {} {:?}{}",
            base.0.full_path(base.1),
            mpkg.full_path(*mref),
            color.map(|c| py_round(c, 4)),
            match *mode { PAINT_MULTIPLY => " multiply", PAINT_INVERSE => " inverse", _ => "" }
        );
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let t = self.texture(&base.0, base.1)?;
        let mip = t
            .mip(&base.0, self.diffuse_max)?
            .ok_or("painted texture without data")?;
        let (w, h) = (mip.width as usize, mip.height as usize);
        let rgb = decode_dxt(&mip.data, w, h, &t.format);
        let (mp, mi) = self.resolve(mpkg, *mref)?.unwrap_or((mpkg.clone(), *mref));
        let m = self.texture(&mp, mi)?;
        let mmip = m
            .mip(&mp, self.diffuse_max)?
            .ok_or("paint mask without data")?;
        let (mw, mh) = (mmip.width as usize, mmip.height as usize);
        let mask = channel(mw, mh, &decode_dxt(&mmip.data, mw, mh, &m.format), 0).resize(
            w,
            h,
            Filter::Bilinear,
        );
        let color32 = color.map(|c| c as f32);
        let mut data = Vec::with_capacity(w * h * 4);
        for (p, &mv) in rgb.chunks_exact(4).zip(&mask.data) {
            let mk = mv as f32 / 255.0;
            for k in 0..3 {
                let c = p[k] as f32 / 255.0;
                let lin = match *mode {
                    PAINT_MULTIPLY => c.powf(2.2) * (1.0 - mk + color32[k] * mk),
                    PAINT_INVERSE => color32[k] * (1.0 - mk) + c.powf(2.2) * mk,
                    _ => c.powf(2.2) * (1.0 - mk) + color32[k] * mk,
                };
                data.push((lin.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32) * 255.0 + 0.5) as u8);
            }
            data.push(255);
        }
        let mut img = Image::from_rgba(w, h, data);
        let mut levels = Vec::new();
        let mut count = 0;
        loop {
            levels.extend_from_slice(&img.data);
            count += 1;
            if img.width.min(img.height) <= 8 {
                break;
            }
            img = img.resize(img.width / 2, img.height / 2, Filter::Box);
        }
        Ok(self.add_texture(&key, FMT_RGBA8, w as u32, h as u32, levels, count))
    }

    /// (diffuse texture id, flags) for a material reference.
    pub fn material(
        &mut self,
        package: &Rc<Package>,
        reference: i32,
    ) -> Result<(i32, u32), String> {
        let Some(hit) = self.resolve(package, reference)? else {
            return Ok((-1, 0));
        };
        let region = if self.highway_materials {
            self.highway_region.as_str()
        } else {
            ""
        };
        let key = (format!("{} {region}", hit.0.name()), hit.1);
        if let Some(&cached) = self.material_cache.get(&key) {
            return Ok(cached);
        }
        let mc = self.material_chain(&hit.0, hit.1)?;
        let base = mc.base();
        let (base_pkg, base_idx) = (base.package.clone(), base.index);
        let name = mc.base_name().to_owned();
        let blend = mc
            .chain
            .iter()
            .find_map(|link| name_value(&link.props, "BlendMode"));
        if let Some(result) = self.highway_material(&mc, &name)? {
            self.material_cache.insert(key, result);
            return Ok(result);
        }
        if let Some(result) = self.special_material(&mc, &name)? {
            self.material_cache.insert(key, result);
            return Ok(result);
        }
        let mut result = None;
        let mut source = "";
        for inp in COLOR_INPUTS {
            if let Some(raw) = base.props.raw(inp) {
                let expression = match props_struct(&base_pkg.names, raw)?.get("Expression") {
                    Some(Value::Object(e)) => *e,
                    _ => 0,
                };
                result = self.eval_expression(&base_pkg, expression, &mc, 0);
            }
            if result.is_some() {
                source = inp;
                break;
            }
        }
        if let Some(Eval::Tex(p, r)) = &result {
            if self.texture_looks_like_normal_map(p, *r)? {
                result = None;
            }
        }
        if name == "M_ReT_Bar01" {
            result = Some(Eval::Color([0.9, 0.027917, 0.020225]));
        }
        match &result {
            None => result = self.fallback_material(&mc)?,
            Some(Eval::Color(c)) if !c.iter().any(|&v| v != 0.0) && source != "DiffuseColor" => {
                if let Some(fallback) = self.fallback_material(&mc)? {
                    result = Some(fallback);
                }
            }
            _ => {}
        }
        let paint = self.paint_mask(&base_pkg, base_idx, &mc, &name)?;
        let mut sky = 0;
        let diffuse = match (&result, &paint) {
            (Some(Eval::Tex(p, r)), Some(paint)) => match self.resolve(p, *r)? {
                Some(th) => self.painted_texture(&th, paint)?,
                None => -1,
            },
            (Some(Eval::Tex(p, r)), None) => match self.resolve(p, *r)? {
                Some((tp, ti)) => self.diffuse_texture(&tp, ti)?,
                None => -1,
            },
            (Some(Eval::Gradient(zenith, horizon, clouds)), _) => {
                let diffuse = self.gradient_texture(zenith, horizon);
                let clouds = match clouds {
                    Some((cp, ci)) => self.resolve(cp, *ci)?,
                    None => None,
                };
                // M_MN_Sky00 instances (the Oil Platform's dusk) thin the clouds (CrowdOpacity, default 1) and their
                // shading (CroudShadow, default .5): baked into the masks (cloud R/B, haze G).
                let scalars = Self::chain_scalars(&mc);
                let opacity = scalars.get("CrowdOpacity").copied().unwrap_or(1.0);
                let shadow = scalars.get("CroudShadow").copied().unwrap_or(0.5) / 0.5;
                if let Some((cp, ci)) = clouds {
                    if self.cloud_texture(&cp, ci, opacity, shadow)? == diffuse + 1 {
                        sky = 32;
                    }
                }
                diffuse
            }
            (Some(Eval::Color(c)), _) => self.color_texture(c, 1.0),
            (None, _) => -1,
        };
        let mut flags = sky
            | match blend.as_deref() {
                Some("BLEND_Masked") => FLAG_MASKED,
                Some("BLEND_Translucent") => FLAG_ALPHA,
                Some("BLEND_Additive") => FLAG_ADDITIVE,
                _ => 0,
            };
        if mc
            .chain
            .iter()
            .any(|link| matches!(link.props.get("TwoSided"), Some(Value::Bool(true))))
        {
            flags |= FLAG_TWO_SIDED;
        }
        if name == "M_Fact_A_Belt00" {
            flags |= FLAG_BELT | FLAG_BELT_QUARTER;
        } else if name == "M_Fact_A_Belt00_2" {
            flags |= FLAG_BELT | FLAG_BELT_QUARTER | 1 << 25;
        } else if name == "M_Fact_A_Belt00_01"
            && hit.0.object_name(hit.1) == "M_Fact_A_Belt00_01_INST"
        {
            flags |= FLAG_BELT | FLAG_BELT_QUARTER | FLAG_BELT_DRIVEN;
        } else if name == "M_MiB_A_Belt00" {
            let speed = mc
                .chain
                .iter()
                .flat_map(|link| array(&link.package, &link.props, "ScalarParameterValues"))
                .find(|el| name_value(el, "ParameterName").as_deref() == Some("BeltSpeed"))
                .and_then(|el| el.number("ParameterValue"))
                .unwrap_or(0.333);
            let rates = [0.333, 0.1, 0.5];
            let rate = (0..3)
                .min_by(|&a, &b| {
                    (rates[a] - speed)
                        .abs()
                        .total_cmp(&(rates[b] - speed).abs())
                })
                .unwrap();
            if (rates[rate] - speed).abs() > 0.0001 {
                return Err(format!("unsupported BeltSpeed {speed}"));
            }
            flags |= FLAG_BELT | (rate as u32) << 25;
        }
        self.material_cache.insert(key, (diffuse, flags));
        Ok((diffuse, flags))
    }

    /// M_MN_Sky00: lerp(zenith, horizon, 1 - (1 - v^2)^2) over v in linear space, as an 8 x 256 strip.
    fn gradient_texture(&mut self, zenith: &[f64; 3], horizon: &[f64; 3]) -> i32 {
        let key = format!(
            "gradient {:?} {:?}",
            zenith.map(|c| py_round(c, 4)),
            horizon.map(|c| py_round(c, 4))
        );
        if let Some(id) = self.id(&key) {
            return id;
        }
        let (z, h) = (zenith.map(|c| c as f32), horizon.map(|c| c as f32));
        let mut data = Vec::with_capacity(8 * 256 * 4);
        for row in 0..256 {
            let v = row as f32 / 255.0;
            let a = 1.0 - v * v;
            let t = 1.0 - a * a;
            let rgb: [u8; 3] = std::array::from_fn(|k| {
                let lin = z[k] * (1.0 - t) + h[k] * t;
                (lin.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32) * 255.0 + 0.5) as u8
            });
            for _ in 0..8 {
                data.extend_from_slice(&[rgb[0], rgb[1], rgb[2], 255]);
            }
        }
        let id = self.add_texture(&key, FMT_RGBA8, 8, 256, data, 1);
        self.gradient_ids.push(id);
        id
    }

    /// Sky cloud masks: the GPU samples them linear, so decode sRGB here.
    fn cloud_texture(&mut self, pkg: &Package, index: i32, opacity: f64, shadow: f64) -> Result<i32, String> {
        let key = if opacity == 1.0 && shadow == 1.0 {
            format!("clouds {}", pkg.full_path(index))
        } else {
            format!("clouds {} {opacity} {shadow}", pkg.full_path(index))
        };
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let t = self.texture(pkg, index)?;
        let chain = if t.format == "PF_A8R8G8B8" {
            t.chain(pkg, self.diffuse_max, 8)?
        } else {
            Vec::new()
        };
        if chain.is_empty() {
            return Ok(-1);
        }
        let lut: Vec<u8> = (0..256)
            .map(|i| {
                let x = i as f64 / 255.0;
                let d = if x <= 0.04045 {
                    x / 12.92
                } else {
                    ((x + 0.055) / 1.055).powf(2.4)
                };
                (d * 255.0 + 0.5) as u8
            })
            .collect();
        let data = chain
            .iter()
            .flat_map(|m| {
                m.data
                    .chunks_exact(4)
                    .flat_map(|p| {
                        let scale = |v: u8, k: f64| {
                            if k == 1.0 {
                                v
                            } else {
                                (v as f64 * k).round().clamp(0.0, 255.0) as u8
                            }
                        };
                        [
                            scale(lut[p[2] as usize], opacity),
                            scale(lut[p[1] as usize], shadow),
                            scale(lut[p[0] as usize], opacity),
                            p[3],
                        ]
                    })
                    .collect::<Vec<u8>>()
            })
            .collect();
        Ok(self.add_texture(
            &key,
            FMT_RGBA8,
            chain[0].width,
            chain[0].height,
            data,
            chain.len() as u32,
        ))
    }

    /// Name/content heuristics when the cooker stripped the expression graph.
    fn fallback_material(&self, mc: &MaterialChain) -> Result<Option<Eval>, String> {
        for (name, (p, v)) in &mc.textures.0 {
            if texture_param_name(name) {
                return Ok(Some(Eval::Tex(p.clone(), *v)));
            }
        }
        let mut textures: Vec<Ref> = mc.textures.0.iter().map(|(_, t)| t.clone()).collect();
        for link in &mc.chain {
            let p = &link.package;
            let e = p.export(link.index);
            let (_, start) = p.read_object(link.index)?;
            let mut off = start;
            while off + 3 < e.offset + e.size {
                let v = int_at(&p.data, off);
                if v != 0
                    && -(p.imports.len() as i32) <= v
                    && v <= p.exports.len() as i32
                    && class_name(p, v) == "Texture2D"
                {
                    textures.push((p.clone(), v));
                }
                off += 4;
            }
        }
        let stem = material_stem(mc.chain[0].package.object_name(mc.chain[0].index));
        let score = |t: &Ref| {
            let name = t.0.object_name(t.1);
            let base = strip_prefix_ci(name, "T_").to_lowercase();
            (base != stem, !base.contains(&stem) && !stem.contains(&base))
        };
        let mut sorted = textures.clone();
        sorted.sort_by_key(|t| score(t));
        for (tp, tv) in sorted {
            let name = tp.object_name(tv);
            let lower = name.to_lowercase();
            if aux_suffix(name)
                || ["reflect", "nomal", "normal", "mask", "noise", "sky_ps"]
                    .iter()
                    .any(|w| lower.contains(w))
            {
                continue;
            }
            if !self.texture_looks_like_normal_map(&tp, tv)? {
                return Ok(Some(Eval::Tex(tp, tv)));
            }
        }
        if mc.vectors.contains("zenith") && mc.vectors.contains("horizon") {
            let clouds = textures
                .iter()
                .find(|(tp, tv)| tp.object_name(*tv).to_lowercase().contains("sky_ps"))
                .cloned();
            let z = mc.vectors.get("zenith").unwrap();
            let h = mc.vectors.get("horizon").unwrap();
            return Ok(Some(Eval::Gradient(
                [z[0], z[1], z[2]],
                [h[0], h[1], h[2]],
                clouds,
            )));
        }
        for (name, v) in &mc.vectors.0 {
            let lower = name.to_lowercase();
            if !v.is_empty()
                && ["color", "colour", "diffuse", "base"]
                    .iter()
                    .any(|w| lower.contains(w))
                && !lower.contains("fog")
            {
                return Ok(Some(Eval::Color([v[0], v[1], v[2]])));
            }
        }
        Ok(None)
    }

    /// The DominantDirectionalLight of a level package (PlayerStarts are not needed by the ported callers).
    pub fn sun(&self, package: &Package) -> Result<Option<Sun>, String> {
        for (offset, e) in package.exports.iter().enumerate() {
            if package.class_of(e) != "DominantDirectionalLight" {
                continue;
            }
            let (props, _) = package.read_object(offset as i32 + 1)?;
            let comp = package.export(object_value(&props, "LightComponent"));
            let tags = scan_tags(package, comp);
            let guid = (comp.offset..(comp.offset + comp.size).saturating_sub(48)).find_map(|o| {
                let mut r = Reader::new(&package.data, o);
                let (Ok(a), Ok(b)) = (r.u64(), r.u64()) else {
                    return None;
                };
                let names = package.names.len() as u64;
                (a & 0xFFFF_FFFF < names
                    && b & 0xFFFF_FFFF < names
                    && package.fname(a) == "LightGuid"
                    && package.fname(b) == "StructProperty"
                    && int_at(&package.data, o + 16) == 16)
                    .then(|| package.data[o + 32..o + 48].try_into().unwrap())
            });
            let bgra = tags
                .get("LightColor")
                .cloned()
                .unwrap_or(vec![255, 255, 255, 0]);
            let rgb = [bgra[2], bgra[1], bgra[0]].map(|c| (c as f32 / 255.0).powf(2.2));
            let rotation = fixed_value(&props, "Rotation").unwrap_or(vec![0.0; 3]);
            let forward = rotation_matrix(&rotation)[0];
            let length =
                (forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2])
                    .sqrt();
            let brightness = tags
                .get("Brightness")
                .map(|b| f32::from_le_bytes(b[..4].try_into().unwrap()) as f64)
                .unwrap_or(1.0);
            return Ok(Some(Sun {
                rgb,
                brightness,
                to_light: forward.map(|c| -c / length),
                guid,
            }));
        }
        Ok(None)
    }
}

/// {name: raw value bytes} for Float/Struct(Color) property tags found anywhere in an export.
fn scan_tags(package: &Package, e: &crate::ue3::package::Export) -> HashMap<String, Vec<u8>> {
    let mut out = HashMap::new();
    let data = &package.data;
    let names = package.names.len() as u64;
    let end = (e.offset + e.size).saturating_sub(24);
    for o in e.offset..end {
        let mut r = Reader::new(data, o);
        let (Ok(a), Ok(b)) = (r.u64(), r.u64()) else {
            continue;
        };
        if a & 0xFFFF_FFFF >= names || b & 0xFFFF_FFFF >= names {
            continue;
        }
        let name = package.fname(a);
        let kind = package.fname(b);
        let size = int_at(data, o + 16);
        if kind == "FloatProperty" && size == 4 {
            out.entry(name)
                .or_insert_with(|| data[o + 24..o + 28].to_vec());
        } else if kind == "StructProperty" && size == 4 {
            out.entry(name)
                .or_insert_with(|| data[o + 32..o + 36].to_vec());
        }
    }
    out
}

/// Python round(x, digits) for cache keys.
pub fn py_round(x: f64, digits: i32) -> String {
    format!("{:.*}", digits as usize, x)
}

fn strip_prefix_ci<'a>(s: &'a str, prefix: &str) -> &'a str {
    if s.len() >= prefix.len() && s[..prefix.len()].eq_ignore_ascii_case(prefix) {
        &s[prefix.len()..]
    } else {
        s
    }
}

/// `(base|diffuse|albedo|basecolor|color|tex)\d*` as a case-insensitive full match.
fn texture_param_name(name: &str) -> bool {
    let lower = name.to_lowercase();
    let head = lower.trim_end_matches(|c: char| c.is_ascii_digit());
    ["base", "diffuse", "albedo", "basecolor", "color", "tex"].contains(&head)
}

/// `_(N|E|M|S|R|Mask|Spec|Emissive|Normal|Height|H)\d*$`, case-insensitive.
fn aux_suffix(name: &str) -> bool {
    let lower = name.to_lowercase();
    let head = lower.trim_end_matches(|c: char| c.is_ascii_digit());
    [
        "n", "e", "m", "s", "r", "mask", "spec", "emissive", "normal", "height", "h",
    ]
    .iter()
    .any(|s| head.ends_with(&format!("_{s}")))
}

/// re.sub(r'^(M|MI|Mat)_|_(INST|MIC|Mat)\d*$', '', name, flags=re.I).lower()
fn material_stem(name: &str) -> String {
    let mut s = name;
    for prefix in ["M_", "MI_", "Mat_"] {
        if s.len() >= prefix.len() && s[..prefix.len()].eq_ignore_ascii_case(prefix) {
            s = &s[prefix.len()..];
            break;
        }
    }
    let lower = s.to_lowercase();
    let head = lower.trim_end_matches(|c: char| c.is_ascii_digit());
    for suffix in ["_inst", "_mic", "_mat"] {
        if let Some(stem) = head.strip_suffix(suffix) {
            return stem.to_owned();
        }
    }
    lower
}
