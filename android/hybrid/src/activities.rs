//! The sends of live activities on their way to Android's notifications, and what runs there
//! (LLP 1126.001 WP12).
use crate::Session;
use exact_core_engine::Capability;
use exact_engine_api::{CallFailure, CallFailureKind, Engine as _, Reply, Ticket, Verdict};
use exact_plan::Value;

/// The sends that wait for the host's answer.
pub(crate) type Waiting = Vec<(Ticket, Capability)>;

/// What a refusal means, for the app's log and `failure`.
fn reason(code: &str) -> &'static str {
    match code {
        "denied" => "Notifications are off for this app or this channel in Settings",
        "size" => "the state exceeds 4 KB",
        "encoding" => "the state could not be encoded as JSON, or has another type",
        "unknown" => "no activity matches this kind or id",
        _ => "Android refused the notification",
    }
}

impl Session {
    /// A JSON row for each send, in the order of the app.
    pub fn take_activity_sends(&mut self) -> Option<String> {
        let sends = self.engine.take_activity_sends();
        if sends.is_empty() {
            return None;
        }
        let plan = self.engine.plan();
        let rows = sends
            .iter()
            .map(|send| exact_js_value::activity_row(plan, send.ticket, send.name, &send.args));
        let rows = serde_json::Value::Array(rows.collect()).to_string();
        let waiting = sends.into_iter().map(|send| (send.ticket, send.capability));
        self.activity_sends.extend(waiting);
        Some(rows)
    }

    /// Answer a send with the activity's id, or with the code of a refusal. Returns whether the
    /// app took the answer.
    pub fn answer_activity(&mut self, ticket: u64, done: bool, text: &str, now_ms: u64) -> bool {
        let waiting = &mut self.activity_sends;
        let Some(at) = waiting.iter().position(|(waits, _)| *waits == ticket) else {
            return false;
        };
        let (_, capability) = waiting.swap_remove(at);
        let answer = if done {
            Ok(Value::record(vec![Value::str(text)]).to_bytes())
        } else {
            Err(CallFailure::with_source_code(
                CallFailureKind::Unavailable,
                reason(text),
                Some(text.into()),
            ))
        };
        let verdict = self.engine.deliver(&capability, Reply::Called(answer));
        self.pump_loader(now_ms);
        verdict == Verdict::Accepted
    }

    /// `json` holds the fields of `exactActivities()`. Returns whether they changed the app.
    pub fn set_activities(&mut self, json: &str, now_ms: u64) -> bool {
        let updated = self.engine.try_update_host_facts(|facts| {
            facts.activities_linked = true;
            facts.activities_json = Some(json.into());
            Ok(())
        });
        let changed = updated == Ok(true);
        if changed {
            self.pump_loader(now_ms);
        }
        changed
    }
}
