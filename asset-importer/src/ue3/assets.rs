//! Native (post-property) serialization of textures, static/skeletal meshes and lightmaps.

use std::fs::File;
use std::io::{Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};

use super::package::{decompress_chunk, Package, Props, Reader, Value, COMPRESS_LZO};

pub const BULK_SEPARATE: u32 = 0x01;
pub const BULK_ZLIB: u32 = 0x02;
pub const BULK_LZO: u32 = 0x10;
pub const BULK_UNUSED: u32 = 0x20;

#[derive(Debug, Clone)]
pub struct Bulk {
    pub flags: u32,
    pub size: usize,
    pub offset: u64,
    pub inline: Option<std::ops::Range<usize>>,
}

impl Bulk {
    pub fn read(r: &mut Reader) -> Result<Self, String> {
        let flags = r.u32()?;
        r.i32()?;
        let size = r.i32()?;
        let offset = r.i32()? as u32 as u64;
        let inline = if flags & (BULK_SEPARATE | BULK_UNUSED) == 0 {
            let size = usize::try_from(size).map_err(|_| "negative inline bulk size")?;
            let start = r.pos;
            r.bytes(size)?;
            Some(start..start + size)
        } else {
            None
        };
        Ok(Self {
            flags,
            size: size.max(0) as usize,
            offset,
            inline,
        })
    }

    /// Payload, decompressed; `None` for unused bulk data.
    pub fn data(&self, package: &[u8], cache: Option<&Path>) -> Result<Option<Vec<u8>>, String> {
        if self.flags & BULK_UNUSED != 0 {
            return Ok(None);
        }
        let raw = if self.flags & BULK_SEPARATE != 0 {
            let path = cache.ok_or("separate bulk data without a texture cache")?;
            let mut file =
                File::open(path).map_err(|error| format!("{}: {error}", path.display()))?;
            let mut raw = vec![0; self.size];
            file.seek(SeekFrom::Start(self.offset))
                .and_then(|_| file.read_exact(&mut raw))
                .map_err(|error| format!("{}: {error}", path.display()))?;
            raw
        } else {
            package[self.inline.clone().unwrap()].to_vec()
        };
        if self.flags & BULK_LZO != 0 {
            return decompress_chunk(&raw, 0, COMPRESS_LZO).map(Some);
        }
        if self.flags & BULK_ZLIB != 0 {
            return Err("zlib bulk data is not supported".into());
        }
        Ok(Some(raw))
    }
}

/// Element size, count and the raw bytes of a TArray serialized with BulkSerialize.
pub fn bulk_array<'a>(r: &mut Reader<'a>) -> Result<(usize, usize, &'a [u8]), String> {
    let element = r.count()?;
    let count = r.count()?;
    Ok((element, count, r.bytes(element * count)?))
}

pub struct Mip {
    pub width: u32,
    pub height: u32,
    pub data: Vec<u8>,
}

/// Texture2D / LightMapTexture2D / ShadowMapTexture2D.
pub struct Texture {
    pub name: String,
    pub props: Props,
    pub format: String,
    pub mips: Vec<(u32, u32, Bulk)>,
    pub cache: Option<PathBuf>,
}

impl Texture {
    pub fn read(package: &Package, index: i32, cooked: &Path) -> Result<Self, String> {
        let (props, end) = package.read_object(index)?;
        let mut r = Reader::new(&package.data, end);
        let format = match props.get("Format") {
            Some(Value::Enum(format)) => format.clone(),
            _ => "PF_A8R8G8B8".into(),
        };
        Bulk::read(&mut r)?;
        let count = r.count()?;
        let mut mips = Vec::with_capacity(count);
        for _ in 0..count {
            let bulk = Bulk::read(&mut r)?;
            let width = r.u32()?;
            let height = r.u32()?;
            mips.push((width, height, bulk));
        }
        let cache = match props.get("TextureFileCacheName") {
            Some(Value::Name(name)) if name != "None" => Some(cooked.join(format!("{name}.tfc"))),
            _ => None,
        };
        Ok(Self {
            name: package.full_path(index),
            props,
            format,
            mips,
            cache,
        })
    }

