//! Skinned characters (tools/export_character.py): MN9C files with skeleton, skinned vertices, toon-shaded
//! sections, textures, animation clips and sockets. `run` writes Beck (beck.bin) and his special weapon
//! forms (beck-forms.bin); the enemy and boss exporters reuse `export_character`.

use std::rc::Rc;

use super::exporter::{
    array, first_mip_rgba, fixed_value, int_array, name_value, rotation_matrix, Dict, Exporter, MaterialChain,
    Ref, Sun, TextureRecord, FLAG_ALPHA, FLAG_MASKED, FLAG_TWO_SIDED, FMT_RGBA8, TEXTURE_NEAREST,
};
use super::Context;
use crate::image::{Filter, Image};
use crate::ue3::assets::SkeletalMesh;
use crate::ue3::package::{Package, Reader, Value};

pub const CHAR_ARM_NORMAL: u32 = 16;
pub const CHAR_ARM_BUSTER: u32 = 32;
pub const CHAR_BODY_NORMAL: u32 = 64;
pub const CHAR_BODY_DASH: u32 = 128;
pub const CHAR_BODY_SWOOP: u32 = 256;
pub const CHAR_ARM: u32 = 512;
pub const CHAR_EYE: u32 = 1024;
pub const CHAR_HAND_FINISH: u32 = 2048;
/// character.h CHAR_ATTACHED_WEAPON: hidden while the body mask carries CHAR_WEAPON_HIDDEN.
pub const CHAR_ATTACHED_WEAPON: u32 = 4096;
pub const CHAR_FORM_SHIFT: u32 = 16;
pub const CHAR_MONITOR_DAMAGE: u32 = 1 << 30;
const CHAR_PHOTON_MASK: u32 = 1 << 31;
const SHADE_W: usize = 64;
const SHADE_H: usize = 32;
const LIGHT_LEVEL: &str = "Map10_Tutorial_Persistent00";
const AMBIENT: [f32; 3] = [0.30, 0.34, 0.42];
const SELF_GLOW: f32 = 0.125;
const TOON_BASES: [&str; 8] = [
    "PlayerBase",
    "Base",
    "Glass",
    "Ph_Base",
    "PlayerRetro",
    "RayBase",
    "RayMadness",
    "Ship",
];
pub const BONE_SHOT: u8 = 1;
pub const BONE_SCARF: u8 = 2;
pub const BONE_AVIATOR_ARM: u8 = 64;
const BONE_AVIATOR_HEAD: u8 = 128;
/// Call's backpack bones: its own clip plays on them as an overlay.
pub const BONE_BACKPACK: u8 = 4;
/// Ray's Seismic drill bones (Pl03_AnimTree LShell / RShell SkelControlSingleBone on L_shell / R_shell): the runtime
/// moves them to the drill shell.
pub const BONE_DRILL_L: u8 = 8;
pub const BONE_DRILL_R: u8 = 16;
const NO_GLOW: [f32; 5] = [0.0; 5];
/// Model_Materials Fire's emissive gain over Base * lerp(Base, 2, Base.a) (linear).
const FIRE_GLOW: [f32; 3] = [0.6, 0.1, 0.012];

/// A mesh or anim set path, optionally in a package other than the main one.
#[derive(Clone, PartialEq)]
pub struct Path {
    pub package: Option<&'static str>,
    pub path: String,
    /// A further instance of the same mesh (its own section flags and material overrides).
    pub copy: u8,
}

impl Path {
    pub fn main(path: impl Into<String>) -> Self {
        Self {
            package: None,
            path: path.into(),
            copy: 0,
        }
    }

    pub fn other(package: &'static str, path: impl Into<String>) -> Self {
        Self {
            package: Some(package),
            path: path.into(),
            copy: 0,
        }
    }

    pub fn main_copy(path: impl Into<String>, copy: u8) -> Self {
        Self {
            package: None,
            path: path.into(),
            copy,
        }
    }
}

/// [(sequence name, clip label)].
pub type ClipLabels = Vec<(String, String)>;
/// Vertex positions, normals and bone indices of one mesh.
type Skin = (Vec<[f32; 3]>, Vec<[f32; 3]>, Vec<[u8; 4]>);
/// Anim set, clip names, track bone prefix and optional labels.
type ClipSource<'a> = (&'a Path, Vec<String>, String, Option<&'a ClipLabels>);

pub enum Override {
    /// A path looked up in the main package.
    Lookup(&'static str),
    Ref(Rc<Package>, i32),
    /// A resolved component material whose compiled shader uses Change_eff_Mult.
    ChangeEffMult(Rc<Package>, i32),
}

pub struct BoneScaleTracks<'a> {
    pub animset: &'a str,
    pub sequences: &'a [&'a str],
    pub bone: &'a str,
}

pub struct Options<'a> {
    pub arm_flags: Vec<(Path, u32)>,
    pub material_flags: Vec<(&'a str, u32)>,
    pub branch_flags: Vec<(&'a str, u8)>,
    pub bone_flags: &'a [(&'a str, u8)],
    pub socket_aliases: &'a [(&'a str, &'a str, &'a str)],
    pub opaque: bool,
    pub skip_materials: &'a [&'a str],
    pub conjugate_anims: bool,
    pub base_alpha: bool,
    pub conjugate_bind: bool,
    pub eye_materials: &'a [&'a str],
    /// Photon banks also tag every 'Eye'-master section (enemy eye atlases); off when only eye_materials apply.
    pub eye_auto: bool,
    pub geometry: Option<Vec<Path>>,
    /// Extend the base in bind space: (extension, height at which the correction reaches zero).
    pub base_extension: Option<(f32, f32)>,
    /// Body meshes drawn by a child component: its Translation, in the parent component's space.
    pub mesh_translations: Vec<(Path, [f32; 3])>,
    pub dash_look: bool,
    /// Toon-shade translucent PlayerBase-like materials (RayBase) as masked sections instead of flat blended ones.
    pub toon_translucent: bool,
    /// Level package supplying the dominant light for the toon LUT and light direction.
    pub light_level: &'a str,
    /// The enemy's SetPhoton colour (MN9EnemyPawn): lights 'Base' / 'Glass' / 'Ph_Base' instances (MN9C v5).
    pub photon: Option<Vec<f64>>,
    /// (mesh, body bone): meshes with their own skeleton fixed rigidly to a body bone (AttachComponent).
    pub attachments: Vec<(Path, String)>,
    /// (body bone, anim set, [(sequence, clip label)]): animate an attachment's own skeleton.
    pub attachment_animsets: Vec<(String, Path, ClipLabels)>,
    /// Section material index -> replacement material.
    pub material_overrides: Vec<(usize, Override)>,
    /// The same for one mesh only (a component's Materials), ahead of `material_overrides`.
    pub mesh_material_overrides: Vec<(Path, usize, Override)>,
    /// Material name -> another material in the mesh package whose base and mask fill the dash texture slot
    /// (Bs20's BodyMaterialRunawayList and Ray's BossKillRoom MaterialChange).
    pub dash_materials: Vec<(&'a str, &'a str)>,
    /// Body bone -> extra transform applied before the bone's bind pose (socket offsets).
    pub attachment_transforms: Vec<(String, Mat4)>,
    /// Per attachment (same order as `attachments`): extra section flags and its own socket transform, for one
    /// mesh fixed to many sockets of one bone (Zk10's flame bar segments).
    pub attachment_flags: Vec<u32>,
    pub attachment_sockets: Vec<Option<Mat4>>,
    /// Rigid attachments are separate actors on their socket: their mesh's own Origin / RotOrigin applies first.
    pub attachment_native: bool,
    /// Append the MN9m mirror table (the AnimTree mirrors the pose while facing left).
    pub mirror: bool,
    /// Append one bone's scale track for the selected sequences in this body AnimSet.
    pub bone_scale_tracks: Option<BoneScaleTracks<'a>>,
    /// Static meshes of actors SetBase'd to a socket (MN9Bs11Eye on 'Eye'): rigid sections on the socket's bone.
    pub static_attachments: Vec<StaticAttachment>,
    /// An attachment clip labelled like an earlier clip writes its bones into that clip (parts animated in step).
    pub merge_attachment_clips: bool,
    /// Attachment clips keep their attachment's root track as stored, as a rig root (Bs12's parts).
    pub attachment_root_conjugate: bool,
    /// Append reduced index ranges for Factory background props.
    pub factory_bg_lod: bool,
}

/// A static mesh fixed to `bone` through the socket `transform`, its section materials (main package paths) and
/// extra section flags.
pub struct StaticAttachment {
    pub mesh: Path,
    pub bone: String,
    pub transform: Mat4,
    pub materials: Vec<&'static str>,
    pub flags: u32,
}

impl Default for Options<'_> {
    fn default() -> Self {
        Self {
            arm_flags: Vec::new(),
            material_flags: Vec::new(),
            branch_flags: Vec::new(),
            bone_flags: &[],
            socket_aliases: &[],
            opaque: false,
            skip_materials: &[],
            conjugate_anims: true,
            base_alpha: false,
            conjugate_bind: true,
            eye_materials: &[],
            eye_auto: true,
            geometry: None,
            base_extension: None,
            mesh_translations: Vec::new(),
            dash_look: true,
            toon_translucent: false,
            light_level: LIGHT_LEVEL,
            photon: None,
            attachments: Vec::new(),
            attachment_animsets: Vec::new(),
            material_overrides: Vec::new(),
            mesh_material_overrides: Vec::new(),
            dash_materials: Vec::new(),
            attachment_transforms: Vec::new(),
            attachment_flags: Vec::new(),
            attachment_sockets: Vec::new(),
            attachment_native: false,
            mirror: false,
            bone_scale_tracks: None,
            static_attachments: Vec::new(),
            merge_attachment_clips: false,
            attachment_root_conjugate: false,
            factory_bg_lod: false,
        }
    }
}

pub type Mat4 = [[f64; 4]; 4];

fn quat_matrix(q: [f64; 4]) -> [[f64; 3]; 3] {
    let [x, y, z, w] = q;
    [
        [
            1.0 - 2.0 * (y * y + z * z),
            2.0 * (x * y + w * z),
            2.0 * (x * z - w * y),
        ],
        [
            2.0 * (x * y - w * z),
            1.0 - 2.0 * (x * x + z * z),
            2.0 * (y * z + w * x),
        ],
        [
            2.0 * (x * z + w * y),
            2.0 * (y * z - w * x),
            1.0 - 2.0 * (x * x + y * y),
        ],
    ]
}

/// Inverse of quat_matrix for the rotation part of a row-vector matrix.
fn matrix_quat(m: &Mat4) -> [f64; 4] {
    let trace = m[0][0] + m[1][1] + m[2][2];
    let q = if trace > 0.0 {
        let s = (trace + 1.0).sqrt() * 2.0;
        [
            (m[1][2] - m[2][1]) / s,
            (m[2][0] - m[0][2]) / s,
            (m[0][1] - m[1][0]) / s,
            0.25 * s,
        ]
    } else if m[0][0] > m[1][1] && m[0][0] > m[2][2] {
        let s = (1.0 + m[0][0] - m[1][1] - m[2][2]).sqrt() * 2.0;
        [
            0.25 * s,
            (m[0][1] + m[1][0]) / s,
            (m[2][0] + m[0][2]) / s,
            (m[1][2] - m[2][1]) / s,
        ]
    } else if m[1][1] > m[2][2] {
        let s = (1.0 + m[1][1] - m[0][0] - m[2][2]).sqrt() * 2.0;
        [
            (m[0][1] + m[1][0]) / s,
            0.25 * s,
            (m[1][2] + m[2][1]) / s,
            (m[2][0] - m[0][2]) / s,
        ]
    } else {
        let s = (1.0 + m[2][2] - m[0][0] - m[1][1]).sqrt() * 2.0;
        [
            (m[2][0] + m[0][2]) / s,
            (m[1][2] + m[2][1]) / s,
            0.25 * s,
            (m[0][1] - m[1][0]) / s,
        ]
    };
    normalize64(q)
}

/// numpy (Accelerate dgemm) 4x4 product.
pub(super) fn matmul4(a: &Mat4, b: &Mat4) -> Mat4 {
    let mut c = [[0.0; 4]; 4];
    for i in 0..4 {
        for j in 0..4 {
            c[i][j] = a[i][2].mul_add(b[2][j], a[i][0] * b[0][j])
                + a[i][3].mul_add(b[3][j], a[i][1] * b[1][j]);
        }
    }
    c
}

/// One row of numpy's 2-D `(rows, 4) @ (4, 4)`: Accelerate switches kernels at 400 rows.
pub(super) fn rows_matmul4(v: [f64; 4], m: &Mat4, rows: usize) -> [f64; 4] {
    if rows >= 400 {
        return vecmat4(v, m);
    }
    std::array::from_fn(|j| {
        v[2].mul_add(m[2][j], v[0] * m[0][j]) + v[3].mul_add(m[3][j], v[1] * m[1][j])
    })
}

/// numpy 1-D `v @ M` for a 4x4 matrix.
fn vecmat4(v: [f64; 4], m: &Mat4) -> [f64; 4] {
    let mut out = [0.0; 4];
    for (j, o) in out.iter_mut().enumerate() {
        let mut s = 0.0;
        for k in 0..4 {
            s = v[k].mul_add(m[k][j], s);
        }
        *o = s;
    }
    out
}

/// numpy `np.linalg.inv` of a 4x4 matrix as Accelerate computes it (0 mismatches in 2400 values): recursive
/// dgetrf2 (rank-1 updates unfused, the 2-wide dgemm as c - fma(a1, b1, a0 * b0), reciprocal pivot scaling),
/// then dgetrs with fused forward and back substitution.
fn inv4(m: &Mat4) -> Mat4 {
    let mut a = *m;
    let mut piv = [0usize; 4];
    let pivot = |a: &mut Mat4, piv: &mut [usize; 4], j: usize| {
        let mut p = j;
        for i in j + 1..4 {
            if a[i][j].abs() > a[p][j].abs() {
                p = i;
            }
        }
        piv[j] = p;
        a.swap(p, j);
        let r = 1.0 / a[j][j];
        for row in a.iter_mut().skip(j + 1) {
            row[j] *= r;
        }
    };
    pivot(&mut a, &mut piv, 0);
    for i in 1..4 {
        a[i][1] -= a[i][0] * a[0][1];
    }
    pivot(&mut a, &mut piv, 1);
    for k in 2..4 {
        a[1][k] -= a[1][0] * a[0][k];
    }
    for i in 2..4 {
        for k in 2..4 {
            a[i][k] -= a[i][1].mul_add(a[1][k], a[i][0] * a[0][k]);
        }
    }
    pivot(&mut a, &mut piv, 2);
    a[3][3] -= a[3][2] * a[2][3];
    piv[3] = 3;
    let mut b = [[0.0f64; 4]; 4];
    for (i, row) in b.iter_mut().enumerate() {
        row[i] = 1.0;
    }
    for (j, &p) in piv.iter().enumerate() {
        b.swap(j, p);
    }
    #[allow(clippy::needless_range_loop)]
    for col in 0..4 {
        for k in 0..4 {
            for i in k + 1..4 {
                b[i][col] = (-b[k][col]).mul_add(a[i][k], b[i][col]);
            }
        }
        for k in (0..4).rev() {
            b[k][col] *= 1.0 / a[k][k];
            for i in 0..k {
                b[i][col] = (-b[k][col]).mul_add(a[i][k], b[i][col]);
            }
        }
    }
    b
}

fn world_matrices(parents: &[i32], quats: &[[f64; 4]], positions: &[[f64; 3]]) -> Vec<Mat4> {
    let mut out: Vec<Mat4> = Vec::with_capacity(parents.len());
    for (b, &parent) in parents.iter().enumerate() {
        let r = quat_matrix(quats[b]);
        let mut m = [[0.0; 4]; 4];
        for i in 0..3 {
            m[i][..3].copy_from_slice(&r[i]);
        }
        m[3] = [positions[b][0], positions[b][1], positions[b][2], 1.0];
        let world = if b == 0 {
            m
        } else {
            matmul4(&m, &out[parent as usize])
        };
        out.push(world);
    }
    out
}

fn ref_pose(mesh: &SkeletalMesh, conjugate: bool) -> (Vec<[f64; 4]>, Vec<[f64; 3]>) {
    let quats = mesh
        .bones
        .iter()
        .enumerate()
        .map(|(i, b)| {
            let mut q = b.quat.map(|v| v as f64);
            if conjugate && i > 0 {
                q[3] = -q[3];
            }
            q
        })
        .collect();
    (
        quats,
        mesh.bones.iter().map(|b| b.pos.map(|v| v as f64)).collect(),
    )
}

enum Rot {
    Single(Vec<[f32; 4]>),
    Double(Vec<[f64; 4]>),
}

struct Track {
    pos: Option<Vec<[f32; 3]>>,
    pos_t: Option<Vec<f64>>,
    rot: Option<Rot>,
    rot_t: Option<Vec<f64>>,
    scale: Option<Vec<[f32; 3]>>,
    scale_t: Option<Vec<f64>>,
}

fn f32_at(data: &[u8], offset: usize) -> f32 {
    f32::from_le_bytes(data[offset..offset + 4].try_into().unwrap())
}

fn key_times(stream: &[u8], offset: usize, keys: usize, frames: usize) -> Vec<f64> {
    let offset = (offset + 3) & !3;
    (0..keys)
        .map(|k| {
            if frames < 256 {
                stream[offset + k] as f64
            } else {
                u16::from_le_bytes([stream[offset + 2 * k], stream[offset + 2 * k + 1]]) as f64
            }
        })
        .collect()
}

/// SequenceLength, NumFrames and the per-bone key tracks.
type Sequence = (f64, usize, Vec<(String, Track)>);

