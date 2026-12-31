#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Language {
    pub code: &'static str,
    pub label: &'static str,
    pub slot: usize,
}

pub const TEXT_LANGUAGES: [Language; 11] = [
    Language {
        code: "en",
        label: "English",
        slot: 0,
    },
    Language {
        code: "fr",
        label: "French",
        slot: 1,
    },
    Language {
        code: "es",
        label: "Spanish",
        slot: 4,
    },
    Language {
        code: "it",
        label: "Italian",
        slot: 2,
    },
    Language {
        code: "de",
        label: "German",
        slot: 3,
    },
    Language {
        code: "pt",
        label: "Portuguese",
        slot: 8,
    },
    Language {
        code: "ru",
        label: "Russian",
        slot: 6,
    },
    Language {
        code: "ja",
        label: "Japanese",
        slot: 7,
    },
    Language {
        code: "ko",
        label: "Korean",
        slot: 9,
    },
    Language {
        code: "zh-Hans",
        label: "Chinese (Simplified)",
        slot: 10,
    },
    Language {
        code: "zh-Hant",
        label: "Chinese (Traditional)",
        slot: 11,
    },
];

pub const AUDIO_LANGUAGES: [&str; 3] = ["en", "fr", "ja"];

const MENU_TRANSLATIONS: &str = include_str!("menu_translations.tsv");
const TITLE_TRANSLATIONS: &str = "en\tde\tfr\tes\tit\tpt\tru\tja\tko\tzh-Hans\tzh-Hant
NEW GAME\tNEUES SPIEL\tNOUVELLE PARTIE\tPARTIDA NUEVA\tNUOVA PARTITA\tNOVO JOGO\tНОВАЯ ИГРА\t新しくゲームをはじめる\t새 게임\t新游戏\t新遊戲
LOAD GAME\tSPIEL LADEN\tCHARGER UNE PARTIE\tCARGAR PARTIDA\tCARICA PARTITA\tCARREGAR JOGO\tЗАГРУЗИТЬ ИГРУ\tロード\t불러오기\t读取游戏\t讀取遊戲
Continue from a save file.\tMit einem Spielstand fortfahren.\tContinuer à partir d'une sauvegarde.\tContinuar desde una partida guardada.\tContinua da una partita salvata.\tContinuar a partir de um jogo salvo.\tПродолжить с сохранённой игры.\tセーブデータから再開します。\t저장한 게임에서 계속합니다.\t从存档继续游戏。\t從存檔繼續遊戲。
Original game by Comcept / Inti Creates\tOriginalspiel von Comcept / Inti Creates\tJeu original par Comcept / Inti Creates\tJuego original de Comcept / Inti Creates\tGioco originale di Comcept / Inti Creates\tJogo original por Comcept / Inti Creates\tОригинальная игра от Comcept / Inti Creates\t原作：Comcept / Inti Creates\t원작: Comcept / Inti Creates\t原作：Comcept / Inti Creates\t原作：Comcept / Inti Creates
Vita port\tVita-Portierung\tPortage Vita\tVersión para Vita\tVersione Vita\tVersão para Vita\tВерсия для Vita\tVita移植版\tVita 이식판\tVita 移植版\tVita 移植版
";

fn menu_translation_patch(
    data: &str,
) -> Result<std::collections::BTreeMap<String, Vec<String>>, String> {
    let mut lines = data.lines();
    let columns: Vec<_> = lines
        .next()
        .ok_or("Missing menu translation header")?
        .split('\t')
        .collect();
    if columns.len() != TEXT_LANGUAGES.len() {
        return Err("Invalid menu translation language count".into());
    }
    let positions = TEXT_LANGUAGES
        .iter()
        .map(|language| {
            let matches: Vec<_> = columns
                .iter()
                .enumerate()
                .filter(|(_, code)| **code == language.code)
                .collect();
            if matches.len() != 1 {
                return Err(format!(
                    "Missing or duplicate menu translation language: {}",
                    language.code
                ));
            }
            Ok(matches[0].0)
        })
        .collect::<Result<Vec<_>, String>>()?;
    let mut patch = std::collections::BTreeMap::new();
    for (index, line) in lines.enumerate() {
        let values: Vec<_> = line.split('\t').collect();
        if values.len() != columns.len()
            || values
                .iter()
                .any(|value| value.trim().is_empty() || value.contains('\0'))
        {
            return Err(format!("Invalid menu translation row {}", index + 2));
        }
        let translations: Vec<_> = positions
            .iter()
            .map(|&position| values[position].to_owned())
            .collect();
        let english = translations[0].clone();
        if patch.insert(english.clone(), translations).is_some() {
            return Err(format!("Duplicate menu translation key: {english}"));
        }
    }
    if patch.is_empty() {
        return Err("Empty menu translation patch".into());
    }
    Ok(patch)
}

