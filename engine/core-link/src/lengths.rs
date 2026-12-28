//! Follow the strings that can reach a binding, including through state writes.
use super::{calc, StyleId};
use exact_plan::{
    bytecode::{
        stack::{Detail, Input, Operand, StackTypes},
        Instruction,
    },
    ActionsId, ArmsId, BindingsId, Code, Opcode as Op, Plan, Stdlib, StrId, TypeKind, TypesId,
};
use records::Records;
use std::collections::{BTreeMap, BTreeSet};

#[path = "record_lengths.rs"]
mod records;

#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
enum Scope {
    Binding,
    Arm(Option<ArmsId>),
    Action(usize),
}

/// The value that a body supplies: its result, what it stores in a slot, an argument that it
/// passes to an action prop, or each record that it builds, of one type if that is given.
#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
enum Output {
    Returned,
    Stored(u32),
    Passed(u32, usize),
    Built(Option<TypesId>),
}

/// A body, with the field to take from the record that it supplies.
type Body = (Code, Output, Scope, Option<StrId>);

/// What an expression takes from the value that it loads.
#[derive(Clone, Copy, PartialEq, Eq)]
pub(super) enum Reach {
    Whole,
    /// An entry of a string list.
    Entry,
    /// The field of a record.
    Field(StrId),
}

fn binding_arm(plan: &Plan, index: usize) -> Option<ArmsId> {
    plan.nodes
        .iter()
        .find(|n| n.bindings.iter().any(|b| b.0 as usize == index))?
        .arm
}

impl Scope {
    fn read(self, plan: &Plan, index: usize, step: Instruction, depth: usize) -> Option<Input> {
        let load = |op, id: u32| {
            Some(Input::Declared(match op {
                Op::LoadSlot => plan.slots.get(id as usize)?.ty,
                Op::LoadDerive => plan.derives.get(id as usize)?.ty,
                Op::LoadResource => plan.resources.get(id as usize)?.ty,
                _ => return None,
            }))
        };
        let id = step.args[0] as u32;
        match step.op {
            Op::LoadItem | Op::LoadBound => {
                let arm = match self {
                    Self::Arm(arm) => arm,
                    Self::Binding => binding_arm(plan, index),
                    Self::Action(_) => return None,
                };
                let region =
                    exact_core_plan::guard_source::<true>(plan, arm, step.args[0], step.op)?;
                if let Some(input) = Input::direct_payload(plan, region, step.op, load) {
                    return Some(input);
                }
                let remaining = depth.checked_sub(1)?;
                let mut types = StackTypes::<0>::default();
                let (_, items) = types.trace(
                    plan,
                    &plan.code_at(region.subject),
                    |s| Self::Arm(region.arm).read(plan, index, s, remaining),
                    |_, _| {},
                )?;
                // The subject's local origins belong to its own walk.
                match types.element(plan, items)? {
                    (TypeKind::Record, Detail::Typed(ty)) => Some(Input::Declared(ty)),
                    (kind @ (TypeKind::Number | TypeKind::String | TypeKind::Bool), _) => {
                        Some(Input::Known((kind, Detail::Plain)))
                    }
                    _ => None,
                }
            }
            Op::LoadIndex => Some(Input::Known((TypeKind::Number, Detail::Plain))),
            Op::LoadParam => {
                let Self::Action(i) = self else { return None };
                let param = plan.actions[i].params.iter().nth(id as usize)?;
                Some(Input::Declared(plan.param(param).ty))
            }
            op if op != Op::LoadResource && exact_core_eval::reads_resource(op) => {
                Some(Input::Known((TypeKind::Bool, Detail::Plain)))
            }
            op => load(op, id),
        }
    }
}

/// The type of what `step` loads in an expression of `arm`, for [`StackTypes::trace`].
pub fn loaded_input(plan: &Plan, arm: Option<ArmsId>, step: Instruction) -> Option<Input> {
    Scope::Arm(arm).read(plan, 0, step, exact_plan::MAX_SITE_DEPTH)
}

