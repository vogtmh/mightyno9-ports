//! Reader for Mighty No. 9 cooked UE3 packages (file version 869, licensee 0).

use std::collections::HashMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::OnceLock;

use super::lzo;

pub const TAG: u32 = 0x9E2A_83C1;
pub const COMPRESS_LZO: u32 = 2;
const RF_HAS_STACK: u64 = 0x0200_0000_0000_0000;

#[derive(Clone)]
pub struct Reader<'a> {
    pub data: &'a [u8],
    pub pos: usize,
}

impl<'a> Reader<'a> {
    pub fn new(data: &'a [u8], pos: usize) -> Self {
        Self { data, pos }
    }

    pub fn bytes(&mut self, count: usize) -> Result<&'a [u8], String> {
        let slice = self
            .data
            .get(self.pos..self.pos + count)
            .ok_or_else(|| format!("read past end at {:#x}", self.pos))?;
        self.pos += count;
        Ok(slice)
    }

    pub fn u8(&mut self) -> Result<u8, String> {
        Ok(self.bytes(1)?[0])
    }

    pub fn u16(&mut self) -> Result<u16, String> {
        Ok(u16::from_le_bytes(self.bytes(2)?.try_into().unwrap()))
    }

    pub fn u32(&mut self) -> Result<u32, String> {
        Ok(u32::from_le_bytes(self.bytes(4)?.try_into().unwrap()))
    }

    pub fn i32(&mut self) -> Result<i32, String> {
        Ok(i32::from_le_bytes(self.bytes(4)?.try_into().unwrap()))
    }

    pub fn u64(&mut self) -> Result<u64, String> {
        Ok(u64::from_le_bytes(self.bytes(8)?.try_into().unwrap()))
    }

    pub fn f32(&mut self) -> Result<f32, String> {
        Ok(f32::from_le_bytes(self.bytes(4)?.try_into().unwrap()))
    }

    pub fn count(&mut self) -> Result<usize, String> {
        usize::try_from(self.i32()?).map_err(|_| format!("negative count at {:#x}", self.pos - 4))
    }

    pub fn fstring(&mut self) -> Result<String, String> {
        let length = self.i32()?;
        let text = if length < 0 {
            let units: Vec<u16> = self
                .bytes(length.unsigned_abs() as usize * 2)?
                .chunks_exact(2)
                .map(|pair| u16::from_le_bytes([pair[0], pair[1]]))
                .collect();
            String::from_utf16_lossy(&units)
        } else {
            self.bytes(length as usize)?
                .iter()
                .map(|&byte| byte as char)
                .collect()
        };
        Ok(text.trim_end_matches('\0').to_owned())
    }
}

#[derive(Debug, Clone)]
pub struct Import {
    pub class: String,
    pub outer: i32,
    pub name: String,
}

#[derive(Debug, Clone)]
pub struct Export {
    pub class_index: i32,
    pub outer: i32,
    pub name: String,
    pub archetype: i32,
    pub object_flags: u64,
    pub size: usize,
    pub offset: usize,
}

pub struct Package {
    pub path: PathBuf,
    pub version: u16,
    pub licensee: u16,
    pub compression: u32,
    pub data: Vec<u8>,
    pub names: Vec<String>,
    pub imports: Vec<Import>,
    pub exports: Vec<Export>,
    paths: OnceLock<HashMap<String, i32>>,
}

pub fn decompress_chunk(raw: &[u8], offset: usize, method: u32) -> Result<Vec<u8>, String> {
    let mut reader = Reader::new(raw, offset);
    if reader.u32()? != TAG {
        return Err(format!("bad chunk tag at {offset:#x}"));
    }
    reader.i32()?;
    reader.i32()?;
    let total = reader.count()?;
    let mut blocks = Vec::new();
    let mut remaining = total;
    while remaining > 0 {
        let compressed = reader.count()?;
        let uncompressed = reader.count()?;
        if uncompressed == 0 || uncompressed > remaining {
            return Err(format!("bad chunk block size at {offset:#x}"));
        }
        blocks.push((compressed, uncompressed));
        remaining -= uncompressed;
    }
    let mut out = Vec::with_capacity(total);
    for (compressed, uncompressed) in blocks {
        let source = reader.bytes(compressed)?;
        match method {
            COMPRESS_LZO => out.extend(lzo::decompress(source, uncompressed)?),
            other => return Err(format!("unsupported compression method {other}")),
        }
    }
    Ok(out)
}

