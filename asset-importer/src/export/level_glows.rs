//! MN9Q: the Colosseum's glow overlays, assigned to the opaque batches they lie on.
//!
//! The glow is exported as additive batches on top of opaque ones, without the triangles whose glow is dark and
//! grouped differently. Matching single triangles lets the runtime's opaque pass add up to two glows itself instead
//! of shading the same pixels again with blending. An overlay with a triangle that has no base, or one glow too many
//! on any base, stays a separate draw.

use std::collections::HashMap;

use super::*;

const SLOTS: usize = 2;
const MASKS: usize = 1 << SLOTS;
const NO_SLOT: i32 = -1;

/// Rotation-independent key of a triangle: its corners' positions and diffuse coordinates.
type Key = [[u32; 5]; 3];

fn triangle_key(group: &Group, triangle: usize) -> Key {
    let corners: Key = std::array::from_fn(|k| {
        let v = group.idx[3 * triangle + k] as usize;
        let (p, uv) = (group.pos[v], group.uv0[v]);
        [p[0], p[1], p[2], uv[0], uv[1]].map(f32::to_bits)
    });
    let first = (0..3).min_by_key(|&k| corners[k]).unwrap();
    std::array::from_fn(|k| corners[(first + k) % 3])
}

/// What the matching needs to know about a batch.
struct Batch {
    diffuse: i32,
    lightmap: i32,
    flags: u32,
    tint: [u32; 3],
    mover: Option<i32>,
    lo: [f32; 3],
    hi: [f32; 3],
    /// An arena glow, which also fades by its own centre (level_colo_arena_glow_scale).
    arena: bool,
}

impl Batch {
    fn new((key, group): &(GroupKey, Group)) -> Self {
        let mut lo = [f32::INFINITY; 3];
        let mut hi = [f32::NEG_INFINITY; 3];
        for p in &group.pos {
            for k in 0..3 {
                lo[k] = lo[k].min(p[k]);
                hi[k] = hi[k].max(p[k]);
            }
        }
        Batch {
            diffuse: key.diffuse,
            lightmap: key.lightmap,
            flags: key.flags,
            tint: key.tint.map(|t| (f64::from_bits(t) as f32).to_bits()),
            mover: match key.cell {
                Cell::Mover(m) => Some(m),
                _ => None,
            },
            lo,
            hi,
            arena: false,
        }
    }

    fn opaque(&self) -> bool {
        self.flags & !FLAG_TWO_SIDED == 0
    }

    fn overlay(&self) -> bool {
        let mut flags = self.flags & !FLAG_TWO_SIDED;
        if flags & FLAG_FLICKER != 0 {
            flags &= !(FLAG_FLICKER | 0xFF0000);
        }
        flags == FLAG_ADDITIVE | FLAG_EMISSIVE_OVERLAY && self.diffuse >= 0 && self.lightmap < 0
    }

    /// Whether this overlay can lie on `base`.
    fn fits(&self, base: &Batch) -> bool {
        self.flags & FLAG_TWO_SIDED == base.flags && self.mover == base.mover
    }
}

/// Overlays share a base's slot when they are one material.
fn same_glow(batches: &[Batch], i: usize, j: usize) -> bool {
    let (a, b) = (&batches[i], &batches[j]);
    i == j || (a.diffuse == b.diffuse && a.flags == b.flags && a.tint == b.tint && !a.arena && !b.arena)
}

/// The arena walls and their masks, which the runtime pairs by their bounds (level_pair_colo_walls).
fn wall_pairs(batches: &[Batch]) -> Vec<bool> {
    let mut paired = vec![false; batches.len()];
    for (i, e) in batches.iter().enumerate() {
        if !e.arena || e.flags & FLAG_FLICKER != 0 || e.mover.is_some() {
            continue;
        }
        let mut walls = batches.iter().enumerate().filter(|(_, b)| {
            b.flags == e.flags & FLAG_TWO_SIDED
                && b.lightmap >= 0
                && b.diffuse >= 0
                && b.mover.is_none()
                && b.lo == e.lo
                && b.hi == e.hi
        });
        if let (Some((wall, _)), None) = (walls.next(), walls.next()) {
            if !paired[wall] {
                paired[wall] = true;
                paired[i] = true;
            }
        }
    }
    paired
}

struct Base {
    batch: usize,
    slots: [i32; SLOTS],
    /// Indices by the slots their triangles carry.
    count: [u32; MASKS],
}

