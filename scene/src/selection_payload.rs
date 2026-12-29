//! Field and document selection on the native event wire (LLP 1258.001 D3.1).

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u32)]
pub enum RangeMode {
    None,
    Forward,
    Backward,
}

impl RangeMode {
    pub fn parse(word: &str) -> Option<Self> {
        match word {
            "none" => Some(Self::None),
            "forward" => Some(Self::Forward),
            "backward" => Some(Self::Backward),
            _ => None,
        }
    }
}

/// Borrow the text and replacement from one record. Construct document
/// fragments directly in the consumer's format.
pub struct SelectionPayload<'a, Fragment> {
    pub text: &'a str,
    /// Sent before the range, or as `=` and a size when `text` holds it up to the range's end.
    pub replacement: Option<&'a str>,
    pub offsets: [u32; 2],
    pub direction: &'a str,
    /// The host's name for the text of a field, for a `TextRange` (LLP 1258.001 D3.2).
    pub name: Option<&'a str>,
    pub fragments: Vec<Fragment>,
}

impl<'a, Fragment> SelectionPayload<'a, Fragment> {
    pub fn decode(
        raw: &'a str,
        replacing: bool,
        field: bool,
        secure: bool,
        fragment: impl Fn([f64; 4]) -> Fragment,
    ) -> Option<Self> {
        Self::read(raw, replacing, field, secure, false, fragment)
    }

    /// A document counts DOM text nodes, including whitespace that Copy collapses.
    pub fn document(raw: &'a str, fragment: impl Fn([f64; 4]) -> Fragment) -> Option<Self> {
        Self::read(raw, false, false, false, true, fragment)
            .filter(|s| !s.text.is_empty() && s.offsets[0] < s.offsets[1])
    }

