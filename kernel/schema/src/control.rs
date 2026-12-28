//! Stateless HTML form control classification (LLP 1069.001).

use crate::NodeType;

/// Which platform control a node is, by its `type` prop (and a checkbox's role).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ControlKind {
    /// `input type="checkbox"`.
    Checkbox,
    /// `input type="checkbox" switch`.
    Switch,
    /// `input type="radio"`.
    Radio,
    /// `input type="file"` (LLP 1069.002).
    File,
    /// `select`, its options the node's children.
    Select,
    /// `input type="range"`.
    Range,
    /// `input type="range" appearance="-exact-stepper"`: plus and minus buttons.
    Stepper,
    /// `input type="date"`: `yyyy-mm-dd`.
    Date,
    /// `input type="time"`: `hh:mm`, or with seconds.
    Time,
    /// `input type="datetime-local"`: a date, `T`, a time; no zone.
    DateTimeLocal,
    /// `input type="color"`: `#rrggbb`. Its node is a `TextInput`.
    Color,
    /// `button appearance="auto"`: the platform's button (LLP 1069.011).
    Button,
    /// `progress` with no `value`: indeterminate activity indicator.
    Progress,
    /// `progress` with a `value`: determinate progress bar (LLP 1116 D8).
    ProgressBar,
}

impl ControlKind {
    /// Classify a node without constructing a `PropList`.
    pub fn from_parts(
        node_type: NodeType,
        control_type: Option<&str>,
        role: Option<&str>,
        has_value_or_start: bool,
    ) -> Option<Self> {
        if node_type != NodeType::Control {
            let color = node_type == NodeType::TextInput && control_type == Some("color");
            return color.then_some(Self::Color);
        }
        Some(match control_type {
            Some("button") => Self::Button,
            Some("progress") if has_value_or_start => Self::ProgressBar,
            Some("progress") => Self::Progress,
            Some("file") => Self::File,
            Some("select") => Self::Select,
            Some("range") if role == Some("spinbutton") => Self::Stepper,
            Some("range") => Self::Range,
            Some("date") => Self::Date,
            Some("time") => Self::Time,
            Some("datetime-local") => Self::DateTimeLocal,
            Some("radio") => Self::Radio,
            _ if role == Some("switch") => Self::Switch,
            _ => Self::Checkbox,
        })
    }
}

/// HTML limits user edits in text fields and text areas, in UTF-16 units.
/// Pass "text" for a text area. A negative limit leaves the field unrestricted.
#[inline]
pub fn text_maxlength(input_type: &str, value: i64) -> Option<usize> {
    match input_type {
        "text" | "search" | "url" | "tel" | "email" | "password" => usize::try_from(value).ok(),
        _ => None,
    }
}

/// Whether `token` of an `accept` list names a kind of file (LLP 1069.002 D1): an extension, a MIME
/// type without parameters, `*/*` or one of the media wildcards.
pub fn file_filter(token: &str) -> bool {
    if let Some(ext) = token.strip_prefix('.') {
        return !ext.is_empty()
            && !ext.contains(['/', '\\', '*'])
            && !ext.contains(char::is_whitespace);
    }
    let word = |s: &str| {
        !s.is_empty()
            && s.bytes()
                .all(|b| b.is_ascii_alphanumeric() || b"!#$%&'+-.^_`|~".contains(&b))
    };
    let media = |kind: &str| {
        ["*", "image", "audio", "video"]
            .iter()
            .any(|m| kind.eq_ignore_ascii_case(m))
    };
    token.split_once('/').is_some_and(|(kind, sub)| match sub {
        "*" => media(kind),
        _ => word(kind) && word(sub),
    })
}

#[cfg(test)]
#[test]
fn an_accept_list_names_the_entries_that_a_browser_reads_too() {
    // web/tests/app-files-browser.test.mjs reads the same table.
    let table: serde_json::Value =
        serde_json::from_str(include_str!("../tests/accept.json")).unwrap();
    for (row, read) in [("read", true), ("ignored", false)] {
        for entry in table[row].as_array().unwrap() {
            let entry = entry.as_str().unwrap();
            assert_eq!(file_filter(entry.trim()), read, "{entry:?}");
        }
    }
}
