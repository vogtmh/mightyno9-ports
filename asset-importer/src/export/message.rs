//! Dialogue window (MN9Game CokMessage.CokMessage) and its glyph atlas -> message.bin (export_message.py).
//! Also holds the timeline and texture helpers other UI exporters import from export_message.py.

use std::collections::HashMap;
use std::path::Path;

use super::movie::{
    mat_mul, py_round, stage_texture_quality, stem, texture_rgba, STAGE_OFFSET_Y, STAGE_SCALE,
};
use super::Context;
use crate::image::{Filter, Image};
use crate::swf::{Character, CxForm, Fill, Matrix, Movie, Place, Timeline, IDENTITY, NO_CX};
use crate::ue3::assets::Texture;
use crate::ue3::Package;

const VIEW: Matrix = [STAGE_SCALE, 0.0, 0.0, STAGE_SCALE, 0.0, STAGE_OFFSET_Y];
/// Root instances and the frame labels MN9UICokMessage's ActionScript relies on (open .. close2, then EndWait).
/// Root instance, the labels its timeline must have, and its last frame.
type Window = (&'static str, [(&'static str, usize); 5], usize);
/// A faceChara label and the portrait bitmap with its fill matrix.
type Face = (String, (u32, Matrix));

const WINDOWS: [Window; 2] = [
    (
        "caption",
        [
            ("open", 0),
            ("message", 31),
            ("wait", 32),
            ("close", 33),
            ("close2", 34),
        ],
        48,
    ),
    (
        "windowAll",
        [
            ("open", 0),
            ("message", 16),
            ("wait", 17),
            ("close", 18),
            ("close2", 19),
        ],
        28,
    ),
];
const FACE_CLIP: &str = "faceChara";
pub const FIRST_CHAR: u32 = 32;
/// The message font's last byte code: message text is one byte per character (encode_message).
const FONT_LAST: u32 = 255;
/// Windows-1252 0x80..0x9F (0 = unassigned); 0xA0..0xFF are Latin-1.
const CP1252_HIGH: [u16; 32] = [
    0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039,
    0x0152, 0, 0x017D, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC,
    0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178,
];
const ATLAS_WIDTH: usize = 256;

pub(super) fn raster_glyph(source: &Image, width: usize, cell: usize, quality: super::Quality) -> Image {
    let raster = quality.raster_scale() as usize;
    source.resize(width * raster, cell * raster, Filter::Lanczos)
}

#[test]
fn quality_glyph_uses_original_coverage_at_double_logical_size() {
    let source = Image { width: 16, height: 24, channels: 1,
        data: (0..16 * 24).map(|i| if i % 2 == 0 { 0 } else { 255 }).collect() };
    let standard = raster_glyph(&source, 8, 12, super::Quality::Standard);
    let high = raster_glyph(&source, 8, 12, super::Quality::High);
    assert_eq!((standard.width, standard.height), (8, 12));
    assert_eq!((high.width, high.height), (16, 24));
    assert_eq!(high.data, source.data);
    assert_ne!(high.data, standard.resize(16, 24, Filter::Lanczos).data);
}

/// The character a message byte stands for (None: no glyph).
fn message_char(code: u32) -> Option<char> {
    match code {
        0x7F => None,
        0x80..=0x9F => match CP1252_HIGH[(code - 0x80) as usize] {
            0 => None,
            u => char::from_u32(u as u32),
        },
        _ => char::from_u32(code),
    }
}

/// Dialogue text as the runtime's message bytes (Windows-1252): accented letters and typographic punctuation
/// keep their glyphs; anything else is an error rather than a silently dropped letter.
pub fn encode_message(text: &str) -> Result<Vec<u8>, String> {
    text.chars()
        .map(|c| match c as u32 {
            0x0A | 0x20..=0x7E | 0xA0..=0xFF => Ok(c as u8),
            u => CP1252_HIGH
                .iter()
                .position(|&h| h != 0 && h as u32 == u)
                .map(|i| 0x80 + i as u8)
                .ok_or_else(|| format!("no message glyph for {c:?} (U+{u:04X}) in {text:?}")),
        })
        .collect()
}

/// The message bytes in a zero-padded field of n bytes (always NUL-terminated).
pub fn message_field(text: &str, n: usize) -> Result<Vec<u8>, String> {
    let mut out = encode_message(text)?;
    out.truncate(n - 1);
    out.resize(n, 0);
    Ok(out)
}

pub type Track = Vec<(Option<u16>, Matrix, CxForm)>;

