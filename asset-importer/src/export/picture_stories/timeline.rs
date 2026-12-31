use std::rc::Rc;
use super::super::audio::{Alternatives, AudioExporter};
use super::super::exporter::{int_array, name_value, object_value};
use super::super::movie::{self, Bitmap, Instance};
use super::super::{message, Context};
use crate::swf::{Character, Movie};
use crate::ue3::package::{props_array, Package, Props};

fn array(pkg: &Package, props: &Props, key: &str) -> Result<Vec<Props>, String> {
    props.raw(key).map_or(Ok(Vec::new()), |raw| props_array(&pkg.names, raw))
}
fn boolean(props: &Props, key: &str) -> bool { matches!(props.get(key), Some(crate::ue3::Value::Bool(true))) }
fn enumeration(props: &Props, key: &str) -> String {
    name_value(props, key).unwrap_or_default().rsplit('_').next().unwrap_or("").to_owned()
}
fn fixed(out: &mut Vec<u8>, text: &str, width: usize) -> Result<(), String> {
    if text.len() >= width { return Err(format!("picture field too long: {text}")); }
    out.extend_from_slice(text.as_bytes());
    out.resize(out.len() + width - text.len(), 0);
    Ok(())
}
#[derive(Clone)]
enum Action {
    Picture(usize), PictureReady(usize), PictureOut(usize), PictureDone(usize),
    Message(usize), MessageReady(usize), MessageOut(usize), MessageDone(usize), Command(bool, usize, usize),
}
struct Sound { time: f64, operation: u32, cue: String, volume: f64, fade: f64 }
struct Page { start: f64, end: f64, text: String, cue: String }
struct Segment { time: f64, start: usize, end: usize }
struct Compile<'a> {
    pkg: &'a Package, messages: Vec<Props>, pictures: Vec<Props>, duration: Vec<f64>,
    labels: Vec<(usize, usize, usize)>, rate: f64, queue: Vec<(f64, Action)>,
    sounds: Vec<Sound>, pages: Vec<Page>, segments: Vec<Segment>, picture: usize, message: usize,
    picture_ready: f64, picture_exiting: bool, finished: Option<f64>,
}
impl Compile<'_> {
    fn enqueue(&mut self, time: f64, action: Action) { self.queue.push((time, action)); }
    fn commands(&mut self, picture: bool, index: usize, timing: &str, time: f64) -> Result<(), String> {
        let parent = if picture { &self.pictures[index] } else { &self.messages[index] };
        for (index_command, props) in array(self.pkg, parent, "CommandDataArray")?.iter().enumerate() {
            if enumeration(props, "Timing") == timing {
                self.enqueue(time + props.number("WaitTime").unwrap_or(0.0), Action::Command(picture, index, index_command));
            }
        }
        Ok(())
    }
    fn command(&mut self, picture: bool, parent: usize, index: usize, time: f64) -> Result<(), String> {
        let props = &if picture { &self.pictures } else { &self.messages }[parent];
        let commands = array(self.pkg, props, "CommandDataArray")?;
        let command = commands.get(index).ok_or("invalid picture command index")?;
        let integers = int_array(command.raw("ValueIntArray").unwrap_or(&[]));
        let scalars: Vec<_> = int_array(command.raw("ValueFloatArray").unwrap_or(&[])).iter()
            .map(|value| f32::from_bits(*value as u32) as f64).collect();
        let mut delay = 0.0;
        match enumeration(command, "Command").as_str() {
            "None" | "SetVisible" => {},
            "MessageStart" => self.enqueue(time, Action::Message(0)),
            "NextMessageStart" => self.enqueue(time, Action::Message(self.message + 1)),
            "PictureEnd" => self.enqueue(time.max(self.picture_ready), Action::PictureOut(self.picture)),
            "NextPictureStart" => self.enqueue(time, Action::Picture(self.picture + 1)),
            "FadeIn" | "FadeOut" => {
                delay = scalars.first().copied().unwrap_or(0.0);
                self.sounds.push(Sound { time, operation: 2, cue: String::new(),
                    volume: if enumeration(command, "Command") == "FadeOut" { 1.0 } else { 0.0 }, fade: delay });
            },
            "PlaySound" | "StopSound" => {
                for (offset, sound) in integers.iter().enumerate() {
                    self.sounds.push(Sound { time, operation: if enumeration(command, "Command") == "PlaySound" { 0 } else { 1 },
                        cue: format!("sound_{sound}"), volume: 1.0, fade: scalars.get(offset).copied().unwrap_or(0.0) });
                }
            },
            "SetSkipEnable" => self.sounds.push(Sound { time, operation: 3, cue: String::new(),
                volume: (integers.first().copied().unwrap_or(0) != 0) as u32 as f64, fade: 0.0 }),
            "NotifyEnd" => self.finished = Some(time),
            other => return Err(format!("unsupported picture command {other}")),
        }
        let next = command.number("NextIndex").unwrap_or(-1.0) as i32;
        if next >= 0 {
            let next_props = commands.get(next as usize).ok_or("picture command link out of range")?;
            if enumeration(next_props, "Timing") == "None" {
                self.enqueue(time + delay + next_props.number("WaitTime").unwrap_or(0.0), Action::Command(picture, parent, next as usize));
            }
        }
        Ok(())
    }
    fn process(&mut self, action: Action, time: f64) -> Result<(), String> {
        match action {
            Action::Command(picture, parent, index) => self.command(picture, parent, index, time)?,
            Action::Picture(index) => {
                if index >= self.pictures.len() { return Err("picture index out of range".into()); }
                self.picture = index;
                self.picture_exiting = false;
                let (start, hold, _) = self.labels[index];
                let fade = if boolean(&self.pictures[index], "bSkipIn") { 0.0 } else { (hold - start) as f64 / self.rate };
                self.segments.push(Segment { time, start, end: hold.saturating_sub(1) });
                self.picture_ready = time + fade + self.pictures[index].number("DisplayTime").unwrap_or(0.0);
                self.commands(true, index, "InStart", time)?;
                self.enqueue(time + fade, Action::PictureReady(index));
            },
            Action::PictureReady(index) => self.commands(true, index, "InEnd", time)?,
            Action::PictureOut(index) => {
                if self.picture_exiting || self.picture != index { return Ok(()); }
                self.picture_exiting = true;
                let (_, start, end) = self.labels[index];
                let fade = if boolean(&self.pictures[index], "bSkipOut") { 0.0 } else { (end - start) as f64 / self.rate };
                self.segments.push(Segment { time, start, end: end.saturating_sub(1) });
                self.commands(true, index, "OutStart", time)?;
                self.enqueue(time + fade, Action::PictureDone(index));
            },
            Action::PictureDone(index) => {
                self.commands(true, index, "OutEnd", time)?;
                if enumeration(&self.pictures[index], "EndType") == "AutoNext" && index + 1 < self.pictures.len() {
                    self.enqueue(time + self.pictures[index].number("WaitTime").unwrap_or(0.0), Action::Picture(index + 1));
                }
            },
            Action::Message(index) => {
                if index >= self.messages.len() { return Err(format!("message index {index} out of range")); }
                self.message = index;
                let fade = if boolean(&self.messages[index], "bSkipIn") { 0.0 } else { 0.5 };
                self.commands(false, index, "InStart", time)?;
                self.enqueue(time + fade, Action::MessageReady(index));
            },
            Action::MessageReady(index) => {
                let props = &self.messages[index];
                let raw = props.raw("Message").ok_or("picture message has no text")?;
                let text = crate::language::record_localized(raw)?;
                let span = self.duration[index].max(props.number("DisplayTime").unwrap_or(2.0));
                self.pages.push(Page { start: time, end: time + span, text, cue: format!("voice_{index}") });
                if self.duration[index] > 0.0 { self.sounds.push(Sound { time, operation: 0, cue: format!("voice_{index}"), volume: 1.0, fade: 0.0 }); }
                self.commands(false, index, "InEnd", time)?;
                self.enqueue(time + span, Action::MessageOut(index));
            },
            Action::MessageOut(index) => {
                let fade = if boolean(&self.messages[index], "bSkipOut") { 0.0 } else { 0.5 };
                self.commands(false, index, "OutStart", time)?;
                self.enqueue(time + fade, Action::MessageDone(index));
            },
            Action::MessageDone(index) => {
                self.commands(false, index, "OutEnd", time)?;
                if enumeration(&self.messages[index], "EndType") == "AutoNext" && index + 1 < self.messages.len() {
                    self.enqueue(time + self.messages[index].number("WaitTime").unwrap_or(0.0), Action::Message(index + 1));
                }
            },
        }
        Ok(())
    }
}
fn duration(audio: &AudioExporter, alternatives: &Alternatives) -> f64 {
    alternatives.iter().flat_map(|(_, layers)| layers).filter_map(|(wave, _, pitch, _, _)|
        audio.waves.get(*wave as usize).map(|(_, seconds)| seconds / pitch.max(0.01))).fold(0.0, f64::max)
}
fn seek(instance: &mut Instance, movie: &Movie, target: usize) -> Result<bool, String> {
    if instance.timeline.label("1_in").is_some() {
        instance.jump(movie, target, &mut Vec::new())?;
        instance.stopped = true;
        return Ok(true);
    }
    for item in instance.items.values_mut() {
        if let Some(child) = item.instance.as_mut() { if seek(child, movie, target)? { return Ok(true); } }
    }
    Ok(false)
}
pub(super) fn export(ctx: &Context, package: &str, name: &str, id: u32) -> Result<(), String> {
    let pkg = ctx.resolver.package(package)?;
    let movie = movie::movie_of(&pkg, &format!("{name}.{name}"))?;
    let archetype = pkg.exports.iter().enumerate().find(|(offset, entry)| {
        pkg.class_of(entry) == "MN9UIDemo" && pkg.full_path(*offset as i32 + 1).contains(
            if id == 10 { "UIDemo02" } else if id == 11 { "UIDemo03" } else { name.strip_prefix("PictureDemo").unwrap_or(name) })
    }).map(|(offset, _)| offset as i32 + 1).ok_or("picture demo without UIDemo archetype")?;
    let props = pkg.read_object(archetype)?.0;
    let pictures = array(&pkg, &props, "PictureDataArray")?;
    let messages = array(&pkg, &props, "MessageDataArray")?;
    let timeline = movie.characters().find_map(|(_, character)| match character {
        Character::Sprite(timeline) if timeline.label("1_in").is_some() => Some(timeline), _ => None,
    }).ok_or("picture demo without labeled picture timeline")?;
    let mut labels = Vec::new();
    for picture in 1..=pictures.len() {
        labels.push((timeline.label(&format!("{picture}_in")).ok_or("missing picture in label")?,
            timeline.label(&format!("{picture}_out")).ok_or("missing picture out label")?,
            timeline.label(&format!("{}_in", picture + 1)).unwrap_or(timeline.frames.len())));
    }
    let mut audio = AudioExporter::new(ctx);
    let mut cues = Vec::new();
    let mut durations = Vec::new();
    for (index, message) in messages.iter().enumerate() {
        let voice = object_value(message, "Voice");
        if voice == 0 { durations.push(0.0); continue; }
        let cue = audio.cue(&[format!("{package}.{}", pkg.full_path(voice))])?;
        durations.push(duration(&audio, &cue));
        cues.push((format!("voice_{index}"), cue));
    }
    let mut tracks = AudioExporter::new(ctx);
    let mut music = Vec::new();
    let mut music_cue = None;
    for (index, sound) in int_array(props.raw("CommandSoundArray").unwrap_or(&[])).iter().enumerate() {
        if *sound == 0 { continue; }
        let path = format!("{package}.{}", pkg.full_path(*sound));
        if tracks.is_music(&path)? {
            if music_cue.is_some() { return Err(format!("{name}: more than one BGM")); }
            music = tracks.music_entries("laboratory", &path)?;
            music_cue = Some(format!("sound_{index}"));
            continue;
        }
        cues.push((format!("sound_{index}"), audio.cue(&[path])?));
    }
    let mut compile = Compile { pkg: &pkg, messages, pictures, duration: durations, labels, rate: movie.rate,
        queue: Vec::new(), sounds: Vec::new(), pages: Vec::new(), segments: Vec::new(),
        picture: 0, message: 0, picture_ready: 0.0, picture_exiting: false, finished: None };
    if boolean(&props, "bPictureStart") { compile.enqueue(0.0, Action::Picture(0)); }
    if boolean(&props, "bMessageStart") { compile.enqueue(0.0, Action::Message(0)); }
    for _ in 0..10000 {
        let Some((offset, _)) = compile.queue.iter().enumerate().min_by(|(_, left), (_, right)| left.0.total_cmp(&right.0)) else { break; };
        let (time, action) = compile.queue.remove(offset);
        if time > 900.0 { return Err("picture timeline exceeds fifteen minutes".into()); }
        if compile.finished.is_some_and(|end| time > end) { break; }
        compile.process(action, time)?;
    }
    let seconds = match compile.finished {
        Some(end) => end + 0.5,
        None if id == 10 && compile.messages.is_empty() => 0.0,
        None => return Err(format!("{name}: timeline deadlocked before NotifyEnd")),
    };
    if compile.pages.len() > 128 || compile.sounds.len() > 1024 || seconds < 0.0 { return Err("invalid picture timeline size".into()); }
    let mut root = Instance::new(Rc::new(movie.root.clone()));
    for _ in 0..30 { root.advance(&movie, &mut Vec::new())?; }
    let mut frames = Vec::new();
    let mut segment = 0;
    for frame in 0..(seconds.max(1.0) * 30.0).ceil() as usize {
        let time = frame as f64 / 30.0;
        while segment + 1 < compile.segments.len() && compile.segments[segment + 1].time <= time { segment += 1; }
        let part = compile.segments.get(segment).ok_or("picture demo has no pictures")?;
        let tick = (part.start + ((time - part.time).max(0.0) * movie.rate) as usize).min(part.end);
        if !seek(&mut root, &movie, tick)? { return Err("picture sprite not instantiated".into()); }
        let mut quads = Vec::new();
        root.quads(&movie, &crate::swf::IDENTITY, &crate::swf::NO_CX, 0, &mut quads)?;
        frames.push(quads);
    }
    let art = movie::write_movie(30.0, &frames, &vec![0; frames.len()], &mut |bitmap| {
        let Bitmap::Id(bitmap) = bitmap else { return Err("unexpected named picture texture".into()); };
        let image = movie.images.get(bitmap).ok_or("missing picture bitmap")?;
        let rgba = movie::texture_rgba(&pkg, &ctx.source.cooked, &format!("{name}.{}", movie::stem(&image.file)))?;
        Ok(movie::stage_texture_quality(&rgba, image.width as f64, image.height as f64, ctx.quality))
    })?;
    let mut out = b"MN9P".to_vec();
    for value in [1, compile.pages.len() as u32, compile.sounds.len() as u32] { out.extend_from_slice(&value.to_le_bytes()); }
    out.extend_from_slice(&(seconds as f32).to_le_bytes());
    for page in compile.pages {
        for time in [page.start, page.end] { out.extend_from_slice(&(time as f32).to_le_bytes()); }
        out.extend(message::message_field(&page.text, 512)?);
        fixed(&mut out, &page.cue, 32)?;
    }
    compile.sounds.sort_by(|left, right| left.time.total_cmp(&right.time));
    for sound in &mut compile.sounds {
        // The BGM plays as the music bank's 'laboratory' (intro, then the loop), not as a cue.
        if music_cue.as_ref() == Some(&sound.cue) { sound.cue = "laboratory".into(); }
    }
    for sound in compile.sounds {
        out.extend_from_slice(&(sound.time as f32).to_le_bytes());
        out.extend_from_slice(&sound.operation.to_le_bytes());
        fixed(&mut out, &sound.cue, 32)?;
        out.extend_from_slice(&(sound.volume as f32).to_le_bytes());
        out.extend_from_slice(&(sound.fade as f32).to_le_bytes());
    }
    if id >= 20 && music.is_empty() { return Err(format!("{name}: no BGM")); }
    if !music.is_empty() { ctx.write(&format!("story/{id:02}/music.bin"), &tracks.write(&[], &music, &[]))?; }
    ctx.write(&format!("story/{id:02}/scene.bin"), &out)?;
    ctx.write(&format!("story/{id:02}/art.bin"), &art)?;
    ctx.write(&format!("story/{id:02}/audio.bin"), &audio.write(&cues, &[], &[]))
}