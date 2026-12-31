//! EX Mode solo challenges (docs/ex-challenge-research.md): each CH_SINGLE_NN map exported like a stage into
//! stages/chNN/ (level.bin plus the stage sidecars, src/stage_package.h) and challenge.bin with its rules.
//!
//! challenge.bin (MNCH v1): limit time f32, starting health, lives, max bullets (i32), rule flags (u32 CHALLENGE_*),
//! clear condition, fail condition (i32, MN9GameTypes EClearCondition / EExtraFailCondition order), total enemies
//! (i32, Normal), goal (u32 has, f32 y0 z0 y1 z1: MN9ChallengeGoalVolume), usable form mask (u32, bit = form 1..8),
//! result type (i32: score 0, time 1, both 2), clear bonus, damage count points (i32).

use super::exporter::{fixed_value, int_array, name_value, object_value, Exporter};
use super::level::{Level, Options};
use super::Context;
use crate::ue3::package::{props_array, Package, Props, Value};

/// stages/<dir> and the original map of solo challenges 1..N (MN9ContentsOpenManager opens them); 24-36 run the
/// story stages.
pub const CHALLENGES: [(&str, &str); 23] = [
    ("ch01", "CH_SINGLE_01"),
    ("ch02", "CH_SINGLE_02"),
    ("ch03", "CH_SINGLE_03"),
    ("ch04", "CH_SINGLE_04"),
    ("ch05", "CH_SINGLE_05"),
    ("ch06", "CH_SINGLE_06"),
    ("ch07", "CH_SINGLE_07"),
    ("ch08", "CH_SINGLE_08"),
    ("ch09", "CH_SINGLE_09"),
    ("ch10", "CH_SINGLE_10"),
    ("ch11", "CH_SINGLE_11"),
    ("ch12", "CH_SINGLE_12"),
    ("ch13", "CH_SINGLE_13"),
    ("ch14", "CH_SINGLE_14"),
    ("ch15", "CH_SINGLE_15"),
    ("ch16", "CH_SINGLE_16"),
    ("ch17", "CH_SINGLE_17"),
    ("ch18", "CH_SINGLE_18"),
    ("ch19", "CH_SINGLE_19"),
    ("ch20", "CH_SINGLE_20"),
    ("ch21", "CH_SINGLE_21"),
    ("ch22", "CH_SINGLE_22"),
    ("ch23", "CH_SINGLE_23"),
];
/// Maps with one Gm01 foothold bound as Gm15Move (the target maps 4, 7-14 and the Aviator climb 20); 23's file only
/// carries its MN9Gm14Pawn oil puddles (src/oil_platform.h).
const FOOTHOLDS: [usize; 11] = [4, 7, 8, 9, 10, 11, 12, 13, 14, 20, 23];
/// Maps whose Main_Sequence runs GenerateEnemySet waves after a live trigger (1, 2, 3, 6 and 23 keep the base map's
/// unreachable template chain with unbound factories).
const WAVES: [usize; 5] = [5, 15, 17, 21, 22];
/// Maps with MN9Gm37Manager laser nets.
const NETS: [usize; 3] = [6, 18, 23];

const CAN_SHOOT: u32 = 1;
const CAN_WALK: u32 = 2;
const CAN_ROTATE: u32 = 4;
const CAN_DASH: u32 = 8;
const CAN_JUMP: u32 = 16;
const CAN_JUMP_DOWN: u32 = 32;
const HEALTH_STOCK: u32 = 64;
const POWERED_UP: u32 = 128;
const FORCED_LADDER: u32 = 256;
const RANGE_EXTEND: u32 = 512;

/// (MapInfo flag, CHALLENGE_* bit)
const FLAGS: [(&str, u32); 10] = [
    ("bCanShoot", CAN_SHOOT),
    ("bCanWalk", CAN_WALK),
    ("bCanRotate", CAN_ROTATE),
    ("bCanDash", CAN_DASH),
    ("bCanJump", CAN_JUMP),
    ("bCanJumpDown", CAN_JUMP_DOWN),
    ("bAllowHealthStock", HEALTH_STOCK),
    ("bAlwaysPoweredUp", POWERED_UP),
    ("bForcedLadder", FORCED_LADDER),
    ("bAttackRangeExtend", RANGE_EXTEND),
];

