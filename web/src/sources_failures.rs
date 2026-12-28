//! What a page reads from a failure, and the words that its replies are refused in.
use crate::control_emission::pick;
use crate::plan::Plan;
use exact_plan::bytecode::stack::{Detail, Input, Operand, StackTypes};
use exact_plan::{ArmsId, Code, ComponentUsesId, RegionsId, TypesId};
use std::collections::{BTreeMap, BTreeSet, HashSet};

#[derive(Default)]
pub(crate) struct Failures {
    pub(super) payload: bool,
    /// Whether an expression reads the message of a failure.
    pub(crate) message: bool,
    pub(crate) head: BTreeSet<usize>,
    /// Resources that `current` reads.
    pub(crate) current: BTreeSet<usize>,
    pub(super) tail: BTreeSet<usize>,
}

// A status check observes a failure without requesting its payload.
// Initial requests and later pages have independent observers.
pub(crate) fn failures<'a>(plan: &'a Plan) -> &'a Failures {
    use exact_plan::Opcode::*;
    plan.facts.view.failures.get_or_init(|| {
        let mut readers = Failures {
            payload: plan.handles_failures() || plan.reads_local_failure(),
            ..Default::default()
        };
        let failure = |op| matches!(op, FailureResource | FailureMoreResource | FailureMutation);
        plan.each_code(&mut |body| {
            for op in exact_plan::bytecode::instructions(&plan.code_at(body)).flatten() {
                readers.payload |= failure(op.op);
                let set = match op.op {
                    FailedResource | FailureResource => &mut readers.head,
                    CurrentResource => &mut readers.current,
                    FailedMoreResource | FailureMoreResource => &mut readers.tail,
                    _ => continue,
                };
                set.insert(op.args[0] as usize);
            }
        });
        readers.message = readers.payload && reads_message(plan);
        readers
    })
}

/// Whether an expression reads `message`, the second field, of a value whose type is `Failure`.
fn reads_message(plan: &Plan) -> bool {
    let mut reads = MessageReads {
        plan,
        types: Default::default(),
        rows: Default::default(),
        found: false,
    };
    let arg = |id| plan.arg(id).expr;
    let mut codes = Vec::new();
    for node in plan.nodes.iter() {
        let handlers = node.handlers.iter().map(|id| plan.handler(id).args);
        let surface = node.surface.map(|id| plan.surface(id).args);
        let shown = (node.bindings.iter().map(|id| plan.binding(id).expr))
            .chain(handlers.flat_map(|args| args.iter()).map(arg))
            .chain(
                (surface.iter().flat_map(|args| args.iter())).map(|id| plan.surface_arg(id).expr),
            );
        codes.extend(shown.map(|code| (code, node.arm)));
    }
    for (id, call) in plan.component_uses.iter().enumerate() {
        let frame = plan.use_frame(ComponentUsesId(id as u32));
        let actions = frame.into_iter().flat_map(|frame| frame.action_args.iter());
        let curried = actions.flat_map(|id| plan.component_use_action(id).curried.iter());
        let args = call.args.iter().chain(curried);
        codes.extend(args.map(|id| (arg(id), plan.caller_arm(call))));
    }
    for row in plan.regions.iter() {
        // A key reads the item of its own row.
        codes.extend([(row.subject, row.arm), (row.key, row.arms.iter().next())]);
    }
    codes.extend(plan.derives.iter().map(|row| (row.body, row.owner)));
    codes.extend(plan.slots.iter().map(|row| (row.init, row.owner)));
    let mut placed: HashSet<_> = codes.iter().map(|(code, _)| *code).collect();
    for (code, arm) in codes {
        reads.follow(code, arm, &|_| None);
    }
    for action in plan.actions.iter() {
        placed.insert(action.body);
        reads.follow(action.body, None, &|id| {
            let param = action.params.iter().nth(id)?;
            Some(Input::Declared(plan.param(param).ty))
        });
    }
    for row in plan.resources.iter() {
        // The key and the arguments of a request for each item read that item.
        let mut each = row.each.iter().map(arg);
        let Some(list) = each.next() else { continue };
        let list = reads.follow(list, None, &|_| None);
        let item = list.and_then(|(_, items)| reads.types.element(plan, items));
        for code in each.chain(row.args.iter().map(arg)) {
            placed.insert(code);
            reads.follow(code, None, &|_| item.map(Input::Known));
        }
    }
    plan.each_code(&mut |code| {
        if !placed.contains(&code) {
            reads.follow(code, None, &|_| None);
        }
    });
    reads.found
}

struct MessageReads<'a> {
    plan: &'a Plan<'a>,
    /// All bodies share one set of types, so an item keeps the type of the list that holds it.
    types: StackTypes<0>,
    /// What each region gives its rows.
    rows: BTreeMap<RegionsId, Option<Operand>>,
    found: bool,
}

