//! Pause, options, confirmation, tips, file select and guide artwork -> menu.bin, and the options background
//! -> wallpaper.bin (export_menu.py). `flatten`, `rasterize_solids` and the piece builder are shared with other
//! UI exporters.

use std::collections::HashMap;
use std::path::Path;
use std::rc::Rc;

use super::message::{placements, premultiply, sorted_placements, timeline_of};
use super::movie::{
    cx_mul, mat_mul, movie_of, py_max, py_min, py_round, stage_texture_quality, stem, texture_rgba,
    write_movie, Bitmap, Instance,
};
use super::Context;
use crate::image::{Filter, Image};
use crate::swf::{Character, CxForm, Fill, Matrix, Movie, Place, IDENTITY, NO_CX};
use crate::ue3::assets::Texture;
use crate::ue3::dxt::encode_dxt1;
use crate::ue3::{Package, Value};

/// Stage pixel -> view pixel.
pub const S: f64 = 0.5;
/// 1080 stage rows centred in 544 view rows.
pub const OFFSET_Y: f64 = 2.0;
const ATLAS_WIDTH: usize = 512;
/// Tip pictures: unpacked in the VPK, so the game can read the one a tip page shows.
pub const TIP_PICTURES: &str = "tip-pictures.dxt";
const TIP_PICTURE: (usize, usize) = (512, 256);
const EXTRA_CHARS: &str = "①②③④⑤＋・※\u{3000}【】、《》←↑→↓";
/// Must match src/menu_art.h menu_token_name.
const TOKENS: [&str; 20] = [
    "Attack",
    "Jump",
    "Dash",
    "ActionShift",
    "DK",
    "DKUp",
    "DKDown",
    "DKLeftRight",
    "LS",
    "LSUp",
    "LSDown",
    "LSLeftRight",
    "LT",
    "RT",
    "SelectFormUp",
    "SelectFormDown",
    "ChangeForm",
    "UseLifeStock",
    "Barrier",
    "Start",
];
const HIGHLIGHT: u32 = 0xff9600;
const SHINE_ADD: [f64; 4] = [192.0, 63.0, 25.0, 0.0];
const LABEL_TAB: f64 = 22.8;
const LABEL_ROW: f64 = 22.8;
const LABEL_BUTTON: f64 = 24.7;
const LABEL_TIP: f64 = 19.0;
const SIZES: [f64; 7] = [19.0, 22.8, 24.0, 24.7, 25.0, 28.0, 30.0];

fn label_font(size: f64) -> i32 {
    SIZES.iter().position(|known| *known == size).unwrap() as i32
}

/// What a flattened quad shows: a SWF bitmap, or the rasterised solid fills of a shape.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum Source {
    Bitmap(u32),
    Solid(u16),
}

#[derive(Debug, Clone, Copy)]
pub struct Item {
    pub source: Source,
    pub matrix: Matrix,
    pub width: f64,
    pub height: f64,
    pub cx: CxForm,
}

fn fill_matrix(f: &Matrix) -> Matrix {
    [
        f[0] / 20.0,
        f[1] / 20.0,
        f[2] / 20.0,
        f[3] / 20.0,
        f[4],
        f[5],
    ]
}

/// Per-child frames of a flatten call: `(name, Some(frame))` shows that child at a frame, `(name, None)` hides it.
pub type ChildFrames<'a> = &'a [(&'a str, Option<usize>)];

/// Bitmap and solid-fill quads of a character's display list at a frame (children at `frames[name]` or 0; only
/// the first level).
pub fn flatten(
    movie: &Movie,
    cid: u16,
    m: &Matrix,
    cx: &CxForm,
    frame: usize,
    frames: ChildFrames,
) -> Result<Vec<Item>, String> {
    let mut out = Vec::new();
    flatten_into(movie, cid, m, cx, frame, frames, &mut out)?;
    Ok(out)
}

fn flatten_into(
    movie: &Movie,
    cid: u16,
    m: &Matrix,
    cx: &CxForm,
    frame: usize,
    frames: ChildFrames,
    out: &mut Vec<Item>,
) -> Result<(), String> {
    match movie.character(cid as u32)? {
        Character::Shape(shape) => {
            for fill in &shape.fills {
                if let Fill::Bitmap {
                    bitmap, matrix: f, ..
                } = fill
                {
                    if *bitmap != 65535 {
                        let image = movie
                            .images
                            .get(&(*bitmap as u32))
                            .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))?;
                        out.push(Item {
                            source: Source::Bitmap(*bitmap as u32),
                            matrix: mat_mul(m, &fill_matrix(f)),
                            width: image.width as f64,
                            height: image.height as f64,
                            cx: *cx,
                        });
                    }
                }
            }
            if shape
                .fills
                .iter()
                .any(|fill| matches!(fill, Fill::Solid(_)))
                || movie.shape_lines(cid as u32).is_ok_and(|lines| !lines.is_empty())
            {
                let [x0, x1, y0, y1] = shape.bounds;
                out.push(Item {
                    source: Source::Solid(cid),
                    matrix: mat_mul(m, &[1.0, 0.0, 0.0, 1.0, x0, y0]),
                    width: x1 - x0,
                    height: y1 - y0,
                    cx: *cx,
                });
            }
        }
        Character::Sprite(timeline) => {
            for (_, place) in sorted_placements(timeline, frame) {
                let Some(character) = place.character else {
                    continue;
                };
                let wanted = place.name.as_deref().and_then(|name| {
                    frames
                        .iter()
                        .find(|(known, _)| *known == name)
                        .map(|(_, f)| *f)
                });
                let child_frame = match wanted {
                    Some(None) => continue,
                    Some(Some(f)) => f,
                    None => 0,
                };
                flatten_into(
                    movie,
                    character,
                    &mat_mul(m, &place.matrix.unwrap_or(IDENTITY)),
                    &cx_mul(cx, &place.cx.unwrap_or(NO_CX)),
                    child_frame,
                    &[],
                    out,
                )?;
            }
        }
        _ => {}
    }
    Ok(())
}

/// RGBA image (straight alpha) of a shape's solid fills over its bounds, at view resolution, 4x4 supersampled.
/// numpy float32/float64 promotion is mirrored step by step.
pub fn rasterize_solids(movie: &Movie, cid: u16) -> Result<Image, String> {
    let (fills, runs) = movie.shape_edges(cid as u32)?;
    let Character::Shape(shape) = movie.character(cid as u32)? else {
        return Err(format!("character {cid} is not a shape"));
    };
    let [x0, x1, y0, y1] = shape.bounds;
    let w = (((x1 - x0) * S).ceil() as i64).max(1) as usize;
    let h = (((y1 - y0) * S).ceil() as i64).max(1) as usize;
    const SS: usize = 4;
    let mut rgba = vec![[0f32; 4]; w * h];
    let ys: Vec<f64> = (0..h * SS)
        .map(|i| y0 + (i as f64 + 0.5) / (SS as f64 * S))
        .collect();
    let xs: Vec<f64> = (0..w * SS)
        .map(|i| x0 + (i as f64 + 0.5) / (SS as f64 * S))
        .collect();
    for (k, fill) in fills.iter().enumerate() {
        let index = k + 1;
        let Fill::Solid(color) = fill else {
            continue;
        };
        let mut segments = Vec::new();
        for (f0, f1, points) in &runs {
            if (index == *f0 || index == *f1) && f0 != f1 {
                for pair in points.windows(2) {
                    segments.push((pair[0], pair[1]));
                }
            }
        }
        if segments.is_empty() {
            continue;
        }
        let mut cover = vec![false; h * SS * w * SS];
        let mut cross = Vec::new();
        for (row, &y) in ys.iter().enumerate() {
            cross.clear();
            for &((ax, ay), (bx, by)) in &segments {
                if (ay <= y) != (by <= y) {
                    cross.push(ax + (y - ay) * (bx - ax) / (by - ay));
                }
            }
            if cross.is_empty() {
                continue;
            }
            cross.sort_by(|a, b| a.partial_cmp(b).unwrap());
            let line = &mut cover[row * w * SS..(row + 1) * w * SS];
            for pair in cross.chunks_exact(2) {
                for (covered, &x) in line.iter_mut().zip(&xs) {
                    if x >= pair[0] && x < pair[1] {
                        *covered = !*covered;
                    }
                }
            }
        }
        let colour = color.map(|c| c as f32 / 255.0f32);
        for py in 0..h {
            for px in 0..w {
                let mut count = 0u32;
                for sy in 0..SS {
                    for sx in 0..SS {
                        if cover[(py * SS + sy) * w * SS + px * SS + sx] {
                            count += 1;
                        }
                    }
                }
                let alpha = count as f64 / (SS * SS) as f64;
                let a = alpha * colour[3] as f64;
                let p = &mut rgba[py * w + px];
                for c in 0..3 {
                    p[c] = (p[c] as f64 * (1.0 - a) + colour[c] as f64 * a) as f32;
                }
                p[3] = (p[3] as f64 * (1.0 - a) + a) as f32;
            }
        }
    }
    // strokes: union of capsules around each segment (hairlines one view pixel wide), drawn over the fills
    for (width, color, points) in movie.shape_lines(cid as u32)? {
        let half = (width * 0.5).max(0.5 / S);
        let mut cover = vec![false; h * SS * w * SS];
        for pair in points.windows(2) {
            let ((ax, ay), (bx, by)) = (pair[0], pair[1]);
            let (dx, dy) = (bx - ax, by - ay);
            let length2 = dx * dx + dy * dy;
            let row0 = ys.partition_point(|&y| y < ay.min(by) - half);
            let row1 = ys.partition_point(|&y| y <= ay.max(by) + half);
            let col0 = xs.partition_point(|&x| x < ax.min(bx) - half);
            let col1 = xs.partition_point(|&x| x <= ax.max(bx) + half);
            for row in row0..row1 {
                for col in col0..col1 {
                    let (px, py) = (xs[col] - ax, ys[row] - ay);
                    let t = if length2 > 0.0 { ((px * dx + py * dy) / length2).clamp(0.0, 1.0) } else { 0.0 };
                    let (ex, ey) = (px - t * dx, py - t * dy);
                    if ex * ex + ey * ey <= half * half {
                        cover[row * w * SS + col] = true;
                    }
                }
            }
        }
        let colour = color.map(|c| c as f32 / 255.0f32);
        for py in 0..h {
            for px in 0..w {
                let mut count = 0u32;
                for sy in 0..SS {
                    for sx in 0..SS {
                        if cover[(py * SS + sy) * w * SS + px * SS + sx] {
                            count += 1;
                        }
                    }
                }
                let a = count as f64 / (SS * SS) as f64 * colour[3] as f64;
                let p = &mut rgba[py * w + px];
                for c in 0..3 {
                    p[c] = (p[c] as f64 * (1.0 - a) + colour[c] as f64 * a) as f32;
                }
                p[3] = (p[3] as f64 * (1.0 - a) + a) as f32;
            }
        }
    }
    let mut data = Vec::with_capacity(w * h * 4);
    for p in &rgba {
        let alpha = p[3];
        for &channel in &p[..3] {
            let value = if alpha > 0.0 {
                channel / alpha.max(1e-6f32)
            } else {
                0.0
            };
            data.push((value * 255.0f32 + 0.5f32) as u8);
        }
        data.push((alpha * 255.0f32 + 0.5f32) as u8);
    }
    Ok(Image::from_rgba(w, h, data))
}

