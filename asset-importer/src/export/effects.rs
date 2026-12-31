//! Cascade particle systems -> effects.bin (MN9E v3; v4 adds mesh tangent frames, v5 adds Orbit).

use std::collections::HashMap;
use std::ffi::{c_int, c_void};
use std::rc::Rc;

use super::exporter::{
    class_name, fixed_value, int_array, int_at, name_value, object_value, Exporter, MaterialChain,
    FMT_RGBA8,
};
use super::Context;
use crate::ue3::archetypes::{Archetypes, Pkg};
use crate::ue3::assets::{StaticMesh, Texture};
use crate::ue3::dxt::decode_dxt;
use crate::ue3::package::{props_array, props_struct, Package, Props, Value};
use crate::ue3::resolver::Resolver;

pub type System = (&'static str, &'static [&'static str]);

const SYSTEMS: &[System] = &[
    (
        "shot_power",
        &["MN9Game.Pl01_Effect.Particle.pl01_shell_power"],
    ),
    (
        "boost_power",
        &["MN9Game.Pl01_Effect.Particle.eff_stUp_power"],
    ),
    (
        "boost_speed",
        &["MN9Game.Pl01_Effect.Particle.eff_stUp_speed"],
    ),
    ("boost_armor", &["MN9Game.Effect.eff_stUp_Shield"]),
    ("dash", &["MN9Game.Effect.eff_pl_Kdash"]),
    ("dash_end", &["MN9Game.Effect.eff_pl_dashend"]),
    ("dash_smoke", &["MN9Game.Effect.eff_pl_smoke"]),
    ("shot", &["MN9Game.Pl01_Effect.Particle.pl01_shell"]),
    ("shot_hit", &["MN9Game.Effect.Particle.eff_hit"]),
    (
        "shot_vanish",
        &["MN9Game.Effect.Particle.eff_shell_disappearance"],
    ),
    ("muzzle", &["MN9Game.Effect.eff_pl_MuzzleFlash"]),
    ("swoop", &["MN9Game.Effect.eff_pl_Kfall"]),
    ("swoop_end", &["MN9Game.Pl01_Effect.Particle.pl01_fallend"]),
    (
        "swoop_smoke",
        &["MN9Game.Pl01_Effect.Particle.pl01_fallsmoke"],
    ),
    ("hurt", &["MN9Game.Effect.eff_pl_damage"]),
    ("beck_death", &["MN9Game.Pl01_Effect.Particle.pl01_death"]),
    (
        "beck_appear",
        &["MN9Game.Pl01_Effect.Particle.pl01_start01"],
    ),
    (
        "beck_transform",
        &["MN9Game.Pl01_Effect.Particle.pl01_Transforming"],
    ),
    (
        "backjump_smoke",
        &["MN9Game.Pl01_Effect.Particle.pl01_backjump"],
    ),
    (
        "afterimage",
        &["MN9Game.Pl01_Effect.Particle.pl01_afterimage"],
    ),
    ("call_shot", &["MN9Game.Pl02_Effect.Particle.pl02_shell"]),
    (
        "call_barrier",
        &["MN9Game.Pl02_Effect.Particle.pl02_barrier"],
    ),
    (
        "call_barrier_end",
        &["MN9Game.Pl02_Effect.Particle.pl02_barrier_end"],
    ),
    ("call_dash", &["MN9Game.Pl02_Effect.Particle.pl02_dash"]),
    ("call_jet", &["MN9Game.Pl02_Effect.Particle.pl02_jet"]),
    ("call_death", &["MN9Game.Pl02_Effect.Particle.pl02_death"]),
    ("enemy_bullet", &["MN9Game.Effect.Particle.eff_shell"]),
    ("weak", &["MN9Game.Effect.Particle.eff_zk_weak"]),
    ("death", &["MN9Game.Effect.Particle.eff_death"]),
    ("explode", &["MN9Game.Effect.Particle.eff_Explosion"]),
    (
        "crate_break",
        &["Map10_Tutorial_Persistent00.Gm26_Effect.Particle.Gm_Map06_ContainerBreak"],
    ),
    (
        "eff_blaze_foreground",
        &["Map10_Tutorial_Persistent00.Effect.Particle.eff_blaze_foreground"],
    ),
    (
        "eff_blaze_foreground_hight",
        &["Map10_TUT04.Effect.Particle.eff_blaze_foreground_hight"],
    ),
    (
        "eff_blaze_distant",
        &["Map10_TUT04.Effect.Particle.eff_blaze_distant"],
    ),
    (
        "beck_core",
        &["Map10_Tutorial_Persistent00.Pl01_Effect.Particle.pl01_start00"],
    ),
    (
        "beck_first_jump",
        &["OpDemo_Persistent00.Pl01_Effect.Particle.pl01_FirstJump"],
    ),
    ("enemy_appear", &["MN9Game.Effect.Particle.eff_appears"]),
    (
        "gm11_break",
        &["Map10_Tutorial_Persistent00.Gm11_Effect.Particle.Gm11_bridge_break"],
    ),
    (
        "gm11_fell",
        &["Map10_Tutorial_Persistent00.Gm11_Effect.Particle.Gm11_bridge_fell"],
    ),
    (
        "explode_large",
        &["MN9Game.Effect.Particle.eff_Explosion_large"],
    ),
    ("gm28_mine_fire", &["MN9Game.Effect.Particle.eff_MineFire"]),
    (
        "zk05_shell",
        &["map10_enemy_level03.Zk05_Effect.Particle.zk05_shell"],
    ),
    (
        "landing_smoke",
        &["Map10_Tutorial_Persistent00.Effect.Particle.eff_Landingsmoke"],
    ),
    ("xel_stock", &["MN9Game.Effect.eff_Xel_heal"]),
    (
        "xel_power",
        &["Map10_Tutorial_Persistent00.Effect.eff_Xel_power"],
    ),
    (
        "zk01_muzzle",
        &["Map10_Tutorial_Persistent00.Zk22_Effect.Particle.zk22_MuzzleFlash"],
    ),
    (
        "xel_defense",
        &["Map10_Tutorial_Persistent00.Effect.Particle.eff_Xel_Shield"],
    ),
    ("heal", &["MN9Game.Effect.eff_pl_heal"]),
    ("boss_repair", &["MN9Game.Effect.Particle.eff_BSend_repair"]),
    ("boss_absorb", &["MN9Game.Effect.Particle.pl03_hit"]),
    ("xel_boss", &["MN9Game.Effect.Particle.eff_Xel_boss"]),
    (
        "zk04_detergent",
        &["Map10_Enemy_Level05.Zk04_Effect.Particle.zk04_detergent"],
    ),
    (
        "zk09_barrier",
        &["Map10_Enemy_Level05.Zk09_Effect.Particle.zk09_BeamShutter"],
    ),
    (
        "zk09_laser",
        &["Map10_Enemy_Level05.Zk09_Effect.Particle.zk09_laser"],
    ),
    (
        "zk26_laser",
        &["Map09_Enemy_Lv01.Zk26_Effect.Particle.zk26_wave"],
    ),
    (
        "zk09_omen",
        &["Map10_Enemy_Level05.Zk09_Effect.Particle.zk09_laser_Omen"],
    ),
    ("xel_speed", &["MN9Game.Effect.eff_Xel_speed"]),
    (
        "Gm30_Strongwind4",
        &["Map09_RAT02_Sub02.Gm30_Effect.Particle.Gm30_Strongwind4"],
    ),
    // Placed under Radio Tower's floating platforms and over Aviator's arena updraft (level emitters).
    (
        "Gm15_vernier",
        &["MN9Game.Gm15_Effect.Particle.Gm15_vernier"],
    ),
    (
        "Gm30_Strongwind_boss",
        &["Map09_RAT12.Gm30_Effect.Particle.Gm30_Strongwind_boss"],
    ),
    (
        "eff_InstantDeath",
        &["Map10_TUT05.Effect.Particle.eff_InstantDeath"],
    ),
    // Power Plant placed emitters (level emitters play the system named like their template).
    ("eff_lamp", &["Map06_EGP10.Effect.Particle.eff_lamp"]),
    // The forced battle rooms' alarm lamps (SeqAct_ActorFactoryArchetype emitters).
    (
        "eff_lamp_event",
        &["Map06_EGP06.Effect.Particle.eff_lamp_event"],
    ),
    // Dynatron (Map06_EGP13).
    (
        "bs03_charging",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_charging"],
    ),
    (
        "bs03_rays",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_ElectricRays"],
    ),
    (
        "bs03_rays_origin",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_ElectricRays_origin"],
    ),
    (
        "bs03_bit_break",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_BitBreak"],
    ),
    (
        "bs03_change",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_change"],
    ),
    (
        "bs03_intro",
        &["Map06_EGP_Persistent00.Bs03_Effect.Particle.bs03_introductio"],
    ),
    // MN9Shell_Bs03Barrier's shapes (BarrierParticles by CurrentShapeNo) and BreakParticle.
    (
        "bs03_barrier_tri",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_barrier_tri"],
    ),
    (
        "bs03_barrier_qua",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_barrier_qua"],
    ),
    (
        "bs03_barrier_pen",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_barrier_pen"],
    ),
    (
        "bs03_barrier_hex",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_barrier_hex"],
    ),
    (
        "bs03_barrier_break",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_barrier_break"],
    ),
    // MN9Shell_Bs03ThunderBall's ProjFlightTemplate.
    (
        "bs03_thunder",
        &["Map06_EGP13.Bs03_Effect.Particle.bs03_ElectricRipple"],
    ),
    // Brandish's cameo slash through the Zk16 swarm (SeqAct_ActorFactory_2 / _7).
    (
        "bs07_help_slash",
        &["Map06_EGP_Persistent00.Bs07_Effect.Particle.bs07_HelpSlash"],
    ),
    (
        "eff_InstantDeath_circle",
        &["Map06_EGP10.Effect.Particle.eff_InstantDeath_circle"],
    ),
    ("eff_steam", &["Map06_EGP10.Effect.Particle.eff_steam"]),
    (
        "bs10_cutter",
        &["Map10_Tutorial_Persistent00.Bs10_Effect.Particle.bs10_WaterCutter"],
    ),
    (
        "bs10_spray",
        &["Map10_Tutorial_Persistent00.Bs10_Effect.Particle.bs10_Spray"],
    ),
    (
        "bs10_debris",
        &["Map10_Tutorial_Persistent00.Bs10_Effect.Particle.eff_debris"],
    ),
    (
        "bs10_debris_break",
        &["Map10_Tutorial_Persistent00.Bs10_Effect.Particle.bs10_debris_break"],
    ),
    (
        "bs10_missile_break",
        &["Map10_Tutorial_Persistent00.Bs10_Effect.Particle.Bs10_Missile_break"],
    ),
    (
        "boss_space",
        &["BossKillRoom.Effect.Particle.eff_BSend_space"],
    ),
    (
        "boss_xell",
        &["BossKillRoom.Effect.Particle.eff_BSend_xell"],
    ),
    (
        "ray_finish_space",
        &["BossKillRoom.Pl03_Effect.Particle.pl03_BSend_space"],
    ),
    (
        "ray_finish_start",
        &["BossKillRoom.Pl03_Effect.Particle.pl03_BSend_finish_start"],
    ),
    (
        "ray_finish_end",
        &["BossKillRoom.Pl03_Effect.Particle.pl03_BSend_finish_end"],
    ),
    (
        "ray_finish_flame",
        &["BossKillRoom.Pl03_Effect.Particle.pl03_BSend_flame"],
    ),
    (
        "ray_finish_laser",
        &["BossKillRoom.Pl03_Effect.Particle.pl03_BSend_laser"],
    ),
    (
        "ray_finish_final",
        &["BossKillRoom.Pl03_Effect.Particle.pl03_BSend_laser_final"],
    ),
    (
        "ray_finish_vanish",
        &["BossKillRoom.Pl03_Effect.Particle.pl03_BSend_vanish"],
    ),
    (
        "bs05_missile",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_FootMissile"],
    ),
    (
        "bs05_bullet",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_Bullet_others"],
    ),
    (
        "bs05_gun",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_BulletEffect"],
    ),
    (
        "bs05_hit",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_BulletHit"],
    ),
    (
        "bs05_flash",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_BulletFlash"],
    ),
    (
        "bs05_charge",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_Shot_omen"],
    ),
    (
        "bs05_explosion_omen",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_Explosion_omen"],
    ),
    (
        "bs05_explosion",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_Explosion"],
    ),
    (
        "bs05_jump",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_Jumpfire"],
    ),
    // MN9Bs05Pawn.MissileSmokeEffect
    (
        "bs05_missile_smoke",
        &["Map04_MiB_Persistent00.Bs05_Effect.Particle.bs05_MissileSmoke"],
    ),
    (
        "bs06_missile_break",
        &["Map09_RT_Persistent00.Bs06_Effect.Particle.bs06_Missile_break"],
    ),
    // MN9Bs06MissilePawn.ExplosionLargeTemplate (Bomb(): SetScale 0.75).
    (
        "bs06_explosion_large",
        &["Map09_RT_Persistent00.Bs06_Effect.Particle.bs06_Explosion_large"],
    ),
    // Radio Tower SubSequenceHangable after-middle-boss demo factories.
    (
        "bs06_jet",
        &["Map09_RT_Persistent00.Bs06_Effect.Particle.bs06_jet"],
    ),
    (
        "bs06_remiges",
        &["Map09_RT_Persistent00.Bs06_Effect.Particle.bs06_remiges"],
    ),
    // MN9Bs06Pawn.ContrailEffect and MN9Bs06CameraPawn.JetEffect (src/boss_bs06.h bs06_jet_effects).
    (
        "bs06_contrail",
        &["Map09_RT_Persistent00.Bs06_Effect.Particle.bs06_contrail"],
    ),
    (
        "bs06_drone_jet",
        &["Map09_RT_Persistent00.Effect.Particle.eff_jet"],
    ),
    // Bs06_Archetype.Shell_Bs06SweepGun.ProjFlightTemplate.
    (
        "bs06_sweep_shell",
        &["Map09_RT_Persistent00.Effect.Particle.eff_shell_color"],
    ),
    (
        "zk22_missile",
        &["Map09_RT_Persistent00.Zk22_Effect.Particle.Zk22_Missile"],
    ),
    // Zk03's ZK03_BulletMissile ProjFlightTemplate (every stage's Zk03_Archetype).
    (
        "enemy_missile",
        &["Map11_Enemy_Level02.Effect.Particle.eff_Missile"],
    ),
    (
        "bs08_shell_omen",
        &["Map09_RT_Persistent00.Bs08_Effect.Particle.bs08_shell_Omen"],
    ),
    (
        "gm31_crash",
        &["Map09_RT_Persistent00.Gm31_Effect.Particle.gm31_crash"],
    ),
    (
        "gm01_vernier",
        &["MN9Game.Gm01_Effect.Particle.gm01_vernier"],
    ),
    (
        "bs15_smoke",
        &["Map09_RT_Persistent00.Bs15_Effect.Particle.bs15_BrokenSmoke_one"],
    ),
    // MN9EnemyPawn.BadStatusFreezeTemplate
    ("enemy_freeze", &["MN9Game.Effect.Particle.eff_freeze"]),
    // MN9Pl01Pawn.StateGetWeapon
    (
        "getweapon1",
        &["MN9Game.Pl01_Effect.Particle.eff_Getweapon01"],
    ),
    (
        "getweapon2",
        &["MN9Game.Pl01_Effect.Particle.eff_Getweapon02"],
    ),
    (
        "zk24_renaturation",
        &["Map04_MiB_Persistent00.Zk24_Effect.Particle.Zk24_renaturation"],
    ),
    (
        "bs07_aura",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_Aura"],
    ),
    // MN9HitController.ProcessShield: a refracting shield's hit spark
    (
        "shield_reflect",
        &["MN9Game.Effect.Particle.eff_Reflection"],
    ),
    (
        "hiw_mic_dash",
        &["Map13_HighWay_Persistent00.Bs04_Effect.Particle.bs04_dash"],
    ),
    (
        "hiw_mic_rain",
        &["Map13_HighWay_Persistent00.Bs04_Effect.Particle.bs04_dash_rain"],
    ),
    ("stage_rain", &["MN9Game.Effect.Particle.eff_rain"]),
    (
        "bs07_cut_line",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_CuttingLine"],
    ),
    (
        "bs07_cut_omen",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_CuttingLine_Omen"],
    ),
    (
        "bs07_fall",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_HelmDivide"],
    ),
    (
        "bs07_help_slash",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_HelpSlash"],
    ),
    (
        "bs07_shock",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_ShockBlade"],
    ),
    (
        "bs07_slide",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_sliding"],
    ),
    (
        "bs07_kick",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_SwopeKick"],
    ),
    (
        "bs07_sword_break",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_weapon_break"],
    ),
    (
        "bs07_sword_hit",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_weapon_damage"],
    ),
    (
        "bs07_sword_repair",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_weapon_repair"],
    ),
    (
        "bs07_whirl",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_Whirlslash"],
    ),
    (
        "bs07_whirl_air",
        &["Map13_HighWay_Persistent00.Bs07_Effect.Particle.bs07_Whirlslash_air"],
    ),
    (
        "hiw_car_cut",
        &["Map13_HighWay_Persistent00.Gm34_Effect.Particle.gm34_cutting"],
    ),
    // SubSeq_BossBattleStartScene.SeqAct_ActorFactory_8: the cut cars' flying halves, fire and smoke
    (
        "bs07_appear_slash",
        &["Map13_HIW09.Bs07_Effect.Particle.bs07_AppearSlash"],
    ),
    ("item_glow", &["MN9Game.Effect.Particle.eff_item"]),
    ("item_one_up", &["MN9Game.Itm_Effect.Particle.Itm07_1up"]),
    (
        "gm15_break",
        &["MN9Game.Gm15_Effect.Particle.Gm15_Floor_break"],
    ),
    ("gm14_oil", &["MN9Game.Gm14_Effect.Particle.gm14_oil"]),
    (
        "gm16_cleavage",
        &["Map11_OIL_Persistent00.Gm16_Effect.Particle.gm16_cleavage"],
    ),
    (
        "gm16_debris",
        &["Map11_OIL_Persistent00.Gm16_Effect.Particle.gm16_debris"],
    ),
    (
        "gm16_aviator_collapse",
        &["Map11_OIL_Persistent00.Gm16_Effect.Particle.Gm16_Collapse"],
    ),
    (
        "gm16_tank",
        &["Map11_OIL_Persistent00.Gm16_Effect.Particle.gm16_explosion_tank"],
    ),
    (
        "bs01_bodyfire_head",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_head"],
    ),
    (
        "bs01_bodyfire_chest",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_chest"],
    ),
    (
        "bs01_bodyfire_chest_demo",
        &["Map05_WWB_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_chest_demo"],
    ),
    (
        "bs01_bodyfire_hip",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_hip"],
    ),
    (
        "bs01_bodyfire_arm",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_arm"],
    ),
    (
        "bs01_bodyfire_hand",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_hand"],
    ),
    (
        "bs01_bodyfire_leg",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_leg"],
    ),
    (
        "bs01_bodyfire_hellfire",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_hellfire"],
    ),
    (
        "bs01_bodyfire_hit",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_bodyfire_hit"],
    ),
    (
        "bs01_crash",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_crash"],
    ),
    (
        "bs01_elbow",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_elbow"],
    ),
    (
        "bs01_explosion",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_Explosion"],
    ),
    (
        "bs01_explosion_charge",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_Explosion_charge"],
    ),
    (
        "bs01_fallend",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_fallend"],
    ),
    (
        "bs01_firedash",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_FireDash"],
    ),
    (
        "bs01_firepillar",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_FirePillar"],
    ),
    (
        "bs01_flamehit",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_FlameHit"],
    ),
    (
        "bs01_hellfire",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_hellfire"],
    ),
    (
        "bs01_hellfire_charge",
        &["Map11_OIL_Persistent00.Bs01_Effect.Particle.bs01_hellfire_charge"],
    ),
    (
        "zk10_flame",
        &["Map11_OIL_Persistent00.Zk10_Effect.Particle.zk10_flame"],
    ),
    (
        "zk10_omen",
        &["Map11_OIL_Persistent00.Zk10_Effect.Particle.zk10_flame_Omen"],
    ),
    (
        "zk11_fireball",
        &["Map11_OIL_Persistent00.Zk11_Effect.Particle.zk11_FireBall"],
    ),
    (
        "zk11_hit",
        &["Map11_OIL_Persistent00.Zk11_Effect.Particle.zk11_hit"],
    ),
    (
        "zk11_muzzle",
        &["Map11_OIL_Persistent00.Zk11_Effect.Particle.zk11_MuzzleFlash"],
    ),
    (
        "zk12_armor",
        &["Map11_OIL_Persistent00.Zk12_Effect.Particle.zk12_armour_break"],
    ),
    (
        "zk12_bomb",
        &["Map11_OIL_Persistent00.Zk12_Effect.Particle.Zk12_Bomb"],
    ),
    (
        "zk12_bomb_break",
        &["Map11_OIL_Persistent00.Zk12_Effect.Particle.zk12_bomb_break"],
    ),
    (
        "zk12_pillar",
        &["Map11_OIL_Persistent00.Zk12_Effect.Particle.zk12_FirePillar"],
    ),
    // MN9Zk23Pawn.ProjDashOmenEffect: the dust while it tackles
    (
        "zk23_dash",
        &["Map04_Enemy_Level01.Zk23_Effect.Particle.zk23_DashOmen"],
    ),
    (
        "zk31_attack",
        &["Map12_Enemy_Level03.Zk31_Effect.Particle.Zk31_Attack"],
    ),
    (
        "zk31_chaff",
        &["Map12_Enemy_Level03.Zk31_Effect.Particle.zk31_Chaff"],
    ),
    (
        "zk32_jet",
        &["Map12_WH_Persistent00.Zk32_Effect.Particle.zk32_jet"],
    ),
    (
        "zk33_armor",
        &["Map12_Enemy_Level01.Zk33_Effect.Particle.Zk33_BrokenArmor"],
    ),
    (
        "bs08_shell",
        &["Map12_WH_Persistent00.Bs08_Effect.Particle.bs08_shell"],
    ),
    (
        "bs08_shell_mad",
        &["Map12_WH_Persistent00.Bs08_Effect.Particle.bs08_shell_conf"],
    ),
    (
        "bs08_spark",
        &["Map12_WH_Persistent00.Bs08_Effect.Particle.bs08_spark"],
    ),
    (
        "bs08_beacon",
        &["Map12_WH_Persistent00.Bs08_Effect.Particle.bs08_beacon"],
    ),
    (
        "bs08_sharpshoot",
        &["Map12_WH_Persistent00.Bs08_Effect.Particle.bs08_sharpshoot"],
    ),
    (
        "bs08_appear",
        &["Map12_WH_Persistent00.Bs08_Effect.Particle.bs08_appearOmen_true"],
    ),
    (
        "bs08_appear_fake",
        &["Map12_WH_Persistent00.Bs08_Effect.Particle.bs08_appearOmen_fake"],
    ),
    (
        "bs08_blurring",
        &["Map12_WH_Persistent00.Bs08_Effect.Particle.bs08_blurring"],
    ),
    ("player_confuse", &["MN9Game.Effect.Particle.eff_confusion"]),
    (
        "zk17_electrification",
        &["Map06_Enemy_Level03.Zk17_Effect.Particle.zk17_electrification"],
    ),
    (
        "zk17_shell",
        &["Map06_Enemy_Level03.Zk17_Effect.Particle.zk17_shell"],
    ),
    (
        "zk17_omen",
        &["Map06_Enemy_Level03.Zk17_Effect.Particle.zk17_shell_Omen"],
    ),
    (
        "zk18_marble",
        &["Map06_Enemy_Level03.Zk18_Effect.Particle.zk18_Electric_Lump"],
    ),
    (
        "zk18_shell",
        &["Map06_Enemy_Level03.Zk18_Effect.Particle.zk18_Electric_shell"],
    ),
    (
        "spw01_headfire",
        &["MN9Game.Spw01_Effect.Particle.spw01_headfire"],
    ),
    (
        "spw01_charge",
        &["MN9Game.Spw01_Effect.Particle.spw01_Explosion_charge"],
    ),
    (
        "spw01_blast",
        &["MN9Game.Spw01_Effect.Particle.spw01_Explosion"],
    ),
    (
        "spw01_overheat",
        &["MN9Game.Spw01_Effect.Particle.spw01_Explosion_after"],
    ),
    (
        "spw02_shell",
        &["MN9Game.Spw02_Effect.Particle.spw02_iceshell"],
    ),
    ("spw02_hit", &["MN9Game.Spw02_Effect.Particle.spw02_icehit"]),
    (
        "spw02_muzzle",
        &["MN9Game.Spw02_Effect.Particle.spw02_MuzzleFlash"],
    ),
    ("spw04_spin", &["MN9Game.Spw04_Effect.Particle.spw04_spin"]),
    (
        "spw04_armor",
        &["MN9Game.Spw04_Effect.Particle.spw04_Armer"],
    ),
    // MN9Shell_Spw04Tackle HitEffect / CriticalHitEffect
    ("spw04_hit", &["MN9Game.Spw04_Effect.Particle.spw04_hit"]),
    (
        "spw04_hit_critical",
        &["MN9Game.Spw04_Effect.Particle.spw04_hit_critical"],
    ),
    (
        "spw03_shot",
        &["MN9Game.Spw03_Effect.Particle.spw03_BitShot"],
    ),
    (
        "spw03_break",
        &["MN9Game.Spw03_Effect.Particle.spw03_BitBreak"],
    ),
    (
        "spw03_rays",
        &["MN9Game.Spw03_Effect.Particle.spw03_ElectricRays"],
    ),
    (
        "spw03_bit",
        &["MN9Game.Spw03_Effect.Particle.spw03_ElectricRays_origin"],
    ),
    (
        "spw03_origin",
        &["MN9Game.Spw03_Effect.Particle.spw03_ElectricRays_origin"],
    ),
    (
        "spw05_shell",
        &[
            "MN9Game.Spw05_Effect.Particle.spw05_shell",
            "MN9Game.Spw05_Effect.Particle.spw05_BulletSmoke",
        ],
    ),
    (
        "spw05_stuck",
        &["MN9Game.Spw05_Effect.Particle.spw05_BulletHit"],
    ),
    (
        "spw05_explosion",
        &["MN9Game.Spw05_Effect.Particle.spw05_Explosion"],
    ),
    (
        "spw05_muzzle",
        &["MN9Game.Spw05_Effect.Particle.spw05_MuzzleFlash"],
    ),
    (
        "spw06_propeller",
        &["MN9Game.Spw06_Effect.Particle.spw06_iceshell"],
    ),
    ("spw06_spin", &["MN9Game.Spw06_Effect.Particle.spw06_spin"]),
    ("spw07_slash", &["MN9Game.Spw07_Effect.Particle.eff_slash"]),
    (
        "spw07_slash_reverse",
        &["MN9Game.Spw07_Effect.Particle.eff_slash_reverse"],
    ),
    (
        "spw07_charge",
        &["MN9Game.Spw07_Effect.Particle.spw07_charge"],
    ),
    (
        "spw07_whirl",
        &["MN9Game.Spw07_Effect.Particle.eff_Whirlslash"],
    ),
    (
        "spw07_fall",
        &["MN9Game.Spw07_Effect.Particle.eff_HelmDivide"],
    ),
    (
        "spw07_shock",
        &["MN9Game.Spw07_Effect.Particle.eff_ShockBlade"],
    ),
    (
        "spw08_shell",
        &["MN9Game.Spw08_Effect.Particle.spw08_shell"],
    ),
    (
        "bs02_waterjet",
        &["Map04_MiB_Persistent00.bs02_Effect.Particle.bs02_WaterJet"],
    ),
    (
        "bs02_spray",
        &["Map04_MiB_Persistent00.bs02_Effect.Particle.bs02_Spray"],
    ),
    (
        "bs02_shell",
        &["Map05_WWB10_Sub02.bs02_Effect.Particle.bs02_shell"],
    ),
    (
        "bs02_middle_flight",
        &["Map05_WWB10_Sub02.bs02_Effect.Particle.bs02_shell"],
    ),
    (
        "bs02_middle_grounding",
        &["Map05_WWB10_Sub02.bs02_Effect.Particle.bs02_shell_grounding"],
    ),
    (
        "bs02_icehammer",
        &["Map04_MiB_Persistent00.bs02_Effect.Particle.bs02_IceHammer_freeze"],
    ),
    (
        "bs02_freezing",
        &["Map04_MiB_Persistent00.bs02_Effect.Particle.Bs02_Freezing"],
    ),
    (
        "enemy_freeze_full",
        &["MN9Game.Effect.Particle.eff_freeze_Full"],
    ),
    ("player_thaw", &["MN9Game.Effect.Particle.eff_freeze_break"]),
    // MN9ComboBallEffect.MoveEffectTemplate
    ("combo_ball", &["MN9Game.Effect.Particle.eff_Combo"]),
    // MN9WaterVolume.EntryEffect / ExitEffect and MN9Pl01Pawn.PlayBubbleEffects (dash in water)
    ("water_dive", &["MN9Game.Effect.Particle.eff_dive"]),
    ("dash_bubble", &["MN9Game.Effect.Particle.eff_DashBubble"]),
    // MN9Gm17IceBlockPawn.BreakEffectTemplate (Water Works ice blocks)
    (
        "ice_break",
        &["Map05_WWB_Persistent00.Gm17_Effect.Particle.Gm17_IceBreak"],
    ),
    // MN9Shell_Bs16Ball (Water Works mid-boss pair): the puck, its wall sparks and the smash flash
    ("bs16_puck", &["Map05_WWB09.Bs16_Effect.Particle.Bs16_puck"]),
    (
        "bs16_spark",
        &["Map05_WWB09.Bs16_Effect.Particle.bs16_spark"],
    ),
    (
        "bs16_smash",
        &["Map05_WWB09.Bs16_Effect.Particle.Bs16_smash"],
    ),
    (
        "bs16_charge",
        &["Map05_WWB09.Bs16_Effect.Particle.bs16_charge"],
    ),
    (
        "bs16_appear",
        &["Map05_WWB09.Effect.Particle.eff_appears_Strong"],
    ),
    ("bs16_jet", &["Map05_WWB09.Bs16_Effect.Particle.bs16_jet"]),
    (
        "bs16_swing",
        &["Map05_WWB09.Bs16_Effect.Particle.Bs16_swinglowering"],
    ),
    (
        "bs16_death",
        &["Map05_WWB09.Effect.Particle.eff_death_MBoss"],
    ),
    // Map05_WWB13's own projectile archetypes. The shared bs02_shell is still used outside this arena.
    (
        "bs02_arena_stay",
        &["Map05_WWB13.bs02_Effect.Particle.bs02_shell"],
    ),
    (
        "bs02_arena_grounding",
        &["Map05_WWB13.bs02_Effect.Particle.bs02_shell_grounding"],
    ),
    (
        "bs02_arena_bound",
        &["Map05_WWB13.bs02_Effect.Particle.bs02_shell_spring"],
    ),
    (
        "bs02_arena_barrage",
        &["Map05_WWB13.bs02_Effect.Particle.Bs02_FreezeBarrage"],
    ),
    // Map05_WWB13's MyWaterJetEffect and Bs02_FreezeBreathFreezing.FreezeBreathTemplate.
    (
        "bs02_arena_waterjet",
        &["Map05_WWB13.bs02_Effect.Particle.bs02_WaterJet"],
    ),
    (
        "bs02_arena_freezing",
        &["Map05_WWB13.bs02_Effect.Particle.Bs02_Freezing"],
    ),
    // Keep the existing omen, Factory support breath, and arena hammer landing names.
    (
        "bs02_breath",
        &["Map05_WWB13.bs02_Effect.Particle.Bs02_FreezeBreath"],
    ),
    (
        "bs02_jet_omen",
        &["Map05_WWB13.bs02_Effect.Particle.bs02_WaterJet_Omen"],
    ),
    (
        "bs02_hammer_break",
        &["Map05_WWB13.bs02_Effect.Particle.bs02_IceHammer_break"],
    ),
    (
        "bs02_hammer_shell",
        &["Map05_WWB13.bs02_Effect.Particle.Bs02_IceHammer"],
    ),
    // MN9Zk13Pawn AppearTemplate, MN9Zk15Armor (armour / crush / growth), MN9Gm17WaterPillarPawn (Zk14's spout)
    (
        "zk13_appear",
        &["Map05_Enemy_Level02.Zk13_Effect.Particle.zk13_appear"],
    ),
    (
        "zk15_armor",
        &["Map05_Enemy_Level02.Zk15_Effect.Particle.zk15_Armor"],
    ),
    (
        "zk15_armor_crush",
        &["Map05_Enemy_Level02.Zk15_Effect.Particle.zk15_Armor_Crush"],
    ),
    (
        "zk15_armor_growth",
        &["Map05_Enemy_Level02.Zk15_Effect.Particle.zk15_Armor_Growth"],
    ),
    (
        "gm17_column",
        &["Map05_Enemy_Level10.Gm17_Effect.Particle.Gm17_WaterColumn"],
    ),
    (
        "gm17_column_freeze",
        &["Map05_Enemy_Level10.Gm17_Effect.Particle.Gm17_WaterColumn_freeze"],
    ),
];

// Distribution slots; must match src/particles.h.
const D_LIFETIME: usize = 0;
const D_SIZE: usize = 1;
const D_VELOCITY: usize = 2;
const D_COLOR: usize = 3;
const D_ALPHA: usize = 4;
const D_SIZE_LIFE: usize = 5;
const D_LOCATION: usize = 6;
const D_SPHERE_RADIUS: usize = 7;
const D_SPHERE_VEL: usize = 8;
const D_CYL_RADIUS: usize = 9;
const D_CYL_HEIGHT: usize = 10;
const D_CYL_VEL: usize = 11;
const D_ROTATION: usize = 12;
const D_ROTATION_RATE: usize = 13;
const D_MESH_ROTATION: usize = 14;
const D_MESH_ROTATION_RATE: usize = 15;
const D_CAMERA_OFFSET: usize = 16;
const D_VEL_LIFE: usize = 17;
const D_ACCEL: usize = 18;
const D_SPAWN_RATE: usize = 19;
const D_START_COLOR: usize = 20;
const D_START_ALPHA: usize = 21;
const D_DYNAMIC: usize = 22;
const D_COUNT: usize = 23;

const F_LOCAL: u32 = 1;
const F_VELOCITY_ALIGN: u32 = 1 << 1;
const F_KILL_ON_DEACTIVATE: u32 = 1 << 2;
const F_VELOCITY_WORLD: u32 = 1 << 3;
const F_SPHERE_SURFACE: u32 = 1 << 4;
const F_CYL_SURFACE: u32 = 1 << 5;
const F_CYL_RADIAL: u32 = 1 << 6;
const F_SPHERE_VELOCITY: u32 = 1 << 7;
const F_CYL_VELOCITY: u32 = 1 << 8;
const F_SIZE_LIFE_X: u32 = 1 << 9;
const F_SIZE_LIFE_Y: u32 = 1 << 10;
const F_SIZE_LIFE_Z: u32 = 1 << 11;
const F_VEL_LIFE_ABSOLUTE: u32 = 1 << 12;
const F_COLOR_FADE: u32 = 1 << 13;
const F_RIBBON: u32 = 1 << 14;
const F_UV_TILE_12: u32 = 1 << 15;
const F_UV_SCROLL_V: u32 = 1 << 16;
const F_UV_SPIN: u32 = 1 << 17;
const F_UV_WORLD_TIME: u32 = 1 << 27;
const F_SHELL_FRESNEL: u32 = 1 << 28;
/// Sample D_SIZE_LIFE with particle age in seconds, not normalized life (FXF_SIZE_LIFE_SECONDS).
const F_SIZE_LIFE_SECONDS: u32 = 1 << 29;
const F_SPHERE_UPPER: u32 = 1 << 30;
const F_AVIATOR_WIND: u32 = 1 << 24;
const F_MESH_LOD: u32 = 1 << 25;
const F_LIVE_SCALE: u32 = 1 << 26;
const F_ROUND: u32 = 1 << 18;
/// Fire and explosion fireballs: the runtime applies the Graphics menu flame opacity.
const F_FIRE: u32 = 1 << 19;
/// ParticleModuleSpawnPerUnit: particles per unit the emitter moves (SpawnPerUnit / UnitScalar), carried in the
/// emitter's scroll field (only SMOKE / UV-scroll materials use that).
const F_SPAWN_PER_UNIT: u32 = 1 << 20;
/// bDelayFirstLoopOnly; otherwise UE3 repeats EmitterDelay at the start of every loop.
const F_DELAY_FIRST_LOOP: u32 = 1 << 23;
const FIRE_MATERIALS: [&str; 6] = [
    "Gm31_flame_m",
    "eff_Explosion3_m",
    "eff_Explosion2_m",
    "eff_Explosion_m",
    "bs01_flame_m",
    "Bs01_blast",
];

const BLEND_TRANSLUCENT: u32 = 0;
const BLEND_ADDITIVE: u32 = 1;
const BLEND_MASKED: u32 = 2;
const BLEND_OPAQUE: u32 = 3;

const MAT_DEFAULT: u32 = 0;
const MAT_FLAME: u32 = 1;
const MAT_SMOKE: u32 = 2;
const MAT_EXPLOSION: u32 = 3;
const MAT_BEAM: u32 = 4;
const MAT_ELECTRIC: u32 = 5;
const MAT_XELL_SPACE: u32 = 6;
const MAT_WEAK_LATTICE: u32 = 7;
const MAT_WEAK_BURST: u32 = 8;
const MAT_STRAND: u32 = 9;
const MAT_CUTOUT: u32 = 10;
const MAT_PYRO_WALL: u32 = 11;
const MAT_DIFFUSION: u32 = 12;
const MAT_RAY_WAVE: u32 = 13;
const MAT_RAY_ICE: u32 = 14;
const MAT_RAY_CLOAK_FLASH: u32 = 15;
const MAT_UPDRAFT: u32 = 16;
const MAT_TRINITY_XEL: u32 = 17;
const MAT_BS02_GROUND_ICE: u32 = 18;
const MAT_BS16_PUCK: u32 = 19;
const MAT_RAY_SPACE: u32 = 20;
const MAT_RAY_BEAM: u32 = 21;
/// bs03_barrier_m's stand-in: base alpha and alpha per unit of distortion strength (0..255 scale).
const GLINT_FLOOR: f64 = 25.0;
const GLINT_GAIN: f64 = 0.6;
/// MAT_CUTOUT texels: red * alpha >= CUTOUT_CLIP is the original clip.
const CUTOUT_CLIP: f64 = 0.1;
const ST_UP_OPACITY: f64 = 0.05;

fn bs02_spray_smoke(system: &str, material: &str) -> bool {
    matches!(system, "bs02_arena_barrage" | "bs02_arena_freezing") && material == "bs02_smoke_m"
}

const ALPHA_FROM_RED: [&str; 8] = [
    "eff_jumpsmoke_m",
    "eff_smoke_m",
    "bs06_smoke_m",
    "eff_slash_m",
    "eff_raindrop_m",
    "spw07_spin_m",
    "pl03_attack_m",
    // DXT1 without alpha: its OpacityMask is the column's red channel.
    "zk52_WaterColumn_m",
];
/// pl03_attack_m colour = lerp(dynamic RGB, particle colour, eff_lamp * 0.7); eff_lamp averaged.
const CLAW_TEX_MIX: f64 = 0.35;
const DYNAMIC_SAMPLES: usize = 16;
const MAX_BURSTS: usize = 4;
const TEXTURE_SIZE: u32 = 128;
const ITEM_GLOW_ALPHA: f64 = 10.0 * 10.0;
const HDR_SPILL: f64 = 0.14;
/// eff_lamp beam cone width (mesh Y) relative to its StartSize.
const LAMP_BEAM_WIDTH: f64 = 0.35;

fn material_kind(name: &str) -> u32 {
    match name {
        "Gm31_flame_m" => MAT_FLAME,
        "bs01_flame_m" => MAT_PYRO_WALL,
        "eff_LongSmoke_m" => MAT_SMOKE,
        "eff_Explosion3_m" => MAT_EXPLOSION,
        "zk09_BeamShutter_m" | "zk09_laser_m" => MAT_BEAM,
        "eff_electric_m" | "bs03_BeamShutter_m" => MAT_ELECTRIC,
        "eff_xellgroup" => MAT_XELL_SPACE,
        "pl03_BSend_m" => MAT_RAY_SPACE,
        _ => MAT_DEFAULT,
    }
}

fn bs02_grounding(system: &str) -> bool {
    matches!(system, "bs02_middle_grounding" | "bs02_arena_grounding")
}

fn ray_cloak_flash(system: &str, material: &str) -> bool {
    system == "ray_w08_fade" && material == "eff_stUp_m"
}

/// `distortion|gradation|noise`, case-insensitive.
fn skip_texture(name: &str) -> bool {
    let lower = name.to_lowercase();
    ["distortion", "gradation", "noise"]
        .iter()
        .any(|w| lower.contains(w))
}

/// `_N[A-Z]?$`
fn normal_map(name: &str) -> bool {
    let b = name.as_bytes();
    let n = b.len();
    (n >= 2 && &b[n - 2..] == b"_N")
        || (n >= 3 && &b[n - 3..n - 1] == b"_N" && b[n - 1].is_ascii_uppercase())
}

fn floats(raw: Option<&[u8]>) -> Vec<f64> {
    let Some(raw) = raw.filter(|r| r.len() >= 4) else {
        return Vec::new();
    };
    let n = int_at(raw, 0).max(0) as usize;
    (0..n)
        .map(|k| f32::from_le_bytes(raw[4 + 4 * k..8 + 4 * k].try_into().unwrap()) as f64)
        .collect()
}

fn truthy(props: &Props, key: &str) -> bool {
    match props.get(key) {
        Some(Value::Bool(b)) => *b,
        Some(Value::Int(v)) => *v != 0,
        Some(Value::Byte(v)) => *v != 0,
        Some(Value::Float(v)) => *v != 0.0,
        Some(Value::Object(v)) => *v != 0,
        Some(_) => true,
        None => false,
    }
}

fn flag_or(props: &Props, key: &str, default: bool) -> bool {
    match props.get(key) {
        None => default,
        Some(_) => truthy(props, key),
    }
}

/// UE3 FRawDistribution baked lookup table.
pub(super) struct Distribution {
    op: f64,
    chunk: usize,
    time_scale: f64,
    start_time: f64,
    table: Vec<f64>,
    dims: usize,
}

impl Distribution {
    pub(super) fn of(value: Option<&Value>) -> Option<Self> {
        let Some(Value::Distribution(d, dims)) = value else {
            return None;
        };
        let dims = *dims as usize;
        Some(Self {
            op: d.number("Op").unwrap_or(1.0),
            chunk: d
                .number("LookupTableChunkSize")
                .map_or(dims, |c| c as usize),
            time_scale: d.number("LookupTableTimeScale").unwrap_or(0.0),
            start_time: d.number("LookupTableStartTime").unwrap_or(0.0),
            table: floats(d.raw("LookupTable")),
            dims,
        })
    }

    fn entries(&self) -> Vec<&[f64]> {
        let t = self.table.get(2..).unwrap_or(&[]);
        if self.chunk == 0 || t.len() < self.chunk {
            return Vec::new();
        }
        (0..=t.len() - self.chunk)
            .step_by(self.chunk)
            .map(|k| &t[k..k + self.chunk])
            .collect()
    }

    pub(super) fn value(&self, time: f64) -> Vec<f64> {
        let e = self.entries();
        if e.is_empty() {
            return vec![0.0; self.dims];
        }
        let rand = 0.5;
        let t = ((time - self.start_time) * self.time_scale).max(0.0);
        let i = t as usize;
        let a = t - i as f64;
        let e1 = e[i.min(e.len() - 1)];
        let e2 = e[(i + 1).min(e.len() - 1)];
        let v: Vec<f64> = e1.iter().zip(e2).map(|(x, y)| x + (y - x) * a).collect();
        if self.op == 2.0 && v.len() >= 2 * self.dims {
            return (0..self.dims)
                .map(|k| v[k] + (v[self.dims + k] - v[k]) * rand)
                .collect();
        }
        v[..self.dims.min(v.len())].to_vec()
    }
}

// The vertex stream has room for only the varying G of this material's dynamic RGB.
fn ray_wave_dynamic(params: &[Props]) -> Option<(Distribution, f64)> {
    let curve = |index: usize, name: &str| {
        let p = params.get(index)?;
        if name_value(p, "ParamName").as_deref() != Some(name)
            || truthy(p, "bUseEmitterTime")
            || truthy(p, "bSpawnTimeOnly")
        {
            return None;
        }
        Distribution::of(p.get("ParamValue"))
            .filter(|d| d.dims == 1 && d.op == 1.0 && d.chunk == 1 && !d.entries().is_empty())
    };
    let red = curve(0, "R")?;
    let green = curve(1, "G")?;
    let blue = curve(2, "B")?;
    let time = curve(3, "Time")?;
    let pan = time.value(0.0)[0];
    (red.entries().iter().all(|v| v[0] == 1.0)
        && blue.entries().iter().all(|v| v[0] == 0.0)
        && green.entries().iter().all(|v| (0.0..=1.0).contains(&v[0]))
        && time.entries().iter().all(|v| v[0] == pan))
    .then_some((green, pan))
}

const SHELL_TILE: [usize; 2] = [64, 32];

fn shell_ramp_rgba(core: &Distribution, rim: &[Distribution; 3], grid: [u16; 2]) -> Vec<u8> {
    let [tw, th] = SHELL_TILE;
    let [cols, rows] = grid.map(usize::from);
    let frames = cols * rows;
    let width = cols * tw;
    let mut rgba = vec![0; width * rows * th * 4];
    for frame in 0..frames {
        let t = frame as f64 / (frames - 1).max(1) as f64;
        let core = core.value(t);
        let rim = rim.each_ref().map(|d| d.value(t)[0]);
        let tile = frame / cols * th * width + frame % cols * tw;
        for y in 0..th {
            for x in 0..tw {
                // eff_shell_m: lerp(core, rim, pow(1 - saturate(N.V), 0.7)).
                // U is supplied by the mesh renderer; rows are identical within each frame.
                let fresnel = (x as f64 / (tw - 1) as f64).powf(0.7);
                let pixel = (tile + y * width + x) * 4;
                for c in 0..3 {
                    let linear = core[c] + (rim[c] - core[c]) * fresnel;
                    rgba[pixel + c] =
                        (linear.clamp(0.0, 1.0).powf(1.0 / 2.2) * 255.0).round() as u8;
                }
                rgba[pixel + 3] = 255;
            }
        }
    }
    rgba
}

/// (pool offset, entries, dims, random, time scale, start time)
type Dist = (u32, u16, u8, u8, f64, f64);
const NO_DIST: Dist = (0, 0, 0, 0, 0.0, 0.0);

/// A decoded texture mip as RGBA8.
fn decode_mip(t: &Texture, data: &[u8], w: usize, h: usize) -> Result<Vec<u8>, String> {
    Ok(if t.format.starts_with("PF_DXT") {
        decode_dxt(data, w, h, &t.format)
    } else if t.format == "PF_A8R8G8B8" {
        data[..w * h * 4]
            .chunks_exact(4)
            .flat_map(|p| [p[2], p[1], p[0], p[3]])
            .collect()
    } else if t.format == "PF_G8" {
        data[..w * h].iter().flat_map(|&v| [v; 4]).collect()
    } else {
        return Err(format!("unsupported particle texture format {}", t.format));
    })
}

/// One linear texture channel, sampled bilinear with wrapping.
struct Plane {
    w: usize,
    h: usize,
    red: Vec<f64>,
}

impl Plane {
    fn at(&self, u: f64, v: f64) -> f64 {
        let (x, y) = (u * self.w as f64 - 0.5, v * self.h as f64 - 0.5);
        let (x0, y0) = (x.floor(), y.floor());
        let (fx, fy) = (x - x0, y - y0);
        let texel = |dx: f64, dy: f64| {
            let xx = (x0 + dx).rem_euclid(self.w as f64) as usize;
            let yy = (y0 + dy).rem_euclid(self.h as f64) as usize;
            self.red[yy * self.w + xx]
        };
        let top = texel(0.0, 0.0) + (texel(1.0, 0.0) - texel(0.0, 0.0)) * fx;
        let bottom = texel(0.0, 1.0) + (texel(1.0, 1.0) - texel(0.0, 1.0)) * fx;
        top + (bottom - top) * fy
    }
}

/// bs20_laser_m: bake the two tiled red samples at zero UV offset. The original's mask is uniform;
/// the texture product modulates emission, not coverage. MAT_CUTOUT uses green for intensity, with
/// a base glow in place of the original view-dependent term.
fn bs20_laser_rgba(electricity: &Plane, size: usize) -> Vec<u8> {
    let sample = |u: f64, v: f64| {
        let (x, y) = (u - 0.5, v - 0.5);
        electricity.at(0.000796 * x - y + 0.5, x + 0.000796 * y + 0.5)
    };
    let mut rgba = Vec::with_capacity(size * size * 4);
    for y in 0..size {
        for x in 0..size {
            let u = (x as f64 + 0.5) / size as f64;
            let v = (y as f64 + 0.5) / size as f64;
            let detail = sample(u * 4.0, v * 10.0) * sample(u * 3.0, v * 4.0);
            let intensity = ((0.25 + detail) * 0.5 * 255.0).round() as u8;
            rgba.extend_from_slice(&[255, intensity, 0, 255]);
        }
    }
    rgba
}

fn hole_mask_rgba(edge: &Plane, shape: &Plane, size: usize) -> Vec<u8> {
    let mut rgba = Vec::with_capacity(size * size * 4);
    for row in 0..size {
        for column in 0..size {
            let u = (column as f64 + 0.5) / size as f64;
            let v = (row as f64 + 0.5) / size as f64;
            let alpha = (edge.at(u, v) * shape.at(u, v) * 255.0)
                .round()
                .clamp(0.0, 255.0) as u8;
            rgba.extend_from_slice(&[alpha; 4]);
        }
    }
    rgba
}

/// zk10_burning_m's compiled opacity at Time 0: min(100 * edge.r * (smoke.g(uv turned -0.4 rad about (.5, .6)) +
/// smoke.r) * water.r^2, 1), white premultiplied (the particle colour tints it).
fn burning_rgba(
    water: &Plane,
    smoke_r: &Plane,
    smoke_g: &Plane,
    edge: &Plane,
    size: usize,
) -> Vec<u8> {
    let (s, c) = (-0.4f64).sin_cos();
    let mut rgba = Vec::with_capacity(size * size * 4);
    for row in 0..size {
        for column in 0..size {
            let u = (column as f64 + 0.5) / size as f64;
            let v = (row as f64 + 0.5) / size as f64;
            let (du, dv) = (u - 0.5, v - 0.6);
            let swirl = smoke_g.at(c * du - s * dv + 0.5, s * du + c * dv + 0.6) + smoke_r.at(u, v);
            let n = water.at(u, v);
            let opacity = (100.0 * edge.at(u, v) * swirl * n * n).min(1.0);
            rgba.extend_from_slice(&[(opacity * 255.0).round() as u8; 4]);
        }
    }
    rgba
}

#[cfg(test)]
mod burning_tests {
    use super::{burning_rgba, Plane};

    #[test]
    fn burning_mask_multiplies_by_100_and_clamps() {
        let plane = |v: f64| Plane {
            w: 1,
            h: 1,
            red: vec![v],
        };
        // 100 * edge 0.5 * (0.25 + 0.25) * 0.1^2 = 0.25
        assert_eq!(
            burning_rgba(&plane(0.1), &plane(0.25), &plane(0.25), &plane(0.5), 1),
            vec![64; 4]
        );
        assert_eq!(
            burning_rgba(&plane(1.0), &plane(1.0), &plane(1.0), &plane(1.0), 1),
            vec![255; 4]
        );
        assert_eq!(
            burning_rgba(&plane(1.0), &plane(1.0), &plane(1.0), &plane(0.0), 1),
            vec![0; 4]
        );
    }
}

#[cfg(test)]
mod hole_mask_tests {
    use super::{hole_mask_rgba, Plane};

    #[test]
    fn hole_mask_multiplies_red_channels_and_premultiplies_white() {
        let edge = Plane {
            w: 1,
            h: 1,
            red: vec![0.5],
        };
        let shape = Plane {
            w: 1,
            h: 1,
            red: vec![0.25],
        };
        assert_eq!(hole_mask_rgba(&edge, &shape, 2), vec![32; 16]);
    }

    #[test]
    fn hole_mask_has_transparent_edges_without_colored_rectangles() {
        let edge = Plane {
            w: 2,
            h: 2,
            red: vec![0.0, 1.0, 0.0, 1.0],
        };
        let shape = Plane {
            w: 1,
            h: 1,
            red: vec![1.0],
        };
        assert_eq!(
            hole_mask_rgba(&edge, &shape, 2),
            vec![0, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0, 255, 255, 255, 255]
        );
    }
}

struct Module {
    index: i32,
    class: String,
    props: Rc<Props>,
}

struct EmitterDef {
    name: String,
    required: Option<Module>,
    spawn: Option<Module>,
    typedata: Option<Module>,
    modules: Vec<Module>,
}

struct Emitter {
    texture: i32,
    mesh: i32,
    flags: u32,
    blend: u32,
    duration: f64,
    delay: f64,
    loops: i32,
    bursts: Vec<(f64, u32)>,
    dists: [Dist; D_COUNT],
    sub_h: u16,
    sub_v: u16,
    sub_rate: f64,
    kind: u32,
    extra: [i32; 2],
    scroll: f64,
    orbit: [Dist; 3], // offset, initial Euler angles, angular velocity
}

struct EffectMesh {
    vertices: Vec<f32>,
    indices: Vec<u16>,
    basis: Vec<[u8; 8]>, // Optional cooked tangent X and tangent Z (W = handedness).
}

struct Effects<'r> {
    ex: Exporter,
    reader: Archetypes<'r>,
    textures: Vec<(u32, u32, u32, Vec<u8>, u32)>,
    texture_ids: HashMap<String, i32>,
    meshes: Vec<EffectMesh>,
    mesh_ids: HashMap<(String, i32), i32>,
    pool: Vec<f64>,
    emitters: Vec<Emitter>,
    systems: Vec<(String, usize, usize, f64)>,
}

/// A package with the spelling Python keys it by.
fn pkg_of(package: &Rc<Package>) -> Pkg {
    Pkg {
        stem: Rc::from(package.name()),
        package: package.clone(),
    }
}

impl<'r> Effects<'r> {
    fn new(resolver: &Resolver, reader_resolver: &'r Resolver, quality: super::Quality) -> Self {
        Self {
            ex: Exporter::new(resolver, TEXTURE_SIZE, quality),
            reader: Archetypes::new(reader_resolver),
            textures: Vec::new(),
            texture_ids: HashMap::new(),
            meshes: Vec::new(),
            mesh_ids: HashMap::new(),
            pool: Vec::new(),
            emitters: Vec::new(),
            systems: Vec::new(),
        }
    }

    fn resolve(&self, pkg: &Pkg, reference: i32) -> Result<(Pkg, i32), String> {
        if reference > 0 {
            return Ok((pkg.clone(), reference));
        }
        let (p, i) = self.ex.resolve_some(&pkg.package, reference)?;
        Ok((pkg_of(&p), i))
    }

    fn system_emitters(&self, pkg: &Pkg, index: i32) -> Result<Vec<EmitterDef>, String> {
        let sp = self.reader.props(pkg, index)?;
        let mut out = Vec::new();
        let module = |reference: i32| -> Result<Option<Module>, String> {
            if reference <= 0 {
                return Ok(None);
            }
            Ok(Some(Module {
                index: reference,
                class: pkg
                    .package
                    .class_of(pkg.package.export(reference))
                    .to_owned(),
                props: self.reader.props(pkg, reference)?,
            }))
        };
        for ei in int_array(sp.raw("Emitters").unwrap_or(&[])) {
            if ei <= 0 {
                continue;
            }
            let ep = self.reader.props(pkg, ei)?;
            let lods: Vec<i32> = int_array(ep.raw("LODLevels").unwrap_or(&[]))
                .into_iter()
                .filter(|&l| l > 0)
                .collect();
            let Some(&lod) = lods.first() else { continue };
            let lp = self.reader.props(pkg, lod)?;
            if !flag_or(&lp, "bEnabled", true) {
                continue;
            }
            let mut modules = Vec::new();
            for m in int_array(lp.raw("Modules").unwrap_or(&[])) {
                if m > 0 {
                    if let Some(m) = module(m)? {
                        if flag_or(&m.props, "bEnabled", true) {
                            modules.push(m);
                        }
                    }
                }
            }
            out.push(EmitterDef {
                name: name_value(&ep, "EmitterName").unwrap_or_default(),
                required: module(object_value(&lp, "RequiredModule"))?,
                spawn: module(object_value(&lp, "SpawnModule"))?,
                typedata: module(object_value(&lp, "TypeDataModule"))?,
                modules,
            });
        }
        Ok(out)
    }

    fn store_texture(&mut self, key: &str, w: usize, h: usize, rgba: Vec<u8>) -> i32 {
        let mut level = rgba;
        let (mut lw, mut lh) = (w, h);
        let mut levels = Vec::new();
        let mut count = 0;
        loop {
            levels.extend_from_slice(&level);
            count += 1;
            if lw.min(lh) <= 4 {
                break;
            }
            let (nw, nh) = (lw / 2, lh / 2);
            let mut next = vec![0u8; nw * nh * 4];
            for y in 0..nh {
                for x in 0..nw {
                    for c in 0..4 {
                        let at = |yy: usize, xx: usize| level[(yy * lw + xx) * 4 + c] as u16;
                        let s = at(2 * y, 2 * x)
                            + at(2 * y, 2 * x + 1)
                            + at(2 * y + 1, 2 * x)
                            + at(2 * y + 1, 2 * x + 1);
                        next[(y * nw + x) * 4 + c] = ((s + 2) / 4) as u8;
                    }
                }
            }
            level = next;
            lw = nw;
            lh = nh;
        }
        let id = self.textures.len() as i32;
        self.texture_ids.insert(key.to_owned(), id);
        self.textures
            .push((FMT_RGBA8, w as u32, h as u32, levels, count));
        id
    }

    fn align_smoke_textures(&mut self, ids: &mut [i32]) {
        if self.ex.quality != super::Quality::High || ids.len() < 2 {
            return;
        }
        let (_, aw, ah, _, _) = &self.textures[ids[0] as usize];
        let (_, bw, bh, _, _) = &self.textures[ids[1] as usize];
        let (width, height) = ((*aw).max(*bw) as usize, (*ah).max(*bh) as usize);
        // effects_pack_smoke packs noise into smoke.g and requires identical mip layouts.
        // Upsample raw channels separately: RGBA's alpha-weighted resize would destroy masks.
        for id in ids.iter_mut().take(2) {
            let (_, w, h, rgba, _) = &self.textures[*id as usize];
            let (w, h) = (*w as usize, *h as usize);
            if (w, h) == (width, height) {
                continue;
            }
            let key = format!("smoke-pair {} {width} {height}", *id);
            if let Some(&known) = self.texture_ids.get(&key) {
                *id = known;
                continue;
            }
            let mut pixels = vec![0; width * height * 4];
            for channel in 0..4 {
                let plane = crate::image::Image {
                    width: w,
                    height: h,
                    channels: 1,
                    data: rgba[..w * h * 4]
                        .chunks_exact(4)
                        .map(|p| p[channel])
                        .collect(),
                }
                .resize(width, height, crate::image::Filter::Bilinear);
                for (i, value) in plane.data.into_iter().enumerate() {
                    pixels[i * 4 + channel] = value;
                }
            }
            *id = self.store_texture(&key, width, height, pixels);
        }
    }

    #[allow(clippy::too_many_arguments)]
    fn texture(
        &mut self,
        pkg: &Pkg,
        reference: i32,
        blend: &str,
        raw: bool,
        red_alpha: bool,
        opacity: f64,
        clip_above: Option<f64>,
    ) -> Result<i32, String> {
        let (hp, hi) = self.resolve(pkg, reference)?;
        let mut key = format!("{} {hi} {blend} {raw}", hp.stem);
        if red_alpha {
            key += " red";
        }
        if opacity != 1.0 {
            key += &format!(" {opacity:?}");
        }
        if let Some(clip) = clip_above {
            key += &format!(" clip {}", super::exporter::py_round(clip, 4));
        }
        if let Some(&id) = self.texture_ids.get(&key) {
            return Ok(id);
        }
        let t = Texture::read(&hp.package, hi, self.ex.res.cooked())?;
        let name = hp.package.object_name(hi);
        let size = if matches!(
            name,
            "eff_raindrop" | "bs12_BackMonitor_tex" | "eff_electric" | "eff_electricity"
        ) {
            256
        } else if name == "pl03_spw06_search" {
            // A thin masked ring: at 128 its alpha falls under the clip everywhere.
            512
        } else {
            TEXTURE_SIZE
        };
        let size = self.ex.texture_limit(size);
        let (mip, (w, h)) = match t.mip(&hp.package, size)? {
            Some(mip) => {
                let wh = (mip.width as usize, mip.height as usize);
                (decode_mip(&t, &mip.data, wh.0, wh.1)?, wh)
            }
            None => {
                // TMGS_NoMipmaps (bs12_BackMonitor_tex, 1440 x 1080): the single level box-filtered to size x size.
                let full = t
                    .mip(&hp.package, u32::MAX)?
                    .ok_or_else(|| format!("{name}: no mip"))?;
                let (fw, fh) = (full.width as usize, full.height as usize);
                let src = decode_mip(&t, &full.data, fw, fh)?;
                let n = size as usize;
                let mut out = vec![0u8; n * n * 4];
                for y in 0..n {
                    let (y0, y1) = (y * fh / n, ((y + 1) * fh / n).max(y * fh / n + 1));
                    for x in 0..n {
                        let (x0, x1) = (x * fw / n, ((x + 1) * fw / n).max(x * fw / n + 1));
                        let mut sum = [0u32; 4];
                        for sy in y0..y1 {
                            for sx in x0..x1 {
                                for k in 0..4 {
                                    sum[k] += src[(sy * fw + sx) * 4 + k] as u32;
                                }
                            }
                        }
                        let count = ((y1 - y0) * (x1 - x0)) as u32;
                        for k in 0..4 {
                            out[(y * n + x) * 4 + k] = (sum[k] / count) as u8;
                        }
                    }
                }
                (out, (n, n))
            }
        };
        let mut rgba = mip;
        if name == "pl03_spw06_search" {
            // Its alpha channel is empty: the ring's colour is its mask.
            rgba.chunks_exact_mut(4)
                .for_each(|p| p[3] = p[0].max(p[1]).max(p[2]));
        }
        if let Some(clip) = clip_above {
            let limit = clip.powf(1.0 / 2.2) * 255.0;
            for p in rgba.chunks_exact_mut(4) {
                if p[0] as f64 > limit {
                    p.fill(0);
                }
            }
        }
        if red_alpha {
            for p in rgba.chunks_exact_mut(4) {
                p[3] = p[0];
                p[..3].fill(255);
            }
        }
        if !raw {
            if blend == "BLEND_Opaque" {
                rgba.chunks_exact_mut(4).for_each(|p| p[3] = 255);
            }
            let min_alpha = rgba.chunks_exact(4).map(|p| p[3]).min().unwrap_or(255);
            if min_alpha == 255 && blend != "BLEND_Masked" && blend != "BLEND_Opaque" {
                rgba.chunks_exact_mut(4)
                    .for_each(|p| p[3] = p[0].max(p[1]).max(p[2]));
            }
            if blend == "BLEND_Masked" {
                rgba.chunks_exact_mut(4)
                    .for_each(|p| p[3] = if p[3] >= 85 { 255 } else { 0 });
            }
            if opacity != 1.0 {
                rgba.chunks_exact_mut(4)
                    .for_each(|p| p[3] = (p[3] as f64 * opacity).round_ties_even() as u8);
            }
            for p in rgba.chunks_exact_mut(4) {
                for k in 0..3 {
                    p[k] = (p[k] as u16 * p[3] as u16 / 255) as u8;
                }
            }
        }
        if name == "pl03_spw06_search" && w > self.ex.texture_limit(TEXTURE_SIZE) as usize {
            let k = w / TEXTURE_SIZE as usize;
            let (sw, sh) = (w / k, h / k);
            let mut small = vec![0u8; sw * sh * 4];
            for y in 0..sh {
                for x in 0..sw {
                    for c in 0..4 {
                        let mut sum = 0u32;
                        for dy in 0..k {
                            for dx in 0..k {
                                sum += rgba[((y * k + dy) * w + x * k + dx) * 4 + c] as u32;
                            }
                        }
                        small[(y * sw + x) * 4 + c] = (sum / (k * k) as u32) as u8;
                    }
                }
            }
            return Ok(self.store_texture(&key, sw, sh, small));
        }
        Ok(self.store_texture(&key, w, h, rgba))
    }

    /// A stored texture repeated four times along V (bs03_BeamShutter_m).
    fn tiled_v(&mut self, id: i32) -> Result<i32, String> {
        let key = format!("tiled4 {id}");
        if let Some(&tiled) = self.texture_ids.get(&key) {
            return Ok(tiled);
        }
        let (_, w, h, levels, _) = self
            .textures
            .get(id as usize)
            .ok_or("tiled_v: unknown texture")?;
        let (w, h) = (*w as usize, *h as usize);
        let mut repeated = Vec::with_capacity(w * h * 16);
        for _ in 0..4 {
            repeated.extend_from_slice(&levels[..w * h * 4]);
        }
        Ok(self.store_texture(&key, w, h * 4, repeated))
    }

    /// A grey distortion strength map as a pale blue-white layer: alpha grows with the strength.
    fn refraction_glint(&mut self, pkg: &Pkg, reference: i32) -> Result<i32, String> {
        let (hp, hi) = self.resolve(pkg, reference)?;
        let key = format!("glint {} {hi}", hp.stem);
        if let Some(&id) = self.texture_ids.get(&key) {
            return Ok(id);
        }
        let t = Texture::read(&hp.package, hi, self.ex.res.cooked())?;
        let mip = t
            .mip(&hp.package, self.ex.texture_limit(TEXTURE_SIZE))?
            .ok_or_else(|| format!("{}: no mip", t.name))?;
        let (w, h) = (mip.width as usize, mip.height as usize);
        let rgba = decode_mip(&t, &mip.data, w, h)?
            .chunks_exact(4)
            .flat_map(|p| {
                let alpha = (GLINT_FLOOR + p[0] as f64 * GLINT_GAIN).min(255.0);
                // Particle textures are premultiplied.
                let tint = |c: f64| (c * alpha / 255.0) as u8;
                [tint(200.0), tint(235.0), tint(255.0), alpha as u8]
            })
            .collect();
        Ok(self.store_texture(&key, w, h, rgba))
    }

    /// A texture's red channel as linear floats (sRGB decoded unless the texture opts out).
    fn red_channel(&mut self, pkg: &Pkg, reference: i32) -> Result<Plane, String> {
        self.channel(pkg, reference, 0)
    }

    /// One RGBA channel (0..3) of a texture as linear floats, like red_channel.
    fn channel(&mut self, pkg: &Pkg, reference: i32, index: usize) -> Result<Plane, String> {
        self.channel_at_limit(pkg, reference, index, TEXTURE_SIZE)
    }

    fn channel_at_limit(
        &mut self,
        pkg: &Pkg,
        reference: i32,
        index: usize,
        standard_size: u32,
    ) -> Result<Plane, String> {
        let (hp, hi) = self.resolve(pkg, reference)?;
        let t = Texture::read(&hp.package, hi, self.ex.res.cooked())?;
        let mip = t
            .mip(&hp.package, self.ex.texture_limit(standard_size))?
            .ok_or_else(|| format!("{}: no mip", t.name))?;
        let (w, h) = (mip.width as usize, mip.height as usize);
        let srgb = !matches!(t.props.get("SRGB"), Some(Value::Bool(false)));
        let red = decode_mip(&t, &mip.data, w, h)?
            .chunks_exact(4)
            .map(|p| {
                let v = p[index] as f64 / 255.0;
                if srgb && index < 3 {
                    v.powf(2.2)
                } else {
                    v
                }
            })
            .collect();
        Ok(Plane { w, h, red })
    }

    /// Ray's pl03_dash_m / pl03_damage_m / pl03_mantle_m (masked; their noise scroll frozen at Time 0) as one
    /// texture: red = coverage scaled so that red * particle alpha >= CUTOUT_CLIP is the original clip, green =
    /// colour brightness / 2 (rgb = brightness * colour^2 * dynamic RGB).
    fn cutout_texture(&mut self, name: &str, list: &[(Pkg, i32)]) -> Result<i32, String> {
        let key = format!("cutout {name}");
        if let Some(&id) = self.texture_ids.get(&key) {
            return Ok(id);
        }
        let count = if name == "pl03_dash_m" { 4 } else { 5 };
        if list.len() < count {
            return Err(format!("{name}: {} textures", list.len()));
        }
        let mut s: Vec<Plane> = list[..count]
            .iter()
            .map(|(p, v)| self.red_channel(p, *v))
            .collect::<Result<_, _>>()?;
        if name == "pl03_splash_m" {
            s[4] = self.channel(&list[4].0, list[4].1, 3)?;
        }
        let size = if self.ex.quality == super::Quality::High {
            s.iter()
                .map(|p| p.w.max(p.h))
                .max()
                .unwrap_or(TEXTURE_SIZE as usize)
        } else {
            TEXTURE_SIZE as usize
        };
        let mut rgba = Vec::with_capacity(size * size * 4);
        for y in 0..size {
            for x in 0..size {
                let (u, v) = (
                    (x as f64 + 0.5) / size as f64,
                    (y as f64 + 0.5) / size as f64,
                );
                let (coverage, bright) = if name == "pl03_splash_m" {
                    // Compiled splash shader: clip 2 * Alpha * (n0+n1+n2+n2^10) * smoke.r * sonic.a >= .2.
                    let n = s[2].at(u, v);
                    let bright = s[0].at(u, v) + s[1].at(u, v) + n + n.powi(10);
                    (2.0 * bright * s[3].at(u, v) * s[4].at(u, v) / 0.2, bright)
                } else if name == "pl03_mantle_m" {
                    // clip: m * (m * (n + b) + b^5) * shape * alpha * 0.7 >= 0.2
                    let (u2, v2) = (u * 2.0, v * 0.5);
                    let m = s[0].at(u * 0.2, v);
                    let b = s[3].at(u2, v2);
                    let bright = m * (s[1].at(u2, v2) + s[2].at(u2, v2) + b) + b.powi(5);
                    (m * bright * s[4].at(u, v) * 0.7 / 0.2, bright)
                } else {
                    // clip: m * (b^10 + m * n + b) * alpha >= 0.4 (pl03_damage_m: * 2 * smoke >= 0.2)
                    let m = s[0].at(u * 0.3, v * 0.5);
                    let b = s[3].at(u, v);
                    let bright = b.powi(10) + m * (s[1].at(u, v) + s[2].at(u, v)) + b;
                    let coverage = m * bright;
                    if name == "pl03_damage_m" {
                        (coverage * s[4].at(u, v) * 2.0 / 0.2, bright)
                    } else {
                        (coverage / 0.4, bright)
                    }
                };
                let byte = |v: f64| (v.clamp(0.0, 1.0) * 255.0).round() as u8;
                rgba.extend_from_slice(&[byte(coverage * CUTOUT_CLIP), byte(bright / 2.0), 0, 255]);
            }
        }
        Ok(self.store_texture(&key, size, size, rgba))
    }

    /// pl03_ora_m / pl03_particle_m in Ray's finisher: brightness times mask, display-encoded, as a premultiplied
    /// texture. Their noise scroll is frozen: a particle lives at most half a second.
    fn finish_glow_texture(&mut self, name: &str, list: &[(Pkg, i32)]) -> Result<i32, String> {
        let key = format!("finish glow {name}");
        if let Some(&id) = self.texture_ids.get(&key) {
            return Ok(id);
        }
        let particle = name == "pl03_particle_m";
        if list.len() < if particle { 6 } else { 5 } {
            return Err(format!("{name}: {} textures", list.len()));
        }
        let s: Vec<Plane> = list[..5]
            .iter()
            .map(|(p, v)| self.red_channel(p, *v))
            .collect::<Result<_, _>>()?;
        let specks = if particle {
            Some(self.channel(&list[5].0, list[5].1, 3)?)
        } else {
            None
        };
        let size = if self.ex.quality == super::Quality::High {
            256
        } else {
            TEXTURE_SIZE as usize
        };
        let mut rgba = Vec::with_capacity(size * size * 4);
        for y in 0..size {
            for x in 0..size {
                let u = (x as f64 + 0.5) / size as f64;
                let v = (y as f64 + 0.5) / size as f64;
                let mask = s[2].at(u * 0.3, v * 0.5);
                let base = s[3].at(u, v);
                let bright = base.powi(10) + (s[0].at(u, v) + s[1].at(u, v)) * mask + base;
                let mut opacity = mask * s[4].at(u, v);
                if let Some(specks) = &specks {
                    opacity *= specks.at(u * 4.0, v * 5.0) + specks.at(u * 1.5, v * 2.0);
                }
                let light = (bright * opacity).clamp(0.0, 1.0).powf(1.0 / 2.2);
                rgba.extend_from_slice(&[(light * 255.0).round() as u8; 4]);
            }
        }
        Ok(self.store_texture(&key, size, size, rgba))
    }

    /// Texture2D references in a material's native data after its properties.
    fn scanned_textures(p: &Package, index: i32) -> Result<Vec<i32>, String> {
        let e = p.export(index);
        let (_, start) = p.read_object(index)?;
        let mut out = Vec::new();
        let mut off = start;
        while off + 3 < e.offset + e.size {
            let v = int_at(&p.data, off);
            if v != 0
                && -(p.imports.len() as i32) <= v
                && v <= p.exports.len() as i32
                && class_name(p, v) == "Texture2D"
            {
                out.push(v);
            }
            off += 4;
        }
        Ok(out)
    }

    fn antigravity_material(
        &mut self,
        material: &Pkg,
        index: i32,
        pkg: &Pkg,
        em: &EmitterDef,
        system: &str,
    ) -> Result<(Vec<i32>, Dist), String> {
        let raw = em
            .modules
            .iter()
            .find(|m| m.class == "ParticleModuleParameterDynamic")
            .and_then(|m| m.props.raw("DynamicParams"))
            .ok_or("updraft sheet without DynamicParams")?;
        let params = props_array(&pkg.package.names, raw)?;
        let param = |name| {
            params
                .iter()
                .find(|p| name_value(p, "ParamName").as_deref() == Some(name))
                .and_then(|p| Distribution::of(p.get("ParamValue")))
                .filter(|d| !d.entries().is_empty())
                .map(|d| d.value(0.0)[0])
                .ok_or_else(|| format!("{system}: missing sheet parameter {name}"))
        };
        let values = [param("U")?, param("V")?, param("Param3")?];
        let textures = Self::scanned_textures(&material.package, index)?;
        let ids = ["eff_lamp", "water_mask"]
            .into_iter()
            .map(|name| {
                let key = format!("eff_antigravity_m {name} red");
                if let Some(&id) = self.texture_ids.get(&key) {
                    return Ok(id);
                }
                let rf = textures
                    .iter()
                    .copied()
                    .find(|&rf| material.package.object_name(rf) == name)
                    .ok_or_else(|| format!("{system}: eff_antigravity_m without {name}"))?;
                let Plane { w, h, red } = self.channel_at_limit(material, rf, 0, 256)?;
                let rgba = red
                    .into_iter()
                    .flat_map(|v| [(v * 255.0).round() as u8; 4])
                    .collect();
                Ok::<_, String>(self.store_texture(&key, w, h, rgba))
            })
            .collect::<Result<Vec<_>, _>>()?;
        let dist = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
        self.pool.extend(values);
        Ok((ids, dist))
    }

    /// (texture ids, blend, refracts, kind) for a particle material.
    fn material(
        &mut self,
        pkg: &Pkg,
        reference: i32,
        from_mesh: bool,
        system: &str,
        clip_above: Option<f64>,
    ) -> Result<(Vec<i32>, u32, bool, u32), String> {
        let (hp, hi) = self.resolve(pkg, reference)?;
        let mc = self.ex.material_chain(&hp.package, hi)?;
        let name = hp.package.object_name(hi).to_owned();
        if system == "spw06_propeller" && matches!(name.as_str(), "Spw06_Body1" | "Spw06_Blade") {
            let id = self.aviator_blade_texture(&mc, &name)?;
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_DEFAULT));
        }
        let mut kind = material_kind(&name);
        if name == "pl03_splash_m" {
            kind = MAT_CUTOUT;
        }
        if system == "weak" {
            kind = match name.as_str() {
                "eff_stUp_m" => MAT_WEAK_LATTICE,
                "eff_zk02_barrier_omen_m" => MAT_WEAK_BURST,
                _ => kind,
            };
        }
        if system.starts_with("ray_") || system.starts_with("bs01_") || system.starts_with("bs20_")
        {
            kind = match name.as_str() {
                // The claw finisher's specks, Pyrogen's body fire: Gm31_flame_m's erosion shader.
                "bs01_flame_m_test" => MAT_FLAME,
                "pl03_dash_m" | "pl03_damage_m" | "pl03_mantle_m" => MAT_CUTOUT,
                _ => kind,
            };
        }
        let mut blend = mc
            .chain
            .iter()
            .find_map(|link| name_value(&link.props, "BlendMode"))
            .unwrap_or("BLEND_Opaque".into());
        let rain = name == "eff_raindrop_m";
        if rain {
            blend = "BLEND_Masked".into();
        }
        // Texture parameters keep the package they were found in; scanned references are relative to their link.
        let mut refs: Vec<Pkg> = Vec::new();
        let mut ref_ids: Vec<i32> = Vec::new();
        for (_, (p, v)) in &mc.textures.0 {
            refs.push(if Rc::ptr_eq(p, &hp.package) {
                hp.clone()
            } else {
                pkg_of(p)
            });
            ref_ids.push(*v);
        }
        for link in &mc.chain {
            let lp = if Rc::ptr_eq(&link.package, &hp.package) {
                hp.clone()
            } else {
                pkg_of(&link.package)
            };
            for v in Self::scanned_textures(&link.package, link.index)? {
                refs.push(lp.clone());
                ref_ids.push(v);
            }
        }
        let mut list: Vec<(Pkg, i32)> = refs.into_iter().zip(ref_ids).collect();
        if system == "bs16_puck" && name == "Bs10_Gimmick" {
            let texture = |name| {
                list.iter()
                    .find(|(p, v)| p.package.object_name(*v) == name)
                    .ok_or_else(|| format!("{system}: Bs10_Gimmick is missing {name}"))
            };
            let (bp, b) = texture("Base_Boss16Ball")?;
            let (np, n) = texture("NM_Boss16Ball")?;
            let base = self.texture(bp, *b, &blend, false, false, 1.0, None)?;
            // Linear DXT1 normal XYZ; keep the channels raw for tangent-space unpacking.
            let normal = self.texture(np, *n, "BLEND_Opaque", true, false, 1.0, None)?;
            return Ok((vec![base, normal], BLEND_MASKED, false, MAT_BS16_PUCK));
        }
        if matches!(system, "gm47_chip" | "bs13_back") {
            let texture = |name| {
                list.iter()
                    .find(|(p, v)| p.package.object_name(*v) == name)
                    .ok_or_else(|| {
                        format!(
                            "{system}: {name} missing from {}/{}",
                            hp.stem,
                            hp.package.object_name(hi)
                        )
                    })
            };
            if name == "eff_xel_m" {
                // The texture supplies coverage only; Cascade supplies the particle colour.
                let key = "eff_xel_m eff_panel_tex alpha";
                let id = if let Some(&id) = self.texture_ids.get(key) {
                    id
                } else {
                    let (p, v) = texture("eff_panel_tex")?;
                    let mask = self.channel(p, *v, 3)?;
                    let pixels = mask
                        .red
                        .into_iter()
                        .flat_map(|alpha| [(alpha * 255.0).round() as u8; 4])
                        .collect();
                    self.store_texture(key, mask.w, mask.h, pixels)
                };
                return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_DEFAULT));
            }
            if system == "gm47_chip" && name == "gm47_xel_m" {
                // The cube has no authored vertex colours. Use the white-vertex diffuse endpoint
                // (Wall00); the stock particle shader doesn't reproduce its lighting or pulsed emission.
                let (p, v) = texture("T_Colo_A_Wall00")?;
                let id = self.texture(p, *v, "BLEND_Opaque", false, false, 1.0, None)?;
                return Ok((vec![id], BLEND_OPAQUE, false, MAT_DEFAULT));
            }
        }
        if bs02_spray_smoke(system, &name) {
            let key = "bs02 arena smoke opacity";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let (p, v) = list
                    .iter()
                    .find(|(p, v)| p.package.object_name(*v) == "eff_smoke_tex")
                    .ok_or("bs02_smoke_m: missing eff_smoke_tex")?;
                let (tp, tv) = self.resolve(p, *v)?;
                let size = self.ex.texture_limit(TEXTURE_SIZE);
                let (w, h, texels) = self
                    .ex
                    .linear_texels(&tp.package, tv, true, Some(size))?
                    .ok_or("bs02_smoke_m: unsupported eff_smoke_tex format")?;
                // The sprite shader uses decoded red for opacity only; SelectionColor defaults to black.
                // Premultiplied white lets the ordinary particle shader supply only the authored particle tint.
                let rgba = texels
                    .iter()
                    .flat_map(|p| [(p[0] * 255.0).round() as u8; 4])
                    .collect();
                self.store_texture(key, w, h, rgba)
            };
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_DEFAULT));
        }
        if system == "ray_w04_drill" && name == "spw07_spin_m" {
            let key = "Ray W04 drill opacity";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let (p, v) = list
                    .iter()
                    .find(|(p, v)| p.package.object_name(*v) == "eff_electricity")
                    .ok_or("ray_w04_drill: missing eff_electricity mask")?;
                let mask = self.channel_at_limit(p, *v, 0, 256)?;
                // The shader uses linear texture red for opacity only. Store premultiplied white.
                let pixels = mask
                    .red
                    .into_iter()
                    .flat_map(|value| [(value * 255.0).round() as u8; 4])
                    .collect();
                self.store_texture(key, mask.w, mask.h, pixels)
            };
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_DEFAULT));
        }
        if system == "bs06_drone_jet" && name == "zk27_jet_m" {
            let key = "zk27 jet opacity";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let (p, v) = list
                    .iter()
                    .find(|(p, v)| p.package.object_name(*v) == "water_mask")
                    .ok_or("zk27_jet_m: missing water_mask")?;
                let mask = self.red_channel(p, *v)?;
                // The unlit base pass uses water_mask.r only for opacity, not RGB. In the port's
                // premultiplied blend this is white times coverage, tinted by the particle colour.
                // The original has a separate scene distortion pass, not represented by this bake.
                let rgba = mask
                    .red
                    .iter()
                    .flat_map(|alpha| [(alpha * 255.0).round() as u8; 4])
                    .collect();
                self.store_texture(key, mask.w, mask.h, rgba)
            };
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_DEFAULT));
        }
        if name == "pl03_diffusion_m" {
            let key = "pl03 diffusion mask";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let mut mask = |name: &str| {
                    let (p, v) = list
                        .iter()
                        .find(|(p, v)| p.package.object_name(*v) == name)
                        .ok_or_else(|| format!("pl03_diffusion_m: missing {name}"))?;
                    self.red_channel(p, *v)
                };
                let diffusion = mask("pl03_diffusion")?;
                let smoke = mask("eff_smoke_tex")?;
                let size = self.ex.texture_limit(256).min(512) as usize;
                let mut rgba = Vec::with_capacity(size * size * 4);
                for y in 0..size {
                    for x in 0..size {
                        let (u, v) = (
                            (x as f64 + 0.5) / size as f64,
                            (y as f64 + 0.5) / size as f64,
                        );
                        // The cooked mask uses diffusion.r at 2*UV, smoke.r at UV, and particle alpha at draw time.
                        let shape = diffusion.at(2.0 * u, 2.0 * v) * smoke.at(u, v);
                        rgba.extend_from_slice(&[(shape * 255.0).round() as u8, 0, 0, 255]);
                    }
                }
                self.store_texture(key, size, size, rgba)
            };
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_DIFFUSION));
        }
        if name == "bs20_ShockWave_m" {
            // Shader map 4b0b0de7…: uniform texture slots 0 and 1 map to eff_lamp and
            // eff_electricity in the material resource. Slot 2 (water_mask) isn't in the color pass.
            let mut ids = Vec::new();
            for name in ["eff_lamp", "eff_electricity"] {
                let key = format!("bs20 wave linear {name}");
                let id = if let Some(&id) = self.texture_ids.get(&key) {
                    id
                } else {
                    let (p, v) = list
                        .iter()
                        .find(|(p, v)| p.package.object_name(*v) == name)
                        .ok_or_else(|| format!("bs20_ShockWave_m: missing {name}"))?;
                    let mask = self.red_channel(p, *v)?;
                    let rgba = mask
                        .red
                        .iter()
                        .flat_map(|&r| [(r * 255.0).round() as u8; 4])
                        .collect();
                    self.store_texture(&key, mask.w, mask.h, rgba)
                };
                ids.push(id);
            }
            return Ok((ids, BLEND_TRANSLUCENT, false, MAT_RAY_WAVE));
        }
        if name == "bs20_laser_m" && system.starts_with("ray_finish_") {
            let (p, v) = list
                .iter()
                .find(|(p, v)| p.package.object_name(*v) == "eff_electricity")
                .cloned()
                .ok_or("bs20_laser_m: missing eff_electricity")?;
            let id = self.texture(&p, v, &blend, true, false, 1.0, None)?;
            return Ok((vec![id], BLEND_OPAQUE, false, MAT_RAY_BEAM));
        }
        if matches!(name.as_str(), "pl03_ora_m" | "pl03_particle_m") && system.starts_with("ray_finish_") {
            return Ok((
                vec![self.finish_glow_texture(&name, &list)?],
                BLEND_ADDITIVE,
                false,
                MAT_DEFAULT,
            ));
        }
        if name == "bs20_laser_m" {
            let key = "bs20 laser cutout";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let (p, v) = list
                    .iter()
                    .find(|(p, v)| p.package.object_name(*v) == "eff_electricity")
                    .ok_or("bs20_laser_m: missing eff_electricity")?;
                let electricity = self.red_channel(p, *v)?;
                // The detail repeats ten times across the mesh; keep more than the default 128 texels.
                let size = self.ex.texture_limit(256).min(512) as usize;
                self.store_texture(key, size, size, bs20_laser_rgba(&electricity, size))
            };
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_CUTOUT));
        }
        if name == "Gm30_fog_m" {
            if list.len() != 2 {
                return Err(format!(
                    "{name}: expected two texture masks, got {}",
                    list.len()
                ));
            }
            let key = "Gm30_fog_mask";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let first = self.red_channel(&list[0].0, list[0].1)?;
                let second = self.red_channel(&list[1].0, list[1].1)?;
                let size = if self.ex.quality == super::Quality::High {
                    first.w.max(first.h).max(second.w).max(second.h)
                } else {
                    TEXTURE_SIZE as usize
                };
                self.store_texture(key, size, size, hole_mask_rgba(&first, &second, size))
            };
            return Ok((vec![id], BLEND_ADDITIVE, false, MAT_DEFAULT));
        }
        if system == "bs07_aura" && name == "eff_hole_m" {
            let key = "bs07_aura_hole_mask";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let mask = |name: &str| {
                    list.iter()
                        .find(|(package, index)| package.package.object_name(*index) == name)
                        .ok_or_else(|| format!("eff_hole_m: missing {name}"))
                };
                let (edge_package, edge_index) = mask("eff_edge_tex")?;
                let (shape_package, shape_index) = mask("water_mask")?;
                let edge = self.red_channel(edge_package, *edge_index)?;
                let shape = self.red_channel(shape_package, *shape_index)?;
                let size = if self.ex.quality == super::Quality::High {
                    edge.w.max(edge.h).max(shape.w).max(shape.h)
                } else {
                    TEXTURE_SIZE as usize
                };
                self.store_texture(key, size, size, hole_mask_rgba(&edge, &shape, size))
            };
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_DEFAULT));
        }
        if name == "zk10_burning_m" {
            if list.len() != 3 {
                return Err(format!(
                    "{name}: expected three textures, got {}",
                    list.len()
                ));
            }
            let key = "zk10_burning_mask";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let water = self.red_channel(&list[0].0, list[0].1)?;
                let smoke_r = self.red_channel(&list[1].0, list[1].1)?;
                let smoke_g = self.channel(&list[1].0, list[1].1, 1)?;
                let edge = self.red_channel(&list[2].0, list[2].1)?;
                let size = if self.ex.quality == super::Quality::High {
                    water
                        .w
                        .max(water.h)
                        .max(smoke_r.w)
                        .max(smoke_r.h)
                        .max(edge.w)
                        .max(edge.h)
                } else {
                    TEXTURE_SIZE as usize
                };
                self.store_texture(
                    key,
                    size,
                    size,
                    burning_rgba(&water, &smoke_r, &smoke_g, &edge, size),
                )
            };
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_DEFAULT));
        }
        if kind == MAT_RAY_SPACE {
            // The compiled shader samples the fire twice (slot 1) and the gradation once (slot 0).
            let mut ids = Vec::new();
            for wanted in ["spw01_fire", "eff_gradation_tex"] {
                let (p, v) = list
                    .iter()
                    .find(|(p, v)| p.package.object_name(*v) == wanted)
                    .cloned()
                    .ok_or_else(|| format!("{name}: missing {wanted}"))?;
                ids.push(self.texture(&p, v, &blend, true, false, 1.0, None)?);
            }
            return Ok((ids, BLEND_ADDITIVE, false, kind));
        }
        if kind == MAT_CUTOUT {
            return Ok((
                vec![self.cutout_texture(&name, &list)?],
                BLEND_TRANSLUCENT,
                false,
                kind,
            ));
        }
        if kind != MAT_DEFAULT {
            let mut ids = Vec::new();
            for (p, v) in list.iter().take(3) {
                ids.push(self.texture(p, *v, &blend, true, false, 1.0, None)?);
            }
            if kind == MAT_SMOKE {
                self.align_smoke_textures(&mut ids);
            }
            if name == "bs03_BeamShutter_m" {
                if let Some(first) = ids.first_mut() {
                    *first = self.tiled_v(*first)?;
                }
            }
            let mode = if kind == MAT_FLAME || kind == MAT_EXPLOSION {
                BLEND_MASKED
            } else if kind == MAT_ELECTRIC || kind == MAT_XELL_SPACE || kind == MAT_PYRO_WALL {
                BLEND_ADDITIVE
            } else {
                BLEND_TRANSLUCENT
            };
            return Ok((ids, mode, false, kind));
        }
        // Port: the barrier is pure refraction (eff_distortion_tex); shown as a pale glint where it bends light most.
        if name == "bs03_barrier_m" {
            if let Some((p, v)) = list.first().cloned() {
                return Ok((
                    vec![self.refraction_glint(&p, v)?],
                    BLEND_TRANSLUCENT,
                    false,
                    kind,
                ));
            }
        }
        list.sort_by_key(|(p, v)| skip_texture(p.package.object_name(*v)));
        let refracts = list.iter().any(|(p, v)| {
            p.package
                .object_name(*v)
                .to_lowercase()
                .contains("distortion")
        });
        let visible: Vec<&(Pkg, i32)> = list
            .iter()
            .filter(|(p, v)| !skip_texture(p.package.object_name(*v)))
            .collect();
        let not_normal: Vec<&(Pkg, i32)> = visible
            .iter()
            .copied()
            .filter(|(p, v)| !normal_map(p.package.object_name(*v)))
            .collect();
        let visible = if not_normal.is_empty() {
            visible
        } else {
            not_normal
        };
        // pl03_attack_m takes its opacity from PSampler1 (eff_slash); eff_lamp only tints.
        let visible: Vec<&(Pkg, i32)> = if name == "pl03_attack_m" {
            visible
                .into_iter()
                .filter(|(p, v)| p.package.object_name(*v) == "eff_slash")
                .collect()
        } else {
            visible
        };
        if ray_cloak_flash(system, &name) {
            let fallback_key = "ray_w08_fade eff_stUp_m mask";
            let linear_key = "ray_w08_fade eff_stUp_m linear red";
            let ids = if let Some((&fallback, &linear)) = self
                .texture_ids
                .get(fallback_key)
                .zip(self.texture_ids.get(linear_key))
            {
                vec![fallback, linear]
            } else {
                let (p, v) = visible
                    .iter()
                    .copied()
                    .find(|(p, v)| p.package.object_name(*v) == "eff_stUp_mask")
                    .ok_or("ray_w08_fade: eff_stUp_m is missing eff_stUp_mask")?;
                let mask = self.red_channel(p, *v)?;
                // Keep the baked product as a fallback if the runtime shader is unavailable.
                let fallback = mask
                    .red
                    .iter()
                    .flat_map(|&r| [(r * r * 255.0).round() as u8; 4])
                    .collect();
                let linear = mask
                    .red
                    .into_iter()
                    .map(|r| (r * 255.0).round() as u8)
                    .flat_map(|r| [r, r, r, 255])
                    .collect();
                vec![
                    self.store_texture(fallback_key, mask.w, mask.h, fallback),
                    self.store_texture(linear_key, mask.w, mask.h, linear),
                ]
            };
            return Ok((ids, BLEND_TRANSLUCENT, false, MAT_RAY_CLOAK_FLASH));
        }
        // Gm34 car halves (Brandish's entrance): bake them like the level's sunset vehicles instead of showing the
        // first sampler, their emission map.
        let vehicle = mc.chain.iter().find_map(|link| {
            super::exporter::highway::vehicle_surface(link.package.object_name(link.index))
        });
        if let (Some((emission, role)), true) = (vehicle, blend == "BLEND_Opaque") {
            let named = |t: &&&(Pkg, i32)| t.0.package.object_name(t.1).to_string();
            let base = visible
                .iter()
                .find(|t| !named(t).ends_with("_E"))
                .map(|t| (t.0.clone(), t.1));
            let glow = visible
                .iter()
                .find(|t| named(t).ends_with("_E"))
                .map(|t| (t.0.clone(), t.1));
            if let (Some(base), Some(glow)) = (base, glow) {
                let gain = super::exporter::highway::profile("sunset", role);
                let id = self.vehicle_texture(&base, &glow, gain, emission)?;
                return Ok((vec![id], BLEND_TRANSLUCENT, refracts, kind));
            }
        }
        let Some((vp, vv)) = visible.first().map(|t| (t.0.clone(), t.1)) else {
            // bs01_BodyFire (Brandish's cutting lines, Pyrogen's body fire): no texture, BLEND_Additive particle colour.
            let mode = if blend == "BLEND_Additive" {
                BLEND_ADDITIVE
            } else {
                BLEND_TRANSLUCENT
            };
            return Ok((vec![-1], mode, refracts, kind));
        };
        // The lock-on marker masks in both its ring segments (target01) and the brackets with the cross (target00).
        if name == "pl03_spw06_target00_m" && visible.len() >= 2 {
            let (bp, bv) = (visible[1].0.clone(), visible[1].1);
            let ring = self.texture(&vp, vv, &blend, false, false, 1.0, clip_above)?;
            let brackets = self.texture(&bp, bv, &blend, false, false, 1.0, clip_above)?;
            let key = format!("composite {ring} {brackets}");
            let id = match self.texture_ids.get(&key) {
                Some(&id) => id,
                None => {
                    let (_, w, h, a, _) = &self.textures[ring as usize];
                    let (_, bw, bh, b, _) = &self.textures[brackets as usize];
                    if (w, h) != (bw, bh) && self.ex.quality == super::Quality::Standard {
                        return Err(format!("{name}: texture sizes differ"));
                    }
                    let (w, h) = (*w as usize, *h as usize);
                    let resized;
                    let b = if (w, h) != (*bw as usize, *bh as usize) {
                        resized = crate::image::Image::from_rgba(
                            *bw as usize,
                            *bh as usize,
                            b[..(*bw * *bh * 4) as usize].to_vec(),
                        )
                        .resize(w, h, crate::image::Filter::Bilinear)
                        .data;
                        &resized
                    } else {
                        b
                    };
                    let rgba = a[..w * h * 4]
                        .iter()
                        .zip(&b[..w * h * 4])
                        .map(|(x, y)| *x.max(y))
                        .collect();
                    self.store_texture(&key, w, h, rgba)
                }
            };
            return Ok((vec![id], BLEND_TRANSLUCENT, refracts, kind));
        }
        let red_alpha = ALPHA_FROM_RED.contains(&name.as_str())
            || (system == "spw05_shell" && name == "eff_WindFilm_m");
        // Zk40's mesh slots repeat the required module's material, so from_mesh is false there.
        let opacity = if name == "eff_stUp_m"
            && (from_mesh || system == "zk40_noise")
            && !system.starts_with("ray_w08_")
        {
            ST_UP_OPACITY
        } else {
            1.0
        };
        let texture_blend = if name == "pl01_Transforming_m" {
            "BLEND_Opaque"
        } else {
            &blend
        };
        let mut id = if name == "spw07_spin_m" && matches!(system, "spw06_spin" | "spw06_propeller")
        {
            let key = "aviator wind opacity";
            if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let mask = self.red_channel(&vp, vv)?;
                let pixels = mask
                    .red
                    .into_iter()
                    .flat_map(|value| {
                        let a = (value * 255.0).round() as u8;
                        [a; 4]
                    })
                    .collect();
                self.store_texture(key, mask.w, mask.h, pixels)
            }
        } else {
            self.texture(
                &vp,
                vv,
                texture_blend,
                false,
                red_alpha,
                opacity,
                clip_above,
            )?
        };
        if matches!(system, "spw03_bit" | "spw03_origin") && name == "eff_BeamEdge_m" {
            let (_, width, height, pixels, _) = &self.textures[id as usize];
            let (width, height) = (*width as usize, *height as usize);
            let mut glow = pixels[..width * height * 4].to_vec();
            for pixel in glow.chunks_exact_mut(4) {
                pixel[0] = pixel[3];
                pixel[1] = pixel[3];
                pixel[2] = pixel[3];
            }
            id = self.store_texture("spw03_origin_alpha_glow", width, height, glow);
        }
        if system == "ray_w02_shell" && name == "bs02_ice_m" {
            // Keep eff_ice premultiplied for the ordinary translucent fallback. The rim only changes RGB.
            return Ok((vec![id], BLEND_TRANSLUCENT, false, MAT_RAY_ICE));
        }
        let mode = if rain {
            BLEND_MASKED
        } else if blend == "BLEND_Additive" {
            BLEND_ADDITIVE
        } else {
            BLEND_TRANSLUCENT
        };
        if bs02_grounding(system) && name == "bs02_ice02_m" {
            return Ok((vec![id], BLEND_ADDITIVE, false, MAT_BS02_GROUND_ICE));
        }
        Ok((vec![id], mode, refracts, kind))
    }

    fn aviator_blade_texture(
        &mut self,
        material: &MaterialChain,
        name: &str,
    ) -> Result<i32, String> {
        let key = format!("aviator propeller {name}");
        if let Some(&id) = self.texture_ids.get(&key) {
            return Ok(id);
        }
        let (base_pkg, base_ref) = material
            .textures
            .get("Base")
            .ok_or("Aviator blade Base missing")?
            .clone();
        let base = self.texture(
            &pkg_of(&base_pkg),
            base_ref,
            "BLEND_Opaque",
            true,
            false,
            1.0,
            None,
        )?;
        let shade =
            super::character::ambient_cel_shade(&mut self.ex, material)?.map(|v| v.powf(1.0 / 2.2));
        let (_, width, height, rgba, _) = &self.textures[base as usize];
        let (width, height) = (*width as usize, *height as usize);
        // Bake ambient cel lighting; the glass section keeps its authored Base alpha.
        let pixels = rgba[..width * height * 4]
            .chunks_exact(4)
            .flat_map(|p| {
                let alpha = if material.base_name() == "Glass" {
                    p[3]
                } else if p[3] >= 85 {
                    255
                } else {
                    0
                };
                [
                    (f64::from(p[0]) * shade[0] * f64::from(alpha) / 255.0).round() as u8,
                    (f64::from(p[1]) * shade[1] * f64::from(alpha) / 255.0).round() as u8,
                    (f64::from(p[2]) * shade[2] * f64::from(alpha) / 255.0).round() as u8,
                    alpha,
                ]
            })
            .collect();
        Ok(self.store_texture(&key, width, height, pixels))
    }

    /// sRGB(linear(base) * gain + linear(emission) * emission colour), opaque: highway_surface_texture without its
    /// reflection terms.
    fn vehicle_texture(
        &mut self,
        base: &(Pkg, i32),
        glow: &(Pkg, i32),
        gain: [f64; 3],
        emission: [f64; 3],
    ) -> Result<i32, String> {
        let b = self.texture(&base.0, base.1, "BLEND_Opaque", false, false, 1.0, None)?;
        let g = self.texture(&glow.0, glow.1, "BLEND_Opaque", false, false, 1.0, None)?;
        let key = format!("vehicle {b} {g} {gain:?} {emission:?}");
        if let Some(&id) = self.texture_ids.get(&key) {
            return Ok(id);
        }
        let (_, w, h, a, _) = &self.textures[b as usize];
        let (_, gw, gh, e, _) = &self.textures[g as usize];
        if (w, h) != (gw, gh) && self.ex.quality == super::Quality::Standard {
            return Ok(b);
        }
        let (w, h) = (*w as usize, *h as usize);
        let resized;
        let e = if (w, h) != (*gw as usize, *gh as usize) {
            resized = crate::image::Image::from_rgba(
                *gw as usize,
                *gh as usize,
                e[..(*gw * *gh * 4) as usize].to_vec(),
            )
            .resize(w, h, crate::image::Filter::Bilinear)
            .data;
            &resized
        } else {
            e
        };
        let linear = |v: u8| (v as f64 / 255.0).powf(2.2);
        let mut rgba = Vec::with_capacity(w * h * 4);
        for (p, q) in a[..w * h * 4]
            .chunks_exact(4)
            .zip(e[..w * h * 4].chunks_exact(4))
        {
            for c in 0..3 {
                let value = linear(p[c]) * gain[c] + linear(q[c]) * emission[c];
                rgba.push((value.min(1.0).powf(1.0 / 2.2) * 255.0 + 0.5) as u8);
            }
            rgba.push(255);
        }
        Ok(self.store_texture(&key, w, h, rgba))
    }

    /// eff_search_m (Zk34 / Zk36 search lights), from its compiled pixel shader: additive, opacity
    /// min(max((S0(uv*(4,2)+pan) * S0(uv*(4,2)) + 0.1) * Density * S1(uv), 0), 0.7), S0/S1 the two beam falloffs.
    /// The pan is averaged out (S0's mean), so the cone is static.
    fn search_light_texture(&mut self, pkg: &Pkg, material: i32) -> Result<i32, String> {
        let (hp, hi) = self.resolve(pkg, material)?;
        let scanned = Self::scanned_textures(&hp.package, hi)?;
        if scanned.len() < 2 {
            return Err("eff_search_m without its two falloffs".into());
        }
        let mut maps = Vec::new();
        for &reference in &scanned[..2] {
            let (fp, fi) = self.ex.resolve_some(&hp.package, reference)?;
            let t = Texture::read(&fp, fi, self.ex.res.cooked())?;
            let mip = t
                .mip(&fp, TEXTURE_SIZE)?
                .ok_or("search falloff without data")?;
            let (w, h) = (mip.width as usize, mip.height as usize);
            let rgba = decode_dxt(&mip.data, w, h, &t.format);
            maps.push((
                w,
                h,
                rgba.chunks(4)
                    .map(|p| p[0] as f64 / 255.0)
                    .collect::<Vec<f64>>(),
            ));
        }
        let sample = |(w, h, v): &(usize, usize, Vec<f64>), u: f64, t: f64| {
            let x = ((u.rem_euclid(1.0) * *w as f64) as usize).min(w - 1);
            let y = ((t.rem_euclid(1.0) * *h as f64) as usize).min(h - 1);
            v[y * w + x]
        };
        let mean = maps[0].2.iter().sum::<f64>() / maps[0].2.len() as f64;
        const SIZE: usize = 64;
        const DENSITY: f64 = 2.0;
        let mut out = Vec::with_capacity(SIZE * SIZE * 4);
        for y in 0..SIZE {
            for x in 0..SIZE {
                let (u, t) = (
                    (x as f64 + 0.5) / SIZE as f64,
                    (y as f64 + 0.5) / SIZE as f64,
                );
                let n = mean * sample(&maps[0], u * 4.0, t * 2.0) + 0.1;
                let value = (n * DENSITY * sample(&maps[1], u, t)).clamp(0.0, 0.7);
                out.extend_from_slice(&[(value * 255.0 + 0.5) as u8; 4]);
            }
        }
        Ok(self.store_texture("search_light", SIZE, SIZE, out))
    }

    fn item_glow_texture(&mut self, pkg: &Pkg, material: i32) -> Result<i32, String> {
        let (hp, hi) = self.resolve(pkg, material)?;
        let first = Self::scanned_textures(&hp.package, hi)?
            .into_iter()
            .next()
            .ok_or("eff_lamp_m without texture")?;
        let (fp, fi) = self.ex.resolve_some(&hp.package, first)?;
        let t = Texture::read(&fp, fi, self.ex.res.cooked())?;
        let mip = t
            .mip(&fp, TEXTURE_SIZE)?
            .ok_or("item glow falloff without data")?;
        let (w, h) = (mip.width as usize, mip.height as usize);
        let rgba = decode_dxt(&mip.data, w, h, &t.format);
        let column: Vec<f32> = (0..h).map(|y| rgba[(y * w + w / 2) * 4] as f32).collect();
        let mut out = Vec::with_capacity(64 * 64 * 4);
        for k in 0..64 {
            let row = (((1.0 - (k as f64 + 0.5) / 64.0) * h as f64) as usize).min(h - 1);
            let value = (column[row] + 0.5).clamp(0.0, 255.0) as u8;
            for _ in 0..64 {
                out.extend_from_slice(&[value; 4]);
            }
        }
        Ok(self.store_texture("item_glow", 64, 64, out))
    }

    // Keep the existing fallback for other systems that reuse eff_shell_m without its colour parameters.
    fn legacy_shell_texture(&mut self) -> i32 {
        const KEY: &str = "eff_shell_rim";
        if let Some(&id) = self.texture_ids.get(KEY) {
            return id;
        }
        let (w, h) = (128usize, 64usize);
        let core = [1.0, 0.22, 0.0];
        let rim = [0.95, 0.86, 0.36];
        let mut rgba = Vec::with_capacity(w * h * 4);
        for y in 0..h {
            for x in 0..w {
                let s = (x as f64 + 0.5) / (w / 2) as f64 - 1.0;
                let t = (y as f64 + 0.5) / (h / 2) as f64 - 1.0;
                let d = (s * s + t * t).sqrt();
                let alpha = ((1.0 - d) * (h / 2) as f64).clamp(0.0, 1.0);
                let facing = (1.0 - d.min(1.0).powi(2)).sqrt();
                let f = ((1.0 - facing - 0.08) / 0.4).clamp(0.0, 1.0);
                let mix = f * f * (3.0 - 2.0 * f);
                for k in 0..3 {
                    let c = core[k] + (rim[k] - core[k]) * mix;
                    rgba.push((c * alpha * 255.0).round() as u8);
                }
                rgba.push((alpha * 255.0).round() as u8);
            }
        }
        self.store_texture(KEY, w, h, rgba)
    }

    fn shell_texture(
        &mut self,
        package: &Package,
        em: &EmitterDef,
        system: &str,
    ) -> Result<(i32, u16, u16), String> {
        let module = |class: &str| {
            em.modules
                .iter()
                .find(|m| m.class == class)
                .map(|m| &m.props)
        };
        let curve = |value, dims| {
            Distribution::of(value).filter(|d| {
                d.dims == dims && d.chunk == dims && d.op == 1.0 && !d.entries().is_empty()
            })
        };
        let (key, core, [cols, rows]) = if let Some(color) = module("ParticleModuleColorOverLife") {
            ("life", color.get("ColorOverLife"), [8, 4])
        } else {
            (
                "start",
                module("ParticleModuleColor").and_then(|p| p.get("StartColor")),
                [1, 1],
            )
        };
        let core = curve(core, 3).ok_or("eff_shell_m: missing particle RGB")?;
        let raw = module("ParticleModuleParameterDynamic")
            .and_then(|p| p.raw("DynamicParams"))
            .ok_or("eff_shell_m: missing dynamic rim parameters")?;
        let params = props_array(&package.names, raw)?;
        // eff_shell_m uses the first three dynamic channels as rim RGB (the fourth is unused).
        // Sweep's cooked ParamNames are None, so the channels must be read by position.
        let rim = [0, 1, 2].map(|i| curve(params.get(i)?.get("ParamValue"), 1));
        let [Some(r), Some(g), Some(b)] = rim else {
            return Err("eff_shell_m: missing rim RGB curves".into());
        };
        let [w, h] = SHELL_TILE;
        let rgba = shell_ramp_rgba(&core, &[r, g, b], [cols, rows]);
        let id = self.store_texture(
            &format!("{system}_shell_{key}"),
            w * cols as usize,
            h * rows as usize,
            rgba,
        );
        Ok((id, cols, rows))
    }

    /// The baked eff_shell silhouette: eff_Eshell's length (X) and girth (Z) as a quad facing its Y, both windings.
    fn shell_quad(&mut self) -> i32 {
        let key = ("eff_shell_quad".to_string(), -1);
        if let Some(&id) = self.mesh_ids.get(&key) {
            return id;
        }
        let (x, z) = (0.931_f32, 0.478_f32);
        let verts = vec![
            -x, 0.0, -z, 1.0, 1.0, x, 0.0, -z, 0.0, 1.0, x, 0.0, z, 0.0, 0.0, -x, 0.0, z, 1.0, 0.0,
        ];
        let id = self.meshes.len() as i32;
        self.mesh_ids.insert(key, id);
        self.meshes.push(EffectMesh {
            vertices: verts,
            indices: vec![0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2],
            basis: Vec::new(),
        });
        id
    }

    fn zk40_needle_mesh(&mut self) -> i32 {
        let key = ("zk40_needle".to_string(), -1);
        if let Some(&id) = self.mesh_ids.get(&key) {
            return id;
        }
        let mut verts = vec![0.0, -7.0, 0.0, 0.5, 0.5];
        for y in [-2.8, 2.8] {
            for (x, z) in [(6.5, 0.0), (0.0, 6.5), (-6.5, 0.0), (0.0, -6.5)] {
                verts.extend([x, y, z, 0.5, 0.5]);
            }
        }
        verts.extend([0.0, 7.0, 0.0, 0.5, 0.5]);
        let mut indices = Vec::new();
        for i in 1..=4 {
            let next = i % 4 + 1;
            indices.extend([
                0,
                i,
                next,
                i,
                i + 4,
                next,
                next,
                i + 4,
                next + 4,
                9,
                next + 4,
                i + 4,
            ]);
        }
        let id = self.meshes.len() as i32;
        self.mesh_ids.insert(key, id);
        self.meshes.push(EffectMesh {
            vertices: verts,
            indices,
            basis: Vec::new(),
        });
        id
    }

    fn mesh(
        &mut self,
        pkg: &Pkg,
        reference: i32,
        section: Option<usize>,
        with_basis: bool,
        puck_trail: bool,
    ) -> Result<i32, String> {
        let (hp, hi) = self.resolve(pkg, reference)?;
        let mut variant = section.map_or_else(
            || hp.stem.to_string(),
            |s| format!("{} section {s}", hp.stem),
        );
        if with_basis {
            variant.push_str(" basis");
        }
        if puck_trail {
            variant.push_str(" Bs16 smash LOD");
        }
        let key = (variant, hi);
        if let Some(&id) = self.mesh_ids.get(&key) {
            return Ok(id);
        }
        let m = StaticMesh::read(&hp.package, hi)?;
        let verts = m
            .positions
            .iter()
            .zip(&m.uvs)
            .flat_map(|(p, uv)| [p[0], p[1], p[2], uv[0][0], uv[0][1]])
            .collect();
        let id = self.meshes.len() as i32;
        self.mesh_ids.insert(key, id);
        let mut indices = if let Some(section) = section {
            let s = m
                .sections
                .get(section)
                .ok_or("particle mesh section missing")?;
            let start = s.first as usize;
            m.indices
                .get(start..start + s.faces as usize * 3)
                .ok_or("invalid particle mesh indices")?
                .to_vec()
        } else {
            m.indices
        };
        if hp
            .package
            .object_name(hi)
            .eq_ignore_ascii_case("Zk15_DirtyArmor")
            && indices.len() > 900
        {
            // Three independently rotating copies form the translucent cloud. At ~300 triangles each,
            // all three fit in the runtime's per-emitter geometry allowance without raising the frame budget.
            let source: Vec<u32> = indices.iter().map(|&i| u32::from(i)).collect();
            let uv: Vec<f32> = m.uvs.iter().flat_map(|uv| uv[0]).collect();
            let locks = vec![false; m.positions.len()];
            let reduced = meshopt::simplify_with_attributes_and_locks_decoder(
                &source,
                &m.positions,
                &uv,
                &[0.2, 0.2],
                2 * size_of::<f32>(),
                &locks,
                900,
                0.05,
                meshopt::SimplifyOptions::empty(),
                None,
            );
            if reduced.is_empty() || reduced.len() > 1200 {
                return Err(format!(
                    "Zk15 floc LOD outside particle budget: {} triangles",
                    reduced.len() / 3
                ));
            }
            indices = reduced.into_iter().map(|i| i as u16).collect();
        }
        if puck_trail && indices.len() > 132 {
            // Untextured afterimages: keep the original silhouette but fit 30 copies in 4096 vertices.
            // The textured, live puck keeps its original mesh and UVs.
            let source: Vec<u32> = indices.iter().copied().map(u32::from).collect();
            let reduced = meshopt::simplify_sloppy_decoder(&source, &m.positions, 132, 1.0, None);
            if reduced.is_empty() || reduced.len() > 135 {
                return Err(format!(
                    "Bs16 smash LOD outside particle budget: {} triangles",
                    reduced.len() / 3
                ));
            }
            indices = reduced.into_iter().map(|i| i as u16).collect();
        }
        let name = hp.package.object_name(hi);
        let basis = if with_basis || name == "bs20_ShockWave" {
            if m.tangents.len() != m.positions.len() || m.normals.len() != m.positions.len() {
                return Err(format!("{name}: incomplete tangent frame"));
            }
            m.tangents
                .iter()
                .zip(&m.normals)
                .map(|(t, n)| [t[0], t[1], t[2], t[3], n[0], n[1], n[2], n[3]])
                .collect()
        } else {
            Vec::new()
        };
        self.meshes.push(EffectMesh {
            vertices: verts,
            indices,
            basis,
        });
        Ok(id)
    }

    fn dist(&mut self, d: Option<&Value>, scale: f64, turns: bool, srgb: bool) -> Dist {
        let Some(dist) = Distribution::of(d) else {
            return NO_DIST;
        };
        let entries = dist.entries();
        if entries.is_empty() {
            return NO_DIST;
        }
        let k = if turns {
            2.0 * std::f64::consts::PI
        } else {
            scale
        };
        let offset = self.pool.len() as u32;
        for e in &entries {
            for &v in e.iter() {
                self.pool.push(if srgb {
                    v.max(0.0).powf(1.0 / 2.2)
                } else {
                    v * k
                });
            }
        }
        (
            offset,
            entries.len() as u16,
            dist.dims as u8,
            u8::from(dist.op == 2.0),
            dist.time_scale,
            dist.start_time,
        )
    }

    fn orbit(
        &mut self,
        pkg: &Package,
        em: &EmitterDef,
        system: &str,
        flags: u32,
        req: &Props,
    ) -> Result<[Dist; 3], String> {
        let mut out = [NO_DIST; 3];
        if !matches!(system, "bs02_arena_barrage" | "bs02_arena_freezing") {
            return Ok(out);
        }
        let mut modules = em
            .modules
            .iter()
            .filter(|m| m.class == "ParticleModuleOrbit");
        let Some(m) = modules.next() else {
            return Ok(out);
        };
        let p = &m.props;
        if modules.next().is_some()
            || pkg.export(m.index).archetype != 0
            || name_value(p, "ChainMode").as_deref() != Some("EOChainMode_Link")
            || flags & (F_LOCAL | F_RIBBON) != F_LOCAL
            || truthy(req, "bOrbitModuleAffectsVelocityAlignment")
            || !truthy(p, "bSpawnModule")
        {
            return Err(format!(
                "{system}: expected one local-space Link Orbit module"
            ));
        }
        let (own, _) = pkg.read_object(m.index)?;
        let engine = self.reader.package("Engine")?;
        for (i, name) in ["Offset", "Rotation", "RotationRate"]
            .into_iter()
            .enumerate()
        {
            let key = format!("{name}Options");
            let options = p
                .raw(&key)
                .ok_or_else(|| format!("{system}: missing {key}"))?;
            // Unlike distributions, OrbitOptions is still an opaque tagged struct after the archetype merge.
            let names = if own.get(&key).is_some() {
                &pkg.names
            } else {
                &engine.package.names
            };
            let options = props_struct(names, options)?;
            if !truthy(&options, "bProcessDuringSpawn")
                || truthy(&options, "bProcessDuringUpdate")
                || truthy(&options, "bUseEmitterTime")
            {
                return Err(format!("{system}: expected spawn-only Orbit {name}Options"));
            }
            // Cooked instances keep the class LUT when they clear only the Distribution object reference.
            let value = p.get(&format!("{name}Amount"));
            if !Distribution::of(value).is_some_and(|d| {
                d.dims == 3
                    && d.time_scale == 0.0
                    && ((d.op == 1.0 && d.chunk == 3) || (d.op == 2.0 && d.chunk == 6))
                    && !d.entries().is_empty()
            }) {
                return Err(format!("{system}: expected baked Orbit {name} vector"));
            }
            out[i] = self.dist(value, 1.0, i != 0, false);
        }
        Ok(out)
    }

    /// Dynamic parameter samples (channels 0..3) and the scroll value. `claw` is Ray's
    /// pl03_attack_m: its 'Time' (param 3) drives the scroll, so it moves to channel 0,
    /// and the returned colour bakes rgb = lerp(dynamic RGB, ColorOverLife, CLAW_TEX_MIX).
    fn dynamic(
        &mut self,
        module: &Props,
        package: &Package,
        claw: Option<&Distribution>,
    ) -> (Dist, f64, Option<Dist>) {
        let params: Vec<Props> = module
            .raw("DynamicParams")
            .and_then(|raw| props_array(&package.names, raw).ok())
            .unwrap_or_default()
            .into_iter()
            .take(4)
            .collect();
        let value = |k: usize, t: f64| -> f64 {
            params
                .get(k)
                .and_then(|p| Distribution::of(p.get("ParamValue")))
                .map_or(0.0, |d| d.value(t)[0])
        };
        let channels: [usize; 3] = if claw.is_some() { [3, 0, 1] } else { [0, 1, 2] };
        let at = |s: usize| s as f64 / (DYNAMIC_SAMPLES - 1) as f64;
        let table = (
            DYNAMIC_SAMPLES as u16,
            3,
            0,
            (DYNAMIC_SAMPLES - 1) as f64,
            0.0,
        );
        let offset = self.pool.len() as u32;
        for s in 0..DYNAMIC_SAMPLES {
            for k in channels {
                let v = value(k, at(s));
                self.pool.push(v);
            }
        }
        let dynamic = (offset, table.0, table.1, table.2, table.3, table.4);
        let color = claw.map(|color| {
            let offset = self.pool.len() as u32;
            for s in 0..DYNAMIC_SAMPLES {
                let c = color.value(at(s));
                for k in 0..3 {
                    let base = value(k, at(s));
                    let v = base + (c.get(k).copied().unwrap_or(0.0) - base) * CLAW_TEX_MIX;
                    self.pool.push(v.max(0.0).powf(1.0 / 2.2));
                }
            }
            (offset, table.0, table.1, table.2, table.3, table.4)
        });
        (dynamic, value(3, 0.0), color)
    }

    fn emitter(
        &mut self,
        pkg: &Pkg,
        em: &EmitterDef,
        system: &str,
        section_index: Option<usize>,
    ) -> Result<Option<Emitter>, String> {
        let req = em
            .required
            .as_ref()
            .ok_or("emitter without required module")?
            .props
            .clone();
        let mut mat_pkg = pkg.clone();
        let mut mat = object_value(&req, "Material");
        if let Some(td) = &em.typedata {
            let mesh_ref = object_value(&td.props, "Mesh");
            if td.class == "ParticleModuleTypeDataMesh"
                && mesh_ref != 0
                && !truthy(&td.props, "bOverrideMaterial")
            {
                let (mp, mi) = self.resolve(pkg, mesh_ref)?;
                let mesh = StaticMesh::read(&mp.package, mi)?;
                let section = if let Some(index) = section_index {
                    mesh.sections
                        .get(index)
                        .ok_or("particle material section missing")?
                        .material
                } else {
                    mesh.sections
                        .iter()
                        .map(|s| s.material)
                        .find(|&m| m != 0)
                        .unwrap_or(0)
                };
                if section != 0 {
                    mat_pkg = mp;
                    mat = section;
                }
            }
        }
        if mat == 0
            || mat_pkg
                .package
                .full_path(mat)
                .to_lowercase()
                .contains("distortion")
        {
            return Ok(None);
        }
        let (mhp, mhi) = self.resolve(&mat_pkg, mat)?;
        let mat_name = mhp.package.object_name(mhi).to_owned();
        let updraft_sheet =
            system.starts_with("Gm30_antigravity_") && mat_name == "eff_antigravity_m";
        let battalion_smoke = system == "spw05_shell" && mat_name == "eff_WindFilm_m";
        let mut erosion: Option<Vec<f64>> = None;
        let mut clip = None;
        if matches!(system, "zk24_renaturation" | "spw05_shell") && mat_name == "eff_WindFilm_m" {
            let module = em
                .modules
                .iter()
                .find(|m| m.class.starts_with("ParticleModuleParameterDynamic"));
            let params: Vec<Props> = module
                .and_then(|m| m.props.raw("DynamicParams"))
                .and_then(|raw| props_array(&pkg.package.names, raw).ok())
                .unwrap_or_default();
            if let Some(curve) = params
                .first()
                .and_then(|p| Distribution::of(p.get("ParamValue")))
            {
                let samples: Vec<f64> = (0..DYNAMIC_SAMPLES)
                    .map(|s| curve.value(s as f64 / (DYNAMIC_SAMPLES - 1) as f64)[0])
                    .collect();
                let peak = samples
                    .iter()
                    .copied()
                    .fold(f64::NEG_INFINITY, super::movie::py_max);
                clip = Some(peak);
                if peak > 0.0 {
                    erosion = Some(samples.iter().map(|v| v / peak).collect());
                }
            }
        }
        let from_mesh =
            !Rc::ptr_eq(&mat_pkg.package, &pkg.package) || mat != object_value(&req, "Material");
        let shell = mat_name == "eff_shell_m";
        let shell_mesh = shell && matches!(system, "enemy_bullet" | "bs06_sweep_shell");
        let shell_bake = shell_mesh
            .then(|| self.shell_texture(&pkg.package, em, system))
            .transpose()
            .map_err(|e| format!("{system}: {e}"))?;
        let ray_laser = mat_name == "bs20_laser_m" && !system.starts_with("ray_finish_");
        let finish_glow = system.starts_with("ray_finish_")
            && matches!(mat_name.as_str(), "pl03_ora_m" | "pl03_particle_m");
        let mut updraft_params = NO_DIST;
        let (textures, mut blend, refracts, mut kind) = if let Some((ramp, ..)) = shell_bake {
            (vec![ramp], BLEND_OPAQUE, false, MAT_DEFAULT)
        } else if shell {
            (
                vec![self.legacy_shell_texture()],
                BLEND_TRANSLUCENT,
                false,
                MAT_DEFAULT,
            )
        } else if updraft_sheet {
            let (ids, params) = self.antigravity_material(&mhp, mhi, pkg, em, system)?;
            updraft_params = params;
            (ids, BLEND_ADDITIVE, false, MAT_UPDRAFT)
        } else if mat_name == "bs13_piece_m" && system.starts_with("bs13_") {
            // No samplers: ParticleColor and DynamicParameter RGBA are the endpoints of the Fresnel ramp.
            (vec![-1], BLEND_OPAQUE, false, MAT_TRINITY_XEL)
        } else if mat_name == "bs13_piece_m" {
            let key = "bs13_piece_m fallback";
            let id = if let Some(&id) = self.texture_ids.get(key) {
                id
            } else {
                let [r, g, b] =
                    [0.95_f64, 0.3, 0.85].map(|c| (c.powf(1.0 / 2.2) * 255.0 + 0.5) as u8);
                self.store_texture(key, 4, 4, [r, g, b, 255].repeat(16))
            };
            (vec![id], BLEND_TRANSLUCENT, false, MAT_DEFAULT)
        } else {
            self.material(
                &mat_pkg,
                mat,
                from_mesh,
                system,
                if erosion.is_some() { clip } else { None },
            )?
        };
        let texture = textures[0];
        let ray_drill = system == "ray_w04_drill" && mat_name == "spw07_spin_m";
        let srgb = !ray_drill
            && (battalion_smoke
                || bs02_spray_smoke(system, &mat_name)
                || ALPHA_FROM_RED.contains(&mat_name.as_str())
                || mat_name == "pl01_Transforming_m"
                || mat_name == "Ite07_CardKey_m"
                || (system == "bs07_aura" && mat_name == "eff_hole_m"));
        let claw = (system.starts_with("ray_claw")
            || matches!(system, "bs20_claw_l" | "bs20_claw_r"))
            && mat_name == "pl03_attack_m";
        let mut claw_color = None;
        // eff_slash_m shows nothing until its dynamic parameter scrolls the strip in (Brandish's help slash, Ray's
        // Brandish slashes and bomb too).
        let slash_uv =
            if matches!(system, "spw06_spin" | "spw06_propeller") && mat_name == "spw07_spin_m" {
                // Compiled Aviator permutation: wind mask = red(u, 2v + 4t).
                Some((F_AVIATOR_WIND, 4.0))
            } else if claw {
                // pl03_attack_m: opacity = tex1.r at uv + (0, -5 * dynamic 'Time')
                Some((F_UV_SCROLL_V, -5.0))
            } else if ray_drill {
                // The mesh permutation pans with material Time, not emitter age. No dynamic module;
                // the default's +4 V offset is four whole wraps.
                Some((F_UV_SPIN | F_UV_WORLD_TIME, 0.0))
            } else if system.starts_with("spw07_")
                || system.starts_with("ray_w07_")
                || system == "bs07_help_slash"
            {
                match mat_name.as_str() {
                    "eff_slash_m" => Some((F_UV_SCROLL_V, -5.0)),
                    "spw07_spin_m" => Some((F_UV_SPIN, 4.0)),
                    _ => None,
                }
            } else {
                None
            };
        if system == "spw07_whirl" && mat_name == "eff_slash_m" {
            kind = MAT_STRAND;
        }
        let opaque = self
            .ex
            .material_chain(&mhp.package, mhi)?
            .chain
            .iter()
            .all(|link| {
                matches!(
                    name_value(&link.props, "BlendMode").as_deref(),
                    None | Some("BLEND_Opaque")
                )
            });
        let battalion_body = system == "spw05_shell" && mat_name == "bs05_Bullet_m";
        if battalion_body {
            if !opaque || texture < 0 {
                return Err("spw05_shell: expected an opaque bs05_Bullet_m texture".into());
            }
            blend = BLEND_OPAQUE;
        }
        // The wall hit's fragment material has no usable texture. The vertex-colour fallback draws it solid red.
        if texture < 0 && (refracts || (system == "spw05_stuck" && mat_name == "eff_bs05_Fragment"))
        {
            return Ok(None);
        }
        let mut flags = 0;
        let mut mesh = -1;
        if let Some(td) = &em.typedata {
            let mesh_ref = object_value(&td.props, "Mesh");
            if td.class == "ParticleModuleTypeDataRibbon" {
                flags |= F_RIBBON;
            } else if td.class != "ParticleModuleTypeDataMesh" || mesh_ref == 0 {
                return Ok(None);
            } else if shell && !shell_mesh {
                mesh = self.shell_quad();
            } else {
                mesh = self.mesh(
                    pkg,
                    mesh_ref,
                    section_index,
                    matches!(
                        kind,
                        MAT_RAY_ICE
                            | MAT_TRINITY_XEL
                            | MAT_BS02_GROUND_ICE
                            | MAT_BS16_PUCK
                            | MAT_RAY_BEAM
                    ) || shell_mesh,
                    system == "bs16_smash" && texture < 0,
                )?;
            }
        }
        if shell_mesh {
            if mesh < 0 {
                return Err(format!("{system}: eff_shell_m requires a mesh"));
            }
            flags |= F_SHELL_FRESNEL;
        }
        if kind == MAT_TRINITY_XEL && (mesh < 0 || self.meshes[mesh as usize].basis.is_empty()) {
            return Err(format!(
                "{system}: bs13_piece_m requires mesh tangent frames"
            ));
        }
        if matches!(kind, MAT_RAY_ICE | MAT_BS02_GROUND_ICE | MAT_RAY_BEAM)
            && (texture < 0 || mesh < 0 || self.meshes[mesh as usize].basis.is_empty())
        {
            return Err(format!(
                "{system}: expected a texture and mesh tangent frame"
            ));
        }
        if kind == MAT_BS16_PUCK && (mesh < 0 || self.meshes[mesh as usize].basis.is_empty()) {
            return Err(format!(
                "{system}: Bs10_Gimmick requires a mesh tangent frame"
            ));
        }
        if truthy(&req, "bUseLocalSpace") {
            flags |= F_LOCAL;
        }
        if battalion_smoke {
            flags |= F_MESH_LOD;
        }
        if system == "zk15_armor" {
            flags |= F_LIVE_SCALE;
        }
        if name_value(&req, "ScreenAlignment").as_deref() == Some("PSA_Velocity") {
            flags |= F_VELOCITY_ALIGN;
        }
        if truthy(&req, "bKillOnDeactivate") {
            flags |= F_KILL_ON_DEACTIVATE;
        }
        if truthy(&req, "bDelayFirstLoopOnly") {
            flags |= F_DELAY_FIRST_LOOP;
        }
        if mat_name == "eff_raindrop_m" {
            flags |= F_UV_TILE_12;
        }
        if FIRE_MATERIALS.contains(&mat_name.as_str()) {
            flags |= F_FIRE;
        }
        let mut dists = [NO_DIST; D_COUNT];
        let mut size_by_time = false;
        let (size_scale, alpha_scale, spawn_scale) = if ray_cloak_flash(system, &mat_name) {
            // Apply the material multiplier before fx_build clamps vertex alpha. The two curves peak at 7,
            // so baking 0.05 into the texture instead would lose the authored shape above alpha 1.
            (1.0, ST_UP_OPACITY, 1.0)
        } else if em.name == "rolling" {
            (0.8, 0.6, 1.0)
        } else if system == "zk15_armor" {
            // The three translucent shells compound; halve layer opacity to keep the floc see-through.
            (1.0, 0.5, 1.0)
        } else if battalion_smoke {
            // 40 puffs/s keeps the expanding smoke overlapping at the rocket's 1800-unit/s flight speed.
            (1.0, 1.0, 0.4)
        } else if system == "call_jet" && mat_name == "eff_WindFilm_m" {
            // Port stand-in for the bloom around the HDR cyan vernier cores (reference video: ~4x wider); half as
            // many 168-triangle spheres keeps two jets inside FX_VERTICES.
            (4.0, 1.0, 0.5)
        } else if system == "Gm15_vernier" {
            // Port budget: each placement keeps ~120 168-triangle wind films alive (~59k vertices, beyond
            // FX_VERTICES on its own); a tenth keeps both jets of a floating platform drawable, brighter and wider
            // to keep the overlapping films' glow (reference video).
            (1.5, 2.5, 0.1)
        } else if system == "bs06_jet" || system == "bs06_drone_jet" {
            // Port budget: Aviator's two jets and up to four per drone fly at once.
            (1.0, 1.0, 0.25)
        } else if matches!(
            system,
            "spw01_blast" | "spw05_explosion" | "ray_w01_explosion"
        ) && mat_name == "bs11_sonic_m"
        {
            // The shock ring is mostly a distortion material (cooked without expressions); drawn at full alpha its
            // texture edge left a hard red rim around a hollow-looking blast instead of the original's soft edge.
            (1.0, 0.5, 1.0)
        } else {
            (1.0, 1.0, 1.0)
        };
        let spawn = em
            .spawn
            .as_ref()
            .ok_or("emitter without spawn module")?
            .props
            .clone();
        if flag_or(&spawn, "bProcessSpawnRate", true) {
            let rate = Distribution::of(spawn.get("Rate"));
            let rate_scale = match Distribution::of(spawn.get("RateScale")) {
                Some(d) if !d.entries().is_empty() => d.value(0.0)[0],
                _ => 1.0,
            };
            if rate.is_some_and(|r| !r.entries().is_empty()) {
                dists[D_SPAWN_RATE] =
                    self.dist(spawn.get("Rate"), rate_scale * spawn_scale, false, false);
            }
        }
        let mut bursts = Vec::new();
        let mut sub_rate = 0.0;
        let mut scroll = 0.0;
        let mut per_unit = 0.0;
        if flag_or(&spawn, "bProcessBurstList", true) {
            if let Some(raw) = spawn.raw("BurstList") {
                for b in props_array(&pkg.package.names, raw)?
                    .iter()
                    .take(MAX_BURSTS)
                {
                    bursts.push((
                        b.number("Time").unwrap_or(0.0),
                        b.number("Count").unwrap_or(0.0) as u32,
                    ));
                }
            }
        }
        for m in &em.modules {
            let p = &m.props;
            let class = m.class.replace("_Seeded", "");
            match class.as_str() {
                "ParticleModuleLifetime" => {
                    dists[D_LIFETIME] = self.dist(p.get("Lifetime"), 1.0, false, false);
                    if (battalion_body || system == "bs06_sweep_shell" || updraft_sheet)
                        && dists[D_LIFETIME] == NO_DIST
                    {
                        // The cooked module omits the lookup table for Engine's zero lifetime.
                        dists[D_LIFETIME] = (self.pool.len() as u32, 1, 1, 0, 0.0, 0.0);
                        self.pool.push(0.0);
                    }
                }
                "ParticleModuleSize" => {
                    dists[D_SIZE] = self.dist(p.get("StartSize"), size_scale, false, false)
                }
                "ParticleModuleVelocity" => {
                    dists[D_VELOCITY] = self.dist(p.get("StartVelocity"), 1.0, false, false);
                    if truthy(p, "bInWorldSpace") {
                        flags |= F_VELOCITY_WORLD;
                    }
                }
                "ParticleModuleColorOverLife" | "ParticleModuleColor" if opaque => {}
                "ParticleModuleColorOverLife" => {
                    // Use the laser material's dynamic RGB in MAT_CUTOUT. Multiplying by the Cascade
                    // vertex colour would zero its warning line and discard the attack's green channel.
                    if !shell && !ray_laser {
                        dists[D_COLOR] = self.dist(p.get("ColorOverLife"), 1.0, false, srgb);
                    }
                    dists[D_ALPHA] = self.dist(p.get("AlphaOverLife"), alpha_scale, false, false);
                    if let (Some(erosion), Some(alpha)) =
                        (&erosion, Distribution::of(p.get("AlphaOverLife")))
                    {
                        let offset = self.pool.len() as u32;
                        for (s, e) in erosion.iter().enumerate() {
                            let v = alpha.value(s as f64 / (DYNAMIC_SAMPLES - 1) as f64)[0]
                                * alpha_scale
                                * e;
                            self.pool.push(v);
                        }
                        dists[D_ALPHA] = (
                            offset,
                            DYNAMIC_SAMPLES as u16,
                            1,
                            0,
                            (DYNAMIC_SAMPLES - 1) as f64,
                            0.0,
                        );
                    }
                    if let Some(color) =
                        Distribution::of(p.get("ColorOverLife")).filter(|_| !ray_laser)
                    {
                        let lowest = color
                            .entries()
                            .iter()
                            .map(|e| e.iter().copied().fold(f64::INFINITY, super::movie::py_min))
                            .fold(f64::INFINITY, super::movie::py_min);
                        if lowest < 0.0 {
                            flags |= F_COLOR_FADE;
                        }
                    }
                }
                "ParticleModuleColor" => {
                    if !shell_mesh {
                        dists[D_START_COLOR] = self.dist(p.get("StartColor"), 1.0, false, srgb);
                    }
                    dists[D_START_ALPHA] = self.dist(p.get("StartAlpha"), 1.0, false, false);
                }
                // Use the authored default RGB (BGRA, FColor -> FLinearColor).
                "ParticleModuleColorByParameter"
                    if matches!(system, "beck_transform" | "spw06_spin" | "spw06_propeller")
                        && !opaque =>
                {
                    if let Some(bgra) = fixed_value(p, "DefaultColor").filter(|c| c.len() >= 3) {
                        let offset = self.pool.len() as u32;
                        for k in [2, 1, 0] {
                            let linear = (bgra[k] / 255.0).powf(2.2);
                            self.pool
                                .push(if srgb { linear.powf(1.0 / 2.2) } else { linear });
                        }
                        dists[D_START_COLOR] = (offset, 1, 3, 0, 0.0, 0.0);
                    }
                }
                "ParticleModuleSizeMultiplyLife" => {
                    dists[D_SIZE_LIFE] = self.dist(p.get("LifeMultiplier"), 1.0, false, false);
                    for (axis, flag) in [
                        ("X", F_SIZE_LIFE_X),
                        ("Y", F_SIZE_LIFE_Y),
                        ("Z", F_SIZE_LIFE_Z),
                    ] {
                        if flag_or(p, &format!("Multiply{axis}"), true) {
                            flags |= flag;
                        }
                    }
                }
                "ParticleModuleSizeScaleByTime"
                    if dists[D_SIZE_LIFE].1 == 0
                        && (ray_laser
                            || system.starts_with("ray_w06_")
                            || matches!(system, "zk40_shell_b" | "gm47_chip")) =>
                {
                    dists[D_SIZE_LIFE] = self.dist(p.get("SizeScaleByTime"), 1.0, false, false);
                    flags |= F_SIZE_LIFE_X | F_SIZE_LIFE_Y | F_SIZE_LIFE_Z;
                    if system == "gm47_chip" {
                        // A random 1–2 s lifetime makes the existing mean-life conversion inexact.
                        flags |= F_SIZE_LIFE_SECONDS;
                    } else {
                        size_by_time = true;
                    }
                }
                "ParticleModuleLocation" => {
                    dists[D_LOCATION] = self.dist(p.get("StartLocation"), 1.0, false, false)
                }
                "ParticleModuleLocationPrimitiveSphere" => {
                    dists[D_SPHERE_RADIUS] = self.dist(p.get("StartRadius"), 1.0, false, false);
                    dists[D_SPHERE_VEL] = self.dist(p.get("VelocityScale"), 1.0, false, false);
                    if dists[D_LOCATION].1 == 0 {
                        dists[D_LOCATION] = self.dist(p.get("StartLocation"), 1.0, false, false);
                    }
                    if truthy(p, "SurfaceOnly") {
                        flags |= F_SPHERE_SURFACE;
                    }
                    if bs02_grounding(system) && !flag_or(p, "Negative_Z", true) {
                        flags |= F_SPHERE_UPPER;
                    }
                    if truthy(p, "Velocity") {
                        flags |= F_SPHERE_VELOCITY;
                    }
                }
                "ParticleModuleLocationPrimitiveCylinder" => {
                    dists[D_CYL_RADIUS] = self.dist(p.get("StartRadius"), 1.0, false, false);
                    dists[D_CYL_HEIGHT] = self.dist(p.get("StartHeight"), 1.0, false, false);
                    dists[D_CYL_VEL] = self.dist(p.get("VelocityScale"), 1.0, false, false);
                    if truthy(p, "SurfaceOnly") {
                        flags |= F_CYL_SURFACE;
                    }
                    if truthy(p, "Velocity") {
                        flags |= F_CYL_VELOCITY;
                    }
                    if truthy(p, "RadialVelocity") {
                        flags |= F_CYL_RADIAL;
                    }
                }
                "ParticleModuleRotation" => {
                    dists[D_ROTATION] = self.dist(p.get("StartRotation"), 1.0, true, false)
                }
                "ParticleModuleRotationRate" => {
                    dists[D_ROTATION_RATE] = self.dist(p.get("StartRotationRate"), 1.0, true, false)
                }
                "ParticleModuleMeshRotation" | "ParticleModuleMeshRotationRate"
                    if shell && !shell_mesh => {}
                "ParticleModuleMeshRotation" => {
                    dists[D_MESH_ROTATION] = self.dist(p.get("StartRotation"), 1.0, true, false)
                }
                "ParticleModuleMeshRotationRate" => {
                    dists[D_MESH_ROTATION_RATE] =
                        self.dist(p.get("StartRotationRate"), 1.0, true, false)
                }
                "ParticleModuleCameraOffset" => {
                    dists[D_CAMERA_OFFSET] = self.dist(p.get("CameraOffset"), 1.0, false, false)
                }
                "ParticleModuleVelocityOverLifetime" => {
                    dists[D_VEL_LIFE] = self.dist(p.get("VelOverLife"), 1.0, false, false);
                    if truthy(p, "Absolute") {
                        flags |= F_VEL_LIFE_ABSOLUTE;
                    }
                }
                "ParticleModuleAcceleration" => {
                    dists[D_ACCEL] = self.dist(p.get("Acceleration"), 1.0, false, false)
                }
                // Aviator's contrails (bs06_contrail) trail its flight path rather than a timed rate.
                "ParticleModuleSpawnPerUnit" if system.starts_with("bs06_") => {
                    if let Some(d) =
                        Distribution::of(p.get("SpawnPerUnit")).filter(|d| !d.entries().is_empty())
                    {
                        per_unit = d.value(0.0)[0] / p.number("UnitScalar").unwrap_or(50.0);
                    }
                }
                "ParticleModuleSubUVMovie" if Distribution::of(p.get("FrameRate")).is_some() => {
                    sub_rate = Distribution::of(p.get("FrameRate")).unwrap().value(0.0)[0];
                }
                "ParticleModuleParameterDynamic" if kind == MAT_TRINITY_XEL => {
                    let params = props_array(
                        &pkg.package.names,
                        p.raw("DynamicParams")
                            .ok_or("bs13_piece_m: no dynamic parameters")?,
                    )?;
                    // The omens and the seed's shards leave the four names at None. The latter's rim alpha of zero only
                    // clips their outermost silhouette; the shader draws it like the others'.
                    let named = |p: &Props, name| {
                        name_value(p, "ParamName").is_none_or(|n| n == name || n == "None")
                    };
                    let rim_alphas: &[f64] = match system {
                        "bs13_beam" => &[0.0],
                        "bs13_death_second" | "bs13_eclosion" => &[0.0, 1.0],
                        _ => &[1.0],
                    };
                    if params.len() != 4
                        || params.iter().zip(["R", "G", "B", "A"]).any(|(p, name)| !named(p, name))
                        || !Distribution::of(params[3].get("ParamValue")).is_some_and(|d| {
                            rim_alphas.iter().any(|a| d.entries().iter().all(|v| v[0] == *a))
                        })
                    {
                        return Err(format!(
                            "{system}: expected bs13_piece_m RGB curves with constant alpha {rim_alphas:?}"
                        ));
                    }
                    dists[D_DYNAMIC] = self.dynamic(p, &pkg.package, None).0;
                }
                "ParticleModuleParameterDynamic" if kind == MAT_RAY_WAVE => {
                    let params = props_array(
                        &pkg.package.names,
                        p.raw("DynamicParams")
                            .ok_or("bs20_ShockWave_m: missing DynamicParams")?,
                    )?;
                    if let Some((green, time)) = ray_wave_dynamic(&params) {
                        let offset = self.pool.len() as u32;
                        let entries = green.entries();
                        self.pool.extend(entries.iter().map(|v| v[0]));
                        dists[D_DYNAMIC] = (
                            offset,
                            entries.len() as u16,
                            1,
                            0,
                            green.time_scale,
                            green.start_time,
                        );
                        scroll = time;
                    } else {
                        return Err("bs20_ShockWave_m: unexpected R/G/B/Time curves".into());
                    }
                }
                "ParticleModuleParameterDynamic" if mat_name == "pl03_splash_m" => {
                    let params = props_array(
                        &pkg.package.names,
                        p.raw("DynamicParams")
                            .ok_or("pl03_splash_m without dynamic parameters")?,
                    )?;
                    let alpha = params
                        .first()
                        .and_then(|p| p.get("ParamValue"))
                        .ok_or("pl03_splash_m without its Alpha curve")?;
                    dists[D_ALPHA] = self.dist(Some(alpha), 1.0, false, false);
                    let offset = self.pool.len() as u32;
                    self.pool.extend_from_slice(&[1.4; 3]);
                    dists[D_DYNAMIC] = (offset, 1, 3, 0, 0.0, 0.0);
                }
                "ParticleModuleParameterDynamic" if kind != MAT_DEFAULT || slash_uv.is_some() => {
                    let color = em
                        .modules
                        .iter()
                        .find(|m| m.class.replace("_Seeded", "") == "ParticleModuleColorOverLife")
                        .and_then(|m| Distribution::of(m.props.get("ColorOverLife")))
                        .filter(|_| claw);
                    let (d, s, baked) = self.dynamic(p, &pkg.package, color.as_ref());
                    dists[D_DYNAMIC] = d;
                    scroll = s;
                    claw_color = baked;
                }
                _ => {}
            }
        }
        if system == "beck_transform" && mesh < 0 && mat_name == "pl01_Transforming_m" {
            dists[D_ALPHA] = (self.pool.len() as u32, 1, 1, 0, 0.0, 0.0);
            self.pool.push(1.0);
            flags &= !F_COLOR_FADE;
        }
        if finish_glow {
            // Emission: particle colour squared times the dynamic RGB, opacity the particle alpha; display-encoded.
            let module = |class: &str| {
                em.modules
                    .iter()
                    .find(|m| m.class.replace("_Seeded", "") == class)
                    .map(|m| &m.props)
            };
            let over_life = module("ParticleModuleColorOverLife")
                .ok_or_else(|| format!("{system}: {mat_name} without ColorOverLife"))?;
            let color = Distribution::of(over_life.get("ColorOverLife"))
                .ok_or_else(|| format!("{system}: {mat_name} without a colour"))?;
            let alpha = Distribution::of(over_life.get("AlphaOverLife"))
                .ok_or_else(|| format!("{system}: {mat_name} without an alpha"))?;
            let params: Vec<Props> = module("ParticleModuleParameterDynamic")
                .and_then(|p| p.raw("DynamicParams"))
                .and_then(|raw| props_array(&pkg.package.names, raw).ok())
                .ok_or_else(|| format!("{system}: {mat_name} without dynamic parameters"))?;
            let encode = |v: f64| v.max(0.0).powf(1.0 / 2.2);
            let table = |dims| (DYNAMIC_SAMPLES as u16, dims, 0, (DYNAMIC_SAMPLES - 1) as f64, 0.0);
            let (rgb, opacity) = (self.pool.len() as u32, table(3));
            for s in 0..DYNAMIC_SAMPLES {
                let t = s as f64 / (DYNAMIC_SAMPLES - 1) as f64;
                let c = color.value(t);
                for k in 0..3 {
                    let tint = params
                        .get(k)
                        .and_then(|p| Distribution::of(p.get("ParamValue")))
                        .map_or(1.0, |d| d.value(t)[0]);
                    self.pool.push(encode(c[k] * c[k] * tint));
                }
            }
            dists[D_COLOR] = (rgb, opacity.0, opacity.1, opacity.2, opacity.3, opacity.4);
            let (at, t1) = (self.pool.len() as u32, table(1));
            for s in 0..DYNAMIC_SAMPLES {
                let t = s as f64 / (DYNAMIC_SAMPLES - 1) as f64;
                self.pool.push(encode(alpha.value(t)[0]));
            }
            dists[D_ALPHA] = (at, t1.0, t1.1, t1.2, t1.3, t1.4);
            dists[D_DYNAMIC] = NO_DIST;
            flags &= !F_COLOR_FADE;
        }
        if kind == MAT_RAY_BEAM {
            // The shader has room for the core's green only.
            let core = self.values(&dists[D_DYNAMIC]);
            if core.is_empty() || core.chunks_exact(3).any(|c| c[0] != 1.0 || c[2] != 0.0) {
                return Err(format!("{system}: bs20_laser_m core is not (1, G, 0)"));
            }
        }
        let mut sub_h = req.number("SubImages_Horizontal").unwrap_or(1.0) as u16;
        let mut sub_v = req.number("SubImages_Vertical").unwrap_or(1.0) as u16;
        if sub_rate == 0.0 {
            sub_h = 1;
            sub_v = 1;
        }
        if let Some((_, cols, rows)) = shell_bake {
            (sub_h, sub_v, sub_rate) = (cols, rows, 0.0);
        }
        if kind == MAT_EXPLOSION
            && name_value(&req, "InterpolationMethod")
                .as_deref()
                .unwrap_or("PSUVIM_None")
                == "PSUVIM_None"
        {
            sub_h = 1;
            sub_v = 1;
            sub_rate = 0.0;
        }
        if matches!(
            kind,
            MAT_BEAM
                | MAT_ELECTRIC
                | MAT_XELL_SPACE
                | MAT_WEAK_LATTICE
                | MAT_WEAK_BURST
                | MAT_RAY_SPACE
                | MAT_RAY_BEAM
        ) {
            scroll = if kind == MAT_BEAM { 4.0 } else { 1.0 };
        }
        if let Some((flag, s)) = slash_uv {
            flags |= flag;
            scroll = s;
        }
        if let Some(color) = claw_color {
            dists[D_COLOR] = color;
            flags &= !F_COLOR_FADE;
        }
        // zk10_burning_m: rgb = particle colour + dynamic parameter RGB (yellow while young, then red).
        if mat_name == "zk10_burning_m" {
            let module = |class: &str| {
                em.modules
                    .iter()
                    .find(|m| m.class.replace("_Seeded", "") == class)
                    .map(|m| &m.props)
            };
            if let (Some(color), Some(dynamic)) = (
                module("ParticleModuleColorOverLife")
                    .and_then(|p| Distribution::of(p.get("ColorOverLife"))),
                module("ParticleModuleParameterDynamic"),
            ) {
                let params: Vec<Props> = dynamic
                    .raw("DynamicParams")
                    .and_then(|raw| props_array(&pkg.package.names, raw).ok())
                    .unwrap_or_default();
                let offset = self.pool.len() as u32;
                for s in 0..DYNAMIC_SAMPLES {
                    let t = s as f64 / (DYNAMIC_SAMPLES - 1) as f64;
                    let c = color.value(t);
                    for k in 0..3 {
                        let extra = params
                            .get(k)
                            .and_then(|p| Distribution::of(p.get("ParamValue")))
                            .map_or(0.0, |d| d.value(t)[0]);
                        self.pool.push(c.get(k).copied().unwrap_or(0.0) + extra);
                    }
                }
                dists[D_COLOR] = (
                    offset,
                    DYNAMIC_SAMPLES as u16,
                    3,
                    0,
                    (DYNAMIC_SAMPLES - 1) as f64,
                    0.0,
                );
            }
        }
        if size_by_time {
            // MN9E reads this slot with relative age. The laser core has a fixed 0.1 s lifetime.
            let life = self.values(&dists[D_LIFETIME]);
            let mut mean = life.iter().sum::<f64>() / life.len().max(1) as f64;
            if system == "zk40_shell_b" {
                // Use the projectile's five-second lifespan for the stretch clock.
                // Impact or removal kills the effect with the bullet.
                mean = 5.0;
                dists[D_LIFETIME] = (self.pool.len() as u32, 1, 1, 0, 0.0, 0.0);
                self.pool.push(mean);
            }
            if mean > 0.0 {
                dists[D_SIZE_LIFE].4 *= mean;
            } else {
                // Endless particles have no life fraction to map seconds onto.
                dists[D_SIZE_LIFE] = NO_DIST;
                flags &= !(F_SIZE_LIFE_X | F_SIZE_LIFE_Y | F_SIZE_LIFE_Z);
            }
        }
        // PSA_Square (the default) sizes sprites by X alone; only where Y is 0 does that change anything
        // (Ray's Aviator search ring).
        let square = matches!(
            name_value(&req, "ScreenAlignment").as_deref(),
            None | Some("PSA_Square")
        );
        let size = dists[D_SIZE];
        if square && mesh < 0 && flags & F_RIBBON == 0 && size.1 > 0 && size.2 == 3 {
            let values = self.values(&size);
            if values.chunks(3).all(|v| v[1] == 0.0) {
                dists[D_SIZE] = (
                    self.pool.len() as u32,
                    size.1,
                    size.2,
                    size.3,
                    size.4,
                    size.5,
                );
                for v in values.chunks(3) {
                    self.pool.extend([v[0], v[0], v[2]]);
                }
            }
        }
        let tuning = match system {
            "eff_blaze_distant" => 0.5,
            "eff_blaze_foreground" => 0.3,
            _ => 1.0,
        };
        // Countershade's untextured trail (bs08_Omen_m, cooked without expressions): the original shows a light
        // cyan streak behind the arrow whose dark blue tail fades out, not an opaque navy line.
        if system == "spw07_whirl" || (system == "spw08_shell" && mat_name == "bs08_Omen_m") {
            blend = BLEND_ADDITIVE;
        }
        if kind == MAT_RAY_WAVE
            && (mesh < 0
                || dists[D_DYNAMIC] == NO_DIST
                || self.meshes[mesh as usize].basis.is_empty())
        {
            return Err(
                "bs20_ShockWave_m: expected a mesh tangent frame and dynamic parameters".into(),
            );
        }
        if updraft_sheet {
            dists[D_DYNAMIC] = updraft_params;
        }
        let extra = [
            textures.get(1).copied().unwrap_or(-1),
            textures.get(2).copied().unwrap_or(-1),
        ];
        let mut scroll = scroll * tuning;
        if per_unit > 0.0 && scroll == 0.0 && flags & F_LOCAL == 0 {
            flags |= F_SPAWN_PER_UNIT;
            scroll = per_unit;
        }
        let orbit = self.orbit(&pkg.package, em, system, flags, &req)?;
        Ok(Some(Emitter {
            texture,
            mesh,
            flags,
            blend,
            // Keep the launch burst without retriggering it every 0.01 s of the flight.
            duration: if battalion_smoke {
                1.0
            } else {
                req.number("EmitterDuration").unwrap_or(1.0)
            },
            delay: req.number("EmitterDelay").unwrap_or(0.0),
            loops: req.number("EmitterLoops").unwrap_or(0.0) as i32,
            bursts,
            dists,
            sub_h,
            sub_v,
            sub_rate,
            kind,
            extra,
            scroll,
            orbit,
        }))
    }

    fn radius(&self, first: usize) -> f64 {
        let peak = |d: &Dist| -> f64 {
            let (off, count, n, rnd) = (d.0 as usize, d.1 as usize, d.2 as usize, d.3);
            if count == 0 {
                return 0.0;
            }
            let len = count * n * if rnd != 0 { 2 } else { 1 };
            self.pool[off..off + len]
                .iter()
                .map(|v| v.abs())
                .fold(f64::NEG_INFINITY, super::movie::py_max)
        };
        let mut r: f64 = 0.0;
        for e in &self.emitters[first..] {
            let d = &e.dists;
            let size = peak(&d[D_SIZE]) * super::movie::py_max(1.0, peak(&d[D_SIZE_LIFE]));
            let travel = peak(&d[D_VELOCITY])
                * super::movie::py_max(1.0, peak(&d[D_VEL_LIFE]))
                * super::movie::py_max(peak(&d[D_LIFETIME]), 1.0);
            let mut orbit_extent = [0.0f64; 3];
            for (i, v) in self.values(&e.orbit[0]).iter().enumerate() {
                orbit_extent[i % 3] = orbit_extent[i % 3].max(v.abs());
            }
            let orbit_radius = orbit_extent.iter().map(|x| x * x).sum::<f64>().sqrt();
            r = super::movie::py_max(
                r,
                size * 0.5
                    + orbit_radius
                    + travel
                    + peak(&d[D_LOCATION])
                    + peak(&d[D_SPHERE_RADIUS])
                    + peak(&d[D_CYL_RADIUS])
                    + peak(&d[D_CYL_HEIGHT]) * 0.5,
            );
        }
        r
    }

    fn values(&self, d: &Dist) -> Vec<f64> {
        let len = d.1 as usize * d.2 as usize * if d.3 != 0 { 2 } else { 1 };
        self.pool[d.0 as usize..d.0 as usize + len].to_vec()
    }

    fn add_system(&mut self, name: &str, paths: &[&str]) -> Result<(), String> {
        let first = self.emitters.len();
        for path in paths {
            let (pkg, index) = self.reader.find(path)?;
            for em in self.system_emitters(&pkg, index)? {
                let round_cryo_shell = matches!(
                    name,
                    "bs02_factory_shell" | "bs02_arena_stay" | "bs02_middle_flight"
                );
                if round_cryo_shell
                    && em.typedata.as_ref().is_some_and(|td| {
                        pkg.package
                            .object_name(object_value(&td.props, "Mesh"))
                            .eq_ignore_ascii_case("Bs02_Icebox")
                    })
                {
                    continue;
                }
                let aviator_blade = name == "spw06_propeller"
                    && em.typedata.as_ref().is_some_and(|td| {
                        pkg.package.object_name(object_value(&td.props, "Mesh")) == "spw06_fun"
                    });
                let Some(mut rec) = self.emitter(&pkg, &em, name, aviator_blade.then_some(0))?
                else {
                    continue;
                };
                if round_cryo_shell && rec.mesh >= 0 {
                    // Keep the round iceball and compensate for the port's simpler ice material,
                    // as in the Factory export: frost-blue, not solid cobalt.
                    rec.dists[D_START_COLOR] = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
                    self.pool.extend([0.60, 1.15, 1.55]);
                    rec.dists[D_START_ALPHA] = (self.pool.len() as u32, 1, 1, 0, 0.0, 0.0);
                    self.pool.push(0.82);
                    rec.flags |= F_KILL_ON_DEACTIVATE;
                }
                if name == "zk40_shell_b" {
                    if rec.dists[D_SIZE_LIFE].1 == 0
                        || !em
                            .modules
                            .iter()
                            .any(|m| m.class == "ParticleModuleSizeScaleByTime")
                        || rec.dists[D_CAMERA_OFFSET].1 != 0
                    {
                        continue;
                    }
                    // Shell A keeps the cube. Shell B uses a centered taper instead of stretching
                    // the tilted cube, which leaves offset shoulders between the tips.
                    rec.mesh = self.zk40_needle_mesh();
                    let stretch = &mut rec.dists[D_SIZE_LIFE];
                    stretch.4 *= 3.0;
                    stretch.5 = 0.0;
                    rec.delay = 0.0;
                    // The mesh stretches along local Y; projectile orientation treats X as forward.
                    rec.dists[D_MESH_ROTATION] = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
                    self.pool.extend([0.0, 0.0, -std::f64::consts::FRAC_PI_2]);
                    rec.dists[D_MESH_ROTATION_RATE] = NO_DIST;
                    let red = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
                    self.pool.extend([1.0, 0.0, 0.0]);
                    rec.dists[D_START_COLOR] = red;
                    rec.dists[D_COLOR] = red;
                    rec.dists[D_START_ALPHA] = NO_DIST;
                    rec.dists[D_ALPHA] = NO_DIST;
                    // Effects have their own texture table; an index into self.ex would show another effect's picture.
                    rec.texture = self.store_texture("zk40_needle white", 4, 4, vec![255; 64]);
                }
                if name == "beck_transform" && rec.mesh >= 0 {
                    let death = self
                        .systems
                        .iter()
                        .find(|system| system.0 == "beck_death")
                        .filter(|system| system.2 > 2)
                        .ok_or("beck_transform requires the beck_death block emitter")?;
                    let blocks = &self.emitters[death.1 + 2];
                    rec.texture = blocks.texture;
                    rec.blend = blocks.blend;
                    for slot in [D_START_ALPHA, D_ALPHA] {
                        rec.dists[slot] = blocks.dists[slot];
                    }
                    rec.dists[D_COLOR] = rec.dists[D_START_COLOR];
                }
                let position = self.emitters.len() - first;
                let alpha_tuning = match (name, position) {
                    ("zk24_renaturation", 0) => Some((0.25, 1.0)),
                    ("zk24_renaturation", 2) => Some((0.5, 1.0)),
                    // eff_lamp_m ignores the particle alpha (0.01): emission = 10 * falloff * colour.
                    ("eff_lamp", 0 | 1) => Some((50.0, 1.0)),
                    _ => None,
                };
                if name == "eff_lamp" && rec.mesh >= 0 {
                    // Its view-dependent falloff leaves only the core of the cone lit: a narrower cone.
                    let d = rec.dists[D_SIZE];
                    if d.2 == 3 {
                        let values = self.values(&d);
                        rec.dists[D_SIZE] = (self.pool.len() as u32, d.1, d.2, d.3, d.4, d.5);
                        for chunk in values.chunks(3) {
                            self.pool
                                .extend([chunk[0], chunk[1] * LAMP_BEAM_WIDTH, chunk[2]]);
                        }
                    }
                }
                if name == "eff_InstantDeath_circle" && rec.mesh < 0 {
                    // Port (Vita fill rate): the turbine discs cover about two screens each. A sprite
                    // every 0.2 s lives 0.4 s, so two always overlap; keep one with the younger
                    // layer's colour and the size range between both layers, drawn as an octagon
                    // around the round texture.
                    rec.flags |= F_ROUND;
                    let d = rec.dists[D_LIFETIME];
                    let values = self.values(&d);
                    rec.dists[D_LIFETIME] = (self.pool.len() as u32, d.1, d.2, d.3, d.4, d.5);
                    self.pool.extend(values.iter().map(|v| v * 0.5));
                    for (slot, shift) in [(D_COLOR, 0.0), (D_ALPHA, 0.0), (D_SIZE_LIFE, 0.5)] {
                        let d = &mut rec.dists[slot];
                        d.4 *= 0.5;
                        d.5 = d.5 * 2.0 - shift;
                    }
                }
                if let Some((alpha, colour)) = alpha_tuning {
                    for (slot, factor) in [(D_ALPHA, alpha), (D_COLOR, colour)] {
                        let d = rec.dists[slot];
                        let values = self.values(&d);
                        rec.dists[slot] = (self.pool.len() as u32, d.1, d.2, d.3, d.4, d.5);
                        self.pool.extend(values.iter().map(|v| factor * v));
                    }
                }
                if name == "spw07_whirl" {
                    for slot in [D_COLOR, D_START_COLOR] {
                        let d = rec.dists[slot];
                        if d.2 != 3 {
                            continue;
                        }
                        let values = self.values(&d);
                        rec.dists[slot] = (self.pool.len() as u32, d.1, d.2, d.3, d.4, d.5);
                        for chunk in values.chunks(3) {
                            let top = chunk
                                .iter()
                                .copied()
                                .fold(f64::NEG_INFINITY, super::movie::py_max);
                            let spill = HDR_SPILL * super::movie::py_max(top - 1.0, 0.0);
                            self.pool.extend(chunk.iter().map(|v| v + spill));
                        }
                    }
                }
                if name == "zk26_laser" {
                    let white = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
                    self.pool.extend([0.8, 0.9, 1.0]);
                    rec.dists[D_START_COLOR] = white;
                    rec.dists[D_COLOR] = white;
                    let distribution = rec.dists[D_ALPHA];
                    let values = self.values(&distribution);
                    rec.dists[D_ALPHA] = (
                        self.pool.len() as u32,
                        distribution.1,
                        distribution.2,
                        distribution.3,
                        distribution.4,
                        distribution.5,
                    );
                    self.pool
                        .extend(values.iter().map(|value| value.clamp(0.0, 1.0) * 0.12));
                }
                if name == "stage_rain" {
                    if self.emitters.len() > first {
                        continue;
                    }
                    let color = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
                    self.pool.extend([0.85, 0.93, 1.0]);
                    rec.dists[D_START_COLOR] = color;
                    rec.dists[D_COLOR] = color;
                    for slot in [D_START_ALPHA, D_ALPHA] {
                        let d = rec.dists[slot];
                        if d.1 != 0 {
                            let values = self.values(&d);
                            rec.dists[slot] = (self.pool.len() as u32, d.1, d.2, d.3, d.4, d.5);
                            self.pool.extend(values.iter().map(|v| {
                                0.35 * super::movie::py_min(1.0, super::movie::py_max(0.0, v * 2.0))
                            }));
                        }
                    }
                }
                if name.starts_with("bs03_barrier_") && rec.mesh >= 0 {
                    // The refraction ignored the particle colour (yellow): the glint texture alone decides.
                    let white = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
                    self.pool.extend([1.0, 1.0, 1.0]);
                    let alpha = (self.pool.len() as u32, 1, 1, 0, 0.0, 0.0);
                    self.pool.push(1.0);
                    rec.dists[D_START_COLOR] = white;
                    rec.dists[D_COLOR] = white;
                    rec.dists[D_START_ALPHA] = alpha;
                    rec.dists[D_ALPHA] = alpha;
                }
                if name == "zk34_search" || name == "zk36_search" {
                    let material = object_value(&em.required.as_ref().unwrap().props, "Material");
                    rec.texture = self.search_light_texture(&pkg, material)?;
                }
                if name == "item_glow" {
                    let material = object_value(&em.required.as_ref().unwrap().props, "Material");
                    rec.texture = self.item_glow_texture(&pkg, material)?;
                    let d = rec.dists[D_COLOR];
                    let len = d.1 as usize * d.2 as usize * if d.3 != 0 { 2 } else { 1 };
                    for v in &mut self.pool[d.0 as usize..d.0 as usize + len] {
                        *v = super::movie::py_max(*v, 0.0).powf(1.0 / 2.2);
                    }
                    let d = rec.dists[D_ALPHA];
                    let len = d.1 as usize * d.2 as usize * if d.3 != 0 { 2 } else { 1 };
                    for v in &mut self.pool[d.0 as usize..d.0 as usize + len] {
                        *v *= ITEM_GLOW_ALPHA;
                    }
                }
                self.emitters.push(rec);
                if aviator_blade {
                    // The casing is PlayerBase; the second section is the translucent blue glass blade.
                    let glass = self
                        .emitter(&pkg, &em, name, Some(1))?
                        .ok_or("Aviator glass section missing")?;
                    self.emitters.push(glass);
                }
            }
        }
        if name == "spw03_origin" {
            let size = 64usize;
            let mut pixels = Vec::with_capacity(size * size * 4);
            for row in 0..size {
                for column in 0..size {
                    let horizontal = (column as f64 + 0.5) / size as f64 * 2.0 - 1.0;
                    let vertical = (row as f64 + 0.5) / size as f64 * 2.0 - 1.0;
                    let radius = horizontal * horizontal + vertical * vertical;
                    let falloff = ((-4.0 * radius).exp() - (-4.0f64).exp()).max(0.0);
                    let alpha = (falloff * 255.0).round() as u8;
                    pixels.extend([alpha, alpha, alpha, alpha]);
                }
            }
            let texture = self.store_texture("spw03_discharge_halo", size, size, pixels);
            let mut dists = [NO_DIST; D_COUNT];
            dists[D_SIZE] = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
            self.pool.extend([130.0, 130.0, 130.0]);
            dists[D_START_COLOR] = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
            self.pool.extend([0.8, 1.2, 1.6]);
            self.emitters.push(Emitter {
                texture,
                mesh: -1,
                flags: F_LOCAL | F_KILL_ON_DEACTIVATE | F_ROUND,
                blend: BLEND_ADDITIVE,
                duration: 0.1,
                delay: 0.0,
                loops: 1,
                bursts: vec![(0.0, 1)],
                dists,
                sub_h: 1,
                sub_v: 1,
                sub_rate: 0.0,
                kind: MAT_DEFAULT,
                extra: [-1, -1],
                scroll: 0.0,
                orbit: [NO_DIST; 3],
            });
            let mut pixels = Vec::with_capacity(size * size * 4);
            for row in 0..size {
                for column in 0..size {
                    let horizontal = ((column as f64 + 0.5) / size as f64 * 2.0 - 1.0).abs();
                    let vertical = ((row as f64 + 0.5) / size as f64 * 2.0 - 1.0).abs();
                    let radius = horizontal * horizontal + vertical * vertical;
                    let core = (-70.0 * radius).exp();
                    let cross = (-1000.0 * horizontal * horizontal - 5.0 * vertical * vertical)
                        .exp()
                        + (-1000.0 * vertical * vertical - 5.0 * horizontal * horizontal).exp();
                    let intensity = ((core + cross * 0.7) * (1.0 - radius).max(0.0)).min(1.0);
                    let alpha = (intensity * 255.0).round() as u8;
                    pixels.extend([alpha, alpha, alpha, alpha]);
                }
            }
            let texture = self.store_texture("spw03_discharge_sparkle", size, size, pixels);
            let mut dists = [NO_DIST; D_COUNT];
            dists[D_LIFETIME] = (self.pool.len() as u32, 1, 1, 1, 0.0, 0.0);
            self.pool.extend([0.045, 0.11]);
            dists[D_SIZE] = (self.pool.len() as u32, 1, 3, 1, 0.0, 0.0);
            self.pool.extend([18.0, 18.0, 18.0, 38.0, 38.0, 38.0]);
            dists[D_START_COLOR] = (self.pool.len() as u32, 1, 3, 0, 0.0, 0.0);
            self.pool.extend([3.0, 3.5, 4.0]);
            dists[D_SPAWN_RATE] = (self.pool.len() as u32, 1, 1, 0, 0.0, 0.0);
            self.pool.push(75.0);
            dists[D_SPHERE_RADIUS] = (self.pool.len() as u32, 1, 1, 0, 0.0, 0.0);
            self.pool.push(55.0);
            dists[D_SPHERE_VEL] = (self.pool.len() as u32, 1, 1, 0, 0.0, 0.0);
            self.pool.push(3.0);
            dists[D_ROTATION] = (self.pool.len() as u32, 1, 1, 1, 0.0, 0.0);
            self.pool.extend([0.0, std::f64::consts::TAU]);
            dists[D_ALPHA] = (self.pool.len() as u32, 3, 1, 0, 2.0, 0.0);
            self.pool.extend([0.0, 1.0, 0.0]);
            self.emitters.push(Emitter {
                texture,
                mesh: -1,
                flags: F_LOCAL | F_KILL_ON_DEACTIVATE | F_SPHERE_VELOCITY,
                blend: BLEND_ADDITIVE,
                duration: 1.0,
                delay: 0.0,
                loops: 0,
                bursts: vec![(0.0, 4)],
                dists,
                sub_h: 1,
                sub_v: 1,
                sub_rate: 0.0,
                kind: MAT_DEFAULT,
                extra: [-1, -1],
                scroll: 0.0,
                orbit: [NO_DIST; 3],
            });
        }
        let count = self.emitters.len() - first;
        if name == "boss_xell" {
            let mut tail: Vec<Emitter> = self.emitters.drain(first..).collect();
            tail.sort_by_key(|e| e.texture >= 0);
            self.emitters.extend(tail);
        }
        let detail = match name {
            "zk09_barrier" => Some(("zk09_barrier_detail", 10)),
            // Spawn both together: the cooked death sequence has 15 emitters, above FX_MAX_EMITTERS. Its two bursts of
            // 120 xels borrow the first system's two unused slots (fx_enable_overflow).
            "bs13_death_second" => Some(("bs13_death_second_detail", 8)),
            _ => None,
        };
        if let Some((detail, split)) = detail.filter(|_| count > 10) {
            let r = self.radius(first);
            self.systems.push((name.into(), first, split, r));
            let r = self.radius(first + split);
            self.systems
                .push((detail.into(), first + split, count - split, r));
        } else {
            let r = self.radius(first);
            self.systems.push((name.into(), first, count, r));
        }
        Ok(())
    }

    /// The shot atlas as the texture of a system that is never spawned (BS13_SHOT_SYSTEM in src/bs13_shot.h).
    fn add_shot_atlas(&mut self, quality: super::Quality) -> Result<(), String> {
        let (pixels, width, height) = bake_shot_atlas(&self.write(), quality)?;
        let texture = self.textures.len() as i32;
        self.textures.push((FMT_RGBA8, width, height, pixels, 1));
        let first = self.emitters.len();
        self.emitters.push(Emitter {
            texture,
            mesh: -1,
            flags: 0,
            blend: BLEND_TRANSLUCENT,
            duration: 1.0,
            delay: 0.0,
            loops: 1,
            bursts: Vec::new(),
            dists: [NO_DIST; D_COUNT],
            sub_h: 8,
            sub_v: 4,
            sub_rate: 0.0,
            kind: MAT_DEFAULT,
            extra: [-1; 2],
            scroll: 0.0,
            orbit: [NO_DIST; 3],
        });
        self.systems.push(("bs13_shot_atlas".into(), first, 1, 0.0));
        Ok(())
    }

    fn write(&self) -> Vec<u8> {
        let mut out = b"MN9E".to_vec();
        let put32 = |out: &mut Vec<u8>, v: u32| out.extend_from_slice(&v.to_le_bytes());
        let version = if self.emitters.iter().any(|e| e.orbit[0] != NO_DIST) {
            5
        } else if self.meshes.iter().any(|mesh| !mesh.basis.is_empty()) {
            4
        } else {
            3
        };
        for v in [
            version,
            self.textures.len() as u32,
            self.meshes.len() as u32,
            self.systems.len() as u32,
            self.emitters.len() as u32,
            self.pool.len() as u32,
        ] {
            put32(&mut out, v);
        }
        for (format, w, h, data, mips) in &self.textures {
            put32(&mut out, *format);
            out.extend_from_slice(&(*w as u16).to_le_bytes());
            out.extend_from_slice(&(*h as u16).to_le_bytes());
            out.extend_from_slice(&(*mips as u16).to_le_bytes());
            out.extend_from_slice(&0u16.to_le_bytes());
            put32(&mut out, data.len() as u32);
            out.extend_from_slice(data);
            out.resize(out.len() + (4 - data.len() % 4) % 4, 0);
        }
        for mesh in &self.meshes {
            put32(&mut out, (mesh.vertices.len() / 5) as u32);
            put32(&mut out, mesh.indices.len() as u32);
            if version >= 4 {
                put32(&mut out, u32::from(!mesh.basis.is_empty()));
            }
            for v in &mesh.vertices {
                out.extend_from_slice(&v.to_le_bytes());
            }
            for i in &mesh.indices {
                out.extend_from_slice(&i.to_le_bytes());
            }
            out.resize(out.len() + mesh.indices.len() * 2 % 4, 0);
            out.extend(mesh.basis.iter().flatten().copied());
        }
        for v in &self.pool {
            out.extend_from_slice(&(*v as f32).to_le_bytes());
        }
        for (name, first, count, radius) in &self.systems {
            let mut field = [0u8; 32];
            let n = name.len().min(31);
            field[..n].copy_from_slice(&name.as_bytes()[..n]);
            out.extend_from_slice(&field);
            put32(&mut out, *first as u32);
            put32(&mut out, *count as u32);
            out.extend_from_slice(&(*radius as f32).to_le_bytes());
        }
        for e in &self.emitters {
            out.extend_from_slice(&e.texture.to_le_bytes());
            out.extend_from_slice(&e.mesh.to_le_bytes());
            put32(&mut out, e.flags);
            put32(&mut out, e.blend);
            out.extend_from_slice(&(e.duration as f32).to_le_bytes());
            out.extend_from_slice(&(e.delay as f32).to_le_bytes());
            out.extend_from_slice(&e.loops.to_le_bytes());
            put32(&mut out, e.bursts.len() as u32);
            let mut bursts = e.bursts.clone();
            bursts.resize(MAX_BURSTS, (0.0, 0));
            for (t, _) in &bursts {
                out.extend_from_slice(&(*t as f32).to_le_bytes());
            }
            for (_, c) in &bursts {
                put32(&mut out, *c);
            }
            let put_dist = |out: &mut Vec<u8>, d: &Dist| {
                put32(out, d.0);
                out.extend_from_slice(&d.1.to_le_bytes());
                out.push(d.2);
                out.push(d.3);
                out.extend_from_slice(&(d.4 as f32).to_le_bytes());
                out.extend_from_slice(&(d.5 as f32).to_le_bytes());
            };
            for d in &e.dists {
                put_dist(&mut out, d);
            }
            out.extend_from_slice(&e.sub_h.to_le_bytes());
            out.extend_from_slice(&e.sub_v.to_le_bytes());
            out.extend_from_slice(&(e.sub_rate as f32).to_le_bytes());
            put32(&mut out, e.kind);
            out.extend_from_slice(&e.extra[0].to_le_bytes());
            out.extend_from_slice(&e.extra[1].to_le_bytes());
            out.extend_from_slice(&(e.scroll as f32).to_le_bytes());
            if version == 5 {
                for d in &e.orbit {
                    put_dist(&mut out, d);
                }
            }
        }
        out
    }
}