/// MN9MapInfo_Challenge's properties over its class defaults (UE3 omits default values).
fn map_info(ctx: &Context, package: &Package) -> Result<Props, String> {
    let game = ctx.resolver.package("MN9Game")?;
    let defaults = game
        .lookup("MN9Game.Default__MN9MapInfo_Challenge")
        .or_else(|| game.lookup("Default__MN9MapInfo_Challenge"))
        .ok_or("Default__MN9MapInfo_Challenge not found")?;
    let mut props = game.read_object(defaults)?.0;
    for (offset, export) in package.exports.iter().enumerate() {
        if package.class_of(export) == "MN9MapInfo_Challenge" {
            props.0.extend(package.read_object(offset as i32 + 1)?.0 .0);
            return Ok(props);
        }
    }
    Err(format!("{}: no MN9MapInfo_Challenge", package.name()))
}

fn flag(props: &Props, key: &str) -> bool {
    matches!(props.get(key), Some(Value::Bool(true)))
}

fn enum_index(props: &Props, key: &str, names: &[&str]) -> i32 {
    match props.get(key) {
        Some(Value::Enum(name) | Value::Name(name) | Value::Str(name)) => {
            names.iter().position(|n| n == name).map_or(0, |i| i as i32)
        }
        Some(Value::Byte(value)) => *value as i32,
        _ => 0,
    }
}

/// (y0, z0, y1, z1) of the map's MN9ChallengeGoalVolume brush.
fn goal(ex: &Exporter, package: &Package) -> Result<Option<[f64; 4]>, String> {
    for (offset, export) in package.exports.iter().enumerate() {
        if package.class_of(export) != "MN9ChallengeGoalVolume" {
            continue;
        }
        let props = package.read_object(offset as i32 + 1)?.0;
        if let Some((center, half)) = ex.brush_box(package, &props)? {
            return Ok(Some([center[1] - half[1], center[2] - half[2], center[1] + half[1], center[2] + half[2]]));
        }
        let location = fixed_value(&props, "Location").ok_or("goal volume without Location")?;
        return Ok(Some([location[1] - 64.0, location[2] - 64.0, location[1] + 64.0, location[2] + 64.0]));
    }
    Ok(None)
}

fn write_challenge(ctx: &Context, ex: &Exporter, number: usize, map: &str) -> Result<Vec<u8>, String> {
    let package = ctx.resolver.package(map)?;
    let info = map_info(ctx, &package)?;
    let game = ctx.resolver.package("MN9Game")?;
    let content_path = format!("ChallengeSingleCD.ChallengeSingleCD{number:03}");
    let content = game.read_object(game.lookup(&content_path).ok_or_else(|| format!("{content_path} not found"))?)?.0;
    let mut flags = 0;
    for (key, bit) in FLAGS {
        if flag(&info, key) {
            flags |= bit;
        }
    }
    // UsableSpecialWeapon: array of ESpecialWeapon names, SPW_No1..8 = the forms, SPW_No9 = buster only.
    let mut forms = 0u32;
    if let Some(raw) = content.raw("UsableSpecialWeapon").filter(|raw| raw.len() >= 4) {
        for name in raw[4..].chunks_exact(8) {
            let name = game.fname(u64::from_le_bytes(name.try_into().unwrap()));
            if let Some(form) = name.strip_prefix("SPW_No").and_then(|n| n.parse::<u32>().ok()).filter(|n| (1..=8).contains(n)) {
                forms |= 1 << form;
            }
        }
    }
    let mut out = b"MNCH".to_vec();
    out.extend(1u32.to_le_bytes());
    out.extend((info.number("LimitTime").unwrap_or(60.0) as f32).to_le_bytes());
    for (key, default) in [("StartingHealth", 20.0), ("PlayerLivesDefault", 1.0), ("MaxBullets", 0.0)] {
        out.extend((info.number(key).unwrap_or(default) as i32).to_le_bytes());
    }
    out.extend(flags.to_le_bytes());
    let clear = enum_index(&info, "ClearCondition", &["EReachGoal", "EKillAllEnemies", "EKill20Enemies", "EReach10Combo", "EReachTimeLimitWin"]);
    let fail = enum_index(&info, "FailCondition", &["ENothing", "EReachTimeLimitLose", "NoBulletsLeft"]);
    out.extend(clear.to_le_bytes());
    out.extend(fail.to_le_bytes());
    out.extend((info.number("TotalEnemies").unwrap_or(0.0) as i32).to_le_bytes());
    let goal = goal(ex, &package)?;
    out.extend(u32::from(goal.is_some()).to_le_bytes());
    for v in goal.unwrap_or([0.0; 4]) {
        out.extend((v as f32).to_le_bytes());
    }
    out.extend(forms.to_le_bytes());
    out.extend(enum_index(&content, "ResultType", &["EScore", "ETime", "EBoth"]).to_le_bytes());
    out.extend((content.number("ClearBonusPoints").unwrap_or(0.0) as i32).to_le_bytes());
    out.extend((content.number("DamageCountPoints").unwrap_or(0.0) as i32).to_le_bytes());
    Ok(out)
}