/// Texture records: (w, h, format 8 = RGBA8 premultiplied / 1 = DXT1, data).
#[derive(Default)]
pub struct Records {
    pub records: Vec<(usize, usize, u32, Vec<u8>)>,
}

impl Records {
    /// Identical images (e.g. the options and file select backdrops) share one record.
    fn push(&mut self, record: (usize, usize, u32, Vec<u8>)) -> usize {
        if let Some(index) = self.records.iter().position(|r| *r == record) {
            return index;
        }
        self.records.push(record);
        self.records.len() - 1
    }

    pub fn add_rgba(&mut self, image: &Image) -> usize {
        let image = premultiply(image);
        self.push((image.width, image.height, 8, image.data))
    }

    pub fn add_dxt1(&mut self, image: &Image) -> usize {
        let rgb: Vec<f32> = image
            .data
            .chunks_exact(image.channels)
            .flat_map(|p| [p[0], p[1], p[2]].map(|v| v as f32 / 255.0f32))
            .collect();
        let data = encode_dxt1(&rgb, image.width, image.height);
        self.push((image.width, image.height, 1, data))
    }

    pub fn write(&self, out: &mut Vec<u8>) {
        for (w, h, format, data) in &self.records {
            out.extend((*w as u16).to_le_bytes());
            out.extend((*h as u16).to_le_bytes());
            out.extend(format.to_le_bytes());
            out.extend((data.len() as u32).to_le_bytes());
            out.extend(data);
        }
    }
}

/// Quad filter on the four stage-space corners (TL TR BR BL).
pub type Keep<'a> = &'a dyn Fn(&[(f64, f64); 4]) -> bool;

/// Pieces (named quad lists), spots and textures of menu-style artwork.
pub struct Builder<'c> {
    pub context: &'c Context,
    pub textures: Records,
    pub index: HashMap<(String, Source), usize>,
    movies: Vec<(String, String, Rc<Movie>)>,
    pub pieces: Vec<u8>,
    pub piece_count: usize,
    pub quads: Vec<u8>,
    pub quad_count: usize,
    pub spots: Vec<u8>,
    pub spot_count: usize,
}

fn fixed_name(name: &str, size: usize) -> Vec<u8> {
    let mut out = vec![0u8; size];
    let bytes = name.as_bytes();
    let count = bytes.len().min(size);
    out[..count].copy_from_slice(&bytes[..count]);
    out
}

impl<'c> Builder<'c> {
    pub fn new(context: &'c Context) -> Self {
        Self {
            context,
            textures: Records::default(),
            index: HashMap::new(),
            movies: Vec::new(),
            pieces: Vec::new(),
            piece_count: 0,
            quads: Vec::new(),
            quad_count: 0,
            spots: Vec::new(),
            spot_count: 0,
        }
    }

    /// The `{key}.{key}` movie of a package, loaded once per key.
    pub fn movie(&mut self, key: &str, package: &str) -> Result<Rc<Movie>, String> {
        if let Some((_, _, movie)) = self.movies.iter().find(|(known, _, _)| known == key) {
            return Ok(movie.clone());
        }
        let pkg = self.context.resolver.package(package)?;
        let movie = Rc::new(movie_of(&pkg, &format!("{key}.{key}"))?);
        self.movies
            .push((key.to_owned(), package.to_owned(), movie.clone()));
        Ok(movie)
    }

    fn loaded(&self, key: &str) -> Result<(&str, Rc<Movie>), String> {
        self.movies
            .iter()
            .find(|(known, _, _)| known == key)
            .map(|(_, package, movie)| (package.as_str(), movie.clone()))
            .ok_or_else(|| format!("movie {key} not loaded"))
    }

    pub fn bitmap(&mut self, key: &str, source: Source) -> Result<usize, String> {
        let index_key = (key.to_owned(), source);
        if let Some(&index) = self.index.get(&index_key) {
            return Ok(index);
        }
        let (package_name, movie) = self.loaded(key)?;
        let mut image = match source {
            Source::Solid(cid) => rasterize_solids(&movie, cid)?,
            Source::Bitmap(bitmap) => {
                let info = movie
                    .images
                    .get(&bitmap)
                    .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))?;
                let package = self.context.resolver.package(package_name)?;
                let rgba = texture_rgba(
                    &package,
                    &self.context.source.cooked,
                    &format!("{key}.{}", stem(&info.file)),
                )?;
                stage_texture_quality(&rgba, info.width as f64, info.height as f64, self.context.quality)
            }
        };
        if image.width % 8 != 0 {
            image = image.resize(image.width.div_ceil(8) * 8, image.height, Filter::Lanczos);
        }
        let index = self.textures.add_rgba(&image);
        self.index.insert(index_key, index);
        Ok(index)
    }

    /// Quads of flattened items, stage coordinates relative to the piece origin -> view pixels. `keep(corners)`
    /// filters quads; `alpha` overrides the colour transform's alpha multiplier.
    pub fn piece_with(
        &mut self,
        name: &str,
        key: &str,
        items: &[Item],
        keep: Option<Keep>,
        alpha: Option<f64>,
    ) -> Result<(), String> {
        let first = self.quad_count;
        for item in items {
            let m = item.matrix;
            let (w, h) = (item.width, item.height);
            let corners = [(0.0, 0.0), (w, 0.0), (w, h), (0.0, h)]
                .map(|(x, y)| (m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]));
            if keep.is_some_and(|keep| !keep(&corners)) {
                continue;
            }
            let mut mul = item.cx.mul;
            if let Some(alpha) = alpha {
                mul[3] = alpha;
            }
            let add = item.cx.add;
            if mul[3] <= 0.0 && add[3] <= 0.0 {
                continue;
            }
            let texture = self.bitmap(key, item.source)? as i32;
            self.quads.extend(texture.to_le_bytes());
            for (x, y) in corners {
                self.quads.extend(((x * S) as f32).to_le_bytes());
                self.quads.extend(((y * S) as f32).to_le_bytes());
            }
            for value in [0.0f32, 0.0, 1.0, 1.0] {
                self.quads.extend(value.to_le_bytes());
            }
            for value in mul {
                self.quads
                    .extend((py_min(py_max(value, 0.0), 4.0) as f32).to_le_bytes());
            }
            for value in &add[..3] {
                self.quads
                    .extend((py_min(py_max(value / 255.0, 0.0), 1.0) as f32).to_le_bytes());
            }
            self.quad_count += 1;
        }
        if self.quad_count == first {
            return Err(format!("piece {name}: no quads"));
        }
        self.pieces.extend(fixed_name(name, 24));
        self.pieces.extend((first as u32).to_le_bytes());
        self.pieces
            .extend(((self.quad_count - first) as u32).to_le_bytes());
        self.piece_count += 1;
        Ok(())
    }

    pub fn piece(&mut self, name: &str, key: &str, items: &[Item]) -> Result<(), String> {
        self.piece_with(name, key, items, None, None)
    }

    /// Stage position -> view: absolute when the name starts with '@' (placed through `frame`, e.g. the options
    /// window), else relative to a piece origin.
    #[allow(clippy::too_many_arguments)] // Mirrors Builder.spot of export_menu.py.
    pub fn spot(
        &mut self,
        name: &str,
        x: f64,
        y: f64,
        width: f64,
        align: i32,
        font: i32,
        frame: Option<&Matrix>,
    ) {
        let absolute = name.starts_with('@');
        let (x, y) = match frame {
            Some(f) => (f[0] * x + f[2] * y + f[4], f[1] * x + f[3] * y + f[5]),
            None => (x, y),
        };
        self.spots
            .extend(fixed_name(name.trim_start_matches('@'), 24));
        let y = y * S + if absolute { OFFSET_Y } else { 0.0 };
        for value in [x * S, y, width * S] {
            self.spots.extend((value as f32).to_le_bytes());
        }
        self.spots.extend(align.to_le_bytes());
        self.spots.extend(font.to_le_bytes());
        self.spot_count += 1;
    }

    /// A position-only spot.
    pub fn at(&mut self, name: &str, x: f64, y: f64) {
        self.spot(name, x, y, 0.0, 0, -1, None);
    }

    /// A position-only spot through a frame matrix.
    pub fn at_in(&mut self, name: &str, x: f64, y: f64, frame: &Matrix) {
        self.spot(name, x, y, 0.0, 0, -1, Some(frame));
    }

    /// Flash text field placed with matrix m: its text box (2 px gutter) as a spot.
    pub fn field(
        &mut self,
        name: &str,
        movie: &Movie,
        text_char: u16,
        m: &Matrix,
        font: i32,
    ) -> Result<(), String> {
        let Character::Text(t) = movie.character(text_char as u32)? else {
            return Err(format!("character {text_char} is not a text field"));
        };
        let [x0, x1, y0, _] = t.bounds;
        let x = m[4] + (x0 + 2.0) * m[0];
        let y = m[5] + (y0 + 2.0) * m[3];
        let align = match t.align {
            Some(a @ 0..=2) => a as i32,
            other => return Err(format!("{name}: unsupported text align {other:?}")),
        };
        self.spot(name, x, y, (x1 - x0 - 4.0) * m[0], align, font, None);
        Ok(())
    }
}

pub fn character(place: &Place) -> Result<u16, String> {
    place
        .character
        .ok_or_else(|| format!("placement at depth {} has no character", place.depth))
}

