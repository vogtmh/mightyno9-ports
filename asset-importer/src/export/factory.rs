//! The Robot Factory (Map14_Factory) -> stages/factory/factory.bin (MN9Y): its gimmicks (src/factory.h), and the
//! crate kinds and door models they draw with.
//!
//! v1: u32 switch count; per MN9Gm42Pawn (by y, then z): f32 y z of its CollisionCylinder centre, u32 SetType
//! (Gm42_OnePush 0, Gm42_TimeOut 1), f32 TimeSwitchOff. u32 door count; per MN9Gm53Pawn (by y): f32 x y z, u32 model
//! (Gm53_01 0, Gm53_02 1), i32 switch (Gimmicks.SwitchDoor_*: the switch whose On output opens it). u32 net count;
//! per MN9Gm37Manager (by y): i32 switch (Gimmicks.LaserWire_*: On stops it), u32 part count, per part
//! (MN9Gm37ParentFactory) f32 y z, f32 y z of its ChildPart. u32 generator count; per
//! Gimmicks.ContainerGenerator_*: u32 kind (Gm26 iron crate 0, Zk24 1), f32 y z of the spawn Note, u32 Boot Num
//! Limit, f32 Boot Duration, f32 y0 z0 y1 z1 of the TriggerVolume whose touch runs it.
//! v2 appends Bs19Event_Begin.Bs19Battle's waves: u32 wave count; per Wave_N u32 count, per booted enemy an
//! enemies.bin v2 record (char kind[8], f32 x y z of the spawn Note, i32 facing, u32 flags, f32 p0 p1).
//! v3 appends Demo_3.BattleEvent's generate patterns in "Select Generate Pattern" (SeqAct_Switch) link order: u32
//! count, per pattern u32 count and its Generator_N's booted enemies as above.

use std::collections::HashMap;
use std::rc::Rc;

use super::character::{export_character, Options, Path};
use super::exporter::{fixed_value, int_array, name_value, object_value, Exporter};
use super::Context;
use crate::ue3::assets::StaticMesh;
use crate::ue3::package::{props_array, Package, Props};

pub const PERSISTENT: &str = "Map14_Factory_Persistent00";
const LEVEL: &str = "TheWorld.PersistentLevel";
const GIMMICKS: &str = "TheWorld.PersistentLevel.Main_Sequence.Gimmicks";
const BS19_BATTLE: &str = "TheWorld.PersistentLevel.Main_Sequence.Bs19Event_Begin.Bs19Battle";
const DEMO3_BATTLE: &str = "TheWorld.PersistentLevel.Main_Sequence.Demo_3.BattleEvent";
/// MN9Gm42Pawn.CollisionCylinder: radius 60, height 50, Translation (0, 0, 110) in the actor's frame.
const SWITCH_RADIUS: f32 = 60.0;
const SWITCH_HEIGHT: f32 = 50.0;
const SWITCH_OFFSET: f64 = 110.0;
/// MN9Gm42Pawn.ChangeColor: the 'Light' colour of Gm42_Model_E (0 off, 1 OnePush on, 2 TimeOut on).
const SWITCH_LIGHT: [[f32; 3]; 3] = [[2.0, 0.0, 0.5], [0.0, 1.0, 2.0], [1.0, 0.5, 0.0]];

pub fn write_intro_screen(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("MN9Game")?;
    export_character(
        &mut ex,
        &pkg,
        &[Path::main("Gm52_Model.Mesh.Gm52_Model")],
        &[(
            Path::main("Gm52_Motion.Gm52_AnimSet"),
            ["Gm52_Open", "Gm52_Stay", "Gm52_Close"].map(str::to_owned).to_vec(),
        )],
        &[],
        &Options::default(),
    )
}

fn put(out: &mut Vec<u8>, bytes: &[u8]) {
    out.extend_from_slice(bytes);
}

fn links(pkg: &Package, raw: Option<&[u8]>) -> Vec<Props> {
    raw.and_then(|raw| props_array(&pkg.names, raw).ok())
        .unwrap_or_default()
}

fn variables(pkg: &Package, props: &Props, desc: &str) -> Vec<i32> {
    links(pkg, props.raw("VariableLinks"))
        .into_iter()
        .filter(|link| name_value(link, "LinkDesc").as_deref() == Some(desc))
        .flat_map(|link| int_array(link.raw("LinkedVariables").unwrap_or(&[])))
        .collect()
}