#[derive(Clone, Copy)]
pub(super) enum Source {
    Literal(StrId),
    /// A load. [`Op::Record`] stands for any record of a type.
    Load(Op, u32, Reach),
    /// A number as text, with its value if the source writes it.
    Digits(Option<u32>),
    Boolean,
    Invalid(StrId),
    Join(Detail, Detail),
    Template(StrId, StrId),
    Part(StrId),
    Partial(StrId, StrId, bool),
    /// A text that the plan does not write, or that cannot be followed.
    Other,
}

/// The operands of one body that can be the value it supplies.
struct Traced {
    types: StackTypes<0>,
    origins: BTreeMap<usize, Source>,
    /// The values that each read of a record's field can have.
    fields: BTreeMap<usize, Vec<Operand>>,
    results: Vec<Operand>,
    branches: bool,
    complete: bool,
}

impl Traced {
    fn new(plan: &Plan, index: usize, (body, output, scope, field): Body) -> Self {
        use Source::*;
        let mut types = StackTypes::<0>::default();
        let mut origins = BTreeMap::new();
        let mut fields = BTreeMap::new();
        let mut results = Vec::new();
        let mut branches = false;
        let code = plan.code_at(body);
        let read = |step| scope.read(plan, index, step, exact_plan::MAX_SITE_DEPTH);
        // Give a string list's element the origin of its load. Indexing, unwrapping
        // and local bindings then carry it through the ordinary operand walk.
        let mut lists = BTreeMap::new();
        for step in exact_plan::bytecode::instructions(&code).flatten() {
            if !matches!(step.op, Op::LoadSlot | Op::LoadDerive | Op::LoadParam) {
                continue;
            }
            let Some(Input::Declared(ty)) = read(step) else {
                continue;
            };
            let row = plan.type_(ty);
            if row.kind == TypeKind::List
                && row
                    .elem
                    .is_some_and(|t| plan.type_(t).kind == TypeKind::String)
            {
                let item = types.payload((TypeKind::String, Detail::Source(step.pc)));
                lists.insert(step.pc, (TypeKind::List, item));
            }
        }
        let mut records = Records::default();
        let value = types.trace(
            plan,
            &code,
            |s| {
                lists
                    .get(&s.pc)
                    .copied()
                    .map(Input::Known)
                    .or_else(|| read(s))
            },
            |step, stack| {
                records.advance(step, stack.len());
                branches |= matches!(step.op, Op::JumpIfFalse | Op::JumpIfNone);
                let id = step.args[0] as u32;
                // The value supplied from this depth of the stack, or the wanted field of it.
                let mut supply = |at: usize, origins: &mut _| match (field, stack.get(at)) {
                    (Some(name), Some(&(TypeKind::Record, Detail::Typed(ty)))) => {
                        results.extend(records.field(plan, origins, at, ty, name));
                    }
                    (None, Some(value)) => results.push(*value),
                    _ => {}
                };
                let origin = match (step.op, stack) {
                    (Op::LoadDerive | Op::LoadSlot | Op::LoadParam, _) => {
                        let entry = lists.contains_key(&step.pc);
                        Load(step.op, id, if entry { Reach::Entry } else { Reach::Whole })
                    }
                    (Op::Field, [.., (TypeKind::Record, Detail::Typed(ty))]) => {
                        if let Some(row) = plan.type_(*ty).fields.iter().nth(id as usize) {
                            let name = plan.field(row).name;
                            let found =
                                records.field(plan, &mut origins, stack.len() - 1, *ty, name);
                            fields.insert(step.pc, found);
                        }
                        return;
                    }
                    (Op::StoreSlot, [.., _]) if output == Output::Stored(id) => {
                        supply(stack.len() - 1, &mut origins);
                        return;
                    }
                    (Op::CallActionProp, _) => {
                        let first = stack.len().saturating_sub(step.args[1] as usize);
                        if let Output::Passed(prop, at) = output {
                            if prop == id {
                                supply(first + at, &mut origins);
                            }
                        }
                        return;
                    }
                    (Op::Return, [_]) if output == Output::Returned => {
                        supply(0, &mut origins);
                        return;
                    }
                    (Op::Record, _) => {
                        let ty = TypesId(id);
                        let made = records.build(plan, ty, stack);
                        if let (Output::Built(wanted), Some(name)) = (output, field) {
                            if wanted.is_none_or(|wanted| wanted == ty) {
                                let at = plan.field_index(ty, plan.str(name));
                                results.extend(at.and_then(|at| made.get(at)));
                            }
                        }
                        return;
                    }
                    (Op::Call, [.., (kind, detail)])
                        if Stdlib::from_wire(id as u8) == Some(Stdlib::ToString) =>
                    {
                        match kind {
                            TypeKind::Number => Digits(match detail {
                                Detail::Constant(n) => Some(*n),
                                _ => None,
                            }),
                            TypeKind::Bool => Boolean,
                            _ => return,
                        }
                    }
                    (Op::Concat, [.., (_, left), (_, right)]) => Join(*left, *right),
                    _ => return,
                };
                origins.insert(step.pc, origin);
            },
        );
        let complete = value.is_some();
        Self {
            types,
            origins,
            fields,
            results,
            branches,
            complete,
        }
    }

