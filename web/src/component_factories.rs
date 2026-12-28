//! Top-level ES component factory emission for `component_defs`/`component_uses`
//! (`LLP 1243.002` D3).
//!
//! Each compiled-once `component_defs` entry lowers once to a sibling top-level factory
//! `function _c<def_id>(k,$p){...}` inside `ViewFunctions`, and each `component_uses` site
//! emits one compact call `..._c<def_id>(<use_key>,[arg0,arg1,...])` interleaved by `order`.
//!
//! - Appends the JSON step `["u",<use>]` to a qualified path, or `:u<use>` otherwise, matching
//!   `web/src/resource.rs` and `web/src/route-instances.js`.
//! - A repeated fill replaces the component step with its slot site. Its row keys stay in
//!   order and the last component step still names the caller.
//! - Supports dynamic numeric/length/px/color/text/prop bindings fed by component value props
//!   (`$p[idx]`) and def-local derives.

use crate::control::submit;
use crate::control_emission::{choose, pick};
use crate::events::Template;
use crate::{
    census::Census,
    expr::{self, Scope},
    plan::Plan,
    projection::styles::{css_name, disposition, Disposition, Printer},
    resource::quote,
    visit_writes::finite_writes,
};
use exact_core_engine::style_snapshot::SsrOccurrence;
use exact_kernel_style::StyleId;
use exact_plan::{BindingsRow, Code, ComponentUsesId, DerivesId, Opcode, TypeKind};

/// Format a numeric or tint binding that reads a component prop.
pub(crate) fn dynamic_style(
    plan: &Plan,
    b: &BindingsRow,
    scope: &Scope,
    leaf: &mut impl FnMut(&exact_plan::Value) -> Result<String, String>,
) -> Result<Option<String>, String> {
    let Some((def, start, len, _)) = scope.component_def else {
        return Ok(None);
    };
    let Some(style_id) = StyleId::from_bit(u32::from(b.id)) else {
        return Ok(None);
    };
    let Disposition::Print(printer) = disposition(style_id) else {
        return Ok(None);
    };
    match printer {
        // A numeric prop can feed a string like `25%`. Let the checked length
        // printer keep the expression's unit, just as it does for an inline use.
        Printer::Length if crate::bindings::styles::numeric(b).is_some() => return Ok(None),
        Printer::Px | Printer::Length | Printer::Number | Printer::Percent => {}
        _ if style_id == StyleId::TextColor => {}
        _ => return Ok(None),
    }
    let ops = crate::plan::decode(plan, b.expr).map_err(|e| format!("{e:?}"))?;
    if style_id == StyleId::TextColor {
        let [load, ret] = ops.as_slice() else {
            return Ok(None);
        };
        if load.op != Opcode::LoadDerive || ret.op != Opcode::Return {
            return Ok(None);
        }
        let prop = load.args[0] as u32;
        if !(start..start + len).contains(&prop)
            || plan.type_(plan.derive(DerivesId(prop)).ty).kind != TypeKind::String
        {
            return Ok(None);
        }
        return svg_tint_style(plan, def, prop - start, leaf);
    }
    let reads_numeric_prop = ops.iter().any(|i| {
        i.op == Opcode::LoadDerive
            && plan
                .derives
                .get(i.args[0] as usize)
                .is_some_and(|d| plan.type_(d.ty).kind == TypeKind::Number)
    });
    if !reads_numeric_prop {
        return Ok(None);
    }
    let (value, literal_length_arms) = expr::lower_with_literal_length_arms(plan, b.expr, scope)?;
    if matches!(printer, Printer::Px | Printer::Length) && literal_length_arms {
        return expr::finite(plan, b.expr, scope, leaf).map(|(css, _)| Some(css));
    }
    let prop = css_name(style_id);
    let expr = match printer {
        Printer::Px | Printer::Length => {
            format!("'{prop}:'+(({value})===0?'0':({value})+'px')+';'")
        }
        Printer::Percent => format!("'{prop}:'+({value})+'%;'"),
        Printer::Number => format!("'{prop}:'+({value})+';'"),
        _ => unreachable!(),
    };
    Ok(Some(expr))
}

