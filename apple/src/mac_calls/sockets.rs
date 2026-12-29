//! The WebSockets of the actor, over callbacks that the host installs. Each event reaches the
//! worker as a request, so it waits behind the turns before it.
use super::Request;
use exact_js_ibex::actor::sockets::{SocketEvent, SocketMessage, SocketRequest};
use std::{collections::BTreeMap, ffi::c_void, sync::mpsc::Sender};

/// Event 0 opens with the subprotocol, 1 is a text message, 2 a binary one, 3 reports as many
/// sent bytes as its length, 4 closes with a code and a reason and 5 fails with a reason.
/// Events of one socket come one after another. Event 6 frees the context, last.
type Event = unsafe extern "C" fn(*const c_void, u8, u16, *const u8, usize);

/// Connect to the address on the first line, with the subprotocols on the others.
pub(crate) type Open = unsafe extern "C" fn(*const u8, usize, *const c_void, Event) -> *mut c_void;

/// 0 sends text and 1 bytes, 2 reads another message, 3 closes with a code and a reason, and 4
/// frees the handle. The host still finishes a closing handshake after that.
pub(crate) type Control = unsafe extern "C" fn(*mut c_void, u8, u16, *const u8, usize);

#[derive(Clone, Copy)]
pub(crate) struct Transport {
    pub open: Open,
    pub control: Control,
}

type Context = (u64, Sender<Request>);

unsafe extern "C" fn event(out: *const c_void, kind: u8, code: u16, data: *const u8, len: usize) {
    let out = out.cast::<Context>().cast_mut();
    if kind == 6 {
        drop(Box::from_raw(out));
        return;
    }
    let bytes = if data.is_null() {
        &[][..]
    } else {
        std::slice::from_raw_parts(data, len)
    };
    let text = || String::from_utf8_lossy(bytes).into_owned();
    let event = match kind {
        0 => SocketEvent::Open(text()),
        1 => SocketEvent::Message(SocketMessage::Text(text())),
        2 => SocketEvent::Message(SocketMessage::Binary(bytes.to_vec())),
        3 => SocketEvent::Sent(len),
        4 => SocketEvent::Closed {
            code,
            reason: text(),
        },
        _ => SocketEvent::Failed(text()),
    };
    let (id, requests) = &*out;
    // The worker of a closed window hears nothing more.
    let _ = requests.send(Request::Socket(*id, event));
}

struct Socket {
    handle: *mut c_void,
    control: Control,
    closing: bool,
}

// The handle takes commands from any thread.
unsafe impl Send for Socket {}

impl Socket {
    fn control(&self, kind: u8, code: u16, bytes: &[u8]) {
        unsafe { (self.control)(self.handle, kind, code, bytes.as_ptr(), bytes.len()) }
    }
}

impl Drop for Socket {
    fn drop(&mut self) {
        self.control(4, 0, &[]);
    }
}

#[derive(Default)]
pub(super) struct Sockets {
    pub transport: Option<Transport>,
    open: BTreeMap<u64, Socket>,
}

impl Sockets {
    /// Carry out one request. Returns `false` for an opening without a transport.
    pub fn ask(&mut self, id: u64, request: &SocketRequest, requests: &Sender<Request>) -> bool {
        if let SocketRequest::Open { url, protocols } = request {
            let Some(to) = self.transport else {
                return false;
            };
            let head = [&[url.clone()], &protocols[..]].concat().join("\n");
            let out: *mut Context = Box::into_raw(Box::new((id, requests.clone())));
            let handle = unsafe { (to.open)(head.as_ptr(), head.len(), out.cast(), event) };
            self.open.insert(
                id,
                Socket {
                    handle,
                    control: to.control,
                    closing: false,
                },
            );
            return true;
        }
        if let Some(socket) = self.open.get_mut(&id).filter(|s| !s.closing) {
            match request {
                SocketRequest::Send(SocketMessage::Text(text)) => {
                    socket.control(0, 0, text.as_bytes())
                }
                SocketRequest::Send(SocketMessage::Binary(bytes)) => socket.control(1, 0, bytes),
                SocketRequest::Close { code, reason } => {
                    socket.closing = true;
                    socket.control(3, *code, reason.as_bytes())
                }
                SocketRequest::Open { .. } => {}
            }
        }
        true
    }

    /// The actor is done with a message, so the host can hold another.
    pub fn read(&self, id: u64) {
        if let Some(socket) = self.open.get(&id).filter(|s| !s.closing) {
            socket.control(2, 0, &[]);
        }
    }

    pub fn ended(&mut self, id: u64) {
        self.open.remove(&id);
    }
}