fn decode_sequence(
    pkg: &Package,
    index: i32,
    track_bones: &[String],
    scale_bone: Option<&str>,
) -> Result<Sequence, String> {
    let (props, end) = pkg.read_object(index)?;
    let mut r = Reader::new(&pkg.data, end);
    r.count()?;
    let stream_len = r.count()?;
    let stream = r.bytes(stream_len)?;
    let offsets = int_array(props.raw("CompressedTrackOffsets").unwrap_or(&[]));
    let frames = props.number("NumFrames").unwrap_or(1.0) as usize;
    let key_format =
        name_value(&props, "KeyEncodingFormat").unwrap_or("AKF_ConstantKeyLerp".into());
    let rot_format =
        name_value(&props, "RotationCompressionFormat").unwrap_or("ACF_Float96NoW".into());
    let trans_format =
        name_value(&props, "TranslationCompressionFormat").unwrap_or("ACF_None".into());
    let sequence = name_value(&props, "SequenceName").unwrap_or_default();
    if !matches!(rot_format.as_str(), "ACF_Float96NoW" | "ACF_Fixed48NoW")
        || trans_format != "ACF_None"
    {
        return Err(format!("{sequence}: {rot_format}/{trans_format}"));
    }
    let per_track = offsets.len() / track_bones.len();
    if scale_bone.is_some() && (per_track != 6 || offsets.len() != 6 * track_bones.len()) {
        return Err(format!(
            "{sequence}: expected translation, rotation and scale offsets"
        ));
    }
    let mut tracks: Vec<(String, Track)> = Vec::new();
    for (t, bone) in track_bones.iter().enumerate() {
        let o = &offsets[per_track * t..per_track * t + 4];
        let (toff, tkeys, roff, rkeys) =
            (o[0] as usize, o[1] as usize, o[2] as usize, o[3] as usize);
        let pos = (tkeys > 0).then(|| {
            (0..tkeys)
                .map(|k| [0, 1, 2].map(|c| f32_at(stream, toff + 12 * k + 4 * c)))
                .collect::<Vec<_>>()
        });
        let fixed = rot_format == "ACF_Fixed48NoW" && rkeys > 1;
        let stride = if fixed { 6 } else { 12 };
        let rot = if rkeys > 0 && fixed {
            Some(Rot::Double(
                (0..rkeys)
                    .map(|k| {
                        let v = [0, 1, 2].map(|c| {
                            let at = roff + 6 * k + 2 * c;
                            (u16::from_le_bytes([stream[at], stream[at + 1]]) as f64 - 32767.0)
                                / 32767.0
                        });
                        let w = (1.0 - (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]))
                            .clamp(0.0, 1.0)
                            .sqrt();
                        [v[0], v[1], v[2], w]
                    })
                    .collect(),
            ))
        } else if rkeys > 0 {
            Some(Rot::Single(
                (0..rkeys)
                    .map(|k| {
                        let v = [0, 1, 2].map(|c| f32_at(stream, roff + 12 * k + 4 * c));
                        let w = (1.0f32 - (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]))
                            .clamp(0.0, 1.0)
                            .sqrt();
                        [v[0], v[1], v[2], w]
                    })
                    .collect(),
            ))
        } else {
            None
        };
        let (mut pos_t, mut rot_t) = (None, None);
        if key_format == "AKF_VariableKeyLerp" {
            if tkeys > 1 {
                pos_t = Some(key_times(stream, toff + tkeys * 12, tkeys, frames));
            }
            if rkeys > 1 {
                rot_t = Some(key_times(stream, roff + rkeys * stride, rkeys, frames));
            }
        }
        let track = Track {
            pos,
            pos_t,
            rot,
            rot_t,
            scale: None,
            scale_t: None,
        };
        let mut track = track;
        if per_track >= 6
            && (scale_bone == Some(bone.as_str())
                || sequence.starts_with("Bs07_")
                || sequence.starts_with("Pl02setSP_"))
        {
            let at = offsets[per_track * t + 4] as usize;
            let count = offsets[per_track * t + 5] as usize;
            if count > 0 {
                if !matches!(name_value(&props, "ScaleCompressionFormat").as_deref(), None | Some("ACF_None")) ||
                    at.checked_add(count * 12).is_none_or(|end| end > stream.len()) {
                    return Err(format!("{sequence}: invalid scale track"));
                }
                track.scale = Some((0..count).map(|key| [0,1,2].map(|axis| f32_at(stream, at + key * 12 + axis * 4))).collect());
                if count > 1 && key_format == "AKF_VariableKeyLerp" {
                    track.scale_t = Some(key_times(stream, at + count * 12, count, frames));
                }
            }
        }
        match tracks.iter_mut().find(|(name, _)| name == bone) {
            Some(slot) => slot.1 = track,
            None => tracks.push((bone.clone(), track)),
        }
    }
    let length = props.number("SequenceLength").unwrap_or(0.0);
    Ok((length, frames, tracks))
}

/// A SkeletalMesh's native Origin then RotOrigin (USkeletalMeshComponent applies them before the component).
fn native_transform(pkg: &Package, mesh: i32) -> Result<Mat4, String> {
    let (_, native) = pkg.read_object(mesh)?;
    let count_at = native + 28;
    let int = |at: usize| -> Result<i32, String> {
        Ok(i32::from_le_bytes(pkg.data.get(at..at + 4).ok_or("truncated mesh origin")?.try_into().unwrap()))
    };
    let materials = int(count_at)?;
    if !(0..=256).contains(&materials) {
        return Err("invalid skeletal mesh material count".into());
    }
    let at = count_at + 4 + materials as usize * 4;
    let origin: Vec<f64> = (0..3).map(|k| int(at + k * 4).map(|v| f32::from_bits(v as u32) as f64)).collect::<Result<_, _>>()?;
    let rotation: Vec<f64> = (0..3).map(|k| int(at + 12 + k * 4).map(f64::from)).collect::<Result<_, _>>()?;
    let r = rotation_matrix(&rotation);
    let mut m = [[0.0; 4]; 4];
    for i in 0..3 {
        m[i][..3].copy_from_slice(&r[i]);
        m[3][i] = (0..3).map(|k| origin[k] * r[k][i]).sum();
    }
    m[3][3] = 1.0;
    Ok(m)
}

/// MN9m mirror table (AnimNodeMirror, Options.mirror): the body mesh's SkelMirrorTable as (source, mirror axis, flip
/// axis, 0) per exported bone. Bones beyond the body skeleton (attachments, extra hand meshes) are separate components
/// in the game that follow their parent bone: source 255. The axes are the declared ones (Engine defaults AXIS_X /
/// AXIS_Z) unless the bind pose shows this export's mesh space turned against them (conjugated binds).
fn mirror_chunk(pkg: &Package, body: i32, bind: &[Mat4], body_bones: usize) -> Result<Vec<u8>, String> {
    let props = pkg.read_object(body)?.0;
    let axis = |name: Option<String>, default: u8| -> Result<u8, String> {
        match name.as_deref() {
            None | Some("AXIS_NONE") => Ok(default),
            Some("AXIS_X") => Ok(0),
            Some("AXIS_Y") => Ok(1),
            Some("AXIS_Z") => Ok(2),
            Some(other) => Err(format!("unknown mirror axis {other}")),
        }
    };
    let table = array(pkg, &props, "SkelMirrorTable");
    if table.len() != body_bones || bind.len() < body_bones {
        return Err("skeletal mesh without a usable SkelMirrorTable".into());
    }
    let mut sources = Vec::new();
    for entry in &table {
        let source = entry.number("SourceIndex").unwrap_or(0.0) as usize;
        if source >= body_bones || name_value(entry, "BoneFlipAxis").is_some_and(|a| a != "AXIS_NONE") {
            return Err("unsupported mirror table entry".into());
        }
        sources.push(source);
    }
    // Mirroring the bind pose of a symmetric skeleton gives the bind pose back: flip row f, mirror column m.
    let error = |mirror: usize, flip: usize| -> f64 {
        let mut total = 0.0;
        for (bone, &source) in sources.iter().enumerate() {
            for row in 0..4 {
                for col in 0..3 {
                    let sign = if row == flip { -1.0 } else { 1.0 } * if col == mirror { -1.0 } else { 1.0 };
                    let weight = if row == 3 { 0.1 } else { 1.0 };
                    total += weight * (bind[bone][row][col] - sign * bind[source][row][col]).abs();
                }
            }
        }
        total
    };
    let declared = (axis(name_value(&props, "SkelMirrorAxis"), 0)?, axis(name_value(&props, "SkelMirrorFlipAxis"), 2)?);
    let mut best = declared;
    for mirror in 0..3u8 {
        for flip in 0..3u8 {
            if error(mirror as usize, flip as usize) < error(best.0 as usize, best.1 as usize) * 0.5 {
                best = (mirror, flip);
            }
        }
    }
    let mut out = Vec::new();
    out.extend_from_slice(b"MN9m");
    out.extend_from_slice(&1u32.to_le_bytes());
    out.extend_from_slice(&(bind.len() as u32).to_le_bytes());
    for bone in 0..bind.len() {
        let source = sources.get(bone).map_or(255, |&s| s as u8);
        out.extend_from_slice(&[source, best.0, best.1, 0]);
    }
    Ok(out)
}

/// Optional MN9s scale tracks (Brandish, the Prison supports), indexed in the exported clip and bone order.
pub fn append_bs07_scales(pkg: &Package, body: i32, set: i32, out: &mut Vec<u8>) -> Result<(), String> {
    let mesh = SkeletalMesh::read(pkg, body)?;
    let props = pkg.read_object(set)?.0;
    let raw = props.raw("TrackBoneNames").ok_or("missing bone names")?;
    let count = super::exporter::int_at(raw, 0) as usize;
    let names: Vec<_> = (0..count).map(|i| pkg.fname(u64::from_le_bytes(raw[4+i*8..12+i*8].try_into().unwrap()))).collect();
    let mut sequences = Vec::new();
    for id in int_array(props.raw("Sequences").ok_or("missing sequences")?) {
        sequences.push((name_value(&pkg.read_object(id)?.0, "SequenceName").unwrap_or_default(), id));
    }
    sequences.sort_by(|a,b| a.0.cmp(&b.0));
    let mut records = Vec::new();
    for (clip, (_, id)) in sequences.iter().enumerate() {
        let (_, frames, tracks) = decode_sequence(pkg, *id, &names, None)?;
        for (name, track) in tracks {
            let Some(keys) = track.scale else {
                continue;
            };
            if keys.iter().flatten().all(|v| (*v - 1.0).abs() < 0.00001) {
                continue;
            }
            let bone = mesh
                .bones
                .iter()
                .position(|b| b.name == name)
                .ok_or("scale bone missing")?;
            records.push(scale_record(
                clip,
                bone,
                frames,
                &keys,
                track.scale_t.as_ref(),
            ));
        }
    }
    append_scales(out, records);
    Ok(())
}

type ScaleRecord = (u32, u32, u32, Vec<f32>);

fn scale_record(
    clip: usize,
    bone: usize,
    frames: usize,
    keys: &[[f32; 3]],
    times: Option<&Vec<f64>>,
) -> ScaleRecord {
    let values = (0..frames)
        .flat_map(|f| sample_pos(keys, times, frames, f).map(|v| v as f32))
        .collect();
    (clip as u32, bone as u32, frames as u32, values)
}

fn append_scales(out: &mut Vec<u8>, records: Vec<ScaleRecord>) {
    out.extend_from_slice(b"MN9s");
    out.extend_from_slice(&1u32.to_le_bytes());
    out.extend_from_slice(&(records.len() as u32).to_le_bytes());
    for (clip, bone, frames, values) in records {
        for value in [clip, bone, frames] { out.extend_from_slice(&value.to_le_bytes()); }
        for value in values { out.extend_from_slice(&value.to_le_bytes()); }
    }
}

/// np.interp (fused slope step on arm64).
fn interp(x: f64, xp: &[f64], fp: &[f64]) -> f64 {
    if x < xp[0] {
        return fp[0];
    }
    if x >= xp[xp.len() - 1] {
        return fp[fp.len() - 1];
    }
    let j = xp.partition_point(|&v| v <= x) - 1;
    let slope = (fp[j + 1] - fp[j]) / (xp[j + 1] - xp[j]);
    slope.mul_add(x - xp[j], fp[j])
}

/// (key index, blend, numpy-scalar position): explicit key times give a strong float64 position.
fn key_position(n: usize, times: Option<&Vec<f64>>, frames: usize, f: usize) -> (usize, f64, bool) {
    let (pos, strong) = match times {
        None => (
            f as f64 / (frames.saturating_sub(1)).max(1) as f64 * (n - 1) as f64,
            false,
        ),
        Some(times) => {
            let index: Vec<f64> = (0..n).map(|k| k as f64).collect();
            (interp(f as f64, times, &index), true)
        }
    };
    let i = pos.floor().clamp(0.0, (n - 2) as f64) as usize;
    (i, pos - i as f64, strong)
}

fn sdot(a: [f32; 4], b: [f32; 4]) -> f32 {
    (a[0] * b[0] + a[2] * b[2]) + (a[1] * b[1] + a[3] * b[3])
}

fn ddot(a: [f64; 4], b: [f64; 4]) -> f64 {
    (a[0] * b[0] + a[2] * b[2]) + (a[1] * b[1] + a[3] * b[3])
}

fn normalize64(v: [f64; 4]) -> [f64; 4] {
    let n = ddot(v, v).sqrt();
    v.map(|c| c / n)
}

fn sample_rot(rot: &Rot, times: Option<&Vec<f64>>, frames: usize, f: usize) -> [f64; 4] {
    match rot {
        Rot::Single(keys) => {
            if keys.len() == 1 {
                return keys[0].map(|v| v as f64);
            }
            let (i, a, strong) = key_position(keys.len(), times, frames, f);
            let k0 = keys[i];
            let mut k1 = keys[i + 1];
            if sdot(k0, k1) < 0.0 {
                k1 = k1.map(|v| -v);
            }
            if strong {
                let v: [f64; 4] =
                    std::array::from_fn(|c| k0[c] as f64 * (1.0 - a) + k1[c] as f64 * a);
                normalize64(v)
            } else {
                let (wa, wb) = ((1.0 - a) as f32, a as f32);
                let v: [f32; 4] = std::array::from_fn(|c| k0[c] * wa + k1[c] * wb);
                let n = sdot(v, v).sqrt();
                v.map(|c| (c / n) as f64)
            }
        }
        Rot::Double(keys) => {
            if keys.len() == 1 {
                return keys[0];
            }
            let (i, a, _) = key_position(keys.len(), times, frames, f);
            let k0 = keys[i];
            let mut k1 = keys[i + 1];
            if ddot(k0, k1) < 0.0 {
                k1 = k1.map(|v| -v);
            }
            normalize64(std::array::from_fn(|c| k0[c] * (1.0 - a) + k1[c] * a))
        }
    }
}

fn sample_pos(keys: &[[f32; 3]], times: Option<&Vec<f64>>, frames: usize, f: usize) -> [f64; 3] {
    if keys.len() == 1 {
        return keys[0].map(|v| v as f64);
    }
    let (i, a, strong) = key_position(keys.len(), times, frames, f);
    let (k0, k1) = (keys[i], keys[i + 1]);
    if strong {
        std::array::from_fn(|c| k0[c] as f64 * (1.0 - a) + k1[c] as f64 * a)
    } else {
        let (wa, wb) = ((1.0 - a) as f32, a as f32);
        std::array::from_fn(|c| (k0[c] * wa + k1[c] * wb) as f64)
    }
}

pub struct Clip {
    pub name: String,
    pub frames: usize,
    pub rate: f64,
    pub data: Vec<f32>,
}

#[allow(clippy::too_many_arguments)]
fn decode_clip(
    sequence: &Sequence,
    names: &[String],
    rq: &[[f64; 4]],
    rp: &[[f64; 3]],
    name: &str,
    conjugate: bool,
    root_only: Option<usize>,
) -> Clip {
    let &(length, frames, ref tracks) = sequence;
    let rate = if frames > 1 {
        (frames - 1) as f64 / length
    } else {
        30.0
    };
    let mut data = Vec::with_capacity(frames * names.len() * 7);
    for f in 0..frames {
        let mut q = rq.to_vec();
        let mut p = rp.to_vec();
        for (bone, track) in tracks {
            let Some(b) = names.iter().position(|n| n == bone) else {
                continue;
            };
            if let Some(rot) = &track.rot {
                let mut v = sample_rot(rot, track.rot_t.as_ref(), frames, f);
                let flip = match root_only {
                    Some(root) => b != root && b != 0 && conjugate,
                    None => b != 0 && conjugate,
                };
                if flip {
                    v[3] = -v[3];
                }
                q[b] = v;
            }
            if let Some(pos) = &track.pos {
                p[b] = sample_pos(pos, track.pos_t.as_ref(), frames, f);
            }
        }
        for b in 0..names.len() {
            data.extend(q[b].iter().map(|&v| v as f32));
            data.extend(p[b].iter().map(|&v| v as f32));
        }
    }
    Clip {
        name: name.to_owned(),
        frames,
        rate,
        data,
    }
}

/// RGBA8 with mips (at most diffuse_max wide); colour and alpha resample separately.
pub fn rgba_texture(
    ex: &mut Exporter,
    key: &str,
    w: usize,
    h: usize,
    rgba: &[u8],
    min_alpha: u8,
) -> i32 {
    rgba_texture_with_mult(ex, key, w, h, rgba, min_alpha, None)
}

fn rgba_texture_with_mult(
    ex: &mut Exporter,
    key: &str,
    w: usize,
    h: usize,
    rgba: &[u8],
    min_alpha: u8,
    linear_mult: Option<[f64; 3]>,
) -> i32 {
    let split = |w: usize, h: usize, rgba: &[u8]| {
        let rgb = Image {
            width: w,
            height: h,
            channels: 3,
            data: rgba
                .chunks_exact(4)
                .flat_map(|p| [p[0], p[1], p[2]])
                .collect(),
        };
        let alpha = Image {
            width: w,
            height: h,
            channels: 1,
            data: rgba.chunks_exact(4).map(|p| p[3]).collect(),
        };
        (rgb, alpha)
    };
    let resize = |rgb: &Image, alpha: &Image, size: (usize, usize), filter: Filter| {
        let c = rgb.resize(size.0, size.1, filter);
        let a = alpha.resize(size.0, size.1, filter);
        let data = c
            .data
            .chunks_exact(3)
            .zip(&a.data)
            .flat_map(|(p, &v)| [p[0], p[1], p[2], v.max(min_alpha)])
            .collect();
        Image::from_rgba(size.0, size.1, data)
    };
    let (rgb, alpha) = split(w, h, rgba);
    let scale = 1.max(w.max(h) / ex.diffuse_max as usize);
    let mut img = resize(
        &rgb,
        &alpha,
        ((w / scale).max(8), (h / scale).max(8)),
        Filter::Lanczos,
    );
    let size = (img.width, img.height);
    let mut levels = Vec::new();
    let mut count = 0;
    loop {
        levels.extend_from_slice(&img.data);
        count += 1;
        if img.width.min(img.height) <= 8 {
            break;
        }
        let (rgb, alpha) = split(img.width, img.height, &img.data);
        img = resize(&rgb, &alpha, (img.width / 2, img.height / 2), Filter::Box);
    }
    if let Some(mult) = linear_mult {
        // The character shaders work in a square decode / square-root encode approximation.
        // Tint each finished mip so neither the alpha nor the resampling inputs change.
        let encoded = mult.map(f64::sqrt);
        for p in levels.chunks_exact_mut(4) {
            for k in 0..3 {
                p[k] = (f64::from(p[k]) * encoded[k]).round_ties_even() as u8;
            }
        }
    }
    ex.add_texture(key, FMT_RGBA8, size.0 as u32, size.1 as u32, levels, count)
}

fn multiplied_texture_key(key: String, mult: Option<[f64; 3]>) -> String {
    match mult {
        Some(rgb) => format!("{key} Change_eff_Mult {rgb:?}"),
        None => key,
    }
}

/// PlayerBase's colour texture plus the red channel of its mask as alpha.
fn masked_texture(
    ex: &mut Exporter,
    pkg: &Rc<Package>,
    base: i32,
    mask: i32,
    key: &str,
    keep_alpha: bool,
    linear_mult: Option<[f64; 3]>,
) -> Result<i32, String> {
    if let Some(id) = ex.id(key) {
        return Ok(id);
    }
    let (tp, ti) = ex.resolve_some(pkg, base)?;
    let t = ex.texture(&tp, ti)?;
    let nearest = name_value(&t.props, "Filter").as_deref() == Some("TF_Nearest");
    let (w, h, mut rgba) = first_mip_rgba(&t, &tp)?;
    if mask != 0 {
        let (mp, mi) = ex.resolve_some(pkg, mask)?;
        let m = ex.texture(&mp, mi)?;
        let (mw, mh, mrgba) = first_mip_rgba(&m, &mp)?;
        let red = super::exporter::channel(mw, mh, &mrgba, 0).resize(w, h, Filter::Bilinear);
        for (p, &v) in rgba.chunks_exact_mut(4).zip(&red.data) {
            p[3] = v;
        }
    } else if !keep_alpha {
        for p in rgba.chunks_exact_mut(4) {
            p[3] = 255;
        }
    }
    let id = rgba_texture_with_mult(ex, key, w, h, &rgba, 0, linear_mult);
    let record = &mut ex.textures[id as usize];
    if t.name == "Bs06_model.Textures.Base_BOSS06Missile1" {
        preserve_bs06_bomb_band(record);
    } else if t.name == "Pl03_Model.Textures.Base_RayW04"
        && name_value(&t.props, "MipGenSettings").as_deref() == Some("TMGS_NoMipmaps")
    {
        // The narrow stripe on the drill shaft shares the arm atlas; generated mips bleed in its dark edges.
        record.mips = 1;
        record
            .data
            .truncate(record.width as usize * record.height as usize * 4);
    }
    if nearest {
        record.flags |= TEXTURE_NEAREST;
    }
    Ok(id)
}

