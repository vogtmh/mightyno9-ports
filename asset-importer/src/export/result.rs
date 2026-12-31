//! Stage result screen (MN9Game ResultBasic.ResultBasic) -> result.bin (export_result.py).

use std::collections::HashMap;
use std::rc::Rc;

use super::absorb::goto;
use super::message::{premultiply, xform};
use super::movie::{
    cx_mul, mat_mul, movie_of, py_round, shape_quads, stage_texture_quality, stem, texture_rgba, Bitmap,
    Instance, BLEND_ADD, STAGE_OFFSET_Y, STAGE_SCALE,
};
use super::Context;
use crate::image::{Filter, Image};
use crate::swf::{
    py_float, py_repr, Character, CxForm, EditText, Fill, Matrix, Movie, Shape, IDENTITY, NO_CX,
};
use crate::ue3::assets::Texture;
use crate::ue3::Package;

/// Through fadeOut; f169 calls ResultEnd.
const ROOT_FRAMES: usize = 170;
/// Must match src/result_screen.h (slot order).
const GROUPS: [(&str, usize); 12] = [
    ("time", 6),
    ("damage", 3),
    ("defeat", 3),
    ("combo", 3),
    ("average", 5),
    ("timeBonus", 7),
    ("damageBonus", 7),
    ("defeatBonus", 7),
    ("comboBonus", 7),
    ("averageBonus", 7),
    ("scoreStage", 11),
    ("windowBase.scoreAll", 11),
];
const HIDDEN: &str = "windowBase.onlineID";
/// MN9Game.int [MN9UIResult], per text-field character.
const TEXTS: [(u16, &str); 8] = [
    (73, "Clear Time"),
    (75, "Damage"),
    (77, "Kills"),
    (79, "Combos"),
    (81, "Xel Absorptivity Average"),
    (83, "Total Score"),
    (15, "Score"),
    (57, "OK"),
];
const BUTTON_FRAMES: usize = 80;

fn slots() -> Vec<String> {
    let mut out: Vec<String> = GROUPS
        .iter()
        .flat_map(|(group, n)| (1..=*n).map(move |k| format!("{group}.scoreCount{k:02}")))
        .collect();
    out.push("rank".into());
    out.push("windowBase.buttonNext".into());
    out
}

/// MN9FontTest000 glyphs rendered to view pixels (as export_message font_records does).
struct Font {
    package: Rc<Package>,
    characters: Vec<u8>,
    remap: HashMap<u32, usize>,
    refs: Vec<u8>,
    kerning: f64,
    line: i64,
    em: f64,
    pages: HashMap<u8, Image>,
}

impl Font {
    fn load(context: &Context) -> Result<Self, String> {
        let package = context.resolver.package("Startup_LOC_INT")?;
        let index = package
            .lookup("mn9fonts.MN9FontTest000")
            .ok_or("font mn9fonts.MN9FontTest000 not found")?;
        let (props, tail) = package.read_object(index)?;
        let number = |key: &str| {
            props
                .number(key)
                .ok_or_else(|| format!("font without {key}"))
        };
        Ok(Self {
            remap: super::message::font_char_remap(&package, &props, tail)?,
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
            pages: HashMap::new(),
            package,
        })
    }

