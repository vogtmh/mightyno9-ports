//! Sound cues and music as MN9A v1 banks (Ogg Vorbis from SoundNodeWaves; export_audio.py + add_stomp_audio.js),
//! and the main bank packed to MN9A v2 with effects decoded to PCM (tools/audio_pack.c via the runtime's loader).

use std::collections::HashMap;
use std::ffi::{c_int, c_short, c_uchar, c_void};

use super::exporter::{fixed_value, object_value};
use super::Context;
use crate::ue3::archetypes::{Archetypes, Pkg};
use crate::ue3::assets::Bulk;
use crate::ue3::package::{props_array, Reader};

/// Cue name -> SoundCue path(s); several paths are equal-weight random alternatives.
pub type CueSpec = (String, Vec<String>);

fn me01(package: &str, numbers: impl IntoIterator<Item = u32>) -> Vec<CueSpec> {
    numbers
        .into_iter()
        .map(|k| {
            (
                format!("me01_{k}"),
                vec![format!("{package}.MainEvent01_V.MN9_DMV_ME01_{k}_Cue")],
            )
        })
        .collect()
}

/// export_audio.py CUES, in order.
fn main_cues() -> Vec<CueSpec> {
    let one = |name: &str, path: &str| (name.to_owned(), vec![path.to_owned()]);
    let tut = "Map10_Tutorial_Persistent00";
    let mut cues = vec![
        one("shot_power", "MN9Game.Pl01_Sound.MN9_boostshot_Cue"),
        one("foot", "MN9Game.Pl01_Foot.MN9_foot_que"),
        one("land", "MN9Game.Pl01_Foot.MN9_land_que"),
        one("jump", "MN9Game.Pl01_Sound.MN9_PL_Jump_Cue"),
        one("dash0", "MN9Game.Pl01_Sound.MN9_dash_que0"),
        one("dash1", "MN9Game.Pl01_Sound.MN9_dash_que1"),
        one("dash2", "MN9Game.Pl01_Sound.MN9_dash_que2"),
        one("dash_jump", "MN9Game.Pl01_Sound.MN9_PL_Dash_Jump_Cue"),
        one("shot", "MN9Game.Pl01_Sound.MN9_shot_que"),
        one("hurt", "MN9Game.Object_SeCommon.MN9_hit_que"),
        one("climb", "MN9Game.Pl01_Sound.MN9_PL_Up_Cue"),
        one("death", "MN9Game.Pl01_Sound.MN9_PL_out_Cue"),
        one("explode", "MN9Game.Zk_Sound.MN9_explosion_que"),
        one("absorb_good", "MN9Game.MN9_Sound.MN9_good_Cue"),
        one("absorb_great", "MN9Game.MN9_Sound.MN9_great_Cue"),
        one("enemy_shot", &format!("{tut}.Zk_Sound.MN9_zako_shot_Cue")),
        one(
            "zk08_detect",
            &format!("{tut}.Zk08_Sound.MN9_ZK08_Detect_Cue"),
        ),
        one(
            "crate_break",
            &format!("{tut}.Gm26_Sound.MN9_Gm26_Wood_cont_break_Cue"),
        ),
        one(
            "crate_land",
            &format!("{tut}.Gm26_Sound.MN9_Gm26_Wood_cont_land_Cue"),
        ),
        one("zk08_down", &format!("{tut}.Zk08_Sound.MN9_ZK08_Down_Cue")),
        one(
            "beck_appear",
            &format!("{tut}.GameSound.MN9_BECK_appear_Cue"),
        ),
        one("chara_display", "MN9Game.GameSound.MN9_chara_display_Cue"),
        one("caption_go", "MN9Game.GameSound.MN9_caption_GO_Cue"),
        one("sysv_na_1", "MN9Game.Voice_NA_cue.MN9_SYSV_NA_1_Cue"),
    ];
    cues.extend(me01(tut, 1..=17));
    cues.extend([
        one(
            "gm12_screen_change",
            &format!("{tut}.Gm12_Sound.MN9_Gm12_Screen_Change_Cue"),
        ),
        one(
            "gm12_noise",
            &format!("{tut}.Gm12_Sound.MN9_Gm12_Noise_Cue"),
        ),
        one(
            "camera_flash",
            &format!("{tut}.Map10_Sound.MN9_Camera_Flash_Cue"),
        ),
        one(
            "title_ambient",
            "TitleMenu.Map_Title_Sound.MN9_Amb_Title_LP_Cue",
        ),
        one("title_voice", "TitleMenu.Voice_Title_cue.MN9_TCV_narr_Cue"),
        one("sys_cursor", "MN9Game.SystemSound.MN9_SYS_Cursor_Cue"),
        one("sys_select", "MN9Game.SystemSound.MN9_SYS_Select_Cue"),
        one("sys_cancel", "MN9Game.SystemSound.MN9_SYS_Cancel_Cue"),
    ]);
    for k in 1..=5 {
        cues.push(one(
            &format!("ne01_{k}"),
            &format!("OpDemo_Persistent00.NewgameEvent01_V.MN9_DMV_NE01_{k}_Cue"),
        ));
    }
    cues.extend([
        one(
            "negative_fx",
            "OpDemo_Persistent00.Demo_Sound.MN9_Negative_FX_Cue",
        ),
        one(
            "city_ambient",
            "OpDemo_Persistent00.OpDemo_Sound.Amb_Top_Building_LP_Cue",
        ),
        one(
            "beck_warp",
            "OpDemo_Persistent00.Demo_Sound.MN9_Beck_CELLWarp_Cue",
        ),
        one("message_open", "MN9Game.SystemSound.SYS_Massage_on_Cue"),
        one("message_close", "MN9Game.SystemSound.SYS_Massage_off_Cue"),
    ]);
    cues.extend(me01(tut, [18, 19, 20, 21, 23, 24, 25]));
    cues.extend([
        one("enemy_appear", "MN9Game.Zk_Sound.MN9_Enemy_Appear_Cue"),
        one(
            "bs10_foot_in",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Foot_In_Cue"),
        ),
        one("bs10_turn", &format!("{tut}.Bs10_Sound.MN9_bs10_Turn_Cue")),
        one(
            "bs10_move_lp",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Move_LP_Cue"),
        ),
        one(
            "bs10_foot_set",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Foot_Set_Cue"),
        ),
        one(
            "bs10_muzzle_op",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Missile_Muzzle_Op_Cue"),
        ),
        one(
            "bs10_muzzle_cl",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Missile_Muzzle_Cl_Cue"),
        ),
        one(
            "bs10_missile_fire",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Missile_Fire_Cue"),
        ),
        one(
            "gm11_falling",
            &format!("{tut}.Gm11_Sound.MN9_Gm11_Bridge_Falling_Cue"),
        ),
        one(
            "gm11_fall",
            &format!("{tut}.Gm11_Sound.MN9_Gm11_Bridge_Fall_Cue"),
        ),
        one("bomb", "MN9Game.Object_SeCommon.MN9_SE_bomb_Cue"),
        one("zk05_lid", "map10_enemy_level03.Zk05_Sound.ZK05_Lid_Cue"),
        one(
            "zk05_mineball",
            "map10_enemy_level03.Zk05_Sound.ZK05_Mineball_Cue",
        ),
        one(
            "train_explo",
            &format!("{tut}.Map10_Sound.Amb_Train_Explo_Cue"),
        ),
        one(
            "train_fall",
            &format!("{tut}.Map10_Sound.Amb_Train_Fall_Cue"),
        ),
        one("xel_pickup", "MN9Game.MN9_Sound.MN9_get_cure_que"),
        one("one_up_pickup", "MN9Game.Object_SeCommon.MN9_1UP_get_Cue"),
        one(
            "zk06_arm_open",
            &format!("{tut}.Zk06_Sound.ZK06_arm_open_Cue"),
        ),
        one(
            "zk06_arm_close",
            &format!("{tut}.Zk06_Sound.ZK06_arm_close_Cue"),
        ),
        one(
            "zk06_propeller",
            &format!("{tut}.Zk06_Sound.ZK06_propeller_Cue"),
        ),
        one(
            "zk06_fall_attack",
            &format!("{tut}.Zk06_Sound.MN9_ZK06_Fall_Attack_Cue"),
        ),
    ]);
    cues.extend(me01("Map10_TUT04", 26..=31));
    cues.extend(me01("Map10_TUT05", [32]));
    cues.extend(me01("Map10_TUT07", 33..=37));
    cues.extend([
        one(
            "bs10_wall_break",
            "Map10_TUT07.Map10_Sound.MN9_Amb_Bs10_Wall_Break_Cue",
        ),
        one(
            "boss_zoom_in",
            "Map10_TUT07.GameSound.MN9_BossApp_ZoomIn_Cue",
        ),
        one("white_fade", "Map10_TUT07.GameSound.MN9_White_Fade_Cue"),
        one(
            "boss_encounter",
            "Map10_TUT07.GameSound.MN9_BossApp_Encounter_LP_Cue",
        ),
        one(
            "boss_monitor",
            "Map10_TUT07.GameSound.MN9_BossApp_Monitor_Cue",
        ),
        one(
            "boss_name",
            "Map10_TUT07.GameSound.MN9_BossApp_Bossname_Cue",
        ),
        one(
            "boss_status",
            "Map10_TUT07.GameSound.MN9_BossApp_Status_Cue",
        ),
        one("door_move", "MN9Game.Map04_Sound.MN9_AMB_door_move_Cue"),
        one("door_close", "MN9Game.Map04_Sound.MN9_AMB_door_close_Cue"),
        one("defeat_purify", "MN9Game.GameSound.MN9_Defeat_Purify_Cue"),
        one(
            "bs10_dead_down",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Dead_Down_Cue"),
        ),
        one("sysv_na_2_1", "MN9Game.Voice_NA_cue.MN9_SYSV_NA_2_1_Cue"),
        one("sysv_na_2_2", "MN9Game.Voice_NA_cue.MN9_SYSV_NA_2_2_Cue"),
        one(
            "result_scoreboard",
            "MN9Game.GameSound.MN9_Result_Scoreboard_Cue",
        ),
        one(
            "result_counter",
            "MN9Game.GameSound.MN9_Result_Counter_LP_Cue",
        ),
        one("result_rank", "MN9Game.GameSound.MN9_Result_Rank_Cue"),
        one("zk04_front", "Map10_Enemy_Level05.Zk04_Sound.ZK04_go_Cue"),
        one("zk04_back", "Map10_Enemy_Level05.Zk04_Sound.ZK04_back_Cue"),
        one(
            "zk09_ready",
            "Map10_Enemy_Level05.Zk09_Sound.MN9_ZK09_ready_Cue",
        ),
        one(
            "zk09_move",
            "Map10_Enemy_Level05.Zk09_Sound.MN9_ZK09_move_Cue",
        ),
        one(
            "zk09_charge",
            "Map10_Enemy_Level05.Zk09_Sound.MN9_ZK09_charge_Cue",
        ),
        one(
            "zk09_stick",
            "Map10_Enemy_Level05.Zk09_Sound.MN9_ZK09_Stick_Cue",
        ),
        one(
            "zk09_laser",
            "Map10_Enemy_Level05.Zk09_Sound.MN9_ZK09_laser_Cue",
        ),
        one(
            "zk09_barrier",
            "Map10_Enemy_Level05.Zk09_Sound.MN9_ZK09_barrier_LP_Cue",
        ),
        one(
            "bs10_bump",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Wall_Bump_Cue"),
        ),
        one(
            "bs10_cutter",
            &format!("{tut}.Bs10_Sound.MN9_bs10_WaterCutter_LP_Cue"),
        ),
        one(
            "bs10_sphere_open",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Sphere_Open_Cue"),
        ),
        one(
            "bs10_sphere_close",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Sphere_Close_Cue"),
        ),
        one(
            "bs10_pump",
            &format!("{tut}.Bs10_Sound.MN9_bs10_Pump_Apr_Cue"),
        ),
        one(
            "boss_finish_voice",
            "BossKillRoom.Pl01_ACVoice_Cue.MN9_ACV_beck_29_Cue",
        ),
        one(
            "boss_finish_land",
            "MN9Game.GameSound.MN9_Defeat_BECK_backjump_Cue",
        ),
        one(
            "boss_finish_charge",
            "MN9Game.GameSound.MN9_Defeat_CELL_Charge_Cue",
        ),
        one(
            "boss_finish_release",
            "MN9Game.GameSound.MN9_Defeat_CELL_Spread_Cue",
        ),
        one(
            "boss_finish_spread",
            "MN9Game.GameSound.MN9_Defeat_CELL_Spread_LP_Cue",
        ),
        one(
            "boss_finish_shot",
            "MN9Game.GameSound.MN9_Defeat_CELL_Shot_Cue",
        ),
        one(
            "boss_finish_shot_lp",
            "MN9Game.GameSound.MN9_Defeat_CELL_shot_LP_Cue",
        ),
        one("ray_finish_stance", "BossKillRoom.Pl03_Defeat.MN9_Pl03_Defeat_Stance_Cue"),
        one("ray_finish_teleport", "BossKillRoom.Pl03_Defeat.MN9_Pl03_Defeat_Teleport_Cue"),
        one("ray_finish_laser", "BossKillRoom.Pl03_Defeat.MN9_Pl03_Defeat_Beam1_Cue"),
        one("ray_finish_final", "BossKillRoom.Pl03_Defeat.MN9_Pl03_Defeat_Beam2_Cue"),
        one(
            "spw01_level",
            "MN9Game.Spw01_Sound.MN9_Spw01_Charge_LevelUp_Cue",
        ),
        one("spw01_bomb", "MN9Game.Spw01_Sound.MN9_Spw01_Bomb_Cue"),
        one(
            "spw01_bomb_large",
            "MN9Game.Spw01_Sound.MN9_Spw01_Bomb_large_Cue",
        ),
        one("spw02_shot", "MN9Game.Spw02_Sound.MN9_Spw02_Freezeshot_Cue"),
        one("spw03_shot", "MN9Game.Spw03_Sound.MN9_Spw03_Bitshot_Cue"),
        one("spw05_shot", "MN9Game.Spw05_Sound.MN9_Spw05_Shot_Cue"),
        one(
            "spw05_stick",
            "MN9Game.Spw05_Sound.MN9_Spw05_Bullet_Wallhit_Cue",
        ),
        one(
            "spw05_ignition",
            "MN9Game.Spw05_Sound.MN9_Spw05_Ignition_Cue",
        ),
        one(
            "spw06_shot",
            "MN9Game.Spw06_Sound.MN9_Spw06_Propellershot_Cue",
        ),
        one("spw07_slash", "MN9Game.Spw07_Sound.MN9_Spw07_Slash_Cue"),
        one("spw07_charge", "MN9Game.Spw07_Sound.MN9_Spw07_Charge_Cue"),
        one(
            "spw07_fall",
            "MN9Game.Spw07_Sound.MN9_Spw07_Falling_Slash_Cue",
        ),
        one("spw07_land", "MN9Game.Spw07_Sound.MN9_Spw07_Slash_Land_Cue"),
        one("spw07_dizzy", "MN9Game.Spw07_Sound.MN9_Spw07_Dizzy_Cue"),
        one(
            "spw07_spin",
            "MN9Game.Spw07_Sound.MN9_Spw07_Rolling_Slash_LP_Cue",
        ),
    ]);
    for (name, numbers) in [
        ("spw07_spin_voice", [45, 46]),
        ("spw07_dizzy_voice", [47, 48]),
        // MN9Spw04Pawn.InitVoice: Spw04VoiceBlow = VoiceArray[36..37], Spw04VoiceStump = VoiceArray[40..41]
        ("spw04_blow_voice", [35, 36]),
        ("spw04_stamp_voice", [39, 40]),
    ] {
        cues.push((
            name.to_owned(),
            numbers
                .iter()
                .map(|k| format!("Pl01_VA_SF.Pl01_ACVoice_Cue.MN9_ACV_beck_{k}_Cue"))
                .collect(),
        ));
    }
    cues.extend([
        one("spw08_shot", "MN9Game.Spw08_Sound.MN9_Spw08_Lasershot_Cue"),
        one(
            "spw08_reflect",
            "MN9Game.Spw08_Sound.MN9_Spw08_Bit_Reflect_Cue",
        ),
        one("sys_window", "MN9Game.SystemSound.MN9_SYS_Window_Cue"),
        // MN9CokMain.ASComboSetCombo
        one("combo_count", "MN9Game.Object_SeCommon.MN9_SE_FX2_Cue"),
        // MN9HangableActor.CatchSe (Gm29 propeller hook)
        one("gm29_catch", "MN9Game.Gm29_Sound.MN9_Gm29_Hook_Catch_Cue"),
        // MN9HangableActor.PropellerSe (looped by an MN9SoundUnifyActor)
        one(
            "gm29_propeller",
            "MN9Game.Gm29_Sound.MN9_Gm29_Propeller_LP_Cue",
        ),
        // MN9Spt01Pawn_Place.SEDrop / MN9Spt01Pawn.SEExit (patch support robots)
        one("spt01_drop", "MN9Game.Spt01_Sound.MN9_Spt01_Item_Out_Cue"),
        one("spt01_exit", "MN9Game.Spt01_Sound.MN9_Spt01_Fly_Away_Cue"),
        // MN9WaterVolume.EntrySound / ExitSound
        one("water_dive", "MN9Game.Player_SeCommon.MN9_PL_Dive_Cue"),
        // MN9Pl01Pawn.StateGetWeapon, MN9UISpwImageEff / MN9UISpwGetEff
        one("newskill_get", "MN9Game.GameSound.MN9_NewSkill_Get_Cue"),
        one("newskill_change", "MN9Game.GameSound.MN9_NewSkill_Change_Cue"),
        one("newskill_monitor", "MN9Game.GameSound.MN9_NewSkill_Monitor_Cue"),
        one("newskill_newform", "MN9Game.GameSound.MN9_NewSkill_NewForm_Cue"),
    ]);
    // MN9UITechnicalPlayEff VoiceArray[Good..FinePlay]
    for k in 4..=12 {
        cues.push((
            format!("sysv_na_{k}"),
            vec![format!("MN9Game.Voice_NA_cue.MN9_SYSV_NA_{k}_Cue")],
        ));
    }
    cues.extend([
        one("beck_transform", "MN9Game.Player_SeCommon.MN9_PL_Transform_Cue"),
        one("beck_transform_water", "MN9Game.Player_SeCommon_W.MN9_PL_Transform_W_Cue"),
        one("spw04_move", "MN9Game.Spw04_Sound.MN9_Spw04_Move_LP_Cue"),
        one("spw04_move_water", "MN9Game.Spw04_Sound_W.MN9_Spw04_Move_LP_W_Cue"),
        one("spw04_top", "MN9Game.Spw04_Sound.MN9_Spw04_Acceleration_Cue"),
        one("spw04_top_water", "MN9Game.Spw04_Sound_W.MN9_Spw04_Acceleration_W_Cue"),
        one("spw04_crash", "MN9Game.Spw04_Sound.MN9_Spw04_Crash_Cue"),
        one("spw04_crash_water", "MN9Game.Spw04_Sound_W.MN9_Spw04_Crash_W_Cue"),
        one("spw04_turn", "MN9Game.Spw04_Sound.MN9_Spw04_Turn_Attack_Cue"),
        one("spw04_turn_water", "MN9Game.Spw04_Sound_W.MN9_Spw04_Turn_Attack_W_Cue"),
        // MN9Shell_Spw04Tackle NormalHitSe / CriticalHitSe
        one("spw04_squash", "MN9Game.Spw04_Sound.MN9_Spw04_Squash_Cue"),
        one("spw04_squash_water", "MN9Game.Spw04_Sound_W.MN9_Spw04_Squash_W_Cue"),
        one("spw04_blowaway", "MN9Game.Spw04_Sound.MN9_Spw04_Blowaway_Cue"),
        one("spw04_blowaway_water", "MN9Game.Spw04_Sound_W.MN9_Spw04_Blowaway_W_Cue"),
    ]);
    cues
}

