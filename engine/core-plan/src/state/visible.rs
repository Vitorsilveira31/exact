//! Which visits are not on screen, for `visitVisible()` (LLP 1212.000 D2).
use alloc::{collections::BTreeMap, vec::Vec};
use exact_core_eval::routes::{
    covered_visits, project_stacks_with_presentation_requests, Router, Routes,
};
use exact_plan::{Plan, SlotsId, Value};

use super::State;

/// The slot that lists the covered visits and its next value, in an app that asks for it.
pub(super) type Covered = fn(&Plan, &State, &Routes, At<'_>) -> Option<(SlotsId, Value)>;

/// When the covered visits are listed.
#[derive(Clone, Copy)]
pub(super) enum At<'a> {
    /// Before the first pages mount.
    Launch,
    /// In a turn, with its writes. The pages it opens have not mounted.
    Turn(&'a BTreeMap<usize, Value>),
    /// After a turn.
    Rest,
}

pub(super) fn covered(
    plan: &Plan,
    state: &State,
    routes: &Routes,
    at: At<'_>,
) -> Option<(SlotsId, Value)> {
    let slot = plan.covered_slot()?;
    let index = plan.router?.0 as usize;
    let none = BTreeMap::new();
    let changes = match at {
        At::Turn(changes) => changes,
        At::Launch | At::Rest => &none,
    };
    let settled = &state.graph.slots.get(index)?.value;
    let router = routes.router(changes.get(&index).unwrap_or(settled))?;
    if !matches!(at, At::Rest) && state.covers_late() {
        // A visit that opens waits, so that it asks once and only if it shows. The others stay as
        // they are until `cover_visits`.
        let open = match at {
            At::Turn(_) => routes.router(settled),
            _ => None,
        };
        let visits = |r: &Router| -> Vec<Value> {
            let stacks = r.tabs.iter().flat_map(|tab| &tab.stack);
            stacks.map(|visit| Value::Number(visit.id as f64)).collect()
        };
        let open = open.as_ref().map_or_else(Vec::new, visits);
        let Value::List(before) = &state.graph.slots.get(slot.0 as usize)?.value else {
            return None;
        };
        let mut covered = visits(&router);
        covered.retain(|visit| !open.contains(visit) || before.contains(visit));
        return Some((slot, Value::List(covered.into())));
    }
    let geom = state.hide_panes(plan, state.split_geometry.unwrap_or_default(), changes);
    let splits = state.split_panes(routes);
    let projected = project_stacks_with_presentation_requests(
        &routes.table,
        &router,
        routes.presentations(),
        splits,
        geom,
        |visit| splits.requests?.get(&visit)?.presentation,
    );
    let outlet = state.outlet().unwrap_or((0, geom.width_px));
    let covered = covered_visits(&routes.table, &router, &projected, splits, geom, outlet);
    let ids = covered.into_iter().map(|id| Value::Number(id as f64));
    Some((slot, Value::List(ids.collect())))
}

/// Whether a turn moves the router or hides a pane.
fn moves(plan: &Plan, moved: impl Fn(SlotsId) -> bool) -> bool {
    plan.router.is_some_and(&moved) || plan.pane_slots().any(|(_, slot)| moved(slot))
}

impl State {
    /// The slot that lists the covered visits and its value.
    pub(super) fn covered(&self, plan: &Plan, at: At<'_>) -> Option<(SlotsId, Value)> {
        let (routes, link) = self.routing()?;
        (link.operations.covered)(plan, self, routes, at)
    }

    /// Whether only the mounted pages tell what is covered: one can ask for a presentation, and a
    /// hinge divides the outlet as it is laid out.
    fn covers_late(&self) -> bool {
        self.pane_requests().is_some() || self.split_geometry.is_some_and(|g| g.hinge.is_some())
    }

    /// [`Self::covered`] when `changes` move the router or hide a pane.
    pub(super) fn covered_by(
        &self,
        plan: &Plan,
        changes: &BTreeMap<usize, Value>,
    ) -> Option<(SlotsId, Value)> {
        let moved = |slot: SlotsId| changes.contains_key(&(slot.0 as usize));
        let moves = moves(plan, moved);
        moves.then(|| self.covered(plan, At::Turn(changes)))?
    }
}

impl<const DATA: bool, const SELECT: u32> super::Session<DATA, SELECT> {
    /// Whether the turn that wrote `written` left the covered visits to [`Self::cover_visits`].
    /// A turn for these alone ends here, since a request that waits for them can ask again.
    pub(super) fn covers_anew(&self, written: &[SlotsId]) -> bool {
        self.plan
            .covered_slot()
            .is_some_and(|slot| written != [slot])
            && self.state.as_ref().is_some_and(State::covers_late)
            && (self.pane_requests_changed() || moves(&self.plan, |slot| written.contains(&slot)))
    }

    /// Follow a width, or a presentation that a page asked for as its turn ended. The turn before
    /// has committed, so it does not fail with this one.
    pub(super) fn cover_visits(&mut self) {
        let Some(state) = self.state.as_ref() else {
            return;
        };
        let Some((slot, next)) = state.covered(&self.plan, At::Rest) else {
            return;
        };
        if state.graph.slots[slot.0 as usize].value == next {
            return;
        }
        let intents = super::ActionIntents {
            writes: alloc::vec![(slot, next)],
            ..Default::default()
        };
        let _ = self.settle_intents(intents);
    }
}