fn preserve_bs06_bomb_band(texture: &mut TextureRecord) {
    const SIZE: usize = 128;
    if (texture.width, texture.height) != (SIZE as u32, SIZE as u32) || texture.mips < 4 {
        return;
    }
    // The white nose stripe occupies x=27..30 on the top half of this atlas.
    // Keep its painted RGB in one texel where box filtering loses it, without widening the
    // stripe in the larger mips, altering the mask, or leaking the correction into the 8x8 mip.
    const STRIPE_X: usize = 29;
    let (base, mips) = texture.data.split_at_mut(SIZE * SIZE * 4);
    let mut offset = (SIZE / 2).pow(2) * 4; // Skip 64x64, which still resolves the band.
    for size in [32, 16] {
        let step = SIZE / size;
        for row in 0..size / 2 {
            let src = ((row * step + step / 2) * SIZE + STRIPE_X) * 4;
            let dst = offset + (row * size + STRIPE_X / step) * 4;
            mips[dst..dst + 3].copy_from_slice(&base[src..src + 3]);
        }
        offset += size * size * 4;
    }
}

#[derive(Clone)]
enum ParamDefault {
    Vector(Vec<f64>),
    Number(f64),
    Missing,
}

impl ParamDefault {
    fn number(&self) -> Option<f64> {
        match self {
            ParamDefault::Number(v) => Some(*v),
            _ => None,
        }
    }
}

/// {name: DefaultValue} of a base material's vector and scalar parameter expressions.
fn parameter_defaults(pkg: &Package, index: i32) -> Result<Dict<ParamDefault>, String> {
    let (props, _) = pkg.read_object(index)?;
    let mut out = Dict::default();
    let Some(raw) = props.raw("Expressions") else {
        return Ok(out);
    };
    for ei in int_array(raw) {
        if ei > 0
            && matches!(
                pkg.class_of(pkg.export(ei)),
                "MaterialExpressionVectorParameter" | "MaterialExpressionScalarParameter"
            )
        {
            let pr = pkg.read_object(ei)?.0;
            let value = match pr.get("DefaultValue") {
                Some(Value::Fixed(_, v)) => ParamDefault::Vector(v.clone()),
                Some(Value::Float(v)) => ParamDefault::Number(*v as f64),
                Some(Value::Int(v)) => ParamDefault::Number(*v as f64),
                _ => ParamDefault::Missing,
            };
            out.set(&name_value(&pr, "ParameterName").unwrap_or_default(), value);
        }
    }
    Ok(out)
}

fn scalar_values(mc: &MaterialChain, links: &[super::exporter::ChainLink]) -> Vec<(String, f64)> {
    let _ = mc;
    links
        .iter()
        .flat_map(|link| array(&link.package, &link.props, "ScalarParameterValues"))
        .filter_map(|el| {
            Some((
                name_value(&el, "ParameterName")?,
                el.number("ParameterValue")?,
            ))
        })
        .collect()
}

fn linspace(start: f64, stop: f64, n: usize) -> Vec<f32> {
    let step = (stop - start) / (n - 1) as f64;
    (0..n)
        .map(|i| {
            if i == n - 1 {
                stop as f32
            } else {
                (i as f64 * step + start) as f32
            }
        })
        .collect()
}

fn round4(v: f32) -> f32 {
    (v * 10000.0).round_ties_even() / 10000.0
}

/// (LUT texture, rim colour) for PlayerBase/Base's cel shading, or (-1, None).
fn shade_lut(
    ex: &mut Exporter,
    mc: &MaterialChain,
    sun: Option<&Sun>,
    ignore_photon: bool,
) -> Result<(i32, Option<[f64; 3]>), String> {
    let base = mc.base();
    let base_name = mc.base_name().to_owned();
    let Some(sun) = sun else {
        return Ok((-1, None));
    };
    let petal = base_name == "Bs13B_LeafPanel" && mc.textures.contains("Tex_Move_mask");
    if !petal && !TOON_BASES.contains(&base_name.as_str()) {
        return Ok((-1, None));
    }
    let mut scalars: Dict<f64> = Dict::default();
    for (name, value) in scalar_values(mc, &mc.chain) {
        scalars.setdefault(&name, value);
    }
    if scalars.get("Change_Photon").copied().unwrap_or(0.0) != 0.0 && !ignore_photon {
        return Ok((-1, None));
    }
    let textures = ex.material_textures(&base.package, base.index)?;
    let Some(Some(ramp_ref)) = textures.get("Shadow").cloned() else {
        return Ok((-1, None));
    };
    let d = parameter_defaults(&base.package, base.index)?;
    let param = |k: &str, fallback: &[f64]| -> Vec<f64> {
        if let Some(v) = mc.vectors.get(k).filter(|v| !v.is_empty()) {
            return v.clone();
        }
        match d.get(k) {
            Some(ParamDefault::Vector(v)) if !v.is_empty() => v.clone(),
            Some(ParamDefault::Number(n)) if *n != 0.0 => vec![*n],
            _ => fallback.to_vec(),
        }
    };
    let dim: [f32; 3] = std::array::from_fn(|k| param("Sdw_Dim", &[0.0, 0.87, 1.0])[k] as f32);
    let dark: [f32; 3] = std::array::from_fn(|k| param("Sdw_dark", &[0.0, 0.019, 1.0])[k] as f32);
    let scalar = |k: &str, fallback: f64| {
        scalars
            .get(k)
            .copied()
            .unwrap_or_else(|| d.get(k).and_then(ParamDefault::number).unwrap_or(fallback))
    };
    let rim_power = if base_name == "Ph_Base" || base_name == "Ship" {
        scalar("Rim_Power", 1.0)
    } else {
        1.0
    };
    let rim_color = param("Rim_color", &[1.0, 1.0, 1.0]);
    let rim: [f64; 3] = std::array::from_fn(|k| rim_color[k] * rim_power);
    let rim_size = scalar("Rim_Size", 20.0);
    let rim_exp = scalar("Rim_Exp", 0.25);
    // Bs13B_LeafPanel's emissive: lerp(Sp_Base * diffuse, diffuse / 8 + rim, emissive_rate).
    let rate = scalar("emissive_rate", 1.0);
    let petal_glow = SELF_GLOW as f64 * rate + scalar("Sp_Base", 3.0) * (1.0 - rate);
    let petal_rim = rim_size * scalar("Rim_Power", 0.1);
    let key = format!(
        "{}shade {:?} {:?} {} {} {:?} {}",
        if petal {
            format!("petal {petal_glow} {petal_rim} {rate} ")
        } else {
            String::new()
        },
        dim.map(round4),
        dark.map(round4),
        super::exporter::py_round(rim_size, 3),
        super::exporter::py_round(rim_exp, 3),
        sun.rgb,
        sun.brightness,
    );
    if let Some(id) = ex.id(&key) {
        return Ok((id, Some(rim)));
    }
    let t = ex.texture(&ramp_ref.0, ramp_ref.1)?;
    let (w, h, rgba) = first_mip_rgba(&t, &ramp_ref.0)?;
    let row = &rgba[(h / 2) * w * 4..(h / 2 + 1) * w * 4];
    let ramp: Vec<[f32; 4]> = row
        .chunks_exact(4)
        .map(|p| [p[0], p[1], p[2], p[3]].map(|v| v as f32 / 255.0))
        .collect();
    let ndl = linspace(-1.0, 1.0, SHADE_W);
    let ndv = linspace(0.0, 1.0, SHADE_H);
    let cel = |d: f32| -> [f64; 3] {
        let x = (d.clamp(0.0, 1.0) * w as f32 - 0.5).clamp(0.0, (w - 1) as f32);
        let i0 = x.floor() as usize;
        let i1 = (i0 + 1).min(w - 1);
        let f = x as f64 - i0 as f64;
        let t: [f64; 4] = std::array::from_fn(|k| {
            0.5 + 0.5 * (ramp[i0][k] as f64 * (1.0 - f) + ramp[i1][k] as f64 * f)
        });
        std::array::from_fn(|k| {
            (t[k] * t[k] + dim[k] as f64).clamp(0.0, 1.0)
                * (t[3] * t[3] + dark[k] as f64).clamp(0.0, 1.0)
        })
    };
    let ambient = AMBIENT.map(|a| a + SELF_GLOW);
    let cels: Vec<[f64; 3]> = ndl.iter().map(|&d| cel(d)).collect();
    let mut diffuse_row = Vec::with_capacity(SHADE_W * 3);
    for (u, c) in cels.iter().enumerate() {
        let lit = ndl[u].clamp(0.0, 1.0) as f64;
        for k in 0..3 {
            let sun_term = c[k] * lit * sun.rgb[k] as f64 * sun.brightness;
            let fill = if petal {
                c[k] * AMBIENT[k] as f64 + petal_glow
            } else {
                c[k] * ambient[k] as f64
            };
            let diffuse = ((fill + sun_term) / 2.0).clamp(0.0, 1.0);
            diffuse_row.push((diffuse * 255.0 + 0.5) as u8);
        }
    }
    let exponent = if petal { petal_rim } else { rim_size * 0.18 } as f32;
    let mut img = Vec::with_capacity(SHADE_W * SHADE_H * 4);
    for &v in &ndv {
        let rim_f = (1.0f32 - v).powf(exponent) as f64;
        for (u, c) in cels.iter().enumerate() {
            let mean = (c[0] + c[1] + c[2]) / 3.0;
            let shaded = if petal { rate } else { mean.powf(rim_exp) };
            let alpha = (rim_f * shaded).clamp(0.0, 1.0);
            img.extend_from_slice(&diffuse_row[u * 3..u * 3 + 3]);
            img.push((alpha * 255.0 + 0.5) as u8);
        }
    }
    let id = ex.add_texture(&key, FMT_RGBA8, SHADE_W as u32, SHADE_H as u32, img, 1);
    Ok((id, Some(rim)))
}

pub(super) fn ambient_cel_shade(ex: &mut Exporter, mc: &MaterialChain) -> Result<[f64; 3], String> {
    let ambient = Sun {
        rgb: [0.0; 3],
        brightness: 0.0,
        to_light: [0.0; 3],
        guid: None,
    };
    let (id, _) = shade_lut(ex, mc, Some(&ambient), true)?;
    let lut = ex.textures.get(id as usize).ok_or("cel shade LUT missing")?;
    let i = (lut.width as usize / 2) * 4;
    Ok(std::array::from_fn(|k| 2.0 * f64::from(lut.data[i + k]) / 255.0))
}

type SectionLook = (i32, i32, u32, i32, Option<[f64; 3]>, [f32; 5]);

fn zk50_material_texture(
    ex: &mut Exporter,
    mc: &MaterialChain,
    parameter: &str,
) -> Result<(usize, usize, Vec<u8>), String> {
    let (pkg, reference) = mc
        .textures
        .get(parameter)
        .ok_or_else(|| format!("Zk50 BG has no {parameter}"))?;
    let (pkg, index) = ex.resolve_some(pkg, *reference)?;
    first_mip_rgba(&ex.texture(&pkg, index)?, &pkg)
}

// The BG Zk50 uses Base alpha for coverage and Base_mask alpha for photon emission. Store the
// latter separately (in the unused dash slot) so filtering one does not change the other.
fn zk50_photon_mask(ex: &mut Exporter, mc: &MaterialChain) -> Result<i32, String> {
    let key = "Zk50 BG photon mask";
    if let Some(id) = ex.id(key) {
        return Ok(id);
    }
    let (w, h, mut rgba) = zk50_material_texture(ex, mc, "Base_mask")?;
    for p in rgba.chunks_exact_mut(4) {
        p[..3].fill(0);
    }
    Ok(rgba_texture(ex, key, w, h, &rgba, 0))
}

/// ph_Glass: translucent, photon glow, wrapped-diffuse LUT with a Fresnel rim.
fn glass_material(
    ex: &mut Exporter,
    mc: &MaterialChain,
    sun: &Sun,
    name: &str,
) -> Result<SectionLook, String> {
    let base = mc.base();
    let mut scalars = parameter_defaults(&base.package, base.index)?;
    let instances: Vec<_> = mc.chain[..mc.chain.len() - 1].iter().rev().cloned_links();
    for (k, v) in scalar_values(mc, &instances) {
        scalars.set(&k, ParamDefault::Number(v));
    }
    let s = |k: &str, d: f64| scalars.get(k).and_then(ParamDefault::number).unwrap_or(d);
    let zk50_bg = name == "Zk50_Glass1_BG";
    let key = format!("char {name} glass");
    let texture = if let Some(id) = ex.id(&key) {
        id
    } else {
        let (tp, ti) = mc.textures.get("Base").cloned().unwrap();
        let (tp, ti) = ex.resolve_some(&tp, ti)?;
        let t = ex.texture(&tp, ti)?;
        let (w, h, mut rgba) = first_mip_rgba(&t, &tp)?;
        let alfa = s("alfa", 1.0);
        for p in rgba.chunks_exact_mut(4) {
            let opacity = (p[3] as f64 / 255.0 * alfa).clamp(0.0, 1.0);
            p[3] =
                ((if zk50_bg { opacity } else { opacity.sqrt() }) * 255.0).round_ties_even() as u8;
        }
        rgba_texture(ex, &key, w, h, &rgba, 0)
    };
    let mut mask_a = 0.0;
    if !zk50_bg {
        if let Some((mp, mi)) = mc.textures.get("Base_mask").cloned() {
            let (mp, mi) = ex.resolve_some(&mp, mi)?;
            let m = ex.texture(&mp, mi)?;
            let (_, _, mrgba) = first_mip_rgba(&m, &mp)?;
            let sum: f64 = mrgba.chunks_exact(4).map(|p| p[3] as f64).sum();
            mask_a = sum / (mrgba.len() / 4) as f64 / 255.0;
        }
    }
    let photon = mc
        .vectors
        .get("ph_color")
        .cloned()
        .unwrap_or(vec![0.0, 0.0, 0.0]);
    let flash =
        ((s("Ph_Max", 0.7) - s("Ph_Min", 0.2)) * 0.5 + s("Ph_Min", 0.2)) * s("Flash_Power", 0.5);
    let dash = s("MAP_Dash", 1.0);
    let glow: [f32; 3] = std::array::from_fn(|k| {
        np_pow32(photon[k] as f32, dash)
            * s("Ph_power", 10.0) as f32
            * s("Change_Ph_Dark", 1.0) as f32
            * flash as f32
            * (1.0 - mask_a) as f32
    });
    let depth =
        (s("Ph_Max", 0.7) - s("Ph_Min", 0.2)) / (s("Ph_Max", 0.7) + s("Ph_Min", 0.2)).max(1e-6);
    let (rim_size, rim_exp) = (s("Rim_Size", 20.0), s("Rim_Exp", 0.25));
    let lut_key = format!(
        "glass-shade {} {}",
        super::exporter::py_round(rim_size, 3),
        super::exporter::py_round(rim_exp, 3)
    );
    let shade = if let Some(id) = ex.id(&lut_key) {
        id
    } else {
        let ndl = linspace(-1.0, 1.0, SHADE_W);
        let ndv = linspace(0.0, 1.0, SHADE_H);
        let ambient = AMBIENT.map(|a| a + SELF_GLOW);
        let brightness = sun.brightness as f32;
        let wraps: Vec<f32> = ndl
            .iter()
            .map(|&d| (d * 0.5 + 0.5).clamp(0.0, 1.0))
            .collect();
        let mut row = Vec::with_capacity(SHADE_W * 3);
        for (u, &wrap) in wraps.iter().enumerate() {
            let lit = ndl[u].clamp(0.0, 1.0);
            for (k, &amb) in ambient.iter().enumerate() {
                let sun_term = wrap * lit * sun.rgb[k] * brightness;
                let diffuse = ((wrap * amb + sun_term) / 2.0).clamp(0.0, 1.0);
                row.push((diffuse * 255.0 + 0.5) as u8);
            }
        }
        let exponent = (rim_size * 0.18) as f32;
        let rim_exp32 = rim_exp as f32;
        let mut img = Vec::with_capacity(SHADE_W * SHADE_H * 4);
        for &v in &ndv {
            let rim_f = (1.0f32 - v).powf(exponent);
            for (u, &wrap) in wraps.iter().enumerate() {
                let alpha = (rim_f * wrap.powf(rim_exp32)).clamp(0.0, 1.0);
                img.extend_from_slice(&row[u * 3..u * 3 + 3]);
                img.push((alpha * 255.0 + 0.5) as u8);
            }
        }
        ex.add_texture(&lut_key, FMT_RGBA8, SHADE_W as u32, SHADE_H as u32, img, 1)
    };
    let rim_color = mc
        .vectors
        .get("Rim_color")
        .cloned()
        .unwrap_or(vec![1.0, 1.0, 1.0]);
    let (aux, flags, rim_power) = if zk50_bg {
        // Change_Photon=3 selects Base/Base_mask and keeps the rim in the colour, not the opacity.
        (
            zk50_photon_mask(ex, mc)?,
            FLAG_ALPHA | CHAR_PHOTON_MASK,
            s("Rim_Power", 0.1),
        )
    } else {
        (texture, FLAG_ALPHA, 1.0)
    };
    Ok((
        texture,
        aux,
        flags,
        shade,
        Some(std::array::from_fn(|k| rim_color[k] * rim_power)),
        [
            glow[0],
            glow[1],
            glow[2],
            s("Flash_Speed", 0.5) as f32,
            depth as f32,
        ],
    ))
}

trait ClonedLinks {
    fn cloned_links(self) -> Vec<super::exporter::ChainLink>;
}

impl<'a, I: Iterator<Item = &'a super::exporter::ChainLink>> ClonedLinks for I {
    fn cloned_links(self) -> Vec<super::exporter::ChainLink> {
        self.map(|link| super::exporter::ChainLink {
            package: link.package.clone(),
            index: link.index,
            props: link.props.clone(),
        })
        .collect()
    }
}

const DOOR_MATERIALS: [&str; 4] = [
    "Gm38_Model.Materials.M_MN_Door00",
    "Gm38_Model.Materials.M_MN_Door01",
    "Gm38_Model.Materials.M_MN_Door02",
    "Gm38_Model.Materials.M_MN_DoorScrew00",
];

/// Lightmap/texture sRGB to linear (export_level.srgb_decode) in float32.
fn srgb_decode32(x: f32) -> f32 {
    if x <= 0.04045 {
        x / 12.92
    } else {
        ((x + 0.055) / 1.055).powf(2.4)
    }
}