/// SoundCue path(s) of a main-bank cue (export_audio.CUES[name]).
pub fn main_cue(name: &str) -> Result<Vec<String>, String> {
    main_cues()
        .into_iter()
        .find(|(known, _)| known == name)
        .map(|(_, paths)| paths)
        .ok_or_else(|| format!("no cue {name}"))
}

/// export_audio.py MUSIC, in order.
const MAIN_MUSIC: [(&str, &str); 11] = [
    ("bgm1", "bgm1_SF.bgm1.Cue_BGM1"),
    ("menu", "bgm_menu_SF.bgm_menu.Cue_BGM_MENU"),
    ("opening", "bgm_opening_SF.bgm_opening.Cue_BGM_OPENING"),
    ("intro", "MN9Game.BGM_INTRO.Cue_BGM_INTRO"),
    (
        "boss_appear",
        "Map10_TUT07.bgm_boss_appear.Cue_BGM_BOSS_APPEAR",
    ),
    ("boss", "MN9Game.BGM_BOSS.Cue_BGM_BOSS"),
    ("result", "MN9Game.BGM_RESULT.Cue_BGM_RESULT"),
    (
        "boss_defeat",
        "BossKillRoom.bgm_boss_defeat.Cue_BGM_BOSS_DEFEAT",
    ),
    // The Mighty stages' Ray branches (SeqCond_PlayerType Ray): the boss sublevels' BGM_RAY_BOSS, BossKillRoom's
    // BGM_RAY_BOSS_DEFEAT after Ray's finisher and BGM_RAY_THEME in the defeat scene.
    ("ray_boss", "Map11_OIL12_13.BGM_RAY_BOSS.Cue_BGM_RAY_BOSS"),
    (
        "ray_boss_defeat",
        "BossKillRoom.BGM_RAY_BOSS_DEFEAT.Cue_BGM_RAY_BOSS_DEFEAT",
    ),
    ("ray_theme", "BossKillRoom.BGM_RAY_THEME.Cue_BGM_RAY_THEME"),
];
/// AnimNotify_Footstep on these sets plays MN9Pl01Pawn.FootStepSoundCue.
const ANIMSETS: [&str; 1] = ["MN9Game.Pl01_Motion.Pl01_AnimSet"];
const MAX_LAYERS: usize = 4;

