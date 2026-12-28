//! The element that stands for an atom in read text (LLP 1045.000).
//!
//! The publisher and the reader in the page compile this file, so text that is drawn at build
//! time and text that arrives later get the same labels.
use exact_markdown::{AtomPiece, AtomRole, Range};

/// The attributes of a label, without its text. `press` is the range of the atom when the text
/// handles `atompress`: the action receives them from `data-exact-atom-press`. A label with
/// `role="none"`, and every label of another text, is words of the text: nothing presses it.
pub fn attributes(atom: &AtomPiece, press: Option<Range>) -> Vec<(&'static str, String)> {
    let mut out = vec![("data-exact-atom", atom.kind.clone())];
    let press = press.filter(|_| atom.role != AtomRole::None);
    let role = match (press.is_some(), atom.role) {
        (true, AtomRole::Button) => "button",
        (true, AtomRole::Link) => "link",
        // Only an element with a role can have a name in place of its text. `role="none"` asks for
        // the text.
        (false, AtomRole::Button | AtomRole::Link) if !atom.aria_label.is_empty() => "img",
        _ => "",
    };
    if !role.is_empty() {
        out.push(("role", role.into()));
        if !atom.aria_label.is_empty() {
            out.push(("aria-label", atom.aria_label.clone()));
        }
        if press.is_some() {
            out.push(("tabindex", "0".into()));
        }
    }
    for (name, value) in [("title", &atom.title), ("dir", &atom.direction)] {
        if !value.is_empty() {
            out.push((name, value.clone()));
        }
    }
    if let Some(range) = press {
        let mut json = String::from("[");
        for text in [&atom.kind, &atom.source, &atom.href] {
            exact_markdown::wire::json_string(&mut json, text);
            json.push(',');
        }
        json.push_str(&format!("{},{}]", range.start, range.end));
        out.push(("data-exact-atom-press", json));
    }
    out
}

/// The functions of a colour that names no other place.
const FUNCTIONS: &str = "light-dark color rgb rgba hsl hsla hwb lab lch oklab oklch";

/// The words that read a colour from somewhere else.
const PLACED: &str = "currentcolor inherit initial unset revert revert-layer from";

/// Whether a colour has the same value everywhere. `decorations::face_color` decides that for text
/// known at build time. It would nearly double the reader, so the page looks at the words alone.
fn stands_alone(color: &str) -> bool {
    let apart = |c: char| !c.is_ascii_alphanumeric() && c != '-';
    let any = |words: &str, word: &str| words.split(' ').any(|w| word.eq_ignore_ascii_case(w));
    !color.contains("--")
        && color
            .split_inclusive(apart)
            .all(|part| match part.strip_suffix('(') {
                Some(name) => any(FUNCTIONS, name),
                None => !any(PLACED, part.trim_end_matches(apart)),
            })
}

/// The face's colours as declarations. The app may have read them from data, so a value with a
/// character that could end the declaration is left out. So is one that depends on the place of
/// the label.
pub fn paint(atom: &AtomPiece) -> String {
    let mut out = String::new();
    for (name, value) in [
        ("color", &atom.color),
        ("background-color", &atom.background_color),
    ] {
        let color = |c: char| c.is_ascii_alphanumeric() || "#(),.%/ +-_".contains(c);
        if !value.is_empty() && value.chars().all(color) && stands_alone(value) {
            out.push_str(&format!("{name}:{value};"));
        }
    }
    out
}