/// Wave graph node kinds (src/challenge.h CHALLENGE_NODE_*).
const WAVE_SPAWN: u32 = 0;
const WAVE_DELAY: u32 = 1;
const WAVE_GENERATE_END: u32 = 2;
const WAVE_TIME_END: u32 = 3;

/// One output link of a sequence op: (target op, input index, the link's ActivateDelay).
fn outputs(pkg: &Package, props: &Props, desc: &str) -> Vec<(i32, i32, f64)> {
    let links = |raw: Option<&[u8]>| raw.and_then(|raw| props_array(&pkg.names, raw).ok()).unwrap_or_default();
    let mut out = Vec::new();
    for link in links(props.raw("OutputLinks")) {
        if name_value(&link, "LinkDesc").as_deref() != Some(desc) {
            continue;
        }
        let delay = link.number("ActivateDelay").unwrap_or(0.0);
        for target in links(link.raw("Links")) {
            let op = object_value(&target, "LinkedOp");
            if op > 0 {
                out.push((op, target.number("InputLinkIdx").unwrap_or(0.0) as i32, delay));
            }
        }
    }
    out
}

fn is_enemy_set(pkg: &Package, op: i32) -> bool {
    pkg.class_of(pkg.export(op)) == "Sequence" && pkg.object_name(op).starts_with("GenerateEnemySet")
}

/// The named variable a SeqAct_SetBool's Target links to (SeqVar_Named FindVarName / VarName).
fn bool_target(pkg: &Package, props: &Props) -> Result<String, String> {
    let links = props.raw("VariableLinks").and_then(|raw| props_array(&pkg.names, raw).ok()).unwrap_or_default();
    for link in links {
        if name_value(&link, "LinkDesc").as_deref() != Some("Target") {
            continue;
        }
        for var in int_array(link.raw("LinkedVariables").unwrap_or(&[])) {
            if var > 0 {
                let vprops = pkg.read_object(var)?.0;
                if let Some(name) = name_value(&vprops, "FindVarName").or_else(|| name_value(&vprops, "VarName")) {
                    return Ok(name);
                }
            }
        }
    }
    Ok(String::new())
}

/// waves.bin (MNCW v3): a map whose Main_Sequence runs a chain of GenerateEnemySets after a touched Trigger and its
/// Delay. Trigger box (f32 y0 z0 y1 z1), delay (f32), u32 set count (the first set starts the chain); per set the
/// SurviverNum it waits for (i32, SeqCond_CompareInt ValueB), the next set (i32, -1 none), the gap before it (f32: the
/// Out link's ActivateDelay plus a Delay in between), u32 start count + node indices (SeqEvent_SequenceActivated's
/// targets), u32 node count; per node u32 kind (WAVE_*), f32 Delay duration, its MN9SeqAct_ActorFactoryForceBattle
/// spawns (factory.rs records, then an i32 archetype Health per spawn, 0: the class default), u32 edge count, per edge u32 target node and f32 ActivateDelay (a Sequence's
/// ActorAdded, a Delay's Finished, a SetBool's Out). A set ends at an enemy death leaving at most SurviverNum alive
/// once GenerateEnd is set, or when its TimeEndFlag SetBool runs after GenerateEnd (ch17).
fn write_waves(ex: &Exporter, map: &str) -> Result<Vec<u8>, String> {
    use super::factory::ops_in;
    let pkg = ex.res.package(map)?;
    let main = pkg.lookup("TheWorld.PersistentLevel.Main_Sequence").ok_or("no Main_Sequence")?;
    let mut trigger = None;
    let mut first = None;
    let mut delay = 0.0;
    for touch in ops_in(&pkg, main, "SeqEvent_Touch") {
        let props = pkg.read_object(touch)?.0;
        let next = outputs(&pkg, &props, "Touched");
        let Some(&(wait, _, _)) = next.iter().find(|&&(op, _, _)| pkg.class_of(pkg.export(op)) == "SeqAct_Delay") else {
            continue;
        };
        let wprops = pkg.read_object(wait)?.0;
        delay = wprops.number("Duration").unwrap_or(1.0);
        first = outputs(&pkg, &wprops, "Finished").into_iter().map(|o| o.0).find(|&op| is_enemy_set(&pkg, op));
        let actor = object_value(&props, "Originator");
        let aprops = pkg.read_object(actor)?.0;
        let at = fixed_value(&aprops, "Location").ok_or("trigger without Location")?;
        let cylinder = pkg.read_object(object_value(&aprops, "CylinderComponent"))?.0;
        let (r, h) = (cylinder.number("CollisionRadius").unwrap_or(40.0), cylinder.number("CollisionHeight").unwrap_or(40.0));
        trigger = Some([at[1] - r, at[2] - h, at[1] + r, at[2] + h]);
    }
    let trigger = trigger.ok_or_else(|| format!("{map}: no touched wave trigger"))?;
    let first = first.ok_or_else(|| format!("{map}: the trigger's Delay starts no enemy set"))?;
    wave_chain(ex, &pkg, trigger, delay, first, &is_enemy_set)
}