/// Format each possible tint once. The caller still passes the original string
/// because other bindings in the same body can also read the prop.
fn svg_tint_style(
    plan: &Plan,
    def: u32,
    index: u32,
    leaf: &mut impl FnMut(&exact_plan::Value) -> Result<String, String>,
) -> Result<Option<String>, String> {
    let mut colors = std::collections::BTreeMap::new();
    for u in plan.component_uses.iter().filter(|u| u.def.0 == def) {
        let arg = u
            .args
            .iter()
            .nth(index as usize)
            .ok_or("missing tint argument")?;
        expr::finite(
            plan,
            plan.arg(arg).expr,
            &Scope::at_use(plan, u),
            &mut |v| {
                let key = quote(v.as_str().ok_or("expected a string tint")?);
                if let std::collections::btree_map::Entry::Vacant(entry) = colors.entry(key) {
                    entry.insert(leaf(v)?);
                }
                Ok(String::new())
            },
        )?;
    }
    Ok(match colors.len() {
        0 => None,
        1 => colors.into_values().next(),
        _ => {
            let entries =
                crate::resource::comma(colors.into_iter().map(|(k, css)| format!("{k}:{css}")));
            Some(format!("({{{entries}}}[$p[{index}]])"))
        }
    })
}

/// Each render of an instance registers its def's timers with the page clock
/// (`component_def_timers`, `clock-instances.js`): the clock reads each gate, key and
/// delay before the turn commits and arms the instance's row as it arms the root's.
fn def_timers(
    body: &str,
    plan: &Plan,
    def: exact_plan::ComponentDefsId,
    scope: &Scope,
    census: &mut Census,
) -> Result<String, String> {
    let Some(row) = plan.component_def_timers.iter().find(|r| r.def == def) else {
        return Ok(format!("return {body}"));
    };
    let &(owner, _) = plan
        .local_slots(plan.component_def(def).arm)
        .first()
        .ok_or("a def's timers need its local state")?;
    let mut out = String::new();
    let mut places = String::new();
    for index in row.timers.start..row.timers.start + row.timers.len {
        let t = &plan.timers[index as usize];
        let site = format!("def_timer:{index}");
        let mut action_scope = scope.clone();
        action_scope.ordered = true;
        action_scope.timer_clock = crate::admission::clock::reads(plan, plan.action(t.action).body);
        let sample =
            crate::admission::clock::action_sample(plan, action_scope.timer_clock, t.frame);
        let gate = if t.gated {
            census.expression(plan, t.gate, scope, &format!("{site}:gate"))
        } else {
            "true".into()
        };
        let key = if t.keyed {
            census.expression(plan, t.key, scope, &format!("{site}:key"))
        } else {
            "true".into()
        };
        let (interval, delay) = match plan.delay_for_timer(exact_plan::TimersId(index)) {
            _ if t.frame => ("Infinity".into(), "null".into()),
            Some(code) if t.interval_ms == 0 => {
                let delay = census.expression(plan, code, scope, &format!("{site}:delay"));
                let delay = if t.once {
                    delay
                } else {
                    format!("clockInterval({delay})")
                };
                ("0".into(), format!("()=>{delay}"))
            }
            _ => (t.interval_ms.to_string(), "null".into()),
        };
        let action = census.action_expression(plan, t.action, &action_scope, &site);
        let name = quote(&format!(
            "{}.{}",
            plan.component_name(def),
            plan.str(t.name)
        ));
        // A child in the body mounts after this instance. Hold its place in the order.
        places.push_if(
            plan.component_def_timers.len() > 1,
            &format!("clockDraft.has(k+':t{index}')||clockDraft.set(k+':t{index}');"),
        );
        out.push_str(&format!(
            "clockTask($o,k+':t{index}',{name},{interval},{},{},()=>({gate})?[{key}]:null,{delay},()=>{{{sample}{action}}});",
            !t.once && !t.frame,
            t.frame
        ));
    }
    // The body initializes local state, including initializers that read props.
    Ok(format!(
        "{places}const $view={body};const $o=routeLocal({owner},k).identity;{out}return $view"
    ))
}

