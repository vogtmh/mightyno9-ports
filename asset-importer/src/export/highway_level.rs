//! Highway (Map13_HighWay_Persistent00) parts of export_level.Exporter: Kismet-driven movers and hidden actors,
//! roof specular / distance haze / lamp glow / sun billboard bakes and the motion, vehicle, demo, ride, cutscene
//! and support sidecar files.

use std::collections::{HashMap, HashSet};

use super::extra::{links_of, padded, string_value, truthy};
use super::*;
use crate::draw::polygon_fill;
use crate::export::exporter::highway::is_vehicle_surface;
use crate::export::exporter::FMT_RGBA8;
use crate::ue3::package::props_struct;

pub(super) const HIGHWAY: &str = "Map13_HighWay_Persistent00";
const FLAG_MASKED: u32 = 8;
const HAZE_TEXTURE_MAX: usize = 256;
const SUN_RADIUS_DEGREES: f64 = 3.0;
const SUN_GLOW: f64 = 2.0;
const SUN_COLOR: [f64; 3] = [253.0, 242.0, 37.0];
const SUN_GLOW_COLOR: [f64; 3] = [255.0, 130.0, 25.0];
const SUN_EYE: [f64; 3] = [-2400.0, 70000.0, 700.0];
pub(super) const LAMP_GAIN: f64 = 2.0;
const ROAD_Z: f32 = 0.0;

/// (colour, halo strength, streak strength, halo radius, streak half width) of HIGHWAY_GLOW.
fn glow_spec(kind: &str, open_road: bool) -> ([f64; 3], f64, f64, f32, f32) {
    if kind == "lamp" {
        // Open-road lamps already glow from the emissive mesh and scene bloom; keep only the road streak.
        ([1.5, 2.0, 0.5], if open_road { 0.0 } else { 0.55 }, 0.4, 110.0, 80.0)
    } else {
        ([0.2, 1.0, 2.0], 0.0, 0.3, 0.0, 0.0)
    }
}

fn is_open_road(region: &str) -> bool {
    matches!(region, "storm" | "sunset")
}

/// HIGHWAY_HAZE: (sRGB colour, strength cap).
fn haze_spec(region: &str) -> Option<([f64; 3], f64)> {
    match region {
        "storm" => Some(([60.0, 78.0, 84.0], 0.5)),
        "sunset" => Some(([238.0, 70.0, 36.0], 0.6)),
        _ => None,
    }
}

pub(super) fn area_region(stem: &str) -> Option<&'static str> {
    match stem {
        "map13_stage01" => Some("storm"),
        "map13_stage02" => Some("tunnel"),
        "map13_stage03" => Some("sunset"),
        _ => None,
    }
}

/// HIGHWAY_EMISSIVE (texture, linear colour, scalar parameter).
pub(super) fn highway_emissive(
    name: &str,
) -> Option<(&'static str, [f64; 3], Option<&'static str>)> {
    Some(match name {
        "M_Tut_Antenna00" => ("T_Tut_Antenna00_E", [8.0, 0.3, 0.0], None),
        "M_Tut_Bill00" => ("T_Tut_Bill00_E", [0.7, 0.7, 0.5], None),
        "M_Tut_Bill01" => ("T_Tut_Bill01_E", [0.7, 0.7, 0.5], None),
        "M_Tut_Bill02" => ("T_Tut_Bill02_E", [0.7, 0.7, 0.5], None),
        "M_Gm32_Model00_00" => ("T_Gm32_Model00_00_E", [2.0, 2.0, 2.0], None),
        "Gm33_Model00_01" => ("T_Gm33_Model00_01_E", [2.0, 2.0, 2.0], None),
        "M_Gm33_Model00_00" => ("T_Gm33_Model00_00_E", [2.0, 2.0, 2.0], None),
        "M_Gm34_Model00_00" => ("T_Gm34_Model00_00_E", [2.0, 2.0, 2.0], None),
        "M_Gm34_Model01" => ("T_Gm34_Model00_01_E", [2.0, 2.0, 2.0], None),
        _ => return None,
    })
}

pub(super) fn highway_skips_emission(name: &str) -> bool {
    is_vehicle_surface(name) || matches!(name, "M_Tut_Bill00" | "M_Tut_Bill01" | "M_Tut_Bill02")
}

pub(super) fn highway_baked(name: &str) -> bool {
    is_vehicle_surface(name)
        || matches!(
            name,
            "M_Tut_Bill00"
                | "M_Tut_Bill01"
                | "M_Tut_Bill02"
                | "M_HiW_TunnelLight00"
                | "M_HiW_Tunnel00_00_E"
        )
}

pub(super) struct Shake {
    actor: i32,
    hidden: bool,
    start: f64,
    end: f64,
    keys: Vec<[f64; 7]>,
}

/// numpy's (non-SIMD) introsort argsort of float32 keys: same order for ties as np.argsort.
pub(super) fn np_argsort(v: &[f32]) -> Vec<usize> {
    let less = |a: f32, b: f32| a < b || (b.is_nan() && !a.is_nan());
    let mut idx: Vec<usize> = (0..v.len()).collect();
    if idx.len() < 2 {
        return idx;
    }
    let (mut pl, mut pr) = (0usize, idx.len() - 1);
    let mut stack: Vec<(usize, usize, i32)> = Vec::new();
    let mut cdepth = (usize::BITS - 1 - idx.len().leading_zeros()) as i32 * 2;
    loop {
        if cdepth < 0 {
            let part = &mut idx[pl..=pr];
            part.sort_by(|&a, &b| v[a].total_cmp(&v[b]));
        } else {
            while pr - pl > 15 {
                let pm = pl + ((pr - pl) >> 1);
                if less(v[idx[pm]], v[idx[pl]]) {
                    idx.swap(pm, pl);
                }
                if less(v[idx[pr]], v[idx[pm]]) {
                    idx.swap(pr, pm);
                }
                if less(v[idx[pm]], v[idx[pl]]) {
                    idx.swap(pm, pl);
                }
                let vp = v[idx[pm]];
                let mut pi = pl;
                let mut pj = pr - 1;
                idx.swap(pm, pj);
                loop {
                    pi += 1;
                    while less(v[idx[pi]], vp) {
                        pi += 1;
                    }
                    pj -= 1;
                    while less(vp, v[idx[pj]]) {
                        pj -= 1;
                    }
                    if pi >= pj {
                        break;
                    }
                    idx.swap(pi, pj);
                }
                idx.swap(pi, pr - 1);
                cdepth -= 1;
                if pi - pl < pr - pi {
                    stack.push((pi + 1, pr, cdepth));
                    pr = pi - 1;
                } else {
                    stack.push((pl, pi - 1, cdepth));
                    pl = pi + 1;
                }
            }
            for i in pl + 1..=pr {
                let vi = idx[i];
                let value = v[vi];
                let mut j = i;
                while j > pl && less(value, v[idx[j - 1]]) {
                    idx[j] = idx[j - 1];
                    j -= 1;
                }
                idx[j] = vi;
            }
        }
        let Some((l, r, d)) = stack.pop() else {
            break;
        };
        (pl, pr, cdepth) = (l, r, d);
    }
    idx
}

/// np.array_split sizes.
fn array_split<T: Clone>(items: &[T], parts: usize) -> Vec<Vec<T>> {
    let (each, extra) = (items.len() / parts, items.len() % parts);
    let mut out = Vec::new();
    let mut at = 0;
    for k in 0..parts {
        let n = each + usize::from(k < extra);
        out.push(items[at..at + n].to_vec());
        at += n;
    }
    out
}

fn cross(a: [f64; 3], b: [f64; 3]) -> [f64; 3] {
    [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]
}

fn cross32(a: [f32; 3], b: [f32; 3]) -> [f32; 3] {
    [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]
}

/// einsum('ij,ij->i') of one row (sequential, contracted).
fn dot_fma(a: [f64; 3], b: [f64; 3]) -> f64 {
    a[2].mul_add(b[2], a[1].mul_add(b[1], a[0] * b[0]))
}

/// Matinee curve key as packed by the sidecars: InVal, OutVal, ArriveTangent, LeaveTangent, mode.
fn curve_key(key: &Props) -> Result<Vec<u8>, String> {
    let mode = match string_value(key, "InterpMode").as_deref() {
        Some("CIM_Constant") => 0u32,
        Some("CIM_Linear") => 1,
        Some("CIM_CurveAuto" | "CIM_CurveUser" | "CIM_CurveBreak" | "CIM_CurveAutoClamped") => 2,
        other => return Err(format!("unknown interp mode {other:?}")),
    };
    let mut out = Vec::with_capacity(44);
    out.extend_from_slice(&(key.number("InVal").unwrap_or(0.0) as f32).to_le_bytes());
    for field in ["OutVal", "ArriveTangent", "LeaveTangent"] {
        let v = fixed_value(key, field).ok_or_else(|| format!("curve key without {field}"))?;
        for c in &v[..3] {
            out.extend_from_slice(&(*c as f32).to_le_bytes());
        }
    }
    out.extend_from_slice(&mode.to_le_bytes());
    Ok(out)
}

fn anim_key(key: &Props) -> Result<Vec<u8>, String> {
    if truthy(key, "bReverse") {
        return Err("reversed Matinee animation".into());
    }
    let name = string_value(key, "AnimSeqName").unwrap_or_default();
    let mut out = padded(&name, 32);
    for (field, default) in [
        ("StartTime", 0.0),
        ("AnimStartOffset", 0.0),
        ("AnimPlayRate", 1.0),
    ] {
        out.extend_from_slice(&(key.number(field).unwrap_or(default) as f32).to_le_bytes());
    }
    out.extend_from_slice(&u32::from(truthy(key, "bLooping")).to_le_bytes());
    Ok(out)
}

fn f32s_le(out: &mut Vec<u8>, values: &[f64]) {
    for v in values {
        out.extend_from_slice(&(*v as f32).to_le_bytes());
    }
}

fn u32s_le(out: &mut Vec<u8>, values: &[u32]) {
    for v in values {
        out.extend_from_slice(&v.to_le_bytes());
    }
}

