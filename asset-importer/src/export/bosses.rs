//! Bosses and scripted characters built with `export_character`: Mighty No. 1 with its missile, the Gm38
//! boss door and the support drone (tools/export_bs10.py), Battalion (tools/export_bs05.py) and Mighty
//! No. 6 with its camera drone (tools/export_bs06.py).

use std::rc::Rc;

use super::character::{export_character, BoneScaleTracks, Mat4, Options, Override, Path};
use super::exporter::{fixed_value, int_array, name_value, rotation_matrix, Exporter};
use super::Context;
use crate::ue3::package::Package;

const TUTORIAL: &str = "Map10_Tutorial_Persistent00";
/// Branch bone -> bone flag.
type Overlay = &'static [(&'static str, u8)];

fn strings(names: &[&str]) -> Vec<String> {
    names.iter().map(|s| s.to_string()).collect()
}

pub fn run_bs10(ctx: &Context) -> Result<(), String> {
    struct Character {
        name: &'static str,
        package: &'static str,
        mesh: &'static str,
        animset: &'static str,
        clips: &'static [&'static str],
        sockets: &'static [&'static str],
    }
    let characters = [
        Character {
            name: "bs10",
            package: TUTORIAL,
            mesh: "Bs10_model.Mesh.Bs10_Body1",
            animset: "Bs10_Motion.Bs10_AnimSet",
            clips: &[],
            sockets: &[
                "Center",
                "Root",
                "FootMB",
                "FootLA",
                "Missile1",
                "Missile2",
                "Missile3",
                "Water_Root",
                "Missile1_Aim",
                "Missile2_Aim",
                "Missile3_Aim",
            ],
        },
        Character {
            name: "bs10missile",
            package: TUTORIAL,
            mesh: "Bs10_Effect.Mesh.Bs10_Missile1",
            animset: "Bs10_Motion.Bs10missile_AnimSet",
            clips: &["Bs10_MissileLoop"],
            sockets: &[],
        },
        Character {
            name: "gm38",
            package: "MN9Game",
            mesh: "Gm38_Model.Mesh.G_MN_Door00",
            animset: "Gm38_Motion.Gm38_AnimSet",
            clips: &["Gm38_BossDoorOpen"],
            sockets: &[],
        },
        Character {
            name: "support",
            package: "MN9Game",
            mesh: "Spt01_model.Mesh.Spt01_model1",
            animset: "Spt01_Motion.Spt01_AnimSet",
            clips: &[],
            sockets: &["R_vernier", "L_vernier"],
        },
    ];
    for c in &characters {
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let mut overrides = Vec::new();
        if c.name == "support" {
            overrides.push((0, Override::Lookup("Spt01_model.Materials.Spt01_B_body01")));
        }
        if c.name == "gm38" {
            let material_pkg = ex.res.package("Map10_TUT07")?;
            let material = material_pkg
                .lookup("Gm38_Model.Materials.M_MN_Door00_Standard_INST")
                .ok_or("Gm38 door material not found")?;
            overrides.push((0, Override::Ref(material_pkg.clone(), material)));
            overrides.push((1, Override::Ref(material_pkg, material)));
        }
        let pkg = ex.res.package(c.package)?;
        let photon = if c.name == "bs10" {
            let script = ex.res.package("MN9Game")?;
            let pickup = script
                .lookup("PickupXel.PickupXel_Boss")
                .ok_or("PickupXel_Boss not found")?;
            Some(
                fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
                    .ok_or("PickupXel_Boss without WeakenEffectPhoton")?,
            )
        } else {
            None
        };
        let options = Options {
            conjugate_anims: c.name == "bs10" || c.name == "support",
            conjugate_bind: c.name != "bs10",
            base_alpha: c.name == "support",
            material_overrides: overrides,
            photon,
            ..Options::default()
        };
        let bytes = export_character(
            &mut ex,
            &pkg,
            &[Path::main(c.mesh)],
            &[(Path::main(c.animset), strings(c.clips))],
            c.sockets,
            &options,
        )?;
        ctx.write(&format!("{}.bin", c.name), &bytes)?;
    }
    Ok(())
}

pub fn run_bs05(ctx: &Context) -> Result<(), String> {
    ctx.write("bs05.bin", &bs05_bytes(ctx, &[], 256)?)
}

/// The boss's arms: ChangeArmMeshType(1) during StateMainGun turns R_Wpn2's gatling into a pile: the spare pile there
/// (CHAR_FORM 2) and the gatling (CHAR_ATTACHED_WEAPON) swap in bs05_skin_pose / arena_boss_body.
const BS05_ARMS: [(&str, &str); 5] = [
    ("Bs05_model.Mesh.Bs05_Pile1", "R_Wpn1"),
    ("Bs05_model.Mesh.Bs05_Gatling1", "R_Wpn2"),
    ("Bs05_model.Mesh.Bs05_Pile1", "L_Wpn1"),
    ("Bs05_model.Mesh.Bs05_Pile1", "L_Wpn2"),
    ("Bs05_model.Mesh.Bs05_Pile1", "R_Wpn2@pile"),
];

/// Battalion (Bs05): `clips` limits the body clips (empty: all), `diffuse_max` the texture size.
pub fn bs05_bytes(ctx: &Context, clips: &[&str], diffuse_max: u32) -> Result<Vec<u8>, String> {
    bs05_arms_bytes(ctx, clips, diffuse_max, &BS05_ARMS, &[0, 4096, 0, 0, 2 << 16])
}

/// The Mine's demo Battalions (MN9SkeletalMeshActorMAT_1 / _4, src/mine_battalion.h): Sequence_85 / SubSeq_Bs05Init
/// attach the piles P_0 / P_1 / P_2 to R_Wpn1 / R_Wpn2 / L_Wpn1 and the gatling G to L_Wpn2; SubSeq_Bs05_Wpn_GtoP
/// swaps G for the pile P_3 there while the piles form the main gun, SubSeq_Bs05_Wpn_PtoG back.
pub fn run_mine_battalion(ctx: &Context) -> Result<(), String> {
    const ARMS: [(&str, &str); 5] = [
        ("Bs05_model.Mesh.Bs05_Pile1", "R_Wpn1"),
        ("Bs05_model.Mesh.Bs05_Pile1", "R_Wpn2"),
        ("Bs05_model.Mesh.Bs05_Pile1", "L_Wpn1"),
        ("Bs05_model.Mesh.Bs05_Gatling1", "L_Wpn2"),
        ("Bs05_model.Mesh.Bs05_Pile1", "L_Wpn2@pile"),
    ];
    let bytes = bs05_arms_bytes(
        ctx,
        &["BS05_Stay", "Bs05_GatlingNormalSetup", "Bs05_GatlingNormalHerald", "Bs05_GatlingNormalShotSide",
          "Bs05_GatlingNormalReturn", "BS05_FootMissileHerald", "BS05_FootMissileShot", "BS05_FootMissileReturn",
          "Bs05_DemoExplode", "BS05_ExplodeReturn", "Bs05_ReversionFirst", "Bs05_ReversionSecond", "Bs05_JumpHerald",
          "Bs05_JumpStart", "Bs05_JumpUp", "Bs05_JumpTop", "Bs05_JumpDown", "Bs05_DemoMainGunJumpDown",
          "Bs05_DemoMainGunHerald", "Bs05_DemoMainGunShot", "Bs05_DemoMainGunShotEnd", "Bs05_DemoMainGunTurn",
          "Bs05_DemoMainGunReturnFirst", "Bs05_DemoMainGunReturnSecond"],
        128,
        &ARMS,
        &[0, 0, 0, 4096, 2 << 16],
    )?;
    ctx.write("stages/mine/cut3.bin", &bytes)
}