    /// Whether a guard outside can keep one of its values: a text joined on every path has one
    /// form, whatever its operands are.
    fn chooses(&self) -> bool {
        let joined = |d| matches!(source(d, &self.origins), Source::Join(..));
        self.results.iter().any(|&(_, d)| !joined(d))
    }

    /// The payload of a list or option, both sides of a choice and the values of a record's field, or
    /// `None` for one text. An absent option has a payload of no type.
    fn parts(&self, plan: &Plan, (kind, detail): Operand) -> Option<Vec<Operand>> {
        if matches!(kind, TypeKind::Option | TypeKind::List) {
            let unknown = (TypeKind::String, Detail::Plain);
            return Some(vec![self.types.element(plan, detail).unwrap_or(unknown)]);
        }
        match detail {
            Detail::Choice(i) => {
                let (a, b) = self.types.choice(i);
                Some(vec![(kind, a), (kind, b)])
            }
            Detail::Source(pc) => self.fields.get(&pc).cloned(),
            _ => None,
        }
    }
}

/// The bodies that supply a load in `scope`, and whether the plan has no other source for it.
fn suppliers(plan: &Plan, op: Op, id: u32, scope: Scope, reach: Reach) -> (Vec<Body>, bool) {
    let field = match reach {
        Reach::Field(name) => Some(name),
        _ => None,
    };
    if op == Op::Record {
        let bodies = records::built(plan, TypesId(id));
        let output = Output::Built(Some(TypesId(id)));
        let body = |(expr, scope)| (expr, output, scope, field);
        // A record can also come from an answer or a host.
        return (bodies.into_iter().map(body).collect(), false);
    }
    let mut bodies = Vec::new();
    let mut complete = true;
    let mut add = |expr: Option<Code>, output, scope| match expr {
        Some(expr) => bodies.push((expr, output, scope, field)),
        None => complete = false,
    };
    match (op, scope) {
        (Op::LoadDerive, _) => {
            if let Some((def, prop)) = plan.component_prop(id) {
                for site in plan.component_uses.iter().filter(|site| site.def == def) {
                    let arg = site.args.iter().nth(prop as usize);
                    let scope = Scope::Arm(site.arm);
                    add(arg.map(|a| plan.arg(a).expr), Output::Returned, scope);
                }
            } else {
                let row = &plan.derives[id as usize];
                add(Some(row.body), Output::Returned, Scope::Arm(row.owner));
            }
        }
        (Op::LoadSlot, _) => {
            let slot = exact_plan::SlotsId(id);
            let row = plan.slot(slot);
            add(Some(row.init), Output::Returned, Scope::Arm(row.owner));
            for (at, action) in plan.actions.iter().enumerate() {
                if action.writes.iter().any(|i| plan.write(i).slot == slot) {
                    add(Some(action.body), Output::Stored(id), Scope::Action(at));
                }
            }
            complete &= plan.router != Some(slot) && !exact_core_plan::external_slot(plan, slot);
        }
        (Op::LoadParam, Scope::Action(at)) => {
            // An action prop runs the action of each use, behind the arguments bound there.
            let mut pending = vec![(ActionsId(at as u32), id as usize)];
            let mut seen = BTreeSet::new();
            while let Some((action, at)) = pending.pop() {
                if !seen.insert((action.0, at)) {
                    continue;
                }
                for node in plan.nodes.iter() {
                    for h in node.handlers.iter().map(|h| plan.handler(h)) {
                        if h.action == action {
                            let arg = h.args.iter().nth(at).map(|a| plan.arg(a).expr);
                            add(arg, Output::Returned, Scope::Arm(node.arm));
                        }
                    }
                }
                for frame in &plan.component_use_frames {
                    let site = plan.component_use(frame.use_id);
                    for (prop, row) in (0..).zip(frame.action_args.iter()) {
                        let row = plan.component_use_action(row);
                        if row.target != action {
                            continue;
                        }
                        if let Some(arg) = row.curried.iter().nth(at) {
                            let expr = plan.arg(arg).expr;
                            add(Some(expr), Output::Returned, Scope::Arm(site.arm));
                        } else if let Some(def) = plan.def_frame(site.def) {
                            let prop = ActionsId(def.action_props.start + prop);
                            pending.push((prop, at - row.curried.len as usize));
                        }
                    }
                }
                if plan.component_action_prop(action).is_some() {
                    for (caller, row) in plan.actions.iter().enumerate() {
                        let calls = exact_plan::bytecode::instructions(&plan.code_at(row.body))
                            .flatten()
                            .any(|s| s.op == Op::CallActionProp && s.args[0] as u32 == action.0);
                        if calls {
                            let output = Output::Passed(action.0, at);
                            add(Some(row.body), output, Scope::Action(caller));
                        }
                    }
                }
                #[cfg(exact_route_results)]
                if plan
                    .route_results
                    .iter()
                    .any(|row| row.receiver == Some(action))
                {
                    for row in plan
                        .route_results
                        .iter()
                        .filter(|row| row.receiver.is_none())
                    {
                        let arg = row.args.iter().next().map(|a| plan.arg(a).expr);
                        add(arg, Output::Returned, Scope::Action(row.action.0 as usize));
                    }
                }
                // The host supplies the arguments of these actions.
                if plan.tools.iter().any(|t| t.action == action)
                    || plan.module_events.iter().any(|e| e.action == action)
                    || plan.mutations.iter().any(|m| m.then == Some(action))
                {
                    add(None, Output::Returned, scope);
                }
            }
        }
        _ => add(None, Output::Returned, scope),
    }
    (bodies, complete)
}

