//! Run what a picker returns through the action that receives it, up to a binding.
use exact_core_eval::{lower, run, Scope, Step, Trap};
use exact_plan::{
    bytecode::instructions, ActionsId, ArmsId, BindingsId, Code, Opcode as Op, Plan, RegionKind,
    SlotsId, Value,
};
use std::{collections::BTreeMap, rc::Rc};

/// A scope that knows only the values below. A read of anything else traps.
struct Known<'a> {
    plan: &'a Plan,
    slots: BTreeMap<u32, Value>,
    params: Vec<Option<Value>>,
    written: BTreeMap<u32, Value>,
    /// Whether an expression has read a slot.
    read: bool,
}

impl<'a> Known<'a> {
    fn new(plan: &'a Plan, slots: BTreeMap<u32, Value>, params: Vec<Option<Value>>) -> Self {
        Self {
            plan,
            slots,
            params,
            written: BTreeMap::new(),
            read: false,
        }
    }

    fn value(&mut self, code: Code) -> Option<Value> {
        let steps = lower(&self.plan.code_at(code)).ok()?;
        run(&steps, self.plan, self).ok()
    }

    /// Whether every condition between two arms holds.
    fn shows(&mut self, mut arm: Option<ArmsId>, outer: Option<ArmsId>) -> bool {
        while arm != outer {
            let Some(id) = arm else { return false };
            let region = self.plan.region(self.plan.arm(id).region);
            let Some(Value::Bool(holds)) = self.value(region.subject) else {
                return false;
            };
            if region.kind != RegionKind::When || region.arms.start + u32::from(!holds) != id.0 {
                return false;
            }
            arm = region.arm;
        }
        true
    }
}

impl Scope for Known<'_> {
    fn component_prop(
        &mut self,
        plan: &Plan,
        derive: u32,
        pc: usize,
        _: usize,
    ) -> Result<Option<Value>, Trap> {
        match plan.component_prop(derive) {
            Some(_) => Err(Trap::Malformed { pc }),
            None => Ok(None),
        }
    }

    fn slot(&mut self, slot: SlotsId, pc: usize) -> Result<Value, Trap> {
        self.read = true;
        let value = self.slots.get(&slot.0).cloned();
        value.ok_or(Trap::Malformed { pc })
    }

    fn derive(&mut self, index: u32, pc: usize) -> Result<Value, Trap> {
        let body = self.plan.derives.get(index as usize).map(|row| row.body);
        let value = body.and_then(|body| self.value(body));
        value.ok_or(Trap::Malformed { pc })
    }

    fn executable(&self, id: u32) -> Option<Rc<[Step]>> {
        let row = self.plan.derives.get(id as usize)?;
        lower(&self.plan.code_at(row.body)).ok().map(Rc::from)
    }

    fn cut(&self, _: Option<u32>) -> Option<u16> {
        Some(0)
    }

    fn param(&self, index: u16, pc: usize) -> Result<Value, Trap> {
        let value = self.params.get(index as usize).cloned().flatten();
        value.ok_or(Trap::BadParam { pc, index })
    }

    fn store(&mut self, slot: SlotsId, value: Value, _: usize) -> Result<(), Trap> {
        self.written.insert(slot.0, value);
        Ok(())
    }
}

/// The arm of the page around `arm`, and whether it shows the route `name`.
fn page(plan: &Plan, mut arm: Option<ArmsId>, name: Option<&str>) -> Option<(ArmsId, bool)> {
    loop {
        let id = arm?;
        let region = plan.region(plan.arm(id).region);
        let outlet = region.arm.map(|outer| plan.region(plan.arm(outer).region));
        if outlet.is_some_and(|outlet| {
            let first = instructions(&plan.code_at(outlet.subject)).flatten().next();
            let router = plan.router.map(|slot| u64::from(slot.0));
            outlet.kind == RegionKind::Each
                && first.is_some_and(|s| s.op == Op::LoadSlot && Some(s.args[0]) == router)
        }) {
            let code = plan.code_at(region.subject);
            let mut words = instructions(&code).flatten().filter(|s| s.op == Op::Str);
            let named = words.any(|s| Some(plan.str(exact_plan::StrId(s.args[0] as u32))) == name);
            return Some((id, named));
        }
        arm = region.arm;
    }
}

/// The route that a push opens, if its path has no parameters.
fn destination(plan: &Plan, action: ActionsId) -> Option<&str> {
    let code = plan.code_at(plan.action(action).body);
    let mut words = instructions(&code).flatten().filter(|s| s.op == Op::Str);
    let path = plan.str(exact_plan::StrId(words.next()?.args[0] as u32));
    let row = plan
        .routes
        .iter()
        .find(|row| plan.str(row.pattern) == path)?;
    words.next().is_none().then(|| plan.str(row.name))
}

/// Each value that a picker gives to the binding, with the action that returns it. The last field
/// says whether the binding is sure to apply the value once a person chooses it: no condition on
/// the way depends on anything but the value.
pub(super) fn returned_values(plan: &Plan, binding: usize) -> Vec<(Value, ActionsId, bool)> {
    let mut found = Vec::new();
    let expr = plan.binding(BindingsId(binding as u32)).expr;
    let mounted = |known: &mut Known<'_>, outer| {
        plan.nodes.iter().any(|node| {
            node.bindings.iter().any(|b| b.0 as usize == binding) && known.shows(node.arm, outer)
        })
    };
    let handlers = |action| {
        plan.nodes.iter().flat_map(move |node| {
            let handlers = node.handlers.iter().map(|h| plan.handler(h));
            handlers.filter_map(move |h| (h.action == action).then_some((node.arm, h.args)))
        })
    };
    let pushes = || {
        plan.route_results
            .iter()
            .filter(|row| row.receiver.is_some())
    };
    for push in pushes() {
        let Some(receiver) = push.receiver else {
            continue;
        };
        let only = pushes().all(|row| row.receiver == push.receiver);
        let route = destination(plan, push.action);
        for back in plan
            .route_results
            .iter()
            .filter(|row| row.receiver.is_none())
        {
            for (arm, args) in handlers(back.action) {
                let Some((shown, named)) = page(plan, arm, route) else {
                    continue;
                };
                if !(only || named) {
                    continue;
                }
                let mut nothing = Known::new(plan, BTreeMap::new(), Vec::new());
                let params = args
                    .iter()
                    .map(|a| nothing.value(plan.arg(a).expr))
                    .collect();
                let result = back.args.iter().next().map(|a| plan.arg(a).expr);
                let result =
                    result.and_then(|e| Known::new(plan, BTreeMap::new(), params).value(e));
                let mut run = Known::new(plan, BTreeMap::new(), vec![result]);
                if run.value(plan.action(receiver).body).is_none() {
                    continue;
                }
                let Some(owner) = run
                    .written
                    .keys()
                    .next()
                    .map(|&s| plan.slot(SlotsId(s)).owner)
                else {
                    continue;
                };
                let mut after = Known::new(plan, run.written, Vec::new());
                let Some(value) = after.value(expr).filter(|_| after.read) else {
                    continue;
                };
                let applied = mounted(&mut after, owner)
                    && nothing.shows(arm, Some(shown))
                    && handlers(push.action).any(|(arm, _)| nothing.shows(arm, owner));
                found.push((value, back.action, applied));
            }
        }
    }
    found
}
