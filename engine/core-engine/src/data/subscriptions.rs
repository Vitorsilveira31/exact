//! Module calls keep the activation of their issuing input. Ordered samples use a live lease.
//! Resources that ask one `latest-value` stream the same question share one provider call. Each
//! keeps its own ticket and gate, and the last one to leave ends the call.
use super::*;
use exact_engine_api::{CallFailure, CallFailureKind};
use exact_plan::Value;

/// A product whose plan has no such stream carries none of the sharing (P9).
pub(super) const SHARED: bool = !cfg!(exact_no_shared_streams);

/// A call, whether a person's input issued it, and the node that they used.
type IssuedCall = (
    Call<Capability>,
    bool,
    Option<exact_engine_api::ContentOwnerId>,
);

fn reads<const D: bool, const S: u32>(session: &Session<D, S>, reader: &Capability) -> bool {
    matches!(session.work_state(reader.record), TicketState::Live)
}

struct Shared {
    source: String,
    args: Vec<u8>,
    /// The call that the provider answers. It outlives the resource that opened it.
    call: Capability,
    sequence: u64,
    latest: Option<Value>,
    /// Each resource and its ticket. One that has left stays until the next take, which tells a
    /// refresh from a new reader.
    readers: Vec<(usize, Capability)>,
}

impl Shared {
    fn open<const D: bool, const S: u32>(&self, session: &Session<D, S>) -> bool {
        self.readers.iter().any(|(_, r)| reads(session, r))
    }
}

#[derive(Default)]
pub(crate) struct Streams {
    shared: Vec<Shared>,
    /// Provider calls that the host has yet to cancel.
    ended: Vec<Ticket>,
}

impl Streams {
    fn answered_by(&self, cap: &Capability) -> Option<usize> {
        let shared = SHARED.then_some(&self.shared)?;
        shared.iter().position(|s| s.call.ticket() == cap.ticket())
    }