/// Kismet graph of the persistent map (highway_kismet).
struct Kismet {
    pkg: Rc<Package>,
    ops: HashMap<i32, (String, Props)>,
    order: Vec<i32>,
    named: HashMap<String, Vec<i32>>,
    inputs: HashMap<i32, Vec<(i32, i64)>>,
}

impl Kismet {
    fn new(pkg: Rc<Package>) -> Self {
        let mut ops = HashMap::new();
        let mut order = Vec::new();
        let mut named: HashMap<String, Vec<i32>> = HashMap::new();
        let mut inputs: HashMap<i32, Vec<(i32, i64)>> = HashMap::new();
        for (offset, entry) in pkg.exports.iter().enumerate() {
            let index = offset as i32 + 1;
            let class = pkg.class_of(entry).to_owned();
            if !(class.starts_with("Seq")
                || class.starts_with("MN9Seq")
                || class.starts_with("GFxAction"))
            {
                continue;
            }
            let Ok((props, _)) = pkg.read_object(index) else {
                continue;
            };
            if class == "SeqVar_Object" {
                if let Some(name) = string_value(&props, "VarName") {
                    let value = object_value(&props, "ObjValue");
                    if !name.is_empty() && value > 0 {
                        named.entry(name).or_default().push(value);
                    }
                }
            }
            for output in links_of(&pkg, props.raw("OutputLinks")) {
                for link in links_of(&pkg, output.raw("Links")) {
                    let target = object_value(&link, "LinkedOp");
                    if target != 0 {
                        let slot = link.number("InputLinkIdx").unwrap_or(0.0) as i64;
                        inputs.entry(target).or_default().push((index, slot));
                    }
                }
            }
            ops.insert(index, (class, props));
            order.push(index);
        }
        Kismet {
            pkg,
            ops,
            order,
            named,
            inputs,
        }
    }

    /// Exporter.kismet_variables.
    fn variables(&self, props: &Props, description: Option<&str>) -> Vec<i32> {
        let mut out = Vec::new();
        for link in links_of(&self.pkg, props.raw("VariableLinks")) {
            let raw = link.raw("LinkedVariables").unwrap_or(&[]);
            if description.is_some_and(|d| string_value(&link, "LinkDesc").as_deref() != Some(d))
                || raw.len() < 4
            {
                continue;
            }
            out.extend(int_array(raw));
        }
        out
    }

    fn actors(&self, index: i32, description: Option<&str>) -> Vec<i32> {
        let Some((_, props)) = self.ops.get(&index) else {
            return Vec::new();
        };
        let mut found = Vec::new();
        for variable in self.variables(props, description) {
            let Some((_, vp)) = self.ops.get(&variable) else {
                continue;
            };
            let value = object_value(vp, "ObjValue");
            if value > 0 {
                found.push(value);
            } else if let Some(name) = string_value(vp, "FindVarName").filter(|n| !n.is_empty()) {
                found.extend(self.named.get(&name).cloned().unwrap_or_default());
            }
        }
        found
    }
}

/// VariableLinks of a sequence op as LinkDesc -> linked variables (Python dict: the last link wins).
fn variable_links(pkg: &Package, props: &Props) -> HashMap<String, Vec<i32>> {
    let mut out = HashMap::new();
    for link in links_of(pkg, props.raw("VariableLinks")) {
        out.insert(
            string_value(&link, "LinkDesc").unwrap_or_default(),
            link.raw("LinkedVariables")
                .map(int_array)
                .unwrap_or_default(),
        );
    }
    out
}

fn points(pkg: &Package, track: &Props, key: &str) -> Result<Vec<Props>, String> {
    let raw = track
        .raw(key)
        .ok_or_else(|| format!("track without {key}"))?;
    let curve = props_struct(&pkg.names, raw)?;
    Ok(links_of(pkg, curve.raw("Points")))
}

/// Python dict built from a list of (key, value): insertion order of first appearance, last value wins.
fn class_tracks(pkg: &Package, group: &Props) -> Result<Vec<(String, Props)>, String> {
    let mut out: Vec<(String, Props)> = Vec::new();
    for track in int_array(group.raw("InterpTracks").unwrap_or(&[])) {
        let class = pkg.class_of(pkg.export(track)).to_owned();
        let props = pkg.read_object(track)?.0;
        match out.iter_mut().find(|(c, _)| *c == class) {
            Some(slot) => slot.1 = props,
            None => out.push((class, props)),
        }
    }
    Ok(out)
}

fn track<'a>(tracks: &'a [(String, Props)], class: &str) -> Result<&'a Props, String> {
    tracks
        .iter()
        .find(|(c, _)| c == class)
        .map(|(_, p)| p)
        .ok_or_else(|| format!("group without {class}"))
}

fn rotation(props: &Props) -> [f64; 3] {
    let r = fixed_value(props, "Rotation").unwrap_or(vec![0.0; 3]);
    [r[0], r[1], r[2]]
}

fn location(props: &Props) -> Result<[f64; 3], String> {
    let l = fixed_value(props, "Location").ok_or("actor without Location")?;
    Ok([l[0], l[1], l[2]])
}

/// (roll, pitch, yaw) in radians, numpy int array * (2 pi / 65536).
fn angles(r: [f64; 3]) -> [f64; 3] {
    let k = 2.0 * std::f64::consts::PI / 65536.0;
    [r[2] * k, r[0] * k, r[1] * k]
}

impl Level {
    fn stem_lower(pkg: &Package) -> String {
        pkg.name().to_lowercase()
    }

    /// highway_scripted_visibility: Kismet-hidden marker cars and the two Call_ShakeCar trucks.
    fn highway_scripted_visibility(&mut self) -> Result<(), String> {
        let k = Kismet::new(self.ex.res.package(HIGHWAY)?);
        let (mut hidden, mut shown) = (HashSet::new(), HashSet::new());
        for &index in &k.order {
            let (class, _) = &k.ops[&index];
            if class != "SeqAct_ToggleHidden" {
                continue;
            }
            let targets: HashSet<i32> = k.actors(index, Some("Target")).into_iter().collect();
            for &(source, slot) in k.inputs.get(&index).map(|v| v.as_slice()).unwrap_or(&[]) {
                if let Some((sc, sp)) = k.ops.get(&source) {
                    if slot == 0
                        && sc == "SeqEvent_RemoteEvent"
                        && string_value(sp, "EventName").as_deref() == Some("StageInitFinish")
                    {
                        hidden.extend(targets.iter().copied());
                    }
                }
                if slot == 1 || slot == 2 {
                    shown.extend(targets.iter().copied());
                }
            }
        }
        let stem = Self::stem_lower(&k.pkg);
        self.highway_hidden = hidden
            .difference(&shown)
            .filter(|&&i| k.pkg.class_of(k.pkg.export(i)).starts_with("InterpActor"))
            .map(|&i| (stem.clone(), i))
            .collect();
        let event = *k
            .order
            .iter()
            .find(|i| {
                let (c, p) = &k.ops[i];
                c == "SeqEvent_RemoteEvent"
                    && string_value(p, "EventName").as_deref() == Some("Call_ShakeCar")
            })
            .ok_or("no Call_ShakeCar event")?;
        let mut times: HashMap<i32, f64> = HashMap::from([(event, 0.0)]);
        let mut queue = std::collections::VecDeque::from([event]);
        while let Some(op) = queue.pop_front() {
            let (class, props) = &k.ops[&op];
            let duration = if class == "SeqAct_Delay" {
                props.number("Duration").unwrap_or(1.0)
            } else {
                0.0
            };
            for output in links_of(&k.pkg, props.raw("OutputLinks")) {
                let mut extra = duration;
                if class == "SeqAct_Interp"
                    && string_value(&output, "LinkDesc").as_deref() == Some("Completed")
                {
                    let data = k.variables(props, Some("Data"));
                    extra = k
                        .pkg
                        .read_object(data[0])?
                        .0
                        .number("InterpLength")
                        .unwrap_or(0.0);
                }
                for link in links_of(&k.pkg, output.raw("Links")) {
                    let target = object_value(&link, "LinkedOp");
                    if k.ops.contains_key(&target) && !times.contains_key(&target) {
                        times.insert(target, times[&op] + extra);
                        queue.push_back(target);
                    }
                }
            }
        }
        let end = times
            .iter()
            .filter(|(i, _)| k.ops[i].0 == "SeqAct_Destroy")
            .map(|(_, &t)| t)
            .fold(f64::INFINITY, f64::min);
        let mut ordered: Vec<i32> = times.keys().copied().collect();
        ordered.sort_unstable();
        self.highway_shakes.clear();
        for index in ordered {
            let (class, props) = &k.ops[&index];
            if class != "SeqAct_Interp" {
                continue;
            }
            let data_index = k.variables(props, Some("Data"))[0];
            let data = k.pkg.read_object(data_index)?.0;
            let prefix = format!("{}.", k.pkg.full_path(data_index));
            let moves: Vec<i32> = (1..=k.pkg.exports.len() as i32)
                .filter(|&i| {
                    k.pkg.class_of(k.pkg.export(i)) == "InterpTrackMove"
                        && k.pkg.full_path(i).starts_with(&prefix)
                })
                .collect();
            if moves.len() != 1 {
                return Err("shake car interp needs exactly one move track".into());
            }
            let movement = k.pkg.read_object(moves[0])?.0;
            let position = points(&k.pkg, &movement, "PosTrack")?;
            let turn = points(&k.pkg, &movement, "EulerTrack")?;
            let keys: Vec<[f64; 7]> = position
                .iter()
                .zip(&turn)
                .map(|(p, r)| {
                    let a = fixed_value(p, "OutVal").unwrap_or(vec![0.0; 3]);
                    let b = fixed_value(r, "OutVal").unwrap_or(vec![0.0; 3]);
                    [
                        p.number("InVal").unwrap_or(0.0),
                        a[0],
                        a[1],
                        a[2],
                        b[0],
                        b[1],
                        b[2],
                    ]
                })
                .collect();
            if data.number("InterpLength").unwrap_or(0.0) <= 0.0 {
                return Err("shake car interp without length".into());
            }
            for actor in k.actors(index, Some("Takurori")) {
                self.highway_shakes.push(Shake {
                    actor,
                    hidden: hidden.contains(&actor),
                    start: times[&index],
                    end,
                    keys: keys.clone(),
                });
            }
        }
        if self.highway_shakes.len() != 2 {
            return Err(format!(
                "expected 2 shake cars, found {}",
                self.highway_shakes.len()
            ));
        }
        Ok(())
    }

