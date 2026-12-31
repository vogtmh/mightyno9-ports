//! LZO1X decompression (the format UE3 uses for compressed package chunks and bulk data).

pub fn decompress(input: &[u8], expected: usize) -> Result<Vec<u8>, String> {
    let mut out = Vec::with_capacity(expected);
    let mut ip = 0;
    let byte = |ip: &mut usize| -> Result<usize, String> {
        let value = *input.get(*ip).ok_or("LZO input overrun")?;
        *ip += 1;
        Ok(value as usize)
    };
    let extended = |ip: &mut usize, base: usize| -> Result<usize, String> {
        let mut length = 0;
        loop {
            match *input.get(*ip).ok_or("LZO input overrun")? {
                0 => {
                    length += 255;
                    *ip += 1;
                }
                value => {
                    *ip += 1;
                    return Ok(length + base + value as usize);
                }
            }
        }
    };
    let literals = |out: &mut Vec<u8>, ip: &mut usize, count: usize| -> Result<(), String> {
        let run = input.get(*ip..*ip + count).ok_or("LZO literal overrun")?;
        out.extend_from_slice(run);
        *ip += count;
        Ok(())
    };
    let copy = |out: &mut Vec<u8>, distance: usize, count: usize| -> Result<(), String> {
        if distance == 0 || distance > out.len() {
            return Err("LZO match distance out of range".into());
        }
        let start = out.len() - distance;
        for index in 0..count {
            out.push(out[start + index]);
        }
        Ok(())
    };

    #[derive(Clone, Copy)]
    enum State {
        Start,
        AfterLiterals,
        AfterMatch,
    }
    let mut state = State::Start;
    if input.first().is_some_and(|&first| first > 17) {
        let count = byte(&mut ip)? - 17;
        literals(&mut out, &mut ip, count)?;
        state = if count < 4 {
            State::AfterMatch
        } else {
            State::AfterLiterals
        };
    }
    loop {
        let t = byte(&mut ip)?;
        if t < 16 {
            match state {
                State::Start => {
                    let count = if t == 0 { extended(&mut ip, 15)? } else { t } + 3;
                    literals(&mut out, &mut ip, count)?;
                    state = State::AfterLiterals;
                    continue;
                }
                State::AfterLiterals => {
                    let distance = 1 + 0x800 + (t >> 2) + (byte(&mut ip)? << 2);
                    copy(&mut out, distance, 3)?;
                }
                State::AfterMatch => {
                    let distance = 1 + (t >> 2) + (byte(&mut ip)? << 2);
                    copy(&mut out, distance, 2)?;
                }
            }
        } else if t >= 64 {
            let distance = 1 + ((t >> 2) & 7) + (byte(&mut ip)? << 3);
            copy(&mut out, distance, (t >> 5) + 1)?;
        } else if t >= 32 {
            let count = if t & 31 == 0 {
                extended(&mut ip, 31)?
            } else {
                t & 31
            } + 2;
            let low = byte(&mut ip)?;
            let distance = 1 + ((low | byte(&mut ip)? << 8) >> 2);
            copy(&mut out, distance, count)?;
        } else {
            let count = if t & 7 == 0 {
                extended(&mut ip, 7)?
            } else {
                t & 7
            } + 2;
            let low = byte(&mut ip)?;
            let distance = ((t & 8) << 11) + ((low | byte(&mut ip)? << 8) >> 2);
            if distance == 0 {
                break;
            }
            copy(&mut out, distance + 0x4000, count)?;
        }
        let trailing = input[ip - 2] as usize & 3;
        if trailing == 0 {
            state = State::Start;
        } else {
            literals(&mut out, &mut ip, trailing)?;
            state = State::AfterMatch;
        }
    }
    if out.len() != expected {
        return Err(format!(
            "LZO size mismatch: expected {expected}, got {}",
            out.len()
        ));
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::decompress;

    #[test]
    fn literal_run_and_overlapping_match() {
        // 5 literals "abcab", M2 match distance 3 length 3, end marker.
        let stream = [22, b'a', b'b', b'c', b'a', b'b', 0x48, 0, 0x11, 0, 0];
        assert_eq!(decompress(&stream, 8).unwrap(), b"abcabcab");
    }

    #[test]
    fn rejects_truncated_and_out_of_range_input() {
        assert!(decompress(&[22, b'a'], 5).is_err());
        assert!(decompress(&[18, b'a', 0x48, 9, 0x11, 0, 0], 4).is_err());
        assert!(decompress(&[22, b'a', b'b', b'c', b'a', b'b', 0x11, 0, 0], 6).is_err());
    }
}
