//! The Battle Colosseum's Kismet (Map15_COLO_Persistent00), appended to stages/colo/blocks.bin v2 (src/colosseum.h):
//!
//! - Gm45 starts: u32 count; per start event u32 kind (0: Beck touches the box, 1: the start battle is over), f32 y0 z0
//!   y1 z1, u32 count, per block u32 index (into the block records) and f32 time. Gimmicks' SeqEvent_HostPlayerTouch
//!   (and StartForceBattle.Sequence_50's Out) run chains of Gm45_MoveStart remote events and Delays.
//! - Forced battles: u32 count; per battle u32 kind (0: StartForceBattle at the stage start, 1: ElevatorBattle), f32
//!   SecondsToClear (SeqAct_ForcedBattleTimeClear, 0: none), u32 size and an MNCW v3 wave chain (challenges.rs
//!   wave_chain). The elevator's five GenerateEnemySets each have their own trigger.
//! - Gm47 elevator: u32 count (0 / 1); its actor name (32 bytes), f32 Location, MoveVelocity, MoveAccelerateTime,
//!   FallVelocity, FallAccelerateTime, MoveDistance1st / 2nd / Final, MoveSignTime, MoveStopTime1st / 2nd, the box of
//!   the trigger starting ElevatorBattle, the box of the one ending its kill count, u32 EnemiesToKill
//!   (SeqAct_ForcedBattleKillCount).

use std::rc::Rc;

use super::audio::{Alternatives, AudioExporter};
use super::challenges::wave_chain;
use super::exporter::{fixed_value, int_array, name_value, object_value, Exporter};
use crate::ue3::package::{props_array, Package, Props};

const PERSISTENT: &str = "Map15_COLO_Persistent00";
const MAIN: &str = "TheWorld.PersistentLevel.Main_Sequence";
pub(super) const UPDRAFT_CUE: &str = "colo_updraft";

/// MN9U v1: wind count, world-space min/max/velocity triples, then one ambient position, radii and gain range.
pub(super) fn updraft(
    ex: &Exporter,
    audio: &mut AudioExporter,
) -> Result<(Vec<u8>, Alternatives), String> {
    let winds = ex.actors(&[PERSISTENT.to_owned()], &["MN9WindVolume"])?;
    if winds.len() != 5 {
        return Err(format!(
            "Colosseum: expected five wind volumes, got {}",
            winds.len()
        ));
    }
    let mut out = b"MN9U".to_vec();
    out.extend(1u32.to_le_bytes());
    out.extend((winds.len() as u32).to_le_bytes());
    for wind in winds {
        let name = wind.package.object_name(wind.index);
        if fixed_value(&wind.props, "Rotation").is_some_and(|r| r.iter().any(|&v| v != 0.0)) {
            return Err(format!("Colosseum: rotated wind brush {name}"));
        }
        let (center, extent) = ex
            .brush_box(&wind.package, &wind.props)?
            .ok_or_else(|| format!("Colosseum: wind {name} has no brush bounds"))?;
        let min: [f32; 3] = std::array::from_fn(|i| (center[i] - extent[i]) as f32);
        let max: [f32; 3] = std::array::from_fn(|i| (center[i] + extent[i]) as f32);
        let velocity: [f64; 3] = fixed_value(&wind.props, "ZoneVelocity")
            .and_then(|v| v.try_into().ok())
            .ok_or_else(|| format!("Colosseum: wind {name} has no ZoneVelocity"))?;
        let velocity = velocity.map(|v| v as f32);
        let fields = min.into_iter().chain(max).chain(velocity);
        if !fields.clone().all(f32::is_finite) || min.iter().zip(max).any(|(&min, max)| min >= max)
        {
            return Err(format!(
                "Colosseum: invalid wind box or velocity for {name}"
            ));
        }
        for value in fields {
            out.extend(value.to_le_bytes());
        }
    }
    let sound = audio.ambient_loop(&format!(
        "{PERSISTENT}.TheWorld.PersistentLevel.AmbientSoundSimple_19"
    ))?;
    for value in sound
        .position
        .into_iter()
        .chain(sound.radii)
        .chain(sound.gain)
    {
        out.extend(value.to_le_bytes());
    }
    Ok((out, sound.cue))
}