pub fn matrix(place: &Place) -> Result<Matrix, String> {
    place
        .matrix
        .ok_or_else(|| format!("placement at depth {} has no matrix", place.depth))
}

fn cx_of(place: &Place) -> Result<CxForm, String> {
    place
        .cx
        .ok_or_else(|| format!("placement at depth {} has no colour transform", place.depth))
}

/// First placement with this name (`next(p for p in ... if p.get('name') == name)`).
pub fn first_named<'a>(items: &'a [(u16, Place)], name: &str) -> Result<&'a Place, String> {
    items
        .iter()
        .map(|(_, place)| place)
        .find(|place| place.name.as_deref() == Some(name))
        .ok_or_else(|| format!("no placement named {name}"))
}

/// Last placement with this name (`{p.get('name'): p for p in ...}[name]`).
pub fn last_named<'a>(items: &'a [(u16, Place)], name: &str) -> Result<&'a Place, String> {
    items
        .iter()
        .rev()
        .map(|(_, place)| place)
        .find(|place| place.name.as_deref() == Some(name))
        .ok_or_else(|| format!("no placement named {name}"))
}

pub fn at_depth(items: &[(u16, Place)], depth: u16) -> Result<&Place, String> {
    items
        .iter()
        .find(|(known, _)| *known == depth)
        .map(|(_, place)| place)
        .ok_or_else(|| format!("nothing placed at depth {depth}"))
}

fn unnamed(items: &[(u16, Place)]) -> impl Iterator<Item = &Place> {
    items
        .iter()
        .map(|(_, place)| place)
        .filter(|place| place.name.is_none())
}

pub fn placed(movie: &Movie, cid: u16, frame: usize) -> Result<Vec<(u16, Place)>, String> {
    Ok(placements(timeline_of(movie, cid)?, frame))
}

fn is_kind(movie: &Movie, place: &Place, kind: fn(&Character) -> bool) -> bool {
    place
        .character
        .and_then(|cid| movie.character(cid as u32).ok())
        .is_some_and(kind)
}

/// Flattened placements: `flatten(p['char'], mat_mul(pre, matrix))`, or the bare matrix without `pre`.
/// `strict` mirrors `p['matrix']` (required) against `p.get('matrix', IDENTITY)`.
fn flatten_all<'p>(
    movie: &Movie,
    places: impl Iterator<Item = &'p Place>,
    pre: Option<&Matrix>,
    strict: bool,
) -> Result<Vec<Item>, String> {
    let mut out = Vec::new();
    for place in places {
        let m = if strict {
            matrix(place)?
        } else {
            place.matrix.unwrap_or(IDENTITY)
        };
        let m = pre.map_or(m, |pre| mat_mul(pre, &m));
        out.extend(flatten(movie, character(place)?, &m, &NO_CX, 0, &[])?);
    }
    Ok(out)
}

/// A button's 'over' shine: silhouette coloured SHINE_ADD, alpha 1 (the runtime animates it).
fn shine(
    b: &mut Builder,
    name: &str,
    key: &str,
    place: &Place,
    pre: &Matrix,
) -> Result<(), String> {
    let movie = b.loaded(key)?.1;
    let m = mat_mul(pre, &place.matrix.unwrap_or(IDENTITY));
    let cx = CxForm {
        mul: [0.0, 0.0, 0.0, 1.0],
        add: SHINE_ADD,
    };
    let items = flatten(&movie, character(place)?, &m, &cx, 0, &[])?;
    b.piece(name, key, &items)
}

/// up / over plates and shine of a Flash button sprite (labels up=0, over=10), relative to its origin (scaled by
/// pre); returns the text field (char, matrix) of the label sprite (text_name, or the first holding a text field).
fn button_pieces(
    b: &mut Builder,
    prefix: &str,
    key: &str,
    sprite: u16,
    pre: &Matrix,
    text_name: Option<&str>,
) -> Result<(u16, Matrix), String> {
    let movie = b.loaded(key)?.1;
    let timeline = timeline_of(&movie, sprite)?;
    let (up, over) = (placements(timeline, 0), placements(timeline, 10));
    let is_text = |cid: u16| matches!(movie.character(cid as u32), Ok(Character::Text(_)));
    let mut text = None;
    for (_, place) in &up {
        let Some(name) = place.name.as_deref() else {
            continue;
        };
        if !is_kind(&movie, place, |c| matches!(c, Character::Sprite(_)))
            || text_name.is_some_and(|wanted| wanted != name)
        {
            continue;
        }
        let inner = placed(&movie, character(place)?, 0)?;
        if inner.iter().any(|(_, q)| q.character.is_some_and(is_text)) {
            text = Some(place);
            break;
        }
    }
    let text = text.ok_or_else(|| format!("{prefix}: no label sprite"))?;
    let plate_up = up.iter().map(|(_, place)| place).filter(|place| {
        place.name.is_none()
            && is_kind(&movie, place, |c| {
                matches!(c, Character::Sprite(_) | Character::Shape(_))
            })
    });
    let items = flatten_all(&movie, plate_up, Some(pre), false)?;
    b.piece(prefix, key, &items)?;
    let shine_place = over
        .iter()
        .map(|(_, place)| place)
        .find(|place| place.cx.is_some_and(|cx| cx.add[..3] == SHINE_ADD[..3]))
        .ok_or_else(|| format!("{prefix}: no shine"))?;
    let plates = over
        .iter()
        .map(|(_, place)| place)
        .filter(|place| !std::ptr::eq(*place, shine_place) && place.name.is_none());
    let items = flatten_all(&movie, plates, Some(pre), false)?;
    b.piece(&format!("{prefix}_over"), key, &items)?;
    shine(b, &format!("{prefix}_shine"), key, shine_place, pre)?;
    let (cid, m) = text_field_of(&movie, text)?;
    Ok((cid, mat_mul(pre, &m)))
}

/// (text char, matrix inside the holder sprite) of the text field in a label sprite placement.
fn text_field_of(movie: &Movie, holder: &Place) -> Result<(u16, Matrix), String> {
    let inner = placed(movie, character(holder)?, 0)?;
    let (_, place) = inner
        .iter()
        .find(|(_, place)| is_kind(movie, place, |c| matches!(c, Character::Text(_))))
        .ok_or("label sprite without text field")?;
    Ok((
        character(place)?,
        mat_mul(
            &holder.matrix.unwrap_or(IDENTITY),
            &place.matrix.unwrap_or(IDENTITY),
        ),
    ))
}

/// The cooked Rodin font (mn9fonts.MN9FontTest000) with its CharRemap.
struct Font {
    package: Rc<Package>,
    characters: Vec<u8>,
    refs: Vec<u8>,
    kerning: f64,
    line: i64,
    em: f64,
    remap: HashMap<u32, u16>,
    pages: HashMap<u8, Image>,
}

impl Font {
    fn load(context: &Context) -> Result<Self, String> {
        let package = context.resolver.package("Startup_LOC_INT")?;
        let index = package
            .lookup("mn9fonts.MN9FontTest000")
            .ok_or("font mn9fonts.MN9FontTest000 not found")?;
        let (props, end) = package.read_object(index)?;
        let number = |key: &str| {
            props
                .number(key)
                .ok_or_else(|| format!("font without {key}"))
        };
        // UFont::Serialize: CharRemap (TMap<WORD, WORD> codepoint -> glyph) follows the properties.
        let data = &package.data;
        let int_at = |at: usize| -> Result<i32, String> {
            data.get(at..at + 4)
                .map(|b| i32::from_le_bytes(b.try_into().unwrap()))
                .ok_or_else(|| "truncated font remap".to_string())
        };
        let count = int_at(end)?;
        let mut remap = HashMap::new();
        for i in 0..count.max(0) as usize {
            let at = end + 4 + 4 * i;
            let pair = data.get(at..at + 4).ok_or("truncated font remap")?;
            remap.insert(
                u16::from_le_bytes([pair[0], pair[1]]) as u32,
                u16::from_le_bytes([pair[2], pair[3]]),
            );
        }
        Ok(Self {
            characters: props
                .raw("Characters")
                .ok_or("font without Characters")?
                .to_vec(),
            refs: props
                .raw("Textures")
                .ok_or("font without Textures")?
                .to_vec(),
            kerning: props.number("Kerning").unwrap_or(0.0),
            line: py_round((number("Ascent")? + number("Descent")?) / number("EmScale")?),
            em: 1024.0 / number("EmScale")?,
            remap,
            pages: HashMap::new(),
            package,
        })
    }

    /// (u, v, w, h, page, offset) of a code point's glyph.
    fn glyph(&self, code: u32) -> Result<(i32, i32, i32, i32, u8, i32), String> {
        let slot = *self
            .remap
            .get(&code)
            .ok_or_else(|| format!("font has no glyph for U+{code:04X}"))?;
        let at = 4 + slot as usize * 21;
        let c = self
            .characters
            .get(at..at + 21)
            .ok_or("truncated font characters")?;
        let int = |o: usize| i32::from_le_bytes(c[o..o + 4].try_into().unwrap());
        Ok((int(0), int(4), int(8), int(12), c[16], int(17)))
    }

    fn page(&mut self, index: u8, cooked: &Path) -> Result<&Image, String> {
        if let std::collections::hash_map::Entry::Vacant(slot) = self.pages.entry(index) {
            let at = 4 + index as usize * 4;
            let reference = i32::from_le_bytes(
                self.refs
                    .get(at..at + 4)
                    .ok_or("truncated font textures")?
                    .try_into()
                    .unwrap(),
            );
            let texture = Texture::read(&self.package, reference, cooked)?;
            let mip = texture
                .mip(&self.package, 4096)?
                .ok_or_else(|| format!("{}: no data", texture.name))?;
            slot.insert(Image {
                width: mip.width as usize,
                height: mip.height as usize,
                channels: 1,
                data: mip.data,
            });
        }
        Ok(&self.pages[&index])
    }
}

