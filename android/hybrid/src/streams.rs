//! The connections that the host opens for `event_streams` (LLP 1016.000 D12).
use crate::Session;
use exact_core_engine::{StreamCommand, StreamInput};
use exact_engine_api::Engine;

/// One input of a connection, as the host gives it. Kinds 0 to 4 are `StreamInput` in order, up
/// to `Failed`. Then come 5 `Message`, 6 `Sent` with status 1 or 0 and 7 `Refused`.
pub struct Heard {
    pub id: u64,
    pub kind: i32,
    pub status: u16,
    /// A content type, a read, a message or a reason.
    pub data: Vec<u8>,
}

impl Session {
    /// The commands of the engine, after the turns that a new stream needs. Each one is a kind and
    /// a connection. Kind 0 opens it, and gives its silent limit and the wait before it in
    /// milliseconds, then a length and the request: the address and each header's name and value,
    /// with a zero byte between them. Kind 1 asks for the next bytes or message, and 2 closes the
    /// connection. Kind 3 sends a text message, and gives its length and its text.
    pub fn take_streams(&mut self, now_ms: u64) -> Vec<u8> {
        #[cfg(exact_local_calls)]
        self.run_heard(now_ms);
        let mut frame = Vec::new();
        loop {
            let turn = self.engine.next_turn_index();
            for command in self.engine.take_stream_commands() {
                encode(command, &mut frame);
            }
            if self.engine.next_turn_index() == turn {
                return frame;
            }
            self.pump_loader(now_ms);
        }
    }

    /// Run what an input causes. While the account is being read, the input waits: a new account
    /// retires its connection first, and the same one still gets it.
    pub fn hear_stream(&mut self, heard: Heard, now_ms: u64) {
        #[cfg(exact_local_calls)]
        {
            self.local_calls.heard.push_back(heard);
            self.run_heard(now_ms);
        }
        #[cfg(not(exact_local_calls))]
        self.run_input(heard, now_ms);
    }

    #[cfg(exact_local_calls)]
    fn run_heard(&mut self, now_ms: u64) {
        while !self.reads_account() {
            let Some(heard) = self.local_calls.heard.pop_front() else {
                return;
            };
            self.run_input(heard, now_ms);
        }
    }

    fn run_input(&mut self, heard: Heard, now_ms: u64) {
        let text = String::from_utf8_lossy(match heard.kind {
            1 => &[],
            _ => &heard.data,
        });
        let input = match heard.kind {
            0 => StreamInput::Open(heard.status, &text),
            1 => StreamInput::Bytes(&heard.data),
            2 => StreamInput::Closed,
            3 => StreamInput::Idle,
            #[cfg(exact_socket_streams)]
            5 => StreamInput::Message(&text),
            #[cfg(exact_socket_streams)]
            6 => StreamInput::Sent(heard.status != 0),
            #[cfg(exact_socket_streams)]
            7 => StreamInput::Refused(&text),
            _ => StreamInput::Failed(&text),
        };
        self.stream_input(heard.id, input, now_ms);
    }

    /// Run what one input of connection `id` causes.
    pub fn stream_input(&mut self, id: u64, input: StreamInput<'_>, now_ms: u64) {
        self.engine.stream_input(id, input, now_ms as f64);
        self.pump_loader(now_ms);
    }
}

fn encode(command: StreamCommand, frame: &mut Vec<u8>) {
    let mut head = |kind: u8, id: u64| {
        frame.push(kind);
        frame.extend(id.to_le_bytes());
    };
    match command {
        StreamCommand::Start {
            id,
            url,
            headers,
            idle_ms,
            wait_ms,
        } => {
            head(0, id);
            let mut request = url;
            for (name, value) in &headers {
                request.extend(["\0", name, "\0", value]);
            }
            for number in [idle_ms, wait_ms, request.len() as u32] {
                frame.extend(number.to_le_bytes());
            }
            frame.extend(request.as_bytes());
        }
        StreamCommand::Read(id) => head(1, id),
        StreamCommand::Stop(id) => head(2, id),
        #[cfg(exact_socket_streams)]
        StreamCommand::Send(id, text) => {
            head(3, id);
            frame.extend((text.len() as u32).to_le_bytes());
            frame.extend(text.as_bytes());
        }
    }
}
