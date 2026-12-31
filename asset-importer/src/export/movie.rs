//! Flattened Scaleform movies (MN9U): timeline playback into screen-space quads and the file writer
//! shared by the UI exporters (export_start_effect.py).

use std::collections::BTreeMap;
use std::path::Path;

use crate::image::{Filter, Image};
use crate::swf::{Character, CxForm, Fill, Frame, Matrix, Movie, Shape, Timeline, IDENTITY, NO_CX};
use crate::ue3::assets::Texture;
use crate::ue3::dxt::decode_dxt;
use crate::ue3::{Package, Value};

/// 1920x1080 stage onto the 960-pixel-wide view.
pub const STAGE_SCALE: f64 = 0.5;
pub const STAGE_OFFSET_Y: f64 = (544.0 - 540.0) / 2.0;
pub const BLEND_ADD: u8 = 8;

pub fn mat_mul(p: &Matrix, c: &Matrix) -> Matrix {
    let [a, b, cc, d, tx, ty] = *p;
    [
        a * c[0] + cc * c[1],
        b * c[0] + d * c[1],
        a * c[2] + cc * c[3],
        b * c[2] + d * c[3],
        a * c[4] + cc * c[5] + tx,
        b * c[4] + d * c[5] + ty,
    ]
}

pub fn cx_mul(p: &CxForm, c: &CxForm) -> CxForm {
    CxForm {
        mul: [0, 1, 2, 3].map(|i| p.mul[i] * c.mul[i]),
        add: [0, 1, 2, 3].map(|i| c.add[i] * p.mul[i] + p.add[i]),
    }
}

/// Texture key: SWF bitmap ids, or names for textures added by an exporter.
#[derive(Debug, Clone, PartialEq, Eq, Hash)]
pub enum Bitmap {
    Id(u32),
    Name(String),
}

impl Bitmap {
    /// Python's `(isinstance(b, str), str(b).zfill(8))` ordering.
    fn sort_key(&self) -> (bool, String) {
        match self {
            Bitmap::Id(id) => (false, zfill(&id.to_string(), 8)),
            Bitmap::Name(name) => (true, zfill(name, 8)),
        }
    }
}

fn zfill(text: &str, width: usize) -> String {
    let count = text.chars().count();
    if count >= width {
        return text.to_owned();
    }
    let padding = "0".repeat(width - count);
    match text.chars().next() {
        Some(sign @ ('+' | '-')) => format!("{sign}{padding}{}", &text[1..]),
        _ => format!("{padding}{text}"),
    }
}

/// Maps a stage-space corner (after the matrix) to a projected one (Scaleform 3D rotation).
pub type Projection = Box<dyn Fn(f64, f64) -> (f64, f64)>;

pub struct Quad {
    pub bitmap: Bitmap,
    pub blend: u8,
    pub matrix: Matrix,
    pub width: f64,
    pub height: f64,
    pub cx: CxForm,
    pub projection: Option<std::rc::Rc<Projection>>,
    /// Bitmap texel rectangle (u0, v0, u1, v1) for cropped instances; width/height are its size.
    pub crop: Option<[i64; 4]>,
}

pub struct Item {
    /// None for a move onto an empty depth: kept like Python's `{}` item, an error only when drawn.
    pub character: Option<u16>,
    pub matrix: Matrix,
    pub cx: CxForm,
    pub blend: u8,
    pub instance: Option<Instance>,
    pub fresh: bool,
    /// PlaceObject instance name (export_result Named), kept while the item lives.
    pub name: Option<String>,
}

/// export_boss_movies Clip behaviour: label jumps (gotoLabel, BossNo gotoFrame2), solid rectangles as tinted
/// white quads, and instances turned about their vertical axis (Scaleform _yrotation) in perspective.
pub struct ClipMode {
    pub boss_no: String,
    pub y_rotation: Vec<(&'static str, f64)>,
    /// Sprites with this frame label start there when placed (MN9UISpwGetEff: gotoAndPlay('spw0' + No)).
    pub start_label: Option<String>,
    /// Solid shapes drawn as 8-pixel-wide textures of their rows instead of their bounds (full-width line patterns).
    pub rows: &'static [u32],
}

/// A playing timeline (root or sprite) with its display list.
pub struct Instance {
    pub timeline: std::rc::Rc<Timeline>,
    pub frame: i64,
    pub stopped: bool,
    pub items: BTreeMap<u16, Item>,
    /// Bitmap fills stop at the shape bounds (export_form_tray CroppedInstance); children inherit it.
    pub cropped: bool,
    /// Children inherit it too.
    pub clip: Option<std::rc::Rc<ClipMode>>,
}

impl Instance {
    pub fn new(timeline: std::rc::Rc<Timeline>) -> Self {
        Self {
            timeline,
            frame: -1,
            stopped: false,
            items: BTreeMap::new(),
            cropped: false,
            clip: None,
        }
    }

