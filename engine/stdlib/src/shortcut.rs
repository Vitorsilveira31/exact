//! One ARIA chord in the reader's keyboard notation.
use alloc::{format, string::String, vec::Vec};

/// The web publisher leaves the command key to the reader's platform.
pub fn shortcut_modifier(host: Option<&str>) -> Option<&'static str> {
    match host {
        Some("ios" | "macos" | "tvos") => Some("Meta"),
        Some("web") => None,
        _ => Some("Control"),
    }
}

/// Parse one shortcut, resolving `Mod` only in modifier position. The plus
/// key may be written as `Plus`, `+` or the second plus of `Control++`.
pub fn split_chord<'a>(
    chord: &'a str,
    command: &'static str,
) -> Result<(Vec<&'a str>, &'a str), String> {
    let (held, key) = if chord == "+" {
        (None, "+")
    } else if let Some(held) = chord.strip_suffix("++") {
        (Some(held), "+")
    } else if let Some((held, key)) = chord.rsplit_once('+') {
        (Some(held), key)
    } else {
        (None, chord)
    };
    let mut modifiers: Vec<_> = held.into_iter().flat_map(|m| m.split('+')).collect();
    if key.is_empty()
        || key == "Mod"
        || chord.contains(char::is_whitespace)
        || modifiers
            .iter()
            .any(|m| !matches!(*m, "Mod" | "Meta" | "Control" | "Alt" | "Shift"))
        || modifiers.contains(&"Mod") && modifiers.iter().any(|m| matches!(*m, "Meta" | "Control"))
    {
        return Err(format!("Invalid shortcut `{chord}`. Use Mod, Control, Alt, Shift or Meta before the key. Use Mod without Control or Meta in the same chord."));
    }
    for modifier in &mut modifiers {
        if *modifier == "Mod" {
            *modifier = command;
        }
    }
    Ok((modifiers, key))
}

/// Whether two chords are one: the same modifiers in any order and the key
/// compared without case. `Mod` is Control.
pub fn same_chord(a: &str, b: &str) -> bool {
    let (Ok((a_held, a_key)), Ok((b_held, b_key))) =
        (split_chord(a, "Control"), split_chord(b, "Control"))
    else {
        return false;
    };
    let key = |k| if k == "+" { "Plus" } else { k };
    a_held.iter().all(|m| b_held.contains(m))
        && b_held.iter().all(|m| a_held.contains(m))
        && key(a_key).eq_ignore_ascii_case(key(b_key))
}

/// The buttons of a game controller that a shortcut can name, in the order of the
/// [standard gamepad](https://w3c.github.io/gamepad/#remapping).
pub const GAMEPAD: [&str; 16] = [
    "GamepadA",
    "GamepadB",
    "GamepadX",
    "GamepadY",
    "GamepadLeftShoulder",
    "GamepadRightShoulder",
    "GamepadLeftTrigger",
    "GamepadRightTrigger",
    "GamepadView",
    "GamepadMenu",
    "GamepadLeftThumbstick",
    "GamepadRightThumbstick",
    "GamepadDPadUp",
    "GamepadDPadDown",
    "GamepadDPadLeft",
    "GamepadDPadRight",
];

/// Whether one of the space-separated chords is a button of a game controller.
pub fn names_gamepad(chords: &str) -> bool {
    chords.split_whitespace().any(|c| GAMEPAD.contains(&c))
}

/// Key labels in Apple, Windows and other menus, shared with the web publisher.
pub const KEYS: &[(&str, [&str; 3])] = &[
    ("ArrowUp", ["↑", "Up arrow", "Up"]),
    ("ArrowDown", ["↓", "Down arrow", "Down"]),
    ("ArrowLeft", ["←", "Left arrow", "Left"]),
    ("ArrowRight", ["→", "Right arrow", "Right"]),
    ("Enter", ["↩", "Enter", "Enter"]),
    ("Escape", ["⎋", "Esc", "Esc"]),
    ("Space", ["Space", "Spacebar", "Space"]),
    ("Tab", ["⇥", "Tab", "Tab"]),
    ("Backspace", ["⌫", "Backspace", "Backspace"]),
    ("Delete", ["⌦", "Delete", "Delete"]),
    ("Home", ["↖", "Home", "Home"]),
    ("End", ["↘", "End", "End"]),
    ("PageUp", ["⇞", "Page up", "Page Up"]),
    ("PageDown", ["⇟", "Page down", "Page Down"]),
    ("Insert", ["Insert", "Insert", "Insert"]),
    ("PrintScreen", ["Print Screen", "Print Screen", "Print"]),
    ("Plus", ["+", "Plus sign", "+"]),
    (",", [",", "Comma", ","]),
    (".", [".", "Period", "."]),
    ("-", ["-", "Minus sign", "-"]),
];

/// The empty platform leaves the label blank during web publication.
pub fn label(chord: &str, platform: &str) -> String {
    let Some(command) = shortcut_modifier(Some(platform)) else {
        return String::new();
    };
    if platform.is_empty() || chord.contains(|c: char| c.is_control() || c == '\u{feff}') {
        return String::new();
    }
    let Ok((held, key)) = split_chord(chord, command) else {
        return String::new();
    };
    let apple = command == "Meta";
    let windows = platform == "windows";
    let key = if key == "+" { "Plus" } else { key };
    let key = match KEYS.iter().find(|(name, _)| *name == key) {
        Some((_, names)) => {
            names[if apple {
                0
            } else if windows {
                1
            } else {
                2
            }]
        }
        None if key.encode_utf16().count() == 1 => key,
        None if key
            .strip_prefix('F')
            .and_then(|n| n.parse::<u8>().ok())
            .is_some_and(|n| (1..=35).contains(&n) && key == format!("F{n}")) =>
        {
            key
        }
        _ => return String::new(),
    };
    let meta = match platform {
        "windows" => "Windows logo key",
        "linux" => "Super",
        _ => "Meta",
    };
    let names = if apple {
        ["⌃", "⌥", "⇧", "⌘"]
    } else {
        ["Ctrl", "Alt", "Shift", meta]
    };
    let order = if windows { [3, 0, 1, 2] } else { [0, 1, 2, 3] };
    let mut out = String::new();
    for i in order {
        if held.contains(&["Control", "Alt", "Shift", "Meta"][i]) {
            out.push_str(names[i]);
            if !apple {
                out.push('+');
            }
        }
    }
    if key.len() == 1 {
        out.push(char::from(key.as_bytes()[0]).to_ascii_uppercase());
    } else {
        out.push_str(key);
    }
    out
}
