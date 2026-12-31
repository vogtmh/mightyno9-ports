//! The Capitol Building (Map12_WH) -> stages/wh/capitol.bin (MN9w): its rooms are linked by teleporting doors.
//! Each MN9HostPlayerTrigger touch sets TelepNo (Main_Sequence.Teleport_N) and SubSeq_UIFade fades out, picks the
//! SubSeq_FadeSet* for that number (Switch link N, CompareInt "A == B" for 0), whose SeqAct_Teleport moves Beck to
//! a Note and whose remote event names the room he enters.
//!
//! v1: u32 count; per door: i32 TelepNo, f32 trigger y0 z0 y1 z1, f32 destination y z (Note: cylinder centre),
//! i32 room (No_* variables: StateDining 0, HallA 1, ColorRoom 2, HallB 3, EastRoom 4, HallC 5, Entrance 6,
//! HallD 7).
//! v2 adds Countershade's hiding places (SubSeq_Bs08GmTelepRoom, Gm36 rooms 1..4 = State Dining, Color Room,
//! East Room, Entrance): per room u32 count, 3 x f32 x y z; then the boss floor entry (SubSeq_PlToBsRoomTelep's
//! Note) x y z.
//! v3 adds the laser nets (MN9Gm37Manager): u32 count; per net u32 part count, per part (MN9Gm37Parent) i32 GroupNo
//! (its archetype's) and f32 y z of the part and of its ChildPart.
//! v4 adds the Entrance forced battle (SubSeq_Entrance_ForcedBattle): u32 door count, per door (MN9Gm38Pawn) f32 y z;
//! u32 spawn count, per SubSeq_CreateEnemy factory i32 phase (Phase_1_1 0, 1_2 1, 2_1 2, 2_2 3, 3_1 4, 3_2 5,
//! 3_3 6), i32 big jump (Zk32_ForceBattle_BigJump), f32 x y z of its spawn Note.
//! v5 adds the guns (MN9Gm35Pawn): u32 count; per gun i32 SetType (Gm35_UseBit 0, Gm35_AimingPlayer 1), f32 y0 y1 of
//! its RespawnInformation.BaseParent volume, f32 MinFireLocationZ MaxFireLocationZ, u32 bit count, per bit
//! (MN9Gm35Bit whose ParentPawn it is) f32 y z. Then u32 count, per BlockingVolume / MN9PlayerOnlyVolume on the
//! plane (level.bin has them as plain collision) f32 y0 z0 y1 z1: the guns' shells fly through them.
//! v6: each gun has i32 bShootFromRight (its side while Countershade is in no room) after SetType.

use std::collections::HashMap;

use super::exporter::{fixed_value, int_array, name_value, object_value, Exporter};
use crate::ue3::package::{props_array, props_struct, Package, Props, Value};

pub const PERSISTENT: &str = "Map12_WH_Persistent00";
const ROOMS: [&str; 8] = [
    "StateDining",
    "HallA",
    "ColorRoom",
    "HallB",
    "EastRoom",
    "HallC",
    "Entrance",
    "HallD",
];

fn links(pkg: &Package, raw: Option<&[u8]>) -> Vec<Props> {
    raw.and_then(|raw| props_array(&pkg.names, raw).ok())
        .unwrap_or_default()
}

fn put(out: &mut Vec<u8>, bytes: &[u8]) {
    out.extend_from_slice(bytes);
}

/// The variables linked to a sequence op's variable link `desc`.
fn variables(pkg: &Package, props: &Props, desc: &str) -> Vec<i32> {
    links(pkg, props.raw("VariableLinks"))
        .into_iter()
        .filter(|link| name_value(link, "LinkDesc").as_deref() == Some(desc))
        .flat_map(|link| int_array(link.raw("LinkedVariables").unwrap_or(&[])))
        .collect()
}