/// One MNCW v3 blob (see write_waves) for the chain of sets starting at `first`; is_set tells a set Sequence from the
/// ops between sets.
pub(super) fn wave_chain(
    ex: &Exporter,
    pkg: &std::rc::Rc<Package>,
    trigger: [f64; 4],
    delay: f64,
    first: i32,
    is_set: &dyn Fn(&Package, i32) -> bool,
) -> Result<Vec<u8>, String> {
    use super::factory::{force_battle_spawn_of, ops_in, put_spawns, Spawn};
    let map = pkg.path.file_stem().map(|s| s.to_string_lossy().into_owned()).unwrap_or_default();
    let pkg = pkg.clone();
    // The set chain: each set's Out goes to the next one (through a Delay, ch15's loop) or ends it.
    let mut order = vec![first];
    let mut chain = Vec::new();
    while let Some(&set) = order.get(chain.len()) {
        let props = pkg.read_object(set)?.0;
        let (mut next, mut gap) = (None, 0.0);
        if let Some(&(op, _, delay)) = outputs(&pkg, &props, "Out").first() {
            gap = delay;
            let mut op = op;
            if pkg.class_of(pkg.export(op)) == "SeqAct_Delay" {
                let dprops = pkg.read_object(op)?.0;
                gap += dprops.number("Duration").unwrap_or(1.0);
                op = outputs(&pkg, &dprops, "Finished").first().map_or(0, |o| o.0);
            }
            if op > 0 && is_set(&pkg, op) {
                next = Some(order.iter().position(|&s| s == op).unwrap_or_else(|| {
                    order.push(op);
                    order.len() - 1
                }));
            }
        }
        chain.push((next, gap));
    }
    let mut out = b"MNCW".to_vec();
    out.extend(3u32.to_le_bytes());
    for v in trigger {
        out.extend((v as f32).to_le_bytes());
    }
    out.extend((delay as f32).to_le_bytes());
    out.extend((order.len() as u32).to_le_bytes());
    for (&set, (next, gap)) in order.iter().zip(&chain) {
        let threshold = ops_in(&pkg, set, "SeqCond_CompareInt")
            .first()
            .map(|&c| pkg.read_object(c).map(|p| p.0.number("ValueB").unwrap_or(0.0) as i32))
            .transpose()?
            .unwrap_or(0);
        let mut starts = Vec::new();
        for event in ops_in(&pkg, set, "SeqEvent_SequenceActivated") {
            starts.extend(outputs(&pkg, &pkg.read_object(event)?.0, "Out").into_iter().map(|o| o.0));
        }
        // Breadth first from the set's start: Sequences (spawners), Delays and the GenerateEnd / TimeEndFlag SetBools.
        let mut ops: Vec<i32> = Vec::new();
        let mut nodes: Vec<(u32, f64, Vec<(Spawn, i32)>, Vec<(i32, f64)>)> = Vec::new();
        let mut queue = starts.clone();
        while let Some(op) = queue.pop() {
            if ops.contains(&op) {
                continue;
            }
            let props = pkg.read_object(op)?.0;
            let class = pkg.class_of(pkg.export(op)).to_owned();
            let (kind, value, spawns, edges) = match class.as_str() {
                "Sequence" => {
                    let mut spawns = Vec::new();
                    for factory in ops_in(&pkg, op, "MN9SeqAct_ActorFactoryForceBattle") {
                        spawns.extend(force_battle_spawn_of(ex, &pkg, factory, &props, true)?);
                    }
                    (WAVE_SPAWN, 0.0, spawns, outputs(&pkg, &props, "ActorAdded"))
                }
                "SeqAct_Delay" => (WAVE_DELAY, props.number("Duration").unwrap_or(1.0), Vec::new(),
                                   outputs(&pkg, &props, "Finished")),
                "SeqAct_SetBool" if matches!(props.get("DefaultValue"), Some(Value::Bool(true))) => {
                    let var = bool_target(&pkg, &props)?;
                    if var.ends_with("GenerateEnd") {
                        (WAVE_GENERATE_END, 0.0, Vec::new(), outputs(&pkg, &props, "Out"))
                    } else if var.ends_with("TimeEndFlag") {
                        (WAVE_TIME_END, 0.0, Vec::new(), Vec::new())
                    } else {
                        continue;
                    }
                }
                _ => continue,
            };
            let edges: Vec<(i32, f64)> = edges.into_iter().map(|(target, _, delay)| (target, delay)).collect();
            queue.extend(edges.iter().map(|e| e.0));
            ops.push(op);
            nodes.push((kind, value, spawns, edges));
        }
        if !nodes.iter().any(|n| n.0 == WAVE_SPAWN && !n.2.is_empty()) {
            return Err(format!("{map}: {} spawns nothing", pkg.object_name(set)));
        }
        out.extend(threshold.to_le_bytes());
        out.extend(next.map_or(-1, |n| n as i32).to_le_bytes());
        out.extend((*gap as f32).to_le_bytes());
        let starts: Vec<u32> = starts.iter().filter_map(|s| ops.iter().position(|o| o == s)).map(|i| i as u32).collect();
        out.extend((starts.len() as u32).to_le_bytes());
        for s in &starts {
            out.extend(s.to_le_bytes());
        }
        out.extend((nodes.len() as u32).to_le_bytes());
        for (kind, value, spawns, edges) in &nodes {
            out.extend(kind.to_le_bytes());
            out.extend((*value as f32).to_le_bytes());
            let records: Vec<Spawn> = spawns.iter().map(|s| s.0).collect();
            put_spawns(&mut out, &records);
            for (_, health) in spawns {
                out.extend(health.to_le_bytes());
            }
            let edges: Vec<(u32, f64)> = edges
                .iter()
                .filter_map(|(target, delay)| ops.iter().position(|o| o == target).map(|i| (i as u32, *delay)))
                .collect();
            out.extend((edges.len() as u32).to_le_bytes());
            for (target, delay) in edges {
                out.extend(target.to_le_bytes());
                out.extend((delay as f32).to_le_bytes());
            }
        }
    }
    Ok(out)
}