pub fn run(ctx: &Context) -> Result<(), String> {
    export(ctx, SYSTEMS, "effects.bin")
}

/// An effects bank of the given (name, Cascade system paths) list; the Ray DLC job writes its own.
pub fn export(ctx: &Context, systems: &[System], out: &str) -> Result<(), String> {
    export_bank(ctx, systems, out, false)
}

/// The Colosseum's bank also holds Trinity's prerendered shots.
pub fn export_colosseum(ctx: &Context, systems: &[System], out: &str) -> Result<(), String> {
    export_bank(ctx, systems, out, true)
}

fn export_bank(ctx: &Context, systems: &[System], out: &str, shots: bool) -> Result<(), String> {
    let reader_resolver = ctx.resolver.fresh();
    let mut effects = Effects::new(&ctx.resolver, &reader_resolver, ctx.quality);
    for (name, paths) in systems {
        effects.add_system(name, paths)?;
    }
    if shots {
        effects.add_shot_atlas(ctx.quality)?;
    }
    ctx.write(out, &effects.write())
}

extern "C" {
    fn mn9_bs13_shot_atlas(
        bank: *const u8,
        size: usize,
        hq: c_int,
        width: *mut u32,
        height: *mut u32,
    ) -> *mut u8;
    fn mn9_free(pointer: *mut c_void);
}

