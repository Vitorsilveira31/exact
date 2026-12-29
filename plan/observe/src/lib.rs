//! Plan state observation: persisted-value encoding, state-schema SHA-256
//! digests, and bounded positional-record decoding (`std`-only leaf crate).
//!
//! Kept outside `#![no_std]` `exact-plan` so `sha2` and `std` can never unify
//! onto shipping `#![no_std]` products (LLP 1230 D2, P9).

#![forbid(unsafe_code)]

use exact_plan::{Plan, SlotsId, TypeKind, TypesId, Value};
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;
use std::fmt::Write as _;
use std::rc::Rc;

mod widgets;
pub use widgets::{placed_answer, restore_choices, save_widget_value};

/// The most a persisted value may hold, in bytes.
pub const PERSIST_LIMIT: usize = 256 * 1024;

/// The deepest a Contract type may nest.
const MAX_TYPE_DEPTH: usize = 64;

/// Maximum input bytes accepted by [`decode_observed`].
pub const OBSERVED_MAX_BYTES: usize = 2 * 1024 * 1024;

/// Maximum values examined by [`decode_observed`].
pub const OBSERVED_MAX_VALUES: usize = 65_536;

/// Write `text` as a JSON string literal into `out`.
pub fn quote_json(text: &str, out: &mut String) {
    out.push('"');
    for c in text.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            '\u{8}' => out.push_str("\\b"),
            '\u{c}' => out.push_str("\\f"),
            c if (c as u32) < 0x20 => {
                use std::fmt::Write;
                let _ = write!(out, "\\u{:04x}", c as u32);
            }
            c => out.push(c),
        }
    }
    out.push('"');
}

/// Encode a value as canonical JSON text, a record as its fields in order.
pub fn encode(v: &Value, out: &mut String) {
    match v {
        Value::Number(n) if n.is_nan() => out.push_str("\"NaN\""),
        Value::Number(n) if n.is_infinite() => out.push_str(if *n > 0.0 {
            "\"Infinity\""
        } else {
            "\"-Infinity\""
        }),
        Value::Number(n) => exact_num::push_text!(out, "{}", exact_num::Shortest(*n)),
        Value::Bool(b) => out.push_str(if *b { "true" } else { "false" }),
        v @ exact_plan::str_value!() => quote_json(v.text(), out),
        Value::Option(None) | Value::Unit => out.push_str("null"),
        Value::Option(Some(v)) => encode(v, out),
        Value::List(items) | Value::Record(items) => {
            out.push('[');
            for (i, v) in items.iter().enumerate() {
                if i != 0 {
                    out.push(',');
                }
                encode(v, out);
            }
            out.push(']');
        }
    }
}

/// The names and types of the fields in every record that `ty` holds, as text, or `None`
/// when it holds none. A record is kept as its fields in order, so a value is read back
/// only under the shape it was kept under.
pub fn record_shape(plan: &Plan, ty: TypesId) -> Option<String> {
    fn write(plan: &Plan, ty: TypesId, out: &mut String) {
        let row = plan.type_(ty);
        match row.kind {
            TypeKind::Record => {
                out.push('{');
                for id in row.fields.iter() {
                    let field = plan.field(id);
                    out.push_str(plan.str(field.name));
                    out.push(':');
                    write(plan, field.ty, out);
                    out.push(',');
                }
                out.push('}');
            }
            TypeKind::Number => out.push('n'),
            TypeKind::Bool => out.push('b'),
            TypeKind::String => out.push('s'),
            TypeKind::Option => out.push('?'),
            _ => out.push('*'),
        }
        if let Some(elem) = row.elem {
            write(plan, elem, out);
        }
    }
    let mut shape = String::new();
    write(plan, ty, &mut shape);
    shape.contains('{').then_some(shape)
}

fn windows_shape(plan: &Plan, ty: TypesId) -> String {
    record_shape(plan, ty).map(|s| s + "\n").unwrap_or_default()
}

/// Windows counts these bytes against the limit before adding the file digest (LLP 1271.004 D1).
pub fn windows_bytes(plan: &Plan, ty: TypesId, value: &Value) -> Vec<u8> {
    let mut writer = exact_plan::bytes::Writer::default();
    writer.bytes(windows_shape(plan, ty).as_bytes());
    value.encode(&mut writer);
    writer.into_vec()
}

/// The engine checks the decoded value against the slot's current type.
pub fn restore_windows(plan: &Plan, ty: TypesId, bytes: &[u8]) -> Option<Value> {
    let body = bytes.strip_prefix(windows_shape(plan, ty).as_bytes())?;
    Value::from_bytes(body).ok()
}