fn apply_menu_translation_patch(
    entries: &mut std::collections::BTreeMap<String, String>,
    patch: &std::collections::BTreeMap<String, Vec<String>>,
    language: usize,
) {
    for (english, translations) in patch {
        entries
            .entry(english.clone())
            .or_insert_with(|| translations[language].clone());
    }
}

thread_local! {
    static CATALOG: std::cell::RefCell<std::collections::BTreeMap<String, Vec<String>>> = Default::default();
}

pub fn reset_catalog() {
    CATALOG.with(|catalog| catalog.borrow_mut().clear());
}

pub fn record_localized(raw: &[u8]) -> Result<String, String> {
    record_localized_map(raw, |text, _| Ok(text.to_owned()))
}

/// One entry: English key and one translation per TEXT_LANGUAGES entry (the first recording wins).
pub fn record_translations(english: &str, translations: Vec<String>) {
    CATALOG.with(|catalog| {
        catalog
            .borrow_mut()
            .entry(english.to_owned())
            .or_insert(translations);
    });
}

pub fn record_localized_map(
    raw: &[u8],
    map: impl Fn(&str, usize) -> Result<String, String>,
) -> Result<String, String> {
    let english = map(&localized(raw, 0)?, 0)?;
    let count = i32::from_le_bytes(raw[..4].try_into().unwrap()) as usize;
    let translations = TEXT_LANGUAGES
        .iter()
        .map(|language| {
            if language.slot < count {
                map(&localized(raw, language.slot)?, language.slot)
            } else {
                Ok(english.clone())
            }
        })
        .collect::<Result<Vec<_>, _>>()?;
    CATALOG.with(|catalog| {
        catalog
            .borrow_mut()
            .entry(english.clone())
            .or_insert(translations);
    });
    Ok(english)
}

fn decode_catalog(bytes: &[u8]) -> Result<std::collections::BTreeMap<String, String>, String> {
    if bytes.get(..8) != Some(b"MNLC\x01\0\0\0") {
        return Err("Invalid translation catalogue header".into());
    }
    let mut offset = 8_usize;
    let mut word = || -> Result<usize, String> {
        let value = bytes
            .get(offset..offset + 4)
            .ok_or("Truncated translation catalogue")?;
        offset += 4;
        Ok(u32::from_le_bytes(value.try_into().unwrap()) as usize)
    };
    let count = word()?;
    if count > bytes.len().saturating_sub(12) / 8 {
        return Err("Invalid translation catalogue entry count".into());
    }
    let mut catalog = std::collections::BTreeMap::new();
    for _ in 0..count {
        let mut pair = Vec::with_capacity(2);
        for _ in 0..2 {
            let size = bytes
                .get(offset..offset + 4)
                .ok_or("Truncated translation catalogue")?;
            let size = u32::from_le_bytes(size.try_into().unwrap()) as usize;
            offset += 4;
            let end = offset
                .checked_add(size)
                .ok_or("Translation catalogue length overflow")?;
            let text = bytes
                .get(offset..end)
                .ok_or("Truncated translation catalogue")?;
            pair.push(
                std::str::from_utf8(text)
                    .map_err(|error| error.to_string())?
                    .to_owned(),
            );
            offset = end;
        }
        catalog.insert(pair.remove(0), pair.remove(0));
    }
    if offset != bytes.len() {
        return Err("Trailing bytes in translation catalogue".into());
    }
    Ok(catalog)
}

fn encode_catalog(catalog: &std::collections::BTreeMap<String, String>) -> Vec<u8> {
    let mut output = b"MNLC".to_vec();
    output.extend(1_u32.to_le_bytes());
    output.extend((catalog.len() as u32).to_le_bytes());
    for (english, translation) in catalog {
        for text in [english, translation] {
            output.extend((text.len() as u32).to_le_bytes());
            output.extend(text.as_bytes());
        }
    }
    output
}

fn record_menu_aliases() {
    CATALOG.with(|catalog| {
        let mut catalog = catalog.borrow_mut();
        for (native, original) in [
            ("Text language", "Text Language"),
            ("Audio language", "Voice Language"),
            ("Game options", "Game Options"),
            ("GENERAL OPTIONS", "Game Options"),
            ("EX Mode", "EX MODE"),
            ("Move left", "Move Left"),
            ("Move right", "Move Right"),
            ("Best time", "Best Time"),
            ("Locked", "Locked."),
            ("Beck, quickly -- you must stop it before it\ndestroys the entire laboratory!",
             "Beck, quickly \u{2014} you must stop it before it\ndestroys the entire laboratory!"),
        ] {
            if let Some(translations) = catalog.get(original).cloned() {
                catalog.entry(native.to_owned()).or_insert(translations);
            }
        }
    });
}

