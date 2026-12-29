//! List callbacks that a product links as native functions (LLP 1190 C9.3).
//!
//! `link` writes a function for a callback that computes numbers, booleans and records from
//! its item. The function assumes only what the callback's bytes say. A fact of the plan is
//! checked on entry, and a value of another kind gives the whole list back to the steps, so
//! every trap and limit is theirs.
use super::{bounds, callback, op, MAX_LISTS};
pub use super::{equal, Frame, Step, Trap};
use alloc::vec::Vec;
pub use exact_plan::Value;

pub mod link;

/// What a callback reads besides its item, and the record types it builds.
pub struct Reads {
    pub inputs: &'static [Input],
    pub records: &'static [(u32, u32)],
}

/// A value read once for the whole list.
pub enum Input {
    Slot(u32),
    Derive(u32),
}

pub struct Outer<'a> {
    locals: &'a [Value],
    inputs: &'a [Value],
}

impl<'a> Outer<'a> {
    #[inline]
    pub fn outer(&self, index: usize) -> Option<&'a Value> {
        self.locals.get(index)
    }
    #[inline]
    pub fn input(&self, index: usize) -> Option<&'a Value> {
        self.inputs.get(index)
    }
}

pub fn map(
    f: &mut Frame<'_>,
    s: &Step,
    reads: &Reads,
    body: impl Fn(&Outer<'_>, &Value, f64) -> Option<Value>,
) -> Result<(), Trap> {
    match apply::<false>(f, s, reads, body) {
        Some(()) => Ok(()),
        None => callback::map(f, s),
    }
}

pub fn filter(
    f: &mut Frame<'_>,
    s: &Step,
    reads: &Reads,
    body: impl Fn(&Outer<'_>, &Value, f64) -> Option<Value>,
) -> Result<(), Trap> {
    match apply::<true>(f, s, reads, body) {
        Some(()) => Ok(()),
        None => callback::filter(f, s),
    }
}

/// Borrow the row until the last field. A capture or an index in place
/// of the item leaves the list to the ordinary callback.
pub fn project<const FILTER: bool>(f: &mut Frame<'_>, s: &Step) -> Result<(), Trap> {
    let Some([local, fields @ ..]) = f.steps.get(f.next..s.operand as usize) else {
        return Err(Trap::Malformed { pc: s.pc });
    };
    let project = |outer: &Outer<'_>, item: &Value, _| {
        if local.operand as usize != outer.locals.len() {
            return None;
        }
        fields
            .iter()
            .try_fold(item, |v, step| field(v, step.operand as usize))
            .cloned()
    };
    let reads = Reads {
        inputs: &[],
        records: &[],
    };
    if FILTER {
        filter(f, s, &reads, project)
    } else {
        map(f, s, &reads, project)
    }
}

#[inline]
fn apply<const FILTER: bool>(
    f: &mut Frame<'_>,
    s: &Step,
    reads: &Reads,
    body: impl Fn(&Outer<'_>, &Value, f64) -> Option<Value>,
) -> Option<()> {
    let end = s.operand as usize;
    let at = f.arguments(1)?;
    let Value::List(items) = &f.stack[at] else {
        return None;
    };
    let items = items.clone();
    let steps = f.fuel.lists.saturating_add(items.len());
    let inside = f.active_callback().is_none_or(|c| end <= c.end);
    let known = |&(ty, fields): &(u32, u32)| {
        let ty = f.plan.types.get(ty as usize);
        ty.is_some_and(|ty| ty.fields.len == fields)
    };
    if items.is_empty() || steps > MAX_LISTS || end < f.next || !inside {
        return None;
    }
    if !reads.records.iter().all(known) {
        return None;
    }
    let base = f.stack.len();
    let loaded = reads.inputs.iter().all(|input| read(f, s.pc, input));
    let inputs = f.stack.split_off(base);
    if !loaded {
        return None;
    }
    let outer = Outer {
        locals: f.locals.get(f.locals_base..)?,
        inputs: &inputs,
    };
    let mut size = bounds::Size::container();
    let mut out = Vec::with_capacity(if FILTER { 0 } else { items.len() });
    let mut all_kept = FILTER;
    for (index, item) in items.iter().enumerate() {
        let value = body(&outer, item, index as f64)?;
        if !FILTER {
            f.fuel.sizes.charge(&mut size, &value, s.pc).ok()?;
            out.push(value);
        } else if flag(&value)? {
            f.fuel.sizes.charge(&mut size, item, s.pc).ok()?;
            if !all_kept {
                out.push(item.clone());
            }
        } else if core::mem::take(&mut all_kept) {
            out.extend_from_slice(&items[..index]);
        }
    }
    f.fuel.lists = steps;
    f.stack[at] = if all_kept {
        Value::List(items)
    } else {
        Value::list(out)
    };
    f.next = end;
    Some(())
}

fn read(f: &mut Frame<'_>, pc: usize, input: &Input) -> bool {
    match *input {
        Input::Slot(slot) => {
            let load = Step {
                run: op::load_slot,
                pc,
                operand: u64::from(slot),
            };
            op::load_slot(f, &load).is_ok()
        }
        Input::Derive(derive) => {
            let settled =
                (derive as usize) < f.plan.derives.len() && f.plan.unsettled_body(derive).is_none();
            let value = settled.then(|| f.scope.derive(derive, pc).ok()).flatten();
            f.stack.extend(value);
            f.stack.len() > f.stack_base && settled
        }
    }
}

// The operations of a linked function. `None` returns the list to the steps.

#[inline]
pub fn num(value: &Value) -> Option<f64> {
    value.as_number()
}
#[inline]
pub fn flag(value: &Value) -> Option<bool> {
    match value {
        Value::Bool(b) => Some(*b),
        _ => None,
    }
}
#[inline]
pub fn field(value: &Value, index: usize) -> Option<&Value> {
    match value {
        Value::Record(fields) => fields.get(index),
        _ => None,
    }
}
/// The item that `list.at(index)` names; the inner `None` is an index past the list.
#[inline]
pub fn at(list: &Value, index: f64) -> Option<Option<&Value>> {
    match list {
        Value::List(items) => {
            Some(exact_stdlib::number::at_index(items.len(), index).map(|i| &items[i]))
        }
        _ => None,
    }
}
#[inline]
pub fn held(option: &Value) -> Option<Option<&Value>> {
    match option {
        Value::Option(value) => Some(value.as_deref()),
        _ => None,
    }
}
#[inline]
pub fn record<const N: usize>(fields: [Value; N]) -> Option<Value> {
    let plain = fields
        .iter()
        .all(|v| matches!(v, Value::Number(_) | Value::Bool(_)));
    let value = Value::Record(fields.into());
    (plain || bounds::Sizes::default().check(&value, 0).is_ok()).then_some(value)
}
#[inline]
pub fn rem(a: f64, b: f64) -> f64 {
    super::expressions::rem_f64(a, b)
}
pub use calls_of::*;
mod calls_of {
    use crate::float;
    #[cfg(not(exact_core_no_std))]
    use exact_motion::math;
    pub use exact_stdlib::number::{js_max as max, js_min as min, js_round as round};
    #[cfg(exact_core_no_std)]
    use libm as math;
    #[inline]
    pub fn floor(n: f64) -> f64 {
        float::floor(n)
    }
    #[inline]
    pub fn ceil(n: f64) -> f64 {
        float::ceil(n)
    }
    pub fn sin(n: f64) -> f64 {
        math::sin(n)
    }
    pub fn cos(n: f64) -> f64 {
        math::cos(n)
    }
    pub fn sqrt(n: f64) -> f64 {
        math::sqrt(n)
    }
}
