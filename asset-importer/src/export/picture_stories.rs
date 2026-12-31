use super::Context;
mod timeline;
mod credits;

pub const BASE_OUTPUTS: &[&str] = &[
    "story/10/scene.bin", "story/10/audio.bin", "story/10/art.bin",
    "story/11/scene.bin", "story/11/audio.bin", "story/11/art.bin",
    "story/30/scene.bin", "story/30/audio.bin", "story/30/music.bin", "story/30/art.bin",
];
pub const RAY_OUTPUTS: &[&str] = &[
    "story/20/scene.bin", "story/20/audio.bin", "story/20/music.bin", "story/20/art.bin",
    "story/21/scene.bin", "story/21/audio.bin", "story/21/music.bin", "story/21/art.bin",
    "story/22/scene.bin", "story/22/audio.bin", "story/22/music.bin", "story/22/art.bin",
    "story/23/scene.bin", "story/23/audio.bin", "story/23/music.bin", "story/23/art.bin",
    "story/24/scene.bin", "story/24/audio.bin", "story/24/music.bin", "story/24/art.bin",
    "story/25/scene.bin", "story/25/audio.bin", "story/25/music.bin", "story/25/art.bin",
    "story/26/scene.bin", "story/26/audio.bin", "story/26/music.bin", "story/26/art.bin",
];

pub fn run(ctx: &Context) -> Result<(), String> {
    let ray = super::players::ray_context(ctx)?;
    let sources = [
        ("SelectEv01_Persistent00", "PictureDemo02"),
        ("AfterEv08_Persistent00", "PictureDemo03"),
        ("dlcdatademopl03aest01_SF", "PictureDemo_Pl03_AE01"),
        ("dlcdatademopl03ae05_SF", "PictureDemo_Pl03_AE05"),
        ("dlcdatademopl03ae09_SF", "PictureDemo_Pl03_AE09"),
        ("dlcdatademopl03aest11_SF", "PictureDemo_Pl03_AE10"),
        ("dlcdatademopl03aest12_SF", "PictureDemo_Pl03_AE11"),
        ("dlcdatademopl03aest12_SF", "PictureDemo_Pl03_EP"),
        ("dlcdatademopl03sest01_SF", "PictureDemo_Pl03_SE01"),
    ];
    for (offset, (package, name)) in sources.iter().enumerate() {
        let context = if package.starts_with("dlc") {
            let Some(ray) = ray.as_ref() else { continue; };
            ray
        } else { ctx };
        timeline::export(context, package, name, if offset < 2 { offset as u32 + 10 } else { offset as u32 + 18 })?;
        ctx.step((offset + 1) as f32 / sources.len() as f32);
    }
    if ray.is_none() {
        for name in RAY_OUTPUTS { let _ = std::fs::remove_file(ctx.out.join(name)); }
    }
    credits::export(ctx)
}