/// (wave, volume, pitch min, pitch max, loop)
pub type Layer = (i32, f64, f64, f64, u32);
pub type Alternatives = Vec<(f64, Vec<Layer>)>;

pub(super) struct AmbientLoop {
    pub position: [f32; 3],
    pub radii: [f32; 2],
    pub gain: [f32; 2],
    pub cue: Alternatives,
}

/// (wave, flags, fade in (delay, time), fade out (delay, time)); flags as AudioTrack.loop in src/audio.h.
pub type Track = (i32, u32, (f64, f64), (f64, f64));
/// The track loops.
const TRACK_LOOP: u32 = 1;
/// The track starts when the one before it ends (SoundNodeConcatenator).
const TRACK_CHAINED: u32 = 2;
/// Bits 8-15: volume percent, 0 = 100.
const TRACK_GAIN_SHIFT: u32 = 8;

fn ints(raw: Option<&[u8]>) -> Vec<i32> {
    let Some(raw) = raw.filter(|raw| raw.len() >= 4) else {
        return Vec::new();
    };
    let n = i32::from_le_bytes(raw[..4].try_into().unwrap()).max(0) as usize;
    raw[4..]
        .chunks_exact(4)
        .take(n)
        .map(|b| i32::from_le_bytes(b.try_into().unwrap()))
        .collect()
}

