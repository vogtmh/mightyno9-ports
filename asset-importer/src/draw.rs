//! Pillow 12 `ImageDraw` primitives with opaque ink (Draw.c: wide lines through polygon_generic, the
//! quarter-ellipse outline and outline rectangles), so drawn textures match the Python exporters bit for bit.
//! Coordinates are already truncated to integers, as `_imaging.c` does with `(int)xy[i]`.

use crate::image::Image;

fn round_up_f64(f: f64) -> i32 {
    if f >= 0.0 {
        (f + 0.5).floor() as i32
    } else {
        -(f.abs() + 0.5).floor() as i32
    }
}

fn round_down_f64(f: f64) -> i32 {
    if f >= 0.0 {
        (f - 0.5).ceil() as i32
    } else {
        -(f.abs() - 0.5).ceil() as i32
    }
}

fn round_up_f32(f: f32) -> i32 {
    if f >= 0.0 {
        (f + 0.5).floor() as i32
    } else {
        -(f.abs() + 0.5).floor() as i32
    }
}

fn round_down_f32(f: f32) -> i32 {
    if f >= 0.0 {
        (f - 0.5).ceil() as i32
    } else {
        -(f.abs() - 0.5).ceil() as i32
    }
}

fn point(im: &mut Image, x: i32, y: i32, ink: &[u8]) {
    if x >= 0 && (x as usize) < im.width && y >= 0 && (y as usize) < im.height {
        let at = (y as usize * im.width + x as usize) * im.channels;
        im.data[at..at + im.channels].copy_from_slice(ink);
    }
}

fn hline(im: &mut Image, mut x0: i32, y0: i32, mut x1: i32, ink: &[u8]) {
    if y0 < 0 || y0 as usize >= im.height {
        return;
    }
    if x0 < 0 {
        x0 = 0;
    } else if x0 as usize >= im.width {
        return;
    }
    if x1 < 0 {
        return;
    } else if x1 as usize >= im.width {
        x1 = im.width as i32 - 1;
    }
    for x in x0..=x1 {
        point(im, x, y0, ink);
    }
}

/// Bresenham without the end point (line32).
fn line(im: &mut Image, mut x0: i32, mut y0: i32, x1: i32, y1: i32, ink: &[u8]) {
    let (mut dx, xs) = if x1 - x0 < 0 {
        (x0 - x1, -1)
    } else {
        (x1 - x0, 1)
    };
    let (mut dy, ys) = if y1 - y0 < 0 {
        (y0 - y1, -1)
    } else {
        (y1 - y0, 1)
    };
    if dx == 0 {
        for _ in 0..dy {
            point(im, x0, y0, ink);
            y0 += ys;
        }
    } else if dy == 0 {
        for _ in 0..dx {
            point(im, x0, y0, ink);
            x0 += xs;
        }
    } else if dx > dy {
        let n = dx;
        dy += dy;
        let mut e = dy - dx;
        dx += dx;
        for _ in 0..n {
            point(im, x0, y0, ink);
            if e >= 0 {
                y0 += ys;
                e -= dx;
            }
            e += dy;
            x0 += xs;
        }
    } else {
        let n = dy;
        dx += dx;
        let mut e = dx - dy;
        dy += dy;
        for _ in 0..n {
            point(im, x0, y0, ink);
            if e >= 0 {
                x0 += xs;
                e -= dy;
            }
            e += dx;
            y0 += ys;
        }
    }
}

struct Edge {
    x0: i32,
    y0: i32,
    xmin: i32,
    ymin: i32,
    xmax: i32,
    ymax: i32,
    dx: f32,
}

fn edge(x0: i32, y0: i32, x1: i32, y1: i32) -> Edge {
    Edge {
        x0,
        y0,
        xmin: x0.min(x1),
        xmax: x0.max(x1),
        ymin: y0.min(y1),
        ymax: y0.max(y1),
        dx: if y0 == y1 {
            0.0
        } else {
            (x1 - x0) as f32 / (y1 - y0) as f32
        },
    }
}

