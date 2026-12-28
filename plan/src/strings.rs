//! Localized texts (LLP 1060): the tables `t(...)` reads, the chain that
//! picks a table for the viewer, and the one placeholder grammar the
//! compiler checks and the runner fills.

use crate::{LocalesRow, Plan, PlanError, TypeKind};
use alloc::{borrow::ToOwned, format, string::String, vec::Vec};

/// Validate the admitted MF2 simple-message subset before a table is baked.
/// `{name}` is the Contract shorthand for MF2's `{$name}`.
pub fn validate_message(text: &str) -> Result<(), String> {
    for piece in pieces(text) {
        piece?;
    }
    Ok(())
}

/// Variable names in a validated message, in order, excluding escaped braces.
pub fn placeholders(text: &str) -> impl Iterator<Item = &str> {
    pieces(text).filter_map(|piece| match piece {
        Ok(Piece::Name { name, .. }) => Some(name),
        _ => None,
    })
}

/// Fill a validated message, refusing malformed syntax and an expansion longer
/// than `limit` bytes before allocating it. Unfilled variables keep their spelling.
pub fn fill<'v>(
    text: &str,
    value: impl Fn(&str) -> Option<&'v str>,
    limit: usize,
) -> Option<String> {
    let mut resolved = Vec::new();
    let mut len = 0usize;
    for piece in pieces(text) {
        let text = match piece.ok()? {
            Piece::Name { name, raw } => value(name).unwrap_or(raw),
            Piece::Text(text) => text,
        };
        len = len.checked_add(text.len()).filter(|len| *len <= limit)?;
        resolved.push(text);
    }
    let mut out = String::with_capacity(len);
    for text in resolved {
        out.push_str(text);
    }
    Some(out)
}

pub(crate) fn is_name(name: &str) -> bool {
    name.starts_with(|c: char| c.is_ascii_alphabetic() || c == '_')
        && name
            .bytes()
            .all(|c| c.is_ascii_alphanumeric() || c == b'_' || c == b'-')
}

enum Piece<'a> {
    Text(&'a str),
    Name { name: &'a str, raw: &'a str },
}

fn pieces(text: &str) -> impl Iterator<Item = Result<Piece<'_>, String>> {
    let mut rest = text;
    core::iter::from_fn(move || {
        if rest.is_empty() {
            return None;
        }
        let result = (|| {
            let end = rest.find(['{', '}', '\\', '\0']).unwrap_or(rest.len());
            if end > 0 {
                let text = &rest[..end];
                rest = &rest[end..];
                return Ok(Piece::Text(text));
            }
            if rest.starts_with('\\') {
                if !matches!(rest.as_bytes().get(1), Some(b'{' | b'}' | b'\\')) {
                    return Err("invalid MF2 escape; escape only braces and backslashes".into());
                }
                let text = &rest[1..2];
                rest = &rest[2..];
                return Ok(Piece::Text(text));
            }
            if !rest.starts_with('{') {
                return Err("unescaped closing brace or NUL in MF2 text".into());
            }
            if rest.starts_with("{{") {
                return Err("MF2 quoted pattern is not implemented".into());
            }
            let end = rest.find('}').ok_or("unclosed MF2 brace")?;
            let expression = rest[1..end].trim();
            if expression.starts_with(['#', '/']) {
                return Err("MF2 markup is not implemented".into());
            }
            if let Some(at) = expression.find(':') {
                let function = expression[at..].split_whitespace().next().unwrap();
                return Err(format!("MF2 function `{function}` is not implemented"));
            }
            if expression.contains(',') {
                return Err("plural/select syntax is not implemented; tables use MF2".into());
            }
            if expression.contains('@') {
                return Err("MF2 attributes are not implemented".into());
            }
            let name = expression.strip_prefix('$').unwrap_or(expression);
            if !is_name(name) {
                return Err(
                    "MF2 literal or expression is not implemented; use {$name} or {name}".into(),
                );
            }
            let raw = &rest[..=end];
            rest = &rest[end + 1..];
            Ok(Piece::Name { name, raw })
        })();
        if result.is_err() {
            rest = "";
        }
        Some(result)
    })
}