    fn page(&mut self, index: u8, context: &Context) -> Result<&Image, String> {
        if let std::collections::hash_map::Entry::Vacant(slot) = self.pages.entry(index) {
            let at = 4 + index as usize * 4;
            let bytes = self.refs.get(at..at + 4).ok_or("truncated font textures")?;
            let reference = i32::from_le_bytes(bytes.try_into().unwrap());
            let texture = Texture::read(&self.package, reference, &context.source.cooked)?;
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

    /// White text with coverage alpha in view pixels, and the advance width in view pixels.
    fn render(&mut self, text: &str, size: f64, context: &Context) -> Result<(Image, f64), String> {
        let scale = size * STAGE_SCALE / self.em;
        let raster = context.quality.raster_scale() as usize;
        let cell = py_round(self.line as f64 * scale) as usize;
        let mut glyphs = Vec::new();
        let mut x = 0.0f64;
        for ch in text.chars() {
            let code = ch as u32;
            let index = self
                .remap
                .get(&code)
                .ok_or_else(|| format!("no glyph for {ch:?}"))?;
            let at = 4 + index * 21;
            let c = self
                .characters
                .get(at..at + 21)
                .ok_or("truncated font characters")?;
            let int = |o: usize| i32::from_le_bytes(c[o..o + 4].try_into().unwrap());
            let (u, v, w, h, index, offset) = (int(0), int(4), int(8), int(12), c[16], int(17));
            if w > 0 && h > 0 && code != 32 {
                let mut source = Image::new(w as usize, self.line as usize, 1);
                let crop = self.page(index, context)?.crop(
                    u as i64,
                    v as i64,
                    (u + w) as i64,
                    (v + h) as i64,
                );
                source.paste(&crop, 0, offset as i64);
                let width = py_round(w as f64 * scale).max(1) as usize;
                glyphs.push((py_round(x) * raster as i64, source.resize(width * raster, cell * raster, Filter::Lanczos)));
            }
            x += (w as f64 + self.kerning) * scale;
        }
        let width = (((x + 0.999) as i64 + 7) / 8 * 8).max(8) as usize;
        let cell = cell * raster;
        let width = width * raster;
        let mut cov = Image::new(width, cell, 1);
        for (gx, glyph) in glyphs {
            let mut under = cov.crop(gx, 0, gx + glyph.width as i64, cell as i64);
            for (value, g) in under.data.iter_mut().zip(&glyph.data) {
                *value = (*value).max(*g);
            }
            cov.paste(&under, gx, 0);
        }
        let image = Image::from_rgba(
            width,
            cell,
            cov.data.iter().flat_map(|&a| [255, 255, 255, a]).collect(),
        );
        Ok((image, x))
    }
}

#[derive(Debug, Clone, PartialEq)]
enum Key {
    Bitmap(u32),
    Solid,
    Text(String, f64),
}

impl Key {
    /// Python `str(key)`, the sort key of the texture list.
    fn repr(&self) -> String {
        match self {
            Key::Bitmap(id) => id.to_string(),
            Key::Solid => "solid".into(),
            Key::Text(text, size) => format!("('text', {}, {})", py_repr(text), py_float(*size)),
        }
    }
}

struct Quad {
    key: Key,
    blend: u8,
    matrix: Matrix,
    width: f64,
    height: f64,
    cx: CxForm,
}

/// Slot names and the transforms found for them this frame.
type SlotSink<'a> = Option<(&'a [String], &'a mut Vec<Option<(Matrix, CxForm)>>)>;

struct Collector<'a> {
    movie: &'a Movie,
    context: &'a Context,
    font: Font,
    texts: Vec<((String, f64), (Image, f64))>,
    /// Per text: its field's left edge relative to the drawn text, the field width and alignment (stage units).
    fields: Vec<((String, f64), (f64, f64, u32))>,
}

impl Collector<'_> {
    fn text_quad(
        &mut self,
        text_field: &EditText,
        cid: u16,
        m: &Matrix,
        c: &CxForm,
        out: &mut Vec<Quad>,
    ) -> Result<(), String> {
        let Some(&(_, text)) = TEXTS.iter().find(|(known, _)| *known == cid) else {
            return Ok(());
        };
        let size = text_field.height.ok_or("text field without height")?;
        let key = (text.to_owned(), size);
        let position = match self.texts.iter().position(|(known, _)| *known == key) {
            Some(position) => position,
            None => {
                let rendered = self.font.render(text, size, self.context)?;
                self.texts.push((key.clone(), rendered));
                self.texts.len() - 1
            }
        };
        let (image, advance) = &self.texts[position].1;
        let [x0, x1, y0, _] = text_field.bounds;
        // Flash text gutter.
        let mut x = x0 + 2.0;
        match text_field.align {
            Some(2) => x += (x1 - x0 - 4.0 - advance / STAGE_SCALE) / 2.0,
            Some(1) => x = x1 - 2.0 - advance / STAGE_SCALE,
            _ => {}
        }
        if !self.fields.iter().any(|(known, _)| *known == key) {
            let align = match text_field.align { Some(2) => 2, Some(1) => 1, _ => 0 };
            self.fields.push((key.clone(), (x0 + 2.0 - x, x1 - x0 - 4.0, align)));
        }
        let colour = text_field
            .color
            .unwrap_or([255; 4])
            .map(|v| v as f64 / 255.0);
        let mul = [0, 1, 2, 3].map(|i| c.mul[i] * colour[i]);
        out.push(Quad {
            key: Key::Text(key.0, key.1),
            blend: 1,
            matrix: mat_mul(m, &[1.0, 0.0, 0.0, 1.0, x, y0 + 2.0]),
            width: image.width as f64 / STAGE_SCALE / self.context.quality.raster_scale() as f64,
            height: image.height as f64 / STAGE_SCALE / self.context.quality.raster_scale() as f64,
            cx: CxForm { mul, add: c.add },
        });
        Ok(())
    }