/// Character, matrix and colour transform of one display-list depth on each frame (a move keeps what it does not set).
pub fn track(timeline: &Timeline, depth: u16, frames: usize) -> Track {
    let (mut matrix, mut cx, mut character) = (IDENTITY, NO_CX, None);
    let mut out = Vec::with_capacity(frames);
    for k in 0..frames {
        if let Some(frame) = timeline.frames.get(k) {
            if frame.remove.contains(&depth) {
                character = None;
            }
            for place in frame.place.iter().filter(|place| place.depth == depth) {
                if !place.moved {
                    (matrix, cx) = (IDENTITY, NO_CX);
                }
                character = place.character.or(character);
                matrix = place.matrix.unwrap_or(matrix);
                cx = place.cx.unwrap_or(cx);
            }
        }
        out.push((character, matrix, cx));
    }
    out
}

/// Display list at a frame as (depth, merged place record), in Python dict order.
pub fn placements(timeline: &Timeline, frame: usize) -> Vec<(u16, Place)> {
    let mut items: Vec<(u16, Place)> = Vec::new();
    for fr in &timeline.frames[..=frame] {
        for depth in &fr.remove {
            items.retain(|(known, _)| known != depth);
        }
        for place in &fr.place {
            let at = items.iter().position(|(known, _)| *known == place.depth);
            let merged = match at.filter(|_| place.moved) {
                Some(at) => {
                    let prev = &items[at].1;
                    Place {
                        depth: place.depth,
                        moved: place.moved,
                        character: place.character.or(prev.character),
                        matrix: place.matrix.or(prev.matrix),
                        cx: place.cx.or(prev.cx),
                        ratio: place.ratio.or(prev.ratio),
                        name: place.name.clone().or_else(|| prev.name.clone()),
                        clip: place.clip.or(prev.clip),
                        blend: place.blend.or(prev.blend),
                    }
                }
                None => place.clone(),
            };
            match at {
                Some(at) => items[at].1 = merged,
                None => items.push((place.depth, merged)),
            }
        }
    }
    items
}

/// `sorted(placements(...).items())`.
pub fn sorted_placements(timeline: &Timeline, frame: usize) -> Vec<(u16, Place)> {
    let mut items = placements(timeline, frame);
    items.sort_by_key(|(depth, _)| *depth);
    items
}

pub fn timeline_of(movie: &Movie, character: u16) -> Result<&Timeline, String> {
    match movie.character(character as u32)? {
        Character::Sprite(timeline) => Ok(timeline),
        _ => Err(format!("character {character} is not a sprite")),
    }
}

/// (bitmap id, matrix bitmap px -> parent) for a shape, or a sprite's first frame.
pub fn bitmaps(
    movie: &Movie,
    character: u16,
    matrix: &Matrix,
) -> Result<Vec<(u32, Matrix)>, String> {
    let mut out = Vec::new();
    match movie.character(character as u32)? {
        Character::Shape(shape) => {
            for fill in &shape.fills {
                if let Fill::Bitmap {
                    bitmap, matrix: f, ..
                } = fill
                {
                    if *bitmap != 65535 {
                        let fm = [
                            f[0] / 20.0,
                            f[1] / 20.0,
                            f[2] / 20.0,
                            f[3] / 20.0,
                            f[4],
                            f[5],
                        ];
                        out.push((*bitmap as u32, mat_mul(matrix, &fm)));
                    }
                }
            }
        }
        Character::Sprite(timeline) => {
            for (depth, place) in sorted_placements(timeline, 0) {
                let character = place
                    .character
                    .ok_or_else(|| format!("depth {depth} has no character"))?;
                let m = mat_mul(matrix, &place.matrix.unwrap_or(IDENTITY));
                out.extend(bitmaps(movie, character, &m)?);
            }
        }
        _ => {}
    }
    Ok(out)
}

/// The single bitmap of a shape or sprite.
pub fn single_bitmap(movie: &Movie, character: u16) -> Result<(u32, Matrix), String> {
    match bitmaps(movie, character, &IDENTITY)?.as_slice() {
        [one] => Ok(*one),
        other => Err(format!(
            "character {character} has {} bitmaps, expected 1",
            other.len()
        )),
    }
}

pub fn xform(matrix: &Matrix, cx: &CxForm) -> Vec<u8> {
    let mut out = Vec::with_capacity(52);
    for value in matrix.iter().chain(&cx.mul) {
        out.extend_from_slice(&(*value as f32).to_le_bytes());
    }
    for value in &cx.add[..3] {
        out.extend_from_slice(&((value / 255.0) as f32).to_le_bytes());
    }
    out
}