/// Recenter the original L/R glyph, retaining its antialiasing and the button's outline.
fn shorten_shoulder_legend(image: &mut Image, left: bool) {
    if (image.width, image.height, image.channels) != (72, 48, 4) {
        return;
    }
    // The labels and a clean column of the dark face, inside the outline of each source bitmap.
    let (first, trailing, sample, center) = if left {
        (24..39, 41..57, 60, 39)
    } else {
        (15..33, 35..51, 11, 33)
    };
    let (top, bottom) = (12, 35);
    let glyph = image.crop(
        first.start as i64,
        top as i64,
        first.end as i64,
        bottom as i64,
    );
    let mut mask = Image::new(glyph.width, glyph.height, 1);
    for y in top..bottom {
        let row = y * image.width * 4;
        let background: [u8; 4] = image.data[row + sample * 4..row + sample * 4 + 4]
            .try_into()
            .unwrap();
        for x in first.clone().chain(trailing.clone()) {
            let pixel = &mut image.data[row + x * 4..row + x * 4 + 4];
            if pixel[..3].iter().all(|&channel| channel >= 56) {
                if first.contains(&x) {
                    mask.data[(y - top) * glyph.width + x - first.start] = 255;
                }
                pixel.copy_from_slice(&background);
            }
        }
    }
    image.paste_masked(&glyph, (center - glyph.width / 2) as i64, top as i64, &mask);
}

fn shoulder_icon(b: &Builder, movie: &Movie, bitmap: u32, left: bool) -> Result<Image, String> {
    let info = movie
        .images
        .get(&bitmap)
        .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))?;
    let package = b.context.resolver.package("MN9Game")?;
    let cooked = &b.context.source.cooked;
    let mut image = texture_rgba(
        &package,
        cooked,
        &format!("GameOption.{}", stem(&info.file)),
    )?;
    shorten_shoulder_legend(&mut image, left);
    Ok(stage_texture_quality(
        &image,
        info.width as f64,
        info.height as f64,
        b.context.quality,
    ))
}

/// MN9Game Wallpaper.Wallpaper (the menus' animated background, 160-frame loop) as an MN9U movie.
fn wallpaper(context: &Context) -> Result<Vec<u8>, String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "Wallpaper.Wallpaper")?;
    let place = movie.root.frames[0]
        .place
        .first()
        .ok_or("Wallpaper places nothing")?;
    let timeline = super::absorb::sprite(&movie, character(place)?)?;
    let loop_matrix = matrix(place)?;
    let mut instance = Instance::new(timeline.clone());
    let mut sink = Vec::new();
    let mut frames = Vec::new();
    for _ in 0..timeline.frames.len() {
        instance.advance(&movie, &mut sink)?;
        let mut quads = Vec::new();
        instance.quads(&movie, &loop_matrix, &NO_CX, 1, &mut quads)?;
        frames.push(quads);
    }
    let events = vec![0; frames.len()];
    write_movie(movie.rate, &frames, &events, &mut |bitmap| {
        let Bitmap::Id(id) = bitmap else {
            return Err("unexpected named texture".into());
        };
        let info = movie.images.get(id).ok_or("missing bitmap")?;
        let rgba = texture_rgba(
            &package,
            &context.source.cooked,
            &format!("Wallpaper.{}", stem(&info.file)),
        )?;
        Ok(stage_texture_quality(&rgba, info.width as f64, info.height as f64, context.quality))
    })
}

/// Windows-1252 0x80..0x9F, the bytes translated Latin catalogues use for these characters (0 = unassigned).
const WINDOWS_1252_HIGH: [u32; 32] = [
    0x20ac, 0, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017d, 0,
    0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0, 0x017e, 0x0178,
];

/// Glyph atlas slots from code 32: ASCII 32..127, EXTRA_CHARS from 128, Latin-1 at 160..255 and Windows-1252
/// 0x80..0x9F at 256..287 (translated text). Missing optional glyphs stay empty. Pre-scaled to whole view pixels.
fn font_records(
    context: &Context,
    font: &mut Font,
    sizes: &[f64],
    textures: &mut Records,
) -> Result<Vec<u8>, String> {
    let cooked = &context.source.cooked;
    let mut codes: Vec<(u32, bool)> = (32..128)
        .chain(EXTRA_CHARS.chars().map(|c| c as u32))
        .map(|code| (code, true))
        .collect();
    codes.resize(160 - 32, (0, false));
    codes.extend((160..256).map(|code| (code, false)));
    codes.extend(WINDOWS_1252_HIGH.iter().map(|&code| (code, false)));
    let line = font.line;
    let raster = context.quality.raster_scale() as usize;
    let atlas_width = ATLAS_WIDTH * raster;
    let mut glyphs: Vec<(Image, f64)> = Vec::new();
    for size in sizes {
        let scale = size * S / font.em;
        let cell = py_round(line as f64 * scale) as usize;
        for &(code, required) in &codes {
            let found = if code == 127 || code == 0 {
                None
            } else if required {
                Some(font.glyph(code)?)
            } else {
                font.glyph(code).ok()
            };
            let Some((u, v, w, h, index, offset)) = found else {
                glyphs.push((Image::new(raster, cell * raster, 1), 0.0));
                continue;
            };
            let mut source = Image::new(w.max(1) as usize, line as usize, 1);
            if w > 0 && h > 0 && code != 32 && code != 0x3000 {
                let crop = font.page(index, cooked)?.crop(
                    u as i64,
                    v as i64,
                    (u + w) as i64,
                    (v + h) as i64,
                );
                source.paste(&crop, 0, offset as i64);
            }
            let width = py_round(w as f64 * scale).max(1) as usize;
            glyphs.push((
                super::message::raster_glyph(&source, width, cell, context.quality),
                (w as f64 + font.kerning) * scale,
            ));
        }
    }
    let (mut x, mut y, mut shelf) = (0, 0, 0);
    let mut at = Vec::with_capacity(glyphs.len());
    for (glyph, _) in &glyphs {
        if x + glyph.width + 1 > atlas_width {
            (x, y, shelf) = (0, y + shelf + 1, 0);
        }
        at.push((x, y));
        x += glyph.width + 1;
        shelf = shelf.max(glyph.height);
    }
    let height = 1usize << (usize::BITS - (y + shelf).leading_zeros()).max(2);
    let mut alpha = Image::new(atlas_width, height, 1);
    for ((glyph, _), (gx, gy)) in glyphs.iter().zip(&at) {
        alpha.paste(glyph, *gx as i64, *gy as i64);
    }
    let atlas = Image::from_rgba(
        atlas_width,
        height,
        alpha
            .data
            .iter()
            .flat_map(|&a| [255, 255, 255, a])
            .collect(),
    );
    let texture = textures.add_rgba(&atlas) as i32;
    let mut records = Vec::new();
    for (s, size) in sizes.iter().enumerate() {
        let scale = size * S / font.em;
        for value in [*size, line as f64 * scale, font.kerning * scale] {
            records.extend((value as f32).to_le_bytes());
        }
        records.extend((py_round(line as f64 * scale) as u32).to_le_bytes());
        records.extend(texture.to_le_bytes());
        records.extend(32u32.to_le_bytes());
        records.extend((codes.len() as u32).to_le_bytes());
        for slot in 0..codes.len() {
            let k = s * codes.len() + slot;
            let (glyph, advance) = &glyphs[k];
            for value in [at[k].0, at[k].1, glyph.width, glyph.height] {
                records.extend((value as u16).to_le_bytes());
            }
            records.extend((*advance as f32).to_le_bytes());
        }
    }
    Ok(records)
}

// ---- tips ----

pub(crate) fn read_int(path: &Path) -> Result<String, String> {
    let raw = std::fs::read(path).map_err(|error| format!("{}: {error}", path.display()))?;
    let utf16 = |little: bool| {
        let units: Vec<u16> = raw[2..]
            .chunks_exact(2)
            .map(|b| {
                if little {
                    u16::from_le_bytes([b[0], b[1]])
                } else {
                    u16::from_be_bytes([b[0], b[1]])
                }
            })
            .collect();
        String::from_utf16(&units).map_err(|error| format!("{}: {error}", path.display()))
    };
    match raw.get(..2) {
        Some([0xFF, 0xFE]) => utf16(true),
        Some([0xFE, 0xFF]) => utf16(false),
        _ => String::from_utf8(raw).map_err(|error| format!("{}: {error}", path.display())),
    }
}

fn is_word(c: char) -> bool {
    c.is_alphanumeric() || c == '_'
}

/// Byte offsets where lines start.
fn line_starts(text: &str) -> impl Iterator<Item = usize> + '_ {
    std::iter::once(0).chain(text.match_indices('\n').map(|(at, _)| at + 1))
}

/// `[Name Class]` header line -> Name.
fn section_header(line: &str) -> Option<&str> {
    let rest = line.strip_prefix('[')?;
    let close = rest.find(']')?;
    let (name, class) = rest[..close].split_once(' ')?;
    let valid = |s: &str| !s.is_empty() && s.chars().all(is_word);
    (valid(name) && valid(class) && rest[close + 1..].chars().all(char::is_whitespace))
        .then_some(name)
}

/// {section: body} of a UE3 localisation file (later sections of the same name win).
pub(crate) fn int_sections(text: &str) -> HashMap<String, String> {
    let mut headers = Vec::new();
    for start in line_starts(text) {
        let end = text[start..].find('\n').map_or(text.len(), |n| start + n);
        if let Some(name) = section_header(&text[start..end]) {
            headers.push((name.to_owned(), start, end));
        }
    }
    let mut sections = HashMap::new();
    for (k, (name, _, end)) in headers.iter().enumerate() {
        let stop = headers.get(k + 1).map_or(text.len(), |next| next.1);
        sections.insert(name.clone(), text[*end..stop].to_owned());
    }
    sections
}

pub(crate) fn unquote(s: &str) -> String {
    s.replace("\\\"", "\"").replace("\\\\", "\\")
}

/// `((?:[^"\\]|\\.)*)"` at the start of `s`: the raw quoted content and the length consumed.
pub(crate) fn quoted(s: &str) -> Option<(&str, usize)> {
    let mut chars = s.char_indices();
    while let Some((at, c)) = chars.next() {
        match c {
            '"' => return Some((&s[..at], at + 1)),
            '\\' => match chars.next() {
                Some((_, '\n')) | None => return None,
                Some(_) => {}
            },
            _ => {}
        }
    }
    None
}

fn digits(s: &str) -> Option<(&str, usize)> {
    let n = s.chars().take_while(char::is_ascii_digit).count();
    (n > 0).then(|| (&s[..n], n))
}

type Page = (String, Vec<(usize, usize)>, usize);

