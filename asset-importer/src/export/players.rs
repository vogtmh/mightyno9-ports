//! Call (base game MN9Pl02Pawn) and Ray (Ray DLC, MN9Pl03Pawn) as playable characters. Their models store the clips
//! under Beck's names (beck.bin's Pl01_* / Spw09_* labels) and keep the Center / Foot / FireL sockets, so the
//! player code drives them like Beck; their sound banks use the main bank's cue names (an audio skin bank).
//! Ray's job writes nothing without the DLC and removes older output, so the game stops offering her.

use std::fs;
use std::sync::atomic::AtomicU32;

use super::audio::{pack, AudioExporter};
use super::character::{
    export_character, Mat4, Options, Path, BONE_BACKPACK, CHAR_ARM_BUSTER, CHAR_ARM_NORMAL,
    CHAR_FORM_SHIFT,
};
use super::effects::System;
use super::exporter::{fixed_value, name_value, rotation_matrix, Exporter};
use super::menu::{flatten, Source as ItemSource};
use super::movie::{movie_of, stem, texture_rgba};
use super::{Context, Dlc, Source};
use crate::image::Filter;
use crate::swf::{Character, IDENTITY, NO_CX};

pub const CALL: &str = "call.bin";
pub const CALL_AUDIO: &str = "call-audio.bin";
pub const CALL_OUTPUTS: [&str; 2] = [CALL, CALL_AUDIO];
pub const RAY: &str = "dlc/ray/ray.bin";
pub const RAY_AUDIO: &str = "dlc/ray/audio.bin";
pub const RAY_EFFECTS: &str = "dlc/ray/effects.bin";
pub const RAY_SELECT: &str = "dlc/ray/select.bin";
/// The Ray stage Explain's voices (Ray_BaseTalk_V_IN), cue names as in select.bin's pages.
pub const RAY_EXPLAIN_AUDIO: &str = "dlc/ray/explain-audio.bin";
pub const RAY_FACE: &str = "ui/ray-face.png";
pub const RAY_BIT: &str = "dlc/ray/bit.bin";
pub const RAY_TRAY: &str = "dlc/ray/formtray.bin";
/// CokRay's gaugePlHp fill / dividers and gaugePlTransform.gaugeEnergy (CokMain's frame, back and ring are the same).
const RAY_HUD: [(&str, &str); 3] = [
    ("CokRay.CokRay_I65", "ui/ray-hp-fill.png"),
    ("CokRay.CokRay_I6B", "ui/ray-hp-divider.png"),
    ("CokRay.CokRay_I57", "ui/ray-energy.png"),
];
pub const RAY_OUTPUTS: [&str; 11] = [
    RAY,
    RAY_AUDIO,
    RAY_EFFECTS,
    RAY_SELECT,
    RAY_EXPLAIN_AUDIO,
    RAY_FACE,
    RAY_BIT,
    RAY_TRAY,
    RAY_HUD[0].1,
    RAY_HUD[1].1,
    RAY_HUD[2].1,
];