#[test]
#[ignore = "requires Linux retail game data; set MN9_TEST_SOURCE to the game installation"]
fn colosseum_updraft_source() {
    use super::{console_report, Context, DlcMode, Platform, Quality, Source};
    use crate::ue3::resolver::Resolver;

    let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
    let source = Source::open(std::path::Path::new(&root), DlcMode::None).unwrap();
    assert!(matches!(source.platform, Platform::Linux));
    let ctx = Context {
        resolver: Resolver::new(&source.cooked).unwrap(),
        source,
        out: std::env::temp_dir(),
        languages: Default::default(),
        quality: Quality::Standard,
        ray_reflection: false,
        report: console_report(true),
        span: Default::default(),
    };
    let ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let mut audio = AudioExporter::new(&ctx);
    let (metadata, cue) = updraft(&ex, &mut audio).unwrap();
    let u32_at = |offset| u32::from_le_bytes(metadata[offset..offset + 4].try_into().unwrap());
    let f32_at = |offset| f32::from_bits(u32_at(offset));
    assert_eq!(&metadata[..4], b"MN9U");
    assert_eq!((u32_at(4), u32_at(8), metadata.len()), (1, 5, 220));
    for (i, (y0, y1)) in [
        (34880.0, 37888.0),
        (38400.0, 39936.0),
        (40448.0, 42496.0),
        (43008.0, 43520.0),
        (44032.0, 44544.0),
    ]
    .into_iter()
    .enumerate()
    {
        let values: [f32; 9] = std::array::from_fn(|k| f32_at(12 + i * 36 + k * 4));
        assert_eq!(
            values,
            [-512.0, y0, -2396.304, 512.0, y1, 1820.304, 0.0, 0.0, 400.0]
        );
    }
    let sound: [f32; 7] = std::array::from_fn(|k| f32_at(192 + k * 4));
    assert_eq!(
        sound,
        [-2021.035, 40420.484, -969.0371, 7000.0, 7300.0, 0.5, 1.0]
    );
    assert_eq!(cue, vec![(1.0, vec![(0, 0.5625, 1.0, 1.0, 1)])]);
    let [(ogg, duration)] = audio.waves.as_slice() else {
        panic!("expected one wave")
    };
    assert!(ogg.starts_with(b"OggS"));
    assert!((duration - 1.611882).abs() < 0.00001);
    let bank = audio.write(&[(UPDRAFT_CUE.to_owned(), cue)], &[], &[]);
    assert_eq!(&bank[..4], b"MN9A");
    let cue_offset = 32 + ogg.len().div_ceil(4) * 4;
    assert_eq!(
        &bank[cue_offset..cue_offset + UPDRAFT_CUE.len()],
        UPDRAFT_CUE.as_bytes()
    );
    assert_eq!(&bank[bank.len() - 4..], &1u32.to_le_bytes());
}

fn links(pkg: &Package, raw: Option<&[u8]>) -> Vec<Props> {
    raw.and_then(|raw| props_array(&pkg.names, raw).ok()).unwrap_or_default()
}

/// The ops one output of a sequence op leads to, with the link's ActivateDelay.
fn outputs(pkg: &Package, props: &Props, desc: &str) -> Vec<(i32, f64)> {
    let mut out = Vec::new();
    for link in links(pkg, props.raw("OutputLinks")) {
        if name_value(&link, "LinkDesc").as_deref() != Some(desc) {
            continue;
        }
        let delay = link.number("ActivateDelay").unwrap_or(0.0);
        for target in links(pkg, link.raw("Links")) {
            let op = object_value(&target, "LinkedOp");
            if op > 0 {
                out.push((op, delay));
            }
        }
    }
    out
}

fn variables(pkg: &Package, props: &Props, desc: &str) -> Vec<i32> {
    links(pkg, props.raw("VariableLinks"))
        .into_iter()
        .filter(|link| name_value(link, "LinkDesc").as_deref() == Some(desc))
        .flat_map(|link| int_array(link.raw("LinkedVariables").unwrap_or(&[])))
        .filter(|&v| v > 0)
        .collect()
}

fn ops_in(pkg: &Package, sequence: i32, class: &str) -> Vec<i32> {
    super::factory::ops_in(pkg, sequence, class)
}

fn class(pkg: &Package, op: i32) -> &str {
    pkg.class_of(pkg.export(op))
}

/// A SeqVar_Named's FindVarName, resolved to the variable of that VarName (SeqVar_Float / SeqVar_Object).
fn resolve_var(pkg: &Package, var: i32) -> Result<(String, Props), String> {
    let props = pkg.read_object(var)?.0;
    let kind = class(pkg, var).to_owned();
    if kind != "SeqVar_Named" {
        return Ok((kind, props));
    }
    let want = name_value(&props, "FindVarName").unwrap_or_default();
    for (offset, e) in pkg.exports.iter().enumerate() {
        let index = offset as i32 + 1;
        let c = pkg.class_of(e);
        if !c.starts_with("SeqVar_") || c == "SeqVar_Named" {
            continue;
        }
        let vprops = pkg.read_object(index)?.0;
        if name_value(&vprops, "VarName").as_deref() == Some(want.as_str()) {
            return Ok((c.to_owned(), vprops));
        }
    }
    Err(format!("colo: no variable named {want}"))
}

