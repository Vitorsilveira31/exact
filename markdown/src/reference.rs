//! Character references: `&lt;`, `&#39;`, `&#x27;`.

use std::borrow::Cow;

/// The names read, each before its character: a part of HTML's 2,125. The web
/// reader carries them, so they are the ones that generated and escaped text
/// uses.
const NAMES: &str = "amp& lt< gt> quot\" apos' nbsp\u{a0} copy© reg® trade™ hellip… ndash– \
    mdash— lsquo‘ rsquo’ ldquo“ rdquo” bull• middot· times× deg° laquo« raquo» larr← rarr→ \
    euro€ pound£";

/// The longest reference: `&#x10FFFF;`.
const MAX_LEN: usize = 10;

/// The character that the reference at the start of `text` stands for, and the
/// reference's length in bytes, all of them ASCII (CommonMark 0.31.2 §2.5).
pub(crate) fn reference(text: &str) -> Option<(char, usize)> {
    let text = text.strip_prefix('&')?;
    let end = text.bytes().take(MAX_LEN - 1).position(|b| b == b';')?;
    let name = &text[..end];
    let c = if let Some(number) = name.strip_prefix('#') {
        let hex = number.starts_with('x') || number.starts_with('X');
        let (digits, radix, max) = if hex {
            (&number[1..], 16, 6)
        } else {
            (number, 10, 7)
        };
        if digits.is_empty() || digits.len() > max {
            return None;
        }
        let mut code = 0;
        for digit in digits.chars() {
            code = code * radix + digit.to_digit(radix)?;
        }
        char::from_u32(code)
            .filter(|&c| c != '\0')
            .unwrap_or(char::REPLACEMENT_CHARACTER)
    } else {
        NAMES.split(' ').find_map(|entry| {
            let mut rest = entry.strip_prefix(name)?.chars();
            rest.next().filter(|_| rest.as_str().is_empty())
        })?
    };
    Some((c, end + 2))
}

/// `target` with its references read, and its backslash escapes if `escapes`.
pub(crate) fn decode(target: &str, escapes: bool) -> Cow<'_, str> {
    if !target.bytes().any(|b| b == b'&' || escapes && b == b'\\') {
        return Cow::Borrowed(target);
    }
    let mut decoded = String::with_capacity(target.len());
    let mut rest = target;
    while let Some(mut c) = rest.chars().next() {
        let mut len = c.len_utf8();
        if c == '&' {
            (c, len) = reference(rest).unwrap_or((c, len));
        } else if escapes && c == '\\' {
            if let Some(next) = rest[1..].chars().next().filter(char::is_ascii_punctuation) {
                (c, len) = (next, 2);
            }
        }
        decoded.push(c);
        rest = &rest[len..];
    }
    Cow::Owned(decoded)
}