/// Emit one curried action-prop callback for a `component_use_actions` row.
///
/// The callback runs inside the caller's existing `turn(...)` started by the child's event
/// handler (so nested turns are never opened) and receives any remaining parameters from
/// the child (`p<k>, ...`), then the event when a callback acts on it.
fn emit_action_prop_arg(
    plan: &Plan,
    act_id: exact_plan::ComponentUseActionsId,
    use_id: ComponentUsesId,
    index: usize,
    scope: &Scope,
    census: &mut Census,
) -> String {
    let ua = plan.component_use_action(act_id);
    let target = plan.action(ua.target);
    let site = format!("use_action:{}:{index}", use_id.0);
    let curried_count = ua.curried.len as usize;
    let total_params = target.params.len as usize;
    let remaining = total_params.saturating_sub(curried_count);
    let rem_params: Vec<String> = (0..remaining)
        .map(|i| format!("p{}", curried_count + i))
        .collect();
    // The handler that calls the prop refuses an event that cannot be acted on.
    let event = |action| crate::commands::callback_event(plan, action, None).unwrap_or_default();
    let acts = event(ua.target);
    // A key handler leaves the event to a prop that acts on it for some use. The callback of
    // another use stops the key, as the handler does by itself.
    let prop = plan
        .def_frame(plan.component_use(use_id).def)
        .map(|frame| exact_plan::ActionsId(frame.action_props.start + index as u32));
    let stops = acts.is_none() && prop.and_then(event).is_some();
    let event = acts.clone().or_else(|| stops.then(|| "e".to_owned()));
    let mut curried_vals = Vec::with_capacity(curried_count);
    // The caller evaluates every argument before it checks one.
    let mut checks = String::new();
    for (ci, arg_id) in ua.curried.iter().enumerate() {
        let expr: Code = plan.arg(arg_id).expr;
        let arg_site = format!("{site}:c{ci}");
        let mut expr_scope = scope.clone();
        expr_scope.ordered = true;
        let mut val = census.expression(plan, expr, &expr_scope, &arg_site);
        if let Some(param) = target.params.iter().nth(ci) {
            let place = finite_writes::Site::Argument(expr);
            if let Some(check) = finite_writes::argument_check(plan, ua.target, param, place) {
                let name = quote(plan.str(plan.param(param).name));
                if curried_count == 1 {
                    val = format!("{check}({val},{name})");
                } else {
                    checks.push_str(&format!("{check}(p{ci},{name});"));
                }
            }
        }
        curried_vals.push(val);
    }
    let call_body =
        if let Some((_caller_def, caller_action_idx)) = plan.component_action_prop(ua.target) {
            let mut passed = Vec::with_capacity(curried_count + remaining);
            for ci in 0..curried_count {
                passed.push(format!("p{ci}"));
            }
            passed.extend(rem_params.iter().cloned().chain(acts));
            format!("$f[{caller_action_idx}]({});", passed.join(","))
        } else {
            let mut action_scope = scope.clone();
            action_scope.ordered = true;
            action_scope.callback_event = acts.is_some();
            census.action_expression(plan, ua.target, &action_scope, &site)
        };
    for (index, param) in target.params.iter().enumerate().skip(curried_count) {
        let place = finite_writes::Site::Passed(act_id.0, index);
        if let Some(check) = finite_writes::argument_check(plan, ua.target, param, place) {
            let name = quote(plan.str(plan.param(param).name));
            checks.push_str(&format!("{check}(p{index},{name});"));
        }
    }
    let mut inner = checks + &call_body;
    if stops {
        let targets = plan.action_targets(vec![ua.target]);
        let runs = |handler: exact_plan::HandlersId| {
            let heard = plan.action_targets(vec![plan.handler(handler).action]);
            targets.iter().any(|target| heard.contains(target))
        };
        // A focus event goes on to an element around this one that reads `within`, and a press
        // to each element around it.
        let mut handlers = (0..plan.handlers.len() as u32).map(exact_plan::HandlersId);
        let stop = if plan.focus_paths().iter().any(|id| runs(*id)) {
            "e?.key&&e.stopPropagation();"
        } else if handlers
            .any(|id| crate::events::stop(plan.handler(id).event).is_empty() && runs(id))
        {
            "/r(down|up)$/.test(e?.type)||e?.stopPropagation();"
        } else {
            "e?.stopPropagation();"
        };
        inner.insert_str(0, stop);
    }
    for (ci, val) in curried_vals.into_iter().enumerate().rev() {
        inner = format!("((p{ci})=>{{{inner}}})({val});");
    }
    let params: Vec<_> = rem_params.into_iter().chain(event).collect();
    let callback = format!("({})=>{{{inner}}}", params.join(","));
    if let Some(test) = plan.event_field_read(ua.target, crate::events::WITHIN) {
        format!("Object.assign({callback},{{within:{test}}})")
    } else {
        callback
    }
}

