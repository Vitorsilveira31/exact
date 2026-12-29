//! Proven O(1) scalar-leaf value-binding `kept()` elision.
//!
//! Structural rows rely on `kept()` for `node._row === row` object identity in `patch()`, so
//! structural rows keep exact-equality domination only. Scalar value bindings (text, attribute,
//! and style strings) never carry row identity; eliding `kept()` on proven O(1) scalar leaves
//! eliminates thousands of `bindingCache` / `cacheRefs` / `scopeRetire` entries on dynamic lists
//! while keeping derive calls, resource reads, and non-scalar (recursive list/record) equality
//! cached under `P1`.
use crate::{expr::Scope, plan::Plan};
use exact_plan::{Code, Opcode, Stdlib, TypeKind};

/// Maximum bytecode instruction count for a proven O(1) scalar leaf binding.
const MAX_LEAF_OPS: usize = 32;

pub(crate) enum RowPlan {
    Shared(std::rc::Rc<str>),
    Local(String, Vec<usize>),
}

/// True when a dynamic scalar value binding in `bindings::wrap` should omit `kept()` wrapping.
pub(crate) fn elide_value_binding(
    plan: &Plan,
    code: Code,
    scope: &Scope,
    development: bool,
) -> Result<bool, String> {
    if development {
        return Ok(false);
    }
    if !plan.facts.tx_split && !plan.facts.release_single_session && !plan.resources.is_empty() {
        return Ok(false);
    }
    if let Some(enclosing) = scope.enclosing_kept.as_deref() {
        // A row can compare the entire viewport while this binding reads only its width.
        let norm = if crate::resource::sources::platforms(plan) {
            crate::derive::inputs(plan, code, scope)?
        } else {
            crate::bindings::inputs(plan, vec![code], scope)?
        };
        let key = crate::shapes::inputs(plan, scope, norm);
        if key == enclosing {
            return Ok(true);
        }
    }
    let cached =
        scope.flat && plan.facts.derive_cache.get() && !scope.alternatives && scope.visit.is_none();
    Ok(scalar_leaf(plan, code, cached).is_some())
}

/// Statically prove that `code` executes in bounded O(1) time with zero derive/resource calls
/// and zero recursive composite equality (`equal(listA, listB)`).
pub(crate) fn is_proven_o1_scalar_leaf(plan: &Plan, code: Code) -> bool {
    scalar_leaf(plan, code, false).is_some()
}

