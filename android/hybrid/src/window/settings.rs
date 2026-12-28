//! Settings belong to the standalone app's private preferences domain.
use exact_core_plan::RootSettings;
use exact_plan::{Plan, SlotsId, Value};
use exact_plan_observe::{not_saved, restore_state, save};

pub(crate) struct Preferences<F>(pub(crate) F);

impl<F: Fn(&str, Option<&str>) -> Option<String> + Send + Sync> RootSettings for Preferences<F> {
    fn load(&self, plan: &Plan, id: SlotsId) -> Option<Value> {
        let slot = plan.slot(id);
        let text = (self.0)(plan.str(slot.name), None)?;
        restore_state(plan, id, text.as_bytes(), |why| {
            crate::log_warning(Some(why.into()))
        })
    }

    fn save(&self, plan: &Plan, id: SlotsId, value: &Value) {
        let slot = plan.slot(id);
        let Some(text) = save(plan, slot.ty, value) else {
            return crate::log_warning(Some(not_saved(plan.str(slot.name))));
        };
        (self.0)(plan.str(slot.name), Some(&text));
    }
}
