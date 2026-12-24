//! Ordered progress on a single declared HTTP send (LLP 1016.000 D5).
use super::*;
pub use exact_core_plan::stream::Profile;
use exact_plan::Value;

pub enum Record<'a> {
    Open,
    Json(&'a [u8]),
}

/// Only releasing a new request creates this receiver. A copy of the terminal
/// capability cannot start another sequence.
pub struct ResponseStream {
    profile: Profile,
    cap: Capability,
    next: u64,
}

impl<const D: bool, const E: bool, const R: bool, const S: u32> CoreEngine<D, E, R, S>
where
    Self: DataPath,
{
    /// Use in place of take_work for a carrier admitting one POST at a time.
    pub fn take_stream_work(
        &mut self,
        profile: &Profile,
    ) -> (Vec<Work<Capability>>, Option<ResponseStream>) {
        let work = self.released_http();
        let stream = match work.as_slice() {
            [w] if w.method == "POST"
                && matches!(self.http_owner(&w.capability), Some(HttpOwner::Mutation(name)) if profile.matches(&self.plan,name)) =>
            {
                Some(ResponseStream {
                    cap: w.capability.clone(),
                    profile: profile.clone(),
                    next: 0,
                })
            }
            _ => None,
        };
        (work, stream)
    }

    pub fn stream_active(&self, stream: &ResponseStream) -> bool {
        stream.next != u64::MAX
            && stream.profile.owns(&self.plan)
            && self.check_reply_admitted(&stream.cap).is_ok()
            && self
                .session
                .as_ref()
                .and_then(|s| s.slot(stream.profile.gate()))
                == Some(&Value::Bool(true))
    }
}

impl ResponseStream {
    pub fn ticket(&self) -> Ticket {
        self.cap.ticket()
    }

    pub(super) fn deliver<const E: bool, const R: bool, const S: u32>(
        &mut self,
        engine: &mut CoreEngine<true, E, R, S>,
        sequence: u64,
        event: Record<'_>,
    ) -> Verdict {
        engine.sync_auth_fence();
        if let Err(v) = engine.check_reply_admitted(&self.cap) {
            return v;
        }
        if !engine.stream_active(self) {
            return Verdict::Cancelled;
        }
        if sequence != self.next || sequence == u64::MAX {
            return Verdict::Dropped;
        }
        let session = engine.session.as_mut().unwrap();
        let (action, arg) = match event {
            Record::Open if sequence == 0 => (self.profile.opened(), None),
            Record::Json(bytes) if sequence > 0 => {
                let Some(value) = (bytes.len() <= 65536)
                    .then(|| session.decode_http(self.cap.record, bytes))
                    .flatten()
                else {
                    self.next = u64::MAX;
                    return Verdict::ReplyRefused;
                };
                (self.profile.record(), Some(value))
            }
            _ => return Verdict::Dropped,
        };
        let router = engine.plan.router.and_then(|id| session.slot(id).cloned());
        let now = engine.timing.clock.as_mut().map(|clock| clock());
        if session.action_at(action, arg.as_slice(), now).is_err() {
            self.next = u64::MAX;
            return Verdict::CommitRefused;
        }
        self.next += 1;
        let routed = R
            && engine
                .plan
                .router
                .is_some_and(|id| session.slot(id) != router.as_ref());
        let changes = engine.project_window(routed, false);
        engine.apply_changes(changes);
        Verdict::Accepted
    }
}