fn floats(raw: Option<&[u8]>) -> Vec<f64> {
    ints(raw)
        .into_iter()
        .map(|bits| f32::from_bits(bits as u32) as f64)
        .collect()
}

pub struct AudioExporter<'r> {
    reader: Archetypes<'r>,
    languages: &'r [String],
    localized: Vec<(i32, u32, Vec<u8>, f64)>,
    /// (package stem, export) -> wave index
    wave_ids: HashMap<(String, i32), i32>,
    /// (Ogg bytes, duration)
    pub waves: Vec<(Vec<u8>, f64)>,
}

impl<'r> AudioExporter<'r> {
    pub fn new(context: &'r Context) -> Self {
        Self {
            reader: Archetypes::new(&context.resolver),
            languages: &context.languages.audio,
            localized: Vec::new(),
            wave_ids: HashMap::new(),
            waves: Vec::new(),
        }
    }

    fn wave(&mut self, pkg: &Pkg, index: i32) -> Result<i32, String> {
        let key = (pkg.stem.to_string(), index);
        if let Some(&id) = self.wave_ids.get(&key) {
            return Ok(id);
        }
        let package = &pkg.package;
        let (props, end) = package.read_object(index)?;
        let mut r = Reader::new(&package.data, end);
        Bulk::read(&mut r)?; // RawData: stripped when cooking
        let ogg = Bulk::read(&mut r)?.data(&package.data, None)?; // CompressedPCData
        let ogg = ogg
            .filter(|ogg| ogg.starts_with(b"OggS"))
            .ok_or_else(|| format!("{}: no Ogg Vorbis data", package.full_path(index)))?;
        let id = self.waves.len() as i32;
        self.wave_ids.insert(key, id);
        self.waves
            .push((ogg, props.number("Duration").unwrap_or(0.0)));
        {
            let owner = pkg.stem.strip_suffix("_LOC_INT").unwrap_or(&pkg.stem);
            for (language, locale, slot) in [("fr", "FRA", 1), ("ja", "JPN", 2)] {
                if !self.languages.iter().any(|selected| selected == language) { continue; }
                let path = package.full_path(index);
                let localized_path = path.rsplit_once('.')
                    .map(|(group, leaf)| format!("{group}_{locale}.{leaf}"))
                    .unwrap_or_else(|| path.clone());
                let translated = self.reader.find(&format!("{owner}_LOC_{locale}.{localized_path}"))
                    .or_else(|_| self.reader.find(&format!("{owner}_LOC_{locale}.{path}")))
                    .ok().or_else(|| {
                        let translated = self.reader.package(&format!("{owner}_LOC_{locale}")).ok()?;
                        let name = &package.export(index).name;
                        let mut matches = translated.package.exports.iter().enumerate()
                            .filter(|(_, export)| export.name == *name && translated.package.class_of(export) == "SoundNodeWave");
                        let translated_index = matches.next()?.0 as i32 + 1;
                        if matches.next().is_some() { return None; }
                        Some((translated, translated_index))
                    }).or_else(|| {
                        // Pl03_VA selects standalone Ray DLC packages instead of _LOC_* twins.
                        if owner != "ray_acv_SF" { return None; }
                        let group = if locale == "FRA" { "ray_acv_fr" } else { "ray_acv_jp" };
                        let wave = package.object_name(index);
                        self.reader.find(&format!("{group}_SF.{group}.{wave}")).ok()
                    });
                let Some((translated, translated_index)) = translated else { continue; };
                let (translated_props, tail) = translated.package.read_object(translated_index)?;
                let mut reader = Reader::new(&translated.package.data, tail);
                Bulk::read(&mut reader)?;
                if let Some(payload) = Bulk::read(&mut reader)?.data(&translated.package.data, None)?
                    .filter(|payload| payload.starts_with(b"OggS")) {
                    let duration = translated_props.number("Duration").unwrap_or(0.0);
                    if duration.is_finite() && duration > 0.0 {
                        self.localized.push((id, slot, payload, duration));
                    }
                }
            }
        }
        Ok(id)
    }