/// polygon_generic for an opaque (non-blending) hline.
fn polygon(im: &mut Image, edges: &[Edge], ink: &[u8]) {
    let mut ymin = im.height as i32 - 1;
    let mut ymax = 0;
    let mut table: Vec<&Edge> = Vec::new();
    for e in edges {
        ymin = ymin.min(e.ymin);
        ymax = ymax.max(e.ymax);
        if e.ymin == e.ymax {
            hline(im, e.xmin, e.ymin, e.xmax, ink);
            continue;
        }
        table.push(e);
    }
    ymin = ymin.max(0);
    ymax = ymax.min(im.height as i32);
    // clang contracts Pillow's (y - y0) * dx + x0 into an fma.
    let at = |e: &Edge, y: i32| ((y - e.y0) as f32).mul_add(e.dx, e.x0 as f32);
    let mut xx: Vec<f32> = Vec::with_capacity(table.len() * 2);
    for y in ymin..=ymax {
        xx.clear();
        for (i, current) in table.iter().enumerate() {
            if y < current.ymin || y > current.ymax {
                continue;
            }
            xx.push(at(current, y));
            if y == current.ymax && y < ymax {
                xx.push(*xx.last().unwrap());
            } else if (y == current.ymin || y == current.ymax) && current.dx != 0.0 {
                for other in &table[..i] {
                    if (y != other.ymin && y != other.ymax) || other.dx == 0.0 {
                        continue;
                    }
                    let last = *xx.last().unwrap();
                    if last.round() == at(other, y).round() {
                        let offset = if y == current.ymax { -1 } else { 1 };
                        let adjacent = at(current, y + offset);
                        if y + offset >= other.ymin && y + offset <= other.ymax {
                            let adjacent_other = at(other, y + offset);
                            let slot = xx.last_mut().unwrap();
                            if last > adjacent + 1.0 && last > adjacent_other + 1.0 {
                                *slot = ((adjacent as f64).max(adjacent_other as f64) as f32)
                                    .round()
                                    + 1.0;
                            } else if last < adjacent - 1.0 && last < adjacent_other - 1.0 {
                                *slot = ((adjacent as f64).min(adjacent_other as f64) as f32)
                                    .round()
                                    - 1.0;
                            }
                            break;
                        }
                    }
                }
            }
        }
        xx.sort_by(|a, b| a.partial_cmp(b).unwrap());
        for pair in xx.chunks_exact(2) {
            hline(im, round_up_f32(pair[0]), y, round_down_f32(pair[1]), ink);
        }
    }
}

/// `ImageDraw.polygon(xy, fill=ink)` (ImagingDrawPolygon with fill); points already truncated to ints.
pub fn polygon_fill(im: &mut Image, xy: &[(i32, i32)], ink: &[u8]) {
    let count = xy.len();
    if count == 0 {
        return;
    }
    let mut edges: Vec<Edge> = Vec::with_capacity(count);
    let mut i = 0;
    while i + 1 < count {
        let (x0, y0) = xy[i];
        let (x1, y1) = xy[i + 1];
        if y0 == y1 && i != 0 && y0 == xy[i - 1].1 {
            let previous_x = xy[i - 1].0;
            let last = edges.last_mut().unwrap();
            if x1 > x0 && x0 > previous_x {
                last.xmax = x1;
                i += 1;
                continue;
            } else if x1 < x0 && x0 < previous_x {
                last.xmin = x1;
                i += 1;
                continue;
            }
        }
        edges.push(edge(x0, y0, x1, y1));
        i += 1;
    }
    if xy[i] != xy[0] {
        edges.push(edge(xy[i].0, xy[i].1, xy[0].0, xy[0].1));
    }
    polygon(im, &edges, ink);
}

/// `ImageDraw.line([(x0, y0), (x1, y1)], fill, width)` for width > 1 (ImagingDrawWideLine).
pub fn wide_line(im: &mut Image, x0: i32, y0: i32, x1: i32, y1: i32, ink: &[u8], width: i32) {
    let (dx, dy) = (x1 - x0, y1 - y0);
    if dx == 0 && dy == 0 {
        point(im, x0, y0, ink);
        return;
    }
    let big = (dx as f64).hypot(dy as f64);
    let small = (width - 1) as f64 / 2.0;
    let ratio_max = round_up_f64(small) as f64 / big;
    let ratio_min = round_down_f64(small) as f64 / big;
    let dxmin = round_down_f64(ratio_min * dy as f64);
    let dxmax = round_down_f64(ratio_max * dy as f64);
    let dymin = round_down_f64(ratio_min * dx as f64);
    let dymax = round_down_f64(ratio_max * dx as f64);
    let v = [
        (x0 - dxmin, y0 + dymax),
        (x1 - dxmin, y1 + dymax),
        (x1 + dxmax, y1 - dymin),
        (x0 + dxmax, y0 - dymin),
    ];
    let edges: Vec<Edge> = (0..4)
        .map(|i| {
            let (a, b) = (v[i], v[(i + 1) % 4]);
            edge(a.0, a.1, b.0, b.1)
        })
        .collect();
    polygon(im, &edges, ink);
}

