//! Operands of host commands in a lowered action.
use exact_plan::{
    bytecode::{js_binary_operator, Instruction},
    Opcode, Plan, StrId,
};

pub fn primitive_arity(op: Opcode) -> Option<usize> {
    match op {
        Opcode::Neg | Opcode::Not => Some(1),
        #[cfg(exact_count_scalars)]
        Opcode::CountScalars => Some(1),
        Opcode::Eq | Opcode::Ne => Some(2),
        _ => js_binary_operator(op).map(|_| 2),
    }
}

/// Operands consumed and whether a value replaces them on the fallthrough path.
/// Map and filter account for their callback as one operation. A return ends
/// the path, leaving the result for the analysis to inspect.
pub fn stack_effect(
    plan: &exact_plan::Plan,
    ins: &exact_plan::bytecode::Instruction,
) -> Option<(usize, bool)> {
    use exact_plan::Opcode as O;
    let id = ins.args[0] as usize;
    Some(match ins.op {
        O::Jump
        | O::JumpIfNone
        | O::DropLocal
        | O::Refresh
        | O::MoreResource
        | O::RetryResource
        | O::Return => (0, false),
        O::JumpIfFalse | O::Pop | O::BindLocal | O::StoreSlot => (1, false),
        #[cfg(exact_send_keys)]
        O::SendKey => (1, false),
        O::Command | O::CallActionProp => (ins.args[1] as usize, false),
        O::Send => (ins.args[2] as usize, false),
        O::Call => (exact_plan::Stdlib::from_wire(id as u8)?.arity(), true),
        O::Number
        | O::Bool
        | O::Str
        | O::None
        | O::Unit
        | O::LoadSlot
        | O::LoadDerive
        | O::LoadParam
        | O::LoadItem
        | O::LoadIndex
        | O::LoadBound
        | O::LoadLocal => (0, true),
        #[cfg(exact_send_keys)]
        O::PendingKey => (1, true),
        op if op.operands() == [exact_plan::Operand::Idx("resources")] || op.reads_mutation() => {
            (0, true)
        }
        O::Field | O::Some | O::Unwrap | O::Map | O::Filter => (1, true),
        O::List => (id, true),
        #[cfg(exact_functions)]
        O::CallFn => (usize::from(plan.functions.get(id)?.arity), true),
        O::NativeProps => (id * 2, true),
        O::Record => (plan.types[id].fields.len as usize, true),
        op => (primitive_arity(op)?, true),
    })
}

/// Follow forward branches, skipping map and filter callbacks. Report whether every target was reached.
pub fn forward<T: Clone + Default>(
    code: impl Iterator<Item = Option<exact_plan::bytecode::Instruction>>,
    join: impl Fn(&mut T, T) -> Option<()>,
    mut visit: impl FnMut(&mut T, &exact_plan::bytecode::Instruction) -> Option<()>,
) -> Option<bool> {
    use exact_plan::Opcode as O;
    let mut stack = Some(T::default());
    let mut joins = std::collections::BTreeMap::new();
    for op in code {
        let op = op?;
        if let Some(incoming) = joins.remove(&op.pc) {
            if let Some(stack) = &mut stack {
                join(stack, incoming)?;
            } else {
                stack = Some(incoming);
            }
        }
        let Some(current) = &mut stack else { continue };
        visit(current, &op)?;
        let branch = match op.op {
            O::JumpIfFalse | O::JumpIfNone => current.clone(),
            O::Jump | O::Map | O::Filter => stack.take()?,
            O::Return => {
                stack = None;
                continue;
            }
            _ => continue,
        };
        let target = op.args[0] as usize;
        (target > op.pc).then_some(())?;
        if let Some(incoming) = joins.get_mut(&target) {
            join(incoming, branch)?;
        } else {
            joins.insert(target, branch);
        }
    }
    Some(joins.is_empty())
}

/// Only an explicit fourth argument to a reachable share needs file support.
pub fn shares_files(plan: &Plan, ops: &[Instruction], host: &str) -> bool {
    share_argument(plan, ops.iter().copied().map(Some), 3, |op| {
        let at = ops.partition_point(|other| other.pc < op.pc);
        !crate::page::skips_command(plan, ops, at, host)
    })
}

/// The fifth argument carries HTML. A parallel key is consumed before the send.
pub fn sends_share_html(plan: &Plan) -> bool {
    plan.actions.iter().any(|row| {
        let ops = exact_plan::bytecode::instructions_of(plan.code_at(row.body));
        share_argument(plan, ops.map(Result::ok), 4, |op| op.op == Opcode::Send)
    })
}

fn share_argument(
    plan: &Plan,
    ops: impl Iterator<Item = Option<Instruction>>,
    index: usize,
    applies: impl Fn(&Instruction) -> bool,
) -> bool {
    let mut shares = false;
    // For each value on the stack, whether it is an argument that the call leaves out.
    let join = |omitted: &mut Vec<bool>, other: Vec<bool>| {
        (omitted.len() == other.len()).then_some(())?;
        omitted.iter_mut().zip(other).for_each(|(a, b)| *a &= b);
        Some(())
    };
    forward(ops, join, |omitted, op| {
        let (taken, left) = stack_effect(plan, op)?;
        let first = omitted.len().checked_sub(taken)?;
        let shares_here = op.op == Opcode::Send
            && plan.str(StrId(op.args[1] as u32)) == exact_plan::SHARE_SEND
            || op.op == Opcode::Command
                && plan.str(exact_plan::StrId(op.args[0] as u32)) == "share";
        if shares_here && omitted.get(first + index) == Some(&false) {
            shares |= applies(op);
        }
        omitted.truncate(first);
        omitted.extend(left.then_some(op.op == Opcode::None));
        Some(())
    });
    shares
}