/// Gm38's static door textures: approximate indoor ambient plus the original paint and emission.
fn door_texture(ex: &mut Exporter, mc: &MaterialChain) -> Result<i32, String> {
    let base = mc.base();
    let name = mc.base_name().to_owned();
    let defaults = parameter_defaults(&base.package, base.index)?;
    let mut gain = defaults
        .get("EmmisiveColor")
        .and_then(ParamDefault::number)
        .unwrap_or(0.0);
    for link in mc.chain.iter().rev() {
        for el in array(&link.package, &link.props, "ScalarParameterValues") {
            if name_value(&el, "ParameterName").as_deref() == Some("EmmisiveColor") {
                gain = el.number("ParameterValue").unwrap_or(0.0);
            }
        }
    }
    let color = match (mc.vectors.get("Color"), defaults.get("Color")) {
        (Some(v), _) => v.clone(),
        (None, Some(ParamDefault::Vector(v))) => v.clone(),
        _ => vec![1.0, 1.0, 1.0],
    };
    let key = format!(
        "door-surface {} {} {gain:?} {:?}",
        base.package.name(),
        base.index,
        &color[..3]
    );
    if let Some(id) = ex.id(&key) {
        return Ok(id);
    }
    let textures = ex.material_textures(&base.package, base.index)?;
    let source_name = name.replacen("M_MN_", "T_MN_", 1);
    let Some(Some((sp, si))) = textures.get(&source_name).cloned() else {
        return Err(format!("{name}: no {source_name}"));
    };
    let t = ex.texture(&sp, si)?;
    let (w, h, mut rgba) = first_mip_rgba(&t, &sp)?;
    let mut linear: Vec<[f32; 3]> = rgba
        .chunks_exact(4)
        .map(|p| [0, 1, 2].map(|k| srgb_decode32(p[k] as f32 / 255.0)))
        .collect();
    if name == "M_MN_Door00" {
        let Some(Some((pp, pi))) = textures.get("T_MN_Door00_Mask").cloned() else {
            return Err("M_MN_Door00: no T_MN_Door00_Mask".into());
        };
        let paint = ex.texture(&pp, pi)?;
        let (pw, ph, prgba) = first_mip_rgba(&paint, &pp)?;
        let mask = super::exporter::channel(pw, ph, &prgba, 0).resize(w, h, Filter::Bilinear);
        let color32 = [color[0] as f32, color[1] as f32, color[2] as f32];
        for (l, &m) in linear.iter_mut().zip(&mask.data) {
            let m = m as f32 / 255.0;
            for k in 0..3 {
                l[k] = l[k] * (1.0 - m) + color32[k] * m;
            }
        }
    }
    let ambient = [0.20f32, 0.24, 0.38];
    let gain32 = gain as f32;
    for (p, l) in rgba.chunks_exact_mut(4).zip(&linear) {
        let mask = p[3] as f32 / 255.0;
        for k in 0..3 {
            let mut shaded = l[k] * ambient[k];
            if name == "M_MN_Door02" {
                shaded += mask * (gain32 - 0.1 * l[k]);
            }
            let display = if shaded <= 0.0031308 {
                shaded * 12.92
            } else {
                1.055 * shaded.max(0.0).powf((1.0 / 2.4) as f32) - 0.055
            };
            p[k] = (display.clamp(0.0, 1.0) * 255.0).round_ties_even() as u8;
        }
        p[3] = 255;
    }
    Ok(rgba_texture(ex, &key, w, h, &rgba, 0))
}

/// The Ray and Trinity Xel no-mip samplers. Decode sRGB per texel before the port's linear filtering; alpha is linear.
fn linear_xel_texture(ex: &mut Exporter, reference: &Ref) -> Result<i32, String> {
    let (pkg, index) = ex.resolve_some(&reference.0, reference.1)?;
    let key = format!("Xel linear {}", pkg.full_path(index));
    if let Some(id) = ex.id(&key) {
        return Ok(id);
    }
    let texture = ex.texture(&pkg, index)?;
    let (width, height, mut rgba) = first_mip_rgba(&texture, &pkg)?;
    if !matches!(
        pkg.read_object(index)?.0.get("SRGB"),
        Some(Value::Bool(false))
    ) {
        for p in rgba.chunks_exact_mut(4) {
            for v in &mut p[..3] {
                *v = (srgb_decode32(*v as f32 / 255.0) * 255.0).round() as u8;
            }
        }
    }
    Ok(ex.add_texture(&key, FMT_RGBA8, width as u32, height as u32, rgba, 1))
}

struct TrinityLook {
    kind: u32,
    maps: [i32; 7],
    alpha: f32,
}

const TRINITY_WURM_SPHERE: u32 = 4;
const TRINITY_FOOT_INNER: u32 = 5;
const TRINITY_FOOT_OUTER: u32 = 6;
const TRINITY_PETAL: u32 = 7;
const LEAF_PANEL_BASE: &str = "Model_Materials.Materials.Bs13B_LeafPanel";

// The foot shader has ten reads but only seven texture slots. Four independent
// scrolling noise inputs use only red; pack them in linear space before filtering.
fn foot_noise(ex: &mut Exporter, refs: [&Ref; 4]) -> Result<i32, String> {
    use super::exporter::sample_wrap;
    let key = format!("Trinity foot noise {:?}", refs.map(|(pkg, i)| pkg.full_path(*i)));
    if let Some(id) = ex.id(&key) {
        return Ok(id);
    }
    let mut inputs = Vec::new();
    for (pkg, i) in refs {
        let (pkg, i) = ex.resolve_some(pkg, *i)?;
        let decode = !matches!(pkg.read_object(i)?.0.get("SRGB"), Some(Value::Bool(false)));
        inputs.push(ex.linear_texels(&pkg, i, decode, Some(1024))?.ok_or("unsupported foot noise format")?);
    }
    let w = inputs.iter().map(|t| t.0).max().unwrap();
    let h = inputs.iter().map(|t| t.1).max().unwrap();
    let mut data = Vec::with_capacity(4 * w * h);
    for y in 0..h {
        for x in 0..w {
            let u = (x as f32 + 0.5) / w as f32;
            let v = (y as f32 + 0.5) / h as f32;
            for input in &inputs {
                data.push((sample_wrap(input, u, v)[0] * 255.0).round() as u8);
            }
        }
    }
    Ok(ex.add_texture(&key, FMT_RGBA8, w as u32, h as u32, data, 1))
}
const WURM_SPHERE_BASE: &str = "Model_Materials.Materials.Bs13B_sphere";
// PSampler0..5 of the retail GPU-skin base pass (af7f918e18468b46aa408c7df5f46b07).
const WURM_SPHERE_MAPS: [&str; 6] = [
    "Bs13B_test02",
    "Bs13B_noize4",
    "Bs13B_noize3",
    "Bs13B_grademap1",
    "Bs13_noise3",
    "Bs13B_noize5",
];

fn wurm_sphere_noise(ex: &mut Exporter, reference: &Ref) -> Result<i32, String> {
    const FMT_L8: u32 = 10;
    let (pkg, index) = ex.resolve_some(&reference.0, reference.1)?;
    let key = format!("Wurm sphere linear red {}", pkg.full_path(index));
    if let Some(id) = ex.id(&key) {
        return Ok(id);
    }
    let texture = ex.texture(&pkg, index)?;
    let (w, h, rgba) = first_mip_rgba(&texture, &pkg)?;
    let srgb = !matches!(texture.props.get("SRGB"), Some(Value::Bool(false)));
    let red = rgba
        .chunks_exact(4)
        .map(|p| {
            if srgb {
                (srgb_decode32(p[0] as f32 / 255.0) * 255.0).round() as u8
            } else {
                p[0]
            }
        })
        .collect();
    Ok(ex.add_texture(&key, FMT_L8, w as u32, h as u32, red, 1))
}

fn wurm_sphere_look(ex: &mut Exporter, mc: &MaterialChain) -> Result<TrinityLook, String> {
    let base = mc.base();
    let textures = ex.material_textures(&base.package, base.index)?;
    let mut maps = [-1; 7];
    for (slot, name) in WURM_SPHERE_MAPS.into_iter().enumerate() {
        let reference = textures
            .get(name)
            .and_then(Option::as_ref)
            .ok_or_else(|| format!("Bs13B_sphere without {name}"))?;
        let id = if matches!(slot, 1 | 2) {
            wurm_sphere_noise(ex, reference)? // This shader reads only R from these pans.
        } else {
            linear_xel_texture(ex, reference)?
        };
        if slot == 3 {
            ex.textures[id as usize].flags |= 8; // LEVEL_TEXTURE_CLAMP: grade lookup, not a tiled map.
        }
        maps[slot] = id;
    }
    // Retail has six samplers. Keep the seventh MN9T index valid without another texture or fetch.
    maps[6] = maps[0];
    let alpha = scalar_values(mc, &mc.chain)
        .into_iter()
        .find(|(k, _)| k == "Alpha")
        .map(|(_, v)| v)
        .or(parameter_defaults(&base.package, base.index)?
            .get("Alpha")
            .and_then(ParamDefault::number))
        .unwrap_or(1.0) as f32;
    Ok(TrinityLook {
        kind: TRINITY_WURM_SPHERE,
        maps,
        alpha,
    })
}

/// Bs13C_bud / Bs13B_bud (retail GPU-skin base pass 8443685ee9c7fb4ab8be9a217947f047). The caller fills maps 0 and 5
/// with the ordinary diffuse and toon LUT. The model only stores UV0: alpha is the opening mask's U per UV0.x, fitted to
/// the retail UV1.x * 0.5 (exact on Trinity's flower, within 0.1 on the Wurm's), and the glow pattern's UV2 is dropped.
fn petal_look(
    ex: &mut Exporter,
    mc: &MaterialChain,
    geometry: &SectionGeometry<'_>,
) -> Result<TrinityLook, String> {
    let base = mc.base();
    let fixed = ex.material_textures(&base.package, base.index)?;
    let mut maps = [0; 7];
    for (slot, parameter, default) in [
        (1, "Tex_Move_mask", ""),
        (2, "Tex_GlowNoize", "Bs13_noise7"),
        (3, "Tex_GlowPtn", ""),
        (4, "", "Bs13B_panel_leaf_noize"),
    ] {
        let reference = mc
            .textures
            .get(parameter)
            .or_else(|| fixed.get(default).and_then(Option::as_ref))
            .ok_or_else(|| format!("Trinity petals without {parameter}{default}"))?;
        let id = linear_xel_texture(ex, reference)?;
        let (pkg, index) = ex.resolve_some(&reference.0, reference.1)?;
        let nearest =
            name_value(&pkg.read_object(index)?.0, "Filter").as_deref() == Some("TF_Nearest");
        let flags = &mut ex.textures[id as usize].flags;
        if slot == 1 {
            *flags |= 8; // LEVEL_TEXTURE_CLAMP
        }
        if nearest {
            *flags |= TEXTURE_NEAREST;
        }
        maps[slot] = id;
    }
    let (mut cross, mut square) = (0.0, 0.0);
    for &i in geometry.indices {
        let u = f64::from(geometry.uvs[i as usize][0]);
        cross += u * f64::from(geometry.uvs1[i as usize][0]);
        square += u * u;
    }
    if square == 0.0 {
        return Err("Trinity petals without texture coordinates".into());
    }
    Ok(TrinityLook {
        kind: TRINITY_PETAL,
        maps,
        alpha: (0.5 * cross / square) as f32,
    })
}

// Trinity's mask channels are independent scalar inputs, not an RGBA cutout texture.
fn trinity_look(
    ex: &mut Exporter,
    pkg: &Rc<Package>,
    reference: i32,
    geometry: &SectionGeometry<'_>,
) -> Result<Option<TrinityLook>, String> {
    let (pkg, index) = ex.resolve_some(pkg, reference)?;
    let path = pkg.full_path(index);
    if !path.starts_with("Bs13") && path != WURM_SPHERE_BASE {
        return Ok(None);
    }
    let mc = ex.material_chain(&pkg, index)?;
    let base = mc.base();
    let eye = match base.package.full_path(base.index).as_str() {
        "Model_Materials.Materials.BS13_eye_00" => true,
        "Model_Materials.Materials.BS13_body_00" => false,
        WURM_SPHERE_BASE => return wurm_sphere_look(ex, &mc).map(Some),
        LEAF_PANEL_BASE if mc.textures.contains("Tex_Move_mask") => {
            return petal_look(ex, &mc, geometry).map(Some)
        }
        _ => return Ok(None),
    };
    let defaults = ex.material_textures(&base.package, base.index)?;
    let mut texture = |parameter, fallback: &str| -> Result<i32, String> {
        let reference = mc
            .textures
            .get(parameter)
            .or_else(|| defaults.get(fallback).and_then(Option::as_ref))
            .ok_or_else(|| format!("{}: missing {fallback}", pkg.full_path(index)))?;
        let id = linear_xel_texture(ex, reference)?;
        let (tp, ti) = ex.resolve_some(&reference.0, reference.1)?;
        let props = tp.read_object(ti)?.0;
        if name_value(&props, "AddressX").as_deref() == Some("TA_Clamp")
            && name_value(&props, "AddressY").as_deref() == Some("TA_Clamp")
        {
            ex.textures[id as usize].flags |= 8; // LEVEL_TEXTURE_CLAMP
        }
        Ok(id)
    };
    let mut maps = [-1; 7];
    let kind = if eye {
        maps[0] = texture("MaterialExpressionTextureSampleParameter2D_0", "Bs13A_eye0")?;
        let noise = texture("", "Bs13_noise6")?;
        maps[1..4].fill(noise);
        maps[4] = texture(
            "MaterialExpressionTextureSampleParameter2D_5",
            "Bs13_grademap3",
        )?;
        2
    } else if matches!(path.as_str(), "Bs13B_model.Materials.BS13A_xel_inside" | "Bs13B_model.Materials.BS13B_xel1") {
        maps[0] = texture("Main_mask_tex", "BS13_bodymask_0")?;
        maps[2] = texture("", "Bs13_noise8")?;
        maps[3] = texture("noize_sub", "Bs13_noise4")?;
        maps[4] = texture("Main_grade_tex", "Bs13_grademap1")?;
        maps[5] = texture("sub_mask_tex", "BS13B_bodymask_0")?;
        maps[6] = texture("Sub_grade_tex", "Bs13B_grademap3")?;
        let fixed = |name| defaults.get(name).and_then(Option::as_ref)
            .ok_or_else(|| format!("{path}: missing {name}"));
        maps[1] = foot_noise(ex, [
            mc.textures.get("noize_ptn_0").unwrap_or(fixed("Bs13_noise1")?),
            mc.textures.get("noize_ptn_1").unwrap_or(fixed("Bs13_noise2")?),
            fixed("Bs13_noise1")?,
            fixed("Bs13_noise3")?,
        ])?;
        if path.ends_with("_inside") { TRINITY_FOOT_INNER } else { TRINITY_FOOT_OUTER }
    } else {
        for (i, (name, fallback)) in [
            ("Main_mask_tex", "BS13_bodymask_0"),
            ("noize_ptn_0", "Bs13_noise1"),
            ("noize_ptn_1", "Bs13_noise2"),
            ("noize_sub", "Bs13_noise4"),
            ("Main_grade_tex", "Bs13_grademap1"),
            ("sub_mask_tex", "BS13B_bodymask_0"),
            ("Sub_grade_tex", "Bs13B_grademap3"),
        ]
        .into_iter()
        .enumerate()
        {
            maps[i] = texture(name, fallback)?;
        }
        match pkg.object_name(index) {
            "BS13A_xel1_noRim" => 3,
            _ => 1,
        }
    };
    let name = if eye { "Alpha" } else { "alfa" };
    let alpha = scalar_values(&mc, &mc.chain)
        .into_iter()
        .find(|(k, _)| k == name)
        .map(|(_, v)| v)
        .or(parameter_defaults(&base.package, base.index)?
            .get(name)
            .and_then(ParamDefault::number))
        .unwrap_or(1.0) as f32;
    Ok(Some(TrinityLook { kind, maps, alpha }))
}

// Shift the retail clip point to the character shader's 0.5 without binarizing the mask before mip generation.
fn wurm_cutout_alpha(opacity: f64, clip: f64) -> u8 {
    ((opacity + (0.5 - clip)).clamp(0.0, 1.0) * 255.0).round() as u8
}

struct SectionGeometry<'a> {
    uvs: &'a [[f32; 2]],
    uvs1: &'a [[f32; 2]],
    normals: &'a [[f32; 3]],
    indices: &'a [u32],
}