/// Pl03Pawn's scratch templates (Normal/Next/Third/Walk/Ladder/Hang, each with its FaceLR < 0 twin), the
/// stage-start Kismet's pl03_entry_dash plus Pl03_W00_Appearance's notifies, and the archetype's
/// Dash/CrouchDash/Swoop effect templates.
const RAY_SYSTEMS: &[System] = &[
    (
        "ray_claw",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw"],
    ),
    (
        "ray_claw_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_R"],
    ),
    (
        "ray_claw_next",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_next"],
    ),
    (
        "ray_claw_next_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_next_R"],
    ),
    (
        "ray_claw_third",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_third"],
    ),
    (
        "ray_claw_third_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_third_R"],
    ),
    (
        "ray_claw_run",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_Run"],
    ),
    (
        "ray_claw_run_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_Run_R"],
    ),
    (
        "ray_claw_ladder",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_ladder"],
    ),
    (
        "ray_claw_ladder_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_ladder_R"],
    ),
    (
        "ray_claw_hang",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_Hang"],
    ),
    (
        "ray_claw_hang_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Claw_Hang_R"],
    ),
    (
        "ray_entry_dash",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_entry_dash"],
    ),
    (
        "ray_entry_landing",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_entry_landing"],
    ),
    (
        "ray_entry_shout",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_entry_shout"],
    ),
    (
        "ray_dash",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_dash"],
    ),
    (
        "ray_dash_low",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_dash_low"],
    ),
    (
        "ray_fall",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_fall"],
    ),
    // Pl03Pawn ChangeEffect: StartChange activates it, StartChangeEndAnim deactivates it
    (
        "ray_transforming",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_Transforming"],
    ),
    // Shell_Pl03W02FreezeBullet / Shell_Pl03W05Bullet ProjFlightTemplate, ProjExplosionTemplate and MuzzleFlash
    (
        "ray_w02_shell",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w02_shell"],
    ),
    (
        "ray_w02_die",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w02_shell_die"],
    ),
    (
        "ray_w02_muzzle",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w02_MuzzleFlash"],
    ),
    (
        "ray_w05_shell",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w05_shell"],
    ),
    (
        "ray_w05_muzzle",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w05_MuzzleFlash"],
    ),
    // Shell_Pl03W01Blast ProjFlightTemplate, ArmData[3].ArmEffect, W08StealthStart/EndEffect, Shell_Pl03W08Tackle
    (
        "ray_w01_explosion",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w01_Explosion"],
    ),
    (
        "ray_w01_fire",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w01_fire"],
    ),
    // ArmData[6].ArmEffect at FireL04 / FireR04 while StateAttackShotW04* lasts
    (
        "ray_w04_drill",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w04_DrillSpin"],
    ),
    (
        "ray_w08_fade",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w08_fade"],
    ),
    (
        "ray_w08_dash",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w08_dash"],
    ),
    // Pl03Pawn Normal/Ladder/HangSlashTemplate (+ Reverse twins), W07ChargeEffect, Shell_Pl03W07Bomb's flight
    (
        "ray_w07_slash",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w07_slash"],
    ),
    (
        "ray_w07_slash_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w07_slash_R"],
    ),
    (
        "ray_w07_slash_ladder",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w07_slash_ladder"],
    ),
    (
        "ray_w07_slash_ladder_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w07_slash_ladder_R"],
    ),
    (
        "ray_w07_slash_hang",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w07_slash_hang"],
    ),
    (
        "ray_w07_slash_hang_r",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w07_slash_hang_R"],
    ),
    (
        "ray_w07_charge",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w07_charge"],
    ),
    (
        "ray_w07_bomb",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w07_mangle"],
    ),
    // Shell_Pl03W06Searcher / Marker ProjFlightTemplate, Shell_Pl03W06Tackle DashEffectTemplate
    (
        "ray_w06_search",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w06_search"],
    ),
    (
        "ray_w06_lock",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w06_LockOn"],
    ),
    (
        "ray_w06_dash",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w06_dash"],
    ),
    // Shell_Pl03W03ElecBullet MuzzleFlash / ElectricRaysOrigin (lit while stuck), Shell_Pl03W03ElecBall
    // ProjFlightTemplate; the bullet itself is its Pl03_Bit1 mesh (dlc/ray/bit.bin)
    (
        "ray_w03_muzzle",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w03_BitShot"],
    ),
    (
        "ray_w03_zap",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w03_ElectricRays_origin"],
    ),
    // Shell_Pl03W03ElecBullet ElectricRays: local Z from the bullet to Ray's Center, Scale3D.Z = distance / 800
    (
        "ray_w03_rays",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w03_ElectricRays"],
    ),
    (
        "ray_w03_ripple",
        &["Pl03_Effect_SF.Pl03_Effect.Particle.pl03_w03_ElectricRipple"],
    ),
];

/// Pl02_AnimSet "source=label": Pl01_Stay first (the player falls back to clip 0).
const CALL_CLIPS: &[&str] = &[
    "Pl02_Stay=Pl01_Stay",
    "Pl02_Run=Pl01_Run",
    "Pl02_RunStop=Pl01_RunStop",
    "Pl02_Brake=Pl01_Brake",
    "Pl02_JumpStart=Pl01_JumpStart",
    "Pl02_JumpUp=Pl01_JumpUp",
    "Pl02_JumpTop=Pl01_JumpTop",
    "Pl02_JumpDown=Pl01_JumpDown",
    "Pl02_JumpLanding=Pl01_JumpLanding",
    "Pl02_DashNormalStart=Pl01_DashNormalStart",
    "Pl02_DashNormalLoop=Pl01_DashNormalLoop",
    "Pl02_DashNormalFinish=Pl01_DashNormalFinish",
    "Pl02_DashFlyStart=Pl01_DashFlyStart",
    "Pl02_DashFlyLoop=Pl01_DashFlyLoop",
    "Pl02_DashFlyFinish=Pl01_DashFlyFinish",
    "Pl02_LadderLoop=Pl01_LadderLoop",
    "Pl02_LadderUpEnd=Pl01_LadderUpEnd",
    "Pl02_Climb=Pl01_Climb",
    "Pl02_HangStart=Pl01_HangStart",
    "Pl02_HangLoop=Pl01_HangLoop",
    "Pl02_WallHoldStart=Pl01_WallHoldStart",
    "Pl02_WallHoldLoop=Pl01_WallHoldLoop",
    "Pl02_DamageFront=PL01_DamageFront",
    "Pl02_DamageBack=PL01_DamageBack",
    "Pl02_StayDying=Pl01_StayDying",
    "Pl02_Rolling=Pl01_RollingStart",
    "Pl02_Rolling=Pl01_RollingLoop",
    "Pl02_RollingGetup=Pl01_RollingLanding",
    "Pl02_AppearanceReturn=Pl01_Appearance",
    "Pl02_LookUp=Pl01_Win",
    "Pl02_DemoStay=Pl01_WinReturn",
    "Pl02_Negative=Pl01_Surprise",
    "Pl02_DemoStay=Pl01_SurpriseStay",
    "Pl02_DemoStay=Pl01_SurpriseReturn",
    "Pl02_ShotNormal=Spw09_ShotNormal",
    "Pl02_ShotLadder=Spw09_ShotLadder",
    "Pl02_Hover",
    "Pl02_Creep",
    "Pl02_CreepStay",
    "Pl02_CreepMove",
    "Pl02_CreepGetup",
    "Pl02_DamageCreep",
    "Pl02_Exchange",
    // Prison ForcedBattle demo (Kismet PlayerDemoAnim_14)
    "Pl02_GunSetupStart",
    "Pl02_GunSetup",
];

