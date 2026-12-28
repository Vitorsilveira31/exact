//! The formats of the reader's language in a page (LLP 1060). The page prints numbers, dates and
//! times from the records that the core reads, so both show the same characters, whatever locale
//! data the browser has.
use crate::{plan::Plan, resource::quote};
use contract_lower::formats::FIELDS;
use exact_core_eval::format::{date_names, CURRENCIES};
use exact_plan::{bytecode, Opcode, Stdlib, StrId};
use serde_json::{json, Map, Value};
use std::collections::{BTreeMap, BTreeSet};

/// A formatter, its literal style, and the currency or digit count of a number or the units of a
/// length.
pub(crate) type Form = (Stdlib, String, String);

/// Whether `formatDate` prints one name in this style, and not a whole date.
pub(crate) fn standalone(style: &str) -> bool {
    style.starts_with("weekday") || exact_plan::DATE_STYLES.contains(&style) && style != "full"
}

/// The formats that follow the language of the page. A day key is the same in all languages.
pub(crate) fn used<'a>(plan: &'a Plan) -> &'a BTreeSet<Form> {
    plan.facts.formats.get_or_init(|| {
        let bytes = plan.code_bytes();
        let ops: Vec<_> = bytecode::instructions(&bytes).flatten().collect();
        let literal = |at: usize| match ops[at].op {
            Opcode::Str => plan.str(StrId(ops[at].args[0] as u32)).to_owned(),
            Opcode::Number => ops[at].number.to_string(),
            _ => String::new(),
        };
        let calls = ops.windows(2).enumerate().filter_map(|(at, pair)| {
            // Lowering puts the literals and then the format slot immediately before the call.
            let f = match pair {
                [slot, call] if slot.op == Opcode::LoadSlot && call.op == Opcode::Call => {
                    Stdlib::from_wire(call.args[0] as u8).filter(|f| f.localized())?
                }
                _ => return None,
            };
            let last = literal(at.checked_sub(1)?);
            Some(match f {
                Stdlib::FormatNumber | Stdlib::FormatDuration => {
                    (f, literal(at.checked_sub(2)?), last)
                }
                _ => (f, last, String::new()),
            })
        });
        calls.filter(|(_, style, _)| style != "iso").collect()
    })
}

/// One language's record, split as the page's functions read it.
struct Record<'a> {
    data: &'a str,
    /// The hour cycle that the table's own name asks for.
    cycle: &'a str,
    page: Map<String, Value>,
}

impl<'a> Record<'a> {
    fn field(&self, name: &str) -> &'a str {
        let at = FIELDS.iter().position(|field| *field == name).unwrap();
        self.data.split('\u{1e}').nth(at).unwrap_or_default()
    }

    fn list(&self, name: &str) -> Vec<&'a str> {
        self.field(name).split('\u{1f}').collect()
    }

    /// A template and the names that it takes.
    fn form(&self, name: &str) -> Value {
        let names = self.list(&format!("{name}Names"));
        [vec![self.field(name)], names].concat().into()
    }

    /// A template and the periods of its day, each with its first minute.
    fn clock(&self, name: &str) -> Value {
        let name = format!("{name}{}", self.cycle);
        let periods = self.list(&format!("{name}Periods")).into_iter();
        let periods = periods.filter_map(|period| {
            let (from, name) = period.split_once('\u{1d}')?;
            Some(json!([from.parse::<u32>().ok()?, name]))
        });
        let form = std::iter::once(self.field(&name).into());
        form.chain(periods).collect()
    }

    fn put(&mut self, group: &str, key: &str, value: Value) {
        let group = self.page.entry(group).or_insert_with(|| json!({}));
        group[key] = value;
    }

    fn date(&mut self, f: Stdlib, style: &str) {
        let (name, first) = match style {
            "month-year" => ("monthYear", 3),
            "month-day" => ("monthDay", 6),
            _ => ("medium", 0),
        };
        let form = match date_names(self.data, style) {
            Some(names) => names.split('\u{1f}').collect(),
            None if style == "full" => self.list(style).into(),
            None => self.form(name),
        };
        self.page.insert(style.into(), form);
        if f == Stdlib::FormatDateRange {
            // Nine templates for days, months and years that differ, then the months of a range
            // where a date names them otherwise.
            let ranges = self.list("ranges");
            let used = &ranges[first..first + 3];
            if used.iter().any(|form| form.contains("{R}")) {
                self.page.insert("R".into(), ranges[9..].into());
            }
            let pairs = used.iter().map(|form| match *form {
                "" => Value::Null,
                form => form.split('\u{1d}').collect(),
            });
            self.put("ranges", style, pairs.collect());
        }
    }

    fn day(&mut self, mode: &str) {
        self.put("day", "days", self.list("days").into());
        match mode {
            "section" => {
                self.put("day", "labels", self.list("weekdayLabels").into());
                self.put("day", "thisYear", self.form("weekdayDate"));
                self.put("day", "year", self.form("weekdayYear"));
            }
            "list" => {
                self.put("day", "weekdays", self.list("weekdays").into());
                self.put("day", "short", self.form("short"));
            }
            _ => {
                self.put("day", "medium", self.form("medium"));
                self.put("day", "both", self.field("dateTime").into());
            }
        }
        if matches!(mode, "list" | "day-time") {
            self.put("times", "short", self.clock("time"));
        }
    }

    /// The plural category letters, then the forms of each unit.
    fn units(&self, name: &str) -> Value {
        let mut fields = self.list(name).into_iter();
        let letters = fields.next().map(Value::from);
        letters
            .into_iter()
            .chain(fields.map(|unit| templates(unit.split('\u{1d}')).collect()))
            .collect()
    }

    /// The signed templates, the fraction digits and the three symbols of a number.
    fn number(&mut self, style: &str, detail: &str) {
        let own = ["decimal", "group", "grouping"].map(|name| self.field(name));
        let signed = self.list("decimalStyle");
        let digits = detail.parse::<usize>();
        let form = match style {
            "currency" => {
                let at = CURRENCIES.iter().position(|row| row.0 == detail).unwrap();
                let row: Vec<_> = self.list("currencies")[at].split('\u{1d}').collect();
                let signed = self.list("currencyTemplates")[row[0].parse::<usize>().unwrap()];
                let signed: Vec<_> = signed.split('\u{1d}').collect();
                let signed: Vec<_> = signed.iter().map(|t| t.replace("{¤}", row[1])).collect();
                let digits = CURRENCIES[at].2;
                json!([signed, digits, digits, row[2..]])
            }
            "percent" => {
                let (percent, digits) = (self.list("percent"), digits.unwrap_or(0));
                json!([percent[..2], digits, digits, percent[2..]])
            }
            "compact" => {
                let entries = self.list("compact").into_iter().map(|entry| {
                    let mut parts = entry.split('\u{1d}');
                    let Some(shown) = parts.next().and_then(|n| n.parse::<u32>().ok()) else {
                        return json!([]);
                    };
                    let mut entry = vec![shown.into()];
                    entry.extend(templates(parts));
                    entry.into()
                });
                let entries: Value = entries.collect();
                json!([["{#}", signed[1]], 0, 0, own, entries, self.list("plurals")])
            }
            _ => json!([
                signed,
                digits.clone().unwrap_or(0),
                digits.unwrap_or(3),
                own
            ]),
        };
        self.put("numbers", &format!("{style}{detail}"), form);
    }
}