/// The ops one named output link of a sequence op leads to.
pub(super) fn output(pkg: &Package, props: &Props, desc: &str) -> Vec<i32> {
    links(pkg, props.raw("OutputLinks"))
        .into_iter()
        .filter(|link| name_value(link, "LinkDesc").as_deref() == Some(desc))
        .flat_map(|link| {
            links(pkg, link.raw("Links"))
                .iter()
                .map(|l| object_value(l, "LinkedOp"))
                .collect::<Vec<_>>()
        })
        .collect()
}

pub(super) fn ops_in(pkg: &Package, sequence: i32, class: &str) -> Vec<i32> {
    pkg.exports
        .iter()
        .enumerate()
        .filter(|(_, e)| e.outer == sequence && pkg.class_of(e) == class)
        .map(|(o, _)| o as i32 + 1)
        .collect()
}

fn object_of(pkg: &Package, var: i32) -> Result<i32, String> {
    Ok(object_value(&pkg.read_object(var)?.0, "ObjValue"))
}

fn location(pkg: &Package, actor: i32) -> Result<[f64; 3], String> {
    let l = fixed_value(&pkg.read_object(actor)?.0, "Location").ok_or("no Location")?;
    Ok([l[0], l[1], l[2]])
}

/// Actor roll (UE rotator units -> radians); the factory's gimmicks only roll about the depth axis.
fn roll(props: &Props) -> f64 {
    fixed_value(props, "Rotation").map_or(0.0, |r| r[2] * std::f64::consts::TAU / 65536.0)
}

/// FRotationMatrix's Z axis for a pure roll: (0, sin, cos).
fn roll_up(angle: f64) -> [f64; 2] {
    [angle.sin(), angle.cos()]
}

struct Switch {
    actor: i32,
    location: [f64; 3],
    roll: f64,
    timeout: bool,
    time_off: f64,
}

struct Factory {
    switches: Vec<Switch>,
    /// Gm53 actor, location, model.
    doors: Vec<(i32, [f64; 3], u32)>,
    /// Gm37 manager, parts (location, roll, child location).
    nets: Vec<(i32, Vec<([f64; 3], f64, [f64; 3])>)>,
    /// target actor (door / net) -> switch actor
    links: HashMap<i32, i32>,
}

fn archetype_name(ex: &Exporter, pkg: &Rc<Package>, actor: i32) -> Result<String, String> {
    let e = pkg.export(actor);
    if e.archetype == 0 {
        return Ok(String::new());
    }
    let (ap, ai) = ex.resolve_some(pkg, e.archetype)?;
    Ok(ap.full_path(ai))
}