/// numpy float32 premultiplication: `px[..., :3] *= px[..., 3:] / 255.0`, then `(px + 0.5).astype(uint8)`.
pub fn premultiply(image: &Image) -> Image {
    let mut out = image.to_rgba();
    for p in out.data.chunks_exact_mut(4) {
        let alpha = p[3] as f32 / 255.0;
        for value in &mut p[..3] {
            *value = (*value as f32 * alpha + 0.5) as u8;
        }
    }
    out
}

/// Premultiplied RGBA textures of a movie, deduplicated by SWF bitmap.
pub struct Textures<'a> {
    pub quality: super::Quality,
    pub package: &'a Package,
    pub cooked: &'a Path,
    pub movie: &'a Movie,
    /// Texture package path of the movie's bitmaps, e.g. "CokMessage.".
    pub prefix: &'a str,
    pub index: HashMap<u32, usize>,
    pub images: Vec<Image>,
}

impl<'a> Textures<'a> {
    pub fn new(package: &'a Package, cooked: &'a Path, movie: &'a Movie, prefix: &'a str) -> Self {
        Self {
            quality: super::Quality::Standard,
            package,
            cooked,
            movie,
            prefix,
            index: HashMap::new(),
            images: Vec::new(),
        }
    }

    pub fn image_info(&self, bitmap: u32) -> Result<&'a crate::swf::ImageInfo, String> {
        self.movie
            .images
            .get(&bitmap)
            .ok_or_else(|| format!("missing SWF bitmap {bitmap}"))
    }

    /// Straight-alpha RGBA of a bitmap at its own size.
    pub fn source(&self, bitmap: u32) -> Result<Image, String> {
        let image = self.image_info(bitmap)?;
        texture_rgba(
            self.package,
            self.cooked,
            &format!("{}{}", self.prefix, stem(&image.file)),
        )
    }

    /// Standard uses half stage size, HQ retains stage size; quads keep their logical dimensions.
    pub fn add_bitmap(&mut self, bitmap: u32) -> Result<usize, String> {
        if let Some(&index) = self.index.get(&bitmap) {
            return Ok(index);
        }
        let image = self.image_info(bitmap)?;
        let rgba = stage_texture_quality(
            &self.source(bitmap)?,
            image.width as f64,
            image.height as f64,
            self.quality,
        );
        let index = self.add_image(&rgba);
        self.index.insert(bitmap, index);
        Ok(index)
    }

    pub fn add_image(&mut self, rgba: &Image) -> usize {
        self.images.push(premultiply(rgba));
        self.images.len() - 1
    }
}

fn root_place<'m>(movie: &'m Movie, instance: &str) -> Result<&'m Place, String> {
    movie.root.frames[0]
        .place
        .iter()
        .find(|place| place.name.as_deref() == Some(instance))
        .ok_or_else(|| format!("root instance {instance} not found"))
}

fn same_labels(timeline: &Timeline, labels: &[(&str, usize)]) -> bool {
    timeline.labels.len() == labels.len()
        && labels
            .iter()
            .all(|(name, frame)| timeline.label(name) == Some(*frame))
}

fn text_of(movie: &Movie, character: u16) -> Result<&crate::swf::EditText, String> {
    match movie.character(character as u32)? {
        Character::Text(text) => Ok(text),
        _ => Err(format!("character {character} is not a text field")),
    }
}

