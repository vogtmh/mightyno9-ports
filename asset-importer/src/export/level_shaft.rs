//! The Prison's elevator shaft (Map08_CallStage06b: MN9ScrollMoveMesh walls, InterpActor_0 elevator). Their
//! DynamicLightEnvironments are disabled (bEnabled false) and their LightingChannels are Unnamed_1 only, so UE3 lights
//! them like any unlightmapped primitive: the base pass adds the sublevel's SkyLight_0 (compiled
//! TBasePassPixelShaderFNoLightMapPolicySkyLight: diffuse * (Upper * ((1 + N.z) / 2)^2 + Lower * ((1 - N.z) / 2)^2),
//! Upper = LightColor * Brightness, Lower = LowerColor * LowerBrightness) and the six PointLightMovables add
//! per-pixel passes (the runtime's dynamic lights, src/prison_visuals.h). The persistent WorldInfo grades the frame
//! with LT_Call_LUT (UE3 ColorLookupTable on the gamma-space colour). The sky term is constant per face normal, so
//! each normal bin gets a sky-lit texture, drawn unlit. The runtime grades the completed scene.

use std::collections::HashMap;

use super::*;
use crate::export::exporter::{BrushBox, FLAG_MASKED};
use crate::ue3::package::props_struct;

/// N.z steps of the sky term's bins.
const NZ_STEPS: f64 = 8.0;
/// Share of a texture's shaft area that keeps its N.z bin's own light.
const KEY_SHARE: f64 = 0.05;
/// Display-space light below which a face is treated as this dim (keeps the graded texel / tint ratio finite).
const MIN_LIGHT: f64 = 0.05;

/// Diffuse multipliers of the shaft materials' compiled shaders (the texel times a constant).
pub(super) fn diffuse_scale(base_material: &str) -> Option<f32> {
    match base_material {
        // Wall01 ignores its texture's colour: diffuse = 0.6.
        "M_Call_A_Wall01" | "M_Call_Wall01" => Some(0.6),
        "M_Call_A_Wall00" => Some(0.5),
        _ => None,
    }
}

/// UE3 ColorLookupTable: a 16x16x16 table unwrapped to 256x16 (blue slices along u), bilinear in red / green,
/// lerped between the two blue slices.
pub(super) struct ColorLut(Vec<[f32; 3]>);

pub fn run_color_grading(ctx: &Context) -> Result<(), String> {
    let mut records = Vec::new();
    let mut append = |ctx: &Context, stage: u32, persistent: &str| -> Result<(), String> {
        let level = Level::new(ctx, Options::default());
        let mut regions = Vec::new();
        for name in level.ex.level_packages(persistent)? {
            let pkg = level.ex.res.package(&name)?;
            for (index, entry) in pkg.exports.iter().enumerate() {
                let class = pkg.class_of(entry);
                if class != "PostProcessVolume" && !(class == "WorldInfo" && name.eq_ignore_ascii_case(persistent)) {
                    continue;
                }
                let props = pkg.read_object(index as i32 + 1)?.0;
                if matches!(props.get("bEnabled"), Some(Value::Bool(false))) { continue; }
                let key = if class == "WorldInfo" { "DefaultPostProcessSettings" } else { "Settings" };
                let Some(raw) = props.raw(key) else { continue };
                let settings = props_struct(&pkg.names, raw)?;
                if !matches!(settings.get("bOverride_Scene_ColorGradingLUT"), Some(Value::Bool(true))) { continue; }
                let reference = object_value(&settings, "ColorGrading_LookupTable");
                if reference == 0 { continue; }
                let (owner, reference) = level.ex.res.resolve(&pkg, reference)?
                    .ok_or_else(|| format!("{name}: unresolved colour grading LUT"))?;
                let lut = level.read_lut(&owner, reference)?;
                let bounds = if class == "WorldInfo" { None } else {
                    let Some(bounds) = level.ex.brush_box(&pkg, &props)? else { continue };
                    Some(bounds)
                };
                let priority = props.number("Priority").unwrap_or(0.0) as f32;
                let radius = props.number("BlendRadius").unwrap_or(0.0).max(0.0) as f32;
                regions.push((bounds, priority, radius, lut));
            }
        }
        regions.sort_by(|left, right| left.0.is_some().cmp(&right.0.is_some()).then(left.1.total_cmp(&right.1)));
        for (bounds, priority, radius, lut) in regions {
            records.extend(stage.to_le_bytes());
            records.extend(u32::from(bounds.is_none()).to_le_bytes());
            records.extend(priority.to_le_bytes());
            records.extend(radius.to_le_bytes());
            let (center, half) = bounds.unwrap_or(([0.0; 3], [0.0; 3]));
            for value in center.into_iter().chain(half) { records.extend((value as f32).to_le_bytes()); }
            for color in lut.0 {
                records.extend(color.map(|value| (value * 255.0).round().clamp(0.0, 255.0) as u8));
                records.push(255);
            }
        }
        Ok(())
    };
    append(ctx, 0, "Map10_Tutorial_Persistent00")?;
    for (index, (_, persistent)) in super::super::stages::STAGES.iter().enumerate() {
        append(ctx, index as u32 + 1, persistent)?;
    }
    if let Some(ray) = super::super::players::ray_context(ctx)? {
        append(&ray, 12, super::super::stages::RAY_STAGE.1)?;
    }
    for index in 1..=23 {
        append(ctx, index + 12, &format!("CH_SINGLE_{index:02}"))?;
    }
    let count = records.len() / (40 + 16384);
    if count > 256 { return Err("too many colour grading regions".into()); }
    let mut bytes = b"MNLT".to_vec();
    bytes.extend(1u32.to_le_bytes());
    bytes.extend((count as u32).to_le_bytes());
    bytes.extend(records);
    ctx.write("grading.bin", &bytes)
}

