//! 8-bit image operations reproducing Pillow 12's integer arithmetic, so exported textures stay byte-identical
//! to the original Python exporters (Resample.c, AlphaComposite.c, Convert.c, Paste.c).

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Image {
    pub width: usize,
    pub height: usize,
    /// 1 (L), 3 (RGB) or 4 (RGBA).
    pub channels: usize,
    pub data: Vec<u8>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Filter {
    Box,
    Bilinear,
    Bicubic,
    Lanczos,
}

impl Filter {
    fn support(self) -> f64 {
        match self {
            Filter::Box => 0.5,
            Filter::Bilinear => 1.0,
            Filter::Bicubic => 2.0,
            Filter::Lanczos => 3.0,
        }
    }

    fn weight(self, x: f64) -> f64 {
        match self {
            Filter::Box => {
                if x > -0.5 && x <= 0.5 {
                    1.0
                } else {
                    0.0
                }
            }
            Filter::Bilinear => {
                let x = x.abs();
                if x < 1.0 {
                    1.0 - x
                } else {
                    0.0
                }
            }
            Filter::Bicubic => {
                let a = -0.5;
                let x = x.abs();
                if x < 1.0 {
                    ((a + 2.0) * x - (a + 3.0)) * x * x + 1.0
                } else if x < 2.0 {
                    (((x - 5.0) * x + 8.0) * x - 4.0) * a
                } else {
                    0.0
                }
            }
            Filter::Lanczos => {
                if (-3.0..3.0).contains(&x) {
                    sinc(x) * sinc(x / 3.0)
                } else {
                    0.0
                }
            }
        }
    }
}

fn sinc(x: f64) -> f64 {
    if x == 0.0 {
        return 1.0;
    }
    let x = x * std::f64::consts::PI;
    x.sin() / x
}

const PRECISION_BITS: u32 = 32 - 8 - 2;

fn clip8(value: i32) -> u8 {
    let shifted = value >> PRECISION_BITS;
    shifted.clamp(0, 255) as u8
}

/// Bounds and 22-bit fixed-point coefficients for one axis (precompute_coeffs + normalize_coeffs_8bpc).
fn coefficients(
    in_size: usize,
    in0: f64,
    in1: f64,
    out_size: usize,
    filter: Filter,
) -> (usize, Vec<(usize, usize)>, Vec<i32>) {
    let (ksize, bounds, kk) = coefficients_f64(in_size, in0, in1, out_size, filter);
    let fixed = kk
        .iter()
        .map(|&value| {
            let scaled = value * (1u32 << PRECISION_BITS) as f64;
            if value < 0.0 {
                (-0.5 + scaled) as i32
            } else {
                (0.5 + scaled) as i32
            }
        })
        .collect();
    (ksize, bounds, fixed)
}

/// Pillow precompute_coeffs (Resample.c) before the fixed-point conversion.
fn coefficients_f64(
    in_size: usize,
    in0: f64,
    in1: f64,
    out_size: usize,
    filter: Filter,
) -> (usize, Vec<(usize, usize)>, Vec<f64>) {
    let scale = (in1 - in0) / out_size as f64;
    let filterscale = scale.max(1.0);
    let support = filter.support() * filterscale;
    let ksize = support.ceil() as usize * 2 + 1;
    let mut bounds = Vec::with_capacity(out_size);
    let mut kk = vec![0.0f64; out_size * ksize];
    for xx in 0..out_size {
        let center = in0 + (xx as f64 + 0.5) * scale;
        let ss = 1.0 / filterscale;
        let xmin = ((center - support + 0.5) as i64).max(0) as usize;
        let xmax = ((center + support + 0.5) as i64).min(in_size as i64) as usize - xmin;
        let k = &mut kk[xx * ksize..(xx + 1) * ksize];
        let mut ww = 0.0;
        for (x, weight) in k.iter_mut().enumerate().take(xmax) {
            *weight = filter.weight((x as f64 + xmin as f64 - center + 0.5) * ss);
            ww += *weight;
        }
        if ww != 0.0 {
            for weight in k.iter_mut().take(xmax) {
                *weight /= ww;
            }
        }
        bounds.push((xmin, xmax));
    }
    (ksize, bounds, kk)
}

/// Pillow `Image.fromarray(float32 2-D).resize(size, filter)` (mode F, ImagingResample*_32bpc; clang fuses
/// the `ss += pixel * k` accumulation).
pub fn resize_f32(
    data: &[f32],
    width: usize,
    height: usize,
    out_w: usize,
    out_h: usize,
    filter: Filter,
) -> Vec<f32> {
    if (out_w, out_h) == (width, height) {
        return data.to_vec();
    }
    let (ksize_h, bounds_h, kk_h) = coefficients_f64(width, 0.0, width as f64, out_w, filter);
    let (ksize_v, mut bounds_v, kk_v) = coefficients_f64(height, 0.0, height as f64, out_h, filter);
    let (mut src, mut src_w) = (std::borrow::Cow::Borrowed(data), width);
    if out_w != width {
        let first = bounds_v[0].0;
        let last = bounds_v[out_h - 1].0 + bounds_v[out_h - 1].1;
        for bound in &mut bounds_v {
            bound.0 -= first;
        }
        let mut temp = vec![0.0f32; out_w * (last - first)];
        for y in 0..last - first {
            let row = &data[(y + first) * width..(y + first + 1) * width];
            for (xx, &(xmin, xmax)) in bounds_h.iter().enumerate() {
                let mut ss = 0.0f64;
                for (x, &k) in kk_h[xx * ksize_h..xx * ksize_h + xmax].iter().enumerate() {
                    ss = (row[x + xmin] as f64).mul_add(k, ss);
                }
                temp[y * out_w + xx] = ss as f32;
            }
        }
        (src, src_w) = (std::borrow::Cow::Owned(temp), out_w);
    }
    if out_h == height {
        return src.into_owned();
    }
    let mut out = vec![0.0f32; src_w * out_h];
    for (yy, &(ymin, ymax)) in bounds_v.iter().enumerate() {
        let k = &kk_v[yy * ksize_v..yy * ksize_v + ymax];
        for xx in 0..src_w {
            let mut ss = 0.0f64;
            for (y, &weight) in k.iter().enumerate() {
                ss = (src[(y + ymin) * src_w + xx] as f64).mul_add(weight, ss);
            }
            out[yy * src_w + xx] = ss as f32;
        }
    }
    out
}

impl Image {
    pub fn new(width: usize, height: usize, channels: usize) -> Self {
        Self {
            width,
            height,
            channels,
            data: vec![0; width * height * channels],
        }
    }

    pub fn from_rgba(width: usize, height: usize, data: Vec<u8>) -> Self {
        assert_eq!(data.len(), width * height * 4);
        Self {
            width,
            height,
            channels: 4,
            data,
        }
    }

    /// Pillow `convert('RGBA')` from L, RGB or RGBA.
    pub fn to_rgba(&self) -> Self {
        match self.channels {
            4 => self.clone(),
            3 => Self::from_rgba(
                self.width,
                self.height,
                self.data
                    .chunks_exact(3)
                    .flat_map(|p| [p[0], p[1], p[2], 255])
                    .collect(),
            ),
            _ => Self::from_rgba(
                self.width,
                self.height,
                self.data.iter().flat_map(|&v| [v, v, v, 255]).collect(),
            ),
        }
    }

    fn premultiplied(&self) -> Self {
        let mut out = self.clone();
        for pixel in out.data.chunks_exact_mut(4) {
            let alpha = pixel[3] as u32;
            for value in &mut pixel[..3] {
                let tmp = *value as u32 * alpha + 128;
                *value = (((tmp >> 8) + tmp) >> 8) as u8;
            }
        }
        out
    }

    fn unpremultiplied(mut self) -> Self {
        for pixel in self.data.chunks_exact_mut(4) {
            let alpha = pixel[3] as u32;
            if alpha != 255 && alpha != 0 {
                for value in &mut pixel[..3] {
                    *value = (255 * *value as u32 / alpha).min(255) as u8;
                }
            }
        }
        self
    }

    /// Pillow `Image.resize(size, filter)`; RGBA is resampled premultiplied, like Pillow.
    pub fn resize(&self, width: usize, height: usize, filter: Filter) -> Self {
        if (width, height) == (self.width, self.height) {
            return self.clone();
        }
        if self.channels == 4 {
            return self
                .premultiplied()
                .resample(width, height, filter)
                .unpremultiplied();
        }
        self.resample(width, height, filter)
    }

    fn resample(&self, width: usize, height: usize, filter: Filter) -> Self {
        let channels = self.channels;
        let need_horizontal = width != self.width;
        let need_vertical = height != self.height;
        let (ksize_h, bounds_h, kk_h) =
            coefficients(self.width, 0.0, self.width as f64, width, filter);
        let (ksize_v, mut bounds_v, kk_v) =
            coefficients(self.height, 0.0, self.height as f64, height, filter);
        let first = bounds_v[0].0;
        let last = bounds_v[height - 1].0 + bounds_v[height - 1].1;
        let mut source = std::borrow::Cow::Borrowed(self);
        if need_horizontal {
            for bound in &mut bounds_v {
                bound.0 -= first;
            }
            let mut temp = Image::new(width, last - first, channels);
            for y in 0..temp.height {
                let row = &self.data
                    [(y + first) * self.width * channels..(y + first + 1) * self.width * channels];
                for (xx, &(xmin, xmax)) in bounds_h.iter().enumerate() {
                    let k = &kk_h[xx * ksize_h..xx * ksize_h + xmax];
                    for c in 0..channels {
                        let mut sum = 1i32 << (PRECISION_BITS - 1);
                        for (x, &weight) in k.iter().enumerate() {
                            sum = sum.wrapping_add(row[(x + xmin) * channels + c] as i32 * weight);
                        }
                        temp.data[(y * width + xx) * channels + c] = clip8(sum);
                    }
                }
            }
            source = std::borrow::Cow::Owned(temp);
        }
        if !need_vertical {
            return source.into_owned();
        }
        let input = source.as_ref();
        let mut out = Image::new(input.width, height, channels);
        for (yy, &(ymin, ymax)) in bounds_v.iter().enumerate() {
            let k = &kk_v[yy * ksize_v..yy * ksize_v + ymax];
            for xx in 0..input.width {
                for c in 0..channels {
                    let mut sum = 1i32 << (PRECISION_BITS - 1);
                    for (y, &weight) in k.iter().enumerate() {
                        sum = sum.wrapping_add(
                            input.data[((y + ymin) * input.width + xx) * channels + c] as i32
                                * weight,
                        );
                    }
                    out.data[(yy * input.width + xx) * channels + c] = clip8(sum);
                }
            }
        }
        out
    }

    /// Pillow `crop((x0, y0, x1, y1))`; areas outside the image are zero.
    pub fn crop(&self, x0: i64, y0: i64, x1: i64, y1: i64) -> Self {
        let (width, height) = ((x1 - x0).max(0) as usize, (y1 - y0).max(0) as usize);
        let mut out = Image::new(width, height, self.channels);
        for y in 0..height {
            let sy = y0 + y as i64;
            if sy < 0 || sy >= self.height as i64 {
                continue;
            }
            for x in 0..width {
                let sx = x0 + x as i64;
                if sx < 0 || sx >= self.width as i64 {
                    continue;
                }
                let from = (sy as usize * self.width + sx as usize) * self.channels;
                let to = (y * width + x) * self.channels;
                out.data[to..to + self.channels]
                    .copy_from_slice(&self.data[from..from + self.channels]);
            }
        }
        out
    }

    /// Pillow `paste(image, (x, y))` without a mask (same channel count), clipped to this image.
    pub fn paste(&mut self, source: &Image, x: i64, y: i64) {
        assert_eq!(source.channels, self.channels);
        for sy in 0..source.height {
            let ty = y + sy as i64;
            if ty < 0 || ty >= self.height as i64 {
                continue;
            }
            for sx in 0..source.width {
                let tx = x + sx as i64;
                if tx < 0 || tx >= self.width as i64 {
                    continue;
                }
                let from = (sy * source.width + sx) * source.channels;
                let to = (ty as usize * self.width + tx as usize) * self.channels;
                self.data[to..to + self.channels]
                    .copy_from_slice(&source.data[from..from + source.channels]);
            }
        }
    }

    /// Pillow `paste(source, (x, y), mask)` with an L mask the size of `source` (Paste.c paste_mask_L).
    pub fn paste_masked(&mut self, source: &Image, x: i64, y: i64, mask: &Image) {
        assert_eq!(source.channels, self.channels);
        assert_eq!(
            (mask.width, mask.height, mask.channels),
            (source.width, source.height, 1)
        );
        for sy in 0..source.height {
            let ty = y + sy as i64;
            if ty < 0 || ty >= self.height as i64 {
                continue;
            }
            for sx in 0..source.width {
                let tx = x + sx as i64;
                if tx < 0 || tx >= self.width as i64 {
                    continue;
                }
                let m = mask.data[sy * mask.width + sx] as u32;
                let from = (sy * source.width + sx) * source.channels;
                let to = (ty as usize * self.width + tx as usize) * self.channels;
                for c in 0..self.channels {
                    let tmp = self.data[to + c] as u32 * (255 - m)
                        + source.data[from + c] as u32 * m
                        + 128;
                    self.data[to + c] = (((tmp >> 8) + tmp) >> 8) as u8;
                }
            }
        }
    }

    /// Pillow `getbbox()` of an L image: (x0, y0, x1, y1) of the non-zero pixels.
    pub fn bbox(&self) -> Option<(usize, usize, usize, usize)> {
        assert_eq!(self.channels, 1);
        let mut found: Option<(usize, usize, usize, usize)> = None;
        for y in 0..self.height {
            for x in 0..self.width {
                if self.data[y * self.width + x] != 0 {
                    found = Some(match found {
                        None => (x, y, x + 1, y + 1),
                        Some((x0, y0, x1, _)) => (x0.min(x), y0, x1.max(x + 1), y + 1),
                    });
                }
            }
        }
        found
    }

    /// Pillow `transform(size, AFFINE, data, BICUBIC)` of an RGBA image (resampled as premultiplied RGBa,
    /// Geometry.c affine_transform + bicubic_filter32RGB, zero fill). `a*b + c` is fused like the clang-built
    /// wheel's -ffp-contract=on.
    pub fn transform_bicubic(&self, width: usize, height: usize, a: &[f64; 6]) -> Image {
        assert_eq!(self.channels, 4);
        let src = self.premultiplied();
        let (w, h) = (src.width as i64, src.height as i64);
        let floor = |v: f64| if v < 0.0 { v.floor() as i64 } else { v as i64 };
        let cubic = |v1: f64, v2: f64, v3: f64, v4: f64, d: f64| {
            let p1 = v2;
            let p2 = -v1 + v3;
            let p3 = 2.0f64.mul_add(v1 - v2, v3) - v4;
            let p4 = -v1 + v2 - v3 + v4;
            d.mul_add(d.mul_add(d.mul_add(p4, p3), p2), p1)
        };
        let mut out = Image::new(width, height, 4);
        for y in 0..height {
            for x in 0..width {
                let (xin, yin) = (x as f64 + 0.5, y as f64 + 0.5);
                let xx = a[0].mul_add(xin, a[1] * yin) + a[2];
                let yy = a[3].mul_add(xin, a[4] * yin) + a[5];
                if xx < 0.0 || xx >= w as f64 || yy < 0.0 || yy >= h as f64 {
                    continue;
                }
                let (xx, yy) = (xx - 0.5, yy - 0.5);
                let (ix, iy) = (floor(xx), floor(yy));
                let (dx, dy) = (xx - ix as f64, yy - iy as f64);
                let (ix, iy) = (ix - 1, iy - 1);
                let cols = [0, 1, 2, 3].map(|k| (ix + k).clamp(0, w - 1) as usize);
                let at = (y * width + x) * 4;
                for b in 0..4 {
                    let row = |r: i64| {
                        let base = r as usize * src.width;
                        let px = |c: usize| src.data[(base + c) * 4 + b] as f64;
                        cubic(px(cols[0]), px(cols[1]), px(cols[2]), px(cols[3]), dx)
                    };
                    let v1 = row(iy.clamp(0, h - 1));
                    let v2 = if (0..h).contains(&(iy + 1)) {
                        row(iy + 1)
                    } else {
                        v1
                    };
                    let v3 = if (0..h).contains(&(iy + 2)) {
                        row(iy + 2)
                    } else {
                        v2
                    };
                    let v4 = if (0..h).contains(&(iy + 3)) {
                        row(iy + 3)
                    } else {
                        v3
                    };
                    let v = cubic(v1, v2, v3, v4, dy);
                    out.data[at + b] = if v <= 0.0 {
                        0
                    } else if v >= 255.0 {
                        255
                    } else {
                        v as u8
                    };
                }
            }
        }
        out.unpremultiplied()
    }

    /// Pillow `Image.alpha_composite(self, source)` for equally sized RGBA images.
    pub fn composite(&self, source: &Image) -> Image {
        assert_eq!(
            (self.width, self.height, self.channels, source.channels),
            (source.width, source.height, 4, 4)
        );
        let mut out = self.clone();
        for (target, src) in out
            .data
            .chunks_exact_mut(4)
            .zip(source.data.chunks_exact(4))
        {
            let src_a = src[3] as u32;
            if src_a == 0 {
                continue;
            }
            let dst_a = target[3] as u32;
            let blend = dst_a * (255 - src_a);
            let outa255 = src_a * 255 + blend;
            let coef1 = src_a * 255 * 255 * (1 << 7) / outa255;
            let coef2 = 255 * (1 << 7) - coef1;
            let shift = |a: u32| ((a >> 8) + a) >> 8;
            for c in 0..3 {
                let tmp = src[c] as u32 * coef1 + target[c] as u32 * coef2;
                target[c] = (shift(tmp + (0x80 << 7)) >> 7) as u8;
            }
            target[3] = shift(outa255 + 0x80) as u8;
        }
        out
    }

    /// Pillow `image.alpha_composite(source, dest)` (in place, source clipped to this image).
    pub fn composite_at(&mut self, source: &Image, x: i64, y: i64) {
        let background = self.crop(x, y, x + source.width as i64, y + source.height as i64);
        let result = background.composite(source);
        self.paste(&result, x, y);
    }

    /// PNG bytes (RGBA, L or RGB).
    pub fn png(&self) -> Result<Vec<u8>, String> {
        let mut bytes = Vec::new();
        let mut encoder = png::Encoder::new(&mut bytes, self.width as u32, self.height as u32);
        encoder.set_color(match self.channels {
            1 => png::ColorType::Grayscale,
            3 => png::ColorType::Rgb,
            _ => png::ColorType::Rgba,
        });
        encoder.set_depth(png::BitDepth::Eight);
        let mut writer = encoder.write_header().map_err(|error| error.to_string())?;
        writer
            .write_image_data(&self.data)
            .map_err(|error| error.to_string())?;
        writer.finish().map_err(|error| error.to_string())?;
        Ok(bytes)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn same_size_resize_is_a_copy_and_flat_images_stay_flat() {
        let image = Image::from_rgba(8, 4, [10, 20, 30, 255].repeat(32));
        assert_eq!(image.resize(8, 4, Filter::Lanczos), image);
        let small = image.resize(3, 2, Filter::Lanczos);
        assert!(small.data.chunks_exact(4).all(|p| p == [10, 20, 30, 255]));
    }

    #[test]
    fn composite_over_transparent_keeps_source() {
        let background = Image::new(1, 1, 4);
        let source = Image::from_rgba(1, 1, vec![200, 100, 50, 128]);
        assert_eq!(background.composite(&source).data, vec![200, 100, 50, 128]);
    }
}
