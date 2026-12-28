//! Counts with their units: `formatNumber`'s `"file"`, `formatDuration` and `relativeTime` (LLP 1054.000.003 D3).
//!
//! The words of a language are a field of its record, whose form `contract/lower/src/formats.rs`
//! documents. Those of `en-US` are a constant of the same form.

use super::{grouped_number, locale, Decimal};
use alloc::{string::String, vec::Vec};

/// How a language writes a unit, the sign of a negative number and the digits.
pub(super) struct Words<'a> {
    pub forms: &'a str,
    pub negative: &'a str,
    pub digits: &'a dyn Fn(&[u8], &[u8], &mut String),
}

impl Words<'_> {
    pub(super) const FILE_SIZES: Words<'static> = Words::english(
        "xo\u{1f}{#} bytes\u{1d}o{#} byte\u{1f}{#} KB\u{1f}{#} MB\u{1f}{#} GB\u{1f}{#} TB\u{1f}{#} PB",
    );

    /// Hours, minutes and seconds, then what stands between two parts, the first two of three
    /// and the last two of three. The long forms follow the short ones.
    pub(super) const DURATIONS: Words<'static> = Words::english(concat!(
        "xo\u{1f}{#} hr\u{1f}{#} min\u{1f}{#} sec\u{1f} \u{1f} \u{1f} \u{1f}{#} hours\u{1d}o{#} hour",
        "\u{1f}{#} minutes\u{1d}o{#} minute\u{1f}{#} seconds\u{1d}o{#} second\u{1f}, \u{1f}, \u{1f}, ",
    ));

    /// Now, then seconds to years ahead, and the same in the past.
    pub(super) const RELATIVE_TIMES: Words<'static> = Words::english(concat!(
        "xo\u{1f}now",
        "\u{1f}in {#} seconds\u{1d}oin {#} second\u{1f}in {#} minutes\u{1d}oin {#} minute",
        "\u{1f}in {#} hours\u{1d}oin {#} hour\u{1f}in {#} days\u{1d}oin {#} day",
        "\u{1f}in {#} months\u{1d}oin {#} month\u{1f}in {#} years\u{1d}oin {#} year",
        "\u{1f}{#} seconds ago\u{1d}o{#} second ago\u{1f}{#} minutes ago\u{1d}o{#} minute ago",
        "\u{1f}{#} hours ago\u{1d}o{#} hour ago\u{1f}{#} days ago\u{1d}o{#} day ago",
        "\u{1f}{#} months ago\u{1d}o{#} month ago\u{1f}{#} years ago\u{1d}o{#} year ago",
    ));

    const fn english(forms: &'static str) -> Words<'static> {
        Words {
            forms,
            negative: "-{#}",
            digits: &|int, frac, out| grouped_number(out, int, frac, 4),
        }
    }

    /// The form of the unit at `at` for this number. A fraction takes the first form.
    fn form(&self, at: usize, int: &[u8], frac: &[u8]) -> &str {
        let (letters, forms) = self.forms.split_once('\u{1f}').unwrap_or_default();
        let mut forms = forms.split('\u{1f}').nth(at).unwrap_or("").split('\u{1d}');
        let other = forms.next().unwrap_or("");
        let category = locale::whole_category(letters, int);
        let own = forms.find_map(|form| form.strip_prefix(category));
        own.filter(|_| frac.is_empty()).unwrap_or(other)
    }
}

/// The two sides of a template's number.
fn around(template: &str) -> (&str, &str) {
    template.split_once("{#}").unwrap_or((template, ""))
}

/// A count of bytes in decimal units, as file managers show it. The unit is that of the rounded
/// number, so 999,999 bytes are `1 MB`.
pub(super) fn file_size(bytes: f64, words: &Words<'_>) -> String {
    const UNITS: [(f64, usize); 6] = [(1., 0), (1e3, 0), (1e6, 1), (1e9, 2), (1e12, 2), (1e15, 2)];
    let mut out = String::new();
    if !bytes.is_finite() {
        return out;
    }
    for (at, (size, places)) in UNITS.into_iter().enumerate() {
        let mut decimal = Decimal::EMPTY;
        let (int, frac) = decimal.rounded(bytes.abs() / size, 0, 0, places);
        if int.len() > 3 && at + 1 < UNITS.len() {
            continue;
        }
        let (before, after) = around(words.form(at, int, frac));
        let signed = bytes < 0.0 && int != b"0";
        let (minus, end) = around(if signed { words.negative } else { "{#}" });
        out.push_str(before);
        out.push_str(minus);
        (words.digits)(int, frac, &mut out);
        out.push_str(end);
        out.push_str(after);
        break;
    }
    out
}