/// Trinity's shots, simulated and rasterised by the game's own code (src/bs13_shot.h): RGBA8 pixels, width, height.
fn bake_shot_atlas(bank: &[u8], quality: super::Quality) -> Result<(Vec<u8>, u32, u32), String> {
    let (mut width, mut height) = (0, 0);
    // SAFETY: the callee copies `bank` and returns either null or width * height * 4 malloc'd bytes, freed here.
    unsafe {
        let pixels = mn9_bs13_shot_atlas(
            bank.as_ptr(),
            bank.len(),
            c_int::from(quality == super::Quality::High),
            &mut width,
            &mut height,
        );
        if pixels.is_null() {
            return Err("bs13_piece: could not prerender Trinity's shots".into());
        }
        let copy = std::slice::from_raw_parts(pixels, width as usize * height as usize * 4).to_vec();
        mn9_free(pixels.cast());
        Ok((copy, width, height))
    }
}

#[test]
#[ignore = "requires Linux retail game data; set MN9_TEST_SOURCE to the game installation"]
fn colosseum_effects_export_preserves_gm47_emitters() {
    let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
    let source = super::Source::open(std::path::Path::new(&root), super::DlcMode::None).unwrap();
    assert!(matches!(source.platform, super::Platform::Linux));
    let resolver = Resolver::new(&source.cooked).unwrap();
    for quality in [super::Quality::Standard, super::Quality::High] {
        let reader = resolver.fresh();
        let mut effects = Effects::new(&resolver, &reader, quality);
        for (name, paths) in super::stages::COLO_EFFECTS {
            effects.add_system(name, paths).unwrap();
        }
        let (_, first, count, _) = effects.systems.iter().find(|s| s.0 == "gm47_chip").unwrap();
        assert_eq!(*count, 4);
        let emitters = &effects.emitters[*first..*first + *count];
        let world = &emitters[..3];
        let local = &emitters[3];
        for (i, e) in emitters.iter().enumerate() {
            let is_local = i == 3;
            assert_eq!(e.flags & F_LOCAL != 0, is_local);
            assert_ne!(e.flags & F_KILL_ON_DEACTIVATE, 0);
            assert_eq!(e.flags & F_DELAY_FIRST_LOOP, 0);
            assert_eq!(e.loops, 0);
            assert!((e.duration - 0.2).abs() < 1e-6);
            assert!((e.delay - if is_local { 0.3 } else { 0.0 }).abs() < 1e-6);
            let rate = if is_local { 2.0 } else { 1.0 };
            let rate_samples = effects.values(&e.dists[D_SPAWN_RATE]);
            assert!(!rate_samples.is_empty() && rate_samples.iter().all(|&sample| sample == rate));
            assert_eq!(effects.meshes[e.mesh as usize].indices.len(), 36);
        }
        for (i, e) in world.iter().enumerate() {
            assert_eq!(
                (e.mesh, e.texture, e.blend),
                (world[0].mesh, world[0].texture, BLEND_TRANSLUCENT)
            );
            assert_eq!(effects.values(&e.dists[D_LIFETIME]), [1.0, 2.0, 1.0, 2.0]);
            assert!(world[..i]
                .iter()
                .all(|other| effects.values(&e.dists[D_LOCATION])
                    != effects.values(&other.dists[D_LOCATION])));
            assert_ne!(e.flags & F_SIZE_LIFE_SECONDS, 0);
            let d = &e.dists[D_SIZE_LIFE];
            assert_eq!((d.1, d.2, d.4), (13, 3, 20.0));
            assert!((d.5 - 0.4).abs() < 1e-6);
            let size = effects.values(d);
            assert_eq!(&size[..3], &[1.0; 3]);
            assert_eq!(&size[size.len() - 3..], &[0.0; 3]);
            let color = effects.values(&e.dists[D_COLOR]);
            let alpha = effects.values(&e.dists[D_ALPHA]);
            assert!(color[..3]
                .iter()
                .zip([0.0, 0.1, 0.05])
                .all(|(a, b)| (a - b).abs() < 1e-6));
            assert_eq!(&color[color.len() - 3..], &[0.0, 0.5, 1.0]);
            assert_eq!((alpha[0], *alpha.last().unwrap()), (1.0, 0.0));
        }
        assert_eq!(local.blend, BLEND_OPAQUE);
        assert_ne!(local.mesh, world[0].mesh);
        assert_ne!(local.texture, world[0].texture);
        assert_eq!(local.flags & F_SIZE_LIFE_SECONDS, 0);
        assert_ne!(local.dists[D_ACCEL], NO_DIST);
        let mask = &effects.textures[world[0].texture as usize].3;
        assert!(mask.chunks_exact(4).all(|p| p == [p[3]; 4]));
        let wall = &effects.textures[local.texture as usize].3;
        assert!(wall.chunks_exact(4).all(|p| p[3] == 255));
        assert!(wall.chunks_exact(4).any(|p| p != &wall[..4]));
        assert!(effects.write().starts_with(b"MN9E"));
    }
}

