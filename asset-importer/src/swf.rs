//! Minimal reader for the Scaleform GFX (SWF 8 + GFx tags) movies cooked into MN9's SwfMovie objects (swf.py).
//! Enough to recover static layout and timelines: bitmaps, bitmap-filled shapes, edit texts, sprites with
//! PlaceObject/RemoveObject per frame, frame labels and AS2 actions (fscommand, stop, goto).

use std::collections::HashMap;

pub type Matrix = [f64; 6];
pub const IDENTITY: Matrix = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0];

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct CxForm {
    pub mul: [f64; 4],
    pub add: [f64; 4],
}

pub const NO_CX: CxForm = CxForm {
    mul: [1.0; 4],
    add: [0.0; 4],
};

type Result<T> = std::result::Result<T, String>;

struct Bits<'a> {
    data: &'a [u8],
    byte: usize,
    bit: u32,
}

impl<'a> Bits<'a> {
    fn new(data: &'a [u8], byte: usize) -> Self {
        Self { data, byte, bit: 0 }
    }

    fn u(&mut self, count: u32) -> Result<u32> {
        let mut value = 0u32;
        for _ in 0..count {
            let byte = *self.data.get(self.byte).ok_or("SWF bit read past end")?;
            value = (value << 1) | ((byte >> (7 - self.bit)) & 1) as u32;
            self.bit += 1;
            if self.bit == 8 {
                self.bit = 0;
                self.byte += 1;
            }
        }
        Ok(value)
    }

    fn s(&mut self, count: u32) -> Result<i64> {
        let value = self.u(count)? as i64;
        Ok(if count > 0 && value & (1 << (count - 1)) != 0 {
            value - (1 << count)
        } else {
            value
        })
    }

    fn align(&mut self) -> usize {
        if self.bit != 0 {
            self.bit = 0;
            self.byte += 1;
        }
        self.byte
    }
}

fn rect(b: &mut Bits) -> Result<[f64; 4]> {
    let n = b.u(5)?;
    Ok([
        b.s(n)? as f64 / 20.0,
        b.s(n)? as f64 / 20.0,
        b.s(n)? as f64 / 20.0,
        b.s(n)? as f64 / 20.0,
    ])
}

fn matrix(b: &mut Bits) -> Result<Matrix> {
    let (mut sx, mut sy, mut r0, mut r1) = (1.0, 1.0, 0.0, 0.0);
    if b.u(1)? != 0 {
        let n = b.u(5)?;
        sx = b.s(n)? as f64 / 65536.0;
        sy = b.s(n)? as f64 / 65536.0;
    }
    if b.u(1)? != 0 {
        let n = b.u(5)?;
        r0 = b.s(n)? as f64 / 65536.0;
        r1 = b.s(n)? as f64 / 65536.0;
    }
    let n = b.u(5)?;
    let tx = b.s(n)? as f64 / 20.0;
    let ty = b.s(n)? as f64 / 20.0;
    b.align();
    Ok([sx, r0, r1, sy, tx, ty])
}

fn cxform(b: &mut Bits, alpha: bool) -> Result<CxForm> {
    let add = b.u(1)? != 0;
    let mul = b.u(1)? != 0;
    let n = b.u(4)?;
    let count = if alpha { 4 } else { 3 };
    let mut out = NO_CX;
    if mul {
        for value in out.mul.iter_mut().take(count) {
            *value = b.s(n)? as f64 / 256.0;
        }
    }
    if add {
        for value in out.add.iter_mut().take(count) {
            *value = b.s(n)? as f64;
        }
    }
    b.align();
    Ok(out)
}

fn u16_at(data: &[u8], at: usize) -> Result<u16> {
    data.get(at..at + 2)
        .map(|b| u16::from_le_bytes([b[0], b[1]]))
        .ok_or_else(|| "SWF read past end".into())
}

fn u32_at(data: &[u8], at: usize) -> Result<u32> {
    data.get(at..at + 4)
        .map(|b| u32::from_le_bytes(b.try_into().unwrap()))
        .ok_or_else(|| "SWF read past end".into())
}

fn byte_at(data: &[u8], at: usize) -> Result<u8> {
    data.get(at)
        .copied()
        .ok_or_else(|| "SWF read past end".into())
}

/// Latin-1 string up to the next NUL, and the offset after it.
fn cstr(data: &[u8], at: usize) -> Result<(String, usize)> {
    let end = data
        .get(at..)
        .and_then(|rest| rest.iter().position(|&b| b == 0))
        .ok_or("unterminated SWF string")?
        + at;
    Ok((data[at..end].iter().map(|&b| b as char).collect(), end + 1))
}