/// nets.bin (MNCN v1): the map's MN9Gm37Manager laser nets at Normal, difficulty index 0. u32 count; per net i32 StartGroup,
/// f32 SwitchTime[0..1] (SetSwitchInfo: SwitchTimeN + OmenTimeN; either 0: the start group stays lit), f32
/// OmenTime0 / 1, u32 part count, per part (MN9Gm37Parent) i32 GroupNo and f32 y z of the part and its ChildPart.
fn write_nets(ctx: &Context, ex: &Exporter, map: &str) -> Result<Vec<u8>, String> {
    let pkg = ex.res.package(map)?;
    let game = ctx.resolver.package("MN9Game")?;
    let defaults = game.read_object(game.lookup("Default__MN9Gm37Manager").ok_or("Default__MN9Gm37Manager not found")?)?.0;
    let location = |actor: i32| -> Result<[f64; 3], String> {
        let l = fixed_value(&pkg.read_object(actor)?.0, "Location").ok_or("net part without Location")?;
        Ok([l[0], l[1], l[2]])
    };
    let mut nets = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) != "MN9Gm37Manager" || pkg.full_path(e.outer) != "TheWorld.PersistentLevel" {
            continue;
        }
        let own = pkg.read_object(offset as i32 + 1)?.0;
        let mut props = defaults.clone();
        props.0.extend(own.0.iter().cloned());
        let time = |key: &str| props.number(key).unwrap_or(0.0);
        let omen = [time("OmenTime0"), time("OmenTime1")];
        let switch = [time("SwitchTime0") + omen[0], time("SwitchTime1") + omen[1]];
        let start = props.number("StartGroup").unwrap_or(0.0) as i32;
        let mut parts = Vec::new();
        for part in super::exporter::int_array(own.raw("Parts").unwrap_or(&[])) {
            if part <= 0 {
                continue;
            }
            let pprops = pkg.read_object(part)?.0;
            let child = object_value(&pprops, "ChildPart");
            if child <= 0 {
                continue;
            }
            let mut group = pprops.number("GroupNo");
            let archetype = pkg.export(part).archetype;
            if group.is_none() && archetype != 0 {
                if let Some((ap, ai)) = ex.res.resolve(&pkg, archetype)? {
                    group = ap.read_object(ai)?.0.number("GroupNo");
                }
            }
            let (from, to) = (location(part)?, location(child)?);
            parts.push((group.unwrap_or(0.0) as i32, [from[1], from[2], to[1], to[2]]));
        }
        if !parts.is_empty() {
            nets.push((start, switch, omen, parts));
        }
    }
    let mut out = b"MNCN".to_vec();
    out.extend(1u32.to_le_bytes());
    out.extend((nets.len() as u32).to_le_bytes());
    for (start, switch, omen, parts) in &nets {
        out.extend(start.to_le_bytes());
        for v in switch.iter().chain(omen) {
            out.extend((*v as f32).to_le_bytes());
        }
        out.extend((parts.len() as u32).to_le_bytes());
        for (group, line) in parts {
            out.extend(group.to_le_bytes());
            for v in line {
                out.extend((*v as f32).to_le_bytes());
            }
        }
    }
    Ok(out)
}

