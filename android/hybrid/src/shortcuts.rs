//! The keys that press a button, for the window to match against a key event.

use crate::delta::push_str;

const CHORDS: u8 = 0x27;
const SHIFT: u8 = 1;
const CONTROL: u8 = 2;
const ALT: u8 = 4;

/// Each chord is its modifiers and its key: a lowercase character, or the lowercase name that a
/// `KeyboardEvent` gives the key. Android keeps chords with its own Meta key, so `Meta` is Control.
pub(crate) fn encode(buf: &mut Vec<u8>, chords: &str) {
    buf.push(CHORDS);
    let count = buf.len();
    buf.push(0);
    let valid = chords
        .split_whitespace()
        .filter_map(|chord| exact_stdlib::shortcut::split_chord(chord, "Control").ok());
    for (modifiers, key) in valid.take(usize::from(u8::MAX)) {
        let held = modifiers.iter().fold(0, |held, name| {
            held | match *name {
                "Shift" => SHIFT,
                "Alt" => ALT,
                _ => CONTROL,
            }
        });
        buf[count] += 1;
        buf.push(held);
        match key {
            "Space" => push_str(buf, " "),
            "Plus" => push_str(buf, "+"),
            key => push_str(buf, &key.to_lowercase()),
        }
    }
}