/// Whether a picker returns the value of `body` to the action that loads it.
fn returned(op: Op, &(_, output, scope, _): &Body) -> bool {
    op == Op::LoadParam && output == Output::Returned && matches!(scope, Scope::Action(_))
}

/// Whether a condition can keep some of the texts of a load out of the length.
fn guarded(plan: &Plan, index: usize, property: StyleId, branches: bool, op: Op, id: u32) -> bool {
    match op {
        // A line height refuses a malformed write and keeps its value (LLP 1190).
        Op::LoadSlot => {
            branches
                || property == StyleId::LineHeight
                || binding_arm(plan, index)
                    .is_some_and(|arm| !plan.is_component_region(plan.arm(arm).region))
        }
        Op::LoadDerive if plan.component_prop(id).is_none() => {
            branches
                && exact_plan::bytecode::instructions(&plan.code_at(plan.derives[id as usize].body))
                    .flatten()
                    .any(|s| matches!(s.op, Op::JumpIfFalse | Op::JumpIfNone))
        }
        _ => false,
    }
}

/// A text around at most two live numbers.
#[derive(Clone, PartialEq, Eq, PartialOrd, Ord)]
pub(super) struct Text {
    pub head: String,
    /// What stands after each number.
    pub tails: Vec<String>,
    /// The text with a mark for each piece that a guard can keep out of the length. A guard can
    /// choose between texts of one form only.
    pub form: String,
    /// It joins one of several texts to one of several others, which can exclude each other.
    pub mixed: bool,
    /// A picker returns a part of it, so a condition on the picker or the value can exclude it.
    pub returned: bool,
    /// It takes a part from a record or a list, whose other values can be the ones applied.
    pub picked: bool,
}