fn window_record(
    movie: &Movie,
    textures: &mut Textures,
    (instance, labels, end_frame): &Window,
    sizes: &[f64],
) -> Result<Vec<u8>, String> {
    let (instance, end_frame) = (*instance, *end_frame);
    let label = |name: &str| labels.iter().find(|(key, _)| *key == name).unwrap().1;
    let root = root_place(movie, instance)?;
    let sprite = timeline_of(
        movie,
        root.character.ok_or("root instance without character")?,
    )?;
    if !same_labels(sprite, labels) || sprite.frames.len() != end_frame + 1 {
        return Err(format!(
            "{instance}: unexpected timeline {:?} / {} frames",
            sprite.labels,
            sprite.frames.len()
        ));
    }
    let base = mat_mul(&VIEW, &root.matrix.ok_or("root instance without matrix")?);
    let frames = track(sprite, 1, end_frame + 1);
    let mut out = (frames.len() as u32).to_le_bytes().to_vec();
    for (_, m, cx) in &frames {
        out.extend(xform(&mat_mul(&base, m), cx));
    }

    // The window content is a sprite: its bitmaps in depth order; the portrait is the faceChara clip.
    let content = timeline_of(movie, frames[0].0.ok_or("window has no content")?)?;
    let mut parts = Vec::new();
    let placed = sorted_placements(content, 0);
    for (depth, place) in &placed {
        let mut anim = track(content, *depth, content.frames.len());
        if anim
            .iter()
            .all(|(_, m, cx)| (m, cx) == (&anim[0].1, &anim[0].2))
        {
            anim.truncate(1);
        }
        let (texture, (bitmap, fill)) = if place.name.as_deref() == Some(FACE_CLIP) {
            (-1, face_bitmaps(movie)?[0].1)
        } else {
            let found = single_bitmap(movie, place.character.ok_or("part without character")?)?;
            (textures.add_bitmap(found.0)? as i32, found)
        };
        let image = textures.image_info(bitmap)?;
        parts.extend(texture.to_le_bytes());
        parts.extend((image.width as f32).to_le_bytes());
        parts.extend((image.height as f32).to_le_bytes());
        parts.extend((anim.len() as u32).to_le_bytes());
        for (_, m, cx) in &anim {
            parts.extend(xform(&mat_mul(m, &fill), cx));
        }
    }
    out.extend((placed.len() as u32).to_le_bytes());
    out.extend(parts);

    let mut fields: Vec<(&str, usize, &Place)> = Vec::new();
    for (k, frame) in sprite.frames.iter().enumerate() {
        for place in &frame.place {
            if let Some(name @ ("textName" | "textTalk02")) = place.name.as_deref() {
                if !fields.iter().any(|(known, _, _)| *known == name) {
                    fields.push((name, k, place));
                }
            }
        }
    }
    let field = |name: &str| {
        fields
            .iter()
            .find(|(known, _, _)| *known == name)
            .map(|(_, k, place)| (*k, *place))
            .ok_or_else(|| format!("{instance}: text field {name} not found"))
    };
    for name in ["textName", "textTalk02"] {
        let (_, place) = field(name)?;
        let text = text_of(
            movie,
            place.character.ok_or("text field without character")?,
        )?;
        let [x0, x1, y0, _] = text.bounds;
        // Flash insets text 2 px inside the field; bounds start at -2.
        let m = mat_mul(&base, &place.matrix.ok_or("text field without matrix")?);
        let x = m[4] + (x0 + 2.0) * STAGE_SCALE;
        let y = m[5] + (y0 + 2.0) * STAGE_SCALE;
        let align: i32 = match text.align {
            Some(0) => 0,
            Some(2) => 2,
            other => return Err(format!("{instance}: unsupported text align {other:?}")),
        };
        let height = text.height.ok_or("text field without height")?;
        let font = sizes.iter().position(|size| *size == height).unwrap() as i32;
        for value in [x, y, (x1 - x0 - 4.0) * STAGE_SCALE] {
            out.extend((value as f32).to_le_bytes());
        }
        out.extend(align.to_le_bytes());
        out.extend(font.to_le_bytes());
    }
    let (name_frame, text_frame) = (field("textName")?.0, field("textTalk02")?.0);
    if (name_frame, text_frame) != (label("message") - 1, label("message")) {
        return Err(format!(
            "{instance}: text fields appear at {name_frame}/{text_frame}"
        ));
    }
    for value in [name_frame, text_frame, label("close"), end_frame] {
        out.extend((value as u32).to_le_bytes());
    }
    Ok(out)
}

/// faceChara labels -> the portrait bitmap shown there (animated clips: their first frame).
fn face_bitmaps(movie: &Movie) -> Result<Vec<Face>, String> {
    let is_face = |place: &Place| place.name.as_deref() == Some(FACE_CLIP);
    let window = movie
        .characters()
        .find_map(|(_, character)| match character {
            Character::Sprite(timeline)
                if placements(timeline, 0)
                    .iter()
                    .any(|(_, place)| is_face(place)) =>
            {
                Some(timeline)
            }
            _ => None,
        })
        .ok_or("no sprite holds the faceChara clip")?;
    let face = placements(window, 0)
        .into_iter()
        .find(|(_, place)| is_face(place))
        .unwrap()
        .1;
    let timeline = timeline_of(movie, face.character.ok_or("faceChara without character")?)?;
    let mut labels = timeline.labels.clone();
    labels.sort_by_key(|(_, frame)| *frame);
    let mut out = Vec::new();
    for (label, frame) in labels {
        if let Some((_, item)) = placements(timeline, frame)
            .into_iter()
            .find(|(depth, _)| *depth == 1)
        {
            let character = item.character.ok_or("portrait without character")?;
            out.push((label, single_bitmap(movie, character)?));
        }
    }
    Ok(out)
}

