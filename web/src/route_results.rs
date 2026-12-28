//! A routed picker returns a value to the visit that opened it (LLP 1212 D2).
//!
//! The page keeps each receiver in memory under the ids of its two visits, so a reload and a
//! second tab have none. The history entry holds only the ids.
use crate::{
    census::Census, events::Template, expr::Scope, plan::Plan, visit_writes::finite_writes,
};
use exact_plan::{ActionsId, ArmsId, Code, Opcode, RouteResultsRow, Stdlib, StrId};
use std::collections::BTreeSet;

fn row<'p>(plan: &'p Plan, action: ActionsId) -> Option<&'p RouteResultsRow> {
    let rows = &plan.route_results;
    let at = rows.binary_search_by_key(&action.0, |row| row.action.0);
    at.ok().map(|at| &rows[at])
}

/// The code that an action body runs for its result: the returned value, or the receiver.
pub(crate) fn codes(plan: &Plan, body: Code, out: &mut Vec<Code>) {
    for row in &plan.route_results {
        if plan.action(row.action).body == body {
            out.extend(row.args.iter().map(|id| plan.arg(id).expr));
            out.extend(row.receiver.map(|id| plan.action(id).body));
        }
    }
}

/// Note the receiver of a push, or the value of a back, before the action moves the router.
pub(crate) fn note(
    plan: &Plan,
    census: &mut Census,
    action: ActionsId,
    scope: &Scope,
    site: &str,
) -> String {
    let Some(row) = row(plan, action) else {
        return String::new();
    };
    let items = scope.row_items(plan).join(",");
    let Some(receiver) = row.receiver else {
        let values = row.args.iter().map(|id| plan.arg(id).expr);
        let values: String = values
            .map(|code| census.expression(plan, code, scope, site))
            .collect();
        return format!("routeResult={{items:[{items}],value:{values}}};");
    };
    let own = scope.for_another_action();
    let mut body = String::new();
    for param in plan.action(receiver).params.iter() {
        let place = finite_writes::Site::Result(receiver.0);
        if let Some(check) = finite_writes::argument_check(plan, receiver, param, place) {
            let name = crate::resource::quote(plan.str(plan.param(param).name));
            body.push_str(&format!("{check}(p0,{name});"));
        }
    }
    body.push_str(&census.action_expression(plan, receiver, &own, site));
    // The compiler admits a receiver only if it writes the editor's own state.
    let write = plan.action(receiver).writes.iter().next();
    let slot = write.map(|id| plan.write(id).slot.0);
    let slot = slot.and_then(|id| crate::resource::slots(plan).binary_search(&id).ok());
    let draft = slot.map_or("null".into(), |slot| format!("routeDraft({slot},k)"));
    format!("routeResult={{items:[{items}],draft:{draft},receive:p0=>{{{body}}}}};")
}

/// Pair the two visits before the guards run, so that a page which a guard shows instead is no
/// picker. Deliver after them, inside the turn, and undo it with the turn.
///
/// A receiver lasts while its picker stands directly above its editor, and while the page holds the
/// state that `routeDraft` names. State that is kept for the visit outlives the editor's page and
/// has no such name. As in the engine, only the visit on top can open a picker or return: in a split
/// or a hand-written stack, a page below it can still act.
pub(crate) fn wire(plan: &Plan, runtime: &mut String) -> Result<(), String> {
    if plan.route_results.is_empty() {
        return Ok(());
    }
    runtime.before(
        "/*guard.enforce*/",
        "if(routeResult)routeResultMove(saved.navigation);",
    )?;
    runtime.after(
        "/*guard.enforce*/",
        "if(routeResult||routeReceivers.length)routeResults();",
    )?;
    runtime.before(
        "/*guard.save*/",
        "receivers:(routeResult=null,routeReceivers),",
    )?;
    runtime.before("/*guard.restore*/", "routeReceivers=saved.receivers;")?;
    runtime.push_script(include_str!("route-results.js"));
    Ok(())
}

/// A set of route names, or `None` where the build cannot tell.
type Routes = Option<BTreeSet<StrId>>;

/// The receivers that can take what this back returns: those of the pushes that open a route on
/// which the back runs. The visit on top keeps its route for as long as it has its id.
pub(crate) fn receivers(plan: &Plan, back: ActionsId) -> BTreeSet<ActionsId> {
    let runs = runs_on(plan, back);
    let meets = |opens: Routes| match (&runs, opens) {
        (Some(runs), Some(opens)) => !runs.is_disjoint(&opens),
        _ => true,
    };
    let pushes = plan.route_results.iter();
    pushes
        .filter_map(|row| Some((row.receiver?, plan.action(row.action).body)))
        .filter(|&(_, push)| meets(opens(plan, push)))
        .map(|(receiver, _)| receiver)
        .collect()
}

