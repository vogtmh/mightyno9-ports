//! Native story scenes as source scripts (scene.bin MN9E v3): the scene's Kismet graph compiled into ops, the
//! MN9DemoPawn DemoActionTbl of every cast member resolved to AnimTree clips, the CameraActors with their Matinee
//! tracks, the AnimNotify_PawnMaterialParam facial keys of each clip, the level props the script shows, hides or
//! destroys and a held picture's command steps. src/story_script.h runs them.

use std::collections::{BTreeSet, HashMap};
use std::f64::consts::TAU;
use std::rc::Rc;

use super::audio::{Alternatives, AudioExporter};
use super::character::{export_character, Options, Path, CHAR_EYE};
use super::exporter::{fixed_value, int_array, name_value, object_value, Exporter};
use super::{lab, level, message, Context};
use crate::ue3::package::{props_array, props_struct, Package, Props};
use crate::ue3::Value;

pub const CHAR_MOUTH: u32 = 1 << 30;

const ACTION_WAIT: u32 = 0;
const ACTION_ANIM_WAIT: u32 = 1;
const ACTION_WALK: u32 = 2;
const ACTION_REVERSAL: u32 = 3;

#[derive(Clone, Copy)]
#[repr(u32)]
enum Op {
    Nop = 0, Loaded, SeqEvent, Sequence, Finish, Command, OpenMessage, CloseMessage, Modify, CamInterp,
    Interp, Fade, Delay, Sound, Music, Destroy, Teleport, SetBool, CompareBool, SetInt, AddInt, CompareInt,
    InvokeEnd, FinishScene, RemoteEvent, Movie, ToggleHidden, Toggle, SetObject, Volume, PictureCommand,
}

/// Object ids in the script's object variables: cast slots 0..8, level props PROP_BASE + index, -1 none.
const PROP_BASE: i32 = 16;
const SOUND_CLASSES: [&str; 6] = ["BGM", "Ambient", "SystemSE", "ActionSE", "SystemVoice", "ActionVoice"];
/// Cast slots for further instances of a class (AfterEv01 has two MN9Pl02DemoPawns).
const EXTRA_SLOTS: [usize; 2] = [7, 8];

struct Cast {
    class: &'static str,
    /// The class holding its EDemoActionList, StateNameTbl and states (MN9Npc04Pawn only extends MN9Npc03Pawn).
    script: &'static str,
    prefix: &'static str,
    meshes: &'static [&'static str],
    sets: &'static [&'static str],
    trees: &'static [&'static str],
    slot: usize,
    height: f64,
    mirror: bool,
    own_package: bool,
}

const CAST: [Cast; 7] = [
    Cast { class: "MN9Npc01Pawn", script: "MN9Npc01Pawn", prefix: "Npc01", meshes: &["Npc01_Model.Mesh.Npc01_Body1"],
           sets: &["Npc01_Motion.Npc01_AnimSet"], trees: &["Npc01_Tree.Npc01_AnimTree"], slot: 0, height: 80.0, mirror: true, own_package: true },
    Cast { class: "MN9Npc03Pawn", script: "MN9Npc03Pawn", prefix: "Npc03", meshes: &["Npc03_Model.Mesh.Npc03_Body1"],
           sets: &["Npc03_Motion.Npc03_AnimSet"], trees: &["Npc03_Tree.Npc03_AnimTree"], slot: 1, height: 80.0, mirror: true, own_package: true },
    Cast { class: "MN9Npc04Pawn", script: "MN9Npc03Pawn", prefix: "Npc04", meshes: &["Npc04_Model.Mesh.Npc04_Body1"],
           sets: &["Npc03_Motion.Npc03_AnimSet"], trees: &["Npc04_Tree.Npc04_AnimTree", "Npc03_Tree.Npc03_AnimTree"],
           slot: 2, height: 80.0, mirror: false, own_package: true },
    Cast { class: "MN9Pl02DemoPawn", script: "MN9Pl02DemoPawn", prefix: "Pl02", meshes: &["Pl02_Model.Mesh.PL02_body01", "Pl02_Model.Mesh.PL02_LHand1", "Pl02_Model.Mesh.PL02_RHand1"],
           sets: &["Pl02_Motion.Pl02_AnimSet", "Pl02_Motion.Pl02Lab_AnimSet"], trees: &["Pl02_Tree.Pl02_DemoAnimTree"], slot: 3, height: 64.0, mirror: true, own_package: false },
    Cast { class: "MN9Spw09DemoPawn", script: "MN9Spw09DemoPawn", prefix: "Spw09", meshes: &["Spw09_Model.Mesh.Spw09_Body1", "Spw09_Model.Mesh.Spw09_LHand1", "Spw09_Model.Mesh.Spw09_RHand1"],
           sets: &["Pl01_Motion.Pl01_AnimSet", "Spw09_Motion.Spw09_AnimSet"], trees: &["Spw09_Tree.Spw09_DemoAnimTree"], slot: 4, height: 64.0, mirror: true, own_package: false },
    Cast { class: "MN9Npc02Pawn", script: "MN9Npc02Pawn", prefix: "Npc02", meshes: &["Npc02_Model.Mesh.Npc02_Body1"],
           sets: &["Npc02_Motion.Npc02_AnimSet"], trees: &["Npc02_Tree.Npc02_AnimTree"], slot: 5, height: 80.0, mirror: true, own_package: true },
    Cast { class: "MN9Npc05Pawn", script: "MN9Npc05Pawn", prefix: "Npc05", meshes: &["Npc05_Model.Mesh.Npc05_Body1"],
           sets: &["Npc05_Motion.Npc05_AnimSet"], trees: &["Npc05_Tree.Npc05_AnimTree"], slot: 6, height: 80.0, mirror: false, own_package: true },
];

/// Cast models and BGM files the scenes share: one file each, so data.pak stores them once.
#[derive(Default)]
pub struct Shared {
    /// Per CAST entry: the scene packages it appears in and the clips all of them play.
    clips: HashMap<usize, (Vec<String>, BTreeSet<String>)>,
    tracks: Vec<String>,
}

impl Shared {
    /// Adds the clips a scene plays on the cast member and returns the shared model file.
    pub fn add(&mut self, prefix: &str, persistent: &str, clips: impl IntoIterator<Item = String>) -> Result<String, String> {
        let k = CAST.iter().position(|c| c.prefix == prefix).ok_or_else(|| format!("unknown story cast {prefix}"))?;
        let (scenes, all) = self.clips.entry(k).or_default();
        if !scenes.iter().any(|s| s == persistent) { scenes.push(persistent.to_owned()); }
        all.extend(clips);
        Ok(format!("story/cast/{}.bin", prefix.to_ascii_lowercase()))
    }
}

/// Writes the shared cast models with the clips of every scene; returns their files.
pub fn write_casts(ctx: &Context, shared: &Shared) -> Result<Vec<String>, String> {
    let game = ctx.resolver.package("MN9Game")?;
    let mut files = Vec::new();
    for (k, cast) in CAST.iter().enumerate() {
        let Some((scenes, wanted)) = shared.clips.get(&k) else { continue; };
        let mut chosen = None;
        for persistent in scenes {
            let scene = ctx.resolver.package(persistent)?;
            let source = if cast.own_package { scene.clone() } else { game.clone() };
            let mut clips = HashMap::new();
            for set in cast.sets {
                if !read_clips(&source, set, &mut clips)? { read_clips(&game, set, &mut clips)?; }
            }
            if wanted.iter().all(|clip| clips.contains_key(clip)) {
                chosen = Some((scene, source, clips));
                break;
            }
        }
        let (scene, source, clips) = chosen.ok_or_else(|| format!("{}: no scene package has every clip", cast.prefix))?;
        let model = cast.meshes[0].split('.').next().unwrap_or(cast.prefix);
        let facial = facial_materials(&[&scene, &game], model)?;
        let flags: Vec<(&str, u32)> = facial.iter().map(|(n, f, _)| (n.as_str(), *f)).collect();
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let sets: Vec<(Path, Vec<String>)> = cast.sets.iter()
            .map(|set| (Path::main(*set), wanted.iter().filter(|c| clips[*c].set == *set).cloned().collect::<Vec<_>>()))
            .filter(|(_, names)| !names.is_empty()).collect();
        let meshes: Vec<Path> = cast.meshes.iter().map(|m| Path::main(*m)).collect();
        let mut static_attachments = Vec::new();
        if cast.prefix == "Npc02" {
            // MN9Npc02Pawn.PostBeginPlay: StickMesh[0] / [1] (Npc02_Stick1) on the R_weapon / L_weapon sockets.
            for socket in ["R_weapon", "L_weapon"] {
                let (bone, transform) = super::enemies::socket(&ex, &meshes[0], scene.name(), socket)?;
                static_attachments.push(super::character::StaticAttachment {
                    mesh: Path::main("Npc02_Model.Mesh.Npc02_Stick1"), bone, transform, materials: Vec::new(), flags: 0 });
            }
        }
        let options = Options { material_flags: flags, static_attachments,
                                ..Options::default() };
        let bytes = export_character(&mut ex, &source, &meshes, &sets, &[], &options)?;
        let file = format!("story/cast/{}.bin", cast.prefix.to_ascii_lowercase());
        ctx.write(&file, &bytes)?;
        files.push(file);
    }
    Ok(files)
}

