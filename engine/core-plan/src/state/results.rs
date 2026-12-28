//! A result belongs to one pair of adjacent visits in this session.
//! The weak address distinguishes a remount even when both visits survive.
use super::*;
use actions::Call;
use alloc::rc::Weak;
use exact_core_eval::routes::Routes;

pub(super) struct Receiver {
    address: Weak<str>,
    action: ActionsId,
}

/// How a result reads the router's visits. Only the router link names these reads, so a
/// plan without a router links none of them.
#[derive(Clone, Copy)]
pub(super) struct Visits {
    top: fn(&Routes, &Value) -> Option<u64>,
    entry: for<'a> fn(&Routes, &'a Value) -> Option<&'a Value>,
    pairs: fn(&Routes, &Value) -> BTreeSet<(u64, u64)>,
}

pub(super) const VISITS: Visits = Visits {
    top: Routes::top_visit,
    entry: Routes::top_entry,
    pairs: Routes::visit_pairs,
};

type Opening = ((u64, u64), Receiver);

pub(super) enum Intent {
    Push(ActionsId),
    Back(Value),
}

impl Intent {
    pub(super) fn stage<const DATA: bool, const SELECT: u32>(
        self,
        plan: &Plan,
        state: &State,
        context: &Context<Value>,
        next: &Value,
        locals: &mut LocalWrites<Value>,
        journal: &mut Vec<String>,
    ) -> Result<Option<Opening>, ActionError> {
        let (routes, link) = state.routing().ok_or(ActionError::MissingRouter)?;
        let visits = &link.operations.visits;
        let current = &state.graph.slots[plan.router.unwrap().0 as usize].value;
        let from = (visits.top)(routes, current).ok_or(ActionError::RouterRefused)?;
        let to = (visits.top)(routes, next).ok_or(ActionError::RouterRefused)?;
        if from == to {
            return Ok(None);
        }
        let top = (visits.entry)(routes, current);
        if !(0..context.cut(None).unwrap_or(0))
            .any(|d| context.item(d).is_some_and(|(entry, _)| Some(entry) == top))
        {
            return Err(ActionError::RouterRefused);
        }
        match self {
            Self::Push(action) => {
                let write = plan
                    .action(action)
                    .writes
                    .iter()
                    .next()
                    .ok_or(ActionError::RouterRefused)?;
                let address = context
                    .owner_address(plan.write(write).slot.0)
                    .ok_or(ActionError::RouterRefused)?;
                Ok(Some(((from, to), Receiver { address, action })))
            }
            Self::Back(value) => {
                let Some(receiver) = state.receivers.get(&(to, from)) else {
                    return Ok(None);
                };
                let Some(owner) = state
                    .region
                    .as_ref()
                    .and_then(|r| r.live.mounted_context(&receiver.address))
                else {
                    return Ok(None);
                };
                let args = [value];
                let snapshot = BTreeMap::new();
                let mut scope = Image::<DATA, SELECT>::new(state, &snapshot);
                scope.context = owner.clone();
                scope.evaluate(plan, Call::new(plan, receiver.action, &args)?)?;
                let mut turn = scope.intents()?;
                settlement::last_writes(&mut turn.writes);
                for (id, value) in turn.writes {
                    let slot = plan.slot(id);
                    check_value(plan, slot.ty, &value, false)
                        .map_err(|e| ActionError::write(e, plan.str(slot.name)))?;
                    owner
                        .stage(locals, id.0, value, exact_core_eval::equivalent)
                        .map_err(|_| ActionError::RouterRefused)?;
                }
                journal.append(&mut turn.journal);
                Ok(None)
            }
        }
    }
}

impl State {
    pub(super) fn commit_results(&mut self, plan: &Plan, opening: Option<Opening>) {
        if let Some((pair, receiver)) = opening {
            self.receivers.insert(pair, receiver);
        }
        if self.receivers.is_empty() {
            return;
        }
        let current = &self.graph.slots[plan.router.unwrap().0 as usize].value;
        let (routes, link) = self.routing().unwrap();
        let pairs = (link.operations.visits.pairs)(routes, current);
        self.receivers.retain(|pair, r| {
            pairs.contains(pair)
                && self
                    .region
                    .as_ref()
                    .is_some_and(|region| region.live.mounted_context(&r.address).is_some())
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{boot_selected, StyleColumn, DYNAMIC, ROUTES};

    /// The receivers held after each press, from the first editor at `/`.
    fn held(presses: &[&str]) -> Vec<usize> {
        let source = include_str!("../../../../apple/tool/tests/navigation/visit_picker.contract")
            .replace("      outlet", "      if shown:\n        outlet")
            .replace(
                "component App:\n",
                "component App:\n  state shown = true\n  action toggle:\n    shown = !shown\n",
            );
        let plan = contract::compile(&source).unwrap();
        let links = crate::Links {
            routes: Some(ROUTES),
            ..DYNAMIC.in_column(StyleColumn::Web)
        };
        let mut s: Session = boot_selected(&plan, 1, Default::default(), "/", 0., links).unwrap();
        let toggle = plan
            .actions
            .iter()
            .position(|a| plan.str(a.name) == "toggle");
        let toggle = ActionsId(toggle.unwrap() as u32);
        presses
            .iter()
            .map(|id| {
                if *id == "toggle" {
                    s.action(toggle, &[]).unwrap();
                } else {
                    let node = s.target(id).unwrap();
                    s.dispatch(node, EventKind::Press, None).unwrap();
                }
                s.state.as_ref().unwrap().receivers.len()
            })
            .collect()
    }

    #[test]
    fn a_receiver_lasts_as_long_as_its_picker_and_editor() {
        assert_eq!(held(&["show-0", "select-1"]), [1, 0]);
        assert_eq!(held(&["show-0", "cancel-1"]), [1, 0]);
        assert_eq!(held(&["show-0", "toggle", "toggle"]), [1, 0, 0]);
        let nested = ["show-0", "edit-1", "show-2", "cancel-3", "leave-2"];
        assert_eq!(held(&nested), [1, 1, 2, 1, 1]);
    }
}