/// A SeqAct_Delay's Duration: its own, its linked variable's, or Default__SeqAct_Delay's 1 s.
fn delay_of(pkg: &Package, op: i32) -> Result<f64, String> {
    let props = pkg.read_object(op)?.0;
    if let Some(&var) = variables(pkg, &props, "Duration").first() {
        if let Some(v) = resolve_var(pkg, var)?.1.number("FloatValue") {
            return Ok(v);
        }
    }
    Ok(props.number("Duration").unwrap_or(1.0))
}

fn actor_of(pkg: &Package, var: i32) -> Result<i32, String> {
    Ok(object_value(&resolve_var(pkg, var)?.1, "ObjValue"))
}

/// A trigger actor's CylinderComponent as y0 z0 y1 z1.
fn cylinder_box(pkg: &Package, actor: i32) -> Result<[f64; 4], String> {
    let props = pkg.read_object(actor)?.0;
    let at = fixed_value(&props, "Location").ok_or("colo: trigger without Location")?;
    let cylinder = pkg.read_object(object_value(&props, "CylinderComponent"))?.0;
    let r = cylinder.number("CollisionRadius").unwrap_or(40.0);
    let h = cylinder.number("CollisionHeight").unwrap_or(40.0);
    Ok([at[1] - r, at[2] - h, at[1] + r, at[2] + h])
}

/// Follows Gm45_MoveStart remote events and Delays from `op` at time `t`.
fn block_starts(pkg: &Package, op: i32, t: f64, names: &[String], out: &mut Vec<(u32, f64)>, depth: u32) -> Result<(), String> {
    if depth > 64 {
        return Ok(());
    }
    let props = pkg.read_object(op)?.0;
    match class(pkg, op) {
        "SeqAct_ActivateRemoteEvent" if name_value(&props, "EventName").as_deref() == Some("Gm45_MoveStart") => {
            for var in variables(pkg, &props, "Instigator") {
                let actor = actor_of(pkg, var)?;
                let name = pkg.object_name(actor);
                if let Some(index) = names.iter().position(|n| n == name) {
                    out.push((index as u32, t));
                }
            }
            for (next, delay) in outputs(pkg, &props, "Out") {
                block_starts(pkg, next, t + delay, names, out, depth + 1)?;
            }
        }
        "SeqAct_Delay" => {
            let duration = delay_of(pkg, op)?;
            for (next, delay) in outputs(pkg, &props, "Finished") {
                block_starts(pkg, next, t + duration + delay, names, out, depth + 1)?;
            }
        }
        _ => {}
    }
    Ok(())
}

/// The Delays from `op` to `target` (depth first), or None when it does not get there.
fn delay_to(pkg: &Package, op: i32, target: i32, depth: u32) -> Result<Option<f64>, String> {
    if op == target {
        return Ok(Some(0.0));
    }
    if depth > 16 || class(pkg, op) != "SeqAct_Delay" {
        return Ok(None);
    }
    let duration = delay_of(pkg, op)?;
    for (next, delay) in outputs(pkg, &pkg.read_object(op)?.0, "Finished") {
        if let Some(rest) = delay_to(pkg, next, target, depth + 1)? {
            return Ok(Some(duration + delay + rest));
        }
    }
    Ok(None)
}

fn first_number(pkg: &Package, sequence: i32, class_name: &str, key: &str) -> Result<f64, String> {
    for op in ops_in(pkg, sequence, class_name) {
        if let Some(v) = pkg.read_object(op)?.0.number(key) {
            return Ok(v);
        }
    }
    Ok(0.0)
}

fn put_f32(out: &mut Vec<u8>, v: f64) {
    out.extend((v as f32).to_le_bytes());
}

fn put_box(out: &mut Vec<u8>, b: [f64; 4]) {
    for v in b {
        put_f32(out, v);
    }
}

/// A set of a forced battle: a Sequence holding the SurviverNum check.
fn is_set(pkg: &Package, op: i32) -> bool {
    class(pkg, op) == "Sequence" && !ops_in(pkg, op, "SeqCond_CompareInt").is_empty()
}

