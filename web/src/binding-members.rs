//! Covered views observe membership without evaluating their DOM bindings.
use crate::{
    expr::{lower, Scope},
    plan::Plan,
};
use exact_core_eval::{lower as lower_eval, run};
use exact_plan::{ArmsId, Code, NodesId, NodesRow, Opcode, RegionKind, RegionsId, Stdlib, Value};
use std::collections::BTreeMap;

#[derive(Default)]
pub(super) struct Membership {
    pub codes: Vec<Code>,
    pub collection: bool,
    pub visit: Option<(RegionsId, u64)>,
    pub arms: BTreeMap<String, Vec<Code>>,
    pub deeper: bool,
}

pub(super) fn visit(plan: &Plan, node: &NodesRow, scope: &Scope) -> Option<(RegionsId, u64)> {
    let key = crate::plan::first_prop(plan, node, exact_kernel_style::PropId::NavigationKey)?;
    let depth = crate::route_scroll::entry_depth(plan, key.expr)?;
    let region = scope.frame_region(depth)?;
    crate::route_scroll::entries(plan, region, false).map(|_| (region, depth))
}

// A guard over the enclosing visit name can eliminate an arm from that
// visit's inputs. Other guards keep both arms and their original evaluation.
fn name_guard(plan: &Plan, code: Code, scope: &Scope, visit: RegionsId) -> Option<usize> {
    use Opcode::{
        BindLocal, Bool, DropLocal, Eq, Field, Jump, JumpIfFalse, LoadItem, LoadLocal, Ne, Not,
        Pop, Return, Str,
    };
    let mut ops = exact_plan::bytecode::instructions(plan.code(code)).map(Result::unwrap);
    let mut depth = None;
    while let Some(op) = ops.next() {
        match op.op {
            LoadItem
                if scope.frame_region(op.args[0]) == Some(visit)
                    && ops
                        .next()
                        .is_some_and(|field| field.op == Field && field.args[0] == 1) =>
            {
                depth = Some(op.args[0] as usize);
            }
            BindLocal | DropLocal | LoadLocal | Bool | Str | Eq | Ne | Not | Jump | JumpIfFalse
            | Pop | Return => {}
            Opcode::Call if op.args[0] == Stdlib::StartsWith as u64 => {}
            _ => return None,
        }
    }
    depth
}

