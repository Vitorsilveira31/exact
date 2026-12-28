//! A refusal belongs to the recorded turn. An action keeps the evaluator's diagnostic,
//! including the operand and byte offset when the fault came from its body.
use crate::CoreEngine;
use alloc::{format, string::String};
use exact_core::{
    layout_seam::LayoutRefusalKey,
    CoreFault,
    CoreVerdict::{self, Refused},
    RefusalCause::Fault,
};
use exact_core_plan::{ActionError, ReadSite, Trap};
use exact_engine_api::{Refusal, Verdict};
use exact_plan::{ActionsId, Plan};

exact_core::layout_diagnostics! {
    pub(super) fn describe_insets<const DATA: bool, const SELECT: u32>(
        error: &mut String, session: &exact_core_plan::Session<DATA, SELECT>,
    ) {
        use core::fmt::Write;
        let Some(driver) = session.core().layout_driver() else { return };
        for &(id, index, before, after) in driver.inset_changes() {
            let edge = ["top", "right", "bottom", "left", "keyboard"][index];
            match session.display_site(id).1 {
                Some(name) => write!(error, " Reader `{name}`"),
                None => write!(error, " Reader {}.{}", id.slot, id.generation),
            }.unwrap();
            let from = f64::from(before) / 64.;
            let to = f64::from(after) / 64.;
            write!(error, " {edge} {from} → {to} pt.").unwrap();
        }
    }
}

#[derive(Debug)]
pub struct ActionRefusal {
    pub action: Option<ActionsId>,
    pub error: ActionError,
    pub retry: bool,
    #[cfg(feature = "development")]
    pub detail: Option<String>,
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// The refusal of the last resize, by the solver's name and with its fix, if it was
    /// refused so: as `open` refuses the same layout at boot.
    pub fn resize_refusal(&self) -> Option<Refusal> {
        self.log.resize_refusal()
    }

    /// Keep why a measurement was refused, for a development host to display.
    pub(super) fn explain_measure(&mut self, _error: ActionError) {
        #[cfg(exact_names_issuers)]
        {
            let refusal = ActionRefusal::new(None, _error, false);
            self.log.measure_error = Some(refusal.message(&self.plan));
        }
    }

    /// The diagnostic key for a recorded action or layout refusal.
    pub fn refusal(&self, turn: u64) -> Option<&'static str> {
        self.log.refusal::<SELECT>(turn)
    }

    /// The mounted handler and its original refusal, for a host to display.
    pub fn action_refusal(&self, turn: u64) -> Option<&ActionRefusal> {
        self.log.action_refusal(turn)
    }

    /// Why layout refused the last recorded turn, with the action of that turn if it had one.
    pub fn layout_error(&self) -> Option<String> {
        let turn = self.recorded().checked_sub(1)?;
        let key = LayoutRefusalKey::named(self.refusal(turn)?)?;
        let session = self.session.as_ref()?;
        let mut why = session.layout_refusal(key);
        if let Some(action) = self.action_refusal(turn).and_then(|r| r.action) {
            let name = self.plan.str(self.plan.action(action).name);
            why = format!("Action `{name}` refused because of {why}");
        }
        let error = format!("turn CommitRefused. {why}");
        exact_core::layout_diagnostics! {
            let mut error = error;
            describe_insets(&mut error, session);
        }
        Some(error)
    }

    /// Why the last turn refused the payload of a module's view event.
    pub fn view_event_refusal(&self) -> Option<&str> {
        match &self.action_refusal(self.recorded().checked_sub(1)?)?.error {
            ActionError::Event(exact_core_plan::EventError::ViewPayload(why)) => Some(why),
            _ => None,
        }
    }

    /// Display a refused input after rollback, even when the host has no turn inspector.
    pub fn turn_error(&self, verdict: Verdict) -> String {
        #[cfg(all(feature = "app-modules", not(exact_core_no_std)))]
        if let Some(why) = self.view_event_refusal() {
            return why.into();
        }
        let styles = SELECT & (exact_core_plan::MOUNTED_STYLE | exact_core_plan::BOUND_STYLE) != 0;
        if verdict == Verdict::CommitRefused {
            if let Some(error) = self.layout_error() {
                return error;
            }
            let last = self.action_refusal(self.recorded().saturating_sub(1));
            match last.map(|r| &r.error) {
                Some(ActionError::Core(Refused(Fault(CoreFault::SendsWaiting)))) if DATA => {
                    return "The action did not run. 64 of its calls or requests still wait for an answer.".into();
                }
                Some(ActionError::MalformedStyle { binding }) if styles => {
                    let detail = exact_core_plan::style_refusal(&self.plan, *binding);
                    return format!("turn {verdict:?}. {detail}");
                }
                #[cfg(not(exact_literal_timers))]
                Some(ActionError::TaskInterval) => {
                    return "TaskInterval: use a finite delay of at most 4294967295 ms, and at least 1 ms for `every`"
                        .into();
                }
                _ => {}
            }
        }
        #[cfg(exact_names_issuers)]
        if let Some(refused) = self.action_refusal(self.recorded().saturating_sub(1)) {
            return format!("turn {verdict:?}. {}", refused.message(&self.plan));
        }
        format!("turn {verdict:?}; inspect the engine record")
    }
}