/// The v2 sections after the block records; `names` are the blocks' actor names in record order.
pub fn kismet(ex: &Exporter, names: &[String]) -> Result<Vec<u8>, String> {
    let pkg: Rc<Package> = ex.res.package(PERSISTENT)?;
    let main = pkg.lookup(MAIN).ok_or("colo: no Main_Sequence")?;
    let start = pkg.lookup(&format!("{MAIN}.StartForceBattle")).ok_or("colo: no StartForceBattle")?;
    let battle = pkg.lookup(&format!("{MAIN}.StartForceBattle.Sequence_50")).ok_or("colo: no Sequence_50")?;
    let elevator = pkg.lookup(&format!("{MAIN}.ElevatorBattle")).ok_or("colo: no ElevatorBattle")?;
    let elevator_sets = pkg
        .lookup(&format!("{MAIN}.ElevatorBattle.ElevatorForcedBattle"))
        .ok_or("colo: no ElevatorForcedBattle")?;
    let gimmicks = pkg.lookup(&format!("{MAIN}.Gimmicks")).ok_or("colo: no Gimmicks")?;

    // Gm45 starts.
    let mut events: Vec<(u32, [f64; 4], Vec<(u32, f64)>)> = Vec::new();
    for touch in ops_in(&pkg, gimmicks, "SeqEvent_HostPlayerTouch") {
        let props = pkg.read_object(touch)?.0;
        let area = cylinder_box(&pkg, object_value(&props, "Originator"))?;
        let mut starts = Vec::new();
        for (op, delay) in outputs(&pkg, &props, "Touch") {
            block_starts(&pkg, op, delay, names, &mut starts, 0)?;
        }
        if !starts.is_empty() {
            events.push((0, area, starts));
        }
    }
    let mut after = Vec::new();
    for (op, delay) in outputs(&pkg, &pkg.read_object(battle)?.0, "Out") {
        block_starts(&pkg, op, delay, names, &mut after, 0)?;
    }
    if !after.is_empty() {
        events.push((1, [0.0; 4], after));
    }
    events.sort_by(|a, b| a.0.cmp(&b.0).then(a.1[0].total_cmp(&b.1[0])));

    // StartForceBattle: its activation's Delays up to Sequence_50, whose activation starts the first set; the trigger
    // is the stage's opening PlayerStart (the platform starts it once the stage intro is over).
    let mut battles: Vec<(u32, f64, Vec<u8>)> = Vec::new();
    let mut wait = None;
    for event in ops_in(&pkg, start, "SeqEvent_SequenceActivated") {
        for (op, delay) in outputs(&pkg, &pkg.read_object(event)?.0, "Out") {
            if let Some(d) = delay_to(&pkg, op, battle, 0)? {
                wait = Some(d + delay);
            }
        }
    }
    let wait = wait.ok_or("colo: StartForceBattle never reaches Sequence_50")?;
    let mut first = None;
    for event in ops_in(&pkg, battle, "SeqEvent_SequenceActivated") {
        first = outputs(&pkg, &pkg.read_object(event)?.0, "Out").into_iter().map(|o| o.0).find(|&op| is_set(&pkg, op));
    }
    let first = first.ok_or("colo: Sequence_50 starts no set")?;
    let mut spawn = None;
    for (offset, e) in pkg.exports.iter().enumerate() {
        let index = offset as i32 + 1;
        if pkg.class_of(e) != "PlayerStart" || pkg.full_path(e.outer) != "TheWorld.PersistentLevel" {
            continue;
        }
        let props = pkg.read_object(index)?.0;
        if props.number("ExtraCost").unwrap_or(0.0) == 0.0 {
            spawn = fixed_value(&props, "Location");
        }
    }
    let spawn = spawn.ok_or("colo: no opening PlayerStart")?;
    let area = [spawn[1] - 600.0, spawn[2] - 600.0, spawn[1] + 600.0, spawn[2] + 600.0];
    let clear = first_number(&pkg, start, "SeqAct_ForcedBattleTimeClear", "SecondsToClear")?;
    battles.push((0, clear, wave_chain(ex, &pkg, area, wait, first, &is_set)?));

    // ElevatorBattle: MN9HostPlayerTrigger -> CheckPassRestartId No -> ElevatorBattle starts GenerateEnemySet_0; the
    // others follow the touched Triggers in the shaft.
    let mut start_box = None;
    for touch in ops_in(&pkg, main, "SeqEvent_HostPlayerTouch") {
        let props = pkg.read_object(touch)?.0;
        for (check, _) in outputs(&pkg, &props, "Touch") {
            if class(&pkg, check) != "SeqCond_CheckPassRestartId" {
                continue;
            }
            if outputs(&pkg, &pkg.read_object(check)?.0, "No").iter().any(|o| o.0 == elevator) {
                start_box = Some(cylinder_box(&pkg, object_value(&props, "Originator"))?);
            }
        }
    }
    let start_box = start_box.ok_or("colo: nothing starts ElevatorBattle")?;
    for event in ops_in(&pkg, elevator_sets, "SeqEvent_SequenceActivated") {
        for (op, _) in outputs(&pkg, &pkg.read_object(event)?.0, "Out") {
            if is_set(&pkg, op) {
                battles.push((1, 0.0, wave_chain(ex, &pkg, start_box, 0.0, op, &is_set)?));
            }
        }
    }
    let mut touched = Vec::new();
    for touch in ops_in(&pkg, elevator_sets, "SeqEvent_Touch") {
        let props = pkg.read_object(touch)?.0;
        let area = cylinder_box(&pkg, object_value(&props, "Originator"))?;
        for (op, _) in outputs(&pkg, &props, "Touched") {
            if is_set(&pkg, op) {
                touched.push((area, op));
            }
        }
    }
    touched.sort_by(|a, b| b.0[1].total_cmp(&a.0[1])); // top first, as the elevator goes down
    for (area, op) in touched {
        battles.push((1, 0.0, wave_chain(ex, &pkg, area, 0.0, op, &is_set)?));
    }

    // MN9Gm47Pawn: the placed actor over Default__MN9Gm47Pawn.
    let script = ex.res.package("MN9Game")?;
    let defaults = script.read_object(script.lookup("Default__MN9Gm47Pawn").ok_or("Default__MN9Gm47Pawn")?)?.0;
    let mut gm47 = None;
    for (offset, e) in pkg.exports.iter().enumerate() {
        let index = offset as i32 + 1;
        if pkg.class_of(e) == "MN9Gm47Pawn" && pkg.full_path(e.outer) == "TheWorld.PersistentLevel" {
            gm47 = Some(index);
        }
    }
    let mut end_box = None;
    for touch in ops_in(&pkg, elevator, "SeqEvent_HostPlayerTouch") {
        end_box = Some(cylinder_box(&pkg, object_value(&pkg.read_object(touch)?.0, "Originator"))?);
    }
    let kills = first_number(&pkg, elevator, "SeqAct_ForcedBattleKillCount", "EnemiesToKill")?;

    let mut out = Vec::new();
    out.extend((events.len() as u32).to_le_bytes());
    for (kind, area, starts) in &events {
        out.extend(kind.to_le_bytes());
        put_box(&mut out, *area);
        out.extend((starts.len() as u32).to_le_bytes());
        for (block, t) in starts {
            out.extend(block.to_le_bytes());
            put_f32(&mut out, *t);
        }
    }
    out.extend((battles.len() as u32).to_le_bytes());
    for (kind, clear, blob) in &battles {
        out.extend(kind.to_le_bytes());
        put_f32(&mut out, *clear);
        out.extend((blob.len() as u32).to_le_bytes());
        out.extend(blob);
    }
    match gm47 {
        Some(actor) => {
            let props = pkg.read_object(actor)?.0;
            let value = |key: &str, fallback: f64| props.number(key).or_else(|| defaults.number(key)).unwrap_or(fallback);
            let location = fixed_value(&props, "Location").ok_or("colo: Gm47 without Location")?;
            out.extend(1u32.to_le_bytes());
            let mut field = [0u8; 32];
            let name = pkg.object_name(actor).as_bytes();
            field[..name.len().min(31)].copy_from_slice(&name[..name.len().min(31)]);
            out.extend(field);
            for v in location.iter().take(3) {
                put_f32(&mut out, *v);
            }
            for (key, fallback) in [
                ("MoveVelocity", 50.0),
                ("MoveAccelerateTime", 2.0),
                ("FallVelocity", 1800.0),
                ("FallAccelerateTime", 2.0),
                ("MoveDistance1st", 1536.0),
                ("MoveDistance2nd", 256.0),
                ("MoveDistanceFinal", 1280.0),
                ("MoveSignTime", 2.0),
                ("MoveStopTime1st", 2.0),
                ("MoveStopTime2nd", 2.0),
            ] {
                put_f32(&mut out, value(key, fallback));
            }
            put_box(&mut out, start_box);
            put_box(&mut out, end_box.ok_or("colo: nothing ends the elevator's kill count")?);
            out.extend((kills as u32).to_le_bytes());
        }
        None => out.extend(0u32.to_le_bytes()),
    }
    Ok(out)
}