pub(super) fn visit_codes<'a>(
    plan: &'a Plan,
    node: NodesId,
    visit: RegionsId,
) -> impl Iterator<Item = (&'a str, Vec<Code>)> + 'a {
    plan.routes.iter().map(move |route| {
        let name = plan.str(route.name);
        let selected = |arm| {
            let region = plan.region(plan.arm(arm).region);
            let answer = (|| {
                if region.kind != RegionKind::When {
                    return None;
                }
                let outer = Scope::at_arm(plan, region.arm?);
                let depth = name_guard(plan, region.subject, &outer, visit)?;
                visit_answer(plan, region.subject, depth, name)
            })();
            answer.is_none_or(|yes| yes == (region.arms.iter().next() == Some(arm)))
        };
        let (mut codes, _) =
            super::Reads::View(&selected).collect(plan, Some(node), plan.node(node).arm);
        codes.extend(super::node_inputs(plan, node));
        (name, codes)
    })
}

fn visit_answer(plan: &Plan, code: Code, depth: usize, name: &str) -> Option<bool> {
    let steps = lower_eval(plan.code(code)).ok()?;
    let item = Value::record(vec![Value::Unit, Value::str(name)]);
    let mut scope = super::ConstantScope {
        item: Some((u16::try_from(depth).ok()?, item)),
        ..Default::default()
    };
    match run(&steps, plan, &mut scope).ok()? {
        Value::Bool(yes) => Some(yes),
        _ => None,
    }
}

// A guard without members can disappear only if it cannot refuse or read an owned slot.
fn simple_guard(plan: &Plan, code: Code) -> bool {
    exact_plan::bytecode::instructions(plan.code(code)).all(|i| {
        let i = i.unwrap();
        match i.op {
            Opcode::LoadSlot => plan.slots[i.args[0] as usize].owner.is_none(),
            Opcode::Bool
            | Opcode::Number
            | Opcode::Str
            | Opcode::LoadItem
            | Opcode::LoadIndex
            | Opcode::Eq
            | Opcode::Ne
            | Opcode::Not
            | Opcode::Return => true,
            _ => false,
        }
    })
}

pub(super) fn tree(
    plan: &Plan,
    parent: Option<NodesId>,
    arm: Option<ArmsId>,
    scope: &Scope,
    membership: &mut Membership,
) -> Result<Vec<String>, String> {
    let mut rows = Vec::new();
    if let (None, Some(arm)) = (parent, arm) {
        for (i, _) in plan.local_slots(arm) {
            rows.push(format!("'l|[{i},'+k+']'"));
        }
    }
    for (id, _) in plan
        .nodes_at(parent, arm)
        .filter(|(_, n)| crate::regions::included(plan, n.parent, n.arm))
    {
        if plan
            .facts
            .shapes
            .get()
            .is_some_and(|shapes| shapes.site(id).is_some())
            || crate::list_window::pitch(plan, NodesId(id as u32)).is_some_and(|w| w.lazy)
        {
            continue;
        }
        let site = NodesId(id as u32);
        rows.extend(tree(plan, Some(site), arm, scope, membership)?);
    }
    let joined = scope.uses_route_frames(plan);
    let indexed = crate::expr::indexed(plan);
    let frame = |body: Option<&str>, value: &str, index: &str| {
        let Some(body) = body else { return "[]".into() };
        // A body that reads no row needs no frame.
        let joined = joined && body.contains("items");
        if joined && indexed {
            format!("((items)=>{body})([{value},{index},...items])")
        } else if joined {
            format!("((items)=>{body})([{value},...items])")
        } else {
            body.to_owned()
        }
    };
    for (id, region) in plan
        .regions_at(parent, arm)
        .filter(|(_, r)| crate::regions::included(plan, r.parent, r.arm))
    {
        let subject = match plan.baked_arms().get(&RegionsId(id as u32)) {
            Some(&branch) => (branch == 0).to_string(),
            None => lower(plan, region.subject, scope)?,
        };
        let v = scope.next(joined);
        let x = indexed.then(|| format!("x{}", v.trim_start_matches('v')));
        let mut arms = Vec::new();
        let guard = membership
            .visit
            .filter(|_| region.kind == RegionKind::When)
            .and_then(|(visit, shell_depth)| {
                let (depth, name, true) = crate::plan::visit_comparison(plan, region.subject)?
                else {
                    return None;
                };
                (scope.frame_region(depth) == Some(visit)).then_some(())?;
                let row = plan
                    .routes
                    .iter()
                    .find(|row| u64::from(row.name.0) == name)?;
                membership.deeper |= depth != shell_depth;
                (depth == shell_depth).then(|| crate::resource::quote(plan.str(row.name)))
            });
        for (n, arm) in region.arms.iter().enumerate() {
            if !plan.baked_arm(arm)
                || plan
                    .route_arm(id as u32)
                    .is_some_and(|selected| selected != n)
            {
                arms.push(None);
                continue;
            }
            let inner = scope.clone().in_arm(plan, arm);
            let start = membership.codes.len();
            let body = tree(plan, None, Some(arm), &inner, membership)?;
            if let Some(guard) = guard
                .as_ref()
                .filter(|_| n == 0 && membership.codes.len() > start)
            {
                let branch = membership.arms.entry(guard.clone()).or_default();
                branch.extend(membership.codes.drain(start..));
            }
            arms.push((!body.is_empty()).then(|| format!("[{}]", body.join(","))));
        }
        let a = arms.first().and_then(Option::as_deref);
        let b = arms.get(1).and_then(Option::as_deref);
        let empty = region.kind != RegionKind::Each && a.is_none() && b.is_none();
        if empty && (guard.is_some() || simple_guard(plan, region.subject)) {
            continue;
        }
        membership.codes.push(region.subject);
        let value = match region.kind {
            // Keep the subject for refusals and local ownership.
            _ if empty => format!("({subject},[])"),
            RegionKind::When => format!("({subject}?{}:{})", a.unwrap_or("[]"), b.unwrap_or("[]")),
            RegionKind::Match => format!(
                "(({v})=>{v}===null?{}:{})({subject})",
                b.unwrap_or("[]"),
                frame(a, &v, "undefined")
            ),
            RegionKind::Each => {
                membership.codes.push(region.key);
                membership.collection = true;
                let key = crate::resource::key_expr(
                    plan,
                    region.key,
                    &scope.with(Some(v.clone()), x.clone(), false),
                )?;
                let (subject, row) = if let Some(x) = x {
                    (format!("{subject}.map((v,i)=>[v,i])"), format!("[{v},{x}]"))
                } else {
                    (subject, v.clone())
                };
                // Only a key that reads the row itself can drop the joined frame.
                let key = if joined && key == "items[0]" {
                    v
                } else {
                    frame(Some(&key), "v", "x")
                };
                // Extend the encoded path once. A leaf needs no child frame.
                // Inside another list the path already holds that list's row.
                let nested = plan
                    .lexical_arms(region.arm)
                    .iter()
                    .any(|&(_, outer)| plan.region(outer).kind == RegionKind::Each);
                let owner = if nested {
                    "k.slice(0,-1)+','"
                } else {
                    "(k?.length>2?k.slice(0,-1)+',':'[')"
                };
                let path = format!("{owner}+JSON.stringify([{id},key])+']'");
                let emit = match a {
                    None | Some("[]") => format!("['p|'+{path}]"),
                    Some(a) => {
                        let body = format!("['p|'+k,...{a}]");
                        if joined && indexed {
                            format!("((items,k)=>{body})([v,x,...items],{path})")
                        } else if joined {
                            format!("((items,k)=>{body})([v,...items],{path})")
                        } else {
                            format!("(k=>{body})({path})")
                        }
                    }
                };
                let read = if indexed {
                    format!("({row})=>{key}")
                } else {
                    format!("{row}=>{key}")
                };
                format!("each({subject},{read},({row},key)=>{emit})")
            }
        };
        rows.push(format!("...{value}"));
    }
    Ok(rows)
}
