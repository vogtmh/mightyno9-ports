//! Stages lit only by movable lights (the Power Plant: no lightmaps in its packages, the whole stage is lit by
//! Map06_Lights' point / spot / sky lights). The lighting is baked into generated lightmap atlases: a "lights on"
//! atlas and, for scenery near an MN9MapLightsVolume, a "lights off" twin right after it (src/map_lights.h swaps
//! them while the area's lights are out).

use std::collections::HashMap;

use super::extra::{links_of, string_value, truthy};
use super::*;
use crate::export::exporter::{fixed_value, int_array, object_value, rotation_matrix};
use crate::ue3::package::props_struct;

pub(super) const DYNAMIC_LIT: [&str; 1] = ["Map06_EGP_Persistent00"];

/// World units per baked texel.
const TEXEL: f64 = 48.0;
const CHART_MAX: usize = 256;
/// Flat charts take neighbours facing within ~35 degrees.
const CHART_COS: f64 = 0.82;
const ATLAS_MAX: usize = 1024;
/// Atlas pages are filled band by band along the stage (bands of this many batching cells).
const BAND_CELLS: f64 = 4.0;
/// Scenery this far from a lights volume still goes dark with it (the camera sees past the volume).
const VOLUME_MARGIN: f64 = 2400.0;
const AREA_LAST: u32 = 4;
/// Default__MN9MapLightsVolume.
const TIME_ON: f64 = 3.0;
const TIME_OFF: f64 = 4.0;
const TINT_STEPS: [f64; 7] = [1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0];
/// The side view's eye direction tilt (camera slightly above floors, below ceilings).
const EYE_TILT: f64 = 0.15;
/// Point and spot lights at their authored brightness: matched against the live original (2026-10-23, Power Plant
/// stair room y5645 and the level start); the earlier 0.4 came from a video still and left the stage ~3x too dark.
const LIGHT_GAIN: f64 = 1.0;
/// Height fog colour = lerp(opposite light, light inscattering, this): EGP has no directional light to aim the
/// inscattering lobe; fitted to the live original's blackout fill (8..10, 12..14, 13..16 in sRGB).
pub(super) const FOG_INSCATTERING_WEIGHT: f64 = 0.093;
/// Where the dominant light shines away from the side camera (view +X) the inscattering lobe is 0: the Oil
/// Platform's sun points (0.96, 0.13, -0.26), and its live fog colour equals OppositeLightColor * brightness.
pub(super) const FOG_OPPOSITE_ONLY: f64 = 0.0;

/// Point-light specular of base materials whose compiled TLightPixelShader adds 10 * diffuse * saturate(R.L)
/// (power 1, not masked by N.L): grazing reflections of the lights behind the walkway.
pub(super) fn specular_strength(base_material: &str) -> Option<f64> {
    matches!(base_material, "M_EGP_A_Floor00" | "M_EGP_A_Ceiling03").then_some(10.0)
}

pub(super) struct BakeLight {
    pos: [f64; 3],
    dir: [f64; 3],
    radius: f64,
    falloff: f64,
    cos_outer: f64,
    inv_cone: f64,
    rgb: [f64; 3],
    sky: bool,
    spot: bool,
    /// Light areas whose "lights off" Matinee switches it off.
    areas: u32,
}

pub(super) struct LightVolume {
    area: u32,
    time_on: f64,
    time_off: f64,
    /// y0, z0, y1, z1
    bounds: [f64; 4],
}

/// Triangles sharing one region of an atlas block (rasterized and gutter-filled together).
struct Rect {
    x: usize,
    y: usize,
    w: usize,
    h: usize,
    tris: Vec<[i64; 3]>,
}

/// One record's texels in an atlas: block texel coordinates per vertex.
struct Block {
    record: usize,
    w: usize,
    h: usize,
    coords: Vec<[f64; 2]>,
    rects: Vec<Rect>,
    lo: [f64; 3],
    hi: [f64; 3],
    /// (atlas page, x, y)
    at: (usize, usize, usize),
}

fn lit_triangles(rec: &Record) -> Vec<[i64; 3]> {
    let mut seen = std::collections::HashSet::new();
    rec.sections
        .iter()
        .filter(|s| s.tint.is_none())
        .flat_map(|s| s.tris.iter().copied())
        .filter(|t| seen.insert(*t))
        .collect()
}

/// Shelf packing in the given order; items are (id, w, h). Returns (page, x, y) per item and each page's height.
fn shelf_pack(
    items: &[(usize, usize, usize)],
    width: usize,
    max_h: usize,
) -> (Vec<(usize, usize, usize)>, Vec<usize>) {
    let (mut x, mut y, mut shelf) = (0, 0, 0);
    let mut pages = vec![0usize];
    let mut out = Vec::with_capacity(items.len());
    for &(_, w, h) in items {
        if x + w > width {
            x = 0;
            y += shelf;
            shelf = 0;
        }
        if y + h > max_h {
            pages.push(0);
            x = 0;
            y = 0;
            shelf = 0;
        }
        let page = pages.len() - 1;
        out.push((page, x, y));
        x += w;
        shelf = shelf.max(h);
        pages[page] = pages[page].max(y + h);
    }
    (out, pages)
}

/// The power-of-two width (64 .. ATLAS_MAX) whose packing needs the fewest atlas texels.
fn best_width(items: &[(usize, usize, usize)]) -> usize {
    let widest = items.iter().map(|i| i.1).max().unwrap_or(4);
    let mut best = (usize::MAX, ATLAS_MAX);
    let mut width = pot(widest).max(64);
    while width <= ATLAS_MAX {
        let (_, pages) = shelf_pack(items, width, ATLAS_MAX);
        let cost: usize = pages.iter().map(|&h| width * pot(h).max(4)).sum();
        if cost < best.0 {
            best = (cost, width);
        }
        width *= 2;
    }
    best.1
}

