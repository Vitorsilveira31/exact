//! Action bodies: assignments, commands, `send`, `refresh`, `if`/`else` and
//! `match` (LLP 1017 P2), and `let` (LLP 1035.005.000 D2). A branch is a
//! forward jump over the arm not taken, as the ternary and the inline
//! `match` are in `expr.rs`; a `match` binds a local for its `some` block,
//! and a `let` binds one for the rest of its block, dropped where the
//! block ends. A call is its callee's statements in a block of their own
//! (LLP 1089 D8). Still no loops or recursion; a body always terminates
//! (LLP 1005 §2).

use crate::{expr, LowerError, Lowerer};
use contract_syntax::{inline::calls, Expr, Node, Span, Stmt, TemplatePart};
use contract_types::{Ref, Scope, Shapes, Ty};
use exact_plan::asm::Asm;
use exact_plan::{ActionsId, Opcode};
use std::borrow::Cow;
use std::collections::{BTreeMap, BTreeSet};

/// The mutation that receives each operation of a local module called as a statement. No
/// source can name it.
pub const EFFECTS: &str = "@local/effects";

/// The mutation that receives `name`, a local module's operation called as a statement.
pub fn local_effect(plan: &exact_plan::Plan, name: &str) -> Option<exact_plan::MutationsId> {
    let module = plan.module_named(name)?;
    if !plan.str(module.package).starts_with("local/") {
        return None;
    }
    let receiver = |m: &exact_plan::MutationsRow| plan.str(m.name) == EFFECTS;
    let index = plan.mutations.iter().position(receiver);
    let index = index.expect("the action declared its effect receiver");
    Some(exact_plan::MutationsId(index as u32))
}

/// Combine self-updates after analysis has proved their fields disjoint (LLP 1249 D3).
/// Both the Plan and Lean consume this block.
pub fn merge_updates<'a>(
    body: &'a [Stmt],
    shapes: &Shapes,
    is_slot: impl Fn(&str) -> bool,
) -> Cow<'a, [Stmt]> {
    let steps = || calls::straight_line(body);
    let choices: BTreeMap<_, _> = steps()
        .enumerate()
        .filter_map(|(i, s)| calls::field_choice(s, &is_slot).map(|update| (i, update)))
        .collect();
    let mut groups = BTreeMap::new();
    for (i, original) in steps().enumerate() {
        let stmt = choices.get(&i).unwrap_or(original);
        let Stmt::Assign { target, expr, .. } = stmt else {
            continue;
        };
        if let Some((base, fields)) = calls::self_update(target, expr, &is_slot) {
            groups.entry(target).or_insert_with(Vec::new).push((
                i,
                base,
                fields,
                expr.span(),
                stmt.span(),
            ));
        }
    }
    groups.retain(|_, updates| updates.len() > 1);
    if groups.is_empty() {
        return Cow::Borrowed(body);
    }

    let mut edits = BTreeMap::new();
    for (target, updates) in groups {
        let &(last, base, _, span, store) = updates.last().unwrap();
        let shape = shapes.record_update_shape(span);
        // Record construction evaluates in declaration order. Only adjacent
        // updates already in that order can use their expressions directly.
        let inline = last + 1 == updates[0].0 + updates.len()
            && shape.as_ref().is_some_and(|shape| {
                updates
                    .iter()
                    .flat_map(|u| u.2)
                    .map(|field| {
                        let Expr::NamedArg(name, ..) = field else {
                            unreachable!()
                        };
                        shapes.field(shape, name).unwrap().0
                    })
                    .is_sorted()
            });
        let mut fields = Vec::new();
        for (i, _, args, _, _) in updates {
            let at = edits.entry(i).or_insert_with(Vec::new);
            for arg in args {
                if inline {
                    fields.push(arg.clone());
                    continue;
                }
                let Expr::NamedArg(key, value, site) = arg else {
                    unreachable!()
                };
                let name = format!("@field{i}_{}", at.len());
                at.push(Stmt::Let {
                    name: name.clone(),
                    expr: *value.clone(),
                    span: *site,
                });
                fields.push(Expr::NamedArg(
                    key.clone(),
                    Box::new(Expr::Ident(name, *site)),
                    *site,
                ));
            }
        }
        let expr = match shape {
            Some(name) if shapes.map[&name].len() == fields.len() => Expr::Call(name, fields, span),
            _ => Expr::RecordUpdate {
                base: Box::new(base.clone()),
                fields,
                span,
            },
        };
        edits.get_mut(&last).unwrap().push(Stmt::Assign {
            target: target.clone(),
            expr,
            span: store,
        });
    }
    // Number leaves as straight_line does. Only open a call if a replacement
    // needs its bindings. Other calls keep their own scope and Lean callee.
    fn apply(
        body: &[Stmt],
        edits: &mut BTreeMap<usize, Vec<Stmt>>,
        step: &mut usize,
    ) -> Option<Vec<Stmt>> {
        let mut out = None;
        for (i, stmt) in body.iter().enumerate() {
            let change = if let Stmt::Call { body, .. } = stmt {
                apply(body, edits, step)
            } else {
                let change = edits.remove(step);
                *step += 1;
                change
            };
            if let Some(replacement) = change {
                out.get_or_insert_with(|| body[..i].to_vec())
                    .extend(replacement);
            } else if let Some(out) = &mut out {
                out.push(stmt.clone());
            }
        }
        out
    }
    Cow::Owned(apply(body, &mut edits, &mut 0).expect("a group replaces at least one statement"))
}

