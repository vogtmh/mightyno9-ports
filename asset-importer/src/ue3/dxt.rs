//! DXT1/DXT5 decoding and range-fit encoding, matching the original numpy exporters bit for bit.

use std::ops::{Add, Div, Mul, Sub};

/// Element type of the input image. numpy keeps float32 arithmetic for float32 images and float64 otherwise,
/// which changes rounding, so encoders are generic over it.
pub trait Float:
    Copy
    + PartialOrd
    + Add<Output = Self>
    + Sub<Output = Self>
    + Mul<Output = Self>
    + Div<Output = Self>
{
    fn of(value: f64) -> Self;
    fn widen(self) -> f64;
    fn abs(self) -> Self;
}

impl Float for f32 {
    fn of(value: f64) -> Self {
        value as f32
    }
    fn widen(self) -> f64 {
        self as f64
    }
    fn abs(self) -> Self {
        f32::abs(self)
    }
}

impl Float for f64 {
    fn of(value: f64) -> Self {
        value
    }
    fn widen(self) -> f64 {
        self
    }
    fn abs(self) -> Self {
        f64::abs(self)
    }
}

fn clip01<T: Float>(value: T) -> T {
    if value < T::of(0.0) {
        T::of(0.0)
    } else if value > T::of(1.0) {
        T::of(1.0)
    } else {
        value
    }
}

fn rgb565(color: u32) -> [i32; 3] {
    [
        (((color >> 11) & 31) * 255 / 31) as i32,
        (((color >> 5) & 63) * 255 / 63) as i32,
        ((color & 31) * 255 / 31) as i32,
    ]
}

/// The 16 pixels of each 4x4 block, row by row within the block.
fn blocks<T: Copy>(pixels: &[T], width: usize, height: usize, channels: usize) -> Vec<Vec<T>> {
    let mut out = Vec::with_capacity(width / 4 * height / 4);
    for by in 0..height / 4 {
        for bx in 0..width / 4 {
            let mut block = Vec::with_capacity(16 * channels);
            for y in 0..4 {
                let start = ((by * 4 + y) * width + bx * 4) * channels;
                block.extend_from_slice(&pixels[start..start + 4 * channels]);
            }
            out.push(block);
        }
    }
    out
}

/// (h, w, 3) floats in 0..1 -> DXT1 blocks. Range fit; good enough for smooth lightmaps.
pub fn encode_dxt1<T: Float>(rgb: &[T], width: usize, height: usize) -> Vec<u8> {
    encode_colors(rgb, width, height, 3)
        .into_iter()
        .flat_map(|(color, bits)| [color.to_le_bytes(), bits.to_le_bytes()].concat())
        .collect()
}

fn padded_blocks<T: Copy>(pixels: &[T], width: usize, height: usize, channels: usize) -> Vec<T> {
    let (pw, ph) = (width.next_multiple_of(4), height.next_multiple_of(4));
    let mut padded = Vec::with_capacity(pw * ph * channels);
    for y in 0..ph {
        for x in 0..pw {
            let at = (y.min(height - 1) * width + x.min(width - 1)) * channels;
            padded.extend_from_slice(&pixels[at..at + channels]);
        }
    }
    padded
}

/// Complete edge-clamped blocks for source-sized HQ images; the legacy encoder is unchanged.
pub fn encode_dxt1_padded<T: Float>(rgb: &[T], width: usize, height: usize) -> Vec<u8> {
    if width % 4 == 0 && height % 4 == 0 {
        return encode_dxt1(rgb, width, height);
    }
    let padded = padded_blocks(rgb, width, height, 3);
    encode_dxt1(&padded, width.next_multiple_of(4), height.next_multiple_of(4))
}

pub fn encode_dxt5_padded<T: Float>(rgba: &[T], width: usize, height: usize) -> Vec<u8> {
    if width % 4 == 0 && height % 4 == 0 {
        return encode_dxt5(rgba, width, height);
    }
    let padded = padded_blocks(rgba, width, height, 4);
    encode_dxt5(&padded, width.next_multiple_of(4), height.next_multiple_of(4))
}