/// More alternatives than this stay with the readers of their parts.
const MAX_TEXTS: usize = 32;

/// Reads every text that an expression can have, if the plan writes them all.
struct Texts<'a> {
    plan: &'a Plan,
    index: usize,
    property: StyleId,
    /// Whether to read what a picker returns.
    pickers: bool,
    bodies: usize,
    active: Vec<Body>,
}

impl Texts<'_> {
    /// The texts of a body. The form in `mark` replaces theirs if a guard can choose between them,
    /// or if the body is one of several.
    fn supplied(&mut self, next: Body, mark: Option<(String, bool)>) -> Option<Vec<Text>> {
        self.bodies = self.bodies.checked_sub(1)?;
        if self.active.contains(&next) {
            return None;
        }
        let traced = Traced::new(self.plan, self.index, next);
        traced.complete.then_some(())?;
        let mark = mark.filter(|&(_, several)| several || traced.chooses());
        self.active.push(next);
        let values = traced.results.iter();
        let found: Option<Vec<_>> = values.map(|&v| self.of(&traced, next.2, v)).collect();
        self.active.pop();
        let mut texts = found?.concat();
        if let Some((form, _)) = mark {
            for text in &mut texts {
                text.form.clone_from(&form);
            }
        }
        Some(texts)
    }

    fn of(&mut self, body: &Traced, scope: Scope, value: Operand) -> Option<Vec<Text>> {
        let plan = self.plan;
        let mut texts = Vec::new();
        if value == (TypeKind::Unit, Detail::Empty) {
            return Some(texts);
        }
        if let Some(parts) = body.parts(plan, value) {
            for part in parts {
                texts.extend(self.of(body, scope, part)?);
            }
        } else {
            match source(value.1, &body.origins) {
                Source::Literal(id) => texts.push(Text {
                    head: plan.str(id).into(),
                    tails: Vec::new(),
                    form: plan.str(id).into(),
                    mixed: false,
                    returned: false,
                    picked: false,
                }),
                Source::Digits(Some(n)) => texts.push(Text {
                    head: n.to_string(),
                    tails: Vec::new(),
                    form: n.to_string(),
                    mixed: false,
                    returned: false,
                    picked: false,
                }),
                Source::Digits(None) => texts.push(Text {
                    head: String::new(),
                    tails: vec![String::new()],
                    form: "\0".into(),
                    mixed: false,
                    returned: false,
                    picked: false,
                }),
                Source::Join(left, right) => {
                    let mut side = |d| self.of(body, scope, (TypeKind::String, d));
                    let (left, right) = (side(left)?, side(right)?);
                    let several = left.len() > 1 && right.len() > 1;
                    for a in &left {
                        for b in &right {
                            let mut text = a.clone();
                            text.tails
                                .last_mut()
                                .unwrap_or(&mut text.head)
                                .push_str(&b.head);
                            text.tails.extend_from_slice(&b.tails);
                            if text.tails.len() > 2 {
                                return None;
                            }
                            text.form.push_str(&b.form);
                            text.mixed |= several || b.mixed;
                            text.returned |= b.returned;
                            text.picked |= b.picked;
                            texts.push(text);
                        }
                    }
                }
                Source::Load(op, id, reach) => {
                    let guarded = guarded(plan, self.index, self.property, body.branches, op, id);
                    let (bodies, complete) = suppliers(plan, op, id, scope, reach);
                    if !complete {
                        return None;
                    }
                    let several = bodies.len() > 1;
                    for next in bodies {
                        if returned(op, &next) {
                            // The build cannot follow every value that a picker returns.
                            let found = self.pickers.then(|| self.supplied(next, None)).flatten();
                            texts.extend(found.into_iter().flatten().map(|text| Text {
                                returned: true,
                                ..text
                            }));
                            continue;
                        }
                        let mark = guarded.then(|| (format!("\0{}.{id}", op as u8), several));
                        let picked = reach != Reach::Whole;
                        texts.extend(self.supplied(next, mark)?.into_iter().map(|text| Text {
                            picked: text.picked || picked,
                            ..text
                        }));
                    }
                }
                _ => return None,
            }
        }
        texts.sort_unstable();
        texts.dedup();
        (texts.len() <= MAX_TEXTS).then_some(texts)
    }
}