fn menu_string_table(raw: &[u8]) -> Result<Vec<String>, String> {
    let mut reader = crate::ue3::package::Reader::new(raw, 0);
    let count = reader.count()?;
    if count > 4096 {
        return Err("Invalid menu string table count".into());
    }
    let values = (0..count)
        .map(|_| reader.fstring())
        .collect::<Result<Vec<_>, _>>()?;
    if reader.pos != raw.len() {
        return Err("Trailing menu string table data".into());
    }
    Ok(values)
}

/// A static string array (`name`, `name[1]`, ...) with one parallel array per language suffix.
fn record_static_table(properties: &crate::ue3::Props, name: &str) {
    let text = |key: String| match properties.get(&key) {
        Some(crate::ue3::Value::Str(value)) => Some(value.trim_end_matches('\0').to_owned()),
        _ => None,
    };
    let suffixes = [
        "", "FRA", "ESN", "ITA", "DEU", "POR", "RUS", "JPN", "KOR", "CHNS", "CHNT",
    ];
    for index in 1.. {
        let Some(english) = text(format!("{name}[{index}]")) else {
            break;
        };
        if english.is_empty() {
            continue;
        }
        let translations = suffixes
            .iter()
            .map(|suffix| {
                text(format!("{name}{suffix}[{index}]"))
                    .filter(|value| !value.is_empty())
                    .unwrap_or_else(|| english.clone())
            })
            .collect();
        CATALOG.with(|catalog| {
            catalog.borrow_mut().entry(english).or_insert(translations);
        });
    }
}

/// A parallel string table: `name` holds the English entries, `name` + language suffix the translations.
fn record_menu_key_names(properties: &crate::ue3::Props, name: &str) -> Result<(), String> {
    let Some(raw) = properties.raw(name) else {
        return Ok(());
    };
    let english = menu_string_table(raw)?;
    let mut tables = Vec::new();
    for suffix in [
        "", "FRA", "ESN", "ITA", "DEU", "POR", "RUS", "JPN", "KOR", "CHNS", "CHNT",
    ] {
        let values = properties
            .raw(&format!("{name}{suffix}"))
            .map(menu_string_table)
            .transpose()?
            .unwrap_or_else(|| english.clone());
        if values.len() != english.len() {
            return Err(format!("{name}{suffix}: mismatched key-name count"));
        }
        tables.push(values);
    }
    CATALOG.with(|catalog| {
        let mut catalog = catalog.borrow_mut();
        for (index, key) in english.iter().enumerate() {
            if key.is_empty() || key == "\u{2015}" {
                continue;
            }
            let translations = tables
                .iter()
                .map(|values| {
                    if values[index].is_empty() {
                        key.clone()
                    } else {
                        values[index].clone()
                    }
                })
                .collect();
            catalog.entry(key.clone()).or_insert(translations);
        }
    });
    Ok(())
}

/// Localized-array slot -> the suffix of per-language .int keys (TFArrayFRA, ...).
const SLOT_SUFFIXES: [&str; 12] = [
    "", "FRA", "ITA", "DEU", "ESN", "", "RUS", "JPN", "POR", "KOR", "CHNS", "CHNT",
];
/// Highlight on / off inside a catalogue string (drawn in the source's TFArray colour).
pub const HIGHLIGHT_ON: char = '\u{0b}';
pub const HIGHLIGHT_OFF: char = '\u{0c}';

/// Full-width forms the Latin (Windows-1252) fonts lack become their ASCII twins.
pub fn latin_fold(text: &str) -> String {
    text.chars()
        .map(|c| match c {
            '\u{3000}' => ' ',
            '\u{ff01}'..='\u{ff5e}' => char::from_u32(c as u32 - 0xfee0).unwrap(),
            _ => c,
        })
        .collect()
}

/// Whether src/language.h language_latin can store the character.
fn windows_1252(c: char) -> bool {
    const HIGH: &str = "\u{20ac}\u{201a}\u{0192}\u{201e}\u{2026}\u{2020}\u{2021}\u{02c6}\u{2030}\u{0160}\u{2039}\u{0152}\
        \u{017d}\u{2018}\u{2019}\u{201c}\u{201d}\u{2022}\u{2013}\u{2014}\u{02dc}\u{2122}\u{0161}\u{203a}\u{0153}\u{017e}\u{0178}";
    (c != '\0' && (c as u32) < 0x80)
        || ((c as u32) >= 0xa0 && (c as u32) <= 0xff)
        || HIGH.contains(c)
}

