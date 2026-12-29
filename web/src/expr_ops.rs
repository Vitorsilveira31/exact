use super::*;

/// The operand stack or the local bindings. Both arms of a branch share the
/// prefix that neither has popped or overwritten, so a branch copies only the
/// slots that an arm changes.
#[derive(Default)]
struct Slots {
    values: Vec<Entry>,
    /// Each open branch, outermost first: the length of its shared prefix and
    /// the slots after it, last slot first. Those slots are the branch's input
    /// during the first arm and the first arm's result during the second.
    branches: Vec<(usize, Vec<Entry>)>,
}

impl std::ops::Deref for Slots {
    type Target = [Entry];

    fn deref(&self) -> &[Entry] {
        &self.values
    }
}

impl Slots {
    fn branch(&mut self) {
        self.branches.push((self.values.len(), Vec::new()));
    }

    /// Ends the first arm: keeps its result and restores the branch's input.
    /// Returns true when no changed slot survives the arm.
    fn switch(&mut self) -> Checked<bool> {
        let (shared, saved) = self.branches.last_mut().ok_or("missing resource branch")?;
        let mut yes = self.values.split_off(*shared);
        yes.reverse();
        self.values.extend(saved.drain(..).rev());
        *saved = yes;
        Ok(saved.is_empty())
    }

    /// Ends the second arm: the shared length and the first arm's slots after it.
    fn join(&mut self) -> Checked<(usize, Vec<Entry>)> {
        let (shared, mut yes) = self.branches.pop().ok_or("missing resource join")?;
        yes.reverse();
        Ok((shared, yes))
    }

    /// Saves the slots from `start` for every open branch that still shares
    /// them. In a second arm this extends the first arm's result, which left
    /// those slots unchanged.
    fn write_from(&mut self, start: usize) -> &mut Vec<Entry> {
        for (shared, saved) in self.branches.iter_mut().rev() {
            // No outer branch shares more slots than an inner one.
            if *shared <= start {
                break;
            }
            saved.extend(self.values[start..*shared].iter().rev().cloned());
            *shared = start;
        }
        &mut self.values
    }

    /// The slots, with the last `count` free to change.
    fn arguments(&mut self, count: usize) -> &mut Vec<Entry> {
        self.write_from(self.len().saturating_sub(count))
    }

    fn push(&mut self, value: Entry) {
        self.values.push(value);
    }

    fn pop(&mut self) -> Option<Entry> {
        self.arguments(1).pop()
    }

    fn last_mut(&mut self) -> Option<&mut Entry> {
        self.arguments(1).last_mut()
    }

    fn split_off(&mut self, at: usize) -> Vec<Entry> {
        self.write_from(at).split_off(at)
    }

    fn truncate(&mut self, at: usize) {
        self.write_from(at).truncate(at);
    }
}

/// A check at the end of an arm can initialize the result directly. When the
/// arm uses the check in a calculation, declare its name outside the choice
/// and keep both the assignment and the calculation on the selected path.
fn checked_arm(
    statements: &mut String,
    result: &mut String,
    prefix: usize,
    check: std::ops::Range<usize>,
    names: &mut String,
) {
    if prefix + statements.len() != check.end || check.start < prefix || check.is_empty() {
        return;
    }
    let start = check.start - prefix;
    let declaration = &statements[start..];
    let Some((name, value)) = declaration
        .strip_prefix("var ")
        .and_then(|s| s.strip_suffix(';'))
        .and_then(|s| s.split_once('='))
    else {
        return;
    };
    if name == result {
        *result = value.to_owned();
    } else if start == 0 {
        names.push_str(name);
        names.push(',');
        *result = format!("({name}={value},{result})");
    } else {
        return;
    }
    statements.truncate(start);
}

