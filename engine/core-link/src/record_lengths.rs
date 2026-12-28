//! Follow records through locals and branches to the places that make or load them.
use super::{Reach, Scope, Source};
use exact_plan::{
    bytecode::{
        instructions,
        stack::{Detail, Operand},
        Instruction,
    },
    ArgsRange, Code, Opcode as Op, Plan, StrId, TypeKind, TypesId,
};
use std::collections::{BTreeMap, BTreeSet};

/// The offsets of the instructions that can have made a value.
type Makers = BTreeSet<usize>;

/// The maker of a value that this walk does not follow.
const UNKNOWN: usize = usize::MAX;

/// The makers of each operand and local of one body.
#[derive(Default)]
pub(super) struct Records {
    stack: Vec<Makers>,
    locals: Vec<Makers>,
    jumps: BTreeMap<usize, (Vec<Makers>, Vec<Makers>)>,
    built: BTreeMap<usize, Vec<Operand>>,
    previous: Option<Instruction>,
    /// A callback has operands and locals of its own.
    lost: bool,
}

fn join(into: &mut Vec<Makers>, from: Vec<Makers>) {
    if into.len() < from.len() {
        into.resize(from.len(), Makers::new());
    }
    for (a, b) in into.iter_mut().zip(from) {
        a.extend(b);
    }
}

impl Records {
    /// Apply the previous instruction, which left `depth` operands for `next`.
    pub fn advance(&mut self, next: Instruction, depth: usize) {
        if let Some(step) = self.previous.replace(next) {
            let at = step.args[0] as usize;
            match step.op {
                Op::BindLocal => self.locals.extend(self.stack.pop()),
                Op::DropLocal => drop(self.locals.pop()),
                Op::LoadLocal => {
                    self.stack.extend(self.locals.get(at).cloned());
                }
                Op::Pop | Op::StoreSlot => {}
                Op::Jump | Op::JumpIfFalse | Op::JumpIfNone => {
                    if step.op == Op::JumpIfFalse {
                        self.stack.pop();
                    }
                    let (stack, locals) = self.jumps.entry(at).or_default();
                    join(stack, self.stack.clone());
                    join(locals, self.locals.clone());
                    if step.op == Op::Jump {
                        self.stack.clear();
                        self.locals.clear();
                    }
                }
                Op::Map | Op::Filter => self.lost = true,
                _ => {
                    self.stack.truncate(depth.saturating_sub(1));
                    self.stack.resize(depth, Makers::from([step.pc]));
                }
            }
        }
        if let Some((stack, locals)) = self.jumps.remove(&next.pc) {
            join(&mut self.stack, stack);
            join(&mut self.locals, locals);
        }
        self.stack.resize(depth, Makers::from([UNKNOWN]));
    }

    /// Keep the fields of the record that the current instruction makes.
    pub fn build(&mut self, plan: &Plan, ty: TypesId, stack: &[Operand]) -> &[Operand] {
        let count = plan.type_(ty).fields.len as usize;
        let fields = stack[stack.len().saturating_sub(count)..].to_vec();
        let pc = self.previous.map_or(0, |step| step.pc);
        self.built.entry(pc).or_insert(fields)
    }

    /// The values of a field of the record at `depth`. A load gets an origin of its own, and a
    /// record that cannot be followed can be any record of its type.
    pub fn field(
        &self,
        plan: &Plan,
        origins: &mut BTreeMap<usize, Source>,
        depth: usize,
        ty: TypesId,
        name: StrId,
    ) -> Vec<Operand> {
        let any = Source::Load(Op::Record, ty.0, Reach::Field(name));
        let unknown = Makers::from([UNKNOWN]);
        let makers = self.stack.get(depth).filter(|_| !self.lost);
        let mut values = Vec::new();
        for pc in makers.unwrap_or(&unknown) {
            if let Some(fields) = self.built.get(pc) {
                let at = plan.field_index(ty, plan.str(name));
                values.extend(at.and_then(|at| fields.get(at)).copied());
                continue;
            }
            let origin = match origins.get(pc) {
                Some(&Source::Load(op, id, Reach::Whole)) => {
                    Source::Load(op, id, Reach::Field(name))
                }
                _ => any,
            };
            // No instruction has this offset.
            let key = UNKNOWN - 1 - origins.len();
            origins.insert(key, origin);
            values.push((TypeKind::String, Detail::Source(key)));
        }
        values
    }
}

/// Each expression that makes a record of this type, outside a binding.
pub(super) fn built(plan: &Plan, ty: TypesId) -> Vec<(Code, Scope)> {
    let mut found = Vec::new();
    let mut add = |code: Code, scope| {
        let makes = |s: Instruction| s.op == Op::Record && s.args[0] as u32 == ty.0;
        if instructions(&plan.code_at(code)).flatten().any(makes) {
            found.push((code, scope));
        }
    };
    let codes = |args: ArgsRange| args.iter().map(|a| plan.arg(a).expr);
    for row in plan.slots.iter() {
        add(row.init, Scope::Arm(row.owner));
    }
    for row in plan.derives.iter() {
        add(row.body, Scope::Arm(row.owner));
    }
    for (at, row) in plan.actions.iter().enumerate() {
        add(row.body, Scope::Action(at));
    }
    for node in plan.nodes.iter() {
        for handler in node.handlers.iter() {
            codes(plan.handler(handler).args).for_each(|c| add(c, Scope::Arm(node.arm)));
        }
    }
    for site in &plan.component_uses {
        codes(site.args).for_each(|c| add(c, Scope::Arm(site.arm)));
    }
    for frame in &plan.component_use_frames {
        let arm = plan.component_use(frame.use_id).arm;
        for row in frame.action_args.iter() {
            let curried = plan.component_use_action(row).curried;
            codes(curried).for_each(|c| add(c, Scope::Arm(arm)));
        }
    }
    #[cfg(exact_route_results)]
    for row in &plan.route_results {
        codes(row.args).for_each(|c| add(c, Scope::Action(row.action.0 as usize)));
    }
    found
}