#[test]
#[ignore = "requires Linux retail game data; set MN9_TEST_SOURCE to the game installation"]
fn colosseum_trinity_shards_use_xel_material() {
    let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
    let source = super::Source::open(std::path::Path::new(&root), super::DlcMode::None).unwrap();
    assert!(matches!(source.platform, super::Platform::Linux));
    let resolver = Resolver::new(&source.cooked).unwrap();
    for quality in [super::Quality::Standard, super::Quality::High] {
        let reader = resolver.fresh();
        let mut effects = Effects::new(&resolver, &reader, quality);
        for (name, paths) in super::stages::COLO_EFFECTS
            .iter()
            .copied()
            .filter(|(name, _)| matches!(*name, "bs13_death_second" | "bs13_eclosion"))
        {
            effects.add_system(name, paths).unwrap();
        }
        for (name, count, shards) in [
            ("bs13_death_second_detail", 7, &[3][..]),
            ("bs13_eclosion", 6, &[2, 3][..]),
        ] {
            let (_, first, actual_count, _) = effects.systems.iter().find(|s| s.0 == name).unwrap();
            assert_eq!(*actual_count, count);
            for &shard in shards {
                let emitter = &effects.emitters[*first + shard];
                assert_eq!(
                    (emitter.texture, emitter.kind),
                    (-1, MAT_TRINITY_XEL),
                    "{name} emitter {shard}"
                );
            }
        }
    }
}