fn array(pkg: &Package, props: &Props, key: &str) -> Result<Vec<Props>, String> {
    props.raw(key).map_or(Ok(Vec::new()), |raw| props_array(&pkg.names, raw))
}

fn field(out: &mut Vec<u8>, text: &str, width: usize) -> Result<(), String> {
    if text.len() >= width || !text.is_ascii() { return Err(format!("story field does not fit: {text}")); }
    out.extend_from_slice(text.as_bytes());
    out.resize(out.len() + width - text.len(), 0);
    Ok(())
}

fn f32s(out: &mut Vec<u8>, values: &[f64]) {
    for value in values { out.extend_from_slice(&(*value as f32).to_le_bytes()); }
}

fn u32s(out: &mut Vec<u8>, values: &[u32]) {
    for value in values { out.extend_from_slice(&value.to_le_bytes()); }
}

fn i32s(out: &mut Vec<u8>, values: &[i32]) {
    for value in values { out.extend_from_slice(&value.to_le_bytes()); }
}

fn read_u32(data: &[u8], at: usize) -> u32 { u32::from_le_bytes(data[at..at + 4].try_into().unwrap()) }

fn read_i32(data: &[u8], at: usize) -> i32 { read_u32(data, at) as i32 }

/// UnrealScript bytecode facts about the demo pawn classes (MN9Game.upk).
struct Script {
    pkg: Rc<Package>,
}

impl Script {
    fn bytes(&self, path: &str) -> Option<&[u8]> {
        let index = self.pkg.lookup(path)?;
        let export = self.pkg.export(index);
        Some(&self.pkg.data[export.offset..export.offset + export.size])
    }

    fn name_index(&self, name: &str) -> Option<u32> {
        self.pkg.names.iter().position(|n| n == name).map(|i| i as u32)
    }

    /// The struct's parent (a State's super state).
    fn super_of(&self, path: &str) -> Option<String> {
        let index = self.pkg.lookup(path)?;
        let at = self.pkg.export(index).offset + 4 + 8 + 4;
        let parent = read_i32(&self.pkg.data, at);
        (parent != 0).then(|| self.pkg.full_path(parent))
    }

    fn enum_names(&self, path: &str) -> Result<Vec<String>, String> {
        let index = self.pkg.lookup(path).ok_or_else(|| format!("missing enum {path}"))?;
        let mut at = self.pkg.export(index).offset + 4 + 8 + 4;
        let count = read_u32(&self.pkg.data, at) as usize;
        at += 4;
        let mut out = Vec::new();
        for k in 0..count {
            let packed = u64::from_le_bytes(self.pkg.data[at + 8 * k..at + 8 * k + 8].try_into().unwrap());
            out.push(self.pkg.fname(packed));
        }
        Ok(out)
    }

    /// ChangeAnimActionState(<const>) arguments in call order.
    fn actions(&self, code: &[u8]) -> Vec<u32> {
        let Some(name) = self.name_index("ChangeAnimActionState") else { return Vec::new(); };
        let mut out = Vec::new();
        for at in 0..code.len().saturating_sub(10) {
            if code[at] != 0x1b || read_u32(code, at + 1) != name || read_u32(code, at + 5) != 0 { continue; }
            let token = code[at + 9];
            out.push(match token {
                0x24 | 0x2c => code[at + 10] as u32,
                0x25 => 0,
                0x26 => 1,
                0x1d => read_u32(code, at + 10),
                _ => continue,
            });
        }
        out
    }

    /// The instance variable assigned by `Let <target> = <instance var>` in the code.
    fn assigned(&self, code: &[u8], target: i32) -> Option<i32> {
        let tail = target.to_le_bytes();
        (0..code.len().saturating_sub(11)).find_map(|at| {
            (code[at] == 0x0f && code[at + 1] == 0x01 && code[at + 2..at + 6] == tail && code[at + 6] == 0x01)
                .then(|| read_i32(code, at + 7))
        })
    }

    /// FinishAnim(<instance var>) targets in order.
    fn finish_anims(&self, code: &[u8]) -> Vec<i32> {
        (0..code.len().saturating_sub(7))
            .filter(|&at| code[at] == 0x61 && code[at + 1] == 0x05 && code[at + 2] == 0x01)
            .map(|at| read_i32(code, at + 3)).collect()
    }

    /// The node name PostInitAnimTree finds for an AnimNodeSequence variable ('Node_Talk').
    fn node_name(&self, class: &str, variable: i32) -> Option<String> {
        let code = self.bytes(&format!("{class}.PostInitAnimTree"))?;
        let tail = variable.to_le_bytes();
        let start = (0..code.len().saturating_sub(6))
            .find(|&at| code[at] == 0x0f && code[at + 1] == 0x01 && code[at + 2..at + 6] == tail)?;
        let at = (start + 6..code.len().saturating_sub(9)).find(|&at| code[at] == 0x21)?;
        Some(self.pkg.fname(u64::from_le_bytes(code[at + 1..at + 9].try_into().unwrap())))
    }
}

struct Seg { clip: String, rate: f64, looping: bool }

struct Node { kind: String, props: Props }

/// One actor's AnimTree: AnimActionState children as clip flows, and named sequence nodes.
struct Tree {
    actions: Vec<Vec<Seg>>,
    named: HashMap<String, Seg>,
    blend: f64,
}

fn sequence_seg(node: &Node) -> Option<Seg> {
    let clip = name_value(&node.props, "AnimSeqName")?;
    let looping = matches!(node.props.get("bLooping"), Some(Value::Bool(true)));
    Some(Seg { clip, rate: node.props.number("Rate").unwrap_or(1.0), looping })
}

fn read_tree(pkg: &Rc<Package>, path: &str) -> Result<Tree, String> {
    let prefix = format!("{path}.");
    let mut nodes: HashMap<i32, Node> = HashMap::new();
    let mut actions_node = None;
    for (offset, export) in pkg.exports.iter().enumerate() {
        let index = offset as i32 + 1;
        if !pkg.full_path(index).starts_with(&prefix) { continue; }
        let kind = pkg.class_of(export).to_owned();
        let props = pkg.read_object(index)?.0;
        if kind == "AnimNodeBlendByProperty" && name_value(&props, "PropertyName").as_deref() == Some("AnimActionState") {
            actions_node = Some(index);
        }
        nodes.insert(index, Node { kind, props });
    }
    let actions_index = actions_node.ok_or_else(|| format!("{path}: no AnimActionState node"))?;
    let root = &nodes[&actions_index];
    let children = |props: &Props| -> Result<Vec<i32>, String> {
        Ok(array(pkg, props, "Children")?.iter().map(|child| object_value(child, "Anim")).collect())
    };
    let mut actions = Vec::new();
    for child in children(&root.props)? {
        let mut segs = Vec::new();
        if let Some(node) = nodes.get(&child) {
            if node.kind.contains("BlendByFlow") {
                for part in children(&node.props)? {
                    if let Some(seg) = nodes.get(&part).and_then(sequence_seg) { segs.push(seg); }
                }
            } else if let Some(seg) = sequence_seg(node) {
                segs.push(seg);
            }
        }
        actions.push(segs);
    }
    let mut named = HashMap::new();
    for node in nodes.values() {
        if let (Some(name), Some(seg)) = (name_value(&node.props, "NodeName"), sequence_seg(node)) {
            named.insert(name, seg);
        }
    }
    Ok(Tree { actions, named, blend: root.props.number("BlendTime").unwrap_or(0.1) })
}

