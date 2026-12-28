//! The text `${x}px ${y}px` evaluated as its two numbers (LLP 1190 C9.2). A list whose rows
//! move each frame would otherwise write and parse both numbers for every row.
use super::{execute, Frame, Fuel, Opcode, Plan, Scope, Scratch, Stdlib, Step, StrId, Trap, Value};
use alloc::vec::Vec;
use exact_plan::bytecode;

/// The most bytes such a text takes: two numbers in their shortest decimals, and the units.
pub const MOST_BYTES: usize = 2 * 25 + "px px".len();

/// The steps of such a text, where each conversion to text keeps its number.
pub struct Pixels(Vec<Step>);

impl Pixels {
    /// `steps` are those of `code`, one for each instruction.
    pub fn new(plan: &Plan, code: &[u8], steps: &[Step]) -> Option<Self> {
        let body = bytecode::instructions(code).collect::<Result<Vec<_>, _>>();
        let body = body.ok().filter(|body| body.len() == steps.len())?;
        let is = |at: usize, op: Opcode| body[at].op == op;
        let text_of = Stdlib::ToString as u64;
        let numeral = |at: usize| is(at, Opcode::Call) && body[at].args[0] == text_of;
        let writes = |at: usize, text: &str| {
            is(at, Opcode::Str) && plan.str(StrId(body[at].args[0] as u32)) == text
        };
        let y = steps.len().checked_sub(5)?;
        let ends = numeral(y)
            && is(y + 1, Opcode::Concat)
            && writes(y + 2, "px")
            && is(y + 3, Opcode::Concat);
        let x = (0..y.checked_sub(2)?)
            .rev()
            .find(|&at| numeral(at) && writes(at + 1, "px ") && is(at + 2, Opcode::Concat));
        let x = x.filter(|_| ends)?;
        let mut steps = steps.to_vec();
        steps[x].run = keep_x;
        steps[y].run = keep_y;
        Some(Self(steps))
    }

    /// `None` when the text is not two finite lengths that a style can hold, or when its
    /// evaluation traps. The ordinary steps then give the text or the trap.
    pub fn run(
        &self,
        scratch: &mut Scratch,
        plan: &Plan,
        scope: &mut dyn Scope,
    ) -> Option<[f64; 2]> {
        let mut fuel = Fuel::default();
        let mut frame = Frame {
            stack: core::mem::take(&mut scratch.stack),
            locals: core::mem::take(&mut scratch.locals),
            ..Frame::new(&self.0, plan, scope, &mut fuel)
        };
        let y = execute(&mut frame);
        let x = frame.stack.pop();
        frame.stack.clear();
        frame.locals.clear();
        scratch.stack = frame.stack;
        scratch.locals = frame.locals;
        match (x, y) {
            (Some(Value::Number(x)), Ok(Value::Number(y))) => Some([x, y]),
            _ => None,
        }
    }
}

/// Leave the length on the stack and pass over the steps that write `skip` texts.
fn keep(f: &mut Frame<'_>, s: &Step, held: usize, skip: usize) -> Result<(), Trap> {
    let own = f.stack.get(f.stack_base..).unwrap_or_default();
    let whole = own.len() == held && f.callbacks.len() == f.callback_base;
    match f.stack.last_mut() {
        // Both signs of zero are written `0`.
        Some(Value::Number(n)) if whole && n.abs() <= f64::from(f32::MAX) => *n += 0.,
        _ => return Err(s.mismatch(Opcode::Call)),
    }
    f.next += skip;
    Ok(())
}

fn keep_x(f: &mut Frame<'_>, s: &Step) -> Result<(), Trap> {
    keep(f, s, 1, 2)
}

fn keep_y(f: &mut Frame<'_>, s: &Step) -> Result<(), Trap> {
    keep(f, s, 2, 3)
}
