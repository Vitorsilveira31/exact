//! One connection of a WebSocket source (LLP 1016.000 D14, RFC 6455). One thread connects and
//! reads. Once the connection is open, a second one writes, so that a server which does not read
//! never keeps its own messages waiting.
use super::{Heard, Mail, Mailbox};
use base64::engine::{general_purpose::STANDARD, Engine};
use ring::{
    digest,
    rand::{SecureRandom, SystemRandom},
};
use std::collections::VecDeque;
use std::io::{self, ErrorKind};
use std::net::{Shutdown, TcpStream};
use std::sync::{mpsc, Arc, Condvar, Mutex, MutexGuard, Weak};
use std::thread::{Builder, JoinHandle};
use std::time::{Duration, Instant};
use ureq::http::{HeaderValue, Uri};
use wire::Wire;

mod wire;

/// The longest message, in bytes of UTF-8.
const LONGEST: usize = 65_536;
const LONGEST_HEAD: usize = 16_384;
/// How long a connection that ends waits for its close frame to leave.
const GOODBYE: Duration = Duration::from_secs(1);

const CONTINUATION: u8 = 0;
const TEXT: u8 = 1;
const BINARY: u8 = 2;
const CLOSE: u8 = 8;
const PING: u8 = 9;
const PONG: u8 = 10;

/// A close frame without a code reads as this one, which no frame can carry (section 7.1.5).
const NO_CODE: u16 = 1005;

pub(super) fn takes(url: &str) -> bool {
    url.starts_with("wss://") || url.starts_with("ws://")
}

/// The host's end of a connection. It closes with code 1000 when this drops.
pub(super) struct Socket {
    line: Arc<Line>,
    reader: JoinHandle<()>,
    interrupt: fn(&JoinHandle<()>),
    /// Asks for the next message. The reader ends once this is gone.
    next: mpsc::Sender<()>,
}

/// What the host and both threads share.
#[derive(Default)]
struct Line {
    state: Mutex<State>,
    changed: Condvar,
}

#[derive(Default)]
struct State {
    connected: Option<io::Result<TcpStream>>,
    wire: Option<Arc<Wire>>,
    texts: VecDeque<String>,
    /// The answer to the server's latest ping, which also answers the earlier ones.
    pong: Option<Vec<u8>>,
    /// Only the server's echo of this ping renews the idle deadline.
    ping: Option<[u8; 8]>,
    /// The code of the close frame. No text leaves once it is set.
    close: Option<u16>,
    /// The last sign of life. None while the engine has a message.
    heard: Option<Instant>,
    writer: Option<JoinHandle<()>>,
    writing: bool,
}

