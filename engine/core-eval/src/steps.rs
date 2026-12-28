//! The steps of a body: its wire instructions decoded, each with the handler that runs it.
use super::*;

/// Decode one validated wire instruction using the format's operand table.
pub fn instruction(r: &mut Reader<'_>) -> Result<(Opcode, [u64; 3]), Trap> {
    let pc = r.position();
    let malformed = |_| Trap::Malformed { pc };
    let op = Opcode::from_wire(r.u8().map_err(malformed)?).ok_or_else(|| Trap::Malformed { pc })?;
    let mut args = [0; 3];
    for (arg, operand) in args.iter_mut().zip(op.operands()) {
        *arg = match operand {
            Operand::U8 | Operand::Enum(_) => u64::from(r.u8().map_err(malformed)?),
            Operand::U16 => u64::from(r.u16().map_err(malformed)?),
            Operand::U32 | Operand::Idx(_) | Operand::Str => u64::from(r.u32().map_err(malformed)?),
            Operand::F64 => r.f64().map_err(malformed)?.to_bits(),
        };
    }
    Ok((op, args))
}

fn resolve(
    bytes: &[u8],
    counts: bool,
    mut handler: impl FnMut(Opcode, Option<Stdlib>) -> Result<Handler, String>,
) -> Result<Vec<Step>, String> {
    let mut r = Reader::new(bytes);
    let mut steps = Vec::with_capacity(exact_plan::bytecode::instructions(bytes).count());
    let mut jumps = Vec::new();
    while !r.is_empty() {
        let pc = r.position();
        let (op, args) = instruction(&mut r).map_err(|e| format!("{e:?}"))?;
        let call = if op == Opcode::Call {
            Some(Stdlib::from_wire(args[0] as u8).ok_or("invalid roster operand")?)
        } else {
            None
        };
        // The pair is a distinct link key in products that share a handler
        // table. Leave the callback and length steps available to other paths.
        let run = if counts
            && op == Opcode::Filter
            && exact_plan::bytecode::membership_count(r.clone(), args[0] as usize).is_some()
        {
            handler(op, Some(Stdlib::Includes))?
        } else {
            handler(op, call)?
        };
        if matches!(
            op,
            Opcode::Jump | Opcode::JumpIfFalse | Opcode::JumpIfNone | Opcode::Map | Opcode::Filter
        ) {
            jumps.push(steps.len());
        }
        let operand = match op {
            Opcode::Ne => 1,
            Opcode::Send if args[0] < 1 << 24 && args[1] < 1 << 24 => {
                (args[0] << 40) | (args[1] << 16) | args[2]
            }
            Opcode::Send => return Err("send.operand-range".into()),
            Opcode::Command | Opcode::CallActionProp => (args[0] << 16) | (args[1] & 0xffff),
            _ => call.map_or(args[0], |f| f.arity() as u64),
        };
        steps.push(Step { run, pc, operand });
    }
    for index in jumps {
        let target = steps[index].operand as usize;
        if target <= steps[index].pc {
            return Err(format!("backward jump at {}", steps[index].pc));
        }
        let next = if target == bytes.len() {
            steps.len()
        } else {
            steps
                .binary_search_by_key(&target, |s| s.pc)
                .map_err(|_| format!("invalid jump target {target}"))?
        };
        steps[index].operand = next as u64;
    }
    Ok(steps)
}

/// Resolve with the compiler's full tables, reporting the symbol for each step.
pub fn resolve_symbols(
    bytes: &[u8],
    plan: Option<&Plan>,
    mut symbol: impl FnMut(Opcode, Option<Stdlib>, &'static str),
) -> Result<Vec<Step>, String> {
    let counts = plan.is_none_or(|p| exact_plan::bytecode::stack::uses_membership_count(p, bytes));
    resolve(bytes, counts, |op, call| {
        let (run, name): (Handler, _) = match (op, call) {
            (Opcode::Filter, Some(Stdlib::Includes)) => {
                (op::membership_count, "op::membership_count")
            }
            (_, Some(f)) => calls::resolve_call(f).ok_or_else(|| format!("stdlib.{}", f.name()))?,
            (_, None) => select(op).ok_or_else(|| format!("opcode.{op:?}"))?,
        };
        symbol(op, call, name);
        Ok(run)
    })
}

/// The step that a product links for `op`. The dynamic step is `name`, which shares.
pub fn linked_name(op: Opcode, name: &'static str, shares: bool) -> &'static str {
    if op == Opcode::LoadDerive && !shares {
        "op::load_derive"
    } else {
        name
    }
}

/// Dynamic loading for the hostless plan adapter.
pub fn lower(bytes: &[u8]) -> Result<Vec<Step>, String> {
    resolve_symbols(bytes, None, |_, _, _| {})
}

/// Lower a matched product body with only its plan's opcode and standard call handlers.
pub fn lower_linked(
    bytes: &[u8],
    lookup: impl Fn(Opcode, Option<Stdlib>) -> Option<Handler>,
) -> Result<Vec<Step>, String> {
    let counts = lookup(Opcode::Filter, Some(Stdlib::Includes)).is_some();
    resolve(bytes, counts, |op, call| {
        lookup(op, call)
            .ok_or_else(|| "unlinked instruction; regenerate the evaluator links".into())
    })
}

/// Append the selected steps to the product source without linking the resolver. A list
/// callback that `natives` can write is a call of its function.
pub fn write_linked_body(
    bytes: &[u8],
    plan: Option<&Plan>,
    shares: bool,
    natives: &mut native::link::Functions,
    source: &mut String,
) -> Result<(), String> {
    use core::fmt::Write;
    let mut names = Vec::new();
    let steps = resolve_symbols(bytes, plan, |op, call, name| {
        names.push((op, call, linked_name(op, name, shares)))
    })?;
    let linked = names.iter().zip(&steps);
    let linked: Vec<_> = linked
        .map(|((op, call, _), step)| native::link::Linked::new(*op, *call, step))
        .collect();
    source.push_str("&[\n");
    for (at, (step, (op, _, name))) in steps.iter().zip(names).enumerate() {
        let native = match (plan, op) {
            (Some(plan), Opcode::Map | Opcode::Filter) => natives.callback(plan, &linked, at),
            _ => None,
        };
        let run = native.unwrap_or_else(|| format!("exact_core_eval::{name}"));
        writeln!(
            source,
            "    exact_core_eval::Step {{ run: {run}, pc: {}, operand: {} }},",
            step.pc, step.operand
        )
        .unwrap();
    }
    source.push(']');
    Ok(())
}