impl ColorLut {
    pub(super) fn apply(&self, c: [f32; 3]) -> [f32; 3] {
        let c = c.map(|v| v.clamp(0.0, 1.0));
        let slice = (c[2] * 14.9999).floor();
        let frac_b = c[2] * 15.0 - slice;
        let (x, y) = (c[0] * 15.0, c[1] * 15.0);
        let (x0, y0) = (x.floor() as usize, y.floor() as usize);
        let (fx, fy) = (x - x0 as f32, y - y0 as f32);
        let sample = |s: usize| -> [f32; 3] {
            let at = |xx: usize, yy: usize| self.0[yy.min(15) * 256 + s * 16 + xx.min(15)];
            let (a, b, c2, d) = (at(x0, y0), at(x0 + 1, y0), at(x0, y0 + 1), at(x0 + 1, y0 + 1));
            std::array::from_fn(|k| {
                let top = a[k] + (b[k] - a[k]) * fx;
                let bottom = c2[k] + (d[k] - c2[k]) * fx;
                top + (bottom - top) * fy
            })
        };
        let s0 = slice as usize;
        let (p, q) = (sample(s0), sample((s0 + 1).min(15)));
        std::array::from_fn(|k| p[k] + (q[k] - p[k]) * frac_b)
    }
}

/// Outward N.z of a triangle (clockwise from outside: the outward normal is -cross).
fn face_nz(pos: &[[f32; 3]], t: &[i64; 3]) -> Option<f64> {
    let p = t.map(|i| pos[i as usize].map(|v| v as f64));
    let a = [0, 1, 2].map(|k| p[1][k] - p[0][k]);
    let b = [0, 1, 2].map(|k| p[2][k] - p[0][k]);
    let n = [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    let len = (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt();
    (len > 0.0).then(|| -n[2] / len)
}

fn face_area(pos: &[[f32; 3]], t: &[i64; 3]) -> f64 {
    let p = t.map(|i| pos[i as usize].map(|v| v as f64));
    let a = [0, 1, 2].map(|k| p[1][k] - p[0][k]);
    let b = [0, 1, 2].map(|k| p[2][k] - p[0][k]);
    let n = [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt() * 0.5
}

impl Level {
    /// A 256x16 ColorLookupTable texture.
    fn read_lut(&self, pkg: &Package, lut: i32) -> Result<ColorLut, String> {
        let t = Texture::read(pkg, lut, self.ex.res.cooked())?;
        let mip = t.mip(pkg, 256)?.ok_or("colour grading LUT without data")?;
        if t.format != "PF_A8R8G8B8" || (mip.width, mip.height) != (256, 16) {
            return Err(format!("unexpected grading LUT {} {}x{}", t.format, mip.width, mip.height));
        }
        Ok(ColorLut(
            mip.data[..256 * 16 * 4]
                .chunks_exact(4)
                .map(|p| [p[2], p[1], p[0]].map(|v| v as f32 / 255.0))
                .collect(),
        ))
    }

    /// The persistent level's colour grading: PostProcessVolumes overriding the LUT (their brush box) ahead of the
    /// WorldInfo's DefaultPostProcessSettings (everywhere else).
    pub(super) fn grading_regions(&self, persistent: &str) -> Result<Vec<(Option<BrushBox>, ColorLut)>, String> {
        let pkg = self.ex.res.package(persistent)?;
        let mut volumes = Vec::new();
        let mut default = None;
        for (i, e) in pkg.exports.iter().enumerate() {
            let class = pkg.class_of(e);
            let key = match class {
                "PostProcessVolume" => "Settings",
                "WorldInfo" => "DefaultPostProcessSettings",
                _ => continue,
            };
            let props = pkg.read_object(i as i32 + 1)?.0;
            let Some(raw) = props.raw(key) else { continue };
            let settings = props_struct(&pkg.names, raw)?;
            let lut = object_value(&settings, "ColorGrading_LookupTable");
            if lut <= 0 || !matches!(settings.get("bOverride_Scene_ColorGradingLUT"), Some(Value::Bool(true))) {
                continue;
            }
            if class == "WorldInfo" {
                default = Some(self.read_lut(&pkg, lut)?);
            } else if let Some(bounds) = self.ex.brush_box(&pkg, &props)? {
                volumes.push((Some(bounds), self.read_lut(&pkg, lut)?));
            }
        }
        volumes.extend(default.map(|lut| (None, lut)));
        Ok(volumes)
    }

    /// Bakes the persistent level's colour grading into the textures of the records it covers (story rooms):
    /// lit texels become LUT(texel * mean light) / mean light, so the runtime's lightmap keeps its variation around
    /// the graded colour; unlit sections LUT(texel * tint); additive glow LUT(glow) - LUT(0).
    pub(super) fn grade_records(&mut self, records: &mut [Record], persistent: &str) -> Result<(), String> {
        let regions = self.grading_regions(persistent)?;
        if regions.is_empty() {
            return Ok(());
        }
        for ri in 0..records.len() {
            let n = records[ri].pos.len().max(1) as f64;
            let centre: [f64; 3] =
                std::array::from_fn(|k| records[ri].pos.iter().map(|p| p[k] as f64).sum::<f64>() / n);
            let Some(region) = regions.iter().position(|(bounds, _)| match bounds {
                Some((c, h)) => (0..3).all(|k| (centre[k] - c[k]).abs() <= h[k]),
                None => true,
            }) else { continue };
            for si in 0..records[ri].sections.len() {
                let s = &records[ri].sections[si];
                if s.diffuse < 0 {
                    continue;
                }
                let (mode, light) = if s.flags & FLAG_ADDITIVE != 0 {
                    (2, s.tint.unwrap_or([1.0; 3]))
                } else if let Some(tint) = s.tint {
                    (1, tint)
                } else if records[ri].lightmap >= 0 {
                    let rec = &records[ri];
                    let mut used: Vec<i64> = s.tris.iter().flatten().copied().collect();
                    used.sort_unstable();
                    used.dedup();
                    let uvs: Vec<[f64; 2]> = used.iter().map(|&v| rec.uv1[v as usize]).collect();
                    (0, self.average_light(rec.lightmap, &uvs, rec.tint, None))
                } else {
                    (0, [1.0; 3])
                };
                let m = light.map(|l| ((l.max(MIN_LIGHT) * 16.0).round() / 16.0) as f32);
                let (diffuse, masked) = (s.diffuse, s.flags & FLAG_MASKED != 0);
                let key = format!("graded {region} {diffuse} {mode} {:.4} {:.4} {:.4}", m[0], m[1], m[2]);
                let id = match self.ex.id(&key) {
                    Some(id) => id,
                    None => {
                        let lut = &regions[region].1;
                        let (w, h, rgba) = self.texture_rgba(diffuse)?;
                        let zero = lut.apply([0.0; 3]);
                        let image = rgba
                            .chunks_exact(4)
                            .map(|p| {
                                let a: [f32; 3] = std::array::from_fn(|k| p[k] as f32 / 255.0);
                                let g = match mode {
                                    2 => {
                                        let g = lut.apply(std::array::from_fn(|k| a[k] * m[k]));
                                        std::array::from_fn(|k| (g[k] - zero[k]).max(0.0))
                                    }
                                    1 => lut.apply(std::array::from_fn(|k| a[k] * m[k])),
                                    _ => {
                                        let g = lut.apply(std::array::from_fn(|k| a[k] * m[k]));
                                        std::array::from_fn(|k| (g[k] / m[k]).min(1.0))
                                    }
                                };
                                [g[0], g[1], g[2], if masked || mode == 0 && s.flags & FLAG_ALPHA != 0 { p[3] as f32 / 255.0 } else { 1.0 }]
                            })
                            .collect();
                        let keep_alpha = masked || s.flags & FLAG_ALPHA != 0;
                        self.ex.add_float_texture(&key, w, h, image, keep_alpha)
                    }
                };
                let s = &mut records[ri].sections[si];
                s.diffuse = id;
                if mode != 0 {
                    s.tint = Some([1.0; 3]);
                }
            }
        }
        Ok(())
    }

    /// The package's SkyLightComponent: linear (upper, lower) hemisphere colours (LightColor * Brightness,
    /// LowerColor * LowerBrightness; class defaults Brightness 1, LowerBrightness 0).
    fn sky_hemispheres(&self, package: &str) -> Result<([f64; 3], [f64; 3]), String> {
        let pkg = self.ex.res.package(package)?;
        for (i, e) in pkg.exports.iter().enumerate() {
            if pkg.class_of(e) != "SkyLightComponent" {
                continue;
            }
            let (props, _) = pkg.read_object(i as i32 + 1)?;
            let linear = |key: &str, fallback: f64| {
                fixed_value(&props, key).map_or([fallback; 3], |bgra| [2, 1, 0].map(|k| (bgra[k] / 255.0).powf(2.2)))
            };
            let upper = linear("LightColor", 1.0).map(|c| c * props.number("Brightness").unwrap_or(1.0));
            let lower = linear("LowerColor", 1.0).map(|c| c * props.number("LowerBrightness").unwrap_or(0.0));
            return Ok((upper, lower));
        }
        Err(format!("{package}: no SkyLightComponent"))
    }

    fn shaft_record(&self, rec: &Record) -> bool {
        rec.lightmap < 0
            && self.movers.iter().any(|(_, m)| {
                m.index == rec.mover && (m.name == "CallElevator" || m.name.starts_with("CallScroll_"))
            })
    }

    /// Splits the shaft's opaque / masked sections by face N.z and gives each part its graded, sky-lit texture.
    /// Per diffuse texture, N.z bins holding at least KEY_SHARE of its area keep their own light; the slivers in
    /// between (bevels, rounded lamp backs) take the nearest of those (one texture and batch per key bin).
    pub(super) fn light_shaft(&mut self, records: &mut [Record]) -> Result<(), String> {
        let (upper, lower) = self.sky_hemispheres("Map08_CallStage06b")?;
        let lit = |s: &Section| s.tint.is_none() && s.flags & (FLAG_ALPHA | FLAG_ADDITIVE) == 0 && s.diffuse >= 0;
        let bin_of = |pos: &[[f32; 3]], t: &[i64; 3]| (face_nz(pos, t).unwrap_or(0.0) * NZ_STEPS).round() as i64;
        let mut areas: HashMap<(i32, i64), f64> = HashMap::new();
        for rec in records.iter().filter(|r| self.shaft_record(r)) {
            for s in rec.sections.iter().filter(|s| lit(s)) {
                for t in &s.tris {
                    *areas.entry((s.diffuse, bin_of(&rec.pos, t))).or_default() += face_area(&rec.pos, t);
                }
            }
        }
        let mut keys: HashMap<i32, Vec<i64>> = HashMap::new();
        for (&(diffuse, _), _) in areas.iter() {
            if keys.contains_key(&diffuse) {
                continue;
            }
            let mine: Vec<(i64, f64)> =
                areas.iter().filter(|((d, _), _)| *d == diffuse).map(|((_, b), a)| (*b, *a)).collect();
            let total: f64 = mine.iter().map(|m| m.1).sum();
            let mut chosen: Vec<i64> = mine.iter().filter(|m| m.1 >= KEY_SHARE * total).map(|m| m.0).collect();
            if chosen.is_empty() {
                chosen.push(mine.iter().max_by(|a, b| a.1.total_cmp(&b.1)).unwrap().0);
            }
            chosen.sort_unstable();
            keys.insert(diffuse, chosen);
        }
        for ri in 0..records.len() {
            if !self.shaft_record(&records[ri]) {
                continue;
            }
            let mut sections = std::mem::take(&mut records[ri].sections);
            // Static emissive overlays on exactly a lit section join its graded texture (emission is added before the
            // grading); animated energy overlays stay additive.
            let mut emission: HashMap<usize, (i32, [f64; 3])> = HashMap::new();
            let mut joined = std::collections::HashSet::new();
            let sorted = |s: &Section| {
                let mut t = s.tris.clone();
                t.sort_unstable();
                t
            };
            for o in 0..sections.len() {
                let s = &sections[o];
                if s.flags & FLAG_ADDITIVE == 0 || s.flags & (FLAG_ENERGY | FLAG_PIPE_GLOW) != 0 || s.diffuse < 0 {
                    continue;
                }
                let tris = sorted(s);
                let base = (0..sections.len()).find(|&b| {
                    lit(&sections[b])
                        && !emission.contains_key(&b)
                        && self.same_size(sections[b].diffuse, s.diffuse)
                        && sorted(&sections[b]) == tris
                });
                if let Some(b) = base {
                    emission.insert(b, (s.diffuse, s.tint.unwrap_or([1.0; 3])));
                    joined.insert(o);
                }
            }
            let mut out = Vec::with_capacity(sections.len());
            for (si, s) in sections.drain(..).enumerate() {
                if !lit(&s) {
                    if !joined.contains(&si) {
                        out.push(s);
                    }
                    continue;
                }
                let key = &keys[&s.diffuse];
                let mut bins: Vec<(i64, Vec<[i64; 3]>)> = Vec::new();
                for t in &s.tris {
                    let bin = bin_of(&records[ri].pos, t);
                    let bin = *key.iter().min_by_key(|&&k| ((k - bin).abs(), -k)).unwrap();
                    match bins.iter_mut().find(|b| b.0 == bin) {
                        Some(b) => b.1.push(*t),
                        None => bins.push((bin, vec![*t])),
                    }
                }
                bins.sort_by_key(|b| b.0);
                for (bin, tris) in bins {
                    let nz = bin as f64 / NZ_STEPS;
                    let (wu, wl) = (((1.0 + nz) * 0.5).powi(2), ((1.0 - nz) * 0.5).powi(2));
                    let light: [f64; 3] = std::array::from_fn(|k| upper[k] * wu + lower[k] * wl);
                    let masked = s.flags & FLAG_MASKED != 0;
                    let (diffuse, tint) = self.graded_texture(s.diffuse, masked, light, emission.get(&si).copied())?;
                    out.push(Section { tris, diffuse, flags: s.flags, tint: Some(tint), glow_uv: s.glow_uv });
                }
            }
            records[ri].sections = out;
        }
        Ok(())
    }

    fn same_size(&self, a: i32, b: i32) -> bool {
        let (ta, tb) = (&self.ex.textures[a as usize], &self.ex.textures[b as usize]);
        (ta.width, ta.height) == (tb.width, tb.height)
    }

    /// Mip 0 of an exported texture as RGBA bytes.
    fn texture_rgba(&self, id: i32) -> Result<(usize, usize, Vec<u8>), String> {
        let t = &self.ex.textures[id as usize];
        let (w, h) = (t.width as usize, t.height as usize);
        let rgba = match t.format {
            FMT_DXT1 => decode_dxt(&t.data, w, h, "PF_DXT1"),
            FMT_DXT5 => decode_dxt(&t.data, w, h, "PF_DXT5"),
            FMT_RGBA8 => t.data[..w * h * 4].to_vec(),
            f => return Err(format!("shaft texture {id}: format {f}")),
        };
        Ok((w, h, rgba))
    }

    /// (texture, tint): sky-lit diffuse plus emission, divided by the runtime light tint.
    fn graded_texture(&mut self, diffuse: i32, masked: bool, light: [f64; 3], emission: Option<(i32, [f64; 3])>)
                      -> Result<(i32, [f64; 3]), String> {
        let m = light.map(|l| l.max(MIN_LIGHT.powf(2.2)).powf(1.0 / 2.2) as f32);
        let key = format!("shaft graded {diffuse} {:.4} {:.4} {:.4} {emission:?}", m[0], m[1], m[2]);
        // The compiled multiplier scales the linear diffuse.
        let scale = self.shaft_scale.get(&diffuse).copied().unwrap_or(1.0).powf(1.0 / 2.2);
        let (w, h, rgba) = self.texture_rgba(diffuse)?;
        let glow = match emission {
            Some((id, tint)) => {
                let e = self.texture_rgba(id)?.2;
                e.chunks_exact(4)
                    .map(|p| std::array::from_fn(|k| (p[k] as f32 / 255.0 * tint[k] as f32).powf(2.2)))
                    .collect()
            }
            None => vec![[0.0f32; 3]; w * h],
        };
        let graded: Vec<[f32; 4]> = rgba
            .chunks_exact(4)
            .zip(&glow)
            .map(|(p, e)| {
                let lit: [f32; 3] = std::array::from_fn(|k| {
                    let d = p[k] as f32 / 255.0 * scale * m[k];
                    if e[k] > 0.0 { (d.powf(2.2) + e[k]).powf(1.0 / 2.2) } else { d }
                });
                [lit[0], lit[1], lit[2], p[3] as f32 / 255.0]
            })
            .collect();
        let tint: [f32; 3] = std::array::from_fn(|k| {
            let peak = graded.iter().map(|g| g[k]).fold(1e-3, f32::max);
            m[k].max(peak).min(2.0)
        });
        if let Some(id) = self.ex.id(&key) {
            return Ok((id, tint.map(|t| t as f64)));
        }
        let image = graded
            .iter()
            .map(|g| [g[0] / tint[0], g[1] / tint[1], g[2] / tint[2], if masked { g[3] } else { 1.0 }])
            .collect();
        Ok((self.ex.add_float_texture(&key, w, h, image, masked), tint.map(|t| t as f64)))
    }
}

#[cfg(test)]
mod tests {
    use super::ColorLut;

    fn neutral() -> ColorLut {
        ColorLut((0..16 * 256).map(|i| [(i % 16) as f32 / 15.0, (i / 256) as f32 / 15.0, (i % 256 / 16) as f32 / 15.0]).collect())
    }

    #[test]
    fn neutral_lut_is_identity() {
        let lut = neutral();
        for c in [[0.0, 0.0, 0.0], [1.0, 1.0, 1.0], [0.3, 0.55, 0.81], [0.97, 0.02, 0.5]] {
            let g = lut.apply(c);
            for k in 0..3 {
                assert!((g[k] - c[k]).abs() < 1e-5, "{c:?} -> {g:?}");
            }
        }
    }

    #[test]
    fn blue_lerps_between_slices() {
        let mut lut = neutral();
        // Slice 3 red-shifted: blue 3.5 / 15 takes half of it.
        for y in 0..16 {
            for x in 0..16 {
                lut.0[y * 256 + 3 * 16 + x][0] += 0.2;
            }
        }
        let g = lut.apply([0.4, 0.4, 3.5 / 15.0]);
        assert!((g[0] - 0.5).abs() < 1e-4, "{g:?}");
    }
}
