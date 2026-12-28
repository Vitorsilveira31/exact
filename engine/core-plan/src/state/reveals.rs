//! The actions that wait for the result of a reveal (LLP 1070.000 §1), of a selection
//! (LLP 1258.001 D3.3) or of a motion (LLP 1172.012 E13).
use super::*;
use alloc::rc::{Rc, Weak};

/// The rows and components around a call that own state, from the inside out. A new mount in the
/// same place is another one.
pub(super) type Around = Vec<Weak<str>>;

struct Reveal {
    ticket: u32,
    command: String,
    held: Vec<Value>,
    around: Around,
    row: Option<ListRow>,
}

/// A row's list and its identity there.
pub(super) type ListRow = (SlotId, Rc<str>);

#[derive(Default)]
pub(super) struct Waiting {
    last: u32,
    reveals: Vec<Reveal>,
}

impl Waiting {
    /// Answers the ticket of this reveal. No ticket is used twice.
    pub(super) fn wait(&mut self, command: &str, held: Vec<Value>, around: Around) -> u32 {
        self.last += 1;
        self.reveals.push(Reveal {
            ticket: self.last,
            command: command.into(),
            held,
            around,
            row: None,
        });
        self.last
    }
}

/// The `id` of the element whose motion `command` waits for, and the values that its action gets.
#[cfg(exact_motion_results)]
pub(super) fn moved(command: &str, mut args: Vec<Value>) -> (Option<Value>, Vec<Value>) {
    let moves = command.starts_with(exact_plan::MOTION_THEN) && !args.is_empty();
    (moves.then(|| args.remove(0)), args)
}

/// The host's `selected start end`.
fn selected(answer: &str) -> Option<(&str, [f64; 2])> {
    let mut words = answer.split(' ');
    let outcome = words.next()?;
    let mut offset = || Some(words.next()?.parse::<u32>().ok()?.into());
    Some((outcome, [offset()?, offset()?]))
}

/// The action that a reveal names, and the slots that it changed.
pub type RevealAction = (ActionsId, Result<Vec<SlotsId>, ActionError>);

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    /// Note the row of a windowed list that a reveal goes to, until the host sets off for it.
    pub fn aim_reveal(&mut self, ticket: u32, row: Option<SlotId>) {
        let row = row.and_then(|row| self.list_row(row));
        let waiting = self.state.as_mut().map(|s| &mut s.reveals.reveals);
        if let Some(reveal) = waiting.and_then(|w| w.iter_mut().find(|r| r.ticket == ticket)) {
            reveal.row = row;
        }
    }

    /// The motion of `ticket` was superseded, so its action never runs.
    #[cfg(exact_motion_results)]
    pub fn forget_motion(&mut self, ticket: u32) {
        if let Some(state) = self.state.as_mut() {
            state.reveals.reveals.retain(|r| r.ticket != ticket);
        }
    }

    /// Run the action that waits for `ticket`. A second answer finds nothing to run. Neither does
    /// an answer whose action needs the state of a row or component that is gone.
    pub fn finish_reveal(
        &mut self,
        ticket: u64,
        outcome: &str,
        now: Option<f64>,
    ) -> Option<RevealAction> {
        let state = self.state.as_mut()?;
        let waiting = &mut state.reveals.reveals;
        let at = waiting.iter().position(|r| u64::from(r.ticket) == ticket)?;
        let reveal = waiting.remove(at);
        let action = self.plan.result_action(&reveal.command)?;
        let range = match selected(outcome) {
            _ if !reveal.command.starts_with(exact_plan::SELECTION_THEN) => None,
            Some(range) => Some(range),
            // Like the offsets of an unmeasured character, those of no range are -1.
            None => Some((outcome, [-1.0; 2])),
        };
        let listed = |(list, key): ListRow| matches!(self.list_item_top(list, &key), Some(Some(_)));
        let outcome = match outcome {
            // A later reveal took the list elsewhere before the host could set off.
            "removed" if reveal.row.is_some_and(listed) => "superseded",
            _ => range.map_or(outcome, |(outcome, _)| outcome),
        };
        let state = self.state.as_mut()?;
        let mut args = reveal.held;
        // The action of a motion runs only when it has finished, so there is nothing to tell.
        if !cfg!(exact_motion_results) || !reveal.command.starts_with(exact_plan::MOTION_THEN) {
            args.push(Value::str(outcome));
        }
        args.extend(range.into_iter().flat_map(|(_, at)| at.map(Value::Number)));
        let context = {
            let lives = timers::instance_lives::<SELECT>(state, None);
            let mounted = |at| lives.iter().find_map(|live| live.mounted_context(at));
            reveal.around.iter().find_map(mounted).unwrap_or_default()
        };
        let result = self.sampled(now, ActionError::UnknownAction(action), |s| {
            s.invoke(action, &args, context, |_, _| Ok(()))
        });
        let gone = matches!(result, Err(ActionError::Trap(Trap::BadScope { .. })));
        (!gone).then_some((action, result))
    }
}

#[cfg(test)]
#[path = "reveals_tests.rs"]
mod tests;