    fn end_unread<const D: bool, const S: u32>(&mut self, session: Option<&Session<D, S>>) {
        let ended = &mut self.ended;
        self.shared.retain(|stream| {
            let open = session.is_some_and(|s| stream.open(s));
            if !open {
                ended.push(stream.call.ticket());
            }
            open
        });
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// UIKit can take the calls of several turns together, including due timers.
    /// AppKit and hosts without captured input supply their own activation.
    pub fn take_module_calls(&mut self, activated: bool) -> Vec<IssuedCall> {
        if !DATA {
            return Vec::new();
        }
        if !SHARED {
            return self.issued_calls(activated);
        }
        let mut out = Vec::new();
        // The value that a new reader takes can ask for more work. Readers that send each other
        // on without end continue at the next take.
        for round in 0..16 {
            let mut landing = Vec::new();
            for call in self.issued_calls(activated && round == 0) {
                match self.join_stream(&call.0) {
                    None => out.push(call),
                    Some(latest) => landing.extend(latest.map(|v| (call.0.capability, v))),
                }
            }
            if landing.is_empty() {
                break;
            }
            for (reader, value) in landing {
                let landed = self.land_sample(vec![reader.clone()], &value, None);
                if landed == Verdict::CommitRefused {
                    self.refuse_sample(&reader, None);
                }
            }
        }
        let streams = &mut self.calls.streams;
        streams.end_unread(self.session.as_ref());
        if let Some(session) = &self.session {
            for stream in &mut streams.shared {
                stream.readers.retain(|(_, r)| reads(session, r));
            }
        }
        out
    }

    fn issued_calls(&mut self, activated: bool) -> Vec<IssuedCall> {
        self.map_calls(|engine, call, _| {
            let ticket = call.capability.ticket();
            let origin = engine.calls.activated.get(&ticket).copied();
            let gesture = if engine.receiver.captured && !cfg!(exact_host_appkit) {
                origin.is_some()
            } else {
                activated
            };
            (call, gesture, origin)
        })
    }

    /// The action whose input issued this call. Only a development build records it.
    pub fn issuer(&self, _cap: &Capability) -> Option<&str> {
        #[cfg(exact_names_issuers)]
        return Some(self.plan.str(*self.calls.issuers.get(&_cap.ticket())?));
        #[cfg(not(exact_names_issuers))]
        None
    }

    /// `None` leaves the call to the provider. A resource that joins a running call can take its
    /// latest value.
    fn join_stream(&mut self, call: &Call<Capability>) -> Option<Option<Value>> {
        let plan = SHARED.then_some(&self.plan)?;
        (plan.module_named(&call.source)).filter(|m| exact_core_plan::shares_stream(plan, m))?;
        let session = self.session.as_ref()?;
        let Some(WorkTarget::Resource(resource)) = session.work_target(call.capability.record)
        else {
            return None;
        };
        let reader = (resource, call.capability.clone());
        let streams = &mut self.calls.streams;
        let same = |s: &&mut Shared| s.source == call.source && s.args == call.args;
        let Some(stream) = streams.shared.iter_mut().find(same) else {
            streams.shared.push(Shared {
                source: call.source.clone(),
                args: call.args.clone(),
                call: call.capability.clone(),
                sequence: 0,
                latest: None,
                readers: vec![reader],
            });
            return None;
        };
        // A resource that asks its own stream again refreshes it for every reader.
        let joins = stream.open(session) && stream.readers.iter().all(|(r, _)| *r != resource);
        stream.readers.push(reader);
        if joins {
            return Some(stream.latest.clone());
        }
        let old = core::mem::replace(&mut stream.call, call.capability.clone());
        streams.ended.push(old.ticket());
        (stream.sequence, stream.latest) = (0, None);
        None
    }

    /// What a host may do with the ticket of a shared stream. Only the provider's call answers.
    pub(super) fn stream_state(&self, cap: &Capability) -> Option<TicketState> {
        let shared = SHARED.then_some(&self.calls.streams.shared)?;
        let (session, ticket) = (self.session.as_ref()?, cap.ticket());
        shared.iter().find_map(|stream| {
            let answers = stream.call.ticket() == ticket;
            (answers || stream.readers.iter().any(|(_, r)| r.ticket() == ticket)).then(|| {
                if answers && stream.open(session) {
                    TicketState::Live
                } else {
                    TicketState::Cancelled
                }
            })
        })
    }

    /// Report a provider's call when its last reader leaves, whoever opened it.
    pub(super) fn cancelled_streams(&mut self, mut cancelled: Vec<Ticket>) -> Vec<Ticket> {
        if !SHARED {
            return cancelled;
        }
        let streams = &mut self.calls.streams;
        streams.end_unread(self.session.as_ref());
        cancelled.retain(|t| streams.shared.iter().all(|s| s.call.ticket() != *t));
        for ticket in core::mem::take(&mut streams.ended) {
            if !cancelled.contains(&ticket) {
                cancelled.push(ticket);
            }
        }
        cancelled
    }

    /// Settle every reader with the provider's last answer. `None` is any other call.
    pub(super) fn end_stream(&mut self, cap: &Capability, reply: &Reply) -> Option<Verdict> {
        self.stream_state(cap)?;
        if let Err(verdict) = self.check_reply_admitted(cap) {
            return Some(verdict);
        }
        let at = self.calls.streams.answered_by(cap)?;
        let mut ended = Verdict::Cancelled;
        for (_, reader) in self.calls.streams.shared.remove(at).readers {
            let verdict = self.deliver_reply(&reader, reply.clone());
            if ended != Verdict::Accepted {
                ended = verdict;
            }
        }
        Some(ended)
    }

    /// A provider lost its presenting owner while the mutation itself was still live.
    pub fn retire_module_call(&mut self, cap: &Capability) -> Verdict {
        if !DATA {
            return Verdict::UnknownCapability;
        }
        self.record_reply(cap, None, None, false)
    }

    /// The first sample is numbered 1. A rejected proposal consumes no sequence.
    /// A new resource generation gets a fresh ticket, even for an identical source.
    /// A due timer advances the turn index and can cancel the stream before the sample lands.
    pub fn publish_module_value(
        &mut self,
        cap: &Capability,
        sequence: u64,
        value: exact_plan::Value,
    ) -> Verdict {
        if !DATA {
            return Verdict::AppRefused;
        }
        if let Err(verdict) = self.check_reply_admitted(cap) {
            return verdict;
        }
        let shared = self.calls.streams.answered_by(cap);
        let (next, readers) = if let Some(at) = shared {
            let stream = &self.calls.streams.shared[at];
            let readers = stream.readers.iter().map(|(_, r)| r.clone()).collect();
            (stream.sequence.checked_add(1), readers)
        } else {
            let Some(session) = self.session.as_ref() else {
                return Verdict::OwnerGone;
            };
            let Some(WorkTarget::Resource(index)) = session.work_target(cap.record) else {
                return Verdict::AppRefused;
            };
            (session.next_module_sequence(index), vec![cap.clone()])
        };
        if next != Some(sequence) {
            return Verdict::Dropped;
        }
        let arrival = self.begin_arrival();
        let verdict = self.land_sample(readers, &value, arrival);
        if let Some(at) = shared.filter(|_| verdict == Verdict::Accepted) {
            let stream = &mut self.calls.streams.shared[at];
            (stream.sequence, stream.latest) = (sequence, Some(value));
        }
        verdict
    }

    fn refuse_sample(&mut self, reader: &Capability, arrival: Option<Arrival>) {
        let failure = CallFailure::new(CallFailureKind::Unavailable, "the value was refused");
        self.record_reply(reader, Some(Reply::Called(Err(failure))), arrival, false);
    }

    /// Commit one value for each reader. When some accept it, one that cannot fails alone.
    fn land_sample(
        &mut self,
        readers: Vec<Capability>,
        value: &Value,
        arrival: Option<Arrival>,
    ) -> Verdict {
        let live = arrival.is_some();
        let armed = (self.timing.arm.owner())
            .and(self.session.as_ref())
            .map(|session| session.due_for_clock(live));
        let (mut verdict, mut refused) = (Verdict::Cancelled, Vec::new());
        for reader in readers {
            // The turn of one reader can close the next.
            let admitted = self.admit(&reader, None);
            let landed = admitted.and_then(|()| {
                let session = self.session.as_mut().expect("admitted session");
                let now = arrival.map(Arrival::ms);
                (session.publish_module_value(reader.record, value.clone(), now))
                    .map_err(|_| Verdict::CommitRefused)
            });
            match landed {
                Ok(_) => verdict = Verdict::Accepted,
                Err(refusal) => {
                    if SHARED && refusal == Verdict::CommitRefused {
                        refused.push(reader);
                    }
                    if verdict != Verdict::Accepted {
                        verdict = refusal;
                    }
                }
            }
        }
        if verdict != Verdict::Accepted {
            return verdict;
        }
        for reader in refused {
            self.refuse_sample(&reader, arrival);
        }
        // Keep an unchanged host wake. A superseded wake must not consume its replacement.
        let session = self.session.as_ref().expect("admitted session");
        if armed.is_some_and(|old| old != session.due_for_clock(live)) {
            self.retire_clock_arm();
        }
        self.timing.arm.commit_arrival(arrival);
        self.view.status.changed(false);
        verdict
    }
}
