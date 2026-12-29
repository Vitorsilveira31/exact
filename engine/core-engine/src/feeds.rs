//! Replies to resources over `live` sources (LLP 1016.004).
use super::*;
use exact_core::{door::DoorVerdict, CoreVerdict};
use exact_core_plan::{ActionError, Heard, Hearing, WorkCapability, WorkTarget};

/// A live read's reply, from its arrival until the next ask is scheduled.
pub(super) struct Reading {
    target: WorkTarget,
    /// The bytes of a 2xx answer.
    body: Option<Box<[u8]>>,
    tag: Option<Box<str>>,
    quiet: bool,
    /// The next ask can meet a different outcome.
    passing: bool,
    changed: bool,
    shared: bool,
}

/// RFC 9110 15.5.9 and 15.6, and RFC 6585 4: the statuses a later request may not meet.
fn passing(reply: &Reply) -> bool {
    match reply {
        Reply::Response { status, .. } => {
            matches!(status, 200..=299 | 408 | 429 | 500..=599)
        }
        Reply::Failed { kind, .. } => *kind != FailureKind::Refused,
        _ => false,
    }
}

/// Whether `reply` came over HTTP/2 or 3, whose requests share a connection. A host that knows
/// adds the protocol's ALPN name as `:protocol`, a name that no server can send (RFC 9110 5.1).
fn shared(reply: &Reply) -> bool {
    let over =
        |(k, v): &(String, String)| k == ":protocol" && matches!(v.get(..2), Some("h2" | "h3"));
    matches!(reply, Reply::Response { headers, .. } if headers.iter().any(over))
}

impl Reading {
    /// Read `reply` before it is decoded. `Err` is the verdict of a reply that changes nothing.
    pub fn open<const DATA: bool, const SELECT: u32>(
        session: &mut Session<DATA, SELECT>,
        cap: WorkCapability,
        target: WorkTarget,
        reply: Option<&Reply>,
        now: impl FnOnce() -> Option<f64>,
    ) -> Result<Option<Self>, Verdict> {
        let Some(reply) = reply else {
            return Ok(None);
        };
        let answer = match reply {
            Reply::Response {
                status: 200..=299,
                headers,
                body,
            } => {
                let tag = headers.iter().find(|(k, _)| k.eq_ignore_ascii_case("etag"));
                Some((&body[..], tag.map(|t| t.1.trim_start_matches("W/"))))
            }
            _ => None,
        };
        // RFC 9110 13.1.2: what a met `If-None-Match` gives a GET, and any other method.
        let same = matches!(
            reply,
            Reply::Response {
                status: 304 | 412,
                ..
            }
        );
        let Some(hearing) = session.hearing(target, answer, same) else {
            return Ok(None);
        };
        let unseen = match hearing {
            Hearing::Unchanged | Hearing::Superseded => true,
            // A failure that may pass is news, whatever was written since.
            Hearing::Stale => answer.is_some() || !passing(reply),
            _ => false,
        };
        if unseen {
            pass_over(session, cap, now())?;
            if hearing != Hearing::Superseded {
                let heard = if answer.is_some() || hearing == Hearing::Unchanged {
                    Heard::Answer(false, answer)
                } else {
                    Heard::Stop
                };
                session.heard(target, heard, shared(reply));
            }
            return Err(Verdict::Accepted);
        }
        Ok(Some(Self {
            target,
            body: answer.map(|(body, _)| body.into()),
            tag: answer.and_then(|(_, tag)| Some(tag?.into())),
            quiet: hearing != Hearing::Open,
            passing: passing(reply),
            changed: false,
            shared: shared(reply),
        }))
    }

    /// Compare the decoded answer with what is on screen. `Err` is the verdict of a reply
    /// that stays unseen.
    pub fn decoded<const DATA: bool, const SELECT: u32>(
        &mut self,
        session: &mut Session<DATA, SELECT>,
        cap: WorkCapability,
        answer: Option<&exact_plan::Value>,
        now: impl FnOnce() -> Option<f64>,
    ) -> Result<(), Verdict> {
        if let (Some(answer), WorkTarget::Resource(index)) = (answer, self.target) {
            self.changed = !session.shows(index, answer);
        }
        let same = answer.is_some() && !self.changed;
        let unseen = same || answer.is_none() && self.passing;
        if !(self.quiet && unseen && session.hides_reply(self.target, same)) {
            return Ok(());
        }
        pass_over(session, cap, now())?;
        self.settled(session, same);
        Err(Verdict::Accepted)
    }

    /// Schedule the next ask once the reply has settled.
    pub fn settled<const DATA: bool, const SELECT: u32>(
        &self,
        session: &mut Session<DATA, SELECT>,
        answered: bool,
    ) {
        let heard = match (answered, self.passing) {
            (true, _) => {
                let answer = self.body.as_deref().map(|body| (body, self.tag.as_deref()));
                Heard::Answer(self.changed, answer)
            }
            (false, true) => Heard::Retry,
            (false, false) => Heard::Stop,
        };
        session.heard(self.target, heard, self.shared);
    }
}

fn pass_over<const DATA: bool, const SELECT: u32>(
    session: &mut Session<DATA, SELECT>,
    cap: WorkCapability,
    now: Option<f64>,
) -> Result<(), Verdict> {
    session.pass_over(cap, now).map_err(|error| match error {
        ActionError::Core(CoreVerdict::Door(DoorVerdict::Suspended)) => Verdict::Suspended,
        ActionError::Core(CoreVerdict::Door(_)) => Verdict::UnknownCapability,
        _ => Verdict::QueueFull,
    })
}