    /// Weighted alternatives of layers for a cue node subtree.
    fn node(&mut self, pkg: &Pkg, reference: i32) -> Result<Alternatives, String> {
        let (pkg, index) = self.reader.locate(pkg, reference)?;
        let class = pkg.package.class_of(pkg.package.export(index)).to_owned();
        let props = self.reader.props(&pkg, index)?;
        let number = |key: &str| props.number(key).unwrap_or(1.0);
        let children: Vec<i32> = ints(props.raw("ChildNodes"))
            .into_iter()
            .filter(|&c| c != 0)
            .collect();
        if class == "SoundNodeWave" {
            let (volume, pitch) = (number("Volume"), number("Pitch"));
            return Ok(vec![(
                1.0,
                vec![(self.wave(&pkg, index)?, volume, pitch, pitch, 0)],
            )]);
        }
        let mut subs = Vec::with_capacity(children.len());
        for child in children {
            subs.push(self.node(&pkg, child)?);
        }
        match class.as_str() {
            "SoundNodeRandom" => {
                let mut weights = floats(props.raw("Weights"));
                if weights.is_empty() {
                    weights = vec![1.0; subs.len()];
                }
                let mut total = 0.0;
                for weight in weights.iter().take(subs.len()) {
                    total += weight;
                }
                if total == 0.0 {
                    total = 1.0;
                }
                let mut out = Vec::new();
                for (weight, sub) in weights.iter().zip(&subs) {
                    for (alternative, layers) in sub {
                        out.push((weight / total * alternative, layers.clone()));
                    }
                }
                return Ok(out);
            }
            "SoundNodeMixer" => {
                let mut volumes = floats(props.raw("InputVolume"));
                if volumes.is_empty() {
                    volumes = vec![1.0; subs.len()];
                }
                let mut layers = Vec::new();
                for (volume, sub) in volumes.iter().zip(&subs) {
                    let first = sub.first().ok_or("mixer input without sound")?;
                    for &(wave, v, p0, p1, looped) in &first.1 {
                        layers.push((wave, v * volume, p0, p1, looped));
                    }
                }
                layers.truncate(MAX_LAYERS);
                return Ok(vec![(1.0, layers)]);
            }
            _ => {}
        }
        if subs.is_empty() {
            return Ok(Vec::new());
        }
        let mut out = subs.swap_remove(0);
        match class.as_str() {
            "SoundNodeModulator" => {
                let v = (number("VolumeMin") + number("VolumeMax")) / 2.0;
                let (pitch_min, pitch_max) = (number("PitchMin"), number("PitchMax"));
                for (_, layers) in &mut out {
                    for layer in layers {
                        layer.1 *= v;
                        layer.2 *= pitch_min;
                        layer.3 *= pitch_max;
                    }
                }
            }
            "SoundNodeLooping" => {
                for (_, layers) in &mut out {
                    for layer in layers {
                        layer.4 = 1;
                    }
                }
            }
            _ => {}
        }
        Ok(out)
    }

    pub fn cue(&mut self, paths: &[String]) -> Result<Alternatives, String> {
        if paths.len() > 1 {
            let mut out = Vec::new();
            for path in paths {
                for (weight, layers) in self.cue(std::slice::from_ref(path))? {
                    out.push((weight / paths.len() as f64, layers));
                }
            }
            return Ok(out);
        }
        let (pkg, index) = self.reader.find(&paths[0])?;
        let props = self.reader.props(&pkg, index)?;
        let first = match props.get("FirstNode") {
            Some(crate::ue3::Value::Object(reference)) => *reference,
            _ => return Err(format!("{}: no FirstNode", paths[0])),
        };
        let volume = props.number("VolumeMultiplier").unwrap_or(1.0);
        let pitch = props.number("PitchMultiplier").unwrap_or(1.0);
        let mut alternatives = self.node(&pkg, first)?;
        for (_, layers) in &mut alternatives {
            for layer in layers {
                layer.1 *= volume;
                layer.2 *= pitch;
                layer.3 *= pitch;
            }
        }
        Ok(alternatives)
    }

    pub(super) fn wave_cue(&mut self, path: &str, gain: f64) -> Result<Alternatives, String> {
        let (pkg, index) = self.reader.find(path)?;
        if pkg.package.class_of(pkg.package.export(index)) != "SoundNodeWave" {
            return Err(format!("{path}: expected a SoundNodeWave"));
        }
        let mut alternatives = self.node(&pkg, index)?;
        for (_, layers) in &mut alternatives {
            for layer in layers { layer.1 *= gain; }
        }
        Ok(alternatives)
    }