    fn shape(
        &self,
        shape: &Shape,
        m: &Matrix,
        c: &CxForm,
        blend: u8,
        out: &mut Vec<Quad>,
    ) -> Result<(), String> {
        if let [Fill::Solid(color)] = shape.fills.as_slice() {
            let [x0, x1, y0, y1] = shape.bounds;
            let colour = color.map(|v| v as f64 / 255.0);
            let mul = [0, 1, 2, 3].map(|i| c.mul[i] * colour[i]);
            out.push(Quad {
                key: Key::Solid,
                blend,
                matrix: mat_mul(m, &[(x1 - x0) / 8.0, 0.0, 0.0, (y1 - y0) / 8.0, x0, y0]),
                width: 8.0,
                height: 8.0,
                cx: CxForm { mul, add: c.add },
            });
            return Ok(());
        }
        let mut quads = Vec::new();
        shape_quads(self.movie, shape, m, c, blend, &mut quads)?;
        for q in quads {
            let Bitmap::Id(id) = q.bitmap else {
                unreachable!("shape quads come from SWF bitmaps");
            };
            out.push(Quad {
                key: Key::Bitmap(id),
                blend: q.blend,
                matrix: q.matrix,
                width: q.width,
                height: q.height,
                cx: q.cx,
            });
        }
        Ok(())
    }

    #[allow(clippy::too_many_arguments)] // Mirrors Collector.collect of export_result.py.
    fn collect(
        &mut self,
        inst: &Instance,
        matrix: &Matrix,
        cx: &CxForm,
        path: &str,
        out: &mut Vec<Quad>,
        mut slots: SlotSink,
        blend: u8,
    ) -> Result<(), String> {
        for (depth, item) in &inst.items {
            let sub = match &item.name {
                Some(name) if !path.is_empty() => format!("{path}.{name}"),
                Some(name) => name.clone(),
                None => format!("{path}.#{depth}"),
            };
            if sub == HIDDEN {
                continue;
            }
            let m = mat_mul(matrix, &item.matrix);
            let c = cx_mul(cx, &item.cx);
            if let Some((names, found)) = slots.as_mut() {
                if let Some(slot) = names.iter().position(|name| *name == sub) {
                    found[slot] = Some((m, c));
                    continue;
                }
            }
            let blend = if item.blend == BLEND_ADD {
                BLEND_ADD
            } else {
                blend
            };
            let character = item
                .character
                .ok_or("display list item without character")?;
            match self.movie.character(character as u32)? {
                Character::Sprite(_) => {
                    let child = item
                        .instance
                        .as_ref()
                        .ok_or("sprite item without instance")?;
                    let slots = slots.as_mut().map(|(names, found)| (*names, &mut **found));
                    self.collect(child, &m, &c, &sub, out, slots, blend)?;
                }
                Character::Shape(shape) => self.shape(shape, &m, &c, blend, out)?,
                Character::Text(text) => self.text_quad(text, character, &m, &c, out)?,
                Character::Image => {}
            }
        }
        Ok(())
    }
}