impl MessageReads<'_> {
    /// Follow the type of each value in a body and give the type of its result.
    fn follow(
        &mut self,
        code: Code,
        arm: Option<ArmsId>,
        param: &dyn Fn(usize) -> Option<Input>,
    ) -> Option<Operand> {
        use exact_plan::{Opcode as Op, TypeKind as Kind};
        let plan = self.plan;
        let body = plan.code_at(code);
        let known = |kind| Some(Input::Known((kind, Detail::Plain)));
        let mut loads = BTreeMap::new();
        let mut unread = BTreeSet::new();
        let mut may_fail = false;
        for step in exact_plan::bytecode::instructions(&body).flatten() {
            let id = step.args[0] as usize;
            let input = match step.op {
                Op::Field => {
                    if id == 1 {
                        unread.insert(step.pc);
                    }
                    continue;
                }
                Op::FailureResource | Op::FailureMoreResource | Op::FailureMutation => {
                    may_fail = true;
                    continue;
                }
                Op::LoadSlot => Some(Input::Declared(plan.slots[id].ty)),
                Op::LoadDerive => Some(Input::Declared(plan.derives[id].ty)),
                Op::LoadResource => Some(Input::Declared(plan.resources[id].ty)),
                Op::LoadParam => param(id),
                Op::LoadItem | Op::LoadBound => {
                    let row = plan.lexical_arm(arm, id).and_then(|(_, id)| self.row(id));
                    row.map(Input::Known)
                }
                Op::LoadIndex => known(Kind::Number),
                op if exact_core_eval::reads_resource(op) => known(Kind::Bool),
                _ => continue,
            };
            may_fail |= match &input {
                Some(Input::Declared(ty)) => self.holds_failure(*ty),
                Some(Input::Known((_, Detail::Typed(ty) | Detail::Bounded(ty)))) => {
                    self.holds_failure(*ty)
                }
                Some(Input::Known((_, detail))) => {
                    matches!(detail, Detail::Failure | Detail::Nested(_))
                }
                _ => true,
            };
            loads.insert(step.pc, input);
        }
        let found = &mut self.found;
        let value = self.types.trace(
            plan,
            &body,
            |step| loads.remove(&step.pc)?,
            |step, stack| {
                if unread.remove(&step.pc) {
                    *found |= match stack.last() {
                        Some((Kind::Record, Detail::Failure)) => true,
                        Some((Kind::Record, Detail::Typed(ty))) => plan.is_failure_record(*ty),
                        _ => false,
                    };
                }
            },
        );
        // The types of a body that measures a node are not known after that call. Count a field
        // there if the body can hold a failure: a larger script is better than an empty message.
        self.found |= value.is_none() && may_fail && !unread.is_empty();
        value
    }

    /// Whether a value of this type is a failure or has one inside.
    fn holds_failure(&self, ty: TypesId) -> bool {
        let (mut types, mut at) = (vec![ty], 0);
        while let Some(&ty) = types.get(at) {
            if self.plan.is_failure_record(ty) {
                return true;
            }
            let row = self.plan.type_(ty);
            for ty in (row.fields.iter().map(|id| self.plan.field(id).ty)).chain(row.elem) {
                if !types.contains(&ty) {
                    types.push(ty);
                }
            }
            at += 1;
        }
        false
    }

    fn row(&mut self, id: RegionsId) -> Option<Operand> {
        if let Some(row) = self.rows.get(&id) {
            return *row;
        }
        let region = self.plan.region(id);
        let subject = self.follow(region.subject, region.arm, &|_| None);
        let row = subject.and_then(|(_, detail)| self.types.element(self.plan, detail));
        self.rows.insert(id, row);
        row
    }
}

/// Whether the page's script gives failures a message. The resource script gives none, so a page
/// that reads one takes the transactional script.
pub(crate) fn has_messages(plan: &Plan) -> bool {
    failures(plan).message
        || !plan.mutations.is_empty()
        || !plan.resource_pages.is_empty()
        || plan.facts.replies.has_streams()
}

/// What the engine says before it names the place where an answer leaves its declared type.
/// A page that reads no failure has no use for the words, but a test does.
pub(crate) fn misfit(plan: &Plan) -> &'static str {
    let read = failures(plan).payload && has_messages(plan);
    pick(
        read || plan.facts.test_hooks,
        "the answer does not fit its type: ",
    )
}

/// The small validator names types in short. Give it the engine's words on a page that shows them,
/// or for a test.
pub(crate) fn engine_words(plan: &Plan, script: String) -> String {
    let shown = failures(plan).message
        || plan.handles_failures()
        || plan.reads_local_failure()
        || plan.facts.test_hooks;
    if !shown {
        return script;
    }
    const KIND: &str = "(value===null?'null':Array.isArray(value)?'an array':({boolean:'a bool',object:'an object',undefined:'undefined'})[typeof value]||'a '+typeof value)";
    script
        .replace(
            "'expected '+type+', got '+(value===null?'null':typeof value)",
            &format!(
                "typeof value===type?'a number out of range':'expected a '+type+', got '+{KIND}"
            ),
        )
        .replace(
            "'expected list, got '+typeof value",
            &format!("'expected an array, got '+{KIND}"),
        )
        .replace(
            "(Array.isArray(value)?'an array':value===null?'null':typeof value)",
            KIND,
        )
}