    /// AmbientSoundSimple's single looping wave lives in SoundSlots, not in ChildNodes.
    pub(super) fn ambient_loop(&mut self, actor_path: &str) -> Result<AmbientLoop, String> {
        let (pkg, actor) = self.reader.find(actor_path)?;
        if pkg.package.class_of(pkg.package.export(actor)) != "AmbientSoundSimple" {
            return Err(format!("{actor_path}: expected an AmbientSoundSimple"));
        }
        let actor_props = self.reader.props(&pkg, actor)?;
        let (cue_pkg, cue) = self
            .reader
            .locate(&pkg, object_value(&actor_props, "SoundCueInstance"))?;
        let cue_props = self.reader.props(&cue_pkg, cue)?;
        let (node_pkg, node) = self
            .reader
            .locate(&cue_pkg, object_value(&cue_props, "FirstNode"))?;
        if node_pkg.package.class_of(node_pkg.package.export(node)) != "SoundNodeAmbient" {
            return Err(format!("{actor_path}: expected a SoundNodeAmbient"));
        }
        let node_props = self.reader.props(&node_pkg, node)?;
        let raw_slots = node_props
            .raw("SoundSlots")
            .ok_or_else(|| format!("{actor_path}: ambient node without SoundSlots"))?;
        let slots = props_array(&node_pkg.package.names, raw_slots)?;
        let [slot] = slots.as_slice() else {
            return Err(format!(
                "{actor_path}: expected one ambient sound slot, got {}",
                slots.len()
            ));
        };
        let (wave_pkg, wave) = self.reader.locate(&node_pkg, object_value(slot, "Wave"))?;
        if wave_pkg.package.class_of(wave_pkg.package.export(wave)) != "SoundNodeWave" {
            return Err(format!(
                "{actor_path}: ambient slot does not reference a SoundNodeWave"
            ));
        }
        let pos: [f64; 3] = fixed_value(&actor_props, "Location")
            .and_then(|v| v.try_into().ok())
            .ok_or_else(|| format!("{actor_path}: ambient actor without Location"))?;
        let number = |key| {
            node_props
                .number(key)
                .map(|v| v as f32)
                .ok_or_else(|| format!("{actor_path}: missing {key}"))
        };
        let position = pos.map(|v| v as f32);
        let radii = [number("RadiusMin")?, number("RadiusMax")?];
        let gain = [number("VolumeMin")?, number("VolumeMax")?];
        if !position
            .into_iter()
            .chain(radii)
            .chain(gain)
            .all(f32::is_finite)
            || radii[0] < 0.0
            || radii[1] < radii[0]
            || gain[0] < 0.0
            || gain[1] < gain[0]
        {
            return Err(format!(
                "{actor_path}: invalid ambient location, radii or gain"
            ));
        }
        let wave_props = self.reader.props(&wave_pkg, wave)?;
        // Node gain is applied by the positional controller, not baked in a second time here.
        let volume = wave_props.number("Volume").unwrap_or(1.0)
            * cue_props.number("VolumeMultiplier").unwrap_or(1.0)
            * slot.number("VolumeScale").unwrap_or(1.0);
        let pitch = wave_props.number("Pitch").unwrap_or(1.0)
            * cue_props.number("PitchMultiplier").unwrap_or(1.0)
            * slot.number("PitchScale").unwrap_or(1.0);
        let wave = self.wave(&wave_pkg, wave)?;
        let pitch_min = pitch * node_props.number("PitchMin").unwrap_or(1.0);
        let pitch_max = pitch * node_props.number("PitchMax").unwrap_or(1.0);
        Ok(AmbientLoop {
            position,
            radii,
            gain,
            cue: vec![(1.0, vec![(wave, volume, pitch_min, pitch_max, 1)])],
        })
    }

    /// [(name, tracks)] plus (`name`_8bit, tracks) for the arrangement MN9SoundNode8BitMixer plays with Retro BGM on.
    /// Tracks: intro + looping body with the cue's cross-fade timings (MN9SoundNodeFadeIn/FadeOut).
    pub fn music_entries(
        &mut self,
        name: &str,
        path: &str,
    ) -> Result<Vec<(String, Vec<Track>)>, String> {
        let mut entries = vec![(name.to_owned(), self.music_variant(path, false)?)];
        let eight = self.music_variant(path, true)?;
        if !eight.is_empty() {
            entries.push((format!("{name}_8bit"), eight));
        }
        Ok(entries)
    }

    /// Whether the cue is a BGM (an intro and loop arrangement under MN9SoundNode8BitMixer) for music_entries.
    pub fn is_music(&mut self, path: &str) -> Result<bool, String> {
        let (pkg, index) = self.reader.find(path)?;
        let first = match self.reader.props(&pkg, index)?.get("FirstNode") {
            Some(crate::ue3::Value::Object(reference)) => *reference,
            _ => return Ok(false),
        };
        let (pkg, node) = self.reader.locate(&pkg, first)?;
        Ok(pkg.package.class_of(pkg.package.export(node)) == "MN9SoundNode8BitMixer")
    }

    fn music_variant(&mut self, path: &str, eight: bool) -> Result<Vec<Track>, String> {
        let (pkg, index) = self.reader.find(path)?;
        let first = match self.reader.props(&pkg, index)?.get("FirstNode") {
            Some(crate::ue3::Value::Object(reference)) => *reference,
            _ => return Err(format!("{path}: no FirstNode")),
        };
        let mut tracks = Vec::new();
        self.walk(&pkg, first, (0.0, 0.0), (-1.0, 0.0), 0, 1.0, eight, false, &mut tracks)?;
        Ok(tracks)
    }

    /// Child references are resolved in the cue's own package, like export_audio.py does. MN9SoundNode8BitMixer
    /// plays its second branch with Retro BGM on; outside such a branch the wave names decide ("8bit" if `eight`).
    #[allow(clippy::too_many_arguments)]
    fn walk(
        &mut self,
        cue: &Pkg,
        reference: i32,
        mut fade_in: (f64, f64),
        mut fade_out: (f64, f64),
        mut looped: u32,
        gain: f64,
        eight: bool,
        branch: bool,
        tracks: &mut Vec<Track>,
    ) -> Result<(), String> {
        let (pkg, index) = self.reader.locate(cue, reference)?;
        let class = pkg.package.class_of(pkg.package.export(index)).to_owned();
        let props = self.reader.props(&pkg, index)?;
        let number = |key: &str| props.number(key).unwrap_or(0.0);
        let children = ints(props.raw("ChildNodes"));
        let volumes = floats(props.raw("InputVolume"));
        match class.as_str() {
            "SoundNodeWave" => {
                if branch || pkg.package.object_name(index).to_lowercase().contains("8bit") == eight {
                    let percent = (gain * 100.0).round().clamp(1.0, 255.0) as u32;
                    let flags = looped | if percent == 100 { 0 } else { percent << TRACK_GAIN_SHIFT };
                    tracks.push((self.wave(&pkg, index)?, flags, fade_in, fade_out));
                }
                return Ok(());
            }
            "MN9SoundNode8BitMixer" if children.len() == 2 => {
                let child = children[eight as usize];
                if child != 0 {
                    self.walk(cue, child, fade_in, fade_out, looped, gain, eight, true, tracks)?;
                }
                return Ok(());
            }
            "SoundNodeConcatenator" | "SoundNodeMixer" => {
                let sequence = class == "SoundNodeConcatenator";
                for (k, &child) in children.iter().enumerate() {
                    let first = tracks.len();
                    if child != 0 {
                        let volume = volumes.get(k).copied().unwrap_or(1.0);
                        self.walk(cue, child, fade_in, fade_out, looped, gain * volume, eight, branch, tracks)?;
                    }
                    if sequence && k > 0 && tracks.len() > first {
                        tracks[first].1 |= TRACK_CHAINED;
                    }
                }
                return Ok(());
            }
            "MN9SoundNodeFadeIn" => {
                fade_in = (number("DelayStartFadeInTime"), number("FadeInTime"))
            }
            "MN9SoundNodeFadeOut" => {
                fade_out = (number("DelayStartFadeOutTime"), number("FadeOutTime"))
            }
            "SoundNodeLooping" => looped = TRACK_LOOP,
            _ => {}
        }
        for child in children {
            if child != 0 {
                self.walk(cue, child, fade_in, fade_out, looped, gain, eight, branch, tracks)?;
            }
        }
        Ok(())
    }