/// Python `repr(str)` for latin-1 strings.
pub fn py_repr(text: &str) -> String {
    let quote = if text.contains('\'') && !text.contains('"') {
        '"'
    } else {
        '\''
    };
    let mut out = String::from(quote);
    for c in text.chars() {
        match c {
            '\\' => out.push_str("\\\\"),
            '\t' => out.push_str("\\t"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            c if c == quote => {
                out.push('\\');
                out.push(c);
            }
            c if (c as u32) < 0x20 || (0x7f..=0xa0).contains(&(c as u32)) || c as u32 == 0xad => {
                out.push_str(&format!("\\x{:02x}", c as u32));
            }
            c => out.push(c),
        }
    }
    out.push(quote);
    out
}

/// Python `repr(float)`.
pub fn py_float(value: f64) -> String {
    if value.is_nan() {
        return "nan".into();
    }
    if value.is_infinite() {
        return if value > 0.0 {
            "inf".into()
        } else {
            "-inf".into()
        };
    }
    let scientific = format!("{value:e}");
    let (mantissa, exponent) = scientific.split_once('e').unwrap();
    let exponent: i32 = exponent.parse().unwrap();
    let negative = mantissa.starts_with('-');
    let digits: String = mantissa.chars().filter(|c| c.is_ascii_digit()).collect();
    let sign = if negative { "-" } else { "" };
    if (-4..16).contains(&exponent) {
        let point = exponent + 1;
        let body = if point <= 0 {
            format!("0.{}{digits}", "0".repeat((-point) as usize))
        } else if point as usize >= digits.len() {
            format!("{digits}{}.0", "0".repeat(point as usize - digits.len()))
        } else {
            format!(
                "{}.{}",
                &digits[..point as usize],
                &digits[point as usize..]
            )
        };
        format!("{sign}{body}")
    } else {
        let mantissa = if digits.len() > 1 {
            format!("{}.{}", &digits[..1], &digits[1..])
        } else {
            digits
        };
        format!(
            "{sign}{mantissa}e{}{:02}",
            if exponent < 0 { '-' } else { '+' },
            exponent.abs()
        )
    }
}

#[derive(Debug, Clone, Default)]
pub struct Place {
    pub depth: u16,
    pub moved: bool,
    pub character: Option<u16>,
    pub matrix: Option<Matrix>,
    pub cx: Option<CxForm>,
    pub ratio: Option<u16>,
    pub name: Option<String>,
    pub clip: Option<u16>,
    pub blend: Option<u8>,
}

#[derive(Debug, Clone, Default)]
pub struct Frame {
    pub place: Vec<Place>,
    pub remove: Vec<u16>,
    pub actions: Vec<Vec<String>>,
    pub label: Option<String>,
}

#[derive(Debug, Clone, Default)]
pub struct Timeline {
    pub frames: Vec<Frame>,
    /// In definition order (Python dict order); a repeated label keeps its first position, last frame.
    pub labels: Vec<(String, usize)>,
}

impl Timeline {
    pub fn label(&self, name: &str) -> Option<usize> {
        self.labels
            .iter()
            .find(|(label, _)| label == name)
            .map(|(_, frame)| *frame)
    }
}

#[derive(Debug, Clone, PartialEq)]
pub enum Fill {
    Solid([u8; 4]),
    Gradient {
        kind: u8,
        matrix: Matrix,
        stops: Vec<(u8, [u8; 4])>,
        spread: u8,
        interpolation: u8,
    },
    Bitmap {
        bitmap: u16,
        matrix: Matrix,
        clipped: bool,
    },
}

#[derive(Debug, Clone)]
pub struct Shape {
    pub bounds: [f64; 4],
    pub fills: Vec<Fill>,
    tag: (usize, u8),
}

#[derive(Debug, Clone)]
pub struct ImageInfo {
    pub file: String,
    pub width: u16,
    pub height: u16,
}

#[derive(Debug, Clone, Default)]
pub struct EditText {
    pub bounds: [f64; 4],
    pub font: Option<u16>,
    pub height: Option<f64>,
    pub color: Option<[u8; 4]>,
    pub align: Option<u8>,
    pub layout: Option<[f64; 4]>,
    pub var: String,
    pub initial: Option<String>,
    pub html: bool,
    pub multiline: bool,
}

#[derive(Debug, Clone)]
pub enum Character {
    Sprite(std::rc::Rc<Timeline>),
    Shape(Shape),
    /// A bitmap (its data is in Movie::images).
    Image,
    Text(EditText),
}

/// One edge run of a shape outline: left/right fill (1-based, 0 = none) and points in stage pixels.
pub type EdgeRun = (usize, usize, Vec<(f64, f64)>);

pub struct Movie {
    pub rate: f64,
    data: Vec<u8>,
    pub chars: HashMap<u32, Character>,
    /// Character ids in first-definition order (Python dict iteration order).
    pub order: Vec<u32>,
    pub images: HashMap<u32, ImageInfo>,
    pub exports: Vec<(String, u16)>,
    pub root: Timeline,
}

impl Movie {
    pub fn parse(data: &[u8]) -> Result<Self> {
        if data.len() < 8 || !(data.starts_with(b"GFX") || data.starts_with(b"FWS")) {
            return Err("not a GFx/SWF movie".into());
        }
        let mut b = Bits::new(data, 8);
        rect(&mut b)?;
        let p = b.align();
        let rate = u16_at(data, p)? as f64 / 256.0;
        let mut movie = Self {
            rate,
            data: data.to_vec(),
            chars: HashMap::new(),
            order: Vec::new(),
            images: HashMap::new(),
            exports: Vec::new(),
            root: Timeline::default(),
        };
        movie.root = movie.timeline(p + 4, data.len())?;
        Ok(movie)
    }

    fn define(&mut self, id: u32, character: Character) {
        if self.chars.insert(id, character).is_none() {
            self.order.push(id);
        }
    }

    /// Characters in definition order.
    pub fn characters(&self) -> impl Iterator<Item = (u32, &Character)> {
        self.order.iter().map(|id| (*id, &self.chars[id]))
    }

    pub fn character(&self, id: u32) -> Result<&Character> {
        self.chars
            .get(&id)
            .ok_or_else(|| format!("missing SWF character {id}"))
    }

    pub fn export(&self, name: &str) -> Option<u16> {
        self.exports
            .iter()
            .rev()
            .find(|(export, _)| export == name)
            .map(|(_, id)| *id)
    }

    fn tags(&self, mut p: usize, end: usize) -> Result<Vec<(u16, usize, usize)>> {
        let mut tags = Vec::new();
        while p < end {
            let header = u16_at(&self.data, p)?;
            p += 2;
            let code = header >> 6;
            let mut length = (header & 63) as usize;
            if length == 63 {
                length = u32_at(&self.data, p)? as usize;
                p += 4;
            }
            tags.push((code, p, length));
            p += length;
            if code == 0 {
                break;
            }
        }
        Ok(tags)
    }

    fn timeline(&mut self, p: usize, end: usize) -> Result<Timeline> {
        let mut timeline = Timeline::default();
        let mut current = Frame::default();
        for (code, q, length) in self.tags(p, end)? {
            match code {
                1 => timeline.frames.push(std::mem::take(&mut current)),
                26 | 70 => current.place.push(self.place(q, code)?),
                5 | 28 => current
                    .remove
                    .push(u16_at(&self.data, q + if code == 5 { 2 } else { 0 })?),
                43 => {
                    let label = cstr(&self.data, q)?.0;
                    let frame = timeline.frames.len();
                    match timeline.labels.iter_mut().find(|(name, _)| *name == label) {
                        Some(entry) => entry.1 = frame,
                        None => timeline.labels.push((label.clone(), frame)),
                    }
                    current.label = Some(label);
                }
                12 => {
                    let actions = self.actions(q, q + length)?;
                    current.actions.push(actions);
                }
                59 => {
                    let mut block = vec![format!("init {}", u16_at(&self.data, q)?)];
                    block.extend(self.actions(q + 2, q + length)?);
                    current.actions.push(block);
                }
                39 => {
                    let id = u16_at(&self.data, q)?;
                    let sprite = self.timeline(q + 4, q + length)?;
                    self.define(id as u32, Character::Sprite(std::rc::Rc::new(sprite)));
                }
                2 | 22 | 32 | 83 => self.shape(q, code)?,
                37 => self.edit_text(q)?,
                1001 | 1009 => {
                    let d = &self.data;
                    let (id, width, height, mut r) = if code == 1009 {
                        (u32_at(d, q)?, u16_at(d, q + 6)?, u16_at(d, q + 8)?, q + 10)
                    } else {
                        (
                            u16_at(d, q)? as u32,
                            u16_at(d, q + 4)?,
                            u16_at(d, q + 6)?,
                            q + 8,
                        )
                    };
                    let text = |r: &mut usize| -> Result<String> {
                        let n = byte_at(d, *r)? as usize;
                        let bytes = d.get(*r + 1..*r + 1 + n).ok_or("SWF read past end")?;
                        *r += 1 + n;
                        Ok(bytes.iter().map(|&b| b as char).collect())
                    };
                    text(&mut r)?;
                    let file = text(&mut r)?;
                    let info = ImageInfo {
                        file,
                        width,
                        height,
                    };
                    self.images.insert(id, info);
                    self.define(id, Character::Image);
                }
                56 => {
                    let count = u16_at(&self.data, q)?;
                    let mut r = q + 2;
                    for _ in 0..count {
                        let id = u16_at(&self.data, r)?;
                        let (name, next) = cstr(&self.data, r + 2)?;
                        r = next;
                        self.exports.push((name, id));
                    }
                }
                _ => {}
            }
        }
        if !current.place.is_empty() || !current.remove.is_empty() || !current.actions.is_empty() {
            timeline.frames.push(current);
        }
        Ok(timeline)
    }

    fn place(&self, q: usize, code: u16) -> Result<Place> {
        let d = &self.data;
        let f = byte_at(d, q)?;
        let f2 = if code == 70 { byte_at(d, q + 1)? } else { 0 };
        let mut r = q + if code == 70 { 2 } else { 1 };
        let mut out = Place {
            depth: u16_at(d, r)?,
            moved: f & 1 != 0,
            ..Default::default()
        };
        r += 2;
        if code == 70 && (f2 & 8 != 0 || (f2 & 16 != 0 && f & 2 != 0)) {
            r = cstr(d, r)?.1;
        }
        if f & 2 != 0 {
            out.character = Some(u16_at(d, r)?);
            r += 2;
        }
        let mut b = Bits::new(d, r);
        if f & 4 != 0 {
            out.matrix = Some(matrix(&mut b)?);
        }
        if f & 8 != 0 {
            out.cx = Some(cxform(&mut b, true)?);
        }
        r = b.align();
        if f & 16 != 0 {
            out.ratio = Some(u16_at(d, r)?);
            r += 2;
        }
        if f & 32 != 0 {
            let (name, next) = cstr(d, r)?;
            out.name = Some(name);
            r = next;
        }
        if f & 64 != 0 {
            out.clip = Some(u16_at(d, r)?);
            r += 2;
        }
        if f2 & 1 != 0 {
            return Err("PlaceObject3 filter lists are not supported".into());
        }
        if f2 & 2 != 0 {
            out.blend = Some(byte_at(d, r)?);
        }
        Ok(out)
    }

    fn fill_styles(&self, b: &mut Bits, version: u8) -> Result<(Vec<Fill>, usize)> {
        self.styles(b, version, &mut Vec::new())
    }

    /// Fill styles, with the line styles (width in stage px, RGBA) appended to `lines`.
    fn styles(
        &self,
        b: &mut Bits,
        version: u8,
        lines: &mut Vec<(f64, [u8; 4])>,
    ) -> Result<(Vec<Fill>, usize)> {
        let d = &self.data;
        let mut p = b.align();
        let mut count = byte_at(d, p)? as usize;
        p += 1;
        if count == 0xff {
            count = u16_at(d, p)? as usize;
            p += 2;
        }
        let mut fills = Vec::new();
        for _ in 0..count {
            let kind = byte_at(d, p)?;
            p += 1;
            match kind {
                0 => {
                    let channels = if version >= 3 { 4 } else { 3 };
                    let bytes = d.get(p..p + channels).ok_or("SWF read past end")?;
                    fills.push(Fill::Solid([
                        bytes[0],
                        bytes[1],
                        bytes[2],
                        if channels == 3 { 255 } else { bytes[3] },
                    ]));
                    p += channels;
                }
                0x10 | 0x12 | 0x13 => {
                    let mut b2 = Bits::new(d, p);
                    let gradient_matrix = matrix(&mut b2)?;
                    p = b2.align();
                    let header = byte_at(d, p)?;
                    let (stop_count, spread, interpolation) =
                        (header & 15, header >> 6, (header >> 4) & 3);
                    p += 1;
                    let channels = if version >= 3 { 4 } else { 3 };
                    let mut stops = Vec::new();
                    for _ in 0..stop_count {
                        let bytes = d.get(p..p + 1 + channels).ok_or("SWF read past end")?;
                        stops.push((
                            bytes[0],
                            [
                                bytes[1],
                                bytes[2],
                                bytes[3],
                                if channels == 3 { 255 } else { bytes[4] },
                            ],
                        ));
                        p += 1 + channels;
                    }
                    if kind == 0x13 {
                        p += 2;
                    }
                    fills.push(Fill::Gradient {
                        kind,
                        matrix: gradient_matrix,
                        stops,
                        spread,
                        interpolation,
                    });
                }
                0x40..=0x43 => {
                    let bitmap = u16_at(d, p)?;
                    let mut b2 = Bits::new(d, p + 2);
                    let m = matrix(&mut b2)?;
                    p = b2.align();
                    fills.push(Fill::Bitmap {
                        bitmap,
                        matrix: m,
                        clipped: kind == 0x41 || kind == 0x43,
                    });
                }
                _ => {}
            }
        }
        let mut count = byte_at(d, p)? as usize;
        p += 1;
        if count == 0xff {
            count = u16_at(d, p)? as usize;
            p += 2;
        }
        for _ in 0..count {
            let width = u16_at(d, p)? as f64 / 20.0;
            if version == 4 {
                p += 2;
                let mut b2 = Bits::new(d, p);
                b2.u(2)?;
                let join = b2.u(2)?;
                let has_fill = b2.u(1)?;
                p += 2;
                if join == 2 {
                    p += 2;
                }
                if has_fill != 0 {
                    return Err("line fill".into());
                }
                let c = d.get(p..p + 4).ok_or("SWF read past end")?;
                lines.push((width, [c[0], c[1], c[2], c[3]]));
                p += 4;
            } else {
                let channels = if version >= 3 { 4 } else { 3 };
                let c = d.get(p + 2..p + 2 + channels).ok_or("SWF read past end")?;
                lines.push((width, [c[0], c[1], c[2], if channels == 3 { 255 } else { c[3] }]));
                p += 2 + channels;
            }
        }
        Ok((fills, p))
    }

    /// Bits positioned at the shape's first fill style list.
    fn shape_start(&self, q: usize, version: u8) -> Result<Bits<'_>> {
        let mut b = Bits::new(&self.data, q + 2);
        rect(&mut b)?;
        if version == 4 {
            b.align();
            let mut edges = Bits::new(&self.data, b.byte);
            rect(&mut edges)?;
            edges.align();
            return Ok(Bits::new(&self.data, edges.byte + 1));
        }
        Ok(b)
    }

    fn shape(&mut self, q: usize, code: u16) -> Result<()> {
        let id = u16_at(&self.data, q)?;
        let mut b = Bits::new(&self.data, q + 2);
        let bounds = rect(&mut b)?;
        let version = match code {
            2 => 1,
            22 => 2,
            32 => 3,
            _ => 4,
        };
        let mut fills = Vec::new();
        if let Ok(mut start) = self.shape_start(q, version) {
            if let Ok((first, p)) = self.fill_styles(&mut start, version) {
                fills = first;
                if let Ok(more) = self.new_style_fills(p, version) {
                    fills.extend(more);
                }
            }
        }
        self.define(
            id as u32,
            Character::Shape(Shape {
                bounds,
                fills,
                tag: (q, version),
            }),
        );
        Ok(())
    }

    /// Fill styles introduced by StateNewStyles records (image shapes mirror one bitmap into several quadrants).
    fn new_style_fills(&self, p: usize, version: u8) -> Result<Vec<Fill>> {
        let d = &self.data;
        let mut fills = Vec::new();
        let mut fill_bits = (byte_at(d, p)? >> 4) as u32;
        let mut line_bits = (byte_at(d, p)? & 15) as u32;
        let mut b = Bits::new(d, p + 1);
        loop {
            if b.u(1)? != 0 {
                let straight = b.u(1)?;
                let n = b.u(4)? + 2;
                if straight != 0 {
                    if b.u(1)? != 0 {
                        b.u(n)?;
                        b.u(n)?;
                    } else {
                        b.u(1)?;
                        b.u(n)?;
                    }
                } else {
                    for _ in 0..4 {
                        b.u(n)?;
                    }
                }
                continue;
            }
            let flags = b.u(5)?;
            if flags == 0 {
                return Ok(fills);
            }
            if flags & 1 != 0 {
                let n = b.u(5)?;
                b.u(n * 2)?;
            }
            if flags & 2 != 0 {
                b.u(fill_bits)?;
            }
            if flags & 4 != 0 {
                b.u(fill_bits)?;
            }
            if flags & 8 != 0 {
                b.u(line_bits)?;
            }
            if flags & 16 != 0 {
                let (more, q) = self.fill_styles(&mut b, version)?;
                fills.extend(more);
                fill_bits = (byte_at(d, q)? >> 4) as u32;
                line_bits = (byte_at(d, q)? & 15) as u32;
                b = Bits::new(d, q + 1);
            }
        }
    }

    /// Stroked polylines of a shape: (width, RGBA, points) in stage pixels. Curves are flattened to 8 segments.
    pub fn shape_lines(&self, id: u32) -> Result<Vec<(f64, [u8; 4], Vec<(f64, f64)>)>> {
        let Character::Shape(shape) = self.character(id)? else {
            return Err(format!("SWF character {id} is not a shape"));
        };
        let (q, version) = shape.tag;
        let d = &self.data;
        let mut start = self.shape_start(q, version)?;
        let mut styles = Vec::new();
        let (_, p) = self.styles(&mut start, version, &mut styles)?;
        let mut fill_bits = (byte_at(d, p)? >> 4) as u32;
        let mut line_bits = (byte_at(d, p)? & 15) as u32;
        let mut b = Bits::new(d, p + 1);
        let (mut x, mut y) = (0i64, 0i64);
        let mut current: Option<(f64, [u8; 4])> = None;
        let mut out: Vec<(f64, [u8; 4], Vec<(f64, f64)>)> = Vec::new();
        let mut open = false;
        loop {
            if b.u(1)? != 0 {
                let straight = b.u(1)?;
                let n = b.u(4)? + 2;
                let from = (x as f64 / 20.0, y as f64 / 20.0);
                let mut points = Vec::new();
                if straight != 0 {
                    let (dx, dy) = if b.u(1)? != 0 {
                        (b.s(n)?, b.s(n)?)
                    } else if b.u(1)? != 0 {
                        (0, b.s(n)?)
                    } else {
                        (b.s(n)?, 0)
                    };
                    x += dx;
                    y += dy;
                    points.push((x as f64 / 20.0, y as f64 / 20.0));
                } else {
                    let cx = x + b.s(n)?;
                    let cy = y + b.s(n)?;
                    let ax = cx + b.s(n)?;
                    let ay = cy + b.s(n)?;
                    let (fx, fy, fcx, fcy, fax, fay) =
                        (x as f64, y as f64, cx as f64, cy as f64, ax as f64, ay as f64);
                    for k in 1..=8 {
                        let t = k as f64 / 8.0;
                        points.push((
                            ((1.0 - t).powi(2) * fx + 2.0 * (1.0 - t) * t * fcx + t * t * fax) / 20.0,
                            ((1.0 - t).powi(2) * fy + 2.0 * (1.0 - t) * t * fcy + t * t * fay) / 20.0,
                        ));
                    }
                    x = ax;
                    y = ay;
                }
                if let Some((width, color)) = current {
                    if !open {
                        out.push((width, color, vec![from]));
                        open = true;
                    }
                    out.last_mut().unwrap().2.extend(points);
                }
                continue;
            }
            let flags = b.u(5)?;
            if flags == 0 {
                return Ok(out);
            }
            open = false;
            if flags & 1 != 0 {
                let n = b.u(5)?;
                x = b.s(n)?;
                y = b.s(n)?;
            }
            if flags & 2 != 0 {
                b.u(fill_bits)?;
            }
            if flags & 4 != 0 {
                b.u(fill_bits)?;
            }
            let raw_line = if flags & 8 != 0 { Some(b.u(line_bits)? as usize) } else { None };
            if flags & 16 != 0 {
                styles.clear();
                let (_, q2) = self.styles(&mut b, version, &mut styles)?;
                fill_bits = (byte_at(d, q2)? >> 4) as u32;
                line_bits = (byte_at(d, q2)? & 15) as u32;
                b = Bits::new(d, q2 + 1);
            }
            if let Some(raw) = raw_line {
                current = if raw == 0 { None } else { styles.get(raw - 1).copied() };
            }
        }
    }

    /// Outline of a shape: fills and edge runs in stage pixels. Curves are flattened to 8 segments.
    pub fn shape_edges(&self, id: u32) -> Result<(Vec<Fill>, Vec<EdgeRun>)> {
        let Character::Shape(shape) = self.character(id)? else {
            return Err(format!("SWF character {id} is not a shape"));
        };
        let (q, version) = shape.tag;
        let d = &self.data;
        let mut start = self.shape_start(q, version)?;
        let (mut fills, p) = self.fill_styles(&mut start, version)?;
        let mut fill_bits = (byte_at(d, p)? >> 4) as u32;
        let mut line_bits = (byte_at(d, p)? & 15) as u32;
        let mut b = Bits::new(d, p + 1);
        let (mut x, mut y) = (0i64, 0i64);
        let (mut f0, mut f1, mut base) = (0usize, 0usize, 0usize);
        let mut runs: Vec<EdgeRun> = Vec::new();
        loop {
            if b.u(1)? != 0 {
                let straight = b.u(1)?;
                let n = b.u(4)? + 2;
                let points = &mut runs.last_mut().ok_or("SWF edge before style change")?.2;
                if straight != 0 {
                    let (dx, dy) = if b.u(1)? != 0 {
                        (b.s(n)?, b.s(n)?)
                    } else if b.u(1)? != 0 {
                        (0, b.s(n)?)
                    } else {
                        (b.s(n)?, 0)
                    };
                    x += dx;
                    y += dy;
                    points.push((x as f64 / 20.0, y as f64 / 20.0));
                } else {
                    let cx = x + b.s(n)?;
                    let cy = y + b.s(n)?;
                    let ax = cx + b.s(n)?;
                    let ay = cy + b.s(n)?;
                    let (fx, fy, fcx, fcy, fax, fay) = (
                        x as f64, y as f64, cx as f64, cy as f64, ax as f64, ay as f64,
                    );
                    for k in 1..=8 {
                        let t = k as f64 / 8.0;
                        points.push((
                            ((1.0 - t).powi(2) * fx + 2.0 * (1.0 - t) * t * fcx + t * t * fax)
                                / 20.0,
                            ((1.0 - t).powi(2) * fy + 2.0 * (1.0 - t) * t * fcy + t * t * fay)
                                / 20.0,
                        ));
                    }
                    x = ax;
                    y = ay;
                }
                continue;
            }
            let flags = b.u(5)?;
            if flags == 0 {
                return Ok((fills, runs));
            }
            if flags & 1 != 0 {
                let n = b.u(5)?;
                x = b.s(n)?;
                y = b.s(n)?;
            }
            let raw0 = if flags & 2 != 0 {
                Some(b.u(fill_bits)? as usize)
            } else {
                None
            };
            let raw1 = if flags & 4 != 0 {
                Some(b.u(fill_bits)? as usize)
            } else {
                None
            };
            if flags & 8 != 0 {
                b.u(line_bits)?;
            }
            if flags & 16 != 0 {
                let (more, q2) = self.fill_styles(&mut b, version)?;
                base = fills.len();
                fills.extend(more);
                fill_bits = (byte_at(d, q2)? >> 4) as u32;
                line_bits = (byte_at(d, q2)? & 15) as u32;
                b = Bits::new(d, q2 + 1);
            }
            if let Some(raw) = raw0 {
                f0 = if raw != 0 { raw + base } else { 0 };
            }
            if let Some(raw) = raw1 {
                f1 = if raw != 0 { raw + base } else { 0 };
            }
            runs.push((f0, f1, vec![(x as f64 / 20.0, y as f64 / 20.0)]));
        }
    }

    fn edit_text(&mut self, q: usize) -> Result<()> {
        let d = &self.data;
        let id = u16_at(d, q)?;
        let mut b = Bits::new(d, q + 2);
        let bounds = rect(&mut b)?;
        let mut r = b.align();
        let (f1, f2) = (byte_at(d, r)?, byte_at(d, r + 1)?);
        r += 2;
        let mut out = EditText {
            bounds,
            ..Default::default()
        };
        if f1 & 1 != 0 {
            out.font = Some(u16_at(d, r)?);
            out.height = Some(u16_at(d, r + 2)? as f64 / 20.0);
            r += 4;
        }
        if f1 & 4 != 0 {
            let bytes = d.get(r..r + 4).ok_or("SWF read past end")?;
            out.color = Some([bytes[0], bytes[1], bytes[2], bytes[3]]);
            r += 4;
        }
        if f1 & 2 != 0 {
            r += 2;
        }
        if f2 & 32 != 0 {
            out.align = Some(byte_at(d, r)?);
            let lead = u16_at(d, r + 7)? as i16;
            out.layout = Some([
                u16_at(d, r + 1)? as f64 / 20.0,
                u16_at(d, r + 3)? as f64 / 20.0,
                u16_at(d, r + 5)? as f64 / 20.0,
                lead as f64 / 20.0,
            ]);
            r += 9;
        }
        let (var, next) = cstr(d, r)?;
        out.var = var;
        r = next;
        if f1 & 128 != 0 {
            out.initial = Some(cstr(d, r)?.0);
        }
        out.html = f2 & 2 != 0;
        out.multiline = f1 & 32 != 0;
        self.define(id as u32, Character::Text(out));
        Ok(())
    }

    fn actions(&self, mut p: usize, end: usize) -> Result<Vec<String>> {
        let d = &self.data;
        let mut out = Vec::new();
        let mut pool: Vec<String> = Vec::new();
        while p < end {
            let op = byte_at(d, p)?;
            p += 1;
            if op == 0 {
                break;
            }
            let mut length = 0;
            if op >= 0x80 {
                length = u16_at(d, p)? as usize;
                p += 2;
            }
            let a = d.get(p..p + length).ok_or("SWF action past end")?;
            match op {
                0x07 => out.push("stop".into()),
                0x06 => out.push("play".into()),
                0x81 => out.push(format!("gotoFrame {}", u16_at(a, 0)?)),
                0x8C => out.push(format!("gotoLabel {}", cstr(a, 0)?.0)),
                0x83 => {
                    let (url, r) = cstr(a, 0)?;
                    let (target, _) = cstr(a, r)?;
                    out.push(format!("getURL {} {}", py_repr(&url), py_repr(&target)));
                }
                0x88 => {
                    let count = u16_at(a, 0)?;
                    let mut r = 2;
                    pool.clear();
                    for _ in 0..count {
                        let (text, next) = cstr(a, r)?;
                        pool.push(text);
                        r = next;
                    }
                }
                0x96 => {
                    let mut r = 0;
                    let mut values = Vec::new();
                    while r < length {
                        let kind = a[r];
                        r += 1;
                        let value = match kind {
                            0 => {
                                let (text, next) = cstr(a, r)?;
                                r = next;
                                py_repr(&text)
                            }
                            1 => {
                                let value = f32::from_le_bytes(
                                    a.get(r..r + 4)
                                        .ok_or("SWF push past end")?
                                        .try_into()
                                        .unwrap(),
                                );
                                r += 4;
                                py_float(value as f64)
                            }
                            2 => "null".into(),
                            3 => "undef".into(),
                            4 => {
                                let register = byte_at(a, r)?;
                                r += 1;
                                format!("r{register}")
                            }
                            5 => {
                                let value = byte_at(a, r)? != 0;
                                r += 1;
                                if value { "True" } else { "False" }.into()
                            }
                            6 => {
                                let raw = a.get(r..r + 8).ok_or("SWF push past end")?;
                                let swapped: Vec<u8> =
                                    raw[4..].iter().chain(&raw[..4]).copied().collect();
                                r += 8;
                                py_float(f64::from_le_bytes(swapped.try_into().unwrap()))
                            }
                            7 => {
                                let value = u32_at(a, r)? as i32;
                                r += 4;
                                value.to_string()
                            }
                            8 => {
                                let index = byte_at(a, r)? as usize;
                                r += 1;
                                pool.get(index)
                                    .map_or(format!("c{index}"), |text| py_repr(text))
                            }
                            9 => {
                                let index = u16_at(a, r)? as usize;
                                r += 2;
                                pool.get(index)
                                    .map_or(format!("c{index}"), |text| py_repr(text))
                            }
                            _ => break,
                        };
                        values.push(value);
                    }
                    out.push(format!("push {}", values.join(", ")));
                }
                0x9A => out.push("getURL2".into()),
                0x8E => {
                    let (name, mut r) = cstr(a, 0)?;
                    let count = u16_at(a, r)?;
                    r += 5;
                    let mut params = Vec::new();
                    for _ in 0..count {
                        let register = byte_at(a, r)?;
                        let (param, next) = cstr(a, r + 1)?;
                        r = next;
                        params.push(if register != 0 {
                            format!("{param}=r{register}")
                        } else {
                            param
                        });
                    }
                    out.push(format!(
                        "function {name}({}) [{}B]",
                        params.join(", "),
                        u16_at(a, r)?
                    ));
                }
                0x9B => {
                    let (name, mut r) = cstr(a, 0)?;
                    let count = u16_at(a, r)?;
                    r += 2;
                    let mut params = Vec::new();
                    for _ in 0..count {
                        let (param, next) = cstr(a, r)?;
                        r = next;
                        params.push(param);
                    }
                    out.push(format!(
                        "function1 {name}({}) [{}B]",
                        params.join(", "),
                        u16_at(a, r)?
                    ));
                }
                0x99 | 0x9D => {
                    let offset = u16_at(a, 0)? as i16;
                    out.push(format!(
                        "{} {offset:+}",
                        if op == 0x99 { "jump" } else { "if" }
                    ));
                }
                0x87 => out.push(format!("store r{}", byte_at(a, 0)?)),
                _ => out.push(as2_name(op).map_or(format!("op{op:02x}"), str::to_owned)),
            }
            p += length;
        }
        Ok(out)
    }
}