    fn unavailable(&self, bulk: &Bulk) -> bool {
        bulk.flags & BULK_UNUSED != 0 || (bulk.flags & BULK_SEPARATE != 0 && self.cache.is_none())
    }

    /// Largest mip that fits `max_size` and has data.
    pub fn mip(&self, package: &Package, max_size: u32) -> Result<Option<Mip>, String> {
        for (width, height, bulk) in &self.mips {
            if (*width).max(*height) > max_size || self.unavailable(bulk) {
                continue;
            }
            if let Some(data) = bulk.data(&package.data, self.cache.as_deref())? {
                if !data.is_empty() {
                    return Ok(Some(Mip {
                        width: *width,
                        height: *height,
                        data,
                    }));
                }
            }
        }
        Ok(None)
    }

    /// Consecutive mips from the largest one within `max_size` down to `min_size`.
    pub fn chain(
        &self,
        package: &Package,
        max_size: u32,
        min_size: u32,
    ) -> Result<Vec<Mip>, String> {
        let mut out: Vec<Mip> = Vec::new();
        for (width, height, bulk) in &self.mips {
            let (width, height) = (*width, *height);
            if width.max(height) > max_size && out.is_empty() {
                continue;
            }
            if width.min(height) < min_size {
                break;
            }
            if self.unavailable(bulk) {
                if out.is_empty() {
                    continue;
                }
                break;
            }
            let data = match bulk.data(&package.data, self.cache.as_deref())? {
                Some(data) if !data.is_empty() => data,
                _ => break,
            };
            if let Some(last) = out.last() {
                if width * 2 != last.width || height * 2 != last.height {
                    break;
                }
            }
            out.push(Mip {
                width,
                height,
                data,
            });
        }
        Ok(out)
    }
}

pub fn half_to_f32(bits: u16) -> f32 {
    let sign = ((bits as u32) & 0x8000) << 16;
    let exponent = (bits >> 10) & 31;
    let mantissa = (bits & 0x3FF) as u32;
    let value = match exponent {
        0 => {
            let magnitude = mantissa as f32 * (1.0 / 16_777_216.0);
            return if sign != 0 { -magnitude } else { magnitude };
        }
        31 => 0x7F80_0000 | (mantissa << 13),
        _ => ((exponent as u32 + 112) << 23) | (mantissa << 13),
    };
    f32::from_bits(sign | value)
}

fn f32_at(data: &[u8], offset: usize) -> f32 {
    f32::from_le_bytes(data[offset..offset + 4].try_into().unwrap())
}

pub struct StaticSection {
    pub material: i32,
    pub first: u32,
    pub faces: u32,
    pub vmin: u32,
    pub vmax: u32,
}

/// LOD0 of a UStaticMesh (file version 869).
pub struct StaticMesh {
    pub lightmap_uv: i32,
    /// Simple collision (BodySetup) object reference, 0 = none.
    pub body_setup: i32,
    /// Per-poly collision (kDOP tree) triangles; 0 with no BodySetup = the mesh collides with nothing.
    pub collision_indices: Vec<u16>,
    pub sections: Vec<StaticSection>,
    pub positions: Vec<[f32; 3]>,
    pub tangents: Vec<[u8; 4]>,
    pub normals: Vec<[u8; 4]>,
    /// Per vertex, `uv_sets` (u, v) pairs.
    pub uvs: Vec<Vec<[f32; 2]>>,
    pub colors: Option<Vec<[u8; 4]>>,
    pub indices: Vec<u16>,
}