    /// (clip, time, cue index) for AnimNotify_Footstep entries.
    fn notifies(&self, foot: i32) -> Result<Vec<(String, f64, i32)>, String> {
        let mut out = Vec::new();
        for path in ANIMSETS {
            let (pkg, index) = self.reader.find(path)?;
            let package = &pkg.package;
            for sequence in ints(self.reader.props(&pkg, index)?.raw("Sequences")) {
                let (props, _) = package.read_object(sequence)?;
                let Some(raw) = props.raw("Notifies") else {
                    continue;
                };
                for notify in props_array(&package.names, raw)? {
                    let Some(crate::ue3::Value::Object(object)) = notify.get("Notify") else {
                        continue;
                    };
                    if *object > 0
                        && package.class_of(package.export(*object)) == "AnimNotify_Footstep"
                    {
                        let name = match props.get("SequenceName") {
                            Some(crate::ue3::Value::Name(name)) => name.clone(),
                            _ => String::new(),
                        };
                        out.push((name, notify.number("Time").unwrap_or(0.0), foot));
                    }
                }
            }
        }
        Ok(out)
    }

    /// MN9A v1 bank.
    pub fn write(
        &self,
        cues: &[(String, Alternatives)],
        music: &[(String, Vec<Track>)],
        notifies: &[(String, f64, i32)],
    ) -> Vec<u8> {
        let name32 = |name: &str| {
            let mut out = [0u8; 32];
            let bytes = &name.as_bytes()[..name.len().min(31)];
            out[..bytes.len()].copy_from_slice(bytes);
            out
        };
        let mut out = b"MN9A".to_vec();
        for value in [if self.localized.is_empty() { 1 } else { 3 }, self.waves.len(), cues.len(), music.len(), notifies.len()] {
            out.extend((value as u32).to_le_bytes());
        }
        for (ogg, duration) in &self.waves {
            out.extend((ogg.len() as u32).to_le_bytes());
            out.extend((*duration as f32).to_le_bytes());
            out.extend(ogg);
            out.resize(out.len() + (4 - ogg.len() % 4) % 4, 0);
        }
        for (name, alternatives) in cues {
            out.extend(name32(name));
            out.extend((alternatives.len() as u32).to_le_bytes());
            for (weight, layers) in alternatives {
                out.extend((*weight as f32).to_le_bytes());
                out.extend((layers.len() as u32).to_le_bytes());
                for &(wave, volume, p0, p1, looped) in layers {
                    out.extend(wave.to_le_bytes());
                    for value in [volume, p0, p1] {
                        out.extend((value as f32).to_le_bytes());
                    }
                    out.extend(looped.to_le_bytes());
                }
            }
        }
        for (name, tracks) in music {
            out.extend(name32(name));
            out.extend((tracks.len() as u32).to_le_bytes());
            for &(wave, looped, fade_in, fade_out) in tracks {
                out.extend(wave.to_le_bytes());
                out.extend(looped.to_le_bytes());
                for value in [fade_in.0, fade_in.1, fade_out.0, fade_out.1] {
                    out.extend((value as f32).to_le_bytes());
                }
            }
        }
        for (clip, time, cue) in notifies {
            out.extend(name32(clip));
            out.extend((*time as f32).to_le_bytes());
            out.extend(cue.to_le_bytes());
        }
        if !self.localized.is_empty() {
            out.extend((self.localized.len() as u32).to_le_bytes());
            for (wave, language, ogg, duration) in &self.localized {
                out.extend(wave.to_le_bytes());
                out.extend(language.to_le_bytes());
                out.extend((ogg.len() as u32).to_le_bytes());
                out.extend((*duration as f32).to_le_bytes());
                out.extend(ogg);
                out.resize(out.len() + (4 - ogg.len() % 4) % 4, 0);
            }
        }
        out
    }

    /// Beck's asphalt landing (add_stomp_audio.js): one more wave and a 'stomp' cue after all others.
    fn add_stomp(&mut self, cues: &mut Vec<(String, Alternatives)>) -> Result<(), String> {
        let (pkg, cue_index) = self.reader.find("MN9Game.Pl01_Foot.MN9_land_Asphalt_Cue")?;
        let package = pkg.package.clone();
        let (cue, _) = package.read_object(cue_index)?;
        let Some(crate::ue3::Value::Object(first)) = cue.get("FirstNode") else {
            return Err("stomp cue without FirstNode".into());
        };
        let (node, _) = package.read_object(*first)?;
        let children = ints(node.raw("ChildNodes"));
        let [wave_index] = children.as_slice() else {
            return Err("stomp cue node must have one child".into());
        };
        if package.class_of(package.export(*wave_index)) != "SoundNodeWave" {
            return Err("stomp cue child is not a SoundNodeWave".into());
        }
        let (props, end) = package.read_object(*wave_index)?;
        let mut r = Reader::new(&package.data, end);
        Bulk::read(&mut r)?;
        let bulk = Bulk::read(&mut r)?;
        if bulk.flags & 51 != 0 {
            return Err("expected inline uncompressed Vorbis bulk".into());
        }
        let ogg = bulk
            .data(&package.data, None)?
            .filter(|ogg| ogg.starts_with(b"OggS"))
            .ok_or("stomp wave without Ogg data")?;
        let wave = self.waves.len() as i32;
        self.waves
            .push((ogg, props.number("Duration").unwrap_or(0.0)));
        let volume = cue.number("VolumeMultiplier").unwrap_or(1.0);
        cues.push((
            "stomp".into(),
            vec![(1.0, vec![(wave, volume, 1.0, 1.0, 0)])],
        ));
        Ok(())
    }
}

extern "C" {
    fn stb_vorbis_decode_memory(
        mem: *const c_uchar,
        len: c_int,
        channels: *mut c_int,
        sample_rate: *mut c_int,
        output: *mut *mut c_short,
    ) -> c_int;
    fn free(pointer: *mut c_void);
}

/// (frames, channels, rate, interleaved PCM)
type Decoded = (u32, u32, u32, Vec<i16>);

/// (frames, channels, rate, interleaved PCM) via the game's stb_vorbis.
fn decode_vorbis(ogg: &[u8]) -> Result<Decoded, String> {
    let (mut channels, mut rate, mut output): (c_int, c_int, *mut c_short) =
        (0, 0, std::ptr::null_mut());
    // SAFETY: stb_vorbis reads `len` bytes from `mem` and stores a malloc'd buffer of frames*channels samples in
    // `output`, which is copied and freed here.
    let frames = unsafe {
        stb_vorbis_decode_memory(
            ogg.as_ptr(),
            ogg.len() as c_int,
            &mut channels,
            &mut rate,
            &mut output,
        )
    };
    if frames <= 0 || output.is_null() || !(1..=2).contains(&channels) {
        if !output.is_null() {
            // SAFETY: allocated by stb_vorbis with malloc.
            unsafe { free(output.cast()) };
        }
        return Err("cannot decode sound".into());
    }
    let count = frames as usize * channels as usize;
    // SAFETY: stb_vorbis returned `frames` frames of `channels` samples.
    let pcm = unsafe { std::slice::from_raw_parts(output, count) }.to_vec();
    // SAFETY: allocated by stb_vorbis with malloc.
    unsafe { free(output.cast()) };
    Ok((frames as u32, channels as u32, rate as u32, pcm))
}