/// MN9Pl02SupportMesh's Pl02sp_AnimSet clips, played on its own bones (Pl02sp_AnimTree).
const BACKPACK_CLIPS: &[&str] = &[
    "Pl02sp_Stay",
    "Pl02sp_DashNormalStart",
    "Pl02sp_DashNormalLoop",
    "Pl02sp_Hover",
    "Pl02sp_Rolling",
    "Pl02sp_Exchange",
];
/// MN9Pl02Pawn.PostBeginPlay attaches the backpack here.
const BACKPACK_BONE: &str = "M_Backpack";

/// pl03_w00_motion's Pl03_Common_AnimSet and Pl03_W00_Animset.
const RAY_COMMON_CLIPS: &[&str] = &[
    "Pl03_W00_Stay=Pl01_Stay",
    "Pl03_W00_Stay=Pl01_WinReturn",
    "Pl03_W00_Run=Pl01_Run",
    "Pl03_W00_RunStop=Pl01_RunStop",
    "Pl03_W00_JumpStart=Pl01_JumpStart",
    "Pl03_W00_JumpUp=Pl01_JumpUp",
    "Pl03_W00_JumpTop=Pl01_JumpTop",
    "Pl03_W00_JumpDown=Pl01_JumpDown",
    "Pl03_W00_JumpLanding=Pl01_JumpLanding",
    "Pl03_W00_DashNormalStart=Pl01_DashNormalStart",
    "Pl03_W00_DashNormalLoop=Pl01_DashNormalLoop",
    "Pl03_W00_DashNormalFinish=Pl01_DashNormalFinish",
    "Pl03_W00_DashNormalStart=Pl01_DashFlyStart",
    "Pl03_W00_DashNormalLoop=Pl01_DashFlyLoop",
    "Pl03_W00_DashNormalFinish=Pl01_DashFlyFinish",
    "Pl03_W00_DashNormalFinish=Pl01_DashSquatFinish",
    "PL03_W00_DamageFront=PL01_DamageFront",
    "PL03_W00_DamageBack=PL01_DamageBack",
    "Pl03_W00_AttackNormal",
    "Pl03_W00_AttackNormalReturn",
];
const RAY_W00_CLIPS: &[&str] = &[
    "Pl03_W00_Brake=Pl01_Brake",
    "Pl03_W00_DashSquatStart=Pl01_DashSquatStart",
    "Pl03_W00_DashSquatLoop=Pl01_DashSquatLoop",
    "Pl03_W00_DashFallHerald=Pl01_DashFallHerald",
    "Pl03_W00_DashFallStart=Pl01_DashFallStart",
    "Pl03_W00_DashFallLoop=Pl01_DashFallLoop",
    "Pl03_W00_DashFallFinish=Pl01_DashFallFinish",
    "Pl03_W00_LadderLoop=Pl01_LadderLoop",
    "Pl03_W00_LadderUpEnd=Pl01_LadderUpEnd",
    "Pl03_W00_Climb=Pl01_Climb",
    "Pl03_W00_HangStart=Pl01_HangStart",
    "Pl03_W00_HangLoop=Pl01_HangLoop",
    "Pl03_W00_WallHoldStart=Pl01_WallHoldStart",
    "Pl03_W00_WallHoldLoop=Pl01_WallHoldLoop",
    "Pl03_W00_StayDying=Pl01_StayDying",
    "Pl03_W00_Rolling=Pl01_RollingStart",
    "Pl03_W00_Rolling=Pl01_RollingLoop",
    "Pl03_W00_RollingGetup=Pl01_RollingLanding",
    "Pl03_W00_ReverseJumpStartWait=Pl01_ReverseJumpStartWait",
    "Pl03_W00_ReverseJumpUp=Pl01_ReverseJumpUp",
    "Pl03_W00_ShotBackJump=Spw09_ShotBackJump",
    "Pl03_W00_Appearance=Pl01_Appearance",
    "Pl03_W00_HowlingEnd=Pl01_Win",
    "Pl03_W00_BossDead=Pl01_BossDead",
    "Pl03_W00_Attack2nd",
    "Pl03_W00_Attack2ndReturn",
    "Pl03_W00_Attack3rdHerald",
    "Pl03_W00_Attack3rd",
    "Pl03_W00_Attack3rdReturn",
    "Pl03_W00_AttackRun",
    "Pl03_W00_AttackRunReturn",
    "Pl03_W00_AttackLadder",
    "Pl03_W00_AttackLadderReturn",
    "Pl03_W00_AttackHang",
    "Pl03_W00_AttackHangReturn",
    // DefShotAnimRep (Cryosphere, Dynatron) and the weapon change
    "Pl03_W00_ShotNormal",
    "Pl03_W00_ShotLadder",
    "Pl03_W00_ShotHang",
    "Pl03_W00_ShotNormalReturn",
    "Pl03_W00_ShotLadderReturn",
    "Pl03_W00_ShotHangReturn",
    "Pl03_W00_WeaponChange",
    "Pl03_W00_WeaponChangeReturn",
];