/// `^PageDataArray=\(Text="..."(?:,TextFormatDataArray=\(((?:\([^)]*\),?)*)\))?,ImageID=(\d+)` at a line start.
fn page_entry(s: &str) -> Result<Option<Page>, String> {
    let Some(rest) = s.strip_prefix("PageDataArray=(Text=\"") else {
        return Ok(None);
    };
    let Some((text, used)) = quoted(rest) else {
        return Ok(None);
    };
    let mut rest = &rest[used..];
    let mut formats = "";
    if let Some(after) = rest.strip_prefix(",TextFormatDataArray=(") {
        let mut p = 0;
        while after[p..].starts_with('(') {
            let Some(close) = after[p..].find(')') else {
                break;
            };
            p += close + 1;
            if after[p..].starts_with(',') {
                p += 1;
            }
        }
        if after[p..].starts_with(')') {
            formats = &after[..p];
            rest = &after[p + 1..];
        }
    }
    let Some(after) = rest.strip_prefix(",ImageID=") else {
        return Ok(None);
    };
    let Some((image, _)) = digits(after) else {
        return Ok(None);
    };
    let mut ranges = Vec::new();
    let mut p = 0;
    while let Some(found) = formats[p..].find("Start=") {
        let at = p + found;
        if let Some((range, end)) = format_entry(&formats[at..])? {
            ranges.push(range);
            p = at + end;
        } else {
            p = at + 1;
        }
    }
    Ok(Some((
        unquote(text),
        ranges,
        image.parse().map_err(|_| "bad ImageID")?,
    )))
}

/// A highlight range (Start, End) and the length of its matched text.
type FormatMatch = ((usize, usize), usize);

/// `Start=(\d+),End=(\d+),Color=(0x[0-9a-fA-F]+)`.
fn format_entry(s: &str) -> Result<Option<FormatMatch>, String> {
    let parse = || -> Option<(usize, usize, &str, usize)> {
        let rest = s.strip_prefix("Start=")?;
        let (start, a) = digits(rest)?;
        let rest = rest[a..].strip_prefix(",End=")?;
        let (end, b) = digits(rest)?;
        let rest = rest[b..].strip_prefix(",Color=0x")?;
        let n = rest.chars().take_while(char::is_ascii_hexdigit).count();
        (n > 0).then(|| {
            let used = s.len() - rest.len() + n;
            (
                start.parse().unwrap(),
                end.parse().unwrap(),
                &rest[..n],
                used,
            )
        })
    };
    let Some((start, end, colour, used)) = parse() else {
        return Ok(None);
    };
    if u32::from_str_radix(colour, 16).ok() != Some(HIGHLIGHT) {
        return Err(format!("unexpected text colour 0x{colour}"));
    }
    Ok(Some(((start, end), used)))
}

/// Title, pages and image object names of the MN9UITips object `stem.stem` (English text).
fn packaged_tip(package: &Package, stem: &str) -> Result<(String, Vec<Page>, Vec<String>), String> {
    use super::stage_select::localized;
    use crate::ue3::package::props_array;
    let index = package
        .lookup(&format!("{stem}.{stem}"))
        .ok_or_else(|| format!("{stem}: no MN9UITips object"))?;
    let (props, _) = package.read_object(index)?;
    let title = localized(
        props
            .raw("Title")
            .ok_or_else(|| format!("{stem}: no Title"))?,
    )?;
    let mut pages = Vec::new();
    for page in props_array(
        &package.names,
        props.raw("PageDataArray").unwrap_or(&[0; 4]),
    )? {
        let text = localized(
            page.raw("Text")
                .ok_or_else(|| format!("{stem}: page without Text"))?,
        )?;
        let mut ranges = Vec::new();
        for format in props_array(
            &package.names,
            page.raw("TextFormatDataArray").unwrap_or(&[0; 4]),
        )? {
            let color = format.number("Color").unwrap_or(0.0) as i64 as u32;
            if color != HIGHLIGHT {
                return Err(format!("{stem}: unexpected text colour 0x{color:x}"));
            }
            let bound = |key| format.number(key).unwrap_or(0.0) as usize;
            ranges.push((bound("Start"), bound("End")));
        }
        pages.push((text, ranges, page.number("ImageID").unwrap_or(0.0) as usize));
    }
    let images = props
        .raw("ImageArray")
        .map(|raw| {
            raw.chunks_exact(4)
                .skip(1)
                .map(|value| package.full_path(i32::from_le_bytes(value.try_into().unwrap())))
                .collect()
        })
        .unwrap_or_default();
    Ok((title, pages, images))
}

/// Title, pages and image object names of one MN9UITips section.
fn tip_pages(body: &str) -> Result<(String, Vec<Page>, Vec<String>), String> {
    let mut title = None;
    let mut pages = Vec::new();
    let mut images = Vec::new();
    for start in line_starts(body) {
        let line = &body[start..];
        if title.is_none() {
            if let Some((text, _)) = line.strip_prefix("Title=\"").and_then(quoted) {
                title = Some(unquote(text));
            }
        }
        if let Some(page) = page_entry(line)? {
            pages.push(page);
        }
        if let Some(rest) = line.strip_prefix("ImageArray=Texture2D'") {
            if let Some(end) = rest.find('\'') {
                images.push(rest[..end].to_owned());
            }
        }
    }
    Ok((title.ok_or("tip without Title")?, pages, images))
}

/// Tip text -> menu.bin bytes. Highlight ranges index the text with '/n' as one character (End exclusive).
fn encode_text(text: &str, ranges: &[(usize, usize)]) -> Result<Vec<u8>, String> {
    let chars: Vec<char> = text.replace("/n", "\n").chars().collect();
    let lit: Vec<bool> = (0..chars.len())
        .map(|k| ranges.iter().any(|&(s, e)| s <= k && k < e))
        .collect();
    // re.split(r'(\[[A-Za-z]+\])'): literal runs and bracketed tokens.
    let mut tokens: Vec<(usize, usize, bool)> = Vec::new();
    let (mut start, mut k) = (0, 0);
    while k < chars.len() {
        if chars[k] == '[' {
            let n = chars[k + 1..]
                .iter()
                .take_while(|c| c.is_ascii_alphabetic())
                .count();
            if n > 0 && chars.get(k + 1 + n) == Some(&']') {
                if start < k {
                    tokens.push((start, k, false));
                }
                tokens.push((k, k + n + 2, true));
                k += n + 2;
                start = k;
                continue;
            }
        }
        k += 1;
    }
    if start < chars.len() {
        tokens.push((start, chars.len(), false));
    }
    let mut out = Vec::new();
    let mut on = false;
    let mut k = 0;
    for (from, to, bracket) in tokens {
        if lit[k] != on {
            on = lit[k];
            out.push(if on { 11 } else { 12 });
        }
        if bracket {
            let name: String = chars[from + 1..to - 1].iter().collect();
            if let Some(index) = TOKENS.iter().position(|token| *token == name) {
                out.push(0xE0 + index as u8);
                k += to - from;
                continue;
            }
        }
        for &c in &chars[from..to] {
            if lit[k] != on {
                on = lit[k];
                out.push(if on { 11 } else { 12 });
            }
            k += 1;
            let code = c as u32;
            if c == '\n' {
                out.push(10);
            } else if (32..127).contains(&code) {
                out.push(code as u8);
            } else if let Some(index) = EXTRA_CHARS.chars().position(|extra| extra == c) {
                out.push(128 + index as u8);
            } else if c == '\u{2019}' || c == '\u{2018}' {
                out.push(b'\'');
            } else if c == '\u{201c}' || c == '\u{201d}' {
                out.push(b'"');
            } else {
                return Err(format!("unsupported character {c:?} in {text:?}"));
            }
        }
    }
    if on {
        out.push(12);
    }
    Ok(out)
}

/// The quoted strings of a `("a","b",...)` list at the start of `s`, and the length consumed.
fn quoted_list(s: &str) -> Option<(Vec<String>, usize)> {
    let mut rest = s.strip_prefix('(')?;
    let mut values = Vec::new();
    loop {
        let (text, used) = quoted(rest.strip_prefix('"')?)?;
        values.push(unquote(text));
        rest = &rest[1 + used..];
        if let Some(after) = rest.strip_prefix(',') {
            rest = after;
        } else {
            let after = rest.strip_prefix(')')?;
            return Some((values, s.len() - after.len()));
        }
    }
}

/// Highlight ranges of `TextFormatDataArray<suffix>=((Start=a,End=b,Color=c),...)` in a page entry.
fn format_ranges(page: &str, suffix: &str) -> Result<Vec<(usize, usize)>, String> {
    let key = format!(",TextFormatDataArray{suffix}=(");
    let Some(at) = page.find(&key) else { return Ok(Vec::new()) };
    let body = &page[at + key.len()..];
    let body = &body[..body.find("))").map_or(body.len(), |end| end + 1)];
    let mut ranges = Vec::new();
    let mut p = 0;
    while let Some(found) = body[p..].find("Start=") {
        let at = p + found;
        if let Some((range, end)) = format_entry(&body[at..])? {
            ranges.push(range);
            p = at + end;
        } else {
            p = at + 1;
        }
    }
    Ok(ranges)
}

/// A translated tip page as a catalogue string (src/menu_art.h menu_line_impl): line breaks, 11 / 12 around the
/// highlight ranges, 2 + 'A' + i for button token i; in Latin languages 1 + 'A' + i for EXTRA_CHARS[i].
fn catalogue_tip_text(text: &str, ranges: &[(usize, usize)], latin: bool) -> String {
    let chars: Vec<char> = text.replace("/n", "\n").chars().collect();
    let mut out = String::new();
    let mut on = false;
    let mut k = 0;
    while k < chars.len() {
        let lit = ranges.iter().any(|&(s, e)| s <= k && k < e);
        if lit != on {
            on = lit;
            out.push(if on { '\u{0b}' } else { '\u{0c}' });
        }
        if chars[k] == '[' {
            let n = chars[k + 1..].iter().take_while(|c| c.is_ascii_alphabetic()).count();
            let name: String = chars[k + 1..k + 1 + n].iter().collect();
            if let (Some(']'), Some(index)) = (chars.get(k + 1 + n), TOKENS.iter().position(|token| *token == name)) {
                out.push('\u{02}');
                out.push((b'A' + index as u8) as char);
                k += n + 2;
                continue;
            }
        }
        match EXTRA_CHARS.chars().position(|extra| extra == chars[k]) {
            Some(index) if latin => {
                out.push('\u{01}');
                out.push((b'A' + index as u8) as char);
            }
            _ => out.push(chars[k]),
        }
        k += 1;
    }
    if on {
        out.push('\u{0c}');
    }
    if latin { crate::language::latin_fold(&out) } else { out }
}