fn interpolate(n: &[[f64; 3]; 3], bw: [f64; 3]) -> [f64; 3] {
    let cw = bw.map(|b| b.clamp(0.0, 1.0));
    normalize(std::array::from_fn(|k| {
        cw[0] * n[0][k] + cw[1] * n[1][k] + cw[2] * n[2][k]
    }))
}

/// Grows a rect's rasterized texels into the rest of it (gutters for bilinear filtering and mips).
fn dilate_rect(
    layer: &mut [[f64; 3]],
    w: usize,
    origin: (usize, usize),
    size: (usize, usize),
    filled: &[bool],
) {
    let ((ox, oy), (rw, rh)) = (origin, size);
    let mut done = filled.to_vec();
    if !done.iter().any(|&d| d) {
        return;
    }
    loop {
        let mut grow = Vec::new();
        for ty in 0..rh {
            for tx in 0..rw {
                if done[ty * rw + tx] {
                    continue;
                }
                let mut acc = [0.0; 3];
                let mut n = 0.0;
                for (dx, dy) in [(-1i64, 0i64), (1, 0), (0, -1), (0, 1)] {
                    let (sx, sy) = (tx as i64 + dx, ty as i64 + dy);
                    if sx < 0
                        || sy < 0
                        || sx >= rw as i64
                        || sy >= rh as i64
                        || !done[sy as usize * rw + sx as usize]
                    {
                        continue;
                    }
                    let v = layer[(oy + sy as usize) * w + ox + sx as usize];
                    for k in 0..3 {
                        acc[k] += v[k];
                    }
                    n += 1.0;
                }
                if n > 0.0 {
                    grow.push((ty * rw + tx, acc.map(|a| a / n)));
                }
            }
        }
        if grow.is_empty() {
            return;
        }
        for (i, v) in grow {
            done[i] = true;
            layer[(oy + i / rw) * w + ox + i % rw] = v;
        }
    }
}

/// Groups edge-connected triangles facing within CHART_ANGLE of the first one into flat charts no larger than
/// CHART_MAX texels: (triangles, plane axes).
fn flat_charts(pos: &[[f32; 3]], tris: &[[i64; 3]]) -> Vec<(Vec<usize>, [[f64; 3]; 2])> {
    let key = |v: i64| pos[v as usize].map(|c| (c as f64 * 16.0).round() as i64);
    let mut edges: HashMap<([i64; 3], [i64; 3]), Vec<usize>> = HashMap::new();
    let mut normals = Vec::with_capacity(tris.len());
    let mut areas = Vec::with_capacity(tris.len());
    for (i, t) in tris.iter().enumerate() {
        let q = t.map(|v| pos[v as usize].map(|c| c as f64));
        let c = cross3(sub(q[1], q[0]), sub(q[2], q[0]));
        areas.push(dot(c, c).sqrt());
        normals.push(normalize(c));
        for k in 0..3 {
            let (a, b) = (key(t[k]), key(t[(k + 1) % 3]));
            edges
                .entry(if a < b { (a, b) } else { (b, a) })
                .or_default()
                .push(i);
        }
    }
    let mut order: Vec<usize> = (0..tris.len()).collect();
    order.sort_by(|&a, &b| areas[b].total_cmp(&areas[a]));
    let mut chart_of = vec![usize::MAX; tris.len()];
    let mut out = Vec::new();
    let limit = (CHART_MAX - 2) as f64 * TEXEL;
    for seed in order {
        if chart_of[seed] != usize::MAX {
            continue;
        }
        let n = normals[seed];
        let u = normalize(cross3(
            n,
            if n[2].abs() < 0.9 {
                [0.0, 0.0, 1.0]
            } else {
                [1.0, 0.0, 0.0]
            },
        ));
        let v = cross3(n, u);
        let mut lo = [f64::MAX; 2];
        let mut hi = [f64::MIN; 2];
        let fits = |t: usize, lo: &mut [f64; 2], hi: &mut [f64; 2]| {
            let (mut l, mut h) = (*lo, *hi);
            for &vi in &tris[t] {
                let p = pos[vi as usize].map(|c| c as f64);
                let f = [dot(p, u), dot(p, v)];
                for k in 0..2 {
                    l[k] = l[k].min(f[k]);
                    h[k] = h[k].max(f[k]);
                }
            }
            if h[0] - l[0] > limit || h[1] - l[1] > limit {
                return false;
            }
            (*lo, *hi) = (l, h);
            true
        };
        fits(seed, &mut lo, &mut hi);
        let chart = out.len();
        chart_of[seed] = chart;
        let mut members = vec![seed];
        let mut next = 0;
        while next < members.len() {
            let t = members[next];
            next += 1;
            for k in 0..3 {
                let (a, b) = (key(tris[t][k]), key(tris[t][(k + 1) % 3]));
                for &o in &edges[&if a < b { (a, b) } else { (b, a) }] {
                    if chart_of[o] != usize::MAX
                        || dot(normals[o], n) < CHART_COS
                        || !fits(o, &mut lo, &mut hi)
                    {
                        continue;
                    }
                    chart_of[o] = chart;
                    members.push(o);
                }
            }
        }
        out.push((members, [u, v]));
    }
    out
}