/// The routes on which a handler or a component argument can run this action.
fn runs_on(plan: &Plan, action: ActionsId) -> Routes {
    let mut scheduled = (plan.timers.iter().map(|t| t.action))
        .chain(plan.external_actions())
        .chain(plan.eventless_actions())
        .chain(plan.facts.replies.actions());
    if scheduled.any(|other| other == action) {
        return None;
    }
    let handled = plan.nodes.iter().filter(|node| {
        let mut handlers = node.handlers.iter();
        handlers.any(|id| plan.handler(id).action == action)
    });
    let passed = plan.component_use_frames.iter().filter(|frame| {
        let mut passed = frame.action_args.iter();
        passed.any(|id| plan.component_use_action(id).target == action)
    });
    let passed = passed.map(|frame| plan.caller_arm(plan.component_use(frame.use_id)));
    let mut pending: Vec<_> = handled.map(|node| node.arm).chain(passed).collect();
    let mut seen = BTreeSet::new();
    let mut routes = BTreeSet::new();
    while let Some(arm) = pending.pop() {
        let arms = plan.lexical_arms(Some(arm?));
        if let Some(route) = guarded_route(plan, &arms) {
            routes.insert(route);
            continue;
        }
        // The body of a shared component shows on the routes of its uses.
        let root = arms.last()?.0;
        let def = plan.component_defs.iter().position(|def| def.arm == root)?;
        if seen.insert(def) {
            let uses = plan.component_uses.iter();
            let uses = uses.filter(|site| site.def.0 as usize == def);
            pending.extend(uses.map(|site| plan.caller_arm(site)));
        }
    }
    // No caller found is no proof that there is none.
    (!routes.is_empty()).then_some(routes)
}

/// The route that `visit.name == "route"` around these arms requires, in the only loop over visits.
fn guarded_route(plan: &Plan, arms: &[(ArmsId, exact_plan::RegionsId)]) -> Option<StrId> {
    let visits = |&(_, region): &(_, _)| crate::route_scroll::entries(plan, region, false);
    let mut loops = (0..arms.len()).filter(|&at| visits(&arms[at]).is_some());
    let visit = loops.next().filter(|_| loops.next().is_none())?;
    arms[..visit]
        .iter()
        .enumerate()
        .find_map(|(at, &(arm, region))| {
            let region = plan.region(region);
            if region.kind != exact_plan::RegionKind::When {
                return None;
            }
            let (depth, name, equal) = crate::plan::visit_comparison(plan, region.subject)?;
            let taken = region.arms.iter().nth(usize::from(!equal)) == Some(arm);
            (taken && at + 1 + depth as usize == visit).then_some(StrId(name as u32))
        })
}

/// Stands in an address for a text that fills one path segment, and for one that can hold more.
const SEGMENT: char = '\0';
const UNKNOWN: char = '\u{1}';

/// The routes that a push can open.
fn opens(plan: &Plan, push: Code) -> Routes {
    let address = address(plan, push)?;
    let path = address.split(['?', '#']).next()?;
    if !path.starts_with('/') || path.contains(UNKNOWN) {
        return None;
    }
    let routes = plan.routes.iter();
    // A route with `pages=` leaves its other addresses to a redirect or to the not-found route.
    // The page that a guard shows instead is no picker (see `wire`).
    let opened = routes.filter(|row| row.notfound || may_match(plan.str(row.pattern), path));
    let redirects = plan.redirects.iter();
    let redirected = redirects.filter(|row| may_match(plan.str(row.from_pattern), path));
    let redirected = redirected.map(|row| plan.route(row.to_route));
    Some(opened.chain(redirected).map(|row| row.name).collect())
}

fn may_match(pattern: &str, path: &str) -> bool {
    // Another spelling, such as an escape, can name the same segment.
    let plain = |part: &str| {
        part.chars()
            .all(|c| c.is_ascii_alphanumeric() || "-_".contains(c))
    };
    let parts = |path| str::split(path, '/').filter(|part| !part.is_empty());
    parts(pattern).count() == parts(path).count()
        && parts(pattern)
            .zip(parts(path))
            .all(|(pattern, part)| pattern == part || !plain(pattern) || !plain(part))
}

/// The text that a push gives the router.
fn address(plan: &Plan, push: Code) -> Option<String> {
    let ops = crate::plan::decode(plan, push).ok()?;
    let mut stack = Vec::<String>::new();
    let mut resume = 0;
    for op in &ops {
        if op.pc < resume {
            continue;
        }
        let id = op.args[0];
        let function = (op.op == Opcode::Call).then(|| Stdlib::from_wire(id as u8));
        match (op.op, function.flatten()) {
            (_, Some(Stdlib::Push)) => return stack.pop(),
            (Opcode::Str, _) => stack.push(plan.str(StrId(id as u32)).into()),
            (Opcode::Concat, _) => {
                let end = stack.pop()?;
                stack.last_mut()?.push_str(&end);
            }
            // Both sides of a condition leave one value where the first side jumps to.
            (Opcode::JumpIfFalse | Opcode::JumpIfNone, _) => {
                let other = ops.iter().position(|op| op.pc == id as usize)?;
                let end = ops.get(other.checked_sub(1)?)?;
                (end.op == Opcode::Jump).then_some(())?;
                resume = end.args[0] as usize;
                *stack.last_mut()? = UNKNOWN.into();
            }
            (Opcode::Map | Opcode::Filter, _) => {
                resume = id as usize;
                *stack.last_mut()? = UNKNOWN.into();
            }
            (_, function) => {
                let (arity, produces) = plan.stack_effect(op)?;
                stack.truncate(stack.len().checked_sub(arity)?);
                if produces {
                    let segment = function == Some(Stdlib::EncodeRouteSegment);
                    stack.push(if segment { SEGMENT } else { UNKNOWN }.into());
                }
            }
        }
    }
    None
}