fn scalar_leaf(plan: &Plan, code: Code, cached_condition: bool) -> Option<()> {
    let ops = crate::plan::decode(plan, code).ok()?;
    (1..=MAX_LEAF_OPS).contains(&ops.len()).then_some(())?;
    // A flat row already reads the cached condition. Neither literal adds
    // another input, so the choice needs no cache entry of its own.
    if cached_condition && ops[0].op == Opcode::LoadDerive {
        use Opcode as Op;
        let literal = |op| matches!(op, Op::Bool | Op::Number | Op::Str | Op::None);
        let (end, body) = ops[1..].split_last()?;
        let choice = match body {
            // An inlined function can bind its argument to a local.
            [bind, read, inner @ .., drop]
                if bind.op == Op::BindLocal
                    && read.op == Op::LoadLocal
                    && read.args[0] == 0
                    && drop.op == Op::DropLocal =>
            {
                inner
            }
            _ => body,
        };
        if matches!(choice, [branch, yes, jump, no]
            if branch.op == Op::JumpIfFalse && jump.op == Op::Jump && end.op == Op::Return
                && literal(yes.op) && literal(no.op))
        {
            return Some(());
        }
    }
    let mut remaining = MAX_LEAF_OPS - ops.len();

    // Abstract stack tracks whether each value is statically proven to be a primitive scalar
    // (number, bool, string, none, unit). `Eq`/`Ne` require at least one proven scalar operand
    // so composite list/record equality (which lowers to recursive `equal()`) stays cached.
    let mut stack: Vec<bool> = Vec::with_capacity(8);
    let mut locals: Vec<bool> = Vec::new();
    // Pending conditional branches: (saved_locals, saved_stack) for matching `Jump` / join.
    let mut branches: Vec<(Vec<bool>, Vec<bool>)> = Vec::new();
    // A join combines the result of the first branch with the top of the second.
    let mut joins: Vec<(usize, bool)> = Vec::new();

    for ins in &ops {
        while joins.last().is_some_and(|&(end, _)| end <= ins.pc) {
            let (_, yes) = joins.pop()?;
            let no = stack.last_mut()?;
            *no &= yes;
        }
        let id = ins.args[0] as usize;
        match ins.op {
            Opcode::Number
            | Opcode::Bool
            | Opcode::Str
            | Opcode::None
            | Opcode::Unit
            | Opcode::LoadIndex => stack.push(true),
            Opcode::LoadSlot => {
                let slot = plan.slots.get(id)?;
                stack.push(matches!(
                    plan.type_(slot.ty).kind,
                    TypeKind::Number | TypeKind::Bool | TypeKind::String
                ));
            }
            Opcode::LoadItem | Opcode::LoadParam | Opcode::LoadBound => stack.push(false),
            // A record field or an optional payload can be composite.
            Opcode::Field | Opcode::Some | Opcode::Unwrap => *stack.last_mut()? = false,
            Opcode::JumpIfFalse | Opcode::JumpIfNone => {
                (id > ins.pc).then_some(())?;
                if ins.op == Opcode::JumpIfFalse {
                    stack.pop()?;
                } else {
                    stack.last()?;
                }
                branches.push((locals.clone(), stack.clone()));
            }
            Opcode::Jump => {
                let (saved_locals, saved_stack) = branches.pop()?;
                let yes = stack.pop()?;
                (id > ins.pc && stack.len() == saved_stack.len()).then_some(())?;
                locals = saved_locals;
                stack = saved_stack;
                joins.push((id, yes));
            }
            Opcode::Pop => {
                stack.pop()?;
            }
            Opcode::BindLocal => locals.push(stack.pop()?),
            Opcode::LoadLocal => stack.push(*locals.get(id)?),
            Opcode::DropLocal => {
                locals.pop()?;
            }
            Opcode::Return if branches.is_empty() && joins.is_empty() => {}
            op => {
                let arity = if op == Opcode::Call {
                    let function = Stdlib::from_wire(id as u8)?;
                    match function {
                        f if crate::expr::scalar_math(f) => f.arity(),
                        Stdlib::ToString
                        | Stdlib::Length
                        | Stdlib::IsEmpty
                        | Stdlib::ToFixed
                        | Stdlib::FormatDecimal => function.arity(),
                        _ => return None,
                    }
                } else if op == Opcode::CallFn {
                    // Validation restricts the body to numeric operations on arguments.
                    // Count its work at every call, even when several calls share it.
                    let row = plan.functions.get(id)?;
                    for step in exact_plan::bytecode::instructions_of(plan.code_at(row.body)) {
                        step.ok()?;
                        remaining = remaining.checked_sub(1)?;
                    }
                    usize::from(row.arity)
                } else {
                    crate::expr::primitive_arity(op)?
                };
                let base = stack.len().checked_sub(arity)?;
                if matches!(op, Opcode::Eq | Opcode::Ne) && !stack[base..].contains(&true) {
                    return None;
                }
                stack.truncate(base);
                stack.push(true);
            }
        }
    }
    (branches.is_empty() && joins.is_empty()).then_some(())
}

/// A list of scalar text has no per-item state to retire. The containing
/// row owns its one cached expansion. Platform observations also need to
/// skip unchanged subtrees outside the list.
pub(crate) fn passive_lists(plan: &Plan) -> bool {
    use exact_core_regions::template::delivered;
    use exact_kernel_style::NodeType;
    use exact_plan::RegionKind;
    if !plan.facts.release_single_session
        || plan.facts.derive_cache.get()
        || plan.mutations.is_empty()
        || plan.router.is_some()
    {
        return false;
    }
    *plan.facts.passive_lists.get_or_init(|| {
        if !plan.component_uses.is_empty()
            || !plan.resource_pages.is_empty()
            || crate::resource::sources::platforms(plan)
            || crate::bindings::row_controls_or_local_state(plan)
            || crate::mode::retained(plan)
        {
            return false;
        }
        let mut lists = plan
            .regions
            .iter()
            .filter(|r| r.kind == RegionKind::Each)
            .peekable();
        lists.peek().is_some()
            && lists.all(|r| {
                let Some(id) = r.parent else { return false };
                let container = plan.node(id);
                if r.arm.is_some()
                    || container.arm.is_some()
                    || container.node_type != NodeType::View as u8
                    || plan.nodes_at(Some(id), None).next().is_some()
                    || plan.regions_at(Some(id), None).count() != 1
                    || delivered::resource(plan.code(r.subject)).is_none()
                    || !delivered::own(plan.code(r.key))
                {
                    return false;
                }
                scalar_text_arm(plan, r.arms.iter().next())
            })
    })
}

fn scalar_text_arm(plan: &Plan, arm: Option<exact_plan::ArmsId>) -> bool {
    use exact_core_regions::template::delivered;
    let ([index], []) = plan.children(None, arm) else {
        return false;
    };
    let child = exact_plan::NodesId(*index as u32);
    let row = plan.node(child);
    row.node_type == exact_kernel_style::NodeType::Text as u8
        && row.handlers.len == 0
        && matches!(plan.children(Some(child), arm), ([], []))
        && row.bindings.iter().all(|b| {
            let code = plan.binding(b).expr;
            delivered::own(plan.code(code)) && is_proven_o1_scalar_leaf(plan, code)
        })
}