struct ClipInfo { length: f64, facial: Vec<(f64, u32, f64)>, set: String }

fn read_clips(pkg: &Rc<Package>, set: &str, out: &mut HashMap<String, ClipInfo>) -> Result<bool, String> {
    let Some(index) = pkg.lookup(set) else { return Ok(false); };
    let props = pkg.read_object(index)?.0;
    for sequence in int_array(props.raw("Sequences").unwrap_or(&[])) {
        let sequence_props = pkg.read_object(sequence)?.0;
        let Some(name) = name_value(&sequence_props, "SequenceName") else { continue; };
        let mut facial = Vec::new();
        for notify in array(pkg, &sequence_props, "Notifies")? {
            let object = object_value(&notify, "Notify");
            if object <= 0 || pkg.class_of(pkg.export(object)) != "AnimNotify_PawnMaterialParam" { continue; }
            let time = notify.number("Time").unwrap_or(0.0);
            for parameter in array(pkg, &pkg.read_object(object)?.0, "ScalarParameterInterpArray")? {
                let kind = match name_value(&parameter, "ParameterName").map(|n| n.to_ascii_lowercase()).as_deref() {
                    Some("vanim_eye") => 0,
                    Some("vanim_mouth") => 1,
                    _ => continue,
                };
                facial.push((time, kind, parameter.number("ParameterValue").unwrap_or(0.0)));
            }
        }
        facial.sort_by(|a, b| a.0.total_cmp(&b.0));
        out.entry(name).or_insert(ClipInfo { length: sequence_props.number("SequenceLength").unwrap_or(0.0), facial,
                                             set: set.to_owned() });
    }
    Ok(true)
}

/// Eye (UVanim_switch 1) and mouth (2) materials of a model with their Vmove.
fn facial_materials(packages: &[&Rc<Package>], model: &str) -> Result<Vec<(String, u32, f64)>, String> {
    let prefix = format!("{model}.");
    let mut out: Vec<(String, u32, f64)> = Vec::new();
    for pkg in packages {
        for (offset, export) in pkg.exports.iter().enumerate() {
            let index = offset as i32 + 1;
            if !pkg.class_of(export).starts_with("MaterialInstance") || !pkg.full_path(index).starts_with(&prefix) { continue; }
            let props = pkg.read_object(index)?.0;
            let mut switch = 0.0;
            let mut vmove = 0.0;
            for parameter in array(pkg, &props, "ScalarParameterValues")? {
                match name_value(&parameter, "ParameterName").as_deref() {
                    Some("UVanim_switch") => switch = parameter.number("ParameterValue").unwrap_or(0.0),
                    Some("Vmove") => vmove = parameter.number("ParameterValue").unwrap_or(0.0),
                    _ => {}
                }
            }
            let flag = if switch == 1.0 { CHAR_EYE } else if switch == 2.0 { CHAR_MOUTH } else { continue; };
            let name = export.name.clone();
            if !out.iter().any(|(n, _, _)| *n == name) { out.push((name, flag, vmove)); }
        }
    }
    Ok(out)
}

struct Action {
    kind: u32,
    kismet: bool,
    time: f64,
    blend: f64,
    target: [f64; 3],
    absolute: bool,
    segs: (u32, u32),
    check: f64,
    segs2: (u32, u32),
    check2: f64,
    stay: (u32, u32),
}

#[derive(Default)]
struct Tables {
    actors: Vec<u8>,
    actions: Vec<u8>,
    action_count: u32,
    segs: Vec<u8>,
    seg_count: u32,
    facials: Vec<u8>,
    facial_count: u32,
}

impl Tables {
    fn add_segs(&mut self, segs: &[Seg], clips: &HashMap<String, ClipInfo>, used: &mut Vec<String>) -> Result<(u32, u32), String> {
        let first = self.seg_count;
        for seg in segs {
            if !clips.contains_key(&seg.clip) || seg.clip.len() >= 32 { continue; }
            field(&mut self.segs, &seg.clip, 32)?;
            f32s(&mut self.segs, &[seg.rate]);
            u32s(&mut self.segs, &[seg.looping as u32]);
            self.seg_count += 1;
            if !used.contains(&seg.clip) { used.push(seg.clip.clone()); }
        }
        Ok((first, self.seg_count - first))
    }

    fn add_action(&mut self, a: &Action) {
        u32s(&mut self.actions, &[a.kind, a.kismet as u32]);
        f32s(&mut self.actions, &[a.time, a.blend, a.target[0], a.target[1], a.target[2]]);
        u32s(&mut self.actions, &[a.absolute as u32, a.segs.0, a.segs.1]);
        f32s(&mut self.actions, &[a.check]);
        u32s(&mut self.actions, &[a.segs2.0, a.segs2.1]);
        f32s(&mut self.actions, &[a.check2]);
        u32s(&mut self.actions, &[a.stay.0, a.stay.1]);
        self.action_count += 1;
    }
}

/// How long FinishAnim waits on a named node: its clip, after the flow children that play before it.
fn check_time(tree: &Tree, action: usize, node: Option<&str>, clips: &HashMap<String, ClipInfo>) -> f64 {
    let length = |seg: &Seg| clips.get(&seg.clip).map_or(0.0, |c| c.length) / seg.rate.abs().max(1e-3);
    let Some(seg) = node.and_then(|n| tree.named.get(n)) else { return 0.0; };
    let flow = tree.actions.get(action).map_or(&[][..], |v| v.as_slice());
    match flow.iter().position(|s| s.clip == seg.clip) {
        Some(at) => flow[..=at].iter().map(length).sum(),
        None => length(seg),
    }
}

struct ActorOut { slot: usize, export: i32 }