/// The per-tip .int file (every language): its titles, and each page under the key "Tip:<English title>:<page>"
/// that src/menu_art.h looks up. Skipped when its page count differs from the exported English.
fn record_tip_translations(path: &Path, english_title: &str, pages: usize) -> Result<(), String> {
    use crate::language::{record_translations, TEXT_LANGUAGES};
    let Ok(text) = read_int(path) else { return Ok(()) };
    let mut titles = Vec::new();
    let mut entries = Vec::new();
    for line in text.lines().map(|line| line.trim_end_matches('\r')) {
        if let Some((title, _)) = line.strip_prefix("Title=\"").and_then(quoted) {
            titles.push(unquote(title));
        } else if let Some(rest) = line.strip_prefix("PageDataArray=(Text=") {
            let (texts, used) = quoted_list(rest).ok_or_else(|| format!("{}: bad PageDataArray", path.display()))?;
            entries.push((texts, rest[used..].to_owned()));
        }
    }
    if entries.len() != pages || titles.is_empty() {
        return Ok(());
    }
    const SUFFIXES: [&str; 12] = ["", "FRA", "ITA", "DEU", "ESN", "", "RUS", "JPN", "POR", "KOR", "CHNS", "CHNT"];
    let title_translations = TEXT_LANGUAGES.iter().enumerate().map(|(index, language)| {
        let title = titles.get(language.slot).filter(|t| !t.is_empty()).unwrap_or(&titles[0]).clone();
        if index < 6 { crate::language::latin_fold(&title) } else { title }
    }).collect();
    record_translations(english_title, title_translations);
    for (page, (texts, rest)) in entries.iter().enumerate() {
        let mut translations = Vec::new();
        for (index, language) in TEXT_LANGUAGES.iter().enumerate() {
            let slot = if texts.get(language.slot).is_some_and(|text| !text.is_empty()) { language.slot } else { 0 };
            let ranges = format_ranges(rest, SUFFIXES[slot])?;
            translations.push(catalogue_tip_text(&texts[slot], &ranges, index < 6));
        }
        record_translations(&format!("Tip:{english_title}:{page}"), translations);
    }
    Ok(())
}

/// Tip records for menu.bin; the pages' pictures go to `pictures` (tip-pictures.dxt, read one at a time).
fn tips(context: &Context, pictures: &mut Records) -> Result<(usize, Vec<u8>), String> {
    let package = context.resolver.package("MN9Game")?;
    let index = (1..=package.exports.len() as i32)
        .find(|&i| package.full_path(i).ends_with("Default__MN9TipsManager"))
        .ok_or("Default__MN9TipsManager not found")?;
    let (props, _) = package.read_object(index)?;
    let mut order = Vec::new();
    for k in 0..64 {
        let key = |name: &str| {
            if k > 0 {
                format!("{name}[{k}]")
            } else {
                name.to_owned()
            }
        };
        let tip_id = match props.get(&key("AllTipsIDArray")) {
            Some(Value::Int(value)) => *value as i64,
            None => 0,
            Some(other) => return Err(format!("unexpected AllTipsIDArray value {other:?}")),
        };
        let system = matches!(
            props.get(&key("AllTipsTypeArray")),
            Some(Value::Enum(name) | Value::Name(name)) if name == "ETipsType_SystemTips"
        );
        order.push((if system { "System" } else { "Game" }, tip_id));
    }
    let last = props
        .0
        .iter()
        .filter(|(key, _)| key.starts_with("AllTips"))
        .map(|(key, _)| {
            key.find('[')
                .map(|at| {
                    key[at + 1..]
                        .chars()
                        .take_while(char::is_ascii_digit)
                        .collect::<String>()
                        .parse::<usize>()
                        .unwrap()
                })
                .unwrap_or(0)
        })
        .max()
        .ok_or("no AllTips entries")?;
    order.truncate(last + 1);
    // MN9UIGameOption.CreateTipsOptionDataObj drops GameTips ID 13 (ReXelection: MEGA-Xel) without the Special Form DLC.
    order.retain(|entry| *entry != ("Game", 13));
    let platform = context.source.platform;
    let loc = context
        .source
        .root
        .join(platform.game_dir())
        .join("Localization/INT");
    // The Linux/macOS builds override the packaged tip text with loose .int files; SystemTips.int also
    // carries stray GameTips sections, so each kind comes from its own file. Windows has no .int files.
    let loose = if platform.loose_tips() {
        Some((
            int_sections(&read_int(&loc.join("GameTips.int"))?),
            int_sections(&read_int(&loc.join("SystemTips.int"))?),
        ))
    } else {
        None
    };
    let mut records = Vec::new();
    for (kind, tip_id) in &order {
        let name = format!("{kind}Tips{:03}", tip_id + 1);
        let tip_stem = format!("{}tips{:03}", kind.to_lowercase(), tip_id + 1);
        let tip_package_name = format!("{tip_stem}_SF");
        let tip_package = context.resolver.package(&tip_package_name)?;
        let (title, pages, images) = match &loose {
            Some((game, system)) => {
                let sections = if *kind == "Game" { game } else { system };
                let body = sections
                    .get(&name)
                    .ok_or_else(|| format!("no [{name}] section"))?;
                tip_pages(body)?
            }
            None => packaged_tip(&tip_package, &tip_stem)?,
        };
        let mut textures = Vec::new();
        for image_name in &images {
            if tip_package.lookup(image_name).is_none() {
                return Err(format!("{name}: {image_name} not in {tip_package_name}"));
            }
            let rgba = texture_rgba(&tip_package, &context.source.cooked, image_name)?;
            let rgb = Image {
                width: rgba.width,
                height: rgba.height,
                channels: 3,
                data: rgba
                    .data
                    .chunks_exact(4)
                    .flat_map(|p| [p[0], p[1], p[2]])
                    .collect(),
            };
            textures.push(pictures.add_dxt1(&rgb.resize(
                TIP_PICTURE.0 * context.quality.raster_scale() as usize,
                TIP_PICTURE.1 * context.quality.raster_scale() as usize,
                Filter::Lanczos,
            )));
        }
        if pages.is_empty() {
            return Err(format!("{name}: no pages"));
        }
        if loose.is_some() {
            record_tip_translations(&loc.join(format!("{name}.int")), &title, pages.len())?;
        }
        let mut latin1 = Vec::new();
        for c in title.chars() {
            latin1.push(u8::try_from(c as u32).map_err(|_| format!("{name}: title not Latin-1"))?);
        }
        latin1.resize(48, 0);
        latin1.truncate(48);
        records.extend(latin1);
        records.extend((pages.len() as u32).to_le_bytes());
        for (text, ranges, image) in &pages {
            let data = encode_text(text, ranges)?;
            let texture = textures.get(*image).map_or(-1, |&t| t as i32);
            records.extend(texture.to_le_bytes());
            records.extend((data.len() as u32).to_le_bytes());
            records.extend(data);
        }
    }
    Ok((order.len(), records))
}

// ---- screens ----

fn root_placements(movie: &Movie, frame: usize) -> Vec<(u16, Place)> {
    placements(&movie.root, frame)
}

fn pause_pieces(b: &mut Builder) -> Result<(), String> {
    let movie = b.movie("Pause", "MN9Game")?;
    // menuBasic frame: two copies of the row-frame shape at alpha 0.66 (c72 = 5 rows); 4-row c174, 3-row c187.
    let faded = CxForm {
        mul: [1.0, 1.0, 1.0, 0.66015625],
        add: [0.0; 4],
    };
    for (name, shape) in [
        ("pause_frame5", 72),
        ("pause_frame4", 174),
        ("pause_frame3", 187),
    ] {
        let items = flatten(&movie, shape, &IDENTITY, &faded, 0, &[])?;
        b.piece(name, "Pause", &[items.clone(), items].concat())?;
    }
    let (cid, m) = button_pieces(b, "pause_button", "Pause", 87, &IDENTITY, None)?;
    b.field("pause_button_text", &movie, cid, &m, label_font(24.0))?;
    // menuBasic at openEndBasic.
    let root = root_placements(&movie, 16);
    let menu = matrix(at_depth(&root, 75)?)?;
    b.at("@pause_menu", menu[4], menu[5]);
    let buttons = placed(&movie, 166, 0)?;
    let ret = matrix(last_named(&buttons, "buttonReturn")?)?;
    let recover = matrix(last_named(&buttons, "buttonRecover01")?)?;
    b.at("pause_button", ret[4], ret[5]);
    b.at("pause_button_pitch", 0.0, recover[5] - ret[5]);
    Ok(())
}

fn popup_pieces(b: &mut Builder) -> Result<(), String> {
    let movie = b.movie("PopUp", "MN9Game")?;
    let root = matrix(first_named(&root_placements(&movie, 0), "reconfirm")?)?;
    b.at("@popup", root[4], root[5]);
    let base = placed(&movie, 33, 9)?;
    let black = first_named(&base, "black")?;
    let items = flatten(&movie, character(black)?, &IDENTITY, &cx_of(black)?, 0, &[])?;
    b.piece("popup_black", "PopUp", &items)?;
    let window = placed(&movie, 32, 0)?;
    let frame = unnamed(&window)
        .next()
        .ok_or("popup window without frame")?;
    let items = flatten(&movie, character(frame)?, &IDENTITY, &NO_CX, 0, &[])?;
    b.piece("popup_window", "PopUp", &items)?;
    let (cid, m) = button_pieces(b, "popup_button", "PopUp", 24, &IDENTITY, None)?;
    b.field("popup_button_text", &movie, cid, &m, label_font(24.0))?;
    for (name, spot) in [("buttonYes", "popup_yes"), ("buttonNo", "popup_no")] {
        let m = matrix(first_named(&window, name)?)?;
        b.at(spot, m[4], m[5]);
    }
    let question = first_named(&window, "textConfirm1")?;
    b.field(
        "popup_question",
        &movie,
        character(question)?,
        &matrix(question)?,
        label_font(30.0),
    )
}