/// A context whose resolver also sees the Ray DLC's packages, or None without the DLC. Ray's packages complete the
/// base maps' RAY sublevels: only jobs exporting DLC content may use such a resolver.
pub(super) fn ray_context(ctx: &Context) -> Result<Option<Context>, String> {
    let Some((_, folder)) = ctx.source.dlc.iter().find(|(kind, _)| *kind == Dlc::Ray) else {
        return Ok(None);
    };
    let mut resolver = ctx.resolver.fresh();
    resolver.add_folder(folder)?;
    Ok(Some(Context {
        source: Source {
            root: ctx.source.root.clone(),
            cooked: ctx.source.cooked.clone(),
            platform: ctx.source.platform,
            dlc: ctx.source.dlc.clone(),
        },
        resolver,
        out: ctx.out.clone(),
        languages: ctx.languages.clone(),
        quality: ctx.quality,
        ray_reflection: ctx.ray_reflection,
        report: ctx.report.clone(),
        span: [
            AtomicU32::new(ctx.span[0].load(std::sync::atomic::Ordering::Relaxed)),
            AtomicU32::new(ctx.span[1].load(std::sync::atomic::Ordering::Relaxed)),
        ],
    }))
}

fn clip_list(names: &[&str]) -> Vec<String> {
    names.iter().map(|n| n.to_string()).collect()
}

pub(super) fn remove_outputs(ctx: &Context, outputs: &[&str], folder: &str) -> Result<(), String> {
    for output in outputs {
        let path = ctx.out.join(output);
        if path.exists() {
            fs::remove_file(&path).map_err(|error| format!("{}: {error}", path.display()))?;
        }
    }
    // Only succeeds for folders left empty.
    let _ = fs::remove_dir(ctx.out.join(folder));
    let _ = fs::remove_dir(ctx.out.join("dlc"));
    Ok(())
}

/// A skin bank: cue names with one source cue path or a playlist of equally weighted paths.
fn write_bank(
    ctx: &Context,
    out: &str,
    specs: &[(&str, &str)],
    playlists: &[(&str, &[String])],
) -> Result<(), String> {
    let mut exporter = AudioExporter::new(ctx);
    let mut cues = Vec::with_capacity(specs.len() + playlists.len());
    for (name, path) in specs {
        cues.push((name.to_string(), exporter.cue(&[path.to_string()])?));
    }
    for (name, paths) in playlists {
        cues.push((name.to_string(), exporter.cue(paths)?));
    }
    let v1 = exporter.write(&cues, &[], &[]);
    let packed = pack(&exporter.waves, &cues, &[], &[], &v1)?;
    ctx.write(out, &packed)
}

/// call.bin: Pl02_Archetype's body and arms (ArmLMeshNormal / ArmLMeshBuster), Pl02_AnimSet under Beck's names.
pub fn run_call(ctx: &Context) -> Result<(), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("MN9Game")?;
    let body: Vec<Path> = [
        "Pl02_Model.Mesh.PL02_body01",
        "Pl02_Model.Mesh.PL02_LHand1",
        "Pl02_Model.Mesh.PL02_RHand1",
        "Pl02_Model.Mesh.PL02_LShot1",
    ]
    .iter()
    .map(|p| Path::main(*p))
    .collect();
    let mesh = pkg.lookup(&body[0].path).ok_or("PL02_body01 not found")?;
    let mut socket = None;
    for (offset, e) in pkg.exports.iter().enumerate() {
        if e.outer != mesh || pkg.class_of(e) != "SkeletalMeshSocket" {
            continue;
        }
        let (props, _) = pkg.read_object(offset as i32 + 1)?;
        if name_value(&props, "SocketName").as_deref() == Some("Backpack") {
            socket = Some(props);
        }
    }
    let props = socket.ok_or("Call's Backpack socket not found")?;
    let r = rotation_matrix(&fixed_value(&props, "RelativeRotation").unwrap_or(vec![0.0; 3]));
    let l = fixed_value(&props, "RelativeLocation").unwrap_or(vec![0.0; 3]);
    let socket_transform: Mat4 = [
        [r[0][0], r[0][1], r[0][2], 0.0],
        [r[1][0], r[1][1], r[1][2], 0.0],
        [r[2][0], r[2][1], r[2][2], 0.0],
        [l[0], l[1], l[2], 1.0],
    ];
    let backpack_labels = BACKPACK_CLIPS
        .iter()
        .map(|n| (n.to_string(), n.to_string()))
        .collect();
    let backpack_flag = format!("{BACKPACK_BONE}/socket");
    let options = Options {
        arm_flags: vec![
            (body[1].clone(), CHAR_ARM_NORMAL),
            (body[3].clone(), CHAR_ARM_BUSTER),
        ],
        branch_flags: vec![
            ("M_Neck1", super::character::BONE_SHOT),
            ("L_shoulder", super::character::BONE_SHOT),
            (backpack_flag.as_str(), BONE_BACKPACK),
        ],
        eye_materials: &["PL02_Eye1"],
        attachments: vec![(
            Path::main("Pl02sp_model.Mesh.Pl02sp_modelA"),
            BACKPACK_BONE.into(),
        )],
        attachment_animsets: vec![(
            BACKPACK_BONE.into(),
            Path::main("Pl02_Motion.Pl02sp_AnimSet"),
            backpack_labels,
        )],
        attachment_transforms: vec![(BACKPACK_BONE.into(), socket_transform)],
        ..Options::default()
    };
    let sets = [(
        Path::main("Pl02_Motion.Pl02_AnimSet"),
        clip_list(CALL_CLIPS),
    )];
    let bytes = export_character(
        &mut ex,
        &pkg,
        &body,
        &sets,
        &[
            "Center",
            "Foot",
            "FireL",
            "R_vernier",
            "R_vernier_Aim",
            "L_vernier",
            "L_vernier_Aim",
        ],
        &options,
    )?;
    ctx.write(CALL, &bytes)?;
    write_bank(
        ctx,
        CALL_AUDIO,
        &[
            ("jump", "MN9Game.Pl02_Sound.MN9_PL2_Jump_Cue"),
            ("dash_jump", "MN9Game.Pl02_Sound.MN9_PL2_Jump_Cue"),
            ("dash0", "MN9Game.Pl02_Sound.MN9_PL2_Accele_Move_Cue"),
            ("dash1", "MN9Game.Pl02_Sound.MN9_PL2_Accele_Move_Cue"),
            ("dash2", "MN9Game.Pl02_Sound.MN9_PL2_Accele_Move_Cue"),
            ("shot", "MN9Game.Pl02_Sound.MN9_PL2_Shot_Cue"),
            ("shot_power", "MN9Game.Pl02_Sound.MN9_PL2_Boostshot_Cue"),
            ("call_barrier", "MN9Game.Pl02_Sound.MN9_PL2_GRD_Cue"),
            (
                "call_barrier_break",
                "MN9Game.Pl02_Sound.MN9_PL2_GRD_BRK_Cue",
            ),
            ("call_jet", "MN9Game.Pl02_Sound.MN9_PL2_JET_LP_Cue"),
        ],
        &[],
    )
}