#[allow(clippy::too_many_arguments)]
fn export_actor(scene: &Rc<Package>, game: &Rc<Package>, script: &Script, cast: &Cast, export: i32,
                persistent: &str, shared: &mut Shared, tables: &mut Tables) -> Result<String, String> {
    // Placed pawns only store what differs from their archetype (Npc0N_Archetype.*_StageClearDemo, cooked into the
    // scene): DemoActionTbl, bKismetNextFlag and DirLR often come from there.
    let mut chain = vec![export];
    while let Some(&last) = chain.last() {
        let archetype = scene.export(last).archetype;
        if archetype <= 0 || chain.contains(&archetype) { break; }
        chain.push(archetype);
    }
    let mut props = Props::default();
    for &index in chain.iter().rev() { props.0.extend(scene.read_object(index)?.0 .0); }
    let source = if cast.own_package { scene } else { game };
    let tree_path = cast.trees.iter().find(|t| source.lookup(t).is_some() || game.lookup(t).is_some())
        .ok_or_else(|| format!("{}: no AnimTree", cast.prefix))?;
    let tree = read_tree(if source.lookup(tree_path).is_some() { source } else { game }, tree_path)?;
    let mut clips = HashMap::new();
    for set in cast.sets {
        if !read_clips(source, set, &mut clips)? { read_clips(game, set, &mut clips)?; }
    }
    if clips.is_empty() { return Err(format!("{}: no clips", cast.prefix)); }
    let class = cast.script;
    let enum_names = script.enum_names(&format!("{class}.EDemoActionList"))?;
    let defaults = script.pkg.read_object(script.pkg.lookup(&format!("Default__{class}")).ok_or("missing class defaults")?)?.0;
    let table_raw = defaults.raw("StateNameTbl").ok_or_else(|| format!("{class}: no StateNameTbl"))?;
    let state_names: Vec<String> = (0..read_u32(table_raw, 0) as usize)
        .map(|k| script.pkg.fname(u64::from_le_bytes(table_raw[4 + 8 * k..12 + 8 * k].try_into().unwrap()))).collect();
    let check_variable = script.pkg.lookup("MN9DemoPawn.CheckAnimNodeSeq").ok_or("missing CheckAnimNodeSeq")?;
    let location = fixed_value(&props, "Location").ok_or("story actor without Location")?;
    let mut used: Vec<String> = Vec::new();
    let action_first = tables.action_count;
    let state_path = |state: &str| {
        let own = format!("{class}.{state}");
        if script.pkg.lookup(&own).is_some() { own } else { format!("MN9DemoPawn.{state}") }
    };
    let resolve = |value: usize, tables: &mut Tables, used: &mut Vec<String>| -> Result<(u32, f64, (u32, u32), f64, (u32, u32), f64), String> {
        let state = state_names.get(value).ok_or_else(|| format!("{class}: action {value} has no state"))?;
        let path = state_path(state);
        let begin = script.bytes(&format!("{path}.BeginState")).unwrap_or(&[]);
        let label = script.bytes(&path).unwrap_or(&[]);
        if state == "DemoReversal" {
            let order = script.actions(label);
            let waits = script.finish_anims(label);
            let (before, after) = (order.first().copied().unwrap_or(4) as usize, order.get(1).copied().unwrap_or(5) as usize);
            let name = |k: usize| waits.get(k).and_then(|v| script.node_name(class, *v));
            let segs = tables.add_segs(tree.actions.get(before).map_or(&[], |v| v), &clips, used)?;
            let check = check_time(&tree, before, name(0).as_deref(), &clips);
            let segs2 = tables.add_segs(tree.actions.get(after).map_or(&[], |v| v), &clips, used)?;
            let check2 = check_time(&tree, after, name(1).as_deref(), &clips);
            return Ok((ACTION_REVERSAL, 0.0, segs, check, segs2, check2));
        }
        let action = *script.actions(begin).first().ok_or_else(|| format!("{path}: no ChangeAnimActionState"))? as usize;
        let segs = tables.add_segs(tree.actions.get(action).map_or(&[], |v| v), &clips, used)?;
        if state == "DemoWalk" { return Ok((ACTION_WALK, 0.0, segs, 0.0, (0, 0), 0.0)); }
        let parent = script.super_of(&path).unwrap_or_default();
        if parent.ends_with(".DemoWaitState") { return Ok((ACTION_WAIT, 0.0, segs, 0.0, (0, 0), 0.0)); }
        if parent.ends_with(".DemoAnimWaitState") {
            let node = script.assigned(begin, check_variable).and_then(|v| script.node_name(class, v));
            let check = check_time(&tree, action, node.as_deref(), &clips);
            return Ok((ACTION_ANIM_WAIT, 0.0, segs, check, (0, 0), 0.0));
        }
        Err(format!("{path}: unsupported demo state (super {parent})"))
    };
    let stay = resolve(0, tables, &mut used)?;
    for entry in array(scene, &props, "DemoActionTbl")? {
        let state = name_value(&entry, "StateNo").ok_or("demo action without StateNo")?;
        let value = enum_names.iter().position(|n| *n == state).ok_or_else(|| format!("unknown demo state {state}"))?;
        let (kind, _, segs, check, segs2, check2) = resolve(value, tables, &mut used)?;
        let target_actor = object_value(&entry, "TargetActor");
        let (target, absolute) = if target_actor > 0 {
            let t = fixed_value(&scene.read_object(target_actor)?.0, "Location").ok_or("walk target without Location")?;
            ([t[0], t[1], t[2]], true)
        } else {
            let t = fixed_value(&entry, "TargetLocation").unwrap_or(vec![0.0; 3]);
            ([t[0], t[1], t[2]], false)
        };
        let blend = if matches!(entry.get("bChangeAnimBlendTime"), Some(Value::Bool(true))) {
            entry.number("AnimBlendTime").unwrap_or(tree.blend)
        } else { tree.blend };
        tables.add_action(&Action {
            kind, kismet: matches!(entry.get("bKismetEnable"), Some(Value::Bool(true))),
            time: entry.number("Time").unwrap_or(0.0), blend, target, absolute,
            segs, check, segs2, check2, stay: if kind == ACTION_REVERSAL { stay.2 } else { (0, 0) },
        });
    }
    let action_count = tables.action_count - action_first;
    if action_count == 0 {
        tables.add_action(&Action { kind: ACTION_WAIT, kismet: true, time: 0.0, blend: tree.blend, target: [0.0; 3],
                                    absolute: false, segs: stay.2, check: 0.0, segs2: (0, 0), check2: 0.0, stay: (0, 0) });
    }
    let model = cast.meshes[0].split('.').next().unwrap_or(cast.prefix);
    let facial = facial_materials(&[scene, game], model)?;
    let vmove = |flag: u32| facial.iter().find(|(_, f, _)| *f == flag).map_or(0.0, |(_, _, v)| *v);
    let facial_first = tables.facial_count;
    for clip in &used {
        for (time, kind, value) in &clips[clip].facial {
            field(&mut tables.facials, clip, 32)?;
            f32s(&mut tables.facials, &[*time]);
            u32s(&mut tables.facials, &[*kind]);
            f32s(&mut tables.facials, &[*value]);
            u32s(&mut tables.facials, &[0]);
            tables.facial_count += 1;
        }
    }
    let file = shared.add(cast.prefix, persistent, used)?;
    let rotation = fixed_value(&props, "Rotation").unwrap_or(vec![0.0; 3]);
    let right = !matches!(props.get("DirLR"), Some(Value::Bool(false)));
    let flagged = matches!(props.get("bKismetNextFlag"), Some(Value::Bool(true)));
    u32s(&mut tables.actors, &[1, cast.mirror as u32 | (right as u32) << 1 | (flagged as u32) << 2]);
    f32s(&mut tables.actors, &[location[0], location[1], location[2] - cast.height - 2.0,
                               (rotation[1] - 16384.0) * TAU / 65536.0, props.number("DrawScale").unwrap_or(1.0),
                               cast.height + 2.0, vmove(CHAR_EYE), vmove(CHAR_MOUTH), tree.blend]);
    u32s(&mut tables.actors, &[action_first, tables.action_count - action_first, facial_first, tables.facial_count - facial_first]);
    Ok(file)
}

/// The last part of an enum value ("ECommand_FadeOut" -> "FadeOut").
fn enumeration(props: &Props, key: &str) -> String {
    name_value(props, key).unwrap_or_default().rsplit('_').next().unwrap_or("").to_owned()
}

/// A serialized TArray<FString>.
fn string_array(raw: Option<&[u8]>) -> Vec<String> {
    let Some(raw) = raw.filter(|r| r.len() >= 4) else { return Vec::new(); };
    let mut out = Vec::new();
    let mut at = 4;
    for _ in 0..read_u32(raw, 0) {
        if at + 4 > raw.len() { break; }
        let length = read_i32(raw, at);
        at += 4;
        if length >= 0 {
            let end = (at + length as usize).min(raw.len());
            out.push(String::from_utf8_lossy(&raw[at..end]).trim_end_matches('\0').to_owned());
            at = end;
        } else {
            let end = (at + 2 * length.unsigned_abs() as usize).min(raw.len());
            let units: Vec<u16> = raw[at..end].chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect();
            out.push(String::from_utf16_lossy(&units).trim_end_matches('\0').to_owned());
            at = end;
        }
    }
    out
}

