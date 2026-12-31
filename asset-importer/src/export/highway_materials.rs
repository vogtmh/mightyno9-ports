//! Highway-only materials of export_level.Exporter.material (highway_materials): baked vehicle / billboard surfaces,
//! glass, chevron signs, posters, tunnel lights and the two procedural skies.

use super::*;
use crate::image::{Filter, Image};
use crate::ue3::dxt::decode_dxt;

/// (material, texture, emission texture, emission colour, role) of the Highway vehicle base materials.
type VehicleSurface = (
    &'static str,
    &'static str,
    Option<&'static str>,
    [f64; 3],
    &'static str,
);

const VEHICLE_SURFACES: [VehicleSurface; 13] = [
    (
        "M_Gm32_Model00_00",
        "T_Gm32_Model00_00",
        Some("T_Gm32_Model00_00_E"),
        [3.0, 3.0, 3.0],
        "body",
    ),
    (
        "M_Gm32_Model00_01",
        "T_Gm32_Model00_01",
        None,
        [0.0, 0.0, 0.0],
        "mask",
    ),
    (
        "M_Gm33_Model00_00",
        "T_Gm33_Model00_00",
        Some("T_Gm33_Model00_00_E"),
        [2.0, 2.0, 2.0],
        "body",
    ),
    (
        "Gm33_Model00_01",
        "T_Gm33_Model00_01",
        Some("T_Gm33_Model00_01_E"),
        [0.5, 0.0, 0.0],
        "roof",
    ),
    (
        "M_Gm33_Model00_02",
        "T_Gm33_Model00_02",
        Some("T_Gm33_Model00_01_E"),
        [0.5, 0.0, 0.0],
        "roof",
    ),
    (
        "M_Gm33_Model00_03",
        "T_Gm33_Model03",
        Some("T_Gm33_Model03_E"),
        [0.3, 1.0, 1.0],
        "body",
    ),
    (
        "M_Gm33_Model00_04",
        "T_Gm33_Model00_04",
        None,
        [0.0, 0.0, 0.0],
        "roof",
    ),
    (
        "M_Gm33_Model00_05",
        "T_Gm33_Model00_05",
        None,
        [0.0, 0.0, 0.0],
        "roof",
    ),
    (
        "M_Gm34_Model",
        "T_Gm34_Model03_00",
        Some("T_Gm34_Model03_00_E"),
        [2.0, 2.0, 2.0],
        "body",
    ),
    (
        "M_Gm34_Model00_00",
        "T_Gm34_Model00_00",
        Some("T_Gm34_Model00_00_E"),
        [2.0, 2.0, 2.0],
        "body",
    ),
    (
        "M_Gm34_Model01",
        "T_Gm34_Model00_01",
        Some("T_Gm34_Model00_01_E"),
        [2.0, 2.0, 2.0],
        "body",
    ),
    (
        "M_Gm34_Model02",
        "T_Gm34_Model02_00",
        Some("T_Gm34_Model02_00_E"),
        [1.0, 1.0, 1.0],
        "body",
    ),
    (
        "M_Gm34_Model02_01",
        "T_Gm34_Model02_01",
        Some("T_Gm34_Model02_01_E"),
        [3.0, 1.0, 0.5],
        "body",
    ),
];

pub fn is_vehicle_surface(name: &str) -> bool {
    VEHICLE_SURFACES.iter().any(|v| v.0 == name)
}

/// Emission colour and role of a Highway vehicle base material.
pub fn vehicle_surface(name: &str) -> Option<([f64; 3], &'static str)> {
    VEHICLE_SURFACES.iter().find(|v| v.0 == name).map(|v| (v.3, v.4))
}