impl ActionRefusal {
    pub(super) fn new(action: Option<ActionsId>, error: ActionError, retry: bool) -> Self {
        #[cfg(feature = "development")]
        let detail = matches!(error, ActionError::RouterRefused)
            .then(crate::routing::take_router_refusal)
            .flatten();
        Self {
            action,
            error,
            retry,
            #[cfg(feature = "development")]
            detail,
        }
    }

    /// Format the recorded failure only when the host asks to display it.
    pub fn message(&self, plan: &Plan) -> String {
        let mut why = self.cause(plan);
        // The engine and its own plan disagree, so nothing in the app's source explains it.
        if cfg!(any(feature = "development", exact_names_issuers)) && why.contains("Malformed {") {
            why.push_str(". This is a fault in Exact, not in the app: report it");
        }
        why
    }

    fn cause(&self, plan: &Plan) -> String {
        if self.retry {
            return self.action.map_or_else(
                || "The waiting send remains due. Retry when a turn can be reserved.".into(),
                |id| {
                    format!(
                        "Continuation `{}` remains due. Retry when a turn can be reserved.",
                        plan.str(plan.action(id).name)
                    )
                },
            );
        }
        #[cfg(feature = "development")]
        if let Some(detail) = &self.detail {
            return detail.clone();
        }
        let detail = match &self.error {
            ActionError::Trap(trap @ Trap::Reader { .. }) => return trap.message(plan),
            ActionError::Trap(trap) => trap.message(plan),
            ActionError::NonFiniteValue { name } | ActionError::NonFiniteDerive { name } => {
                return format!("NonFiniteValue {{ name: {name:?} }}")
            }
            ActionError::MalformedStyle { binding } => {
                return exact_core_plan::style_refusal(plan, *binding)
            }
            ActionError::SlotType { slot } => format!("the write to `{slot}` has the wrong type"),
            ActionError::ArgumentType { param, .. } => {
                format!("argument `{param}` has the wrong type")
            }
            ActionError::RouterRefused => "the router it writes is refused".into(),
            ActionError::Core(Refused(Fault(CoreFault::LayoutRefused(key)))) => {
                format!("{}: {}", key.key(), key.fix())
            }
            error => format!("{error:?}"),
        };
        match self.action.and_then(|id| plan.actions.get(id.0 as usize)) {
            Some(row) => format!("Action `{}` refused because {detail}", plan.str(row.name)),
            None => detail,
        }
    }
}

#[derive(Debug)]
pub(super) enum Reason {
    Named(&'static str),
    Message(#[cfg_attr(not(feature = "development"), allow(dead_code))] String),
    Action(ActionRefusal),
}

impl Reason {
    pub(super) fn delivery(action: Option<ActionsId>, error: ActionError) -> (Self, Verdict) {
        let retry = matches!(
            error,
            ActionError::Core(CoreVerdict::ResourceExhausted | CoreVerdict::Door(_))
        );
        (
            Self::Action(ActionRefusal::new(action, error, retry)),
            if retry {
                Verdict::Delayed
            } else {
                Verdict::CommitRefused
            },
        )
    }

    pub(super) fn key<const SELECT: u32>(&self) -> &'static str {
        if const { SELECT & exact_core_plan::WINDOWS != 0 } {
            if let Self::Action(ActionRefusal {
                error: ActionError::Trap(trap),
                ..
            }) = self
            {
                if let Some(constraint) = trap.constraint() {
                    return constraint;
                }
            }
        }
        match self {
            Self::Named(key) => key,
            Self::Message(_) => "reply.refused",
            Self::Action(action) if action.retry => "action.retry",
            Self::Action(action) => match action.error {
                ActionError::Trap(exact_core_plan::Trap::NonFiniteSourceArgument { .. }) => {
                    "action.source-argument"
                }
                ActionError::Trap(Trap::Reader { site, .. }) => match site {
                    ReadSite::Derive(_) => "derive.trap",
                    ReadSite::Resource(_) => "resource.trap",
                    ReadSite::Region(_) => "region.trap",
                    ReadSite::Binding(_) => "binding.trap",
                },
                ActionError::Trap(_) => "action.trap",
                ActionError::MalformedStyle { .. } => "binding.style",
                ActionError::SlotType { .. } => "action.slot-type",
                ActionError::NonFiniteValue { .. } => "action.non-finite-value",
                ActionError::NonFiniteDerive { .. } => "action.non-finite-derive",
                ActionError::StringTooLong { .. } => "action.string-too-long",
                ActionError::Arity { .. } | ActionError::ArgumentType { .. } => "action.arguments",
                ActionError::Event(_) => "action.event",
                // A solver's refusal crosses the seam under its name (LLP 1190).
                ActionError::Core(Refused(Fault(CoreFault::LayoutRefused(key)))) => key.key(),
                _ => "action.refused",
            },
        }
    }
}
