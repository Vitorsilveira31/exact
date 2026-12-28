//! The steps that name a parallel send by a local key (LLP 1172.013 E11).
use crate::{Frame, Step, Trap};
use exact_plan::{MutationsId, Value};

/// The key on the stack, when it has the type its mutation declares.
fn key(f: &mut Frame<'_>, s: &Step) -> Result<(usize, Value), Trap> {
    let index = f.index(s, f.plan.mutations.len())?;
    let key = f.pop(s.pc)?;
    let ty = f.plan.send_key_type(MutationsId(index));
    if ty.is_some_and(|ty| key.conforms(f.plan, ty)) {
        Ok((index as usize, key))
    } else {
        Err(Trap::Malformed { pc: s.pc })
    }
}

pub fn send_key(f: &mut Frame<'_>, s: &Step) -> Result<(), Trap> {
    let (_, key) = key(f, s)?;
    f.scope.send_key(key, s.pc)
}

/// The scope answers with the keys of the sends that have not ended.
pub fn pending_key(f: &mut Frame<'_>, s: &Step) -> Result<(), Trap> {
    let (index, key) = key(f, s)?;
    let held = f.scope.mutation(index, false, s.pc)?;
    let pending = matches!(held, Value::List(keys) if keys.contains(&key));
    f.stack.push(Value::Bool(pending));
    Ok(())
}