/// `ImageDraw.rectangle(xy, outline=ink, width=width)`.
pub fn rectangle_outline(
    im: &mut Image,
    x0: i32,
    mut y0: i32,
    x1: i32,
    mut y1: i32,
    ink: &[u8],
    width: i32,
) {
    if y0 > y1 {
        std::mem::swap(&mut y0, &mut y1);
    }
    let width = width.max(1);
    for i in 0..width {
        hline(im, x0, y0 + i, x1, ink);
        hline(im, x0, y1 - i, x1, ink);
        line(im, x1 - i, y0 + width, x1 - i, y1 - width + 1, ink);
        line(im, x0 + i, y0 + width, x0 + i, y1 - width + 1, ink);
    }
}

struct Quarter {
    cx: i32,
    cy: i32,
    ex: i32,
    ey: i32,
    a2: i64,
    b2: i64,
    a2b2: i64,
    finished: bool,
}

impl Quarter {
    fn new(a: i32, b: i32) -> Self {
        let (a2, b2) = (a as i64 * a as i64, b as i64 * b as i64);
        Self {
            cx: a,
            cy: b % 2,
            ex: a % 2,
            ey: b,
            a2,
            b2,
            a2b2: a2 * b2,
            finished: a < 0 || b < 0,
        }
    }

    fn delta(&self, x: i64, y: i64) -> i64 {
        (self.a2 * y * y + self.b2 * x * x - self.a2b2).abs()
    }

    fn next(&mut self) -> Option<(i32, i32)> {
        if self.finished {
            return None;
        }
        let out = (self.cx, self.cy);
        if self.cx == self.ex && self.cy == self.ey {
            self.finished = true;
        } else {
            let (mut nx, mut ny) = (self.cx, self.cy + 2);
            let mut ndelta = self.delta(nx as i64, ny as i64);
            if nx > 1 {
                let newdelta = self.delta(self.cx as i64 - 2, self.cy as i64 + 2);
                if ndelta > newdelta {
                    (nx, ny, ndelta) = (self.cx - 2, self.cy + 2, newdelta);
                }
                let newdelta = self.delta(self.cx as i64 - 2, self.cy as i64);
                if ndelta > newdelta {
                    (nx, ny) = (self.cx - 2, self.cy);
                }
            }
            (self.cx, self.cy) = (nx, ny);
        }
        Some(out)
    }
}

/// `ImageDraw.ellipse(xy, outline=ink, width=width)` (ellipseNew without fill).
pub fn ellipse_outline(im: &mut Image, x0: i32, y0: i32, x1: i32, y1: i32, ink: &[u8], width: i32) {
    let (a, b) = (x1 - x0, y1 - y0);
    if a < 0 || b < 0 {
        return;
    }
    let leftmost = a % 2;
    let mut outer = Quarter::new(a, b);
    let Some((mut pr, mut py)) = outer.next().filter(|_| width >= 1) else {
        return;
    };
    let mut inner = Quarter::new(a - 2 * (width - 1), b - 2 * (width - 1));
    let mut pl = leftmost;
    let mut finished = false;
    let span = |x0_: i32, y_: i32, x1_: i32, im: &mut Image| {
        hline(
            im,
            x0 + (x0_ + a) / 2,
            y0 + (y_ + b) / 2,
            x0 + (x1_ + a) / 2,
            ink,
        );
    };
    while !finished {
        let (y, mut l, r) = (py, pl, pr);
        let mut next = outer.next();
        while next.is_some_and(|(_, cy)| cy <= y) {
            next = outer.next();
        }
        match next {
            None => finished = true,
            Some((cx, cy)) => (pr, py) = (cx, cy),
        }
        let mut next = inner.next();
        while let Some((cx, _)) = next.filter(|(_, cy)| *cy <= y) {
            l = cx;
            next = inner.next();
        }
        pl = next.map_or(leftmost, |(cx, _)| cx);

        // ellipse_next buffers these and pops them last-in first-out.
        let mut buffer = Vec::with_capacity(4);
        if (l > 0 || l < r) && y > 0 {
            buffer.push((if l == 0 { 2 } else { l }, y, r));
        }
        if y > 0 {
            buffer.push((-r, y, -l));
        }
        if l > 0 || l < r {
            buffer.push((if l == 0 { 2 } else { l }, -y, r));
        }
        buffer.push((-r, -y, -l));
        for (sx0, sy, sx1) in buffer.into_iter().rev() {
            span(sx0, sy, sx1, im);
        }
    }
}