/// A held MN9UIDemo picture's command chain from `command` (MN9UIDemo's RequestCommand), as timed steps:
/// 0 black fade (value target, duration), 1 visibility (value), 4 FS command (name).
fn picture_steps(pkg: &Package, archetype: i32, picture: usize, command: usize, out: &mut Vec<u8>, count: &mut u32)
                 -> Result<(u32, u32), String> {
    let props = pkg.read_object(archetype)?.0;
    let pictures = array(pkg, &props, "PictureDataArray")?;
    let commands = array(pkg, pictures.get(picture).ok_or("picture command: no such picture")?, "CommandDataArray")?;
    let mut steps: Vec<(f64, u32, f64, f64, String)> = Vec::new();
    let (mut time, mut index) = (0.0, command);
    for _ in 0..64 {
        let entry = commands.get(index).ok_or("picture command index out of range")?;
        let integers = int_array(entry.raw("ValueIntArray").unwrap_or(&[]));
        let scalars: Vec<f64> = int_array(entry.raw("ValueFloatArray").unwrap_or(&[])).iter()
            .map(|value| f32::from_bits(*value as u32) as f64).collect();
        let names = string_array(entry.raw("ValueStringArray"));
        let mut delay = 0.0;
        match enumeration(entry, "Command").as_str() {
            kind @ ("FadeIn" | "FadeOut") => {
                delay = scalars.first().copied().unwrap_or(0.0);
                steps.push((time, 0, if kind == "FadeOut" { 1.0 } else { 0.0 }, delay, String::new()));
                if let Some(name) = names.first() { steps.push((time, 4, 0.0, 0.0, name.clone())); }
                if let Some(name) = names.get(1) { steps.push((time + delay, 4, 0.0, 0.0, name.clone())); }
            }
            "SetVisible" => steps.push((time, 1, integers.first().copied().unwrap_or(1) as f64, 0.0, String::new())),
            _ => {}
        }
        let next = entry.number("NextIndex").unwrap_or(-1.0);
        let Some(following) = (next >= 0.0).then(|| commands.get(next as usize)).flatten() else { break; };
        if enumeration(following, "Timing") != "None" { break; }
        time += delay + following.number("WaitTime").unwrap_or(0.0);
        index = next as usize;
    }
    steps.sort_by(|a, b| a.0.total_cmp(&b.0));
    let first = *count;
    for (time, kind, value, duration, name) in steps {
        f32s(out, &[time]);
        u32s(out, &[kind]);
        f32s(out, &[value, duration]);
        field(out, &name, 32)?;
        *count += 1;
    }
    Ok((first, *count - first))
}

fn keys(pkg: &Package, raw: Option<&[u8]>, scalar: bool, out: &mut Vec<u8>, count: &mut u32) -> Result<(u32, u32), String> {
    let first = *count;
    let Some(raw) = raw else { return Ok((first, 0)); };
    let curve = props_struct(&pkg.names, raw)?;
    for point in array(pkg, &curve, "Points")? {
        f32s(out, &[point.number("InVal").unwrap_or(0.0)]);
        for member in ["OutVal", "ArriveTangent", "LeaveTangent"] {
            let v = if scalar { vec![point.number(member).unwrap_or(0.0), 0.0, 0.0] }
                    else { fixed_value(&point, member).unwrap_or(vec![0.0; 3]) };
            f32s(out, &v[..3]);
        }
        let mode = match name_value(&point, "InterpMode").as_deref() { Some("CIM_Constant") => 0u32, Some("CIM_Linear") => 1, _ => 2 };
        u32s(out, &[mode]);
        *count += 1;
    }
    Ok((first, *count - first))
}

