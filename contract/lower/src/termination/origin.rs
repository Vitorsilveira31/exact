//! What a value was worked out from. Two values of one origin are equal, so a slice from
//! `start` to `start + 20` has at most 20 items wherever both offsets come from the same start.
use super::code::Instruction;
use super::values::Value;
use crate::sharing::FnvBuildHasher;
use exact_plan::{bytes::Reader, Code, Opcode, Plan, Stdlib};
use std::collections::HashMap;

#[derive(Clone, Copy, Default, PartialEq, Eq, Hash)]
pub(super) struct Origin(u32);

impl Origin {
    pub(super) const UNKNOWN: Self = Self(0);
}

#[derive(Clone, Copy, PartialEq, Eq, Hash)]
pub(super) enum Term {
    /// A value that nothing else is known to equal.
    Once,
    Number(u64),
    /// What an instruction loads by number, after this many writes.
    Read(Opcode, u32, u32),
    /// The result of an operation, which its operand and the two origins decide.
    WorkedOut((Opcode, u32), [Origin; 2]),
}

pub(super) struct Origins {
    /// The term of each origin.
    terms: Vec<Term>,
    known: HashMap<Term, Origin, FnvBuildHasher>,
    writes: u32,
}

impl Origins {
    pub(super) fn new() -> Self {
        Self {
            terms: vec![Term::Once],
            known: HashMap::with_hasher(FnvBuildHasher),
            writes: 0,
        }
    }

    fn add(&mut self, term: Term) -> Origin {
        self.terms.push(term);
        Origin(self.terms.len() as u32 - 1)
    }

    pub(super) fn of(&mut self, term: Term) -> Origin {
        if let Some(origin) = self.known.get(&term) {
            return *origin;
        }
        let origin = self.add(term);
        self.known.insert(term, origin);
        origin
    }

    /// After a write, or in another body, the same load can answer something else.
    pub(super) fn write(&mut self) {
        self.writes += 1;
    }

    pub(super) fn read(&mut self, op: Opcode, id: u32) -> Origin {
        self.of(Term::Read(op, id, self.writes))
    }

    pub(super) fn worked_out(&mut self, op: (Opcode, u32), from: [Origin; 2]) -> Origin {
        if from.contains(&Origin::UNKNOWN) {
            return Origin::UNKNOWN;
        }
        self.of(Term::WorkedOut(op, from))
    }

    /// `value` as one item of a loop.
    pub(super) fn once(&mut self, value: Value) -> Value {
        let origin = self.add(Term::Once);
        Value { origin, ..value }
    }

    /// `value` as a name holds it: each use of the name reads the same value.
    pub(super) fn bound(&mut self, value: Value) -> Value {
        match value.origin {
            Origin::UNKNOWN => self.once(value),
            _ => value,
        }
    }

    /// The `n` of an `end` worked out as `start + n`, rounded up.
    pub(super) fn width(&self, start: Origin, end: Origin) -> Option<u64> {
        let Term::WorkedOut((Opcode::Add, _), [a, b]) = self.terms[end.0 as usize] else {
            return None;
        };
        let by = match start {
            _ if a == start => b,
            _ if b == start => a,
            _ => return None,
        };
        let Term::Number(bits) = self.terms[by.0 as usize] else {
            return None;
        };
        let n = f64::from_bits(bits);
        (0.0..=f64::from(u32::MAX))
            .contains(&n)
            .then(|| n.ceil() as u64)
    }
}

/// Whether a call answers the same for the same arguments. A clock, the route and what the host
/// measures do not.
pub(super) fn repeats(f: Stdlib) -> bool {
    use Stdlib::*;
    matches!(
        f,
        Range
            | Slice
            | Concat
            | Flat
            | Includes
            | IndexOf
            | Sum
            | SortBy
            | Length
            | First
            | At
            | Min
            | Max
            | Floor
            | Round
            | Ceil
            | Sqrt
            | Cbrt
            | Exp
            | Log
            | Pow
            | Sin
            | Cos
            | Atan2
            | IsEmpty
            | ParseNumber
    )
}

/// Which derives answer the same each time a body reads them. A turn keeps the value of a settled
/// one. Any other is worked out at each reading, so what it calls and reads has to repeat.
pub(super) fn steady(plan: &Plan) -> Vec<bool> {
    let mut derives: Vec<bool> = plan.derives.iter().map(|row| !row.unsettled).collect();
    let mut functions = vec![false; plan.functions.len()];
    let mut found = derives.contains(&false);
    // A component's props can stand before those of the component that uses it.
    while found {
        found = false;
        for (i, row) in plan.functions.iter().enumerate() {
            if !functions[i] && body_repeats(plan, row.body, &functions, &derives) {
                (functions[i], found) = (true, true);
            }
        }
        for (i, row) in plan.derives.iter().enumerate() {
            if derives[i] {
                continue;
            }
            derives[i] = match plan.component_prop(i as u32) {
                Some((def, prop)) => plan.component_uses.iter().all(|u| {
                    let arg = exact_plan::ArgsId(u.args.start + prop);
                    u.def != def || body_repeats(plan, plan.arg(arg).expr, &functions, &derives)
                }),
                None => body_repeats(plan, row.body, &functions, &derives),
            };
            found |= derives[i];
        }
    }
    derives
}

fn body_repeats(plan: &Plan, code: Code, functions: &[bool], derives: &[bool]) -> bool {
    let mut body = Reader::new(plan.code(code));
    while !body.is_empty() {
        let Some(ins) = Instruction::read(&mut body) else {
            return false;
        };
        let at = ins.args[0];
        let same = match ins.op {
            Opcode::Call => Stdlib::from_wire(at as u8).is_some_and(repeats),
            Opcode::CallFn => functions[at as usize],
            Opcode::LoadDerive => derives[at as usize],
            _ => true,
        };
        if !same {
            return false;
        }
    }
    true
}