fn sub(a: [f64; 3], b: [f64; 3]) -> [f64; 3] {
    [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
}

fn dot(a: [f64; 3], b: [f64; 3]) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

fn cross3(a: [f64; 3], b: [f64; 3]) -> [f64; 3] {
    [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]
}

fn normalize(v: [f64; 3]) -> [f64; 3] {
    let l = dot(v, v).sqrt();
    if l > 1e-12 {
        v.map(|c| c / l)
    } else {
        [0.0, 0.0, 1.0]
    }
}

fn round4(v: usize) -> usize {
    v.div_ceil(4) * 4
}

fn pot(v: usize) -> usize {
    v.max(1).next_power_of_two()
}

/// Barycentric weights of p in the 2D triangle t (None when degenerate).
fn barycentric(t: &[[f64; 2]; 3], p: [f64; 2]) -> Option<[f64; 3]> {
    let d = (t[1][1] - t[2][1]) * (t[0][0] - t[2][0]) + (t[2][0] - t[1][0]) * (t[0][1] - t[2][1]);
    if d.abs() < 1e-12 {
        return None;
    }
    let a = ((t[1][1] - t[2][1]) * (p[0] - t[2][0]) + (t[2][0] - t[1][0]) * (p[1] - t[2][1])) / d;
    let b = ((t[2][1] - t[0][1]) * (p[0] - t[2][0]) + (t[0][0] - t[2][0]) * (p[1] - t[2][1])) / d;
    Some([a, b, 1.0 - a - b])
}

fn shade(lights: &[&BakeLight], p: [f64; 3], n: [f64; 3], exclude: u32, specular: f64) -> [f64; 3] {
    let mut c = [0.0; 3];
    // Camera in front of the stage (-x): the eye vector mirrored about the normal.
    let eye = normalize([-1.0, 0.0, EYE_TILT * n[2]]);
    let e_n = dot(eye, n);
    let reflected: [f64; 3] = std::array::from_fn(|k| 2.0 * e_n * n[k] - eye[k]);
    for l in lights {
        if l.areas & exclude != 0 {
            continue;
        }
        let w = if l.sky {
            // UE3 sky light: upper colour * ((1 + N.z) / 2)^2 (LowerBrightness 0).
            (0.5 + 0.5 * n[2]).powi(2)
        } else {
            let d = sub(l.pos, p);
            let d2 = dot(d, d);
            let r2 = l.radius * l.radius;
            if d2 >= r2 {
                continue;
            }
            let dist = d2.sqrt().max(1e-3);
            let to_light = d.map(|c| c / dist);
            let mut w = LIGHT_GAIN
                * (1.0 - d2 / r2).powf(l.falloff)
                * (dot(n, to_light).max(0.0) + specular * dot(reflected, to_light).max(0.0));
            if l.spot {
                let s = ((-dot(to_light, l.dir) - l.cos_outer) * l.inv_cone).clamp(0.0, 1.0);
                w *= s * s;
            }
            w
        };
        for k in 0..3 {
            c[k] += l.rgb[k] * w;
        }
    }
    c
}

impl Level {
    /// Lights, their Kismet light areas and the MN9MapLightsVolumes.
    pub(super) fn dynamic_light_setup(&mut self, levels: &[String]) -> Result<(), String> {
        let groups = self.light_groups(levels)?;
        self.dyn_lights.clear();
        for actor in self.ex.actors(
            levels,
            &[
                "PointLightMovable",
                "SpotLightMovable",
                "SkyLightToggleable",
            ],
        )? {
            let pkg = actor.package.clone();
            let comp = object_value(&actor.props, "LightComponent");
            if comp <= 0 {
                continue;
            }
            let ce = pkg.export(comp).clone();
            let own = pkg.read_object(comp)?.0;
            if let Some(channels) = own
                .raw("LightingChannels")
                .and_then(|raw| props_struct(&pkg.names, raw).ok())
            {
                if matches!(channels.get("Static"), Some(Value::Bool(false))) {
                    continue;
                }
            }
            let mut c = Props::default();
            let mut sources = vec![own];
            if ce.archetype != 0 {
                let full = pkg.full_path(ce.archetype);
                let arch = full
                    .split_once('.')
                    .map_or(full.clone(), |(_, r)| r.to_owned());
                sources.extend(self.engine_defaults(&arch)?);
            }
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
            let key = (pkg.name().to_owned(), actor.index);
            let (areas, brightness) = groups.get(&key).copied().unwrap_or((0, None));
            let bgra = fixed_value(&c, "LightColor").unwrap_or(vec![255.0; 4]);
            let brightness = brightness.unwrap_or(c.number("Brightness").unwrap_or(1.0));
            let rgb = [bgra[2], bgra[1], bgra[0]].map(|v| (v / 255.0).powf(2.2) * brightness);
            let sky = actor.class == "SkyLightToggleable";
            let spot = actor.class == "SpotLightMovable";
            let location = fixed_value(&actor.props, "Location").unwrap_or(vec![0.0; 3]);
            // Unrotated spot lights keep the class default (Default__SpotLight points down).
            let mut rotation = fixed_value(&actor.props, "Rotation");
            if rotation.is_none() {
                for d in self.engine_defaults(&format!("Default__{}", actor.class))? {
                    if let Some(r) = fixed_value(&d, "Rotation") {
                        rotation = Some(r);
                        break;
                    }
                }
            }
            let outer = c
                .number("OuterConeAngle")
                .unwrap_or(44.0)
                .clamp(0.001, 89.0)
                .to_radians();
            let inner = c
                .number("InnerConeAngle")
                .unwrap_or(0.0)
                .max(0.0)
                .to_radians()
                .min(outer - 1e-4);
            self.dyn_lights.push(BakeLight {
                pos: [location[0], location[1], location[2]],
                dir: normalize(rotation_matrix(&rotation.unwrap_or(vec![0.0; 3]))[0]),
                radius: c.number("Radius").unwrap_or(1024.0),
                falloff: c.number("FalloffExponent").unwrap_or(2.0),
                cos_outer: outer.cos(),
                inv_cone: 1.0 / (inner.cos() - outer.cos()).max(1e-6),
                rgb,
                sky,
                spot,
                // The sky light is in every area's Matinee.
                areas: if sky && areas == 0 { u32::MAX } else { areas },
            });
        }
        self.light_volumes.clear();
        for actor in self.ex.actors(levels, &["MN9MapLightsVolume"])? {
            let props = &actor.props;
            let area = string_value(props, "AreaId")
                .and_then(|s| s.rsplit('_').next().and_then(|d| d.parse::<u32>().ok()))
                .map_or(0, |n| n.saturating_sub(1));
            let Some((center, half)) = self.ex.brush_box(&actor.package, props)? else {
                continue;
            };
            self.light_volumes.push(LightVolume {
                area,
                time_on: props.number("TimeOn").unwrap_or(TIME_ON),
                time_off: props.number("TimeOff").unwrap_or(TIME_OFF),
                bounds: [
                    center[1] - half[1],
                    center[2] - half[2],
                    center[1] + half[1],
                    center[2] + half[2],
                ],
            });
        }
        self.light_volumes
            .sort_by(|a, b| a.bounds[0].total_cmp(&b.bounds[0]));
        self.height_fog = self.height_fog_setup(levels, FOG_INSCATTERING_WEIGHT)?;
        Ok(())
    }

    /// The ExponentialHeightFog component's values (engine defaults where the cook omits them).
    pub(super) fn height_fog_setup(&self, levels: &[String], inscattering_weight: f64) -> Result<Option<[f64; 8]>, String> {
        for actor in self.ex.actors(levels, &["ExponentialHeightFog"])? {
            let pkg = actor.package.clone();
            let comp = object_value(&actor.props, "Component");
            if comp <= 0 {
                continue;
            }
            let mut c = pkg.read_object(comp)?.0;
            for d in self.engine_defaults("Default__ExponentialHeightFogComponent")? {
                for (k, v) in d.0 {
                    if c.get(&k).is_none() {
                        c.0.push((k, v));
                    }
                }
            }
            if c.get("bEnabled").is_some() && !truthy(&c, "bEnabled") {
                continue;
            }
            let colour = |name: &str, brightness: &str, default: f64| {
                let bgra = fixed_value(&c, name).unwrap_or(vec![255.0; 4]);
                let b = c.number(brightness).unwrap_or(default);
                [bgra[2], bgra[1], bgra[0]].map(|v| (v / 255.0).powf(2.2) * b)
            };
            let opposite = colour("OppositeLightColor", "OppositeLightBrightness", 0.2);
            let inscattering = colour("LightInscatteringColor", "LightInscatteringBrightness", 1.0);
            let rgb: [f64; 3] = std::array::from_fn(|k| {
                opposite[k] + (inscattering[k] - opposite[k]) * inscattering_weight
            });
            return Ok(Some([
                c.number("FogDensity").unwrap_or(0.02),
                c.number("FogHeightFalloff").unwrap_or(0.2),
                c.number("FogHeight").unwrap_or(0.0),
                c.number("FogMaxOpacity").unwrap_or(1.0),
                c.number("StartDistance").unwrap_or(0.0),
                rgb[0],
                rgb[1],
                rgb[2],
            ]));
        }
        Ok(None)
    }

    /// (package, light actor) -> (areas switching it off, Matinee brightness while on).
    fn light_groups(
        &self,
        levels: &[String],
    ) -> Result<HashMap<(String, i32), (u32, Option<f64>)>, String> {
        let mut out: HashMap<(String, i32), (u32, Option<f64>)> = HashMap::new();
        for actor in self.ex.actors(levels, &["SeqAct_Interp"])? {
            let pkg = actor.package.clone();
            // Events driving this Matinee forwards: a lights-off area or the level load.
            let mut area = None;
            let mut on_load = false;
            for (offset, e) in pkg.exports.iter().enumerate() {
                let class = pkg.class_of(e);
                let event_area = if let Some(name) = class.strip_prefix("MN9MapLightsOff_") {
                    Some(match name.strip_prefix("Area") {
                        Some(n) => {
                            n.parse::<u32>()
                                .map_err(|_| format!("light event {class}"))?
                                - 1
                        }
                        None => AREA_LAST,
                    })
                } else if class == "SeqEvent_LevelLoaded" {
                    None
                } else {
                    continue;
                };
                let props = pkg.read_object(offset as i32 + 1)?.0;
                let plays = links_of(&pkg, props.raw("OutputLinks")).iter().any(|out| {
                    links_of(&pkg, out.raw("Links")).iter().any(|l| {
                        object_value(l, "LinkedOp") == actor.index
                            && l.number("InputLinkIdx").unwrap_or(0.0) == 0.0
                    })
                });
                if plays {
                    match event_area {
                        Some(a) => area = Some(a),
                        None => on_load = true,
                    }
                }
            }
            if area.is_none() && !on_load {
                continue;
            }
            let mut links: Vec<(String, Vec<i32>)> = Vec::new();
            for el in links_of(&pkg, actor.props.raw("VariableLinks")) {
                let desc = string_value(&el, "LinkDesc").unwrap_or_default();
                links.push((
                    desc,
                    el.raw("LinkedVariables").map(int_array).unwrap_or_default(),
                ));
            }
            let link = |name: &str| {
                links
                    .iter()
                    .find(|(d, _)| d == name)
                    .map(|(_, v)| v.clone())
                    .unwrap_or_default()
            };
            let Some(&data) = link("Data").first() else {
                continue;
            };
            let data = pkg.read_object(data)?.0;
            for g in int_array(data.raw("InterpGroups").unwrap_or(&[])) {
                let group = pkg.read_object(g)?.0;
                let mut keys: Vec<(f64, f64)> = Vec::new();
                for t in int_array(group.raw("InterpTracks").unwrap_or(&[])) {
                    if pkg.class_of(pkg.export(t)) != "InterpTrackFloatProp" {
                        continue;
                    }
                    let track = pkg.read_object(t)?.0;
                    let title = string_value(&track, "PropertyName")
                        .or_else(|| string_value(&track, "TrackTitle"));
                    if title.as_deref() != Some("Brightness") {
                        continue;
                    }
                    let Some(raw) = track.raw("FloatTrack") else {
                        continue;
                    };
                    keys = links_of(&pkg, props_struct(&pkg.names, raw)?.raw("Points"))
                        .iter()
                        .map(|k| {
                            (
                                k.number("InVal").unwrap_or(0.0),
                                k.number("OutVal").unwrap_or(0.0),
                            )
                        })
                        .collect();
                }
                if keys.is_empty() {
                    continue;
                }
                let mut members = Vec::new();
                for v in link(&string_value(&group, "GroupName").unwrap_or_default()) {
                    let var = pkg.read_object(v)?.0;
                    let obj = object_value(&var, "ObjValue");
                    if obj > 0 {
                        members.push(obj);
                    } else if let Some(name) = string_value(&var, "FindVarName") {
                        for (offset, e) in pkg.exports.iter().enumerate() {
                            if pkg.class_of(e) != "SeqVar_Object" {
                                continue;
                            }
                            let named = pkg.read_object(offset as i32 + 1)?.0;
                            if string_value(&named, "VarName").as_deref() == Some(name.as_str()) {
                                let obj = object_value(&named, "ObjValue");
                                if obj > 0 {
                                    members.push(obj);
                                }
                            }
                        }
                    }
                }
                for obj in members {
                    let slot = out.entry((pkg.name().to_owned(), obj)).or_insert((0, None));
                    if let Some(a) = area {
                        // Lights on = the Matinee reversed to its start.
                        slot.0 |= 1 << a;
                        slot.1 = Some(keys[0].1);
                    } else if on_load {
                        slot.1 = Some(keys[keys.len() - 1].1);
                    }
                }
            }
        }
        Ok(out)
    }

    /// The light area whose volume (with margin) is nearest to the bounds; else AREA_LAST within reach of its lights
    /// (MN9MapLightsOff_Last: the last corridor and Dynatron's room, switched by the boss, no volume); -1 = none.
    fn record_area(&self, lights: &[BakeLight], lo: [f64; 3], hi: [f64; 3]) -> i32 {
        let gap = |a0: f64, a1: f64, b0: f64, b1: f64| (b0 - a1).max(a0 - b1).max(0.0);
        let mut best = (VOLUME_MARGIN, -1);
        for v in &self.light_volumes {
            let d = gap(lo[1], hi[1], v.bounds[0], v.bounds[2]).max(gap(
                lo[2],
                hi[2],
                v.bounds[1],
                v.bounds[3],
            ));
            if d <= best.0 && (best.1 < 0 || d < best.0) {
                best = (d, v.area as i32);
            }
        }
        if best.1 < 0
            && lights.iter().any(|l| {
                !l.sky
                    && l.areas & 1 << AREA_LAST != 0
                    && gap(lo[1], hi[1], l.pos[1], l.pos[1])
                        .max(gap(lo[2], hi[2], l.pos[2], l.pos[2]))
                        <= l.radius
            })
        {
            return AREA_LAST as i32;
        }
        best.1
    }

    /// Gives every chart its own copies of its vertices (charts need their own UVs); old -> new triangle.
    fn split_triangles(
        rec: &mut Record,
        chart_of: &HashMap<[i64; 3], usize>,
    ) -> HashMap<[i64; 3], [i64; 3]> {
        let mut map: HashMap<[i64; 3], [i64; 3]> = HashMap::new();
        let mut copies: HashMap<(i64, usize), i64> = HashMap::new();
        let mut pos = Vec::new();
        let mut uv0 = Vec::new();
        let mut uv1 = Vec::new();
        let mut normals = Vec::new();
        let mut glow = Vec::new();
        let old_normals = rec.normals.take().unwrap_or_default();
        for s in 0..rec.sections.len() {
            for t in 0..rec.sections[s].tris.len() {
                let tri = rec.sections[s].tris[t];
                let chart = chart_of.get(&tri).copied().unwrap_or(usize::MAX);
                let new = *map.entry(tri).or_insert_with(|| {
                    tri.map(|v| {
                        *copies.entry((v, chart)).or_insert_with(|| {
                            let v = v as usize;
                            pos.push(rec.pos[v]);
                            uv0.push(rec.uv0[v]);
                            uv1.push(rec.uv1[v]);
                            normals.push(old_normals.get(v).copied().unwrap_or([0.0, 0.0, 1.0]));
                            if let Some(g) = &rec.uv0_glow {
                                glow.push(g[v]);
                            }
                            pos.len() as i64 - 1
                        })
                    })
                });
                rec.sections[s].tris[t] = new;
            }
        }
        rec.pos = pos;
        rec.uv0 = uv0;
        rec.uv1 = uv1;
        rec.normals = Some(normals);
        if rec.uv0_glow.is_some() {
            rec.uv0_glow = Some(glow);
        }
        rec.lm_uv = None;
        map
    }

    /// Lays out a record's lit triangles in flat charts (authored lightmap UVs share texels between islands).
    fn layout_block(rec: &mut Record) -> Option<(usize, usize, Vec<[f64; 2]>, Vec<Rect>)> {
        let tris = lit_triangles(rec);
        let charts = flat_charts(&rec.pos, &tris);
        let chart_of: HashMap<[i64; 3], usize> = charts
            .iter()
            .enumerate()
            .flat_map(|(c, (members, _))| members.iter().map(|&t| (tris[t], c)).collect::<Vec<_>>())
            .collect();
        let map = Self::split_triangles(rec, &chart_of);
        let mut coords = vec![[0.0f64; 2]; rec.pos.len()];
        let mut rects = Vec::new();
        for (members, [u, v]) in charts {
            let new: Vec<[i64; 3]> = members.iter().map(|&t| map[&tris[t]]).collect();
            let flat = |vi: i64| {
                let p = rec.pos[vi as usize].map(|c| c as f64);
                [dot(p, u) / TEXEL, dot(p, v) / TEXEL]
            };
            let mut lo = [f64::MAX; 2];
            let mut hi = [f64::MIN; 2];
            for t in &new {
                for &vi in t {
                    let f = flat(vi);
                    for k in 0..2 {
                        lo[k] = lo[k].min(f[k]);
                        hi[k] = hi[k].max(f[k]);
                    }
                }
            }
            for t in &new {
                for &vi in t {
                    let f = flat(vi);
                    coords[vi as usize] = [f[0] - lo[0] + 1.0, f[1] - lo[1] + 1.0];
                }
            }
            let size = [0, 1].map(|k| ((hi[k] - lo[k]).ceil() as usize + 2).min(CHART_MAX));
            rects.push(Rect {
                x: 0,
                y: 0,
                w: size[0],
                h: size[1],
                tris: new,
            });
        }
        rects.sort_by_key(|r| (std::cmp::Reverse(r.h), std::cmp::Reverse(r.w)));
        let items: Vec<(usize, usize, usize)> = rects
            .iter()
            .enumerate()
            .map(|(i, r)| (i, r.w, r.h))
            .collect();
        let total: usize = items.iter().map(|i| i.1 * i.2).sum();
        let widest = items.iter().map(|i| i.1).max().unwrap_or(4);
        let width = round4(((total as f64 * 1.15).sqrt().ceil() as usize).max(widest));
        let (places, pages) = shelf_pack(&items, width, usize::MAX);
        if width > ATLAS_MAX || pages[0] > ATLAS_MAX {
            return None;
        }
        for (r, (_, x, y)) in rects.iter_mut().zip(places) {
            r.x = x;
            r.y = y;
            let mut verts: Vec<i64> = r.tris.iter().flatten().copied().collect();
            verts.sort_unstable();
            verts.dedup();
            for vi in verts {
                coords[vi as usize][0] += x as f64;
                coords[vi as usize][1] += y as f64;
            }
        }
        Some((width, round4(pages[0]), coords, rects))
    }

    pub(super) fn bake_dynamic_lights(&mut self, records: &mut [Record]) {
        let lights = std::mem::take(&mut self.dyn_lights);
        let mut blocks: Vec<Block> = Vec::new();
        // Light area -> blocks; atlases ignore cells (batches still split by cell), pages follow the stage.
        let mut groups: Vec<(i32, Vec<usize>)> = Vec::new();
        for (ri, rec) in records.iter_mut().enumerate() {
            if rec.sections.iter().all(|s| s.tint.is_some()) || rec.normals.is_none() {
                continue;
            }
            let mut lo = [f64::MAX; 3];
            let mut hi = [f64::MIN; 3];
            for p in &rec.pos {
                for k in 0..3 {
                    lo[k] = lo[k].min(p[k] as f64);
                    hi[k] = hi[k].max(p[k] as f64);
                }
            }
            let area = self.record_area(&lights, lo, hi);
            let Some((w, h, coords, rects)) = Self::layout_block(rec) else {
                continue;
            };
            blocks.push(Block {
                record: ri,
                w,
                h,
                coords,
                rects,
                lo,
                hi,
                at: (0, 0, 0),
            });
            match groups.iter_mut().find(|(a, _)| *a == area) {
                Some(g) => g.1.push(blocks.len() - 1),
                None => groups.push((area, vec![blocks.len() - 1])),
            }
        }
        let cell = self.options.cell;
        for (area, mut ids) in groups {
            // Stage order, tallest first within a cell row: a page holds neighbouring scenery.
            ids.sort_by_key(|&b| {
                let y = ((blocks[b].lo[1] + blocks[b].hi[1]) / 2.0 / (cell * BAND_CELLS)).floor()
                    as i64;
                (
                    y,
                    std::cmp::Reverse(blocks[b].h),
                    std::cmp::Reverse(blocks[b].w),
                    b,
                )
            });
            let items: Vec<(usize, usize, usize)> =
                ids.iter().map(|&b| (b, blocks[b].w, blocks[b].h)).collect();
            let width = best_width(&items);
            let (places, pages) = shelf_pack(&items, width, ATLAS_MAX);
            for (item, &(page, x, y)) in items.iter().zip(&places) {
                blocks[item.0].at = (page, x, y);
            }
            for (page, &used) in pages.iter().enumerate() {
                let (w, h) = (width, pot(used).max(4));
                let mut layers = [vec![[0.0f64; 3]; w * h], vec![[0.0f64; 3]; w * h]];
                let exclude = if area >= 0 { 1u32 << area } else { 0 };
                let members: Vec<usize> = ids
                    .iter()
                    .copied()
                    .filter(|&b| blocks[b].at.0 == page)
                    .collect();
                for &b in &members {
                    let block = &blocks[b];
                    let rec = &records[block.record];
                    let near: Vec<&BakeLight> = lights
                        .iter()
                        .filter(|l| {
                            l.sky
                                || (0..3).all(|k| {
                                    l.pos[k] + l.radius >= block.lo[k]
                                        && l.pos[k] - l.radius <= block.hi[k]
                                })
                        })
                        .collect();
                    let normals = rec.normals.as_ref().unwrap();
                    let specular: HashMap<[i64; 3], f64> = rec
                        .specular
                        .iter()
                        .flat_map(|&(s, k)| rec.sections[s].tris.iter().map(move |&t| (t, k)))
                        .collect();
                    for r in &block.rects {
                        let (ox, oy) = (block.at.1 + r.x, block.at.2 + r.y);
                        let mut filled = vec![false; r.w * r.h];
                        for t in &r.tris {
                            let tp = t.map(|v| {
                                let c = block.coords[v as usize];
                                [c[0] - r.x as f64, c[1] - r.y as f64]
                            });
                            let q = t.map(|v| rec.pos[v as usize].map(|c| c as f64));
                            let n = t.map(|v| normals[v as usize]);
                            let range = |k: usize, size: usize| {
                                let lo = tp
                                    .iter()
                                    .map(|c| c[k])
                                    .fold(f64::MAX, f64::min)
                                    .floor()
                                    .max(0.0) as usize;
                                let hi = tp
                                    .iter()
                                    .map(|c| c[k])
                                    .fold(f64::MIN, f64::max)
                                    .ceil()
                                    .max(0.0) as usize;
                                lo..hi.min(size)
                            };
                            for ty in range(1, r.h) {
                                for tx in range(0, r.w) {
                                    let Some(bw) =
                                        barycentric(&tp, [tx as f64 + 0.5, ty as f64 + 0.5])
                                    else {
                                        continue;
                                    };
                                    if bw.iter().any(|&b| b < -0.02) {
                                        continue;
                                    }
                                    let cw = bw.map(|b| b.clamp(0.0, 1.0));
                                    let s = cw[0] + cw[1] + cw[2];
                                    let p = std::array::from_fn(|k| {
                                        (cw[0] * q[0][k] + cw[1] * q[1][k] + cw[2] * q[2][k]) / s
                                    });
                                    let nn = interpolate(&n, bw);
                                    let i = (oy + ty) * w + ox + tx;
                                    let k = specular.get(t).copied().unwrap_or(0.0);
                                    layers[0][i] = shade(&near, p, nn, 0, k);
                                    layers[1][i] = if area >= 0 {
                                        shade(&near, p, nn, exclude, k)
                                    } else {
                                        layers[0][i]
                                    };
                                    filled[ty * r.w + tx] = true;
                                }
                            }
                        }
                        for layer in &mut layers {
                            dilate_rect(layer, w, (ox, oy), (r.w, r.h), &filled);
                        }
                    }
                }
                for &b in &members {
                    let block = &blocks[b];
                    let (ox, oy) = (block.at.1 as f64, block.at.2 as f64);
                    let rec = &mut records[block.record];
                    for (uv, c) in rec.uv1.iter_mut().zip(&block.coords) {
                        *uv = [(ox + c[0]) / w as f64, (oy + c[1]) / h as f64];
                    }
                }
                let [on, off] = layers.map(|layer| {
                    layer
                        .iter()
                        .map(|c| c.map(|v| v.max(0.0).powf(1.0 / 2.2)))
                        .collect::<Vec<[f64; 3]>>()
                });
                let mut peaks: Vec<f64> = on
                    .iter()
                    .chain(&off)
                    .map(|c| c[0].max(c[1]).max(c[2]))
                    .collect();
                let peak = super::percentile99(&mut peaks);
                let tint = TINT_STEPS
                    .iter()
                    .copied()
                    .find(|&t| peak <= t)
                    .unwrap_or(3.0);
                let image = |layer: &[[f64; 3]]| Img3 {
                    w,
                    h,
                    data: layer
                        .iter()
                        .map(|c| {
                            // Over the range: keep the light's hue (a saturated green reflection stays green).
                            let over = (c[0].max(c[1]).max(c[2]) / tint).max(1.0);
                            c.map(|v| (v / (tint * over)).clamp(0.0, 1.0) as f32)
                        })
                        .collect(),
                };
                let name = format!("dynamic light {area} {page}");
                let on_img = image(&on);
                let id = self.ex.add_texture(
                    &format!("{name} on"),
                    FMT_DXT1,
                    w as u32,
                    h as u32,
                    encode_chain_dxt1(&on_img, &self.ex),
                    mip_count(w, h),
                );
                if area >= 0 {
                    let off_img = image(&off);
                    self.ex.add_texture(
                        &format!("{name} off"),
                        FMT_DXT1,
                        w as u32,
                        h as u32,
                        encode_chain_dxt1(&off_img, &self.ex),
                        mip_count(w, h),
                    );
                    self.lit_atlas_area.insert(id, area);
                }
                self.lightmap_pixels.insert(id, on_img);
                for &b in &members {
                    let rec = &mut records[blocks[b].record];
                    rec.lightmap = id;
                    rec.tint = [tint; 3];
                }
            }
        }
        self.dyn_lights = lights;
    }

}

/// MN9H: the stage's height fog (src/level.h LevelFog); version 2 = fog per batch distance (rays), 3 = rays with
/// the clear distance appended.
pub(super) fn height_fog_section(fog: [f64; 8], rays: bool, clear: Option<f64>) -> Vec<u8> {
    let mut out = b"MN9H".to_vec();
    let version: u32 = match (rays, clear) {
        (true, Some(_)) => 3,
        (true, None) => 2,
        _ => 1,
    };
    out.extend_from_slice(&version.to_le_bytes());
    out.extend_from_slice(&(if version == 3 { 36u32 } else { 32 }).to_le_bytes());
    for f in fog {
        out.extend_from_slice(&(f as f32).to_le_bytes());
    }
    if let (3, Some(c)) = (version, clear) {
        out.extend_from_slice(&(c as f32).to_le_bytes());
    }
    out
}

impl Level {
    /// MN9W: the lights volumes and each batch's light area (-1 = no "lights off" twin).
    pub(super) fn light_switch_section(&self, batch_areas: &[i32]) -> Vec<u8> {
        let mut body = Vec::new();
        body.extend_from_slice(&(self.light_volumes.len() as u32).to_le_bytes());
        body.extend_from_slice(&(batch_areas.len() as u32).to_le_bytes());
        for v in &self.light_volumes {
            body.extend_from_slice(&v.area.to_le_bytes());
            for f in [
                v.time_on,
                v.time_off,
                v.bounds[0],
                v.bounds[1],
                v.bounds[2],
                v.bounds[3],
            ] {
                body.extend_from_slice(&(f as f32).to_le_bytes());
            }
        }
        for &a in batch_areas {
            body.push(a as i8 as u8);
        }
        body.resize(body.len().div_ceil(4) * 4, 0);
        let mut out = b"MN9W".to_vec();
        out.extend_from_slice(&1u32.to_le_bytes());
        out.extend_from_slice(&(body.len() as u32).to_le_bytes());
        out.extend_from_slice(&body);
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn light(sky: bool, spot: bool, areas: u32) -> BakeLight {
        BakeLight {
            pos: [0.0, 0.0, 500.0],
            dir: [0.0, 0.0, -1.0],
            radius: 1024.0,
            falloff: 2.0,
            cos_outer: 80f64.to_radians().cos(),
            inv_cone: 1.0 / (1.0 - 80f64.to_radians().cos()),
            rgb: [0.3, 0.2, 0.2],
            sky,
            spot,
            areas,
        }
    }

    #[test]
    fn height_fog_section_layout() {
        let s = height_fog_section([0.02, 0.2, -4260.0, 1.0, 0.0, 0.05, 0.12, 0.15], false, None);
        assert_eq!(&s[..4], b"MN9H");
        assert_eq!(s.len(), 12 + 32);
        assert_eq!(u32::from_le_bytes(s[8..12].try_into().unwrap()), 32);
        assert_eq!(f32::from_le_bytes(s[20..24].try_into().unwrap()), -4260.0);
    }

    #[test]
    fn sky_lights_floors_most() {
        let sky = light(true, false, u32::MAX);
        let floor = shade(&[&sky], [0.0; 3], [0.0, 0.0, 1.0], 0, 0.0);
        let wall = shade(&[&sky], [0.0; 3], [-1.0, 0.0, 0.0], 0, 0.0);
        let ceiling = shade(&[&sky], [0.0; 3], [0.0, 0.0, -1.0], 0, 0.0);
        assert!((floor[0] - 0.3).abs() < 1e-9);
        assert!((wall[0] - 0.3 / 4.0).abs() < 1e-9);
        assert_eq!(ceiling, [0.0; 3]);
        // Every area's lights-off excludes the sky light.
        assert_eq!(
            shade(&[&sky], [0.0; 3], [0.0, 0.0, 1.0], 1 << 2, 0.0),
            [0.0; 3]
        );
    }

    #[test]
    fn specular_reflects_lights_behind_the_floor() {
        // An emergency light behind the walkway, a little below its top: no diffuse, a grazing reflection.
        let mut behind = light(false, false, 0);
        (behind.pos, behind.radius) = ([358.0, 0.0, -8.0], 512.0);
        let top = [0.0, 0.0, 1.0];
        assert_eq!(shade(&[&behind], [200.0, 0.0, 0.0], top, 0, 0.0), [0.0; 3]);
        let lit = shade(&[&behind], [200.0, 0.0, 0.0], top, 0, 10.0);
        assert!(lit[0] > LIGHT_GAIN * 0.3 * 10.0 * 0.8 * 0.85);
        // Faces looking at the camera reflect it, not the light behind them.
        let front = shade(&[&behind], [200.0, 0.0, -100.0], [-1.0, 0.0, 0.0], 0, 10.0);
        assert_eq!(front, [0.0; 3]);
        assert!(
            specular_strength("M_EGP_A_Floor00").is_some()
                && specular_strength("M_EGP_Wall00").is_none()
        );
    }

    #[test]
    fn spot_cone_and_radius() {
        let spot = light(false, true, 1);
        let below = shade(&[&spot], [0.0, 0.0, 0.0], [0.0, 0.0, 1.0], 0, 0.0);
        assert!(below[0] > LIGHT_GAIN * 0.1);
        // Outside the 80 degree cone (beside and above the light) and beyond the radius.
        assert_eq!(
            shade(&[&spot], [600.0, 0.0, 520.0], [-1.0, 0.0, 0.0], 0, 0.0),
            [0.0; 3]
        );
        assert_eq!(
            shade(&[&spot], [0.0, 0.0, -600.0], [0.0, 0.0, 1.0], 0, 0.0),
            [0.0; 3]
        );
        // Its own area's lights-off removes it, another area's keeps it.
        assert_eq!(shade(&[&spot], [0.0; 3], [0.0, 0.0, 1.0], 1, 0.0), [0.0; 3]);
        assert_eq!(shade(&[&spot], [0.0; 3], [0.0, 0.0, 1.0], 2, 0.0), below);
    }

    #[test]
    fn shelf_pack_keeps_items_apart() {
        let items: Vec<(usize, usize, usize)> = (0..40)
            .map(|i| (i, 4 + (i * 7) % 60, 4 + (i * 13) % 50))
            .collect();
        let (places, pages) = shelf_pack(&items, 128, 128);
        for (i, a) in items.iter().enumerate() {
            let pa = places[i];
            assert!(pa.1 + a.1 <= 128 && pa.2 + a.2 <= pages[pa.0]);
            for (j, b) in items.iter().enumerate().skip(i + 1) {
                let pb = places[j];
                let apart = pa.0 != pb.0
                    || pa.1 + a.1 <= pb.1
                    || pb.1 + b.1 <= pa.1
                    || pa.2 + a.2 <= pb.2
                    || pb.2 + b.2 <= pa.2;
                assert!(apart, "items {i} and {j} overlap");
            }
        }
    }

    #[test]
    fn flat_charts_merge_a_quad() {
        let pos = [
            [0.0, 0.0, 0.0],
            [0.0, 100.0, 0.0],
            [0.0, 100.0, 100.0],
            [0.0, 0.0, 100.0],
            [-80.0, 0.0, 100.0],
        ];
        // A flat quad plus a triangle folded 90 degrees along its top edge.
        let tris = [[0, 1, 2], [0, 2, 3], [3, 2, 4]];
        let charts = flat_charts(&pos, &tris);
        assert_eq!(charts.len(), 2);
        assert!(charts.iter().any(|(m, _)| m.len() == 2));
    }
}