impl Line {
    fn state(&self) -> MutexGuard<'_, State> {
        self.state.lock().unwrap()
    }

    fn change(&self, change: impl FnOnce(&mut State)) {
        change(&mut self.state());
        self.changed.notify_all();
    }

    fn close(&self, code: u16) -> bool {
        let mut state = self.state();
        if state.close.is_some() {
            return false;
        }
        state.close = Some(code);
        self.changed.notify_all();
        true
    }

    fn connect(
        self: &Arc<Self>,
        deadline: Instant,
        dial: impl FnOnce(&dyn Fn() -> bool) -> io::Result<TcpStream> + Send + 'static,
    ) -> io::Result<TcpStream> {
        // Neither name lookup nor connect can be interrupted on every system.
        // A late result owns no part of the session.
        let line = Arc::downgrade(self);
        Builder::new().name("exact-connect".into()).spawn(move || {
            let stopped = || {
                line.upgrade()
                    .is_none_or(|line| line.state().close.is_some())
            };
            if stopped() {
                return;
            }
            let result = dial(&stopped);
            if let Some(line) = line.upgrade() {
                line.change(|state| {
                    if state.close.is_none() {
                        state.connected = Some(result);
                    }
                });
            }
        })?;
        let state = self.state();
        let left = deadline.saturating_duration_since(Instant::now());
        let waiting = |state: &mut State| state.close.is_none() && state.connected.is_none();
        let (mut state, _) = self
            .changed
            .wait_timeout_while(state, left, waiting)
            .unwrap();
        if state.close.is_some() {
            return Err(ErrorKind::Interrupted.into());
        }
        state.connected.take().ok_or(ErrorKind::TimedOut)?
    }

    /// The next frame to leave. A ping leaves when half of `idle` passes without a sign of life.
    fn next(&self, idle: Duration, sequence: &mut u64) -> (u8, Vec<u8>) {
        let mut state = self.state();
        loop {
            if let Some(body) = state.pong.take() {
                return (PONG, body);
            }
            if let Some(code) = state.close {
                let code = (code != NO_CODE).then(|| code.to_be_bytes().to_vec());
                return (CLOSE, code.unwrap_or_default());
            }
            if let Some(text) = state.texts.pop_front() {
                return (TEXT, text.into());
            }
            state = match state.heard.filter(|_| state.ping.is_none()) {
                Some(heard) => {
                    let left = (heard + idle / 2).saturating_duration_since(Instant::now());
                    if left.is_zero() {
                        *sequence += 1;
                        let token = sequence.to_be_bytes();
                        state.ping = Some(token);
                        return (PING, token.to_vec());
                    }
                    self.changed.wait_timeout(state, left).unwrap().0
                }
                None => self.changed.wait(state).unwrap(),
            };
        }
    }

    fn write(&self, wire: &Wire, idle: Duration, sent: impl Fn(bool)) {
        let mut sequence = 0;
        loop {
            let (kind, body) = self.next(idle, &mut sequence);
            let left =
                frame(kind, body).and_then(|frame| wire.write(&frame, Instant::now() + idle));
            if left.is_err() {
                // A prefix of this frame may have left. No later frame can follow it.
                wire.shutdown(Shutdown::Write);
            }
            match kind {
                // The reader sees how the connection ends, after the messages before it.
                TEXT => sent(left.is_ok()),
                CLOSE => break,
                _ => {}
            }
        }
        self.change(|state| state.writing = false);
    }
}

impl Drop for Socket {
    fn drop(&mut self) {
        self.line.close(1000);
        let state = self.line.state();
        let wire = state.wire.clone();
        let writing = state.writing;
        drop(state);
        if let Some(wire) = wire {
            // Only an open connection has a writer to send a close frame.
            let how = if writing {
                Shutdown::Read
            } else {
                Shutdown::Both
            };
            wire.shutdown(how);
        }
        (self.interrupt)(&self.reader);
    }
}

pub(super) struct Request {
    pub id: u64,
    pub url: String,
    pub headers: Vec<(String, String)>,
    pub idle: Duration,
    pub wait: Duration,
}

impl Socket {
    pub(super) fn open(
        request: Request,
        mailbox: &Arc<Mailbox>,
        interrupt: fn(&JoinHandle<()>),
    ) -> io::Result<Self> {
        let line = Arc::new(Line::default());
        let (next, asked) = mpsc::channel();
        let reader = Reader {
            request,
            line: line.clone(),
            interrupt,
            asked,
            mailbox: Arc::downgrade(mailbox),
        };
        let thread = Builder::new().name("exact-socket".into());
        Ok(Self {
            line,
            reader: thread.spawn(move || reader.run())?,
            interrupt,
            next,
        })
    }

    pub(super) fn read(&self) {
        // A thread that has ended reported why.
        let _ = self.next.send(());
    }

    pub(super) fn send(&self, text: String) {
        self.line.change(|state| state.texts.push_back(text));
    }
}

/// How a connection ends: what the engine hears, unless it asked for the end, and the code that
/// the server gets.
struct End(Option<Heard>, u16);

impl End {
    fn failed(why: impl ToString, code: u16) -> Self {
        Self(Some(Heard::Failed(why.to_string())), code)
    }

    fn broken(why: &str) -> Self {
        Self::failed(format!("WebSocket protocol error: {why}"), 1002)
    }

    /// Another connection would bring the same.
    fn refused(why: &str, code: u16) -> Self {
        Self(Some(Heard::Refused(why.into())), code)
    }
}