fn bs05_arms_bytes(
    ctx: &Context,
    clips: &[&str],
    diffuse_max: u32,
    arms: &[(&str, &str); 5],
    arm_flags: &[u32; 5],
) -> Result<Vec<u8>, String> {
    const PACKAGE: &str = "Map04_MiB_Persistent00";
    let mut ex = Exporter::new(&ctx.resolver, diffuse_max, ctx.quality);
    let pkg = ex.res.package(PACKAGE)?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let mut arm_sets = Vec::new();
    let mut flag_names = Vec::new();
    for (index, (mesh, bone)) in arms.iter().enumerate() {
        let path = if mesh.contains("Gatling") {
            "Bs05_Motion.Bs05WpnG_AnimSet"
        } else {
            "Bs05_Motion.Bs05WpnP_AnimSet"
        };
        let set = pkg
            .lookup(path)
            .ok_or_else(|| format!("{path} not found"))?;
        let (props, _) = pkg.read_object(set)?;
        let mut labels = Vec::new();
        for reference in int_array(props.raw("Sequences").unwrap_or(&[])) {
            let name =
                name_value(&pkg.read_object(reference)?.0, "SequenceName").unwrap_or_default();
            let label = format!("w{index}_{}", name.strip_prefix("Bs05Wpn").unwrap_or(&name));
            if label.len() > 31 {
                return Err(format!("clip label {label} too long"));
            }
            match labels
                .iter_mut()
                .find(|(n, _): &&mut (String, String)| *n == name)
            {
                Some(slot) => slot.1 = label,
                None => labels.push((name, label)),
            }
        }
        // A clip subset keeps the arm clips its body clips pair with (bs05_skin_pose) and their idle poses.
        labels.retain(|(_, label): &(String, String)| {
            clips.is_empty()
                || label.ends_with("_Basic")
                || label.ends_with("_Stay")
                || clips.iter().any(|c| c.split_once('_').is_some_and(|(_, s)| label.ends_with(&format!("_{s}"))))
        });
        arm_sets.push((bone.to_string(), Path::main(path), labels));
        flag_names.push((format!("{bone}/M_Wpn"), 8u8 << index));
    }
    let options = Options {
        photon: Some(photon),
        attachments: arms
            .iter()
            .map(|(m, b)| (Path::main(*m), b.to_string()))
            .collect(),
        attachment_animsets: arm_sets,
        attachment_flags: arm_flags.to_vec(),
        branch_flags: flag_names.iter().map(|(n, f)| (n.as_str(), *f)).collect(),
        conjugate_bind: false,
        mirror: true,
        ..Options::default()
    };
    export_character(
        &mut ex,
        &pkg,
        &[Path::main("Bs05_model.Mesh.Bs05_Body1")],
        &[(Path::main("Bs05_Motion.Bs05_AnimSet"), strings(clips))],
        &[
            "Center",
            "Gauge",
            // MN9Bs05Pawn: MainBulletFire, BootBs05Eff, MissileFire, GatFire
            "Fire",
            "Fire_Aim",
            "Foot",
            "LFoot_Fire1",
            "LFoot_Fire2",
            "LFoot_Fire3",
            "LFoot_Fire4",
            "RFoot_Fire1",
            "RFoot_Fire2",
            "RFoot_Fire3",
            "RFoot_Fire4",
            "Fire1",
            "Fire2",
            "Fire3",
            "Fire4",
            "Fire5",
            "Fire6",
            "Fire1_Aim",
        ],
        &options,
    )
}

const HIGHWAY: &str = "Map13_HighWay_Persistent00";

/// Brandish (Bs07): body, hands and the socket-bound swords (tools/export_bs07.py).
pub fn run_bs07(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(HIGHWAY)?;
    let body = pkg
        .lookup("Bs07_model.Mesh.Bs07_Body1")
        .ok_or("Bs07_Body1 not found")?;
    let mut bytes = bs07_body(&mut ex, &pkg, &[])?;
    super::character::append_bs07_scales(&pkg, body, pkg.lookup("Bs07_Motion.Bs07_AnimSet").ok_or("missing Bs07 animations")?, &mut bytes)?;
    ctx.write("bs07.bin", &bytes)
}

fn bs07_body(ex: &mut Exporter, pkg: &Rc<Package>, clips: &[&str]) -> Result<Vec<u8>, String> {
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let body = pkg
        .lookup("Bs07_model.Mesh.Bs07_Body1")
        .ok_or("Bs07_Body1 not found")?;
    let mut transforms: Vec<(String, Mat4)> = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if e.outer != body || pkg.class_of(e) != "SkeletalMeshSocket" {
            continue;
        }
        let (props, _) = pkg.read_object(offset as i32 + 1)?;
        if !matches!(
            name_value(&props, "SocketName").as_deref(),
            Some("L_weapon" | "R_weapon")
        ) {
            continue;
        }
        let r = rotation_matrix(&fixed_value(&props, "RelativeRotation").unwrap_or(vec![0.0; 3]));
        let l = fixed_value(&props, "RelativeLocation").unwrap_or(vec![0.0; 3]);
        let matrix = [
            [r[0][0], r[0][1], r[0][2], 0.0],
            [r[1][0], r[1][1], r[1][2], 0.0],
            [r[2][0], r[2][1], r[2][2], 0.0],
            [l[0], l[1], l[2], 1.0],
        ];
        let bone = name_value(&props, "BoneName").unwrap_or_default();
        match transforms.iter_mut().find(|(b, _)| *b == bone) {
            Some(slot) => slot.1 = matrix,
            None => transforms.push((bone, matrix)),
        }
    }
    let sword = "Bs07_model.Mesh.Bs07_Sword1";
    let options = Options {
        arm_flags: vec![(Path::main(sword), 4096)],
        // BONE_UNSCALED: the sword actors ignore Appearance2's 1.15 hand scale.
        branch_flags: vec![("L_weapon", 32), ("R_weapon", 32)],
        photon: Some(photon),
        conjugate_bind: false,
        attachments: vec![
            (Path::main(sword), "L_weapon".into()),
            (Path::main(sword), "R_weapon".into()),
        ],
        attachment_transforms: transforms,
        attachment_native: true,
        // Only Bs07_Eye1 (Vmove .125) shows ChangeEyePattern; Bs07_Muff's Eye master has Vmove 1 (whole-texture steps).
        eye_materials: &["Bs07_Eye1"],
        eye_auto: false,
        mirror: true,
        ..Options::default()
    };
    let meshes = [
        Path::main("Bs07_model.Mesh.Bs07_Body1"),
        Path::main("Bs07_model.Mesh.Bs07_LHand1"),
        Path::main("Bs07_model.Mesh.Bs07_RHand1"),
    ];
    export_character(
        ex,
        pkg,
        &meshes,
        &[(Path::main("Bs07_Motion.Bs07_AnimSet"), strings(clips))],
        &["Center", "Gauge", "L_weapon", "R_weapon"],
        &options,
    )
}

/// The Power Plant's boss Dynatron (Bs03), from its arena package.
pub fn run_bs03(ctx: &Context) -> Result<(), String> {
    ctx.write("bs03.bin", &bs03_bytes(ctx, &[], 256)?)
}

pub fn bs03_bytes(ctx: &Context, clips: &[&str], diffuse_max: u32) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, diffuse_max, ctx.quality);
    let pkg = ex.res.package("Map06_EGP13")?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        mirror: true,
        eye_materials: &["Bs03_Eye1", "Bs03_Mouth1"],  /* SetFacialMaterial: Vanim_Eye / VAnim_mouth, both Vmove .125 */
        ..Options::default()
    };
    export_character(
        &mut ex,
        &pkg,
        &[Path::main("Bs03_model.Mesh.Bs03_Body1")],
        &[(Path::main("Bs03_Motion.Bs03_AnimSet"), strings(clips))],
        &["Center", "Gauge", "Fire", "L_horn", "R_horn"],
        &options,
    )
}

/// The Water Works' boss Cryosphere (Bs02), from its arena package: the body, both arm pairs and every clip.
/// SetArmMesh shows ArmMesh[1]/[2] (RIn, LOut) while bIsRight, else [0]/[3] (LIn, ROut): section forms 1 and 2.
pub fn run_bs02(ctx: &Context) -> Result<(), String> {
    ctx.write("bs02.bin", &bs02_bytes(ctx, &[], 256)?)
}