impl Package {
    pub fn open(path: impl AsRef<Path>) -> Result<Self, String> {
        Self::read(path.as_ref(), false)
    }

    /// Only the header chunks: names, imports and exports, without export data.
    pub fn open_headers(path: impl AsRef<Path>) -> Result<Self, String> {
        Self::read(path.as_ref(), true)
    }

    fn read(path: &Path, headers_only: bool) -> Result<Self, String> {
        let raw = fs::read(path).map_err(|error| format!("{}: {error}", path.display()))?;
        Self::parse(path, raw, headers_only).map_err(|error| format!("{}: {error}", path.display()))
    }

    pub fn parse(path: &Path, raw: Vec<u8>, headers_only: bool) -> Result<Self, String> {
        let mut r = Reader::new(&raw, 0);
        if r.u32()? != TAG {
            return Err("not a UE3 package".into());
        }
        let version = r.u16()?;
        let licensee = r.u16()?;
        let header_size = r.count()?;
        r.fstring()?;
        r.u32()?;
        let name_count = r.count()?;
        let name_offset = r.count()?;
        let export_count = r.count()?;
        let export_offset = r.count()?;
        let import_count = r.count()?;
        let import_offset = r.count()?;
        r.bytes(4 + 12 + 4 + 16)?;
        let generations = r.count()?;
        r.bytes(generations * 12)?;
        r.bytes(8)?;
        let compression = r.u32()?;
        let chunk_count = r.count()?;
        let mut chunks = Vec::with_capacity(chunk_count);
        for _ in 0..chunk_count {
            let entry = (r.count()?, r.count()?, r.count()?, r.count()?);
            chunks.push(entry);
        }
        let data = if let Some(first) = chunks.first() {
            let end = chunks.iter().map(|chunk| chunk.0 + chunk.1).max().unwrap();
            let mut buffer = vec![0; end];
            buffer[..first.0].copy_from_slice(raw.get(..first.0).ok_or("truncated header")?);
            for &(offset, size, compressed_offset, _) in &chunks {
                if headers_only && offset >= header_size {
                    continue;
                }
                let chunk = decompress_chunk(&raw, compressed_offset, compression)?;
                if chunk.len() != size {
                    return Err(format!("chunk at {offset:#x} has the wrong size"));
                }
                buffer[offset..offset + size].copy_from_slice(&chunk);
            }
            buffer
        } else {
            raw
        };

        let mut package = Self {
            path: path.to_path_buf(),
            version,
            licensee,
            compression,
            data,
            names: Vec::with_capacity(name_count),
            imports: Vec::with_capacity(import_count),
            exports: Vec::with_capacity(export_count),
            paths: OnceLock::new(),
        };
        let mut r = Reader::new(&package.data, name_offset);
        for _ in 0..name_count {
            package.names.push(r.fstring()?);
            r.u64()?;
        }
        let mut r = Reader::new(&package.data, import_offset);
        let mut imports = Vec::with_capacity(import_count);
        for _ in 0..import_count {
            r.u64()?;
            let class = r.u64()?;
            let outer = r.i32()?;
            let name = r.u64()?;
            imports.push((class, outer, name));
        }
        let mut r = Reader::new(&package.data, export_offset);
        let mut exports = Vec::with_capacity(export_count);
        for _ in 0..export_count {
            let class_index = r.i32()?;
            r.i32()?;
            let outer = r.i32()?;
            let name = r.u64()?;
            let archetype = r.i32()?;
            let object_flags = r.u64()?;
            let size = r.count()?;
            let offset = r.count()?;
            r.u32()?;
            let net_objects = r.count()?;
            r.bytes(net_objects * 4 + 16 + 4)?;
            exports.push((
                class_index,
                outer,
                name,
                archetype,
                object_flags,
                size,
                offset,
            ));
        }
        package.imports = imports
            .into_iter()
            .map(|(class, outer, name)| Import {
                class: package.fname(class),
                outer,
                name: package.fname(name),
            })
            .collect();
        package.exports = exports
            .into_iter()
            .map(|e| Export {
                class_index: e.0,
                outer: e.1,
                name: package.fname(e.2),
                archetype: e.3,
                object_flags: e.4,
                size: e.5,
                offset: e.6,
            })
            .collect();
        Ok(package)
    }

    pub fn fname(&self, packed: u64) -> String {
        fname(&self.names, packed)
    }

