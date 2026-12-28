//! `-exact-platform-color()` (LLP 1095 D3): its grammar and the table that interns it.

use crate::style::{Color, ColorValue};
use std::sync::{Arc, Mutex};

/// One `-exact-platform-color()`: a native name per platform, and the fallback.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PlatformColor {
    /// `UIColor`'s class property, or `named:<Asset>`.
    pub ios: Option<Box<str>>,
    /// `NSColor`'s class property, or `named:<Asset>`.
    pub macos: Option<Box<str>>,
    /// A CSS colour for the web.
    pub web: Option<Box<str>>,
    /// What every other host shows: a colour or a `light-dark()` pair.
    pub fallback: ColorValue,
    /// The function as written, canonical: what the wire carries.
    pub text: Box<str>,
}

/// Interned `-exact-platform-color()`s. A plan names a few; the runner admits one
/// only as a plan literal (LLP 1095 D3), and the cap bounds the table
/// whatever else parses one.
pub(super) static PLATFORM: Mutex<Vec<Arc<PlatformColor>>> = Mutex::new(Vec::new());
const PLATFORM_CAP: usize = 1024;

/// A `-exact-platform-color()` by id.
pub fn platform(id: u16) -> Option<Arc<PlatformColor>> {
    PLATFORM.lock().ok()?.get(usize::from(id)).cloned()
}

/// Whether a native name has the shape of one a host may look up: a class
/// colour's name (`[a-z][A-Za-z0-9]*Color`), or an asset catalogue colour.
/// The Apple host resolves only the documented class colours
/// (`SystemColorNames.swift`); any other name shows the fallback there, as a
/// name the OS lacks does.
pub fn native_name_ok(name: &str) -> bool {
    if let Some(asset) = name.strip_prefix("named:") {
        return !asset.is_empty()
            && asset
                .chars()
                .all(|c| c.is_ascii_alphanumeric() || "_-./ ".contains(c));
    }
    name.len() > 5
        && name.ends_with("Color")
        && name.starts_with(|c: char| c.is_ascii_lowercase())
        && name.chars().all(|c| c.is_ascii_alphanumeric())
}

/// Intern every `-exact-platform-color()` written in `text` (a plan literal: a
/// colour, or a composite value holding some), so a host's first report
/// resolves it before any branch selects it (LLP 1095 D9). One that does
/// not parse is left for the row's own parse to refuse.
pub fn intern_literals(text: &str) {
    let mut rest = text;
    while let Some(at) = rest.find("-exact-platform-color(") {
        let call = &rest[at..];
        let mut depth = 0usize;
        let close = call.char_indices().find_map(|(i, c)| {
            match c {
                '(' => depth += 1,
                ')' => {
                    depth -= 1;
                    if depth == 0 {
                        return Some(i);
                    }
                }
                _ => {}
            }
            None
        });
        let Some(close) = close else {
            return;
        };
        parse_platform(&call[..=close]);
        rest = &call[close + 1..];
    }
}