/// The template of `other`, then those of other plural categories by their letter.
fn templates<'a>(mut parts: impl Iterator<Item = &'a str>) -> impl Iterator<Item = Value> {
    let other = parts.next().map(Value::from);
    let words: Map<_, _> = parts
        .map(|word| (word[..1].to_owned(), word[1..].into()))
        .collect();
    let words = (!words.is_empty()).then(|| words.into());
    other.into_iter().chain(words)
}

/// `$names`: for each language, what the formats of this app take from its record.
pub(crate) fn table(plan: &Plan) -> String {
    let mut locales = BTreeMap::new();
    for row in &plan.locales {
        let name = plan.str(row.name);
        let (data, cycle) = plan.format_data(name).unwrap_or_default();
        let mut record = Record {
            data,
            cycle: cycle.map_or("", |cycle| &cycle[1..]),
            page: Map::new(),
        };
        for (f, style, detail) in used(plan) {
            match f {
                Stdlib::FormatTime if style == "short" => {
                    record.put("times", style, record.clock("time"));
                }
                Stdlib::FormatTime => record.put("times", style, record.clock("time2Digit")),
                Stdlib::FormatDay => record.day(style),
                Stdlib::FormatNumber if style == "file" => {
                    record.number("decimal", "");
                    let units = record.units("fileSizes");
                    record.page.insert("file".into(), units);
                }
                Stdlib::FormatNumber => record.number(style, detail),
                Stdlib::FormatDuration => {
                    record.number("decimal", "");
                    let mut units = record.units("durations");
                    let units = units.as_array_mut().unwrap();
                    // The letters, then six fields for the short forms and six for the long.
                    units.drain(if style == "long" { 1..7 } else { 7..13 });
                    record.put("durations", style, units.clone().into());
                }
                Stdlib::RelativeTime => {
                    record.number("decimal", "");
                    let words = record.units("relativeTimes");
                    record.page.insert("relative".into(), words);
                }
                _ => record.date(*f, style),
            }
        }
        let digits = record.field("digits");
        let written = |(f, style, _): &Form| *f != Stdlib::FormatDate || !standalone(style);
        if !digits.is_empty() && used(plan).iter().any(written) {
            let digits = digits.chars().map(String::from);
            record.page.insert("digits".into(), digits.collect());
        }
        locales.insert(name, record.page);
    }
    format!(
        "const $names=JSON.parse({});",
        quote(&serde_json::to_string(&locales).unwrap())
    )
}