/// What comes before a kept value that holds a record. A `]` ends it.
fn shape_prefix(plan: &Plan, ty: TypesId) -> Option<String> {
    let mut prefix = String::from("[");
    quote_json(&record_shape(plan, ty)?, &mut prefix);
    prefix.push(',');
    Some(prefix)
}

/// The text a host keeps for a persisted value of type `ty`: `None` when it is too long.
pub fn save(plan: &Plan, ty: TypesId, value: &Value) -> Option<String> {
    let prefix = shape_prefix(plan, ty);
    let mut text = prefix.clone().unwrap_or_default();
    encode(value, &mut text);
    if prefix.is_some() {
        text.push(']');
    }
    (text.len() <= PERSIST_LIMIT).then_some(text)
}

/// What a host logs when [`save`] refuses the value of the state `name`.
pub fn not_saved(name: &str) -> String {
    let limit = PERSIST_LIMIT / 1024;
    format!("Exact did not save {name}. The next start reads the last saved value. Keep its JSON within {limit} KiB.")
}

/// The value in kept text: `None` when any part of it no longer fits `ty`.
pub fn restore(plan: &Plan, ty: TypesId, text: &[u8]) -> Option<Value> {
    if text.len() > PERSIST_LIMIT {
        return None;
    }
    let text = match shape_prefix(plan, ty) {
        Some(prefix) => text.strip_prefix(prefix.as_bytes())?.strip_suffix(b"]")?,
        None => text,
    };
    decode(plan, ty, text).filter(|value| value.conforms(plan, ty))
}

/// The most entries that an app saves for one widget.
const WIDGET_ENTRIES: usize = 100;

/// The values that a widget shows (LLP 1126.000 D8): a line for each entry of `value`, in the order
/// of their dates, with the date and the props as [`save`] writes them. `None` when they are too
/// many or too long.
pub fn save_entries(plan: &Plan, ty: TypesId, value: &Value) -> Option<String> {
    let entry = plan.type_(plan.type_(ty).elem?);
    let mut fields = entry.fields.iter().map(|id| plan.field(id));
    let props = fields.position(|field| plan.str(field.name) == "props")?;
    let ty = plan.field(entry.fields.iter().nth(props)?).ty;
    let Value::List(rows) = value else {
        return None;
    };
    let mut entries = Vec::new();
    for row in rows.iter() {
        let Value::Record(values) = row else {
            return None;
        };
        let (Value::Number(date), props) = (&values[1 - props], &values[props]) else {
            return None;
        };
        entries.push((*date, save(plan, ty, props)?));
    }
    entries.sort_by(|a, b| a.0.total_cmp(&b.0));
    let mut text = String::new();
    for (date, line) in &entries {
        let _ = writeln!(text, "{date} {line}");
    }
    (entries.len() <= WIDGET_ENTRIES && text.len() <= PERSIST_LIMIT).then_some(text)
}

/// The state of a widget's plan that holds its props, and their value in `text`, one entry that
/// [`save_entries`] wrote. Those of another version of the app can have another shape.
pub fn restore_snapshot(plan: &Plan, text: &[u8]) -> Result<(SlotsId, Value), String> {
    let mut slots = plan.slots.iter();
    let index = slots.position(|slot| plan.str(slot.name) == "snapshot_props");
    let id = SlotsId(index.ok_or("the plan is no widget")? as u32);
    let value = restore(plan, plan.slot(id).ty, text);
    Ok((id, value.ok_or("the saved props have another shape")?))
}

/// The value in the text that a host kept for the state `id`. `log` hears when the state cannot
/// take it, and nothing of the text.
pub fn restore_state(
    plan: &Plan,
    id: SlotsId,
    text: &[u8],
    log: impl FnOnce(&str),
) -> Option<Value> {
    let slot = plan.slot(id);
    let value = restore(plan, slot.ty, text);
    if value.is_none() {
        let name = plan.str(slot.name);
        log(&format!("Exact did not read {name}, so the state starts from its declared value. What was saved is too long or does not fit the state's type."));
    }
    value
}

/// Decode `text` as a value of type `ty`: `None` when it does not fit.
pub fn decode(plan: &Plan, ty: TypesId, text: &[u8]) -> Option<Value> {
    let mut r = Reader {
        b: text,
        at: 0,
        observed: None,
    };
    let v = r.value(plan, ty, 0)?;
    r.space();
    (r.at == r.b.len()).then_some(v)
}

