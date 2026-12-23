//! Evaluate a binding only after proving that every input is fixed at build time.
use crate::{bindings::fixed_slot, plan::Plan};
use exact_core_eval::{lower, run, ResourcePart, Scope, Step, Trap};
use exact_plan::{bytecode::Instruction, ArgsId, ArmsId, Code, Opcode, SlotsId, Stdlib, Value};
use std::collections::HashSet;

pub(crate) fn evaluate(plan: &Plan, code: Code) -> Option<Value> {
    Constants {
        plan,
        slots: vec![Value::Unit; plan.slots.len()],
        derives: vec![None; plan.derives.len()],
        evaluating: HashSet::new(),
    }
    .value(code)
}

struct Constants<'a> {
    plan: &'a Plan<'a>,
    slots: Vec<Value>,
    derives: Vec<Option<Value>>,
    evaluating: HashSet<Code>,
}

/// Each build-time proof supplies only its known inputs. A read outside
/// that set traps, so the caller keeps the live expression.
#[derive(Default)]
pub(crate) struct ConstantScope<'a> {
    /// Only the proof that checks every derive body may execute it at a read.
    pub plan: Option<&'a exact_plan::Plan>,
    pub slots: &'a [Value],
    pub derives: &'a [Option<Value>],
    pub resources: &'a [Option<Value>],
    pub item: Option<(u16, Value)>,
}

impl Scope for ConstantScope<'_> {
    fn slot(&mut self, slot: SlotsId, pc: usize) -> Result<Value, Trap> {
        self.slots
            .get(slot.0 as usize)
            .cloned()
            .ok_or(Trap::Malformed { pc })
    }

    fn derive(&mut self, index: u32, pc: usize) -> Result<Value, Trap> {
        self.derives
            .get(index as usize)
            .and_then(|v| v.clone())
            .ok_or(Trap::Malformed { pc })
    }

    fn resource(&mut self, index: u32, part: ResourcePart, pc: usize) -> Result<Value, Trap> {
        match part {
            ResourcePart::Value => self
                .resources
                .get(index as usize)
                .and_then(|v| v.clone())
                .ok_or(Trap::Malformed { pc }),
            _ => Err(Trap::Malformed { pc }),
        }
    }

    fn item(&self, depth: u16, pc: usize) -> Result<Value, Trap> {
        match &self.item {
            Some((d, value)) if *d == depth => Ok(value.clone()),
            _ => Err(Trap::BadScope { pc, depth }),
        }
    }

    fn executable(&self, id: u32) -> Option<std::rc::Rc<[Step]>> {
        let plan = self.plan?;
        let body = plan.derives.get(id as usize)?.body;
        Some(lower(plan.code(body)).ok()?.into())
    }

    fn cut(&self, _region: Option<u32>) -> Option<u16> {
        Some(0)
    }
}

impl Constants<'_> {
    fn value(&mut self, code: Code) -> Option<Value> {
        if self.evaluating.len() >= 64 || !self.evaluating.insert(code) {
            return None;
        }
        let plan = self.plan;
        for instruction in exact_plan::bytecode::instructions(plan.code(code)) {
            use Opcode::*;
            let instruction = instruction.ok()?;
            let id = instruction.args[0] as usize;
            match instruction.op {
                LoadSlot if fixed_slot(plan, id as u32) => {
                    if matches!(self.slots[id], Value::Unit) {
                        self.slots[id] = self.value(plan.slots[id].init)?;
                    }
                }
                LoadDerive if plan.derives[id].owner.is_none() => {
                    if self.derives[id].is_none() {
                        self.derives[id] = Option::Some(self.value(plan.derives[id].body)?);
                    }
                }
                _ if keeps(&instruction) => {}
                _ => return Option::None,
            }
        }
        self.evaluating.remove(&code);
        let steps = lower(plan.code(code)).ok()?;
        let mut scope = ConstantScope {
            plan: Some(plan),
            slots: &self.slots,
            derives: &self.derives,
            ..Default::default()
        };
        run(&steps, plan, &mut scope).ok()
    }
}

/// Whether `code` keeps its value while the page lives. It may read the rows around `arm` and
/// what a component's callers pass, when those are fixed too.
pub(crate) fn settled(plan: &Plan, code: Code, arm: Option<ArmsId>) -> bool {
    use Opcode::{LoadBound, LoadDerive, LoadIndex, LoadItem, LoadSlot};
    let (mut seen, mut pending) = (HashSet::new(), vec![(code, arm)]);
    while let Some((code, arm)) = pending.pop() {
        if !seen.insert((code, arm)) {
            continue;
        }
        for instruction in exact_plan::bytecode::instructions(plan.code(code)) {
            let Ok(instruction) = instruction else {
                return false;
            };
            let id = instruction.args[0] as usize;
            match instruction.op {
                LoadSlot if fixed_slot(plan, id as u32) => {
                    pending.push((plan.slots[id].init, None));
                }
                LoadDerive => match plan.component_prop(id as u32) {
                    Some((def, prop)) => {
                        let uses = plan.component_uses.iter().filter(|site| site.def == def);
                        pending.extend(uses.map(|site| {
                            let arg = plan.arg(ArgsId(site.args.start + prop));
                            (arg.expr, plan.caller_arm(site))
                        }));
                    }
                    None => pending.push((plan.derives[id].body, plan.derives[id].owner)),
                },
                LoadItem | LoadIndex | LoadBound => {
                    let Some(&(_, region)) = plan.lexical_arms(arm).get(id) else {
                        return false;
                    };
                    let region = plan.region(region);
                    pending.push((region.subject, region.arm));
                }
                _ if keeps(&instruction) => {}
                _ => return false,
            }
        }
    }
    true
}

/// Whether an instruction gives the same value for the same operands.
fn keeps(instruction: &Instruction) -> bool {
    use Opcode::*;
    match instruction.op {
        Number | Bool | Str | None | Some | Unit | Field | Record | List | Add | Concat | Sub
        | Mul | Div | Rem | Neg | Eq | Ne | Lt | Le | Gt | Ge | Not | Jump | JumpIfFalse
        | JumpIfNone | Unwrap | Pop | BindLocal | DropLocal | LoadLocal | Return | Map | Filter => {
            true
        }
        Call => Stdlib::from_wire(instruction.args[0] as u8).is_some_and(pure),
        _ => false,
    }
}

fn pure(f: Stdlib) -> bool {
    use Stdlib::*;
    // The evaluator traps localized calls outside the default locale.
    exact_core_eval::calls::pure(f)
        && !matches!(f, EncodeRouteSegment | FormatDecimal | CalendarDiff)
}