/// The hour cycle a locale's Unicode extension forces (`hc-h23` in
/// `ca-gregory-hc-h23`): `h12` or `h23`, the two the format data carries;
/// `h11` and `h24` force none.
pub fn hour_cycle(extension: &str) -> Option<&str> {
    let mut subtags = extension.split('-');
    while let Some(key) = subtags.next() {
        if key.eq_ignore_ascii_case("hc") {
            return match subtags.next()? {
                c if c.eq_ignore_ascii_case("h12") => Some("h12"),
                c if c.eq_ignore_ascii_case("h23") => Some("h23"),
                _ => None,
            };
        }
    }
    None
}

// Two letters a code: regions in capitals, and the languages whose tags often name no region.
// CLDR 48 weekData; every other region starts on Monday.
const FRIDAY: &str = "MVdv";
const SATURDAY: &str = "AFBHDJEGIQIRKWLYOMQASDSYarfaps";
const SUNDAY: &str = "AGASBDBRBSBTBWBZCACNCODMDOETGTGUHKHNIDILINISJMJOJPKEKHKRLAMHMMMOMTMXMZNI\
NPPAPEPHPKPRPTPYSASGSVTHTTTWUMUSVEVIWSYEZAZWafamasbnbocrdzengnguhehiidiiisiujajvkikmknkokslomlmr\
mtmyndnenrnvomorpaptqusasdsmsnssstsutatethtitntsugurvexhzazhzu";
/// The same for the languages of three letters.
const SATURDAY_3: &str = "ckblrcmidmznsyr";
const SUNDAY_3: &str =
    "ainapwbgcbhoblabrxccpcebchochrciccomcrjcrkcrlcrmcstcswcwddavdoiebufilflaguz\
hawhchhmnisckamkgpkioklnkokkxvlktluolutluymaimasmermghmicmnimohmusneznnpnsoosapqmrajrejrhgsaqsatseh\
shnshpsrstrvvmwwalxnryrlyue";
const DAYS: [&str; 7] = ["mon", "tue", "wed", "thu", "fri", "sat", "sun"];

/// The first day of the week where `tag` is from: 1 for Monday to 7 for Sunday, as
/// `Temporal.PlainDate`'s `dayOfWeek` counts. The extension `-u-fw-mon` names a person's own.
pub fn first_day_of_week(tag: &str) -> u8 {
    let (name, extension) = tag.split_once("-u-").unwrap_or((tag, ""));
    let mut keys = extension
        .split('-')
        .skip_while(|k| !k.eq_ignore_ascii_case("fw"));
    let chosen = keys.nth(1).unwrap_or("");
    if let Some(i) = DAYS.iter().position(|day| day.eq_ignore_ascii_case(chosen)) {
        return i as u8 + 1;
    }
    let mut parts = name.split('-');
    let language = parts.next().unwrap_or("").to_ascii_lowercase();
    let region = (parts.take_while(|p| p.len() > 1))
        .find(|p| p.len() == 2 || p.len() == 3 && p.as_bytes()[0].is_ascii_digit())
        .map(str::to_ascii_uppercase);
    let code = region.unwrap_or(language);
    let lists = if code.len() == 2 {
        [FRIDAY, SATURDAY, SUNDAY]
    } else {
        ["", SATURDAY_3, SUNDAY_3]
    };
    let width = code.len().max(1);
    let listed = |list: &str| list.as_bytes().chunks(width).any(|c| c == code.as_bytes());
    (5..8)
        .zip(lists)
        .find_map(|(day, list)| listed(list).then_some(day))
        .unwrap_or(1)
}

/// The regional format `tag` with a person's first day of the week, 1 to 7, where the region
/// starts on another: `en-US-u-fw-mon`.
pub fn with_first_day(tag: &str, day: u8) -> String {
    match DAYS.get(usize::from(day).wrapping_sub(1)) {
        Some(name) if first_day_of_week(tag) != day => match tag.split_once("-u-") {
            // A tag's keys are in alphabetical order.
            Some((region, keys)) if keys.starts_with("hc-") => {
                format!("{region}-u-fw-{name}-{keys}")
            }
            None => format!("{tag}-u-fw-{name}"),
            _ => tag.into(),
        },
        _ => tag.into(),
    }
}

/// Literal and computed `setLocale` arguments share this bound and tag shape.
/// The empty string restores the host language.
pub fn valid_preference(tag: &str) -> bool {
    tag.is_empty()
        || (tag.len() <= 64
            && tag
                .split('-')
                .all(|part| !part.is_empty() && part.bytes().all(|b| b.is_ascii_alphanumeric())))
}