/// The texts that the plan writes for `field` in the records that a binding builds, and whether
/// each is certain. A condition can rule out one that is not. A value from elsewhere adds none.
pub fn record_texts(plan: &Plan, binding: BindingsId, field: &str) -> Vec<(String, bool)> {
    let Some(name) = plan.strings.iter().position(|s| *s == *field) else {
        return Vec::new();
    };
    let expr = plan.binding(binding).expr;
    let name = StrId(name as u32);
    let body = (expr, Output::Built(None), Scope::Binding, Some(name));
    let index = binding.0 as usize;
    let traced = Traced::new(plan, index, body);
    let mut values = traced.results.clone();
    let mut found = Vec::new();
    while let Some(value) = values.pop() {
        if let Some(parts) = traced.parts(plan, value) {
            values.extend(parts);
            continue;
        }
        let mut texts = Texts {
            plan,
            index,
            // Only a line height has a guard of its own.
            property: StyleId::Width,
            pickers: true,
            bodies: 256,
            active: vec![body],
        };
        let texts = texts.of(&traced, Scope::Binding, value);
        let whole = texts.into_iter().flatten().filter(|t| t.tails.is_empty());
        found.extend(whole.map(|t| {
            let certain = t.form == t.head && !t.mixed;
            (t.head, certain)
        }));
    }
    found
}