/// (first op of each output link) of a sequence op.
fn outputs(pkg: &Package, props: &Props) -> Vec<Vec<i32>> {
    links(pkg, props.raw("OutputLinks"))
        .into_iter()
        .map(|link| {
            links(pkg, link.raw("Links"))
                .iter()
                .map(|l| object_value(l, "LinkedOp"))
                .collect()
        })
        .collect()
}

fn ops_in(pkg: &Package, sequence: i32, class: &str) -> Vec<i32> {
    pkg.exports
        .iter()
        .enumerate()
        .filter(|(_, e)| e.outer == sequence && pkg.class_of(e) == class)
        .map(|(o, _)| o as i32 + 1)
        .collect()
}

pub fn write(ex: &Exporter) -> Result<Vec<u8>, String> {
    let pkg = ex.res.package(PERSISTENT)?;
    let fade = pkg
        .lookup("TheWorld.PersistentLevel.Main_Sequence.SubSeq_UIFade")
        .ok_or("SubSeq_UIFade not found")?;
    // TelepNo -> FadeSet sequence.
    let mut fade_sets: HashMap<i32, i32> = HashMap::new();
    for switch in ops_in(&pkg, fade, "SeqAct_Switch") {
        let props = pkg.read_object(switch)?.0;
        let out = outputs(&pkg, &props);
        if out.iter().filter(|l| !l.is_empty()).count() < 15 {
            continue;
        }
        for (k, ops) in out.iter().enumerate() {
            if let Some(&op) = ops.first() {
                fade_sets.insert(k as i32 + 1, op);
            }
        }
    }
    for compare in ops_in(&pkg, fade, "SeqCond_CompareInt") {
        let props = pkg.read_object(compare)?.0;
        for link in links(&pkg, props.raw("OutputLinks")) {
            if name_value(&link, "LinkDesc").as_deref() != Some("A == B") {
                continue;
            }
            if let Some(op) = links(&pkg, link.raw("Links")).first() {
                fade_sets.entry(0).or_insert(object_value(op, "LinkedOp"));
            }
        }
    }
    if fade_sets.len() != 16 {
        return Err(format!("capitol: {} fade sets", fade_sets.len()));
    }
    let location = |actor: i32| -> Result<Vec<f64>, String> {
        fixed_value(&pkg.read_object(actor)?.0, "Location").ok_or_else(|| "no Location".to_owned())
    };
    let mut doors = Vec::new();
    let main = pkg
        .lookup("TheWorld.PersistentLevel.Main_Sequence")
        .ok_or("Main_Sequence not found")?;
    for touch in ops_in(&pkg, main, "SeqEvent_HostPlayerTouch") {
        let props = pkg.read_object(touch)?.0;
        let Some(&teleport) = outputs(&pkg, &props).iter().flatten().next() else {
            continue;
        };
        if !pkg.object_name(teleport).starts_with("Teleport_") {
            continue;
        }
        let mut number = None;
        for set in ops_in(&pkg, teleport, "SeqAct_SetInt") {
            let sprops = pkg.read_object(set)?.0;
            for var in variables(&pkg, &sprops, "Value") {
                number = Some(pkg.read_object(var)?.0.number("IntValue").unwrap_or(0.0) as i32);
            }
        }
        let number = number.ok_or("capitol: door without TelepNo")?;
        let set = fade_sets[&number];
        let mut destination = None;
        for t in ops_in(&pkg, set, "SeqAct_Teleport") {
            let tprops = pkg.read_object(t)?.0;
            for var in variables(&pkg, &tprops, "Destination") {
                let note = object_value(&pkg.read_object(var)?.0, "ObjValue");
                if note > 0 {
                    destination = Some(location(note)?);
                }
            }
        }
        let mut room = None;
        for event in ops_in(&pkg, set, "SeqAct_ActivateRemoteEvent") {
            let name = name_value(&pkg.read_object(event)?.0, "EventName").unwrap_or_default();
            if let Some(k) = ROOMS.iter().position(|r| *r == name) {
                room = Some(k as i32);
            }
        }
        let trigger = object_value(&props, "Originator");
        let tprops = pkg.read_object(trigger)?.0;
        let cylinder = pkg.read_object(object_value(&tprops, "CollisionComponent"))?.0;
        let (r, h) = (
            cylinder.number("CollisionRadius").unwrap_or(40.0),
            cylinder.number("CollisionHeight").unwrap_or(40.0),
        );
        let at = location(trigger)?;
        let to = destination.ok_or("capitol: fade set without a teleport")?;
        doors.push((
            number,
            [at[1] - r, at[2] - h, at[1] + r, at[2] + h],
            [to[1], to[2]],
            room.ok_or("capitol: fade set without a room")?,
        ));
    }
    doors.sort_by_key(|d| d.0);
    if doors.len() != 16 {
        return Err(format!("capitol: {} doors", doors.len()));
    }
    // SubSeq_Bs08GmTelepRoom: Switch on NextRoom (1..4) -> a sequence teleporting Countershade (MN9Gm36Pawn) to
    // one of its room's Notes at random.
    let telep_room = pkg
        .lookup("TheWorld.PersistentLevel.Main_Sequence.SubSeq_Bs08GmTelepRoom")
        .ok_or("SubSeq_Bs08GmTelepRoom not found")?;
    let mut shade_rooms: Vec<Vec<[f64; 3]>> = Vec::new();
    for switch in ops_in(&pkg, telep_room, "SeqAct_Switch") {
        let props = pkg.read_object(switch)?.0;
        for ops in outputs(&pkg, &props) {
            let Some(&sequence) = ops.first() else { continue };
            let mut notes: Vec<[f64; 3]> = Vec::new();
            for t in ops_in(&pkg, sequence, "SeqAct_Teleport") {
                let tprops = pkg.read_object(t)?.0;
                for var in variables(&pkg, &tprops, "Destination") {
                    let note = object_value(&pkg.read_object(var)?.0, "ObjValue");
                    let at = location(note)?;
                    let p = [at[0], at[1], at[2]];
                    if !notes.contains(&p) {
                        notes.push(p);
                    }
                }
            }
            notes.sort_by(|a, b| a[1].total_cmp(&b[1]));
            shade_rooms.push(notes);
        }
    }
    if shade_rooms.len() != 4 || shade_rooms.iter().any(|n| n.is_empty() || n.len() > 3) {
        return Err("capitol: Countershade's rooms not found".into());
    }
    // SubSeq_PlToBsRoomTelep teleports Beck to the boss floor.
    let boss_telep = pkg
        .lookup("TheWorld.PersistentLevel.Main_Sequence.SubSeq_PlToBsRoomTelep")
        .ok_or("SubSeq_PlToBsRoomTelep not found")?;
    let mut boss_entry = None;
    for t in ops_in(&pkg, boss_telep, "SeqAct_Teleport") {
        let tprops = pkg.read_object(t)?.0;
        for var in variables(&pkg, &tprops, "Destination") {
            boss_entry = Some(location(object_value(&pkg.read_object(var)?.0, "ObjValue"))?);
        }
    }
    let boss_entry = boss_entry.ok_or("capitol: no boss floor teleport")?;
    let mut nets: Vec<Vec<(i32, [f64; 4])>> = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) != "MN9Gm37Manager" || pkg.full_path(e.outer) != "TheWorld.PersistentLevel" {
            continue;
        }
        let props = pkg.read_object(offset as i32 + 1)?.0;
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
            nets.push(parts);
        }
    }
    let battle = pkg
        .lookup("TheWorld.PersistentLevel.Main_Sequence.SubSeq_Entrance_ForcedBattle")
        .ok_or("SubSeq_Entrance_ForcedBattle not found")?;
    let mut battle_doors: Vec<[f64; 2]> = Vec::new();
    for var in ops_in(&pkg, battle, "SeqVar_Object") {
        let target = object_value(&pkg.read_object(var)?.0, "ObjValue");
        if target > 0 && pkg.class_of(pkg.export(target)) == "MN9Gm38Pawn" {
            let at = location(target)?;
            battle_doors.push([at[1], at[2]]);
        }
    }
    battle_doors.sort_by(|a, b| a[0].total_cmp(&b[0]));
    const PHASES: [&str; 7] = [
        "Phase_1_1", "Phase_1_2", "Phase_2_1", "Phase_2_2", "Phase_3_1", "Phase_3_2", "Phase_3_3",
    ];
    let create = pkg
        .lookup("TheWorld.PersistentLevel.Main_Sequence.SubSeq_Entrance_ForcedBattle.SubSeq_CreateEnemy")
        .ok_or("SubSeq_CreateEnemy not found")?;
    let mut spawns: Vec<(i32, i32, [f64; 3])> = Vec::new();
    for op in ops_in(&pkg, create, "SeqAct_ActorFactoryArchetype") {
        let props = pkg.read_object(op)?.0;
        let mut phase = None;
        for var in variables(&pkg, &props, "Spawned") {
            let name = name_value(&pkg.read_object(var)?.0, "FindVarName").unwrap_or_default();
            phase = PHASES.iter().position(|p| *p == name);
        }
        let mut note = None;
        for var in variables(&pkg, &props, "Spawn Point") {
            let target = object_value(&pkg.read_object(var)?.0, "ObjValue");
            if target > 0 {
                note = Some(location(target)?);
            }
        }
        // The "Spawn Archetype" variable overrides the factory's ArchetypeActor.
        let factory = object_value(&props, "Factory");
        let mut archetype = if factory > 0 {
            object_value(&pkg.read_object(factory)?.0, "ArchetypeActor")
        } else {
            0
        };
        for var in variables(&pkg, &props, "Spawn Archetype") {
            let target = object_value(&pkg.read_object(var)?.0, "ObjValue");
            if target != 0 {
                archetype = target;
            }
        }
        let big = archetype != 0 && pkg.object_name(archetype).contains("BigJump");
        let (Some(phase), Some(at)) = (phase, note) else {
            return Err("capitol: forced battle factory without phase or spawn point".into());
        };
        spawns.push((phase as i32, i32::from(big), [at[0], at[1], at[2]]));
    }
    spawns.sort_by_key(|s| s.0);
    // (pawn, SetType, bShootFromRight, [y0, y1, min z, max z], bits) per gun; properties fall back to the
    // archetype, then Default__MN9Gm35Pawn (AimingPlayer, from the right, 1700..1900).
    let mut guns: Vec<(i32, i32, i32, [f64; 4], Vec<[f64; 2]>)> = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) != "MN9Gm35Pawn" || pkg.full_path(e.outer) != "TheWorld.PersistentLevel"
        {
            continue;
        }
        let index = offset as i32 + 1;
        let props = pkg.read_object(index)?.0;
        let archetype = if e.archetype != 0 {
            match ex.res.resolve(&pkg, e.archetype)? {
                Some((ap, ai)) => Some(ap.read_object(ai)?.0),
                None => None,
            }
        } else {
            None
        };
        let number = |key: &str, default: f64| {
            props
                .number(key)
                .or_else(|| archetype.as_ref().and_then(|a| a.number(key)))
                .unwrap_or(default)
        };
        let set_type = name_value(&props, "SetType")
            .or_else(|| archetype.as_ref().and_then(|a| name_value(a, "SetType")))
            .map_or(1, |name| i32::from(name != "Gm35_UseBit"));
        let from_right = [Some(&props), archetype.as_ref()]
            .into_iter()
            .flatten()
            .find_map(|p| match p.get("bShootFromRight") {
                Some(Value::Bool(b)) => Some(*b),
                _ => None,
            })
            .unwrap_or(true);
        let respawn = props_struct(
            &pkg.names,
            props
                .raw("RespawnInformation")
                .ok_or("capitol: gun without volume")?,
        )?;
        let volume = object_value(&respawn, "BaseParent");
        let (center, half) = ex
            .brush_box(&pkg, &pkg.read_object(volume)?.0)?
            .ok_or("capitol: gun volume without a brush")?;
        guns.push((
            index,
            set_type,
            i32::from(from_right),
            [
                center[1] - half[1],
                center[1] + half[1],
                number("MinFireLocationZ", 1700.0),
                number("MaxFireLocationZ", 1900.0),
            ],
            Vec::new(),
        ));
    }
    for (offset, e) in pkg.exports.iter().enumerate() {
        if pkg.class_of(e) != "MN9Gm35Bit" || pkg.full_path(e.outer) != "TheWorld.PersistentLevel" {
            continue;
        }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        let parent = object_value(&props, "ParentPawn");
        let at = location(offset as i32 + 1)?;
        if let Some(gun) = guns.iter_mut().find(|g| g.0 == parent) {
            gun.4.push([at[1], at[2]]);
        }
    }
    guns.sort_by(|a, b| a.3[0].total_cmp(&b.3[0]));
    let mut blocking: Vec<[f64; 4]> = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        let class = pkg.class_of(e);
        if (class != "BlockingVolume" && class != "MN9PlayerOnlyVolume")
            || pkg.full_path(e.outer) != "TheWorld.PersistentLevel"
        {
            continue;
        }
        let props = pkg.read_object(offset as i32 + 1)?.0;
        if fixed_value(&props, "Rotation").is_some_and(|r| r.iter().any(|v| *v != 0.0)) {
            continue;
        }
        if let Some((c, h)) = ex.brush_box(&pkg, &props)? {
            if c[0].abs() <= h[0] {
                blocking.push([c[1] - h[1], c[2] - h[2], c[1] + h[1], c[2] + h[2]]);
            }
        }
    }
    for gun in &mut guns {
        gun.4.sort_by(|a, b| a[0].total_cmp(&b[0]));
    }
    let mut out = b"MN9w".to_vec();
    put(&mut out, &6u32.to_le_bytes());
    put(&mut out, &(doors.len() as u32).to_le_bytes());
    for (number, trigger, to, room) in doors {
        put(&mut out, &number.to_le_bytes());
        for v in trigger.iter().chain(&to) {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
        put(&mut out, &room.to_le_bytes());
    }
    for notes in &shade_rooms {
        put(&mut out, &(notes.len() as u32).to_le_bytes());
        for k in 0..3 {
            for v in notes.get(k).copied().unwrap_or([0.0; 3]) {
                put(&mut out, &(v as f32).to_le_bytes());
            }
        }
    }
    for v in &boss_entry[..3] {
        put(&mut out, &(*v as f32).to_le_bytes());
    }
    put(&mut out, &(nets.len() as u32).to_le_bytes());
    for parts in &nets {
        put(&mut out, &(parts.len() as u32).to_le_bytes());
        for (group, line) in parts {
            put(&mut out, &group.to_le_bytes());
            for v in line {
                put(&mut out, &(*v as f32).to_le_bytes());
            }
        }
    }
    put(&mut out, &(battle_doors.len() as u32).to_le_bytes());
    for door in &battle_doors {
        for v in door {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
    }
    put(&mut out, &(spawns.len() as u32).to_le_bytes());
    for (phase, big, at) in &spawns {
        put(&mut out, &phase.to_le_bytes());
        put(&mut out, &big.to_le_bytes());
        for v in at {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
    }
    put(&mut out, &(guns.len() as u32).to_le_bytes());
    for (_, set_type, from_right, values, bits) in &guns {
        put(&mut out, &set_type.to_le_bytes());
        put(&mut out, &from_right.to_le_bytes());
        for v in values {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
        put(&mut out, &(bits.len() as u32).to_le_bytes());
        for v in bits.iter().flatten() {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
    }
    put(&mut out, &(blocking.len() as u32).to_le_bytes());
    for v in blocking.iter().flatten() {
        put(&mut out, &(*v as f32).to_le_bytes());
    }
    Ok(out)
}