fn encode_colors<T: Float>(
    pixels: &[T],
    width: usize,
    height: usize,
    channels: usize,
) -> Vec<(u32, u32)> {
    let scale = [31.0 / 255.0, 63.0 / 255.0, 31.0 / 255.0];
    let limit = [31.0, 63.0, 31.0];
    let pack = |c: [T; 3]| -> u32 {
        let q: Vec<u32> = (0..3)
            .map(|k| {
                (c[k].widen() * scale[k])
                    .round_ties_even()
                    .clamp(0.0, limit[k]) as u32
            })
            .collect();
        (q[0] << 11) | (q[1] << 5) | q[2]
    };
    blocks(pixels, width, height, channels)
        .into_iter()
        .map(|block| {
            let b: Vec<[T; 3]> = block
                .chunks_exact(channels)
                .map(|p| [0, 1, 2].map(|k| clip01(p[k]) * T::of(255.0)))
                .collect();
            let mut lo = b[0];
            let mut hi = b[0];
            for pixel in &b[1..] {
                for k in 0..3 {
                    if pixel[k] < lo[k] {
                        lo[k] = pixel[k];
                    }
                    if pixel[k] > hi[k] {
                        hi[k] = pixel[k];
                    }
                }
            }
            let inset = [0, 1, 2].map(|k| (hi[k] - lo[k]) / T::of(16.0));
            let lo = [0, 1, 2].map(|k| lo[k] + inset[k]);
            let hi = [0, 1, 2].map(|k| hi[k] - inset[k]);
            let (mut c0, mut c1) = (pack(hi), pack(lo));
            if c0 < c1 {
                std::mem::swap(&mut c0, &mut c1);
            }
            let p0 = rgb565(c0).map(|v| v as f32);
            let p1 = rgb565(c1).map(|v| v as f32);
            let palette = [
                p0,
                p1,
                [0, 1, 2].map(|k| (2.0 * p0[k] + p1[k]) / 3.0),
                [0, 1, 2].map(|k| (p0[k] + 2.0 * p1[k]) / 3.0),
            ];
            let mut bits = 0u32;
            if c0 != c1 {
                for (index, pixel) in b.iter().enumerate() {
                    let distance = |entry: &[f32; 3]| {
                        let d = [0, 1, 2].map(|k| pixel[k] - T::of(entry[k] as f64));
                        d[0] * d[0] + d[1] * d[1] + d[2] * d[2]
                    };
                    let mut best = 0;
                    let mut best_distance = distance(&palette[0]);
                    for (candidate, entry) in palette.iter().enumerate().skip(1) {
                        let value = distance(entry);
                        if value < best_distance {
                            best = candidate;
                            best_distance = value;
                        }
                    }
                    bits |= (best as u32) << (2 * index);
                }
            }
            (c0 | (c1 << 16), bits)
        })
        .collect()
}

/// (h, w, 4) floats in 0..1 -> DXT5 blocks: 8-level alpha block (a0 > a1) + the DXT1 colour block.
pub fn encode_dxt5<T: Float>(rgba: &[T], width: usize, height: usize) -> Vec<u8> {
    let colors = encode_colors(rgba, width, height, 4);
    let mut out = Vec::with_capacity(colors.len() * 16);
    for (block, (color, bits)) in blocks(rgba, width, height, 4).into_iter().zip(colors) {
        let a: Vec<T> = block
            .chunks_exact(4)
            .map(|p| T::of((clip01(p[3]) * T::of(255.0)).widen().round_ties_even()))
            .collect();
        let (mut a0, mut a1) = (a[0], a[0]);
        for &value in &a[1..] {
            if value > a0 {
                a0 = value;
            }
            if value < a1 {
                a1 = value;
            }
        }
        let palette: Vec<T> = (0..8)
            .map(|k| match k {
                0 => a0,
                1 => a1,
                _ => {
                    let k = T::of(k as f64);
                    ((T::of(8.0) - k) * a0 + (k - T::of(1.0)) * a1) / T::of(7.0)
                }
            })
            .collect();
        let mut alpha_bits = 0u64;
        if a0 != a1 {
            for (index, &value) in a.iter().enumerate() {
                let mut best = 0;
                let mut best_distance = (value - palette[0]).abs();
                for (candidate, &entry) in palette.iter().enumerate().skip(1) {
                    let distance = (value - entry).abs();
                    if distance < best_distance {
                        best = candidate;
                        best_distance = distance;
                    }
                }
                alpha_bits |= (best as u64) << (3 * index);
            }
        }
        let alpha = a0.widen() as u64 | (a1.widen() as u64) << 8 | alpha_bits << 16;
        out.extend_from_slice(&alpha.to_le_bytes());
        out.extend_from_slice(&color.to_le_bytes());
        out.extend_from_slice(&bits.to_le_bytes());
    }
    out
}

