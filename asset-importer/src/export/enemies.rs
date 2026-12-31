//! Enemies (tools/export_enemies.py) and Dr. White (tools/export_professor.py): MN9C characters, the enemy
//! ones lit by their pickup's photon colour and followed by an MN9N placement tail; zk06box.bin is the Zk06
//! container static mesh as a one-bone MN9C v3 character, zk06drum.bin its MN9Shell_Zk06Drum.

use super::character::{export_character, Options, Path, BONE_SHOT, CHAR_ATTACHED_WEAPON};
use super::exporter::{fixed_value, int_array, int_at, name_value, object_value, rotation_matrix, Exporter};
use super::Context;
use crate::ue3::assets::StaticMesh;
use crate::ue3::package::{props_array, Package, Props, Value};

pub fn write_zk30_missile(ctx: &Context, dir: &str) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("Map13_Enemy_Level02")?;
    let bytes = export_character(
        &mut ex, &pkg, &[Path::main("Zk30_model.Mesh.Zk30_Bomb1")],
        &[(Path::main("Zk30_Motion.Zk30Bomb_AnimSet"), vec!["Zk30_Shell".to_owned()])],
        &[], &Options::default(),
    )?;
    ctx.write(&format!("{dir}/zk30missile.bin"), &bytes)
}

const PACKAGE: &str = "Map10_Tutorial_Persistent00";
const CONTAINER: &str = "Zk06_ArcheTypeForceBattle.Zk06_Container_EnemyNone";
const DRUM: &str = "Zk06_ArcheType.Shell_Zk06Drum";
const PLACEMENT_LEVELS: [&str; 4] = [
    "map10_enemy_level03",
    "map10_enemy_level05",
    "map10_enemy_level06",
    "map10_enemy_level07",
];

struct Enemy {
    name: &'static str,
    package: &'static str,
    meshes: &'static [&'static str],
    animset: &'static str,
    sockets: &'static [&'static str],
    overlay: &'static [(&'static str, u8)],
    pickup: &'static str,
    placed: Option<&'static str>,
}

const BS16_SOCKETS: &[&str] = &[
    "Center", "Gauge", "Swing", "Fire_MDBoost", "Fire_FGun", "Fire_BGun", "Fire_LFBoost", "Fire_LBBoost",
    "Fire_RFBoost", "Fire_RBBoost",
];