fn as2_name(op: u8) -> Option<&'static str> {
    Some(match op {
        0x04 => "nextFrame",
        0x05 => "prevFrame",
        0x08 => "toggleQuality",
        0x09 => "stopSounds",
        0x0A => "add",
        0x0B => "sub",
        0x0C => "mul",
        0x0D => "div",
        0x0E => "eq",
        0x0F => "lt",
        0x10 => "and",
        0x11 => "or",
        0x12 => "not",
        0x13 => "streq",
        0x14 => "strlen",
        0x15 => "substr",
        0x17 => "pop",
        0x18 => "toInt",
        0x1C => "getVar",
        0x1D => "setVar",
        0x20 => "setTarget2",
        0x21 => "strAdd",
        0x22 => "getProp",
        0x23 => "setProp",
        0x24 => "clone",
        0x25 => "removeClip",
        0x26 => "trace",
        0x27 => "startDrag",
        0x28 => "endDrag",
        0x29 => "strlt",
        0x2A => "throw",
        0x2B => "cast",
        0x2C => "implements",
        0x30 => "random",
        0x31 => "mbstrlen",
        0x32 => "ord",
        0x33 => "chr",
        0x34 => "getTime",
        0x35 => "mbsubstr",
        0x36 => "mbord",
        0x37 => "mbchr",
        0x3A => "delete",
        0x3B => "delete2",
        0x3C => "defineLocal",
        0x3D => "callFunction",
        0x3E => "return",
        0x3F => "mod",
        0x40 => "new",
        0x41 => "defineLocal2",
        0x42 => "initArray",
        0x43 => "initObject",
        0x44 => "typeof",
        0x45 => "targetPath",
        0x46 => "enumerate",
        0x47 => "add2",
        0x48 => "lt2",
        0x49 => "eq2",
        0x4A => "toNumber",
        0x4B => "toString",
        0x4C => "dup",
        0x4D => "swap",
        0x4E => "getMember",
        0x4F => "setMember",
        0x50 => "inc",
        0x51 => "dec",
        0x52 => "callMethod",
        0x53 => "newMethod",
        0x54 => "instanceof",
        0x55 => "enumerate2",
        0x60 => "bitand",
        0x61 => "bitor",
        0x62 => "bitxor",
        0x63 => "shl",
        0x64 => "shr",
        0x65 => "ushr",
        0x66 => "stricteq",
        0x67 => "gt",
        0x68 => "strgt",
        0x69 => "extends",
        0x8A => "waitForFrame",
        0x8B => "setTarget",
        0x8D => "waitForFrame2",
        0x94 => "with",
        0x9E => "call",
        0x9F => "gotoFrame2",
        0x8F => "try",
        _ => return None,
    })
}

#[cfg(test)]
mod tests {
    use super::{py_float, py_repr};

    #[test]
    fn python_float_and_string_repr() {
        for (value, text) in [
            (1.0, "1.0"),
            (0.5, "0.5"),
            (-0.0, "-0.0"),
            (1e16, "1e+16"),
            (1.5e-5, "1.5e-05"),
            (0.0001, "0.0001"),
            (123456789.0, "123456789.0"),
            (0.1f32 as f64, "0.10000000149011612"),
        ] {
            assert_eq!(py_float(value), text);
        }
        assert_eq!(py_repr("PlaySEChara"), "'PlaySEChara'");
        assert_eq!(py_repr("it's"), "\"it's\"");
        assert_eq!(py_repr("a\\b\n"), "'a\\\\b\\n'");
    }
}