/// The fill reads state in its caller. Replace the innermost use with the outlet so that
/// state lookup finds the caller and repeated outlets still have distinct keys.
pub(crate) fn fill_key(plan: &Plan, census: &mut Census, scope: &Scope, slot: usize) -> String {
    if !plan.keyed_fills().contains(&plan.component_slots[slot].def) {
        return String::new();
    }
    if !scope.qualified_keys {
        return format!("k+':s{slot}'");
    }
    let fill = census.view_functions.declare(
        "k,i",
        "const p=JSON.parse(k);p[p.findLastIndex(s=>s[0]==='u')]=['s',i];return JSON.stringify(p)",
    );
    format!("{fill}(k,{slot})")
}

pub(crate) fn qualified_path<'a>(
    plan: &Plan,
    steps: impl Iterator<Item = SsrOccurrence<'a>>,
) -> String {
    let path = crate::resource::comma(steps.filter_map(|step| qualified_step(plan, step)));
    crate::control_emission::optional(!path.is_empty(), || format!("[{path}]"))
}

/// Match the factory and `fill_key` when the document publishes qualified keys.
fn qualified_step(plan: &Plan, step: SsrOccurrence<'_>) -> Option<String> {
    match step {
        SsrOccurrence::Component(id) => Some(format!(r#"["u",{}]"#, id.0)),
        SsrOccurrence::Row(region, key, ordinal) => {
            let key = crate::resource::row_key(key);
            Some(serde_json::to_string(&(region.0, format!("{key}:{ordinal}"))).unwrap())
        }
        SsrOccurrence::Fill(slot, shown) => plan
            .keyed_fills()
            .contains(&plan.component_slot(slot).def)
            .then(|| {
                let outlet = format!(r#"["s",{}]"#, slot.0);
                let tail = shown
                    .into_iter()
                    .skip(1)
                    .filter_map(|s| qualified_step(plan, s));
                crate::resource::comma(std::iter::once(outlet).chain(tail))
            }),
    }
}

/// Emit one `component_uses` call site (`<= 96 B` for typical pure-display uses) with
/// JSON-structured occurrence keys when `scope.qualified_keys` is active.
pub(crate) fn emit_use_call(
    plan: &Plan,
    use_id: ComponentUsesId,
    scope: &Scope,
    census: &mut Census,
    split: bool,
    mut emit_body: impl FnMut(
        &Plan,
        exact_plan::ArmsId,
        &mut Census,
        &Scope,
        bool,
    ) -> Result<String, String>,
) -> Result<String, String> {
    let u = plan.component_use(use_id);
    let def = plan.component_def(u.def);
    let df = plan.def_frame(u.def);
    let uf = plan.use_frame(use_id);
    let idx = u.def.0;
    let factory = format!("_c{idx}");
    let has_props = !def.props.is_empty();
    let has_actions = df.is_some_and(|f| !f.action_props.is_empty());
    let has_slot = plan.component_slots.iter().any(|sl| sl.def == u.def);
    // The declaration and every call use the same three optional arguments.
    if census.emitted_component_defs.insert(idx) {
        let carrier_region = plan.arm(def.arm).region.0;
        let mut def_scope = Scope::default();
        def_scope.turns = scope.turns;
        def_scope.flat = scope.flat;
        def_scope.instances = scope.instances || df.is_some_and(|f| f.slots.len > 0);
        def_scope.qualified_keys = scope.qualified_keys;
        def_scope.guarded_resource = scope.guarded_resource;
        def_scope.component_def = Some((idx, def.props.start, def.props.len, carrier_region));
        def_scope.component_def_has_actions = has_actions;
        def_scope.component_def_has_slot = has_slot;
        // Push the carrier region frame so `owner_frames` / `scope.owner()` finds `def.arm`.
        def_scope = def_scope.with(None, None, false).in_region(carrier_region);

        // Emit def-local derives (if any) as local `const _d<k>=...;` bindings or lazy thunks
        // when read inside the body; expressions evaluate them via `expr::lower` in `def_scope`.
        let body = emit_body(plan, def.arm, census, &def_scope, split)?;
        let body = def_timers(&body, plan, u.def, &def_scope, census)?;
        let mut params = String::from("k");
        params.push_if(has_props, ",$p");
        params.push_if(has_actions, ",$f");
        params.push_if(has_slot, ",$s");
        for role in submit::parameters(plan, idx) {
            params.push(',');
            params.push_str(role.parameter());
        }
        census
            .view_functions
            .declare_named(&factory, &params, &body);
    }
    let key_expr = if !scope.qualified_keys {
        format!("k+':u{}'", use_id.0)
    } else if !census.development
        && plan.router.is_none()
        && plan.caller_arm(u).is_none()
        && plan.keyed_fills().is_empty()
    {
        format!(r#"'[["u",{}]]'"#, use_id.0)
    } else {
        format!(
            "JSON.stringify([...JSON.parse(k||'[]'),['u',{}]])",
            use_id.0
        )
    };
    let mut call_args = vec![key_expr];
    if has_props {
        let args = crate::resource::comma(u.args.iter().enumerate().map(|(i, arg)| {
            let site = format!("use:{}:{i}", use_id.0);
            let code = plan.arg(arg).expr;
            let value = census.expression(plan, code, scope, &site);
            // A route template can travel without this view's declarations.
            if !census.development
                && plan.router.is_none()
                && value.starts_with(['"', '['])
                && exact_plan::bytecode::instructions(plan.code(code)).all(|i| {
                    i.is_ok_and(|i| {
                        matches!(
                            i.op,
                            Opcode::Str
                                | Opcode::Bool
                                | Opcode::Number
                                | Opcode::List
                                | Opcode::Return
                        )
                    })
                })
            {
                census.view_functions.literal(&value)
            } else {
                value
            }
        }));
        call_args.push(format!("[{args}]"));
    }
    if has_actions {
        let ids = uf.into_iter().flat_map(|f| f.action_args.iter());
        let actions = crate::resource::comma(
            ids.enumerate()
                .map(|(i, id)| emit_action_prop_arg(plan, id, use_id, i, scope, census)),
        );
        call_args.push(format!("[{actions}]"));
    }
    if has_slot {
        let slot_expr = match uf.and_then(|f| f.slot_arm) {
            Some(slot_arm) => {
                // Evaluate slot fill in the caller's lexical scope (preserving caller `$p`/`$a`/`$s`
                // and item bindings) and hoist to a top-level view function when `scope.flat` is
                // active so nested closures never accumulate across deep slot-wrapper chains.
                let slot_body = emit_body(plan, slot_arm, census, scope, split)?;
                let param = choose(plan.keyed_fills().contains(&u.def), "k", "()");
                if scope.flat {
                    let env = crate::shapes::environment(plan, scope);
                    let params = crate::resource::comma(
                        std::iter::once("k").chain(env.iter().map(String::as_str)),
                    );
                    let helper = census
                        .view_functions
                        .declare(&params, &format!("return {slot_body}"));
                    format!("{param}=>{helper}({params})")
                } else {
                    format!("{param}=>{slot_body}")
                }
            }
            None => "null".into(),
        };
        call_args.push(slot_expr);
    }
    for role in submit::parameters(plan, idx) {
        call_args.push(submit::argument(
            plan,
            use_id,
            role,
            census.fragment.as_deref(),
        ));
    }
    let call = format!("{factory}({})", call_args.join(","));
    if let Some(depth) = crate::routes::split::visit_depth(plan, u).filter(|_| split) {
        let visit = scope.row_item(plan, depth).ok_or("missing split visit")?;
        let pane = census.view_functions.declare(
            "id,rows",
            &format!(
                "const top=id===routeTop()[0];return rows.map(row=>({{...row,inert:!top,attrs:{{{}...row.attrs,'data-route-top':top,'data-exact-visit':id}}}}))",
                pick(crate::output::page_in_flow(plan), "style:'',")
            ),
        );
        return Ok(format!("...{pane}({visit}[0],{call})"));
    }
    Ok(format!("...{call}"))
}

#[cfg(test)]
#[path = "../tests/support/component_dom.rs"]
pub(crate) mod component_dom;
#[cfg(test)]
#[path = "component_factories_tests.rs"]
mod length_tests;

#[cfg(test)]
#[path = "component_factories_unit_tests.rs"]
pub(crate) mod tests;