fn gather(ex: &Exporter) -> Result<(Rc<Package>, Factory), String> {
    let pkg = ex.res.package(PERSISTENT)?;
    let script = ex.res.package("MN9Game")?;
    let defaults = script
        .read_object(script.lookup("Default__MN9Gm42Pawn").ok_or("Default__MN9Gm42Pawn")?)?
        .0;
    let default_off = defaults.number("TimeSwitchOff").unwrap_or(2.0);
    let mut f = Factory { switches: Vec::new(), doors: Vec::new(), nets: Vec::new(), links: HashMap::new() };
    for (offset, e) in pkg.exports.iter().enumerate() {
        let index = offset as i32 + 1;
        if pkg.full_path(e.outer) != LEVEL {
            continue;
        }
        match pkg.class_of(e) {
            "MN9Gm42Pawn" => {
                let props = pkg.read_object(index)?.0;
                let arch = archetype_name(ex, &pkg, index)?;
                let mut timeout = arch.ends_with("Gm42_TimeOut");
                if let Some(set) = name_value(&props, "SetType") {
                    timeout = set == "Gm42_TimeOut";
                }
                let mut time_off = default_off;
                if let Some((ap, ai)) = ex.res.resolve(&pkg, e.archetype)? {
                    time_off = ap.read_object(ai)?.0.number("TimeSwitchOff").unwrap_or(time_off);
                }
                time_off = props.number("TimeSwitchOff").unwrap_or(time_off);
                f.switches.push(Switch {
                    actor: index,
                    location: location(&pkg, index)?,
                    roll: roll(&props),
                    timeout,
                    time_off,
                });
            }
            "MN9Gm53Pawn" => {
                let arch = archetype_name(ex, &pkg, index)?;
                f.doors.push((index, location(&pkg, index)?, u32::from(arch.ends_with("Gm53_02_Archetype"))));
            }
            "MN9Gm37Manager" => {
                let props = pkg.read_object(index)?.0;
                let mut parts = Vec::new();
                for part in int_array(props.raw("Parts").unwrap_or(&[])) {
                    if part <= 0 {
                        continue;
                    }
                    let pprops = pkg.read_object(part)?.0;
                    let child = object_value(&pprops, "ChildPart");
                    if child <= 0 {
                        continue;
                    }
                    parts.push((location(&pkg, part)?, roll(&pprops), location(&pkg, child)?));
                }
                if !parts.is_empty() {
                    f.nets.push((index, parts));
                }
            }
            _ => {}
        }
    }
    f.switches.sort_by(|a, b| a.location[1].total_cmp(&b.location[1]).then(a.location[2].total_cmp(&b.location[2])));
    f.doors.sort_by(|a, b| a.1[1].total_cmp(&b.1[1]));
    f.nets.sort_by(|a, b| a.1[0].0[1].total_cmp(&b.1[0].0[1]).then(a.1[0].0[2].total_cmp(&b.1[0].0[2])));
    // Gimmicks.LaserWire_* / SwitchDoor_*: each subsequence polls its Swtich (bSwitchOnOff) and its On output
    // modifies the targets (bOpen 1 / bActive 0).
    let gimmicks = pkg.lookup(GIMMICKS).ok_or("Gimmicks sequence not found")?;
    for group in ops_in(&pkg, gimmicks, "Sequence") {
        for check in ops_in(&pkg, group, "Sequence") {
            let props = pkg.read_object(check)?.0;
            let Some(&var) = variables(&pkg, &props, "Swtich").first() else {
                continue;
            };
            let switch = object_of(&pkg, var)?;
            for op in output(&pkg, &props, "On") {
                let oprops = pkg.read_object(op)?.0;
                for target in variables(&pkg, &oprops, "Target") {
                    let actor = object_of(&pkg, target)?;
                    if actor > 0 {
                        f.links.insert(actor, switch);
                    }
                }
            }
        }
    }
    Ok((pkg, f))
}

fn trigger_box(ex: &Exporter, pkg: &Package, actor: i32) -> Result<[f64; 4], String> {
    let props = pkg.read_object(actor)?.0;
    let (c, e) = ex.brush_box(pkg, &props)?.ok_or("trigger without a brush")?;
    Ok([c[1] - e[1], c[2] - e[2], c[1] + e[1], c[2] + e[2]])
}

/// Value of an op's variable link: a literal SeqVar_Int / SeqVar_Float / SeqVar_Object, or a SeqVar_External
/// resolved through the enclosing sequence op's link of that label.
fn linked(pkg: &Package, props: &Props, desc: &str, outer: &Props) -> Result<Option<(String, Props)>, String> {
    for var in variables(pkg, props, desc) {
        let class = pkg.class_of(pkg.export(var)).to_owned();
        let vprops = pkg.read_object(var)?.0;
        if class == "SeqVar_External" {
            let label = name_value(&vprops, "VariableLabel").unwrap_or_default();
            for outer_var in variables(pkg, outer, &label) {
                let oclass = pkg.class_of(pkg.export(outer_var)).to_owned();
                return Ok(Some((oclass, pkg.read_object(outer_var)?.0)));
            }
            continue;
        }
        return Ok(Some((class, vprops)));
    }
    Ok(None)
}

struct Generator {
    kind: u32,
    spawn: [f64; 3],
    limit: u32,
    duration: f64,
    trigger: [f64; 4],
}

