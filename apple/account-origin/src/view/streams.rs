//! A connection belongs to one mount. Keep its sealed request through the
//! reconnect delay and hand the credentials to the task only when it starts.
use super::*;
use exact_apple_session::streams::{emit_command, with_input, StreamEmit};
use exact_auth_door::Unopened;
use exact_core_engine::StreamCommand;
use std::{cell::Cell, collections::BTreeMap, rc::Rc};

pub(crate) struct Request {
    pub(crate) url: String,
    pub(crate) headers: Vec<(String, String)>,
}

#[derive(Default)]
pub(super) struct Streams {
    pending: BTreeMap<u64, Request>,
    live: BTreeMap<u64, Connection>,
}

struct Connection(Rc<dyn Fn()>);
impl Drop for Connection {
    fn drop(&mut self) {
        (self.0)()
    }
}

impl View {
    fn stream_engine(&mut self) -> Option<&mut ViewEngine> {
        if !self.origin().inside() {
            return None;
        }
        self.shown().ok()
    }

    fn stream_ran(&mut self, before: u64) -> bool {
        let Some(engine) = self.stream_engine() else {
            return false;
        };
        let after = engine.next_turn_index();
        if before == after {
            return false;
        }
        engine.forget_turns(after);
        self.post_released();
        true
    }
}

entry!(exact_account_view_take_streams(v, context: *mut c_void, emit: StreamEmit) -> bool {
    let (Some(engine), Some(emit)) = (v.stream_engine(), emit) else {
        return false;
    };
    let before = engine.next_turn_index();
    for mut command in engine.take_stream_commands() {
        match &mut command {
            StreamCommand::Start {
                id, url, headers, ..
            } => {
                v.streams.pending.insert(
                    *id,
                    Request {
                        url: url.clone(),
                        headers: std::mem::take(headers),
                    },
                );
            }
            StreamCommand::Stop(id) => {
                v.streams.pending.remove(id);
                v.streams.live.remove(id);
            }
            _ => {}
        }
        emit_command(command, context, emit);
    }
    v.stream_ran(before)
});

/// On success the callback owns one retained task until called with null to cancel it.
/// Neither call can reenter the origin.
type Connect = extern "C" fn(*mut c_void, *const u8, usize);
entry!(exact_account_view_connect(v, id: u64, context: *mut c_void, connect: Connect) -> u32 {
    let Some(request) = v.streams.pending.remove(&id) else {
        return 3;
    };
    let held = Cell::new(true);
    let stop: Rc<dyn Fn()> = Rc::new(move || {
        if held.replace(false) {
            connect(context, ptr::null(), 0)
        }
    });
    let mount = v.mount;
    let result = v
        .origin()
        .connect(mount, &request, Rc::downgrade(&stop), &mut |headers| {
            let mut fields = request.url.clone() + "\0";
            for (name, value) in &headers {
                fields.extend([name, "\0", value, "\0"]);
            }
            connect(context, fields.as_ptr(), fields.len());
        });
    match result {
        Ok(()) => {
            v.streams.live.insert(id, Connection(stop));
            0
        }
        Err(Unopened::Busy) => {
            v.streams.pending.insert(id, request);
            1
        }
        Err(Unopened::Refused(_)) => 2,
        Err(Unopened::Retired) => {
            v.post_released();
            3
        }
    }
});

entry!(exact_account_view_stream_input(v, id: u64, kind: u32, status: u16, bytes: *const u8, len: usize, now: f64) -> bool {
    // A close, idle timeout, failure or refusal ends the reader before the next poll.
    if matches!(kind, 2..=4 | 7) {
        v.streams.live.remove(&id);
        v.streams.pending.remove(&id);
    }
    let Some(engine) = v.stream_engine() else {
        return false;
    };
    let before = engine.next_turn_index();
    with_input(kind, status, bytes, len, |input| {
        engine.stream_input(id, input, now)
    });
    v.stream_ran(before)
});
