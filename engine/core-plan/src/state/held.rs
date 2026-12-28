//! A handler's call kept past its element (LLP 1263.004 D14).
use super::*;

/// The action, arguments and surroundings that a handler has now, for an event that can come
/// after its element is gone. The surroundings keep the state of a component that left.
pub struct HeldCall(ActionsId, Vec<Value>, Context<Value>);

/// A row whose swipe actions are open, with the call that says they closed. The row can leave
/// first.
pub struct OpenSwipe {
    pub row: SlotId,
    pub generation: u32,
    pub closed: HeldCall,
}

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    pub fn hold(&self, target: SlotId, kind: EventKind, payload: Value) -> Option<HeldCall> {
        let (action, args, context) = self.invocation(target, kind, Some(payload)).ok()?;
        Some(HeldCall(action, args, context))
    }

    pub fn open_swipes(&self) -> &[OpenSwipe] {
        self.state.as_ref().map_or(&[], |state| &state.open_swipes)
    }

    pub fn open_swipes_mut(&mut self) -> Option<&mut Vec<OpenSwipe>> {
        self.state.as_mut().map(|state| &mut state.open_swipes)
    }

    pub fn run_held(
        &mut self,
        HeldCall(action, args, context): HeldCall,
        now: Option<f64>,
    ) -> (ActionsId, Result<Vec<SlotsId>, ActionError>) {
        let result = self.sampled(now, ActionError::UnknownAction(action), |s| {
            s.invoke(action, &args, context, |_, _| Ok(()))
        });
        (action, result)
    }
}