/// Milliseconds as whole hours, minutes and seconds, without the parts that are zero. A length
/// shorter than the smallest unit asked for is shown in seconds.
pub(super) fn duration(ms: f64, style: &str, units: &str, words: &Words<'_>) -> Option<String> {
    let first = match style {
        "short" => 0,
        "long" => 6,
        _ => return None,
    };
    let (hours, last) = match units {
        "" | "hours-minutes" => (true, 1),
        "hours-minutes-seconds" => (true, 2),
        "minutes" => (false, 1),
        _ => return None,
    };
    let mut out = String::new();
    if !ms.is_finite() {
        return Some(out);
    }
    let floor = crate::float::floor;
    let seconds = floor(floor(ms.abs()) / 1000.);
    let hours = if hours { floor(seconds / 3600.) } else { 0. };
    let minutes = floor((seconds - hours * 3600.) / 60.);
    let counts = [hours, minutes, seconds - floor(seconds / 60.) * 60.];
    let mut shown: Vec<usize> = (0..=last).filter(|&i| counts[i] > 0.).collect();
    if shown.is_empty() {
        shown.push(if seconds > 0. { 2 } else { last });
    }
    let signed = ms < 0. && seconds > 0.;
    let (minus, end) = around(if signed { words.negative } else { "{#}" });
    out.push_str(minus);
    for (i, &part) in shown.iter().enumerate() {
        let mut decimal = Decimal::EMPTY;
        let (int, frac) = decimal.rounded(counts[part], 0, 0, 0);
        let form = words.form(first + part, int, frac);
        if i > 0 {
            let join = first + 3 + if shown.len() == 2 { 0 } else { i };
            let join = words.form(join, b"0", b"");
            // Hebrew sets its `and` apart with a hyphen only from a digit.
            let digits = form.contains("{#}");
            out.push_str(if digits {
                join
            } else {
                join.trim_end_matches('-')
            });
        }
        let (before, after) = around(form);
        out.push_str(before);
        if form.contains("{#}") {
            (words.digits)(int, frac, &mut out);
        }
        out.push_str(after);
    }
    out.push_str(end);
    Some(out)
}

/// Milliseconds from now as a rounded count of one unit: the one asked for, or the largest that fits.
/// A time that rounds to zero in the unit asked for takes a smaller one. A month and a year are the
/// Gregorian calendar's mean ones.
pub(super) fn relative(ms: f64, unit: &str, words: &Words<'_>) -> Option<String> {
    /// The length of each unit, and the count at which the next one takes over.
    const UNITS: [(&str, f64, f64); 6] = [
        ("seconds", 1e3, 60.),
        ("minutes", 6e4, 60.),
        ("hours", 36e5, 24.),
        ("days", 864e5, 30.),
        ("months", 2_629_746e3, 12.),
        ("years", 31_556_952e3, f64::INFINITY),
    ];
    let asked = UNITS.iter().position(|row| row.0 == unit);
    if asked.is_none() && !unit.is_empty() {
        return None;
    }
    let mut out = String::new();
    if !ms.is_finite() {
        return Some(out);
    }
    let count = |at: usize| {
        let count = ms.abs() / UNITS[at].1;
        let whole = crate::float::floor(count);
        whole + f64::from(count - whole >= 0.5)
    };
    let fits = |&at: &usize| count(at) < UNITS[at].2;
    let at = asked.filter(|&at| count(at) > 0.);
    let at = at.or_else(|| (0..UNITS.len()).find(fits))?;
    let mut decimal = Decimal::EMPTY;
    let (int, frac) = decimal.rounded(count(at), 0, 0, 0);
    let form = match count(at) {
        0. => 0,
        _ => 1 + at + if ms < 0. { UNITS.len() } else { 0 },
    };
    let form = words.form(form, int, frac);
    let (before, after) = around(form);
    out.push_str(before);
    if form.contains("{#}") {
        (words.digits)(int, frac, &mut out);
    }
    out.push_str(after);
    Some(out)
}