fn bit_length(value: usize) -> u32 {
    usize::BITS - value.leading_zeros()
}

/// A UFont's character -> Characters index. IsRemapped fonts (MN9FontTest000: ASCII, Latin-1, typographic
/// punctuation, Japanese) store the native CharRemap (UTF-16 unit -> index) right after their properties.
pub fn font_char_remap(
    package: &Package,
    props: &crate::ue3::package::Props,
    tail: usize,
) -> Result<HashMap<u32, usize>, String> {
    if props.number("IsRemapped").unwrap_or(0.0) == 0.0 {
        return Ok((0..=0xFFFF).map(|c| (c, c as usize)).collect());
    }
    let data = &package.data;
    let word = |at: usize| -> Result<u32, String> {
        data.get(at..at + 2)
            .map(|b| u16::from_le_bytes([b[0], b[1]]) as u32)
            .ok_or_else(|| "truncated font CharRemap".to_string())
    };
    let count = data
        .get(tail..tail + 4)
        .map(|b| i32::from_le_bytes(b.try_into().unwrap()))
        .ok_or("truncated font CharRemap")?
        .max(0) as usize;
    (0..count)
        .map(|i| Ok((word(tail + 4 + i * 4)?, word(tail + 6 + i * 4)? as usize)))
        .collect()
}

/// Glyph atlas per text size: every message byte's glyph scaled once, drawn at whole view pixels.
pub fn font_records(
    context: &Context,
    sizes: &[f64],
    textures: &mut Textures,
) -> Result<Vec<u8>, String> {
    let characters: Vec<_> = (FIRST_CHAR..=FONT_LAST).map(message_char).collect();
    font_records_for_characters(context, sizes, textures, &characters, FIRST_CHAR)
}

pub(super) fn font_records_for_characters(
    context: &Context,
    sizes: &[f64],
    textures: &mut Textures,
    characters: &[Option<char>],
    first: u32,
) -> Result<Vec<u8>, String> {
    font_records_from(context, sizes, textures, characters, first, "mn9fonts.MN9FontTest000", false)
}