/// The merged overlays and the bases that carry them. Sorts each base's triangles by the glows they carry, both first:
/// the others must neither glow nor count as emitters.
fn assign(
    batches: &[Batch],
    skip: &[bool],
    backdrop: &[bool],
    order: &[usize],
    groups: &mut [(GroupKey, Group)],
) -> (Vec<bool>, Vec<Base>) {
    let mut merged: Vec<bool> = (0..batches.len())
        .map(|i| batches[i].overlay() && !skip[i] && !groups[order[i]].1.idx.is_empty())
        .collect();
    let mut table: HashMap<Key, Vec<(usize, usize)>> = HashMap::new();
    let mut unmatched = vec![0usize; batches.len()];
    let mut offset = vec![0usize; batches.len()];
    let mut overlay_triangles = 0;
    for i in (0..batches.len()).filter(|&i| merged[i]) {
        let group = &groups[order[i]].1;
        unmatched[i] = group.idx.len() / 3;
        offset[i] = overlay_triangles;
        overlay_triangles += unmatched[i];
        for t in 0..unmatched[i] {
            table.entry(triangle_key(group, t)).or_default().push((i, t));
        }
    }
    let mut used = vec![false; overlay_triangles];
    let mut links: Vec<(usize, Vec<usize>)> = Vec::new();
    for (i, base) in batches.iter().enumerate() {
        if !base.opaque() || skip[i] || backdrop[i] {
            continue;
        }
        let group = &groups[order[i]].1;
        let mut overlays = Vec::new();
        for t in 0..group.idx.len() / 3 {
            for &(e, triangle) in table.get(&triangle_key(group, t)).into_iter().flatten() {
                if !batches[e].fits(base) {
                    continue;
                }
                if !std::mem::replace(&mut used[offset[e] + triangle], true) {
                    unmatched[e] -= 1;
                }
                if !overlays.contains(&e) {
                    overlays.push(e);
                }
            }
        }
        if !overlays.is_empty() {
            links.push((i, overlays));
        }
    }
    for i in 0..batches.len() {
        merged[i] &= unmatched[i] == 0;
    }
    // A separate overlay keeps its whole material separate on the bases it shares.
    let mut slots;
    loop {
        let mut changed = false;
        slots = vec![[NO_SLOT; SLOTS]; batches.len()];
        for (base, overlays) in &links {
            let slot = &mut slots[*base];
            for &e in overlays {
                if !merged[e] {
                    continue;
                }
                let free = slot.iter().position(|&s| s < 0 || same_glow(batches, s as usize, e));
                let alone = overlays.iter().any(|&o| !merged[o] && same_glow(batches, o, e));
                match free {
                    Some(s) if !alone => {
                        if slot[s] < 0 {
                            slot[s] = e as i32;
                        }
                    }
                    _ => {
                        merged[e] = false;
                        changed = true;
                    }
                }
            }
        }
        if !changed {
            break;
        }
    }
    let mut bases = Vec::new();
    for (i, slots) in slots.into_iter().enumerate() {
        if slots[0] < 0 {
            continue;
        }
        let group = &mut groups[order[i]].1;
        let mut sorted: [Vec<u16>; MASKS] = Default::default();
        for t in 0..group.idx.len() / 3 {
            let mut mask = 0;
            for &(e, _) in table.get(&triangle_key(group, t)).into_iter().flatten() {
                if !merged[e] || !batches[e].fits(&batches[i]) {
                    continue;
                }
                for (s, &slot) in slots.iter().enumerate() {
                    if slot >= 0 && same_glow(batches, slot as usize, e) {
                        mask |= 1 << s;
                    }
                }
            }
            sorted[mask].extend(&group.idx[3 * t..3 * t + 3]);
        }
        let count = std::array::from_fn(|m| sorted[m].len() as u32);
        group.idx = sorted.into_iter().rev().flatten().collect();
        bases.push(Base { batch: i, slots, count });
    }
    (merged, bases)
}

fn section(merged: &[bool], bases: &[Base]) -> Vec<u8> {
    let overlays: Vec<u32> = (0..merged.len()).filter(|&i| merged[i]).map(|i| i as u32).collect();
    let mut body = Vec::new();
    body.extend((bases.len() as u32).to_le_bytes());
    body.extend((overlays.len() as u32).to_le_bytes());
    for base in bases {
        body.extend((base.batch as u32).to_le_bytes());
        body.extend(base.slots.iter().flat_map(|s| s.to_le_bytes()));
        body.extend(base.count.iter().flat_map(|c| c.to_le_bytes()));
    }
    body.extend(overlays.iter().flat_map(|o| o.to_le_bytes()));
    let mut out = b"MN9Q".to_vec();
    out.extend(1u32.to_le_bytes());
    out.extend((body.len() as u32).to_le_bytes());
    out.extend(body);
    out
}