    fn read(
        raw: &'a str,
        replacing: bool,
        field: bool,
        secure: bool,
        document: bool,
        fragment: impl Fn([f64; 4]) -> Fragment,
    ) -> Option<Self> {
        // Only the header is delimited. Both strings can contain newlines.
        let mut held = None;
        let (mut replacement, raw) = if replacing {
            let (size, text) = raw.split_once('\n')?;
            if let Some(size) = size.strip_prefix('=') {
                held = Some(size.parse::<usize>().ok()?);
                (None, text)
            } else {
                let (data, record) = text.split_at_checked(size.parse().ok()?)?;
                (Some(data), record)
            }
        } else {
            (None, raw)
        };
        let (header, text) = raw.split_once('\n')?;
        let mut words = header.split_ascii_whitespace().peekable();
        let start = words.next()?.parse::<u32>().ok()?;
        let end = words.next()?.parse::<u32>().ok()?;
        let direction = words.next()?;
        RangeMode::parse(direction)?;
        match (replacing, words.next()?) {
            (true, "measure") if field => {}
            (false, "change") => {}
            _ => return None,
        }
        let name = words.next_if(|word| word.starts_with('#'));
        let name = name.map(|word| &word[1..]);
        let length = end.checked_sub(start)?;
        if secure && !replacing {
            if !text.is_empty() {
                return None;
            }
        } else if field {
            // Walk the prefix and range once. A cut through a surrogate pair underflows.
            let mut chars = text.chars();
            for mut units in [start, length] {
                while units > 0 {
                    units = units.checked_sub(chars.next()?.len_utf16() as u32)?;
                }
            }
            if let Some(size) = held {
                let end = text.len() - chars.as_str().len();
                replacement = Some(text.get(end.checked_sub(size)?..end)?);
            }
        } else if !document && text.encode_utf16().count() != length as usize {
            return None;
        }
        let mut fragments = Vec::new();
        for index in 0.. {
            let Some(x) = words.next() else { break };
            let mut number = || words.next()?.parse::<f64>().ok();
            let rect @ [_, _, w, h] = [x.parse().ok()?, number()?, number()?, number()?];
            if secure || replacing || index == 256 {
                return None;
            }
            if w < 0. || h <= 0. || !rect.iter().all(|v| v.is_finite()) {
                return None;
            }
            if !field && start != end {
                fragments.push(fragment(rect));
            }
        }
        Some(Self { text, replacement, offsets: [start, end], direction, name, fragments })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_document_can_copy_fewer_units_than_its_source_range() {
        let raw = "5 10 none change 1 2 80 18\n漢字";
        let sample = SelectionPayload::document(raw, |r| r).unwrap();
        assert_eq!(sample.text, "漢字");
        assert_eq!(sample.offsets, [5, 10]);
        assert_eq!(sample.fragments, [[1., 2., 80., 18.]]);
        assert!(SelectionPayload::decode(raw, false, false, false, |r| r).is_none());
        for bad in ["5 5 none change\nx", "5 6 none change\n", "6 5 none change\nx"] {
            assert!(SelectionPayload::document(bad, |r| r).is_none());
        }
    }

    #[test]
    fn field_selection_requires_ordered_utf16_boundaries() {
        let selection = |a: u32, b: u32| {
            let raw = format!("{a} {b} none change\nA🌊Z");
            SelectionPayload::decode(&raw, false, true, false, |r| r).map(|v| v.offsets)
        };
        for (a, b) in [(0, 0), (1, 3), (3, 4), (0, 4), (4, 4)] {
            assert!(selection(a, b).is_some(), "{a}..{b}");
        }
        for (a, b) in [(0, 2), (2, 2), (2, 4), (3, 1), (0, 5), (4, u32::MAX)] {
            assert!(selection(a, b).is_none(), "{a}..{b}");
        }
        assert!(SelectionPayload::decode("0 0 none change\n", false, true, false, |r| r).is_some());
        assert!(SelectionPayload::decode("0 1 none change\n", false, true, false, |r| r).is_none());
    }

    #[test]
    fn a_replacement_that_the_text_holds_is_sent_by_its_size() {
        let read = |raw: &str| {
            SelectionPayload::decode(raw, true, true, false, |r| r)
                .map(|v| v.replacement.unwrap().to_owned())
        };
        assert_eq!(read("4\n🌊3 3 none measure\nA🌊Z").unwrap(), "🌊");
        for (raw, data) in [
            ("=4\n3 3 none measure\nA🌊Z", "🌊"),
            ("=5\n1 4 none measure\nA🌊Z", "🌊Z"),
            ("=0\n0 0 none measure\n", ""),
        ] {
            assert_eq!(read(raw).unwrap(), data, "{raw}");
        }
        for raw in [
            "=6\n3 3 none measure\nA🌊Z",
            "=3\n3 3 none measure\nA🌊Z",
            "=\n3 3 none measure\nA🌊Z",
            "=1\n2 2 none measure\nA🌊Z",
        ] {
            assert!(read(raw).is_none(), "{raw}");
        }
    }

    #[test]
    fn selection_rectangles_are_bounded_and_keep_document_order() {
        let read = |raw| SelectionPayload::decode(raw, false, false, false, |r| r);
        let sample = read("1 3 forward change 4 2 3 5 0 7 2 2\n🌊").unwrap();
        assert_eq!(sample.fragments, [[4., 2., 3., 5.], [0., 7., 2., 2.]]);
        for raw in [
            "1 2 forward change\n🌊",
            "1 3 left change\n🌊",
            "1 3 forward change NaN 0 1 1\n🌊",
            "1 3 forward change 0 0 1\n🌊",
        ] {
            assert!(read(raw).is_none());
        }
        let many = format!("1 3 none change{}\n🌊", " 0 0 1 1".repeat(257));
        assert!(read(&many).is_none());
    }

    #[test]
    fn secure_selection_discloses_neither_text_nor_rectangles() {
        let read = |raw| SelectionPayload::decode(raw, false, true, true, |r| r);
        assert!(read("1 3 none change\n").is_some());
        assert!(read("1 3 none change\nabc").is_none());
        assert!(read("1 3 none change 0 0 1 1\n").is_none());
    }
}