fn options_pieces(b: &mut Builder) -> Result<(), String> {
    let key = "GameOption";
    let movie = b.movie(key, "MN9Game")?;
    let root_items = root_placements(&movie, 0);
    let root = at_depth(&root_items, 1)?;
    let items = flatten(&movie, character(root)?, &IDENTITY, &NO_CX, 0, &[])?;
    b.piece("options_backdrop", key, &items)?;
    let rm = matrix(root)?;
    b.at("@options_backdrop", rm[4], rm[5]);
    let window = matrix(first_named(&root_placements(&movie, 14), "window")?)?;
    // Pieces carry the window scale; absolute spots go through window.
    let w: Matrix = [window[0], 0.0, 0.0, window[3], 0.0, 0.0];
    b.at_in("@options_window", 0.0, 0.0, &window);
    let wtl = timeline_of(&movie, 269)?;
    let first = placements(wtl, 0);
    let body = at_depth(&first, 5)?;
    let items = flatten(
        &movie,
        character(body)?,
        &mat_mul(&w, &body.matrix.unwrap_or(IDENTITY)),
        &NO_CX,
        0,
        &[],
    )?;
    b.piece("options_body", key, &items)?;
    // L / R shoulder icons: their LB / RB lettering becomes the Vita's L / R.
    let lr = first_named(&first, "LR")?;
    let icons = flatten(
        &movie,
        character(lr)?,
        &mat_mul(&w, &lr.matrix.unwrap_or(IDENTITY)),
        &NO_CX,
        0,
        &[],
    )?;
    for item in icons {
        let left = item.matrix[4] < w[0] * 700.0;
        let Source::Bitmap(bitmap) = item.source else {
            return Err("shoulder icon is not a bitmap".into());
        };
        let image = shoulder_icon(b, &movie, bitmap, left)?;
        let index = b.textures.add_rgba(&image);
        b.index.insert((key.to_owned(), item.source), index);
        b.piece(if left { "options_l" } else { "options_r" }, key, &[item])?;
    }
    for (k, (normal, over)) in [(0, 10), (20, 30), (40, 50), (60, 70)]
        .into_iter()
        .enumerate()
    {
        let strip = character(at_depth(&placements(wtl, normal), 4)?)?;
        let items = flatten(&movie, strip, &w, &NO_CX, 0, &[])?;
        b.piece(&format!("options_tabs{}", k + 1), key, &items)?;
        let over_items = placements(wtl, over);
        let items = flatten(
            &movie,
            character(at_depth(&over_items, 4)?)?,
            &w,
            &NO_CX,
            0,
            &[],
        )?;
        b.piece(&format!("options_tabs{}_over", k + 1), key, &items)?;
        let focus = [at_depth(&over_items, 19)?, at_depth(&over_items, 22)?];
        let items = flatten_all(&movie, focus.into_iter(), Some(&w), true)?;
        b.piece(&format!("options_tab{}_focus", k + 1), key, &items)?;
    }
    let tab_text = first_named(&first, "textTab1")?;
    let (cid, m) = text_field_of(&movie, tab_text)?;
    b.field(
        "options_tab_text",
        &movie,
        cid,
        &mat_mul(&w, &m),
        label_font(LABEL_TAB),
    )?;
    let tab2 = first_named(&first, "textTab2")?;
    b.at(
        "options_tab_pitch",
        w[0] * (matrix(tab2)?[4] - matrix(tab_text)?[4]),
        0.0,
    );

    // Bottom buttons 'back' (c64) and 'defaultSetting' (c77); 'apply' is dropped, so the default button moves left.
    for (name, sprite, slot) in [
        ("options_back", 64, "back"),
        ("options_default", 77, "apply"),
    ] {
        let (cid, m) = button_pieces(b, name, key, sprite, &w, None)?;
        b.field(
            &format!("{name}_text"),
            &movie,
            cid,
            &m,
            label_font(LABEL_BUTTON),
        )?;
        let place = matrix(last_named(&first, slot)?)?;
        b.at_in(&format!("@{name}"), place[4], place[5], &window);
    }

    // Others page rows: label plate (c234) at x 244, ON/OFF (c253) and choice (c266) at x 756, 64 apart.
    let rows = placed(&movie, 267, 0)?;
    let (cid, m) = button_pieces(b, "options_row", key, 234, &w, None)?;
    b.field("options_row_text", &movie, cid, &m, label_font(LABEL_ROW))?;
    let etc1 = matrix(last_named(&rows, "etc1")?)?;
    let setting = matrix(last_named(&rows, "etc1Setting")?)?;
    let etc2 = matrix(last_named(&rows, "etc2")?)?;
    b.at_in("@options_row", etc1[4], etc1[5], &window);
    b.at_in("@options_setting", setting[4], setting[5], &window);
    b.at("options_row_pitch", 0.0, w[3] * (etc2[5] - etc1[5]));
    let toggle = timeline_of(&movie, 253)?;
    for (label, frame) in [("on", 0), ("off", 10), ("on_over", 20), ("off_over", 30)] {
        let items = placements(toggle, frame);
        let flat = flatten_all(&movie, unnamed(&items), Some(&w), false)?;
        b.piece(&format!("options_toggle_{label}"), key, &flat)?;
    }
    let toggle_first = placements(toggle, 0);
    for (depth, name) in [(12, "on"), (14, "off")] {
        let (cid, m) = text_field_of(&movie, at_depth(&toggle_first, depth)?)?;
        b.field(
            &format!("options_toggle_{name}"),
            &movie,
            cid,
            &mat_mul(&w, &m),
            label_font(LABEL_ROW),
        )?;
    }
    let choice = placed(&movie, 266, 0)?;
    for (label, frame) in [("choice", 0), ("choice_over", 10)] {
        let items = flatten(
            &movie,
            character(at_depth(&choice, 1)?)?,
            &w,
            &NO_CX,
            frame,
            &[],
        )?;
        b.piece(&format!("options_{label}"), key, &items)?;
    }
    let triangles = timeline_of(&movie, 263)?;
    let left_items = placements(triangles, 20);
    let right_items = placements(triangles, 0);
    for (name, items) in [
        ("options_choice_left", &left_items),
        ("options_choice_right", &right_items),
    ] {
        let place = at_depth(items, 1)?;
        let flat = flatten(
            &movie,
            character(place)?,
            &mat_mul(&w, &matrix(place)?),
            &NO_CX,
            0,
            &[],
        )?;
        b.piece(name, key, &flat)?;
    }
    let (cid, m) = text_field_of(&movie, at_depth(&choice, 7)?)?;
    b.field(
        "options_choice_text",
        &movie,
        cid,
        &mat_mul(&w, &m),
        label_font(LABEL_ROW),
    )?;

    // Tips grid (c50): tipsN in three columns, row-major.
    let (cid, m) = button_pieces(b, "options_tip", key, 39, &w, None)?;
    b.field("options_tip_text", &movie, cid, &m, label_font(LABEL_TIP))?;
    let grid = placed(&movie, 50, 0)?;
    let tips1 = matrix(last_named(&grid, "tips1")?)?;
    let tips2 = matrix(last_named(&grid, "tips2")?)?;
    let tips4 = matrix(last_named(&grid, "tips4")?)?;
    b.at_in("@options_tip", tips1[4], tips1[5], &window);
    b.at(
        "options_tip_pitch",
        w[0] * (tips2[4] - tips1[4]),
        w[3] * (tips4[5] - tips1[5]),
    );
    Ok(())
}

fn tips_viewer_pieces(b: &mut Builder) -> Result<(), String> {
    let key = "Tips";
    let movie = b.movie(key, "MN9Game")?;
    let root = root_placements(&movie, 9);
    let (back, content) = (at_depth(&root, 1)?, at_depth(&root, 3)?);
    let (bm, cm) = (matrix(back)?, matrix(content)?);
    b.at("@tip", cm[4], cm[5]);
    let backdrop = [bm[0], bm[1], bm[2], bm[3], bm[4] - cm[4], bm[5] - cm[5]];
    let items = flatten(&movie, character(back)?, &backdrop, &NO_CX, 0, &[])?;
    b.piece("tip_backdrop", key, &items)?;
    let items = placed(&movie, character(content)?, 0)?;
    let frame = flatten_all(&movie, unnamed(&items), None, true)?;
    b.piece("tip_frame", key, &frame)?;
    let image = first_named(&items, "image")?;
    let im = matrix(image)?;
    let flat = flatten(
        &movie,
        character(image)?,
        &im,
        &NO_CX,
        0,
        &[("dummy", None)],
    )?;
    b.piece("tip_image_frame", key, &flat)?;
    let holder_items = placed(&movie, character(image)?, 0)?;
    let holder = first_named(&holder_items, "dummy")?;
    let shape_items = placed(&movie, character(holder)?, 0)?;
    let shape = &shape_items.first().ok_or("tip image holder is empty")?.1;
    let pictures = flatten(
        &movie,
        character(shape)?,
        &mat_mul(&im, &matrix(holder)?),
        &NO_CX,
        0,
        &[],
    )?;
    let [picture] = pictures.as_slice() else {
        return Err("tip image holder must show one bitmap".into());
    };
    let pm = picture.matrix;
    b.spot(
        "tip_image",
        pm[4],
        pm[5],
        picture.width * pm[0],
        0,
        -1,
        None,
    );
    let (cid, m) = button_pieces(b, "tip_button", key, 109, &IDENTITY, None)?;
    b.field("tip_button_text", &movie, cid, &m, label_font(30.0))?;
    let button = matrix(last_named(&items, "button")?)?;
    b.at("tip_button", button[4], button[5]);
    let page0 = last_named(&items, "page0")?;
    let page1 = last_named(&items, "page1")?;
    let dot = timeline_of(&movie, character(page0)?)?;
    for (label, frame) in [("tip_dot", 0), ("tip_dot_over", 10)] {
        let dots = placements(dot, frame);
        let plain = dots.iter().map(|(_, p)| p).filter(|p| p.cx.is_none());
        let flat = flatten_all(&movie, plain, None, true)?;
        b.piece(label, key, &flat)?;
    }
    let (p0, p1) = (matrix(page0)?, matrix(page1)?);
    b.at("tip_dot0", p0[4], p0[5]);
    b.at("tip_dot_pitch", p1[4] - p0[4], 0.0);
    let title = last_named(&items, "textTitle")?;
    b.field(
        "tip_title",
        &movie,
        character(title)?,
        &matrix(title)?,
        label_font(24.0),
    )?;
    let (cid, m) = text_field_of(&movie, last_named(&items, "textSentence")?)?;
    b.field("tip_text", &movie, cid, &m, label_font(24.0))
}