#[test]
#[ignore = "requires Linux retail game data; set MN9_TEST_SOURCE to the game installation"]
fn colosseum_bs13_back_effect() {
    let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
    let source = super::Source::open(std::path::Path::new(&root), super::DlcMode::None).unwrap();
    let resolver = Resolver::new(&source.cooked).unwrap();
    let (name, paths) = super::stages::COLO_EFFECTS
        .iter()
        .copied()
        .find(|(name, _)| *name == "bs13_back")
        .unwrap();
    for quality in [super::Quality::Standard, super::Quality::High] {
        let reader = resolver.fresh();
        let mut effects = Effects::new(&resolver, &reader, quality);
        effects.add_system(name, paths).unwrap();
        let (key, first, count, _) = &effects.systems[0];
        assert_eq!(key, name);
        assert_eq!(*count, 1);
        let e = &effects.emitters[*first];
        assert_eq!(
            (e.mesh, e.blend, e.kind),
            (-1, BLEND_TRANSLUCENT, MAT_DEFAULT)
        );
        assert_eq!(e.flags & (F_LOCAL | F_DELAY_FIRST_LOOP), 0);
        assert_eq!(e.loops, 0);
        assert!((e.delay - 0.1).abs() < 1e-6 && (e.duration - 0.3).abs() < 1e-6);
        assert_eq!(e.bursts, [(0.0, 10)]);
        let values = |slot: usize| effects.values(&e.dists[slot]);
        assert_eq!(values(D_SPAWN_RATE), [25.0; 2]);
        assert_eq!(&values(D_LIFETIME)[..2], &[1.0, f64::from(1.3_f32)]);
        assert_eq!(
            &values(D_LOCATION)[..6],
            &[-200.0, -1000.0, -1000.0, 100.0, 1000.0, 1000.0]
        );
        // Cascade and the effect bank both store XYZ; Emitter_0 has no rotation.
        assert_eq!(
            &values(D_VELOCITY)[..6],
            &[0.0, 0.0, 400.0, 0.0, 0.0, 200.0]
        );
        assert_eq!(&values(D_SIZE)[..6], &[50.0, 50.0, 50.0, 70.0, 70.0, 70.0]);
        assert_eq!(values(D_SIZE_LIFE), [1.0, 1.0, 1.0, 2.0, 2.0, 2.0]);
        let rgb = values(D_COLOR);
        assert_eq!(rgb.len(), 63);
        assert_eq!(&rgb[..3], &[0.5, 0.0, 0.0]);
        assert_eq!(&rgb[30..33], &[0.0; 3]);
        assert_eq!(&rgb[60..], &[0.0, 0.0, 0.5]);
        let alpha = values(D_ALPHA);
        assert_eq!(alpha.len(), 21);
        assert!(alpha[..15].iter().all(|&a| a == 1.0));
        assert!((alpha[17] - 0.5).abs() < 1e-6);
        assert_eq!(alpha[20], 0.0);
        assert_eq!(
            e.texture,
            effects.texture_ids["eff_xel_m eff_panel_tex alpha"]
        );
        let mask = &effects.textures[e.texture as usize].3;
        assert!(mask.chunks_exact(4).all(|p| p == [p[3]; 4]));
        assert!(mask.chunks_exact(4).any(|p| p[3] > 0));
        assert!(mask.chunks_exact(4).any(|p| p[3] < 255));
    }
}