fn bs02_bytes(ctx: &Context, clips: &[&str], diffuse_max: u32) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, diffuse_max, ctx.quality);
    let pkg = ex.res.package("Map05_WWB13")?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let right = [Path::main("Bs02_model.Mesh.Bs02_LExport"), Path::main("Bs02_model.Mesh.Bs02_RImport")];
    let left = [Path::main("Bs02_model.Mesh.Bs02_LImport"), Path::main("Bs02_model.Mesh.Bs02_RExport")];
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        mirror: true,
        arm_flags: right
            .iter()
            .map(|path| (path.clone(), 1 << 16))
            .chain(left.iter().map(|path| (path.clone(), 2 << 16)))
            .collect(),
        ..Options::default()
    };
    let mut meshes = vec![Path::main("Bs02_model.Mesh.Bs02_Body1")];
    meshes.extend(right.iter().cloned());
    meshes.extend(left.iter().cloned());
    export_character(
        &mut ex,
        &pkg,
        &meshes,
        &[(Path::main("Bs02_Motion.Bs02_AnimSet"), strings(clips))],
        &["Center", "Gauge", "Fire_LEX", "Fire_REX", "Fire_LEX_Aim", "Fire_REX_Aim", "Fire_RIN", "Fire_LIN"],
        &options,
    )
}

/// The Oil Platform's boss Pyrogen (Bs01), from the persistent package: the body, its clips and the sockets
/// its body fire (BodyFireTemplate on F_*), charge effects ('Center') and Hellfire grab ('Beck_Hold') use.
pub fn run_bs01(ctx: &Context) -> Result<(), String> {
    ctx.write("bs01.bin", &bs01_bytes(ctx, &[], 256)?)
}

pub fn bs01_bytes(ctx: &Context, clips: &[&str], diffuse_max: u32) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, diffuse_max, ctx.quality);
    let pkg = ex.res.package(super::oil::PERSISTENT)?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        mirror: true,
        eye_materials: &["Bs01_Eye"],
        ..Options::default()
    };
    export_character(
        &mut ex,
        &pkg,
        &[Path::main("Bs01_model.Mesh.Bs01_Body1")],
        &[(Path::main("Bs01_Motion.Bs01_AnimSet"), strings(clips))],
        &[
            "Center",
            "Beck_Hold",
            "F_Head",
            "F_Spine2",
            "F_Hip",
            "F_LHand",
            "F_RHand",
            "F_LLeg",
            "F_RLeg",
            "F_LShoulder",
            "F_RShoulder",
            "F_LArm",
            "F_RArm",
        ],
        &options,
    )
}

/// The Mine's boss Seismic (Bs04), from the persistent package: the body with both arm pairs and both leg sets.
/// SetArmMesh(bDrill) swaps hands (form 1) for drills (form 2); SetLegMesh(bCaterpillar) swaps the legs
/// (CHAR_BODY_NORMAL) for the caterpillar (CHAR_BODY_DASH).
pub fn run_bs04(ctx: &Context) -> Result<(), String> {
    ctx.write("bs04.bin", &bs04_bytes(ctx, &[], 256)?)
}

fn bs04_bytes(ctx: &Context, clips: &[&str], diffuse_max: u32) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, diffuse_max, ctx.quality);
    let pkg = ex.res.package("Map07_Mine_Persistent00")?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let part = |name: &str| Path::main(format!("Bs04_model.Mesh.Bs04_{name}"));
    let flags = [
        ("LHand1", 1u32 << 16),
        ("RHand1", 1 << 16),
        ("LDrill1", 2 << 16),
        ("RDrill1", 2 << 16),
        ("Leg1", 64),
        ("Cat1", 128),
    ];
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        mirror: true,
        arm_flags: flags.iter().map(|(name, flag)| (part(name), *flag)).collect(),
        ..Options::default()
    };
    let mut meshes = vec![part("Body1")];
    meshes.extend(flags.iter().map(|(name, _)| part(name)));
    export_character(
        &mut ex,
        &pkg,
        &meshes,
        &[(Path::main("Bs04_Motion.Bs04_AnimSet"), strings(clips))],
        &["Center", "Gauge", "Root", "L_Block", "R_Block", "L_Drill", "R_Drill", "Shield", "R_weapon"],
        &options,
    )
}

/// Runtime bone flags of K9 (src/boss_bs11.h): the Neck_Rotation (M_Head1) and Saw_Rotation SkelControlWheels.
pub const BS11_BONE_NECK: u8 = 64;
pub const BS11_BONE_SAW: u8 = 128;

/// The Prison's boss K9 (MN9Bs11Pawn, Map08_CallStage06b): Bs11_Body1 with every Bs11_AnimSet clip, and the eye
/// (MN9Bs11Eye's Bs11_Eye1 SetBase'd to 'Eye') as rigid CHAR_ATTACHED_WEAPON sections the runtime hides while blind.
pub fn write_bs11(ctx: &Context, dir: &str) -> Result<(), String> {
    const PACKAGE: &str = "Map08_CallStage06b";
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(PACKAGE)?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let body = Path::main("Bs11_model.Mesh.Bs11_Body1");
    let (bone, transform) = super::enemies::socket(&ex, &body, PACKAGE, "Eye")?;
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        mirror: true,
        branch_flags: vec![
            ("M_Head1", BS11_BONE_NECK),
            ("M_BodySaw", BS11_BONE_SAW),
            ("R_ArmSaw", BS11_BONE_SAW),
            ("L_ArmSaw", BS11_BONE_SAW),
            ("R_RegSaw", BS11_BONE_SAW),
            ("L_LegSaw", BS11_BONE_SAW),
        ],
        static_attachments: vec![super::character::StaticAttachment {
            mesh: Path::main("Bs11_model.Mesh.Bs11_Eye1"),
            bone,
            transform,
            materials: vec!["Bs11_model.Materials.Bs11_Black1", "Bs11_model.Materials.Bs11_Eye1"],
            flags: super::character::CHAR_ATTACHED_WEAPON,
        }],
        ..Options::default()
    };
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[body],
        &[(Path::main("Bs11_Motion.Bs11_AnimSet"), Vec::new())],
        &[
            "Eye", "Fire", "Center", "Gauge", "Hit_Center", "Hit_Head", "Hit_Hip", "Hit_L_Arm3", "Hit_L_Leg",
            "Hit_R_Arm3", "Hit_R_Leg", "Hit_Neck2", "Hit_Tail",
        ],
        &options,
    )?;
    ctx.write(&format!("{dir}/bs11.bin"), &bytes)
}

/// The Robot Factory's mid-boss Bs18 (MN9Bs18Pawn extends MN9Bs10Pawn, archetype Bs18_Normal): Bs10_Body1 with
/// Bs10_AnimSet, SwapMaterial's eight Bs18_* instances (MN9Game) and the antenna SetBase'd to 'Antenna'.
pub fn write_bs18(ctx: &Context, dir: &str) -> Result<(), String> {
    const PACKAGE: &str = "Map14_Factory_Persistent00";
    const MATERIALS: [&str; 8] = [
        "Bs18_model.Materials.Bs18_Body",
        "Bs18_model.Materials.Bs18_Line",
        "Bs18_model.Materials.Bs18_Sphere",
        "Bs18_model.Materials.Bs18_eye1",
        "Bs18_model.Materials.Bs18_Metalic",
        "Bs18_model.Materials.Bs18_Brown",
        "Bs18_model.Materials.Bs18_Face",
        "Bs18_model.Materials.Bs18_Line2",
    ];
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(PACKAGE)?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let mut overrides = Vec::new();
    for (slot, path) in MATERIALS.iter().enumerate() {
        let index = script.lookup(path).ok_or_else(|| format!("{path} not found"))?;
        overrides.push((slot, Override::Ref(script.clone(), index)));
    }
    let body = Path::main("Bs10_model.Mesh.Bs10_Body1");
    // PostBeginPlay: Mesh.AttachComponentToSocket(AntennaMesh, 'Antenna') (Bs18_model.Mesh.Bs10_Antenna).
    let (bone, transform) = super::enemies::socket(&ex, &body, PACKAGE, "Antenna")?;
    let options = Options {
        conjugate_anims: true,
        conjugate_bind: false,
        material_overrides: overrides,
        photon: Some(photon),
        attachments: vec![(Path::main("Bs18_model.Mesh.Bs10_Antenna"), bone.clone())],
        attachment_transforms: vec![(bone, transform)],
        attachment_native: true,
        ..Options::default()
    };
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[body],
        &[(Path::main("Bs10_Motion.Bs10_AnimSet"), Vec::new())],
        &[
            "Center", "Root", "FootMB", "FootLA", "Missile1", "Missile2", "Missile3", "Water_Root", "Missile1_Aim",
            "Missile2_Aim", "Missile3_Aim",
        ],
        &options,
    )?;
    ctx.write(&format!("{dir}/bs18.bin"), &bytes)
}