    pub fn new_cropped(timeline: std::rc::Rc<Timeline>) -> Self {
        Self {
            cropped: true,
            ..Self::new(timeline)
        }
    }

    pub fn advance(&mut self, movie: &Movie, sink: &mut Vec<String>) -> Result<(), String> {
        if !self.stopped && ((self.frame + 1) as usize) < self.timeline.frames.len() {
            self.frame += 1;
            self.apply(movie, self.frame as usize, sink)?;
        }
        for item in self.items.values_mut() {
            if let Some(child) = &mut item.instance {
                if !item.fresh {
                    child.advance(movie, sink)?;
                }
            }
            item.fresh = false;
        }
        Ok(())
    }

    fn apply(&mut self, movie: &Movie, frame: usize, sink: &mut Vec<String>) -> Result<(), String> {
        let timeline = self.timeline.clone();
        self.apply_frame(movie, &timeline.frames[frame], true, sink)
    }

    /// The display-list tags of a frame, and its actions if `actions` is set.
    pub fn apply_frame(
        &mut self,
        movie: &Movie,
        frame: &Frame,
        actions: bool,
        sink: &mut Vec<String>,
    ) -> Result<(), String> {
        self.apply_tags(movie, frame, sink)?;
        for place in &frame.place {
            if let (Some(name), Some(item)) = (&place.name, self.items.get_mut(&place.depth)) {
                if !name.is_empty() {
                    item.name = Some(name.clone());
                }
            }
        }
        if !actions {
            return Ok(());
        }
        for block in &frame.actions {
            sink.extend(block.iter().cloned());
            if block
                .iter()
                .any(|action| action == "stop" || action.ends_with("; stop"))
            {
                self.stopped = true;
            }
        }
        if let Some(clip) = self.clip.clone() {
            for block in &frame.actions {
                let text = block.join(" ; ");
                let label = if let Some(goto) = text.find("gotoFrame2") {
                    // a label prefix pushed before the goto + BossNo: the first that names one of this timeline's
                    // labels (BossEncounter_Ray pushes other strings around it), else the first push
                    let pushed: Vec<String> = text[..goto]
                        .split("push '")
                        .skip(1)
                        .filter_map(|rest| rest.split_once('\'').map(|(name, _)| format!("{name}{}", clip.boss_no)))
                        .collect();
                    pushed
                        .iter()
                        .find(|label| self.timeline.label(label).is_some())
                        .or(pushed.first())
                        .cloned()
                } else {
                    text.split_once("gotoLabel ").map(|(_, rest)| {
                        rest.split_once(" ;")
                            .map_or(rest, |(name, _)| name)
                            .trim()
                            .to_owned()
                    })
                };
                if let Some(label) = label {
                    // BossEncounter_Ray's name sprite labels its frame 'value20' where the script asks for
                    // 'nameBoss20': the timeline's one label for this boss number stands in.
                    let fallback = || {
                        let mut ours = self.timeline.labels.iter().filter(|(n, _)| n.ends_with(&clip.boss_no));
                        match (ours.next(), ours.next()) {
                            (Some((_, frame)), None) => Some(*frame),
                            _ => None,
                        }
                    };
                    let target = self.timeline.label(&label).or_else(fallback).ok_or_else(|| {
                        let names: Vec<&str> = self.timeline.labels.iter().map(|(n, _)| n.as_str()).collect();
                        format!("label {label} not found (have {names:?})")
                    })?;
                    self.jump(movie, target, sink)?;
                }
            }
        }
        Ok(())
    }

    /// gotoAndPlay: rebuild the display list up to the target frame (tags only), keep playing from there.
    pub(super) fn jump(&mut self, movie: &Movie, target: usize, sink: &mut Vec<String>) -> Result<(), String> {
        if target as i64 <= self.frame {
            self.items.clear();
            self.frame = -1;
        }
        let timeline = self.timeline.clone();
        for k in (self.frame + 1) as usize..=target {
            self.apply_tags(movie, &timeline.frames[k], sink)?;
        }
        self.frame = target as i64;
        self.stopped = false;
        Ok(())
    }

