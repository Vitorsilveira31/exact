//! Runs the action that a command names with `then=` once its host answers: how a reveal ended
//! (LLP 1070.000 §1), what a field has selected (LLP 1258.001 D3.3) or that a motion has finished
//! (LLP 1172.012 E13).
use super::*;

/// How a reveal can end.
const REVEALS: [&str; 5] = [
    "arrived",
    "unchanged",
    "interrupted",
    "superseded",
    "removed",
];

/// What became of a `setSelectionRange`. The range follows `selected`.
const SELECTIONS: [&str; 3] = ["selected", "composing", "unavailable"];

/// The ticket that a command after a reveal carries.
pub(super) fn ticket(command: &str, args: &[Value]) -> Option<u32> {
    ticket_after(exact_plan::REVEAL_THEN, command, args)
}

/// The ticket that a command after a `setSelectionRange` carries.
pub(super) fn selection_ticket(command: &str, args: &[Value]) -> Option<u32> {
    ticket_after(exact_plan::SELECTION_THEN, command, args)
}

fn ticket_after(then: &str, command: &str, args: &[Value]) -> Option<u32> {
    let ticket = args.first()?.as_number()?;
    command.starts_with(then).then_some(ticket as u32)
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Run the action of one command, unless it has run or can no longer run.
    pub(super) fn finish_reveal(
        &mut self,
        ticket: u64,
        outcome: &str,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let word = outcome.split(' ').next().unwrap_or_default();
        if !REVEALS.contains(&outcome) && !SELECTIONS.contains(&word) {
            return Verdict::AppRefused;
        }
        self.run_result(ticket, outcome, writes)
    }

    pub(super) fn run_result(
        &mut self,
        ticket: u64,
        outcome: &str,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let Some(&root) = self.view.sites.roots.first() else {
            return Verdict::Dropped;
        };
        let now = self.prepare_input(None);
        let session = self.session.as_mut().expect("open session");
        let Some((action, result)) = session.finish_reveal(ticket, outcome, now) else {
            return Verdict::Dropped;
        };
        self.finish_input(root, EventKind::Scrollend, Some(action), result, writes)
    }
}

#[cfg(all(test, exact_native, any(exact_host_appkit, target_os = "ios")))]
#[path = "reveal_results_tests.rs"]
mod tests;