/// The Robot Factory's Bs19 (MN9Bs19Pawn, archetype Bs19_BattleFirst): Bs19_Model with its MN9Bs19TowerPawn's pillar
/// (Bs19_BG01) and cover (Bs19_BG00), which SetParentAnimComponent to it, and Bs12BG_AnimSet. bTransformFromAnimParent:
/// both take over the pawn mesh's offset and scale, and the pillar's own Translation applies within them.
pub fn write_bs19(ctx: &Context, dir: &str) -> Result<(), String> {
    const PACKAGE: &str = "Map14_Factory_Persistent00";
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(PACKAGE)?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let tower = script
        .lookup("Default__MN9Bs19TowerPawn.MySkeletalMeshComponent")
        .ok_or("MN9Bs19TowerPawn mesh component not found")?;
    let offset = fixed_value(&script.read_object(tower)?.0, "Translation")
        .and_then(|t| <[f64; 3]>::try_from(t).ok())
        .ok_or("MN9Bs19TowerPawn mesh without Translation")?;
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        mesh_translations: vec![(Path::main("Bs19_BG.Mesh.Bs19_BG01"), offset.map(|v| v as f32))],
        material_flags: vec![("M_Bs12_Monitor", super::character::CHAR_MONITOR_DAMAGE)],
        ..Options::default()
    };
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[
            Path::main("Bs19_BG.Mesh.Bs19_Model"),
            Path::main("Bs19_BG.Mesh.Bs19_BG01"),
            Path::main("Bs19_BG.Mesh.Bs19_BG00"),
        ],
        &[(Path::main("Bs12_Motion.Bs12BG_AnimSet"), Vec::new())],
        &["screen", "Eye"],
        &options,
    )?;
    ctx.write(&format!("{dir}/bs19.bin"), &bytes)
}

const FACTORY_BOSS_ROOM: &str = "Map14_Factory_page10";

/// The Robot Factory's boss Bs12, the management system (MN9Bs12Pawn, Bs12_ManagementSystem): Bs12_model with its two
/// pole meshes (SetParentAnimComponent) and Bs12BG_AnimSet.
pub fn write_bs12(ctx: &Context, dir: &str) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(FACTORY_BOSS_ROOM)?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    // Close the 96-world-unit gap below the 1.2-scaled base without moving the open console or window.
    let options = Options { photon: Some(photon), conjugate_bind: false,
        base_extension: Some((80.0, 160.0)), ..Options::default() };
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[
            Path::main("Bs12_BG.Mesh.Bs12_model"),
            Path::main("Bs12_BG.Mesh.Bs12_BG01"),
            Path::main("Bs12_BG.Mesh.Bs12_BG00"),
        ],
        &[(Path::other("Map14_Factory_Persistent00", "Bs12_Motion.Bs12BG_AnimSet"), Vec::new())],
        &["screen", "Eye", "Center"],
        &options,
    )?;
    ctx.write(&format!("{dir}/bs12.bin"), &bytes)
}

/// Bs12's guardian as one rig: the MN9Bs12GroundWork (Bs12_Body1) with the parts it spawns on its sockets and moves
/// there every tick (FollowUpParts): MN9Bs12Waist on West_Parts and MN9Bs12Body on UpperBody, which carries
/// MN9Bs12Head on Head and the arms on L_Arm / R_Arm. The parts' AnimSets share clip suffixes and lengths: every
/// clip becomes G_<suffix>, each part's merged into it (bone flags 1 / 2 / 4 / 8 / 16 per part).
pub fn write_bs12_guardian(ctx: &Context, dir: &str) -> Result<(), String> {
    const PARTS: [(&str, &str, &str, &str, u8); 5] = [
        ("Bs12_model.Mesh.Bs12_WestParts1", "Bs12_Body1", "West_Parts", "Bs12_Motion.Bs12WestParts_AnimSet", 1),
        ("Bs12_model.Mesh.Bs12_UpperBody1", "Bs12_Body1", "UpperBody", "Bs12_Motion.Bs12UpperBody_AnimSet", 2),
        ("Bs12_model.Mesh.Bs12_Head1", "Bs12_UpperBody1", "Head", "Bs12_Motion.Bs12Head_AnimSet", 4),
        ("Bs12_model.Mesh.Bs12_L_Arm1", "Bs12_UpperBody1", "L_Arm", "Bs12_Motion.Bs12LArm_AnimSet", 8),
        ("Bs12_model.Mesh.Bs12_R_Arm1", "Bs12_UpperBody1", "R_Arm", "Bs12_Motion.Bs12RArm_AnimSet", 16),
    ];
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(FACTORY_BOSS_ROOM)?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let mut attachments = Vec::new();
    let mut transforms = Vec::new();
    let mut animsets = Vec::new();
    let mut flags = Vec::new();
    // The bone each part hangs from in the merged rig: the ground work's own, or "<body anchor>/<bone>" on the body.
    let mut body_anchor = String::new();
    for (mesh, owner, socket_name, set_path, flag) in PARTS {
        let (bone, transform) = super::enemies::socket(
            &ex,
            &Path::main(format!("Bs12_model.Mesh.{owner}")),
            FACTORY_BOSS_ROOM,
            socket_name,
        )?;
        let anchor = if owner == "Bs12_Body1" { bone } else { format!("{body_anchor}/{bone}") };
        if socket_name == "UpperBody" {
            body_anchor = anchor.clone();
        }
        let set = pkg.lookup(set_path).ok_or_else(|| format!("{set_path} not found"))?;
        let (props, _) = pkg.read_object(set)?;
        let mut labels = Vec::new();
        for reference in int_array(props.raw("Sequences").unwrap_or(&[])) {
            let name = name_value(&pkg.read_object(reference)?.0, "SequenceName").unwrap_or_default();
            let suffix = name.split_once('_').map(|(_, s)| s).unwrap_or(&name);
            labels.push((name.clone(), format!("G_{suffix}")));
        }
        attachments.push((Path::main(mesh), anchor.clone()));
        transforms.push((anchor.clone(), transform));
        animsets.push((anchor.clone(), Path::main(set_path), labels));
        flags.push((format!("{anchor}/socket"), flag));
    }
    // The ground work's clips under the same G_<suffix> labels (clip names hold 31 characters).
    let gw_set = pkg
        .lookup("Bs12_Motion.Bs12Body_AnimSet")
        .ok_or("Bs12Body_AnimSet not found")?;
    let mut gw_clips = Vec::new();
    for reference in int_array(pkg.read_object(gw_set)?.0.raw("Sequences").unwrap_or(&[])) {
        let name = name_value(&pkg.read_object(reference)?.0, "SequenceName").unwrap_or_default();
        let suffix = name.split_once('_').map(|(_, s)| s.to_owned()).unwrap_or_else(|| name.clone());
        gw_clips.push(format!("{name}=G_{suffix}"));
    }
    // Each part's AnimSet is its own skeleton's: its root track is a root's (not conjugated), the others follow
    // conjugate_anims (attachment_root_conjugate).
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        attachment_root_conjugate: true,
        attachments,
        attachment_transforms: transforms,
        attachment_animsets: animsets,
        attachment_native: true,
        merge_attachment_clips: true,
        branch_flags: flags.iter().map(|(n, f)| (n.as_str(), *f)).collect(),
        ..Options::default()
    };
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[Path::main("Bs12_model.Mesh.Bs12_Body1")],
        &[(Path::main("Bs12_Motion.Bs12Body_AnimSet"), gw_clips)],
        &[
            "Center", "West_Parts", "UpperBody", "Head", "H_light", "L_Missile", "R_Missile", "L_Arm4", "R_Arm4",
            "L_Nozzle1", "R_Nozzle1", "L_lidht", "L_WestJoint", "R_WestJoint", "L_HeadJoint", "R_HeadJoint", "M_Bumper",
        ],
        &options,
    )?;
    ctx.write(&format!("{dir}/bs12g.bin"), &bytes)
}