    /// RemoveObject / PlaceObject tags of a frame (Instance.apply without actions or names).
    fn apply_tags(
        &mut self,
        movie: &Movie,
        frame: &Frame,
        sink: &mut Vec<String>,
    ) -> Result<(), String> {
        for depth in &frame.remove {
            self.items.remove(depth);
        }
        for place in &frame.place {
            if place.clip.is_some() {
                return Err("clip masks are not supported".into());
            }
            let previous = if place.moved {
                self.items.remove(&place.depth)
            } else {
                None
            };
            let replaced = place.character.filter(|&character| {
                previous.as_ref().and_then(|item| item.character) != Some(character)
            });
            let mut item = match (replaced, previous) {
                (Some(character), previous) => {
                    let mut item = Item {
                        character: Some(character),
                        matrix: previous.as_ref().map_or(IDENTITY, |item| item.matrix),
                        cx: previous.as_ref().map_or(NO_CX, |item| item.cx),
                        blend: previous.as_ref().map_or(1, |item| item.blend),
                        instance: None,
                        fresh: false,
                        name: None,
                    };
                    if let Character::Sprite(sprite) = movie.character(character as u32)? {
                        let mut child = Instance::new(sprite.clone());
                        child.cropped = self.cropped;
                        child.clip = self.clip.clone();
                        child.advance(movie, sink)?;
                        let start = self.clip.as_ref().and_then(|clip| clip.start_label.as_deref());
                        if let Some(target) = start.and_then(|label| child.timeline.label(label)) {
                            child.jump(movie, target, sink)?;
                        }
                        item.instance = Some(child);
                        item.fresh = true;
                    }
                    item
                }
                (None, Some(previous)) => previous,
                (None, None) => Item {
                    character: None,
                    matrix: IDENTITY,
                    cx: NO_CX,
                    blend: 1,
                    instance: None,
                    fresh: false,
                    name: None,
                },
            };
            if let Some(matrix) = place.matrix {
                item.matrix = matrix;
            }
            if let Some(cx) = place.cx {
                item.cx = cx;
            }
            if let Some(blend) = place.blend {
                item.blend = blend;
            }
            self.items.insert(place.depth, item);
        }
        Ok(())
    }

    pub fn quads(
        &self,
        movie: &Movie,
        matrix: &Matrix,
        cx: &CxForm,
        blend: u8,
        out: &mut Vec<Quad>,
    ) -> Result<(), String> {
        self.quads_projected(movie, matrix, cx, blend, None, out)
    }

    fn quads_projected(
        &self,
        movie: &Movie,
        matrix: &Matrix,
        cx: &CxForm,
        blend: u8,
        projection: Option<std::rc::Rc<Projection>>,
        out: &mut Vec<Quad>,
    ) -> Result<(), String> {
        for item in self.items.values() {
            let m = mat_mul(matrix, &item.matrix);
            let c = cx_mul(cx, &item.cx);
            let turned = self
                .clip
                .as_ref()
                .zip(item.name.as_ref())
                .and_then(|(clip, name)| {
                    clip.y_rotation
                        .iter()
                        .find(|(known, _)| *known == name)
                        .map(|(_, degrees)| *degrees)
                });
            let p = match turned {
                Some(degrees) => Some(std::rc::Rc::new(y_rotation(
                    m[4],
                    degrees,
                    projection.clone(),
                ))),
                None => projection.clone(),
            };
            let blend = if item.blend == BLEND_ADD {
                BLEND_ADD
            } else {
                blend
            };
            let character = item
                .character
                .ok_or("display list item without character")?;
            let start = out.len();
            match movie.character(character as u32)? {
                Character::Sprite(_) => {
                    if let Some(child) = &item.instance {
                        child.quads_projected(movie, &m, &c, blend, p, out)?;
                    }
                    continue;
                }
                Character::Shape(shape) if self.clip.is_some() => {
                    let rows = self.clip.as_ref().is_some_and(|clip| clip.rows.contains(&(character as u32)));
                    clip_shape_quads(movie, character, rows, shape, &m, &c, blend, out)?
                }
                Character::Shape(shape) if self.cropped => {
                    cropped_shape_quads(movie, shape, &m, &c, blend, out)?
                }
                Character::Shape(shape) => shape_quads(movie, shape, &m, &c, blend, out)?,
                _ => {}
            }
            if let Some(p) = &p {
                for quad in &mut out[start..] {
                    quad.projection = Some(p.clone());
                }
            }
        }
        Ok(())
    }
}

/// Corner map for a clip turned about its vertical axis through stage x = origin_x, seen in perspective
/// (Scaleform's default _perspfov 55 on the 1920x1080 stage).
pub fn y_rotation(
    origin_x: f64,
    degrees: f64,
    outer: Option<std::rc::Rc<Projection>>,
) -> Projection {
    const STAGE_W: f64 = 1920.0;
    const STAGE_H: f64 = 1080.0;
    let a = degrees.to_radians();
    let f = STAGE_W / 2.0 / (55.0f64.to_radians() / 2.0).tan();
    Box::new(move |x, y| {
        let dx = x - origin_x;
        // Scaleform DisplayObjectBase::UpdateTransform3D uses Z = -X*sin(YRotation).
        let z = -dx * a.sin();
        let s = f / (f + z);
        let x = STAGE_W / 2.0 + (origin_x + dx * a.cos() - STAGE_W / 2.0) * s;
        let y = STAGE_H / 2.0 + (y - STAGE_H / 2.0) * s;
        match &outer {
            Some(outer) => outer(x, y),
            None => (x, y),
        }
    })
}

#[cfg(test)]
mod projection_tests {
    use super::*;