fn wurm_sphere_view(geometry: &SectionGeometry<'_>, w: usize, h: usize) -> Vec<f64> {
    // The Wurm moves in the YZ plane and keeps its model X on the gameplay camera's side axis
    // (bs13_worm_model). Bake the rest-pose normals into the sphere's single UV tile, folding X
    // so the same texture works for both facings.
    let mut view = vec![0.0; w * h];
    let edge = |a: [f64; 2], b: [f64; 2], p: [f64; 2]| {
        (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
    };
    for tri in geometry.indices.chunks_exact(3) {
        let vertices = [tri[0] as usize, tri[1] as usize, tri[2] as usize];
        let [a, b, c] = vertices.map(|i| {
            let [u, v] = geometry.uvs[i];
            [f64::from(u) * w as f64, f64::from(v) * h as f64]
        });
        let area = edge(a, b, c);
        if area == 0.0 {
            continue;
        }
        let bounds = |axis: usize, size: usize| {
            let lo = a[axis].min(b[axis]).min(c[axis]);
            let hi = a[axis].max(b[axis]).max(c[axis]);
            ((lo - 0.5).ceil() as usize)..(((hi - 0.5).floor() + 1.0) as usize).min(size)
        };
        for y in bounds(1, h) {
            for x in bounds(0, w) {
                let p = [x as f64 + 0.5, y as f64 + 0.5];
                let weights = [edge(b, c, p), edge(c, a, p), edge(a, b, p)].map(|e| e / area);
                if weights.iter().any(|&v| v < 0.0) {
                    continue;
                }
                let n = [0, 1, 2].map(|k| {
                    (0..3)
                        .map(|i| weights[i] * f64::from(geometry.normals[vertices[i]][k]))
                        .sum::<f64>()
                });
                let length = n.iter().map(|x| x * x).sum::<f64>().sqrt();
                if length > 0.0 {
                    let ndv = (n[0].abs() / length).min(1.0);
                    view[y * w + x] = (1.0 - (1.0 - ndv).powi(3)).powi(10);
                }
            }
        }
    }
    view
}

fn wurm_sphere_texture(
    ex: &Exporter,
    textures: &Dict<Option<Ref>>,
    clip: f64,
    geometry: &SectionGeometry<'_>,
) -> Result<(usize, usize, Vec<u8>), String> {
    use super::exporter::{sample_wrap, Texels};

    let load = |name| -> Result<Texels, String> {
        let (pkg, index) = textures
            .get(name)
            .and_then(Option::as_ref)
            .ok_or_else(|| format!("Bs13B_sphere without {name}"))?;
        let texture = ex.texture(pkg, *index)?;
        let (w, h, rgba) = first_mip_rgba(&texture, pkg)?;
        let srgb = !matches!(texture.props.get("SRGB"), Some(Value::Bool(false)));
        let pixels = rgba
            .chunks_exact(4)
            .map(|p| {
                std::array::from_fn(|k| {
                    let c = p[k] as f32 / 255.0;
                    if srgb && k < 3 {
                        srgb_decode32(c)
                    } else {
                        c
                    }
                })
            })
            .collect();
        Ok((w, h, pixels))
    };
    let [mask, noise_a, noise_b, grade, detail_a, detail_b] = WURM_SPHERE_MAPS.map(load);
    let (mask, noise_a, noise_b, grade, detail_a, detail_b) =
        (mask?, noise_a?, noise_b?, grade?, detail_a?, detail_b?);
    let w = noise_a.0.max(noise_b.0);
    let h = noise_a.1.max(noise_b.1);
    let clamp_grade = |u: f64, size: usize| {
        let edge = 0.5 / size as f64;
        u.clamp(edge, 1.0 - edge) as f32
    };
    let view = wurm_sphere_view(geometry, w, h);
    let mut rgba = Vec::with_capacity(w * h * 4);
    // Freeze the retail panners at time zero; animated pose/view and weakening aren't part of this bake.
    for y in 0..h {
        for x in 0..w {
            let u = (x as f32 + 0.5) / w as f32;
            let v = (y as f32 + 0.5) / h as f32;
            let facing = view[y * w + x];
            let [r, g, b, _] = sample_wrap(&mask, u, v);
            let noise = sample_wrap(&noise_a, u, v)[0] + sample_wrap(&noise_b, u, v)[0];
            let shade = sample_wrap(
                &grade,
                clamp_grade(facing * (noise * r + g) * r, grade.0),
                clamp_grade(r, grade.1),
            );
            let a = sample_wrap(&detail_a, u, v);
            let d = sample_wrap(&detail_b, u, v);
            for k in 0..3 {
                let c = (shade[k] + r * [1.0, 0.05, 0.1][k] * a[k] * d[k]).clamp(0.0, 1.0);
                let srgb = if c <= 0.0031308 {
                    c * 12.92
                } else {
                    1.055 * c.powf(1.0 / 2.4) - 0.055
                };
                rgba.push((srgb * 255.0).round() as u8);
            }
            rgba.push(wurm_cutout_alpha(b + facing * (g + noise), clip));
        }
    }
    Ok((w, h, rgba))
}

fn section_material(
    ex: &mut Exporter,
    pkg: &Rc<Package>,
    reference: i32,
    options: &Options,
    sun: Option<&Sun>,
    change_eff_mult: bool,
    geometry: Option<&SectionGeometry<'_>>,
) -> Result<SectionLook, String> {
    let (hp, hi) = ex.resolve_some(pkg, reference)?;
    let mc = ex.material_chain(&hp, hi)?;
    let base = mc.base();
    let base_path = base.package.full_path(base.index);
    let linear_mult = if change_eff_mult {
        let path = hp.full_path(hi);
        let mult = mc
            .vectors
            .get("Change_eff_Mult")
            .and_then(|v| v.get(..3))
            .filter(|rgb| rgb.iter().all(|c| (0.0..=1.0).contains(c)))
            .ok_or_else(|| format!("{path}: missing or invalid Change_eff_Mult"))?;
        let supported = match mc.base_name() {
            "Eye" => true,
            "Base" | "Ph_Base" => options.photon.is_some() && mc.textures.contains("Base_mask"),
            _ => false,
        };
        if !supported
            || name_value(&base.props, "BlendMode").as_deref() == Some("BLEND_Translucent")
        {
            return Err(format!("{path}: unsupported Change_eff_Mult material"));
        }
        Some([mult[0], mult[1], mult[2]])
    } else {
        None
    };
    // Only the playable Ray export opts in. Bs20 uses dash as an alternate material texture, not a noise sampler.
    let xel_material = match (base_path.as_str(), hp.object_name(hi)) {
        ("Pl03_Model.Materials.RayEff1", "Pl03_Eff1") => Some(("Pl03_Eff1", false)),
        ("Pl03_Model.Materials.RayMant2", "Pl03_Muff1") => Some(("Pl03_Muff1", true)),
        _ => None,
    };
    if let Some((material, cape)) = xel_material.filter(|&(material, _)| {
        options
            .material_flags
            .iter()
            .any(|&(name, flags)| name == material && flags & (1 << 20) != 0)
    }) {
        let source = |path| -> Result<Ref, String> {
            let index = base
                .package
                .lookup(path)
                .ok_or_else(|| format!("{material}: missing {path}"))?;
            Ok((base.package.clone(), index))
        };
        let noise = source("Pl03_Model.Textures.Base_RayNoise")?;
        let muff = mc
            .textures
            .get("MaterialExpressionTextureSampleParameter2D_0")
            .cloned()
            .map_or_else(|| source("Pl03_Model.Textures.Base_RayMuff1"), Ok)?;
        let grade = mc
            .textures
            .get("MaterialExpressionTextureSampleParameter2D_5")
            .cloned()
            .map_or_else(
                || {
                    if cape {
                        source("Pl03_Model.Textures.Base_Raygrademap1")
                    } else {
                        Err("Pl03_Eff1: missing grade map override".into())
                    }
                },
                Ok,
            )?;
        let grade = linear_xel_texture(ex, &grade)?;
        let noise = linear_xel_texture(ex, &noise)?;
        let muff = linear_xel_texture(ex, &muff)?;
        // The negative shade and unused rim field carry the third sampler and cape UV scale without a format bump.
        return Ok((
            grade,
            noise,
            FLAG_MASKED | FLAG_TWO_SIDED,
            -2 - muff,
            cape.then_some([-1.0, 0.0, 0.0]),
            NO_GLOW,
        ));
    }
    if base_path == "Gm52_Model.Materials.M_GM52_Model" {
        let key = "Gm52 Factory display";
        let diffuse = if let Some(id) = ex.id(key) {
            id
        } else {
            let pkg = &base.package;
            let index = pkg.lookup("Gm52_Model.Materials.T_GM52_Model")
                .ok_or("Gm52 display has no image texture")?;
            let texture = ex.texture(pkg, index)?;
            let (width, height, mut pixels) = first_mip_rgba(&texture, pkg)?;
            // The cooked material frames the middle of the square image with a rounded cyan edge.
            let top = height * 104 / 512;
            let bottom = height * 408 / 512;
            let pixels = &mut pixels[top * width * 4..bottom * width * 4];
            let height = bottom - top;
            let scan_index = pkg.lookup("Call_Monitor00.Materials.T_Call_Monitor00_E")
                .ok_or("Gm52 display has no scanline texture")?;
            let scan = ex.texture(pkg, scan_index)?;
            let (sw, sh, scan) = first_mip_rgba(&scan, pkg)?;
            for (i, pixel) in pixels.chunks_exact_mut(4).enumerate() {
                let (x, y) = (i % width, i / width);
                let dx = x.min(width - 1 - x) as f32 * 512.0 / width as f32;
                let dy = y.min(height - 1 - y) as f32 * 304.0 / height as f32;
                let edge = (16.0 - dx).max(0.0).hypot((16.0 - dy).max(0.0));
                if edge >= 16.0 {
                    pixel[3] = 0;
                } else if dx < 3.0 || dy < 3.0 || edge >= 13.0 {
                    pixel.copy_from_slice(&[21, 183, 226, 218]);
                } else {
                    let scan_alpha = scan[((y * sh / height) * sw + x * sw / width) * 4];
                    for (channel, teal) in [24, 163, 199].into_iter().enumerate() {
                        pixel[channel] = ((3 * u16::from(pixel[channel]) + teal) / 4) as u8;
                    }
                    pixel[3] = 224 + scan_alpha / 12;
                }
            }
            rgba_texture(ex, key, width, height, pixels, 0)
        };
        return Ok((diffuse, diffuse, FLAG_ALPHA, -1, None, NO_GLOW));
    }
    if base_path == "Gm29_Model.Materials.M_Mn_DriftHangTwinBoard00" {
        let key = "Gm29 twin cyan display";
        let diffuse = if let Some(id) = ex.id(key) {
            id
        } else {
            let textures = ex.material_textures(&base.package, base.index)?;
            let (texture_package, texture_index) = textures.0.iter()
                .find_map(|(_, value)| value.as_ref())
                .ok_or("twin hook display has no arrow texture")?;
            let texture = ex.texture(texture_package, *texture_index)?;
            let (mut width, mut height, mut pixels) = first_mip_rgba(&texture, texture_package)?;
            for pixel in pixels.chunks_exact_mut(4) {
                let arrow = pixel[0].max(pixel[1]).max(pixel[2]) as f32 / 255.0;
                for (channel, background) in [0.0, 160.0, 180.0].into_iter().enumerate() {
                    let marking = if channel == 0 { 220.0 } else { 255.0 };
                    pixel[channel] = (background + arrow * (marking - background)).round() as u8;
                }
                pixel[3] = 128;
            }
            let first = rgba_texture(ex, key, width, height, &pixels, 128);
            for turn in 1..4 {
                let mut rotated = vec![0; pixels.len()];
                for row in 0..height {
                    for column in 0..width {
                        let source = (row * width + column) * 4;
                        let target = (column * height + height - 1 - row) * 4;
                        rotated[target..target + 4].copy_from_slice(&pixels[source..source + 4]);
                    }
                }
                std::mem::swap(&mut width, &mut height);
                pixels = rotated;
                let id = rgba_texture(ex, &format!("{key} turn {turn}"), width, height, &pixels, 128);
                if id != first + turn {
                    return Err("twin hook direction textures are not consecutive".into());
                }
            }
            first
        };
        let shade = ex.color_texture(&[1.0; 3], 1.0);
        return Ok((diffuse, diffuse, 1 << 23, shade, Some([0.0; 3]), [0.0, 0.15, 0.2, 0.0, 0.0]));
    }
    if DOOR_MATERIALS.contains(&base_path.as_str()) {
        let diffuse = door_texture(ex, &mc)?;
        return Ok((diffuse, diffuse, 0, -1, None, NO_GLOW));
    }
    // Seismic's Gm49 pillars' lamp glows (translucent, compiled shaders): emissive (1, 1, 0), opacity = texture red
    // * .4 (_03, the lamps) / * .1 (_02, the light cones under them).
    let glow = match base_path.as_str() {
        "Gm49_Model.Materials.M_Mine_Machine00_03" => Some(0.4f32),
        "Gm49_Model.Materials.M_Mine_Machine00_02" => Some(0.1),
        _ => None,
    };
    if let Some(strength) = glow {
        let key = format!("Gm49 glow {strength}");
        let diffuse = if let Some(id) = ex.id(&key) {
            id
        } else {
            let textures = ex.material_textures(&base.package, base.index)?;
            let (texture_package, texture_index) = textures.0.iter()
                .find_map(|(_, value)| value.as_ref())
                .ok_or("Gm49 glow has no texture")?;
            let texture = ex.texture(texture_package, *texture_index)?;
            let (width, height, mut pixels) = first_mip_rgba(&texture, texture_package)?;
            for pixel in pixels.chunks_exact_mut(4) {
                let opacity = (pixel[0] as f32 * strength).round() as u8;
                pixel.copy_from_slice(&[255, 255, 0, opacity]);
            }
            rgba_texture(ex, &key, width, height, &pixels, 0)
        };
        return Ok((diffuse, diffuse, FLAG_ALPHA, -1, None, NO_GLOW));
    }
    // The Factory towers' unlit monitor: bake the normal cyan and, for Bs19, the red change_Moni damage state.
    if base_path == "Bs12_BG.Materials.M_Bs12_Model_E" {
        let key = "Bs12 monitor";
        let damage_key = "Bs19 monitor damage";
        let has_damage = options.material_flags.iter().any(|(name, flags)| {
            *name == "M_Bs12_Monitor" && flags & CHAR_MONITOR_DAMAGE != 0
        });
        if ex.id(key).is_none() || (has_damage && ex.id(damage_key).is_none()) {
            let textures = ex.material_textures(&base.package, base.index)?;
            let (tp, ti) = textures.get("T_Bs12_Model_E00").cloned().flatten().ok_or("Bs12 monitor has no E00")?;
            let texture = ex.texture(&tp, ti)?;
            let (width, height, mut pixels) = first_mip_rgba(&texture, &tp)?;
            if has_damage && ex.id(damage_key).is_none() {
                let alarm: Vec<_> = pixels.chunks_exact(4).flat_map(|p| {
                    let glow = p[3] as f32 / 255.0;
                    [(45.0 + glow * 210.0) as u8, 0, (12.0 + glow * 53.0) as u8, 255]
                }).collect();
                rgba_texture(ex, damage_key, width, height, &alarm, 255);
            }
            let lin = |v: u8| (v as f32 / 255.0).powf(2.2);
            for pixel in pixels.chunks_exact_mut(4) {
                let a = pixel[3] as f32 / 255.0;
                let c = [0.0, lin(pixel[1]) * 2.0 + a * 0.2, lin(pixel[2]) + a * 0.1];
                for k in 0..3 {
                    pixel[k] = (c[k].clamp(0.0, 1.0).powf(1.0 / 2.2) * 255.0).round() as u8;
                }
                pixel[3] = 255;
            }
            if ex.id(key).is_none() {
                rgba_texture(ex, key, width, height, &pixels, 255);
            }
        }
        let diffuse = ex.id(key).ok_or("Bs12 monitor texture missing")?;
        let alternate = if has_damage { ex.id(damage_key).ok_or("Bs19 damage monitor texture missing")? } else { diffuse };
        return Ok((diffuse, alternate, if has_damage { CHAR_MONITOR_DAMAGE } else { 0 }, -1, None, NO_GLOW));
    }
    // Model_Materials Fire (Zk11's mouth; unlit, compiled shader): emissive = Base * lerp(Base, 2, Base.a) * (two
    // panned noises * .2 + a colour) * a colour, to a power. Port: the noises' and colours' product taken as
    // FIRE_GLOW (fitted to the original's glowing teeth), drawn unlit.
    if base_path == "Model_Materials.Materials.Fire" && mc.textures.contains("Base") {
        let (tp, ti) = mc.textures.get("Base").cloned().unwrap();
        let key = format!("fire {}", tp.full_path(ti));
        let diffuse = if let Some(id) = ex.id(&key) {
            id
        } else {
            let texture = ex.texture(&tp, ti)?;
            let (width, height, mut pixels) = first_mip_rgba(&texture, &tp)?;
            let lin = |v: u8| (v as f32 / 255.0).powf(2.2);
            let mut sum = [0.0f64; 4];
            for pixel in pixels.chunks_exact_mut(4) {
                let a = pixel[3] as f32 / 255.0;
                let mut c = [0.0f32; 3];
                for k in 0..3 {
                    let t = lin(pixel[k]);
                    c[k] = t * (t * (1.0 - a) + 2.0 * a) * FIRE_GLOW[k];
                    sum[k] += (t * (t * (1.0 - a) + 2.0 * a)) as f64;
                }
                sum[3] += a as f64;
                for k in 0..3 {
                    pixel[k] = (c[k].clamp(0.0, 1.0).powf(1.0 / 2.2) * 255.0).round() as u8;
                }
                pixel[3] = 255;
            }
            if std::env::var_os("MN9_DEBUG_FIRE").is_some() {
                let n = (width * height) as f64;
                eprintln!("fire {key}: mean product {:?} alpha {}", &sum[..3].iter().map(|v| v / n).collect::<Vec<_>>(), sum[3] / n);
            }
            rgba_texture(ex, &key, width, height, &pixels, 255)
        };
        return Ok((diffuse, diffuse, 0, -1, None, NO_GLOW));
    }
    // Gm49's body shader uses diffuse * Mult plus _E * Light. Bake both looks unlit with .5 linear room light
    // on the diffuse term, using the base defaults for foreground and the instance overrides for deep.
    if base_path == "Gm49_Model.Materials.M_Mine_Machine00_01" {
        let key = format!("Gm49 body {}", hp.full_path(hi));
        let diffuse = if let Some(id) = ex.id(&key) {
            id
        } else {
            let textures = ex.material_textures(&base.package, base.index)?;
            let find = |suffix: &str| {
                textures
                    .0
                    .iter()
                    .find(|(name, value)| name.ends_with(suffix) && value.is_some())
                    .and_then(|(_, value)| value.clone())
            };
            let (dp, di) = find("Machine00_01").ok_or("Gm49 body has no diffuse")?;
            let texture = ex.texture(&dp, di)?;
            let (width, height, mut pixels) = first_mip_rgba(&texture, &dp)?;
            let (ep, ei) = find("Machine00_01_E").ok_or("Gm49 body has no emissive mask")?;
            let texture = ex.texture(&ep, ei)?;
            let (ew, eh, e) = first_mip_rgba(&texture, &ep)?;
            let lin = |v: u8| (v as f32 / 255.0).powf(2.2);
            // Both inputs use the same UVs, not the same pixel grid (1024² diffuse, 256² mask).
            let emission = [0, 1, 2].map(|k| {
                let plane: Vec<_> = e.chunks_exact(4).map(|p| lin(p[k])).collect();
                crate::image::resize_f32(&plane, ew, eh, width, height, Filter::Bilinear)
            });
            let defaults = parameter_defaults(&base.package, base.index)?;
            let vector = |name, fallback| {
                mc.vectors
                    .get(name)
                    .or_else(|| match defaults.get(name) {
                        Some(ParamDefault::Vector(v)) => Some(v),
                        _ => None,
                    })
                    .filter(|v| v.len() >= 3)
                    .map_or(fallback, |v| [v[0] as f32, v[1] as f32, v[2] as f32])
            };
            let mult = vector("Mult", [1.0; 3]);
            let light = vector("Light", [0.5, 2.0, 0.0]);
            for (i, pixel) in pixels.chunks_exact_mut(4).enumerate() {
                for k in 0..3 {
                    let c = lin(pixel[k]) * mult[k] * 0.5 + emission[k][i] * light[k];
                    pixel[k] = (c.clamp(0.0, 1.0).powf(1.0 / 2.2) * 255.0).round() as u8;
                }
                pixel[3] = 255;
            }
            rgba_texture(ex, &key, width, height, &pixels, 255)
        };
        return Ok((diffuse, diffuse, 0, -1, None, NO_GLOW));
    }
    let wurm_leaf =
        base_path == LEAF_PANEL_BASE && !mc.textures.contains("Base");
    if wurm_leaf || base_path == WURM_SPHERE_BASE {
        let key = format!("Wurm masked {}", hp.full_path(hi));
        let diffuse = if let Some(id) = ex.id(&key) {
            id
        } else {
            let clip = base
                .props
                .number("OpacityMaskClipValue")
                .ok_or_else(|| format!("{base_path} without OpacityMaskClipValue"))?;
            let textures = ex.material_textures(&base.package, base.index)?;
            let (width, height, pixels) = if wurm_leaf {
                let (tp, ti) = textures
                    .get("Bs13B_panel_leaf")
                    .and_then(Option::as_ref)
                    .ok_or("Bs13B_LeafPanel without Bs13B_panel_leaf")?;
                let texture = ex.texture(tp, *ti)?;
                let (width, height, mut pixels) = first_mip_rgba(&texture, tp)?;
                // The separate moving reveal masks use UV1. The port only exports UV0, so
                // keep the feathers revealed and apply the retail cutoff to Base.a alone.
                for pixel in pixels.chunks_exact_mut(4) {
                    pixel[3] = wurm_cutout_alpha(f64::from(pixel[3]) / 255.0, clip);
                }
                (width, height, pixels)
            } else {
                let geometry = geometry.ok_or("Bs13B_sphere requires skeletal section geometry")?;
                wurm_sphere_texture(ex, &textures, clip, geometry)?
            };
            rgba_texture(ex, &key, width, height, &pixels, 0)
        };
        return Ok((diffuse, diffuse, FLAG_MASKED, -1, None, NO_GLOW));
    }
    if base_path == "Model_Materials.Materials.Bit"
        && hp.full_path(hi) == "Pl03_Model.Materials.Pl03_Bit1"
    {
        return ray_bit_material(ex, &mc);
    }
    if !mc.textures.contains("Base") {
        let (mut diffuse, flags) = ex.material(pkg, reference)?;
        if base_path == "Gm31_Model.Materials.M_RaT_A_Handrail00" && diffuse < 0 {
            // untextured: compiled shader's constant diffuse linear (0.285618, 0.333085, 0.357998)
            let key = "Gm31 handrail diffuse";
            diffuse = if let Some(id) = ex.id(key) { id } else {
                let colour = [0.285618f64, 0.333085, 0.357998].map(|c| (c.powf(1.0 / 2.2) * 255.0).round() as u8);
                let pixels: Vec<u8> = (0..64).flat_map(|_| [colour[0], colour[1], colour[2], 255]).collect();
                rgba_texture(ex, key, 8, 8, &pixels, 255)
            };
        }
        if matches!(base_path.as_str(), "Gm31_Model.Materials.M_RaT_A_AirShipBody00" |
            "Gm31_Model.Materials.M_RaT_A_AirShipDeck00" | "Gm31_Model.Materials.M_RaT_A_Handrail00") {
            if let Some(sun) = sun {
                let key = "Gm31 diffuse lighting";
                let shade = if let Some(id) = ex.id(key) { id } else {
                    let mut image = Vec::with_capacity(SHADE_W * SHADE_H * 4);
                    for _ in 0..SHADE_H {
                        for ndl in linspace(-1.0, 1.0, SHADE_W) {
                            for channel in 0..3 {
                                let light = AMBIENT[channel] as f64 + ndl.max(0.0) as f64 *
                                    sun.rgb[channel] as f64 * sun.brightness;
                                // the toon shaders double the LUT (c^2 * l * 2), like shade_lut's diffuse / 2
                                image.push(((light / 2.0).clamp(0.0, 1.0) * 255.0).round() as u8);
                            }
                            image.push(0);
                        }
                    }
                    ex.add_texture(key, FMT_RGBA8, SHADE_W as u32, SHADE_H as u32, image, 1)
                };
                return Ok((diffuse, diffuse, flags, shade, Some([0.0; 3]), NO_GLOW));
            }
        }
        return Ok((diffuse, diffuse, flags, -1, None, NO_GLOW));
    }
    let name = pkg.object_name(reference).to_owned();
    let base_name = mc.base_name().to_owned();
    let opaque = options.opaque || base_name == "Ship";
    let tex = |k: &str| mc.textures.get(k).cloned();
    let get = |k: &str| tex(k).map(|t| t.1).unwrap_or(0);
    if let Some(photon) = &options.photon {
        if mc.textures.contains("Base_mask") {
            if base_name == "Ph_Base" {
                let colour = mc.vectors.get("ph_color").unwrap_or(photon).clone();
                return photon_material(ex, &mc, sun, &colour, &name, linear_mult);
            }
            if base_name == "Base" || base_name == "Glass" {
                return photon_material(ex, &mc, sun, photon, &name, linear_mult);
            }
        }
    }
    if let (false, Some(sun), "ph_Glass") = (options.opaque, sun, base_name.as_str()) {
        return glass_material(ex, &mc, sun, &name);
    }
    // PlayerRetro's compiled shader clips on Base / Dash_Base alpha; its masks only gate the photon glow.
    let retro = base_name == "PlayerRetro";
    let mut mask = if retro { 0 } else { get("Base_mask") };
    if mask != 0 {
        let (mp, mi) = tex("Base_mask").unwrap();
        if ex.texture_looks_like_normal_map(&mp, mi)? {
            mask = 0;
        }
    }
    let base_tex: Ref = tex("Base").unwrap();
    if !opaque
        && !options.toon_translucent
        && name_value(&base.props, "BlendMode").as_deref() == Some("BLEND_Translucent")
    {
        let normal = masked_texture(
            ex,
            &base_tex.0,
            base_tex.1,
            0,
            &format!("char {name} translucent"),
            true,
            None,
        )?;
        return Ok((normal, normal, FLAG_ALPHA, -1, None, NO_GLOW));
    }
    let kind = if opaque { "opaque" } else { "base" };
    let normal = masked_texture(
        ex,
        &base_tex.0,
        base_tex.1,
        if opaque || options.base_alpha {
            0
        } else {
            mask
        },
        &multiplied_texture_key(format!("char {name} {kind}"), linear_mult),
        !opaque,
        linear_mult,
    )?;
    let mut dash = normal;
    if options.dash_look {
        if let Some((dp, dv)) = tex("Dash_Base") {
            dash = masked_texture(
                ex,
                &dp,
                dv,
                if retro { 0 } else { get("Dash_mask") },
                &multiplied_texture_key(format!("char {name} dash"), linear_mult),
                retro,
                linear_mult,
            )?;
        }
    }
    let (shade, rim) = shade_lut(ex, &mc, sun, false)?;
    let flags = if opaque { 0 } else { FLAG_MASKED };
    let eye = if options.photon.is_some() && base_name == "Eye" && options.eye_auto {
        CHAR_EYE
    } else {
        0
    };
    Ok((normal, dash, flags | eye, shade, rim, NO_GLOW))
}

/// numpy `array ** scalar` (fast paths for the exponents numpy special-cases).
fn np_pow32(x: f32, e: f64) -> f32 {
    match e {
        2.0 => x * x,
        1.0 => x,
        0.5 => x.sqrt(),
        0.0 => 1.0,
        -1.0 => 1.0 / x,
        _ => x.powf(e as f32),
    }
}

fn photon_scalars(mc: &MaterialChain) -> Result<Dict<ParamDefault>, String> {
    let base = mc.base();
    let mut scalars = parameter_defaults(&base.package, base.index)?;
    let instances: Vec<_> = mc.chain[..mc.chain.len() - 1].iter().rev().cloned_links();
    for (k, v) in scalar_values(mc, &instances) {
        scalars.set(&k, ParamDefault::Number(v));
    }
    Ok(scalars)
}

fn photon_glow(scalars: &Dict<ParamDefault>, photon: &[f64]) -> [f32; 5] {
    let s = |k: &str, d: f64| scalars.get(k).and_then(ParamDefault::number).unwrap_or(d);
    let min = s("Ph_Min", 0.2);
    let max = s("Ph_Max", 0.7);
    let flash = ((max - min) * 0.5 + min) * s("Flash_Power", 0.5);
    let dash = s("MAP_Dash", 1.0);
    let glow = |k: usize| {
        np_pow32(photon[k] as f32, dash)
            * s("Ph_power", 10.0) as f32
            * s("Change_Ph_Dark", 1.0) as f32
            * flash as f32
    };
    [
        glow(0),
        glow(1),
        glow(2),
        s("Flash_Speed", 0.5) as f32,
        ((max - min) / (max + min).max(1e-6)) as f32,
    ]
}

fn ray_bit_material(ex: &mut Exporter, mc: &MaterialChain) -> Result<SectionLook, String> {
    let (bp, bi) = mc.textures.get("Base").ok_or("Pl03_Bit1: missing Base")?;
    let diffuse = masked_texture(ex, bp, *bi, 0, "Pl03_Bit1 opaque Base", false, None)?;
    let (mp, mi) = mc
        .textures
        .get("Base_mask")
        .ok_or("Pl03_Bit1: missing Base_mask")?;
    let (mp, mi) = ex.resolve_some(mp, *mi)?;
    // Bit adds emission through 1 - Base_mask.a, independent of opaque diffuse coverage.
    let mask = ex.diffuse_texture_keyed(&mp, mi, "Pl03_Bit1 photon mask")?;
    if mask < 0 {
        return Err("Pl03_Bit1: couldn't export Base_mask".into());
    }
    let photon = mc
        .vectors
        .get("ph_color")
        .filter(|v| v.len() >= 3)
        .ok_or("Pl03_Bit1: missing ph_color")?;
    let glow = photon_glow(&photon_scalars(mc)?, photon);
    // Bit has no cel ramp. Select the photon shader with a neutral LUT (it doubles RGB) and no rim.
    let key = "Pl03_Bit1 neutral shade";
    let shade = if let Some(id) = ex.id(key) {
        id
    } else {
        ex.add_texture(key, FMT_RGBA8, 1, 1, vec![128, 128, 128, 0], 1)
    };
    Ok((diffuse, mask, CHAR_PHOTON_MASK, shade, Some([0.0; 3]), glow))
}

/// Enemy 'Base' / 'Glass' / 'Ph_Base' instance lit by its photon colour (MN9EnemyPawn.SetPhoton).
fn photon_material(
    ex: &mut Exporter,
    mc: &MaterialChain,
    sun: Option<&Sun>,
    photon: &[f64],
    name: &str,
    linear_mult: Option<[f64; 3]>,
) -> Result<SectionLook, String> {
    let base = mc.base();
    let base_name = mc.base_name().to_owned();
    let zk50_bg = name == "Zk50_Body1_BG";
    let scalars = photon_scalars(mc)?;
    let glow = photon_glow(&scalars, photon);
    let s = |k: &str, d: f64| scalars.get(k).and_then(ParamDefault::number).unwrap_or(d);
    let translucent = name_value(&base.props, "BlendMode").as_deref() == Some("BLEND_Translucent");
    let kind = if translucent {
        "photon glass"
    } else {
        "photon"
    };
    let key = multiplied_texture_key(format!("char {name} {kind}"), linear_mult);
    let texture = if let Some(id) = ex.id(&key) {
        id
    } else if zk50_bg {
        let (w, h, rgba) = zk50_material_texture(ex, mc, "Base")?;
        rgba_texture_with_mult(ex, &key, w, h, &rgba, 0, linear_mult)
    } else {
        let (tp, ti) = mc.textures.get("Base").cloned().unwrap();
        let (tp, ti) = ex.resolve_some(&tp, ti)?;
        let t = ex.texture(&tp, ti)?;
        let (w, h, mut rgba) = first_mip_rgba(&t, &tp)?;
        let (mp, mi) = mc.textures.get("Base_mask").cloned().unwrap();
        let (mp, mi) = ex.resolve_some(&mp, mi)?;
        let m = ex.texture(&mp, mi)?;
        let (mw, mh, mrgba) = first_mip_rgba(&m, &mp)?;
        let mask: Vec<f32> = super::exporter::channel(mw, mh, &mrgba, 3)
            .resize(w, h, Filter::Bilinear)
            .data
            .iter()
            .map(|&v| v as f32 / 255.0)
            .collect();
        let max_glow = glow[0].max(glow[1]).max(glow[2]);
        if base_name == "Ph_Base" && max_glow > 0.0 {
            let core = [glow[0], glow[1], glow[2]].map(|g| (g / max_glow).sqrt());
            for (p, &ma) in rgba.chunks_exact_mut(4).zip(&mask) {
                for k in 0..3 {
                    let tint = ma + (1.0 - ma) * core[k];
                    p[k] = (p[k] as f32 * tint).round_ties_even() as u8;
                }
            }
        }
        if translucent {
            let alfa = s("alfa", 1.0);
            for (p, &ma) in rgba.chunks_exact_mut(4).zip(&mask) {
                for k in 0..3 {
                    let c = p[k] as f32 / 255.0;
                    let lin = c * c + glow[k] * (1.0 - ma);
                    p[k] = (lin.clamp(0.0, 1.0).sqrt() * 255.0).round_ties_even() as u8;
                }
                p[3] = (p[3] as f64 * alfa).clamp(0.0, 255.0).round_ties_even() as u8;
            }
        } else {
            for (p, &ma) in rgba.chunks_exact_mut(4).zip(&mask) {
                p[3] = (128.0f32 + 127.0 * ma).round_ties_even() as u8;
            }
        }
        rgba_texture_with_mult(
            ex,
            &key,
            w,
            h,
            &rgba,
            if translucent { 0 } else { 128 },
            linear_mult,
        )
    };
    if translucent {
        // The statue's opaque Base uses Glass's lit translucency depth pass in the original.
        // Write depth here so the screen's emissive layer cannot draw through the bust.
        let flags = if name == "Zk32_Head1" { 0 } else { FLAG_ALPHA };
        return Ok((texture, texture, flags, -1, None, NO_GLOW));
    }
    let (shade, mut rim) = shade_lut(ex, mc, sun, true)?;
    if let (Some(mult), Some(rgb)) = (linear_mult, &mut rim) {
        // sqrt(encoded RGB) already supplies mult^(1/4) to the rim term. Leave additive photon alone.
        for k in 0..3 {
            rgb[k] *= mult[k].powf(0.75);
        }
    }
    let (aux, flags) = if zk50_bg {
        (zk50_photon_mask(ex, mc)?, FLAG_MASKED | CHAR_PHOTON_MASK)
    } else {
        (texture, 0)
    };
    Ok((texture, aux, flags, shade, rim, glow))
}

/// [(name, bone, bind-pose mesh-space position)] for the wanted sockets; the mesh's bones start at bone_offset.
fn sockets(
    pkg: &Package,
    mesh_index: i32,
    names: &[&str],
    bind: &[Mat4],
    bone_offset: usize,
    shared_bones: Option<&[String]>,
) -> Result<Vec<(String, usize, [f64; 3])>, String> {
    let bones: Vec<String> = SkeletalMesh::read(pkg, mesh_index)?
        .bones
        .into_iter()
        .map(|b| b.name)
        .collect();
    let mut out = Vec::new();
    for (offset, e) in pkg.exports.iter().enumerate() {
        if e.outer != mesh_index || pkg.class_of(e) != "SkeletalMeshSocket" {
            continue;
        }
        let (props, _) = pkg.read_object(offset as i32 + 1)?;
        let socket = name_value(&props, "SocketName").unwrap_or_default();
        let bone_name = name_value(&props, "BoneName").unwrap_or_default();
        if !names.contains(&socket.as_str()) {
            continue;
        }
        let Some(bone) = bones.iter().position(|b| *b == bone_name) else {
            continue;
        };
        let bone = if let Some(shared) = shared_bones {
            let Some(mapped) = shared.iter().position(|name| *name == bone_name) else { continue; };
            mapped
        } else {
            bone + bone_offset
        };
        let loc = fixed_value(&props, "RelativeLocation").unwrap_or(vec![0.0; 3]);
        let rel = [loc[0], loc[1], loc[2], 1.0];
        let p = vecmat4(rel, &bind[bone]);
        out.push((socket.clone(), bone, [p[0], p[1], p[2]]));
        let aim = format!("{socket}_Aim");
        let up = format!("{socket}_Up");
        if names.contains(&aim.as_str()) || names.contains(&up.as_str()) {
            let rot = fixed_value(&props, "RelativeRotation").unwrap_or(vec![0.0; 3]);
            let unit = 2.0 * std::f64::consts::PI / 65536.0;
            let (pitch, yaw, roll) = (rot[0] * unit, rot[1] * unit, rot[2] * unit);
            let dir = [
                pitch.cos() * yaw.cos(),
                pitch.cos() * yaw.sin(),
                pitch.sin(),
                0.0,
            ];
            let vertical = [
                -(roll.cos() * pitch.sin() * yaw.cos() + roll.sin() * yaw.sin()),
                roll.sin() * yaw.cos() - roll.cos() * pitch.sin() * yaw.sin(),
                roll.cos() * pitch.cos(),
                0.0,
            ];
            for (name, axis) in [(aim, dir), (up, vertical)] {
                if !names.contains(&name.as_str()) { continue; }
                let target: [f64; 4] = std::array::from_fn(|k| rel[k] + axis[k] * 100.0);
                let point = vecmat4(target, &bind[bone]);
                out.push((name, bone, [point[0], point[1], point[2]]));
            }
        }
    }
    Ok(out)
}

fn package_of(ex: &Exporter, main: &Rc<Package>, path: &Path) -> Result<Rc<Package>, String> {
    match path.package {
        Some(name) => ex.res.package(name),
        None => Ok(main.clone()),
    }
}

/// The body bone of an attachment name: "bone@tag" puts a second mesh on the same bone under its own bone names.
fn anchor_bone(attach: &str) -> &str {
    attach.split('@').next().unwrap_or(attach)
}

/// Writes an MN9C file: the meshes share the first mesh's skeleton.
pub fn export_character(
    ex: &mut Exporter,
    pkg: &Rc<Package>,
    body_paths: &[Path],
    animsets: &[(Path, Vec<String>)],
    socket_names: &[&str],
    options: &Options,
) -> Result<Vec<u8>, String> {
    let mut sources = Vec::new();
    let mut all_paths: Vec<&Path> = body_paths.iter().collect();
    all_paths.extend(options.attachments.iter().map(|(p, _)| p));
    let mut attach_bones: Vec<Option<&str>> = vec![None; body_paths.len()];
    attach_bones.extend(options.attachments.iter().map(|(_, b)| Some(b.as_str())));
    for path in &all_paths {
        let p = package_of(ex, pkg, path)?;
        let index = p
            .lookup(&path.path)
            .ok_or_else(|| format!("mesh {} not found", path.path))?;
        sources.push((p, index));
    }
    let meshes: Vec<SkeletalMesh> = sources
        .iter()
        .map(|(p, i)| SkeletalMesh::read(p, *i))
        .collect::<Result<_, _>>()?;
    let body = &meshes[0];
    let mut names: Vec<String> = body.bones.iter().map(|b| b.name.clone()).collect();
    let mut parents: Vec<i32> = body.bones.iter().map(|b| b.parent).collect();
    let (mut rq, mut rp) = ref_pose(body, options.conjugate_bind);
    for (mesh, attach) in meshes[1..].iter().zip(&attach_bones[1..]) {
        if attach.is_some() {
            continue;
        }
        let (rotations, positions) = ref_pose(mesh, options.conjugate_bind);
        for (index, bone) in mesh.bones.iter().enumerate() {
            if names.contains(&bone.name) {
                continue;
            }
            let parent_name = &mesh.bones[bone.parent as usize].name;
            let parent = names.iter().position(|n| n == parent_name).unwrap() as i32;
            names.push(bone.name.clone());
            parents.push(parent);
            rq.push(rotations[index]);
            rp.push(positions[index]);
        }
    }
    let mut attach_offsets: Vec<(&str, usize)> = Vec::new();
    for (number, (mesh, attach)) in meshes.iter().zip(&attach_bones).enumerate() {
        let Some(attach) = attach else { continue };
        if !options
            .attachment_animsets
            .iter()
            .any(|(b, _, _)| b == attach)
        {
            continue;
        }
        let mut anchor = names.iter().position(|n| n == anchor_bone(attach)).unwrap() as i32;
        // A socket offset becomes a fixed bone between the body bone and the attachment's root; a separate actor's
        // own Origin / RotOrigin (attachment_native) sits in it too, as the geometry below has it.
        let socket = options
            .attachment_transforms
            .iter()
            .find(|(b, _)| b == attach)
            .map(|(_, t)| *t);
        let socket = if options.attachment_native {
            let identity = std::array::from_fn(|i| std::array::from_fn(|j| f64::from(i == j)));
            Some(matmul4(&native_transform(&sources[number].0, sources[number].1)?, &socket.unwrap_or(identity)))
        } else {
            socket
        };
        if let Some(t) = socket {
            names.push(format!("{attach}/socket"));
            parents.push(anchor);
            rq.push(matrix_quat(&t));
            rp.push([t[3][0], t[3][1], t[3][2]]);
            anchor = names.len() as i32 - 1;
        }
        let offset = names.len();
        match attach_offsets.iter_mut().find(|(b, _)| b == attach) {
            Some(slot) => slot.1 = offset,
            None => attach_offsets.push((attach, offset)),
        }
        for (index, bone) in mesh.bones.iter().enumerate() {
            names.push(format!("{attach}/{}", bone.name));
            parents.push(if index == 0 {
                anchor
            } else {
                offset as i32 + bone.parent
            });
        }
        let (rotations, positions) = ref_pose(mesh, options.conjugate_bind);
        rq.extend(rotations);
        rp.extend(positions);
    }
    let bind = world_matrices(&parents, &rq, &rp);
    let inv_bind: Vec<Mat4> = bind.iter().map(inv4).collect();
    let light = ex.res.package(options.light_level)?;
    let sun = ex.sun(&light)?;

    struct Section {
        first: usize,
        count: usize,
        look: SectionLook,
        trinity: Option<TrinityLook>,
    }
    let mut sections: Vec<Section> = Vec::new();
    let mut indices: Vec<u32> = Vec::new();
    let (mut pos, mut uv, mut nrm, mut bidx, mut bw) =
        (Vec::new(), Vec::new(), Vec::new(), Vec::new(), Vec::new());
    let mut base = 0usize;
    for (mesh_number, (((path, m), (mesh_pkg, _)), attach)) in all_paths
        .iter()
        .zip(&meshes)
        .zip(&sources)
        .zip(&attach_bones)
        .enumerate()
    {
        let attachment = mesh_number.checked_sub(body_paths.len());
        if let (Some(geometry), None) = (&options.geometry, attach) {
            if !geometry.contains(path) {
                continue;
            }
        }
        let mut weights = m.bone_weight.clone();
        let (mut positions, mut normals, bone_index): Skin = if let Some(attach) = attach {
            let bone = names.iter().position(|n| n == anchor_bone(attach)).unwrap();
            let identity = std::array::from_fn(|i| std::array::from_fn(|j| f64::from(i == j)));
            let transform = attachment
                .and_then(|k| options.attachment_sockets.get(k).copied().flatten())
                .or_else(|| {
                    options
                        .attachment_transforms
                        .iter()
                        .find(|(b, _)| b == attach)
                        .map(|(_, m)| *m)
                })
                .unwrap_or(identity);
            let transform = if options.attachment_native {
                matmul4(&native_transform(mesh_pkg, sources[mesh_number].1)?, &transform)
            } else {
                transform
            };
            let attachment_bind = matmul4(&transform, &bind[bone]);
            let rows = m.positions.len();
            let positions = m
                .positions
                .iter()
                .map(|p| {
                    let v = [p[0] as f64, p[1] as f64, p[2] as f64, 1.0];
                    let out = rows_matmul4(v, &attachment_bind, rows);
                    [out[0] as f32, out[1] as f32, out[2] as f32]
                })
                .collect();
            let normals = m
                .normals
                .iter()
                .map(|n| {
                    std::array::from_fn(|j| {
                        let mut s = 0.0;
                        for k in 0..3 {
                            s = (n[k] as f64).mul_add(attachment_bind[k][j], s);
                        }
                        s as f32
                    })
                })
                .collect();
            let bone_index = match attach_offsets.iter().find(|(b, _)| b == attach) {
                Some(&(_, offset)) => m
                    .bone_index
                    .iter()
                    .map(|b| b.map(|i| (i as usize + offset) as u8))
                    .collect(),
                None => {
                    weights = vec![[255, 0, 0, 0]; m.bone_weight.len()];
                    vec![[bone as u8; 4]; m.bone_index.len()]
                }
            };
            (positions, normals, bone_index)
        } else {
            let remap: Vec<u8> = m
                .bones
                .iter()
                .map(|b| names.iter().position(|n| *n == b.name).unwrap() as u8)
                .collect();
            (
                m.positions.clone(),
                m.normals.clone(),
                m.bone_index
                    .iter()
                    .map(|b| b.map(|i| remap[i as usize]))
                    .collect(),
            )
        };
        if let Some((_, offset)) = options.mesh_translations.iter().find(|(p, _)| p == *path) {
            for p in &mut positions {
                (0..3).for_each(|k| p[k] += offset[k]);
            }
        }
        if let Some((extension, height)) = options.base_extension {
            for (p, n) in positions.iter_mut().zip(&mut normals) {
                if p[2] >= height {
                    continue;
                }
                let t = (p[2] / height).clamp(0.0, 1.0);
                p[2] -= extension * (1.0 - t) * (1.0 - t) * (1.0 + 2.0 * t);
                n[2] /= 1.0 + 6.0 * extension / height * t * (1.0 - t);
                let length = n.iter().map(|x| x * x).sum::<f32>().sqrt();
                if length > 0.0 {
                    *n = n.map(|x| x / length);
                }
            }
        }
        for s in &m.sections {
            let material = s.material as usize;
            let mut material_pkg = mesh_pkg.clone();
            let mut reference = m.materials.get(material).copied().unwrap_or(0);
            let mut change_eff_mult = false;
            if let Some(o) = options
                .mesh_material_overrides
                .iter()
                .find(|(p, i, _)| p == *path && *i == material)
                .map(|(_, _, o)| o)
                .or_else(|| options.material_overrides.iter().find(|(i, _)| *i == material).map(|(_, o)| o))
            {
                match o {
                    Override::Lookup(path) => {
                        reference = pkg
                            .lookup(path)
                            .ok_or_else(|| format!("material {path} not found"))?
                    }
                    Override::Ref(p, r) | Override::ChangeEffMult(p, r) => {
                        material_pkg = p.clone();
                        reference = *r;
                        change_eff_mult = matches!(o, Override::ChangeEffMult(..));
                    }
                }
            }
            let mesh_pkg = &material_pkg;
            if reference != 0
                && options
                    .skip_materials
                    .contains(&mesh_pkg.object_name(reference))
            {
                continue;
            }
            let first = s.first as usize;
            let count = s.tris as usize * 3;
            let geometry = SectionGeometry {
                uvs: &m.uvs,
                uvs1: &m.uvs1,
                normals: &normals,
                indices: &m.indices[first..first + count],
            };
            let mut trinity = if reference != 0 {
                trinity_look(ex, mesh_pkg, reference, &geometry)?
            } else {
                None
            };
            // The Wurm retains a normal masked diffuse for the no-shader path, the petals an opaque one.
            let standard_trinity = trinity
                .as_ref()
                .filter(|t| !matches!(t.kind, TRINITY_WURM_SPHERE | TRINITY_PETAL));
            let mut look = if let Some(t) = standard_trinity {
                let flags = FLAG_MASKED | if t.kind == 2 { FLAG_TWO_SIDED } else { 0 };
                (-1, -1, flags, -1, None, NO_GLOW)
            } else if reference != 0 {
                section_material(
                    ex,
                    mesh_pkg,
                    reference,
                    options,
                    sun.as_ref(),
                    change_eff_mult,
                    Some(&geometry),
                )?
            } else {
                (-1, -1, 0, -1, None, NO_GLOW)
            };
            if let Some(t) = trinity.as_mut().filter(|t| t.kind == TRINITY_PETAL) {
                look.2 &= !FLAG_MASKED;
                if look.0 < 0 || look.3 < 0 {
                    return Err("Trinity petals without diffuse or shading".into());
                }
                (t.maps[0], t.maps[5], t.maps[6]) = (look.0, look.3, look.0);
            }
            if path.path == "Gm29_Model.Mesh.G_MN_DriftHangEvent00" {
                if mesh_pkg.object_name(reference) == "M_Mn_DriftHangTwinEventBoard00_INST" {
                    look.0 = ex.color_texture(&[0.5479934811592102, 1.0, 0.0697270855307579], 1.0);
                    look.1 = ex.color_texture(&[0.15; 3], 1.0);
                }
            }
            look.2 |= options
                .arm_flags
                .iter()
                .find(|(p, _)| p == *path)
                .map(|(_, f)| *f)
                .unwrap_or(0);
            look.2 |= attachment
                .and_then(|k| options.attachment_flags.get(k).copied())
                .unwrap_or(0);
            if reference != 0 {
                let name = mesh_pkg.object_name(reference);
                look.2 |= options.material_flags.iter()
                    .find(|(material, _)| *material == name)
                    .map(|(_, flags)| *flags).unwrap_or(0);
                if let Some((_, alternate)) = options.dash_materials.iter().find(|(material, _)| *material == name) {
                    let alternate_ref = mesh_pkg
                        .lookup(alternate)
                        .ok_or_else(|| format!("material {alternate} not found"))?;
                    look.1 = section_material(
                        ex,
                        &mesh_pkg,
                        alternate_ref,
                        options,
                        sun.as_ref(),
                        false,
                        Some(&geometry),
                    )?
                    .0;
                }
            }
            if reference != 0
                && options
                    .eye_materials
                    .contains(&mesh_pkg.object_name(reference))
            {
                look.2 |= CHAR_EYE;
            }
            sections.push(Section {
                first: indices.len(),
                count,
                look,
                trinity,
            });
            indices.extend(geometry.indices.iter().map(|&i| i + base as u32));
        }
        pos.extend(positions);
        uv.extend(m.uvs.iter().copied());
        nrm.extend(normals);
        bidx.extend(bone_index);
        bw.extend(weights);
        base += m.positions.len();
    }
    for attachment in &options.static_attachments {
        let mesh_pkg = package_of(ex, pkg, &attachment.mesh)?;
        let index = mesh_pkg
            .lookup(&attachment.mesh.path)
            .ok_or_else(|| format!("mesh {} not found", attachment.mesh.path))?;
        let m = crate::ue3::assets::StaticMesh::read(&mesh_pkg, index)?;
        let bone = names
            .iter()
            .position(|n| *n == attachment.bone)
            .ok_or_else(|| format!("bone {} not found", attachment.bone))?;
        let socket_bind = matmul4(&attachment.transform, &bind[bone]);
        for p in &m.positions {
            let v = [p[0] as f64, p[1] as f64, p[2] as f64, 1.0];
            let out = rows_matmul4(v, &socket_bind, m.positions.len());
            pos.push([out[0] as f32, out[1] as f32, out[2] as f32]);
        }
        for n in &m.normals {
            let n = [0, 1, 2].map(|k| n[k] as f64 / 127.5 - 1.0);
            nrm.push(std::array::from_fn(|j| {
                let mut s = 0.0;
                for (k, value) in n.iter().enumerate() {
                    s = value.mul_add(socket_bind[k][j], s);
                }
                s as f32
            }));
        }
        uv.extend(m.uvs.iter().map(|sets| sets[0]));
        bidx.extend(std::iter::repeat_n([bone as u8; 4], m.positions.len()));
        bw.extend(std::iter::repeat_n([255u8, 0, 0, 0], m.positions.len()));
        for (number, s) in m.sections.iter().enumerate() {
            let (material_pkg, reference) = match attachment.materials.get(number) {
                Some(path) => (
                    pkg.clone(),
                    pkg.lookup(path).ok_or_else(|| format!("material {path} not found"))?,
                ),
                None => (mesh_pkg.clone(), s.material),
            };
            let mut look = if reference != 0 {
                section_material(ex, &material_pkg, reference, options, sun.as_ref(), false, None)?
            } else {
                (-1, -1, 0, -1, None, NO_GLOW)
            };
            look.2 |= attachment.flags;
            if reference != 0 && options.eye_materials.contains(&material_pkg.object_name(reference)) {
                look.2 |= CHAR_EYE;
            }
            let count = s.faces as usize * 3;
            sections.push(Section {
                first: indices.len(),
                count,
                look,
                trinity: None,
            });
            indices.extend(
                m.indices[s.first as usize..s.first as usize + count]
                    .iter()
                    .map(|&i| i as u32 + base as u32),
            );
        }
        base += m.positions.len();
    }
    if base > 65535 {
        return Err("character has too many vertices for 16-bit indices".into());
    }

    let mut clips = Vec::new();
    let mut clip_sources: Vec<ClipSource> = animsets
        .iter()
        .map(|(path, names)| (path, names.clone(), String::new(), None))
        .collect();
    for (attach, path, labels) in &options.attachment_animsets {
        let names = labels.iter().map(|(n, _)| n.clone()).collect();
        clip_sources.push((path, names, format!("{attach}/"), Some(labels)));
    }
    let mut scale_records = Vec::new();
    for (set_path, clip_names, prefix, labels) in &clip_sources {
        let anim_pkg = package_of(ex, pkg, set_path)?;
        let set = anim_pkg
            .lookup(&set_path.path)
            .ok_or_else(|| format!("anim set {} not found", set_path.path))?;
        let (aprops, _) = anim_pkg.read_object(set)?;
        let raw = aprops
            .raw("TrackBoneNames")
            .ok_or("anim set without TrackBoneNames")?;
        let count = super::exporter::int_at(raw, 0) as usize;
        let track_bones: Vec<String> = (0..count)
            .map(|k| {
                format!(
                    "{prefix}{}",
                    anim_pkg.fname(u64::from_le_bytes(
                        raw[4 + 8 * k..12 + 8 * k].try_into().unwrap(),
                    ))
                )
            })
            .collect();
        let mut seqs: Dict<i32> = Dict::default();
        for si in int_array(aprops.raw("Sequences").unwrap_or(&[])) {
            let (sp, _) = anim_pkg.read_object(si)?;
            seqs.set(&name_value(&sp, "SequenceName").unwrap_or_default(), si);
        }
        let wanted: Vec<String> = if clip_names.is_empty() {
            let mut all: Vec<String> = seqs.0.iter().map(|(k, _)| k.clone()).collect();
            all.sort();
            all
        } else {
            clip_names.clone()
        };
        for wanted_name in wanted {
            // "Sequence=Label" stores a clip under another name (Call and Ray use Beck's clip names).
            let (name, renamed) = match wanted_name.split_once('=') {
                Some((name, label)) => (name.to_string(), Some(label.to_string())),
                None => (wanted_name, None),
            };
            let si = *seqs.get(&name).ok_or_else(|| {
                format!(
                    "sequence {name} not found in {} ({})",
                    set_path.path,
                    seqs.0
                        .iter()
                        .map(|(k, _)| k.as_str())
                        .collect::<Vec<_>>()
                        .join(" ")
                )
            })?;
            let label = match (labels, renamed) {
                (_, Some(label)) => label,
                (Some(labels), None) => labels.iter().find(|(n, _)| *n == name).unwrap().1.clone(),
                (None, None) => name.clone(),
            };
            let root_only = (options.attachment_root_conjugate && !prefix.is_empty())
                .then(|| {
                    names
                        .iter()
                        .position(|n| n.starts_with(prefix.as_str()) && *n != format!("{prefix}socket"))
                })
                .flatten();
            let scale_bone = options
                .bone_scale_tracks
                .as_ref()
                .filter(|s| {
                    prefix.is_empty()
                        && set_path.path == s.animset
                        && s.sequences.contains(&name.as_str())
                })
                .map(|s| s.bone);
            let sequence = decode_sequence(&anim_pkg, si, &track_bones, scale_bone)?;
            let clip = decode_clip(
                &sequence,
                &names,
                &rq,
                &rp,
                &label,
                options.conjugate_anims,
                root_only,
            );
            if let Some(bone) = scale_bone {
                let track = sequence.2.iter().find(|(n, _)| n == bone).map(|(_, t)| t);
                let Some((track, keys)) =
                    track.and_then(|t| t.scale.as_ref().map(|keys| (t, keys)))
                else {
                    return Err(format!("{name}: missing scale track for {bone}"));
                };
                let bone_index = names
                    .iter()
                    .position(|n| n == bone)
                    .ok_or_else(|| format!("{name}: scale bone {bone} not in rig"))?;
                if keys.iter().flatten().any(|v| !v.is_finite() || *v <= 0.0) {
                    return Err(format!("{name}: invalid scale on {bone}"));
                }
                scale_records.push(scale_record(
                    clips.len(),
                    bone_index,
                    clip.frames,
                    keys,
                    track.scale_t.as_ref(),
                ));
            }
            let target = if options.merge_attachment_clips && !prefix.is_empty() {
                clips.iter().position(|c: &Clip| c.name == label)
            } else {
                None
            };
            match target {
                Some(at) => {
                    let bones = names.len();
                    let into = &mut clips[at];
                    for (b, name) in names.iter().enumerate() {
                        if !name.starts_with(prefix.as_str()) {
                            continue;
                        }
                        for frame in 0..into.frames {
                            // Same-length clips: the source frame at the same time.
                            let t = if into.frames > 1 { frame as f64 / (into.frames - 1) as f64 } else { 0.0 };
                            let from = ((t * (clip.frames - 1) as f64).round() as usize).min(clip.frames - 1);
                            let (dst, src) = ((frame * bones + b) * 7, (from * bones + b) * 7);
                            into.data[dst..dst + 7].copy_from_slice(&clip.data[src..src + 7]);
                        }
                    }
                }
                None => clips.push(clip),
            }
        }
    }

    let mut bone_flags = vec![0u8; names.len()];
    for (b, flag) in bone_flags.iter_mut().enumerate() {
        if let Some((_, f)) = options.bone_flags.iter().find(|(n, _)| *n == names[b]) {
            *flag |= f;
        }
        let mut k = b;
        loop {
            if let Some((_, f)) = options.branch_flags.iter().find(|(n, _)| *n == names[k]) {
                *flag |= f;
                break;
            }
            if k == 0 {
                break;
            }
            k = parents[k] as usize;
        }
    }

    let body_pkg = package_of(ex, pkg, &body_paths[0])?;
    let body_index = body_pkg
        .lookup(&body_paths[0].path)
        .ok_or("body mesh not found")?;
    let mut socks = sockets(&body_pkg, body_index, socket_names, &bind, 0, Some(&names))?;
    for ((mesh_pkg, mesh_index), attach) in sources.iter().zip(&attach_bones) {
        let (offset, shared) = if let Some(attachment) = attach {
            let Some(&(_, offset)) = attach_offsets.iter().find(|(bone, _)| bone == attachment) else { continue; };
            (offset, None)
        } else {
            (0, Some(names.as_slice()))
        };
        let found = sockets(mesh_pkg, *mesh_index, socket_names, &bind, offset, shared)?;
        for socket in found {
            if !socks.iter().any(|s| s.0 == socket.0) {
                socks.push(socket);
            }
        }
    }
    for (mesh, source, alias) in options.socket_aliases {
        let index = pkg.lookup(mesh).ok_or_else(|| format!("socket mesh not found: {mesh}"))?;
        let attachment = sources.iter().zip(&attach_bones)
            .find(|((mesh_pkg, mesh_index), _)| Rc::ptr_eq(mesh_pkg, pkg) && *mesh_index == index)
            .and_then(|(_, attachment)| attachment.as_ref());
        let (offset, shared) = match attachment {
            Some(attachment) => {
                let &(_, offset) = attach_offsets.iter().find(|(bone, _)| bone == attachment)
                    .ok_or_else(|| format!("{mesh}: socket alias requires an animated attachment"))?;
                (offset, None)
            }
            None => (0, Some(names.as_slice())),
        };
        let (_, bone, pos) = sockets(pkg, index, &[*source], &bind, offset, shared)?
            .pop()
            .ok_or_else(|| format!("{mesh}: missing socket {source}"))?;
        socks.push(((*alias).to_owned(), bone, pos));
    }
    socks.sort_by_key(|s| socket_names.iter().position(|n| *n == s.0));
    let mut lod_counts = Vec::new();
    if options.factory_bg_lod {
        if names.len() > 27 {
            return Err("Factory background LOD supports at most 27 bones".into());
        }
        let attr_count = 5 + names.len();
        let mut attributes = vec![0.0; pos.len() * attr_count];
        let mut weights = vec![1.0; attr_count];
        weights[..5].copy_from_slice(&[0.5, 0.5, 0.2, 0.2, 0.2]);
        for (v, attr) in attributes.chunks_exact_mut(attr_count).enumerate() {
            attr[..2].copy_from_slice(&uv[v]);
            attr[2..5].copy_from_slice(&nrm[v]);
            for (&bone, &weight) in bidx[v].iter().zip(&bw[v]) {
                if weight != 0 {
                    attr[5 + bone as usize] += weight as f32 / 255.0;
                }
            }
        }
        let locks = vec![false; pos.len()];
        let mut lod = Vec::new();
        let mut end = 0;
        for section in &sections {
            if section.first != end {
                return Err("Factory background LOD requires contiguous sections".into());
            }
            end += section.count;
            let source = &indices[section.first..end];
            let reduced = if source.len() >= 6 {
                meshopt::simplify_with_attributes_and_locks_decoder(
                    source, &pos, &attributes, &weights, attr_count * size_of::<f32>(), &locks,
                    (source.len() / 6) * 3, 0.012, meshopt::SimplifyOptions::LockBorder, None,
                )
            } else {
                Vec::new()
            };
            let output = if reduced.is_empty() { source } else { &reduced };
            lod_counts.push(output.len() as u32);
            lod.extend_from_slice(output);
        }
        if end != indices.len() || lod.is_empty() || lod.len() * 4 > indices.len() * 3 {
            return Err(format!("Factory background LOD did not remove at least 25% of triangles ({}/{})",
                               lod.len() / 3, indices.len() / 3));
        }
        indices.extend(lod);
    }
    let version: u32 = if options.photon.is_some()
        || sections.iter().any(|s| {
            s.look.5 != NO_GLOW || s.trinity.as_ref().is_some_and(|t| t.kind == TRINITY_WURM_SPHERE)
        })
    {
        5
    } else {
        4
    };
    let mut out = Vec::new();
    let put = |out: &mut Vec<u8>, v: &[u8]| out.extend_from_slice(v);
    put(&mut out, b"MN9C");
    for v in [
        version,
        names.len() as u32,
        pos.len() as u32,
        indices.len() as u32,
        sections.len() as u32,
        ex.textures.len() as u32,
        clips.len() as u32,
        socks.len() as u32,
    ] {
        put(&mut out, &v.to_le_bytes());
    }
    for b in 0..names.len() {
        put(&mut out, &parents[b].to_le_bytes());
        for row in &inv_bind[b] {
            for &v in &row[..3] {
                put(&mut out, &(v as f32).to_le_bytes());
            }
        }
    }
    for k in 0..pos.len() {
        for v in pos[k].iter().chain(&uv[k]) {
            put(&mut out, &v.to_le_bytes());
        }
        put(&mut out, &bidx[k]);
        put(&mut out, &bw[k]);
    }
    for &i in &indices {
        put(&mut out, &(i as u16).to_le_bytes());
    }
    out.resize(out.len() + indices.len() * 2 % 4, 0);
    for s in &sections {
        put(&mut out, &(s.first as u32).to_le_bytes());
        put(&mut out, &(s.count as u32).to_le_bytes());
        put(&mut out, &s.look.0.to_le_bytes());
        put(&mut out, &s.look.1.to_le_bytes());
        put(&mut out, &s.look.2.to_le_bytes());
    }
    for n in &nrm {
        let length = ((n[0] * n[0] + n[1] * n[1]) + n[2] * n[2]).sqrt().max(1e-6);
        for &c in n {
            put(
                &mut out,
                &[((c / length) * 127.0).round_ties_even() as i8 as u8],
            );
        }
        put(&mut out, &[0]);
    }
    let to_light = sun.as_ref().map(|s| s.to_light).unwrap_or([0.0, 0.0, 1.0]);
    for v in to_light {
        put(&mut out, &(v as f32).to_le_bytes());
    }
    for s in &sections {
        put(&mut out, &s.look.3.to_le_bytes());
        for v in s.look.4.unwrap_or([1.0, 1.0, 1.0]) {
            put(&mut out, &(v as f32).to_le_bytes());
        }
        if version >= 5 {
            for v in s.look.5 {
                put(&mut out, &v.to_le_bytes());
            }
        }
    }
    for t in &ex.textures {
        put(&mut out, &t.format.to_le_bytes());
        put(&mut out, &(t.width as u16).to_le_bytes());
        put(&mut out, &(t.height as u16).to_le_bytes());
        put(&mut out, &(t.mips as u16).to_le_bytes());
        put(&mut out, &(t.flags as u16).to_le_bytes());
        put(&mut out, &(t.data.len() as u32).to_le_bytes());
        put(&mut out, &t.data);
        out.resize(out.len() + (4 - t.data.len() % 4) % 4, 0);
    }
    for clip in &clips {
        let mut name = [0u8; 32];
        let bytes = clip.name.as_bytes();
        let n = bytes.len().min(31);
        name[..n].copy_from_slice(&bytes[..n]);
        put(&mut out, &name);
        put(&mut out, &(clip.frames as u32).to_le_bytes());
        put(&mut out, &(clip.rate as f32).to_le_bytes());
        for v in &clip.data {
            put(&mut out, &v.to_le_bytes());
        }
    }
    for (name, bone, p) in &socks {
        let mut field = [0u8; 16];
        let bytes = name.as_bytes();
        let n = bytes.len().min(15);
        field[..n].copy_from_slice(&bytes[..n]);
        put(&mut out, &field);
        put(&mut out, &(*bone as u32).to_le_bytes());
        for v in p {
            put(&mut out, &(*v as f32).to_le_bytes());
        }
    }
    put(&mut out, &bone_flags);
    out.resize(out.len() + (4 - bone_flags.len() % 4) % 4, 0);
    if options.mirror {
        out.extend(mirror_chunk(
            &sources[0].0,
            sources[0].1,
            &bind,
            body.bones.len(),
        )?);
    }
    let trinity_count = sections.iter().filter(|s| s.trinity.is_some()).count();
    if trinity_count != 0 {
        out.extend_from_slice(b"MN9T");
        out.extend_from_slice(&(trinity_count as u32).to_le_bytes());
        for (index, t) in sections
            .iter()
            .enumerate()
            .filter_map(|(i, s)| s.trinity.as_ref().map(|t| (i, t)))
        {
            out.extend_from_slice(&(index as u32).to_le_bytes());
            out.extend_from_slice(&t.kind.to_le_bytes());
            for id in t.maps {
                out.extend_from_slice(&id.to_le_bytes());
            }
            out.extend_from_slice(&t.alpha.to_le_bytes());
        }
    }
    if let Some(scales) = &options.bone_scale_tracks {
        if scale_records.len() != scales.sequences.len() || options.factory_bg_lod {
            return Err(format!(
                "{}: cannot append selected scale tracks",
                scales.animset
            ));
        }
        append_scales(&mut out, scale_records);
    }
    if options.factory_bg_lod {
        out.extend_from_slice(b"MN9L");
        for count in lod_counts {
            out.extend_from_slice(&count.to_le_bytes());
        }
    }
    Ok(out)
}

const BODY: [&str; 6] = [
    "Spw09_Model.Mesh.Spw09_Body1",
    "Spw09_Model.Mesh.Spw09_LHand1",
    "Spw09_Model.Mesh.Spw09_RHand1",
    "Spw09_Model.Mesh.Spw09_LShot1",
    "Spw09_Model.Mesh.Spw09_Body2",
    "Spw09_Model.Mesh.Spw09_Body2D",
];
const KILL_ROOM: &str = "BossKillRoom";
const SOCKETS: [&str; 5] = ["Center", "Foot", "FireL", "FireHead", "FireH"];
const SKIP_MATERIALS: [&str; 1] = ["Spw09_Cheek1"];
/// The forms' eye materials (UVanim_switch 1, Vmove .125): MN9PlayerPawn's wink and damage eyes move them.
const EYE_MATERIALS: [&str; 9] = [
    "Spw01_Eye1", "Spw02_Eye1", "Spw03_Eye1", "Spw04_Eye1", "Spw05_Eye1", "Spw06_Eye1", "Spw07_Eye1", "Spw08_Eye1",
    "Spw09_Eye1",
];
const FORMS: [u32; 7] = [1, 2, 3, 5, 6, 7, 8];

fn strings(names: &[&str]) -> Vec<String> {
    names.iter().map(|s| s.to_string()).collect()
}

fn beck_animsets(forms: bool) -> Vec<(Path, Vec<String>)> {
    let mut sets = vec![
        (
            Path::main("Pl01_Motion.Pl01_AnimSet"),
            strings(&[
                "Pl01_Stay",
                "Pl01_Run",
                "Pl01_RunStop",
                "Pl01_Brake",
                "Pl01_JumpStart",
                "Pl01_JumpUp",
                "Pl01_JumpTop",
                "Pl01_JumpDown",
                "Pl01_JumpLanding",
                "Pl01_BackJumpStart",
                "Pl01_BackJumpTop",
                "Pl01_BackJumpDown",
                "Pl01_LastDemoStay",
                "Pl01_DashNormalStart",
                "Pl01_DashNormalLoop",
                "Pl01_DashNormalFinish",
                "Pl01_DashFlyStart",
                "Pl01_DashFlyLoop",
                "Pl01_DashFlyFinish",
                "Pl01_DashSquatStart",
                "Pl01_DashSquatLoop",
                "Pl01_DashSquatFinish",
                "Pl01_DashFallHerald",
                "Pl01_DashFallStart",
                "Pl01_DashFallLoop",
                "Pl01_DashFallFinish",
                "Pl01_LadderLoop",
                "Pl01_LadderUpEnd",
                "Pl01_Climb",
                "Pl01_HangStart",
                "Pl01_HangLoop",
                "Pl01_WallHoldStart",
                "Pl01_WallHoldLoop",
                "PL01_DamageFront",
                "PL01_DamageBack",
                "Pl01_StayDying",
                "Pl01_RollingStart",
                "Pl01_RollingLoop",
                "Pl01_RollingLanding",
                "Pl01_ReverseJumpStartWait",
                "Pl01_ReverseJumpUp",
                "Pl01_Appearance",
                "Pl01_Win",
                "Pl01_WinReturn",
                "Pl01_OpJumpHerald",
                "Pl01_Surprise",
                "Pl01_SurpriseStay",
                "Pl01_SurpriseReturn",
                "Pl01_Negative",
                // MN9Pl01Pawn.StateGetWeapon
                "PL01_GetWeaponStart",
                "PL01_GetWeaponCharge",
                // Map15_COLO12 FinalDemo, for both standard and Retro Beck.
                "Pl01_DemoStay",
                "Pl01_Restlessly",
                "Pl01_RestlesslyStay",
            ]),
        ),
        (
            Path::other(KILL_ROOM, "Pl01_Motion.Pl01Demo_AnimSet"),
            strings(&["Pl01_BossDead"]),
        ),
        (
            Path::main("Spw09_Motion.Spw09_AnimSet"),
            strings(&[
                "Spw09_ShotNormal",
                "Spw09_ShotNormalReturn",
                "Spw09_ShotLadder",
                "Spw09_ShotLadderReturn",
                "Spw09_ShotBackJump",
                "Spw09_ShotHang",
            ]),
        ),
        (
            Path::main("Spw04_Motion.Spw04_AnimSet"),
            strings(&[
                "Spw04_CaterMoveStart",
                "Spw04_CaterMove",
                "Spw04_CaterMoveEnd",
                "Spw04_CaterJumpUp",
                "Spw04_CaterJumpDown",
                "Spw04_CaterReversionFirst",
                "Spw04_CaterReversionSecond",
                "Spw04_CaterNormalReversionFirst",
                "Spw04_CaterNormalReversionSecond=Spw04_CaterNormalTurnSecond",
            ]),
        ),
    ];
    if forms {
        let form_clips: [(&str, &[&str]); 7] = [
            (
                "Spw01_Motion.Spw01_AnimSet",
                &["Spw01_ExplosionNormal", "Spw01_Tired"],
            ),
            ("Spw02_Motion.Spw02_AnimSet", &["Spw02_ShotNormal"]),
            ("Spw03_Motion.Spw03_AnimSet", &["Spw03_ShotNormal"]),
            ("Spw05_Motion.Spw05_AnimSet", &["Spw05_ShotNormal"]),
            (
                "Spw06_Motion.Spw06_AnimSet",
                &["Spw06_ShotNormal", "Spw06_SetNormal", "Spw06_Fall"],
            ),
            (
                "Spw07_Motion.Spw07_AnimSet",
                &[
                    "Spw07_AttackNormal",
                    "Spw07_AttackChargeStart",
                    "Spw07_AttackCharge",
                    "Spw07_AttackRotation",
                    "Spw07_AttackRotationEnd",
                    "Spw07_AttackFallHerald",
                    "Spw07_AttackFall",
                    "Spw07_AttackFallEnd",
                ],
            ),
            ("Spw08_Motion.Spw08_AnimSet", &["Spw08_ShotNormal"]),
        ];
        for (path, clips) in form_clips {
            sets.push((Path::main(path), strings(clips)));
        }
    }
    sets
}

pub fn run(ctx: &Context) -> Result<(), String> {
    let (beck, forms) = export_beck(ctx, false)?;
    ctx.write("beck.bin", &beck)?;
    ctx.write("beck-forms.bin", &forms.unwrap_or_default())
}

pub const RETRO_PACKAGE: &str = "RetroBeck_Model_SF";
/// RetroBeck_Archetype's standard-form meshes: Body1, the arms, the arm cannon, Body2 (dash and swoop body).
const RETRO_BODY: [&str; 5] = [
    "RetroBeck_Model.Mesh.RetroBeck_Body1",
    "RetroBeck_Model.Mesh.RetroBeck_LHand1",
    "RetroBeck_Model.Mesh.RetroBeck_RHand1",
    "RetroBeck_Model.Mesh.RetroBeck_LShot1",
    "RetroBeck_Model.Mesh.RetroBeck_Body2",
];

/// The Retro Hero DLC's beck.bin: same bones, clips and sockets as beck.bin, retro standard-form geometry.
pub fn run_retro(ctx: &Context, out: &str) -> Result<(), String> {
    let (beck, _) = export_beck(ctx, true)?;
    ctx.write(out, &beck)
}

/// beck.bin and (unless retro) beck-forms.bin.
fn export_beck(ctx: &Context, retro: bool) -> Result<(Vec<u8>, Option<Vec<u8>>), String> {
    let mut ex = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let pkg = ex.res.package("MN9Game")?;
    let mut body: Vec<Path> = BODY.iter().map(|p| Path::main(*p)).collect();
    body.push(Path::other(KILL_ROOM, "Spw09_Model.Mesh.Spw09_LHand2"));
    body.push(Path::other(KILL_ROOM, "Spw09_Model.Mesh.Spw09_RHand2"));
    let mic: Vec<Path> = [
        "Spw04_Model.Mesh.Spw04_Body1",
        "Spw04_Model.Mesh.Spw04_LHand1",
        "Spw04_Model.Mesh.Spw04_RHand1",
        "Spw04_Model.Mesh.Spw04_Leg1",
        "Spw04_Model.Mesh.Spw04_Cat1",
    ]
    .iter()
    .map(|p| Path::main(*p))
    .collect();
    let (mic_normal, mic_tackle) = (16384, 32768);
    let mut flags: Vec<(Path, u32)> = vec![
        (Path::main(BODY[1]), CHAR_ARM_NORMAL | CHAR_ARM),
        (Path::main(BODY[3]), CHAR_ARM_BUSTER | CHAR_ARM),
        (Path::main(BODY[2]), CHAR_ARM),
        (Path::main(BODY[0]), CHAR_BODY_NORMAL),
        (Path::main(BODY[4]), CHAR_BODY_DASH),
        (Path::main(BODY[5]), CHAR_BODY_SWOOP),
        (body[6].clone(), CHAR_ARM | CHAR_HAND_FINISH),
        (body[7].clone(), CHAR_ARM | CHAR_HAND_FINISH),
    ];
    for (path, flag) in flags_of_mic(&mic, mic_normal, mic_tackle) {
        flags.push((path, flag));
    }
    let mut form_meshes = Vec::new();
    for n in FORMS {
        for (part, arm) in [
            ("Body1", 0),
            ("LHand1", CHAR_ARM_NORMAL),
            ("RHand1", 0),
            ("LShot1", CHAR_ARM_BUSTER),
        ] {
            let path = format!("Spw0{n}_Model.Mesh.Spw0{n}_{part}");
            if pkg.lookup(&path).is_some() {
                form_meshes.push(Path::main(path.clone()));
                flags.push((Path::main(path), n << CHAR_FORM_SHIFT | arm));
            }
        }
    }
    let branches: Vec<(&str, u8)> = vec![
        ("M_Neck1", BONE_SHOT),
        ("L_shoulder", BONE_SHOT),
        ("M_WingRoot", BONE_SHOT),
        ("M_Muff2", BONE_SCARF),
    ];
    let aviator_wheels = [
        ("L_Pro1", BONE_AVIATOR_ARM),
        ("L_proBr", BONE_AVIATOR_ARM),
        ("R_Pro1", BONE_AVIATOR_ARM),
        ("R_proBr", BONE_AVIATOR_ARM),
        ("M_HeadPro", BONE_AVIATOR_HEAD),
    ];
    let aviator_sockets = [("Spw06_Model.Mesh.Spw06_Body1", "FireL", "AviatorFireL")];
    let skeleton: Vec<Path> = body
        .iter()
        .chain(&mic)
        .chain(&form_meshes)
        .cloned()
        .collect();
    if retro {
        // Same skeleton (bones, bind pose, sockets) as beck.bin, so beck-forms.bin and the clips fit it unchanged.
        let retro_body: Vec<Path> = RETRO_BODY
            .iter()
            .map(|p| Path::other(RETRO_PACKAGE, *p))
            .collect();
        let mut flags: Vec<(Path, u32)> = vec![
            (retro_body[0].clone(), CHAR_BODY_NORMAL),
            (retro_body[1].clone(), CHAR_ARM_NORMAL | CHAR_ARM),
            (retro_body[2].clone(), CHAR_ARM),
            (retro_body[3].clone(), CHAR_ARM_BUSTER | CHAR_ARM),
            (retro_body[4].clone(), CHAR_BODY_DASH | CHAR_BODY_SWOOP),
        ];
        flags.extend(flags_of_mic(&mic, mic_normal, mic_tackle));
        let skeleton: Vec<Path> = skeleton.into_iter().chain(retro_body.clone()).collect();
        let options = Options {
            arm_flags: flags,
            branch_flags: branches,
            bone_flags: &aviator_wheels,
            socket_aliases: &aviator_sockets,
            geometry: Some(retro_body.iter().chain(&mic).cloned().collect()),
            ..Options::default()
        };
        let bytes = export_character(
            &mut ex,
            &pkg,
            &skeleton,
            &beck_animsets(true),
            &SOCKETS,
            &options,
        )?;
        return Ok((bytes, None));
    }
    let options = Options {
        arm_flags: flags.clone(),
        branch_flags: branches.clone(),
        bone_flags: &aviator_wheels,
        socket_aliases: &aviator_sockets,
        skip_materials: &SKIP_MATERIALS,
        eye_materials: &EYE_MATERIALS,
        geometry: Some(body.iter().chain(&mic).cloned().collect()),
        ..Options::default()
    };
    let bytes = export_character(
        &mut ex,
        &pkg,
        &skeleton,
        &beck_animsets(true),
        &SOCKETS,
        &options,
    )?;
    let mut forms = Exporter::new(&ctx.resolver, 256, ctx.quality);
    let forms_pkg = forms.res.package("MN9Game")?;
    let options = Options {
        arm_flags: flags,
        branch_flags: branches,
        bone_flags: &aviator_wheels,
        skip_materials: &SKIP_MATERIALS,
        eye_materials: &EYE_MATERIALS,
        geometry: Some(form_meshes),
        dash_look: false,
        ..Options::default()
    };
    let forms_bytes = export_character(&mut forms, &forms_pkg, &skeleton, &[], &SOCKETS, &options)?;
    Ok((bytes, Some(forms_bytes)))
}

/// Mic's meshes: body and hands in both looks, the human legs while walking, the caterpillar while tackling.
fn flags_of_mic(mic: &[Path], normal: u32, tackle: u32) -> Vec<(Path, u32)> {
    let mut flags: Vec<(Path, u32)> = mic[..3]
        .iter()
        .map(|p| (p.clone(), normal | tackle))
        .collect();
    flags.push((mic[3].clone(), normal));
    flags.push((mic[4].clone(), tackle));
    flags
}