/// Bs12's missiles: MN9Shell_Bs12ClusterMissile (bs12_Cluster, CHAR_BODY_NORMAL) and its falling children
/// (bs12_dejectile, CHAR_BODY_DASH).
pub fn write_bs12_missiles(ctx: &Context, dir: &str) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(FACTORY_BOSS_ROOM)?;
    let cluster = Path::main("Bs12_Effect.Mesh.bs12_Cluster");
    let child = Path::main("Bs12_Effect.Mesh.bs12_dejectile");
    let options = Options {
        arm_flags: vec![(Path::main("Bs12_Effect.Mesh.bs12_Cluster"), 64), (Path::main("Bs12_Effect.Mesh.bs12_dejectile"), 128)],
        conjugate_bind: false,
        ..Options::default()
    };
    let bytes = export_character(&mut ex, &pkg, &[cluster, child], &[], &["Fire"], &options)?;
    ctx.write(&format!("{dir}/bs12missile.bin"), &bytes)
}

/// Bone flag of Gm51's M_Arm4 branch: MN9Gm51PawnBG's Arm_TransrationZ (src/factory_boss_bg.h).
pub const GM51_ARM_BONES: u8 = 1;

/// Bs12's room background (src/factory_boss_bg.h): MN9Gm51PawnBG's robot arm (Gm51_Body1, Gm51_Stay; Gm51_Catch /
/// _CatchHerald / _CatchEnd for the MN9Bs12ReCreateRobotArms) and the assembly line's MN9Bs12BG_Arm / _Head /
/// _Waist (their meshes in the bind pose: no AnimTree).
pub fn write_boss_room_background(ctx: &Context, dir: &str) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let script = ex.res.package("MN9Game")?;
    let options = Options {
        branch_flags: vec![("M_Arm4", GM51_ARM_BONES)],
        conjugate_bind: false,
        factory_bg_lod: true,
        ..Options::default()
    };
    let bytes = export_character(
        &mut ex,
        &script,
        &[Path::main("Gm51_Model.Mesh.Gm51_Body1")],
        &[(Path::main("Gm51_Motion.Gm51_AnimSet"),
           strings(&["Gm51_Stay", "Gm51_Catch", "Gm51_CatchHerald", "Gm51_CatchEnd"]))],
        &[],
        &options,
    )?;
    ctx.write(&format!("{dir}/gm51bg.bin"), &bytes)?;
    let pkg = ex.res.package(FACTORY_BOSS_ROOM)?;
    for (name, mesh) in [("arm", "Bs12_UpperBody1"), ("head", "Bs12_Head1"), ("waist", "Bs12_WestParts1")] {
        let options = Options {
            conjugate_bind: false,
            factory_bg_lod: true,
            ..Options::default()
        };
        let bytes = export_character(&mut ex, &pkg, &[Path::main(format!("Bs12_model.Mesh.{mesh}"))], &[], &[], &options)
            .map_err(|error| format!("{mesh}: {error}"))?;
        ctx.write(&format!("{dir}/bs12bg_{name}.bin"), &bytes)?;
    }
    Ok(())
}

/// Gm17_IceBlockFactorySupport's Gm_IceBlock: Demo_3's ice pillar under Cryosphere (src/factory_cameos.h).
pub fn write_factory_ice_block(ctx: &Context, dir: &str) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 128, ctx.quality);
    let pkg = ex.res.package(super::factory::PERSISTENT)?;
    let comp_index = pkg
        .lookup("Gm17_ArcheType.Gm17_IceBlockFactorySupport.MyStaticMeshComponent")
        .ok_or("Gm17_IceBlockFactorySupport mesh component not found")?;
    let comp = pkg.read_object(comp_index)?.0;
    let (mpkg, mesh_index) = ex.resolve_some(&pkg, super::exporter::object_value(&comp, "StaticMesh"))?;
    let mesh = crate::ue3::assets::StaticMesh::read(&mpkg, mesh_index)?;
    let overrides: Vec<i32> = comp
        .raw("Materials")
        .map(|raw| int_array(raw))
        .unwrap_or_default();
    let mut sections = Vec::new();
    for (k, section) in mesh.sections.iter().enumerate() {
        let (mat_pkg, mat) = match overrides.get(k) {
            Some(&r) if r != 0 => (pkg.clone(), r),
            _ => (mpkg.clone(), section.material),
        };
        let (diffuse, _) = ex.material(&mat_pkg, mat)?;
        sections.push((section.first, section.faces * 3, diffuse, 0));
    }
    let bytes = super::enemies::static_sections_character(&mesh, &sections, &ex);
    ctx.write(&format!("{dir}/iceblock.bin"), &bytes)
}

/// The Capitol's boss Countershade (Bs08): the hunt through the rooms (MN9Gm36Pawn) and the arena share the model.
pub fn run_bs08(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(super::capitol::PERSISTENT)?;
    ctx.write("bs08.bin", &bs08_body(&mut ex, &pkg, &[])?)?;
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    let photon = fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or("PickupXel_Boss without WeakenEffectPhoton")?;
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        ..Options::default()
    };
    // MN9Gm36Bit / MN9Bs08BitAssault: the camera drone (Gm36_Bit).
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[Path::main("Bs08_model.Mesh.Bs08_Camera1")],
        &[(Path::main("Bs08_Motion.Bs08bit_AnimSet"), Vec::new())],
        &[],
        &options,
    )?;
    ctx.write("bs08bit.bin", &bytes)
}

fn bs08_body(ex: &mut Exporter, pkg: &Rc<Package>, clips: &[&str]) -> Result<Vec<u8>, String> {
    export_character(
        ex,
        pkg,
        &[Path::main("Bs08_model.Mesh.Bs08_Body1")],
        &[(Path::main("Bs08_Motion.Bs08_AnimSet"), strings(clips))],
        &["Center", "Fire"],
        &Options {
            material_flags: vec![
                ("BS08_Head", 1 << 20),
                ("BS08_Hat", 1 << 20),
                ("BS08_Mant", 1 << 20),
                ("BS08_Mant2", 1 << 20),
                ("BS08_Body", 2 << 20),
                ("BS08_Eye", 2 << 20),
                ("BS08_Mouth", 2 << 20),
                ("BS08_Hand", 3 << 20),
            ],
            toon_translucent: true,
            base_alpha: true,
            conjugate_bind: false,
            ..Options::default()
        },
    )
}

/// The Highway's helper (Bs04 rushing in, export_bs07.py --helper).
/// stages/hiw/cut0..3.bin: the skeletal split-car halves, with the Highway sunset materials (export_bs07 --cars).
pub fn run_cars(ctx: &Context) -> Result<(), String> {
    for (number, model) in ["03_01", "03_02", "02_01", "02_02"].iter().enumerate() {
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        ex.highway_materials = true;
        ex.highway_region = "sunset".into();
        let pkg = ex.res.package(HIGHWAY)?;
        let options = Options {
            conjugate_bind: false,
            ..Options::default()
        };
        let bytes = export_character(
            &mut ex,
            &pkg,
            &[Path::main(format!("Gm34_Model.Mesh.Gm34_Model{model}"))],
            &[(
                Path::main(format!("Gm34_Motion.Gm34_AnimSet_Model{model}")),
                Vec::new(),
            )],
            &[],
            &options,
        )?;
        ctx.write(&format!("stages/hiw/cut{number}.bin"), &bytes)?;
    }
    Ok(())
}

pub fn run_helper(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(HIGHWAY)?;
    let meshes: Vec<Path> = pkg
        .exports
        .iter()
        .enumerate()
        .filter(|(offset, e)| {
            pkg.class_of(e) == "SkeletalMesh"
                && ["Bs04_Body1", "Bs04_LHand1", "Bs04_RHand1"]
                    .contains(&pkg.object_name(*offset as i32 + 1))
        })
        .map(|(offset, _)| Path::main(pkg.full_path(offset as i32 + 1)))
        .collect();
    if !meshes.iter().any(|m| m.path.ends_with(".Bs04_Body1")) {
        return Err("Bs04_Body1 not found".into());
    }
    let clips = strings(&[
        "Bs04_RushMove",
        "Bs04_RushMoveEnd",
        "Bs04_RushMoveStart",
        "Bs04_DemoRushGripHerald",
        "Bs04_DemoRushGripStart",
        "Bs04_DemoRushGrip",
    ]);
    let options = Options {
        conjugate_bind: false,
        ..Options::default()
    };
    let bytes = export_character(
        &mut ex,
        &pkg,
        &meshes,
        &[(Path::main("Bs04_Motion.Bs04_AnimSet"), clips)],
        &[],
        &options,
    )?;
    ctx.write("stages/hiw/helper.bin", &bytes)
}