fn generators(ex: &Exporter, pkg: &Package) -> Result<Vec<Generator>, String> {
    let gimmicks = pkg.lookup(GIMMICKS).ok_or("Gimmicks sequence not found")?;
    // Touch events (Touched -> input 1 "Trigger Touch") naming each generator's TriggerVolume.
    let mut triggers: HashMap<i32, i32> = HashMap::new();
    for touch in ops_in(pkg, gimmicks, "SeqEvent_Touch") {
        let props = pkg.read_object(touch)?.0;
        let originator = object_value(&props, "Originator");
        for op in output(pkg, &props, "Touched") {
            triggers.insert(op, originator);
        }
    }
    let mut out = Vec::new();
    for generator in ops_in(pkg, gimmicks, "Sequence") {
        if !pkg.object_name(generator).starts_with("ContainerGenerator") {
            continue;
        }
        let outer = pkg.read_object(generator)?.0;
        let mut kind = 0;
        let mut spawn = None;
        for factory in ops_in(pkg, generator, "SeqAct_ActorFactory") {
            let props = pkg.read_object(factory)?.0;
            let f = object_value(&props, "Factory");
            if f > 0 {
                let arch = object_value(&pkg.read_object(f)?.0, "ArchetypeActor");
                if pkg.full_path(arch).contains("Zk24") {
                    kind = 1;
                }
            }
            if let Some((_, vprops)) = linked(pkg, &props, "Spawn Point", &outer)? {
                let note = object_value(&vprops, "ObjValue");
                if note > 0 {
                    spawn = Some(location(pkg, note)?);
                }
            }
        }
        // The largest compared count: Boot Num Limit, or ContainerGenerator_1's five Zk24 per round.
        let mut limit = 0;
        for compare in ops_in(pkg, generator, "SeqCond_CompareInt") {
            let props = pkg.read_object(compare)?.0;
            if let Some((_, vprops)) = linked(pkg, &props, "A", &outer)? {
                limit = limit.max(vprops.number("IntValue").unwrap_or(0.0) as u32);
            }
        }
        let mut duration = 0.0;
        for delay in ops_in(pkg, generator, "SeqAct_Delay") {
            let props = pkg.read_object(delay)?.0;
            if let Some((_, vprops)) = linked(pkg, &props, "Duration", &outer)? {
                duration = f64::max(duration, vprops.number("FloatValue").unwrap_or(0.0));
            }
        }
        let trigger = match triggers.get(&generator) {
            Some(&volume) => trigger_box(ex, pkg, volume)?,
            None => return Err(format!("factory: {} has no trigger", pkg.object_name(generator))),
        };
        out.push(Generator {
            kind,
            spawn: spawn.ok_or("factory: generator without a spawn point")?,
            limit: limit.max(1),
            duration: if duration > 0.0 { duration } else { 3.0 },
            trigger,
        });
    }
    out.sort_by(|a, b| a.spawn[1].total_cmp(&b.spawn[1]));
    Ok(out)
}