/// Marks the characters [start, end) of `text` with HIGHLIGHT_ON / HIGHLIGHT_OFF.
fn highlight(text: &str, start: usize, end: usize) -> String {
    let mut out = String::new();
    for (index, c) in text.chars().enumerate() {
        if index == start {
            out.push(HIGHLIGHT_ON);
        }
        if index == end {
            out.push(HIGHLIGHT_OFF);
        }
        out.push(c);
    }
    if end >= text.chars().count() && start < end {
        out.push(HIGHLIGHT_OFF);
    }
    out
}

/// `(Start=a,End=b,Color=...)` -> (a, b).
fn int_range(value: &str) -> Option<(usize, usize)> {
    let start = value
        .split("Start=")
        .nth(1)?
        .split(',')
        .next()?
        .parse()
        .ok()?;
    let end = value
        .split("End=")
        .nth(1)?
        .split([',', ')'])
        .next()?
        .parse()
        .ok()?;
    Some((start, end))
}

/// The CokInfo help pop-ups (src/help_info.h): every InfoText slot of the help .int files, with each language's
/// TFArray highlight as markers. English keys use ASCII parentheses like the native table.
fn record_help_info(directory: &std::path::Path) -> Result<(), String> {
    for name in [
        "HelpInfoTutorialStage",
        "HelpInfoPowerStation",
        "HelpInfoWhiteHouse",
        "HelpInfoCallStage",
    ] {
        let text = crate::export::menu::read_int(&directory.join(format!("{name}.int")))?;
        for body in crate::export::menu::int_sections(&text).values() {
            let mut slots = Vec::new();
            let mut ranges = std::collections::HashMap::new();
            for line in body.lines().map(|line| line.trim_end_matches('\r')) {
                if let Some(value) = line.strip_prefix("InfoText=\"") {
                    let (quoted, _) = crate::export::menu::quoted(value)
                        .ok_or_else(|| format!("{name}: bad InfoText"))?;
                    slots.push(crate::export::menu::unquote(quoted).replace("/n", "\n"));
                } else if let Some((key, value)) = line.split_once('=') {
                    if let Some(suffix) = key.strip_prefix("TFArray") {
                        ranges.insert(
                            suffix.to_owned(),
                            int_range(value).ok_or_else(|| format!("{name}: bad {key}"))?,
                        );
                    }
                }
            }
            let Some(english) = slots.first().filter(|text| !text.is_empty()).cloned() else {
                continue;
            };
            let translations = TEXT_LANGUAGES
                .iter()
                .enumerate()
                .map(|(index, language)| {
                    let source = slots
                        .get(language.slot)
                        .filter(|text| !text.is_empty())
                        .unwrap_or(&english);
                    let marked = match ranges.get(SLOT_SUFFIXES[language.slot]) {
                        Some(&(start, end)) if language.slot != 0 => highlight(source, start, end),
                        _ => source.clone(),
                    };
                    if index < 6 {
                        latin_fold(&marked)
                    } else {
                        marked
                    }
                })
                .collect();
            CATALOG.with(|catalog| {
                catalog
                    .borrow_mut()
                    .entry(latin_fold(&english))
                    .or_insert(translations);
            });
        }
    }
    Ok(())
}