pub fn run_bs06(ctx: &Context) -> Result<(), String> {
    type Character = (&'static str, &'static str, &'static str, Overlay);
    let characters: [Character; 2] = [
        (
            "bs06",
            "Bs06_model.Mesh.Bs06_Body1",
            "Bs06_Motion.Bs06_AnimSet",
            &[("M_Pro1", 1), ("M_Tail2", 1), ("L_Jet", 2), ("R_Jet", 2)],
        ),
        (
            "bs06cam",
            "Bs06_model.Mesh.Bs06_Camera",
            "Bs06_Motion.Bs06_Camera",
            &[],
        ),
    ];
    for (name, mesh, animset, overlay) in characters {
        let bytes = bs06_part(ctx, None, mesh, animset, overlay, name == "bs06", &[], 256)?;
        ctx.write(&format!("{name}.bin"), &bytes)?;
    }
    let mut ex = Exporter::new(&ctx.resolver, 512, ctx.quality);
    ctx.write("bs06bomb.bin", &bs06_bomb(&mut ex)?)
}

fn bs06_bomb(ex: &mut Exporter) -> Result<Vec<u8>, String> {
    const RADIO_TOWER: &str = "Map09_RT_Persistent00";
    let pkg = ex.res.package(RADIO_TOWER)?;
    export_character(
        ex,
        &pkg,
        &[Path::main("Bs06_model.Mesh.Bs06_Bomb1")],
        &[],
        &["Fire"],
        &Options {
            light_level: RADIO_TOWER,
            ..Options::default()
        },
    )
}

#[cfg(test)]
#[test]
#[ignore = "requires original game data; MN9_AVIATOR_SOURCE points to the cooked folder"]
fn aviator_bomb_appearance_source() {
    let cooked = std::env::var_os("MN9_AVIATOR_SOURCE").expect("MN9_AVIATOR_SOURCE");
    let resolver = crate::ue3::resolver::Resolver::new(cooked).unwrap();
    for quality in [super::Quality::Standard, super::Quality::High] {
        let mut ex = Exporter::new(&resolver, 512, quality);
        let bytes = bs06_bomb(&mut ex).unwrap();
        let header =
            |i: usize| u32::from_le_bytes(bytes[i * 4..i * 4 + 4].try_into().unwrap()) as usize;
        let (bones, vertices, indices, sections) = (header(2), header(3), header(4), header(5));
        let light =
            36 + bones * 52 + vertices * 32 + (indices * 2).next_multiple_of(4) + sections * 20;
        for (i, expected) in [0.702471, -0.209273, 0.680250].into_iter().enumerate() {
            let at = light + i * 4;
            let value = f32::from_le_bytes(bytes[at..at + 4].try_into().unwrap());
            assert!((value - expected).abs() < 1e-5, "light axis {i}: {value}");
        }
        let [diffuse, shade] = ex.textures.as_slice() else {
            panic!("expected a base texture and a toon LUT")
        };
        assert_eq!((diffuse.width, diffuse.height, diffuse.mips), (128, 128, 5));
        let mut baseline = Exporter::new(&resolver, 512, quality);
        let base = &diffuse.data[..128 * 128 * 4];
        let id =
            super::character::rgba_texture(&mut baseline, "bomb box filter", 128, 128, base, 0);
        let mut expected = baseline.textures[id as usize].data.clone();
        let mut offset = (128 * 128 + 64 * 64) * 4;
        for (size, column) in [(32, 7), (16, 3)] {
            let step = 128 / size;
            for row in 0..size / 2 {
                let src = ((row * step + step / 2) * 128 + 29) * 4;
                let dst = offset + (row * size + column) * 4;
                let painted = &base[src..src + 3];
                assert!(painted.iter().all(|&c| c >= 220));
                assert!(
                    expected[dst + 1] < 200,
                    "box filter unexpectedly preserved the band"
                );
                expected[dst..dst + 3].copy_from_slice(painted);
            }
            offset += size * size * 4;
        }
        assert_eq!(
            diffuse.data, expected,
            "only the band RGB at 32 and 16 should change"
        );
        // The Radio Tower sun reaches saturation on the lit face; the weaker tutorial LUT does not.
        assert_eq!(&shade.data[63 * 4..63 * 4 + 3], &[255, 255, 255]);
    }
}

pub fn write_colo_aviator(ctx: &Context, dir: &str) -> Result<(), String> {
    let body = bs06_part(
        ctx,
        Some("Map15_COLO_Persistent00"),
        "Bs06_model.Mesh.Bs06_Body1",
        "Bs06_Motion.Bs06_AnimSet",
        &[("M_Pro1", 1), ("M_Tail2", 1), ("L_Jet", 2), ("R_Jet", 2)],
        true,
        &["Bs06_FlyMove", "Bs06_Bombing", "Bs06_Stay", "Bs06_propeller", "Bs06_JetRotation"],
        256,
    )?;
    ctx.write(&format!("{dir}/aviator.bin"), &body)
}

/// Aviator's body (Bs06_Body1, `body`) or camera; `clips` limits the clips (empty: all).
fn bs06_part(
    ctx: &Context,
    level: Option<&str>,
    mesh: &str,
    animset: &str,
    overlay: Overlay,
    body: bool,
    clips: &[&str],
    diffuse_max: u32,
) -> Result<Vec<u8>, String> {
    let mut ex = Exporter::new(&ctx.resolver, diffuse_max, ctx.quality);
    let pkg = ex.res.package(level.unwrap_or("Map09_RT_Persistent00"))?;
    let mut options = Options {
        light_level: level.unwrap_or(TUTORIAL),
        branch_flags: overlay.to_vec(),
        mirror: body,
        /* BossBattlePose sets the Bs06_Blade material's alfa to 0 (CHAR_ATTACHED_WEAPON, hidden by the body mask) */
        material_flags: if body { vec![("Bs06_Blade", 4096)] } else { Vec::new() },
        eye_materials: if body { &["Bs06_Eye"] } else { &[] },
        conjugate_bind: false,
        ..Options::default()
    };
    let mesh = Path::main(mesh);
    if let Some(level @ "Map15_COLO_Persistent00") = level {
        // MN9Bs06Pawn.PostBeginPlay mounts six Bs06_Bomb1 components. Use a separate
        // section form to show them only on the post-landing cameo, not the folded fly-in.
        options.attachment_native = true;
        let bomb = Path::main("Bs06_model.Mesh.Bs06_Bomb1");
        for socket in ["R_Mis2", "R_Mis3", "R_Mis4", "L_Mis2", "L_Mis3", "L_Mis4"] {
            let (bone, transform) = super::enemies::socket(&ex, &mesh, level, socket)?;
            options.attachments.push((bomb.clone(), bone));
            options
                .attachment_flags
                .push(1 << super::character::CHAR_FORM_SHIFT);
            options.attachment_sockets.push(Some(transform));
        }
    }
    export_character(
        &mut ex,
        &pkg,
        &[mesh],
        &[(Path::main(animset), strings(clips))],
        &[
            "Root", "Center", "Gauge", "FireL", "FireR", "L_Jet", "R_Jet", "L_Wing", "R_Wing",
            "L_Mis2", "L_Mis3", "L_Mis4", "R_Mis2", "R_Mis3", "R_Mis4", "screen", "L_UFire",
            "L_DFire", "R_UFire", "R_DFire",
        ],
        &options,
    )
}

/// The Robot Factory's Mighty Number cameos (src/factory_cameos.h): the bosses with only the clips their demo
/// pawns (MN9Bs0xPawnDemo*, MN9SkeletalMeshActorMAT_0) play, at 128 texels.
pub fn run_factory_cameos(ctx: &Context) -> Result<(), String> {
    const SIZE: u32 = 128;
    let bs06 = bs06_part(
        ctx,
        None,
        "Bs06_model.Mesh.Bs06_Body1",
        "Bs06_Motion.Bs06_AnimSet",
        &[("M_Pro1", 1), ("M_Tail2", 1), ("L_Jet", 2), ("R_Jet", 2)],
        true,
        &["Bs06_Stay", "Bs06_OutA_Herald", "Bs06_OutA_Start", "Bs06_OutA_Loop", "Bs06_Fly_out", "Bs06_propeller",
          "Bs06_JetRotation"],
        SIZE,
    )?;
    ctx.write("stages/factory/cameo_bs06.bin", &bs06)?;
    let bs03 = bs03_bytes(
        ctx,
        &["Bs03_Stay", "Bs03_Move", "Bs03_MoveBack", "Bs03_SuctionStart", "Bs03_Suction", "Bs03_BitHerald", "Bs03_Bit",
          "Bs03_BitAttackHerald", "Bs03_BitAttackStart", "Bs03_DischargeHerald", "Bs03_DischargeStart",
          "Bs03_Discharge", "Bs03_DischargeEnd"],
        SIZE,
    )?;
    ctx.write("stages/factory/cameo_bs03.bin", &bs03)?;
    let bs05 = bs05_bytes(
        ctx,
        &["BS05_Stay", "Bs05_JumpHerald", "Bs05_JumpStart", "Bs05_JumpUp", "Bs05_JumpTop", "Bs05_JumpDown",
          "Bs05_JumpLanding", "Bs05_GatlingNormalSetup", "Bs05_GatlingNormalHerald", "Bs05_GatlingNormalShotSide",
          "Bs05_GatlingNormalReturn", "BS05_FootMissileHerald", "BS05_FootMissileShot", "BS05_FootMissileReturn"],
        SIZE,
    )?;
    ctx.write("stages/factory/cameo_bs05.bin", &bs05)?;
    let bs01 = bs01_bytes(
        ctx,
        &["Bs01_Stay", "Bs01_ExplosionAttackHerald", "Bs01_ExplosionAttack", "Bs01_ExplosionAttackLoop",
          "Bs01_ExplosionAttackReturn", "Bs01_HellfireHeraldStart", "Bs01_HellfireHerald", "Bs01_HellfireHeraldEnd",
          "Bs01_LariatHeraldStart", "Bs01_LariatHerald"],
        SIZE,
    )?;
    ctx.write("stages/factory/cameo_bs01.bin", &bs01)?;
    // Demo_3's support pawns (MN9Bs02FactorySupportPawn, MN9Bs08FactorySupportPawn, MN9Bs04PawnDemoStage14,
    // MN9Bs07PawnDemo): the clips of their AnimTrees' states the port plays.
    let bs02 = bs02_bytes(
        ctx,
        &["Bs02_Sit", "Bs02_SitEnd", "Bs02_JumpHerald", "Bs02_JumpStart", "Bs02_JumpTop", "Bs02_JumpDown",
          "Bs02_JumpLanding", "Bs02_WaterHoverHerald", "Bs02_WaterHoverRotation", "Bs02_WaterFreeze",
          "Bs02_BehindJumpLanding", "Bs02_BehindStaySpecial", "Bs02_BehindFrozenShotHerald", "Bs02_BehindFrozenShot",
          "Bs02_BehindFrozenShotReturn", "Bs02_BehindTurn", "Bs02_ShakeHand"],
        SIZE,
    )?;
    ctx.write("stages/factory/cameo_bs02.bin", &bs02)?;
    let mut ex = Exporter::new(&ctx.resolver, SIZE, ctx.quality);
    let pkg = ex.res.package(super::capitol::PERSISTENT)?;
    let bs08 = bs08_body(
        &mut ex,
        &pkg,
        &["Bs08_StaySit", "Bs08_BitHerald", "Bs08_BitAttack", "Bs08_DepthShotHerald", "Bs08_DepthShotStay",
          "Bs08_DepthShotAttack", "Bs08_DepthShotReturnStart", "Bs08_DepthShotReturn"],
    )?;
    ctx.write("stages/factory/cameo_bs08.bin", &bs08)?;
    let bs04 = bs04_bytes(
        ctx,
        &["Bs04_Stay", "Bs04_RPunchChangeDrill", "Bs04_RPunchAttack1HeraldStart", "Bs04_RPunchAttack1Herald",
          "Bs04_RPunchAttack1Start", "Bs04_RPunchAttack1End", "Bs04_RPunchAttack2HeraldStart", "Bs04_RPunchAttack2Herald",
          "Bs04_RPunchAttack2Start", "Bs04_RPunchAttack2End", "Bs04_RPunchAttackReturn", "Bs04_RPunchChangeHand",
          "Bs04_DemoGutsPoseStart", "Bs04_DemoGutsPose"],
        SIZE,
    )?;
    ctx.write("stages/factory/cameo_bs04.bin", &bs04)?;
    let mut ex = Exporter::new(&ctx.resolver, SIZE, ctx.quality);
    let pkg = ex.res.package(HIGHWAY)?;
    let bs07 = bs07_body(
        &mut ex,
        &pkg,
        &["Bs07_DemoStay", "Bs07_DownCutHerald", "Bs07_DownCutLoop", "Bs07_AirRollCutLanding", "Bs07_AirRollCutReturn",
          "Bs07_AirRollCutLoop", "Bs07_JampHerald", "Bs07_JampStart", "Bs07_JampUp", "Bs07_JampTop", "Bs07_JampDown",
          "Bs07_JampLanding", "Bs07_RollCutLoop", "Bs07_RollCutEND", "Bs07_RollCutReturn", "Bs07_TurnIn", "Bs07_TurnOut",
          "Bs07_Stay", "Bs07_SPAttackHerald", "Bs07_SPAttackLoop"],
    )?;
    ctx.write("stages/factory/cameo_bs07.bin", &bs07)?;
    // Demo_3's Npc08Pawn (MN9Npc08Pawn): Bs10_Body1 with its own materials, Bs10_AnimTree's Stay / Defeat.
    let mut ex = Exporter::new(&ctx.resolver, SIZE, ctx.quality);
    let pkg = ex.res.package(super::factory::PERSISTENT)?;
    let options = Options {
        conjugate_anims: true,
        conjugate_bind: false,
        ..Options::default()
    };
    let npc08 = export_character(
        &mut ex,
        &pkg,
        &[Path::main("Bs10_model.Mesh.Bs10_Body1")],
        &[(Path::main("Bs10_Motion.Bs10_AnimSet"), strings(&["Bs10_Stay", "Bs10_Defeat"]))],
        &["Center"],
        &options,
    )?;
    ctx.write("stages/factory/cameo_npc08.bin", &npc08)?;
    // MN9Bs03BitPawnEx (Demo_4's Dynatron) and MN9Bs08FactoryBit (Demo_3's Countershade, Bs08_FactoryBit).
    for (name, mesh, set) in [
        ("bs03bit", "Bs03_model.Mesh.Bs03_Item1", "Bs03_Motion.Bs03bit_AnimSet"),
        ("bs08bit", "Bs08_model.Mesh.Bs08_Camera1", "Bs08_Motion.Bs08bit_AnimSet"),
    ] {
        let mut ex = Exporter::new(&ctx.resolver, SIZE, ctx.quality);
        let pkg = ex.res.package(super::factory::PERSISTENT)?;
        let options = Options {
            conjugate_bind: false,
            ..Options::default()
        };
        let bytes = export_character(&mut ex, &pkg, &[Path::main(mesh)], &[(Path::main(set), Vec::new())], &[], &options)?;
        ctx.write(&format!("stages/factory/cameo_{name}.bin"), &bytes)?;
    }
    Ok(())
}

const COLO_BOSS_ROOM: &str = "Map15_COLO12";

/// PickupXel_Boss's WeakenEffectPhoton (every boss's photon colour).
fn boss_photon(ex: &Exporter) -> Result<Vec<f64>, String> {
    let script = ex.res.package("MN9Game")?;
    let pickup = script
        .lookup("PickupXel.PickupXel_Boss")
        .ok_or("PickupXel_Boss not found")?;
    fixed_value(&script.read_object(pickup)?.0, "WeakenEffectPhoton")
        .ok_or_else(|| "PickupXel_Boss without WeakenEffectPhoton".to_owned())
}

/// Bs13 bone flags (src/boss_bs13.h): the worm head's and segments' branches, posed by their own overlay clips.
pub const BS13_BONE_HEAD: u8 = 1;
pub const BS13_BONE_FOOT: u8 = 2;

/// The Colosseum's final boss Bs13 (Map15_COLO12):
/// - bs13a.bin: the cloud MN9Bs13CloudPawn, Bs13A_body1 with its TeethMesh (body2) and RingMesh (body3), which
///   SetParentAnimComponent to it and hide with the barrier (CHAR_ATTACHED_WEAPON), and Bs13A_Animset;
/// - bs13b.bin: the worm, Bs13B_Main1's hidden skeleton with MN9Bs13WormHeadPawn's Bs13B_Head1 on 'spine5_head' and
///   the four MN9Bs13WormBodyPawn segments (Bs13B_Foot1, foot2..4) on 'spine1..4'. Main clips keep their names; the
///   head's are H_<name>, the segments' F_<name> (one clip moves all four), played as bone-masked overlays. Each
///   segment's sections carry CHAR_SEGMENT direction n (shown while its bit is set).
pub fn write_bs13(ctx: &Context, dir: &str) -> Result<(), String> {
    {
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let pkg = ex.res.package(COLO_BOSS_ROOM)?;
        let photon = boss_photon(&ex)?;
        let weapon = super::character::CHAR_ATTACHED_WEAPON;
        let body = Path::main("Bs13A_model.Mesh.Bs13A_body1");
        let animset = "Bs13A_Motion.Bs13A_Animset";
        let (bone, transform) = super::enemies::socket(&ex, &body, COLO_BOSS_ROOM, "Core")?;
        let options = Options {
            photon: Some(photon),
            conjugate_bind: false,
            mirror: true,
            branch_flags: vec![("M_Ring1", 1), ("M_Ring2", 1), ("M_Xel", 2)],
            // AnimNodeBlendPerBone_2 takes the scale of M_Xel from these size clips, not the base action.
            bone_scale_tracks: Some(BoneScaleTracks {
                animset,
                sequences: &[
                    "Bs13A_Size1",
                    "Bs13A_Size2",
                    "Bs13A_Size3",
                    "Bs13A_Size4",
                    "Bs13A_Size5",
                    "Bs13A_Size1_Stop",
                    "Bs13A_Size5_Stop",
                ],
                bone: "M_Xel",
            }),
            static_attachments: vec![super::character::StaticAttachment {
                mesh: Path::main("Bs13A_model.Mesh.Bs13A_core"),
                bone,
                transform,
                materials: vec!["Bs13A_model.Materials.Bs13A_core"],
                flags: 0,
            }],
            arm_flags: vec![
                (Path::main("Bs13A_model.Mesh.Bs13A_body2"), weapon),
                (Path::main("Bs13A_model.Mesh.Bs13A_body3"), weapon),
            ],
            ..Options::default()
        };
        let bytes = export_character(
            &mut ex,
            &pkg,
            &[
                body,
                Path::main("Bs13A_model.Mesh.Bs13A_body2"),
                Path::main("Bs13A_model.Mesh.Bs13A_body3"),
            ],
            &[(Path::main(animset), Vec::new())],
            &["Center", "Core", "Gauge", "ring1", "ring2"],
            &options,
        )?;
        ctx.write(&format!("{dir}/bs13a.bin"), &bytes)?;
    }
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package(COLO_BOSS_ROOM)?;
    let photon = boss_photon(&ex)?;
    let main = Path::main("Bs13B_model.Mesh.Bs13B_Main1");
    const PARTS: [(&str, &str, &str, &str); 5] = [
        ("Bs13B_Head1", "spine5_head", "Bs13B_Motion.Bs13B_Head_Animset", "H_"),
        ("Bs13B_Foot1", "spine1", "Bs13B_Motion.Bs13B_Foot_Animset", "F_"),
        ("Bs13B_foot2", "spine2", "Bs13B_Motion.Bs13B_Foot_Animset", "F_"),
        ("Bs13B_foot3", "spine3", "Bs13B_Motion.Bs13B_Foot_Animset", "F_"),
        ("Bs13B_foot4", "spine4", "Bs13B_Motion.Bs13B_Foot_Animset", "F_"),
    ];
    let (mut attachments, mut transforms, mut animsets, mut flags, mut section_flags) =
        (Vec::new(), Vec::new(), Vec::new(), Vec::new(), Vec::new());
    for (n, (mesh, socket_name, set_path, prefix)) in PARTS.into_iter().enumerate() {
        let (bone, transform) = super::enemies::socket(&ex, &main, COLO_BOSS_ROOM, socket_name)?;
        let set = pkg.lookup(set_path).ok_or_else(|| format!("{set_path} not found"))?;
        let mut labels = Vec::new();
        for reference in int_array(pkg.read_object(set)?.0.raw("Sequences").unwrap_or(&[])) {
            let name = name_value(&pkg.read_object(reference)?.0, "SequenceName").unwrap_or_default();
            labels.push((name.clone(), format!("{prefix}{name}")));
        }
        attachments.push((Path::main(format!("Bs13B_model.Mesh.{mesh}")), bone.clone()));
        transforms.push((bone.clone(), transform));
        animsets.push((bone.clone(), Path::main(set_path), labels));
        flags.push((format!("{bone}/socket"), if n == 0 { BS13_BONE_HEAD } else { BS13_BONE_FOOT }));
        // CHAR_SEGMENT direction n-1, index 0 (character.h)
        section_flags.push(if n == 0 { 0 } else { ((n as u32 - 1) * 8 + 1) << 24 });
    }
    let foot_paths: Vec<_> = attachments[1..].iter().map(|(path, _)| path.path.clone()).collect();
    let foot_sockets = ["Foot1Center", "Foot2Center", "Foot3Center", "Foot4Center"];
    let mut socket_aliases: Vec<_> = foot_paths.iter().zip(foot_sockets)
        .map(|(mesh, alias)| (mesh.as_str(), "Center", alias)).collect();
    socket_aliases.push(("Bs13B_model.Mesh.Bs13B_Head1", "Center", "HeadCenter"));
    let options = Options {
        photon: Some(photon),
        conjugate_bind: false,
        socket_aliases: &socket_aliases,
        // Main1 is hidden, but its CurrentYawLR mirror drives all five sockets.
        mirror: true,
        geometry: Some(Vec::new()),
        attachment_root_conjugate: true,
        attachments,
        attachment_transforms: transforms,
        attachment_animsets: animsets,
        attachment_flags: section_flags,
        attachment_native: true,
        merge_attachment_clips: true,
        branch_flags: flags.iter().map(|(n, f)| (n.as_str(), *f)).collect(),
        ..Options::default()
    };
    let bytes = export_character(
        &mut ex,
        &pkg,
        &[main],
        &[(Path::main("Bs13B_Motion.Bs13B_Main_Animset"), Vec::new())],
        &["Center", "spine1", "spine2", "spine3", "spine4", "spine5_head", "spine5_head_Aim", "spine5_head_Up"],
        &options,
    )?;
    ctx.write(&format!("{dir}/bs13b.bin"), &bytes)?;
    // FinalDemo's Trinity (all body clips) and its independently posed MN9Bs13DemoBudPawn. The aim and up
    // points preserve the Bud socket's authored roll in the existing position-only socket format.
    let demo_models: [(&str, &str, &str, &[&str]); 4] = [
        ("bs13c", "Bs13C_model.Mesh.B13C_body1", "Bs13C_Motion.Bs13C_Animset", &["Center", "Bud", "Bud_Aim", "Bud_Up"]),
        ("bs13bud", "Bs13C_model.Mesh.B13C_body2", "Bs13C_Motion.Bs13C_Bud_AnimSet", &[]),
        ("bs13wbud", "Bs13B_model.Mesh.Bs13B_Head2", "Bs13B_Motion.Bs13B_Bud_AnimSet", &[]),
        ("bs13core", "Bs13A_model.Mesh.Bs13A_core2", "Bs13A_Motion.Bs13A_core2_Animset", &["Center"]),
    ];
    for (file, mesh, set, sockets) in demo_models {
        let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
        let pkg = ex.res.package(COLO_BOSS_ROOM)?;
        let options = Options { conjugate_bind: false, ..Options::default() };
        let bytes = export_character(&mut ex, &pkg, &[Path::main(mesh)], &[(Path::main(set), Vec::new())], sockets,
                                     &options)?;
        ctx.write(&format!("{dir}/{file}.bin"), &bytes)?;
    }
    Ok(())
}
