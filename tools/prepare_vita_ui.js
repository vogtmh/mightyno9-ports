/* Builds the game packages' launcher art from the AI-made placeholders in vita-ui/placeholder (the asset importer
   replaces it with SteamGridDB art). Requires ffmpeg on PATH (or FFMPEG). */
const fs=require('fs'),path=require('path'),{execFileSync}=require('child_process');
const root=path.resolve(__dirname,'..');
const ffmpeg=process.env.FFMPEG||'ffmpeg';
const cover=(w,h)=>`scale=${w}:${h}:force_original_aspect_ratio=increase:flags=lanczos,crop=${w}:${h}`;
const fit=(w,h)=>`scale=${w}:${h}:force_original_aspect_ratio=decrease:flags=lanczos,pad=${w}:${h}:(ow-iw)/2:(oh-ih)/2:color=black`;
// The Vita shell needs 8-bit palette PNGs.
const palette='split[a][b];[a]palettegen=reserve_transparent=0[p];[b][p]paletteuse=dither=sierra2_4a';
const images=[
    ['bubble.jpeg','sce_sys/icon0.png',`${cover(128,128)},${palette}`],
    ['card.jpeg','sce_sys/livearea/contents/bg.png',`${cover(840,500)},${palette}`],
    ['button.jpeg','sce_sys/livearea/contents/startup.png',`${fit(280,158)},${palette}`]
];
for(const [density,size] of Object.entries({mdpi:48,hdpi:72,xhdpi:96,xxhdpi:144,xxxhdpi:192}))
    images.push(['bubble.jpeg',`android/app/src/main/res/mipmap-${density}/ic_launcher.png`,cover(size,size)]);
for(const [input,target,filter] of images) {
    const output=path.join(root,target);
    fs.mkdirSync(path.dirname(output),{recursive:true});
    execFileSync(ffmpeg,['-v','error','-i',path.join(root,'vita-ui','placeholder',input),
        '-filter_complex',`[0:v]${filter}`,'-frames:v','1','-update','1','-y',output],{stdio:'inherit'});
    console.log(target);
}