/// MN9Shell_Zk06Drum's SeLand and BombSound.
pub(super) const DRUM_CUES: [(&str, &str); 2] = [
    ("zk06_drum_land", "Map13_HighWay_Persistent00.Zk06_Sound.ZK06_drumcan_land_Cue"),
    ("gm27_explode", "MN9Game.Gm27_Sound.MN9_Gm27_Explo_Cue"),
];

/// (stage audio key, SoundCue object name): the story stages' enemy and gimmick cues (stages.rs) that the challenge
/// maps cook into their own packages.
const CUES: [(&str, &str); 61] = [
    ("bs05_missile", "MN9_ZK22_missile_Cue"),
    ("ice_break", "MN9_Gm17_Ice_Break_Cue"),
    ("ice_land", "MN9_Gm17_Ice_Fall_Cue"),
    ("zk03_missile", "MN9_zako_missile_Cue"),
    ("zk10_flame", "MN9_ZK10_flame_LP_Cue"),
    ("zk11_bomb", "MN9_SE_ZK11_Bomb_Cue"),
    ("zk11_jump", "MN9_SE_ZK11_Jumpturn_Cue"),
    ("zk11_shot", "MN9_SE_ZK11_FireShot_Cue"),
    ("zk12_bomb", "MN9_ZK12_Bomb_Explo_Cue"),
    ("zk12_bump", "MN9_ZK12_Wall_Crash_Cue"),
    ("zk12_jump", "MN9_ZK12_Jump_Cue"),
    ("zk12_move", "MN9_ZK12_Move_LP_Cue"),
    ("zk12_roll", "MN9_ZK12_Bumup_Turn_Cue"),
    ("zk12_shot", "MN9_ZK12_Bomb_Shot_Cue"),
    ("zk12_tackle", "MN9_ZK12_Tackle_Cue"),
    ("zk12_turn", "MN9_ZK12_Turn_Cue"),
    ("zk14_spout", "ZK14_waterspout_Cue"),
    ("zk16_land", "ZK16_land_Cue"),
    ("zk16_move", "MN9_ZK16_Move_Cue"),
    ("zk16_turn", "MN9_ZK16_Turn_Cue"),
    ("zk18_charge", "ZK18_Charge_Cue"),
    ("zk18_close", "ZK18_Close_Cue"),
    ("zk18_discharge", "ZK18_Discharge_Cue"),
    ("zk18_open", "ZK18_Open_Cue"),
    ("zk19_dig", "MN9_ZK19_Drill_Move_LP_Cue"),
    ("zk19_out", "MN9_ZK19_Ground_Out_Cue"),
    ("zk20_break", "MN9_ZK20_Shot_Break_Cue"),
    ("zk20_herald", "MN9_ZK20_Shot_Herald_Cue"),
    ("zk20_shot", "MN9_ZK20_Shot_Cue"),
    ("zk21_herald", "MN9_ZK21_Explo_Herald_LP_Cue"),
    ("zk21_move", "MN9_ZK21_Move_Cue"),
    ("zk26_combine", "MN9_ZK26_combine_Cue"),
    ("zk26_laser", "MN9_ZK26_laser_LP_Cue"),
    ("zk26_ready", "MN9_ZK26_ready_Cue"),
    ("zk26_separate", "MN9_ZK26_separate_Cue"),
    ("zk27_catch", "MN9_ZK27_Shield_Putaway_Cue"),
    ("zk27_herald", "MN9_ZK27_Attack_Herald_Cue"),
    ("zk27_move", "MN9_ZK27_Move_Cue"),
    ("zk27_return", "MN9_ZK27_Shield_Back_Cue"),
    ("zk27_throw", "MN9_ZK27_Shield_Throw_Cue"),
    ("zk31_antenna_in", "MN9_ZK31_Antenna_In_Cue"),
    ("zk31_antenna_out", "MN9_ZK31_Antenna_Out_Cue"),
    ("zk31_appear", "MN9_ZK31_Apr_Cue"),
    ("zk31_attack", "MN9_ZK31_Electro_Attack_LP_Cue"),
    ("zk31_hide", "MN9_ZK31_Hide_Cue"),
    ("zk34_back", "MN9_ZK34_muzzle_back_Cue"),
    ("zk34_close", "MN9_ZK34_muzzle_close_Cue"),
    ("zk34_dash", "MN9_ZK34_attack_Cue"),
    ("zk34_open", "MN9_ZK34_muzzle_open_Cue"),
    ("zk34_repair", "MN9_ZK34_repair_LP_Cue"),
    ("zk34_search", "MN9_ZK34_Search_LP_Cue"),
    ("zk34_sight", "MN9_ZK34_Enemy_Sight_Cue"),
    ("zk35_omen", "MN9_ZK26_laser_LP_Cue"),
    ("zk36_back", "MN9_ZK36_Axe_back_Cue"),
    ("zk36_detect", "MN9_ZK36_Sensor_Detect_Cue"),
    ("zk36_fly", "MN9_ZK36_Axe_Fly_LP_Cue"),
    ("zk36_hit", "MN9_ZK36_Hit_Axe_Cue"),
    ("zk36_ready", "MN9_ZK36_Axe_Ready_Cue"),
    ("zk36_rolling", "MN9_ZK36_Axe_Rolling_Cue"),
    ("zk36_sensor", "MN9_ZK36_Sensor_LP_Cue"),
    ("zk36_throw", "MN9_ZK36_Axe_Throw_Cue"),
];