/// src/audio.c audio_speech_cue: dialogue streams from Ogg at run time.
fn speech_cue(name: &str) -> bool {
    ["me01_", "ne01_", "sysv_", "voice_", "ray_explain_"]
        .iter()
        .any(|prefix| name.starts_with(prefix))
        || name == "title_voice"
        || name == "boss_finish_voice"
}

/// MN9A v1 -> v2 (tools/audio_pack.c): every non-speech cue wave stored as PCM, speech and music kept as Ogg.
pub fn pack(
    waves: &[(Vec<u8>, f64)],
    cues: &[(String, Alternatives)],
    music: &[(String, Vec<Track>)],
    notifies: &[(String, f64, i32)],
    v1: &[u8],
) -> Result<Vec<u8>, String> {
    let mut streamed = vec![false; waves.len()];
    for speech in [true, false] {
        for (name, alternatives) in cues {
            if speech_cue(name) == speech {
                for (_, layers) in alternatives {
                    for layer in layers {
                        streamed[layer.0 as usize] = speech;
                    }
                }
            }
        }
    }
    let mut pcm: Vec<Option<Decoded>> = vec![None; waves.len()];
    for (_, alternatives) in cues {
        for (_, layers) in alternatives {
            for layer in layers {
                let wave = layer.0 as usize;
                if pcm[wave].is_none() && !streamed[wave] {
                    pcm[wave] = Some(decode_vorbis(&waves[wave].0)?);
                }
            }
        }
    }
    for (_, tracks) in music {
        if tracks.iter().any(|track| pcm[track.0 as usize].is_some()) {
            return Err("cannot pack audio bank: music shares a decoded wave".into());
        }
    }
    let mut out = b"MN9A".to_vec();
    for value in [if v1.get(4..8) == Some(&3_u32.to_le_bytes()) { 4 } else { 2 }, waves.len(), cues.len(), music.len(), notifies.len()] {
        out.extend((value as u32).to_le_bytes());
    }
    for ((ogg, duration), decoded) in waves.iter().zip(&pcm) {
        let (encoding, payload, meta): (u32, Vec<u8>, [u32; 3]) = match decoded {
            Some((frames, channels, rate, samples)) => (
                1,
                samples.iter().flat_map(|s| s.to_le_bytes()).collect(),
                [*frames, *channels, *rate],
            ),
            None => (0, ogg.clone(), [0; 3]),
        };
        out.extend(encoding.to_le_bytes());
        out.extend((payload.len() as u32).to_le_bytes());
        out.extend((*duration as f32).to_le_bytes());
        for value in meta {
            out.extend(value.to_le_bytes());
        }
        out.extend(&payload);
        out.resize(out.len() + (4 - payload.len() % 4) % 4, 0);
    }
    // Cue, music and notify records are copied unchanged from the v1 bank.
    out.extend(v1_records(v1, waves)?);
    Ok(out)
}

/// The bytes after the wave table of a v1 bank.
fn v1_records<'a>(v1: &'a [u8], waves: &[(Vec<u8>, f64)]) -> Result<&'a [u8], String> {
    let mut at = 24;
    for (ogg, _) in waves {
        at += 8 + ogg.len() + (4 - ogg.len() % 4) % 4;
    }
    v1.get(at..)
        .ok_or_else(|| "truncated audio bank".to_string())
}

/// The Retro Hero DLC's sound bank: RetroBeck_Archetype's cues under the main bank's names (the game prefers them
/// over the main bank's). Footsteps and landings come from MN9RetroPawnSoundGroup in the base game.
pub fn run_retro(context: &Context, out: &str) -> Result<(), String> {
    const DLC: &str = "RetroBeck_Archetype_SF.retrobeck_sound";
    const BASE: &str = "MN9Game.retrobeck_sound";
    let specs = [
        ("foot", format!("{BASE}.MN9_Retro_Foot_Cue")),
        ("land", format!("{BASE}.MN9_Retro_Land_Cue")),
        ("jump", format!("{DLC}.MN9_Retro_Jump_Cue")),
        ("dash0", format!("{DLC}.MN9_Retro_Dash_Cue")),
        ("dash1", format!("{DLC}.MN9_Retro_Dash_Cue")),
        ("dash2", format!("{DLC}.MN9_Retro_Dash_Cue")),
        ("dash_jump", format!("{DLC}.MN9_Retro_Dash_Jump_Cue")),
        ("shot", format!("{DLC}.MN9_Retro_Shot_Cue")),
        ("shot_power", format!("{DLC}.MN9_Retro_Boostshot_Cue")),
        ("climb", format!("{DLC}.MN9_Retro_Up_Cue")),
        ("death", format!("{DLC}.MN9_Retro_Out_Cue")),
        // MN9HangableActor.CatchRetroSe (a propeller hook caught by Retro Beck)
        ("gm29_catch", format!("{BASE}.MN9_Retro_Catch_Cue")),
    ];
    let mut exporter = AudioExporter::new(context);
    let mut cues = Vec::with_capacity(specs.len());
    for (name, path) in &specs {
        cues.push((name.to_string(), exporter.cue(std::slice::from_ref(path))?));
    }
    let v1 = exporter.write(&cues, &[], &[]);
    let packed = pack(&exporter.waves, &cues, &[], &[], &v1)?;
    context.write(out, &packed)
}

/// The main bank: cues, music and footstep notifies of export_audio.py, plus the stomp cue, packed to v2.
pub fn run(context: &Context) -> Result<(), String> {
    let mut exporter = AudioExporter::new(context);
    let specs = main_cues();
    let mut cues = Vec::with_capacity(specs.len() + 2);
    for (name, paths) in &specs {
        cues.push((name.clone(), exporter.cue(paths)?));
    }
    let mut music = Vec::new();
    for (name, path) in MAIN_MUSIC {
        music.extend(exporter.music_entries(name, path)?);
    }
    let foot = specs.iter().position(|(name, _)| name == "foot").unwrap() as i32;
    let notifies = exporter.notifies(foot)?;
    exporter.add_stomp(&mut cues)?;
    let confusion = "MN9Game.Player_SeCommon.MN9_PL_Confusion_LP_Cue".to_owned();
    cues.push(("player_confuse".into(), exporter.cue(&[confusion])?));
    let v1 = exporter.write(&cues, &music, &notifies);
    let packed = pack(&exporter.waves, &cues, &music, &notifies, &v1)?;
    context.write("audio.bin", &packed)
}
