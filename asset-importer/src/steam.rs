use std::path::PathBuf;

/// The legacy VDF stores paths directly under numeric keys; newer Steam clients
/// put a `path` field inside each numbered library block.
pub(super) fn library_paths(text: &str) -> Vec<PathBuf> {
    enum Token<'a> {
        Word(&'a str),
        Open,
        Close,
    }

    fn token<'a>(text: &mut &'a str) -> Option<Token<'a>> {
        loop {
            *text = text.trim_start();
            if !text.starts_with("//") {
                break;
            }
            *text = text.split_once('\n')?.1;
        }
        if let Some(body) = text.strip_prefix('"') {
            let mut escaped = false;
            for (index, ch) in body.char_indices() {
                if ch == '"' && !escaped {
                    *text = &body[index + 1..];
                    return Some(Token::Word(&body[..index]));
                }
                escaped = ch == '\\' && !escaped;
            }
            return None;
        }
        if let Some(rest) = text.strip_prefix('{') {
            *text = rest;
            return Some(Token::Open);
        }
        if let Some(rest) = text.strip_prefix('}') {
            *text = rest;
            return Some(Token::Close);
        }
        if text.is_empty() {
            return None;
        }
        let end = text
            .find(|ch: char| ch.is_whitespace() || matches!(ch, '{' | '}'))
            .unwrap_or(text.len());
        let (word, rest) = text.split_at(end);
        *text = rest;
        Some(Token::Word(word))
    }

    fn decode(path: &str) -> PathBuf {
        let mut clean = String::new();
        let mut chars = path.chars().peekable();
        while let Some(ch) = chars.next() {
            if ch == '\\' && matches!(chars.peek(), Some('\\' | '"')) {
                clean.push(chars.next().unwrap());
            } else {
                clean.push(ch);
            }
        }
        PathBuf::from(clean)
    }

    let mut text = text.trim_start_matches('\u{feff}');
    if !matches!(token(&mut text), Some(Token::Word(word)) if word.eq_ignore_ascii_case("libraryfolders"))
        || !matches!(token(&mut text), Some(Token::Open))
    {
        return Vec::new();
    }
    let mut paths = Vec::new();
    let mut key = None;
    let mut depth = 1;
    let mut library = false;
    let numeric = |word: &str| !word.is_empty() && word.bytes().all(|c| c.is_ascii_digit());
    while let Some(next) = token(&mut text) {
        match next {
            Token::Open => {
                if depth == 1 {
                    library = key.is_some_and(numeric);
                }
                depth += 1;
                key = None;
            }
            Token::Close => {
                depth -= 1;
                if depth == 0 {
                    break;
                }
                key = None;
            }
            Token::Word(word) => match key.take() {
                Some(key) => {
                    if (depth == 1 && numeric(key))
                        || (depth == 2 && library && key.eq_ignore_ascii_case("path"))
                    {
                        paths.push(decode(word));
                    }
                }
                None => key = Some(word),
            },
        }
    }
    paths
}

#[cfg(test)]
mod tests {
    #[test]
    fn parses_legacy_and_current_library_paths() {
        let vdf = r#""libraryfolders" {
            // Legacy entry
            "1" "D:\\Steam Library"
            "2" { "apps" { "314710" "345" } "path" "E:\\Steam" }
            "3" { "path" "/mnt/steam library" }
            "misc" { "path" "/not/a/library" }
        }"#;
        assert_eq!(
            super::library_paths(vdf),
            [r"D:\Steam Library", r"E:\Steam", "/mnt/steam library"].map(std::path::PathBuf::from)
        );
        assert!(super::library_paths("\"other\" { \"0\" \"C:/Steam\" }").is_empty());
    }
}