pub fn write_catalogs(
    context: &crate::export::Context,
    selection: &Selection,
    merge_existing: bool,
) -> Result<(), String> {
    let platform = context.source.platform;
    if platform.loose_tips() {
        record_help_info(
            &context
                .source
                .root
                .join(platform.game_dir())
                .join("Localization/INT"),
        )?;
    }
    let package = context.resolver.package("MN9Game")?;
    for index in 1..=package.exports.len() as i32 {
        let path = package.full_path(index);
        // CommonText also holds the stage names as a parallel table (LocalizedTextStageNameArray).
        let common = path == "CommonText.CommonText";
        if !path.starts_with("Default__MN9UI") && !common {
            continue;
        }
        let (properties, _) = package.read_object(index)?;
        record_menu_key_names(&properties, "LocalizedTextKeyNameArray")?;
        if common {
            record_static_table(&properties, "LocalizedTextStageNameArray");
        }
        for (name, _) in &properties.0 {
            if name.starts_with("LocalizedText")
                && !name.starts_with("LocalizedTextKeyNameArray")
                && !(common && name.contains("Array"))
            {
                if let Some(raw) = properties.raw(name) {
                    record_localized(raw)
                        .map_err(|error| format!("{}.{name}: {error}", package.full_path(index)))?;
                }
            }
        }
    }
    // The City's dialogue is native (src/tutorial_*.h), so its message archetypes are recorded here.
    for name in [
        "Map10_Tutorial_Persistent00",
        "Map10_TUT01",
        "Map10_TUT02",
        "Map10_TUT03",
        "Map10_TUT04",
        "Map10_TUT05",
        "Map10_TUT06",
        "Map10_TUT07",
        "BossKillRoom",
    ] {
        let Ok(package) = context.resolver.package(name) else {
            continue;
        };
        for (offset, export) in package.exports.iter().enumerate() {
            if !package.class_of(export).contains("Message") {
                continue;
            }
            let (properties, _) = package.read_object(offset as i32 + 1)?;
            let Some(raw) = properties.raw("TMDA") else {
                continue;
            };
            for page in crate::ue3::package::props_array(&package.names, raw)? {
                for field in ["Name", "Message"] {
                    if let Some(text) = page.raw(field) {
                        record_localized(text)?;
                    }
                }
            }
        }
    }
    record_menu_aliases();
    let patch = menu_translation_patch(MENU_TRANSLATIONS)?;
    let title_patch = menu_translation_patch(TITLE_TRANSLATIONS)?;
    CATALOG.with(|catalog| {
        let catalog = catalog.borrow();
        for code in &selection.text {
            let slot = TEXT_LANGUAGES
                .iter()
                .position(|language| language.code == code)
                .unwrap();
            let relative = format!("languages/{code}/text.bin");
            let path = context.out.join(&relative);
            let mut entries = if merge_existing {
                match std::fs::read(&path) {
                    Ok(bytes) => decode_catalog(&bytes)
                        .map_err(|error| format!("{}: {error}", path.display()))?,
                    Err(error) if error.kind() == std::io::ErrorKind::NotFound => {
                        Default::default()
                    }
                    Err(error) => return Err(format!("{}: {error}", path.display())),
                }
            } else {
                Default::default()
            };
            for (english, translations) in catalog.iter() {
                let mut text = translations[slot].clone();
                // Latin catalogues are read as Windows-1252 (src/language.h language_latin), which drops whole entries.
                if slot < 6 && !text.chars().all(windows_1252) {
                    text = latin_fold(&text);
                    if !text.chars().all(windows_1252) {
                        text = english.clone();
                    }
                }
                entries.insert(english.clone(), text);
            }
            apply_menu_translation_patch(&mut entries, &patch, slot);
            apply_menu_translation_patch(&mut entries, &title_patch, slot);
            context.write(&relative, &encode_catalog(&entries))?;
            if slot >= 6 {
                let characters = entries.values().flat_map(|text| text.chars()).collect();
                crate::export::message::language_font(context, code, &characters)?;
            }
        }
        context.write(
            "languages/catalogs.txt",
            format!("{}\n", selection.text.join("\n")).as_bytes(),
        )?;
        Ok(())
    })
}

pub fn localized(raw: &[u8], slot: usize) -> Result<String, String> {
    let word = |offset: usize| -> Result<i32, String> {
        raw.get(offset..offset + 4)
            .map(|bytes| i32::from_le_bytes(bytes.try_into().unwrap()))
            .ok_or_else(|| "Truncated localized string array".into())
    };
    let count = word(0)?;
    if count <= 0 || count > 64 || slot >= count as usize {
        return Err(format!(
            "Invalid localized string slot {slot} (count {count})"
        ));
    }
    let mut offset = 4;
    let mut english = String::new();
    for index in 0..=slot {
        let length = word(offset)?;
        offset += 4;
        let size = (length.unsigned_abs() as usize)
            .checked_mul(if length < 0 { 2 } else { 1 })
            .ok_or("Localized string length overflow")?;
        let bytes = raw
            .get(
                offset
                    ..offset
                        .checked_add(size)
                        .ok_or("Localized string offset overflow")?,
            )
            .ok_or("Truncated localized string")?;
        offset += size;
        let text = if length < 0 {
            String::from_utf16(
                &bytes
                    .chunks_exact(2)
                    .map(|pair| u16::from_le_bytes([pair[0], pair[1]]))
                    .collect::<Vec<_>>(),
            )
            .map_err(|error| error.to_string())?
        } else {
            bytes.iter().map(|&byte| byte as char).collect()
        };
        let text = text.trim_end_matches('\0').replace("/n", "\n");
        if index == 0 {
            english = text.clone();
        }
        if index == slot {
            return Ok(if text.is_empty() { english } else { text });
        }
    }
    unreachable!()
}