    /// Props along an export's archetype chain (setdefault: the nearest archetype wins).
    fn archetype_props(
        &self,
        pkg: &Rc<Package>,
        start: i32,
        mut visit: impl FnMut(&Rc<Package>, &Props),
    ) -> Result<(), String> {
        let (mut owner, mut reference) = (pkg.clone(), start);
        let mut seen = HashSet::new();
        while reference != 0 && seen.insert((owner.name().to_owned(), reference)) {
            let Some((parent, index)) = self.ex.resolve(&owner, reference)? else {
                break;
            };
            owner = parent;
            reference = index;
            let props = owner.read_object(reference)?.0;
            visit(&owner, &props);
            reference = owner.export(reference).archetype;
        }
        Ok(())
    }

    /// highway_movers: scroll/floating meshes plus the Kismet-moved InterpActors become movers.
    pub(super) fn highway_movers(&mut self, levels: &[String]) -> Result<(), String> {
        let defaults = self.ex.res.package("MN9Game")?;
        let arena = self.ex.res.package("Map13_HIW09")?;
        self.highway_scripted_visibility()?;
        let shake_cars: HashSet<i32> = self.highway_shakes.iter().map(|s| s.actor).collect();
        let mut cut_props = HashSet::new();
        for (offset, entry) in arena.exports.iter().enumerate() {
            let index = offset as i32 + 1;
            if arena.class_of(entry) != "SeqAct_Destroy"
                || !arena
                    .full_path(index)
                    .contains(".SubSeq_BossBattleStartScene.")
            {
                continue;
            }
            for link in links_of(&arena, arena.read_object(index)?.0.raw("VariableLinks")) {
                let raw = link.raw("LinkedVariables").unwrap_or(&[]);
                if raw.len() < 4 {
                    continue;
                }
                for variable in int_array(raw) {
                    cut_props.insert(object_value(&arena.read_object(variable)?.0, "ObjValue"));
                }
            }
        }
        let persistent = self.ex.res.package(HIGHWAY)?;
        let mut ride_cars = HashSet::new();
        for (offset, entry) in persistent.exports.iter().enumerate() {
            if persistent.class_of(entry) != "SeqVar_Object" {
                continue;
            }
            let props = persistent.read_object(offset as i32 + 1)?.0;
            if string_value(&props, "VarName").is_some_and(|n| n.starts_with("Bs07RideCar")) {
                ride_cars.insert(object_value(&props, "ObjValue"));
            }
        }
        let arena_stem = Self::stem_lower(&arena);
        let persistent_stem = Self::stem_lower(&persistent);
        let classes = [
            "MN9ScrollMoveMesh",
            "MN9FloatingMesh",
            "InterpActor",
            "InterpActor_ForCinematic",
        ];
        for actor in self.ex.actors(levels, &classes)? {
            let pkg = actor.package.clone();
            let index = actor.index;
            let entry = pkg.export(index).clone();
            if pkg.full_path(entry.outer) != PERSISTENT_LEVEL {
                continue;
            }
            let stem = Self::stem_lower(&pkg);
            if actor.class.starts_with("InterpActor") {
                let cut = stem == arena_stem && cut_props.contains(&index);
                let sky = (stem == "map13_stage01" || stem == "map13_stage03")
                    && pkg.object_name(index) == "InterpActor_15";
                let ride = stem == persistent_stem && (ride_cars.contains(&index) || index == 3052);
                let shake = stem == persistent_stem && shake_cars.contains(&index);
                if !cut && !sky && !ride && !shake {
                    continue;
                }
            }
            let mut inherited = Props(Vec::new());
            let add = |inherited: &mut Props, props: &Props| {
                for (key, value) in &props.0 {
                    if inherited.get(key).is_none() {
                        inherited.0.push((key.clone(), value.clone()));
                    }
                }
            };
            self.archetype_props(&pkg, entry.archetype, |_, props| add(&mut inherited, props))?;
            if !actor.class.starts_with("InterpActor") {
                let index = defaults
                    .lookup(&format!("Default__{}", actor.class))
                    .ok_or_else(|| format!("no Default__{}", actor.class))?;
                add(&mut inherited, &defaults.read_object(index)?.0);
            }
            inherited.0.extend(actor.props.0.iter().cloned());
            let name = format!("{stem}:{index}");
            self.mover_names.push((name.clone(), name.clone()));
            self.highway_motion
                .push((name, (pkg.clone(), actor.class.clone(), inherited)));
        }
        Ok(())
    }

    pub(super) fn highway_motion_props(&self, name: &str) -> Option<&Props> {
        self.highway_motion
            .iter()
            .find(|(n, _)| n == name)
            .map(|(_, m)| &m.2)
    }

    /// add_component: a Highway mover component inherits StaticMesh / Materials along its archetype chain.
    pub(super) fn highway_component_props(
        &self,
        pkg: &Rc<Package>,
        archetype: i32,
        props: &mut Props,
    ) -> Result<(Rc<Package>, Rc<Package>), String> {
        let (mut mesh_owner, mut material_owner) = (pkg.clone(), pkg.clone());
        let has_mesh = props.get("StaticMesh").is_some();
        let has_materials = props.get("Materials").is_some();
        let mut extra: Vec<(String, Value)> = Vec::new();
        self.archetype_props(pkg, archetype, |owner, inherited| {
            if !has_mesh && inherited.get("StaticMesh").is_some() {
                mesh_owner = owner.clone();
            }
            if !has_materials && inherited.get("Materials").is_some() {
                material_owner = owner.clone();
            }
            for (key, value) in &inherited.0 {
                if props.get(key).is_none() && !extra.iter().any(|(k, _)| k == key) {
                    extra.push((key.clone(), value.clone()));
                }
            }
        })?;
        let mut merged = extra;
        merged.append(&mut props.0);
        props.0 = merged;
        Ok((mesh_owner, material_owner))
    }

    /// highway_glow_triangles: (kind, lit triangles) for a lamp or chevron-sign section.
    pub(super) fn highway_glow_triangles(
        &mut self,
        pkg: &Rc<Package>,
        reference: i32,
        tris: &[[i64; 3]],
        uv0: &[[f32; 2]],
        has_emission: bool,
    ) -> Result<Option<(&'static str, Vec<[i64; 3]>)>, String> {
        let Some((hp, hi)) = self.ex.resolve(pkg, reference)? else {
            return Ok(None);
        };
        let mc = self.ex.material_chain(&hp, hi)?;
        let name = mc.base_name().to_owned();
        if name == "HiW_A_Road00_00_00" {
            return Ok(Some(("sign", tris.to_vec())));
        }
        let first = &mc.chain[0];
        if name != "M_Tut_StreetPorl00"
            || (is_open_road(&self.ex.highway_region) && !has_emission)
            || !first
                .package
                .full_path(first.index)
                .starts_with("HiW_A_Road00.")
        {
            return Ok(None);
        }
        let (bp, bi) = (mc.base().package.clone(), mc.base().index);
        let Some((tp, ti)) = self
            .ex
            .material_textures(&bp, bi)?
            .get("T_Tut_StreetPorl00_E")
            .cloned()
            .flatten()
        else {
            return Ok(None);
        };
        let key = (tp.name().to_owned(), ti);
        if !self.glow_masks.contains_key(&key) {
            let t = Texture::read(&tp, ti, self.ex.res.cooked())?;
            let mip = t.mip(&tp, 256)?.ok_or("lamp emission without data")?;
            let (w, h) = (mip.width as usize, mip.height as usize);
            let mask = decode_dxt(&mip.data, w, h, &t.format)
                .chunks_exact(4)
                .map(|p| p[0].max(p[1]).max(p[2]) > 60)
                .collect();
            self.glow_masks.insert(key.clone(), (w, h, mask));
        }
        let (w, h, mask) = &self.glow_masks[&key];
        let weights: [[f64; 3]; 4] = [
            [1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0],
            [2.0 / 3.0, 1.0 / 6.0, 1.0 / 6.0],
            [1.0 / 6.0, 2.0 / 3.0, 1.0 / 6.0],
            [1.0 / 6.0, 1.0 / 6.0, 2.0 / 3.0],
        ];
        let modulo = |x: f64| {
            let m = x % 1.0;
            if m != 0.0 && m < 0.0 {
                m + 1.0
            } else if m == 0.0 {
                0.0
            } else {
                m
            }
        };
        let lit: Vec<[i64; 3]> = tris
            .iter()
            .filter(|t| {
                let hits = weights
                    .iter()
                    .filter(|w8| {
                        let p: [f64; 2] = std::array::from_fn(|c| {
                            let mut s = 0.0;
                            for k in 0..3 {
                                s = w8[k].mul_add(uv0[t[k] as usize][c] as f64, s);
                            }
                            s
                        });
                        let x =
                            ((modulo(p[0]) * *w as f64) as i64).clamp(0, *w as i64 - 1) as usize;
                        let y =
                            ((modulo(p[1]) * *h as f64) as i64).clamp(0, *h as i64 - 1) as usize;
                        mask[y * w + x]
                    })
                    .count();
                hits as f64 / 4.0 >= 0.5
            })
            .copied()
            .collect();
        Ok(if lit.is_empty() {
            None
        } else {
            Some(("lamp", lit))
        })
    }

    fn highway_glow_texture(&mut self) -> i32 {
        if let Some(id) = self.ex.id("highway_glow") {
            return id;
        }
        let e4 = (-4.0f64).exp();
        let mut levels = Vec::new();
        let mut size = 64usize;
        let mut count = 0;
        while size >= 4 {
            let centre: Vec<f32> = (0..size)
                .map(|i| ((i as f32 + 0.5) / size as f32 - 0.5) * 2.0)
                .collect();
            for y in 0..size {
                for x in 0..size {
                    let d = centre[x].hypot(centre[y]);
                    let value = (((-4.0 * d * d).exp() as f64 - e4).max(0.0)) / (1.0 - e4);
                    let byte = (value * 255.0 + 0.5) as u8;
                    levels.extend_from_slice(&[byte; 4]);
                }
            }
            count += 1;
            size /= 2;
        }
        self.ex
            .add_texture("highway_glow", FMT_RGBA8, 64, 64, levels, count)
    }