/// Writes the scene; returns its shared files (cast models are written later by write_casts). `room`: an existing
/// room file to play in (AfterEv01: the native laboratory.bin) instead of exporting the scene's level.
pub fn export_scene(ctx: &Context, event: u32, persistent: &str, section: &str, room: Option<&str>, shared: &mut Shared)
                    -> Result<Vec<String>, String> {
    let pkg = ctx.resolver.package(persistent)?;
    let game = ctx.resolver.package("MN9Game")?;
    let script = Script { pkg: game.clone() };
    let root = format!("story/{event:02}");

    let mut tables = Tables::default();
    let mut models = vec![String::new(); 9];
    let mut actors: Vec<ActorOut> = Vec::new();
    let mut actor_bytes = vec![Vec::new(); 9];
    let mut extra_slots = EXTRA_SLOTS.iter();
    for cast in &CAST {
        let found: Vec<usize> = pkg.exports.iter().enumerate().filter(|(offset, entry)|
            pkg.class_of(entry) == cast.class && pkg.full_path(*offset as i32 + 1).contains("TheWorld.PersistentLevel."))
            .map(|(offset, _)| offset).collect();
        for (instance, offset) in found.into_iter().enumerate() {
            let slot = if instance == 0 { cast.slot } else {
                *extra_slots.next().ok_or_else(|| format!("{persistent}: too many story actors"))?
            };
            let mut own = Tables { action_count: tables.action_count, seg_count: tables.seg_count,
                                   facial_count: tables.facial_count, ..Tables::default() };
            models[slot] = export_actor(&pkg, &game, &script, cast, offset as i32 + 1, persistent, shared, &mut own)?;
            actor_bytes[slot] = own.actors;
            tables.actions.extend(own.actions);
            tables.segs.extend(own.segs);
            tables.facials.extend(own.facials);
            tables.action_count = own.action_count;
            tables.seg_count = own.seg_count;
            tables.facial_count = own.facial_count;
            actors.push(ActorOut { slot, export: offset as i32 + 1 });
        }
    }
    for bytes in &mut actor_bytes { if bytes.is_empty() { bytes.resize(60, 0); } }

    // Level props the script hides, shows, toggles or destroys: their Kismet variable name, kind (0 mesh, 1 emitter)
    // and whether they start hidden / off.
    let mut object_vars: Vec<(i32, Props)> = Vec::new();
    for (offset, entry) in pkg.exports.iter().enumerate() {
        if pkg.class_of(entry) == "SeqVar_Object" { object_vars.push((offset as i32 + 1, pkg.read_object(offset as i32 + 1)?.0)); }
    }
    let var_name = |p: &Props| name_value(p, "VarName").filter(|v| !v.is_empty() && v != "None");
    let mut props_out: Vec<(i32, String, u32, u32)> = Vec::new();
    for (offset, entry) in pkg.exports.iter().enumerate() {
        if !matches!(pkg.class_of(entry), "SeqAct_ToggleHidden" | "SeqAct_Toggle" | "SeqAct_Destroy") { continue; }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        for link in array(&pkg, &props, "VariableLinks")? {
            for variable in int_array(link.raw("LinkedVariables").unwrap_or(&[])) {
                if variable <= 0 { continue; }
                let object = if pkg.class_of(pkg.export(variable)) == "SeqVar_Named" {
                    let name = name_value(&pkg.read_object(variable)?.0, "FindVarName").unwrap_or_default();
                    object_vars.iter().find(|(_, p)| var_name(p).as_deref() == Some(name.as_str()))
                        .map_or(0, |(_, p)| object_value(p, "ObjValue"))
                } else {
                    object_vars.iter().find(|(i, _)| *i == variable).map_or(0, |(_, p)| object_value(p, "ObjValue"))
                };
                if object <= 0 || actors.iter().any(|a| a.export == object) || props_out.iter().any(|p| p.0 == object) { continue; }
                let kind = match pkg.class_of(pkg.export(object)) {
                    "InterpActor" | "StaticMeshActor" => 0,
                    "Emitter" => 1,
                    _ => continue,
                };
                let object_props = pkg.read_object(object)?.0;
                let name = object_vars.iter().filter(|(_, p)| object_value(p, "ObjValue") == object)
                    .find_map(|(_, p)| var_name(p)).unwrap_or_else(|| pkg.object_name(object).to_owned());
                let off = if kind == 1 {
                    let component = pkg.read_object(object_value(&object_props, "ParticleSystemComponent"))?.0;
                    matches!(component.get("bAutoActivate"), Some(Value::Bool(false)))
                } else { matches!(object_props.get("bHidden"), Some(Value::Bool(true))) };
                props_out.push((object, name, kind, off as u32));
            }
        }
    }
    let room = match room {
        Some(room) => room.to_owned(),
        None => {
            let room = format!("{root}/level.bin");
            let mut world = level::Level::new(ctx, level::Options { cell: 65536.0, grade: true, ..level::Options::default() });
            // Rooms streaming the lab get LabExporter's wall screens, decals and call feeds.
            world.lab = world.ex.level_packages(persistent)?.iter().any(|l| l.eq_ignore_ascii_case("Map_DemoLaboratory"));
            let stem = persistent.to_lowercase();
            world.story_movers = props_out.iter().filter(|p| p.2 == 0)
                .map(|p| (format!("{stem}:{}", pkg.object_name(p.0)), p.1.clone())).collect();
            world.story_emitters = props_out.iter().filter(|p| p.2 == 1)
                .map(|p| (pkg.object_name(p.0).to_owned(), p.1.clone())).collect();
            ctx.write(&room, &world.export(persistent)?)?;
            room
        }
    };
    let object_id = |object: i32| -> i32 {
        if let Some(actor) = actors.iter().find(|a| a.export == object) { return actor.slot as i32; }
        props_out.iter().position(|p| p.0 == object).map_or(-1, |p| PROP_BASE + p as i32)
    };

    // Messages: MSnnnn groups in export order, each with its first page.
    let mut audio = AudioExporter::new(ctx);
    let mut cues: Vec<(String, Alternatives)> = Vec::new();
    let mut pages = Vec::new();
    let mut groups: HashMap<u32, (u32, u32)> = HashMap::new();
    for offset in 0..pkg.exports.len() {
        let path = pkg.full_path(offset as i32 + 1);
        if !path.starts_with(&format!("{section}.MS")) || path.len() != section.len() + 7 { continue; }
        let group: u32 = path[section.len() + 3..].parse().map_err(|_| "invalid story message number")?;
        let first = pages.len();
        lab::add_pages(&mut audio, &pkg, group, &path, &mut cues, &mut pages)?;
        groups.insert(group, (first as u32, (pages.len() - first) as u32));
    }
    if pages.is_empty() || pages.len() > 128 { return Err(format!("invalid story page count {}", pages.len())); }

    // CameraActors.
    let mut cameras = Vec::new();
    let mut camera_index: HashMap<i32, u32> = HashMap::new();
    for (offset, entry) in pkg.exports.iter().enumerate() {
        if pkg.class_of(entry) != "CameraActor" { continue; }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        let p = fixed_value(&props, "Location").ok_or("story camera without Location")?;
        let r = fixed_value(&props, "Rotation").unwrap_or(vec![0.0; 3]);
        camera_index.insert(offset as i32 + 1, (cameras.len() / 32) as u32);
        f32s(&mut cameras, &[p[0], p[1], p[2], r[0] * TAU / 65536.0, r[1] * TAU / 65536.0, r[2] * TAU / 65536.0,
                             props.number("FOVAngle").unwrap_or(90.0)]);
        u32s(&mut cameras, &[0]);
    }
    // The SceneCapture2DActor feeding a call screen (AfterEv01's Seijiro, AfterEv06's Graham): one more camera whose
    // last word is 1 + (index of the screen prop + 1, 0 without one).
    let feed_prop = props_out.iter().position(|p| {
        p.2 == 0 && pkg.read_object(p.0).ok().is_some_and(|(props, _)| {
            let component = object_value(&props, "StaticMeshComponent");
            component > 0 && pkg.read_object(component).ok().is_some_and(|(c, _)| {
                int_array(c.raw("Materials").unwrap_or(&[])).iter()
                    .any(|&m| m != 0 && pkg.object_name(m).starts_with("M_Lab_ScreenUI00_Npc"))
            })
        })
    });
    for (offset, entry) in pkg.exports.iter().enumerate() {
        if pkg.class_of(entry) != "SceneCapture2DActor" { continue; }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        let capture = object_value(&props, "SceneCapture");
        if capture <= 0 { continue; }
        let component = pkg.read_object(capture)?.0;
        let p = fixed_value(&props, "Location").unwrap_or(vec![0.0; 3]);
        let r = fixed_value(&props, "Rotation").unwrap_or(vec![0.0; 3]);
        f32s(&mut cameras, &[p[0], p[1], p[2], r[0] * TAU / 65536.0, r[1] * TAU / 65536.0, r[2] * TAU / 65536.0,
                             component.number("FieldOfView").unwrap_or(80.0)]);
        u32s(&mut cameras, &[1 + feed_prop.map_or(0, |k| k as u32 + 1)]);
        break;
    }

    // Kismet: every sequence object becomes an op.
    let is_op = |class: &str| (class.starts_with("Seq") || class.starts_with("MN9Seq") || class.starts_with("GFx"))
        && !class.starts_with("SeqVar") && class != "SequenceFrame";
    let mut op_index: HashMap<i32, u16> = HashMap::new();
    let mut objects = Vec::new();
    let mut var_index: HashMap<i32, u32> = HashMap::new();
    let mut object_var: BTreeSet<i32> = BTreeSet::new();
    let mut vars = Vec::new();
    let mut named: HashMap<String, i32> = HashMap::new();
    for (offset, entry) in pkg.exports.iter().enumerate() {
        let index = offset as i32 + 1;
        let class = pkg.class_of(entry);
        if is_op(class) {
            op_index.insert(index, objects.len() as u16);
            objects.push(index);
        } else if matches!(class, "SeqVar_Bool" | "SeqVar_Int" | "SeqVar_Object") {
            let props = pkg.read_object(index)?.0;
            if let Some(name) = name_value(&props, "VarName") { named.entry(name).or_insert(index); }
            var_index.insert(index, vars.len() as u32);
            vars.push(match class {
                "SeqVar_Bool" => props.number("bValue").unwrap_or(0.0) as i32,
                "SeqVar_Int" => props.number("IntValue").unwrap_or(0.0) as i32,
                _ => object_id(object_value(&props, "ObjValue")),
            });
            if class == "SeqVar_Object" { object_var.insert(index); }
        }
    }
    if objects.len() > 1000 { return Err("story script too large".into()); }
    // Linked variables of a link description, named variables resolved.
    let linked = |props: &Props, desc: &str| -> Result<Vec<i32>, String> {
        let mut out = Vec::new();
        for link in array(&pkg, props, "VariableLinks")? {
            if !matches!(link.get("LinkDesc"), Some(Value::Str(text)) if text == desc) { continue; }
            for variable in int_array(link.raw("LinkedVariables").unwrap_or(&[])) {
                if variable <= 0 { continue; }
                let mut target = variable;
                if pkg.class_of(pkg.export(variable)) == "SeqVar_Named" {
                    let name = name_value(&pkg.read_object(variable)?.0, "FindVarName").unwrap_or_default();
                    match named.get(&name) { Some(found) => target = *found, None => continue }
                }
                out.push(target);
            }
        }
        Ok(out)
    };
    let object_of = |variable: i32| -> Result<i32, String> {
        if pkg.class_of(pkg.export(variable)) != "SeqVar_Object" { return Ok(0); }
        Ok(object_value(&pkg.read_object(variable)?.0, "ObjValue"))
    };
    let named_var = |variable: i32| -> Result<String, String> {
        Ok(name_value(&pkg.read_object(variable)?.0, "VarName").unwrap_or_default())
    };
    let group_of = |name: &str| -> Option<u32> {
        name.strip_prefix("MS").filter(|n| n.len() == 4).and_then(|n| n.parse().ok())
    };

    let mut interps = Vec::new();
    let mut interp_count = 0u32;
    let mut key_bytes = Vec::new();
    let mut key_count = 0u32;
    let mut music_cues: Vec<String> = Vec::new();
    let mut ops = Vec::new();
    let mut links = Vec::new();
    let mut link_count = 0u32;
    let mut targets: Vec<u32> = Vec::new();
    let mut steps = Vec::new();
    let mut step_count = 0u32;
    let mut remote_events: HashMap<String, Vec<u16>> = HashMap::new();
    // SelectEv01's PictureDemo02 (scene 10) is held over the room until RequestCommand fades it out.
    let mut held = 0;
    for (k, &index) in objects.iter().enumerate() {
        let class = pkg.class_of(pkg.export(index));
        if class == "SeqEvent_RemoteEvent" {
            let props = pkg.read_object(index)?.0;
            remote_events.entry(name_value(&props, "EventName").unwrap_or_default()).or_default().push(k as u16);
        }
        if class == "GFxAction_OpenMovieArchetype" {
            let archetype = object_value(&pkg.read_object(index)?.0, "MoviePlayerArchetype");
            if archetype > 0 && pkg.object_name(archetype).starts_with("UIDemo02") { held = archetype; }
        }
    }
    for &index in &objects {
        let class = pkg.class_of(pkg.export(index)).to_owned();
        let props = pkg.read_object(index)?.0;
        let mut op = Op::Nop;
        let (mut a, mut b, mut c, d) = (0i32, 0i32, 0i32, 0i32);
        let mut f = [0.0f64; 4];
        let mut name = String::new();
        let parent_op = || op_index.get(&object_value(&props, "ParentSequence")).map_or(-1, |o| *o as i32);
        let mut target_list: Vec<u32> = Vec::new();
        let targets_of = |desc: &str| -> Result<Vec<u32>, String> {
            Ok(linked(&props, desc)?.iter().filter(|v| object_var.contains(*v)).filter_map(|v| var_index.get(v).copied()).collect())
        };
        let var_of = |desc: &str| -> Result<i32, String> {
            Ok(linked(&props, desc)?.first().and_then(|v| var_index.get(v)).map_or(-1, |v| *v as i32))
        };
        let mut extra_links: Vec<(u16, u8)> = Vec::new();
        match class.as_str() {
            "SeqEvent_LevelLoaded" => op = Op::Loaded,
            "SeqEvent_SequenceActivated" => { op = Op::SeqEvent; a = parent_op(); }
            "Sequence" => op = Op::Sequence,
            "SeqAct_FinishSequence" => {
                op = Op::Finish;
                a = parent_op();
                let label = match props.get("OutputLabel") { Some(Value::Str(s)) => s.clone(), _ => "Out".into() };
                let parent = object_value(&props, "ParentSequence");
                b = -1;
                if parent > 0 {
                    for (k, output) in array(&pkg, &pkg.read_object(parent)?.0, "OutputLinks")?.iter().enumerate() {
                        if matches!(output.get("LinkDesc"), Some(Value::Str(s)) if *s == label) { b = k as i32; break; }
                    }
                }
            }
            "GFxEvent_FSCommand" => {
                op = Op::Command;
                let command = match props.get("FSCommand") { Some(Value::Str(s)) => s.clone(), _ => String::new() };
                c = 2;
                if command == "DemoFrameOutEnd" { c = 1; }
                if command.ends_with("End FadeOutEnd") { c = 3; }
                if let Some((movie, what)) = command.split_once(' ') {
                    if let Some(group) = group_of(movie) {
                        a = group as i32;
                        if what == "EndMessage" { c = 0; b = -1; }
                        else if let Some(page) = what.strip_prefix("EndPage").and_then(|p| p.parse::<i32>().ok()) { c = 0; b = page; }
                    } else if c == 2 && held > 0 && movie == pkg.object_name(held) && what.len() < 32 {
                        // The held picture's FadeInStart/FadeInEnd...: fired by its command steps.
                        c = 4;
                        name = what.to_owned();
                    }
                }
            }
            "GFxAction_OpenMovieArchetype" => {
                let archetype = object_value(&props, "MoviePlayerArchetype");
                if let Some(group) = (archetype != 0).then(|| group_of(pkg.object_name(archetype))).flatten() {
                    if groups.contains_key(&group) { op = Op::OpenMessage; a = group as i32; }
                } else if archetype != 0 && archetype == held {
                    op = Op::Movie;
                    c = 1;
                } else if archetype != 0 && ["Credit", "UIDemo"].iter().any(|p| pkg.object_name(archetype).starts_with(p)) {
                    // AfterEv08's PictureDemo03 + staff roll: the port plays them as scenes 11 and 30 beforehand.
                    op = Op::Movie;
                }
            }
            "GFxAction_CloseMovie" => {
                op = Op::CloseMessage;
                a = -1;
                for variable in linked(&props, "Movie Player")? {
                    if let Some(group) = group_of(&named_var(variable)?) { a = group as i32; }
                }
            }
            "GFxAction_Invoke" => {
                let method = name_value(&props, "MethodName").unwrap_or_default();
                let frame = linked(&props, "Movie Player")?.iter().any(|v| named_var(*v).map(|n| n == "DemoFrame").unwrap_or(false));
                if method == "End" && frame { op = Op::InvokeEnd; }
                if method == "RequestCommand" && held > 0 && !frame {
                    // MN9UIDemo.RequestCommand(2, picture, command): run that picture command chain.
                    let values: Vec<i32> = array(&pkg, &props, "Arguments")?.iter().map(|a| a.number("I").unwrap_or(0.0) as i32).collect();
                    if values.len() >= 3 && values[0] == 2 && values[1] >= 0 && values[2] >= 0 {
                        let (first, count) = picture_steps(&pkg, held, values[1] as usize, values[2] as usize, &mut steps, &mut step_count)?;
                        op = Op::PictureCommand;
                        a = first as i32;
                        b = count as i32;
                    }
                }
            }
            "SeqAct_ModifyProperty" => {
                op = Op::Modify;
                target_list = targets_of("Target")?;
                for property in array(&pkg, &props, "Properties")? {
                    match name_value(&property, "PropertyName").as_deref() {
                        Some("bKismetNextFlag") => b = 1,
                        Some("bChangeLR") => b = 2,
                        _ => {}
                    }
                }
            }
            "MN9SeqActCamInterpToCamActor" => {
                op = Op::CamInterp;
                a = -1;
                for variable in linked(&props, "TargetCameraActor")? {
                    if let Some(camera) = camera_index.get(&object_of(variable)?) { a = *camera as i32; }
                }
                f[0] = props.number("BlendTime").unwrap_or(0.0);
            }
            "SeqAct_Interp" => {
                op = Op::Interp;
                a = interp_count as i32;
                let data = linked(&props, "Data")?.first().copied().unwrap_or(0);
                if data > 0 {
                    let data_props = pkg.read_object(data)?.0;
                    let length = data_props.number("InterpLength").unwrap_or(5.0);
                    for group in int_array(data_props.raw("InterpGroups").unwrap_or(&[])) {
                        let group_props = pkg.read_object(group)?.0;
                        let group_name = name_value(&group_props, "GroupName").unwrap_or_default();
                        let Some(camera) = linked(&props, &group_name)?.iter()
                            .find_map(|v| object_of(*v).ok().and_then(|o| camera_index.get(&o).copied())) else { continue; };
                        let mut position = (0, 0);
                        let mut euler = (0, 0);
                        let mut fov = (0, 0);
                        let mut relative = 1u32;
                        for track in int_array(group_props.raw("InterpTracks").unwrap_or(&[])) {
                            let track_props = pkg.read_object(track)?.0;
                            match pkg.class_of(pkg.export(track)) {
                                "InterpTrackMove" => {
                                    position = keys(&pkg, track_props.raw("PosTrack"), false, &mut key_bytes, &mut key_count)?;
                                    euler = keys(&pkg, track_props.raw("EulerTrack"), false, &mut key_bytes, &mut key_count)?;
                                    relative = (name_value(&track_props, "MoveFrame").as_deref() != Some("IMF_World")) as u32;
                                }
                                "InterpTrackFloatProp" if name_value(&track_props, "PropertyName").as_deref() == Some("FOVAngle") => {
                                    fov = keys(&pkg, track_props.raw("FloatTrack"), true, &mut key_bytes, &mut key_count)?;
                                }
                                _ => {}
                            }
                        }
                        f32s(&mut interps, &[length, props.number("PlayRate").unwrap_or(1.0)]);
                        u32s(&mut interps, &[matches!(props.get("bLooping"), Some(Value::Bool(true))) as u32, camera, relative,
                                             position.0, position.1, euler.0, euler.1, fov.0, fov.1, 0]);
                        interp_count += 1;
                    }
                }
                b = interp_count as i32 - a;
            }
            "SeqAct_CameraFade" => {
                op = Op::Fade;
                f[0] = props.number("FadeOpacity").unwrap_or(1.0);
                f[1] = props.number("FadeTime").unwrap_or(1.0);
                c = matches!(props.get("bFadeAudio"), Some(Value::Bool(true))) as i32;
            }
            // MN9SoundClassManager.FadeVolume: one sound class (or all of them) to Volume over FadeTime.
            "SeqAct_FadeVolume" | "SeqAct_FadeMasterVolume" => {
                op = Op::Volume;
                a = if class == "SeqAct_FadeMasterVolume" { -1 } else {
                    let id = name_value(&props, "SoundClassID").unwrap_or_default();
                    SOUND_CLASSES.iter().position(|c| id.strip_prefix("ESoundClassID_") == Some(*c)).unwrap_or(0) as i32
                };
                f[0] = props.number("FadeTime").unwrap_or(0.5);
                f[1] = props.number("Volume").unwrap_or(0.0);
            }
            "SeqAct_Delay" => { op = Op::Delay; f[0] = props.number("Duration").unwrap_or(1.0); }
            "SeqAct_PlaySound" => {
                let sound = object_value(&props, "PlaySound");
                let path = pkg.full_path(sound);
                // Imported cues live in their own packages (Map04_Sound...); some are not shipped at all.
                let cue = if sound == 0 { None } else {
                    audio.cue(&[format!("{persistent}.{path}")]).or_else(|_| audio.cue(&[path.clone()]))
                        .or_else(|_| audio.cue(&[format!("MN9Game.{path}")])).ok()
                };
                if sound != 0 {
                    op = Op::Sound;
                }
                if let Some(cue) = cue {
                    name = format!("snd_{}", cues.len());
                    cues.push((name.clone(), cue));
                    f[0] = props.number("FadeInTime").unwrap_or(0.0);
                    f[1] = props.number("FadeOutTime").unwrap_or(0.0);
                    f[2] = props.number("VolumeMultiplier").unwrap_or(1.0);
                    // The cue's sound class, for FadeVolume.
                    let sound_class = ctx.resolver.resolve(&pkg, sound)?
                        .and_then(|(owner, cue)| owner.read_object(cue).ok())
                        .and_then(|(cue_props, _)| name_value(&cue_props, "SoundClass"));
                    c = sound_class.and_then(|n| SOUND_CLASSES.iter().position(|c| *c == n)).map_or(-1, |n| n as i32);
                }
            }
            "SeqAct_PlayMusicTrack" => {
                if let Some(raw) = props.raw("MusicTrack") {
                    let track = crate::ue3::package::read_props(&pkg.names, &mut crate::ue3::package::Reader::new(raw, 0), raw.len())?;
                    let sound = object_value(&track, "TheSoundCue");
                    if sound != 0 {
                        // story/music/<cue>.bin, one music entry named like story/30/music.bin's (the same bytes for the staff roll).
                        let track = pkg.object_name(sound).to_ascii_lowercase();
                        if !shared.tracks.contains(&track) {
                            let mut tracks = AudioExporter::new(ctx);
                            let music = tracks.music_entries("laboratory", &format!("{persistent}.{}", pkg.full_path(sound)))?;
                            ctx.write(&format!("story/music/{track}.bin"), &tracks.write(&[], &music, &[]))?;
                            shared.tracks.push(track.clone());
                        }
                        let at = music_cues.iter().position(|t| *t == track).unwrap_or_else(|| {
                            music_cues.push(track.clone());
                            music_cues.len() - 1
                        });
                        op = Op::Music;
                        a = at as i32;
                        name = track;
                    }
                }
            }
            "SeqAct_Destroy" => { op = Op::Destroy; target_list = targets_of("Target")?; }
            // Inputs: ToggleHidden 0 hide, 1 show, 2 toggle; Toggle (emitters) 0 on, 1 off, 2 toggle.
            "SeqAct_ToggleHidden" => { op = Op::ToggleHidden; target_list = targets_of("Target")?; }
            "SeqAct_Toggle" => { op = Op::Toggle; target_list = targets_of("Target")?; }
            "SeqAct_SetObject" => {
                op = Op::SetObject;
                target_list = targets_of("Target")?;
                b = targets_of("Value")?.first().map_or(-1, |v| *v as i32);
                c = object_id(object_value(&props, "DefaultValue"));
            }
            "SeqAct_Teleport" => {
                op = Op::Teleport;
                target_list = targets_of("Target")?;
                let destination = linked(&props, "Destination")?.first().copied().unwrap_or(0);
                let object = if destination > 0 { object_of(destination)? } else { 0 };
                if object <= 0 { op = Op::Nop; } else {
                    let p = fixed_value(&pkg.read_object(object)?.0, "Location").ok_or("teleport target without Location")?;
                    f[..3].copy_from_slice(&p[..3]);
                }
            }
            "SeqAct_SetBool" => {
                op = Op::SetBool;
                a = var_of("Target")?;
                b = match linked(&props, "Value")?.first().and_then(|v| var_index.get(v)) {
                    Some(v) => vars[*v as usize],
                    None => matches!(props.get("DefaultValue"), Some(Value::Bool(true))) as i32,
                };
            }
            "SeqCond_CompareBool" => { op = Op::CompareBool; a = var_of("Bool")?; }
            "SeqAct_SetInt" => { op = Op::SetInt; a = var_of("Target")?; b = var_of("Value")?; }
            "SeqAct_AddInt" => { op = Op::AddInt; a = var_of("A")?; b = var_of("B")?; c = var_of("IntResult")?; }
            "SeqCond_CompareInt" => { op = Op::CompareInt; a = var_of("A")?; b = var_of("B")?; }
            "SeqAct_ConsoleCommand" => op = Op::FinishScene,
            "SeqEvent_RemoteEvent" => op = Op::RemoteEvent,
            "SeqAct_ActivateRemoteEvent" => {
                let event = name_value(&props, "EventName").unwrap_or_default();
                for target in remote_events.get(&event).cloned().unwrap_or_default() { extra_links.push((target, 0)); }
            }
            // Other events (MN9SeqEventKismetSkip: the port's own skip) only fire from outside; inputs toggle them.
            event if event.starts_with("SeqEvent") || event.starts_with("MN9SeqEvent") => { op = Op::Command; c = 2; }
            _ => {}
        }
        let link_first = link_count;
        for (output_number, output) in array(&pkg, &props, "OutputLinks")?.iter().enumerate() {
            let delay = output.number("ActivateDelay").unwrap_or(0.0);
            // SeqCond_CompareInt: outputs become comparison codes 0 <=, 1 >, 2 ==, 3 <, 4 >=.
            let code = if matches!(op, Op::CompareInt) {
                match output.get("LinkDesc") {
                    Some(Value::Str(s)) => match s.as_str() { "A <= B" => 0, "A > B" => 1, "A == B" => 2, "A < B" => 3, "A >= B" => 4, _ => 255 },
                    _ => 255,
                }
            } else { output_number as u8 };
            for link in array(&pkg, output, "Links")? {
                let Some(target) = op_index.get(&object_value(&link, "LinkedOp")) else { continue; };
                links.extend_from_slice(&target.to_le_bytes());
                links.extend_from_slice(&[code, link.number("InputLinkIdx").unwrap_or(0.0) as u8]);
                f32s(&mut links, &[delay]);
                link_count += 1;
            }
        }
        for (target, input) in extra_links {
            links.extend_from_slice(&target.to_le_bytes());
            links.extend_from_slice(&[0, input]);
            f32s(&mut links, &[0.0]);
            link_count += 1;
        }
        u32s(&mut ops, &[op as u32]);
        i32s(&mut ops, &[a, b, c, d]);
        f32s(&mut ops, &f);
        field(&mut ops, &name, 32)?;
        u32s(&mut ops, &[link_first, link_count - link_first, targets.len() as u32, target_list.len() as u32]);
        targets.extend(target_list);
    }
    if music_cues.is_empty() || music_cues.len() > 4 { return Err(format!("story {event:02} has {} BGMs", music_cues.len())); }
    ctx.write(&format!("{root}/audio.bin"), &audio.write(&cues, &[], &[]))?;

    let mut out = b"MN9E".to_vec();
    u32s(&mut out, &[3]);
    field(&mut out, &room, 64)?;
    for model in &models { field(&mut out, model, 64)?; }
    u32s(&mut out, &[pages.len() as u32, tables.action_count, tables.seg_count, tables.facial_count,
                     (cameras.len() / 32) as u32, interp_count, key_count, vars.len() as u32, objects.len() as u32, link_count,
                     targets.len() as u32, props_out.len() as u32, step_count]);
    for bytes in &actor_bytes { out.extend_from_slice(bytes); }
    for (group, kind, number, name, text, cue) in &pages {
        u32s(&mut out, &[*group, *kind, *number]);
        out.extend(message::message_field(name, 64)?);
        out.extend(message::message_field(text, 512)?);
        field(&mut out, cue, 32)?;
    }
    out.extend(tables.actions);
    out.extend(tables.segs);
    out.extend(tables.facials);
    out.extend(cameras);
    out.extend(interps);
    out.extend(key_bytes);
    i32s(&mut out, &vars);
    out.extend(ops);
    out.extend(links);
    u32s(&mut out, &targets);
    for (_, name, kind, off) in &props_out {
        field(&mut out, name, 32)?;
        u32s(&mut out, &[*kind, *off]);
    }
    out.extend(steps);
    ctx.write(&format!("{root}/scene.bin"), &out)?;
    Ok(models.into_iter().filter(|m| !m.is_empty())
        .chain(music_cues.iter().map(|t| format!("story/music/{t}.bin"))).collect())
}