const RAY_ARCHETYPE: &str = "pl03_archetype_SF";
const RAY_MODEL: &str = "Pl03_Model_SF";
const RAY_MOTION: &str = "pl03_w00_motion_SF";
/// Section form of Ray's claws (src/player.h PLAYER_RAY_CLAW_FORM).
const RAY_CLAW_FORM: u32 = 9;

/// dlc/ray: MN9Pl03Pawn's body with both claws (ArmPatternTbl[1]: SPW_No9's 'weapon' arms are ArmData[11], the
/// claws), Pl03_Common / Pl03_W00 clips under Beck's names, and her sounds.
pub fn run_ray(ctx: &Context) -> Result<(), String> {
    let Some(ray) = ray_context(ctx)? else {
        return remove_outputs(ctx, &RAY_OUTPUTS, "dlc/ray");
    };
    let mut ex = Exporter::new(&ray.resolver, 256, ray.quality);
    let pkg = ex.res.package(RAY_ARCHETYPE)?;
    let mut meshes = vec![
        "Pl03_Model.Mesh.PL03_Body".to_string(),
        "Pl03_Model.Mesh.PL03_LClaw".to_string(),
        "Pl03_Model.Mesh.PL03_RClaw".to_string(),
        "Pl03_Model.Mesh.PL03_LHand".to_string(),
    ];
    // MN9Pl03ArmComponent ArmData[3..10]: each variation code's arm pair.
    for n in 1..=8 {
        for side in ["L", "R"] {
            meshes.push(format!("Pl03_Model.Mesh.PL03_W0{n}{side}"));
        }
    }
    let body: Vec<Path> = meshes.iter().map(|p| Path::other(RAY_MODEL, p)).collect();
    // Per-hand form tags: src/character.h uses these bits on Ray arm meshes only.
    const LEFT: u32 = 1 << 22;
    const RIGHT: u32 = 1 << 23;
    let mut arm_flags = vec![
        (body[1].clone(), LEFT | (RAY_CLAW_FORM << CHAR_FORM_SHIFT)),
        (body[2].clone(), RIGHT | (RAY_CLAW_FORM << CHAR_FORM_SHIFT)),
        (body[3].clone(), LEFT | (10 << CHAR_FORM_SHIFT)),
    ];
    for (k, path) in body[4..].iter().enumerate() {
        let side = if k % 2 == 0 { LEFT } else { RIGHT };
        arm_flags.push((path.clone(), side | ((k as u32 / 2 + 1) << CHAR_FORM_SHIFT)));
    }
    let options = Options {
        arm_flags,
        mirror: true, // Pl03_AnimTree supports left-facing component poses.
        // PL03_Body_Physics keeps M_Muff1 anchored and simulates these two joints.
        bone_flags: &[
            ("M_Muff2", super::character::BONE_SCARF),
            ("M_Muff3", super::character::BONE_SCARF),
        ],
        branch_flags: vec![
            ("M_Neck1", super::character::BONE_SHOT),
            ("L_shoulder", super::character::BONE_SHOT),
            ("R_shoulder", super::character::BONE_SHOT),
            (
                "L_shell",
                super::character::BONE_SHOT | super::character::BONE_DRILL_L,
            ),
            ("R_shell", super::character::BONE_DRILL_R),
            ("L_W_Top", super::character::BONE_AVIATOR_ARM),
            ("R_W_Top", super::character::BONE_AVIATOR_ARM),
        ],
        // StateAttackW08Stealth.Tick: 'alfa' 0 on these, Change_Hide 0.5 on the rest (CHAR_STEALTH_GROUP 1 / 0)
        material_flags: vec![("Pl03_Muff1", 1 << 20), ("Pl03_Muff2", 1 << 20), ("Pl03_Eff1", 1 << 20)],
        // Pl03_BossKillPlayer's MaterialChange switches nine body slots and its two arm overrides.
        dash_materials: vec![
            ("Pl03_Body1", "Pl03_Model.Materials.Pl03_Body2"),
            ("Pl03_Mouth1", "Pl03_Model.Materials.Pl03_Mouth2"),
            ("Pl03_Eye1", "Pl03_Model.Materials.Pl03_Eye2"),
            ("Pl03_Dark1", "Pl03_Model.Materials.Pl03_Dark2"),
            ("Pl03_Neck1", "Pl03_Model.Materials.Pl03_Neck2"),
            ("Pl03_Tooth1", "Pl03_Model.Materials.Pl03_Tooth2"),
            ("Pl03_Eff1", "Pl03_Model.Materials.Pl03_Eff2"),
            ("Pl03_Muff1", "Pl03_Model.Materials.Pl03_Muff2"),
            ("Pl03_Hand1", "Pl03_Model.Materials.Pl03_Hand2"),
            ("Pl03_Claw1R", "Pl03_Model.Materials.Pl03_Claw2R"),
        ],
        toon_translucent: true,
        ..Options::default()
    };
    let mut sets = vec![
        (
            Path::other(RAY_MOTION, "pl03_w00_motion.Pl03_Common_AnimSet"),
            clip_list(RAY_COMMON_CLIPS),
        ),
        (
            Path::other(RAY_MOTION, "pl03_w00_motion.Pl03_W00_Animset"),
            clip_list(RAY_W00_CLIPS),
        ),
    ];
    // The variation codes' sets in full (empty list = every sequence).
    for set in [
        "Pl03_W03_Animset",
        "Pl03_W04_AnimSet",
        "Pl03_W05_AnimSet",
        "Pl03_W06_AnimSet",
        "Pl03_W07_AnimSet",
    ] {
        sets.push((
            Path::other(RAY_MOTION, format!("pl03_w00_motion.{set}")),
            Vec::new(),
        ));
    }
    let bytes = export_character(
        &mut ex,
        &pkg,
        &body,
        &sets,
        &[
            "Center", "Foot", "FireL", "FireR", "FireL04", "FireR04", "FireL05", "FireR05", "EndLaser",
            "FireL04_Aim", "FireL04_Up", "FireR04_Aim", "FireR04_Up",
            "FireL05_Aim", "FireL05_Up", "FireR05_Aim", "FireR05_Up",
        ],
        &options,
    )?;
    ray.write(RAY, &bytes)?;
    // Shell_Pl03W03ElecBullet's SkeletalMesh and AnimSets
    let mut ex = Exporter::new(&ray.resolver, 256, ray.quality);
    let bit = export_character(
        &mut ex,
        &pkg,
        &[Path::other(RAY_MODEL, "Pl03_Model.Mesh.Pl03_Bit1")],
        &[(Path::main("pl03_archetype.AnimSet.Pl03W03bit_AnimSet"), Vec::new())],
        &[],
        &Options {
            opaque: true,
            ..Options::default()
        },
    )?;
    ray.write(RAY_BIT, &bit)?;
    let sound = |cue: &str| format!("{RAY_ARCHETYPE}.Pl03_Sound.{cue}");
    let specs = [
        (
            "foot",
            format!("{RAY_ARCHETYPE}.Pl03_Foot.MN9_PL3_Foot_Cement_Cue"),
        ),
        ("jump", sound("MN9_PL3_Jump_Cue")),
        ("dash_jump", sound("MN9_PL3_Dash_Jump_Cue")),
        ("dash0", sound("MN9_PL3_Dash1_Cue")),
        ("dash1", sound("MN9_PL3_Dash2_Cue")),
        ("dash2", sound("MN9_PL3_Dash3_Cue")),
        ("climb", sound("MN9_PL3_Up_Cue")),
        ("death", sound("MN9_PL3_Out_Cue")),
        ("ray_claw", sound("MN9_PL3_Claw1_Cue")),
        ("ray_claw3", sound("MN9_PL3_Claw2_Cue")),
        ("ray_change", sound("MN9_PL3_Change_Weapon_Cue")),
        // MN9Pl03Pawn MoribundSoundCue / MoribundWaterSoundCue (the loop while her health is low)
        ("ray_moribund", sound("MN9_PL3_Xel_EF_LP_Cue")),
        (
            "ray_moribund_water",
            format!("{RAY_ARCHETYPE}.Pl03_Sound_W.MN9_PL3_Xel_EF_LP_W_Cue"),
        ),
        // Shell_Pl03W05Bullet / W02FreezeBullet ShotSoundCue (skin overrides of the buster / Cryo shots)
        (
            "shot",
            format!("{RAY_ARCHETYPE}.Pl03_W05.MN9_Pl03_W05_Shot_Gatling_Cue"),
        ),
        (
            "shot_power",
            format!("{RAY_ARCHETYPE}.Pl03_W05.MN9_Pl03_W05_Shot_Gatling_Cue"),
        ),
        (
            "spw02_shot",
            format!("{RAY_ARCHETYPE}.Pl03_W02.MN9_Pl03_W02_Shot_Cue"),
        ),
        (
            "ray_w02_bound",
            format!("{RAY_ARCHETYPE}.Pl03_W02.MN9_Pl03_W02_Shot_Bound_Cue"),
        ),
        (
            "ray_w02_vanish",
            format!("{RAY_ARCHETYPE}.Pl03_W02.MN9_Pl03_W02_Shot_Vanish_Cue"),
        ),
        (
            "ray_w01_blast",
            format!("{RAY_ARCHETYPE}.Pl03_W01.MN9_Pl03_W01_Explosion_Cue"),
        ),
        (
            "ray_w01_fire",
            format!("{RAY_ARCHETYPE}.Pl03_W01.MN9_Pl03_W01_Fire_LP_Cue"),
        ),
        (
            "ray_w08_on",
            format!("{RAY_ARCHETYPE}.Pl03_W08.MN9_Pl03_W08_Stealth_ON_Cue"),
        ),
        (
            "ray_w08_off",
            format!("{RAY_ARCHETYPE}.Pl03_W08.MN9_Pl03_W08_Stealth_OFF_Cue"),
        ),
        (
            "ray_w08_dash0",
            format!("{RAY_ARCHETYPE}.Pl03_W08.MN9_Pl03_W08_Dash1_Cue"),
        ),
        (
            "ray_w08_dash1",
            format!("{RAY_ARCHETYPE}.Pl03_W08.MN9_Pl03_W08_Dash2_Cue"),
        ),
        (
            "ray_w08_dash2",
            format!("{RAY_ARCHETYPE}.Pl03_W08.MN9_Pl03_W08_Dash3_Cue"),
        ),
        (
            "ray_w07_slash",
            format!("{RAY_ARCHETYPE}.Pl03_W07.MN9_Pl03_W07_Slash_Cue"),
        ),
        (
            "ray_w07_charge",
            format!("{RAY_ARCHETYPE}.Pl03_W07.MN9_Pl03_W07_Charge_Cue"),
        ),
        (
            "ray_w07_bomb",
            format!("{RAY_ARCHETYPE}.Pl03_W07.MN9_Pl03_W07_EX_Slash_Cue"),
        ),
        (
            "ray_w06_search",
            format!("{RAY_ARCHETYPE}.Pl03_W06.MN9_Pl03_W06_Search_Cue"),
        ),
        (
            "ray_w06_lock",
            format!("{RAY_ARCHETYPE}.Pl03_W06.MN9_Pl03_W06_Lock_On_Cue"),
        ),
        (
            "ray_w06_dash0",
            format!("{RAY_ARCHETYPE}.Pl03_W06.MN9_Pl03_W06_Dash1_Cue"),
        ),
        (
            "ray_w06_dash1",
            format!("{RAY_ARCHETYPE}.Pl03_W06.MN9_Pl03_W06_Dash2_Cue"),
        ),
        (
            "ray_w06_dash2",
            format!("{RAY_ARCHETYPE}.Pl03_W06.MN9_Pl03_W06_Dash3_Cue"),
        ),
        (
            "ray_w04_shot",
            format!("{RAY_ARCHETYPE}.Pl03_W04.MN9_Pl03_W04_Drill_Shoot_Cue"),
        ),
        (
            "ray_w04_stick",
            format!("{RAY_ARCHETYPE}.Pl03_W04.MN9_Pl03_W04_Drill_Stick_Cue"),
        ),
        (
            "spw03_shot",
            format!("{RAY_ARCHETYPE}.Pl03_W03.MN9_Pl03_W03_Bitshot_Cue"),
        ),
        (
            "ray_w03_ripple",
            format!("{RAY_ARCHETYPE}.Pl03_W03.MN9_Pl03_W03_Electric_Ripple_Cue"),
        ),
        (
            "ray_w03_discharge",
            format!("{RAY_ARCHETYPE}.Pl03_W03.MN9_Pl03_W03_Discharge_LP_Cue"),
        ),
        // SubSequenceGameStart's PlaySound_3 (Ray branch) and Pl03_W00_Appearance's AnimNotify_Sound
        ("beck_appear", sound("MN9_PL3_Dash1_Cue")),
        ("ray_shout", sound("MN9_PL3_Shout_Cue")),
    ];
    let specs: Vec<(&str, &str)> = specs.iter().map(|(n, p)| (*n, p.as_str())).collect();
    // MN9Pl03Pawn.InitVoice: Pl03_VA's zero-based entry n is MN9_ACV_ray_{n + 1}. Left out because nothing plays them:
    // VoiceVitalPinch (the port has no AutoPreDamage), CommonVoiceDamageLarge (HitBackDamageNum is never positive) and
    // CommonVoiceFrozen (no caller).
    let voices: Vec<(&str, Vec<String>)> = [
        ("voice_ray_jump", 1..=2),
        ("voice_ray_claw", 3..=4),
        ("voice_ray_bump", 5..=6),
        ("voice_ray_back_jump", 7..=8),
        ("voice_ray_flip_jump", 9..=10),
        ("voice_ray_hang", 11..=11),
        ("voice_ray_ledge", 12..=12),
        ("voice_ray_climb", 13..=14),
        ("voice_ray_roll", 15..=16),
        ("voice_ray_hurt", 19..=21),
        ("voice_ray_recover", 24..=25),
        ("voice_ray_grabbed", 27..=27),
        ("voice_ray_bits", 28..=28),
        ("voice_ray_w06_lock", 29..=30),
        ("voice_ray_w07_bomb0", 31..=31),
        ("voice_ray_w07_bomb1", 32..=32),
        ("voice_ray_w07_bomb2", 33..=33),
        ("voice_ray_w08_start", 34..=35),
    ]
    .into_iter()
    .map(|(name, numbers)| {
        let cues = numbers.map(|n: u32| format!("ray_acv_SF.ray_acv.MN9_ACV_ray_{n}_Cue"));
        (name, cues.collect())
    })
    .collect();
    let voices: Vec<(&str, &[String])> = voices.iter().map(|(n, c)| (*n, c.as_slice())).collect();
    write_bank(&ray, RAY_AUDIO, &specs, &voices)?;
    super::effects::export(&ray, RAY_SYSTEMS, RAY_EFFECTS)?;
    ray_select(&ray)?;
    ray_face(&ray)?;
    let package = ray.resolver.package(RAY_ARCHETYPE)?;
    super::form_tray::export(&ray, &package, "CokRay", true, RAY_TRAY)?;
    for (texture, output) in RAY_HUD {
        ray.write(output, &texture_rgba(&package, &ray.source.cooked, texture)?.png()?)?;
    }
    Ok(())
}