/// Decode `text` as a JSON string, unescaping escapes: `None` when it is not one.
pub fn decode_string(text: &[u8]) -> Option<String> {
    let mut r = Reader {
        b: text,
        at: 0,
        observed: None,
    };
    let s = r.string()?;
    r.space();
    (r.at == r.b.len()).then_some(s)
}

/// Compute the deterministic SHA-256 digest of a plan's root state schema.
/// Names and field order are significant; plan-local identifiers are omitted.
pub fn state_schema(plan: &Plan) -> Result<String, String> {
    fn name(hash: &mut Sha256, text: &str) {
        hash.update((text.len() as u64).to_le_bytes());
        hash.update(text.as_bytes());
    }
    fn shape(
        plan: &Plan,
        ty: TypesId,
        depth: usize,
        seen: &mut BTreeMap<u32, [u8; 32]>,
    ) -> Result<[u8; 32], String> {
        if depth > 64 {
            return Err("state schema exceeds 64 levels; simplify the state type".into());
        }
        if let Some(digest) = seen.get(&ty.0) {
            return Ok(*digest);
        }
        let row = plan.type_(ty);
        let mut hash = Sha256::new();
        hash.update([row.kind as u8, u8::from(row.elem.is_some())]);
        name(&mut hash, plan.str(row.name));
        if let Some(elem) = row.elem {
            hash.update(shape(plan, elem, depth + 1, seen)?);
        }
        hash.update(row.fields.len.to_le_bytes());
        for id in row.fields.iter() {
            let field = plan.field(id);
            name(&mut hash, plan.str(field.name));
            hash.update(shape(plan, field.ty, depth + 1, seen)?);
        }
        let digest = hash.finalize().into();
        seen.insert(ty.0, digest);
        Ok(digest)
    }
    let mut seen = BTreeMap::new();
    let mut hash = Sha256::new();
    hash.update(b"exact3/state-schema/v1\0");
    for slot in plan.slots.iter().filter(|slot| slot.owner.is_none()) {
        name(&mut hash, plan.str(slot.name));
        hash.update(shape(plan, slot.ty, 0, &mut seen)?);
    }
    Ok(format!("{:x}", hash.finalize()))
}

/// Decode an observed value (accepting positional records up to 2 MiB, 65,536
/// values, and 32 nesting levels). Reports the byte count examined to `examined`.
pub fn decode_observed(
    plan: &Plan,
    ty: TypesId,
    text: &str,
    examined: impl FnOnce(usize),
) -> Option<Value> {
    if text.len() > OBSERVED_MAX_BYTES {
        return None;
    }
    let mut reader = Reader {
        b: text.as_bytes(),
        at: 0,
        observed: Some(Observed {
            text,
            remaining: OBSERVED_MAX_VALUES,
        }),
    };
    let value = reader.value(plan, ty, 0)?;
    reader.space();
    examined(reader.at);
    (reader.at == reader.b.len()).then_some(value)
}

struct Observed<'a> {
    text: &'a str,
    remaining: usize,
}

struct Reader<'a> {
    b: &'a [u8],
    at: usize,
    observed: Option<Observed<'a>>,
}

impl<'a> Reader<'a> {
    fn space(&mut self) {
        while self.b.get(self.at).is_some_and(u8::is_ascii_whitespace) {
            self.at += 1;
        }
    }

    fn eat(&mut self, word: &str) -> bool {
        self.space();
        let hit = self.b[self.at..].starts_with(word.as_bytes());
        if hit {
            self.at += word.len();
        }
        hit
    }

    fn depth_limit(&mut self) -> Option<usize> {
        let Some(observed) = &mut self.observed else {
            return Some(MAX_TYPE_DEPTH);
        };
        observed.remaining = observed.remaining.checked_sub(1)?;
        Some(32)
    }

    fn observes(&self) -> bool {
        self.observed.is_some()
    }