/// DXT1/DXT5 -> RGBA bytes (h * w * 4). Other block formats decode their colour block only.
pub fn decode_dxt(data: &[u8], width: usize, height: usize, format: &str) -> Vec<u8> {
    let block_width = width.div_ceil(4).max(1);
    let block_height = height.div_ceil(4).max(1);
    let size = if format == "PF_DXT1" { 8 } else { 16 };
    let mut image = vec![0u8; width * height * 4];
    for block_index in 0..block_width * block_height {
        let block = &data[block_index * size..(block_index + 1) * size];
        let color = &block[size - 8..];
        let c0 = u16::from_le_bytes([color[0], color[1]]);
        let c1 = u16::from_le_bytes([color[2], color[3]]);
        let (p0, p1) = (rgb565(c0 as u32), rgb565(c1 as u32));
        let four = c0 > c1 || format != "PF_DXT1";
        let p2 = [0, 1, 2].map(|k| {
            if four {
                (2 * p0[k] + p1[k]) / 3
            } else {
                (p0[k] + p1[k]) / 2
            }
        });
        let p3 = [0, 1, 2].map(|k| if four { (p0[k] + 2 * p1[k]) / 3 } else { 0 });
        let palette = [p0, p1, p2, p3];
        let indices = u32::from_le_bytes(color[4..8].try_into().unwrap());
        let mut alpha = [255i32; 16];
        if format == "PF_DXT5" {
            let (a0, a1) = (block[0] as i32, block[1] as i32);
            let bits = block[2..8]
                .iter()
                .enumerate()
                .fold(0u64, |bits, (k, &b)| bits | (b as u64) << (8 * k));
            let eight = a0 > a1;
            let mut table = [a0, a1, 0, 0, 0, 0, 0, 0];
            for (k, entry) in table.iter_mut().enumerate().skip(2) {
                let k = k as i32;
                *entry = if eight {
                    ((8 - k) * a0 + (k - 1) * a1) / 7
                } else if k < 6 {
                    ((6 - k) * a0 + (k - 1) * a1) / 5
                } else if k == 6 {
                    0
                } else {
                    255
                };
            }
            for (pixel, value) in alpha.iter_mut().enumerate() {
                *value = table[((bits >> (3 * pixel)) & 7) as usize];
            }
        }
        let (bx, by) = (block_index % block_width, block_index / block_width);
        for (pixel, &pixel_alpha) in alpha.iter().enumerate() {
            let (x, y) = (bx * 4 + pixel % 4, by * 4 + pixel / 4);
            if x >= width || y >= height {
                continue;
            }
            let select = ((indices >> (2 * pixel)) & 3) as usize;
            let a = if format == "PF_DXT1" && !four && select == 3 {
                0
            } else {
                pixel_alpha
            };
            let at = (y * width + x) * 4;
            let rgb = palette[select];
            image[at..at + 4].copy_from_slice(&[rgb[0] as u8, rgb[1] as u8, rgb[2] as u8, a as u8]);
        }
    }
    image
}