impl From<io::Error> for End {
    fn from(error: io::Error) -> Self {
        match error.kind() {
            ErrorKind::TimedOut => Self(Some(Heard::Idle), 1000),
            ErrorKind::UnexpectedEof => Self::failed("WebSocket closed: 1006", 1000),
            _ => Self::failed(error, 1000),
        }
    }
}

struct Reader {
    request: Request,
    line: Arc<Line>,
    interrupt: fn(&JoinHandle<()>),
    asked: mpsc::Receiver<()>,
    mailbox: Weak<Mailbox>,
}

fn report(mailbox: &Weak<Mailbox>, id: u64, heard: Heard) -> Option<()> {
    mailbox.upgrade()?.put(Mail::Streamed(id, heard));
    Some(())
}

impl Reader {
    fn run(self) {
        let asked = self.asked.recv_timeout(self.request.wait);
        if asked != Err(mpsc::RecvTimeoutError::Timeout) {
            return;
        }
        let Err(End(heard, code)) = self.follow();
        // A stop from the engine needs no reply and keeps its own close code.
        let first = self.line.close(code);
        if let Some(heard) = heard.filter(|_| first) {
            self.report(heard);
        }
        let state = self.line.state();
        let changed = &self.line.changed;
        let left = changed.wait_timeout_while(state, GOODBYE, |state| state.writing);
        let mut state = left.unwrap().0;
        if let Some(wire) = state.wire.take() {
            wire.shutdown(Shutdown::Both);
        }
        if let Some(writer) = &state.writer {
            (self.interrupt)(writer);
        }
    }

    fn report(&self, heard: Heard) -> Option<()> {
        report(&self.mailbox, self.request.id, heard)
    }

    fn follow(&self) -> Result<std::convert::Infallible, End> {
        const STOPPED: End = End(None, 1000);
        let Request { url, idle, .. } = &self.request;
        if !exact_linux_api::socket_url(url) {
            let why = "A WebSocket needs wss:// or numeric loopback ws://";
            return Err(End::failed(why, 1000));
        }
        let uri: Uri = url.parse().map_err(|e| End::failed(e, 1000))?;
        let deadline = Instant::now() + *idle;
        let address = uri.clone();
        let tcp = self.line.connect(deadline, move |stopped| {
            wire::connect(&address, deadline, stopped)
        })?;
        let secure = (url.starts_with("wss:")).then(wire::config).transpose()?;
        let wire = Arc::new(Wire::new(tcp, secure, &uri)?);
        {
            let mut state = self.line.state();
            if state.close.is_some() {
                return Err(STOPPED);
            }
            state.wire = Some(wire.clone());
        }
        wire.shake_hands(deadline)?;
        let mut inbox = Inbox::of(&wire, deadline);
        inbox.upgrade(&uri, &self.request.headers)?;
        let life = || Some(Instant::now());
        self.start_writer(&wire)?;
        self.line.change(|state| state.heard = life());
        self.report(Heard::Open(101, String::new()))
            .ok_or(STOPPED)?;
        loop {
            let text = inbox.message(&self.line, *idle)?;
            self.line.change(|state| {
                state.heard = None;
                state.ping = None;
            });
            self.report(Heard::Message(text)).ok_or(STOPPED)?;
            self.asked.recv().map_err(|_| STOPPED)?;
            self.line.change(|state| state.heard = life());
        }
    }

    fn start_writer(&self, wire: &Arc<Wire>) -> io::Result<()> {
        let (line, wire) = (self.line.clone(), wire.clone());
        let (id, idle, mailbox) = (self.request.id, self.request.idle, self.mailbox.clone());
        let sent = move |left| {
            report(&mailbox, id, Heard::Sent(left));
        };
        let thread = Builder::new().name("exact-socket-send".into());
        // The thread waits for this lock before it can end.
        let mut state = self.line.state();
        state.writer = Some(thread.spawn(move || line.write(&wire, idle, sent))?);
        state.writing = true;
        Ok(())
    }
}

/// The bytes that arrived and are not read yet.
struct Inbox<'a> {
    wire: &'a Wire,
    deadline: Instant,
    bytes: Vec<u8>,
}