/// TitleMenu FileSelect.FileSelect: the three save files (c96) and Back (c107) of FileSelectAll at the end of its
/// 'in' animation, the score and play-time digits, the earned form symbols, and the backdrop frame.
fn files_pieces(b: &mut Builder) -> Result<(), String> {
    let key = "FileSelect";
    let movie = b.movie(key, "TitleMenu")?;
    let root = root_placements(&movie, 0);
    let back = root
        .iter()
        .map(|(_, p)| p)
        .find(|p| p.depth == 1)
        .ok_or("file select without backdrop")?;
    let items = flatten(&movie, character(back)?, &IDENTITY, &NO_CX, 0, &[])?;
    b.piece("files_backdrop", key, &items)?;
    let bm = matrix(back)?;
    b.at("@files_backdrop", bm[4], bm[5]);
    let everything = first_named(&root, "FileSelectAll")?;
    let em = matrix(everything)?;
    let (ax, ay) = (em[4], em[5]);
    let items = placed(&movie, character(everything)?, 19)?;
    let file1 = matrix(last_named(&items, "file1")?)?;
    let file2 = matrix(last_named(&items, "file2")?)?;
    b.at("@files_slot", ax + file1[4], ay + file1[5]);
    b.at("files_slot_pitch", 0.0, file2[5] - file1[5]);
    let trash_ani = last_named(&items, "trash_ani1")?;
    let trash_items = placed(&movie, character(trash_ani)?, 10)?;
    let trash = character(at_depth(&trash_items, 1)?)?;
    for (name, frame) in [
        ("files_trash", 0),
        ("files_trash_over", 10),
        ("files_trash_down", 70),
    ] {
        let flat = flatten(&movie, trash, &IDENTITY, &NO_CX, frame, &[])?;
        b.piece(name, key, &flat)?;
    }
    let tm = matrix(trash_ani)?;
    b.at("files_trash", tm[4] - file1[4], tm[5] - file1[5]);
    let (cid, m) = button_pieces(b, "files_slot", key, 96, &IDENTITY, Some("text"))?;
    b.field("files_slot_text", &movie, cid, &m, label_font(30.0))?;
    let named = placed(&movie, 96, 0)?;
    let icon = last_named(&named, "icon")?;
    let flat = flatten(&movie, character(icon)?, &matrix(icon)?, &NO_CX, 0, &[])?;
    b.piece("files_icon", key, &flat)?;
    let number = last_named(&named, "fileNum")?;
    for k in 0..3 {
        // Labels fileNum1..3.
        let flat = flatten(
            &movie,
            character(number)?,
            &matrix(number)?,
            &NO_CX,
            10 * k,
            &[],
        )?;
        b.piece(&format!("files_num{}", k + 1), key, &flat)?;
    }
    let (cid, m) = text_field_of(&movie, last_named(&named, "difficulty")?)?;
    b.field("files_difficulty", &movie, cid, &m, label_font(25.0))?;
    for d in 0..10 {
        // c49 labels num0..num9.
        let flat = flatten(&movie, 49, &IDENTITY, &NO_CX, 5 * d, &[])?;
        b.piece(&format!("files_digit{d}"), key, &flat)?;
    }
    let score = last_named(&named, "score")?;
    let sm = matrix(score)?;
    let digits = placed(&movie, character(score)?, 0)?;
    let s0 = matrix(last_named(&digits, "score0")?)?;
    let s1 = matrix(last_named(&digits, "score1")?)?;
    b.at("files_score", sm[4] + s0[4], sm[5] + s0[5]);
    b.at("files_score_pitch", s0[4] - s1[4], 0.0);
    let time = last_named(&named, "time")?;
    let tm = matrix(time)?;
    let parts = placed(&movie, character(time)?, 0)?;
    for k in 0..6 {
        let t = matrix(first_named(&parts, &format!("time{k}"))?)?;
        b.at(&format!("files_time{k}"), tm[4] + t[4], tm[5] + t[5]);
    }
    let flat = flatten_all(&movie, unnamed(&parts), Some(&tm), false)?;
    b.piece("files_colons", key, &flat)?;
    let symbol = character(last_named(&named, "symbol1")?)?;
    let timeline = timeline_of(&movie, symbol)?;
    for k in 1..=8 {
        let label = format!("No{k}");
        let frame = timeline
            .label(&label)
            .ok_or_else(|| format!("missing file symbol {label}"))?;
        let flat = flatten(&movie, symbol, &IDENTITY, &NO_CX, frame, &[])?;
        b.piece(&format!("files_form{k}"), key, &flat)?;
        let m = matrix(last_named(&named, &format!("symbol{k}"))?)?;
        b.at(&format!("files_form{k}"), m[4], m[5]);
    }
    let (cid, m) = button_pieces(b, "files_back", key, 107, &IDENTITY, None)?;
    b.field("files_back_text", &movie, cid, &m, label_font(30.0))?;
    let button = matrix(last_named(&items, "button")?)?;
    b.at("@files_back", ax + button[4], ay + button[5]);
    Ok(())
}

fn guide_pieces(b: &mut Builder) -> Result<(), String> {
    let movie = b.movie("Guide", "MN9Game")?;
    let root = root_placements(&movie, 0);
    let band = at_depth(&root, 1)?;
    let items = flatten(&movie, character(band)?, &IDENTITY, &cx_of(band)?, 0, &[])?;
    b.piece("guide_band", "Guide", &items)?;
    let bm = matrix(band)?;
    b.at("@guide_band", bm[4], bm[5]);
    let text = mat_mul(
        &matrix(at_depth(&root, 3)?)?,
        &[1.0, 0.0, 0.0, 1.0, 2.0, 2.0],
    );
    b.field("@guide_text", &movie, 79, &text, label_font(28.0))?;
    let title = b.movie("Title", "TitleMenu")?;
    for (name, image) in [("guide_cross", 71u32), ("guide_circle", 73)] {
        let info = title
            .images
            .get(&image)
            .ok_or_else(|| format!("missing Title bitmap {image}"))?;
        let (w, h) = (info.width as f64, info.height as f64);
        let item = Item {
            source: Source::Bitmap(image),
            matrix: [
                42.0 / 64.0 * 64.0 / w,
                0.0,
                0.0,
                42.0 / 64.0 * 64.0 / h,
                0.0,
                -21.0,
            ],
            width: w,
            height: h,
            cx: NO_CX,
        };
        b.piece(name, "Title", &[item])?;
    }
    Ok(())
}

pub fn run(context: &Context) -> Result<(), String> {
    let mut font = Font::load(context)?;
    let mut b = Builder::new(context);
    pause_pieces(&mut b)?;
    popup_pieces(&mut b)?;
    options_pieces(&mut b)?;
    tips_viewer_pieces(&mut b)?;
    files_pieces(&mut b)?;
    guide_pieces(&mut b)?;
    let fonts = font_records(context, &mut font, &SIZES, &mut b.textures)?;
    let mut pictures = Records::default();
    let (tip_count, tip_records) = tips(context, &mut pictures)?;
    let mut out = b"MN9P".to_vec();
    for value in [
        2,
        b.textures.records.len(),
        b.piece_count,
        b.quad_count,
        b.spot_count,
        SIZES.len(),
        tip_count,
    ] {
        out.extend((value as u32).to_le_bytes());
    }
    b.textures.write(&mut out);
    out.extend(&b.pieces);
    out.extend(&b.quads);
    out.extend(&b.spots);
    out.extend(fonts);
    out.extend(tip_records);
    context.write("menu.bin", &out)?;
    // "MN9J", version 1, count, width, height (u16), then the DXT1 pictures back to back.
    let mut tip_file = b"MN9J".to_vec();
    tip_file.extend(1u32.to_le_bytes());
    tip_file.extend((pictures.records.len() as u32).to_le_bytes());
    tip_file.extend((TIP_PICTURE.0 as u16).to_le_bytes());
    tip_file.extend((TIP_PICTURE.1 as u16).to_le_bytes());
    for (_, _, _, data) in &pictures.records {
        tip_file.extend(data);
    }
    context.write(TIP_PICTURES, &tip_file)?;
    context.write("wallpaper.bin", &wallpaper(context)?)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn shoulder_legend_keeps_the_outline_and_native_glyph() {
        let background = [39, 38, 41, 205];
        let edge = [100, 242, 247, 215];
        let solid = [255, 255, 255, 255];
        let antialiased = [98, 101, 98, 217];
        let at = |x: usize, y: usize| (y * 72 + x) * 4;
        for (left, first, trailing, moved, outline) in
            [(true, 24, 56, 32, 63), (false, 15, 50, 24, 60)]
        {
            let mut image = Image::from_rgba(72, 48, background.repeat(72 * 48));
            let old_letter = at(first, 12);
            let old_b = at(trailing, 34);
            let new_letter = at(moved, 12);
            let border = at(outline, 20);
            image.data[old_letter..old_letter + 4].copy_from_slice(&antialiased);
            image.data[old_b..old_b + 4].copy_from_slice(&solid);
            image.data[border..border + 4].copy_from_slice(&edge);
            let mut expected = image.clone();
            expected.data[old_letter..old_letter + 4].copy_from_slice(&background);
            expected.data[old_b..old_b + 4].copy_from_slice(&background);
            expected.data[new_letter..new_letter + 4].copy_from_slice(&antialiased);
            shorten_shoulder_legend(&mut image, left);
            assert_eq!(image, expected);
        }
    }

    #[test]
    fn catalogue_tips_escape_tokens_extras_and_highlights() {
        assert_eq!(catalogue_tip_text("①Go [Jump]/nok", &[(1, 3)], true), "\u{1}A\u{b}Go\u{c} \u{2}B\nok");
        assert_eq!(catalogue_tip_text("①Go [Jump]", &[], false), "①Go \u{2}B");
        let page = ",TextFormatDataArrayFRA=((Start=1,End=3,Color=0xff9600)),ImageID=0";
        assert_eq!(format_ranges(page, "FRA").unwrap(), vec![(1, 3)]);
        assert!(format_ranges(page, "").unwrap().is_empty());
        assert_eq!(quoted_list("(\"a\",\"b\\\"c\"),X").unwrap(), (vec!["a".to_owned(), "b\"c".to_owned()], 12));
    }
}