fn font_records_from(
    context: &Context,
    sizes: &[f64],
    textures: &mut Textures,
    characters: &[Option<char>],
    first: u32,
    font_name: &str,
    strict: bool,
) -> Result<Vec<u8>, String> {
    let package = context.resolver.package("Startup_LOC_INT")?;
    let font = package
        .lookup(font_name)
        .ok_or_else(|| format!("font {font_name} not found"))?;
    let (props, tail) = package.read_object(font)?;
    let remap = font_char_remap(&package, &props, tail)?;
    if strict {
        let missing: Vec<_> = characters.iter().flatten().filter(|character| !remap.contains_key(&(**character as u32))).collect();
        if !missing.is_empty() { return Err(format!("{font_name}: missing {} glyphs, first U+{:04X}", missing.len(), *missing[0] as u32)); }
    }
    let font_characters = props.raw("Characters").ok_or("font without Characters")?;
    let refs = props.raw("Textures").ok_or("font without Textures")?;
    let number = |key: &str| {
        props
            .number(key)
            .ok_or_else(|| format!("font without {key}"))
    };
    let kerning = props.number("Kerning").unwrap_or(0.0);
    let line = py_round((number("Ascent")? + number("Descent")?) / number("EmScale")?);
    // The importer's EmScale: font units per em over the rendered em in pixels.
    let em = 1024.0 / number("EmScale")?;
    let int_at = |data: &[u8], at: usize| -> Result<i32, String> {
        data.get(at..at + 4)
            .map(|b| i32::from_le_bytes(b.try_into().unwrap()))
            .ok_or_else(|| "truncated font data".to_string())
    };
    let mut pages: HashMap<u8, Image> = HashMap::new();

    let raster = context.quality.raster_scale() as usize;
    let atlas_width = ATLAS_WIDTH * raster;
    let mut glyphs: Vec<((usize, u32), Image, f64)> = Vec::new();
    for (s, size) in sizes.iter().enumerate() {
        let scale = size * STAGE_SCALE / em;
        let cell = py_round(line as f64 * scale) as usize;
        for (offset, character) in characters.iter().enumerate() {
            let code = first + offset as u32;
            let Some(index) = character.and_then(|c| remap.get(&(c as u32))) else {
                glyphs.push(((s, code), Image::new(raster, cell * raster, 1), 0.0));
                continue;
            };
            let at = 4 + index * 21;
            let (u, v, w, h) = (
                int_at(font_characters, at)?,
                int_at(font_characters, at + 4)?,
                int_at(font_characters, at + 8)?,
                int_at(font_characters, at + 12)?,
            );
            let index = *font_characters.get(at + 16).ok_or("truncated font data")?;
            let offset = int_at(font_characters, at + 17)?;
            let mut source = Image::new(w.max(1) as usize, line as usize, 1);
            if w > 0 && h > 0 && *character != Some(' ') {
                if let std::collections::hash_map::Entry::Vacant(slot) = pages.entry(index) {
                    let reference = int_at(refs, 4 + index as usize * 4)?;
                    let texture = Texture::read(&package, reference, &context.source.cooked)?;
                    if texture.format != "PF_G8" {
                        return Err(format!(
                            "{}: expected PF_G8 font atlas, got {}",
                            texture.name, texture.format
                        ));
                    }
                    let mip = texture
                        .mip(&package, 4096)?
                        .ok_or_else(|| format!("{}: no data", texture.name))?;
                    slot.insert(Image {
                        width: mip.width as usize,
                        height: mip.height as usize,
                        channels: 1,
                        data: mip.data,
                    });
                }
                let page = &pages[&index];
                let crop = page.crop(u as i64, v as i64, (u + w) as i64, (v + h) as i64);
                source.paste(&crop, 0, offset as i64);
            }
            let width = py_round(w as f64 * scale).max(1) as usize;
            let glyph = raster_glyph(&source, width, cell, context.quality);
            glyphs.push(((s, code), glyph, (w as f64 + kerning) * scale));
        }
    }

    // Shelf packing with a 1 texel gap.
    let (mut x, mut y, mut shelf) = (0, 0, 0);
    let mut at = Vec::with_capacity(glyphs.len());
    for (_, glyph, _) in &glyphs {
        if x + glyph.width + 1 > atlas_width {
            (x, y, shelf) = (0, y + shelf + 1, 0);
        }
        at.push((x, y));
        x += glyph.width + 1;
        shelf = shelf.max(glyph.height);
    }
    let height = 1usize << bit_length(y + shelf).max(2);
    let mut alpha = Image::new(atlas_width, height, 1);
    for ((_, glyph, _), (gx, gy)) in glyphs.iter().zip(&at) {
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
    let texture = textures.add_image(&atlas) as i32;

    let mut records = Vec::new();
    for (s, size) in sizes.iter().enumerate() {
        let scale = size * STAGE_SCALE / em;
        for value in [*size, line as f64 * scale, kerning * scale] {
            records.extend((value as f32).to_le_bytes());
        }
        records.extend((py_round(line as f64 * scale) as u32).to_le_bytes());
        records.extend(texture.to_le_bytes());
        records.extend(first.to_le_bytes());
        records.extend((characters.len() as u32).to_le_bytes());
        for (k, ((size_index, _), glyph, advance)) in glyphs.iter().enumerate() {
            if *size_index != s {
                continue;
            }
            let (gx, gy) = at[k];
            for value in [gx, gy, glyph.width, glyph.height] {
                records.extend((value as u16).to_le_bytes());
            }
            records.extend((*advance as f32).to_le_bytes());
        }
    }
    Ok(records)
}

fn menu_fallback_glyph(font: &ab_glyph::FontArc, character: char, pitch: f32) -> Result<(Image, f32), String> {
    menu_fallback_glyph_scaled(font, character, pitch, 1)
}

fn menu_fallback_glyph_scaled(font: &ab_glyph::FontArc, character: char, pitch: f32, raster: u32) -> Result<(Image, f32), String> {
    use ab_glyph::{Font, ScaleFont};
    let scale = 18.0 * font.height_unscaled() / font.units_per_em().ok_or("Fallback font has no em size")?;
    let scaled = font.as_scaled(scale * raster as f32);
    let glyph = scaled.scaled_glyph(character);
    if glyph.id.0 == 0 { return Err(format!("Menu fallback font missing U+{:04X}", character as u32)); }
    let advance = scaled.h_advance(glyph.id) / raster as f32;
    let outline = font.outline_glyph(glyph).ok_or_else(|| format!("Menu fallback glyph has no outline: {character}"))?;
    let bounds = outline.px_bounds();
    let width = (bounds.width().ceil() as usize).max(1);
    let glyph_height = (bounds.height().ceil() as usize).max(1);
    let height = (pitch.ceil() as usize * raster as usize).max(glyph_height);
    let top = (raster as usize).min(height - glyph_height);
    let mut image = Image::from_rgba(width, height, vec![0; width * height * 4]);
    outline.draw(|x, y, coverage| {
        let offset = ((y as usize + top) * width + x as usize) * 4;
        image.data[offset..offset + 4].copy_from_slice(&[255, 255, 255, (coverage * 255.0).round() as u8]);
    });
    Ok((image, advance))
}

#[test]
fn menu_fallback_covers_approved_cjk_glyphs() {
    let font = ab_glyph::FontArc::try_from_slice(include_bytes!("../menu_fallback.ttf")).unwrap();
    let characters: std::collections::BTreeSet<_> = include_str!("../menu_translations.tsv").chars()
        .filter(|character| ('\u{AC00}'..='\u{D7A3}').contains(character)
            || ('\u{4E00}'..='\u{9FFF}').contains(character))
        .chain(['\u{2039}', '\u{203A}']).collect();
    assert!(characters.contains(&'\u{B36E}'));
    assert!(characters.contains(&'\u{5706}'));
    for character in characters {
        let (image, advance) = menu_fallback_glyph(&font, character, 24.0).unwrap();
        assert!(advance.is_finite() && advance > 0.0);
        assert!(image.width > 0 && image.height >= 24);
        assert!(image.data.chunks_exact(4).any(|pixel| pixel[3] > 0));
    }
    assert!(menu_fallback_glyph(&font, '\u{10FFFF}', 24.0).is_err());
}

pub fn language_font(context: &Context, code: &str, characters: &std::collections::BTreeSet<char>) -> Result<(), String> {
    let font = match code {
        "zh-Hans" => "MN9FontsAsian.MN9Font_CHS",
        "zh-Hant" => "MN9FontsAsian.MN9Font_CHT",
        "ko" => "MN9FontsAsian.MN9Font_KOR",
        _ => "mn9fonts.MN9FontTest000",
    };
    let package = context.resolver.package("MN9Game")?;
    let movie = super::movie::movie_of(&package, "CokMessage.CokMessage")?;
    let mut textures = Textures::new(&package, &context.source.cooked, &movie, "CokMessage.");
    textures.quality = context.quality;
    let characters: Vec<_> = characters.iter().copied().filter(|character| !character.is_control()).collect();
    let fonts = context.resolver.package("Startup_LOC_INT")?;
    let mut remaining: std::collections::BTreeSet<_> = characters.iter().copied().collect();
    let mut groups = Vec::new();
    for candidate in [font, "mn9fonts.MN9FontTest000", "MN9FontsAsian.MN9Font_CHS", "MN9FontsAsian.MN9Font_CHT", "MN9FontsAsian.MN9Font_KOR"] {
        if remaining.is_empty() { break; }
        let index = fonts.lookup(candidate).ok_or_else(|| format!("font {candidate} not found"))?;
        let (properties, tail) = fonts.read_object(index)?;
        let remap = font_char_remap(&fonts, &properties, tail)?;
        let count = properties.raw("Characters").ok_or("font without Characters")?
            .get(..4).ok_or("truncated font data")?;
        let count = u32::from_le_bytes(count.try_into().unwrap()) as usize;
        let available: Vec<_> = remaining.iter().copied()
            .filter(|character| remap.get(&(*character as u32)).is_some_and(|index| *index < count)).collect();
        for character in &available { remaining.remove(character); }
        if !available.is_empty() { groups.push((candidate, available)); }
    }
    let mut glyphs = Vec::new();
    let mut pitch = 18.0_f32;
    for (font, group) in groups {
                for chunk in group.chunks(128) {
                        let mapped: Vec<_> = chunk.iter().copied().map(Some).collect();
                        let records = font_records_from(context, &[36.0], &mut textures, &mapped, 0, font, true)?;
                        pitch = pitch.max(f32::from_le_bytes(records[4..8].try_into().unwrap()));
                        let texture = u32::from_le_bytes(records[16..20].try_into().unwrap());
                        for (character, glyph) in chunk.iter().zip(records[28..].chunks_exact(12)) {
                                let mut record = texture.to_le_bytes().to_vec();
                                record.extend(glyph);
                                glyphs.push((*character as u32, record));
                        }
        }
    }
    if !remaining.is_empty() {
        let fallback = ab_glyph::FontArc::try_from_slice(include_bytes!("../menu_fallback.ttf"))
            .map_err(|error| format!("Invalid menu fallback font: {error}"))?;
        let missing: String = remaining.iter()
            .filter(|&&character| menu_fallback_glyph(&fallback, character, pitch).is_err()).collect();
        if !missing.is_empty() {
            return Err(format!("{code}: menu fallback font lacks {missing:?}"));
        }
        for character in remaining {
            let (image, advance) = menu_fallback_glyph_scaled(&fallback, character, pitch, context.quality.raster_scale())?;
            let texture = textures.add_image(&image) as u32;
            let mut record = texture.to_le_bytes().to_vec();
            for value in [0, 0, image.width as u16, image.height as u16] { record.extend(value.to_le_bytes()); }
            record.extend(advance.to_le_bytes());
            glyphs.push((character as u32, record));
            pitch = pitch.max(image.height as f32 / context.quality.raster_scale() as f32);
        }
    }
    glyphs.sort_by_key(|(character, _)| *character);
    if textures.images.len() > 64 || textures.images.iter().any(|image| image.width > 2048 || image.height > 2048) {
        return Err(format!("{code}: language font exceeds the runtime atlas budget"));
    }
    let mut output = b"MNLG".to_vec();
    let raster = context.quality.raster_scale();
    for value in [if raster > 1 { 2 } else { 1 }, textures.images.len() as u32, characters.len() as u32] { output.extend(value.to_le_bytes()); }
    output.extend(pitch.to_le_bytes());
    if raster > 1 { output.extend((1.0 / raster as f32).to_le_bytes()); }
    write_textures(&mut output, &textures.images);
    for (character, record) in glyphs {
        output.extend(character.to_le_bytes());
        output.extend(record);
    }
    context.write(&format!("languages/{code}/font.bin"), &output)
}

/// Sorted distinct text field heights of a movie.
pub fn text_sizes(movie: &Movie) -> Vec<f64> {
    let mut sizes: Vec<f64> = movie
        .characters()
        .filter_map(|(_, character)| match character {
            Character::Text(text) => text.height,
            _ => None,
        })
        .collect();
    sizes.sort_by(|a, b| a.partial_cmp(b).unwrap());
    sizes.dedup();
    sizes
}

pub fn write_textures(out: &mut Vec<u8>, images: &[Image]) {
    for image in images {
        out.extend((image.width as u16).to_le_bytes());
        out.extend((image.height as u16).to_le_bytes());
        out.extend(&image.data);
    }
}

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = super::movie::movie_of(&package, "CokMessage.CokMessage")?;
    let mut textures = Textures::new(&package, &context.source.cooked, &movie, "CokMessage.");
    textures.quality = context.quality;

    let sizes = text_sizes(&movie);
    let mut windows = Vec::new();
    for window in &WINDOWS {
        windows.extend(window_record(&movie, &mut textures, window, &sizes)?);
    }
    let mut faces = Vec::new();
    let face_list = face_bitmaps(&movie)?;
    for (label, (bitmap, _)) in &face_list {
        let mut name = [0u8; 16];
        let bytes = label.as_bytes();
        let count = bytes.len().min(16);
        name[..count].copy_from_slice(&bytes[..count]);
        faces.extend(name);
        faces.extend((textures.add_bitmap(*bitmap)? as i32).to_le_bytes());
    }
    let fonts = font_records(context, &sizes, &mut textures)?;

    let mut out = b"MN9M".to_vec();
    for value in [1, textures.images.len(), face_list.len(), sizes.len()] {
        out.extend((value as u32).to_le_bytes());
    }
    write_textures(&mut out, &textures.images);
    out.extend(faces);
    out.extend(windows);
    out.extend(fonts);
    context.write("message.bin", &out)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn message_text_keeps_accents_and_punctuation() {
        assert_eq!(encode_message("Sacré bleu!").unwrap(), b"Sacr\xE9 bleu!");
        // Windows-1252 places typographic quotes, dashes and the ellipsis in 0x80..0x9F.
        assert_eq!(
            encode_message("It\u{2019}s\u{2026} \u{2014}\n").unwrap(),
            b"It\x92s\x85 \x97\n"
        );
        for code in FIRST_CHAR..=FONT_LAST {
            if let Some(c) = message_char(code) {
                assert_eq!(encode_message(&c.to_string()).unwrap(), [code as u8]);
            }
        }
        assert!(encode_message("\u{30ED}").is_err());
        assert_eq!(message_field("Café", 4).unwrap(), b"Caf\0");
    }
}