impl Lowerer<'_> {
    pub(crate) fn action_body(
        &mut self,
        action: ActionsId,
        body: &[Stmt],
        scope: &Scope,
    ) -> Result<(), LowerError> {
        let first_write = self.sites.as_ref().map_or(0, |sites| sites.writes.len());
        if let Some(origin) = &mut self.origin {
            origin.set_action(action);
        }
        let mut asm = Asm::new();
        if let Some(invocation) = self.list_actions.actions.get(&action) {
            invocation.start(&mut asm);
        }
        if let Some(sites) = &mut self.sites {
            sites.current_action = Some(action);
        }
        let result = self.block(action, &mut asm, body, scope, &mut 0, None);
        if let Some(sites) = &mut self.sites {
            sites.current_action = None;
        }
        result?;
        let code = self.b.code(asm);
        if let Some(sites) = &mut self.sites {
            // The runtime identifies a write by its action and instruction offset.
            for (pc, _) in &mut sites.writes[first_write..] {
                *pc |= u64::from(action.0) << 32;
            }
        }
        self.b.set_action_body(action, code);
        Ok(())
    }

    /// The slot a state's or a mutation's name writes.
    pub(crate) fn slot_named(&self, name: &str) -> exact_plan::SlotsId {
        match self
            .slot_names
            .get(name)
            .expect("the type pass resolved it")
        {
            Ok(si) => self.slots[*si],
            Err(mi) => self.mutation_slots[*mi],
        }
    }

    /// Lower a block of statements in `scope`. Each `let` is evaluated once
    /// where it stands and read from the locals stack by the statements
    /// after it; the block drops its locals before control leaves it.
    fn block(
        &mut self,
        action: ActionsId,
        asm: &mut Asm,
        stmts: &[Stmt],
        scope: &Scope,
        locals: &mut u16,
        call_params: Option<usize>,
    ) -> Result<(), LowerError> {
        // The enclosing block already considered every expanded call.
        let stmts = match call_params {
            Some(_) => Cow::Borrowed(stmts),
            None => merge_updates(stmts, &self.types.shapes, |name| {
                matches!(scope.lookup(name), Some((Ref::Slot(_), _)))
            }),
        };
        let mut scope = scope.clone();
        let mut bound = 0;
        for (i, stmt) in stmts.iter().enumerate() {
            if let Stmt::Let { name, expr, .. } = stmt {
                // Expanded calls start with a let for each capture and argument.
                // Collection write sites address those locals outside the plan.
                if i < call_params.unwrap_or(0) && self.origin.is_none() {
                    if let Some((source, ty)) = expr::immutable_binding(self, expr, &scope, *locals)
                    {
                        scope.push(vec![(name.clone(), source, ty.clone())]);
                        continue;
                    }
                }
                let ty = expr::compile(self, asm, expr, &scope, locals)?;
                asm.bind_local();
                let at = crate::next_local(locals, expr.span())?;
                scope.push(vec![(name.clone(), Ref::Local(u32::from(at)), ty)]);
                bound += 1;
                continue;
            }
            if let Stmt::Command { name, args, span } = stmt {
                if let Some(&index) = self
                    .action_names
                    .get(name.as_str())
                    .filter(|&index| self.components.active_action_prop_types.contains_key(index))
                {
                    for arg in args {
                        expr::compile(self, asm, arg, &scope, locals)?;
                    }
                    asm.call_action_prop(self.actions[index], arguments(args.len(), *span)?);
                    continue;
                }
                let shapes = &self.types.shapes;
                if shapes.named_origin_add(*span) && uses_write_id(&stmts[i + 1..], *span, shapes) {
                    self.origin_write(asm, args, *span, &scope, *locals, true)?;
                    let at = crate::next_local(locals, *span)?;
                    scope.push_write_id(*span, u32::from(at));
                    bound += 1;
                    continue;
                }
            }
            self.stmt(action, asm, stmt, &scope, locals)?;
        }
        for _ in 0..bound {
            *locals -= 1;
            asm.drop_local();
        }
        Ok(())
    }

    fn record_share_files(&mut self, action: ActionsId, asm: &Asm, files: Option<&Expr>) {
        if let (Some(files), Some(sites)) = (files, &mut self.sites) {
            if let Some(paths) = share_paths(files) {
                sites
                    .share_files
                    .insert((action, asm.position() as usize), paths);
            }
        }
    }

    fn record_host_call(&mut self, action: ActionsId, asm: &Asm, span: Span) {
        if let Some(commands) = self
            .sites
            .as_mut()
            .and_then(|sites| sites.commands.as_mut())
        {
            commands.insert((action, asm.position() as usize), span);
        }
    }

    pub(super) fn has_local_effect(&self, body: &[Stmt]) -> bool {
        let plan = self.b.plan();
        plan.modules.iter().any(|m| {
            plan.str(m.package).starts_with("local/")
                && contract_syntax::inline::commands(body, plan.str(plan.source(m.source).name))
        })
    }

    /// The slot that holds the person's choice to hide this split's pane.
    pub(super) fn pane_slot(
        &mut self,
        call: &str,
        split: &Expr,
        span: Span,
    ) -> Result<exact_plan::SlotsId, LowerError> {
        let index = match split {
            Expr::Str(route, _) => self.types.shapes.route_splits.get(route).copied(),
            _ => None,
        };
        let Some(index) = index else {
            let message = format!("{call} needs the literal name of a declared split");
            return crate::error::err("type-argument", message, span);
        };
        if let Some(sites) = &mut self.sites {
            sites.pane_choice.get_or_insert_with(|| (call.into(), span));
        }
        // The system's own controls hide any list, so one call gives every split its choice.
        if self.b.plan().pane_slots().next().is_none() {
            let boolean = self.ty_id(&Ty::Bool)?;
            let shown = self.b.constant(&exact_plan::Value::Bool(false));
            for row in 0..self.types.shapes.route_splits.len() {
                let name = format!("{}{row}", exact_plan::Plan::PANE_HIDDEN);
                self.b.slot(&name, boolean, shown);
                if let Some(sites) = &mut self.sites {
                    sites.slots.push(crate::Declared {
                        name,
                        span,
                        instance: 0,
                        component: None,
                    });
                }
            }
        }
        let mut slots = self.b.plan().pane_slots();
        let slot = slots.find(|(row, _)| *row == index).unwrap().1;
        Ok(slot)
    }

    /// The panes that an action shows or hides are among its writes.
    pub(super) fn pane_writes(
        &mut self,
        body: &[Stmt],
        writes: &mut Vec<exact_plan::SlotsId>,
    ) -> Result<(), LowerError> {
        let calls = std::cell::RefCell::new(Vec::new());
        contract_syntax::inline::any_command(body, &|name, args| {
            if let ("showPane" | "hidePane", [split]) = (name, args) {
                calls.borrow_mut().push((name.to_owned(), split.clone()));
            }
            false
        });
        for (name, split) in calls.into_inner() {
            writes.push(self.pane_slot(&name, &split, split.span())?);
        }
        Ok(())
    }

    /// Unit effects share a private receiver. Parallel mode preserves
    /// multiple sends in one turn, even to the same operation.
    pub(crate) fn local_write(
        &mut self,
        action: &contract_syntax::Action,
        instance: u32,
        writes: &mut Vec<exact_plan::SlotsId>,
    ) {
        if !self.has_local_effect(&action.body) {
            return;
        }
        let plan = self.b.plan();
        let slot = match plan.mutations.iter().find(|m| plan.str(m.name) == EFFECTS) {
            Some(m) => m.slot,
            None => {
                let unit = self.b.primitive(exact_plan::TypeKind::Unit);
                let ty = self.b.option(unit);
                let init = self.b.constant(&exact_plan::Value::Option(None));
                let slot = self.b.slot(EFFECTS, ty, init);
                if let Some(sites) = &mut self.sites {
                    sites.slots.push(crate::Declared {
                        name: EFFECTS.into(),
                        span: action.span,
                        instance,
                        component: None,
                    });
                }
                let mutation = self.b.mutation(EFFECTS, slot, unit);
                self.b
                    .set_mutation_mode(mutation, exact_plan::MutationMode::Parallel);
                slot
            }
        };
        writes.push(slot);
    }

    fn emit_command(
        &mut self,
        asm: &mut Asm,
        action: ActionsId,
        name: &str,
        argc: usize,
        span: Span,
    ) -> Result<(), LowerError> {
        let argc = arguments(argc, span)?;
        self.record_host_call(action, asm, span);
        if let Some(sites) = self
            .sites
            .as_mut()
            .filter(|_| matches!(name, "showModal" | "close"))
        {
            let declared = sites.actions.get(action.0 as usize).map(|a| a.instance);
            if let Some(instance) = sites.callee.or(declared) {
                let at = (action, asm.position() as usize);
                sites.dialog_commands.insert(at, instance);
            }
        }
        if let Some(mutation) = local_effect(self.b.plan(), name) {
            asm.send(mutation, self.b.str(name), argc);
            return Ok(());
        }
        self.sets_locale |= name == "setLocale";
        asm.command(self.b.str(name), argc);
        Ok(())
    }

    /// The command that names the action which the result of `command` runs, with the held values.
    fn command_then(
        &mut self,
        command: &str,
        action: ActionsId,
        asm: &mut Asm,
        (name, held, span): (&str, &[Expr], Span),
        scope: &Scope,
        locals: &mut u16,
    ) -> Result<(), LowerError> {
        let selects = command == "setSelectionRange";
        let moves = command == "motion";
        let refuse = |name: &str| {
            let (id, message) = if moves {
                ("type-motion", format!("`then=` runs an action with the values it is given: declare `action {name}()`, or one parameter for each value"))
            } else if selects {
                ("type-set-selection-range", format!("`then=` runs an action with the values it is given, then the outcome and the range that the field has selected: declare `action {name}(…, outcome: string, start: number, end: number)` with one parameter for each value"))
            } else {
                ("type-scroll-into-view", format!("`then=` runs an action with the values it is given and then how the scroll ended: declare `action {name}(…, outcome: string)` with one parameter for each value"))
            };
            crate::error::err(id, message, span)
        };
        let (prefix, result): (_, &[Ty]) = if moves {
            (exact_plan::MOTION_THEN, &[])
        } else if selects {
            (
                exact_plan::SELECTION_THEN,
                &[Ty::String, Ty::Number, Ty::Number],
            )
        } else {
            (exact_plan::REVEAL_THEN, &[Ty::String])
        };
        let shown = contract_syntax::inline::calls::shown(name);
        let types = &self.types.components[self.components.active_component];
        let at = self.action_names.get(name).copied();
        let Some((at, params)) = at.and_then(|at| Some((at, types.actions.get(at)?.clone())))
        else {
            return refuse(shown);
        };
        let Some(wants) = params.strip_suffix(result) else {
            return refuse(shown);
        };
        if wants.len() != held.len() {
            return refuse(shown);
        }
        for (arg, want) in held.iter().zip(wants) {
            let given = expr::compile(self, asm, arg, scope, locals)?;
            if contract_types::fits(want, &given, arg, scope, &self.types.shapes).is_none() {
                return refuse(shown);
            }
            crate::tagged_enums::coerce_id(asm, &given, want);
        }
        let plan = self.b.plan();
        let target = plan.str(plan.action(self.actions[at]).name);
        let command = format!("{prefix}{target}");
        self.emit_command(asm, action, &command, held.len() + usize::from(moves), span)
    }

    fn stmt(
        &mut self,
        action: ActionsId,
        asm: &mut Asm,
        stmt: &Stmt,
        scope: &Scope,
        locals: &mut u16,
    ) -> Result<(), LowerError> {
        let root = self.root;
        match stmt {
            Stmt::Let { .. } => unreachable!("bound by the block"),
            Stmt::Assign { target, expr, span } => {
                let have = expr::compile(self, asm, expr, scope, locals)?;
                if let Some(Ok(si)) = self.slot_names.get(target.as_str()).copied() {
                    let active_ci = self.components.active_component;
                    if let Some(want) = self.types.components[active_ci].slots.get(si) {
                        crate::tagged_enums::coerce_id(asm, &have, want);
                    }
                }
                if let Some(sites) = &mut self.sites {
                    if crate::sites::carries("FocusEvent", &have, &self.types.shapes) {
                        sites.focus_stores.insert(action);
                    }
                    sites.writes.push((u64::from(asm.position()), *span));
                }
                asm.store_slot(self.slot_named(target));
            }
            Stmt::Send {
                target,
                source,
                args,
                span,
                ..
            } => {
                if crate::native::is_command(self.b.plan(), source) {
                    crate::native::check_command(
                        self.b.plan(),
                        self.reveal_view,
                        source,
                        args,
                        *span,
                    )?;
                }
                let activity = matches!(
                    source.as_str(),
                    "startActivity" | "updateActivity" | "endActivity"
                );
                let declared_params = self.source_params.get(source.as_str()).cloned();
                let shares = source == exact_plan::SHARE_SEND;
                let args = if shares {
                    expr::command_args(source, args)
                } else {
                    args.iter().map(Some).collect()
                };
                if let (true, Some(Some(Expr::List(files, _)))) = (shares, args.get(3)) {
                    check_pictures(&root.view, files, "files")?;
                }
                let activity_state = match (source.as_str(), args.first()) {
                    ("startActivity", Some(Some(Expr::Str(kind, _)))) => {
                        self.cx.activity_states.get(kind).cloned()
                    }
                    _ => None,
                };
                let mut types = Vec::new();
                for (i, arg) in args.iter().enumerate() {
                    let ty = expr::compile_or_none(self, asm, *arg, scope, locals)?;
                    if shares && arg.is_some() {
                        asm.simple(Opcode::Some);
                    }
                    if let Some(want) = declared_params.as_ref().and_then(|ps| ps.get(i)) {
                        crate::tagged_enums::coerce_id(asm, &ty, want);
                    }
                    if activity {
                        if let (1, Some(want), Ty::Record(got), Some(state)) =
                            (i, &activity_state, &ty, arg)
                        {
                            if want != got {
                                return crate::error::err("type-activity-send",
                                    format!("startActivity received {got}. Pass the {want} record declared for this activity in app.json."), state.span());
                            }
                        }
                        let ty = contract_types::activity_option_type(source, i).unwrap_or(ty);
                        types.push(self.ty_id(&ty)?.0.to_string());
                    }
                }
                if activity {
                    let descriptor = self.b.str(&types.join(","));
                    asm.str(descriptor);
                }
                let m = self.mutations[self.mutation_names[target.as_str()]];
                let source = self.b.str(source);
                let count = args.len() + usize::from(activity);
                if let Some(key) = stmt.send_key() {
                    expr::compile(self, asm, key, scope, locals)?;
                    asm.op(Opcode::SendKey, &[exact_plan::asm::Arg::Idx(m.0)]);
                }
                self.record_host_call(action, asm, *span);
                if shares {
                    self.record_share_files(action, asm, args[3]);
                }
                asm.send(m, source, arguments(count, *span)?);
            }
            Stmt::Refresh { target, .. }
            | Stmt::More { target, .. }
            | Stmt::Retry { target, .. } => {
                let index = root
                    .resources
                    .iter()
                    .position(|r| &r.name == target)
                    .unwrap();
                let r = self.resources[index];
                if matches!(stmt, Stmt::Retry { .. }) && root.resources[index].pages.is_none() {
                    // Emit the ordinary if statement with an empty else arm.
                    let done = asm.label();
                    asm.failed_resource(r)
                        .jump_if_false(done)
                        .refresh(r)
                        .jump(done)
                        .place(done);
                } else {
                    let op = match stmt {
                        Stmt::More { .. } => Opcode::MoreResource,
                        Stmt::Retry { .. } => Opcode::RetryResource,
                        _ => Opcode::Refresh,
                    };
                    asm.op(op, &[exact_plan::asm::Arg::Idx(r.0)]);
                }
            }
            // A statically bound call expands to a block whose locals drop
            // before the next statement (LLP 1089 D8).
            Stmt::Call {
                action: callee,
                args,
                body,
                ..
            } => {
                let index = self.action_names.get(callee.as_str()).copied();
                let outer = self.sites.as_mut().map(|sites| {
                    let own = index.and_then(|i| sites.actions.get(i)).map(|a| a.instance);
                    std::mem::replace(&mut sites.callee, own)
                });
                let result = self.block(action, asm, body, scope, locals, Some(args.len()));
                if let Some(sites) = &mut self.sites {
                    sites.callee = outer.flatten();
                }
                result?
            }
            // Hosts receive records positionally, so the field names are sent
            // as arguments: `observe(name, Shape(a=x), sev)` becomes
            // `name, sev, "a", x`, and `observeAttributes(Shape(a=x))` becomes `"a", x`.
            Stmt::Command { args, span, .. }
                if self
                    .origin
                    .as_ref()
                    .is_some_and(|origin| origin.has_write(*span)) =>
            {
                self.origin_write(asm, args, *span, scope, *locals, false)?;
            }
            Stmt::Command { name, args, span }
                if name == "observe" || name == "observeAttributes" =>
            {
                let (mut flat, record) = if name == "observe" {
                    let severity = args
                        .get(2)
                        .cloned()
                        .unwrap_or_else(|| Expr::Str("info".into(), args[0].span()));
                    (vec![args[0].clone(), severity], args.get(1))
                } else {
                    (Vec::new(), args.first())
                };
                if let Some(Expr::Call(_, fields, _)) = record {
                    for field in fields {
                        if let Expr::NamedArg(key, value, span) = field {
                            flat.push(Expr::Str(key.clone(), *span));
                            flat.push(value.as_ref().clone());
                        }
                    }
                }
                for arg in &flat {
                    expr::compile_or_none(self, asm, Some(arg), scope, locals)?;
                }
                self.emit_command(asm, action, name, flat.len(), *span)?;
            }
            // The assignment before it stores the initial value.
            Stmt::Command { name, args, span }
                if name == contract_syntax::inline::forget::FORGET =>
            {
                expr::compile(self, asm, &args[0], scope, locals)?;
                self.record_host_call(action, asm, *span);
                asm.command(self.b.str(exact_plan::FORGET), 1);
            }
            Stmt::Command { name, args, span }
                if matches!(name.as_str(), "showPane" | "hidePane") =>
            {
                let slot = self.pane_slot(name, &args[0], *span)?;
                asm.bool(name == "hidePane").store_slot(slot);
            }
            Stmt::Command { name, args, span } if name == "sendGameMessage" => {
                let [surface, topic, payload, rest @ ..] = args.as_slice() else {
                    return crate::error::err(
                        "lower-game-message",
                        "name a surface, topic and payload",
                        *span,
                    );
                };
                expr::compile(self, asm, surface, scope, locals)?;
                expr::compile(self, asm, topic, scope, locals)?;
                let ty = expr::compile(self, asm, payload, scope, locals)?;
                asm.number(f64::from(self.ty_id(&ty)?.0));
                if let [id] = rest {
                    if expr::compile(self, asm, id, scope, locals)? != Ty::String {
                        return crate::error::err(
                            "lower-game-message",
                            "sendGameMessage request ID must be a string",
                            *span,
                        );
                    }
                }
                asm.command(self.b.str(name), if rest.is_empty() { 4 } else { 5 });
            }
            Stmt::Command { name, args, span } => {
                // Said beside the rest, not in their place: a design's own
                // refusal (an axis declared twice) comes first.
                if name == "setMode" {
                    if let Err(e) = crate::theme::set_mode_args(&self.cx, args, *span) {
                        self.push(e);
                    }
                }
                crate::frames::check_command(&self.root.view, name, args)?;
                if name.starts_with("@local/") {
                    crate::native::check_command(
                        self.b.plan(),
                        self.reveal_view,
                        name,
                        args,
                        *span,
                    )?;
                }
                let iframe = name == "postMessage"
                    && !matches!(args.get(1), Some(Expr::Str(target, _)) if self.canvas_targets.contains(target));
                if name == "copyImage" {
                    check_pictures(&self.root.view, args, "copyImage")?;
                    if let Some(sites) = &mut self.sites {
                        sites.copy_image.get_or_insert(*span);
                    }
                }
                let then = expr::command_then(args);
                let args = expr::command_args(name, args);
                let files = match (name.as_str(), args.as_slice()) {
                    ("share", [_, _, _, files, ..]) => *files,
                    _ => None,
                };
                if let Some(Expr::List(files, _)) = files {
                    check_pictures(&self.root.view, files, "files")?;
                }
                let preview = match (name.as_str(), args.as_slice()) {
                    ("share", [.., _, _, Some(preview)]) if args.len() == 6 => Some(*preview),
                    _ => None,
                };
                if let Some(preview) = preview {
                    check_pictures(&self.root.view, std::slice::from_ref(preview), "preview")?;
                }
                if name == "scrollIntoView" {
                    crate::collection::check_reveal(self.reveal_view, &args)?;
                }
                for arg in &args {
                    expr::compile_or_none(self, asm, *arg, scope, locals)?;
                }
                // An absent iframe must drop, never enter the canvas's pending queue.
                if iframe {
                    expr::compile_or_none(
                        self,
                        asm,
                        Some(&Expr::Str("iframe".into(), *span)),
                        scope,
                        locals,
                    )?;
                }
                self.record_share_files(action, asm, files);
                if let (Some(preview), Some(sites)) = (preview, &mut self.sites) {
                    let call = (action, asm.position() as usize);
                    sites.share_previews.insert(call, preview.span());
                }
                // A motion and its action are one command, with the element's `id` first.
                if name != "motion" || then.is_none() {
                    let argc = args.len() + usize::from(iframe);
                    self.emit_command(asm, action, name, argc, *span)?;
                }
                if let Some(then) = then {
                    self.command_then(name, action, asm, then, scope, locals)?;
                }
            }
            Stmt::If {
                cond,
                then,
                otherwise,
                ..
            } => {
                expr::compile(self, asm, cond, scope, locals)?;
                let els = asm.label();
                let end = asm.label();
                asm.jump_if_false(els);
                self.block(action, asm, then, scope, locals, None)?;
                asm.jump(end);
                asm.place(els);
                self.block(action, asm, otherwise, scope, locals, None)?;
                asm.place(end);
            }
            Stmt::Match {
                subject,
                some,
                none,
                ..
            } => {
                let bound_ty = match expr::compile(self, asm, subject, scope, locals)? {
                    Ty::Option(t) => *t,
                    _ => Ty::Unknown,
                };
                let is_none = asm.label();
                let end = asm.label();
                asm.jump_if_none(is_none);
                asm.simple(Opcode::Unwrap);
                asm.bind_local();
                let index = crate::next_local(locals, subject.span())?;
                let mut inner = scope.clone();
                inner.push(vec![(
                    some.0.clone(),
                    Ref::Local(u32::from(index)),
                    bound_ty,
                )]);
                self.block(action, asm, &some.1, &inner, locals, None)?;
                *locals -= 1;
                asm.drop_local();
                asm.jump(end);
                asm.place(is_none);
                asm.simple(Opcode::Pop);
                self.block(action, asm, none, scope, locals, None)?;
                asm.place(end);
            }
            Stmt::MatchArms {
                subject,
                outcome,
                arms,
                span,
            } => {
                let kind = crate::match_view::classify_subject(
                    self,
                    subject,
                    outcome.as_deref(),
                    scope,
                    *span,
                )?;
                let subj_local = if outcome.is_none() {
                    expr::compile(self, asm, subject, scope, locals)?;
                    asm.bind_local();
                    Some(crate::next_local(locals, subject.span())?)
                } else {
                    None
                };
                let mut load_subject = crate::match_view::subject_loader(subject, subj_local);
                let end = asm.label();
                for (idx, arm) in arms.iter().enumerate() {
                    let is_last = idx + 1 == arms.len();
                    let next = asm.label();
                    if !is_last {
                        crate::match_view::emit_pattern_cond(
                            self,
                            asm,
                            &kind,
                            &arm.pattern,
                            scope,
                            locals,
                            &mut load_subject,
                        )?;
                        asm.jump_if_false(next);
                    }
                    let bindings = crate::match_view::resolve_arm_bindings(
                        self,
                        &kind,
                        &arm.pattern,
                        arm.span,
                    )?;
                    let mut inner = scope.clone();
                    let mut bound_count = 0u16;
                    let mut bound_entries = Vec::new();
                    for (bname, bty, source) in bindings {
                        crate::match_view::emit_arm_binding_value(
                            self,
                            asm,
                            &source,
                            &bty,
                            scope,
                            locals,
                            &mut load_subject,
                        )?;
                        asm.bind_local();
                        let slot_idx = crate::next_local(locals, arm.span)?;
                        bound_count += 1;
                        bound_entries.push((bname, Ref::Local(u32::from(slot_idx)), bty));
                    }
                    if !bound_entries.is_empty() {
                        inner.push(bound_entries);
                    }
                    self.block(action, asm, &arm.body, &inner, locals, None)?;
                    for _ in 0..bound_count {
                        *locals -= 1;
                        asm.drop_local();
                    }
                    if !is_last {
                        asm.jump(end);
                        asm.place(next);
                    }
                }
                asm.place(end);
                if subj_local.is_some() {
                    *locals -= 1;
                    asm.drop_local();
                }
            }
        }
        Ok(())
    }
}