/// (stage effects key, ParticleSystem object name the map cooks, the story stage's system): the Mine's and the
/// Prison's stage effects (stages.rs) for the enemies and rocks a challenge map places, and the goal marker (the
/// Emitter at the MN9ChallengeGoalVolume, found by its template name).
const EFFECTS: [(&str, &str, &[&str]); 15] = [
    ("eff_goal", "eff_goal", &["CH_Single_01.Effect.Particle.eff_goal"]),
    ("rock_break", "Gm24_RockBreak_small", &["Map07_Mine_Persistent00.Gm24_Effect.Particle.Gm24_RockBreak"]),
    ("rock_break_small", "Gm24_RockBreak_small", &["Map07_Mine_Persistent00.Gm24_Effect.Particle.Gm24_RockBreak_small"]),
    ("rock_break_hard", "Gm24_RockBreak_small", &["Map07_Mine_Persistent00.Gm24_Effect.Particle.Gm24_RockBreak_hard"]),
    ("zk19_dig", "zk19_dig", &["Map07_Enemy_Level02.Zk19_Effect.Particle.zk19_dig"]),
    ("zk20_muzzle", "zk20_MuzzleFlash", &["Map07_Enemy_Persistent.Zk20_Effect.Particle.zk20_MuzzleFlash"]),
    ("zk20_stone", "zk20_StoneBall", &["Map07_Enemy_Persistent.Zk20_Effect.Particle.zk20_StoneBall"]),
    ("zk20_stone_break", "zk20_StoneBreak", &["Map07_Enemy_Persistent.Zk20_Effect.Particle.zk20_StoneBreak"]),
    ("zk21_explosion", "zk21_Explosion", &["Map07_Mine_Persistent00.Zk21_Effect.Particle.zk21_Explosion"]),
    ("zk21_omen", "zk21_Explosion_Omen", &["Map07_Mine_Persistent00.Zk21_Effect.Particle.zk21_Explosion_Omen"]),
    ("zk34_search", "Zk34_Search", &["Map08_CallStage_Persistent00.Zk34_Effect.Particle.Zk34_Search"]),
    ("zk34_repair", "zk34_restoration", &["Map08_CallStage_Persistent00.Zk34_Effect.Particle.zk34_restoration"]),
    ("zk36_search", "zk36_search", &["Map08_CallStage_Persistent00.Zk36_Effect.Particle.zk36_search"]),
    ("zk36_hit", "zk36_hit", &["Map08_CallStage_Persistent00.Zk36_Effect.Particle.zk36_hit"]),
    ("zk36_rotary", "zk36_rotary", &["Map08_CallStage_Persistent00.Zk36_Effect.Particle.zk36_rotary"]),
];