/// HIGHWAY_VEHICLE_PROFILES[region][role].
pub fn profile(region: &str, role: &str) -> [f64; 3] {
    match (region, role) {
        ("storm", "body") => [0.055, 0.065, 0.075],
        ("storm", "roof") => [0.55, 0.9, 1.3],
        ("storm", "mask") => [0.2, 0.3, 0.4],
        ("storm", "specular") => [0.6, 0.8, 1.0],
        ("storm", "reflection") => [1.0, 1.0, 1.0],
        ("storm", "scenery") => [0.55, 0.62, 0.7],
        ("tunnel", "body") => [0.075, 0.05, 0.025],
        ("tunnel", "roof") => [0.8, 0.4, 0.1],
        ("tunnel", "mask") => [0.3, 0.18, 0.06],
        ("tunnel", "specular") => [1.0, 0.6, 0.15],
        ("tunnel", "reflection") => [1.0, 1.0, 1.0],
        ("tunnel", "scenery") => [0.26, 0.16, 0.045],
        ("sunset", "body") => [0.09, 0.045, 0.025],
        ("sunset", "roof") => [6.0, 0.9, 0.02],
        ("sunset", "mask") => [0.3, 0.15, 0.05],
        ("sunset", "specular") => [4.0, 1.1, 0.03],
        ("sunset", "reflection") => [6.0, 1.1, 0.02],
        _ => [0.32, 0.18, 0.11],
    }
}

const SUNSET_SKY_GAIN: [f32; 3] = [1.9, 1.0, 1.15];

fn srgb32(x: f32) -> f32 {
    if x <= 0.04045 {
        x / 12.92
    } else {
        ((x + 0.055) / 1.055).powf(2.4)
    }
}

/// numpy 1-D float32 norm of 3 values.
fn norm3_f32(v: [f32; 3]) -> f32 {
    ((v[0] * v[0] + v[2] * v[2]) + v[1] * v[1]).sqrt()
}

/// Options of export_level.highway_surface_texture.
pub struct Surface {
    pub color: [f64; 3],
    pub mask: Option<Ref>,
    pub emission: Option<Ref>,
    pub reflection: Option<Ref>,
    pub normal: Option<Ref>,
    pub emission_color: [f64; 3],
    pub specular: bool,
    pub reflection_strength: f64,
    pub specular_color: [f64; 3],
    pub emission_red: bool,
    pub reflection_color: [f64; 3],
}

impl Surface {
    pub fn new(color: [f64; 3]) -> Self {
        Surface {
            color,
            mask: None,
            emission: None,
            reflection: None,
            normal: None,
            emission_color: [0.7, 0.7, 0.5],
            specular: false,
            reflection_strength: 0.6,
            specular_color: [0.6, 0.8, 1.0],
            emission_red: false,
            reflection_color: [1.0, 1.0, 1.0],
        }
    }
}

/// Per mip level of a specular surface bake: (w, h, linear base, highlight).
pub type SpecularLevels = Vec<(usize, usize, Vec<[f32; 3]>, Vec<[f64; 3]>)>;

impl Exporter {
    /// highway_surface_texture.sample: RGB / 255 of a texture's mip, Pillow-bilinear resized to (w, h).
    fn surface_sample(&self, r: &Ref, w: usize, h: usize) -> Result<Vec<[f32; 3]>, String> {
        let t = self.texture(&r.0, r.1)?;
        let mip = t
            .mip(&r.0, w.max(h) as u32)?
            .ok_or("highway surface layer without data")?;
        let (tw, th) = (mip.width as usize, mip.height as usize);
        let mut rgba = decode_dxt(&mip.data, tw, th, &t.format);
        if (tw, th) != (w, h) {
            rgba = Image::from_rgba(tw, th, rgba)
                .resize(w, h, Filter::Bilinear)
                .data;
        }
        Ok(rgba
            .chunks_exact(4)
            .map(|p| {
                [
                    p[0] as f32 / 255.0,
                    p[1] as f32 / 255.0,
                    p[2] as f32 / 255.0,
                ]
            })
            .collect())
    }