/// `language(-subtag)*`, the shape of a language that an app declares (LLP 1027.000.000).
pub fn is_language_tag(tag: &str) -> bool {
    let mut subtags = tag.split('-');
    let language = subtags.next().unwrap_or_default();
    (2..=8).contains(&language.len())
        && language.bytes().all(|b| b.is_ascii_alphabetic())
        && subtags
            .all(|s| (1..=8).contains(&s.len()) && s.bytes().all(|b| b.is_ascii_alphanumeric()))
}

/// The hour cycle `tag`'s Unicode extension forces (`en-US-u-hc-h23`).
fn tag_hour_cycle(tag: &str) -> Option<&str> {
    hour_cycle(tag.find("-u-").map_or("", |at| &tag[at + 3..]))
}

/// The format locale (LLP 1054.000.003 D6): the resolved table's whole
/// name, then, apart by a space no tag holds, the hour cycle the viewer's
/// regional format forces (`exactTime()`'s `formatLocale`,
/// `en-US-u-hc-h23`), unless the table's own name forces one: `de h23`,
/// `de-u-ca-gregory`.
pub fn format_tag(table: &str, format_locale: &str) -> String {
    match tag_hour_cycle(format_locale).filter(|_| tag_hour_cycle(table).is_none()) {
        Some(cycle) => format!("{table} {cycle}"),
        None => table.to_owned(),
    }
}

impl Plan {
    /// The table the viewer's `requested` locale (BCP 47) reads: the
    /// longest subtag prefix a table is named for, compared without case
    /// (RFC 4647 lookup: `zh-Hant-TW`, `zh-Hant`, `zh`), else the base.
    /// `None` when the plan has no strings.
    pub fn resolve_locale(&self, requested: &str) -> Option<&str> {
        self.resolve_languages(&[requested]).map(|id| self.str(id))
    }

    /// Whether an action can choose the language with `setLocale`. The host keeps such a choice.
    pub fn chooses_locale(&self) -> bool {
        const COMMAND: &str = "setLocale";
        let mut chooses = false;
        // A host asks at launch. Without the name there is no code to read.
        if self.locale.is_some() && self.strings.iter().any(|name| name == COMMAND) {
            self.each_code(&mut |code| {
                let (bytes, _) = self.read_code(self.code(code));
                chooses = chooses
                    || crate::bytecode::instructions(&bytes).flatten().any(|step| {
                        step.op == crate::Opcode::Command
                            && self.str(crate::StrId(step.args[0] as u32)) == COMMAND
                    });
            });
        }
        chooses
    }

    /// Try every subtag prefix of each preferred language before moving to
    /// the next. A match for the base language also ends the search.
    pub fn resolve_languages(&self, languages: &[impl AsRef<str>]) -> Option<crate::StrId> {
        let base = self.locales.first()?;
        for language in languages {
            let mut tag = language.as_ref();
            if !valid_preference(tag) {
                continue;
            }
            loop {
                if let Some(row) = self
                    .locales
                    .iter()
                    .find(|row| self.str(row.name).eq_ignore_ascii_case(tag))
                {
                    return Some(row.name);
                }
                let Some((prefix, _)) = tag.rsplit_once('-') else {
                    break;
                };
                tag = prefix;
            }
        }
        Some(base.name)
    }