/// One Kismet-spawned enemy (MN9SeqAct_ActorFactoryForceBattle): its enemies.bin record from the spawn Note and the
/// archetype chain (stages::enemy_params).
pub(super) type Spawn = (&'static str, [f64; 3], i32, u32, f64, f64);

pub(super) fn force_battle_spawn(ex: &Exporter, pkg: &Rc<Package>, op: i32, outer: &Props) -> Result<Option<Spawn>, String> {
    Ok(force_battle_spawn_of(ex, pkg, op, outer, false)?.map(|s| s.0))
}

/// level_types: also Zk07 / Zk08, which stage enemies.bin leaves to level.bin (the challenge waves spawn them).
/// Also returns the archetype's Health override (0: the class default), stages::archetype_health.
pub(super) fn force_battle_spawn_of(
    ex: &Exporter,
    pkg: &Rc<Package>,
    op: i32,
    outer: &Props,
    level_types: bool,
) -> Result<Option<(Spawn, i32)>, String> {
    let props = pkg.read_object(op)?.0;
    let Some((_, note_var)) = linked(pkg, &props, "Spawn Point", outer)? else {
        return Ok(None);
    };
    let note = object_value(&note_var, "ObjValue");
    let Some((_, arch_var)) = linked(pkg, &props, "Spawn Archetype", outer)? else {
        return Ok(None);
    };
    let arch = object_value(&arch_var, "ObjValue");
    if note <= 0 || arch == 0 {
        return Ok(None);
    }
    let Some((mut owner, mut index)) = ex.res.resolve(pkg, arch)? else {
        return Ok(None);
    };
    let class = owner.class_of(owner.export(index)).to_owned();
    if !super::stages::enemy_class_known(&class) && !(level_types && (class == "MN9Zk07Pawn" || class == "MN9Zk08Pawn")) {
        return Ok(None);
    }
    let archetype = owner.full_path(index);
    let mut inherited = Props::default();
    let mut health = 0;
    loop {
        let props = owner.read_object(index)?.0;
        if health == 0 && !owner.full_path(index).contains("Default__") {
            health = props.number("Health").or_else(|| props.number("HealthMax")).unwrap_or(0.0) as i32;
        }
        for (k, v) in props.0 {
            if inherited.get(&k).is_none() {
                inherited.0.push((k, v));
            }
        }
        let reference = owner.export(index).archetype;
        if reference == 0 {
            break;
        }
        let Some((next, next_index)) = ex.res.resolve(&owner, reference)? else {
            break;
        };
        owner = next;
        index = next_index;
    }
    let (kind, facing, flags, p0, p1) =
        super::stages::enemy_params(ex, pkg, &Props::default(), &inherited, &class, &archetype)?;
    Ok(Some(((kind, location(pkg, note)?, facing, flags, p0, p1), health)))
}

/// Bs19Event_Begin.Bs19Battle.Wave_N: Sequence_0, _1, ... each boot one enemy, chained by GenerateFinish.
fn bs19_waves(ex: &Exporter, pkg: &Rc<Package>) -> Result<Vec<Vec<Spawn>>, String> {
    let mut waves = Vec::new();
    for w in 0.. {
        if pkg.lookup(&format!("{BS19_BATTLE}.Wave_{w}")).is_none() {
            break;
        }
        let mut spawns = Vec::new();
        for k in 0.. {
            let Some(seq) = pkg.lookup(&format!("{BS19_BATTLE}.Wave_{w}.Sequence_{k}")) else {
                break;
            };
            let outer = pkg.read_object(seq)?.0;
            for op in ops_in(pkg, seq, "MN9SeqAct_ActorFactoryForceBattle") {
                if let Some(spawn) = force_battle_spawn(ex, pkg, op, &outer)? {
                    spawns.push(spawn);
                }
            }
        }
        waves.push(spawns);
    }
    Ok(waves)
}

/// Demo_3.BattleEvent: "Select Generate Pattern" switches GenerateIndex 1..8 onto Generator_N subsequences.
fn demo3_patterns(ex: &Exporter, pkg: &Rc<Package>) -> Result<Vec<Vec<Spawn>>, String> {
    let battle = pkg.lookup(DEMO3_BATTLE).ok_or("Demo_3 BattleEvent not found")?;
    let switch = ops_in(pkg, battle, "SeqAct_Switch")
        .into_iter()
        .next()
        .ok_or("Demo_3: no generate pattern switch")?;
    let props = pkg.read_object(switch)?.0;
    let mut patterns = Vec::new();
    for link in links(pkg, props.raw("OutputLinks")) {
        let mut spawns = Vec::new();
        for l in links(pkg, link.raw("Links")) {
            let seq = object_value(&l, "LinkedOp");
            if seq <= 0 {
                continue;
            }
            let outer = pkg.read_object(seq)?.0;
            for op in ops_in(pkg, seq, "MN9SeqAct_ActorFactoryForceBattle") {
                if let Some(spawn) = force_battle_spawn(ex, pkg, op, &outer)? {
                    spawns.push(spawn);
                }
            }
        }
        patterns.push(spawns);
    }
    Ok(patterns)
}

pub(super) fn put_spawns(out: &mut Vec<u8>, spawns: &[Spawn]) {
    put(out, &(spawns.len() as u32).to_le_bytes());
    for (kind, l, facing, flags, p0, p1) in spawns {
        let mut name = [0u8; 8];
        name[..kind.len().min(8)].copy_from_slice(&kind.as_bytes()[..kind.len().min(8)]);
        put(out, &name);
        for v in l {
            put(out, &(*v as f32).to_le_bytes());
        }
        put(out, &facing.to_le_bytes());
        put(out, &flags.to_le_bytes());
        put(out, &(*p0 as f32).to_le_bytes());
        put(out, &(*p1 as f32).to_le_bytes());
    }
}

pub fn write(ex: &Exporter) -> Result<Vec<u8>, String> {
    let (pkg, f) = gather(ex)?;
    let switch_index = |actor: i32| f.switches.iter().position(|s| s.actor == actor).map_or(-1, |k| k as i32);
    let mut out = b"MN9Y".to_vec();
    put(&mut out, &4u32.to_le_bytes());
    put(&mut out, &(f.switches.len() as u32).to_le_bytes());
    for s in &f.switches {
        let up = roll_up(s.roll);
        put(&mut out, &((s.location[1] + SWITCH_OFFSET * up[0]) as f32).to_le_bytes());
        put(&mut out, &((s.location[2] + SWITCH_OFFSET * up[1]) as f32).to_le_bytes());
        put(&mut out, &u32::from(s.timeout).to_le_bytes());
        put(&mut out, &(s.time_off as f32).to_le_bytes());
    }
    put(&mut out, &(f.doors.len() as u32).to_le_bytes());
    for (actor, l, model) in &f.doors {
        for v in l {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
        put(&mut out, &model.to_le_bytes());
        let switch = f.links.get(actor).map_or(-1, |&s| switch_index(s));
        put(&mut out, &switch.to_le_bytes());
    }
    put(&mut out, &(f.nets.len() as u32).to_le_bytes());
    for (manager, parts) in &f.nets {
        let switch = f.links.get(manager).map_or(-1, |&s| switch_index(s));
        put(&mut out, &switch.to_le_bytes());
        put(&mut out, &(parts.len() as u32).to_le_bytes());
        for (from, _, to) in parts {
            for v in [from[1], from[2], to[1], to[2], from[0], to[0]] {
                put(&mut out, &(v as f32).to_le_bytes());
            }
        }
    }
    let generators = generators(ex, &pkg)?;
    put(&mut out, &(generators.len() as u32).to_le_bytes());
    for g in &generators {
        put(&mut out, &g.kind.to_le_bytes());
        put(&mut out, &(g.spawn[1] as f32).to_le_bytes());
        put(&mut out, &(g.spawn[2] as f32).to_le_bytes());
        put(&mut out, &g.limit.to_le_bytes());
        put(&mut out, &(g.duration as f32).to_le_bytes());
        for v in g.trigger {
            put(&mut out, &(v as f32).to_le_bytes());
        }
    }
    let waves = bs19_waves(ex, &pkg)?;
    put(&mut out, &(waves.len() as u32).to_le_bytes());
    for wave in &waves {
        put_spawns(&mut out, wave);
    }
    let patterns = demo3_patterns(ex, &pkg)?;
    put(&mut out, &(patterns.len() as u32).to_le_bytes());
    for pattern in &patterns {
        put_spawns(&mut out, pattern);
    }
    Ok(out)
}

/// MN9G v3 crate tail: count, half width, bottom, top, mesh_z, health, broken health, flags, then x y z roll each.
fn crate_tail(out: &mut Vec<u8>, box_: [f32; 4], health: i32, broken: i32, flags: u32, places: &[[f32; 4]]) {
    put(out, b"MN9G");
    put(out, &3u32.to_le_bytes());
    put(out, &(places.len() as u32).to_le_bytes());
    for v in box_ {
        put(out, &v.to_le_bytes());
    }
    put(out, &health.to_le_bytes());
    put(out, &broken.to_le_bytes());
    put(out, &flags.to_le_bytes());
    for p in places {
        for v in p {
            put(out, &v.to_le_bytes());
        }
    }
}

/// An emissive section baked: linear texels * colour, display-encoded.
fn baked_emissive(ex: &mut Exporter, script: &Package, texture: &str, color: [f32; 3]) -> Result<i32, String> {
    let index = script.lookup(texture).ok_or_else(|| format!("{texture} not found"))?;
    let (w, h, texels) = ex.linear_texels(script, index, true, Some(128))?.ok_or("emissive texture unreadable")?;
    let image = texels
        .iter()
        .map(|t| {
            let c: [f32; 3] = std::array::from_fn(|k| (t[k] * color[k]).clamp(0.0, 1.0).powf(1.0 / 2.2));
            [c[0], c[1], c[2], 1.0]
        })
        .collect();
    Ok(ex.add_float_texture(&format!("{texture} {color:?}"), w, h, image, false))
}

/// The two MN9Gm42Pawn kinds (crate flags CRATE_FIXED | CRATE_SWITCH): Gm42_Model with its Gm42_Model_E section
/// baked off (diffuse) and on (the dash slot crate_broken shows), placed at the cylinder centre with mesh_z -110.
pub fn write_switch_crates(ctx: &Context, timeout: bool, flags: u32) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let (_, f) = gather(&ex)?;
    let script = ex.res.package("MN9Game")?;
    let index = script.lookup("Gm42_Model.Mesh.Gm42_Model").ok_or("Gm42_Model not found")?;
    let mesh = StaticMesh::read(&script, index)?;
    let off = baked_emissive(&mut ex, &script, "Gm42_Model.Materials.T_Gm42_Model_E", SWITCH_LIGHT[0])?;
    let on = baked_emissive(&mut ex, &script, "Gm42_Model.Materials.T_Gm42_Model_E", SWITCH_LIGHT[1 + usize::from(timeout)])?;
    let mut sections = Vec::new();
    for section in &mesh.sections {
        let name = script.full_path(section.material);
        if name.ends_with("Gm42_Model_E") {
            sections.push((section.first, section.faces * 3, off, on, 0u32));
        } else {
            let (diffuse, _) = ex.material(&script, section.material)?;
            sections.push((section.first, section.faces * 3, diffuse, diffuse, 0u32));
        }
    }
    let mut out = super::enemies::static_sections_character_dash(&mesh, &sections, &ex);
    let places: Vec<[f32; 4]> = f
        .switches
        .iter()
        .filter(|s| s.timeout == timeout)
        .map(|s| {
            let up = roll_up(s.roll);
            [
                s.location[0] as f32,
                (s.location[1] + SWITCH_OFFSET * up[0]) as f32,
                (s.location[2] + SWITCH_OFFSET * up[1]) as f32,
                s.roll as f32,
            ]
        })
        .collect();
    crate_tail(&mut out, [SWITCH_RADIUS, -SWITCH_HEIGHT, SWITCH_HEIGHT, -SWITCH_OFFSET as f32], 2, 1, flags, &places);
    Ok(out)
}

/// The MN9Gm37ParentFactory laser emitters (Gm37_Model, M_Fact_A_Trap00) as crate props (CRATE_FIXED | CRATE_PROP).
pub fn write_part_crates(ctx: &Context, flags: u32) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let (_, f) = gather(&ex)?;
    let script = ex.res.package("MN9Game")?;
    let index = script.lookup("Gm37_Model.Mesh.Gm37_Model").ok_or("Gm37_Model not found")?;
    let mesh = StaticMesh::read(&script, index)?;
    let mut sections = Vec::new();
    for section in &mesh.sections {
        let (diffuse, _) = ex.material(&script, section.material)?;
        sections.push((section.first, section.faces * 3, diffuse, diffuse, 0u32));
    }
    let mut out = super::enemies::static_sections_character_dash(&mesh, &sections, &ex);
    let places: Vec<[f32; 4]> = f
        .nets
        .iter()
        .flat_map(|(_, parts)| parts.iter())
        .map(|(from, roll, _)| [from[0] as f32, from[1] as f32, from[2] as f32, *roll as f32])
        .collect();
    crate_tail(&mut out, [16.0, -16.0, 16.0, 0.0], 1, 0, flags, &places);
    Ok(out)
}