/// Static content of a clip at the given frames (gotoAndPlay a label block that stops on its 5th frame).
fn clip_frames(
    collector: &mut Collector,
    character: u16,
    frames: &[usize],
) -> Result<Vec<Vec<Quad>>, String> {
    let movie = collector.movie;
    let timeline = super::absorb::sprite(movie, character)?;
    let mut out = Vec::new();
    for &frame in frames {
        let mut inst = Instance::new(timeline.clone());
        inst.advance(movie, &mut Vec::new())?;
        goto(movie, &mut inst, frame)?;
        let mut quads = Vec::new();
        collector.collect(&inst, &IDENTITY, &NO_CX, "", &mut quads, None, 1)?;
        out.push(quads);
    }
    Ok(out)
}

fn label_frames(movie: &Movie, character: u16, labels: &[String]) -> Result<Vec<usize>, String> {
    let timeline = super::absorb::sprite(movie, character)?;
    labels
        .iter()
        .map(|label| super::absorb::label(&timeline, label).map(|frame| frame + 4))
        .collect()
}

pub fn run(context: &Context) -> Result<(), String> {
    let package = context.resolver.package("MN9Game")?;
    let movie = movie_of(&package, "ResultBasic.ResultBasic")?;
    let mut collector = Collector {
        movie: &movie,
        context,
        font: Font::load(context)?,
        texts: Vec::new(),
        fields: Vec::new(),
    };
    let view: Matrix = [STAGE_SCALE, 0.0, 0.0, STAGE_SCALE, 0.0, STAGE_OFFSET_Y];
    let slot_names = slots();

    let mut root = Instance::new(Rc::new(movie.root.clone()));
    let mut sink = Vec::new();
    let mut frames = Vec::new();
    let mut slot_frames = Vec::new();
    for _ in 0..ROOT_FRAMES {
        root.stopped = false;
        root.advance(&movie, &mut sink)?;
        let mut out = Vec::new();
        let mut found = vec![None; slot_names.len()];
        collector.collect(
            &root,
            &view,
            &NO_CX,
            "",
            &mut out,
            Some((&slot_names, &mut found)),
            1,
        )?;
        if let Some(missing) = found.iter().position(Option::is_none) {
            return Err(format!(
                "frame {}: slot {} missing",
                frames.len(),
                slot_names[missing]
            ));
        }
        frames.push(out);
        slot_frames.push(found.into_iter().map(Option::unwrap).collect::<Vec<_>>());
    }

    let named_root = |name: &str| -> Result<u16, String> {
        movie
            .root
            .frames
            .iter()
            .flat_map(|frame| &frame.place)
            .rfind(|place| place.name.as_deref() == Some(name))
            .and_then(|place| place.character)
            .ok_or_else(|| format!("root has no {name} clip"))
    };
    let score_stage = super::absorb::sprite(&movie, named_root("scoreStage")?)?;
    let digit_char = score_stage.frames[0].place[0]
        .character
        .ok_or("scoreStage digit without character")?;
    let digit_labels: Vec<String> = (0..10)
        .map(|d| format!("num{d}"))
        .chain(["plus".to_owned(), "minus".to_owned()])
        .collect();
    let digit_frames = label_frames(&movie, digit_char, &digit_labels)?;
    let digits = clip_frames(&mut collector, digit_char, &digit_frames)?;
    let rank_labels: Vec<String> = "sabcdef"
        .chars()
        .flat_map(|r| ["", "Minus", "Plus"].map(|s| format!("{r}{s}")))
        .collect();
    let rank_char = named_root("rank")?;
    let rank_frames = label_frames(&movie, rank_char, &rank_labels)?;
    let ranks = clip_frames(&mut collector, rank_char, &rank_frames)?;
    let window = super::absorb::sprite(&movie, named_root("windowBase")?)?;
    let button_char = window
        .frames
        .iter()
        .flat_map(|frame| &frame.place)
        .find(|place| place.name.as_deref() == Some("buttonNext"))
        .and_then(|place| place.character)
        .ok_or("windowBase has no buttonNext")?;
    let mut inst = Instance::new(super::absorb::sprite(&movie, button_char)?);
    let mut button = Vec::new();
    for _ in 0..BUTTON_FRAMES {
        inst.stopped = false;
        inst.advance(&movie, &mut sink)?;
        let mut quads = Vec::new();
        collector.collect(&inst, &IDENTITY, &NO_CX, "", &mut quads, None, 1)?;
        button.push(quads);
    }

    let sets = [digits, ranks, button];
    let mut keys: Vec<(String, Key)> = Vec::new();
    for quad in frames.iter().chain(sets.iter().flatten()).flatten() {
        let repr = quad.key.repr();
        if !keys.iter().any(|(known, _)| *known == repr) {
            keys.push((repr, quad.key.clone()));
        }
    }
    keys.sort_by(|a, b| a.0.cmp(&b.0));
    let mut images = Vec::new();
    for (_, key) in &keys {
        let rgba = match key {
            Key::Solid => Image::from_rgba(8, 8, vec![255; 8 * 8 * 4]),
            Key::Text(text, size) => collector
                .texts
                .iter()
                .find(|((known, known_size), _)| known == text && known_size == size)
                .map(|(_, (image, _))| image.clone())
                .unwrap(),
            Key::Bitmap(id) => {
                let info = movie
                    .images
                    .get(id)
                    .ok_or_else(|| format!("missing SWF bitmap {id}"))?;
                let stem = stem(&info.file);
                let mut lower = stem.chars();
                let lowered: String = lower
                    .next()
                    .map(|first| first.to_lowercase().chain(lower).collect())
                    .unwrap_or_default();
                let name = [
                    format!("ResultBasic.{stem}"),
                    format!("ResultBasic.{lowered}"),
                ]
                .into_iter()
                .find(|name| package.lookup(name).is_some())
                .ok_or_else(|| format!("no texture for {stem}"))?;
                let rgba = texture_rgba(&package, &context.source.cooked, &name)?;
                stage_texture_quality(&rgba, info.width as f64, info.height as f64, context.quality)
            }
        };
        images.push(premultiply(&rgba));
    }

    let quad = |q: &Quad| -> Vec<u8> {
        let k = keys.iter().position(|(_, key)| *key == q.key).unwrap() as i32;
        let index = if q.blend == BLEND_ADD { !k } else { k };
        let mut out = index.to_le_bytes().to_vec();
        out.extend((q.width as f32).to_le_bytes());
        out.extend((q.height as f32).to_le_bytes());
        out.extend(xform(&q.matrix, &q.cx));
        out
    };
    let block = |entries: &[Vec<Quad>]| -> Vec<u8> {
        let mut ranges = Vec::new();
        let mut quads = Vec::new();
        let mut count = 0u32;
        for frame in entries {
            ranges.extend(count.to_le_bytes());
            ranges.extend((frame.len() as u32).to_le_bytes());
            for q in frame {
                quads.extend(quad(q));
                count += 1;
            }
        }
        let mut out = count.to_le_bytes().to_vec();
        out.extend(ranges);
        out.extend(quads);
        out
    };

    let mut out = b"MN9R".to_vec();
    for value in [2, images.len(), frames.len(), slot_names.len()] {
        out.extend((value as u32).to_le_bytes());
    }
    out.extend((movie.rate as f32).to_le_bytes());
    super::message::write_textures(&mut out, &images);
    out.extend(block(&frames));
    for frame in &slot_frames {
        for (m, c) in frame {
            out.extend(xform(m, c));
        }
    }
    for set in &sets {
        out.extend((set.len() as u32).to_le_bytes());
        out.extend(block(set));
    }
    // v2: the label textures, so the runtime can draw them in another language (src/stage_result.h).
    let labels: Vec<_> = keys.iter().enumerate().filter_map(|(index, (_, key))| match key {
        Key::Text(text, size) => collector.fields.iter()
            .find(|((known, known_size), _)| known == text && known_size == size)
            .map(|(_, field)| (index, text, *field)),
        _ => None,
    }).collect();
    out.extend((labels.len() as u32).to_le_bytes());
    for (index, text, (left, width, align)) in labels {
        out.extend((index as u32).to_le_bytes());
        out.extend((left as f32).to_le_bytes());
        out.extend((width as f32).to_le_bytes());
        out.extend(align.to_le_bytes());
        out.extend((text.len() as u32).to_le_bytes());
        out.extend(text.as_bytes());
    }
    context.write("result.bin", &out)
}