/// `-exact-platform-color(<platform> <name>, …, <fallback>)` (LLP 1095 D3), interned.
/// The fallback is a colour or a `light-dark()` pair, never a reference.
pub fn parse_platform(text: &str) -> Option<ColorValue> {
    let inner = text
        .trim()
        .strip_prefix("-exact-platform-color(")?
        .strip_suffix(')')?;
    let mut parts = [""; 3];
    let mut nparts = 0usize;
    let (mut depth, mut start) = (0i32, 0);
    for (i, c) in inner.char_indices() {
        match c {
            '(' => depth += 1,
            ')' => depth -= 1,
            ',' if depth == 0 => {
                if nparts == parts.len() {
                    return None;
                }
                parts[nparts] = inner[start..i].trim();
                nparts += 1;
                start = i + 1;
            }
            _ => {}
        }
    }
    let fallback_text = inner[start..].trim();
    let fallback = ColorValue::parse_pair(fallback_text)
        .or_else(|| Color::parse(fallback_text).map(ColorValue::Fixed))?;
    let (mut ios, mut macos, mut web) = (None, None, None);
    for &part in &parts[..nparts] {
        let (platform, name) = part.split_once(char::is_whitespace)?;
        let name = name.trim();
        let slot = match platform {
            "ios" if native_name_ok(name) => &mut ios,
            "macos" if native_name_ok(name) => &mut macos,
            "web" if !name.is_empty() && !name.contains(['{', '}', ';']) => &mut web,
            _ => return None,
        };
        if slot.replace(name).is_some() {
            return None;
        }
    }
    let mut canonical = String::with_capacity(inner.len() + 28);
    canonical.push_str("-exact-platform-color(");
    for (platform, name) in [("ios", ios), ("macos", macos), ("web", web)] {
        if let Some(n) = name {
            canonical.push_str(platform);
            canonical.push(' ');
            canonical.push_str(n);
            canonical.push_str(", ");
        }
    }
    crate::gradient::color_css(&mut canonical, fallback);
    canonical.push(')');
    let mut table = PLATFORM.lock().ok()?;
    if let Some(i) = table.iter().position(|p| *p.text == *canonical) {
        return Some(ColorValue::Platform(u16::try_from(i).ok()?));
    }
    if table.len() >= PLATFORM_CAP {
        return Some(fallback);
    }
    table.push(Arc::new(PlatformColor {
        ios: ios.map(Box::<str>::from),
        macos: macos.map(Box::<str>::from),
        web: web.map(Box::<str>::from),
        fallback,
        text: canonical.into(),
    }));
    Some(ColorValue::Platform(u16::try_from(table.len() - 1).ok()?))
}

#[cfg(test)]
mod tests {
    use super::super::references;
    use super::*;

    #[test]
    fn a_platform_color_is_interned_with_a_required_fallback() {
        let a = parse_platform("-exact-platform-color(ios systemMintColor, macos systemMintColor, light-dark(#00c7be, #63e6e2))").unwrap();
        let b = parse_platform(
            "-exact-platform-color(macos systemMintColor,ios systemMintColor,light-dark(#00c7be,#63e6e2))",
        )
        .unwrap();
        assert_eq!(a, b, "one canonical form, one id");
        let ColorValue::Platform(id) = a else {
            panic!("{a:?}")
        };
        let p = platform(id).unwrap();
        assert_eq!(p.ios.as_deref(), Some("systemMintColor"));
        assert_eq!(a.resolve(true), Color(0x63e6_e2ff));
        assert!(
            parse_platform("-exact-platform-color(ios systemMintColor)").is_none(),
            "no fallback"
        );
        assert!(parse_platform("-exact-platform-color(ios _privateColor, #000)").is_none());
        assert!(parse_platform("-exact-platform-color(ios new, #000)").is_none());
        assert!(
            parse_platform("-exact-platform-color(ios labelColor, label)").is_none(),
            "a reference is no fallback"
        );
        assert!(parse_platform("-exact-platform-color(android x, #000)").is_none());
        assert!(parse_platform("-exact-platform-color(ios named:Brand, #c8102e)").is_some());
    }

    #[test]
    fn a_literals_platform_colours_are_interned_wherever_they_stand() {
        let a = "-exact-platform-color(ios rolesTestLiteralAColor, light-dark(#010203, #040506))";
        let b = "-exact-platform-color(ios rolesTestLiteralBColor, #070809)";
        intern_literals(&format!(
            "linear-gradient({a}, transparent), 0 1px {b}, -exact-platform-color("
        ));
        let names: Vec<_> = references(false).into_iter().map(|(_, n)| n).collect();
        for name in ["rolesTestLiteralAColor", "rolesTestLiteralBColor"] {
            assert!(names.iter().any(|n| &**n == name), "{name}");
        }
    }
}