#[test]
#[ignore = "requires Linux retail game data; set MN9_TEST_SOURCE to the game installation"]
fn colosseum_updraft_effects() {
    let root = std::env::var_os("MN9_TEST_SOURCE").expect("set MN9_TEST_SOURCE");
    let source = super::Source::open(std::path::Path::new(&root), super::DlcMode::None).unwrap();
    assert!(matches!(source.platform, super::Platform::Linux));
    let resolver = Resolver::new(&source.cooked).unwrap();
    for quality in [super::Quality::Standard, super::Quality::High] {
        let reader = resolver.fresh();
        let mut effects = Effects::new(&resolver, &reader, quality);
        let mut sheets = Vec::new();
        for (name, paths) in super::stages::COLO_EFFECTS
            .iter()
            .copied()
            .filter(|(name, _)| name.starts_with("Gm30_antigravity_"))
        {
            effects.add_system(name, paths).unwrap();
            let &(ref key, first, count, radius) = effects.systems.last().unwrap();
            assert_eq!(key, name);
            assert_eq!(count, 2);
            assert!(radius > 2000.0);
            let xel = &effects.emitters[first];
            assert_eq!(xel.loops, 0);
            assert!(effects
                .values(&xel.dists[D_SPAWN_RATE])
                .iter()
                .any(|&v| v > 0.0));
            let life = effects.values(&xel.dists[D_LIFETIME]);
            assert!(!life.is_empty() && life.iter().all(|&v| v > 0.0));
            let sheet = &effects.emitters[first + 1];
            assert_eq!(
                (sheet.loops, sheet.blend, sheet.kind, sheet.mesh),
                (1, BLEND_ADDITIVE, MAT_UPDRAFT, -1)
            );
            assert_eq!(sheet.bursts, [(0.0, 1)]);
            let life = effects.values(&sheet.dists[D_LIFETIME]);
            assert!(!life.is_empty() && life.iter().all(|&v| v == 0.0));
            assert!(effects.values(&sheet.dists[D_ALPHA])[0] > 0.0);
            assert_eq!(
                effects.texture_ids["eff_antigravity_m eff_lamp red"],
                sheet.texture
            );
            assert_eq!(
                effects.texture_ids["eff_antigravity_m water_mask red"],
                sheet.extra[0]
            );
            let params = effects.values(&sheet.dists[D_DYNAMIC]);
            assert_eq!(params.len(), 3);
            assert!(params.iter().all(|v| *v >= 0.0));
            assert!(!sheets.contains(&params));
            sheets.push(params);
        }
        assert_eq!(sheets.len(), 4);
        assert_eq!(&effects.write()[..4], b"MN9E");
    }
}