// The outer item already owns the entire expansion. Keep the qualified DOM
// key on every child, but no separate cache for text computed from that child.
fn nested_text(plan: &Plan, site: exact_plan::NodesId) -> bool {
    use exact_core_regions::template::delivered;
    use exact_plan::RegionKind;
    let row = plan.node(site);
    let Some(arm) = row.arm else { return false };
    let list = plan.region(plan.arm(arm).region);
    let (Some(outer), Some(parent)) = (list.arm, list.parent) else {
        return false;
    };
    list.kind == RegionKind::Each
        && plan.region(plan.arm(outer).region).kind == RegionKind::Each
        && row.parent.is_none()
        && plan.node(parent).arm == Some(outer)
        && plan.node(parent).node_type == exact_kernel_style::NodeType::View as u8
        && matches!(plan.children(Some(parent), Some(outer)), ([], [_]))
        && !plan.facts.tx_split
        && plan.component_uses.is_empty()
        && plan.slots.iter().all(|s| s.owner.is_none())
        && plan.derives.iter().all(|d| d.owner.is_none())
        && !crate::mode::retained(plan)
        && !crate::list_window::enabled(plan)
        && delivered::own(plan.code(list.subject))
        && delivered::own(plan.code(list.key))
        && scalar_text_arm(plan, Some(arm))
}

pub(crate) fn enter_row(
    plan: &Plan,
    id: usize,
    shaped: bool,
    scope: &Scope,
    development: bool,
) -> Result<(Option<RowPlan>, Option<Scope>), String> {
    if shaped
        || scope.direct_rows
        || !plan.facts.binding_graph.get()
        || (passive_lists(plan)
            && !plan
                .regions_at(Some(exact_plan::NodesId(id as u32)), None)
                .any(|(_, r)| r.kind == exact_plan::RegionKind::Each))
    {
        return Ok((None, None));
    }
    if !development && nested_text(plan, exact_plan::NodesId(id as u32)) {
        let mut inner = scope.clone();
        inner.direct_rows = true;
        return Ok((None, Some(inner)));
    }
    let crate::bindings::RowInputs { deps, fast } = crate::bindings::row_plan(plan, id, scope)?;
    let keyed = (plan.facts.tx_split || plan.facts.release_single_session)
        && !development
        && fast.is_empty();
    let constant = deps.is_empty() && fast.is_empty();
    // The same script compares a child with its parent and guards the row at runtime.
    let inputs = crate::shapes::inputs(plan, scope, deps);
    if keyed {
        if scope.enclosing_kept.as_deref() == Some(&inputs) {
            return Ok((None, None));
        }
        let inputs: std::rc::Rc<str> = inputs.into();
        let mut inner = scope.clone();
        inner.enclosing_kept = Some(inputs.clone());
        return Ok((Some(RowPlan::Shared(inputs)), Some(inner)));
    }
    let rp = RowPlan::Local(inputs, fast);
    // Without a key, a button with no changing inputs can still own its literal caption.
    if !development && constant {
        let site = exact_plan::NodesId(id as u32);
        let node = plan.node(site);
        if node.node_type == exact_kernel_style::NodeType::Control as u8
            && crate::resource::range_rows::sole_text(plan, site, &node)
                .and_then(|text| crate::plan::literal_string(plan, plan.binding(text).expr))
                .is_some()
        {
            let mut inner = scope.clone();
            inner.direct_rows = true;
            return Ok((Some(rp), Some(inner)));
        }
    }
    Ok((Some(rp), None))
}

pub(crate) fn row_with(
    plan: &Plan,
    id: usize,
    scope: &Scope,
    rp: RowPlan,
    row: String,
    census: &mut crate::census::Census,
) -> Result<String, String> {
    let (inputs, fast): (&str, &[usize]) = match &rp {
        RowPlan::Shared(inputs) => (inputs, &[]),
        RowPlan::Local(inputs, fast) => (inputs, fast),
    };
    let id = format!("'n{id}'");
    if fast.is_empty() {
        let body = if scope.flat { row } else { format!("({row})") };
        return Ok(crate::bindings::keep_with_inputs(
            plan, scope, &id, inputs, &body, census,
        ));
    }
    let slots = crate::resource::comma(fast.iter());
    Ok(if scope.flat {
        let version = census.view_functions.read(plan, scope, inputs);
        let compute = census
            .view_functions
            .callback(plan, scope, &census.css_sheet, &row);
        let env = crate::shapes::capture(plan, scope);
        format!("leaf({id},k,{version},{compute},[{slots}]{env})")
    } else {
        format!("leaf({id},k,()=>{inputs},()=>({row}),[{slots}])")
    })
}

#[cfg(test)]
#[path = "binding_elide_tests.rs"]
mod tests;