const ENEMIES: [Enemy; 38] = [
    Enemy {
        name: "zk07",
        package: PACKAGE,
        meshes: &["Zk07_model.Mesh.Zk07_Body1"],
        animset: "Zk07_Motion.Zk07_AnimSet",
        sockets: &["Center", "Fire"],
        overlay: &[
            ("L_Wing2", BONE_SHOT),
            ("R_Wing2", BONE_SHOT),
            ("M_lamp", BONE_SHOT),
        ],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk08",
        package: PACKAGE,
        meshes: &["Zk08_model.Mesh.Zk08_Body1"],
        animset: "Zk08_Motion.Zk08_AnimnSet",
        sockets: &["Center"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk05",
        package: "map10_enemy_level03",
        meshes: &["Zk05_model.Mesh.Zk05_body1"],
        animset: "Zk05_Motion.Zk05_AnimSet",
        sockets: &["Center", "Fire", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: Some("MN9Zk05Pawn"),
    },
    Enemy {
        name: "zk06",
        package: PACKAGE,
        meshes: &["Zk06_model.Mesh.Zk06_Body1"],
        animset: "Zk06_Motion.Zk06_AnimSet",
        sockets: &["Center", "Box", "Gauge", "Dram"],
        overlay: &[("M_Propeller", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Defense",
        placed: None,
    },
    Enemy {
        name: "zk01",
        package: PACKAGE,
        meshes: &["Zk01_model.Mesh.Zk01_Body1"],
        animset: "Zk01_Motion.Zk01_AnimSet",
        sockets: &["Center", "Fire", "Shield", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: Some("MN9Zk01Pawn"),
    },
    Enemy {
        name: "zk04",
        package: "Map10_Enemy_Level05",
        meshes: &["Zk04_model.Mesh.Zk04_Body1"],
        animset: "Zk04_Motion.Zk04_AnimSet",
        sockets: &["Center", "Root", "Gauge"],
        overlay: &[("M_Leg1", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Stock",
        placed: Some("MN9Zk04Pawn"),
    },
    Enemy {
        name: "zk09",
        package: "Map10_Enemy_Level05",
        meshes: &["Zk09_model.Mesh.Zk09_Body1"],
        animset: "Zk09_Motion.Zk09_AnimSet",
        sockets: &["Center", "Fire", "Wall3", "WallD3", "Gauge"],
        overlay: &[("M_Gun2", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Speed",
        placed: Some("MN9Zk09Pawn"),
    },
    Enemy {
        name: "zk02",
        package: "Map04_Enemy_Level05",
        meshes: &["Zk02_model.Mesh.Zk02_nezi"],
        animset: "Zk02_Motion.Zk02_AnimSet",
        sockets: &["Center", "Fire", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk03",
        package: "Map04_Enemy_Level02",
        meshes: &["Zk03_model.Mesh.Zk03_body1"],
        animset: "Zk03_Motion.Zk03_AnimSet",
        sockets: &["Center", "Fire", "Gauge"],
        // Zk03_AnimTree's Gunpod_Rotation SkelControl turns this branch (src/enemy.c).
        overlay: &[("M_Gunpod_2", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk22",
        package: "Map04_MiB_Persistent00",
        meshes: &[
            "Zk22_model.Mesh.Zk22_Leg1",
            "Zk22_model.Mesh.Zk22_Body1",
            "Zk22_model.Mesh.Zk22_Head2",
        ],
        animset: "Zk22_Motion.Zk22_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Speed",
        placed: None,
    },
    Enemy {
        name: "zk23",
        package: "Map04_Enemy_Level01",
        meshes: &["Zk23_model.Mesh.Zk23_body"],
        animset: "Zk23_Motion.Zk23_AnimSet",
        // 'Fire': SpawnContainer bases its Gm26_TypeZk23 there.
        sockets: &["Center", "Fire", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "zk24",
        package: "Map04_MiB_Persistent00",
        meshes: &["Zk24_model.Mesh.Zk24_Body1"],
        animset: "Zk24_Motion.Zk24_AnimSet",
        sockets: &["Center", "Gauge"],
        // Zk24_Physics body groups: piece index in bone flag bits 4..6 (src/enemy.c ZK24_PIECES).
        overlay: &[
            ("M_Spine1", 0),
            ("L_Shoulder2", 1 << 4),
            ("R_Shoulder1", 2 << 4),
            ("L_Leg1", 3 << 4),
            ("M_Hip", 4 << 4),
            ("M_Head1", 5 << 4),
        ],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk28",
        package: "Map13_HighWay_Persistent00",
        meshes: &["Zk28_model.Mesh.Zk28_Body1"],
        animset: "Zk28_Motion.Zk28_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[("M_Tire", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Speed",
        placed: None,
    },
    Enemy {
        name: "zk29",
        package: "Map13_HighWay_Persistent00",
        meshes: &["Zk29_model.Mesh.Zk29_Body1"],
        animset: "Zk29_Motion.Zk29_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk30",
        package: "Map13_Enemy_Level02",
        meshes: &["Zk30_model.Mesh.Zk30_Body1"],
        animset: "Zk30_Motion.Zk30_AnimSet",
        sockets: &["Center", "Fire", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Defense",
        placed: None,
    },
    Enemy {
        name: "zk17",
        package: "Map06_Enemy_Level03",
        meshes: &["Zk17_model.Mesh.Zk17_Body1"],
        animset: "Zk17_Motion.Zk17_AnimSet",
        sockets: &["Center", "Fire", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Speed",
        placed: None,
    },
    Enemy {
        name: "zk18",
        package: "Map06_Enemy_Level03",
        meshes: &["Zk18_model.Mesh.Zk18_Body1"],
        animset: "Zk18_Motion.Zk18_AnimSet",
        sockets: &["Center", "Fire", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Defense",
        placed: None,
    },
    Enemy {
        name: "zk16",
        package: "Map06_EGP_Persistent00",
        meshes: &["Zk16_model.Mesh.Zk16_Body1"],
        animset: "Zk16_Motion.Zk16_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    // Zk25 hangs from the ceiling; its arms (SkelControl L/R_Arm_Rotation) turn about the shoulder bones.
    Enemy {
        name: "zk25",
        package: "Map06_Enemy_Level09",
        meshes: &["Zk25_model.Mesh.Zk25_Body1"],
        animset: "Zk25_Motion.Zk25_AnimSet",
        sockets: &["Center", "FireR", "FireL", "Gauge"],
        overlay: &[("R_Shoulder_rot", 1 << 4), ("L_Shoulder_rot", 2 << 4)],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "zk26",
        package: "Map09_Enemy_Lv01",
        meshes: &["Zk26_model.Mesh.Zk26_Body1"],
        animset: "Zk26_Motion.Zk26_AnimSet",
        sockets: &["Center", "Gauge", "Fire"],
        overlay: &[("M_Body", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk27",
        package: "Map09_Enemy_Lv01",
        meshes: &["Zk27_model.Mesh.Zk27_Body1"],
        animset: "Zk27_Motion.Zk27_AnimSet",
        sockets: &["Center", "Gauge", "L_weapon", "R_weapon", "L_weapon_Aim", "L_weapon_Up",
               "R_weapon_Aim", "R_weapon_Up"],
        overlay: &[("M_Head", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk27lshield",
        package: "Map09_Enemy_Lv01",
        meshes: &["Zk27_model.Mesh.Zk27_LShield"],
        animset: "Zk27_Motion.Zk27_LShield_AnimSet",
        sockets: &[],
        overlay: &[("M_Rot", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk27rshield",
        package: "Map09_Enemy_Lv01",
        meshes: &["Zk27_model.Mesh.Zk27_RShield"],
        animset: "Zk27_Motion.Zk27_RShield_AnimSet",
        sockets: &[],
        overlay: &[("M_Rot", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    // Dynatron's bits (MN9Bs03BitPawn): spawned and steered by the boss.
    Enemy {
        name: "bs03bit",
        package: "Map06_EGP13",
        meshes: &["Bs03_model.Mesh.Bs03_Item1"],
        animset: "Bs03_Motion.Bs03bit_AnimSet",
        sockets: &["Center"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    // Beck's Dynatron bits (MN9Spw03BitPawn's MySkeletalMeshComponent), drawn at his SHOT_BIT shots.
    Enemy {
        name: "spw03bit",
        package: "MN9Game",
        meshes: &["Spw03_Model.Mesh.Spw03_Item1"],
        animset: "Spw03_Motion.Spw03bit_AnimSet",
        sockets: &[],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    // Its barrier's bits (Bs03_Archetype.Bs03BarrierBitPawn).
    Enemy {
        name: "bs03barrier",
        package: "Map06_EGP13",
        meshes: &["Bs03_model.Mesh.Bs03_Item2"],
        animset: "Bs03_Motion.Bs03bit_AnimSet",
        sockets: &["Center"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Defense",
        placed: None,
    },
    // Water Works: Zk13 shoots out of the ground at Beck, Zk14 jumps out and rolls, Zk15 drifts in the water.
    Enemy {
        name: "zk13",
        package: "Map05_Enemy_Level02",
        meshes: &["Zk13_model.Mesh.Zk13_Body1"],
        animset: "Zk13_Motion.Zk13_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "zk14",
        package: "Map05_Enemy_Level10",
        meshes: &["Zk14_model.Mesh.Zk14_Body1"],
        animset: "Zk14_Motion.Zk14_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk15",
        package: "Map05_Enemy_Level02",
        meshes: &["Zk15_model.Mesh.Zk15_Body1"],
        animset: "Zk15_Motion.Zk15_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Speed",
        placed: None,
    },
    // Water Works mid-bosses (Bs16_Archetype): the Parent (Body2, right pliers) uses the Blue AnimSet;
    // the Child (Body1, left caliper) uses the Red AnimSet.
    Enemy {
        name: "bs16p",
        package: "Map05_WWB09",
        meshes: &["Bs16_model.Mesh.Bs16_Body2"],
        animset: "Bs16_Motion.Bs16_Blue_AnimSet",
        sockets: BS16_SOCKETS,
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "bs16c",
        package: "Map05_WWB09",
        meshes: &["Bs16_model.Mesh.Bs16_Body1"],
        animset: "Bs16_Motion.Bs16_Red_AnimSet",
        sockets: BS16_SOCKETS,
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    // Capitol Building: Zk31 floats unseen and discharges, Zk32 busts hop at Beck (their MN9Zk32Head rides on
    // M_Head: one of four heads, CHAR_FORM 1..4), Zk33 is a Zk01 under an armour (Zk33_Armor1, hidden once broken).
    Enemy {
        name: "zk31",
        package: "Map12_Enemy_Level03",
        meshes: &["Zk31_model.Mesh.Zk31_Body1"],
        animset: "Zk31_Motion.Zk31_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Speed",
        placed: None,
    },
    Enemy {
        name: "zk32",
        package: "Map12_WH_Persistent00",
        meshes: &["Zk32_model.Mesh.Zk32_Body1"],
        animset: "Zk32_Motion.Zk32_AnimSet",
        sockets: &["Center", "Head", "Fire_B", "Fire_L", "Fire_R"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk32bg",
        package: "Map12_WH_Persistent00",
        meshes: &["Map12_Enemy_Level01:Zk32_model.Mesh.Zk32_BG1"],
        animset: "Zk32_Motion.Zk32_AnimSet",
        sockets: &["Head"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk10",
        package: "Map11_OIL_Persistent00",
        meshes: &["Zk10_model.Mesh.Zk10_Body1"],
        animset: "Zk10_Motion.Zk10_AnimSet",
        sockets: &["Center", "Gauge", "Fire_T", "Fire_D", "Fire_L", "Fire_R", "Parts_T1", "Parts_T2", "Parts_T3", "Parts_T4", "Parts_T5", "Parts_T6", "Parts_T7", "Parts_T8", "Parts_D1", "Parts_D2", "Parts_D3", "Parts_D4", "Parts_D5", "Parts_D6", "Parts_D7", "Parts_D8", "Parts_L1", "Parts_L2", "Parts_L3", "Parts_L4", "Parts_L5", "Parts_L6", "Parts_L7", "Parts_L8", "Parts_R1", "Parts_R2", "Parts_R3", "Parts_R4", "Parts_R5", "Parts_R6", "Parts_R7", "Parts_R8"],
        overlay: &[("M_Flame", BONE_SHOT)],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk11",
        package: "Map11_OIL_Persistent00",
        meshes: &["Zk11_model.Mesh.Zk11_Body1"],
        animset: "Zk11_Motion.Zk11_AnimSet",
        sockets: &["Center", "Gauge", "Fire"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Defense",
        placed: None,
    },
    Enemy {
        name: "zk12",
        package: "Map11_OIL_Persistent00",
        meshes: &["Zk12_model.Mesh.Zk12_Body1", "Zk12_model.Mesh.Zk12_Body2"],
        animset: "Zk12_Motion.Zk12_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Speed",
        placed: None,
    },
    Enemy {
        name: "zk33",
        package: "Map12_Enemy_Level01",
        meshes: &["Zk33_model.Mesh.Zk33_Body1", "Zk33_model.Mesh.Zk33_Armor1"],
        animset: "Zk33_Motion.Zk33_AnimSet",
        sockets: &[
            "Center", "Fire", "Fire_BU", "Fire_BU_Aim", "Fire_BC", "Fire_BC_Aim", "Fire_BD", "Fire_BD_Aim", "Shield",
            "Gauge",
        ],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
];

const PERSISTENT_OIL: &str = "Map11_OIL_Persistent00";

const ZK32_HEADS: [&str; 4] = [
    "Zk32_model.Mesh.Zk32_Head1",
    "Zk32_model.Mesh.Zk32_Head2",
    "Zk32_model.Mesh.Zk32_Head3",
    "Zk32_model.Mesh.Zk32_Head4",
];

/// "package:path" names a mesh outside the enemy's package.
fn mesh_path(name: &'static str) -> Path {
    match name.split_once(':') {
        Some((package, path)) => Path::other(package, path),
        None => Path::main(name),
    }
}

/// The 'Head' socket of a Zk32 body as the transform of its rigidly attached head.
fn head_socket(ex: &Exporter, mesh: &Path) -> Result<(String, super::character::Mat4), String> {
    socket(ex, mesh, "Map12_WH_Persistent00", "Head")
}

/// A mesh socket as (bone, transform).
pub(super) fn socket(ex: &Exporter, mesh: &Path, package: &str, name: &str) -> Result<(String, super::character::Mat4), String> {
    let pkg = ex.res.package(mesh.package.unwrap_or(package))?;
    let index = pkg.lookup(&mesh.path).ok_or("socket mesh not found")?;
    for (offset, e) in pkg.exports.iter().enumerate() {
        if e.outer != index || pkg.class_of(e) != "SkeletalMeshSocket" {
            continue;
        }
        let (props, _) = pkg.read_object(offset as i32 + 1)?;
        if name_value(&props, "SocketName").as_deref() != Some(name) {
            continue;
        }
        let r = rotation_matrix(
            &fixed_value(&props, "RelativeRotation").unwrap_or(vec![0.0; 3]),
        );
        let l = fixed_value(&props, "RelativeLocation").unwrap_or(vec![0.0; 3]);
        let bone = name_value(&props, "BoneName").unwrap_or_default();
        return Ok((
            bone,
            [
                [r[0][0], r[0][1], r[0][2], 0.0],
                [r[1][0], r[1][1], r[1][2], 0.0],
                [r[2][0], r[2][1], r[2][2], 0.0],
                [l[0], l[1], l[2], 1.0],
            ],
        ));
    }
    Err(format!("socket {name} not found"))
}

fn photon_colour(ex: &Exporter, pickup: &str) -> Result<Vec<f64>, String> {
    for package in ["MN9Game", PACKAGE] {
        let pkg = ex.res.package(package)?;
        if let Some(index) = pkg.lookup(pickup) {
            return fixed_value(&pkg.read_object(index)?.0, "WeakenEffectPhoton")
                .ok_or_else(|| format!("{pickup}: no WeakenEffectPhoton"));
        }
    }
    Err(format!("{pickup} not found"))
}

/// (x, y, z, facing, flags) of placed pawns of a class, sorted by y.
fn placements(ex: &Exporter, class: &str) -> Result<Vec<([f32; 3], i32, u32)>, String> {
    let mut out = Vec::new();
    for name in PLACEMENT_LEVELS {
        let pkg = ex.res.package(name)?;
        for (offset, e) in pkg.exports.iter().enumerate() {
            if pkg.class_of(e) != class {
                continue;
            }
            let (props, _) = pkg.read_object(offset as i32 + 1)?;
            let Some(location) = fixed_value(&props, "Location") else {
                continue;
            };
            let mut inherited = Props::default();
            if e.archetype != 0 {
                if let Some((pp, pi)) = ex.res.resolve(&pkg, e.archetype)? {
                    inherited.0.extend(pp.read_object(pi)?.0 .0);
                }
            }
            inherited.0.extend(props.0.iter().cloned());
            let mut flags = u32::from(matches!(
                inherited.get("bDontMove"),
                Some(Value::Bool(true))
            ));
            if name_value(&inherited, "SpawnType").as_deref() == Some("ZK09_SpawnTypeUnder") {
                flags |= 2;
            }
            let facing =
                if class == "MN9Zk04Pawn" && inherited.number("StartDirH").unwrap_or(0.0) == 0.0 {
                    1
                } else {
                    -1
                };
            out.push((
                [location[0] as f32, location[1] as f32, location[2] as f32],
                facing,
                flags,
            ));
        }
    }
    out.sort_by(|a, b| a.0[1].total_cmp(&b.0[1]));
    Ok(out)
}

fn put_textures(out: &mut Vec<u8>, ex: &Exporter) {
    for t in &ex.textures {
        out.extend_from_slice(&t.format.to_le_bytes());
        out.extend_from_slice(&(t.width as u16).to_le_bytes());
        out.extend_from_slice(&(t.height as u16).to_le_bytes());
        out.extend_from_slice(&(t.mips as u16).to_le_bytes());
        out.extend_from_slice(&0u16.to_le_bytes());
        out.extend_from_slice(&(t.data.len() as u32).to_le_bytes());
        out.extend_from_slice(&t.data);
        out.resize(out.len() + (4 - t.data.len() % 4) % 4, 0);
    }
}

/// The container archetype's static mesh (one section, its material's diffuse) on one static bone.
fn container(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(PACKAGE)?;
    let arch = pkg
        .read_object(
            pkg.lookup(CONTAINER)
                .ok_or("container archetype not found")?,
        )?
        .0;
    let comp = pkg
        .read_object(object_value(&arch, "StaticMeshComponent"))?
        .0;
    let (mp, mi) = ex.resolve_some(&pkg, object_value(&comp, "StaticMesh"))?;
    let mesh = StaticMesh::read(&mp, mi)?;
    let material = int_at(
        comp.raw("Materials").ok_or("container without materials")?,
        4,
    );
    let (diffuse, flags) = ex.material(&pkg, material)?;
    Ok(static_character(&mesh, diffuse, diffuse, flags, &ex))
}

/// Zk06_ArcheType.Shell_Zk06Drum's static mesh (the Gm27 steel drum, its own materials) on one static bone.
fn drum(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("Map13_HighWay_Persistent00")?;
    let arch = pkg.read_object(pkg.lookup(DRUM).ok_or("drum archetype not found")?)?.0;
    let comp = pkg.read_object(object_value(&arch, "StaticMeshComponent"))?.0;
    let (mp, mi) = ex.resolve_some(&pkg, object_value(&comp, "StaticMesh"))?;
    let mesh = StaticMesh::read(&mp, mi)?;
    let mut sections = Vec::new();
    for section in &mesh.sections {
        let (diffuse, flags) = ex.material(&mp, section.material)?;
        sections.push((section.first, section.faces * 3, diffuse, flags));
    }
    Ok(static_sections_character(&mesh, &sections, &ex))
}

/// A static mesh's first section on one static bone as an MN9C v3 character.
pub(super) fn static_character(
    mesh: &StaticMesh,
    diffuse: i32,
    dash: i32,
    flags: u32,
    ex: &Exporter,
) -> Vec<u8> {
    let section = &mesh.sections[0];
    let first = section.first as usize;
    let indices = &mesh.indices[first..first + section.faces as usize * 3];
    let mut out = b"MN9C".to_vec();
    for v in [
        3u32,
        1,
        mesh.positions.len() as u32,
        indices.len() as u32,
        1,
        ex.textures.len() as u32,
        0,
        0,
    ] {
        out.extend_from_slice(&v.to_le_bytes());
    }
    out.extend_from_slice(&(-1i32).to_le_bytes());
    for row in [
        [1.0f32, 0.0, 0.0],
        [0.0, 1.0, 0.0],
        [0.0, 0.0, 1.0],
        [0.0, 0.0, 0.0],
    ] {
        for v in row {
            out.extend_from_slice(&v.to_le_bytes());
        }
    }
    for (p, uv) in mesh.positions.iter().zip(&mesh.uvs) {
        for v in p.iter().chain(&uv[0]) {
            out.extend_from_slice(&v.to_le_bytes());
        }
        out.extend_from_slice(&0u32.to_le_bytes());
        out.extend_from_slice(&255u32.to_le_bytes());
    }
    for &i in indices {
        out.extend_from_slice(&i.to_le_bytes());
    }
    out.resize(out.len() + indices.len() * 2 % 4, 0);
    for v in [0u32, indices.len() as u32] {
        out.extend_from_slice(&v.to_le_bytes());
    }
    out.extend_from_slice(&diffuse.to_le_bytes());
    out.extend_from_slice(&dash.to_le_bytes());
    out.extend_from_slice(&flags.to_le_bytes());
    put_textures(&mut out, ex);
    out.extend_from_slice(&[0; 4]);
    out
}

/// Every listed (first index, index count, diffuse, flags) static-mesh section on one static bone, MN9C v3.
pub(super) fn static_sections_character(mesh: &StaticMesh, sections: &[(u32, u32, i32, u32)], ex: &Exporter) -> Vec<u8> {
    let sections: Vec<_> = sections.iter().map(|&(first, count, diffuse, flags)| (first, count, diffuse, diffuse, flags)).collect();
    static_sections_character_dash(mesh, &sections, ex)
}

/// Every listed (first index, index count, diffuse, dash, flags) static-mesh section on one static bone, MN9C v3.
pub(super) fn static_sections_character_dash(
    mesh: &StaticMesh,
    sections: &[(u32, u32, i32, i32, u32)],
    ex: &Exporter,
) -> Vec<u8> {
    let index_count: u32 = sections.iter().map(|section| section.1).sum();
    let mut out = b"MN9C".to_vec();
    for v in [3u32, 1, mesh.positions.len() as u32, index_count, sections.len() as u32, ex.textures.len() as u32, 0, 0] {
        out.extend_from_slice(&v.to_le_bytes());
    }
    out.extend_from_slice(&(-1i32).to_le_bytes());
    for v in [1.0f32, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0] {
        out.extend_from_slice(&v.to_le_bytes());
    }
    for (p, uv) in mesh.positions.iter().zip(&mesh.uvs) {
        for v in p.iter().chain(&uv[0]) {
            out.extend_from_slice(&v.to_le_bytes());
        }
        out.extend_from_slice(&0u32.to_le_bytes());
        out.extend_from_slice(&255u32.to_le_bytes());
    }
    for (first, count, _, _, _) in sections {
        for &i in &mesh.indices[*first as usize..(*first + *count) as usize] {
            out.extend_from_slice(&i.to_le_bytes());
        }
    }
    out.resize(out.len() + index_count as usize * 2 % 4, 0);
    let mut first = 0u32;
    for (_, count, diffuse, dash, flags) in sections {
        for v in [first, *count] {
            out.extend_from_slice(&v.to_le_bytes());
        }
        out.extend_from_slice(&diffuse.to_le_bytes());
        out.extend_from_slice(&dash.to_le_bytes());
        out.extend_from_slice(&flags.to_le_bytes());
        first += count;
    }
    put_textures(&mut out, ex);
    out.extend_from_slice(&[0; 4]);
    out
}

/// The Ray stage's own enemies (only with the Ray DLC; Map16_Enemy_Lv10 holds all of them): the Zk50 tentacle and
/// the head it breaks off into (WeakenMesh Zk50_Body2), Zk51 and Zk52 with its four LegMesh variants: InitLeg(false)
/// puts the same LegMesh[Rand(4)] on all four leg sockets, section flags CHAR_FORM(variant + 1).
const RAY_STAGE_ENEMIES: [Enemy; 4] = [
    Enemy {
        name: "zk50",
        package: "Map16_Enemy_Lv10",
        meshes: &["Zk50_model.Mesh.Zk50_BodyMarge"],
        animset: "Zk50_Motion.Zk50_BodyMarge_AnimSet",
        sockets: &["Center", "Root"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "zk50head",
        package: "Map16_Enemy_Lv10",
        meshes: &["Zk50_model.Mesh.Zk50_Body2"],
        animset: "Zk50_Motion.Zk50_Body2_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "zk51",
        package: "Map16_Enemy_Lv10",
        meshes: &["Zk51_model.Mesh.Zk51_Body1"],
        animset: "Zk51_Motion.Zk51_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Speed",
        placed: None,
    },
    Enemy {
        name: "zk52",
        package: "Map16_Enemy_Lv10",
        meshes: &["Zk52_model.Mesh.Zk52_Body1"],
        animset: "Zk52_Motion.Zk52_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
];

const ZK52_LEG_SOCKETS: [&str; 4] = ["L_BLeg", "L_FLeg", "R_BLeg", "R_FLeg"];

/// MN9f v1: a group per clip (MN9C's 32-byte name, u32 count, then that many f32 times in seconds).
/// InitLeg(false) gives all four legs the same type, and all four callbacks play at the pawn, so only the times differ.
fn append_zk52_footsteps(out: &mut Vec<u8>, pkg: &Package, animset: &str) -> Result<(), String> {
    let set = pkg
        .lookup(animset)
        .ok_or_else(|| format!("missing {animset}"))?;
    let (props, _) = pkg.read_object(set)?;
    let sequences = int_array(
        props
            .raw("Sequences")
            .ok_or("Zk52 anim set has no sequences")?,
    );
    let mut groups = Vec::new();
    for sequence in sequences {
        let (props, _) = pkg.read_object(sequence)?;
        let Some(raw) = props.raw("Notifies") else {
            continue;
        };
        let mut times = Vec::new();
        for notify in props_array(&pkg.names, raw)? {
            let object = object_value(&notify, "Notify");
            if object <= 0 || pkg.class_of(pkg.export(object)) != "AnimNotify_Script" {
                continue;
            }
            let (script, _) = pkg.read_object(object)?;
            if !matches!(
                name_value(&script, "NotifyName").as_deref(),
                Some(
                    "FootStepFrontLeftLeg"
                        | "FootStepFrontRightLeg"
                        | "FootStepBackLeftLeg"
                        | "FootStepBackRightLeg"
                )
            ) {
                continue;
            }
            let time = notify.number("Time").unwrap_or(0.0);
            let length = props.number("SequenceLength").unwrap_or(0.0);
            if !time.is_finite() || time < 0.0 || time > length {
                return Err(format!(
                    "Zk52 footstep time {time} outside clip length {length}"
                ));
            }
            times.push(time as f32);
        }
        if !times.is_empty() {
            let name =
                name_value(&props, "SequenceName").ok_or("missing Zk52 footstep clip name")?;
            if name.len() >= 32 {
                return Err(format!("Zk52 footstep clip name too long: {name}"));
            }
            times.sort_by(f32::total_cmp);
            groups.push((name, times));
        }
    }
    if groups.is_empty() {
        return Err("no Zk52 footstep notifies found".into());
    }
    out.extend_from_slice(b"MN9f");
    out.extend_from_slice(&1u32.to_le_bytes());
    out.extend_from_slice(&(groups.len() as u32).to_le_bytes());
    for (name, times) in groups {
        let mut field = [0; 32];
        field[..name.len()].copy_from_slice(name.as_bytes());
        out.extend_from_slice(&field);
        out.extend_from_slice(&(times.len() as u32).to_le_bytes());
        for time in times {
            out.extend_from_slice(&time.to_le_bytes());
        }
    }
    Ok(())
}

/// The Mine's own enemies: the Zk19 driller (Shield_U / Shield_D carry its barriers), the Zk20 stone cart and the
/// Zk21 hopping bomb its MN9Zk21Rock releases.
const MINE_STAGE_ENEMIES: [Enemy; 3] = [
    Enemy {
        name: "zk19",
        package: "Map07_Enemy_Level02",
        meshes: &["Zk19_model.Mesh.Zk19_Body1"],
        animset: "Zk19_Motion.Zk19_AnimSet",
        sockets: &["Center", "Gauge", "Shield_U", "Shield_D"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "zk20",
        package: "Map07_Enemy_Persistent",
        meshes: &["Zk20_model.Mesh.Zk20_Body1"],
        animset: "Zk20_Motion.Zk20_AnimSet",
        sockets: &["Center", "Gauge", "Fire"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "zk21",
        package: "Map07_Mine_Persistent00",
        meshes: &["Zk21_model.Mesh.Zk21_Body1"],
        animset: "Zk21_Motion.Zk21_AnimSet",
        sockets: &["Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Defense",
        placed: None,
    },
];

/// Writes <dir>/<name>.bin for each of the Mine's own enemies.
pub(super) fn run_mine_stage(ctx: &Context, dir: &str) -> Result<(), String> {
    run_stage_enemies(ctx, dir, &MINE_STAGE_ENEMIES)
}

/// The Prison's own enemies: the Zk34 guard (SkelControlWheel NeckRotation on M_Neck carries its 'Search' light,
/// ArmRotation spins M_ArmRoot; src/enemy_prison.h). The Zk36 tomahawk sentry: Saw holds its tomahawk, StickSaw /
/// StickSawR where it comes back into the body, L_Eye / R_Eye the search lights, Root its eye shell.
const PRISON: &str = "Map08_CallStage_Persistent00";
const PRISON_STAGE_ENEMIES: [Enemy; 2] = [
    Enemy {
        name: "zk34",
        package: PRISON,
        meshes: &["Zk34_model.Mesh.Zk34_Body1"],
        animset: "Zk34_Motion.Zk34_AnimSet",
        sockets: &["Center", "Gauge", "Search", "Fire", "Guard"],
        overlay: &[("M_Neck", BONE_SHOT), ("M_ArmRoot", 1 << 4)],
        pickup: "PickupXel.PickupXel_Defense",
        placed: None,
    },
    Enemy {
        name: "zk36",
        package: PRISON,
        meshes: &["Zk36_model.Mesh.Zk36_Body1"],
        animset: "Zk36_Motion.Zk36_AnimSet",
        sockets: &["Saw", "StickSaw", "StickSawR", "L_Eye", "R_Eye", "Root", "Center", "Gauge"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
];

/// Zk35_Bom_AnimSet: the bomb body's own clips (MN9Shell_Zk35Bomb, Zk35_Bomb_AnimTree).
const ZK35_BOMB_CLIPS: [&str; 8] = [
    "Zk35_Bom_Default",
    "Zk35_Bom_ApproachSet",
    "Zk35_Bom_ApproachSetLoop",
    "Zk35_Bom_ApproachMoveHerald",
    "Zk35_Bom_ApproachMove",
    "Zk35_Bom_ApproachMoveEnd",
    "Zk35_Bom_KnockBack",
    "Zk35_Bom_KnockBackReturn",
];

/// Writes <dir>/<name>.bin for each of the Prison's own enemies, zk35.bin and zk36saw.bin.
pub(super) fn run_prison_stage(ctx: &Context, dir: &str) -> Result<(), String> {
    run_stage_enemies(ctx, dir, &PRISON_STAGE_ENEMIES)?;
    ctx.write(&format!("{dir}/zk35.bin"), &zk35(ctx)?)?;
    ctx.write(&format!("{dir}/zk36saw.bin"), &zk36_saw(ctx)?)
}

/// MN9Zk35Pawn: the Zk35_Wire1 rig with its MN9Shell_Zk35Bomb body (Zk35_Body1) on the 'Bomb' socket, animated by
/// Zk35_Bom_AnimSet (bone flag BONE_SHOT: the runtime's overlay layer) and tagged CHAR_ATTACHED_WEAPON (gone once
/// it blew up).
fn zk35(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(PRISON)?;
    let wire = Path::main("Zk35_model.Mesh.Zk35_Wire1");
    let (bone, transform) = socket(&ex, &wire, PRISON, "Bomb")?;
    let labels = ZK35_BOMB_CLIPS.iter().map(|n| (n.to_string(), n.to_string())).collect();
    let flag = format!("{bone}/socket");
    let options = Options {
        branch_flags: vec![(flag.as_str(), BONE_SHOT)],
        photon: Some(photon_colour(&ex, "PickupXel.PickupXel_Defense")?),
        attachments: vec![(Path::main("Zk35_model.Mesh.Zk35_Body1"), bone.clone())],
        attachment_animsets: vec![(bone.clone(), Path::main("Zk35_Motion.Zk35_Bom_AnimSet"), labels)],
        attachment_transforms: vec![(bone.clone(), transform)],
        attachment_flags: vec![CHAR_ATTACHED_WEAPON],
        ..Options::default()
    };
    let animsets = [(Path::main("Zk35_Motion.Zk35_AnimSet"), Vec::new())];
    export_character(&mut ex, &pkg, &[wire], &animsets, &["Hold", "Bomb", "Center", "Gauge"], &options)
}

/// MN9Shell_Zk36Tomahawk's static mesh (Zk36_Saw1, material Zk36_model.Materials.Zk36_Saw1) on one static bone.
fn zk36_saw(ctx: &Context) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(PRISON)?;
    let index = pkg.lookup("Zk36_model.Mesh.Zk36_Saw1").ok_or("Zk36_Saw1 not found")?;
    let mesh = StaticMesh::read(&pkg, index)?;
    let material = pkg
        .lookup("Zk36_model.Materials.Zk36_Saw1")
        .ok_or("Zk36_Saw1 material not found")?;
    let (diffuse, flags) = ex.material(&pkg, material)?;
    let sections: Vec<_> = mesh
        .sections
        .iter()
        .map(|s| (s.first, s.faces * 3, diffuse, flags))
        .collect();
    Ok(static_sections_character(&mesh, &sections, &ex))
}

/// The Colosseum's MN9Gm46Pawn virus cluster (Gm46_Model00 with Gm46_Stay / Gm46_Hit; its block form is the
/// level mover's mesh, src/colosseum.h).
const COLO_STAGE_ENEMIES: [Enemy; 4] = [
    Enemy {
        name: "gm46",
        package: "MN9Game",
        meshes: &["Gm46_Model.Mesh.Gm46_Model00"],
        animset: "Gm46_Motion.Gm46_AnimSet",
        sockets: &["eff"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    // MN9Zk40Pawn's three sizes (Zk40_Archetype.s_size / m_size / l_size), each its own mesh and animset.
    Enemy {
        name: "zk40s",
        package: "Map15_COLO_Persistent00",
        meshes: &["Zk40_model.Mesh.Zk40_BodyS"],
        animset: "Zk40_Motion.Zk40_AnimSet_Model_SIZE_S1",
        sockets: &["Center"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Stock",
        placed: None,
    },
    Enemy {
        name: "zk40m",
        package: "Map15_COLO_Persistent00",
        meshes: &["Zk40_model.Mesh.Zk40_BodyM"],
        animset: "Zk40_Motion.Zk40_AnimSet_Model_SIZE_M1_8",
        sockets: &["Center"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Power",
        placed: None,
    },
    Enemy {
        name: "zk40l",
        package: "Map15_COLO_Persistent00",
        meshes: &["Zk40_model.Mesh.Zk40_BodyL"],
        animset: "Zk40_Motion.Zk40_AnimSet_Model_SIZE_L2_5",
        sockets: &["Center"],
        overlay: &[],
        pickup: "PickupXel.PickupXel_Defense",
        placed: None,
    },
];

/// Writes <dir>/gm46.bin and zk40{s,m,l}.bin.
pub(super) fn run_colo_stage(ctx: &Context, dir: &str) -> Result<(), String> {
    run_stage_enemies(ctx, dir, &COLO_STAGE_ENEMIES)
}

fn run_stage_enemies(ctx: &Context, dir: &str, enemies: &[Enemy]) -> Result<(), String> {
    for enemy in enemies {
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let pkg = ex.res.package(enemy.package)?;
        let meshes: Vec<Path> = enemy.meshes.iter().map(|m| mesh_path(m)).collect();
        let options = Options {
            branch_flags: enemy.overlay.to_vec(),
            photon: Some(photon_colour(&ex, enemy.pickup)?),
            mirror: matches!(enemy.name, "zk40s" | "zk40m" | "zk40l"),
            ..Options::default()
        };
        let animsets = [(Path::main(enemy.animset), Vec::new())];
        let bytes = export_character(&mut ex, &pkg, &meshes, &animsets, enemy.sockets, &options)?;
        ctx.write(&format!("{dir}/{}.bin", enemy.name), &bytes)?;
    }
    Ok(())
}

/// MN9Zk43Pawn (CH_SINGLE_04): Zk43_Small with Zk43_AnimSet_Small, the propeller (M_Prop) on the overlay layer.
/// Its only archetype is Zk43_TypeCoop (UseGameType ZK43_UGT_COOP): PreBeginPlay's ChangeMaterialCoopMode wears
/// Zk16_RSmall / 2 / 3.
pub(super) fn write_zk43(ctx: &Context, dir: &str) -> Result<(), String> {
    use super::character::Override;
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("CH_SINGLE_04")?;
    let options = Options {
        branch_flags: vec![("M_Prop", BONE_SHOT)],
        photon: Some(photon_colour(&ex, "PickupXel.PickupXel_Stock")?),
        material_overrides: vec![
            (0, Override::Lookup("Zk43_model.Materials.Zk16_RSmall")),
            (1, Override::Lookup("Zk43_model.Materials.Zk16_RSmall2")),
            (2, Override::Lookup("Zk43_model.Materials.Zk16_RSmall3")),
        ],
        ..Options::default()
    };
    let animsets = [(Path::main("Zk43_Motion.Zk43_AnimSet_Small"), Vec::new())];
    let meshes = [mesh_path("Zk43_model.Mesh.Zk43_Small")];
    let bytes = export_character(&mut ex, &pkg, &meshes, &animsets, &[], &options)?;
    ctx.write(&format!("{dir}/zk43.bin"), &bytes)
}

/// Writes <dir>/<name>.bin for each of the Ray stage's enemies (`ray` is the DLC context).
pub(super) fn run_ray_stage(ray: &Context, dir: &str) -> Result<(), String> {
    use super::character::{BoneScaleTracks, Override, CHAR_FORM_SHIFT};
    for enemy in &RAY_STAGE_ENEMIES {
        let mut ex = Exporter::new(&ray.resolver, 256, ray.quality);
        let pkg = ex.res.package(enemy.package)?;
        let mut meshes: Vec<Path> = enemy.meshes.iter().map(|m| mesh_path(m)).collect();
        let mut options = Options {
            branch_flags: enemy.overlay.to_vec(),
            photon: Some(photon_colour(&ex, enemy.pickup)?),
            ..Options::default()
        };
        if enemy.name == "zk50" {
            let bg = ex.res.package("Map16_RayStage_Lv07")?;
            let mesh = Path::main_copy(meshes[0].path.clone(), 1);
            options.arm_flags = vec![
                (meshes[0].clone(), 1 << CHAR_FORM_SHIFT),
                (mesh.clone(), 2 << CHAR_FORM_SHIFT),
            ];
            options.mirror = true;
            options.bone_scale_tracks = Some(BoneScaleTracks {
                animset: "Zk50_Motion.Zk50_BodyMarge_AnimSet",
                sequences: &["Zk50_VsRayStay_A", "Zk50_VsRayStay_B", "Zk50_VsRayStay_C"],
                bone: "Global_SRT",
            });
            // Only the BG body and eye shader variants read a non-unit Change_eff_Mult.
            for (slot, (name, mult)) in [
                ("Zk50_Body1_BG", true),
                ("Zk50_Body1_BG", true),
                ("Zk50_Glass1_BG", false),
                ("Zk50_eye1_BG", true),
            ]
            .into_iter()
            .enumerate()
            {
                let path = format!("Zk50_model.Materials.{name}");
                let reference = bg.lookup(&path).ok_or_else(|| format!("missing {path}"))?;
                let material = if mult {
                    Override::ChangeEffMult(bg.clone(), reference)
                } else {
                    Override::Ref(bg.clone(), reference)
                };
                options
                    .mesh_material_overrides
                    .push((mesh.clone(), slot, material));
            }
            meshes.push(mesh);
        }
        if enemy.name == "zk52" {
            for variant in 0..4u32 {
                let leg = Path::main(format!("Zk52_model.Mesh.Zk52_Leg{}", variant + 1));
                for name in ZK52_LEG_SOCKETS {
                    let (bone, transform) = socket(&ex, &meshes[0], enemy.package, name)?;
                    options.attachments.push((leg.clone(), bone));
                    options.attachment_flags.push((variant + 1) << super::character::CHAR_FORM_SHIFT);
                    options.attachment_sockets.push(Some(transform));
                }
            }
        }
        let animsets = [(Path::main(enemy.animset), Vec::new())];
        let mut bytes = export_character(&mut ex, &pkg, &meshes, &animsets, enemy.sockets, &options)?;
        if enemy.name == "zk52" {
            append_zk52_footsteps(&mut bytes, &pkg, enemy.animset)?;
        }
        ray.write(&format!("{dir}/{}.bin", enemy.name), &bytes)?;
    }
    write_bs20(ray, dir)
}

/// The Ray stage's boss Bs20 (MN9Bs20_1/2/3Pawn): Ray's PL03_Body with the arms of ArmPatternTbl[0] (the only pattern
/// MN9Bs20Pawn sets, in PreBeginPlay: BS20AMT_Normal both ways = ChangeArmMeshType(1), ArmData[1]'s left hand and
/// ArmData[2]'s right claw), Bs20_Tree's sequences (Bs20_AnimSet in full, the Pl03_Common_AnimSet clips its nodes play).
fn write_bs20(ray: &Context, dir: &str) -> Result<(), String> {
    const PERSISTENT: &str = "Map16_RayStage_Persistent00";
    let mut ex = Exporter::new(&ray.resolver, 256, ray.quality);
    let pkg = ex.res.package(PERSISTENT)?;
    let meshes: Vec<Path> = ["PL03_Body", "PL03_LHand", "PL03_RClaw"]
        .iter()
        .map(|m| Path::main(format!("Pl03_Model.Mesh.{m}")))
        .collect();
    // SwitchBodyMaterial: reckless (bReckless) Ray wears BodyMaterialRunawayList / Arm*MaterialRunaway, the dash slot.
    let options = Options {
        toon_translucent: true,
        dash_materials: vec![
            ("Pl03_Body1", "Pl03_Model.Materials.Pl03_Body2"),
            ("Pl03_Mouth1", "Pl03_Model.Materials.Pl03_Mouth2"),
            ("Pl03_Eye1", "Pl03_Model.Materials.Pl03_Eye2"),
            ("Pl03_Dark1", "Pl03_Model.Materials.Pl03_Dark2"),
            ("Pl03_Neck1", "Pl03_Model.Materials.Pl03_Neck2"),
            ("Pl03_Tooth1", "Pl03_Model.Materials.Pl03_Tooth2"),
            ("Pl03_Eff1", "Pl03_Model.Materials.Pl03_Eff2"),
            ("Pl03_Muff1", "Pl03_Model.Materials.Pl03_Muff2"),
            ("Pl03_Claw1L", "Pl03_Model.Materials.Pl03_Claw2L"),
            ("Pl03_Claw1R", "Pl03_Model.Materials.Pl03_Claw2R"),
            ("Pl03_Hand1", "Pl03_Model.Materials.Pl03_Hand2"),
        ],
        mirror: true,
        ..Options::default()
    };
    let common = [
        "Pl03_W00_Stay", "Pl03_W00_Run", "Pl03_W00_JumpStart", "Pl03_W00_JumpUp", "Pl03_W00_JumpTop",
        "Pl03_W00_JumpDown", "Pl03_W00_JumpLanding", "Pl03_W00_DashNormalStart", "Pl03_W00_DashNormalLoop",
        "PL03_W00_DamageFront", "PL03_W00_DamageBack", "Pl03_W00_AttackNormal", "Pl03_W00_AttackNormalReturn",
        "Pl03_W00_JumpHerald",
    ];
    let animsets = [
        (Path::main("Bs20_Motion.Bs20_AnimSet"), Vec::new()),
        (Path::main("pl03_w00_motion.Pl03_Common_AnimSet"), common.iter().map(|c| c.to_string()).collect()),
    ];
    let bytes = export_character(
        &mut ex,
        &pkg,
        &meshes,
        &animsets,
        &["Center", "Foot", "FireL", "FireR", "Mouth", "Gauge", "EndLaser"],
        &options,
    )?;
    ray.write(&format!("{dir}/bs20.bin"), &bytes)
}

pub fn run(ctx: &Context) -> Result<(), String> {
    ctx.write("zk06box.bin", &container(ctx)?)?;
    ctx.write("zk06drum.bin", &drum(ctx)?)?;
    for enemy in &ENEMIES {
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let pkg = ex.res.package(enemy.package)?;
        let photon = photon_colour(&ex, enemy.pickup)?;
        let meshes: Vec<Path> = enemy.meshes.iter().map(|m| mesh_path(m)).collect();
        let mut options = Options {
            branch_flags: enemy.overlay.to_vec(),
            mirror: enemy.name == "zk25",
            opaque: matches!(enemy.name, "zk07" | "bs03bit" | "bs03barrier" | "spw03bit"),
            base_alpha: enemy.name == "zk05",
            photon: Some(photon),
            ..Options::default()
        };
        if enemy.name == "zk33" {
            options.arm_flags = vec![(meshes[1].clone(), 4096)];
        }
        // MN9Zk10Pawn.CreateFlameBar: a Zk10_Parts1 segment on each of Parts_{T,D,L,R}1..8; section flags
        // ZK10_SEGMENT (bits 24..29) = direction * 8 + index + 1 (src/enemy.h enemy_body).
        if enemy.name == "zk10" {
            options.attachment_native = true;
            for (d, dir) in ["T", "D", "L", "R"].iter().enumerate() {
                for k in 0..8 {
                    let (bone, transform) = socket(&ex, &meshes[0], PERSISTENT_OIL, &format!("Parts_{dir}{}", k + 1))?;
                    options.attachments.push((Path::main("Zk10_model.Mesh.Zk10_Parts1"), bone));
                    options.attachment_flags.push(((d * 8 + k + 1) as u32) << 24);
                    options.attachment_sockets.push(Some(transform));
                }
            }
        }
        if enemy.name == "zk12" {
            options.arm_flags = vec![(meshes[1].clone(), 4096)];
        }
        if enemy.name.starts_with("zk32") {
            let (bone, transform) = head_socket(&ex, &meshes[0])?;
            for (k, head) in ZK32_HEADS.iter().enumerate() {
                let path = Path::other("Map12_WH_Persistent00", *head);
                let fade = if enemy.name == "zk32" { 1 << 20 } else { 0 };
                options.arm_flags.push((path.clone(), (((k as u32) + 1) << 16) | fade));
                options.attachments.push((path, bone.clone()));
            }
            options.attachment_transforms.push((bone, transform));
            options.attachment_native = true;
        }
        let animsets = [(Path::main(enemy.animset), Vec::new())];
        let mut bytes =
            export_character(&mut ex, &pkg, &meshes, &animsets, enemy.sockets, &options)?;
        if let Some(class) = enemy.placed {
            let locations = placements(&ex, class)?;
            let zk05 = enemy.name == "zk05";
            bytes.extend_from_slice(b"MN9N");
            bytes.extend_from_slice(&(if zk05 { 1u32 } else { 2 }).to_le_bytes());
            bytes.extend_from_slice(&(locations.len() as u32).to_le_bytes());
            for (location, facing, flags) in locations {
                for v in location {
                    bytes.extend_from_slice(&v.to_le_bytes());
                }
                if !zk05 {
                    bytes.extend_from_slice(&facing.to_le_bytes());
                    bytes.extend_from_slice(&flags.to_le_bytes());
                }
            }
        }
        ctx.write(&format!("{}.bin", enemy.name), &bytes)?;
    }
    Ok(())
}

pub fn run_professor(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("AfterEv01_Persistent00")?;
    let clips = [
        "Npc01_Stay",
        "Npc01_ReversalBefore",
        "Npc01_ReversalBehind",
        "Npc01_TalkStartOpSt",
        "Npc01_TalkingOpSt",
        "Npc01_TalkStart",
        "Npc01_Talking",
        "Npc01_Think",
        "Npc01_ShakeNeck",
        "Npc01_Walk",
    ];
    let animsets = [(
        Path::main("Npc01_Motion.Npc01_AnimSet"),
        clips.iter().map(|c| c.to_string()).collect(),
    )];
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[Path::main("Npc01_Model.Mesh.Npc01_Body1")],
        &animsets,
        &[],
        &Options::default(),
    )?;
    ctx.write("professor.bin", &bytes)
}