    /// add_highway_glow: soft halo quads facing the side-scroll camera and road streaks below lamps / signs.
    pub(super) fn add_highway_glow(&mut self, records: &mut [Record]) {
        let mut texture = None;
        for rec in records.iter_mut() {
            let sources = std::mem::take(&mut rec.glow);
            if sources.is_empty() {
                continue;
            }
            let open_road = rec.region.as_deref().is_some_and(is_open_road);
            let texture = *texture.get_or_insert_with(|| self.highway_glow_texture());
            let mut quads: Vec<((&str, &str), Vec<[[f32; 3]; 4]>)> = Vec::new();
            let mut push = |key: (&'static str, &'static str), quad: [[f32; 3]; 4]| match quads
                .iter_mut()
                .find(|(k, _)| *k == key)
            {
                Some(slot) => slot.1.push(quad),
                None => quads.push((key, vec![quad])),
            };
            for (kind, tris) in &sources {
                let (_, halo, streak, radius, width_spec) = glow_spec(kind, open_road);
                let centres: Vec<[f32; 3]> = tris
                    .iter()
                    .map(|t| {
                        let p = t.map(|v| rec.pos[v as usize]);
                        std::array::from_fn(|c| ((p[0][c] + p[1][c]) + p[2][c]) / 3.0)
                    })
                    .collect();
                let order = np_argsort(&centres.iter().map(|c| c[1]).collect::<Vec<_>>());
                let mut clusters: Vec<Vec<usize>> = vec![vec![order[0]]];
                for pair in order.windows(2) {
                    if centres[pair[1]][1] - centres[pair[0]][1] > 300.0 {
                        clusters.push(Vec::new());
                    }
                    clusters.last_mut().unwrap().push(pair[1]);
                }
                let bounds = |set: &[usize]| {
                    let mut lo = [f32::INFINITY; 3];
                    let mut hi = [f32::NEG_INFINITY; 3];
                    for &i in set {
                        for &v in &tris[i] {
                            let p = rec.pos[v as usize];
                            for c in 0..3 {
                                lo[c] = lo[c].min(p[c]);
                                hi[c] = hi[c].max(p[c]);
                            }
                        }
                    }
                    (lo, hi)
                };
                for cluster in clusters {
                    let (lo, hi) = bounds(&cluster);
                    if halo != 0.0 {
                        let by_z =
                            np_argsort(&cluster.iter().map(|&i| centres[i][2]).collect::<Vec<_>>());
                        let sorted: Vec<usize> = by_z.iter().map(|&k| cluster[k]).collect();
                        for part in array_split(&sorted, cluster.len().min(4)) {
                            let (a, b) = bounds(&part);
                            let (r, x) = (radius, a[0] - 30.0);
                            push(
                                ("halo", kind),
                                [
                                    [x, a[1] - r, b[2] + r],
                                    [x, b[1] + r, b[2] + r],
                                    [x, b[1] + r, a[2] - r],
                                    [x, a[1] - r, a[2] - r],
                                ],
                            );
                        }
                    }
                    if streak != 0.0 {
                        let width = if width_spec != 0.0 {
                            width_spec
                        } else {
                            (hi[1] - lo[1]) * 0.5
                        };
                        let y = (lo[1] + hi[1]) * 0.5;
                        let centre: [f32; 3] = std::array::from_fn(|c| (lo[c] + hi[c]) * 0.5);
                        let height = centre[2] - ROAD_Z;
                        let t = if 1.0 > height {
                            (960.0f64 / 961.0) as f32
                        } else {
                            960.0 / (960.0 + height)
                        };
                        let mirror = -2400.0 + t * (centre[0] + 2400.0);
                        let x0 = mirror - 1600.0;
                        let (left, right) = (lo[0] - 150.0, mirror + 800.0);
                        let x1 = if right < left { right } else { left };
                        if x1 > x0 {
                            let z = ROAD_Z + 4.0;
                            push(
                                ("streak", kind),
                                [
                                    [x0, y - width, z],
                                    [x0, y + width, z],
                                    [x1, y + width, z],
                                    [x1, y - width, z],
                                ],
                            );
                        }
                    }
                }
            }
            for ((layer, kind), corners) in quads {
                let (color, halo, streak, _, _) = glow_spec(kind, open_road);
                let strength = if layer == "halo" { halo } else { streak };
                let first = rec.pos.len() as i64;
                let tris: Vec<[i64; 3]> = (0..corners.len() as i64)
                    .flat_map(|q| {
                        [
                            [first + q * 4, first + q * 4 + 1, first + q * 4 + 2],
                            [first + q * 4, first + q * 4 + 2, first + q * 4 + 3],
                        ]
                    })
                    .collect();
                rec.sections.push(Section {
                    tris,
                    diffuse: texture,
                    flags: FLAG_ADDITIVE | FLAG_TWO_SIDED,
                    tint: Some(color.map(|c| py_round((c * strength).powf(1.0 / 2.2), 3))),
                    glow_uv: false,
                });
                for quad in corners {
                    rec.pos.extend(quad);
                    rec.uv0
                        .extend([[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]]);
                    rec.uv1.extend([[0.5, 0.5]; 4]);
                }
            }
        }
    }

    fn highway_sun_direction(&self) -> Result<Option<[f64; 3]>, String> {
        let owner = self.ex.res.package("map13_stage03")?;
        for (offset, entry) in owner.exports.iter().enumerate() {
            if owner.class_of(entry) == "DominantDirectionalLight" {
                let r = rotation(&owner.read_object(offset as i32 + 1)?.0);
                let (pitch, yaw) = (
                    r[0] * std::f64::consts::PI / 32768.0,
                    r[1] * std::f64::consts::PI / 32768.0,
                );
                return Ok(Some([
                    -(pitch.cos() * yaw.cos()),
                    -(pitch.cos() * yaw.sin()),
                    -pitch.sin(),
                ]));
            }
        }
        Ok(None)
    }

    fn highway_sun_texture(&mut self) -> i32 {
        if let Some(id) = self.ex.id("highway_sun") {
            return id;
        }
        let mut levels = Vec::new();
        let mut size = 256usize;
        let mut count = 0;
        while size >= 4 {
            let centre: Vec<f32> = (0..size)
                .map(|i| (i as f32 + 0.5) - (size as f64 / 2.0) as f32)
                .collect();
            let half = (size as f64 / 2.0) as f32;
            for y in 0..size {
                for x in 0..size {
                    let d = centre[x].hypot(centre[y]) / half;
                    let edge = ((((1.0 / SUN_GLOW + 0.03) as f32) - d) / 0.06).clamp(0.0, 1.0);
                    let core = edge * edge * (3.0 - 2.0 * edge);
                    let b = ((1.0 - d) / ((1.0 - 1.0 / SUN_GLOW) as f32)).clamp(0.0, 1.0);
                    let bloom = b * b * 0.7;
                    let alpha = core + (1.0 - core) * bloom;
                    let weight = core / alpha.max(1e-6);
                    for c in 0..3 {
                        let v = SUN_COLOR[c] * weight as f64
                            + SUN_GLOW_COLOR[c] * (1.0 - weight) as f64;
                        levels.push(v.round_ties_even() as u8);
                    }
                    levels.push((alpha * 255.0 + 0.5) as u8);
                }
            }
            count += 1;
            size /= 2;
        }
        self.ex
            .add_texture("highway_sun", FMT_RGBA8, 256, 256, levels, count)
    }

    /// add_highway_sun / add_sky_sun: a camera-facing sun quad just inside the sunset dome.
    pub(super) fn add_highway_sun(
        &mut self,
        pos: &mut Vec<[f32; 3]>,
        uv0: &mut Vec<[f32; 2]>,
        uv1: &mut Vec<[f64; 2]>,
        tris: &[[i64; 3]],
        sections: &mut Vec<Section>,
    ) -> Result<(), String> {
        let Some(sun) = self.highway_sun_direction()? else {
            return Ok(());
        };
        let eye = SUN_EYE;
        let mut best: Option<f64> = None;
        for t in tris {
            let c = t.map(|v| pos[v as usize].map(|x| x as f64));
            let e1: [f64; 3] = std::array::from_fn(|k| c[1][k] - c[0][k]);
            let e2: [f64; 3] = std::array::from_fn(|k| c[2][k] - c[0][k]);
            let pvec = cross(sun, e2);
            let det = dot_fma(e1, pvec);
            let valid = det.abs() > 1e-9;
            let inv = if valid { 1.0 / det } else { 0.0 };
            let tvec: [f64; 3] = std::array::from_fn(|k| eye[k] - c[0][k]);
            let a = dot_fma(tvec, pvec) * inv;
            let qvec = cross(tvec, e1);
            let b = ((qvec[0] * sun[0] + qvec[1] * sun[1]) + qvec[2] * sun[2]) * inv;
            let dist = dot_fma(e2, qvec) * inv;
            if valid && a >= 0.0 && b >= 0.0 && a + b <= 1.0 && dist > 0.0 {
                best = Some(best.map_or(dist, |m: f64| m.min(dist)));
            }
        }
        let Some(hit) = best else {
            return Ok(());
        };
        let distance = hit * 0.98;
        let mut side = cross(sun, [0.0, 0.0, 1.0]);
        let len = ((side[0] * side[0] + side[1] * side[1]) + side[2] * side[2]).sqrt();
        side = side.map(|v| v / len);
        let up = cross(side, sun);
        let half =
            (SUN_RADIUS_DEGREES * SUN_GLOW * (std::f64::consts::PI / 180.0)).tan() * distance;
        let centre: [f64; 3] = std::array::from_fn(|k| eye[k] + sun[k] * distance);
        let corner = |s: f64, u: f64| -> [f32; 3] {
            std::array::from_fn(|k| (centre[k] + (s * side[k] + u * up[k]) * half) as f32)
        };
        let first = pos.len() as i64;
        let texture = self.highway_sun_texture();
        sections.push(Section {
            tris: vec![[first, first + 1, first + 2], [first, first + 2, first + 3]],
            diffuse: texture,
            flags: FLAG_ALPHA | FLAG_TWO_SIDED,
            tint: Some([1.0; 3]),
            glow_uv: false,
        });
        pos.extend([
            corner(-1.0, 1.0),
            corner(1.0, 1.0),
            corner(1.0, -1.0),
            corner(-1.0, -1.0),
        ]);
        uv0.extend([[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]]);
        uv1.extend([[0.5, 0.5]; 4]);
        self.highway_sun_baked = true;
        Ok(())
    }