#[test]
fn sweep_shell_frames_follow_particle_and_rim_colours() {
    let curve = |dims, values: &[f64]| Distribution {
        op: 1.0,
        chunk: dims,
        time_scale: 1.0,
        start_time: 0.0,
        table: [0.0, 1.0]
            .into_iter()
            .chain(values.iter().copied())
            .collect(),
        dims,
    };
    let core = curve(3, &[0.1, 0.2, 0.4, 1.0, 0.0, 0.0]);
    let rim = [
        curve(1, &[0.1, 1.0]),
        curve(1, &[0.1, 1.0]),
        curve(1, &[0.2, 0.0]),
    ];
    let [w, h] = SHELL_TILE;
    let rgba = shell_ramp_rgba(&core, &rim, [2, 2]);
    let pixel = |frame: usize, x, y| {
        let i = ((frame / 2 * h + y) * 2 * w + frame % 2 * w + x) * 4;
        [rgba[i], rgba[i + 1], rgba[i + 2], rgba[i + 3]]
    };
    let first = pixel(0, 0, h / 2);
    let middle = pixel(2, 0, h / 2);
    let last = pixel(3, 0, h / 2);
    assert!(first[0] < first[1] && first[1] < first[2]);
    assert!(first[0] < middle[0] && middle[0] < last[0]);
    assert_eq!(last, [255, 0, 0, 255]);
    assert_eq!(pixel(3, w - 1, h / 2), [255, 255, 0, 255]);

    let sustain = shell_ramp_rgba(
        &curve(3, &[1.0, 0.0, 0.0]),
        &[curve(1, &[1.0]), curve(1, &[1.0]), curve(1, &[0.0])],
        [1, 1],
    );
    for (y, row) in sustain.chunks_exact(w * 4).enumerate() {
        let last_frame_row = ((h + y) * 2 * w + w) * 4;
        assert_eq!(row, &rgba[last_frame_row..last_frame_row + row.len()]);
    }
}