    #[test]
    fn quality_raster_preserves_source_detail_and_movie_layout() {
        let source = Image::from_rgba(64, 32, (0..64 * 32).flat_map(|i| {
            [if i % 2 == 0 { 0 } else { 255 }, (i / 64) as u8, 0, 255]
        }).collect());
        let standard = stage_texture_quality(&source, 64.0, 32.0, super::super::Quality::Standard);
        let high = stage_texture_quality(&source, 64.0, 32.0, super::super::Quality::High);
        assert_eq!((standard.width, standard.height), (32, 16));
        assert_eq!((high.width, high.height), (64, 32));
        assert_eq!(high.data, source.data);
        assert_eq!(standard.data, stage_texture(&source, 64.0, 32.0).data);
        assert_ne!(high.data, standard.resize(64, 32, Filter::Lanczos).data);
        let frames = vec![vec![Quad { bitmap: Bitmap::Id(1), blend: 1, matrix: IDENTITY,
            width: 64.0, height: 32.0, cx: NO_CX, projection: None, crop: None }]];
        let low_movie = write_movie(60.0, &frames, &[7], &mut |_| Ok(standard.clone())).unwrap();
        let high_movie = write_movie(60.0, &frames, &[7], &mut |_| Ok(high.clone())).unwrap();
        assert_eq!(&low_movie[24 + 4 + standard.data.len()..],
                   &high_movie[24 + 4 + high.data.len()..]);
    }