    /// bake_highway_roof_specular: keep the baked highlight only on upward-facing triangles.
    pub(super) fn bake_highway_roof_specular(&mut self, records: &mut [Record]) {
        let mut masks: Vec<(i32, Image)> = Vec::new();
        let mut matte: HashMap<i32, i32> = HashMap::new();
        for rec in records.iter_mut() {
            let count = rec.sections.len();
            for si in 0..count {
                let texture_id = rec.sections[si].diffuse;
                let Some(bakes) = self.ex.highway_specular_bakes.get(&texture_id) else {
                    continue;
                };
                let (width, height) = (
                    self.ex.textures[texture_id as usize].width as usize,
                    self.ex.textures[texture_id as usize].height as usize,
                );
                let roof: Vec<bool> = rec.sections[si]
                    .tris
                    .iter()
                    .map(|t| {
                        let p = t.map(|v| rec.pos[v as usize]);
                        let n = cross32(
                            std::array::from_fn(|k| p[1][k] - p[0][k]),
                            std::array::from_fn(|k| p[2][k] - p[0][k]),
                        );
                        let len = ((n[0] * n[0] + n[1] * n[1]) + n[2] * n[2]).sqrt().max(1e-6);
                        n[2].abs() / len >= 0.6
                    })
                    .collect();
                if !roof.iter().all(|&r| r) {
                    if let std::collections::hash_map::Entry::Vacant(slot) = matte.entry(texture_id)
                    {
                        let mut data = Vec::new();
                        for (w, h, base, _) in bakes {
                            let rgb: Vec<f32> = base
                                .iter()
                                .flat_map(|l| l.map(|c| c.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32)))
                                .collect();
                            data.extend(self.ex.encode_dxt1(&rgb, *w, *h));
                        }
                        let record = &self.ex.textures[texture_id as usize];
                        let (format, mips) = (record.format, record.mips);
                        slot.insert(self.ex.add_texture(
                            &format!("highway_matte {texture_id}"),
                            format,
                            width as u32,
                            height as u32,
                            data,
                            mips,
                        ));
                    }
                    let matte_id = matte[&texture_id];
                    if !roof.iter().any(|&r| r) {
                        rec.sections[si].diffuse = matte_id;
                        continue;
                    }
                    let tris = std::mem::take(&mut rec.sections[si].tris);
                    let (up, side): (Vec<_>, Vec<_>) =
                        tris.iter().zip(&roof).partition(|(_, &r)| r);
                    let section = &rec.sections[si];
                    let copy = Section {
                        tris: side.into_iter().map(|(t, _)| *t).collect(),
                        diffuse: matte_id,
                        flags: section.flags,
                        tint: section.tint,
                        glow_uv: section.glow_uv,
                    };
                    rec.sections[si].tris = up.into_iter().map(|(t, _)| *t).collect();
                    rec.sections.push(copy);
                }
                let slot = match masks.iter().position(|(id, _)| *id == texture_id) {
                    Some(i) => i,
                    None => {
                        masks.push((texture_id, Image::new(width, height, 1)));
                        masks.len() - 1
                    }
                };
                for t in &rec.sections[si].tris {
                    let pts: Vec<(i32, i32)> = t
                        .iter()
                        .map(|&v| {
                            let u = rec.uv0[v as usize];
                            (
                                (u[0] as f64 * width as f64 - 0.5) as i32,
                                (u[1] as f64 * height as f64 - 0.5) as i32,
                            )
                        })
                        .collect();
                    polygon_fill(&mut masks[slot].1, &pts, &[255]);
                }
            }
        }
        for (texture_id, mask) in masks {
            let bakes = &self.ex.highway_specular_bakes[&texture_id];
            let mut data = Vec::new();
            for (w, h, base, highlight) in bakes {
                let coverage = mask.resize(*w, *h, Filter::Box);
                let rgb: Vec<f64> = (0..w * h)
                    .flat_map(|i| {
                        let cover = (coverage.data[i] as f32 / 255.0) as f64;
                        (0..3).map(move |c| {
                            (base[i][c] as f64 + highlight[i][c] * cover)
                                .clamp(0.0, 1.0)
                                .powf(1.0 / 2.2)
                        })
                    })
                    .collect();
                data.extend(self.ex.encode_dxt1(&rgb, *w, *h));
            }
            self.ex.textures[texture_id as usize].data = data;
        }
        self.ex.highway_specular_bakes.clear();
    }

    fn highway_fog(&self, package: &str) -> Result<Option<(f64, f64, f64)>, String> {
        let owner = self.ex.res.package(package)?;
        for (offset, entry) in owner.exports.iter().enumerate() {
            if owner.class_of(entry) == "ExponentialHeightFogComponent" {
                let props = owner.read_object(offset as i32 + 1)?.0;
                return Ok(Some((
                    props.number("FogHeight").unwrap_or(0.0),
                    props.number("FogDensity").unwrap_or(0.02),
                    props.number("FogHeightFalloff").unwrap_or(0.2),
                )));
            }
        }
        Ok(None)
    }

    fn highway_haze_texture(
        &mut self,
        diffuse: i32,
        haze: f64,
        color: [f64; 3],
        tint: [f64; 3],
        masked: bool,
    ) -> Result<i32, String> {
        let key = format!("highway_haze {diffuse} {haze} {color:?} {tint:?} {masked}");
        if let Some(id) = self.ex.id(&key) {
            return Ok(id);
        }
        let record = &self.ex.textures[diffuse as usize];
        let (format, width, height) =
            (record.format, record.width as usize, record.height as usize);
        let pixels = match format {
            FMT_RGBA8 => record.data[..width * height * 4].to_vec(),
            FMT_DXT1 => decode_dxt(&record.data, width, height, "PF_DXT1"),
            FMT_DXT5 => decode_dxt(&record.data, width, height, "PF_DXT5"),
            _ => return Ok(-1),
        };
        let mut image = Image::from_rgba(width, height, pixels);
        let limit = self.ex.texture_limit(HAZE_TEXTURE_MAX as u32) as usize;
        if width.max(height) > limit {
            let (x, y) = thumbnail_size(width, height, limit);
            image = image.resize(x, y, Filter::Lanczos);
        }
        let (out_w, out_h) = (image.width, image.height);
        let fog = color.map(|c| srgb32((c as f32) / 255.0));
        let tint32 = tint.map(|c| (c as f32).powf(2.2));
        let keep = (1.0 - haze) as f32;
        let amount = haze as f32;
        let data: Vec<u8> = image
            .data
            .chunks_exact(4)
            .flat_map(|p| {
                let mut out = [0u8; 4];
                for c in 0..3 {
                    let linear = srgb32(p[c] as f32 / 255.0) * tint32[c] * keep + fog[c] * amount;
                    out[c] = (linear.clamp(0.0, 1.0).powf((1.0 / 2.2) as f32) * 255.0 + 0.5) as u8;
                }
                out[3] = ((p[3] as f32 / 255.0) * 255.0 + 0.5) as u8;
                out
            })
            .collect();
        let mut image = Image::from_rgba(out_w, out_h, data);
        let mut levels = Vec::new();
        let mut count = 0;
        loop {
            let level: Vec<f32> = image.data.iter().map(|&c| c as f32 / 255.0).collect();
            if masked {
                levels.extend(self.ex.encode_dxt5(&level, image.width, image.height));
            } else {
                let rgb: Vec<f32> = level
                    .chunks_exact(4)
                    .flat_map(|p| [p[0], p[1], p[2]])
                    .collect();
                levels.extend(self.ex.encode_dxt1(&rgb, image.width, image.height));
            }
            count += 1;
            if image.width.min(image.height) <= 4 {
                break;
            }
            image = image.resize(image.width / 2, image.height / 2, Filter::Box);
        }
        Ok(self.ex.add_texture(
            &key,
            if masked { FMT_DXT5 } else { FMT_DXT1 },
            out_w as u32,
            out_h as u32,
            levels,
            count,
        ))
    }

    /// bake_highway_haze: distant scenery fades toward the region's haze colour.
    pub(super) fn bake_highway_haze(&mut self, records: &mut [Record]) -> Result<(), String> {
        let fogs = [
            ("storm", self.highway_fog("map13_stage01")?),
            ("sunset", self.highway_fog("map13_stage03")?),
        ];
        for rec in records.iter_mut() {
            let n = rec.pos.len();
            let mut sum = [0.0f32; 3];
            for p in &rec.pos {
                for c in 0..3 {
                    sum[c] += p[c];
                }
            }
            let center = sum.map(|s| s / n as f32);
            let region = rec.region.clone().unwrap_or_else(|| {
                (if center[1] < 33048.0 {
                    "storm"
                } else if center[1] < 51128.0 {
                    "tunnel"
                } else {
                    "sunset"
                })
                .to_owned()
            });
            let Some((color, limit)) = haze_spec(&region) else {
                continue;
            };
            if center[0] < 1800.0 {
                continue;
            }
            let Some(&(_, Some((fog_height, density, falloff)))) =
                fogs.iter().find(|(r, _)| *r == region)
            else {
                continue;
            };
            let distance = (center[0] + 2400.0) as f64;
            let exponent = (-falloff * 0.001 * (576.0 - fog_height)).clamp(-30.0, 30.0);
            let d = density * 0.001 * 2f64.powf(exponent);
            let raw = limit.min(1.0 - (-d * distance.max(0.0)).exp());
            let haze = (raw * 10.0).round_ties_even() / 10.0;
            if haze == 0.0 {
                continue;
            }
            for si in 0..rec.sections.len() {
                let (diffuse, flags) = (rec.sections[si].diffuse, rec.sections[si].flags);
                if diffuse < 0
                    || self.ex.gradient_ids.contains(&diffuse)
                    || self.ex.highway_sky_ids.contains(&diffuse)
                    || flags & (FLAG_ALPHA | FLAG_SKY) != 0
                {
                    continue;
                }
                if flags & FLAG_ADDITIVE != 0 {
                    let tint = rec.sections[si].tint.unwrap_or([1.0; 3]);
                    rec.sections[si].tint = Some(tint.map(|v| v * (1.0 - 0.5 * haze)));
                    continue;
                }
                let tint = if let Some(t) = rec.sections[si].tint {
                    t
                } else if rec.lightmap >= 0 {
                    let mut used: Vec<i64> =
                        rec.sections[si].tris.iter().flatten().copied().collect();
                    used.sort_unstable();
                    used.dedup();
                    let uvs: Vec<[f64; 2]> = used.iter().map(|&v| rec.uv1[v as usize]).collect();
                    let lit = rec
                        .sun_lit
                        .as_ref()
                        .map(|l| used.iter().map(|&v| l[v as usize]).collect());
                    self.average_light(rec.lightmap, &uvs, rec.tint, lit)
                } else {
                    [1.0; 3]
                };
                let hazed = self.highway_haze_texture(
                    diffuse,
                    haze,
                    color,
                    tint,
                    flags & FLAG_MASKED != 0,
                )?;
                if hazed < 0 {
                    continue;
                }
                rec.sections[si].diffuse = hazed;
                rec.sections[si].tint = Some([1.0; 3]);
            }
        }
        Ok(())
    }

    /// The Highway sidecar files written next to level.bin.
    pub(super) fn highway_files(&self) -> Result<Vec<(&'static str, Vec<u8>)>, String> {
        let mut files = vec![("motion.bin", self.highway_motion_file()?)];
        files.push(("vehicle.bin", self.highway_vehicle_file()?));
        let (demo, ride, cutscene, support) = self.highway_demo_files()?;
        files.extend([
            ("demo.bin", demo),
            ("ride.bin", ride),
            ("cutscene.bin", cutscene),
            ("support.bin", support),
        ]);
        Ok(files)
    }

    fn mover_by_name(&self, name: &str) -> Result<&Mover, String> {
        self.movers
            .iter()
            .find(|(n, _)| n == name)
            .map(|(_, m)| m)
            .ok_or_else(|| format!("missing mover {name}"))
    }

    fn highway_motion_file(&self) -> Result<Vec<u8>, String> {
        let persistent = self.ex.res.package(HIGHWAY)?;
        let mut transitions = Vec::new();
        for (offset, entry) in persistent.exports.iter().enumerate() {
            let index = offset as i32 + 1;
            if persistent.class_of(entry) != "SeqEvent_HostPlayerTouch"
                || !persistent.full_path(index).contains(".SubSeq_AreaChange.")
            {
                continue;
            }
            let actor = object_value(&persistent.read_object(index)?.0, "Originator");
            let props = persistent.read_object(actor)?.0;
            let cylinder = persistent
                .read_object(object_value(&props, "CollisionComponent"))?
                .0;
            transitions
                .push(location(&props)?[1] - cylinder.number("CollisionRadius").unwrap_or(40.0));
        }
        transitions.sort_by(|a, b| a.total_cmp(b));
        transitions.dedup();
        if transitions.len() != 2 {
            return Err("expected two Highway area transitions".into());
        }
        let range = |stem: &str| match stem {
            "map13_stage01" => Some((-1e9, transitions[0])),
            "map13_stage02" => Some((transitions[0], transitions[1])),
            "map13_stage03" => Some((transitions[1], 1e9)),
            _ => None,
        };
        let limit = |v: Option<String>| match v.as_deref() {
            Some("SMM_LeftLimit") => 1,
            Some("SMM_TopLimit") => 2,
            Some("SMM_BottomLimit") => 3,
            _ => 0i32,
        };
        let mut movers: Vec<&Mover> = self.movers.iter().map(|(_, m)| m).collect();
        movers.sort_by_key(|m| m.index);
        let mut out = b"MN9H".to_vec();
        u32s_le(&mut out, &[5, movers.len() as u32]);
        for mover in movers {
            let (pkg, class, props) = &self
                .highway_motion
                .iter()
                .find(|(n, _)| *n == mover.name)
                .ok_or_else(|| format!("mover {} without motion", mover.name))?
                .1;
            let stem = Self::stem_lower(pkg);
            let link = object_value(props, "LinkScrollMesh");
            let linked = self
                .movers
                .iter()
                .find(|(n, _)| *n == format!("{stem}:{link}"))
                .map(|(_, m)| m.index);
            let floating = class == "MN9FloatingMesh";
            let move_value = fixed_value(props, "MoveValue").unwrap_or(vec![0.0; 3]);
            let mut parameters = vec![move_value[0], move_value[1], move_value[2]];
            for (key, default) in [
                ("CheckCameraOutRange", 0.0),
                ("MeshSize", 0.0),
                ("LowPosition", 40.0),
                ("DownStrength", 5.0),
                ("UpStrength", 12.0),
                ("Resistance", 5000.0),
                ("BumpVelocityStrength", 25.0),
                ("MinBumpSpeed", 600.0),
                ("MaxBumpSpeed", 1900.0),
            ] {
                parameters.push(props.number(key).unwrap_or(default));
            }
            let area = if floating {
                (-1e9, 1e9)
            } else {
                range(&stem).unwrap_or((-1e9, 1e9))
            };
            let enabled = floating
                || truthy(props, "bMoveFlag")
                || (linked.is_some() && range(&stem).is_some());
            let kind = if class.starts_with("InterpActor") && stem == "map13_hiw09" {
                2
            } else {
                i32::from(floating)
            };
            out.extend(padded(&mover.name, 32));
            for v in [
                kind,
                i32::from(enabled),
                limit(string_value(props, "CheckLimit")),
                linked.unwrap_or(-1),
            ] {
                out.extend_from_slice(&v.to_le_bytes());
            }
            f32s_le(&mut out, &parameters);
            f32s_le(&mut out, &[area.0, area.1]);
        }
        let find = |class: &str, path: &str| -> Result<i32, String> {
            (1..=persistent.exports.len() as i32)
                .find(|&i| {
                    persistent.class_of(persistent.export(i)) == class
                        && persistent.full_path(i).contains(path)
                })
                .ok_or_else(|| format!("no {class} in {path}"))
        };
        let event = find("SeqEvent_HostPlayerTouch", ".SubSeq_ForcedScroll.")?;
        let actor = object_value(&persistent.read_object(event)?.0, "Originator");
        let trigger = persistent.read_object(actor)?.0;
        let cylinder = persistent
            .read_object(object_value(&trigger, "CollisionComponent"))?
            .0;
        let [_, position, height] = location(&trigger)?;
        let radius = cylinder
            .number("CollisionRadius")
            .ok_or("trigger without radius")?;
        let half_height = cylinder
            .number("CollisionHeight")
            .ok_or("trigger without height")?;
        let lookup = |name: &str| {
            persistent
                .lookup(&format!("{PERSISTENT_LEVEL}.{name}"))
                .ok_or_else(|| format!("missing {name}"))
        };
        let camera = persistent.read_object(lookup("DynamicTriggerVolume_0")?)?.0;
        let (center, extent) = self
            .ex
            .brush_box(&persistent, &camera)?
            .ok_or("camera volume without brush")?;
        let movement = persistent
            .read_object(find("InterpTrackMove", ".SubSeq_ForcedScroll.")?)?
            .0;
        let keys = points(&persistent, &movement, "PosTrack")?;
        if keys.len() != 2 {
            return Err("forced scroll needs two keys".into());
        }
        let events = persistent
            .read_object(find("InterpTrackEvent", ".SubSeq_ForcedScroll.")?)?
            .0;
        let mut times: HashMap<String, f64> = HashMap::new();
        for key in links_of(&persistent, events.raw("EventTrack")) {
            times.insert(
                string_value(&key, "EventName").unwrap_or_default(),
                key.number("Time").unwrap_or(0.0),
            );
        }
        let out_y = |k: &Props| fixed_value(k, "OutVal").map_or(0.0, |v| v[1]);
        f32s_le(
            &mut out,
            &[
                position - radius,
                height - half_height,
                position + radius,
                height + half_height,
                center[1] - extent[1],
                center[2] - extent[2],
                center[1] + extent[1],
                center[2] + extent[2],
                keys[1].number("InVal").unwrap_or(0.0),
                out_y(&keys[1]) - out_y(&keys[0]),
                times["Bs04Start"],
                times["Bs07Start"],
            ],
        );
        for (volume, note) in [
            ("MN9PlayerOnlyVolume_0", "Note_2"),
            ("MN9PlayerOnlyVolume_1", "Note_19"),
        ] {
            let props = persistent.read_object(lookup(volume)?)?.0;
            let target = location(&persistent.read_object(lookup(note)?)?.0)?;
            let (center, extent) = self
                .ex
                .brush_box(&persistent, &props)?
                .ok_or("volume without brush")?;
            let origin = fixed_value(&props, "Location").unwrap_or(vec![0.0; 3]);
            let placed: [f64; 3] = std::array::from_fn(|k| center[k] + target[k] - origin[k]);
            f32s_le(
                &mut out,
                &[
                    placed[1] - extent[1],
                    placed[2] - extent[2],
                    placed[1] + extent[1],
                    placed[2] + extent[2],
                ],
            );
        }
        u32s_le(&mut out, &[self.highway_shakes.len() as u32]);
        let stem = Self::stem_lower(&persistent);
        for shake in &self.highway_shakes {
            let mover = self.mover_by_name(&format!("{stem}:{}", shake.actor))?;
            out.extend(padded(&mover.name, 32));
            out.extend_from_slice(&i32::from(shake.hidden).to_le_bytes());
            f32s_le(&mut out, &[shake.start, shake.end]);
            u32s_le(&mut out, &[shake.keys.len() as u32]);
            for key in &shake.keys {
                f32s_le(&mut out, key);
            }
        }
        Ok(out)
    }

    fn highway_vehicle_file(&self) -> Result<Vec<u8>, String> {
        let pkg = self.ex.res.package(HIGHWAY)?;
        let stem = Self::stem_lower(&pkg);
        let mut starts: Vec<(i32, u32)> = Vec::new();
        let mut attachments: HashMap<i32, i32> = HashMap::new();
        for (offset, entry) in pkg.exports.iter().enumerate() {
            let index = offset as i32 + 1;
            let class = pkg.class_of(entry);
            if class == "SeqEvent_RemoteEvent" {
                let props = pkg.read_object(index)?.0;
                let event = string_value(&props, "EventName").unwrap_or_default();
                if event != "Gm34_Car_Move" && event != "Gm_Car_ForcedScrollArea_Start" {
                    continue;
                }
                let mut pending = vec![index];
                let mut seen = HashSet::new();
                while let Some(op) = pending.pop() {
                    if op <= 0 || !seen.insert(op) {
                        continue;
                    }
                    if pkg.class_of(pkg.export(op)) == "SeqAct_Interp" {
                        let forced = u32::from(event == "Gm_Car_ForcedScrollArea_Start");
                        match starts.iter_mut().find(|(o, _)| *o == op) {
                            Some(slot) => slot.1 = forced,
                            None => starts.push((op, forced)),
                        }
                        continue;
                    }
                    for link in links_of(&pkg, pkg.read_object(op)?.0.raw("OutputLinks")) {
                        for target in links_of(&pkg, link.raw("Links")) {
                            pending.push(object_value(&target, "LinkedOp"));
                        }
                    }
                }
            }
            if class == "SeqAct_MergeLocationAxis"
                && pkg.full_path(index).contains(".SubSeq_Gm34_Car_Move.")
            {
                let props = pkg.read_object(index)?.0;
                let links = variable_links(&pkg, &props);
                let origin =
                    object_value(&pkg.read_object(links["Actor Origin"][0])?.0, "ObjValue");
                let target =
                    object_value(&pkg.read_object(links["Actor Result"][0])?.0, "ObjValue");
                attachments.insert(origin, target);
            }
        }
        starts.sort_by_key(|s| s.0);
        let mut tracks = Vec::new();
        for (op, forced) in starts {
            if !pkg.full_path(op).contains(".SubSeq_Gm34_Car_Move.") {
                continue;
            }
            let links = variable_links(&pkg, &pkg.read_object(op)?.0);
            let actor = object_value(&pkg.read_object(links["GmCar"][0])?.0, "ObjValue");
            let data = pkg.read_object(links["Data"][0])?.0;
            let groups = int_array(data.raw("InterpGroups").unwrap_or(&[]));
            if groups.len() != 1 {
                return Err("vehicle interp needs one group".into());
            }
            let group = pkg.read_object(groups[0])?.0;
            let moves: Vec<i32> = int_array(group.raw("InterpTracks").unwrap_or(&[]))
                .into_iter()
                .filter(|&t| pkg.class_of(pkg.export(t)) == "InterpTrackMove")
                .collect();
            if moves.len() != 1 {
                return Err("vehicle group needs one move track".into());
            }
            let keys = points(&pkg, &pkg.read_object(moves[0])?.0, "PosTrack")?;
            let deck = *attachments
                .get(&actor)
                .ok_or("vehicle without roof attachment")?;
            tracks.push((
                deck,
                forced,
                data.number("InterpLength").unwrap_or(0.0),
                keys,
            ));
        }
        if tracks.len() != 7 || tracks.iter().map(|t| t.1).sum::<u32>() != 3 {
            return Err("expected 7 Gm34 car curves, 3 forced".into());
        }
        let mut out = b"MN9V".to_vec();
        u32s_le(&mut out, &[1, tracks.len() as u32]);
        for (deck, forced, duration, keys) in tracks {
            let name = format!("{stem}:{deck}");
            self.mover_by_name(&name)?;
            out.extend(padded("", 32));
            out.extend(padded(&name, 32));
            u32s_le(&mut out, &[forced]);
            f32s_le(&mut out, &[duration]);
            u32s_le(&mut out, &[keys.len() as u32]);
            for key in &keys {
                out.extend(curve_key(key)?);
            }
        }
        Ok(out)
    }

    /// highway_demo_file: demo.bin (Brandish car-cut scenes) plus ride.bin, cutscene.bin and support.bin.
    #[allow(clippy::type_complexity)]
    fn highway_demo_files(&self) -> Result<(Vec<u8>, Vec<u8>, Vec<u8>, Vec<u8>), String> {
        let pkg = self.ex.res.package(HIGHWAY)?;
        let stem = Self::stem_lower(&pkg);
        let mut named: HashMap<String, i32> = HashMap::new();
        for (offset, entry) in pkg.exports.iter().enumerate() {
            if pkg.class_of(entry) == "SeqVar_Object" {
                let props = pkg.read_object(offset as i32 + 1)?.0;
                named.insert(
                    string_value(&props, "VarName").unwrap_or_default(),
                    object_value(&props, "ObjValue"),
                );
            }
        }
        let var_name = |index: i32| -> Result<String, String> {
            Ok(string_value(&pkg.read_object(index)?.0, "FindVarName").unwrap_or_default())
        };
        let named_actor = |name: &str| {
            named
                .get(name)
                .copied()
                .ok_or_else(|| format!("no Kismet variable {name}"))
        };
        let interps: Vec<i32> = (1..=pkg.exports.len() as i32)
            .filter(|&i| {
                pkg.class_of(pkg.export(i)) == "SeqAct_Interp"
                    && pkg.full_path(i).contains(".SubSeq_Bs07CarCutDemo.")
            })
            .collect();
        let mut scenes: HashMap<
            usize,
            (
                Props,
                f64,
                String,
                Vec<Props>,
                Vec<Props>,
                Vec<Props>,
                Vec<(f64, u32)>,
            ),
        > = HashMap::new();
        let mut rides = Vec::new();
        for &index in &interps {
            let links = variable_links(&pkg, &pkg.read_object(index)?.0);
            let Some(bs07) = links.get("Bs07") else {
                continue;
            };
            let name = var_name(bs07[0])?;
            let number: usize = name
                .split('_')
                .next()
                .and_then(|s| s.parse::<usize>().ok())
                .ok_or("bad Bs07 variable")?
                - 1;
            let data = pkg.read_object(links["Data"][0])?.0;
            let groups = int_array(data.raw("InterpGroups").unwrap_or(&[]));
            for &g in &groups {
                let group = pkg.read_object(g)?.0;
                let group_name = string_value(&group, "GroupName").unwrap_or_default();
                if !group_name.starts_with("RideCar_") {
                    continue;
                }
                let variable = var_name(links[&group_name][0])?;
                let actor_index = named_actor(&variable)?;
                let ride_name = format!("{stem}:{actor_index}");
                let ride_actor = pkg.read_object(actor_index)?.0;
                let tracks = int_array(group.raw("InterpTracks").unwrap_or(&[]));
                let movement = tracks
                    .iter()
                    .find(|&&t| pkg.class_of(pkg.export(t)) == "InterpTrackMove")
                    .ok_or("ride car without move track")?;
                let keys = points(&pkg, &pkg.read_object(*movement)?.0, "PosTrack")?;
                self.mover_by_name(&ride_name)?;
                rides.push((ride_name, number, rotation(&ride_actor), keys));
            }
            let mut group = None;
            for &g in &groups {
                let props = pkg.read_object(g)?.0;
                if string_value(&props, "GroupName").as_deref() == Some("Bs07") {
                    group = Some(props);
                    break;
                }
            }
            let group = group.ok_or("scene without Bs07 group")?;
            let tracks = class_tracks(&pkg, &group)?;
            let movement = track(&tracks, "InterpTrackMove")?;
            let position = points(&pkg, movement, "PosTrack")?;
            let turn = points(&pkg, movement, "EulerTrack")?;
            let animations = links_of(
                &pkg,
                track(&tracks, "InterpTrackAnimControl")?.raw("AnimSeqs"),
            );
            let events = links_of(&pkg, track(&tracks, "InterpTrackEvent")?.raw("EventTrack"));
            let end = events
                .iter()
                .find(|k| string_value(k, "EventName").as_deref() == Some("Bs07_End"))
                .map_or(data.number("InterpLength").unwrap_or(0.0), |k| {
                    k.number("Time").unwrap_or(0.0)
                });
            let mut visibility = vec![(0.0, u32::from(number == 0))];
            for event in &events {
                let name = string_value(event, "EventName").unwrap_or_default();
                let time = event.number("Time").unwrap_or(0.0);
                if name.starts_with("Bs07_UnHide") {
                    visibility.push((time, 1));
                } else if name.starts_with("Bs07_Hide") {
                    visibility.push((time, 0));
                } else if name == format!("SpAtk_{number}") {
                    visibility.push((time, 2));
                }
            }
            visibility.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
            let actor = pkg.read_object(named_actor(&name)?)?.0;
            let cut = format!("{stem}:{}", named_actor(&format!("Bs07BreakCar{number}"))?);
            self.mover_by_name(&cut)?;
            scenes.insert(
                number,
                (actor, end, cut, position, turn, animations, visibility),
            );
        }
        if (0..4).any(|n| !scenes.contains_key(&n)) {
            return Err("expected four Brandish car-cut scenes".into());
        }
        let mut demo = b"MN9D".to_vec();
        u32s_le(&mut demo, &[1, 4]);
        let mut start = 0.0f64;
        for number in 0..4 {
            let (actor, end, cut, position, turn, animations, events) = &scenes[&number];
            let l = location(actor)?;
            f32s_le(&mut demo, &[start, *end, l[0], l[1], l[2]]);
            f32s_le(&mut demo, &angles(rotation(actor)));
            u32s_le(
                &mut demo,
                &[
                    position.len() as u32,
                    turn.len() as u32,
                    animations.len() as u32,
                    events.len() as u32,
                ],
            );
            demo.extend(padded(cut, 32));
            for key in position.iter().chain(turn) {
                demo.extend(curve_key(key)?);
            }
            for key in animations {
                demo.extend(anim_key(key)?);
            }
            for (time, kind) in events {
                f32s_le(&mut demo, &[*time]);
                u32s_le(&mut demo, &[*kind]);
            }
            start += end + if number == 2 { 0.7 } else { 0.2 };
        }
        if rides.len() != 6 {
            return Err(format!("expected 6 ride cars, found {}", rides.len()));
        }
        let mut ride = b"MN9R".to_vec();
        u32s_le(&mut ride, &[1, rides.len() as u32]);
        for (name, scene, r, keys) in &rides {
            if r[0] != 0.0 || r[2] != 0.0 {
                return Err("ride car with pitch/roll".into());
            }
            ride.extend(padded(name, 32));
            u32s_le(&mut ride, &[*scene as u32, keys.len() as u32]);
            f32s_le(&mut ride, &[r[1] * (2.0 * std::f64::consts::PI / 65536.0)]);
            for key in keys {
                ride.extend(curve_key(key)?);
            }
        }
        let models = [
            "Gm34_Model03_01",
            "Gm34_Model03_02",
            "Gm34_Model02_01",
            "Gm34_Model02_02",
        ];
        let mut cuts = Vec::new();
        for &index in &interps {
            let links = variable_links(&pkg, &pkg.read_object(index)?.0);
            if !links.contains_key("CarParts_Front") {
                continue;
            }
            let data = pkg.read_object(links["Data"][0])?.0;
            let mut groups: Vec<(String, Props)> = Vec::new();
            for g in int_array(data.raw("InterpGroups").unwrap_or(&[])) {
                let props = pkg.read_object(g)?.0;
                let name = string_value(&props, "GroupName").unwrap_or_default();
                match groups.iter_mut().find(|(n, _)| *n == name) {
                    Some(slot) => slot.1 = props,
                    None => groups.push((name, props)),
                }
            }
            let mut destroy = None;
            let mut explode = [-1.0f64, -1.0];
            for (_, group) in &groups {
                for t in int_array(group.raw("InterpTracks").unwrap_or(&[])) {
                    if pkg.class_of(pkg.export(t)) != "InterpTrackEvent" {
                        continue;
                    }
                    for event in links_of(&pkg, pkg.read_object(t)?.0.raw("EventTrack")) {
                        let time = event.number("Time").unwrap_or(0.0);
                        match string_value(&event, "EventName").as_deref() {
                            Some("BaseCarDestroy") => destroy = Some(time),
                            Some("NearCarExplode") => explode[0] = time,
                            Some("FarCarExplode") => explode[1] = time,
                            _ => {}
                        }
                    }
                }
            }
            let destroy = destroy.ok_or("car cut without BaseCarDestroy")?;
            for binding in ["CarParts_Front", "CarParts_Back"] {
                let name = var_name(links[binding][0])?;
                let number: usize = name["Bs07BreakCar".len()..]
                    .chars()
                    .next()
                    .and_then(|c| c.to_digit(10))
                    .ok_or("bad car part variable")? as usize;
                let actor = pkg.read_object(named_actor(&name)?)?.0;
                let component = pkg
                    .read_object(object_value(&actor, "SkeletalMeshComponent"))?
                    .0;
                let (mp, mi) = self
                    .ex
                    .resolve_some(&pkg, object_value(&component, "SkeletalMesh"))?;
                let asset = models
                    .iter()
                    .position(|m| *m == mp.object_name(mi))
                    .ok_or("unknown split-car mesh")?;
                let deck = self
                    .mover_by_name(&format!(
                        "{stem}:{}",
                        named_actor(&format!("Bs07BreakCar{number}"))?
                    ))?
                    .location;
                let l = location(&actor)?;
                let offset = [0.0, l[1] - deck[1], l[2] - deck[2]];
                let group = &groups
                    .iter()
                    .find(|(n, _)| n == binding)
                    .ok_or("car part without group")?
                    .1;
                let mut animations = None;
                for t in int_array(group.raw("InterpTracks").unwrap_or(&[])) {
                    if pkg.class_of(pkg.export(t)) == "InterpTrackAnimControl" {
                        animations = Some(links_of(&pkg, pkg.read_object(t)?.0.raw("AnimSeqs")));
                        break;
                    }
                }
                let animations = animations.ok_or("car part without animation")?;
                let begin = scenes[&number]
                    .6
                    .iter()
                    .find(|(_, k)| *k == 2)
                    .ok_or("scene without special attack")?
                    .0
                    + 0.01;
                if animations.len() != 2 {
                    return Err("car part needs two animations".into());
                }
                cuts.push((
                    number,
                    asset,
                    begin,
                    data.number("InterpLength").unwrap_or(0.0),
                    destroy,
                    offset,
                    angles(rotation(&actor)),
                    animations,
                    explode,
                ));
            }
        }
        if cuts.len() != 8 {
            return Err(format!("expected 8 car-cut tracks, found {}", cuts.len()));
        }
        let mut cutscene = b"MN9K".to_vec();
        u32s_le(&mut cutscene, &[2, cuts.len() as u32]);
        for (scene, asset, begin, duration, destroy, offset, turn, animations, explode) in &cuts {
            u32s_le(&mut cutscene, &[*scene as u32, *asset as u32]);
            f32s_le(&mut cutscene, &[*begin, *duration, *destroy]);
            f32s_le(&mut cutscene, offset);
            f32s_le(&mut cutscene, turn);
            u32s_le(&mut cutscene, &[animations.len() as u32]);
            for key in animations {
                cutscene.extend(anim_key(key)?);
            }
            f32s_le(&mut cutscene, explode);
        }
        let by_path = |path: &str| {
            pkg.lookup(&format!("{PERSISTENT_LEVEL}.{path}"))
                .ok_or_else(|| format!("missing {path}"))
        };
        let trigger = pkg.read_object(by_path("Trigger_5")?)?.0;
        let collision = pkg
            .read_object(object_value(&trigger, "CollisionComponent"))?
            .0;
        let [_, trigger_y, trigger_z] = location(&trigger)?;
        let radius = collision
            .number("CollisionRadius")
            .ok_or("support trigger without radius")?;
        let height = collision
            .number("CollisionHeight")
            .ok_or("support trigger without height")?;
        let truck = format!("{stem}:{}", named_actor("Takurori")?);
        self.mover_by_name(&truck)?;
        let mut support = b"MN9U".to_vec();
        u32s_le(&mut support, &[1, 3]);
        f32s_le(
            &mut support,
            &[
                trigger_y - radius,
                trigger_z - height,
                trigger_y + radius,
                trigger_z + height,
            ],
        );
        support.extend(padded(&truck, 32));
        let help_point = |n: u32, interp: u32| {
            by_path(&format!(
                "Main_Sequence.SubSeq_Bs04HelpPoint_{n}.SeqAct_Interp_{interp}"
            ))
        };
        let (first, second) = (help_point(0, 6)?, help_point(1, 1)?);
        for (action, binding) in [(first, "Bs04"), (second, "Bs04"), (second, "Takurori")] {
            let links = variable_links(&pkg, &pkg.read_object(action)?.0);
            let data = pkg.read_object(links["Data"][0])?.0;
            let mut group = None;
            for g in int_array(data.raw("InterpGroups").unwrap_or(&[])) {
                let props = pkg.read_object(g)?.0;
                if string_value(&props, "GroupName").as_deref() == Some(binding) {
                    group = Some(props);
                    break;
                }
            }
            let group = group.ok_or("support action without group")?;
            let tracks = class_tracks(&pkg, &group)?;
            let movement = track(&tracks, "InterpTrackMove")?;
            let position = points(&pkg, movement, "PosTrack")?;
            let turn = points(&pkg, movement, "EulerTrack")?;
            let animations = if binding == "Bs04" {
                links_of(
                    &pkg,
                    track(&tracks, "InterpTrackAnimControl")?.raw("AnimSeqs"),
                )
            } else {
                Vec::new()
            };
            let variable = pkg.read_object(links[binding][0])?.0;
            let actor_ref = match string_value(&variable, "FindVarName") {
                Some(name) => named_actor(&name)?,
                None => object_value(&variable, "ObjValue"),
            };
            let actor = pkg.read_object(actor_ref)?.0;
            let l = location(&actor)?;
            f32s_le(
                &mut support,
                &[data.number("InterpLength").unwrap_or(0.0), l[0], l[1], l[2]],
            );
            f32s_le(&mut support, &angles(rotation(&actor)));
            u32s_le(
                &mut support,
                &[
                    position.len() as u32,
                    turn.len() as u32,
                    animations.len() as u32,
                ],
            );
            for key in position.iter().chain(&turn) {
                support.extend(curve_key(key)?);
            }
            for key in &animations {
                support.extend(anim_key(key)?);
            }
        }
        Ok((demo, ride, cutscene, support))
    }
}

/// Pillow Image.thumbnail target size (aspect preserved, rounded toward the closer aspect ratio).
fn thumbnail_size(width: usize, height: usize, limit: usize) -> (usize, usize) {
    let (mut x, mut y) = (limit as f64, limit as f64);
    let aspect = width as f64 / height as f64;
    if x / y >= aspect {
        let n = y * aspect;
        let candidates = [n.floor(), n.ceil()];
        let best = candidates
            .iter()
            .copied()
            .min_by(|a, b| (aspect - a / y).abs().total_cmp(&(aspect - b / y).abs()))
            .unwrap();
        x = best.max(1.0);
    } else {
        let n = x / aspect;
        let key = |m: f64| {
            if m == 0.0 {
                0.0
            } else {
                (aspect - x / m).abs()
            }
        };
        let candidates = [n.floor(), n.ceil()];
        let best = candidates
            .iter()
            .copied()
            .min_by(|a, b| key(*a).total_cmp(&key(*b)))
            .unwrap();
        y = best.max(1.0);
    }
    (x as usize, y as usize)
}

fn srgb32(x: f32) -> f32 {
    if x <= 0.04045 {
        x / 12.92
    } else {
        ((x + 0.055) / 1.055).powf(2.4)
    }
}