/// MN9DLCData_Pl IconImage (the stage select's iconDummy1) at view size, then MN9DLCData_Stage's stage card
/// (StageImage; v5 leaves StageName to the game), premultiplied like the stage-select movie's textures: "MN9S", 5,
/// icon 56x56 RGBA, card 440x316 RGBA, the stage name (64 bytes, NUL-padded), then the Explain pages before / after
/// the clear.
fn ray_select(ctx: &Context) -> Result<(), String> {
    let package = ctx.resolver.package("dlcdatapl03_SF")?;
    let mut out = b"MN9S".to_vec();
    let raster = ctx.quality.raster_scale() as usize;
    out.extend((if raster > 1 { 6u32 } else { 5u32 }).to_le_bytes());
    if raster > 1 { out.extend((raster as u32).to_le_bytes()); }
    let (w, h) = super::stage_select::CHARA_ICON;
    let image = texture_rgba(
        &package,
        &ctx.source.cooked,
        "Texture_Pl03_StageSelect.iconPl03",
    )?;
    out.extend(super::stage_select::premultiplied(&image.resize(
        w * raster,
        h * raster,
        Filter::Lanczos,
    )));
    let stage = ctx.resolver.package("dlcdatast13_SF")?;
    let data = stage
        .lookup("dlcdatast13.dlcdatast13")
        .ok_or("no dlcdatast13")?;
    let props = stage.read_object(data)?.0;
    // StageName[language]: the array's first string is English; the game draws the translated title.
    let name = crate::language::record_localized(props.raw("StageName").ok_or("no StageName")?)?;
    let screen = texture_rgba(
        &stage,
        &ctx.source.cooked,
        "Texture_Bs20_StageSelect.screenBs20",
    )?;
    let card = super::stage_select::dlc_stage_card(ctx, &screen)?;
    out.extend(super::stage_select::premultiplied(&card));
    let mut field = [0u8; 64];
    let bytes = name.as_bytes();
    field[..bytes.len().min(63)].copy_from_slice(&bytes[..bytes.len().min(63)]);
    out.extend(field);
    // The stage select's Explain (MN9UISelectStage.StartExplain: GetExplainMessageArchetype by the clear), its pages
    // before and after the first clear in stage-dialogue.bin's page layout; their English voices go to their own bank.
    let mut voices = Vec::new();
    for (key, cue) in [
        ("ExplainBeforeClearMessageArchetypeArrayByPlayerGroup", "ray_explain_before"),
        ("ExplainAfterClearMessageArchetypeArrayByPlayerGroup", "ray_explain_after"),
    ] {
        let raw = props.raw(key).ok_or_else(|| format!("dlcdatast13 has no {key}"))?;
        let index = i32::from_le_bytes(raw.get(4..8).ok_or("short explain array")?.try_into().unwrap());
        let (pages, paths) = super::stage_select::archetype_pages(&stage, index, key, cue)?;
        super::stage_select::write_pages(&mut out, &pages)?;
        for (page, path) in pages.iter().zip(paths) {
            if !path.is_empty() {
                voices.push((page.5.clone(), format!("dlcdatast13_SF.{path}")));
            }
        }
    }
    let specs: Vec<(&str, &str)> = voices.iter().map(|(n, p)| (n.as_str(), p.as_str())).collect();
    write_bank(ctx, RAY_EXPLAIN_AUDIO, &specs, &[])?;
    ctx.write(RAY_SELECT, &out)
}

/// Ray's own CokMain (CokRay): frameFace.facePl at facePlNo09, her normal form, for the HUD.
fn ray_face(ctx: &Context) -> Result<(), String> {
    let package = ctx.resolver.package(RAY_ARCHETYPE)?;
    let movie = movie_of(&package, "CokRay.CokRay")?;
    let face = movie
        .characters()
        .find_map(|(id, character)| match character {
            Character::Sprite(timeline) => timeline.label("facePlNo09").map(|frame| (id, frame)),
            _ => None,
        })
        .ok_or("CokRay has no facePlNo09")?;
    let items = flatten(&movie, face.0 as u16, &IDENTITY, &NO_CX, face.1, &[])?;
    let Some(ItemSource::Bitmap(bitmap)) = items.first().map(|item| item.source) else {
        return Err("CokRay facePlNo09 without bitmap".into());
    };
    let file = &movie
        .images
        .get(&bitmap)
        .ok_or("CokRay face bitmap missing")?
        .file;
    let image = texture_rgba(
        &package,
        &ctx.source.cooked,
        &format!("CokRay.{}", stem(file)),
    )?;
    ctx.write(RAY_FACE, &image.png()?)
}