impl StaticMesh {
    pub fn read(package: &Package, index: i32) -> Result<Self, String> {
        let (props, end) = package.read_object(index)?;
        let name = package.full_path(index);
        let mut r = Reader::new(&package.data, end);
        let lightmap_uv = match props.get("LightMapCoordinateIndex") {
            Some(Value::Int(value)) => *value,
            _ => 0,
        };
        r.bytes(7 * 4)?;
        let body_setup = r.i32()?;
        r.bytes(24)?;
        bulk_array(&mut r)?;
        let (triangle_size, collision_faces, collision_data) = bulk_array(&mut r)?;
        if collision_faces > 0 && triangle_size != 8 {
            return Err(format!("{name}: unsupported kDOP triangle size {triangle_size}"));
        }
        let collision_indices: Vec<u16> = collision_data.chunks_exact(8)
            .flat_map(|t| [0, 2, 4].map(|at| u16::from_le_bytes([t[at], t[at + 1]])))
            .collect();
        r.i32()?;
        if r.i32()? != 0 {
            return Err(format!("{name}: extra LOD model"));
        }
        let skipped = r.count()?;
        r.bytes(skipped * 7)?;
        r.i32()?;
        r.i32()?;
        if r.i32()? < 1 {
            return Err(format!("{name}: no LODs"));
        }
        Bulk::read(&mut r)?;
        let mut sections = Vec::new();
        for _ in 0..r.count()? {
            let material = r.i32()?;
            r.bytes(12)?;
            let first = r.u32()?;
            let faces = r.u32()?;
            let vmin = r.u32()?;
            let vmax = r.u32()?;
            r.i32()?;
            let fragments = r.count()?;
            r.bytes(fragments * 8)?;
            if r.u8()? != 0 {
                return Err(format!("{name}: PS3 section data"));
            }
            sections.push(StaticSection {
                material,
                first,
                faces,
                vmin,
                vmax,
            });
        }
        r.i32()?;
        let vertices = r.count()?;
        let (element, count, data) = bulk_array(&mut r)?;
        if element != 12 || count != vertices {
            return Err(format!("{name}: position stream {element}x{count}"));
        }
        let positions = data
            .chunks_exact(12)
            .map(|v| [f32_at(v, 0), f32_at(v, 4), f32_at(v, 8)])
            .collect();
        let uv_sets = r.count()?;
        r.i32()?;
        r.i32()?;
        let full = r.i32()? != 0;
        let (element, _count, data) = bulk_array(&mut r)?;
        let mut tangents = Vec::new();
        let mut normals = Vec::new();
        let mut uvs = Vec::new();
        for vertex in data.chunks_exact(element.max(1)) {
            tangents.push(vertex[0..4].try_into().unwrap());
            normals.push(vertex[4..8].try_into().unwrap());
            uvs.push(
                (0..uv_sets)
                    .map(|set| {
                        if full {
                            let at = 8 + set * 8;
                            [f32_at(vertex, at), f32_at(vertex, at + 4)]
                        } else {
                            let at = 8 + set * 4;
                            let half = |o: usize| u16::from_le_bytes([vertex[o], vertex[o + 1]]);
                            [half_to_f32(half(at)), half_to_f32(half(at + 2))]
                        }
                    })
                    .collect(),
            );
        }
        r.i32()?;
        let color_count = r.i32()?;
        let colors = if color_count != 0 {
            let (_, _, data) = bulk_array(&mut r)?;
            Some(
                data.chunks_exact(4)
                    .map(|c| c.try_into().unwrap())
                    .collect(),
            )
        } else {
            None
        };
        r.i32()?;
        let (_, _, data) = bulk_array(&mut r)?;
        let indices = data
            .chunks_exact(2)
            .map(|pair| u16::from_le_bytes([pair[0], pair[1]]))
            .collect();
        Ok(Self {
            lightmap_uv,
            body_setup,
            collision_indices,
            sections,
            positions,
            tangents,
            normals,
            uvs,
            colors,
            indices,
        })
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct LightMap {
    pub kind: i32,
    pub coefficients: Vec<(i32, [f32; 3])>,
    pub scale: [f32; 2],
    pub bias: [f32; 2],
    pub shadow_maps: Vec<i32>,
    /// LightMap_1D: per vertex (NormalizedAverageColor, DirectionalMax) as stored FColors (B, G, R, A).
    pub vertex_samples: Vec<[[u8; 4]; 2]>,
}

/// LightMap_2D of LOD0 after a StaticMeshComponent's properties, or `None`.
pub fn component_lightmap(r: &mut Reader, end: usize) -> Result<Option<LightMap>, String> {
    if r.pos + 4 > end || r.i32()? < 1 {
        return Ok(None);
    }
    let shadow_count = r.count()?;
    let shadow_maps = (0..shadow_count)
        .map(|_| r.i32())
        .collect::<Result<Vec<_>, _>>()?;
    let buffers = r.count()?;
    r.bytes(buffers * 4)?;
    let kind = r.i32()?;
    let mut map = LightMap {
        kind,
        coefficients: Vec::new(),
        scale: [0.0; 2],
        bias: [0.0; 2],
        shadow_maps,
        vertex_samples: Vec::new(),
    };
    if kind == 1 {
        // FLightMap1D: LightGuids, Owner, DirectionalSamples (bulk data), ScaleVectors[3].
        let guids = r.count()?;
        r.bytes(guids * 16)?;
        r.i32()?;
        let _flags = r.i32()?;
        let count = r.count()?;
        let size = r.count()?;
        r.i32()?;
        let data = r.bytes(size)?.to_vec();
        for _ in 0..3 {
            map.coefficients.push((0, [r.f32()?, r.f32()?, r.f32()?]));
        }
        if count > 0 && size == count * 8 {
            map.vertex_samples = data
                .chunks_exact(8)
                .map(|s| [[s[0], s[1], s[2], s[3]], [s[4], s[5], s[6], s[7]]])
                .collect();
        }
        return Ok(Some(map));
    }
    if kind != 2 {
        return Ok(Some(map));
    }
    let guids = r.count()?;
    r.bytes(guids * 16)?;
    for _ in 0..3 {
        let texture = r.i32()?;
        map.coefficients
            .push((texture, [r.f32()?, r.f32()?, r.f32()?]));
    }
    map.scale = [r.f32()?, r.f32()?];
    map.bias = [r.f32()?, r.f32()?];
    Ok(Some(map))
}

pub struct Bone {
    pub name: String,
    pub quat: [f32; 4],
    pub pos: [f32; 3],
    pub parent: i32,
}

pub struct SkeletalSection {
    pub material: i16,
    pub chunk: i16,
    pub first: u32,
    pub tris: u32,
}

pub struct Chunk {
    pub first: usize,
    pub count: usize,
    pub bones: Vec<i16>,
}

/// LOD0 of a USkeletalMesh (file version 869, GPU-skin vertex buffer).
pub struct SkeletalMesh {
    pub materials: Vec<i32>,
    pub bones: Vec<Bone>,
    pub sections: Vec<SkeletalSection>,
    pub indices: Vec<u32>,
    pub normals: Vec<[f32; 3]>,
    pub bone_index: Vec<[u8; 4]>,
    pub bone_weight: Vec<[u8; 4]>,
    pub positions: Vec<[f32; 3]>,
    pub uvs: Vec<[f32; 2]>,
    /// The second UV set, or the first one again when the mesh has no other.
    pub uvs1: Vec<[f32; 2]>,
}

fn skip_array(r: &mut Reader, element: usize) -> Result<usize, String> {
    let count = r.count()?;
    r.bytes(count * element)?;
    Ok(count)
}

impl SkeletalMesh {
    pub fn read(package: &Package, index: i32) -> Result<Self, String> {
        let (_, end) = package.read_object(index)?;
        let name = package.full_path(index);
        let mut r = Reader::new(&package.data, end);
        r.bytes(7 * 4)?;
        let materials = (0..r.count()?)
            .map(|_| r.i32())
            .collect::<Result<Vec<_>, _>>()?;
        r.bytes(3 * 4 + 3 * 4)?;
        let mut bones = Vec::new();
        for _ in 0..r.count()? {
            let bone_name = package.fname(r.u64()?);
            r.u32()?;
            let quat = [r.f32()?, r.f32()?, r.f32()?, r.f32()?];
            let pos = [r.f32()?, r.f32()?, r.f32()?];
            r.i32()?;
            let parent = r.i32()?;
            r.u32()?;
            bones.push(Bone {
                name: bone_name,
                quat,
                pos,
                parent,
            });
        }
        r.i32()?;
        if r.i32()? < 1 {
            return Err(format!("{name}: no LODs"));
        }
        let mut sections = Vec::new();
        for _ in 0..r.count()? {
            let material = r.u16()? as i16;
            let chunk = r.u16()? as i16;
            let first = r.u32()?;
            let tris = r.u32()?;
            r.u8()?;
            sections.push(SkeletalSection {
                material,
                chunk,
                first,
                tris,
            });
        }
        r.i32()?;
        let item = r.u8()?;
        let (_, _, data) = bulk_array(&mut r)?;
        let indices = if item == 2 {
            data.chunks_exact(2)
                .map(|p| u16::from_le_bytes([p[0], p[1]]) as u32)
                .collect()
        } else {
            data.chunks_exact(4)
                .map(|p| u32::from_le_bytes(p.try_into().unwrap()))
                .collect()
        };
        skip_array(&mut r, 2)?;
        let mut chunks = Vec::new();
        for _ in 0..r.count()? {
            let first = r.count()?;
            skip_array(&mut r, 61)?;
            skip_array(&mut r, 68)?;
            let bones = (0..r.count()?)
                .map(|_| r.u16().map(|v| v as i16))
                .collect::<Result<Vec<_>, _>>()?;
            let rigid = r.count()?;
            let soft = r.count()?;
            r.i32()?;
            chunks.push(Chunk {
                first,
                count: rigid + soft,
                bones,
            });
        }
        r.i32()?;
        let vertex_count = r.count()?;
        skip_array(&mut r, 1)?;
        Bulk::read(&mut r)?;
        r.i32()?;
        let uv_count = r.count()?;
        let full = r.i32()? != 0;
        let packed = r.i32()?;
        r.bytes(24)?;
        let (element, count, data) = bulk_array(&mut r)?;
        let uv_size = if full { 8 } else { 4 };
        // PC builds ignore bUsePackedPosition; the stride tells the real layout.
        if element != 28 + uv_size * uv_count || count != vertex_count {
            return Err(format!(
                "{name}: vertex stride {element} packed={packed} count={count}/{vertex_count}"
            ));
        }
        let mut normals = Vec::with_capacity(count);
        let mut bone_index: Vec<[u8; 4]> = Vec::with_capacity(count);
        let mut bone_weight = Vec::with_capacity(count);
        let mut positions = Vec::with_capacity(count);
        let mut uvs = Vec::with_capacity(count);
        let mut uvs1 = Vec::with_capacity(count);
        for vertex in data.chunks_exact(element) {
            normals.push([0, 1, 2].map(|k| vertex[4 + k] as f32 / 127.5 - 1.0));
            bone_index.push(vertex[8..12].try_into().unwrap());
            bone_weight.push(vertex[12..16].try_into().unwrap());
            positions.push([f32_at(vertex, 16), f32_at(vertex, 20), f32_at(vertex, 24)]);
            let uv = |set: usize| {
                if full {
                    [f32_at(vertex, 28 + 8 * set), f32_at(vertex, 32 + 8 * set)]
                } else {
                    let half = |o: usize| half_to_f32(u16::from_le_bytes([vertex[o], vertex[o + 1]]));
                    [half(28 + 4 * set), half(30 + 4 * set)]
                }
            };
            uvs.push(uv(0));
            uvs1.push(uv(usize::from(uv_count > 1)));
        }
        for chunk in &chunks {
            for vertex in bone_index.iter_mut().skip(chunk.first).take(chunk.count) {
                for slot in vertex.iter_mut() {
                    *slot = *chunk
                        .bones
                        .get(*slot as usize)
                        .ok_or_else(|| format!("{name}: bone index outside chunk"))?
                        as u8;
                }
            }
        }
        Ok(Self {
            materials,
            bones,
            sections,
            indices,
            normals,
            bone_index,
            bone_weight,
            positions,
            uvs,
            uvs1,
        })
    }
}