#[allow(clippy::too_many_arguments)]
pub(super) fn lower_ops(
    plan: &Plan,
    code: Code,
    ops: &[exact_plan::bytecode::Instruction],
    calls: &[fns::Call],
    locals: Vec<Entry>,
    scope: &Scope,
    mut errors: Option<&mut Vec<CollectedError>>,
    traps: &mut bool,
    mut navigation: Option<&mut Navigation<'_>>,
) -> Checked<Entry> {
    let mut locals = Slots {
        values: locals,
        ..Default::default()
    };
    let mut stack = Slots::default();
    let mut send_key = None;
    let mut choices: Vec<(Entry, usize, usize, usize)> = vec![];
    let mut statements = String::new();
    let mut callback_reads = std::collections::BTreeSet::new();
    let mut projected_record = false;
    struct Join {
        end: usize,
        callbacks: usize,
        check: std::ops::Range<usize>,
        test: Entry,
        value: Option<Entry>,
        statements: String,
        prefix: usize,
        used: usize,
        base: usize,
    }
    // Positions refer to the enclosing statement buffer. Each arm takes its
    // own final check at the split, before the next arm can reuse that space.
    let check = std::cell::Cell::new(0..0);
    let mut joins: Vec<Join> = vec![];
    let mut found_at = None;
    // Open callbacks remember the caller's stack and the start of their statements.
    let mut callbacks: Vec<(usize, Slots, String, usize, bool)> = vec![];
    // Deciding whether a page needs transactions can itself lower a derive
    // that calls this pure body.
    let transactional = scope.turns || scope.fn_arity == 0 && transactional(plan);
    let pop = |s: &mut Slots| s.pop().ok_or("resource expression stack".to_string());
    let action = plan.is_action_body(code);
    let format_numbers = !scope.gesture
        && ops
            .iter()
            .any(|i| i.op == Opcode::Call && i.args[0] == Stdlib::FormatNumber as u64);
    let ordered = scope.inherits_steps
        || scope.page
        || transactional
            && !scope.alternatives
            && (scope.ordered || action)
            && ops.iter().any(|i| printer::ordered_instruction(plan, i));
    let counted =
        scope.inherits_steps || scope.page || action && ops.iter().any(printer::joins_lists);
    let mut calls = if counted && !ordered { &[] } else { calls };
    let budget = counted.then_some(scope.page);
    let mut each = scope.page;
    let defer_writes = action && analysis::defer_writes(plan, code, ops, ordered, transactional);
    let straight_stores = defer_writes && !ops.iter().any(|i| fns::target(i.op));
    let mut deferred_stores: Vec<String> = Vec::new();
    // Both arms can use the same function-scoped variables. At a join reserve
    // the larger range so later assignments cannot overwrite a captured value.
    let next = std::cell::Cell::new(0usize);
    // Outside ordered actions, block locals already use l0, l1 and so on.
    let prefix = if ordered { "l" } else { "$" };
    let temporary = || {
        let id = next.get();
        next.set(id + 1);
        format!("{prefix}{id}")
    };
    let is_temporary = |name: &str| {
        name.strip_prefix('l')
            .is_some_and(|id| id.parse::<usize>().is_ok())
    };
    let assign = |name: &str, value: &Entry, out: &mut String| {
        use std::fmt::Write;
        write!(out, "var {name}={};", value.js).unwrap();
    };
    let save = |value: &mut Entry, out: &mut String| {
        let name = temporary();
        assign(&name, value, out);
        value.js = name;
    };
    let checked = |value: &mut Entry, out: &mut String| {
        let start = out.len();
        save(value, out);
        if !scope.page && scope.budget.is_none() {
            check.set(start..out.len());
        }
    };
    let prove_id_text = scope.proof_kind == Some(analysis::ProofKind::IdText)
        || ops.iter().any(|i| crate::commands::dialog_command(plan, i));
    // Keep branch, opcode and result temporaries off the stack while
    // recursively lowering the body of an uncached derive.
    let mut remaining = ops.iter().enumerate().peekable();
    while let Some((at, i)) = remaining.next() {
        scope.spend(stack.last().map_or(0, |e| e.js.len()))?;
        let mut close_branches = || -> Checked<()> {
            loop {
                if joins
                    .last()
                    .is_some_and(|j| j.end == i.pc && j.callbacks == callbacks.len())
                {
                    let join = joins.pop().unwrap();
                    next.set(next.get().max(join.used));
                    let base = join.base;
                    let test = join.test;
                    let condition = test.condition();
                    let no_check = check.take();
                    let mut no_statements = statements.split_off(join.prefix);
                    let mut yes_statements = join.statements;
                    let pure = yes_statements.is_empty() && no_statements.is_empty();
                    let staged = ordered && !pure;
                    let (local_start, prior_locals) = locals.join()?;
                    let (stack_start, prior_stack) = stack.join()?;
                    // A branch with no result and no changed outer slots owns all its
                    // temporaries. A function lets the browser compile it on first use.
                    let isolated = join.value.is_none() && base == 0 && prior_locals.is_empty();
                    if action && staged && isolated {
                        for arm in [&mut yes_statements, &mut no_statements] {
                            if arm.len() >= 16 * 1024 && !arm.contains("const $arm=") {
                                *arm = format!("const $arm=function(){{{arm}}};$arm();");
                            }
                        }
                    }
                    for (prefix, values, saved, start) in [
                        ("l", &mut locals.values[..], prior_locals, local_start),
                        ("b", &mut stack.values[..base], prior_stack, stack_start),
                    ] {
                        let name = || format!("{prefix}{}_", i.pc);
                        let arms =
                            staged.then(|| (&mut yes_statements, &mut no_statements, name()));
                        merge_entries(values, saved, start, &condition, arms, scope)?;
                    }
                    let mut emit_branch = staged || join.value.is_none();
                    match join.value {
                        Some(mut yes) => {
                            reject_if(stack.len() != base + 1, "resource branch result shape")?;
                            let mut no = pop(&mut stack)?;
                            let arms = yes_statements.len()
                                + no_statements.len()
                                + condition.printed_len();
                            scope.spend(arms + yes.js.len() + no.js.len())?;
                            let js = if staged
                                && yes.js == no.js
                                && is_temporary(&yes.js)
                                && (join.check.is_empty() || no_check.is_empty())
                            {
                                yes.js.clone()
                            } else if staged {
                                let name = temporary();
                                let mut names = String::new();
                                if condition.subject.is_none() {
                                    for (out, result, tail) in [
                                        (&mut yes_statements, &mut yes.js, join.check),
                                        (&mut no_statements, &mut no.js, no_check),
                                    ] {
                                        checked_arm(out, result, join.prefix, tail, &mut names);
                                    }
                                }
                                if yes_statements.is_empty() && no_statements.is_empty() {
                                    let value = condition.select(&yes.js, &no.js);
                                    statements.push_str(&format!("var {names}{name}={value};"));
                                    emit_branch = false;
                                } else {
                                    if !names.is_empty() {
                                        names.pop();
                                        statements.push_str(&format!("var {names};"));
                                    }
                                    assign(&name, &yes, &mut yes_statements);
                                    assign(&name, &no, &mut no_statements);
                                }
                                name
                            } else if pure {
                                condition.select(&yes.js, &no.js)
                            } else {
                                let yes = format!("{yes_statements}return {};", yes.js);
                                let no = format!("{no_statements}return {};", no.js);
                                format!("(()=>{{{}}})()", condition.branch(&yes, &no))
                            };
                            let mut result = entry(js, yes.scalar && no.scalar);
                            result.style_type = yes.join_type(&no);
                            if scope.string_choices && (yes.empty || no.empty) {
                                let empty = test.arm(yes.empty);
                                result.empty = yes.empty && no.empty
                                    || choices.iter().any(|c| c.0.arm(true) == empty)
                                    || joins.iter().any(|j| j.test.arm(false) == empty);
                            }
                            result.needs_resource_projection =
                                yes.needs_resource_projection || no.needs_resource_projection;
                            if staged {
                                result.option = yes.option || no.option;
                            }
                            result.carried = yes.carried && no.carried;
                            result.forwards = yes.forwards && no.forwards;
                            if pure {
                                let fold = scope.finite_items || scope.string_choices;
                                if let (true, Some(Value::Bool(taken))) = (fold, test.value) {
                                    stack.push(if taken { yes } else { no });
                                } else {
                                    let choice = match test.negates {
                                        Some(positive) => (*positive, no, yes),
                                        None => (condition, yes, no),
                                    };
                                    let bounded = scope.credential_alternatives.is_some();
                                    stack.push(alternatives::choice(result, choice, bounded));
                                }
                                continue;
                            }
                            stack.push(result);
                        }
                        None if stack.len() == base => (),
                        None => return Err("resource statement branch leaves a value".into()),
                    }
                    if emit_branch {
                        statements.push_str(&condition.branch(&yes_statements, &no_statements));
                    }
                } else if callbacks.last().is_some_and(|c| c.0 == i.pc) {
                    check.take(); // A callback owns its own checks.
                    let (_, caller, call, start, filter) = callbacks.pop().unwrap();
                    let body = pop(&mut stack)?;
                    let at = locals.len() - 2;
                    reject_if(!stack.is_empty(), "callback result")?;
                    let item = &locals[at];
                    let style_type = if filter { item } else { &body }.style_type;
                    let empty = item.empty || filter && body.value == Some(Value::Bool(false));
                    locals.truncate(at);
                    stack = caller;
                    let result = if !scope.page
                        && statements.len() == start
                        && !(ordered && call.starts_with("$range("))
                    {
                        format!("{call}(a{at},a{})=>{})", at + 1, body.js)
                    } else {
                        let effects = statements.split_off(start);
                        let callback =
                            format!("(a{at},a{})=>{{{effects}return {};}}", at + 1, body.js);
                        let call = format!("{call}{callback})");
                        // An effectful callback runs once even if its result is discarded.
                        let result = format!("callback{}", i.pc);
                        statements.push_str(&format!("var {result}={call};"));
                        result
                    };
                    stack.push(Entry {
                        style_type,
                        empty,
                        ..entry(result, false)
                    });
                } else {
                    return Ok(());
                }
            }
        };
        close_branches()?;
        if let Some(shared) = fns::Call::at(plan, &mut calls, i.pc) {
            if let Some((mut value, refuses)) =
                shared.print(plan, &locals, ordered, counted, &mut each, traps)?
            {
                if refuses {
                    save(&mut value, &mut statements);
                }
                stack.push(value);
                while remaining.next_if(|(_, i)| i.pc < shared.end).is_some() {}
                continue;
            }
        }
        let id = i.args[0] as u32;
        let state = || {
            slots(plan)
                .binary_search(&id)
                .map_err(|_| crate::bindings::missing::why(plan, id, code))
        };
        let unlowered = || format!("resource {:?} lowering", i.op);
        let frame = scope.frame(i.args[0]);
        let is_option = |ty| plan.type_(ty).kind == TypeKind::Option;
        let next = (|| -> Checked<Option<Entry>> {
            let length =
                crate::derive::length_input(plan, &ops[at..], callbacks.last().map(|c| c.0));
            Ok(match i.op {
                Opcode::Str => {
                    let text = plan.str(exact_plan::StrId(id));
                    known(Value::str(text)).map(|mut value| {
                        if let Some(test) = scope.credential_alternatives {
                            value.credential.literal = test(text);
                        }
                        value
                    })
                }
                Opcode::Number => known(Value::Number(i.number)),
                Opcode::Bool => known(Value::Bool(id != 0)),
                Opcode::Unit => Some(entry("undefined".into(), true)),
                Opcode::BindLocal => {
                    let mut value = pop(&mut stack)?;
                    if !scope.alternatives
                        && value.value.is_none()
                        && !value.simple_read()
                        && reused(&ops[at + 1..], locals.len())
                    {
                        if ordered {
                            save(&mut value, &mut statements);
                        } else {
                            let name = format!("l{}", locals.len());
                            value.binding = Some((value.js, statements.len()));
                            value.js = name;
                        }
                    }
                    locals.push(value);
                    None
                }
                Opcode::DropLocal => {
                    let local = locals.pop().ok_or("resource local")?;
                    if let Some((argument, start)) = local.binding {
                        if let Some(body) = stack.last_mut() {
                            body.js = format!("(({})=>{})({argument})", local.js, body.js);
                        } else {
                            let body = statements.split_off(start);
                            statements
                                .push_str(&format!("{{const {}={argument};{body}}}", local.js));
                        }
                    }
                    None
                }
                Opcode::LoadLocal => {
                    let mut value = locals.get(id as usize).ok_or("resource local")?.clone();
                    value.binding = None; // Only the declaring scope owns the initializer.
                    if scope.root_background && !value.option {
                        if let Some(slot) = value.slot {
                            value.value = crate::option_color::payload(plan, slot).map(Value::str);
                        }
                    }
                    Some(value)
                }
                Opcode::JumpIfFalse | Opcode::JumpIfNone => {
                    let (test, base) = if i.op == Opcode::JumpIfNone {
                        let top = stack.last_mut().ok_or("option match")?;
                        let test = printer::option_test(top, choices.len(), scope, *traps);
                        (test, stack.len() - 1)
                    } else {
                        (pop(&mut stack)?, stack.len())
                    };
                    locals.branch();
                    stack.branch();
                    choices.push((test, statements.len(), base, next.get()));
                    None
                }
                Opcode::Unwrap => {
                    let mut value = pop(&mut stack)?;
                    if scope.string_choices {
                        finite_eval::unfold(plan, &mut value, scope, traps)?;
                    }
                    value.option = false;
                    value.option_tag = None;
                    value.value = match (scope.string_choices, value.value) {
                        (true, Some(Value::Option(Some(payload)))) => {
                            Some(payload.as_ref().clone())
                        }
                        _ => None,
                    };
                    if ordered
                        && !at
                            .checked_sub(1)
                            .is_some_and(|prior| ops[prior].op == Opcode::JumpIfNone)
                    {
                        save(&mut value, &mut statements);
                        statements.push_str(&format!(
                            "if({}===null)throw Error('UnwrapNone');",
                            value.js
                        ));
                    }
                    Some(value)
                }
                Opcode::Pop => pop(&mut stack).map(|_| None)?,
                Opcode::Jump => {
                    let (condition, prefix, base, start) =
                        choices.pop().ok_or("resource branch")?;
                    let yes = match stack.len().checked_sub(base) {
                        Some(0) => None,
                        Some(1) => Some(pop(&mut stack)?),
                        _ => return Err("resource branch stack shape".into()),
                    };
                    let yes_statements = statements.split_off(prefix);
                    let clean_locals = locals.switch()?;
                    let clean_stack = stack.switch()?;
                    let used = next.get();
                    // Merging surviving slots compares their printed expressions.
                    // Distinct values there need distinct names.
                    if ordered && clean_locals && clean_stack {
                        next.set(start);
                    }
                    joins.push(Join {
                        check: check.take(),
                        end: id as usize,
                        used,
                        callbacks: callbacks.len(),
                        test: condition,
                        value: yes,
                        statements: yes_statements,
                        prefix,
                        base,
                    });
                    None
                }
                Opcode::Map | Opcode::Filter => {
                    let source = pop(&mut stack)?;
                    if let Some(slot) = printer::selection_slot(
                        plan,
                        code,
                        &ops[at..],
                        locals.len(),
                        callbacks.last().map(|c| c.0),
                    ) {
                        let selected = printer::load_slot(plan, scope, code, slot, false)?;
                        let mut count = printer::membership_count(&source.js, &selected.js, budget);
                        if counted {
                            *traps = true;
                            save(&mut count, &mut statements);
                        }
                        remaining.nth(2);
                        // When another branch supplies a list, leave the shared
                        // length read in place. It only needs this one property.
                        if joins.last().is_some_and(|join| join.end == id as usize) {
                            return Ok(Some(entry(format!("({{length:{}}})", count.js), false)));
                        }
                        remaining.next();
                        return Ok(Some(count));
                    }
                    let list = source.js;
                    // A materialized range must keep its original evaluation point.
                    if plan.facts.development {
                        Helper::ListSteps.require(plan);
                    }
                    let call = if counted || plan.facts.development {
                        each = true;
                        format!("$each({list},{},", i.op == Opcode::Filter)
                    } else if i.op == Opcode::Filter {
                        // A join can supply a different list to the same first().
                        let end = id as usize;
                        if !joins.last().is_some_and(|j| j.end == end)
                            && !callbacks.last().is_some_and(|c| c.0 == end)
                            && printer::find_first(plan, &ops[at + 1..], end)
                        {
                            found_at = Some(end);
                            format!("{list}.find(")
                        } else {
                            format!("{list}.filter(")
                        }
                    } else if let Some(count) = ops[..at]
                        .last()
                        .filter(|op| op.op == Opcode::Call && op.args[0] == Stdlib::Range as u64)
                        .and_then(|_| list.strip_prefix("$range(")?.strip_suffix(')'))
                    {
                        let helpers = &plan.facts.expr_helpers;
                        helpers.set(helpers.get().with_mapped_range());
                        format!("$range({count},")
                    } else {
                        format!("{list}.map(")
                    };
                    let at = locals.len();
                    locals.push(Entry {
                        style_type: source.style_type,
                        empty: source.empty,
                        ..entry(format!("a{at}"), false)
                    });
                    locals.push(Entry {
                        style_type: Some(StyleType::Number),
                        ..entry(format!("a{}", at + 1), true)
                    });
                    callbacks.push((
                        id as usize,
                        std::mem::take(&mut stack),
                        call,
                        statements.len(),
                        i.op == Opcode::Filter,
                    ));
                    None
                }
                Opcode::LoadSlot if plan.router.is_some_and(|r| r.0 == id) => {
                    Some(entry("nav".into(), false))
                }
                Opcode::LoadSlot => {
                    Some(printer::load_slot(plan, scope, code, id, format_numbers)?)
                }
                Opcode::LoadDerive
                    if scope.visit.is_some() && plan.derives[id as usize].owner.is_some() =>
                {
                    let read = format!("visitDerives[{id}]([,{}])", scope.visit.unwrap());
                    Some(Entry {
                        option: is_option(plan.derives[id as usize].ty),
                        ..entry(read, false)
                    })
                }
                Opcode::LoadDerive
                    if scope
                        .component_def
                        .is_some_and(|(_, start, len, _)| id >= start && id < start + len) =>
                {
                    let (_, start, _, _) = scope.component_def.unwrap();
                    let prop_idx = id - start;
                    let ty = plan.derives[id as usize].ty;
                    Some(Entry {
                        option: is_option(ty),
                        ..entry(format!("$p[{prop_idx}]"), false)
                    })
                }
                _ if length.is_some() => length.map(|js| entry(js, false)),
                Opcode::LoadDerive
                    if plan.facts.derive_cache.get()
                        && !scope.alternatives
                        && scope.component_def.is_none()
                        && !capture_thunk(plan, &plan.derives[id as usize]) =>
                {
                    let d = &plan.derives[id as usize];
                    let option = is_option(d.ty);
                    let mut read = crate::derive::call(plan, id, scope)?;
                    // A callback changes its arguments but keeps the enclosing
                    // row. Read lazily so an empty list or skipped branch cannot
                    // refuse. Development charges each read of a row's list steps.
                    if scope.pending_derives.is_some()
                        && !callbacks.is_empty()
                        && (d.owner.is_none() || !plan.facts.development)
                        && !option
                    {
                        let name = format!("$d{id}");
                        read = format!("({name}??={read})");
                        callback_reads.insert(name);
                    } else if let Some(reads) = &scope.range_reads {
                        if d.owner.is_none() && !option {
                            reads.borrow_mut().insert(id);
                            read = format!("($d{id}??={read})");
                        }
                    }
                    Some(Entry {
                        option,
                        ..entry(read, false)
                    })
                }
                Opcode::LoadDerive => {
                    let option = is_option(plan.derives[id as usize].ty);
                    finite_eval::lazy_derive_entry(plan, id, scope, traps, option)?
                }
                Opcode::None => Some(Entry {
                    option: true,
                    option_tag: Some(false),
                    value: (scope.finite_items
                        || scope.optional_style
                        || scope.authored_data.enabled())
                    .then_some(Value::NONE),
                    ..entry("null".into(), false)
                }),
                Opcode::Some => {
                    let mut value = pop(&mut stack)?;
                    if value.option {
                        return Err("nested option needs a record around its inner option".into());
                    }
                    if scope.page && !value.scalar {
                        value.js = format!("pageValue({},1)", value.js);
                        save(&mut value, &mut statements);
                    }
                    Some(Entry {
                        option: true,
                        option_tag: Some(true),
                        value: (scope.finite_items
                            || scope.string_choices
                            || scope.authored_data.enabled())
                        .then(|| value.value.map(Value::some))
                        .flatten(),
                        ..value
                    })
                }
                Opcode::List | Opcode::Record => {
                    let n = match i.op {
                        Opcode::List => id as usize,
                        _ => plan.type_(TypesId(id)).fields.len as usize,
                    };
                    let values = stack.split_off(stack.len().checked_sub(n).ok_or("list items")?);
                    if i.op == Opcode::Record
                        && n > 1
                        && scope.authored_data.live()
                        && ops.get(at + 1).is_some_and(|i| i.op == Opcode::Field)
                    {
                        let field = dataset::project_record(values, ops.get(at + 1))?;
                        projected_record = true;
                        return Ok(Some(field));
                    }
                    let items: Vec<_> = values.iter().map(|v| v.js.as_str()).collect();
                    let mut list = entry(format!("[{}]", items.join(",")), false);
                    list.style_type = values.iter().find_map(|v| v.style_type);
                    list.empty = i.op == Opcode::List && n == 0;
                    list.picture = values.iter().find_map(|v| {
                        let text = v.value.as_ref()?.as_str()?;
                        text.starts_with('#').then(|| text.to_owned())
                    });
                    if scope.page && n > 0 {
                        list.js = format!("pageValue({})", list.js);
                        save(&mut list, &mut statements);
                    } else if ordered
                        && i.op == Opcode::List
                        && values.len() > 1
                        && !printer::bounded_list(&values)
                    {
                        printer::check_list(plan, &mut list);
                        save(&mut list, &mut statements);
                    }
                    if scope.string_choices
                        || scope.credential_alternatives.is_some()
                        || (scope.finite_items
                            || matches!(scope.authored_data, dataset::Scope::NativeView))
                            && i.op == Opcode::List
                    {
                        list.value = values
                            .into_iter()
                            .map(|v| v.value)
                            .collect::<Option<Vec<_>>>()
                            .map(if i.op == Opcode::List {
                                Value::list
                            } else {
                                Value::record
                            });
                    }
                    Some(list)
                }
                Opcode::PendingMutation => Some(entry(format!("mutations[{id}].pending"), true)),
                Opcode::PendingKey => {
                    let key = stack.pop().ok_or("pending key")?.js;
                    Some(entry(
                        format!("sendKeys(mutations[{id}]).includes({key})"),
                        true,
                    ))
                }
                Opcode::SendKey => {
                    send_key = Some(stack.pop().ok_or("send key")?.js);
                    None
                }
                Opcode::FailedMutation => {
                    Some(entry(format!("(mutations[{id}].failure!==null)"), true))
                }
                Opcode::FailureMutation => Some(printer::unprojected_payload(format!(
                    "mutations[{id}].failure"
                ))),
                Opcode::Send => {
                    let id = if plan.mutation_status(id as usize).is_some() {
                        format!("mutationInstance({id},k)")
                    } else {
                        id.to_string()
                    };
                    let n = stack
                        .len()
                        .checked_sub(i.args[2] as usize)
                        .ok_or("send arguments")?;
                    let args = stack.split_off(n);
                    let picture = args.get(3).and_then(|files| files.picture.clone());
                    let args: Vec<_> = args.into_iter().map(|a| a.js).collect();
                    let key: Option<String> = send_key.take();
                    let keyed = key.as_ref().map_or(String::new(), |key| format!(",{key}"));
                    let name = plan.str(exact_plan::StrId(i.args[1] as u32));
                    if exact_plan_analysis::page::skips_command(plan, ops, at, "web") {
                        // The branch that sends this `share` never runs on the web.
                    } else if plan.facts.modules.uses_module_request(plan, name) {
                        let call = plan
                            .facts
                            .modules
                            .call(plan, name, &args)?
                            .ok_or("missing module")?;
                        let key = match key {
                            Some(key) => key + ",",
                            None => pick(plan.has_send_keys(), "undefined,").into(),
                        };
                        statements.push_str(&format!("moduleSend({key}{id},{call});"));
                    } else if crate::text_ranges::sent(plan, i) {
                        let args = args.join(",");
                        statements
                            .push_str(&format!("send({id},{},[{args}]{keyed});", quote(name)));
                    } else if crate::outbound::sent(plan, i) {
                        if let Some(picture) = picture {
                            return Err(crate::outbound::picture_refusal(&picture));
                        }
                        let data = crate::outbound::data(plan, &args)?;
                        // A test can read each argument that the app sent, also one that the
                        // page leaves out.
                        let data = if plan.facts.test_hooks {
                            args.join(",")
                        } else {
                            data
                        };
                        statements
                            .push_str(&format!("send({id},{},[{data}]{keyed});", quote(name)));
                    } else if plan.facts.app_module.has_source(name) {
                        let args = crate::app_data::esm::source_arguments(plan, name, &args)?;
                        statements
                            .push_str(&format!("send({id},{},[{args}]{keyed});", quote(name)));
                    } else {
                        let source = crate::resource::sources::fetch_index(plan, name)
                            .ok_or("mutation needs a declared source")?;
                        let args = args.join(",");
                        statements.push_str(&format!("send({id},{source},[{args}]{keyed});"));
                    }
                    None
                }
                // Root state precedes the resource array. The keyboard is already known.
                Opcode::LoadResource
                    if scope.initializing
                        && plan.str(plan.resources[id as usize].name)
                            == exact_plan::page::KEYBOARD =>
                {
                    Some(entry(format!("[{}]", crate::shortcuts::KEYBOARD), false))
                }
                Opcode::LoadResource => Some(printer::resource_value(plan, id)),
                Opcode::PendingResource => Some(entry(format!("resources[{id}].pending"), true)),
                Opcode::FailedResource => Some(entry(format!("resources[{id}].failed"), true)),
                Opcode::FailureResource => Some(printer::resource_failure(format!(
                    "resources[{id}].failure"
                ))),
                Opcode::LoadItem => {
                    let js = scope.row_item(plan, i.args[0]).ok_or_else(unlowered)?;
                    let scalar = crate::derive::scalar_page_item(plan, scope, i.args[0]);
                    let item = entry(js, scalar || scope.fixed_fields && id == 0);
                    Some(if scope.finite_items {
                        alternatives::item_alternatives(plan, scope, i.args[0], item)?
                    } else {
                        item
                    })
                }
                Opcode::LoadIndex => Some(entry(
                    scope.index(plan, i.args[0]).ok_or_else(unlowered)?,
                    true,
                )),
                Opcode::LoadParam => Some(Entry {
                    carried: navigation.as_ref().is_some_and(|nav| nav.carried == id),
                    id_text: prove_id_text
                        .then(|| {
                            let arg = scope.command_args?.iter().nth(id as usize)?;
                            plan.with_dialog_arguments(|proof| {
                                id_text(proof, plan.arg(arg).expr, scope)
                            })
                            .map(Box::new)
                        })
                        .flatten(),
                    ..entry(format!("p{id}"), false)
                }),
                Opcode::LoadBound if id == 0 && frame.is_none() && !plan.mutations.is_empty() => {
                    Some(printer::unprojected_payload("v".into()))
                }
                Opcode::LoadBound => {
                    scope.record_outer_item_read(plan, i.args[0]);
                    let (name, _, failure, _) =
                        frame.filter(|f| f.0.is_some()).ok_or_else(unlowered)?;
                    let js = if (scope.flat || scope.shift > 0 || id > 0)
                        && scope.uses_route_frames(plan)
                    {
                        format!("items[{}]", scope.frame_offset(plan, i.args[0]))
                    } else {
                        name.clone().unwrap()
                    };
                    Some(Entry {
                        failure: *failure,
                        needs_resource_projection: *failure,
                        ..entry(js, false)
                    })
                }
                Opcode::Eq | Opcode::Ne => {
                    let (b, a) = (pop(&mut stack)?, pop(&mut stack)?);
                    let scalar = plan.mutations.is_empty() && (a.scalar || b.scalar);
                    if !scalar {
                        Helper::Equal.require(plan);
                    }
                    let args = [a, b];
                    Some(Entry {
                        scalar_text: true,
                        bool_val: true,
                        condition_key: scope.string_choices.then(|| {
                            let condition_args = args.each_ref().map(Entry::condition_identity);
                            primitive(i.op, &condition_args, scalar)
                        }),
                        ..entry(primitive(i.op, &args, scalar), true)
                    })
                }
                Opcode::CountScalars => {
                    let arg = pop(&mut stack)?;
                    if let Some(text) = arg.value.as_ref().and_then(Value::as_str) {
                        known(Value::Number(exact_core_eval::strings::scalar_length(text)))
                    } else {
                        Helper::CountScalars.require(plan);
                        let mut count = entry(primitive(i.op, &[arg], true), true);
                        count.scalar_text = true;
                        Some(count)
                    }
                }
                op if let Some(n) = primitive_arity(op) => {
                    let mut args = stack.split_off(stack.len().checked_sub(n).ok_or("operands")?);
                    let mut value = if op == Opcode::Concat {
                        let folded = if scope.string_choices {
                            for arg in &mut args {
                                finite_eval::unfold(plan, arg, scope, traps)?;
                            }
                            finite_eval::concat_choices(&args[0], &args[1], scope)?
                        } else {
                            fold_concat(&args)
                        };
                        folded.unwrap_or_else(|| {
                            let mut value = entry(primitive(op, &args, true), true);
                            if prove_id_text && !scope.string_choices {
                                let right = args[1].id_text();
                                value.id_text =
                                    Some(Box::new(IdText::concat(args[0].id_text(), right)));
                            }
                            value
                        })
                    } else if scope.string_choices && op == Opcode::Not {
                        match &args[0].negates {
                            Some(positive) => Entry {
                                condition_key: positive.key.clone(),
                                ..entry(positive.js.clone(), true)
                            },
                            None => Entry {
                                negates: Some(Box::new(args[0].condition())),
                                ..entry(primitive(i.op, &args, true), true)
                            },
                        }
                    } else {
                        entry(primitive(op, &args, true), true)
                    };
                    if op == Opcode::Concat {
                        value.text_bound = args[0]
                            .text_bound
                            .zip(args[1].text_bound)
                            .and_then(|(a, b)| a.checked_add(b));
                        if scope.numeric_style.is_some() {
                            value.template = finite_eval::Template::join(&args[0], &args[1]);
                        }
                        if scope.credential_alternatives.is_some() {
                            value = alternatives::attach(
                                value,
                                alternatives::concat(&args[0], &args[1]),
                            );
                        }
                        if ordered
                            && value
                                .text_bound
                                .is_none_or(|b| b > exact_plan::strings::MAX_STRING)
                        {
                            Helper::CheckedConcat.require(plan);
                            *traps = true;
                            value.value = None;
                            value.js = checked_concat(&args[0].js, &args[1].js);
                            // An immediate store evaluates its input once, at this point in the turn.
                            if !ops
                                .get(at + 1)
                                .is_some_and(|next| next.op == Opcode::StoreSlot)
                            {
                                checked(&mut value, &mut statements);
                            }
                        }
                    } else if matches!(
                        op,
                        Opcode::Lt | Opcode::Le | Opcode::Gt | Opcode::Ge | Opcode::Not
                    ) {
                        value.scalar_text = true;
                        value.bool_val = true;
                    } else {
                        value.scalar_text = args.iter().all(|a| a.scalar_text);
                        if ordered && matches!(op, Opcode::Div | Opcode::Rem) {
                            checked(&mut value, &mut statements);
                        }
                    }
                    Some(value)
                }
                Opcode::Field if std::mem::take(&mut projected_record) => None,
                Opcode::Field => {
                    let record = pop(&mut stack)?;
                    if record.failure && id == 1 && !crate::resource::sources::has_messages(plan) {
                        return Err("the page has no message for this failure".into());
                    }
                    let known = (record.value.is_some() || scope.credential_alternatives.is_some())
                        .then(|| alternatives::field(&record, id as usize));
                    let printed = record.project(plan, id);
                    Some(match known {
                        Some(value) => alternatives::attach(printed, value),
                        None => printed,
                    })
                }
                Opcode::CallFn => {
                    let row = plan.functions.get(id as usize).ok_or("function index")?;
                    let at = (stack.len().checked_sub(usize::from(row.arity)))
                        .ok_or("call_fn arguments")?;
                    let scalar_text = stack[at..].iter().all(|a| a.scalar_text);
                    let args = stack.write_from(at).drain(at..).map(|arg| arg.js).collect();
                    let form = arithmetic_fn(plan, row)?;
                    let mut value = entry(arithmetic_call(&form, args), true);
                    value.scalar_text = scalar_text;
                    if ordered {
                        checked(&mut value, &mut statements);
                    }
                    Some(value)
                }
                Opcode::Call if found_at == Some(i.pc) => {
                    let value = pop(&mut stack)?;
                    Some(Entry {
                        option: true,
                        style_type: value.selected_type(),
                        ..entry(format!("({}??null)", value.js), false)
                    })
                }
                Opcode::Call if id == Stdlib::RangeFrame as u32 => {
                    let end = pop(&mut stack)?.js;
                    let start = pop(&mut stack)?.js;
                    let target = pop(&mut stack)?.js;
                    Some(entry(
                        format!("rangeFrame({target},{start},{end},typeof k==='undefined'?null:k)"),
                        false,
                    ))
                }
                Opcode::Call if id == Stdlib::ScrollMetrics as u32 => {
                    let target = pop(&mut stack)?.js;
                    let js = format!("scrollMetrics({target},typeof k==='undefined'?null:k)");
                    let option = true;
                    Some(Entry {
                        option,
                        ..entry(js, false)
                    })
                }
                Opcode::Call if id == Stdlib::LangOf as u32 => {
                    let page = pop(&mut stack)?.js;
                    let target = pop(&mut stack)?.js;
                    let js = format!("langOf({target},typeof k==='undefined'?null:k,{page})");
                    Some(entry(js, false))
                }
                Opcode::Call if id == Stdlib::Frame as u32 || id == Stdlib::Measure as u32 => {
                    let target = pop(&mut stack)?;
                    let measure = id == Stdlib::Measure as u32;
                    Some(entry(
                        format!(
                            "elementGeometry({},typeof k==='undefined'?null:k,{measure})",
                            target.js
                        ),
                        false,
                    ))
                }
                Opcode::Call if scope.numeric_style.is_some() && id == Stdlib::ToString as u32 => {
                    let arg = pop(&mut stack)?;
                    Some(finite_eval::Template::slot(arg))
                }
                Opcode::Call if scope.timer_clock && id == Stdlib::PerformanceNow as u32 => {
                    Some(entry("$clockAt".into(), true))
                }
                Opcode::Call
                    if id == Stdlib::PerformanceNow as u32
                        && crate::admission::clock::action_clock(plan) =>
                {
                    Some(entry("actionElapsed()".into(), true))
                }
                Opcode::Call => {
                    let function =
                        Stdlib::from_wire(id as u8).ok_or("resource standard function")?;
                    let mut forwards = false;
                    if let Some(nav) = navigation.as_mut() {
                        if matches!(
                            function,
                            Stdlib::Go
                                | Stdlib::Push
                                | Stdlib::Replace
                                | Stdlib::Open
                                | Stdlib::Reset
                        ) {
                            if let Some(address) = stack.last() {
                                hint_values(address, nav.hints);
                                forwards = address.carried
                                    && matches!(function, Stdlib::Go | Stdlib::Push);
                            }
                        }
                    }
                    let known = scope
                        .credential_alternatives
                        .is_some()
                        .then(|| alternatives::call(plan, id, &stack))
                        .flatten();
                    let list = stack.iter().nth_back(1);
                    let among = list
                        .filter(|_| function == Stdlib::At)
                        .and_then(|list| list.value.clone());
                    let short_encode = id == Stdlib::EncodeRouteSegment as u32
                        && stack.last().is_some_and(|a| a.number_text || a.bool_text);
                    let mut printed = Entry {
                        forwards,
                        among,
                        ..call(
                            plan,
                            stack.arguments(function.arity()),
                            function,
                            traps,
                            ordered,
                            budget,
                            known.as_ref(),
                        )?
                    };
                    // An immediate mapping checks the range and produces the
                    // final list at this same point, even for a discarded result.
                    let mapped = !counted
                        && id == Stdlib::Range as u32
                        && ops.get(at + 1).is_some_and(|next| next.op == Opcode::Map);
                    if ordered
                        && !mapped
                        && !short_encode
                        && printer::can_refuse(plan, i)
                        && printed.value.is_none()
                    {
                        checked(&mut printed, &mut statements);
                    }
                    Some(if let Some(known) = known {
                        alternatives::attach(printed, known)
                    } else {
                        printed
                    })
                }
                Opcode::MoreResource | Opcode::RetryResource => {
                    let demand = choose(i.op == Opcode::MoreResource, "more", "retry");
                    statements.push_str(&format!("pageDemand({id},'{demand}');"));
                    None
                }
                Opcode::Refresh => {
                    let effect = match (
                        transactional,
                        scope.guarded_resource
                            || guarded(plan, None)
                            || crate::mutation::can_cycle_gates(plan),
                    ) {
                        (true, _) => format!("forced.add({id});"),
                        _ if !statements.is_empty() => {
                            return Err("resource action has several effects".into());
                        }
                        (false, true) => format!("refresh({id},true);"),
                        (false, false) => format!("ask({id},true);"),
                    };
                    statements.push_str(&effect);
                    None
                }
                Opcode::StoreSlot if plan.router.is_some_and(|r| r.0 == id) => {
                    let mut value = pop(&mut stack)?;
                    if let Some(nav) = navigation.as_mut() {
                        nav.forwards = Some(
                            nav.forwards.is_none()
                                && value.forwards
                                && callbacks.is_empty()
                                && choices.is_empty()
                                && joins.is_empty(),
                        );
                    }
                    if defer_writes {
                        save(&mut value, &mut statements);
                        let store = format!("nav={};", value.js);
                        if straight_stores {
                            deferred_stores.push(store);
                        } else {
                            statements.push_str(&format!("$stores.push(()=>nav={});", value.js));
                        }
                    } else {
                        statements.push_str(&format!("nav={};", value.js));
                    }
                    None
                }
                Opcode::StoreSlot => {
                    let slot = &plan.slots[id as usize];
                    let mut value = pop(&mut stack)?;
                    if defer_writes {
                        save(&mut value, &mut statements);
                    }
                    let value =
                        crate::list_maximum::write(plan, slot.ty, value.js, plan.str(slot.name));
                    let site = finite_writes::Site::Store(code, i.pc);
                    let value = match finite_writes::store_check(plan, slot.ty, site) {
                        Some(check) => format!("{check}({value},{})", quote(plan.str(slot.name))),
                        None => value,
                    };
                    if !transactional && !statements.is_empty() {
                        return Err("resource action has several writes".into());
                    }
                    let value = match slot.persist {
                        true => crate::web_persist::forget(plan, &ops[at + 1..], state()?, value),
                        false => value,
                    };
                    let store = match transactional {
                        _ if plan
                            .conditional_mutations()
                            .get(&id)
                            .is_some_and(|&i| plan.mutation_status(i).is_some()) =>
                        {
                            let index = plan.conditional_mutations()[&id];
                            format!("write(~mutationInstance({index},k),{value});")
                        }
                        _ if (scope.instances || scope.component_def.is_some())
                            && plan.instance_value(id) =>
                        {
                            format!("routeWrite({},k,{value});", state()?)
                        }
                        false => format!("s{}={value};", state()?),
                        true => format!("write({},{value});", state()?),
                    };
                    if defer_writes {
                        if straight_stores {
                            deferred_stores.push(store);
                        } else {
                            statements.push_str(&format!("$stores.push(()=>{{{store}}});"));
                        }
                    } else {
                        statements.push_str(&store);
                    }
                    None
                }
                Opcode::Return => None,
                // The use's callback for the prop runs the caller's action inside this turn.
                Opcode::CallActionProp => {
                    let (_, prop) = plan
                        .component_action_prop(exact_plan::ActionsId(id))
                        .filter(|(def, _)| scope.component_def.is_some_and(|d| d.0 == def.0))
                        .ok_or("action prop outside its component")?;
                    let at = (stack.len().checked_sub(i.args[1] as usize))
                        .ok_or("action prop arguments")?;
                    let mut args: Vec<String> =
                        stack.split_off(at).into_iter().map(|v| v.js).collect();
                    let handler = scope.command_site.as_ref().map(|site| site.event);
                    if handler.is_some() || scope.callback_event {
                        let action = exact_plan::ActionsId(id);
                        args.extend(crate::commands::callback_event(plan, action, handler)?);
                    }
                    statements.push_str(&format!("$f[{prop}]({});", args.join(",")));
                    None
                }
                Opcode::Command => {
                    let count = i.args[1] as usize;
                    let command = plan.str(exact_plan::StrId(id));
                    let args =
                        stack.split_off(stack.len().checked_sub(count).ok_or("command arguments")?);
                    let picture = args.get(3).and_then(|files| files.picture.clone());
                    let args = args
                        .into_iter()
                        .map(|mut value| {
                            if matches!(command, "showModal" | "close") {
                                if let Some(IdText::Constant(text)) =
                                    value.id_text.take().map(|proof| *proof)
                                {
                                    return quote(&text);
                                }
                            }
                            value.js
                        })
                        .collect::<Vec<_>>();
                    let after = exact_plan::command_result(command).is_some();
                    if scope.tool && (after || contract_lower::TOOL_SKIPS.contains(&command)) {
                        if !after {
                            statements.push_str(&format!("$skipped.push({});", quote(command)));
                        }
                    } else if exact_plan_analysis::page::skips_command(plan, ops, at, "web") {
                        // The branch that makes the call never runs on the web.
                    } else if command.starts_with(exact_plan::SELECTION_THEN)
                        || command.starts_with(exact_plan::REVEAL_THEN)
                        || command.starts_with(exact_plan::MOTION_THEN)
                    {
                        let action = plan.result_action(command).ok_or("the action of `then=`")?;
                        if scope.results.contains(&action.0) {
                            let fix = if command.starts_with(exact_plan::MOTION_THEN) {
                                "Use `keyframes` with `infinite` for a motion that repeats."
                            } else if command.starts_with(exact_plan::REVEAL_THEN) {
                                "Start the next `scrollIntoView` from a `task` whose `key` this action changes."
                            } else {
                                "Call `setSelectionRange` from an event of the field, such as `compositionend`."
                            };
                            return Err(format!("The action that `then=` names cannot make the same call again. {fix}"));
                        }
                        let mut own = scope.for_another_action();
                        own.action = Some(action);
                        own.results.push(action.0);
                        let run = lower(plan, plan.action(action).body, &own)?;
                        statements.push_str(&crate::commands::lower_result(
                            plan,
                            (command, action),
                            &args,
                            scope.command_site.as_ref(),
                            &run,
                        )?);
                    } else if let Some(command) = crate::projection::props::idref::copied_command(
                        plan,
                        (command, &args),
                        scope.command_site.as_ref().map(|site| site.node),
                        scope.action,
                        ops,
                        at,
                    ) {
                        statements.push_str(&command);
                    } else {
                        if let ("share", Some(picture)) = (command, picture) {
                            return Err(crate::outbound::picture_refusal(&picture));
                        }
                        statements.push_str(&crate::commands::lower(
                            plan,
                            command,
                            &args,
                            scope.command_site.as_ref(),
                            scope.callback_event,
                        )?);
                    }
                    None
                }
                Opcode::NativeProps if scope.authored_data.group(ops, at) => Some(
                    scope
                        .authored_data
                        .lower_group(plan, stack.arguments(2 * id as usize), id)?,
                ),
                Opcode::NativeProps if errors.is_some() => {
                    stack.truncate(
                        stack
                            .len()
                            .checked_sub(id as usize * 2)
                            .ok_or("refused operation arguments")?,
                    );
                    errors.as_mut().unwrap().push(CollectedError {
                        message: unlowered(),
                        command_pc: None,
                    });
                    Some(entry("undefined".into(), true))
                }
                op => {
                    let js = page_read(plan, op, id).ok_or_else(unlowered)?;
                    let row = exact_plan::ResourcesId(id);
                    if plan.pagination(row).is_none()
                        && !(op == Opcode::CurrentResource && plan.resource(row).each.is_empty())
                    {
                        return Err("current(x) on the web cannot read a resource with `for`. Compare a field of each answer with what the row asks for".into());
                    }
                    Some(if op == Opcode::FailureMoreResource {
                        printer::resource_failure(js)
                    } else {
                        entry(js, true)
                    })
                }
            })
        })();
        // A derive without a component, cached or lazy read needs its body here.
        let next = match next {
            Ok(None) if i.op == Opcode::LoadDerive => {
                printer::inline_derive(plan, id, scope, errors.as_deref_mut(), traps).map(Some)
            }
            other => other,
        };
        let push = || -> Checked<()> {
            let next = match next {
                Ok(next) => next,
                Err(e) => match errors.as_mut() {
                    None => return Err(e),
                    Some(errors) => {
                        errors.push(CollectedError {
                            message: e,
                            command_pc: matches!(i.op, Opcode::Command | Opcode::Send)
                                .then_some(i.pc),
                        });
                        match i.op {
                            Opcode::StoreSlot
                            | Opcode::Refresh
                            | Opcode::MoreResource
                            | Opcode::RetryResource
                            | Opcode::Send
                            | Opcode::SendKey
                            | Opcode::CallActionProp
                            | Opcode::Command => {
                                statements.push(';');
                                None
                            }
                            _ => Some(Entry {
                                option: i.op == Opcode::Some
                                    || i.op == Opcode::Call
                                        && Stdlib::from_wire(id as u8).is_some_and(optional_result),
                                ..entry("undefined".into(), false)
                            }),
                        }
                    }
                },
            };
            if let Some(mut next) = next {
                if scope.numeric_style.is_some() || scope.svg_length.is_some() {
                    next.style_input(plan, scope, i);
                }
                // A direct return already evaluates the read once, in order.
                if ordered
                    && i.op == Opcode::LoadDerive
                    && !matches!(ops, [_, ret] if ret.op == Opcode::Return)
                    && crate::derive::read_may_refuse(plan, id)
                {
                    checked(&mut next, &mut statements);
                }
                stack.push(next);
            } else if matches!(i.op, Opcode::Str | Opcode::Number | Opcode::Bool) {
                return Err(unlowered());
            }
            Ok(())
        };
        push()?;
    }
    let finish = || {
        if !choices.is_empty() || !joins.is_empty() {
            return Err("unclosed resource branch".into());
        }
        if let Some(page) = budget.filter(|_| !scope.inherits_steps) {
            statements.insert_str(0, &printer::list_budget(ops, page, each));
        }
        if !callback_reads.is_empty() {
            let declarations = callback_reads
                .iter()
                .map(|name| format!("let {name};"))
                .collect::<String>();
            statements.insert_str(0, &declarations);
        }
        match (statements.is_empty(), stack.len()) {
            (true, 0)
                if action
                    && ops.iter().all(|i| {
                        matches!(
                            i.op,
                            Opcode::Bool
                                | Opcode::Number
                                | Opcode::Str
                                | Opcode::Unit
                                | Opcode::BindLocal
                                | Opcode::LoadLocal
                                | Opcode::LoadParam
                                | Opcode::DropLocal
                                | Opcode::Pop
                                | Opcode::Return
                        )
                    }) =>
            {
                Ok(entry(String::new(), false))
            }
            (true, 1) => Ok(stack.pop().unwrap()),
            (false, 0) if straight_stores => {
                statements.push_str(&deferred_stores.concat());
                Ok(entry(statements, false))
            }
            (false, 0) if defer_writes => Ok(entry(
                format!("const $stores=[];{statements}for(const $store of $stores)$store();"),
                false,
            )),
            (false, 0) => Ok(entry(statements, false)),
            (false, 1) if ordered || !callback_reads.is_empty() => {
                let mut result = stack.pop().unwrap();
                result.js = format!("(()=>{{{statements}return {};}})()", result.js);
                Ok(result)
            }
            _ => Err("resource expression result".into()),
        }
    };
    finish()
}

#[cfg(test)]
#[path = "expr_slots_tests.rs"]
mod slots_tests;