    pub fn object_name(&self, index: i32) -> &str {
        match index {
            0 => "Class",
            i if i < 0 => &self.imports[(-i - 1) as usize].name,
            i => &self.exports[(i - 1) as usize].name,
        }
    }

    pub fn class_of(&self, export: &Export) -> &str {
        self.object_name(export.class_index)
    }

    pub fn full_path(&self, mut index: i32) -> String {
        let mut parts = Vec::new();
        while index != 0 {
            let (name, outer) = if index < 0 {
                let import = &self.imports[(-index - 1) as usize];
                (&import.name, import.outer)
            } else {
                let export = &self.exports[(index - 1) as usize];
                (&export.name, export.outer)
            };
            parts.push(name.as_str());
            index = outer;
        }
        parts.reverse();
        parts.join(".")
    }

    pub fn export(&self, index: i32) -> &Export {
        &self.exports[(index - 1) as usize]
    }

    /// Package name: the file stem.
    pub fn name(&self) -> &str {
        self.path
            .file_stem()
            .and_then(|stem| stem.to_str())
            .unwrap_or_default()
    }

    /// One-based index of the first non-empty export with this full path.
    pub fn lookup(&self, path: &str) -> Option<i32> {
        self.paths
            .get_or_init(|| {
                let mut paths = HashMap::new();
                for (index, export) in self.exports.iter().enumerate() {
                    if export.size > 0 {
                        paths
                            .entry(self.full_path(index as i32 + 1))
                            .or_insert(index as i32 + 1);
                    }
                }
                paths
            })
            .get(path)
            .copied()
    }

    /// Tagged properties of an export and the offset just after them.
    pub fn read_object(&self, index: i32) -> Result<(Props, usize), String> {
        let export = self.export(index);
        let end = export.offset + export.size;
        let mut r = Reader::new(&self.data, export.offset);
        if export.object_flags & RF_HAS_STACK != 0 {
            let node = r.i32()?;
            r.bytes(10)?;
            let stack = r.count()?;
            r.bytes(stack * 12)?;
            if node != 0 {
                r.bytes(4)?;
            }
        }
        // Plain objects: NetIndex. Components: TemplateOwnerClass, optional TemplateName, NetIndex.
        let base = r.pos;
        let layouts: [usize; 3] = if self.class_of(export).ends_with("Component") {
            [8, 16, 4]
        } else {
            [4, 8, 16]
        };
        for skip in layouts {
            let mut attempt = Reader::new(&self.data, base + skip);
            if let Ok(props) = read_props(&self.names, &mut attempt, end) {
                return Ok((props, attempt.pos));
            }
        }
        Err(format!("cannot parse {}", self.full_path(index)))
    }
}

pub fn fname(names: &[String], packed: u64) -> String {
    let index = (packed & 0xFFFF_FFFF) as usize;
    let number = packed >> 32;
    let name = names
        .get(index)
        .cloned()
        .unwrap_or_else(|| format!("<bad name {index}>"));
    if number == 0 {
        name
    } else {
        format!("{name}_{}", number - 1)
    }
}

#[derive(Debug, Clone, PartialEq)]
pub enum Value {
    Bool(bool),
    Byte(u8),
    Enum(String),
    Int(i32),
    Float(f32),
    Object(i32),
    Name(String),
    Str(String),
    /// Native struct with a fixed layout (Vector, Rotator, Color, ...), as numbers.
    Fixed(String, Vec<f64>),
    /// Nested tagged properties (RawDistributionFloat / RawDistributionVector).
    Distribution(Props, u8),
    /// Other structs, arrays and delegates: element types need the class schema.
    Raw(String, Vec<u8>),
}

#[derive(Debug, Clone, Default, PartialEq)]
pub struct Props(pub Vec<(String, Value)>);

impl Props {
    pub fn get(&self, key: &str) -> Option<&Value> {
        self.0
            .iter()
            .rev()
            .find(|(name, _)| name == key)
            .map(|(_, value)| value)
    }

    /// Int, Float or Byte property as a number.
    pub fn number(&self, key: &str) -> Option<f64> {
        match self.get(key)? {
            Value::Int(value) => Some(*value as f64),
            Value::Float(value) => Some(*value as f64),
            Value::Byte(value) => Some(*value as f64),
            _ => None,
        }
    }

    /// Bytes of an array or untyped struct property.
    pub fn raw(&self, key: &str) -> Option<&[u8]> {
        match self.get(key)? {
            Value::Raw(_, bytes) => Some(bytes),
            _ => None,
        }
    }
}

