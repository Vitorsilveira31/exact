use super::Interim;
use alloc::vec::Vec;
use exact_plan::Value;

fn word(bytes: &mut &[u8]) -> Option<u64> {
    Some(u64::from_le_bytes(bytes.split_off(..8)?.try_into().ok()?))
}

fn text<'a>(bytes: &mut &'a [u8]) -> Option<&'a str> {
    let len = usize::try_from(word(bytes)?).ok()?;
    core::str::from_utf8(bytes.split_off(..len)?).ok()
}

#[cfg(not(exact_core_no_std))]
fn contains(engine: &Interim, names: &str, id: &str) -> Option<()> {
    if id.is_empty() || id.contains('\0') {
        return None;
    }
    let (ty, Value::List(rows)) = engine.answered_value(names)? else {
        return None;
    };
    let plan = engine.plan();
    let fields = plan.type_(plan.type_(ty).elem?).fields;
    let key = fields
        .iter()
        .position(|f| plan.str(plan.field(f).name) == "id")?;
    rows.iter()
        .any(|row| matches!(row, Value::Record(values) if values.get(key).and_then(Value::as_str) == Some(id)))
        .then_some(())
}

pub(super) fn read(_engine: &Interim, mut bytes: &[u8], _missing: &mut bool) -> Option<Vec<Value>> {
    let mut args = Vec::new();
    while let Some(tag) = bytes.split_off_first() {
        args.push(match tag {
            b's' => Value::str(text(&mut bytes)?),
            b'n' => {
                let number = f64::from_bits(word(&mut bytes)?);
                Value::Number(number.is_finite().then_some(number)?)
            }
            b'i' => {
                let integer = word(&mut bytes)? as i64;
                if integer.unsigned_abs() > 9_007_199_254_740_991 {
                    return None;
                }
                Value::Number(integer as f64)
            }
            #[cfg(not(exact_core_no_std))]
            b'e' => {
                let names = text(&mut bytes)?;
                let id = text(&mut bytes)?;
                if contains(_engine, names, id).is_none() {
                    *_missing = true;
                    return None;
                }
                Value::str(id)
            }
            _ => return None,
        });
    }
    Some(args)
}