impl<'a> Inbox<'a> {
    fn of(wire: &'a Wire, deadline: Instant) -> Self {
        Self {
            wire,
            deadline,
            bytes: Vec::new(),
        }
    }

    fn fill(&mut self) -> io::Result<()> {
        self.wire.read(&mut self.bytes, self.deadline)
    }

    fn take(&mut self, length: usize) -> io::Result<Vec<u8>> {
        while self.bytes.len() < length {
            self.fill()?;
        }
        let rest = self.bytes.split_off(length);
        Ok(std::mem::replace(&mut self.bytes, rest))
    }

    fn number<const N: usize>(&mut self) -> io::Result<u64> {
        let bytes = self.take(N)?;
        let number = |n, byte: &u8| n << 8 | u64::from(*byte);
        Ok(bytes.iter().fold(0, number))
    }

    /// Ask for a WebSocket and check the answer (sections 4.1 and 4.2.2).
    fn upgrade(&mut self, uri: &Uri, headers: &[(String, String)]) -> Result<(), End> {
        let fail = |why: &str| End::failed(why, 1000);
        let key = STANDARD.encode(random::<16>()?);
        let host = uri.authority().map_or("", |host| host.as_str());
        let path = uri.path_and_query().map_or("/", |path| path.as_str());
        let mut request = format!(
            "GET {path} HTTP/1.1\r\nHost: {host}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\
             Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: {key}\r\n"
        );
        for (name, value) in headers {
            // A parameter can fill the value.
            HeaderValue::from_bytes(value.as_bytes()).map_err(|e| End::failed(e, 1000))?;
            request += &format!("{name}: {value}\r\n");
        }
        self.wire
            .write((request + "\r\n").as_bytes(), self.deadline)?;
        let end = loop {
            if let Some(at) = self.bytes.windows(4).position(|end| end == b"\r\n\r\n") {
                break at + 4;
            }
            if self.bytes.len() > LONGEST_HEAD {
                return Err(fail("The answer of the server is too long"));
            }
            self.fill()?;
        };
        let head = self.take(end)?;
        let head = String::from_utf8_lossy(&head);
        let mut lines = head.split("\r\n");
        let status = lines.next().unwrap_or_default();
        if !status.starts_with("HTTP/1.1 101 ") {
            let why = format!("The server answered `{status}` in place of a WebSocket");
            return Err(fail(&why));
        }
        let fields: Vec<_> = lines.filter_map(|line| line.split_once(':')).collect();
        let answer = |name: &str| {
            let named = fields.iter().filter(|(n, _)| n.eq_ignore_ascii_case(name));
            let values: Vec<_> = named.map(|(_, value)| value.trim()).collect();
            (!values.is_empty()).then(|| values.join(","))
        };
        let names = |name: &str, token: &str| {
            let value = answer(name).unwrap_or_default();
            let mut tokens = value.split(',');
            tokens.any(|t| t.trim().eq_ignore_ascii_case(token))
        };
        if !names("Upgrade", "websocket")
            || !names("Connection", "upgrade")
            || answer("Sec-WebSocket-Accept") != Some(proof(&key))
            || answer("Sec-WebSocket-Extensions").is_some()
        {
            return Err(fail("The server's WebSocket handshake is not valid"));
        }
        // A browser also fails a connection whose server does not take the subprotocol.
        let protocol = "Sec-WebSocket-Protocol";
        let mut asked = headers
            .iter()
            .filter(|(n, _)| n.eq_ignore_ascii_case(protocol));
        if answer(protocol).as_ref() != asked.next().map(|(_, value)| value) {
            return Err(fail("The server did not accept the WebSocket subprotocol"));
        }
        Ok(())
    }