    /// The writing direction of the table named `locale`, which the document is laid out in:
    /// `ltr` or `rtl`. An app without tables is laid out from left to right.
    pub fn direction_in(&self, locale: &str) -> &'static str {
        let row = self.locales.iter().find(|row| self.str(row.name) == locale);
        if row.is_some_and(|row| row.rtl) {
            "rtl"
        } else {
            "ltr"
        }
    }

    /// `key`'s text in the table named `locale`, or in the base when that
    /// table lacks it (a translation that is behind is still readable).
    pub fn localized(&self, locale: &str, key: &str) -> Option<&str> {
        let find = |row: &LocalesRow| {
            let texts = &self.texts[row.texts.start as usize..][..row.texts.len as usize];
            texts
                .binary_search_by(|t| self.str(t.key).cmp(key))
                .ok()
                .map(|i| self.str(texts[i].text))
        };
        self.locales
            .iter()
            .find(|row| self.str(row.name) == locale)
            .and_then(find)
            .or_else(|| find(self.locales.first()?))
    }

    /// The format data of the table a format locale names ([`format_tag`]'s
    /// `de h23`), and the hour cycle it forces, `h12` or `h23`: the one
    /// after the space, else the table name's own (LLP 1054.000.003 D6).
    /// `None` for a table the plan does not have or that carries no data.
    pub fn format_data<'a>(&'a self, locale: &'a str) -> Option<(&'a str, Option<&'a str>)> {
        let (table, cycle) = match locale.split_once(' ') {
            Some((table, cycle)) => (table, Some(cycle).filter(|c| matches!(*c, "h12" | "h23"))),
            None => (locale, tag_hour_cycle(locale)),
        };
        let data = self
            .locales
            .iter()
            .find(|row| self.str(row.name) == table)
            .map(|row| self.str(row.format))
            .filter(|data| !data.is_empty())?;
        Some((data, cycle))
    }

    /// Strings and their slot come together; each table is sorted by key
    /// (lookup is a binary search) and named once.
    pub(crate) fn validate_texts(&self) -> Result<(), PlanError> {
        let bad = |table, row: usize, field| PlanError::BadReference {
            table,
            row: row as u32,
            field,
        };
        #[cfg(exact_date_styles)]
        if !self.date_styles.is_empty()
            && !matches!(&self.date_styles[..], [row] if row.mask > 0 && row.mask < 1 << crate::DATE_STYLES.len())
        {
            return Err(bad("date_styles", 0, "mask"));
        }
        match self.locale {
            Some(id) => {
                let slot = self.slot(id);
                if self.type_(slot.ty).kind != TypeKind::String
                    || slot.owner.is_some()
                    || self.locales.is_empty()
                {
                    return Err(bad("header", 0, "locale"));
                }
            }
            None if !self.locales.is_empty() => return Err(bad("locales", 0, "name")),
            None => {}
        }
        // The format slot comes with format data in every row, as the
        // compiler bakes it (LLP 1054.000.003 D6).
        let formats = self
            .locales
            .iter()
            .filter(|row| !self.str(row.format).is_empty())
            .count();
        match self.format {
            Some(id) => {
                let slot = self.slot(id);
                if self.type_(slot.ty).kind != TypeKind::String
                    || slot.owner.is_some()
                    || slot.late
                    || slot.persist
                    || self.locale == Some(id)
                    || formats != self.locales.len()
                    || formats == 0
                {
                    return Err(bad("header", 0, "format"));
                }
            }
            None if formats > 0 => return Err(bad("locales", 0, "format")),
            None => {}
        }
        for (i, row) in self.locales.iter().enumerate() {
            let name = self.str(row.name);
            if name.is_empty()
                || self.locales[..i]
                    .iter()
                    .any(|other| self.str(other.name).eq_ignore_ascii_case(name))
            {
                return Err(bad("locales", i, "name"));
            }
            let texts = &self.texts[row.texts.start as usize..][..row.texts.len as usize];
            if texts
                .iter()
                .any(|text| validate_message(self.str(text.text)).is_err())
            {
                return Err(bad("locales", i, "texts"));
            }
            if texts
                .windows(2)
                .any(|pair| self.str(pair[0].key) >= self.str(pair[1].key))
            {
                return Err(bad("locales", i, "texts"));
            }
        }
        Ok(())
    }
}

/// The maximum UTF-8 byte length of a string built by an expression.
pub const MAX_STRING: usize = 1 << 26;

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn mf2_names_and_escapes_are_shared_by_validation_and_filling() {
        let text = r"Hi {$name}, {count} \{literal\} \\";
        validate_message(text).unwrap();
        assert_eq!(placeholders(text).collect::<Vec<_>>(), ["name", "count"]);
        assert_eq!(
            fill(text, |_| Some("Ada"), 100).unwrap(),
            r"Hi Ada, Ada {literal} \"
        );
        assert!(fill("{$n :number}", |_| Some("1"), 100).is_none());
        assert_eq!(
            fill("{$missing}", |_| None, 10).as_deref(),
            Some("{$missing}")
        );
    }

    #[test]
    fn expansion_counts_bytes_literals_and_unfilled_names_before_allocating() {
        assert_eq!(fill("{x}{x}", |_| Some("é"), 4).as_deref(), Some("éé"));
        assert_eq!(fill("{x}{x}", |_| Some("é"), 3), None);
        assert_eq!(fill("!{x}", |_| Some("abc"), 3), None);
        assert_eq!(fill("{missing}", |_| None, 8), None);
        assert_eq!(fill("{missing}", |_| None, 9).as_deref(), Some("{missing}"));
        assert_eq!(fill("literal", |_| None, 6), None);
        assert_eq!(fill("{x}", |_| Some(""), 0).as_deref(), Some(""));
    }
}