/// Object names of a class's exports in a package.
fn export_names(pkg: &Package, class: &str) -> Vec<(String, String)> {
    let mut out = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) == class {
            let path = pkg.full_path(offset as i32 + 1);
            out.push((path.rsplit('.').next().unwrap_or("").to_owned(), path));
        }
    }
    out
}

/// The stage cues (audio key, object path) a challenge map's own package carries, plus the Mine's Gm24 rock breaks
/// when it places bedrock.
pub(super) fn stage_cues(ex: &Exporter, map: &str) -> Result<Vec<(String, String)>, String> {
    let pkg = ex.res.package(map)?;
    let cues = export_names(&pkg, "SoundCue");
    let mut out = Vec::new();
    for (key, name) in CUES {
        if let Some((_, path)) = cues.iter().find(|(n, _)| n == name) {
            out.push((key.to_owned(), format!("{map}.{path}")));
        }
    }
    if export_names(&pkg, "ParticleSystem").iter().any(|(n, _)| n == "Gm24_RockBreak_small") {
        out.push(("rock_gravel_break".into(), "MN9Game.Gm24_Sound.MN9_Gm24_Gravel_Break_Cue".into()));
        out.push(("rock_block_break".into(), "MN9Game.Gm24_Sound.MN9_Gm24_Block_Break_Cue".into()));
    }
    if cues.iter().any(|(n, _)| n == "ZK06_drumcan_land_Cue") {
        out.extend(DRUM_CUES.map(|(key, path)| (key.to_owned(), path.to_owned())));
    }
    // 23's oil puddles burn with the Oil Platform's loop (src/oil_platform.h oil_platform_output).
    if !export_names(&pkg, "MN9Gm14Pawn").is_empty() {
        out.push(("gm14_burning".into(), "MN9Game.Gm14_Sound.MN9_Gm14_Oil_Burning_LP_Cue".into()));
    }
    Ok(out)
}

/// The stage effect systems for a challenge map: those whose particle system it cooks.
pub(super) fn stage_effects(ex: &Exporter, map: &str) -> Result<Vec<super::effects::System>, String> {
    let pkg = ex.res.package(map)?;
    let systems = export_names(&pkg, "ParticleSystem");
    Ok(EFFECTS
        .iter()
        .filter(|(_, name, _)| systems.iter().any(|(n, _)| n == name))
        .map(|&(key, _, paths)| (key, paths))
        .collect())
}

pub fn run(ctx: &Context) -> Result<(), String> {
    let only = std::env::var("MN9_STAGES").ok();
    for (index, (name, map)) in CHALLENGES.into_iter().enumerate() {
        ctx.step(index as f32 / CHALLENGES.len() as f32);
        if only.as_deref().is_some_and(|o| !o.split(',').any(|s| s == name)) {
            continue;
        }
        let mut level = Level::new(ctx, Options { diffuse_max: 512, opening_spawn_first: true, ..Options::default() });
        let bytes = level.export(map)?;
        ctx.write(&format!("stages/{name}/level.bin"), &bytes)?;
        for (file, data) in &level.files {
            ctx.write(&format!("stages/{name}/{file}"), data)?;
        }
        super::stages::export_stage(ctx, name, map)?;
        let ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let number = index + 1;
        if FOOTHOLDS.contains(&number) {
            let expected = if number == 23 { 0 } else { 1 };
            ctx.write(&format!("stages/{name}/footholds.bin"), &super::oil::write_challenge_footholds(&ex, map, expected)?)?;
        }
        // The target maps share challenge 4's Zk43 model (src/main.c ENEMY_PATHS).
        if number == 4 {
            super::enemies::write_zk43(ctx, &format!("stages/{name}"))?;
        }
        if WAVES.contains(&number) {
            ctx.write(&format!("stages/{name}/waves.bin"), &write_waves(&ex, map)?)?;
        }
        if NETS.contains(&number) {
            ctx.write(&format!("stages/{name}/nets.bin"), &write_nets(ctx, &ex, map)?)?;
        }
        ctx.write(&format!("stages/{name}/challenge.bin"), &write_challenge(ctx, &ex, number, map)?)?;
    }
    Ok(())
}