/// Only a list made entirely of picture references rules out an app file.
fn share_paths(files: &Expr) -> Option<Vec<(Span, String)>> {
    let Expr::List(files, _) = files else {
        return Some(Vec::new());
    };
    let mut paths = Vec::new();
    let mut computed = false;
    for file in files {
        let literal = match file {
            Expr::Str(s, _) => Some(s),
            Expr::Template(parts, _) => match parts.as_slice() {
                [TemplatePart::Text(s)] => Some(s),
                _ => None,
            },
            _ => None,
        };
        match literal {
            Some(s) if s.starts_with('#') => {}
            Some(s) => paths.push((file.span(), s.clone())),
            None => computed = true,
        }
    }
    (computed || !paths.is_empty()).then_some(paths)
}

/// Check literal picture ids only when the expanded view has a closed set
/// of ids. Even then, only the host can tell which pictures are mounted.
fn check_pictures(view: &[Node], files: &[Expr], argument: &str) -> Result<(), LowerError> {
    let pictures = files.iter().filter_map(|file| match file {
        Expr::Str(s, span) => Some((s.strip_prefix('#')?, *span)),
        _ => None,
    });
    let wanted: Vec<_> = pictures.collect();
    if wanted.is_empty() {
        return Ok(());
    }
    let mut ids = BTreeSet::new();
    let mut stack: Vec<&Node> = view.iter().collect();
    while let Some(node) = stack.pop() {
        match node {
            Node::Element {
                tag,
                attrs,
                children,
                ..
            } => {
                if tag == "markdown" {
                    return Ok(());
                }
                match attrs
                    .iter()
                    .rev()
                    .find(|a| a.name == "id")
                    .map(|a| &a.value)
                {
                    Some(Expr::Str(id, _)) => {
                        ids.insert(id.as_str());
                    }
                    Some(_) => return Ok(()),
                    None => {}
                }
                stack.extend(children);
            }
            Node::When {
                then, otherwise, ..
            } => stack.extend(then.iter().chain(otherwise)),
            Node::Each { body, .. } => stack.extend(body),
            Node::Match { some, none, .. } => stack.extend(some.1.iter().chain(none)),
            Node::MatchArms { arms, .. } => {
                for arm in arms {
                    stack.extend(&arm.body);
                }
            }
            Node::Let { body, .. } | Node::WithStyle { body, .. } | Node::Section { body, .. } => {
                stack.extend(body)
            }
            Node::Empty(_) | Node::Hole(_) | Node::Slot { .. } => {}
            Node::Use { .. } | Node::Children { .. } => return Ok(()),
        }
    }
    match wanted.into_iter().find(|(id, _)| !ids.contains(id)) {
        Some((id, at)) if argument == "copyImage" => crate::err(
            "lower-share-picture",
            format!(r##"`copyImage("#{id}")` names no element. Give the element to copy `id="{id}"`"##),
            at,
        ),
        Some((id, at)) if argument == "preview" => crate::err(
            "lower-share-picture",
            format!(r##"`preview="#{id}"` names no element. Give the element to show in the share sheet `id="{id}"`"##),
            at,
        ),
        Some((id, at)) => crate::err(
            "lower-share-picture",
            format!("`files=[\"#{id}\"]` names no element: nothing in the view has `id=\"{id}\"`, so there is no element to draw. Give the element to share `id=\"{id}\"`"),
            at,
        ),
        None => Ok(()),
    }
}

pub(crate) fn canvas_targets(nodes: &[Node]) -> BTreeSet<String> {
    let mut out = BTreeSet::new();
    for node in Node::walk(nodes) {
        let Node::Element { tag, attrs, .. } = node else {
            continue;
        };
        if tag == "canvas" {
            for a in attrs.iter().filter(|a| a.name == "surface") {
                if let Expr::Ident(name, _) | Expr::Call(name, _, _) = &a.value {
                    out.insert(name.clone());
                }
            }
        }
    }
    out
}

/// Whether `stmts` reads the id of this write, including inside
/// nested branches and inlined action calls.
fn uses_write_id(stmts: &[Stmt], site: Span, shapes: &Shapes) -> bool {
    let expr_uses = |expr: &Expr| {
        expr.walk()
            .any(|node| shapes.write_id_site(node) == Some(site))
    };
    stmts.iter().any(|stmt| match stmt {
        Stmt::Let { expr, .. } | Stmt::Assign { expr, .. } => expr_uses(expr),
        Stmt::Command { args, .. } | Stmt::Send { args, .. } => {
            args.iter().chain(stmt.send_key()).any(expr_uses)
        }
        Stmt::Call { args, body, .. } => {
            args.iter().any(expr_uses) || uses_write_id(body, site, shapes)
        }
        Stmt::If {
            cond,
            then,
            otherwise,
            ..
        } => {
            expr_uses(cond)
                || uses_write_id(then, site, shapes)
                || uses_write_id(otherwise, site, shapes)
        }
        Stmt::Match {
            subject,
            some,
            none,
            ..
        } => {
            expr_uses(subject)
                || uses_write_id(&some.1, site, shapes)
                || uses_write_id(none, site, shapes)
        }
        Stmt::MatchArms {
            subject,
            outcome,
            arms,
            ..
        } => {
            expr_uses(subject)
                || outcome
                    .as_ref()
                    .and_then(|o| o.gate.as_deref())
                    .is_some_and(expr_uses)
                || arms
                    .iter()
                    .any(|arm| uses_write_id(&arm.body, site, shapes))
        }
        Stmt::Refresh { .. } | Stmt::More { .. } | Stmt::Retry { .. } => false,
    })
}

/// A send's or command's argument count as its operand, refused at `span`.
fn arguments(count: usize, span: Span) -> Result<u16, LowerError> {
    crate::operand(count, span, |most| {
        format!("this passes {count} arguments, past the {most} one instruction carries: pass a record or a list instead")
    })
}