    #[test]
    fn y_rotation_matches_native_matrix_projection() {
        let focal = 960.0 / (55.0_f64.to_radians() * 0.5).tan();
        for degrees in [-50.0_f64, -35.0, 0.0, 20.0, 50.0] {
            let angle = degrees.to_radians();
            let project = y_rotation(400.0, degrees, None);
            for (x, y) in [(0.0, 0.0), (400.0, 540.0), (1200.0, 1080.0)] {
                let local_x = x - 400.0;
                let eye_z = focal - local_x * angle.sin();
                let expected_x = 960.0 + focal * (400.0 + local_x * angle.cos() - 960.0) / eye_z;
                let expected_y = 540.0 + focal * (y - 540.0) / eye_z;
                let actual = project(x, y);
                assert!((actual.0 - expected_x).abs() < 1e-9);
                assert!((actual.1 - expected_y).abs() < 1e-9);
            }
        }
    }
}

/// Clip.shape_quads: a single solid fill (a dim layer) becomes a white 8x8 quad tinted by the fill colour, or with
/// `rows` the rasterized shape's row pattern (`Bitmap::Name("rows<id>")`, see `shape_rows`).
#[allow(clippy::too_many_arguments)]
fn clip_shape_quads(
    movie: &Movie,
    character: u16,
    rows: bool,
    shape: &Shape,
    m: &Matrix,
    c: &CxForm,
    blend: u8,
    out: &mut Vec<Quad>,
) -> Result<(), String> {
    if rows {
        let [x0, x1, y0, y1] = shape.bounds;
        let height = shape_rows(movie, character)?.height as f64;
        out.push(Quad {
            bitmap: Bitmap::Name(format!("rows{character}")),
            blend,
            matrix: mat_mul(m, &[(x1 - x0) / 8.0, 0.0, 0.0, (y1 - y0) / height, x0, y0]),
            width: 8.0,
            height,
            cx: *c,
            projection: None,
            crop: None,
        });
        return Ok(());
    }
    if let [Fill::Solid(color)] = shape.fills.as_slice() {
        let [x0, x1, y0, y1] = shape.bounds;
        let colour = color.map(|v| v as f64 / 255.0);
        out.push(Quad {
            bitmap: Bitmap::Name("solid".into()),
            blend,
            matrix: mat_mul(m, &[(x1 - x0) / 8.0, 0.0, 0.0, (y1 - y0) / 8.0, x0, y0]),
            width: 8.0,
            height: 8.0,
            cx: CxForm {
                mul: [0, 1, 2, 3].map(|i| c.mul[i] * colour[i]),
                add: c.add,
            },
            projection: None,
            crop: None,
        });
        return Ok(());
    }
    shape_quads(movie, shape, m, c, blend, out)
}

/// A solid shape's middle column, rasterized at view resolution and repeated 8 pixels wide.
pub fn shape_rows(movie: &Movie, character: u16) -> Result<Image, String> {
    let full = super::menu::rasterize_solids(movie, character)?;
    let column = full.width / 2;
    let mut data = Vec::with_capacity(8 * full.height * 4);
    for row in 0..full.height {
        let at = (row * full.width + column) * 4;
        for _ in 0..8 {
            data.extend_from_slice(&full.data[at..at + 4]);
        }
    }
    Ok(Image::from_rgba(8, full.height, data))
}

/// Bitmap-filled quads of a shape (Instance.shape_quads).
pub fn shape_quads(
    movie: &Movie,
    shape: &Shape,
    m: &Matrix,
    c: &CxForm,
    blend: u8,
    out: &mut Vec<Quad>,
) -> Result<(), String> {
    for fill in &shape.fills {
        let Fill::Bitmap {
            bitmap, matrix: f, ..
        } = fill
        else {
            continue;
        };
        if *bitmap == 65535 {
            continue;
        }
        let image = movie
            .images
            .get(&(*bitmap as u32))
            .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))?;
        let fm = mat_mul(
            m,
            &[
                f[0] / 20.0,
                f[1] / 20.0,
                f[2] / 20.0,
                f[3] / 20.0,
                f[4],
                f[5],
            ],
        );
        out.push(Quad {
            bitmap: Bitmap::Id(*bitmap as u32),
            blend,
            matrix: fm,
            width: image.width as f64,
            height: image.height as f64,
            cx: *c,
            projection: None,
            crop: None,
        });
    }
    Ok(())
}

/// CroppedInstance.shape_quads: bitmap fills clipped to the shape bounds (atlas cells), as texel rectangles.
pub fn cropped_shape_quads(
    movie: &Movie,
    shape: &Shape,
    m: &Matrix,
    c: &CxForm,
    blend: u8,
    out: &mut Vec<Quad>,
) -> Result<(), String> {
    let [bx0, bx1, by0, by1] = shape.bounds;
    for fill in &shape.fills {
        let Fill::Bitmap {
            bitmap, matrix: f, ..
        } = fill
        else {
            continue;
        };
        if *bitmap == 65535 {
            continue;
        }
        let image = movie
            .images
            .get(&(*bitmap as u32))
            .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))?;
        let (a, d, tx, ty) = (f[0] / 20.0, f[3] / 20.0, f[4], f[5]);
        let sorted = |p: f64, q: f64| if q < p { (q, p) } else { (p, q) };
        let (u0, u1) = sorted((bx0 - tx) / a, (bx1 - tx) / a);
        let (v0, v1) = sorted((by0 - ty) / d, (by1 - ty) / d);
        let (u0, v0) = (py_round(u0).max(0), py_round(v0).max(0));
        let u1 = py_round(u1).min(image.width as i64);
        let v1 = py_round(v1).min(image.height as i64);
        if u1 <= u0 || v1 <= v0 {
            continue;
        }
        let fm = mat_mul(m, &[a, 0.0, 0.0, d, tx + a * u0 as f64, ty + d * v0 as f64]);
        out.push(Quad {
            bitmap: Bitmap::Id(*bitmap as u32),
            blend,
            matrix: fm,
            width: (u1 - u0) as f64,
            height: (v1 - v0) as f64,
            cx: *c,
            projection: None,
            crop: Some([u0, v0, u1, v1]),
        });
    }
    Ok(())
}