/// MN9Gm53Pawn shutters: Gm53_Model01 / Gm53_Model02 with MySkeletalMeshComponent's DoorAnim (Gm39_DoorOpen).
pub fn write_door(ctx: &Context, model: u32) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(PERSISTENT)?;
    let arch = if model == 0 { "Gm53_Archetype.Gm53_01_Archetype" } else { "Gm53_Archetype.Gm53_02_Archetype" };
    let index = pkg.lookup(arch).ok_or_else(|| format!("{arch} not found"))?;
    let props = pkg.read_object(index)?.0;
    let comp = pkg.read_object(object_value(&props, "Mesh"))?.0;
    let (mpkg, mesh) = ex.resolve_some(&pkg, object_value(&comp, "SkeletalMesh"))?;
    let mut animsets = Vec::new();
    let script = ex.res.package("MN9Game")?;
    let defaults = script
        .read_object(
            script
                .lookup("Default__MN9Gm53Pawn.MySkeletalMeshComponent")
                .ok_or("Gm53 component defaults")?,
        )?
        .0;
    let sets = comp.raw("AnimSets").or_else(|| defaults.raw("AnimSets"));
    let owner = if comp.raw("AnimSets").is_some() { pkg.clone() } else { script.clone() };
    for set in int_array(sets.unwrap_or(&[])) {
        if let Some((sp, si)) = ex.res.resolve(&owner, set)? {
            let path = sp.full_path(si);
            let entry = if mpkg.lookup(&path).is_some() { Path::main(path) } else { Path::other("MN9Game", path) };
            animsets.push((entry, Vec::new()));
        }
    }
    if animsets.is_empty() {
        animsets.push((Path::other("MN9Game", "Gm39_Motion.Gm39_AnimSet"), Vec::new()));
    }
    export_character(&mut ex, &mpkg, &[Path::main(mpkg.full_path(mesh))], &animsets, &[], &Options::default())
}