impl Level {
    /// `order`: the groups in batch order.
    pub(super) fn match_glows(&self, order: &[usize], groups: &mut [(GroupKey, Group)]) -> Option<Vec<u8>> {
        let arena = self.colo_battle_barrier?.map(|v| v as f32);
        let plane = self.plane_x as f32;
        let fogged = self.fog_rays && self.height_fog.is_some_and(|f| f[0] >= 0.0 && f[3] > 0.0);
        let mut batches: Vec<Batch> = order.iter().map(|&i| Batch::new(&groups[i])).collect();
        for b in &mut batches {
            b.arena = fogged
                && b.flags & (FLAG_ADDITIVE | FLAG_EMISSIVE_OVERLAY) == FLAG_ADDITIVE | FLAG_EMISSIVE_OVERLAY
                && self.ex.textures.get(b.diffuse as usize).is_some_and(|t| t.flags & TEXTURE_COLO_ARENA_GLOW != 0)
                && b.lo[0] > plane
                && b.lo[1] < arena[2]
                && b.hi[1] > arena[0];
        }
        // level_colo_backdrop_fog: fogged per pixel by a program without glows.
        let backdrop: Vec<bool> = batches
            .iter()
            .map(|b| {
                fogged
                    && b.mover.is_none()
                    && b.lightmap >= 0
                    && b.opaque()
                    && b.lo[0] < plane
                    && b.hi[0] > plane + 5000.0
                    && b.lo[1] < arena[2]
                    && b.hi[1] > arena[0]
                    && b.lo[2] < arena[3]
                    && b.hi[2] > arena[1]
            })
            .collect();
        let skip = wall_pairs(&batches);
        let (merged, bases) = assign(&batches, &skip, &backdrop, order, groups);
        (!bases.is_empty()).then(|| section(&merged, &bases))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const OVERLAY: u32 = FLAG_ADDITIVE | FLAG_EMISSIVE_OVERLAY;

    /// Separate triangles, one per entry of `at`, each starting at the corner `turn`.
    fn group(diffuse: i32, flags: u32, at: &[f32], turn: usize) -> (GroupKey, Group) {
        let mut g = Group::default();
        for &x in at {
            for k in 0..3 {
                let corner = [[x, 0.0, 0.0], [x, 1.0, 0.0], [x, 0.0, 1.0]][(k + turn) % 3];
                g.idx.push(g.count as u16);
                g.pos.push(corner);
                g.uv0.push([corner[1], corner[2]]);
                g.count += 1;
            }
        }
        let key = GroupKey {
            cell: Cell::Grid(0, 0, 0),
            diffuse,
            lightmap: if flags == 0 { 0 } else { -1 },
            flags,
            tint: [0; 3],
            shadow: 0,
            split: 0,
            twin: Vec::new(),
        };
        (key, g)
    }

    fn run(groups: &mut [(GroupKey, Group)]) -> (Vec<bool>, Vec<Base>) {
        let batches: Vec<Batch> = groups.iter().map(Batch::new).collect();
        let none = vec![false; groups.len()];
        let order: Vec<usize> = (0..groups.len()).collect();
        assign(&batches, &none, &none, &order, groups)
    }

    #[test]
    fn sorts_triangles_by_their_glows() {
        let mut groups = [
            group(0, 0, &[0.0, 1.0, 2.0, 3.0], 0),
            group(1, OVERLAY, &[1.0, 3.0], 1),
            group(2, OVERLAY, &[3.0, 2.0], 2),
        ];
        let (merged, bases) = run(&mut groups);
        assert_eq!(merged, [false, true, true]);
        assert_eq!((bases.len(), bases[0].batch, bases[0].slots), (1, 0, [1, 2]));
        assert_eq!(bases[0].count, [3; MASKS]);
        assert_eq!(groups[0].1.idx, [9, 10, 11, 6, 7, 8, 3, 4, 5, 0, 1, 2]);
        let bytes = section(&merged, &bases);
        assert_eq!(bytes.len(), 12 + 8 + 28 + 8);
        assert_eq!(u32::from_le_bytes(bytes[8..12].try_into().unwrap()) as usize, bytes.len() - 12);
    }

    #[test]
    fn overlay_without_a_base_stays_separate() {
        let mut groups = [group(0, 0, &[0.0, 1.0], 0), group(1, OVERLAY, &[1.0, 5.0], 0)];
        let (merged, bases) = run(&mut groups);
        assert_eq!(merged, [false, false]);
        assert!(bases.is_empty());
        assert_eq!(groups[0].1.idx, [0, 1, 2, 3, 4, 5]);
    }

    #[test]
    fn third_glow_stays_separate_with_its_material() {
        let mut groups = [
            group(0, 0, &[0.0, 1.0], 0),
            group(1, OVERLAY, &[0.0], 0),
            group(2, OVERLAY, &[0.0], 0),
            group(3, OVERLAY, &[0.0], 0),
            group(4, 0, &[2.0, 3.0], 0),
            group(3, OVERLAY, &[2.0], 0),
        ];
        let (merged, bases) = run(&mut groups);
        assert_eq!(merged, [false, true, true, false, false, true]);
        assert_eq!(bases.iter().map(|b| b.slots).collect::<Vec<_>>(), [[1, 2], [5, NO_SLOT]]);
    }
}