/// Return each whole word, template, fragment or unknown text and whether a guard can
/// keep it out of the binding. A held word can still supply a reader.
/// `link` takes the texts of a joined length and says whether it answers for them.
pub(super) fn open_results(
    plan: &Plan,
    expr: Code,
    index: usize,
    property: StyleId,
    mut link: impl FnMut(&[Text], bool) -> bool,
) -> Vec<(Source, bool)> {
    use Source::*;
    let font = property == StyleId::FontSize;
    let mut output = Vec::new();
    let first = (expr, Output::Returned, Scope::Binding, None);
    let mut bodies = vec![(first, true, false, false)];
    let mut seen = BTreeSet::new();
    while let Some((body, whole, kept, guard)) = bodies.pop() {
        let (code, supplies, scope, field) = body;
        let place = (code.offset, code.len, supplies, scope, field);
        if !seen.insert((place, whole, kept, guard)) {
            continue;
        }
        let traced = Traced::new(plan, index, body);
        let kept = kept || guard && traced.chooses() || field.is_some() && traced.branches;
        if !traced.complete {
            output.push((Other, kept));
        }
        let origins = &traced.origins;
        let mut results: Vec<_> = traced.results.iter().map(|&v| (v, whole, kept)).collect();
        // A root box applies a field that it reads at once. An action, a condition or an index can
        // leave out any other field or entry.
        let applied = body == first && !traced.branches && binding_arm(plan, index).is_none();
        let mut visited = BTreeSet::new();
        let mut joined = BTreeSet::new();
        let mut before_number = BTreeSet::new();
        while let Some((value, whole, kept)) = results.pop() {
            if value == (TypeKind::Unit, Detail::Empty) {
                continue;
            }
            let detail = value.1;
            if matches!(detail, Detail::Choice(i) if !visited.insert((i, whole, kept))) {
                continue;
            }
            if let Some(parts) = traced.parts(plan, value) {
                let field = matches!(detail, Detail::Source(_));
                let kept = kept || field && !applied;
                results.extend(parts.into_iter().map(|v| (v, whole, kept)));
                continue;
            }
            if let Detail::Source(pc) = detail {
                if !joined.insert((pc, whole, kept)) {
                    continue;
                }
            }
            match source(detail, origins) {
                Load(op, id, reach) => {
                    let guard = guarded(plan, index, property, traced.branches, op, id);
                    let kept = kept || guard && op == Op::LoadSlot;
                    let (next, complete) = suppliers(plan, op, id, scope, reach);
                    if !complete {
                        output.push((Other, kept));
                    }
                    bodies.extend(next.into_iter().map(|b| {
                        // A box applies the first value of a slot when it mounts.
                        let first = op == Op::LoadSlot && complete && b.1 == Output::Returned;
                        let sure = match reach {
                            Reach::Whole => !returned(op, &b),
                            Reach::Field(_) => first,
                            Reach::Entry => false,
                        };
                        (b, whole, kept || !sure, guard)
                    }));
                }
                Join(left, right) => {
                    if whole && property != StyleId::LineHeight {
                        let texts = |pickers| {
                            let mut texts = Texts {
                                plan,
                                index,
                                property,
                                pickers,
                                bodies: 256,
                                active: vec![body],
                            };
                            texts.of(&traced, scope, value)
                        };
                        let found = texts(true).or_else(|| texts(false));
                        if found.is_some_and(|found| link(&found, kept)) {
                            continue;
                        }
                    }
                    let from = |d| source(d, origins);
                    if let (Detail::Source(pc), Digits(_) | Boolean) = (left, from(right)) {
                        before_number.insert(pc);
                    }
                    let template = || {
                        let (Join(head, input), Literal(tail)) = (from(left), from(right)) else {
                            return None;
                        };
                        let Literal(head) = from(head) else {
                            return None;
                        };
                        calc::math_function(plan.str(head))?;
                        match from(input) {
                            _ if font && whole => Some(Template(head, tail)),
                            Digits(_) if whole => Some(Template(head, tail)),
                            Digits(_) => {
                                let another = matches!(detail, Detail::Source(pc) if before_number.contains(&pc));
                                Some(Partial(head, tail, another))
                            }
                            Boolean => Some(Invalid(head)),
                            _ => None,
                        }
                    };
                    if let Some(term) = template() {
                        output.push((term, kept));
                        continue;
                    }
                    results.extend([left, right].map(|d| ((TypeKind::String, d), false, kept)));
                }
                Literal(id) => output.push((if whole { Literal(id) } else { Part(id) }, kept)),
                Other => output.push((Other, kept)),
                _ => {}
            }
        }
    }
    output
}

fn source(detail: Detail, origins: &BTreeMap<usize, Source>) -> Source {
    match detail {
        Detail::Literal(id) => Source::Literal(id),
        Detail::Source(pc) => origins.get(&pc).copied().unwrap_or(Source::Other),
        _ => Source::Other,
    }
}