pub fn catalog_files(assets: &std::path::Path) -> Vec<(String, bool)> {
    let regular = |relative: &str| {
        assets
            .join(relative)
            .symlink_metadata()
            .is_ok_and(|metadata| metadata.file_type().is_file())
    };
    let directory = |relative: &str| {
        assets
            .join(relative)
            .symlink_metadata()
            .is_ok_and(|metadata| metadata.file_type().is_dir())
    };
    if !directory("languages") || !regular("languages/catalogs.txt") {
        return Vec::new();
    }
    let Ok(index) = std::fs::read_to_string(assets.join("languages/catalogs.txt")) else {
        return Vec::new();
    };
    let mut files = vec![("languages/catalogs.txt".into(), false)];
    let mut codes = std::collections::BTreeSet::new();
    for code in index.lines() {
        if !TEXT_LANGUAGES.iter().any(|language| language.code == code) || !codes.insert(code) {
            return Vec::new();
        }
        if !directory(&format!("languages/{code}")) {
            return Vec::new();
        }
        let relative = format!("languages/{code}/text.bin");
        if !regular(&relative) {
            return Vec::new();
        }
        files.push((relative, true));
        if TEXT_LANGUAGES
            .iter()
            .position(|language| language.code == code)
            .unwrap()
            >= 6
        {
            let font = format!("languages/{code}/font.bin");
            if !regular(&font) {
                return Vec::new();
            }
            files.push((font, true));
        }
    }
    if !codes.contains("en") {
        return Vec::new();
    }
    files
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Selection {
    pub text: Vec<String>,
    pub audio: Vec<String>,
}

impl Default for Selection {
    fn default() -> Self {
        Self {
            text: TEXT_LANGUAGES[..6]
                .iter()
                .map(|language| language.code.into())
                .collect(),
            audio: vec!["en".into()],
        }
    }
}

impl Selection {
    pub fn validate(&self) -> Result<(), String> {
        for code in &self.text {
            if !TEXT_LANGUAGES.iter().any(|language| language.code == code) {
                return Err(format!("Unknown text language: {code}"));
            }
        }
        for code in &self.audio {
            if !AUDIO_LANGUAGES.contains(&code.as_str()) {
                return Err(format!("Unknown audio language: {code}"));
            }
        }
        if !self.text.iter().any(|code| code == "en") || !self.audio.iter().any(|code| code == "en")
        {
            return Err("English text and audio are required as fallbacks.".into());
        }
        Ok(())
    }

    pub fn parse_list(value: &str, audio: bool) -> Result<Vec<String>, String> {
        let mut selection = Self::default();
        let mut codes = vec!["en".to_string()];
        for code in value.split(',').map(str::trim) {
            if !codes.iter().any(|known| known == code) {
                codes.push(code.into());
            }
        }
        if audio {
            selection.audio = codes.clone();
        } else {
            selection.text = codes.clone();
        }
        selection.validate()?;
        Ok(codes)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn help_highlights_and_latin_folding() {
        let text = "Keycard erhalten! \u{ff08}1/1\u{ff09}";
        assert_eq!(
            highlight(text, 18, 23),
            "Keycard erhalten! \u{b}\u{ff08}1/1\u{ff09}\u{c}"
        );
        assert_eq!(
            latin_fold(&highlight(text, 18, 23)),
            "Keycard erhalten! \u{b}(1/1)\u{c}"
        );
        assert!(windows_1252('é') && windows_1252('€') && windows_1252('\u{b}'));
        assert!(!windows_1252('①') && !windows_1252('\0') && !windows_1252('\u{81}'));
        assert_eq!(
            int_range("(Start=21,End=26,Color=0xff9600)"),
            Some((21, 26))
        );
    }

    #[test]
    fn menu_patch_texts_are_latin_encodable() {
        let patch = menu_translation_patch(MENU_TRANSLATIONS).unwrap();
        for (english, translations) in &patch {
            for text in std::iter::once(english).chain(&translations[1..6]) {
                assert!(text.chars().all(windows_1252), "{text:?}");
            }
        }
    }

    #[test]
    fn title_patch_covers_all_languages_without_replacing_existing_text() {
        let patch = menu_translation_patch(TITLE_TRANSLATIONS).unwrap();
        assert_eq!(patch.len(), 5);
        for (english, translations) in &patch {
            assert_eq!(translations.len(), TEXT_LANGUAGES.len());
            assert_eq!(&translations[0], english);
            assert!(translations
                .iter()
                .skip(1)
                .all(|text| !text.is_empty() && text != english));
        }
        let mut entries =
            std::collections::BTreeMap::from([("NEW GAME".into(), "Official title".into())]);
        apply_menu_translation_patch(&mut entries, &patch, 4);
        assert_eq!(entries["NEW GAME"], "Official title");
        assert_eq!(entries["LOAD GAME"], "SPIEL LADEN");
    }

    #[test]
    fn menu_patch_maps_language_columns_and_preserves_button_labels() {
        let patch = menu_translation_patch(MENU_TRANSLATIONS).unwrap();
        assert_eq!(patch["All Weapons"][1], "Toutes les armes");
        assert_eq!(patch["All Weapons"][4], "Alle Waffen");
        for key in ["Swap A/B + X/Y: On", "Swap A/B + X/Y: Off"] {
            assert!(patch[key].iter().all(|text| text.contains("A/B + X/Y")));
        }
    }

    #[test]
    fn menu_patch_preserves_existing_entries_and_english() {
        let patch = menu_translation_patch(MENU_TRANSLATIONS).unwrap();
        let mut entries = std::collections::BTreeMap::from([
            ("All Weapons".into(), "Official translation".into()),
            ("Retro Hero".into(), "Retro Hero".into()),
            ("Unrelated".into(), "Keep me".into()),
        ]);
        apply_menu_translation_patch(&mut entries, &patch, 1);
        assert_eq!(entries["All Weapons"], "Official translation");
        assert_eq!(entries["Retro Hero"], "Retro Hero");
        assert_eq!(entries["Unrelated"], "Keep me");
        assert_eq!(entries["Cheats"], "Triches");
        let mut english = Default::default();
        apply_menu_translation_patch(&mut english, &patch, 0);
        assert!(english.iter().all(|(key, value)| key == value));
    }

    #[test]
    fn menu_patch_rejects_bad_headers_rows_and_duplicates() {
        assert!(menu_translation_patch("").is_err());
        assert!(menu_translation_patch("en\tfr\nHello\tBonjour\n").is_err());
        assert!(
            menu_translation_patch(&MENU_TRANSLATIONS.replacen("\tde\t", "\tfr\t", 1)).is_err()
        );
        assert!(menu_translation_patch(&format!("{MENU_TRANSLATIONS}Bad row\n")).is_err());
        let duplicate = MENU_TRANSLATIONS.lines().nth(1).unwrap();
        assert!(menu_translation_patch(&format!("{MENU_TRANSLATIONS}{duplicate}\n")).is_err());
        assert!(menu_translation_patch(&MENU_TRANSLATIONS.replacen("Alle Waffen", "", 1)).is_err());
    }

    #[test]
    fn menu_key_tables_match_languages_and_require_parallel_lengths() {
        use crate::ue3::{Props, Value};
        let table = |text: &str| {
            let mut raw = 1_u32.to_le_bytes().to_vec();
            raw.extend(((text.len() + 1) as u32).to_le_bytes());
            raw.extend(text.as_bytes());
            raw.push(0);
            Value::Raw("ArrayProperty".into(), raw)
        };
        reset_catalog();
        let mut properties = Props(vec![
            ("LocalizedTextKeyNameArray".into(), table("Mouse Left")),
            (
                "LocalizedTextKeyNameArrayFRA".into(),
                table("Souris gauche"),
            ),
        ]);
        record_menu_key_names(&properties, "LocalizedTextKeyNameArray").unwrap();
        CATALOG.with(|catalog| {
            let catalog = catalog.borrow();
            assert_eq!(catalog["Mouse Left"][1], "Souris gauche");
            assert_eq!(catalog["Mouse Left"][2], "Mouse Left");
        });
        properties.0[1].1 = Value::Raw("ArrayProperty".into(), 0_u32.to_le_bytes().to_vec());
        assert!(record_menu_key_names(&properties, "LocalizedTextKeyNameArray").is_err());
        assert!(menu_string_table(&[0, 0, 0, 0, 1]).is_err());
        reset_catalog();
    }

    #[test]
    fn menu_aliases_reuse_official_translations_without_overwriting_exact_entries() {
        reset_catalog();
        let text = vec!["Text Language".to_string(), "Langue du texte".to_string()];
        let voice = vec!["Voice Language".to_string(), "Langue des voix".to_string()];
        let warning =
            "Beck, quickly \u{2014} you must stop it before it\ndestroys the entire laboratory!";
        let native_warning =
            "Beck, quickly -- you must stop it before it\ndestroys the entire laboratory!";
        let warning_translations = vec![
            warning.to_string(),
            "Arrete-le avant qu'il ne detruise le laboratoire !".to_string(),
        ];
        CATALOG.with(|catalog| {
            let mut catalog = catalog.borrow_mut();
            catalog.insert("Text Language".into(), text.clone());
            catalog.insert("Voice Language".into(), voice.clone());
            catalog.insert(
                "EX MODE".into(),
                vec!["EX MODE".into(), "MODE EX".into(), "EX-MODUS".into()],
            );
            catalog.insert("Locked.".into(), vec!["Official".into()]);
            catalog.insert("Locked".into(), vec!["Exact entry".into()]);
            catalog.insert(warning.into(), warning_translations.clone());
        });
        record_menu_aliases();
        CATALOG.with(|catalog| {
            let catalog = catalog.borrow();
            assert_eq!(catalog["Text language"], text);
            assert_eq!(catalog["Audio language"], voice);
            assert_eq!(catalog["EX Mode"], ["EX MODE", "MODE EX", "EX-MODUS"]);
            assert_eq!(catalog["Locked"], ["Exact entry"]);
            assert_eq!(catalog[native_warning], warning_translations);
            assert!(!catalog.contains_key("Best time"));
        });
        reset_catalog();
    }

    #[test]
    fn defaults_include_portuguese_and_english_fallbacks() {
        let selection = Selection::default();
        assert_eq!(selection.text, ["en", "fr", "es", "it", "de", "pt"]);
        assert_eq!(selection.audio, ["en"]);
        selection.validate().unwrap();
    }

    #[test]
    fn lists_validate_and_preserve_english() {
        assert_eq!(
            Selection::parse_list("fr,ja,fr", true).unwrap(),
            ["en", "fr", "ja"]
        );
        assert_eq!(
            Selection::parse_list("ru,zh-Hans", false).unwrap(),
            ["en", "ru", "zh-Hans"]
        );
        assert!(Selection::parse_list("de", true).is_err());
        assert!(Selection::parse_list("unknown", false).is_err());
    }

    #[test]
    fn catalogs_roundtrip_merge_and_reject_corruption() {
        let mut original = std::collections::BTreeMap::from([
            ("Hello".to_string(), "Bonjour".to_string()),
            ("Goodbye".to_string(), "Au revoir".to_string()),
        ]);
        let bytes = encode_catalog(&original);
        assert_eq!(decode_catalog(&bytes).unwrap(), original);
        let mut merged = decode_catalog(&bytes).unwrap();
        merged.insert("Hello".into(), "Salut".into());
        original.insert("Hello".into(), "Salut".into());
        assert_eq!(decode_catalog(&encode_catalog(&merged)).unwrap(), original);
        for length in 0..bytes.len() {
            assert!(decode_catalog(&bytes[..length]).is_err());
        }
        let mut invalid = bytes.clone();
        invalid.push(0);
        assert!(decode_catalog(&invalid).is_err());
        invalid = bytes.clone();
        invalid[8..12].copy_from_slice(&u32::MAX.to_le_bytes());
        assert!(decode_catalog(&invalid).is_err());
    }

    #[test]
    fn localized_slots_fallback_and_bounds() {
        let mut raw = 3_i32.to_le_bytes().to_vec();
        for text in ["Hello/nworld", "Bonjour", ""] {
            let units: Vec<u16> = text.encode_utf16().chain([0]).collect();
            raw.extend((-(units.len() as i32)).to_le_bytes());
            for unit in units {
                raw.extend(unit.to_le_bytes());
            }
        }
        assert_eq!(localized(&raw, 0).unwrap(), "Hello\nworld");
        assert_eq!(localized(&raw, 1).unwrap(), "Bonjour");
        assert_eq!(localized(&raw, 2).unwrap(), "Hello\nworld");
        assert!(localized(&raw, 3).is_err());
        assert!(localized(&raw[..raw.len() - 1], 2).is_err());
        assert!(localized(&[], 0).is_err());
    }

    #[test]
    fn absent_translation_slots_keep_english() {
        reset_catalog();
        let mut raw = 1_i32.to_le_bytes().to_vec();
        raw.extend(6_i32.to_le_bytes());
        raw.extend(b"Hello\0");
        assert_eq!(record_localized(&raw).unwrap(), "Hello");
        CATALOG
            .with(|catalog| assert!(catalog.borrow()["Hello"].iter().all(|text| text == "Hello")));
    }

    #[test]
    fn package_inventory_excludes_stale_and_unlisted_catalogs() {
        let root = std::env::temp_dir().join(format!("mn9-language-index-{}", std::process::id()));
        for code in ["en", "fr", "de"] {
            std::fs::create_dir_all(root.join(format!("languages/{code}"))).unwrap();
            std::fs::write(
                root.join(format!("languages/{code}/text.bin")),
                encode_catalog(&Default::default()),
            )
            .unwrap();
        }
        let index = root.join("languages/catalogs.txt");
        std::fs::write(&index, "en\nfr\n").unwrap();
        assert_eq!(
            catalog_files(&root),
            [
                ("languages/catalogs.txt".into(), false),
                ("languages/en/text.bin".into(), true),
                ("languages/fr/text.bin".into(), true),
            ]
        );
        std::fs::write(&index, "en\n../outside\n").unwrap();
        assert!(catalog_files(&root).is_empty());
        std::fs::write(&index, "fr\n").unwrap();
        assert!(catalog_files(&root).is_empty());
        std::fs::write(&index, "en\nen\n").unwrap();
        assert!(catalog_files(&root).is_empty());
        std::fs::write(&index, "en\nja\n").unwrap();
        assert!(catalog_files(&root).is_empty());
        std::fs::remove_dir_all(&root).unwrap();
    }
}
