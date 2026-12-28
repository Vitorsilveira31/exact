//! The messages that an app sends on a declared WebSocket (LLP 1016.000 D6, D13).
use super::*;
use alloc::collections::VecDeque;

/// How many bytes can wait to leave when another message arrives.
const WAITING_BYTES: usize = 1 << 20;

/// The messages that the host has and has not reported as sent, with the length of each.
#[derive(Default)]
pub(super) struct Sends {
    under_way: VecDeque<(Capability, usize)>,
    bytes: usize,
}

impl Live {
    /// The session addresses each message to the connection that was open when an action sent
    /// it. The host has no such connection when it never opened or has ended since.
    pub(super) fn message(&mut self, work: Work<Capability>) {
        let id = work.url.parse().unwrap_or_default();
        let why = match self.open.get_mut(&id) {
            None => "InvalidStateError",
            Some(connection) if connection.sends.bytes > WAITING_BYTES => "QuotaExceededError",
            Some(connection) => {
                let text = String::from_utf8_lossy(&work.body).into_owned();
                connection.sends.bytes += text.len();
                let sent = (work.capability, text.len());
                connection.sends.under_way.push_back(sent);
                self.commands.push(StreamCommand::Send(id, text));
                return;
            }
        };
        self.refused.push((work.capability, why));
    }

    /// Nobody will report the messages of a connection that ends.
    pub(super) fn refuse_sends(&mut self, connection: &mut Connection) {
        let sends = core::mem::take(&mut connection.sends).under_way;
        let refused = sends.into_iter().map(|(cap, _)| (cap, "InvalidStateError"));
        self.refused.extend(refused);
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(super) fn open_socket(
        &mut self,
        id: u64,
        connection: &mut Connection,
        now: f64,
    ) -> Result<(), Stop> {
        connection.opened = Some(now);
        if let Some(session) = self.session.as_mut() {
            (session.connect_stream(connection.work.capability.record, id))
                .map_err(|_| Stop::Retired)?;
        }
        match connection.spec.on_open {
            Some(action) => self.publish(connection, StreamTurn::Open(action)),
            None => Ok(()),
        }
    }

    /// Answer the oldest message under way.
    pub(super) fn message_sent(&mut self, id: u64, sent: bool) -> Verdict {
        let connection = self.calls.live.open.get_mut(&id);
        let first = connection.and_then(|c| {
            let (cap, bytes) = c.sends.under_way.pop_front()?;
            c.sends.bytes -= bytes;
            Some(cap)
        });
        let Some(cap) = first else {
            return Verdict::Cancelled;
        };
        if !sent {
            self.calls.live.refused.push((cap, "InvalidStateError"));
            return Verdict::Cancelled;
        }
        let reply = Reply::Response {
            status: 200,
            headers: Vec::new(),
            body: b"true".to_vec(),
        };
        self.deliver_reply(&cap, reply)
    }

    pub(super) fn answer_refused(&mut self) {
        for (cap, why) in core::mem::take(&mut self.calls.live.refused) {
            let reply = Reply::Failed {
                kind: FailureKind::Status,
                message: why.into(),
            };
            self.deliver_reply(&cap, reply);
        }
    }
}

#[cfg(test)]
#[path = "sockets_tests.rs"]
mod tests;