    fn tail(&self) -> Option<&'a str> {
        match &self.observed {
            Some(observed) => observed.text.get(self.at + 1..),
            None => std::str::from_utf8(&self.b[self.at + 1..]).ok(),
        }
    }

    fn value(&mut self, plan: &Plan, ty: TypesId, depth: usize) -> Option<Value> {
        if depth > self.depth_limit()? {
            return None;
        }
        let t = plan.type_(ty);
        match t.kind {
            TypeKind::Number => match self.string() {
                Some(s) => match s.as_str() {
                    "NaN" => Some(Value::Number(f64::NAN)),
                    "Infinity" => Some(Value::Number(f64::INFINITY)),
                    "-Infinity" => Some(Value::Number(f64::NEG_INFINITY)),
                    _ => None,
                },
                None => self.number().map(Value::Number),
            },
            TypeKind::Record => self.special(plan, ty, depth),
            TypeKind::String if self.observes() => self.special(plan, ty, depth),
            TypeKind::String => self.string().map(|s| Value::str(&s)),
            TypeKind::Bool if self.eat("true") => Some(Value::Bool(true)),
            TypeKind::Bool if self.eat("false") => Some(Value::Bool(false)),
            TypeKind::Option if self.eat("null") => Some(Value::Option(None)),
            TypeKind::Option => {
                let v = self.value(plan, t.elem?, depth + 1)?;
                Some(Value::Option(Some(Rc::new(v))))
            }
            TypeKind::List => {
                let elem = t.elem?;
                if !self.eat("[") {
                    return None;
                }
                let mut items = Vec::new();
                if !self.eat("]") {
                    loop {
                        items.push(self.value(plan, elem, depth + 1)?);
                        if self.eat("]") {
                            break;
                        }
                        if !self.eat(",") {
                            return None;
                        }
                    }
                }
                if self.observes()
                    && plan
                        .list_maximum(ty)
                        .is_some_and(|n| items.len() > n.get() as usize)
                {
                    return None;
                }
                Some(Value::list(items))
            }
            _ => None,
        }
    }

    fn special(&mut self, plan: &Plan, ty: TypesId, depth: usize) -> Option<Value> {
        let shape = plan.type_(ty);
        if shape.kind == TypeKind::String {
            let value = Value::str(&self.string()?);
            return value.conforms(plan, ty).then_some(value);
        }
        if !self.eat("[") {
            return None;
        }
        let mut values = Vec::new();
        for field in shape.fields.iter() {
            if !values.is_empty() && !self.eat(",") {
                return None;
            }
            values.push(self.value(plan, plan.field(field).ty, depth + 1)?);
        }
        self.eat("]").then(|| Value::record(values))
    }

    fn number(&mut self) -> Option<f64> {
        self.space();
        let start = self.at;
        while self
            .b
            .get(self.at)
            .is_some_and(|c| c.is_ascii_digit() || matches!(c, b'-' | b'+' | b'.' | b'e' | b'E'))
        {
            self.at += 1;
        }
        let text = std::str::from_utf8(&self.b[start..self.at]).ok()?;
        let n = exact_num::parse_f64(text).ok()?;
        (n.is_finite()
            && text
                .trim_start_matches('-')
                .starts_with(|c: char| c.is_ascii_digit()))
        .then_some(n)
    }

    fn string(&mut self) -> Option<String> {
        self.space();
        if self.b.get(self.at) != Some(&b'"') {
            return None;
        }
        let rest = self.tail()?;
        let mut out = String::new();
        let mut chars = rest.char_indices();
        while let Some((i, c)) = chars.next() {
            match c {
                '"' => {
                    self.at += 1 + i + 1;
                    return Some(out);
                }
                '\\' => match chars.next()?.1 {
                    'n' => out.push('\n'),
                    't' => out.push('\t'),
                    'r' => out.push('\r'),
                    'b' => out.push('\u{8}'),
                    'f' => out.push('\u{c}'),
                    'u' => out.push(exact_plan::value::json_unicode_escape(
                        chars.by_ref().map(|(_, c)| c),
                    )?),
                    c @ ('"' | '\\' | '/') => out.push(c),
                    _ => return None,
                },
                c if (c as u32) < 0x20 => return None,
                c => out.push(c),
            }
        }
        None
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn encode_and_decode_string_round_trip() {
        let mut out = String::new();
        encode(&Value::str("hello\n\"world\""), &mut out);
        assert_eq!(out, "\"hello\\n\\\"world\\\"\"");
        assert_eq!(
            decode_string(out.as_bytes()).as_deref(),
            Some("hello\n\"world\"")
        );
    }

    #[test]
    fn decode_string_unicode_escape_refuses_a_sign() {
        assert_eq!(decode_string(br#""\u0041""#).as_deref(), Some("A"));
        assert_eq!(decode_string(br#""\u+041""#), None);
    }

    #[test]
    fn seeded_oversize_observed_input_is_refused() {
        let plan = Plan::default();
        let big = "a".repeat(OBSERVED_MAX_BYTES + 1);
        let mut called = false;
        assert!(decode_observed(&plan, TypesId(0), &big, |_| called = true).is_none());
        assert!(!called);
    }

    #[test]
    fn state_schema_is_deterministic_on_empty_plan() {
        let plan = Plan::default();
        let a = state_schema(&plan).unwrap();
        let b = state_schema(&plan).unwrap();
        assert_eq!(a, b);
        assert_eq!(a.len(), 64);
    }
}