/// RawData of a SwfMovie export, parsed.
pub fn movie_of(package: &Package, path: &str) -> Result<Movie, String> {
    let mut index = package
        .lookup(path)
        .ok_or_else(|| format!("{path} not found"))?;
    // A group package can share the movie's path (Map04_MiB_Persistent00's SpwImage05.SpwImage05).
    if package.class_of(package.export(index)) != "SwfMovie" {
        if let Some(found) = (1..=package.exports.len() as i32).find(|&i| {
            package.class_of(package.export(i)) == "SwfMovie" && package.full_path(i) == path
        }) {
            index = found;
        }
    }
    let (props, _) = package.read_object(index)?;
    let Some(Value::Raw(_, raw)) = props.get("RawData") else {
        return Err(format!("{path} has no RawData"));
    };
    let length =
        i32::from_le_bytes(raw.get(..4).ok_or("empty RawData")?.try_into().unwrap()) as usize;
    Movie::parse(raw.get(4..4 + length).ok_or("truncated RawData")?)
}

/// Straight-alpha RGBA of a texture's largest mip.
pub fn texture_rgba(package: &Package, cooked: &Path, name: &str) -> Result<Image, String> {
    let index = package
        .lookup(name)
        .ok_or_else(|| format!("texture {name} not found"))?;
    let texture = Texture::read(package, index, cooked)?;
    let mip = texture
        .mip(package, 4096)?
        .ok_or_else(|| format!("texture {name} has no data"))?;
    let (width, height) = (mip.width as usize, mip.height as usize);
    if texture.format == "PF_A8R8G8B8" {
        let data = mip
            .data
            .chunks_exact(4)
            .flat_map(|p| [p[2], p[1], p[0], p[3]])
            .collect();
        return Ok(Image::from_rgba(width, height, data));
    }
    Ok(Image::from_rgba(
        width,
        height,
        decode_dxt(&mip.data, width, height, &texture.format),
    ))
}

/// Python `round()` (half to even) to an integer.
pub fn py_round(value: f64) -> i64 {
    value.round_ties_even() as i64
}

/// Python `Path(file).stem`.
pub fn stem(file: &str) -> &str {
    let name = file.rsplit('/').next().unwrap_or(file);
    match name.rfind('.') {
        Some(dot) if dot > 0 => &name[..dot],
        _ => name,
    }
}

/// Lanczos-resized stage bitmap: textures are stored at half resolution, 8-texel rows for linear GXM.
pub fn stage_texture(image: &Image, width: f64, height: f64) -> Image {
    stage_texture_quality(image, width, height, super::Quality::Standard)
}

pub fn stage_texture_quality(image: &Image, width: f64, height: f64, quality: super::Quality) -> Image {
    if quality.raster_scale() > 1 {
        let w = (py_round(width / 8.0) * 8).max(8) as usize;
        let h = py_round(height).max(4) as usize;
        return image.resize(w, h, Filter::Lanczos);
    }
    let w = (py_round(width * STAGE_SCALE / 8.0) * 8).max(8) as usize;
    let h = py_round(height * STAGE_SCALE).max(4) as usize;
    image.to_rgba().resize(w, h, Filter::Lanczos)
}

/// Python `max(a, b)`: keeps `a` unless `b` is strictly greater (so -0.0 survives `max(-0.0, 0.0)`).
pub fn py_max(a: f64, b: f64) -> f64 {
    if b > a {
        b
    } else {
        a
    }
}

/// Python `min(a, b)`.
pub fn py_min(a: f64, b: f64) -> f64 {
    if b < a {
        b
    } else {
        a
    }
}