    /// The next text message. Its fragments can have control frames between them (section 5.4).
    fn message(&mut self, line: &Line, idle: Duration) -> Result<String, End> {
        let mut text: Option<Vec<u8>> = None;
        loop {
            if let Some(heard) = line.state().heard {
                self.deadline = heard + idle;
            }
            let (last, kind, body) = self.frame(text.as_ref().map_or(0, Vec::len))?;
            match (kind, &mut text) {
                (CLOSE, _) => return Err(closed(&body)),
                (PING, _) => line.change(|state| state.pong = Some(body)),
                (PONG, _) => line.change(|state| {
                    if state
                        .ping
                        .as_ref()
                        .is_some_and(|token| token == body.as_slice())
                    {
                        state.ping = None;
                        state.heard = Some(Instant::now());
                    }
                }),
                (BINARY, None) => return Err(End::refused("Binary WebSocket message", 1003)),
                (TEXT, None) => text = Some(body),
                (CONTINUATION, Some(text)) => text.extend(body),
                _ => return Err(End::broken("a frame out of order")),
            }
            if last && kind < CLOSE {
                let text = String::from_utf8(text.unwrap_or_default());
                return text.map_err(|_| End::failed("The WebSocket text is not UTF-8", 1007));
            }
        }
    }

    /// Whether the next frame ends its message, its opcode and its bytes. `held` is the length
    /// of the fragments before it.
    fn frame(&mut self, held: usize) -> Result<(bool, u8, Vec<u8>), End> {
        let head = self.take(2)?;
        let (last, kind) = (head[0] & 0x80 != 0, head[0] & 0x0f);
        if head[0] & 0x70 != 0 || !matches!(kind, CONTINUATION..=BINARY | CLOSE..=PONG) {
            return Err(End::broken("an unknown frame"));
        }
        if head[1] & 0x80 != 0 {
            return Err(End::broken("a masked frame"));
        }
        let length = match head[1] {
            126 => self.number::<2>()?,
            127 => self.number::<8>()?,
            length => length.into(),
        };
        if kind >= CLOSE && (!last || length > 125) {
            return Err(End::broken("a control frame in parts"));
        }
        // A control frame is no part of the message.
        let held = if kind < CLOSE { held } else { 0 };
        match usize::try_from(length) {
            Ok(length) if length <= LONGEST - held => Ok((last, kind, self.take(length)?)),
            _ => Err(End::refused("Event exceeds 64 KiB", 1009)),
        }
    }
}

fn closed(body: &[u8]) -> End {
    let code = match *body {
        [] => NO_CODE,
        [high, low, ..] => u16::from_be_bytes([high, low]),
        _ => 0,
    };
    if std::str::from_utf8(body.get(2..).unwrap_or_default()).is_err() {
        return End::broken("a close reason that is not UTF-8");
    }
    match code {
        1000 => End(Some(Heard::Closed), code),
        1001..=1003 | NO_CODE | 1007..=1014 | 3000..=4999 => {
            End::failed(format!("WebSocket closed: {code}"), code)
        }
        _ => End::broken("a close frame without a valid code"),
    }
}

/// What a server that read `key` answers.
fn proof(key: &str) -> String {
    let key = format!("{key}258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
    STANDARD.encode(digest::digest(
        &digest::SHA1_FOR_LEGACY_USE_ONLY,
        key.as_bytes(),
    ))
}

fn random<const N: usize>() -> io::Result<[u8; N]> {
    let mut bytes = [0; N];
    let filled = SystemRandom::new().fill(&mut bytes);
    filled.map_err(|_| io::Error::other("The system has no random numbers"))?;
    Ok(bytes)
}

/// A whole message in one frame, under a mask of its own (section 5.3).
fn frame(kind: u8, body: Vec<u8>) -> io::Result<Vec<u8>> {
    let mask = random::<4>()?;
    let mut frame = Vec::with_capacity(body.len() + 14);
    frame.push(0x80 | kind);
    match body.len() {
        n @ ..=125 => frame.push(0x80 | n as u8),
        n @ ..=65_535 => {
            frame.push(0x80 | 126);
            frame.extend((n as u16).to_be_bytes());
        }
        n => {
            frame.push(0x80 | 127);
            frame.extend((n as u64).to_be_bytes());
        }
    }
    frame.extend(mask);
    frame.extend(body.iter().zip(mask.iter().cycle()).map(|(b, m)| b ^ m));
    Ok(frame)
}

#[cfg(test)]
mod tests;