#[test]
fn ray_wave_dynamic_preserves_the_green_curve_and_validates_the_packed_channels() {
    let param = |name: &str, values: &[f32]| {
        let table = (values.len() as u32 + 2)
            .to_le_bytes()
            .into_iter()
            .chain(
                [0.0f32, 1.0]
                    .iter()
                    .chain(values)
                    .flat_map(|x| x.to_le_bytes()),
            )
            .collect();
        Props(vec![
            ("ParamName".into(), Value::Name(name.into())),
            (
                "ParamValue".into(),
                Value::Distribution(
                    Props(vec![
                        (
                            "LookupTable".into(),
                            Value::Raw("ArrayProperty".into(), table),
                        ),
                        ("LookupTableTimeScale".into(), Value::Float(2.0)),
                    ]),
                    1,
                ),
            ),
        ])
    };
    let mut params = [
        param("R", &[1.0]),
        param("G", &[1.0, 0.6, 0.2]),
        param("B", &[0.0]),
        param("Time", &[0.5]),
    ];
    let (green, time) = ray_wave_dynamic(&params).expect("packed wave inputs");
    assert_eq!(time, 0.5);
    assert_eq!(green.entries().len(), 3);
    assert!((green.value(0.75)[0] - 0.4).abs() < 1e-6);
    params[3] = param("Time", &[0.5, 1.0]);
    assert!(ray_wave_dynamic(&params).is_none());
}

#[test]
fn bs20_laser_keeps_the_mask_and_bakes_the_product_into_emission() {
    for (red, green) in [(0.0, 32u8), (0.5, 64), (1.0, 159)] {
        let electricity = Plane {
            w: 1,
            h: 1,
            red: vec![red],
        };
        assert_eq!(
            bs20_laser_rgba(&electricity, 2),
            [255, green, 0, 255].repeat(4)
        );
    }
    let electricity = Plane {
        w: 2,
        h: 1,
        red: vec![0.0, 1.0],
    };
    let rgba = bs20_laser_rgba(&electricity, 8);
    // The second row's second sample is nearly zero; the third row has a strong product.
    assert!(rgba[32..64].chunks_exact(4).all(|p| p[1] == 32));
    assert!(rgba[64..96]
        .chunks_exact(4)
        .all(|p| (126..=129).contains(&p[1])));
}

#[test]
fn quality_smoke_pairs_keep_source_detail_and_raw_mask_channels() {
    let fixture = super::quality_tests::Fixture::new();
    let resolver = crate::ue3::resolver::Resolver::new(&fixture.0).unwrap();
    for quality in [super::Quality::Standard, super::Quality::High] {
        for (smoke_size, noise_size) in [((32, 16), (8, 8)), ((8, 8), (32, 16)), ((32, 8), (8, 16))]
        {
            let mut effects = Effects {
                ex: Exporter::new(&resolver, TEXTURE_SIZE, quality),
                reader: Archetypes::new(&resolver),
                textures: Vec::new(),
                texture_ids: HashMap::new(),
                meshes: Vec::new(),
                mesh_ids: HashMap::new(),
                pool: Vec::new(),
                emitters: Vec::new(),
                systems: Vec::new(),
            };
            let smoke = effects.store_texture(
                "smoke",
                smoke_size.0,
                smoke_size.1,
                [96, 32, 12, 0].repeat(smoke_size.0 * smoke_size.1),
            );
            let noise = effects.store_texture(
                "noise",
                noise_size.0,
                noise_size.1,
                [128, 64, 32, 0].repeat(noise_size.0 * noise_size.1),
            );
            let mut ids = [smoke, noise, noise];
            effects.align_smoke_textures(&mut ids);
            assert_eq!(ids[2], noise);
            for (id, original, source, pixel) in [
                (ids[0], smoke, smoke_size, [96, 32, 12, 0]),
                (ids[1], noise, noise_size, [128, 64, 32, 0]),
            ] {
                let (_, w, h, pixels, mips) = &effects.textures[id as usize];
                if quality == super::Quality::High {
                    assert_eq!((*w, *h), (32, 16));
                    assert_eq!(*mips, effects.textures[ids[0] as usize].4);
                    assert!(pixels.chunks_exact(4).all(|p| p == pixel));
                } else {
                    assert_eq!(id, original);
                    assert_eq!((*w as usize, *h as usize), source);
                }
                let (_, w, h, _, _) = &effects.textures[original as usize];
                assert_eq!((*w as usize, *h as usize), source);
            }
            let count = effects.textures.len();
            let mut repeated = [smoke, noise, noise];
            effects.align_smoke_textures(&mut repeated);
            assert_eq!(repeated, ids);
            assert_eq!(effects.textures.len(), count);
        }
    }
}