pub fn read_props(names: &[String], r: &mut Reader, end: usize) -> Result<Props, String> {
    let mut props = Props::default();
    while r.pos + 8 <= end {
        let name = fname(names, r.u64()?);
        if name == "None" {
            return Ok(props);
        }
        let kind = fname(names, r.u64()?);
        let size = r.i32()?;
        let index = r.i32()?;
        if !kind.ends_with("Property")
            || size < 0
            || r.pos + size as usize > end
            || name.starts_with("<bad")
        {
            return Err(format!(
                "bad property tag {name:?} {kind:?} at {:#x}",
                r.pos
            ));
        }
        let mut size = size as usize;
        let key = if index != 0 {
            format!("{name}[{index}]")
        } else {
            name
        };
        let at = |r: &Reader, size: usize| r.data[r.pos..r.pos + size].to_vec();
        let value = match kind.as_str() {
            "StructProperty" => {
                let struct_name = fname(names, r.u64()?);
                let raw = r.data.get(r.pos..r.pos + size).ok_or("struct past end")?;
                parse_struct(names, &struct_name, raw)
            }
            "BoolProperty" => {
                size = 0;
                Value::Bool(r.u8()? != 0)
            }
            "ByteProperty" => {
                let enumeration = fname(names, r.u64()?);
                let raw = r.data.get(r.pos..r.pos + size).ok_or("byte past end")?;
                if size == 8 && enumeration != "None" {
                    Value::Enum(fname(names, u64::from_le_bytes(raw.try_into().unwrap())))
                } else {
                    Value::Byte(*raw.first().ok_or("empty byte property")?)
                }
            }
            "IntProperty" => Value::Int(Reader::new(r.data, r.pos).i32()?),
            "FloatProperty" => Value::Float(Reader::new(r.data, r.pos).f32()?),
            "ObjectProperty" | "ComponentProperty" | "ClassProperty" | "InterfaceProperty" => {
                Value::Object(Reader::new(r.data, r.pos).i32()?)
            }
            "NameProperty" => Value::Name(fname(names, Reader::new(r.data, r.pos).u64()?)),
            "StrProperty" => Value::Str(Reader::new(r.data, r.pos).fstring()?),
            _ => Value::Raw(kind.clone(), at(r, size)),
        };
        r.pos += size;
        props.0.push((key, value));
    }
    Err("property list ran past export end".into())
}

fn parse_struct(names: &[String], name: &str, raw: &[u8]) -> Value {
    let layout: Option<&[u8]> = match name {
        "Vector" => Some(b"fff"),
        "Rotator" => Some(b"iii"),
        "Vector2D" => Some(b"ff"),
        "Vector4" | "Plane" | "Quat" | "LinearColor" => Some(b"ffff"),
        "Color" => Some(b"BBBB"),
        "IntPoint" => Some(b"ii"),
        "Box" => Some(b"ffffffB"),
        _ => None,
    };
    if let Some(layout) = layout {
        let size: usize = layout.iter().map(|&k| if k == b'B' { 1 } else { 4 }).sum();
        if raw.len() == size {
            let mut r = Reader::new(raw, 0);
            let values = layout
                .iter()
                .map(|&k| match k {
                    b'f' => r.f32().unwrap() as f64,
                    b'i' => r.i32().unwrap() as f64,
                    _ => r.u8().unwrap() as f64,
                })
                .collect();
            return Value::Fixed(name.into(), values);
        }
    }
    if name == "RawDistributionFloat" || name == "RawDistributionVector" {
        if let Ok(props) = props_struct(names, raw) {
            return Value::Distribution(props, if name.ends_with("Float") { 1 } else { 3 });
        }
    }
    Value::Raw(name.into(), raw.to_vec())
}

/// Parse a non-native struct blob as nested tagged properties.
pub fn props_struct(names: &[String], raw: &[u8]) -> Result<Props, String> {
    read_props(names, &mut Reader::new(raw, 0), raw.len())
}

/// Parse an ArrayProperty of non-native structs as a list of property sets.
pub fn props_array(names: &[String], raw: &[u8]) -> Result<Vec<Props>, String> {
    let mut r = Reader::new(raw, 0);
    let count = r.count()?;
    (0..count)
        .map(|_| read_props(names, &mut r, raw.len()))
        .collect()
}