/// DXT1/DXT5 -> RGBA bytes the way ffmpeg 7's DDS decoder produces them (libavcodec/texturedsp.c: rounded 565
/// expansion, DXT1 with 1-bit alpha). The original UI PNGs were converted with it.
pub fn decode_dxt_ffmpeg(data: &[u8], width: usize, height: usize, format: &str) -> Vec<u8> {
    let expand = |value: u32, bits: u32| {
        let (max, half) = ((1u32 << bits), (1u32 << bits) / 2);
        let tmp = value * 255 + half;
        ((tmp / max + tmp) / max) as u8
    };
    let colors = |c0: u16, c1: u16, dxtn: bool| -> [[u8; 4]; 4] {
        let split = |c: u16| {
            let c = c as u32;
            [
                expand(c >> 11, 5),
                expand((c & 0x07E0) >> 5, 6),
                expand(c & 0x1F, 5),
            ]
        };
        let (p, q) = (split(c0), split(c1));
        let a = if dxtn { 0 } else { 255 };
        let mix =
            |f: &dyn Fn(u32, u32) -> u32| [0, 1, 2].map(|k| f(p[k] as u32, q[k] as u32) as u8);
        if dxtn || c0 > c1 {
            let two = mix(&|x, y| (2 * x + y) / 3);
            let three = mix(&|x, y| (2 * y + x) / 3);
            [
                [p[0], p[1], p[2], a],
                [q[0], q[1], q[2], a],
                [two[0], two[1], two[2], a],
                [three[0], three[1], three[2], a],
            ]
        } else {
            let half = mix(&|x, y| (x + y) / 2);
            [
                [p[0], p[1], p[2], a],
                [q[0], q[1], q[2], a],
                [half[0], half[1], half[2], a],
                [0, 0, 0, 0],
            ]
        }
    };
    let size = if format == "PF_DXT1" { 8 } else { 16 };
    let blocks_x = width.div_ceil(4);
    let mut image = vec![0u8; width * height * 4];
    for (index, block) in data
        .chunks_exact(size)
        .enumerate()
        .take(blocks_x * height.div_ceil(4))
    {
        let (bx, by) = (index % blocks_x, index / blocks_x);
        let color = &block[size - 8..];
        let c0 = u16::from_le_bytes([color[0], color[1]]);
        let c1 = u16::from_le_bytes([color[2], color[3]]);
        let code = u32::from_le_bytes(color[4..8].try_into().unwrap());
        let palette = colors(c0, c1, format != "PF_DXT1");
        let mut alpha = [None::<u8>; 16];
        if format == "PF_DXT5" {
            let (a0, a1) = (block[0] as u32, block[1] as u32);
            let bits = u64::from_le_bytes([
                block[2], block[3], block[4], block[5], block[6], block[7], 0, 0,
            ]);
            for (pixel, value) in alpha.iter_mut().enumerate() {
                let code = ((bits >> (3 * pixel)) & 7) as u32;
                *value = Some(match code {
                    0 => a0 as u8,
                    1 => a1 as u8,
                    _ if a0 > a1 => (((8 - code) * a0 + (code - 1) * a1) / 7) as u8,
                    6 => 0,
                    7 => 255,
                    _ => (((6 - code) * a0 + (code - 1) * a1) / 5) as u8,
                });
            }
        }
        for (pixel, value) in alpha.iter().enumerate() {
            let (x, y) = (bx * 4 + pixel % 4, by * 4 + pixel / 4);
            if x >= width || y >= height {
                continue;
            }
            let mut rgba = palette[((code >> (2 * pixel)) & 3) as usize];
            if let Some(a) = value {
                rgba[3] = *a;
            }
            let at = (y * width + x) * 4;
            image[at..at + 4].copy_from_slice(&rgba);
        }
    }
    image
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn quality_dxt_edge_blocks_cover_npot_and_sub_block_images() {
        for (width, height) in [(5usize, 7usize), (1, 2), (20, 45)] {
            let rgb = vec![1.0f32; width * height * 3];
            let rgba: Vec<f32> = (0..width * height).flat_map(|_| [1.0, 1.0, 1.0, 0.5]).collect();
            let blocks = width.div_ceil(4) * height.div_ceil(4);
            let dxt1 = encode_dxt1_padded(&rgb, width, height);
            let dxt5 = encode_dxt5_padded(&rgba, width, height);
            assert_eq!(dxt1.len(), blocks * 8);
            assert_eq!(dxt5.len(), blocks * 16);
            assert!(decode_dxt(&dxt1, width, height, "PF_DXT1").chunks_exact(4).all(|p| p == [255; 4]));
            assert!(decode_dxt(&dxt5, width, height, "PF_DXT5").chunks_exact(4).all(|p| p == [255, 255, 255, 128]));
        }
        let rgb = vec![0.25f64; 8 * 8 * 3];
        let rgba = vec![0.25f64; 8 * 8 * 4];
        assert_eq!(encode_dxt1_padded(&rgb, 8, 8), encode_dxt1(&rgb, 8, 8));
        assert_eq!(encode_dxt5_padded(&rgba, 8, 8), encode_dxt5(&rgba, 8, 8));
    }

    #[test]
    fn dxt1_round_trip_of_flat_block_is_exact() {
        let pixels = vec![1.0f32; 4 * 4 * 3];
        let block = encode_dxt1(&pixels, 4, 4);
        let decoded = decode_dxt(&block, 4, 4, "PF_DXT1");
        assert!(decoded.chunks_exact(4).all(|p| p == [255, 255, 255, 255]));
    }

    #[test]
    fn dxt5_alpha_gradient_keeps_endpoints() {
        let mut pixels = vec![0.5f64; 4 * 4 * 4];
        for (index, pixel) in pixels.chunks_exact_mut(4).enumerate() {
            pixel[3] = index as f64 / 15.0;
        }
        let block = encode_dxt5(&pixels, 4, 4);
        assert_eq!((block[0], block[1]), (255, 0));
        let decoded = decode_dxt(&block, 4, 4, "PF_DXT5");
        assert_eq!((decoded[3], decoded[63]), (0, 255));
    }
}