/// MN9U file from flattened frames; `texture` returns the straight-alpha RGBA image to store.
pub fn write_movie(
    rate: f64,
    frames: &[Vec<Quad>],
    events: &[u32],
    texture: &mut dyn FnMut(&Bitmap) -> Result<Image, String>,
) -> Result<Vec<u8>, String> {
    let mut bitmaps: Vec<Bitmap> = Vec::new();
    for quad in frames.iter().flatten() {
        if !bitmaps.contains(&quad.bitmap) {
            bitmaps.push(quad.bitmap.clone());
        }
    }
    bitmaps.sort_by_key(Bitmap::sort_key);
    let mut textures = Vec::new();
    for bitmap in &bitmaps {
        let image = texture(bitmap)?;
        if image.channels != 4 {
            return Err("movie textures must be RGBA".into());
        }
        let data = image
            .data
            .chunks_exact(4)
            .flat_map(|p| {
                let alpha = p[3] as f32 / 255.0;
                [
                    (p[0] as f32 * alpha + 0.5) as u8,
                    (p[1] as f32 * alpha + 0.5) as u8,
                    (p[2] as f32 * alpha + 0.5) as u8,
                    (p[3] as f32 + 0.5) as u8,
                ]
            })
            .collect::<Vec<u8>>();
        textures.push((image.width, image.height, data));
    }
    let mut quads = Vec::new();
    let mut ranges = Vec::new();
    let mut quad_count = 0u32;
    for frame in frames {
        let first = quad_count;
        for quad in frame {
            let m = quad.matrix;
            let mut corners = Vec::with_capacity(8);
            for (x, y) in [
                (0.0, 0.0),
                (quad.width, 0.0),
                (quad.width, quad.height),
                (0.0, quad.height),
            ] {
                let mut sx = m[0] * x + m[2] * y + m[4];
                let mut sy = m[1] * x + m[3] * y + m[5];
                if let Some(projection) = &quad.projection {
                    (sx, sy) = projection(sx, sy);
                }
                corners.push(sx * STAGE_SCALE);
                corners.push(sy * STAGE_SCALE + STAGE_OFFSET_Y);
            }
            let (mul, add) = (quad.cx.mul, quad.cx.add);
            if mul[3] <= 0.0 && py_max(add[3], 0.0) <= 0.0 {
                continue;
            }
            let index = bitmaps
                .iter()
                .position(|bitmap| *bitmap == quad.bitmap)
                .unwrap();
            quads.push(index as u8);
            quads.push(if quad.blend == BLEND_ADD { 1 } else { 0 });
            quads.extend_from_slice(&[0, 0]);
            let floats = corners
                .into_iter()
                .chain(mul.iter().map(|&v| py_min(py_max(v, 0.0), 4.0)))
                .chain(
                    add[..3]
                        .iter()
                        .map(|&v| py_min(py_max(v / 255.0, 0.0), 1.0)),
                );
            for value in floats {
                quads.extend_from_slice(&(value as f32).to_le_bytes());
            }
            quad_count += 1;
        }
        ranges.push((first, quad_count - first));
    }
    let mut out = Vec::new();
    out.extend_from_slice(b"MN9U");
    for value in [1, textures.len() as u32, frames.len() as u32, quad_count] {
        out.extend_from_slice(&value.to_le_bytes());
    }
    out.extend_from_slice(&(rate as f32).to_le_bytes());
    for (width, height, data) in &textures {
        out.extend_from_slice(&(*width as u16).to_le_bytes());
        out.extend_from_slice(&(*height as u16).to_le_bytes());
        out.extend_from_slice(data);
    }
    for ((first, count), event) in ranges.iter().zip(events) {
        for value in [*first, *count, *event] {
            out.extend_from_slice(&value.to_le_bytes());
        }
    }
    out.extend_from_slice(&quads);
    Ok(out)
}

/// Plays the root timeline from its first frame, one flattened quad list per 60 fps tick, until `done`
/// returns true for a tick's event bits.
pub fn play(
    movie: &Movie,
    events_of: &dyn Fn(&str) -> u32,
    done: &dyn Fn(u32) -> bool,
    limit: usize,
) -> Result<(Vec<Vec<Quad>>, Vec<u32>), String> {
    let mut root = Instance::new(std::rc::Rc::new(movie.root.clone()));
    let mut frames = Vec::new();
    let mut events = Vec::new();
    let mut sink = Vec::new();
    loop {
        sink.clear();
        root.advance(movie, &mut sink)?;
        let mut out = Vec::new();
        root.quads(movie, &IDENTITY, &NO_CX, 1, &mut out)?;
        frames.push(out);
        let bits = events_of(&sink.join(" "));
        events.push(bits);
        if done(bits) {
            break;
        }
        if frames.len() > limit {
            return Err("movie never ended".into());
        }
    }
    Ok((frames, events))
}