    pub fn highway_surface_texture(
        &mut self,
        pkg: &Package,
        index: i32,
        s: &Surface,
    ) -> Result<i32, String> {
        let path = |r: &Option<Ref>| r.as_ref().map(|(p, i)| p.full_path(*i));
        let key = format!(
            "highway_surface {} {:?} {:?} {} {} {:?} {} {:?} {:?}",
            pkg.full_path(index),
            s.color,
            s.emission_color,
            s.specular,
            s.reflection_strength,
            s.specular_color,
            s.emission_red,
            s.reflection_color,
            [
                path(&s.mask),
                path(&s.emission),
                path(&s.reflection),
                path(&s.normal)
            ]
        );
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let t = self.texture(pkg, index)?;
        let chain = t.chain(pkg, self.diffuse_max, 4)?;
        if chain.is_empty() || (t.format != "PF_DXT1" && t.format != "PF_DXT5") {
            return Ok(-1);
        }
        let color = s.color.map(|c| c as f32);
        let mut levels = Vec::new();
        let mut bakes: SpecularLevels = Vec::new();
        for mip in &chain {
            let (w, h) = (mip.width as usize, mip.height as usize);
            let pixels = decode_dxt(&mip.data, w, h, &t.format);
            let mut linear: Vec<[f32; 3]> = pixels
                .chunks_exact(4)
                .map(|p| std::array::from_fn(|c| srgb32(p[c] as f32 / 255.0) * color[c]))
                .collect();
            if let Some(mask) = &s.mask {
                let sample = self.surface_sample(mask, w, h)?;
                for (i, (l, m)) in linear.iter_mut().zip(&sample).enumerate() {
                    let row = (((i / w) as f32) + 0.5) / h as f32;
                    let gain = [0.0, 0.1, 0.2];
                    for c in 0..3 {
                        l[c] = (l[c] as f64 + (srgb32(m[c]) * row) as f64 * gain[c]) as f32;
                    }
                }
            }
            if let Some(emission) = &s.emission {
                let sample = self.surface_sample(emission, w, h)?;
                for (l, g) in linear.iter_mut().zip(&sample) {
                    let glow = g.map(srgb32);
                    for c in 0..3 {
                        let value = if s.emission_red { glow[0] } else { glow[c] };
                        l[c] = (l[c] as f64 + value as f64 * s.emission_color[c]) as f32;
                    }
                }
            }
            if let Some(normal) = &s.normal {
                let normals: Vec<[f32; 3]> = self
                    .surface_sample(normal, w, h)?
                    .iter()
                    .map(|n| {
                        let v = n.map(|x| x * 2.0 - 1.0);
                        let len = ((v[0] * v[0] + v[1] * v[1]) + v[2] * v[2]).sqrt().max(1e-6);
                        v.map(|x| x / len)
                    })
                    .collect();
                if let Some(reflection) = &s.reflection {
                    let sample = self.surface_sample(reflection, w, h)?;
                    let strength = s.reflection_strength as f32;
                    let rc = s.reflection_color.map(|c| c as f32);
                    for (l, n) in linear.iter_mut().zip(&normals) {
                        let u = (n[0] * 0.5 + 0.5).clamp(0.0, 1.0);
                        let v = (n[1] * 0.5 + 0.5).clamp(0.0, 1.0);
                        let (x, y) = ((u * (w - 1) as f32) as usize, (v * (h - 1) as f32) as usize);
                        let r = sample[y * w + x];
                        for c in 0..3 {
                            l[c] += srgb32(r[c]) * strength * rc[c];
                        }
                    }
                }
                if s.specular {
                    let view0 = [-0.98f32, 0.0, 0.2];
                    let vl = norm3_f32(view0);
                    let view = view0.map(|x| x / vl);
                    let light0 = [0.7f32, -0.2, 0.68];
                    let ll = norm3_f32(light0);
                    let light = light0.map(|x| x / ll);
                    let base = linear.clone();
                    let mut highlight = Vec::with_capacity(linear.len());
                    for (i, (l, n)) in linear.iter_mut().zip(&normals).enumerate() {
                        let d = (n[0] * view[0] + n[1] * view[1]) + n[2] * view[2];
                        let rv: [f32; 3] = std::array::from_fn(|c| 2.0 * d * n[c] - view[c]);
                        let hl =
                            ((rv[0] * light[0] + rv[1] * light[1]) + rv[2] * light[2]).max(0.0);
                        let strength = if t.format == "PF_DXT5" {
                            pixels[i * 4 + 3] as f32 / 255.0 * 1.05 + 0.03
                        } else {
                            0.1
                        };
                        let contribution: [f64; 3] =
                            std::array::from_fn(|c| (hl * strength) as f64 * s.specular_color[c]);
                        for c in 0..3 {
                            l[c] = (l[c] as f64 + contribution[c]) as f32;
                        }
                        highlight.push(contribution);
                    }
                    bakes.push((w, h, base, highlight));
                }
            }
            let rgb: Vec<f32> = linear
                .iter()
                .flat_map(|l| l.map(|c| c.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32)))
                .collect();
            levels.extend(self.encode_dxt1(&rgb, w, h));
        }
        let id = self.add_texture(
            &key,
            FMT_DXT1,
            chain[0].width,
            chain[0].height,
            levels,
            chain.len() as u32,
        );
        if !bakes.is_empty() {
            self.highway_specular_bakes.insert(id, bakes);
        }
        Ok(id)
    }

    fn highway_glass_texture(&mut self, pkg: &Package, index: i32) -> Result<i32, String> {
        let key = format!("highway_glass {}", pkg.full_path(index));
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let t = self.texture(pkg, index)?;
        let chain = t.chain(pkg, self.diffuse_max, 4)?;
        if chain.is_empty() || (t.format != "PF_DXT1" && t.format != "PF_DXT5") {
            return Ok(-1);
        }
        let mut levels = Vec::new();
        for mip in &chain {
            let (w, h) = (mip.width as usize, mip.height as usize);
            let offset = [0.005, 0.007, 0.010];
            let rgba: Vec<f32> = decode_dxt(&mip.data, w, h, &t.format)
                .chunks_exact(4)
                .flat_map(|p| {
                    let rgb: [f32; 3] = std::array::from_fn(|c| {
                        let linear = (srgb32(p[c] as f32 / 255.0) * 0.1) as f64 + offset[c];
                        linear.clamp(0.0, 1.0).powf(1.0 / 2.2) as f32
                    });
                    [rgb[0], rgb[1], rgb[2], 0.9]
                })
                .collect();
            levels.extend(self.encode_dxt5(&rgba, w, h));
        }
        Ok(self.add_texture(
            &key,
            FMT_DXT5,
            chain[0].width,
            chain[0].height,
            levels,
            chain.len() as u32,
        ))
    }

    fn highway_screen_texture(
        &mut self,
        pkg: &Package,
        index: i32,
        color: [f64; 3],
        opacity: Option<f64>,
        backing: [f64; 3],
    ) -> Result<i32, String> {
        let key = format!(
            "highway_screen {} {color:?} {opacity:?} {backing:?}",
            pkg.full_path(index)
        );
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let t = self.texture(pkg, index)?;
        let chain = t.chain(pkg, self.diffuse_max, 4)?;
        if chain.is_empty() || (t.format != "PF_DXT1" && t.format != "PF_DXT5") {
            return Ok(-1);
        }
        let gain = color.map(|c| c as f32);
        let mut levels = Vec::new();
        for mip in &chain {
            let (w, h) = (mip.width as usize, mip.height as usize);
            let mut pixels = decode_dxt(&mip.data, w, h, &t.format);
            for p in pixels.chunks_exact_mut(4) {
                for c in 0..3 {
                    let linear =
                        (((srgb32(p[c] as f32 / 255.0) * gain[c]) as f64) + backing[c]) as f32;
                    p[c] = (linear.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32) * 255.0 + 0.5) as u8;
                }
                match opacity {
                    None => {
                        let a = p[3] as f64 / 255.0;
                        for v in &mut p[..3] {
                            *v = (*v as f32 as f64 * a) as u8;
                        }
                    }
                    Some(o) => p[3] = (o * 255.0 + 0.5) as u8,
                }
            }
            levels.extend(pixels);
        }
        Ok(self.add_texture(
            &key,
            FMT_RGBA8,
            chain[0].width,
            chain[0].height,
            levels,
            chain.len() as u32,
        ))
    }

    fn highway_tunnel_texture(&mut self, pkg: &Package, index: i32) -> Result<i32, String> {
        let key = format!("highway_tunnel_emissive {}", pkg.full_path(index));
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let t = self.texture(pkg, index)?;
        let chain = t.chain(pkg, self.diffuse_max, 4)?;
        if chain.is_empty() || (t.format != "PF_DXT1" && t.format != "PF_DXT5") {
            return Ok(-1);
        }
        let gain = [4.0f32, 0.7, 0.0];
        let mut levels = Vec::new();
        for mip in &chain {
            let (w, h) = (mip.width as usize, mip.height as usize);
            let mut pixels = decode_dxt(&mip.data, w, h, &t.format);
            for p in pixels.chunks_exact_mut(4) {
                for c in 0..3 {
                    let linear = (p[c] as f32 / 255.0).powf(2.2) * gain[c];
                    p[c] = (linear.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32) * 255.0 + 0.5) as u8;
                }
            }
            levels.extend(pixels);
        }
        Ok(self.add_texture(
            &key,
            FMT_RGBA8,
            chain[0].width,
            chain[0].height,
            levels,
            chain.len() as u32,
        ))
    }

    fn highway_sky_texture(&mut self, clouds: &Ref, sunset: bool) -> Result<i32, String> {
        let key = format!("highway_sky {} {sunset}", clouds.0.full_path(clouds.1));
        if let Some(id) = self.id(&key) {
            return Ok(id);
        }
        let t = self.texture(&clouds.0, clouds.1)?;
        let Some(mip) = t.mip(&clouds.0, self.diffuse_max)? else {
            return Ok(-1);
        };
        let (w, h) = (mip.width as usize, mip.height as usize);
        let rgb: Vec<[u8; 3]> = match t.format.as_str() {
            "PF_DXT1" | "PF_DXT5" => decode_dxt(&mip.data, w, h, &t.format)
                .chunks_exact(4)
                .map(|p| [p[0], p[1], p[2]])
                .collect(),
            "PF_A8R8G8B8" => mip
                .data
                .chunks_exact(4)
                .map(|p| [p[2], p[1], p[0]])
                .collect(),
            _ => return Ok(-1),
        };
        let linear: Vec<[f32; 3]> = rgb
            .iter()
            .map(|p| p.map(|c| srgb32(c as f32 / 255.0)))
            .collect();
        let (zenith, horizon): ([f32; 3], [f32; 3]) = if sunset {
            ([0.127, 0.0, 0.86], [0.547, 0.07, 0.0])
        } else {
            ([0.024, 0.031, 0.034], [0.096, 0.115, 0.118])
        };
        let mut data = Vec::with_capacity(w * h * 4);
        for y in 0..h {
            let vertical = (y as f32 + 0.5) / h as f32;
            let s = 1.0 - vertical * vertical;
            let blend = 1.0 - s * s;
            for x in 0..w {
                let a = linear[y * w + (2 * w - (2 * x + 2) % (2 * w)) % w];
                let b = linear[y * w + (2 * w - (2 * x + 1) % (2 * w)) % w];
                let l = linear[y * w + x];
                let mirror = linear[y * w + (w - 1 - x)][0];
                for c in 0..3 {
                    let third = 0.5 * (a[c] + b[c]);
                    let mask = ((l[c] + 0.5 * mirror) * 0.5 * (1.0 + third)).clamp(0.0, 1.0);
                    let gradient = zenith[c] + (horizon[c] - zenith[c]) * blend;
                    let mut value = gradient * (1.0 - mask * if sunset { 0.5 } else { 1.0 });
                    if sunset {
                        value *= SUNSET_SKY_GAIN[c];
                    }
                    data.push((value.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32) * 255.0 + 0.5) as u8);
                }
                data.push(255);
            }
        }
        let mut image = Image::from_rgba(w, h, data);
        let mut levels = Vec::new();
        let mut count = 0;
        loop {
            levels.extend_from_slice(&image.data);
            count += 1;
            if image.width.min(image.height) <= 8 {
                break;
            }
            image = image.resize(image.width / 2, image.height / 2, Filter::Box);
        }
        let id = self.add_texture(&key, FMT_RGBA8, w as u32, h as u32, levels, count);
        if sunset {
            self.highway_sunset_sky = id;
        }
        Ok(id)
    }

    /// Highway branches of Exporter.material (only with highway_materials), or None for the generic path.
    pub(super) fn highway_material(
        &mut self,
        mc: &MaterialChain,
        name: &str,
    ) -> Result<Option<(i32, u32)>, String> {
        let base = mc.base();
        let (bp, bi) = (base.package.clone(), base.index);
        let get = |t: &Dict<Option<Ref>>, n: &str| t.get(n).cloned().flatten();
        if self.highway_materials {
            if matches!(name, "M_Tut_Bill00" | "M_Tut_Bill01" | "M_Tut_Bill02") {
                let textures = self.material_textures(&bp, bi)?;
                let stem = &name[2..];
                if let Some((tp, ti)) = get(&textures, &format!("T_{stem}")) {
                    let mut surface = Surface::new([0.09, 0.12, 0.14]);
                    surface.emission = get(&textures, &format!("T_{stem}_E"));
                    let diffuse = self.highway_surface_texture(&tp, ti, &surface)?;
                    if diffuse >= 0 {
                        return Ok(Some((diffuse, 0)));
                    }
                }
            }
            if let Some(&(_, texture_name, emission_name, emission_color, role)) =
                VEHICLE_SURFACES.iter().find(|v| v.0 == name)
            {
                let textures = self.material_textures(&bp, bi)?;
                if let Some((tp, ti)) = get(&textures, texture_name) {
                    let region = self.highway_region.clone();
                    let mut s = Surface::new(profile(&region, role));
                    s.mask = if role == "mask" {
                        get(&textures, &format!("{texture_name}_M"))
                    } else {
                        None
                    };
                    s.reflection = get(&textures, "T_HiW_Reflection_00");
                    s.normal = get(&textures, &format!("{texture_name}_N"));
                    s.emission = emission_name.and_then(|e| get(&textures, e));
                    s.emission_color = emission_color;
                    s.specular = role == "roof";
                    s.specular_color = profile(&region, "specular");
                    s.reflection_strength = if role == "roof" { 0.6 } else { 0.04 };
                    s.reflection_color = if role == "roof" {
                        profile(&region, "reflection")
                    } else {
                        [1.0; 3]
                    };
                    s.emission_red = name == "M_Gm33_Model00_03";
                    let diffuse = self.highway_surface_texture(&tp, ti, &s)?;
                    if diffuse >= 0 {
                        return Ok(Some((diffuse, 0)));
                    }
                }
            }
            if name == "M_Gm34_ModelGlass00" {
                if let Some((tp, ti)) =
                    get(&self.material_textures(&bp, bi)?, "T_HiW_Reflection_00")
                {
                    let diffuse = self.highway_glass_texture(&tp, ti)?;
                    if diffuse >= 0 {
                        return Ok(Some((diffuse, FLAG_ALPHA)));
                    }
                }
            }
            if name == "M_Gm34_ModelGlass00" || name == "M_Gm34_ModelGlass01" {
                return Ok(Some((
                    self.color_texture(&[0.005, 0.007, 0.010], 0.9),
                    FLAG_ALPHA,
                )));
            }
            if name == "HiW_A_Road00_00_00" {
                if let Some((tp, ti)) = get(&self.material_textures(&bp, bi)?, "HiW_A_Road00_00_00")
                {
                    let diffuse = self.highway_screen_texture(
                        &tp,
                        ti,
                        [0.2, 1.0, 2.0],
                        Some(0.75),
                        [0.0, 0.015, 0.03],
                    )?;
                    if diffuse >= 0 {
                        return Ok(Some((diffuse, FLAG_ALPHA)));
                    }
                }
            }
            if name == "M_HiW_Buildings_Multi_Poster" || name == "M_HiW_Screen_Multi_Poster" {
                let buildings = name == "M_HiW_Buildings_Multi_Poster";
                let parameter = if buildings { "TextureNum" } else { "PosterNum" };
                let value = mc
                    .chain
                    .iter()
                    .flat_map(|link| array(&link.package, &link.props, "ScalarParameterValues"))
                    .find(|el| name_value(el, "ParameterName").as_deref() == Some(parameter))
                    .map_or(0.0, |el| el.number("ParameterValue").unwrap_or(0.0));
                let names: Vec<String> = if buildings {
                    let mut n = vec![
                        "T_HiW_Buildings_Poster01".to_owned(),
                        "HiW_Buildings_Poster00".to_owned(),
                    ];
                    n.extend((2..8).map(|i| format!("T_HiW_Buildings_Poster{i:02}")));
                    n.extend(
                        ["09", "11", "10", "12"]
                            .iter()
                            .map(|i| format!("T_HiW_Buildings_Poster{i}")),
                    );
                    n
                } else {
                    (0..3)
                        .map(|i| format!("T_HiW_ScreenPoster{i:02}"))
                        .collect()
                };
                let pick = (value.ceil().max(0.0) as usize).min(names.len() - 1);
                let textures = self.material_textures(&bp, bi)?;
                if let Some((tp, ti)) = get(&textures, &names[pick]) {
                    let diffuse = if buildings {
                        self.diffuse_texture(&tp, ti)?
                    } else {
                        self.highway_screen_texture(&tp, ti, [0.025, 0.7, 3.0], None, [0.0; 3])?
                    };
                    if diffuse >= 0 {
                        return Ok(Some((diffuse, if buildings { 0 } else { FLAG_ADDITIVE })));
                    }
                }
            }
        }
        if name == "M_HiW_TunnelLight00" {
            return Ok(Some((self.color_texture(&[5.0, 0.3, 0.0], 1.0), 0)));
        }
        if name == "M_HiW_Tunnel00_00_E" {
            if let Some((tp, ti)) = get(&self.material_textures(&bp, bi)?, "HiW_A_Road00_00_00") {
                let diffuse = self.highway_tunnel_texture(&tp, ti)?;
                if diffuse >= 0 {
                    return Ok(Some((diffuse, 0)));
                }
            }
        }
        if name == "M_MN_Sky_HighWay00" || name == "M_MN_Sky_HighWayCloud00" {
            if let Some(clouds) = get(&self.material_textures(&bp, bi)?, "T_MN_Sky00_01") {
                let diffuse = self.highway_sky_texture(&clouds, name == "M_MN_Sky_HighWay00")?;
                if diffuse >= 0 {
                    if !self.highway_sky_ids.contains(&diffuse) {
                        self.highway_sky_ids.push(diffuse);
                    }
                    return Ok(Some((diffuse, 0)));
                }
            }
        }
        Ok(None)
    }
}
